// assets/item_lowpoly_goods.cpp — see item_lowpoly_goods.h: which items are ours, the picture read as shapes (its pieces,
// their outlines traced and straightened, insets, triangles), and the families picked by "lpGoods".
#include "assets/item_lowpoly_goods.h"
#include "assets/item_build.h"
#include <algorithm>
#include <cmath>
#include <deque>
#include <map>

namespace dq {

namespace lpg {

// ------------------------------------------------------------------ pieces
namespace {
// a chamfer distance (3-4) inside a mask, in texels: how far each texel lies from the nearest clear one (or the edge)
std::vector<float> distanceIn(const std::vector<u8>& m, int R) {
  const float BIG = 1e6f;
  std::vector<float> d((size_t)R * R);
  for (int i = 0; i < R * R; i++) d[(size_t)i] = m[(size_t)i] ? BIG : 0;
  auto at = [&](int x, int y) { return x < 0 || y < 0 || x >= R || y >= R ? 0.f : d[(size_t)y * R + x]; };
  for (int y = 0; y < R; y++) for (int x = 0; x < R; x++) {
    float& v = d[(size_t)y * R + x]; if (v == 0) continue;
    v = std::min({v, at(x - 1, y) + 1, at(x, y - 1) + 1, at(x - 1, y - 1) + 1.414f, at(x + 1, y - 1) + 1.414f});
  }
  for (int y = R - 1; y >= 0; y--) for (int x = R - 1; x >= 0; x--) {
    float& v = d[(size_t)y * R + x]; if (v == 0) continue;
    v = std::min({v, at(x + 1, y) + 1, at(x, y + 1) + 1, at(x + 1, y + 1) + 1.414f, at(x - 1, y + 1) + 1.414f});
  }
  return d;
}
}  // namespace

Piece pieceOfMask(int R, std::vector<u8> m, int keepHoles) {
  Piece p; p.R = R;
  // small holes filled (a speck of clear inside): what is left clear inside is a real hole (a key's bow)
  {
    std::vector<int> lab((size_t)R * R, -1);
    for (int s = 0; s < R * R; s++) {
      if (m[(size_t)s] || lab[(size_t)s] >= 0) continue;
      std::vector<int> q{s}; lab[(size_t)s] = s; bool border = false;
      for (size_t k = 0; k < q.size(); k++) {
        const int x = q[k] % R, y = q[k] / R;
        if (x == 0 || y == 0 || x == R - 1 || y == R - 1) border = true;
        const int D[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
        for (auto& dd : D) {
          const int nx = x + dd[0], ny = y + dd[1];
          if (nx < 0 || ny < 0 || nx >= R || ny >= R) continue;
          const int n = ny * R + nx;
          if (m[(size_t)n] || lab[(size_t)n] >= 0) continue;
          lab[(size_t)n] = s; q.push_back(n);
        }
      }
      if (!border && (int)q.size() < keepHoles) for (int k : q) m[(size_t)k] = 1;
    }
  }
  p.m = std::move(m);
  const float px = 1.f / R;
  double sx = 0, sy = 0;
  for (int j = 0; j < R; j++) for (int i = 0; i < R; i++) if (p.m[(size_t)j * R + i]) {
    const float x = (i + 0.5f) * px - 0.5f, y = 0.5f - (j + 0.5f) * px;
    sx += x; sy += y; p.n++;
    p.lo = glm::min(p.lo, vec2(x - px * 0.5f, y - px * 0.5f)); p.hi = glm::max(p.hi, vec2(x + px * 0.5f, y + px * 0.5f));
  }
  if (!p.n) return p;
  p.mid = vec2((float)(sx / p.n), (float)(sy / p.n));
  float cxx = 0, cxy = 0, cyy = 0;
  for (int j = 0; j < R; j++) for (int i = 0; i < R; i++) if (p.m[(size_t)j * R + i]) {
    const vec2 d = vec2((i + 0.5f) * px - 0.5f, 0.5f - (j + 0.5f) * px) - p.mid;
    cxx += d.x * d.x; cxy += d.x * d.y; cyy += d.y * d.y;
  }
  const float ang = 0.5f * std::atan2(2 * cxy, cxx - cyy);
  p.axis = vec2(std::cos(ang), std::sin(ang));
  if (p.axis.x + p.axis.y < 0) p.axis = -p.axis;   // (pointing up the picture, or to the right)
  const vec2 b(-p.axis.y, p.axis.x);
  float a0 = 1e9f, a1 = -1e9f, b0 = 1e9f, b1 = -1e9f;
  for (int j = 0; j < R; j++) for (int i = 0; i < R; i++) if (p.m[(size_t)j * R + i]) {
    for (int c = 0; c < 4; c++) {
      const vec2 q = vec2((i + (c & 1)) * px - 0.5f, 0.5f - (j + (c >> 1)) * px) - p.mid;
      a0 = std::min(a0, glm::dot(q, p.axis)); a1 = std::max(a1, glm::dot(q, p.axis));
      b0 = std::min(b0, glm::dot(q, b)); b1 = std::max(b1, glm::dot(q, b));
    }
  }
  p.len = a1 - a0; p.wid = b1 - b0;
  const std::vector<float> d = distanceIn(p.m, R);
  float mx = 0; for (float v : d) mx = std::max(mx, v);
  p.thick = std::max(0.5f, mx - 0.5f) * px;
  return p;
}

Shape shapeOf(const SpriteInfo& I, int minPx, int holes) {
  Shape S; S.R = I.R;
  const int R = I.R;
  if (I.empty()) return S;
  S.m.assign((size_t)R * R, 0);
  for (const SpritePx& q : I.px) S.m[(size_t)q.j * R + q.i] = 1;
  std::vector<int> lab((size_t)R * R, -1);
  std::vector<std::vector<int>> comps;
  for (int s = 0; s < R * R; s++) {
    if (!S.m[(size_t)s] || lab[(size_t)s] >= 0) continue;
    std::vector<int> q{s}; lab[(size_t)s] = (int)comps.size();
    for (size_t k = 0; k < q.size(); k++) {
      const int x = q[k] % R, y = q[k] / R;
      for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
        const int nx = x + dx, ny = y + dy;
        if (nx < 0 || ny < 0 || nx >= R || ny >= R) continue;
        const int n = ny * R + nx;
        if (!S.m[(size_t)n] || lab[(size_t)n] >= 0) continue;
        lab[(size_t)n] = (int)comps.size(); q.push_back(n);
      }
    }
    comps.push_back(std::move(q));
  }
  std::sort(comps.begin(), comps.end(), [](const std::vector<int>& a, const std::vector<int>& b) { return a.size() > b.size(); });
  const int keepHoles = holes > 0 ? holes : std::max(3, R * R / 110);   // (a hole of a few texels is a real one: 3 at 16, 9 at 32)
  for (size_t c = 0; c < comps.size(); c++) {
    if (c > 0 && ((int)comps[c].size() < minPx || comps[c].size() * 12 < comps[0].size())) continue;
    std::vector<u8> m((size_t)R * R, 0);
    for (int k : comps[c]) m[(size_t)k] = 1;
    Piece p = pieceOfMask(R, std::move(m), keepHoles);
    S.lo = glm::min(S.lo, p.lo); S.hi = glm::max(S.hi, p.hi);
    S.pieces.push_back(std::move(p));
  }
  return S;
}

void refill(SpriteInfo& I, bool deep) {
  const int R = I.R;
  if (I.empty()) return;
  std::vector<float> lum((size_t)R * R, -1);
  for (const SpritePx& p : I.px) lum[(size_t)p.j * R + p.i] = p.lum;
  auto op = [&](int i, int j) { return i >= 0 && j >= 0 && i < R && j < R && lum[(size_t)j * R + i] >= 0; };
  std::vector<u8> rim((size_t)R * R, 0);
  for (const SpritePx& p : I.px) rim[(size_t)p.j * R + p.i] = !op(p.i + 1, p.j) || !op(p.i - 1, p.j) || !op(p.i, p.j + 1) || !op(p.i, p.j - 1);
  std::vector<u8> outline((size_t)R * R, 0);
  bool anyBody = false;
  // (a rim texel with nothing inside it, a thin thing's, is judged against the picture's lighter half)
  std::vector<float> ls; for (const SpritePx& p : I.px) ls.push_back(p.lum);
  std::sort(ls.begin(), ls.end());
  float light = 0; for (size_t i = ls.size() / 2; i < ls.size(); i++) light += ls[i];
  light /= (float)std::max<size_t>(1, ls.size() - ls.size() / 2);
  for (const SpritePx& p : I.px) {
    const size_t k = (size_t)p.j * R + p.i;
    if (rim[k]) {   // (dark against what lies inside it)
      float in = 0; int n = 0;
      for (int dj = -1; dj <= 1; dj++) for (int di = -1; di <= 1; di++) if (op(p.i + di, p.j + dj) && !rim[(size_t)(p.j + dj) * R + p.i + di]) { in += lum[(size_t)(p.j + dj) * R + p.i + di]; n++; }
      outline[k] = p.lum < I.edge || p.lum < (n ? in / n : light) * 0.7f;
    }
  }
  if (deep)   // (an outline two texels thick: the dark texel just inside a dark rim one goes with it)
    for (const SpritePx& p : I.px) {
      const size_t k = (size_t)p.j * R + p.i;
      if (rim[k] || p.lum >= I.edge) continue;
      const int D[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
      for (auto& d : D) {
        const int ii = p.i + d[0], jj = p.j + d[1];
        if (op(ii, jj) && rim[(size_t)jj * R + ii] && outline[(size_t)jj * R + ii]) { outline[k] = 2; break; }
      }
    }
  for (const SpritePx& p : I.px) if (!outline[(size_t)p.j * R + p.i]) anyBody = true;
  std::fill(I.fill.begin(), I.fill.end(), 0u);
  std::deque<int> q;
  for (const SpritePx& p : I.px) { const int k = p.j * R + p.i; if (!anyBody || !outline[(size_t)k]) { I.fill[(size_t)k] = I.raw[(size_t)k] | 0xFF000000u; q.push_back(k); } }
  while (!q.empty()) {
    const int k = q.front(); q.pop_front();
    const int i = k % R, j = k / R;
    const int D[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (auto& d : D) {
      const int ii = i + d[0], jj = j + d[1];
      if (ii < 0 || jj < 0 || ii >= R || jj >= R) continue;
      const int n = jj * R + ii;
      if (!I.fill[(size_t)n]) { I.fill[(size_t)n] = I.fill[(size_t)k]; q.push_back(n); }
    }
  }
}

// ------------------------------------------------------------------ outlines
namespace {
float segDist(vec2 p, vec2 a, vec2 b) {
  const vec2 ab = b - a; const float L = glm::dot(ab, ab);
  const float t = L > 1e-12f ? clampv(glm::dot(p - a, ab) / L, 0.f, 1.f) : 0.f;
  return glm::length(p - (a + ab * t));
}
// Douglas-Peucker on an open chain (both ends kept)
void dpChain(const std::vector<vec2>& P, size_t i0, size_t i1, float tol, std::vector<u8>& keep) {
  if (i1 <= i0 + 1) return;
  float best = -1; size_t bi = i0;
  for (size_t i = i0 + 1; i < i1; i++) { const float d = segDist(P[i], P[i0], P[i1]); if (d > best) { best = d; bi = i; } }
  if (best > tol) { keep[bi] = 1; dpChain(P, i0, bi, tol, keep); dpChain(P, bi, i1, tol, keep); }
}
std::vector<vec2> simplifyLoop(const std::vector<vec2>& P, float tol) {
  const size_t n = P.size();
  if (n < 4) return P;
  // split at the point farthest from the first, then each half
  size_t far = 0; float fd = -1;
  for (size_t i = 1; i < n; i++) { const float d = glm::length(P[i] - P[0]); if (d > fd) { fd = d; far = i; } }
  std::vector<vec2> Q(P); Q.push_back(P[0]);
  std::vector<u8> keep(Q.size(), 0);
  keep[0] = keep[far] = keep[Q.size() - 1] = 1;
  dpChain(Q, 0, far, tol, keep);
  dpChain(Q, far, Q.size() - 1, tol, keep);
  std::vector<vec2> out;
  for (size_t i = 0; i + 1 < Q.size(); i++) if (keep[i]) out.push_back(Q[i]);
  return out;
}
}  // namespace

float polyArea(const std::vector<vec2>& P) {
  float a = 0;
  for (size_t i = 0; i < P.size(); i++) { const vec2 p = P[i], q = P[(i + 1) % P.size()]; a += p.x * q.y - q.x * p.y; }
  return a * 0.5f;
}

Loops outlineOf(const Piece& pc, float tol, int maxPts) {
  const int R = pc.R;
  auto in = [&](int i, int j) { return i >= 0 && j >= 0 && i < R && j < R && pc.m[(size_t)j * R + i]; };
  // directed edges round the texels, the inside on their left (y up: Y = R - j)
  struct E { ivec2 a, b; };
  std::vector<E> edges;
  for (int j = 0; j < R; j++) for (int i = 0; i < R; i++) if (in(i, j)) {
    const int Y0 = R - j - 1, Y1 = R - j;
    if (!in(i, j + 1)) edges.push_back({{i, Y0}, {i + 1, Y0}});
    if (!in(i + 1, j)) edges.push_back({{i + 1, Y0}, {i + 1, Y1}});
    if (!in(i, j - 1)) edges.push_back({{i + 1, Y1}, {i, Y1}});
    if (!in(i - 1, j)) edges.push_back({{i, Y1}, {i, Y0}});
  }
  std::multimap<std::pair<int, int>, size_t> from;
  for (size_t k = 0; k < edges.size(); k++) from.insert({{edges[k].a.x, edges[k].a.y}, k});
  std::vector<u8> used(edges.size(), 0);
  std::vector<std::vector<vec2>> raw;
  for (size_t s = 0; s < edges.size(); s++) {
    if (used[s]) continue;
    std::vector<vec2> loop;
    size_t k = s;
    while (!used[k]) {
      used[k] = 1;
      const E& e = edges[k];
      loop.push_back(vec2((e.a.x + e.b.x) * 0.5f, (e.a.y + e.b.y) * 0.5f));   // (the edge's middle)
      // the next edge from its end: at a corner two texels share (only diagonally), the rightmost turn (keeps them one)
      const ivec2 dir = e.b - e.a;
      size_t best = SIZE_MAX; int bestTurn = 9;
      auto r = from.equal_range({e.b.x, e.b.y});
      for (auto it = r.first; it != r.second; ++it) {
        if (used[it->second]) continue;
        const ivec2 nd = edges[it->second].b - edges[it->second].a;
        const int cr = dir.x * nd.y - dir.y * nd.x, dt = dir.x * nd.x + dir.y * nd.y;
        const int turn = cr < 0 ? 0 : dt > 0 ? 1 : 2;   // right, straight, left
        if (turn < bestTurn) { bestTurn = turn; best = it->second; }
      }
      if (best == SIZE_MAX) break;
      k = best;
    }
    if (loop.size() >= 3) raw.push_back(std::move(loop));
  }
  // straightened, in model space; the outer loop first (the biggest, counter-clockwise), holes after (clockwise)
  Loops out;
  const float px = 1.f / R;
  for (float t = tol; ; t *= 1.35f) {
    out.clear();
    size_t total = 0;
    for (auto& L : raw) {
      std::vector<vec2> s = simplifyLoop(L, t);
      if (s.size() < 3) continue;
      for (vec2& q : s) q = vec2(q.x * px - 0.5f, q.y * px - 0.5f);
      if (std::fabs(polyArea(s)) < px * px * 0.6f) continue;
      total += s.size();
      out.push_back(std::move(s));
    }
    if ((int)total <= maxPts || t > 4) break;
  }
  std::sort(out.begin(), out.end(), [](const std::vector<vec2>& a, const std::vector<vec2>& b) { return polyArea(a) > polyArea(b); });
  return out;
}

float distToLoops(vec2 p, const Loops& L) {
  float d = 1e9f;
  for (auto& P : L) for (size_t i = 0; i < P.size(); i++) d = std::min(d, segDist(p, P[i], P[(i + 1) % P.size()]));
  return d;
}
bool insideLoops(vec2 p, const Loops& L) {
  bool in = false;
  for (auto& P : L) for (size_t i = 0, j = P.size() - 1; i < P.size(); j = i++)
    if ((P[i].y > p.y) != (P[j].y > p.y) && p.x < (P[j].x - P[i].x) * (p.y - P[i].y) / (P[j].y - P[i].y) + P[i].x) in = !in;
  return in;
}

std::vector<vec2> insetLoop(const std::vector<vec2>& P, const Loops& all, float d) {
  const size_t n = P.size();
  std::vector<vec2> out(n);
  for (size_t i = 0; i < n; i++) {
    const vec2 a = P[(i + n - 1) % n], b = P[i], c = P[(i + 1) % n];
    auto lft = [](vec2 v) { const float L = glm::length(v); return L > 1e-9f ? vec2(-v.y, v.x) / L : vec2(0); };
    vec2 nb = lft(b - a) + lft(c - b);
    if (glm::dot(nb, nb) < 1e-10f) nb = lft(c - a);
    if (glm::dot(nb, nb) < 1e-10f) { out[i] = b; continue; }
    nb = glm::normalize(nb);
    // march in along the bisector: stop at d from the outline, or where the distance stops growing (the middle line)
    const float step = std::max(d / 10.f, 0.002f);
    vec2 best = b; float bd = 0;
    for (float s = step; s < d * 4.f + step; s += step) {
      const vec2 q = b + nb * s;
      if (!insideLoops(q, all)) break;
      const float dq = distToLoops(q, all);
      if (dq + 1e-5f < bd) break;
      best = q; bd = dq;
      if (dq >= d) break;
    }
    out[i] = best;
  }
  return out;
}

std::vector<std::array<int, 3>> triangulate(const std::vector<vec2>& P) {
  std::vector<std::array<int, 3>> T;
  const int n = (int)P.size();
  if (n < 3) return T;
  std::vector<int> V(n);
  for (int i = 0; i < n; i++) V[(size_t)i] = i;
  if (polyArea(P) < 0) std::reverse(V.begin(), V.end());
  auto cross = [](vec2 o, vec2 a, vec2 b) { return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x); };
  auto inTri = [&](vec2 p, vec2 a, vec2 b, vec2 c) { return cross(a, b, p) > 1e-9f && cross(b, c, p) > 1e-9f && cross(c, a, p) > 1e-9f; };
  int guard = n * n + 8;
  while (V.size() > 3 && guard-- > 0) {
    const int m = (int)V.size();
    int ear = -1;
    for (int i = 0; i < m && ear < 0; i++) {
      const vec2 a = P[(size_t)V[(size_t)((i + m - 1) % m)]], b = P[(size_t)V[(size_t)i]], c = P[(size_t)V[(size_t)((i + 1) % m)]];
      if (cross(a, b, c) <= 1e-10f) continue;
      bool ok = true;
      for (int k = 0; k < m && ok; k++) {
        if (k == i || k == (i + m - 1) % m || k == (i + 1) % m) continue;
        const vec2 q = P[(size_t)V[(size_t)k]];
        if (q == a || q == b || q == c) continue;
        if (inTri(q, a, b, c)) ok = false;
      }
      if (ok) ear = i;
    }
    if (ear < 0) {   // (degenerate: clip the flattest corner and go on)
      float best = 1e9f;
      for (int i = 0; i < m; i++) {
        const float ar = std::fabs(cross(P[(size_t)V[(size_t)((i + m - 1) % m)]], P[(size_t)V[(size_t)i]], P[(size_t)V[(size_t)((i + 1) % m)]]));
        if (ar < best) { best = ar; ear = i; }
      }
    }
    T.push_back({V[(size_t)((ear + m - 1) % m)], V[(size_t)ear], V[(size_t)((ear + 1) % m)]});
    V.erase(V.begin() + ear);
  }
  if (V.size() == 3) T.push_back({V[0], V[1], V[2]});
  return T;
}

// one polygon of an outer loop and its holes (each hole joined to the outer by a seam from its rightmost point)
std::vector<vec2> bridged(const Loops& L) {
  if (L.empty()) return {};
  std::vector<vec2> out = L[0];
  std::vector<size_t> holes;
  for (size_t h = 1; h < L.size(); h++) holes.push_back(h);
  auto rightmost = [&](size_t h) { size_t r = 0; for (size_t i = 1; i < L[h].size(); i++) if (L[h][i].x > L[h][r].x) r = i; return r; };
  std::sort(holes.begin(), holes.end(), [&](size_t a, size_t b) { return L[a][rightmost(a)].x > L[b][rightmost(b)].x; });
  auto crosses = [](vec2 a, vec2 b, vec2 c, vec2 d) {
    auto cr = [](vec2 o, vec2 p, vec2 q) { return (p.x - o.x) * (q.y - o.y) - (p.y - o.y) * (q.x - o.x); };
    const float d1 = cr(c, d, a), d2 = cr(c, d, b), d3 = cr(a, b, c), d4 = cr(a, b, d);
    return ((d1 > 1e-9f && d2 < -1e-9f) || (d1 < -1e-9f && d2 > 1e-9f)) && ((d3 > 1e-9f && d4 < -1e-9f) || (d3 < -1e-9f && d4 > 1e-9f));
  };
  for (size_t h : holes) {
    const std::vector<vec2>& H = L[h];
    const size_t hi = rightmost(h);
    const vec2 hp = H[hi];
    // the nearest point of what we have that the seam reaches without crossing an edge
    size_t best = SIZE_MAX; float bd = 1e9f;
    for (size_t i = 0; i < out.size(); i++) {
      const float d = glm::length(out[i] - hp);
      if (d >= bd) continue;
      bool clear = true;
      for (size_t k = 0; k < out.size() && clear; k++) if (crosses(hp, out[i], out[k], out[(k + 1) % out.size()])) clear = false;
      for (size_t g = 1; g < L.size() && clear; g++) for (size_t k = 0; k < L[g].size() && clear; k++) if (crosses(hp, out[i], L[g][k], L[g][(k + 1) % L[g].size()])) clear = false;
      if (clear) { bd = d; best = i; }
    }
    if (best == SIZE_MAX) continue;   // (no clear seam: the hole is left filled)
    std::vector<vec2> next(out.begin(), out.begin() + (long)best + 1);
    for (size_t k = 0; k <= H.size(); k++) next.push_back(H[(hi + k) % H.size()]);
    next.push_back(out[best]);
    next.insert(next.end(), out.begin() + (long)best + 1, out.end());
    out = std::move(next);
  }
  return out;
}

std::vector<vec2> convexHull(std::vector<vec2> P, size_t n) {
  std::sort(P.begin(), P.end(), [](vec2 a, vec2 b) { return a.x < b.x || (a.x == b.x && a.y < b.y); });
  P.erase(std::unique(P.begin(), P.end()), P.end());
  if (P.size() < 3) return P;
  auto cr = [](vec2 o, vec2 a, vec2 b) { return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x); };
  std::vector<vec2> H(2 * P.size());
  size_t k = 0;
  for (size_t i = 0; i < P.size(); i++) { while (k >= 2 && cr(H[k - 2], H[k - 1], P[i]) <= 0) k--; H[k++] = P[i]; }
  for (size_t i = P.size() - 1, t = k + 1; i > 0; i--) { while (k >= t && cr(H[k - 2], H[k - 1], P[i - 1]) <= 0) k--; H[k++] = P[i - 1]; }
  H.resize(k - 1);
  while (H.size() > n) {   // (the corner that bends the outline least goes first)
    size_t best = 0; float bend = 1e9f;
    for (size_t i = 0; i < H.size(); i++) {
      const float a = std::fabs(cr(H[(i + H.size() - 1) % H.size()], H[i], H[(i + 1) % H.size()]));
      if (a < bend) { bend = a; best = i; }
    }
    H.erase(H.begin() + (long)best);
  }
  return H;
}

// ------------------------------------------------------------------ which family
namespace {
const json* specOf(const ItemDef* d) {
  if (!d || !d->props.contains("lpGoods")) return nullptr;
  const json& j = d->props["lpGoods"];
  return j.is_object() ? &j : nullptr;
}
}  // namespace

}  // namespace lpg

using namespace lpg;

namespace {
// "mc:<item>:<material>": an ingot or a head of some makeup (core/tool_parts.h partToolModelKey), its metal that material's
bool castKey(const std::string& key, std::string& item, std::string& mat, const char* prefix = "mc:") {
  if (key.size() < 4 || key.compare(0, 3, prefix) != 0) return false;
  const size_t a = key.find(':', 3);
  if (a == std::string::npos) return false;
  item = key.substr(3, a - 3); mat = key.substr(a + 1);
  return true;
}
}  // namespace

bool goodsItemKey(const std::string& key) {
  std::string item, mat;
  if (castKey(key, item, mat) || castKey(key, item, mat, "mf:")) return specOf(reg().item(item)) != nullptr;
  return specOf(reg().item(key)) != nullptr;
}

bool buildGoodsItem(const std::string& keyIn, const TileSet& ts, VoxelModel& out) {
  std::string key = keyIn, castMat;
  MixSpec cast;
  std::string filled;   // (a filled mold: "mf:<mold>:<material>")
  { std::string item; if (castKey(keyIn, item, castMat)) { key = item; cast.mats = {castMat}; } else if (castKey(keyIn, item, filled, "mf:")) key = item; }
  const ItemDef* def = reg().item(key);
  const json* P = specOf(def);
  if (!P) return false;
  int tile = -1;
  if (def->icon.rfind("block:", 0) == 0) {   // (a block's picture: its first face)
    if (const BlockId b = reg().blockId(def->icon.substr(6))) tile = reg().block(b).faces[0];
  } else { auto it = ts.index.find(def->icon == "white_wool" ? "wool" : def->icon); if (it != ts.index.end()) tile = it->second; }
  SpriteInfo I = SpriteInfo::of(ts, tile);
  const std::string fam = P->value("f", std::string("relief"));
  // (a bar, a turned thing, a cut stone, a heap, a ball: their pictures' dark sides and facet lines are shading the planes do themselves,
  // so they go as the tools' and materials' do; the rest keep their dark bodies, a disc's vinyl, a star chart's night,
  // and lose only their outlines, a texel or two thick round the rim; "keep": only the rim's single texel)
  const std::string fillMode = P->value("fill", std::string(fam == "ingot" || fam == "lathe" || fam == "gem" || fam == "heap" || fam == "ball" ? "kit" : "auto"));
  if (fillMode != "kit") refill(I, fillMode != "keep");
  const bool noPicture = fam == "pottery" || fam == "vehicle";   // (thrown from its profile, painted from the pack's clay)
  if (I.empty() && !noPicture) return false;
  Kit K(ts, I);
  GCtx C{K, I, ts, key, def, *P, {}, shapeOf(I, P->value("minPx", 2), P->value("holes", -1))};
  C.fin.sz = itemSize(key);
  C.metal = filled;
  bool ok = false;
  if (fam == "lathe") ok = buildLathe(C);
  else if (fam == "ingot") ok = buildIngot(C);
  else if (fam == "gem") ok = buildGem(C);
  else if (fam == "book") ok = buildBook(C);
  else if (fam == "disc") ok = buildDisc(C);
  else if (fam == "dial") ok = buildDial(C);
  else if (fam == "pouch") ok = buildPouch(C);
  else if (fam == "pottery") ok = buildPottery(C);
  else if (fam == "ball") ok = buildBall(C);
  else if (fam == "box") ok = buildBox(C);
  else if (fam == "bucket") ok = buildBucket(C);
  else if (fam == "heap") ok = buildHeap(C);
  else if (fam == "arrow") ok = buildArrow(C);
  else if (fam == "vehicle") { if (!buildVehicle(C)) return false; ok = true; }   // (no picture to fall back on: its voxel model)
  if (!ok) { K.quads.clear(); if (!I.empty()) ok = buildRelief(C); }
  if (!ok || K.quads.empty()) return false;
  if (C.fin.stand && C.fin.sz != 1) {   // (a thing that stands keeps its foot on the ground when it's drawn smaller, as the voxel models do)
    float foot = 1e9f;
    for (const LQuad& q : K.quads) for (const LVert& v : q.v) foot = std::min(foot, v.p.y);
    const float dy = -0.5f / C.fin.sz - foot;
    for (LQuad& q : K.quads) for (LVert& v : q.v) v.p.y += dy;
    for (Paint& p : K.paints) if (p.mode == Paint::Pic) p.off.y -= dy;   // (painted from the same place on its picture)
  }
  if (cast.any()) C.fin.mix = &cast;   // (its metal recoloured as the voxel model's is: the material's colour, the picture's shading)
  K.finish(out, C.fin);
  out.key = keyIn;
  return true;
}

} // namespace dq
