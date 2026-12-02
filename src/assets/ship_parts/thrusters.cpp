// assets/ship_parts/thrusters.cpp — the thruster family (mounts on a spine module's side).
//   thrusters_stack3   the owner's example's engines: drums stacked up the side, each a front cap, a bright glow ring near
//                      the front and a thin one aft, a bell with its white-hot throat, the plume behind (drawn while the
//                      drive burns: idle once it's mended, full under way).
//                      params: x (the drums' axis out from the middle line), y0 (the lowest's axis), pitch, r, z0, z1
//                      (from the host's fore cell), n, plume (its length)
#include "assets/ship_parts/families.h"

namespace dq::hull {
namespace {

void thrusterStack(Builder& b, PartCtx& c) {
  ThrusterSpec t;
  t.x = c.num("x", 4.85f) * (float)(c.side ? c.side : 1); t.y0 = c.num("y0", -0.1f); t.pitch = c.num("pitch", 1.5f); t.r = c.num("r", 0.74f);
  t.z0 = c.z0 + c.num("z0", 2.5f); t.z1 = c.z0 + c.num("z1", 6.9f); t.n = (int)c.num("n", 3.f); t.plumeLen = b.detail ? c.num("plume", 3.8f) : 0.f;
  thrusters(b, t);
}

} // namespace

void registerThrusterParts() {
  registerPartBuilder("thrusters_stack3", thrusterStack);
}

} // namespace dq::hull
