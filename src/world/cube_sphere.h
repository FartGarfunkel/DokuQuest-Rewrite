// world/cube_sphere.h — a round planet's layout: a cube's six faces puffed out onto a sphere (equal-angle), each face a
// square of ordinary chunk columns whose up is straight out from the planet's centre. A column's height is its distance
// from the centre, so the stacked bands are shells: the Overworld the crust, the Nether the mantle, the End the core.
// (docs/superpowers/specs/2026-12-04-round-planets-design.md, plans/2026-12-04-round-planets-m1.md)
//
// Faces: 0 +x, 1 -x, 2 +y, 3 -y, 4 +z, 5 -z. A face's cells: i along its U axis, j along its V axis (0 <= i, j < S, the
// face's side in cells); its up N with U x N = V (as the world's x x y = z). In the chunk map face f's columns sit at
// cx = f * FACE_STRIDE + i / 16, cz = j / 16.
#pragma once
#include "common/common.h"
#include <glm/glm.hpp>

namespace dq {

constexpr int SPHERE_FACES = 6;
constexpr int FACE_STRIDE = 4096;            // chunks between faces in the chunk map (a face is at most this wide)

struct CubeSphere {
  double radius = 2500;                      // the land's datum, blocks from the centre
  int datumY = 0;                            // the global y a column's height of `radius` is at (the sea's datum)
  int chunks = 245;                          // a face's side in chunks
  int side() const { return chunks * 16; }   // ... in cells
  bool on() const { return chunks > 0; }

  // a face's axes
  static glm::dvec3 normal(int f);
  static glm::dvec3 axisU(int f);
  static glm::dvec3 axisV(int f);
  // (a, b) in -1..1 across the face (beyond it a little: past its edge) to a unit direction, and back (any direction:
  // the face it lies on and where)
  static glm::dvec3 dirOf(int f, double a, double b);
  static void faceOf(const glm::dvec3& d, int& f, double& a, double& b);
  // a cell's middle in face coordinates, and back
  double abOf(double cell) const { return cell / side() * 2.0 - 1.0; }
  double cellOf(double ab) const { return (ab + 1.0) * 0.5 * side(); }

  // world block coordinates <-> (face, i, j): x = f * FACE_STRIDE * 16 + i, z = j
  static int faceOfX(int x) { return x < 0 ? -1 : x / (FACE_STRIDE * 16); }
  static int faceX0(int f) { return f * FACE_STRIDE * 16; }
  // the point in space (the planet's centre at 0) of a place in a face's column: i, j in cells (fractions too), y global
  glm::dvec3 spherePoint(int f, double i, double j, double y) const;
  // the face, cells and global y of a point in space
  void placeOf(const glm::dvec3& p, int& f, double& i, double& j, double& y) const;
  // straight up out of the planet at a place
  glm::dvec3 upAt(int f, double i, double j) const { return dirOf(f, abOf(i), abOf(j)); }

  // a block coordinate past its face's edge (i or j outside 0..side-1): the same place on the face it's really on.
  // turn: how many quarter turns (about the column's up, the way U goes to V) that face's axes stand from this one's
  // there; false when the coordinate is on its face already
  bool remapCell(int f, int i, int j, int& f2, int& i2, int& j2, int& turn) const;
  // the same for a world x, z (the face read from x): false when it's on its face
  bool remapXZ(int x, int z, int& x2, int& z2, int& turn) const;
  bool inFace(int x, int z) const { const int f = faceOfX(x); if (f < 0 || f >= SPHERE_FACES) return false; const int i = x - faceX0(f); return i >= 0 && i < side() && z >= 0 && z < side(); }
};

// a planet's size from its seed: radius in blocks, moons smaller, the home world about 2.5 km
double planetRadiusFor(unsigned long long seed, bool moon);
// the layout for a radius
CubeSphere cubeSphereFor(double radius, int datumY);

}  // namespace dq
