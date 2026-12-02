// assets/ship_parts/lights.cpp — the light family (mounts on any face: roof, belly, flanks): the ship's own lights, glowing
// unlit (assets/ship_parts/mounts.h for their place).
//   light_nav     a navigation light: red to port, green to starboard, white on the middle line (colour "auto"), in a
//                 housing: a guarded dome, a raked wedge pod, or a lamp on a stalk. params: at, housing ("dome", "wedge",
//                 "stalk"), colour ("auto", "red", "green", "white", "amber", "azure")
//   light_flood   a floodlight on a yoke: landed its lamp turns out to light the ground (or the face's way), in flight it
//                 folds flat (a moving part). params: at, look [along, across (a flank: up), out] (where it shines,
//                 landed), size (the lamp's half width)
//   light_strip   a running light along the ship: lit segments in a dark channel, capped. params: at, len (its half
//                 length), colour, segments
#include "assets/ship_parts/mounts.h"

namespace dq::hull {
namespace {

int colourOf(const PartCtx& c, const MountFrame& F, const char* def) {
  const std::string k = c.p.value("colour", std::string(def));
  if (k == "red") return M_NAV_RED;
  if (k == "green") return M_NAV_GREEN;
  if (k == "white") return M_NAV_WHITE;
  if (k == "amber") return M_GLOW_AMBER;
  if (k == "azure") return M_GLOW_AZURE;
  if (k == "screen") return M_GLOW_SCREEN;
  // auto: by the side it's on
  const float x = F.o.x;
  return x < -0.3f ? M_NAV_RED : x > 0.3f ? M_NAV_GREEN : M_NAV_WHITE;
}

void lightNav(Builder& b, PartCtx& c) {
  const MountFrame F = mountFrame(c);
  const std::string h = c.p.value("housing", std::string("dome"));
  const int g = colourOf(c, F, "auto");
  if (h == "stalk") {
    plinth(b, F, 0.16f, 0.06f, 0.12f, 6);
    b.drum(F.at(0, 0, 0.06f), F.n, F.a, 6, {{0.f, 0.05f, M_MID}, {0.34f, 0.04f, M_MID}, {0.34f, 0.09f, M_RIM_MID}, {0.4f, 0.09f, M_RIM_MID}}, -1, M_DARK, 0.f);
    b.drum(F.at(0, 0, 0.4f), F.n, F.a, 8, {{0.f, 0.08f, g}, {0.1f, 0.08f, g}, {0.16f, 0.04f, g}}, -1, g, PI / 8);
    if (b.detail) collar(b, F.at(0, 0, 0.4f), F.n, F.a, 8, 0.06f, 0.08f, 0.08f, 0.015f, M_DARK);
  } else if (h == "wedge") {
    // a pod raked back along the ship, its lens across its blunt aft face and a strip down its side
    const float L = 0.5f, H = 0.16f, W = 0.13f;
    std::vector<vec3> A, B;
    for (float s : {-1.f, 1.f}) {
      std::vector<vec3>& P = s < 0 ? A : B;
      P = {F.at(-L, s * W, -0.08f), F.at(L * 0.5f, s * W, -0.08f), F.at(L * 0.5f, s * W, H), F.at(-L * 0.2f, s * W, H)};
    }
    b.cbox(F.at(-0.04f, 0, -0.04f), F.w, F.n, F.a, vec3(W + 0.05f, 0.05f, L * 0.75f + 0.06f), 0.03f, M_DARK, M_RIM_MID, true);   // (its foot)
    b.poly(A, M_MID_B, -F.w); b.poly(B, M_MID_B, F.w);
    b.bands(A, B, M_MID, (A[0] + B[2]) * 0.5f, true);
    if (b.detail) b.cell(F.at(-L * 0.15f, -W + 0.03f, H + 0.01f), F.at(-L * 0.15f, W - 0.03f, H + 0.01f), F.at(L * 0.45f, W - 0.03f, H + 0.01f), F.at(L * 0.45f, -W + 0.03f, H + 0.01f), M_PLATE_C);
    b.quad(F.at(L * 0.5f + 0.01f, -W + 0.03f, 0.f), F.at(L * 0.5f + 0.01f, W - 0.03f, 0.f), F.at(L * 0.5f + 0.01f, W - 0.03f, H - 0.03f), F.at(L * 0.5f + 0.01f, -W + 0.03f, H - 0.03f), g, F.a);
    for (float s : {-1.f, 1.f}) b.quad(F.at(-L * 0.1f, s * (W + 0.01f), 0.02f), F.at(L * 0.45f, s * (W + 0.01f), 0.02f), F.at(L * 0.45f, s * (W + 0.01f), 0.07f), F.at(-L * 0.1f, s * (W + 0.01f), 0.07f), g, F.w * s);
  } else {
    // a low dome in a guard: an octagonal foot, the lens, three guard bars over it
    plinth(b, F, 0.2f, 0.07f, 0.12f, 8);
    b.drum(F.at(0, 0, 0.07f), F.n, F.a, 8, {{0.f, 0.13f, g}, {0.07f, 0.12f, g}, {0.13f, 0.07f, g}}, -1, g, PI / 8);
    if (b.detail) for (int k = 0; k < 3; k++) {
      const float t = TAU * k / 6.f;
      const vec3 d = F.a * std::cos(t) + F.w * std::sin(t);
      bar(b, F.at(0, 0, 0.07f) + d * 0.17f, F.at(0, 0, 0.21f), 0.018f, M_RIM_MID, F.n);
      bar(b, F.at(0, 0, 0.07f) - d * 0.17f, F.at(0, 0, 0.21f), 0.018f, M_RIM_MID, F.n);
    }
  }
}

void lightFlood(Builder& b, PartCtx& c) {
  const MountFrame F = mountFrame(c);
  const float hs = c.num("size", 0.17f);
  auto lk = c.nums("look");
  if (lk.size() < 3) {   // (a flank's: out and down; a belly's: down and forward; a roof's: out over its side and down)
    const float out = F.o.x < -0.2f ? -1.f : F.o.x > 0.2f ? 1.f : 0.f;
    lk = F.flank ? std::vector<float>{0.f, -0.6f, 1.f} : F.n.y < 0 ? std::vector<float>{-0.6f, 0.f, 1.f} : out != 0.f ? std::vector<float>{0.f, out, -0.4f} : std::vector<float>{-1.f, 0.f, 0.3f};
  }
  const vec3 L = glm::normalize(F.a * lk[0] + (F.flank ? F.up : F.w) * lk[1] + F.n * lk[2]);
  // its stowing: turned about a level pin till it lies flat (its lens along the face), and sunk into its cradle
  vec3 t = L - F.n * glm::dot(L, F.n);
  if (glm::dot(t, t) < 1e-4f) t = -F.a;
  t = glm::normalize(t);
  const vec3 k = glm::normalize(glm::cross(L, t));
  const float fold = std::acos(std::clamp(glm::dot(L, t), -1.f, 1.f));
  const vec3 H = F.at(0, 0, 0.24f);
  // the base and the yoke's arms either side of the hinge
  platedBox(b, F.at(0, 0, 0.04f), k, F.n, glm::cross(F.n, k), vec3(hs + 0.12f, 0.08f, 0.16f), 0.04f, M_DARK, {}, 0);
  for (float s : {-1.f, 1.f}) {
    b.cbox(H * 0.5f + F.at(0, 0, 0.06f) * 0.5f + k * (s * (hs + 0.06f)), k, glm::cross(F.n, k), F.n, vec3(0.035f, 0.07f, 0.11f), 0.015f, M_MID_B, M_MID_B, true);
    b.drum(H + k * (s * (hs + 0.03f)), k * s, F.n, 6, {{0.f, 0.05f, M_DARK}, {0.07f, 0.05f, M_RIM_MID}}, -1, M_RIM_MID, 0.f);
  }
  // the lamp (its own moving part: landed shining along L, in flight folded flat)
  const bool moving = b.detail && fold > 0.05f;
  const u8 keep = b.part;
  if (moving) {
    Mover mv; mv.name = "flood"; mv.pivot = H; mv.axis = k; mv.angle = fold; mv.stow = -F.n * 0.3f; mv.t0 = 0.35f; mv.t1 = 0.9f;
    b.part = c.mover(mv);
  }
  const vec3 V = glm::normalize(glm::cross(k, L)), U = k;   // (the lamp's up and across, its lens facing L)
  const vec3 lc = H + L * 0.16f;   // (hinged at its back)
  b.cbox(lc, U, V, L, vec3(hs, hs * 0.7f, 0.12f), 0.04f, M_MID_B, M_DARK, true);
  if (b.detail) {
    b.cbox(lc + L * 0.13f, U, V, L, vec3(hs + 0.025f, hs * 0.7f + 0.025f, 0.025f), 0.02f, M_RIM_LIGHT, M_RIM_LIGHT, true);   // (the bezel)
    const vec3 f = lc + L * 0.157f;
    b.quad(f - U * (hs - 0.03f) - V * (hs * 0.7f - 0.03f), f + U * (hs - 0.03f) - V * (hs * 0.7f - 0.03f), f + U * (hs - 0.03f) + V * (hs * 0.7f - 0.03f), f - U * (hs - 0.03f) + V * (hs * 0.7f - 0.03f), M_NAV_WHITE, L);
    bar(b, f + L * 0.015f - U * hs, f + L * 0.015f + U * hs, 0.012f, M_DARK, L);   // (a guard bar across the lens)
    for (int i = -1; i <= 1; i++) b.cbox(lc - L * 0.13f + U * (i * hs * 0.55f), U, V, L, vec3(0.015f, hs * 0.65f, 0.04f), 0.005f, M_DARK, M_DARK, true);   // (fins behind)
  }
  b.part = keep;
}

void lightStrip(Builder& b, PartCtx& c) {
  const MountFrame F = mountFrame(c);
  const float hl = c.num("len", 1.5f);
  const int g = colourOf(c, F, "amber"), segs = std::clamp((int)c.num("segments", 5.f), 1, 16);
  // the channel: a dark bar along the ship on standoffs clear of the plates, lit segments in its top, light caps
  const float y = 0.12f;
  b.cbox(F.at(0, 0, y), F.w, F.n, F.a, vec3(0.08f, 0.06f, hl), 0.025f, M_DARK, M_RIM_MID, true);
  for (float t : {-0.7f, 0.f, 0.7f}) b.cbox(F.at(t * hl, 0, y * 0.5f - 0.1f), F.w, F.a, F.n, vec3(0.05f, 0.06f, y * 0.5f + 0.06f), 0.015f, M_MID_B, M_MID_B, true);
  const float gap = 0.06f, sl = (2 * hl - 0.16f - gap * (segs - 1)) / segs;
  for (int i = 0; i < segs; i++) {
    const float a0 = -hl + 0.08f + i * (sl + gap), a1 = a0 + sl;
    b.quad(F.at(a0, -0.045f, y + 0.062f), F.at(a1, -0.045f, y + 0.062f), F.at(a1, 0.045f, y + 0.062f), F.at(a0, 0.045f, y + 0.062f), g, F.n);
    if (b.detail) for (float s : {-1.f, 1.f}) b.quad(F.at(a0, s * 0.082f, y - 0.01f), F.at(a1, s * 0.082f, y - 0.01f), F.at(a1, s * 0.082f, y + 0.03f), F.at(a0, s * 0.082f, y + 0.03f), g, F.w * s);
  }
  if (b.detail) for (float s : {-1.f, 1.f}) b.cbox(F.at(s * (hl + 0.03f), 0, y + 0.01f), F.w, F.n, F.a, vec3(0.1f, 0.075f, 0.05f), 0.02f, M_RIM_LIGHT, M_RIM_LIGHT, true);
}

} // namespace

void registerLightParts() {
  registerMountBuilder("light_nav", lightNav, 1.0f);
  registerMountBuilder("light_flood", lightFlood, 1.40f);
  registerMountBuilder("light_strip", lightStrip, 1.40f);
}

} // namespace dq::hull
