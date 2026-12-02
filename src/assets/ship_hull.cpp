// assets/ship_hull.cpp — see ship_hull.h. The scout (gen/ship_designs.cpp "scout"), its outside assembled from the
// ship-parts kit (assets/ship_parts.h) over its three sections, built round its cells:
//   the deck's frame under it all (no keel: it sits low); walls x -4..4 (their outer faces at +-4.5 in hull space)
//   cockpit  z -10..-4: the canopy bay's glass (x -3..3, z -10..-7), the bridge behind (walls z -8..-4, roof at the
//            deck + 3), a glass strip along both sides (z -8..-6, the deck + 2)
//   hab      z -3..5: the main room with the big doorway in the port flank (z -2..1, three high, its top corners cut),
//            a window strip in the starboard flank (z -1..1, the deck + 2)
//   engine   z 6..10: a block taller (roof at the deck + 4), the back wall at z 10, the drive nozzles behind at z 11
// Hull space: x from the middle line (port -x), y from the deck you stand on, z along; the design's own space is x + 0.5,
// y + SHIP_DECK_Y, z.
// The owner's landed ship, front to back (docs/research/CORVETTE_PARTS_NOTES.md): a long glazed canopy lower and narrower
// than the body; the body's flank in plate columns round the big octagonal doorway, its roof a row of stepped segments;
// the engine section under a raked cowl that rises over the stern and overhangs three glowing thruster drums a side.
// Landed (ground under the ramp) the ramp lets down short and wide from the doorway's sill; the legs hold the belly just
// off the ground.
#include "assets/ship_hull.h"
#include "gen/canopy_bay.h"
#include "gen/ship_realm.h"
#include <map>
#include <mutex>

namespace dq::hull {

size_t Model::triangles() const { size_t n = 0; for (const Quad& q : quads) if (q.part != P_PLUME) n += q.tri() ? 1 : 2; return n; }
size_t Model::farTriangles() const { size_t n = 0; for (const Quad& q : far) n += q.tri() ? 1 : 2; return n; }

namespace {

// ---------------------------------------------------------------- the scout's measures (hull space)
constexpr float KEEL = -1.35f;                  // the belly's underside (the deck's frame is -1..0)
constexpr float GROUND = -1.95f;                // where the legs stand it, landed
constexpr float RAMP_HINGE_Y = -0.3f;           // the ramp's hinge: just under the threshold (its slot there)
// the sections' outlines (the cockpit narrower and lower than the body)
const Outline COCKPIT{4.45f, KEEL, 4.65f, -1.0f, 3.8f, 4.3f, 4.15f};
const Outline BODY{4.45f, KEEL, 5.0f, -0.6f, 3.6f, 4.0f, 4.6f};
constexpr float Z_COCKPIT = -8.f, Z_HAB = -3.f, Z_ENGINE = 6.f, Z_STERN = 11.f;

void buildScout(std::vector<Quad>& out, bool detail, Model* M) {
  Builder b(out);
  b.detail = detail;
  // ---- the cockpit: the glazed canopy round the bay, its flanks (the side glass strips), its belly
  CanopySpec cs; cs.zBay = -9.5f; cs.zFront = Z_COCKPIT; cs.z1 = Z_HAB; cs.xSide = COCKPIT.x; cs.xIn = 4.5f; cs.yRoof = COCKPIT.yRoof;
  cs.yFoot = COCKPIT.yFoot; cs.yKeel = KEEL;
  cs.panes = {{-8.f, -4.f, 1.f, 2.f, true}, {-8.f, -5.f, 2.f, 3.f, true}};   // (the side glass: cells z -8..-5 at the deck + 1, z -8..-6 at + 2)
  cs.rx = 1.5f; cs.rz0 = -6.f; cs.rz1 = -4.f; cs.yGlass = 4.f;            // (the roof panes: cells x -1..1, z -6..-5 at the deck + 3)
  canopy(b, cs);
  belly(b, BellySpec{COCKPIT.xb, KEEL, COCKPIT.x, COCKPIT.yFoot, Z_COCKPIT - 0.15f, Z_HAB});
  // ---- the step up from the cockpit to the body: its front ring
  ringFace(b, Z_HAB, BODY, COCKPIT, -1.f);
  // ---- the body (the hab and the engine section under one belly)
  belly(b, BellySpec{BODY.xb, KEEL, BODY.x, BODY.yFoot, Z_HAB, Z_STERN});
  const DoorSpec door{-1, BODY.x, 4.5f, -2.f, 2.f, 3.f, 1.f, 0.3f, 1.0f, 0.35f, BODY.yFoot, BODY.yTop};
  for (int side : {-1, 1}) {
    FlankSpec f; f.side = side; f.x = BODY.x; f.xIn = 4.5f; f.z0 = Z_HAB; f.z1 = Z_ENGINE; f.y0 = BODY.yFoot; f.y1 = BODY.yTop;
    f.seed = side < 0 ? 7 : 8;
    if (side < 0) f.holes.push_back({door.a0 - door.thick, door.a1 + door.thick, -5.f, 9.f, false});   // (the doorway's frame fills it)
    else f.holes.push_back({-1.f, 2.f, 2.f, 3.f, true});                                                // the window strip
    flank(b, f);
    // the engine section's flank: taller (under the cowl), the big rust-framed vent forward, the drums aft
    FlankSpec e = f; e.z0 = Z_ENGINE; e.z1 = Z_STERN; e.y1 = 4.0f; e.seed = side < 0 ? 11 : 12; e.holes = {{6.1f, 8.45f, 0.15f, 3.05f, false}};
    e.lightCols = 0.3f; e.louvreCols = 0.2f; e.screens = false;
    flank(b, e);
    ShoulderSpec sh; sh.side = side; sh.x = BODY.x; sh.yTop = BODY.yTop; sh.xr = BODY.xr; sh.yRoof = BODY.yRoof; sh.z0 = Z_HAB; sh.z1 = Z_ENGINE; sh.seed = side < 0 ? 3 : 4;
    shoulder(b, sh);
    const float s = (float)side;
    // the join where the shoulder meets the engine flank's taller top (under the cowl)
    b.tri(vec3(BODY.x * s, BODY.yTop, Z_ENGINE), vec3(BODY.x * s, 4.0f, Z_ENGINE), vec3((BODY.x - 0.4f) * s, 4.0f, Z_ENGINE), M_DARK, -AZ);
    // the engine section's back beside the stern housing, and its chine
    b.quad(vec3(4.5f * s, BODY.yFoot, Z_STERN), vec3(BODY.x * s, BODY.yFoot, Z_STERN), vec3(BODY.x * s, 4.0f, Z_STERN), vec3(4.5f * s, 4.0f, Z_STERN), M_DARK, AZ);
    b.tri(vec3(4.5f * s, KEEL + (4.5f - BODY.xb) * (BODY.yFoot - KEEL) / (BODY.x - BODY.xb), Z_STERN), vec3(BODY.x * s, BODY.yFoot, Z_STERN), vec3(4.5f * s, BODY.yFoot, Z_STERN), M_DARK, AZ);
    // the big vent on the engine flank (the owner's rust-framed grille), on its own backing
    {
      const float x = BODY.x;
      b.quad(vec3(x * s, 0.15f, 6.1f), vec3(x * s, 0.15f, 8.45f), vec3(x * s, 3.05f, 8.45f), vec3(x * s, 3.05f, 6.1f), M_SEAM, AX * s);
      const vec3 U = side < 0 ? AZ : -AZ;
      const vec3 o(x * s, 0.2f, side < 0 ? 6.15f : 8.4f);
      vent(b, o, U, AY, AX * s, 2.25f, 2.8f, M_VENT);
    }
  }
  // the doorway on the port flank, the window strip on the starboard is the flank's own
  doorway(b, door);
  // ---- the roof: stepped segments rising toward the stern, then the cowl
  roofRun(b, RoofSpec{BODY.xr, BODY.yRoof, Z_HAB, 5.0f, {0.25f, 0.45f, 0.65f}, 2.6f, 5});
  {
    CowlSpec c; c.hw = BODY.x; c.z0 = 5.0f; c.yBase = 3.9f; c.yFront = 5.05f; c.z1 = 13.6f; c.yTop = 6.9f; c.zUnder = 12.3f; c.yUnder = 4.1f;
    cowl(b, c);
  }
  // ---- the engines: three drums a side, the stern housing between
  for (int side : {-1, 1}) {
    ThrusterSpec t; t.x = 4.85f * (float)side; t.y0 = -0.1f; t.pitch = 1.5f; t.r = 0.74f; t.z0 = 8.5f; t.z1 = 12.9f; t.n = 3; t.plumeLen = detail ? 3.8f : 0.f;
    thrusters(b, t);
  }
  stern(b, SternSpec{4.5f, KEEL, 4.0f, Z_STERN, 12.15f});
  // ---- the wings: a pair on the side strips aft of the doorway, low under the drums, swept back
  for (int side : {-1, 1}) wing(b, WingSpec{side, BODY.x - 0.25f, -1.2f, 3.4f, 11.0f, 4.0f, 8.3f, 10.9f, 0.18f, 0.64f, 0.3f});
  // ---- gear: four squat legs, two under the stern
  for (float s : {-1.f, 1.f}) { leg(b, 3.1f * s, -6.3f, KEEL, GROUND); leg(b, 3.1f * s, 4.6f, KEEL, GROUND); leg(b, 2.6f * s, 9.8f, KEEL, GROUND); }
  // ---- greebles: a mast on the roof aft, pipes along the engine flank over the vent, landing lights under the chin, the
  // belly's amber beacon
  if (detail) {
    mast(b, vec3(2.6f, BODY.yRoof + 0.05f, 3.4f), 1.3f);
    for (float s : {-1.f, 1.f}) pipes(b, vec3(BODY.x * s + 0.12f * s, 3.45f, 6.0f), vec3(BODY.x * s + 0.12f * s, 3.45f, 8.4f), AX * s, 2, 0.09f);
    for (float x : {-1.6f, 1.6f}) b.stud(vec3(x, KEEL, -9.2f), -AY, AX, 0.22f, 0.22f, 0.06f, M_NAV_WHITE, 0.06f);
    b.stud(vec3(0, KEEL, 1.5f), -AY, AX, 0.18f, 0.18f, 0.08f, M_GLOW_AMBER, 0.05f);
  }
  // ---- the ramp, let down from the doorway's sill (only in the full model)
  if (M) {
    RampSpec r; r.side = -1; r.w = 4.4f; r.L = 4.2f; r.thick = 0.17f; r.rail = 0.16f;
    r.hinge = vec3(-(BODY.x + door.proud), RAMP_HINGE_Y, 0.f);
    r.angle = std::asin(std::clamp((RAMP_HINGE_Y - GROUND - r.thick) / r.L, 0.f, 0.9f));
    ramp(b, r);
    M->hinge = r.hinge; M->rampAngle = r.angle; M->rampLen = r.L; M->rampSide = r.side;
    M->rampFoot = r.hinge + vec3(-std::cos(r.angle), -std::sin(r.angle), 0) * r.L;
  }
}

void finish(Model& M) {   // into the design's own space (band-local blocks: a cell's low corner at its coordinates)
  const vec3 off(0.5f, (float)SHIP_DECK_Y, 0.f);
  M.lo = vec3(1e9f); M.hi = vec3(-1e9f);
  for (auto* V : {&M.quads, &M.far})
    for (Quad& q : *V) for (vec3& p : q.p) { p += off; M.lo = glm::min(M.lo, p); M.hi = glm::max(M.hi, p); }
  M.hinge += off; M.rampFoot += off;
}

} // namespace

const Model* shipHull(const std::string& design) {
  static std::mutex mu;
  static std::map<std::string, std::unique_ptr<Model>> built;
  std::lock_guard<std::mutex> lk(mu);
  auto it = built.find(design);
  if (it != built.end()) return it->second.get();
  std::unique_ptr<Model> m;
  if (design == "scout") {
    m = std::make_unique<Model>(); m->design = design;
    buildScout(m->quads, true, m.get());
    buildScout(m->far, false, nullptr);
    for (const ivec3& d : shipLayout("scout").doorways) m->doorways.push_back(d);
    finish(*m);
  }
  const Model* r = m.get();
  built[design] = std::move(m);
  return r;
}

} // namespace dq::hull
