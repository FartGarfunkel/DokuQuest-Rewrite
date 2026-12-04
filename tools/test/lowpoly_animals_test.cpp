// tools/test/lowpoly_animals_test.cpp — headless checks for the farm animals in the low-poly look
// (assets/creature_lowpoly.h): the pig, the cow, the sheep and the chicken and every look of theirs build with all their
// rig parts (a look's own trappings stay voxels), within their triangle budgets; no part is a plain box (its outline
// is bevelled or tapered); each is painted from its own pictures (synthetic ones, our own tiles, the built-in pack's
// skins); they are shaped like the animals (a pig's snout and ears, a cow's horns, udder and hooves, a chicken's beak,
// comb and toes, tapered legs, a belly); a sheep's coat is a puffy shell over a slim body, a shorn one shows only a
// short undercoat close over it, a dyed one is tinted; a baby is the same model at its size, standing on its feet; the
// voxel look is never low-poly, nor an animal not shaped yet.
// No GL. Run: ./build/test_lowpoly_animals [--userdir dir] (exit code = failures)
#include "assets/creature_lowpoly.h"
#include "assets/tileset.h"
#include "render/creature_models.h"
#include "render/creature_layer.h"
#include "sim/creature_rig.h"
#include "core/registry.h"
#include "core/init.h"
#include "common/fs.h"
#include "sim/creature.h"
#include "sim/ragdoll.h"
#include <set>
#include <map>
#include <cstdio>
#include <cmath>
#include <algorithm>

using namespace dq;
static int fails = 0, passes = 0;
#define CHECK(c, ...) do { if (c) { printf("  ok   " __VA_ARGS__); passes++; } else { printf("  FAIL " __VA_ARGS__); fails++; } printf("\n"); } while (0)

static const char* SPECIES[4] = {"pig", "cow", "sheep", "chicken"};

static vec3 rgbOf(u32 c) { return vec3(c & 255, (c >> 8) & 255, (c >> 16) & 255); }
// a quad's colour at its middle (its texel, or its own colour)
static u32 quadCol(const LowPolyMesh& m, size_t q) { return lowPolyQuadColour(m, q) & 0xFFFFFFu; }
static bool isTex(const LowPolyMesh& m, size_t q) { return (m.md.verts[q * 4].nao & 7) == VOXEL_FACE_TEX; }
// is c this colour, or a shade of it (k 0.55 .. 1.1)?
static bool shadeOf(u32 c, u32 base) {
  const vec3 a = rgbOf(c), b = rgbOf(base);
  for (float k = 0.55f; k <= 1.101f; k += 0.01f) { const vec3 d = glm::abs(a - b * k); if (d.x + d.y + d.z <= 9) return true; }
  return false;
}
static size_t planeCount(const LowPolyMesh& m) {
  std::set<std::array<int, 4>> planes;
  for (size_t q = 0; q + 3 < m.md.verts.size(); q += 4) {
    vec3 a = m.at(m.md.verts[q]), b = m.at(m.md.verts[q + 1]), c = m.at(m.md.verts[q + 2]), d = m.at(m.md.verts[q + 3]);
    vec3 n = glm::cross(b - a, c - a) + glm::cross(c - a, d - a);
    if (glm::length(n) < 1e-5f) continue;
    n = glm::normalize(n);
    planes.insert({(int)std::lround(n.x * 20), (int)std::lround(n.y * 20), (int)std::lround(n.z * 20), (int)std::lround(glm::dot(n, a) * 8)});
  }
  return planes.size();
}
struct Box { vec3 lo{1e9f}, hi{-1e9f}; void add(vec3 p) { lo = glm::min(lo, p); hi = glm::max(hi, p); } bool ok() const { return lo.x <= hi.x; } };
static Box meshBox(const LowPolyMesh& m) { Box b; for (auto& v : m.md.verts) b.add(m.at(v)); return b; }
// the mesh's points within `tol` of a height (or of a depth along z)
static Box sliceY(const LowPolyMesh& m, float y, float tol) { Box b; for (auto& v : m.md.verts) { vec3 p = m.at(v); if (std::fabs(p.y - y) <= tol) b.add(p); } return b; }
static Box sliceZ(const LowPolyMesh& m, float z, float tol) { Box b; for (auto& v : m.md.verts) { vec3 p = m.at(v); if (std::fabs(p.z - z) <= tol) b.add(p); } return b; }
static vec3 boxMin(const RigPart& p) { return p.min * 16.f; }
static vec3 boxMax(const RigPart& p) { return p.max * 16.f; }

// each part's pictures in a colour of its own (by its index), with a few clear texels
static u32 colOf(int i) { return voxRGBA(40 + (i * 37) % 200, 240 - (i * 23) % 180, 30 + (i * 53) % 200); }
static std::vector<CreaturePics> synthPics(const RigModel& M) {
  std::vector<CreaturePics> pics(M.parts.size());
  for (size_t i = 0; i < M.parts.size(); i++) {
    if (M.parts[i].vox.is_object() || M.parts[i].vox.is_array()) continue;   // (a voxel list has no pictures)
    for (auto& f : pics[i]) { f.assign(32 * 32, colOf((int)i)); f[5] = f[700] = 0; }
  }
  return pics;
}

// every other four-legged animal (creature types; each found by its model's species)
static const char* QUADS[] = {"aerbunny", "armadillo", "axolotl", "bison", "boar", "brown_bear", "camel", "cat", "crocodile", "deer", "donkey",
  "elephant", "flying_cow", "flying_pig", "fox", "gazelle", "goat", "horse", "kangaroo", "lion", "lioness", "llama", "moose", "mouse", "ocelot",
  "panda", "panther", "phyg", "polar_bear", "rabbit", "raccoon", "sheepuff", "snow_fox", "snow_leopard", "spirit_wolf", "tiger", "wolf"};
// the rig the low-poly look draws a model key on (its own body where an import replaced it)
static const RigModel* drawRig(const std::string& key) { return creatureDrawRig(key, 1); }
static const RigModel* modelOfType(const char* type) { const CreatureType* T = creatureType(type); return T ? drawRig(T->model) : nullptr; }
// every model key there is, and the game's own of those an import replaced
static std::vector<std::string> allKeys() {
  std::vector<std::string> v;
  for (auto& [k, d] : reg().models.items()) v.push_back(k);
  for (auto& [k, d] : reg().ownModels.items()) if (!reg().models.contains(k)) v.push_back(k);
  return v;
}
static bool has(const RigModel& M, const char* n) { return M.find(n) >= 0; }
static bool starts(const std::string& s, const char* p) { return s.rfind(p, 0) == 0; }
// a look's horns or antlers that double the head's own (a cow's long horns over its own; antlers over a moose's palms or a
// gazelle's horns): dropped, the shaped head keeps its own
static bool doubled(const RigModel& M, const std::string& n) {
  if ((starts(n, "v_horn") || starts(n, "v_lhorn")) && (has(M, "hornL") || has(M, "hornR"))) return true;
  if (starts(n, "v_ant") && (has(M, "antL") || has(M, "antR"))) return true;
  if (starts(n, "ant") && !starts(n, "antler") && (has(M, "antlerL") || has(M, "hornL"))) return true;
  return false;
}

// ------------------------------------------------------------------ every look builds, every part shaped, in budget, no box
static std::map<std::string, size_t> triCounts;
static void checkBuilds() {
  printf("every look of every shaped animal builds low-poly\n");
  std::set<std::string> found;
  int looks = 0, good = 0;
  for (const std::string& key : allKeys()) {
    const RigModel* M = drawRig(key);
    if (!M) continue;
    const std::string sp = lowPolySpeciesOf(*M);
    const bool ours = std::find(std::begin(SPECIES), std::end(SPECIES), sp) != std::end(SPECIES) || std::any_of(std::begin(QUADS), std::end(QUADS), [&](const char* q) { return sp == q; });
    if (sp.empty() || !ours) continue;   // (the farm animals and the other four-legged ones; other families have tests of their own)
    looks++; found.insert(sp);
    LowPolyCreature C;
    const auto pics = synthPics(*M);
    const std::vector<u8> hidden(M->parts.size(), 0);
    if (!buildLowPolyCreature(*M, pics, hidden, C)) { CHECK(false, "%s builds", key.c_str()); continue; }
    std::string bad;
    for (size_t i = 0; i < M->parts.size(); i++) {
      const RigPart& p = M->parts[i];
      // every part shaped, a look's own pieces too (bells, rings, horns, mud); a doubled horn dropped
      if (!C.shaped[i]) { bad += " " + p.name + "(not shaped)"; continue; }
      if (C.part[i].md.verts.empty()) { if (!doubled(*M, p.name)) bad += " " + p.name + "(nothing built)"; continue; }
      if (doubled(*M, p.name)) { bad += " " + p.name + "(a doubled horn drawn)"; continue; }
      const LowPolyMesh& m = C.part[i];
      // painted from its own pictures: every plane its own colour (a comb takes the wattle's red, toes their leg's)
      std::set<int> allowed{(int)i};
      if (p.name == "head" && sp == "chicken") allowed.insert(M->find("wattle"));
      if (p.name == "footR") allowed.insert(M->find("legR"));
      if (p.name == "footL") allowed.insert(M->find("legL"));
      for (size_t q = 0; q < m.md.quads(); q++) {
        const u32 c = quadCol(m, q);
        bool ok = false;
        for (int a : allowed) if (a >= 0 && (isTex(m, q) ? c == (colOf(a) & 0xFFFFFFu) : shadeOf(c, colOf(a)))) ok = true;
        if (p.vox.is_object() && !ok) ok = true;   // (a voxel list's own colours)
        if (!ok) { bad += " " + p.name + "(a plane not its colour)"; break; }
      }
      // not a box: many planes, and the box's corners cut away
      const vec3 lo = boxMin(p), hi = boxMax(p);
      int corners = 0;
      for (int c = 0; c < 8; c++) {
        const vec3 k((c & 1) ? hi.x : lo.x, (c & 2) ? hi.y : lo.y, (c & 4) ? hi.z : lo.z);
        for (auto& v : m.md.verts) if (glm::length(m.at(v) - k) < 0.05f) { corners++; break; }
      }
      if (planeCount(m) <= 6 || corners > 2) bad += " " + p.name + "(a box: " + std::to_string(planeCount(m)) + " planes, " + std::to_string(corners) + " corners)";
    }
    const size_t tris = C.triangles(), budget = lowPolyCreatureBudget(*M);
    triCounts[key] = tris;
    if (!bad.empty() || tris > budget || budget == 0) CHECK(false, "%s: all its parts shaped, painted its own colours, no box, %zu triangles of %zu:%s", key.c_str(), tris, budget, bad.c_str());
    else good++;
  }
  bool all = found.count("pig") && found.count("cow") && found.count("sheep") && found.count("chicken");
  std::string missing;
  for (const char* t : QUADS) { const RigModel* M = modelOfType(t); if (!M || lowPolySpeciesOf(*M).empty()) { all = false; missing += std::string(" ") + t; } }
  CHECK(all, "the farm animals and every other four-legged one are shaped (%zu species;%s not)", found.size(), missing.empty() ? " none" : missing.c_str());
  CHECK(looks >= 140 && good == looks, "%d looks of theirs, %d with every part shaped in its own colours within budget", looks, good);
  for (const char* s : SPECIES) printf("    %s: %zu triangles (budget %zu)\n", s, triCounts[s], drawRig(s) ? lowPolyCreatureBudget(*drawRig(s)) : 0);
}
// --budgets: each species' triangles, its plainest look and its biggest
static void printBudgets() {
  std::map<std::string, std::pair<size_t, std::string>> most; std::map<std::string, size_t> base;
  for (const std::string& key : allKeys()) {
    const RigModel* M = drawRig(key);
    if (!M) continue;
    const std::string sp = lowPolySpeciesOf(*M);
    if (sp.empty()) continue;
    LowPolyCreature C; buildLowPolyCreature(*M, synthPics(*M), std::vector<u8>(M->parts.size(), 0), C);
    if (C.triangles() > most[sp].first) most[sp] = {C.triangles(), key};
    if (!base.count(sp) || C.triangles() < base[sp]) base[sp] = C.triangles();
  }
  for (auto& [sp, m] : most) printf("%-14s %5zu .. %5zu (%s)  budget %zu\n", sp.c_str(), base[sp], m.first, m.second.c_str(), lowPolyCreatureBudget(*drawRig(m.second)));
}
// --table [key]: each part's triangles (of the animals named here, or of that one look)
static void printTable(const std::string& only = "") {
  std::vector<std::string> keys = {"pig", "cow", "sheep", "chicken", "cow_wooly", "chicken_silkie"};
  for (const char* t : QUADS) if (const CreatureType* T = creatureType(t)) keys.push_back(T->model);
  if (!only.empty()) keys = {only};
  for (const std::string& key : keys) {
    const RigModel* M = drawRig(key);
    if (!M) continue;
    LowPolyCreature C; buildLowPolyCreature(*M, synthPics(*M), std::vector<u8>(M->parts.size(), 0), C);
    printf("%s (%zu of %zu):", key.c_str(), C.triangles(), lowPolyCreatureBudget(*M));
    for (size_t i = 0; i < M->parts.size(); i++) if (C.shaped[i]) printf(" %s %zu", M->parts[i].name.c_str(), C.part[i].tris());
    printf("\n");
  }
}

// ------------------------------------------------------------------ shaped like the animals
static LowPolyCreature buildSynth(const char* key) {
  const RigModel* M = drawRig(key);
  LowPolyCreature C;
  if (M) buildLowPolyCreature(*M, synthPics(*M), std::vector<u8>(M->parts.size(), 0), C);
  return C;
}
static const LowPolyMesh* meshOf(const LowPolyCreature& C, const RigModel& M, const char* part) {
  const int i = M.find(part);
  return i >= 0 && i < (int)C.part.size() && C.shaped[i] && !C.part[i].md.verts.empty() ? &C.part[i] : nullptr;
}
// how wide the mesh is (along x) where the plane at height y cuts it
static float widthAt(const LowPolyMesh& m, float y) {
  float lo = 1e9f, hi = -1e9f;
  for (size_t q = 0; q + 3 < m.md.verts.size(); q += 4) for (int k = 0; k < 4; k++) {
    const vec3 a = m.at(m.md.verts[q + k]), b = m.at(m.md.verts[q + (k + 1) % 4]);
    if ((a.y - y) * (b.y - y) > 0 || a.y == b.y) continue;
    const float x = a.x + (b.x - a.x) * (y - a.y) / (b.y - a.y);
    lo = std::min(lo, x); hi = std::max(hi, x);
  }
  return hi - lo;
}
// tapered: narrower at its middle than its box, and (with a hoof) wider at the foot than at the ankle
static bool tapered(const LowPolyMesh& m, const RigPart& p, bool hoof) {
  const vec3 lo = boxMin(p), hi = boxMax(p);
  const float w = hi.x - lo.x, h = hi.y - lo.y;
  if (widthAt(m, lo.y + h * 0.5f) > w * 0.95f || widthAt(m, lo.y + h * 0.5f) <= 0) return false;
  if (!hoof) return true;
  return widthAt(m, lo.y + 0.05f) > widthAt(m, lo.y + h * 0.2f) + 0.3f;
}
static void checkShapes() {
  printf("shaped like the animals\n");
  {   // pig
    const RigModel& M = *drawRig("pig"); const LowPolyCreature C = buildSynth("pig");
    const LowPolyMesh *head = meshOf(C, M, "head"), *snout = meshOf(C, M, "snout"), *body = meshOf(C, M, "body"), *tail = meshOf(C, M, "tail");
    const RigPart& hp = M.parts[M.find("head")]; const RigPart& sp = M.parts[M.find("snout")];
    CHECK(snout && meshBox(*snout).lo.z < boxMin(sp).z - 0.4f, "the pig's snout stands out of its face");
    CHECK(head && meshBox(*head).hi.y > boxMax(hp).y + 0.8f, "its ears stand up over its head");
    bool legs = true; for (const char* l : {"legFR", "legFL", "legBR", "legBL"}) { const LowPolyMesh* m = meshOf(C, M, l); legs = legs && m && tapered(*m, M.parts[M.find(l)], true); }
    CHECK(legs, "its legs taper to a trotter");
    if (body) {
      const RigPart& bp = M.parts[M.find("body")];
      const Box mid = sliceZ(*body, (boxMin(bp).z + boxMax(bp).z) * 0.5f - 1, 1.5f), front = sliceZ(*body, boxMin(bp).z, 0.05f);
      CHECK(mid.ok() && front.ok() && mid.lo.y < front.lo.y - 0.6f && mid.lo.y < boxMin(bp).y, "its belly hangs lower than its chest");
      CHECK(front.ok() && front.hi.x < boxMax(bp).x - 0.5f, "its body is rounded at the ends");
    } else CHECK(false, "its body built");
    CHECK(tail && meshBox(*tail).hi.z - meshBox(*tail).lo.z > 1.0f && meshBox(*tail).hi.x - meshBox(*tail).lo.x > 0.8f, "its tail curls");
  }
  {   // cow
    const RigModel& M = *drawRig("cow"); const LowPolyCreature C = buildSynth("cow");
    bool horns = true;
    for (const char* h : {"hornR", "hornL"}) {
      const LowPolyMesh* m = meshOf(C, M, h); const RigPart& p = M.parts[M.find(h)];
      if (!m) { horns = false; continue; }
      const Box b = meshBox(*m), tip = sliceY(*m, b.hi.y, 0.25f), base = sliceY(*m, b.lo.y, 0.25f);
      const float out = p.pivot.x > 0 ? tip.lo.x - base.lo.x : base.hi.x - tip.hi.x;
      horns = horns && tip.ok() && base.ok() && tip.hi.x - tip.lo.x < 0.4f && base.hi.x - base.lo.x > 0.9f && out > 0.4f;
    }
    CHECK(horns, "the cow's horns curve out to a point");
    const LowPolyMesh* ud = meshOf(C, M, "udder"); const RigPart& up = M.parts[M.find("udder")];
    CHECK(ud && meshBox(*ud).lo.y < boxMin(up).y - 0.7f, "its udder has teats");
    const LowPolyMesh* head = meshOf(C, M, "head"); const RigPart& hp = M.parts[M.find("head")];
    CHECK(head && meshBox(*head).hi.x > boxMax(hp).x + 2 && meshBox(*head).lo.x < boxMin(hp).x - 2, "its ears stand out to the sides");
    const LowPolyMesh* sn = meshOf(C, M, "snout"); const RigPart& np = M.parts[M.find("snout")];
    CHECK(sn && meshBox(*sn).lo.z < boxMin(np).z - 0.5f, "its muzzle stands out of its face");
    bool legs = true;
    for (const char* l : {"shinFR", "shinFL", "shinBR", "shinBL"}) { const LowPolyMesh* m = meshOf(C, M, l); legs = legs && m && tapered(*m, M.parts[M.find(l)], true); }
    for (const char* l : {"legFR", "legFL", "legBR", "legBL"}) { const LowPolyMesh* m = meshOf(C, M, l); legs = legs && m && tapered(*m, M.parts[M.find(l)], false); }
    CHECK(legs, "its legs taper from the thigh to the knee and the shin to a hoof");
    const LowPolyMesh* tail = meshOf(C, M, "tail"); const RigPart& tp = M.parts[M.find("tail")];
    if (tail) {
      const float y0 = boxMin(tp).y, h = boxMax(tp).y - y0;
      Box tuft, rope;
      for (auto& v : tail->md.verts) { const vec3 p = tail->at(v); if (p.y < y0 + h * 0.25f) tuft.add(p); else if (p.y < boxMax(tp).y - 0.5f) rope.add(p); }
      CHECK(tuft.ok() && rope.ok() && tuft.hi.x - tuft.lo.x > rope.hi.x - rope.lo.x + 0.3f, "its tail ends in a tuft (%.2f across, the rope %.2f)", tuft.hi.x - tuft.lo.x, rope.hi.x - rope.lo.x); }
    else CHECK(false, "its tail built");
  }
  {   // chicken
    const RigModel& M = *drawRig("chicken"); const LowPolyCreature C = buildSynth("chicken");
    const LowPolyMesh* bk = meshOf(C, M, "beak"); const RigPart& bp = M.parts[M.find("beak")];
    if (bk) { const Box tip = sliceZ(*bk, meshBox(*bk).lo.z, 0.05f);
      CHECK(tip.ok() && tip.hi.x - tip.lo.x < (boxMax(bp).x - boxMin(bp).x) * 0.4f, "the chicken's beak comes to a point"); }
    else CHECK(false, "its beak built");
    const LowPolyMesh* head = meshOf(C, M, "head"); const RigPart& hp = M.parts[M.find("head")];
    const u32 red = colOf(M.find("wattle"));
    float comb = -1e9f;
    if (head) for (size_t q = 0; q < head->md.quads(); q++) if (!isTex(*head, q) && shadeOf(quadCol(*head, q), red))
      for (int k = 0; k < 4; k++) comb = std::max(comb, head->at(head->md.verts[q * 4 + k]).y);
    CHECK(comb > boxMax(hp).y + 1.0f, "it has a comb on its crown in its wattle's red (up to %.2f over a %.2f crown)", comb, boxMax(hp).y);
    bool feet = true;
    for (const char* f : {"footR", "footL"}) { const LowPolyMesh* m = meshOf(C, M, f); feet = feet && m && meshBox(*m).lo.z < -2.5f && meshBox(*m).hi.z > 1.0f; }
    CHECK(feet, "its feet have three toes forward and one back");
    bool legs = true;
    for (const char* l : {"legR", "legL"}) { const LowPolyMesh* m = meshOf(C, M, l); legs = legs && m && meshBox(*m).hi.x - meshBox(*m).lo.x < 1.3f; }
    CHECK(legs, "its legs are thin");
    const LowPolyMesh* body = meshOf(C, M, "body"); const RigPart& yp = M.parts[M.find("body")];
    CHECK(body && meshBox(*body).hi.y > boxMax(yp).y + 1.0f && sliceZ(*body, boxMin(yp).z, 0.05f).hi.x < boxMax(yp).x - 1, "its body is round, rising to a tail");
  }
}

// ------------------------------------------------------------------ the sheep's coat
static void checkSheep() {
  printf("the sheep's coat\n");
  const RigModel& M = *drawRig("sheep"); const LowPolyCreature C = buildSynth("sheep");
  const LowPolyMesh *body = meshOf(C, M, "body"), *wool = meshOf(C, M, "wool"), *under = meshOf(C, M, "under");
  if (!body || !wool || !under) { CHECK(false, "the sheep's body, wool and undercoat built"); return; }
  const Box b = meshBox(*body), w = meshBox(*wool), u = meshBox(*under);   // (all three in the body's space: the coats' pivots are the body's)
  CHECK(w.hi.x > b.hi.x + 1.2f && w.lo.x < b.lo.x - 1.2f && w.hi.y > b.hi.y + 1.2f, "the wool is a puffy shell well out over a slimmer body");
  CHECK(w.lo.x < b.lo.x && w.hi.z > b.hi.z && w.lo.z < b.lo.z && w.lo.y < b.lo.y, "the body is inside it");
  CHECK(planeCount(*wool) >= 40, "the wool is bevelled all round (%zu planes)", planeCount(*wool));
  CHECK(u.hi.x - b.hi.x < 0.9f && u.hi.y - b.hi.y < 0.9f && u.hi.x >= b.hi.x, "the undercoat lies close over the body");
  Creature s("sheep");
  auto shown = [&](const char* n) { return rigPartShown(s, M.parts[M.find(n)]); };
  CHECK(shown("wool") && shown("cap") && !shown("under"), "a sheep in its wool shows its coat, not its undercoat");
  s.sheared = true;
  CHECK(!shown("wool") && !shown("cap") && !shown("legWoolFL") && shown("under") && shown("body"), "a shorn one has no coat, only the short undercoat over its body");
  s.sheared = false; s.color = "red";
  const vec4 t = creatureWoolTint(s);
  CHECK(t.a > 0.3f && t.r > t.g && M.parts[M.find("wool")].wool && M.parts[M.find("under")].undercoat, "a dyed one keeps its colour: its wool and undercoat take the dye");
  s.color = "white";
  CHECK(creatureWoolTint(s).a == 0, "a white one is its own colour");
  // the wool and undercoat painted from their own pictures (the layer tints them): a textured coat, not a plain colour
  size_t texd = 0; for (size_t q = 0; q < wool->md.quads(); q++) texd += isTex(*wool, q);
  CHECK(texd == wool->md.quads() && wool->md.tex, "the coat is painted from the wool's picture (%zu of %zu planes)", texd, wool->md.quads());
}

// ------------------------------------------------------------------ the real pictures
// every textured plane takes a colour its part's pictures have (or the part's mean, where a picture is clear)
static void checkPictures(const TileSet& ts, const char* what) {
  printf("painted from %s\n", what);
  for (const char* key : {"pig", "cow", "sheep", "chicken", "pig_piebald", "cow_dairy", "chicken_amber", "sheep_patched", "wolf", "horse_chestnut", "cat_tabby",
                          "fox", "panda", "llama_cream", "rabbit", "camel", "deer", "lion", "elephant", "axolotl_pink"}) {
    const RigModel* M = drawRig(key);
    std::vector<CreaturePics> pics; std::vector<u8> hidden;
    if (!M || !creaturePartPicsFrom(ts, key, pics, hidden)) { CHECK(false, "%s has pictures", key); continue; }
    LowPolyCreature C;
    if (!buildLowPolyCreature(*M, pics, hidden, C)) { CHECK(false, "%s builds", key); continue; }
    std::string bad; size_t planes = 0;
    for (size_t i = 0; i < M->parts.size(); i++) {
      if (!C.shaped[i] || hidden[i]) continue;
      std::set<u32> cols;
      u64 r = 0, g = 0, b = 0, n = 0;
      for (auto& f : pics[i]) for (u32 c : f) if (c) { cols.insert(c & 0xFFFFFFu); r += c & 255; g += (c >> 8) & 255; b += (c >> 16) & 255; n++; }
      if (n) cols.insert(voxRGBA((int)(r / n), (int)(g / n), (int)(b / n)) & 0xFFFFFFu);
      const LowPolyMesh& m = C.part[i];
      for (size_t q = 0; q < m.md.quads(); q++) if (isTex(m, q)) { planes++; if (!cols.count(quadCol(m, q))) { bad += " " + M->parts[i].name; break; } }
    }
    CHECK(bad.empty() && planes > 100, "%s: its %zu painted planes in its own pictures' colours%s", key, planes, bad.c_str());
  }
  // the face: the pig's eyes (its face picture's darkest texels) are on the front of its head
  const RigModel& M = *drawRig("pig");
  std::vector<CreaturePics> pics; std::vector<u8> hidden;
  if (creaturePartPicsFrom(ts, "pig", pics, hidden)) {
    LowPolyCreature C; buildLowPolyCreature(M, pics, hidden, C);
    const int h = M.find("head");
    float dark = 1e9f; for (u32 c : pics[h][5]) if (c) { const vec3 v = rgbOf(c); dark = std::min(dark, v.x + v.y + v.z); }
    bool found = false;
    const LowPolyMesh& m = C.part[h];
    if (m.md.tex) for (size_t q = 0; q < m.md.quads(); q++) {
      if (!isTex(m, q)) continue;
      vec3 ctr(0); for (int k = 0; k < 4; k++) ctr += m.at(m.md.verts[q * 4 + k]) * 0.25f;
      if (ctr.z > boxMin(M.parts[h]).z + 0.05f) continue;
      // any texel of this front plane as dark as the face's darkest
      vec2 lo(1e9f), hi(-1e9f); for (int k = 0; k < 4; k++) { const vec2 t = voxelUV(m.md.verts[q * 4 + k].rgba); lo = glm::min(lo, t); hi = glm::max(hi, t); }
      for (int y = (int)lo.y; y <= (int)hi.y && !found; y++) for (int x = (int)lo.x; x <= (int)hi.x && !found; x++) { const u8* p = m.md.tex->at(x, y); found = p[0] + p[1] + p[2] <= dark + 1; }
    }
    CHECK(found, "the pig's face keeps its eyes on the front of its head");
  }
}

// ------------------------------------------------------------------ the other four-legged animals
// the far end of a long piece (the end away from its pivot) is narrow: a horn's, an antler's, a pointed ear's tip
static bool tipNarrow(const LowPolyMesh& m, const RigPart& p, float frac = 0.6f) {
  const vec3 lo = boxMin(p), hi = boxMax(p), n = hi - lo;
  int a = 0; for (int k = 1; k < 3; k++) if (n[k] > n[a] + 0.01f) a = k;
  const bool far = std::fabs(hi[a]) >= std::fabs(lo[a]);
  const float edge = far ? hi[a] : lo[a], len = n[a];
  Box tip; float base = 0;
  for (auto& v : m.md.verts) {
    const vec3 q = m.at(v);
    if ((far ? edge - q[a] : q[a] - edge) < len * 0.15f) tip.add(q);
  }
  for (int k = 0; k < 3; k++) if (k != a) base = std::max(base, n[k]);
  if (!tip.ok()) return false;
  float spread = 0; for (int k = 0; k < 3; k++) if (k != a) spread = std::max(spread, tip.hi[k] - tip.lo[k]);
  return spread < base * frac;
}
static bool startsAny(const std::string& n, std::initializer_list<const char*> ps) { for (const char* p : ps) if (n.rfind(p, 0) == 0) return true; return false; }
static void checkQuadShapes() {
  printf("the other four-legged animals, shaped like themselves\n");
  static const std::set<std::string> POINTED = {"cat", "fox", "wolf", "spirit_wolf", "ocelot", "snow_fox", "lion", "lioness", "tiger", "panther", "snow_leopard",
                                                "horse", "donkey", "llama", "deer", "goat", "gazelle", "kangaroo", "rabbit", "aerbunny", "camel", "boar", "raccoon"};
  int blends = 0, legs = 0, tips = 0, ears = 0, tails = 0;
  std::string bad;
  for (const char* t : QUADS) {
    const RigModel* M = modelOfType(t);
    if (!M) { bad += std::string(" ") + t + "(no model)"; continue; }
    const LowPolyCreature C = buildSynth(M->key.c_str());
    for (size_t i = 0; i < M->parts.size(); i++) {
      const RigPart& p = M->parts[i];
      const LowPolyMesh* m = i < C.part.size() && C.shaped[i] && !C.part[i].md.verts.empty() ? &C.part[i] : nullptr;
      if (!m) continue;
      // legs grow out of the body (the thigh's top reaches up into it) and taper to a foot that stands wider than the ankle
      if (p.role == "qleg" && p.parent < 0) { if (meshBox(*m).hi.y >= 1.0f) blends++; else bad += std::string(" ") + t + "." + p.name + "(no shoulder)"; }
      const bool lowest = (p.role == "qshin") || (p.role == "qleg" && M->find("shin" + p.name.substr(3)) < 0);
      if (lowest) {
        const vec3 lo = boxMin(p), hi = boxMax(p);
        const float h = hi.y - lo.y, foot = widthAt(*m, lo.y + 0.05f), mid = widthAt(*m, lo.y + h * 0.55f);
        float ankle = 1e9f; for (float f = 0.15f; f <= 0.6f; f += 0.05f) ankle = std::min(ankle, widthAt(*m, lo.y + h * f));
        if (foot > ankle * 1.06f && mid < (hi.x - lo.x) * 0.97f) legs++; else bad += std::string(" ") + t + "." + p.name + strFormat("(leg: foot %.2f ankle %.2f mid %.2f)", foot, ankle, mid);
      }
      // horns, antlers, tusks and tines come to a point
      if (startsAny(p.name, {"horn", "ant", "tusk", "tine", "v_horn", "v_lhorn", "v_ant"}) && !startsAny(p.name, {"antler"})) {
        if (tipNarrow(*m, p)) tips++; else bad += std::string(" ") + t + "." + p.name + "(blunt)";
      }
      if (p.role == "ear" && POINTED.count(t)) { if (tipNarrow(*m, p, 0.75f)) ears++; else bad += std::string(" ") + t + "." + p.name + "(round ear)"; }
      static const std::set<std::string> NOTAPER = {"rabbit", "aerbunny", "deer", "moose", "kangaroo", "panda", "brown_bear", "polar_bear",   // stubs
                                                    "flying_cow", "flying_pig", "phyg"};   // a cow's tuft, a pig's curl
      if (p.name == "tail" && !NOTAPER.count(t)) {
        if (tipNarrow(*m, p, 0.85f)) tails++; else bad += std::string(" ") + t + "." + p.name + "(tail not tapering)";
      }
    }
  }
  CHECK(bad.empty(), "legs grow out of the body and taper to feet, horns and ears come to points, tails taper (%d shoulders, %d feet, %d points, %d ears, %d tails)%s",
        blends, legs, tips, ears, tails, bad.c_str());
  // a cow, in every look, draws only its own two small horns (a long-horned look's voxel horns are dropped)
  bool cows = true; int looked = 0;
  for (auto& [key, def] : reg().models.items()) {
    const RigModel* M = drawRig(key);
    if (!M || lowPolySpeciesOf(*M) != "cow") continue;
    looked++;
    const LowPolyCreature C = buildSynth(key.c_str());
    for (size_t i = 0; i < M->parts.size(); i++) {
      const std::string& n = M->parts[i].name;
      if (n.find("horn") == std::string::npos || n == "hornL" || n == "hornR") continue;
      if (C.shaped[i] && !C.part[i].md.verts.empty()) cows = false;
      if (!C.shaped[i]) cows = false;   // (a part left unshaped keeps its voxel box)
    }
  }
  CHECK(cows && looked >= 10, "a shaped cow, in every one of its %d looks, draws only its own two horns", looked);
  // the pig's tail curls out behind the rump where it can be seen
  {
    const RigModel& M = *drawRig("pig"); const LowPolyCreature C = buildSynth("pig");
    const RigPart& tp = M.parts[M.find("tail")];
    mat4 A = glm::translate(mat4(1), tp.pivot * 16.f);
    if (tp.rest.x) A = glm::rotate(A, tp.rest.x, vec3(1, 0, 0));
    float back = -1e9f;
    if (const LowPolyMesh* t = meshOf(C, M, "tail")) for (auto& v : t->md.verts) back = std::max(back, vec3(A * vec4(t->at(v), 1)).z);
    const LowPolyMesh* b = meshOf(C, M, "body");
    const float rump = b ? meshBox(*b).hi.z : 0;
    CHECK(back > rump + 1.2f, "the pig's tail curls out %.2f px behind its rump", back - rump);
  }
  // gear (a chest, a saddle bag, a horse's armour) is a bevelled box painted from its picture
  {
    CreaturePics pics; for (auto& f : pics) f.assign(32 * 32, voxRGBA(120, 80, 40));
    LowPolyMesh g; buildLowPolyBox(pics, vec3(8, 7, 3), g);
    int corners = 0; bool own = true;
    for (int c = 0; c < 8; c++) { const vec3 k((c & 1) ? 4 : -4, (c & 2) ? 3.5f : -3.5f, (c & 4) ? 1.5f : -1.5f); for (auto& v : g.md.verts) if (glm::length(g.at(v) - k) < 0.05f) { corners++; break; } }
    for (size_t q = 0; q < g.md.quads(); q++) own = own && quadCol(g, q) == (voxRGBA(120, 80, 40) & 0xFFFFFFu);
    CHECK(planeCount(g) > 6 && corners == 0 && own && g.md.tex, "gear is a bevelled box painted from its picture (%zu planes)", planeCount(g));
  }
}

// ------------------------------------------------------------------ babies, and the looks
static void checkBabyAndLook() {
  printf("babies, and which look is low-poly\n");
  std::vector<std::pair<std::string, std::string>> kinds;   // creature type, model
  for (const char* k : SPECIES) kinds.push_back({k, k});
  for (const char* t : QUADS) if (const CreatureType* T = creatureType(t)) kinds.push_back({t, T->model});
  int good = 0; std::string bad;
  for (auto& [type, key] : kinds) {
    const RigModel* MP = drawRig(key);
    if (!MP) { bad += " " + type; continue; }
    const RigModel& M = *MP; const LowPolyCreature C = buildSynth(key.c_str());
    Creature m(type); m.baby = true; m.pos = vec3(0); m.yaw = 0; m.age = 0; m.onGround = true; m.walkAmt = 0;
    rigPose(m, M, creatureBase(m, true));
    // the baby as drawn plain (the grown model, smaller) and with its own proportions
    auto bounds = [&](bool own, int only) {
      Box b;
      for (size_t i = 0; i < M.parts.size(); i++) {
        if ((only >= 0 && (int)i != only) || !C.shaped[i] || !rigPartPosed(m, (int)i) || !rigPartShown(m, M.parts[i])) continue;
        const mat4 X = m.mats[i] * (own && i < C.baby.size() ? C.baby[i] : mat4(1));
        for (auto& v : C.part[i].md.verts) b.add(vec3(X * vec4(C.part[i].at(v) / 16.f, 1)));
      }
      return b;
    };
    const int head = M.find("head"), body = M.find("body");
    if (C.baby.size() != M.parts.size() || head < 0 || body < 0) { bad += " " + type + "(no proportions)"; continue; }
    const Box all0 = bounds(false, -1), all1 = bounds(true, -1), h0 = bounds(false, head), h1 = bounds(true, head), b0 = bounds(false, body), b1 = bounds(true, body);
    const float headK = (h1.hi.x - h1.lo.x) / std::max(1e-4f, h0.hi.x - h0.lo.x);
    const float legK = b1.lo.y / std::max(1e-4f, b0.lo.y);   // (how high the body is held: the legs' length)
    if (headK > 1.18f && legK < 0.92f && std::fabs(all1.lo.y - all0.lo.y) < 0.04f) good++;
    else bad += " " + type + strFormat("(head x%.2f, legs x%.2f, feet %.3f -> %.3f)", headK, legK, all0.lo.y, all1.lo.y);
  }
  CHECK(bad.empty(), "%d babies with a bigger head on shorter legs, their feet on the ground%s", good, bad.c_str());
  bool voxel = true;
  for (auto& [type, key] : kinds) if (const RigModel* M = drawRig(key)) voxel = voxel && !lowPolyCreatureFor(*M, 0) && lowPolyCreatureFor(*M, 1);
  CHECK(voxel, "the voxel look keeps the voxel animals; the low-poly look shapes them");
  bool others = true;
  for (const char* key : {"skeleton", "zombie_pigman"}) if (const RigModel* M = rigModel(key)) others = others && !lowPolyCreatureFor(*M, 1) && lowPolyCreatureBudget(*M) == 0;
  if (const RigModel* M = rigModel("pig")) { RigModel N = *M; N.key = "no_such_creature"; N.packBase.clear(); others = others && !lowPolyCreatureFor(N, 1) && lowPolyCreatureBudget(N) == 0; }   // (every creature is shaped now: one that isn't)
  CHECK(others, "a creature not shaped yet keeps its voxel model in both looks");
}

// ------------------------------------------------------------------ the kinds an import replaces
// An imported body (data/local_models, rig "beast": a voxel list, not ours to reshape) is drawn in the voxel look exactly as
// it was; the low-poly look draws the game's own body of that kind, shaped. The sim keeps to the import's rig (everyone
// agrees on it) and takes blows on either body, so what any look shows can be hit; a rider sits on the higher back.
static const char* IMPORTED[] = {"bison", "brown_bear", "crocodile", "elephant", "gazelle", "kangaroo", "moose", "raccoon", "snow_leopard", "tiger",
  "crow", "toucan", "hummingbird", "roadrunner", "bald_eagle", "seagull", "orca", "lobster", "rattlesnake", "rattlesnake_desert", "green_snake", "green_snake_emerald"};
static vec3 partCentre(const Creature& c, const RigModel& M, int i) { const RigPart& p = M.parts[i]; return vec3(c.mats[i] * vec4((p.min + p.max) * 0.5f, 1)); }
static void checkImported() {
  printf("the kinds an imported body replaces: our own, shaped, in the low-poly look\n");
  int imports = 0, drawn = 0, shaped = 0; std::string bad;
  for (const char* k : IMPORTED) {
    const RigModel* I = rigModel(k);
    if (!I || I->rig != "beast") { bad += std::string(" ") + k + "(no import here)"; continue; }
    imports++;
    if (lowPolySpeciesOf(*I).empty()) bad += std::string(" ") + k + "(the import not shaped)";
    const RigModel* O = ownRigModel(k);
    if (!O || !O->own || O->rig == "beast") { bad += std::string(" ") + k + "(no own body)"; continue; }
    if (creatureDrawRig(k, 0) == I && creatureDrawRig(k, 1) == I) drawn++; else bad += std::string(" ") + k + "(drawn on the wrong rig)";   // (both looks: its own cubed model, rounded in the low-poly look)
    LowPolyCreature C;
    if (lowPolySpeciesOf(*O).empty() || !buildLowPolyCreature(*O, synthPics(*O), std::vector<u8>(O->parts.size(), 0), C)) { bad += std::string(" ") + k + "(own body not shaped)"; continue; }
    bool all = true;
    for (size_t i = 0; i < O->parts.size(); i++) if (!(O->parts[i].vox.is_object() || O->parts[i].vox.is_array()) && (!C.shaped[i] || C.part[i].md.verts.empty()) && !doubled(*O, O->parts[i].name)) all = false;
    if (all) shaped++; else bad += std::string(" ") + k + "(a part of its own body unshaped)";
  }
  CHECK(bad.empty() && imports == 22 && drawn == 22 && shaped == 22, "%d imported bodies: the voxel look draws the import, the low-poly look our own body (%d), shaped (%d)%s", imports, drawn, shaped, bad.c_str());
  // blows: a ray at any part of either body lands (an own-body hit counts as one of the import's parts); beside it, misses
  int rays = 0, hits = 0; bad.clear();
  for (const char* k : IMPORTED) {
    const RigModel* I = rigModel(k); const RigModel* O = ownRigModel(k);
    if (!I || !O || !creatureType(k)) continue;
    Creature c(k); c.pos = vec3(0); c.yaw = 0; c.age = 0; c.onGround = true; c.walkAmt = 0;
    for (const RigModel* R : {O, I}) {
      rigPose(c, *R, creatureBase(c, false));
      std::vector<vec3> aims;
      for (size_t i = 0; i < R->parts.size(); i++) {
        const vec3 n = (R->parts[i].max - R->parts[i].min) * 16.f;
        if (rigPartPosed(c, (int)i) && rigPartShown(c, R->parts[i]) && n.x > 0.6f && n.y > 0.6f && n.z > 0.6f) aims.push_back(partCentre(c, *R, (int)i));
      }
      for (const vec3& a : aims) {
        rays++;
        const vec3 o = a + vec3(0, 0, -14);   // (well clear of the longest body)
        if (R == I) { rigPose(c, *I, creatureBase(c, false)); if (rigHitPart(c, *I, o, vec3(0, 0, 1)) < 0) { rays--; continue; } }   // (what the import alone can't be hit at)
        float t = -1; const int pi = rigHitPartAny(c, *I, o, vec3(0, 0, 1), &t);
        if (pi >= 0 && pi < (int)I->parts.size() && t > 0 && t < 14.5f) hits++;
        else if (bad.size() < 400) bad += std::string(" ") + k + (R == O ? "(own part missed)" : "(import part missed)");
      }
    }
    rigPose(c, *I, creatureBase(c, false));
    const float side = std::max(c.w, c.h) * 3 + 4;
    if (rigHitPartAny(c, *I, vec3(side, c.h * 0.5f, -6), vec3(0, 0, 1)) >= 0) bad += std::string(" ") + k + "(hit beside it)";
    // a blade through the own body's middle lands
    rigPose(c, *O, creatureBase(c, false));
    const int ob = O->find("body") >= 0 ? O->find("body") : 0;
    const vec3 m = partCentre(c, *O, ob);
    if (rigSegHitPartAny(c, *I, m + vec3(-2, 0, 0), m + vec3(2, 0, 0)) < 0) bad += std::string(" ") + k + "(blade missed its body)";
  }
  CHECK(bad.empty() && rays > 100, "a blow at what either look shows lands (%d of %d rays), beside it misses%s", hits, rays, bad.c_str());
  // riding: the seat is on the higher of the two backs (neither body swallows the rider)
  bad.clear(); int mounts = 0; std::string badOwn;
  for (const char* k : IMPORTED) {
    const CreatureType* T = creatureType(k);
    const RigModel* I = rigModel(k); const RigModel* O = ownRigModel(k);
    if (!T || !T->mount || !I || !O) continue;
    mounts++;
    Creature c(k); c.pos = vec3(0); c.yaw = 0; c.age = 0; c.onGround = true;
    auto back = [&](const RigModel& R) {   // the top of the body over its middle
      rigPose(c, R, creatureBase(c, false));
      float top = 0;
      for (size_t i = 0; i < R.parts.size(); i++) {
        const std::string& n = R.parts[i].name;
        if (!rigPartPosed(c, (int)i) || !(n == "body" || n == "torso" || n == "upper_body" || n == "midbody" || n == "chest" || n == "back")) continue;
        const RigPart& p = R.parts[i];
        top = std::max(top, vec3(c.mats[i] * vec4((p.min.x + p.max.x) * 0.5f, p.max.y, (p.min.z + p.max.z) * 0.5f, 1)).y);
      }
      return top;
    };
    const float bi = back(*I), bo = back(*O), seat = c.riderSeatY();
    if (bi <= 0 || bo <= 0 || seat < std::max(bi, bo) - 0.12f || seat > std::max(bi, bo) + 0.35f) bad += std::string(" ") + k + strFormat("(seat %.2f, backs %.2f / %.2f)", seat, bi, bo);
    // drawn on its own body in the low-poly look, a rider comes down onto that back (render/char_layer.cpp)
    const float own = c.riderSeatYIn(true);
    if (own > seat + 1e-4f || own < bo - 0.12f || own > bo + 0.35f) badOwn += std::string(" ") + k + strFormat("(own seat %.2f, its back %.2f)", own, bo);
  }
  CHECK(bad.empty() && mounts >= 3, "%d mounts: a rider sits on the higher back%s", mounts, bad.c_str());
  CHECK(badOwn.empty(), "drawn on its own body, a rider sits on that back%s", badOwn.c_str());
}

// ------------------------------------------------------------------ the second pass: bends, manes, gills, bands, ragdolls
static float centreZAt(const LowPolyMesh& m, float y) {   // the middle (front to back) of where the plane at height y cuts it
  float lo = 1e9f, hi = -1e9f;
  for (size_t q = 0; q + 3 < m.md.verts.size(); q += 4) for (int k = 0; k < 4; k++) {
    const vec3 a = m.at(m.md.verts[q + k]), b = m.at(m.md.verts[q + (k + 1) % 4]);
    if ((a.y - y) * (b.y - y) > 0 || a.y == b.y) continue;
    const float z = a.z + (b.z - a.z) * (y - a.y) / (b.y - a.y);
    lo = std::min(lo, z); hi = std::max(hi, z);
  }
  return (lo + hi) * 0.5f;
}
static void checkSecondPass() {
  printf("knees and hocks, manes, gills, bands, ragdolls\n");
  // a hind leg bends back at the hock: its thigh slants back down to it, its shin forward again to the foot; a front leg is
  // not a straight column either (a knee forward)
  int bent = 0, legs = 0; std::string bad;
  for (const char* t : QUADS) {
    const RigModel* M = modelOfType(t);
    if (!M) continue;
    const LowPolyCreature C = buildSynth(M->key.c_str());
    for (size_t i = 0; i < M->parts.size(); i++) {
      const RigPart& p = M->parts[i];
      if (p.role != "qleg" || p.parent >= 0 || !C.shaped[i] || C.part[i].md.verts.empty()) continue;
      legs++;
      const LowPolyMesh& m = C.part[i];
      const float lo = boxMin(p).y, hi = boxMax(p).y;
      const float len = hi - lo;
      const bool knee = M->find("shin" + p.name.substr(3)) >= 0;
      const float zTop = centreZAt(m, hi - 0.1f), zBot = centreZAt(m, lo + (knee ? 0.1f : len * 0.4f)), zMid = centreZAt(m, lo + len * 0.55f);
      const float off = knee ? zBot - zTop : zMid - (zTop + zBot) * 0.5f;   // (+: back)
      const bool ok = p.front ? off <= -0.02f * len : off >= 0.04f * len;
      if (ok) bent++; else if (bad.size() < 300) bad += std::string(" ") + t + "." + p.name + strFormat("(%.2f)", off);
    }
  }
  CHECK(bad.empty() && legs > 80, "legs bend at the knee and the hock (%d of %d)%s", bent, legs, bad.c_str());
  // the lion's mane and the horse's mane and tail have volume
  {
    const RigModel& L = *modelOfType("lion"); const LowPolyCreature C = buildSynth(L.key.c_str());
    const LowPolyMesh* m = meshOf(C, L, "mane"); const RigPart& p = L.parts[L.find("mane")];
    const Box b = m ? meshBox(*m) : Box();
    CHECK(m && planeCount(*m) >= 60 && b.hi.x > boxMax(p).x + 0.5f && b.lo.x < boxMin(p).x - 0.5f, "the lion's mane is full: locks standing out round its face (%zu planes)", m ? planeCount(*m) : 0);
  }
  {
    const RigModel& H = *modelOfType("horse"); const LowPolyCreature C = buildSynth(H.key.c_str());
    const LowPolyMesh* mane = meshOf(C, H, "mane"); const LowPolyMesh* tail = meshOf(C, H, "tail");
    const RigPart& tp = H.parts[H.find("tail")];
    const float tw = tail ? widthAt(*tail, boxMin(tp).y + (boxMax(tp).y - boxMin(tp).y) * 0.4f) : 0;
    CHECK(mane && meshBox(*mane).hi.x - meshBox(*mane).lo.x >= 2.6f && planeCount(*mane) >= 40, "the horse's mane has volume (%.2f across)", mane ? meshBox(*mane).hi.x - meshBox(*mane).lo.x : 0.f);
    CHECK(tail && tw >= (boxMax(tp).x - boxMin(tp).x) * 1.1f, "its tail is full (%.2f across where the box is %.2f)", tw, boxMax(tp).x - boxMin(tp).x);
  }
  // the axolotl's gills are feathery: fronds, each with barbs
  {
    const RigModel& A = *modelOfType("axolotl"); const LowPolyCreature C = buildSynth(A.key.c_str());
    bool ok = true; size_t least = 1000;
    for (const char* g : {"gillT", "gillL", "gillR"}) { const LowPolyMesh* m = meshOf(C, A, g); const size_t n = m ? planeCount(*m) : 0; least = std::min(least, n); ok = ok && n >= 40; }
    CHECK(ok, "the axolotl's gills are feathery (at least %zu planes each)", least);
  }
  // a look's leg bands hug the slimmer legs
  {
    std::string bb; int bands = 0;
    for (const char* key : {"pig_pinkfooted", "cow_wooly", "horse_draft"}) {
      const RigModel* M = drawRig(key);
      if (!M) { bb += std::string(" ") + key; continue; }
      const LowPolyCreature C = buildSynth(key);
      for (size_t i = 0; i < M->parts.size(); i++) {
        const RigPart& p = M->parts[i];
        if (p.name.rfind("v_band", 0) != 0 || p.parent < 0 || !C.shaped[i] || C.part[i].md.verts.empty()) continue;
        const LowPolyMesh& leg = C.part[p.parent]; const LowPolyMesh& band = C.part[i];
        const float y = (boxMin(p).y + boxMax(p).y) * 0.5f, wl = widthAt(leg, y), wb = widthAt(band, y);
        bands++;
        if (!(wb > wl && wb < wl + 0.9f)) bb += std::string(" ") + key + "." + p.name + strFormat("(band %.2f, leg %.2f)", wb, wl);
      }
    }
    CHECK(bb.empty() && bands >= 12, "%d leg bands fit snug round the legs%s", bands, bb.c_str());
  }
  // a baby's ragdoll keeps its baby proportions
  {
    Creature c("pig"); c.baby = true;
    CreatureRagdoll r; creatureRagdollFields(r, c);
    CHECK(r.baby && r.model == c.modelKey(), "a baby's ragdoll is drawn a baby");
  }
}

int main(int argc, char** argv) {
  std::string ud = (fs::temp_directory_path() / "dq-test-lowpoly-animals").string();
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) ud = argv[++i];
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--table") { printTable(i + 1 < argc && argv[i + 1][0] != '-' ? argv[i + 1] : ""); return 0; }
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--budgets") { printBudgets(); return 0; }
  checkBuilds();
  checkShapes();
  checkSheep();
  checkQuadShapes();
  checkBabyAndLook();
  checkImported();
  checkSecondPass();
  TileSet ts;
  if (loadBuiltinTiles(ts)) checkPictures(ts, "our own tiles"); else CHECK(false, "the built-in tiles load");
  applyResourcePack(ts, "");
  checkPictures(ts, "the built-in pack's skins");
  printf("%d passed, %d failed\n", passes, fails);
  return fails;
}
