// assets/creature_lowpoly_import.cpp — the creatures of the creature import (data/local_models: rig "beast", and the
// bosses' "geo") in the low-poly look, kept the creature their cubed model is: every part the same bone (its pivot, its
// size, its turn, its animation), its voxels found again as the few boxes it was built from (the biggest first), each
// box chamfered and rounded, the part's main box tapered where the part is a limb, a tail, a neck, a beak, a horn or a
// fin, and painted from the cubed model's own colours (each side's picture is what its voxels show on that side: its
// eyes, beak, spots and stripes where they were). Stray single voxels are left out; nothing is invented.
#include "assets/creature_lowpoly_small.h"
#include <cmath>
#include <algorithm>
#include <cctype>

namespace dq::lpc {
namespace {

constexpr int PICS = 32;   // (a face picture's side: creature_lowpoly.cpp PIC)

struct Grid {
  ivec3 n{0};
  std::vector<u32> c;   // 0 empty
  u32 at(int x, int y, int z) const { return x < 0 || y < 0 || z < 0 || x >= n.x || y >= n.y || z >= n.z ? 0 : c[((size_t)z * n.y + y) * n.x + x]; }
};
bool gridOf(const RigPart& p, Grid& g) {
  if (!p.vox.is_object() || !p.vox.contains("n") || !p.vox.contains("c") || !p.vox["c"].is_array() || p.vox["c"].empty()) return false;
  const json& n = p.vox["n"];
  if (!n.is_array() || n.size() != 3) return false;
  g.n = glm::max(ivec3(n[0].get<int>(), n[1].get<int>(), n[2].get<int>()), ivec3(1));
  if ((size_t)g.n.x * g.n.y * g.n.z > 6000000) return false;
  g.c.assign((size_t)g.n.x * g.n.y * g.n.z, 0);
  for (auto& e : p.vox["c"]) {
    if (!e.is_array() || e.size() < 7) continue;
    const int x0 = e[0], y0 = e[1], z0 = e[2], w = e[3], h = e[4], d = e[5];
    const u32 rgb = e[6].get<u32>(), v = voxRGBA((int)((rgb >> 16) & 255), (int)((rgb >> 8) & 255), (int)(rgb & 255));
    for (int z = std::max(0, z0); z < std::min(g.n.z, z0 + d); z++) for (int y = std::max(0, y0); y < std::min(g.n.y, y0 + h); y++)
      for (int x = std::max(0, x0); x < std::min(g.n.x, x0 + w); x++) g.c[((size_t)z * g.n.y + y) * g.n.x + x] = v;
  }
  // the cubed model's boxes are painted shells (only their skin is voxels): what no air from outside reaches is their
  // inside, filled, so a body is found as the one solid box it was built as (found as six thin plates, it was only
  // bevelled at their edges and stayed a cube). The pictures read the outside, so they don't change.
  {
    const ivec3 n = g.n; const size_t N = g.c.size();
    std::vector<u8> out(N, 0); std::vector<int> st;
    auto id = [&](int x, int y, int z) { return ((size_t)z * n.y + y) * n.x + x; };
    for (int z = 0; z < n.z; z++) for (int y = 0; y < n.y; y++) for (int x = 0; x < n.x; x++)
      if ((x == 0 || y == 0 || z == 0 || x == n.x - 1 || y == n.y - 1 || z == n.z - 1) && !g.c[id(x, y, z)]) { out[id(x, y, z)] = 1; st.push_back((int)id(x, y, z)); }
    while (!st.empty()) {
      const int i = st.back(); st.pop_back();
      const int x = i % n.x, y = (i / n.x) % n.y, z = i / (n.x * n.y);
      const int nb[6][3] = {{x + 1, y, z}, {x - 1, y, z}, {x, y + 1, z}, {x, y - 1, z}, {x, y, z + 1}, {x, y, z - 1}};
      for (auto& q : nb) {
        if (q[0] < 0 || q[1] < 0 || q[2] < 0 || q[0] >= n.x || q[1] >= n.y || q[2] >= n.z) continue;
        const size_t j = id(q[0], q[1], q[2]);
        if (!out[j] && !g.c[j]) { out[j] = 1; st.push_back((int)j); }
      }
    }
    for (size_t i = 0; i < N; i++) if (!g.c[i] && !out[i]) g.c[i] = voxRGBA(128, 128, 128);   // (inside: never seen)
  }
  return true;
}

// the six pictures of a part as its cubed model shows it: on each side, the colour of the first voxel seen from there
// (face f: 0 +x, 1 -x, 2 top, 3 bottom, 4 back +z, 5 front -z; across and down it as creature_lowpoly_small.cpp stOf)
void picturesOf(const Grid& g, CreaturePics& out) {
  for (int f = 0; f < 6; f++) {
    std::vector<u32>& pic = out[f];
    pic.assign((size_t)PICS * PICS, 0);
    for (int j = 0; j < PICS; j++) for (int i = 0; i < PICS; i++) {
      const float s = (i + 0.5f) / PICS, t = (j + 0.5f) / PICS;
      vec3 q;   // where on the box (0..1 each way), its depth axis left out
      int depth = 0; bool fromHigh = false;
      switch (f) {
        case 0: q = vec3(0, 1 - t, 1 - s); depth = 0; fromHigh = true; break;
        case 1: q = vec3(0, 1 - t, s); depth = 0; break;
        case 2: q = vec3(s, 0, t); depth = 1; fromHigh = true; break;
        case 3: q = vec3(1 - s, 0, t); depth = 1; break;
        case 4: q = vec3(s, 1 - t, 0); depth = 2; fromHigh = true; break;
        default: q = vec3(1 - s, 1 - t, 0); depth = 2; break;
      }
      ivec3 c(glm::clamp(ivec3(glm::floor(q * vec3(g.n))), ivec3(0), g.n - 1));
      const int N = g.n[depth];
      for (int k = 0; k < N; k++) {
        c[depth] = fromHigh ? N - 1 - k : k;
        if (const u32 v = g.at(c.x, c.y, c.z)) { pic[(size_t)j * PICS + i] = v; break; }
      }
    }
  }
}

struct Box { ivec3 lo, hi; int vol() const { const ivec3 d = hi - lo; return d.x * d.y * d.z; } };
// the boxes the part was built from: from the voxel deepest inside first, each grown as far as it stays solid (the way
// that adds the most each step), until all but a few stray voxels are in one
std::vector<Box> boxesOf(const Grid& g) {
  const ivec3 n = g.n;
  const size_t N = (size_t)n.x * n.y * n.z;
  auto id = [&](int x, int y, int z) { return ((size_t)z * n.y + y) * n.x + x; };
  std::vector<u8> depth(N, 0);   // (how deep inside: a chessboard distance to the outside, capped)
  size_t solid = 0;
  for (int z = 0; z < n.z; z++) for (int y = 0; y < n.y; y++) for (int x = 0; x < n.x; x++) if (g.at(x, y, z)) { depth[id(x, y, z)] = 1; solid++; }
  const int passes = N > 400000 ? 4 : 10;   // (deep enough to find a part's core; a whale's body needn't be measured through)
  for (int pass = 1; pass < passes; pass++) {
    bool any = false;
    for (int z = 0; z < n.z; z++) for (int y = 0; y < n.y; y++) for (int x = 0; x < n.x; x++) {
      if (depth[id(x, y, z)] != pass) continue;
      bool in = true;
      for (int dz = -1; dz <= 1 && in; dz++) for (int dy = -1; dy <= 1 && in; dy++) for (int dx = -1; dx <= 1 && in; dx++)
        in = depth[id(std::clamp(x + dx, 0, n.x - 1), std::clamp(y + dy, 0, n.y - 1), std::clamp(z + dz, 0, n.z - 1))] >= pass && x + dx >= 0 && y + dy >= 0 && z + dz >= 0 && x + dx < n.x && y + dy < n.y && z + dz < n.z;
      if (in) { depth[id(x, y, z)] = (u8)(pass + 1); any = true; }
    }
    if (!any) break;
  }
  std::vector<u8> taken(N, 0);
  size_t left = solid;
  std::vector<Box> out;
  auto slabSolid = [&](const Box& b, int axis, int at) {   // the slab of b's cross-section at this layer, all solid?
    ivec3 lo = b.lo, hi = b.hi; lo[axis] = at; hi[axis] = at + 1;
    if (lo[axis] < 0 || hi[axis] > n[axis]) return false;
    for (int z = lo.z; z < hi.z; z++) for (int y = lo.y; y < hi.y; y++) for (int x = lo.x; x < hi.x; x++) if (!g.at(x, y, z)) return false;
    return true;
  };
  auto newIn = [&](const Box& b, int axis, int at) {
    ivec3 lo = b.lo, hi = b.hi; lo[axis] = at; hi[axis] = at + 1; int k = 0;
    for (int z = lo.z; z < hi.z; z++) for (int y = lo.y; y < hi.y; y++) for (int x = lo.x; x < hi.x; x++) k += !taken[id(x, y, z)];
    return k;
  };
  // (enough boxes to hold every voxel of a small part, all but one in a hundred of a big one: a part baked from a turned
  // cube is a staircase of them, a cage is a lattice of struts, and what touches the next part must stay)
  const bool whole = solid < 8000;
  const size_t most = std::clamp<size_t>(solid / 16, 14, 96);
  while (left > 0 && out.size() < most && (out.empty() || whole || left * 100 > solid)) {
    size_t seed = N; u8 best = 0;
    for (size_t i = 0; i < N; i++) if (depth[i] > best && !taken[i]) { best = depth[i]; seed = i; }
    if (seed == N) break;
    const int sx = (int)(seed % n.x), sy = (int)((seed / n.x) % n.y), sz = (int)(seed / ((size_t)n.x * n.y));
    Box b{{sx, sy, sz}, {sx + 1, sy + 1, sz + 1}};
    for (;;) {   // (grow the way that takes in the most voxels not yet in a box, the solid ones only)
      int bestAx = -1, bestAt = 0, bestK = -1, bestTot = -1;
      for (int ax = 0; ax < 3; ax++) for (int side = 0; side < 2; side++) {
        const int at = side ? b.hi[ax] : b.lo[ax] - 1;
        if (!slabSolid(b, ax, at)) continue;
        const int k = newIn(b, ax, at);
        ivec3 e = b.hi - b.lo; e[ax] = 1; const int tot = e.x * e.y * e.z;
        if (k > bestK || (k == bestK && tot > bestTot)) { bestK = k; bestTot = tot; bestAx = ax; bestAt = at; }
      }
      if (bestAx < 0) break;
      if (bestAt < b.lo[bestAx]) b.lo[bestAx] = bestAt; else b.hi[bestAx] = bestAt + 1;
    }
    size_t got = 0;
    for (int z = b.lo.z; z < b.hi.z; z++) for (int y = b.lo.y; y < b.hi.y; y++) for (int x = b.lo.x; x < b.hi.x; x++) if (!taken[id(x, y, z)]) { taken[id(x, y, z)] = 1; got++; }
    left -= got;
    if (b.vol() <= 1 && out.size() >= 20 && !whole) continue;   // (a stray voxel of a big part: a speck no one sees)
    out.push_back(b);
  }
  return out;
}

std::string lower(std::string s) { for (char& c : s) c = (char)std::tolower((unsigned char)c); return s; }
bool has(const std::string& s, std::initializer_list<const char*> ws) { for (const char* w : ws) if (s.find(w) != std::string::npos) return true; return false; }

void shapePartOf(Part& P, const Grid& g) {
  const RigPart& rp = P.rig();
  const std::vector<Box> boxes = boxesOf(g);
  if (boxes.empty()) return;
  size_t vox = 0; for (u32 v : g.c) vox += v != 0;
  const bool small = vox < 400;   // (an eye, a claw, a tuft: its edges cut a little, its faces kept where it meets the rest)
  const vec3 pmn = rp.min * 16.f, pmx = rp.max * 16.f, vs = (pmx - pmn) / vec3(g.n);   // (model px: the part's box, a voxel's size)
  const std::string nm = lower(rp.name);
  // (what it is, by its name: what tapers and how)
  const bool taper = has(nm, {"tail", "neck", "beak", "horn", "tusk", "antenna", "whisker", "barbel", "fin", "spike", "sting", "claw", "fang", "proboscis", "tentacle", "spine", "tongue", "bill"});
  const bool limb = has(nm, {"leg", "arm", "knee", "shin", "thigh", "foot", "hand", "paw", "wing"}) && !taper;
  size_t main = 0; for (size_t i = 1; i < boxes.size(); i++) if (boxes[i].vol() > boxes[main].vol()) main = i;
  for (size_t bi = 0; bi < boxes.size(); bi++) {
    const Box& b = boxes[bi];
    const vec3 lo = pmn + vec3(b.lo) * vs, hi = pmn + vec3(b.hi) * vs, e = hi - lo, h = e * 0.5f;
    Loft L;
    L.axis = e.x >= e.y && e.x >= e.z ? 0 : e.y >= e.z ? 1 : 2;
    const int u = L.axis == 0 ? 2 : 0, v = L.axis == 1 ? 2 : 1;
    if (std::max({e.x, e.y, e.z}) <= 2.6f && bi != main) {   // (a small step of the shape: its edges cut once, no more)
      L.bevU = h[u] * 0.22f; L.bevV = h[v] * 0.22f; L.round = 0; L.ownBox = true; L.mn = lo; L.mx = hi; L.keepPicture = true;
      L.keys = {{0, 1, 1}, {1, 1, 1}};
      P.loft(L);
      continue;
    }
    // chamfered and rounded: its long edges cut in a fair share of its width (less on a thin slab: a fin stays a fin)
    // (rounded as the game's own low-poly animals are: the long edges cut a good half of the way in, so a body is a barrel
    // and a leg a rounded post, as the pack's cow and wolf are; a slab, a cloth, a fin barely cut: a fin stays a fin)
    const bool slab = std::min({e.x, e.y, e.z}) < 3.f;
    const float bk = small ? 0.2f : slab ? 0.22f : 0.5f;
    L.bevU = std::min(4.f, h[u] * (h[u] < 0.75f ? 0.12f : bk)); L.bevV = std::min(4.f, h[v] * (h[v] < 0.75f ? 0.12f : bk)); L.round = 1;
    L.ownBox = true; L.mn = lo; L.mx = hi; L.keepPicture = true;
    // (its ends whole, where it meets what it grows from: the cubed model's joints kept; a thick one's ends domed a little)
    const float endK = 1.f;
    const bool domed = !small && std::min(h[u], h[v]) >= 1.f;
    // (the end away from the bone's pivot: where a tail, a beak, a horn runs out to; only when the pivot is at one end)
    const bool farHigh = std::fabs(hi[L.axis]) >= std::fabs(lo[L.axis]);
    const bool rootAtEnd = std::min(std::fabs(lo[L.axis]), std::fabs(hi[L.axis])) <= 0.25f * e[L.axis] || lo[L.axis] > 0 || hi[L.axis] < 0;
    if (bi == main && taper && rootAtEnd && e[L.axis] > 1.5f * std::max(e[u], e[v])) {
      std::vector<Key> K = {{0, 1, 1}, {0.45f, 0.86f, 0.86f}, {1, 0.45f, 0.45f}};
      if (!farHigh) K = sm::flipped(K);
      L.keys = K;
      L.dome[farHigh ? 1 : 0] = std::min(h[u], h[v]) * 0.25f;
    } else if (bi == main && limb && rootAtEnd && e[L.axis] > 1.6f * std::max(e[u], e[v])) {
      std::vector<Key> K = {{0, 1, 1}, {0.15f, 1, 1}, {0.85f, 0.78f, 0.78f}, {1, 0.74f, 0.74f}};
      if (!farHigh) K = sm::flipped(K);
      L.keys = K;
      L.dome[0] = L.dome[1] = 0.12f;
    } else {
      // (a body or a head: its ends drawn in a little, so it's a rounded barrel; domed over the ends)
      const float t0 = std::min(0.3f, 1.6f / std::max(1.f, e[L.axis]));
      const float endIn = domed ? 0.86f : endK;
      L.keys = {{0, endIn, endIn}, {t0, 1, 1}, {1 - t0, 1, 1}, {1, endIn, endIn}};
      L.dome[0] = L.dome[1] = domed ? std::min(1.2f, std::min(h[u], h[v]) * 0.3f) : 0.f;
    }
    P.loft(L);
  }
}

void shapeImport(Build& B) {
  for (const RigPart& rp : B.M.parts) {
    Grid g;
    if (!gridOf(rp, g)) continue;
    if (Part* P = B.part(rp.name)) shapePartOf(*P, g);
  }
}

} // namespace

// the import's parts' pictures, from their voxels (a voxel list has none of its own: render/creature_models)
void importPictures(const RigModel& M, std::vector<CreaturePics>& pics) {
  if (M.rig != "beast" && M.rig != "geo") return;
  pics.resize(M.parts.size());
  for (size_t i = 0; i < M.parts.size(); i++) {
    Grid g;
    if (gridOf(M.parts[i], g)) picturesOf(g, pics[i]);
  }
}

void importSpecies(std::vector<Species>& out) {
  // (every creature of the import, by its rig; a creature of ours of the same name keeps its own body: ownModels)
  for (const char* rig : {"beast", "geo"}) { Species s{rig, 16000, shapeImport}; s.rig = rig; s.anyOfRig = true; out.push_back(s); }
}

} // namespace dq::lpc
