// tools/test/lowpoly_test.cpp — headless checks for the low-poly character body (assets/char_lowpoly): the ten parts
// with the voxel body's pivots, the triangle budget, few big planes a part, the skin's face on the head texel for texel,
// a hat, hair and a beard built as solid pieces, the same height as
// the voxel body, hands and boots found from the skin; its sculpt (big planes, a waist, a hem, arms held out); the
// first-person arm made from it; every ghoul, husk and drowned look and the villagers on it in their own colours; the
// skeletons on it as bones (thin knobby limbs, an open rib cage, a spine, a pelvis, bony hands round the same grip, a skull).
// No GL. Run: ./build/test_lowpoly [--userdir dir] (exit code = failures)
#include "assets/char_lowpoly.h"
#include "assets/skin.h"
#include "assets/char_creator.h"
#include "render/creature_layer.h"
#include "sim/creature_rig.h"
#include "sim/villagers.h"
#include "core/registry.h"
#include "core/init.h"
#include "assets/tileset.h"
#include <cstring>
#include <set>
#include <cstdio>
#include <cmath>
#include <algorithm>

using namespace dq;
static int fails = 0, passes = 0;
static bool lowPolyFace(const VoxelVertex& v) { return (v.nao & 7) == VOXEL_FACE_FLAT || (v.nao & 7) == 6; }
// how many different planes a mesh is made of (planes that lie in one another count once)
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
      if (std::fabs(p.y - 19) < 0.6f) chest = std::max(chest, p.x);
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
  CHECK(B.triangles() > 800 && B.triangles() <= budget, "triangles %zu within the budget %zu", B.triangles(), budget);
  // (the body before this one drew a plane a skin pixel: 300 to 400 a part, about 2,200 in all)
  size_t worstPlanes = 0, sumPlanes = 0, worstDrawn = 0, sumDrawn = 0;
  for (int i = 0; i < CP_COUNT; i++) {
    const size_t n = planeCount(B.base[i]), q = B.base[i].md.quads();
    worstPlanes = std::max(worstPlanes, n); sumPlanes += n; worstDrawn = std::max(worstDrawn, q); sumDrawn += q;
  }
  CHECK(worstDrawn <= 190 && sumDrawn <= 1150, "each part is drawn in a few big planes (the most %zu, %zu in all ten)", worstDrawn, sumDrawn);
  CHECK(worstPlanes <= 110 && sumPlanes <= 650, "which lie in fewer still (the most %zu, %zu in all ten)", worstPlanes, sumPlanes);
  bool flat = true;
  for (int i = 0; i < CP_COUNT; i++) for (auto* m : {&B.base[i], &B.ovl[i]}) for (auto& v : m->md.verts) flat = flat && lowPolyFace(v);
  CHECK(flat, "every vertex is flat-shaded");
  // the size: feet on the ground, the top of the head where the voxel body's is (32 px), no wider than its arms
  vec3 lo(1e9f), hi(-1e9f);
  for (int i = 0; i < CP_COUNT; i++) for (auto& v : B.base[i].md.verts) { vec3 p = modelPos(B, i, B.base[i], v); lo = glm::min(lo, p); hi = glm::max(hi, p); }
  CHECK(std::fabs(lo.y) < 0.05f && std::fabs(hi.y - 32) < 0.05f, "stands 0..32 px like the voxel body (%.2f..%.2f)", lo.y, hi.y);
  CHECK(hi.x <= 4 + aw + 0.4f && lo.x >= -4 - aw - 0.4f, "as wide as the voxel body's arms (%.2f..%.2f)", lo.x, hi.x);
  CHECK(B.headScale >= 1.f && B.headScale <= 1.1f, "the head is the classic size or a touch over, about a quarter of the height (%.2f)", B.headScale);
  // the face: the head's front is flat, painted with the skin's own 8 x 8 face, texel for texel
  const LowPolyMesh& H = B.base[CP_HEAD];
  float frontZ = 1e9f;
  for (auto& v : H.md.verts) frontZ = std::min(frontZ, modelPos(B, CP_HEAD, H, v).z);
  int nface = 0; bool exact = true; vec2 ulo(1e9f), uhi(-1e9f);
  for (size_t q = 0; q + 3 < H.md.verts.size(); q += 4) {
    bool front = true;
    for (int k = 0; k < 4; k++) front = front && modelPos(B, CP_HEAD, H, H.md.verts[q + k]).z < frontZ + 0.02f;
    if (!front) continue;
    nface++;
    for (int k = 0; k < 4; k++) {
      const VoxelVertex& v = H.md.verts[q + k];
      const vec3 p = modelPos(B, CP_HEAD, H, v); const vec2 uv = voxelUV(v.rgba);
      exact = exact && (v.nao & 7) == 6 && std::fabs(uv.y - (8 + (32 - p.y) / B.headScale)) < 0.08f && std::fabs(uv.x - (p.x > 0 ? 8 : 16)) < 0.08f;   // (the viewer's left is its right, +x)
      ulo = glm::min(ulo, uv); uhi = glm::max(uhi, uv);
    }
  }
  CHECK(nface >= 1 && nface <= 4, "the face is flat (%d planes)", nface);
  CHECK(exact && ulo.x < 8.1f && ulo.y < 8.1f && uhi.x > 15.9f && uhi.y > 15.9f, "it is painted with the skin's own face, texel for texel (%.2f..%.2f, %.2f..%.2f)", ulo.x, uhi.x, ulo.y, uhi.y);
  bool tex = B.tex && B.tex->w == 64 && B.tex->h >= 64, same = true;
  if (tex) for (int y = 8; y < 16; y++) for (int x = 8; x < 16; x++) { const u8* a = B.tex->at(x, y); const u8* b = s.at(x, y); same = same && a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && a[3] == 255; }
  CHECK(tex && same, "the picture it is painted with holds the skin's face unchanged");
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
static std::set<u32> meshColours(const LowPolyMesh& m) { std::set<u32> c; for (size_t q = 0; q < m.md.quads(); q++) c.insert(lowPolyQuadColour(m, q) | 0xFF000000u); return c; }
static std::set<u32> partColours(const LowPolyBody& B, int part) { return meshColours(B.base[part]); }
static bool near(u32 a, u32 b, int tol) { return std::abs((int)(a & 255) - (int)(b & 255)) <= tol && std::abs((int)((a >> 8) & 255) - (int)((b >> 8) & 255)) <= tol && std::abs((int)((a >> 16) & 255) - (int)((b >> 16) & 255)) <= tol; }

// the first-person arm is the body's own right arm: the same sleeve and hand, in the hand view's frame
static void checkArm(const char* name, const SkinImage& s) {
  printf("the first-person arm, %s\n", name);
  LowPolyBody B; buildLowPolyBody(s, BodyShape(), B);
  VoxelMeshData md; VoxelFrame fr; lowPolyArm(s, md, fr);
  CHECK(md.quads() > 100 && md.quads() == B.arm.md.quads(), "it is the body's arm (%zu facets, the body's %zu)", md.quads(), B.arm.md.quads());
  bool armFlat = true; vec3 alo(1e9f), ahi(-1e9f); std::set<u32> armCols, bodyArmCols;
  for (auto& v : md.verts) { armFlat = armFlat && lowPolyFace(v); vec3 p = fr.toModel(vec3(v.x, v.y, v.z)); alo = glm::min(alo, p); ahi = glm::max(ahi, p); }
  { LowPolyMesh am; am.md = md; armCols = meshColours(am); }
  for (int part : {CP_ARMR_U, CP_ARMR_D}) for (auto* m : {&B.base[part], &B.ovl[part]}) for (u32 c : meshColours(*m)) bodyArmCols.insert(c);
  size_t shared = 0; for (u32 c : bodyArmCols) shared += armCols.count(c);
  CHECK(armFlat && B.arm.md.tex && B.arm.md.tex == B.base[CP_ARMR_D].md.tex && shared * 2 >= bodyArmCols.size(), "flat-shaded, painted with the same picture as the body's arm (%zu of its %zu colours)", shared, bodyArmCols.size());
  CHECK(alo.y < -0.34375f && alo.y > -0.45f && ahi.y > 0.3f && ahi.y < 0.48f && std::fabs(alo.x + ahi.x) < 0.2f,
        "in the hand view's frame: fingers to %.3f, the shoulder at %.3f, centred (%.3f..%.3f)", alo.y, ahi.y, alo.x, ahi.x);
  CHECK(md.quads() * 2 <= 900, "%zu triangles", md.quads() * 2);
  // the hand: fingers that curl in under the grip (their tips come back up toward the palm), and a thumb out in front
  const LowPolyMesh& A = B.arm;
  float tipIn = 1e9f, lowest = 1e9f, thumbZ = 1e9f; int handQuads = 0;
  for (size_t q = 0; q + 3 < A.md.verts.size(); q += 4) {
    vec3 c(0); for (int k = 0; k < 4; k++) c += A.at(A.md.verts[q + k]) * 0.25f;
    if (c.y < 1.0f) handQuads++;
    for (int k = 0; k < 4; k++) { vec3 p = A.at(A.md.verts[q + k]); lowest = std::min(lowest, p.y); if (p.y < 0.2f) tipIn = std::min(tipIn, p.x); if (p.y < 1.2f) thumbZ = std::min(thumbZ, p.z); }
  }
  CHECK(handQuads >= 50 && tipIn < -0.25f && lowest < -0.6f, "four fingers in joints, curled in under the grip (%d planes, in to %.2f, down to %.2f)", handQuads, tipIn, lowest);
  CHECK(thumbZ < -2.6f, "a thumb out in front of the palm (to %.2f)", thumbZ);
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
  // a creature with more to it than a person keeps its own rig; a skeleton wears the shared body as bones (checkBones)
  const RigModel* W = rigModel("werewolf"); const RigModel* S = rigModel("skeleton");
  CHECK(W && !creatureWearsSharedBody(*W) && !creatureWearsBones(*W), "a werewolf keeps its own rig");
  CHECK(S && creatureWearsSharedBody(*S) && creatureWearsBones(*S), "a skeleton wears the shared body, as bones");
  const RigModel* G = rigModel("ghoul");
  CHECK(G && creatureWearsSharedBody(*G) && !creatureWearsBones(*G), "a ghoul wears it in flesh");
}

// ------------------------------------------------------------------ the skeleton: the shared body made of bones
// a ray along dir from o against a mesh's planes (model space): the distances it meets them at
static void rayHits(const LowPolyBody& B, int part, const LowPolyMesh& m, vec3 o, vec3 dir, std::vector<float>& out) {
  for (size_t q = 0; q + 3 < m.md.verts.size(); q += 4) {
    vec3 c[4]; for (int k = 0; k < 4; k++) c[k] = modelPos(B, part, m, m.md.verts[q + k]);
    for (int t = 0; t < 2; t++) {
      const vec3 a = c[0], b = c[t ? 2 : 1], d = c[t ? 3 : 2];
      const vec3 e1 = b - a, e2 = d - a, pv = glm::cross(dir, e2);
      const float det = glm::dot(e1, pv);
      if (std::fabs(det) < 1e-7f) continue;
      const vec3 tv = o - a; const float u = glm::dot(tv, pv) / det;
      if (u < 0 || u > 1) continue;
      const vec3 qv = glm::cross(tv, e1); const float v = glm::dot(dir, qv) / det;
      if (v < 0 || u + v > 1) continue;
      const float s = glm::dot(e2, qv) / det;
      if (s > 0) out.push_back(s);
    }
  }
}
static bool rayMeets(const LowPolyBody& B, int part, vec3 o, vec3 dir, float maxDist = 1e9f) {
  std::vector<float> h; rayHits(B, part, B.base[part], o, dir, h);
  for (float s : h) if (s < maxDist) return true;
  return false;
}
// the runs of heights y0..y1 (step dy) where a ray across the body along dir (from x, z) meets something / meets nothing
static void runs(const LowPolyBody& B, int part, float x, float z, vec3 dir, float y0, float y1, float maxDist, int& hits, int& gaps, float& widestGap) {
  hits = gaps = 0; widestGap = 0;
  int state = -1; float runStart = y0;
  for (float y = y0; y <= y1 + 1e-4f; y += 0.05f) {
    const int s = rayMeets(B, part, vec3(x, y, z), dir, maxDist) ? 1 : 0;
    if (s != state) {
      if (state == 0 && runStart > y0) { gaps++; widestGap = std::max(widestGap, y - runStart); }
      if (s == 1) hits++;
      state = s; runStart = y;
    }
  }
}
// the width (x) and depth (z) of a part's mesh cut across at a height (where its planes' edges cross it)
static vec2 sectionAt(const LowPolyBody& B, int part, float y) {
  vec2 lo(1e9f), hi(-1e9f);
  const LowPolyMesh& m = B.base[part];
  for (size_t q = 0; q + 3 < m.md.verts.size(); q += 4) for (int k = 0; k < 4; k++) {
    const vec3 a = modelPos(B, part, m, m.md.verts[q + k]), b = modelPos(B, part, m, m.md.verts[q + (k + 1) % 4]);
    if ((a.y - y) * (b.y - y) > 0 || std::fabs(a.y - b.y) < 1e-5f) continue;
    const vec3 c = glm::mix(a, b, (y - a.y) / (b.y - a.y));
    lo = glm::min(lo, vec2(c.x, c.z)); hi = glm::max(hi, vec2(c.x, c.z));
  }
  return hi.x >= lo.x ? hi - lo : vec2(0);
}
// the middle of a hand: its vertices below the wrist (model y under 13.2) in the forearm part
static vec3 handMiddle(const LowPolyBody& B, int part, vec3& lo, vec3& hi) {
  vec3 sum(0); int n = 0; lo = vec3(1e9f); hi = vec3(-1e9f);
  for (auto& v : B.base[part].md.verts) { vec3 p = modelPos(B, part, B.base[part], v); if (p.y < 13.2f) { sum += p; n++; lo = glm::min(lo, p); hi = glm::max(hi, p); } }
  return n ? sum / (float)n : vec3(0);
}
static const char* SKELETONS[] = {"skeleton", "stray", "wither_skeleton", "skeleton_pincushion", "skeleton_miner", "skeleton_mossy", "skeleton_sunken", "skeleton_webbed",
                                  "skeleton_knight", "skeleton_ranger", "stray_icicle", "stray_snowcapped", "stray_lantern", "scorched_skeleton_obsidian",
                                  "scorched_skeleton_chained", "wither_skeleton_crowned", "wither_skeleton_cracked", "jungle_skeleton"};
static void checkBones() {
  printf("skeletons: the shared body made of bones\n");
  // every skeleton look wears the bones in the low-poly look, and keeps its own rig in the voxel look
  int wear = 0, voxel = 0, n = 0;
  for (const char* k : SKELETONS) {
    const RigModel* M = rigModel(k);
    if (!M) { CHECK(false, "%s has a rig", k); continue; }
    n++;
    if (creatureWearsBones(*M) && creatureOnSharedBody(*M, 1)) wear++; else printf("    %s does not wear the bones\n", k);
    if (!creatureOnSharedBody(*M, 0)) voxel++;
  }
  CHECK(n == 18 && wear == n, "all %d skeleton looks wear the bones in the low-poly look (%d)", n, wear);
  CHECK(voxel == n, "in the voxel look all %d keep their own rig", voxel);
  for (const char* boss : {"wither", "wither_storm"}) if (const RigModel* M = rigModel(boss)) CHECK(!creatureWearsBones(*M) && !creatureOnSharedBody(*M, 1), "the %s keeps its own rig", boss);

  // the skeleton's skin from its parts' pictures, each part its own colour
  const RigModel* M = rigModel("skeleton");
  if (!M) return;
  std::vector<std::array<std::vector<u32>, 6>> pics(M->parts.size());
  auto colOf = [](int i) { return voxRGBA(40 + i * 20, 250 - i * 17, 30 + (i * 53) % 200); };
  for (size_t i = 0; i < M->parts.size(); i++) for (auto& f : pics[i]) { f.assign(32 * 32, colOf((int)i)); f[5] = f[700] = 0; }
  // the face: a bone-white skull with two dark eye sockets and a dark nose (rows 2..4 of 8) on the head's front picture
  const int hi = M->find("head");
  for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
    const int px = x / 4, py = y / 4;
    const bool socket = (py == 3 || py == 4) && (px == 1 || px == 2 || px == 5 || px == 6), nose = py == 5 && (px == 3 || px == 4);
    pics[hi][5][(size_t)y * 32 + x] = socket || nose ? voxRGBA(20, 18, 18) : voxRGBA(230, 226, 214);
  }
  CharacterSpec spec; creatureSkinFromPics(*M, pics, spec.skin); spec.body.bones = true; spec.ref = "mob:skeleton";
  LowPolyBody B; buildLowPolyBody(spec.skin, spec.body, B);
  LowPolyBody P; buildLowPolyBody(paintDefaultSkin(), BodyShape(), P);
  CHECK(B.bones && !P.bones, "it is built as bones (a skin's body is not)");
  bool all = true, piv = true, flat = true;
  for (int i = 0; i < CP_COUNT; i++) {
    all = all && B.base[i].md.quads() > 0; piv = piv && glm::length(B.pivot[i] - P.pivot[i]) < 1e-4f;
    for (auto* m : {&B.base[i], &B.ovl[i]}) for (auto& v : m->md.verts) flat = flat && lowPolyFace(v);
  }
  CHECK(all && piv, "the same ten parts on the player's pivots (the same rig and part spaces)");
  CHECK(flat, "every vertex flat-shaded, as the player body is");
  CHECK(B.triangles() > 800 && B.triangles() <= LOWPOLY_TRI_BUDGET, "triangles %zu within the shared body's budget %zu", B.triangles(), LOWPOLY_TRI_BUDGET);
  vec3 lo(1e9f), hi3(-1e9f);
  for (int i = 0; i < CP_COUNT; i++) for (auto& v : B.base[i].md.verts) { vec3 p = modelPos(B, i, B.base[i], v); lo = glm::min(lo, p); hi3 = glm::max(hi3, p); }
  CHECK(std::fabs(lo.y) < 0.05f && std::fabs(hi3.y - 32) < 0.3f, "stands 0..32 px like the player's body (%.2f..%.2f)", lo.y, hi3.y);
  // thin bones, knobby at the joints: the shafts well under the player's 4 px arm, the elbow and knee wider than them
  struct Bone { const char* name; int part; float shaft, joint; };
  const Bone bones[] = {{"upper arm", CP_ARMR_U, 20.6f, 18.2f}, {"forearm", CP_ARMR_D, 15.8f, 17.9f}, {"thigh", CP_LEGR_U, 9.2f, 6.3f}, {"shin", CP_LEGR_D, 3.6f, 5.9f}};
  for (const Bone& b : bones) {
    const vec2 s = sectionAt(B, b.part, b.shaft), j = sectionAt(B, b.part, b.joint), pl = sectionAt(P, b.part, b.shaft);
    CHECK(s.x > 0.6f && s.x < 1.9f && s.y > 0.6f && s.y < 1.9f && s.x < pl.x * 0.5f, "the %s is a thin bone (%.2f x %.2f px; the player's %.2f)", b.name, s.x, s.y, pl.x);
    CHECK(j.x > s.x + 0.35f, "with a knob at the joint (%.2f px against the shaft's %.2f)", j.x, s.x);
  }
  // the rib cage: open between the ribs (from the front, across one side of it), the sternum down the middle
  int hits, gaps; float wide;
  runs(B, CP_BODY, 2.3f, -10.f, vec3(0, 0, 1), 15.f, 23.5f, 9.f, hits, gaps, wide);
  CHECK(hits >= 3 && gaps >= 2 && wide >= 0.5f, "a rib cage open between its ribs (%d ribs, %d gaps, the widest %.2f px)", hits, gaps, wide);
  runs(B, CP_BODY, 0.f, -10.f, vec3(0, 0, 1), 17.6f, 21.4f, 9.f, hits, gaps, wide);
  CHECK(hits == 1 && gaps == 0, "a sternum down its middle (%d runs)", hits);
  runs(B, CP_BODY, 0.f, 10.f, vec3(0, 0, -1), 13.f, 23.5f, 10.f, hits, gaps, wide);
  CHECK(hits >= 3 && wide < 0.6f, "a spine up the back in vertebrae (%d, the widest gap %.2f px)", hits, wide);
  // a pelvis below the waist and a shoulder girdle out to the shoulders
  bool pelvis = false, girdle = false;
  for (auto& v : B.base[CP_BODY].md.verts) {
    vec3 p = modelPos(B, CP_BODY, B.base[CP_BODY], v);
    if (p.y < 14.6f && p.y > 10.5f && std::fabs(p.x) > 2.8f) pelvis = true;
    if (p.y > 22.f && std::fabs(p.x) > 4.3f) girdle = true;
  }
  CHECK(pelvis && girdle, "a pelvis (%d) and a shoulder girdle (%d)", (int)pelvis, (int)girdle);
  // the hands: bony, and closed round the same grip as the player's (a held thing is drawn at the fist, 0,-6,-1 of the forearm)
  vec3 bl, bh, pl, ph;
  const vec3 bm = handMiddle(B, CP_ARMR_D, bl, bh), pm = handMiddle(P, CP_ARMR_D, pl, ph), grip = P.pivot[CP_ARMR_D] + vec3(0, -6, -1);
  CHECK(glm::length(bm - pm) < 0.6f, "the hand closes where the player's does (%.2f px from it)", glm::length(bm - pm));
  CHECK(grip.y > bl.y && grip.y < bh.y && grip.z > bl.z && grip.z < bh.z && grip.x > bl.x - 0.3f && grip.x < bh.x + 0.3f, "round the grip (the fist %.1f %.1f %.1f in %.1f..%.1f, %.1f..%.1f, %.1f..%.1f)", grip.x, grip.y, grip.z, bl.x, bh.x, bl.y, bh.y, bl.z, bh.z);
  int pq = 0, bq = 0;
  for (size_t q = 0; q + 3 < P.base[CP_ARMR_D].md.verts.size(); q += 4) pq += modelPos(P, CP_ARMR_D, P.base[CP_ARMR_D], P.base[CP_ARMR_D].md.verts[q]).y < 13.2f;
  for (size_t q = 0; q + 3 < B.base[CP_ARMR_D].md.verts.size(); q += 4) bq += modelPos(B, CP_ARMR_D, B.base[CP_ARMR_D], B.base[CP_ARMR_D].md.verts[q]).y < 13.2f;
  {   // open between the fingers: rays through the curled fingers (along x, under the palm) meet them apart across z,
      // each thin, with clear gaps between (the player's fingers lie close side by side)
    auto fingers = [&](const LowPolyBody& L, vec3 flo, vec3 fhi, float& narrowGap, float& widest) {
      int bestHits = 0; narrowGap = 0; widest = 0;
      for (float y = 11.3f; y <= 12.31f; y += 0.2f) {
        int h = 0; bool st = false; float runAt = 0; float ng = 1e9f, wd = 0;
        for (float z = flo.z - 0.3f; z <= fhi.z + 0.3f; z += 0.025f) {
          const bool s = rayMeets(L, CP_ARMR_D, vec3(flo.x - 2, y, z), vec3(1, 0, 0), fhi.x - flo.x + 4);
          if (s != st) { if (s && h > 0) ng = std::min(ng, z - runAt); if (!s) wd = std::max(wd, z - runAt); if (s) h++; runAt = z; }
          st = s;
        }
        if (h > bestHits) { bestHits = h; narrowGap = ng; widest = wd; }
      }
      return bestHits;
    };
    float bg, bw, pg, pw;
    const int bn = fingers(B, bl, bh, bg, bw), pn = fingers(P, pl, ph, pg, pw);
    CHECK(bn >= 4 && bg >= 0.3f && bw <= 0.75f && bq > 30, "bony fingers apart round the grip (%d, gaps from %.2f px, each up to %.2f thick; the player's %d, %.2f, %.2f), %d planes", bn, bg, bw, pn, pg, pw, bq);
    (void)pq;
  }
  // the feet: on the ground, the toes forward
  float toe = 1e9f, sole = 1e9f;
  for (auto& v : B.base[CP_LEGR_D].md.verts) { vec3 p = modelPos(B, CP_LEGR_D, B.base[CP_LEGR_D], v); toe = std::min(toe, p.z); sole = std::min(sole, p.y); }
  CHECK(toe < -2.f && toe > -4.5f && std::fabs(sole) < 0.05f, "feet on the ground (%.2f), the toes forward to %.2f", sole, toe);
  // the skull: the head picture's face flat and texel for texel (its dark sockets as painted), nothing built over it
  const LowPolyMesh& H = B.base[CP_HEAD];
  float frontZ = 1e9f; for (auto& v : H.md.verts) frontZ = std::min(frontZ, modelPos(B, CP_HEAD, H, v).z);
  int nface = 0; bool exact = true; vec2 ulo(1e9f), uhi(-1e9f);
  for (size_t q = 0; q + 3 < H.md.verts.size(); q += 4) {
    bool front = true; for (int k = 0; k < 4; k++) front = front && modelPos(B, CP_HEAD, H, H.md.verts[q + k]).z < frontZ + 0.02f;
    if (!front) continue;
    nface++;
    for (int k = 0; k < 4; k++) {
      const VoxelVertex& v = H.md.verts[q + k]; const vec3 p = modelPos(B, CP_HEAD, H, v); const vec2 uv = voxelUV(v.rgba);
      // (rows as the head's are, columns on the picture's texel edges, all of it within the face's 8 x 8)
      exact = exact && (v.nao & 7) == 6 && std::fabs(uv.y - (8 + (32 - p.y))) < 0.08f && std::fabs(uv.x - std::round(uv.x)) < 0.05f && uv.x > 7.9f && uv.x < 16.1f;
      ulo = glm::min(ulo, uv); uhi = glm::max(uhi, uv);
    }
  }
  CHECK(nface >= 1 && nface <= 6 && exact && ulo.x < 9.2f && uhi.x > 14.8f && ulo.y < 9.2f && uhi.y > 15.f, "a skull whose face is flat, painted texel for texel (%d planes, %.1f..%.1f, %.1f..%.1f)", nface, ulo.x, uhi.x, ulo.y, uhi.y);
  CHECK(B.ovl[CP_HEAD].md.quads() == 0 && B.hatBrim < 0 && !B.hair && !B.beard, "no hair, hat or beard read into a skull");
  CHECK(!charFaceMoves(spec), "a skull does not blink or talk");
  { CharacterSpec ps; ps.skin = paintDefaultSkin(); CHECK(charFaceMoves(ps), "a player's face still does"); }
  // in the skeleton's own colours: the bones of the arm in the arm's pictures, the ribs in the body's
  auto partCol = [&](int cp) { std::set<u32> c = partColours(B, cp); return c; };
  bool armOwn = true; for (u32 c : partCol(CP_ARMR_U)) armOwn = armOwn && (near(c, colOf(M->find("armR")), 70) || near(c, colOf(M->find("foreR")), 70));
  bool ribsOwn = false; for (u32 c : partCol(CP_BODY)) ribsOwn = ribsOwn || near(c, colOf(M->find("body")), 2);
  CHECK(armOwn && ribsOwn, "in its own pictures (the arm %d, the ribs %d)", (int)armOwn, (int)ribsOwn);
  // rags (a pack skin's outer layer, kept apart from the bones' pictures): hung round the bones as the body's outer layer,
  // both sides of it drawn; the bones under it as before. Without one: nothing round the bones.
  {
    std::vector<std::array<std::vector<u32>, 6>> over(M->parts.size());
    for (const char* n : {"head", "body", "armR", "legR"}) for (int f : {0, 1, 4, 5}) {
      auto& pc = over[M->find(n)][f]; pc.assign(32 * 32, 0);
      for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) if ((x / 8 + y / 8) % 2 == 0) pc[(size_t)y * 32 + x] = voxRGBA(70, 90, 110);
    }
    CharacterSpec rs; creatureSkinFromPics(*M, pics, rs.skin, &over); rs.body.bones = true;
    LowPolyBody RB; buildLowPolyBody(rs.skin, rs.body, RB);
    // (every plane of the cloth, drawn full, has its inside: the same corners turned the other way)
    const LowPolyMesh& O = RB.ovl[CP_BODY];
    auto nrm = [&](size_t q) { const vec3 a = O.at(O.md.verts[q * 4]), b = O.at(O.md.verts[q * 4 + 1]), c = O.at(O.md.verts[q * 4 + 2]), d = O.at(O.md.verts[q * 4 + 3]); return glm::cross(b - a, c - a) + glm::cross(c - a, d - a); };
    auto mid = [&](size_t q) { vec3 m(0); for (int k = 0; k < 4; k++) m += O.at(O.md.verts[q * 4 + k]) * 0.25f; return m; };
    size_t cloth = 0, inside = 0;
    for (size_t q = 0; q < O.md.quads(); q++) {
      if ((O.md.verts[q * 4].nao >> 3 & 3) != 3) continue;
      cloth++;
      for (size_t r = 0; r < O.md.quads(); r++) if (r != q && glm::length(mid(r) - mid(q)) < 1e-3f && glm::dot(nrm(r), nrm(q)) < 0) { inside++; break; }
    }
    const bool twoSided = cloth > 20 && inside == cloth;
    const vec2 s = sectionAt(RB, CP_ARMR_U, 20.6f);
    CHECK(twoSided && RB.ovl[CP_ARMR_U].md.quads() > 0 && RB.ovl[CP_LEGR_U].md.quads() > 0 && s.x < 1.9f,
          "rags in the outer layer hang round the bones, both sides drawn (%zu planes on the body), the bones still thin (%.2f)", RB.ovl[CP_BODY].md.quads(), s.x);
    // close on the bones, not a person's clothes: a sleeve round the humerus, the cloth over the rib cage; a hood on the skull
    LowPolyBody RO; RO.pivot[CP_ARMR_U] = RB.pivot[CP_ARMR_U]; RO.base[CP_ARMR_U] = RB.ovl[CP_ARMR_U]; RO.pivot[CP_BODY] = RB.pivot[CP_BODY]; RO.base[CP_BODY] = RB.ovl[CP_BODY];
    const vec2 sl = sectionAt(RO, CP_ARMR_U, 20.6f), ch = sectionAt(RO, CP_BODY, 19.5f), fl = sectionAt(P, CP_ARMR_U, 20.6f);
    CHECK(sl.x > s.x + 0.6f && sl.x < 3.4f && ch.x < 9.f, "close on the bones: a sleeve %.2f px round the bone's %.2f (a person's arm is %.2f), the cloth %.2f over the ribs", sl.x, s.x, fl.x, ch.x);
    CHECK(RB.ovl[CP_HEAD].md.quads() > 0, "a hood over the skull (%zu planes)", RB.ovl[CP_HEAD].md.quads());
    bool bare = true; for (int i = 0; i < CP_COUNT; i++) bare = bare && B.ovl[i].md.quads() == 0;
    CHECK(bare, "without an outer layer, nothing round the bones");
  }
  // every look's skin builds within the budget
  size_t worst = 0;
  for (const char* k : SKELETONS) if (const RigModel* R = rigModel(k)) {
    std::vector<std::array<std::vector<u32>, 6>> pc(R->parts.size());
    for (size_t i = 0; i < R->parts.size(); i++) for (auto& f : pc[i]) f.assign(32 * 32, colOf((int)i));
    SkinImage sk; creatureSkinFromPics(*R, pc, sk); BodyShape bs; bs.bones = true;
    LowPolyBody L; buildLowPolyBody(sk, bs, L); worst = std::max(worst, L.triangles());
  }
  CHECK(worst <= LOWPOLY_TRI_BUDGET, "every look within the budget (the most %zu)", worst);
}

// ------------------------------------------------------------------ worn armour in the low-poly look
static vec2 meshSectionAt(const LowPolyMesh& m, vec3 pivot, float y) {   // sectionAt for a mesh of its own (model px: pivot + part space)
  LowPolyBody B; B.pivot[CP_BODY] = pivot; B.base[CP_BODY] = m;
  return sectionAt(B, CP_BODY, y);
}
static int partIndex(const std::string& n) { for (int i = 0; i < CP_COUNT; i++) if (n == charPartName(i)) return i; return -1; }
static u32 lum(u32 c) { return ((c & 255) * 3 + ((c >> 8) & 255) * 6 + ((c >> 16) & 255)) / 10; }
static void dumpArmour(const TileSet& ts, const char* dir) {   // (dev: DQ_DUMP_ARMOUR=dir: pictures and the helmets' voxels seen from behind)
  for (const char* k : {"gold_chestplate", "diamond_chestplate"}) {
    std::vector<WornArmourGrid> G; wornArmourGrids(k, "", 1, false, ts, G);
    auto R = armourPicture(G, false, false), C = armourPicture(G, false, true);
    savePng(fs::path(dir) / (std::string(k) + "_raw.png"), R->w, R->h, R->px.data()); savePng(fs::path(dir) / (std::string(k) + "_calm.png"), C->w, C->h, C->px.data());
  }
  for (const char* m : {"gravitite", "zanite", "thallasium", "iron", "gold"}) {
    LowPolyArmour L; lowPolyArmour(std::string(m) + "_helmet", "", 0, false, ARMOR_LOWPOLY, ts, L);
    savePng(fs::path(dir) / (std::string(m) + "_pic.png"), L.tex->w, L.tex->h, L.tex->px.data());
    std::vector<WornArmourGrid> G; wornArmourGrids(std::string(m) + "_helmet", "", 0, false, ts, G);
    for (auto& W : G) {
      const ivec3 n = W.g.size; std::vector<u8> img((size_t)n.x * n.y * 4, 0), deep((size_t)n.x * n.y * 4, 0);
      for (int y = 0; y < n.y; y++) for (int x = 0; x < n.x; x++) for (int z = n.z - 1; z >= 0; z--) if (u32 c = W.g.at(x, y, z)) {
        u8* p = &img[((size_t)(n.y - 1 - y) * n.x + x) * 4]; p[0] = c & 255; p[1] = (c >> 8) & 255; p[2] = (c >> 16) & 255; p[3] = 255;
        u8* q = &deep[((size_t)(n.y - 1 - y) * n.x + x) * 4]; q[0] = q[1] = q[2] = (u8)(255 * z / std::max(1, n.z - 1)); q[3] = 255; break;
      }
      savePng(fs::path(dir) / (std::string(m) + "_" + W.part + "_back.png"), n.x, n.y, img.data());
      savePng(fs::path(dir) / (std::string(m) + "_" + W.part + "_backdepth.png"), n.x, n.y, deep.data());
      printf("    %s %s grid %d %d %d lo %.1f %.1f %.1f\n", m, W.part.c_str(), n.x, n.y, n.z, W.lo.x, W.lo.y, W.lo.z);
    }
  }
}
static void checkArmour(const TileSet& ts) {
  printf("worn armour, low-poly\n");
  if (const char* d = std::getenv("DQ_DUMP_ARMOUR")) dumpArmour(ts, d);
  // the projection: a box of red voxels round the head paints the head's faces red and nothing else
  {
    WornArmourGrid W; W.part = "head"; W.lo = vec3(-5, -1, -5); W.g.resize(ivec3(20, 20, 20));
    for (int z = 0; z < 20; z++) for (int y = 0; y < 20; y++) for (int x = 0; x < 20; x++) if (x == 0 || y == 19 || z == 0 || x == 19 || z == 19) W.g.set(x, y, z, voxRGBA(200, 30, 30));
    auto T = armourPicture({W}, false);
    int red = 0, other = 0;
    for (int y = 0; y < T->h; y++) for (int x = 0; x < T->w; x++) { const u8* p = T->at(x, y); if (p[3] < 128) continue; if (x < 32 * ARMOUR_K && y < 16 * ARMOUR_K && p[0] == 200) red++; else other++; }
    CHECK(T->w == 64 * ARMOUR_K && red >= 5 * 64 * ARMOUR_K * ARMOUR_K && other == 0, "the armour's voxels seen from outside paint the head's faces (%d texels) and nothing else (%d)", red, other);
  }
  // every piece the game has, on the shaped body and on the bones
  std::set<std::string> mats;
  for (const ItemDef& d : reg().items) for (const char* sfx : {"_helmet", "_chestplate", "_leggings", "_boots"})
    if (const std::string& k = d.key; k.size() > strlen(sfx) && k.compare(k.size() - strlen(sfx), std::string::npos, sfx) == 0 && k.rfind("mixed_", 0) != 0) mats.insert(k.substr(0, k.size() - strlen(sfx)));
  static const char* SFX[4] = {"_helmet", "_chestplate", "_leggings", "_boots"};
  int pieces = 0, built = 0, painted = 0, flat = 0, inBudget = 0; size_t worst = 0, worstSet = 0; std::string worstKey;
  for (const std::string& m : mats) {
    size_t set = 0;
    for (int slot = 0; slot < 4; slot++) {
      const std::string key = m + SFX[slot];
      if (!reg().item(key)) continue;
      for (int fit : {ARMOR_LOWPOLY, ARMOR_BONES}) {
        pieces++;
        LowPolyArmour L; lowPolyArmour(key, "", slot, false, fit, ts, L);
        if (L.byPart.empty()) { printf("    %s on %s: nothing\n", key.c_str(), fit == ARMOR_BONES ? "bones" : "the body"); continue; }
        built++;
        bool f = true; std::set<u32> cols;
        for (auto& [p, lm] : L.byPart) { for (auto& v : lm.md.verts) f = f && (v.nao & 7) == 6; for (size_t q = 0; q < lm.md.quads(); q++) cols.insert(lowPolyQuadColour(lm, q)); }
        flat += f; painted += cols.size() >= 3;
        inBudget += L.tris() <= ARMOUR_TRI_BUDGET;
        if (L.tris() > worst) { worst = L.tris(); worstKey = key + (fit == ARMOR_BONES ? " (bones)" : ""); }
        if (fit == ARMOR_LOWPOLY) set += L.tris();
      }
    }
    worstSet = std::max(worstSet, set);
  }
  CHECK(pieces >= 200 && built == pieces, "every worn piece (%d of %zu materials, on the body and the bones) is built (%d)", pieces, mats.size(), built);
  CHECK(flat == built && painted == built, "all painted from their pictures in planes (%d flat, %d in their colours)", flat, painted);
  CHECK(inBudget == built && worstSet <= 3 * ARMOUR_TRI_BUDGET, "each within %zu triangles (the most %zu, %s), a whole set within %zu (the most %zu)", ARMOUR_TRI_BUDGET, worst, worstKey.c_str(), 3 * ARMOUR_TRI_BUDGET, worstSet);
  // shaped to the body and close on it: the chestplate's waist under its chest as the body's is, a little proud of the
  // body all round; the helmet over the head; on the bones, close on the bones
  LowPolyBody P; buildLowPolyBody(paintDefaultSkin(), BodyShape(), P);
  LowPolyArmour C, H, G, Bt, CB, GB, BB;
  lowPolyArmour("iron_chestplate", "", 1, false, ARMOR_LOWPOLY, ts, C); lowPolyArmour("iron_helmet", "", 0, false, ARMOR_LOWPOLY, ts, H);
  lowPolyArmour("iron_leggings", "", 2, false, ARMOR_LOWPOLY, ts, G); lowPolyArmour("iron_boots", "", 3, false, ARMOR_LOWPOLY, ts, Bt);
  lowPolyArmour("iron_chestplate", "", 1, false, ARMOR_BONES, ts, CB); lowPolyArmour("iron_leggings", "", 2, false, ARMOR_BONES, ts, GB); lowPolyArmour("iron_boots", "", 3, false, ARMOR_BONES, ts, BB);
  auto sec = [&](const LowPolyArmour& L, int part, float y) { auto it = L.byPart.find(charPartName(part)); return it == L.byPart.end() ? vec2(0) : meshSectionAt(it->second, P.pivot[part], y); };
  const vec2 cw = sec(C, CP_BODY, 15), cc = sec(C, CP_BODY, 19.5f), bw = sectionAt(P, CP_BODY, 15), bc = sectionAt(P, CP_BODY, 19.5f);
  CHECK(cc.x > cw.x + 0.3f && cw.x > bw.x + 0.6f && cw.x < bw.x + 3.f && cc.x > bc.x + 0.6f && cc.x < bc.x + 3.f && cc.y > bc.y + 0.6f && cc.y < bc.y + 3.f,
        "a chestplate shaped to the body: its waist (%.2f) under its chest (%.2f), each a little over the body's (%.2f, %.2f)", cw.x, cc.x, bw.x, bc.x);
  std::set<int> facings;
  if (auto it = C.byPart.find("body"); it != C.byPart.end()) {
    const LowPolyMesh& m = it->second;
    for (size_t q = 0; q + 3 < m.md.verts.size(); q += 4) {
      const vec3 a = m.at(m.md.verts[q]), b = m.at(m.md.verts[q + 1]), c = m.at(m.md.verts[q + 2]);
      vec3 n = glm::cross(b - a, c - a); if (glm::length(n) < 1e-5f || n.z > -0.4f * glm::length(n)) continue;
      n = glm::normalize(n); facings.insert((int)std::lround(n.x * 10) * 1000 + (int)std::lround(n.y * 10) * 10 + (int)std::lround(n.z * 10));
    }
  }
  CHECK(facings.size() >= 5 && facings.size() <= 40, "its front in bevelled planes, not a box's face (%zu ways they face)", facings.size());
  const vec2 ha = sec(H, CP_HEAD, 28), hb = sectionAt(P, CP_HEAD, 28), aa = sec(C, CP_ARMR_U, 20.5f), ab = sectionAt(P, CP_ARMR_U, 20.5f);
  CHECK(ha.x > hb.x + 0.8f && ha.x < hb.x + 2.6f && aa.x > ab.x + 0.6f && aa.x < ab.x + 2.6f, "the helmet (%.2f over the head's %.2f) and the sleeve (%.2f over the arm's %.2f) close over the body", ha.x, hb.x, aa.x, ab.x);
  const vec2 lg = sec(G, CP_LEGR_U, 9), lb = sectionAt(P, CP_LEGR_U, 9), bt = sec(Bt, CP_LEGR_D, 2), bb = sectionAt(P, CP_LEGR_D, 2);
  CHECK(lg.x > lb.x + 0.5f && lg.x < lb.x + 2.f && bt.x > bb.x + 0.8f && bt.x < bb.x + 2.6f && bt.x > lg.x - 0.5f, "leggings (%.2f) and boots (%.2f) over the legs (%.2f, %.2f)", lg.x, bt.x, lb.x, bb.x);
  // on the bones: a vambrace and a greave close on a thin bone, a boot round the bony foot
  SkinImage bs = paintDefaultSkin(); BodyShape bsh; bsh.bones = true;
  LowPolyBody SK; buildLowPolyBody(bs, bsh, SK);
  const vec2 va = sec(CB, CP_ARMR_D, 15.8f), vb = sectionAt(SK, CP_ARMR_D, 15.8f), ga = sec(GB, CP_LEGR_U, 9), gb = sectionAt(SK, CP_LEGR_U, 9);
  CHECK(va.x > vb.x + 0.5f && va.x < 3.f && ga.x > gb.x + 0.5f && ga.x < 3.f, "on the bones: a vambrace (%.2f round the forearm's %.2f) and a greave (%.2f round %.2f), not a person's sleeve (%.2f)", va.x, vb.x, ga.x, gb.x, aa.x);
  {   // a chestplate made for a rib cage (no person's waist and hem: it ends at the lowest ribs), close over the cage; a
      // pauldron capping the shoulder's knob
    float low = 1e9f;
    if (auto it = CB.byPart.find("body"); it != CB.byPart.end()) for (auto& v : it->second.md.verts) low = std::min(low, it->second.at(v).y + SK.pivot[CP_BODY].y);
    vec2 cage(0);   // (the rib cage's width and depth: its ribs from y 16 to 21.5, under the collarbones)
    { vec2 a(1e9f), b(-1e9f); for (auto& v : SK.base[CP_BODY].md.verts) { const vec3 p = modelPos(SK, CP_BODY, SK.base[CP_BODY], v); if (p.y > 16 && p.y < 21.5f) { a = glm::min(a, vec2(p.x, p.z)); b = glm::max(b, vec2(p.x, p.z)); } } cage = b - a; }
    const vec2 cp = sec(CB, CP_BODY, 19.5f);
    CHECK(low > 14.5f && cp.x > cage.x + 0.5f && cp.x < cage.x + 2.5f, "on the bones a chestplate for a rib cage: down to %.2f (the cage's foot), %.2f over the cage's %.2f", low, cp.x, cage.x);
    const vec2 knob = sectionAt(SK, CP_ARMR_U, 23.2f), pk = sec(CB, CP_ARMR_U, 23.2f), ps = sec(CB, CP_ARMR_U, 20.f);
    float top = -1e9f; vec2 topXZ(0);
    if (auto it = CB.byPart.find("armR_u"); it != CB.byPart.end()) for (auto& v : it->second.md.verts) { const vec3 p = it->second.at(v) + SK.pivot[CP_ARMR_U]; if (p.y > top) { top = p.y; topXZ = vec2(p.x, p.z); } }
    CHECK(pk.x > knob.x + 0.6f && pk.x < knob.x + 2.2f && pk.x > ps.x + 0.8f && top > 24.3f, "a pauldron capping the shoulder's knob (%.2f round its %.2f, %.2f below it, its crown at %.2f)", pk.x, knob.x, ps.x, top);
  }
  float toeB = 1e9f, toeA = 1e9f, soleA = 1e9f;
  for (auto& v : SK.base[CP_LEGR_D].md.verts) toeB = std::min(toeB, modelPos(SK, CP_LEGR_D, SK.base[CP_LEGR_D], v).z);
  if (auto it = BB.byPart.find("legR_d"); it != BB.byPart.end()) for (auto& v : it->second.md.verts) { vec3 p = it->second.at(v) + SK.pivot[CP_LEGR_D]; toeA = std::min(toeA, p.z); soleA = std::min(soleA, p.y); }
  CHECK(toeA < toeB - 0.2f && toeA > toeB - 1.5f && soleA < 0.05f && soleA > -0.8f, "a boot round the bony foot: its toe at %.2f past the toes at %.2f, its sole at %.2f", toeA, toeB, soleA);
  // what the 3D sets have standing off the body (crowns, horns, wings, spikes, crests, capes) is there as boxes, painted from
  // the set's own picture; and the pictures flattened onto the shells are calm, not a busy pattern of baked-in shading
  {
    int withExtras = 0, sets = 0, painted = 0, quads = 0;
    for (const char* m : {"iron", "gold", "diamond", "cinderite", "copper", "bronze", "silver", "steel", "mithril", "adamantite", "emerald", "zanite", "gravitite", "thallasium"}) {
      sets++; bool any = false;
      for (int slot = 0; slot < 4; slot++) {
        LowPolyArmour L; lowPolyArmour(std::string(m) + SFX[slot], "", slot, false, ARMOR_LOWPOLY, ts, L);
        for (auto& [p, lm] : L.extras) {
          any = any || lm.md.quads() > 0;
          for (size_t q = 0; q < lm.md.quads(); q++) {
            vec2 c(0); for (int k = 0; k < 4; k++) c += voxelUV(lm.md.verts[q * 4 + k].rgba) * 0.25f;
            quads++; painted += lm.md.tex && lm.md.tex->at((int)c.x, (int)c.y)[3] >= 128;
          }
        }
      }
      withExtras += any;
    }
    LowPolyArmour gh; lowPolyArmour("gold_helmet", "", 0, false, ARMOR_LOWPOLY, ts, gh);
    float top = -1e9f;
    for (auto& [p, lm] : gh.extras) for (auto& v : lm.md.verts) top = std::max(top, lm.at(v).y + 24);
    CHECK(withExtras >= 8 && quads > 0 && painted * 20 >= quads * 11 && top > 33.f, "the sets' extras stand off the armour (%d of %d sets have some; %d of %d of their planes painted; the gold helm's crown to %.2f)", withExtras, sets, painted, quads, top);
    auto busy = [](const VoxelTexture& T) {   // the mean step in lightness from a texel to the next drawn one beside it
      double s = 0; int n = 0;
      for (int y = 0; y < T.h; y++) for (int x = 0; x + 1 < T.w; x++) {
        const u8* a = T.at(x, y); const u8* b = T.at(x + 1, y);
        if (a[3] < 128 || b[3] < 128) continue;
        s += std::fabs((0.3f * a[0] + 0.59f * a[1] + 0.11f * a[2]) - (0.3f * b[0] + 0.59f * b[1] + 0.11f * b[2])); n++;
      }
      return n ? s / n : 0.0;
    };
    double raw = 0, calm = 0;
    for (const char* k : {"gold_chestplate", "diamond_chestplate", "iron_chestplate", "emerald_chestplate"}) {
      std::vector<WornArmourGrid> G; wornArmourGrids(k, "", 1, false, ts, G);
      raw += busy(*armourPicture(G, false, false)); calm += busy(*armourPicture(G, false, true));
    }
    CHECK(calm <= raw * 0.8, "the pictures on the shells calmer than the shading baked into the sets (%.1f against %.1f)", calm / 4, raw / 4);
  }
  // a helmet's cloth (the sets' hoods) in a clear colour: the metal's own hue, or its own red under a grey metal; not a
  // dull mauve (half the red and half a pale metal)
  {
    auto backHsv = [&](const char* item, float& sat, float& hue) {
      LowPolyArmour L; lowPolyArmour(item, "", 0, false, ARMOR_LOWPOLY, ts, L);
      double s = 0, hx = 0, hy = 0; int n = 0;
      for (int y = 8 * ARMOUR_K; y < 16 * ARMOUR_K; y++) for (int x = 24 * ARMOUR_K; x < 32 * ARMOUR_K; x++) {
        const u8* p = L.tex->at(x, y); if (p[3] < 128) continue;
        const float mx = std::max({p[0], p[1], p[2]}) / 255.f, mn = std::min({p[0], p[1], p[2]}) / 255.f, d = mx - mn;
        s += mx > 0 ? d / mx : 0; n++;
        if (d > 0.02f) { float h = mx * 255 == p[0] ? std::fmod((p[1] - p[2]) / 255.f / d + 6, 6.f) : mx * 255 == p[1] ? (p[2] - p[0]) / 255.f / d + 2 : (p[0] - p[1]) / 255.f / d + 4; hx += std::cos(h / 6 * TAU); hy += std::sin(h / 6 * TAU); }
      }
      sat = n ? (float)(s / n) : 0; hue = (float)std::fmod(std::atan2(hy, hx) / TAU + 1, 1.0);
    };
    bool clear = true; std::string what;
    for (const char* m : {"gravitite_helmet", "zanite_helmet", "thallasium_helmet"}) { float s, h; backHsv(m, s, h); clear = clear && s >= 0.38f; what += strFormat(" %s %.2f", m, s); }
    float is, ih; backHsv("iron_helmet", is, ih);
    CHECK(clear && is >= 0.38f && (ih < 0.06f || ih > 0.94f), "helmet hoods in a clear colour (saturation%s; iron's own red %.2f at hue %.2f)", what.c_str(), is, ih);
  }
  // dyed, trimmed and mixed pieces still show what they are
  auto colours = [](const LowPolyArmour& L) { std::vector<u32> c; for (int y = 0; y < L.tex->h; y++) for (int x = 0; x < L.tex->w; x++) { const u8* p = L.tex->at(x, y); if (p[3] >= 128) c.push_back(voxRGBA(p[0], p[1], p[2])); } return c; };
  LowPolyArmour red, plain, trim, mixed;
  lowPolyArmour("leather_chestplate", "CC2020", 1, false, ARMOR_LOWPOLY, ts, red); lowPolyArmour("leather_chestplate", "", 1, false, ARMOR_LOWPOLY, ts, plain);
  lowPolyArmour("iron_chestplate", "|trim:coast:gold", 1, false, ARMOR_LOWPOLY, ts, trim);
  lowPolyArmour("pa:chestplate:gold;iron;gold;iron;gold;iron;gold;iron", "", 1, false, ARMOR_LOWPOLY, ts, mixed);
  int reddish = 0, n = 0; for (u32 c : colours(red)) { n++; reddish += (c & 255) > ((c >> 8) & 255) + 40; }
  int plainRed = 0, pn = 0; for (u32 c : colours(plain)) { pn++; plainRed += (c & 255) > ((c >> 8) & 255) + 40; }
  CHECK(n && reddish * 2 > n && plainRed * 4 < pn, "dyed leather is its dye (%d of %d texels red; undyed %d of %d)", reddish, n, plainRed, pn);
  const std::vector<u32> ti = colours(trim), pl = colours(C);
  std::set<u32> tset(ti.begin(), ti.end()), pset(pl.begin(), pl.end()); int fresh = 0; for (u32 c : tset) fresh += !pset.count(c);
  CHECK(fresh >= 3, "a trim shows on it (%d colours the plain one hasn't)", fresh);
  int gold = 0, grey = 0; for (u32 c : colours(mixed)) { const int r = c & 255, g = (c >> 8) & 255, b = (c >> 16) & 255; if (r > b + 50 && g > b + 25) gold++; else if (std::abs(r - b) < 25) grey++; }
  CHECK(gold > 50 && grey > 50, "a mixed piece shows both its metals (%d gold texels, %d iron)", gold, grey);
  (void)lum;
}

// an outer layer open down a side (a jacket open at the front) has its edges closed back to the body there, not paper-thin
static void checkOpenEdges() {
  printf("open edges of the outer layer\n");
  SkinImage s = paintDefaultSkin();
  const auto R = skinRects(16, 32, 8, 12, 4);
  for (int f = 0; f < 6; f++) for (int y = 0; y < R[f].h; y++) for (int x = 0; x < R[f].w; x++) { u8* p = s.at(R[f].x + x, R[f].y + y); p[0] = 60; p[1] = 70; p[2] = 120; p[3] = 255; }
  for (int y = 1; y < 12; y++) for (int x = 3; x < 5; x++) s.at(R[5].x + x, R[5].y + y)[3] = 0;   // the front open down its middle
  LowPolyBody B; buildLowPolyBody(s, BodyShape(), B);
  const LowPolyMesh& m = B.ovl[CP_BODY];
  int strips = 0; float tall = 0;
  for (size_t q = 0; q + 3 < m.md.verts.size(); q += 4) {
    vec3 c[4]; for (int k = 0; k < 4; k++) c[k] = modelPos(B, CP_BODY, m, m.md.verts[q + k]);
    vec3 n = glm::cross(c[1] - c[0], c[2] - c[0]) + glm::cross(c[2] - c[0], c[3] - c[0]);
    if (glm::length(n) < 1e-5f) continue;
    n = glm::normalize(n);
    const vec3 mid = (c[0] + c[1] + c[2] + c[3]) * 0.25f;
    if (std::fabs(n.x) < 0.8f || mid.z > -1.6f || std::fabs(mid.x) > 1.6f) continue;
    float lo = 1e9f, hi = -1e9f; for (auto& p : c) { lo = std::min(lo, p.y); hi = std::max(hi, p.y); }
    strips++; tall = std::max(tall, hi - lo);
  }
  CHECK(strips >= 2 && tall >= 4.f, "an outer layer open down its front is closed back to the body along the opening (%d edges, the tallest %.2f px)", strips, tall);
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
  CHECK(worst > 800 && worst <= LOWPOLY_TRI_BUDGET, "the biggest villager is %zu triangles", worst);
}

// a hat, hair and a beard are solid pieces round the head, whichever layer of the skin they are painted on
static void paintHead(SkinImage& s, int layer, int face, int x0, int x1, int row0, int row1, u8 r, u8 g, u8 b) {   // rows up from the jaw; face: 0 right 1 front 2 left 3 back 4 top
  const int ox = layer ? 32 : 0;
  for (int row = row0; row <= row1; row++) for (int x = x0; x <= x1; x++) {
    u8* p = face == 4 ? s.at(ox + 8 + x, row) : s.at(ox + face * 8 + x, 8 + 7 - row);
    p[0] = r; p[1] = g; p[2] = b; p[3] = 255;
  }
}
static void checkHeadPieces() {
  printf("hats, hair and beards\n");
  auto bounds = [](const LowPolyBody& B, vec3& lo, vec3& hi) {
    lo = vec3(1e9f); hi = vec3(-1e9f);
    for (auto* m : {&B.base[CP_HEAD], &B.ovl[CP_HEAD]}) for (auto& v : m->md.verts) { vec3 p = modelPos(B, CP_HEAD, *m, v); lo = glm::min(lo, p); hi = glm::max(hi, p); }
  };
  auto beardDepth = [](const LowPolyBody& B) {   // how far in front of the face something hangs below the jaw
    float z = 0; const LowPolyMesh& m = B.ovl[CP_HEAD];
    for (auto& v : m.md.verts) { vec3 p = modelPos(B, CP_HEAD, m, v); if (p.y < 23.5f) z = std::max(z, -4 - p.z); }
    return z;
  };
  for (int layer = 0; layer < 2; layer++) {
    const char* where = layer ? "the outer layer" : "the skin itself";
    // a brown hat (three rows and the top) and a white beard (the chin's three rows)
    SkinImage s = paintDefaultSkin();
    for (int y = 0; y < 16; y++) for (int x = 32; x < 64; x++) s.at(x, y)[3] = 0;
    for (int y = 0; y < 16; y++) for (int x = 0; x < 32; x++) { u8* p = s.at(x, y); p[0] = 224; p[1] = 172; p[2] = 140; p[3] = 255; }
    SkinImage bare = s;
    paintHead(s, layer, 4, 0, 7, 0, 7, 110, 70, 40);
    for (int f = 0; f < 4; f++) paintHead(s, layer, f, 0, 7, 5, 7, 110, 70, 40);
    paintHead(s, layer, 1, 1, 6, 0, 2, 235, 235, 235);
    LowPolyBody B, B0; buildLowPolyBody(s, BodyShape(), B); buildLowPolyBody(bare, BodyShape(), B0);
    vec3 lo, hi, lo0, hi0; bounds(B, lo, hi); bounds(B0, lo0, hi0);
    CHECK(B.hatBrim == 5 && hi.x > 6.2f && lo.x < -6.2f && lo.z < -6.2f && hi.z > 6.2f, "a hat painted on %s has a brim standing out all round (row %d, out to %.2f)", where, B.hatBrim, hi.x);
    CHECK(hi.y > 32.6f && hi.y < 34.5f, "its crown stands over the head (to %.2f)", hi.y);
    CHECK(beardDepth(B) > 0.6f && lo.y < 23.f && lo.y > 19.5f, "a beard painted on %s hangs from the jaw as a wedge (%.2f in front, down to %.2f)", where, beardDepth(B), lo.y);
    CHECK(B0.hatBrim < 0 && hi0.y < 32.05f && lo0.y > 23.95f && B0.ovl[CP_HEAD].md.quads() == 0, "a bare head has neither");
    // the face stays in sight: nothing of the hat or beard in front of its middle rows
    bool clear = true; const LowPolyMesh& m = B.ovl[CP_HEAD];
    for (size_t q = 0; q + 3 < m.md.verts.size(); q += 4) {
      vec3 c(0); for (int k = 0; k < 4; k++) c += modelPos(B, CP_HEAD, m, m.md.verts[q + k]) * 0.25f;
      if (c.z < -4.f && std::fabs(c.x) < 3.f && c.y > 27.5f && c.y < 28.5f) clear = false;
    }
    CHECK(clear, "the face stays in sight between them");
    CHECK(planeCount(B.ovl[CP_HEAD]) <= 90 && B.ovl[CP_HEAD].tris() <= 400, "in a few pieces (%zu planes, %zu triangles)", planeCount(B.ovl[CP_HEAD]), B.ovl[CP_HEAD].tris());
    // hair: the top, the back and the sides all the way down, a fringe two rows deep
    SkinImage h = bare;
    paintHead(h, layer, 4, 0, 7, 0, 7, 90, 50, 30);
    for (int f : {0, 2, 3}) paintHead(h, layer, f, 0, 7, 0, 7, 90, 50, 30);
    paintHead(h, layer, 1, 0, 7, 6, 7, 90, 50, 30);
    LowPolyBody BH; buildLowPolyBody(h, BodyShape(), BH);
    bounds(BH, lo, hi);
    float fringe = 1e9f;
    for (auto& v : BH.ovl[CP_HEAD].md.verts) { vec3 p = modelPos(BH, CP_HEAD, BH.ovl[CP_HEAD], v); if (p.z < -4.2f && p.y < 31.9f) fringe = std::min(fringe, p.y); }
    CHECK(BH.hatBrim < 0 && hi.y > 32.5f && hi.z > 4.6f && hi.x > 4.6f, "hair painted on %s is a cap over the head (up to %.2f, back to %.2f)", where, hi.y, hi.z);
    CHECK(lo.y < 23.f && fringe > 29.5f && fringe < 30.5f, "with locks down the back past the jaw (%.2f) and a fringe over the brow (to %.2f)", lo.y, fringe);
  }
  // a face drawn low (big eyes near the chin, a full row of fringe across where eyes usually are), pink hair over a peach
  // skin close to it: the face is the skin's colour (its hands'), not the hair's. (Kait's skin: her face was read as hair
  // and her chin as a beard, slabs over her face.)
  {
    SkinImage s = paintDefaultSkin();
    for (int y = 0; y < 16; y++) for (int x = 32; x < 64; x++) s.at(x, y)[3] = 0;
    const u8 SK[3] = {252, 208, 194}, HA[3] = {226, 170, 169}, HD[3] = {213, 141, 154}, OL[3] = {199, 134, 152}, EY[3] = {125, 100, 106};
    paintHead(s, 0, 4, 0, 7, 0, 7, HA[0], HA[1], HA[2]);
    for (int f : {0, 2, 3}) paintHead(s, 0, f, 0, 7, 0, 7, HA[0], HA[1], HA[2]);
    paintHead(s, 0, 1, 0, 7, 5, 7, HD[0], HD[1], HD[2]);   // the crown's rows
    paintHead(s, 0, 1, 0, 7, 4, 4, HA[0], HA[1], HA[2]);   // the fringe, a whole row
    paintHead(s, 0, 1, 0, 0, 0, 3, OL[0], OL[1], OL[2]); paintHead(s, 0, 1, 7, 7, 0, 3, OL[0], OL[1], OL[2]);   // hair down the sides
    paintHead(s, 0, 1, 1, 6, 0, 3, SK[0], SK[1], SK[2]);   // the face
    paintHead(s, 0, 1, 1, 2, 2, 3, EY[0], EY[1], EY[2]); paintHead(s, 0, 1, 5, 6, 2, 3, EY[0], EY[1], EY[2]);   // the eyes, low
    for (int y = 28; y < 32; y++) for (int x = 40; x < 56; x++) { u8* p = s.at(x, y); p[0] = SK[0]; p[1] = SK[1]; p[2] = SK[2]; p[3] = 255; }   // the hands
    for (int y = 60; y < 64; y++) for (int x = 32; x < 48; x++) { u8* p = s.at(x, y); p[0] = SK[0]; p[1] = SK[1]; p[2] = SK[2]; p[3] = 255; }
    LowPolyBody B; buildLowPolyBody(s, BodyShape(), B);
    bool clear = true; const LowPolyMesh& m = B.ovl[CP_HEAD];
    for (size_t q = 0; q + 3 < m.md.verts.size(); q += 4) {
      vec3 c(0); for (int k = 0; k < 4; k++) c += modelPos(B, CP_HEAD, m, m.md.verts[q + k]) * 0.25f;
      if (c.z < -4.f && std::fabs(c.x) < 2.5f && c.y > 24.5f && c.y < 27.5f) clear = false;
    }
    CHECK(!B.beard && beardDepth(B) < 0.3f && clear, "a face drawn low under a fringe close to its colour is a face: no beard, nothing over it (beard %d, %.2f in front)", (int)B.beard, beardDepth(B));
  }
}

static int cdistTest(const u8* a, const u8* b) { return std::abs(a[0] - b[0]) + std::abs(a[1] - b[1]) + std::abs(a[2] - b[2]); }
// the blink finds each skin's eyes: where they are, how tall, on which layer, and the lid's colour
static std::string eyeCols(const SkinEyes& E, int r) { std::string o; for (int i = 0; i < 8; i++) if (E.eye[r][i]) o += char('0' + i); return o; }
static void checkEyes() {
  printf("eyes for the blink\n");
  auto put = [](SkinImage& s, int x, int y, const u8* c) { u8* p = s.at(x, y); p[0] = c[0]; p[1] = c[1]; p[2] = c[2]; p[3] = 255; };
  // the default skin: one row of eyes (white and blue), a nose and a mouth under them, brown hair over them
  const SkinImage d = paintDefaultSkin();
  SkinEyes E = findSkinEyes(d);
  CHECK(E.found && E.top == 3 && E.rows == 1 && eyeCols(E, 0) == "1256" && !E.front, "the default skin's eyes: row %d, %d tall, columns %s", E.top, E.rows, E.found ? eyeCols(E, 0).c_str() : "-");
  CHECK(cdistTest(E.lid[1], d.at(9, 10)) < 30, "its lid is the skin over the eye");
  // a hat over it and a white beard under it (the owner's look): still the eye row
  SkinImage hb = d;
  const u8 HAT[3] = {110, 70, 40}, WH[3] = {235, 235, 235};
  for (int x = 8; x < 16; x++) { for (int y = 8; y < 11; y++) put(hb, x, y, HAT); for (int y = 13; y < 16; y++) put(hb, x, y, WH); }
  for (int x = 8; x < 16; x++) for (int y = 0; y < 8; y++) put(hb, x, y, HAT);
  E = findSkinEyes(hb);
  CHECK(E.found && E.top == 3 && E.rows == 1 && eyeCols(E, 0) == "1256", "under a hat, over a beard: row %d, %d tall", E.top, E.rows);
  // big eyes drawn low (two rows), under a fringe row close to the skin's colour: the eyes, and the lid the skin's colour
  SkinImage k = d;
  const u8 SK[3] = {252, 208, 194}, HA[3] = {226, 170, 169}, EY[3] = {125, 100, 106}, IR[3] = {206, 219, 212};
  for (int x = 8; x < 16; x++) { for (int y = 0; y < 8; y++) put(k, x, y, HA); for (int y = 8; y < 16; y++) put(k, x, y, SK); put(k, x, 11, HA); }
  for (int x : {8, 15}) for (int y = 8; y < 16; y++) put(k, x, y, HA);
  for (int x : {9, 10, 13, 14}) { put(k, x, 12, EY); put(k, x, 13, IR); }
  for (int y = 28; y < 32; y++) for (int x = 40; x < 56; x++) put(k, x, y, SK);
  E = findSkinEyes(k);
  CHECK(E.found && E.top == 4 && E.rows == 2 && eyeCols(E, 0) == "1256" && eyeCols(E, 1) == "1256", "big eyes under a fringe: row %d, %d tall", E.top, E.rows);
  CHECK(E.found && cdistTest(E.lid[1], SK) < 30, "their lid is the skin, not the fringe over them");
  // eyes drawn on the outer layer over a plain face: found, the lid in front of that layer
  SkinImage o = d;
  for (int x = 8; x < 16; x++) put(o, x, 11, d.at(8 + 3, 11));
  for (int x : {1, 2, 5, 6}) put(o, 40 + x, 11, d.at(8 + x, 11));
  E = findSkinEyes(o);
  CHECK(E.found && E.top == 3 && E.front, "eyes on the outer layer: row %d, in front %d", E.top, (int)E.front);
  // a face with nothing on it: no eyes
  SkinImage b = d;
  for (int x = 8; x < 16; x++) for (int y = 8; y < 16; y++) put(b, x, y, d.at(12, 14));
  CHECK(!findSkinEyes(b).found, "a blank face has no eyes to blink");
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
  checkBones();
  checkOpenEdges();
  checkVillagers();
  checkHeadPieces();
  checkEyes();
  {   // a slim skin worn as "#classic" (the editor saved it with Classic chosen) keeps its slim arms: as classic arms its
      // empty strips were drawn, black stripes down each arm (Kait's). "#slim" on a classic skin is still the wearer's
    std::error_code ec; fs::create_directories(skinsDir(), ec);
    SkinImage sl = paintDefaultSkin(); skinConvertArms(sl, true); sl.slim = true;
    const bool saved = saveSkinPng(skinsDir() / "t_slim.png", sl) && saveSkinPng(skinsDir() / "t_classic.png", paintDefaultSkin());
    CHECK(saved && resolveCharacter("t_slim.png#classic")->skin.slim && resolveCharacter("t_slim.png")->skin.slim,
          "a slim skin worn as classic keeps its slim arms");
    CHECK(resolveCharacter("t_classic.png#slim")->skin.slim && !resolveCharacter("t_classic.png#classic")->skin.slim, "the arms asked for on a classic skin are kept");
  }
  // the budget's case: the whole outer layer on, a checker of two colours; and the worst there is: that layer full of holes
  SkinImage full = paintDefaultSkin(), holes = full;
  for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) if (!skinIsBasePixel(x, y)) {
    for (SkinImage* im : {&full, &holes}) { u8* p = im->at(x, y); p[0] = (x + y) & 1 ? 200 : 40; p[1] = 90; p[2] = 60; p[3] = 255; }
    if ((x + y) % 3 == 0) holes.at(x, y)[3] = 0;
  }
  { TileSet ts; if (!loadBuiltinTiles(ts)) CHECK(false, "the built-in tiles load"); applyResourcePack(ts, ""); checkArmour(ts); }
  checkSkin("a full outer layer", full);
  checkSkin("an outer layer full of holes", holes, LOWPOLY_TRI_MAX);
  printf("%d passed, %d failed\n", passes, fails);
  return fails;
}
