// assets/ship_parts/decorations.cpp — the decoration family (mounts on a spine module's roof or flanks): the chunky
// clusters a hull carries at block scale (assets/ship_parts/mounts.h for their place).
//   deco_antennae   a plated block carrying masts of different heights, a cross bar, a small dish, lights at the tips.
//                   params: at, masts [heights], dish (0: none)
//   deco_vents      a low housing with a row of louvred bays in rust frames, an exhaust stub at its end. params: at,
//                   bays, fill ("louvre" or "grille")
//   deco_pipes      a run of pipes along the ship, standing off the face on clamps, elbows down into it at both ends, a
//                   junction box with a valve wheel in the middle. params: at, len (half), pipes, radius
//   deco_greebles   a cluster picked from a seed: hatches, a small tank, a box with a lit screen, a vent, a whip, pipe
//                   stubs. params: at, len (half), seed
#include "assets/ship_parts/mounts.h"

namespace dq::hull {
namespace {

void decoAntennae(Builder& b, PartCtx& c) {
  const MountFrame F = mountFrame(c);
  auto hs = c.nums("masts");
  if (hs.empty()) hs = {1.4f, 0.9f, 0.6f};
  const bool dish = c.num("dish", 1.f) > 0.f;
  const float hl = 0.18f + 0.22f * (float)hs.size();
  platedBox(b, F.at(0, 0, 0.08f), F.w, F.n, F.a, vec3(0.26f, 0.13f, hl), 0.06f, M_DARK, {M_PLATE, M_LIGHT, M_PLATE_D}, FV | FU | FNU);
  for (size_t i = 0; i < hs.size(); i++) {
    const float along = -hl + 0.22f + 0.44f * (float)i, across = (i % 2 ? 0.08f : -0.08f);
    const vec3 p = F.at(along, across, 0.21f);
    b.drum(p, F.n, F.a, b.detail ? 6 : 4, {{0.f, 0.07f, M_MID_B}, {0.12f, 0.07f, M_RIM_MID}, {0.12f, 0.045f, M_MID}, {hs[i], 0.03f, M_MID}}, M_DARK, M_MID, 0.f);
    if (!b.detail) continue;
    b.stud(p + F.n * hs[i], F.n, F.a, 0.045f, 0.045f, 0.07f, i == 0 ? M_NAV_RED : M_NAV_WHITE, 0.015f);
    if (i == 0) {   // the cross bar near the top of the tallest, little lit ends
      const vec3 q = p + F.n * (hs[i] * 0.72f);
      bar(b, q - F.w * 0.32f, q + F.w * 0.32f, 0.022f, M_MID, F.n);
      for (float s : {-1.f, 1.f}) b.drum(q + F.w * (s * 0.32f), F.n, F.a, 5, {{-0.12f, 0.018f, M_MID}, {0.1f, 0.018f, M_MID}}, M_DARK, M_NAV_WHITE, 0.f);
      collar(b, p, F.n, F.a, 6, hs[i] * 0.4f, hs[i] * 0.4f + 0.06f, 0.04f, 0.03f, M_RIM_DARK);
    }
    if (i == 1 && dish) {   // a small dish looking out to one side
      const vec3 dc = p + F.n * (hs[i] * 0.6f);
      const vec3 D = glm::normalize(F.w * (across < 0 ? -1.f : 1.f) + F.n * 0.6f);
      b.drum(dc + D * 0.03f, D, F.n, 8, {{0.f, 0.05f, M_DARK}, {0.1f, 0.22f, M_MID}, {0.1f, 0.24f, M_RIM_LIGHT}, {0.13f, 0.24f, M_RIM_LIGHT}, {0.13f, 0.21f, M_RIM_LIGHT}, {0.05f, 0.08f, M_RIM_LIGHT}}, M_DARK, M_DARK, PI / 8);
      bar(b, dc + D * 0.13f, dc + D * 0.32f, 0.012f, M_MID, F.n);
      b.stud(dc + D * 0.32f, D, F.a, 0.025f, 0.025f, 0.04f, M_GLOW_GREEN, 0.008f);
    }
  }
}

void decoVents(Builder& b, PartCtx& c) {
  const MountFrame F = mountFrame(c);
  const int bays = std::clamp((int)c.num("bays", 3.f), 1, 6);
  const int fill = c.p.value("fill", std::string("louvre")) == "grille" ? M_VENT : M_LOUVRE;
  const float bw = 0.46f, hl = bays * bw * 0.5f + 0.14f, hw = 0.34f, hh = 0.17f;
  platedBox(b, F.at(0, 0, hh - 0.06f), F.w, F.n, F.a, vec3(hw, hh + 0.06f, hl), 0.12f, M_MID_B, {M_PLATE_B, M_LIGHT}, FU | FNU | FW | FNW);
  const float top = 2 * hh;
  for (int i = 0; i < bays; i++) {   // the bays across its top (U along the ship, V across: U x V out)
    const float a0 = -hl + 0.14f + bw * i + 0.03f;
    vent(b, F.at(a0, -hw + 0.1f, top), F.a, F.w, F.n, bw - 0.06f, 2 * hw - 0.2f, fill);
  }
  if (!b.detail) return;
  // the exhaust stub at its aft end, a lamp
  b.drum(F.at(hl - 0.02f, 0, hh), F.a, F.n, 8, {{0.f, 0.12f, M_DARK}, {0.14f, 0.12f, M_RIM_DARK}, {0.14f, 0.08f, M_DARK}, {0.06f, 0.08f, M_SEAM}}, -1, M_SEAM, PI / 8);
  b.stud(F.at(-hl, hw * 0.5f, hh), -F.a, F.w, 0.04f, 0.04f, 0.04f, M_GLOW_AMBER, 0.01f);
}

void decoPipes(Builder& b, PartCtx& c) {
  const MountFrame F = mountFrame(c);
  const float hl = c.num("len", 1.4f), r = c.num("radius", 0.07f);
  const int np = std::clamp((int)c.num("pipes", 2.f), 1, 4);
  const float stand = 0.12f;   // (the run's axis off the face)
  pipes(b, F.at(-hl, 0, stand - r - 0.05f), F.at(hl, 0, stand - r - 0.05f), F.n, np, r);
  // the elbows down into the face at both ends, each pipe its own
  for (int i = 0; i < np; i++) {
    const float across = ((float)i - (np - 1) * 0.5f) * (r * 2.4f);
    for (float s : {-1.f, 1.f}) {
      const vec3 e = F.at(s * hl, across, stand);
      b.drum(e, -F.n, F.a, b.detail ? 6 : 4, {{-r, r, M_MID}, {stand + 0.15f, r, M_MID}}, -1, M_DARK, 0.f);
      if (b.detail) collar(b, e, -F.n, F.a, 6, stand * 0.6f, stand * 0.6f + 0.06f, r, 0.025f, M_RIM_DARK);
    }
  }
  // the junction box in the middle, its valve wheel on top
  const float jw = np * r * 1.2f + 0.14f;
  platedBox(b, F.at(0, 0, stand + 0.02f), F.w, F.n, F.a, vec3(jw, 0.17f, 0.22f), 0.05f, M_DARK, {M_PLATE_E}, FV | FU | FNU);
  if (!b.detail) return;
  const vec3 v = F.at(0, 0, stand + 0.19f);
  b.drum(v, F.n, F.a, 6, {{0.f, 0.04f, M_MID}, {0.12f, 0.04f, M_MID}}, -1, M_DARK, 0.f);
  b.drum(v + F.n * 0.12f, F.n, F.a, 8, {{0.f, 0.17f, M_BRONZE}, {0.04f, 0.17f, M_BRONZE}, {0.04f, 0.12f, M_BRONZE}, {0.f, 0.12f, M_BRONZE}}, -1, -1, PI / 8);
  for (int k = 0; k < 2; k++) { const float t = PI * k / 2.f; const vec3 d = F.a * std::cos(t) + F.w * std::sin(t); bar(b, v + F.n * 0.14f - d * 0.13f, v + F.n * 0.14f + d * 0.13f, 0.015f, M_BRONZE, F.n); }
  b.stud(F.at(0.22f, jw * 0.5f, stand + 0.06f), F.a, F.w, 0.035f, 0.035f, 0.03f, M_GLOW_GREEN, 0.01f);
}

void decoGreebles(Builder& b, PartCtx& c) {
  const MountFrame F = mountFrame(c);
  const float hl = c.num("len", 1.0f);
  u32 s = (u32)c.num("seed", 1.f) * 2654435761u + 7;
  auto rnd = [&]() { s = s * 1664525u + 1013904223u; return (float)(s >> 8 & 0xFFFF) / 65536.f; };
  // a dark plate under it all, then pieces along it, each its own kind
  platedBox(b, F.at(0, 0, 0.01f), F.w, F.n, F.a, vec3(0.42f, 0.05f, hl), 0.02f, M_DARK, {M_PLATE, M_PLATE_B}, FV);
  float t = -hl + 0.06f;
  int kind = (int)(rnd() * 7.f);
  while (t < hl - 0.3f) {
    const float L = std::min(0.35f + rnd() * 0.3f, hl - t - 0.05f);
    const float mid = t + L * 0.5f, side = rnd() < 0.5f ? -0.12f : 0.12f;
    switch (kind % 7) {
      case 0:   // a hatch, its grab handle, bolts at its corners
        b.plate1(F.at(t, -0.36f, 0.06f), F.a, F.w, F.n, L, 0.72f, M_PLATE_E, 0.06f);
        if (b.detail) {
          bar(b, F.at(mid - L * 0.25f, 0.22f, 0.16f), F.at(mid + L * 0.25f, 0.22f, 0.16f), 0.018f, M_RIM_LIGHT, F.n);
          for (float s : {-1.f, 1.f}) b.cbox(F.at(mid + s * L * 0.25f, 0.22f, 0.13f), F.a, F.w, F.n, vec3(0.02f, 0.02f, 0.04f), 0.005f, M_RIM_LIGHT, M_RIM_LIGHT, false);
        }
        break;
      case 1:   // a small tank lying across on saddles, banded
        b.drum(F.at(mid, -0.3f, 0.2f), F.w, F.n, b.detail ? 8 : 5, {{0.f, 0.06f, M_DARK}, {0.05f, 0.14f, M_MID}, {0.55f, 0.14f, M_MID}, {0.6f, 0.06f, M_DARK}}, M_DARK, M_DARK, PI / 8);
        if (b.detail) {
          collar(b, F.at(mid, -0.3f, 0.2f), F.w, F.n, 8, 0.27f, 0.33f, 0.14f, 0.02f, M_HAZARD);
          for (float s : {0.1f, 0.5f}) b.cbox(F.at(mid, -0.3f + s, 0.1f), F.a, F.w, F.n, vec3(0.13f, 0.03f, 0.05f), 0.01f, M_BRONZE, M_BRONZE, true);
        }
        break;
      case 5:   // a small sensor dome on a ring, lit at its foot
        b.drum(F.at(mid, side, 0.04f), F.n, F.a, b.detail ? 8 : 5, {{0.f, 0.2f, M_MID_B}, {0.06f, 0.2f, M_RIM_MID}, {0.06f, 0.16f, M_MID}, {0.16f, 0.15f, M_MID}, {0.24f, 0.1f, M_MID}, {0.28f, 0.03f, M_MID}}, -1, M_MID, PI / 8);
        if (b.detail) collar(b, F.at(mid, side, 0.04f), F.n, F.a, 8, 0.07f, 0.1f, 0.16f, 0.01f, M_GLOW_AZURE, M_DARK);
        break;
      case 6:   // a pair of capacitors standing up, capped, a bus across them
        for (float s : {-1.f, 1.f}) {
          b.drum(F.at(mid + s * L * 0.22f, -0.15f, 0.04f), F.n, F.a, b.detail ? 6 : 4, {{0.f, 0.1f, M_DRUM}, {0.34f, 0.1f, M_DRUM}, {0.34f, 0.07f, M_RIM_MID}, {0.4f, 0.07f, M_RIM_MID}}, -1, M_DARK, 0.f);
          if (b.detail) collar(b, F.at(mid + s * L * 0.22f, -0.15f, 0.04f), F.n, F.a, 6, 0.1f, 0.14f, 0.1f, 0.01f, M_GLOW_GREEN, M_DARK);
        }
        if (b.detail) bar(b, F.at(mid - L * 0.22f, -0.15f, 0.46f), F.at(mid + L * 0.22f, -0.15f, 0.46f), 0.02f, M_BRONZE, F.n);
        break;
      case 2:   // a box with a lit screen on its side
        platedBox(b, F.at(mid, side, 0.2f), F.w, F.n, F.a, vec3(0.2f, 0.16f, L * 0.45f), 0.04f, M_MID_B, {M_PLATE_D}, FV);
        if (b.detail) screen(b, F.at(mid + L * 0.3f, side + 0.205f, 0.1f), -F.a, F.n, F.w, L * 0.6f, 0.2f, rnd() < 0.5f ? M_GLOW_SCREEN : M_GLOW_GREEN);
        break;
      case 3:   // a vent
        vent(b, F.at(t, -0.3f, 0.06f), F.a, F.w, F.n, L, 0.6f, M_LOUVRE);
        break;
      default:   // a whip and a pipe stub
        if (b.detail) whip(b, F.at(mid, side, 0.06f), F.n, 0.5f + rnd() * 0.4f, M_NAV_RED);
        b.drum(F.at(mid, -side, 0.04f), F.n, F.a, 6, {{0.f, 0.08f, M_MID}, {0.2f, 0.08f, M_MID}, {0.2f, 0.1f, M_RIM_DARK}, {0.26f, 0.1f, M_RIM_DARK}}, -1, M_SEAM, 0.f);
        break;
    }
    t += L + 0.06f;
    kind += 1 + (int)(rnd() * 2.f);
  }
}

} // namespace

void registerDecorationParts() {
  registerMountBuilder("deco_antennae", decoAntennae, 1.40f);
  registerMountBuilder("deco_vents", decoVents, 1.40f);
  registerMountBuilder("deco_pipes", decoPipes, 1.40f);
  registerMountBuilder("deco_greebles", decoGreebles, 1.40f);
}

} // namespace dq::hull
