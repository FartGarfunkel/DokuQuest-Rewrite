// tools/test/lowpoly_test.cpp — headless checks for the low-poly character body (assets/char_lowpoly): the ten parts
// with the voxel body's pivots, the triangle budget, the skin's face on the head pixel for pixel, the same height as
// the voxel body, hands and boots found from the skin. No GL. Run: ./build/test_lowpoly (exit code = failures)
#include "assets/char_lowpoly.h"
#include "assets/skin.h"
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
  CHECK(B.headScale > 1.f && B.headScale <= 1.25f, "the head is a little bigger (%.2f)", B.headScale);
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
}

int main() {
  checkSkin("the default skin", paintDefaultSkin());
  SkinImage slim = paintDefaultSkin(); skinConvertArms(slim, true); slim.slim = true;
  checkSkin("slim arms", slim);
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
