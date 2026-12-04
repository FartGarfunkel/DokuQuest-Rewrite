// sim/ship_collide.cpp — see ship_collide.h.
#include "sim/ship_collide.h"
#include "sim/ship_builder.h"
#include "sim/ship_modules.h"
#include "sim/visitor_ships.h"
#include "sim/physics.h"
#include "sim/level.h"
#include "sim/player.h"
#include "gen/ship_shell.h"
#include "gen/ship_realm.h"
#include "world/shapes.h"
#include "world/dims.h"
#include "core/registry.h"
#include "sim/blockinfo.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <tuple>

namespace dq {
namespace {

BlockId g_hull = 0, g_glass = 0, g_canopy = 0;
bool hullBlock(BlockId b) { return b && (b == g_hull || b == g_glass || b == g_canopy); }
// per block: left to itself where the drawn hull has one of its cells: a ship's own part ("hull": its cells, the hatch's air
// curtain, a builder's plates), or a way through (nothing solid, a ladder, a trapdoor: an old keel's ladder down through
// the deck, a hatch)
std::vector<u8> g_ownWay;
bool ownWay(BlockId b) { return b < g_ownWay.size() && g_ownWay[b]; }

// ---- the cut: a cell less the rooms' open space, column by column (an eighth of a block across), each column's solid
// runs in 64ths of its height; columns alike joined along x, then rows alike along z
constexpr int N = 8, Q = 64;
using Runs = std::vector<std::pair<u8, u8>>;

void columnRuns(const std::vector<vec2>& open, float y0, Runs& out) {
  out.clear();
  int cur = 0;
  for (const vec2& s : open) {
    const int a = std::clamp((int)std::lround((s.x - y0) * Q), 0, Q), b = std::clamp((int)std::lround((s.y - y0) * Q), 0, Q);
    if (b <= a) continue;
    if (a > cur) out.push_back({(u8)cur, (u8)a});
    cur = std::max(cur, b);
  }
  if (cur < Q) out.push_back({(u8)cur, (u8)Q});
}

// ---- the hooks
bool hullCellBoxes(BlockId id, u8, ivec3 at, int purpose, std::vector<ShapeBox>& out, const World* w) {
  if (purpose == ShapePurpose::Draw || !w || !w->shipHull) return false;
  const std::shared_ptr<ShipHull> H = w->shipHull;
  if (id == g_canopy && !H->solid.count(ShipHull::key(at.x, at.y, at.z))) return false;   // (canopy glass a player set: a whole cell)
  const ShipHull::Cut& c = H->cut(at);
  if (c.full) return false;
  for (const auto& b : c.boxes) out.push_back(ShapeBox(b[0], b[1], b[2], b[3], b[4], b[5]));
  return true;
}

// the drawn hull's cells where the world has something else (a fitting set in a wall's cell; nothing, where a room was
// drawn narrower than its saved cells, or a hole in the deck): solid as drawn all the same. A ship's own part there is left
// to itself (the hull's cells cut above; the floor hatch's air curtain, open to walk down through; a plate a builder set),
// and so is a way through (a ladder down a shaft in the deck)
void hullExtraBoxes(const World& w, double minX, double minY, double minZ, double maxX, double maxY, double maxZ, std::vector<DBox>& out) {
  if (!w.shipHull || w.shipHull->solid.empty()) return;
  const std::shared_ptr<ShipHull> H = w.shipHull;
  const int x0 = (int)std::floor(minX), x1 = (int)std::floor(maxX - 1e-7), y0 = (int)std::floor(minY), y1 = (int)std::floor(maxY - 1e-7);
  const int z0 = (int)std::floor(minZ), z1 = (int)std::floor(maxZ - 1e-7);
  if ((i64)(x1 - x0 + 1) * (y1 - y0 + 1) * (z1 - z0 + 1) > 4096) return;   // (no body sweeps that far in a tick)
  for (int y = y0; y <= y1; y++) for (int z = z0; z <= z1; z++) for (int x = x0; x <= x1; x++) {
    if (!H->solid.count(ShipHull::key(x, y, z))) continue;
    if (const BlockId b = w.getBlock(x, y, z); b != AIR && ownWay(b)) continue;
    const ShipHull::Cut& c = H->cut(ivec3(x, y, z));
    auto add = [&](const DBox& d) { if (!(d.x1 <= minX || d.x0 >= maxX || d.y1 <= minY || d.y0 >= maxY || d.z1 <= minZ || d.z0 >= maxZ)) out.push_back(d); };
    if (c.full) { add({(double)x, (double)y, (double)z, x + 1.0, y + 1.0, z + 1.0}); continue; }
    for (const auto& b : c.boxes) add({x + b[0] / 16.0, y + b[1] / 16.0, z + b[2] / 16.0, x + b[3] / 16.0, y + b[4] / 16.0, z + b[5] / 16.0});
  }
}

// a world's hull made again from the assembly drawn there, when it changed
void refresh(World& w, const ShipAssembly& A) {
  std::string sig = shipAssemblyToJson(A).dump();
  if (w.shipHull && w.shipHull->sig == sig) return;
  const double t0 = nowSeconds();
  auto H = std::make_shared<ShipHull>();
  H->sig = std::move(sig);
  const int base = dimBase(DIM_OVERWORLD);
  H->deckY = base + SHIP_DECK_Y;
  std::map<std::tuple<int, int, int>, ShellCell> last;   // (each cell as the shell leaves it: later over earlier)
  for (ShellCell& c : shipShell(A, &H->vol)) last[{c.p.x, c.p.y, c.p.z}] = std::move(c);
  for (const auto& [k, c] : last) {
    const u64 key = ShipHull::key(c.p.x, base + c.p.y, c.p.z);
    if (c.air || c.doorway) H->rooms.insert(key);
    else if (hullBlock(reg().blockId(c.key))) H->solid.insert(key);
  }
  // the rooms' envelope: a cell the drawn rooms reach into that the modules left empty (a room's cells are laid with a
  // margin, so a sloping wall or ceiling reaches a little past the cells round it: over the bridge's side glass) is solid
  // outside the rooms as well, as if it were one of the hull's cells; else, the cells round it cut back, a body could
  // slip out through the gap between the drawn wall and the cells. (Every cut round the rooms worked out now and kept:
  // none waits for a body to touch it)
  size_t boxes = 0, most = 0;
  if (!H->vol.empty()) {
    const ShipVolume& V = H->vol;
    for (int y = (int)std::floor(V.lo.y) - 1; y <= (int)std::ceil(V.hi.y); y++)
      for (int z = (int)std::floor(V.lo.z) - 1; z <= (int)std::floor(V.hi.z) + 1; z++)
        for (int x = (int)std::floor(V.lo.x + 0.5f) - 1; x <= (int)std::floor(V.hi.x + 0.5f) + 1; x++) {
          const ivec3 at(x, H->deckY + y, z);
          const ShipHull::Cut& c = H->cut(at);
          boxes += c.boxes.size(); most = std::max(most, c.boxes.size());
          if (last.count({x, SHIP_DECK_Y + y, z})) continue;   // (one of the modules' own: as they laid it)
          if (!c.full) H->solid.insert(ShipHull::key(at.x, at.y, at.z));
        }
  }
  DQ_LOG("ship hull (realm %d): %zu rooms, %zu room cells, %zu solid cells, cut in %zu boxes (at most %zu a cell), %.1f ms", w.realm,
         H->vol.rooms.size() + H->vol.bays.size(), H->rooms.size(), H->solid.size(), boxes, most, (nowSeconds() - t0) * 1000);
  w.shipHull = std::move(H);
}

class ShipCollideSystem : public LevelSystem {
public:
  const char* name() const override { return "ship collide"; }
  void tick(Level& lv, double) override {
    // (once a second, and at once when a ship's realm opens without its hull)
    bool missing = false;
    if (World* w = lv.worldIfOpen(REALM_SHIP)) missing = !w->shipHull;
    if (--wait > 0 && !missing) return;
    wait = 20;
    shipHullUpkeep(lv);
  }
private:
  int wait = 0;
};

} // namespace

const ShipHull::Cut& ShipHull::cut(ivec3 c) const {
  std::lock_guard<std::mutex> lk(mx);
  auto [it, fresh] = cuts.try_emplace(key(c.x, c.y, c.z));
  Cut& C = it->second;
  if (!fresh) return C;
  const float hx0 = (float)c.x - 0.5f, hy0 = (float)(c.y - deckY), hz0 = (float)c.z;
  if (vol.empty() || hx0 > vol.hi.x || hx0 + 1 < vol.lo.x || hy0 > vol.hi.y || hy0 + 1 < vol.lo.y || hz0 > vol.hi.z || hz0 + 1 < vol.lo.z) return C;
  std::vector<Runs> col((size_t)N * N);
  std::vector<vec2> sp;
  bool anyOpen = false, allOpen = true;
  for (int k = 0; k < N; k++) for (int i = 0; i < N; i++) {
    vol.spans(hx0 + (i + 0.5f) / N, hz0 + (k + 0.5f) / N, sp);
    Runs& r = col[(size_t)(k * N + i)];
    columnRuns(sp, hy0, r);
    if (!(r.size() == 1 && r[0].first == 0 && r[0].second == Q)) anyOpen = true;
    if (!r.empty()) allOpen = false;
  }
  if (!anyOpen) return C;   // (whole: a cell clear of every room)
  C.full = false;
  if (allOpen) return C;    // (wholly in a room: nothing)
  struct Rect { int i0, i1, k0, k1; const Runs* r; };
  std::vector<Rect> done, prev, row;
  for (int k = 0; k < N; k++) {
    row.clear();
    for (int i = 0; i < N;) {
      const Runs& r = col[(size_t)(k * N + i)];
      int j = i;
      while (j + 1 < N && col[(size_t)(k * N + j + 1)] == r) j++;
      if (!r.empty()) {
        Rect q{i, j, k, k, &r};
        for (Rect& p : prev) if (p.r && p.i0 == i && p.i1 == j && *p.r == r) { q.k0 = p.k0; p.r = nullptr; break; }   // (the row before goes on)
        row.push_back(q);
      }
      i = j + 1;
    }
    for (const Rect& p : prev) if (p.r) done.push_back(p);
    prev.swap(row);
  }
  for (const Rect& p : prev) done.push_back(p);
  const float u = 16.f / N, v = 16.f / Q;
  for (const Rect& q : done) for (const auto& [a, b] : *q.r)
    C.boxes.push_back({q.i0 * u, a * v, q.k0 * u, (q.i1 + 1) * u, b * v, (q.k1 + 1) * u});
  return C;
}

void shipHullUpkeep(Level& lv) {
  if (World* w = lv.worldIfOpen(REALM_SHIP)) {
    ShipAssembly A;
    if (shipAssemblyOf(lv, A)) refresh(*w, A); else w->shipHull.reset();
  }
  for (const std::string& o : visitorOwners(lv)) {   // (a traveller's own ship: its realm laid out as the world's, at the same place)
    const int r = visitorRealmOf(lv, o);
    World* w = r >= 0 ? lv.worldIfOpen(r) : nullptr;
    ShipAssembly A;
    if (w && visitorAssembly(lv, o, A)) refresh(*w, A);
  }
}

bool shipHullAboard(Level& lv, const Player& p) {
  World* w = lv.worldIfOpen(p.realm);
  if (!w) return false;
  if (!w->shipHull && p.realm == REALM_SHIP) shipHullUpkeep(lv);   // (before its system's first tick)
  const std::shared_ptr<ShipHull> H = w->shipHull;
  if (!H) return false;
  // in its rooms as drawn: the feet just up, or the body's middle (what the cut cells leave you room to stand in)
  if (H->inside(p.pos + vec3(0, 0.1f, 0)) || H->inside(p.pos + vec3(0, p.h * 0.5f, 0))) return true;
  // over a room cell of the design: a room's volume runs on up to its ceiling, so a room cell under you with nothing
  // solid between it and you is the same room (on the roof outside, the ceiling's in between)
  const int x = ifloor(p.pos.x), z = ifloor(p.pos.z), fy = ifloor(p.pos.y + 0.1f);
  for (int y = fy; y >= fy - 6; y--) {
    const bool room = H->rooms.count(ShipHull::key(x, y, z)) != 0;
    if (y < fy && !room && w->getBlock(x, y, z) != AIR) return false;
    if (room) return true;
  }
  return false;
}

void registerShipCollide() {
  const Registry& R = reg();
  g_hull = R.blockId("sk_hull_cell"); g_glass = R.blockId("sk_glass_cell"); g_canopy = R.blockId("sk_canopy");
  for (BlockId b : {g_hull, g_glass, g_canopy}) if (b) setPlacedShapes(b, &hullCellBoxes);
  g_ownWay.assign(R.blocks.size(), 0);
  for (size_t b = 1; b < g_ownWay.size(); b++) {
    const BlockDef& d = R.block((BlockId)b);
    g_ownWay[b] = d.has("hull") || !R.tSolid[b] || (binfo((BlockId)b).f & BF::Climb) || d.has("trapdoor") ? 1 : 0;
  }
  setExtraBoxes(&hullExtraBoxes);
  registerLevelSystem([](Level&) { return std::make_shared<ShipCollideSystem>(); });
}

} // namespace dq
