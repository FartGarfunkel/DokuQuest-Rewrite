// render/tree_mesh.cpp — see tree_mesh.h
#include "render/tree_mesh.h"
#include "sim/dyntree.h"
#include "world/land.h"
#include "render/mesh_organic_kit.h"
#include "gen/tree_grow.h"
#include <mutex>
#include <unordered_map>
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
// the wood a leaf grows on: its tree species' branch (gen/tree_grow.h), else a log of its name, else the oak's
BlockId woodOfLeaves(const Registry& R, BlockId leaf) {
  static std::mutex mx; static std::unordered_map<BlockId, BlockId> byLeaf; static bool built = false;
  std::lock_guard<std::mutex> lk(mx);
  if (!built) {
    built = true;
    for (const std::string& k : treeSpeciesKeys()) if (const TreeSpecies* sp = treeSpecies(k)) {
      const BlockId l = R.blockId(sp->leaves), w = R.blockId(sp->branch);
      if (l && w && !byLeaf.count(l)) byLeaf[l] = w;
    }
  }
  if (auto it = byLeaf.find(leaf); it != byLeaf.end()) return it->second;
  const std::string& key = R.block(leaf).key;
  const size_t cut = key.rfind("_leaves");
  if (cut != std::string::npos) if (const BlockId lg = R.blockId(key.substr(0, cut) + "_log")) return lg;
  if (const BlockId lg = R.blockId("oak_log")) return lg;
  return R.blockId("log");
}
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
  const float j = 0.05f * (1.f - r * 2.f);   // (a little: a limb runs straight, it doesn't wander like a pipe)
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
  if (nj == 2 && joins[0] + joins[1] != ivec3(0)) ctr += ((vec3(joins[0]) + vec3(joins[1])) * 0.25f) * 0.35f;   // (a gentle turn: a crook, not a pipe's bend)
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
  // leaves in clumps on twigs: the leaf block is a clump of overlapping leaf cards round the end of a twig that runs into
  // its middle from the wood beside it (or, out in the crown, from further in), every card cut from the species' own leaf
  // picture (alpha-cut, its holes kept), tinted by the climate as the block is, swaying with the foliage. A crown's
  // clumps overlap into one mass with the block tree's own outline; each clump is shaded as one rounded mass (each card's
  // corners lit by where they lie on it: lighter up and out, darker in and under). A spruce's clumps hang in drooping
  // tiers, an acacia's lie flat.
  const std::string& key = R.block(id).key;
  const bool droop = key.find("spruce") != std::string::npos || key.find("pine") != std::string::npos || key.find("fir") != std::string::npos;
  const bool flat = key.find("acacia") != std::string::npos;
  const vec3 mid(x + 0.5f, y + 0.5f, z + 0.5f);
  const u8 mat = Mat::Cutout | Mat::NoRelief;
  vec3 outw(0);
  for (int f = 0; f < 6; f++) {
    const int ax = x + NX[f], ay = y + NY[f], az = z + NZ[f];
    if (!R.tLeaves[c.at(ax, ay, az)] && !c.fillsCell(ax, ay, az)) outw += vec3((float)NX[f], (float)NY[f], (float)NZ[f]);
  }
  if (glm::dot(outw, outw) > 1e-4f) outw = glm::normalize(outw);
  const vec3 C = mid + outw * 0.08f + vec3(h01(wx, wy, wz, 30) - 0.5f, (h01(wx, wy, wz, 31) - 0.5f) * 0.6f, h01(wx, wy, wz, 32) - 0.5f) * 0.18f;
  const vec3 rad(0.64f, flat ? 0.4f : droop ? 0.5f : 0.6f, 0.64f);
  // its twig: from the wood beside it (the nearest through a face, an edge or a corner), else from deeper in the crown,
  // in that wood's bark (else the species' own log's)
  ivec3 wd(0); int wk = 9;
  for (int dy = -1; dy <= 1; dy++) for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) {
    const int k = std::abs(dx) + std::abs(dy) + std::abs(dz);
    if (k && k < wk && woodFace(c, x + dx, y + dy, z + dz)) { wk = k; wd = ivec3(dx, dy, dz); }
  }
  int bark = -1, barkEnd = -1;
  if (wk < 9) { const BlockDef& wb = R.block(c.at(x + wd.x, y + wd.y, z + wd.z)); bark = wb.faces[0]; barkEnd = wb.faces[2]; }
  else if (const BlockId wb = woodOfLeaves(R, id)) { bark = R.block(wb).faces[0]; barkEnd = R.block(wb).faces[2]; }
  if (bark >= 0) {
    vec3 from;
    if (wk < 9) from = mid + vec3(wd) * 0.62f;
    else { vec3 in = -outw + vec3(0, -0.7f, 0); if (glm::dot(in, in) < 1e-4f) in = vec3(0, -1, 0); from = C + glm::normalize(in) * 0.85f; }
    const vec3 ax = glm::normalize(C - from), ref = std::fabs(ax.y) < 0.9f ? vec3(0, 1, 0) : vec3(1, 0, 0);
    const vec3 fu = glm::normalize(glm::cross(ax, ref));
    WoodDraw W{c, d, bark, barkEnd >= 0 ? barkEnd : bark, sky, bl, (u8)Mat::NoRelief};
    W.tube(from, wk < 9 ? 0.055f : 0.04f, C, 0.022f, Frame{ax, fu, glm::cross(ax, fu)}, 4, false, true);
  }
  // (as many as show: a clump in the crown's skin, one face out, fewer than one standing clear)
  const int cards = (open >= 3 ? 14 : open == 2 ? 12 : 9) + (c.opt.foliage >= 2 ? 6 : 0);
  for (int k = 0; k < cards; k++) {
    // (where on the clump: anywhere round it, most toward the open side and up; some deep in it)
    vec3 dir(h01(wx + k, wy, wz, 40) - 0.5f, h01(wx, wy + k, wz, 41) - 0.5f, h01(wx, wy, wz + k, 42) - 0.5f);
    dir = dir * 2.f + outw * 0.55f + vec3(0, droop ? -0.1f : 0.25f, 0);
    if (glm::dot(dir, dir) < 1e-4f) dir = vec3(0, 1, 0);
    dir = glm::normalize(dir);
    const float depth = 0.45f + 0.55f * h01(wx + k, wy + k, wz, 43);
    const vec3 P = C + dir * rad * depth;
    // its face out from the clump, turned a little; a spruce's hanging down its tier, an acacia's lying flat
    vec3 n = glm::normalize(dir + vec3(h01(wx, wy + k, wz + k, 44) - 0.5f, 0, h01(wx + k, wy, wz + k, 45) - 0.5f) * 0.9f + vec3(0, flat ? 1.2f : 0.f, 0));
    vec3 sU = glm::cross(n, std::fabs(n.y) < 0.95f ? vec3(0, 1, 0) : vec3(1, 0, 0));
    sU = glm::normalize(sU);
    vec3 sV = glm::cross(n, sU);
    const float spin = h01(wx + k, wy, wz + k, 46) * TAU_F;
    const vec3 a = sU * std::cos(spin) + sV * std::sin(spin), b = glm::cross(n, a);
    const vec3 along = droop ? glm::normalize(a + vec3(0, -0.6f, 0)) : a;
    const float hw = 0.27f + 0.1f * h01(wx, wy + k, wz + k, 47), hl = hw * (droop ? 1.35f : 1.12f);
    const vec3 q[4] = {P - along * hl, P + b * hw, P + along * hl, P - b * hw};   // (a diamond: a leafy outline, not a square)
    const float u0 = 0.4f * h01(wx + k, wy + k, wz + k, 48), v0 = 0.4f * h01(wx, wy, wz + k, 49), us = 0.6f;
    const vec2 uv[4] = {{u0 + us * 0.5f, v0 + us}, {u0 + us, v0 + us * 0.5f}, {u0 + us * 0.5f, v0}, {u0, v0 + us * 0.5f}};
    MV v[4];
    for (int m = 0; m < 4; m++) {
      const vec3 rn = q[m] - C; const float rl = glm::length(rn);
      const vec3 rd = rl > 1e-4f ? rn / rl : vec3(0, 1, 0);
      const float lit = 0.62f + 0.24f * rd.y + 0.14f * glm::dot(rd, outw);
      const float sh = std::clamp(lit * (0.7f + 0.3f * std::min(1.f, rl / rad.x)), 0.42f, 1.f);   // (a round mass: darker in and under)
      v[m] = {q[m], uv[m], sky, bl, sh, Sway::Leaves};
    }
    c.quad2(d, v, tile, NORMAL_NONE, mat);
  }
  c.tint = 0xFFFFFF; c.tintKind = 0;
  (void)meta;
  return true;
}

} // namespace dq

// ---------------------------------------------------------------- huge plants: mushrooms and the Nether's fungi
namespace dq {
namespace {
bool capBlock(const Registry& R, BlockId b) {
  if (!b) return false;
  static std::mutex mx; static std::vector<i8> is;
  std::lock_guard<std::mutex> lk(mx);
  if (is.size() != R.blocks.size()) {
    is.assign(R.blocks.size(), 0);
    for (const char* k : {"red_mushroom_block", "brown_mushroom_block", "nether_wart_block", "warped_wart_block", "shroomlight"})
      if (const BlockId id = R.blockId(k)) is[id] = 1;
    if (const BlockId id = R.blockId("mushroom_stem")) is[id] = 2;
  }
  return b < is.size() && is[b] == 1;
}
bool stemBlock(const Registry& R, BlockId b) { return b && b == R.blockId("mushroom_stem"); }
}   // namespace

bool hugePlantBlock(const Registry& R, BlockId id) { return capBlock(R, id) || stemBlock(R, id); }

bool emitHugePlant(MeshCtx& c, std::vector<ChunkVertex>& d, BlockId id, int x, int y, int z, u8 meta) {
  (void)meta;
  if (!c.opt.detail || c.opt.foliage == 0) return false;   // (foliage detail Low: the blocks)
  const Registry& R = c.R;
  const bool cap = capBlock(R, id), stem = stemBlock(R, id);
  if (!cap && !stem) return false;
  // a huge plant's, not a player's lone block: another piece of a cap or a stem beside it
  bool joined = false;
  for (int dy = -1; dy <= 1 && !joined; dy++) for (int dz = -1; dz <= 1 && !joined; dz++) for (int dx = -1; dx <= 1 && !joined; dx++) {
    if (!dx && !dy && !dz) continue;
    const BlockId n = c.at(x + dx, y + dy, z + dz);
    joined = capBlock(R, n) || stemBlock(R, n);
  }
  if (!joined) return false;
  const BlockDef& self = R.block(id);
  const int tile = self.faces[0];
  // (lit by the brightest open cell beside it: a cap's under side by the air under it, a stem by the air round it)
  float sky = 0, bl = (float)R.tLight[id];
  { static const int NX6[6] = {1, -1, 0, 0, 0, 0}, NY6[6] = {0, 0, 1, -1, 0, 0}, NZ6[6] = {0, 0, 0, 0, 1, -1};
    for (int f = 0; f < 6; f++) {
      const int ax = x + NX6[f], ay = y + NY6[f], az = z + NZ6[f];
      if (c.fillsCell(ax, ay, az)) continue;
      sky = std::max<float>(sky, (float)c.skyAt(ax, ay, az)); bl = std::max<float>(bl, (float)c.blAt(ax, ay, az));
    } }
  if (stem) {   // a thick round stem, wider at its foot, flared over its cell where it stands; up into the cap over it
    WoodDraw W{c, d, tile, tile, sky, bl, (u8)Mat::NoRelief};
    const vec3 ax(x + 0.5f, 0, z + 0.5f);
    const Frame f = frameOf(ivec3(0, 1, 0));
    const bool under = stemBlock(R, c.at(x, y - 1, z)), over = stemBlock(R, c.at(x, y + 1, z)), capOver = capBlock(R, c.at(x, y + 1, z));
    const float r0 = under ? 0.38f : 0.44f, r1 = 0.36f;
    float a = (float)y, b = (float)y + 1 + (capOver ? 0.25f : 0.f);
    if (!under) { W.tube(ax + vec3(0, y + 0.35f, 0), r0, ax + vec3(0, (float)y, 0), 0.74f, f, 8, false, false); a = y + 0.35f; }
    W.tube(ax + vec3(0, a, 0), r0, ax + vec3(0, b, 0), r1, f, 8, false, !over && !capOver);
    return true;
  }
  // a cap: one rounded mass over its blocks: its top a fan about the cell's middle, each corner let down by how open the
  // cap is round it (the rim rounding over), its outer corners cut off, its open sides hanging from the rim, its
  // underside (the gills) in its stem's picture
  auto isCap = [&](int ax, int ay, int az) { return capBlock(R, c.at(ax, ay, az)); };
  auto open = [&](int ax, int ay, int az) { const BlockId b = c.at(ax, ay, az); return !capBlock(R, b) && !c.fillsCell(ax, ay, az); };
  const bool brown = self.key.rfind("brown", 0) == 0;
  const float droop = brown ? 0.3f : 0.5f;
  auto fillAt = [&](int cx, int cz) {   // (the four cells round the corner (cx, cz) of this cell, at this height)
    int k = 0; for (int ox = -1; ox <= 0; ox++) for (int oz = -1; oz <= 0; oz++) k += isCap(x + cx + ox, y, z + cz + oz);
    return k / 4.f;
  };
  const bool topOpen = open(x, y + 1, z);
  float hc[2][2];
  for (int cx = 0; cx < 2; cx++) for (int cz = 0; cz < 2; cz++) hc[cx][cz] = topOpen ? y + 1 - droop * (1 - fillAt(cx, cz)) : (float)y + 1;
  // the perimeter round the top, corner by corner (+x+z, ...): an outer corner (both sides by it open and the cell
  // across it) cut off in two points
  const int stemT = R.blockId("mushroom_stem") ? R.block(R.blockId("mushroom_stem")).faces[0] : tile;
  const int CX[4] = {0, 1, 1, 0}, CZ[4] = {0, 0, 1, 1};
  std::vector<vec3> ring;
  for (int i = 0; i < 4; i++) {
    const int cx = CX[i], cz = CZ[i], sx = cx ? 1 : -1, sz = cz ? 1 : -1;
    const bool outer = open(x + sx, y, z) && open(x, y, z + sz) && open(x + sx, y, z + sz);
    const vec3 p(x + cx, hc[cx][cz], z + cz);
    if (!outer) { ring.push_back(p); continue; }
    const float cut = 0.32f;
    // (the two points along its two edges, in the order the ring runs: from the previous corner's edge to the next's)
    const vec3 alongPrev = i == 0 ? vec3(0, 0, cut) : i == 1 ? vec3(-cut, 0, 0) : i == 2 ? vec3(0, 0, -cut) : vec3(cut, 0, 0);
    const vec3 alongNext = i == 0 ? vec3(cut, 0, 0) : i == 1 ? vec3(0, 0, cut) : i == 2 ? vec3(-cut, 0, 0) : vec3(0, 0, -cut);
    ring.push_back(p + alongPrev + vec3(0, droop * 0.12f, 0)); ring.push_back(p + alongNext + vec3(0, droop * 0.12f, 0));
  }
  auto sh = [](vec3 n) { return std::clamp(n.y >= 0 ? 0.8f + 0.2f * n.y : 0.8f + 0.3f * n.y, 0.5f, 1.f); };
  auto quadOut = [&](vec3 a, vec3 b, vec3 cc, vec3 dd, vec2 ua, vec2 ub, vec2 uc, vec2 ud, vec3 out, int t) {
    MV v[4] = {{a, ua, sky, bl, 0, 0}, {b, ub, sky, bl, 0, 0}, {cc, uc, sky, bl, 0, 0}, {dd, ud, sky, bl, 0, 0}};
    vec3 n = glm::cross(b - a, cc - a); if (glm::dot(n, n) < 1e-10f) n = glm::cross(cc - a, dd - a);
    if (glm::dot(n, out) < 0) std::swap(v[1], v[3]);
    const float s = sh(glm::normalize(out)); for (auto& q : v) q.shade = s;
    c.quad(d, v, t, NORMAL_NONE, Mat::NoRelief);
  };
  if (topOpen) {
    const vec3 m(x + 0.5f, y + 1 + (fillAt(0, 0) + fillAt(1, 1) + fillAt(1, 0) + fillAt(0, 1) >= 3.9f ? 0.04f : 0.f) - droop * 0.1f * (4 - (fillAt(0, 0) + fillAt(1, 1) + fillAt(1, 0) + fillAt(0, 1))), z + 0.5f);
    for (size_t i = 0; i < ring.size(); i++) {
      const vec3 a = ring[i], b = ring[(i + 1) % ring.size()];
      quadOut(a, b, m, m, vec2(a.x - x, a.z - z), vec2(b.x - x, b.z - z), vec2(0.5f), vec2(0.5f), vec3(0, 1, 0), tile);
    }
  }
  // the sides: down from the ring's edge where the cell beside is open, each layer flaring out at its foot over the one
  // under it (a cap's skirt in tiers, drooping); the cut corners' faces too
  const float bottom = (float)y + (isCap(x, y - 1, z) ? 0.f : 0.08f);
  const float flare = brown ? 0.1f : 0.2f;
  auto out2 = [&](vec3 q) { const vec3 o(q.x - (x + 0.5f), 0, q.z - (z + 0.5f)); return vec3(q.x + o.x * flare * 2, bottom, q.z + o.z * flare * 2); };
  for (size_t i = 0; i < ring.size(); i++) {
    const vec3 a = ring[i], b = ring[(i + 1) % ring.size()];
    const vec3 mid2 = (a + b) * 0.5f, out = vec3(mid2.x - (x + 0.5f), 0, mid2.z - (z + 0.5f));
    // (which side this edge runs along: a cut corner's diagonal is open by its corner)
    const bool diag = std::fabs(a.x - b.x) > 1e-3f && std::fabs(a.z - b.z) > 1e-3f;
    bool side = diag;
    if (!diag) {
      const int sx = std::fabs(a.x - b.x) < 1e-3f ? (a.x > x + 0.5f ? 1 : -1) : 0, sz = sx ? 0 : (a.z > z + 0.5f ? 1 : -1);
      side = open(x + sx, y, z + sz);
    }
    if (!side) continue;
    const float la = glm::length(vec2(a.x - b.x, a.z - b.z));
    quadOut(out2(a), out2(b), b, a, vec2(0, 1 - (bottom - y)), vec2(la, 1 - (bottom - y)), vec2(la, 1 - (b.y - y)), vec2(0, 1 - (a.y - y)), out, tile);
  }
  if (open(x, y - 1, z)) {   // its gills under it
    for (size_t i = 0; i < ring.size(); i++) {
      const vec3 a = out2(ring[i]), b = out2(ring[(i + 1) % ring.size()]), m(x + 0.5f, bottom + 0.06f, z + 0.5f);
      quadOut(a, b, m, m, vec2(a.x - x, a.z - z), vec2(b.x - x, b.z - z), vec2(0.5f), vec2(0.5f), vec3(0, -1, 0), stemT);
    }
  }
  return true;
}
} // namespace dq
