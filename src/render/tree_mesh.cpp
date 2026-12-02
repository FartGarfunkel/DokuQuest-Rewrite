// render/tree_mesh.cpp — see tree_mesh.h
#include "render/tree_mesh.h"
#include "sim/dyntree.h"
#include "world/land.h"
#include "render/mesh_organic_kit.h"
#include <cmath>

namespace dq {

namespace {
constexpr float TAU_F = 6.28318530718f;

float h01(int x, int y, int z, u32 salt) {
  u32 h = (u32)x * 73856093u ^ (u32)y * 19349663u ^ (u32)z * 83492791u ^ (salt * 2654435761u);
  h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15; h *= 0x27d4eb2du; h ^= h >> 16;
  return (float)(h & 0xFFFFFF) / 16777216.f;
}

bool growing(const MeshCtx& c, int x, int y, int z) {
  const BlockId b = c.at(x, y, z);
  return b && traits(b).branch && (c.metaAt(x, y, z) & DYN_BRANCH);
}
// wood a branch joins: a growing tree's branch (any way), or a log or an older branch (through a face only)
bool woodFace(const MeshCtx& c, int x, int y, int z) { const BlockId b = c.at(x, y, z); if (!b) return false; const BlockTraits& t = traits(b); return t.branch || t.logLike; }
float radiusOf(const MeshCtx& c, int x, int y, int z) {   // blocks
  const BlockId b = c.at(x, y, z); const u8 m = c.metaAt(x, y, z);
  if (traits(b).branch) return (m & DYN_BRANCH) ? dynRadius(m) / 16.f : (m & 1) ? 2.5f / 16 : 3.5f / 16;
  return 0.5f;
}

struct Frame { vec3 a, u, v; };
// the frame of a joining direction, the same from either end (so both halves' rings meet exactly)
Frame frameOf(ivec3 d) {
  const bool neg = d.x < 0 || (d.x == 0 && (d.y < 0 || (d.y == 0 && d.z < 0)));
  const vec3 a = glm::normalize(vec3(neg ? -d : d));
  const vec3 ref = std::fabs(a.y) < 0.9f ? vec3(0, 1, 0) : vec3(1, 0, 0);
  const vec3 u = glm::normalize(glm::cross(a, ref));
  return {a, u, glm::cross(a, u)};
}

struct WoodDraw {
  MeshCtx& c; std::vector<ChunkVertex>& d; int side, end; float sky, bl; u8 mat;
  float capShade = 0;   // an end's shade whichever way it faces (a felled tree's cut end, turned up as it falls); 0: by its facing
  float shadeOf(vec3 n) const { return std::clamp((n.y >= 0 ? 0.8f + 0.2f * n.y : 0.8f + 0.3f * n.y) - 0.12f * std::fabs(n.x), 0.4f, 1.f); }
  void quadOut(MV v[4], vec3 outward, int tile) {
    const vec3 n = glm::cross(v[1].p - v[0].p, v[2].p - v[0].p);
    if (glm::dot(n, outward) < 0) { std::swap(v[1], v[3]); }
    c.quad(d, v, tile, NORMAL_NONE, mat);
  }
  // a round piece from ring A (centre pa, radius ra) to ring B (pb, rb), its rings across frame f; capA: end grain over A
  void tube(vec3 pa, float ra, vec3 pb, float rb, const Frame& f, int sides, bool capA, bool capB) {
    const float vA = glm::dot(pa, f.a), vB = glm::dot(pb, f.a);
    vec3 A[8], B[8], N[8];
    for (int k = 0; k < sides; k++) {
      const float t = TAU_F * k / sides;
      N[k] = f.u * std::cos(t) + f.v * std::sin(t);
      A[k] = pa + N[k] * ra; B[k] = pb + N[k] * rb;
    }
    const float circ = TAU_F * std::max(ra, rb);
    for (int k = 0; k < sides; k++) {
      const int k1 = (k + 1) % sides;
      const float u0 = circ * k / sides, u1 = circ * (k + 1) / sides;
      const vec3 out = N[k] + N[k1];
      const float sh = shadeOf(glm::normalize(out));
      MV q[4] = {{A[k], {u0, vA}, sky, bl, sh, 0}, {B[k], {u0, vB}, sky, bl, sh, 0}, {B[k1], {u1, vB}, sky, bl, sh, 0}, {A[k1], {u1, vA}, sky, bl, sh, 0}};
      quadOut(q, out, side);
    }
    auto cap = [&](const vec3* R, vec3 ctr, vec3 outward) {   // the ring's face as quads (a fan of pairs)
      const float sh = capShade > 0 ? capShade : shadeOf(glm::normalize(outward));
      for (int k = 1; k + 1 < sides; k += 2) {
        const vec3 p1 = R[k], p2 = R[k + 1], p3 = R[(k + 2) % sides];
        auto uv = [&](vec3 p) { const vec3 o = p - ctr; return vec2(0.5f + glm::dot(o, f.u), 0.5f + glm::dot(o, f.v)); };
        MV q[4] = {{R[0], uv(R[0]), sky, bl, sh, 0}, {p1, uv(p1), sky, bl, sh, 0}, {p2, uv(p2), sky, bl, sh, 0}, {p3, uv(p3), sky, bl, sh, 0}};
        quadOut(q, outward, end);
      }
    };
    if (capA) cap(A, pa, pa - pb);
    if (capB) cap(B, pb, pb - pa);
  }
};
}  // namespace

bool emitTreeWood(MeshCtx& c, std::vector<ChunkVertex>& d, BlockId id, int x, int y, int z, u8 meta) {
  if (!traits(id).branch || !(meta & DYN_BRANCH)) return false;
  const int r16 = dynRadius(meta);
  // a whole block thick: round, as wide as its cell (a terrain 28 trunk). One beside another (a terrain 27 trunk spread over
  // the cells round it) is drawn as the cube it was: round, they'd be a bundle of pipes with gaps between
  if (r16 >= 8) for (int k = 0; k < 4; k++) if (woodFace(c, x + DIRX[k], y, z + DIRZ[k]) && radiusOf(c, x + DIRX[k], y, z + DIRZ[k]) >= 0.5f) return false;
  const Registry& R = c.R;
  const BlockDef& self = R.block(id);
  const int side = self.faces[0], end = self.faces[2] >= 0 ? self.faces[2] : self.faces[0];
  const float r = r16 / 16.f;
  const int wx = c.wx0 + x, wy = c.wy0 + y, wz = c.wz0 + z;
  // the middle, a little off by where it is (thick wood hardly moves)
  const float j = 0.12f * (1.f - r * 2.f);
  const vec3 mid = vec3(x + 0.5f, y + 0.5f, z + 0.5f);
  vec3 ctr = mid + vec3((h01(wx, wy, wz, 1) - 0.5f) * 2 * j, (h01(wx, wy, wz, 2) - 0.5f) * j, (h01(wx, wy, wz, 3) - 0.5f) * 2 * j);
  WoodDraw W{c, d, side, end, (float)c.skyAt(x, y, z), std::max<float>(c.blAt(x, y, z), R.tLight[id]), (u8)Mat::NoRelief};
  // what it joins: wood through a face; a growing tree's branch across an edge or a corner too, where no wood between joins them
  ivec3 joins[26]; int nj = 0;
  for (int dy = -1; dy <= 1; dy++) for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) {
    const int k = std::abs(dx) + std::abs(dy) + std::abs(dz);
    if (!k) continue;
    if (k == 1) { if (woodFace(c, x + dx, y + dy, z + dz)) joins[nj++] = ivec3(dx, dy, dz); continue; }
    if (!growing(c, x + dx, y + dy, z + dz)) continue;
    bool between = false;   // (the cells of the little box from here to there, but these two)
    for (int ey = std::min(0, dy); ey <= std::max(0, dy) && !between; ey++) for (int ez = std::min(0, dz); ez <= std::max(0, dz) && !between; ez++)
      for (int ex = std::min(0, dx); ex <= std::max(0, dx) && !between; ex++) {
        if ((ex == 0 && ey == 0 && ez == 0) || (ex == dx && ey == dy && ez == dz)) continue;
        between = woodFace(c, x + ex, y + ey, z + ez);
      }
    if (!between) joins[nj++] = ivec3(dx, dy, dz);
  }
  // a bend in a limb (it steps a cell aside as it goes, through two of its faces): its middle drawn toward the bend's inside,
  // so the limb rounds the corner instead of turning square (its pieces drawn as square frames)
  if (nj == 2 && joins[0] + joins[1] != ivec3(0)) ctr += ((vec3(joins[0]) + vec3(joins[1])) * 0.25f) * 0.8f;
  // the foot: on what it stands on (no wood under it), down to it — to the land's surface on a Smooth world's land
  bool foot = false, cut = false; float footY = (float)y;
  if (!woodFace(c, x, y - 1, z)) {
    const BlockId dn = c.at(x, y - 1, z);
    const i8 dd = c.inside(y - 1) ? c.in.dens[MeshInput::idx(x, y - 1, z)] : 0, dh = c.in.dens[MeshInput::idx(x, y, z)];
    if (c.in.smooth && landInside(dd) && !landInside(dh)) {
      const float fa = std::clamp(landDecode(dd), -1.f, 1.f), fb = std::clamp(landDecode(dh > 0 ? dh : (i8)1), -1.f, 1.f);
      foot = true; footY = y - 0.5f + fa / (fa - fb) - 1.f / 64;
    } else if (dn && R.tSolid[dn] && !R.tLeaves[dn] && !R.tLiquid[dn]) foot = true;
    // a felled tree's (render/felled_mesh.h): its foot as it stood, though nothing is under it now; end grain under it
    for (auto& [fi, drop] : c.in.feet) if (fi == MeshInput::idx(x, y, z)) { foot = cut = true; footY = (float)y - drop; }
  }
  const int sides = r >= 0.2f ? 8 : 6;
  for (int i = 0; i < nj; i++) {
    const ivec3 dv = joins[i];
    const Frame f = frameOf(dv);
    const vec3 meet = mid + vec3(dv) * 0.5f;
    const float rn = radiusOf(c, x + dv.x, y + dv.y, z + dv.z);
    const float rm = std::min(0.5f, (r + std::min(rn, 0.5f)) * 0.5f);
    const vec3 dir = glm::normalize(meet - ctr);
    const int s = (r + rm) * 0.5f >= 0.2f ? 8 : 6;
    (void)sides;
    // (from a little behind the middle, so the pieces overlap there and the joint has no gap; end grain on a tip)
    W.tube(ctr - dir * (r * 0.6f), r, meet, rm, f, s, nj == 1 && !foot, false);
  }
  if (foot) {   // down to the ground, a little flared
    const Frame f = frameOf(ivec3(0, 1, 0));
    const vec3 base(ctr.x, footY, ctr.z);
    if (cut) W.capShade = 0.8f;
    W.tube(ctr + vec3(0, r * 0.6f, 0), r, base, std::min(0.5f, r * 1.15f), f, sides, nj == 0, cut);
  } else if (nj == 0) {   // a lone twig: a short stub, end grain both ends
    const Frame f = frameOf(ivec3(0, 1, 0));
    W.tube(ctr - vec3(0, 0.3f, 0), r, ctr + vec3(0, 0.3f, 0), r * 0.8f, f, sides, true, true);
  }
  return true;
}

namespace {
// soil a tree stands on
bool soilAt(const MeshCtx& c, int x, int y, int z) {
  static const char* K[] = {"grass_block", "dirt", "coarse_dirt", "podzol", "rooted_dirt", "mycelium", "mud", "moss_block", "sand", "red_sand",
                            "snow_block", "gravel", "clay", "farmland", "dirt_path", "rooty_soil", "nylium", "crimson_nylium", "warped_nylium", "end_stone"};
  const BlockId b = c.at(x, y, z);
  if (!b) return false;
  const std::string& k = c.R.block(b).key;
  for (const char* s : K) if (k == s) return true;
  return k.find("grass") != std::string::npos || k.find("dirt") != std::string::npos || k.find("soil") != std::string::npos;
}
bool verticalLog(const MeshCtx& c, int x, int y, int z) {
  const BlockId b = c.at(x, y, z);
  if (!b) return false;
  const BlockTraits& t = traits(b);
  return t.logLike && !t.branch && (!t.axis || (c.metaAt(x, y, z) & 3) == 0);
}
bool leafy(const MeshCtx& c, int x, int y, int z) { const BlockId b = c.at(x, y, z); return b && (c.R.tLeaves[b] || traits(b).branch); }
// a log of a tree, round: upright, in a column of logs that stands on soil or meets leaves (or runs on past what this
// section can see both ways: a tall tree's middle), nothing solid beside it but other wood, not one of a 2x2 trunk
bool roundTrunk(const MeshCtx& c, int x, int y, int z) {
  if (!verticalLog(c, x, y, z)) return false;
  static const int DX[8] = {1, -1, 0, 0, 1, 1, -1, -1}, DZ[8] = {0, 0, 1, -1, 1, -1, 1, -1};
  bool leaves = false;
  for (int k = 0; k < 8; k++) {
    const int ax = x + DX[k], az = z + DZ[k];
    const BlockId nb = c.at(ax, y, az);
    if (k < 4) {
      if (verticalLog(c, ax, y, az)) return false;   // (a 2x2 trunk: the cubes it was)
      if (nb && c.R.tOpaque[nb] && !traits(nb).logLike && !c.R.tLeaves[nb]) return false;   // (built against: its face would show a hole)
    }
    leaves = leaves || leafy(c, ax, y, az);
  }
  const BlockId up = c.at(x, y + 1, z);
  if (up && c.R.tOpaque[up] && !traits(up).logLike && !c.R.tLeaves[up]) return false;   // (a beam over a post: built)
  int lo = y; while (lo > MeshInput::Y0 && verticalLog(c, x, lo - 1, z)) lo--;
  int hi = y; while (hi < 16 && verticalLog(c, x, hi + 1, z)) hi++;
  const bool footKnown = lo > MeshInput::Y0, topKnown = hi < 16;
  const bool foot = footKnown && soilAt(c, x, lo - 1, z);
  bool crown = leaves || (topKnown && leafy(c, x, hi + 1, z));
  if (topKnown && !crown) for (int k = 0; k < 8 && !crown; k++) crown = leafy(c, x + DX[k], hi, z + DZ[k]) || leafy(c, x + DX[k], hi + 1, z + DZ[k]);
  return foot || crown || (!footKnown && !topKnown);
}
} // namespace

bool emitTrunkLog(MeshCtx& c, std::vector<ChunkVertex>& d, BlockId id, int x, int y, int z, u8 meta) {
  if (!c.opt.detail || c.opt.foliage == 0 || !roundTrunk(c, x, y, z)) return false;   // (foliage detail Low: the cube)
  const Registry& R = c.R;
  const BlockDef& self = R.block(id);
  const int side = self.faces[0], end = self.faces[2] >= 0 ? self.faces[2] : self.faces[0];
  WoodDraw W{c, d, side, end, (float)c.skyAt(x, y, z), std::max<float>(c.blAt(x, y, z), R.tLight[id]), (u8)Mat::NoRelief};
  const float r = 0.44f, cover = 0.74f;   // (cover: an octagon round the whole cell, out to its corners)
  const vec3 ax(x + 0.5f, 0, z + 0.5f);
  const Frame f = frameOf(ivec3(0, 1, 0));
  const bool logUnder = verticalLog(c, x, y - 1, z), logOver = verticalLog(c, x, y + 1, z);
  const bool roundUnder = logUnder && roundTrunk(c, x, y - 1, z), roundOver = logOver && roundTrunk(c, x, y + 1, z);
  float y0 = (float)y, y1 = (float)y + 1;
  // its foot: on the ground (to the land's surface on a Smooth world's land) or on wood drawn square, flared out over the
  // whole cell there, as roots, so nothing it stood on shows a hole where the cube had hidden it
  const BlockId dn = c.at(x, y - 1, z);
  const bool flareFoot = !roundUnder && dn && (R.tSolid[dn] || logUnder) && !R.tLiquid[dn];
  if (!roundUnder && c.in.smooth) {
    const i8 dd = c.inside(y - 1) ? c.in.dens[MeshInput::idx(x, y - 1, z)] : 0, dh = c.in.dens[MeshInput::idx(x, y, z)];
    if (landInside(dd) && !landInside(dh)) { const float fa = std::clamp(landDecode(dd), -1.f, 1.f), fb = std::clamp(landDecode(dh > 0 ? dh : (i8)1), -1.f, 1.f); y0 = y - 0.5f + fa / (fa - fb) - 1.f / 64; }
  }
  const bool flareTop = logOver && !roundOver;
  float a = y0, b = y1;
  if (flareFoot) { W.tube(ax + vec3(0, y0 + 0.3f, 0), r, ax + vec3(0, y0, 0), cover, f, 8, false, false); a = y0 + 0.3f; }
  if (flareTop) { W.tube(ax + vec3(0, y1 - 0.25f, 0), r, ax + vec3(0, y1, 0), cover, f, 8, false, false); b = y1 - 0.25f; }
  // the trunk: end grain where it ends (under open air, or leaves), none where the column runs on
  W.tube(ax + vec3(0, a, 0), r, ax + vec3(0, b, 0), r, f, 8, !logUnder && !flareFoot, !logOver);
  (void)meta;
  return true;
}

bool emitLeafCluster(MeshCtx& c, std::vector<ChunkVertex>& d, BlockId id, int x, int y, int z, u8 meta) {
  const Registry& R = c.R;
  if (!R.tLeaves[id] || c.opt.foliage == 0) return false;
  static const int NX[6] = {1, -1, 0, 0, 0, 0}, NY[6] = {0, 0, 1, -1, 0, 0}, NZ[6] = {0, 0, 0, 0, 1, -1};
  int open = 0; float sky = c.skyAt(x, y, z), bl = c.blAt(x, y, z);
  for (int f = 0; f < 6; f++) {
    const int ax = x + NX[f], ay = y + NY[f], az = z + NZ[f];
    const BlockId nb = c.at(ax, ay, az);
    if (R.tLeaves[nb] || c.fillsCell(ax, ay, az)) continue;
    open++; sky = std::max<float>(sky, c.skyAt(ax, ay, az)); bl = std::max<float>(bl, c.blAt(ax, ay, az));
  }
  if (!open) return true;   // (buried in leaves: none of it shows)
  const BlockTraits& T = traits(id);
  const int tile = R.block(id).faces[0];
  if (tile < 0) return false;
  if (T.tint) { c.tint = c.cornerTint((float)x + 1, (float)z + 1, T.tint == 2 ? 1 : 0); c.tintKind = (u8)(1 + (T.tint == 2 ? 1 : 0)); }
  const int wx = c.wx0 + x, wy = c.wy0 + y, wz = c.wz0 + z;
  // a faceted clump of leaves, bigger than its cell so a crown's clumps run together into one lumpy canopy: each facet one
  // colour of the species' own leaf picture (lighter on top, darker under), tinted by the climate, swaying with the leaves.
  // A leaf in a crown's skin (one face out) a plainer clump than one standing clear.
  const okit::Palette& pal = okit::cachedPalette(c, tile);
  const vec3 mid(x + 0.5f, y + 0.5f, z + 0.5f);
  const u8 mat = Mat::Cutout | Mat::NoRelief;
  // (three bands, never two: two made each clump a double pyramid, and a crown a field of points in rows; set off its
  // cell's middle and sized by its place so the rows break up, its underside flatter than its top)
  const int lat = 3, lon = open >= 3 ? 6 : 5;
  const vec3 ctr = mid + vec3(h01(wx, wy, wz, 30) - 0.5f, (h01(wx, wy, wz, 40) - 0.5f) * 0.5f, h01(wx, wy, wz, 50) - 0.5f) * 0.38f;
  const vec3 rad(0.58f + 0.2f * h01(wx, wy, wz, 60), 0.5f + 0.14f * h01(wx, wy, wz, 61), 0.58f + 0.2f * h01(wx, wy, wz, 62));
  const float twist = h01(wx, wy, wz, 9) * TAU_F;
  auto pt = [&](int i, int j) {
    const float th = 3.14159265f * i / lat, ph = TAU_F * j / lon + twist + (i & 1) * (TAU_F * 0.5f / lon);
    const float k = 1.f + (h01(wx * 7 + i, wy * 5 + j, wz, 70) - 0.5f) * 0.22f * (i > 0 && i < lat);   // (lumpy)
    const float down = -std::cos(th) < 0 ? 0.72f : 1.f;
    return ctr + vec3(std::sin(th) * std::cos(ph) * rad.x * k, -std::cos(th) * rad.y * k * down, std::sin(th) * std::sin(ph) * rad.z * k);
  };
  for (int i = 0; i < lat; i++) for (int j = 0; j < lon; j++) {
    const vec3 q[4] = {pt(i, j), pt(i, j + 1), pt(i + 1, j + 1), pt(i + 1, j)};
    vec3 n = glm::cross(q[1] - q[0], q[2] - q[0]) + glm::cross(q[2] - q[0], q[3] - q[0]);
    if (glm::dot(n, n) < 1e-10f) continue;
    n = glm::normalize(n);
    const vec3 out = (q[0] + q[1] + q[2] + q[3]) * 0.25f - ctr;
    if (glm::dot(n, out) < 0) n = -n;
    const float up = n.y * 0.5f + 0.5f;
    const vec2 uv = pal.at(std::clamp(0.18f + 0.62f * up + (h01(wx + i, wy + j, wz, 80) - 0.5f) * 0.16f, 0.f, 1.f));
    const float sh = std::clamp(n.y >= 0 ? 0.8f + 0.2f * n.y : 0.8f + 0.3f * n.y, 0.45f, 1.f);
    MV v[4];
    for (int k = 0; k < 4; k++) v[k] = {q[k], uv, sky, bl, sh, Sway::Leaves};
    const vec3 wn = glm::cross(v[1].p - v[0].p, v[2].p - v[0].p);
    if (glm::dot(wn, out) < 0) std::swap(v[1], v[3]);
    c.quad(d, v, tile, NORMAL_NONE, mat);
  }
  c.tint = 0xFFFFFF; c.tintKind = 0;
  (void)meta;
  return true;
}

} // namespace dq
