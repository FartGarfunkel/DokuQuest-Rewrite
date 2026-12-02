// gen/ship_designs.cpp — the ship designs (gen/ship_realm.h): five hulls, each its own shape, materials and rooms round the
// same systems. All face north (-z: the cockpit), the deck at SHIP_DECK_Y, the teleporter pad at the origin of the cabin, so
// the whole ship lies in the four chunks round (0, 0).
//   scout    the first: frame-block rooms in the low-poly skin, a faceted glass bay over the bridge, a cabin, an engine room
//   hauler   boxy and tall, steel and hazard yellow, a window band across its blunt nose and a cargo bay before the engines
//   disc     round, white stone and sea-green trim, the pad under a glass dome in its middle, portholes all round
//   needle   long, low and narrow, dark slate under a smoked canopy, swept wings and a tail fin
//   clipper  dark wood on copper ribs, a raised ridge down its roof, a glass bow
#include "gen/ship_realm.h"
#include "gen/canopy_bay.h"
#include <mutex>
#include "core/registry.h"
#include "core/itemstack.h"
#include "common/noise.h"
#include <functional>
#include <tuple>

namespace dq {

namespace {

struct Design { ShipLayout lay; ShipBuilt built; };
constexpr int D = SHIP_DECK_Y, F = SHIP_DECK_Y - 1;   // the deck you stand on; the deck's blocks

struct Kit {
  Design& d;
  const Registry& R = reg();
  explicit Kit(Design& x) : d(x) {}
  BlockId B(const char* k) const { const BlockId b = R.blockId(k); return b ? b : R.blockId("stone"); }
  void set(int x, int y, int z, BlockId id, u8 m = 0) { d.built.cells[{x, y, z}] = ShipCell{id, m}; }
  void set(int x, int y, int z, const char* k, u8 m = 0) { set(x, y, z, B(k), m); }
  BlockId at(int x, int y, int z) const { auto it = d.built.cells.find({x, y, z}); return it == d.built.cells.end() ? 0 : it->second.id; }
  void sign(int x, int y, int z, const char* wood, u8 m, std::vector<std::string> lines) {
    set(x, y, z, wood, m);
    while (lines.size() < 4) lines.push_back("");
    d.built.entities[{x, y, z}] = json{{"type", "sign"}, {"lines", lines}};
  }
  // the locker: what's left aboard
  void locker(int x, int y, int z, u8 m, const char* block = "chest") {
    set(x, y, z, block, m);
    json items = json::array(); for (int i = 0; i < 27; i++) items.push_back(nullptr);
    int n = 0;
    for (auto& [k, c] : std::vector<std::pair<const char*, int>>{{"ship_manual", 1}, {"torch", 16}, {"bread", 8}, {"apple", 4}, {"string", 6}, {"stick", 8}})
      if (R.item(k)) items[n++] = ItemStack(k, c).toJson();
    d.built.entities[{x, y, z}] = json{{"type", "chest"}, {"items", items}};
  }

  // A hull from its plan: inside(x, z) the cells within it, roof(x, z) the roof's height over the deck there (the roof block at
  // D + roof), glass(x, z) the cockpit's canopy (its roof and walls glass), window(x, y, z) a window in a wall.
  // The cells at its edge are walls to the roof; where the roof steps up, the step is walled; the deck over a keel.
  struct Pal { BlockId hull, trim, deck, keel, canopy, window; };
  void shell(int x0, int x1, int z0, int z1, const std::function<bool(int, int)>& inside, const std::function<int(int, int)>& roof,
             const std::function<bool(int, int)>& glass, const std::function<bool(int, int, int)>& window, const Pal& P) {
    auto in = [&](int x, int z) { return x >= x0 && x <= x1 && z >= z0 && z <= z1 && inside(x, z); };
    for (int z = z0; z <= z1; z++) for (int x = x0; x <= x1; x++) {
      if (!in(x, z)) continue;
      const bool edge = !in(x - 1, z) || !in(x + 1, z) || !in(x, z - 1) || !in(x, z + 1);
      const bool g = glass(x, z);
      const int r = roof(x, z);
      set(x, F - 1, z, std::abs(x) <= 1 ? P.keel : P.trim);
      set(x, F, z, edge ? P.trim : P.deck);
      set(x, D + r, z, g ? P.canopy : edge ? P.trim : P.hull);
      if (edge) for (int y = D; y < D + r; y++) set(x, y, z, g && y > D ? P.canopy : window(x, y, z) ? P.window : y == D ? P.trim : P.hull);
      // a higher roof beside: the step between walled
      int up = r;
      for (auto [dx, dz] : {std::pair{-1, 0}, {1, 0}, {0, -1}, {0, 1}}) if (in(x + dx, z + dz)) up = std::max(up, roof(x + dx, z + dz));
      for (int y = D + r + 1; y < D + up; y++) set(x, y, z, g ? P.canopy : P.hull);
    }
  }
  // a wall across the hull at z, from xa to xb, a door through it |x| <= door (door < 0: none), two high
  void bulkhead(int z, int xa, int xb, int top, int door, BlockId b) {
    for (int x = xa; x <= xb; x++) for (int y = D; y < D + top; y++) if (std::abs(x) > door || y >= D + 2) set(x, y, z, b);
  }
  void thruster(int x, int z, BlockId nozzle, BlockId body) { set(x, D, z, body); set(x, D + 1, z, nozzle); }
  // an airlock through the side wall at (xw, z) (dir -1: the left wall, +1 the right): the inner door in the wall, a
  // chamber of one cell outside it, walled, floored and roofed, the outer door beyond in a frame. Both shut, the ship
  // holds its air; the inner shut and the outer open, the chamber is open space (sim/rooms.h)
  void airlock(int xw, int z, int dir, BlockId wall, BlockId frame, const char* doorBlock = "iron_door") {
    const int xc = xw + dir, xo = xw + 2 * dir;
    const u8 f = dir < 0 ? 3 : 1;   // (facing west in the left wall, east in the right)
    auto door = [&](int x) { set(x, D, z, doorBlock, f); set(x, D + 1, z, doorBlock, (u8)(f | 16)); };
    door(xw); door(xo);
    set(xc, D, z, AIR); set(xc, D + 1, z, AIR);
    set(xc, F, z, frame); set(xc, F - 1, z, frame); set(xc, D + 2, z, wall);
    for (int dz : {-1, 1}) for (int y = F; y <= D + 2; y++) { set(xc, y, z + dz, wall); set(xo, y, z + dz, frame); }
    set(xo, F, z, frame); set(xo, D + 2, z, frame);
    d.lay.airlocks.push_back({xw, D, z});
  }
  void finish() {   // the bounds
    ShipLayout& L = d.lay;
    L.lo = ivec3(1 << 20); L.hi = ivec3(-(1 << 20));
    for (auto& [k, c] : d.built.cells) { auto [x, y, z] = k; L.lo = glm::min(L.lo, ivec3(x, y, z)); L.hi = glm::max(L.hi, ivec3(x, y, z)); }
  }
  // the burnt-out panels where the layout says (the repairs' keys)
  // a burnt panel's front toward the room (its back to the wall it's set in; on the deck toward the ship's middle line)
  void faults() {
    static const ivec3 N[4] = {{0, 0, -1}, {1, 0, 0}, {0, 0, 1}, {-1, 0, 0}};   // (its back toward these at meta 0..3)
    for (auto& [k, p] : d.lay.faults) {
      u8 m = 0; float best = -1e9f;
      for (u8 t = 0; t < 4; t++) {
        const ivec3 f = -N[t];   // (its front's way)
        if (at(p.x + f.x, p.y, p.z + f.z) != 0) continue;   // (open there: air)
        const float score = -std::abs((float)(p.x + f.x)) * 2.f + (f.z > 0 ? 0.5f : 0.f);   // (toward the middle line, else aft)
        if (score > best) { best = score; m = t; }
      }
      set(p.x, p.y, p.z, "ship_fault", m);
    }
  }
  // the bridge's console: the ship's own computer (its example program waiting to be run) and its monitor either side,
  // facing back down the cabin; a keyboard beside the pilot's seat (sim/shipcomp.h)
  void bridge(int z, int seatZ) {
    set(-1, D, z, "ship_computer", 0); set(1, D, z, "computer_monitor", 0);
    d.built.entities[{-1, D, z}] = json{{"type", "computer"}};
    set(-1, D, seatZ, "computer_keyboard");
    d.lay.computer = {-1, D, z};
  }
  void fabricator(int x, int z, u8 meta = 2) { set(x, D, z, "fabricator", meta); d.lay.fabricator = {x, D, z}; }
  // the lamps dark and the emergency lights lit, as a ship starts (a beacon on a wall faces off it: its back to the wall)
  void lamps() {
    for (auto& l : d.lay.lamps) set(l.x, l.y, l.z, d.lay.darkLamp.c_str());
    for (auto& e : d.lay.emergency) {
      static const ivec3 N[4] = {{0, 0, -1}, {1, 0, 0}, {0, 0, 1}, {-1, 0, 0}};
      u8 m = 0; for (u8 k = 0; k < 4; k++) { const BlockId b = at(e.x + N[k].x, e.y, e.z + N[k].z); if (b && R.tOpaque[b]) { m = k; break; } }   // (the wall, not a crate)
      set(e.x, e.y, e.z, d.lay.emergencyLamp.c_str(), m);
    }
  }
};

// ---------------------------------------------------------------- the scout
// Rooms walled with frame blocks (the low-poly skin dresses them: render/skin_mesh.h), the bridge under the faceted canopy
// bay (gen/canopy_bay.h), every fitting the kit's own low-poly prop (no stone, wood, chests or cubes aboard). Its systems
// keep their places. Warm timber over the bridge and the cabin and in their walls' upper panels, lanterns on the walls and
// hung from the beams (warm pools), the screens' cool light against them.
// Long and low (the owner's landed ship), in sections along its length like a builder's modules, each a straight box on
// whole cells (the hull's parts wrap them: the deck at F, no keel):
//   cockpit  z -10..-4: the canopy bay's glass (x -3..3, z -10..-7, its top under the body's roof) and the bridge behind it
//            (walls x +-4, z -8..-4, roof D + 3), the glass carried back along both sides (a strip at D + 2, z -8..-6)
//   hab      z -3..5 (x +-4, roof D + 3): the main room (z -3..1) with the big doorway in its port (left) flank, z -2..1,
//            near the middle of the ship's length; the partition at z 2; the bunk room z 3..5
//   engine   z 6..10 (x +-4, roof D + 4: a block taller), the drive room z 7..9, the nozzles out behind at z 11
// The way aboard is the doorway: an air curtain across it (walked through, the air kept in: sim/rooms.h), the warm room
// on show from outside.
//   bridge  z -9..-5, 7 wide, 3 high under timber: the helm console between the computer and its tube monitor (its
//           keyboard in front of it) on the dash, two big holo displays at its left (the ship's systems, a scan of the
//           world below), the captain's seat behind with a keyboard on a stand at its left hand, a crew seat, the status
//           kiosk, a wall terminal, lockers and crates along the walls, a toolbox and a cable coil, caged lanterns on the
//           walls and one hung over the crew seat
//   cabin   z -3..5, 7 wide, 3 high under timber and beams: the main room round the pad, its doorway in the left wall
//           (z -2..1, its top corners cut: an octagon), the fabricator beside it; across from it, what you see from
//           outside: the workbench with its tool rack, the wall terminal, the holo panel and a seat at them, containers
//           and crates, a datapad; a window strip in the right wall; then through a partition the bunk room (the bunk
//           bed, lockers, crates, mugs); lamps in a trough down the middle, a lantern hung by the doorway
//   engines z 7..9 behind a bulkhead: the breaker, the drive core (its manifold, coils and cable trays), the fuel tank
//           and the life support, every machine a low-poly prop
void scout(Design& d) {
  Kit K(d);
  ShipLayout& L = d.lay;
  L.key = "scout"; L.name = "Scout";
  L.blurb = "A small scout, long and low: a faceted glass bay over the bridge, a big doorway into the cabin round the pad, an engine room behind.";
  const BlockId frame = K.B("sk_frame"), cabin = K.B("sk_frame_wood"), cell = K.B("sk_canopy"), window = K.B("sk_frame_glass");
  auto top = [](int z) { return z <= 5 ? D + 3 : D + 4; };   // the ceiling: the bridge and cabin 3 high (snug), the engines 4
  // ---- the shell behind the bay: the deck (no keel under it: the ship sits low), side walls, ceiling, the back wall; the
  // bridge's and cabin's walls and ceiling in wood frames (timber overhead, wood infill in their walls)
  for (int z = -8; z <= 10; z++) for (int x = -4; x <= 4; x++) {
    const bool inCabin = z >= -8 && z <= 5;   // (the bridge and the cabin: timber overhead, wood in their walls)
    K.set(x, F, z, frame);
    K.set(x, top(z), z, inCabin ? cabin : frame);
    if (std::abs(x) == 4 || z == 10) for (int y = D; y < top(z); y++) K.set(x, y, z, inCabin && std::abs(x) == 4 ? cabin : frame);
  }
  // ---- the bay over the bridge: its glass cells in front of the glass, under the ledge and over it; air behind
  for (int z = -10; z <= -7; z++) for (int x = -3; x <= 3; x++) {
    K.set(x, F, z, frame);
    for (int y = D; y <= D + 3; y++) K.set(x, y, z, bay::solidCell(vec3((float)x, y - D + 0.5f, (float)(z + 10))) ? cell : AIR);
  }
  K.set(0, D, -10, "sk_canopy_bay", 0);
  // ---- bulkheads: bridge | cabin at z -4 (an opening 5 wide), the bunk room's partition at z 2 (a doorway 3 wide, 2
  // high), cabin | engines at z 6 (a doorway 3 wide, 3 high)
  for (int x = -3; x <= 3; x++) for (int y = D; y <= D + 2; y++) if (std::abs(x) > 2) K.set(x, y, -4, cabin);   // (open: the bridge seen from the cabin)
  for (int x = -3; x <= 3; x++) for (int y = D; y <= D + 2; y++) if (std::abs(x) > 1 || y > D + 1) K.set(x, y, 2, cabin);
  for (int x = -3; x <= 3; x++) for (int y = D; y <= D + 3; y++) if (std::abs(x) > 1 || y > D + 2) K.set(x, y, 6, frame);
  // the doorway: the left wall of the main room open z -2..1, its top corners left (an octagon), an air curtain across it
  const BlockId curtain = K.B("sk_air_curtain");
  for (int z = -2; z <= 1; z++) for (int y = D; y <= D + 2; y++) {
    if (y == D + 2 && (z == -2 || z == 1)) continue;
    K.set(-4, y, z, curtain); L.doorways.push_back({-4, y, z});
  }
  // a window strip of three in the right wall, high; and the cockpit's glass carried back along both its sides from the
  // bay (the canopy's long row of panes), over the consoles and crates
  for (int z = -1; z <= 1; z++) K.set(4, D + 2, z, window);
  for (int z = -8; z <= -6; z++) { K.set(-4, D + 2, z, window); K.set(4, D + 2, z, window); }
  // the cockpit glazed like the owner's example, one glass cockpit with the bay: its side walls glass from the sill up
  // (z -8..-5; the consoles and containers along them show through; the wall lamps at z -5 keep their wall), and roof
  // panes over the bridge's middle (x -1..1, z -6..-5) in the hull's frames
  for (int z = -8; z <= -5; z++) { K.set(-4, D + 1, z, window); K.set(4, D + 1, z, window); }
  for (int z = -6; z <= -5; z++) for (int x = -1; x <= 1; x++) K.set(x, D + 3, z, window);

  // ---- the bridge (z -9 the walkway along the glass, the nav core in the dash's middle; z -8 the console row; z -7 the
  // captain's seat; behind, the status board, a crew seat, lockers, a tool rack, containers and crates stacked; the
  // airlock's door in the left wall; caged lanterns on the walls)
  K.set(0, D, -7, "sk_captain_seat", 2);                     // (its back toward the cabin: you face the bay)
  K.set(0, D, -8, "sk_helm_console", 0);
  K.set(-1, D, -8, "ship_computer", 0); K.set(1, D, -8, "computer_monitor", 0);   // (the tube monitor: its keyboard in front of it)
  d.built.entities[{-1, D, -8}] = json{{"type", "computer"}};
  L.computer = {-1, D, -8};
  K.set(-1, D, -7, "computer_keyboard", 0);                 // (on a stand by the pilot's left hand: typing to the computer)
  K.set(2, D, -6, "sk_crew_seat", 2);
  K.set(-3, D, -8, "sk_holo_scan", 0);                      // (a big holo display in the bay's left corner: the world below)
  K.set(-3, D, -7, "sk_holo_panel", 3);
  K.set(-2, D, -8, "sk_holo_ship", 0);                      // (beside the computer: the ship's systems; the walkway along the glass reached at x 2)
  K.set(3, D, -8, "sk_wood_crate", 0); K.set(3, D + 1, -8, "sk_container_ochre", 0);
  K.set(3, D, -7, "sk_wall_terminal", 1); K.set(3, D, -6, "sk_kit_locker", 1); K.set(3, D + 1, -6, "sk_tool_rack", 1);
  K.set(3, D, -5, "sk_container_teal", 1); K.set(3, D + 1, -5, "sk_clutter_tools", 1);
  K.set(-3, D, -5, "sk_clutter_cables", 0);                 // (a coil on the deck by the bulkhead: stepped over)
  K.set(-3, D, -6, "sk_kit_locker", 3);
  // the lanterns at the bridge's back (warm pools there; the dash lit by its screens' cool light and the sky)
  K.set(-3, D + 2, -5, "sk_wall_lamp", 3); K.set(3, D + 2, -5, "sk_wall_lamp", 1);
  K.set(2, D + 2, -6, "sk_hanging_lamp", 0);                // (hung from the timber over the crew seat)
  L.status = {-2, D, -6};
  K.set(L.status.x, L.status.y, L.status.z, "sk_status_screen", 3);
  { const char* S[4]; shipStatusLines(false, S); d.built.entities[{L.status.x, L.status.y, L.status.z}] = json{{"type", "sign"}, {"lines", {S[0], S[1], S[2], S[3]}}}; }

  // ---- the main room round the pad (z -3..1): in from the doorway, the fabricator beside it; across from it (what you see
  // from outside) the workbench and its tool rack, the wall terminal, the holo panel and a seat at them, containers and
  // crates, a datapad
  K.set(0, D, 0, "teleporter_pad");
  K.fabricator(-3, -3, 5);                                    // (six-way: its front toward +x, into the room)
  K.set(3, D, -3, "sk_galley_counter", 1); K.set(3, D + 1, -3, "sk_tool_rack", 1);
  K.set(3, D, -2, "sk_wall_terminal", 1);
  K.set(3, D, -1, "sk_holo_panel", 1);
  K.set(2, D, -2, "sk_crew_seat", 3);                         // (at the terminal and the holo)
  K.set(3, D, 0, "sk_container_teal", 0); K.set(3, D + 1, 0, "sk_wood_crate", 1); K.set(3, D, 1, "sk_wood_crate", 0);
  K.set(3, D + 1, 1, "sk_clutter_datapad", 1);
  K.set(-3, D + 2, -3, "sk_wall_lamp", 3); K.set(3, D + 2, -3, "sk_wall_lamp", 1);
  K.set(-2, D + 2, 1, "sk_hanging_lamp", 0);                  // (by the doorway: its warm light the first thing you see)
  // ---- the bunk room (z 3..5), through the partition: the bunk bed along the right wall, lockers and crates, lanterns
  K.set(3, D, 4, "sk_bunk", 0); K.set(3, D, 3, "sk_bunk", 4);   // (the head toward the bow)
  K.set(3, D + 1, 4, "sk_bunk_top", 0); K.set(3, D + 1, 3, "sk_bunk_top", 4);
  K.set(3, D, 5, "sk_kit_locker", 1); K.set(2, D, 5, "sk_wood_crate", 0); K.set(2, D + 1, 5, "sk_clutter_mugs", 2);
  K.locker(-3, D, 3, 3, "sk_kit_locker");                    // (what's left aboard)
  K.set(-3, D, 5, "sk_container_red", 0); K.set(-3, D + 1, 5, "sk_wood_crate", 1);
  K.set(-3, D + 2, 3, "sk_wall_lamp", 3); K.set(3, D + 2, 5, "sk_wall_lamp", 1);

  // ---- the engine room
  L.breaker = {-4, D + 1, 7};
  K.set(L.breaker.x, L.breaker.y, L.breaker.z, "breaker_panel", 5);   // (six-way: its front toward +x, into the room)
  for (int x = -1; x <= 1; x++) { K.set(x, D, 9, "sk_drive_base", 2); K.set(x, D + 1, 9, "sk_drive_coil", 2); K.set(x, D + 2, 9, "sk_drive_cap", 2); }   // the drive core
  K.set(-3, D, 8, "fuel_tank", 3); K.set(3, D, 8, "life_support", 1);
  K.set(-2, D, 9, "sk_pallet_rack", 0); K.set(2, D, 9, "sk_pallet_rack", 0);
  for (int x : {-2, 0, 2}) { K.set(x, D, 11, "sk_drive_nozzle", 2); K.set(x, D + 1, 11, "sk_drive_nozzle", 2); }

  // ---- lamps: a trough down the cabin and one in the engine room (dark till the breaker's thrown); the red emergency
  // lights on the walls
  L.lamps = {{0, D + 3, -2}, {0, D + 3, 4}, {0, D + 4, 8}, {0, D + 3, 0}};
  L.mainLamps = 2;
  L.litLamp = "sk_ceiling_light"; L.darkLamp = "sk_ceiling_light_off";   // (a trough's segments, lit and dark)
  L.emergency = {{-3, D + 1, 4}, {3, D + 1, -1}};                        // (beacons on the walls, west and east)
  L.emergencyLamp = "sk_emergency_beacon"; L.emergencyOff = "sk_emergency_beacon_off";
  K.lamps();
  L.faults = {{"couplings", {4, 129, 7}}, {"focus", {1, 128, -1}}, {"hull", {-2, 130, 10}}, {"cargo", {-3, 128, 4}},
              {"drive", {0, 129, 9}}, {"tank", {-4, 130, 8}}, {"nav", {0, 128, -9}}, {"jump", {4, 130, 8}}};
  L.hullBlock = "sk_frame";
  K.faults();
  K.finish();
}

// ---------------------------------------------------------------- the hauler
void hauler(Design& d) {
  Kit K(d);
  ShipLayout& L = d.lay;
  L.key = "hauler"; L.name = "Hauler";
  L.blurb = "A boxy hauler: steel and hazard yellow, a window band across its blunt nose, a cargo bay before the engines.";
  Kit::Pal P{K.B("light_gray_concrete"), K.B("yellow_concrete"), K.B("polished_tuff"), K.B("steel_block"), K.B("steel_glass"), K.B("steel_framed_glass")};
  auto inside = [](int x, int z) { const int a = std::abs(x); return z == -11 ? a <= 3 : z == -10 ? a <= 4 : a <= 5; };
  auto roof = [](int, int z) { return z <= -8 ? 4 : 5; };
  auto glass = [](int, int) { return false; };
  auto window = [](int x, int y, int z) {
    if (z <= -10 && y >= D + 1 && y <= D + 2) return true;                       // the window band across the nose
    return std::abs(x) == 5 && (z == -4 || z == 0 || z == 3) && y == D + 2;      // a slit each side of the cabin
  };
  K.shell(-5, 5, -11, 14, inside, roof, glass, window, P);
  // hazard stripes down the flanks, the cargo bay's door outlined
  for (int z = -9; z <= 14; z += 2) for (int x : {-5, 5}) K.set(x, D + 3, z, "black_concrete");
  const BlockId steel = K.B("steel_bricks");
  K.bulkhead(-7, -4, 4, 4, 1, steel);
  K.bulkhead(5, -4, 4, 5, 1, steel);
  K.bulkhead(11, -4, 4, 5, 1, steel);
  // the cockpit
  K.set(0, D, -8, "birch_chair", 2);
  K.bridge(-10, -8); K.set(0, D, -10, "lectern", 2);
  K.set(-2, D, -10, "dispenser", 2); K.set(2, D, -10, "dispenser", 2);
  // the cabin
  K.set(0, D, 0, "teleporter_pad");
  K.locker(-4, D, 2, 1);
  K.set(-4, D, -3, "crafting_table"); K.set(-4, D, -2, "furnace", 1); K.set(-4, D, -4, "smoker", 1);
  K.set(4, D, 1, "orange_bed", 0); K.set(4, D, 2, "orange_bed", 4);
  K.set(4, D, -3, "barrel", 3);
  K.fabricator(4, -1);
  K.airlock(-5, -1, -1, P.hull, P.trim);
  // the cargo bay: crates stacked to the sides, a grating floor
  for (int z = 6; z <= 10; z++) for (int x = -1; x <= 1; x++) K.set(x, F, z, "copper_grate");
  for (int z = 6; z <= 10; z++) { K.set(-4, D, z, "barrel", 1); if (z % 2 == 0) K.set(-4, D + 1, z, "barrel", 1); K.set(-3, D, z, z == 8 ? "air" : "barrel", 1); }
  for (int z = 7; z <= 9; z++) { K.set(3, D, z, "chest", 3); }
  K.set(4, D, 7, "hopper"); K.set(4, D, 9, "hopper");
  // the engine room: the drive block, the tanks either side, thrusters out behind
  const BlockId rust = K.B("oxidized_copper"), copper = K.B("cut_copper");
  for (int x = -2; x <= 2; x++) { K.set(x, D, 13, rust); K.set(x, D + 1, 13, rust); K.set(x, D + 2, 13, copper); }
  K.set(-4, D, 13, "cauldron"); K.set(4, D, 13, "blast_furnace", 3);
  for (int x : {-4, -3, 3, 4}) { K.thruster(x, 15, copper, rust); K.set(x, D + 2, 15, rust); }
  L.lamps = {{0, D + 5, -3}, {0, D + 5, 3}, {0, D + 4, -9}, {0, D + 5, 8}};
  L.emergency = {{-3, D, -5}, {3, D, 6}};
  L.breaker = {-5, D + 1, 12}; L.status = {-2, D, -8};
  L.litLamp = "sea_lantern";
  K.lamps();
  K.set(L.breaker.x, L.breaker.y, L.breaker.z, "breaker_panel", 3);
  K.sign(-4, D, 12, "birch_sign", 4, {"MAIN BREAKER", "use to throw"});
  { const char* S[4]; shipStatusLines(false, S); K.sign(L.status.x, L.status.y, L.status.z, "birch_sign", 8, {S[0], S[1], S[2], S[3]}); }
  L.faults = {{"couplings", {5, D + 1, 12}}, {"focus", {1, D, -1}}, {"hull", {-3, D + 2, 14}}, {"cargo", {5, D + 1, 8}},
              {"drive", {0, D + 1, 13}}, {"tank", {-5, D + 2, 13}}, {"nav", {0, D, -10}}, {"jump", {5, D + 2, 13}}};
  L.hullBlock = "light_gray_concrete";
  K.faults();
  K.finish();
}

// ---------------------------------------------------------------- the disc
void disc(Design& d) {
  Kit K(d);
  ShipLayout& L = d.lay;
  L.key = "disc"; L.name = "Disc";
  L.blurb = "A round ship of white stone, its teleporter under a glass dome in the middle, portholes all round its rim.";
  Kit::Pal P{K.B("smooth_quartz"), K.B("quartz_bricks"), K.B("polished_diorite"), K.B("prismarine_bricks"), K.B("cyan_stained_glass"), K.B("glass")};
  auto r2 = [](int x, int z) { return x * x + z * z; };
  auto inside = [&](int x, int z) { return r2(x, z) <= 72; };
  auto roof = [&](int x, int z) { const int q = r2(x, z); return q <= 6 ? 6 : q <= 30 ? 4 : 3; };
  auto glass = [&](int x, int z) { return r2(x, z) <= 6; };
  auto window = [&](int x, int y, int z) {
    if (z <= -6 && std::abs(x) <= 3) return y >= D + 1 && y <= D + 2;   // the cockpit's window across the bow
    return y == D + 1 && (std::abs(x) + std::abs(z)) % 4 == 0;          // portholes
  };
  K.shell(-8, 8, -8, 8, inside, roof, glass, window, P);
  // a sea-green band round the rim
  for (int z = -8; z <= 8; z++) for (int x = -8; x <= 8; x++)
    if (inside(x, z) && (!inside(x - 1, z) || !inside(x + 1, z) || !inside(x, z - 1) || !inside(x, z + 1)) && K.at(x, D + 2, z) == P.hull) K.set(x, D + 2, z, "prismarine");
  // the pad under the dome, a ring of light round it in the deck
  K.set(0, D, 0, "teleporter_pad");
  for (auto [x, z] : {std::pair{2, 0}, {-2, 0}, {0, 2}, {0, -2}}) K.set(x, F, z, "sea_lantern");
  // the cockpit at the bow
  K.set(0, D, -6, "birch_chair", 2);
  K.bridge(-7, -6); K.set(0, D, -7, "lectern", 2);
  // living round the west side, the bunk to the east
  K.locker(-7, D, 1, 1);
  K.set(-7, D, -2, "crafting_table"); K.set(-7, D, -1, "furnace", 1);
  K.set(7, D, 0, "light_blue_bed", 0); K.set(7, D, 1, "light_blue_bed", 4);
  K.set(7, D, -2, "barrel", 3);
  K.fabricator(-7, 2);
  K.airlock(-8, 0, -1, P.hull, P.trim);
  // the engine at the stern
  const BlockId rust = K.B("oxidized_copper"), copper = K.B("cut_copper");
  for (int x = -1; x <= 1; x++) { K.set(x, D, 7, rust); K.set(x, D + 1, 7, rust); K.set(x, D + 2, 7, copper); }
  K.set(-2, D, 6, "iron_bars"); K.set(2, D, 6, "iron_bars");
  for (int x : {-2, 0, 2}) K.thruster(x, 9, copper, rust);
  L.lamps = {{0, D + 4, -4}, {0, D + 4, 4}, {-4, D + 4, 0}, {4, D + 4, 0}};
  L.emergency = {{-3, D, -3}, {3, D, 4}};
  L.breaker = {-6, D + 1, 5}; L.status = {-2, D, -5};
  K.lamps();
  K.set(L.breaker.x, L.breaker.y, L.breaker.z, "breaker_panel", 3);
  K.sign(-5, D, 5, "birch_sign", 4, {"MAIN BREAKER", "use to throw"});
  { const char* S[4]; shipStatusLines(false, S); K.sign(L.status.x, L.status.y, L.status.z, "birch_sign", 8, {S[0], S[1], S[2], S[3]}); }
  L.faults = {{"couplings", {-3, D + 1, 7}}, {"focus", {1, D, -1}}, {"hull", {2, D + 2, 8}}, {"cargo", {6, D + 1, -5}},
              {"drive", {0, D + 1, 7}}, {"tank", {3, D + 1, 7}}, {"nav", {0, D, -7}}, {"jump", {-2, D + 2, 8}}};
  L.hullBlock = "smooth_quartz";
  K.faults();
  K.finish();
}

// ---------------------------------------------------------------- the needle
void needle(Design& d) {
  Kit K(d);
  ShipLayout& L = d.lay;
  L.key = "needle"; L.name = "Needle";
  L.blurb = "A long, low, narrow ship of dark slate under a smoked canopy, its wings swept back and a fin at its tail.";
  Kit::Pal P{K.B("slate_tiles"), K.B("polished_blackstone"), K.B("polished_slate"), K.B("blackstone_bricks"), K.B("gray_stained_glass"), K.B("gray_stained_glass")};
  auto hw = [](int z) { return z <= -13 ? 1 : z <= -11 ? 2 : 3; };
  auto inside = [&](int x, int z) { return std::abs(x) <= hw(z); };
  auto roof = [](int, int) { return 3; };
  auto glass = [](int, int z) { return z <= -9; };
  auto window = [](int x, int y, int z) { return std::abs(x) == 3 && y == D + 1 && z >= -6 && z <= 6 && z % 3 == 0; };
  K.shell(-3, 3, -14, 12, inside, roof, glass, window, P);
  // the wings, swept back from the hull at the deck's level, their edges trimmed; the tail fin
  for (int x = 4; x <= 8; x++) for (int z = 1 + (x - 4); z <= 6; z++) for (int s : {-1, 1}) K.set(s * x, F, z, z == 6 || x == 8 || z == 1 + (x - 4) ? "polished_blackstone" : "blackstone_slab");
  for (int z = 9; z <= 12; z++) for (int y = D + 4; y <= D + 4 + (z - 9) / 2; y++) K.set(0, y, z, "slate_tiles");
  // the cockpit
  K.set(0, D, -10, "dark_oak_chair", 2);
  K.bridge(-11, -10); K.set(0, D, -12, "lectern", 2);
  // the cabin
  K.set(0, D, 0, "teleporter_pad");
  K.locker(-2, D, 2, 1);
  K.set(-2, D, -3, "crafting_table"); K.set(-2, D, -2, "furnace", 1);
  K.set(2, D, -3, "barrel", 3);
  K.fabricator(2, -2);
  K.set(2, D, 5, "black_bed", 0); K.set(2, D, 6, "black_bed", 4);
  K.bulkhead(8, -2, 2, 3, 0, P.hull);
  K.airlock(-3, -1, -1, P.hull, P.trim);
  // the engine
  const BlockId rust = K.B("oxidized_copper"), copper = K.B("cut_copper");
  for (int x = -1; x <= 1; x++) { K.set(x, D, 11, rust); K.set(x, D + 1, 11, x == 0 ? rust : copper); }
  for (int x : {-2, 2}) K.thruster(x, 13, copper, rust);
  K.set(0, D + 1, 13, copper);
  L.lamps = {{0, D + 3, -5}, {0, D + 3, 1}, {0, D + 3, 6}, {0, D + 3, 10}};
  L.emergency = {{-2, D, -6}, {2, D, 3}};
  L.breaker = {-3, D + 1, 9}; L.status = {-2, D, -8};
  L.litLamp = "ochre_froglight";
  K.lamps();
  K.set(L.breaker.x, L.breaker.y, L.breaker.z, "breaker_panel", 3);
  K.sign(-2, D, 9, "dark_oak_sign", 4, {"MAIN BREAKER", "use to throw"});
  { const char* S[4]; shipStatusLines(false, S); K.sign(L.status.x, L.status.y, L.status.z, "dark_oak_sign", 8, {S[0], S[1], S[2], S[3]}); }
  L.faults = {{"couplings", {3, D + 1, 10}}, {"focus", {1, D, -1}}, {"hull", {-1, D + 2, 12}}, {"cargo", {3, D + 1, 1}},
              {"drive", {0, D + 1, 11}}, {"tank", {-3, D + 2, 10}}, {"nav", {0, D, -12}}, {"jump", {3, D + 2, 9}}};
  L.hullBlock = "slate_tiles";
  K.faults();
  K.finish();
}

// ---------------------------------------------------------------- the clipper
void clipper(Design& d) {
  Kit K(d);
  ShipLayout& L = d.lay;
  L.key = "clipper"; L.name = "Clipper";
  L.blurb = "A ship of dark wood on copper ribs, a raised ridge down its roof and a glass bow, warm lamps inside.";
  Kit::Pal P{K.B("dark_oak_planks"), K.B("stripped_dark_oak_log"), K.B("spruce_planks"), K.B("copper_block"), K.B("glass"), K.B("glass_pane")};
  auto hw = [](int z) { return z <= -10 ? 1 : z == -9 ? 2 : z == -8 ? 3 : z >= 10 ? 3 : 4; };
  auto inside = [&](int x, int z) { return std::abs(x) <= hw(z); };
  auto roof = [](int x, int) { return std::abs(x) <= 1 ? 5 : 4; };
  auto glass = [](int, int z) { return z <= -8; };
  auto window = [](int x, int y, int z) { return std::abs(x) == 4 && (z == -5 || z == -1 || z == 3) && (y == D + 1 || y == D + 2); };
  K.shell(-4, 4, -10, 11, inside, roof, glass, window, P);
  // the copper ribs every third frame, over the roof and down the walls
  for (int z = -6; z <= 9; z += 3) for (int x = -4; x <= 4; x++) for (int y = D; y <= D + 5; y++) {
    const BlockId b = K.at(x, y, z);
    if (b == P.hull || b == P.trim) K.set(x, y, z, "cut_copper");
  }
  // the cockpit
  K.set(0, D, -7, "spruce_chair", 2);
  K.bridge(-8, -7); K.set(0, D, -9, "lectern", 2);
  // the cabin
  K.set(0, D, 0, "teleporter_pad");
  K.locker(-3, D, -3, 1);
  K.set(-3, D, -2, "furnace", 1); K.set(3, D, -3, "crafting_table");
  K.set(3, D, 1, "brown_bed", 0); K.set(3, D, 2, "brown_bed", 4);
  K.set(3, D, 3, "barrel", 3);
  K.fabricator(3, -2);
  K.set(-3, D, 0, "bookshelf");
  K.bulkhead(6, -3, 3, 4, 1, P.hull);
  K.airlock(-4, 1, -1, P.hull, P.trim);
  // the boiler room
  const BlockId copper = K.B("cut_copper"), cb = K.B("copper_block");
  for (int x = -1; x <= 1; x++) { K.set(x, D, 9, cb); K.set(x, D + 1, 9, copper); }
  K.set(0, D + 2, 9, "copper_grate");
  K.set(-3, D, 8, "cauldron"); K.set(3, D, 8, "blast_furnace", 3);
  for (int x : {-2, 0, 2}) K.thruster(x, 12, copper, K.B("oxidized_copper"));
  L.lamps = {{0, D + 5, -4}, {0, D + 5, 3}, {0, D + 5, 0}, {0, D + 5, 8}};
  L.emergency = {{-3, D, -5}, {3, D, 5}};
  L.breaker = {-4, D + 1, 7}; L.status = {-2, D, -6};
  L.litLamp = "shroomlight";
  K.lamps();
  K.set(L.breaker.x, L.breaker.y, L.breaker.z, "breaker_panel", 3);
  K.sign(-3, D, 7, "dark_oak_sign", 4, {"MAIN BREAKER", "use to throw"});
  { const char* S[4]; shipStatusLines(false, S); K.sign(L.status.x, L.status.y, L.status.z, "dark_oak_sign", 8, {S[0], S[1], S[2], S[3]}); }
  L.faults = {{"couplings", {4, D + 1, 8}}, {"focus", {1, D, -1}}, {"hull", {-2, D + 2, 11}}, {"cargo", {-4, D + 1, 2}},
              {"drive", {0, D + 1, 9}}, {"tank", {-3, D + 2, 10}}, {"nav", {0, D, -9}}, {"jump", {3, D + 2, 10}}};   // (the tank and the jump coil in the stern's walls, facing in)
  L.hullBlock = "dark_oak_planks";
  K.faults();
  K.finish();
}

const std::map<std::string, Design>& designs() {
  static const std::map<std::string, Design> M = [] {
    std::map<std::string, Design> m;
    scout(m["scout"]); hauler(m["hauler"]); disc(m["disc"]); needle(m["needle"]); clipper(m["clipper"]);
    return m;
  }();
  return M;
}

}  // namespace

const std::vector<std::string>& shipDesigns() { static const std::vector<std::string> V = {"scout", "hauler", "disc", "needle", "clipper"}; return V; }
namespace { ShipLayout g_custom; std::mutex g_customMu; }
void setCustomShipLayout(const ShipLayout& L) { std::lock_guard<std::mutex> lk(g_customMu); g_custom = L; g_custom.key = "custom"; }
const ShipLayout& shipLayout(const std::string& design) {
  if (design == "custom") return g_custom;
  const auto& M = designs(); auto it = M.find(design);
  return (it == M.end() ? M.at("scout") : it->second).lay;
}
const ShipBuilt& shipBuilt(const std::string& design) {
  static const ShipBuilt none;   // (a commissioned ship: its realm's land is saved; nothing to build anew)
  if (design == "custom") return none;
  const auto& M = designs(); auto it = M.find(design);
  return (it == M.end() ? M.at("scout") : it->second).built;
}
static json v3j(ivec3 v) { return json::array({v.x, v.y, v.z}); }
static ivec3 j3v(const json& a, ivec3 d = ivec3(0, -1000, 0)) { return a.is_array() && a.size() == 3 ? ivec3(a[0].get<int>(), a[1].get<int>(), a[2].get<int>()) : d; }
json customLayoutToJson(const ShipLayout& L) {
  json j = {{"name", L.name}, {"pad", v3j(L.pad)}, {"standOff", v3j(L.standOff)}, {"breaker", v3j(L.breaker)}, {"status", v3j(L.status)}, {"fabricator", v3j(L.fabricator)},
            {"computer", v3j(L.computer)}, {"lo", v3j(L.lo)}, {"hi", v3j(L.hi)}, {"hull", L.hullBlock}, {"litLamp", L.litLamp}, {"mainLamps", L.mainLamps}};
  j["darkLamp"] = L.darkLamp; j["emergencyLamp"] = L.emergencyLamp; j["emergencyOff"] = L.emergencyOff;
  j["lamps"] = json::array(); for (auto& l : L.lamps) j["lamps"].push_back(v3j(l));
  j["faults"] = json::object(); for (auto& [k, p] : L.faults) j["faults"][k] = v3j(p);
  return j;
}
ShipLayout customLayoutFromJson(const json& j) {
  ShipLayout L; L.key = "custom"; L.name = j.value("name", std::string("Your Ship")); L.blurb = "built by its crew";
  L.pad = j3v(j.value("pad", json()), ivec3(0, SHIP_DECK_Y, 0)); L.standOff = j3v(j.value("standOff", json()), ivec3(0, 0, 1));
  L.breaker = j3v(j.value("breaker", json())); L.status = j3v(j.value("status", json())); L.fabricator = j3v(j.value("fabricator", json())); L.computer = j3v(j.value("computer", json()));
  L.lo = j3v(j.value("lo", json()), ivec3(-8, SHIP_DECK_Y - 4, -8)); L.hi = j3v(j.value("hi", json()), ivec3(8, SHIP_DECK_Y + 6, 8));
  L.hullBlock = j.value("hull", std::string("hull_plate")); L.litLamp = j.value("litLamp", std::string("strip_light")); L.mainLamps = j.value("mainLamps", 0);
  L.darkLamp = j.value("darkLamp", std::string("redstone_lamp"));
  L.emergencyLamp = j.value("emergencyLamp", std::string("redstone_torch")); L.emergencyOff = j.value("emergencyOff", std::string());
  for (const json& a : j.value("lamps", json::array())) L.lamps.push_back(j3v(a));
  if (j.contains("faults") && j["faults"].is_object()) for (auto& [k, a] : j["faults"].items()) L.faults[k] = j3v(a);
  return L;
}
// the starting ship is the scout, the owner's example ship, in every new world: modular and upgradable by its parts. The
// rule can still name another design (tests); older worlds keep the design they stored (sim/level.cpp shipDesignOf).
std::string chooseShipDesign(const std::string& rule, i32 /*seed*/) {
  for (auto& k : shipDesigns()) if (k == rule) return k;
  return "scout";
}

} // namespace dq
