// assets/ship_parts/scanners.cpp — the scanner family (mounts on a spine module's roof): what the ship sees with. Each
// stands on an octagonal foot (assets/ship_parts/mounts.h: its place, "at").
//   scanner_dish     a dish on a yoke atop a short mast: a bowl lit pale inside, a lip round it, a feed horn on three
//                    struts glowing at its tip, a counterweight behind. params: at, mast (the column's height), dish (its
//                    radius), tilt (how far it looks up, degrees), yaw (which way, degrees from the bow), feed (the horn's
//                    reach)
//   scanner_array    a sensor array: two or three flat panels fanned round a mast, their faces tiled with lit sensor
//                    cells, on a plated base; whip antennas with lights at their tips. params: at, height, panels, spread
//                    (degrees between the panels), tilt (the panels' lean back), cells (a panel's cells across)
//   scanner_radome   a faceted sensor dome on a stepped foot (or a neck), a glowing band round its waist, a beacon and a
//                    whip on top. params: at, radius, neck (its height under the dome)
#include "assets/ship_parts/mounts.h"

namespace dq::hull {
namespace {

float rad(float deg) { return deg * PI / 180.f; }

void scannerDish(Builder& b, PartCtx& c) {
  const MountFrame F = mountFrame(c);
  const float mast = c.num("mast", 0.8f), R = c.num("dish", 0.85f), tilt = rad(c.num("tilt", 35.f)), yaw = rad(c.num("yaw", 0.f)), feed = c.num("feed", 0.45f);
  const int n = b.detail ? 12 : 6;
  plinth(b, F, 0.42f, 0.2f);
  // the mast: a column with a lit collar, a turntable on top
  const vec3 m0 = F.at(0, 0, 0.2f);
  b.drum(m0, F.n, F.a, b.detail ? 8 : 5, {{0.f, 0.13f, M_MID}, {mast, 0.11f, M_MID}}, -1, M_DARK, PI / 8);
  if (b.detail) collar(b, m0, F.n, F.a, 8, mast * 0.35f, mast * 0.35f + 0.08f, 0.12f, 0.035f, M_RIM_LIGHT, M_RIM_MID);
  const vec3 tt = m0 + F.n * mast;
  b.drum(tt, F.n, F.a, b.detail ? 8 : 5, {{0.f, 0.24f, M_DARK}, {0.12f, 0.24f, M_RIM_MID}, {0.12f, 0.2f, M_DARK}}, M_DARK, M_DARK, PI / 8);
  // the dish's look: turned `yaw` from the bow about the mast, raised `tilt`
  const vec3 fwd = -F.a, side = F.w;
  const vec3 hz = glm::normalize(fwd * std::cos(yaw) + side * std::sin(yaw));
  const vec3 D = glm::normalize(hz * std::cos(tilt) + F.n * std::sin(tilt));
  const vec3 axle = glm::normalize(glm::cross(D, F.n));   // (the yoke's pivot: across the look, level)
  const vec3 piv = tt + F.n * (0.18f + R * 0.5f);
  // the yoke: a cross bar on the turntable and an arm up each side to the pivot
  {
    const float ya = R * 0.42f + 0.1f;
    const vec3 lo = tt + F.n * 0.16f;
    bar(b, lo - glm::normalize(glm::cross(F.n, hz)) * ya, lo + glm::normalize(glm::cross(F.n, hz)) * ya, 0.06f, M_DARK, F.n);
    for (float s : {-1.f, 1.f}) {
      const vec3 side2 = glm::normalize(glm::cross(F.n, hz)) * (ya * s);
      bar(b, lo + side2, piv + axle * (glm::dot(axle, side2) > 0 ? ya : -ya) * 1.f, 0.055f, M_MID_B, hz);
    }
  }
  // the bowl: its back a shallow cone to a hub, a lip round its rim, the inside pale (a cavity looking along D)
  const vec3 c0 = piv - D * 0.2f;
  const float d0 = 0.33f;   // (the bowl's depth)
  if (b.detail)
    b.drum(c0, D, F.n, n, {{0.f, 0.14f, M_DARK}, {0.1f, R * 0.5f, M_MID_B}, {d0, R, M_MID}, {d0, R + 0.06f, M_RIM_LIGHT}, {d0 + 0.07f, R + 0.06f, M_RIM_LIGHT},
                           {d0 + 0.07f, R - 0.03f, M_RIM_MID}, {d0 - 0.02f, R * 0.72f, M_RIM_LIGHT}, {0.2f, R * 0.4f, M_RIM_LIGHT}, {0.14f, 0.16f, M_RIM_LIGHT}}, M_DARK, M_DARK, PI / n);
  else b.drum(c0, D, F.n, n, {{0.f, 0.14f, M_DARK}, {d0, R, M_MID}}, M_DARK, M_MID_B, PI / n);
  if (!b.detail) return;
  // the feed horn on three struts from the rim, its tip glowing; a counterweight behind the hub
  const vec3 tip = c0 + D * (d0 + feed + 0.1f);
  const vec3 A = glm::normalize(F.n - D * glm::dot(F.n, D)), Bv = glm::cross(D, A);
  for (int k = 0; k < 3; k++) {
    const float t = TAU * k / 3.f + PI / 2.f;
    bar(b, c0 + D * (d0 + 0.02f) + (A * std::cos(t) + Bv * std::sin(t)) * (R * 0.92f), tip - D * 0.12f, 0.025f, M_MID, D);
  }
  b.drum(tip - D * 0.2f, D, A, 6, {{0.f, 0.07f, M_DARK}, {0.18f, 0.06f, M_DARK}, {0.18f, 0.045f, M_DARK}, {0.24f, 0.045f, M_GLOW_GREEN}}, M_DARK, M_GLOW_GREEN, PI / 6);
  b.cbox(c0 - D * 0.12f, axle, glm::cross(D, axle), D, vec3(0.2f, 0.14f, 0.1f), 0.04f, M_DARK, M_MID_B, true);
  b.stud(tt + F.n * 0.12f + hz * 0.2f, F.n, hz, 0.05f, 0.05f, 0.05f, M_NAV_RED, 0.015f);   // (a warning lamp on the turntable)
}

void scannerArray(Builder& b, PartCtx& c) {
  const MountFrame F = mountFrame(c);
  const float H = c.num("height", 1.3f), spread = rad(c.num("spread", 70.f)), lean = rad(c.num("tilt", 15.f));
  const int np = std::clamp((int)c.num("panels", 2.f), 1, 4), cells = std::clamp((int)c.num("cells", 3.f), 2, 5);
  // the base: a plated block along the ship, a lit lip, the mast's foot
  platedBox(b, F.at(0, 0, 0.12f), F.w, F.n, F.a, vec3(0.4f, 0.17f, 0.55f), 0.07f, M_DARK, {M_PLATE, M_LIGHT, M_PLATE_D}, FV | FU | FNU);
  if (b.detail) b.drum(F.at(0, 0, -0.1f), F.n, F.a, 8, {{0.f, 0.62f, M_DARK}, {0.14f, 0.6f, M_MID_B}}, -1, M_DARK, PI / 8);   // (a skirt into the roof)
  const vec3 m0 = F.at(0, 0, 0.29f);
  b.drum(m0, F.n, F.a, b.detail ? 6 : 4, {{0.f, 0.08f, M_MID}, {H, 0.06f, M_MID}}, -1, M_DARK, PI / 6);
  // the panels: each faces out from the mast, leaning back, its face a grid of lit cells in dark wells
  const float pw = 0.78f, ph = 0.9f, pt = 0.05f;
  for (int i = 0; i < np; i++) {
    const float yaw = PI + (np == 1 ? 0.f : spread * ((float)i - (np - 1) * 0.5f));   // (round the bow)
    const vec3 hz = glm::normalize(F.a * std::cos(yaw) + F.w * std::sin(yaw));
    const vec3 d = glm::normalize(hz * std::cos(lean) + F.n * std::sin(lean));
    const vec3 V = glm::normalize(F.n - d * glm::dot(F.n, d)), U = glm::cross(V, d);
    const vec3 pc = m0 + F.n * (H * 0.6f) + hz * 0.16f;
    b.cbox(pc, U, V, d, vec3(pw * 0.5f, ph * 0.5f, pt), 0.03f, M_DARK, M_DARK, true);
    bar(b, m0 + F.n * (H * 0.35f), pc - d * pt - V * 0.25f, 0.03f, M_MID_B, F.n);   // (its strut back to the mast)
    if (!b.detail) continue;
    plateFace(b, pc - d * pt, -d, V, pw - 0.08f, ph - 0.08f, {M_LIGHT}, 0.02f);   // (its back)
    const float cw = (pw - 0.12f) / cells, rows = std::max(2, (int)std::lround((ph - 0.12f) / cw));
    const float chh = (ph - 0.12f) / rows;
    for (int r = 0; r < rows; r++) for (int k = 0; k < cells; k++) {
      const vec3 cc = pc + d * (pt + 0.012f) + U * (-(pw - 0.12f) * 0.5f + cw * (k + 0.5f)) + V * (-(ph - 0.12f) * 0.5f + chh * (r + 0.5f));
      const int g = (r * 7 + k * 3 + i) % 5 == 0 ? M_GLOW_AMBER : (r + k) % 2 ? M_GLOW_SCREEN : M_GLOW_GREEN;
      const vec3 u = U * (cw * 0.36f), v = V * (chh * 0.36f);
      b.quad(cc - u - v, cc + u - v, cc + u + v, cc - u + v, g, d);
    }
    // a light frame round the face
    for (float s : {-1.f, 1.f}) {
      bar(b, pc + d * pt + V * (s * ph * 0.5f) - U * (pw * 0.5f), pc + d * pt + V * (s * ph * 0.5f) + U * (pw * 0.5f), 0.025f, M_RIM_LIGHT, d);
      bar(b, pc + d * pt + U * (s * pw * 0.5f) - V * (ph * 0.5f), pc + d * pt + U * (s * pw * 0.5f) + V * (ph * 0.5f), 0.025f, M_RIM_LIGHT, d);
    }
  }
  if (!b.detail) return;
  whip(b, m0 + F.n * H, F.n, 0.55f, M_NAV_RED);
  whip(b, F.at(0.42f, 0.28f, 0.29f), F.n, 0.7f, M_NAV_WHITE);
  whip(b, F.at(0.42f, -0.28f, 0.29f), F.n, 0.45f, M_NAV_WHITE);
}

void scannerRadome(Builder& b, PartCtx& c) {
  const MountFrame F = mountFrame(c);
  const float R = c.num("radius", 0.55f), neck = c.num("neck", 0.12f);
  const int n = b.detail ? 10 : 6;
  plinth(b, F, R + 0.12f, 0.18f);
  b.drum(F.at(0, 0, 0.18f), F.n, F.a, b.detail ? 8 : 6, {{0.f, R * 0.7f, M_MID_B}, {0.12f, R * 0.66f, M_MID_B}, {0.12f, 0.12f, M_DARK}, {0.12f + neck, 0.12f, M_MID}}, -1, M_DARK, PI / 8);
  // the dome: most of a sphere, faceted, from a waist ring up (its foot tucked into the neck's top)
  const vec3 base = F.at(0, 0, 0.3f + neck);
  std::vector<Builder::St> S;
  const float lo = rad(-40.f);
  const int rings = b.detail ? 6 : 3;
  for (int k = 0; k <= rings; k++) {
    const float phi = lo + (rad(84.f) - lo) * k / rings;
    S.push_back({R * (std::sin(phi) - std::sin(lo)), R * std::cos(phi), k == 2 ? M_DRUM : M_MID});
  }
  b.drum(base, F.n, F.a, n, S, M_DARK, M_MID, PI / n);
  if (!b.detail) return;
  const float tw = R * (0 - std::sin(lo));   // (the waist: the sphere's widest)
  collar(b, base, F.n, F.a, n, tw - 0.04f, tw + 0.04f, R * 0.985f, 0.035f, M_GLOW_AZURE, M_DARK);
  const vec3 top = base + F.n * (R * (std::sin(rad(84.f)) - std::sin(lo)));
  navLight(b, top, F.n, M_NAV_WHITE);
  whip(b, base + F.n * (tw * 0.7f) + F.w * (R * 0.75f), glm::normalize(F.n + F.w * 0.3f), 0.6f, M_NAV_RED);
}

} // namespace

void registerScannerParts() {
  registerMountBuilder("scanner_dish", scannerDish, 1.50f);
  registerMountBuilder("scanner_array", scannerArray, 1.50f);
  registerMountBuilder("scanner_radome", scannerRadome, 1.50f);
}

} // namespace dq::hull
