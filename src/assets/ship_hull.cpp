// assets/ship_hull.cpp — see ship_hull.h. A ship's outside built from its assembly (sim/ship_modules.h): each spine module
// (nose first) and each mount dressed by its family's builder (assets/ship_parts/), the steps between spine sections closed
// by rings, then the whole moved into the design's own space. Built twice: at full detail, and as its far silhouette (the
// masses alone, no moving parts or plumes).
//
// The scout's assembly (data/space/ship_modules.json, tools/port/ship_modules.py), round its cells (gen/ship_designs.cpp),
// every spine module one measured mesh inside and out at 7/6 blocks a metre (gen/module_shape.h):
//   cockpit_d       z -11..-4: the reference's cockpit d, its own glass panes, its round doorway through its bulkhead at z -4
//   hab_core_1x1    z -3..3: the reference's 1x1 room core, its ring outside in the kit's language, the big doorway in its
//                   port flank (z -1..2) and the ramp, both ends open to its neighbours' bulkheads
//   engine_room     z 4..10: the reference's 1x1 room core, a round doorway through its fore bulkhead, its stern closed with
//                   the stern housing behind it
//   mounts          the raked cowl over the engine room, the triple thruster stacks and swept wings on its sides, squat legs
//                   under each section
// Hull space: x from the middle line (port -x), y from the deck you stand on, z along; the design's space is x + 0.5,
// y + SHIP_DECK_Y, z.
#include "assets/ship_hull.h"
#include "sim/level.h"
#include "gen/ship_shell.h"
#include "sim/ship_builder.h"
#include "gen/ship_realm.h"
#include "sim/ship_paint.h"
#include "assets/ship_parts/module_mesh.h"
#include <algorithm>
#include <map>
#include <mutex>

namespace dq::hull {

size_t Model::triangles() const { size_t n = 0; for (const Quad& q : quads) if (q.part != P_PLUME) n += q.tri() ? 1 : 2; return n; }
size_t Model::farTriangles() const { size_t n = 0; for (const Quad& q : far) n += q.tri() ? 1 : 2; return n; }
int Model::mover(const std::string& name) const { for (size_t i = 0; i < movers.size(); i++) if (movers[i].name == name) return (int)i; return -1; }

mat4 Model::moverMatrix(const Mover& m, float deploy) {
  const float u = std::clamp((deploy - m.t0) / std::max(1e-4f, m.t1 - m.t0), 0.f, 1.f);
  const bool turns = std::fabs(m.angle) > 1e-5f, slides = glm::dot(m.stow, m.stow) > 1e-8f;
  // (both: out along stow over the first half, then turned down over the second; one alone: over the whole)
  const float s = turns && slides ? std::clamp(u * 2.f, 0.f, 1.f) : u, r = turns && slides ? std::clamp((u - 0.5f) * 2.f, 0.f, 1.f) : u;
  mat4 M = glm::translate(mat4(1), m.stow * (1.f - s));
  if (turns) M = M * glm::translate(mat4(1), m.pivot) * glm::rotate(mat4(1), m.angle * (1.f - r), m.axis) * glm::translate(mat4(1), -m.pivot);
  return M;
}

namespace {

std::vector<Section> sectionsOf(const ShipAssembly& a) {
  std::vector<Section> S;
  for (const PlacedModule& m : a.spine) {
    Section s; s.z0 = (float)m.z; s.z1 = (float)(m.z + m.def->length); s.o = outlineOf(m.params); s.def = m.def;
    S.push_back(s);
  }
  return S;
}

// ---- its paint (sim/ship_paint.h): the scheme's main colour on its rooms' plates and fills, its second on the parts bolted
// on, the trim on the rims, a stripe along the rooms' flanks and across the side parts' tips, the scheme's light in its
// azure trim lights; a part with its own colour (a dye's, "paint" in its params) that on its plates. The rooms' insides,
// the dark fills, vents, treads, stencils and glass keep their own pictures.
u32 rgbOf(u32 hex) { return ((hex >> 16) & 255u) | (hex & 0xFF00u) | ((hex & 255u) << 16) | PAINTED; }   // (0xRRGGBB -> the quads' order)
bool roomMat(int m) {
  static std::mutex mu; std::lock_guard<std::mutex> lk(mu);
  static std::vector<char> room;
  if (room.empty() || (int)room.size() < hullMaterialCount()) {
    room.assign((size_t)hullMaterialCount(), 0);
    const RoomPics& R = roomPics();
    for (int id : {R.glass, R.deck, R.skirt, R.wall, R.timber, R.upper, R.ceiling, R.bulkhead}) if (id >= 0 && id < (int)room.size()) room[(size_t)id] = 1;
    for (int i = 0; i < (int)room.size(); i++) if (const char* t = matTile(i)) { const std::string n(t); if (n.rfind("sk_skin", 0) == 0 || n == "sk_carbon_deck" || n.find("wood") != std::string::npos) room[(size_t)i] = 1; }
  }
  return m >= 0 && m < (int)room.size() && room[(size_t)m];
}
bool bodyMat(int m) { return (matPlate(m) && m != M_STENCIL && m != M_LIGHT && m != M_LIGHT_T && m != M_LIGHT_F) || m == M_MID || m == M_MID_B || m == M_FRAME; }   // (a stencil is a decal, the pale plates its accents)
bool trimMat(int m) { return m == M_RIM_LIGHT || m == M_RIM_MID || m == M_RIM_DARK; }
void paintRange(std::vector<Quad>& out, size_t from, size_t to, const ShipPaint* sch, u32 own, bool spine, const Section* sec, bool side) {
  const bool scheme = sch && !sch->bare;
  if (!scheme && !own) return;
  const u32 body = own ? own : spine ? sch->primary : sch->secondary;
  float xMax = 0.f;   // (a side part's reach: its tips take the stripe)
  if (side) for (size_t q = from; q < to; q++) for (const vec3& p : out[q].p) xMax = std::max(xMax, std::fabs(p.x));
  for (size_t i = from; i < to; i++) {
    Quad& q = out[i];
    if (q.part == P_PLUME || matGlass(q.mat) || roomMat(q.mat)) continue;
    if (matGlows(q.mat)) { if (scheme && q.mat == M_GLOW_AZURE && sch->light) q.paint = rgbOf(sch->light); continue; }
    if (trimMat(q.mat)) { if (scheme && sch->trim) q.paint = rgbOf(sch->trim); continue; }
    if (!bodyMat(q.mat)) continue;
    const vec3 c = (q.p[0] + q.p[1] + q.p[2] + q.p[3]) * 0.25f;
    bool stripe = false;
    if (scheme && sch->stripe && !own) {
      if (spine && sec) stripe = std::fabs(c.x) > sec->o.x * 0.8f && c.y > sec->o.yTop * 0.6f && c.y < sec->o.yTop * 0.76f;   // (a band along the flanks)
      else if (side && xMax > 0.f && sec) stripe = std::fabs(c.x) > xMax - std::max(0.8f, (xMax - sec->o.x) * 0.22f);       // (across the tips)
    }
    q.paint = rgbOf(stripe ? sch->stripe : body);
  }
}

void build(const ShipAssembly& a, Model& M, std::vector<Quad>& out, bool detail) {
  registerPartFamilies();
  Builder b(out);
  b.detail = detail;
  const std::vector<Section> S = sectionsOf(a);
  float ground = 0.f; bool legs = false;   // (where the legs stand it: the lowest of the gear's; without gear, 1.95 under the deck)
  for (const PlacedModule& m : a.mounts) if (m.def->kind == "legs") { const float g = m.params.value("ground", -1.95f); ground = legs ? std::min(ground, g) : g; legs = true; }
  if (!legs) ground = -1.95f;
  Model scratch;   // (the far pass keeps no moving parts)
  Model& MM = detail ? M : scratch;
  // the grid's branch rooms (sim/ship_modules.h ShipBranch): the passage each makes through its host's wall and its own
  // ([side, z0, z1] in hull z: side -1 port, +1 starboard; 2 a holo-tube up through the host's roof, -2 up into the room)
  std::vector<json> passages(a.spine.size(), json::array());
  std::vector<json> branchPassages(a.mounts.size(), json::array());
  for (size_t k = 0; k < a.mounts.size(); k++) {
    ShipBranch br;
    if (!shipBranchOf(a, a.mounts[k], br)) continue;
    passages[(size_t)a.mounts[k].on].push_back(json::array({br.side, br.pz0, br.pz1}));
    branchPassages[k].push_back(json::array({br.side == 2 ? -2 : -br.side, br.pz0, br.pz1}));
  }
  auto run = [&](const PlacedModule& m, int index, int side, float z0, const json* extra = nullptr, const std::vector<Section>* secs = nullptr) {
    const PartBuilder* f = partBuilder(m.def->build);
    if (!f) { DQ_WARN("ship parts: no builder %s (module %s)", m.def->build.c_str(), m.def->key.c_str()); return; }
    json p = m.params;
    if (extra && !extra->empty()) p["passages"] = *extra;
    if (secs && p.contains("shape") && p["shape"].is_object()) p["shape"]["open"] = json::array({false, false});   // (a branch room's ends closed)
    PartCtx c{m, p, MM, secs ? *secs : S};
    c.index = index; c.side = side; c.z0 = z0; c.ground = ground;
    b.part = P_BODY; b.kMul = 1.f;
    (*f)(b, c);
  };
  const ShipPaint* sch = a.paint.empty() ? nullptr : shipPaint(a.paint);
  auto ownPaint = [](const PlacedModule& m) { const std::string h = m.params.is_object() ? m.params.value("paint", std::string()) : std::string(); return h.empty() ? 0u : (u32)std::strtoul(h.c_str(), nullptr, 16); };
  for (size_t i = 0; i < a.spine.size(); i++) {
    const size_t from = out.size();
    run(a.spine[i], (int)i, 0, (float)a.spine[i].z, &passages[i]);
    paintRange(out, from, out.size(), sch, ownPaint(a.spine[i]), true, &S[i], false);
    // (two modules drawn as one mesh each close their own ends: no ring between them)
    if (i > 0 && !(a.spine[i - 1].params.contains("shape") && a.spine[i].params.contains("shape"))) {   // the step between this section and the one before: a ring facing whichever way is the smaller
      const Outline &p = S[i - 1].o, &o = S[i].o;
      const bool bigger = o.x + o.yRoof > p.x + p.yRoof;
      // (a hair off the joint toward the smaller section, so it stands clear of the bigger one's end cells)
      if (std::fabs(o.x - p.x) > 1e-3f || std::fabs(o.yRoof - p.yRoof) > 1e-3f || std::fabs(o.yTop - p.yTop) > 1e-3f)
        ringFace(b, S[i].z0 + (bigger ? -0.02f : 0.02f), bigger ? o : p, bigger ? p : o, bigger ? -1.f : 1.f);
    }
  }
  for (size_t k = 0; k < a.mounts.size(); k++) {
    const PlacedModule& m = a.mounts[k];
    if (m.on < 0 || m.on >= (int)a.spine.size()) continue;
    ShipBranch br;
    if (shipBranchOf(a, m, br)) {   // (a branch room: built as a section of its own where it stands, then moved out beside or up)
      Section bs; bs.z0 = (float)br.z; bs.z1 = (float)(br.z + m.def->length); bs.o = outlineOf(m.params); bs.def = m.def;
      const std::vector<Section> one{bs};
      const size_t from = out.size();
      run(m, 0, 0, (float)br.z, &branchPassages[k], &one);
      paintRange(out, from, out.size(), sch, ownPaint(m), true, &one[0], false);
      for (size_t q = from; q < out.size(); q++) for (vec3& p : out[q].p) p += vec3((float)br.dx, (float)br.dy, 0.f);
      continue;
    }
    const int side = m.face == "port" ? -1 : m.face == "starboard" ? 1 : 0;
    const size_t from = out.size();
    run(m, m.on, side, (float)a.spine[(size_t)m.on].z);
    const std::string& kd = m.def->kind;
    paintRange(out, from, out.size(), sch, ownPaint(m), kd == "structure" || kd == "cowl", &S[(size_t)m.on],
               side != 0 && (kd == "wing" || kd == "booster" || kd == "fin_thruster"));
  }
  if (!detail) out.erase(std::remove_if(out.begin(), out.end(), [](const Quad& q) { return q.part != P_BODY; }), out.end());
}

void finish(Model& M) {   // into the design's own space (band-local blocks: a cell's low corner at its coordinates)
  const vec3 off(0.5f, (float)SHIP_DECK_Y, 0.f);
  M.lo = vec3(1e9f); M.hi = vec3(-1e9f);
  for (auto* V : {&M.quads, &M.far})
    for (Quad& q : *V) for (vec3& p : q.p) { p += off; M.lo = glm::min(M.lo, p); M.hi = glm::max(M.hi, p); }
  M.hinge += off; M.rampFoot += off;
  for (Mover& m : M.movers) { m.pivot += off; m.probe += off; }
}

} // namespace

std::unique_ptr<Model> buildHull(const ShipAssembly& a) {
  auto m = std::make_unique<Model>();
  m->design = a.design;
  build(a, *m, m->quads, true);
  build(a, *m, m->far, false);
  m->stats = shipAssemblyStats(a);
  finish(*m);
  return m;
}

const Model* shipHull(const std::string& design, i32 seed, const json& cuts) {
  static std::mutex mu;
  static std::map<std::pair<std::string, std::string>, std::unique_ptr<Model>> built;
  std::lock_guard<std::mutex> lk(mu);
  const auto key = std::make_pair(design, std::to_string(seed) + (cuts.is_object() ? cuts.dump() : std::string()));
  auto it = built.find(key);
  if (it != built.end()) return it->second.get();
  std::unique_ptr<Model> m;
  ShipAssembly a;
  if (shipAssembly(design, seed, a, cuts)) {
    const std::string why = shipAssemblyProblem(a);
    if (!why.empty()) DQ_WARN("ship parts: the %s's assembly doesn't hold together: %s", design.c_str(), why.c_str());
    m = buildHull(a);
    m->seed = seed;
    for (const ivec3& d : shipLayout(design).doorways) m->doorways.push_back(d);
  }
  const Model* r = m.get();
  built[key] = std::move(m);
  return r;
}

const Model* shipHullOf(const ShipAssembly& a) {
  static std::mutex mu;
  static std::map<std::string, std::unique_ptr<Model>> built;
  const std::string key = shipAssemblyToJson(a).dump();
  std::lock_guard<std::mutex> lk(mu);
  auto it = built.find(key);
  if (it != built.end()) return it->second.get();
  std::unique_ptr<Model> m = buildHull(a);
  for (const ShellCell& c : shipShell(a)) if (c.doorway) m->doorways.push_back(c.p);
  const Model* r = m.get();
  built[key] = std::move(m);
  return r;
}

namespace { bool g_preview = false; ShipAssembly g_previewA; }
void setShipHullPreview(const ShipAssembly* a) { g_preview = a != nullptr; if (a) g_previewA = *a; }

const Model* shipHullFor(Level& lv) {
  if (g_preview) return shipHullOf(g_previewA);
  ShipAssembly a;
  if (!shipAssemblyOf(lv, a)) return nullptr;
  return shipHullOf(a);
}

} // namespace dq::hull
