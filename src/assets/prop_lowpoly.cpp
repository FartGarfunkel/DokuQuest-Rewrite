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
//   ship_computer, crt_monitor, keyboard_stand, status_kiosk, wall_terminal, emergency_beacon(_off), hanging_lantern, and
//   the clutter (mugs, datapad, toolbox, cable_coil): assets/prop_computers.cpp
#include "assets/prop_lowpoly.h"
#include "assets/item_lowpoly_kit.h"
#include "assets/prop_parts.h"
#include "world/placement.h"
#include <functional>
#include <map>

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
      {"tool_rack", {prop::toolRackP, 800, vec3(-0.5f), vec3(0.5f), true}},
      {"menu_tablet", {prop::menuTablet, 1400, vec3(-0.5f), vec3(0.5f), true}},   // (held in the hands, never placed: render/item_layers.cpp; "wall": its foot on no floor)
      {"tablet_clip", {prop::tabletClip, 600, vec3(-0.5f), vec3(0.5f), true}},     // (at the hip: render/char_layer.cpp)
      {"tablet_strap", {prop::tabletStrap, 100, vec3(-0.5f, -1.f, -0.5f), vec3(0.5f), true}},
      {"canopy_bay", {prop::canopyBay, 2400, vec3(-3.75f, -0.5f, -0.3f), vec3(3.75f, 3.3f, 3.65f)}},
      {"ship_computer", {prop::shipComputerP, 1200}},
      {"crt_monitor", {prop::crtMonitorP, 1200}},
      {"keyboard_stand", {prop::keyboardStandP, 600}},
      {"status_kiosk", {prop::statusKioskP, 1200, vec3(-0.5f), vec3(0.5f, 1.05f, 0.5f)}},
      {"wall_terminal", {prop::wallTerminalP, 1200, vec3(-0.5f), vec3(0.5f, 0.92f, 0.5f)}},
      {"emergency_beacon", {prop::beaconOnP, 600, vec3(-0.5f), vec3(0.5f), true}},
      {"emergency_beacon_off", {prop::beaconOffP, 600, vec3(-0.5f), vec3(0.5f), true}},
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
  };
  return B;
}

} // namespace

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
  static const std::vector<std::string> N = [] { std::vector<std::string> v; for (auto& [k, b] : builders()) v.push_back(k); return v; }();
  return N;
}
bool propKey(const std::string& key) { return key.size() > 5 && key.compare(0, 5, "prop:") == 0 && builders().count(key.substr(5)); }
size_t propBudget(const std::string& name) { auto it = builders().find(name); return it == builders().end() ? 600 : it->second.budget; }
const std::vector<PropScreen>& propScreens(const std::string& name) {
  static const std::vector<PropScreen> none;
  return name == "helm_console" ? prop::helmScreens() : name == "crt_monitor" ? prop::crtScreens() : name == "status_kiosk" ? prop::kioskScreens()
       : name == "wall_terminal" ? prop::terminalScreens() : name == "fabricator" ? prop::fabricatorScreens() : name == "holo_scan" ? prop::holoScanScreens()
       : name == "holo_ship" ? prop::holoShipScreens() : none;
}
bool propOnWall(const std::string& name) { auto it = builders().find(name); return it != builders().end() && it->second.wall; }
bool propBounds(const std::string& name, vec3& lo, vec3& hi) {
  auto it = builders().find(name);
  if (it == builders().end()) { lo = vec3(-0.5f); hi = vec3(0.5f); return false; }
  lo = it->second.lo; hi = it->second.hi; return true;
}
bool buildProp(const std::string& name, const TileSet& ts, VoxelModel& out) {
  auto it = builders().find(name);
  if (it == builders().end()) return false;
  static const SpriteInfo none;
  Kit K(ts, none);
  it->second.fn(K);
  if (K.quads.empty()) return false;
  Kit::Finish f; f.sz = 1; f.kind = VoxelModel::Block;
  K.finish(out, f);
  out.key = "prop:" + name; out.kind = VoxelModel::Block; out.depth = 0.5f;
  return true;
}

} // namespace dq
