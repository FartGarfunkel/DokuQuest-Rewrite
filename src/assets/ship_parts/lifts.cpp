// assets/ship_parts/lifts.cpp — the lift family (mounts under a spine module): a second way in. A platform set flush in
// a framed well in the belly; landed it lowers to the ground on telescoping rams at its corners (with the ramp, after the
// gear), in flight it's drawn up flush. (A real way in needs a floor hatch in the cells over it: the interior's part.)
//   lift_platform   params: at [x, z] (its middle, from the host's fore cell), size (its side), ground (where it stops;
//                   default the gear's)
#include "assets/ship_parts/families.h"

namespace dq::hull {
namespace {

void liftPlatform(Builder& b, PartCtx& c) {
  const Outline o = c.host().o;
  const auto at = c.nums("at");
  const float x = at.size() >= 2 ? at[0] : 0.f, z = c.z0 + (at.size() >= 2 ? at[1] : 4.f), hs = c.num("size", 2.4f) * 0.5f;
  const float yb = o.yKeel, ground = c.num("ground", c.ground), drop = yb - ground - 0.12f;
  // the well's frame in the belly: a light bevelled ring round a dark recess (fixed)
  const float fw = 0.18f;
  const vec3 cw(x, yb, z);
  b.quad(cw + vec3(-hs, 0.02f, -hs), cw + vec3(hs, 0.02f, -hs), cw + vec3(hs, 0.02f, hs), cw + vec3(-hs, 0.02f, hs), M_SEAM, -AY);   // (the recess)
  for (int e = 0; e < 4; e++) {
    const float a = e * PI * 0.5f;
    const vec3 u(std::cos(a), 0, std::sin(a)), v(-u.z, 0, u.x);   // (out from the middle; along the edge)
    const vec3 mid = cw + u * (hs + fw * 0.5f);
    b.cbox(mid - AY * 0.04f, v, u, AY, vec3(hs + fw, fw * 0.5f, 0.04f), 0.02f, M_RIM_LIGHT, M_RIM_LIGHT, true);
  }
  if (!b.detail) return;
  // the platform and the rams' lower stages: down `drop` landed, flush in the well in flight
  Mover mv; mv.name = "lift"; mv.stow = vec3(0, drop, 0); mv.t0 = 0.35f; mv.t1 = 1.f; mv.hasProbe = true; mv.probe = vec3(x, ground, z);
  Mover mu = mv; mu.name = "lift_rams"; mu.stow = vec3(0, drop * 0.5f, 0); mu.hasProbe = false;
  const u8 keep = b.part;
  b.part = c.mover(mv);
  const float py = ground + 0.12f;   // (the platform's top, landed)
  const vec3 pc(x, py - 0.06f, z);
  b.cbox(pc, AX, AZ, AY, vec3(hs - 0.06f, hs - 0.06f, 0.06f), 0.05f, M_DARK, M_TREAD, true);   // the deck plate, a tread on top
  for (float s : {-1.f, 1.f}) {   // its rails along two sides, amber corner markers
    b.cbox(vec3(x + (hs - 0.12f) * s, py + 0.35f, z), AX, AY, AZ, vec3(0.03f, 0.03f, hs - 0.15f), 0.01f, M_RIM_LIGHT, M_RIM_LIGHT, true);
    for (float t : {-1.f, 1.f}) b.cbox(vec3(x + (hs - 0.12f) * s, py + 0.18f, z + (hs - 0.15f) * t), AX, AZ, AY, vec3(0.03f, 0.03f, 0.18f), 0.01f, M_RIM_LIGHT, M_RIM_LIGHT, false);
    for (float t : {-1.f, 1.f}) b.stud(vec3(x + (hs - 0.2f) * s, py, z + (hs - 0.2f) * t), AY, AX, 0.05f, 0.05f, 0.015f, M_GLOW_AMBER);
  }
  for (float sx : {-1.f, 1.f}) for (float sz : {-1.f, 1.f})   // the rams' lower stages, from the platform's corners up
    b.drum(vec3(x + (hs - 0.1f) * sx, py, z + (hs - 0.1f) * sz), AY, AZ, 6, {{0.f, 0.05f, M_RIM_LIGHT}, {drop * 0.5f, 0.05f, M_RIM_LIGHT}}, -1, M_DARK);
  b.part = c.mover(mu);   // the rams' upper stages, half way
  for (float sx : {-1.f, 1.f}) for (float sz : {-1.f, 1.f})
    b.drum(vec3(x + (hs - 0.1f) * sx, py + drop * 0.5f - 0.05f, z + (hs - 0.1f) * sz), AY, AZ, 6, {{0.f, 0.075f, M_MID}, {drop * 0.5f + 0.1f, 0.075f, M_MID}}, M_DARK, M_DARK);
  b.part = keep;
  b.stud(cw + vec3(0, 0, -hs - fw - 0.05f), -AY, AX, 0.25f, 0.04f, 0.03f, M_GLOW_AMBER);   // the well's lamp
}

} // namespace

void registerLiftParts() {
  registerPartBuilder("lift_platform", liftPlatform);
}

} // namespace dq::hull
