// tools/test/lowpoly_test.cpp — headless checks for the low-poly character body (assets/char_lowpoly): the ten parts
// with the voxel body's pivots, the triangle budget, few big planes a part, the skin's face on the head texel for texel,
// a hat, hair and a beard built as solid pieces, the same height as
// the voxel body, hands and boots found from the skin; its sculpt (big planes, a waist, a hem, arms held out); the
// first-person arm made from it; every ghoul, husk and drowned look and the villagers on it in their own colours.
// No GL. Run: ./build/test_lowpoly [--userdir dir] (exit code = failures)
#include "assets/char_lowpoly.h"
#include "assets/skin.h"
#include "assets/char_creator.h"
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
  checkSkin("a full outer layer", full);
  checkSkin("an outer layer full of holes", holes, LOWPOLY_TRI_MAX);
  printf("%d passed, %d failed\n", passes, fails);
  return fails;
}
