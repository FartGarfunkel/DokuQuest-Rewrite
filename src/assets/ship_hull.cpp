// assets/ship_hull.cpp — see ship_hull.h. The scout's hull (gen/ship_designs.cpp "scout"), built round its cells:
//   rooms    x -4..4 (the walls at +-4), z -8..10, the keel two cells under the deck, the ceiling three over it (the
//            engine room's four, z 6..10); the canopy bay's cells x -3..3, z -10..-7 in front; the airlock out of the left
//            wall at z -6 (two cells, x -5 and -6); the drive nozzles behind the back wall at z 11 (x -2, 0, 2)
// Its masses, front to back (hull space: x from the centre line, y from the deck, z along; the frame ring's outer faces
// plus a margin, so the chines cut no frame cell's corner):
//   nose     the bay's glass, set between two pillars (the wall columns' fronts) under a brow, over a raked chin that
//            juts to the keel's front (a 5-facet plan following the glass's sill); 20% of the length
//   body     a cut-rectangle section 9.9 wide, the roof at 4.4, the keel at -2.65 (chines 0.75 above, 1.0 below): raised
//            plates on the flanks (two rows, a bronze livery band between them) and the roof (three rows, light); the
//            door housing out of the left flank with the thick octagonal frame, the window strips' frames; 50%
//   engines  a step up (a raked face) to a taller block, wider by 0.2: the stacked pods either side on pylons, a fin
//            slab over each pair, the exhaust plate across the stern with the three glowing slots; 30%
// Greebles in clusters at the mass joins (vents in bronze frames, pipe pairs, a hatch, the mast and dish), nav lights,
// landing lights, three short legs (the belly half a block off the ground), the ramp let down from the door's sill.
#include "assets/ship_hull.h"
#include "assets/item_lowpoly_kit.h"
#include "assets/tileset.h"
#include "assets/voxel_paint.h"
#include "gen/canopy_bay.h"
#include "gen/ship_realm.h"
#include <array>
#include <map>
#include <mutex>

namespace dq::hull {

bool matGlows(int m) { return m >= M_GLOW_AZURE && m < M_COUNT; }
const char* matTile(int m) {
  static const char* T[M_COUNT] = {"sk_hull_light", "sk_hull_mid", "sk_hull_mid_b", "sk_hull_dark", "sk_hull_seam", "sk_hull_louvre",
                                   "sk_hull_bronze", "sk_hull_tread", "sk_hull_hazard", "sk_hull_vent", "sk_hull_stencil", "sk_nozzle_side",
                                   "sk_hull_rim_light", "sk_hull_rim_mid", "sk_hull_rim_dark"};
  return m >= 0 && m < M_COUNT ? T[m] : nullptr;
}
u32 matColour(int m) {
  static const u32 C[M_COUNT] = {0xB6B0A9, 0x7D756E, 0x736B64, 0x47403A, 0x211D1A, 0x39332E, 0x3C7AB0, 0xAFA9A2, 0x13C2F2, 0x2C3C49, 0x877B74, 0x322D28,
                                 0xB6B0A9, 0x7D756E, 0x47403A,
                                 0xFFA82F, 0xFFF4E0, 0x5CB4FF, 0x3A30FF, 0x6AFF5A, 0xF2F6FF};   // (r | g << 8 | b << 16)
  return m >= 0 && m < M_COUNT ? C[m] : 0x808080;
}
vec3 Quad::normal() const {
  const vec3 n = tri() ? glm::cross(p[1] - p[0], p[2] - p[0]) : glm::cross(p[2] - p[0], p[3] - p[1]);
  const float l = glm::length(n);
  return l > 1e-9f ? n / l : vec3(0, 1, 0);
}
size_t Model::triangles() const { size_t n = 0; for (const Quad& q : quads) n += q.tri() ? 1 : 2; return n; }

namespace {

const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);
constexpr float D = (float)SHIP_DECK_Y;

// ---------------------------------------------------------------- the builder (hull space)
struct Builder {
  std::vector<Quad>& out;
  explicit Builder(std::vector<Quad>& o) : out(o) {}
  u8 part = P_BODY;
  float yLo = -2.65f, yHi = 5.4f;   // B3's vertical shade: 1.0 at the roof line down to 0.85 at the keel
  vec2 uvOff{0};
  vec3 vHint{0};                    // a picture's "down" on the next planes (0: down the hull, or toward the stern on a flat)
  u32 seed = 1;

  float sh(float y) const { return 0.85f + 0.15f * std::clamp((y - yLo) / (yHi - yLo), 0.f, 1.f); }
  vec2 jitter() { seed = seed * 1664525u + 1013904223u; const float a = (seed >> 8 & 1023) / 1024.f; seed = seed * 1664525u + 1013904223u; return vec2(a, (seed >> 8 & 1023) / 1024.f) * 1.f; }

  // a plane, corners in order round it; turned to face `face` (its outward way); k: brighter or darker than its height's value
  void quad(vec3 a, vec3 b, vec3 c, vec3 d, int mat, vec3 face, float k = 1.f) {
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
    else if (std::fabs(n.y) < 0.8f) V = -Y + n * n.y;
    else V = Z - n * n.z;
    if (glm::dot(V, V) < 1e-8f) V = X - n * n.x;
    V = glm::normalize(V);
    const vec3 U = glm::cross(n, V);
    for (int i = 0; i < 4; i++) { q.uv[i] = vec2(glm::dot(q.p[i], U), glm::dot(q.p[i], V)) + uvOff; q.shade[i] = sh(q.p[i].y) * k; }
    out.push_back(q);
  }
  void tri(vec3 a, vec3 b, vec3 c, int mat, vec3 face, float k = 1.f) { quad(a, b, c, c, mat, face, k); }
  // a plane with its picture places given (corners already counter-clockwise from outside)
  void quadUV(vec3 a, vec3 b, vec3 c, vec3 d, vec2 ua, vec2 ub, vec2 uc, vec2 ud, int mat, float k = 1.f) {
    Quad q; q.mat = (u8)mat; q.part = part;
    q.p[0] = a; q.p[1] = b; q.p[2] = c; q.p[3] = d; q.uv[0] = ua; q.uv[1] = ub; q.uv[2] = uc; q.uv[3] = ud;
    for (int i = 0; i < 4; i++) q.shade[i] = sh(q.p[i].y) * k;
    out.push_back(q);
  }
  // a convex polygon (or one whose reflex corner is listed first), fanned
  void poly(const std::vector<vec3>& P, int mat, vec3 face, float k = 1.f) {
    size_t i = 1;
    for (; i + 2 < P.size(); i += 2) quad(P[0], P[i], P[i + 1], P[i + 2], mat, face, k);
    if (i + 1 < P.size()) tri(P[0], P[i], P[i + 1], mat, face, k);
  }
  // bands between two outlines of the same count (open: no band from the last back to the first), each facing away from c
  void bands(const std::vector<vec3>& A, const std::vector<vec3>& B, int mat, vec3 c, bool closed, float k = 1.f, const std::vector<int>* mats = nullptr) {
    const size_t n = A.size();
    for (size_t i = 0; i < (closed ? n : n - 1); i++) {
      const size_t j = (i + 1) % n;
      const vec3 m = (A[i] + A[j] + B[i] + B[j]) * 0.25f;
      quad(A[i], A[j], B[j], B[i], mats ? (*mats)[std::min(i, mats->size() - 1)] : mat, m - c, k);
    }
  }
  // a raised plate on a surface: its corner o, w along U and h along V (unit, in the surface), standing `proud` out along N,
  // its edges bevelled (one step lighter: the light catches them); a picture offset of its own, so neighbours differ
  void plate(vec3 o, vec3 U, vec3 V, vec3 N, float w, float h, int mat, float proud = 0.08f, float bev = 0.05f) {
    if (w <= 2 * bev || h <= 2 * bev) return;
    const vec2 keep = uvOff; uvOff = jitter();
    const vec3 o1 = o + U * w, o2 = o + U * w + V * h, o3 = o + V * h;
    const vec3 t0 = o + (U + V) * bev + N * proud, t1 = o1 + (-U + V) * bev + N * proud, t2 = o2 - (U + V) * bev + N * proud, t3 = o3 + (U - V) * bev + N * proud;
    const int rimMat = mat == M_LIGHT ? M_RIM_LIGHT : mat == M_MID || mat == M_MID_B ? M_RIM_MID : mat == M_DARK ? M_RIM_DARK : -1;
    const float rw = 0.25f;
    if (rimMat >= 0 && w > 4 * rw && h > 4 * rw) {   // a riveted rim a quarter block wide round its face (its picture runs along each edge)
      const vec3 T[4] = {t0, t1, t2, t3}, I[4] = {t0 + (U + V) * rw, t1 + (-U + V) * rw, t2 - (U + V) * rw, t3 + (U - V) * rw};
      quad(I[0], I[1], I[2], I[3], mat, N);
      const vec3 nn = glm::normalize(glm::cross(t1 - t0, t3 - t0));
      const bool flip = glm::dot(nn, N) < 0;   // (corners round so the planes face out)
      for (int e = 0; e < 4; e++) {
        const int f = (e + 1) % 4;
        const float L = glm::length(T[f] - T[e]);
        const vec2 u0 = uvOff + vec2((float)e * 0.37f, 0.f);
        const vec2 A(u0.x, 0.02f), B(u0.x + L, 0.02f), C(u0.x + L - rw, rw - 0.01f), Dd(u0.x + rw, rw - 0.01f);
        if (!flip) quadUV(T[e], T[f], I[f], I[e], A, B, C, Dd, rimMat);
        else quadUV(T[e], I[e], I[f], T[f], A, Dd, C, B, rimMat);
      }
    } else quad(t0, t1, t2, t3, mat, N);
    quad(o, o1, t1, t0, mat, N - V, 1.08f); quad(o1, o2, t2, t1, mat, N + U, 1.08f);
    quad(o2, o3, t3, t2, mat, N + V, 1.1f); quad(o3, o, t0, t3, mat, N - U, 1.08f);
    uvOff = keep;
  }
  // a box chamfered along its four edges round W (an eight-sided prism along W), both ends capped
  void cbox(vec3 c, vec3 U, vec3 V, vec3 W, vec3 h, float ch, int mat, int endMat = -1, bool cap0 = true) {
    ch = std::min({ch, h.x * 0.45f, h.y * 0.45f});
    const vec2 s[8] = {{h.x, h.y - ch}, {h.x - ch, h.y}, {-h.x + ch, h.y}, {-h.x, h.y - ch}, {-h.x, -h.y + ch}, {-h.x + ch, -h.y}, {h.x - ch, -h.y}, {h.x, -h.y + ch}};
    std::vector<vec3> A(8), B(8);
    for (int i = 0; i < 8; i++) { A[i] = c + U * s[i].x + V * s[i].y - W * h.z; B[i] = c + U * s[i].x + V * s[i].y + W * h.z; }
    bands(A, B, mat, c, true);
    const int em = endMat >= 0 ? endMat : mat;
    if (cap0) poly(A, em, -W);
    poly(B, em, W);
  }
  void box(vec3 c, vec3 h, int mat, int endMat = -1) { cbox(c, X, Y, Z, h, 0.f, mat, endMat); }
  // a small block standing out of a surface at p (its foot there, no face against the surface), out along N
  void stud(vec3 p, vec3 N, vec3 U, float hu, float hv, float out, int mat, float ch = 0.f) {
    const vec3 V = glm::normalize(glm::cross(N, U));
    cbox(p + N * (out * 0.5f), U, V, N, vec3(hu, hv, out * 0.5f), ch, mat, -1, false);
  }
  // an eight-sided loft along z (a pod, a nozzle): stations (z, radius, the band's material up to it), centre (x, y)
  struct St { float z, r; int mat; };
  void pod(vec2 cxy, const std::vector<St>& S, int frontCap, int backCap) {
    auto ring = [&](const St& s) { std::vector<vec3> v(8); for (int i = 0; i < 8; i++) { const float a = PI / 8 + TAU * i / 8; v[i] = vec3(cxy.x + std::cos(a) * s.r, cxy.y + std::sin(a) * s.r, s.z); } return v; };
    for (size_t i = 0; i + 1 < S.size(); i++) {
      const auto A = ring(S[i]), B = ring(S[i + 1]);
      if (std::fabs(S[i].z - S[i + 1].z) < 1e-5f) {   // a step: an annulus, facing forward where the pod widens, aft where it narrows
        const vec3 dir = S[i + 1].r < S[i].r ? Z : -Z;
        for (int k = 0; k < 8; k++) { const int j = (k + 1) % 8; quad(A[k], A[j], B[j], B[k], S[i + 1].mat, dir); }
      } else bands(A, B, S[i + 1].mat, vec3(cxy, (S[i].z + S[i + 1].z) * 0.5f), true);
    }
    if (frontCap >= 0) poly(ring(S.front()), frontCap, -Z);
    if (backCap >= 0) poly(ring(S.back()), backCap, Z);
  }
  // the low-poly kit's planes (pods' dishes, shafts, slabs): their paint is the material
  void absorb(const lpi::Kit& K) {
    for (const lpi::LQuad& q : K.quads) {
      const int mat = (int)(K.paints[(size_t)q.paint].col & 0xFF);
      const vec3 n = glm::cross(q.v[2].p - q.v[0].p, q.v[3].p - q.v[1].p) + glm::cross(q.v[1].p - q.v[0].p, q.v[2].p - q.v[0].p);
      quad(q.v[0].p, q.v[1].p, q.v[2].p, q.v[3].p, mat, n);
    }
  }
};

const TileSet& noTiles() { static const TileSet t; return t; }
const SpriteInfo& noSprite() { static const SpriteInfo s; return s; }
int kp(lpi::Kit& K, int mat) { return K.paint(lpi::flatP((u32)mat)); }

// ---------------------------------------------------------------- the scout
struct Sec { float W, B, T, cb, ct; };
std::array<vec2, 8> secPts(const Sec& s) {
  return {vec2(s.W, s.B + s.cb), vec2(s.W, s.T - s.ct), vec2(s.W - s.ct, s.T), vec2(-(s.W - s.ct), s.T), vec2(-s.W, s.T - s.ct), vec2(-s.W, s.B + s.cb), vec2(-(s.W - s.cb), s.B), vec2(s.W - s.cb, s.B)};
}
vec3 at(vec2 xy, float z) { return vec3(xy.x, xy.y, z); }

// the bay's ring point in hull space (its z: the bay's anchor cell z -10, its middle at -9.5)
vec3 bayPt(const bay::Ring& r, int i, float dz = 0) { return vec3(r.p[i].x, r.y, -9.5f + r.p[i].y + dz); }

void buildScout(Model& M) {
  Builder b(M.quads);
  const Sec body{4.95f, -2.65f, 4.4f, 1.0f, 0.75f}, eng{5.15f, -2.65f, 5.4f, 1.0f, 0.75f};
  const float zF = -8.25f, zStep = 4.65f, zE = 5.65f, zS = 11.4f;   // the body's front, the roof's step, the engine block, the stern
  const auto bp = secPts(body), ep = secPts(eng);
  const auto& R = bay::rings();
  const float PIL = 3.47f;                                          // the pillars' inner faces (the wall columns' inner line)

  // ---- the body's loft: flanks (around the windows and the door housing), chines, belly; the roof is its own
  const float winZ0 = -1.f, winZ1 = 2.f, winY0 = 2.f, winY1 = 3.f;   // the cabin's window strips (their cells' outer faces)
  const float hsZ0 = -7.6f, hsZ1 = -3.4f, hsY1 = 3.65f;              // the door housing along the left flank (its top)
  for (int side : {1, -1}) {
    const float x = body.W * side;
    auto flank = [&](float z0, float z1, float y0, float y1) { b.quad(vec3(x, y0, z0), vec3(x, y1, z0), vec3(x, y1, z1), vec3(x, y0, z1), M_SEAM, X * (float)side); };
    const float yb = body.B + body.cb, yt = body.T - body.ct;
    if (side < 0) { flank(zF, hsZ0, yb, yt); flank(hsZ0, hsZ1, hsY1, yt); flank(hsZ1, winZ0, yb, yt); }
    else flank(zF, winZ0, yb, yt);
    flank(winZ0, winZ1, yb, winY0); flank(winZ0, winZ1, winY1, yt); flank(winZ1, zE, yb, yt);
  }
  for (int j : {1, 3, 5, 6, 7}) {   // top chines (light), the bottom ones and the belly (dark)
    const int k = (j + 1) % 8;
    b.quad(at(bp[j], zF), at(bp[k], zF), at(bp[k], zE), at(bp[j], zE), j == 1 || j == 3 ? M_SEAM : j == 6 ? M_SEAM : M_DARK, vec3((bp[j] + bp[k]) * 0.5f - vec2(0, 0.9f), 0));
  }
  // the windows: reveals in to the glass, a light frame round each
  for (int side : {1, -1}) {
    const float x = body.W * side, xi = 4.52f * side, c = 0.2f;
    const std::vector<vec2> O = {{winZ1, winY1 - c}, {winZ1 - c, winY1}, {winZ0 + c, winY1}, {winZ0, winY1 - c}, {winZ0, winY0 + c}, {winZ0 + c, winY0}, {winZ1 - c, winY0}, {winZ1, winY0 + c}};
    std::vector<vec3> Fo, Fi, Bo, Bf;
    for (const vec2& p : O) { Fo.push_back(vec3(x, p.y, p.x)); Fi.push_back(vec3(xi, p.y, p.x)); }
    const vec3 cw(x, (winY0 + winY1) * 0.5f, (winZ0 + winZ1) * 0.5f);
    for (size_t i = 0; i < 8; i++) { const size_t j = (i + 1) % 8; b.quad(Fo[i], Fo[j], Fi[j], Fi[i], M_DARK, cw - (Fo[i] + Fo[j]) * 0.5f + X * (0.3f * side)); }
    const float w = 0.14f;   // the frame: a ring 0.14 wide standing 0.07 proud, its outer side
    for (const vec2& p : O) {
      const vec2 d = glm::normalize(p - vec2(cw.z, cw.y));
      Bo.push_back(vec3(x + 0.07f * side, p.y + d.y * w, p.x + d.x * w)); Bf.push_back(vec3(x + 0.07f * side, p.y, p.x));
    }
    for (size_t i = 0; i < 8; i++) {
      const size_t j = (i + 1) % 8;
      b.quad(Bf[i], Bf[j], Bo[j], Bo[i], M_LIGHT, X * (float)side, 1.05f);
      b.quad(Bo[i], Bo[j], Bo[j] - X * (0.07f * side), Bo[i] - X * (0.07f * side), M_LIGHT, (Bo[i] + Bo[j]) * 0.5f - cw);
    }
  }

  // ---- the nose: the chin from the glass's sill down to the keel's front, the lower nose, its belly
  {
    std::vector<vec3> Sl, P0, Q0, Rb;
    for (int i = 0; i < bay::N; i++) Sl.push_back(bayPt(R[0], i, -0.04f) + X * (i == 0 ? -0.03f : i == bay::N - 1 ? 0.03f : 0.f));
    const float NW = 4.0f, NZ = -10.5f, NC = 0.5f;   // (its plan: the keel's cells and the margin, the front corners cut)
    const std::vector<vec2> plan = {{-NW, zF}, {-NW, NZ + NC}, {-NW + NC, NZ}, {NW - NC, NZ}, {NW, NZ + NC}, {NW, zF}};
    const std::vector<vec2> belly = {{-NW + 1, zF}, {-NW + 1, NZ + 1.05f}, {-NW + 1.05f, NZ + 1}, {NW - 1.05f, NZ + 1}, {NW - 1, NZ + 1.05f}, {NW - 1, zF}};
    for (const vec2& p : plan) { P0.push_back(vec3(p.x, 0.f, p.y)); Q0.push_back(vec3(p.x, body.B + body.cb, p.y)); }
    for (const vec2& p : belly) Rb.push_back(vec3(p.x, body.B, p.y));
    const vec3 nc(0, -0.5f, -7.5f);
    b.bands(Sl, P0, M_MID, nc, false);
    b.bands(P0, Q0, M_MID, nc, false, 0.97f);
    b.bands(Q0, Rb, M_DARK, nc + Y * 1.5f, false);
    b.quad(Rb[0], Rb[1], Rb[4], Rb[5], M_DARK, -Y); b.quad(Rb[1], Rb[2], Rb[3], Rb[4], M_DARK, -Y);
    // a thin amber light along the chin under the sill (the cabin's warm glow, outside)
    for (int i = 1; i + 2 < bay::N; i++) {
      const vec3 a0 = glm::mix(Sl[i], P0[i], 0.12f), a1 = glm::mix(Sl[i + 1], P0[i + 1], 0.12f), c0 = glm::mix(Sl[i], P0[i], 0.17f), c1 = glm::mix(Sl[i + 1], P0[i + 1], 0.17f);
      vec3 n = glm::normalize(glm::cross(a1 - a0, c0 - a0));
      if (glm::dot(n, (a0 + c1) * 0.5f - nc) < 0) n = -n;
      b.quad(a0 + n * 0.012f, a1 + n * 0.012f, c1 + n * 0.012f, c0 + n * 0.012f, M_GLOW_AMBER, n);
    }
    // the body's front round the nose (facing forward): the pillars over the deck, the step round the lower nose
    for (int s : {1, -1}) {
      const float f = (float)s;
      b.poly({vec3(PIL * f, 0, zF), vec3(body.W * f, 0, zF), vec3(body.W * f, 3.65f, zF), vec3((body.W - body.ct) * f, body.T, zF), vec3(PIL * f, body.T, zF)}, M_MID, -Z);
      b.quad(vec3(NW * f, 0, zF), vec3(NW * f, body.B + body.cb, zF), vec3(body.W * f, body.B + body.cb, zF), vec3(body.W * f, 0, zF), M_MID, -Z, 0.97f);
      b.quad(vec3(NW * f, body.B + body.cb, zF), vec3((NW - 1) * f, body.B, zF), vec3((body.W - body.cb) * f, body.B, zF), vec3(body.W * f, body.B + body.cb, zF), M_DARK, -Z);
      // the pillar's inner face, from its front back to the glass's end (the bay's end strut, its cheek) and up to the brow
      const float xi = PIL * f;
      auto pz = [&](float z, float y) { return vec3(xi, y, z); };
      const float zs = -9.5f + bay::ringZ(R[0], PIL), zj = -9.5f + bay::ringZ(R[1], PIL), zt = bayPt(R[2], 0).z - 0.03f;
      b.quad(pz(zF, 0), pz(zs, 0), pz(zs, R[0].y), pz(zF, R[0].y), M_LIGHT, -X * f);
      b.quad(pz(zF, R[0].y), pz(zs, R[0].y), pz(zj, R[1].y), pz(zF, R[1].y), M_LIGHT, -X * f);
      b.quad(pz(zF, R[1].y), pz(zj, R[1].y), pz(zt, R[2].y), pz(zF, R[2].y), M_LIGHT, -X * f);
      b.quad(pz(zF, R[2].y), pz(zt, R[2].y), pz(-6.45f, body.T), pz(zF, body.T), M_LIGHT, -X * f);
      // the pillar's top, on to the roof
      b.quad(vec3(xi, body.T, zF), vec3((body.W - body.ct) * f, body.T, zF), vec3((body.W - body.ct) * f, body.T, -6.45f), vec3(xi, body.T, -6.45f), M_LIGHT, Y);
    }
  }
  // ---- the brow over the glass, and the roof back to the step
  {
    std::vector<vec3> lo, hi;   // the glass's top ring (a hair forward), the roof's front edge over it
    lo.push_back(vec3(-PIL, R[2].y, bayPt(R[2], 0).z - 0.03f)); hi.push_back(vec3(-PIL, body.T, -6.45f));
    for (int i = 0; i < bay::N; i++) {
      const vec3 g = bayPt(R[2], i, -0.03f);
      lo.push_back(g); hi.push_back(vec3(g.x, body.T, std::min(g.z - 0.22f, -6.45f)));
    }
    lo.push_back(vec3(PIL, R[2].y, bayPt(R[2], bay::N - 1).z - 0.03f)); hi.push_back(vec3(PIL, body.T, -6.45f));
    b.bands(lo, hi, M_LIGHT, vec3(0, 3.0f, -4.f), false);
    for (size_t i = 0; i + 1 < hi.size(); i++)   // the roof (under its plates)
      b.quad(hi[i], hi[i + 1], vec3(hi[i + 1].x, body.T, zStep), vec3(hi[i].x, body.T, zStep), M_SEAM, Y);
    // the pillars' tops sit level with it from -6.45 back
    for (int s : {1, -1}) b.quad(vec3(PIL * s, body.T, -6.45f), vec3((body.W - body.ct) * s, body.T, -6.45f), vec3((body.W - body.ct) * s, body.T, zStep), vec3(PIL * s, body.T, zStep), M_LIGHT, Y);
  }
  // ---- the step up to the engine block: a raked face, the corners filled, the block's front ring
  b.quad(vec3(-(body.W - body.ct), body.T, zStep), vec3(body.W - body.ct, body.T, zStep), vec3(eng.W - eng.ct, eng.T, zE), vec3(-(eng.W - eng.ct), eng.T, zE), M_MID, vec3(0, 1, -1));
  for (int s : {1, -1}) {
    const float f = (float)s;
    b.tri(vec3((body.W - body.ct) * f, body.T, zStep), vec3((body.W - body.ct) * f, body.T, zE), vec3((eng.W - eng.ct) * f, eng.T, zE), M_MID, X * f);
    b.quad(vec3(body.W * f, body.B + body.cb, zE), vec3(eng.W * f, eng.B + eng.cb, zE), vec3(eng.W * f, eng.T - eng.ct, zE), vec3(body.W * f, body.T - body.ct, zE), M_DARK, -Z);
    b.quad(vec3(body.W * f, body.T - body.ct, zE), vec3(eng.W * f, eng.T - eng.ct, zE), vec3((eng.W - eng.ct) * f, eng.T, zE), vec3((body.W - body.ct) * f, body.T, zE), M_LIGHT, -Z);
    b.quad(vec3(body.W * f, body.B + body.cb, zE), vec3(eng.W * f, eng.B + eng.cb, zE), vec3((eng.W - eng.cb) * f, eng.B, zE), vec3((body.W - body.cb) * f, body.B, zE), M_DARK, -Z);
  }
  // ---- the engine block: its loft, the stern
  for (int j = 0; j < 8; j++) {
    const int k = (j + 1) % 8;
    const int mat = j == 2 || j == 6 ? M_SEAM : j == 1 || j == 3 ? M_LIGHT : M_DARK;
    b.quad(at(ep[j], zE), at(ep[k], zE), at(ep[k], zS), at(ep[j], zS), mat, vec3((ep[j] + ep[k]) * 0.5f - vec2(0, 1.4f), 0));
  }
  { std::vector<vec3> st; for (const vec2& p : ep) st.push_back(at(p, zS)); b.poly(st, M_MID_B, Z); }

  // ---- plates: the flanks (two rows, a bronze livery band between), the roof (three rows, light), the engine roof
  {
    const float g = 0.12f;
    const float lens[5] = {2.f, 2.f, 3.f, 2.f, 3.f};
    auto row = [&](float z0, float z1, int phase, const std::function<void(float, float, int)>& put) {
      float z = z0; int i = phase;
      while (z < z1 - 0.6f) {
        float L = lens[i % 5]; i++;
        if (z1 - (z + L + g) < 1.2f) L = z1 - z;   // (the last one takes what's left)
        put(z, std::min(z + L, z1), i);
        z += L + g;
      }
    };
    const float r1a = -1.5f, r1b = 0.93f, r2a = 1.07f, r2b = 3.52f;   // the flank's rows
    for (int side : {1, -1}) {
      const float f = (float)side, x = body.W * f;
      const vec3 N = X * f;
      auto flankPlate = [&](float z0, float z1, float y0, float y1, int mat) {
        if (side > 0) b.plate(vec3(x, y0, z1), -Z, Y, N, z1 - z0, y1 - y0, mat);
        else b.plate(vec3(x, y0, z0), Z, Y, N, z1 - z0, y1 - y0, mat);
      };
      auto spans = [&](float y0, float y1, int phase) {   // a row between the obstacles on this side
        std::vector<std::pair<float, float>> S;
        if (side < 0) S = {{zF + 0.15f, hsZ0 - 0.15f}, {hsZ1 + 0.15f, zE - 0.15f}};
        else S = {{zF + 0.15f, zE - 0.15f}};
        for (auto [a, c] : S) row(a, c, phase, [&](float z0, float z1, int i) {
          // the window strip: the upper row parts round it (its frame), a short plate under it
          if (y1 > winY0 && z1 > winZ0 - 0.25f && z0 < winZ1 + 0.25f) {
            if (z0 < winZ0 - 0.4f) flankPlate(z0, winZ0 - 0.3f, y0, y1, M_MID);
            flankPlate(std::max(z0, winZ0 - 0.3f + g), std::min(z1, winZ1 + 0.3f - g), y0, winY0 - 0.25f, M_MID_B);
            if (z1 > winZ1 + 0.4f) flankPlate(winZ1 + 0.3f, z1, y0, y1, M_MID);
            return;
          }
          const int mat = (side > 0 && y0 > 0 && i == 4) || (side < 0 && y0 > 0 && i == 6) ? M_STENCIL : i % 3 == 0 ? M_MID_B : M_MID;
          if (y0 < 0 && i % 3 == 1) {   // (about a third of the lower row left recessed: a dark panel barely proud, B2's 60-70% cover)
            if (side > 0) b.plate(vec3(x, y0, z1), -Z, Y, N, z1 - z0, y1 - y0, M_DARK, 0.03f, 0.03f);
            else b.plate(vec3(x, y0, z0), Z, Y, N, z1 - z0, y1 - y0, M_DARK, 0.03f, 0.03f);
            return;
          }
          flankPlate(z0, z1, y0, y1, mat);
        });
      };
      spans(r1a, r1b, side > 0 ? 0 : 2);
      spans(r2a, r2b, side > 0 ? 1 : 3);
      // the livery band over the rows' gap: bronze, a little proud of the plates
      auto band = [&](float z0, float z1) {
        const float y0 = 0.9f, y1 = 1.1f, o = 0.12f;
        b.quad(vec3(x + o * f, y0, z0), vec3(x + o * f, y1, z0), vec3(x + o * f, y1, z1), vec3(x + o * f, y0, z1), M_BRONZE, N);
        b.quad(vec3(x, y1, z0), vec3(x + o * f, y1, z0), vec3(x + o * f, y1, z1), vec3(x, y1, z1), M_BRONZE, Y, 1.1f);
        b.quad(vec3(x, y0, z0), vec3(x + o * f, y0, z0), vec3(x + o * f, y0, z1), vec3(x, y0, z1), M_BRONZE, -Y, 0.8f);
        b.quad(vec3(x, y0, z0), vec3(x + o * f, y0, z0), vec3(x + o * f, y1, z0), vec3(x, y1, z0), M_BRONZE, -Z);
        b.quad(vec3(x, y0, z1), vec3(x + o * f, y0, z1), vec3(x + o * f, y1, z1), vec3(x, y1, z1), M_BRONZE, Z);
      };
      if (side < 0) { band(zF + 0.1f, hsZ0 - 0.06f); band(hsZ1 + 0.06f, zE - 0.1f); } else band(zF + 0.1f, zE - 0.1f);
    }
    // the roof: three rows of light plates (the middle row offset), the engine block's two
    const float rx[4] = {-4.05f, -1.36f, 1.36f, 4.05f};
    for (int r = 0; r < 3; r++) {
      const float x0 = rx[r] + (r ? g * 0.5f : 0), x1 = rx[r + 1] - (r < 2 ? g * 0.5f : 0);
      row(-6.1f, zStep - 0.15f, r * 2, [&](float z0, float z1, int) { b.plate(vec3(x0, body.T, z1), X, -Z, Y, x1 - x0, z1 - z0, M_LIGHT); });
      const float ex0 = x0 * 1.04f, ex1 = x1 * 1.04f;
      row(zE + 0.2f, zS - 0.15f, r + 1, [&](float z0, float z1, int) { b.plate(vec3(ex0, eng.T, z1), X, -Z, Y, ex1 - ex0, z1 - z0, M_LIGHT); });
    }
    // the top chines: a row of light plates down each (the roof's edge), the belly: two rows of dark ones
    for (int side : {1, -1}) {
      const float f = (float)side;
      const vec3 Vc = glm::normalize(vec3(f, -1, 0)), Nc = glm::normalize(vec3(f, 1, 0));
      const vec3 top((body.W - body.ct) * f, body.T, 0);
      row(zF + 0.1f, zE - 0.15f, side > 0 ? 3 : 1, [&](float z0, float z1, int) { b.plate(top + Vc * 0.12f + Z * z0, Z, Vc, Nc, z1 - z0, 0.82f, M_LIGHT); });
    }
    for (int r = 0; r < 2; r++) {
      const float x0 = r ? 0.06f : -(body.W - body.cb) + 0.12f, x1 = r ? body.W - body.cb - 0.12f : -0.06f;
      row(zF + 0.15f, zE - 0.15f, r * 3 + 1, [&](float z0, float z1, int) { b.plate(vec3(x0, body.B, z0), X, Z, -Y, x1 - x0, z1 - z0, M_DARK, 0.06f); });
      const float e0 = x0 * (eng.W - eng.cb) / (body.W - body.cb), e1 = x1 * (eng.W - eng.cb) / (body.W - body.cb);
      row(zE + 0.15f, zS - 0.15f, r + 2, [&](float z0, float z1, int) { b.plate(vec3(e0, eng.B, z0), X, Z, -Y, e1 - e0, z1 - z0, M_DARK, 0.06f); });
    }
    // a heat exchanger along the engine roof: a chamfered block, louvres down its sides
    {
      const vec3 c(0, eng.T + 0.08f + 0.25f, 8.8f);
      b.cbox(c, X, Y, Z, vec3(1.25f, 0.25f, 1.9f), 0.12f, M_MID, M_MID, true);
      for (int s : {1, -1}) {
        const float x = 1.25f * s + 0.005f * s;
        b.quad(vec3(x, c.y - 0.12f, c.z - 1.6f), vec3(x, c.y + 0.12f, c.z - 1.6f), vec3(x, c.y + 0.12f, c.z + 1.6f), vec3(x, c.y - 0.12f, c.z + 1.6f), M_LOUVRE, X * (float)s);
      }
      b.plate(vec3(-1.0f, c.y + 0.25f, c.z + 1.5f), X, -Z, Y, 2.0f, 3.0f, M_LIGHT, 0.05f, 0.04f);
    }
    // the step's face: a mid plate across it
    { const vec3 o(-(body.W - body.ct) + 0.3f, body.T + 0.12f, zStep + 0.12f), U = X, V = glm::normalize(vec3(0, 1, 1)), N = glm::normalize(vec3(0, 1, -1));
      b.plate(o, U, V, N, 2 * (body.W - body.ct) - 0.6f, 1.414f - 0.4f, M_MID); }
    // the stern: two dark plates either side of the exhaust plate
    for (int s : {1, -1}) for (int r = 0; r < 2; r++) b.plate(vec3(s > 0 ? 3.3f : -4.75f, r ? 1.5f : -1.45f, zS), X, Y, Z, 1.45f, r ? 2.9f : 2.83f, M_MID);
    // the pillars' fronts and the lower nose's: plates
    for (int s : {1, -1}) {
      b.plate(vec3(s > 0 ? 3.62f : -4.82f, 0.2f, zF), X, Y, -Z, 1.2f, 3.3f, M_LIGHT);
      b.plate(vec3(s > 0 ? 4.05f : -4.82f, -1.5f, zF), X, Y, -Z, 0.77f, 1.4f, M_MID);
    }
    for (int i = 0; i < 3; i++) b.plate(vec3(-3.3f + i * 2.2f + (i ? 0.06f : 0.f), -1.5f, -10.5f), X, Y, -Z, 2.08f, 1.35f, M_MID);
  }

  // ---- the door housing out of the left flank: the thick octagonal frame (light), its bronze inner rim and amber glow,
  // a dark recess round the door itself (the airlock's outer door: its cells z -6..-5, y 0..2, the outer face at x -6.5)
  {
    const float xf = -6.9f, xr = -6.55f, xfr = -7.15f, zc = -5.5f;
    const float y0 = -2.5f, y1 = hsY1, c = 0.25f;
    // the sides: a prism along z from the flank out, its faces fore and aft
    const std::vector<vec2> sec = {{-4.95f, -1.65f}, {-4.95f, y1}, {xf + c, y1}, {xf, y1 - c}, {xf, y0 + c}, {xf + c, y0}, {-4.1f, y0}};
    for (size_t i = 1; i + 1 < sec.size(); i++) {
      const vec2 a = sec[i], d = sec[i + 1];
      if (i == 3) continue;   // (the front: its own, round the frame)
      b.quad(vec3(a, hsZ0), vec3(d, hsZ0), vec3(d, hsZ1), vec3(a, hsZ1), M_MID, vec3((a + d) * 0.5f - vec2(-5.5f, 0.5f), 0), i == 1 ? 1.03f : 1.f);
    }
    for (float zz : {hsZ0, hsZ1}) { std::vector<vec3> P; for (const vec2& p : sec) P.push_back(vec3(p, zz)); b.poly(P, M_MID, Z * (zz > zc ? 1.f : -1.f), 0.95f); }
    // the front round the frame: the rectangle's eight corners paired with the frame's octagon
    auto oct = [&](float hz, float ya, float yb, float k) {
      return std::vector<vec2>{{zc + hz, yb - k}, {zc + hz - k, yb}, {zc - hz + k, yb}, {zc - hz, yb - k}, {zc - hz, ya + k}, {zc - hz + k, ya}, {zc + hz - k, ya}, {zc + hz, ya + k}};
    };
    const float Z0 = hsZ0, Z1 = hsZ1, Y0 = y0 + c, Y1 = y1 - c;   // (its top and bottom edges chamfered, the fore and aft square)
    const std::vector<vec2> rect = {{Z1, Y1}, {Z1, Y1}, {Z0, Y1}, {Z0, Y1}, {Z0, Y0}, {Z0, Y0}, {Z1, Y0}, {Z1, Y0}};
    const std::vector<vec2> Oo = oct(1.75f, -1.05f, 3.3f, 0.7f), Oi = oct(1.0f, -0.05f, 2.6f, 0.42f), Og = oct(1.13f, -0.18f, 2.73f, 0.47f);   // (the aperture's foot level with the deck: the ramp's threshold)
    auto P3 = [&](const std::vector<vec2>& v, float x) { std::vector<vec3> o; for (const vec2& p : v) o.push_back(vec3(x, p.y, p.x)); return o; };
    const vec3 dc(xf, 1.f, zc);
    b.bands(P3(rect, xf), P3(Oo, xf), M_MID, dc + X * 3.f, true);
    b.bands(P3(Oo, xf), P3(Oo, xfr), M_LIGHT, dc - X * 0.1f, true, 1.04f);   // the frame's outer side
    b.bands(P3(Oo, xfr), P3(Og, xfr), M_LIGHT, dc + X * 3.f, true, 1.06f);   // its face
    b.bands(P3(Og, xfr - 0.005f), P3(Oi, xfr - 0.005f), M_GLOW_AMBER, dc + X * 3.f, true);   // the lit rim
    b.bands(P3(Oi, xfr), P3(Oi, xr), M_BRONZE, dc - X * 3.f + vec3(0, 0, 0), true);    // the bronze reveal in to the recess
    {   // (the reveal faces inward: rebuild them facing the door's middle)
      M.quads.erase(M.quads.end() - 8, M.quads.end());
      const auto A = P3(Oi, xfr), Bq = P3(Oi, xr);
      for (size_t i = 0; i < 8; i++) { const size_t j = (i + 1) % 8; b.quad(A[i], A[j], Bq[j], Bq[i], M_BRONZE, vec3(xf, 1.f, zc) - (A[i] + A[j]) * 0.5f); }
    }
    const std::vector<vec2> hole = {{-5.f, 2.f}, {-5.f, 2.f}, {-6.f, 2.f}, {-6.f, 2.f}, {-6.f, 0.f}, {-6.f, 0.f}, {-5.f, 0.f}, {-5.f, 0.f}};
    b.bands(P3(Oi, xr), P3(hole, xr), M_BRONZE, dc + X * 3.f, true, 0.85f);   // (the doorway warm round the door)
    // a grab rail beside the door, a lamp over it, a hazard bar under it
    lpi::Kit K(noTiles(), noSprite());
    K.shaft(vec3(xfr - 0.12f, 0.4f, zc + 1.45f), vec3(xfr - 0.12f, 2.3f, zc + 1.45f), 0.05f, 0.05f, kp(K, M_LIGHT), 6);
    for (float yy : {0.4f, 2.3f}) K.shaft(vec3(xfr, yy, zc + 1.45f), vec3(xfr - 0.12f, yy, zc + 1.45f), 0.035f, 0.035f, kp(K, M_DARK), 4, false, true);
    b.absorb(K);
    b.stud(vec3(xfr, 3.02f, zc), -X, Z, 0.4f, 0.07f, 0.08f, M_GLOW_AMBER);
    b.quad(vec3(xf - 0.01f, -1.75f, Z0 + 0.2f), vec3(xf - 0.01f, -1.45f, Z0 + 0.2f), vec3(xf - 0.01f, -1.45f, Z1 - 0.2f), vec3(xf - 0.01f, -1.75f, Z1 - 0.2f), M_HAZARD, -X);
  }

  // ---- the stacked pods (two a side, the upper further aft), pylons, the fin slab over each pair
  for (int side : {1, -1}) {
    const float f = (float)side, px = 6.75f * f;
    for (int u = 0; u < 2; u++) {
      const float z0 = 5.5f + 0.35f * u, L = 7.6f, y = u ? 3.15f : 0.55f, r = 1.2f;
      const float g1 = z0 + L * 0.55f, g2 = z0 + L * 0.75f, ze = z0 + L;
      b.pod(vec2(px, y), {{z0, 0.95f, M_SEAM}, {z0, r + 0.15f, M_LIGHT}, {z0 + 0.4f, r + 0.15f, M_LIGHT}, {z0 + 0.55f, r, M_LIGHT},
                          {g1 - 0.1f, r, M_DARK}, {g1 + 0.1f, r + 0.02f, M_GLOW_AZURE}, {g2 - 0.1f, r, M_DARK}, {g2 + 0.1f, r + 0.02f, M_GLOW_AZURE},
                          {ze - 1.f, r, M_DARK}, {ze - 1.f, 1.0f, M_DARK}, {ze - 0.5f, 1.0f, M_NOZZLE}, {ze - 0.5f, 0.8f, M_NOZZLE}, {ze - 0.15f, 0.8f, M_NOZZLE},
                          {ze - 0.15f, 0.7f, M_NOZZLE}, {ze, 0.7f, M_GLOW_AZURE}}, M_LOUVRE, M_GLOW_HOT);
    }
    // the pylon between them and the hull, hidden but for its edges
    b.box(vec3(6.0f * f, 1.8f, 8.6f), vec3(0.75f, 1.25f, 2.4f), M_DARK);
    // the cowl: a bevelled slab in the light grey, rising from the engine block's top chine and leaning out over the pods,
    // raked back (the "tail up" line), a dark louvred panel in its outer face
    lpi::Kit K(noTiles(), noSprite());
    const vec3 o(4.85f * f, 4.95f, 6.4f), A = Z, Bv = glm::normalize(vec3(1.67f * f, 1.99f, 1.5f));
    const float h = glm::length(vec3(1.67f, 1.99f, 1.5f)), th = 0.22f;
    std::vector<lpi::Kit::PlatePt> pts = {{{0.f, 0.f}, th, 0.12f, 0.1f}, {{4.4f, 0.f}, th, 0.12f, 0.1f}, {{4.4f, h}, th, 0.12f, 0.1f}, {{1.6f, h}, th, 0.12f, 0.1f}};
    K.plate(o, A, Bv, vec2(2.6f, h * 0.5f), th, pts, kp(K, M_LIGHT), kp(K, M_LIGHT), kp(K, M_MID));
    b.absorb(K);
    {
      vec3 No = glm::normalize(glm::cross(A, Bv)); if (No.y > 0) No = -No;   // (its outer face, looking down and out)
      auto P = [&](float u, float v) { return o + A * u + Bv * v + No * (th + 0.012f); };
      b.quad(P(2.0f, 0.55f), P(3.7f, 0.55f), P(3.7f, 1.75f), P(2.0f, 1.75f), M_SEAM, No);
      b.quad(P(2.1f, 0.65f) + No * 0.004f, P(3.6f, 0.65f) + No * 0.004f, P(3.6f, 1.65f) + No * 0.004f, P(2.1f, 1.65f) + No * 0.004f, M_LOUVRE, No);
    }
    // its nav light at the aft tip: red to port, green to starboard
    const vec3 tip = o + A * 4.25f + Bv * (h - 0.15f);
    b.box(tip, vec3(0.12f, 0.12f, 0.12f), side > 0 ? M_NAV_GREEN : M_NAV_RED);   // (in the open, past the slab's edge)
  }

  // ---- the exhaust plate across the stern over the nozzles, three glowing slots
  {
    const vec3 c(0, 1.0f, zS + 0.5f);
    b.cbox(c, X, Y, Z, vec3(3.0f, 1.5f, 0.5f), 0.18f, M_DARK, M_MID_B, false);
    for (float x : {-2.f, 0.f, 2.f}) {
      const float zz = zS + 1.005f, w = 0.32f, y0 = 0.15f, y1 = 1.85f;
      b.quad(vec3(x - w - 0.1f, y0 - 0.1f, zz), vec3(x + w + 0.1f, y0 - 0.1f, zz), vec3(x + w + 0.1f, y1 + 0.1f, zz), vec3(x - w - 0.1f, y1 + 0.1f, zz), M_SEAM, Z);
      b.quad(vec3(x - w, y0, zz + 0.004f), vec3(x + w, y0, zz + 0.004f), vec3(x + w, y1, zz + 0.004f), vec3(x - w, y1, zz + 0.004f), M_GLOW_AZURE, Z);
      b.quad(vec3(x - 0.08f, y0 + 0.15f, zz + 0.008f), vec3(x + 0.08f, y0 + 0.15f, zz + 0.008f), vec3(x + 0.08f, y1 - 0.15f, zz + 0.008f), vec3(x - 0.08f, y1 - 0.15f, zz + 0.008f), M_GLOW_HOT, Z);
    }
    b.stud(vec3(0, eng.T + 0.08f, zS - 0.3f), Y, X, 0.12f, 0.12f, 0.16f, M_NAV_WHITE);   // the stern light, on a roof plate
  }

  // ---- greebles, in clusters at the joins
  {
    // starboard, where the door is to port: a big louvred vent in a bronze frame, standing proud
    auto vent = [&](float x, float y0, float y1, float z0, float z1) {
      const float f = x > 0 ? 1.f : -1.f, o = 0.22f, fw = 0.12f;
      const vec3 N = X * f;
      b.cbox(vec3(x + o * 0.5f * f, (y0 + y1) * 0.5f, (z0 + z1) * 0.5f), Z, Y, N, vec3((z1 - z0) * 0.5f, (y1 - y0) * 0.5f, o * 0.5f), 0.05f, M_BRONZE, -1, false);
      M.quads.pop_back(); M.quads.pop_back(); M.quads.pop_back();   // (its face is the louvre, set in its frame)
      const float xf = x + o * f;
      b.quad(vec3(xf, y0 + fw, z0 + fw), vec3(xf, y1 - fw, z0 + fw), vec3(xf, y1 - fw, z1 - fw), vec3(xf, y0 + fw, z1 - fw), M_LOUVRE, N);
      b.quad(vec3(xf, y0, z0), vec3(xf, y0 + fw, z0 + fw), vec3(xf, y0 + fw, z1 - fw), vec3(xf, y0, z1), M_BRONZE, N, 0.9f);
      b.quad(vec3(xf, y1, z0), vec3(xf, y1 - fw, z0 + fw), vec3(xf, y1 - fw, z1 - fw), vec3(xf, y1, z1), M_BRONZE, N, 1.1f);
      b.quad(vec3(xf, y0, z0), vec3(xf, y1, z0), vec3(xf, y1 - fw, z0 + fw), vec3(xf, y0 + fw, z0 + fw), M_BRONZE, N);
      b.quad(vec3(xf, y0, z1), vec3(xf, y1, z1), vec3(xf, y1 - fw, z1 - fw), vec3(xf, y0 + fw, z1 - fw), M_BRONZE, N);
    };
    vent(body.W + 0.08f, -0.2f, 1.9f, -6.6f, -4.4f);      // starboard, opposite the door
    vent(-body.W - 0.08f, -1.4f, -0.1f, 2.5f, 4.3f);      // port, under the window at the engine joint
    vent(body.W + 0.08f, -1.4f, -0.1f, 2.5f, 4.3f);       // starboard, the same
    // pipe pairs along the upper row toward the engine joint, two clamps each
    for (int s : {1, -1}) {
      lpi::Kit K(noTiles(), noSprite());
      const float f = (float)s, x = (body.W + 0.2f) * f;
      for (float y : {3.05f, 3.32f}) K.shaft(vec3(x, y, 2.6f), vec3(x, y, 5.5f), 0.08f, 0.08f, kp(K, M_LIGHT), 6, true, true);
      b.absorb(K);
      for (float z : {3.2f, 4.9f}) b.stud(vec3(body.W * f, 3.19f, z), X * f, Z, 0.07f, 0.26f, 0.3f, M_DARK);
    }
    // a hatch with a hazard bar, low on the starboard flank behind the vent
    {
      const float x = body.W + 0.1f;
      b.plate(vec3(x, -1.25f, -2.4f), -Z, Y, X, 1.3f, 1.5f, M_DARK, 0.04f, 0.04f);
      b.quad(vec3(x + 0.045f, 0.0f, -2.5f), vec3(x + 0.045f, 0.12f, -2.5f), vec3(x + 0.045f, 0.12f, -3.6f), vec3(x + 0.045f, 0.0f, -3.6f), M_HAZARD, X);
    }
    // the mast and its dish on the roof, by the step; a sensor dome forward
    {
      lpi::Kit K(noTiles(), noSprite());
      const vec3 base(2.6f, body.T + 0.08f, 3.2f);
      K.shaft(base, base + Y * 1.5f, 0.07f, 0.05f, kp(K, M_LIGHT), 6, false, true);
      std::vector<lpi::Sec> S;
      const vec3 dc = base + Y * 1.35f, dn = glm::normalize(vec3(-0.4f, 0.6f, -0.7f));
      S.push_back(lpi::station(dc, dn, lpi::ngon(8, 0.06f, 0.06f), 0));
      S.push_back(lpi::station(dc + dn * 0.12f, dn, lpi::ngon(8, 0.38f, 0.38f), 1));
      S.push_back(lpi::station(dc + dn * 0.16f, dn, lpi::ngon(8, 0.42f, 0.42f), 1));
      K.loft(S, {kp(K, M_LIGHT), kp(K, M_LIGHT)}, true, true);
      K.ball(base + Y * 1.52f, vec3(0.06f), kp(K, M_NAV_RED), 2, 4);
      {   // a sensor dome forward: a low faceted cap on a collar, open under (it sits on the roof)
        const vec3 c0(-1.8f, body.T + 0.07f, -4.6f);
        K.loft({lpi::station(c0, Y, lpi::ngon(8, 0.46f, 0.46f), 0), lpi::station(c0 + Y * 0.1f, Y, lpi::ngon(8, 0.46f, 0.46f), 0), lpi::station(c0 + Y * 0.22f, Y, lpi::ngon(8, 0.38f, 0.38f), 0.5f),
                lpi::station(c0 + Y * 0.34f, Y, lpi::ngon(8, 0.2f, 0.2f), 1), lpi::station(c0 + Y * 0.37f, Y, lpi::ngon(8, 0.f, 0.f), 1)},
               {kp(K, M_DARK), kp(K, M_LIGHT), kp(K, M_LIGHT), kp(K, M_LIGHT)}, false, false);
      }
      b.absorb(K);
      b.box(base + Y * 0.05f, vec3(0.25f, 0.06f, 0.25f), M_DARK);
    }
    // landing lights under the nose, the belly beacon
    for (float x : {-1.6f, 1.6f}) b.stud(vec3(x, body.B, -9.1f), -Y, X, 0.22f, 0.22f, 0.06f, M_NAV_WHITE, 0.06f);
    b.stud(vec3(0, body.B, 1.5f), -Y, X, 0.18f, 0.18f, 0.08f, M_GLOW_AMBER, 0.05f);
  }

  // ---- gear: three short legs, thick, the belly half a block off the ground; a foot pad with a hazard edge each
  {
    const float gy = body.B - 0.53f;   // the ground under the pads
    auto leg = [&](float x, float z) {
      b.cbox(vec3(x, (body.B + gy + 0.16f) * 0.5f, z), X, Z, -Y, vec3(0.28f, 0.28f, (body.B - gy - 0.16f) * 0.5f + 0.05f), 0.1f, M_DARK, M_DARK, false);
      b.cbox(vec3(x, gy + 0.08f, z), X, Z, Y, vec3(0.75f, 0.5f, 0.08f), 0.15f, M_LIGHT, M_LIGHT);
      b.quad(vec3(x - 0.6f, gy + 0.161f, z + 0.38f), vec3(x + 0.6f, gy + 0.161f, z + 0.38f), vec3(x + 0.6f, gy + 0.161f, z + 0.48f), vec3(x - 0.6f, gy + 0.161f, z + 0.48f), M_HAZARD, Y);
      b.box(vec3(x, gy + 0.08f, z - 0.51f), vec3(0.1f, 0.04f, 0.01f), M_NAV_WHITE);
    };
    leg(0, -9.0f); leg(-3.3f, 8.6f); leg(3.3f, 8.6f);
  }

  // ---- the ramp, let down from the door's sill: a ridged light plate, dark edges, hazard chevrons at its foot
  {
    b.part = P_RAMP;
    const float th = 30.f * PI / 180.f, L = 6.4f, hw = 2.0f, t = 0.2f;   // (4 wide: wider than the door, as the target's)
    const vec3 H(-7.16f, -0.05f, -5.5f);   // (at the frame's face, on the threshold)
    const vec3 dn(-std::cos(th), -std::sin(th), 0), up(-std::sin(th), std::cos(th), 0);
    auto P = [&](float s, float zo, float o) { return H + dn * s + Z * zo + up * o; };
    b.vHint = dn;
    const float bw = 0.25f, hz = 0.5f;
    b.quad(P(0, -hw + bw, 0), P(0, hw - bw, 0), P(L - hz, hw - bw, 0), P(L - hz, -hw + bw, 0), M_TREAD, up);
    b.quad(P(L - hz, -hw + bw, 0), P(L - hz, hw - bw, 0), P(L, hw - bw, 0), P(L, -hw + bw, 0), M_HAZARD, up);
    for (float sgn : {-1.f, 1.f}) {   // the dark borders, a little raised, their inner edge
      const float z0 = sgn * (hw - bw), z1 = sgn * hw;
      b.quad(P(0, z0, 0.04f), P(0, z1, 0.04f), P(L, z1, 0.04f), P(L, z0, 0.04f), M_DARK, up);
      b.quad(P(0, z0, 0), P(0, z0, 0.04f), P(L, z0, 0.04f), P(L, z0, 0), M_DARK, -Z * sgn);
    }
    for (int r = 1; r <= 4; r++) {   // four tread ridges across
      const float s = L * r / 5.f, w = 0.05f, h = 0.05f;
      b.quad(P(s - w, -hw + bw, h), P(s - w, hw - bw, h), P(s + w, hw - bw, h), P(s + w, -hw + bw, h), M_LIGHT, up, 1.1f);
      b.quad(P(s - w, -hw + bw, 0), P(s - w, hw - bw, 0), P(s - w, hw - bw, h), P(s - w, -hw + bw, h), M_LIGHT, -dn, 1.1f);
      b.quad(P(s + w, -hw + bw, 0), P(s + w, hw - bw, 0), P(s + w, hw - bw, h), P(s + w, -hw + bw, h), M_LIGHT, dn, 0.85f);
    }
    b.vHint = vec3(0);
    b.quad(P(0, -hw, -t), P(0, hw, -t), P(L, hw, -t), P(L, -hw, -t), M_DARK, -up);
    for (float sgn : {-1.f, 1.f}) b.quad(P(0, sgn * hw, -t), P(0, sgn * hw, 0.04f), P(L, sgn * hw, 0.04f), P(L, sgn * hw, -t), M_DARK, Z * sgn);
    b.quad(P(L, -hw, -t), P(L, hw, -t), P(L, hw, 0.04f), P(L, -hw, 0.04f), M_DARK, dn);
    b.part = P_BODY;
    M.hinge = H; M.rampAngle = th; M.rampLen = L;
  }

  // ---- into the design's own space (band-local blocks: a cell's low corner at its coordinates)
  const vec3 off(0.5f, D, 0.f);
  M.lo = vec3(1e9f); M.hi = vec3(-1e9f);
  for (Quad& q : M.quads) for (vec3& p : q.p) { p += off; M.lo = glm::min(M.lo, p); M.hi = glm::max(M.hi, p); }
  M.hinge += off;
  M.outerDoor = ivec3(-6, SHIP_DECK_Y, -6);
}

} // namespace

const Model* shipHull(const std::string& design) {
  static std::mutex mu;
  static std::map<std::string, std::unique_ptr<Model>> built;
  std::lock_guard<std::mutex> lk(mu);
  auto it = built.find(design);
  if (it != built.end()) return it->second.get();
  std::unique_ptr<Model> m;
  if (design == "scout") { m = std::make_unique<Model>(); m->design = design; buildScout(*m); }
  const Model* r = m.get();
  built[design] = std::move(m);
  return r;
}

} // namespace dq::hull
