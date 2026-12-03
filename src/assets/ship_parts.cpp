// assets/ship_parts.cpp — see ship_parts.h. The kit's builder and its parts.
#include "assets/ship_parts.h"
#include "gen/canopy_bay.h"
#include <algorithm>
#include <array>

namespace dq::hull {

namespace {
// the materials a family adds at run time (registerHullMaterial): ids from M_COUNT up
struct ExtraMat { std::string tile; u32 colour; MatKind kind; };
std::vector<ExtraMat>& extraMats() { static std::vector<ExtraMat> v; return v; }
const ExtraMat* extraMat(int m) { const int i = m - M_COUNT; return i >= 0 && i < (int)extraMats().size() ? &extraMats()[(size_t)i] : nullptr; }
}

int registerHullMaterial(const std::string& tile, u32 colour, MatKind kind) {
  auto& v = extraMats();
  for (size_t i = 0; i < v.size(); i++) if (v[i].tile == tile && v[i].kind == kind) return M_COUNT + (int)i;
  v.push_back({tile, colour, kind});
  return M_COUNT + (int)v.size() - 1;
}
int hullMaterialCount() { return M_COUNT + (int)extraMats().size(); }

bool matGlows(int m) { if (const ExtraMat* e = extraMat(m)) return e->kind == MK_GLOW; return m >= M_GLOW_AZURE && m < M_COUNT; }
bool matGlass(int m) { const ExtraMat* e = extraMat(m); return e && e->kind == MK_GLASS; }
bool matPlate(int m) { if (const ExtraMat* e = extraMat(m)) return e->kind == MK_PLATE; return m >= M_PLATE && m <= M_LIGHT_F; }
const char* matTile(int m) {
  if (const ExtraMat* e = extraMat(m)) return e->kind == MK_GLOW ? nullptr : e->tile.c_str();
  static const char* T[M_COUNT] = {"sk_hull_plate", "sk_hull_plate_b", "sk_hull_plate_c", "sk_hull_plate_d", "sk_hull_plate_e", "sk_hull_light",
                                   "sk_hull_stencil", "sk_hull_frame", "sk_hull_tall_t", "sk_hull_tall_m", "sk_hull_tall_f", "sk_hull_light_t", "sk_hull_light_f", "sk_hull_mid", "sk_hull_mid_b", "sk_hull_dark", "sk_hull_seam", "sk_hull_bronze",
                                   "sk_hull_drum", "sk_hull_louvre", "sk_hull_vent", "sk_hull_tread", "sk_hull_hazard",
                                   "sk_hull_rim_light", "sk_hull_rim_mid", "sk_hull_rim_dark"};
  return m >= 0 && m < M_COUNT ? T[m] : nullptr;
}
u32 matColour(int m) {   // (r | g << 8 | b << 16): the pictures' means (tools/port/ship_hull_paint.py), the glows' colours
  if (const ExtraMat* e = extraMat(m)) return e->colour;
  static const u32 C[M_COUNT] = {0x54595B, 0x53585A, 0x525658, 0x4F5355, 0x515557, 0x747978, 0x5C6264, 0x2E455F, 0x585D5F, 0x555B5D, 0x515658, 0x7A7F7E, 0x727776,
                                 0x5C6264, 0x4F5456, 0x373A3C, 0x333638, 0x2E4C6E, 0x4F4238, 0x343739, 0x252729, 0x515658, 0x1C597C,
                                 0x7F8483, 0x5D6365, 0x393C3E,
                                 0xFFC83F, 0xFFF6E8, 0x2E9CFF, 0xD8E03F, 0x7AFF7C, 0x3A30FF, 0x6AFF5A, 0xF2F6FF, 0xFFC860};
  return m >= 0 && m < M_COUNT ? C[m] : 0x808080;
}
vec3 Quad::normal() const {
  const vec3 n = tri() ? glm::cross(p[1] - p[0], p[2] - p[0]) : glm::cross(p[2] - p[0], p[3] - p[1]);
  const float l = glm::length(n);
  return l > 1e-9f ? n / l : vec3(0, 1, 0);
}

// ---------------------------------------------------------------- the builder
float Builder::sh(float y) const { return 0.86f + 0.14f * std::clamp((y - yLo) / (yHi - yLo), 0.f, 1.f); }
float Builder::rnd() { seed = seed * 1664525u + 1013904223u; return (float)(seed >> 8 & 0xFFFF) / 65536.f; }

void Builder::quad(vec3 a, vec3 b, vec3 c, vec3 d, int mat, vec3 face, float k) {
  vec3 n = glm::cross(c - a, d - b);
  if (glm::dot(n, n) < 1e-12f) { n = glm::cross(b - a, c - a); if (glm::dot(n, n) < 1e-12f) return; }
  Quad q; q.mat = (u8)mat; q.part = part;
  if (glm::dot(n, face) < 0) { std::swap(b, d); n = -n; }
  q.p[0] = a; q.p[1] = b; q.p[2] = c; q.p[3] = d;
  if (b == c) { q.p[1] = c; q.p[2] = d; q.p[3] = d; }   // (keep a triangle's repeated corner last)
  else if (a == b) { q.p[0] = b; q.p[1] = c; q.p[2] = d; q.p[3] = d; }
  else if (d == a) { q.p[3] = q.p[2]; }
  n = glm::normalize(n);
  vec3 V;
  if (glm::dot(vHint, vHint) > 0) V = vHint - n * glm::dot(vHint, n);
  else if (std::fabs(n.y) < 0.8f) V = -AY + n * n.y;
  else V = AZ - n * n.z;
  if (glm::dot(V, V) < 1e-8f) V = AX - n * n.x;
  V = glm::normalize(V);
  const vec3 U = glm::cross(n, V);
  for (int i = 0; i < 4; i++) { q.uv[i] = vec2(glm::dot(q.p[i], U), glm::dot(q.p[i], V)) + uvOff; q.shade[i] = sh(q.p[i].y) * k * kMul; }
  out.push_back(q);
}
void Builder::quadUV(vec3 a, vec3 b, vec3 c, vec3 d, vec2 ua, vec2 ub, vec2 uc, vec2 ud, int mat, float k) {
  Quad q; q.mat = (u8)mat; q.part = part;
  q.p[0] = a; q.p[1] = b; q.p[2] = c; q.p[3] = d; q.uv[0] = ua; q.uv[1] = ub; q.uv[2] = uc; q.uv[3] = ud;
  for (int i = 0; i < 4; i++) q.shade[i] = sh(q.p[i].y) * k * kMul;
  out.push_back(q);
}
void Builder::cell(vec3 tl, vec3 tr, vec3 br, vec3 bl, int mat, float k) {
  // tl -> bl -> br -> tr runs counter-clockwise seen from outside; the picture's top (v 0) along the top edge
  quadUV(tl, bl, br, tr, vec2(0, 0), vec2(0, 1), vec2(1, 1), vec2(1, 0), mat, k);
}
void Builder::poly(const std::vector<vec3>& P, int mat, vec3 face, float k) {
  // (fanned in pairs; a pair with a sliver of no area split, the sliver left out: a measured section's nearly straight run)
  auto area = [&](size_t a, size_t b, size_t c) { const vec3 n = glm::cross(P[b] - P[a], P[c] - P[a]); return glm::dot(n, n); };
  size_t i = 1;
  for (; i + 2 < P.size(); i += 2) {
    const vec3 dg = glm::cross(P[i + 1] - P[0], P[i + 2] - P[i]);   // (its diagonals: none crossing, a fold)
    if (area(0, i, i + 1) > 1e-12f && area(0, i + 1, i + 2) > 1e-12f && glm::dot(dg, dg) > 1e-12f) quad(P[0], P[i], P[i + 1], P[i + 2], mat, face, k);
    else {
      if (area(0, i, i + 1) > 1e-12f) tri(P[0], P[i], P[i + 1], mat, face, k);
      if (area(0, i + 1, i + 2) > 1e-12f) tri(P[0], P[i + 1], P[i + 2], mat, face, k);
    }
  }
  if (i + 1 < P.size() && area(0, i, i + 1) > 1e-12f) tri(P[0], P[i], P[i + 1], mat, face, k);
}
void Builder::bands(const std::vector<vec3>& A, const std::vector<vec3>& B, int mat, vec3 c, bool closed, float k) {
  const size_t n = A.size();
  for (size_t i = 0; i < (closed ? n : n - 1); i++) {
    const size_t j = (i + 1) % n;
    const vec3 m = (A[i] + A[j] + B[i] + B[j]) * 0.25f;
    quad(A[i], A[j], B[j], B[i], mat, m - c, k);
  }
}
void Builder::cbox(vec3 c, vec3 U, vec3 V, vec3 W, vec3 h, float ch, int mat, int endMat, bool cap0) {
  ch = std::min({ch, h.x * 0.45f, h.y * 0.45f});
  const vec2 s[8] = {{h.x, h.y - ch}, {h.x - ch, h.y}, {-h.x + ch, h.y}, {-h.x, h.y - ch}, {-h.x, -h.y + ch}, {-h.x + ch, -h.y}, {h.x - ch, -h.y}, {h.x, -h.y + ch}};
  std::vector<vec3> A, B;
  for (int i = 0; i < 8; i++) {
    if (ch <= 0 && i % 2 == 1) continue;   // (unchamfered: its four corners once)
    A.push_back(c + U * s[i].x + V * s[i].y - W * h.z); B.push_back(c + U * s[i].x + V * s[i].y + W * h.z);
  }
  bands(A, B, mat, c, true);
  const int em = endMat >= 0 ? endMat : mat;
  if (cap0) poly(A, em, -W);
  poly(B, em, W);
}
void Builder::stud(vec3 p, vec3 N, vec3 U, float hu, float hv, float o, int mat, float ch) {
  const vec3 V = glm::normalize(glm::cross(N, U));
  cbox(p + N * (o * 0.5f), U, V, N, vec3(hu, hv, o * 0.5f), ch, mat, -1, false);
}
void Builder::plate(vec3 o, vec3 U, vec3 V, vec3 N, float w, float h, int cols, int rows, const int* mats, int nMats, float proud, float bev, int rim) {
  if (w <= 2 * bev + 0.02f || h <= 2 * bev + 0.02f) return;
  cols = std::max(1, cols); rows = std::max(1, rows);
  const vec3 o1 = o + U * w, o2 = o + U * w + V * h, o3 = o + V * h;
  const vec3 t0 = o + (U + V) * bev + N * proud, t1 = o1 + (-U + V) * bev + N * proud, t2 = o2 - (U + V) * bev + N * proud, t3 = o3 + (U - V) * bev + N * proud;
  // (a plate picture laid whole across each cell; a fill by position, a picture a block)
  auto face = [&](vec3 tl, vec3 tr, vec3 br, vec3 bl, int m) { if (matPlate(m)) cell(tl, tr, br, bl, m); else quad(tl, bl, br, tr, m, N); };
  if (!detail) { face(t3, t2, t1, t0, matPlate(mats[0]) ? M_MID : mats[0]); return; }
  const float cw = (w - 2 * bev) / cols, chh = (h - 2 * bev) / rows;
  for (int j = 0; j < rows; j++) for (int i = 0; i < cols; i++) {
    const vec3 bl = t0 + U * (cw * i) + V * (chh * j);
    const int m = mats[(size_t)(j * cols + i) % (size_t)nMats];
    face(bl + V * chh, bl + U * cw + V * chh, bl + U * cw, bl, m);
  }
  if (proud <= 0.005f) return;
  // the sides: a rim picture read along each edge (its lit lip at the face's edge), the top side the lightest
  const vec3 T[4] = {t0, t1, t2, t3}, Bs[4] = {o, o1, o2, o3};
  const float kk[4] = {0.8f, 1.0f, 1.12f, 0.95f};   // (foot, right, top, left)
  const float L[4] = {w, h, w, h};
  for (int e = 0; e < 4; e++) {
    const int f = (e + 1) % 4;
    const float across = std::sqrt(proud * proud + bev * bev);
    // corners counter-clockwise from outside: the face's edge (f -> e) and the base's (e -> f)
    quadUV(T[f], T[e], Bs[e], Bs[f], vec2(L[e], 0.f), vec2(0.f, 0.f), vec2(0.f, across), vec2(L[e], across), rim, kk[e]);
    // (turn it out if it came in: the side faces away from the plate's middle)
    Quad& q = out.back();
    const vec3 mid = (T[0] + T[2]) * 0.5f - N * proud * 0.5f;
    if (glm::dot(q.normal(), (q.p[0] + q.p[2]) * 0.5f - mid) < 0) { std::swap(q.p[1], q.p[3]); std::swap(q.uv[1], q.uv[3]); std::swap(q.shade[1], q.shade[3]); }
  }
}
void Builder::drum(vec3 c, vec3 axis, vec3 up, int n, const std::vector<St>& S, int cap0, int cap1, float phase) {
  axis = glm::normalize(axis);
  const vec3 A = glm::normalize(up - axis * glm::dot(up, axis)), Bv = glm::cross(axis, A);
  auto ring = [&](const St& s) { std::vector<vec3> v(n); for (int i = 0; i < n; i++) { const float a = phase + TAU * i / n; v[i] = c + axis * s.t + (A * std::cos(a) + Bv * std::sin(a)) * s.r; } return v; };
  for (size_t i = 0; i + 1 < S.size(); i++) {
    const auto R0 = ring(S[i]), R1 = ring(S[i + 1]);
    const vec3 mid = c + axis * ((S[i].t + S[i + 1].t) * 0.5f);
    if (std::fabs(S[i].t - S[i + 1].t) < 1e-5f) {   // a step: an annulus facing back where it widens, on where it narrows
      const vec3 dir = S[i + 1].r < S[i].r ? axis : -axis;
      for (int k = 0; k < n; k++) { const int j = (k + 1) % n; quad(R0[k], R0[j], R1[j], R1[k], S[i + 1].mat, dir); }
      continue;
    }
    for (int k = 0; k < n; k++) {   // the band: its picture round the drum (u the arc, v along the axis)
      const int j = (k + 1) % n;
      const float u0 = S[i].r * TAU * k / n, u1 = S[i].r * TAU * (k + 1) / n;
      const vec3 m = (R0[k] + R0[j] + R1[k] + R1[j]) * 0.25f;
      vec3 nn = glm::cross(R1[k] - R0[k], R0[j] - R0[k]);
      // (the winding whose normal (Quad::normal) looks out from the axis; a band running back along it, a bell's throat,
      // is a cavity's wall: it looks in to the axis)
      nn = glm::cross(R1[j] - R0[k], R0[j] - R1[k]);
      const float way = S[i + 1].t > S[i].t ? 1.f : -1.f;
      if (glm::dot(nn, m - (mid + axis * glm::dot(m - mid, axis))) * way > 0)
        quadUV(R0[k], R1[k], R1[j], R0[j], vec2(u0, S[i].t), vec2(u0, S[i + 1].t), vec2(u1, S[i + 1].t), vec2(u1, S[i].t), S[i + 1].mat);
      else quadUV(R0[k], R0[j], R1[j], R1[k], vec2(u0, S[i].t), vec2(u1, S[i].t), vec2(u1, S[i + 1].t), vec2(u0, S[i + 1].t), S[i + 1].mat);
    }
  }
  if (cap0 >= 0) poly(ring(S.front()), cap0, -axis);
  if (cap1 >= 0) poly(ring(S.back()), cap1, axis);
}

namespace {

// a flank's frame: along (z) as seen from outside on that side, up (y), out (x)
struct Frame { vec3 U, V, N; float s; };
Frame flankFrame(int side) { const float s = (float)side; return {side < 0 ? AZ : -AZ, AY, AX * s, s}; }
// a point on the flank (x out from the middle line) at (z, y)
vec3 fp(int side, float x, float z, float y) { return vec3(x * (float)side, y, z); }

// bottom-left of a rectangle z0..z1, y0..y1 on the flank, seen from outside (port: z0 is left; starboard: z1 is)
vec3 rectOrigin(int side, float x, float z0, float z1, float y0) { return fp(side, x, side < 0 ? z0 : z1, y0); }

// an opening's reveal: four faces from the flank (x) in to xIn round z a0..a1, y y0..y1, facing in to the opening's middle
void reveal(Builder& b, int side, float x, float xIn, float a0, float a1, float y0, float y1, int mat) {
  const vec3 c = fp(side, (x + xIn) * 0.5f, (a0 + a1) * 0.5f, (y0 + y1) * 0.5f);
  auto Q = [&](vec3 p, vec3 q, vec3 r, vec3 t) { b.quad(p, q, r, t, mat, c - (p + q + r + t) * 0.25f); };
  Q(fp(side, x, a0, y0), fp(side, x, a1, y0), fp(side, xIn, a1, y0), fp(side, xIn, a0, y0));
  Q(fp(side, x, a0, y1), fp(side, x, a1, y1), fp(side, xIn, a1, y1), fp(side, xIn, a0, y1));
  Q(fp(side, x, a0, y0), fp(side, x, a0, y1), fp(side, xIn, a0, y1), fp(side, xIn, a0, y0));
  Q(fp(side, x, a1, y0), fp(side, x, a1, y1), fp(side, xIn, a1, y1), fp(side, xIn, a1, y0));
}

// a rust frame round an opening on a flank: a raised band `w` wide standing `pr` out, bevelled (a plate's way)
void openingFrame(Builder& b, int side, float x, float a0, float a1, float y0, float y1, float w, float pr, int mat = M_BRONZE) {
  const Frame F = flankFrame(side);
  const float L[4][4] = {{a0 - w, a1 + w, y0 - w, y0}, {a0 - w, a1 + w, y1, y1 + w}, {a0 - w, a0, y0, y1}, {a1, a1 + w, y0, y1}};
  for (auto& r : L) b.plate1(rectOrigin(side, x, r[0], r[1], r[2]), F.U, F.V, F.N, r[1] - r[0], r[3] - r[2], mat, pr, 0.03f, M_RIM_DARK);
}

// what a column of a flank is
enum Col { C_PLAIN, C_LOUVRE, C_LIGHT, C_FRAMED, C_SCREEN, C_SEAMED };

} // namespace

// ---------------------------------------------------------------- outlines
std::vector<vec2> Outline::pts() const {
  return {{0, yKeel}, {xb, yKeel}, {x, yFoot}, {x, yTop}, {xr, yRoof}, {0, yRoof}, {-xr, yRoof}, {-x, yTop}, {-x, yFoot}, {-xb, yKeel}};
}
void ringFace(Builder& b, float z, const Outline& outer, const Outline& inner, float facing) {
  const auto O = outer.pts(), I = inner.pts();
  for (size_t i = 0; i < O.size(); i++) {
    const size_t j = (i + 1) % O.size();
    b.quad(vec3(O[i], z), vec3(O[j], z), vec3(I[j], z), vec3(I[i], z), M_MID_B, AZ * facing, 0.95f);
  }
  if (!b.detail) return;
  const vec3 N = AZ * facing, U = facing < 0 ? -AX : AX;   // (seen from outside: right along U)
  auto platesAt = [&](float xa, float xb, float ya, float yb) {   // a rectangle of the face, xa < xb
    const float w = xb - xa - 0.1f, h = yb - ya - 0.1f;
    if (w < 0.45f || h < 0.45f) return;
    const int cols = std::max(1, (int)std::lround(w)), rows = std::max(1, (int)std::lround(h));
    std::vector<int> mats; for (int k = 0; k < cols * rows; k++) mats.push_back(k % 4 == 1 ? M_PLATE_B : k % 5 == 3 ? M_LIGHT : k % 3 == 2 ? M_PLATE_D : M_PLATE);
    b.plate(vec3(facing < 0 ? xb - 0.05f : xa + 0.05f, ya + 0.05f, z), U, AY, N, w, h, cols, rows, mats.data(), (int)mats.size(), 0.05f);
  };
  const Outline& hi = outer.yRoof >= inner.yRoof ? outer : inner;
  const Outline& lo = outer.yRoof >= inner.yRoof ? inner : outer;
  const float xr = std::min(hi.xr, lo.xr);
  platesAt(-xr, xr, lo.yRoof, hi.yRoof);
  if (hi.x > lo.x + 0.45f) for (float s : {-1.f, 1.f}) {
    const float ya = std::max(lo.yFoot, hi.yFoot), yb = std::min(lo.yTop, hi.yTop);
    if (s < 0) platesAt(-hi.x, -lo.x, ya, yb); else platesAt(lo.x, hi.x, ya, yb);
  }
}

// ---------------------------------------------------------------- the flank
void flank(Builder& b, const FlankSpec& f) {
  const Frame F = flankFrame(f.side);
  const float x = f.x, g = 0.07f;   // (the groove between columns)
  u32 keep = b.seed; b.seed = f.seed * 2654435761u + 17;
  // the backing: the dark under the plates, over the whole flank but its holes (a strip per span between them)
  std::vector<float> cuts = {f.z0, f.z1};
  for (const Hole& h : f.holes) { cuts.push_back(std::clamp(h.a0, f.z0, f.z1)); cuts.push_back(std::clamp(h.a1, f.z0, f.z1)); }
  std::sort(cuts.begin(), cuts.end()); cuts.erase(std::unique(cuts.begin(), cuts.end()), cuts.end());
  auto spansAt = [&](float za, float zb) {   // the y spans of the flank free of holes over za..zb
    std::vector<std::pair<float, float>> S = {{f.y0, f.y1}};
    for (const Hole& h : f.holes) {
      if (h.a1 <= za + 1e-4f || h.a0 >= zb - 1e-4f) continue;
      std::vector<std::pair<float, float>> T;
      for (auto [s0, s1] : S) {
        if (h.y1 <= s0 || h.y0 >= s1) { T.push_back({s0, s1}); continue; }
        if (h.y0 > s0) T.push_back({s0, h.y0});
        if (h.y1 < s1) T.push_back({h.y1, s1});
      }
      S = T;
    }
    return S;
  };
  for (size_t i = 0; i + 1 < cuts.size(); i++) {
    const float za = cuts[i], zb = cuts[i + 1];
    if (zb - za < 1e-4f) continue;
    for (auto [s0, s1] : spansAt(za, zb))
      b.quad(fp(f.side, x, za, s0), fp(f.side, x, zb, s0), fp(f.side, x, zb, s1), fp(f.side, x, za, s1), M_SEAM, F.N);
  }
  for (const Hole& h : f.holes) if (h.a1 > f.z0 && h.a0 < f.z1 && h.y1 > f.y0 && h.y0 < f.y1 && h.a0 >= f.z0 - 1e-3f && h.a1 <= f.z1 + 1e-3f)
    if (h.open) { reveal(b, f.side, x, f.xIn, h.a0, h.a1, h.y0, h.y1, M_DARK); openingFrame(b, f.side, x, h.a0, h.a1, h.y0, h.y1, 0.16f, 0.12f); }
  // the columns: a block wide on whole blocks, each its own kind
  const int zA = (int)std::floor(f.z0 + 1e-3f), zB = (int)std::ceil(f.z1 - 1e-3f);
  for (int zc = zA; zc < zB; zc++) {
    const float c0 = std::max((float)zc, f.z0) + g * 0.5f, c1 = std::min((float)zc + 1, f.z1) - g * 0.5f;
    if (c1 - c0 < 0.3f) continue;
    const float r = b.rnd();
    const Col kind = r < f.lightCols ? C_LIGHT : r < f.lightCols + f.louvreCols ? C_LOUVRE : r < f.lightCols + f.louvreCols + 0.1f ? C_FRAMED
                   : (f.screens && r < f.lightCols + f.louvreCols + 0.17f) ? C_SCREEN : r < 0.75f ? C_SEAMED : C_PLAIN;
    const float proud = 0.06f + 0.05f * (float)((zc & 1) ^ (b.rnd() < 0.3f));
    for (auto [s0, s1] : spansAt(c0, c1)) {
      const float y0 = s0 + (s0 > f.y0 + 1e-3f ? 0.1f : 0.03f), y1 = s1 - (s1 < f.y1 - 1e-3f ? 0.1f : 0.03f);
      const float hgt = y1 - y0;
      if (hgt < 0.3f) continue;
      const int rows = std::max(1, (int)std::lround(hgt));
      const vec3 o = rectOrigin(f.side, x, c0, c1, y0);
      if (!b.detail) { b.plate1(o, F.U, F.V, F.N, c1 - c0, hgt, M_PLATE, proud); continue; }
      // the column cut into plates one to three blocks tall (a tall one laid as its pieces: foot, middles, top), a groove
      // between them, each its own depth; a louvred column's plates each a louvred picture; a light pair on top
      std::vector<int> runs;
      for (int left = rows; left > 0;) {
        const float q = b.rnd();
        int n = q < 0.25f ? 1 : q < 0.8f ? 2 : 3;
        n = std::min(n, left);
        if (left - n == 1 && n > 1 && b.rnd() < 0.5f) n--;   // (no single block left over too often)
        runs.push_back(n); left -= n;
      }
      const float ch = hgt / (float)rows, gap = 0.05f;
      int row = 0;
      for (size_t k = 0; k < runs.size(); k++) {
        const int n = runs[k];
        const bool top = row + n == rows;
        std::vector<int> mats((size_t)n);
        if (kind == C_LOUVRE) for (int& m : mats) m = M_PLATE_C;
        else if (kind == C_LIGHT && top && n >= 2) { for (int& m : mats) m = M_TALL_M; mats[0] = M_LIGHT_F; mats[(size_t)n - 1] = M_LIGHT_T; }
        else if (n == 1) { const float q = b.rnd(); mats[0] = q < 0.3f ? M_PLATE : q < 0.55f ? M_PLATE_B : q < 0.7f ? M_PLATE_D : q < 0.88f ? M_PLATE_E : M_STENCIL; }
        else { for (int& m : mats) m = M_TALL_M; mats[0] = M_TALL_F; mats[(size_t)n - 1] = M_TALL_T; }
        if (kind == C_LIGHT && top && n == 1) mats[0] = M_LIGHT;
        const float ya = row * ch + (k ? gap * 0.5f : 0.f), yb = (row + n) * ch - (top ? 0.f : gap * 0.5f);
        b.plate(o + F.V * ya, F.U, F.V, F.N, c1 - c0, yb - ya, 1, n, mats.data(), n, proud + (b.rnd() < 0.35f ? 0.04f : 0.f));
        row += n;
      }
      const vec3 face = o + F.N * proud;
      if (kind == C_FRAMED && hgt > 1.6f) {   // a rust-framed panel set on the column's middle
        const float fy = y0 + hgt * 0.5f - 0.55f;
        b.plate1(face + F.V * (fy - y0) + F.U * 0.06f, F.U, F.V, F.N, c1 - c0 - 0.12f, 1.1f, M_FRAME, 0.06f, 0.03f, M_RIM_DARK);
      } else if (kind == C_SCREEN && hgt > 1.4f) {   // a small lit screen (a porthole's glow) in a dark bezel
        const float sy = y0 + hgt * 0.55f - 0.3f;
        screen(b, face + F.V * (sy - y0) + F.U * 0.2f, F.U, F.V, F.N, c1 - c0 - 0.4f, 0.55f, b.rnd() < 0.6f ? M_GLOW_SCREEN : M_GLOW_GREEN);
      }
    }
  }
  b.seed = keep;
}

// ---------------------------------------------------------------- the shoulder, the roof, the belly
void shoulder(Builder& b, const ShoulderSpec& s) {
  const float sd = (float)s.side;
  const vec3 a0(s.x * sd, s.yTop, 0), a1(s.xr * sd, s.yRoof, 0);
  const vec3 V = glm::normalize(a1 - a0), N = glm::normalize(vec3(sd * (s.yRoof - s.yTop), s.x - s.xr, 0));
  const vec3 U = s.side < 0 ? AZ : -AZ;
  const float L = glm::length(a1 - a0);
  b.quad(a0 + AZ * s.z0, a0 + AZ * s.z1, a1 + AZ * s.z1, a1 + AZ * s.z0, M_SEAM, N);
  u32 keep = b.seed; b.seed = s.seed * 2246822519u + 3;
  // chunky: plates a block wide, some raised light ones, now and then a raised vent box two blocks long (its louvre in a
  // rust frame) or a small block standing on a plate; a rust rail along the crease at its foot
  const int zA = (int)std::floor(s.z0 + 1e-3f), zB = (int)std::ceil(s.z1 - 1e-3f);
  for (int zc = zA; zc < zB; zc++) {
    const float c0 = std::max((float)zc, s.z0) + 0.035f, c1 = std::min((float)zc + 1, s.z1) - 0.035f;
    if (c1 - c0 < 0.3f) continue;
    const vec3 o = (s.side < 0 ? a0 + AZ * c0 : a0 + AZ * c1) + V * 0.04f;
    const float q = b.rnd();
    const bool two = zc + 1 < zB && std::min((float)zc + 2, s.z1) - 0.035f - c0 > 1.7f;
    if (b.detail && s.hatches && q < 0.24f && two) {   // the vent box over this block and the next
      const float e1 = std::min((float)zc + 2, s.z1) - 0.035f, hu = (e1 - c0) * 0.5f - 0.04f, hv = L * 0.5f - 0.1f, out = 0.24f;
      const vec3 foot = a0 + AZ * ((c0 + e1) * 0.5f) + V * (L * 0.5f);
      b.plate1(s.side < 0 ? a0 + AZ * c0 + V * 0.04f : a0 + AZ * e1 + V * 0.04f, U, V, N, e1 - c0, L - 0.08f, M_PLATE_D, 0.04f);
      b.stud(foot + N * 0.04f, N, U, hu, hv, out, M_MID, 0.05f);
      vent(b, foot + N * (0.04f + out) - U * (hu - 0.06f) - V * (hv - 0.06f), U, V, N, 2 * (hu - 0.06f), 2 * (hv - 0.06f), M_LOUVRE);
      zc++;
      continue;
    }
    const int m = q < 0.42f ? M_LIGHT : q < 0.6f ? M_PLATE : q < 0.72f ? M_PLATE_B : q < 0.84f ? M_PLATE_E : M_PLATE_D;
    b.plate1(o, U, V, N, c1 - c0, L - 0.08f, m, m == M_LIGHT ? 0.12f : 0.05f);
    if (b.detail && m == M_PLATE_D && L > 0.9f) b.stud(o + U * ((c1 - c0) * 0.5f) + V * (L * 0.45f) + N * 0.05f, N, U, 0.22f, 0.2f, 0.16f, M_MID, 0.04f);
  }
  if (b.detail) b.cbox(vec3((s.x + 0.03f) * sd, s.yTop + 0.03f, (s.z0 + s.z1) * 0.5f), AX, AY, AZ, vec3(0.09f, 0.09f, (s.z1 - s.z0) * 0.5f), 0.03f, M_BRONZE, M_RIM_DARK, true);
  b.seed = keep;
}

void roofRun(Builder& b, const RoofSpec& r) {
  b.quad(vec3(-r.xr, r.y, r.z0), vec3(r.xr, r.y, r.z0), vec3(r.xr, r.y, r.z1), vec3(-r.xr, r.y, r.z1), M_SEAM, AY);
  const float hw = std::min(r.segW * 0.5f, r.xr - 0.3f);
  // plates a block square across the flat either side of the spine
  const int zA = (int)std::floor(r.z0 + 1e-3f), zB = (int)std::ceil(r.z1 - 1e-3f);
  for (int zc = zA; zc < zB; zc++) {
    const float c0 = std::max((float)zc, r.z0) + 0.035f, c1 = std::min((float)zc + 1, r.z1) - 0.035f;
    if (c1 - c0 < 0.3f) continue;
    for (float xs : {-1.f, 1.f}) {
      const float xa = hw + 0.04f, xb = r.xr - 0.04f;
      if (xb - xa < 0.25f) continue;
      const vec3 o = xs < 0 ? vec3(-xb, r.y, c1) : vec3(xa, r.y, c1);
      b.plate1(o, AX, -AZ, AY, xb - xa, c1 - c0, (zc & 1) ? M_PLATE : M_PLATE_B, 0.05f);
    }
  }
  // the segmented spine: blocky slabs in a row down the middle, each its own height (stepping), plated over the top and
  // down the sides, rust-trimmed along the top's edges, louvres on the tall ones' ends, a vent box on some
  u32 keep = b.seed; b.seed = r.seed * 2654435761u + 91;
  float z = r.z0 + 0.1f;
  const size_t n = std::max<size_t>(1, r.steps.size());
  const float L = (r.z1 - r.z0 - 0.2f) / (float)n;
  for (size_t i = 0; i < n; i++) {
    const float hgt = r.steps.empty() ? 0.3f : r.steps[i], za = z + 0.08f, zb = z + L - 0.08f, len = zb - za;
    z += L;
    if (hgt <= 0.02f || len < 0.5f) continue;
    const float yt = r.y + hgt;
    b.cbox(vec3(0, r.y + hgt * 0.5f, (za + zb) * 0.5f), AX, AY, AZ, vec3(hw, hgt * 0.5f, len * 0.5f), std::min(0.1f, hgt * 0.3f), M_MID, M_MID_B, true);
    {   // its top: plates a block square (a light one here and there)
      const int cols = std::max(1, (int)std::lround(2 * hw - 0.3f)), rows = std::max(1, (int)std::lround(len - 0.2f));
      std::vector<int> mats;
      for (int k = 0; k < cols * rows; k++) { const float q = b.rnd(); mats.push_back(q < 0.22f ? M_LIGHT : q < 0.45f ? M_PLATE_B : q < 0.58f ? M_PLATE_D : q < 0.66f ? M_STENCIL : M_PLATE); }
      b.plate(vec3(-(hw - 0.15f), yt, zb - 0.1f), AX, -AZ, AY, 2 * hw - 0.3f, len - 0.2f, cols, rows, mats.data(), (int)mats.size(), 0.05f);
    }
    if (!b.detail) continue;
    for (float s : {-1.f, 1.f}) {   // its sides: a row of plates, a rust trim along the top's edge
      if (hgt > 0.32f) {
        const int cols = std::max(1, (int)std::lround(len - 0.1f));
        std::vector<int> mats; for (int k = 0; k < cols; k++) mats.push_back((k + (int)i) % 3 == 1 ? M_PLATE_E : M_PLATE_B);
        b.plate(s < 0 ? vec3(-hw, r.y + 0.06f, za + 0.05f) : vec3(hw, r.y + 0.06f, zb - 0.05f), s < 0 ? AZ : -AZ, AY, AX * s, len - 0.1f, hgt - 0.16f, cols, 1, mats.data(), (int)mats.size(), 0.04f);
      }
      b.cbox(vec3((hw - 0.05f) * s, yt + 0.02f, (za + zb) * 0.5f), AX, AY, AZ, vec3(0.07f, 0.06f, len * 0.5f - 0.04f), 0.02f, M_BRONZE, M_RIM_DARK, true);
    }
    if (hgt > 0.4f) for (float e : {-1.f, 1.f}) {   // louvres on its ends
      const float ze = e < 0 ? za : zb, w = std::min(2.4f, 2 * hw - 0.8f);
      vent(b, vec3(e < 0 ? w * 0.5f : -w * 0.5f, r.y + 0.08f, ze), e < 0 ? -AX : AX, AY, AZ * e, w, hgt - 0.16f, M_LOUVRE);
    }
    if (b.rnd() < 0.5f && len > 1.8f) {   // a raised vent box on its top, to one side
      const float sx = b.rnd() < 0.5f ? -1.f : 1.f, bw = std::min(1.3f, hw - 0.5f), bl = std::min(1.6f, len - 0.6f);
      const vec3 foot(sx * (hw - 0.3f - bw * 0.5f), yt + 0.05f, (za + zb) * 0.5f);
      b.stud(foot, AY, AX, bw * 0.5f, bl * 0.5f, 0.22f, M_MID, 0.05f);
      vent(b, foot + AY * 0.22f + vec3(-bw * 0.5f + 0.06f, 0, bl * 0.5f - 0.06f), AX, -AZ, AY, bw - 0.12f, bl - 0.12f, M_LOUVRE);
    }
  }
  b.seed = keep;
}

void belly(Builder& b, const BellySpec& s) {
  b.quad(vec3(-s.xb, s.y, s.z0), vec3(s.xb, s.y, s.z0), vec3(s.xb, s.y, s.z1), vec3(-s.xb, s.y, s.z1), M_DARK, -AY);
  for (float sd : {-1.f, 1.f}) {   // the chines up to the flanks' foot
    const vec3 a(s.xb * sd, s.y, 0), c(s.x * sd, s.yFoot, 0);
    b.quad(a + AZ * s.z0, a + AZ * s.z1, c + AZ * s.z1, c + AZ * s.z0, M_MID_B, vec3(sd, -1, 0), 0.9f);
  }
  if (!b.detail) return;
  const int zA = (int)std::floor(s.z0 + 1e-3f), zB = (int)std::ceil(s.z1 - 1e-3f);
  for (int zc = zA; zc < zB; zc += 2) {
    const float c0 = std::max((float)zc, s.z0) + 0.05f, c1 = std::min((float)zc + 2, s.z1) - 0.05f;
    if (c1 - c0 < 0.4f) continue;
    const int mats[2] = {M_PLATE, M_PLATE_B};
    b.plate(vec3(-s.xb + 0.1f, s.y, c0), AX, AZ, -AY, 2 * s.xb - 0.2f, c1 - c0, std::max(1, (int)std::lround(2 * s.xb - 0.2f)), std::max(1, (int)std::lround(c1 - c0)), mats, 2, 0.04f);
  }
}

// ---------------------------------------------------------------- the canopy
void canopy(Builder& b, const CanopySpec& c) {
  const auto& R = bay::rings();
  auto bayPt = [&](const bay::Ring& r, int i, float dz = 0) { return vec3(r.p[i].x, r.y, c.zBay + r.p[i].y + dz); };
  const float W = c.xSide, T = c.yRoof, zF = c.zFront - 0.15f, PIL = bay::HALF - 0.03f, X = c.xIn, G = c.gy1;
  const float FR = 0.06f;   // (the frames' half width: thin)
  const bool glassTop = G >= c.edge - 0.01f;                         // (the glass up through the roof's edge: the glass box)
  const float shTop = T - (W - (X - 0.2f)), Y0 = c.gy0;             // (else a plated header up to the shoulder's foot)
  // ---- the slim underside: the dash panel from the glass's sill ring down to the deck's edge, a thin dark band round
  // the deck down to the keel (its plan just round the bay's deck cells), a light strip under the sill, a light rail
  {
    std::vector<vec3> Sl, P0, Q0, Rb;
    for (int i = 0; i < bay::N; i++) Sl.push_back(bayPt(R[0], i, -0.04f) + AX * (i == 0 ? -0.03f : i == bay::N - 1 ? 0.03f : 0.f));
    const float NW = (c.glassNose ? bay::HALF_OUT : bay::HALF) + 0.07f, NZ = c.zBay - 0.57f, NC = 0.12f;   // (just round the deck's cells under the bay)
    const std::vector<vec2> plan = {{-NW, zF}, {-NW, NZ + NC}, {-NW + NC, NZ}, {NW - NC, NZ}, {NW, NZ + NC}, {NW, zF}};
    for (const vec2& p : plan) { P0.push_back(vec3(p.x, 0.f, p.y)); Q0.push_back(vec3(p.x, c.yKeel + 0.06f, p.y)); Rb.push_back(vec3(p.x * 0.97f, c.yKeel, p.y + (p.y < zF - 0.01f ? 0.06f : 0.f))); }
    const vec3 nc(0, -0.5f, c.zBay + 1.5f);
    b.bands(Sl, P0, M_MID_B, nc, false);
    b.bands(P0, Q0, M_DARK, nc, false, 0.95f);
    b.bands(Q0, Rb, M_RIM_DARK, nc + AY * 1.5f, false);
    b.quad(Rb[0], Rb[1], Rb[4], Rb[5], M_DARK, -AY); b.quad(Rb[1], Rb[2], Rb[3], Rb[4], M_DARK, -AY);
    if (b.detail) {
      for (int i = 1; i + 2 < bay::N; i++) {   // the light strip under the sill
        const vec3 a0 = glm::mix(Sl[i], P0[i], 0.12f), a1 = glm::mix(Sl[i + 1], P0[i + 1], 0.12f), c0 = glm::mix(Sl[i], P0[i], 0.2f), c1 = glm::mix(Sl[i + 1], P0[i + 1], 0.2f);
        vec3 n = glm::normalize(glm::cross(a1 - a0, c0 - a0)); if (glm::dot(n, (a0 + c1) * 0.5f - nc) < 0) n = -n;
        b.quad(a0 + n * 0.012f, a1 + n * 0.012f, c1 + n * 0.012f, c0 + n * 0.012f, c.chinGlow, n);
      }
      for (int i = 0; i + 1 < (int)plan.size(); i++) {   // a light rail along the deck's edge, at the band's top; the band plated
        const vec3 a = P0[(size_t)i] - AY * 0.02f, d = P0[(size_t)i + 1] - AY * 0.02f;
        vec3 n = glm::cross(d - a, AY); if (glm::dot(n, (a + d) * 0.5f - nc) < 0) n = -n;
        n = glm::normalize(n);
        b.quad(a + n * 0.03f, d + n * 0.03f, d + n * 0.03f - AY * 0.1f, a + n * 0.03f - AY * 0.1f, M_RIM_LIGHT, n, 1.05f);
        const float len = glm::length(d - a);
        if (len < 0.6f) continue;
        vec3 U = (d - a) / len, o = a;
        if (glm::dot(glm::cross(U, AY), n) < 0) { U = -U; o = d; }
        const int cols = std::max(1, (int)std::lround(len - 0.1f));
        std::vector<int> mats; for (int k = 0; k < cols; k++) mats.push_back((k + i) % 3 == 1 ? M_PLATE_D : M_PLATE);
        b.plate(vec3(o.x, c.yKeel + 0.12f, o.z) + U * 0.05f, U, AY, n, len - 0.1f, -0.16f - (c.yKeel + 0.12f), cols, 1, mats.data(), (int)mats.size(), 0.04f);
      }
    }
    for (int s : {1, -1}) {   // the band's step round to the box's sides, at its front
      if (c.glassNose) break;   // (a glass nose the tube's whole width: its cheeks run back to the walls, nothing to close)
      const float f = (float)s;
      b.quad(vec3(NW * f, 0, zF), vec3(NW * f, c.yKeel + 0.06f, zF), vec3(W * f, c.yKeel + 0.06f, zF), vec3(W * f, 0, zF), M_DARK, -AZ, 0.95f);
      b.quad(vec3(NW * f, c.yKeel + 0.06f, zF), vec3(NW * 0.97f * f, c.yKeel, zF), vec3((W - 0.05f) * f, c.yKeel, zF), vec3(W * f, c.yKeel + 0.06f, zF), M_DARK, -AZ);
      // the pillar's inner face where the bay meets the box's corner glass: from the box's front back to the bay's glass
      const float xi = PIL * f;
      auto pz = [&](float z, float y) { return vec3(xi, y, z); };
      const float zs = c.zBay + bay::ringZ(R[0], PIL), zj = c.zBay + bay::ringZ(R[1], PIL);
      b.quad(pz(zF, 0), pz(zs, 0), pz(zs, R[0].y), pz(zF, R[0].y), M_DARK, -AX * f);
      b.quad(pz(zF, R[0].y), pz(zs, R[0].y), pz(zj, R[1].y), pz(zF, R[1].y), M_DARK, -AX * f);
      b.quad(vec3(xi, 0, zF), vec3((PIL + 0.12f) * f, 0, zF), vec3((PIL + 0.12f) * f, R[1].y, zF), vec3(xi, R[1].y, zF), c.frame, -AZ);
      // the box's front beside the bay where its side's front column isn't glass: below the glass, above it to the
      // roof's edge (its top following the shoulder), or all of it
      const bool frontSolid = c.gz0 > zF + 0.5f;
      auto front = [&](float ya, float yb) {
        if (yb - ya < 0.02f) return;
        if (yb < shTop + 1e-3f) { b.quad(vec3(PIL * f, ya, zF), vec3(W * f, ya, zF), vec3(W * f, yb, zF), vec3(PIL * f, yb, zF), M_DARK, -AZ); return; }
        b.poly({vec3(PIL * f, ya, zF), vec3(W * f, ya, zF), vec3(W * f, shTop, zF), vec3((X - 0.2f) * f, T, zF), vec3(PIL * f, T, zF)}, M_DARK, -AZ);
      };
      if (frontSolid) front(0.f, T);
      else { front(0.f, c.gy0); if (!glassTop) front(G, T); }
    }
  }
  // ---- the brow over the bay's glass, the roof's solid middle back to its panes (open over them: a reveal down to the
  // glass); the rest of the top glass (the panes and the side glass's top row)
  const float zRoofFront = c.zBay + bay::ROOF_BACK - 0.6f;
  {
    std::vector<vec3> lo, hi;
    const float PB = c.glassNose ? bay::HALF_OUT - 0.03f : PIL;
    lo.push_back(vec3(-PB, R[2].y, bayPt(R[2], 0).z - 0.03f)); hi.push_back(vec3(-PB, T, zRoofFront));
    for (int i = 0; i < bay::N; i++) { const vec3 g = bayPt(R[2], i, -0.03f); lo.push_back(g); hi.push_back(vec3(g.x, T, std::min(g.z - 0.2f, zRoofFront))); }
    lo.push_back(vec3(PB, R[2].y, bayPt(R[2], bay::N - 1).z - 0.03f)); hi.push_back(vec3(PB, T, zRoofFront));
    if (c.glassNose) {   // (the bay glazed over its top: only a thin light brow along its top ring)
      for (size_t i = 0; i < lo.size(); i++) hi[i] = vec3(lo[i].x, T, lo[i].z - 0.04f);
      for (size_t i = 0; i + 1 < lo.size(); i++) b.quad(lo[i], lo[i + 1], hi[i + 1], hi[i], c.frame, vec3(0, -0.3f, -1.f));
      for (size_t i = 0; i + 1 < hi.size(); i++) b.quad(hi[i], hi[i + 1], hi[i + 1] + AZ * 0.12f, hi[i] + AZ * 0.12f, c.frame, AY);
    } else
    for (size_t i = 0; i + 1 < lo.size(); i++) b.quad(lo[i], lo[i + 1], hi[i + 1], hi[i], M_MID_B, vec3(0, -0.3f, -1.f));   // (it overhangs the glass)
    const bool panes = c.rx > 0.f;
    const float zr0 = panes ? c.rz0 : c.z1, rx = std::min(c.rx, PIL);
    if (!c.glassNose) for (size_t i = 0; i + 1 < hi.size(); i++) b.quad(hi[i], hi[i + 1], vec3(hi[i + 1].x, T, zr0), vec3(hi[i].x, T, zr0), M_MID, AY);
    if (glassTop) { if (!c.glassNose) for (int s : {1, -1}) b.quad(vec3(PIL * s, T, zF), vec3(PIL * s, T, zr0), vec3(PIL * s, G, zr0), vec3(PIL * s, G, zF), M_DARK, AX * (float)s); }   // (the solid middle's edge over the side glass's top row)
    else for (int s : {1, -1}) {   // the strip out to the shoulder, the shoulder down to the header
      const float f = (float)s;
      b.quad(vec3(PIL * f, T, zF), vec3((X - 0.2f) * f, T, zF), vec3((X - 0.2f) * f, T, c.z1), vec3(PIL * f, T, c.z1), M_MID, AY);
      b.quad(vec3(W * f, shTop, zF), vec3(W * f, shTop, c.z1), vec3((X - 0.2f) * f, T, c.z1), vec3((X - 0.2f) * f, T, zF), M_RIM_LIGHT, glm::normalize(vec3(f, 1, 0)));
    }
    if (!panes && b.detail) {   // a plated roof: plates a block square over its middle
      const float za = zRoofFront + 0.1f, zb = c.z1 - 0.05f, w = 2 * PIL - 0.2f;
      const int cols = std::max(1, (int)std::lround(w)), rows = std::max(1, (int)std::lround(zb - za));
      std::vector<int> mats; for (int k = 0; k < cols * rows; k++) mats.push_back(k % 4 == 1 ? M_PLATE_B : k % 7 == 3 ? M_LIGHT : k % 3 == 2 ? M_PLATE_D : M_PLATE);
      b.plate(vec3(-PIL + 0.1f, T, zb), AX, -AZ, AY, w, zb - za, cols, rows, mats.data(), (int)mats.size(), 0.05f);
    }
    if (panes) {
      if (rx < PIL - 0.01f) for (int s : {1, -1}) b.quad(vec3(rx * s, T, c.rz0), vec3(PIL * s, T, c.rz0), vec3(PIL * s, T, c.rz1), vec3(rx * s, T, c.rz1), M_DARK, AY);
      if (c.rz1 < c.z1 - 0.01f) b.quad(vec3(-PIL, T, c.rz1), vec3(PIL, T, c.rz1), vec3(PIL, T, c.z1), vec3(-PIL, T, c.z1), M_DARK, AY);
      const float yg = c.yGlass;
      b.quad(vec3(-rx, T, c.rz0), vec3(rx, T, c.rz0), vec3(rx, yg, c.rz0), vec3(-rx, yg, c.rz0), M_DARK, AZ);   // (the reveal's front, facing back over the panes)
      if (c.rz1 < c.z1 - 0.01f) b.quad(vec3(-rx, T, c.rz1), vec3(rx, T, c.rz1), vec3(rx, yg, c.rz1), vec3(-rx, yg, c.rz1), M_DARK, -AZ);
    }
  }
  // ---- the sides: the base band (plates a block long from the foot up to the deck), the glass from the deck up to the
  // top in thin dark frames; the cells left solid in it closed by a framed panel
  for (int s : {1, -1}) {
    const float f = (float)s;
    const vec3 N = AX * f;
    FlankSpec lo; lo.side = s; lo.x = W; lo.xIn = X; lo.z0 = zF; lo.z1 = c.z1; lo.y0 = c.yFoot; lo.y1 = Y0; lo.seed = 41 + s; lo.lightCols = 0.f; lo.louvreCols = 0.f; lo.screens = false;
    // (a band of glass well inside a thick side: one plated side round it, the band a window in it, its reveal in to
    // the glass and a rust frame round it, mullions on the cells' joints)
    const bool recessed = !glassTop && W - X > 0.15f;
    if (recessed) {
      FlankSpec sd = lo; sd.y1 = shTop; sd.holes = {{c.gz0, c.gz1, Y0, G, true}};
      flank(b, sd);
      if (b.detail) for (float z = c.gz0 + std::max(1.f, std::round(c.ribs)); z < c.gz1 - 0.5f; z += std::max(1.f, std::round(c.ribs)))
        b.cbox(vec3((X + 0.05f) * f, (Y0 + G) * 0.5f, z), AZ, AY, N, vec3(FR, (G - Y0) * 0.5f, 0.06f), 0.015f, c.frame, c.frame, false);
    }
    if (recessed) {
      for (const vec2& sc : c.solid) b.plate1(s < 0 ? vec3(X * f, sc.y + 0.04f, sc.x + 0.04f) : vec3(X * f, sc.y + 0.04f, sc.x + 0.96f), s < 0 ? AZ : -AZ, AY, N, 0.92f, 0.92f, M_FRAME, 0.07f, 0.03f, M_RIM_DARK);
      continue;
    }
    flank(b, lo);
    if (!glassTop && shTop > G + 0.05f) { FlankSpec hd = lo; hd.y0 = G; hd.y1 = shTop; hd.seed = 43 + s; flank(b, hd); }
    auto end = [&](float za, float zb) {   // (beyond the glass along the side: a sliver one dark strip, longer plates)
      if (zb - za < 0.05f) return;
      if (zb - za < 0.6f) { b.quad(vec3(W * f, Y0, s < 0 ? za : zb), vec3(W * f, Y0, s < 0 ? zb : za), vec3(W * f, G, s < 0 ? zb : za), vec3(W * f, G, s < 0 ? za : zb), M_DARK, N); return; }
      FlankSpec e = lo; e.z0 = za; e.z1 = zb; e.y0 = Y0; e.y1 = G; flank(b, e);
    };
    end(zF, c.gz0); end(c.gz1, c.z1);
    for (const vec2& sc : c.solid) {
      b.quad(vec3(X * f, sc.y, s < 0 ? sc.x : sc.x + 1.f), vec3(X * f, sc.y, s < 0 ? sc.x + 1.f : sc.x), vec3(X * f, sc.y + 1.f, s < 0 ? sc.x + 1.f : sc.x), vec3(X * f, sc.y + 1.f, s < 0 ? sc.x : sc.x + 1.f), M_SEAM, N);
      b.plate1(s < 0 ? vec3(X * f, sc.y + 0.04f, sc.x + 0.04f) : vec3(X * f, sc.y + 0.04f, sc.x + 0.96f), s < 0 ? AZ : -AZ, AY, N, 0.92f, 0.92f, M_FRAME, 0.07f, 0.03f, M_RIM_DARK);
    }
    // the frames: posts up the glass (its ends and every few blocks: the panes), a sill rail and a top rail, the top
    // rail turning in over the top row (the roof's edge), the box's front corner (the full model's)
    if (!b.detail) continue;
    const float px = X + 0.05f;
    const float step = std::max(1.f, std::round(c.ribs));   // (on the cells' joints: never across a pane's middle)
    std::vector<float> posts;
    for (float z = c.gz0; z < c.gz1 - 0.5f; z += step) posts.push_back(z);
    posts.push_back(c.gz1);
    const float gh = (G - Y0) * 0.5f, gm = (G + Y0) * 0.5f, zr = c.gz0 > zF + 0.5f ? c.gz0 : zF;   // (the rails from the box's front, or the glass's)
    for (float z : posts) {
      b.cbox(vec3(px * f, gm, z), AZ, AY, N, vec3(FR, gh + FR, 0.06f), 0.015f, c.frame, c.frame, false);
      if (glassTop && (c.glassNose || z > zRoofFront)) b.cbox(vec3((X - 0.5f) * f, G + 0.05f, z), AX, AY, AZ, vec3(0.5f, 0.05f, FR), 0.015f, c.frame, c.frame, true);   // (over the top row to the roof's middle)
    }
    for (float y : {Y0, G}) b.cbox(vec3(px * f, y, (zr + c.gz1) * 0.5f), AZ, AY, N, vec3((c.gz1 - zr) * 0.5f, FR, 0.06f), 0.015f, c.frame, c.frame, false);
    if (!glassTop) continue;
    b.cbox(vec3(PIL * f, G + 0.05f, (zF + c.z1) * 0.5f), AX, AY, AZ, vec3(FR, 0.05f, (c.z1 - zF) * 0.5f), 0.015f, c.frame, c.frame, true);   // (the top row's inner edge)
    b.cbox(vec3((X - 0.5f) * f, G + 0.05f, zF + 0.06f), AX, AY, AZ, vec3(0.5f + FR, 0.05f, 0.06f), 0.015f, c.frame, c.frame, true);           // (the top row's front)
    b.cbox(vec3((X + 0.02f) * f, gm, zF + 0.04f), AX, AY, -AZ, vec3(0.08f, gh + FR, 0.05f), 0.015f, c.frame, c.frame, false);   // the front corner post
  }
  // ---- the roof's frame: ribs across the panes (on the side posts' lines), spine bars along
  if (c.rx > 0.f && b.detail) {
    const float rx = std::min(c.rx, PIL);
    const float step = std::max(1.f, std::round(c.ribs));
    std::vector<float> ribs;
    for (float z = c.rz0; z < c.rz1 - 0.5f; z += step) ribs.push_back(z);
    ribs.push_back(c.rz1);
    for (float z : ribs) b.cbox(vec3(0, c.yGlass + 0.05f, z), AX, AY, AZ, vec3(rx, 0.05f, FR), 0.015f, c.frame, c.frame, true);
    if (c.spines > 0.f && c.spines < rx - 0.2f) for (float xs : {-c.spines, c.spines})
      b.cbox(vec3(xs, c.yGlass + 0.05f, (c.rz0 + c.rz1) * 0.5f), AX, AY, AZ, vec3(FR, 0.05f, (c.rz1 - c.rz0) * 0.5f), 0.015f, c.frame, c.frame, true);
  }
}

// ---------------------------------------------------------------- the doorway
namespace {
std::vector<vec2> octagon(float a0, float a1, float y0, float y1, float ct, float cf) {   // (z, y), counter-clockwise seen from port
  return {{a1, y1 - ct}, {a1 - ct, y1}, {a0 + ct, y1}, {a0, y1 - ct}, {a0, y0 + cf}, {a0 + cf, y0}, {a1 - cf, y0}, {a1, y0 + cf}};
}
std::vector<vec2> grow(const DoorSpec& d, float g) {
  const float k = 2.f - std::sqrt(2.f), gf = d.thickFoot >= 0.f && d.thick > 0.f ? g * d.thickFoot / d.thick : g;   // (under the sill: its own width)
  return octagon(d.a0 - g, d.a1 + g, -gf, d.y1 + g, d.cutTop + g * k, d.cutFoot + gf * k);
}
}
void doorway(Builder& b, const DoorSpec& d) {
  const float s = (float)d.side;
  auto P3 = [&](const std::vector<vec2>& v, float x) { std::vector<vec3> o; for (const vec2& p : v) o.push_back(vec3(x * s, p.y, p.x)); return o; };
  const float xf = d.x + d.proud, xb = d.x;   // the frame's face, its back on the flank
  const vec3 out = AX * s;
  const vec2 mid2((d.a0 + d.a1) * 0.5f, d.y1 * 0.5f);
  const std::vector<vec2> Oin = grow(d, 0.f), Ob = grow(d, 0.12f), Of = grow(d, d.thick - 0.16f), Oout = grow(d, d.thick);
  // a ring of bands between two octagons, each facing radially (rs: +1 out from the aperture's middle, -1 in to it) and
  // along `out` (os)
  auto ring = [&](const std::vector<vec2>& A, float xa, const std::vector<vec2>& B, float xc, int mat, float rs, float os, float k) {
    const auto PA = P3(A, xa), PB = P3(B, xc);
    for (size_t i = 0; i < 8; i++) {
      const size_t j = (i + 1) % 8;
      const vec2 m = (A[i] + A[j] + B[i] + B[j]) * 0.25f;
      const vec2 r = glm::normalize(m - mid2);
      b.quad(PA[i], PA[j], PB[j], PB[i], mat, vec3(0, r.y, r.x) * rs + out * os, k);
    }
  };
  // the reveal: the aperture's edge from the room's wall out to the inner bevel (facing in to the opening); its foot the
  // threshold, a tread
  {
    const auto A = P3(Oin, d.xIn), B = P3(Oin, xf - 0.12f);
    for (size_t i = 0; i < 8; i++) {
      const size_t j = (i + 1) % 8;
      const vec2 m = (Oin[i] + Oin[j]) * 0.5f, r = glm::normalize(m - mid2);
      b.quad(A[i], A[j], B[j], B[i], i == 5 ? M_TREAD : M_DARK, -vec3(0, r.y, r.x));
    }
  }
  // the room's cells the octagon cuts across at its top corners (walls, half in the aperture): closed by a plate just
  // outside the wall's face, a recess in the opening's corners
  for (float sz : {-1.f, 1.f}) {
    const float ze = sz < 0 ? d.a0 : d.a1, zi = ze - sz * d.cutTop, xc = (d.xIn + 0.02f) * s;
    b.tri(vec3(xc, d.y1 - d.cutTop, ze), vec3(xc, d.y1 - d.cutTop, zi), vec3(xc, d.y1, zi), M_DARK, out);
  }
  ring(Oin, xf - 0.12f, Ob, xf, M_RIM_LIGHT, -1.f, 1.f, 1.05f);   // the inner bevel
  ring(Ob, xf, Of, xf, M_MID, 0.f, 1.f, 1.02f);                    // the face
  ring(Of, xf, Oout, xf - 0.14f, M_RIM_MID, 1.f, 1.f, 1.04f);      // the outer bevel
  ring(Oout, xf - 0.14f, Oout, xb - 0.4f, M_DARK, 1.f, 0.f, 0.95f); // its outer side, back in to the hull
  // the flank round the frame (the flank leaves z a0-thick..a1+thick bare over its height yF0..yF1), out to the frame
  {
    const float r0 = d.a0 - d.thick, r1 = d.a1 + d.thick;
    const std::vector<vec2> rect = {{r1, d.yF1}, {r1, d.yF1}, {r0, d.yF1}, {r0, d.yF1}, {r0, d.yF0}, {r0, d.yF0}, {r1, d.yF0}, {r1, d.yF0}};
    std::vector<vec2> oc = Oout; for (vec2& p : oc) p.y = std::clamp(p.y, d.yF0, d.yF1);
    const auto PA = P3(rect, xb), PB = P3(oc, xb);
    for (size_t i = 0; i < 8; i++) { const size_t j = (i + 1) % 8; b.quad(PA[i], PA[j], PB[j], PB[i], M_SEAM, out); }
  }
  if (!b.detail) return;
  // plates on the face's straight runs (a cell a block, the bevel's light catching their tops), light at the top corners
  for (size_t i = 0; i < 8; i++) {
    const size_t j = (i + 1) % 8;
    const vec2 a = (Ob[i] + Of[i]) * 0.5f, c2 = (Ob[j] + Of[j]) * 0.5f;
    const float L = glm::length(c2 - a);
    if (L < 0.6f) continue;
    const int n = std::max(1, (int)std::lround(L));
    const vec2 dir = (c2 - a) / L, nrm = glm::normalize(Of[i] - Ob[i]);
    const float wdt = glm::length(Of[i] - Ob[i]) * 0.7f;
    for (int k = 0; k < n; k++) {
      const vec2 p0 = a + dir * (L * k / n + 0.06f), p1 = a + dir * (L * (k + 1) / n - 0.06f);
      const vec2 q0 = p0 - nrm * wdt * 0.5f, q1 = p1 - nrm * wdt * 0.5f, r0 = p0 + nrm * wdt * 0.5f, r1 = p1 + nrm * wdt * 0.5f;
      const float x2 = (xf + 0.05f) * s;
      const vec3 A(x2, q0.y, q0.x), B(x2, q1.y, q1.x), C(x2, r1.y, r1.x), D(x2, r0.y, r0.x);
      const int m = (i == 1 || i == 3) ? M_LIGHT : (i == 2 ? M_PLATE_B : M_PLATE);
      // the cell's corners counter-clockwise seen from outside, its picture's top toward the frame's outer edge
      if (glm::dot(glm::cross(B - A, D - A), out) > 0) b.cell(D, C, B, A, m); else b.cell(C, D, A, B, m);
      b.quad(A, B, B - out * 0.05f, A - out * 0.05f, M_RIM_MID, vec3(0, -nrm.y, -nrm.x), 0.9f);
      b.quad(D, C, C - out * 0.05f, D - out * 0.05f, M_RIM_MID, vec3(0, nrm.y, nrm.x), 1.05f);
    }
  }
  // the warm lit lip down both sides of the reveal by the bevel; the ramp's slot under the threshold; a lamp over the top
  for (float z : {d.a0 + 0.015f, d.a1 - 0.015f}) {
    const float xx = (xf - 0.22f) * s;
    const vec3 n = AZ * (z < mid2.x ? 1.f : -1.f);
    b.quad(vec3(xx, d.cutFoot + 0.1f, z), vec3(xx, d.y1 - d.cutTop - 0.05f, z), vec3(xx + 0.09f * s, d.y1 - d.cutTop - 0.05f, z), vec3(xx + 0.09f * s, d.cutFoot + 0.1f, z), M_GLOW_AMBER, n);
  }
  {   // (the slot in the frame's foot, or under it when the foot is too thin to hold it)
    const float xs = (xf + 0.006f) * s, tf = d.thickFoot >= 0.f ? d.thickFoot : d.thick, s0 = tf > 0.6f ? -0.53f : -tf + 0.05f, s1 = tf > 0.6f ? -0.11f : -0.05f;
    if (s1 - s0 > 0.06f) b.quad(vec3(xs, s0, d.a0 - 0.25f), vec3(xs, s0, d.a1 + 0.25f), vec3(xs, s1, d.a1 + 0.25f), vec3(xs, s1, d.a0 - 0.25f), M_SEAM, out);
  }
  b.stud(vec3(xf * s, d.y1 + d.thick * 0.55f, mid2.x), out, AZ, 0.55f, 0.06f, 0.07f, M_GLOW_AMBER, 0.02f);
}

// ---------------------------------------------------------------- the ramp
void ramp(Builder& b, const RampSpec& r) {
  // (its planes take the builder's part: the caller sets its moving part)
  const float s = (float)r.side;
  const bool aimed = glm::length(r.out) > 0.5f;   // (a stern ramp: out along its own way, across it the other level axis)
  const vec3 O = aimed ? glm::normalize(r.out) : vec3(s, 0, 0), AC = aimed ? glm::normalize(glm::cross(vec3(0, 1, 0), O)) : AZ;
  const vec3 dn = O * std::cos(r.angle) - vec3(0, 1, 0) * std::sin(r.angle), up = O * std::sin(r.angle) + vec3(0, 1, 0) * std::cos(r.angle);
  auto P = [&](float along, float z, float o) { return r.hinge + dn * along + AC * z + up * o; };
  const float hw = r.w * 0.5f, rw = 0.26f, L = r.L;
  // the tread: slats across between the rails (the picture's slats run across, its down along the ramp)
  b.vHint = dn;
  b.quad(P(0, -hw + rw, 0), P(0, hw - rw, 0), P(L, hw - rw, 0), P(L, -hw + rw, 0), M_TREAD, up);
  b.vHint = vec3(0);
  // the rails: raised bars down each side, light, bevelled; the underside and the ends dark
  for (float sg : {-1.f, 1.f}) {
    const float z0 = sg * (hw - rw), z1 = sg * hw;
    const float zi = std::min(z0, z1), zo = std::max(z0, z1);
    b.quad(P(0, zi, r.rail), P(0, zo, r.rail), P(L, zo, r.rail), P(L, zi, r.rail), M_RIM_LIGHT, up, 1.05f);
    b.quad(P(0, z0, 0), P(0, z0, r.rail), P(L, z0, r.rail), P(L, z0, 0), M_RIM_LIGHT, -AC * sg, 0.9f);
    b.quad(P(0, z1, -r.thick), P(0, z1, r.rail), P(L, z1, r.rail), P(L, z1, -r.thick), M_MID, AC * sg);
    b.quad(P(L, zi, -r.thick), P(L, zo, -r.thick), P(L, zo, r.rail), P(L, zi, r.rail), M_MID, dn);
    b.quad(P(0, zi, -r.thick), P(0, zo, -r.thick), P(0, zo, r.rail), P(0, zi, r.rail), M_DARK, -dn);
    if (b.detail) for (float a : {0.25f, L - 0.35f}) b.stud(P(a, (z0 + z1) * 0.5f, r.rail), up, dn, 0.06f, 0.06f, 0.02f, M_GLOW_AMBER);   // (the amber corner markers)
  }
  b.quad(P(0, -hw, -r.thick), P(0, hw, -r.thick), P(L, hw, -r.thick), P(L, -hw, -r.thick), M_DARK, -up);
  b.quad(P(L, -hw + rw, -r.thick), P(L, hw - rw, -r.thick), P(L, hw - rw, 0), P(L, -hw + rw, 0), M_MID, dn);
  b.quad(P(0, -hw + rw, -r.thick), P(0, hw - rw, -r.thick), P(0, hw - rw, 0), P(0, -hw + rw, 0), M_DARK, -dn);
  if (b.detail) {   // a lip across its foot, and two cross ribs underneath
    b.quad(P(L - 0.22f, -hw + rw, 0.03f), P(L - 0.22f, hw - rw, 0.03f), P(L, hw - rw, 0.03f), P(L, -hw + rw, 0.03f), M_RIM_LIGHT, up, 1.05f);
    for (float a : {L * 0.33f, L * 0.7f}) b.quad(P(a - 0.1f, -hw + 0.2f, -r.thick - 0.08f), P(a + 0.1f, -hw + 0.2f, -r.thick - 0.08f), P(a + 0.1f, hw - 0.2f, -r.thick - 0.08f), P(a - 0.1f, hw - 0.2f, -r.thick - 0.08f), M_DARK, -up);
  }
}

// ---------------------------------------------------------------- the engine section
void cowl(Builder& b, const CowlSpec& c) {
  const float hw = c.hw, ch = 0.35f;
  // the side profile (z, y): its foot forward (z0, yBase), the underside back to (zUnder, yUnder), the back raked up and
  // aft to the top's end (z1, yTop), the top raked down and forward to the front (z0, yFront); the top's long edges
  // chamfered `ch` down to the sides
  const float topAt0 = c.yFront, slope = (c.yTop - c.yFront) / (c.z1 - c.z0);
  auto backZ = [&](float y) { return c.zUnder + (c.z1 - c.zUnder) * (y - c.yUnder) / (c.yTop - c.yUnder); };
  const float zb = backZ(c.yTop - ch), ytl = topAt0 - ch + slope * (zb - c.z0);   // (the sides' back top corner)
  for (float s : {-1.f, 1.f}) {
    const float x = hw * s;
    b.poly({vec3(x, c.yBase, c.z0), vec3(x, c.yUnder, c.zUnder), vec3(x, ytl, zb), vec3(x, c.yFront - ch, c.z0)}, M_DARK, AX * s);
  }
  const float xi = hw - ch;
  // the underside, the front, the back (each closing the chamfered corners), the top and its chamfers
  b.quad(vec3(-hw, c.yBase, c.z0), vec3(hw, c.yBase, c.z0), vec3(hw, c.yUnder, c.zUnder), vec3(-hw, c.yUnder, c.zUnder), M_DARK, -AY, 0.8f);
  b.poly({vec3(-hw, c.yBase, c.z0), vec3(hw, c.yBase, c.z0), vec3(hw, c.yFront - ch, c.z0), vec3(xi, c.yFront, c.z0), vec3(-xi, c.yFront, c.z0), vec3(-hw, c.yFront - ch, c.z0)}, M_MID, -AZ);
  b.poly({vec3(-hw, c.yUnder, c.zUnder), vec3(hw, c.yUnder, c.zUnder), vec3(hw, ytl, zb), vec3(xi, c.yTop, c.z1), vec3(-xi, c.yTop, c.z1), vec3(-hw, ytl, zb)},
         M_MID_B, glm::normalize(vec3(0, -(c.z1 - c.zUnder), c.yTop - c.yUnder)), 0.9f);
  {
    const vec3 a0(0, c.yFront, c.z0), a1(0, c.yTop, c.z1);
    for (float s : {-1.f, 1.f})
      b.quad(vec3(xi * s, c.yFront, c.z0), vec3(xi * s, c.yTop, c.z1), vec3(hw * s, ytl, zb), vec3(hw * s, c.yFront - ch, c.z0), M_RIM_LIGHT, vec3(s, 1, 0));
    b.quad(vec3(-xi, c.yFront, c.z0), vec3(xi, c.yFront, c.z0), vec3(xi, c.yTop, c.z1), vec3(-xi, c.yTop, c.z1), M_MID, AY);
    if (b.detail) {   // the top's plates in two rows down its length, a louvred block near the back
      const vec3 dir = glm::normalize(a1 - a0), nrm = glm::normalize(glm::cross(-AX, dir));   // (up: right is -x seen from above, along the top)
      const float L = glm::length(a1 - a0) - 0.4f;
      const int n = std::max(1, (int)std::lround(L / 1.5f));
      for (int row = 0; row < 2; row++) {
        const float x0 = row ? 0.06f : -(hw - ch) + 0.1f, x1 = row ? hw - ch - 0.1f : -0.06f;
        std::vector<int> mats; for (int k = 0; k < n; k++) mats.push_back((k * 2 + row) % 7 == 3 ? M_LIGHT : (k + row) % 3 == 1 ? M_PLATE_B : (k + row) % 4 == 2 ? M_PLATE_D : M_PLATE);
        b.plate(a0 + dir * 0.2f + AX * x1, -AX, dir, nrm, x1 - x0, L, std::max(1, (int)std::lround(x1 - x0)), n, mats.data(), (int)mats.size(), 0.06f);
      }
    }
  }
  // the raked back: plates a block across, a louvred row along its foot (over the drums' heat)
  if (b.detail) {
    const vec3 V = glm::normalize(vec3(0, c.yTop - c.yUnder, c.z1 - c.zUnder)), N = glm::normalize(vec3(0, -(c.z1 - c.zUnder), c.yTop - c.yUnder));
    const float w = 2 * (hw - ch) - 0.2f, h = glm::length(vec3(0, c.yTop - c.yUnder, c.z1 - c.zUnder)) - 0.45f;
    const int cols = std::max(1, (int)std::lround(w)), rows = std::max(1, (int)std::lround(h));
    std::vector<int> mats;
    for (int j = 0; j < rows; j++) for (int i = 0; i < cols; i++) mats.push_back(j == 0 ? M_PLATE_C : (i + j) % 4 == 1 ? M_PLATE_E : (i + 2 * j) % 5 == 0 ? M_LIGHT : M_PLATE);
    b.plate(vec3(-(hw - ch) + 0.1f, c.yUnder, c.zUnder) + V * 0.12f, AX, V, N, w, h, cols, rows, mats.data(), (int)mats.size(), 0.06f);
  }
  // the sides: one big light slab the owner's shot shows, inset from the side's edges (its top along the raked top, its
  // back along the raked back), standing proud on a bevel, in the side's dark border; at each aft tip a nav light (red to
  // port, green to starboard)
  if (!b.detail) return;
  for (int s : {-1, 1}) {
    const float sd = (float)s;
    auto topAt = [&](float z) { return c.yFront - ch + slope * (z - c.z0); };   // (the side's top edge)
    const float in = 0.38f, pr = 0.08f, bv = 0.07f;
    const float ya = std::max(c.yBase, c.yUnder) + in, zf = c.z0 + in;
    const float yb = ytl - in, zbk = backZ(yb) - in * 1.4f, zbl = backZ(ya) - in * 1.4f;   // (its back edge, raked)
    if (zbl - zf < 1.f || yb - ya < 0.6f) continue;
    // (z, y) round it: foot front, foot back, the back's top, along the raked top to the front's top
    const std::vector<vec2> O = {{zf, ya}, {zbl, ya}, {zbk, std::min(yb, topAt(zbk) - in)}, {zf, topAt(zf) - in}};
    std::vector<vec3> outer, inner;
    vec2 m(0); for (const vec2& q : O) m += q * 0.25f;
    for (const vec2& q : O) {
      outer.push_back(vec3((hw + 0.005f) * sd, q.y, q.x));
      const vec2 t = q + glm::normalize(m - q) * bv * 1.41f;
      inner.push_back(vec3((hw + pr) * sd, t.y, t.x));
    }
    if (s > 0) { std::reverse(outer.begin(), outer.end()); std::reverse(inner.begin(), inner.end()); }
    b.bands(outer, inner, M_RIM_MID, vec3(hw * sd - sd * 1.f, (ya + yb) * 0.5f, (zf + zbl) * 0.5f), true);
    b.poly(inner, c.slab, AX * sd);
    // a dark seam across it a third of the way back, two rivet heads at its foot
    const float zs = zf + (zbl - zf) * 0.36f;
    b.quad(vec3((hw + pr + 0.004f) * sd, ya + bv, zs - 0.03f), vec3((hw + pr + 0.004f) * sd, ya + bv, zs + 0.03f),
           vec3((hw + pr + 0.004f) * sd, topAt(zs) - in - bv, zs + 0.03f), vec3((hw + pr + 0.004f) * sd, topAt(zs) - in - bv, zs - 0.03f), M_RIM_DARK, AX * sd);
    const vec3 tip(hw * sd, c.yTop - 0.3f, c.z1 - 0.35f);
    navLight(b, tip, AX * sd, s < 0 ? M_NAV_RED : M_NAV_GREEN);
  }
  navLight(b, vec3(0, c.yTop, c.z1 - 0.5f), AY, M_NAV_WHITE);
}

void thrusters(Builder& b, const ThrusterSpec& t) {
  const float r = t.r, L = t.z1 - t.z0;
  for (int i = 0; i < t.n; i++) {
    const vec3 c(t.x, t.y0 + t.pitch * (float)i, t.z0);
    const int n = b.detail ? 12 : 6;
    if (b.detail)
      b.drum(c, AZ, AY, n, {{0.f, r * 0.55f, M_DARK}, {0.f, r + 0.07f, M_DARK}, {0.28f, r + 0.07f, M_RIM_DARK}, {0.28f, r, M_DRUM},
                            {0.5f, r, M_DRUM}, {0.5f, r + 0.045f, M_GLOW_AZURE}, {0.78f, r + 0.045f, M_GLOW_AZURE}, {0.78f, r, M_DRUM},
                            {L - 1.05f, r, M_DRUM}, {L - 1.05f, r + 0.05f, M_RIM_DARK}, {L - 0.85f, r + 0.05f, M_RIM_DARK}, {L - 0.85f, r, M_DRUM},
                            {L - 0.62f, r, M_DRUM}, {L - 0.62f, r + 0.03f, M_GLOW_AZURE}, {L - 0.52f, r + 0.03f, M_GLOW_AZURE}, {L - 0.52f, r * 0.9f, M_DARK},
                            {L, r * 0.96f, M_DARK}, {L, r * 0.72f, M_GLOW_AZURE}, {L - 0.25f, r * 0.55f, M_GLOW_AZURE}},
             M_SEAM, M_GLOW_HOT, PI / n);
    else b.drum(c, AZ, AY, n, {{0.f, r, M_DRUM}, {L, r, M_DRUM}}, M_DARK, M_GLOW_AZURE, PI / n);
    // the plume: a long cone of light behind the bell (part P_PLUME: drawn while the drive burns), hot at its root
    if (t.plumeLen > 0) {
      const u8 keep = b.part; b.part = P_PLUME;
      const int m = 8;
      const vec3 root = c + AZ * (L - 0.2f);
      for (int k = 0; k < m; k++) {
        const float a0 = TAU * k / m, a1 = TAU * (k + 1) / m;
        const vec3 e0(std::cos(a0), std::sin(a0), 0), e1(std::cos(a1), std::sin(a1), 0);
        const float r0 = r * 0.62f, r1 = r * 0.82f, r2 = r * 0.35f;
        // two rings of the cone: the root, a bulge a third along, the tip
        const vec3 A0 = root + e0 * r0, A1 = root + e1 * r0, B0 = root + AZ * (t.plumeLen * 0.3f) + e0 * r1, B1 = root + AZ * (t.plumeLen * 0.3f) + e1 * r1;
        const vec3 T0 = root + AZ * t.plumeLen + e0 * r2, T1 = root + AZ * t.plumeLen + e1 * r2;
        Quad q; q.mat = M_PLUME; q.part = P_PLUME;
        q.p[0] = A0; q.p[1] = A1; q.p[2] = B1; q.p[3] = B0; q.shade[0] = q.shade[1] = 1.f; q.shade[2] = q.shade[3] = 0.65f; b.out.push_back(q);
        q.p[0] = B0; q.p[1] = B1; q.p[2] = T1; q.p[3] = T0; q.shade[0] = q.shade[1] = 0.65f; q.shade[2] = q.shade[3] = 0.f; b.out.push_back(q);
      }
      // the core: a brighter, thinner cone inside
      for (int k = 0; k < m; k++) {
        const float a0 = TAU * k / m, a1 = TAU * (k + 1) / m;
        const vec3 e0(std::cos(a0), std::sin(a0), 0), e1(std::cos(a1), std::sin(a1), 0);
        Quad q; q.mat = M_PLUME; q.part = P_PLUME;
        q.p[0] = root + e0 * (r * 0.4f); q.p[1] = root + e1 * (r * 0.4f); q.p[2] = root + AZ * (t.plumeLen * 0.55f) + e1 * 0.05f; q.p[3] = root + AZ * (t.plumeLen * 0.55f) + e0 * 0.05f;
        q.shade[0] = q.shade[1] = 1.6f; q.shade[2] = q.shade[3] = 0.f; b.out.push_back(q);
      }
      b.part = keep;
    }
  }
}

void stern(Builder& b, const SternSpec& s) {
  const float hw = s.hw;
  b.box(vec3(0, (s.y0 + s.y1) * 0.5f, (s.zWall + s.zBack) * 0.5f), vec3(hw, (s.y1 - s.y0) * 0.5f, (s.zBack - s.zWall) * 0.5f), M_DARK, M_MID_B);
  if (!b.detail) return;
  // the back face: plates round a recessed grille, three small bells glowing in it
  const float gy0 = s.y0 + 0.9f, gy1 = s.y1 - 1.1f, gx = hw - 0.55f;
  const vec3 N = AZ;
  b.quad(vec3(-gx, gy0, s.zBack + 0.01f), vec3(gx, gy0, s.zBack + 0.01f), vec3(gx, gy1, s.zBack + 0.01f), vec3(-gx, gy1, s.zBack + 0.01f), M_VENT, N);
  for (float x : {-2.f, 0.f, 2.f}) {
    b.drum(vec3(x, (gy0 + gy1) * 0.5f, s.zBack), AZ, AY, 8, {{0.f, 0.62f, M_RIM_DARK}, {0.25f, 0.55f, M_DARK}, {0.25f, 0.42f, M_DARK}, {0.05f, 0.3f, M_GLOW_AZURE}}, -1, M_GLOW_HOT, PI / 8);
  }
  const int mats[3] = {M_PLATE, M_PLATE_B, M_PLATE_E};
  b.plate(vec3(-hw + 0.1f, s.y0 + 0.08f, s.zBack), -AX * -1.f, AY, AZ, 2 * hw - 0.2f, gy0 - s.y0 - 0.16f, std::max(1, (int)std::lround(2 * hw - 0.2f)), 1, mats, 3, 0.06f);
  b.plate(vec3(-hw + 0.1f, gy1 + 0.08f, s.zBack), AX, AY, AZ, 2 * hw - 0.2f, s.y1 - gy1 - 0.16f, std::max(1, (int)std::lround(2 * hw - 0.2f)), 1, mats, 3, 0.06f);
  navLight(b, vec3(0, s.y1 - 0.25f, s.zBack + 0.05f), AZ, M_NAV_WHITE);
}

// ---------------------------------------------------------------- gear, wings, greebles
void leg(Builder& b, float x, float z, float yBelly, float yGround) {
  const float h = yBelly - yGround;
  b.cbox(vec3(x, yBelly - 0.1f, z), AX, AZ, -AY, vec3(0.45f, 0.55f, 0.1f), 0.1f, M_DARK, M_DARK, false);          // the mount (no top: against the belly)
  b.cbox(vec3(x, yGround + 0.13f + (h - 0.13f) * 0.5f, z), AX, AZ, AY, vec3(0.2f, 0.2f, (h - 0.2f) * 0.5f), 0.06f, M_MID, M_MID, false);   // the strut
  if (b.detail) b.cbox(vec3(x + 0.26f, yGround + 0.13f + (h - 0.13f) * 0.5f, z - 0.2f), AX, AZ, AY, vec3(0.06f, 0.06f, (h - 0.2f) * 0.5f), 0.02f, M_RIM_LIGHT, M_RIM_LIGHT, false);   // the piston
  b.cbox(vec3(x, yGround + 0.07f, z), AX, AZ, AY, vec3(0.62f, 0.62f, 0.07f), 0.2f, M_DARK, M_RIM_DARK, true);    // the pad
  if (b.detail) b.stud(vec3(x, yGround + 0.1f, z - 0.62f), -AZ, AX, 0.12f, 0.03f, 0.02f, M_NAV_WHITE);
}

void wing(Builder& b, const WingSpec& w) {
  const float s = (float)w.side;
  const float xr = w.x * s, xt = (w.x + w.span) * s, yt = w.y - w.droop;
  // the planform: root front, root back, tip back, tip front; its top and bottom a thickness apart (thinner at the tip)
  const vec3 rf(xr, w.y, w.z0), rb(xr, w.y, w.z1), tb(xt, yt, w.tz1), tf(xt, yt, w.tz0);
  const float h0 = w.thick * 0.5f, h1 = w.tipThick * 0.5f;
  const std::vector<vec3> top = {rf + AY * h0, rb + AY * h0, tb + AY * h1, tf + AY * h1};
  const std::vector<vec3> bot = {rf - AY * h0, rb - AY * h0, tb - AY * h1, tf - AY * h1};
  const vec3 up = glm::normalize(glm::cross(tb - rf, tf - rb)) * (glm::cross(tb - rf, tf - rb).y >= 0 ? 1.f : -1.f);
  b.poly(top, M_MID, up); b.poly(bot, M_DARK, -up, 0.85f);
  // the edges: the leading edge (root front to tip front) light, the tip and the trailing edge dark
  b.quad(top[3], top[0], bot[0], bot[3], M_RIM_LIGHT, glm::normalize(vec3(s * (w.tz0 - w.z0), 0, -w.span)), 1.05f);
  b.quad(top[2], top[3], bot[3], bot[2], M_RIM_MID, AX * s);
  b.quad(top[1], top[2], bot[2], bot[1], M_DARK, AZ);
  // the fairing where it meets the hull: a chamfered block along the root
  b.cbox(vec3((w.x - 0.1f) * s, w.y, (w.z0 + w.z1) * 0.5f + 0.3f), AX, AY, AZ, vec3(0.45f, h0 + 0.12f, (w.z1 - w.z0) * 0.5f - 0.2f), 0.12f, M_MID_B, M_DARK, true);
  if (!b.detail) return;
  // the top's plates: strips a block wide from the root out, each its own cell picture, following the sweep
  {
    const int n = std::max(1, (int)std::lround(w.span - 0.4f));
    for (int k = 0; k < n; k++) {
      const float a0 = (float)k / n + 0.03f, a1 = (float)(k + 1) / n - 0.03f;
      auto at = [&](float a, float t) {   // a: out along the span (0 root, 1 tip), t: along the chord (0 front, 1 back)
        const vec3 fr = glm::mix(top[0], top[3], a), bk = glm::mix(top[1], top[2], a);
        return glm::mix(fr, bk, t) + up * 0.04f;
      };
      const float t0 = 0.12f, t1 = 0.88f;
      const int m = k % 3 == 1 ? M_PLATE_B : k % 3 == 2 ? M_PLATE_D : M_PLATE;
      // seen from above the strip's "top" is toward the leading edge
      const vec3 A = at(a0, t0), B = at(a1, t0), C = at(a1, t1), D = at(a0, t1);
      if (glm::dot(glm::cross(B - A, D - A), up) > 0) b.cell(D, C, B, A, m); else b.cell(C, D, A, B, m);
    }
  }
  {   // the lit leading edge: an amber running light set in the chunky edge
    const vec3 le = glm::normalize(vec3(s * (w.tz0 - w.z0), 0, -w.span)) * 0.012f;
    auto mid = [&](float a, float k) { return glm::mix(glm::mix(top[0], top[3], a), glm::mix(bot[0], bot[3], a), k) + le; };
    b.quad(mid(0.12f, 0.35f), mid(0.8f, 0.35f), mid(0.8f, 0.65f), mid(0.12f, 0.65f), M_GLOW_AMBER, le);
  }
  // the tip pod: a chamfered box along the tip's chord, its nav light forward, a white light aft
  const vec3 pc = (tf + tb) * 0.5f + AX * (0.12f * s);
  b.cbox(pc, AX, AY, AZ, vec3(0.2f, 0.2f, (w.tz1 - w.tz0) * 0.5f + 0.15f), 0.07f, M_MID, M_DARK, true);
  b.quad(pc + vec3(0.21f * s, 0.06f, -(w.tz1 - w.tz0) * 0.4f), pc + vec3(0.21f * s, 0.06f, (w.tz1 - w.tz0) * 0.4f),
         pc + vec3(0.21f * s, -0.06f, (w.tz1 - w.tz0) * 0.4f), pc + vec3(0.21f * s, -0.06f, -(w.tz1 - w.tz0) * 0.4f), M_GLOW_AZURE, AX * s);
  {   // a fin up from the pod's back half (the wing reads as a wing from above and from the side)
    const float zf0 = pc.z, zf1 = pc.z + (w.tz1 - w.tz0) * 0.5f + 0.1f, yb = pc.y + 0.18f, ht = 0.62f, th = 0.07f;
    const std::vector<vec3> L = {vec3(pc.x - th * s, yb, zf0), vec3(pc.x - th * s, yb, zf1), vec3(pc.x - th * s, yb + ht, zf1 + 0.15f), vec3(pc.x - th * s, yb + ht, zf1 - 0.25f)};
    std::vector<vec3> Rr = L; for (vec3& p : Rr) p.x += 2 * th * s;
    b.poly(L, M_MID, -AX * s); b.poly(Rr, M_MID, AX * s);
    b.bands(L, Rr, M_RIM_MID, (L[0] + L[2]) * 0.5f + AX * (th * s), true);
  }
  navLight(b, pc - AZ * ((w.tz1 - w.tz0) * 0.5f + 0.15f), -AZ, w.side < 0 ? M_NAV_RED : M_NAV_GREEN);
  navLight(b, pc + AZ * ((w.tz1 - w.tz0) * 0.5f + 0.15f), AZ, M_NAV_WHITE);
}

void vent(Builder& b, vec3 o, vec3 U, vec3 V, vec3 N, float w, float h, int fill) {
  // the frame: four raised rust bars (bevelled, a plate's way); inside them a lower, lighter lip (the tan bevel of the
  // owner's vents); the well: the fill, set a little in
  auto ring = [&](vec3 p, float rw, float rh, float bw, float pr, int mat, int rim) {
    b.plate1(p, U, V, N, rw, bw, mat, pr, 0.03f, rim);
    b.plate1(p + V * (rh - bw), U, V, N, rw, bw, mat, pr, 0.03f, rim);
    b.plate1(p + V * bw, U, V, N, bw, rh - 2 * bw, mat, pr, 0.03f, rim);
    b.plate1(p + V * bw + U * (rw - bw), U, V, N, bw, rh - 2 * bw, mat, pr, 0.03f, rim);
  };
  const float fw = std::min(0.24f, std::min(w, h) * 0.2f), lw = fw * 0.5f;
  ring(o, w, h, fw, 0.12f, M_BRONZE, M_RIM_DARK);
  if (b.detail && w > 4 * fw && h > 4 * fw) {
    const float k = b.kMul; b.kMul = k * 1.3f;
    ring(o + (U + V) * fw, w - 2 * fw, h - 2 * fw, lw, 0.05f, M_BRONZE, M_BRONZE);
    b.kMul = k;
  }
  const float in = b.detail && w > 4 * fw && h > 4 * fw ? fw + lw : fw;
  const vec3 a = o + (U + V) * in + N * 0.01f, c = o + U * (w - in) + V * (h - in) + N * 0.01f;
  const vec3 tl = a + V * (h - 2 * in), br = c - V * (h - 2 * in);
  b.vHint = -V; b.quad(a, br, c, tl, fill, N); b.vHint = vec3(0);
}

void pipes(Builder& b, vec3 a, vec3 c, vec3 N, int n, float r) {
  N = glm::normalize(N);
  const vec3 dir = glm::normalize(c - a), side = glm::normalize(glm::cross(N, dir));
  for (int i = 0; i < n; i++) {
    const vec3 off = N * (r + 0.05f) + side * ((float)i - (n - 1) * 0.5f) * (r * 2.4f);
    b.drum(a + off, dir, N, 6, {{0.f, r, M_MID}, {glm::length(c - a), r, M_MID}}, M_DARK, M_DARK);
  }
  if (!b.detail) return;
  const float L = glm::length(c - a);
  for (float t : {0.2f, 0.8f}) b.stud(a + dir * (L * t), N, side, r * 1.3f * n, 0.08f, r * 2.3f + 0.05f, M_DARK, 0.03f);
}

void screen(Builder& b, vec3 o, vec3 U, vec3 V, vec3 N, float w, float h, int glow) {
  b.plate1(o, U, V, N, w, h, M_PLATE_D, 0.05f, 0.03f, M_RIM_DARK);
  const vec3 a = o + (U + V) * 0.09f + N * 0.055f;
  const float iw = w - 0.18f, ih = h - 0.18f;
  b.quad(a, a + U * iw, a + U * iw + V * ih, a + V * ih, glow, N);
  for (int k = 1; k < 3; k++) {   // two dark scan lines across it (a readout, not a lamp)
    const vec3 l = a + V * (ih * k / 3.f) + N * 0.004f;
    b.quad(l + U * 0.05f, l + U * (iw - 0.05f), l + U * (iw - 0.05f) + V * 0.03f, l + U * 0.05f + V * 0.03f, M_SEAM, N);
  }
}

void mast(Builder& b, vec3 base, float h) {
  b.box(base + AY * 0.05f, vec3(0.22f, 0.05f, 0.22f), M_DARK);
  b.drum(base + AY * 0.1f, AY, AZ, 6, {{0.f, 0.06f, M_MID}, {h, 0.04f, M_MID}}, -1, M_DARK);
  b.drum(base + AY * (h * 0.6f), AY, AZ, 6, {{0.f, 0.f, M_RIM_LIGHT}, {0.1f, 0.3f, M_RIM_LIGHT}, {0.14f, 0.32f, M_RIM_LIGHT}}, -1, M_MID);
  navLight(b, base + AY * (h + 0.1f), AY, M_NAV_RED);
}

void navLight(Builder& b, vec3 p, vec3 N, int glow) {
  N = glm::normalize(N);
  const vec3 U = std::fabs(N.y) > 0.9f ? AX : glm::normalize(glm::cross(AY, N));
  b.stud(p, N, U, 0.1f, 0.1f, 0.1f, glow, 0.03f);
}

} // namespace dq::hull
