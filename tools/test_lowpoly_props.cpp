// tools/test_lowpoly_props.cpp — the low-poly props (assets/prop_lowpoly.h): every one builds, within its triangle budget,
// and fills its own cell (one block across, its foot on the floor); every block that names a prop names a real one; the
// kit's fittings name theirs. No GL: the models as built.
#include "core/init.h"
#include "core/registry.h"
#include "assets/tileset.h"
#include "assets/item_models.h"
#include "assets/prop_lowpoly.h"
#include "world/placement.h"
#include "gen/canopy_bay.h"
#include <cstdio>
#include <set>
#include <string>

using namespace dq;
static int passes = 0, fails = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }

int main(int argc, char** argv) {
  CoreOptions co; co.server = true; co.userDirOverride = "build/scratch/dq-test-props";
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) co.userDirOverride = argv[++i];
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  const Registry& R = reg();
  TileSet ts;
  check(loadBuiltinTiles(ts), "the built-in tiles load");

  std::set<std::string> names(propNames().begin(), propNames().end());
  for (const std::string& n : propNames()) {
    VoxelModel m;
    const bool ok = buildProp(n, ts, m);
    check(ok && !m.data.verts.empty(), n + ": builds");
    if (!ok || m.data.verts.empty()) continue;
    const size_t tris = m.data.quads() * 2;
    check(tris <= propBudget(n), n + ": " + std::to_string(tris) + " triangles, within " + std::to_string(propBudget(n)));
    vec3 lo(1e9f), hi(-1e9f);
    for (auto& v : m.data.verts) { const vec3 p = m.frame.toModel(vec3(v.x, v.y, v.z)); lo = glm::min(lo, p); hi = glm::max(hi, p); }
    const float e = 0.02f;
    vec3 blo, bhi; propBounds(n, blo, bhi);
    check(lo.x >= blo.x - e && lo.z >= blo.z - e && hi.x <= bhi.x + e && hi.z <= bhi.z + e && hi.y <= bhi.y + e,
          n + ": within its cell (" + std::to_string(lo.x) + ".." + std::to_string(hi.x) + ", " + std::to_string(lo.z) + ".." + std::to_string(hi.z) + ", top " + std::to_string(hi.y) + ")");
    if (!propOnWall(n)) check(std::fabs(lo.y + 0.5f) <= e, n + ": stands on the floor (foot " + std::to_string(lo.y) + ")");
    check(propKey("prop:" + n), n + ": its item model key");
    int flatFaces = 0;   // painted from the ship's pictures: only its lights (glowing) and its glass are a plain colour
    for (size_t q = 0; q + 3 < m.data.verts.size(); q += 4) {
      const auto& v = m.data.verts[q]; const u8 a = (u8)(v.rgba >> 24);
      if ((v.nao & 7) != VOXEL_FACE_TEX && a != VOXEL_GLOW && a != VOXEL_GLASS) flatFaces++;
    }
    check(flatFaces == 0, n + ": painted, no flat faces but its lights and glass (" + std::to_string(flatFaces) + " flat)");
  }
  int named = 0;
  for (size_t i = 1; i < R.blocks.size(); i++) {
    const std::string p = R.blocks[i].str("lowpoly");
    if (p.empty()) continue;
    named++;
    check(names.count(p) > 0, R.blocks[i].key + ": its prop " + p + " is one");
  }
  for (auto [k, p] : std::vector<std::pair<const char*, const char*>>{{"sk_captain_seat", "captain_seat"}, {"sk_crew_seat", "crew_seat"}, {"sk_helm_console", "helm_console"}, {"sk_cargo_crate", "cargo_crate"}, {"sk_bunk", "bunk_foot"}, {"sk_bunk_top", "bunk_top_foot"}, {"sk_kit_locker", "kit_locker"}})
    check(R.blockId(k) && R.block(R.blockId(k)).str("lowpoly") == p, std::string(k) + ": drawn as the prop " + p);
  for (auto [k, p] : std::vector<std::pair<const char*, const char*>>{{"sk_bunk", "bunk_head"}, {"sk_bunk_top", "bunk_top_head"}})   // (a bed's head half)
    check(R.blockId(k) && R.block(R.blockId(k)).str("lowpolyHead") == p && names.count(p), std::string(k) + ": its head half drawn as the prop " + p);
  check(named >= 6, "blocks are drawn as props (" + std::to_string(named) + ")");
  // a bunk's berths: each mattress's top where you lie and stand on it (a bed's height, nine sixteenths up its cell); its
  // item the whole bunk bed
  for (const char* n : {"bunk_foot", "bunk_head", "bunk_top_foot", "bunk_top_head"}) {
    VoxelModel m;
    if (!buildProp(n, ts, m)) continue;
    // what you lie on: a look straight down the berth's middle (x 0, z 0.1) from under the berth over it hits it first
    float top = -1;
    const vec2 at(0.f, 0.1f);
    for (size_t q = 0; q + 3 < m.data.verts.size(); q += 4) for (int t = 0; t < 2; t++) {
      vec3 P[3];
      const int I[2][3] = {{0, 1, 2}, {0, 2, 3}};
      for (int k = 0; k < 3; k++) { auto& v = m.data.verts[q + I[t][k]]; P[k] = m.frame.toModel(vec3(v.x, v.y, v.z)); }
      const vec2 a(P[0].x, P[0].z), b(P[1].x, P[1].z), c(P[2].x, P[2].z);
      const float d = (b.y - c.y) * (a.x - c.x) + (c.x - b.x) * (a.y - c.y);
      if (std::fabs(d) < 1e-9f) continue;
      const float l0 = ((b.y - c.y) * (at.x - c.x) + (c.x - b.x) * (at.y - c.y)) / d, l1 = ((c.y - a.y) * (at.x - c.x) + (a.x - c.x) * (at.y - c.y)) / d, l2 = 1 - l0 - l1;
      if (l0 < 0 || l1 < 0 || l2 < 0) continue;
      const float y = l0 * P[0].y + l1 * P[1].y + l2 * P[2].y;
      if (y < 0.3f) top = std::max(top, y);   // (under the next berth's deck, for the lower)
    }
    check(std::fabs(top - 0.0625f) < 0.025f, std::string(n) + ": its mattress at the bed's height (" + std::to_string(top + 0.5f) + " up its cell, want 0.5625)");
  }
  check(R.blockId("sk_bunk") && R.block(R.blockId("sk_bunk")).str("lowpolyItem") == "bunk_item" && names.count("bunk_item"), "sk_bunk: its item is the whole bunk bed");

  // ---- the canopy bay (gen/canopy_bay.h), the glass nose of the cockpit's tube: from the captain's seat (eyes 1.2 over
  // the deck, 2.5 back from the sill, looking straight out) glass fills at least 40% of the screen at a 70-degree field of
  // view (16:9): each of the screen's points sees glass first, not a strut or the ledge (the tube's own glass walls
  // behind the bay's cheeks counted as the glass they are)
  {
    VoxelModel m;
    const bool ok = buildProp("canopy_bay", ts, m);
    check(ok, "canopy_bay: builds");
    if (ok) {
      struct Tri { vec3 a, b, c; bool glass; };
      std::vector<Tri> T;
      int amberBars = 0, azureBars = 0;
      for (size_t q = 0; q + 3 < m.data.verts.size(); q += 4) {
        vec3 P[4];
        for (int k = 0; k < 4; k++) { auto& v = m.data.verts[q + k]; P[k] = m.frame.toModel(vec3(v.x, v.y, v.z)); }
        const u32 c = m.data.verts[q].rgba; const u8 a = (u8)(c >> 24);
        const bool glass = (m.data.verts[q].nao & 7) != VOXEL_FACE_TEX && a == VOXEL_GLASS;
        if ((m.data.verts[q].nao & 7) != VOXEL_FACE_TEX && a == VOXEL_GLOW) { if ((c & 255) > 200 && ((c >> 16) & 255) < 140) amberBars++; else if (((c >> 16) & 255) > 200) azureBars++; }
        T.push_back({P[0], P[1], P[2], glass}); T.push_back({P[0], P[2], P[3], glass});
      }
      for (float s : {-1.f, 1.f}) {   // (the tube's glass walls behind the cheeks: the cells at x +-2, deck to roof)
        const float x = s * bay::HALF_OUT, za = bay::CHEEK_BACK, zb = 5.5f, ya = -0.5f, yb = 3.5f;
        T.push_back({vec3(x, ya, za), vec3(x, yb, za), vec3(x, yb, zb), true}); T.push_back({vec3(x, ya, za), vec3(x, yb, zb), vec3(x, ya, zb), true});
      }
      const vec3 eye(0.f, 1.2f - 0.5f, 2.5f);
      const int W = 160, H = 90; const float th = std::tan(glm::radians(35.f)), tw = th * 16.f / 9.f;
      int seen = 0;
      for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) {
        const vec3 d = glm::normalize(vec3(((i + 0.5f) / W * 2 - 1) * tw, (1 - (j + 0.5f) / H * 2) * th, -1.f));
        float best = 1e9f; bool g = false;
        for (const Tri& t : T) {   // (Moller-Trumbore)
          const vec3 e1 = t.b - t.a, e2 = t.c - t.a, pv = glm::cross(d, e2); const float det = glm::dot(e1, pv);
          if (std::fabs(det) < 1e-9f) continue;
          const vec3 tv = eye - t.a; const float u = glm::dot(tv, pv) / det; if (u < 0 || u > 1) continue;
          const vec3 qv = glm::cross(tv, e1); const float v = glm::dot(d, qv) / det; if (v < 0 || u + v > 1) continue;
          const float s = glm::dot(e2, qv) / det;
          if (s > 1e-4f && s < best) { best = s; g = t.glass; }
        }
        seen += g;
      }
      const float share = (float)seen / (W * H);
      check(share >= 0.40f, "canopy_bay: glass fills " + std::to_string((int)std::lround(share * 100)) + "% of the screen from the captain's seat (at least 40%)");
      check(amberBars >= 2 && azureBars >= 2, "canopy_bay: its struts' bars in pairs, amber and azure (" + std::to_string(amberBars) + " amber planes, " + std::to_string(azureBars) + " azure)");
    }
  }

  // ---- where a prop is drawn in its cell: as the mesher places a model block (world/placement.h, the slab sink)
  {
    auto apply = [](const mat4& m, vec3 p) { return vec3(m * vec4(p, 1)); };
    auto near = [](vec3 a, vec3 b) { return glm::distance(a, b) < 1e-4f; };
    const vec3 foot(0, -0.5f, 0), back(0, -0.5f, -0.5f);
    check(near(apply(propCellMatrix(nullptr, 0, 0), foot), vec3(0.5f, 0, 0.5f)), "a prop's foot on its cell's floor, in the middle");
    check(near(apply(propCellMatrix(nullptr, 0, 1), back), vec3(1.f, 0, 0.5f)) && near(apply(propCellMatrix(nullptr, 0, 3), back), vec3(0.f, 0, 0.5f)),
          "turned as its block: its back toward +x at meta 1, -x at 3");
    check(near(apply(propCellMatrix(nullptr, -8, 0), foot), vec3(0.5f, -0.5f, 0.5f)), "on a bottom slab: sunk half a block, onto it");
    // set down by hand: an offset toward where it was aimed, an extra turn, on a Smooth world a height and a lean. Every
    // point of the model goes where the mesher would put it (its boxes drawn square in the cell, then placeRecPoint)
    PlaceRec r; r.dx = 5; r.dz = -3; r.yaw = 3; r.dy = 2; r.tiltX = 6; r.tiltZ = -4;
    bool same = true; float worst = 0;
    for (u8 meta = 0; meta < 4; meta++) for (int sink : {0, -8}) for (vec3 p : {foot, back, vec3(0.3f, 0.2f, -0.4f), vec3(-0.45f, 0.45f, 0.45f)}) {
      vec3 sq = apply(propCellMatrix(nullptr, sink, meta), p);   // (square in its cell)
      placeRecPoint(r, sq.x, sq.y, sq.z);
      const vec3 got = apply(propCellMatrix(&r, sink, meta), p);
      worst = std::max(worst, glm::distance(got, sq));
      same &= near(got, sq);
    }
    check(same, "set down by hand (offset, turn, height and lean): drawn where the mesher puts a model block (" + std::to_string(worst) + " off at worst)");
    check(near(apply(propCellMatrix(&r, 0, 0), foot), vec3(0.5f + 5 / 16.f, 2 / 16.f, 0.5f - 3 / 16.f)), "... its foot where it was aimed, at its height");
  }
  printf("%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
