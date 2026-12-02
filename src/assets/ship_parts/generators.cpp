// assets/ship_parts/generators.cpp — the generator family (mounts on a spine module's roof or flanks): power units,
// built out from their face (assets/ship_parts/mounts.h), so the same unit stands on the roof or juts from a flank.
//   generator_reactor   a reactor drum in a barred cage, its core glowing through a window band, two tanks piped to it, a
//                       plated deck under it. params: at, size (the cage's half length), tanks (0: none)
//   generator_coils     a hot core column in a cage of bars, four coil drums round it on struts, plated pylons at the
//                       corners, a lit ring at its foot. params: at, height, coils (how many round it)
//   generator_cells     a battery bank: a plated housing, a row of cells on it (drums with glowing charge bands), cables to
//                       the face, a small status screen. params: at, cells (how many), height (the cells')
#include "assets/ship_parts/mounts.h"

namespace dq::hull {
namespace {

void generatorReactor(Builder& b, PartCtx& c) {
  const MountFrame F = mountFrame(c);
  const float hl = c.num("size", 0.85f), hw = 0.62f, ey = 0.6f;   // (the cage's half length along the ship, half width, half height)
  const bool tanks = c.num("tanks", 1.f) > 0.f;
  const float deckW = hw + (tanks ? 0.47f : 0.14f);
  // the deck: a plated slab into the face
  platedBox(b, F.at(0, 0, 0.02f), F.w, F.n, F.a, vec3(deckW, 0.12f, hl + 0.14f), 0.05f, M_DARK, {M_PLATE, M_LIGHT, M_PLATE_D, M_PLATE_B}, FV | FW | FNW | FU | FNU);
  const float top = 0.14f;   // (the deck's top)
  const vec3 mid = F.at(0, 0, top + 0.065f + ey);
  // the reactor: a drum along the ship on two saddles, its ends capped dark, a glowing core window round its middle
  const int n = b.detail ? 12 : 6;
  const float L = 2 * hl - 0.24f, m = L * 0.5f;
  const vec3 r0 = mid - F.a * m;
  if (b.detail)
    b.drum(r0, F.a, F.n, n, {{0.f, 0.3f, M_DARK}, {0.06f, 0.38f, M_RIM_DARK}, {0.18f, 0.42f, M_DRUM}, {m - 0.2f, 0.42f, M_DRUM}, {m - 0.2f, 0.45f, M_RIM_MID}, {m - 0.14f, 0.45f, M_RIM_MID},
                             {m - 0.14f, 0.4f, M_GLOW_AZURE}, {m + 0.14f, 0.4f, M_GLOW_AZURE}, {m + 0.14f, 0.45f, M_RIM_MID}, {m + 0.2f, 0.45f, M_RIM_MID}, {m + 0.2f, 0.42f, M_DRUM},
                             {L - 0.18f, 0.42f, M_DRUM}, {L - 0.06f, 0.38f, M_RIM_DARK}, {L, 0.3f, M_DARK}}, M_DARK, M_DARK, PI / n);
  else b.drum(r0, F.a, F.n, n, {{0.f, 0.42f, M_DRUM}, {L, 0.42f, M_DRUM}}, M_DARK, M_DARK, PI / n);
  for (float sz : {-1.f, 1.f}) {   // the saddles
    const vec3 sc = F.at(sz * hl * 0.55f, 0, top + 0.13f);
    b.cbox(sc, F.w, F.n, F.a, vec3(0.34f, 0.13f, 0.07f), 0.04f, M_MID_B, M_DARK, true);
  }
  // the cage: posts at its corners, rails along its top and foot, braces across its sides
  auto C = [&](float sx, float sy, float sz) { return mid + F.w * (sx * hw) + F.n * (sy * ey) + F.a * (sz * hl); };
  const float bw = 0.065f;
  for (float sx : {-1.f, 1.f}) for (float sz : {-1.f, 1.f}) bar(b, C(sx, -1, sz), C(sx, 1, sz), bw, M_BRONZE, F.a);
  for (float sy : {-1.f, 1.f}) {
    for (float sx : {-1.f, 1.f}) bar(b, C(sx, sy, -1), C(sx, sy, 1), bw, sy > 0 ? M_RIM_LIGHT : M_BRONZE, F.n);
    for (float sz : {-1.f, 1.f}) bar(b, C(-1, sy, sz), C(1, sy, sz), bw, sy > 0 ? M_RIM_LIGHT : M_BRONZE, F.n);
  }
  if (b.detail) {
    for (float sx : {-1.f, 1.f}) bar(b, C(sx, -1, -1) + F.n * 0.05f, C(sx, 1, 1) - F.n * 0.05f, 0.04f, M_DARK, F.w);
    for (float sx : {-1.f, 1.f}) for (float sz : {-1.f, 1.f}) b.stud(C(sx, 1, sz) + F.n * bw, F.n, F.a, 0.07f, 0.07f, 0.04f, M_RIM_LIGHT, 0.02f);
    navLight(b, C(1, 1, -1) + F.n * 0.1f, F.n, M_GLOW_AMBER);
  }
  // the tanks either side outside the cage, piped in
  if (tanks) for (float s : {-1.f, 1.f}) {
    const vec3 tc = F.at(-hl * 0.8f, s * (hw + 0.24f), top + 0.22f);
    b.drum(tc, F.a, F.n, b.detail ? 8 : 5, {{0.f, 0.08f, M_DARK}, {0.06f, 0.21f, M_MID_B}, {hl * 1.5f, 0.21f, M_MID}, {hl * 1.5f + 0.06f, 0.08f, M_DARK}}, M_DARK, M_DARK, PI / 8);
    if (!b.detail) continue;
    collar(b, tc, F.a, F.n, 8, hl * 0.35f, hl * 0.35f + 0.06f, 0.21f, 0.02f, M_RIM_DARK);
    collar(b, tc, F.a, F.n, 8, hl * 1.1f, hl * 1.1f + 0.06f, 0.21f, 0.02f, M_RIM_DARK);
    pipes(b, F.at(hl * 0.1f, s * (hw + 0.17f), top + 0.42f), F.at(hl * 0.1f, s * 0.46f, top + 0.62f), F.a, 1, 0.045f);
  }
}

void generatorCoils(Builder& b, PartCtx& c) {
  const MountFrame F = mountFrame(c);
  const float H = c.num("height", 1.0f);
  const int nc = std::clamp((int)c.num("coils", 4.f), 2, 6);
  const int n = b.detail ? 10 : 6;
  plinth(b, F, 0.85f, 0.16f);
  const vec3 c0 = F.at(0, 0, 0.16f);
  // the core: a hot column in a dark sleeve, open in a window band, capped
  b.drum(c0, F.n, F.a, n, {{0.f, 0.3f, M_MID_B}, {0.18f, 0.28f, M_DARK}, {0.18f, 0.22f, M_DARK}, {0.25f, 0.22f, M_DARK}, {0.25f, 0.15f, M_GLOW_HOT}, {H - 0.25f, 0.15f, M_GLOW_HOT},
                          {H - 0.25f, 0.22f, M_DARK}, {H - 0.18f, 0.22f, M_DARK}, {H - 0.18f, 0.28f, M_RIM_MID}, {H, 0.26f, M_RIM_MID}}, -1, M_DARK, PI / n);
  if (b.detail) {
    for (int k = 0; k < 6; k++) {   // bars round the core's window
      const float t = TAU * k / 6.f;
      const vec3 o = (F.a * std::cos(t) + F.w * std::sin(t)) * 0.21f;
      bar(b, c0 + o + F.n * 0.22f, c0 + o + F.n * (H - 0.22f), 0.025f, M_MID, F.n);
    }
    collar(b, c0, F.n, F.a, n, H * 0.5f - 0.03f, H * 0.5f + 0.03f, 0.18f, 0.03f, M_GLOW_AZURE, M_DARK);
  }
  // the coils round it on struts, and the pylons between them
  for (int k = 0; k < nc; k++) {
    const float t = PI / 4.f + TAU * k / nc;
    const vec3 out = F.a * std::cos(t) + F.w * std::sin(t), tan = glm::cross(F.n, out);
    const vec3 cc = c0 + out * 0.55f + F.n * (H * 0.45f);
    b.drum(cc - F.n * 0.28f, F.n, out, b.detail ? 8 : 5, {{0.f, 0.12f, M_DARK}, {0.04f, 0.17f, M_RIM_DARK}, {0.1f, 0.17f, M_DRUM}, {0.46f, 0.17f, M_DRUM}, {0.52f, 0.12f, M_RIM_DARK}}, M_DARK, M_DARK, PI / 8);
    bar(b, cc - out * 0.13f, c0 + out * 0.28f + F.n * (H * 0.45f), 0.04f, M_MID_B, F.n);
    if (b.detail) {
      collar(b, cc - F.n * 0.28f, F.n, out, 8, 0.27f, 0.31f, 0.17f, 0.02f, M_GLOW_AZURE, M_DARK);
      // a pylon between this coil and the next: a plated post, lit at its top
      const float t2 = t + PI / nc;
      const vec3 o2 = F.a * std::cos(t2) + F.w * std::sin(t2);
      platedBox(b, c0 + o2 * 0.7f + F.n * (H * 0.4f), glm::cross(F.n, o2), F.n, o2, vec3(0.1f, H * 0.4f, 0.08f), 0.03f, M_MID_B, {M_LIGHT}, FW, 0.03f);
      b.stud(c0 + o2 * 0.7f + F.n * (H * 0.8f), F.n, o2, 0.05f, 0.05f, 0.05f, M_GLOW_AMBER, 0.015f);
    }
    (void)tan;
  }
  if (b.detail) collar(b, c0, F.n, F.a, 12, 0.0f, 0.04f, 0.84f, 0.025f, M_GLOW_AZURE, M_DARK);
}

void generatorCells(Builder& b, PartCtx& c) {
  const MountFrame F = mountFrame(c);
  const int nc = std::clamp((int)c.num("cells", 3.f), 1, 6);
  const float ch = c.num("height", 0.6f), pitch = 0.46f, hl = nc * pitch * 0.5f + 0.12f;
  // the housing: a plated block along the ship, louvred along its sides
  platedBox(b, F.at(0, 0, 0.18f), F.w, F.n, F.a, vec3(0.42f, 0.24f, hl), 0.08f, M_MID_B, {M_PLATE, M_LIGHT, M_PLATE_C, M_PLATE_B}, FV | FU | FNU | FW | FNW);
  // the cells: drums on top, each with a glowing charge band and a lit cap
  for (int i = 0; i < nc; i++) {
    const vec3 cc = F.at(-hl + 0.12f + pitch * (i + 0.5f), 0, 0.42f);
    b.drum(cc, F.n, F.a, b.detail ? 8 : 5, {{0.f, 0.19f, M_DARK}, {0.06f, 0.19f, M_RIM_DARK}, {0.06f, 0.17f, M_MID}, {ch, 0.17f, M_MID}, {ch, 0.12f, M_RIM_MID}, {ch + 0.06f, 0.1f, M_RIM_MID}}, -1, M_DARK, PI / 8);
    if (!b.detail) continue;
    collar(b, cc, F.n, F.a, 8, ch * 0.35f, ch * 0.35f + 0.1f, 0.17f, 0.02f, i % 2 ? M_GLOW_GREEN : M_GLOW_AZURE, M_DARK);
    b.stud(cc + F.n * (ch + 0.06f), F.n, F.a, 0.04f, 0.04f, 0.05f, M_GLOW_AMBER, 0.01f);
  }
  if (!b.detail) return;
  // the bus: a bar along the cells' caps; cables down to the face; a small status screen on the housing's end
  bar(b, F.at(-hl + 0.12f, 0.2f, 0.42f + ch + 0.08f), F.at(hl - 0.12f, 0.2f, 0.42f + ch + 0.08f), 0.03f, M_RIM_DARK, F.n);
  pipes(b, F.at(-hl - 0.02f, -0.25f, 0.3f), F.at(-hl - 0.02f, -0.25f, -0.05f), -F.a, 2, 0.04f);
  const vec3 so = F.at(hl + 0.02f, -0.22f, 0.04f);
  screen(b, so, F.w, F.n, F.a, 0.44f, 0.24f, M_GLOW_GREEN);
}

} // namespace

void registerGeneratorParts() {
  registerMountBuilder("generator_reactor", generatorReactor, 1.30f);
  registerMountBuilder("generator_coils", generatorCoils, 1.30f);
  registerMountBuilder("generator_cells", generatorCells, 1.30f);
}

} // namespace dq::hull
