// tools/test/lowpoly_test.cpp — headless checks for the low-poly character body (assets/char_lowpoly): the ten parts
// with the voxel body's pivots, the triangle budget, the skin's face on the head pixel for pixel, the same height as
// the voxel body, hands and boots found from the skin; its sculpt (big planes, a waist, a hem, arms held out); the
// first-person arm made from it; every ghoul, husk and drowned look and the villagers on it in their own colours.
// No GL. Run: ./build/test_lowpoly [--userdir dir] (exit code = failures)
#include "assets/char_lowpoly.h"
#include "assets/skin.h"
#include "render/creature_layer.h"
#include "sim/creature_rig.h"
#include "sim/villagers.h"
#include "core/registry.h"
#include "core/init.h"
#include <set>
#include <cstdio>
#include <cmath>
#include <algorithm>

using namespace dq;
static int fails = 0, passes = 0;
#define CHECK(c, ...) do { if (c) { printf("  ok   " __VA_ARGS__); passes++; } else { printf("  FAIL " __VA_ARGS__); fails++; } printf("\n"); } while (0)

static vec3 modelPos(const LowPolyBody& B, int part, const LowPolyMesh& m, const VoxelVertex& v) {
  vec3 p = m.at(v);
  if (part == CP_HEAD) p = p * B.headScale + vec3(0, B.headDrop, 0);
  return p + B.pivot[part];
}

// the sculpt: big flat planes (not a surface that wanders pixel by pixel), a waist under a chest, a hem wider than the
// waist hanging below the hips, the arms held out from the body
static void checkSculpt(const LowPolyBody& B, const SkinImage& s) {
  (void)s;
  const LowPolyMesh& T = B.base[CP_BODY];
  std::set<int> normals;
  float waist = 0, chest = 0, hem = 0, hemLo = 1e9f;
  for (size_t q = 0; q + 3 < T.md.verts.size(); q += 4) {
    vec3 a = modelPos(B, CP_BODY, T, T.md.verts[q]), b = modelPos(B, CP_BODY, T, T.md.verts[q + 1]), c = modelPos(B, CP_BODY, T, T.md.verts[q + 2]);
    vec3 n = glm::cross(b - a, c - a);
    for (int k = 0; k < 4; k++) {
      vec3 p = modelPos(B, CP_BODY, T, T.md.verts[q + k]);
      hemLo = std::min(hemLo, p.y);
      if (std::fabs(p.y - 15) < 0.6f) waist = std::max(waist, p.x);
      if (std::fabs(p.y - 21) < 0.6f) chest = std::max(chest, p.x);
      if (p.y < 12.2f) hem = std::max(hem, p.x);
    }
    if (glm::length(n) < 1e-4f || n.z > -0.5f * glm::length(n)) continue;   // the front's planes
    n = glm::normalize(n);
    normals.insert((int)std::lround(n.x * 12) * 10000 + (int)std::lround(n.y * 12) * 100 + (int)std::lround(n.z * 12));
  }
  CHECK(normals.size() <= 40, "the chest is a few big planes (%zu ways its facets face)", normals.size());
  CHECK(chest > waist + 0.3f && hem > waist + 0.5f, "a waist (%.2f) under the chest (%.2f), a hem flaring below it (%.2f)", waist, chest, hem);
  CHECK(hemLo < 11.6f && hemLo > 10.f, "the hem hangs over the hips, to %.2f", hemLo);
  float handX = 0, shoulderX = 0; int nh = 0, ns = 0;
  for (auto& v : B.base[CP_ARMR_D].md.verts) { vec3 p = modelPos(B, CP_ARMR_D, B.base[CP_ARMR_D], v); if (p.y < 13.5f) { handX += p.x; nh++; } }
  for (auto& v : B.base[CP_ARMR_U].md.verts) { vec3 p = modelPos(B, CP_ARMR_U, B.base[CP_ARMR_U], v); if (p.y > 22) { shoulderX += p.x; ns++; } }
  CHECK(nh && ns && handX / nh > shoulderX / ns + 0.3f, "the arms hang a little out from the body (hand %.2f, shoulder %.2f)", nh ? handX / nh : 0, ns ? shoulderX / ns : 0);
}

static void checkSkin(const char* name, const SkinImage& s, size_t budget = LOWPOLY_TRI_BUDGET) {
  printf("%s\n", name);
  LowPolyBody B; buildLowPolyBody(s, BodyShape(), B);
  const float aw = s.slim ? 3.f : 4.f, ax = 4 + aw / 2;
  const vec3 P[CP_COUNT] = {{0, 24, 0}, {0, 12, 0}, {ax, 22, 0}, {ax, 18, 0}, {-ax, 22, 0}, {-ax, 18, 0}, {2, 12, 0}, {2, 6, 0}, {-2, 12, 0}, {-2, 6, 0}};
  bool all = true, piv = true;
  for (int i = 0; i < CP_COUNT; i++) { all = all && B.base[i].md.quads() > 0; piv = piv && glm::length(B.pivot[i] - P[i]) < 1e-4f; }
  CHECK(all, "all ten parts have a mesh");
  CHECK(piv, "the pivots are the voxel body's");
  CHECK(B.triangles() > 1500 && B.triangles() <= budget, "triangles %zu within the budget %zu", B.triangles(), budget);
  bool flat = true;
  for (int i = 0; i < CP_COUNT; i++) for (auto* m : {&B.base[i], &B.ovl[i]}) for (auto& v : m->md.verts) flat = flat && (v.nao & 7) == VOXEL_FACE_FLAT;
  CHECK(flat, "every vertex is flat-shaded");
  // the size: feet on the ground, the top of the head where the voxel body's is (32 px), no wider than its arms
  vec3 lo(1e9f), hi(-1e9f);
  for (int i = 0; i < CP_COUNT; i++) for (auto& v : B.base[i].md.verts) { vec3 p = modelPos(B, i, B.base[i], v); lo = glm::min(lo, p); hi = glm::max(hi, p); }
  CHECK(std::fabs(lo.y) < 0.05f && std::fabs(hi.y - 32) < 0.05f, "stands 0..32 px like the voxel body (%.2f..%.2f)", lo.y, hi.y);
  CHECK(hi.x <= 4 + aw + 0.4f && lo.x >= -4 - aw - 0.4f, "as wide as the voxel body's arms (%.2f..%.2f)", lo.x, hi.x);
  CHECK(B.headScale >= 1.f && B.headScale <= 1.1f, "the head is the classic size or a touch over, about a quarter of the height (%.2f)", B.headScale);
  // the face: the head's front is 8 x 8 flat facets, each the skin's own pixel
  const LowPolyMesh& H = B.base[CP_HEAD];
  struct Q { vec3 c; u32 rgba; };
  std::vector<Q> rows[8];
  float frontZ = 1e9f;
  for (auto& v : H.md.verts) frontZ = std::min(frontZ, modelPos(B, CP_HEAD, H, v).z);
  for (size_t q = 0; q + 3 < H.md.verts.size(); q += 4) {
    vec3 c(0); bool front = true;
    for (int k = 0; k < 4; k++) { vec3 p = modelPos(B, CP_HEAD, H, H.md.verts[q + k]); c += p * 0.25f; front = front && p.z < frontZ + 0.02f; }
    if (!front) continue;
    int j = (int)std::floor((32 - c.y) / B.headScale);
    if (j >= 0 && j < 8) rows[j].push_back({c, H.md.verts[q].rgba});
  }
  int n = 0, match = 0;
  for (int j = 0; j < 8; j++) {
    std::sort(rows[j].begin(), rows[j].end(), [](const Q& a, const Q& b) { return a.c.x > b.c.x; });   // the viewer's left is its right (+x)
    n += (int)rows[j].size();
    for (int i = 0; i < (int)rows[j].size() && i < 8; i++) {
      const u8* px = s.at(8 + i, 8 + j);
      if (rows[j][i].rgba == voxRGBA(px[0], px[1], px[2])) match++;
    }
  }
  CHECK(n == 64, "the face is 8 x 8 facets (%d)", n);
  CHECK(match == 64, "each face facet is its skin pixel (%d of 64)", match);
  CHECK(B.handRows[0] >= 2 && B.handRows[0] <= 4 && B.bootRows[0] >= 0 && B.bootRows[0] <= 5, "hand %d rows, boot %d rows", B.handRows[0], B.bootRows[0]);
  // hands reach a little below the arm's box (fingers), never the ground; the toes stand out in front of the leg's box
  float handLo = 1e9f, toe = 1e9f;
  for (auto& v : B.base[CP_ARMR_D].md.verts) handLo = std::min(handLo, modelPos(B, CP_ARMR_D, B.base[CP_ARMR_D], v).y);
  for (auto& v : B.base[CP_LEGR_D].md.verts) toe = std::min(toe, modelPos(B, CP_LEGR_D, B.base[CP_LEGR_D], v).z);
  CHECK(handLo < 12 && handLo > 10, "fingers hang to %.2f", handLo);
  CHECK(toe < -2.5f && toe > -4.5f, "the toe reaches %.2f", toe);
  checkSculpt(B, s);
}

// the colours a body is drawn in, by part (base layer)
static std::set<u32> partColours(const LowPolyBody& B, int part) { std::set<u32> c; for (auto& v : B.base[part].md.verts) c.insert(v.rgba); return c; }
static bool near(u32 a, u32 b, int tol) { return std::abs((int)(a & 255) - (int)(b & 255)) <= tol && std::abs((int)((a >> 8) & 255) - (int)((b >> 8) & 255)) <= tol && std::abs((int)((a >> 16) & 255) - (int)((b >> 16) & 255)) <= tol; }

// the first-person arm is the body's own right arm: the same sleeve and hand, in the hand view's frame
static void checkArm(const char* name, const SkinImage& s) {
  printf("the first-person arm, %s\n", name);
  LowPolyBody B; buildLowPolyBody(s, BodyShape(), B);
  VoxelMeshData md; VoxelFrame fr; lowPolyArm(s, md, fr);
  CHECK(md.quads() > 100 && md.quads() == B.arm.md.quads(), "it is the body's arm (%zu facets, the body's %zu)", md.quads(), B.arm.md.quads());
  bool armFlat = true; vec3 alo(1e9f), ahi(-1e9f); std::set<u32> armCols, bodyArmCols;
  for (auto& v : md.verts) { armFlat = armFlat && (v.nao & 7) == VOXEL_FACE_FLAT; vec3 p = fr.toModel(vec3(v.x, v.y, v.z)); alo = glm::min(alo, p); ahi = glm::max(ahi, p); armCols.insert(v.rgba); }
  for (int part : {CP_ARMR_U, CP_ARMR_D}) for (auto* m : {&B.base[part], &B.ovl[part]}) for (auto& v : m->md.verts) bodyArmCols.insert(v.rgba);
  bool sameCols = true; for (u32 c : bodyArmCols) sameCols = sameCols && armCols.count(c);
  CHECK(armFlat && sameCols, "flat-shaded, in every colour of the body's arm (%zu colours)", armCols.size());
  CHECK(alo.y < -0.34375f && alo.y > -0.45f && ahi.y > 0.3f && ahi.y < 0.48f && std::fabs(alo.x + ahi.x) < 0.2f,
        "in the hand view's frame: fingers to %.3f, the shoulder at %.3f, centred (%.3f..%.3f)", alo.y, ahi.y, alo.x, ahi.x);
  CHECK(md.quads() * 2 <= 2400, "%zu triangles", md.quads() * 2);
}

// every ghoul, husk and drowned look wears the shared body in its own pictures: each rig part's picture lands on the
// body part that stands in for it, none of it the stand-in colour
static void checkCreatures() {
  printf("creature looks on the shared body\n");
  static const char* PARTS[10] = {"head", "body", "armR", "foreR", "armL", "foreL", "legR", "shinR", "legL", "shinL"};
  static const int CP[10] = {CP_HEAD, CP_BODY, CP_ARMR_U, CP_ARMR_D, CP_ARML_U, CP_ARML_D, CP_LEGR_U, CP_LEGR_D, CP_LEGL_U, CP_LEGL_D};
  const u32 STANDIN = voxRGBA(96, 118, 92);
  int looks = 0, good = 0;
  for (auto& [key, def] : reg().models.items()) {
    if (key.rfind("ghoul", 0) != 0 && key.rfind("husk", 0) != 0 && key.rfind("drowned", 0) != 0 && key.rfind("charred_ghoul", 0) != 0) continue;
    const RigModel* M = rigModel(key);
    if (!M) continue;
    looks++;
    if (!creatureWearsSharedBody(*M)) { CHECK(false, "%s wears the shared body", key.c_str()); continue; }
    // each part's pictures in a colour of its own (by its index), with a few clear texels
    std::vector<std::array<std::vector<u32>, 6>> pics(M->parts.size());
    auto colOf = [](int i) { return voxRGBA(40 + i * 20, 250 - i * 17, 30 + (i * 53) % 200); };
    for (size_t i = 0; i < M->parts.size(); i++) for (auto& f : pics[i]) { f.assign(32 * 32, colOf((int)i)); f[5] = f[700] = 0; }
    SkinImage skin; creatureSkinFromPics(*M, pics, skin);
    LowPolyBody B; buildLowPolyBody(skin, BodyShape(), B);
    bool own = true, none = true; int bad = -1;
    for (int k = 0; k < 10; k++) {
      const u32 want = colOf(M->find(PARTS[k]));
      // (a limb's halves overlap two pixels at the joint, so a half carries a little of its neighbour's colour too)
      const u32 other = k >= 2 ? colOf(M->find(PARTS[k ^ 1])) : want;
      bool has = false;
      for (u32 c : partColours(B, CP[k])) {
        has = has || near(c, want, 2);
        if (near(c, STANDIN, 2)) none = false;
        if (!near(c, want, 70) && !near(c, other, 70)) { own = false; bad = k; }
      }
      if (!has) { own = false; bad = k; }
    }
    if (!own || !none) CHECK(false, "%s: every part in its own picture (%s wrong), no stand-in colour", key.c_str(), bad >= 0 ? PARTS[bad] : "-");
    else good++;
  }
  CHECK(looks >= 15 && good == looks, "%d ghoul, husk and drowned looks, %d on the shared body in their own pictures", looks, good);
  // a creature with more to it than a person keeps its own rig
  const RigModel* W = rigModel("werewolf"); const RigModel* S = rigModel("skeleton");
  CHECK(W && !creatureWearsSharedBody(*W) && S && !creatureWearsSharedBody(*S), "a werewolf and a skeleton keep their own rigs");
}

// villagers: the body in each one's own painted skin
static void checkVillagers() {
  printf("villagers\n");
  std::set<u64> seen; bool all = true; size_t worst = 0;
  for (const char* job : {"farmer", "cleric", "jeweller", "builder", "weaponsmith", "miner", "elder"}) {
    std::vector<u8> px; npcSkinPixels(1234u, job, px); npcSkinTouches(1234u, job, px);
    SkinImage skin; if (px.size() != skin.px.size()) { all = false; continue; }
    skin.px = px;
    LowPolyBody B; buildLowPolyBody(skin, BodyShape(), B);
    worst = std::max(worst, B.triangles());
    // its chest is drawn in the colours of its skin's chest
    std::set<u32> want;
    for (int y = 16; y < 32; y++) for (int x = 16; x < 40; x++) { const u8* q = skin.at(x, y); want.insert(voxRGBA(q[0], q[1], q[2])); }
    int hit = 0, n = 0;
    for (u32 c : partColours(B, CP_BODY)) { n++; for (u32 w : want) if (near(c, w, 50)) { hit++; break; } }
    all = all && n > 0 && hit == n && B.base[CP_HEAD].md.quads() > 0;
    seen.insert(skin.hash());
  }
  CHECK(all, "each villager's body is in its own skin's colours");
  CHECK(seen.size() >= 5, "the jobs dress differently (%zu skins of 7)", seen.size());
  CHECK(worst > 1500 && worst <= LOWPOLY_TRI_BUDGET, "the biggest villager is %zu triangles", worst);
}

int main(int argc, char** argv) {
  std::string ud = (fs::temp_directory_path() / "dq-test-lowpoly").string();
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) ud = argv[++i];
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  checkSkin("the default skin", paintDefaultSkin());
  checkArm("the default skin", paintDefaultSkin());
  SkinImage slim = paintDefaultSkin(); skinConvertArms(slim, true); slim.slim = true;
  checkSkin("slim arms", slim);
  checkArm("slim arms", slim);
  checkCreatures();
  checkVillagers();
  // the budget's case: the whole outer layer on, a checker of two colours; and the worst there is: that layer full of holes
  SkinImage full = paintDefaultSkin(), holes = full;
  for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) if (!skinIsBasePixel(x, y)) {
    for (SkinImage* im : {&full, &holes}) { u8* p = im->at(x, y); p[0] = (x + y) & 1 ? 200 : 40; p[1] = 90; p[2] = 60; p[3] = 255; }
    if ((x + y) % 3 == 0) holes.at(x, y)[3] = 0;
  }
  checkSkin("a full outer layer", full);
  checkSkin("an outer layer full of holes", holes, LOWPOLY_TRI_MAX);
  printf("%d passed, %d failed\n", passes, fails);
  return fails;
}
