// assets/ship_parts/cargo_pods.cpp — the cargo pod family (mounts on a spine module's flanks or roof): holds bolted on
// outside, along the ship, on clamps standing off the face (assets/ship_parts/mounts.h).
//   cargo_pod_box    a plated container, hazard bands round its ends, a stencilled panel, a hatch, an amber lamp.
//                    params: at, len (its half length), size (its half section)
//   cargo_pod_tank   a capsule tank, banded, its ends rounded, a valve and a pipe at its fore end. params: at, len, radius
//   cargo_rack       an open frame of rails holding crates of different sizes, strapped down. params: at, len, crates
#include "assets/ship_parts/mounts.h"

namespace dq::hull {
namespace {

// the clamps from the face out to a pod's underside (out `h` from the face), at `along`s
void clamps(Builder& b, const MountFrame& F, std::initializer_list<float> along, float h, float hw) {
  for (float t : along) {
    b.cbox(F.at(t, 0, h * 0.5f - 0.1f), F.w, F.a, F.n, vec3(hw, 0.1f, h * 0.5f + 0.1f), 0.04f, M_DARK, M_RIM_MID, true);
    if (b.detail) for (float s : {-1.f, 1.f}) b.stud(F.at(t, s * (hw - 0.06f), 0.04f), F.n, F.a, 0.035f, 0.035f, 0.04f, M_RIM_LIGHT, 0.01f);
  }
}

void podBox(Builder& b, PartCtx& c) {
  const MountFrame F = mountFrame(c);
  const float hl = c.num("len", 1.3f), hs = c.num("size", 0.5f), off = 0.22f;
  clamps(b, F, {-hl * 0.55f, hl * 0.55f}, off, hs * 0.7f);
  const vec3 pc = F.at(0, 0, off + hs);
  platedBox(b, pc, F.w, F.n, F.a, vec3(hs, hs, hl), 0.1f, M_MID_B, {M_PLATE, M_LIGHT, M_STENCIL, M_FRAME, M_PLATE_E, M_PLATE_B, M_LIGHT, M_PLATE_D}, FU | FNU | FV | FW | FNW);
  if (!b.detail) return;
  // hazard bands round its ends (a hoop standing just proud), a light frame rail along its outer edges, an amber lamp
  for (float s : {-1.f, 1.f}) {
    const vec3 hc = pc + F.a * (s * (hl - 0.22f));
    b.cbox(hc, F.w, F.n, F.a, vec3(hs + 0.08f, hs + 0.08f, 0.09f), 0.14f, M_HAZARD, M_HAZARD, true);
  }
  for (float s : {-1.f, 1.f}) bar(b, pc + F.n * (hs - 0.02f) + F.w * (s * (hs - 0.02f)) - F.a * (hl - 0.35f), pc + F.n * (hs - 0.02f) + F.w * (s * (hs - 0.02f)) + F.a * (hl - 0.35f), 0.04f, M_RIM_LIGHT, F.n);
  b.stud(pc + F.a * (-hl - 0.0f) + F.n * (hs * 0.55f), -F.a, F.w, 0.06f, 0.06f, 0.05f, M_GLOW_AMBER, 0.015f);
}

void podTank(Builder& b, PartCtx& c) {
  const MountFrame F = mountFrame(c);
  const float hl = c.num("len", 1.2f), R = c.num("radius", 0.45f), off = 0.18f;
  clamps(b, F, {-hl * 0.5f, hl * 0.5f}, off + 0.1f, R * 0.6f);
  const vec3 c0 = F.at(-hl, 0, off + R);
  const float L = 2 * hl;
  const int n = b.detail ? 12 : 6;
  if (b.detail)
    b.drum(c0, F.a, F.n, n, {{0.f, R * 0.25f, M_RIM_DARK}, {0.1f, R * 0.7f, M_MID_B}, {0.28f, R, M_MID}, {L * 0.3f, R, M_MID}, {L * 0.3f, R + 0.03f, M_RIM_DARK}, {L * 0.3f + 0.1f, R + 0.03f, M_RIM_DARK},
                             {L * 0.3f + 0.1f, R, M_MID}, {L * 0.5f - 0.12f, R, M_MID}, {L * 0.5f - 0.12f, R + 0.02f, M_HAZARD}, {L * 0.5f + 0.12f, R + 0.02f, M_HAZARD}, {L * 0.5f + 0.12f, R, M_MID},
                             {L * 0.7f - 0.1f, R, M_MID}, {L * 0.7f - 0.1f, R + 0.03f, M_RIM_DARK}, {L * 0.7f, R + 0.03f, M_RIM_DARK}, {L * 0.7f, R, M_MID},
                             {L - 0.28f, R, M_MID}, {L - 0.1f, R * 0.7f, M_MID_B}, {L, R * 0.25f, M_RIM_DARK}}, M_DARK, M_DARK, PI / n);
  else b.drum(c0, F.a, F.n, n, {{0.f, R * 0.5f, M_MID}, {0.2f, R, M_MID}, {L - 0.2f, R, M_MID}, {L, R * 0.5f, M_MID}}, M_DARK, M_DARK, PI / n);
  if (!b.detail) return;
  // its saddles round the clamps; a valve at its fore end, a pipe from it into the face
  for (float t : {-hl * 0.5f, hl * 0.5f}) collar(b, c0 + F.a * hl, F.a, F.n, n, t - 0.07f, t + 0.07f, R, 0.05f, M_DARK, M_RIM_MID);
  const vec3 vp = c0 - F.a * 0.02f;
  b.drum(vp, -F.a, F.n, 6, {{0.f, 0.06f, M_RIM_MID}, {0.14f, 0.06f, M_RIM_MID}}, -1, M_DARK, 0.f);
  b.drum(vp - F.a * 0.14f, -F.a, F.n, 8, {{0.f, 0.15f, M_BRONZE}, {0.04f, 0.15f, M_BRONZE}, {0.04f, 0.11f, M_BRONZE}, {0.f, 0.11f, M_BRONZE}}, -1, -1, 0.f);   // (the valve wheel)
  pipes(b, c0 + F.a * 0.25f - F.n * (R * 0.6f) + F.w * (R * 0.5f), F.at(-hl + 0.25f, R * 0.5f, -0.02f), F.w, 1, 0.045f);
  b.stud(c0 + F.a * (L * 0.5f) + F.n * (R + 0.02f), F.n, F.a, 0.05f, 0.05f, 0.04f, M_GLOW_AMBER, 0.015f);
}

void cargoRack(Builder& b, PartCtx& c) {
  const MountFrame F = mountFrame(c);
  const float hl = c.num("len", 1.3f), hw = 0.6f, hh = 0.55f;
  const int nc = std::clamp((int)c.num("crates", 3.f), 1, 4);
  // the bed: a plated deck on two clamps
  clamps(b, F, {-hl * 0.6f, hl * 0.6f}, 0.16f, hw * 0.7f);
  platedBox(b, F.at(0, 0, 0.2f), F.w, F.n, F.a, vec3(hw, 0.06f, hl), 0.03f, M_DARK, {M_PLATE_B}, FV);
  const float bed = 0.26f;
  // the frame: corner posts and rails round the top
  auto P = [&](float sx, float sy, float sz) { return F.at(sz * hl, sx * hw, bed + (sy > 0 ? hh : 0.f)); };
  for (float sx : {-1.f, 1.f}) for (float sz : {-1.f, 0.f, 1.f}) bar(b, P(sx, -1, sz), P(sx, 1, sz), 0.045f, M_MID_B, F.a);
  for (float sx : {-1.f, 1.f}) bar(b, P(sx, 1, -1), P(sx, 1, 1), 0.045f, M_RIM_MID, F.n);
  for (float sz : {-1.f, 1.f}) bar(b, P(-1, 1, sz), P(1, 1, sz), 0.045f, M_RIM_MID, F.n);
  // the crates: sizes down the rack, each plated, a strap over it
  const float span = 2 * hl - 0.2f;
  float t = -hl + 0.1f;
  for (int i = 0; i < nc; i++) {
    const float L = span / nc - 0.06f, h = hh * (i % 2 ? 0.7f : 0.92f), w = hw - (i % 3 == 2 ? 0.16f : 0.08f);
    const vec3 cc = F.at(t + L * 0.5f, 0, bed + h * 0.5f);
    const int m = i % 3 == 0 ? M_PLATE_E : i % 3 == 1 ? M_PLATE_B : M_PLATE_D;
    platedBox(b, cc, F.w, F.n, F.a, vec3(w, h * 0.5f, L * 0.5f), 0.05f, M_MID_B, {m, i % 2 ? M_FRAME : M_LIGHT}, FU | FNU | FV | FW | FNW);
    if (b.detail) {   // a rust strap over it, buckled
      const float sz = t + L * 0.5f;
      b.cbox(F.at(sz, 0, bed + h + 0.03f), F.w, F.n, F.a, vec3(w + 0.03f, 0.03f, 0.06f), 0.01f, M_BRONZE, M_BRONZE, true);
      for (float s : {-1.f, 1.f}) b.cbox(F.at(sz, s * (w + 0.03f), bed + h * 0.5f), F.w, F.n, F.a, vec3(0.02f, h * 0.5f + 0.03f, 0.06f), 0.005f, M_BRONZE, M_BRONZE, true);
      b.stud(F.at(sz, w * 0.5f, bed + h + 0.06f), F.n, F.a, 0.05f, 0.05f, 0.03f, M_RIM_LIGHT, 0.01f);
    }
    t += L + 0.06f;
  }
  if (b.detail) b.stud(P(1, 1, 1) + F.n * 0.05f, F.n, F.a, 0.05f, 0.05f, 0.05f, M_GLOW_AMBER, 0.015f);
}

} // namespace

void registerCargoPodParts() {
  registerMountBuilder("cargo_pod_box", podBox, 1.30f);
  registerMountBuilder("cargo_pod_tank", podTank, 1.30f);
  registerMountBuilder("cargo_rack", cargoRack, 1.30f);
}

} // namespace dq::hull
