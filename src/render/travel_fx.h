// render/travel_fx.h — the ship's trip seen and felt from aboard (render/travel_fx_layer.cpp): the drive's spool-up with
// its shake, the stars streaking past, the jump's tunnel and its flashes, the slowdown on arrival, a ship warping in at a
// station. It reads the trip from sim/trip_phase.h only.
#pragma once
#include "common/common.h"

namespace dq {
void registerTravelFxLayer();
// degrees the view widens by now (the drive's kick, the jump), for the camera (client/play.cpp); 0 with screen shake off
float travelFovKick();
// a flash of light where a ship drops out of a jump (a station's traffic arriving), seen from wherever you are in that realm;
// strength 0..1 now (render/station_layer.cpp draws it at the ship)
struct WarpFlash { float flash = 0, fadeIn = 1, line = 0; };
WarpFlash warpInFlash(double secondsSinceArrive);
WarpFlash warpOutFlash(double secondsToGone);
// that burst drawn: at rel (the camera's space), size blocks across, its line of light along way, how strong
struct FrameCtx;
void drawWarpGlow(const FrameCtx& f, vec3 rel, float size, vec3 way, vec3 col, float flash, float line);
} // namespace dq
