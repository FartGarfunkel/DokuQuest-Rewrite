// render/mesh_organic.cpp — round shapes for what grows (render/mesh_organic.h)
#include "render/mesh_organic.h"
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

} // namespace

bool emitOrganic(MeshCtx& c, std::vector<ChunkVertex>& d, BlockId id, int x, int y, int z) {
  if (!id || !c.R.tOrganic[id]) return false;
  const BlockDef& b = c.R.block(id);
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
