// assets/ship_parts/legs.cpp — the landing gear family (mounts under a spine module). Every kind is a moving part: built
// landed, standing the ship on the ground at `ground` (hull space y); in flight it draws up under the belly (the first thing
// to move in a landing). Each [x, z] in "at" (from the host's fore cell) is a pair, mirrored to both sides.
//   legs_squat     short struts on wide pads, a white light on each pad (the scout's)
//   legs_crawler   a mount plate in a rail frame, a column, splayed hydraulic arms onto a wide ribbed crawler foot;
//                  telescopes up in flight
//   legs_pods      a wedge plate carrying two round ribbed pod feet; the pods draw up into it in flight
//   legs_wheels    angled struts on round tyred pads with guard bars; each side's fold in and up in flight
#include "assets/ship_parts/families.h"

namespace dq::hull {
namespace {

struct GearCtx { Outline o; float ground, lift; std::vector<std::vector<float>> at; };
GearCtx gearOf(PartCtx& c) {
  GearCtx g{c.host().o, c.num("ground", c.ground), 0.f, c.rows("at")};
  g.o.yKeel = c.num("keel", g.o.yKeel);   // (a mount under a narrower part of its host: its own keel there)
  g.lift = std::max(0.f, g.o.yKeel - g.ground - 0.15f);
  return g;
}
// the gear as one moving part drawn up by `lift` (its probe under the first pair); under a shallow hull (a module drawn as
// one mesh: its floor just over its keel) where that would raise it into the room, it swings up aft about its mounts
// instead, to lie along under the belly
u8 drawnUp(PartCtx& c, const GearCtx& g, const char* name, float lift) {
  Mover mv; mv.name = name; mv.stow = vec3(0, lift, 0); mv.t0 = 0.f; mv.t1 = 0.35f;
  const float room = -0.05f - g.o.yKeel;   // (how far it may rise before its top meets the floor)
  if (lift > room + 1e-3f && !g.at.empty() && g.at[0].size() >= 2) {
    mv.pivot = vec3(0, g.o.yKeel - 0.1f, c.z0 + g.at[0][1]); mv.axis = AX; mv.angle = -PI * 0.5f; mv.stow = vec3(0, std::max(0.f, room), 0);
  }
  if (!g.at.empty() && g.at[0].size() >= 2) { mv.hasProbe = true; mv.probe = vec3(g.at[0][0], g.ground, c.z0 + g.at[0][1]); }
  return c.mover(mv);
}

void legsSquat(Builder& b, PartCtx& c) {
  if (!b.detail) return;   // (the far silhouette leaves the gear out)
  const GearCtx g = gearOf(c);
  const u8 keep = b.part;
  b.part = drawnUp(c, g, "legs", g.lift);
  for (const auto& a : g.at) if (a.size() >= 2) for (float s : {-1.f, 1.f}) leg(b, a[0] * s, c.z0 + a[1], g.o.yKeel, g.ground);
  b.part = keep;
}

void legsCrawler(Builder& b, PartCtx& c) {
  if (!b.detail) return;
  const GearCtx g = gearOf(c);
  const u8 keep = b.part;
  b.part = drawnUp(c, g, "legs", g.lift);
  const float yb = g.o.yKeel, h = yb - g.ground;
  for (const auto& a : g.at) if (a.size() >= 2) for (float s : {-1.f, 1.f}) {
    const float x = a[0] * s, z = c.z0 + a[1];
    // the mount plate in its rail frame, against the belly
    b.cbox(vec3(x, yb - 0.08f, z), AX, AZ, -AY, vec3(0.55f, 0.7f, 0.08f), 0.08f, M_DARK, M_DARK, false);
    for (float dz : {-0.62f, 0.62f}) b.cbox(vec3(x, yb - 0.2f, z + dz), AX, AY, AZ, vec3(0.5f, 0.05f, 0.05f), 0.02f, M_RIM_LIGHT, M_RIM_LIGHT, true);
    // the column and its splayed hydraulic arms (fore and aft) down to the foot
    b.cbox(vec3(x, yb - h * 0.45f, z), AX, AZ, AY, vec3(0.13f, 0.13f, h * 0.35f), 0.04f, M_MID, M_MID, false);
    for (float dz : {-1.f, 1.f}) {
      const vec3 top(x, yb - 0.15f, z + dz * 0.18f), bot(x, g.ground + 0.22f, z + dz * 0.5f);
      b.drum(top, bot - top, AX, 6, {{0.f, 0.05f, M_RIM_LIGHT}, {glm::length(bot - top), 0.05f, M_RIM_LIGHT}}, M_DARK, M_DARK);
    }
    // the crawler foot: a long low box, ribs across its top, a light at its front
    b.cbox(vec3(x, g.ground + 0.1f, z), AX, AY, AZ, vec3(0.32f, 0.1f, 0.75f), 0.05f, M_DARK, M_RIM_DARK, true);
    for (int r = -2; r <= 2; r++) b.stud(vec3(x, g.ground + 0.2f, z + r * 0.28f), AY, AX, 0.3f, 0.04f, 0.04f, M_RIM_MID);
    b.stud(vec3(x, g.ground + 0.1f, z - 0.75f), -AZ, AX, 0.12f, 0.03f, 0.02f, M_NAV_WHITE);
  }
  b.part = keep;
}

void legsPods(Builder& b, PartCtx& c) {
  if (!b.detail) return;
  const GearCtx g = gearOf(c);
  const float yb = g.o.yKeel, h = yb - g.ground, r = std::min(0.45f, h * 0.75f);
  for (const auto& a : g.at) if (a.size() >= 2) {
    const float z = c.z0 + a[1], w = a[0];
    // the wedge plate across under the belly (fixed), its sloped ends lit along the edge
    b.cbox(vec3(0, yb - 0.09f, z), AX, AZ, -AY, vec3(w + 0.2f, 0.45f, 0.09f), 0.08f, M_DARK, M_MID_B, false);
    const u8 keep = b.part;
    b.part = drawnUp(c, g, "legs", h - 0.2f);
    for (float s : {-1.f, 1.f}) {   // a round pod foot a side: a ribbed loft narrowing to its pad
      const vec3 top(w * s, yb - 0.15f, z);
      b.drum(top, -AY, AZ, 10, {{0.f, r * 0.7f, M_DARK}, {0.f, r, M_RIM_DARK}, {h * 0.3f, r, M_DRUM}, {h * 0.3f, r * 0.92f, M_DRUM}, {h * 0.55f, r * 0.92f, M_DRUM},
                                 {h * 0.55f, r * 0.84f, M_DRUM}, {h - 0.15f, r * 0.7f, M_DARK}, {h - 0.15f, r * 0.8f, M_RIM_DARK}}, -1, M_DARK);
      b.stud(top - AY * (h - 0.3f) + AX * (r * 0.8f * s), AX * s, AZ, 0.08f, 0.04f, 0.02f, M_NAV_WHITE);
    }
    b.part = keep;
  }
}

void legsWheels(Builder& b, PartCtx& c) {
  if (!b.detail) return;
  const GearCtx g = gearOf(c);
  const float yb = g.o.yKeel, h = yb - g.ground, r = std::min(0.32f, h * 0.55f);
  for (float s : {-1.f, 1.f}) {
    // a side's struts fold in and up about their mount (along z) in flight
    Mover mv; mv.name = s < 0 ? "legs_port" : "legs_starboard"; mv.axis = AZ; mv.t0 = 0.f; mv.t1 = 0.35f;
    if (!g.at.empty() && g.at[0].size() >= 2) { mv.pivot = vec3((g.at[0][0] - 0.5f) * s, yb - 0.05f, 0); mv.hasProbe = true; mv.probe = vec3(g.at[0][0] * s, g.ground, c.z0 + g.at[0][1]); }
    mv.angle = 1.25f * s;   // (the arm points out and down: it swings up, the pad tucking in under the chine)
    const u8 keep = b.part;
    b.part = c.mover(mv);
    for (const auto& a : g.at) if (a.size() >= 2) {
      const float x = a[0] * s, z = c.z0 + a[1];
      const vec3 m((a[0] - 0.5f) * s, yb - 0.05f, z), f(x, g.ground + r, z);
      b.cbox(m, AX, AZ, -AY, vec3(0.22f, 0.3f, 0.06f), 0.05f, M_DARK, M_DARK, false);                     // the knuckle
      b.drum(m, f - m, AZ, 6, {{0.f, 0.09f, M_MID}, {glm::length(f - m), 0.08f, M_MID}}, M_DARK, M_DARK);   // the strut
      b.drum(f - AZ * 0.16f, AZ, AY, 10, {{0.f, r * 0.55f, M_DARK}, {0.f, r, M_DRUM}, {0.32f, r, M_DRUM}, {0.32f, r * 0.55f, M_DARK}}, M_RIM_DARK, M_RIM_DARK);   // the tyred pad
      b.cbox(f + AY * (r + 0.05f), AX, AY, AZ, vec3(0.06f, 0.03f, 0.3f), 0.01f, M_RIM_LIGHT, M_RIM_LIGHT, true);   // its guard bar
      b.stud(f + AX * ((r * 0.2f) * s) - AZ * 0.17f, -AZ, AX, 0.05f, 0.05f, 0.02f, M_NAV_WHITE);
    }
    b.part = keep;
  }
}

} // namespace

void registerLegParts() {
  registerPartBuilder("legs_squat", legsSquat);
  registerPartBuilder("legs_crawler", legsCrawler);
  registerPartBuilder("legs_pods", legsPods);
  registerPartBuilder("legs_wheels", legsWheels);
}

} // namespace dq::hull
