// render/mesh_sites.cpp — the far worlds' sites' shells as low-poly shapes (gen/far_sites.h places them; blocks.json
// "organicShape" site_*): an outpost's dome, a crashed ship's broken hull, a monolith, a relay mast, a drop pod. Their
// plates carry the block's own pack pictures laid on a block to a picture (the pack's density: one picture to a block's
// width, as on the ground beside them), their trim one colour of a picture as the rest of the kit's; lamps and glyphs
// glow. The block's meta turns it (sixteen ways, as gen/far_sites.cpp made its shell cells and set its door).
#include "render/mesh_organic.h"
#include "render/mesh_organic_kit.h"
#include "gen/far_sites.h"
#include "common/noise.h"

namespace dq {

using namespace okit;

namespace {

// a quad with per-corner picture places (the kit's own faces are one texel each)
void faceUV(Plant& P, const vec3 p[4], const vec2 uv[4], bool glow = false) {
  MV v[4];
  const vec3 n = glm::normalize(glm::cross(p[1] - p[0], p[3] - p[0]) + glm::cross(p[2] - p[1], p[0] - p[1]) + vec3(1e-6f));
  for (int k = 0; k < 4; k++) v[3 - k] = {p[k], uv[k], P.L.sk, glow ? 15.f : P.L.bl, glow ? 1.f : shadeOf(-n), (u8)0};
  P.c.quad(P.d, v, P.tile, NORMAL_NONE, glow ? (u8)(Mat::NoRelief | Mat::Emissive) : (u8)Mat::NoRelief);
}
// a plate (the kit's order: p0 p1 along its foot, p2 p3 its top) with its picture laid on it a block to a picture
void texFace(Plant& P, const vec3 p[4], bool glow = false) {
  const int nu = std::clamp((int)std::lround(glm::length(p[1] - p[0])), 1, 12), nv = std::clamp((int)std::lround(glm::length(p[3] - p[0])), 1, 12);
  auto at = [&](float u, float v) { return glm::mix(glm::mix(p[0], p[1], u), glm::mix(p[3], p[2], u), v); };
  constexpr float e = 0.5f / 32.f;
  const vec2 t[4] = {{e, 1 - e}, {1 - e, 1 - e}, {1 - e, e}, {e, e}};
  for (int j = 0; j < nv; j++) for (int i = 0; i < nu; i++) {
    const float u0 = (float)i / nu, u1 = (float)(i + 1) / nu, v0 = (float)j / nv, v1 = (float)(j + 1) / nv;
    const vec3 q[4] = {at(u0, v0), at(u1, v0), at(u1, v1), at(u0, v1)};
    faceUV(P, q, t, glow);
  }
}
void flip(const vec3 p[4], vec3 r[4]) { r[0] = p[1]; r[1] = p[0]; r[2] = p[3]; r[3] = p[2]; }   // (the same plate seen from its back)
void rodK(Plant& P, vec3 a, vec3 b, float r0, float r1, int n, vec2 uv, vec2 uv2) {
  const vec3 A = b - a; const float L = glm::length(A); if (L < 1e-4f) return;
  prism(P, a, A / L, r0, L, 0, n, uv, uv2, uv2, false, r1);
}
void glowBall(Plant& G, const Palette& gp, vec3 c, float r) {   // a lamp: a little faceted ball, lit from inside
  for (int i = 0; i < 3; i++) for (int j = 0; j < 6; j++) {
    auto pt = [&](int ii, int jj) { const float th = 3.14159265f * ii / 3, ph = TAU_F * jj / 6; return c + vec3(std::sin(th) * std::cos(ph), -std::cos(th), std::sin(th) * std::sin(ph)) * r; };
    const vec3 q[4] = {pt(i, j), pt(i, j + 1), pt(i + 1, j + 1), pt(i + 1, j)};
    const vec2 uv = gp.at(0.85f), t[4] = {uv, uv, uv, uv};
    faceUV(G, q, t, true);
  }
}

}  // namespace

bool siteShapeKnown(const std::string& s) { return s == "site_dome" || s == "site_hull" || s == "site_monolith" || s == "site_mast" || s == "site_pod"; }

bool emitSiteShape(MeshCtx& c, std::vector<ChunkVertex>& d, const BlockDef& b, const std::string& shape, int x, int y, int z) {
  if (!siteShapeKnown(shape)) return false;
  const int side = b.faces[0], top = b.faces[2] >= 0 ? b.faces[2] : side, bottom = b.faces[3] >= 0 ? b.faces[3] : side;
  const Lit L{(float)c.skyAt(x, y, z), (float)c.blAt(x, y, z)};
  Plant P{c, d, side, L, (float)y}, T{c, d, top, L, (float)y}, U{c, d, bottom, L, (float)y};
  if (shape == "site_dome") T.L = Lit{std::max(L.sk, 13.f), std::max(L.bl, 14.f)};   // (its inside lit by its lamp, its door and windows)
  const Palette& pal = cachedPalette(c, side);
  const Palette& tpal = cachedPalette(c, top);
  const int wx = c.wx0 + x, wy = c.wy0 + y, wz = c.wz0 + z;
  const PlaceRand R{hash32(wx, wy, wz, 0x5173)};
  const vec3 o(x + 0.5f, (float)y, z + 0.5f), up(0, 1, 0);
  const float a = (c.metaAt(x, y, z) & 15) * (TAU_F / 16.f);
  const vec3 dir(std::cos(a), 0, std::sin(a)), sd(-std::sin(a), 0, std::cos(a));   // (its facing, and its left: gen/far_sites.cpp's)
  const vec2 dark = pal.at(0.06f), dim = pal.at(0.2f), mid = pal.at(0.5f);

  if (shape == "site_dome") {   // an outpost's shelter: a dome of twelve panels a side, its door to its facing, two windows
    constexpr int N = 12;
    const float R0 = FAR_DOME_R, Ri = FAR_DOME_RI;   // (the skins gen/far_sites.h makes solid)
    const float* oy = FAR_DOME_OY; const float* orr = FAR_DOME_OR; const float* iy = FAR_DOME_IY; const float* irr = FAR_DOME_IR;
    auto OP = [&](int row, float ang) { return o + vec3(std::cos(ang) * R0 * orr[row], oy[row], std::sin(ang) * R0 * orr[row]); };
    auto IP = [&](int row, float ang) { return o + vec3(std::cos(ang) * Ri * irr[row], iy[row] + 0.01f, std::sin(ang) * Ri * irr[row]); };
    for (int k = 0; k < N; k++) {
      const float a0 = a + (k - 0.5f) * TAU_F / N, a1 = a + (k + 0.5f) * TAU_F / N;
      for (int row = 0; row < 4; row++) {
        if (k == 0 && row == 0) continue;   // (the door)
        const vec3 q[4] = {OP(row, a0), OP(row, a1), OP(row + 1, a1), OP(row + 1, a0)};
        texFace((k == 3 || k == 9) && row == 1 ? U : P, q);
        const vec3 qi[4] = {IP(row, a1), IP(row, a0), IP(row + 1, a0), IP(row + 1, a1)};
        texFace(T, qi);
      }
      if (k != 0) {   // its skirt
        const vec3 s[4] = {o + vec3(std::cos(a0), 0, std::sin(a0)) * (R0 + 0.3f) + vec3(0, -0.05f, 0), o + vec3(std::cos(a1), 0, std::sin(a1)) * (R0 + 0.3f) + vec3(0, -0.05f, 0),
                           o + vec3(std::cos(a1) * R0, 0.35f, std::sin(a1) * R0), o + vec3(std::cos(a0) * R0, 0.35f, std::sin(a0) * R0)};
        P.face(s, dim, false);
      }
    }
    {   // the door's frame: its jambs and lintel, both faces
      const float a0 = a - 0.5f * TAU_F / N, a1 = a + 0.5f * TAU_F / N;
      for (float aa : {a0, a1}) {
        const vec3 j[4] = {IP(0, aa), OP(0, aa), OP(1, aa), IP(1, aa)}; vec3 r[4]; flip(j, r);
        P.face(j, dim, false); P.face(r, dim, false);
      }
      const vec3 l[4] = {IP(1, a0), OP(1, a0), OP(1, a1), IP(1, a1)}; vec3 r[4]; flip(l, r);
      P.face(l, dim, false); P.face(r, dim, false);
      const vec3 m[4] = {OP(1, a0) + vec3(0, 0.12f, 0) + dir * 0.25f, OP(1, a1) + vec3(0, 0.12f, 0) + dir * 0.25f, OP(1, a1) + vec3(0, 0.3f, 0), OP(1, a0) + vec3(0, 0.3f, 0)};
      vec3 mr[4]; flip(m, mr); P.face(m, mid, false); P.face(mr, dim, false);   // (a little hood over it)
    }
    {   // its light strip round the inside, over head height, broken at the door: the shelter's own glow
      Plant G{c, d, top, L, (float)y};
      const vec2 uv = tpal.at(0.97f), tt[4] = {uv, uv, uv, uv};
      auto S = [&](float ang, float yy) { const float r = Ri * (1 - 0.18f * yy / FAR_DOME_IY[1]) - 0.05f; return o + vec3(std::cos(ang) * r, yy, std::sin(ang) * r); };
      for (int k = 1; k < N; k++) {
        const float a0 = a + (k - 0.5f) * TAU_F / N + 0.04f, a1 = a + (k + 0.5f) * TAU_F / N - 0.04f;
        const vec3 q[4] = {S(a1, 1.86f), S(a0, 1.86f), S(a0, 1.98f), S(a1, 1.98f)};
        faceUV(G, q, tt, true);
      }
    }
    rodK(P, o + vec3(0, FAR_DOME_H - 0.05f, 0), o + vec3(0, FAR_DOME_H + 1.3f, 0), 0.05f, 0.04f, 4, mid, dim);   // its aerial
    Plant G{c, d, top, L, (float)y};
    glowBall(G, tpal, o + vec3(0, FAR_DOME_H + 1.4f, 0), 0.11f);
    return true;
  }

  if (shape == "site_hull") {   // a crashed ship: its hull of eight sides along its length, nose in the ground, torn open behind
    constexpr int N = 8, S = 7;
    const float ts[S] = {5.6f, 4.6f, 3.2f, 1.0f, -1.5f, -3.6f, -5.4f};
    const float roll = FAR_HULL_ROLL;
    auto HP = [&](int i, int k, float grow = 1) {
      k %= N;
      float t = ts[i], w = farHullHalfWidth(t) * grow;
      if (i == S - 1) { t += (R(10 + k) - 0.5f) * 0.9f; w *= 0.82f + 0.22f * R(20 + k); }   // (its torn end)
      const float th = TAU_F * k / N, cs = std::cos(th), sn = std::sin(th) * FAR_HULL_SQUASH;
      const float s2 = cs * std::cos(roll) - sn * std::sin(roll), u2 = cs * std::sin(roll) + sn * std::cos(roll);
      return o + dir * t + up * farHullMidY(t) + (sd * s2 + up * u2) * w;
    };
    for (int i = 0; i + 1 < S; i++) for (int k = 0; k < N; k++) {
      const vec3 q[4] = {HP(i + 1, k), HP(i + 1, k + 1), HP(i, k + 1), HP(i, k)};
      texFace(P, q);
      vec3 inn[4]; flip(q, inn);
      P.face(inn, i >= S - 3 ? dim : dark, false);   // (its inside: dark, darker further in)
    }
    const vec3 tip = o + dir * 5.95f + up * farHullMidY(5.95f);
    for (int k = 0; k < N; k++) { const vec3 q[4] = {HP(0, k), HP(0, k + 1), tip, tip}; P.face(q, mid, false); }
    for (int k = 1; k <= 2; k++) {   // its canopy, over the top behind the nose
      const vec3 q[4] = {HP(2, k, 1.04f), HP(2, k + 1, 1.04f), HP(1, k + 1, 1.04f), HP(1, k, 1.04f)};
      texFace(U, q);
    }
    {   // a wing on its low side, driven into the ground; the other snapped off short
      const vec3 lo = glm::normalize(-sd * std::cos(roll) - up * std::sin(roll)) * farHullHalfWidth(-0.2f);
      const vec3 r0 = o + dir * 0.9f + up * farHullMidY(0.9f) + lo, r1 = o + dir * -1.6f + up * farHullMidY(-1.6f) + lo;
      const vec3 out = glm::normalize(-sd * 1.f - up * 0.42f) * 3.1f;
      const vec3 w[4] = {r1, r0, r0 + out + dir * -0.6f, r1 + out + dir * 0.2f};
      vec3 wr[4]; flip(w, wr); texFace(P, w); texFace(P, wr);
      const vec3 hi = glm::normalize(sd * std::cos(roll) + up * std::sin(roll)) * farHullHalfWidth(-0.2f);
      const vec3 s0 = o + dir * 0.6f + up * farHullMidY(0.6f) + hi, s1 = o + dir * -1.2f + up * farHullMidY(-1.2f) + hi;
      const vec3 so = glm::normalize(sd + up * 0.15f) * 0.9f;
      const vec3 st[4] = {s0, s1, s1 + so + dir * 0.3f, s0 + so + dir * -0.4f};
      vec3 sr[4]; flip(st, sr); texFace(P, st); texFace(P, sr);
    }
    {   // its engine on its back, its nozzle black
      const vec3 e0 = o + dir * -3.2f + up * (farHullMidY(-3.2f) + farHullHalfWidth(-3.2f) * FAR_HULL_SQUASH * 0.95f) + sd * 0.25f;
      prism(P, e0, -dir, 0.48f, 2.6f, 0, 6, mid, dim, dim, false, 0.42f);
      const vec3 e1 = e0 - dir * 2.6f;
      for (int k = 0; k < 6; k++) {
        vec3 U1, W1; frame(-dir, U1, W1);
        const float q0 = TAU_F * k / 6, q1 = TAU_F * (k + 1) / 6;
        const vec3 f[4] = {e1 + (U1 * std::cos(q0) + W1 * std::sin(q0)) * 0.42f, e1 + (U1 * std::cos(q1) + W1 * std::sin(q1)) * 0.42f, e1 - dir * 0.2f, e1 - dir * 0.2f};
        P.face(f, dark, false);
      }
    }
    return true;
  }

  if (shape == "site_monolith") {   // a carved obelisk: a tapering shaft, its corners cut, a sunk panel front and back carved
    // in rows of glyphs (dark marks till a hand wakes them, then lit: its meta's 16, sim/far_sites.cpp), a capstone point,
    // on two cracked steps; its shape the one gen/far_sites.h makes solid
    const bool awake = (c.metaAt(x, y, z) & 16) != 0;
    const float Hs = FAR_MONO_SHAFT, cut = 0.11f;
    auto ring8 = [&](float yy, float k, vec3 r8[8]) {
      const float T = farMonoHalfThick(std::min(yy, Hs)) * k, W = farMonoHalfWide(std::min(yy, Hs)) * k, cc = cut * k;
      const vec2 P8[8] = {{T, W - cc}, {T - cc, W}, {-(T - cc), W}, {-T, W - cc}, {-T, -(W - cc)}, {-(T - cc), -W}, {T - cc, -W}, {T, -(W - cc)}};
      for (int i = 0; i < 8; i++) r8[i] = o + dir * P8[i].x + sd * P8[i].y + up * yy;
    };
    const float yb = 0.75f, yt = Hs - 0.55f, dep = 0.07f;
    auto pw = [&](float yy) { return farMonoHalfWide(yy) * 0.6f; };
    auto fw = [&](float yy) { return farMonoHalfWide(yy) - cut; };
    // a point on the front (sg 1) or back (sg -1) face: across it l, up it yy, sunk into it by in
    auto F = [&](float sg, float l, float yy, float in) { return o + dir * (sg * (farMonoHalfThick(yy) - in)) + sd * l + up * yy; };
    auto plate = [&](Plant& Pl, float sg, float l0, float l1, float y0, float y1, float in, bool tex, vec2 uv, float w0 = -1, float w1 = -1) {
      // (l0..l1 across at its foot; w0..w1 at its top when it narrows with the shaft; the face's own turn: seen from outside)
      if (w0 < 0) { w0 = l0; w1 = l1; }
      const float a0 = sg > 0 ? l0 : l1, a1 = sg > 0 ? l1 : l0, b0 = sg > 0 ? w0 : w1, b1 = sg > 0 ? w1 : w0;
      const vec3 q[4] = {F(sg, a0, y0, in), F(sg, a1, y0, in), F(sg, b1, y1, in), F(sg, b0, y1, in)};
      if (tex) texFace(Pl, q); else Pl.face(q, uv, false);
    };
    {   // the shaft's sides: the six that aren't its faces whole, its faces in pieces round their panels
      vec3 b8[8], t8[8]; ring8(FAR_MONO_FOOT, 1, b8); ring8(Hs, 1, t8);
      for (int i = 0; i < 8; i++) {
        if (i == 7 || i == 3) continue;
        const vec3 q[4] = {b8[i], b8[(i + 1) % 8], t8[(i + 1) % 8], t8[i]};
        texFace(P, q);
      }
      for (float sg : {1.f, -1.f}) {
        plate(P, sg, -fw(FAR_MONO_FOOT), fw(FAR_MONO_FOOT), FAR_MONO_FOOT, yb, 0, true, mid, -fw(yb), fw(yb));
        plate(P, sg, -fw(yt), fw(yt), yt, Hs, 0, true, mid, -fw(Hs), fw(Hs));
        plate(P, sg, -fw(yb), -pw(yb), yb, yt, 0, true, mid, -fw(yt), -pw(yt));
        plate(P, sg, pw(yb), fw(yb), yb, yt, 0, true, mid, pw(yt), fw(yt));
        plate(P, sg, -pw(yb), pw(yb), yb, yt, dep, true, mid, -pw(yt), pw(yt));   // (the sunk panel)
        for (float side : {-1.f, 1.f}) {   // (its sides, cut in: both faces, they're thin)
          const vec3 w4[4] = {F(sg, side * pw(yb), yb, 0), F(sg, side * pw(yb), yb, dep), F(sg, side * pw(yt), yt, dep), F(sg, side * pw(yt), yt, 0)};
          vec3 wr[4]; flip(w4, wr); P.face(w4, dim, false); P.face(wr, dim, false);
        }
        for (float yy : {yb, yt}) {
          const vec3 w4[4] = {F(sg, -pw(yy), yy, 0), F(sg, pw(yy), yy, 0), F(sg, pw(yy), yy, dep), F(sg, -pw(yy), yy, dep)};
          vec3 wr[4]; flip(w4, wr); P.face(w4, dark, false); P.face(wr, dark, false);
        }
        // its glyphs: three columns of marks down the panel, each a stroke or three (bars, posts, dots), its own by its place
        Plant G{c, d, top, L, (float)y};
        const vec2 lit = tpal.vivid, dull = tpal.at(0.12f), tt[4] = {lit, lit, lit, lit};   // (lit: its picture's most vivid colour)
        int g = 0;
        for (float yy = yb + 0.3f; yy < yt - 0.2f; yy += 0.42f) for (int col = -1; col <= 1; col++, g++) {
          const float cx = col * pw(yy) * 0.62f, in = dep - 0.012f;
          const int strokes = 1 + (int)(R(200 + g) * 3);
          for (int k = 0; k < strokes; k++) {
            const float kind = R(300 + g * 4 + k), ox = (R(400 + g * 4 + k) - 0.5f) * 0.12f, oy = (R(500 + g * 4 + k) - 0.5f) * 0.18f;
            const float hw = kind < 0.45f ? 0.09f : kind < 0.85f ? 0.022f : 0.035f, hh = kind < 0.45f ? 0.022f : kind < 0.85f ? 0.12f : 0.035f;
            const float l0 = cx + ox - hw, l1 = cx + ox + hw, y0 = yy + oy - hh, y1 = yy + oy + hh;
            const float a0 = sg > 0 ? l0 : l1, a1 = sg > 0 ? l1 : l0;
            const vec3 q[4] = {F(sg, a0, y0, in), F(sg, a1, y0, in), F(sg, a1, y1, in), F(sg, a0, y1, in)};
            if (awake) faceUV(G, q, tt, true); else P.face(q, dull, false);
          }
        }
      }
    }
    {   // its capstone: a point over the shaft, lit at its tip when it's awake
      vec3 t8[8]; ring8(Hs, 1, t8);
      const vec3 apex = o + up * (Hs + FAR_MONO_CAP);
      for (int i = 0; i < 8; i++) { const vec3 q[4] = {t8[i], t8[(i + 1) % 8], apex, apex}; P.face(q, i & 1 ? dim : mid, false); }
      if (awake) { Plant G{c, d, top, L, (float)y}; glowBall(G, tpal, apex + up * 0.05f, 0.09f); }
    }
    for (int step = 0; step < 2; step++) {   // its steps, cracked and sunk on one side (as gen/far_sites.h's)
      const float w = 1.6f - step * 0.45f, tk = 1.05f - step * 0.3f, y0 = -0.2f + step * 0.32f, y1 = step ? 0.44f : 0.12f;
      vec3 sb[4], st[4];
      const vec2 cn[4] = {{tk, w}, {-tk, w}, {-tk, -w}, {tk, -w}};
      for (int k = 0; k < 4; k++) { sb[k] = o + dir * cn[k].x + sd * cn[k].y + up * y0; st[k] = o + dir * cn[k].x * 0.97f + sd * cn[k].y * 0.97f + up * (y1 - (k == 2 ? 0.1f : 0)); }
      for (int k = 0; k < 4; k++) { const vec3 q[4] = {sb[k], sb[(k + 1) % 4], st[(k + 1) % 4], st[k]}; texFace(U, q); }
      const vec3 q[4] = {st[0], st[1], st[2], st[3]}; texFace(U, q);
    }
    return true;
  }

  if (shape == "site_mast") {   // a relay mast: three legs closing to its top, braced, a dish to its facing, its lamp
    const float Hm = 7.2f;
    vec3 base[3], peak[3];
    for (int k = 0; k < 3; k++) {
      const float b2 = a + TAU_F * k / 3 + 0.5f;
      base[k] = o + vec3(std::cos(b2), 0, std::sin(b2)) * 1.0f - up * 0.1f;
      peak[k] = o + vec3(std::cos(b2), 0, std::sin(b2)) * 0.22f + up * Hm;
      rodK(P, base[k], peak[k], 0.07f, 0.05f, 4, mid, dim);
    }
    for (int lvl = 1; lvl <= 4; lvl++) {
      const float f0 = lvl / 5.f, f1 = (lvl - 0.5f) / 5.f;
      for (int k = 0; k < 3; k++) {
        const vec3 p0 = glm::mix(base[k], peak[k], f0), p1 = glm::mix(base[(k + 1) % 3], peak[(k + 1) % 3], f0), p2 = glm::mix(base[(k + 1) % 3], peak[(k + 1) % 3], f1);
        rodK(P, p0, p1, 0.035f, 0.035f, 3, dim, dim);
        rodK(P, p0, p2, 0.03f, 0.03f, 3, dim, dim);
      }
    }
    {   // the dish: a shallow bowl on an arm, its face to the facing
      const vec3 cc = o + up * 5.3f + dir * 0.55f;
      rodK(P, o + up * 5.3f, cc, 0.05f, 0.05f, 4, dim, dim);
      constexpr int M = 10;
      for (int k = 0; k < M; k++) {
        const float p0 = TAU_F * k / M, p1 = TAU_F * (k + 1) / M;
        const vec3 r0 = cc + dir * 0.32f + (sd * std::cos(p0) + up * std::sin(p0)) * 0.95f, r1 = cc + dir * 0.32f + (sd * std::cos(p1) + up * std::sin(p1)) * 0.95f;
        const vec3 q[4] = {cc, r0, r1, r1}; vec3 qr[4] = {r0, cc, r1, r1};
        texFace(P, q); P.face(qr, mid, false);
      }
      rodK(P, cc, cc + dir * 0.85f, 0.025f, 0.02f, 3, dim, dim);
    }
    rodK(P, o + up * (Hm - 0.05f), o + up * (Hm + 0.45f), 0.08f, 0.06f, 5, mid, dim);
    Plant G{c, d, top, L, (float)y};
    glowBall(G, tpal, o + up * (Hm + 0.62f), 0.2f);
    return true;
  }

  if (shape == "site_pod") {   // a supply pod: a capsule come down at a slant, sunk in, its hatch blown open to its facing
    const vec3 A = glm::normalize(up * std::cos(0.3f) - dir * std::sin(0.3f));
    vec3 Ua, Wa; frame(A, Ua, Wa);
    const float th0 = std::atan2(glm::dot(dir, Wa), glm::dot(dir, Ua));
    constexpr int N = 10;
    const vec3 b0 = o - up * 0.35f;
    const float ys[5] = {-0.5f, 0.0f, 1.55f, 2.3f, 2.55f}, rs[5] = {0.35f, 1.0f, 1.0f, 0.45f, 0.0f};
    auto PP = [&](int row, int k) { const float t = th0 + (k - 0.5f) * TAU_F / N; return b0 + A * ys[row] + (Ua * std::cos(t) + Wa * std::sin(t)) * rs[row]; };
    for (int k = 0; k < N; k++) for (int row = 0; row < 4; row++) {
      if (k == 0 && row == 1) continue;   // (the hatch)
      const vec3 q[4] = {PP(row, k), PP(row, k + 1), PP(row + 1, k + 1), PP(row + 1, k)};
      if (row == 2) texFace(T, q); else if (row == 1) texFace(P, q); else P.face(q, row == 0 ? dim : mid, false);
      if (row == 1) { const vec3 r[4] = {PP(row, k + 1), PP(row, k), PP(row + 1, k), PP(row + 1, k + 1)}; P.face(r, dark, false); }
    }
    {   // its hatch, lying where it was thrown
      const vec3 h0 = o + dir * 1.7f + sd * -0.45f + up * 0.04f, h1 = h0 + sd * 0.95f, h2 = h1 + dir * 1.3f + up * 0.12f, h3 = h0 + dir * 1.3f + up * 0.12f;
      const vec3 q[4] = {h0, h1, h2, h3}; vec3 r[4]; flip(q, r); texFace(P, r); P.face(q, dim, false);
    }
    for (int f = 0; f < 3; f++) {   // three fins at its foot
      const float t = th0 + TAU_F * (f + 0.5f) / 3;
      const vec3 rd = Ua * std::cos(t) + Wa * std::sin(t);
      const vec3 q[4] = {b0 + A * 0.1f + rd * 0.95f, b0 + A * 1.2f + rd * 0.95f, b0 + A * 0.9f + rd * 1.45f, b0 + A * 0.05f + rd * 1.5f};
      vec3 r[4]; flip(q, r); P.face(q, mid, false); P.face(r, dim, false);
    }
    return true;
  }
  return false;
}

}  // namespace dq
