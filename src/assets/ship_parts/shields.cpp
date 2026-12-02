// assets/ship_parts/shields.cpp — the shield family (mounts on a spine module's roof): the emitters that throw the
// ship's shield round it. Blued steel coils and bright azure rings, on octagonal feet (assets/ship_parts/mounts.h).
//   shield_pylon   a column of stacked coils between two capacitor towers, a crown of prongs round a hot white emitter on
//                  top. params: at, coils (how many), towers (0: none), crown (the prongs' height)
//   shield_dome    a faceted dome of blued plates on a buttressed foot, glowing seams round it, a lit cap; or (neck > 0)
//                  a ball held up on a neck. params: at, radius, neck
//   shield_ring    an upright ring in a yoke, a glowing field across it, its axis along the ship or across it. params: at,
//                  radius, across (1: the ring faces the sides), height (the ring's middle over the foot)
#include "assets/ship_parts/mounts.h"

namespace dq::hull {
namespace {

void shieldPylon(Builder& b, PartCtx& c) {
  const MountFrame F = mountFrame(c);
  const int coils = std::clamp((int)c.num("coils", 3.f), 1, 6);
  const bool towers = c.num("towers", 1.f) > 0.f;
  const float crown = c.num("crown", 0.32f), r = 0.26f, pitch = 0.3f;
  const int n = b.detail ? 10 : 6;
  plinth(b, F, 0.55f, 0.2f);
  // the column: a dark core with coils round it, an azure ring between each
  const vec3 c0 = F.at(0, 0, 0.2f);
  std::vector<Builder::St> S = {{0.f, r * 0.8f, M_DARK}, {0.08f, r * 0.8f, M_DARK}};
  float t = 0.08f;
  for (int i = 0; i < coils; i++) {
    S.push_back({t, r + 0.05f, M_RIM_DARK}); S.push_back({t + 0.04f, r + 0.05f, M_RIM_DARK}); S.push_back({t + 0.04f, r, M_DRUM});
    S.push_back({t + pitch - 0.1f, r, M_DRUM}); S.push_back({t + pitch - 0.1f, r + 0.03f, M_GLOW_AZURE}); S.push_back({t + pitch - 0.04f, r + 0.03f, M_GLOW_AZURE});
    S.push_back({t + pitch - 0.04f, r * 0.8f, M_DARK}); S.push_back({t + pitch, r * 0.8f, M_DARK});
    t += pitch;
  }
  S.push_back({t, r + 0.07f, M_RIM_MID}); S.push_back({t + 0.08f, r + 0.07f, M_RIM_MID});
  if (!b.detail) S = {{0.f, r, M_DRUM}, {t + 0.08f, r, M_DRUM}};
  b.drum(c0, F.n, F.a, n, S, -1, M_DARK, PI / n);
  const vec3 top = c0 + F.n * (t + 0.08f);
  // the crown: four prongs leaning out round the emitter, each lit at its tip; the emitter a hot core in a blue cup
  if (b.detail) {
    for (int k = 0; k < 4; k++) {
      const float a = TAU * k / 4.f + PI / 4.f;
      const vec3 out = F.a * std::cos(a) + F.w * std::sin(a);
      const vec3 p0 = top + out * (r * 0.8f), p1 = top + out * (r + 0.12f) + F.n * crown;
      bar(b, p0, p1, 0.04f, M_MID, out);
      b.stud(p1, glm::normalize(p1 - p0), out, 0.035f, 0.035f, 0.05f, M_GLOW_AZURE, 0.01f);
    }
    b.drum(top, F.n, F.a, 8, {{0.f, 0.16f, M_DARK}, {0.1f, 0.16f, M_GLOW_AZURE}, {0.1f, 0.1f, M_GLOW_AZURE}, {0.06f, 0.1f, M_GLOW_HOT}}, -1, M_GLOW_HOT, PI / 8);
    b.stud(top + F.n * 0.06f, F.n, F.a, 0.07f, 0.07f, crown * 0.6f, M_GLOW_HOT, 0.03f);
  }
  // the capacitor towers either side: plated, slit with azure, cabled to the column
  if (towers) for (float s : {-1.f, 1.f}) {
    const float hh = 0.25f + coils * pitch * 0.45f;
    const vec3 tc = F.at(0, s * 0.62f, 0.2f + hh);
    platedBox(b, tc, F.w, F.n, F.a, vec3(0.14f, hh, 0.22f), 0.05f, M_MID_B, {M_PLATE_C, M_LIGHT}, FU | FNU | FW | FNW);
    b.cbox(tc + F.n * (hh + 0.05f), F.w, F.n, F.a, vec3(0.12f, 0.05f, 0.2f), 0.03f, M_RIM_MID, M_RIM_MID, true);
    if (!b.detail) continue;
    const vec3 face = tc + F.w * (s * 0.141f);
    for (int k = 0; k < 3; k++) {   // azure slits down its outer face
      const vec3 sc = face + F.n * (hh * 0.5f - k * hh * 0.4f);
      b.quad(sc - F.a * 0.12f - F.n * 0.025f, sc + F.a * 0.12f - F.n * 0.025f, sc + F.a * 0.12f + F.n * 0.025f, sc - F.a * 0.12f + F.n * 0.025f, M_GLOW_AZURE, F.w * s);
    }
    pipes(b, tc - F.w * (s * 0.14f) + F.n * (hh * 0.5f), c0 + F.w * (s * (r + 0.06f)) + F.n * (t * 0.7f), F.a, 1, 0.04f);
  }
}

void shieldDome(Builder& b, PartCtx& c) {
  const MountFrame F = mountFrame(c);
  const float R = c.num("radius", 0.6f), neck = c.num("neck", 0.f);
  const int n = b.detail ? 10 : 6;
  plinth(b, F, R + 0.2f, 0.18f);
  const vec3 c0 = F.at(0, 0, 0.18f);
  // buttresses round the foot (or a neck up to the ball)
  if (neck > 0.01f) {
    b.drum(c0, F.n, F.a, 8, {{0.f, 0.3f, M_MID_B}, {0.12f, 0.24f, M_MID_B}, {0.12f, 0.12f, M_DARK}, {neck, 0.11f, M_MID}, {neck, 0.2f, M_RIM_MID}, {neck + 0.06f, 0.2f, M_RIM_MID}}, -1, M_DARK, PI / 8);
    if (b.detail) for (int k = 0; k < 3; k++) {
      const float a = TAU * k / 3.f;
      const vec3 out = F.a * std::cos(a) + F.w * std::sin(a);
      bar(b, c0 + out * 0.32f + F.n * 0.02f, c0 + out * 0.12f + F.n * (neck * 0.75f), 0.035f, M_MID, out);
    }
  } else if (b.detail) for (int k = 0; k < 4; k++) {
    const float a = TAU * k / 4.f;
    const vec3 out = F.a * std::cos(a) + F.w * std::sin(a), sd = glm::cross(F.n, out);
    b.poly({c0 + out * (R * 0.75f) - sd * 0.06f, c0 + out * (R + 0.16f) - sd * 0.06f, c0 + out * (R * 0.75f) + F.n * (R * 0.55f) - sd * 0.06f}, M_MID_B, -sd);
    b.poly({c0 + out * (R * 0.75f) + sd * 0.06f, c0 + out * (R + 0.16f) + sd * 0.06f, c0 + out * (R * 0.75f) + F.n * (R * 0.55f) + sd * 0.06f}, M_MID_B, sd);
    b.quad(c0 + out * (R + 0.16f) - sd * 0.06f, c0 + out * (R + 0.16f) + sd * 0.06f, c0 + out * (R * 0.75f) + F.n * (R * 0.55f) + sd * 0.06f, c0 + out * (R * 0.75f) + F.n * (R * 0.55f) - sd * 0.06f, M_RIM_MID, out + F.n);
  }
  // the dome (or ball): faceted rings of blued plates, a glowing seam between each band
  const bool ball = neck > 0.01f;
  const vec3 base = ball ? c0 + F.n * (neck + 0.06f) : c0;
  const float lo = ball ? -1.15f : -0.2f, hi = 1.45f;
  const int rings = b.detail ? 6 : 3;
  std::vector<Builder::St> S;
  for (int k = 0; k <= rings; k++) {
    const float phi = lo + (hi - lo) * k / rings;
    S.push_back({R * (std::sin(phi) - std::sin(lo)), R * std::cos(phi), (k % 2) ? M_DRUM : M_MID_B});
  }
  b.drum(base, F.n, F.a, n, S, M_DARK, M_RIM_MID, PI / n);
  if (!b.detail) return;
  for (int k = 1; k < rings; k += 2) {   // the glowing seams at the bands' joins (just proud)
    const float phi = lo + (hi - lo) * k / rings, tt = R * (std::sin(phi) - std::sin(lo)), rr = R * std::cos(phi);
    collar(b, base, F.n, F.a, n, tt - 0.025f, tt + 0.025f, rr - 0.01f, 0.03f, M_GLOW_AZURE, M_DARK);
  }
  const vec3 cap = base + F.n * (R * (std::sin(hi) - std::sin(lo)));
  b.drum(cap - F.n * 0.02f, F.n, F.a, 8, {{0.f, R * std::cos(hi) + 0.03f, M_RIM_LIGHT}, {0.07f, R * std::cos(hi), M_RIM_LIGHT}}, -1, M_GLOW_AZURE, PI / 8);
}

void shieldRing(Builder& b, PartCtx& c) {
  const MountFrame F = mountFrame(c);
  const float R = c.num("radius", 0.62f), H = c.num("height", R + 0.42f);
  const bool across = c.num("across", 0.f) > 0.f;
  const vec3 ax = across ? F.w : F.a, sd = across ? F.a : F.w;   // (the ring's axis; the yoke's arms either side along sd)
  const int n = b.detail ? 14 : 8;
  // the foot: a plated block, the yoke's arms up to the ring's sides
  platedBox(b, F.at(0, 0, 0.14f), sd, F.n, ax, vec3(R + 0.18f, 0.18f, 0.34f), 0.07f, M_DARK, {M_PLATE, M_LIGHT, M_PLATE_B}, FV | FW | FNW);
  if (b.detail) b.drum(F.at(0, 0, -0.1f), F.n, F.a, 8, {{0.f, R + 0.4f, M_DARK}, {0.12f, R + 0.36f, M_MID_B}}, -1, M_DARK, PI / 8);
  const vec3 mid = F.o + F.n * H;
  const float wr = 0.13f;   // (the ring's half thickness along its axis)
  for (float s : {-1.f, 1.f}) {
    const vec3 foot = F.o + F.n * 0.3f + sd * (s * (R + 0.08f)), knee = mid + sd * (s * (R + 0.12f));
    b.cbox((foot + knee) * 0.5f, sd, ax, F.n, vec3(0.07f, 0.1f, glm::length(knee - foot) * 0.5f), 0.03f, M_MID_B, M_DARK, true);
    b.drum(knee - sd * (s * 0.02f), sd * s, F.n, 8, {{0.f, 0.11f, M_DARK}, {0.14f, 0.11f, M_RIM_MID}}, -1, M_RIM_MID, PI / 8);   // (the pivot boss)
  }
  // the ring: a thick band round the axis (outer wall, faces, the inner wall facing in), coils of drum steel round it
  b.drum(mid - ax * wr, ax, F.n, n, {{0.f, R - 0.14f, M_DARK}, {0.f, R, M_RIM_MID}, {2 * wr, R, M_DRUM}, {2 * wr, R - 0.14f, M_RIM_MID}, {0.f, R - 0.14f, M_DARK}}, -1, -1, PI / n);
  if (!b.detail) return;
  collar(b, mid - ax * wr, ax, F.n, n, wr - 0.04f, wr + 0.04f, R, 0.03f, M_GLOW_AZURE, M_DARK);
  // the field across it: a glowing disc set back a little, a hot core
  {
    std::vector<vec3> P;
    const vec3 A = glm::normalize(F.n), B = glm::cross(ax, A);
    for (int k = 0; k < n; k++) { const float t = PI / n + TAU * k / n; P.push_back(mid + (A * std::cos(t) + B * std::sin(t)) * (R - 0.15f)); }
    b.poly(P, M_GLOW_AZURE, ax); b.poly(P, M_GLOW_AZURE, -ax);
    b.cbox(mid, sd, F.n, ax, vec3(0.1f, 0.1f, 0.05f), 0.04f, M_GLOW_HOT, M_GLOW_HOT, true);
  }
  for (int k = 0; k < 4; k++) {   // four clamps round the ring
    const float t = PI / 4 + TAU * k / 4.f;
    const vec3 out = F.n * std::cos(t) + sd * std::sin(t);
    b.cbox(mid + out * (R + 0.02f), glm::cross(ax, out), out, ax, vec3(0.08f, 0.05f, wr + 0.03f), 0.02f, M_RIM_DARK, M_RIM_DARK, true);
  }
}

} // namespace

void registerShieldParts() {
  registerMountBuilder("shield_pylon", shieldPylon, 1.50f);
  registerMountBuilder("shield_dome", shieldDome, 1.50f);
  registerMountBuilder("shield_ring", shieldRing, 1.50f);
}

} // namespace dq::hull
