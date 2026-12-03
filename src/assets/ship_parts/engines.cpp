// assets/ship_parts/engines.cpp — the engine family (spine modules at the stern), and the cowl over them.
//   engine_room     the reference's 1x1 room core measured (tools/port/ship_parts/engines.py): one mesh inside and out, its
//                   ring outside in the kit's language (module_mesh.h ringOutside), a big rust-framed vent on each flank
//                   with pipes over it, a bulkhead at its fore end with a round doorway (where the hab meets it), its stern
//                   closed with the kit's stern housing behind it; the cowl and the thruster stacks are its mounts.
//                   params: outline, keel, shape, silhouette, frames, grooves, hatches, rails, flankSeed (as hab_core),
//                   vent [z0, z1, y0, y1] (blocks from its fore cell, over the deck), stern [half width, depth]
//   cowl_raked      a mount on an engine section's top: the reference's raked structural piece laid over the roof, its
//                   top rising along a measured profile toward the stern and overhanging what's behind it, its back raked
//                   down to its underside; its sides each one big light slab (the owner's shot), its top in plates, nav
//                   lights at its aft tips. params: profile [[z, height over the roof]...] (blocks, z from the host's fore
//                   cell), hw (its half width)
//   engine_cowled   the owner's example's engine section: taller flanks under a raked cowl that rises over the stern and
//                   overhangs what's mounted aft (the thruster stacks), a big rust-framed vent on each flank with pipes
//                   over it, the stern housing round the drive's nozzles between the stacks.
//                   params: outline, flankTop (the flanks' top, under the cowl), wall (the back wall's outer face),
//                   cowl [z0, yBase, yFront, z1, yTop, zUnder, yUnder], vent [z0, z1, y0, y1], stern [half width, zBack],
//                   flankSeed
#include "assets/ship_parts/families.h"
#include "assets/ship_parts/module_mesh.h"
#include "assets/ship_hull.h"

namespace dq::hull {
namespace {

int M_SLAB = M_LIGHT;   // the cowl's light slab (registered with the family: tools/port/ship_parts/engines.py paints it)

void engineCowled(Builder& b, PartCtx& c) {
  const Outline o = outlineOf(c.p);
  const Section& S = c.host();
  const float xIn = (float)c.placed.def->halfWidth + 0.5f, top = c.num("flankTop", 4.f), wall = c.z0 + c.num("wall", 5.f);
  const auto v = c.nums("vent");
  const bool hasVent = v.size() >= 4;
  const int seed = (int)c.num("flankSeed", 11.f);
  for (int side : {-1, 1}) {
    const float s = (float)side;
    FlankSpec e; e.side = side; e.x = o.x; e.xIn = xIn; e.z0 = S.z0; e.z1 = wall; e.y0 = o.yFoot; e.y1 = top; e.seed = (u32)(seed + (side > 0 ? 1 : 0));
    if (hasVent) e.holes = {{c.z0 + v[0], c.z0 + v[1], v[2], v[3], false}};
    e.lightCols = 0.3f; e.louvreCols = 0.2f; e.screens = false;
    flank(b, e);
    // where the section before steps up to this one's taller flank (under the cowl)
    if (c.index > 0) {
      const Outline& p = c.sections[(size_t)c.index - 1].o;
      if (p.yTop < top) b.tri(vec3(o.x * s, p.yTop, S.z0), vec3(o.x * s, top, S.z0), vec3((o.x - (top - p.yTop)) * s, top, S.z0), M_DARK, -AZ);
    }
    // the back beside the stern housing, and its chine
    b.quad(vec3(xIn * s, o.yFoot, wall), vec3(o.x * s, o.yFoot, wall), vec3(o.x * s, top, wall), vec3(xIn * s, top, wall), M_DARK, AZ);
    b.tri(vec3(xIn * s, o.yKeel + (xIn - o.xb) * (o.yFoot - o.yKeel) / (o.x - o.xb), wall), vec3(o.x * s, o.yFoot, wall), vec3(xIn * s, o.yFoot, wall), M_DARK, AZ);
    // the big vent (the owner's rust-framed grille) on its own backing, pipes over it
    if (hasVent) {
      const float z0 = c.z0 + v[0], z1 = c.z0 + v[1];
      b.quad(vec3(o.x * s, v[2], z0), vec3(o.x * s, v[2], z1), vec3(o.x * s, v[3], z1), vec3(o.x * s, v[3], z0), M_SEAM, AX * s);
      const vec3 U = side < 0 ? AZ : -AZ;
      vent(b, vec3(o.x * s, v[2] + 0.05f, side < 0 ? z0 + 0.05f : z1 - 0.05f), U, AY, AX * s, z1 - z0 - 0.1f, v[3] - v[2] - 0.1f, M_VENT);
      if (b.detail && v[3] + 0.4f < top) pipes(b, vec3((o.x + 0.12f) * s, v[3] + 0.4f, z0 - 0.1f), vec3((o.x + 0.12f) * s, v[3] + 0.4f, z1 - 0.05f), AX * s, 2, 0.09f);
    }
  }
  belly(b, BellySpec{o.xb, o.yKeel, o.x, o.yFoot, S.z0, wall});
  const auto cw = c.nums("cowl");
  if (cw.size() >= 7) {
    CowlSpec k; k.hw = o.x; k.z0 = c.z0 + cw[0]; k.yBase = cw[1]; k.yFront = cw[2]; k.z1 = c.z0 + cw[3]; k.yTop = cw[4]; k.zUnder = c.z0 + cw[5]; k.yUnder = cw[6]; k.slab = M_SLAB;
    cowl(b, k);
  }
  const auto st = c.nums("stern");
  if (st.size() >= 2) stern(b, SternSpec{st[0], o.yKeel, top, wall, c.z0 + st[1]});
}

void engineRoom(Builder& b, PartCtx& c) {
  mshape::Shape S;
  if (!c.p.contains("shape") || !mshape::shapeFrom(c.p["shape"], c.z0, S)) return;
  std::vector<vec2> h;
  if (!mshape::sectionAt(S, (S.zBack() + S.zNose()) * 0.5f, false, h) || h.size() < 5) return;
  const RoomPics& R = roomPics();
  ModuleLook L = roomCoreLook();
  L.inner = {R.deck, R.skirt, R.wall, R.wall, R.upper, R.ceiling};   // (an engine room: plated, no timber)
  L.flange = R.bulkhead;                                               // (its bulkhead's face toward the hab: the hab's back wall)
  moduleMesh(b, S, L);
  RingSpec r = ringSpecOf(c.p, S);
  r.lightCols = 0.1f; r.louvreCols = 0.3f; r.screens = false;
  const auto v = c.nums("vent");
  const bool hasVent = v.size() >= 4;
  if (hasVent) for (int side : {-1, 1}) r.holes.push_back({side, Hole{c.z0 + v[0], c.z0 + v[1], v[2], v[3], false}});
  ringOutside(b, S, r);
  const float x = h[1].x;
  // the big vents (the owner's rust-framed grilles) on their backing, a rust frame round each, pipes over them
  if (hasVent) for (int side : {-1, 1}) {
    const float s = (float)side, z0 = c.z0 + v[0], z1 = c.z0 + v[1];
    b.quad(vec3(x * s, v[2], z0), vec3(x * s, v[2], z1), vec3(x * s, v[3], z1), vec3(x * s, v[3], z0), M_SEAM, AX * s);
    const vec3 U = side < 0 ? AZ : -AZ;
    vent(b, vec3(x * s, v[2] + 0.05f, side < 0 ? z0 + 0.05f : z1 - 0.05f), U, AY, AX * s, z1 - z0 - 0.1f, v[3] - v[2] - 0.1f, M_VENT);
    if (!b.detail) continue;
    const float fr[4][4] = {{z0 - 0.14f, z1 + 0.14f, v[2] - 0.14f, v[2]}, {z0 - 0.14f, z1 + 0.14f, v[3], v[3] + 0.14f}, {z0 - 0.14f, z0, v[2], v[3]}, {z1, z1 + 0.14f, v[2], v[3]}};
    for (const auto& q : fr)   // (its rust frame: a band round it)
      b.plate1(vec3(x * s, q[2], side < 0 ? q[0] : q[1]), U, AY, AX * s, q[1] - q[0], q[3] - q[2], M_BRONZE, 0.1f, 0.03f, M_RIM_DARK);
    if (v[3] + 0.4f < h[3].y) pipes(b, vec3(x * s, v[3] + 0.28f, z0 - 0.1f), vec3(x * s, v[3] + 0.28f, z1 + 0.05f), AX * s, 2, 0.06f);
  }
  // the stern housing behind its closed end, between the stacks
  const auto st = c.nums("stern");
  if (st.size() >= 2) stern(b, SternSpec{st[0], h[0].y + 0.02f, h[3].y, S.zNose() - 0.02f, S.zNose() + st[1]});
  if (b.detail) b.stud(vec3(0, h[0].y, (S.zBack() + S.zNose()) * 0.5f), -AY, AX, 0.16f, 0.16f, 0.06f, M_GLOW_AMBER, 0.04f);   // the belly's beacon
}

// the stern airlock (tools/port/ship_parts/engines.py airlock_stern), the reference's airlock_nesw: the room core measured,
// its shape laid from its stern (the bulkhead the ship's sealed back); its floor open over its fore cells (the hatch:
// deck and belly cut through, the room's width), the ramp hinged across the hatch's back edge and let down forward through
// it under the belly to the ground the gear stands on (its foot about 3 m down: LANDINGRAMP_), a moving part folded up
// level under the floor in flight; hydraulic arms either side of the ramp, the amber lamps of the opening
void airlockStern(Builder& b, PartCtx& c) {
  mshape::Shape S;
  if (!c.p.contains("shape") || !mshape::shapeFrom(c.p["shape"], c.z0, S)) return;
  const auto hz = c.nums("hatch");
  const float za = c.z0 + (hz.size() >= 2 ? hz[0] : 0.f), zb = c.z0 + (hz.size() >= 2 ? hz[1] : 4.f);
  for (int side : {-1, 1}) mshape::openSpan(S, side, za, zb, {0}, true, true);   // (facet 0: the floor's half each side, in and out)
  std::vector<vec2> h;
  if (!mshape::sectionAt(S, (S.zBack() + S.zNose()) * 0.5f, false, h) || h.size() < 5) return;
  const RoomPics& R = roomPics();
  ModuleLook L = roomCoreLook();
  L.inner = {R.deck, R.skirt, R.wall, R.wall, R.upper, R.ceiling};
  L.flange = R.bulkhead;
  moduleMesh(b, S, L);
  RingSpec r = ringSpecOf(c.p, S);
  r.lightCols = 0.25f; r.louvreCols = 0.1f; r.screens = false;
  ringOutside(b, S, r);
  if (b.detail) {
    const float hingeY = -0.14f, halfW = std::max(1.2f, h[0].x - 0.15f);
    RampSpec rs; rs.out = vec3(0, 0, -1); rs.side = 0; rs.w = halfW * 2.f; rs.L = c.num("rampLen", 8.f); rs.thick = 0.17f; rs.rail = 0.f;   // (a flat plate: folded up it is the hatch's floor, flush)
    rs.hinge = vec3(0, hingeY, zb);
    rs.angle = std::asin(std::clamp((hingeY - c.ground - rs.thick) / rs.L, 0.05f, 0.9f));
    Mover mv; mv.name = "ramp"; mv.pivot = rs.hinge; mv.axis = AX; mv.angle = rs.angle; mv.stow = vec3(0);
    mv.t0 = 0.35f; mv.t1 = 1.f;
    const vec3 foot = rs.hinge + vec3(0, -std::sin(rs.angle), -std::cos(rs.angle)) * rs.L;
    mv.hasProbe = true; mv.probe = foot;
    const u8 keep = b.part; b.part = c.mover(mv);
    ramp(b, rs);
    for (float sx : {-1.f, 1.f})   // (the hydraulic arms from the hatch's back corners down to the ramp's middle)
      b.cbox((rs.hinge + vec3(sx * (halfW + 0.12f), -0.4f, -0.5f)), AX, AY, AZ, vec3(0.06f, 0.4f, 0.06f), 0.f, M_DARK);
    b.part = keep;
    c.M.hinge = rs.hinge; c.M.rampAngle = rs.angle; c.M.rampLen = rs.L; c.M.rampSide = 0; c.M.rampDir = vec3(0, 0, -1); c.M.rampFoot = foot;
    for (float sx : {-1.f, 1.f}) b.stud(vec3(sx * (halfW - 0.2f), h[0].y + 0.02f, za + 0.2f), -AY, AX, 0.12f, 0.06f, 0.04f, M_GLOW_AMBER, 0.03f);   // (the opening's lamps)
  }
}

void cowlRaked(Builder& b, PartCtx& c) {
  const Outline o = c.host().o;
  std::vector<vec2> P;   // (z hull, y hull) along its top, fore to aft
  for (const auto& r : c.rows("profile")) if (r.size() >= 2) P.push_back(vec2(c.z0 + r[0], o.yRoof + r[1]));
  if (P.size() < 2) return;
  const float hw = c.num("hw", o.x + 0.2f), ch = 0.22f, yb = o.yTop - 0.02f, xi = hw - ch;
  const float zU = P.back().x - 0.55f;   // (its back raked down and forward to its underside)
  const vec2 F = P.front(), E = P.back();
  // its sides: the profile less the chamfer over a flat foot on the flanks' top, the back raked
  for (float s : {-1.f, 1.f}) {
    std::vector<vec3> V = {vec3(hw * s, yb, F.x), vec3(hw * s, yb, zU)};
    for (size_t i = P.size(); i-- > 0;) V.push_back(vec3(hw * s, P[i].y - ch, P[i].x));
    b.poly(V, M_DARK, AX * s);
  }
  // its top and the chamfers down to its sides, segment by segment; its front; its back; its underside (seen under the overhang)
  for (size_t i = 0; i + 1 < P.size(); i++) {
    const vec2 a = P[i], e = P[i + 1];
    const vec3 up = glm::normalize(vec3(0, e.x - a.x, -(e.y - a.y)));
    b.quad(vec3(-xi, a.y, a.x), vec3(xi, a.y, a.x), vec3(xi, e.y, e.x), vec3(-xi, e.y, e.x), M_MID, up);
    for (float s : {-1.f, 1.f})
      b.quad(vec3(xi * s, a.y, a.x), vec3(xi * s, e.y, e.x), vec3(hw * s, e.y - ch, e.x), vec3(hw * s, a.y - ch, a.x), M_RIM_LIGHT, up + AX * s);
    if (b.detail) {   // the top's plates, a row a side a block long, a light one now and then
      const float L = glm::length(e - a);
      if (L < 0.4f) continue;
      const vec3 o0(0, a.y, a.x), dir = glm::normalize(vec3(0, e.y - a.y, e.x - a.x));
      const int n = std::max(1, (int)std::lround(L));
      for (int side = 0; side < 2; side++) {
        const float x0 = side ? 0.06f : -xi + 0.08f, x1 = side ? xi - 0.08f : -0.06f;
        std::vector<int> mats; for (int k = 0; k < n; k++) mats.push_back((int)(i + k + side) % 5 == 2 ? M_LIGHT : (int)(i + k) % 3 == 1 ? M_PLATE_B : M_PLATE);
        b.plate(o0 + dir * 0.04f + AX * x1, -AX, dir, up, x1 - x0, L - 0.08f, std::max(1, (int)std::lround(x1 - x0)), n, mats.data(), (int)mats.size(), 0.05f);
      }
    }
  }
  b.poly({vec3(-hw, yb, F.x), vec3(hw, yb, F.x), vec3(hw, F.y - ch, F.x), vec3(xi, F.y, F.x), vec3(-xi, F.y, F.x), vec3(-hw, F.y - ch, F.x)}, M_MID_B, -AZ);
  const vec3 nb = glm::normalize(vec3(0, -(E.x - zU), E.y - yb));
  b.poly({vec3(-hw, yb, zU), vec3(hw, yb, zU), vec3(hw, E.y - ch, E.x), vec3(xi, E.y, E.x), vec3(-xi, E.y, E.x), vec3(-hw, E.y - ch, E.x)}, M_MID_B, vec3(0, nb.y, std::fabs(nb.z)));
  b.quad(vec3(-hw, yb, F.x), vec3(hw, yb, F.x), vec3(hw, yb, zU), vec3(-hw, yb, zU), M_DARK, -AY, 0.8f);   // (seen out over the flanks and behind the stern)
  if (!b.detail) return;
  // the raked back: louvres over the drums' heat
  {
    const vec3 V = glm::normalize(vec3(0, E.y - yb, E.x - zU)), N = vec3(0, nb.y, std::fabs(nb.z));
    const float w = 2 * xi - 0.3f, hgt = glm::length(vec3(0, E.y - yb, E.x - zU)) - 0.3f;
    if (hgt > 0.3f) vent(b, vec3(-w * 0.5f, yb, zU) + V * 0.12f + N * 0.01f, AX, V, N, w, hgt, M_LOUVRE);
  }
  // its sides: one big light slab each (the owner's shot), inset from the edges and following the rake, on a bevel
  for (int si : {-1, 1}) {
    const float s = (float)si, in = 0.3f, pr = 0.07f;
    std::vector<vec3> outer, inner;
    const float za = F.x + in, zb = zU - in * 0.5f, ya = yb + in;
    auto topAt = [&](float z) { for (size_t i = 0; i + 1 < P.size(); i++) if (z <= P[i + 1].x) { const float t = (z - P[i].x) / std::max(1e-4f, P[i + 1].x - P[i].x); return P[i].y + (P[i + 1].y - P[i].y) * t; } return P.back().y; };
    std::vector<vec2> O = {{za, ya}, {zb, ya}};
    for (int k = 8; k >= 0; k--) { const float z = za + (zb - za) * (float)k / 8.f; O.push_back({z, std::max(ya + 0.2f, topAt(z) - ch - in)}); }
    vec2 m(0); for (const vec2& q : O) m += q / (float)O.size();
    for (const vec2& q : O) { outer.push_back(vec3((hw + 0.005f) * s, q.y, q.x)); const vec2 t = q + glm::normalize(m - q) * 0.08f; inner.push_back(vec3((hw + pr) * s, t.y, t.x)); }
    b.bands(outer, inner, M_RIM_MID, vec3((hw - 1.f) * s, m.y, m.x), true);
    b.poly(inner, M_SLAB, AX * s);
    navLight(b, vec3(hw * s, E.y - 0.3f, E.x - 0.3f), AX * s, si < 0 ? M_NAV_RED : M_NAV_GREEN);
  }
  navLight(b, vec3(0, E.y, E.x - 0.4f), AY, M_NAV_WHITE);
}

} // namespace

void registerEngineParts() {
  if (M_SLAB == M_LIGHT) M_SLAB = registerHullMaterial("sk_hull_slab", 0x7E8483, MK_FILL);
  registerPartBuilder("engine_room", engineRoom);
  registerPartBuilder("airlock_stern", airlockStern);
  registerPartBuilder("cowl_raked", cowlRaked);
  registerPartBuilder("engine_cowled", engineCowled);
}

} // namespace dq::hull
