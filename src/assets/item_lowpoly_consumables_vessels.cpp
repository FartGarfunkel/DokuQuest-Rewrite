// assets/item_lowpoly_consumables_vessels.cpp — the potions, bottles, bowls, buckets and the tankard in the low-poly look
// (see item_lowpoly_consumables.h): each turned on one straight axis, row by row as wide as its picture is there, so its
// cork, neck, belly, rim and foot lie where the picture draws them; painted from the picture texel for texel, the glass
// clear and a liquid in its own colour.
#include "assets/item_lowpoly_consumables.h"
#include "assets/item_lowpoly_shapes.h"
#include <algorithm>
#include <climits>
#include <cmath>
#include <functional>

namespace dq::lpc {

namespace {

float lumOf(u32 c) { return 0.3f * (c & 255) + 0.59f * ((c >> 8) & 255) + 0.11f * ((c >> 16) & 255); }
vec3 rgb(u32 c) { return vec3(c & 255, (c >> 8) & 255, (c >> 16) & 255); }
u32 packRGB(vec3 c, u8 a = VOXEL_SOLID) { return voxRGBA((int)std::lround(c.x), (int)std::lround(c.y), (int)std::lround(c.z), a); }

// the picture's rows: each one's first and last column, from the top
struct Rows {
  struct Row { int lo = INT_MAX, hi = -1; bool ok() const { return hi >= lo; } int w() const { return hi - lo + 1; } };
  std::vector<Row> r;
  int top = -1, bot = -1;
  float ax = 0;          // the axis it is turned on (x)
  float px = 1.f / 16;
  float yTop(int j) const { return 0.5f - j * px; }        // a row's top edge
  float yBot(int j) const { return 0.5f - (j + 1) * px; }  // its bottom edge
  float half(int j) const { return r[(size_t)j].ok() ? r[(size_t)j].w() * px * 0.5f : 0.f; }
};
Rows rowsOf(const Shape& S) {
  Rows R; R.px = S.px; R.r.resize((size_t)S.R);
  for (int j = 0; j < S.R; j++) for (int i = 0; i < S.R; i++) if (S.on(i, j)) { auto& w = R.r[(size_t)j]; w.lo = std::min(w.lo, i); w.hi = std::max(w.hi, i); if (R.top < 0) R.top = j; R.bot = j; }
  std::vector<float> mids;
  for (int j = R.top; j >= 0 && j <= R.bot; j++) if (R.r[(size_t)j].ok()) mids.push_back((R.r[(size_t)j].lo + R.r[(size_t)j].hi + 1) * 0.5f * S.px - 0.5f);
  if (!mids.empty()) { std::nth_element(mids.begin(), mids.begin() + (long)mids.size() / 2, mids.end()); R.ax = mids[mids.size() / 2]; }
  return R;
}

struct Ring { float y, r; };
// turned on x = ax: rings bottom to top joined (paints[i]: between ring i and i + 1; a ring of no width closes it there)
void turn(Kit& K, float ax, const std::vector<Ring>& rings, const std::vector<int>& paints, int sides, bool cap0, bool cap1, float dk = 1.f) {
  if (rings.size() < 2) return;
  const float kc = 1.f / std::cos(PI / sides);
  std::vector<Sec> S;
  for (size_t i = 0; i < rings.size(); i++) {
    Sec s; s.c = vec3(ax, rings[i].y, 0); s.a = vec3(1, 0, 0); s.d = vec3(0, 0, 1); s.t = (float)i / (rings.size() - 1);
    s.pts = rings[i].r < 1e-4f ? std::vector<vec2>((size_t)sides, vec2(0)) : ngon(sides, rings[i].r * kc, rings[i].r * kc * dk, PI / sides);
    S.push_back(std::move(s));
  }
  K.loft(S, paints, cap0, cap1);
}
// a flat ring at height y round x = ax from r0 in to r1 (0: a disc), facing up (or down); its corners on turn()'s
void flat(Kit& K, float ax, float y, float r0, float r1, int paint, int sides, bool up = true) {
  const float kc = 1.f / std::cos(PI / sides);
  const vec3 hint(0, up ? 1.f : -1.f, 0);
  auto P = [&](float a, float r) { return vec3(ax + std::cos(a) * r * kc, y, std::sin(a) * r * kc); };
  for (int i = 0; i < sides; i++) {
    const float a0 = PI / sides + TAU * i / sides, a1 = a0 + TAU / sides;
    if (r1 < 1e-5f) K.quad(vec3(ax, y, 0), P(a0, r0), P(a1, r0), P(a1, r0), paint, hint);
    else K.quad(P(a0, r1), P(a0, r0), P(a1, r0), P(a1, r1), paint, hint);
  }
}
// the rows from j0 down to j1 (inclusive), a ring a band of step rows (its widest), bottom first
std::vector<Ring> profile(const Rows& R, int j0, int j1, int step, float k = 1.f, float cap = 1e9f) {
  std::vector<Ring> out;
  if (j1 < j0) return out;
  out.push_back({R.yBot(j1), std::min(cap, R.half(j1) * k)});
  for (int j = j1; j >= j0; j -= step) {
    float h = 0; for (int q = j; q > j - step && q >= j0; q--) h = std::max(h, R.half(q));
    out.push_back({R.yTop(std::max(j0, j - step + 1)), std::min(cap, h * k)});
  }
  return out;
}
u32 hexOr(const json& v, u32 d) {
  if (!v.is_string()) return d;
  const std::string h = v.get<std::string>();
  return h.size() == 7 && h[0] == '#' ? (u32)std::stoul(h.substr(1), nullptr, 16) : d;
}
vec3 hexRGB(u32 h) { return vec3((h >> 16) & 255, (h >> 8) & 255, h & 255); }

// ------------------------------------------------------------------ a bottle
bool bottle(Item& C) {
  Kit& K = C.K; Shape& S = C.S; const SpriteInfo& I = C.I;
  {   // a glow round the picture, outside its dark outline (the bottle o' enchanting's): not the bottle. (The shimmer of an
      // enchanted potion is the glint's, and its liquid glows: voxel.glsl.)
    const int Rr = S.R;
    std::vector<u8> halo(S.m.size(), 0);
    std::vector<int> q;
    for (int j = 0; j < Rr; j++) for (int i = 0; i < Rr; i++) {
      const size_t k = (size_t)j * Rr + i;
      if (!S.m[k] || S.outline[k]) continue;
      bool edge = i == 0 || j == 0 || i == Rr - 1 || j == Rr - 1;
      for (int d = 0; d < 4 && !edge; d++) { const int u = i + (d == 0) - (d == 1), v = j + (d == 2) - (d == 3); edge = !S.m[(size_t)v * Rr + u]; }
      if (edge && lumOf(S.raw[k]) >= I.edge) { halo[k] = 1; q.push_back((int)k); }
    }
    for (size_t h = 0; h < q.size(); h++) {
      const int k = q[h], i = k % Rr, j = k / Rr;
      for (int d = 0; d < 4; d++) {
        const int u = i + (d == 0) - (d == 1), v = j + (d == 2) - (d == 3);
        if (u < 0 || v < 0 || u >= Rr || v >= Rr) continue;
        const size_t n = (size_t)v * Rr + u;
        if (halo[n] || !S.m[n] || S.outline[n] || lumOf(S.raw[n]) < I.edge) continue;
        halo[n] = 1; q.push_back((int)n);
      }
    }
    if (q.size() * 10 < (size_t)S.count() * 3) for (int k : q) S.m[(size_t)k] = 0;   // (no outline to stop it: no glow, the bottle's own edge)
  }
  Rows R = rowsOf(S);
  if (R.top < 0 || R.bot - R.top < 4) return false;
  const int step = std::max(1, S.R / 16);
  // the liquid's own colour (its data: a potion's, else the family's), to tell a pale one from the glass
  vec3 want = hexRGB(hexOr(C.shape.value("liquid", json()), 0x3A6AD8));
  if (C.def && C.def->props.contains("potion") && C.def->props["potion"].is_object()) want = hexRGB(hexOr(C.def->props["potion"].value("col", json()), 0x3A6AD8));
  const Hsv wh = hsvOf(packRGB(want));
  const bool pale = wh.s < 0.25f;
  auto outline = [&](u32 c) { return lumOf(c) < I.edge; };
  auto glass = [&](u32 c) { const Hsv q = hsvOf(c); return !outline(c) && q.s < 0.22f && lumOf(c) > 135 && !(pale && glm::length(rgb(c) - want) < 34); };
  auto rowHas = [&](int j, const std::function<bool(u32)>& f) { int n = 0; for (int i = 0; i < S.R; i++) if (S.on(i, j) && f(S.col(i, j))) n++; return n; };
  // the cork: the top rows, down to the first with glass in it
  int jc = R.top - 1;
  for (int j = R.top; j <= R.bot; j++) { if (rowHas(j, glass)) break; jc = j; }
  if (jc - R.top + 1 > (R.bot - R.top + 1) * 2 / 5) jc = R.top - 1;   // (no glass near the top: no cork, all glass)
  const int g0 = jc + 1;   // the glass's top row
  int maxW = 0; for (int j = g0; j <= R.bot; j++) maxW = std::max(maxW, R.r[(size_t)j].w());
  int shoulder = g0; for (int j = g0; j <= R.bot; j++) if (R.r[(size_t)j].w() * 10 >= maxW * 7) { shoulder = j; break; }
  // the liquid: from the first row at or just above the shoulder with its colour in it, to the bottom
  const bool empty = C.flag("empty");
  auto liquidPx = [&](u32 c) { return !outline(c) && !glass(c); };
  int jl = -1;
  if (!empty) for (int j = std::max(g0, shoulder - 2 * step); j <= R.bot; j++) if (rowHas(j, liquidPx) >= 2 * step) { jl = j; break; }
  if (!empty && jl < 0) jl = shoulder;
  vec3 liq = want, gl(214, 234, 244);
  {
    vec3 s(0); int n = 0; vec3 gs(0); int gn = 0;
    for (int j = std::max(jl, g0); jl >= 0 && j <= R.bot; j++) for (int i = 0; i < S.R; i++) if (S.on(i, j) && liquidPx(S.col(i, j))) { s += rgb(S.col(i, j)); n++; }
    for (int j = g0; j <= R.bot; j++) for (int i = 0; i < S.R; i++) if (S.on(i, j) && glass(S.col(i, j))) { gs += rgb(S.col(i, j)); gn++; }
    if (n >= 4 && !pale) liq = s / (float)n;
    if (gn >= 3) gl = glm::mix(gs / (float)gn, vec3(214, 234, 244), 0.35f);
  }
  // the glass, clear: bottom to its neck's top
  const int glassP_ = K.paint(glassP(packRGB(gl)));
  std::vector<Ring> G = profile(R, g0, R.bot, step);
  G.front().r *= 0.82f;   // (its foot drawn in)
  turn(K, R.ax, G, {glassP_}, 10, true, jc < R.top);
  // the liquid inside it, its surface lit
  if (!empty && jl >= 0) {
    std::vector<Ring> L = profile(R, jl, R.bot, step, 0.8f);
    L.front().y += S.px * 0.6f; L.front().r *= 0.8f;
    L.back().y = std::min(L.back().y, R.yTop(jl) - S.px * 0.4f);
    std::vector<int> pp;
    for (size_t i = 0; i + 1 < L.size(); i++) pp.push_back(K.paint(flatP(packRGB(liq, VOXEL_LIQUID), i == 0 ? 0.8f : i + 2 < L.size() ? 0.92f : 1.f)));
    turn(K, R.ax, L, pp, 10, true, false);
    flat(K, R.ax, L.back().y, L.back().r, 0, K.paint(flatP(packRGB(glm::min(liq * 1.16f + 10.f, vec3(255)), VOXEL_LIQUID))), 10);   // (its surface)
  }
  // the cork, from the picture: down into the neck, up over its rows, its top rounded
  if (jc >= R.top) {
    const int cork = K.paint(pic()), corkTop = K.paint(pic(1.08f));
    const float neckIn = std::max(S.px, R.half(g0) - S.px * step);
    std::vector<Ring> Cr = {{R.yTop(g0) - S.px * 2 * step, neckIn * 0.95f}};
    std::vector<Ring> P = profile(R, R.top, jc, step, 0.94f);
    for (const Ring& q : P) Cr.push_back(q);
    Cr.back().r *= 0.82f;
    std::vector<int> pp((size_t)Cr.size() - 1, cork); pp.back() = corkTop;
    turn(K, R.ax, Cr, pp, 8, true, true);
  }
  C.fin.stand = true;
  return true;
}

// ------------------------------------------------------------------ a bowl, a bucket
bool bowl(Item& C, bool bucket) {
  Kit& K = C.K; Shape& S = C.S; const SpriteInfo& I = C.I;
  Rows R = rowsOf(S);
  if (R.top < 0 || R.bot - R.top < 4) return false;
  const int step = std::max(1, S.R / 16), H = R.bot - R.top + 1;
  auto outline = [&](u32 c) { return lumOf(c) < I.edge; };
  // the bowl's colour: its bottom rows'
  vec3 bc(0); int bn = 0;
  for (int j = R.bot - std::max(2, H / 4); j <= R.bot; j++) for (int i = 0; i < S.R; i++) if (S.on(i, j) && !outline(S.col(i, j))) { bc += rgb(S.col(i, j)); bn++; }
  if (!bn) return false;
  bc /= (float)bn;
  auto content = [&](u32 c) { return !outline(c) && glm::length(rgb(c) - bc) > 62; };
  // the contents: the lowest row (in its top two thirds) where they are most of it; the rim just under
  int jr = R.top;
  for (int j = R.top; j <= R.top + H * 2 / 3; j++) {
    int n = 0, in = 0;
    for (int i = 0; i < S.R; i++) if (S.on(i, j) && !outline(S.col(i, j))) { in++; if (content(S.col(i, j))) n++; }
    if (in > 0 && n * 100 >= in * 35) jr = j + 1;
  }
  if (C.num("rim", -1) >= 0) jr = R.top + (int)std::lround(C.num("rim", 0) * H);
  jr = clampv(jr, R.top, R.bot - 2);
  const int face = K.paint(pic()), lip = K.paint(pic(1.06f));
  // the vessel, foot to rim
  std::vector<Ring> V = profile(R, jr, R.bot, step);
  V.front().r *= 0.78f;
  float rRim = 0; for (int j = jr; j <= std::min(R.bot, jr + 2 * step); j++) rRim = std::max(rRim, R.half(j));
  if (bucket) rRim = std::max(rRim, V.back().r);
  V.back().r = rRim;
  const float yRim = V.back().y, yS = yRim - S.px * 1.2f * step;
  // its lip: a flat ring round the top, then in and down to the contents
  V.push_back({yRim + S.px * 0.5f, rRim * 0.98f});
  std::vector<int> pp(V.size() - 1, face); pp.back() = lip;
  turn(K, R.ax, V, pp, 12, true, false);
  flat(K, R.ax, yRim + S.px * 0.5f, rRim * 0.98f, rRim * 0.86f, lip, 12);
  // inside the lip, down to the contents (planes facing in, toward the middle)
  {
    const int n = 12; const float kc = 1.f / std::cos(PI / n);
    for (int i = 0; i < n; i++) {
      const float a0 = PI / n + TAU * i / n, a1 = PI / n + TAU * (i + 1) / n;
      auto P = [&](float a, float y, float r) { return vec3(R.ax + std::cos(a) * r * kc, y, std::sin(a) * r * kc); };
      const vec3 a = P(a0, yRim + S.px * 0.5f, rRim * 0.86f), b = P(a1, yRim + S.px * 0.5f, rRim * 0.86f), c = P(a1, yS, rRim * 0.84f), d = P(a0, yS, rRim * 0.84f);
      K.quad(a, b, c, d, face, vec3(R.ax, 0, 0) - (a + c) * 0.5f * vec3(1, 0, 1) + vec3(0, 0, 0));
    }
  }
  // the contents: a surface painted from the picture's (its far edge up the picture, its near edge down), or a heap of
  // them over it, turned on the picture's rows above the rim
  const float rS = rRim * 0.84f;
  float yc = yRim + (R.yTop(R.top) - yRim) * 0.5f, kz = (R.yTop(R.top) - yRim) * 0.5f / std::max(rS, 1e-3f);
  if (jr <= R.top + step) { yc = yRim - S.px; kz = 0.05f; }   // (an empty bowl: its own inside)
  Paint sp = picZ(vec2(0, -kz), vec2(0, yc - yS));
  const int surf = K.paint(sp);
  flat(K, R.ax, yS, rS, 0, surf, 12);
  if (C.flag("heap") && jr > R.top + step) {
    std::vector<Ring> Hp = profile(R, R.top, jr - 1, step, 1.f, rS * 1.02f);
    Hp.front() = {yS, rS};
    Hp.back().r *= 0.6f;
    Hp.push_back({Hp.back().y + S.px * 0.3f, 0.f});
    turn(K, R.ax, Hp, {face}, 10, false, false, 0.95f);
  }
  if (bucket) {   // its handle, up over the top
    vec3 hc = bc * 0.72f;
    const int hp = K.paint(flatP(packRGB(hc)));
    lpi::loop(K, vec3(R.ax, yRim, 0), vec3(1, 0, 0), vec3(0, 1, 0), rRim * 1.04f, rRim * 0.55f, 16, S.px * 0.9f, S.px * 0.9f, hp, 4);
  }
  C.fin.stand = true;
  return true;
}

// ------------------------------------------------------------------ a tankard
bool mug(Item& C) {
  Kit& K = C.K; Shape& S = C.S; const SpriteInfo& I = C.I;
  Rows R = rowsOf(S);
  if (R.top < 0 || R.bot - R.top < 4) return false;
  const int step = std::max(1, S.R / 16);
  auto outline = [&](u32 c) { return lumOf(c) < I.edge; };
  auto foamy = [&](u32 c) { return !outline(c) && hsvOf(c).s < 0.25f && lumOf(c) > 150; };
  // the head of foam: the top rows mostly foam
  int jf = R.top - 1;
  for (int j = R.top; j <= R.bot; j++) {
    int n = 0, in = 0;
    for (int i = 0; i < S.R; i++) if (S.on(i, j) && !outline(S.col(i, j))) { in++; if (foamy(S.col(i, j))) n++; }
    if (in == 0 || n * 2 >= in) jf = j; else break;
  }
  const int b0 = jf + 1;
  if (R.bot - b0 < 3) return false;
  // the body: its usual width (the handle stands out of it on one side)
  std::vector<int> ws; for (int j = b0; j <= R.bot; j++) if (R.r[(size_t)j].ok()) ws.push_back(R.r[(size_t)j].w());
  std::nth_element(ws.begin(), ws.begin() + (long)ws.size() / 2, ws.end());
  const int wMed = ws[ws.size() / 2];
  std::vector<float> lefts; for (int j = b0; j <= R.bot; j++) if (std::abs(R.r[(size_t)j].w() - wMed) <= step) lefts.push_back((float)R.r[(size_t)j].lo);
  std::nth_element(lefts.begin(), lefts.begin() + (long)lefts.size() / 2, lefts.end());
  const float lo = lefts.empty() ? (float)R.r[(size_t)b0].lo : lefts[lefts.size() / 2];
  const float rb = wMed * S.px * 0.5f, ax = (lo + wMed * 0.5f) * S.px - 0.5f;
  // the hoops: rows coloured unlike the staves stand out a little
  vec3 mean(0); int mn = 0;
  for (int j = b0; j <= R.bot; j++) for (int i = 0; i < S.R; i++) if (S.on(i, j) && !outline(S.col(i, j)) && std::fabs(S.at(i, j).x - ax) < rb) { mean += rgb(S.col(i, j)); mn++; }
  if (mn) mean /= (float)mn;
  auto hoop = [&](int j) {
    vec3 s(0); int n = 0;
    for (int i = 0; i < S.R; i++) if (S.on(i, j) && !outline(S.col(i, j)) && std::fabs(S.at(i, j).x - ax) < rb) { s += rgb(S.col(i, j)); n++; }
    return n > 0 && glm::length(s / (float)n - mean) > 40;
  };
  const int face = K.paint(pic()), band = K.paint(pic(0.9f));
  std::vector<Ring> B = {{R.yBot(R.bot), rb * 0.9f}};
  std::vector<int> pp;
  // (a run of bands alike is one stretch: two rings for each hoop or stretch of staves)
  for (int j = R.bot; j >= b0;) {
    const bool h = hoop(j);
    int k = j; while (k - step >= b0 && hoop(k - step) == h) k -= step;
    const float r = rb * (h ? 1.06f : 1.f);
    B.push_back({R.yBot(j) + S.px * 0.15f, r}); B.push_back({R.yTop(std::max(b0, k - step + 1)) - S.px * 0.15f, r});
    pp.push_back(face); pp.push_back(h ? band : face);
    j = k - step;
  }
  turn(K, ax, B, pp, 10, true, jf < R.top, 1.f);
  // the foam: a soft dome over the rim
  if (jf >= R.top) {
    flat(K, ax, B.back().y, B.back().r, rb * 0.9f, band, 10);   // (the rim it sits in)
    std::vector<Ring> F = {{B.back().y, rb * 0.92f}};
    for (const Ring& q : profile(R, R.top, jf, step, 1.f, rb * 1.06f)) if (q.y > F.back().y) F.push_back(q);
    F.back().r *= 0.7f;
    F.push_back({F.back().y + S.px * 0.6f, 0.f});
    turn(K, ax, F, {K.paint(pic(1.06f))}, 10, false, false);
  }
  // the handle: where the picture stands out of the body on one side
  int ja = -1, jb = -1; float out = 0, side = 1;
  for (int j = b0; j <= R.bot; j++) {
    const auto& w = R.r[(size_t)j];
    const float l = w.lo * S.px - 0.5f, r = (w.hi + 1) * S.px - 0.5f;
    const float ol = (ax - rb) - l, orr = r - (ax + rb);
    const float o = std::max(ol, orr);
    if (o > S.px * 0.9f) { if (ja < 0) ja = j; jb = j; if (o > out) { out = o; side = orr >= ol ? 1.f : -1.f; } }
  }
  if (ja >= 0 && jb > ja) {
    const float ya = R.yTop(ja), yb = R.yBot(jb), ry = (ya - yb) * 0.5f - S.px * 0.5f;
    const float th = std::max(S.px * 0.9f, out * 0.28f);
    lpi::loop(K, vec3(ax + side * rb, (ya + yb) * 0.5f, 0), vec3(side, 0, 0), vec3(0, 1, 0), out - th * 0.5f + S.px * 0.3f, ry, 12, th, th * 0.9f, K.paint(pic(0.95f)), 5);
  }
  C.fin.stand = true;
  return true;
}

} // namespace

bool buildVessel(const std::string& f, Item& C) {
  if (f == "bottle") return bottle(C);
  if (f == "bowl") return bowl(C, false);
  if (f == "bucket") return bowl(C, true);
  if (f == "mug") return mug(C);
  return false;
}

} // namespace dq::lpc
