// sim/hip_swing.cpp — see hip_swing.h
#include "sim/hip_swing.h"
#include <algorithm>
#include <cmath>

namespace dq {

namespace {
constexpr float G = 24.f;              // gravity on it (blocks/s^2): a lively but heavy swing
constexpr float DAMP_TH = 3.4f, DAMP_PH = 3.8f;
constexpr float SWAY = 5.f;            // the hips' sway as you walk (an angular acceleration at a full stride)
constexpr float BOB_K = 420.f, BOB_C = 16.f, BOB_IN = 0.0045f, BOB_MAX = 0.04f;
constexpr float A_MAX = 140.f;         // (a teleport, a hitch in the network: no huge kicks)
}

void hipSwingStep(HipSwing& s, double now, glm::dvec3 clip, vec3 side, vec3 out, vec3 up, float walkPhase, float walkAmt, float thigh) {
  const float floorNow = HIP_THIGH_ANGLE + std::clamp(thigh, 0.f, 1.f);
  if (!s.init || now < s.t || glm::length(vec3(clip - s.x)) > 3.f || now - s.t > 1.0) {   // (first seen, a teleport, a long gap: at rest)
    s = HipSwing(); s.init = true; s.t = now; s.x = clip; s.ph = s.floor = floorNow;
    return;
  }
  const float dt = (float)(now - s.t);
  if (dt < 1e-4f) return;
  const vec3 v = vec3(clip - s.x) / dt;
  vec3 a = (v - s.v) / dt;
  if (glm::length(a) > A_MAX) a *= A_MAX / glm::length(a);
  s.a = glm::mix(s.a, a, std::min(1.f, dt * 22.f));   // (smoothed: positions come in steps)
  s.v = v; s.x = clip; s.t = now;
  const float aS = glm::dot(s.a, side), aO = glm::dot(s.a, out), aU = glm::dot(s.a, up);
  const float gEff = std::clamp(G + aU * 0.6f, 4.f, 60.f);
  const float span = std::min(dt, 0.1f);
  const int n = std::max(1, (int)std::ceil(span / 0.008f));
  const float h = span / n;
  const float sway = SWAY * std::clamp(walkAmt, 0.f, 1.f) * std::sin(walkPhase);
  const float floor0 = s.floor, floorV = (floorNow - floor0) / span;   // (the thigh coming forward: how fast)
  for (int i = 0; i < n; i++) {
    // a pendulum whose pivot accelerates: gravity pulls it down, the pivot's acceleration pushes it the other way
    const float thA = -(gEff / HIP_SWING_LEN) * std::sin(s.th) - (aS / HIP_SWING_LEN) * std::cos(s.th) - DAMP_TH * s.thV + sway;
    const float phA = -(gEff / HIP_SWING_LEN) * std::sin(s.ph) - (aO / HIP_SWING_LEN) * std::cos(s.ph) - DAMP_PH * s.phV;
    s.thV += thA * h; s.th += s.thV * h;
    s.phV += phA * h; s.ph += s.phV * h;
    if (s.th > 0.9f) { s.th = 0.9f; s.thV = std::min(0.f, s.thV); }
    if (s.th < -0.9f) { s.th = -0.9f; s.thV = std::max(0.f, s.thV); }
    const float fl = floor0 + (floorNow - floor0) * (i + 1) / n;
    if (s.ph < fl) {   // against the thigh: never inside it; a soft bounce, and pushed out as it comes forward
      s.ph = fl;
      if (s.phV < floorV) s.phV = std::max(floorV, -s.phV * 0.25f);
    }
    if (s.ph > 1.1f) { s.ph = 1.1f; s.phV = std::min(0.f, s.phV); }
    const float bA = -BOB_K * s.bob - BOB_C * s.bobV + aU * BOB_IN * 28.f;   // (the body stopping under it: the tablet goes on down a little)
    s.bobV += bA * h; s.bob = std::clamp(s.bob + s.bobV * h, -BOB_MAX, BOB_MAX);
  }
  s.floor = floorNow;
}

void hipSwingFrame(const HipSwing& s, vec3 side, vec3 out, vec3 up, vec3& down, vec3& normal) {
  down = glm::normalize(-up * (std::cos(s.ph) * std::cos(s.th)) + out * std::sin(s.ph) + side * (std::sin(s.th) * std::cos(s.ph)));
  normal = out - down * glm::dot(out, down);
  normal = glm::length(normal) > 1e-4f ? glm::normalize(normal) : out;
}

} // namespace dq
