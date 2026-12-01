// gen/station_realm.cpp — the waystation in home orbit (space, stage 5; docs/research/SPACE_IDEAS_2.md e,
// PLANETS_FUEL_TRAVEL_NOTES.md 7.10): world type "station", the side realm REALM_STATION, reached once the ship's navigation
// core is mended. Built where its chunks are made, like the ship. A concourse under a glass dome, and four arms off it:
//   north   the docking room: the teleporter pad you arrive on, a long window out to space, the shipyard's console
//   east    the fuel depot: the depot's counter (fuel cells for emeralds, raw fuel bought), two refineries, the tanks
//   south   the med bay: its console (heals you, clears your radiation), beds
//   west    the workshop and the trade room: a fabricator anyone may use, the trade terminal
// Sealed all round (its air is the ship's kind: sim/suit.h), white plating, sea-green trim, lit by sea lanterns.
#include "gen/dimgens.h"
#include "gen/station_realm.h"
#include "core/registry.h"
#include <map>
#include <tuple>

namespace dq {

namespace {

constexpr int D = STATION_DECK_Y, F = STATION_DECK_Y - 1;

struct Built {
  std::map<std::tuple<int, int, int>, std::pair<BlockId, u8>> cells;
  std::map<std::tuple<int, int, int>, json> entities;
  ivec3 lo{1 << 20}, hi{-(1 << 20)};
};

const Built& station() {
  static const Built S = [] {
    Built b;
    const Registry& R = reg();
    auto B = [&](const char* k) { const BlockId id = R.blockId(k); return id ? id : R.blockId("stone"); };
    auto set = [&](int x, int y, int z, BlockId id, u8 m = 0) { b.cells[{x, y, z}] = {id, m}; };
    auto at = [&](int x, int y, int z) -> BlockId { auto it = b.cells.find({x, y, z}); return it == b.cells.end() ? 0 : it->second.first; };
    const BlockId wall = B("white_concrete"), trim = B("prismarine_bricks"), deck = B("smooth_quartz"), glass = B("light_blue_stained_glass"),
                  window = B("glass"), lamp = B("sea_lantern"), keel = B("iron_block");
    // a sealed box room: floor and keel, walls, roof (glass where asked), lamps in the roof
    auto room = [&](int x0, int x1, int z0, int z1, int h, bool dome) {
      for (int z = z0; z <= z1; z++) for (int x = x0; x <= x1; x++) {
        const bool edge = x == x0 || x == x1 || z == z0 || z == z1;
        set(x, F - 1, z, keel);
        set(x, F, z, edge ? trim : deck);
        const int cx = (x0 + x1) / 2, cz = (z0 + z1) / 2;
        const bool g = dome && std::abs(x - cx) <= (x1 - x0) / 2 - 2 && std::abs(z - cz) <= (z1 - z0) / 2 - 2;
        set(x, D + h, z, g ? glass : edge ? trim : ((x - cx) % 4 == 0 && (z - cz) % 4 == 0 ? lamp : wall));
        if (edge) for (int y = D; y < D + h; y++) set(x, y, z, y == D ? trim : y == D + h - 1 ? trim : wall);
      }
    };
    auto door = [&](int x, int z) { for (int y = D; y < D + 3; y++) set(x, y, z, AIR); };
    auto corridorX = [&](int x0, int x1) {   // along x, z -2..2, a passage z -1..1
      for (int x = x0; x <= x1; x++) for (int z = -2; z <= 2; z++) {
        set(x, F - 1, z, keel); set(x, F, z, std::abs(z) == 2 ? trim : deck);
        set(x, D + 4, z, std::abs(z) == 2 ? trim : (x % 3 == 0 ? lamp : wall));
        if (std::abs(z) == 2) for (int y = D; y < D + 4; y++) set(x, y, z, y == D + 1 || y == D + 2 ? window : wall);
      }
    };
    auto corridorZ = [&](int z0, int z1) {
      for (int z = z0; z <= z1; z++) for (int x = -2; x <= 2; x++) {
        set(x, F - 1, z, keel); set(x, F, z, std::abs(x) == 2 ? trim : deck);
        set(x, D + 4, z, std::abs(x) == 2 ? trim : (z % 3 == 0 ? lamp : wall));
        if (std::abs(x) == 2) for (int y = D; y < D + 4; y++) set(x, y, z, y == D + 1 || y == D + 2 ? window : wall);
      }
    };
    // the concourse under its dome
    room(-8, 8, -8, 8, 7, true);
    // the arms: corridors out, a room at each end
    corridorZ(-15, -9); room(-6, 6, -26, -16, 5, false);   // north: docking
    corridorX(9, 15); room(16, 26, -6, 6, 5, false);       // east: fuel depot
    corridorZ(9, 15); room(-6, 6, 16, 26, 5, false);       // south: med bay
    corridorX(-15, -9); room(-26, -16, -6, 6, 5, false);   // west: workshop and trade
    // doorways through the walls the corridors meet (and the corridors' own ends)
    for (int x = -1; x <= 1; x++) for (int z : {-8, -9, -15, -16}) door(x, z);
    for (int x = -1; x <= 1; x++) for (int z : {8, 9, 15, 16}) door(x, z);
    for (int z = -1; z <= 1; z++) for (int x : {8, 9, 15, 16}) door(x, z);
    for (int z = -1; z <= 1; z++) for (int x : {-8, -9, -15, -16}) door(x, z);
    // the docking room: the pad, a long window north out to space
    set(STATION_PAD_X, D, STATION_PAD_Z, B("teleporter_pad"));
    for (int x = -4; x <= 4; x++) for (int y = D + 1; y <= D + 3; y++) set(x, y, -26, window);
    set(5, D, -21, B("shipyard"), 3);
    set(3, D, -7, B("job_board"), 0); set(3, D + 1, -7, B("job_board"), 0);   // the job board by the docking arm's door (sim/station_jobs.cpp)   // the shipyard's console: ship parts and keel kits (sim/station.cpp)
    // the fuel depot: its counter, two refineries, the tanks
    set(25, D, 0, B("fuel_depot"), 1); set(25, D, -3, B("refinery"), 1); set(25, D, 3, B("refinery"), 1);
    for (int z : {-5, 5}) for (int y = D; y <= D + 1; y++) set(24, y, z, B("fuel_tank"));
    // the med bay: its console and two beds
    set(0, D, 25, B("med_bay"), 2); set(-4, D, 23, B("white_bed"), 0); set(-4, D, 24, B("white_bed"), 4); set(4, D, 23, B("white_bed"), 0); set(4, D, 24, B("white_bed"), 4);
    // the workshop and the trade room
    set(-25, D, -3, B("fabricator"), 3); set(-25, D, 3, B("trade_terminal"), 3); set(-25, D, 0, B("crafting_table"));
    set(-25, D, 5, B("suit_bench"), 3);   // (takes the modules out of your suit: sim/suit_modules.cpp)
    // signs at each arm's door in the concourse, and a bench or two
    auto sign = [&](int x, int z, u8 m, const char* l0, const char* l1) {
      set(x, D, z, B("spruce_sign"), m);
      b.entities[{x, D, z}] = json{{"type", "sign"}, {"lines", {l0, l1, "", ""}}};
    };
    sign(-3, -7, 0, "DOCKING", "the teleporter");
    sign(7, -3, 12, "FUEL DEPOT", "fuel and refining");
    sign(3, 7, 8, "MED BAY", "healing, radiation");
    sign(-7, 3, 4, "WORKSHOP", "and the trade room");
    for (int x : {-4, 4}) for (int z : {-4, 4}) set(x, D, z, B("smooth_quartz_slab"));
    for (auto& [k, c] : b.cells) { auto [x, y, z] = k; b.lo = glm::min(b.lo, ivec3(x, y, z)); b.hi = glm::max(b.hi, ivec3(x, y, z)); }
    (void)at;
    return b;
  }();
  return S;
}

class StationGen : public DimGenerator {
public:
  void generate(Chunk& c) override {
    const Built& S = station();
    const int bx = c.cx * 16, bz = c.cz * 16;
    if (bx > S.hi.x || bx + 15 < S.lo.x || bz > S.hi.z || bz + 15 < S.lo.z) return;
    for (auto& [k, cell] : S.cells) { auto [x, y, z] = k; if (x >= bx && x <= bx + 15 && z >= bz && z <= bz + 15) c.set(x - bx, y, z - bz, cell.first, cell.second); }
    for (auto& [k, e] : S.entities) { auto [x, y, z] = k; if (x >= bx && x <= bx + 15 && z >= bz && z <= bz + 15) c.blockEntities[colIdx(x - bx, y, z - bz)] = e; }
  }
  void sample(int wx, int wz, ColumnSample& s) const override {
    const Built& S = station(); s = ColumnSample();
    s.height = (wx >= S.lo.x && wx <= S.hi.x && wz >= S.lo.z && wz <= S.hi.z) ? (i16)S.hi.y : (i16)-1;
  }
  int spawnHeight(int, int) const override { return STATION_DECK_Y; }
};

}  // namespace

ivec3 stationLo() { return station().lo; }
ivec3 stationHi() { return station().hi; }

void registerStationWorldGen() {
  WorldGen::registerType("station", [](int d, const WorldGenOptions&) -> std::unique_ptr<DimGenerator> {
    if (d == DIM_OVERWORLD) return std::make_unique<StationGen>();
    return std::make_unique<VoidGen>();
  });
}

} // namespace dq
