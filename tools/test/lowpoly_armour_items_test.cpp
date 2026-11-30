// tools/test/lowpoly_armour_items_test.cpp — headless checks for armour, shields and mount armour as items in the low-poly
// look (assets/item_lowpoly_armour.h): every piece of every material (and every material's mixed pieces) builds a model of
// its own in planes within its budget; a hollow shell with its inside showing, not a solid voxel extrusion; standing
// the right way round; painted as the worn piece is (the same armour picture, so dye, trims and mixed pieces show); the
// shield keeps the voxel shield's face and straps (the arm channel inside them) with a rim, planks and a boss; horse and
// wolf armour; stacks carry their dye and trim; the voxel look keeps its keys and its models.
// No GL. Run: ./build/test_lowpoly_armour_items [--userdir dir] (exit code = failures)
#include "assets/item_lowpoly_armour.h"
#include "assets/char_lowpoly.h"
#include "assets/skin.h"
#include "assets/shield3d.h"
#include "assets/tileset.h"
#include "core/registry.h"
#include "core/init.h"
#include "core/tool_parts.h"
#include <cstdio>
#include <cmath>
#include <cstring>
#include <set>
#include <map>
#include <algorithm>

using namespace dq;
static int fails = 0, passes = 0;
#define CHECK(c, ...) do { if (c) { printf("  ok   " __VA_ARGS__); passes++; } else { printf("  FAIL " __VA_ARGS__); fails++; } printf("\n"); } while (0)

static const char* SFX[4] = {"_helmet", "_chestplate", "_leggings", "_boots"};
static const char* PIECE[4] = {"helmet", "chestplate", "leggings", "boots"};

static vec3 vpos(const VoxelModel& m, const VoxelVertex& v) { return m.frame.toModel(vec3(v.x, v.y, v.z)); }
static bool planes(const VoxelModel& m) { for (auto& v : m.data.verts) if ((v.nao & 7) < 6) return false; return !m.data.verts.empty(); }
static size_t tris(const VoxelModel& m) { return m.data.quads() * 2; }
// the colour a quad is drawn in at its middle (its texel of the picture, or its own colour)
static u32 quadColour(const VoxelModel& m, size_t q) {
  const VoxelVertex* v = m.data.verts.data() + q * 4;
  if ((v[0].nao & 7) != VOXEL_FACE_TEX || !m.data.tex) return v[0].rgba & 0xFFFFFFu;
  vec2 uv(0); for (int k = 0; k < 4; k++) uv += voxelUV(v[k].rgba) * 0.25f;
  const u8* p = m.data.tex->at((int)std::floor(uv.x), (int)std::floor(uv.y));
  return p[3] < 128 ? 0 : voxRGBA(p[0], p[1], p[2]) & 0xFFFFFFu;
}
// every colour a textured quad shows (its picture sampled across it), or its own colour
static void quadColours(const VoxelModel& m, size_t q, std::set<u32>& out) {
  const VoxelVertex* v = m.data.verts.data() + q * 4;
  if ((v[0].nao & 7) != VOXEL_FACE_TEX || !m.data.tex) { out.insert(v[0].rgba & 0xFFFFFFu); return; }
  const vec2 a = voxelUV(v[0].rgba), b = voxelUV(v[1].rgba), c = voxelUV(v[2].rgba), d = voxelUV(v[3].rgba);
  for (int j = 0; j < 6; j++) for (int i = 0; i < 6; i++) {
    const float u = (i + 0.5f) / 6, w = (j + 0.5f) / 6;
    const vec2 t = glm::mix(glm::mix(a, b, u), glm::mix(d, c, u), w);
    const u8* p = m.data.tex->at((int)std::floor(t.x), (int)std::floor(t.y));
    if (p[3] >= 128) out.insert(voxRGBA(p[0], p[1], p[2]) & 0xFFFFFFu);
  }
}
static vec3 quadNormal(const VoxelModel& m, size_t q) {
  const VoxelVertex* v = m.data.verts.data() + q * 4;
  const vec3 a = vpos(m, v[0]), b = vpos(m, v[1]), c = vpos(m, v[2]), d = vpos(m, v[3]);
  const vec3 n = glm::cross(b - a, c - a) + glm::cross(c - a, d - a);
  return glm::length(n) < 1e-9f ? vec3(0) : glm::normalize(n);
}
static void bounds(const VoxelModel& m, vec3& lo, vec3& hi) {
  lo = vec3(1e9f); hi = vec3(-1e9f);
  for (auto& v : m.data.verts) { const vec3 p = vpos(m, v); lo = glm::min(lo, p); hi = glm::max(hi, p); }
}
static u64 meshHash(const VoxelModel& m) {
  u64 h = 1469598103934665603ull;
  auto mix = [&](const void* p, size_t n) { const u8* b = (const u8*)p; for (size_t i = 0; i < n; i++) { h ^= b[i]; h *= 1099511628211ull; } };
  for (auto& v : m.data.verts) mix(&v, sizeof v);
  mix(&m.frame.origin, sizeof m.frame.origin); mix(&m.frame.voxel, sizeof m.frame.voxel);
  return h;
}
// a ray against the model's quads: the nearest hit (t), the quad, whether it faces the ray's start
struct Hit { float t = 1e9f; size_t q = 0; bool front = false; };
static bool rayTri(vec3 o, vec3 d, vec3 a, vec3 b, vec3 c, float& t) {
  const vec3 e1 = b - a, e2 = c - a, p = glm::cross(d, e2);
  const float det = glm::dot(e1, p);
  if (std::fabs(det) < 1e-12f) return false;
  const vec3 s = o - a; const float u = glm::dot(s, p) / det; if (u < 0 || u > 1) return false;
  const vec3 qv = glm::cross(s, e1); const float v = glm::dot(d, qv) / det; if (v < 0 || u + v > 1) return false;
  t = glm::dot(e2, qv) / det; return t > 1e-5f;
}
static std::vector<Hit> rayAll(const VoxelModel& m, vec3 o, vec3 d) {
  std::vector<Hit> out;
  for (size_t q = 0; q < m.data.quads(); q++) {
    const VoxelVertex* v = m.data.verts.data() + q * 4;
    const vec3 a = vpos(m, v[0]), b = vpos(m, v[1]), c = vpos(m, v[2]), e = vpos(m, v[3]);
    float t;
    if (quadColour(m, q) == 0 && (v[0].nao & 7) == VOXEL_FACE_TEX) continue;   // (a clear texel: drawn as nothing)
    if (rayTri(o, d, a, b, c, t) || rayTri(o, d, a, c, e, t)) { Hit h; h.t = t; h.q = q; h.front = glm::dot(quadNormal(m, q), d) < 0; out.push_back(h); }
  }
  std::sort(out.begin(), out.end(), [](const Hit& x, const Hit& y) { return x.t < y.t; });
  return out;
}
static bool build(const std::string& key, VoxelModel& m) { return buildItemModel(key, m) && !m.data.verts.empty(); }

// ------------------------------------------------------------------ every piece, every material
static void checkPieces() {
  printf("armour pieces as items, low-poly\n");
  setCharLook(1);
  std::vector<std::pair<std::string, int>> keys;   // (item key, slot)
  for (const ItemDef& d : reg().items) for (int s = 0; s < 4; s++) {
    const std::string& k = d.key; const size_t n = strlen(SFX[s]);
    if (k.size() > n && k.compare(k.size() - n, n, SFX[s]) == 0) keys.push_back({k, s});
  }
  // every material's own mixed piece (those with no set of their own too: tin, quartz, amethyst...), and a mix of two
  int mixedMats = 0;
  for (const ToolMaterial& tm : toolMaterials()) for (int s = 0; s < 4; s++) {
    const ArmorPattern* P = armorPattern(PIECE[s]); if (!P) continue;
    ItemStack st; if (!makePartArmor(PIECE[s], std::vector<std::string>(P->cells.size(), tm.key), st)) continue;
    keys.push_back({partToolModelKey(st), s}); if (s == 0) mixedMats++;
  }
  { const ArmorPattern* P = armorPattern("chestplate"); std::vector<std::string> m; for (size_t i = 0; i < P->cells.size(); i++) m.push_back(i & 1 ? "iron" : "gold");
    ItemStack st; if (makePartArmor("chestplate", m, st)) keys.push_back({partToolModelKey(st), 1}); }
  int claimed = 0, keyed = 0, built = 0, inPlanes = 0, inBudget = 0, painted = 0, textured = 0, sized = 0;
  size_t worst[4] = {0, 0, 0, 0}; std::string worstKey[4];
  for (auto& [k, s] : keys) {
    claimed += lowPolyArmourItem(k);
    keyed += lowPolyArmourItemKey(k) == "lpa:" + k;
    VoxelModel m;
    if (!build("lpa:" + k, m)) { printf("    %s: nothing built\n", k.c_str()); continue; }
    built++;
    inPlanes += planes(m);
    inBudget += tris(m) <= LOWPOLY_ARMOUR_ITEM_TRI_BUDGET;
    if (tris(m) > worst[s]) { worst[s] = tris(m); worstKey[s] = k; }
    std::set<u32> cols; bool tex = false;
    for (size_t q = 0; q < m.data.quads(); q++) { if (u32 c = quadColour(m, q)) cols.insert(c); tex = tex || (m.data.verts[q * 4].nao & 7) == VOXEL_FACE_TEX; }
    painted += cols.size() >= 3; textured += tex && m.data.tex;
    vec3 lo, hi; bounds(m, lo, hi);
    const vec3 ext = hi - lo;
    const bool okSize = std::max(ext.x, ext.y) > 0.5f && std::max(ext.x, ext.y) < 1.0f && glm::length((lo + hi) * 0.5f) < 0.15f && m.depth > 0.05f && m.kind == VoxelModel::Flat;
    sized += okSize;
    if (!okSize) printf("    %s: extent %.2f %.2f %.2f, centre %.2f %.2f %.2f, depth %.2f\n", k.c_str(), ext.x, ext.y, ext.z, (lo.x + hi.x) / 2, (lo.y + hi.y) / 2, (lo.z + hi.z) / 2, m.depth);
  }
  const int N = (int)keys.size();
  CHECK(N >= 200 && mixedMats >= 30, "%d pieces to make: every armour item and every material's mixed pieces (%d materials)", N, mixedMats);
  CHECK(claimed == N && keyed == N, "each gets a low-poly model of its own in the low-poly look (%d claimed, %d keyed)", claimed, keyed);
  CHECK(built == N && inPlanes == N, "all built (%d), all in planes, none of them voxels (%d)", built, inPlanes);
  CHECK(textured == N && painted == N, "painted from their armour pictures (%d textured, %d in three colours or more)", textured, painted);
  CHECK(inBudget == N, "each within %zu triangles (helmet %zu %s, chestplate %zu %s, leggings %zu %s, boots %zu %s)", LOWPOLY_ARMOUR_ITEM_TRI_BUDGET,
        worst[0], worstKey[0].c_str(), worst[1], worstKey[1].c_str(), worst[2], worstKey[2].c_str(), worst[3], worstKey[3].c_str());
  CHECK(sized == N, "each an item's size, in the middle of its frame (%d of %d)", sized, N);
}

// ------------------------------------------------------------------ hollow shells, standing the right way round
static void checkShells() {
  printf("hollow shells\n");
  setCharLook(1);
  for (int s = 0; s < 4; s++) {
    const std::string key = std::string("iron") + SFX[s];
    VoxelModel m, vox;
    if (!build("lpa:" + key, m) || !build(key, vox)) { CHECK(false, "%s builds in both looks", key.c_str()); continue; }
    // from inside the piece, out through its walls: each ray meets the piece's inside first (a plane facing in, darker),
    // then close behind it its outside. A solid voxel model, from the same place, is met from within its solid
    auto through = [&](const VoxelModel& M, vec3 o, int& inner, int& thin, int& rays) {
      // (a chestplate: out through its front and back; across, the shoulder guards stand in its sides as they do worn)
      const vec3 round[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}, {0.7f, 0, 0.7f}, {-0.7f, 0, -0.7f}};
      const vec3 frontBack[6] = {{0, 0, 1}, {0, 0, -1}, {0.5f, 0, 1}, {-0.5f, 0, 1}, {0.5f, 0, -1}, {-0.5f, 0, -1}};
      const vec3* dirs = s == 1 ? frontBack : round;
      vec3 lo, hi; bounds(M, lo, hi); const float ext = std::max({hi.x - lo.x, hi.y - lo.y, hi.z - lo.z});
      for (int di = 0; di < 6; di++) {
        const vec3 d = dirs[di];
        const auto H = rayAll(M, o, glm::normalize(d));
        if (H.empty()) continue;
        rays++;
        if (!H[0].front) continue;
        const u8 shade = (M.data.verts[H[0].q * 4].nao >> 3) & 3;
        if ((M.data.verts[H[0].q * 4].nao & 7) < 6 || shade > 1) continue;
        inner++;
        for (size_t i = 1; i < H.size(); i++) if (!H[i].front) { thin += H[i].t - H[0].t < 0.16f * ext; break; }
      }
    };
    // (inside: the middle of a part the piece goes round: the head, the chest, a thigh, a foot)
    vec3 lo, hi; bounds(m, lo, hi);
    const vec3 mid = (lo + hi) * 0.5f, e = hi - lo;
    const vec3 in[4] = {mid + vec3(0, -0.05f * e.y, 0), mid + vec3(0, 0.1f * e.y, 0), vec3(lo.x + 0.27f * e.x, lo.y + 0.3f * e.y, mid.z), vec3(lo.x + 0.25f * e.x, lo.y + 0.45f * e.y, mid.z)};
    int inner = 0, thin = 0, rays = 0; through(m, in[s], inner, thin, rays);
    int vi = 0, vt = 0, vr = 0; through(vox, in[s], vi, vt, vr);
    CHECK(rays >= 4 && inner == rays && thin == rays && vi < vr, "%s: from inside, %d of %d ways out meet its inside, then its outside close behind (%d); the voxel one: %d of %d",
          key.c_str(), inner, rays, thin, vi, vr);
    // its inside is darker than its outside
    int dark = 0, lit = 0;
    for (size_t q = 0; q < m.data.quads(); q++) { const u8 sh = (m.data.verts[q * 4].nao >> 3) & 3; (sh <= 1 ? dark : lit)++; }
    CHECK(dark > 30 && lit > dark / 2, "%s: an inside (%d planes, darker) and an outside (%d)", key.c_str(), dark, lit);
  }
  // the right way round: its front toward +z (the face of an icon): boots' toes forward, a chestplate's neck open on top
  VoxelModel bt, ch;
  if (build("lpa:iron_boots", bt) && build("lpa:iron_chestplate", ch)) {
    vec3 lo, hi; bounds(bt, lo, hi);
    // (the toe stands further out in front of the shaft than the heel behind it)
    float toe = -1e9f, heel = 1e9f, shaft = 0; int ns = 0;
    for (auto& v : bt.data.verts) { const vec3 p = vpos(bt, v); if (p.y < lo.y + 0.05f) { toe = std::max(toe, p.z); heel = std::min(heel, p.z); } if (p.y > hi.y - 0.05f) { shaft += p.z; ns++; } }
    shaft /= std::max(1, ns);
    CHECK(ns && toe - shaft > shaft - heel + 0.03f, "boots stand toes forward (the toe %.2f in front of the shaft at %.2f, the heel %.2f behind)", toe - shaft, shaft, shaft - heel);
    bounds(ch, lo, hi);
    const auto H = rayAll(ch, vec3((lo.x + hi.x) * 0.5f, hi.y + 0.2f, (lo.z + hi.z) * 0.5f), vec3(0, -1, 0));
    // (looking down into the neck: its inside, or straight through and out at the waist; not the top of a closed box)
    const auto P = rayAll(ch, vec3((lo.x + hi.x) * 0.5f, hi.y + 0.2f, (lo.z + hi.z) * 0.5f + 0.02f), vec3(0, -1, 0));
    CHECK(H.empty() || (H[0].front && ((ch.data.verts[H[0].q * 4].nao >> 3) & 3) <= 1) || P.empty(), "a chestplate's neck is open: looking down into it, its inside or out through the bottom");
    int fwd = 0, back = 0; for (size_t q = 0; q < ch.data.quads(); q++) { const vec3 n = quadNormal(ch, q); if (((ch.data.verts[q * 4].nao >> 3) & 3) > 1) { fwd += n.z > 0.5f; back += n.z < -0.5f; } }
    CHECK(fwd > 10 && back > 10, "a chestplate's front and back in planes (%d forward, %d back)", fwd, back);
    float armX = 0; for (auto& v : ch.data.verts) armX = std::max(armX, std::fabs(vpos(ch, v).x));
    CHECK(hi.y - lo.y < (hi.x - lo.x) * 0.95f, "a chestplate is wider than it is tall: its shoulder guards, not its sleeves (%.2f x %.2f)", hi.x - lo.x, hi.y - lo.y);
  } else CHECK(false, "iron boots and chestplate build");
}

// ------------------------------------------------------------------ painted as the worn piece
static void checkPaint(const TileSet& ts) {
  printf("painted as worn: dye, trims, mixed pieces\n");
  setCharLook(1);
  // the item's picture is the worn piece's: every texel the worn piece shows is the same (but a chestplate's neck
  // opening), and only a few the worn one leaves clear are filled (the cracks between its plates)
  auto sameAsWorn = [&](const std::string& itemKey, const std::string& dyeTrim, int slot, int& filled) {
    VoxelModel m; LowPolyArmour W; filled = 0;
    if (!build("lpa:" + itemKey + (dyeTrim.empty() ? "" : "#" + dyeTrim), m) || !m.data.tex) return std::make_pair(0, 1);
    lowPolyArmour(itemKey, dyeTrim, slot, false, ARMOR_LOWPOLY, ts, W);
    if (W.tex->w != m.data.tex->w || W.tex->h != m.data.tex->h) return std::make_pair(0, 1);
    int same = 0, n = 0;
    for (int y = 0; y < W.tex->h; y++) for (int x = 0; x < W.tex->w; x++) {
      const u8* a = m.data.tex->at(x, y); const u8* b = W.tex->at(x, y);
      if (b[3] < 128) { filled += a[3] >= 128; continue; }
      // (a leggings' hem left out on its own: the legs' sides, their lower two thirds: item_lowpoly_armour.cpp trimHem)
      auto hem = [&] {
        if (slot != 2) return false;
        for (int leg : {4, 5}) {
          const SkinPartDef& d = skinParts(false)[leg];
          const auto R = skinRects(d.uv.x, d.uv.y, d.sz.x, d.sz.y, d.sz.z);
          for (int f : {0, 1, 4, 5}) if (x >= R[f].x * ARMOUR_K && x < (R[f].x + R[f].w) * ARMOUR_K && y >= (R[f].y + d.sz.y / 3) * ARMOUR_K && y < (R[f].y + R[f].h) * ARMOUR_K) return true;
        }
        return false;
      };
      n++; same += (a[3] >= 128 && a[0] == b[0] && a[1] == b[1] && a[2] == b[2]) || (slot == 1 && a[3] < 128 && y >= 16 * ARMOUR_K && y < 20 * ARMOUR_K && x >= 20 * ARMOUR_K && x < 28 * ARMOUR_K)
              || (a[3] < 128 && hem());
    }
    return std::make_pair(same, n);
  };
  for (auto [k, d, s] : {std::tuple<const char*, const char*, int>{"iron_helmet", "", 0}, {"leather_chestplate", "CC2020", 1}, {"iron_chestplate", "|trim:coast:gold", 1},
                         {"pa:chestplate:gold;iron;gold;iron;gold;iron;gold;iron", "", 1}, {"diamond_leggings", "", 2}, {"gold_boots", "|trim:coast:iron", 3}}) {
    int filled = 0;
    auto [same, n] = sameAsWorn(k, d, s, filled);
    CHECK(n > 100 && same == n && filled * 20 < n, "%s%s%s: painted with the worn piece's picture (%d of %d texels; %d cracks filled)", k, *d ? " " : "", d, same, n, filled);
  }
  auto colours = [](const VoxelModel& m) { std::vector<u32> c; for (size_t q = 0; q < m.data.quads(); q++) if (u32 x = quadColour(m, q)) c.push_back(x); return c; };
  VoxelModel red, plain, trim, iron, mixed;
  build("lpa:leather_chestplate#CC2020", red); build("lpa:leather_chestplate", plain);
  build("lpa:iron_chestplate#|trim:coast:gold", trim); build("lpa:iron_chestplate", iron);
  build("lpa:pa:chestplate:gold;iron;gold;iron;gold;iron;gold;iron", mixed);
  int reddish = 0, n = 0; for (u32 c : colours(red)) { n++; reddish += (c & 255) > ((c >> 8) & 255) + 40; }
  int plainRed = 0, pn = 0; for (u32 c : colours(plain)) { pn++; plainRed += (c & 255) > ((c >> 8) & 255) + 40; }
  CHECK(n && reddish * 2 > n && plainRed * 4 < pn, "dyed leather is its dye (%d of %d planes red; undyed %d of %d)", reddish, n, plainRed, pn);
  std::set<u32> ts2, is; for (size_t q = 0; q < trim.data.quads(); q++) quadColours(trim, q, ts2); for (size_t q = 0; q < iron.data.quads(); q++) quadColours(iron, q, is);
  int fresh = 0; for (u32 c : ts2) fresh += !is.count(c);
  CHECK(fresh >= 3, "a trim shows on it (%d colours the plain one hasn't)", fresh);
  int gold = 0, grey = 0; for (u32 c : colours(mixed)) { const int r = c & 255, g = (c >> 8) & 255, b = (c >> 16) & 255; if (r > b + 50 && g > b + 25) gold++; else if (std::abs(r - b) < 25) grey++; }
  CHECK(gold > 20 && grey > 20, "a mixed piece shows both its metals (%d gold planes, %d iron)", gold, grey);
  // stacks carry their dye and trim into the key (the voxel look: nothing to add)
  ItemStack dy("leather_chestplate", 1); dy.tag = json{{"col", "#CC2020"}};
  ItemStack tr("iron_helmet", 1); tr.tag = json{{"trim", {{"p", "coast"}, {"m", "gold"}}}};
  ItemStack mx; { const ArmorPattern* P = armorPattern("boots"); makePartArmor("boots", std::vector<std::string>(P->cells.size(), "bronze"), mx); mx.tag["trim"] = json{{"p", "coast"}, {"m", "gold"}}; }
  const std::string kd = lowPolyArmourStackKey(dy), kt = lowPolyArmourStackKey(tr), km = lowPolyArmourStackKey(mx), kp = lowPolyArmourStackKey(ItemStack("iron_helmet", 1));
  CHECK(kd == "lpa:leather_chestplate#CC2020" && kt == "lpa:iron_helmet#|trim:coast:gold" && km.rfind("lpa:pa:boots:bronze", 0) == 0 && km.find("#|trim:coast:gold") != std::string::npos && kp.empty(),
        "a stack's key carries its dye and its trim (%s, %s, %s; a plain one '%s')", kd.c_str(), kt.c_str(), km.c_str(), kp.c_str());
  VoxelModel mm; CHECK(build(km, mm) && planes(mm), "a trimmed mixed piece builds from its stack's key");
}

// ------------------------------------------------------------------ the shield
static void checkShield() {
  printf("the shield\n");
  setCharLook(1);
  VoxelModel m, vox;
  CHECK(lowPolyArmourItem("shield") && lowPolyArmourItemKey("shield") == "lpa:shield", "the shield gets a low-poly model of its own");
  if (!build("lpa:shield", m) || !build("shield", vox)) { CHECK(false, "the shield builds in both looks"); return; }
  CHECK(planes(m) && tris(m) <= LOWPOLY_SHIELD_TRI_BUDGET, "in planes, %zu triangles (budget %zu)", tris(m), LOWPOLY_SHIELD_TRI_BUDGET);
  vec3 lo, hi, vlo, vhi; bounds(m, lo, hi); bounds(vox, vlo, vhi);
  const float V = 1.f / 32;
  CHECK(std::fabs(lo.x - vlo.x) < 1.5f * V && std::fabs(hi.x - vhi.x) < 1.5f * V && std::fabs(lo.y - vlo.y) < 1.5f * V && std::fabs(hi.y - vhi.y) < 1.5f * V && lo.z > vlo.z - 1.5f * V,
        "the voxel shield's face and straps (x %.3f..%.3f / %.3f..%.3f, y %.3f..%.3f / %.3f..%.3f, back %.3f / %.3f)", lo.x, hi.x, vlo.x, vhi.x, lo.y, hi.y, vlo.y, vhi.y, lo.z, vlo.z);
  CHECK(std::fabs(m.depth - vox.depth) < 0.05f, "as thick to the hand (%.2f / %.2f)", m.depth, vox.depth);
  // its planes by what they are: wood (the planks, in more than one shade), iron (the rim, the boss, rivets), leather straps
  std::set<u32> wood; int iron = 0, ironEdge = 0, boss = 0, strapBack = 0;
  float frontMid = -1e9f; for (auto& v : m.data.verts) { const vec3 p = vpos(m, v); if (std::fabs(p.x) > 0.1f && std::fabs(p.x) < 0.18f && std::fabs(p.y) < 0.2f) frontMid = std::max(frontMid, p.z); }
  for (size_t q = 0; q < m.data.quads(); q++) {
    const u32 c = quadColour(m, q); const int r = c & 255, g = (c >> 8) & 255, b = (c >> 16) & 255;
    vec3 ctr(0); for (int k = 0; k < 4; k++) ctr += vpos(m, m.data.verts[q * 4 + k]) * 0.25f;
    if (r > b + 40 && g > b + 10 && r < 175 && ctr.z > 0) wood.insert(c);
    if (std::abs(r - b) < 20 && r > 120) { iron++; if (std::fabs(ctr.x) > 0.27f || std::fabs(ctr.y) > 0.36f) ironEdge++; if (glm::length(vec2(ctr.x, ctr.y)) < 0.08f && ctr.z > frontMid + 0.02f) boss++; }
    if (r > b + 40 && ctr.z < -0.1f) strapBack++;
  }
  CHECK(wood.size() >= 4, "planks: %zu shades of wood on its face", wood.size());
  CHECK(ironEdge >= 16 && boss >= 6, "an iron rim round its edge (%d planes) and a boss standing out in the middle (%d)", ironEdge, boss);
  // the forearm goes through its straps: the arm channel has strap above and below it and behind it
  const vec3 ch = shieldArmChannel();
  int above = 0, below = 0, behind = 0;
  for (size_t q = 0; q < m.data.quads(); q++) {
    vec3 ctr(0); for (int k = 0; k < 4; k++) ctr += vpos(m, m.data.verts[q * 4 + k]) * 0.25f;
    if (ctr.z > ch.z + 0.08f || std::fabs(ctr.x - ch.x) > 0.25f) continue;
    if (ctr.y > ch.y + 0.1f && ctr.y < ch.y + 0.25f) above++;
    if (ctr.y < ch.y - 0.1f && ctr.y > ch.y - 0.25f) below++;
    if (ctr.z < ch.z - 0.05f && std::fabs(ctr.y - ch.y) < 0.2f) behind++;
  }
  CHECK(strapBack >= 8 && above >= 4 && below >= 4 && behind >= 4, "two straps behind it, round the forearm's channel (%d strap planes; %d above, %d below, %d behind)", strapBack, above, below, behind);
}

// ------------------------------------------------------------------ horse and wolf armour
static void checkMount() {
  printf("mount armour\n");
  setCharLook(1);
  int n = 0, ok = 0; size_t worst = 0;
  for (const ItemDef& d : reg().items) {
    if (!d.props.contains("horseArmor") && !d.props.contains("wolfArmor")) continue;
    n++;
    VoxelModel m;
    if (!lowPolyArmourItem(d.key) || !build("lpa:" + d.key, m)) { printf("    %s: nothing\n", d.key.c_str()); continue; }
    std::set<u32> cols; for (size_t q = 0; q < m.data.quads(); q++) cols.insert(quadColour(m, q));
    worst = std::max(worst, tris(m));
    ok += planes(m) && tris(m) <= LOWPOLY_MOUNT_ARMOUR_TRI_BUDGET && cols.size() >= 2;
  }
  CHECK(n >= 10 && ok == n, "every horse and wolf armour in planes, in its colours, within %zu triangles (%d of %d, the most %zu)", LOWPOLY_MOUNT_ARMOUR_TRI_BUDGET, ok, n, worst);
}

// ------------------------------------------------------------------ the voxel look is as it was
static void checkVoxelLook() {
  printf("the voxel look\n");
  setCharLook(0);
  int same = 0, n = 0;
  for (const ItemDef& d : reg().items) { if (!lowPolyArmourItem(d.key)) continue; n++; same += lowPolyArmourItemKey(d.key) == d.key; }
  ItemStack dy("leather_chestplate", 1); dy.tag = json{{"col", "#CC2020"}};
  CHECK(n > 100 && same == n && lowPolyArmourStackKey(dy).empty(), "every item keeps its own key (%d of %d), a dyed stack too", same, n);
  // the voxel models themselves: as they were before the low-poly items (their meshes hashed then)
  static const std::pair<const char*, u64> GOLD[] = {{"iron_helmet", 0xd8afcddf170c06e6ull}, {"leather_chestplate", 0xb175ca0ed7285962ull}, {"diamond_leggings", 0x3c1c2d4046472feeull},
                                                     {"gold_boots", 0x7ed13753b09d70a2ull}, {"shield", 0x7d6e78ccb4a9c4caull}, {"iron_horse_armor", 0x86d99da114c5ded6ull}};
  for (auto& [k, h] : GOLD) {
    VoxelModel m; const bool b = build(k, m);
    const bool vox = b && !planes(m);
    if (h) CHECK(vox && meshHash(m) == h, "%s: the voxel model as it was (%016llx)", k, (unsigned long long)meshHash(m));
    else { CHECK(vox, "%s: still a voxel model", k); printf("    (hash %016llx)\n", (unsigned long long)meshHash(m)); }
  }
  setCharLook(1);
}

int main(int argc, char** argv) {
  std::string ud = (fs::temp_directory_path() / "dq-test-lowpoly-armour-items").string();
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) ud = argv[++i];
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  TileSet ts;
  if (!loadBuiltinTiles(ts)) { printf("FAIL the built-in tiles load\n"); return 1; }
  applyResourcePack(ts, "");
  itemModelsReset(ts, nullptr);
  if (const char* d = std::getenv("DQ_DUMP_ARMOUR")) {   // dev: the pictures of some pieces as items and as worn
    for (const char* k : {"iron_helmet", "iron_chestplate", "iron_boots"}) {
      VoxelModel m; if (!build(std::string("lpa:") + k, m) || !m.data.tex) continue;
      savePng(std::string(d) + "/" + k + ".png", m.data.tex->w, m.data.tex->h, m.data.tex->px.data());
      LowPolyArmour W; lowPolyArmour(k, "", reg().item(k)->props["armor"].value("slot", 0), false, ARMOR_LOWPOLY, ts, W);
      savePng(std::string(d) + "/" + k + "_worn.png", W.tex->w, W.tex->h, W.tex->px.data());
    }
  }
  checkVoxelLook();
  checkPieces();
  checkShells();
  checkPaint(ts);
  checkShield();
  checkMount();
  printf("%d passed, %d failed\n", passes, fails);
  return fails;
}
