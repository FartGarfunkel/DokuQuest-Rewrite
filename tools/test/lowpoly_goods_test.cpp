// tools/test/lowpoly_goods_test.cpp — headless checks for the materials and goods in the low-poly look
// (assets/item_lowpoly_goods*.cpp, data/items.json "lpGoods" from tools/port/items_lowpoly_goods.py): every item that isn't
// a block has a low-poly model in look 1 (a tool's, a weapon's, armour's, the space kit's, the goods', or the foods',
// potions', eggs' and drinks' of their own: only the honest exceptions listed here may be voxels); every goods item and
// music disc builds in flat-lit planes within its budget, painted from its own picture (our tiles and the built-in pack's),
// cut in planes where its shape bends (not a voxel extrusion); and the voxel look is the voxel models as they were.
// No GL. Run: ./build/test_lowpoly_goods [--userdir dir] [--list] [--sprites dir] [--table] (exit code = failures)
#include "assets/item_lowpoly.h"
#include "assets/item_lowpoly_armour.h"
#include "assets/item_build.h"
#include "assets/char_lowpoly.h"
#include "assets/tileset.h"
#include "core/registry.h"
#include "core/init.h"
#include "core/tool_parts.h"
#include "common/fs.h"
#include <set>
#include <map>
#include <array>
#include <cstdio>
#include <cmath>
#include <algorithm>
#include <cstring>

using namespace dq;
static int fails = 0, passes = 0;
#define CHECK(c, ...) do { if (c) { printf("  ok   " __VA_ARGS__); passes++; } else { printf("  FAIL " __VA_ARGS__); fails++; } printf("\n"); } while (0)

static TileSet g_ts;
static int face(const VoxelVertex& v) { return v.nao & 7; }
static vec3 pos(const VoxelModel& m, const VoxelVertex& v) { return m.frame.toModel(vec3(v.x, v.y, v.z)); }
static bool build(const std::string& key, VoxelModel& m, int look) {
  setCharLook(look);
  const bool ok = buildItemModel(lowPolyArmourItemKey(key), m);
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
static std::string family(const ItemDef* d) {
  if (!d || !d->props.contains("lpGoods") || !d->props["lpGoods"].is_object()) return "";
  return d->props["lpGoods"].value("f", std::string("relief"));
}
// the other half's (the foods, potions, eggs and drinks: tools/test of their own)
// (a "drink" that isn't a food or a potion is an old flag on fireworks, pearls, snowballs: goods)
static bool consumable(const ItemDef& d) {
  for (const char* p : {"food", "potion", "splash", "spawnEgg"}) if (d.has(p)) return true;
  const std::string& k = d.key;
  auto ends = [&](const char* e) { const size_t n = std::strlen(e); return k.size() >= n && k.compare(k.size() - n, n, e) == 0; };
  return ends("_bottle") || ends("_stew") || ends("_soup") || k.rfind("tipped_arrow", 0) == 0 || k == "glass_bottle" || k == "hex_flask" || k == "chorus_fruit";
}
// what draws an item that isn't a block in the low-poly look
static std::string route(const ItemDef& d) {
  if (lowPolyArmourItem(d.key)) return "armour";
  if (spaceItemKey(d.key)) return "space";
  if (goodsItemKey(d.key)) return "goods";
  if (lowPolyItemKey(d.key)) return "tool";
  if (consumable(d)) return "consumable";
  return "voxel";
}
// honest exceptions: still voxels in the low-poly look, and why
static const std::map<std::string, std::string>& exceptions() {
  static const std::map<std::string, std::string> E = {
    // the planet-life items: given the space kit's shapes on their own branch (planet-life)
    {"mithril_ingot", "planet-life's"}, {"cinderite_shard", "planet-life's"}, {"sulphur", "planet-life's"}, {"nebulite_shard", "planet-life's"}, {"gust_puff", "planet-life's"},
    // the mob heads are the creature's own head, a block's worth of its voxel model (a low-poly head needs the creature kit
    // to build a head on its own)
    {"skeleton_skull", "a creature's head"}, {"wither_skeleton_skull", "a creature's head"}, {"zombie_pigman_head", "a creature's head"},
    {"ghoul_head", "a creature's head"}, {"fuseling_head", "a creature's head"}, {"ender_dragon_head", "a creature's head"},
  };
  return E;
}
// a boat of hundreds of boxes: past an item's budget in planes, it keeps the voxel model of the very boxes the world draws
static const std::set<std::string>& bigShips() {
  static const std::set<std::string> S = {"sailboat"};   // (its hull alone is 309 turned boxes: 3,700 triangles at the least)
  return S;
}
static bool noPicture(const std::string& k) {   // (an item with no picture in these tiles: nothing to build in either look)
  const ItemDef* d = reg().item(k);
  if (!d || family(d) == "pottery" || family(d) == "vehicle") return false;
  if (d->icon.rfind("block:", 0) == 0) return false;
  return g_ts.index.find(d->icon) == g_ts.index.end() || SpriteInfo::of(g_ts, g_ts.index.at(d->icon)).empty();
}

static void checkCoverage() {
  printf("-- every item that isn't a block has a low-poly model in look 1\n");
  std::map<std::string, int> n; std::vector<std::string> voxel, discs;
  int nonBlock = 0;
  for (const ItemDef& d : reg().items) {
    if (!d.block.empty()) continue;
    nonBlock++;
    const std::string r = route(d);
    n[r]++;
    if (r == "voxel" && !exceptions().count(d.key)) voxel.push_back(d.key);
    if (d.key.rfind("music_disc_", 0) == 0) discs.push_back(d.key);
  }
  printf("       %d items aren't blocks: tools and weapons %d, armour %d, the space kit's %d, goods %d, the foods', potions', eggs' and drinks' %d, voxels %d (%zu of them the listed exceptions)\n",
         nonBlock, n["tool"], n["armour"], n["space"], n["goods"], n["consumable"], n["voxel"], exceptions().size());
  for (size_t i = 0; i < voxel.size() && i < 40; i++) printf("       (still voxels: %s)\n", voxel[i].c_str());
  CHECK(voxel.empty(), "no goods item is left a voxel model (%zu are)", voxel.size());
  CHECK(n["goods"] >= 450, "the goods are ours: %d items", n["goods"]);
  for (const std::string& k : bigShips()) printf("       exception: %s (its hull is 309 turned boxes, past any item budget in planes: the voxel model of the very boxes the world draws)\n", k.c_str());
  int discOk = 0; for (auto& k : discs) if (goodsItemKey(k)) discOk++;
  CHECK(discs.size() >= 12 && discOk == (int)discs.size(), "every music disc is ours (%d of %zu)", discOk, discs.size());
  for (auto& [k, why] : exceptions()) printf("       exception: %s (%s)\n", k.c_str(), why.c_str());
}

static std::vector<std::string> goods() { std::vector<std::string> v; for (const ItemDef& d : reg().items) if (d.block.empty() && goodsItemKey(d.key)) v.push_back(d.key); return v; }

static void checkBuilds(const char* label) {
  printf("-- every goods item builds low-poly in look 1, within its budget (%s)\n", label);
  int empty = 0, notLow = 0, over = 0, atlas = 0, glint = 0, noPic = 0;
  size_t most = 0; std::string mostKey;
  std::map<std::string, std::pair<int, size_t>> fam;   // family -> count, most triangles
  int skipped = 0;
  for (const std::string& k : goods()) {
    if (bigShips().count(k)) continue;
    if (noPicture(k)) { skipped++; continue; }
    VoxelModel m;
    if (!build(k, m, 1) || m.data.verts.empty()) { if (empty++ < 8) printf("       (empty: %s)\n", k.c_str()); continue; }
    if (!lowPoly(m)) { if (notLow++ < 8) printf("       (not low-poly: %s)\n", k.c_str()); continue; }
    const size_t t = m.data.quads() * 2;
    const size_t cap = family(reg().item(k)) == "vehicle" ? LOWPOLY_ITEM_TRI_MAX : LOWPOLY_ITEM_TRI_BUDGET;   // (a minecart, a carriage: the busiest)
    if (t > cap) { if (over++ < 8) printf("       (%s: %zu triangles, over %zu)\n", k.c_str(), t, cap); }
    if (t > most) { most = t; mostKey = k; }
    const std::string f = family(reg().item(k));
    fam[f].first++; fam[f].second = std::max(fam[f].second, t);
    if (m.data.tex && (m.data.tex->w > 128 || m.data.tex->h > 128)) atlas++;
    if (std::fabs(m.data.glintScale - 1.f / 16) > 1e-4f) glint++;
    if (f != "pottery" && !m.data.tex) { if (noPic++ < 5) printf("       (not painted from its picture: %s)\n", k.c_str()); }
  }
  if (skipped) printf("       (%d have no picture in these tiles: nothing in either look)\n", skipped);
  CHECK(!empty, "every one builds (%d empty)", empty);
  CHECK(!notLow, "every one is all flat-lit planes, no voxel faces (%d not)", notLow);
  CHECK(!over, "every one within %zu triangles, the vehicles %zu (%s: %zu at most)", LOWPOLY_ITEM_TRI_BUDGET, LOWPOLY_ITEM_TRI_MAX, mostKey.c_str(), most);
  CHECK(!atlas, "every picture atlas fits the vertex's 128 texels (%d past)", atlas);
  CHECK(!glint, "the glint keeps its width (%d not 1/16)", glint);
  CHECK(!noPic, "every one but the pottery is painted from its picture (%d not)", noPic);
  printf("       by family (items, most triangles):");
  int c = 0; for (auto& [f, v] : fam) printf("%s %s %d/%zu", c++ % 6 ? "," : "\n        ", f.c_str(), v.first, v.second);
  printf("\n");
}

// cut in planes: many plane directions, slanted surface (bevels, facets), not the six faces of voxels
static void checkPlanes() {
  printf("-- planes where the shape bends, not a voxel extrusion\n");
  int flat = 0, total = 0;
  for (const std::string& k : goods()) {
    VoxelModel m;
    if (!build(k, m, 1) || m.data.verts.empty()) continue;
    std::set<std::array<int, 3>> dirs; float slanted = 0, all = 0;
    for (size_t q = 0; q < m.data.quads(); q++) {
      const VoxelVertex* v = &m.data.verts[q * 4];
      const vec3 a = pos(m, v[0]), b = pos(m, v[1]), cc = pos(m, v[2]), d = pos(m, v[3]);
      vec3 n = glm::cross(b - a, cc - a) + glm::cross(cc - a, d - a);
      const float ar = 0.5f * glm::length(n);
      if (ar < 1e-9f) continue;
      n = glm::normalize(n);
      dirs.insert({(int)std::lround(n.x * 6), (int)std::lround(n.y * 6), (int)std::lround(n.z * 6)});
      all += ar; if (std::max({std::fabs(n.x), std::fabs(n.y), std::fabs(n.z)}) < 0.97f) slanted += ar;
    }
    total++;
    const std::string f = family(reg().item(k));
    // (a book, a minecart, a mold are boxes: their boards and boxes are their shapes, as in the world)
    const bool boxy = f == "book" || f == "vehicle" || f == "pottery" || f == "box";
    if (!boxy && (dirs.size() < 6 || slanted < all * 0.1f)) { if (flat++ < 8) printf("       (%s %s: %zu plane directions, %.0f%% slanted)\n", f.c_str(), k.c_str(), dirs.size(), all > 0 ? slanted / all * 100 : 0.f); }
  }
  CHECK(!flat && total > 0, "every one is cut in planes and bevels (%d of %d read as boxes)", flat, total);
}

// painted from its own picture, texel for texel: every texel its planes show is one of the picture's colours (the kit's
// bands brighten them by 1.06 or 1.12; the shading darkens them at draw time), not a flat colour or someone else's
static void checkPicture(const char* label) {
  printf("-- painted from its own picture (%s)\n", label);
  int off = 0, n = 0;
  for (const std::string& k : goods()) {
    const ItemDef* d = reg().item(k);
    const std::string f = family(d);
    if (f == "pottery" || f == "vehicle" || noPicture(k) || bigShips().count(k) || d->icon.rfind("block:", 0) == 0) continue;
    if (d->props["lpGoods"].contains("fill")) continue;   // (a bucket of water or lava: its fill is the water's own tile)
    const SpriteInfo I = SpriteInfo::of(g_ts, g_ts.index.at(d->icon));
    std::set<u32> pal;
    for (u32 c : I.raw) if (c) pal.insert(c & 0xFFFFFFu);
    VoxelModel m;
    if (!build(k, m, 1) || m.data.verts.empty() || !m.data.tex) continue;
    auto near = [&](const u8* t) {
      for (u32 c : pal) for (float b : {1.f, 1.06f, 1.12f}) {
        const int r = std::min(255, (int)std::lround((c & 255) * b)), g = std::min(255, (int)std::lround(((c >> 8) & 255) * b)), bl = std::min(255, (int)std::lround(((c >> 16) & 255) * b));
        if (std::abs(r - t[0]) <= 2 && std::abs(g - t[1]) <= 2 && std::abs(bl - t[2]) <= 2) return true;
      }
      return false;
    };
    float yes = 0, all = 0;
    for (size_t q = 0; q < m.data.quads(); q++) {
      const VoxelVertex* v = &m.data.verts[q * 4];
      if (face(v[0]) != VOXEL_FACE_TEX) continue;
      vec2 uv(0); for (int c = 0; c < 4; c++) uv += voxelUV(v[c].rgba);
      uv *= 0.25f;
      const vec3 a3 = pos(m, v[0]), b3 = pos(m, v[1]), c3 = pos(m, v[2]), d3 = pos(m, v[3]);
      const float ar = 0.5f * glm::length(glm::cross(b3 - a3, c3 - a3) + glm::cross(c3 - a3, d3 - a3));
      all += ar; if (near(m.data.tex->at((int)std::floor(uv.x), (int)std::floor(uv.y)))) yes += ar;
    }
    if (all <= 0) continue;
    n++;
    if (yes < all * 0.97f) { if (off++ < 8) printf("       (%s: %.0f%% of it in its picture's colours)\n", k.c_str(), yes / all * 100); }
  }
  CHECK(!off && n > 350, "%d models are painted in their own pictures' colours (%d not)", n, off);
}

// an ingot or a head of some makeup ("mc:<item>:<material>", a cast or forged one): the low-poly model, its metal recoloured
// to the material as the voxel model's is
static void checkCast() {
  printf("-- an ingot or a head of some makeup is the low-poly one in its material's colour\n");
  for (const char* k : {"mc:iron_ingot:bronze", "mc:iron_ingot:copper", "mc:metal_knife_head:gold", "mc:metal_sheet:silver"}) {
    VoxelModel m, plain;
    const std::string base = std::string(k).substr(3, std::string(k).find(':', 3) - 3), mat = std::string(k).substr(std::string(k).find(':', 3) + 1);
    if (!build(k, m, 1) || !lowPoly(m) || !lowPolyItemKey(k)) { CHECK(false, "%s is low-poly", k); continue; }
    build(base, plain, 1);
    auto mean = [](const VoxelModel& v) {
      vec3 c(0); float w = 0;
      for (size_t q = 0; q < v.data.quads(); q++) {
        const VoxelVertex* x = &v.data.verts[q * 4];
        if (face(x[0]) != VOXEL_FACE_TEX || !v.data.tex) continue;
        vec2 uv(0); for (int i = 0; i < 4; i++) uv += voxelUV(x[i].rgba);
        const u8* t = v.data.tex->at((int)std::floor(uv.x * 0.25f), (int)std::floor(uv.y * 0.25f));
        c += vec3(t[0], t[1], t[2]); w++;
      }
      return w > 0 ? c / w : c;
    };
    auto chroma = [](vec3 c) { const float s = c.x + c.y + c.z; return s > 1e-3f ? c / s : vec3(1.f / 3); };
    const vec3 want = chroma(materialPaint(mat).base * 255.f), got = chroma(mean(m)), was = chroma(mean(plain));
    CHECK(glm::length(got - want) < glm::length(was - want) && glm::length(got - want) < 0.08f, "%s: low-poly, in %s's colour (%.3f from it; the plain one %.3f)", k, mat.c_str(), glm::length(got - want), glm::length(was - want));
  }
}

// a filled mold ("mf:<mold>:<material>"): the low-poly mold with its metal poured in, nearly to the brim
static void checkFilledMold() {
  printf("-- a filled mold is the low-poly mold, its metal poured in\n");
  for (const char* k : {"mf:ceramic_axe_mold:copper", "mf:ceramic_ingot_mold:gold", "mf:ceramic_sword_mold:bronze"}) {
    VoxelModel m, empty;
    const std::string mold = std::string(k).substr(3, std::string(k).rfind(':') - 3);
    build(k, m, 1); build(mold, empty, 1);
    CHECK(lowPolyItemKey(k) && lowPoly(m) && m.data.quads() > empty.data.quads(), "%s: low-poly, the metal in it (%zu planes, %zu empty)", k, m.data.quads(), empty.data.quads());
  }
}

static void checkVoxelLook() {
  printf("-- the voxel look is unchanged\n");
  int changed = 0, n = 0;
  for (const std::string& k : goods()) {
    if (n++ % 7) continue;   // (a seventh of them: every family turns up)
    VoxelModel m; build(k, m, 0);
    if (!voxelOnly(m)) { if (changed++ < 5) printf("       (%s is not its voxel model in the voxel look)\n", k.c_str()); }
  }
  CHECK(!changed, "the goods are their voxel models in the voxel look (%d not)", changed);
}

static void listAll() {
  for (const ItemDef& d : reg().items) {
    if (!d.block.empty()) continue;
    printf("%s\t%s\t%s\t%s\t%s\n", d.key.c_str(), route(d).c_str(), d.icon.c_str(), model3dKind(d.key, &d).c_str(), modelKind(d.key, &d).c_str());
  }
}
static void dumpSprites(const std::string& dir) {
  fs::create_directories(dir);
  int n = 0;
  for (const ItemDef& d : reg().items) {
    if (!d.block.empty()) continue;
    auto it = g_ts.index.find(d.icon == "white_wool" ? "wool" : d.icon);
    const SpriteInfo I = SpriteInfo::of(g_ts, it == g_ts.index.end() ? -1 : it->second);
    if (I.empty()) continue;
    std::vector<u8> px((size_t)I.R * I.R * 4, 0);
    for (int k = 0; k < I.R * I.R; k++) { const u32 c = I.raw[(size_t)k]; if (!c) continue; px[(size_t)k * 4] = c & 255; px[(size_t)k * 4 + 1] = (c >> 8) & 255; px[(size_t)k * 4 + 2] = (c >> 16) & 255; px[(size_t)k * 4 + 3] = 255; }
    if (savePng(fs::path(dir) / (d.key + ".png"), I.R, I.R, px.data())) n++;
  }
  printf("%d sprites written to %s\n", n, dir.c_str());
}
static void table() {
  for (const std::string& k : goods()) {
    VoxelModel m; build(k, m, 1);
    printf("%-40s %-8s %4zu tris\n", k.c_str(), family(reg().item(k)).c_str(), m.data.quads() * 2);
  }
}

int main(int argc, char** argv) {
  std::string ud = (fs::temp_directory_path() / "dq-test-lowpoly-goods").string(), sprites;
  bool list = false, tab = false;
  for (int i = 1; i < argc; i++) {
    const std::string a = argv[i];
    if (a == "--userdir" && i + 1 < argc) ud = argv[++i];
    else if (a == "--sprites" && i + 1 < argc) sprites = argv[++i];
    else if (a == "--list") list = true;
    else if (a == "--table") tab = true;
  }
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  if (!loadBuiltinTiles(g_ts)) { printf("FAIL the built-in tiles load\n"); return 1; }
  setCharLook(1);
  if (list) { listAll(); return 0; }
  if (!sprites.empty() || tab) { applyResourcePack(g_ts, ""); itemModelsReset(g_ts, nullptr); if (tab) table(); else dumpSprites(sprites); return 0; }
  itemModelsReset(g_ts, nullptr);
  checkCoverage();
  checkBuilds("our own tiles");
  checkPicture("our own tiles");
  applyResourcePack(g_ts, "");
  itemModelsReset(g_ts, nullptr);
  checkBuilds("the built-in pack");
  checkPicture("the built-in pack");
  checkPlanes();
  checkCast();
  checkFilledMold();
  checkVoxelLook();
  printf("%d passed, %d failed\n", passes, fails);
  return fails;
}
