// render/pack_flames.h — the flames out of a worn pack's nozzles (the cape slot's jetpack or thruster pack): drawn the way the
// ship's drive plumes are (assets/ship_parts.cpp thrusters(): a long cone of light swelling a third of the way along, a
// thinner hot core inside it, added to what's behind; assets/shaders/ship_hull.glsl uPlume). The jetpack burns fire (the
// Base pack's fire ramp), the thruster pack the drive's azure. Each nozzle's plume grows with the pack's burn
// (Player::packFlame: a steady burn 1, the kick or a boost more, hovering less) and flickers; a light goes with it
// (render/dyn_light.cpp). The other players see it from their flags (net: "pf" 64, "pl" the flame).
#pragma once
#include "common/common.h"
#include <string>

namespace dq {

// one pack's flames this pass: `packModel` places the pack item's own model space (as m * model.matrix() does), camera-
// relative; `flame` the burn (0 none); `seed` keeps each player's flicker their own. Called as the characters are drawn
// (render/char_layer.cpp, first person too), drawn after the translucent world (render/pack_flames.cpp)
void addPackFlames(const mat4& packModel, const std::string& item, float flame, u32 seed, double time);
// the pass begins: the last pass's flames forgotten (render/char_layer.cpp, before the characters are drawn)
void clearPackFlames();

// a pack's flame light: its colour (fire or azure) and level for a flame this strong (0: none); render/dyn_light.cpp
float packFlameLight(const std::string& item, float flame, vec3& colour);

} // namespace dq
