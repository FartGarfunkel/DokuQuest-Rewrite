// tools/test/lowpoly_dragons_test.cpp — headless checks for the dragons and drakes in the low-poly look
// (assets/creature_lowpoly.h, assets/creature_lowpoly_dragons.cpp): every model on the dragon rig (the eight dragons,
// their drakes, every look of theirs) builds with all its rig parts (a look's own trappings stay voxels) within its
// triangle budget; no part is a plain box; each is painted from its own pictures (synthetic ones, our own tiles); they
// are shaped like dragons (a neck and a tail tapering in segments that flow into each other, a head with a jaw, horns
// and frills, a deep chest, clawed feet, wings of finger bones with thin membranes cut in a scalloped edge, spines);
// each element has its own shapes; the eyes still glow, and the ember, storm and ender dragons glow a little more;
// a hatchling is the same model at its size, standing on its feet; the voxel look is never low-poly.
// No GL. Run: ./build/test_lowpoly_dragons [--userdir dir] [--table] (exit code = failures)
#include "assets/creature_lowpoly.h"
#include "assets/tileset.h"
#include "render/creature_models.h"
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

static const char* ELEMENTS[8] = {"frost", "ember", "ender", "bog", "verdant", "sand", "storm", "tide"};

static float cmax(vec3 v) { return std::max({v.x, v.y, v.z}); }
static float cmax(vec2 v) { return std::max(v.x, v.y); }
static vec3 rgbOf(u32 c) { return vec3(c & 255, (c >> 8) & 255, (c >> 16) & 255); }
static u32 quadCol(const LowPolyMesh& m, size_t q) { return lowPolyQuadColour(m, q) & 0xFFFFFFu; }
static bool isTex(const LowPolyMesh& m, size_t q) { return (m.md.verts[q * 4].nao & 7) == VOXEL_FACE_TEX; }
static bool isGlow(const LowPolyMesh& m, size_t q) { return !isTex(m, q) && (m.md.verts[q * 4].rgba >> 24) == VOXEL_GLOW; }
static bool shadeOf(u32 c, u32 base) {
  const vec3 a = rgbOf(c), b = rgbOf(base);
  for (float k = 0.5f; k <= 1.161f; k += 0.01f) { const vec3 d = glm::abs(a - b * k); if (d.x + d.y + d.z <= 9) return true; }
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
struct Box { vec3 lo{1e9f}, hi{-1e9f}; void add(vec3 p) { lo = glm::min(lo, p); hi = glm::max(hi, p); } bool ok() const { return lo.x <= hi.x; } vec3 size() const { return hi - lo; } };
static Box meshBox(const LowPolyMesh& m) { Box b; for (auto& v : m.md.verts) b.add(m.at(v)); return b; }
static vec3 boxMin(const RigPart& p) { return p.min * 16.f; }
static vec3 boxMax(const RigPart& p) { return p.max * 16.f; }
// the mesh where the plane at `at` along axis `a` cuts it: the box of the cut (its edges crossing the plane)
static Box cut(const LowPolyMesh& m, int a, float at) {
  Box b;
  for (size_t q = 0; q + 3 < m.md.verts.size(); q += 4) for (int k = 0; k < 4; k++) {
    const vec3 p = m.at(m.md.verts[q + k]), r = m.at(m.md.verts[q + (k + 1) % 4]);
    if ((p[a] - at) * (r[a] - at) > 0 || p[a] == r[a]) continue;
    b.add(p + (r - p) * ((at - p[a]) / (r[a] - p[a])));
  }
  return b;
}
// across the cut: its width along the two other axes
static vec2 across(const LowPolyMesh& m, int a, float at) { const Box b = cut(m, a, at); if (!b.ok()) return vec2(0); const vec3 s = b.size(); return a == 0 ? vec2(s.z, s.y) : a == 1 ? vec2(s.x, s.z) : vec2(s.x, s.y); }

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
static bool isDragon(const RigModel& M) { return M.rig == "dragon"; }
static bool trapping(const RigPart& p) { return p.name.rfind("v_", 0) == 0; }

// ------------------------------------------------------------------ every look builds, every part shaped, in budget, no box
static std::map<std::string, size_t> triCounts;
static void checkBuilds() {
  printf("every model on the dragon rig builds low-poly\n");
  std::set<std::string> species;
  int looks = 0, good = 0;
  for (auto& [key, def] : reg().models.items()) {
    const RigModel* M = rigModel(key);
    if (!M || !isDragon(*M)) continue;
    looks++;
    const std::string sp = lowPolySpeciesOf(*M);
    if (sp.empty()) { CHECK(false, "%s is shaped", key.c_str()); continue; }
    species.insert(sp);
    LowPolyCreature C;
    const auto pics = synthPics(*M);
    if (!buildLowPolyCreature(*M, pics, std::vector<u8>(M->parts.size(), 0), C)) { CHECK(false, "%s builds", key.c_str()); continue; }
    std::string bad;
    const int eyes[4] = {M->find("eyeL"), M->find("eyeR"), M->find("hornL"), M->find("hornR")};
    for (size_t i = 0; i < M->parts.size(); i++) {
      const RigPart& p = M->parts[i];
      if (trapping(p)) { if (C.shaped[i]) bad += " " + p.name + "(a trapping shaped)"; continue; }
      if (!C.shaped[i] || C.part[i].md.verts.empty()) { bad += " " + p.name + "(not built)"; continue; }
      const LowPolyMesh& m = C.part[i];
      // painted from its own pictures (a glowing piece, and the rim of one, may take its eyes' or horns' colour)
      bool glows = false;
      for (size_t q = 0; q < m.md.quads(); q++) glows = glows || isGlow(m, q);
      for (size_t q = 0; q < m.md.quads(); q++) {
        const u32 c = quadCol(m, q);
        bool ok = isTex(m, q) ? c == (colOf((int)i) & 0xFFFFFFu) : shadeOf(c, colOf((int)i));
        if (!ok && glows && !isTex(m, q)) for (int e : eyes) if (e >= 0 && shadeOf(c, colOf(e))) ok = true;
        if (!ok) { bad += " " + p.name + "(a plane not its colour)"; break; }
      }
      // not a box: the box's corners cut away, and more than a box's planes (a small piece: a point or a lens of 5)
      const vec3 lo = boxMin(p), hi = boxMax(p);
      int corners = 0;
      for (int c = 0; c < 8; c++) {
        const vec3 k((c & 1) ? hi.x : lo.x, (c & 2) ? hi.y : lo.y, (c & 4) ? hi.z : lo.z);
        for (auto& v : m.md.verts) if (glm::length(m.at(v) - k) < 0.05f) { corners++; break; }
      }
      const bool small = cmax(hi - lo) < 2.5f;
      const bool membrane = p.noCull;   // (a wing's skin: its leading edge runs along its bone, checked below)
      if (!membrane && (planeCount(m) < (small ? 5u : 7u) || corners > 2))
        bad += " " + p.name + "(a box: " + std::to_string(planeCount(m)) + " planes, " + std::to_string(corners) + " corners)";
    }
    const size_t tris = C.triangles(), budget = lowPolyCreatureBudget(*M);
    if (key == sp) triCounts[sp] = tris;
    if (!bad.empty() || tris > budget || budget == 0) CHECK(false, "%s: all its parts shaped, painted its own colours, no box, %zu triangles of %zu:%s", key.c_str(), tris, budget, bad.c_str());
    else good++;
  }
  CHECK(species.size() == 16, "all eight dragons and their drakes are shaped (%zu species)", species.size());
  CHECK(looks >= 24 && good == looks, "%d models on the dragon rig, %d with every part shaped in its own colours within budget", looks, good);
  for (auto& [k, n] : triCounts) printf("    %s: %zu triangles (budget %zu)\n", k.c_str(), n, lowPolyCreatureBudget(*rigModel(k)));
}
static void printTable() {
  for (const char* key : {"frost_dragon", "frost_drake", "ember_drake_scarred"}) {
    const RigModel& M = *rigModel(key);
    LowPolyCreature C; buildLowPolyCreature(M, synthPics(M), std::vector<u8>(M.parts.size(), 0), C);
    printf("%s (%zu):", key, C.triangles());
    for (size_t i = 0; i < M.parts.size(); i++) if (C.shaped[i]) printf(" %s %zu", M.parts[i].name.c_str(), C.part[i].tris());
    printf("\n");
  }
}

// ------------------------------------------------------------------ shaped like a dragon
static void checkShapes(const std::string& key) {
  const RigModel& M = *rigModel(key); const LowPolyCreature C = buildSynth(key);
  auto mesh = [&](const char* n) { return meshOf(C, M, n); };
  auto rp = [&](const char* n) -> const RigPart& { return M.parts[M.find(n)]; };
  // the neck and tail: each segment narrower at its far end than where it starts, and the next one starting about as wide
  // as this one ends (z: the neck's segments run from their front, at low z, back to the body; the tail's from the body)
  auto widthAt = [&](const char* n, float t) { const LowPolyMesh* m = mesh(n); const RigPart& p = rp(n); return m ? across(*m, 2, boxMin(p).z + (boxMax(p).z - boxMin(p).z) * t).x : 0.f; };
  bool neck = true, flow = true;
  for (const char* n : {"neck1", "neck2"}) neck = neck && widthAt(n, 0.04f) > 0 && widthAt(n, 0.04f) < widthAt(n, 0.96f) * 0.94f;
  flow = flow && std::fabs(widthAt("neck1", 0.04f) - widthAt("neck2", 0.96f)) < widthAt("neck1", 0.04f) * 0.25f;
  const char* tails[4] = {"tail1", "tail2", "tail3", "tail4"};
  bool tail = true;
  for (int i = 0; i < 4; i++) {
    tail = tail && widthAt(tails[i], 0.96f) > 0 && widthAt(tails[i], 0.96f) < widthAt(tails[i], 0.04f) * 0.9f;
    if (i < 3) flow = flow && std::fabs(widthAt(tails[i], 0.96f) - widthAt(tails[i + 1], 0.04f)) < widthAt(tails[i], 0.96f) * 0.3f;
  }
  CHECK(neck && tail, "%s: its neck tapers to its head (%.2f -> %.2f), its tail to its tip (%.2f -> %.2f)", key.c_str(), widthAt("neck1", 0.96f), widthAt("neck2", 0.04f), widthAt("tail1", 0.04f), widthAt("tail4", 0.96f));
  CHECK(flow, "%s: each segment of its neck and tail starts about as wide as the one before it ends", key.c_str());
  // a deep chest: lower than the body's box, a slimmer waist between the chest and the haunches
  const LowPolyMesh *chest = mesh("chest"), *body = mesh("body"), *haunch = mesh("haunch");
  if (chest && body && haunch) {
    const float waist = across(*body, 2, -0.5f).x, cw = meshBox(*chest).size().x, hw = meshBox(*haunch).size().x;
    CHECK(meshBox(*chest).lo.y < boxMin(rp("body")).y - 0.5f && waist < cw * 0.85f && waist < hw * 0.9f, "%s: a deep chest and haunches either side of a slimmer waist (%.1f / %.1f / %.1f)", key.c_str(), cw, waist, hw);
  } else CHECK(false, "%s: its chest, body and haunches built", key.c_str());
  // the head: a snout narrowing to its nose, a jaw to its chin, horns tapering to a point
  const LowPolyMesh *snout = mesh("snout"), *jaw = mesh("jaw");
  CHECK(snout && jaw && across(*snout, 2, boxMin(rp("snout")).z + 0.3f).x < across(*snout, 2, boxMax(rp("snout")).z - 0.5f).x
        && across(*jaw, 2, boxMin(rp("jaw")).z + 0.3f).x < across(*jaw, 2, boxMax(rp("jaw")).z - 1).x * 0.9f, "%s: its snout and jaw narrow to the nose and chin", key.c_str());
  bool horns = true;
  for (const char* h : {"hornL", "hornR"}) {
    const LowPolyMesh* m = mesh(h);
    if (!m) { horns = false; continue; }
    // from the middle of its root (z 0), out to its farthest point: long, and only a point out there
    vec3 root(0); int nr = 0;
    for (auto& v : m->md.verts) if (m->at(v).z < 0.6f) { root += m->at(v); nr++; }
    root /= std::max(nr, 1);
    vec3 far = root; for (auto& v : m->md.verts) if (glm::length(m->at(v) - root) > glm::length(far - root)) far = m->at(v);
    Box tip; for (auto& v : m->md.verts) if (glm::length(m->at(v) - far) < 1.0f) tip.add(m->at(v));
    const float base = cmax(across(*m, 2, 0.3f));
    horns = horns && glm::length(far - root) > 6 && cmax(tip.size()) < base * 0.45f;
  }
  CHECK(horns, "%s: its horns are long and come to points", key.c_str());
  // the feet: claws coming to a point
  bool claws = true;
  for (const char* f : {"clawFR0", "clawFL1", "clawBR2", "clawBL0", "wingRc", "wingLc"}) {
    const LowPolyMesh* m = mesh(f);
    if (!m) { claws = false; continue; }
    const Box b = meshBox(*m);
    claws = claws && cmax(across(*m, 2, b.lo.z + 0.12f)) < cmax(across(*m, 2, b.hi.z - 0.12f)) * 0.5f;
  }
  CHECK(claws, "%s: its feet and wings have pointed claws", key.c_str());
  // the wings: bones tapering out to their tips, membranes thin and cut in at their trailing edge
  bool bones = true, skins = true;
  for (const char* s : {"R", "L"}) {
    for (const char* f : {"f0", "f1", "f2"}) {
      const std::string n = std::string("wing") + s + f; const LowPolyMesh* m = meshOf(C, M, n);
      if (!m) { bones = false; continue; }
      const Box b = meshBox(*m); const bool right = s[0] == 'R';
      const float root = cmax(across(*m, 0, right ? b.lo.x + 0.3f : b.hi.x - 0.3f)), tip = cmax(across(*m, 0, right ? b.hi.x - 0.2f : b.lo.x + 0.2f));
      bones = bones && tip < root * 0.4f;
    }
    for (const char* mm : {"m", "2m", "f0m", "f1m", "f2m"}) {
      const std::string n = std::string("wing") + s + mm; const LowPolyMesh* m = meshOf(C, M, n);
      const int pi = M.find(n);
      if (!m || pi < 0) { skins = false; continue; }
      const RigPart& p = M.parts[pi]; const Box b = meshBox(*m);
      const float depth = boxMax(p).z - boxMin(p).z, w = boxMax(p).x - boxMin(p).x;
      // its depth somewhere along it well short of its box's: the trailing edge cut in
      float least = 1e9f;
      for (int k = 1; k < 10; k++) { const float d = across(*m, 0, boxMin(p).x + w * k / 10.f).x; if (d > 0) least = std::min(least, d); }
      size_t tex = 0; for (size_t q = 0; q < m->md.quads(); q++) tex += isTex(*m, q);
      skins = skins && b.size().y < 0.6f && least < depth * 0.85f && tex == m->md.quads();
    }
  }
  CHECK(bones, "%s: its wings' finger bones taper to their tips", key.c_str());
  CHECK(skins, "%s: its wings' membranes are thin, painted from the wing's picture, cut in along their trailing edges", key.c_str());
  // spines along its back, rising to a point or an edge
  bool spines = true;
  for (int i = 0; i < 10; i++) { const LowPolyMesh* m = mesh(("spine" + std::to_string(i)).c_str()); spines = spines && m && meshBox(*m).size().y > 1.2f; }
  CHECK(spines, "%s: spines along its back", key.c_str());
}

// ------------------------------------------------------------------ each element its own
static std::string sig(const LowPolyMesh* m) {
  if (!m) return "none";
  const Box b = meshBox(*m);
  char s[96]; snprintf(s, sizeof s, "%zu/%.1f/%.1f/%.1f", m->md.quads(), b.size().x, b.size().y, b.size().z);
  return s;
}
static void checkElements() {
  printf("each element its own\n");
  for (const char* part : {"spine1", "frillL", "spade", "hornR"}) {
    std::set<std::string> shapes;
    for (const char* e : ELEMENTS) { const std::string k = std::string(e) + "_dragon"; const LowPolyCreature C = buildSynth(k); shapes.insert(sig(meshOf(C, *rigModel(k), part))); }
    CHECK(shapes.size() >= 7, "the eight dragons' %s: %zu shapes of their own", part, shapes.size());
  }
  // glowing: their eyes, all of them; the ember, storm and ender dragons more than their eyes
  for (const char* e : ELEMENTS) for (const char* kind : {"_dragon", "_drake"}) {
    const std::string k = std::string(e) + kind; const RigModel& M = *rigModel(k); const LowPolyCreature C = buildSynth(k);
    size_t eyes = 0, other = 0;
    for (size_t i = 0; i < M.parts.size(); i++) if (C.shaped[i]) for (size_t q = 0; q < C.part[i].md.quads(); q++) if (isGlow(C.part[i], q)) (M.parts[i].glow ? eyes : other)++;
    const bool more = std::string(e) == "ember" || std::string(e) == "storm" || std::string(e) == "ender";
    if (kind[1] == 'd' && kind[2] == 'r' && kind[3] == 'a' && kind[4] == 'g') CHECK(eyes >= 4 && (!more || other >= 8), "%s: its eyes glow (%zu planes)%s (%zu)", k.c_str(), eyes, more ? ", and more of it glows" : "", other);
    else if (!(eyes >= 4)) CHECK(false, "%s: its eyes glow", k.c_str());
  }
  // the saddle on a drake, shaped; a scarred drake's arrows stay voxels
  const RigModel& D = *rigModel("frost_drake"); const LowPolyCreature C = buildSynth("frost_drake");
  const LowPolyMesh* sad = meshOf(C, D, "saddle");
  CHECK(sad && meshOf(C, D, "girth") && meshBox(*sad).lo.y < boxMin(D.parts[D.find("saddle")]).y - 1.5f, "a drake's saddle is shaped, its flaps hanging down its sides");
}

// ------------------------------------------------------------------ the real pictures
static void checkPictures(const TileSet& ts, const char* what) {
  printf("painted from %s\n", what);
  std::map<std::string, vec3> bodyCol;
  for (const char* e : ELEMENTS) for (const char* kind : {"_dragon", "_drake", "_drake_scarred"}) {
    const std::string key = std::string(e) + kind;
    const RigModel* M = rigModel(key);
    std::vector<CreaturePics> pics; std::vector<u8> hidden;
    if (!M || !creaturePartPicsFrom(ts, key, pics, hidden)) { CHECK(false, "%s has pictures", key.c_str()); continue; }
    LowPolyCreature C;
    if (!buildLowPolyCreature(*M, pics, hidden, C)) { CHECK(false, "%s builds", key.c_str()); continue; }
    std::string bad; size_t planes = 0;
    for (size_t i = 0; i < M->parts.size(); i++) {
      if (!C.shaped[i] || hidden[i]) continue;
      std::set<u32> cols;
      u64 r = 0, g = 0, b = 0, n = 0;
      for (auto& f : pics[i]) for (u32 c : f) if (c) { cols.insert(c & 0xFFFFFFu); r += c & 255; g += (c >> 8) & 255; b += (c >> 16) & 255; n++; }
      if (n) cols.insert(voxRGBA((int)(r / n), (int)(g / n), (int)(b / n)) & 0xFFFFFFu);
      const LowPolyMesh& m = C.part[i];
      for (size_t q = 0; q < m.md.quads(); q++) if (isTex(m, q)) { planes++; if (!cols.count(quadCol(m, q))) { bad += " " + M->parts[i].name; break; } }
      if (M->parts[i].name == "body" && n) bodyCol[e] += vec3(r, g, b) / (float)n;
    }
    if (std::string(kind) != "_drake") continue;
    CHECK(bad.empty() && planes > 400, "%s: its %zu painted planes in its own pictures' colours%s", key.c_str(), planes, bad.c_str());
  }
  std::set<std::array<int, 3>> distinct;
  for (auto& [e, c] : bodyCol) distinct.insert({(int)c.x / 12, (int)c.y / 12, (int)c.z / 12});
  CHECK(distinct.size() == 8, "the eight elements' scales each a colour of their own (%zu)", distinct.size());
}

// ------------------------------------------------------------------ a hatchling, and the looks
static void checkBabyAndLook() {
  printf("hatchlings, and which look is low-poly\n");
  for (const char* key : {"frost_drake", "ember_drake", "tide_dragon"}) {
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
    if (std::string(key).find("drake") != std::string::npos) CHECK(a.ok() && b.ok() && k > 0.3f && k < 0.8f, "a %s hatchling builds, %.2f the size of a grown one", key, k);
    CHECK(std::fabs(a.lo.y) < 0.12f * M.scale, "a %s stands on its claws (lowest %.3f)", key, a.lo.y);
  }
  bool voxel = true, lp = true;
  for (auto& [key, def] : reg().models.items()) if (const RigModel* M = rigModel(key); M && isDragon(*M)) { voxel = voxel && !lowPolyCreatureFor(*M, 0); lp = lp && lowPolyCreatureFor(*M, 1); }
  CHECK(voxel && lp, "the voxel look keeps the voxel dragons; the low-poly look shapes them");
}

int main(int argc, char** argv) {
  std::string ud = (fs::temp_directory_path() / "dq-test-lowpoly-dragons").string();
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) ud = argv[++i];
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--table") { printTable(); return 0; }
  checkBuilds();
  printf("shaped like dragons\n");
  for (const char* e : ELEMENTS) checkShapes(std::string(e) + "_dragon");
  checkShapes("frost_drake");
  checkElements();
  checkBabyAndLook();
  TileSet ts;
  if (loadBuiltinTiles(ts)) checkPictures(ts, "our own tiles"); else CHECK(false, "the built-in tiles load");
  printf("%d passed, %d failed\n", passes, fails);
  return fails;
}
