// tools/test/lowpoly_monsters_test.cpp — headless checks for the monsters in the low-poly look (assets/creature_lowpoly.h,
// assets/creature_lowpoly_monsters.cpp, _spirits.cpp, _fuse.cpp, _wither.cpp): every look of theirs builds with all its
// rig parts (a body given as voxels a faceted skin over them, in their colours) within its triangle budget; no part is a plain box; each is painted from its
// own pictures (synthetic ones, our own tiles, the built-in pack's skins); every glowing part still glows and nothing
// else does; each is shaped like the creature (a slime's rounded jelly round its core, the magma slime's plates, a
// swet's drop, the mimic's teeth and tongue; the ghast's rounded body and tapering tentacles; the shulker's domed hollow
// lid over its bowl; the end crystal's frames of bars round a crystal pointed at both ends; a wisp's rounded core, the
// skull's narrower jaw and knobbed bones, a whirlwind's widening funnel; the wraith's robe widening to a ragged hem, its
// face sunk in its hood with its eyes glowing there, bony fingers; the ghost's pointed tatters; the aechor plant's
// leaves; every fuseling's rounded body, flat face, root legs flaring at the foot, its cracks laid just over its body,
// a mushroom's hollow cap; the wither's three skulls, knobbed spine, ribs curving round it and tapering tail); the
// voxel look never changes; and what is still voxels in the low-poly look (--missing lists it).
// No GL. Run: ./build/test_lowpoly_monsters [--userdir dir] [--missing] [--table [key]] (exit code = failures)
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

// the species shaped here (a look finds its species by packBase) and the rigs they are on
static const std::vector<std::string> SPECIES = {
  "slime", "magma_slime", "swet", "golden_swet", "end_slime", "slider", "sentry", "mimic", "ghast", "zephyr", "shulker", "end_crystal",
  "cinder_wisp", "whirlwind", "evil_whirlwind", "skull", "wraith", "ghost", "pumpkin_creature", "aechor_plant", "wither",
  "wither_storm", "wither_storm_p0", "wither_storm_p1", "wither_storm_p2", "wither_storm_p3", "wither_storm_p5",
  "fuseling", "frost_fuseling", "dune_fuseling", "bog_fuseling", "ember_fuseling", "moss_fuseling", "sky_fuseling", "redlands_fuseling",
  "jungle_fuseling", "beach_fuseling", "savanna_fuseling", "meadow_fuseling", "mushroom_fuseling", "gravel_fuseling", "swamp_fuseling",
  "iron_golem", "frost_golem", "moss_golem", "sandstone_golem", "savanna_golem", "cinder_golem", "enderman", "witch", "warlock", "hollow_archmage", "raider",
  "ogre", "minotaur", "werewolf", "naga", "warden", "giant", "rot_king", "fire_minion", "sun_spirit", "valkyrie", "scarecrow", "snow_sentry"};
static const std::set<std::string> RIGS = {"biped", "pod", "slime", "ghast", "zephyr", "shulker", "crystal", "wisp", "wraith", "hw_pumpkin", "aechor", "wither", "wither_storm"};
// the creatures the brief names (each look of theirs drawn low-poly)
static const std::vector<std::string> MOBS = {
  "fuseling", "frost_fuseling", "dune_fuseling", "bog_fuseling", "ember_fuseling", "moss_fuseling", "sky_fuseling", "redlands_fuseling", "jungle_fuseling",
  "beach_fuseling", "savanna_fuseling", "meadow_fuseling", "mushroom_fuseling", "gravel_fuseling", "swamp_fuseling",
  "slime", "magma_slime", "sulfur_slime", "end_slime", "swet", "golden_swet", "slider", "sentry", "mimic", "shulker", "zephyr", "ghast", "wither", "wither_storm", "skull",
  "end_crystal", "wraith", "whirlwind", "evil_whirlwind", "cinder_wisp", "crystal_wisp", "ghost", "pumpkin_creature", "aechor_plant"};
static bool mine(const std::string& sp) { return std::find(SPECIES.begin(), SPECIES.end(), sp) != SPECIES.end(); }
// what the low-poly look draws for a model key (the game's own model where an import replaced it for the voxel look)
static const RigModel* drawn(const std::string& key) { return creatureDrawRig(key, 1); }

static vec3 rgbOf(u32 c) { return vec3(c & 255, (c >> 8) & 255, (c >> 16) & 255); }
static u32 quadCol(const LowPolyMesh& m, size_t q) { return lowPolyQuadColour(m, q) & 0xFFFFFFu; }
static bool isTex(const LowPolyMesh& m, size_t q) { return (m.md.verts[q * 4].nao & 7) == VOXEL_FACE_TEX; }
// a plane drawn unlit: a sculpted piece in a glowing colour, or a plane of a glowing part's picture
static bool isGlow(const LowPolyMesh& m, size_t q) {
  if (!isTex(m, q)) return (m.md.verts[q * 4].rgba >> 24) == VOXEL_GLOW;
  if (!m.md.tex) return false;
  vec2 uv(0); for (int k = 0; k < 4; k++) uv += voxelUV(m.md.verts[q * 4 + k].rgba) * 0.25f;
  return m.md.tex->at((int)std::floor(uv.x), (int)std::floor(uv.y))[3] == LOWPOLY_GLOW_TEXEL;
}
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
static bool tapers(const LowPolyMesh* m, int ax, float f0, float f1, int ext, float factor) {
  if (!m) return false;
  const float a = extentAt(*m, ax, f0, ext), b = extentAt(*m, ax, f1, ext);
  return a > 0 && b > 0 && b < a * factor;
}
// the stretches a cut across the mesh covers along ext (overlapping ones joined): plates stacked are several
static std::vector<vec2> spans(const LowPolyMesh& m, int ax, float at, int ext) {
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
static int clusters2(const std::vector<vec2>& pts, float gap) {
  std::vector<int> g(pts.size(), -1); int n = 0;
  for (size_t i = 0; i < pts.size(); i++) {
    if (g[i] >= 0) continue;
    g[i] = n; std::vector<size_t> st{i};
    while (!st.empty()) { size_t a = st.back(); st.pop_back(); for (size_t j = 0; j < pts.size(); j++) if (g[j] < 0 && glm::length(pts[a] - pts[j]) <= gap) { g[j] = n; st.push_back(j); } }
    n++;
  }
  return n;
}
static vec3 boxMin(const RigPart& p) { return p.min * 16.f; }
static vec3 boxMax(const RigPart& p) { return p.max * 16.f; }
static vec3 quadNormal(const LowPolyMesh& m, size_t q) {
  const vec3 a = m.at(m.md.verts[q * 4]), b = m.at(m.md.verts[q * 4 + 1]), c = m.at(m.md.verts[q * 4 + 2]), d = m.at(m.md.verts[q * 4 + 3]);
  const vec3 n = glm::cross(b - a, c - a) + glm::cross(c - a, d - a);
  return glm::length(n) > 1e-6f ? glm::normalize(n) : vec3(0);
}
static vec3 quadMid(const LowPolyMesh& m, size_t q) { vec3 s(0); for (int k = 0; k < 4; k++) s += m.at(m.md.verts[q * 4 + k]) * 0.25f; return s; }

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
struct Model { std::string key; const RigModel* M; LowPolyCreature C; };
static Model model(const std::string& key) {
  Model m{key, drawn(key), {}};
  if (m.M) buildLowPolyCreature(*m.M, synthPics(*m.M), std::vector<u8>(m.M->parts.size(), 0), m.C);
  return m;
}
static const LowPolyMesh* mesh(const Model& m, const std::string& part) {
  if (!m.M) return nullptr;
  const int i = m.M->find(part);
  return i >= 0 && i < (int)m.C.part.size() && m.C.shaped[i] && !m.C.part[i].md.verts.empty() ? &m.C.part[i] : nullptr;
}
static const RigPart& rp(const RigModel& M, const std::string& n) { static RigPart none; const int i = M.find(n); return i >= 0 ? M.parts[i] : none; }
static bool isVox(const RigPart& p) { return p.vox.is_object() || p.vox.is_array(); }

// ------------------------------------------------------------------ what is still voxels
// every creature model the game draws on a rig of its own (not on the shared body in the low-poly look, not from a
// player skin) that has no low-poly species: what is still voxels in the low-poly look
static std::map<std::string, std::vector<std::string>> stillVoxel() {
  std::map<std::string, std::vector<std::string>> out;   // rig -> models
  std::set<std::string> used;   // the models some creature uses (its own, its looks)
  for (auto& [t, def] : reg().mobs.items()) {
    const CreatureType* T = creatureType(t);
    if (!T || T->npc || T->explicitSkin) continue;
    used.insert(T->model);
    for (auto& v : T->variants) used.insert(v);
    for (auto& v : T->vdefs) used.insert(v.model);
  }
  for (const std::string& key : used) {
    const RigModel* M = drawn(key);
    if (!M || M->parts.empty()) continue;
    if (creatureOnSharedBody(*M, 1) || lowPolyCreatureFor(*M, 1)) continue;
    bool any = false;   // (nothing but voxel lists: drawn from its voxels in both looks)
    for (const RigPart& p : M->parts) any = any || !isVox(p);
    if (any) out[M->rig.empty() ? "?" : M->rig].push_back(key);
  }
  return out;
}
static void printMissing() {
  size_t n = 0;
  for (auto& [rig, keys] : stillVoxel()) {
    printf("%s (%zu):", rig.c_str(), keys.size());
    for (auto& k : keys) printf(" %s", k.c_str());
    printf("\n");
    n += keys.size();
  }
  printf("%zu models still voxels in the low-poly look\n", n);
}

// ------------------------------------------------------------------ every look builds, every part shaped, in budget, no box
static std::map<std::string, size_t> triCounts, mostTris;   // (its own model; the most of any look of it)
static void checkBuilds() {
  printf("every look of the monsters builds low-poly\n");
  std::set<std::string> found;
  int looks = 0, good = 0;
  for (auto& [key, def] : reg().models.items()) {
    const RigModel* M = drawn(key);
    if (!M) continue;
    const std::string sp = lowPolySpeciesOf(*M);
    if (sp.empty() || !mine(sp)) continue;
    looks++; found.insert(sp);
    LowPolyCreature C;
    if (!buildLowPolyCreature(*M, synthPics(*M), std::vector<u8>(M->parts.size(), 0), C)) { CHECK(false, "%s builds", key.c_str()); continue; }
    std::string bad;
    for (size_t i = 0; i < M->parts.size(); i++) {
      const RigPart& p = M->parts[i];
      if (isVox(p) && p.vox.is_object() && p.vox.contains("c") && !p.vox["c"].empty()) {   // (a body of voxels: a skin over them, in their colours)
        std::set<u32> cols; for (auto& c : p.vox["c"]) { const u32 rgb = c[6].get<u32>(); cols.insert(voxRGBA((int)((rgb >> 16) & 255), (int)((rgb >> 8) & 255), (int)(rgb & 255)) & 0xFFFFFFu); }
        if (!C.shaped[i] || C.part[i].md.verts.empty()) { bad += " " + p.name + "(a body of voxels not built)"; continue; }
        for (size_t q = 0; q < C.part[i].md.quads(); q++) if (!cols.count(quadCol(C.part[i], q))) { bad += " " + p.name + "(a plane not its voxels' colour)"; break; }
        continue;
      }
      if (isVox(p) || !p.item.empty()) { if (C.shaped[i]) bad += " " + p.name + "(an empty voxel list or a block shaped)"; continue; }
      if (!C.shaped[i] || C.part[i].md.verts.empty()) { bad += " " + p.name + "(not built)"; continue; }
      const LowPolyMesh& m = C.part[i];
      for (size_t q = 0; q < m.md.quads(); q++) {
        const u32 c = quadCol(m, q);
        if (!(isTex(m, q) ? c == (colOf((int)i) & 0xFFFFFFu) : shadeOf(c, colOf((int)i)))) { bad += " " + p.name + "(a plane not its colour)"; break; }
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
    mostTris[sp] = std::max(mostTris[sp], tris);
    if (!bad.empty() || tris > budget || budget == 0) CHECK(false, "%s: all its parts shaped, painted its own colours, no box, %zu triangles of %zu:%s", key.c_str(), tris, budget, bad.c_str());
    else good++;
  }
  CHECK(found.size() == SPECIES.size(), "all %zu monsters are shaped (%zu found)", SPECIES.size(), found.size());
  CHECK(looks >= 99 && good == looks, "%d looks of theirs, %d with every part shaped in its own colours within budget", looks, good);
  std::string miss;
  for (const std::string& t : MOBS) {
    const CreatureType* T = creatureType(t);
    if (!T) { miss += " " + t + "(no such creature)"; continue; }
    std::vector<std::string> ms{T->model};
    for (auto& v : T->variants) ms.push_back(v);
    for (auto& v : T->vdefs) ms.push_back(v.model);
    for (auto& k : ms) { const RigModel* M = drawn(k); if (!M || !lowPolyCreatureFor(*M, 1)) miss += " " + t + ":" + k; }
  }
  CHECK(miss.empty(), "every look of the %zu creatures named is shaped:%s", MOBS.size(), miss.c_str());
  std::string left;
  for (auto& [rig, keys] : stillVoxel()) if (RIGS.count(rig)) for (auto& k : keys) left += " " + k;
  CHECK(left.empty(), "no monster on these rigs is left in voxels:%s", left.c_str());
  printf("    triangles:");
  for (const std::string& s : SPECIES) printf(" %s %zu (looks %zu)/%zu", s.c_str(), triCounts[s], mostTris[s], drawn(s) ? lowPolyCreatureBudget(*drawn(s)) : 0);
  printf("\n");
}
static void printTable(const std::string& only) {
  for (auto& [key, def] : reg().models.items()) {
    const RigModel* M = drawn(key);
    if (!M || !mine(lowPolySpeciesOf(*M)) || (!only.empty() && key != only) || (only.empty() && !mine(key))) continue;
    const Model m = model(key);
    printf("%s (%zu of %zu):", key.c_str(), m.C.triangles(), lowPolyCreatureBudget(*M));
    for (size_t i = 0; i < M->parts.size(); i++) if (m.C.shaped[i]) {
      const Box b = meshBox(m.C.part[i]);
      printf(" %s %zu", M->parts[i].name.c_str(), m.C.part[i].tris());
      if (!only.empty()) {   // (its box, and how many of its planes face in toward its middle: none should)
        int in = 0; const LowPolyMesh& pm = m.C.part[i];
        for (size_t q = 0; q < pm.md.quads(); q++) if (glm::dot(quadNormal(pm, q), quadMid(pm, q) - b.mid()) < -0.05f) in++;
        printf(" [%.1f %.1f %.1f .. %.1f %.1f %.1f] %d facing in\n  ", b.lo.x, b.lo.y, b.lo.z, b.hi.x, b.hi.y, b.hi.z, in);
      }
    }
    printf("\n");
    if (!only.empty()) {   // (its own tiles' pictures: how much of each part's is solid)
      TileSet ts; std::vector<CreaturePics> pics; std::vector<u8> hidden;
      if (loadBuiltinTiles(ts) && creaturePartPicsFrom(ts, key, pics, hidden))
        for (size_t i = 0; i < M->parts.size() && i < pics.size(); i++) {
          int n = 0; for (auto& f : pics[i]) for (u32 c : f) if (c) n++;
          printf("  %s: %d solid texels of its tiles\n", M->parts[i].name.c_str(), n);
        }
    }
  }
}

// ------------------------------------------------------------------ glowing parts
static void checkGlow() {
  printf("glowing parts still glow\n");
  int looks = 0; std::string bad;
  for (auto& [key, def] : reg().models.items()) {
    const RigModel* M = drawn(key);
    if (!M || !mine(lowPolySpeciesOf(*M))) continue;
    bool any = false;
    for (const RigPart& p : M->parts) any = any || p.glow || p.unlit;
    if (!any) continue;
    looks++;
    const Model m = model(key);
    for (size_t i = 0; i < M->parts.size(); i++) {
      const RigPart& p = M->parts[i];
      const LowPolyMesh* lm = mesh(m, p.name);
      if (!lm) continue;
      size_t g = 0; for (size_t q = 0; q < lm->md.quads(); q++) if (isGlow(*lm, q)) g++;
      const bool should = p.glow || p.unlit;
      if (should && g * 10 < lm->md.quads() * 9) bad += " " + key + ":" + p.name + "(" + std::to_string(g) + " of " + std::to_string(lm->md.quads()) + " glow)";
      if (!should && g) bad += " " + key + ":" + p.name + "(glows)";
    }
  }
  CHECK(looks >= 15 && bad.empty(), "%d looks with glowing parts: those glow, nothing else does%s", looks, bad.c_str());
}

// ------------------------------------------------------------------ shaped like the creatures
static void checkSlimes() {
  printf("slimes and the mimic\n");
  for (const char* k : {"slime", "end_slime", "swet", "golden_swet", "slider", "sentry"}) {
    const Model m = model(k);
    const LowPolyMesh* c = mesh(m, "cube"); const LowPolyMesh* core = mesh(m, "core");
    const float W = boxMax(rp(*m.M, "cube")).x - boxMin(rp(*m.M, "cube")).x;
    const bool stone = std::string(k) == "slider" || std::string(k) == "sentry";
    const Box cb = c ? meshBox(*c) : Box(), kb = core ? meshBox(*core) : Box();
    CHECK(c && std::fabs(cb.lo.y) < 0.05f && extentAt(*c, 1, 0.97f, 0) < W * (stone ? 0.99f : 0.85f) && extentAt(*c, 1, 0.97f, 0) < extentAt(*c, 1, 0.4f, 0),
          "the %s's jelly is rounded over its top, settled flat on the ground", k);
    bool face = false;   // its face on the core's flat front
    if (core) { size_t n = 0; for (size_t q = 0; q < core->md.quads(); q++) if (isTex(*core, q) && quadNormal(*core, q).z < -0.99f && std::fabs(quadMid(*core, q).z - kb.lo.z) < 0.05f) n++; face = n >= 4; }
    CHECK(core && face && cb.lo.x < kb.lo.x && cb.hi.x > kb.hi.x && cb.hi.y > kb.hi.y && cb.lo.z < kb.lo.z, "its core sits inside it, its face on a flat front");
  }
  {
    const Model m = model("swet"); const LowPolyMesh* c = mesh(m, "cube");
    CHECK(c && tapers(c, 1, 0.4f, 0.96f, 0, 0.5f), "a swet is a drop, narrowing to its top");
    const Model g = model("magma_slime"); const LowPolyMesh* p = mesh(g, "cube");
    const size_t plates = p ? spans(*p, 0, 0.f, 1).size() : 0;
    CHECK(plates == 4, "the magma slime's crust is a stack of plates apart (%zu)", plates);
  }
  {
    const Model m = model("mimic");
    const LowPolyMesh* b = mesh(m, "cube"); const LowPolyMesh* l = mesh(m, "lid"); const LowPolyMesh* t = mesh(m, "tongue");
    size_t up = 0, down = 0;
    if (b) for (size_t q = 0; q < b->md.quads(); q++) if (!isTex(*b, q) && quadMid(*b, q).y > boxMax(rp(*m.M, "cube")).y) up++;
    if (l) for (size_t q = 0; q < l->md.quads(); q++) if (!isTex(*l, q) && quadMid(*l, q).y < boxMin(rp(*m.M, "lid")).y) down++;
    CHECK(up >= 16 && down >= 12, "the mimic has teeth along its mouth, up from the chest and down from its lid (%zu, %zu planes)", up, down);
    CHECK(t && tapers(t, 2, 0.6f, 0.02f, 0, 0.8f), "its tongue narrows to a rounded tip");
  }
}

static void checkFloaters() {
  printf("the ghast, zephyr, shulker, end crystal, wisps, whirlwinds, the skull\n");
  {
    const Model m = model("ghast"); const LowPolyMesh* b = mesh(m, "body");
    CHECK(b && extentAt(*b, 1, 0.98f, 0) < 16 * 0.8f && extentAt(*b, 0, 0.98f, 1) < 16 * 0.8f, "the ghast's body is rounded");
    bool tent = true, wave = false;
    for (int i = 0; i < 9; i++) {
      const LowPolyMesh* t = mesh(m, "tent" + std::to_string(i));
      tent = tent && t && tapers(t, 1, 0.75f, 0.03f, 0, 0.6f) && meshBox(*t).hi.y > 0.5f;
      if (t) { const Box c = cut(*t, 1, -1.f); for (int j = 1; j < 10; j++) { const Box a = cut(*t, 1, meshBox(*t).lo.y + (meshBox(*t).size().y - 2) * j / 10.f); wave = wave || std::fabs(a.mid().x - c.mid().x) > 0.25f; } }
    }
    CHECK(tent && wave, "its tentacles taper to their tips, wave as they hang, and reach up into its body");
  }
  {
    const Model m = model("shulker"); const LowPolyMesh* l = mesh(m, "lid"); const LowPolyMesh* b = mesh(m, "base");
    float under = 1e9f; if (l) for (auto& v : l->md.verts) { const vec3 p = l->at(v); if (std::fabs(p.x) < 1.5f && std::fabs(p.z + 8) < 1.5f) under = std::min(under, p.y); }
    CHECK(l && b && under > meshBox(*l).lo.y + 4 && tapers(l, 1, 0.5f, 0.98f, 0, 0.85f) && tapers(b, 1, 0.8f, 0.02f, 0, 0.92f),
          "the shulker's lid is a domed shell, hollow underneath, over a bowl narrower to its foot");
  }
  {
    const Model m = model("end_crystal");
    bool frames = true;
    for (const char* f : {"frameA", "frameB"}) {
      const LowPolyMesh* fm = mesh(m, f);
      std::vector<vec2> pts; if (fm) for (const vec3& p : cutPts(*fm, 1, 0.f)) pts.push_back(vec2(p.x, p.z));
      frames = frames && fm && clusters2(pts, 1.6f) == 4;
    }
    CHECK(frames, "the end crystal's frames are cubes of bars (four apart through their middles)");
    const LowPolyMesh* c = mesh(m, "core");
    CHECK(c && tapers(c, 1, 0.5f, 0.03f, 0, 0.25f) && tapers(c, 1, 0.5f, 0.97f, 0, 0.25f), "its crystal is faceted, pointed at both ends");
  }
  {
    const Model m = model("skull"); const LowPolyMesh* c = mesh(m, "core");
    CHECK(c && extentAt(*c, 1, 0.12f, 0) < extentAt(*c, 1, 0.75f, 0) * 0.92f, "the skull's jaw is narrower than its crown");
    bool bones = true;
    for (int i = 0; i < 12; i++) { const LowPolyMesh* r = mesh(m, "rod" + std::to_string(i)); bones = bones && r && extentAt(*r, 1, 0.5f, 0) < extentAt(*r, 1, 0.04f, 0) * 0.75f; }
    CHECK(bones, "its bones are knobbed at their ends");
    const Model w = model("whirlwind"); const LowPolyMesh* f = mesh(w, "core");
    CHECK(f && extentAt(*f, 1, 0.97f, 0) > extentAt(*f, 1, 0.05f, 0) * 3, "a whirlwind's funnel widens up");
    const Model z = model("cinder_wisp"); const LowPolyMesh* zc = mesh(z, "core");
    CHECK(zc && extentAt(*zc, 1, 0.97f, 0) < 8 * 0.85f, "a wisp's core is rounded");
  }
}

static void checkSpirits() {
  printf("the wraith, the ghost, the aechor plant\n");
  for (const char* k : {"wraith", "wraith_lantern", "wraith_tattered"}) {
    const Model m = model(k);
    const LowPolyMesh* b = mesh(m, "body"); const LowPolyMesh* h = mesh(m, "head"); const LowPolyMesh* e = mesh(m, "eyes"); const LowPolyMesh* hem = mesh(m, "hem");
    CHECK(b && extentAt(*b, 1, 0.03f, 0) > extentAt(*b, 1, 0.97f, 0) * 1.4f, "the %s's robe widens down from sloping shoulders", k);
    const RigPart& hp = rp(*m.M, "head");
    float face = 1e9f;   // (the front of its head down the middle, about its eyes' height)
    if (h) for (const vec3& p : cutPts(*h, 0, 0.f)) if (std::fabs(p.y - (boxMin(hp).y + boxMax(hp).y) * 0.5f) < 3.2f && p.z < 0) face = std::min(face, p.z);
    CHECK(h && face < 0 && face > boxMin(hp).z + 1.2f, "its face is sunk into its hood (%.1f px back)", face - boxMin(hp).z);
    CHECK(e && meshBox(*e).lo.z > boxMin(hp).z + 0.5f, "its glowing eyes lie on the sunk face");
    CHECK(hem && meshBox(*hem).lo.y < boxMin(rp(*m.M, "hem")).y - 1.2f, "its hem is ragged, tatters hanging below it");
    bool fingers = true;
    for (const char* a : {"armR", "armL"}) { const LowPolyMesh* am = mesh(m, a); fingers = fingers && am && meshBox(*am).lo.y < boxMin(rp(*m.M, a)).y - 1.2f; }
    CHECK(fingers, "bony fingers reach from its sleeves");
  }
  {
    const Model m = model("ghost"); bool tails = true;
    for (const char* t : {"tailFL", "tailFR", "tailBL", "tailBR"}) tails = tails && tapers(mesh(m, t), 1, 0.85f, 0.03f, 0, 0.4f);
    CHECK(tails, "the ghost's sheet hangs in pointed tatters");
    const Model a = model("aechor_plant"); bool leaves = true;
    for (int i = 0; i < 5; i++) leaves = leaves && tapers(mesh(a, "leaf" + std::to_string(i)), 0, 0.3f, 0.97f, 2, 0.4f);
    CHECK(leaves, "the aechor plant's leaves narrow to their tips");
  }
}

static void checkFuselings() {
  printf("fuselings\n");
  std::string bad;
  for (const std::string& k : SPECIES) {
    if (k.find("fuseling") == std::string::npos) continue;
    const Model m = model(k);
    const LowPolyMesh* b = mesh(m, "body"); const LowPolyMesh* h = mesh(m, "head");
    if (!b || !h) { bad += " " + k + "(no body or head)"; continue; }
    const RigPart& bp = rp(*m.M, "body"); const RigPart& hp = rp(*m.M, "head");
    if (!(extentAt(*b, 1, 0.99f, 0) < (boxMax(bp).x - boxMin(bp).x) * 0.97f)) bad += " " + k + "(body not rounded)";
    size_t face = 0;
    for (size_t q = 0; q < h->md.quads(); q++) if (isTex(*h, q) && quadNormal(*h, q).z < -0.99f && std::fabs(quadMid(*h, q).z - boxMin(hp).z) < 0.06f) face++;
    if (face < 4 || !(extentAt(*h, 2, 0.99f, 0) < (boxMax(hp).x - boxMin(hp).x) * 0.97f)) bad += " " + k + "(head: no flat face or not rounded)";
    for (const char* l : {"legFL", "legFR", "legBL", "legBR"}) {
      const LowPolyMesh* lm = mesh(m, l); const RigPart& lp = rp(*m.M, l);
      if (!lm || std::fabs(meshBox(*lm).lo.y - boxMin(lp).y) > 0.05f || !(cut(*lm, 1, boxMin(lp).y + 0.1f).size().x > cut(*lm, 1, boxMin(lp).y + (boxMax(lp).y - boxMin(lp).y) * 0.4f).size().x * 1.12f))
        bad += " " + k + ":" + l + "(not flat-footed or not flaring)";
    }
  }
  CHECK(bad.empty(), "every fuseling's body and head are rounded, its face on a flat front, its legs standing flat and flaring at the foot%s", bad.c_str());
  {   // the bark one's glowing cracks lie just over its shaped body
    const Model m = model("ember_fuseling"); const LowPolyMesh* b = mesh(m, "body"); const LowPolyMesh* c = mesh(m, "cracks");
    bool over = b && c;
    if (over) for (float y : {2.f, 6.f, 10.f}) { const float d = (cut(*c, 1, y).size().x - cut(*b, 1, y).size().x) * 0.5f; over = over && d > 0.02f && d < 0.4f; }
    CHECK(over, "a fuseling's glowing cracks lie just over its body's shaped surface");
    const Model g = model("mushroom_fuseling"); const LowPolyMesh* cap = mesh(g, "cap");
    float under = 1e9f; if (cap) for (auto& v : cap->md.verts) { const vec3 p = cap->at(v); if (std::fabs(p.x) < 1.5f && std::fabs(p.z) < 1.5f) under = std::min(under, p.y); }
    CHECK(cap && under > meshBox(*cap).lo.y + 0.6f && tapers(cap, 1, 0.2f, 0.97f, 0, 0.7f), "the mushroom fuseling's cap is domed and hollow beneath");
    const Model f = model("frost_fuseling"); size_t tiles = 0;
    for (const RigPart& p : f.M->parts) if (p.name.rfind("face_", 0) == 0) { const LowPolyMesh* t = mesh(f, p.name); if (t && meshBox(*t).lo.z < boxMin(rp(*f.M, "head")).z) tiles++; }
    CHECK(tiles >= 6, "the stones of a face stand on its head's front (%zu)", tiles);
  }
}

static void checkBipeds() {
  printf("the golems, the enderman, the witch, the raiders and the other two-legged ones\n");
  std::string bad;
  for (const char* k : {"iron_golem", "iron_golem_copper", "frost_golem", "moss_golem", "enderman", "witch", "warlock", "raider", "ogre", "minotaur", "werewolf", "naga", "warden", "giant"}) {
    const Model m = model(k);
    if (!m.M) { bad += std::string(" ") + k + "(none)"; continue; }
    const LowPolyMesh* h = mesh(m, "head"); const LowPolyMesh* b = mesh(m, "body");
    const RigPart& hp = rp(*m.M, "head");
    size_t face = 0;
    if (h) for (size_t q = 0; q < h->md.quads(); q++) if (isTex(*h, q) && quadNormal(*h, q).z < -0.99f && std::fabs(quadMid(*h, q).z - boxMin(hp).z) < 0.06f) face++;
    if (!h || face < 1) bad += std::string(" ") + k + "(no flat face)";
    if (!b || !(extentAt(*b, 1, 0.75f, 0) > extentAt(*b, 1, 0.05f, 0))) bad += std::string(" ") + k + "(no chest)";
    for (const char* f : {"foreR", "foreL"}) if (!tapers(mesh(m, f), 1, 0.6f, 0.01f, 0, 0.9f)) bad += std::string(" ") + k + ":" + f + "(no fist)";
    for (const char* s : {"shinR", "shinL"}) { const LowPolyMesh* sm = mesh(m, s); if (!sm || std::fabs(meshBox(*sm).lo.y - boxMin(rp(*m.M, s)).y) > 0.05f || meshBox(*sm).lo.z > boxMin(rp(*m.M, s)).z - 0.1f) bad += std::string(" ") + k + ":" + s + "(no boot)"; }
  }
  CHECK(bad.empty(), "each has its face on a flat front, a fuller chest, rounded fists, boots standing flat with their toes forward%s", bad.c_str());
  for (const char* k : {"witch", "raider", "warlock"}) {
    const Model m = model(k); const LowPolyMesh* hd = mesh(m, "hood"); const RigPart& hp = rp(*m.M, "hood");
    float front = 1e9f; if (hd) for (const vec3& p : cutPts(*hd, 0, 0.f)) if (std::fabs(p.y - (boxMin(hp).y + boxMax(hp).y) * 0.5f) < 3.f && p.z < 0) front = std::min(front, p.z);
    CHECK(hd && front > boxMin(rp(*m.M, "head")).z + 0.5f, "the %s's hood is open over its face (sunk %.1f px)", k, front - boxMin(hp).z);
  }
  {
    const Model m = model("enderman"); const LowPolyMesh* e = mesh(m, "eyeglow");
    size_t g = 0; if (e) for (size_t q = 0; q < e->md.quads(); q++) if (isGlow(*e, q)) g++;
    CHECK(e && g >= 4, "the enderman's eyes glow");
  }
}

static void checkWither() {
  printf("the wither\n");
  const Model m = model("wither");
  bool skulls = true;
  for (const char* n : {"head", "headR", "headL"}) { const LowPolyMesh* h = mesh(m, n); skulls = skulls && h && extentAt(*h, 1, 0.1f, 0) < extentAt(*h, 1, 0.75f, 0) * 0.95f && extentAt(*h, 2, 0.98f, 0) < extentAt(*h, 2, 0.5f, 0) * 0.95f; }
  CHECK(skulls, "its three skulls are rounded, their jaws narrower than their crowns");
  const LowPolyMesh* s = mesh(m, "ribcage");
  int bumps = 0; if (s) { float prev = -1; int dir = 0; for (int i = 1; i < 40; i++) { const float e = extentAt(*s, 1, i / 40.f, 0); if (prev >= 0 && std::fabs(e - prev) > 0.05f) { const int d = e > prev ? 1 : -1; if (d != dir) bumps++; dir = d; } prev = e; } }
  CHECK(bumps >= 5, "its spine is knobbed vertebrae (%d turns)", bumps);
  bool ribs = true;
  for (const char* r : {"ribcage#1", "ribcage#2", "ribcage#3"}) { const LowPolyMesh* rm = mesh(m, r); ribs = ribs && rm && cut(*rm, 0, meshBox(*rm).lo.x + 0.3f).mid().z < cut(*rm, 0, meshBox(*rm).mid().x).mid().z - 1.f; }
  CHECK(ribs, "its ribs curve forward round its spine");
  CHECK(tapers(mesh(m, "tail"), 1, 0.85f, 0.08f, 0, 0.6f), "its tail tapers to a point");
}

// ------------------------------------------------------------------ their own pictures, the voxel look
static void checkPictures(const TileSet& ts, const char* what) {
  printf("painted from %s\n", what);
  int good = 0, n = 0; std::string bad;
  std::vector<std::string> keys = SPECIES;
  for (const char* v : {"slime_mossy", "magma_slime_obsidian", "mimic_gilded", "ghast_soul", "zephyr_storm", "shulker_violet", "crystal_wisp_rose", "wraith_tattered", "fuseling_ore", "frost_fuseling_icicled", "swamp_fuseling_elder"}) keys.push_back(v);
  for (const std::string& key : keys) {
    const RigModel* M = drawn(key);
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
      else continue;   // (no picture at all, a whirlwind's clear cloud: the builder's own mid grey)
      const LowPolyMesh& m = C.part[i];
      for (size_t q = 0; q < m.md.quads(); q++) if (isTex(m, q)) { planes++; if (!cols.count(quadCol(m, q))) { b += " " + M->parts[i].name; break; } }
    }
    if (b.empty() && (planes > 40 || key.find("whirlwind") != std::string::npos)) good++; else bad += " " + key + "(" + std::to_string(planes) + " planes" + b + ")";
  }
  CHECK(good == n, "%d of %d looks have every painted plane in their own pictures' colours%s", good, n, bad.c_str());
}
static void checkLook() {
  printf("which look is low-poly\n");
  bool voxel = true;
  // (but the fragment guardians: sculpted in both looks, never a voxel body: tools/test/guardian_models_test.cpp)
  auto guardian = [](const std::string& k) { return reg().mobs.is_object() && reg().mobs.contains(k) && reg().mobs[k].is_object() && reg().mobs[k].contains("trailGuardian"); };
  for (auto& [key, def] : reg().models.items()) { const RigModel* M = rigModel(key); if (M && !guardian(key) && lowPolyCreatureFor(*M, 0)) voxel = false; }
  for (const std::string& key : SPECIES) voxel = voxel && drawn(key) && lowPolyCreatureFor(*drawn(key), 1);
  CHECK(voxel, "the voxel look keeps every creature's voxel model; the low-poly look shapes these");
  bool left = true;   // a model of one of these names on another rig (an imported one) is left as it is
  for (const char* key : {"ghast", "slime", "wither", "wraith"}) { RigModel M = *drawn(key); M.rig = "imported"; left = left && !lowPolyCreatureFor(M, 1); }
  CHECK(left, "a look of the same name on another rig keeps its own model");
}

int main(int argc, char** argv) {
  std::string ud = (fs::temp_directory_path() / "dq-test-lowpoly-monsters").string();
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) ud = argv[++i];
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--missing") { printMissing(); return 0; }
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--table") { printTable(i + 1 < argc ? argv[i + 1] : ""); return 0; }
  checkBuilds();
  checkGlow();
  checkSlimes();
  checkFloaters();
  checkSpirits();
  checkFuselings();
  checkWither();
  checkBipeds();
  checkLook();
  TileSet ts;
  if (loadBuiltinTiles(ts)) checkPictures(ts, "our own tiles"); else CHECK(false, "the built-in tiles load");
  applyResourcePack(ts, "");
  checkPictures(ts, "the built-in pack's skins");
  printf("%d passed, %d failed\n", passes, fails);
  return fails;
}
