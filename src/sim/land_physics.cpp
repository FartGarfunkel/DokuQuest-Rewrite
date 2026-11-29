// sim/land_physics.cpp — walking on a Smooth world's land (sim/land_physics.h)
#include "sim/land_physics.h"
#include "world/land.h"
#include <cmath>

namespace dq {

namespace {
// the walkable land's value at a cell: its distance (within a block either way), or NaN for a cube (its own boxes)
inline float cellVal(const World& w, int x, int y, int z) {
  const i8 d = w.getDens(x, y, z);
  return d == LAND_CUBE ? NAN : std::clamp(landDecode(d), -1.f, 1.f);
}
// the distances blended between the 8 cell centres round the point (the cubes among them left out)
float field(const World& w, float x, float y, float z) {
  const float fx = x - 0.5f, fy = y - 0.5f, fz = z - 0.5f;
  const int ix = (int)std::floor(fx), iy = (int)std::floor(fy), iz = (int)std::floor(fz);
  const float tx = fx - ix, ty = fy - iy, tz = fz - iz;
  float sum = 0, ws = 0;
  for (int i = 0; i < 8; i++) {
    const int dx = i & 1, dy = (i >> 1) & 1, dz = (i >> 2) & 1;
    const float v = cellVal(w, ix + dx, iy + dy, iz + dz);
    if (std::isnan(v)) continue;
    const float wt = (dx ? tx : 1 - tx) * (dy ? ty : 1 - ty) * (dz ? tz : 1 - tz);
    sum += v * wt; ws += wt;
  }
  return ws > 1e-4f ? sum / ws : 1.f;
}
}  // namespace

bool landInsideAt(const World& w, float x, float y, float z) { return w.smooth && field(w, x, y, z) < 0; }
float landField(const World& w, float x, float y, float z) { return w.smooth ? field(w, x, y, z) : 1.f; }
vec3 landNormalAt(const World& w, vec3 p) {
  const float e = 0.25f;   // (a quarter block either way: the slope there, not the kinks between cells)
  vec3 g(field(w, p.x + e, p.y, p.z) - field(w, p.x - e, p.y, p.z), field(w, p.x, p.y + e, p.z) - field(w, p.x, p.y - e, p.z),
         field(w, p.x, p.y, p.z + e) - field(w, p.x, p.y, p.z - e));
  const float l = glm::length(g);
  return l > 1e-6f ? g / l : vec3(0, 1, 0);
}
bool landCellOf(const World& w, vec3 p, ivec3& cell) {
  const ivec3 c((int)std::floor(p.x), (int)std::floor(p.y), (int)std::floor(p.z));
  float best = 1e9f; bool any = false;
  for (int dy = -1; dy <= 1; dy++) for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) {
    const ivec3 q = c + ivec3(dx, dy, dz);
    if (!landInside(w.getDens(q.x, q.y, q.z))) continue;
    const vec3 dv = vec3(q) + vec3(0.5f) - p;
    const float d2 = glm::dot(dv, dv);
    if (d2 < best) { best = d2; cell = q; any = true; }
  }
  return any;
}
bool landRayHit(const World& w, glm::dvec3 o, glm::dvec3 d, double t0, double t1, double& t) {
  if (!w.smooth || t1 <= t0) return false;
  auto f = [&](double tt) { const glm::dvec3 p = o + d * tt; return field(w, (float)p.x, (float)p.y, (float)p.z); };
  const int n = std::max(2, (int)std::ceil((t1 - t0) / 0.2));   // (steps a fifth of a block: thinner than that is missed)
  double a = t0; float fa = f(a);
  for (int i = 1; i <= n; i++) {
    const double b = t0 + (t1 - t0) * i / n; const float fb = f(b);
    if (fa >= 0 && fb < 0) {   // going in between a and b: narrow it down
      double lo = a, hi = b; float flo = fa;
      for (int k = 0; k < 16; k++) { const double m = (lo + hi) * 0.5; const float fm = f(m); if (fm >= 0) { lo = m; flo = fm; } else hi = m; }
      (void)flo; t = hi; return true;
    }
    a = b; fa = fb;
  }
  return false;
}

// (down a column the blend is straight between the cells' centre heights: the crossing found exactly from those)
float landSurfaceBelow(const World& w, float x, float y, float z, float depth) {
  if (!w.smooth) return -INFINITY;
  float hiY = y, hi = field(w, x, y, z);
  float py = std::floor(y - 0.5f) + 0.5f;   // the next centre height at or below y
  if (py >= y) py -= 1;
  for (; py >= y - depth - 1; py -= 1) {
    const float lo = field(w, x, py, z);
    if (hi >= 0 && lo < 0) return py + (hiY - py) * (0 - lo) / (hi - lo);
    hiY = py; hi = lo;
  }
  return -INFINITY;
}
float landSurfaceAbove(const World& w, float x, float y, float z, float height) {
  if (!w.smooth) return INFINITY;
  float loY = y, lo = field(w, x, y, z);
  float py = std::floor(y - 0.5f) + 1.5f;   // the next centre height above y
  for (; py <= y + height + 1; py += 1) {
    const float hi = field(w, x, py, z);
    if (lo >= 0 && hi < 0) return loY + (py - loY) * lo / (lo - hi);
    loY = py; lo = hi;
  }
  return INFINITY;
}

BlockId groundUnder(const World& w, vec3 feet, ivec3* cell, float below) {
  if (w.smooth) {
    const float g = landSurfaceBelow(w, feet.x, feet.y + 0.1f, feet.z, 0.7f);
    if (g > -INFINITY) {
      // the land cell under that top: its centre is under it, within a block
      for (int cy = (int)std::floor(g - 0.5f); cy >= (int)std::floor(g - 1.5f); cy--) {
        const int cx = (int)std::floor(feet.x), cz = (int)std::floor(feet.z);
        if (landInside(w.getDens(cx, cy, cz))) { if (cell) *cell = ivec3(cx, cy, cz); return w.getBlock(cx, cy, cz); }
      }
    }
  }
  const ivec3 c((int)std::floor(feet.x), (int)std::floor(feet.y - below), (int)std::floor(feet.z));
  if (cell) *cell = c;
  return w.getBlock(c.x, c.y, c.z);
}

LandHit landResolve(const World& w, double& x, double& y, double& z, double hw, double h, double fromX, double fromY, double fromZ,
                    double step, bool grounded, bool rising, bool snapDown) {
  LandHit r;
  if (!w.smooth) return r;
  const float in = (float)std::min(hw - 0.02, hw * 0.9);
  // the body's sides: land in them above what it can step up is a wall
  auto blocked = [&](double bx, double by, double bz) {
    const float lo = (float)(by + std::max(step, 0.05) + 0.05), hi = (float)(by + h - 0.05);
    if (hi <= lo) return false;
    const float ys[3] = {lo, (lo + hi) * 0.5f, hi};
    for (int c = 0; c < 4; c++) {
      const float cx = (float)bx + ((c & 1) ? in : -in), cz = (float)bz + ((c & 2) ? in : -in);
      for (float yy : ys) if (landInsideAt(w, cx, yy, cz)) return true;
    }
    for (float yy : ys) if (landInsideAt(w, (float)bx, yy, (float)bz)) return true;
    return false;
  };
  if ((x != fromX || z != fromZ) && blocked(x, y, z)) {
    if (!blocked(fromX, y, z)) { x = fromX; r.wallX = true; }
    else if (!blocked(x, y, fromZ)) { z = fromZ; r.wallZ = true; }
    else { x = fromX; z = fromZ; r.wallX = r.wallZ = true; }
  }
  // what it stands on: the land's top under its middle, up to a step over its feet (walking up a slope is stepping up it
  // as it comes); going down a slope it keeps to it, a step at a time
  // (from the higher of where the step began and ended: a surface crossed falling during the step is the floor it lands on)
  const double from = std::max(y, fromY) + std::max(step, 0.05), reach = from - y + 2.0;
  float top = landSurfaceBelow(w, (float)x, (float)from, (float)z, (float)reach);
  // walking, land that rises faster than about 50 degrees ahead is a wall, not a slope (a step at a time it would climb a cliff)
  if (top > -INFINITY && grounded && !rising && (x != fromX || z != fromZ)) {
    const double hmove = std::hypot(x - fromX, z - fromZ), rise = top - y;
    if (rise > 0.02 && rise > hmove * 1.2 + 0.02) {
      if (x != fromX) { x = fromX; r.wallX = true; }
      if (z != fromZ) { z = fromZ; r.wallZ = true; }
      top = landSurfaceBelow(w, (float)x, (float)from, (float)z, (float)reach);
    }
  }
  if (top > -INFINITY) {
    if (top >= y - 1e-4 && !(rising && top < y + 0.02)) { y = top; r.floor = true; }
    else if (grounded && snapDown && !rising && y - top <= std::max(step, 0.05)) { y = top; r.floor = true; }
  }
  // its head: the land's underside over it
  const float ceil = landSurfaceAbove(w, (float)x, (float)(y + 0.05), (float)z, (float)h + 1.f);
  if (ceil < y + h) { y = std::max((double)ceil - h, r.floor ? y : fromY); r.ceiling = true; }
  return r;
}

float landTopInCell(const World& w, int x, int y, int z) {
  if (!w.smooth) return NAN;
  const i8 a = w.getDens(x, y - 1, z), b = w.getDens(x, y, z);
  if (!landInside(a) || b <= 0) return NAN;
  const float fa = std::clamp(landDecode(a), -1.f, 1.f), fb = std::clamp(landDecode(b), -1.f, 1.f);
  return -0.5f + fa / (fa - fb);   // (the same as the mesher draws it on, render/mesher.cpp)
}

ivec3 lightCellOf(const World& w, vec3 p) {
  ivec3 c((int)std::floor(p.x), (int)std::floor(p.y), (int)std::floor(p.z));
  if (!w.smooth) return c;
  for (int k = 0; k < 2 && landInside(w.getDens(c.x, c.y, c.z)); k++) c.y++;
  return c;
}

} // namespace dq
