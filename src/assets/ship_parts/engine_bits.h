// assets/ship_parts/engine_bits.h — pieces the drive and wing-set families share (drives.cpp, wingsets.cpp): a nozzle (a
// collar, a glow ring, the flared bell, the glowing ring deep in it and its white-hot throat), the plume behind it and the
// throat's flare (both P_PLUME: the hull layer burns them soft at idle once the drive is mended and full while the ship is
// under way, so a nozzle's idle and full burn are the same planes at two strengths), a flat plume out of a slot, a body
// lofted through cross-sections (pods, nacelles, housings), a square bar between two points and a braced cage of them.
#pragma once
#include "assets/ship_parts.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace dq::hull::bits {

// two unit vectors across an axis: A toward `up` (as near as it can), B = axis x A
inline void across(vec3 axis, vec3 up, vec3& A, vec3& B) {
  A = up - axis * glm::dot(up, axis);
  if (glm::dot(A, A) < 1e-6f) {
    A = std::fabs(axis.x) < 0.9f ? vec3(1, 0, 0) : vec3(0, 1, 0);
    A -= axis * glm::dot(A, axis);
  }
  A = glm::normalize(A); B = glm::cross(axis, A);
}

// a plume plane straight into the plume mesh (P_PLUME), each corner's shade how bright it burns there
inline void glowQuad(Builder& b, vec3 a, vec3 c, vec3 d, vec3 e, float sa, float sc, float sd, float se, int mat) {
  const vec3 n = glm::cross(d - a, e - c);
  if (glm::dot(n, n) < 1e-10f) return;
  Quad q; q.mat = (u8)mat; q.part = P_PLUME;
  q.p[0] = a; q.p[1] = c; q.p[2] = d; q.p[3] = e;
  q.shade[0] = sa; q.shade[1] = sc; q.shade[2] = sd; q.shade[3] = se;
  b.out.push_back(q);
}

// the plume behind a nozzle: from its root (the throat) along `axis`, radius r there, `len` long: a loose outer cone that
// bulges a third along and narrows to its tip, a bright thin core inside. k: how bright, over the whole.
inline void plume(Builder& b, vec3 root, vec3 axis, vec3 up, float r, float len, int mat = M_PLUME, float k = 1.f, int n = 8) {
  if (!b.detail || len <= 0.05f || r <= 0.01f) return;
  vec3 A, B; across(axis, up, A, B);
  for (int i = 0; i < n; i++) {
    const float a0 = TAU * i / n, a1 = TAU * (i + 1) / n;
    const vec3 e0 = A * std::cos(a0) + B * std::sin(a0), e1 = A * std::cos(a1) + B * std::sin(a1);
    const vec3 m = root + axis * (len * 0.3f), t = root + axis * len;
    glowQuad(b, root + e0 * (r * 0.9f), root + e1 * (r * 0.9f), m + e1 * (r * 1.15f), m + e0 * (r * 1.15f), k, k, 0.65f * k, 0.65f * k, mat);
    glowQuad(b, m + e0 * (r * 1.15f), m + e1 * (r * 1.15f), t + e1 * (r * 0.45f), t + e0 * (r * 0.45f), 0.65f * k, 0.65f * k, 0.f, 0.f, mat);
    glowQuad(b, root + e0 * (r * 0.55f), root + e1 * (r * 0.55f), root + axis * (len * 0.55f) + e1 * 0.04f, root + axis * (len * 0.55f) + e0 * 0.04f,
             1.6f * k, 1.6f * k, 0.f, 0.f, M_GLOW_HOT);
  }
}

// a flat plume out of a slot (its middle at root, `w` across U, `h` the slot's long side across V, pointing along axis):
// a sheet of flame in the slot's plane, drawing in and fading over `len`, a white-hot tongue down its middle, faint sides
inline void plumeSlot(Builder& b, vec3 root, vec3 axis, vec3 U, vec3 V, float w, float h, float len, int mat = M_PLUME, float k = 1.f) {
  if (!b.detail || len <= 0.05f) return;
  const vec3 m = root + axis * (len * 0.4f);
  // a faint sheet joining them, drawing in and fading by half way
  glowQuad(b, root - V * (h * 0.5f), root + V * (h * 0.5f), m + V * (h * 0.36f), m - V * (h * 0.36f), 0.35f * k, 0.35f * k, 0.f, 0.f, mat);
  // a row of tongues of flame along the slot, each two crossed planes narrowing to its tip, their lengths uneven, a
  // white-hot core in each
  const int n = std::max(2, (int)std::lround(h / 0.6f));
  for (int i = 0; i < n; i++) {
    const vec3 c = root + V * (-h * 0.5f + h * ((float)i + 0.5f) / (float)n);
    const float hw = h * 0.5f / (float)n, li = len * (0.62f + 0.38f * (float)((i * 5 + 3) % 7) / 6.f);
    const vec3 t = c + axis * li;
    glowQuad(b, c - V * hw, c + V * hw, t + V * 0.02f, t - V * 0.02f, 0.85f * k, 0.85f * k, 0.f, 0.f, mat);
    glowQuad(b, c - U * (w * 0.5f), c + U * (w * 0.5f), t + U * 0.02f, t - U * 0.02f, 0.6f * k, 0.6f * k, 0.f, 0.f, mat);
    const vec3 tc = c + axis * (li * 0.45f);
    glowQuad(b, c - V * (hw * 0.55f), c + V * (hw * 0.55f), tc + V * 0.015f, tc - V * 0.015f, 1.3f * k, 1.3f * k, 0.f, 0.f, M_GLOW_HOT);
  }
}

// the throat's flare: a disc of light over the hot throat, facing out of the bell (brighter the harder the drive burns)
inline void flare(Builder& b, vec3 c, vec3 axis, vec3 up, float r, float k = 1.f, int n = 8) {
  if (!b.detail) return;
  vec3 A, B; across(axis, up, A, B);
  for (int i = 0; i < n; i += 2) {
    auto e = [&](int j) { const float a = TAU * j / n; return c + (A * std::cos(a) + B * std::sin(a)) * r; };
    glowQuad(b, c, e(i), e(i + 1), e(i + 2), 1.1f * k, 0.25f * k, 0.25f * k, 0.25f * k, M_GLOW_HOT);
  }
}

// A nozzle at c pointing along axis, radius r, len long: a dark collar against what it's on, a proud glow ring, the bell
// flaring out (rim `rimMat`), its lip, the dark wall in to a glowing ring and the white-hot throat; then (detail) the throat's
// flare and the plume (plumeLen; 0: none). n sides. Returns the throat's middle.
inline vec3 nozzle(Builder& b, vec3 c, vec3 axis, vec3 up, float r, float len, float plumeLen, int n = 12, int glow = M_GLOW_AZURE, int bellMat = M_DRUM,
                   int plumeMat = M_PLUME) {
  if (!b.detail) { b.drum(c, axis, up, std::max(6, n / 2), {{0.f, r * 0.9f, M_DARK}, {len, r, M_DRUM}}, -1, glow, PI / 6); return c + axis * len; }
  const float throat = len * 0.42f;
  b.drum(c, axis, up, n, {{0.f, r * 0.84f, M_DARK}, {len * 0.16f, r * 0.88f, M_RIM_DARK}, {len * 0.16f, r * 0.97f, glow}, {len * 0.3f, r * 0.97f, glow},
                          {len * 0.3f, r * 0.88f, bellMat}, {len, r, bellMat}, {len, r * 0.8f, M_RIM_MID}, {len * 0.62f, r * 0.62f, M_DARK},
                          {len * 0.5f, r * 0.56f, glow}, {throat, r * 0.42f, glow}},
         -1, M_GLOW_HOT, PI / n);
  flare(b, c + axis * (throat + 0.04f), axis, up, r * 0.5f);
  plume(b, c + axis * (throat + 0.06f), axis, up, r * 0.62f, plumeLen + (len - throat));
  return c + axis * throat;
}

// petals round a nozzle's lip (the flaps of a variable bell, or a flared skirt): n thin plates from radius r0 at t0 to r1
// at t1 along the axis from c, each `w` of the way round (a share of its slot), th thick, two pictures in turn
inline void petals(Builder& b, vec3 c, vec3 axis, vec3 up, int n, float r0, float t0, float r1, float t1, float w, float th, int matA = M_RIM_DARK, int matB = M_DRUM, float phase = 0.f) {
  if (!b.detail) return;
  vec3 A, B; across(axis, up, A, B);
  for (int i = 0; i < n; i++) {
    const float a = phase + TAU * ((float)i + 0.5f) / (float)n;
    const vec3 rad = A * std::cos(a) + B * std::sin(a), tan = glm::cross(axis, rad);
    const vec3 p0 = c + axis * t0 + rad * r0, p1 = c + axis * t1 + rad * r1;
    const float L = glm::length(p1 - p0);
    if (L < 1e-3f) continue;
    const vec3 W = (p1 - p0) / L, V = glm::normalize(glm::cross(W, tan));
    const float hw = w * 0.5f * TAU * (r0 + r1) * 0.5f / (float)n;
    b.cbox((p0 + p1) * 0.5f, tan, V, W, vec3(hw, th * 0.5f, L * 0.5f), 0.f, (i & 1) ? matB : matA, M_RIM_MID, false);
  }
}

// a small jet (a manoeuvring thruster's): a collar, a glow ring, a short bell, its hot throat, a puff of plume; six sides
inline void jet(Builder& b, vec3 c, vec3 axis, vec3 up, float r, float len, float plumeLen) {
  if (!b.detail) return;
  b.drum(c, axis, up, 6, {{0.f, r * 0.8f, M_RIM_DARK}, {len * 0.3f, r * 0.85f, M_GLOW_AZURE}, {len, r, M_DRUM}, {len, r * 0.7f, M_RIM_MID}, {len * 0.45f, r * 0.48f, M_DARK}},
         -1, M_GLOW_HOT, PI / 6);
  plume(b, c + axis * (len * 0.5f), axis, up, r * 0.5f, plumeLen + len * 0.5f, M_PLUME, 0.5f, 6);   // (a soft puff)
}

// an eight-sided section (a rectangle with its corners cut by ch) round p, half w across U, half h across V
inline std::vector<vec3> oct(vec3 p, vec3 U, vec3 V, float hw, float hh, float ch) {
  ch = std::min({ch, hw * 0.48f, hh * 0.48f});
  return {p + U * hw + V * (hh - ch), p + U * (hw - ch) + V * hh, p - U * (hw - ch) + V * hh, p - U * hw + V * (hh - ch),
          p - U * hw - V * (hh - ch), p - U * (hw - ch) - V * hh, p + U * (hw - ch) - V * hh, p + U * hw - V * (hh - ch)};
}

// a body lofted through sections of the same count (each a ring round its own middle, in order along the body): the band
// from each to the next in mats[i] (the last repeated), caps on the first and last (-1: open)
inline void loft(Builder& b, const std::vector<std::vector<vec3>>& R, const std::vector<int>& mats, int cap0, int cap1, float k = 1.f) {
  auto mid = [](const std::vector<vec3>& r) { vec3 m(0); for (const vec3& p : r) m += p; return m / (float)r.size(); };
  for (size_t i = 0; i + 1 < R.size(); i++) {
    const vec3 c = (mid(R[i]) + mid(R[i + 1])) * 0.5f;
    b.bands(R[i], R[i + 1], mats[std::min(i, mats.size() - 1)], c, true, k);
  }
  if (cap0 >= 0) b.poly(R.front(), cap0, mid(R.front()) - mid(R[1]), k);
  if (cap1 >= 0) b.poly(R.back(), cap1, mid(R.back()) - mid(R[R.size() - 2]), k);
}

// a square bar t thick from a to c (a strut, a cage's edge), its ends capped
inline void bar(Builder& b, vec3 a, vec3 c, float t, int mat, vec3 up = vec3(0, 1, 0)) {
  const float L = glm::length(c - a);
  if (L < 1e-3f) return;
  const vec3 W = (c - a) / L;
  vec3 U, V; across(W, up, V, U);
  b.cbox((a + c) * 0.5f, U, V, W, vec3(t * 0.5f, t * 0.5f, L * 0.5f), 0.f, mat, M_DARK, true);   // (a square tube: four sides)
}

// a braced cage: the twelve edges of a box (middle c, half sizes h along U, V, W) as bars t thick, and an X across each of
// the faces flagged in `xs` (bit 0: +U, 1: -U, 2: +V, 3: -V, 4: +W, 5: -W)
inline void cage(Builder& b, vec3 c, vec3 U, vec3 V, vec3 W, vec3 h, float t, int mat, int xs) {
  auto P = [&](float i, float j, float k) { return c + U * (h.x * i) + V * (h.y * j) + W * (h.z * k); };
  for (float i : {-1.f, 1.f}) for (float j : {-1.f, 1.f}) {
    bar(b, P(i, j, -1), P(i, j, 1), t, mat, V);
    bar(b, P(i, -1, j) + V * (t * 0.5f), P(i, 1, j) - V * (t * 0.5f), t, mat, W);
    bar(b, P(-1, i, j) + U * (t * 0.5f), P(1, i, j) - U * (t * 0.5f), t, mat, V);
  }
  if (!b.detail) return;
  const float bt = t * 0.7f;
  auto X = [&](vec3 a0, vec3 a1, vec3 a2, vec3 a3) { bar(b, a0, a2, bt, mat); bar(b, a1, a3, bt, mat); };
  if (xs & 1) X(P(1, -1, -1), P(1, 1, -1), P(1, 1, 1), P(1, -1, 1));
  if (xs & 2) X(P(-1, -1, -1), P(-1, 1, -1), P(-1, 1, 1), P(-1, -1, 1));
  if (xs & 4) X(P(-1, 1, -1), P(1, 1, -1), P(1, 1, 1), P(-1, 1, 1));
  if (xs & 8) X(P(-1, -1, -1), P(1, -1, -1), P(1, -1, 1), P(-1, -1, 1));
  if (xs & 16) X(P(-1, -1, 1), P(1, -1, 1), P(1, 1, 1), P(-1, 1, 1));
  if (xs & 32) X(P(-1, -1, -1), P(1, -1, -1), P(1, 1, -1), P(-1, 1, -1));
}

// plates laid on a flat face of a body: a row of `n` plate cells from o along U (each `w` wide, h tall up V, out N), standing
// `proud`, their pictures picked in turn from mats (U x V must point along N: the face seen from outside)
inline void plateRow(Builder& b, vec3 o, vec3 U, vec3 V, vec3 N, float w, float h, int n, const std::vector<int>& mats, float proud = 0.05f, float gap = 0.06f) {
  if (!b.detail) return;
  for (int i = 0; i < n; i++) b.plate1(o + U * ((w + gap) * (float)i), U, V, N, w, h, mats[(size_t)i % mats.size()], proud);
}

} // namespace dq::hull::bits
