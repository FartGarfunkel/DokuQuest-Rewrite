// assets/ship_parts/habs.cpp — the hab family (spine modules: the rooms between the cockpit and the engines).
//   hab_portal   the owner's example's body: plated flanks in tall columns, the big octagonal doorway with its ramp (a
//                moving part: let down landed, stowed under the deck in flight), window strips, shoulders, a roof of
//                stepped segments, a mast, the belly's beacon.
//                params: outline, door [side, z0, z1, height] (the doorway's cells: the hull leaves them open), doorThick,
//                windows [[side, z0, z1, y0, y1]...], roofSteps (the spine's segments' heights, fore to aft), roofW (their width), roofEnd (where the
//                roof run stops: the cowl over the engines takes it from there), flankSeed, mast [x, z]
#include "assets/ship_parts/families.h"
#include "assets/ship_hull.h"

namespace dq::hull {
namespace {

void habPortal(Builder& b, PartCtx& c) {
  const Outline o = outlineOf(c.p);
  const Section& S = c.host();
  const float xIn = (float)c.placed.def->halfWidth + 0.5f;
  const auto door = c.nums("door");   // side, z0, z1, height
  const bool hasDoor = door.size() >= 4;
  DoorSpec d{hasDoor ? (int)door[0] : -1, o.x, xIn, hasDoor ? c.z0 + door[1] : 0.f, hasDoor ? c.z0 + door[2] : 0.f, hasDoor ? door[3] : 3.f, 1.f, 0.3f,
             c.num("doorThick", 1.f), 0.35f, o.yFoot, o.yTop};
  const int seed = (int)c.num("flankSeed", 7.f);
  for (int side : {-1, 1}) {
    FlankSpec f; f.side = side; f.x = o.x; f.xIn = xIn; f.z0 = S.z0; f.z1 = S.z1; f.y0 = o.yFoot; f.y1 = o.yTop;
    f.seed = (u32)(seed + (side > 0 ? 1 : 0));
    if (hasDoor && side == d.side) f.holes.push_back({d.a0 - d.thick, d.a1 + d.thick, -5.f, 9.f, false});   // (the doorway's frame fills it)
    for (const auto& w : c.rows("windows")) if (w.size() >= 5 && (int)w[0] == side) f.holes.push_back({c.z0 + w[1], c.z0 + w[2], w[3], w[4], true});
    flank(b, f);
    ShoulderSpec sh; sh.side = side; sh.x = o.x; sh.yTop = o.yTop; sh.xr = o.xr; sh.yRoof = o.yRoof; sh.z0 = S.z0; sh.z1 = S.z1; sh.seed = (u32)(seed / 2 + (side > 0 ? 1 : 0));
    shoulder(b, sh);
  }
  belly(b, BellySpec{o.xb, o.yKeel, o.x, o.yFoot, S.z0, S.z1});
  if (hasDoor) doorway(b, d);
  // (the roof run stops at roofEnd where an engine section follows, its cowl reaching forward over the end; else it runs on
  // to the section's end, to meet whatever joins it)
  const bool cowlAft = c.index + 1 < (int)c.sections.size() && c.sections[(size_t)c.index + 1].def && c.sections[(size_t)c.index + 1].def->kind == "engine";
  RoofSpec r{o.xr, o.yRoof, S.z0, cowlAft ? c.z0 + c.num("roofEnd", S.z1 - S.z0) : S.z1, c.nums("roofSteps"), c.num("roofW", 6.4f), (u32)seed / 2 + 2};
  if (r.steps.empty()) r.steps = {0.3f};
  roofRun(b, r);
  if (b.detail) {
    const auto m = c.nums("mast");
    if (m.size() >= 2) mast(b, vec3(m[0], o.yRoof + 0.05f, c.z0 + m[1]), 1.3f);
    b.stud(vec3(0, o.yKeel, (S.z0 + S.z1) * 0.5f), -AY, AX, 0.18f, 0.18f, 0.08f, M_GLOW_AMBER, 0.05f);   // the belly's beacon
  }
  // the ramp, let down from the doorway's sill to the ground the legs stand on (the full model only: it moves)
  if (hasDoor && b.detail) {
    const float hingeY = -0.3f;   // (just under the threshold: its slot there)
    RampSpec rs; rs.side = d.side; rs.w = d.a1 - d.a0 + 0.4f; rs.L = c.num("rampLen", 3.6f); rs.thick = 0.17f; rs.rail = 0.16f;
    rs.hinge = vec3((float)d.side * (o.x + d.proud), hingeY, (d.a0 + d.a1) * 0.5f);
    rs.angle = std::asin(std::clamp((hingeY - c.ground - rs.thick) / rs.L, 0.f, 0.9f));
    Mover mv; mv.name = "ramp"; mv.pivot = rs.hinge; mv.axis = AZ; mv.angle = (float)d.side * rs.angle; mv.stow = vec3(-(float)d.side * rs.L, 0, 0);
    mv.t0 = 0.35f; mv.t1 = 1.f;
    const vec3 foot = rs.hinge + vec3((float)d.side * std::cos(rs.angle), -std::sin(rs.angle), 0) * rs.L;
    mv.hasProbe = true; mv.probe = foot;
    const u8 keep = b.part; b.part = c.mover(mv);
    ramp(b, rs);
    b.part = keep;
    c.M.hinge = rs.hinge; c.M.rampAngle = rs.angle; c.M.rampLen = rs.L; c.M.rampSide = rs.side; c.M.rampFoot = foot;
  }
}

} // namespace

void registerHabParts() {
  registerPartBuilder("hab_portal", habPortal);
}

} // namespace dq::hull
