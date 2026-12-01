// assets/prop_parts.h — the low-poly props' builders that live outside assets/prop_lowpoly.cpp (internal to the props):
// the hull pieces (assets/prop_hull.cpp: the canopy bay) and the bridge's fittings (assets/prop_bridge.cpp). Each builds
// into a low-poly kit in the props' model space (assets/prop_lowpoly.h).
#pragma once
#include "assets/item_lowpoly_kit.h"
#include "assets/prop_lowpoly.h"
#include <vector>

namespace dq::prop {

// a paint from one of the game's pictures (a patch of it, 16-pixel units), or a flat colour when the picture isn't there
int tilePaint(lpi::Kit& K, const char* tile, vec4 rect, u32 fallback, float k = 1.f);

void canopyBay(lpi::Kit& K);    // the bridge's faceted window (gen/canopy_bay.h), anchored under its centre pane's sill
// the ship's fittings (assets/prop_ship.cpp)
void captainSeat(lpi::Kit& K); void crewSeat(lpi::Kit& K); void helmConsole(lpi::Kit& K); void cargoCrate(lpi::Kit& K);
void woodCrateP(lpi::Kit& K); void containerTealP(lpi::Kit& K); void containerRedP(lpi::Kit& K); void containerOchreP(lpi::Kit& K);
void bunkFootP(lpi::Kit& K); void bunkHeadP(lpi::Kit& K); void bunkTopFootP(lpi::Kit& K); void bunkTopHeadP(lpi::Kit& K);
void kitLocker(lpi::Kit& K); void wallLantern(lpi::Kit& K); void toolRackP(lpi::Kit& K);
void menuTablet(lpi::Kit& K);   // the tablet the menus are held up on (assets/prop_tablet.cpp)

const std::vector<dq::PropScreen>& helmScreens();

} // namespace dq::prop
