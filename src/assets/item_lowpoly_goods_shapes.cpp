// assets/item_lowpoly_goods_shapes.cpp — the goods with shapes of their own (see item_lowpoly_goods.h): an ingot's bar, a
// cut stone, a book, a music disc, a compass or clock case, a dye's cloth and heap, a bucket. Each is fitted to the item's
// own picture (its box, its long line, its outline) and painted from it.
#include "assets/item_lowpoly_goods.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace dq::lpg {

namespace {
vec3 at2(vec2 p, float z) { return vec3(p, z); }
// a ring of n points round c (radius r, in the picture's plane)
vec2 onCircle(vec2 c, float r, int i, int n, float ph = 0) { const float a = ph + TAU * i / n; return c + vec2(std::cos(a), std::sin(a)) * r; }
// a profile turned round the z axis (a disc, a dial): (radius, height) from the rim in; both faces, the rim's wall
void turnedZ(Kit& K, vec2 c, const std::vector<vec2>& prof, int n, const std::vector<int>& paints, int wallPaint, float back = 1, bool both = true) {
  for (int side : {1, -1}) {
    if (side < 0 && !both) break;
    const float k = side > 0 ? 1.f : back;
    for (size_t r = 0; r + 1 < prof.size(); r++) {
      const int pt = paints[std::min(r, paints.size() - 1)];
      for (int i = 0; i < n; i++) {
        const vec2 a0 = onCircle(c, prof[r].x, i, n), a1 = onCircle(c, prof[r].x, i + 1, n), b0 = onCircle(c, prof[r + 1].x, i, n), b1 = onCircle(c, prof[r + 1].x, i + 1, n);
        const vec2 mid = (a0 + a1) * 0.5f - c;
        K.quad(at2(a0, side * prof[r].y * k), at2(a1, side * prof[r].y * k), at2(b1, side * prof[r + 1].y * k), at2(b0, side * prof[r + 1].y * k), pt,
               vec3(glm::length(mid) > 1e-6f ? glm::normalize(mid) * 0.3f : vec2(0), (float)side));
      }
    }
  }
  const float r = prof[0].x, z = prof[0].y;
  if (z > 1e-5f && both) for (int i = 0; i < n; i++) {
    const vec2 a0 = onCircle(c, r, i, n), a1 = onCircle(c, r, i + 1, n);
    K.quad(at2(a0, z), at2(a1, z), at2(a1, -z * back), at2(a0, -z * back), wallPaint, vec3(glm::normalize((a0 + a1) * 0.5f - c), 0));
  }
}
}  // namespace

// ------------------------------------------------------------------ an ingot: a bar lying along the picture's long line
bool buildIngot(GCtx& C) {
  if (C.S.empty()) return false;
  const Piece& p = C.S.pieces[0];
  Kit& K = C.K;
  const vec2 a = p.axis, b(-a.y, a.x);
  // (the picture draws the bar three-quarters on, its top and a side: the bar itself is a little narrower than that)
  const float L = p.len, W = p.wid;
  const float lb = L * 0.48f, wb = W * C.num("wk", 0.42f), h = std::max(0.03f, W * C.num("hk", 0.24f));
  const float lt = lb - W * C.num("slope", 0.13f), wt = wb * C.num("taper", 0.74f);
  const float ch = std::min({h * 0.32f, wt * 0.3f, 0.022f});
  const vec2 m = p.mid;
  auto P = [&](float u, float v, float z) { return vec3(m + a * u + b * v, z); };
  static const float su[4] = {1, -1, -1, 1}, sv[4] = {1, 1, -1, -1};
  const int top = K.paint(pic(1.06f)), cham = K.paint(pic(1.0f)), under = K.paint(pic(0.8f));
  vec3 Tf[4], Tr[4], Br[4], Bf[4];
  for (int k = 0; k < 4; k++) {
    Tf[k] = P(su[k] * (lt - ch), sv[k] * (wt - ch), h);
    Tr[k] = P(su[k] * lt, sv[k] * wt, h - ch * 0.7f);
    Br[k] = P(su[k] * lb, sv[k] * wb, -h + ch * 0.5f);
    Bf[k] = P(su[k] * (lb - ch), sv[k] * (wb - ch), -h);
  }
  K.quad(Tf[0], Tf[1], Tf[2], Tf[3], top, vec3(0, 0, 1));
  K.quad(Bf[0], Bf[1], Bf[2], Bf[3], under, vec3(0, 0, -1));
  for (int k = 0; k < 4; k++) {
    const int n = (k + 1) % 4;
    const vec3 mid = (Br[k] + Br[n]) * 0.5f - vec3(m, 0);
    const vec3 out = glm::normalize(vec3(mid.x, mid.y, 0));
    // (down the side, a few texels in from the picture's edge: its rim read across, not one line of it smeared)
    const float sweep = 3.f / std::max(4, C.I.R) / std::max(1e-3f, 2 * h);
    const int sideK = K.paint(picZ(vec2(out) * sweep, -vec2(out) * sweep * h, 0.92f));
    K.quad(Tr[k], Tr[n], Br[n], Br[k], sideK, out);
    K.quad(Tf[k], Tf[n], Tr[n], Tr[k], cham, out + vec3(0, 0, 1));
    K.quad(Br[k], Br[n], Bf[n], Bf[k], cham, out - vec3(0, 0, 1));
  }
  return true;
}

// ------------------------------------------------------------------ a cut stone seen face on: crown, table, pavilion
bool buildGem(GCtx& C) {
  if (C.S.empty()) return false;
  const Piece& p = C.S.pieces[0];
  const Loops L = outlineOf(p, 0.6f, 40);
  if (L.empty()) return false;
  const std::vector<vec2> G = convexHull(L[0], (size_t)C.num("facets", 10));
  if (G.size() < 3) return false;
  vec2 m(0); for (vec2 q : G) m += q; m /= (float)G.size();
  Kit& K = C.K;
  const vec2 half = (p.hi - p.lo) * 0.5f;
  const float t = clampv(std::min(half.x, half.y) * C.num("tk", 0.42f), 0.035f, 0.13f), e = 0.008f;
  const int table = K.paint(pic(1.1f)), crown = K.paint(pic(1.02f)), pav = K.paint(pic(0.84f)), girdle = K.paint(pic(0.74f));
  const size_t n = G.size();
  auto ring = [&](float k) { std::vector<vec2> r(n); for (size_t i = 0; i < n; i++) r[i] = m + (G[i] - m) * k; return r; };
  const std::vector<vec2> R1 = ring(0.8f), T = ring(0.52f), P1 = ring(0.55f);
  for (size_t i = 0; i < n; i++) {
    const size_t j = (i + 1) % n;
    const vec2 o = (G[i] + G[j]) * 0.5f - m;
    const vec3 out(glm::length(o) > 1e-6f ? glm::normalize(o) : vec2(0), 0);
    K.quad(at2(G[i], e), at2(G[j], e), at2(R1[j], t * 0.66f), at2(R1[i], t * 0.66f), crown, out + vec3(0, 0, 0.6f));
    K.quad(at2(R1[i], t * 0.66f), at2(R1[j], t * 0.66f), at2(T[j], t), at2(T[i], t), crown, out * 0.5f + vec3(0, 0, 1));
    K.tri(at2(T[i], t), at2(T[j], t), at2(m, t), table, vec3(0, 0, 1));
    K.quad(at2(G[i], -e), at2(G[j], -e), at2(P1[j], -t * 1.05f), at2(P1[i], -t * 1.05f), pav, out - vec3(0, 0, 0.5f));
    K.tri(at2(P1[i], -t * 1.05f), at2(P1[j], -t * 1.05f), at2(m, -t * 1.65f), pav, out * 0.4f - vec3(0, 0, 1));
    K.quad(at2(G[i], e), at2(G[j], e), at2(G[j], -e), at2(G[i], -e), girdle, out);
  }
  return true;
}

// ------------------------------------------------------------------ a book: two boards, the page block, a rounded spine
bool buildBook(GCtx& C) {
  if (C.S.empty()) return false;
  const Piece& p = C.S.pieces[0];
  Kit& K = C.K;
  const vec2 lo = p.lo, hi = p.hi, sz = hi - lo;
  const float d = clampv(std::min(sz.x, sz.y) * C.num("dk", 0.16f), 0.045f, 0.1f), c = d * 0.3f;
  const float sp = std::min(sz.x * 0.08f, d * 0.9f), mg = std::min(sz.y * 0.04f, 0.022f);
  const int cover = K.paint(pic(1.04f)), edge = K.paint(pic(0.84f)), spine = K.paint(pic(0.92f));
  // the boards (their faces the picture, front and back)
  const vec2 bm = (lo + hi) * 0.5f, bh = sz * 0.5f;
  K.box(vec3(bm, d - c * 0.5f), vec3(1, 0, 0), vec3(0, 1, 0), vec3(0, 0, 1), vec3(bh.x, bh.y, c * 0.5f), c * 0.35f, edge, cover);
  K.box(vec3(bm, -d + c * 0.5f), vec3(1, 0, 0), vec3(0, 1, 0), vec3(0, 0, 1), vec3(bh.x, bh.y, c * 0.5f), c * 0.35f, edge, cover);
  // the spine down its left side, rounded out
  {
    std::vector<Sec> S;
    for (int k = 0; k < 2; k++) {
      Sec s; s.c = vec3(lo.x + sp * 0.5f, k ? hi.y : lo.y, 0); s.a = vec3(-1, 0, 0); s.d = vec3(0, 0, 1); s.t = (float)k;
      for (int i = 0; i <= 6; i++) { const float an = -PI * 0.5f + PI * i / 6; s.pts.push_back(vec2(std::cos(an) * sp * 0.8f, std::sin(an) * d)); }
      s.pts.push_back(vec2(-sp * 0.5f, d)); s.pts.push_back(vec2(-sp * 0.5f, -d));
      S.push_back(std::move(s));
    }
    K.loft(S, {spine}, true, true);
  }
  // the page block: its three edges painted from the pages in the picture (its lightest, palest texels), else the paper's
  int pages = -1;
  {
    const int R = C.I.R; int i0 = R, i1 = -1, j0 = R, j1 = -1, n = 0;
    for (const SpritePx& q : C.I.px) if (q.sat < 0.22f && q.lum > C.I.lo + (C.I.hi - C.I.lo) * 0.62f && q.lum > 150) { i0 = std::min(i0, q.i); i1 = std::max(i1, q.i); j0 = std::min(j0, q.j); j1 = std::max(j1, q.j); n++; }
    if (n >= 4 && C.I.tile >= 0) pages = K.paint(tileP(C.I.tile, vec4(i0 * 16.f / R, j0 * 16.f / R, (i1 + 1) * 16.f / R, (j1 + 1) * 16.f / R)));
    else if (C.tile("paper") >= 0) pages = K.paint(tileP(C.tile("paper"), vec4(5, 3, 11, 13)));
    else pages = K.paint(pic(1.12f));
  }
  const float x0 = lo.x + sp, x1 = hi.x - mg, y0 = lo.y + mg, y1 = hi.y - mg, z0 = -d + c, z1 = d - c;
  K.quad(vec3(x1, y1, z0), vec3(x1, y1, z1), vec3(x1, y0, z1), vec3(x1, y0, z0), pages, vec3(1, 0, 0), vec2(0, 0), vec2(1, 0), vec2(1, 1), vec2(0, 1));
  K.quad(vec3(x0, y1, z0), vec3(x0, y1, z1), vec3(x1, y1, z1), vec3(x1, y1, z0), pages, vec3(0, 1, 0), vec2(0, 0), vec2(1, 0), vec2(1, 1), vec2(0, 1));
  K.quad(vec3(x0, y0, z0), vec3(x0, y0, z1), vec3(x1, y0, z1), vec3(x1, y0, z0), pages, vec3(0, -1, 0), vec2(0, 0), vec2(1, 0), vec2(1, 1), vec2(0, 1));
  return true;
}

// ------------------------------------------------------------------ a music disc: grooves stepped, the label raised
bool buildDisc(GCtx& C) {
  if (C.S.empty()) return false;
  const Piece& p = C.S.pieces[0];
  const vec2 c = (p.lo + p.hi) * 0.5f;
  const float r = std::max(p.hi.x - p.lo.x, p.hi.y - p.lo.y) * 0.5f;
  Kit& K = C.K;
  const int rim = K.paint(pic(0.9f)), vinyl = K.paint(pic(1.02f)), groove = K.paint(pic(0.86f)), label = K.paint(pic(1.08f));
  const std::vector<vec2> prof = {{r, 0.012f}, {r * 0.95f, 0.021f}, {r * 0.86f, 0.021f}, {r * 0.84f, 0.016f}, {r * 0.67f, 0.016f}, {r * 0.65f, 0.021f},
                                  {r * 0.41f, 0.021f}, {r * 0.39f, 0.029f}, {r * 0.1f, 0.029f}, {0, 0.024f}};
  turnedZ(K, c, prof, 16, {rim, vinyl, groove, groove, groove, vinyl, label, label, label}, rim);
  return true;
}

// ------------------------------------------------------------------ a compass or clock case (the live face is drawn on it)
bool buildDial(GCtx& C) {
  if (C.S.empty()) return false;
  const Piece& p = C.S.pieces[0];
  const vec2 c = (p.lo + p.hi) * 0.5f;
  const float r = std::min(p.hi.x - p.lo.x, p.hi.y - p.lo.y) * 0.5f;
  Kit& K = C.K;
  const int face = K.paint(pic(1.04f)), bezel = K.paint(pic(1.1f)), cas = K.paint(pic(0.86f)), back = K.paint(pic(0.76f));
  // (front: the bezel's rim, its top, down to the face; back: the case stepped in to its back plate)
  const std::vector<vec2> front = {{r, 0.03f}, {r * 0.96f, 0.05f}, {r * 0.86f, 0.05f}, {r * 0.83f, 0.032f}, {0, 0.032f}};
  turnedZ(K, c, front, 16, {bezel, bezel, cas, face}, cas, 1.f, false);
  for (int i = 0; i < 16; i++) {
    const vec2 a0 = onCircle(c, r, i, 16), a1 = onCircle(c, r, i + 1, 16), b0 = onCircle(c, r * 0.84f, i, 16), b1 = onCircle(c, r * 0.84f, i + 1, 16);
    const vec3 out(glm::normalize((a0 + a1) * 0.5f - c), 0);
    K.quad(at2(a0, 0.03f), at2(a1, 0.03f), at2(a1, -0.03f), at2(a0, -0.03f), cas, out);   // (the case's side)
    K.quad(at2(a0, -0.03f), at2(a1, -0.03f), at2(b1, -0.075f), at2(b0, -0.075f), cas, out - vec3(0, 0, 0.7f));
    K.tri(at2(b0, -0.075f), at2(b1, -0.075f), at2(c, -0.08f), back, vec3(0, 0, -1));
  }
  // the crown at the top and its loop
  const vec2 top = c + vec2(0, r);
  const int crown = K.paint(pic(0.95f));
  K.box(vec3(top + vec2(0, 0.03f), -0.01f), vec3(1, 0, 0), vec3(0, 1, 0), vec3(0, 0, 1), vec3(0.035f, 0.035f, 0.03f), 0.01f, crown, crown);
  {
    std::vector<Sec> S;
    for (int i = 0; i <= 10; i++) {
      const float an = -PI * 0.15f + PI * 1.3f * i / 10.f;
      const vec2 q = top + vec2(0, 0.1f) + vec2(std::cos(an), std::sin(an)) * 0.06f;
      Sec s; s.c = vec3(q, -0.01f); s.a = vec3(std::cos(an), std::sin(an), 0); s.d = vec3(0, 0, 1); s.pts = ngon(5, 0.016f, 0.016f); s.t = i / 10.f;
      S.push_back(std::move(s));
    }
    K.loft(S, {crown}, true, true);
  }
  return true;
}

// ------------------------------------------------------------------ a dye: its cloth square, cupped, and the heap of dye on it
bool buildPouch(GCtx& C) {
  if (C.S.empty()) return false;
  const Piece& p = C.S.pieces[0];
  const SpriteInfo& I = C.I;
  const int R = I.R;
  Kit& K = C.K;
  // the cloth: the picture's outline straightened (its hull), thin, its corners lifted
  const Loops L = outlineOf(p, 0.7f, 24);
  if (L.empty()) return false;
  const std::vector<vec2> hull = convexHull(L[0], 10);
  ReliefSpec cloth = reliefSpec("thin", p.thick, C);
  cloth.t = 0.02f; cloth.e = 0.012f; cloth.b = 0.02f;
  const size_t q0 = K.quads.size();
  relief(C, Loops{hull}, cloth, 0);
  const vec2 cm = p.mid; float rr = 0; for (vec2 q : hull) rr = std::max(rr, glm::length(q - cm));
  for (size_t q = q0; q < K.quads.size(); q++) for (LVert& v : K.quads[q].v) { const float u = glm::length(vec2(v.p) - cm) / std::max(rr, 0.05f); v.p.z += 0.09f * u * u; }
  // the dye: the texels well inside the cloth whose colour isn't the cloth's
  const std::vector<u32>& F = I.fill;
  std::map<u32, int> count;
  std::vector<u8> deep((size_t)R * R, 0);
  for (int j = 0; j < R; j++) for (int i = 0; i < R; i++) {
    if (!p.m[(size_t)j * R + i]) continue;
    bool in2 = true;
    for (int dj = -2; dj <= 2 && in2; dj++) for (int di = -2; di <= 2 && in2; di++) {
      const int x = i + di, y = j + dj;
      if (x < 0 || y < 0 || x >= R || y >= R || !p.m[(size_t)y * R + x]) in2 = false;
    }
    deep[(size_t)j * R + i] = in2;
    if (!in2) count[F[(size_t)j * R + i] & 0xF0F0F0u]++;   // (the cloth's colour: the commonest near the rim)
  }
  u32 clothC = 0; int best = -1; for (auto& [c, n] : count) if (n > best) { best = n; clothC = c; }
  auto dist = [](u32 a, u32 b) { return std::abs((int)(a & 255) - (int)(b & 255)) + std::abs((int)((a >> 8) & 255) - (int)((b >> 8) & 255)) + std::abs((int)((a >> 16) & 255) - (int)((b >> 16) & 255)); };
  std::vector<u8> dye((size_t)R * R, 0); int nd = 0;
  for (int k = 0; k < R * R; k++) if (deep[(size_t)k] && dist(F[(size_t)k] & 0xF0F0F0u, clothC) > 70) { dye[(size_t)k] = 1; nd++; }
  Piece heap;
  if (nd >= 3) heap = pieceOfMask(R, dye, R * R);
  if (heap.n < 3) {   // (no dye to be found: a round heap in its middle)
    std::vector<u8> m((size_t)R * R, 0);
    for (int j = 0; j < R; j++) for (int i = 0; i < R; i++) if (glm::length(vec2((i + 0.5f) / R - 0.5f, 0.5f - (j + 0.5f) / R) - cm) < rr * 0.38f) m[(size_t)j * R + i] = 1;
    heap = pieceOfMask(R, m, R * R);
  }
  ReliefSpec hs = reliefSpec("pillow", heap.thick, C);
  hs.t = clampv(heap.thick * 1.25f, 0.04f, 0.11f); hs.e = 0.01f; hs.b = heap.thick * 0.95f; hs.back = 0.3f;
  const Loops HL = outlineOf(heap, 0.6f, 20);
  if (!HL.empty()) relief(C, HL, hs, 0.025f);
  return true;
}

// ------------------------------------------------------------------ a bucket: tapered, open, its rim rolled, the handle up
bool buildBucket(GCtx& C) {
  if (C.S.empty()) return false;
  const Piece& p = C.S.pieces[0];
  Kit& K = C.K;
  const float hw = (p.hi.x - p.lo.x) * 0.5f, y0 = p.lo.y + 0.02f, H = (p.hi.y - p.lo.y) * 0.86f;
  const float cx = (p.lo.x + p.hi.x) * 0.5f;
  const float rb = hw * 0.74f, rt = hw * 0.92f, wall = 0.025f, y1 = y0 + H;
  const int body = K.paint(pic(1.0f)), inner = K.paint(pic(0.7f)), rimP = K.paint(pic(1.1f)), hand = K.paint(pic(0.86f));
  const int n = 12;
  auto st = [&](float y, float r, float t) { Sec s; s.c = vec3(cx, y, 0); s.a = vec3(1, 0, 0); s.d = vec3(0, 0, 1); s.pts = ngon(n, r, r, PI / n); s.t = t; return s; };
  // the outside, a band pressed round its middle, the rim; inside down to the floor (or the fill)
  K.loft({st(y0, rb * 0.94f, 0), st(y0 + 0.015f, rb, 0.03f), st(y0 + H * 0.45f, rb + (rt - rb) * 0.45f, 0.45f), st(y0 + H * 0.5f, rb + (rt - rb) * 0.5f - 0.008f, 0.5f),
          st(y0 + H * 0.55f, rb + (rt - rb) * 0.55f, 0.55f), st(y1, rt, 1), st(y1 + 0.012f, rt + 0.012f, 1), st(y1 + 0.03f, rt - wall * 0.5f, 1)},
         {body, body, body, body, body, rimP, rimP}, true, false);
  const std::string fill = C.str("fill");
  const float fy = fill.empty() ? y0 + 0.03f : y0 + H * 0.78f;
  K.loft({st(y1 + 0.03f, rt - wall * 0.5f, 0), st(y1, rt - wall, 0.1f), st(fy, rb + (rt - rb) * (fy - y0) / H - wall, 1)}, {rimP, inner}, false, false);
  {   // the floor or the fill
    int fp = inner;
    if (fill == "lava") { const int t = C.tile("lava"); fp = K.paint(glowP(t >= 0 ? (C.ts.avgColor(t) | 0xFF000000u) : voxRGBA(230, 110, 30))); }
    else if (!fill.empty() && C.tile(fill) >= 0) fp = K.paint(tileP(C.tile(fill), vec4(0, 0, 16, 16)));
    const float r = rb + (rt - rb) * (fy - y0) / H - wall;
    for (int i = 0; i < n; i++) {
      const float a0 = PI / n + TAU * i / n, a1 = PI / n + TAU * (i + 1) / n;
      K.quad(vec3(cx, fy, 0), vec3(cx + std::cos(a0) * r, fy, std::sin(a0) * r), vec3(cx + std::cos(a1) * r, fy, std::sin(a1) * r), vec3(cx + std::cos(a1) * r, fy, std::sin(a1) * r), fp,
             vec3(0, 1, 0), vec2(0.5f), vec2(0.5f + std::cos(a0) * 0.5f, 0.5f + std::sin(a0) * 0.5f), vec2(0.5f + std::cos(a1) * 0.5f, 0.5f + std::sin(a1) * 0.5f), vec2(0.5f + std::cos(a1) * 0.5f, 0.5f + std::sin(a1) * 0.5f));
    }
  }
  // the handle: lugs either side, a wire arched over
  {
    std::vector<Sec> S;
    for (int i = 0; i <= 12; i++) {
      const float an = PI * i / 12.f;
      const vec2 q(cx + std::cos(an) * (rt + 0.01f), y1 - 0.06f + std::sin(an) * H * 0.42f);
      const vec2 tg(-std::sin(an), std::cos(an));
      Sec s; s.c = vec3(q, 0); s.a = vec3(tg.y, -tg.x, 0); s.d = vec3(0, 0, 1); s.pts = ngon(5, 0.014f, 0.014f); s.t = i / 12.f;
      S.push_back(std::move(s));
    }
    K.loft(S, {hand}, true, true);
    for (float sx : {-1.f, 1.f}) K.box(vec3(cx + sx * (rt + 0.004f), y1 - 0.06f, 0), vec3(0, 0, 1), vec3(0, 1, 0), vec3(1, 0, 0), vec3(0.03f, 0.03f, 0.012f), 0.006f, hand, hand);
  }
  C.fin.stand = true;
  return true;
}

} // namespace dq::lpg
