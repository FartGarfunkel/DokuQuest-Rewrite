// gen/station_realm.cpp — a station's rooms (gen/station_realm.h; docs/research/SHIPS_AND_STATIONS_NOTES.md 4, 6c): world
// type "station", every station realm the same rooms (its outside and its people differ: assets/station_hull.h,
// sim/station_folk.cpp). Built where its chunks are made, from one plan:
//   the rooms' air as a union of boxes (the tube, the hangar, the concourse, the core's well, the side rooms and their
//   corridors), a frame wall (sk_frame: the rooms' low-poly skin is painted on it, render/skin_mesh.h) grown one block
//   round all of it; then what stands in the air: the side decks and the mezzanine as frame slabs, stairs, railings, the
//   pads in the hangar's floor (hazard edges, a ring of lights) with floodlights over them, lamps set in the ceilings
//   every six blocks, the docking field across the mouth (sealing the air in; ships will pass it), the window onto the
//   core, doors into the side rooms; and the services: stalls along the decks (a counter, the stall's machine against the
//   wall behind, crates and lamps), the trade terminals and the job board on the concourse, the med bay, the workshop,
//   the crew rest and the trader's lounge off the decks, the ship workshop's terminal and the arrival pad by the build pad.
// Sealed all round (its air is the ship's kind: sim/suit.h; sim/rooms.h's halls), lit by its own lamps.
#include "gen/dimgens.h"
#include "gen/station_realm.h"
#include "core/registry.h"
#include <map>
#include <tuple>

namespace dq {

namespace {

constexpr int D = STATION_DECK_Y, F = STATION_DECK_Y - 1;
constexpr int GX0 = -57, GX1 = 56, GY0 = D - 12, GY1 = D + 27, GZ0 = -100, GZ1 = 68;   // the plan's box (band-local)
constexpr int NX = GX1 - GX0 + 1, NY = GY1 - GY0 + 1, NZ = GZ1 - GZ0 + 1;

struct Cell { BlockId id = 0; u8 meta = 0; };
struct Built {
  std::vector<Cell> grid;                                        // the plan's box, x fastest, then z, then y
  std::map<std::tuple<int, int, int>, json> entities;
  std::vector<StationStall> stalls;
  std::vector<std::vector<vec3>> walks;
  ivec3 lo{1 << 20}, hi{-(1 << 20)};
  bool in(int x, int y, int z) const { return x >= GX0 && x <= GX1 && y >= GY0 && y <= GY1 && z >= GZ0 && z <= GZ1; }
  size_t idx(int x, int y, int z) const { return ((size_t)(y - GY0) * NZ + (z - GZ0)) * NX + (x - GX0); }
  Cell at(int x, int y, int z) const { return in(x, y, z) ? grid[idx(x, y, z)] : Cell{}; }
};

const Built& station() {
  static const Built S = [] {
    Built b;
    b.grid.assign((size_t)NX * NY * NZ, Cell{});
    const Registry& R = reg();
    auto B = [&](const char* k) { const BlockId id = R.blockId(k); return id ? id : R.blockId("stone"); };
    auto set = [&](int x, int y, int z, BlockId id, u8 m = 0) { if (b.in(x, y, z)) b.grid[b.idx(x, y, z)] = Cell{id, m}; };
    auto box = [&](ivec3 lo, ivec3 hi, BlockId id, u8 m = 0) { for (int y = lo.y; y <= hi.y; y++) for (int z = lo.z; z <= hi.z; z++) for (int x = lo.x; x <= hi.x; x++) set(x, y, z, id, m); };
    const BlockId FRAME = B("sk_frame"), GLASS = B("sk_frame_glass"), LAMP = B("sk_ceiling_light"), FIELD = B("sk_dock_field"), DOOR = B("sk_bulkhead_door");
    // ---- the air: a union of boxes, and the frame grown one block round it
    std::vector<u8> air((size_t)NX * NY * NZ, 0);
    auto airBox = [&](ivec3 lo, ivec3 hi) { for (int y = lo.y; y <= hi.y; y++) for (int z = lo.z; z <= hi.z; z++) for (int x = lo.x; x <= hi.x; x++) if (b.in(x, y, z)) air[b.idx(x, y, z)] = 1; };
    airBox({-ST_TUBE_HX, D, ST_MOUTH_Z}, {ST_TUBE_HX - 1, D + ST_TUBE_H - 1, ST_TUBE_Z1});                      // the tube
    airBox({-ST_HANGAR_HX, D, ST_HANGAR_Z0}, {ST_HANGAR_HX - 1, D + ST_HANGAR_H - 1, ST_HANGAR_Z1});            // the hangar
    airBox({-ST_HANGAR_HX, D, ST_CONC_Z0}, {ST_HANGAR_HX - 1, D + ST_CONC_H - 1, ST_CONC_Z1 - 2});               // the concourse
    airBox({-ST_CORE_HX, D - ST_CORE_DOWN, ST_CONC_Z1}, {ST_CORE_HX - 1, D + ST_CORE_H - 9, ST_CORE_Z1});        // the core's well
    const int RY = D + ST_DECK_UP;   // (the side rooms' floor you stand on: the decks')
    for (int s : {-1, 1}) for (int zc : ST_ROOM_Z) {
      const int cx0 = s > 0 ? ST_HANGAR_HX : -ST_ROOM_X0, cx1 = s > 0 ? ST_ROOM_X0 - 1 : -ST_HANGAR_HX - 1;   // the corridor
      airBox({cx0, RY, zc - 2}, {cx1, RY + 3, zc + 1});
      const int rx0 = s > 0 ? ST_ROOM_X0 : -ST_ROOM_X0 - ST_ROOM_W, rx1 = rx0 + ST_ROOM_W - 1;
      airBox({rx0, RY, zc - 6}, {rx1, RY + ST_ROOM_H - 1, zc + 5});
    }
    for (int y = GY0; y <= GY1; y++) for (int z = GZ0; z <= GZ1; z++) for (int x = GX0; x <= GX1; x++) {
      if (air[b.idx(x, y, z)]) continue;
      bool near = false;
      for (int dy = -1; dy <= 1 && !near; dy++) for (int dz = -1; dz <= 1 && !near; dz++) for (int dx = -1; dx <= 1 && !near; dx++)
        if (b.in(x + dx, y + dy, z + dz) && air[b.idx(x + dx, y + dy, z + dz)]) near = true;
      if (near) set(x, y, z, FRAME);
    }
    auto isAir = [&](int x, int y, int z) { return b.in(x, y, z) && air[b.idx(x, y, z)] && b.at(x, y, z).id == 0; };
    // ---- the decks along the hangar's long walls (and on along the concourse's sides), the mezzanine's wings at the back
    const int DY = D + ST_DECK_UP - 1;   // (their slabs)
    box({-ST_HANGAR_HX, DY, ST_HANGAR_Z0}, {-ST_HANGAR_HX + ST_DECK_W - 1, DY, ST_CONC_Z1 - 2}, FRAME);
    box({ST_HANGAR_HX - ST_DECK_W, DY, ST_HANGAR_Z0}, {ST_HANGAR_HX - 1, DY, ST_CONC_Z1 - 2}, FRAME);
    box({-ST_HANGAR_HX, DY, 36}, {-9, DY, ST_CONC_Z1 - 2}, FRAME);
    box({8, DY, 36}, {ST_HANGAR_HX - 1, DY, ST_CONC_Z1 - 2}, FRAME);
    // stairs up to them at the concourse's front corners (climbing toward the back), filled under
    const BlockId STAIR = B("sk_stair"), RAIL = B("sk_railing");
    for (int i = 0; i < 5; i++) {
      const int z = 31 + i, y = D + i;
      for (int x = -28; x <= -25; x++) { set(x, y, z, STAIR, 2); for (int yy = D; yy < y; yy++) set(x, yy, z, FRAME); }
      for (int x = 24; x <= 27; x++) { set(x, y, z, STAIR, 2); for (int yy = D; yy < y; yy++) set(x, yy, z, FRAME); }
    }
    // railings along the decks' edges and the mezzanine's
    for (int z = ST_HANGAR_Z0; z <= 30; z++) { set(-ST_HANGAR_HX + ST_DECK_W, RY, z, RAIL, 3); set(ST_HANGAR_HX - ST_DECK_W - 1, RY, z, RAIL, 1); }
    for (int x = -24; x <= -9; x++) set(x, RY, 36, RAIL, 2);
    for (int x = 8; x <= 23; x++) set(x, RY, 36, RAIL, 2);
    for (int z = 37; z <= ST_CONC_Z1 - 2; z++) { set(-9, RY, z, RAIL, 3); set(8, RY, z, RAIL, 1); }
    // ---- the pads: hazard edges, a ring of lights two in, plates; floodlights over them; a post at each one's back corner
    const BlockId EDGE = B("sk_hazard_deck"), PLATE = B("sk_carbon_deck"), RING = B("sk_runner_azure"), FLOOD = B("sk_floodlight"), POST = B("sk_pad_post");
    for (int i = 0; i < 4; i++) {
      const ivec3 c = stationPadCentre(i);
      const int x0 = c.x - ST_PAD_W / 2, x1 = c.x + ST_PAD_W / 2 - 1, z0 = c.z - ST_PAD_L / 2, z1 = c.z + ST_PAD_L / 2 - 1;
      for (int z = z0; z <= z1; z++) for (int x = x0; x <= x1; x++) {
        const int e = std::min({x - x0, x1 - x, z - z0, z1 - z});
        set(x, F, z, e == 0 ? EDGE : (e == 2 && ((x + z) & 1) == 0) ? RING : PLATE);
      }
      for (int k = -1; k <= 1; k++) set(c.x, D + ST_HANGAR_H - 1, c.z + k * 9, FLOOD);
      set(c.x < 0 ? x0 - 1 : x1 + 1, D, z1 + 1, POST, c.x < 0 ? 3 : 1);
    }
    // ---- lamps set in every ceiling (and under the decks) every six blocks
    for (int y = GY0 + 1; y <= GY1; y++) for (int z = GZ0; z <= GZ1; z++) for (int x = GX0; x <= GX1; x++) {
      if (b.at(x, y, z).id != FRAME || !isAir(x, y - 1, z)) continue;
      if (((x + 600) % 6 == 3) && ((z + 600) % 6 == 3)) set(x, y, z, LAMP);
    }
    // ---- the docking field across the mouth; the window onto the core; doors into the side rooms
    box({-ST_TUBE_HX, D, ST_MOUTH_Z - 1}, {ST_TUBE_HX - 1, D + ST_TUBE_H - 1, ST_MOUTH_Z - 1}, FIELD);
    box({-6, D + 1, ST_CONC_Z1 - 1}, {5, D + 9, ST_CONC_Z1 - 1}, GLASS);
    for (int s : {-1, 1}) for (int zc : ST_ROOM_Z) {
      const int x = s > 0 ? ST_ROOM_X0 - 1 : -ST_ROOM_X0;   // (the room's own wall, where the corridor meets it)
      for (int z = zc - 2; z <= zc + 1; z++) for (int y = RY; y <= RY + 3; y++) set(x, y, z, FRAME);
      for (int z = zc - 1; z <= zc; z++) { set(x, RY, z, DOOR, 3); set(x, RY + 1, z, DOOR, 19); }
    }
    // ---- the stalls along the decks: a counter facing the walkway, the stall's machine against the wall behind, crates
    // and a lamp; the keeper stands between (sim/station_folk.cpp)
    auto stall = [&](const char* kind, int s, int zc, const char* machine, const char* left, const char* right, bool wallHung = false) {
      b.stalls.push_back({kind, vec3(s < 0 ? -ST_HANGAR_HX + 1.5f : ST_HANGAR_HX - 1.5f, (float)RY, zc + 0.5f), s < 0 ? -PI / 2 : PI / 2});
      const int wallX = s < 0 ? -ST_HANGAR_HX : ST_HANGAR_HX - 1, counterX = s < 0 ? -ST_HANGAR_HX + 3 : ST_HANGAR_HX - 4;
      const u8 face = s < 0 ? 3 : 1;   // (their fronts toward the walkway)
      for (int z = zc - 1; z <= zc + 1; z++) set(counterX, RY, z, B("sk_shop_counter"), face);
      if (machine) set(wallX, wallHung ? RY + 1 : RY, zc, B(machine), face);
      if (left) set(wallX, RY, zc - 2, B(left), face);
      if (right) set(wallX, RY, zc + 2, B(right), face);
      set(wallX, RY + 2, zc, B("sk_wall_lamp"), face);
    };
    stall("depot", -1, -50, "fuel_depot", "refinery", "fuel_tank");
    stall("shipyard", -1, -42, "shipyard", "sk_container_teal", "sk_cargo_crate");
    stall("suit", -1, -22, "suit_bench", "sk_kit_locker", "sk_container_red");
    stall("blueprints", -1, -12, "sk_blueprint_terminal", "sk_container_ochre", "sk_cargo_crate");
    stall("tools", -1, 10, "sk_tool_rack", "sk_cargo_crate", "sk_wood_crate", true);
    stall("terminal", 1, -50, "trade_terminal", "sk_container_teal", "sk_container_ochre");
    stall("jobs", 1, -42, "job_board", "sk_kit_locker", "sk_cargo_crate", true);
    stall("tech", 1, -22, "sk_holo_panel", "sk_server_wall", "sk_container_red");
    stall("goods", 1, 10, "trade_terminal", "sk_cargo_crate", "sk_wood_crate");
    set(-ST_HANGAR_HX, RY, -52 + 4, B("refinery"), 3);   // (the depot's second refinery, a fuel tank more)
    set(-ST_HANGAR_HX + 1, RY, -47, B("fuel_tank"));
    // ---- the build pad (pad 2, the back left): your ship sits there; the ship workshop's terminal and the arrival pad by it
    set(STATION_PAD_X, D, STATION_PAD_Z, B("teleporter_pad"));
    set(STATION_PAD_X - 3, D, STATION_PAD_Z, B("sk_workshop_terminal"), 0);
    set(STATION_PAD_X - 5, D, STATION_PAD_Z, B("sk_holo_shelf"), 0);   // (the shelf of parts: the pad's builder by hand, sim/ship_build_hands.h)
    set(STATION_PAD_X - 7, D, STATION_PAD_Z, B("sk_paint_rack"), 0);   // (the paint rack: the ship's paint, sim/ship_paint.h)
    // ---- the concourse: three trade terminals facing the hangar, the job board, benches, plants and lamps
    for (int x : {-3, 0, 3}) set(x, D, 28, B("trade_terminal"), 2);
    set(12, D + 1, ST_CONC_Z1 - 2, B("job_board"), 2);
    for (int x : {-14, 13}) { set(x, D, 32, B("sk_bench"), 0); set(x + (x < 0 ? -1 : 1), D, 32, B("sk_bench"), 0); }
    for (int x : {-20, -8, 7, 19}) set(x, D, 25, B("sk_plant_pot"));
    for (int x : {-18, 17}) set(x, D, 40, B("sk_standing_lamp"));
    for (int x : {-30, 29}) for (int z : {39, 43}) set(x, RY, z, B("sk_plant_pot"));
    // the station's waystone, its gate opening beside it (sim/way_net.h): every station is in the network
    set(ST_WAYSTONE_X, D, ST_WAYSTONE_Z, B("waystone"), ST_WAYSTONE_FACING); set(ST_WAYSTONE_X, D + 1, ST_WAYSTONE_Z, B("waystone_upper"), ST_WAYSTONE_FACING);
    b.entities[{ST_WAYSTONE_X, D, ST_WAYSTONE_Z}] = {{"type", "waystone"}, {"station", true}, {"name", "Station Waystone"}};
    for (int x : {-20, 19}) set(x, RY, 42, B("sk_bench"), 2);
    // ---- the side rooms
    auto roomMid = [&](int s, int zc) { return ivec3(s > 0 ? ST_ROOM_X0 + ST_ROOM_W / 2 : -ST_ROOM_X0 - ST_ROOM_W / 2, RY, zc); };
    {   // the med bay (left, front): two pods facing the door, plants at the walls' middles, lamps
      const ivec3 m = roomMid(-1, ST_ROOM_Z[0]);
      set(m.x - 2, RY, m.z - 2, B("med_bay"), 3); set(m.x - 2, RY, m.z + 2, B("med_bay"), 3);
      b.stalls.push_back({"med", vec3(m.x + 1.5f, (float)RY, m.z + 0.5f), -PI / 2});
      set(m.x - 5, RY, m.z, B("sk_wall_terminal"), 3);
      for (auto [dx, dz] : {std::pair{0, -5}, {0, 5}}) set(m.x + dx, RY, m.z + dz, B("sk_plant_pot"));
      set(m.x + 4, RY, m.z - 5, B("sk_standing_lamp")); set(m.x + 4, RY, m.z + 5, B("sk_standing_lamp"));
    }
    {   // the workshop (left, back): the fabricator in the middle, the crafting table and suit bench on the corners, a tool rack
      const ivec3 m = roomMid(-1, ST_ROOM_Z[1]);
      set(m.x, RY, m.z, B("fabricator"), 3);
      b.stalls.push_back({"workshop", vec3(m.x + 1.5f, (float)RY, m.z + 2.5f), -PI / 2});
      set(m.x - 4, RY, m.z - 4, B("crafting_table")); set(m.x - 4, RY, m.z + 4, B("suit_bench"), 3);
      set(m.x - 5, RY + 1, m.z, B("sk_tool_rack"), 3);
      set(m.x + 3, RY, m.z - 5, B("sk_cargo_crate")); set(m.x + 3, RY, m.z + 5, B("sk_container_teal"));
    }
    {   // the crew rest (right, front): seats round a star table, plants
      const ivec3 m = roomMid(1, ST_ROOM_Z[0]);
      set(m.x, RY, m.z, B("sk_star_table"));
      for (auto [dx, dz, f] : {std::tuple{-2, 0, 1}, {2, 0, 3}, {0, -2, 0}, {0, 2, 2}}) set(m.x + dx, RY, m.z + dz, B("sk_crew_seat"), (u8)f);
      for (auto [dx, dz] : {std::pair{0, -5}, {0, 5}, {5, 0}}) set(m.x + dx, RY, m.z + dz, B("sk_plant_pot"));
    }
    {   // the trader's lounge (right, back): the trader's counter across the far wall, seats, a lamp
      const ivec3 m = roomMid(1, ST_ROOM_Z[1]);
      for (int z = m.z - 1; z <= m.z + 1; z++) set(m.x + 3, RY, z, B("sk_shop_counter"), 1);
      b.stalls.push_back({"lounge", vec3(m.x + 4.5f, (float)RY, m.z + 0.5f), PI / 2});
      set(m.x + 5, RY, m.z, B("sk_holo_panel"), 1);
      set(m.x - 2, RY, m.z - 3, B("sk_crew_seat"), 1); set(m.x - 2, RY, m.z + 3, B("sk_crew_seat"), 1);
      set(m.x - 4, RY, m.z - 5, B("sk_standing_lamp")); set(m.x - 4, RY, m.z + 5, B("sk_plant_pot"));
    }
    // ---- the travellers' walks: each deck's walkway, the concourse floor, the hangar's floor by the pads, the crew rest
    {
      std::vector<vec3> L, Rr, C, H, Cr;
      for (int z = ST_HANGAR_Z0 + 2; z <= 30; z += 6) { L.push_back(vec3(-ST_HANGAR_HX + ST_DECK_W - 2.5f, (float)RY, z + 0.5f)); Rr.push_back(vec3(ST_HANGAR_HX - ST_DECK_W + 1.5f, (float)RY, z + 0.5f)); }
      for (int x = -20; x <= 20; x += 8) for (int z : {26, 33}) C.push_back(vec3(x + 0.5f, (float)D, z + 0.5f));
      for (int i = 0; i < 4; i++) if (i != STATION_BUILD_PAD) {
        const ivec3 c = stationPadCentre(i);
        const float ex = c.x < 0 ? c.x + ST_PAD_W / 2 + 1.5f : c.x - ST_PAD_W / 2 - 1.5f;
        H.push_back(vec3(ex, (float)D, c.z - 10.f)); H.push_back(vec3(ex, (float)D, c.z + 10.f));
      }
      const ivec3 m(ST_ROOM_X0 + ST_ROOM_W / 2, RY, ST_ROOM_Z[0]);
      for (auto [dx, dz] : {std::pair{-3, 0}, {3, 0}, {0, -3}, {0, 3}}) Cr.push_back(vec3(m.x + dx + 0.5f, (float)RY, m.z + dz + 0.5f));
      b.walks = {L, Rr, C, H, Cr};
    }
    // ---- its bounds (for the generator's sample)
    for (int y = GY0; y <= GY1; y++) for (int z = GZ0; z <= GZ1; z++) for (int x = GX0; x <= GX1; x++)
      if (b.grid[b.idx(x, y, z)].id) { b.lo = glm::min(b.lo, ivec3(x, y, z)); b.hi = glm::max(b.hi, ivec3(x, y, z)); }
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
    for (int z = std::max(bz, S.lo.z); z <= std::min(bz + 15, S.hi.z); z++)
      for (int x = std::max(bx, S.lo.x); x <= std::min(bx + 15, S.hi.x); x++)
        for (int y = S.lo.y; y <= S.hi.y; y++) {
          const Cell cl = S.at(x, y, z);
          if (cl.id) c.set(x - bx, y, z - bz, cl.id, cl.meta);
        }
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
const std::vector<StationStall>& stationStalls() { return station().stalls; }
const std::vector<std::vector<vec3>>& stationWalks() { return station().walks; }
ivec3 stationHi() { return station().hi; }
u16 stationPlanBlock(int x, int y, int z, u8* meta) { const Cell c = station().at(x, y, z); if (meta) *meta = c.meta; return c.id; }

void registerStationWorldGen() {
  WorldGen::registerType("station", [](int d, const WorldGenOptions&) -> std::unique_ptr<DimGenerator> {
    if (d == DIM_OVERWORLD) return std::make_unique<StationGen>();
    return std::make_unique<VoidGen>();
  });
}

} // namespace dq
