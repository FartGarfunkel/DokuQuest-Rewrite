// render/mesh_organic.cpp — round shapes for what grows (render/mesh_organic.h)
#include "render/mesh_organic.h"
#include "render/mesh_organic_kit.h"
#include "common/noise.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace dq {
namespace {

using namespace okit;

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

// the plant at (x, y, z) by its shape's name; false: not one of these
bool emitPlantShape(MeshCtx& c, std::vector<ChunkVertex>& d, const BlockDef& b, int x, int y, int z, Lit L) {
  const std::string shape = b.str("organicShape");
  if (shape.empty()) return false;
  const int tile = b.faces[0];
  const Palette& pal = cachedPalette(c, tile);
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
  // the land's decor (rocks, boulders, spires, bones, wreckage, vents: render/mesh_decor.cpp) and the plants past these
  // (render/mesh_flora.cpp)
  return emitDecorShape(c, d, b, shape, x, y, z) || emitSiteShape(c, d, b, shape, x, y, z) || emitSettleShape(c, d, b, shape, x, y, z) || emitFloraShape(c, d, b, shape, x, y, z);
}

} // namespace

bool organicShapeKnown(const std::string& s) {
  static const char* K[] = {"crystal", "reeds", "bulb", "root", "tuft", "bladder", "cap"};
  for (const char* k : K) if (s == k) return true;
  return decorShapeKnown(s) || siteShapeKnown(s) || settleShapeKnown(s) || floraShapeKnown(s);
}

bool emitOrganic(MeshCtx& c, std::vector<ChunkVertex>& d, BlockId id, int x, int y, int z) {
  if (!id || !c.R.tOrganic[id]) return false;
  const BlockDef& b = c.R.block(id);
  if (b.has("organicShape")) return emitPlantShape(c, d, b, x, y, z, Lit{(float)c.skyAt(x, y, z), (float)c.blAt(x, y, z)});
  const int side = b.faces[0], top = b.faces[2] >= 0 ? b.faces[2] : b.faces[0];
  const Lit L{(float)c.skyAt(x, y, z), (float)c.blAt(x, y, z)};
  const vec3 o(x + 0.5f, (float)y, z + 0.5f);
  if (b.key.size() > 12 && b.key.compare(b.key.size() - 12, 12, "_coral_block") == 0) {
    // a coral head, not a cube (the owner: the reef low-poly like the rest of the plants): its kind's shape, painted from its
    // own picture, filling most of its cell (still a whole block to stand on and mine), turned and sized by its place;
    // a head with another on top runs on up into it (no cap between them)
    const PlaceRand R{hash32(c.wx0 + x, c.wy0 + y, c.wz0 + z, 0xC0A1)};
    const bool under = c.at(x, y + 1, z) == id;
    // (a whole block, so dark inside its own cell: lit by the brightest of the water round it, as its open sides are)
    Lit L = Lit{(float)c.skyAt(x, y, z), (float)c.blAt(x, y, z)};
    { static const int N6[6][3] = {{0, 1, 0}, {1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}, {0, -1, 0}};
      for (auto& n : N6) { L.sk = std::max(L.sk, (float)c.skyAt(x + n[0], y + n[1], z + n[2])); L.bl = std::max(L.bl, (float)c.blAt(x + n[0], y + n[1], z + n[2])); } }
    const std::string kind = b.key.substr(0, b.key.size() - 12);
    if (kind == "brain") {   // one grooved dome
      ball(c, d, o + vec3(R(1) * 0.08f - 0.04f, 0, R(2) * 0.08f - 0.04f), 0.47f, under ? 0.5f : 0.44f, 11, 0.16f, side, top, L);
    } else if (kind == "tube") {   // a stand of upright tubes, their mouths open
      const int n = 5 + (int)(R(3) * 3);
      for (int k = 0; k < n; k++) {
        const float a = TAU_F * k / n + R(k + 4) * 0.7f, rr = k == 0 ? 0.f : 0.16f + 0.16f * R(k + 10);
        const float h = under ? 1.f : 0.55f + 0.4f * R(k + 20), w = 0.11f + 0.06f * R(k + 30);
        column(c, d, o + vec3(std::cos(a) * rr, 0, std::sin(a) * rr), 0.f, h, w, w * 0.78f, side, top, !under, L);
      }
    } else if (kind == "bubble") {   // a heap of round bubbles, the big ones low
      ball(c, d, o, 0.36f, 0.3f, 0, 0.f, side, top, L);
      const int n = 5 + (int)(R(3) * 4);
      for (int k = 0; k < n; k++) {
        const float a = TAU_F * k / n + R(k + 4), rr = 0.22f + 0.12f * R(k + 10), s2 = 0.12f + 0.1f * R(k + 20);
        ball(c, d, o + vec3(std::cos(a) * rr, 0.15f + 0.4f * R(k + 30), std::sin(a) * rr), s2, s2, 0, 0.f, side, top, L);
      }
    } else {   // fire, horn, dead and any other: a knobbed head with stubby branches rising off it
      ball(c, d, o, 0.42f, 0.32f, 7, 0.1f, side, top, L);
      const int n = 4 + (int)(R(3) * 3);
      for (int k = 0; k < n; k++) {
        const float a = TAU_F * k / n + R(k + 4) * 0.8f, rr = 0.14f + 0.18f * R(k + 10);
        const float h = 0.45f + 0.45f * R(k + 20), w = 0.07f + 0.05f * R(k + 30);
        column(c, d, o + vec3(std::cos(a) * rr, 0, std::sin(a) * rr), 0.2f, std::min(1.f, 0.2f + h), w, w * 0.8f, side, top, true, L);
      }
    }
  } else if (b.key == "cactus") {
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
