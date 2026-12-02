// sim/ship_keel.cpp — the ship's keel and its build zone (space: ships you build; docs/research/SPACE_IDEAS_2.md f.2). The
// keel's Mk (data/space/keels.json) sets how far round the hull you may build: aboard, a block put down outside the zone is
// refused ("a bigger keel would allow it"). A keel kit (made at the fabricator) used aboard refits the keel one Mk up,
// and the ship grows by a fixed piece for its new Mk, whatever its design: Mk 2 opens a lower deck under the hull (a
// hold, a ladder down from a hatch in the deck), Mk 3 adds a wing to each side of it (a garden and a workshop). What's
// grown is built only into empty space, so nothing anyone built is lost.
#include "sim/ship.h"
#include "sim/content.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/events.h"
#include "sim/rooms.h"
#include "gen/ship_realm.h"
#include "core/registry.h"
#include "world/world.h"
#include "world/dims.h"
#include "common/fs.h"

namespace dq {

namespace {

struct Keel { int mk = 1; std::string name, kit, grows; int side = 3, below = 3, above = 4, ends = 4; };
const std::vector<Keel>& keels() {
  static const std::vector<Keel> K = [] {
    std::vector<Keel> v;
    if (auto kj = readJson(dataDir() / "space" / "keels.json"); kj && kj->contains("keels"))
      for (const json& k : (*kj)["keels"]) {
        Keel x; x.mk = k.value("mk", (int)v.size() + 1); x.name = k.value("name", std::string("Mk ") + std::to_string(x.mk));
        x.kit = k.value("kit", std::string()); x.grows = k.value("grows", std::string());
        if (k.contains("zone") && k["zone"].is_array() && k["zone"].size() == 4) { x.side = k["zone"][0]; x.below = k["zone"][1]; x.above = k["zone"][2]; x.ends = k["zone"][3]; }
        v.push_back(x);
      }
    if (v.empty()) v.push_back(Keel{});
    return v;
  }();
  return K;
}
json& rec(Level& lv) { json& d = lv.info.data["ship"]; if (!d.is_object()) d = json::object(); return d; }
const ShipLayout& lay(Level& lv) { return shipLayout(shipDesignOf(lv)); }

// ---- what grows ----
struct Grow {
  World& w; int base;
  BlockId wall, floor, glass, lamp;
  BlockId B(const char* k) const { const BlockId b = reg().blockId(k); return b ? b : reg().blockId("stone"); }
  bool empty(int x, int y, int z) const { return w.getBlock(x, base + y, z) == AIR; }
  void put(int x, int y, int z, BlockId b, u8 m = 0) { if (empty(x, y, z)) w.setBlock(x, base + y, z, b, m); }
  void force(int x, int y, int z, BlockId b, u8 m = 0) { w.setBlock(x, base + y, z, b, m); }
  // a closed box (its shell, into empty space only), lamps in its ceiling, windows down its long sides
  void room(ivec3 lo, ivec3 hi, bool windows) {
    for (int y = lo.y; y <= hi.y; y++) for (int z = lo.z; z <= hi.z; z++) for (int x = lo.x; x <= hi.x; x++) {
      const bool sx = x == lo.x || x == hi.x, sy = y == lo.y || y == hi.y, sz = z == lo.z || z == hi.z;
      if (!(sx || sy || sz)) continue;
      BlockId b = y == lo.y ? floor : wall;
      if (windows && sx && !sy && !sz && y == lo.y + 2 && (z - lo.z) % 3 == 1) b = glass;
      put(x, y, z, b);
    }
    for (int z = lo.z + 2; z <= hi.z - 2; z += 4) for (int x = lo.x + 2; x <= hi.x - 2; x += 4) force(x, hi.y, z, lamp);
  }
};

// the hatch: a deck cell near the middle with floor all round it, clear of the pad, the fabricator and the computer
bool findHatch(Level& lv, World& w, ivec3& at) {
  const ShipLayout& L = lay(lv);
  const int base = dimBase(DIM_OVERWORLD), D = SHIP_DECK_Y;
  const int cx = (L.lo.x + L.hi.x) / 2, cz = (L.lo.z + L.hi.z) / 2;
  int best = 1 << 30;
  for (int z = L.lo.z + 2; z <= L.hi.z - 2; z++) for (int x = L.lo.x + 2; x <= L.hi.x - 2; x++) {
    const int d = (x - cx) * (x - cx) + (z - cz) * (z - cz);
    if (d >= best) continue;
    if (std::abs(x - L.pad.x) <= 2 && std::abs(z - L.pad.z) <= 2) continue;
    bool ok = true;
    for (int dz = -1; dz <= 1 && ok; dz++) for (int dx = -1; dx <= 1 && ok; dx++) {
      if (!sealsAir(w, x + dx, base + D - 1, z + dz)) ok = false;   // floor all round
      if (w.getBlock(x + dx, base + D, z + dz) != AIR || w.getBlock(x + dx, base + D + 1, z + dz) != AIR) ok = false;   // room to stand
      const ivec3 c(x + dx, D, z + dz);
      if (c.x == L.fabricator.x && c.z == L.fabricator.z) ok = false;
      if (c.x == L.computer.x && c.z == L.computer.z) ok = false;
    }
    if (ok) { best = d; at = ivec3(x, D, z); }
  }
  return best < (1 << 30);
}

// the lower deck's place: under the hatch, its ceiling just under the hull's lowest block
struct Deck { ivec3 hatch, lo, hi; };
Deck deckOf(Level& lv, ivec3 hatch) {
  const ShipLayout& L = lay(lv);
  Deck d; d.hatch = hatch;
  const int ceil = std::min(L.lo.y - 1, SHIP_DECK_Y - 3), floor = ceil - 4;
  d.lo = ivec3(hatch.x - 5, floor, hatch.z - 7); d.hi = ivec3(hatch.x + 5, ceil, hatch.z + 7);
  return d;
}

void growLowerDeck(Level& lv, World& w, Grow& G, const Deck& d) {
  G.room(d.lo, d.hi, true);
  // the shaft: walled from the deck's ceiling up through the hull, a ladder up its middle and through the floor
  const ivec3 h = d.hatch;
  for (int y = d.hi.y; y <= SHIP_DECK_Y - 1; y++) for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) {
    if (dx == 0 && dz == 0) continue;
    if (y == SHIP_DECK_Y - 1) continue;   // (the deck's own floor round the hatch)
    if (!sealsAir(w, h.x + dx, G.base + y, h.z + dz)) G.force(h.x + dx, y, h.z + dz, G.wall);
  }
  const BlockId ladder = G.B("ladder");
  for (int y = d.lo.y + 1; y <= SHIP_DECK_Y - 1; y++) G.force(h.x, y, h.z, ladder, 0);   // (on the shaft's north wall)
  if (!sealsAir(w, h.x, G.base + d.lo.y + 1, h.z - 1)) G.force(h.x, d.lo.y + 1, h.z - 1, G.wall);   // (something for the foot of it to hang on)
  for (int y = d.lo.y + 2; y < d.hi.y; y++) if (!sealsAir(w, h.x, G.base + y, h.z - 1)) G.force(h.x, y, h.z - 1, G.wall);
  // the hold: chests and barrels down one long wall, a table, a sign
  const int F = d.lo.y + 1;
  for (int z = d.lo.z + 2; z <= d.lo.z + 5; z++) G.put(d.lo.x + 1, F, z, G.B("chest"), 1);
  for (int z = d.hi.z - 3; z <= d.hi.z - 2; z++) G.put(d.lo.x + 1, F, z, G.B("barrel"), 1);
  G.put(d.hi.x - 1, F, d.lo.z + 2, G.B("crafting_table"));
  G.put(d.hi.x - 1, F, d.lo.z + 3, G.B("furnace"), 3);
  const BlockId sign = reg().blockId("spruce_sign");
  if (sign && G.empty(h.x + 2, F + 1, d.lo.z + 1)) {
    G.force(h.x + 2, F + 1, d.lo.z + 1, sign, 0);
    w.setBlockEntity(h.x + 2, G.base + F + 1, d.lo.z + 1, json{{"type", "sign"}, {"lines", {"LOWER DECK", "the hold", "", ""}}});
  }
  (void)lv;
}

void growWings(Level& lv, World& w, Grow& G, const Deck& d) {
  const int F = d.lo.y + 1;
  const int hz = d.hatch.z;
  for (int s : {-1, 1}) {
    const int inner = s < 0 ? d.lo.x : d.hi.x, outer = inner + s * 7;
    const ivec3 lo(std::min(inner, outer), d.lo.y, hz - 4), hi(std::max(inner, outer), d.hi.y, hz + 4);
    G.room(lo, hi, false);
    G.force(inner, F, hz, AIR); G.force(inner, F + 1, hz, AIR);   // the doorway through the lower deck's wall
    const int x0 = std::min(inner, outer) + 1, x1 = std::max(inner, outer) - 1;
    if (s < 0) {   // the garden: grass and flowers under the lamps (life support, of a kind)
      const BlockId grass = G.B("grass"), flower[3] = {G.B("flower_red"), G.B("flower_yellow"), G.B("cornflower")};
      for (int z = lo.z + 1; z <= hi.z - 1; z++) for (int x = x0; x <= x1; x++) {
        if (x == inner + s) continue;   // (the way in stays clear)
        G.force(x, d.lo.y, z, grass);
        if ((x + z) % 3 == 0 && G.empty(x, F, z)) G.force(x, F, z, flower[(x * 7 + z) % 3]);
      }
    } else {   // the workshop
      G.put(x1, F, hz - 3, G.B("anvil"), 0);
      G.put(x1, F, hz - 1, G.B("smithing_table"));
      G.put(x1, F, hz + 1, G.B("blast_furnace"), 3);
      G.put(x1, F, hz + 3, G.B("crafting_table"));
    }
  }
  (void)lv; (void)w;
}

struct KeelSystem : LevelSystem {
  EventBus* bus = nullptr; int hPlace = 0;
  explicit KeelSystem(Level& lv) {
    bus = lv.events;
    if (!bus) return;
    Level* L = &lv;
    // aboard, a block put down outside the hull zone is refused
    hPlace = bus->on("blockPlace", [L](const json& a) {
      if (!a.is_array() || a.size() < 4 || !a[1].is_number_integer() || !a[2].is_number_integer() || !a[3].is_number_integer()) return true;
      Player* p = findPlayer(*L, a[0].is_string() ? a[0].get<std::string>() : "");
      if (!p || p->realm != REALM_SHIP || p->creative()) return true;
      const ivec3 at(a[1].get<int>(), a[2].get<int>(), a[3].get<int>());
      if (shipInZone(*L, at)) return true;
      L->fx->message(p->id, "Outside the hull zone: a bigger keel would allow it");
      return false;
    }, 50);
  }
  ~KeelSystem() override { if (bus) bus->off(hPlace); }
  const char* name() const override { return "ship keel"; }
};

}  // namespace

int shipKeel(Level& lv) { return std::clamp(rec(lv).value("keel", 1), 1, (int)keels().size()); }
int shipKeelMax() { return (int)keels().size(); }

void shipZone(Level& lv, ivec3& lo, ivec3& hi) {
  const ShipLayout& L = lay(lv);
  const Keel& k = keels()[shipKeel(lv) - 1];
  const int base = dimBase(DIM_OVERWORLD);
  lo = L.lo - ivec3(k.side, k.below, k.ends); hi = L.hi + ivec3(k.side, k.above, k.ends);
  lo.y += base; hi.y += base;
}
bool shipInZone(Level& lv, ivec3 p) {
  ivec3 lo, hi; shipZone(lv, lo, hi);
  return p.x >= lo.x && p.y >= lo.y && p.z >= lo.z && p.x <= hi.x && p.y <= hi.y && p.z <= hi.z;
}

bool shipRefit(Level& lv, Player* p, int mk) {
  auto say = [&](const std::string& m, const char* tone = "") { if (p) lv.fx->message(p->id, m, tone); };
  const int now = shipKeel(lv);
  if (mk > shipKeelMax()) { say("No keel of that Mk"); return false; }
  if (mk <= now) { say("The keel is Mk " + std::to_string(now) + " already"); return false; }
  if (mk != now + 1) { say("The keel must be refitted one Mk at a time: Mk " + std::to_string(now + 1) + " first"); return false; }
  // (retired: a ship grows by its modules now, fitted at a station's ship workshop: sim/ship_builder.h; the rooms a keel
  // grew before stay where they are; the rule keelGrowth brings it back, for tests)
  if (!lv.info.rules.is_object() || !lv.info.rules.value("keelGrowth", false)) {
    say("Keels don't grow rooms any more: take your ship to a station's ship workshop and fit a module (a hab, a cargo hold, wings)");
    return false;
  }
  World& w = lv.world(REALM_SHIP);
  ivec3 hatch;
  json& R = rec(lv);
  if (R.contains("hatch") && R["hatch"].is_array() && R["hatch"].size() == 3) hatch = ivec3(R["hatch"][0].get<int>(), R["hatch"][1].get<int>(), R["hatch"][2].get<int>());
  else if (!findHatch(lv, w, hatch)) { say("No clear floor near the middle of the deck for a hatch: clear some room and try again"); return false; }
  const ShipLayout& L = lay(lv);
  const ivec3 probe(hatch.x, dimBase(DIM_OVERWORLD) + L.lo.y - 8, hatch.z);
  if (!w.isLoaded(probe.x - 12, probe.y, probe.z - 8) || !w.isLoaded(probe.x + 12, probe.y, probe.z + 8)) { say("The hull isn't all here yet: try again in a moment"); return false; }
  Grow G{w, dimBase(DIM_OVERWORLD), w.getBlock(0, 0, 0), 0, 0, 0};
  G.wall = G.B(L.hullBlock.c_str()); G.floor = G.B("polished_andesite"); G.glass = G.B("glass"); G.lamp = G.B("sea_lantern");
  const Deck d = deckOf(lv, hatch);
  const std::string grows = keels()[mk - 1].grows;
  if (grows == "lowerDeck") growLowerDeck(lv, w, G, d);
  else if (grows == "wings") growWings(lv, w, G, d);
  R["keel"] = mk; R["hatch"] = {hatch.x, hatch.y, hatch.z};
  R["lowerDeck"] = {d.lo.x, d.lo.y, d.lo.z, d.hi.x, d.hi.y, d.hi.z};   // (band-local; its wings are 7 out from each side)
  say("The keel is refitted: " + keels()[mk - 1].name + (grows == "lowerDeck" ? ". A lower deck opens under the hull: the ladder's in the hatch by the middle of the deck." :
                                                          grows == "wings" ? ". The lower deck grows a wing to each side: a garden and a workshop." : "."), "rare");
  if (p) lv.fx->sound("ship_repair_done", p->pos, 24, 0.9f, 0.85f);   // (the welders and the new section humming up)
  return true;
}

// a keel kit used aboard
bool keelKitUse(UseCtx& u) {
  Player& p = u.p;
  const ItemDef* held = !p.held().empty() ? reg().item(p.held().id) : nullptr;
  if (!held || !held->has("keelKit")) return false;
  Level& lv = u.lv;
  if (p.realm != REALM_SHIP) return false;   // (elsewhere it does nothing, and takes no click from anything else)
  if (lv.isRemote()) return true;
  const int mk = held->props.value("keelKit", 0);
  if (shipRefit(lv, &p, mk) && !p.creative()) { p.held().n--; if (p.held().n <= 0) p.held().clear(); }
  return true;
}

void registerShipKeel() {
  registerLevelSystem([](Level& lv) -> std::shared_ptr<LevelSystem> { return std::make_shared<KeelSystem>(lv); });
}

} // namespace dq
