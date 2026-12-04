// assets/prop_lowpoly.cpp — the low-poly props' builders (see prop_lowpoly.h). Each is chamfered boxes, tapered shafts and
// faceted balls from the low-poly kit, in flat colours from the ship kit's palette (docs/research/SHIP_KIT_NOTES.md 6.2),
// with glowing parts unlit. Model space: one block across (x, z -0.5..0.5), the floor at y = -0.5, the back toward -z;
// seated or standing at a fitting, you face +z.
//   captain_seat   the helm: a pedestal, a padded seat and a high raked back with its headrest, armrests, the flight
//                  stick under the right hand and the throttle under the left, lit tips, azure trim down the back
//   crew_seat      the same make, a lower back, plain armrests, one line of trim
//   helm_console   a cabinet, a desk raked toward you with a row of lit buttons, three screens standing behind it (the
//                  middle one square on, the side ones turned toward you): green text, amber bars, an azure sweep
//   cargo_crate    a chamfered steel box, orange guards up its corners, a lid seam, handles, a yellow stencil plate
//   bunk_*         a bunk bed, two blocks long and two berths high: its four halves (foot and head, lower and upper):
//                  full-height posts at the ends, rails and decks, white mattresses, a blanket at the foot, a pillow and
//                  headboard at the head, guard rails and a reading lamp up top, a ladder up the foot end
//   kit_locker     a tall cabinet, two doors with vents and handles, a number plate each, an amber light over them
//   bulk_crate     a heavy steel crate in the kit's bulk-crate panels, dark corner posts, grips, lifting bars on its lid
//   ship_computer, crt_monitor, keyboard_stand, status_kiosk, wall_terminal, emergency_beacon(_off), hanging_lantern, and
//   the clutter (mugs, datapad, toolbox, cable_coil): assets/prop_computers.cpp
#include "assets/prop_lowpoly.h"
#include "assets/item_lowpoly_kit.h"
#include "assets/prop_parts.h"
#include "assets/prop_data.h"
#include "world/placement.h"
#include "sim/prop_store.h"
#include <functional>
#include <map>
#include <cstdlib>
#include <algorithm>

namespace dq {

using namespace lpi;

namespace {

const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);

// the bunk bed whole, for its item in a slot or a hand: its four halves where they stand (head toward -z, the upper berth
// over the lower), shrunk by half into one cell
void bunkItem(Kit& K) {
  struct Part { void (*fn)(Kit&); vec3 at; };
  const Part parts[4] = {{prop::bunkHeadP, vec3(0, 0, -0.5f)}, {prop::bunkFootP, vec3(0, 0, 0.5f)}, {prop::bunkTopHeadP, vec3(0, 1, -0.5f)}, {prop::bunkTopFootP, vec3(0, 1, 0.5f)}};
  for (const Part& pt : parts) {
    const size_t q0 = K.quads.size();
    pt.fn(K);
    for (size_t i = q0; i < K.quads.size(); i++) for (auto& v : K.quads[i].v) v.p += pt.at;
  }
  for (auto& q : K.quads) for (auto& v : q.v) v.p = vec3(v.p.x * 0.5f, -0.5f + (v.p.y + 0.5f) * 0.5f, v.p.z * 0.5f);
}

// a builder, its triangle budget, and what it spans past its own cell (a hull piece reaches over the cells round it)
struct Builder { void (*fn)(Kit&); size_t budget; vec3 lo = vec3(-0.5f), hi = vec3(0.5f); bool wall = false; };   // (wall: hung on a wall, not standing on the floor)
const std::map<std::string, Builder>& builders() {
  static const std::map<std::string, Builder> B = {
      {"captain_seat", {prop::captainSeat, 1200, vec3(-0.5f), vec3(0.5f, 1.05f, 0.5f)}},
      {"crew_seat", {prop::crewSeat, 900, vec3(-0.5f), vec3(0.5f, 0.75f, 0.5f)}},
      {"helm_console", {prop::helmConsole, 1800, vec3(-0.5f), vec3(0.5f, 0.85f, 0.5f)}},
      {"cargo_crate", {prop::cargoCrate, 600}},
      {"wood_crate", {prop::woodCrateP, 600}},
      {"bulk_crate", {prop::bulkCrateP, 600}},
      {"container_teal", {prop::containerTealP, 600}},
      {"container_red", {prop::containerRedP, 600}},
      {"container_ochre", {prop::containerOchreP, 600}},
      {"bunk_foot", {prop::bunkFootP, 1000}},
      {"bunk_head", {prop::bunkHeadP, 1000}},
      {"bunk_top_foot", {prop::bunkTopFootP, 1000}},
      {"bunk_top_head", {prop::bunkTopHeadP, 1000}},
      {"bunk_item", {bunkItem, 4000}},
      {"kit_locker", {prop::kitLocker, 600}},
      {"wall_lantern", {prop::wallLantern, 600, vec3(-0.5f), vec3(0.5f), true}},
      {"rift_compass_panel", {prop::riftCompassPanel, 900, vec3(-0.5f), vec3(0.5f), true}},   // (the fragment trail's: assets/prop_rift.cpp)
      {"waystone", {prop::waystoneP, 1200, vec3(-0.5f), vec3(0.5f, 0.9f, 0.5f)}},                      // (the waystones: assets/prop_way.cpp)
      {"waystone_top", {prop::waystoneTopP, 2000, vec3(-0.5f), vec3(0.5f, 0.7f, 0.5f)}},
      {"waystone_runes", {prop::waystoneRunesP, 1400, vec3(-0.5f), vec3(0.5f, 1.5f, 0.5f), true}},   // (light over the stone: no foot of its own)
      {"waystone_item", {prop::waystoneItemP, 2400}},
      {"way_gate_band", {prop::wayGateBandP, 400, vec3(-1.4f, -1.9f, -0.1f), vec3(1.4f, 1.9f, 0.1f), true}},
      {"way_gate_stone", {prop::wayGateStoneP, 200, vec3(-0.5f), vec3(0.5f), true}},
      {"tool_rack", {prop::toolRackP, 800, vec3(-0.5f), vec3(0.5f), true}},
      // the ship's other interior fittings (assets/prop_ship_fittings.cpp)
      {"medi_pod", {prop::mediPodP, 1200, vec3(-0.5f), vec3(0.5f, 0.82f, 0.5f)}},
      {"waste_unit", {prop::wasteUnitP, 1000}},
      {"living_wall", {prop::livingWallP, 1000, vec3(-0.5f), vec3(0.5f, 0.98f, 0.5f)}},
      {"cargo_rack", {prop::cargoRackP, 1400, vec3(-0.5f), vec3(0.5f, 0.92f, 0.5f)}},
      {"maint_bench", {prop::maintBenchP, 1600, vec3(-0.5f), vec3(0.5f, 1.32f, 0.5f)}},
      {"nutrition_unit", {prop::nutritionUnitP, 1200, vec3(-0.5f), vec3(0.5f, 0.84f, 0.5f)}},
      {"refiner_unit", {prop::refinerUnitP, 1200}},
      {"mission_radar", {prop::missionRadarP, 1200, vec3(-0.5f), vec3(0.5f), true}},
      {"mini_portal", {prop::miniPortalP, 1200, vec3(-0.5f), vec3(0.5f, 1.1f, 0.5f)}},
      {"holo_shelf", {prop::holoShelfP, 1600, vec3(-0.5f), vec3(0.5f, 0.8f, 0.5f)}},
      {"paint_rack", {prop::paintRackP, 1800, vec3(-0.5f), vec3(0.5f, 0.82f, 0.5f)}},
      {"menu_tablet", {prop::menuTablet, 1400, vec3(-0.5f), vec3(0.5f), true}},   // (held in the hands, never placed: render/item_layers.cpp; "wall": its foot on no floor)
      {"tablet_clip", {prop::tabletClip, 600, vec3(-0.5f), vec3(0.5f), true}},     // (at the hip: render/char_layer.cpp)
      {"tablet_strap", {prop::tabletStrap, 100, vec3(-0.5f, -1.f, -0.5f), vec3(0.5f), true}},
      {"canopy_bay", {prop::canopyBay, 2400, vec3(-2.75f, -0.5f, -0.3f), vec3(2.75f, 3.6f, 2.7f)}},
      {"ship_computer", {prop::shipComputerP, 1200, vec3(-0.5f), vec3(0.5f, 1.0f, 0.5f)}},
      {"crt_monitor", {prop::crtMonitorP, 1200, vec3(-0.5f), vec3(0.5f, 1.25f, 0.5f)}},
      {"keyboard_stand", {prop::keyboardStandP, 600}},
      {"status_kiosk", {prop::statusKioskP, 1200, vec3(-0.5f), vec3(0.5f, 1.55f, 0.5f)}},
      {"wall_terminal", {prop::wallTerminalP, 1200, vec3(-0.5f), vec3(0.5f, 1.5f, 0.5f)}},
      {"emergency_beacon", {prop::beaconOnP, 600, vec3(-0.5f), vec3(0.5f), true}},
      {"emergency_beacon_off", {prop::beaconOffP, 600, vec3(-0.5f), vec3(0.5f), true}},
      {"ramp_button", {prop::rampButtonP, 700, vec3(-0.5f), vec3(0.5f), true}},
      {"hanging_lantern", {prop::hangingLanternP, 600, vec3(-0.5f), vec3(0.5f), true}},
      {"mugs", {prop::mugsP, 600}},
      {"datapad", {prop::datapadP, 600}},
      {"toolbox", {prop::toolboxP, 600}},
      {"cable_coil", {prop::cableCoilP, 600}},
      {"burnt_panel", {prop::burntPanelP, 1000, vec3(-0.5f), vec3(0.5f, 0.5f, 0.9f)}},   // (its hatch swung out into the room)
      // the stations' fittings (assets/prop_station.cpp)
      {"railing", {prop::railingP, 400, vec3(-0.5f), vec3(0.5f, 0.62f, 0.5f)}},
      {"shop_counter", {prop::shopCounterP, 600}},
      {"kiosk_terminal", {prop::kioskTerminalP, 900, vec3(-0.5f), vec3(0.5f, 0.66f, 0.5f)}},
      {"job_board", {prop::jobBoardP, 600, vec3(-0.5f), vec3(0.5f), true}},
      {"shipyard_console", {prop::shipyardConsoleP, 900, vec3(-0.5f), vec3(0.5f, 0.7f, 0.5f)}},
      {"fuel_pump", {prop::fuelPumpP, 900}},
      {"med_pod", {prop::medPodP, 1200, vec3(-0.5f), vec3(0.5f, 0.55f, 0.5f)}},
      {"floodlight", {prop::floodlightP, 600, vec3(-0.5f), vec3(0.5f), true}},
      {"pad_post", {prop::padPostP, 600}},
      {"plant_pot", {prop::plantPotP, 600}},
      {"bench", {prop::benchP, 600}},
      {"standing_lamp", {prop::standingLampP, 600, vec3(-0.5f), vec3(0.5f, 0.8f, 0.5f)}},
      {"stair_step", {prop::stairStepP, 600}},
      {"fabricator", {prop::fabricatorP, 1200, vec3(-0.5f), vec3(0.5f, 1.0f, 0.5f)}},
      {"breaker", {prop::breakerP, 1000, vec3(-0.5f), vec3(0.5f, 0.5f, 0.7f)}},
      {"fuel_tank", {prop::fuelTankP, 1000}},
      {"life_support", {prop::lifeSupportP, 1000}},
      {"nav_table", {prop::navTableP, 800}},
      {"drive_base", {prop::driveBaseP, 1000}},
      {"drive_coil", {prop::driveCoilP, 1000}},
      {"drive_cap", {prop::driveCapP, 1000}},
      {"mended_panel", {prop::mendedPanelP, 800}},
      {"holo_scan", {prop::holoScanP, 600, vec3(-0.5f), vec3(0.5f, 0.85f, 0.5f)}},
      {"holo_ship", {prop::holoShipP, 600, vec3(-0.5f), vec3(0.5f, 0.85f, 0.5f)}},
      {"tether_post", {prop::tetherPostP, 600}},
      {"tool_bench", {prop::toolBenchP, 1400, vec3(-0.5f), vec3(0.5f, 0.9f, 0.5f)}},
      {"oxygenator", {prop::oxygenatorP, 1200}},
      {"oxygenator_on", {prop::oxygenatorOnP, 1200}},
  };
  return B;
}

// ---- containers that open: their lids and doors cut from their own models ----
const std::map<std::string, PropOpening>& openings() {
  static const std::map<std::string, PropOpening> O = [] {
    std::map<std::string, PropOpening> m;
    auto lid = [](float splitY, float /*top*/, float back) { return lidOpening(splitY, back); };   // (a lid above the seam)
    m["cargo_crate"] = lid(0.22f, 0.36f, -0.44f);
    m["wood_crate"] = lid(0.25f, 0.38f, -0.44f);
    m["bulk_crate"] = lid(0.28f, 0.44f, -0.47f);
    for (const char* c : {"container_teal", "container_red", "container_ochre"}) m[c] = lid(0.32f, 0.46f, -0.47f);
    PropOpening lk; lk.parts = 2; lk.doors = true; lk.splitY = 0.44f;   // two doors on the front, hinged at its sides, swung wide
    lk.hinge[0] = {vec3(-0.46f, 0, 0.34f), vec3(0, 1, 0), -1.9f};
    lk.hinge[1] = {vec3(0.46f, 0, 0.34f), vec3(0, 1, 0), 1.9f};
    m["kit_locker"] = lk;
    m["cargo_rack"] = lk;   // (its cabinet under the frame: the same doors on the same front)
    PropOpening fab; fab.parts = 1; fab.printer = true; m["fabricator"] = fab;   // (its print head moves; the part on its bed is the real print)
    for (const std::string& n : dataPropNames()) if (const DataProp* d = dataProp(n); d && d->opens) m[n] = d->opening;   // (the data props' lids and doors: assets/prop_data.h)
    return m;
  }();
  return O;
}
// a quad as a polygon, cut by a plane (keeps the side where dot(n, p) >= d)
std::vector<LVert> clipPoly(const std::vector<LVert>& P, vec3 n, float d) {
  std::vector<LVert> out;
  for (size_t i = 0; i < P.size(); i++) {
    const LVert& a = P[i]; const LVert& b = P[(i + 1) % P.size()];
    const float da = glm::dot(n, a.p) - d, db = glm::dot(n, b.p) - d;
    if (da >= 0) out.push_back(a);
    if ((da >= 0) != (db >= 0)) { const float t = da / (da - db); out.push_back({a.p + (b.p - a.p) * t, a.st + (b.st - a.st) * t}); }
  }
  return out;
}
void addPoly(std::vector<LQuad>& to, const LQuad& like, const std::vector<LVert>& P) {
  if (P.size() < 3) return;
  for (size_t i = 1; i + 1 < P.size(); i += 2) {   // a fan of quads (a triangle as a quad with its last corner twice)
    LQuad q = like; q.v[0] = P[0]; q.v[1] = P[i]; q.v[2] = P[i + 1]; q.v[3] = i + 2 < P.size() ? P[i + 2] : P[i + 1];
    to.push_back(q);
  }
}
std::vector<LVert> polyOf(const LQuad& q) {
  std::vector<LVert> P(q.v, q.v + 4);
  if (glm::distance(P[3].p, P[2].p) < 1e-6f) P.pop_back();
  return P;
}

// keeps only the body (part -1) or one moving part of the model just built, and closes what the cut leaves open
void cutOpening(Kit& K, const PropOpening& o, int part, const PropStore* st) {
  if (o.printer) {   // the fabricator: its print head (the arm out over the bed, the head, its nozzle) apart; the model's half-made part gone
    std::vector<LQuad> keep;
    for (const LQuad& q : K.quads) {
      vec3 c(0); for (const LVert& v : q.v) c += v.p; c *= 0.25f;
      const bool head = std::fabs(c.x) < 0.07f && c.y > 0.34f && c.y < 0.62f && c.z > -0.24f && c.z < 0.07f;
      const bool fake = c.y > 0.095f && c.y < 0.17f && std::fabs(c.x - 0.02f) < 0.17f && std::fabs(c.z - 0.03f) < 0.12f;
      if (part < 0 ? (!head && !fake) : (part == 0 && head)) keep.push_back(q);
    }
    K.quads.swap(keep);
    return;
  }
  std::vector<LQuad> keep;
  vec3 lo(1e9f), hi(-1e9f);
  for (const LQuad& q : K.quads) for (const LVert& v : q.v) { lo = glm::min(lo, v.p); hi = glm::max(hi, v.p); }
  const int dark = K.paint(flatP(voxRGBA(24, 26, 30))), rim = K.paint(flatP(voxRGBA(52, 56, 62)));
  const int tray = st ? K.paint(flatP(voxRGBA(84, 88, 94))) : dark;   // (a store's tray and shelves: worn steel, so what lies there shows)
  for (const LQuad& q : K.quads) {
    const std::vector<LVert> P = polyOf(q);
    const std::vector<LVert> below = clipPoly(P, vec3(0, -1, 0), -o.splitY), above = clipPoly(P, vec3(0, 1, 0), o.splitY);
    if (!o.doors) {   // a lid: everything over the seam
      if (part < 0) addPoly(keep, q, below); else if (part == 0) addPoly(keep, q, above);
      continue;
    }
    // doors: the front's face under the top strip, split down the middle
    if (part < 0) addPoly(keep, q, above);
    vec3 c(0); for (const LVert& v : below) c += v.p;
    if (below.size() >= 3) c /= (float)below.size();
    const bool front = below.size() >= 3 && c.z > 0.3f;
    if (!front) { if (part < 0) addPoly(keep, q, below); continue; }
    if (part == 0) addPoly(keep, q, clipPoly(below, vec3(-1, 0, 0), 0.f));
    if (part == 1) addPoly(keep, q, clipPoly(below, vec3(1, 0, 0), 0.f));
  }
  K.quads.swap(keep);
  const float e = 0.025f;
  auto face = [&](vec3 a, vec3 b, vec3 c, vec3 d, int paint, vec3 n) { K.quad(a, b, c, d, paint, n); };
  // a moving part's underside or back: its own outside's paint (its largest plane facing `n`, not a lamp's or a window's), a
  // shade darker. It was painted near black, so a lid thrown back showed you a black underside and a door swung wide a black
  // back (the owner, 2026-12-03: "chest lids are darkening")
  auto ownPaint = [&](vec3 n) {
    int best = -1; float bestA = 1e-5f;
    for (const LQuad& q : K.quads) {
      const Paint& pp = K.paints[(size_t)q.paint];
      const u32 a8 = pp.col >> 24;
      if (pp.mode == Paint::Flat && (a8 == VOXEL_GLOW || a8 == VOXEL_GLASS)) continue;
      const vec3 a = glm::cross(q.v[1].p - q.v[0].p, q.v[2].p - q.v[0].p) + glm::cross(q.v[2].p - q.v[0].p, q.v[3].p - q.v[0].p);
      const float facing = glm::dot(a, n) * 0.5f;   // (its area turned that way)
      if (facing > bestA) { bestA = facing; best = q.paint; }
    }
    if (best < 0) return rim;
    Paint p = K.paints[(size_t)best]; p.k *= 0.85f;
    return K.paint(p);
  };
  if (!o.doors) {
    if (part < 0) {   // the open box: its inside walls, its floor and the rim along the seam
      const float x0 = lo.x + e, x1 = hi.x - e, z0 = lo.z + e, z1 = hi.z - e, y0 = st && !st->shelves ? st->floorY : lo.y + 0.06f, y1 = o.splitY;   // (its tray a hand under the seam: sim/prop_store.h)
      face(vec3(x0, y0, z0), vec3(x1, y0, z0), vec3(x1, y0, z1), vec3(x0, y0, z1), tray, vec3(0, 1, 0));    // the floor (its tray)
      face(vec3(x0, y0, z0), vec3(x0, y1, z0), vec3(x1, y1, z0), vec3(x1, y0, z0), dark, vec3(0, 0, 1));    // the back wall, facing in
      face(vec3(x0, y0, z1), vec3(x1, y0, z1), vec3(x1, y1, z1), vec3(x0, y1, z1), dark, vec3(0, 0, -1));   // the front wall
      face(vec3(x0, y0, z0), vec3(x0, y0, z1), vec3(x0, y1, z1), vec3(x0, y1, z0), dark, vec3(1, 0, 0));    // the left
      face(vec3(x1, y0, z0), vec3(x1, y1, z0), vec3(x1, y1, z1), vec3(x1, y0, z1), dark, vec3(-1, 0, 0));   // the right
      const float X0 = lo.x, X1 = hi.x, Z0 = lo.z, Z1 = hi.z;   // the rim: the walls' cut tops
      face(vec3(X0, y1, Z0), vec3(X0, y1, Z1), vec3(x0, y1, z1), vec3(x0, y1, z0), rim, vec3(0, 1, 0));
      face(vec3(X1, y1, Z0), vec3(x1, y1, z0), vec3(x1, y1, z1), vec3(X1, y1, Z1), rim, vec3(0, 1, 0));
      face(vec3(X0, y1, Z0), vec3(x0, y1, z0), vec3(x1, y1, z0), vec3(X1, y1, Z0), rim, vec3(0, 1, 0));
      face(vec3(X0, y1, Z1), vec3(X1, y1, Z1), vec3(x1, y1, z1), vec3(x0, y1, z1), rim, vec3(0, 1, 0));
    } else if (part == 0) {   // the lid's underside: its top's own paint (the whole patch of a tile's picture over it)
      const float y = o.splitY + 0.002f;
      K.quad(vec3(lo.x, y, lo.z), vec3(lo.x, y, hi.z), vec3(hi.x, y, hi.z), vec3(hi.x, y, lo.z), ownPaint(vec3(0, 1, 0)), vec3(0, -1, 0), vec2(0, 0), vec2(0, 1), vec2(1, 1), vec2(1, 0));
    }
    return;
  }
  const float fz = 0.33f;
  if (part < 0) {   // the cabinet's dark inside behind the doors: its back, sides, floor and top, a shelf
    const float x0 = lo.x + e, x1 = hi.x - e, z0 = lo.z + e, y0 = lo.y + e, y1 = o.splitY;
    face(vec3(x0, y0, z0), vec3(x0, y1, z0), vec3(x1, y1, z0), vec3(x1, y0, z0), dark, vec3(0, 0, 1));
    face(vec3(x0, y0, z0), vec3(x0, y0, fz), vec3(x0, y1, fz), vec3(x0, y1, z0), dark, vec3(1, 0, 0));
    face(vec3(x1, y0, z0), vec3(x1, y1, z0), vec3(x1, y1, fz), vec3(x1, y0, fz), dark, vec3(-1, 0, 0));
    face(vec3(x0, y0, z0), vec3(x1, y0, z0), vec3(x1, y0, fz), vec3(x0, y0, fz), st ? tray : rim, vec3(0, 1, 0));
    face(vec3(x0, y1, z0), vec3(x0, y1, fz), vec3(x1, y1, fz), vec3(x1, y1, z0), dark, vec3(0, -1, 0));
    for (int k = 0; k < (st && st->shelves ? 2 : 1); k++) {   // its shelves where its things stand (sim/prop_store.h), else one halfway
      const float sy = st && st->shelves ? st->shelfY[k] : (y0 + y1) * 0.5f;
      face(vec3(x0, sy, z0), vec3(x0, sy, fz), vec3(x1, sy, fz), vec3(x1, sy, z0), st ? tray : rim, vec3(0, 1, 0));
      face(vec3(x0, sy - 0.02f, fz), vec3(x1, sy - 0.02f, fz), vec3(x1, sy, fz), vec3(x0, sy, fz), rim, vec3(0, 0, 1));   // (its board's edge)
    }
  } else {   // a door's back, a hair behind its face: its front's own paint
    const float x0 = part == 0 ? lo.x : 0.f, x1 = part == 0 ? 0.f : hi.x, y0 = lo.y, y1 = o.splitY;
    K.quad(vec3(x0, y0, fz), vec3(x0, y1, fz), vec3(x1, y1, fz), vec3(x1, y0, fz), ownPaint(vec3(0, 0, 1)), vec3(0, 0, -1), vec2(0, 1), vec2(0, 0), vec2(1, 0), vec2(1, 1));
  }
}

} // namespace

PropOpening lidOpening(float splitY, float back) {
  PropOpening o; o.parts = 1; o.splitY = splitY; o.hinge[0] = {vec3(0, splitY, back), vec3(1, 0, 0), -1.78f}; return o;
}
const PropOpening* propOpening(const std::string& name) { auto it = openings().find(name); return it == openings().end() ? nullptr : &it->second; }

mat4 propPartMatrix(const PropOpening& o, int part, float open) {
  const PropHinge& h = o.hinge[std::clamp(part, 0, 1)];
  return glm::translate(mat4(1), h.pivot) * glm::rotate(mat4(1), h.angle * std::clamp(open, 0.f, 1.f), h.axis) * glm::translate(mat4(1), -h.pivot);
}

mat4 propPartMatrix(const PropOpening& o, int part, float open, float lidBack) {
  if (o.doors || o.printer || part != 0 || !std::isfinite(lidBack)) return propPartMatrix(o, part, open);
  PropOpening l = o; l.hinge[0].pivot.z = lidBack;
  return propPartMatrix(l, 0, open);
}

u64 propModelsStamp(const TileSet& ts) {
  u64 h = 1469598103934665603ull;
  auto mix = [&](const void* p, size_t k) { const u8* b = (const u8*)p; for (size_t q = 0; q < k; q++) { h ^= b[q]; h *= 1099511628211ull; } };
  for (const std::string& n : propNames()) {
    VoxelModel m;
    mix(n.data(), n.size());
    if (!buildProp(n, ts, m)) continue;
    mix(m.data.verts.data(), m.data.verts.size() * sizeof(VoxelVertex));
    if (m.data.tex) mix(m.data.tex->px.data(), m.data.tex->px.size());
  }
  return h;
}

u8 propMeta(bool facing6, u8 meta) {
  if (!facing6) return meta;
  static const u8 TURN[6] = {0, 0, 2, 0, 1, 3};   // (front -z: its back +z, 2; +z: 0; -x: its back +x, 1; +x: 3)
  return TURN[std::min(5, meta & 7)];
}
mat4 propCellMatrix(const PlaceRec* placed, int sinkPx, u8 meta) {
  static const float TURN[4] = {0.f, -PI / 2, PI, PI / 2};
  // square in its cell: the model's middle over the cell's, its foot on the floor (or the slab under it), turned
  const mat4 square = glm::rotate(glm::translate(mat4(1), vec3(0.5f, 0.5f + sinkPx / 16.f, 0.5f)), TURN[meta & 3], vec3(0, 1, 0));
  // then as it was set down: the mesher moves a model's points by placeRecPoint, which is this matrix over the cell
  return placed ? placeRecMatrix(*placed) * square : square;
}

const std::vector<std::string>& propNames() {
  static const std::vector<std::string> N = [] { std::vector<std::string> v; for (auto& [k, b] : builders()) v.push_back(k); for (const std::string& k : dataPropNames()) if (!builders().count(k)) v.push_back(k); return v; }();
  return N;
}
bool propKey(const std::string& key) {
  if (key.size() <= 5 || key.compare(0, 5, "prop:") != 0) return false;
  const std::string n = key.substr(5), base = n.substr(0, n.find('@'));
  return (builders().count(base) || dataProp(base)) && (base.size() == n.size() || propOpening(base));
}
size_t propBudget(const std::string& name) { auto it = builders().find(name); if (it == builders().end()) { const DataProp* d = dataProp(name); return d ? d->budget : 600; } return it->second.budget; }
namespace prop { const std::vector<PropScreen>& radarScreens(); }   // (assets/prop_ship_fittings.cpp)
const std::vector<PropScreen>& propScreens(const std::string& name) {
  static const std::vector<PropScreen> none;
  return name == "helm_console" ? prop::helmScreens() : name == "crt_monitor" ? prop::crtScreens() : name == "status_kiosk" ? prop::kioskScreens()
       : name == "wall_terminal" ? prop::terminalScreens() : name == "fabricator" ? prop::fabricatorScreens() : name == "holo_scan" ? prop::holoScanScreens()
       : name == "holo_ship" ? prop::holoShipScreens() : name == "burnt_panel" ? prop::burntScreens() : name == "nav_table" ? prop::navTableScreens()
       : name == "mission_radar" ? prop::radarScreens() : none;
}
bool propOnWall(const std::string& name) { auto it = builders().find(name); if (it == builders().end()) { const DataProp* d = dataProp(name); return d && d->wall; } return it->second.wall; }
bool propBounds(const std::string& name, vec3& lo, vec3& hi) {
  auto it = builders().find(name);
  if (it == builders().end()) {
    if (const DataProp* d = dataProp(name)) { lo = d->lo; hi = d->hi; return true; }
    lo = vec3(-0.5f); hi = vec3(0.5f); return false;
  }
  lo = it->second.lo; hi = it->second.hi; return true;
}
bool buildProp(const std::string& name, const TileSet& ts, VoxelModel& out) {
  const size_t at = name.find('@');
  auto it = builders().find(name.substr(0, at));
  const DataProp* dp = it == builders().end() ? dataProp(name.substr(0, at)) : nullptr;
  if (it == builders().end() && !dp) return false;
  static const SpriteInfo none;
  Kit K(ts, none);
  if (dp) buildDataProp(*dp, K); else it->second.fn(K);
  if (at != std::string::npos) {   // a container's body or one of its moving parts (propOpening)
    const PropOpening* o = propOpening(name.substr(0, at));
    const std::string part = name.substr(at + 1);
    if (!o) return false;
    cutOpening(K, *o, part == "base" ? -1 : part.rfind("part", 0) == 0 ? std::atoi(part.c_str() + 4) : -2, propStore(name.substr(0, at)));
  }
  if (K.quads.empty()) return false;
  Kit::Finish f; f.sz = 1; f.kind = VoxelModel::Block;
  K.finish(out, f);
  out.key = "prop:" + name; out.kind = VoxelModel::Block; out.depth = 0.5f;
  return true;
}

} // namespace dq
