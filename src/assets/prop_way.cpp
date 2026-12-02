// assets/prop_way.cpp — the waystone (sim/way_net.h), low-poly and painted from the DokuQuest Base pack's own stones, a patch
// of each sized to the part it covers so the texel density stays the pack's. A standing stone two blocks tall, its front
// toward +z (you stand there to touch its holo):
//   waystone        the lower block: a two-step plinth of stone bricks with a chiselled band, the shaft rising from it
//                   (a little narrower as it goes up), a dark blackstone panel let into its front and its back where the
//                   runes are cut
//   waystone_top    the upper block: the shaft's top under a chiselled collar, and on it the address ring, twelve
//                   blocks of stone round an open middle with a notch for each of the twelve glyphs, an amethyst heart
//                   hung in it, a small capstone over it
//   waystone_runes  the runes' light (drawn over the stone by render/waystone_layer.cpp when the stone is one you know): the
//                   five runes down each panel, the twelve glyph notches and the heart, lit azure
//   waystone_item   the whole stone, for the item in a hand or a slot
// Model space as every prop: one block across, the floor at y = -0.5; the two halves are built in the lower block's space
// (y up to 1.5) and the top's moved down one.
#include "assets/prop_parts.h"
#include "assets/prop_lowpoly.h"
#include "assets/tileset.h"
#include <cmath>

namespace dq::prop {

using namespace lpi;

namespace {

struct WayMat {
  int brick, chisel, smooth, dark, crystal;
  explicit WayMat(Kit& K)
      : brick(tilePaint(K, "stone_bricks", FULL, voxRGBA(122, 122, 122))),
        chisel(tilePaint(K, "chiseled_stone_bricks", FULL, voxRGBA(118, 118, 118))),
        smooth(tilePaint(K, "polished_andesite", vec4(2, 2, 14, 14), voxRGBA(132, 134, 133))),
        dark(tilePaint(K, "polished_blackstone", vec4(2, 2, 10, 14), voxRGBA(44, 40, 48))),
        crystal(tilePaint(K, "amethyst_block", vec4(4, 4, 12, 12), voxRGBA(140, 96, 200))) {}
};

constexpr float RING_Y = 1.2f, RING_R = 0.29f, RING_W = 0.07f, RING_D = 0.085f;   // the address ring: its middle, radius, half width, half depth
const vec3 RUNE_GLOW_RGB(130, 214, 255);

// the shaft's half widths at a height (lower block's space): 0.25 x 0.18 at its foot, 0.21 x 0.15 under the collar
vec2 shaftHalf(float y) { const float t = std::clamp((y + 0.28f) / 1.2f, 0.f, 1.f); return vec2(0.25f - 0.04f * t, 0.18f - 0.03f * t); }

// the five runes down a panel: each a few strokes on a 3 x 3 lattice (columns -1..1, rows -1..1)
const int RUNES[5][4][4] = {
  {{0, -1, 0, 1}, {-1, 0, 1, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},     // a cross
  {{-1, -1, 0, 1}, {0, 1, 1, -1}, {-1, 0, 1, 0}, {0, 0, 0, 0}},   // a peak with a bar
  {{-1, 1, -1, -1}, {-1, 0, 1, 1}, {-1, 0, 1, -1}, {0, 0, 0, 0}}, // a staff with two branches
  {{0, -1, 0, 1}, {-1, 1, 1, 1}, {-1, -1, 1, -1}, {0, 0, 0, 0}},  // a pillar between two bars
  {{-1, -1, 1, 1}, {1, -1, -1, 1}, {0, 1, 0, -1}, {0, 0, 0, 0}}}; // a star

void stroke(Kit& K, vec3 a, vec3 b, float w, float d, int paint, vec3 n) {
  const vec3 u = b - a; const float L = glm::length(u);
  if (L < 1e-4f) return;
  const vec3 U = u / L, W = n, V = glm::normalize(glm::cross(W, U));
  K.box((a + b) * 0.5f, U, V, W, vec3(L * 0.5f + w * 0.5f, w * 0.5f, d), 0.f, paint);
}

// the runes cut into a panel's face (n: its way out, z0 its depth from the middle), lit or dark
void runes(Kit& K, float zSign, int paint, float d) {
  const vec3 n(0, 0, zSign);
  for (int r = 0; r < 5; r++) {
    const float cy = 0.78f - r * 0.18f;
    const float z = zSign * (shaftHalf(cy).y + 0.004f);
    for (const auto& s : RUNES[r]) {
      if (s[0] == 0 && s[1] == 0 && s[2] == 0 && s[3] == 0) continue;
      const vec3 a(s[0] * 0.04f * zSign, cy + s[1] * 0.05f, z), b(s[2] * 0.04f * zSign, cy + s[3] * 0.05f, z);
      stroke(K, a, b, 0.011f, d, paint, n);
    }
  }
}

void lower(Kit& K, const WayMat& M, vec3 o, float sc) {
  auto P = [&](vec3 p) { return o + p * sc; };
  upright(K, P(vec3(0, -0.45f, 0)), vec3(0.47f, 0.05f, 0.47f) * sc, 0.02f * sc, M.brick);       // the plinth's lower step
  upright(K, P(vec3(0, -0.36f, 0)), vec3(0.39f, 0.04f, 0.39f) * sc, 0.02f * sc, M.chisel);      // its chiselled band
  upright(K, P(vec3(0, -0.30f, 0)), vec3(0.33f, 0.02f, 0.30f) * sc, 0.01f * sc, M.smooth);      // the shaft's seat
  // the shaft: a squared block narrowing a little as it rises (its section a rectangle: four points at 45 degrees)
  const vec2 h0 = shaftHalf(-0.28f), h1 = shaftHalf(0.92f);
  K.shaft(P(vec3(0, -0.28f, 0)), P(vec3(0, 0.5f, 0)), h0.x * 1.4142f * sc, glm::mix(h0.x, h1.x, 0.65f) * 1.4142f * sc, M.brick, 4, false, false,
          h0.y * 1.4142f * sc, glm::mix(h0.y, h1.y, 0.65f) * 1.4142f * sc, 0.7854f);
  // the rune panels let into its front and back
  for (float zs : {1.f, -1.f}) {
    const float y0 = 0.02f, y1 = 0.5f;
    const float z = zs * (shaftHalf(0.25f).y + 0.002f);
    upright(K, P(vec3(0, (y0 + y1) * 0.5f, z)), vec3(0.11f, (y1 - y0) * 0.5f, 0.006f) * sc, 0.f, M.dark);
  }
  if (sc == 1.f) for (float zs : {1.f, -1.f}) { runes(K, zs, M.dark, 0.004f); }   // (the lower runes' grooves: drawn dark; the item's are too small)
}

void upper(Kit& K, const WayMat& M, vec3 o, float sc) {
  auto P = [&](vec3 p) { return o + p * sc; };
  const vec2 hm = glm::mix(shaftHalf(-0.28f), shaftHalf(0.92f), 0.65f), h1 = shaftHalf(0.92f);
  K.shaft(P(vec3(0, 0.5f, 0)), P(vec3(0, 0.92f, 0)), hm.x * 1.4142f * sc, h1.x * 1.4142f * sc, M.brick, 4, false, false, hm.y * 1.4142f * sc, h1.y * 1.4142f * sc, 0.7854f);
  for (float zs : {1.f, -1.f}) {
    const float y0 = 0.5f, y1 = 0.88f, z = zs * (shaftHalf(0.7f).y + 0.002f);
    upright(K, P(vec3(0, (y0 + y1) * 0.5f, z)), vec3(0.1f, (y1 - y0) * 0.5f, 0.006f) * sc, 0.f, M.dark);
  }
  upright(K, P(vec3(0, 0.95f, 0)), vec3(0.26f, 0.045f, 0.2f) * sc, 0.015f * sc, M.chisel);     // the collar
  // the address ring: twelve stones round an open middle, every other one chiselled, a notch cut in each's face
  for (int i = 0; i < 12; i++) {
    const float a = (i + 0.5f) / 12.f * TAU;
    const vec3 rad(std::sin(a), std::cos(a), 0), tan(std::cos(a), -std::sin(a), 0);
    const vec3 c = vec3(0, RING_Y, 0) + rad * RING_R;
    K.box(P(c), tan, rad, vec3(0, 0, 1), vec3(RING_R * PI / 12.f * 1.04f, RING_W, RING_D) * sc, 0.012f * sc, i % 2 ? M.chisel : M.brick);
    for (float zs : {1.f, -1.f}) upright(K, P(vec3(c.x, c.y, zs * (RING_D + 0.003f))), vec3(0.022f, 0.022f, 0.004f) * sc, 0.f, M.dark);   // its glyph's notch
  }
  // the heart hung in the ring on two fine rods, the capstone
  K.shaft(P(vec3(0, RING_Y + RING_R - RING_W, 0)), P(vec3(0, RING_Y + 0.07f, 0)), 0.012f * sc, 0.012f * sc, M.dark, 4);
  K.shaft(P(vec3(0, RING_Y - RING_R + RING_W, 0)), P(vec3(0, RING_Y - 0.07f, 0)), 0.012f * sc, 0.012f * sc, M.dark, 4);
  K.ball(P(vec3(0, RING_Y, 0)), vec3(0.065f, 0.09f, 0.065f) * sc, M.crystal, 3, 6);
  K.shaft(P(vec3(0, RING_Y + RING_R + RING_W - 0.01f, 0)), P(vec3(0, RING_Y + RING_R + RING_W + 0.07f, 0)), 0.07f * sc, 0.02f * sc, M.chisel, 4, true, true, 0, 0, 0.7854f);
}

}  // namespace

void waystoneP(Kit& K) { const WayMat M(K); lower(K, M, vec3(0), 1.f); }
void waystoneTopP(Kit& K) { const WayMat M(K); upper(K, M, vec3(0, -1, 0), 1.f); }
void waystoneItemP(Kit& K) {   // the whole stone in one block
  const WayMat M(K);
  const float sc = 0.46f; const vec3 o(0, -0.5f + 0.5f * sc, 0);   // (its foot on the floor, its capstone under the cell's top)
  lower(K, M, o, sc); upper(K, M, o, sc);
}
// the gate (render/waystone_layer.cpp draws it round the true portal: sim/way_net.h): the oval the window fills, its rim a
// band of light 2.4 x 3.4 across in its plane (x across, y up from its middle, its face toward +z); and one of the twelve
// rune stones that turn round it, a chiselled block with its glyph's notch lit
void wayGateBandP(Kit& K) {
  const int glow = K.paint(glowP(voxRGBA(190, 240, 255))), soft = K.paint(glowP(voxRGBA(96, 176, 230)));
  const float rx = 1.2f + 0.05f, ry = 1.7f + 0.05f;
  const int N = 40;
  for (int i = 0; i < N; i++) {
    const float a0 = i / (float)N * TAU, a1 = (i + 1) / (float)N * TAU;
    for (int ring = 0; ring < 2; ring++) {
      const float k0 = ring ? 1.0f : 1.035f, k1 = ring ? 1.035f : 1.075f;   // (a bright inner band, a softer one outside it)
      const vec3 p0(std::sin(a0) * rx * k0, std::cos(a0) * ry * k0, 0), p1(std::sin(a1) * rx * k0, std::cos(a1) * ry * k0, 0);
      const vec3 q0(std::sin(a0) * rx * k1, std::cos(a0) * ry * k1, 0), q1(std::sin(a1) * rx * k1, std::cos(a1) * ry * k1, 0);
      for (float z : {0.012f, -0.012f}) K.quad(p0 + vec3(0, 0, z), p1 + vec3(0, 0, z), q1 + vec3(0, 0, z), q0 + vec3(0, 0, z), ring ? glow : soft, vec3(0, 0, z > 0 ? 1.f : -1.f));
    }
  }
}
void wayGateStoneP(Kit& K) {
  const WayMat M(K);
  const int glow = K.paint(glowP(voxRGBA(190, 240, 255)));
  K.box(vec3(0), vec3(1, 0, 0), vec3(0, 1, 0), vec3(0, 0, 1), vec3(0.09f, 0.12f, 0.07f), 0.02f, M.chisel);
  for (float zs : {1.f, -1.f}) upright(K, vec3(0, 0, zs * 0.073f), vec3(0.03f, 0.05f, 0.004f), 0.f, glow);
}

void waystoneRunesP(Kit& K) {
  const int glow = K.paint(glowP(voxRGBA((u8)RUNE_GLOW_RGB.x, (u8)RUNE_GLOW_RGB.y, (u8)RUNE_GLOW_RGB.z)));
  for (float zs : {1.f, -1.f}) runes(K, zs, glow, 0.006f);
  for (int i = 0; i < 12; i++) {
    const float a = (i + 0.5f) / 12.f * TAU;
    const vec3 c = vec3(0, RING_Y, 0) + vec3(std::sin(a), std::cos(a), 0) * RING_R;
    for (float zs : {1.f, -1.f}) upright(K, vec3(c.x, c.y, zs * (RING_D + 0.006f)), vec3(0.016f, 0.016f, 0.004f), 0.f, glow);
  }
  K.ball(vec3(0, RING_Y, 0), vec3(0.072f, 0.098f, 0.072f), glow, 3, 6);
}

} // namespace dq::prop
