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

// ------------------------------------------------------------------ every look builds, every part shaped, in budget, no box
static std::map<std::string, size_t> triCounts;
static void checkBuilds() {
  printf("every look of the four builds low-poly\n");
  std::set<std::string> found;
  int looks = 0, good = 0;
  for (auto& [key, def] : reg().models.items()) {
    const RigModel* M = rigModel(key);
    if (!M) continue;
    const std::string sp = lowPolySpeciesOf(*M);
    if (sp.empty() || std::find(std::begin(SPECIES), std::end(SPECIES), sp) == std::end(SPECIES)) continue;   // (the farm animals; other families have tests of their own)
    looks++; found.insert(sp);
    LowPolyCreature C;
    const auto pics = synthPics(*M);
    const std::vector<u8> hidden(M->parts.size(), 0);
    if (!buildLowPolyCreature(*M, pics, hidden, C)) { CHECK(false, "%s builds", key.c_str()); continue; }
    std::string bad;
    for (size_t i = 0; i < M->parts.size(); i++) {
      const RigPart& p = M->parts[i];
      // a look's trappings stay voxels, but for a coat, a puff of fluff or a fringe: shells shaped like the wool
      const bool coat = p.name.rfind("v_coat", 0) == 0 || p.name.rfind("v_puff", 0) == 0 || p.name.rfind("v_fringe", 0) == 0;
      if (p.name.rfind("v_", 0) == 0 && !coat) { if (C.shaped[i]) bad += " " + p.name + "(a trapping shaped)"; continue; }
      if (!C.shaped[i] || C.part[i].md.verts.empty()) { bad += " " + p.name + "(not built)"; continue; }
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
    if (key == sp) triCounts[sp] = tris;
    if (!bad.empty() || tris > budget || budget == 0) CHECK(false, "%s: all its parts shaped, painted its own colours, no box, %zu triangles of %zu:%s", key.c_str(), tris, budget, bad.c_str());
    else good++;
  }
  CHECK(found.size() == 4, "the pig, the cow, the sheep and the chicken are all shaped (%zu found)", found.size());
  CHECK(looks >= 30 && good == looks, "%d looks of theirs, %d with every part shaped in its own colours within budget", looks, good);
  for (const char* s : SPECIES) printf("    %s: %zu triangles (budget %zu)\n", s, triCounts[s], rigModel(s) ? lowPolyCreatureBudget(*rigModel(s)) : 0);
}
// --table: each part's triangles
static void printTable() {
  for (const char* key : {"pig", "cow", "sheep", "chicken", "cow_wooly", "chicken_silkie"}) {
    const RigModel& M = *rigModel(key);
    LowPolyCreature C; buildLowPolyCreature(M, synthPics(M), std::vector<u8>(M.parts.size(), 0), C);
    printf("%s (%zu):", key, C.triangles());
    for (size_t i = 0; i < M.parts.size(); i++) if (C.shaped[i]) printf(" %s %zu", M.parts[i].name.c_str(), C.part[i].tris());
    printf("\n");
  }
}

// ------------------------------------------------------------------ shaped like the animals
static LowPolyCreature buildSynth(const char* key) {
  const RigModel* M = rigModel(key);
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
    const RigModel& M = *rigModel("pig"); const LowPolyCreature C = buildSynth("pig");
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
    const RigModel& M = *rigModel("cow"); const LowPolyCreature C = buildSynth("cow");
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
    const RigModel& M = *rigModel("chicken"); const LowPolyCreature C = buildSynth("chicken");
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
  const RigModel& M = *rigModel("sheep"); const LowPolyCreature C = buildSynth("sheep");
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
  for (const char* key : {"pig", "cow", "sheep", "chicken", "pig_piebald", "cow_dairy", "chicken_amber", "sheep_patched"}) {
    const RigModel* M = rigModel(key);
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
  const RigModel& M = *rigModel("pig");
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

// ------------------------------------------------------------------ a baby, and the looks
static void checkBabyAndLook() {
  printf("babies, and which look is low-poly\n");
  for (const char* key : SPECIES) {
    const RigModel& M = *rigModel(key); const LowPolyCreature C = buildSynth(key);
    auto bounds = [&](bool baby) {
      Creature m(key); m.baby = baby; m.pos = vec3(0); m.yaw = 0; m.age = 0; m.onGround = true; m.walkAmt = 0;
      rigPose(m, M, creatureBase(m, true));
      Box b;
      for (size_t i = 0; i < M.parts.size(); i++) {
        if (!C.shaped[i] || !rigPartPosed(m, (int)i) || !rigPartShown(m, M.parts[i])) continue;
        for (auto& v : C.part[i].md.verts) b.add(vec3(m.mats[i] * vec4(C.part[i].at(v) / 16.f, 1)));
      }
      return b;
    };
    const Box a = bounds(false), b = bounds(true);
    const float k = (b.hi.y - b.lo.y) / std::max(1e-3f, a.hi.y - a.lo.y);
    CHECK(a.ok() && b.ok() && std::fabs(k - 0.55f) < 0.03f, "a baby %s builds, %.2f the size of a grown one", key, k);
    CHECK(std::fabs(a.lo.y) < 0.07f && std::fabs(b.lo.y) < 0.05f, "both stand on their feet (lowest %.3f, %.3f)", a.lo.y, b.lo.y);
  }
  bool voxel = true;
  for (const char* key : SPECIES) voxel = voxel && !lowPolyCreatureFor(*rigModel(key), 0) && lowPolyCreatureFor(*rigModel(key), 1);
  CHECK(voxel, "the voxel look keeps the voxel animals; the low-poly look shapes them");
  bool others = true;
  for (const char* key : {"wolf", "horse_chestnut", "skeleton", "flying_pig", "zombie_pigman"}) if (const RigModel* M = rigModel(key)) others = others && !lowPolyCreatureFor(*M, 1) && lowPolyCreatureBudget(*M) == 0;
  CHECK(others, "an animal not shaped yet keeps its voxel model in both looks");
}

int main(int argc, char** argv) {
  std::string ud = (fs::temp_directory_path() / "dq-test-lowpoly-animals").string();
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) ud = argv[++i];
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--table") { printTable(); return 0; }
  checkBuilds();
  checkShapes();
  checkSheep();
  checkBabyAndLook();
  TileSet ts;
  if (loadBuiltinTiles(ts)) checkPictures(ts, "our own tiles"); else CHECK(false, "the built-in tiles load");
  applyResourcePack(ts, "");
  checkPictures(ts, "the built-in pack's skins");
  printf("%d passed, %d failed\n", passes, fails);
  return fails;
}
