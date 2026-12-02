// tools/test/lowpoly_tools_test.cpp — headless checks for the tools and weapons in the low-poly look (assets/item_lowpoly.h):
// every tool and weapon kind builds a low-poly model in look 1 (flat-lit planes, no voxel faces) within its triangle
// budget; it is cut in planes and bevels, not a voxel extrusion; it is painted from its own picture texel for texel (our
// tiles and the built-in pack's: the pack's picture shows); a mixed tool's head sections take their materials' colours in
// the voxel model's order, its haft its haft item's colour, a set gem stands out from both faces (the charged crystal
// glowing); a flail's chain is loose; the glint keeps its width; and the voxel look is the voxel models as they were.
// No GL. Run: ./build/test_lowpoly_tools [--userdir dir] [--table] (exit code = failures)
#include "assets/item_lowpoly.h"
#include "assets/item_build.h"
#include "assets/char_lowpoly.h"
#include "assets/tileset.h"
#include "core/registry.h"
#include "core/init.h"
#include "core/tool_parts.h"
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
static size_t tris(const VoxelModel& m) { size_t n = m.data.quads(); for (auto& l : m.loose) (void)l; return n * 2; }
// a quad's colour at its middle: its texel, or its own colour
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
// chromaticity: the colour's direction (its shade taken out)
static vec3 chroma(vec3 c) { const float s = c.x + c.y + c.z; return s > 1e-3f ? c / s : vec3(1.f / 3); }
static vec3 along(float u, float v = 0) { const float r = 0.70710678f; return vec3(-0.44f + r * u - r * v, -0.44f + r * u + r * v, 0); }
static vec2 uvOf(vec3 p) { const float r = 0.70710678f; const vec3 d = p - along(0); return vec2((d.x + d.y) * r, (d.y - d.x) * r); }   // back to (u, v) on the diagonal

static TileSet g_ts;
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
  return !m.data.tex;
}

// the items the low-poly look draws (every tool and weapon kind), one of each kind first
static std::vector<std::string> ourItems() {
  std::vector<std::string> out;
  for (const ItemDef& d : reg().items) if (lowPolyItemKey(d.key) && !goodsItemKey(d.key)) out.push_back(d.key);   // (not the goods: test_lowpoly_goods)
  return out;
}
static const char* BUSY[] = {"mixed_mace", "bow_pulling_0", "bow_pulling_1", "bow_pulling_2", "bow_pq1", "bow_pq4", "bow_pq8", "fishing_rod", "fishing_rod_cast", "fishing_rod_tp"};
static bool busy(const std::string& k) { for (const char* b : BUSY) if (k == b) return true; return k.rfind("pt:mace", 0) == 0; }

static void checkEveryKind(const char* label) {
  printf("-- every tool and weapon builds low-poly in look 1 (%s)\n", label);
  std::vector<std::string> keys = ourItems();
  for (const char* k : {"bow_pulling_0", "bow_pulling_2", "bow_pq4", "fishing_rod_cast", "fishing_rod_tp"}) keys.push_back(k);
  std::map<std::string, std::string> kindOf;
  for (auto& k : keys) { const ItemDef* d = reg().item(k); kindOf[k] = d ? model3dKind(k, d) : std::string("state"); if (kindOf[k].empty()) kindOf[k] = k; }
  std::set<std::string> kinds; for (auto& [k, kd] : kindOf) kinds.insert(kd);
  CHECK(keys.size() >= 350, "%zu items are drawn in the low-poly look (%zu kinds)", keys.size(), kinds.size());
  for (const char* must : {"pickaxe", "axe", "shovel", "hoe", "sword", "dagger", "greatsword", "longsword", "spear", "javelin", "mace", "warhammer", "battleaxe",
                           "throwing_axe", "throwing_knife", "scythe", "saw", "chisel", "hammer", "club", "staff", "shears", "flint_and_steel", "hook", "bow", "fishing_rod"})
    CHECK(kinds.count(must), "kind %s is among them", must);
  int notLow = 0, overBudget = 0, empty = 0, atlasBig = 0, glint = 0; size_t most = 0, mostBusy = 0; std::string mostKey, mostBusyKey;
  std::map<std::string, size_t> perKind;
  for (auto& k : keys) {
    VoxelModel m;
    if (!build(k, m, 1) || m.data.verts.empty()) { if (empty++ < 5) printf("       (empty: %s)\n", k.c_str()); continue; }
    if (!lowPoly(m)) { if (notLow++ < 5) printf("       (not low-poly: %s)\n", k.c_str()); continue; }
    const size_t t = tris(m);
    const size_t cap = busy(k) ? LOWPOLY_ITEM_TRI_MAX : LOWPOLY_ITEM_TRI_BUDGET;
    if (t > cap) { if (overBudget++ < 8) printf("       (%s: %zu triangles, over %zu)\n", k.c_str(), t, cap); }
    if (busy(k)) { if (t > mostBusy) { mostBusy = t; mostBusyKey = k; } } else if (t > most) { most = t; mostKey = k; }
    perKind[kindOf[k]] = std::max(perKind[kindOf[k]], t);
    if (m.data.tex && (m.data.tex->w > 128 || m.data.tex->h > 128)) atlasBig++;
    if (std::fabs(m.data.glintScale - 1.f / 16) > 1e-4f) glint++;
  }
  CHECK(!empty, "every one builds (%d empty)", empty);
  CHECK(!notLow, "every one is all flat-lit planes, no voxel faces (%d not)", notLow);
  CHECK(!overBudget, "every one within its budget: %zu (%s: %zu triangles at most), the busy ones %zu (%s: %zu)", LOWPOLY_ITEM_TRI_BUDGET, mostKey.c_str(), most, LOWPOLY_ITEM_TRI_MAX, mostBusyKey.c_str(), mostBusy);
  CHECK(!atlasBig, "every picture atlas fits the vertex's 128 texels (%d past)", atlasBig);
  CHECK(!glint, "the glint keeps its width on the finer grid (%d not 1/16)", glint);
  printf("       triangles by kind (the most of any item of it):");
  int col = 0; for (auto& [kd, t] : perKind) printf("%s %s %zu", col++ % 6 ? "," : "\n        ", kd.c_str(), t);
  printf("\n");
}

// cut in planes and bevels: many plane directions, most of the surface slanted (not the six faces of voxels)
static void checkPlanes() {
  printf("-- planes and bevels, not a voxel extrusion\n");
  for (const char* k : {"iron_pickaxe", "iron_sword", "iron_axe", "iron_shovel", "iron_hoe", "mixed_spear", "mixed_mace", "bow", "fishing_rod", "apprentice_staff", "shears", "mixed_greatsword", "stone_hammer"}) {
    VoxelModel m;
    if (!build(k, m, 1) || m.data.verts.empty()) { CHECK(false, "%s builds", k); continue; }
    std::set<std::array<int, 3>> dirs; float slanted = 0, all = 0;
    for (size_t q = 0; q < m.data.quads(); q++) {
      const vec3 n = quadNormal(m, q); const float a = quadArea(m, q);
      if (glm::length(n) < 0.5f) continue;
      dirs.insert({(int)std::lround(n.x * 8), (int)std::lround(n.y * 8), (int)std::lround(n.z * 8)});
      const float mx = std::max({std::fabs(n.x), std::fabs(n.y), std::fabs(n.z)});
      all += a; if (mx < 0.97f) slanted += a;
    }
    CHECK(dirs.size() >= 16 && slanted > all * 0.25f, "%s: %zu plane directions, %.0f%% of its surface slanted (bevels, tapers)", k, dirs.size(), all > 0 ? slanted / all * 100 : 0.f);
  }
  // a sword's blade: thin at its edges, thickest down its middle, a fuller in it; an axe thinner at its edge than at its eye
  VoxelModel s; build("iron_sword", s, 1);
  float edgeZ = 0, midZ = 0, fullerZ = 1;
  for (auto& v : s.data.verts) {
    const vec3 p = pos(s, v); const vec2 uv = uvOf(p);
    if (uv.x < 0.36f || uv.x > 1.02f) continue;
    if (std::fabs(uv.y) > 0.07f) edgeZ = std::max(edgeZ, std::fabs(p.z));
    if (std::fabs(uv.y) > 0.03f && std::fabs(uv.y) < 0.06f) midZ = std::max(midZ, std::fabs(p.z));
    if (std::fabs(uv.y) < 0.004f && std::fabs(p.z) > 0.005f) fullerZ = std::min(fullerZ, std::fabs(p.z));
  }
  CHECK(edgeZ < 0.004f && midZ > 0.015f, "the sword's blade is bevelled to its edges (edge %.3f, flats %.3f thick)", edgeZ, midZ);
  CHECK(fullerZ < midZ - 0.004f, "a fuller runs down the blade (%.3f under the flats' %.3f)", fullerZ, midZ);
  VoxelModel a; build("iron_axe", a, 1);
  float eye = 0, edge = 0;
  for (auto& v : a.data.verts) {
    const vec2 uv = uvOf(pos(a, v));
    if (uv.y > 0.05f && uv.y < 0.12f && std::fabs(uv.x - 0.75f) < 0.08f) eye = std::max(eye, std::fabs(pos(a, v).z));
    if (uv.y > 0.37f) edge = std::max(edge, std::fabs(pos(a, v).z));
  }
  CHECK(edge < 0.006f && eye > 0.03f, "the axe is a wedge: %.3f thick by the eye, %.3f at its edge", eye, edge);
  // a pickaxe's arms taper to points
  VoxelModel p; build("iron_pickaxe", p, 1);
  float tipW = 1, midW = 0;
  for (auto& v : p.data.verts) {
    const vec3 q = pos(p, v); const vec2 uv = uvOf(q);
    if (std::fabs(uv.y) > 0.49f) tipW = std::min(tipW, uv.x);
    if (std::fabs(uv.y) < 0.02f && uv.x > 0.8f) midW = std::max(midW, std::fabs(q.z));
  }
  CHECK(midW > 0.04f, "the pick's head is thickest at its eye (%.3f)", midW);
}

// texel for texel from its own picture: each plane facing you shows the picture's (filled) pixel under it
static void checkPicture(const TileSet& ts, const char* label) {
  printf("-- painted from its own picture (%s)\n", label);
  for (const char* k : {"iron_pickaxe", "diamond_sword", "gold_axe", "iron_shovel", "wood_hoe", "mixed_spear", "apprentice_staff"}) {
    VoxelModel m; build(k, m, 1);
    const ItemDef* d = reg().item(k);
    auto it = ts.index.find(d->icon);
    const SpriteInfo I = SpriteInfo::of(ts, it == ts.index.end() ? -1 : it->second);
    int tested = 0, same = 0;
    for (size_t q = 0; q < m.data.quads(); q++) {
      if (face(m.data.verts[q * 4]) != VOXEL_FACE_TEX) continue;
      const vec3 n = quadNormal(m, q), c = quadMid(m, q);
      if (std::fabs(n.z) < 0.9f || std::fabs(c.x) > 0.48f || std::fabs(c.y) > 0.48f) continue;
      tested++;
      const vec3 got = rgbOf(quadCol(m, q)), want = rgbOf(I.fillAt(c.x, c.y));
      for (float kb : {1.f, 1.06f, 1.12f}) if (glm::length(got - glm::min(want * kb, vec3(255))) < 6) { same++; break; }
    }
    CHECK(tested >= 6 && same >= tested * 0.8f, "%s: %d of %d planes facing you take the picture's pixel under them", k, same, tested);
  }
  // each its own: an iron pickaxe and a golden one are coloured as their pictures are
  auto meanPic = [&](const char* k) {
    const ItemDef* d = reg().item(k); auto it = ts.index.find(d->icon);
    const SpriteInfo I = SpriteInfo::of(ts, it == ts.index.end() ? -1 : it->second);
    vec3 s(0); int n = 0; for (u32 c : I.raw) if (c) { s += rgbOf(c); n++; }
    return n ? s / (float)n : vec3(0);
  };
  auto meanModel = [&](const char* k) {
    VoxelModel m; build(k, m, 1); vec3 s(0); float w = 0;
    for (size_t q = 0; q < m.data.quads(); q++) { const float a = quadArea(m, q); s += rgbOf(quadCol(m, q)) * a; w += a; }
    return w > 0 ? s / w : vec3(0);
  };
  for (auto [a, b] : std::vector<std::pair<const char*, const char*>>{{"iron_pickaxe", "gold_pickaxe"}, {"diamond_sword", "wood_sword"}, {"iron_axe", "copper_axe"}}) {
    const vec3 ma = meanModel(a), mb = meanModel(b), pa = meanPic(a), pb = meanPic(b);
    CHECK(glm::length(chroma(ma) - chroma(pa)) < glm::length(chroma(ma) - chroma(pb)) && glm::length(chroma(mb) - chroma(pb)) < glm::length(chroma(mb) - chroma(pa)),
          "%s and %s each take their own picture's colours", a, b);
  }
}

// a mixed tool: the head's sections in their materials along it, the haft in its haft's colour, a gem on both faces
static void checkMixed() {
  printf("-- mixed tools (core/tool_parts.h \"pt\")\n");
  const char* mats[3] = {"diamond", "gold", "copper"};
  vec3 base[3]; for (int i = 0; i < 3; i++) base[i] = materialPaint(mats[i]).base;
  auto nearest = [&](vec3 c) { int b = 0; float bd = 1e9f; for (int i = 0; i < 3; i++) { const float d = glm::length(chroma(c) - chroma(base[i] * 255.f)); if (d < bd) { bd = d; b = i; } } return b; };
  {
    VoxelModel m; build("pt:pickaxe:diamond;gold;copper:stick:", m, 1);
    CHECK(lowPoly(m), "a mixed pickaxe is low-poly");
    int votes[3][3] = {};
    for (size_t q = 0; q < m.data.quads(); q++) {
      const vec2 uv = uvOf(quadMid(m, q));
      if (uv.x < 0.62f) continue;   // (the head: above the collar)
      const int sec = uv.y > 0.22f ? 0 : uv.y < -0.22f ? 2 : std::fabs(uv.y) < 0.08f && uv.x > 0.86f ? 1 : -1;   // its left arm, its right, its middle
      if (sec < 0) continue;
      votes[sec][nearest(rgbOf(quadCol(m, q)))]++;
    }
    for (int s = 0; s < 3; s++) {
      const int got = votes[s][s], tot = votes[s][0] + votes[s][1] + votes[s][2];
      CHECK(tot > 0 && got * 10 >= tot * 7, "the pickaxe's %s section is %s (%d of %d planes)", s == 0 ? "left" : s == 1 ? "middle" : "right", mats[s], got, tot);
    }
  }
  {   // a sword's first section is its tip
    VoxelModel m; build("pt:sword:diamond;copper:stick:", m, 1);
    int tipD = 0, tipN = 0, baseC = 0, baseN = 0;
    for (size_t q = 0; q < m.data.quads(); q++) {
      const vec2 uv = uvOf(quadMid(m, q));
      if (std::fabs(uv.y) > 0.1f) continue;
      const vec3 c = rgbOf(quadCol(m, q));
      const float dd = glm::length(chroma(c) - chroma(base[0] * 255.f)), dc = glm::length(chroma(c) - chroma(base[2] * 255.f));
      if (uv.x > 1.0f) { tipN++; if (dd < dc) tipD++; }
      if (uv.x > 0.36f && uv.x < 0.55f) { baseN++; if (dc < dd) baseC++; }
    }
    CHECK(tipN && baseN && tipD * 10 >= tipN * 7 && baseC * 10 >= baseN * 7, "a mixed sword: diamond at its tip (%d/%d), copper by its hilt (%d/%d)", tipD, tipN, baseC, baseN);
  }
  {   // the haft: a bone haft is bone, a stick's is wood
    const vec3 bone(0.91f, 0.89f, 0.8f), wood(122, 86, 48);
    for (const char* key : {"pt:pickaxe:iron;iron;iron:bone:", "pt:shovel:iron:bone:", "pt:axe:iron;iron;iron:bone:"}) {
      VoxelModel m; build(key, m, 1);
      int near = 0, n = 0;
      for (size_t q = 0; q < m.data.quads(); q++) {
        const vec2 uv = uvOf(quadMid(m, q));
        if (uv.x < 0.05f || uv.x > 0.55f || std::fabs(uv.y) > 0.07f) continue;
        n++; const vec3 c = rgbOf(quadCol(m, q));
        if (glm::length(chroma(c) - chroma(bone * 255.f)) < glm::length(chroma(c) - chroma(wood))) near++;
      }
      CHECK(n > 10 && near * 10 >= n * 8, "%s: its haft is bone (%d of %d planes)", key, near, n);
    }
    VoxelModel s; build("pt:pickaxe:iron;iron;iron:stick:", s, 1);
    int woodN = 0, n = 0;
    for (size_t q = 0; q < s.data.quads(); q++) {
      const vec2 uv = uvOf(quadMid(s, q));
      if (uv.x < 0.05f || uv.x > 0.55f || std::fabs(uv.y) > 0.07f) continue;
      n++; const vec3 c = rgbOf(quadCol(s, q)); if (c.x > c.z + 20) woodN++;
    }
    CHECK(n > 10 && woodN * 10 >= n * 7, "a stick haft stays wood (%d of %d planes)", woodN, n);
  }
  {   // a gem on both faces, a charged crystal glowing; a blade's at its ricasso
    const vec3 ruby(0.92f, 0.16f, 0.24f);
    for (const char* key : {"pt:=iron_pickaxe:::ruby", "pt:pickaxe:iron;gold;iron:stick:ruby", "pt:sword:iron;iron:stick:ruby", "pt:=iron_axe:::ruby", "pt:hammer:iron;iron;iron:stick:ruby", "pt:mace:iron;iron;iron:stick:ruby"}) {
      VoxelModel m; build(key, m, 1);
      int front = 0, back = 0; vec2 at(0); int na = 0;
      for (size_t q = 0; q < m.data.quads(); q++) {
        if (face(m.data.verts[q * 4]) != VOXEL_FACE_FLAT) continue;
        const vec3 c = rgbOf(m.data.verts[q * 4].rgba);
        if (glm::length(chroma(c) - chroma(ruby * 255.f)) > 0.06f) continue;
        const vec3 p = quadMid(m, q);
        if (p.z > 0) front++; else back++;
        if (std::fabs(p.z) > 1e-3f) { at += uvOf(p); na++; }
      }
      const bool sideways = std::string(key).find("hammer") != std::string::npos;   // (the upright hammer's stones are on its sides)
      CHECK(sideways ? front + back >= 20 : front >= 8 && back >= 8, "%s: a ruby stands out from both faces (%d, %d planes)", key, front, back);
      if (std::string(key) == "pt:sword:iron;iron:stick:ruby" && na) { at /= (float)na; CHECK(at.x > 0.3f && at.x < 0.5f && std::fabs(at.y) < 0.03f, "a sword's gem sits on the blade by its guard (u %.2f)", at.x); }
    }
    VoxelModel c; build("pt:=iron_sword:::charged_crystal", c, 1);
    int glow = 0; for (auto& v : c.data.verts) if (face(v) == VOXEL_FACE_FLAT && (v.rgba >> 24) == VOXEL_GLOW) glow++;
    CHECK(glow >= 16, "a charged crystal glows (%d glowing corners)", glow);
  }
  {   // a mixed tool of one metal still looks like its own tool; and differs from the plain iron one
    VoxelModel a, b; build("pt:pickaxe:gold;gold;gold:stick:", a, 1); build("iron_pickaxe", b, 1);
    CHECK(lowPoly(a) && a.data.quads() == b.data.quads(), "a mixed pickaxe has the iron pickaxe's shape (%zu, %zu planes)", a.data.quads(), b.data.quads());
    bool differ = a.data.tex && b.data.tex && a.data.tex->px != b.data.tex->px;
    CHECK(differ, "a golden mixed pickaxe is painted otherwise than the iron one");
  }
}

// a loose head ("iron_pickaxe_head"): low-poly, its tool's shape without the haft, smaller than the tool
static void checkHeads() {
  printf("-- loose heads: their tools' heads, no haft\n");
  for (const char* k : {"iron_pickaxe_head", "iron_axe_head", "iron_shovel_head", "iron_hoe_head", "iron_sword_head"}) {
    if (!reg().item(k)) continue;
    const std::string tool = std::string(k).substr(0, std::strlen(k) - 5);
    VoxelModel h, t; build(k, h, 1); build(tool, t, 1);
    CHECK(lowPolyItemKey(k) && !h.data.verts.empty() && !voxelOnly(h), "%s is low-poly", k);
    CHECK(!t.data.verts.empty() && h.data.quads() < t.data.quads(), "%s: fewer planes than the %s (%zu of %zu: no haft)", k, tool.c_str(), h.data.quads(), t.data.quads());
  }
}

static void checkLoose() {
  printf("-- a flail's chain swings loose\n");
  for (const char* k : {"mixed_mace", "pt:mace:iron;gold;iron:stick:"}) {
    VoxelModel m; build(k, m, 1);
    bool links = m.loose.size() == 5;
    for (auto& l : m.loose) links = links && !l.data.verts.empty() && glm::length(l.b - l.a) > 0.05f;
    CHECK(!m.haftData.verts.empty() && links, "%s: its haft and %zu loose pieces (four links and the ball)", k, m.loose.size());
    size_t parts = m.haftData.quads(); for (auto& l : m.loose) parts += l.data.quads();
    CHECK(parts == m.data.quads(), "%s: the pieces make the whole (%zu of %zu planes)", k, parts, m.data.quads());
  }
}

// the voxel look is as it was: voxel faces only, nothing of ours; everything that isn't a tool or weapon the same in both looks
static void checkVoxelLook() {
  printf("-- the voxel look is unchanged\n");
  for (const char* k : {"iron_pickaxe", "diamond_sword", "iron_axe", "bow", "bow_pulling_2", "fishing_rod", "mixed_mace", "pt:pickaxe:diamond;gold;copper:bone:ruby", "stone_hammer"}) {
    VoxelModel m; build(k, m, 0);
    CHECK(voxelOnly(m) && std::fabs(m.data.glintScale - 1) < 1e-6f, "%s in the voxel look: a voxel model (%zu quads)", k, m.data.quads());
  }
  for (const char* k : {"stone", "torch", "oak_log"}) {   // (the foods and potions, and the goods, have low-poly models of their own: lowpoly_consumables_test.cpp, test_lowpoly_goods)
    if (!reg().item(k)) continue;
    VoxelModel a, b; build(k, a, 0); build(k, b, 1);
    bool same = a.data.verts.size() == b.data.verts.size();
    for (size_t i = 0; same && i < a.data.verts.size(); i++) same = std::memcmp(&a.data.verts[i], &b.data.verts[i], sizeof(VoxelVertex)) == 0;
    CHECK(same && !lowPolyItemKey(k), "%s is the same in both looks (not a tool or weapon)", k);
  }
}

static void table() {
  for (auto& k : ourItems()) {
    VoxelModel m; build(k, m, 1); VoxelModel v; build(k, v, 0);
    printf("%-36s %-16s low-poly %4zu tris (atlas %dx%d)   voxel %5zu tris\n", k.c_str(), model3dKind(k, reg().item(k)).c_str(), tris(m), m.data.tex ? m.data.tex->w : 0, m.data.tex ? m.data.tex->h : 0, v.data.quads() * 2);
  }
}

int main(int argc, char** argv) {
  std::string ud = (fs::temp_directory_path() / "dq-test-lowpoly-tools").string();
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) ud = argv[++i];
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  if (!loadBuiltinTiles(g_ts)) { printf("FAIL the built-in tiles load\n"); return 1; }
  itemModelsReset(g_ts, nullptr);
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--table") { applyResourcePack(g_ts, ""); itemModelsReset(g_ts, nullptr); table(); return 0; }
  checkEveryKind("our own tiles");
  checkPicture(g_ts, "our own tiles");
  applyResourcePack(g_ts, "");
  itemModelsReset(g_ts, nullptr);
  checkEveryKind("the built-in pack");
  checkPicture(g_ts, "the built-in pack");
  checkPlanes();
  checkMixed();
  checkHeads();
  checkLoose();
  checkVoxelLook();
  printf("%d passed, %d failed\n", passes, fails);
  return fails;
}
