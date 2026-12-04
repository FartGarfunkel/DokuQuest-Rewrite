// sim/sphere_carry.cpp — see sphere_carry.h.
#include "sim/sphere_carry.h"
#include "sim/entity.h"
#include "sim/physics.h"
#include "world/world.h"
#include <cmath>

namespace dq {

bool sphereCarry(const World& w, Entity& e) { return sphereCarry(w.sphere, e); }
bool sphereCarry(const CubeSphere& S, Entity& e) {
  if (S.chunks <= 0 || S.inFace((int)std::floor(e.pos.x), (int)std::floor(e.pos.z))) return false;
  const glm::dvec3 p(e.pos);
  const glm::dmat3 Jo = S.frameAt(p);
  const glm::dvec3 q = S.flatOf(S.spaceOf(p));
  const glm::dmat3 M = glm::inverse(S.frameAt(q)) * Jo;   // a step here, as the new face's cells take it
  const vec3 np = vec3(q);
  e.prevPos += np - e.pos;
  e.pos = np;
  e.vel = vec3(M * glm::dvec3(e.vel));
  const glm::dvec3 fw = M * glm::dvec3(lookVector(e.yaw, 0));
  const float ny = (float)std::atan2(-fw.x, -fw.z), d = ny - e.yaw;
  e.yaw = ny; e.prevYaw += d; e.bodyYaw += d;
  return true;
}

}  // namespace dq
