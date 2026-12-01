// assets/prop_parts.h — the low-poly props' builders that live outside assets/prop_lowpoly.cpp (internal to the props):
// the hull pieces (assets/prop_hull.cpp: the canopy bay) and the bridge's fittings (assets/prop_bridge.cpp). Each builds
// into a low-poly kit in the props' model space (assets/prop_lowpoly.h).
#pragma once
#include "assets/item_lowpoly_kit.h"

namespace dq::prop {

// a paint from one of the game's pictures (a patch of it, 16-pixel units), or a flat colour when the picture isn't there
int tilePaint(lpi::Kit& K, const char* tile, vec4 rect, u32 fallback, float k = 1.f);

void canopyBay(lpi::Kit& K);    // the bridge's faceted window (gen/canopy_bay.h), anchored under its centre pane's sill

} // namespace dq::prop
