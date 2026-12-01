// gen/ship_realm.cpp — the ship you start aboard (space, stage 2; world type "ship", the side realm REALM_SHIP): open space
// all round, and in it the starter ship, built where the realm's chunks are made (like a structure: what you change in it
// is saved as any land you change). A small scout ship, its nose to the north (-z): a glass canopy over the cockpit, a
// cabin with the teleporter pad in its deck, a bunk, a locker and the things to make and cook with, and an engine room
// behind; some of its lights out and its engines cold (sim/ship.cpp: what's broken, and the beam down).
#include "gen/dimgens.h"
#include "gen/ship_realm.h"
#include "core/registry.h"
#include "common/fs.h"
#include "core/itemstack.h"
#include <map>
#include <tuple>

namespace dq {

namespace {

struct Cell { BlockId id = AIR; u8 meta = 0; };
using Key = std::tuple<int, int, int>;

struct ShipPlan {
  std::map<Key, Cell> cells;
  std::map<Key, json> entities;
  int x0 = 0, x1 = 0, y0 = 0, y1 = 0, z0 = 0, z1 = 0;
};

const ShipPlan& plan() {
  static const ShipPlan P = [] {
    ShipPlan p;
    const Registry& R = reg();
    auto B = [&](const char* k) { const BlockId b = R.blockId(k); return b ? b : R.blockId("stone"); };
    const BlockId hull = B("light_gray_concrete"), trim = B("gray_concrete"), deck = B("polished_andesite"), keel = B("iron_block");
    const BlockId canopy = B("light_blue_stained_glass"), window = B("glass"), lamp = B("sea_lantern"), deadLamp = B("redstone_lamp");
    const BlockId rust = B("oxidized_copper"), copper = B("cut_copper"), bars = B("iron_bars");
    auto set = [&](int x, int y, int z, BlockId id, u8 m = 0) { p.cells[{x, y, z}] = Cell{id, m}; };
    const int F = SHIP_DECK_Y - 1, TOP = SHIP_DECK_Y + 4;   // the deck's blocks; the roof
    // the hull's half-width along its length: a tapered nose, the body, the engine room's stern
    auto half = [](int z) { return z <= -10 ? 1 : z == -9 ? 2 : z == -8 ? 3 : z >= 10 ? 3 : 4; };
    for (int z = -10; z <= 10; z++) {
      const int hw = half(z);
      for (int x = -hw; x <= hw; x++) {
        set(x, F - 1, z, std::abs(x) <= 1 ? keel : trim);   // the keel under the deck
        set(x, F, z, std::abs(x) == hw || z == -10 || z == 10 ? trim : deck);
        set(x, TOP, z, z <= -8 ? canopy : std::abs(x) == hw ? trim : hull);
      }
      for (int y = F + 1; y < TOP; y++) {
        for (int x : {-hw, hw}) {
          const bool win = (z == -4 || z == 0 || z == 4) && (y == SHIP_DECK_Y + 1 || y == SHIP_DECK_Y + 2);
          set(x, y, z, z <= -8 ? canopy : win ? window : y == F + 1 ? trim : hull);
        }
        if (z == -10 || z == 10) for (int x = -hw + 1; x < hw; x++) set(x, y, z, z == -10 ? canopy : rust);   // the canopy's front; the stern's plate
      }
    }
    // a window in the cockpit's deck: the world below, turning
    for (int x = -1; x <= 1; x++) for (int z = -7; z <= -5; z++) if (!(x == 0 && z == -7)) set(x, F, z, canopy);
    // a bulkhead between the cabin and the engine room, an open way through its middle
    for (int x = -3; x <= 3; x++) for (int y = SHIP_DECK_Y; y < TOP; y++) if (std::abs(x) > 1 || y == SHIP_DECK_Y + 3) set(x, y, 6, hull);
    // the cockpit: the pilot's seat facing the canopy, the console either side of it (its screens dark)
    set(0, SHIP_DECK_Y, -7, B("spruce_chair"), 2);
    set(-1, SHIP_DECK_Y, -8, B("observer"), 2); set(1, SHIP_DECK_Y, -8, B("observer"), 2); set(0, SHIP_DECK_Y, -9, B("lectern"), 2);
    // the cabin: the teleporter pad in the deck's middle, the locker, a bunk, a workbench and a stove, the lights
    set(0, SHIP_DECK_Y, 0, B("teleporter_pad"));
    set(-3, SHIP_DECK_Y, 2, B("chest"), 1);
    set(-3, SHIP_DECK_Y, -2, B("crafting_table")); set(-3, SHIP_DECK_Y, -1, B("furnace"), 1);
    set(3, SHIP_DECK_Y, 2, B("white_bed"), 0); set(3, SHIP_DECK_Y, 3, B("white_bed"), 4);   // (foot, head)
    set(3, SHIP_DECK_Y, -2, B("barrel"), 3);
    (void)lamp;
    for (auto& l : SHIP_LAMPS) set(l[0], TOP, l[1], deadLamp);   // (on emergency power: every lamp dark; sim/ship.cpp lights them)
    for (auto& e : SHIP_EMERGENCY) set(e[0], SHIP_DECK_Y, e[1], B("redstone_torch"));   // the emergency lights, red
    // the main breaker in the engine room's wall, a sign by it; the status board on the bridge
    set(SHIP_BREAKER[0], SHIP_BREAKER[1], SHIP_BREAKER[2], B("breaker_panel"), 3);
    set(-3, SHIP_DECK_Y, 7, B("spruce_sign"), 4);
    p.entities[{-3, SHIP_DECK_Y, 7}] = json{{"type", "sign"}, {"lines", {"MAIN BREAKER", "use to throw", "", ""}}};
    set(SHIP_STATUS[0], SHIP_STATUS[1], SHIP_STATUS[2], B("spruce_sign"), 8);
    { const char* L[4]; shipStatusLines(false, L); p.entities[{SHIP_STATUS[0], SHIP_STATUS[1], SHIP_STATUS[2]}] = json{{"type", "sign"}, {"lines", {L[0], L[1], L[2], L[3]}}}; }
    // the engine room: the drive cold and green with age behind its grating, the fuel tank, the reactor housing
    for (int x = -1; x <= 1; x++) { set(x, SHIP_DECK_Y, 9, rust); set(x, SHIP_DECK_Y + 1, 9, rust); set(x, SHIP_DECK_Y + 2, 9, copper); }
    set(-2, SHIP_DECK_Y, 8, bars); set(2, SHIP_DECK_Y, 8, bars);
    set(-3, SHIP_DECK_Y, 8, B("cauldron")); set(3, SHIP_DECK_Y, 8, B("blast_furnace"), 3);
    // the thrusters out behind
    for (int x : {-2, 0, 2}) { set(x, SHIP_DECK_Y, 11, rust); set(x, SHIP_DECK_Y + 1, 11, copper); }
    // the burnt-out panels: where each system failed (data/space/repairs.json; sim/ship.cpp mends them)
    if (auto rj = readJson(dataDir() / "space" / "repairs.json")) if (rj->contains("repairs") && (*rj)["repairs"].is_array())
      for (const json& r : (*rj)["repairs"]) if (r.contains("spot") && r["spot"].is_array() && r["spot"].size() == 3)
        set(r["spot"][0].get<int>(), r["spot"][1].get<int>(), r["spot"][2].get<int>(), B("ship_fault"));
    // the locker: what's left aboard
    {
      json items = json::array(); for (int i = 0; i < 27; i++) items.push_back(nullptr);
      int n = 0;
      for (auto& [k, c] : std::vector<std::pair<const char*, int>>{{"torch", 16}, {"bread", 8}, {"apple", 4}, {"string", 6}, {"stick", 8}})
        if (R.item(k)) items[n++] = ItemStack(k, c).toJson();
      p.entities[{-3, SHIP_DECK_Y, 2}] = json{{"type", "chest"}, {"items", items}};
    }
    p.x0 = p.y0 = p.z0 = 1 << 20; p.x1 = p.y1 = p.z1 = -(1 << 20);
    for (auto& [k, c] : p.cells) { auto [x, y, z] = k; p.x0 = std::min(p.x0, x); p.x1 = std::max(p.x1, x); p.y0 = std::min(p.y0, y); p.y1 = std::max(p.y1, y); p.z0 = std::min(p.z0, z); p.z1 = std::max(p.z1, z); }
    return p;
  }();
  return P;
}

class ShipRealmGen : public DimGenerator {
public:
  void generate(Chunk& c) override {
    const ShipPlan& P = plan();
    const int bx = c.cx * 16, bz = c.cz * 16;
    if (bx > P.x1 || bx + 15 < P.x0 || bz > P.z1 || bz + 15 < P.z0) return;
    for (auto& [k, cell] : P.cells) {
      auto [x, y, z] = k;
      if (x < bx || x > bx + 15 || z < bz || z > bz + 15) continue;
      c.set(x - bx, y, z - bz, cell.id, cell.meta);
    }
    for (auto& [k, e] : P.entities) {
      auto [x, y, z] = k;
      if (x < bx || x > bx + 15 || z < bz || z > bz + 15) continue;
      c.blockEntities[colIdx(x - bx, y, z - bz)] = e;
    }
  }
  void sample(int wx, int wz, ColumnSample& s) const override {
    const ShipPlan& P = plan();
    s = ColumnSample();
    s.height = (wx >= P.x0 && wx <= P.x1 && wz >= P.z0 && wz <= P.z1) ? (i16)(SHIP_DECK_Y + 4) : (i16)-1;
  }
  int spawnHeight(int, int) const override { return SHIP_DECK_Y; }
};

}  // namespace

void registerShipWorldGen() {
  WorldGen::registerType("ship", [](int d, const WorldGenOptions&) -> std::unique_ptr<DimGenerator> {
    if (d == DIM_OVERWORLD) return std::make_unique<ShipRealmGen>();
    return std::make_unique<VoidGen>();
  });
}

} // namespace dq
