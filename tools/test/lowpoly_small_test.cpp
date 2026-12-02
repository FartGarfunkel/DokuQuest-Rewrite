// tools/test/lowpoly_small_test.cpp — headless checks for the birds, fish and other small animals in the low-poly look
// (assets/creature_lowpoly.h, assets/creature_lowpoly_small.cpp): every look of theirs builds with all its rig parts (a
// look's own trappings stay voxels), within its triangle budget; no part is a plain box; each is painted from its own
// pictures (synthetic ones, our own tiles, the built-in pack's skins); each is shaped like the animal (beaks, feathered
// wings and fanned tails, toes; streamlined fish with fins and forked tails or flukes; a squid's tapering arms and a
// jellyfish's hollow bell; a snake's tapering round segments, a rattle, a forked tongue; insects' thin legs and wings;
// a bat's scalloped membranes; a turtle's domed shell; a frog's eyes and webbed feet; a spider's egg-shaped abdomen,
// pointed legs, fangs and glowing eyes; pincers and a stinger; a whale's flukes); a baby is the same model at its size;
// the voxel look never changes.
// No GL. Run: ./build/test_lowpoly_small [--userdir dir] [--table] (exit code = failures)
#include "assets/creature_lowpoly.h"
#include "assets/tileset.h"
#include "render/creature_models.h"
#include "render/creature_layer.h"
#include "sim/creature_rig.h"
#include "sim/creature.h"
#include "core/registry.h"
#include "core/init.h"
#include <set>
#include <map>
#include <cstdio>
#include <cmath>
#include <algorithm>
#include <functional>

using namespace dq;
static int fails = 0, passes = 0;
#define CHECK(c, ...) do { if (c) { printf("  ok   " __VA_ARGS__); passes++; } else { printf("  FAIL " __VA_ARGS__); fails++; } printf("\n"); } while (0)

// the models shaped here (a variant finds its species by packBase); the mobs the brief names, which use them
static const std::vector<std::string> SPECIES = {
  "turkey", "duck", "mallard", "parrot_red", "parrot_green", "parrot_blue", "parrot_gray", "moa", "crow", "toucan", "hummingbird", "roadrunner", "bald_eagle", "seagull",
  "cod", "salmon", "tropical_orange", "tropical_blue", "tropical_pink", "pufferfish", "dolphin", "shark", "end_fish", "orca",
  "squid", "glow_squid", "cubozoa", "hydrogen_jellyfish",
  "stone_mite", "rattlesnake", "green_snake", "adder",
  "bee", "dragonfly", "firefly", "bat", "silk_moth", "turtle", "frog",
  "spider", "cave_spider", "scorpion", "broodmother", "lobster", "aerwhale"};
static const std::vector<std::string> MOBS = {
  "bald_eagle", "cockatrice", "crow", "duck", "hummingbird", "moa", "parrot", "roadrunner", "seagull", "toucan", "turkey",
  "cod", "dolphin", "end_fish", "orca", "pufferfish", "salmon", "shark", "tropical_fish",
  "cubozoa", "glow_squid", "hydrogen_jellyfish", "squid", "adder", "green_snake", "rattlesnake", "stone_mite",
  "bee", "dragonfly", "firefly", "bat", "silk_moth", "turtle", "frog",
  "broodmother", "cave_spider", "lobster", "rift_spider", "scorpion", "spider", "aerwhale"};
static bool mine(const std::string& sp) { return std::find(SPECIES.begin(), SPECIES.end(), sp) != SPECIES.end(); }

static vec3 rgbOf(u32 c) { return vec3(c & 255, (c >> 8) & 255, (c >> 16) & 255); }
static u32 quadCol(const LowPolyMesh& m, size_t q) { return lowPolyQuadColour(m, q) & 0xFFFFFFu; }
static bool isTex(const LowPolyMesh& m, size_t q) { return (m.md.verts[q * 4].nao & 7) == VOXEL_FACE_TEX; }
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
struct Box {
  vec3 lo{1e9f}, hi{-1e9f};
  void add(vec3 p) { lo = glm::min(lo, p); hi = glm::max(hi, p); }
  bool ok() const { return lo.x <= hi.x; }
  vec3 size() const { return ok() ? hi - lo : vec3(0); }
  vec3 mid() const { return (lo + hi) * 0.5f; }
};
static Box meshBox(const LowPolyMesh& m) { Box b; for (auto& v : m.md.verts) b.add(m.at(v)); return b; }
// where the mesh's edges cross the plane at `at` along an axis: the outline of that cross-section
static std::vector<vec3> cutPts(const LowPolyMesh& m, int ax, float at) {
  std::vector<vec3> out;
  for (size_t q = 0; q + 3 < m.md.verts.size(); q += 4) for (int k = 0; k < 4; k++) {
    const vec3 a = m.at(m.md.verts[q + k]), c = m.at(m.md.verts[q + (k + 1) % 4]);
    if ((a[ax] - at) * (c[ax] - at) > 0 || a[ax] == c[ax]) { if (std::fabs(a[ax] - at) < 1e-4f) out.push_back(a); continue; }
    out.push_back(a + (c - a) * ((at - a[ax]) / (c[ax] - a[ax])));
  }
  return out;
}
static Box cut(const LowPolyMesh& m, int ax, float at) { Box b; for (const vec3& p : cutPts(m, ax, at)) b.add(p); return b; }
// the cross-section's extent along `ext`, a fraction f of the way along the mesh's own length on axis ax
static float extentAt(const LowPolyMesh& m, int ax, float f, int ext) {
  const Box b = meshBox(m);
  return cut(m, ax, b.lo[ax] + (b.hi[ax] - b.lo[ax]) * f).size()[ext];
}
// the cross-section across the mesh at fraction f along axis ax, as the stretches it covers along ext (each plane cut is
// a stretch; overlapping ones joined): a pair of wings is two
static std::vector<vec2> spans(const LowPolyMesh& m, int ax, float f, int ext) {
  const Box b = meshBox(m);
  const float at = b.lo[ax] + (b.hi[ax] - b.lo[ax]) * f;
  std::vector<vec2> iv;
  for (size_t q = 0; q + 3 < m.md.verts.size(); q += 4) {
    float lo = 1e9f, hi = -1e9f;
    for (int k = 0; k < 4; k++) {
      const vec3 a = m.at(m.md.verts[q + k]), c = m.at(m.md.verts[q + (k + 1) % 4]);
      if ((a[ax] - at) * (c[ax] - at) > 0 || a[ax] == c[ax]) continue;
      const float e = (a + (c - a) * ((at - a[ax]) / (c[ax] - a[ax])))[ext];
      lo = std::min(lo, e); hi = std::max(hi, e);
    }
    if (lo <= hi) iv.push_back(vec2(lo, hi));
  }
  std::sort(iv.begin(), iv.end(), [](vec2 a, vec2 b) { return a.x < b.x; });
  std::vector<vec2> out;
  for (const vec2& v : iv) { if (!out.empty() && v.x <= out.back().y + 0.05f) out.back().y = std::max(out.back().y, v.y); else out.push_back(v); }
  return out;
}
static float chords(const LowPolyMesh& m, int ax, float f, int ext) { float s = 0; for (const vec2& v : spans(m, ax, f, ext)) s += v.y - v.x; return s; }
static vec3 boxMin(const RigPart& p) { return p.min * 16.f; }
static vec3 boxMax(const RigPart& p) { return p.max * 16.f; }
// points of the mesh in clusters (gap > `gap` apart along x): how many separate things a slice crosses
static int clustersX(std::vector<float> xs, float gap) {
  if (xs.empty()) return 0;
  std::sort(xs.begin(), xs.end());
  int n = 1; for (size_t i = 1; i < xs.size(); i++) if (xs[i] - xs[i - 1] > gap) n++;
  return n;
}
static int clusters2(const std::vector<vec2>& pts, float gap) {   // connected groups of points within gap of each other
  std::vector<int> g(pts.size(), -1); int n = 0;
  for (size_t i = 0; i < pts.size(); i++) {
    if (g[i] >= 0) continue;
    g[i] = n; std::vector<size_t> st{i};
    while (!st.empty()) { size_t a = st.back(); st.pop_back(); for (size_t j = 0; j < pts.size(); j++) if (g[j] < 0 && glm::length(pts[a] - pts[j]) <= gap) { g[j] = n; st.push_back(j); } }
    n++;
  }
  return n;
}

// each part's pictures in a colour of its own (by its index), with a few clear texels
static u32 colOf(int i) { return voxRGBA(40 + (i * 37) % 200, 240 - (i * 23) % 180, 30 + (i * 53) % 200); }
static std::vector<CreaturePics> synthPics(const RigModel& M) {
  std::vector<CreaturePics> pics(M.parts.size());
  for (size_t i = 0; i < M.parts.size(); i++) {
    if (M.parts[i].vox.is_object() || M.parts[i].vox.is_array()) continue;
    for (auto& f : pics[i]) { f.assign(32 * 32, colOf((int)i)); f[5] = f[700] = 0; }
  }
  return pics;
}
static LowPolyCreature buildSynth(const std::string& key) {
  const RigModel* M = rigModel(key);
  LowPolyCreature C;
  if (M) buildLowPolyCreature(*M, synthPics(*M), std::vector<u8>(M->parts.size(), 0), C);
  return C;
}
static const LowPolyMesh* meshOf(const LowPolyCreature& C, const RigModel& M, const std::string& part) {
  const int i = M.find(part);
  return i >= 0 && i < (int)C.part.size() && C.shaped[i] && !C.part[i].md.verts.empty() ? &C.part[i] : nullptr;
}
static const RigPart& rp(const RigModel& M, const std::string& n) { static RigPart none; const int i = M.find(n); return i >= 0 ? M.parts[i] : none; }

// ------------------------------------------------------------------ every look builds, every part shaped, in budget, no box
static std::map<std::string, size_t> triCounts;
static bool isTrapping(const RigPart& p) { return p.name.rfind("v_", 0) == 0; }
static void checkBuilds() {
  printf("every look of the small animals builds low-poly\n");
  std::set<std::string> found;
  int looks = 0, good = 0;
  for (auto& [key, def] : reg().models.items()) {
    const RigModel* M = rigModel(key);
    if (!M) continue;
    const std::string sp = lowPolySpeciesOf(*M);
    if (sp.empty() || !mine(sp)) continue;
    looks++; found.insert(sp);
    LowPolyCreature C;
    const auto pics = synthPics(*M);
    if (!buildLowPolyCreature(*M, pics, std::vector<u8>(M->parts.size(), 0), C)) { CHECK(false, "%s builds", key.c_str()); continue; }
    std::string bad;
    for (size_t i = 0; i < M->parts.size(); i++) {
      const RigPart& p = M->parts[i];
      // (a look's own trappings too: moss, barnacles, crystals, an egg sac, a lily pad, a harpoon)
      // a spider's glowing eyes are cut from its eye picture's spots (a plain synthetic picture has none to cut)
      if (p.name == "eyes" && p.glow) { if (!C.shaped[i]) bad += " eyes(not shaped)"; continue; }
      if (!C.shaped[i] || C.part[i].md.verts.empty()) { bad += " " + p.name + "(not built)"; continue; }
      const LowPolyMesh& m = C.part[i];
      std::set<int> allowed{(int)i};   // toes take their leg's colour
      if (p.name == "footR") allowed.insert(M->find("legR"));
      if (p.name == "footL") allowed.insert(M->find("legL"));
      for (size_t q = 0; q < m.md.quads(); q++) {
        const u32 c = quadCol(m, q);
        bool ok = false;
        for (int a : allowed) if (a >= 0 && (isTex(m, q) ? c == (colOf(a) & 0xFFFFFFu) : shadeOf(c, colOf(a)))) ok = true;
        if (p.vox.is_object() && !ok) ok = true;
        if (!ok) { bad += " " + p.name + "(a plane not its colour)"; break; }
      }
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
  CHECK(found.size() == SPECIES.size(), "all %zu small animals are shaped (%zu found)", SPECIES.size(), found.size());
  CHECK(looks >= 80 && good == looks, "%d looks of theirs, %d with every part shaped in its own colours within budget", looks, good);
  // the creatures named: each look of theirs is drawn low-poly
  std::string miss;
  for (const std::string& t : MOBS) {
    const CreatureType* T = creatureType(t);
    if (!T) { miss += " " + t + "(no such creature)"; continue; }
    std::vector<std::string> ms{T->model};
    for (auto& v : T->variants) ms.push_back(v);
    for (auto& v : T->vdefs) ms.push_back(v.model);
    for (auto& k : ms) { const RigModel* M = rigModel(k); if (!M || !lowPolyCreatureFor(*M, 1)) miss += " " + t + ":" + k; }
  }
  CHECK(miss.empty(), "every look of the %zu creatures named is shaped:%s", MOBS.size(), miss.c_str());
  size_t total = 0; for (auto& [k, n] : triCounts) total += n;
  printf("    triangles:");
  for (const std::string& s : SPECIES) printf(" %s %zu/%zu", s.c_str(), triCounts[s], rigModel(s) ? lowPolyCreatureBudget(*rigModel(s)) : 0);
  printf("\n");
}
static void printTable(const std::string& only) {
  std::vector<std::string> keys = SPECIES;
  if (!only.empty()) keys = {only};   // (any look: a kit creature's too)
  for (const std::string& key : keys) {
    if (!rigModel(key)) continue;
    const RigModel& M = *rigModel(key);
    LowPolyCreature C = buildSynth(key);
    printf("%s (%zu of %zu):", key.c_str(), C.triangles(), lowPolyCreatureBudget(M));
    for (size_t i = 0; i < M.parts.size(); i++) if (C.shaped[i]) printf(" %s %zu", M.parts[i].name.c_str(), C.part[i].tris());
    printf("\n");
  }
}

// ------------------------------------------------------------------ shaped like the animals
struct Model { std::string key; const RigModel* M; LowPolyCreature C; };
static Model model(const std::string& key) { Model m{key, rigModel(key), {}}; if (m.M) m.C = buildSynth(key); return m; }
static const LowPolyMesh* mesh(const Model& m, const std::string& part) { return m.M ? meshOf(m.C, *m.M, part) : nullptr; }

// a beak (or snout) running to a point at its front (-z): the tip's cross-section narrower than its box
static bool pointed(const LowPolyMesh* m, const RigPart& p, float frac) {
  if (!m) return false;
  const Box b = meshBox(*m);
  return cut(*m, 2, b.lo.z + 0.08f).size().x < (boxMax(p).x - boxMin(p).x) * frac;
}
// tapering along axis ax: the cross-section near the end at f1 narrower (on ext) than at f0 by the factor
static bool tapers(const LowPolyMesh* m, int ax, float f0, float f1, int ext, float factor) {
  if (!m) return false;
  const float a = extentAt(*m, ax, f0, ext), b = extentAt(*m, ax, f1, ext);
  return a > 0 && b > 0 && b < a * factor;
}

static void checkBirds() {
  printf("birds\n");
  const char* PERCH[] = {"parrot_red", "parrot_green", "parrot_blue", "parrot_gray", "crow", "toucan", "hummingbird", "roadrunner", "bald_eagle", "seagull"};
  for (const char* k : {"turkey", "duck", "mallard", "parrot_red", "moa", "crow", "toucan", "hummingbird", "roadrunner", "bald_eagle", "seagull"}) {
    const Model m = model(k);
    if (!m.M) { CHECK(false, "%s exists", k); continue; }
    const bool duck = std::string(k) == "duck" || std::string(k) == "mallard";
    const std::string beakName = duck ? "bill" : "beak";
    const LowPolyMesh* beak = mesh(m, beakName);
    const RigPart& bp = rp(*m.M, beakName);
    if (duck) {   // a bill: broad and flat to its rounded tip
      const Box b = beak ? meshBox(*beak) : Box();
      CHECK(beak && cut(*beak, 2, b.lo.z + 0.3f).size().x > (boxMax(bp).x - boxMin(bp).x) * 0.65f && b.size().y <= boxMax(bp).y - boxMin(bp).y + 0.05f,
            "the %s's bill is broad and flat", k);
    } else CHECK(pointed(beak, bp, 0.5f), "the %s's beak comes to a point", k);
    // wings: thin, tapering to tips swept back
    bool wings = true; std::string why;
    for (const char* w : {"wingR", "wingL"}) {
      const LowPolyMesh* wm = mesh(m, w); const RigPart& p = rp(*m.M, w);
      if (!wm) { wings = false; why += std::string(" ") + w + " not built"; continue; }
      const vec3 lo = boxMin(p), hi = boxMax(p);
      const bool tall = hi.y - lo.y >= hi.z - lo.z;   // (hangs at the side: its tips below; folded along the body: its tips behind)
      Box tip;
      if (tall) { tip = cut(*wm, 1, meshBox(*wm).lo.y + 0.5f); if (!(tip.ok() && tip.size().z < (hi.z - lo.z) * 0.7f && tip.mid().z > (lo.z + hi.z) * 0.5f)) { wings = false; why += std::string(" ") + w + " tip"; } }
      else { tip = cut(*wm, 2, meshBox(*wm).hi.z - 0.4f); if (!(tip.ok() && tip.size().y < (hi.y - lo.y) * 0.7f)) { wings = false; why += std::string(" ") + w + " tip"; } }
      if (meshBox(*wm).size().x > hi.x - lo.x + 0.3f) { wings = false; why += std::string(" ") + w + " thick"; }
    }
    CHECK(wings, "the %s's wings are thin and taper to swept-back tips%s", k, why.c_str());
    // feet: toes forward and back, splayed
    bool feet = true;
    for (const char* f : {"footR", "footL"}) { const LowPolyMesh* fm = mesh(m, f); feet = feet && fm && meshBox(*fm).lo.z < -1.4f && meshBox(*fm).hi.z > 0.4f && meshBox(*fm).size().x > 1.8f; }
    CHECK(feet, "the %s's feet have toes forward and back", k);
    bool legs = true;
    for (const char* l : {"legR", "legL"}) { const LowPolyMesh* lm = mesh(m, l); const RigPart& p = rp(*m.M, l); legs = legs && lm && meshBox(*lm).size().x < boxMax(p).x - boxMin(p).x + 0.75f && tapers(lm, 1, 0.85f, 0.3f, 0, 0.95f); }
    CHECK(legs, "its legs are thin, the shank narrower than the thigh");
    const LowPolyMesh* head = mesh(m, "head");
    CHECK(head && extentAt(*head, 1, 0.97f, 0) < extentAt(*head, 1, 0.6f, 0) * 0.9f, "its head is rounded on top");
  }
  for (const char* k : PERCH) {   // a perching bird's tail: feathers fanning out to their tips
    const Model m = model(k);
    const LowPolyMesh* t = mesh(m, "tailP");
    CHECK(t && extentAt(*t, 1, 0.1f, 0) > extentAt(*t, 1, 0.92f, 0) * 1.3f, "the %s's tail fans out from its root", k);
  }
  {   // hooked beaks: the tip curls down below the beak's middle
    bool hooked = true;
    for (const char* k : {"parrot_red", "parrot_blue", "bald_eagle"}) {
      const Model m = model(k); const LowPolyMesh* b = mesh(m, "beak"); const RigPart& p = rp(*m.M, "beak");
      hooked = hooked && b && cut(*b, 2, meshBox(*b).lo.z + 0.1f).hi.y < (boxMin(p).y + boxMax(p).y) * 0.5f;
    }
    CHECK(hooked, "a parrot's and an eagle's beak is hooked down at the tip");
    const Model t = model("toucan"); const LowPolyMesh* tb = mesh(t, "beak");
    CHECK(tb && meshBox(*tb).size().z >= 4.3f && meshBox(*tb).size().y > meshBox(*tb).size().x, "the toucan's beak is long and deep");
    const Model h = model("hummingbird"); const LowPolyMesh* hb = mesh(h, "beak");
    CHECK(hb && meshBox(*hb).size().z >= 3.3f && meshBox(*hb).size().x <= 0.6f, "the hummingbird's beak is a needle");
  }
  {   // the turkey's fan: round at its edge, narrow at its root; its wattle a drop
    const Model m = model("turkey"); const LowPolyMesh* f = mesh(m, "fan"); const RigPart& p = rp(*m.M, "fan");
    const float W = boxMax(p).x - boxMin(p).x;
    CHECK(f && extentAt(*f, 1, 0.96f, 0) < W * 0.85f && extentAt(*f, 1, 0.04f, 0) < W * 0.4f && extentAt(*f, 1, 0.65f, 0) > W * 0.8f, "the turkey's tail is a round fan");
    const LowPolyMesh* w = mesh(m, "wattle");
    CHECK(w && tapers(w, 1, 0.3f, 0.02f, 0, 0.9f), "its wattle hangs in a drop");
  }
  {   // the moa: a neck tapering up to its head, long legs with drumsticks
    const Model m = model("moa"); const LowPolyMesh* n = mesh(m, "neck");
    CHECK(n && tapers(n, 1, 0.1f, 0.9f, 0, 0.9f), "the moa's neck narrows up to its head");
    const LowPolyMesh* l = mesh(m, "legR");
    CHECK(l && extentAt(*l, 1, 0.8f, 0) > extentAt(*l, 1, 0.35f, 0) * 1.4f, "its legs are thick at the drumstick, thin at the shank");
  }
  {   // the duck's tail tuft and webbed feet
    const Model m = model("duck"); const LowPolyMesh* f = mesh(m, "footR");
    size_t flat = 0; if (f) for (size_t q = 0; q < f->md.quads(); q++) { vec3 a = f->at(f->md.verts[q * 4]), b = f->at(f->md.verts[q * 4 + 1]), c = f->at(f->md.verts[q * 4 + 2]); vec3 nn = glm::cross(b - a, c - a); if (glm::length(nn) > 1e-5f && std::fabs(glm::normalize(nn).y) > 0.95f) flat++; }
    CHECK(f && flat >= 4, "the duck's feet are webbed (%zu flat planes)", flat);
  }
}

static void checkFish() {
  printf("fish\n");
  for (const char* k : {"cod", "salmon", "tropical_orange", "tropical_blue", "tropical_pink", "pufferfish", "dolphin", "shark", "end_fish", "orca"}) {
    const Model m = model(k);
    if (!m.M) { CHECK(false, "%s exists", k); continue; }
    const std::string sk = k;
    const LowPolyMesh* body = mesh(m, "body");
    CHECK(body && tapers(body, 2, 0.45f, 0.02f, 0, 0.9f) && tapers(body, 2, 0.45f, 0.98f, 0, 0.8f) && tapers(body, 2, 0.45f, 0.98f, 1, 0.8f),
          "the %s's body is streamlined, tapering to its snout and its tail", k);
    const LowPolyMesh* tail = mesh(m, "tail");
    if (m.M->flukes) {
      const Box b = tail ? meshBox(*tail) : Box();
      CHECK(tail && b.size().y <= 1.4f && extentAt(*tail, 2, 0.8f, 0) > extentAt(*tail, 2, 0.05f, 0) * 1.3f, "the %s has flat flukes, swept back", k);
    } else {
      CHECK(tail && meshBox(*tail).size().y > extentAt(*tail, 2, 0.05f, 1) * 1.4f, "the %s's tail fin fans out from its root", k);
      if (sk == "cod" || sk == "salmon" || sk == "shark" || sk == "end_fish") {   // forked: nothing at the middle of its trailing edge
        bool notch = tail != nullptr;
        if (tail) { const Box b = meshBox(*tail); for (auto& v : tail->md.verts) { vec3 p = tail->at(v); if (p.z > b.hi.z - 0.25f && std::fabs(p.y) < b.size().y * 0.12f) notch = false; } }
        CHECK(notch, "the %s's tail is forked", k);
      }
    }
    if (mesh(m, "dorsal")) CHECK(tapers(mesh(m, "dorsal"), 1, 0.15f, 0.92f, 2, 0.5f), "the %s's dorsal fin narrows to its tip", k);
    else if (rp(*m.M, "dorsal").name.size()) CHECK(false, "the %s's dorsal fin built", k);
    bool fins = true;
    for (const char* f : {"finR", "finL"}) { const LowPolyMesh* fm = mesh(m, f); fins = fins && fm && meshBox(*fm).size().y <= 0.85f && tapers(fm, 0, f[3] == 'R' ? 0.25f : 0.75f, f[3] == 'R' ? 0.97f : 0.03f, 2, 0.75f); }
    CHECK(fins, "the %s's side fins are thin and taper", k);
  }
  {   // the pufferfish: round, and spiny when it puffs up
    const Model m = model("pufferfish");
    const LowPolyMesh* big = mesh(m, "big");
    CHECK(big && extentAt(*big, 2, 0.03f, 0) < 8 * 0.8f, "a puffed pufferfish is round");
    bool sp = true;
    const std::pair<const char*, vec3> dirs[] = {{"spikeS0", {0, 0, 1}}, {"spikeS1", {0, 0, -1}}, {"spikeS2", {1, 0, 0}}, {"spikeS3", {-1, 0, 0}}, {"spikeT", {0, 1, 0}}};
    for (auto& [n, d] : dirs) { const LowPolyMesh* s = mesh(m, n); float far = -1e9f; if (s) for (auto& v : s->md.verts) far = std::max(far, glm::dot(s->at(v), d)); sp = sp && s && far > 1.0f; }
    CHECK(sp, "its spines stand out all round it");
  }
  {   // the orca's white patches lie on its body
    const Model m = model("orca");
    const LowPolyMesh* body = mesh(m, "body");
    bool on = body != nullptr;
    for (const char* n : {"patchL", "patchR", "belly"}) {
      const LowPolyMesh* pm = mesh(m, n); const RigPart& p = rp(*m.M, n);
      if (!pm || !body) { on = false; continue; }
      const vec3 off = p.pivot * 16.f;   // (its space -> the body's)
      const Box pb = meshBox(*pm);
      const vec3 c = pb.mid() + off;
      if (n[0] == 'p') {   // the side of the body at its height and depth
        Box s; for (const vec3& q : cutPts(*body, 2, c.z)) if (std::fabs(q.y - c.y) < 1.0f) s.add(q);
        const float X = c.x < 0 ? -s.lo.x : s.hi.x;
        on = on && s.ok() && std::fabs(std::fabs(c.x) - X) < 0.7f;
      } else {
        const Box s = cut(*body, 2, c.z);
        on = on && s.ok() && std::fabs((pb.lo.y + off.y) - s.lo.y) < 0.5f;
      }
    }
    CHECK(on, "the orca's white patches and belly lie on its body");
  }
  {
    const Model m = model("shark"); const LowPolyMesh* d = mesh(m, "dorsal");
    CHECK(d && meshBox(*d).hi.z > 1.0f && tapers(d, 1, 0.1f, 0.95f, 2, 0.35f), "the shark's dorsal fin is a tall swept-back triangle");
    for (const char* k : {"dolphin", "orca"}) { const Model n = model(k); CHECK(pointed(mesh(n, "beak"), rp(*n.M, "beak"), 0.85f), "the %s's snout is rounded off", k); }
  }
}

static void checkSquid() {
  printf("squid and jellyfish\n");
  for (const char* k : {"squid", "glow_squid", "cubozoa", "hydrogen_jellyfish"}) {
    const Model m = model(k);
    if (!m.M) { CHECK(false, "%s exists", k); continue; }
    const bool jelly = std::string(k) == "cubozoa" || std::string(k) == "hydrogen_jellyfish";
    const LowPolyMesh* body = mesh(m, "body"); const RigPart& bp = rp(*m.M, "body");
    bool arms = true; float widest = 0;
    for (int i = 0; i < 8; i++) {
      const LowPolyMesh* t = mesh(m, "tent" + std::to_string(i));
      arms = arms && t && tapers(t, 1, 0.92f, 0.04f, 0, 0.55f) && meshBox(*t).size().y > 14;
      if (t) widest = std::max(widest, extentAt(*t, 1, 0.9f, 0));
    }
    CHECK(arms, "the %s's arms taper to their tips", k);
    if (!jelly) {
      CHECK(body && tapers(body, 1, 0.4f, 0.97f, 0, 0.6f), "the %s's mantle tapers to its tip", k);
      bool fins = body && meshBox(*body).hi.x > boxMax(bp).x + 0.8f;
      CHECK(fins, "it has fins at its mantle's tip");
    } else {
      // a bell: domed on top, flaring at its rim, hollow underneath
      const Box b = body ? meshBox(*body) : Box();
      float under = 1e9f; if (body) for (auto& v : body->md.verts) { vec3 p = body->at(v); if (std::fabs(p.x) < 1.5f && std::fabs(p.z) < 1.5f) under = std::min(under, p.y); }
      CHECK(body && under > b.lo.y + 1.5f && tapers(body, 1, 0.1f, 0.97f, 0, 0.75f), "the %s's bell is domed and hollow underneath (%.1f over its rim)", k, under - b.lo.y);
      CHECK(widest > 0 && widest < 1.3f, "its tentacles trail thin (%.2f across)", widest);
    }
  }
}

static void checkSnakes() {
  printf("snakes and the stone mite\n");
  for (const char* k : {"rattlesnake", "green_snake", "adder"}) {
    const Model m = model(k);
    if (!m.M) { CHECK(false, "%s exists", k); continue; }
    const LowPolyMesh* head = mesh(m, "head");
    CHECK(head && tapers(head, 2, 0.7f, 0.03f, 0, 0.8f), "the %s's head is a wedge, wide at the jaw", k);
    bool round = true, joined = true; std::string why;
    for (int i = 1; i <= 8; i++) {
      const std::string n = "seg" + std::to_string(i);
      const LowPolyMesh* s = mesh(m, n);
      if (!s) { round = false; continue; }
      if (planeCount(*s) < 20) round = false;
      if (i < 8) {   // its back meets the next one's front (that one sits 2.4 behind, on its own pivot)
        const LowPolyMesh* t = mesh(m, "seg" + std::to_string(i + 1));
        if (!t) continue;
        const float a = cut(*s, 2, 2.4f).size().x, b = cut(*t, 2, 0.05f).size().x;
        if (std::fabs(a - b) > 0.35f) { joined = false; why += " " + n + "(" + std::to_string(a) + " vs " + std::to_string(b) + ")"; }
      }
    }
    CHECK(round && joined, "its body is round segments, each running smoothly into the next%s", why.c_str());
    if (std::string(k) == "rattlesnake") {
      const LowPolyMesh* r = mesh(m, "rattle");
      int pinches = 0;
      if (r) { const Box b = meshBox(*r); float prev = -1, prev2 = -1; for (int i = 0; i <= 40; i++) { float w = cut(*r, 2, b.lo.z + b.size().z * i / 40.f).size().x; if (prev2 > 0 && prev < prev2 - 0.02f && prev < w - 0.02f) pinches++; prev2 = prev; prev = w; } }
      CHECK(pinches >= 2, "its rattle is a string of beads (%d pinches)", pinches);
    } else {
      const LowPolyMesh* t = mesh(m, "seg8");
      CHECK(t && cut(*t, 2, meshBox(*t).hi.z - 0.1f).size().x < 0.35f * cut(*t, 2, 0.2f).size().x, "the %s's tail ends in a point", k);
    }
    const LowPolyMesh* tg = mesh(m, "tongue");
    bool forked = false;
    if (tg) { const Box b = meshBox(*tg); std::vector<float> xs; for (auto& v : tg->md.verts) { vec3 p = tg->at(v); if (p.z < b.lo.z + 0.25f) xs.push_back(p.x); } forked = clustersX(xs, 0.1f) == 2; }
    CHECK(forked, "its tongue is forked");
  }
  const Model m = model("stone_mite");
  const LowPolyMesh* head = mesh(m, "head");
  CHECK(head && meshBox(*head).lo.z < boxMin(rp(*m.M, "head")).z - 1.0f, "the stone mite has feelers");
  bool legs = true;
  for (int i = 1; i <= 3; i++) { const LowPolyMesh* s = mesh(m, "seg" + std::to_string(i)); const RigPart& p = rp(*m.M, "seg" + std::to_string(i)); legs = legs && s && meshBox(*s).size().x > boxMax(p).x - boxMin(p).x + 0.8f; }
  CHECK(legs, "it has legs along its body");
  bool arched = true;
  for (int i = 1; i <= 5; i++) { const LowPolyMesh* s = mesh(m, "seg" + std::to_string(i)); arched = arched && s && extentAt(*s, 1, 0.95f, 0) < extentAt(*s, 1, 0.3f, 0) * 0.85f; }
  CHECK(arched, "its shell plates are arched");
}

static void checkInsects() {
  printf("insects, bats and moths\n");
  for (const char* k : {"bee", "dragonfly", "firefly"}) {
    const Model m = model(k);
    if (!m.M) { CHECK(false, "%s exists", k); continue; }
    const LowPolyMesh* body = mesh(m, "body");
    CHECK(body && tapers(body, 2, 0.4f, 0.01f, 0, 0.95f) && tapers(body, 2, 0.4f, 0.99f, 0, 0.8f), "the %s's body is rounded", k);
    bool wings = true;
    for (const char* w : {"wingR", "wingL"}) {
      const LowPolyMesh* wm = mesh(m, w);
      const bool R = w[4] == 'R';
      wings = wings && wm && meshBox(*wm).size().y <= 0.6f && chords(*wm, 0, R ? 0.95f : 0.05f, 2) < chords(*wm, 0, 0.5f, 2) * 0.75f;
    }
    CHECK(wings, "its wings are thin, rounded at their tips");
    const LowPolyMesh* legs = mesh(m, "legs");
    int feet = 0;
    if (legs) { const Box b = meshBox(*legs); std::vector<vec2> pts; for (auto& v : legs->md.verts) { vec3 p = legs->at(v); if (p.y < b.lo.y + 0.25f) pts.push_back(vec2(p.x, p.z)); } feet = clusters2(pts, 0.45f); }
    CHECK(feet == 6, "it stands on six thin legs (%d feet)", feet);
    bool ant = true;
    for (const char* a : {"antL", "antR"}) { const LowPolyMesh* am = mesh(m, a); ant = ant && am && meshBox(*am).size().x < 1.2f; }
    CHECK(ant, "its feelers are thin");
  }
  {
    const Model m = model("bee"); const LowPolyMesh* s = mesh(m, "sting");
    CHECK(s && tapers(s, 2, 0.1f, 0.97f, 0, 0.45f), "the bee's sting is a point");
    const Model d = model("dragonfly"); const LowPolyMesh* b = mesh(d, "body"); const RigPart& bp = rp(*d.M, "body");
    CHECK(b && meshBox(*b).hi.z > boxMax(bp).z + 2 && cut(*b, 2, meshBox(*b).hi.z - 2).size().x < (boxMax(bp).x - boxMin(bp).x) * 0.4f, "the dragonfly's long slender tail");
    const LowPolyMesh* w = mesh(d, "wingR");
    CHECK(w && spans(*w, 0, 0.55f, 2).size() == 2, "it has two wings each side");
  }
  for (const char* k : {"bat", "silk_moth"}) {
    const Model m = model(k);
    if (!m.M) { CHECK(false, "%s exists", k); continue; }
    const bool bat = std::string(k) == "bat";
    bool memb = true;
    for (const char* w : {"wingR", "wingL", "wingR2", "wingL2"}) {
      const LowPolyMesh* wm = mesh(m, w);
      if (!wm) { memb = false; continue; }
      if (meshBox(*wm).size().z > 0.65f) memb = false;
      if (!bat) continue;
      // a bat's trailing edge scalloped between its fingers: the lowest point along the span rises and falls
      const Box b = meshBox(*wm); std::vector<float> low;
      for (int i = 0; i <= 16; i++) low.push_back(cut(*wm, 0, b.lo.x + b.size().x * (0.02f + 0.96f * i / 16)).lo.y);
      bool sc = false;
      for (int i = 1; i < 16; i++) {
        float l = 1e9f, r = 1e9f;
        for (int j = 0; j < i; j++) l = std::min(l, low[j]);
        for (int j = i + 1; j <= 16; j++) r = std::min(r, low[j]);
        if (low[i] > l + 0.25f && low[i] > r + 0.25f) sc = true;
      }
      if (std::string(w).size() == 5 && !sc) memb = false;
    }
    CHECK(memb, "%s", bat ? "the bat's wings are thin membranes, scalloped between the fingers" : "the silk moth's wings are thin");
    bool ears = true;
    for (const char* e : {"earL", "earR"}) {
      const LowPolyMesh* em = mesh(m, e); const RigPart& p = rp(*m.M, e);
      if (bat) ears = ears && em && extentAt(*em, 1, 0.95f, 0) < extentAt(*em, 1, 0.2f, 0) * 0.5f;
      else ears = ears && em && meshBox(*em).size().x > boxMax(p).x - boxMin(p).x + 0.3f;
    }
    CHECK(ears, "%s", bat ? "its ears are pointed" : "its feelers are feathery");
  }
}

static void checkShellsAndLegs() {
  printf("the turtle, the frog, spiders, scorpions and the aerwhale\n");
  {
    const Model m = model("turtle");
    const LowPolyMesh* s = mesh(m, "body"); const RigPart& p = rp(*m.M, "body");
    CHECK(s && meshBox(*s).hi.y >= boxMax(p).y - 0.3f && extentAt(*s, 1, 0.92f, 0) < extentAt(*s, 1, 0.1f, 0) * 0.7f, "the turtle's shell is domed");
    bool fl = true;
    // (flat out past its root: the root itself rises into the belly to the shell's rim, so it never floats loose of it)
    for (const char* f : {"flipFR", "flipFL", "flipBR", "flipBL"}) { const LowPolyMesh* fm = mesh(m, f); const int ax = f[4] == 'F' ? 0 : 2; const float at = f[4] == 'F' ? (f[5] == 'R' ? 0.7f : 0.3f) : 0.75f; fl = fl && fm && extentAt(*fm, ax, at, 1) <= 1.7f; }
    CHECK(fl && tapers(mesh(m, "flipFR"), 0, 0.3f, 0.97f, 2, 0.5f) && tapers(mesh(m, "flipFL"), 0, 0.7f, 0.03f, 2, 0.5f), "its flippers are flat and pointed");
  }
  {
    const Model m = model("frog");
    bool eyes = true;
    for (const char* e : {"eyeL", "eyeR"}) { const LowPolyMesh* em = mesh(m, e); eyes = eyes && em && extentAt(*em, 1, 0.95f, 0) < extentAt(*em, 1, 0.4f, 0) * 0.75f; }
    CHECK(eyes, "the frog's eyes bulge");
    bool feet = true;
    for (const char* l : {"legBL", "legBR"}) { const LowPolyMesh* lm = mesh(m, l); const RigPart& p = rp(*m.M, l); feet = feet && lm && meshBox(*lm).lo.z < boxMin(p).z - 0.8f; }
    for (const char* l : {"legFL", "legFR"}) { const LowPolyMesh* lm = mesh(m, l); const RigPart& p = rp(*m.M, l); feet = feet && lm && meshBox(*lm).size().z > boxMax(p).z - boxMin(p).z + 0.4f; }
    CHECK(feet, "its feet have toes, webbed at the back");
    const LowPolyMesh* b = mesh(m, "body");
    CHECK(b && extentAt(*b, 2, 0.75f, 0) > extentAt(*b, 2, 0.05f, 0) * 1.05f, "its body is broadest at the haunches");
  }
  for (const char* k : {"spider", "cave_spider", "broodmother", "scorpion", "lobster"}) {
    const Model m = model(k);
    if (!m.M) { CHECK(false, "%s exists", k); continue; }
    const bool spider = std::string(k) != "scorpion" && std::string(k) != "lobster";
    bool legs = true; int n = 0;
    for (const RigPart& p : m.M->parts) {
      if (p.role != "sleg" && p.role != "sshin") continue;
      const LowPolyMesh* lm = mesh(m, p.name);
      n++;
      if (!lm) { legs = false; continue; }
      if (p.role == "sshin") legs = legs && tapers(lm, 1, 0.9f, 0.03f, 0, 0.45f);
      else legs = legs && tapers(lm, 0, p.side > 0 ? 0.15f : 0.85f, p.side > 0 ? 0.6f : 0.4f, 1, 0.95f);
    }
    CHECK(legs && n == 16, "the %s's eight legs are jointed, tapering to points (%d parts)", k, n);
    if (spider) {
      const LowPolyMesh* a = mesh(m, "abdomen");
      CHECK(a && tapers(a, 2, 0.55f, 0.02f, 0, 0.7f) && tapers(a, 2, 0.55f, 0.98f, 0, 0.7f), "its abdomen is an egg");
      const LowPolyMesh* h = mesh(m, "head"); const RigPart& hp = rp(*m.M, "head");
      bool fangs = false;
      if (h) { std::vector<float> xs; for (auto& v : h->md.verts) { vec3 p = h->at(v); if (p.y < boxMin(hp).y - 0.4f) xs.push_back(p.x); } fangs = clustersX(xs, 0.6f) == 2; }
      CHECK(fangs, "it has two fangs under its face");
    } else {
      bool pincers = true;
      for (const char* c : {"clawR", "clawL"}) {
        const LowPolyMesh* cm = mesh(m, c);
        std::vector<float> xs; if (cm) { const Box b = meshBox(*cm); for (auto& v : cm->md.verts) { vec3 p = cm->at(v); if (p.z < b.lo.z + b.size().z * 0.25f) xs.push_back(p.x); } }
        pincers = pincers && cm && clustersX(xs, 0.15f) == 2;
      }
      CHECK(pincers, "the %s's claws are pincers", k);
      bool tail = true;
      for (int i = 1; i <= 5; i++) { const LowPolyMesh* t = mesh(m, "tail" + std::to_string(i)); tail = tail && t && planeCount(*t) >= 20; }
      CHECK(tail, "its tail is rounded segments");
    }
  }
  {
    const Model s = model("scorpion"); const LowPolyMesh* st = mesh(s, "sting"); const RigPart& sp = rp(*s.M, "sting");
    CHECK(st && meshBox(*st).lo.y < boxMin(sp).y - 0.2f, "the scorpion's sting is a hooked barb");
    const Model l = model("lobster"); const LowPolyMesh* h = mesh(l, "head"); const RigPart& hp = rp(*l.M, "head");
    CHECK(h && meshBox(*h).lo.z < boxMin(hp).z - 3, "the lobster has long feelers");
    const LowPolyMesh* f = mesh(l, "sting"); const RigPart& fp = rp(*l.M, "sting");
    CHECK(f && meshBox(*f).size().x > (boxMax(fp).x - boxMin(fp).x) * 1.8f, "its tail ends in a fan");
  }
  {
    const Model m = model("aerwhale");
    const LowPolyMesh* f = mesh(m, "fluke"); const RigPart& fp = rp(*m.M, "fluke");
    CHECK(f && meshBox(*f).size().y <= 1.6f && meshBox(*f).size().x >= (boxMax(fp).x - boxMin(fp).x) * 0.9f && extentAt(*f, 2, 0.85f, 0) > extentAt(*f, 2, 0.05f, 0) * 1.3f,
          "the aerwhale's flukes are flat and wide, swept back");
    const LowPolyMesh* h = mesh(m, "head");
    CHECK(h && tapers(h, 2, 0.8f, 0.02f, 0, 0.85f), "its head is rounded");
    bool fins = true;
    for (const char* n : {"finR", "finL"}) fins = fins && mesh(m, n) && tapers(mesh(m, n), 0, n[3] == 'R' ? 0.25f : 0.75f, n[3] == 'R' ? 0.97f : 0.03f, 2, 0.5f);
    CHECK(fins, "its flippers taper");
    const LowPolyMesh* t = mesh(m, "tail2");
    CHECK(t && tapers(t, 2, 0.05f, 0.97f, 0, 0.75f), "its tail narrows to the flukes");
  }
}

// ------------------------------------------------------------------ the real pictures
static void checkPictures(const TileSet& ts, const char* what) {
  printf("painted from %s\n", what);
  int good = 0, n = 0; std::string bad;
  std::vector<std::string> keys = SPECIES;
  for (const char* v : {"parrot_macaw", "cockatrice_stone", "bee_pollen", "spider_broody", "turtle_mossy", "frog_warm", "bat_fruit", "shark_scarred", "aerwhale_humpback", "squid_red"}) keys.push_back(v);
  for (const std::string& key : keys) {
    const RigModel* M = rigModel(key);
    std::vector<CreaturePics> pics; std::vector<u8> hidden;
    n++;
    if (!M || !creaturePartPicsFrom(ts, key, pics, hidden)) { bad += " " + key + "(no pictures)"; continue; }
    LowPolyCreature C;
    if (!buildLowPolyCreature(*M, pics, hidden, C)) { bad += " " + key + "(no build)"; continue; }
    std::string b; size_t planes = 0;
    for (size_t i = 0; i < M->parts.size(); i++) {
      if (!C.shaped[i] || hidden[i]) continue;
      std::set<u32> cols;
      u64 r = 0, g = 0, bl = 0, k = 0;
      for (auto& f : pics[i]) for (u32 c : f) if (c) { cols.insert(c & 0xFFFFFFu); r += c & 255; g += (c >> 8) & 255; bl += (c >> 16) & 255; k++; }
      if (k) cols.insert(voxRGBA((int)(r / k), (int)(g / k), (int)(bl / k)) & 0xFFFFFFu);
      const LowPolyMesh& m = C.part[i];
      for (size_t q = 0; q < m.md.quads(); q++) if (isTex(m, q)) { planes++; if (!cols.count(quadCol(m, q))) { b += " " + M->parts[i].name; break; } }
    }
    if (b.empty() && planes > 40) good++; else bad += " " + key + "(" + std::to_string(planes) + " planes" + b + ")";
  }
  CHECK(good == n, "%d of %d looks have every painted plane in their own pictures' colours%s", good, n, bad.c_str());
  // a spider's glowing eyes: small, cut from its eye picture's spots, on the front of its face
  for (const char* key : {"spider", "cave_spider", "broodmother"}) {
    const RigModel& M = *rigModel(key);
    std::vector<CreaturePics> pics; std::vector<u8> hidden;
    if (!creaturePartPicsFrom(ts, key, pics, hidden)) { CHECK(false, "%s has pictures", key); continue; }
    LowPolyCreature C; buildLowPolyCreature(M, pics, hidden, C);
    const int e = M.find("eyes"), h = M.find("head");
    if (e < 0 || hidden[e]) continue;
    const LowPolyMesh& em = C.part[e];
    std::vector<vec2> pts; for (auto& v : em.md.verts) { vec3 p = em.at(v); pts.push_back(vec2(p.x, p.y)); }
    const Box b = meshBox(em);
    const int eyes = clusters2(pts, 0.25f);
    CHECK(C.shaped[e] && eyes >= 2 && b.lo.z > boxMin(M.parts[h]).z - 0.8f && b.size().x < boxMax(M.parts[h]).x - boxMin(M.parts[h]).x, "the %s's eyes glow on its face (%d eyes)", key, eyes);
  }
}

// ------------------------------------------------------------------ babies, and which look is low-poly
// a creature of a type in one of its looks, posed standing still: where its shaped parts reach (blocks)
// which parts a creature stands on: its feet (a bird's toes), a spider's shins, a frog's legs, a turtle's flippers
static bool standsOn(const RigPart& p) { return p.name.rfind("foot", 0) == 0 || p.role == "sshin" || p.role == "qleg" || p.role == "flip"; }
// a creature of a type in one of its looks, posed standing still: where its shaped parts reach (blocks); only its feet,
// or its rig's boxes (the voxel model) instead
static Box posedBounds(const std::string& type, const std::string& look, bool baby, std::string* lowest = nullptr, int which = 0) {
  const RigModel& M = *rigModel(look); const LowPolyCreature C = buildSynth(look);
  Creature m(type); m.variant = look; m.baby = baby; m.pos = vec3(0); m.yaw = 0; m.age = 0; m.onGround = true; m.walkAmt = 0;
  rigPose(m, M, creatureBase(m, true));
  Box b;
  for (size_t i = 0; i < M.parts.size(); i++) {
    const RigPart& rp = M.parts[i];
    if (!C.shaped[i] || !rigPartPosed(m, (int)i) || !rigPartShown(m, rp) || (which == 1 && !standsOn(rp))) continue;
    std::vector<vec3> pts;
    if (which == 2) for (int k = 0; k < 8; k++) pts.push_back(vec3((k & 1) ? rp.max.x : rp.min.x, (k & 2) ? rp.max.y : rp.min.y, (k & 4) ? rp.max.z : rp.min.z));
    else for (auto& v : C.part[i].md.verts) pts.push_back(C.part[i].at(v) / 16.f);
    for (const vec3& q : pts) {
      const vec3 p = vec3(m.mats[i] * vec4(q, 1));
      if (lowest && p.y < b.lo.y) *lowest = rp.name;
      b.add(p);
    }
  }
  return b;
}
static void checkBabyAndLook() {
  printf("babies, and which look is low-poly\n");
  std::string bad;
  for (const std::string& t : MOBS) {
    const CreatureType* T = creatureType(t);
    if (!T) continue;
    const Box a = posedBounds(t, T->model, false), b = posedBounds(t, T->model, true);
    const float k = (b.hi.y - b.lo.y) / std::max(1e-3f, a.hi.y - a.lo.y);
    if (!(a.ok() && b.ok() && std::fabs(k - 0.55f) < 0.04f)) bad += " " + t + "(" + std::to_string(k) + ")";
  }
  CHECK(bad.empty(), "a baby of each builds, 0.55 the size of a grown one%s", bad.c_str());
  std::string stand;
  for (const char* t : {"turkey", "duck", "parrot", "moa", "crow", "seagull", "turtle", "frog", "spider", "cave_spider", "scorpion"}) {
    const CreatureType* T = creatureType(t);
    if (!T) { stand += std::string(" ") + t + "(none)"; continue; }
    // its feet on the ground, and nothing of it lower than its voxel model reaches (a perching bird's long tail hangs to
    // the ground in both looks)
    std::string low;
    const Box feet = posedBounds(t, T->model, false, nullptr, 1), all = posedBounds(t, T->model, false, &low), vox = posedBounds(t, T->model, false, nullptr, 2);
    if (!(feet.ok() && std::fabs(feet.lo.y) < 0.06f && all.lo.y > std::min(feet.lo.y, vox.lo.y) - 0.03f))
      stand += std::string(" ") + t + "(feet at " + std::to_string(feet.lo.y) + ", " + low + " at " + std::to_string(all.lo.y) + ", the voxel model " + std::to_string(vox.lo.y) + ")";
  }
  CHECK(stand.empty(), "the walkers stand on their feet, nothing of them lower than their voxel models%s", stand.c_str());
  bool voxel = true;
  // (but the fragment guardians: sculpted in both looks, never a voxel body: tools/test/guardian_models_test.cpp)
  auto guardian = [](const std::string& k) { return reg().mobs.is_object() && reg().mobs.contains(k) && reg().mobs[k].is_object() && reg().mobs[k].contains("trailGuardian"); };
  for (auto& [key, def] : reg().models.items()) { const RigModel* M = rigModel(key); if (M && !guardian(key) && lowPolyCreatureFor(*M, 0)) voxel = false; }
  for (const std::string& key : SPECIES) voxel = voxel && lowPolyCreatureFor(*rigModel(key), 1);
  CHECK(voxel, "the voxel look keeps every creature's voxel model; the low-poly look shapes these");
  // a model of the same name on another rig (an imported one, data/local_models) is left as it is: nothing of it shaped
  bool left = true;
  for (const char* key : {"crow", "orca", "lobster", "rattlesnake", "seagull"}) {
    RigModel M = *rigModel(key);
    M.rig = "beast";
    LowPolyCreature C; buildLowPolyCreature(M, synthPics(M), std::vector<u8>(M.parts.size(), 0), C);
    for (u8 s : C.shaped) if (s) left = false;
  }
  CHECK(left, "a creature imported on another rig keeps its own model (nothing of it shaped)");
}

// ------------------------------------------------------------------ the second pass: trappings, wings, babies, coats
// where a ray first meets a mesh's planes (distance along d; -1: it misses)
static float rayHit(const LowPolyMesh& m, vec3 o, vec3 d) {
  float best = -1;
  for (size_t q = 0; q + 3 < m.md.verts.size(); q += 4) {
    vec3 v[4]; for (int k = 0; k < 4; k++) v[k] = m.at(m.md.verts[q + k]);
    for (int t = 0; t < 2; t++) {
      const vec3 a = v[0], b = v[t ? 2 : 1], c = v[t ? 3 : 2], e1 = b - a, e2 = c - a, pv = glm::cross(d, e2);
      const float det = glm::dot(e1, pv);
      if (std::fabs(det) < 1e-9f) continue;
      const vec3 tv = o - a; const float u = glm::dot(tv, pv) / det;
      if (u < 0 || u > 1) continue;
      const vec3 qv = glm::cross(tv, e1); const float w = glm::dot(d, qv) / det;
      if (w < 0 || u + w > 1) continue;
      const float s = glm::dot(e2, qv) / det;
      if (s >= 0 && (best < 0 || s < best)) best = s;
    }
  }
  return best;
}
// a part's space (model pixels) into its parent's: its pivot, turned by its rest pose
static mat4 toParent(const RigPart& p) {
  mat4 r = glm::translate(mat4(1), p.pivot * 16.f);
  if (p.rest.y) r = glm::rotate(r, p.rest.y, vec3(0, 1, 0));
  if (p.rest.x) r = glm::rotate(r, p.rest.x, vec3(1, 0, 0));
  if (p.rest.z) r = glm::rotate(r, p.rest.z, vec3(0, 0, 1));
  return r;
}
// a look's own trappings, shaped and sitting on the rounded body they grow from: touching it (or sunk a little into it)
// and standing proud of it, not floating where the voxel box's top was
static void checkTrappings() {
  printf("a look's own trappings sit on the shaped body\n");
  int n = 0; std::string bad;
  for (auto& [key, def] : reg().models.items()) {
    const RigModel* M = rigModel(key);
    if (!M || !mine(lowPolySpeciesOf(*M))) continue;
    LowPolyCreature C; buildLowPolyCreature(*M, synthPics(*M), std::vector<u8>(M->parts.size(), 0), C);
    for (size_t i = 0; i < M->parts.size(); i++) {
      const RigPart& p = M->parts[i];
      if (!isTrapping(p) || p.parent < 0) continue;
      n++;
      if (!C.shaped[i] || C.part[i].md.verts.empty()) { bad += " " + key + ":" + p.name + "(not shaped)"; continue; }
      if (isTrapping(M->parts[p.parent])) continue;   // (a piece of another trapping: the harpoon's flights)
      const LowPolyMesh& pm = C.part[p.parent];
      const mat4 X = toParent(p);
      float lo = 1e9f, hi = -1e9f, surfTop = -1e9f, offTop = -1e9f;
      for (auto& v : C.part[i].md.verts) {
        const vec3 q = vec3(X * vec4(C.part[i].at(v), 1));
        const float s = rayHit(pm, vec3(q.x, 60, q.z), vec3(0, -1, 0));
        if (s < 0) { offTop = std::max(offTop, q.y); continue; }
        const float gap = q.y - (60 - s);
        lo = std::min(lo, gap); hi = std::max(hi, gap); surfTop = std::max(surfTop, 60 - s);
      }
      // (a feeler or horn rooted at the front of a head reaches out past it: its tip, with no body under it, stands proud
      // when it is higher than the body's surface anywhere under the rest of it)
      if (surfTop > -1e8f && offTop > surfTop) hi = std::max(hi, offTop - surfTop);
      if (!(lo <= 0.2f && hi >= 0.3f)) bad += " " + key + ":" + p.name + strFormat("(%.2f..%.2f over the body)", lo, hi);
    }
  }
  CHECK(n >= 38 && bad.empty(), "%d trappings shaped, each on its body's surface%s", n, bad.c_str());
}

// see-through wings: cut from their pictures (veins and the edge kept, clear between)
static void checkWings(const TileSet& ts, const char* what) {
  std::string bad; int wings = 0;
  for (const char* key : {"bee", "dragonfly", "firefly", "silk_moth"}) {
    const RigModel* M = rigModel(key);
    std::vector<CreaturePics> pics; std::vector<u8> hidden;
    if (!M || !creaturePartPicsFrom(ts, key, pics, hidden)) { bad += std::string(" ") + key + "(no pictures)"; continue; }
    LowPolyCreature C; buildLowPolyCreature(*M, pics, hidden, C);
    for (size_t i = 0; i < M->parts.size(); i++) {
      const RigPart& p = M->parts[i];
      if ((p.role != "beewing" && p.role != "wing" && p.role != "wing2") || hidden[i]) continue;
      const LowPolyMesh& m = C.part[i];
      wings++;
      if (!m.md.tex) { bad += std::string(" ") + key + ":" + p.name + "(no picture)"; continue; }
      // over its broad faces (a bee's wing lies flat: y; a moth's stands up: z), how many of the texels they show are clear
      size_t clear = 0, all = 0;
      for (size_t q = 0; q < m.md.quads(); q++) {
        if (!isTex(m, q)) continue;
        vec3 a = m.at(m.md.verts[q * 4]), b = m.at(m.md.verts[q * 4 + 1]), c = m.at(m.md.verts[q * 4 + 2]);
        vec3 nn = glm::cross(b - a, c - a); if (glm::length(nn) < 1e-6f) continue; nn = glm::normalize(nn);
        if (std::fabs(p.role == "beewing" ? nn.y : nn.z) < 0.9f) continue;
        vec2 lo(1e9f), hi(-1e9f); for (int k = 0; k < 4; k++) { const vec2 t = voxelUV(m.md.verts[q * 4 + k].rgba); lo = glm::min(lo, t); hi = glm::max(hi, t); }
        for (int y = (int)lo.y; y < (int)std::ceil(hi.y); y++) for (int x = (int)lo.x; x < (int)std::ceil(hi.x); x++) { all++; clear += m.md.tex->at(x, y)[3] < 128; }
      }
      const float k = all ? (float)clear / all : 0;
      if (!(all > 20 && k > 0.25f && k < 0.97f)) bad += std::string(" ") + key + ":" + p.name + strFormat("(%.0f%% clear of %zu)", k * 100, all);
    }
  }
  CHECK(bad.empty() && wings == 10, "%d insect and moth wings see-through, painted from %s: veins and edge kept, clear between%s", wings, what, bad.c_str());
}

// a baby's own proportions: a bigger head, shorter legs (a bird, the frog), its feet still on the ground
static void checkBabyShape() {
  printf("babies with their own proportions\n");
  struct B { const char* type; bool legs; };
  int good = 0; std::string bad;
  for (const B& k : std::vector<B>{{"parrot", true}, {"crow", true}, {"duck", true}, {"turkey", true}, {"moa", true}, {"seagull", true}, {"frog", true}, {"turtle", false},
                                   {"spider", false}, {"cave_spider", false}, {"bat", false}}) {
    const CreatureType* T = creatureType(k.type);
    const RigModel* MP = T ? rigModel(T->model) : nullptr;
    if (!MP) { bad += std::string(" ") + k.type; continue; }
    const RigModel& M = *MP; const LowPolyCreature C = buildSynth(T->model);
    Creature m(k.type); m.baby = true; m.pos = vec3(0); m.yaw = 0; m.age = 0; m.onGround = true; m.walkAmt = 0;
    rigPose(m, M, creatureBase(m, true));
    auto bounds = [&](bool own, int only) {
      Box b;
      for (size_t i = 0; i < M.parts.size(); i++) {
        if ((only >= 0 && (int)i != only) || !C.shaped[i] || !rigPartPosed(m, (int)i) || !rigPartShown(m, M.parts[i])) continue;
        const mat4 X = m.mats[i] * (own && i < C.baby.size() ? C.baby[i] : mat4(1));
        for (auto& v : C.part[i].md.verts) b.add(vec3(X * vec4(C.part[i].at(v) / 16.f, 1)));
      }
      return b;
    };
    int head = M.find("head"), body = M.find("body");
    if (body < 0) body = M.find("thorax");
    if (C.baby.size() != M.parts.size() || head < 0 || body < 0) { bad += std::string(" ") + k.type + "(no proportions)"; continue; }
    const Box all0 = bounds(false, -1), all1 = bounds(true, -1), h0 = bounds(false, head), h1 = bounds(true, head), b0 = bounds(false, body), b1 = bounds(true, body);
    const float headK = (h1.hi.x - h1.lo.x) / std::max(1e-4f, h0.hi.x - h0.lo.x), legK = b1.lo.y / std::max(1e-4f, b0.lo.y);
    if (headK > 1.15f && (!k.legs || legK < 0.92f) && std::fabs(all1.lo.y - all0.lo.y) < 0.04f) good++;
    else bad += std::string(" ") + k.type + strFormat("(head x%.2f, legs x%.2f, feet %.3f -> %.3f)", headK, legK, all0.lo.y, all1.lo.y);
  }
  CHECK(bad.empty(), "%d babies with a bigger head (and shorter legs on a bird or a frog), their feet on the ground%s", good, bad.c_str());
}

// the frog's head, the squid's fins, the bat's fingers
static float projected(const LowPolyMesh& m, int ax, const std::function<bool(size_t)>& which) {
  float s = 0;
  for (size_t q = 0; q < m.md.quads(); q++) {
    if (!which(q)) continue;
    const vec3 a = m.at(m.md.verts[q * 4]), b = m.at(m.md.verts[q * 4 + 1]), c = m.at(m.md.verts[q * 4 + 2]), d = m.at(m.md.verts[q * 4 + 3]);
    const vec3 n = glm::cross(b - a, c - a) + glm::cross(c - a, d - a);
    s += std::fabs(n[ax]) * 0.5f;
  }
  return s;
}
static void checkDetails() {
  printf("the frog's head, the squid's fins, the bat's fingers\n");
  {
    const Model m = model("frog"); const LowPolyMesh* h = mesh(m, "head"); const RigPart& hp = rp(*m.M, "head");
    const u32 col = colOf(m.M->find("head"));
    Box mouth;
    if (h) for (size_t q = 0; q < h->md.quads(); q++) if (!isTex(*h, q) && rgbOf(quadCol(*h, q)).x + rgbOf(quadCol(*h, q)).y + rgbOf(quadCol(*h, q)).z < (rgbOf(col).x + rgbOf(col).y + rgbOf(col).z) * 0.8f)
      for (int k = 0; k < 4; k++) mouth.add(h->at(h->md.verts[q * 4 + k]));
    const float W = boxMax(hp).x - boxMin(hp).x;
    CHECK(h && tapers(h, 2, 0.8f, 0.03f, 0, 0.8f) && tapers(h, 2, 0.8f, 0.03f, 1, 0.8f), "the frog's head is rounded to its snout");
    CHECK(mouth.ok() && mouth.size().x > W * 0.6f && mouth.lo.z < boxMin(hp).z + 2.5f && mouth.hi.y < (boxMin(hp).y + boxMax(hp).y) * 0.5f + 0.4f, "it has a mouth line round its jaw");
    float bumps = 0; if (h) for (auto& v : h->md.verts) bumps = std::max(bumps, h->at(v).y);
    CHECK(h && bumps > boxMax(hp).y + 0.3f, "and brows raised under its eyes");
  }
  for (const char* k : {"squid", "glow_squid"}) {
    const Model m = model(k); const LowPolyMesh* b = mesh(m, "body");
    if (!b) { CHECK(false, "the %s built", k); continue; }
    auto fin = [&](size_t q) { if (isTex(*b, q)) return false; for (int i = 0; i < 4; i++) if (std::fabs(b->at(b->md.verts[q * 4 + i]).x) > 6.5f) return true; return false; };
    const float side = projected(*b, 0, fin), front = projected(*b, 2, fin), top = projected(*b, 1, fin);
    CHECK(side > 40 && front > 40 && top > 40, "the %s's fins show from the side (%.1f), the front (%.1f) and above (%.1f)", k, side, front, top);
  }
  {
    const Model m = model("bat");
    bool fingers = true;
    for (const char* w : {"wingR", "wingR2", "wingL", "wingL2"}) {
      const LowPolyMesh* wm = mesh(m, w);
      std::vector<vec2> pts;
      if (wm) for (size_t q = 0; q < wm->md.quads(); q++) if (!isTex(*wm, q)) for (int i = 0; i < 4; i++) { const vec3 p = wm->at(wm->md.verts[q * 4 + i]); if (p.y < -2) pts.push_back(vec2(p.x, p.y)); }
      fingers = fingers && wm && clusters2(pts, 0.5f) >= 2;
    }
    CHECK(fingers, "the bat's wings are spread on finger bones");
  }
}

// the birds' own pictures: a white gull with grey wings and a yellow bill, a streaked brown-and-cream roadrunner, a
// brown eagle with a white head and a yellow bill, eyes on their faces; and no animal here is black by mistake
static vec3 meanOf(const std::vector<u32>& p) { vec3 s(0); int n = 0; for (u32 c : p) if (c) { s += rgbOf(c); n++; } return n ? s / (float)n : vec3(0); }
static float lumv(vec3 c) { return c.x * 0.3f + c.y * 0.59f + c.z * 0.11f; }
static void checkCoats(const TileSet& ts) {
  printf("the birds' own pictures\n");
  auto picsOf = [&](const std::string& key) { std::vector<CreaturePics> p; std::vector<u8> h; if (!creaturePartPicsFrom(ts, key, p, h)) p.clear(); return p; };
  auto part = [&](const std::vector<CreaturePics>& P, const std::string& key, const char* n) -> const CreaturePics* { const RigModel* M = rigModel(key); const int i = M ? M->find(n) : -1; return i >= 0 && i < (int)P.size() ? &P[i] : nullptr; };
  {
    const auto P = picsOf("seagull"); const CreaturePics *b = part(P, "seagull", "body"), *w = part(P, "seagull", "wingR"), *k = part(P, "seagull", "beak");
    const vec3 bc = b ? meanOf((*b)[0]) : vec3(0), wc = w ? meanOf((*w)[0]) : vec3(0), kc = k ? meanOf((*k)[0]) : vec3(0);
    CHECK(lumv(bc) > 170 && lumv(wc) < lumv(bc) - 25 && lumv(wc) > 80 && kc.x > 170 && kc.y > 130 && kc.z < 120,
          "the seagull is white (%.0f) with grey wings (%.0f) and a yellow bill (%.0f %.0f %.0f)", lumv(bc), lumv(wc), kc.x, kc.y, kc.z);
  }
  {
    const auto P = picsOf("roadrunner"); const CreaturePics* b = part(P, "roadrunner", "body");
    float sd = 0; vec3 bc(0);
    if (b) { bc = meanOf((*b)[0]); int n = 0; for (u32 c : (*b)[0]) if (c) { const float d = lumv(rgbOf(c)) - lumv(bc); sd += d * d; n++; } sd = std::sqrt(sd / std::max(1, n)); }
    CHECK(bc.x > bc.y && bc.y > bc.z && lumv(bc) > 90 && lumv(bc) < 200 && sd > 18, "the roadrunner is streaked brown and cream (%.0f %.0f %.0f, streaks %.0f)", bc.x, bc.y, bc.z, sd);
  }
  {
    const auto P = picsOf("bald_eagle"); const CreaturePics *b = part(P, "bald_eagle", "body"), *k = part(P, "bald_eagle", "beak");
    const vec3 bc = b ? meanOf((*b)[0]) : vec3(0), kc = k ? meanOf((*k)[0]) : vec3(0);
    CHECK(bc.x > bc.z + 18 && lumv(bc) > 45 && lumv(bc) < 130 && kc.y > 140 && kc.x > 180, "the bald eagle is brown (%.0f %.0f %.0f) with a yellow bill", bc.x, bc.y, bc.z);
  }
  std::string noEyes;
  for (const char* key : {"crow", "roadrunner", "seagull", "bald_eagle"}) {
    const auto P = picsOf(key); const CreaturePics* h = part(P, key, "head");
    int left = 0, right = 0;
    if (h) for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
      const u32 f = (*h)[5][y * 32 + x], s = (*h)[0][y * 32 + x];
      if (f && s && glm::length(rgbOf(f) - rgbOf(s)) > 40) { if (x < 12) left++; else if (x >= 20) right++; }
    }
    if (!(left >= 2 && right >= 2)) noEyes += std::string(" ") + key;
  }
  CHECK(noEyes.empty(), "the crow, the roadrunner, the seagull and the eagle have eyes on their faces%s", noEyes.c_str());
  std::string dark;
  for (const std::string& key : SPECIES) {
    if (key == "crow" || key == "toucan" || key == "orca") continue;   // (black by nature)
    const auto P = picsOf(key);
    vec3 s(0); int n = 0;
    for (auto& f : P) for (auto& pic : f) for (u32 c : pic) if (c) { s += rgbOf(c); n++; }
    if (n && lumv(s / (float)n) < 30) dark += " " + key + strFormat("(%.0f)", lumv(s / (float)n));
  }
  CHECK(dark.empty(), "no animal here is black for want of its pictures%s", dark.c_str());
}

int main(int argc, char** argv) {
  std::string ud = (fs::temp_directory_path() / "dq-test-lowpoly-small").string();
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) ud = argv[++i];
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  // the game's own rigs (data/models.json): a machine with imported models (data/local_models, never shipped) has some
  // of these creatures as those instead, which keep their own look in both looks (no shaper is for their rigs)
  int imported = 0;
  if (auto mj = readJson(dataDir() / "models.json"))
    for (auto& [k, v] : mj->items())
      if (mine(k) || (v.is_object() && mine(v.value("packBase", std::string())))) { if (reg().models[k] != v) imported++; reg().models[k] = v; }
  if (imported) printf("(%d of these looks are imported models on this machine: checking the game's own)\n", imported);
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--table") { printTable(i + 1 < argc ? argv[i + 1] : ""); return 0; }
  checkBuilds();
  checkBirds();
  checkFish();
  checkSquid();
  checkSnakes();
  checkInsects();
  checkShellsAndLegs();
  checkBabyAndLook();
  checkBabyShape();
  checkTrappings();
  checkDetails();
  TileSet ts;
  if (loadBuiltinTiles(ts)) { checkPictures(ts, "our own tiles"); checkWings(ts, "our own tiles"); checkCoats(ts); } else CHECK(false, "the built-in tiles load");
  applyResourcePack(ts, "");
  checkPictures(ts, "the built-in pack's skins");
  checkWings(ts, "the built-in pack's skins");
  printf("%d passed, %d failed\n", passes, fails);
  return fails;
}
