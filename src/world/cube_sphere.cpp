// world/cube_sphere.cpp — see cube_sphere.h.
#include "world/cube_sphere.h"
#include <cmath>
#include <algorithm>

namespace dq {

namespace {
constexpr double QPI = 0.78539816339744830962;   // pi / 4
// each face: its up, then U (V = U x N)
const glm::dvec3 N_[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
const glm::dvec3 U_[6] = {{0, 0, -1}, {0, 0, 1}, {1, 0, 0}, {1, 0, 0}, {1, 0, 0}, {-1, 0, 0}};
}  // namespace

glm::dvec3 CubeSphere::normal(int f) { return N_[f]; }
glm::dvec3 CubeSphere::axisU(int f) { return U_[f]; }
glm::dvec3 CubeSphere::axisV(int f) { return glm::cross(U_[f], N_[f]); }

glm::dvec3 CubeSphere::dirOf(int f, double a, double b) {
  // (equal-angle: a and b are angles across the face, 45 degrees at its edges; past them up to a little short of 90)
  const double ta = std::tan(std::clamp(a, -1.9, 1.9) * QPI), tb = std::tan(std::clamp(b, -1.9, 1.9) * QPI);
  return glm::normalize(N_[f] + U_[f] * ta + axisV(f) * tb);
}

void CubeSphere::faceOf(const glm::dvec3& d, int& f, double& a, double& b) {
  const glm::dvec3 q = glm::abs(d);
  if (q.x >= q.y && q.x >= q.z) f = d.x >= 0 ? 0 : 1;
  else if (q.y >= q.z) f = d.y >= 0 ? 2 : 3;
  else f = d.z >= 0 ? 4 : 5;
  const double n = glm::dot(d, N_[f]);
  a = std::atan(glm::dot(d, U_[f]) / n) / QPI;
  b = std::atan(glm::dot(d, axisV(f)) / n) / QPI;
}

glm::dvec3 CubeSphere::spherePoint(int f, double i, double j, double y) const {
  return dirOf(f, abOf(i), abOf(j)) * (radius + (y - datumY));
}

void CubeSphere::placeOf(const glm::dvec3& p, int& f, double& i, double& j, double& y) const {
  const double r = glm::length(p);
  double a, b;
  faceOf(r > 1e-9 ? p / r : glm::dvec3(0, 1, 0), f, a, b);
  i = cellOf(a); j = cellOf(b); y = datumY + (r - radius);
}

bool CubeSphere::remapCell(int f, int i, int j, int& f2, int& i2, int& j2, int& turn) const {
  const int S = side();
  if (i >= 0 && i < S && j >= 0 && j < S) return false;
  const double ci = i + 0.5, cj = j + 0.5;
  const glm::dvec3 d = dirOf(f, abOf(ci), abOf(cj));
  double a, b;
  faceOf(d, f2, a, b);
  i2 = std::clamp((int)std::floor(cellOf(a)), 0, S - 1);
  j2 = std::clamp((int)std::floor(cellOf(b)), 0, S - 1);
  // the turn: this face's U there, as the other face's axes see it
  const glm::dvec3 u = U_[f] - d * glm::dot(U_[f], d);
  const double cu = glm::dot(u, U_[f2]), cv = glm::dot(u, axisV(f2));
  if (std::fabs(cu) >= std::fabs(cv)) turn = cu >= 0 ? 0 : 2;
  else turn = cv >= 0 ? 1 : 3;
  return true;
}

bool CubeSphere::remapXZ(int x, int z, int& x2, int& z2, int& turn) const {
  // the face a coordinate belongs to: its lane, or past a lane's far end by more than half the gap, the next face's
  // (its negative side); before face 0 or after face 5, those faces'
  const int L = FACE_STRIDE * 16, S = side();
  int f = (int)std::floor((double)x / L), i = x - f * L;
  if (f >= 0 && i >= S + (L - S) / 2) { f++; i -= L; }
  if (f < 0) { f = 0; i = x; }
  if (f >= SPHERE_FACES) { f = SPHERE_FACES - 1; i = x - f * L; }
  int f2, i2, j2;
  if (!remapCell(f, i, z, f2, i2, j2, turn)) return false;
  x2 = faceX0(f2) + i2; z2 = j2;
  return true;
}

double planetRadiusFor(unsigned long long seed, bool moon) {
  unsigned long long h = seed * 0x9E3779B97F4A7C15ull; h ^= h >> 31; h *= 0xBF58476D1CE4E5B9ull; h ^= h >> 29;
  const double t = (double)(h % 1000003ull) / 1000003.0;
  return moon ? 1500 + t * 800 : 2000 + t * 2000;   // (moons 1.5-2.3 km; worlds 2-4 km)
}

CubeSphere cubeSphereFor(double radius, int datumY) {
  CubeSphere s;
  s.radius = radius; s.datumY = datumY;
  s.chunks = std::clamp((int)std::lround(radius * 2 * QPI / 16.0), 8, FACE_STRIDE - 1);   // (a face spans 90 degrees of arc)
  return s;
}

}  // namespace dq
