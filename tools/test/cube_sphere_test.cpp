// tools/test/cube_sphere_test.cpp — the round planet's layout (world/cube_sphere.h): faces round trip, every edge crossed
// lands at the same place on the sphere, corners, the turns across the seams, sizes from the seed.
#include "world/cube_sphere.h"
#include "sim/sphere_carry.h"
#include "sim/entity.h"
#include "sim/physics.h"
#include <cstdio>
#include <cmath>
#include <string>
using namespace dq;
static int pass = 0, fail = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? pass : fail)++; }

int main() {
  const CubeSphere S = cubeSphereFor(2500, 600);
  check(S.chunks > 200 && S.chunks < 260, "a 2.5 km planet's face is " + std::to_string(S.chunks) + " chunks a side");
  // axes: U x N = V, all unit and square
  bool axes = true;
  for (int f = 0; f < 6; f++) { const glm::dvec3 n = CubeSphere::normal(f), u = CubeSphere::axisU(f), v = CubeSphere::axisV(f);
    axes = axes && std::fabs(glm::dot(n, u)) < 1e-12 && std::fabs(glm::dot(n, v)) < 1e-12 && glm::length(glm::cross(u, n) - v) < 1e-12; }
  check(axes, "every face's axes square, U x N = V");
  // round trips: cell -> sphere -> cell, all faces, many places (edges too)
  double worst = 0;
  for (int f = 0; f < 6; f++) for (int k = 0; k <= 40; k++) for (int m = 0; m <= 40; m++) {
    const double i = (S.side() - 0.01) * k / 40.0, j = (S.side() - 0.01) * m / 40.0, y = 600 + (k - 20) * 3.7;
    int f2; double i2, j2, y2; S.placeOf(S.spherePoint(f, i, j, y), f2, i2, j2, y2);
    if (f2 != f && k != 0 && k != 40 && m != 0 && m != 40) worst = 1e9;
    else if (f2 == f) worst = std::max({worst, std::fabs(i2 - i), std::fabs(j2 - j), std::fabs(y2 - y)});
  }
  check(worst < 1e-6, "a place round trips through space (worst " + std::to_string(worst) + " cells)");
  // every edge: the cell just past it is on the neighbour face, at the same place on the sphere (within a cell)
  int crossings = 0, far = 0, back = 0; double worstGap = 0;
  const int Sd = S.side();
  for (int f = 0; f < 6; f++) for (int e = 0; e < 4; e++) for (int t = 0; t < Sd; t += 97) {
    const int i = e == 0 ? -1 : e == 1 ? Sd : t, j = e == 2 ? -1 : e == 3 ? Sd : t;
    int f2, i2, j2, turn;
    if (!S.remapCell(f, i, j, f2, i2, j2, turn)) { far++; continue; }
    crossings++;
    if (f2 == f) far++;
    const glm::dvec3 want = S.spherePoint(f, i + 0.5, j + 0.5, 600), got = S.spherePoint(f2, i2 + 0.5, j2 + 0.5, 600);
    worstGap = std::max(worstGap, glm::length(want - got));
    // and the neighbour's last cell back the other way lands on this face's edge cell
    const glm::dvec3 inside = S.spherePoint(f, std::clamp(i, 0, Sd - 1) + 0.5, std::clamp(j, 0, Sd - 1) + 0.5, 600);
    int fb; double ib, jb, yb; S.placeOf(inside, fb, ib, jb, yb);
    if (fb == f) back++;
  }
  check(far == 0, "every step past an edge lands on another face (" + std::to_string(crossings) + " crossings)");
  check(worstGap < 1.6, "past an edge is the next cell over on the sphere (worst " + std::to_string(worstGap) + " blocks apart)");
  check(back == crossings, "the edge cells stay on their own face");
  // the remap through world coordinates
  int x2, z2, turn; bool ok = S.remapXZ(CubeSphere::faceX0(2) + Sd, 100, x2, z2, turn);
  check(ok && CubeSphere::faceOfX(x2) != 2 && S.inFace(x2, z2), "a world x past face 2's end lands inside another face");
  ok = S.remapXZ(CubeSphere::faceX0(3) - 1, 100, x2, z2, turn);
  check(ok && CubeSphere::faceOfX(x2) != 3 && S.inFace(x2, z2), "a world x before face 3's start lands inside another face");
  check(!S.remapXZ(CubeSphere::faceX0(4) + 10, 10, x2, z2, turn), "a coordinate on its face stays");
  // corners: three faces meet, all four of a corner's outside steps land somewhere real
  int corners = 0;
  for (int f = 0; f < 6; f++) for (int ci : {-1, Sd}) for (int cj : {-1, Sd}) { int f2, i2, j2, t; if (S.remapCell(f, ci, cj, f2, i2, j2, t) && f2 != f) corners++; }
  check(corners == 24, "every corner's diagonal step lands on another face (" + std::to_string(corners) + "/24)");
  // cell size: near square at the datum, everywhere on a face (equal-angle keeps it within ~1.4)
  double lo = 1e9, hi = 0;
  for (int k = 0; k < Sd - 1; k += Sd / 16) for (int m = 0; m < Sd - 1; m += Sd / 16) {
    const double w = glm::length(S.spherePoint(0, k + 1, m, 600) - S.spherePoint(0, k, m, 600));
    lo = std::min(lo, w); hi = std::max(hi, w);
  }
  check(lo > 0.7 && hi < 1.45, "cells at the datum " + std::to_string(lo) + " to " + std::to_string(hi) + " blocks wide");
  // sizes
  double mn = 1e9, mx = 0; for (unsigned long long s = 1; s < 500; s++) { const double r = planetRadiusFor(s * 7919, false); mn = std::min(mn, r); mx = std::max(mx, r); }
  check(mn >= 2000 && mx <= 4000 && mx - mn > 1500, "worlds 2-4 km from their seeds (" + std::to_string((int)mn) + "-" + std::to_string((int)mx) + ")");
  check(planetRadiusFor(42, true) < 2400, "a moon is smaller");
  // walking round: something going straight (in its own cells) past every seam it meets comes back round to where it
  // started, having gone the planet's circumference, on one great circle (sim/sphere_carry.h)
  for (int dir = 0; dir < 2; dir++) {
    const CubeSphere P = cubeSphereFor(400, 600);
    Entity e; e.pos = vec3(CubeSphere::faceX0(4) + P.side() * 0.5f + 0.25f, 610.f, P.side() * 0.5f + 0.25f);
    e.yaw = dir ? 0.f : 1.5707963f;   // (along -z, or along -x)
    const glm::dvec3 start = P.spaceOf(glm::dvec3(e.pos)), axis = glm::normalize(glm::cross(start, P.spaceOf(glm::dvec3(e.pos) + glm::dvec3(lookVector(e.yaw, 0)))));
    const double step = 0.2; double went = 0, offPlane = 0; int seams = 0; double nearest = 1e9;
    const double round_ = 2 * 3.14159265358979 * (400 + 10);
    while (went < round_ * 1.02) {
      const vec3 fw = lookVector(e.yaw, 0);
      const glm::dvec3 a = P.spaceOf(glm::dvec3(e.pos));
      e.pos += fw * (float)step;
      went += glm::length(P.spaceOf(glm::dvec3(e.pos)) - a);
      if (sphereCarry(P, e)) seams++;
      const glm::dvec3 here = P.spaceOf(glm::dvec3(e.pos));
      offPlane = std::max(offPlane, std::fabs(glm::dot(here, axis)));
      if (went > round_ * 0.9) nearest = std::min(nearest, glm::length(here - start));
    }
    check(seams == 4, std::string(dir ? "along z" : "along x") + ": round the planet over " + std::to_string(seams) + " seams");
    check(nearest < 3, std::string(dir ? "along z" : "along x") + ": back where it started (" + std::to_string(nearest) + " blocks off)");
    check(offPlane < 3, std::string(dir ? "along z" : "along x") + ": on one great circle (" + std::to_string(offPlane) + " blocks off it at most)");
  }
  printf("\n%d passed, %d failed\n", pass, fail);
  return fail ? 1 : 0;
}
