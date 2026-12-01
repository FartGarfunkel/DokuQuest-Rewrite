// render/mesh_organic.cpp — round shapes for what grows (render/mesh_organic.h)
#include "render/mesh_organic.h"
#include "common/noise.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace dq {
namespace {

constexpr float TAU_F = 6.2831853f;

// the faces' shading as the land's (land.glsl): top 1, z sides 0.8, x sides 0.6, under 0.5, by how the surface faces
float shadeOf(vec3 n) { const vec3 q = n * n; return q.x * 0.6f + q.z * 0.8f + q.y * (n.y > 0 ? 1.f : 0.5f); }

struct Lit { float sk, bl; };

void quad(MeshCtx& c, std::vector<ChunkVertex>& d, const vec3 p[4], const vec2 uv[4], const vec3 n[4], int tile, Lit L) {
  // (the shapes below list their corners turning the other way from outside: given here reversed, so they face out)
  MV v[4];
  for (int k = 0; k < 4; k++) v[3 - k] = {p[k], uv[k], L.sk, L.bl, shadeOf(n[k]), 0};
  c.quad(d, v, tile, NORMAL_NONE, Mat::NoRelief);
}

// a ribbed column from y0 to y1 about (cx, cz): 16 strips round, every other one a rib a little out; the picture wraps
// twice round it. cap: a low dome over its top
void column(MeshCtx& c, std::vector<ChunkVertex>& d, vec3 o, float y0, float y1, float rib, float groove, int side, int top, bool cap, Lit L) {
  constexpr int N = 16;
  auto R = [&](int i) { return (i & 1) ? groove : rib; };
  for (int i = 0; i < N; i++) {
    const float a0 = TAU_F * i / N, a1 = TAU_F * (i + 1) / N;
    const vec3 d0(std::cos(a0), 0, std::sin(a0)), d1(std::cos(a1), 0, std::sin(a1));
    const vec3 p[4] = {o + vec3(0, y0, 0) + d0 * R(i), o + vec3(0, y0, 0) + d1 * R(i + 1), o + vec3(0, y1, 0) + d1 * R(i + 1), o + vec3(0, y1, 0) + d0 * R(i)};
    const float u0 = (float)(i % 8) / 8, u1 = (float)(i % 8 + 1) / 8;
    const vec2 uv[4] = {{u0, 1 - y0 + std::floor(y0)}, {u1, 1 - y0 + std::floor(y0)}, {u1, 1 - (y1 - std::floor(y0))}, {u0, 1 - (y1 - std::floor(y0))}};
    const vec3 n[4] = {d0, d1, d1, d0};
    quad(c, d, p, uv, n, side, L);
  }
  if (!cap) return;
  // the dome: two rings in to a point, the top picture laid over it from above
  const float h = 0.16f;
  for (int i = 0; i < N; i++) {
    const float a0 = TAU_F * i / N, a1 = TAU_F * (i + 1) / N;
    const vec3 d0(std::cos(a0), 0, std::sin(a0)), d1(std::cos(a1), 0, std::sin(a1));
    const float r0 = R(i), r1 = R(i + 1);
    const vec3 q0 = o + vec3(0, y1, 0) + d0 * r0, q1 = o + vec3(0, y1, 0) + d1 * r1;
    const vec3 m0 = o + vec3(0, y1 + h * 0.7f, 0) + d0 * (r0 * 0.6f), m1 = o + vec3(0, y1 + h * 0.7f, 0) + d1 * (r1 * 0.6f);
    const vec3 tip = o + vec3(0, y1 + h, 0);
    auto UV = [&](vec3 p) { return vec2(0.5f + (p.x - o.x), 0.5f + (p.z - o.z)); };
    { const vec3 p[4] = {q0, q1, m1, m0}; const vec2 uv[4] = {UV(q0), UV(q1), UV(m1), UV(m0)}; const vec3 n[4] = {glm::normalize(d0 + vec3(0, 1.2f, 0)), glm::normalize(d1 + vec3(0, 1.2f, 0)), glm::normalize(d1 * 0.4f + vec3(0, 1, 0)), glm::normalize(d0 * 0.4f + vec3(0, 1, 0))}; quad(c, d, p, uv, n, top, L); }
    { const vec3 p[4] = {m0, m1, tip, tip}; const vec2 uv[4] = {UV(m0), UV(m1), UV(tip), UV(tip)}; const vec3 n[4] = {vec3(0, 1, 0), vec3(0, 1, 0), vec3(0, 1, 0), vec3(0, 1, 0)}; quad(c, d, p, uv, n, top, L); }
  }
}

// a ball: lat x lon quads, radius rx (x and z) and ry (up), ribbed by `ribs` grooves; its foot at o (resting on the cell's
// floor); the side picture round it, the top picture over its poles
void ball(MeshCtx& c, std::vector<ChunkVertex>& d, vec3 o, float rx, float ry, int ribs, float depth, int side, int top, Lit L) {
  constexpr int LAT = 7, LON = 24;
  auto P = [&](int i, int j, vec3& n) {
    const float th = 3.14159265f * i / LAT, ph = TAU_F * j / LON;
    const float k = 1.f - depth * (0.5f - 0.5f * std::cos(ph * ribs));   // (a groove between ribs)
    const vec3 s(std::sin(th) * std::cos(ph), -std::cos(th), std::sin(th) * std::sin(ph));
    n = glm::normalize(vec3(s.x / rx, s.y / ry, s.z / rx));
    return o + vec3(0, ry, 0) + vec3(s.x * rx * k, s.y * ry, s.z * rx * k);
  };
  for (int i = 0; i < LAT; i++) for (int j = 0; j < LON; j++) {
    vec3 n[4]; const vec3 p[4] = {P(i, j, n[0]), P(i, j + 1, n[1]), P(i + 1, j + 1, n[2]), P(i + 1, j, n[3])};
    const bool pole = i == 0 || i == LAT - 1;
    const float u0 = (float)(j % 6) / 6, u1 = (float)(j % 6 + 1) / 6, v0 = 1 - (float)i / LAT, v1 = 1 - (float)(i + 1) / LAT;
    vec2 uv[4] = {{u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}};
    if (pole) for (int k = 0; k < 4; k++) uv[k] = vec2(0.5f + (p[k].x - o.x) / (2 * rx), 0.5f + (p[k].z - o.z) / (2 * rx));
    quad(c, d, p, uv, n, pole ? top : side, L);
  }
}

// ---- the other worlds' plants (blocks.json "organicShape"): low-poly, each facet one colour of the plant's own picture ----
// The picture's colours, darkest to lightest, and its most vivid: a facet samples one texel (all four corners the same
// spot), so the shape reads in flat-lit planes as the low-poly creatures and trees do
struct Palette {
  std::vector<std::pair<float, vec2>> byLum;   // (luminance, the texel's middle in the tile)
  vec2 vivid{0.5f};
  vec2 at(float f) const { if (byLum.empty()) return vec2(0.5f); const size_t i = std::min(byLum.size() - 1, (size_t)std::max(0.f, f * (float)byLum.size())); return byLum[i].second; }
};
Palette paletteOf(const MeshCtx& c, int tile) {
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

struct Plant {
  MeshCtx& c; std::vector<ChunkVertex>& d; int tile; Lit L; float y0;
  // a facet in one colour (uv: the texel); sway by height over the plant's foot (0: still)
  void face(const vec3 p[4], vec2 uv, bool sway, float h = 1.2f) {
    MV v[4];
    for (int k = 0; k < 4; k++) {
      const vec3 n = glm::normalize(glm::cross(p[1] - p[0], p[3] - p[0]) + glm::cross(p[2] - p[1], p[0] - p[1]) + vec3(1e-6f));
      const float up = std::clamp((p[k].y - y0) / h, 0.f, 1.f);
      v[3 - k] = {p[k], uv, L.sk, L.bl, shadeOf(-n), sway && up > 0.02f ? (u8)(16 + std::lround(15 * up)) : (u8)0};
    }
    c.quad(d, v, tile, NORMAL_NONE, Mat::NoRelief);
  }
  void both(const vec3 p[4], vec2 uv, bool sway) {   // a thin leaf: seen from either side
    face(p, uv, sway);
    const vec3 r[4] = {p[3], p[2], p[1], p[0]};
    face(r, uv, sway);
  }
};
// a frame square to axis A (as the column's: x and z round y)
void frame(vec3 A, vec3& U, vec3& W) {
  U = glm::cross(A, vec3(0, 0, 1)); if (glm::length(U) < 1e-4f) U = glm::cross(A, vec3(1, 0, 0));
  U = glm::normalize(U); W = glm::cross(U, A);
}
// a prism of n sides along A from base, r wide, h long, closing to a point (tip: how long the point is)
void prism(Plant& P, vec3 base, vec3 A, float r, float h, float tip, int n, vec2 side, vec2 side2, vec2 tipUv, bool sway, float rTop = -1) {
  vec3 U, W; frame(A, U, W);
  if (rTop < 0) rTop = r;
  for (int i = 0; i < n; i++) {
    const float a0 = TAU_F * i / n, a1 = TAU_F * (i + 1) / n;
    const vec3 d0 = U * std::cos(a0) + W * std::sin(a0), d1 = U * std::cos(a1) + W * std::sin(a1);
    const vec3 b0 = base + d0 * r, b1 = base + d1 * r, t0 = base + A * h + d0 * rTop, t1 = base + A * h + d1 * rTop;
    const vec3 s[4] = {b0, b1, t1, t0}; P.face(s, (i & 1) ? side2 : side, sway);
    const vec3 apex = base + A * (h + tip);
    const vec3 q[4] = {t0, t1, apex, apex}; P.face(q, tipUv, sway);
  }
}
// a faceted ball: lat rings, lon around, radii r (x, y, z) about c; uvs by height (low, middle, high)
void lumpBall(Plant& P, vec3 c0, vec3 r, int lat, int lon, vec2 lo, vec2 mid, vec2 hi, bool sway, float twist = 0) {
  auto pt = [&](int i, int j) {
    const float th = 3.14159265f * i / lat, ph = TAU_F * j / lon + twist;
    return c0 + vec3(std::sin(th) * std::cos(ph) * r.x, -std::cos(th) * r.y, std::sin(th) * std::sin(ph) * r.z);
  };
  for (int i = 0; i < lat; i++) for (int j = 0; j < lon; j++) {
    const vec3 q[4] = {pt(i, j), pt(i, j + 1), pt(i + 1, j + 1), pt(i + 1, j)};
    const float h = (float)i / (lat - 1);
    P.face(q, h < 0.34f ? lo : h < 0.67f ? mid : hi, sway);
  }
}
// a leaf or a blade from foot, out along dir, w wide at its widest, bending up (rise) and over (droop)
void leafBlade(Plant& P, vec3 foot, vec3 dir, float len, float w, float rise, vec2 uv, vec2 tipUv, bool sway) {
  const vec3 side = glm::normalize(glm::cross(dir, vec3(0, 1, 0)) + vec3(1e-5f));
  const vec3 m = foot + dir * (len * 0.45f) + vec3(0, rise * 0.6f, 0), tipP = foot + dir * len + vec3(0, rise, 0);
  const vec3 a[4] = {foot - side * (w * 0.4f), foot + side * (w * 0.4f), m + side * w, m - side * w};
  P.both(a, uv, sway);
  const vec3 b[4] = {m - side * w, m + side * w, tipP, tipP};
  P.both(b, tipUv, sway);
}

// the plant at (x, y, z) by its shape's name; false: not one of these
bool emitPlantShape(MeshCtx& c, std::vector<ChunkVertex>& d, const BlockDef& b, int x, int y, int z, Lit L) {
  const std::string shape = b.str("organicShape");
  if (shape.empty()) return false;
  const int tile = b.faces[0];
  const Palette pal = paletteOf(c, tile);
  Plant P{c, d, tile, L, (float)y};
  const u32 h = hash32(x, y, z, 0x0A6A);
  auto rnd = [&](int k) { return ((h >> (k * 3)) & 255) / 255.f; };   // (a few numbers from the place)
  const vec3 o(x + 0.5f, (float)y, z + 0.5f);
  const float turn = rnd(0) * TAU_F;
  if (shape == "crystal") {   // shards of crystal leaning out from one foot, six-sided, pointed
    const int n = 4 + (int)(rnd(1) * 3);
    for (int k = 0; k < n; k++) {
      const float a = turn + TAU_F * k / n + rnd(k + 2) * 0.6f, lean = k == 0 ? 0.08f : 0.3f + 0.35f * rnd(k + 3);
      const vec3 A = glm::normalize(vec3(std::cos(a) * lean, 1, std::sin(a) * lean));
      const float len = (k == 0 ? 0.62f : 0.28f + 0.3f * rnd(k + 4)), r = k == 0 ? 0.11f : 0.06f + 0.04f * rnd(k + 5);
      const vec3 base = o + vec3(std::cos(a), 0, std::sin(a)) * (k == 0 ? 0.f : 0.08f) + vec3(0, -0.05f, 0);
      prism(P, base, A, r, len, r * 1.8f, 6, pal.at(0.55f), pal.at(0.78f), pal.at(0.97f), false, r * 0.9f);
    }
    return true;
  }
  if (shape == "reeds") {   // tall stalks, a seed head on each, swaying
    const int n = 5 + (int)(rnd(1) * 3);
    for (int k = 0; k < n; k++) {
      const float a = turn + TAU_F * k / n, rr = 0.06f + 0.2f * rnd(k + 2);
      const vec3 base = o + vec3(std::cos(a) * rr, 0, std::sin(a) * rr);
      const float len = 0.75f + 0.55f * rnd(k + 3);
      const vec3 A = glm::normalize(vec3(std::cos(a) * 0.08f, 1, std::sin(a) * 0.08f));
      prism(P, base, A, 0.025f, len, 0.0f, 4, pal.at(0.35f), pal.at(0.5f), pal.at(0.5f), true, 0.018f);
      prism(P, base + A * len, A, 0.04f, 0.16f, 0.05f, 4, pal.at(0.85f), pal.at(0.7f), pal.at(0.95f), true, 0.035f);
      leafBlade(P, base + A * (len * 0.3f), glm::normalize(vec3(std::cos(a + 1.2f), 0.4f, std::sin(a + 1.2f))), 0.32f, 0.05f, 0.18f, pal.at(0.3f), pal.at(0.45f), true);
    }
    return true;
  }
  if (shape == "bulb" || shape == "root") {   // a squat bulb in a ring of leaves (a root: smaller, its leaves spiky, its top aglow)
    const bool root = shape == "root";
    const float rb = root ? 0.2f : 0.27f;
    lumpBall(P, o + vec3(0, rb * 0.8f - 0.04f, 0), vec3(rb, rb * 0.85f, rb), 5, 8, pal.at(0.25f), pal.at(root ? 0.3f : 0.6f), root ? pal.vivid : pal.at(0.8f), false, turn);
    const int n = root ? 4 : 6;
    for (int k = 0; k < n; k++) {
      const float a = turn + TAU_F * (k + 0.5f) / n;
      const vec3 dir = glm::normalize(vec3(std::cos(a), root ? 1.6f : 0.25f, std::sin(a)));
      leafBlade(P, o + vec3(std::cos(a), 0, std::sin(a)) * (rb * 0.6f) + vec3(0, 0.05f, 0), dir, root ? 0.5f : 0.42f, root ? 0.05f : 0.09f, root ? 0.1f : 0.12f,
                pal.at(root ? 0.12f : 0.2f), pal.at(root ? 0.22f : 0.35f), true);
    }
    return true;
  }
  if (shape == "tuft") {   // a tuft of soft blades, a puff of down at the tips
    const int n = 7 + (int)(rnd(1) * 3);
    for (int k = 0; k < n; k++) {
      const float a = turn + TAU_F * k / n + rnd(k + 2) * 0.4f;
      const vec3 dir = glm::normalize(vec3(std::cos(a), 1.4f + rnd(k + 3), std::sin(a)));
      const float len = 0.35f + 0.3f * rnd(k + 4);
      leafBlade(P, o + vec3(std::cos(a), 0, std::sin(a)) * 0.05f, dir, len, 0.045f, 0.05f, pal.at(0.4f), pal.at(0.7f), true);
      if (k % 2 == 0) lumpBall(P, o + vec3(std::cos(a), 0, std::sin(a)) * 0.05f + dir * len + vec3(0, 0.06f, 0), vec3(0.055f), 3, 5, pal.at(0.85f), pal.at(0.95f), pal.at(1.f), true);
    }
    return true;
  }
  if (shape == "bladder") {   // hanging from the rock over it: a stalk, a swollen sac with ribs of colour
    const vec3 top = o + vec3(0, 1, 0);
    prism(P, top, vec3(0, -1, 0), 0.035f, 0.22f, 0, 5, pal.at(0.2f), pal.at(0.3f), pal.at(0.3f), false);
    lumpBall(P, o + vec3(0, 0.43f, 0), vec3(0.3f, 0.33f, 0.3f), 6, 9, pal.at(0.35f), pal.vivid, pal.at(0.85f), false, turn);
    return true;
  }
  if (shape == "cap") {   // a mushroom: a stalk, a domed cap with a flat gill side, and a small one beside it
    for (int k = 0; k < 2; k++) {
      const float s = k == 0 ? 1.f : 0.55f, a = turn + 2.1f;
      const vec3 base = k == 0 ? o : o + vec3(std::cos(a), 0, std::sin(a)) * 0.28f;
      prism(P, base, vec3(0, 1, 0), 0.07f * s, 0.42f * s, 0, 6, pal.at(0.25f), pal.at(0.35f), pal.at(0.35f), false, 0.055f * s);
      const vec3 cc = base + vec3(0, 0.42f * s, 0);
      // the dome: three rings up to the crown; under it the gills, a flat ring in a darker colour
      const int N = 8; const float R = 0.32f * s;
      for (int i = 0; i < N; i++) {
        const float a0 = TAU_F * i / N + turn, a1 = TAU_F * (i + 1) / N + turn;
        auto ring = [&](float a, float rr, float yy) { return cc + vec3(std::cos(a) * rr, yy, std::sin(a) * rr); };
        const vec3 r0[4] = {ring(a0, R, 0), ring(a1, R, 0), ring(a1, R * 0.8f, 0.12f * s), ring(a0, R * 0.8f, 0.12f * s)}; P.face(r0, pal.vivid, false);
        const vec3 r1[4] = {ring(a0, R * 0.8f, 0.12f * s), ring(a1, R * 0.8f, 0.12f * s), ring(a1, R * 0.4f, 0.2f * s), ring(a0, R * 0.4f, 0.2f * s)}; P.face(r1, pal.at(0.85f), false);
        const vec3 r2[4] = {ring(a0, R * 0.4f, 0.2f * s), ring(a1, R * 0.4f, 0.2f * s), cc + vec3(0, 0.23f * s, 0), cc + vec3(0, 0.23f * s, 0)}; P.face(r2, pal.at(0.97f), false);
        const vec3 g[4] = {ring(a1, R, 0), ring(a0, R, 0), cc, cc}; P.face(g, pal.at(0.2f), false);
      }
    }
    return true;
  }
  return false;
}

} // namespace

bool organicShapeKnown(const std::string& s) {
  static const char* K[] = {"crystal", "reeds", "bulb", "root", "tuft", "bladder", "cap"};
  for (const char* k : K) if (s == k) return true;
  return false;
}

bool emitOrganic(MeshCtx& c, std::vector<ChunkVertex>& d, BlockId id, int x, int y, int z) {
  if (!id || !c.R.tOrganic[id]) return false;
  const BlockDef& b = c.R.block(id);
  if (b.has("organicShape")) return emitPlantShape(c, d, b, x, y, z, Lit{(float)c.skyAt(x, y, z), (float)c.blAt(x, y, z)});
  const int side = b.faces[0], top = b.faces[2] >= 0 ? b.faces[2] : b.faces[0];
  const Lit L{(float)c.skyAt(x, y, z), (float)c.blAt(x, y, z)};
  const vec3 o(x + 0.5f, (float)y, z + 0.5f);
  if (b.key == "cactus") {
    const bool capped = c.at(x, y + 1, z) != id;
    column(c, d, o, 0.f, capped ? 0.86f : 1.f, 0.43f, 0.36f, side, top, capped, L);   // (heights from the cell's floor: o is at it)
  } else if (b.key == "pumpkin") {
    ball(c, d, o, 0.47f, 0.36f, 9, 0.12f, side, top, L);
    // the stem: a short twisted post, the side picture's brown
    const float s = 0.07f, h0 = o.y + 0.68f, h1 = o.y + 0.86f;
    for (int k = 0; k < 4; k++) {
      const float a0 = TAU_F * k / 4 + 0.4f, a1 = TAU_F * (k + 1) / 4 + 0.4f;
      const vec3 d0(std::cos(a0), 0, std::sin(a0)), d1(std::cos(a1), 0, std::sin(a1));
      const vec3 p[4] = {vec3(o.x, h0, o.z) + d0 * s, vec3(o.x, h0, o.z) + d1 * s, vec3(o.x, h1, o.z) + d1 * s * 0.8f, vec3(o.x, h1, o.z) + d0 * s * 0.8f};
      const vec2 uv[4] = {{0.45f, 0.1f}, {0.55f, 0.1f}, {0.55f, 0.f}, {0.45f, 0.f}};
      const vec3 n[4] = {d0, d1, d1, d0};
      quad(c, d, p, uv, n, top, L);
    }
  } else {   // the melon (and anything else marked organic): a round striped ball
    ball(c, d, o, 0.46f, 0.43f, 8, 0.04f, side, top, L);
  }
  return true;
}

} // namespace dq
