// render/land_mesh.cpp — a Smooth world's land surface for one section (render/land_mesh.h)
#include "render/land_mesh.h"
#include "world/land.h"
#include "world/shapes.h"
#include <cmath>

namespace dq {

bool landCoversFace(BlockId id, u8 carve) {
  const Registry& R = reg();
  return !carve && R.tOpaque[id] && R.tRender[id] == (u8)Render::Cube;
}

namespace {
constexpr int ND = 17;   // dual cells -1..15 on each axis (the lowest corner cell of each)
inline int di(int x, int y, int z) { return ((y + 1) * ND + (z + 1)) * ND + (x + 1); }

struct Dual { float p[3]; i8 n[3]; BlockId mat; u8 temp, humid; u32 lit; bool ok = false; };
}  // namespace

void buildLandMesh(const LandInput& in, LandMesh& out) {
  out.tris.clear();
  auto D = [&](int x, int y, int z) { return in.dens[LandInput::idx(x, y, z)]; };
  // the dual cells' points (only where a quad will need them: worked out on first use)
  static thread_local std::vector<Dual> dual; dual.assign((size_t)ND * ND * ND, Dual{});
  static thread_local std::vector<u8> done; done.assign(dual.size(), 0);
  auto point = [&](int x, int y, int z) -> const Dual& {
    const int k = di(x, y, z);
    Dual& d = dual[k];
    if (done[k]) return d;
    done[k] = 1;
    d.ok = landDualVertex(D, x, y, z, d.p);
    if (!d.ok) return d;
    // its normal: the distance's slope across the 8 cells (cubes count as a little inside)
    float g[3] = {0, 0, 0}; int topY = -99; BlockId mat = 0; int mx = x, mz = z; LightRgb L{}; bool matGround = false;
    for (int i = 0; i < 8; i++) {
      const int cx = x + (i & 1), cy = y + ((i >> 1) & 1), cz = z + ((i >> 2) & 1);
      const i8 v = D(cx, cy, cz);
      const float f = v == LAND_CUBE ? -0.5f : std::clamp(landDecode(v), -1.f, 1.f);
      g[0] += (i & 1) ? f : -f; g[1] += ((i >> 1) & 1) ? f : -f; g[2] += ((i >> 2) & 1) ? f : -f;
      const int ci = LandInput::idx(cx, cy, cz);
      // the highest ground: grass over dirt. Ground first: a flower or snow the land runs into (world/land.h landSeated) is
      // not what the land is made of (its slope was painted with the flower)
      if (landInside(v)) {
        const bool ground = landBlock(in.ids[ci]);
        if (ground ? (!matGround || cy > topY) : (!matGround && cy > topY)) { topY = cy; mat = in.ids[ci]; mx = cx; mz = cz; matGround = ground; }
      }
      if (v > 0) for (int c = 0; c < 3; c++) { L.s[c] = std::max(L.s[c], in.rgb[ci].s[c]); L.b[c] = std::max(L.b[c], in.rgb[ci].b[c]); }
    }
    {   // a thin cover lying on the land here (snow, ash, moss): the land is drawn as it (landPaintCover)
      int cy = -99; BlockId cover = 0;
      for (int i = 0; i < 8; i++) {
        const int qx = x + (i & 1), qy = y + ((i >> 1) & 1), qz = z + ((i >> 2) & 1), qi = LandInput::idx(qx, qy, qz);
        if (qy <= cy || !landPaintCover(in.ids[qi], in.meta[qi])) continue;
        const bool on = landInside(D(qx, qy, qz)) || (qy - 1 >= -1 && landInside(D(qx, qy - 1, qz)));
        if (on) { cy = qy; cover = in.ids[qi]; }
      }
      if (cover) { mat = cover; matGround = true; }
    }
    if (mat && !matGround && topY - 1 >= -1) {   // (only a seated thing's cell among the 8: the ground under it)
      const BlockId under = in.ids[LandInput::idx(mx, topY - 1, mz)];
      if (landBlock(under)) mat = under;
    }
    const float l = std::sqrt(g[0] * g[0] + g[1] * g[1] + g[2] * g[2]);
    for (int a = 0; a < 3; a++) d.n[a] = (i8)std::lround(l > 1e-6f ? g[a] / l * 127.f : (a == 1 ? 127.f : 0.f));
    d.mat = mat;
    const int ck = ((std::clamp(mz, -1, 16) + 1) * LandInput::N + (std::clamp(mx, -1, 16) + 1)) * 2;
    d.temp = in.climate[ck]; d.humid = in.climate[ck + 1];
    d.lit = packRgbLight(L);
    return d;
  };
  auto emit = [&](const Dual* q[4], BlockId flatMat) {
    auto vtx = [&](const Dual& d, u8 corner, const u16 m3[3]) {
      LandVertex v{};
      v.px = d.p[0]; v.py = d.p[1]; v.pz = d.p[2];
      v.nx = d.n[0]; v.ny = d.n[1]; v.nz = d.n[2];
      v.corner = corner; v.mat[0] = m3[0]; v.mat[1] = m3[1]; v.mat[2] = m3[2];
      v.tint[0] = d.temp; v.tint[1] = d.humid; v.tint[2] = traits(m3[corner]).tint;
      v.lit = d.lit;
      out.tris.push_back(v);
    };
    auto tri = [&](const Dual& a, const Dual& b, const Dual& c) {
      const u16 m3[3] = {flatMat ? flatMat : (a.mat ? a.mat : b.mat ? b.mat : c.mat),
                         flatMat ? flatMat : (b.mat ? b.mat : a.mat ? a.mat : c.mat),
                         flatMat ? flatMat : (c.mat ? c.mat : a.mat ? a.mat : b.mat)};
      vtx(a, 0, m3); vtx(b, 1, m3); vtx(c, 2, m3);
    };
    tri(*q[0], *q[1], *q[2]); tri(*q[0], *q[2], *q[3]);
  };
  // every pair of neighbouring cells with its lower one in this section, along each axis
  for (int y = 0; y < 16; y++) for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) {
    const i8 a = D(x, y, z);
    for (int ax = 0; ax < 3; ax++) {
      const int bx = x + (ax == 0), by = y + (ax == 1), bz = z + (ax == 2);
      const i8 b = D(bx, by, bz);
      const bool la = landInside(a), lb = landInside(b);
      if (la == lb) continue;                                   // both land or both not
      const i8 other = la ? b : a;
      BlockId flat = 0;
      if (other == LAND_CUBE) {                                 // land against a cube: only where the cube leaves the face open
        const int oi = la ? LandInput::idx(bx, by, bz) : LandInput::idx(x, y, z);
        if (landCoversFace(in.ids[oi], in.carve[oi])) continue;
        flat = la ? in.ids[LandInput::idx(x, y, z)] : in.ids[LandInput::idx(bx, by, bz)];
      }
      // the 4 dual cells round the pair: the same on the pair's axis, this cell and the one below on the other two
      const int u = (ax + 1) % 3, v = (ax + 2) % 3;
      const Dual* q[4];
      bool ok = true;
      for (int k = 0; k < 4 && ok; k++) {
        int m[3] = {x, y, z};
        m[u] -= (k == 0 || k == 3) ? 1 : 0;
        m[v] -= (k == 0 || k == 1) ? 1 : 0;
        q[k] = &point(m[0], m[1], m[2]);
        ok = q[k]->ok;
      }
      if (!ok) continue;
      if (!la) std::swap(q[1], q[3]);                           // (facing the open cell: -axis when the land is the upper one)
      emit(q, flat);
    }
  }
}

} // namespace dq
