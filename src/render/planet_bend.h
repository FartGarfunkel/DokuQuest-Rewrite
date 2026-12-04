// render/planet_bend.h — a round planet drawn round (world/cube_sphere.h): the same map the shaders use
// (common.glsl planetBend), on the CPU, for culling and placing things. A point's face-local cells (the world's flat
// coordinates, a face a lane in x) go to their point on the sphere, then into the camera's own cells' frame (near the
// camera the world looks as flat as ever; away from it, it falls away round the planet).
#pragma once
#include "render/frame.h"
#include "world/cube_sphere.h"
#include <glm/glm.hpp>
#include <algorithm>
#include <cmath>

namespace dq {

struct PlanetView { glm::dvec3 C{0}; glm::dmat3 invJ{1}; };
inline int planetFaceOf(const CubeSphere& S, double x, double& i) { return S.laneFace(x, i); }
inline PlanetView planetView(const FrameCtx& fc) {
  const CubeSphere& S = fc.planet; PlanetView V;
  const glm::dvec3 o = fc.cam.origin; double i; const int f = planetFaceOf(S, o.x, i); const double j = o.z;
  V.C = S.spherePoint(f, i, j, o.y);
  const glm::dvec3 Ji = S.spherePoint(f, i + 1, j, o.y) - V.C, Jy = S.spherePoint(f, i, j, o.y + 1) - V.C, Jj = S.spherePoint(f, i, j + 1, o.y) - V.C;
  V.invJ = glm::inverse(glm::dmat3(Ji, Jy, Jj));
  return V;
}
// a world point (its flat coordinates) to where it's drawn relative to the camera's block
inline vec3 planetBendCPU(const FrameCtx& fc, const glm::dvec3& p, const PlanetView* v = nullptr) {
  const CubeSphere& S = fc.planet;
  const PlanetView V = v ? *v : planetView(fc);
  double i; const int f = planetFaceOf(S, p.x, i);
  return vec3(V.invJ * (S.spherePoint(f, i, p.z, p.y) - V.C));
}

}  // namespace dq
