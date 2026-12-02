// sim/hip_swing.h — the tablet hanging at the hip from its carabiner (docs/superpowers/specs/2026-12-01-tablet-inventory-
// design.md; render/char_layer.cpp draws it): a damped pendulum from the clip, driven by how the body moves — the clip's
// own acceleration in the world (walking off, stopping, turning, jumping, landing, crouching), the hips' sway as you
// walk and the thigh under it: it hangs on the front of the left thigh, which swings forward under it with each stride
// and pushes it out. It never swings into the leg (the thigh's angle is its floor, a soft bounce off it) and it settles
// when you stand still. A little give in the strap bobs it on a landing.
// No GL: the drawing code keeps one per body and steps it each frame.
#pragma once
#include "common/common.h"

namespace dq {

constexpr float HIP_THIGH_ANGLE = 0.08f;   // radians out from hanging straight down: the thigh is there
constexpr float HIP_SWING_LEN = 0.23f;     // blocks from the belt loop to the tablet's middle

struct HipSwing {
  bool init = false;
  double t = 0;
  glm::dvec3 x{0};                 // the clip, in the world
  vec3 v{0}, a{0};                 // its velocity and (smoothed) acceleration
  float th = 0, thV = 0;           // the swing along the thigh (radians; + toward `side`)
  float ph = HIP_THIGH_ANGLE, phV = 0;   // out from the thigh (+ away from it)
  float floor = HIP_THIGH_ANGLE;   // the thigh's angle last step (how fast it comes forward: the push)
  float bob = 0, bobV = 0;         // the strap's give (blocks; + down)
};
// step to time `now` with the clip at `clip` (world) and the axes there: side (along the thigh's face), out (from the
// thigh), up; walkPhase / walkAmt: the legs' stride (render/char_anim.h); thigh: how far the thigh under it has swung
// out toward the tablet (radians, 0 hanging straight) — it never hangs inside that
void hipSwingStep(HipSwing& s, double now, glm::dvec3 clip, vec3 side, vec3 out, vec3 up, float walkPhase, float walkAmt, float thigh = 0);
// the way the tablet hangs from the clip (unit), and its screen's normal (unit, out from the thigh)
void hipSwingFrame(const HipSwing& s, vec3 side, vec3 out, vec3 up, vec3& down, vec3& normal);

} // namespace dq
