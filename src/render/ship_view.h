// render/ship_view.h — seeing between the ship's rooms and the world it's in (render/ship_outside_layer.cpp, free flight:
// sim/ship_fly.h): a camera carried through the ship's pose into the world's frame (toOuter) or back into the ship's.
#pragma once
#include "render/camera.h"
#include "sim/ship_fly.h"

namespace dq {

Camera shipViewCamera(const Camera& in, const ShipXform& X, bool toOuter);
void registerShipOutsideLayer();
void registerShipCombatLayer();   // render/ship_combat_layer.cpp: the raiders and the bolts round the flying ship
void registerShipThrustFx();   // render/ship_thrust_fx.cpp: the retro, attitude and hover jets as the pilot works them

} // namespace dq
