// assets/creature_lowpoly_wither.cpp — the wither in the low-poly look (see creature_lowpoly_monsters.h): three skulls (the
// big one in the middle, a smaller one at each end of the shoulders), each rounded over its crown with its jaw narrower
// under its face; a collarbone bar thickening to its middle; a spine of knobbed vertebrae; ribs curving forward round
// it; a tail of vertebrae tapering to a point. Its pieces are cut from the model's own picture, so each is painted
// from it. Its empty voxel lists (the pivots its storm grows from) draw nothing in either look.
#include "assets/creature_lowpoly_monsters.h"
#include <cmath>
#include <algorithm>

namespace dq::lpc::mon {
namespace {

void skull(Part& P) {
  const vec3 h = half(P);
  Loft L = sm::loftOf(2, {{0, 0.97f, 0.97f, 0, 0, 1, 0.84f}, {0.15f, 1, 1, 0, 0, 1, 0.84f}, {0.8f, 1, 1, 0, 0, 1, 0.92f}, {1, 0.86f, 0.9f}}, h.x * 0.36f, h.y * 0.36f);
  L.dome[1] = h.z * 0.25f;
  P.loft(L);
}
// vertebrae down a bone: knobs and waists by turns, n of them, narrowing toward `tipEnd` (0 or 1: that end of the axis;
// -1 none)
void vertebrae(Part& P, int axis, int n, int tipEnd) {
  const vec3 h = half(P);
  const int u = axis == 0 ? 2 : 0, v = axis == 1 ? 2 : 1;
  std::vector<Key> K;
  for (int i = 0; i <= 2 * n; i++) {
    const float t = i / (2.f * n), taper = tipEnd < 0 ? 1 : 1 - 0.65f * (tipEnd ? t : 1 - t);
    const float k = (i & 1 ? 1.0f : 0.72f) * taper;
    K.push_back({t, k, k});
  }
  Loft L = sm::loftOf(axis, K, h[u] * 0.42f, h[v] * 0.42f);
  L.dome[0] = L.dome[1] = 0.25f;
  P.loft(L);
}
// a rib across the spine, curving forward (-z) round it at both ends, thinner there
void rib(Part& P) {
  const vec3 h = half(P);
  std::vector<Key> K;
  for (int i = 0; i <= 6; i++) {
    const float t = i / 6.f, s = 2 * t - 1, w = 1 - 0.3f * s * s;
    K.push_back({t, w, w, -1.8f * s * s + 0.5f, 0});   // (axis x: u is z)
  }
  P.loft(sm::loftOf(0, K, h.z * 0.4f, h.y * 0.4f));
}

void shapeWither(Build& B) {
  for (const char* n : {"head", "headR", "headL", "center_head", "right_head", "left_head"}) if (Part* P = B.part(n)) skull(*P);
  if (Part* P = B.part("shoulders")) {   // the collarbone: thick in the middle, rounded to its ends
    const vec3 h = half(*P);
    Loft L = sm::loftOf(0, {{0, 0.7f, 0.75f}, {0.12f, 0.95f, 0.95f}, {0.5f, 1.08f, 1.1f}, {0.88f, 0.95f, 0.95f}, {1, 0.7f, 0.75f}}, h.z * 0.4f, h.y * 0.4f);
    L.dome[0] = L.dome[1] = 0.4f;
    P->loft(L);
  }
  if (Part* P = B.part("ribcage")) vertebrae(*P, 1, 4, -1);
  for (const char* n : {"ribcage#1", "ribcage#2", "ribcage#3"}) if (Part* P = B.part(n)) rib(*P);
  if (Part* P = B.part("tail")) vertebrae(*P, 1, 3, std::fabs(P->mn.y) > std::fabs(P->mx.y) ? 0 : 1);
}

} // namespace

void witherSpecies(std::vector<Species>& out) {
  out.push_back(sm::on("wither", "wither", 1490, shapeWither));
}

} // namespace dq::lpc::mon
