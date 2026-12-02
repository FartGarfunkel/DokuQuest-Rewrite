// assets/ship_parts/habs.cpp — the hab family (spine modules: the rooms between the cockpit and the engines).
//   hab_core     the reference's 1x2 room core measured (tools/port/ship_parts/habs.py, tools/port/ship_measure.py): one mesh
//                inside and out lofted through its shape (module_mesh.h), the room an octagon under timber; its outside the
//                reference's ring in the kit's language (ringOutside: plate columns, shoulders, frame rings, grooves, hatch
//                plates, rails); the big octagonal doorway in its port flank near its back with the ramp (a moving part), a
//                bay inside it where the room's curved wall gives way to the doorway's flat reveal; both ends open (the
//                cockpit's and the engine room's bulkheads meet its room).
//                params: outline, keel, shape (gen/module_shape.h), silhouette, frames, grooves, hatches (metres from its
//                back), rails [x, half width, foot] (metres), flankSeed, door [side, z0, z1, aperture height] (blocks from its
//                fore cell), doorThick, doorFoot, doorProud, rampLen
//   hab_portal   the owner's example's body: plated flanks in tall columns, the big octagonal doorway with its ramp (a
//                moving part: let down landed, stowed under the deck in flight), window strips, shoulders, a roof of
//                stepped segments, a mast, the belly's beacon.
//                params: outline, door [side, z0, z1, height] (the doorway's cells: the hull leaves them open), doorThick,
//                windows [[side, z0, z1, y0, y1]...], roofSteps (the spine's segments' heights, fore to aft), roofW (their width), roofEnd (where the
//                roof run stops: the cowl over the engines takes it from there), flankSeed, mast [x, z]
#include "assets/ship_parts/families.h"
#include "assets/ship_parts/module_mesh.h"
#include "assets/ship_hull.h"

namespace dq::hull {
namespace {

// a holo-tube at z (hull space) in the middle of the room: a column of light from the deck up through the roof (up: the
// host's, from its deck to its roof's top) or up out of the room's keel to head height (the room above's): four thin lit
// bars round it and lit rings where it meets the deck and the ceiling
void holoTube(Builder& b, const mshape::Shape& S, float z, bool up) {
  const float r = 0.42f, y0 = up ? 0.f : shapeKeelAt(S, z), y1 = up ? shapeRoofAt(S, z) : 1.9f;
  if (y1 <= y0) return;
  for (int k = 0; k < 4; k++) {
    const float a = (float)k * PI * 0.5f + PI * 0.25f;
    const vec3 p(std::cos(a) * r, 0, z + std::sin(a) * r);
    b.cbox(vec3(p.x, (y0 + y1) * 0.5f, p.z), AX, AY, AZ, vec3(0.03f, (y1 - y0) * 0.5f, 0.03f), 0.f, M_GLOW_AZURE);
  }
  for (float y : up ? std::vector<float>{0.02f, 3.25f} : std::vector<float>{0.02f}) {
    const float yy = up ? y : 0.02f;
    b.drum(vec3(0, yy, z), AY, AZ, 12, {{0.f, r + 0.08f, M_GLOW_AZURE}, {0.03f, r + 0.08f, M_GLOW_AZURE}, {0.03f, r - 0.02f, M_GLOW_AZURE}, {0.f, r - 0.02f, M_GLOW_AZURE}}, -1, -1);
  }
}

void habCore(Builder& b, PartCtx& c) {
  mshape::Shape S;
  if (!c.p.contains("shape") || !mshape::shapeFrom(c.p["shape"], c.z0, S)) return;
  std::vector<vec2> h;
  if (!mshape::sectionAt(S, (S.zBack() + S.zNose()) * 0.5f, false, h) || h.size() < 5) return;
  std::vector<vec2> hi;
  mshape::sectionAt(S, (S.zBack() + S.zNose()) * 0.5f, true, hi);
  // the passages to the rooms branching off it, or to the room it branches off (sim/ship_modules.h ShipBranch): beside, its
  // room's wall left open over the doorway (its skirt and walls) and its flank's columns round a framed doorway through it;
  // a holo-tube between decks drawn as a column of light (assets/ship_parts/habs.cpp holoTube)
  std::vector<std::array<float, 3>> pass;
  for (const json& q : c.p.value("passages", json::array())) if (q.is_array() && q.size() >= 3) pass.push_back({q[0].get<float>(), q[1].get<float>(), q[2].get<float>()});
  for (const auto& q : pass) if (std::fabs(q[0]) == 1.f) mshape::openSpan(S, (int)q[0], q[1], q[2], {1, 2, 3}, false, true);
  moduleMesh(b, S, roomCoreLook());
  RingSpec r = ringSpecOf(c.p, S);
  r.lightCols = 0.12f; r.louvreCols = 0.07f;   // (the cabin's flanks: big plain plates, a light pair or a louvre now and then)
  for (const auto& q : pass) {
    if (std::fabs(q[0]) == 1.f) r.holes.push_back({(int)q[0], Hole{q[1], q[2], 0.f, 2.f, true}});
    else holoTube(b, S, q[1] + 0.5f, q[0] > 0);
  }
  // ---- the doorway: the big octagonal portal in its flank, its frame filling the flank's span it leaves bare
  const auto door = c.nums("door");   // side, z0, z1, the aperture's height
  const bool hasDoor = door.size() >= 4 && hi.size() >= 5;
  DoorSpec d;
  if (hasDoor) {
    d.side = (int)door[0]; d.x = h[1].x; d.xIn = hi[2].x; d.a0 = c.z0 + door[1]; d.a1 = c.z0 + door[2]; d.y1 = door[3];
    d.cutTop = 0.75f; d.cutFoot = 0.22f; d.thick = c.num("doorThick", 0.6f); d.thickFoot = c.num("doorFoot", 0.25f); d.proud = c.num("doorProud", 0.15f);
    d.yF0 = h[1].y; d.yF1 = h[3].y;
    r.holes.push_back({d.side, Hole{d.a0 - d.thick, d.a1 + d.thick, -5.f, 9.f, false}});
  }
  ringOutside(b, S, r);
  // a wide room's frame (the reference's 2x2: four cells, the walls between them gone): a beam down the middle of its
  // ceiling where the cells' walls met, the ring's rib at its middle frame the beam across
  if (c.p.value("centreBeams", false) && hi.size() >= 5) {
    // (its underside and two sides in timber a cell at a time, its top against the ceiling)
    const float y = hi[4].y, w = 0.14f, d = 0.26f, za = std::min(S.zBack(), S.zNose()) + 0.5f, zb = std::max(S.zBack(), S.zNose()) - 0.5f;
    const int t = roomPics().timber;
    platePatch(b, vec3(-w, y - d, za), vec3(w, y - d, za), vec3(w, y - d, zb), vec3(-w, y - d, zb), t, -AY);
    for (float s : {-1.f, 1.f}) platePatch(b, vec3(s * w, y, za), vec3(s * w, y, zb), vec3(s * w, y - d, zb), vec3(s * w, y - d, za), t, vec3(s, 0, 0));
  }
  if (!hasDoor) return;
  doorway(b, d);
  // ---- its bay inside: the room's curved wall gives way over the doorway's span (the shape's igaps) to a flat wall at the
  // room's waist round the aperture, a floor out to it, a ceiling over it where the room's upper chamfer meets it, and the
  // two ends closing the bay against the room's section
  const RoomPics& R = roomPics();
  const float s = (float)d.side, zb0 = d.a0 - d.thick, zb1 = d.a1 + d.thick, xw = d.xIn;
  const vec2 B = hi[0], Sk = hi[1], W = hi[2], H = hi[3], T = hi[4];
  const float yB = std::min(std::max(d.y1 + 0.15f, H.y + 0.3f), T.y - 0.05f), tB = (yB - H.y) / std::max(1e-4f, T.y - H.y), xc = H.x + (T.x - H.x) * tB;   // (the bay's ceiling, where it meets the chamfer)
  const vec3 in(-s, 0, 0);
  {   // the flat wall round the aperture (the doorway's reveal runs out from it), in plates a cell each
    auto P = [&](float z, float y) { return vec3(xw * s, y, z); };
    // round the octagon: above it to the bay's ceiling, and either side down to the floor
    platePatch(b, P(zb0, yB), P(zb1, yB), P(zb1, d.y1), P(zb0, d.y1), R.wall, in);
    platePatch(b, P(zb0, d.y1), P(d.a0, d.y1), P(d.a0, 0.f), P(zb0, 0.f), R.skirt, in);
    platePatch(b, P(d.a1, d.y1), P(zb1, d.y1), P(zb1, 0.f), P(d.a1, 0.f), R.skirt, in);
    // the octagon's cut corners, filled from the rectangle's corners
    b.tri(P(d.a0, d.y1), P(d.a0 + d.cutTop, d.y1), P(d.a0, d.y1 - d.cutTop), R.bulkhead, in);
    b.tri(P(d.a1, d.y1), P(d.a1, d.y1 - d.cutTop), P(d.a1 - d.cutTop, d.y1), R.bulkhead, in);
    b.tri(P(d.a0, 0.f), P(d.a0, d.cutFoot), P(d.a0 + d.cutFoot, 0.f), R.bulkhead, in);
    b.tri(P(d.a1, 0.f), P(d.a1 - d.cutFoot, 0.f), P(d.a1, d.cutFoot), R.bulkhead, in);
  }
  // its floor out to the wall (the room's deck carried to the threshold), its ceiling, and its two ends against the room
  platePatch(b, vec3((B.x - 0.06f) * s, 0.002f, zb0), vec3(xw * s, 0.002f, zb0), vec3(xw * s, 0.002f, zb1), vec3((B.x - 0.06f) * s, 0.002f, zb1), R.deck, AY);   // (over the room's deck's edge a little: no crack where they meet)
  platePatch(b, vec3(xc * s, yB, zb0), vec3(xw * s, yB, zb0), vec3(xw * s, yB, zb1), vec3(xc * s, yB, zb1), R.ceiling, -AY);
  for (float e : {-1.f, 1.f}) {
    const float z = e < 0 ? zb0 : zb1;
    const vec3 f(0, 0, -e);   // (facing into the bay)
    static const int plates = registerHullMaterial("sk_skin_upper_m", 0x6E6862, MK_FILL);   // (the room's plates laid by position)
    b.poly({vec3(B.x * s, 0.f, z), vec3(xw * s, 0.f, z), vec3(xw * s, W.y, z), vec3(W.x * s, W.y, z), vec3(Sk.x * s, Sk.y, z)}, plates, f);
    b.poly({vec3(H.x * s, H.y, z), vec3(xw * s, H.y, z), vec3(xw * s, yB, z), vec3(xc * s, yB, z)}, plates, f);
  }
  // the chamfer over the bay (the room's facet from the bay's ceiling up to the ceiling's edge), over the gap's span
  platePatch(b, vec3(xc * s, yB, zb0), vec3(xc * s, yB, zb1), vec3(T.x * s, T.y, zb1), vec3(T.x * s, T.y, zb0), R.timber, vec3(-s, -1.f, 0.f));
  if (b.detail) {   // a warm light strip along the bay's ceiling edge
    b.quad(vec3((xw - 0.05f) * s, yB - 0.01f, zb0 + 0.1f), vec3((xw - 0.25f) * s, yB - 0.01f, zb0 + 0.1f), vec3((xw - 0.25f) * s, yB - 0.01f, zb1 - 0.1f), vec3((xw - 0.05f) * s, yB - 0.01f, zb1 - 0.1f), M_GLOW_AMBER, -AY);
  }
  // ---- the ramp, let down from the doorway's sill to the ground the legs stand on (the full model only: it moves)
  if (b.detail) {
    const float hingeY = -0.2f;   // (just under the threshold, in the frame's foot)
    RampSpec rs; rs.side = d.side; rs.w = d.a1 - d.a0 + 0.4f; rs.L = c.num("rampLen", 4.f); rs.thick = 0.16f; rs.rail = 0.15f;
    rs.hinge = vec3(s * (d.x + d.proud), hingeY, (d.a0 + d.a1) * 0.5f);
    rs.angle = std::asin(std::clamp((hingeY - c.ground - rs.thick) / rs.L, 0.f, 0.9f));
    Mover mv; mv.name = "ramp"; mv.pivot = rs.hinge; mv.axis = AZ; mv.angle = s * rs.angle; mv.stow = vec3(-s * rs.L, 0, 0);
    mv.t0 = 0.35f; mv.t1 = 1.f;
    const vec3 foot = rs.hinge + vec3(s * std::cos(rs.angle), -std::sin(rs.angle), 0) * rs.L;
    mv.hasProbe = true; mv.probe = foot;
    const u8 keep = b.part; b.part = c.mover(mv);
    ramp(b, rs);
    b.part = keep;
    c.M.hinge = rs.hinge; c.M.rampAngle = rs.angle; c.M.rampLen = rs.L; c.M.rampSide = rs.side; c.M.rampFoot = foot;
    b.stud(vec3(0, h[0].y, (S.zBack() + S.zNose()) * 0.5f), -AY, AX, 0.16f, 0.16f, 0.06f, M_GLOW_AMBER, 0.04f);   // the belly's beacon
  }
}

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
  registerPartBuilder("hab_core", habCore);
  registerPartBuilder("hab_portal", habPortal);
}

} // namespace dq::hull
