// assets/ship_parts/mounts.cpp — see mounts.h.
#include "assets/ship_parts/mounts.h"
#include "assets/ship_hull.h"
#include <glm/gtc/quaternion.hpp>

namespace dq::hull {

void registerAddonParts() {
  registerScannerParts(); registerShieldParts(); registerTurretParts(); registerGeneratorParts();
  registerHopperParts(); registerCargoPodParts(); registerLightParts(); registerDecorationParts();
}

namespace {
thread_local float partScale = 1.f;   // (the part being built's scale: its plates still laid about a block a cell)
thread_local const std::vector<Quad>* built = nullptr;   // (the ship's planes built before this mount: its host's among them)
thread_local size_t builtCount = 0;

// the face a roof (up > 0) or belly (up < 0) mount stands on at (x, z): the highest plane facing up there (the lowest
// facing down), of the ship's body built so far, within reach of the outline's roof (keel) at y0; else y0
float surfaceAt(float x, float z, float y0, float up) {
  if (!built) return y0;
  float best = y0;
  bool found = false;
  auto inTri = [&](const vec3& a, const vec3& b, const vec3& c, float& y) {
    const vec2 p(x, z), A(a.x, a.z), B(b.x, b.z), C(c.x, c.z);
    const float d = (B.y - C.y) * (A.x - C.x) + (C.x - B.x) * (A.y - C.y);
    if (std::fabs(d) < 1e-8f) return false;
    const float l1 = ((B.y - C.y) * (p.x - C.x) + (C.x - B.x) * (p.y - C.y)) / d, l2 = ((C.y - A.y) * (p.x - C.x) + (A.x - C.x) * (p.y - C.y)) / d, l3 = 1.f - l1 - l2;
    if (l1 < -1e-4f || l2 < -1e-4f || l3 < -1e-4f) return false;
    y = l1 * a.y + l2 * b.y + l3 * c.y;
    return true;
  };
  for (size_t i = 0; i < builtCount && i < built->size(); i++) {
    const Quad& q = (*built)[i];
    if (q.part != P_BODY || matGlows(q.mat)) continue;
    if (q.normal().y * up < 0.6f) continue;
    float y;
    if (!(inTri(q.p[0], q.p[1], q.p[2], y) || (!q.tri() && inTri(q.p[0], q.p[2], q.p[3], y)))) continue;
    if ((y - y0) * up > 3.f || (y - y0) * up < -0.6f) continue;   // (a roof's own run, not something far over or under it)
    if (!found || (y - best) * up > 0) { best = y; found = true; }
  }
  return best;
}
}

void registerMountBuilder(const std::string& name, PartBuilder fn, float scale) {
  registerPartBuilder(name, [fn, scale](Builder& b, PartCtx& c) {
    const float s = std::clamp(c.num("scale", scale), 0.25f, 4.f);
    const size_t q0 = b.out.size(), m0 = c.M.movers.size();
    const auto* keepBuilt = built; const size_t keepCount = builtCount;
    built = &b.out; builtCount = q0;   // (its place found on what's built before it)
    const vec3 o = mountFrame(c).o;
    const float keep = partScale; partScale = s;
    fn(b, c);
    partScale = keep; built = keepBuilt; builtCount = keepCount;
    if (std::fabs(s - 1.f) < 1e-4f) return;
    // about its foot: every corner (a fill's and a rim's picture places with them, so they keep a picture a block; a plate
    // keeps its cell), its moving parts' pivots, slides and probes
    for (size_t i = q0; i < b.out.size(); i++) {
      Quad& q = b.out[i];
      for (vec3& p : q.p) p = o + (p - o) * s;
      if (!matPlate(q.mat)) for (vec2& u : q.uv) u *= s;
    }
    for (size_t i = m0; i < c.M.movers.size(); i++) {
      Mover& m = c.M.movers[i];
      m.pivot = o + (m.pivot - o) * s; m.stow *= s;
      if (m.hasProbe) m.probe = o + (m.probe - o) * s;
    }
  });
}

MountFrame mountFrame(const PartCtx& c, const char* key) {
  MountFrame F;
  const Outline o = c.host().o;
  const auto v = c.nums(key);
  const std::string& face = c.placed.face;
  if (face == "port" || face == "starboard") {
    const float s = face == "port" ? -1.f : 1.f;
    const float z = c.z0 + (v.size() > 0 ? v[0] : 1.f), y = std::clamp(v.size() > 1 ? v[1] : (o.yFoot + o.yTop) * 0.5f, o.yFoot, o.yTop);
    const float x = v.size() > 2 ? v[2] : o.x + 0.08f;   // (the plates' face: they stand a little proud of the flank)
    F.o = vec3(s * x, y, z); F.n = AX * s; F.up = AY; F.flank = true;
  } else if (face == "belly") {
    const float x = v.size() > 0 ? v[0] : 0.f, z = c.z0 + (v.size() > 1 ? v[1] : 2.f);
    const float ax = std::min(std::fabs(x), o.x);
    const float y = v.size() > 2 ? v[2] : surfaceAt(x, z, ax <= o.xb ? o.yKeel : o.yKeel + (ax - o.xb) / std::max(0.01f, o.x - o.xb) * (o.yFoot - o.yKeel), -1.f);
    F.o = vec3(x, y, z); F.n = -AY; F.up = -AY;
  } else {   // the roof: what it carries there (its segments, a cowl), else its flat or the shoulder's slope to the flank's top
    const float x = v.size() > 0 ? v[0] : 0.f, z = c.z0 + (v.size() > 1 ? v[1] : 2.f);
    const float ax = std::min(std::fabs(x), o.x);
    const float y = v.size() > 2 ? v[2] : surfaceAt(x, z, ax <= o.xr ? o.yRoof : o.yRoof - (ax - o.xr) / std::max(0.01f, o.x - o.xr) * (o.yRoof - o.yTop), 1.f);
    F.o = vec3(x, y, z); F.n = AY; F.up = AY;
  }
  F.a = AZ; F.w = glm::cross(F.n, F.a);
  return F;
}

void plateFace(Builder& b, vec3 fc, vec3 N, vec3 V, float w, float h, const std::vector<int>& mats, float proud, int smallFill, float cell) {
  N = glm::normalize(N); V = glm::normalize(V - N * glm::dot(V, N));
  const vec3 U = glm::cross(V, N);
  const vec3 o = fc - U * (w * 0.5f) - V * (h * 0.5f);
  const float bev = std::min(0.04f, std::min(w, h) * 0.2f);
  cell /= partScale;   // (a part built to be scaled up: its cells still about a block once it is)
  // (its back on the face it stands on, facing in: unseen, but the plate a closed shell, so it covers what's under it even
  // where it hangs over the roof facing down, a flared wall's plate)
  b.quad(o, o + U * w, o + U * w + V * h, o + V * h, M_DARK, -N);
  if (w < 0.55f * cell || h < 0.55f * cell || mats.empty()) { b.plate1(o, U, V, N, w, h, smallFill, proud, bev); return; }
  const int cols = std::max(1, (int)std::lround(w / cell)), rows = std::max(1, (int)std::lround(h / cell));
  b.plate(o, U, V, N, w, h, cols, rows, mats.data(), (int)mats.size(), proud, bev);
}

void platedBox(Builder& b, vec3 c, vec3 U, vec3 V, vec3 W, vec3 h, float ch, int body, const std::vector<int>& mats, unsigned faces, float proud) {
  b.cbox(c, U, V, W, h, ch, body, body, true);
  if (!b.detail || mats.empty()) return;
  const float m = 0.06f;   // (each plate set in from its face's edges)
  if (faces & FU) plateFace(b, c + U * h.x, U, V, 2 * h.z - 2 * m, 2 * (h.y - ch) - 2 * m, mats, proud);
  if (faces & FNU) plateFace(b, c - U * h.x, -U, V, 2 * h.z - 2 * m, 2 * (h.y - ch) - 2 * m, mats, proud);
  if (faces & FV) plateFace(b, c + V * h.y, V, W, 2 * (h.x - ch) - 2 * m, 2 * h.z - 2 * m, mats, proud);
  if (faces & FNV) plateFace(b, c - V * h.y, -V, W, 2 * (h.x - ch) - 2 * m, 2 * h.z - 2 * m, mats, proud);
  if (faces & FW) plateFace(b, c + W * h.z, W, V, 2 * (h.x - ch) - 2 * m, 2 * (h.y - ch) - 2 * m, mats, proud);
  if (faces & FNW) plateFace(b, c - W * h.z, -W, V, 2 * (h.x - ch) - 2 * m, 2 * (h.y - ch) - 2 * m, mats, proud);
}

void plinth(Builder& b, const MountFrame& F, float r, float h, float sink, int sides) {
  const int n = b.detail ? sides : std::min(sides, 6);
  const float ph = PI / (float)n;
  b.drum(F.o - F.n * sink, F.n, F.a, n, {{0.f, r + 0.05f, M_DARK}, {sink + h * 0.45f, r + 0.03f, M_DARK}, {sink + h - 0.07f, r, M_MID_B}, {sink + h, r - 0.06f, M_RIM_MID}}, -1, M_DARK, ph);
  if (b.detail && r > 0.3f) {   // bolts round its lit rim
    const vec3 A = glm::normalize(F.a), B = glm::cross(F.n, A);
    for (int k = 0; k < n; k++) {
      const float t = ph + TAU * (k + 0.5f) / (float)n;
      const vec3 p = F.o + F.n * (h - 0.035f) + (A * std::cos(t) + B * std::sin(t)) * (r - 0.12f);
      b.stud(p, F.n, A, 0.025f, 0.025f, 0.03f, M_RIM_LIGHT);
    }
  }
}

void collar(Builder& b, vec3 c, vec3 axis, vec3 up, int n, float t0, float t1, float r, float out, int mat, int sideMat) {
  const int sm = sideMat >= 0 ? sideMat : mat;
  b.drum(c, axis, up, n, {{t0, r, sm}, {t0, r + out, sm}, {t1, r + out, mat}, {t1, r, sm}}, -1, -1, PI / (float)n);
}

void bar(Builder& b, vec3 p, vec3 q, float hw, int mat, vec3 upHint) {
  const float L = glm::length(q - p);
  if (L < 1e-4f) return;
  const vec3 W = (q - p) / L;
  vec3 U = glm::cross(W, upHint);
  if (glm::dot(U, U) < 1e-6f) U = glm::cross(W, AX);
  if (glm::dot(U, U) < 1e-6f) U = glm::cross(W, AZ);
  U = glm::normalize(U);
  const vec3 V = glm::cross(W, U);
  b.cbox((p + q) * 0.5f, U, V, W, vec3(hw, hw, L * 0.5f), hw * 0.3f, mat, mat, true);
}

void whip(Builder& b, vec3 p, vec3 d, float h, int tip) {
  d = glm::normalize(d);
  const vec3 side = std::fabs(d.y) > 0.9f ? AX : glm::normalize(glm::cross(AY, d));
  b.drum(p, d, side, b.detail ? 6 : 4, {{0.f, 0.045f, M_DARK}, {0.12f, 0.045f, M_DARK}, {0.12f, 0.03f, M_MID}, {h, 0.018f, M_MID}}, M_DARK, M_MID);
  if (b.detail) b.stud(p + d * h, d, side, 0.045f, 0.045f, 0.07f, tip, 0.015f);
}

void composeTurns(vec3 axis1, float angle1, vec3 axis2, float angle2, vec3& axis, float& angle) {
  const glm::quat q = glm::angleAxis(angle2, glm::normalize(axis2)) * glm::angleAxis(angle1, glm::normalize(axis1));
  angle = glm::angle(q);
  axis = std::fabs(angle) < 1e-6f ? glm::normalize(axis1) : glm::axis(q);
  if (angle > PI) { angle -= TAU; }   // (the shorter way round)
}

} // namespace dq::hull
