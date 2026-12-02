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
// A huge mushroom or fungus is drawn whole from the top of its stem (MeshInput::caps: found round the section as it is
// gathered): a round cap over the blocks of its cap (which draw nothing then), the stem round, tapering and bowed.
namespace dq {
namespace {
// 1 a red mushroom's cap, 2 a brown one's, 3 a crimson fungus's wart, 4 a warped one's, 5 a shroomlight; stems: 9
u8 hugeKind(const Registry& R, BlockId b) {
  if (!b) return 0;
  static std::mutex mx; static std::vector<u8> is; static size_t built = 0;
  std::lock_guard<std::mutex> lk(mx);
  if (built != R.blocks.size()) {
    built = R.blocks.size(); is.assign(R.blocks.size(), 0);
    const std::pair<const char*, u8> K[] = {{"red_mushroom_block", 1}, {"brown_mushroom_block", 2}, {"nether_wart_block", 3}, {"warped_wart_block", 4}, {"shroomlight", 5},
                                            {"mushroom_stem", 9}, {"crimson_stem", 9}, {"warped_stem", 9}};
    for (auto& [k, v] : K) if (const BlockId id = R.blockId(k)) is[id] = v;
  }
  return b < is.size() ? is[b] : 0;
}
struct CapShape { float R, rise, drop, curl; };   // (radius; apex over the cap's top layer; rim under it; the rim's curl under)
CapShape capShape(u8 kind, u32 h) {
  const float v = 0.9f + 0.2f * ((h & 255) / 255.f);
  switch (kind) {
    case 2: return {3.45f * v, 0.15f, 0.75f, 0.35f};    // a brown: a wide, gently domed disc, a thick rounded rim
    case 3: case 4: return {3.15f * v, 0.35f, 2.7f, 0.25f};   // a fungus: a deep drooping dome
    default: return {3.25f * v, 0.3f, 2.6f, 0.3f};      // a red: a round dome over its hanging sides, its rim curled under
  }
}
}   // namespace

bool hugePlantBlock(const Registry& R, BlockId id) { return hugeKind(R, id) != 0; }

void findHugeCapsIn(MeshInput& in) {   // (the input's own cells: a test's section, whose mushrooms stand inside it)
  const Registry& R = reg();
  in.caps.clear();
  for (int y = MeshInput::Y0; y < 16; y++) for (int z = -1; z <= 16; z++) for (int x = -1; x <= 16; x++) {
    const BlockId b = in.ids[MeshInput::idx(x, y, z)], a = in.ids[MeshInput::idx(x, y + 1, z)];
    const u8 ka = hugeKind(R, a);
    if (hugeKind(R, b) == 9 && ka >= 1 && ka <= 4) in.caps.push_back({ivec3(x, y, z), ka});
  }
}

bool emitHugePlant(MeshCtx& c, std::vector<ChunkVertex>& d, BlockId id, int x, int y, int z, u8 meta) {
  (void)meta;
  if (!c.opt.detail || c.opt.foliage == 0) return false;   // (foliage detail Low: the blocks)
  const Registry& R = c.R;
  const u8 kind = hugeKind(R, id);
  if (!kind) return false;
  const int wx = c.wx0 + x, wz = c.wz0 + z;
  auto capOf = [&](const std::pair<ivec3, u8>& cp) { return capShape(cp.second, hash32(c.wx0 + cp.first.x, 0, c.wz0 + cp.first.z, 0x5C0B)); };
  // (lit by the brightest open cell beside it)
  float sky = 0, bl = (float)R.tLight[id];
  { static const int NX6[6] = {1, -1, 0, 0, 0, 0}, NY6[6] = {0, 0, 1, -1, 0, 0}, NZ6[6] = {0, 0, 0, 0, 1, -1};
    for (int f = 0; f < 6; f++) {
      const int ax = x + NX6[f], ay = y + NY6[f], az = z + NZ6[f];
      if (c.fillsCell(ax, ay, az)) continue;
      sky = std::max<float>(sky, (float)c.skyAt(ax, ay, az)); bl = std::max<float>(bl, (float)c.blAt(ax, ay, az));
    } }
  if (kind != 9) {   // a cap's block: under a round cap that its stem draws, nothing of its own (a shroomlight a glowing lump in it)
    for (const auto& cp : c.in.caps) {
      const CapShape S = capOf(cp);
      const float dx = x + 0.5f - (cp.first.x + 0.5f), dz = z + 0.5f - (cp.first.z + 0.5f), dy = (float)(y - (cp.first.y + 1));
      if (dx * dx + dz * dz > (S.R + 1.5f) * (S.R + 1.5f) || dy < -S.drop - 1.5f || dy > 3.f) continue;
      if (kind == 5 && dx * dx + dz * dz < (S.R - 0.4f) * (S.R - 0.4f)) {   // (one well inside its cap: a glow showing through it)
        const int t = R.block(id).faces[0];
        const vec3 m(x + 0.5f, y + 0.5f, z + 0.5f);
        const int N = 6;
        for (int i = 0; i < N; i++) for (int j = 0; j < 3; j++) {
          auto pt = [&](int ii, int jj) { const float th = PI * jj / 3, ph = TAU_F * ii / N; return m + vec3(std::sin(th) * std::cos(ph), -std::cos(th), std::sin(th) * std::sin(ph)) * 0.42f; };
          MV v[4] = {{pt(i, j), {0, 0}, 15, 15, 1, 0}, {pt(i + 1, j), {1, 0}, 15, 15, 1, 0}, {pt(i + 1, j + 1), {1, 1}, 15, 15, 1, 0}, {pt(i, j + 1), {0, 1}, 15, 15, 1, 0}};
          c.quad2(d, v, t, NORMAL_NONE, Mat::NoRelief);
        }
      }
      return true;
    }
    return false;   // (a player's mushroom blocks: blocks)
  }
  // a stem: round, thick at its foot, tapering, bowed a little along its height; a fungus's stem only at its top (the
  // rest of it is a round trunk: emitTrunkLog)
  const u8 above = hugeKind(R, c.at(x, y + 1, z));
  const bool top = above >= 1 && above <= 4;
  const bool mushroomStem = R.block(id).key == "mushroom_stem";
  if (!mushroomStem && !top) return false;
  int foot = y; while (foot > MeshInput::Y0 && hugeKind(R, c.at(x, foot - 1, z)) == 9) foot--;
  int head = y; while (head < 16 && hugeKind(R, c.at(x, head + 1, z)) == 9) head++;
  const float len = (float)(head + 1 - foot);
  const u32 hh = hash32(wx, 0, wz, 0xB0E5);
  const vec3 bowDir(std::cos((hh & 1023) / 1023.f * TAU_F), 0, std::sin((hh & 1023) / 1023.f * TAU_F));
  auto bow = [&](float yy) { const float f = std::clamp((yy - foot) / std::max(1.f, len), 0.f, 1.f); return bowDir * (0.16f * std::sin(PI * f)); };
  auto rad = [&](float yy) { const float f = std::clamp((yy - foot) / std::max(1.f, len), 0.f, 1.f); return 0.46f - 0.12f * f; };
  const int stemT = R.block(id).faces[0];
  WoodDraw W{c, d, stemT, R.block(id).faces[2] >= 0 ? R.block(id).faces[2] : stemT, sky, bl, (u8)Mat::NoRelief};
  const vec3 ax(x + 0.5f, 0, z + 0.5f);
  const Frame fr = frameOf(ivec3(0, 1, 0));
  float a = (float)y; const float b = (float)y + 1 + (top ? 0.35f : 0.f);
  if (y == foot && mushroomStem) { W.tube(ax + vec3(0, y + 0.35f, 0), rad(y + 0.35f), ax + vec3(0, (float)y, 0), 0.74f, fr, 8, false, false); a = y + 0.35f; }
  W.tube(ax + bow(a) + vec3(0, a, 0), rad(a), ax + bow(b) + vec3(0, b, 0), rad(b), fr, 8, false, false);
  if (!top) return true;
  // its cap: a round dome (a brown's a wide gentle disc) over the blocks of its cap, its rim curling under, its gills a
  // shallow cone up to the stem; each facet its cap's own picture (the cap block's), the gills the stem's
  const BlockId capId = c.at(x, y + 1, z);
  const int capT = R.block(capId).faces[0];
  {   // (the cap lit by the open air over it, not the stem's: its stem's top is shut in by the cap)
    for (int k = 2; k <= 7 && y + k <= 16; k++) if (!c.fillsCell(x, y + k, z)) { sky = std::max<float>(sky, (float)c.skyAt(x, y + k, z)); bl = std::max<float>(bl, (float)c.blAt(x, y + k, z)); }
    for (int k = 0; k < 4; k++) { const int ox = x + (k == 0 ? 4 : k == 1 ? -4 : 0), oz = z + (k == 2 ? 4 : k == 3 ? -4 : 0);
      if (ox >= -1 && ox <= 16 && oz >= -1 && oz <= 16 && !c.fillsCell(ox, y, oz)) { sky = std::max<float>(sky, (float)c.skyAt(ox, y, oz)); bl = std::max<float>(bl, (float)c.blAt(ox, y, oz)); } }
    if (sky < 1 && bl < 1) sky = 10;   // (all of what it could see out of beyond this section: lit as a cap out in the open is)
  }
  const CapShape S = capShape(above, hash32(wx, 0, wz, 0x5C0B));
  const vec3 tilt = vec3(((hh >> 10) & 255) / 255.f - 0.5f, 0, ((hh >> 18) & 255) / 255.f - 0.5f) * 0.3f;
  const float topY = (float)y + 2;   // (the top of the cap's first layer: over the stem's top)
  const vec3 C(x + 0.5f, topY + S.rise, z + 0.5f);
  const float rimY = topY - S.drop;
  const int SEG = 12, RINGS = 5;
  auto domePt = [&](int ring, int seg) {   // ring 0: the apex, RINGS: the rim; past it the curl under
    const float ph = TAU_F * seg / SEG;
    const float t = (float)ring / RINGS, th = t * PI * 0.5f;
    const float r = above == 2 ? S.R * std::pow(t, 0.7f) : S.R * std::sin(th);   // (a brown's spreads out flat at once; a dome rounds over)
    const float yy = above == 2 ? C.y - (C.y - rimY) * t * t : rimY + (C.y - rimY) * std::cos(th);
    return vec3(C.x + std::cos(ph) * r, yy, C.z + std::sin(ph) * r) + tilt * t;
  };
  auto quad = [&](vec3 p0, vec3 p1, vec3 p2, vec3 p3, int t, vec3 outHint) {
    MV v[4] = {{p0, {0, 0}, sky, bl, 0, 0}, {p1, {1, 0}, sky, bl, 0, 0}, {p2, {1, 1}, sky, bl, 0, 0}, {p3, {0, 1}, sky, bl, 0, 0}};
    vec3 n = glm::cross(p1 - p0, p2 - p0); if (glm::dot(n, n) < 1e-10f) n = glm::cross(p2 - p0, p3 - p0);
    if (glm::dot(n, outHint) < 0) { std::swap(v[1], v[3]); n = -n; }
    const vec3 nn = glm::dot(n, n) > 1e-12f ? glm::normalize(n) : vec3(0, 1, 0);
    const float shd = std::clamp(nn.y >= 0 ? 0.78f + 0.22f * nn.y : 0.78f + 0.3f * nn.y, 0.45f, 1.f);
    for (auto& q : v) q.shade = shd;
    c.quad(d, v, t, NORMAL_NONE, Mat::NoRelief);
  };
  for (int ring = 0; ring < RINGS; ring++) for (int sg = 0; sg < SEG; sg++) {
    const vec3 p0 = domePt(ring, sg), p1 = domePt(ring, sg + 1), p2 = domePt(ring + 1, sg + 1), p3 = domePt(ring + 1, sg);
    quad(p0, p1, p2, p3, capT, (p0 + p1 + p2 + p3) * 0.25f - (C - vec3(0, S.R, 0)));
  }
  // the rim: curling under (a brown's thick round edge), then the gills in to the stem
  const vec3 stemTop = ax + vec3(0, (float)y + 1.2f, 0);
  for (int sg = 0; sg < SEG; sg++) {
    const float a0 = TAU_F * sg / SEG, a1 = TAU_F * (sg + 1) / SEG;
    const vec3 r0 = domePt(RINGS, sg), r1 = domePt(RINGS, sg + 1);
    auto curl = [&](vec3 p, float ang) { return vec3(C.x + std::cos(ang) * S.R * (1 - S.curl * 0.35f), p.y - S.curl, C.z + std::sin(ang) * S.R * (1 - S.curl * 0.35f)) + tilt; };
    const vec3 c0 = curl(r0, a0), c1 = curl(r1, a1);
    quad(r0, r1, c1, c0, capT, vec3(std::cos((a0 + a1) * 0.5f), -0.3f, std::sin((a0 + a1) * 0.5f)));
    quad(c0, c1, stemTop + vec3(std::cos(a1), 0, std::sin(a1)) * 0.36f, stemTop + vec3(std::cos(a0), 0, std::sin(a0)) * 0.36f, stemT, vec3(0, -1, 0));
  }
  return true;
}
} // namespace dq
