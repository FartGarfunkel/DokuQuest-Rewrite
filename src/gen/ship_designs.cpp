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
#include "gen/ship_shell.h"
#include "sim/ship_modules.h"
#include <mutex>
#include "core/registry.h"
#include "core/itemstack.h"
#include "common/noise.h"
#include <functional>
#include <tuple>
#include <set>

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
  void locker(int x, int y, int z, u8 m, const char* block = "sk_kit_locker") {
    set(x, y, z, block, m);
    json items = json::array(); for (int i = 0; i < 27; i++) items.push_back(nullptr);
    int n = 0;
    // (the reference's ship locker: a flashlight, 10 torches, 4 tins of food: ours a lantern, torches, bread; and the basic
    // space suit with its jetpack, which you start without: sim/ship.cpp)
    for (auto& [k, c] : std::vector<std::pair<const char*, int>>{{"ship_manual", 1}, {"lantern", 1}, {"torch", 10}, {"bread", 4},
                                                                {"patchwork_helmet", 1}, {"patchwork_suit", 1}, {"patchwork_boots", 1}, {"jetpack", 1}})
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
  // ---- fittings set flush on the rooms' real surfaces (the owner, 2026-12-02: lamps, beacons and panels floated off the
  // walls). A measured module's room is its inner loft at 7/6 blocks a metre (gen/module_shape.h), so its walls stand back
  // of the cells' faces (the hab's about half a block), its chamfers lean and its ceiling is over the cells' tops; a fitting
  // laid in a cell against one is moved there (world/placement.h: its offset in sixteenths, turned and leaned to the
  // surface's lie), so it's drawn, bumped into and used where it sits (what each puts to its surface: gen/ship_shell.h).
  // a fitting's model point (its cell at c, design space; meta its turn) in hull space, through a place record
  static vec3 fitPoint(ivec3 c, u8 turn, const PlaceRec& r, vec3 mp) {
    static const float TURN[4] = {0.f, -PI / 2, PI, PI / 2};   // (assets/prop_lowpoly.h propCellMatrix)
    const mat4 sq = glm::rotate(glm::translate(mat4(1), vec3(0.5f, 0.5f, 0.5f)), TURN[turn & 3], vec3(0, 1, 0));
    const vec3 local = vec3(placeRecMatrix(r) * sq * vec4(mp, 1));
    return vec3((float)c.x, (float)(c.y - D), (float)c.z) + local - vec3(0.5f, 0.f, 0.f);   // (hull x: a cell's middle at its x)
  }
  // its turn as the prop layer reads it (a six-way machine's front turned to its prop's: assets/prop_lowpoly.h propMeta)
  u8 fitTurn(BlockId id, u8 meta) const {
    if (!R.blocks[id].has("facing6")) return meta & 3;
    static const u8 T6[6] = {0, 0, 2, 0, 1, 3};
    return T6[std::min(5, meta & 7)];
  }
  // the record that sets one flush (empty: no surface found near it)
  static PlaceRec flushRec(const ShipRooms& rooms, ivec3 c, u8 turn, const ShipMount& m) {
    PlaceRec none;
    // its sample points (model space) and the way it goes to its surface
    std::vector<vec3> pts;
    vec3 way;   // (model space)
    if (m.kind == ShipMount::CEIL) {
      way = vec3(0, 1, 0);
      for (float x : {m.x0, 0.5f * (m.x0 + m.x1), m.x1}) for (float z : {m.y0, 0.5f * (m.y0 + m.y1), m.y1}) pts.push_back(vec3(x, m.z0, z));
    } else {
      way = vec3(0, 0, -1);   // (back toward the wall; set in a wall, its face goes back to the wall's the same way)
      for (float x : {m.x0, 0.5f * (m.x0 + m.x1), m.x1}) for (float y : {m.y0, 0.5f * (m.y0 + m.y1), m.y1}) pts.push_back(vec3(x, y, m.z0));
    }
    const vec3 mid = 0.25f * (pts[0] + pts[2] + pts[6] + pts[8]);
    // the surface's lie behind its middle: five rays out along its way, the plane through where they meet it
    const vec3 o = fitPoint(c, turn, none, mid), d = glm::normalize(fitPoint(c, turn, none, mid + way) - o);
    const vec3 u = glm::normalize(glm::cross(d, std::fabs(d.y) > 0.9f ? vec3(1, 0, 0) : vec3(0, 1, 0))), v = glm::cross(d, u);
    auto hitAt = [&](vec3 from, vec3& h) { float t; if (!shipSurfaceAlong(rooms, from, d, 2.5f, t)) return false; h = from + d * t; return true; };
    vec3 h0, hu0, hu1, hv0, hv1;
    if (!hitAt(o, h0)) return none;
    vec3 want = d;   // (its way onto the surface: against the surface's normal)
    if (m.kind != ShipMount::CEIL && hitAt(o + u * 0.12f, hu0) && hitAt(o - u * 0.12f, hu1) && hitAt(o + v * 0.12f, hv0) && hitAt(o - v * 0.12f, hv1)) {
      vec3 n = glm::cross(hu0 - hu1, hv0 - hv1);
      if (glm::length(n) > 1e-5f) { n = glm::normalize(n); if (glm::dot(n, d) < 0) n = -n; want = n; }
    }
    // its turn and lean: as laid, turned to the surface's lie in plan (a sixteenth of a turn at a time), and (a panel set in
    // the hull) leaned onto a sloping face too (a degree at a time)
    std::vector<PlaceRec> turns{PlaceRec{}};
    if (m.kind != ShipMount::CEIL) {
      const bool alongX = std::fabs(d.x) > std::fabs(d.z);
      for (int lean = 0; lean < (m.lean ? 2 : 1); lean++) {
        PlaceRec best; float bestErr = 1e9f;
        for (int yaw = -2; yaw <= 2; yaw++) for (int tilt = lean ? -60 : 0; tilt <= (lean ? 60 : 0); tilt++) {   // (the rooms' upper chamfers lean about 49 degrees)
          PlaceRec r; r.yaw = (u8)((yaw + 16) % 16);
          (alongX ? r.tiltZ : r.tiltX) = (i8)tilt;
          vec3 w2 = want; if (!lean) { w2.y = 0; if (glm::length(w2) < 1e-4f) continue; w2 = glm::normalize(w2); }
          const vec3 dd = glm::normalize(fitPoint(c, turn, r, mid + way) - fitPoint(c, turn, r, mid));
          const float err = std::acos(std::clamp(glm::dot(dd, w2), -1.f, 1.f)) + 0.002f * (float)(std::abs(yaw) * 8 + std::abs(tilt));   // (the least turn)
          if (err < bestErr) { bestErr = err; best = r; }
        }
        if (std::abs((int)(i8)best.tiltX) + std::abs((int)(i8)best.tiltZ) < 4) best.tiltX = best.tiltZ = 0;   // (a lean of a few degrees: none)
        if (!(best == PlaceRec{})) turns.push_back(best);
      }
    }
    // then, at each height it may slide to, moved along its way till its nearest point meets the surface: the place where it
    // sits most wholly on one face (its points' gaps the least apart), the least moved from where it was laid
    PlaceRec chosen; float chosenCost = 1e9f;
    for (const PlaceRec& R0 : turns) for (int dy = -m.slide; dy <= m.slide; dy++) {
      PlaceRec r = R0; r.dy = (i8)dy;
      const vec3 dd = glm::normalize(fitPoint(c, turn, r, mid + way) - fitPoint(c, turn, r, mid));
      float lo = 1e9f, hi = -1e9f; bool all = true;
      for (const vec3& q : pts) { const vec3 p = fitPoint(c, turn, r, q); float t; if (shipSurfaceAlong(rooms, p, dd, 2.f, t)) { lo = std::min(lo, t); hi = std::max(hi, t); } else all = false; }
      if (!all) continue;
      const float cost = (hi - lo) + 0.004f * (float)std::abs(dy) + 0.0005f * (float)(std::abs((int)(i8)r.tiltX) + std::abs((int)(i8)r.tiltZ));
      if (cost >= chosenCost) continue;
      const vec3 off = dd * lo * 16.f;
      chosen = r; chosenCost = cost;
      chosen.dx = (i8)std::lround(off.x); chosen.dy = (i8)(dy + std::lround(off.y)); chosen.dz = (i8)std::lround(off.z);
    }
    return chosenCost < 1e8f ? chosen : none;
  }
  void flushFittings(const ShipAssembly& A) {
    const ShipRooms rooms = shipRooms(A);
    if (rooms.rooms.empty()) return;
    for (auto& [k, cell] : d.built.cells) {
      if (!cell.id) continue;
      const ShipMount* m = shipMountOf(R.blocks[cell.id].key);
      if (!m) continue;
      auto [x, y, z] = k;
      const ivec3 c(x, y, z);
      // a panel set in a wall only where it is in one (its back in the wall; on the deck it stands as it is); one up off the
      // deck is on a wall, its face taken back to the wall's (the cabin's repair panels, laid in the last open cell before
      // the measured wall, hung in the room a block off it)
      const u8 turn = fitTurn(cell.id, cell.meta);
      if (m->kind == ShipMount::SET && y == D && shipInRoom(rooms, fitPoint(c, turn, PlaceRec{}, vec3(0, 0, -0.3f)))) continue;
      const PlaceRec r = flushRec(rooms, c, turn, *m);
      if (!r.empty()) d.built.placed[k] = r;
    }
  }
  void finish() {   // the bounds
    ShipLayout& L = d.lay;
    // a deck under every fitting at deck height: a fitting set into a measured room's side stands where its shape has wall,
    // with nothing under it (the wall terminal's column by the pad: stepping into it you fell through the floor)
    {
      const BlockId hull = B("sk_hull_cell");
      std::vector<ivec3> under;
      for (auto& [k, c] : d.built.cells) {
        auto [x, y, z] = k;
        if (y != SHIP_DECK_Y || c.id == 0 || c.id == hull) continue;
        if (d.built.cells.find({x, y - 1, z}) == d.built.cells.end()) under.push_back(ivec3(x, y - 1, z));
      }
      for (const ivec3& u : under) set(u.x, u.y, u.z, hull);
    }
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
      u8 m = e.x > 0 ? 1 : e.x < 0 ? 3 : 0;   // (its back to the side wall it's on: the hull's cells aren't opaque, so the first opaque neighbour turned it any way)
      if (e.x == 0) for (u8 k = 0; k < 4; k++) { const BlockId b = at(e.x + N[k].x, e.y, e.z + N[k].z); if (b && R.tOpaque[b]) { m = k; break; } }   // (the wall, not a crate)
      set(e.x, e.y, e.z, d.lay.emergencyLamp.c_str(), m);
    }
  }
};

// ---------------------------------------------------------------- the scout
// Every module one low-poly mesh inside and out (gen/module_shape.h): its walls, glass and deck drawn by the hull, under
// them only invisible cells (the deck you stand and build on, collision and air); every fitting the kit's own low-poly
// prop (no stone, wood, chests or cubes aboard). Warm timber over the cabin, lanterns on the walls and hung from the
// ceiling (warm pools), the screens' cool light against them. Short and stout (the owner's shots: about three times as
// long as it stands, gear and cowl in), at 7/6 blocks a metre, in three modules along its length:
//   cockpit  z -11..-4: the reference's cockpit d measured (tools/port/ship_parts/cockpits.py), its flange against the hab
//            at z -3; its bridge z -9..-5 under the raked windscreen and the side glass, its round doorway through the
//            bulkhead at z -4
//   hab      z -3..3: the reference's 1x1 room core measured (tools/port/ship_parts/habs.py hab_core_1x1): one room, an
//            octagon 5 wide and 3 high (x -2..2) under timber, the pad at its middle (the origin); the big doorway in its
//            port wall z -1..2 near its back (the owner's shots: just before the engines), its ramp let down landed
//   engine   z 4..10: the reference's 1x1 room core (engines.py), its bulkhead at z 4 with a round doorway, the engine
//            room z 5..10, its stern closed; the cowl over it and the triple stacks on its sides (mounts)
// The way aboard is the doorway: an air curtain across it (walked through, the air kept in: sim/rooms.h), the warm room
// on show from outside.
//   bridge  z -9..-5, 5 wide, 3 high at its back under the ceiling's light run: the captain's seat facing the windscreen,
//           the helm console before it between the computer and its tube monitor, a holo panel, the status kiosk, a crew
//           seat and a locker at the back, a lamp hung there; the deck under the windscreen clear
//   cabin   what you see through the doorway, across from it along the starboard wall: the workbench and its tool rack,
//           the wall terminal, containers and crates, a datapad, lanterns over them;
//           the bunk bed at the starboard wall's fore end; the locker and a container in the port fore corner, the
//           fabricator in the port aft corner by the doorway; the pad in the middle, a lamp hung inside the doorway
//   engines z 5..10 behind the bulkhead: the breaker, the drive core (its manifold, coils and cable trays), the fuel tank
//           and the life support, every machine a low-poly prop
// The same scout with the other nose the owner may pick (scout_c9: the reference's cockpit c9, a narrow faceted glass head
// with a bubble nose): its bridge three wide and two high, so only the seat, the helm, the computer and its monitor, the
// status kiosk and the holo panel are in it (the computer and its monitor the dash, no helm console); the crew seat and
// the locker go to the engine room's fore end.
// corvette: every new world's start, the reference starter's arrangement snapped from the same parts (data/space/
// ship_modules.json "corvette"): the cabin a closed 1x1 room core (no side doorway), the engine room open at its back into
// the stern airlock, boarded up the ramp let down from the airlock's round stern doorway; its rooms' fittings the scout's
void scout(Design& d, bool c9 = false, bool corvette = false) {
  Kit K(d);
  ShipLayout& L = d.lay;
  L.key = corvette ? "corvette" : c9 ? "scout_c9" : "scout"; L.name = corvette ? "Corvette" : c9 ? "Scout (bubble nose)" : "Scout";
  L.blurb = corvette ? "A snapped-together corvette: a glass-nosed wedge of a bridge, a warm closed cabin round the pad, the engine room, and the stern airlock you walk up its ramp into."
          : c9 ? "The scout with a bubble-nosed glass cockpit: a narrow bridge, a warm cabin round the pad with a big doorway, an engine room behind."
               : "A small scout, short and stout: a glass-nosed wedge of a bridge, a warm cabin round the pad with a big doorway, an engine room behind.";
  // ---- the shell: the scout's modules' cells (gen/ship_shell.h, their templates in data/space/ship_modules.json): each
  // module's deck, its room's air, the invisible cells round it and under its glass, its bulkheads with their round
  // doorways; the hab's doorway an air curtain in its port wall
  ShipAssembly A;
  const bool haveA = shipAssembly(L.key, 0, A);
  if (haveA)
    for (const ShellCell& c : shipShell(A)) {
      K.set(c.p.x, c.p.y, c.p.z, c.air ? AIR : K.B(c.key.c_str()), c.meta);
      if (c.doorway) L.doorways.push_back(c.p);
    }
  // ---- the bridge: the wedge cockpit's room (its deck z -9..-5, five wide and three high at its back, two under the
  // windscreen, one in its foot at z -9; z -4 the doorway's short tunnel from the cabin): the captain's seat at z -6
  // facing the windscreen (where the reference's pilot sits, under the side glass's start), the helm console before it
  // between the computer and its tube monitor, the keyboard by the pilot's left hand, a holo panel, the status kiosk and a
  // crew seat at the room's back, a locker; a lamp hung from the ceiling over the door; the deck under the windscreen clear
  if (c9) {   // (the narrow bubble-nosed bridge, z -8..-5: the seat under the ridge's glass, the computer and its monitor its dash
    // either side, the deck before it clear into the nose)
    K.set(0, D, -7, "sk_captain_seat", 2);
    L.computer = ivec3(0, -1000, 0);   // (no computer at the dash: see below)
    K.set(0, D + 2, -5, "sk_hanging_lamp", 0);
    L.status = {1, D, -5};                                  // (by the door: the way to the nose past the seat kept clear)
    K.set(L.status.x, L.status.y, L.status.z, "sk_status_screen", 1);
  } else {
  K.set(0, D, -6, "sk_captain_seat", 2);                     // (its back toward the cabin: you face the windscreen)
  K.set(0, D, -7, "sk_helm_console", 0);
  // (no computer, tube monitor or keyboard at the helm (the owner, 2026-12-03): using them only turned you to the monitor,
  // and the helm carries its own flight displays; the computer is a fitting the crew can build where they want one)
  L.computer = ivec3(0, -1000, 0);
  K.set(2, D, -5, "sk_crew_seat", 2);                       // (the deck under the windscreen left clear: the view out and down)
  // (no locker or burnt panel on the bridge's deck (the owner, 2026-12-03): the locker stands by the cabin's, the nav's
  // panel is in the cabin's wall by the hull's)
  // (no holo display standing on the deck: the owner's rule, screens on walls or desks, never the floor)
  K.set(0, D + 2, -5, "sk_hanging_lamp", 0);                // (a warm pool at the room's back; the dash lit by its screens and the sky)
  L.status = {-2, D, -5};
  K.set(L.status.x, L.status.y, L.status.z, "sk_status_screen", 3);
  }
  { const char* S[4]; shipStatusLines(false, S); d.built.entities[{L.status.x, L.status.y, L.status.z}] = json{{"type", "sign"}, {"lines", {S[0], S[1], S[2], S[3]}}}; }

  // ---- the cabin (z -3..3), the pad in its middle: across from the doorway (what you see from outside, warm under the
  // lanterns) the workbench and its tool rack, the wall terminal, the holo panel and a seat at them, containers and crates,
  // a datapad; the bunk bed at the starboard wall's fore end; the locker (what's left aboard) and a container in the port
  // fore corner, the fabricator in the port aft corner by the doorway; the bridge's round doorway at z -4 kept clear
  // (x -1..1), and the way in from the doorway (x -2..-1, z -1..2) to the pad
  K.set(0, D, 0, "teleporter_pad");
  K.set(2, D, -2, "sk_bunk", 0); K.set(2, D, -3, "sk_bunk", 4);   // (the head toward the bow)
  K.set(2, D + 1, -2, "sk_bunk_top", 0); K.set(2, D + 1, -3, "sk_bunk_top", 4);
  K.set(2, D, -1, "sk_maint_bench", 1);                      // (the crafting bench: its 3 x 3 grid inlaid in its top, its pegboard of tools up the wall)
  K.set(2, D, 0, "sk_wall_terminal", 1);
  // (no seat at the terminal: it stood beside the pad, in the way between where you wake and the ship's mind)
  K.set(2, D, 2, "sk_container_teal", 0); K.set(2, D + 1, 2, "sk_wood_crate", 1);
  K.set(2, D, 3, "sk_wood_crate", 0); K.set(2, D + 1, 3, "sk_clutter_datapad", 1);
  K.locker(-2, D, -3, 3, "sk_kit_locker");                   // (what's left aboard)
  K.set(-2, D, -2, "sk_container_red", 0);
  K.set(-2, D, -1, "sk_kit_locker", 3);                       // (a spare, beside the container)
  // the ship's computer and its tube monitor (on its own low desk, the keyboard in front of it) along the port wall between
  // the lockers and the fabricator, facing the pad: its RUN, PROG and DEBUG tabs (ui/screen_apps.cpp; the owner, 2026-12-03)
  L.computer = {-2, D, 0};
  K.set(-2, D, 0, "ship_computer", 3); K.set(-2, D, 1, "computer_monitor", 3);
  K.fabricator(-2, 3, 5);                                     // (six-way: its front toward +x, into the room)
  K.set(-2, D + 2, -3, "sk_wall_lamp", 3);
  K.set(2, D + 2, -1, "sk_wall_lamp", 1); K.set(2, D + 2, 2, "sk_wall_lamp", 1);   // (across from the doorway: the room lit for the look in)
  K.set(-1, D + 2, 1, "sk_hanging_lamp", 0);                  // (inside the doorway: its warm light the first thing you see)

  // ---- the engine room (z 5..10): its machines along its walls, each set half into the wall (gen/ship_shell.h's mounts),
  // the way down its middle (x -1..1) clear from the cabin to the airlock and its ramp (the owner, 2026-12-03). No main
  // breaker: the ship's mind brings the power back when it's rebooted (sim/ship_mind.h)
  L.breaker = ivec3(0, -1000, 0);
  K.set(-2, D, 8, "sk_drive_base", 3); K.set(-2, D + 1, 8, "sk_drive_coil", 3); K.set(-2, D + 2, 8, "sk_drive_cap", 3);   // the drive core, up the port wall
  K.set(-2, D, 7, "fuel_tank", 3); K.set(2, D, 7, "life_support", 1);
  K.set(-2, D, 10, "sk_pallet_rack", 0); if (!c9) K.set(2, D, 10, "sk_pallet_rack", 0);
  K.set(2, D, 9, "sk_kit_locker", 1);   // (the locker by the way out: against the starboard wall facing the aisle, off the airlock's hatch)

  // ---- lamps: cells in the ceiling's row down the cabin and the engine room giving the ceiling's light (dark till the
  // breaker's thrown; the modules' meshes draw the light runs: tools/port/ship_lamp_cells.py); the red emergency lights
  // on the walls
  L.lamps = {{0, D + 3, -2}, {0, D + 3, 2}, {0, D + 3, 7}, {0, D + 3, 9}, {0, D + 3, 0}};
  L.mainLamps = 3;
  L.litLamp = "sk_lamp_cell"; L.darkLamp = "sk_lamp_cell_off";
  L.emergency = {{-2, D + 1, -3}, {2, D + 1, 5}};                        // (beacons on the walls, west and east; the east one clear of the couplings' panel)
  L.emergencyLamp = "sk_emergency_beacon"; L.emergencyOff = "sk_emergency_beacon_off";
  if (corvette) {   // the stern airlock (z 11..17): a lamp hung over the way in; its deck all hatch, so nothing stands on it
    // (the ramp's button on its starboard wall comes with the module: data/space/ship_modules.json airlock_stern)
    K.set(0, D + 2, 13, "sk_hanging_lamp", 0);
  }
  K.lamps();
  // the burnt-out panels: in the engine room's walls (the couplings, the tank, the jump), the drive's coil, the cabin's port
  // wall (the hull, and the nav beside it: the owner, 2026-12-03, nothing burnt out on the bridge's deck), on the cabin's
  // deck by the pad (the focus) and at its aft end (the cargo)
  L.faults = {{"couplings", {3, D + 1, 6}}, {"focus", {1, D, -1}}, {"hull", {-3, D + 1, -2}}, {"cargo", {1, D, 3}},
              {"drive", {3, D + 1, 8}}, {"tank", {-3, D + 1, 9}}, {"nav", {-3, D + 1, -1}}, {"jump", {3, D + 2, 9}}};   // (each set in its wall, mended a
  // mended panel there; the star charts are the helm's: sim/ship.cpp)
  if (corvette && haveA) {   // the corvette's measured cabin is wider than the scout's: the panels the scout keeps on the deck
    // by its pad (the focus, the cargo beam) set into the cabin's walls at chest height instead, never standing mid-floor
    const BlockId hullId = K.B("sk_hull_cell");
    auto onWall = [&](int side, int z0, int z1) -> ivec3 {   // the first clear spot against that wall, z0 toward z1
      for (int z = z0; z != z1 + (z1 >= z0 ? 1 : -1); z += (z1 >= z0 ? 1 : -1))
        for (int x = side; std::abs(x) <= 9; x += side) {
          const BlockId b = K.at(x, D + 1, z);
          if (b == 0) continue;
          if (b == hullId) return ivec3(x - side, D + 1, z);
          break;   // (a fitting in the way: the next row along)
        }
      return ivec3(0, -1, 0);
    };
    const ivec3 focus = onWall(1, -1, -3), cargo = onWall(1, 2, 0);
    if (focus.y > 0) L.faults["focus"] = focus;
    if (cargo.y > 0 && cargo != focus) L.faults["cargo"] = cargo;
  }
  L.hullBlock = "sk_hull_cell";   // (the hull patched: the wall's own mesh again)
  K.faults();
  // every fitting on a wall or hung from the ceiling set onto the modules' real surfaces
  if (haveA) K.flushFittings(A);
  // the sky kept out where a fitting stands in one of the hull's invisible cells (a lamp hung in the ceiling's row, a terminal
  // in a wall's): those cells are light-tight, a fitting isn't, and past it the cell outside the room was left open (the
  // corvette's cabin has nothing over its ceiling's row), so the sky shone straight down through the cabin's lamps into the
  // room. The open cell over each such fitting, outside the rooms, is closed with a hull cell (invisible, under the hull
  // drawn; the sky comes from above, so sideways it's no more than a glass pane's)
  if (haveA) {
    std::set<std::tuple<int, int, int>> room, walls;
    for (const ShellCell& c : shipShell(A)) {
      const auto k = std::make_tuple(c.p.x, c.p.y, c.p.z);
      if (c.air || c.doorway) { room.insert(k); walls.erase(k); } else { walls.insert(k); room.erase(k); }
    }
    const BlockId hull = K.B("sk_hull_cell");
    std::vector<ivec3> close;
    for (const auto& [x, y, z] : walls) {
      const BlockId b = K.at(x, y, z);
      if (!b || reg().block(b).opaque || reg().block(b).key == "sk_glass_cell" || reg().block(b).key == "sk_canopy") continue;
      if (K.at(x, y + 1, z) == AIR && !room.count(std::make_tuple(x, y + 1, z))) close.push_back(ivec3(x, y + 1, z));
    }
    for (const ivec3& n : close) K.set(n.x, n.y, n.z, hull, 0);
  }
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
  K.locker(-4, D, 2, 3);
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
  K.locker(-7, D, 1, 3);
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
  K.locker(-2, D, 2, 3);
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
  K.locker(-3, D, -3, 3);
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
    scout(m["scout"]); scout(m["scout_c9"], true); scout(m["corvette"], false, true); hauler(m["hauler"]); disc(m["disc"]); needle(m["needle"]); clipper(m["clipper"]);
    return m;
  }();
  return M;
}

}  // namespace

const std::vector<std::string>& shipDesigns() { static const std::vector<std::string> V = {"corvette", "scout", "scout_c9", "hauler", "disc", "needle", "clipper"}; return V; }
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
