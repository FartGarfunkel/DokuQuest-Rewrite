// render/tree_mesh.cpp — see tree_mesh.h
#include "render/tree_mesh.h"
#include "sim/dyntree.h"
#include "world/land.h"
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
  // (as many cards as show: a leaf in a crown's skin, one face out, needs fewer than one standing clear)
  const int n = c.opt.foliage >= 2 ? std::min(5, 2 + open) : std::min(3, 1 + open);
  const vec3 mid(x + 0.5f, y + 0.5f, z + 0.5f);
  const u8 mat = Mat::Cutout | Mat::NoRelief;
  for (int k = 0; k < n; k++) {
    const float yaw = (k + h01(wx, wy, wz, 10 + k) * 0.7f) * (TAU_F * 0.5f / n) + h01(wx, wy, wz, 9) * TAU_F;
    const float tilt = (h01(wx, wy, wz, 20 + k) - 0.5f) * 1.1f;
    const vec3 u(std::cos(yaw), 0, std::sin(yaw));
    const vec3 up(0, 1, 0), w = glm::cross(u, up);
    const vec3 vv = up * std::cos(tilt) + w * std::sin(tilt);
    const vec3 ctr = mid + vec3(h01(wx, wy, wz, 30 + k) - 0.5f, h01(wx, wy, wz, 40 + k) - 0.5f, h01(wx, wy, wz, 50 + k) - 0.5f) * 0.25f;
    float hw = 0.62f + 0.18f * h01(wx, wy, wz, 60 + k);
    // no corner more than LEAF_CARD_REACH past the cell
    for (int axis = 0; axis < 3; axis++) {
      const float ext = hw * (std::fabs(u[axis]) + std::fabs(vv[axis]));
      const float room = std::min(ctr[axis] - (mid[axis] - 0.5f - LEAF_CARD_REACH), (mid[axis] + 0.5f + LEAF_CARD_REACH) - ctr[axis]);
      if (ext > room && ext > 0) hw *= room / ext;
    }
    const float sh = 0.85f + 0.15f * h01(wx, wy, wz, 70 + k);
    MV v[4] = {{ctr - u * hw - vv * hw, {0, 1}, sky, bl, sh, Sway::Leaves}, {ctr + u * hw - vv * hw, {1, 1}, sky, bl, sh, Sway::Leaves},
               {ctr + u * hw + vv * hw, {1, 0}, sky, bl, sh, Sway::Leaves}, {ctr - u * hw + vv * hw, {0, 0}, sky, bl, sh, Sway::Leaves}};
    c.quad2(d, v, tile, NORMAL_NONE, mat);
  }
  c.tint = 0xFFFFFF; c.tintKind = 0;
  (void)meta;
  return true;
}

} // namespace dq
