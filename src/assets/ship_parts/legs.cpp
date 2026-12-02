// assets/ship_parts/legs.cpp — the landing gear family (mounts under a spine module).
//   legs_squat   short struts on wide pads, a pair (mirrored either side) at each place: landed they hold the belly half
//                a block off the ground; in flight they draw up under the belly (a moving part, first in the landing).
//                params: at [[x, z]...] (from the host's fore cell; each mirrored to both sides), ground (where they stand
//                the ship, hull space y)
#include "assets/ship_parts/families.h"

namespace dq::hull {
namespace {

void legsSquat(Builder& b, PartCtx& c) {
  if (!b.detail) return;   // (the far silhouette leaves the gear out)
  const Outline o = c.host().o;
  const float ground = c.num("ground", c.ground), lift = std::max(0.f, o.yKeel - ground - 0.15f);
  Mover mv; mv.name = "legs"; mv.stow = vec3(0, lift, 0); mv.t0 = 0.f; mv.t1 = 0.35f;
  const auto at = c.rows("at");
  if (!at.empty() && at[0].size() >= 2) { mv.hasProbe = true; mv.probe = vec3(at[0][0], ground, c.z0 + at[0][1]); }
  const u8 keep = b.part;
  b.part = c.mover(mv);
  for (const auto& a : at) if (a.size() >= 2) for (float s : {-1.f, 1.f}) leg(b, a[0] * s, c.z0 + a[1], o.yKeel, ground);
  b.part = keep;
}

} // namespace

void registerLegParts() {
  registerPartBuilder("legs_squat", legsSquat);
}

} // namespace dq::hull
