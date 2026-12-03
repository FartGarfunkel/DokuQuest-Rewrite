// sim/ship_commission.cpp — a ship of your own (space: ships you build; docs/research/SPACE_IDEAS_2.md f.2). Build a hull
// anywhere on a world round a Ship Keel block, then use the keel: it surveys what's joined to it (everything built, not the
// land under it) and says what's still wanted: a teleporter pad, the breaker panel, a fuel tank, the navigation table, and a
// sealed cabin round the pad. Use it again within ten seconds and the ship is commissioned: your old ship is broken down for
// scrap, and the hull you built lifts away into orbit over this world in its place, everything in it as it was (chests and
// their contents, computers, signs). The ship's systems run from your hull's own pad, breaker, tank and lights from then on
// (its layout kept in the ship's record: gen/ship_realm.h customLayoutFromJson).
#include "sim/ship.h"
#include "sim/content.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/rooms.h"
#include "gen/ship_realm.h"
#include "gen/space_bodies.h"
#include "core/registry.h"
#include "world/world.h"
#include "world/dims.h"
#include <deque>
#include <map>
#include <set>
#include <tuple>
#include <unordered_map>

namespace dq {

namespace {

constexpr int SPAN_X = 20, SPAN_Y = 14, SPAN_Z = 24, HULL_MAX_BLOCKS = 4000;
using Cell = std::tuple<int, int, int>;
struct Part { BlockId id; u8 meta; json entity; };
struct Survey {
  std::map<Cell, Part> cells;          // world positions
  bool tooBig = false;
  ivec3 pad{0, -1000, 0}, breaker{0, -1000, 0}, tank{0, -1000, 0}, nav{0, -1000, 0}, fab{0, -1000, 0}, comp{0, -1000, 0}, sign{0, -1000, 0}, stand{0};
  std::vector<ivec3> lamps;
  bool sealed = false, standOk = false;
  std::string missing;
};

bool built(const BlockDef& d, BlockId id) {   // (what was built, not the land: natural blocks and liquids stay behind)
  return id != AIR && !d.has("natural") && !d.has("terrain") && !reg().tLiquid[id] && !d.has("shipKeel");
}

Survey survey(World& w, ivec3 keel) {
  Survey S;
  const Registry& R = reg();
  std::deque<ivec3> q; std::set<Cell> seen;
  static const ivec3 N[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
  for (const ivec3& n : N) { const ivec3 c = keel + n; q.push_back(c); seen.insert({c.x, c.y, c.z}); }
  while (!q.empty()) {
    const ivec3 c = q.front(); q.pop_front();
    if (!w.isLoaded(c.x, c.y, c.z)) continue;
    const BlockId id = w.getBlock(c.x, c.y, c.z);
    const BlockDef& d = R.block(id);
    if (!built(d, id)) continue;
    if ((int)S.cells.size() >= HULL_MAX_BLOCKS) { S.tooBig = true; break; }
    const json* e = w.blockEntity(c.x, c.y, c.z);
    S.cells[{c.x, c.y, c.z}] = Part{id, w.getMeta(c.x, c.y, c.z), e ? *e : json()};
    if (d.has("teleporter") && S.pad.y < -100) S.pad = c;
    if (d.has("breakerPanel")) S.breaker = c;
    if (d.has("fuelTank")) S.tank = c;
    if (d.key == "nav_table") S.nav = c;
    if (d.has("fabricator")) S.fab = c;
    if (d.has("computer")) S.comp = c;
    if (d.key.find("sign") != std::string::npos && S.sign.y < -100) S.sign = c;
    if (d.key == "strip_light") S.lamps.push_back(c);
    for (const ivec3& n : N) {
      const ivec3 m = c + n;
      if (std::abs(m.x - keel.x) > SPAN_X || std::abs(m.y - keel.y) > SPAN_Y || std::abs(m.z - keel.z) > SPAN_Z) continue;
      if (seen.insert({m.x, m.y, m.z}).second) q.push_back(m);
    }
  }
  // where you'll stand beside the pad: two cells of nothing built, on something built
  auto at = [&](ivec3 c) -> const Part* { auto it = S.cells.find({c.x, c.y, c.z}); return it == S.cells.end() ? nullptr : &it->second; };
  auto open = [&](ivec3 c) { const Part* p = at(c); return !p || !R.tSolid[p->id]; };
  if (S.pad.y > -100) for (const ivec3& o : {ivec3(0, 0, 1), ivec3(0, 0, -1), ivec3(1, 0, 0), ivec3(-1, 0, 0)}) {
    const ivec3 c = S.pad + o;
    if (open(c) && open(c + ivec3(0, 1, 0)) && at(c - ivec3(0, 1, 0)) && R.tSolid[at(c - ivec3(0, 1, 0))->id]) { S.stand = o; S.standOk = true; break; }
  }
  // the cabin round the pad sealed, by the hull alone (nothing of the land under it, out in space)
  if (S.standOk) {
    std::deque<ivec3> f; std::set<Cell> in; const ivec3 s0 = S.pad + S.stand + ivec3(0, 1, 0);
    f.push_back(s0); in.insert({s0.x, s0.y, s0.z});
    bool leak = false;
    while (!f.empty() && !leak) {
      const ivec3 c = f.front(); f.pop_front();
      for (const ivec3& n : N) {
        const ivec3 m = c + n;
        if (in.count({m.x, m.y, m.z})) continue;
        if (std::abs(m.x - keel.x) > SPAN_X + 1 || std::abs(m.y - keel.y) > SPAN_Y + 1 || std::abs(m.z - keel.z) > SPAN_Z + 1 || (int)in.size() > ROOM_MAX_CELLS) { leak = true; break; }
        if (const Part* p = at(m)) {
          u8 lower = p->meta;
          if (const Part* below = at(m - ivec3(0, 1, 0)); below && below->id == p->id && (p->meta & 16)) lower = below->meta;
          if (blockSealsAir(p->id, p->meta, lower)) continue;
        }
        in.insert({m.x, m.y, m.z}); f.push_back(m);
      }
    }
    S.sealed = !leak;
  }
  auto need = [&](bool ok, const char* what) { if (!ok) S.missing += std::string(S.missing.empty() ? "" : ", ") + what; };
  need(S.pad.y > -100, "a teleporter pad");
  need(S.pad.y < -100 || S.standOk, "room to stand beside the pad");
  // (no breaker panel needed: the ship's mind brings the power up; one built still works)
  need(S.tank.y > -100, "a fuel tank");
  need(S.nav.y > -100, "a navigation table");
  need(S.pad.y < -100 || !S.standOk || S.sealed, "a sealed cabin round the pad");
  return S;
}

std::unordered_map<u32, std::pair<double, ivec3>> g_armed;   // (a keel surveyed and ready: when, which)

}  // namespace

bool shipKeelUse(UseCtx& u) {
  if (!u.hasHit() || !reg().block(u.world().getBlock(u.hit.x, u.hit.y, u.hit.z)).has("shipKeel")) return false;
  Level& lv = u.lv; Player& p = u.p;
  if (lv.isRemote()) return true;
  if (p.realm == REALM_SHIP || isStationRealm(p.realm)) { lv.fx->message(p.id, "Build your new ship round the keel on a world, not aboard"); return true; }
  json& rec = lv.info.data["ship"];
  if (!rec.is_object() || rec.value("level", 0) < 7) { lv.fx->message(p.id, "Your ship's systems must be mended first (through the navigation core): a new hull takes them over"); return true; }
  if (rec.contains("travel")) { lv.fx->message(p.id, "Your ship is under way: wait till it's in orbit"); return true; }
  if (rec.contains("commission")) { lv.fx->message(p.id, "A ship is being commissioned already"); return true; }
  World& w = u.world();
  const Survey S = survey(w, u.hit);
  const double now = lv.info.day * (double)DAY_LEN + lv.info.time;
  auto armed = g_armed.find(p.id);
  const bool ready = S.missing.empty() && !S.tooBig;
  if (S.tooBig) { lv.fx->message(p.id, "Too much is joined to the keel: " + std::to_string(HULL_MAX_BLOCKS) + " blocks at most, within " + std::to_string(SPAN_X) + " to each side, " + std::to_string(SPAN_Z) + " fore and aft"); return true; }
  if (!ready) {
    lv.fx->message(p.id, "The hull: " + std::to_string(S.cells.size()) + " blocks joined to the keel. Still wanted: " + S.missing, "warn");
    g_armed.erase(p.id);
    return true;
  }
  if (armed == g_armed.end() || armed->second.second != u.hit || now - armed->second.first > 10 || now < armed->second.first) {
    g_armed[p.id] = {now, u.hit};
    lv.fx->message(p.id, "The hull: " + std::to_string(S.cells.size()) + " blocks, every system in it, the cabin sealed. Use the keel again to commission it: your old ship will be broken down for scrap.", "rare");
    lv.fx->sound("ship_ui_confirm", p.pos, 10, 0.8f);
    return true;
  }
  g_armed.erase(p.id);
  // commission: the hull's blocks, moved so its pad sits where every ship's pad sits; the layout from its parts
  const ivec3 off = ivec3(0, SHIP_DECK_Y, 0) - S.pad;
  json cells = json::array();
  ivec3 lo(1 << 20), hi(-(1 << 20));
  for (auto& [k, part] : S.cells) {
    auto [x, y, z] = k;
    const ivec3 r = ivec3(x, y, z) + off;
    lo = glm::min(lo, r); hi = glm::max(hi, r);
    json c = json::array({r.x, r.y, r.z, reg().block(part.id).key, part.meta});
    if (!part.entity.is_null()) c.push_back(part.entity);
    cells.push_back(std::move(c));
  }
  ShipLayout L;
  L.name = "Your Ship"; L.pad = S.pad + off; L.standOff = S.stand; L.breaker = S.breaker + off;
  L.status = S.sign.y > -100 ? S.sign + off : ivec3(0, -1000, 0);
  L.fabricator = S.fab.y > -100 ? S.fab + off : ivec3(0, -1000, 0);
  L.computer = S.comp.y > -100 ? S.comp + off : ivec3(0, -1000, 0);
  L.lo = lo; L.hi = hi; L.hullBlock = "hull_plate"; L.litLamp = "strip_light";
  for (const ivec3& l : S.lamps) L.lamps.push_back(l + off);
  L.mainLamps = (int)L.lamps.size();
  L.faults["drive"] = L.breaker; L.faults["tank"] = S.tank + off;   // (in flight: a shorted coil at the breaker panel, a leak at the tank)
  // off the world: the hull lifted (the land under it stays)
  for (auto& [k, part] : S.cells) { auto [x, y, z] = k; if (part.entity.is_object()) w.setBlockEntity(x, y, z, nullptr); w.setBlock(x, y, z, AIR); }
  const BlockId keel = w.getBlock(u.hit.x, u.hit.y, u.hit.z); (void)keel;
  w.setBlock(u.hit.x, u.hit.y, u.hit.z, AIR);   // (the keel goes with it)
  const BodyCard* body = bodyOfRealm(p.realm);
  rec["commission"] = {{"cells", cells}, {"layout", customLayoutToJson(L)}, {"orbit", body ? body->key : std::string("home")}, {"by", p.id}};
  lv.fx->message(p.id, "The keel takes hold: your hull lifts away into orbit, and your old ship is broken down for scrap. Beam aboard with the ship's beacon.", "rare");
  for (int k = 0; k < 6; k++) lv.fx->particles("end_mote", vec3(u.hit) + vec3(0.5f, 0.5f + k, 0.5f), 12);
  lv.fx->sound("ship_liftoff", vec3(u.hit) + vec3(0.5f), 64, 1);   // (the hull lifting away into orbit)
  return true;
}

// the commission carried out aboard: once the ship's realm has its chunks (the old hull's and the new one's), the old
// cleared away, the new written in, the crew aboard set beside the new pad, the record saying it's custom
void commissionTick(Level& lv) {
  json& rec = lv.info.data["ship"];
  if (!rec.is_object() || !rec.contains("commission")) return;
  World& w = lv.world(REALM_SHIP);
  const int base = dimBase(DIM_OVERWORLD);
  const json& C = rec["commission"];
  ivec3 olo, ohi; shipZone(lv, olo, ohi);   // (the old hull and all round it the keel allowed)
  ShipLayout NL = customLayoutFromJson(C["layout"]);
  const ivec3 nlo(NL.lo.x, NL.lo.y + base, NL.lo.z), nhi(NL.hi.x, NL.hi.y + base, NL.hi.z);
  const ivec3 lo = glm::min(olo, nlo), hi = glm::max(ohi, nhi);
  bool ready = true;
  for (int cz = (lo.z >> 4) - 1; cz <= (hi.z >> 4) + 1; cz++) for (int cx = (lo.x >> 4) - 1; cx <= (hi.x >> 4) + 1; cx++)
    if (!w.chunk(DIM_OVERWORLD, cx, cz)) { w.requestChunk(DIM_OVERWORLD, cx, cz, 1000); ready = false; }
  if (!ready) return;
  // the old ship broken down: everything in its zone cleared (its scrap to whoever commissioned the new one)
  int scrap = 0;
  for (int y = olo.y; y <= ohi.y; y++) for (int z = olo.z; z <= ohi.z; z++) for (int x = olo.x; x <= ohi.x; x++) {
    if (w.getBlock(x, y, z) == AIR) continue;
    if (w.blockEntity(x, y, z)) w.setBlockEntity(x, y, z, nullptr);
    w.setBlock(x, y, z, AIR); scrap++;
  }
  // the new hull written in
  for (const json& c : C["cells"]) {
    const BlockId id = reg().blockId(c[3].get<std::string>());
    if (!id) continue;
    w.setBlock(c[0].get<int>(), c[1].get<int>() + base, c[2].get<int>(), id, (u8)c[4].get<int>());
    if (c.size() > 5 && c[5].is_object()) w.setBlockEntity(c[0].get<int>(), c[1].get<int>() + base, c[2].get<int>(), c[5]);
  }
  rec["design"] = "custom"; rec["custom"] = C["layout"];
  rec["orbit"] = C.value("orbit", std::string("home"));
  rec["keel"] = 1; rec.erase("hatch"); rec.erase("lowerDeck"); rec.erase("fault"); rec["lampsOff"] = false;
  const u32 by = C.value("by", 0u);
  rec.erase("commission");
  setCustomShipLayout(NL);
  shipDesignOf(lv);   // (the layout's set from the record from now on)
  const vec3 stand = NL.stand() + vec3(0, (float)base, 0);
  for (auto& e : lv.entities()) if (e && !e->removed && e->isPlayer() && e->realm == REALM_SHIP) {
    e->pos = stand; e->prevPos = stand; e->vel = vec3(0);
    lv.fx->message(e->id, "The ship around you comes apart and another takes its place: the crew's own.", "rare");
  }
  if (Entity* p = lv.entity(by); p && p->isPlayer()) {
    static_cast<Player*>(p)->give(ItemStack("ship_scrap", std::min(64, 8 + scrap / 40)));
    lv.fx->message(by, "Your ship is in orbit. The old one came to " + std::to_string(std::min(64, 8 + scrap / 40)) + " pieces of scrap. Its beacon brings you aboard.", "good");
  }
}

} // namespace dq
