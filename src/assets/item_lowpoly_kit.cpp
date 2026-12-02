// assets/item_lowpoly_kit.cpp — see item_lowpoly_kit.h: the shapes, the picture they are painted from (an atlas of the
// item's picture at a few brightnesses and the tile patches some parts take), a mixed tool's recolouring and its gem, and
// the finished model in the voxel vertex (face 6: painted from the atlas texel for texel, face 7: one colour).
#include "assets/item_lowpoly_kit.h"
#include "assets/item_build.h"
#include "assets/tileset.h"
#include "assets/char_lowpoly.h"
#include "core/tool_parts.h"
#include <cmath>
#include <algorithm>

namespace dq::lpi {

namespace {
constexpr float GRID = 1.f / 512.f;   // model units a grid unit: fine enough for a blade's bevel (the voxel models' 1/32 x 16)
constexpr int ATLAS_MAX = 128;        // the voxel vertex holds a place in its picture up to 128 texels (voxelPackUV)
float lumOf(u32 c) { return ((c & 255) * 0.299f + ((c >> 8) & 255) * 0.587f + ((c >> 16) & 255) * 0.114f) / 255.f; }
u32 mulCol(u32 c, float k) {
  return voxRGBA((int)std::lround(std::min(255.f, (c & 255) * k)), (int)std::lround(std::min(255.f, ((c >> 8) & 255) * k)), (int)std::lround(std::min(255.f, ((c >> 16) & 255) * k)), (u8)(c >> 24));
}
u32 rgbK(vec3 rgb, float k) { return voxRGBA((int)std::lround(std::min(255.f, rgb.x * 255 * k)), (int)std::lround(std::min(255.f, rgb.y * 255 * k)), (int)std::lround(std::min(255.f, rgb.z * 255 * k))); }
// brightness: a band of the picture for each step up (the voxel models' parts brighten at most to 1.12); darker by the
// vertex's shade (0.55 .. 1: voxel.glsl's ao)
float bandK(float k) { return k < 1.03f ? 1.f : k < 1.09f ? 1.06f : 1.12f; }
int shadeOf(float k) { return k >= 0.97f ? 3 : clampv((int)std::lround((k - 0.55f) / 0.15f), 0, 3); }
u32 clumpHash(int x, int y, int z) { return (u32)(x >> 1) * 73856093u ^ (u32)(y >> 1) * 19349663u ^ (u32)(z >> 1) * 83492791u; }
bool inTri2(vec2 p, vec2 a, vec2 b, vec2 c) {
  auto cr = [](vec2 o, vec2 x, vec2 y) { return (x.x - o.x) * (y.y - o.y) - (x.y - o.y) * (y.x - o.x); };
  const float d1 = cr(a, b, p), d2 = cr(b, c, p), d3 = cr(c, a, p);
  const bool neg = d1 < 0 || d2 < 0 || d3 < 0, pos = d1 > 0 || d2 > 0 || d3 > 0;
  return !(neg && pos);
}
} // namespace

bool stickBrown(u32 c) {
  const float r = (c & 255) / 255.f, gg = ((c >> 8) & 255) / 255.f, b = ((c >> 16) & 255) / 255.f;
  const float mx = std::max({r, gg, b}), mn = std::min({r, gg, b}), sat = mx > 0 ? (mx - mn) / mx : 0;
  float hue = 0;
  if (mx > mn) { if (mx == r) hue = std::fmod((gg - b) / (mx - mn), 6.f) / 6.f; else if (mx == gg) hue = ((b - r) / (mx - mn) + 2) / 6.f; else hue = ((r - gg) / (mx - mn) + 4) / 6.f; if (hue < 0) hue += 1; }
  return hue > 0.02f && hue < 0.16f && sat > 0.22f && mx < 0.85f;
}

std::vector<vec2> ngon(int n, float ra, float rd, float phase) {
  std::vector<vec2> v((size_t)n);
  for (int i = 0; i < n; i++) { const float a = phase + TAU * i / n; v[(size_t)i] = vec2(std::cos(a) * ra, std::sin(a) * rd); }
  return v;
}
std::vector<vec2> scaled(const std::vector<vec2>& s, float ka, float kd) { std::vector<vec2> o(s); for (auto& p : o) { p.x *= ka; p.y *= kd; } return o; }

Sec station(vec3 c, vec3 tangent, std::vector<vec2> pts, float t, vec3 ref) {
  Sec s; s.c = c; s.pts = std::move(pts); s.t = t;
  const vec3 T = glm::normalize(tangent);
  vec3 a = glm::cross(ref, T);
  if (glm::dot(a, a) < 1e-8f) a = glm::cross(vec3(0, 1, 0), T);
  if (glm::dot(a, a) < 1e-8f) a = glm::cross(vec3(1, 0, 0), T);
  s.a = glm::normalize(a);
  s.d = glm::normalize(glm::cross(T, s.a));
  return s;
}

int Kit::paint(const Paint& p) {
  for (size_t i = 0; i < paints.size(); i++) if (paints[i] == p) return (int)i;
  paints.push_back(p);
  return (int)paints.size() - 1;
}

void Kit::quad(vec3 a, vec3 b, vec3 c, vec3 d, int pt, vec3 hint, vec2 sa, vec2 sb, vec2 sc, vec2 sd) {
  const vec3 n = glm::cross(b - a, c - a) + glm::cross(c - a, d - a);
  if (glm::dot(n, n) < 1e-14f) return;
  LQuad q; q.paint = pt; q.group = group;
  const LVert v[4] = {{a, sa}, {b, sb}, {c, sc}, {d, sd}};
  if (glm::dot(n, hint) < 0) { q.v[0] = v[0]; q.v[1] = v[3]; q.v[2] = v[2]; q.v[3] = v[1]; }
  else for (int k = 0; k < 4; k++) q.v[k] = v[k];
  quads.push_back(q);
}

void Kit::loft(const std::vector<Sec>& S, const std::vector<int>& segPaint, bool cap0, bool cap1) {
  if (S.size() < 2) return;
  const size_t n = S[0].pts.size();
  if (n < 2) return;
  auto P = [&](size_t i, size_t j) { const Sec& s = S[i]; const vec2 q = s.pts[j % n]; return s.c + s.a * q.x + s.d * q.y; };
  auto ctr = [&](size_t i) { vec3 c(0); for (size_t j = 0; j < n; j++) c += P(i, j); return c / (float)n; };
  auto segP = [&](size_t i) { return segPaint.empty() ? paint(pic()) : segPaint[std::min(i, segPaint.size() - 1)]; };
  auto point = [&](size_t i) { for (size_t j = 1; j < n; j++) if (glm::length(S[i].pts[j] - S[i].pts[0]) > 1e-5f) return false; return true; };
  for (size_t i = 0; i + 1 < S.size(); i++) {
    const vec3 mid = (ctr(i) + ctr(i + 1)) * 0.5f;
    const int pt = segP(i);
    for (size_t j = 0; j < n; j++) {
      const vec3 a = P(i, j), b = P(i, j + 1), c = P(i + 1, j + 1), d = P(i + 1, j);
      const vec2 sa((float)j / n, S[i].t), sb((float)(j + 1) / n, S[i].t), sc((float)(j + 1) / n, S[i + 1].t), sd((float)j / n, S[i + 1].t);
      const vec3 hint = (a + b + c + d) * 0.25f - mid;
      if (glm::length(a - b) < 1e-6f) quad(a, c, d, d, pt, hint, sa, sc, sd, sd);
      else if (glm::length(c - d) < 1e-6f) quad(a, b, c, c, pt, hint, sa, sb, sc, sc);
      else quad(a, b, c, d, pt, hint, sa, sb, sc, sd);
    }
  }
  auto cap = [&](size_t i, vec3 out, int pt) {
    if (point(i)) return;
    const vec3 c = ctr(i);
    for (size_t j = 0; j < n; j++) quad(c, P(i, j), P(i, j + 1), P(i, j + 1), pt, out, vec2(0.5f, S[i].t), vec2((float)j / n, S[i].t), vec2((float)(j + 1) / n, S[i].t), vec2((float)(j + 1) / n, S[i].t));
  };
  if (cap0) cap(0, ctr(0) - ctr(1), segP(0));
  if (cap1) cap(S.size() - 1, ctr(S.size() - 1) - ctr(S.size() - 2), segP(S.size() - 2));
}

void Kit::shaft(vec3 a, vec3 b, float r0, float r1, int pt, int n, bool cap0, bool cap1, float rd0, float rd1, float phase) {
  const vec3 T = b - a;
  if (glm::length(T) < 1e-6f) return;
  loft({station(a, T, ngon(n, r0, rd0 > 0 ? rd0 : r0, phase), 0), station(b, T, ngon(n, r1, rd1 > 0 ? rd1 : r1, phase), 1)}, {pt}, cap0, cap1);
}

void Kit::plate(vec3 o, vec3 A, vec3 B, vec2 m, float tm, const std::vector<PlatePt>& pts, int facePaint, int bevelPaint, int rimPaint) {
  const size_t n = pts.size();
  if (n < 3) return;
  const vec3 N = glm::normalize(glm::cross(A, B));
  auto at = [&](vec2 p) { return o + A * p.x + B * p.y; };
  std::vector<vec3> Qf(n), Qb(n), Of(n), Ob(n);
  for (size_t i = 0; i < n; i++) {
    const PlatePt& q = pts[i];
    const vec2 to = m - q.p; const float L = glm::length(to);
    const vec2 in = L > 1e-6f ? q.p + to / L * std::min(q.b, L * 0.85f) : q.p;
    Qf[i] = at(in) + N * q.t; Qb[i] = at(in) - N * q.t;
    Of[i] = at(q.p) + N * q.e; Ob[i] = at(q.p) - N * q.e;
  }
  const vec3 Mf = at(m) + N * tm, Mb = at(m) - N * tm;
  for (size_t i = 0; i < n; i++) {
    const size_t k = (i + 1) % n;
    const vec2 em = (pts[i].p + pts[k].p) * 0.5f;
    vec2 en(pts[k].p.y - pts[i].p.y, -(pts[k].p.x - pts[i].p.x));   // the edge's normal in the plane, away from the middle
    if (glm::dot(en, em - m) < 0) en = -en;
    const vec3 out = glm::normalize(A * en.x + B * en.y + N * 1e-4f);
    quad(Mf, Qf[i], Qf[k], Qf[k], facePaint, N);
    quad(Mb, Qb[i], Qb[k], Qb[k], facePaint, -N);
    const int bp = pts[i].edgePaint >= 0 ? pts[i].edgePaint : bevelPaint;
    quad(Qf[i], Of[i], Of[k], Qf[k], bp, N * 0.5f + out);
    quad(Qb[i], Ob[i], Ob[k], Qb[k], bp, -N * 0.5f + out);
    if (pts[i].e > 1e-5f || pts[k].e > 1e-5f) quad(Of[i], Of[k], Ob[k], Ob[i], rimPaint, out);
  }
}

void Kit::ball(vec3 c, vec3 r, int pt, int rings, int segs, vec3 up) {
  up = glm::normalize(up);
  vec3 a = glm::cross(up, vec3(0, 0, 1)); if (glm::dot(a, a) < 1e-6f) a = glm::cross(up, vec3(1, 0, 0));
  a = glm::normalize(a); const vec3 d = glm::cross(a, up);
  std::vector<Sec> S;
  for (int i = 0; i <= rings; i++) {
    const float th = PI * i / rings, ry = -std::cos(th), rr = std::sin(th);
    Sec s; s.c = c + up * (ry * r.y); s.a = a; s.d = d; s.t = (float)i / rings;
    s.pts = rr < 1e-4f ? std::vector<vec2>((size_t)segs, vec2(0)) : ngon(segs, rr * r.x, rr * r.z, (i & 1) ? PI / segs : 0);
    S.push_back(s);
  }
  loft(S, {pt}, false, false);
}

void Kit::box(vec3 c, vec3 U, vec3 V, vec3 W, vec3 h, float ch, int pt, int endPaint) {
  ch = std::min({ch, h.x * 0.45f, h.y * 0.45f, h.z * 0.45f});
  auto oct = [&](float hu, float hv, float k) {
    return std::vector<vec2>{{hu, hv - k}, {hu - k, hv}, {-hu + k, hv}, {-hu, hv - k}, {-hu, -hv + k}, {-hu + k, -hv}, {hu - k, -hv}, {hu, -hv + k}};
  };
  auto st = [&](float w, std::vector<vec2> p, float t) { Sec s; s.c = c + W * w; s.a = U; s.d = V; s.pts = std::move(p); s.t = t; return s; };
  const int ep = endPaint >= 0 ? endPaint : pt;
  loft({st(-h.z, oct(h.x - ch, h.y - ch, ch * 0.6f), 0), st(-h.z + ch, oct(h.x, h.y, ch), 0.1f), st(h.z - ch, oct(h.x, h.y, ch), 0.9f), st(h.z, oct(h.x - ch, h.y - ch, ch * 0.6f), 1)}, {ep, pt, ep}, true, true);
}

void Kit::cabochon(vec3 c, vec3 n, float r, float h, u32 col, bool glow) {
  n = glm::normalize(n);
  vec3 a = glm::cross(n, vec3(0, 1, 0)); if (glm::dot(a, a) < 1e-6f) a = glm::cross(n, vec3(1, 0, 0));
  a = glm::normalize(a); const vec3 b = glm::cross(n, a);
  const u32 seat = mulCol(col, 0.8f), crown = mulCol(col, 1.0f), table = mulCol(col, 1.2f);
  auto P = [&](u32 cc) { return paint(glow ? glowP(cc) : flatP(cc)); };
  auto st = [&](float rr, float hh, float ph) { Sec s; s.c = c + n * hh; s.a = a; s.d = b; s.pts = ngon(8, rr, rr, ph); return s; };
  const float ph = PI / 8;
  loft({st(r, -h * 0.1f, ph), st(r, h * 0.3f, ph), st(r * 0.72f, h * 0.38f, ph), st(r * 0.5f, h * 0.85f, 0), st(r * 0.26f, h, 0)},
       {P(seat), P(seat), P(crown), P(table)}, false, true);
}

// ------------------------------------------------------------------ finishing
void Kit::finish(VoxelModel& out, const Finish& f) {
  const int R = std::max(1, I.R);
  // the picture's extent: a long blade reaches past it (its padding takes the picture's edge, as the voxel models read it)
  bool anyPic = false; vec2 plo(-0.5f), phi(0.5f);
  for (auto& q : quads) if (paints[(size_t)q.paint].mode == Paint::Pic) { anyPic = true; for (auto& v : q.v) { const vec2 xy = paints[(size_t)q.paint].at(v.p); plo = glm::min(plo, xy); phi = glm::max(phi, xy); } }
  if (I.fill.empty()) anyPic = false;
  const int pad = anyPic ? clampv((int)std::ceil(std::max({-0.5f - plo.x, -0.5f - plo.y, phi.x - 0.5f, phi.y - 0.5f, 0.f}) * R) + 1, 1, 40) : 0;
  const int Bw = anyPic ? R + 2 * pad : 0;
  std::vector<u32> base((size_t)Bw * Bw);
  for (int j = 0; j < Bw; j++) for (int i = 0; i < Bw; i++) base[(size_t)j * Bw + i] = I.fill[(size_t)clampv(j - pad, 0, R - 1) * R + clampv(i - pad, 0, R - 1)] | 0xFF000000u;
  auto texXY = [&](int i, int j) { return vec2((i - pad + 0.5f) / R - 0.5f, 0.5f - (j - pad + 0.5f) / R); };

  // ---- a mixed tool: each head section in its material, the haft in its haft's colour, a gem set in it
  if (f.mix && f.mix->any()) {
    const MixSpec& X = *f.mix;
    std::vector<u8> mask((size_t)Bw * Bw, 0);
    for (auto& q : quads) {
      const Paint& p = paints[(size_t)q.paint];
      if (p.mode != Paint::Pic || p.role == R_KEEP) continue;
      for (int t = 0; t < 2; t++) {
        const vec2 a = p.at(q.v[0].p), b = p.at(q.v[t ? 2 : 1].p), c = p.at(q.v[t ? 3 : 2].p);
        const vec2 lo = glm::min(a, glm::min(b, c)), hi = glm::max(a, glm::max(b, c));
        const int i0 = clampv((int)std::floor((lo.x + 0.5f) * R) + pad, 0, Bw - 1), i1 = clampv((int)std::ceil((hi.x + 0.5f) * R) + pad, 0, Bw - 1);
        const int j0 = clampv((int)std::floor((0.5f - hi.y) * R) + pad, 0, Bw - 1), j1 = clampv((int)std::ceil((0.5f - lo.y) * R) + pad, 0, Bw - 1);
        for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) if (!mask[(size_t)j * Bw + i] && inTri2(texXY(i, j), a, b, c)) mask[(size_t)j * Bw + i] = 1;
      }
    }
    // the samples the sections are found from: the head's texels and one-colour pieces (weighted by their size in texels)
    struct Smp { vec3 p; float lum, w; bool head; };
    std::vector<Smp> sm;
    for (int j = 0; j < Bw; j++) for (int i = 0; i < Bw; i++) if (mask[(size_t)j * Bw + i]) {
      const u32 c = base[(size_t)j * Bw + i];
      sm.push_back({vec3(texXY(i, j), 0), lumOf(c), 1, !stickBrown(c)});
    }
    auto centroid = [](const LQuad& q) { return (q.v[0].p + q.v[1].p + q.v[2].p + q.v[3].p) * 0.25f; };
    auto area = [](const LQuad& q) { return 0.5f * glm::length(glm::cross(q.v[1].p - q.v[0].p, q.v[2].p - q.v[0].p) + glm::cross(q.v[2].p - q.v[0].p, q.v[3].p - q.v[0].p)); };
    for (auto& q : quads) {
      const Paint& p = paints[(size_t)q.paint];
      if (p.mode != Paint::Flat || (p.role != R_HEAD && p.role != R_HAFT)) continue;
      sm.push_back({centroid(q), lumOf(p.col), std::max(0.05f, area(q) * R * R * 0.5f), p.role == R_HEAD});
    }
    vec3 hm(0), smn(0); float wh = 0, ws = 0, lh = 0, ls = 0;
    for (auto& s : sm) if (s.head) { hm += s.p * s.w; lh += s.lum * s.w; wh += s.w; } else { smn += s.p * s.w; ls += s.lum * s.w; ws += s.w; }
    if (wh > 0) {
      hm /= wh; lh /= wh; if (ws > 0) { smn /= ws; ls /= ws; }
      // the head's long axis (in the picture, as the voxel model finds it; or the builder's)
      vec3 e;
      if (glm::dot(f.secAxis, f.secAxis) > 0) e = glm::normalize(f.secAxis);
      else {
        float cxx = 0, cxy = 0, cyy = 0;
        for (auto& s : sm) if (s.head) { const vec2 d = vec2(s.p - hm); cxx += d.x * d.x * s.w; cxy += d.x * d.y * s.w; cyy += d.y * d.y * s.w; }
        const float ang = 0.5f * std::atan2(2 * cxy, cxx - cyy);
        e = vec3(std::cos(ang), std::sin(ang), 0);
        const bool fromHandle = X.kind == "sword" || X.kind == "axe" || X.kind == "hoe";
        if (fromHandle ? (ws > 0 && glm::dot(e, hm - smn) < 0) : e.x < 0) e = -e;
      }
      float t0 = 1e9f, t1 = -1e9f;
      for (auto& s : sm) if (s.head) { const float t = glm::dot(s.p - hm, e); t0 = std::min(t0, t); t1 = std::max(t1, t); }
      const int n = (int)X.mats.size();
      std::vector<MaterialPaint> mp; for (auto& m : X.mats) mp.push_back(materialPaint(m));
      auto secOf = [&](vec3 p) {
        int s = clampv((int)((glm::dot(p - hm, e) - t0) / std::max(1e-4f, t1 - t0) * n), 0, n - 1);
        return X.kind == "sword" ? n - 1 - s : s;   // (a sword's first section is its tip, the far end from the hilt)
      };
      const vec3* hc = partToolHaftColour(X.haft);
      for (int j = 0; j < Bw; j++) for (int i = 0; i < Bw; i++) {
        u32& c = base[(size_t)j * Bw + i];
        const float lum = lumOf(c);
        if (!stickBrown(c)) {
          if (!n) continue;
          const int s = secOf(vec3(texXY(i, j), 0));
          if (toolMaterial(X.mats[(size_t)s])) c = rgbK(mp[(size_t)s].at(clumpHash((i - pad) * 32 / R, (j - pad) * 32 / R, 0)), clampv(lum / std::max(lh, 0.05f), 0.35f, 1.7f));
        } else if (hc && ws > 0) c = rgbK(*hc, clampv(lum / std::max(ls, 0.05f), 0.4f, 1.6f));
      }
      for (auto& q : quads) {
        const Paint& p = paints[(size_t)q.paint];
        if (p.mode != Paint::Flat) continue;
        const float lum = lumOf(p.col);
        if (p.role == R_HEAD && n) {
          const int s = secOf(centroid(q));
          if (toolMaterial(X.mats[(size_t)s])) q.over = rgbK(mp[(size_t)s].base, clampv(lum / std::max(lh, 0.05f), 0.35f, 1.7f));
        } else if (p.role == R_HAFT && hc) q.over = rgbK(*hc, ws > 0 ? clampv(lum / std::max(ls, 0.05f), 0.4f, 1.6f) : 1.f);
      }
      // the gem: in the middle of the head; a blade's just past its guard (the widest of the head), on the blade
      if (const vec3* gc = partToolGemColour(X.gem)) {
        vec3 g = f.gemAt, gn = f.gemN;
        if (std::isnan(g.x)) {
          float tm = (t0 + t1) * 0.5f;
          if (X.kind == "sword" || X.kind == "dagger") {
            const float bw = 1.f / 32;
            const int nb = std::max(4, (int)std::ceil((t1 - t0) / bw) + 1);
            std::vector<float> lo((size_t)nb, 1e9f), hi((size_t)nb, -1e9f);
            const vec3 across = glm::normalize(glm::cross(vec3(0, 0, 1), e));
            for (auto& s : sm) if (s.head) {
              const int b = clampv((int)std::floor((glm::dot(s.p - hm, e) - t0) / bw), 0, nb - 1);
              const float ac = glm::dot(s.p - hm, across); lo[(size_t)b] = std::min(lo[(size_t)b], ac); hi[(size_t)b] = std::max(hi[(size_t)b], ac);
            }
            int gb = 0; float gw = -1;
            for (int b = 0; b < nb; b++) if (hi[(size_t)b] - lo[(size_t)b] > gw) { gw = hi[(size_t)b] - lo[(size_t)b]; gb = b; }
            const float at = t0 + (gb + 0.5f) * bw, dir = (t1 - at) > (at - t0) ? 1.f : -1.f;
            tm = at + dir * 2.5f * bw;
          }
          g = hm + e * tm; g.z = 0; gn = vec3(0, 0, 1);
        }
        // where the line through it along its faces' way meets the tool: a stone on each face
        float smin = 1e9f, smax = -1e9f;
        gn = glm::normalize(gn);
        for (auto& q : quads) for (int t = 0; t < 2; t++) {
          const vec3 a = q.v[0].p, b = q.v[t ? 2 : 1].p, c = q.v[t ? 3 : 2].p;
          const vec3 e1 = b - a, e2 = c - a, pv = glm::cross(gn, e2);
          const float det = glm::dot(e1, pv);
          if (std::fabs(det) < 1e-10f) continue;
          const vec3 tv = g - a;
          const float u = glm::dot(tv, pv) / det; if (u < -1e-4f || u > 1.0001f) continue;
          const vec3 qv = glm::cross(tv, e1);
          const float v = glm::dot(gn, qv) / det; if (v < -1e-4f || u + v > 1.0001f) continue;
          const float s = glm::dot(e2, qv) / det;
          smin = std::min(smin, s); smax = std::max(smax, s);
        }
        if (smax >= smin) {
          const bool glow = X.gem == "charged_crystal";
          const u32 col = rgbK(*gc, 1.f);
          const int g0 = group; group = 0;
          cabochon(g + gn * (smax + 0.002f), gn, f.gemR, f.gemR * 0.75f, col, glow);
          cabochon(g + gn * (smin - 0.002f), -gn, f.gemR, f.gemR * 0.75f, col, glow);
          group = g0;
        }
      }
    }
  }

  // ---- the atlas: the picture at each brightness used, the tile patches
  struct Band { int kind; float k; int tile; vec4 rect; int w, h, x = 0, y = 0; };   // kind 0 picture, 1 tile
  std::vector<Band> bands;
  std::vector<int> bandOf(paints.size(), -1);
  const int S = ts.size;
  for (size_t pi = 0; pi < paints.size(); pi++) {
    const Paint& p = paints[pi];
    if (p.mode == Paint::Flat || (p.mode == Paint::Pic && !anyPic)) continue;
    Band b{};
    if (p.mode == Paint::Pic) { b.kind = 0; b.k = bandK(p.k); b.tile = -1; b.w = b.h = Bw; }
    else {
      b.kind = 1; b.k = p.k; b.tile = p.tile; b.rect = p.rect;
      b.w = std::max(1, (int)std::lround((p.rect.z - p.rect.x) * S / 16)); b.h = std::max(1, (int)std::lround((p.rect.w - p.rect.y) * S / 16));
    }
    int found = -1;
    for (size_t i = 0; i < bands.size(); i++) if (bands[i].kind == b.kind && bands[i].k == b.k && bands[i].tile == b.tile && bands[i].rect == b.rect) found = (int)i;
    if (found < 0) { bands.push_back(b); found = (int)bands.size() - 1; }
    bandOf[pi] = found;
  }
  int W = 1, H = 1;
  {   // shelves, tallest first
    std::vector<size_t> order(bands.size()); for (size_t i = 0; i < order.size(); i++) order[i] = i;
    std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return bands[a].h > bands[b].h; });
    int x = 0, y = 0, rowH = 0;
    for (size_t oi : order) {
      Band& b = bands[oi];
      if (x + b.w > ATLAS_MAX) { x = 0; y += rowH; rowH = 0; }
      b.x = x; b.y = y; x += b.w; rowH = std::max(rowH, b.h);
      W = std::max(W, b.x + b.w); H = std::max(H, b.y + b.h);
    }
    if (H > ATLAS_MAX) DQ_WARN("low-poly item: its picture atlas is %dx%d (past %d): some planes read the wrong place", W, H, ATLAS_MAX);
  }
  auto tex = std::make_shared<VoxelTexture>();
  tex->w = W; tex->h = H; tex->px.assign((size_t)W * H * 4, 255);
  for (const Band& b : bands) {
    if (b.kind == 0) {
      for (int j = 0; j < b.h; j++) for (int i = 0; i < b.w; i++) {
        const u32 c = mulCol(base[(size_t)j * Bw + i], b.k);
        u8* t = tex->px.data() + ((size_t)(b.y + j) * W + b.x + i) * 4;
        t[0] = (u8)(c & 255); t[1] = (u8)((c >> 8) & 255); t[2] = (u8)((c >> 16) & 255); t[3] = 255;
      }
    } else {
      const int x0 = (int)std::lround(b.rect.x * S / 16), y0 = (int)std::lround(b.rect.y * S / 16);
      double mr = 0, mg = 0, mb = 0; int mn = 0;
      for (int j = 0; j < b.h; j++) for (int i = 0; i < b.w; i++) {
        const u32 c = tileVoxel(ts, b.tile, clampv(x0 + i, 0, S - 1), clampv(y0 + j, 0, S - 1));
        if (c) { mr += c & 255; mg += (c >> 8) & 255; mb += (c >> 16) & 255; mn++; }
      }
      const u32 mean = mn ? voxRGBA((int)(mr / mn), (int)(mg / mn), (int)(mb / mn)) : voxRGBA(128, 128, 128);
      for (int j = 0; j < b.h; j++) for (int i = 0; i < b.w; i++) {
        u32 c = tileVoxel(ts, b.tile, clampv(x0 + i, 0, S - 1), clampv(y0 + j, 0, S - 1));
        c = mulCol(c ? c : mean, b.k);   // (a clear pixel of the patch: its mean, never a hole)
        u8* t = tex->px.data() + ((size_t)(b.y + j) * W + b.x + i) * 4;
        t[0] = (u8)(c & 255); t[1] = (u8)((c >> 8) & 255); t[2] = (u8)((c >> 16) & 255); t[3] = 255;
      }
    }
  }

  // ---- the vertices
  const float sz = f.sz;
  vec3 lo(1e9f), hi(-1e9f);
  for (auto& q : quads) for (auto& v : q.v) { lo = glm::min(lo, v.p * sz); hi = glm::max(hi, v.p * sz); }
  out.built = true;
  out.kind = f.kind; out.torch3d = f.torch3d; out.stand = f.stand;
  if (quads.empty()) { out.size = ivec3(0); out.data.verts.clear(); return; }
  lo -= vec3(GRID); hi += vec3(GRID);
  out.frame.voxel = GRID; out.frame.origin = lo;
  out.size = glm::max(ivec3(1), ivec3(glm::ceil((hi - lo) / GRID)));
  out.depth = std::max(0.02f, std::max(std::fabs(lo.z), std::fabs(hi.z)));
  auto emit = [&](const LQuad& q, VoxelMeshData& md) {
    const Paint& p = paints[(size_t)q.paint];
    const int bi = bandOf[(size_t)q.paint];
    const bool texd = p.mode != Paint::Flat && bi >= 0;
    vec2 uv[4];
    if (texd) {
      const Band& b = bands[(size_t)bi];
      for (int k = 0; k < 4; k++) {
        if (b.kind == 0) { const vec2 xy = p.at(q.v[k].p); uv[k] = vec2(b.x + (xy.x + 0.5f) * R + pad, b.y + (0.5f - xy.y) * R + pad); }
        else uv[k] = vec2(b.x + clampv(q.v[k].st.x, 0.f, 1.f) * b.w, b.y + clampv(q.v[k].st.y, 0.f, 1.f) * b.h);
        uv[k] = glm::clamp(uv[k], vec2(b.x, b.y) + 0.02f, vec2(b.x + b.w, b.y + b.h) - 0.02f);
      }
      const vec2 c = (uv[0] + uv[1] + uv[2] + uv[3]) * 0.25f;   // (a hair inside its own texels, so an edge never takes its neighbour's)
      for (auto& t : uv) { t.x += t.x > c.x + 0.02f ? -1.f / 32 : t.x < c.x - 0.02f ? 1.f / 32 : 0; t.y += t.y > c.y + 0.02f ? -1.f / 32 : t.y < c.y - 0.02f ? 1.f / 32 : 0; }
    }
    const int shade = p.mode == Paint::Pic ? shadeOf(p.k) : 3;
    const u32 flatCol = p.mode == Paint::Flat ? mulCol(q.over ? (q.over & 0xFFFFFFu) | (p.col & 0xFF000000u) : p.col, p.k) : 0;
    for (int k = 0; k < 4; k++) {
      const vec3 g = (q.v[k].p * sz - lo) / GRID;
      VoxelVertex v;
      v.x = (u16)clampv((int)std::lround(g.x), 0, 65535); v.y = (u16)clampv((int)std::lround(g.y), 0, 65535); v.z = (u16)clampv((int)std::lround(g.z), 0, 65535);
      v.pad = 0;
      if (texd) { v.nao = (u8)(VOXEL_FACE_TEX | shade << 3); v.rgba = voxelPackUV(uv[k]); }
      else { v.nao = (u8)(VOXEL_FACE_FLAT | 3 << 3); const u8 fa = (u8)(flatCol >> 24); v.rgba = (flatCol & 0xFFFFFFu) | (fa == VOXEL_GLOW || fa == VOXEL_GLASS || fa == VOXEL_LIQUID ? (u32)fa << 24 : 0xFF000000u); }   // (glowing, clear glass: a visor, or a potion's liquid)
      md.verts.push_back(v);
    }
  };
  out.data.verts.clear(); out.data.verts.reserve(quads.size() * 4);
  for (auto& q : quads) emit(q, out.data);
  out.data.tex = bands.empty() ? nullptr : tex;
  out.data.glintScale = GRID * 32.f;
  if (!f.loose.empty()) {   // a flail: its haft (group 0) and each link on its own, in the same frame
    out.haftFrame = out.frame;
    out.haftData.verts.clear();
    for (auto& q : quads) if (q.group == 0) emit(q, out.haftData);
    out.haftData.tex = out.data.tex; out.haftData.glintScale = out.data.glintScale;
    out.loose.clear(); out.loose.resize(f.loose.size());
    for (size_t i = 0; i < f.loose.size(); i++) {
      for (auto& q : quads) if (q.group == (int)i + 1) emit(q, out.loose[i].data);
      out.loose[i].data.tex = out.data.tex; out.loose[i].data.glintScale = out.data.glintScale;
      out.loose[i].a = f.loose[i].first * sz; out.loose[i].b = f.loose[i].second * sz;
    }
  }
}

} // namespace dq::lpi
