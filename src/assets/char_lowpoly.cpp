// assets/char_lowpoly.cpp — the low-poly character body (see char_lowpoly.h). All of the geometry is made here.
// A part is its skin box cut only where its shape bends (the keys of its profile, the corner columns, a ridge), so a
// sleeve is a tapered prism and a chest a few bevelled planes; each plane carries its place in the skin and the shader
// paints it texel for texel. Ends (hands, boots) are a second profile below a row found in the skin, joined to the limb
// by a small ledge (a cuff over a wrist, a boot top round a trouser leg). The head's hair, hat and beard are found in
// the skin's head pixels and built as solid pieces round the head (planHead, sculptHead).
#include "assets/char_lowpoly.h"
#include "assets/look_parts.h"
#include "assets/armor3d.h"
#include <cmath>
#include <algorithm>
#include <functional>

namespace dq {
namespace {
int g_look = 1;
constexpr int TEX_W = 64, TEX_H = 128;
constexpr float PRINT_V = 64;   // the lower half of the picture: the outer layer less what was built as a solid piece

// one key of a profile: at model height y the cross-section is scaled (sx, sz) about the box's middle, moved ox outward
// rf / rb: the front / the back pushed out this far along its middle line (a ridge: two planes instead of one); oz: moved back
struct Key { float y, sx, sz, ox, rf = 0, rb = 0, oz = 0; };
struct Shape {
  vec3 mn{0}, mx{0};             // the skin box (model pixels)
  std::vector<Key> prof[2];      // 0 the part, 1 its end (hand / boot): rows below endRows
  int endRows = 0;               // skin rows from the bottom shaped by prof[1] (0: none)
  bool ledge = false;            // the two profiles differ where they meet: close the step
  float chamfer = 0;             // how far the box's upright corners are cut in (pixels)
  float toe = 0, toeTop = 0;     // the front pushed forward this far at the sole, from this height down
  float side = 1;                // +1 the right limb, -1 the left (which way "outward" is)
  // sloped shoulders: above slopeY the top comes down by slope0 at the inner edge (the middle, for the torso) and by
  // slope0 + slope1 at the outer edge
  float slopeY = 1e9f, slope0 = 0, slope1 = 0; bool slopeMid = false;
  float hemY = -1e9f, hemDrop = 0;   // below hemY the part is drawn down, by hemDrop at its bottom edge (a hem hanging over the hips)
};

Key keyAt(const std::vector<Key>& P, float y) {
  if (P.empty()) return {y, 1, 1, 0};
  if (y <= P.front().y) return P.front();
  if (y >= P.back().y) return P.back();
  for (size_t i = 1; i < P.size(); i++) if (y <= P[i].y) {
    const Key& a = P[i - 1]; const Key& b = P[i];
    float k = (y - a.y) / std::max(1e-5f, b.y - a.y);
    return {y, a.sx + (b.sx - a.sx) * k, a.sz + (b.sz - a.sz) * k, a.ox + (b.ox - a.ox) * k, a.rf + (b.rf - a.rf) * k, a.rb + (b.rb - a.rb) * k, a.oz + (b.oz - a.oz) * k};
  }
  return P.back();
}

// a point of the box (or of a shell round it) -> where the shaped part has it
vec3 deform(const Shape& S, vec3 p, int seg) {
  const vec3 c = (S.mn + S.mx) * 0.5f, h = (S.mx - S.mn) * 0.5f;
  float x = p.x - c.x, z = p.z - c.z;
  const float w = clampv(z / h.z, -1.3f, 1.3f);
  if (S.chamfer > 0) {   // the corner column of pixels on each side turns in: an eight-sided section
    float eu = clampv(std::fabs(x) - (h.x - 1), 0.f, 1.f), ev = clampv(std::fabs(z) - (h.z - 1), 0.f, 1.f);
    float pull = S.chamfer * eu * ev;
    x -= (x < 0 ? -pull : pull); z -= (z < 0 ? -pull : pull);
  }
  const Key k = keyAt(S.prof[seg], p.y);
  x *= k.sx; z *= k.sz;
  // (the ridge measured across the shaped part against one width, so each half of the front stays one plane as the part
  // widens and narrows up its height)
  z += w * (w < 0 ? k.rf : k.rb) * (1 - std::min(1.f, std::fabs(x) / (h.x * 1.15f)));
  float y = p.y;
  if (p.y > S.slopeY) {
    float up = clampv((p.y - S.slopeY) / std::max(0.01f, S.mx.y - S.slopeY), 0.f, 1.3f);
    float out = S.slopeMid ? std::min(1.2f, std::fabs(p.x - c.x) / h.x) : clampv(((p.x - c.x) * S.side / h.x + 1) * 0.5f, 0.f, 1.f);
    y -= up * (S.slope0 + S.slope1 * out);
  }
  if (p.y < S.hemY) y -= S.hemDrop * (S.hemY - p.y) / std::max(0.01f, S.hemY - S.mn.y);
  if (S.toe > 0 && p.y < S.toeTop && z < 0) {   // a toe cap one pixel high, the instep sloping back up to the ankle
    float t = clampv((S.toeTop - p.y) / std::max(0.01f, S.toeTop - 1), 0.f, 1.f);
    z -= S.toe * t * std::min(1.2f, -z / (h.z * k.sz));
  }
  return vec3(c.x + x + k.ox * S.side, y, c.z + z + k.oz);
}

const vec3 NRM[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
const int RING[4] = {5, 1, 4, 0};   // the upright faces going round to the right, as seen from outside: front, left, back, right

struct Out {
  LowPolyMesh* m; vec3 pivot;
  bool inward = false;   // every plane turned to face the other way, at most shade 1: a shell's inside (an armour item)
  void vert(vec3 p, u8 nao, u32 rgba) {
    vec3 g = (p - pivot - m->origin) / m->voxel;
    VoxelVertex v;
    v.x = (u16)clampv((int)std::lround(g.x), 0, 65535); v.y = (u16)clampv((int)std::lround(g.y), 0, 65535); v.z = (u16)clampv((int)std::lround(g.z), 0, 65535);
    v.nao = nao; v.pad = 0; v.rgba = rgba;
    m->md.verts.push_back(v);
  }
  // a plane painted with the skin: uv = its corners' places in the picture (texels). hint: the way it faces (its
  // corners are turned round to suit); shade 3 full .. 0 dark (an underside, a cut end)
  void quad(const vec3 q[4], const vec2 uv[4], vec3 hint, int shade = 3) {
    vec3 n = glm::cross(q[1] - q[0], q[2] - q[0]) + glm::cross(q[2] - q[0], q[3] - q[0]);
    if (glm::dot(n, n) < 1e-9f) return;
    const bool flip = (glm::dot(n, hint) < 0) != inward;
    if (inward) shade = std::min(shade, 1);
    const vec2 c = (uv[0] + uv[1] + uv[2] + uv[3]) * 0.25f;
    for (int k = 0; k < 4; k++) {
      const int i = flip ? (4 - k) & 3 : k;
      vec2 t = uv[i];   // (a hair inside its own texels, so an edge never takes its neighbour's)
      t.x += t.x > c.x + 0.02f ? -1.f / 32 : t.x < c.x - 0.02f ? 1.f / 32 : 0;
      t.y += t.y > c.y + 0.02f ? -1.f / 32 : t.y < c.y - 0.02f ? 1.f / 32 : 0;
      vert(q[i], (u8)(VOXEL_FACE_TEX | clampv(shade, 0, 3) << 3), voxelPackUV(t));
    }
  }
  void flat(const vec3 q[4], u32 col) { for (int i = 0; i < 4; i++) vert(q[i], (u8)(VOXEL_FACE_FLAT | 3 << 3), col | 0xFF000000u); }
};

struct PartBuild {
  const VoxelTexture& T; const SkinPartDef& d; const Shape& S;
  ivec3 n;
  float k = 1;                              // texels of the picture a skin pixel (an armour picture: ARMOUR_K)
  float capOut = 1e9f;                      // how far a closed end stands out past the part, at most (a boot's sole: not under the ground)
  std::array<SkinRect, 6> RB, RO;
  std::vector<float> cx, cz;                // where the faces across x / across z are cut (skin columns)

  PartBuild(const VoxelTexture& T_, const SkinPartDef& d_, const Shape& S_, bool midX, bool midZ) : T(T_), d(d_), S(S_), n(d_.sz) {
    RB = skinRects(d.uv.x, d.uv.y, d.sz.x, d.sz.y, d.sz.z);
    RO = skinRects(d.ov.x, d.ov.y, d.sz.x, d.sz.y, d.sz.z);
    auto cut = [&](int w, bool mid) {
      std::vector<float> v{0, (float)w};
      if (S.chamfer > 0) { v.push_back(1); v.push_back((float)w - 1); }
      if (mid) v.push_back((float)(w / 2));
      std::sort(v.begin(), v.end()); v.erase(std::unique(v.begin(), v.end()), v.end());
      return v;
    };
    cx = cut(n.x, midX && n.x % 2 == 0); cz = cut(n.z, midZ);
  }
  const std::vector<float>& cols(int f) const { return f >= 4 ? cx : cz; }
  int nf(int f) const { return f >= 4 ? n.x : n.z; }
  // a point of an upright face: column u of its skin (0 at the viewer's left), height y, t proud of the box. scaled:
  // the columns spread over the box grown by t, so the faces of a shell meet at its corners
  vec3 P(int f, float u, float y, float t, bool scaled = true) const {
    const float w = (float)nf(f), U = scaled && t != 0 ? -t + u * (w + 2 * t) / w : u;
    switch (f) {
      case 5: return {S.mx.x - U, y, S.mn.z - t};
      case 1: return {S.mn.x - t, y, S.mn.z + U};
      case 4: return {S.mn.x + U, y, S.mx.z + t};
      default: return {S.mx.x + t, y, S.mx.z - U};
    }
  }
  // the same point's place in the skin (row: skin rows up from the part's bottom)
  vec2 UV(const std::array<SkinRect, 6>& R, int f, float u, float row, float dv = 0) const { return vec2(R[f].x + u, R[f].y + n.y - row + dv) * k; }
  vec2 pix(const std::array<SkinRect, 6>& R, int f, int i, int j, float dv = 0) const {   // the middle of a pixel
    return vec2(R[f].x + clampv(i, 0, nf(f) - 1) + 0.5f, R[f].y + n.y - 1 - clampv(j, 0, n.y - 1) + 0.5f + dv) * k;
  }
  bool opaqueAt(vec2 uv) const { return T.at((int)std::floor(uv.x), (int)std::floor(uv.y))[3] >= 128; }
  bool opq(int f, int i, int j) const { return i >= 0 && j >= 0 && i < nf(f) && j < n.y && opaqueAt(pix(RO, f, i, j)); }
  bool anyOpaque(const vec2 uv[4]) const {
    vec2 lo = glm::min(glm::min(uv[0], uv[1]), glm::min(uv[2], uv[3])), hi = glm::max(glm::max(uv[0], uv[1]), glm::max(uv[2], uv[3]));
    const int x0 = (int)std::floor(lo.x + 0.01f), x1 = std::max(x0 + 1, (int)std::ceil(hi.x - 0.01f)), y0 = (int)std::floor(lo.y + 0.01f), y1 = std::max(y0 + 1, (int)std::ceil(hi.y - 0.01f));
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) if (T.at(x, y)[3] >= 128) return true;
    return false;
  }
  int segAt(float y) const { return S.endRows && y < S.mn.y + S.endRows ? 1 : 0; }
  // the heights a part bends at between ya and yb
  std::vector<float> ylines(float ya, float yb) const {
    std::vector<float> v{ya, yb};
    auto add = [&](float y) { if (y > ya + 0.01f && y < yb - 0.01f) v.push_back(y); };
    const float ye = S.mn.y + S.endRows;
    for (int sg = 0; sg < 2; sg++) for (const Key& k : S.prof[sg]) if (!S.endRows || (sg ? k.y < ye : k.y > ye)) add(k.y);
    add(S.slopeY); add(S.hemY);
    if (S.toe > 0) { add(S.toeTop); add(1); }
    if (S.endRows) add(ye);
    std::sort(v.begin(), v.end());
    v.erase(std::unique(v.begin(), v.end(), [](float a, float b) { return std::fabs(a - b) < 0.01f; }), v.end());
    return v;
  }

  // one layer of the skin (R: its rects) over rows j0..j1, t proud of the part. A real end takes the skin's top / bottom
  // face; a cut end (a limb half's) is closed in one colour, on the skin's own layer only. base: every plane is drawn;
  // otherwise only those with something painted on them. dv: which half of the picture.
  void skin(Out& o, const std::array<SkinRect, 6>& R, float t, int j0, int j1, bool topReal, bool botReal, bool base, float dv = 0) const {
    const float ya = S.mn.y + j0, yb = S.mn.y + j1;
    const std::vector<float> ys = ylines(ya, yb);
    const size_t nb = ys.size() - 1;
    const float te = std::min(t, capOut);
    auto ypos = [&](size_t i) { return ys[i] + (t > 0 && i == 0 && botReal ? -te : t > 0 && i == nb && topReal ? te : 0); };
    for (int f : RING) {
      const std::vector<float>& c = cols(f);
      for (size_t b = 0; b < nb; b++) {
        const int seg = segAt((ys[b] + ys[b + 1]) * 0.5f);
        const float r0 = ys[b] - S.mn.y, r1 = ys[b + 1] - S.mn.y;
        for (size_t a = 0; a + 1 < c.size(); a++) {
          vec2 uv[4] = {UV(R, f, c[a], r0, dv), UV(R, f, c[a + 1], r0, dv), UV(R, f, c[a + 1], r1, dv), UV(R, f, c[a], r1, dv)};
          if (!base && !anyOpaque(uv)) continue;
          vec3 q[4] = {P(f, c[a], ypos(b), t), P(f, c[a + 1], ypos(b), t), P(f, c[a + 1], ypos(b + 1), t), P(f, c[a], ypos(b + 1), t)};
          for (vec3& p : q) p = deform(S, p, seg);
          o.quad(q, uv, NRM[f]);
        }
      }
    }
    auto X = [&](float x) { return S.mn.x + (t > 0 ? -t + x * (n.x + 2 * t) / n.x : x); };
    auto Z = [&](float z) { return S.mn.z + (t > 0 ? -t + z * (n.z + 2 * t) / n.z : z); };
    for (int e = 0; e < 2; e++) {
      const bool real = e ? topReal : botReal;
      if (!real && !base) continue;
      const float y = ypos(e ? nb : 0);
      const int seg = segAt(e ? yb - 0.01f : ya + 0.01f), fc = e ? 2 : 3;
      for (size_t a = 0; a + 1 < cx.size(); a++) for (size_t b = 0; b + 1 < cz.size(); b++) {
        const float x0 = cx[a], x1 = cx[a + 1], z0 = cz[b], z1 = cz[b + 1];
        vec2 uv[4];
        if (real) {
          auto tu = [&](float x, float z) { return vec2(R[fc].x + n.x - x, R[fc].y + (e ? n.z - z : z) + dv) * k; };
          uv[0] = tu(x0, z0); uv[1] = tu(x1, z0); uv[2] = tu(x1, z1); uv[3] = tu(x0, z1);
          if (!base && !anyOpaque(uv)) continue;
        } else uv[0] = uv[1] = uv[2] = uv[3] = pix(R, 5, n.x / 2, e ? j1 - 1 : j0, dv);
        vec3 q[4] = {{X(x0), y, Z(z0)}, {X(x1), y, Z(z0)}, {X(x1), y, Z(z1)}, {X(x0), y, Z(z1)}};
        for (vec3& p : q) p = deform(S, p, seg);
        o.quad(q, uv, vec3(0, e ? 1.f : -1.f, 0), real ? 3 : 2);
      }
    }
    if (S.ledge && S.endRows > j0 && S.endRows < j1) {   // the step between the limb and its end (it can face up or down)
      const float y = S.mn.y + S.endRows;
      for (int f : RING) {
        const std::vector<float>& c = cols(f);
        for (size_t a = 0; a + 1 < c.size(); a++) {
          const vec2 m = pix(R, f, (int)((c[a] + c[a + 1]) * 0.5f), S.endRows, dv);
          if (!base && !opaqueAt(m)) continue;
          const vec3 e0 = P(f, c[a], y, t), e1 = P(f, c[a + 1], y, t);
          vec3 q[4] = {deform(S, e0, 0), deform(S, e1, 0), deform(S, e1, 1), deform(S, e0, 1)};
          vec2 uv[4] = {m, m, m, m};
          o.quad(q, uv, vec3(0, 1, 0), 1); o.quad(q, uv, vec3(0, -1, 0), 1);
        }
      }
    }
  }
  // the outer layer's edges, where it stops up or down a part (a hem, the end of a sleeve): closed back to the part
  // (closeEnds: an end that isn't closed by its picture gets a hem too, where the layer simply stops: a piece of armour)
  void rims(Out& o, float t, int j0, int j1, bool topReal, bool botReal, bool closeEnds = false) const {
    bool cap[2] = {false, false};
    for (int e = 0; e < 2; e++) { const SkinRect& r = RO[e ? 2 : 3]; for (int y = 0; y < r.h && !cap[e]; y++) for (int x = 0; x < r.w; x++) if (T.at((int)((r.x + x + 0.5f) * k), (int)((r.y + y + 0.5f) * k))[3] >= 128) { cap[e] = true; break; } }
    if (closeEnds) { cap[0] = cap[0] && botReal; cap[1] = cap[1] && topReal; }
    for (int f : RING) {
      const std::vector<float>& c = cols(f);
      for (int r = j0; r <= j1; r++) {
        if (!closeEnds && ((r == j0 && !botReal) || (r == j1 && !topReal))) continue;
        auto state = [&](int i) { const bool up = r < j1 ? opq(f, i, r) : cap[1], dn = r > j0 ? opq(f, i, r - 1) : cap[0]; return up == dn ? 0 : up ? 1 : 2; };
        for (size_t a = 0; a + 1 < c.size(); a++) {
          const int i1 = (int)std::lround(c[a + 1]);
          for (int i = (int)std::lround(c[a]); i < i1;) {
            const int st = state(i);
            int e = i + 1;
            while (e < i1 && state(e) == st) e++;
            if (st) {
              const float y = S.mn.y + r, yo = y + (r == j1 && topReal ? std::min(t, capOut) : r == j0 && botReal ? -std::min(t, capOut) : 0);
              const int seg = segAt(y + (st == 1 ? 0.01f : -0.01f));
              vec3 q[4] = {P(f, (float)i, yo, t), P(f, (float)e, yo, t), P(f, (float)e, y, 0), P(f, (float)i, y, 0)};
              for (vec3& p : q) p = deform(S, p, seg);
              const vec2 m = pix(RO, f, (i + e) / 2, st == 1 ? r : r - 1);
              vec2 uv[4] = {m, m, m, m};
              o.quad(q, uv, vec3(0, st == 1 ? -1.f : 1.f, 0), 2);
            }
            i = e;
          }
        }
      }
    }
  }
  // the outer layer's edges up and down a part, where it stops part way round (a jacket open at the front, the sides of
  // a helmet's face): closed back to the part as rims() closes its hems. Only edges at least minRun rows long (a
  // pattern of small holes is left as it is)
  void edges(Out& o, float t, int j0, int j1, int minRun = 2) const {
    const int K = std::max(1, (int)std::lround(k));
    auto opT = [&](int f, int ti, int tj) {   // texel column ti (from the face's left as seen), texel row tj (from the part's bottom)
      if (ti < 0 || ti >= nf(f) * K || tj < 0 || tj >= n.y * K) return false;
      return T.at(RO[f].x * K + ti, RO[f].y * K + n.y * K - 1 - tj)[3] >= 128;
    };
    for (int fi = 0; fi < 4; fi++) {
      const int f = RING[fi], fn = RING[(fi + 1) % 4], W = nf(f) * K;
      const vec3 U = P(f, 1, 0, 0, false) - P(f, 0, 0, 0, false);   // (the face's way along)
      for (int ti = 1; ti <= W; ti++) {   // between texel columns ti - 1 and ti (ti == W: round the corner onto the next face)
        auto side = [&](int tj) { const bool a = opT(f, ti - 1, tj), b = ti < W ? opT(f, ti, tj) : opT(fn, 0, tj); return a == b ? 0 : a ? 1 : 2; };
        for (int tj = j0 * K; tj < j1 * K;) {
          const int s = side(tj);
          int e = tj + 1;
          while (e < j1 * K && side(e) == s) e++;
          if (s && e - tj >= minRun * K) {
            const float u = (float)ti / K, y0 = S.mn.y + (float)tj / K, y1 = S.mn.y + (float)e / K;
            const int seg = segAt((y0 + y1) * 0.5f);
            vec3 q[4] = {P(f, u, y0, t), P(f, u, y1, t), P(f, u, y1, 0), P(f, u, y0, 0)};
            for (vec3& p : q) p = deform(S, p, seg);
            const int cf = s == 1 || ti < W ? f : fn, ci = s == 1 ? ti - 1 : ti < W ? ti : 0, cj = (tj + e) / 2;   // (the drawn side's texel)
            const vec2 m(RO[cf].x * K + ci + 0.5f, RO[cf].y * K + n.y * K - 1 - cj + 0.5f), uv[4] = {m, m, m, m};
            o.quad(q, uv, s == 1 ? U : -U, 2);
          }
          tj = e;
        }
      }
    }
  }
  // a band standing out round the part between two heights (a sole, a turned cuff), in the colours of one skin row
  void band(Out& o, float y0, float y1, float thick, int seg, int row, int shade) const {
    for (int f : RING) {
      const std::vector<float>& c = cols(f);
      for (size_t a = 0; a + 1 < c.size(); a++) {
        const auto& R = opq(f, (int)((c[a] + c[a + 1]) * 0.5f), row) ? RO : RB;
        vec2 uv[4] = {UV(R, f, c[a], row + 0.5f), UV(R, f, c[a + 1], row + 0.5f), UV(R, f, c[a + 1], row + 0.5f), UV(R, f, c[a], row + 0.5f)};
        vec3 A0 = deform(S, P(f, c[a], y0, thick), seg), B0 = deform(S, P(f, c[a + 1], y0, thick), seg), A1 = deform(S, P(f, c[a], y1, thick), seg), B1 = deform(S, P(f, c[a + 1], y1, thick), seg);
        vec3 a0 = deform(S, P(f, c[a], y0, 0), seg), b0 = deform(S, P(f, c[a + 1], y0, 0), seg), a1 = deform(S, P(f, c[a], y1, 0), seg), b1 = deform(S, P(f, c[a + 1], y1, 0), seg);
        vec3 q0[4] = {A0, B0, B1, A1}, q1[4] = {A1, B1, b1, a1}, q2[4] = {A0, B0, b0, a0};
        o.quad(q0, uv, NRM[f], shade); o.quad(q1, uv, vec3(0, 1, 0), shade); o.quad(q2, uv, vec3(0, -1, 0), std::max(0, shade - 1));
      }
    }
  }
};

// a joint of a finger: a bar from a to b, hw half as wide along r and ht half as thick, all one skin pixel
void bar(Out& o, vec3 a, vec3 b, vec3 r, float hw, float ht, vec2 px, bool capA, bool capB) {
  const vec3 dir = glm::normalize(b - a), u = glm::normalize(glm::cross(dir, r));
  r = glm::normalize(glm::cross(u, dir));
  vec3 c[8];
  for (int i = 0; i < 8; i++) c[i] = (i & 4 ? b : a) + r * (i & 1 ? hw : -hw) + u * (i & 2 ? ht : -ht);
  const vec2 uv[4] = {px, px, px, px};
  auto face = [&](int i0, int i1, int i2, int i3, vec3 hint, int sh) { vec3 q[4] = {c[i0], c[i1], c[i2], c[i3]}; o.quad(q, uv, hint, sh); };
  face(0, 1, 5, 4, -u, 3); face(2, 3, 7, 6, u, 3); face(0, 2, 6, 4, -r, 2); face(1, 3, 7, 5, r, 2);
  if (capA) face(0, 1, 3, 2, -dir, 2);
  if (capB) face(4, 5, 7, 6, dir, 2);
}

void startMesh(LowPolyMesh& m, const Shape& S, vec3 pivot, const std::shared_ptr<VoxelTexture>& T) {
  m.md.verts.clear(); m.md.tex = T; m.voxel = 1.f / 64.f;
  m.origin = S.mn - vec3(6) - pivot;   // room for the shell, the toe, the fingers, a brim, a beard
}

// where the end of a limb starts: the row (lo..hi from the bottom) with the strongest change of colour round the limb
int endRow(const PartBuild& B, int lo, int hi, int thresh) {
  auto rowCol = [&](int j) {
    vec3 a(0); int cnt = 0;
    for (int f : RING) for (int i = 0; i < B.nf(f); i++) {
      const vec2 p = B.pix(B.opq(f, i, j) ? B.RO : B.RB, f, i, j);
      const u8* c = B.T.at((int)p.x, (int)p.y);
      a += vec3(c[0], c[1], c[2]); cnt++;
    }
    return a / (float)cnt;
  };
  int best = 0; float bd = (float)thresh;
  for (int j = lo; j <= hi; j++) {
    vec3 d = glm::abs(rowCol(j) - rowCol(j - 1));
    float dist = d.x + d.y + d.z;
    if (dist > bd) { bd = dist; best = j; }
  }
  return best;
}

// ------------------------------------------------------------------ the head's hair, hat and beard
// What a head wears, read from its skin (both layers): round the head's four upright faces, 8 columns each (RING order),
// h = how many rows down from the crown a column is covered (hair, a hat's crown, a hood), bh = how many rows up from
// the jaw (a beard, hair at the nape). brim: a hat's lowest row (-1: none).
struct HeadPlan { int h[32] = {}, bh[32] = {}; int brim = -1; bool cap = false, beard = false; };

int cdist(const u8* a, const u8* b) { return std::abs(a[0] - b[0]) + std::abs(a[1] - b[1]) + std::abs(a[2] - b[2]); }

// Also readies the picture: what the pieces are made of is gathered on the outer layer's head (the skin's own pixels
// where the outer layer has none), and taken off the printed half.
HeadPlan planHead(const SkinImage& s, const PartBuild& B, VoxelTexture& T) {
  HeadPlan hp;
  const int N = 8;
  auto at = [&](const std::array<SkinRect, 6>& R, int f, int i, int j) { const vec2 p = B.pix(R, f, i, j); return s.at((int)p.x, (int)p.y); };
  auto ovl = [&](int f, int i, int j) { return at(B.RO, f, i, j)[3] >= 100; };
  // the skin's colour (assets/skin.h skinTone: the eye rows', or the bare hands' when a face drawn low under a fringe
  // gave the hair's: Kait's face was read as hair and her chin as a beard)
  u8 tone[3]; skinTone(s, tone);
  const u8* ref = tone;
  auto isSkin = [&](const u8* p) { return cdist(p, ref) <= 70; };
  const SkinRect &tb = B.RB[2], &to = B.RO[2];
  int topO = 0, topB = 0, topAny = 0;
  std::vector<const u8*> palTop, palLow;
  for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
    const bool o = s.at(to.x + x, to.y + y)[3] >= 100, b = !isSkin(s.at(tb.x + x, tb.y + y));
    topO += o; topB += b; topAny += o || b;
    if (b) palTop.push_back(s.at(tb.x + x, tb.y + y));
  }
  const bool baseHair = topB >= 45;   // hair or a hat painted on the skin's own layer
  if (baseHair) for (int f : RING) for (int i = 0; i < N; i++) if (!isSkin(at(B.RB, f, i, N - 1))) palTop.push_back(at(B.RB, f, i, N - 1));
  auto inPal = [&](const std::vector<const u8*>& pal, const u8* p) { for (const u8* c : pal) if (cdist(c, p) < 48) return true; return false; };
  auto covTop = [&](int f, int i, int j) {
    if (ovl(f, i, j)) return true;
    const u8* p = at(B.RB, f, i, j);
    return baseHair && !isSkin(p) && inPal(palTop, p);
  };
  hp.cap = topO >= 32 || baseHair;
  if (hp.cap) for (int c = 0; c < 32; c++) for (int j = N - 1; j >= 0 && covTop(RING[c / 8], c % 8, j); j--) hp.h[c]++;
  // a hat: the rows from the crown down that go all the way round, over a face left open; its lowest is the brim.
  // (Hair comes on down the back in its own colour; a hood covers the whole head.)
  if (hp.cap && topAny >= 54) {
    int r = N;
    while (r > 0) { int cnt = 0; for (int c = 0; c < 32; c++) cnt += hp.h[c] >= N - (r - 1); if (cnt < 28) break; r--; }
    if (r >= 3 && r <= 7) {
      auto shown = [&](int f, int i, int j) { return ovl(f, i, j) ? at(B.RO, f, i, j) : at(B.RB, f, i, j); };
      int same = 0;
      for (int c = 0; c < 32; c++) if (hp.h[c] >= N - (r - 1) && cdist(shown(RING[c / 8], c % 8, r - 1), shown(RING[c / 8], c % 8, r)) < 70) same++;
      if (same <= 13) hp.brim = r;
    }
  }
  if (hp.brim >= 0) for (int c = 0; c < 32; c++) hp.h[c] = N - hp.brim;
  // from the jaw up: a beard's colours are those of the chin
  for (int i = 0; i < N; i++) if (!isSkin(at(B.RB, 5, i, 0))) palLow.push_back(at(B.RB, 5, i, 0));
  auto covLow = [&](int f, int i, int j) {
    if (covTop(f, i, j)) return true;
    const u8* p = at(B.RB, f, i, j);
    return !isSkin(p) && inPal(palLow, p);
  };
  for (int c = 0; c < 32; c++) for (int j = 0; j < N - hp.h[c] && covLow(RING[c / 8], c % 8, j); j++) hp.bh[c]++;
  for (int fi = 0; fi < 4; fi++) {
    int cnt = 0;
    for (int i = 0; i < N; i++) cnt += hp.bh[fi * 8 + i] > 0;
    if (cnt < 5) for (int i = 0; i < N; i++) hp.bh[fi * 8 + i] = 0;
    else if (fi == 0) hp.beard = true;
  }
  // the picture
  auto claim = [&](int x, int y, const u8* own, bool take) {   // (x, y): the outer layer's texel
    u8* t = T.px.data() + ((size_t)y * TEX_W + x) * 4;
    if (t[3] < 128) {
      const u8* src = take || y == 0 ? own : T.at(x, y - 1);   // (a gap in a hat takes the pixel above it)
      t[0] = src[0]; t[1] = src[1]; t[2] = src[2]; t[3] = 255;
    }
    T.px[((size_t)(y + (int)PRINT_V) * TEX_W + x) * 4 + 3] = 0;
  };
  if (hp.cap) for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) claim(to.x + x, to.y + y, s.at(tb.x + x, tb.y + y), true);
  for (int c = 0; c < 32; c++) {
    const int f = RING[c / 8], i = c % 8;
    for (int j = N - 1; j >= 0; j--) {
      if (j < N - hp.h[c] && j >= hp.bh[c]) continue;
      const vec2 p = B.pix(B.RO, f, i, j);
      const u8* b = at(B.RB, f, i, j);
      claim((int)p.x, (int)p.y, b, j < hp.bh[c] || !isSkin(b));
    }
  }
  return hp;
}

// the pieces: a cap of hair (a top with a bevel, a slab down each column as far as it is covered, locks down the back
// past the jaw), or a hat's crown and brim; from the jaw, slabs that thicken downward and, on the front, a beard: a
// wedge hanging from the chin
void sculptHead(Out& o, const PartBuild& B, const Shape& S, const HeadPlan& hp) {
  const bool hat = hp.brim >= 0;
  const auto& R = B.RO;
  auto HP = [&](int f, float u, float row, float t) { return deform(S, B.P(f, u, S.mn.y + row, t, false), 0); };
  auto tTop = [&](int f) { return hat ? 0.4f : f == 5 ? 0.45f : 0.75f; };
  auto tBot = [&](int f, int h) { return hat ? 0.9f : f == 5 ? 0.85f : 0.75f + (h >= 6 ? 0.45f : 0.1f); };   // (a fringe stands out over the brow, long hair away from the neck)
  auto tAt = [&](int c, float row) { const int f = RING[c / 8], h = hp.h[c]; return h ? tTop(f) + (tBot(f, h) - tTop(f)) * (8 - row) / h : tTop(f); };
  auto one = [&](int f, int i, int j, vec2 uv[4]) { uv[0] = uv[1] = uv[2] = uv[3] = B.pix(R, f, i, j); };
  auto udir = [&](int f) { return B.P(f, 1, 0, 0, false) - B.P(f, 0, 0, 0, false); };
  const vec3 DOWN(0, -1, 0), UP(0, 1, 0);
  vec2 uv[4];
  if (hp.cap) {
    for (int fi = 0; fi < 4; fi++) {
      const int f = RING[fi]; const vec3 N = NRM[f], U = udir(f);
      for (int a = 0; a < 8;) {
        const int hh = hp.h[fi * 8 + a];
        int b = a + 1;
        while (b < 8 && hp.h[fi * 8 + b] == hh) b++;
        const float yb = 8.f - hh, tT = tTop(f), tB = tBot(f, hh);
        if (hh) {
          vec3 q[4] = {HP(f, a, yb, tB), HP(f, b, yb, tB), HP(f, b, 8, tT), HP(f, a, 8, tT)};
          uv[0] = B.UV(R, f, a, yb); uv[1] = B.UV(R, f, b, yb); uv[2] = B.UV(R, f, b, 8); uv[3] = B.UV(R, f, a, 8);
          o.quad(q, uv, N);
        }
        float bot = yb, tb = hh ? tB : tT, ua = (float)a, ub = (float)b;
        if (f == 4 && hh == 8 && !hat) {   // locks down the back, past the jaw: the jaw row's pixels drawn on down
          const float L = 2.2f, te = 0.3f, in = 0.25f;
          vec3 q[4] = {HP(f, a + in, -L, te), HP(f, b - in, -L, te), HP(f, b, 0, tB), HP(f, a, 0, tB)};
          uv[0] = B.UV(R, f, a + in, 0.5f); uv[1] = B.UV(R, f, b - in, 0.5f); uv[2] = B.UV(R, f, b, 0.5f); uv[3] = B.UV(R, f, a, 0.5f);
          o.quad(q, uv, N);
          vec3 qi[4] = {HP(f, a + in, -L, 0), HP(f, b - in, -L, 0), HP(f, b, 0, 0), HP(f, a, 0, 0)};
          one(f, (a + b) / 2, 0, uv); o.quad(qi, uv, -N, 1);
          for (int e = 0; e < 2; e++) {
            const float u0 = e ? (float)b : (float)a, u1 = e ? b - in : a + in;
            vec3 qe[4] = {HP(f, u1, -L, te), HP(f, u1, -L, 0), HP(f, u0, 0, 0), HP(f, u0, 0, tB)};
            one(f, e ? b - 1 : a, 0, uv); o.quad(qe, uv, e ? U : -U, 2);
          }
          bot = -L; tb = te; ua = a + in; ub = b - in;
        }
        vec3 q[4] = {HP(f, ua, bot, tb), HP(f, ub, bot, tb), HP(f, ub, bot, 0), HP(f, ua, bot, 0)};   // its underside
        one(f, (a + b) / 2, clampv(8 - hh, 0, 7), uv); o.quad(q, uv, DOWN, 1);
        a = b;
      }
      // a wall wherever the next column is covered less far down; the corners filled as far as both faces go
      for (int i = 0; i <= 8; i++) {
        const int cl = (fi * 8 + i + 31) % 32, cr = (fi * 8 + i) % 32;
        if (i > 0 && i < 8) {
          const int hl = hp.h[cl], hr = hp.h[cr];
          if (hl == hr) continue;
          const int deep = hl > hr ? cl : cr;
          const float lo = 8.f - std::max(hl, hr), hi = 8.f - std::min(hl, hr);
          vec3 q[4] = {HP(f, i, lo, tAt(deep, lo)), HP(f, i, hi, tAt(deep, hi)), HP(f, i, hi, 0), HP(f, i, lo, 0)};
          one(f, deep % 8, (int)lo, uv); o.quad(q, uv, hl > hr ? U : -U, 2);
          continue;
        }
        const int own = i == 0 ? cr : cl, nb = i == 0 ? cl : cr, ho = hp.h[own], hn = hp.h[nb];
        const float e = i == 0 ? 0.f : 8.f, sg = i == 0 ? -1.f : 1.f;
        const int m = std::min(ho, hn);
        if (m > 0) {
          const float lo = 8.f - m;
          vec3 q[4] = {HP(f, e, lo, tAt(own, lo)), HP(f, e + sg * tAt(nb, lo), lo, tAt(own, lo)), HP(f, e + sg * tAt(nb, 8), 8, tAt(own, 8)), HP(f, e, 8, tAt(own, 8))};
          const float uc = own % 8 + 0.5f;
          uv[0] = uv[1] = B.UV(R, f, uc, lo); uv[2] = uv[3] = B.UV(R, f, uc, 8);
          o.quad(q, uv, N);
        }
        if (ho > hn) {
          const float lo = 8.f - ho, hi = 8.f - hn;
          vec3 q[4] = {HP(f, e, lo, tAt(own, lo)), HP(f, e, hi, tAt(own, hi)), HP(f, e, hi, 0), HP(f, e, lo, 0)};
          one(f, own % 8, (int)lo, uv); o.quad(q, uv, U * sg, 2);
        }
      }
    }
    // the top: a bevel in from the edge, a flat crown
    const float rise = hat ? 1.7f : 1.0f, in = hat ? 2.1f : 1.8f, tS = tTop(1), tF = tTop(5), y = S.mx.y;
    const float xa = S.mn.x - tS, xb = S.mx.x + tS, za = S.mn.z - tF, zb = S.mx.z + tS;
    const float xi0 = S.mn.x + in, xi1 = S.mx.x - in, zi0 = S.mn.z + in, zi1 = S.mx.z - in;
    auto tu = [&](float x, float z) { return vec2(R[2].x + S.mx.x - clampv(x, S.mn.x, S.mx.x), R[2].y + S.mx.z - clampv(z, S.mn.z, S.mx.z)); };
    auto topQuad = [&](vec3 a, vec3 b, vec3 c, vec3 d, vec3 hint) {
      vec3 q[4] = {a, b, c, d};
      for (int k = 0; k < 4; k++) { uv[k] = tu(q[k].x, q[k].z); q[k] = deform(S, q[k], 0); }
      o.quad(q, uv, hint);
    };
    topQuad({xi0, y + rise, zi0}, {xi1, y + rise, zi0}, {xi1, y + rise, zi1}, {xi0, y + rise, zi1}, UP);
    topQuad({xa, y, za}, {xb, y, za}, {xi1, y + rise, zi0}, {xi0, y + rise, zi0}, vec3(0, 1, -1));
    topQuad({xa, y, zb}, {xb, y, zb}, {xi1, y + rise, zi1}, {xi0, y + rise, zi1}, vec3(0, 1, 1));
    topQuad({xa, y, za}, {xa, y, zb}, {xi0, y + rise, zi1}, {xi0, y + rise, zi0}, vec3(-1, 1, 0));
    topQuad({xb, y, za}, {xb, y, zb}, {xi1, y + rise, zi1}, {xi1, y + rise, zi0}, vec3(1, 1, 0));
    if (hat) {   // the brim: a slab standing out all round, turned down a little at its edge
      const float r = (float)hp.brim, t0 = 0.85f, t1 = t0 + 2.3f, y0 = r + 0.12f, y1 = r + 0.8f, dr = 0.35f;
      for (int f : RING) {
        uv[0] = uv[3] = B.UV(R, f, 0, r + 0.5f); uv[1] = uv[2] = B.UV(R, f, 8, r + 0.5f);
        vec3 qt[4] = {HP(f, -t0, y1, t0), HP(f, 8 + t0, y1, t0), HP(f, 8 + t1, y1 - dr, t1), HP(f, -t1, y1 - dr, t1)};
        vec3 qb[4] = {HP(f, -t0, y0, t0), HP(f, 8 + t0, y0, t0), HP(f, 8 + t1, y0 - dr, t1), HP(f, -t1, y0 - dr, t1)};
        vec3 qe[4] = {qb[3], qb[2], qt[2], qt[3]};
        o.quad(qt, uv, UP); o.quad(qb, uv, DOWN, 1); o.quad(qe, uv, NRM[f], 2);
      }
    }
  }
  // from the jaw
  auto tJaw = [&](int f, int k) { return f == 5 ? 0.8f + 0.4f * std::min(k, 3) : 0.7f; };
  const float tT = 0.25f, FLARE = 0.45f;   // (a beard spreads a little wider than it starts)
  int i0 = 8, i1 = 0, kmax = 0;            // the beard's columns on the face
  for (int i = 0; i < 8; i++) if (hp.bh[i]) { i0 = std::min(i0, i); i1 = std::max(i1, i + 1); kmax = std::max(kmax, hp.bh[i]); }
  for (int fi = 0; fi < 4; fi++) {
    const int f = RING[fi]; const vec3 N = NRM[f], U = udir(f);
    for (int a = 0; a < 8;) {
      const int k = hp.bh[fi * 8 + a];
      int b = a + 1;
      while (b < 8 && hp.bh[fi * 8 + b] == k) b++;
      if (k) {
        const float tJ = tJaw(f, k);
        const int kl = a == 0 ? hp.bh[(fi * 8 + 31) % 32] : 0, kr = b == 8 ? hp.bh[(fi * 8 + 8) % 32] : 0;   // round the corner
        const float ea = kl ? tJaw(RING[(fi + 3) % 4], kl) : f == 5 && a == i0 ? FLARE : 0, eb = kr ? tJaw(RING[(fi + 1) % 4], kr) : f == 5 && b == i1 ? FLARE : 0;
        vec3 q[4] = {HP(f, a - ea, 0, tJ), HP(f, b + eb, 0, tJ), HP(f, b + (kr ? tT : 0), k, tT), HP(f, a - (kl ? tT : 0), k, tT)};
        uv[0] = B.UV(R, f, a, 0); uv[1] = B.UV(R, f, b, 0); uv[2] = B.UV(R, f, b, k); uv[3] = B.UV(R, f, a, k);
        o.quad(q, uv, N);
        vec3 ql[4] = {HP(f, a, k, tT), HP(f, b, k, tT), HP(f, b, k, 0), HP(f, a, k, 0)};
        one(f, (a + b) / 2, k - 1, uv); o.quad(ql, uv, UP);
        if (f != 5) { vec3 qu[4] = {HP(f, a - ea, 0, tJ), HP(f, b + eb, 0, tJ), HP(f, b, 0, 0), HP(f, a, 0, 0)}; one(f, (a + b) / 2, 0, uv); o.quad(qu, uv, DOWN, 1); }
        for (int e = 0; e < 2; e++) {
          if (e ? kr : kl) continue;
          const float u = e ? (float)b : (float)a;
          const float uj = u + (e ? eb : -ea);
          vec3 qe[4] = {HP(f, uj, 0, tJ), HP(f, u, k, tT), HP(f, u, k, 0), HP(f, u, 0, 0)};
          one(f, e ? b - 1 : a, 0, uv); o.quad(qe, uv, e ? U : -U, 2);
        }
      }
      a = b;
    }
  }
  if (hp.beard) {   // the beard below the chin: its jaw row drawn on down to a blunt point, tucked back under the head
    const float tW = tJaw(5, kmax), L = 1.3f + 0.6f * std::min(kmax, 4), mid = (i0 + i1) * 0.5f, hw = (i1 - i0) * 0.3f;
    const float uL = mid - hw, uR = mid + hw, tb = -1.4f, tk = -1.8f;
    const float a = i0 - (i0 == 0 && hp.bh[31] ? tJaw(1, 1) : FLARE), b = i1 + (i1 == 8 && hp.bh[8] ? tJaw(1, 1) : FLARE);
    const vec3 U = udir(5);
    vec3 qf[4] = {HP(5, a, 0, tW), HP(5, b, 0, tW), HP(5, uR, -L, tW - 0.35f), HP(5, uL, -L, tW - 0.35f)};
    uv[0] = B.UV(R, 5, std::max(a, (float)i0), 0.5f); uv[1] = B.UV(R, 5, std::min(b, (float)i1), 0.5f); uv[2] = B.UV(R, 5, uR, 0.5f); uv[3] = B.UV(R, 5, uL, 0.5f);
    o.quad(qf, uv, NRM[5]);
    for (int e = 0; e < 2; e++) {
      const float u0 = e ? b : a, u1 = e ? uR : uL, u2 = e ? b - 0.4f : a + 0.4f;
      vec3 q[4] = {HP(5, u0, 0, tW), HP(5, u1, -L, tW - 0.35f), HP(5, u1, -L, tb), HP(5, u2, 0, tk)};
      one(5, e ? i1 - 1 : i0, 0, uv); o.quad(q, uv, e ? U : -U, 2);
    }
    vec3 qd[4] = {HP(5, uL, -L, tW - 0.35f), HP(5, uR, -L, tW - 0.35f), HP(5, uR, -L, tb), HP(5, uL, -L, tb)};
    one(5, (i0 + i1) / 2, 0, uv); o.quad(qd, uv, DOWN, 1);
    vec3 qk[4] = {HP(5, a + 0.4f, 0, tk), HP(5, b - 0.4f, 0, tk), HP(5, uR, -L, tb), HP(5, uL, -L, tb)};
    o.quad(qk, uv, -NRM[5], 1);
  }
}

// ------------------------------------------------------------------ the skeleton (BodyShape::bones)
// The same ten parts, pivots and part spaces as the body above, so it walks, aims and holds things the same way; in place
// of flesh, bones: the skull is the head's block (its face flat and texel for texel, the jaw narrower, the crown and the
// back rounded off), the limbs thin bones (the limb's box drawn in to about 1.3 px, knobs at the shoulder, elbow, wrist,
// hip, knee and ankle, a kneecap), and the torso a spine of vertebrae, four pairs of curved rib bands meeting a sternum,
// collarbones out to the shoulders, shoulder blades, and a pelvis of two curved wings over the hips. Hands are the
// body's hands in bone: the same curl of four fingers and a thumb round the same grip, each finger a thin bone with a gap
// to the next. Feet are a heel, an arch and three toes. Everything is painted from the skeleton's own picture: the limbs
// as the body's limbs are, each other bone one texel of its part's picture where it lies.

// a length of bone through the points p: at each a section square to the line, 2 half.x wide along `wide` and 2 half.y
// thick, its corners cut by bev (eight sides; none: four); the sections joined by planes and the ends closed. Stretch i
// (point i to i + 1) is painted the texel px[i]; the ends the first and last.
void rod(Out& o, const std::vector<vec3>& p, vec3 wide, const std::vector<vec2>& half, float bev, const std::vector<vec2>& px, bool capA = true, bool capB = true) {
  const size_t n = p.size();
  if (n < 2) return;
  const int sides = bev > 0 ? 8 : 4;
  std::vector<std::array<vec3, 8>> ring(n);
  for (size_t i = 0; i < n; i++) {
    const vec3 t = glm::normalize(p[std::min(i + 1, n - 1)] - p[i ? i - 1 : 0]);
    vec3 a = wide - t * glm::dot(wide, t);
    a = glm::length(a) > 1e-4f ? glm::normalize(a) : glm::normalize(glm::cross(t, std::fabs(t.y) < 0.9f ? vec3(0, 1, 0) : vec3(1, 0, 0)));
    const vec3 b = glm::cross(t, a);
    const float A = half[i].x, H = half[i].y, e = std::min(bev, std::min(A, H) * 0.6f);
    const vec2 c8[8] = {{A, H - e}, {A - e, H}, {-(A - e), H}, {-A, H - e}, {-A, -(H - e)}, {-(A - e), -H}, {A - e, -H}, {A, -(H - e)}};
    const vec2 c4[4] = {{A, H}, {-A, H}, {-A, -H}, {A, -H}};
    for (int k = 0; k < sides; k++) { const vec2 c = sides == 8 ? c8[k] : c4[k]; ring[i][k] = p[i] + a * c.x + b * c.y; }
  }
  for (size_t i = 0; i + 1 < n; i++) {
    const vec2 uv[4] = {px[std::min(i, px.size() - 1)], px[std::min(i, px.size() - 1)], px[std::min(i, px.size() - 1)], px[std::min(i, px.size() - 1)]};
    const vec3 mid = (p[i] + p[i + 1]) * 0.5f;
    for (int k = 0; k < sides; k++) {
      const int k2 = (k + 1) % sides;
      vec3 q[4] = {ring[i][k], ring[i][k2], ring[i + 1][k2], ring[i + 1][k]};
      o.quad(q, uv, (q[0] + q[1] + q[2] + q[3]) * 0.25f - mid);
    }
  }
  auto cap = [&](size_t i, vec3 out, vec2 c) {
    const vec2 uv[4] = {c, c, c, c};
    const auto& r = ring[i];
    if (sides == 4) { vec3 q[4] = {r[0], r[1], r[2], r[3]}; o.quad(q, uv, out, 2); return; }
    vec3 q0[4] = {r[0], r[1], r[2], r[3]}, q1[4] = {r[4], r[5], r[6], r[7]}, q2[4] = {r[0], r[3], r[4], r[7]};
    o.quad(q0, uv, out, 2); o.quad(q1, uv, out, 2); o.quad(q2, uv, out, 2);
  };
  if (capA) cap(0, p[0] - p[1], px.front());
  if (capB) cap(n - 1, p[n - 1] - p[n - 2], px[std::min(n - 2, px.size() - 1)]);
}

// ------------------------------------------------------------------ the parts' shapes (the body's, the bones', and the
// armour fitted to them)
constexpr float SHOULDER_SLOPE = 0.55f;
float armOut(float y) { return (24 - y) / 12 * 0.7f; }          // how far out an arm hangs at a height
float legOut(float y) { return 0.12f + (12 - y) / 12 * 0.5f; }  // how far apart the legs stand at a height
// the head: a block, the pixel face kept flat and square, the jaw narrower
Shape headShapeOf(const SkinPartDef& d, bool round) {
  Shape S; S.mn = d.mn; S.mx = d.mx;
  S.prof[0] = {{24, 0.86f, 1, 0}, {26, 1, 1, 0}, {31, 1, 1, 0}, {32, 0.93f, 1, 0}};
  if (round) {   // rounded as the suit's helmet is: its corners cut, the crown domed over, the jaw drawn in (the face's
                 // middle stays a flat plane, its pixels square)
    S.chamfer = 1.0f;
    S.prof[0] = {{24, 0.84f, 0.92f, 0}, {25.2f, 0.97f, 0.99f, 0}, {26.4f, 1, 1, 0}, {30.6f, 1, 1, 0}, {31.4f, 0.93f, 0.95f, 0}, {32, 0.8f, 0.83f, 0}};
  }
  return S;
}
// the torso: a neck, shoulders, a chest with a ridge down its middle, a waist pulled in at the belt, a hem that flares
// and hangs over the hips
Shape torsoShapeOf(const SkinPartDef& d) {
  Shape S; S.mn = d.mn; S.mx = d.mx; S.chamfer = 0.5f;
  S.prof[0] = {{12, 1.13f, 1.42f, 0, 0.1f, 0.05f}, {14, 0.93f, 1.08f, 0, 0.3f, 0.15f}, {15, 0.91f, 1.06f, 0, 0.3f, 0.15f},
               {19, 1.03f, 1.22f, 0, 0.3f, 0.15f}, {22, 1.08f, 1.2f, 0, 0.3f, 0.15f}, {23, 1.07f, 1.1f, 0, 0.15f, 0.1f}, {24, 0.62f, 0.86f, 0, 0, 0}};
  S.slopeY = 22; S.slope0 = 0; S.slope1 = SHOULDER_SLOPE; S.slopeMid = true;
  S.hemY = 14; S.hemDrop = 1.0f;
  return S;
}
// an arm from the wrist up, without its hand: the sleeve armour follows (the body's arm, its cuff left out)
Shape sleeveShapeOf(const SkinPartDef& d, int side) {
  Shape S; S.mn = d.mn; S.mx = d.mx; S.chamfer = 0.5f; S.side = side ? -1.f : 1.f;
  S.slopeY = 22; S.slope0 = SHOULDER_SLOPE; S.slope1 = 0.5f;
  S.prof[0] = {{14, 0.94f, 0.98f, armOut(14)}, {18, 0.87f, 0.91f, armOut(18)}, {21, 1.03f, 1.08f, armOut(21)}, {23, 1.08f, 1.12f, armOut(23)}, {24, 0.88f, 0.9f, 0}};
  return S;
}
// a leg as the armour over it sees it: the body's leg, as full at the ankle as a boot of the skin's own (so a greave and a
// boot go over any skin's boots), the toe pushed forward
Shape legShapeOf(const SkinPartDef& d, int side) {
  Shape S; S.mn = d.mn; S.mx = d.mx; S.chamfer = 0.5f; S.side = side ? -1.f : 1.f;
  S.toe = 1.7f; S.toeTop = 2.f;
  S.prof[0] = {{0, 1.1f, 1.08f, legOut(0)}, {2, 1.0f, 1.02f, legOut(2)}, {4.5f, 1.1f, 1.14f, legOut(4.5f)}, {6, 0.92f, 0.96f, legOut(6)}, {10, 1.04f, 1.1f, legOut(10)},
               {12, 1.0f, 1.06f, legOut(12)}};
  return S;
}
// the skull: the head's block, the face flat (the jaw drawn in behind and at the sides, so the front stays one plane),
// the cranium rounded at the crown and the back. (oz keeps the front where it is while the depth narrows: -4 sz + oz)
Shape skullShapeOf(const SkinPartDef& d) {
  Shape S; S.mn = d.mn; S.mx = d.mx; S.chamfer = 0.6f;
  S.prof[0] = {{24, 0.76f, 0.78f, 0, 0, 0, -0.88f}, {25.4f, 0.82f, 0.84f, 0, 0, 0, -0.64f}, {27, 1, 1, 0, 0, 0.25f, 0}, {30.6f, 1, 1, 0, 0, 0.3f, 0},
               {32, 0.86f, 0.88f, 0, 0, 0, -0.48f}};
  return S;
}
// an arm's bones: the limb's box drawn in to a thin bone, knobs at its ends (humerus: a head at the shoulder, the shaft,
// the elbow's knob wide across; forearm: its knob over the elbow, the shaft a little flat, a knob at the wrist and the
// wrist's small bones under it), the same outward lean as the body's arm so the hands are where its hands are
Shape boneArmShapeOf(const SkinPartDef& d, int side) {
  Shape S; S.mn = d.mn; S.mx = d.mx; S.chamfer = 0.5f; S.side = side ? -1.f : 1.f;
  S.prof[0] = {{13.0f, 0.38f, 0.52f, armOut(13)}, {13.75f, 0.46f, 0.5f, armOut(13.75f)}, {14.8f, 0.31f, 0.37f, armOut(14.8f)}, {17.0f, 0.32f, 0.31f, armOut(17)},
               {18.25f, 0.52f, 0.43f, armOut(18.25f)}, {19.2f, 0.33f, 0.32f, armOut(19.2f)}, {22.3f, 0.34f, 0.34f, armOut(22.3f)}, {23.3f, 0.53f, 0.51f, armOut(23.3f)},
               {24.0f, 0.4f, 0.4f, 0}};
  return S;
}
// a leg's bones (shin: an ankle knob, the shaft, the knee's broad top; thigh: the knee's knob with the kneecap in front,
// the shaft, the ball of the hip)
Shape boneLegShapeOf(const SkinPartDef& d, int side) {
  Shape S; S.mn = d.mn; S.mx = d.mx; S.chamfer = 0.5f; S.side = side ? -1.f : 1.f;
  S.prof[0] = {{1.0f, 0.36f, 0.36f, legOut(1)}, {1.35f, 0.44f, 0.42f, legOut(1.35f)}, {2.2f, 0.29f, 0.3f, legOut(2.2f)}, {5.0f, 0.34f, 0.34f, legOut(5)},
               {6.2f, 0.53f, 0.46f, legOut(6.2f), 0.32f}, {7.2f, 0.33f, 0.33f, legOut(7.2f)}, {10.6f, 0.33f, 0.33f, legOut(10.6f)}, {11.4f, 0.48f, 0.47f, legOut(11.4f)},
               {12.0f, 0.42f, 0.42f, legOut(12)}};
  return S;
}
// armour over a rib cage: from the lowest ribs up, as broad as the cage at its middle, over the collarbones to sloped
// shoulders (no waist, no hem over hips that aren't there)
Shape cageShapeOf(const SkinPartDef& d) {
  Shape S; S.mn = d.mn; S.mx = d.mx; S.chamfer = 0.5f;
  S.prof[0] = {{15.f, 0.8f, 0.84f, 0, 0.1f, 0.05f, -0.2f}, {17, 0.9f, 0.92f, 0, 0.25f, 0.1f, -0.2f}, {19.5f, 0.93f, 0.94f, 0, 0.3f, 0.1f, -0.2f},
               {22, 0.9f, 0.9f, 0, 0.25f, 0.1f, -0.15f}, {23, 1.0f, 0.88f, 0, 0.15f, 0.1f, -0.1f}, {24, 0.62f, 0.76f, 0, 0, 0, -0.1f}};
  S.slopeY = 22; S.slope0 = 0; S.slope1 = SHOULDER_SLOPE; S.slopeMid = true;
  return S;
}
// a pauldron's cap over the shoulder's knob (the head of the humerus): round over it, open below
Shape shoulderCapShapeOf(const SkinPartDef& d, int side) {
  Shape S; S.mn = d.mn; S.mx = d.mx; S.chamfer = 0.5f; S.side = side ? -1.f : 1.f;
  S.prof[0] = {{21.f, 0.46f, 0.44f, armOut(21)}, {22.3f, 0.62f, 0.6f, armOut(22.3f)}, {23.4f, 0.65f, 0.62f, armOut(23.4f)}, {24.f, 0.46f, 0.46f, 0}};
  return S;
}
// a boot round a bony foot: close round the ankle's bone, down to a sole that takes in the heel and, pushed forward,
// the toes
Shape boneBootShapeOf(const SkinPartDef& d, int side) {
  Shape S; S.mn = d.mn; S.mx = d.mx; S.chamfer = 0.5f; S.side = side ? -1.f : 1.f;
  S.toe = 1.5f; S.toeTop = 1.7f;
  S.prof[0] = {{0, 0.52f, 0.66f, legOut(0), 0, 0, 0.08f}, {1.4f, 0.47f, 0.52f, legOut(1.4f)}, {2.6f, 0.38f, 0.4f, legOut(2.6f)}, {5.0f, 0.4f, 0.4f, legOut(5)},
               {6.3f, 0.55f, 0.48f, legOut(6.3f), 0.3f}};
  return S;
}

// ------------------------------------------------------------------ worn armour on the low-poly body
// one slot's pieces: each a shell round a part's shape (the body's, or the bones'), t proud of it, painted from the armour
// picture A (rows j0..j1 of the part's skin box; top / bot: that end closed by the picture's own top or bottom; the
// others closed by a hem back to the part). inside: each also gets its inside, the same planes at the part's own surface
// facing in and darker (a piece standing on its own, an item: hollow, its hems the thickness of its edges)
void buildArmourShells(const std::shared_ptr<VoxelTexture>& A, int slot, bool slim, bool bones, LowPolyArmour& out, bool inside = false) {
  auto& D = skinParts(slim);
  const float aw = slim ? 3.f : 4.f, ax = 4 + aw / 2;
  const vec3 P[CP_COUNT] = {{0, 24, 0}, {0, 12, 0}, {ax, 22, 0}, {ax, 18, 0}, {-ax, 22, 0}, {-ax, 18, 0}, {2, 12, 0}, {2, 6, 0}, {-2, 12, 0}, {-2, 6, 0}};
  struct Piece { int cp, sp; Shape S; int j0, j1; float t; bool top, bot, mid; };
  std::vector<Piece> pcs;
  // (t is how far out in the part's box, before its shape draws it in: a bone's box is drawn in to a third, so its
  //  pieces stand three times as far out there to sit about half a pixel off the bone)
  const float BT = 1.5f;
  switch (slot) {
    case 0:   // a helmet: over the head (the skull), its crown closed, open at the neck and where its picture is clear (on its
              // own, its corners rounded off: it reads as a helmet, not a box)
      if (inside && !bones) {   // (the item: its corners and crown bevelled, a lip at its rim)
        Shape S = headShapeOf(D[0], true);
        S.chamfer = 1.0f;   // (a domed crown over a flared rim: a helmet, not a bucket)
        S.prof[0] = {{24, 1.08f, 1.08f, 0}, {24.7f, 1.0f, 1.0f, 0}, {26, 1, 1, 0}, {28.2f, 1, 1, 0}, {29.6f, 0.96f, 0.97f, 0},
                     {30.7f, 0.88f, 0.9f, 0}, {31.5f, 0.74f, 0.77f, 0}, {32, 0.52f, 0.56f, 0}};
        pcs.push_back({CP_HEAD, 0, S, 0, 8, 0.85f, true, false, false});
        break;
      }
      pcs.push_back({CP_HEAD, 0, bones ? skullShapeOf(D[0]) : headShapeOf(D[0], false), 0, 8, bones ? 0.75f : 0.85f, true, false, false});
      break;
    case 1:   // a chestplate: the torso over the shoulders (on bones: over the rib cage, from its lowest ribs), a pauldron
              // and a vambrace each arm (on bones: a cap round the shoulder's knob over a brace on the bone)
      if (bones) pcs.push_back({CP_BODY, 1, cageShapeOf(D[1]), 3, 12, 0.55f, true, false, true});
      else pcs.push_back({CP_BODY, 1, torsoShapeOf(D[1]), 0, 12, 0.8f, true, false, true});
      for (int s = 0; s < 2; s++) {
        const Shape S = bones ? boneArmShapeOf(D[2 + s], s) : sleeveShapeOf(D[2 + s], s);
        const int up = s ? CP_ARML_U : CP_ARMR_U;
        if (bones) { pcs.push_back({up, 2 + s, shoulderCapShapeOf(D[2 + s], s), 9, 12, 0.8f, true, false, false}); pcs.push_back({up, 2 + s, S, 6, 9, BT, false, false, false}); }
        // (the upper and lower pieces run a row past the elbow each, as the skin's halves do: the arm bent, they overlap round
        //  the joint instead of opening a gap there, the sleeve's two halves coming apart)
        else pcs.push_back({up, 2 + s, S, 5, 12, 0.8f, true, false, false});
        pcs.push_back({up + 1, 2 + s, S, 2, bones ? 6 : 7, bones ? BT : 0.7f, false, false, false});
      }
      break;
    case 2:   // leggings: the belt round the hips, the legs to the ankle
      pcs.push_back({CP_BODY, 1, torsoShapeOf(D[1]), 0, 12, bones ? 0.42f : 0.5f, false, false, true});
      for (int s = 0; s < 2; s++) {
        Shape S = bones ? boneLegShapeOf(D[4 + s], s) : legShapeOf(D[4 + s], s);
        if (inside) S.toe = 0;   // (on their own, leggings end straight at the ankle: no boot's toe under them)
        const int up = s ? CP_LEGL_U : CP_LEGR_U;
        pcs.push_back({up, 4 + s, S, bones ? 6 : 5, 12, bones ? BT : 0.5f, false, false, false});   // (past the knee a row each: no gap sat down)
        pcs.push_back({up + 1, 4 + s, S, 0, bones ? 6 : 7, bones ? BT : 0.5f, false, false, false});
      }
      break;
    default:   // boots: round the foot, the sole closed
      for (int s = 0; s < 2; s++) {
        const Shape S = bones ? boneBootShapeOf(D[4 + s], s) : legShapeOf(D[4 + s], s);
        pcs.push_back({(s ? CP_LEGL_U : CP_LEGR_U) + 1, 4 + s, S, 0, 6, bones ? 1.1f : 1.0f, false, true, false});
      }
  }
  for (const Piece& p : pcs) {
    PartBuild B(*A, D[p.sp], p.S, p.mid, p.mid);
    B.k = (float)ARMOUR_K; B.RO = B.RB;
    if (slot == 3) B.capOut = 0.25f;   // (a boot's sole just under the foot, not into the ground)
    LowPolyMesh& m = out.byPart[charPartName(p.cp)];
    if (m.md.verts.empty()) startMesh(m, p.S, P[p.cp], A);   // (a part can take two pieces: a cap over a brace)
    Out o{&m, P[p.cp]};
    B.skin(o, B.RB, p.t, p.j0, p.j1, p.top, p.bot, false);
    B.rims(o, p.t, p.j0, p.j1, p.top, p.bot, true); B.edges(o, p.t, p.j0, p.j1);
    if (inside) { Out oi{&m, P[p.cp], true}; B.skin(oi, B.RB, 0, p.j0, p.j1, p.top, p.bot, false); }
  }
  for (auto it = out.byPart.begin(); it != out.byPart.end();) it = it->second.md.verts.empty() ? out.byPart.erase(it) : std::next(it);
}

void buildBones(const VoxelTexture& T, const std::shared_ptr<VoxelTexture>& TP, const vec3 P[CP_COUNT], bool slim, LowPolyBody& out) {
  auto& D = skinParts(slim);
  out.bones = true;
  out.hatBrim = -1; out.hair = out.beard = false; out.arm.md.verts.clear(); out.handRows[0] = out.handRows[1] = out.bootRows[0] = out.bootRows[1] = 0;
  // ---- rags: the skin's outer layer (a stray's) hung close round the bones, not round a body that isn't there: a hood
  // over the skull, cloth over the rib cage, sleeves and leggings round the limb bones; both sides of the cloth drawn (there
  // is no body inside it to hide its inside), closed by a hem where it stops
  {
    auto rag = [&](int cp, int sp, Shape S, float t, int j0, int j1, bool top, bool mid) {
      PartBuild B(T, D[sp], S, mid, mid);
      LowPolyMesh& m = out.ovl[cp];
      if (m.md.verts.empty()) startMesh(m, S, P[cp], TP);
      Out o{&m, P[cp]};
      B.skin(o, B.RO, t, j0, j1, top, false, false);
      B.rims(o, t, j0, j1, top, false, true); B.edges(o, t, j0, j1);
    };
    for (int i = 0; i < CP_COUNT; i++) out.ovl[i].md.verts.clear();
    rag(CP_HEAD, 0, skullShapeOf(D[0]), 0.55f, 0, 8, true, false);
    Shape cage = torsoShapeOf(D[1]);   // (the torso drawn in to the rib cage)
    for (Key& k : cage.prof[0]) { k.sx *= 0.86f; k.sz *= 0.86f; }
    cage.hemDrop = 0.6f;
    rag(CP_BODY, 1, cage, 0.45f, 0, 12, true, true);
    for (int s = 0; s < 2; s++) {   // (t in the bone's box, drawn in to a third: about two thirds of a pixel off the bone)
      const int au = s ? CP_ARML_U : CP_ARMR_U, lu = s ? CP_LEGL_U : CP_LEGR_U;
      rag(au, 2 + s, boneArmShapeOf(D[2 + s], s), 2.f, 6, 12, true, false); rag(au + 1, 2 + s, boneArmShapeOf(D[2 + s], s), 2.f, 1, 6, false, false);
      rag(lu, 4 + s, boneLegShapeOf(D[4 + s], s), 2.f, 6, 12, false, false); rag(lu + 1, 4 + s, boneLegShapeOf(D[4 + s], s), 2.f, 0, 6, false, false);
    }
    for (int i = 0; i < CP_COUNT; i++) {
      auto& v = out.ovl[i].md.verts;
      const size_t n = v.size();
      v.reserve(n * 2);
      for (size_t q = 0; q + 3 < n; q += 4) {
        if ((v[q].nao >> 3 & 3) != 3) continue;   // (the cloth's own planes; its hems, drawn darker, are edges)
        const VoxelVertex a = v[q], b = v[q + 1], c = v[q + 2], d = v[q + 3];
        for (VoxelVertex w : {a, d, c, b}) { w.nao = (u8)((w.nao & 7) | 1 << 3); v.push_back(w); }   // (its inside, darker)
      }
    }
  }
  for (int i = 0; i < CP_COUNT; i++) out.base[i].md.verts.clear();
  // ---- the skull (skullShapeOf)
  {
    const Shape S = skullShapeOf(D[0]);
    PartBuild B(T, D[0], S, false, false);
    Out ob{&out.base[CP_HEAD], P[CP_HEAD]};
    startMesh(*ob.m, S, P[CP_HEAD], TP);
    B.skin(ob, B.RB, 0, 0, 8, true, true, true);
  }
  // ---- the torso, every bone one texel of the body's picture where it lies (the ribs' picture is see-through between
  // its ribs: those texels are the picture's own bone colour)
  {
    Shape S; S.mn = D[1].mn; S.mx = D[1].mx;
    PartBuild B(T, D[1], S, false, false);
    Out o{&out.base[CP_BODY], P[CP_BODY]};
    startMesh(*o.m, S, P[CP_BODY], TP);
    // the texel of the face a point looks out of (d: which way), at its height
    auto tx = [&](vec3 p, vec3 d) {
      const int j = (int)std::floor(p.y - S.mn.y);
      if (std::fabs(d.x) > std::fabs(d.z)) return d.x > 0 ? B.pix(B.RB, 0, (int)std::floor(S.mx.z - p.z), j) : B.pix(B.RB, 1, (int)std::floor(p.z - S.mn.z), j);
      return d.z < 0 ? B.pix(B.RB, 5, (int)std::floor(S.mx.x - p.x), j) : B.pix(B.RB, 4, (int)std::floor(p.x - S.mn.x), j);
    };
    const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);
    // the spine: lumbar, chest and neck vertebrae up the back, a gap between each
    const float SZ = 0.75f;
    struct V { float y0, y1, hx, hz; };
    const V vert[] = {{13.95f, 15.0f, 0.74f, 0.6f}, {15.15f, 16.2f, 0.7f, 0.58f}, {16.35f, 17.45f, 0.6f, 0.52f}, {17.6f, 18.7f, 0.58f, 0.5f}, {18.85f, 19.95f, 0.56f, 0.5f},
                      {20.1f, 21.2f, 0.54f, 0.48f}, {21.35f, 22.4f, 0.5f, 0.46f}, {22.55f, 23.4f, 0.44f, 0.42f}, {23.55f, 24.45f, 0.42f, 0.4f}};
    for (const V& v : vert) {   // (closed at the column's two ends: between them the gaps are too thin to see into)
      const vec2 c = tx(vec3(0, (v.y0 + v.y1) * 0.5f, 2), Z);
      rod(o, {vec3(0, v.y0, SZ), vec3(0, v.y1, SZ)}, X, {vec2(v.hx, v.hz), vec2(v.hx, v.hz)}, 0.18f, {c}, &v == &vert[0], &v == &vert[std::size(vert) - 1]);
    }
    // the ribs: four pairs of bands from the spine round the sides to the sternum, sloping down to the front, the cage
    // widest a little below the middle
    struct R { float y, w, drop; };
    const R ribs[] = {{22.3f, 2.75f, 1.0f}, {20.7f, 3.35f, 1.15f}, {19.1f, 3.6f, 1.25f}, {17.5f, 3.45f, 1.35f}};
    const float zc = -0.25f, dz = 1.62f, th0 = 0.3f, th1 = PI - 0.17f;
    for (const R& r : ribs) for (int sd = -1; sd <= 1; sd += 2) {
      std::vector<vec3> pts; std::vector<vec2> half, px;
      const int N = 5;
      for (int k = 0; k < N; k++) {
        const float u = (float)k / (N - 1), th = th0 + (th1 - th0) * u;
        const float w = r.w * (1 - 0.12f * u * u);   // (narrowing a little toward the front)
        pts.push_back(vec3(sd * w * std::sin(th), r.y - r.drop * u * u * 0.6f - r.drop * 0.4f * u, zc + dz * std::cos(th)));
        half.push_back(vec2(0.36f - 0.06f * u, 0.22f));
      }
      for (int k = 0; k + 1 < N; k++) { const vec3 m = (pts[k] + pts[k + 1]) * 0.5f; px.push_back(tx(m, vec3(m.x, 0, m.z - zc))); }
      rod(o, pts, Y, half, 0, px, false, false);   // (its ends in the spine and the sternum)
    }
    // the sternum down the front, its top a little broader
    rod(o, {vec3(0, 22.1f, -1.88f), vec3(0, 19.8f, -1.95f), vec3(0, 17.1f, -1.85f)}, X, {vec2(0.7f, 0.2f), vec2(0.55f, 0.2f), vec2(0.38f, 0.18f)}, 0.1f,
        {tx(vec3(0, 21, -2), -Z), tx(vec3(0, 18.5f, -2), -Z)});
    // collarbones from the top of the sternum out to the shoulders, shoulder blades on the back
    for (int sd = -1; sd <= 1; sd += 2) {
      const float s = (float)sd;
      rod(o, {vec3(s * 0.55f, 22.35f, -1.75f), vec3(s * 2.7f, 22.85f, -1.45f), vec3(s * 4.95f, 23.25f, -0.45f)}, Z, {vec2(0.3f, 0.26f), vec2(0.26f, 0.24f), vec2(0.32f, 0.28f)}, 0.08f,
          {tx(vec3(s * 1.5f, 23.5f, -2), -Z), tx(vec3(s * 3.5f, 23.5f, -2), -Z)});
      rod(o, {vec3(s * 2.75f, 22.9f, 1.6f), vec3(s * 2.6f, 21.5f, 1.7f), vec3(s * 2.25f, 19.9f, 1.64f)}, X, {vec2(1.05f, 0.16f), vec2(0.72f, 0.16f), vec2(0.18f, 0.14f)}, 0,
          {tx(vec3(s * 3, 22, 2), Z), tx(vec3(s * 2.5f, 20, 2), Z)});
    }
    // the pelvis: the sacrum at the base of the spine, a curved wing over each hip, the two halves meeting at the front
    rod(o, {vec3(0, 14.0f, 0.95f), vec3(0, 12.3f, 1.08f), vec3(0, 11.3f, 0.75f)}, X, {vec2(0.95f, 0.3f), vec2(0.7f, 0.28f), vec2(0.25f, 0.22f)}, 0.1f,
        {tx(vec3(0, 13, 2), Z), tx(vec3(0, 12, 2), Z)});
    for (int sd = -1; sd <= 1; sd += 2) {
      const float s = (float)sd;
      // the wing: a band round from beside the sacrum and forward over the hip, flaring out at its top (a bowl)
      rod(o, {vec3(s * 0.95f, 13.35f, 1.1f), vec3(s * 2.35f, 13.75f, 0.85f), vec3(s * 3.05f, 13.6f, -0.05f), vec3(s * 2.8f, 13.15f, -0.95f)}, vec3(-s * 0.55f, -1, 0),
          {vec2(0.6f, 0.2f), vec2(0.88f, 0.22f), vec2(0.82f, 0.22f), vec2(0.45f, 0.2f)}, 0,
          {tx(vec3(s * 2, 13, 2), Z), tx(vec3(s * 3.5f, 13, 0), vec3(s, 0, 0)), tx(vec3(s * 3, 13, -2), -Z)});
      // down from the wing round the hip socket to the front, where the two halves meet
      rod(o, {vec3(s * 2.75f, 12.85f, -0.55f), vec3(s * 2.0f, 12.15f, -1.2f), vec3(s * 0.25f, 11.45f, -1.45f)}, Y, {vec2(0.32f, 0.24f), vec2(0.3f, 0.24f), vec2(0.36f, 0.24f)}, 0.08f,
          {tx(vec3(s * 2.5f, 12.5f, -2), -Z), tx(vec3(s * 1, 12, -2), -Z)});
    }
  }
  // ---- the limbs: each the limb's box drawn in to a thin bone, knobs at its ends (the same outward lean as the body's,
  // so the hands and feet are where the body's are)
  for (int side = 0; side < 2; side++) {
    const SkinPartDef& d = D[2 + side];
    const int up = side ? CP_ARML_U : CP_ARMR_U, dn = up + 1;
    const Shape S = boneArmShapeOf(d, side);
    auto out_ = armOut;
    PartBuild B(T, d, S, false, false);
    Out ou{&out.base[up], P[up]}, od{&out.base[dn], P[dn]};
    for (Out* o : {&ou, &od}) startMesh(*o->m, S, o->pivot, TP);
    // (closed only where an end shows: the shoulder and the wrist; at the elbow each end is inside the other bone)
    B.skin(ou, B.RB, 0, 5, 12, true, false, false); B.skin(od, B.RB, 0, 1, 7, false, true, false);
    // the hand: the body's hand in bone (its fingers on the same curl round the grip), the back of the hand a fan of thin
    // bones from the wrist to the knuckles
    const float sg = S.side, xc = (d.mn.x + d.mx.x) * 0.5f + sg * out_(12.8f);
    auto H = [&](float a, float y, float z) { return vec3(xc + sg * a, y, z); };
    const int fo = side ? 1 : 0;
    static const float LEN[4] = {0.95f, 1.07f, 1.0f, 0.82f};
    for (int kz = 0; kz < 4; kz++) {
      const float z = d.mn.z + kz + 0.5f, L = LEN[kz];
      const vec2 px = B.pix(B.RB, fo, fo == 0 ? 3 - kz : kz, 0);
      const vec3 p0 = H(0.72f, 13.05f, z), p1 = H(0.8f, 13.05f - 1.15f * L, z), p2 = H(-0.3f, 13.05f - 1.7f * L, z), p3 = H(-0.98f, 13.05f - 1.05f * L, z);
      const vec3 Zr(0, 0, 1);
      bar(od, H(0.25f, 13.55f, z * 0.45f), p0 + (p0 - H(0.25f, 13.55f, z * 0.45f)) * 0.15f, Zr, 0.2f, 0.2f, px, false, false);
      bar(od, p0, p1 + (p1 - p0) * 0.2f, Zr, 0.23f, 0.25f, px, false, false);   // (each joint's end inside the next)
      bar(od, p1 + (p1 - p2) * 0.25f, p2 + (p2 - p1) * 0.25f, Zr, 0.21f, 0.23f, px, false, false);
      bar(od, p2, p3, Zr, 0.19f, 0.2f, px, false, true);
    }
    const vec2 tp = B.pix(B.RB, 5, 2, 1);
    const float zf = d.mn.z;
    const vec3 t0 = H(0.25f, 13.6f, zf + 0.5f), t1 = H(0.2f, 12.55f, zf - 0.7f), t2 = H(-0.85f, 12.0f, zf - 0.55f);
    bar(od, t0, t1 + (t1 - t0) * 0.2f, vec3(sg, 0, 0), 0.24f, 0.24f, tp, false, false);
    bar(od, t1 + (t1 - t2) * 0.25f, t2, vec3(0, 0, 1), 0.22f, 0.22f, tp, false, true);
  }
  for (int side = 0; side < 2; side++) {
    const SkinPartDef& d = D[4 + side];
    const int up = side ? CP_LEGL_U : CP_LEGR_U, dn = up + 1;
    const Shape S = boneLegShapeOf(d, side);
    auto out_ = legOut;
    PartBuild B(T, d, S, false, false);
    Out ou{&out.base[up], P[up]}, od{&out.base[dn], P[dn]};
    for (Out* o : {&ou, &od}) startMesh(*o->m, S, o->pivot, TP);
    // (closed at the hip and the ankle; at the knee each end is inside the other bone)
    B.skin(ou, B.RB, 0, 5, 12, true, false, false); B.skin(od, B.RB, 0, 1, 7, false, true, false);
    // the foot under the ankle: a heel, the arch out to the ball of the foot, three toes
    const float sg = S.side, xf = (d.mn.x + d.mx.x) * 0.5f + sg * out_(0);
    const vec2 c0 = B.pix(B.RB, 5, 2, 0), c1 = B.pix(B.RB, 5, 1, 0), cb = B.pix(B.RB, 4, 2, 0);
    rod(od, {vec3(xf, 0.5f, 1.25f), vec3(xf, 0.55f, -0.1f)}, vec3(1, 0, 0), {vec2(0.5f, 0.5f), vec2(0.62f, 0.55f)}, 0.15f, {cb});
    rod(od, {vec3(xf, 0.62f, -0.1f), vec3(xf + sg * 0.05f, 0.32f, -1.75f)}, vec3(1, 0, 0), {vec2(0.62f, 0.38f), vec2(0.92f, 0.32f)}, 0.12f, {c0});
    for (int t = -1; t <= 1; t++)   // (four-sided, their roots in the arch)
      rod(od, {vec3(xf + sg * 0.05f + t * 0.62f, 0.28f, -1.6f), vec3(xf + sg * 0.05f + t * 0.66f, 0.2f, -2.85f + std::abs(t) * 0.3f)}, vec3(1, 0, 0),
          {vec2(0.2f, 0.2f), vec2(0.17f, 0.17f)}, 0, {c1}, false, true);
  }
}
} // namespace

int charLook() { return g_look; }
void setCharLook(int look) { g_look = look ? 1 : 0; }

u32 lowPolyQuadColour(const LowPolyMesh& m, size_t quad) {
  const VoxelVertex* v = m.md.verts.data() + quad * 4;
  if ((v[0].nao & 7) != VOXEL_FACE_TEX || !m.md.tex) return v[0].rgba;
  vec2 uv(0);
  for (int k = 0; k < 4; k++) uv += voxelUV(v[k].rgba) * 0.25f;
  const u8* p = m.md.tex->at((int)std::floor(uv.x), (int)std::floor(uv.y));
  return voxRGBA(p[0], p[1], p[2]);
}

void buildLowPolyBody(const SkinImage& s, const BodyShape& shape, LowPolyBody& out) {
  const auto LP = lookPartsRead(s.px.data());
  const bool made = LP.has_value() || gearRead(s.px.data()).has_value();
  const float aw = s.slim ? 3.f : 4.f, ax = 4 + aw / 2;
  const vec3 P[CP_COUNT] = {{0, 24, 0}, {0, 12, 0}, {ax, 22, 0}, {ax, 18, 0}, {-ax, 22, 0}, {-ax, 18, 0}, {2, 12, 0}, {2, 6, 0}, {-2, 12, 0}, {-2, 6, 0}};
  for (int i = 0; i < CP_COUNT; i++) out.pivot[i] = P[i];
  out.headScale = LOWPOLY_HEAD_SCALE; out.headDrop = -8 * (LOWPOLY_HEAD_SCALE - 1);
  auto& D = skinParts(s.slim);
  const float SHOULDER = 0.55f;
  // the picture the planes are painted with: the skin (its own layer solid, the outer layer cut out), and below it the
  // outer layer again for what is only printed on the head
  auto T = std::make_shared<VoxelTexture>();
  T->w = TEX_W; T->h = TEX_H; T->px.assign((size_t)TEX_W * TEX_H * 4, 0);
  for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) {
    const u8* p = s.at(x, y);
    const bool base = skinIsBasePixel(x, y);
    u8* t = T->px.data() + ((size_t)y * TEX_W + x) * 4;
    t[0] = p[0]; t[1] = p[1]; t[2] = p[2]; t[3] = base || p[3] >= 100 ? 255 : 0;
    if (!base) std::copy(t, t + 4, t + (size_t)PRINT_V * TEX_W * 4);
  }
  out.tex = T;
  if (shape.bones) { buildBones(*T, T, P, s.slim, out); return; }   // a skeleton: the same parts, in bone (its rags round them)
  const float SHELL = 0.5f;   // how far the outer layer stands off the body

  // ---- the head: a block, the pixel face kept flat and square, the jaw narrower; its hair, hat and beard solid pieces
  {
    const Shape S = headShapeOf(D[0], shape.headShape == "round");
    PartBuild B(*T, D[0], S, false, false);
    // a made character (the creator's: its 3D look or its parts in the skin) is never read for hair, a hat or a beard: its
    // head stays the plain head, and only what was chosen is added (assets/look_parts.h, assets/gear3d.h)
    const HeadPlan hp = made ? HeadPlan{} : planHead(s, B, *T);
    out.hatBrim = hp.brim; out.beard = hp.beard; out.hair = hp.cap && hp.brim < 0;
    Out ob{&out.base[CP_HEAD], P[CP_HEAD]}, oo{&out.ovl[CP_HEAD], P[CP_HEAD]};
    startMesh(*ob.m, S, P[CP_HEAD], T); startMesh(*oo.m, S, P[CP_HEAD], T);
    B.skin(ob, B.RB, 0, 0, 8, true, true, true);
    sculptHead(oo, B, S, hp);
    B.skin(oo, B.RO, 0.3f, 0, 8, true, true, false, PRINT_V);   // the rest (glasses, a band, a mask) printed close on the head
  }
  // ---- the torso: a neck, shoulders, a chest with a ridge down its middle, a waist pulled in at the belt, and below it
  // a hem that flares and hangs over the hips
  {
    Shape S = torsoShapeOf(D[1]);
    if (shape.sculpted()) for (Key& k : S.prof[0]) {   // the creator's sculpt: hips at the hem, the waist at the belt, the chest, the shoulders
      auto by = [](float v, float amt) { return 1 + (v - 1) * amt; };
      if (k.y <= 13) k.sx *= by(shape.hips, 0.9f);
      else if (k.y <= 16) { k.sx *= by(shape.waist, 0.9f); k.sz *= by(shape.waist, 0.7f); }
      else if (k.y <= 20) { k.sz *= by(shape.chest, 0.9f); k.rf *= by(shape.chest, 2.0f); k.sx *= by(shape.chest, 0.4f); }
      else if (k.y < 24) k.sx *= by(shape.shoulders, 0.8f);
    }
    PartBuild B(*T, D[1], S, true, true);
    Out ob{&out.base[CP_BODY], P[CP_BODY]}, oo{&out.ovl[CP_BODY], P[CP_BODY]};
    startMesh(*ob.m, S, P[CP_BODY], T); startMesh(*oo.m, S, P[CP_BODY], T);
    B.skin(ob, B.RB, 0, 0, 12, true, true, true);
    B.skin(oo, B.RO, SHELL, 0, 12, true, true, false); B.rims(oo, SHELL, 0, 12, true, true); B.edges(oo, SHELL, 0, 12);
  }
  // ---- arms, held a little out from the body: a shoulder cap, the upper arm narrowing to the elbow, a forearm that
  // opens into a cuff where the sleeve ends, then a hand: a palm, four fingers curled round what it holds, a thumb
  for (int side = 0; side < 2; side++) {
    const SkinPartDef& d = D[2 + side];
    const int up = side ? CP_ARML_U : CP_ARMR_U, dn = up + 1;
    Shape S; S.mn = d.mn; S.mx = d.mx; S.chamfer = 0.5f; S.side = side ? -1.f : 1.f;
    S.slopeY = 22; S.slope0 = SHOULDER; S.slope1 = 0.5f;
    PartBuild probe(*T, d, S, false, false);
    int cuff = LP ? 0 : endRow(probe, 2, 4, 60);   // (a made body: no cuff found in its colours)
    const int rows = cuff ? cuff : 2;
    out.handRows[side] = rows;
    const float yh = 12.f + rows;
    auto out_ = [](float y) { return (24 - y) / 12 * 0.7f; };   // how far out the arm hangs at a height
    S.endRows = rows; S.ledge = cuff != 0;
    S.prof[0] = {{yh, cuff ? 1.08f : 0.7f, cuff ? 1.12f : 0.8f, out_(yh)}, {yh + 1, cuff ? 0.98f : 0.84f, cuff ? 1.02f : 0.9f, out_(yh + 1)},
                 {18, 0.87f, 0.91f, out_(18)}, {21, 1.03f, 1.08f, out_(21)}, {23, 1.08f, 1.12f, out_(23)}, {24, 0.88f, 0.9f, 0}};
    S.prof[1] = {{12.8f, 0.64f, 1.06f, out_(12.8f)}, {13.7f, 0.58f, 0.78f, out_(13.7f)}};
    if (yh > 13.8f) S.prof[1].push_back({yh, 0.6f, 0.8f, out_(yh)});
    PartBuild B(*T, d, S, false, false);
    Out ou{&out.base[up], P[up]}, od{&out.base[dn], P[dn]}, su{&out.ovl[up], P[up]}, sd{&out.ovl[dn], P[dn]};
    for (Out* o : {&ou, &od, &su, &sd}) startMesh(*o->m, S, o->pivot, T);
    // halves overlapping by two pixels at the elbow (a bent arm never opens a gap); the outer layer splits there. The
    // lowest row is the fingers'.
    B.skin(ou, B.RB, 0, 4, 12, true, false, true); B.skin(od, B.RB, 0, 1, 8, false, false, true);
    B.skin(su, B.RO, SHELL, 6, 12, true, false, false); B.rims(su, SHELL, 6, 12, true, false); B.edges(su, SHELL, 6, 12);
    B.skin(sd, B.RO, SHELL, 1, 6, false, false, false); B.rims(sd, SHELL, 1, 6, false, false); B.edges(sd, SHELL, 1, 6);
    auto hand = [&](Out& o) {
      const int nz = B.n.z, fo = side ? 1 : 0;   // (fo: the face on the back of the hand)
      const float sg = S.side, k = B.n.x / 4.f, xc = (d.mn.x + d.mx.x) * 0.5f + sg * out_(12.8f);
      auto H = [&](float a, float y, float z) { return vec3(xc + sg * a * k, y, z); };   // a: outward from the palm's middle
      // the fingers, one a pixel of the skin: down from the knuckles at the back of the hand, in under the grip, the
      // tips turned up toward the palm
      static const float LEN[4] = {0.95f, 1.07f, 1.0f, 0.82f};
      for (int kz = 0; kz < nz; kz++) {
        const float z = d.mn.z + kz + 0.5f, L = LEN[kz & 3];
        const int col = fo == 0 ? nz - 1 - kz : kz;
        const vec2 px = B.pix(B.opq(fo, col, 0) ? B.RO : B.RB, fo, col, 0);
        const vec3 p0 = H(0.72f, 13.05f, z), p1 = H(0.8f, 13.05f - 1.15f * L, z), p2 = H(-0.3f, 13.05f - 1.7f * L, z), p3 = H(-0.98f, 13.05f - 1.05f * L, z);
        const vec3 Zr(0, 0, 1);
        bar(o, p0, p1 + (p1 - p0) * 0.25f, Zr, 0.45f, 0.52f * k, px, false, true);
        bar(o, p1 + (p1 - p2) * 0.3f, p2 + (p2 - p1) * 0.3f, Zr, 0.45f, 0.5f * k, px, true, true);
        bar(o, p2, p3, Zr, 0.45f, 0.46f * k, px, false, true);
      }
      // the thumb: forward of the palm, bent in across the grip
      const vec2 tp = B.pix(B.opq(5, B.n.x / 2, 1) ? B.RO : B.RB, 5, B.n.x / 2, 1);
      const float zf = d.mn.z;
      const vec3 t0 = H(0.25f, 13.6f, zf + 0.5f), t1 = H(0.2f, 12.55f, zf - 0.7f), t2 = H(-0.85f, 12.0f, zf - 0.55f);
      bar(o, t0, t1 + (t1 - t0) * 0.2f, vec3(sg, 0, 0), 0.5f * k, 0.46f, tp, false, true);
      bar(o, t1 + (t1 - t2) * 0.25f, t2, vec3(0, 0, 1), 0.44f, 0.44f * k, tp, true, true);
      // a sleeve that ends at the wrist: its cuff turned back
      if (cuff) B.band(o, yh, yh + 1.0f, 0.3f, 0, rows, 2);
    };
    hand(od);
    if (side == 0) {   // the whole right arm in one piece, measured from the middle of its hand end: the first-person arm
      Out oa{&out.arm, vec3(ax, 12, 0)};
      startMesh(out.arm, S, oa.pivot, T);
      B.skin(oa, B.RB, 0, 1, 12, true, false, true);
      B.skin(oa, B.RO, SHELL, 1, 12, true, false, false); B.rims(oa, SHELL, 1, 12, true, false); B.edges(oa, SHELL, 1, 12);
      hand(oa);
    }
  }
  // ---- legs, a little apart: thigh, a crease at the knee, calf, then a boot (when the skin has one: a turned top, a
  // sole, a toe cap) or an ankle and a bare foot
  for (int side = 0; side < 2; side++) {
    const SkinPartDef& d = D[4 + side];
    const int up = side ? CP_LEGL_U : CP_LEGR_U, dn = up + 1;
    Shape S; S.mn = d.mn; S.mx = d.mx; S.chamfer = 0.5f; S.side = side ? -1.f : 1.f;
    PartBuild probe(*T, d, S, false, false);
    const int boot = LP && LP->boots != 255 ? std::min<int>(LP->boots, 9) : endRow(probe, 1, 5, 60);   // (a made body: its feet bare unless shoes were put on)
    out.bootRows[side] = boot;
    S.toe = 1.7f;
    auto out_ = [](float y) { return 0.12f + (12 - y) / 12 * 0.5f; };   // how far apart the legs stand at a height
    const std::vector<Key> thigh = {{6, 0.9f, 0.94f, out_(6)}, {10, 1.04f, 1.1f, out_(10)}, {12, 1.0f, 1.06f, out_(12)}};
    if (boot) {
      const float yb = (float)boot;
      S.endRows = boot; S.ledge = true; S.toeTop = std::max(1.5f, std::min(yb, 3.f));
      S.prof[0] = {{yb, 0.86f, 0.9f, out_(yb)}};
      S.prof[1] = {{0, 1.1f, 1.08f, out_(0)}, {std::max(1.5f, yb - 1.5f), 0.98f, 1.0f, out_(yb - 1.5f)}, {yb, 1.14f, 1.18f, out_(yb)}};
    } else if (LP) {   // a made body's bare foot: a slim ankle, the foot long and low, toes forward (no sole, no boot top)
      S.toeTop = 1.3f; S.toe = 2.1f;
      S.prof[0] = {{0, 0.8f, 0.96f, out_(0)}, {0.9f, 0.78f, 0.92f, out_(0.9f)}, {2.1f, 0.66f, 0.74f, out_(2.1f)}, {4, 0.86f, 0.92f, out_(4)}};
    } else {
      S.toeTop = 2.f;
      S.prof[0] = {{0, 0.98f, 1.02f, out_(0)}, {2, 0.76f, 0.8f, out_(2)}, {4, 0.92f, 0.98f, out_(4)}};
    }
    for (const Key& k : thigh) if (S.prof[0].empty() || k.y > S.prof[0].back().y) S.prof[0].push_back(k);
    PartBuild B(*T, d, S, false, true);
    Out ou{&out.base[up], P[up]}, od{&out.base[dn], P[dn]}, su{&out.ovl[up], P[up]}, sd{&out.ovl[dn], P[dn]};
    for (Out* o : {&ou, &od, &su, &sd}) startMesh(*o->m, S, o->pivot, T);
    B.skin(ou, B.RB, 0, 4, 12, true, false, true); B.skin(od, B.RB, 0, 0, 8, false, true, true);
    B.skin(su, B.RO, SHELL, 6, 12, true, false, false); B.rims(su, SHELL, 6, 12, true, false); B.edges(su, SHELL, 6, 12);
    B.skin(sd, B.RO, SHELL, 0, 6, false, true, false); B.rims(sd, SHELL, 0, 6, false, true); B.edges(sd, SHELL, 0, 6);
    if (boot) {   // a sole under it, and a tall boot's top turned down
      B.band(od, 0, 0.7f, 0.32f, 1, 0, 0);
      if (boot >= 3) B.band(od, (float)boot - 1.3f, (float)boot + 0.15f, 0.5f, 1, boot - 1, 3);
    }
  }
}

size_t LowPolyArmour::tris() const { size_t n = 0; for (auto& [p, m] : byPart) n += m.tris(); for (auto& [p, m] : extras) n += m.tris(); return n; }

// a picture's small noise calmed: each texel that is near the middle colour of the drawn texels round it takes that
// colour (the shading a set baked into its little cubes, flattened onto one plane, read as a busy pattern); edges,
// trims and slits, far from it, stay as they are
static void calmPicture(VoxelTexture& T) {
  const float P[4] = {2, 40, 100, 2};   // (the median's radius, how near in lightness and in colour a texel must be to take it, passes)
  const int R = (int)P[0];
  auto lum = [](const u8* p) { return 0.3f * p[0] + 0.59f * p[1] + 0.11f * p[2]; };
  {   // small dark blotches (a set's black seams, the dark layer under its plates showing between them) among the metal: a
      // shadow of the metal round them instead; a dark area as big as the metal round it is the design, and stays
    const std::vector<u8> src = T.px;
    for (int y = 0; y < T.h; y++) for (int x = 0; x < T.w; x++) {
      const u8* c = &src[((size_t)y * T.w + x) * 4];
      if (c[3] < 128 || lum(c) >= 45) continue;
      u8 ch[3][49]; int n = 0, all = 0;
      for (int dy = -3; dy <= 3; dy++) for (int dx = -3; dx <= 3; dx++) {
        const int xx = x + dx, yy = y + dy;
        if (xx < 0 || yy < 0 || xx >= T.w || yy >= T.h) continue;
        const u8* q = &src[((size_t)yy * T.w + xx) * 4];
        if (q[3] < 128) continue;
        all++;
        if (lum(q) < 45) continue;
        for (int k = 0; k < 3; k++) ch[k][n] = q[k];
        n++;
      }
      if (all < 25 || n * 10 < all * 3) continue;   // (at least three tenths of the 7 x 7 round it the metal)
      u8* o = &T.px[((size_t)y * T.w + x) * 4];
      for (int k = 0; k < 3; k++) { std::nth_element(ch[k], ch[k] + n / 2, ch[k] + n); o[k] = (u8)(ch[k][n / 2] * 0.55f); }
    }
  }
  for (int pass = 0; pass < (int)P[3]; pass++) {
    const std::vector<u8> src = T.px;
    for (int y = 0; y < T.h; y++) for (int x = 0; x < T.w; x++) {
      const u8* c = &src[((size_t)y * T.w + x) * 4];
      if (c[3] < 128) continue;
      u8 ch[3][25]; int n = 0;
      for (int dy = -R; dy <= R; dy++) for (int dx = -R; dx <= R; dx++) {
        const int xx = x + dx, yy = y + dy;
        if (xx < 0 || yy < 0 || xx >= T.w || yy >= T.h) continue;
        const u8* q = &src[((size_t)yy * T.w + xx) * 4];
        if (q[3] < 128) continue;
        for (int k = 0; k < 3; k++) ch[k][n] = q[k];
        n++;
      }
      if (n * 2 < (2 * R + 1) * (2 * R + 1)) continue;
      u8 med[3];
      for (int k = 0; k < 3; k++) { std::nth_element(ch[k], ch[k] + n / 2, ch[k] + n); med[k] = ch[k][n / 2]; }
      if (std::fabs(lum(c) - lum(med)) >= P[1] || std::abs(c[0] - med[0]) + std::abs(c[1] - med[1]) + std::abs(c[2] - med[2]) >= P[2]) continue;
      u8* o = &T.px[((size_t)y * T.w + x) * 4];
      o[0] = med[0]; o[1] = med[1]; o[2] = med[2];
    }
  }
}

// the boxes of a 3D set that stand off the body (armor3dExtras), each a plain box painted from the set's own picture; on
// bones those on a limb are drawn in toward the bone
static void buildArmourExtras(const std::vector<Armor3dBox>& boxes, const std::shared_ptr<VoxelTexture>& pic, bool bones, LowPolyArmour& out) {
  std::map<std::string, std::vector<const Armor3dBox*>> byPart;
  for (const Armor3dBox& b : boxes) byPart[b.part].push_back(&b);
  for (auto& [part, list] : byPart) {
    const bool limb = part != "head" && part != "body";
    auto at = [&](vec3 p) { return bones && limb ? vec3(p.x * 0.6f, p.y, p.z * 0.6f) : p; };
    vec3 lo(1e9f);
    for (auto* b : list) for (auto& c : b->c) lo = glm::min(lo, at(c));
    LowPolyMesh& m = out.extras[part];
    m.md.verts.clear(); m.md.tex = pic; m.voxel = 1.f / 64.f; m.origin = lo - vec3(1);
    Out o{&m, vec3(0)};
    for (auto* b : list) for (const auto& f : b->face) {
      vec3 q[4]; vec3 c(0);
      for (int k = 0; k < 4; k++) { q[k] = at(f.p[k]); c += q[k] * 0.25f; }
      o.quad(q, f.uv, c - at(b->mid));
    }
    if (m.md.verts.empty()) out.extras.erase(part);
  }
}

std::shared_ptr<VoxelTexture> armourPicture(const std::vector<WornArmourGrid>& grids, bool slim, bool calm) {
  const int K = ARMOUR_K;
  auto T = std::make_shared<VoxelTexture>();
  T->w = 64 * K; T->h = 64 * K; T->px.assign((size_t)T->w * T->h * 4, 0);
  auto& D = skinParts(slim);
  const float aw = slim ? 3.f : 4.f, ax = 4 + aw / 2;
  const vec3 PV[CP_COUNT] = {{0, 24, 0}, {0, 12, 0}, {ax, 22, 0}, {ax, 18, 0}, {-ax, 22, 0}, {-ax, 18, 0}, {2, 12, 0}, {2, 6, 0}, {-2, 12, 0}, {-2, 6, 0}};
  static const int OWNER[CP_COUNT] = {0, 1, 2, 2, 3, 3, 4, 4, 5, 5};   // the skin part each body part is a half of
  for (int sp = 0; sp < 6; sp++) {
    std::vector<std::pair<const WornArmourGrid*, vec3>> mine;   // (its grid, its part's pivot)
    for (const WornArmourGrid& W : grids) for (int cp = 0; cp < CP_COUNT; cp++) if (OWNER[cp] == sp && W.part == charPartName(cp)) mine.push_back({&W, PV[cp]});
    if (mine.empty()) continue;
    const SkinPartDef& d = D[sp];
    const auto R = skinRects(d.uv.x, d.uv.y, d.sz.x, d.sz.y, d.sz.z);
    const vec3 mn = d.mn, mx = d.mx, n = vec3(d.sz);
    // the first armour voxel met coming in toward a point of the box from just over 2 px out (its parts that stand off
    // further, a horn or a crest, are left out: the piece is a shell that follows the body)
    // (past a near-black voxel, a set's seam or the dark under its plates, to the plate behind it when there is one: flat
    //  on the shell, those read as black blotches; with nothing behind, the dark is kept)
    auto colourAt = [&](vec3 p, vec3 out) -> u32 {
      u32 dark = 0;
      for (float s = 2.2f; s >= -0.4f; s -= 0.25f) {
        const vec3 q = p + out * s;
        for (auto& [W, pv] : mine) {
          const vec3 g = (q - pv - W->lo) * (float)CHAR_VPP;
          if (u32 c = W->g.at((int)std::floor(g.x), (int)std::floor(g.y), (int)std::floor(g.z))) {
            if (!calm || 0.3f * (c & 255) + 0.59f * ((c >> 8) & 255) + 0.11f * ((c >> 16) & 255) >= 40) return c;
            if (!dark) dark = c;
          }
        }
      }
      return dark;
    };
    for (int f = 0; f < 6; f++) for (int ty = 0; ty < R[f].h * K; ty++) for (int tx = 0; tx < R[f].w * K; tx++) {
      const float u = (tx + 0.5f) / K, r = (ty + 0.5f) / K;   // (columns from the face's left as seen, rows from its top)
      vec3 p, o;
      switch (f) {   // (the skin's own layout: render a face's column u at these places, as PartBuild does)
        case 5: p = vec3(mx.x - u, mx.y - r, mn.z); o = vec3(0, 0, -1); break;
        case 1: p = vec3(mn.x, mx.y - r, mn.z + u); o = vec3(-1, 0, 0); break;
        case 4: p = vec3(mn.x + u, mx.y - r, mx.z); o = vec3(0, 0, 1); break;
        case 0: p = vec3(mx.x, mx.y - r, mx.z - u); o = vec3(1, 0, 0); break;
        case 2: p = vec3(mn.x + n.x - u, mx.y, mn.z + n.z - r); o = vec3(0, 1, 0); break;
        default: p = vec3(mn.x + n.x - u, mn.y, mn.z + r); o = vec3(0, -1, 0); break;
      }
      const u32 c = colourAt(p, o);
      if (!c) continue;
      u8* t = T->px.data() + ((size_t)(R[f].y * K + ty) * T->w + R[f].x * K + tx) * 4;
      t[0] = (u8)(c & 255); t[1] = (u8)((c >> 8) & 255); t[2] = (u8)((c >> 16) & 255); t[3] = 255;
    }
  }
  if (calm) calmPicture(*T);
  return T;
}

void lowPolyArmour(const std::string& itemKey, const std::string& dyeTrim, int slot, bool slim, int fit, const TileSet& ts, LowPolyArmour& out, WornArmourInfo* info) {
  out.byPart.clear(); out.extras.clear();
  std::vector<WornArmourGrid> grids;
  WornArmourInfo inf;
  wornArmourGrids(itemKey, dyeTrim, slot, slim, ts, grids, &inf);
  if (info) *info = inf;
  out.tex = armourPicture(grids, slim);
  buildArmourShells(out.tex, slot, slim, fit == ARMOR_BONES, out);
  // a 3D set's crowns, horns, crests and spikes on the helm: its own boxes, standing off the shell (a mixed piece's cells
  // colour its shells; its extras would be the set's own colours, so it has none). Not the boxes round the body, arms and
  // legs (pauldrons, bracers, cuffs, knee plates, a cape's hood): over the low-poly body they stood out as blocks, a cuff
  // stiff round a bending forearm; the shells under them carry their colours and bend with the limb
  if (inf.set3d && !inf.mixed && slot == 0) {
    auto pic = std::make_shared<VoxelTexture>();
    std::vector<Armor3dBox> boxes;
    if (armor3dExtras(inf.mat, slot, slim ? 3.f : 4.f, inf.tint3d, ARMOUR_EXTRA_REACH, boxes, *pic)) {
      // (on the head, up on it, and slim: a crest, a spike, horns. Not a broad box: a second helm boxed round the head, a
      //  mantle or a cloth hanging down a side, a tall plate behind; over the low-poly head those read as blocks)
      boxes.erase(std::remove_if(boxes.begin(), boxes.end(), [](const Armor3dBox& b) {
        if (b.part != "head") return true;
        vec3 m(0), lo(1e9f), hi(-1e9f); for (const vec3& c : b.c) { m += c * 0.125f; lo = glm::min(lo, c); hi = glm::max(hi, c); }
        const float dx = glm::length(b.c[1] - b.c[0]), dy = glm::length(b.c[2] - b.c[0]), dz = glm::length(b.c[4] - b.c[0]);
        const float thin = std::min({dx, dy, dz});
        const bool round = lo.x < -3.5f && hi.x > 3.5f && lo.z < -3.5f && hi.z > 3.5f;   // (it goes all round the head)
        return m.y < 5.f || thin > 3.5f || (round && m.y < 8.f);   // (the head's box is 0..8 up from its pivot; a crown round its top stays)
      }), boxes.end());
      if (!boxes.empty()) buildArmourExtras(boxes, pic, fit == ARMOR_BONES, out);
    }
  }
}
void lowPolyArmourShells(const std::shared_ptr<VoxelTexture>& picture, int slot, bool slim, int fit, bool inside, LowPolyArmour& out) {
  out.byPart.clear(); out.extras.clear(); out.tex = picture;
  if (picture) buildArmourShells(picture, slot, slim, fit == ARMOR_BONES, out, inside);
}

void lowPolyArm(const SkinImage& skin, VoxelMeshData& md, VoxelFrame& frame) {
  LowPolyBody B; buildLowPolyBody(skin, BodyShape(), B);
  md = std::move(B.arm.md);
  frame.voxel = B.arm.voxel / 16.f;
  frame.origin = B.arm.origin / 16.f + vec3(0, -0.34375f, 0);
}

// gear3d's shapes (hair, beards, hats, ears, robes...) as solid pieces: each six-sided shape drawn by its own faces, a
// long face in two planes' worth of colour, each one colour
bool buildLowPolyShapes(const std::vector<const GearShape*>& shapes, const std::function<u32(const GearShape&, vec3)>& col, vec3 pivot, LowPolyMesh& out) {
  out.md.verts.clear();
  if (shapes.empty()) return false;
  vec3 lo(1e9f);
  for (auto* g : shapes) for (auto& p : g->pts) lo = glm::min(lo, p);
  out.voxel = 1.f / 64.f; out.origin = lo - vec3(1) - pivot;
  Out o{&out, pivot};
  // the corners of each face as (corner index) x4, counter-clockwise from outside when the corners run +x +y +z
  static const int F[6][4] = {{4, 6, 7, 5}, {0, 1, 3, 2}, {2, 3, 7, 6}, {0, 4, 5, 1}, {1, 5, 7, 3}, {0, 2, 6, 4}};
  for (auto* g : shapes) {
    const auto& p = g->pts;
    vec3 mid(0); for (auto& q : p) mid += q * 0.125f;
    const bool flip = glm::dot(glm::cross(p[4] - p[0], p[2] - p[0]), p[1] - p[0]) < 0;   // corners run the other way round (a mirrored piece)
    for (int f = 0; f < 6; f++) {
      vec3 c[4] = {p[F[f][0]], p[F[f][1]], p[F[f][2]], p[F[f][3]]};
      if (flip) std::swap(c[1], c[3]);
      const int nu = clampv((int)std::ceil(std::max(glm::length(c[1] - c[0]), glm::length(c[2] - c[3])) / 4.5f), 1, 2);
      const int nv = clampv((int)std::ceil(std::max(glm::length(c[3] - c[0]), glm::length(c[2] - c[1])) / 4.5f), 1, 2);
      auto at = [&](float u, float v) { return glm::mix(glm::mix(c[0], c[1], u), glm::mix(c[3], c[2], u), v); };
      for (int j = 0; j < nv; j++) for (int i = 0; i < nu; i++) {
        vec3 q[4] = {at((float)i / nu, (float)j / nv), at((float)(i + 1) / nu, (float)j / nv), at((float)(i + 1) / nu, (float)(j + 1) / nv), at((float)i / nu, (float)(j + 1) / nv)};
        vec3 m = (q[0] + q[1] + q[2] + q[3]) * 0.25f;
        u32 cc = col(*g, m + (mid - m) * 0.08f);
        if (!cc) continue;
        o.flat(q, cc);
      }
    }
  }
  return !out.md.verts.empty();
}

} // namespace dq
