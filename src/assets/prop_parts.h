// assets/prop_parts.h — the low-poly props' builders that live outside assets/prop_lowpoly.cpp (internal to the props):
// the hull pieces (assets/prop_hull.cpp: the canopy bay), the ship's fittings (assets/prop_ship.cpp) and its computers,
// screens, lights and clutter (assets/prop_computers.cpp). Each builds
// into a low-poly kit in the props' model space (assets/prop_lowpoly.h).
#pragma once
#include "assets/item_lowpoly_kit.h"
#include "assets/prop_lowpoly.h"
#include <vector>

namespace dq::prop {

// a paint from one of the game's pictures (a patch of it, 16-pixel units), or a flat colour when the picture isn't there
int tilePaint(lpi::Kit& K, const char* tile, vec4 rect, u32 fallback, float k = 1.f);

const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);
const vec4 FULL(0, 0, 16, 16);   // a whole picture
struct Mat {   // the paints, by material
  int dark, light, leather, wood, cloth, blanket, twill, screen, amber, azure, red, white, green, ochre, teal, redc;
  explicit Mat(lpi::Kit& K)
      : dark(tilePaint(K, "sk_skin_dark", FULL, voxRGBA(43, 48, 54))), light(tilePaint(K, "sk_skin_light", FULL, voxRGBA(150, 157, 164))),
        leather(tilePaint(K, "sk_leather", FULL, voxRGBA(107, 74, 50))), wood(tilePaint(K, "sk_ship_wood", FULL, voxRGBA(122, 86, 48))),
        cloth(tilePaint(K, "sk_mattress", FULL, voxRGBA(214, 218, 222), 1.1f)), blanket(tilePaint(K, "sk_blanket", FULL, voxRGBA(52, 72, 102))),
        twill(tilePaint(K, "sk_skin_twill", FULL, voxRGBA(30, 33, 37))), screen(K.paint(lpi::glowP(voxRGBA(6, 16, 22)))),
        amber(K.paint(lpi::glowP(voxRGBA(255, 180, 92)))), azure(K.paint(lpi::glowP(voxRGBA(143, 214, 255)))), red(K.paint(lpi::glowP(voxRGBA(255, 70, 56)))),
        white(K.paint(lpi::glowP(voxRGBA(236, 240, 244)))), green(K.paint(lpi::glowP(voxRGBA(107, 255, 138)))),
        ochre(tilePaint(K, "sk_container_ochre", vec4(2, 2, 6, 14), voxRGBA(199, 154, 46))), teal(tilePaint(K, "sk_container_teal", vec4(2, 2, 6, 14), voxRGBA(46, 124, 134))),
        redc(tilePaint(K, "sk_container_red", vec4(2, 2, 6, 14), voxRGBA(168, 64, 46))) {}
};

// a plane with the whole picture on it (a, b, c, d round it from its bottom left; its face toward hint)
void face(lpi::Kit& K, vec3 a, vec3 b, vec3 c, vec3 d, int paint, vec3 hint);
// a box with a picture on each face, whole (sides, top and bottom), along U, V (up), W; its front (+W) its own if given
void pbox(lpi::Kit& K, vec3 c, vec3 U, vec3 V, vec3 W, vec3 h, int side, int top, int front = -1);
void raked(lpi::Kit& K, vec3 c, float lean, vec3 half, float ch, int paint);     // a box leaning back about x (its up toward -z)
void upright(lpi::Kit& K, vec3 c, vec3 half, float ch, int paint);               // a box standing square (half: x, y up, z)
void yawed(lpi::Kit& K, vec3 c, float yaw, vec3 half, float ch, int paint);      // a box turned about y

void canopyBay(lpi::Kit& K);
void riftCompassPanel(lpi::Kit& K);   // the fragment trail's Rift Compass on a wall (assets/prop_rift.cpp)    // the bridge's faceted window (gen/canopy_bay.h), anchored under its centre pane's sill
// the ship's fittings (assets/prop_ship.cpp)
void captainSeat(lpi::Kit& K); void crewSeat(lpi::Kit& K); void helmConsole(lpi::Kit& K); void cargoCrate(lpi::Kit& K);
void woodCrateP(lpi::Kit& K); void bulkCrateP(lpi::Kit& K); void containerTealP(lpi::Kit& K); void containerRedP(lpi::Kit& K); void containerOchreP(lpi::Kit& K);
void bunkFootP(lpi::Kit& K); void bunkHeadP(lpi::Kit& K); void bunkTopFootP(lpi::Kit& K); void bunkTopHeadP(lpi::Kit& K);
void kitLocker(lpi::Kit& K); void wallLantern(lpi::Kit& K); void toolRackP(lpi::Kit& K);
// the ship's other interior fittings (assets/prop_ship_fittings.cpp)
void mediPodP(lpi::Kit& K); void wasteUnitP(lpi::Kit& K); void livingWallP(lpi::Kit& K); void cargoRackP(lpi::Kit& K); void maintBenchP(lpi::Kit& K);
void nutritionUnitP(lpi::Kit& K); void refinerUnitP(lpi::Kit& K); void missionRadarP(lpi::Kit& K); void miniPortalP(lpi::Kit& K); void holoShelfP(lpi::Kit& K); void paintRackP(lpi::Kit& K);
void menuTablet(lpi::Kit& K);   // the tablet the menus are held up on (assets/prop_tablet.cpp)
void tabletClip(lpi::Kit& K); void tabletStrap(lpi::Kit& K);   // the carabiner it hangs from at the hip, its lanyard

const std::vector<dq::PropScreen>& helmScreens();
// the computers, screens, lights and clutter (assets/prop_computers.cpp)
void shipComputerP(lpi::Kit& K); void crtMonitorP(lpi::Kit& K); void keyboardStandP(lpi::Kit& K); void statusKioskP(lpi::Kit& K);
void wallTerminalP(lpi::Kit& K); void beaconOnP(lpi::Kit& K); void beaconOffP(lpi::Kit& K); void rampButtonP(lpi::Kit& K); void hangingLanternP(lpi::Kit& K);
void mugsP(lpi::Kit& K); void datapadP(lpi::Kit& K); void toolboxP(lpi::Kit& K); void cableCoilP(lpi::Kit& K); void burntPanelP(lpi::Kit& K);
// the stations' fittings (assets/prop_station.cpp)
void railingP(lpi::Kit& K); void shopCounterP(lpi::Kit& K); void kioskTerminalP(lpi::Kit& K); void jobBoardP(lpi::Kit& K);
void shipyardConsoleP(lpi::Kit& K); void fuelPumpP(lpi::Kit& K); void medPodP(lpi::Kit& K); void floodlightP(lpi::Kit& K);
void padPostP(lpi::Kit& K); void plantPotP(lpi::Kit& K); void benchP(lpi::Kit& K); void standingLampP(lpi::Kit& K); void stairStepP(lpi::Kit& K);
const std::vector<dq::PropScreen>& crtScreens();        // kind 5: the computer's picture (render/monitor_layer.cpp)
const std::vector<dq::PropScreen>& kioskScreens();      // kind 1: the ship's status
const std::vector<dq::PropScreen>& terminalScreens();   // kind 4: the ship's log, scrolling
void fabricatorP(lpi::Kit& K); void breakerP(lpi::Kit& K); void fuelTankP(lpi::Kit& K); void lifeSupportP(lpi::Kit& K); void navTableP(lpi::Kit& K);
void driveBaseP(lpi::Kit& K); void driveCoilP(lpi::Kit& K); void driveCapP(lpi::Kit& K); void mendedPanelP(lpi::Kit& K);
void holoScanP(lpi::Kit& K); void holoShipP(lpi::Kit& K);
// the air line's props (assets/prop_air.cpp): the tether post, the oxygenator idle and running
void tetherPostP(lpi::Kit& K); void oxygenatorP(lpi::Kit& K); void oxygenatorOnP(lpi::Kit& K);
void toolBenchP(lpi::Kit& K);   // the upgrade bench (assets/prop_tool_bench.cpp)
// the waystone (assets/prop_way.cpp): its lower block, its top (the address ring), the runes' light, the whole for its item
void waystoneP(lpi::Kit& K); void waystoneTopP(lpi::Kit& K); void waystoneRunesP(lpi::Kit& K); void waystoneItemP(lpi::Kit& K);
void wayGateBandP(lpi::Kit& K); void wayGateStoneP(lpi::Kit& K);   // its gate's rim of light, one of the rune stones turning round it
const std::vector<dq::PropScreen>& fabricatorScreens();  // kind 8: what the fabricator's doing
const std::vector<dq::PropScreen>& holoScanScreens();    // kind 6: the world below
const std::vector<dq::PropScreen>& holoShipScreens();    // kind 7: the ship's systems
const std::vector<dq::PropScreen>& navTableScreens();    // kind 10: the star table's map (the galaxy from above)
const std::vector<dq::PropScreen>& burntScreens();      // kind 9: a repair panel's readout (ui/screen_apps.h: its repair, Fit)

} // namespace dq::prop
