// assets/ship_parts/hoppers.cpp — the hopper family (mounts on a spine module's roof or flanks): collectors that take
// in what the ship gathers. Built out from their face (assets/ship_parts/mounts.h).
//   hopper_trough   a long drum-steel trough along the ship on a plated base, lit end rings, a grated intake inside, and
//                   two curved shutters (moving parts): landed they're rolled down its sides, open; in flight they roll up
//                   and close over it. A chute at its foot. params: at, len (its half length), radius
//   hopper_funnel   a square funnel on a plated pedestal, its mouth lipped and barred, a grate down in its throat, an
//                   outlet pipe to the face, a lamp at its lip. params: at, mouth (its half width), depth
#include "assets/ship_parts/mounts.h"

namespace dq::hull {
namespace {

float rad(float deg) { return deg * PI / 180.f; }

// an arc of a cylinder round the axis (c0..c1 along a), from angle p0 to p1 (from n toward w), radius r, k facets; facing
// out (or in, `inner`)
void arcWall(Builder& b, const MountFrame& F, vec3 c0, float len, float p0, float p1, float r, int k, int mat, bool inner) {
  for (int i = 0; i < k; i++) {
    const float a0 = p0 + (p1 - p0) * i / k, a1 = p0 + (p1 - p0) * (i + 1) / k;
    const vec3 e0 = F.n * std::cos(a0) + F.w * std::sin(a0), e1 = F.n * std::cos(a1) + F.w * std::sin(a1);
    const vec3 mid = glm::normalize(e0 + e1);
    b.quad(c0 + e0 * r, c0 + e1 * r, c0 + e1 * r + F.a * len, c0 + e0 * r + F.a * len, mat, inner ? -mid : mid);
  }
}

void hopperTrough(Builder& b, PartCtx& c) {
  const MountFrame F = mountFrame(c);
  const float hl = c.num("len", 1.3f), R = c.num("radius", 0.5f);
  const float open = rad(55.f);   // (the opening: either side of the top)
  // the base: a plated block, the trough sunk in it
  platedBox(b, F.at(0, 0, 0.12f), F.w, F.n, F.a, vec3(R + 0.16f, 0.16f, hl), 0.06f, M_DARK, {M_PLATE, M_LIGHT, M_PLATE_D}, FU | FNU | FW | FNW);
  const vec3 ax = F.at(-hl + 0.12f, 0, 0.28f + R * 0.45f), ax1 = ax + F.a * (2 * hl - 0.24f);
  const float len = 2 * hl - 0.24f;
  const int k = b.detail ? 10 : 5;
  if (!b.detail) { b.drum(ax, F.a, F.n, 6, {{0.f, R, M_DRUM}, {len, R, M_DRUM}}, M_DARK, M_DARK, 0.f); return; }
  // the trough's walls (outside drum steel, inside dark), its ends closed round the opening, the intake grate inside
  arcWall(b, F, ax, len, open, TAU - open, R, k, M_DRUM, false);
  arcWall(b, F, ax, len, open, TAU - open, R - 0.06f, k, M_SEAM, true);
  for (float s : {-1.f, 1.f}) {   // the lips along the opening
    const vec3 e = F.n * std::cos(open) + F.w * (s * std::sin(open));
    b.quad(ax + e * (R - 0.06f), ax + e * R, ax1 + e * R, ax1 + e * (R - 0.06f), M_RIM_MID, F.n);
  }
  for (int end = 0; end < 2; end++) {   // the end plates: the arc's ring closed, a light rim round it
    const vec3 cc = end ? ax1 : ax, N = end ? F.a : -F.a;
    std::vector<vec3> P;
    for (int i = 0; i <= k; i++) { const float a = open + (TAU - 2 * open) * i / k; P.push_back(cc + (F.n * std::cos(a) + F.w * std::sin(a)) * R); }
    P.insert(P.begin(), cc + F.n * (R * std::cos(open)));
    b.poly(P, M_MID_B, N);
    collar(b, cc - F.a * 0.06f, F.a, F.n, 12, 0.f, 0.12f, R, 0.06f, M_BRONZE, M_RIM_DARK);
    b.stud(cc + N * 0.07f + F.n * (R * 0.4f), N, F.w, 0.06f, 0.06f, 0.04f, M_GLOW_AMBER, 0.015f);
  }
  {   // the grate across the trough inside, under the opening
    const float y = R * std::cos(open) - 0.22f, hw = std::sqrt(std::max(0.f, (R - 0.06f) * (R - 0.06f) - y * y));
    const vec3 g = ax + F.n * y;
    b.vHint = F.w;
    b.quad(g - F.w * hw, g + F.w * hw, g + F.w * hw + F.a * len, g - F.w * hw + F.a * len, M_VENT, F.n);
    b.vHint = vec3(0);
  }
  // the shutters: curved plates just outside the trough's wall, each a moving part turning about its axis
  const float rs = R + 0.045f;
  for (float s : {-1.f, 1.f}) {
    // landed: rolled down its side (the opening's half from 0 to s*open, turned on by s*(open + 25 degrees))
    const float roll = s * (open + rad(30.f));
    Mover mv; mv.name = "hopper_shutter"; mv.pivot = ax; mv.axis = F.a; mv.angle = roll; mv.t0 = 0.f; mv.t1 = 0.4f;
    const u8 keep = b.part; b.part = c.mover(mv);
    // its landed place: the closed shutter's arc (0..s*open) turned by roll (an angle p goes to p + roll ... a turn by
    // psi about a takes p to p - psi, so landed it sits at p + roll)
    const float p0 = 0.f + roll, p1 = s * (open + 0.03f) + roll;
    arcWall(b, F, ax - F.a * 0.02f, len + 0.04f, std::min(p0, p1), std::max(p0, p1), rs, 4, M_TREAD, false);
    arcWall(b, F, ax - F.a * 0.02f, len + 0.04f, std::min(p0, p1), std::max(p0, p1), rs - 0.03f, 4, M_DARK, true);
    // its ribs and its lit edge
    for (int i = 0; i <= 3; i++) {
      const vec3 rc = ax + F.a * (len * i / 3.f);
      const float pm = (p0 + p1) * 0.5f;
      const vec3 e = F.n * std::cos(pm) + F.w * std::sin(pm);
      b.cbox(rc + e * (rs + 0.02f), F.a, e, glm::cross(F.a, e), vec3(0.05f, 0.025f, rs * std::fabs(p1 - p0) * 0.5f), 0.01f, M_RIM_MID, M_RIM_MID, true);
    }
    // its edges and ends closed (a shell, so it covers what's under it wherever it lies): the leading edge lit amber
    const vec3 ee = F.n * std::cos(p0) + F.w * std::sin(p0), ef = F.n * std::cos(p1) + F.w * std::sin(p1);
    const vec3 s0 = ax - F.a * 0.02f, s1 = ax1 + F.a * 0.02f;
    b.quad(s0 + ee * (rs - 0.03f), s0 + ee * rs, s1 + ee * rs, s1 + ee * (rs - 0.03f), M_GLOW_AMBER, glm::cross(F.a, ee) * s);
    b.quad(s0 + ef * (rs - 0.03f), s0 + ef * rs, s1 + ef * rs, s1 + ef * (rs - 0.03f), M_DARK, glm::cross(F.a, ef) * -s);
    for (int end = 0; end < 2; end++) for (int k = 0; k < 4; k++) {
      const float lo = std::min(p0, p1), hi = std::max(p0, p1), a0 = lo + (hi - lo) * k / 4, a1 = lo + (hi - lo) * (k + 1) / 4;
      const vec3 e0 = F.n * std::cos(a0) + F.w * std::sin(a0), e1 = F.n * std::cos(a1) + F.w * std::sin(a1), cc = end ? s1 : s0;
      b.quad(cc + e0 * (rs - 0.03f), cc + e1 * (rs - 0.03f), cc + e1 * rs, cc + e0 * rs, M_RIM_DARK, end ? F.a : -F.a);
    }
    b.part = keep;
  }
  // the chute at its fore end down to the face
  b.drum(ax - F.a * 0.15f - F.n * (R * 0.3f), -F.n, F.a, 6, {{0.f, 0.12f, M_MID_B}, {0.28f + R * 0.15f, 0.12f, M_MID_B}}, M_DARK, M_DARK, 0.f);
}

void hopperFunnel(Builder& b, PartCtx& c) {
  const MountFrame F = mountFrame(c);
  const float mh = c.num("mouth", 0.62f), depth = c.num("depth", 0.55f);
  const float sq = std::sqrt(2.f);   // (a 4-sided drum's radius is its half diagonal)
  // the pedestal: a plated block, a hatch on one side
  platedBox(b, F.at(0, 0, 0.22f), F.w, F.n, F.a, vec3(0.42f, 0.24f, 0.42f), 0.07f, M_MID_B, {M_PLATE_E, M_LIGHT, M_PLATE_B}, FU | FNU | FW | FNW);
  const vec3 c0 = F.at(0, 0, 0.46f);
  // the funnel: its walls rising from the pedestal to the lipped mouth, its throat going back down inside to a grate
  if (b.detail)
    b.drum(c0, F.n, F.a, 4, {{0.f, 0.36f * sq, M_MID_B}, {depth, mh * sq, M_MID}, {depth, (mh + 0.07f) * sq, M_RIM_MID}, {depth + 0.08f, (mh + 0.07f) * sq, M_RIM_MID},
                             {depth + 0.08f, (mh - 0.05f) * sq, M_RIM_LIGHT}, {0.12f, 0.26f * sq, M_SEAM}}, -1, M_VENT, PI / 4);
  else b.drum(c0, F.n, F.a, 4, {{0.f, 0.36f * sq, M_MID_B}, {depth + 0.08f, (mh + 0.07f) * sq, M_MID}}, -1, M_DARK, PI / 4);
  if (!b.detail) return;
  // bars across the mouth, a plate on each wall's outside, a lamp at the lip
  const vec3 top = c0 + F.n * (depth + 0.09f);
  for (int i = -1; i <= 1; i++) bar(b, top + F.w * (i * mh * 0.5f) - F.a * mh, top + F.w * (i * mh * 0.5f) + F.a * mh, 0.03f, M_RIM_DARK, F.n);
  for (int k = 0; k < 4; k++) {
    const float t = TAU * k / 4.f;
    const vec3 out = F.a * std::cos(t) + F.w * std::sin(t);
    const vec3 lo = c0 + out * 0.36f, hi = c0 + out * mh + F.n * depth;
    vec3 N = glm::normalize(glm::cross(hi - lo, glm::cross(F.n, out)));
    if (glm::dot(N, out) < 0) N = -N;
    plateFace(b, (lo + hi) * 0.5f, N, glm::normalize(hi - lo), 0.65f, glm::length(hi - lo) * 0.8f, {M_PLATE_C}, 0.03f);
  }
  b.stud(top + F.a * (mh + 0.07f) + F.w * (mh * 0.6f), F.a, F.w, 0.05f, 0.05f, 0.05f, M_GLOW_AMBER, 0.015f);
  // the outlet: a pipe from the pedestal's side down into the face, a clamp
  pipes(b, F.at(0.43f, 0.12f, 0.3f), F.at(0.43f, 0.12f, -0.05f), F.a, 1, 0.07f);
}

} // namespace

void registerHopperParts() {
  registerMountBuilder("hopper_trough", hopperTrough, 1.35f);
  registerMountBuilder("hopper_funnel", hopperFunnel, 1.35f);
}

} // namespace dq::hull
