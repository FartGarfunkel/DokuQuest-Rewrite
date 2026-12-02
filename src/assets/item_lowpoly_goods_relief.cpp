// assets/item_lowpoly_goods_relief.cpp — the two shapes most goods are built from (see item_lowpoly_goods.h): relief (the
// picture's own outline raised in rings: a bevelled slab, a pillow, a ridged tent, a thin sheet) and the lathe (the
// picture turned round an axis, slice by slice), and the plain ones on them: a ball, a box.
#include "assets/item_lowpoly_goods.h"
#include <algorithm>
#include <cmath>
#include <functional>

namespace dq::lpg {

// ------------------------------------------------------------------ relief
void relief(GCtx& C, const Loops& L, const ReliefSpec& s, float z0) {
  if (L.empty() || L[0].size() < 3) return;
  Kit& K = C.K;
  const int fp = s.face >= 0 ? s.face : C.face(), bp = s.bevel >= 0 ? s.bevel : C.bevel(), wp = s.wall >= 0 ? s.wall : C.wall();
  // the rings: the outline itself (at the edge's half thickness), then each one in
  std::vector<Loops> RG{L};
  std::vector<float> Z{s.e};
  for (const Ring& r : s.rings) {
    Loops in;
    for (const auto& P : L) in.push_back(insetLoop(P, L, std::max(1e-4f, r.in * s.b)));
    RG.push_back(std::move(in));
    Z.push_back(s.e + (s.t - s.e) * r.up);
  }
  // the face: the innermost rings as one polygon, cut in triangles; where the rings came in past each other (a ragged
  // outline, a bevel too wide for it) a triangle strays out of the shape: a narrower bevel then
  const std::vector<vec2> F = bridged(RG.back());
  const std::vector<std::array<int, 3>> T = triangulate(F);
  bool good = !T.empty();
  const float slack = 0.6f / std::max(4, C.I.R);
  for (const auto& t : T) {
    const vec2 a = F[(size_t)t[0]], b = F[(size_t)t[1]], c = F[(size_t)t[2]];
    for (vec2 q : {(a + b + c) / 3.f, (a + b) * 0.5f, (b + c) * 0.5f, (c + a) * 0.5f})
      if (!insideLoops(q, L) && distToLoops(q, L) > slack) { good = false; break; }
    if (!good) break;
  }
  if (!good && !s.rings.empty() && s.b > 0.004f) { ReliefSpec s2 = s; s2.b *= 0.55f; relief(C, L, s2, z0); return; }
  for (int side : {1, -1}) {
    const float k = side > 0 ? 1.f : s.back;
    auto at = [&](vec2 p, float z) { return vec3(p, z0 + side * z * k); };
    for (size_t l = 0; l < L.size(); l++) {
      const size_t n = L[l].size();
      for (size_t r = 1; r < RG.size(); r++) for (size_t i = 0; i < n; i++) {
        const size_t j = (i + 1) % n;
        const vec2 e = L[l][j] - L[l][i];
        const float el = glm::length(e);
        const vec2 out = el > 1e-9f ? vec2(e.y, -e.x) / el : vec2(0);
        K.quad(at(RG[r - 1][l][i], Z[r - 1]), at(RG[r - 1][l][j], Z[r - 1]), at(RG[r][l][j], Z[r]), at(RG[r][l][i], Z[r]), r == 1 ? bp : fp, vec3(out, 0) + vec3(0, 0, (float)side));
      }
    }
    if (s.fine > 0) {   // (cut in squares, so it can bend: the face clipped to a grid, each cell in triangles)
      vec2 lo(1e9f), hi(-1e9f); for (vec2 q : F) { lo = glm::min(lo, q); hi = glm::max(hi, q); }
      auto clip = [](const std::vector<vec2>& P, int axis, float v, bool keepBelow) {
        std::vector<vec2> out;
        for (size_t i = 0; i < P.size(); i++) {
          const vec2 a = P[i], b = P[(i + 1) % P.size()];
          const bool ia = keepBelow ? a[axis] <= v : a[axis] >= v, ib = keepBelow ? b[axis] <= v : b[axis] >= v;
          if (ia) out.push_back(a);
          if (ia != ib) { const float t = (v - a[axis]) / (b[axis] - a[axis]); out.push_back(a + (b - a) * t); }
        }
        return out;
      };
      for (float y = lo.y; y < hi.y - 1e-5f; y += s.fine) for (float x = lo.x; x < hi.x - 1e-5f; x += s.fine) {
        std::vector<vec2> c = clip(clip(clip(clip(F, 0, x, false), 0, x + s.fine, true), 1, y, false), 1, y + s.fine, true);
        if (c.size() < 3 || std::fabs(polyArea(c)) < 1e-7f) continue;
        for (const auto& t : triangulate(c)) K.tri(at(c[(size_t)t[0]], Z.back()), at(c[(size_t)t[1]], Z.back()), at(c[(size_t)t[2]], Z.back()), fp, vec3(0, 0, (float)side));
      }
    } else for (const auto& t : T) K.tri(at(F[(size_t)t[0]], Z.back()), at(F[(size_t)t[1]], Z.back()), at(F[(size_t)t[2]], Z.back()), fp, vec3(0, 0, (float)side));
  }
  if (s.e > 1e-5f)   // the wall round the edge
    for (const auto& P : L) for (size_t i = 0; i < P.size(); i++) {
      const size_t j = (i + 1) % P.size();
      const vec2 e = P[j] - P[i]; const float el = glm::length(e);
      if (el < 1e-9f) continue;
      const vec2 out = vec2(e.y, -e.x) / el;
      K.quad(vec3(P[i], z0 + s.e), vec3(P[j], z0 + s.e), vec3(P[j], z0 - s.e * s.back), vec3(P[i], z0 - s.e * s.back), wp, vec3(out, 0));
    }
}

ReliefSpec reliefSpec(const std::string& profile, float thick, const GCtx& C) {
  ReliefSpec s;
  const float tk = C.num("tk", 1.f);   // (thicker or thinner than its family's way)
  if (profile == "slab") {             // a bevelled slab: a tablet, a key, a template, a gadget
    s.t = clampv(thick * 0.55f * tk, 0.03f, 0.085f); s.e = s.t * 0.5f; s.b = std::min(thick * 0.55f, 0.04f);
    s.rings = {{1, 1}};
  } else if (profile == "tent") {      // ridged to its middle line, a sharp rim: a shard, a star, a scale, a tooth
    s.t = clampv(thick * 0.7f * tk, 0.025f, 0.13f); s.e = 0.004f; s.b = thick * 1.15f;
    s.rings = {{0.55f, 0.62f}, {1, 1}};
  } else if (profile == "thin") {      // a sheet with a little body (paper, hide, cloth, a feather's vane)
    s.t = clampv(thick * 0.3f * tk, 0.016f, 0.032f); s.e = s.t * 0.55f; s.b = std::min(thick * 0.45f, 0.022f);
    s.rings = {{1, 1}};
  } else if (profile == "dome") {      // rounded at its rim, flat on top: a charm, a coin, a badge
    s.t = clampv(thick * 0.6f * tk, 0.03f, 0.11f); s.e = s.t * 0.3f; s.b = std::min(thick * 0.7f, 0.07f);
    s.rings = {{0.4f, 0.62f}, {1, 1}};
  } else {                             // "pillow": rounded in rings to its middle: a lump, a nugget, a sac, a ball of clay
    s.t = clampv(thick * 0.85f * tk, 0.025f, 0.2f); s.e = s.t * 0.22f; s.b = thick * 0.85f;
    s.rings = {{0.28f, 0.55f}, {0.6f, 0.86f}, {1, 1}};
  }
  if (C.P.contains("t")) s.t = C.num("t", s.t);
  if (C.P.contains("e")) s.e = C.num("e", s.e);
  if (C.P.contains("b")) s.b = C.num("b", s.b);
  s.back = C.num("back", 1.f);
  return s;
}

bool buildRelief(GCtx& C) {
  if (C.S.empty()) return false;
  const std::string prof = C.str("p", "pillow");
  const size_t q0 = C.K.quads.size();
  // the points to share out: each ring all round both faces is 4 triangles a point (and 2 for the wall, 2 for the faces)
  const ReliefSpec probe = reliefSpec(prof, C.S.pieces[0].thick, C);
  const int perPt = 4 * (int)probe.rings.size() + 4;
  const int budget = std::max(24, (int)(LOWPOLY_ITEM_TRI_BUDGET * 0.9f) / perPt);
  int texels = 0; for (const Piece& p : C.S.pieces) texels += p.n;
  const int maxPieces = (int)C.num("pieces", 12);
  // (an outline with holes and many pieces can come out over: straightened harder till it fits)
  for (float k = 1; k > 0.2f; k *= 0.75f) {
    C.K.quads.resize(q0);
    int done = 0;
    for (const Piece& p : C.S.pieces) {
      if (done++ >= maxPieces) break;
      const int share = std::max(5, (int)std::floor(budget * k * (float)p.n / std::max(1, texels)));
      const Loops L = outlineOf(p, C.num("tol", 0.55f) / std::sqrt(k), std::min(share, (int)C.num("maxPts", 48)));
      if (L.empty()) continue;
      ReliefSpec rs = reliefSpec(prof, p.thick, C);
      if (C.num("curl", 0.f) != 0 || C.num("wave", 0.f) != 0 || C.num("folds", 0.f) != 0) rs.fine = 0.14f;
      relief(C, L, rs, C.num("z", 0.f));
    }
    if ((C.K.quads.size() - q0) * 2 <= LOWPOLY_ITEM_TRI_BUDGET) break;
  }
  if (C.K.quads.size() == q0) return false;
  // a sheet curls up at its ends (paper, a map), cloth and hide hang in a wave or two
  // (a cape's folds run down it: the wave goes across it)
  const float curl = C.num("curl", 0.f), wave = C.num("wave", 0.f), folds = C.num("folds", 0.f);
  if (curl != 0 || wave != 0 || folds != 0) {
    const Piece& p = C.S.pieces[0];
    const float half = std::max(0.05f, p.len * 0.5f), wx = std::max(0.05f, C.S.hi.x - C.S.lo.x);
    for (size_t q = q0; q < C.K.quads.size(); q++) for (LVert& v : C.K.quads[q].v) {
      const float u = glm::dot(vec2(v.p) - p.mid, p.axis) / half, w = glm::dot(vec2(v.p) - p.mid, vec2(-p.axis.y, p.axis.x)) / half;
      const float across = (v.p.x - C.S.lo.x) / wx, down = (C.S.hi.y - v.p.y) / std::max(0.05f, C.S.hi.y - C.S.lo.y);
      v.p.z += curl * u * u + wave * std::sin(u * 3.3f + w * 1.1f) + folds * std::sin(across * TAU * 2.5f) * (0.35f + 0.65f * down);   // (deeper toward its hem)
    }
  }
  return true;
}

// ------------------------------------------------------------------ lathe
bool lathe(GCtx& C, const Piece& p, const LatheSpec& s) {
  const int R = p.R;
  const float px = 1.f / R;
  const vec2 a = s.upright ? vec2(0, 1) : p.axis, b(a.y, -a.x);
  const float fa = 0.5f * px * (std::fabs(a.x) + std::fabs(a.y)), fb = 0.5f * px * (std::fabs(b.x) + std::fabs(b.y));
  struct T { float t, w; };
  std::vector<T> tx;
  float t0 = 1e9f, t1 = -1e9f;
  for (int j = 0; j < R; j++) for (int i = 0; i < R; i++) if (p.m[(size_t)j * R + i]) {
    const vec2 c = vec2((i + 0.5f) * px - 0.5f, 0.5f - (j + 0.5f) * px) - p.mid;
    const T q{glm::dot(c, a), glm::dot(c, b)};
    tx.push_back(q); t0 = std::min(t0, q.t); t1 = std::max(t1, q.t);
  }
  if (tx.size() < 2) return false;
  const float step = s.upright ? px : px * 0.9f;
  const int nb = std::max(1, (int)std::floor((t1 - t0) / step + 1e-4f) + 1);
  std::vector<std::vector<T>> bins((size_t)nb);
  for (const T& q : tx) bins[(size_t)clampv((int)std::floor((q.t - t0) / step + 1e-4f), 0, nb - 1)].push_back(q);
  struct St { float t, wc, hw; };
  std::vector<St> prof;
  float prevC = 0; bool havePrev = false;
  for (auto& B : bins) {
    if (B.empty()) continue;
    std::sort(B.begin(), B.end(), [](const T& x, const T& y) { return x.w < y.w; });
    // the runs across (a gap of a texel or more splits them): the longest, or the nearest the last when it's as long
    size_t bs = 0, be = 0, rs = 0;
    float bestScore = -1e9f;
    for (size_t k = 1; k <= B.size(); k++) {
      if (k == B.size() || B[k].w - B[k - 1].w > px * 1.55f) {
        const float wc = (B[rs].w + B[k - 1].w) * 0.5f;
        const float score = (float)(k - rs) - (havePrev ? std::fabs(wc - prevC) / px * 0.35f : 0.f);
        if (score > bestScore) { bestScore = score; bs = rs; be = k; }
        rs = k;
      }
    }
    float tm = 0; for (size_t k = bs; k < be; k++) tm += B[k].t; tm /= (float)(be - bs);
    const float w0 = B[bs].w - fb, w1 = B[be - 1].w + fb;
    prof.push_back({tm, (w0 + w1) * 0.5f, std::max(px * 0.5f, (w1 - w0) * 0.5f)});
    prevC = prof.back().wc; havePrev = true;
  }
  if (prof.empty()) return false;
  if (!s.upright && prof.size() >= 3) {   // (a stick's middle line, steadied)
    std::vector<St> sm = prof;
    for (size_t i = 1; i + 1 < prof.size(); i++) sm[i].wc = (prof[i - 1].wc + prof[i].wc * 2 + prof[i + 1].wc) * 0.25f;
    prof = sm;
  }
  // its ends: the first and last slices' outer edges
  prof.insert(prof.begin(), St{prof.front().t - fa, prof.front().wc, prof.front().hw * (s.tips ? 0.f : 0.92f)});
  prof.push_back(St{prof.back().t + fa, prof.back().wc, prof.back().hw * (s.tips ? 0.f : 0.92f)});
  // straightened: kept where the profile bends
  std::vector<St> keep;
  for (float tol = s.tol * px; ; tol *= 1.4f) {
    std::vector<u8> k(prof.size(), 0); k.front() = k.back() = 1;
    std::function<void(size_t, size_t)> dp = [&](size_t i0, size_t i1) {
      if (i1 <= i0 + 1) return;
      float best = -1; size_t bi = i0;
      for (size_t i = i0 + 1; i < i1; i++) {
        const float f = (prof[i].t - prof[i0].t) / std::max(1e-6f, prof[i1].t - prof[i0].t);
        const float dw = prof[i].hw - (prof[i0].hw + (prof[i1].hw - prof[i0].hw) * f), dc = prof[i].wc - (prof[i0].wc + (prof[i1].wc - prof[i0].wc) * f);
        const float d = std::sqrt(dw * dw + dc * dc);
        if (d > best) { best = d; bi = i; }
      }
      if (best > tol) { k[bi] = 1; dp(i0, bi); dp(bi, i1); }
    };
    dp(0, prof.size() - 1);
    keep.clear();
    for (size_t i = 0; i < prof.size(); i++) if (k[i]) keep.push_back(prof[i]);
    if ((int)keep.size() <= s.maxStations || tol > px * 6) break;
  }
  std::vector<Sec> S;
  const float tlen = std::max(1e-4f, keep.back().t - keep.front().t);
  for (const St& q : keep) {
    Sec sc;
    sc.c = vec3(p.mid + a * q.t + b * q.wc, 0);
    sc.a = vec3(b, 0); sc.d = vec3(0, 0, 1);
    sc.pts = q.hw < 1e-5f ? std::vector<vec2>((size_t)s.sides, vec2(0)) : ngon(s.sides, q.hw, q.hw * s.depthK, s.phase);
    sc.t = (q.t - keep.front().t) / tlen;
    S.push_back(std::move(sc));
  }
  if (S.size() < 2) return false;
  const int pt = s.paint >= 0 ? s.paint : C.face();
  std::vector<int> seg(S.size() - 1, pt);
  if (s.capPaint >= 0) { seg.front() = s.capPaint; }
  C.K.loft(S, seg, true, !s.open);
  if (s.open && s.upright) {   // its mouth: the rim, the inside down to the floor
    const float wall = std::max(px * 0.6f, s.wall), floorT = keep.front().t + (keep.back().t - keep.front().t) * s.floor;
    std::vector<Sec> In;
    for (size_t i = keep.size(); i-- > 0;) {
      const St& q = keep[i];
      if (q.t < floorT && !In.empty()) {   // (the floor: where the inside meets it)
        Sec f = In.back(); f.c = vec3(p.mid + a * floorT + b * q.wc, 0); f.t = 1; In.push_back(f);
        break;
      }
      Sec sc;
      sc.c = vec3(p.mid + a * q.t + b * q.wc, 0); sc.a = vec3(b, 0); sc.d = vec3(0, 0, 1);
      const float r = std::max(px * 0.5f, q.hw - wall);
      sc.pts = ngon(s.sides, r, r * s.depthK, s.phase); sc.t = (float)(keep.size() - 1 - i) / keep.size();
      In.push_back(std::move(sc));
    }
    if (In.size() >= 2) {
      // the rim: from the outside's top ring in to the inside's
      Sec top = S.back(); top.t = 0;
      In.insert(In.begin(), top);
      std::vector<int> iseg(In.size() - 1, C.K.paint(pic(0.7f)));
      iseg[0] = C.K.paint(pic(1.08f));
      C.K.loft(In, iseg, false, true);
    }
  }
  return true;
}

bool buildLathe(GCtx& C) {
  if (C.S.empty()) return false;
  LatheSpec s;
  s.upright = !C.flag("along");
  s.sides = (int)C.num("sides", s.upright ? 8 : 6);
  s.depthK = C.num("dk", 1.f);
  s.tips = C.flag("tips");
  s.tol = C.num("tol", 0.6f);
  s.phase = C.num("phase", s.upright ? 0.f : 0.f);
  s.maxStations = (int)C.num("stations", 14);
  s.open = C.flag("open"); s.wall = C.num("wall", 0.04f); s.floor = C.num("floor", 0.3f);
  const int maxPieces = (int)C.num("pieces", 1);
  bool any = false; int n = 0;
  for (const Piece& p : C.S.pieces) {
    if (n++ >= maxPieces) break;
    if (p.n < 3) continue;
    any |= lathe(C, p, s);
  }
  if (any && s.upright && C.flag("stand")) C.fin.stand = true;
  return any;
}

// ------------------------------------------------------------------ a ball, a box
bool buildBall(GCtx& C) {
  if (C.S.empty()) return false;
  const int rings = (int)C.num("rings", 4), segs = (int)C.num("segs", 8);
  const float dk = C.num("dk", 0.85f);
  const int maxPieces = (int)C.num("pieces", 1);
  int n = 0;
  for (const Piece& p : C.S.pieces) {
    if (n++ >= maxPieces) break;
    const vec2 mid = (p.lo + p.hi) * 0.5f, half = (p.hi - p.lo) * 0.5f;
    C.K.ball(vec3(mid, 0), vec3(half.x, half.y, std::min(half.x, half.y) * dk), C.face(), rings, segs);
  }
  return !C.K.quads.empty();
}

bool buildBox(GCtx& C) {
  if (C.S.empty()) return false;
  const Piece& p = C.S.pieces[0];
  const vec2 lo = C.flag("all") ? C.S.lo : p.lo, hi = C.flag("all") ? C.S.hi : p.hi;
  const vec2 mid = (lo + hi) * 0.5f, half = (hi - lo) * 0.5f;
  const float hz = C.num("depth", std::min(half.x, half.y) * C.num("dk", 0.5f));
  C.K.box(vec3(mid, 0), vec3(1, 0, 0), vec3(0, 1, 0), vec3(0, 0, 1), vec3(half.x, half.y, hz), C.num("ch", std::min(hz * 0.4f, 0.04f)), C.bevel(), C.face());
  return true;
}

// ------------------------------------------------------------------ a heap of dust, standing: a lumpy cone in rings
bool buildHeap(GCtx& C) {
  if (C.S.empty()) return false;
  const vec2 lo = C.S.lo, hi = C.S.hi;
  const float W = hi.x - lo.x, cx = (lo.x + hi.x) * 0.5f;
  const float r = clampv(W * 0.48f, 0.16f, 0.44f), h = clampv(r * 0.95f, 0.12f, 0.3f), y0 = lo.y;
  const int n = 9;
  static const float F[6][2] = {{0, 0.9f}, {0.06f, 1.f}, {0.36f, 0.86f}, {0.68f, 0.6f}, {0.92f, 0.3f}, {1.f, 0.f}};
  std::vector<Sec> S;
  for (int k = 0; k < 6; k++) {
    Sec s; s.c = vec3(cx, y0 + F[k][0] * h, 0); s.a = vec3(1, 0, 0); s.d = vec3(0, 0, 1); s.t = F[k][0];
    for (int i = 0; i < n; i++) {
      const u32 hsh = (u32)(i * 73856093u) ^ (u32)(k * 19349663u) ^ 0x9e3779b9u;
      const float jit = k == 0 || k == 5 ? 1.f : 0.88f + (float)((hsh >> 7) % 100) / 100.f * 0.24f;   // (lumpy, not a lathe's cone)
      const float a = TAU * i / n + (k & 1) * PI / n, rr = r * F[k][1] * jit;
      s.pts.push_back(vec2(std::cos(a) * rr, std::sin(a) * rr * 0.85f));
    }
    S.push_back(std::move(s));
  }
  C.K.loft(S, {C.bevel(), C.face()}, true, false);
  C.fin.stand = true;
  return true;
}

} // namespace dq::lpg
