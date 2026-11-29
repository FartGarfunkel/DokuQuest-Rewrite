// sim/land_physics.cpp — walking on a Smooth world's land (sim/land_physics.h)
#include "sim/land_physics.h"
#include "world/land.h"
#include "sim/physics.h"
#include <cmath>
#include <functional>

namespace dq {

namespace {
// the walkable land's value at a cell: its distance (within a block either way), or NaN for a cube (its own boxes)
// (a plant's or a cover's cell the land only just runs into, -1: open, just. Its tuft of land is drawn round the plant's
// foot; walked on, it stood as a post a finger wide and up to a block high in the way)
inline float cellVal(const World& w, int x, int y, int z) {
  const i8 d = w.getDens(x, y, z);
  if (d == LAND_CUBE) return NAN;
  if (d == -1 && !landBlock(w.getBlock(x, y, z))) return 1.f / LAND_SCALE;
  return std::clamp(landDecode(d), -1.f, 1.f);
}
// how far inside the land counts as in it for a wall: under half a step of the stored distances is the blend's own
// noise (cells that read "just inside" beside ones that read "just outside": a pond's edge, levelled ground)
constexpr float WALL_IN = 0.03f;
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

float landFootingAt(const World& w, float x, float feetY, float z) {
  thread_local std::vector<DBox> bx; bx.clear();
  gatherBoxes(w, x - 0.07, feetY - 0.65, z - 0.07, x + 0.07, feetY + 0.6, z + 0.07, bx);
  float top = -0.6f;
  for (auto& b : bx) if (b.y1 <= feetY + 0.6 && (float)(b.y1 - feetY) > top) top = (float)(b.y1 - feetY);
  if (w.smooth) { const float g = landSurfaceBelow(w, x, feetY + 0.6f, z, 1.2f); if (g > -INFINITY) top = std::max(top, g - feetY); }
  return std::clamp(top, -0.6f, 0.6f);
}

bool landHeadroom(const World& w, double x, double y, double z, double h) {
  if (!w.smooth) return true;
  for (double yy = y + 0.5; ; yy += 0.25) {
    const double at = std::min(yy, y + h - 0.05);
    if (field(w, (float)x, (float)at, (float)z) < 0) return false;
    if (yy >= y + h - 0.05) return true;
  }
}
bool landBodyHit(const World& w, double x, double y, double z, double hw, double h, double low) {
  if (!w.smooth) return false;
  const float in = (float)std::min(hw - 0.02, hw * 0.9);
  for (double yy = y + low; ; yy += 0.3) {
    const float at = (float)std::min(yy, y + h - 0.05);
    for (int c = 0; c < 5; c++) {
      const float cx = (float)x + (c == 4 ? 0.f : (c & 1) ? in : -in), cz = (float)z + (c == 4 ? 0.f : (c & 2) ? in : -in);
      if (field(w, cx, at, cz) < 0) return true;
    }
    if (yy >= y + h - 0.05) return false;
  }
}

LandHit landResolve(const World& w, double& x, double& y, double& z, double hw, double h, double fromX, double fromY, double fromZ,
                    double step, bool grounded, bool rising, bool snapDown) {
  LandHit r;
  if (!w.smooth) return r;
  const float in = (float)std::min(hw - 0.02, hw * 0.9);
  // How far into the land the body's sides are, above what it steps over (0: clear of it). In the air it steps over
  // little, but the slope by its feet is still no wall: never from lower than a third of a block up.
  const double over = std::max(step, 0.3) + 0.05;
  auto depth = [&](double bx, double by, double bz) {
    const float lo = (float)(by + over), hi = (float)(by + h - 0.05);
    float d = 0;
    if (hi <= lo) return d;
    const float ys[3] = {lo, (lo + hi) * 0.5f, hi};
    for (int c = 0; c < 5; c++) {
      const float cx = (float)bx + (c == 4 ? 0.f : (c & 1) ? in : -in), cz = (float)bz + (c == 4 ? 0.f : (c & 2) ? in : -in);
      for (float yy : ys) d = std::max(d, -field(w, cx, yy, cz) - WALL_IN);
    }
    return d;
  };
  // a move one of these tests refuses: the axis that did it goes back (the other keeps going: along the wall)
  auto wall = [&](const std::function<bool(double, double)>& bad) {
    if ((x == fromX && z == fromZ) || !bad(x, z)) return;
    if (z != fromZ && !bad(fromX, z)) { x = fromX; r.wallX = true; }
    else if (x != fromX && !bad(x, fromZ)) { z = fromZ; r.wallZ = true; }
    else { if (x != fromX) { x = fromX; r.wallX = true; } if (z != fromZ) { z = fromZ; r.wallZ = true; } }
  };
  // Its sides: a move that takes them further into the land is into a wall. (Not one that leaves them as deep or less:
  // stood on a steep slope the body's uphill side is in the land behind it, and it walks on down and across all the same.
  // Any land in its sides at all had been a wall, whichever way it went: it stuck there for good.)
  {
    const float was = depth(fromX, y, fromZ) + 1e-4f;
    wall([&](double tx, double tz) { return depth(tx, y, tz) > was; });
  }
  // The middle of its feet: land there higher than it can step up is a wall too (in the air, a slope it flew at: it had
  // gone on into it, its feet under the land's top with no floor found).
  const double base = std::max(y, fromY), up = std::max(step, 0.05);
  if (field(w, (float)fromX, (float)(base + up), (float)fromZ) >= -WALL_IN)
    wall([&](double tx, double tz) { return field(w, (float)tx, (float)(base + up), (float)tz) < -WALL_IN; });
  // what it stands on: the land's top under its middle, up to a step over its feet (walking up a slope is stepping up it
  // as it comes); going down a slope it keeps to it, a step at a time
  // (from the higher of where the step began and ended: a surface crossed falling during the step is the floor it lands on)
  const double from = base + up, reach = from - y + 2.0;
  auto topAt = [&](double tx, double tz) { return landSurfaceBelow(w, (float)tx, (float)from, (float)tz, (float)reach); };
  // Walking, land that goes on up ahead faster than about 50 degrees is a wall, not a slope (a step at a time it would
  // climb a cliff). Measured a third of a block on the way it goes, not over the tick's own move: a tuft's lump or a
  // kink in the ground is steep for a finger's width and is walked over, and a body starting from a stand (a sixtieth
  // of a block a tick) is held by nothing a body at a walk is not.
  if (grounded && !rising) {
    const double look = 0.35;
    wall([&](double tx, double tz) {
      const double l = std::hypot(tx - fromX, tz - fromZ);
      if (l < 1e-9 || !(topAt(tx, tz) > base + 0.02)) return false;
      return field(w, (float)(fromX + (tx - fromX) / l * look), (float)(base + look * 1.2 + 0.02), (float)(fromZ + (tz - fromZ) / l * look)) < -WALL_IN;
    });
  }
  const float top = topAt(x, z);
  if (top > -INFINITY) {
    if (top >= y - 1e-4 && !(rising && top < y + 0.02)) { y = top; r.floor = true; }
    else if (grounded && snapDown && !rising && y - top <= std::max(step, 0.05)) { y = top; r.floor = true; }
  } else if (field(w, (float)x, (float)(y + 0.02), (float)z) < 0) {
    // its feet in the land and no top within a step (set down in it, the land grown round it): up onto the top if that is
    // near, else held where it is. Never on down through the land.
    for (float u = 0.1f; u <= 1.25f; u += 0.1f) if (field(w, (float)x, (float)y + u, (float)z) >= 0) {
      const float t = landSurfaceBelow(w, (float)x, (float)y + u, (float)z, 0.3f);
      if (t > -INFINITY) { y = t; r.floor = true; }
      break;
    }
    if (!r.floor) { y = std::max(y, fromY); r.floor = true; }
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
