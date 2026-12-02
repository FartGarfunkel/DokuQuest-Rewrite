// render/mesh_organic_kit.h — internal to the mesher: the low-poly kit the other worlds' plants and their land's decor are
// built from (render/mesh_organic.cpp, render/mesh_decor.cpp, render/mesh_flora.cpp). Each facet is one colour of the
// block's own picture (all four corners sample the same texel), shaded as the land is by the way it faces, so a shape
// reads in flat-lit planes as the low-poly creatures and trees do. Shapes may reach past their cell (a boulder, a rib
// cage); the mesher seats them on a Smooth world's land as it does plants.
#pragma once
#include "render/mesh_ctx.h"
#include <algorithm>
#include <cmath>

namespace dq::okit {

constexpr float TAU_F = 6.2831853f;

// the faces' shading as the land's (land.glsl): top 1, z sides 0.8, x sides 0.6, under 0.5, by how the surface faces
inline float shadeOf(vec3 n) { const vec3 q = n * n; return q.x * 0.6f + q.z * 0.8f + q.y * (n.y > 0 ? 1.f : 0.5f); }

struct Lit { float sk, bl; };

// The picture's colours, darkest to lightest, and its most vivid
struct Palette {
  std::vector<std::pair<float, vec2>> byLum;   // (luminance, the texel's middle in the tile)
  vec2 vivid{0.5f};
  vec2 at(float f) const { if (byLum.empty()) return vec2(0.5f); const size_t i = std::min(byLum.size() - 1, (size_t)std::max(0.f, f * (float)byLum.size())); return byLum[i].second; }
};
inline Palette paletteOf(const MeshCtx& c, int tile) {
  Palette P;
  if (!c.tiles || tile < 0 || tile >= c.tiles->count) return P;
  const int S = c.tiles->size;
  float best = -1;
  for (int j = 0; j < S; j++) for (int i = 0; i < S; i++) {
    const u8* px = c.tiles->px(tile, i, j);
    if (px[3] < 128) continue;
    const vec2 uv((i + 0.5f) / S, (j + 0.5f) / S);
    P.byLum.push_back({0.3f * px[0] + 0.59f * px[1] + 0.11f * px[2], uv});
    const float mx = (float)std::max({px[0], px[1], px[2]}), mn = (float)std::min({px[0], px[1], px[2]});
    const float sat = mx > 0 ? (mx - mn) / mx * (0.4f + mx / 255.f) : 0;
    if (sat > best) { best = sat; P.vivid = uv; }
  }
  std::sort(P.byLum.begin(), P.byLum.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
  return P;
}
// the same, kept per tile (the mesher's workers share it; cleared when the tiles change): a land of grass tufts and rocks
// asks for the same few pictures thousands of times a chunk
const Palette& cachedPalette(const MeshCtx& c, int tile);   // render/mesh_decor.cpp

struct Plant {
  MeshCtx& c; std::vector<ChunkVertex>& d; int tile; Lit L; float y0;
  float swayH = 1.2f;   // how high over the foot the sway reaches its full (a tall plant: its height)
  // a facet in one colour (uv: the texel); sway by height over the plant's foot (0: still)
  void face(const vec3 p[4], vec2 uv, bool sway, float h = -1) {
    if (h < 0) h = swayH;
    MV v[4];
    for (int k = 0; k < 4; k++) {
      const vec3 n = glm::normalize(glm::cross(p[1] - p[0], p[3] - p[0]) + glm::cross(p[2] - p[1], p[0] - p[1]) + vec3(1e-6f));
      const float up = std::clamp((p[k].y - y0) / h, 0.f, 1.f);
      v[3 - k] = {p[k], uv, L.sk, L.bl, shadeOf(-n), sway && up > 0.02f ? (u8)(16 + std::lround(15 * up)) : (u8)0};
    }
    c.quad(d, v, tile, NORMAL_NONE, Mat::NoRelief);
  }
  void tri(vec3 a, vec3 b, vec3 cc, vec2 uv, bool sway) { const vec3 q[4] = {a, b, cc, cc}; face(q, uv, sway); }
  void both(const vec3 p[4], vec2 uv, bool sway) {   // a thin leaf: seen from either side
    face(p, uv, sway);
    const vec3 r[4] = {p[3], p[2], p[1], p[0]};
    face(r, uv, sway);
  }
  // textured leaves (the home world's plants: render/mesh_home_flora.cpp): a leaf, a blade, a petal wears a strip of the
  // plant's own picture (its pixels, root to tip), not one colour of it; texCols: the picture's unbroken runs of solid
  // texels down a column (u, v top, v bottom), the strips a leaf can wear whole
  bool textured = false;
  const std::vector<vec3>* texCols = nullptr;
  vec4 win{-1};   // a solid window of the picture (u0, v0, u1, v1) a round part (a berry, a cap, a bulb) wears; x < 0: none
  void faceUV(const vec3 p[4], const vec2 uv[4], bool sway, float h = -1) {
    if (h < 0) h = swayH;
    MV v[4];
    for (int k = 0; k < 4; k++) {
      const vec3 n = glm::normalize(glm::cross(p[1] - p[0], p[3] - p[0]) + glm::cross(p[2] - p[1], p[0] - p[1]) + vec3(1e-6f));
      const float up = std::clamp((p[k].y - y0) / h, 0.f, 1.f);
      v[3 - k] = {p[k], uv[k], L.sk, L.bl, shadeOf(-n), sway && up > 0.02f ? (u8)(16 + std::lround(15 * up)) : (u8)0};
    }
    c.quad(d, v, tile, NORMAL_NONE, Mat::NoRelief);
  }
  void bothUV(const vec3 p[4], const vec2 uv[4], bool sway) {
    faceUV(p, uv, sway);
    const vec3 r[4] = {p[3], p[2], p[1], p[0]}; const vec2 ru[4] = {uv[3], uv[2], uv[1], uv[0]};
    faceUV(r, ru, sway);
  }
};
// a frame square to axis A (as the column's: x and z round y)
inline void frame(vec3 A, vec3& U, vec3& W) {
  U = glm::cross(A, vec3(0, 0, 1)); if (glm::length(U) < 1e-4f) U = glm::cross(A, vec3(1, 0, 0));
  U = glm::normalize(U); W = glm::cross(U, A);
}
// a prism of n sides along A from base, r wide, h long, closing to a point (tip: how long the point is)
inline void prism(Plant& P, vec3 base, vec3 A, float r, float h, float tip, int n, vec2 side, vec2 side2, vec2 tipUv, bool sway, float rTop = -1) {
  vec3 U, W; frame(A, U, W);
  if (rTop < 0) rTop = r;
  for (int i = 0; i < n; i++) {
    const float a0 = TAU_F * i / n, a1 = TAU_F * (i + 1) / n;
    const vec3 d0 = U * std::cos(a0) + W * std::sin(a0), d1 = U * std::cos(a1) + W * std::sin(a1);
    const vec3 b0 = base + d0 * r, b1 = base + d1 * r, t0 = base + A * h + d0 * rTop, t1 = base + A * h + d1 * rTop;
    const vec3 s[4] = {b0, b1, t1, t0};
    const vec3 apex = base + A * (h + tip);
    const vec3 q[4] = {t0, t1, apex, apex};
    if (P.textured && P.texCols && !P.texCols->empty()) {   // (a stalk wears a strip of its picture up its length)
      const vec3 run = (*P.texCols)[(size_t)(i + (int)(std::fabs(base.x) * 131.f + std::fabs(base.z) * 71.f)) % P.texCols->size()];
      const vec2 us[4] = {{run.x, run.z}, {run.x, run.z}, {run.x, run.y}, {run.x, run.y}}, uq[4] = {{run.x, run.y}, {run.x, run.y}, {run.x, run.y}, {run.x, run.y}};
      P.faceUV(s, us, sway); P.faceUV(q, uq, sway);
      continue;
    }
    P.face(s, (i & 1) ? side2 : side, sway);
    P.face(q, tipUv, sway);
  }
}
// a faceted ball: lat rings, lon around, radii r (x, y, z) about c; uvs by height (low, middle, high)
inline void lumpBall(Plant& P, vec3 c0, vec3 r, int lat, int lon, vec2 lo, vec2 mid, vec2 hi, bool sway, float twist = 0) {
  auto pt = [&](int i, int j) {
    const float th = 3.14159265f * i / lat, ph = TAU_F * j / lon + twist;
    return c0 + vec3(std::sin(th) * std::cos(ph) * r.x, -std::cos(th) * r.y, std::sin(th) * std::sin(ph) * r.z);
  };
  for (int i = 0; i < lat; i++) for (int j = 0; j < lon; j++) {
    const vec3 q[4] = {pt(i, j), pt(i, j + 1), pt(i + 1, j + 1), pt(i + 1, j)};
    if (P.textured && P.win.x >= 0) {   // (it wears its window of the picture round it: a berry its berry, a cap its cap)
      auto uvAt = [&](int ii, int jj) { return vec2(P.win.x + (P.win.z - P.win.x) * (float)(jj % (lon + 1)) / lon, P.win.y + (P.win.w - P.win.y) * (1.f - (float)ii / lat)); };
      const vec2 u[4] = {uvAt(i, j), uvAt(i, j + 1), uvAt(i + 1, j + 1), uvAt(i + 1, j)};
      P.faceUV(q, u, sway);
      continue;
    }
    const float h = (float)i / (lat - 1);
    P.face(q, h < 0.34f ? lo : h < 0.67f ? mid : hi, sway);
  }
}
// a leaf or a blade from foot, out along dir, w wide at its widest, bending up (rise) and over (droop)
inline void leafBlade(Plant& P, vec3 foot, vec3 dir, float len, float w, float rise, vec2 uv, vec2 tipUv, bool sway) {
  const vec3 side = glm::normalize(glm::cross(dir, vec3(0, 1, 0)) + vec3(1e-5f));
  const vec3 m = foot + dir * (len * 0.45f) + vec3(0, rise * 0.6f, 0), tipP = foot + dir * len + vec3(0, rise, 0);
  const vec3 a[4] = {foot - side * (w * 0.4f), foot + side * (w * 0.4f), m + side * w, m - side * w};
  if (P.textured && P.texCols && !P.texCols->empty()) {
    // (a strip of the picture up its length, from its foot at the picture's bottom to its tip at its top, on a column
    // that has something in it, as wide as the leaf is for its length)
    const u32 hh = (u32)(std::fabs(foot.x) * 7919.f + std::fabs(foot.z) * 104729.f + std::fabs(dir.x + dir.z) * 1301.f + len * 977.f);
    const vec3 run = (*P.texCols)[hh % P.texCols->size()];   // (u, v at its top, v at its foot: solid all the way)
    const float uc = run.x, vt = run.y, vb = run.z, vm = vb + (vt - vb) * 0.45f;
    const vec2 ua[4] = {{uc, vb}, {uc, vb}, {uc, vm}, {uc, vm}};
    P.bothUV(a, ua, sway);
    const vec3 b[4] = {m - side * w, m + side * w, tipP, tipP};
    const vec2 ub[4] = {{uc, vm}, {uc, vm}, {uc, vt}, {uc, vt}};
    P.bothUV(b, ub, sway);
    return;
  }
  P.both(a, uv, sway);
  const vec3 b[4] = {m - side * w, m + side * w, tipP, tipP};
  P.both(b, tipUv, sway);
}

// a few numbers from a place (0..1), stable for the same cell
struct PlaceRand {
  u32 h;
  float operator()(int k) const { u32 x = h ^ (0x9E3779B9u * (u32)(k + 1)); x ^= x >> 15; x *= 0x2C1B3C6Du; x ^= x >> 12; x *= 0x297A2D39u; x ^= x >> 15; return (x & 0xFFFFFF) / (float)0x1000000; }
};

// the plant kit's parts (render/mesh_flora.cpp): a leaf of its kind ("blade", "broad", "frond", "lump", "none") from foot
// along dir, len long, w wide; a head of its kind ("flower", "bulb", "glow", "pod", "puff", "cap", "crown", "none") at
// `at` on a stalk pointing along `up`, s its size
void leafPart(Plant& P, const Palette& pal, const std::string& kind, vec3 foot, vec3 dir, float len, float w, PlaceRand R, int salt, bool sway);
void headPart(Plant& P, const Palette& pal, const std::string& kind, vec3 at, vec3 up, float s, PlaceRand R, int salt, bool sway);

// how many of the same block stand in this column under (x, y, z) and over it (a stacked spire, a tall stalk): the piece's
// place in its stack (0 at the foot) and the stack's height
inline void stackOf(const MeshCtx& c, BlockId id, int x, int y, int z, int& below, int& total) {
  below = 0; while (below < 8 && c.at(x, y - below - 1, z) == id) below++;
  int above = 0; while (above < 8 && c.at(x, y + above + 1, z) == id) above++;
  total = below + 1 + above;
}

} // namespace dq::okit
