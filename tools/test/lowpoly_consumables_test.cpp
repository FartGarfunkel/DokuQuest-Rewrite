// tools/test/lowpoly_consumables_test.cpp — headless checks for the foods, potions, spawn eggs, drinks and stews in the
// low-poly look (assets/item_lowpoly_consumables.h): every one of them (and every other food, potion, egg and bottle the
// game has) builds a low-poly model in look 1, all flat-lit planes, within the item budget, with our tiles and with the
// built-in pack; it is painted from its own picture texel for texel; it is solid (round things as deep as they are wide,
// a slab thinner); a potion is clear glass round its liquid, the liquid its own colour and a liquid (it sloshes, and
// glows when enchanted), a splash and a lingering one too, the empty bottle empty; a spawn egg keeps its picture's
// spots; a bite takes a piece out; and the voxel look is the voxel models as they were.
// No GL. Run: ./build/test_lowpoly_consumables [--userdir dir] [--table] [--dump dir] (exit code = failures)
//   --dump dir: each item's picture (as the game has it, the pack's) to dir/<key>.png, for the contact sheets
#include "assets/item_lowpoly.h"
#include "assets/item_build.h"
#include "assets/char_lowpoly.h"
#include "assets/tileset.h"
#include "core/registry.h"
#include "core/init.h"
#include "common/fs.h"
#include <set>
#include <map>
#include <cstdio>
#include <cmath>
#include <algorithm>
#include <cstring>

using namespace dq;
static int fails = 0, passes = 0;
#define CHECK(c, ...) do { if (c) { printf("  ok   " __VA_ARGS__); passes++; } else { printf("  FAIL " __VA_ARGS__); fails++; } printf("\n"); } while (0)

static int face(const VoxelVertex& v) { return v.nao & 7; }
static vec3 pos(const VoxelModel& m, const VoxelVertex& v) { return m.frame.toModel(vec3(v.x, v.y, v.z)); }
static vec3 rgbOf(u32 c) { return vec3(c & 255, (c >> 8) & 255, (c >> 16) & 255); }
static vec3 chroma(vec3 c) { const float s = c.x + c.y + c.z; return s > 1e-3f ? c / s : vec3(1.f / 3); }
static u32 quadCol(const VoxelModel& m, size_t q) {
  const VoxelVertex* v = &m.data.verts[q * 4];
  if (face(v[0]) == VOXEL_FACE_TEX && m.data.tex) {
    vec2 uv(0); for (int k = 0; k < 4; k++) uv += voxelUV(v[k].rgba);
    uv *= 0.25f;
    const u8* t = m.data.tex->at((int)std::floor(uv.x), (int)std::floor(uv.y));
    return voxRGBA(t[0], t[1], t[2]);
  }
  return v[0].rgba;
}
static vec3 quadNormal(const VoxelModel& m, size_t q) {
  const VoxelVertex* v = &m.data.verts[q * 4];
  const vec3 a = pos(m, v[0]), b = pos(m, v[1]), c = pos(m, v[2]), d = pos(m, v[3]);
  const vec3 n = glm::cross(b - a, c - a) + glm::cross(c - a, d - a);
  return glm::length(n) > 1e-9f ? glm::normalize(n) : vec3(0);
}
static vec3 quadMid(const VoxelModel& m, size_t q) { vec3 c(0); for (int k = 0; k < 4; k++) c += pos(m, m.data.verts[q * 4 + k]); return c * 0.25f; }
static float quadArea(const VoxelModel& m, size_t q) {
  const VoxelVertex* v = &m.data.verts[q * 4];
  const vec3 a = pos(m, v[0]), b = pos(m, v[1]), c = pos(m, v[2]), d = pos(m, v[3]);
  return 0.5f * glm::length(glm::cross(b - a, c - a) + glm::cross(c - a, d - a));
}
static bool build(const std::string& key, VoxelModel& m, int look) {
  setCharLook(look);
  const bool ok = buildItemModel(key, m);
  setCharLook(1);
  return ok;
}
static bool lowPoly(const VoxelModel& m) {
  if (m.data.verts.empty()) return false;
  for (auto& v : m.data.verts) if (face(v) < VOXEL_FACE_TEX) return false;
  return true;
}
static bool voxelOnly(const VoxelModel& m) {
  if (m.data.verts.empty()) return false;
  for (auto& v : m.data.verts) if (face(v) >= VOXEL_FACE_TEX) return false;
  return true;
}
static void extent(const VoxelModel& m, vec3& lo, vec3& hi) {
  lo = vec3(1e9f); hi = vec3(-1e9f);
  for (auto& v : m.data.verts) { const vec3 p = pos(m, v); lo = glm::min(lo, p); hi = glm::max(hi, p); }
}
static std::string family(const ItemDef& d) {
  auto it = d.props.find("consumableShape");
  if (it != d.props.end() && it->is_object() && it->contains("family")) return (*it)["family"].get<std::string>();
  return d.has("spawnEgg") ? "egg (made at load)" : "";   // (core/registry.cpp ensureSpawnEggs: not in items.json)
}

// every consumable the game has: its foods (and what's eaten or drunk), potions of every form, spawn eggs, the bottles
static std::vector<std::string> consumables() {
  std::vector<std::string> out;
  for (const ItemDef& d : reg().items) {
    if (!d.block.empty()) continue;
    const bool ours = d.has("food") || d.has("potion") || d.has("spawnEgg") || d.key == "glass_bottle" || d.key == "experience_bottle" || d.key == "chorus_fruit" ||
                      rxSearch(d.key, "_stew$|_soup$|_bottle$|^ale_mug$|^mead$");
    if (ours) out.push_back(d.key);
  }
  return out;
}

static void checkCoverage(const char* label) {
  printf("-- every food, potion, spawn egg, drink and stew is low-poly in look 1 (%s)\n", label);
  const std::vector<std::string> keys = consumables();
  std::map<std::string, int> fam; std::map<std::string, size_t> most;
  int potions = 0, eggs = 0, foods = 0, splash = 0, lingering = 0;
  for (auto& k : keys) { const ItemDef* d = reg().item(k); if (d->has("potion")) { potions++; if (startsWith(k, "splash_")) splash++; if (startsWith(k, "lingering_")) lingering++; } if (d->has("spawnEgg")) eggs++; if (d->has("food")) foods++; }
  CHECK(foods >= 85 && potions >= 150 && eggs >= 140 && splash >= 50 && lingering >= 50, "%zu of them: %d foods, %d potions (%d splash, %d lingering), %d spawn eggs", keys.size(), foods, potions, splash, lingering, eggs);
  int notOurs = 0, empty = 0, notLow = 0, over = 0, atlas = 0, glint = 0;
  std::vector<std::string> exceptions;
  for (auto& k : keys) {
    const ItemDef* d = reg().item(k);
    const bool space = d->has("spaceModel");   // (the other worlds' foods: the materials' own shapes, built in either look)
    if (!space && !lowPolyItemKey(k)) { if (notOurs++ < 6) printf("       (not a low-poly key: %s)\n", k.c_str()); continue; }
    VoxelModel m;
    if (!build(k, m, 1) || m.data.verts.empty()) { if (empty++ < 6) printf("       (built nothing: %s)\n", k.c_str()); continue; }
    if (!lowPoly(m)) { if (notLow++ < 6) printf("       (not low-poly: %s)\n", k.c_str()); exceptions.push_back(k); continue; }
    const size_t t = m.data.quads() * 2;
    if (t > LOWPOLY_ITEM_TRI_BUDGET) { if (over++ < 6) printf("       (%s: %zu triangles, over %zu)\n", k.c_str(), t, LOWPOLY_ITEM_TRI_BUDGET); }
    if (m.data.tex && (m.data.tex->w > 128 || m.data.tex->h > 128)) atlas++;
    if (std::fabs(m.data.glintScale - 1.f / 16) > 1e-4f) glint++;
    const std::string f = space ? "(space)" : family(*d);
    fam[f]++; most[f] = std::max(most[f], t);
  }
  CHECK(!notOurs, "every one is drawn by the low-poly look (%d not)", notOurs);
  CHECK(!empty, "every one builds (%d built nothing)", empty);
  CHECK(!notLow, "every one is all flat-lit planes, no voxel faces (%d not)", notLow);
  CHECK(!over, "every one within the item budget of %zu triangles (%d over)", LOWPOLY_ITEM_TRI_BUDGET, over);
  CHECK(!atlas, "every picture atlas fits the vertex's 128 texels (%d past)", atlas);
  CHECK(!glint, "the glint keeps its width on the finer grid (%d not 1/16)", glint);
  printf("       by family (items, most triangles):");
  int col = 0; for (auto& [f, n] : fam) printf("%s %s %d (%zu)", col++ % 5 ? "," : "\n        ", f.c_str(), n, most[f]);
  printf("\n       exceptions: %s\n", exceptions.empty() ? "none" : "");
  for (auto& e : exceptions) printf("         %s\n", e.c_str());
}

// texel for texel: each plane facing you shows the picture's pixel under it (its own, or where that is the outline the
// colour filled in over it)
static void checkPicture(const TileSet& ts, const char* label) {
  printf("-- painted from its own picture (%s)\n", label);
  for (const char* k : {"apple", "carrot", "cooked_beef", "bread", "cod", "cookie", "berries", "cow_spawn_egg", "boar_spawn_egg", "pumpkin_pie", "chicken", "banana"}) {
    const ItemDef* d = reg().item(k);
    if (!d) continue;
    VoxelModel m; build(k, m, 1);
    auto it = ts.index.find(d->icon);
    const SpriteInfo I = SpriteInfo::of(ts, it == ts.index.end() ? -1 : it->second);
    int tested = 0, same = 0;
    for (size_t q = 0; q < m.data.quads(); q++) {
      if (face(m.data.verts[q * 4]) != VOXEL_FACE_TEX) continue;
      const vec3 n = quadNormal(m, q), c = quadMid(m, q) / itemSize(k);
      if (n.z < 0.7f || std::fabs(c.x) > 0.48f || std::fabs(c.y) > 0.48f) continue;
      tested++;
      const vec3 got = rgbOf(quadCol(m, q));
      std::vector<vec3> wants{rgbOf(I.fillAt(c.x, c.y))};
      for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) if (const u32 r = I.rawAt(c.x + dx / (float)I.R, c.y + dy / (float)I.R)) wants.push_back(rgbOf(r));
      bool hit = false;
      for (const vec3& want : wants) for (float kb : {1.f, 1.06f, 1.12f}) if (glm::length(got - glm::min(want * kb, vec3(255))) < 8) hit = true;
      if (hit) same++;
    }
    CHECK(tested >= 3 && same >= tested * 0.7f, "%s: %d of %d planes facing you take the picture's pixel under them", k, same, tested);
  }
}

// shaped: round things about as deep as wide, slabs thinner than wide, every one more than a picture's thickness
static void checkShapes() {
  printf("-- shaped in three dimensions\n");
  for (const char* k : {"apple", "onion", "cow_spawn_egg", "potion_swift", "beetroot_soup", "ale_mug", "coconut"}) {
    VoxelModel m; build(k, m, 1); vec3 lo, hi; extent(m, lo, hi);
    const float w = hi.x - lo.x, dz = hi.z - lo.z;
    CHECK(dz > w * 0.6f, "%s is round: %.2f deep to %.2f wide", k, dz, w);
  }
  for (const char* k : {"cooked_beef", "cookie", "pizza", "porkchop", "pumpkin_pie"}) {
    VoxelModel m; build(k, m, 1); vec3 lo, hi; extent(m, lo, hi);
    const float w = std::max(hi.x - lo.x, hi.y - lo.y), dz = hi.z - lo.z;
    CHECK(dz > 0.05f && dz < w * 0.45f, "%s is a slab: %.2f thick to %.2f across", k, dz, w);
  }
  for (const char* k : {"carrot", "cod", "bread", "banana"}) {
    VoxelModel m; build(k, m, 1); vec3 lo, hi; extent(m, lo, hi);
    CHECK(hi.z - lo.z > 0.08f, "%s has body: %.2f deep", k, hi.z - lo.z);
  }
  for (const char* k : {"potion_swift", "splash_potion_swift", "beetroot_soup", "milk_bucket", "ale_mug"}) {
    VoxelModel m; build(k, m, 1);
    CHECK(m.stand, "%s stands on its foot", k);
  }
  // few big planes, not a picture pushed out in voxels: an apple is far fewer planes than its voxel model's faces
  VoxelModel lp, vx; build("apple", lp, 1); build("apple", vx, 0);
  CHECK(lp.data.quads() * 3 < vx.data.quads(), "an apple is %zu planes (its voxel model %zu faces)", lp.data.quads(), vx.data.quads());
}

// potions: clear glass round a liquid of the potion's own colour
static void checkPotions() {
  printf("-- potions: glass, liquid, cork\n");
  auto liquidOf = [](const VoxelModel& m, vec3& col, int& glassQ, int& liquidQ) {
    col = vec3(0); float w = 0; glassQ = liquidQ = 0;
    for (size_t q = 0; q < m.data.quads(); q++) {
      const VoxelVertex& v = m.data.verts[q * 4];
      if (face(v) != VOXEL_FACE_FLAT) continue;
      const u8 a = (u8)(v.rgba >> 24);
      if (a == VOXEL_GLASS) glassQ++;
      if (a == VOXEL_LIQUID || a == VOXEL_GLOW) { liquidQ++; const float ar = quadArea(m, q); col += rgbOf(v.rgba) * ar; w += ar; }
    }
    if (w > 0) col /= w;
  };
  int good = 0, tested = 0; std::string bad;
  for (const ItemDef& d : reg().items) {
    if (!d.has("potion")) continue;
    VoxelModel m; build(d.key, m, 1);
    vec3 col; int g, l; liquidOf(m, col, g, l);
    const std::string hex = d.props["potion"].value("col", std::string("#3a6ad8"));
    const u32 h = (u32)std::stoul(hex.substr(1), nullptr, 16);
    const vec3 want((h >> 16) & 255, (h >> 8) & 255, h & 255);
    tested++;
    const bool ok = g > 8 && l > 8 && (glm::length(chroma(col) - chroma(want)) < 0.09f || glm::length(col - want) < 70);
    if (ok) good++; else if (bad.size() < 200) bad += " " + d.key;
  }
  CHECK(tested >= 150 && good == tested, "every potion (%d of %d) is clear glass round a liquid of its own colour%s", good, tested, bad.c_str());
  {
    VoxelModel m; build("glass_bottle", m, 1); vec3 c; int g, l; liquidOf(m, c, g, l);
    CHECK(g > 8 && l == 0, "the glass bottle is empty glass (%d glass planes, %d liquid)", g, l);
  }
  {
    VoxelModel m; build("experience_bottle", m, 1); vec3 c; int g, l; liquidOf(m, c, g, l);
    CHECK(g > 8 && l > 8 && c.y > c.x && c.y > c.z, "the bottle o' enchanting holds its green (%.0f %.0f %.0f)", c.x, c.y, c.z);
  }
  {   // the cork: from the picture, on top
    VoxelModel m; build("potion_swift", m, 1); vec3 lo, hi; extent(m, lo, hi);
    float topTex = -1e9f; for (size_t q = 0; q < m.data.quads(); q++) if (face(m.data.verts[q * 4]) == VOXEL_FACE_TEX) topTex = std::max(topTex, quadMid(m, q).y);
    CHECK(topTex > hi.y - 0.12f, "a potion's cork, painted from its picture, tops it");
  }
  {   // the liquid is a liquid (it sloshes; an enchanted potion's glows: voxel.glsl)
    VoxelModel m; build("splash_potion_heal", m, 1); vec3 c; int g, l; liquidOf(m, c, g, l);
    VoxelModel n; build("lingering_potion_heal", n, 1); vec3 c2; int g2, l2; liquidOf(n, c2, g2, l2);
    CHECK(l > 8 && l2 > 8 && g > 8 && g2 > 8, "the splash and lingering ones too (%d, %d liquid planes)", l, l2);
  }
}

// a spawn egg keeps its picture's spots: its face shows the picture's two colours (its base and its spots)
static void checkEggs(const TileSet& ts) {
  printf("-- spawn eggs keep their spots\n");
  int good = 0, tested = 0; std::string bad;
  for (const ItemDef& d : reg().items) {
    if (!d.has("spawnEgg")) continue;
    VoxelModel m; build(d.key, m, 1);
    auto it = ts.index.find(d.icon);
    const SpriteInfo I = SpriteInfo::of(ts, it == ts.index.end() ? -1 : it->second);
    // the picture's two main colours (its body's, without the outline): how far apart; the model's front: the same spread
    std::vector<vec3> pc; for (const SpritePx& p : I.px) if (p.lum >= I.edge) pc.push_back(vec3(p.r, p.g, p.b));
    std::vector<vec3> mc; for (size_t q = 0; q < m.data.quads(); q++) if (quadNormal(m, q).z > 0.5f) mc.push_back(rgbOf(quadCol(m, q)));
    auto spread = [](const std::vector<vec3>& v) { float s = 0; for (size_t i = 0; i < v.size(); i++) for (size_t j = i + 1; j < v.size(); j++) s = std::max(s, glm::length(v[i] - v[j])); return s; };
    tested++;
    const float sp = spread(pc), sm = spread(mc);
    if (sm > sp * 0.5f && sm > 30) good++; else if (bad.size() < 200) bad += " " + d.key;
  }
  CHECK(tested >= 140 && good >= tested * 95 / 100, "%d of %d spawn eggs show their picture's colours on their face%s", good, tested, bad.c_str());
}

static void checkBites() {
  printf("-- a bite takes a piece out\n");
  for (const char* k : {"apple", "bread", "cooked_beef", "carrot"}) {
    VoxelModel a, b; build(k, a, 1); build(std::string("eat3:") + k, b, 1);
    vec3 la, ha, lb, hb; extent(a, la, ha); extent(b, lb, hb);
    // what's left in the bitten corner (top right): less
    auto corner = [](const VoxelModel& m, vec3 lo, vec3 hi) { float s = 0; for (size_t q = 0; q < m.data.quads(); q++) { const vec3 c = quadMid(m, q); if (c.x > (lo.x + hi.x) * 0.5f && c.y > (lo.y + hi.y) * 0.5f) s += quadArea(m, q); } return s; };
    int flesh = 0; for (size_t q = 0; q < b.data.quads(); q++) if (face(b.data.verts[q * 4]) == VOXEL_FACE_FLAT) flesh++;
    CHECK(lowPoly(b) && corner(b, la, ha) < corner(a, la, ha) * 0.9f && flesh > 0, "%s bitten three times: low-poly, less of its top right corner, its paler inside showing (%d planes)", k, flesh);
  }
}

static void checkVoxelLook() {
  printf("-- the voxel look is unchanged\n");
  for (const char* k : {"apple", "potion_swift", "cow_spawn_egg", "beetroot_soup", "cooked_beef", "glass_bottle"}) {
    VoxelModel m; build(k, m, 0);
    CHECK(voxelOnly(m) && std::fabs(m.data.glintScale - 1) < 1e-6f, "%s in the voxel look: a voxel model (%zu quads)", k, m.data.quads());
  }
}

static void table() {
  for (auto& k : consumables()) {
    VoxelModel m; build(k, m, 1);
    printf("%-34s %-8s %4zu tris (atlas %dx%d)\n", k.c_str(), family(*reg().item(k)).c_str(), m.data.quads() * 2, m.data.tex ? m.data.tex->w : 0, m.data.tex ? m.data.tex->h : 0);
  }
}

// each item's picture as the game has it (the pack's when it has one), for the contact sheets
static void dump(const TileSet& ts, const std::string& dir) {
  fs::create_directories(dir);
  int n = 0;
  for (auto& k : consumables()) {
    const ItemDef* d = reg().item(k);
    auto it = ts.index.find(d->icon);
    if (it == ts.index.end()) continue;
    const SpriteInfo I = SpriteInfo::of(ts, it->second);
    std::vector<u8> px((size_t)I.R * I.R * 4, 0);
    for (int j = 0; j < I.R; j++) for (int i = 0; i < I.R; i++) {
      const u32 c = I.raw[(size_t)j * I.R + i];
      u8* p = &px[((size_t)j * I.R + i) * 4];
      if (c) { p[0] = c & 255; p[1] = (c >> 8) & 255; p[2] = (c >> 16) & 255; p[3] = 255; }
    }
    if (savePng(fs::path(dir) / (k + ".png"), I.R, I.R, px.data())) n++;
  }
  printf("dumped %d pictures to %s\n", n, dir.c_str());
}

int main(int argc, char** argv) {
  std::string ud = (fs::temp_directory_path() / "dq-test-lowpoly-consumables").string(), dumpDir;
  bool tab = false; std::string probe;
  for (int i = 1; i < argc; i++) {
    if (std::string(argv[i]) == "--userdir" && i + 1 < argc) ud = argv[++i];
    else if (std::string(argv[i]) == "--dump" && i + 1 < argc) dumpDir = argv[++i];
    else if (std::string(argv[i]) == "--table") tab = true;
    else if (std::string(argv[i]) == "--probe" && i + 1 < argc) probe = argv[++i];
  }
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  static TileSet ts;
  if (!loadBuiltinTiles(ts)) { printf("FAIL the built-in tiles load\n"); return 1; }
  itemModelsReset(ts, nullptr);
  if (!probe.empty()) {   // every plane of one model: where, which way, its colour (for looking into one)
    applyResourcePack(ts, ""); itemModelsReset(ts, nullptr);
    VoxelModel m; build(probe, m, 1);
    for (size_t q = 0; q < m.data.quads(); q++) { const vec3 c = quadMid(m, q), n = quadNormal(m, q); const vec3 col = rgbOf(quadCol(m, q)); printf("%4zu %s at %6.3f %6.3f %6.3f  n %5.2f %5.2f %5.2f  col %3.0f %3.0f %3.0f  area %.4f\n", q, face(m.data.verts[q * 4]) == VOXEL_FACE_TEX ? "tex " : "flat", c.x, c.y, c.z, n.x, n.y, n.z, col.x, col.y, col.z, quadArea(m, q)); }
    return 0;
  }
  if (tab || !dumpDir.empty()) {
    applyResourcePack(ts, ""); itemModelsReset(ts, nullptr);
    if (!dumpDir.empty()) dump(ts, dumpDir);
    if (tab) table();
    return 0;
  }
  checkCoverage("our own tiles");
  checkPicture(ts, "our own tiles");
  applyResourcePack(ts, "");
  itemModelsReset(ts, nullptr);
  checkCoverage("the built-in pack");
  checkPicture(ts, "the built-in pack");
  checkShapes();
  checkPotions();
  checkEggs(ts);
  checkBites();
  checkVoxelLook();
  printf("%d passed, %d failed\n", passes, fails);
  return fails;
}
