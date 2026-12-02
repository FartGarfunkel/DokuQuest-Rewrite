// assets/ship_parts/wings.cpp — the wing family (mounts on a spine module's side).
//   wing_swept   a chunky swept plate low on the side strip: a fairing at its root, raised plates on its top, a lit
//                leading edge, a tip pod with a fin, its nav light (red to port, green to starboard) and a white tail light.
//                params: x (its root out from the middle line), y, z0, z1 (the root's chord, from the host's fore cell),
//                span, tz0, tz1 (the tip's chord), droop, thick, tipThick
#include "assets/ship_parts/families.h"

namespace dq::hull {
namespace {

void wingSwept(Builder& b, PartCtx& c) {
  WingSpec w;
  w.side = c.side ? c.side : -1;
  w.x = c.num("x", 4.75f); w.y = c.num("y", -1.2f); w.z0 = c.z0 + c.num("z0", -2.6f); w.z1 = c.z0 + c.num("z1", 5.f);
  w.span = c.num("span", 4.f); w.tz0 = c.z0 + c.num("tz0", 2.3f); w.tz1 = c.z0 + c.num("tz1", 4.9f);
  w.droop = c.num("droop", 0.18f); w.thick = c.num("thick", 0.64f); w.tipThick = c.num("tipThick", 0.3f);
  wing(b, w);
}

} // namespace

void registerWingParts() {
  registerPartBuilder("wing_swept", wingSwept);
}

} // namespace dq::hull
