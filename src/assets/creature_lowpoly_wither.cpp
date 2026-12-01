// assets/creature_lowpoly_wither.cpp — the wither and its storm in the low-poly look (see creature_lowpoly_monsters.h).
// The wither: three skulls (the big one in the middle, a smaller one at each end of the shoulders), each rounded over its
// crown with its jaw narrower under its face; a collarbone bar thickening to its middle; a spine of knobbed vertebrae;
// ribs curving forward round it; a tail of vertebrae tapering to a point. Its pieces are cut from the model's own
// picture, so each is painted from it. Its empty voxel lists (the pivots its storm grows from) draw nothing in either
// look. The storm: see shapeStorm.
#include "assets/creature_lowpoly_monsters.h"
#include <cmath>
#include <algorithm>

namespace dq::lpc::mon {
namespace {

void skull(Part& P) {
  const vec3 h = half(P);
  Loft L = sm::loftOf(2, {{0, 0.97f, 0.97f, 0, 0, 1, 0.84f}, {0.15f, 1, 1, 0, 0, 1, 0.84f}, {0.8f, 1, 1, 0, 0, 1, 0.92f}, {1, 0.86f, 0.9f}}, h.x * 0.36f, h.y * 0.36f);
  L.dome[1] = h.z * 0.25f;
  P.loft(L);
}
// vertebrae down a bone: knobs and waists by turns, n of them, narrowing toward `tipEnd` (0 or 1: that end of the axis;
// -1 none)
void vertebrae(Part& P, int axis, int n, int tipEnd) {
  const vec3 h = half(P);
  const int u = axis == 0 ? 2 : 0, v = axis == 1 ? 2 : 1;
  std::vector<Key> K;
  for (int i = 0; i <= 2 * n; i++) {
    const float t = i / (2.f * n), taper = tipEnd < 0 ? 1 : 1 - 0.65f * (tipEnd ? t : 1 - t);
    const float k = (i & 1 ? 1.0f : 0.72f) * taper;
    K.push_back({t, k, k});
  }
  Loft L = sm::loftOf(axis, K, h[u] * 0.42f, h[v] * 0.42f);
  L.dome[0] = L.dome[1] = 0.25f;
  P.loft(L);
}
// a rib across the spine, curving forward (-z) round it at both ends, thinner there
void rib(Part& P) {
  const vec3 h = half(P);
  std::vector<Key> K;
  for (int i = 0; i <= 6; i++) {
    const float t = i / 6.f, s = 2 * t - 1, w = 1 - 0.3f * s * s;
    K.push_back({t, w, w, -1.8f * s * s + 0.5f, 0});   // (axis x: u is z)
  }
  P.loft(sm::loftOf(0, K, h.z * 0.4f, h.y * 0.4f));
}

void shapeWither(Build& B) {
  for (const char* n : {"head", "headR", "headL", "center_head", "right_head", "left_head"}) if (Part* P = B.part(n)) skull(*P);
  if (Part* P = B.part("shoulders")) {   // the collarbone: thick in the middle, rounded to its ends
    const vec3 h = half(*P);
    Loft L = sm::loftOf(0, {{0, 0.7f, 0.75f}, {0.12f, 0.95f, 0.95f}, {0.5f, 1.08f, 1.1f}, {0.88f, 0.95f, 0.95f}, {1, 0.7f, 0.75f}}, h.z * 0.4f, h.y * 0.4f);
    L.dome[0] = L.dome[1] = 0.4f;
    P->loft(L);
  }
  if (Part* P = B.part("ribcage")) vertebrae(*P, 1, 4, -1);
  for (const char* n : {"ribcage#1", "ribcage#2", "ribcage#3"}) if (Part* P = B.part(n)) rib(*P);
  if (Part* P = B.part("tail")) vertebrae(*P, 1, 3, std::fabs(P->mn.y) > std::fabs(P->mx.y) ? 0 : 1);
}

void tooth(Part& P, float dir) {   // a fang from its root on the jaw to a point (dir: -1 down from the upper jaw, +1 up)
  const vec3 c = mid(P), h = half(P);
  const float root = dir < 0 ? P.mx.y : P.mn.y, tip = dir < 0 ? P.mn.y - h.y * 0.4f : P.mx.y + h.y * 0.4f;
  const u32 col = P.mean();
  P.tube({{vec3(c.x, root - dir * 0.3f, c.z), vec3(1, 0, 0), h.x, h.z, col}, {vec3(c.x, (root + tip) * 0.5f, c.z), vec3(1, 0, 0), h.x * 0.6f, h.z * 0.6f, shadeCol(col, 0.94f)},
          {vec3(c.x, tip, c.z), vec3(1, 0, 0), 0.08f, 0.08f, shadeCol(col, 0.9f)}}, 4, true, false);
}
void segment(Part& P) {   // a tentacle's segment, rounded, narrowing from its root (at its pivot) to its far end
  const vec3 h = half(P);
  const int a = longAxis(P.mx - P.mn), u = a == 0 ? 2 : 0, v = a == 1 ? 2 : 1;
  const bool far = std::fabs(P.mx[a]) >= std::fabs(P.mn[a]);
  const float end = h[u] < 2.5f ? 0.3f : 0.82f;   // (the last one to a point)
  std::vector<Key> K = {{0, end, end}, {0.5f, 0.95f, 0.95f}, {1, 1.02f, 1.02f}};
  Loft L = sm::loftOf(a, far ? sm::flipped(K) : K, h[u] * 0.42f, h[v] * 0.42f);
  L.dome[far ? 1 : 0] = h[u] * 0.3f;
  P.loft(L);
}
// a great body given as a voxel list (the storm's mass): a smooth faceted skin over its voxels, one corner where each
// cube of eight neighbouring voxels' middles has some in and some out (at the middle of the edges it crosses), and a
// four-sided facet across every face between a voxel and an empty neighbour, in that voxel's colour
void hull(Part& P) {
  const json& V = P.rig().vox;
  const json n = V.value("n", json());
  if (!n.is_array() || n.size() != 3 || !V.contains("c")) return;
  const ivec3 dim(n[0].get<int>(), n[1].get<int>(), n[2].get<int>());
  if (dim.x < 1 || dim.y < 1 || dim.z < 1 || (size_t)dim.x * dim.y * dim.z > 4000000) return;
  std::vector<u32> g((size_t)dim.x * dim.y * dim.z, 0);
  auto idx = [&](int x, int y, int z) { return ((size_t)z * dim.y + y) * dim.x + x; };
  for (auto& c : V["c"]) {
    if (!c.is_array() || c.size() < 7) continue;
    const int x0 = c[0], y0 = c[1], z0 = c[2], w = c[3], h = c[4], d = c[5]; const u32 rgb = c[6].get<u32>();
    const u32 col = voxRGBA((int)((rgb >> 16) & 255), (int)((rgb >> 8) & 255), (int)(rgb & 255));
    for (int z = std::max(0, z0); z < std::min(dim.z, z0 + d); z++) for (int y = std::max(0, y0); y < std::min(dim.y, y0 + h); y++)
      for (int x = std::max(0, x0); x < std::min(dim.x, x0 + w); x++) g[idx(x, y, z)] = col;
  }
  auto at = [&](int x, int y, int z) -> u32 { return x < 0 || y < 0 || z < 0 || x >= dim.x || y >= dim.y || z >= dim.z ? 0 : g[idx(x, y, z)]; };
  const vec3 s = (P.mx - P.mn) / vec3(dim);   // (a voxel's size, model pixels; voxel x from P.mn + x * s)
  auto mid = [&](int x, int y, int z) { return P.mn + (vec3(x, y, z) + 0.5f) * s; };
  // the corners: cube (i, j, k) has the voxels i..i+1, j..j+1, k..k+1 at its corners (-1 .. dim-1: one all round outside)
  const ivec3 cd = dim + ivec3(1);
  std::vector<vec3> corner((size_t)cd.x * cd.y * cd.z, vec3(0));
  auto cidx = [&](int i, int j, int k) { return ((size_t)(k + 1) * cd.y + (j + 1)) * cd.x + (i + 1); };
  for (int k = -1; k < dim.z; k++) for (int j = -1; j < dim.y; j++) for (int i = -1; i < dim.x; i++) {
    vec3 sum(0); int cnt = 0;
    for (int e = 0; e < 12; e++) {   // the cube's twelve edges: where one end is in and the other out
      const int ax = e / 4, b = e % 4;
      ivec3 a(i, j, k); a[(ax + 1) % 3] += b & 1; a[(ax + 2) % 3] += b >> 1;
      ivec3 c = a; c[ax] += 1;
      if ((at(a.x, a.y, a.z) != 0) != (at(c.x, c.y, c.z) != 0)) { sum += (mid(a.x, a.y, a.z) + mid(c.x, c.y, c.z)) * 0.5f; cnt++; }
    }
    corner[cidx(i, j, k)] = cnt ? sum / (float)cnt : mid(i, j, k) + s * 0.5f;
  }
  for (int z = 0; z < dim.z; z++) for (int y = 0; y < dim.y; y++) for (int x = 0; x < dim.x; x++) {
    const u32 c = at(x, y, z);
    if (!c) continue;
    for (int ax = 0; ax < 3; ax++) for (int sg : {-1, 1}) {
      ivec3 o(x, y, z); o[ax] += sg;
      if (at(o.x, o.y, o.z)) continue;
      // the four cubes round the edge between this voxel's middle and its empty neighbour's
      const int u = (ax + 1) % 3, v = (ax + 2) % 3, base = sg > 0 ? 0 : -1;
      vec3 q[4];
      const int du[4] = {-1, 0, 0, -1}, dv[4] = {-1, -1, 0, 0};
      for (int m = 0; m < 4; m++) { ivec3 cc(x, y, z); cc[ax] += base; cc[u] += du[m]; cc[v] += dv[m]; q[m] = corner[cidx(cc.x, cc.y, cc.z)]; }
      vec3 out(0); out[ax] = (float)sg;
      P.flat(q, c, out);
    }
  }
}

// The storm (every stage of it): the wither's skulls, spine and ribs where a stage still has them; its heads' jaws
// rounded, their teeth pointed fangs; its tentacles chains of rounded segments, each narrowing to the next, the last to a
// point; the lumps of flesh it grows rounded; its great body of voxels a smooth faceted skin in their colours (hull). The
// command block caged in its ribs is a real block in both looks.
void shapeStorm(Build& B) {
  for (const RigPart& r : B.M.parts) {
    if (r.vox.is_object() && r.vox.contains("c") && !r.vox["c"].empty()) { if (Part* P = B.part(r.name)) hull(*P); continue; }
    if (r.vox.is_object() || r.vox.is_array() || !r.item.empty() || B.isShaped(B.M.find(r.name))) continue;
    Part* P = B.part(r.name);
    if (!P) continue;
    const std::string& n = r.name;
    if (n.find("Teeth") != std::string::npos) tooth(*P, n.find("upper") != std::string::npos ? -1.f : 1.f);
    else if (n.find("/segment") != std::string::npos) segment(*P);
    else if (n == "center_head" || n == "right_head" || n == "left_head" || n == "head" || n == "headR" || n == "headL") skull(*P);
    else if (n == "ribcage") vertebrae(*P, 1, 4, -1);
    else if (starts(n, "ribcage#")) rib(*P);
    else if (n == "tail") vertebrae(*P, 1, 3, std::fabs(P->mn.y) > std::fabs(P->mx.y) ? 0 : 1);
    else if (n == "shoulders") { Lump s; s.axis = 0; s.bev = 0.4f; s.ends = 0.72f; s.dome = 0.1f; lump(*P, s); }
    else if (starts(n, "mass")) { Lump s; s.bev = 0.5f; s.ends = 0.8f; s.dome = 0.25f; s.puff = std::min({half(*P).x, half(*P).y, half(*P).z}) * 0.1f; lump(*P, s); }   // (a lump of its flesh)
    else { Lump s; s.bev = 0.3f; s.ends = 0.92f; s.dome = 0.1f; lump(*P, s); }   // (a jaw, its ribs' growth)
  }
}

} // namespace

void witherSpecies(std::vector<Species>& out) {
  out.push_back(sm::on("wither", "wither", 1490, shapeWither));
  // (budgets about 10% over each stage's now: the skin over its great body (as many facets as its voxels' faces), its
  // tentacles' segments and its heads' teeth are most of it)
  const std::pair<const char*, size_t> storm[] = {{"wither_storm", 15700}, {"wither_storm_p0", 2900}, {"wither_storm_p1", 6600}, {"wither_storm_p2", 10300},
                                                  {"wither_storm_p3", 14200}, {"wither_storm_p5", 32200}};
  for (auto& [k, n] : storm) out.push_back(sm::on("wither_storm", k, n, shapeStorm));
}

} // namespace dq::lpc::mon
