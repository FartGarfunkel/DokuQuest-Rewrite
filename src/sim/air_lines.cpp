// sim/air_lines.cpp — see air_lines.h
#include "sim/air_lines.h"
#include "sim/suit.h"
#include "sim/rooms.h"
#include "sim/ship.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/content.h"
#include "gen/space_bodies.h"
#include "gen/generator.h"
#include "core/registry.h"
#include "world/world.h"
#include "world/chunk.h"
#include "world/dims.h"
#include "world/land.h"
#include <deque>
#include <memory>
#include <unordered_map>
#include <unordered_set>

namespace dq {

namespace {

// each block's part in the air line: 1 a tether post, 2 an oxygenator standing idle, 3 one running (a source)
struct Table { size_t n = 0; std::vector<u8> t; };
const std::vector<u8>& table() {
  static Table T;
  const Registry& R = reg();
  if (T.n == R.blocks.size() && !T.t.empty()) return T.t;
  T.n = R.blocks.size(); T.t.assign(T.n, 0);
  for (size_t i = 1; i < T.n; i++) {
    const BlockDef& b = R.blocks[i];
    if (b.has("airPost")) T.t[i] = 1;
    else if (b.has("oxygenator")) T.t[i] = b.has("airSource") ? 3 : 2;
  }
  return T.t;
}
u8 partOf(BlockId b) { const auto& t = table(); return b < t.size() ? t[b] : 0; }
u64 cellKey(int x, int y, int z) { return ((u64)(u32)(x + (1 << 23)) << 40) | ((u64)(u32)(y & 0xFFFF) << 24) | ((u64)(u32)(z + (1 << 23)) & 0xFFFFFF); }
ivec3 cellOf(u64 k) { return ivec3((int)(k >> 40) - (1 << 23), (int)((k >> 24) & 0xFFFF), (int)(k & 0xFFFFFF) - (1 << 23)); }

vec3 outlet(ivec3 c, u8 part) { return vec3(c) + vec3(0.5f, part == 1 ? 0.9f : 0.95f, 0.5f); }   // (a post's lamp; the oxygenator's outlet on top)

// a world's posts and oxygenators, kept as its chunks come and go and its blocks change; and its network, made again when
// they change or the ship's air moves
class AirIndex : public WorldSystem {
public:
  AirIndex(Level& lv, World& w) : lv(lv), w(w) {}
  const char* name() const override { return "air_lines"; }
  void onChunkLoaded(World&, Chunk& c) override {
    const auto& t = table();
    for (int sy = 0; sy < SECS; sy++) {
      const Section* s = c.section(sy);
      if (!s) continue;
      for (int i = 0; i < 4096; i++) {
        const BlockId b = s->blocks[i];
        if (b < t.size() && t[b]) { cells.insert(cellKey(c.worldX() + (i & 15), c.baseY() + sy * 16 + (i >> 8), c.worldZ() + ((i >> 4) & 15))); serial++; }
      }
    }
  }
  void onChunkUnloading(World&, Chunk& c) override {
    const int x0 = c.worldX(), z0 = c.worldZ(), y0 = c.baseY();
    for (auto it = cells.begin(); it != cells.end();) {
      const ivec3 p = cellOf(*it);
      if (p.x >= x0 && p.x < x0 + 16 && p.z >= z0 && p.z < z0 + 16 && p.y >= y0 && p.y < y0 + 256) { it = cells.erase(it); serial++; }
      else ++it;
    }
  }
  void onBlockChanged(World& ww, int x, int y, int z, BlockId oldId, BlockId newId) override {
    const u8 was = partOf(oldId), now = partOf(newId);
    if (!was && !now) return;
    // a post broken while it carried air: the line past it is cut, its cord snaps (the host's sound: every guest hears it)
    if (was == 1 && now != 1 && !(ww.changeFlags & SetFlags::NoModify) && !lv.isRemote() && lv.fx) {
      const u64 k = cellKey(x, y, z);
      for (const AirNode& n : net.nodes) if (n.kind == AirKind::Post && n.live && cellKey(n.cell.x, n.cell.y, n.cell.z) == k) {
        FxRealmScope fr(lv, ww.realm);
        lv.fx->sound("tether_snap", n.at, 20);
        break;
      }
    }
    if (now) cells.insert(cellKey(x, y, z)); else cells.erase(cellKey(x, y, z));
    serial++;
  }
  Level& lv;
  World& w;
  std::unordered_set<u64> cells;
  u64 serial = 1;
  // the network as last made, and what it was made from
  AirNet net; u64 madeSerial = 0; std::string madeShip;
};

std::unordered_map<const World*, std::weak_ptr<AirIndex>>& indexes() { static std::unordered_map<const World*, std::weak_ptr<AirIndex>> m; return m; }
AirIndex* indexOf(Level& lv, World& w) {
  auto& M = indexes();
  auto it = M.find(&w);
  if (it != M.end()) if (auto sp = it->second.lock(); sp && &sp->lv == &lv) return sp.get();
  auto sp = std::make_shared<AirIndex>(lv, w);
  w.addSystem(sp);
  for (auto& [k, c] : w.chunks()) sp->onChunkLoaded(w, *c);
  M[&w] = sp;
  return sp.get();
}

// the ground under (x, z): the top of the land or the highest solid block in the world's main band, from its loaded
// chunks; else its generator's; else a guess. known: it came from the world itself
float groundAt(World& w, int x, int z, bool& known) {
  // (kept until the world changes: asked every breath)
  struct Last { u64 serial = ~0ull; int x = 0, z = 0; float y = 0; bool known = false; };
  static std::unordered_map<const World*, Last> last;
  Last& L = last[&w];
  if (L.serial == w.editSerial && L.x == x && L.z == z && L.known) { known = true; return L.y; }
  const int b = dimBase(DIM_OVERWORLD);
  known = false;
  float y = (float)(b + 160);
  if (w.chunk(DIM_OVERWORLD, x >> 4, z >> 4)) {
    for (int yy = b + 255; yy > b && !known; yy--) {
      const BlockId id = w.getBlock(x, yy, z);
      if ((id != AIR && reg().tSolid[id]) || (id == AIR && w.smooth && landInside(w.getDens(x, yy, z)))) { known = true; y = (float)(yy + 1); }
    }
  }
  if (!known && w.gen) if (const DimGenerator* g = w.gen->forDim(DIM_OVERWORLD)) y = (float)(b + g->spawnHeight(x, z));
  L = {w.editSerial, x, z, y, known};
  return y;
}

bool shipReaches(vec3 ship, vec3 p, float across) {
  return std::hypot(p.x - ship.x, p.z - ship.z) <= across && std::fabs(p.y - ship.y) <= airline::SHIP_RISE;
}

} // namespace

std::vector<vec3> shipAirPoints(Level& lv, int realm) {
  std::vector<vec3> out;
  if (!lv.info.data.is_object() || !lv.info.data.contains("ship") || !lv.info.data["ship"].is_object()) return out;
  const json& rec = lv.info.data["ship"];
  if (rec.contains("landed") && rec["landed"].is_object() && rec["landed"].value("r", -999) == realm)   // (a ship set down on the world)
    out.push_back(vec3(rec["landed"].value("x", 0.f), rec["landed"].value("y", 0.f), rec["landed"].value("z", 0.f)));
  if (shipInTransit(lv) || shipOrbitRealm(lv) != realm || !bodyOfRealm(realm)) return out;
  // in orbit over it: where its beam sets you down (the landing site, its ground at 0, 0) and every beam pad there
  bool known = false;
  out.push_back(vec3(0.5f, groundAt(lv.world(realm), 0, 0, known) + 1.f, 0.5f));
  if (rec.contains("pads") && rec["pads"].is_array())
    for (const json& q : rec["pads"]) if (q.is_object() && q.value("r", -999) == realm) out.push_back(vec3(q.value("x", 0) + 0.5f, q.value("y", 0) + 1.5f, q.value("z", 0) + 0.5f));
  return out;
}

const AirNet& airNet(Level& lv, int realm) {
  World& w = lv.world(realm);
  AirIndex& I = *indexOf(lv, w);
  // what the ship's air comes from (its points move with its orbit and the landing site's ground)
  std::string sig;
  const std::vector<vec3> ship = shipAirPoints(lv, realm);
  for (const vec3& s : ship) sig += std::to_string((int)std::floor(s.x * 4)) + "," + std::to_string((int)std::floor(s.y * 4)) + "," + std::to_string((int)std::floor(s.z * 4)) + ";";
  if (I.madeSerial == I.serial && I.madeShip == sig) return I.net;
  I.madeSerial = I.serial; I.madeShip = sig;
  AirNet& N = I.net;
  N.nodes.clear(); N.live = 0; N.stamp++;
  for (const vec3& s : ship) { AirNode n; n.at = s; n.cell = ivec3(ifloor(s.x), ifloor(s.y), ifloor(s.z)); n.kind = AirKind::Ship; n.live = true; N.nodes.push_back(n); }
  for (u64 k : I.cells) {
    const ivec3 c = cellOf(k);
    const u8 part = partOf(w.getBlock(c.x, c.y, c.z));
    if (part != 1 && part != 3) continue;   // (an oxygenator without power is no source)
    AirNode n; n.cell = c; n.at = outlet(c, part); n.kind = part == 1 ? AirKind::Post : AirKind::Oxygenator; n.live = part == 3;
    N.nodes.push_back(n);
  }
  // the air goes down the chains from every source: a post takes it from the first live node in range (nearest the sources)
  std::deque<int> q;
  for (int i = 0; i < (int)N.nodes.size(); i++) if (N.nodes[i].live) q.push_back(i);
  while (!q.empty()) {
    const int a = q.front(); q.pop_front();
    const AirNode& A = N.nodes[a];
    for (int j = 0; j < (int)N.nodes.size(); j++) {
      AirNode& B = N.nodes[j];
      if (B.live || B.kind != AirKind::Post) continue;
      const bool linked = A.kind == AirKind::Ship ? shipReaches(A.at, B.at, airline::LINK) : glm::distance(A.at, B.at) <= airline::LINK;
      if (!linked) continue;
      B.live = true; B.from = a; q.push_back(j);
    }
  }
  for (const AirNode& n : N.nodes) N.live += n.live;
  return N;
}

vec3 beltOf(const Player& p) {
  const vec3 fwd(-std::sin(p.bodyYaw), 0, -std::cos(p.bodyYaw));
  return p.pos + vec3(0, p.crawling ? 0.35f : p.sneaking ? 0.8f : 0.95f, 0) + fwd * 0.2f;
}

Tether tetherAt(Level& lv, int realm, vec3 belt) {
  Tether T;
  const AirNet& N = airNet(lv, realm);
  float best = 1e9f;
  for (int i = 0; i < (int)N.nodes.size(); i++) {
    const AirNode& n = N.nodes[i];
    if (!n.live) continue;
    const float d = glm::distance(n.at, belt);
    const bool in = n.kind == AirKind::Ship ? shipReaches(n.at, belt, airline::SHIP_REACH) : d <= airline::REACH;
    if (in && d < best) { best = d; T.node = i; T.at = n.at; T.kind = n.kind; }
  }
  return T;
}
Tether tetherOf(Level& lv, const Player& p) { return tetherAt(lv, p.realm, beltOf(p)); }

const char* airFlagText(u8 f) {
  if (f & AIR_CHOKE) return "NO AIR";
  if (f & AIR_HELD) return "AIR OUT";
  if (f & AIR_LINE) return "ON THE LINE";
  if (f & AIR_LOW) return "AIR LOW";
  if (f & AIR_HALF) return "AIR HALF";
  return "";
}

bool airLineUse(UseCtx& u) {
  if (!u.hasHit()) return false;
  World& w = u.world();
  const BlockId b = w.getBlock(u.hit.x, u.hit.y, u.hit.z);
  const u8 part = partOf(b);
  if (!part) return false;
  if (const ItemDef* held = !u.held().empty() ? reg().item(u.held().id) : nullptr; held && !held->block.empty()) return false;   // (building on it)
  Level& lv = u.lv; Player& p = u.p;
  if (lv.isRemote()) return true;
  const AirNet& N = airNet(lv, p.realm);
  auto sourceOf = [&](int i, int& hops) { hops = 0; while (i >= 0 && N.nodes[i].from >= 0 && hops < 10000) { i = N.nodes[i].from; hops++; } return i; };
  auto feeds = [&](int src) { int n = 0; for (int i = 0; i < (int)N.nodes.size(); i++) { int h; if (N.nodes[i].kind == AirKind::Post && N.nodes[i].live && sourceOf(i, h) == src) n++; } return n; };
  int me = -1; for (int i = 0; i < (int)N.nodes.size(); i++) if (N.nodes[i].kind != AirKind::Ship && N.nodes[i].cell == u.hit) me = i;
  const std::string link = std::to_string((int)airline::LINK), reach = std::to_string((int)airline::REACH);
  if (part == 1) {
    if (me < 0 || !N.nodes[me].live) {
      lv.fx->message(p.id, "This post isn't linked: no air within " + link + " blocks of it (your ship's beam-down point, a running oxygenator or a linked post)", "warn");
      return true;
    }
    int hops = 0; const int src = sourceOf(me, hops);
    const std::string from = src >= 0 && N.nodes[src].kind == AirKind::Ship ? "your ship" : "an oxygenator";
    lv.fx->message(p.id, "On the air line: air from " + from + (hops > 1 ? ", " + std::to_string(hops - 1) + " post" + (hops == 2 ? "" : "s") + " back" : "") +
                         ". Within " + reach + " blocks of it your tank holds and fills", "good");
    return true;
  }
  if (part == 2) {
    lv.fx->message(p.id, "The oxygenator is idle: it runs on redstone power (a redstone torch or block beside it, a lever on it)", "warn");
    return true;
  }
  // running: the posts it feeds, and its room
  const int n = me >= 0 ? feeds(me) : 0;
  std::string room;
  static const ivec3 D[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
  bool any = false, sealedRoom = false;
  for (const ivec3& d : D) { const ivec3 c = u.hit + d; if (sealsAir(w, c.x, c.y, c.z)) continue; any = true; if (inLifeSupportedRoom(w, c)) sealedRoom = true; }
  room = !any ? "" : sealedRoom ? " Its room is sealed: the air in it is good." : " Its room isn't sealed (or it stands outside): only the line takes its air.";
  lv.fx->message(p.id, "The oxygenator is running: " + (n ? std::to_string(n) + " tether post" + (n == 1 ? "" : "s") + " take its air." : "no tether post within " + link + " blocks takes its air yet.") + room, "good");
  return true;
}

} // namespace dq
