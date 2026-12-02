// assets/item_lowpoly_tools.cpp — the shapes of the low-poly tools (see item_lowpoly.h): hafts, picks, axes, shovels,
// hoes, chisels, saws, scythes, hammers, shears, flint and steel, the spyglass, the grappling hook, the fishing rod; and
// which builder each item gets (buildLowPolyItem). The weapons are in item_lowpoly_weapons.cpp.
// Each is laid over its picture where the voxel model lies (assets/item_parts.cpp), so its planes take the colours of the
// picture there; the numbers are ours, the proportions follow the voxel models so the hands hold them the same.
#include "assets/item_lowpoly_shapes.h"
#include "assets/item_build.h"
#include "assets/char_lowpoly.h"
#include "assets/tileset.h"
#include "core/tool_parts.h"
#include <unordered_map>
#include <mutex>
#include <cstring>

namespace dq {

namespace { thread_local int g_lookOverride = -1; }
int itemModelLook() { return g_lookOverride >= 0 ? g_lookOverride : charLook(); }
void setItemModelLookOverride(int look) { g_lookOverride = look; }

namespace lpi {

// ------------------------------------------------------------------ shared pieces
std::vector<vec3> tangents(const std::vector<vec3>& p) {
  std::vector<vec3> t(p.size());
  for (size_t i = 0; i < p.size(); i++) {
    const vec3 a = p[i > 0 ? i - 1 : 0], b = p[std::min(i + 1, p.size() - 1)];
    t[i] = glm::length(b - a) > 1e-6f ? glm::normalize(b - a) : vec3(1, 0, 0);
  }
  return t;
}

void pathLoft(Kit& K, const std::vector<vec3>& p, const std::vector<std::vector<vec2>>& secs, const std::vector<int>& paints, bool cap0, bool cap1, vec3 ref) {
  const std::vector<vec3> t = tangents(p);
  std::vector<Sec> S;
  for (size_t i = 0; i < p.size(); i++) S.push_back(station(p[i], t[i], secs[std::min(i, secs.size() - 1)], p.size() > 1 ? (float)i / (p.size() - 1) : 0, ref));
  K.loft(S, paints, cap0, cap1);
}

// a haft: a butt, a grip wrapped between two binding rings, the shaft tapering up to `to` (u along the diagonal); six-sided
// with a flat to the eye, so the picture's handle reads on it. wood: a stick's brown whatever the picture's handle is
void haft(Kit& K, float to, float w, bool wood, float wrap0, float wrap1) {
  const float r = w * 0.5f;
  auto P = [&](float k) { return K.paint(wood ? woodP(k) : pic(k)); };
  const int body = P(1), butt = P(0.85f), ring = P(0.72f), wrap = P(0.82f);
  struct St { float u, r; };
  const St st[] = {{-0.045f, r * 0.72f + 0.008f}, {-0.03f, r + 0.016f}, {0.015f, r + 0.016f}, {0.03f, r},
                   {wrap0 - 0.012f, r}, {wrap0 - 0.006f, r + 0.017f}, {wrap0 + 0.014f, r + 0.017f}, {wrap0 + 0.018f, r + 0.009f},
                   {wrap1 - 0.022f, r + 0.009f}, {wrap1 - 0.018f, r + 0.017f}, {wrap1 + 0.002f, r + 0.017f}, {wrap1 + 0.008f, r}, {to, r * 0.92f}};
  const int seg[] = {butt, butt, butt, body, ring, ring, ring, wrap, ring, ring, ring, body};
  std::vector<Sec> S;
  const int n = (int)(sizeof st / sizeof st[0]);
  for (int i = 0; i < n; i++) S.push_back(station(diag(st[i].u), DU, ngon(6, st[i].r, st[i].r), (st[i].u + 0.05f) / (to + 0.05f)));
  const int g = K.group; K.group = HAFT_GROUP;   // (a loose head leaves it off)
  K.loft(S, std::vector<int>(seg, seg + n - 1), true, true);
  K.group = g;
}

// a sleeve round the haft (a collar, an axe's eye): u0..u1, half width r, its ends chamfered
void sleeve(Kit& K, float u0, float u1, float r, int pt, float rd, int sides) {
  const float c = std::min(0.012f, (u1 - u0) * 0.25f);
  if (rd <= 0) rd = r;
  std::vector<Sec> S = {station(diag(u0), DU, ngon(sides, r - c, rd - c, PI / sides)), station(diag(u0 + c), DU, ngon(sides, r, rd, PI / sides)),
                        station(diag(u1 - c), DU, ngon(sides, r, rd, PI / sides)), station(diag(u1), DU, ngon(sides, r - c, rd - c, PI / sides))};
  K.loft(S, {pt}, true, true);
}

// a sharp point: a few-sided cone from a (half widths r, rd) to b
void spike(Kit& K, vec3 a, vec3 b, float r, float rd, int pt, int sides) {
  K.loft({station(a, b - a, ngon(sides, r, rd, PI / sides), 0), station(b, b - a, std::vector<vec2>((size_t)sides, vec2(0)), 1)}, {pt}, true, false);
}

// a closed loop (a ring, a link, a bow of shears' handle): a path round a centre, a small section along it
void loop(Kit& K, vec3 c, vec3 X, vec3 Y, float rx, float ry, int segs, float ra, float rd, int pt, int sides, float straight) {
  std::vector<vec3> p;
  for (int i = 0; i <= segs; i++) {
    const float a = TAU * i / segs;
    vec3 q = c + X * (std::cos(a) * rx) + Y * (std::sin(a) * ry);
    if (straight > 0) q += Y * (std::sin(a) >= 0 ? straight : -straight);   // a stadium: two straight sides
    p.push_back(q);
  }
  std::vector<Sec> S;
  const vec3 N = glm::normalize(glm::cross(X, Y));
  for (int i = 0; i <= segs; i++) {
    const vec3 a = p[(size_t)(i == 0 ? segs - 1 : i - 1)], b = p[(size_t)(i == segs ? 1 : i + 1)];
    S.push_back(station(p[(size_t)i], b - a, ngon(sides, ra, rd, PI / sides), (float)i / segs, N));
  }
  K.loft(S, {pt}, false, false);
}

// a thin flat piece seen from both sides (fletching, a guide): its corners, one colour or the picture
void card(Kit& K, vec3 a, vec3 b, vec3 c, vec3 d, int pt) {
  const vec3 n = glm::cross(b - a, c - a);
  K.quad(a, b, c, d, pt, n); K.quad(a, b, c, d, pt, -n);
}

// the picture's mean colour over its opaque pixels, split into a wooden part and the rest (the hammer, the voxel way)
void woodAndHead(const SpriteInfo& I, vec3& wood, vec3& head) {
  double wr = 0, wg = 0, wb = 0, hr = 0, hg = 0, hb = 0; int wn = 0, hn = 0;
  for (u32 c : I.raw) {
    if (!c) continue;
    const int r = c & 255, g = (c >> 8) & 255, bb = (c >> 16) & 255, mx = std::max({r, g, bb}), mn = std::min({r, g, bb});
    if (mx < 45) continue;   // (the outline)
    if (r > bb + 25 && r >= g && mx - mn > 30) { wr += r; wg += g; wb += bb; wn++; } else { hr += r; hg += g; hb += bb; hn++; }
  }
  wood = wn ? vec3((float)(wr / wn), (float)(wg / wn), (float)(wb / wn)) : vec3(120, 84, 50);
  head = hn ? vec3((float)(hr / hn), (float)(hg / hn), (float)(hb / hn)) : vec3(140, 140, 146);
}

namespace {
u32 col3(vec3 c, float k = 1) { return voxRGBA((int)(c.r * k), (int)(c.g * k), (int)(c.b * k)); }

// ------------------------------------------------------------------ tools
// a pickaxe: its haft, a collar, and the head: two arms curving down from the eye, tapering to points (a bevelled bar,
// thickest at the eye)
void pickaxe(Ctx& C) {
  Kit& K = C.K;
  haft(K, 0.86f);
  sleeve(K, 0.72f, 0.86f, 0.06f, K.paint(pic(0.82f)));
  const int head = K.paint(pic()), tip = K.paint(pic(1.08f));
  auto at = [](float s) { return diag(0.9f - 0.2f * s * s, s * 0.47f); };
  auto sec = [](float s) {
    const float m = std::fabs(s), w = (0.17f - m * 0.11f) * 0.5f, d = (0.1f - m * 0.045f) * 0.5f;
    return std::vector<vec2>{{w, 0}, {w * 0.45f, d}, {-w * 0.45f, d}, {-w, 0}, {-w * 0.45f, -d}, {w * 0.45f, -d}};
  };
  std::vector<vec3> p; std::vector<std::vector<vec2>> s; std::vector<int> pts;
  p.push_back(diag(0.6f, -0.505f)); s.push_back(std::vector<vec2>(6, vec2(0))); pts.push_back(tip);   // the points hook down
  for (float v : {-1.f, -0.6f, -0.25f, 0.f, 0.25f, 0.6f, 1.f}) { p.push_back(at(v)); s.push_back(sec(v)); pts.push_back(std::fabs(v) > 0.7f ? tip : head); }
  p.push_back(diag(0.6f, 0.505f)); s.push_back(std::vector<vec2>(6, vec2(0)));
  pts.back() = tip;
  // (each section across the arm in the picture: the frame follows the curve)
  pathLoft(K, p, s, pts, false, false);
  C.fin.gemR = 0.07f;
}

// an axe's blade: a plate fanned from near the eye, thick there, thinning to a bright crescent edge with a beard below
// (s: its size; side: which way it faces off the haft)
void axeBlade(Ctx& C, float uc, float sc, float side, float thick) {
  Kit& K = C.K;
  const int face = K.paint(pic()), bev = K.paint(pic(1.04f)), edge = K.paint(pic(1.12f)), rim = K.paint(pic(0.9f));
  struct P { float u, v, t, e, b; bool edge; };
  const float T = thick;
  const P pts[] = {{0.075f, 0.03f, T, T * 0.7f, 0.012f, false}, {0.15f, 0.17f, T * 0.72f, T * 0.3f, 0.02f, false}, {0.23f, 0.335f, T * 0.34f, 0, 0.03f, true},
                   {0.12f, 0.383f, T * 0.28f, 0, 0.045f, true}, {0.f, 0.395f, T * 0.28f, 0, 0.048f, true}, {-0.12f, 0.383f, T * 0.28f, 0, 0.045f, true},
                   {-0.23f, 0.335f, T * 0.34f, 0, 0.03f, false}, {-0.29f, 0.25f, T * 0.42f, T * 0.14f, 0.02f, false}, {-0.21f, 0.17f, T * 0.66f, T * 0.28f, 0.02f, false},
                   {-0.13f, 0.1f, T * 0.85f, T * 0.5f, 0.015f, false}, {-0.075f, 0.03f, T, T * 0.7f, 0.012f, false}};
  std::vector<Kit::PlatePt> pp;
  for (const P& q : pts) pp.push_back({vec2(q.u * sc, q.v * sc), q.t, q.e, q.b * sc, q.edge ? edge : -1});
  K.plate(diag(uc), DU, DV * side, vec2(0, 0.1f * sc), T * 1.05f, pp, face, bev, rim);
}

void axe(Ctx& C) {
  Kit& K = C.K;
  haft(K, 0.93f);
  sleeve(K, 0.6f, 0.9f, 0.056f, K.paint(pic(0.82f)));
  axeBlade(C, 0.75f, 1.f, 1.f, 0.045f);
  K.box(diag(0.75f, -0.08f), DU, DZ, DV, vec3(0.05f, 0.046f, 0.05f), 0.016f, K.paint(pic(0.88f)), K.paint(pic(1.06f)));   // the poll
}

void shovel(Ctx& C) {
  Kit& K = C.K;
  // (the shovel picture's stick is grey: the shaft and the grip are a haft all the same, in a stick's brown)
  haft(K, 0.8f, 0.09f, true);
  { const int g = K.group; K.group = HAFT_GROUP;
    K.shaft(diag(-0.02f, -0.12f), diag(-0.02f, 0.12f), 0.032f, 0.032f, K.paint(woodP(0.85f)), 6, true, true, 0.038f, 0.038f);   // a crossbar grip
    K.group = g; }
  // the socket: a tapered sleeve up into the blade, flattening as it goes
  K.loft({station(diag(0.73f), DU, ngon(6, 0.047f, 0.047f, PI / 6)), station(diag(0.8f), DU, ngon(6, 0.055f, 0.042f, PI / 6)),
          station(diag(0.9f), DU, ngon(6, 0.07f, 0.03f, PI / 6))}, {K.paint(pic(0.85f))}, true, true);
  // the blade: dished, its sides turned up toward you, rounded off at the tip
  const int face = K.paint(pic()), lip = K.paint(pic(1.06f));
  auto sec = [](float W, float T, float lift) {
    return std::vector<vec2>{{W, lift + T * 0.4f}, {W * 0.55f, lift * 0.3f + T}, {0, T}, {-W * 0.55f, lift * 0.3f + T}, {-W, lift + T * 0.4f},
                             {-W, lift - T * 0.4f}, {-W * 0.55f, lift * 0.3f - T}, {0, -T}, {W * 0.55f, lift * 0.3f - T}, {W, lift - T * 0.4f}};
  };
  const float T = 0.022f;
  std::vector<Sec> S = {station(diag(0.87f), DU, sec(0.1f, T, 0.004f), 0), station(diag(0.9f), DU, sec(0.15f, T, 0.022f), 0.1f),
                        station(diag(1.06f), DU, sec(0.15f, T * 0.9f, 0.026f), 0.6f), station(diag(1.12f), DU, sec(0.125f, T * 0.8f, 0.018f), 0.8f),
                        station(diag(1.16f), DU, sec(0.075f, T * 0.6f, 0.008f), 0.93f), station(diag(1.18f), DU, sec(0.025f, T * 0.4f, 0.f), 1)};
  K.loft(S, {face, face, face, lip, lip}, true, true);
  C.fin.gemR = 0.06f;
}

void hoe(Ctx& C) {
  Kit& K = C.K;
  haft(K, 0.9f);
  sleeve(K, 0.76f, 0.9f, 0.05f, K.paint(pic(0.82f)));
  K.shaft(diag(0.84f, -0.02f), diag(0.84f, 0.3f), 0.045f, 0.038f, K.paint(pic()), 6, true, true, 0.04f, 0.034f);   // the arm
  // the blade: a plate lying level as it is swung into the ground (thin across the picture, broad through it), its edge
  // at the far end bevelled bright
  const vec3 a = diag(0.86f, 0.3f), b = diag(0.6f, 0.34f), A = glm::normalize(b - a);
  // (lying through the picture, it reads the picture's blade as if laid flat into it: round the middle of the picture's
  //  head, the pixels near its top that are neither the wooden handle nor the outline)
  const vec2 zs = glm::normalize(vec2(-A.y, A.x)) * 0.55f;
  vec2 head(0); float hn = 0;
  for (const SpritePx& q : C.I.px) {
    if (q.lum < C.I.edge || stickBrown(voxRGBA(q.r, q.g, q.b)) || C.I.tPos(q) < 0.55f) continue;
    head += vec2((q.i + 0.5f) / C.I.R - 0.5f, 0.5f - (q.j + 0.5f) / C.I.R); hn++;
  }
  const vec2 off = hn > 0 ? head / hn - vec2((a + b) * 0.5f) : vec2(0);
  const int face = K.paint(picZ(zs, off)), bev = K.paint(picZ(zs, off, 1.04f)), edge = K.paint(picZ(zs, off, 1.12f));
  const float L = glm::length(b - a), T = 0.017f;
  std::vector<Kit::PlatePt> pp = {{{0, -0.12f}, T, T * 0.6f, 0.012f}, {{0, 0.12f}, T, T * 0.6f, 0.012f}, {{L * 0.75f, 0.13f}, T * 0.6f, T * 0.25f, 0.02f},
                                  {{L, 0.1f}, T * 0.3f, 0, 0.04f, edge}, {{L * 1.04f, 0}, T * 0.3f, 0, 0.045f, edge}, {{L, -0.1f}, T * 0.3f, 0, 0.04f},
                                  {{L * 0.75f, -0.13f}, T * 0.6f, T * 0.25f, 0.02f}};
  pp[3].edgePaint = edge; pp[4].edgePaint = edge;
  K.plate(a, A, DZ, vec2(L * 0.3f, 0), T, pp, face, bev, K.paint(picZ(zs, off, 0.9f)));
  C.fin.gemAt = diag(0.84f, 0.15f); C.fin.gemR = 0.045f;
}

void chisel(Ctx& C) {   // short: a wooden grip, a socket, a flat blade bevelled to its edge
  Kit& K = C.K;
  haft(K, 0.36f, 0.07f, true, 0.08f, 0.3f);
  K.loft({station(diag(0.31f), DU, ngon(6, 0.042f, 0.034f, PI / 6)), station(diag(0.33f), DU, ngon(6, 0.05f, 0.032f, PI / 6)),
          station(diag(0.4f), DU, ngon(6, 0.05f, 0.026f, PI / 6))}, {K.paint(pic(0.85f))}, true, true);
  auto sec = [](float W, float T) { return std::vector<vec2>{{W, 0}, {W - T, T}, {-W + T, T}, {-W, 0}, {-W + T, -T}, {W - T, -T}}; };
  K.loft({station(diag(0.4f), DU, sec(0.05f, 0.02f), 0), station(diag(0.62f), DU, sec(0.042f, 0.014f), 0.7f), station(diag(0.71f), DU, sec(0.034f, 0.003f), 1)},
         {K.paint(pic()), K.paint(pic(1.12f))}, true, true);
}

void saw(Ctx& C) {   // a short grip and a long straight blade, its teeth along the lower edge
  Kit& K = C.K;
  haft(K, 0.34f, 0.09f, false, 0.08f, 0.26f);
  sleeve(K, 0.3f, 0.37f, 0.052f, K.paint(pic(0.82f)), 0.036f);
  std::vector<Kit::PlatePt> pp;
  const float T = 0.012f;
  pp.push_back({{0.35f, 0.11f}, T, T * 0.6f, 0.01f});
  pp.push_back({{1.05f, 0.06f}, T, T * 0.5f, 0.012f});
  pp.push_back({{1.09f, 0.0f}, T * 0.8f, T * 0.4f, 0.012f});
  const int teeth = 8;
  for (int i = teeth; i >= 0; i--) {   // along the lower edge, back toward the grip: a tooth, a gullet
    const float u = 0.4f + i * 0.08f;
    pp.push_back({{u + 0.04f, -0.075f}, T * 0.7f, T * 0.3f, 0.012f});
    if (i > 0) pp.push_back({{u, -0.115f}, T * 0.5f, 0.002f, 0.01f});
  }
  pp.push_back({{0.35f, -0.075f}, T, T * 0.6f, 0.01f});
  for (auto& q : pp) q.p = vec2(glm::dot(diag(q.p.x, q.p.y) - diag(0), DU), glm::dot(diag(q.p.x, q.p.y) - diag(0), DV));
  const vec2 m(glm::dot(diag(0.72f, 0.01f) - diag(0), DU), glm::dot(diag(0.72f, 0.01f) - diag(0), DV));
  K.plate(diag(0), DU, DV, m, T, pp, K.paint(pic()), K.paint(pic(1.06f)), K.paint(pic(0.9f)));
}

void scythe(Ctx& C) {   // a long snath, the blade sweeping back from its top, its spine thick and its edge sharp
  Kit& K = C.K;
  haft(K, 1.0f);
  sleeve(K, 0.92f, 1.02f, 0.05f, K.paint(pic(0.82f)));
  auto at = [](float a) { return diag(0.98f - 0.12f * a * a, 0.04f + 0.5f * a); };
  std::vector<vec3> p; std::vector<std::vector<vec2>> s; std::vector<int> pts;
  const int face = K.paint(pic(1.04f));
  for (float a : {0.f, 0.25f, 0.5f, 0.75f, 0.95f}) {
    const float W = (0.11f - 0.07f * a) * 0.5f, T = (0.03f - 0.01f * a) * 0.5f;
    p.push_back(at(a)); s.push_back({{W, 0}, {W * 0.1f, T}, {-W, T * 0.8f}, {-W * 1.05f, 0}, {-W, -T * 0.8f}, {W * 0.1f, -T}}); pts.push_back(face);
  }
  p.push_back(at(1.06f)); s.push_back(std::vector<vec2>(6, vec2(0)));
  pathLoft(K, p, s, pts, true, false);
  C.fin.gemR = 0.045f;
}

// a hammer, upright as the voxel one (held as the torch is): a straight haft with a wrapped grip and two bands, the head
// a squared block front to back across its top, its striking faces bright. Coloured from its picture's wood and head.
void hammer(Ctx& C) {
  Kit& K = C.K;
  vec3 wood, head; woodAndHead(C.I, wood, head);
  const float px = 0.8f / 17.f, vx = px / 2;
  auto G = [&](float x, float y, float z) { return vec3(-8 * px + x * vx, -0.8f + y * vx, -8 * px + z * vx); };   // the voxel grid's place
  const vec3 axis(0, 1, 0);
  const int w = K.paint(flatP(col3(wood), 1, R_HAFT)), grip = K.paint(flatP(col3(wood, 0.62f), 1, R_HAFT)), band = K.paint(flatP(col3(wood, 0.45f), 1, R_HAFT));
  const float r = 1.6f * vx;
  struct St { float y, r; int p; };
  const St st[] = {{0, r * 0.85f, w}, {0.6f, r, w}, {2.8f, r, band}, {3.2f, r * 1.18f, band}, {4.0f, r * 1.18f, grip}, {4.2f, r * 1.1f, grip},
                   {9.6f, r * 1.1f, band}, {9.9f, r * 1.18f, band}, {10.8f, r * 1.18f, w}, {11.1f, r, w}, {28.f, r * 0.92f, w}};
  std::vector<Sec> S; std::vector<int> segs;
  for (const St& s : st) { Sec q; q.c = G(16.5f, s.y, 16.5f); q.a = vec3(1, 0, 0); q.d = vec3(0, 0, -1); q.pts = ngon(6, s.r, s.r); S.push_back(q); segs.push_back(s.p); }
  segs.pop_back();
  K.loft(S, segs, true, true);
  // the head: a block bevelled all round, its faces (front and back) a little proud and bright
  const vec3 hc = (G(13, 27, 8) + G(20, 34, 25)) * 0.5f, hh = (G(20, 34, 25) - G(13, 27, 8)) * 0.5f;
  const int hb = K.paint(flatP(col3(head, 0.95f), 1, R_HEAD)), hf = K.paint(flatP(col3(head, 1.18f), 1, R_HEAD)), eye = K.paint(flatP(col3(head, 0.8f), 1, R_HEAD));
  K.box(hc, vec3(1, 0, 0), vec3(0, 1, 0), vec3(0, 0, 1), vec3(hh.x, hh.y, hh.z - 0.02f), 0.022f, hb, hb);
  for (float s : {-1.f, 1.f}) K.box(hc + vec3(0, 0, s * (hh.z - 0.016f)), vec3(1, 0, 0), vec3(0, 1, 0), vec3(0, 0, 1), vec3(hh.x * 1.04f, hh.y * 1.04f, 0.016f), 0.012f, hf, hf);
  K.box(hc - vec3(0, hh.y + 0.008f, 0), vec3(1, 0, 0), vec3(0, 0, 1), vec3(0, 1, 0), vec3(r * 1.5f, r * 1.5f, 0.014f), 0.008f, eye, eye);   // (where the haft goes in)
  C.fin.kind = VoxelModel::Block; C.fin.torch3d = true;
  C.fin.secAxis = vec3(0, 0, 1);   // (a mixed hammer's sections: front to back along its head)
  C.fin.gemAt = hc + vec3(hh.x, 0, 0); C.fin.gemN = vec3(1, 0, 0); C.fin.gemR = 0.05f;
}

void shears(Ctx& C) {   // two blades crossed at a pivot, each with a loop of a handle
  Kit& K = C.K;
  for (int s : {-1, 1}) {
    const float z = s * 0.026f;
    const vec2 tip = vec2(0.46f * (s > 0 ? 1 : 0.62f), 0.46f * (s > 0 ? 0.62f : 1));
    const vec2 dir = glm::normalize(tip), nrm(-dir.y * (float)s, dir.x * (float)s);
    const float L = glm::length(tip), T = 0.017f;
    // the blade: its cutting edge straight along the inside, its back curving to the point
    std::vector<Kit::PlatePt> pp = {{{-0.02f, 0.05f}, T, T * 0.6f, 0.01f}, {{L * 0.45f, 0.065f}, T * 0.9f, T * 0.4f, 0.015f}, {{L * 0.85f, 0.035f}, T * 0.6f, T * 0.2f, 0.012f},
                                    {{L, 0.f}, T * 0.3f, 0, 0.01f}, {{L * 0.6f, -0.012f}, T * 0.6f, 0, 0.03f}, {{0.02f, -0.02f}, T, T * 0.5f, 0.012f}};
    const int edge = K.paint(pic(1.12f));
    pp[3].edgePaint = edge; pp[4].edgePaint = edge;
    K.plate(vec3(0, 0, z), vec3(dir, 0), vec3(nrm, 0), vec2(L * 0.35f, 0.02f), T, pp, K.paint(pic()), K.paint(pic(1.05f)), K.paint(pic(0.9f)));
    const vec2 h = s > 0 ? vec2(-0.2f, -0.36f) : vec2(-0.36f, -0.2f);
    loop(K, vec3(h, z), vec3(1, 0, 0), vec3(0, 1, 0), 0.105f, 0.105f, 8, 0.028f, 0.026f, K.paint(pic(0.92f)), 4);
    K.shaft(vec3(h + glm::normalize(-h) * 0.09f, z), vec3(0, 0, z), 0.034f, 0.03f, K.paint(pic()), 6, true, true, 0.024f, 0.022f);
  }
  K.shaft(vec3(0, 0, -0.07f), vec3(0, 0, 0.07f), 0.04f, 0.04f, K.paint(pic(0.8f)), 6, true, true);   // the pivot
}

void flintAndSteel(Ctx& C) {
  Kit& K = C.K;
  // the steel: a ring open at one side
  std::vector<vec3> p; std::vector<std::vector<vec2>> s; std::vector<int> pts;
  const int st = K.paint(pic());
  for (int i = 0; i <= 7; i++) {
    const float a = 0.6f + i / 7.f * 4.6f;
    p.push_back(vec3(-0.12f + std::cos(a) * 0.24f, -0.12f + std::sin(a) * 0.24f, 0));
    s.push_back({{0.04f, 0.02f}, {0.02f, 0.032f}, {-0.02f, 0.032f}, {-0.04f, 0.02f}, {-0.04f, -0.02f}, {-0.02f, -0.032f}, {0.02f, -0.032f}, {0.04f, -0.02f}});
    pts.push_back(st);
  }
  pathLoft(K, p, s, pts, true, true);
  // the flint: a knapped stone, its faces chipped into planes round a ridge
  std::vector<Kit::PlatePt> fp = {{{0.08f, 0.1f}, 0.04f, 0.012f, 0.03f}, {{0.15f, 0.06f}, 0.05f, 0.015f, 0.03f}, {{0.3f, 0.08f}, 0.045f, 0.012f, 0.03f},
                                  {{0.36f, 0.2f}, 0.04f, 0.01f, 0.03f}, {{0.32f, 0.38f}, 0.035f, 0.01f, 0.025f}, {{0.2f, 0.4f}, 0.04f, 0.012f, 0.03f},
                                  {{0.1f, 0.3f}, 0.045f, 0.015f, 0.03f}, {{0.04f, 0.2f}, 0.04f, 0.012f, 0.025f}};
  K.plate(vec3(0), vec3(1, 0, 0), vec3(0, 1, 0), vec2(0.21f, 0.22f), 0.075f, fp, K.paint(pic()), K.paint(pic(1.06f)), K.paint(pic(0.88f)));
}

void spyglass(Ctx& C) {
  Kit& K = C.K;
  struct St { float u, r; int p; };
  const int tube = K.paint(pic()), rim = K.paint(pic(1.1f)), dark = K.paint(pic(0.85f));
  const St st[] = {{0.03f, 0.065f, rim}, {0.05f, 0.083f, rim}, {0.09f, 0.083f, rim}, {0.095f, 0.07f, tube}, {0.4f, 0.07f, rim}, {0.405f, 0.083f, rim},
                   {0.44f, 0.083f, rim}, {0.445f, 0.06f, tube}, {0.75f, 0.06f, rim}, {0.755f, 0.075f, rim}, {0.79f, 0.075f, rim}, {0.795f, 0.05f, tube},
                   {1.05f, 0.05f, dark}, {1.06f, 0.04f, dark}};
  std::vector<Sec> S; std::vector<int> seg;
  for (const St& s : st) { S.push_back(station(diag(s.u), DU, ngon(8, s.r, s.r, PI / 8))); seg.push_back(s.p); }
  seg.pop_back();
  K.loft(S, seg, true, true);
}

// the hand cannon: a thick barrel banded with rings and flared at the muzzle, a touch-hole and its fuse at the breech, on
// a wooden stock; the rocket launcher: a long tube flared at both ends, a grip and trigger guard under it, a sight on top.
// Both painted from their pictures along the diagonal, as the voxel ones lie
void gun(Ctx& C, bool launcher) {
  Kit& K = C.K;
  const int metal = K.paint(pic()), ring = K.paint(pic(1.12f)), dark = K.paint(pic(0.7f)), wood = K.paint(pic(0.95f));
  if (!launcher) {
    struct St { float u, r; int p; };
    const St st[] = {{0.42f, 0.085f, ring}, {0.47f, 0.095f, ring}, {0.5f, 0.088f, metal}, {0.74f, 0.08f, metal}, {0.75f, 0.09f, ring},
                     {0.8f, 0.09f, ring}, {0.81f, 0.078f, metal}, {1.08f, 0.072f, metal}, {1.12f, 0.09f, ring}, {1.18f, 0.092f, ring}, {1.19f, 0.06f, dark}};
    std::vector<Sec> S; std::vector<int> seg;
    for (const St& q : st) { S.push_back(station(diag(q.u), DU, ngon(8, q.r, q.r, PI / 8))); seg.push_back(q.p); }
    seg.pop_back();
    K.loft(S, seg, true, true);
    spike(K, diag(0.5f, 0.08f), diag(0.53f, 0.17f), 0.012f, 0.012f, dark, 4);   // the fuse
    K.box(diag(0.2f, -0.03f), DU, DV, DZ, vec3(0.24f, 0.07f, 0.05f), 0.02f, wood);   // the stock
    K.box(diag(-0.03f, -0.07f), DU, DV, DZ, vec3(0.05f, 0.09f, 0.055f), 0.02f, wood);   // its butt
    return;
  }
  struct St { float u, r; int p; };
  const St st[] = {{-0.02f, 0.1f, ring}, {0.05f, 0.1f, ring}, {0.06f, 0.08f, metal}, {1.12f, 0.08f, metal}, {1.13f, 0.1f, ring}, {1.22f, 0.105f, ring}, {1.23f, 0.06f, dark}};
  std::vector<Sec> S; std::vector<int> seg;
  for (const St& q : st) { S.push_back(station(diag(q.u), DU, ngon(8, q.r, q.r, PI / 8))); seg.push_back(q.p); }
  seg.pop_back();
  K.loft(S, seg, true, true);
  K.box(diag(0.42f, -0.17f), DU, DV, DZ, vec3(0.035f, 0.1f, 0.035f), 0.012f, dark);   // the grip
  K.box(diag(0.5f, -0.12f), DU, DV, DZ, vec3(0.05f, 0.012f, 0.02f), 0.004f, dark);   // the trigger guard
  K.box(diag(0.62f, 0.1f), DU, DV, DZ, vec3(0.05f, 0.025f, 0.02f), 0.008f, ring);   // the sight
}

// the ember crown: a band round, its points rising from it, a stone set in the front; the ice skate: a boot laced up the
// front on a sole, two struts down to a long blade curling up at the toe. Painted from their pictures
void crown(Ctx& C) {
  Kit& K = C.K;
  const int band = K.paint(pic()), bright = K.paint(pic(1.15f)), deep = K.paint(pic(0.8f));
  const vec3 c(0, -0.14f, 0), X(1, 0, 0), Y(0, 0, 1);
  loop(K, c, X, Y, 0.3f, 0.3f, 12, 0.05f, 0.045f, band, 4);                 // the band
  loop(K, c + vec3(0, 0.07f, 0), X, Y, 0.31f, 0.31f, 12, 0.02f, 0.02f, bright, 4);   // its rim
  for (int i = 0; i < 6; i++) {                                              // the points, every other one taller
    const float a = TAU * i / 6 + PI / 6, h = i % 2 ? 0.2f : 0.3f;
    const vec3 at = c + vec3(std::cos(a) * 0.3f, 0.06f, std::sin(a) * 0.3f);
    spike(K, at, at + vec3(0, h, 0), 0.06f, 0.035f, i % 2 ? band : bright, 4);
    K.ball(at + vec3(0, h + 0.015f, 0), vec3(0.025f), deep, 2, 4);
  }
  K.ball(c + vec3(0, 0.0f, 0.33f), vec3(0.05f, 0.05f, 0.03f), deep, 3, 6, vec3(0, 0, 1));   // the stone in front
}
void skate(Ctx& C) {
  Kit& K = C.K;
  const int boot = K.paint(pic()), lace = K.paint(pic(1.15f)), sole = K.paint(pic(0.75f)), blade = K.paint(pic(1.2f));
  const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);
  K.box(vec3(-0.02f, -0.06f, 0), X, Y, Z, vec3(0.22f, 0.04f, 0.1f), 0.02f, sole);             // the sole
  K.box(vec3(-0.1f, 0.12f, 0), X, Y, Z, vec3(0.12f, 0.16f, 0.095f), 0.03f, boot);             // the ankle
  K.box(vec3(0.1f, 0.02f, 0), X, Y, Z, vec3(0.12f, 0.06f, 0.09f), 0.03f, boot);              // the toes
  for (int i = 0; i < 3; i++) K.box(vec3(0.0f - i * 0.05f, 0.08f + i * 0.07f, 0), X, Y, Z, vec3(0.015f, 0.012f, 0.1f), 0.f, lace);   // the laces
  for (float x : {-0.16f, 0.12f}) K.box(vec3(x, -0.15f, 0), X, Y, Z, vec3(0.02f, 0.05f, 0.015f), 0.f, sole);   // the struts
  K.box(vec3(0.0f, -0.21f, 0), X, Y, Z, vec3(0.28f, 0.015f, 0.012f), 0.f, blade);          // the blade
  K.box(vec3(0.3f, -0.18f, 0), vec3(0.7071f, 0.7071f, 0), vec3(-0.7071f, 0.7071f, 0), Z, vec3(0.05f, 0.012f, 0.012f), 0.f, blade);   // its toe curl
}

void grapplingHook(Ctx& C) {
  Kit& K = C.K;
  K.shaft(diag(0.3f), diag(0.97f), 0.032f, 0.03f, K.paint(pic()), 6, true, true);
  const int hk = K.paint(pic(1.06f));
  for (int v : {-1, 0, 1}) {   // three hooks, each curling back to a point
    const float z = v * 0.12f;
    std::vector<vec3> p = {diag(0.93f, 0, 0), diag(1.03f, v * 0.12f, z * 0.6f), diag(1.06f, v * 0.2f, z), diag(0.96f, v * 0.25f, z * 1.25f), diag(0.9f, v * 0.24f, z * 1.3f)};
    std::vector<std::vector<vec2>> s = {ngon(4, 0.026f, 0.026f, PI / 4), ngon(4, 0.024f, 0.024f, PI / 4), ngon(4, 0.021f, 0.021f, PI / 4), ngon(4, 0.014f, 0.014f, PI / 4), std::vector<vec2>(4, vec2(0))};
    pathLoft(K, p, s, {hk}, true, false, glm::normalize(glm::cross(DU, DV * (float)v + DZ * (v ? 0.f : 1.f)) + DZ * 0.001f));
  }
  for (int i = 0; i < 2; i++)   // a coil of rope, two turns
    loop(K, diag(0.12f + i * 0.02f, -i * 0.015f, (i ? -1.f : 1.f) * 0.022f), DU, DV, 0.17f - i * 0.015f, 0.17f - i * 0.015f, 8, 0.042f, 0.042f, K.paint(pic(i ? 0.88f : 1.f)), 5);
}

// the fishing rod (the voxel one's parts and their tiles): a butt cap, a cork grip in rings, a reel seat, a tapering blank
// with thread wraps and line guides, a reel with its crank, the line through the guides; not cast, the line hangs from the
// tip with its float and hook
void fishingRod(Ctx& C, bool withLine) {
  Kit& K = C.K;
  const vec2 A(-0.47f), T(0.47f), N(0.7071f, -0.7071f);
  auto at = [&](float u, float off = 0, float z = 0) { return vec3(A + (T - A) * u + N * off, z); };
  const vec3 D = glm::normalize(at(1) - at(0));
  const vec4 box4(4, 4, 8, 8), grain(4, 2, 7, 14);
  const int oak = K.paint(tileP(C.tile("dark_oak_planks"), box4)), birch = K.paint(tileP(C.tile("stripped_birch_log_side"), grain)),
            oakG = K.paint(tileP(C.tile("stripped_oak_log_side"), grain)), iron = K.paint(tileP(C.tile("iron_block"), box4)),
            spruce = K.paint(tileP(C.tile("stripped_spruce_log_side"), vec4(4, 2, 6, 14))), red = K.paint(tileP(C.tile("red_wool"), box4)),
            wool = K.paint(tileP(C.tile("white_wool"), vec4(6, 6, 10, 10)));
  {   // butt, cork grip, seat, fore grip
    struct St { float u, r; int p; };
    const St st[] = {{0, 0.04f, oak}, {0.006f, 0.0475f, oak}, {0.025f, 0.0475f, birch}, {0.06f, 0.0425f, oakG}, {0.095f, 0.0425f, birch}, {0.13f, 0.0425f, oakG},
                     {0.165f, 0.0425f, birch}, {0.2f, 0.0425f, oakG}, {0.235f, 0.0425f, iron}, {0.24f, 0.036f, iron}, {0.315f, 0.036f, birch}, {0.32f, 0.035f, birch},
                     {0.37f, 0.035f, spruce}, {0.38f, 0.026f, spruce}, {0.7f, 0.017f, spruce}, {1.0f, 0.009f, iron}};
    std::vector<Sec> S; std::vector<int> seg;
    for (const St& s : st) { S.push_back(station(at(s.u), D, ngon(6, s.r, s.r), s.u)); seg.push_back(s.p); }
    seg.pop_back();
    K.loft(S, seg, true, true);
  }
  for (float u : {0.46f, 0.61f, 0.75f, 0.88f}) {
    const float r = 0.026f - (u - 0.38f) * 0.028f + 0.006f;
    K.shaft(at(u - 0.014f), at(u + 0.014f), r, r, red, 6, true, true);   // a thread wrap
    const vec3 g0 = at(u, 0.02f), g1 = at(u, 0.068f);   // a line guide: a little hoop under the blank
    K.loft({station(g0, g1 - g0, ngon(3, 0.012f, 0.004f)), station(g1, g1 - g0, ngon(3, 0.012f, 0.004f))}, {iron}, true, true);
  }
  // the reel under the seat: a foot, a spool of line between two rims, a crank with a knob
  K.shaft(at(0.275f, 0.03f), at(0.275f, 0.085f), 0.014f, 0.014f, iron, 4, true, true);
  {
    std::vector<Sec> S = {station(at(0.24f, 0.12f), D, ngon(8, 0.05f, 0.05f), 0), station(at(0.25f, 0.12f), D, ngon(8, 0.05f, 0.05f), 0.15f),
                          station(at(0.252f, 0.12f), D, ngon(8, 0.042f, 0.042f), 0.2f), station(at(0.298f, 0.12f), D, ngon(8, 0.042f, 0.042f), 0.8f),
                          station(at(0.3f, 0.12f), D, ngon(8, 0.05f, 0.05f), 0.85f), station(at(0.31f, 0.12f), D, ngon(8, 0.05f, 0.05f), 1)};
    K.loft(S, {iron, iron, wool, iron, iron}, true, true);
  }
  K.shaft(at(0.236f, 0.12f), at(0.236f, 0.19f), 0.009f, 0.009f, iron, 4, true, true);
  K.box(at(0.236f, 0.19f, 0.028f), vec3(D), vec3(N, 0), vec3(0, 0, 1), vec3(0.012f, 0.012f, 0.026f), 0.005f, oak);
  // the line: off the spool, through each guide, to the tip
  const vec3 lp[6] = {at(0.3f, 0.12f), at(0.46f, 0.068f), at(0.61f, 0.068f), at(0.75f, 0.066f), at(0.88f, 0.064f), at(1.0f, 0.0f)};
  for (int i = 0; i < 5; i++) K.shaft(lp[i], lp[i + 1], 0.0045f, 0.0045f, wool, 3, false, false);
  if (withLine) {   // not cast: it hangs from the tip, its float and hook on it
    const vec3 t = at(1.0f), hd = glm::normalize(vec3(0, -0.76f, 0.65f));
    auto Pp = [&](float d) { return t + hd * d; };
    K.shaft(t, Pp(0.34f), 0.0045f, 0.0045f, wool, 3, false, false);
    const vec3 fa = glm::normalize(glm::cross(hd, vec3(0, 0, 1)));
    std::vector<Sec> F;
    for (auto [d, r] : std::vector<std::pair<float, float>>{{0.335f, 0.f}, {0.345f, 0.022f}, {0.37f, 0.036f}, {0.4f, 0.036f}, {0.43f, 0.024f}, {0.455f, 0.f}}) {
      Sec q; q.c = Pp(d); q.a = fa; q.d = glm::cross(hd, fa); q.pts = r > 0 ? ngon(6, r, r) : std::vector<vec2>(6, vec2(0)); F.push_back(q);
    }
    K.loft(F, {red, red, red, wool, wool}, false, false);   // the float: red over white
    K.shaft(Pp(0.455f), Pp(0.53f), 0.0045f, 0.0045f, wool, 3, false, false);
    const vec3 h0 = Pp(0.53f), h1 = Pp(0.58f), h2 = h1 + vec3(0.03f, 0.02f, 0), h3 = h2 + vec3(0.004f, 0.025f, 0);
    pathLoft(K, {h0, h1, h2, h3}, {ngon(3, 0.007f, 0.007f), ngon(3, 0.007f, 0.007f), ngon(3, 0.006f, 0.006f), std::vector<vec2>(3, vec2(0))}, {iron}, true, false);   // the hook
  }
}

void wand(Ctx& C) {   // a slim tapered rod, banded near its grip, a tip that catches the light
  Kit& K = C.K;
  K.loft({station(diag(-0.02f), DU, ngon(6, 0.03f, 0.03f), 0), station(diag(0.04f), DU, ngon(6, 0.036f, 0.036f), 0.05f), station(diag(0.1f), DU, ngon(6, 0.033f, 0.033f), 0.1f),
          station(diag(0.12f), DU, ngon(6, 0.038f, 0.038f), 0.12f), station(diag(0.16f), DU, ngon(6, 0.038f, 0.038f), 0.15f), station(diag(0.18f), DU, ngon(6, 0.03f, 0.03f), 0.17f),
          station(diag(0.86f), DU, ngon(6, 0.022f, 0.022f), 0.85f)}, {K.paint(pic(0.85f)), K.paint(pic()), K.paint(pic(0.75f)), K.paint(pic(0.75f)), K.paint(pic(0.75f)), K.paint(pic())}, true, false);
  K.loft({station(diag(0.86f), DU, ngon(6, 0.022f, 0.022f), 0), station(diag(0.9f), DU, ngon(6, 0.05f, 0.05f, PI / 6), 0.3f), station(diag(1.0f), DU, ngon(6, 0.045f, 0.045f), 0.6f),
          station(diag(1.08f), DU, std::vector<vec2>(6, vec2(0)), 1)}, {K.paint(pic(1.06f)), K.paint(pic(1.12f)), K.paint(pic(1.12f))}, false, false);
}

void paintbrush(Ctx& C) {   // a turned handle, a metal ferrule, a broad flat head of bristles
  Kit& K = C.K;
  K.loft({station(diag(-0.03f), DU, ngon(6, 0.03f, 0.03f), 0), station(diag(0.03f), DU, ngon(6, 0.042f, 0.042f), 0.1f), station(diag(0.36f), DU, ngon(6, 0.033f, 0.033f), 0.6f),
          station(diag(0.5f), DU, ngon(6, 0.04f, 0.036f), 1)}, {K.paint(pic())}, true, false);
  sleeve(K, 0.48f, 0.62f, 0.075f, K.paint(pic(1.08f)), 0.042f);
  auto flat = [](float W, float T) { const float c = std::min(W, T) * 0.45f; return std::vector<vec2>{{W, T - c}, {W - c, T}, {-W + c, T}, {-W, T - c}, {-W, -T + c}, {-W + c, -T}, {W - c, -T}, {W, -T + c}}; };
  K.loft({station(diag(0.61f), DU, flat(0.1f, 0.034f), 0), station(diag(0.72f), DU, flat(0.165f, 0.044f), 0.3f), station(diag(1.0f), DU, flat(0.17f, 0.04f), 0.8f),
          station(diag(1.1f), DU, flat(0.13f, 0.026f), 0.95f), station(diag(1.14f), DU, flat(0.07f, 0.01f), 1)}, {K.paint(pic()), K.paint(pic()), K.paint(pic(1.06f)), K.paint(pic(1.06f))}, true, true);
}
} // namespace

void axeBladeFor(Ctx& C, float uc, float sc, float side, float thick) { axeBlade(C, uc, sc, side, thick); }

// ------------------------------------------------------------------ which builder an item gets
namespace {
// every item the low-poly look builds itself, by its model kind (assets/item_parts.cpp model3dKind, and the bow and rod)
const std::unordered_map<std::string, std::string>& kinds() {
  static const std::unordered_map<std::string, std::string> K = [] {
    static const char* OURS[] = {"pickaxe", "axe", "shovel", "hoe", "chisel", "hammer", "saw", "scythe", "javelin", "throwing_knife", "throwing_axe",
      "battleaxe", "longsword", "warhammer", "dagger", "club", "greatsword", "spear", "mace", "sword", "staff", "shears", "flint_and_steel", "spyglass", "hook"};
    std::unordered_map<std::string, std::string> out;
    for (const ItemDef& d : reg().items) {
      const std::string mk = model3dKind(d.key, &d);
      for (const char* o : OURS) if (mk == o) out[d.key] = mk;
    }
    out["bow"] = "bow"; out["fishing_rod"] = "rod";
    for (const char* w : {"we_wand", "summoning_wand"}) if (reg().item(w)) out[w] = "wand";
    if (reg().item("paintbrush")) out["paintbrush"] = "brush";
    if (reg().item("handcannon")) out["handcannon"] = "gun";
    // a loose head (a pickaxe's, an axe's...: "<material>_<kind>_head"): its tool's shape with the haft left off
    for (const ItemDef& d : reg().items) {
      if (d.key.size() < 6 || d.key.compare(d.key.size() - 5, 5, "_head") != 0) continue;
      const std::string base = d.key.substr(0, d.key.size() - 5);
      const size_t us = base.rfind('_');
      const std::string k = out.count(base) ? out[base] : us == std::string::npos ? "" : base.substr(us + 1);
      if (k == "pickaxe" || k == "axe" || k == "shovel" || k == "hoe" || k == "sword") out[d.key] = "head:" + k;
    }
    if (reg().item("ember_crown")) out["ember_crown"] = "crown";
    if (reg().item("rift_crown")) out["rift_crown"] = "crown";   // (the Rift-Crowned's: painted from its own picture)
    if (reg().item("ice_skates")) out["ice_skates"] = "skates";
    if (reg().item("rocket_launcher")) out["rocket_launcher"] = "launcher";
    return out;
  }();
  return K;
}
std::string kindOf(const std::string& key) {
  if (startsWith(key, "bow_pulling_") || startsWith(key, "bow_pq")) return "bow";
  if (key == "fishing_rod_cast" || key == "fishing_rod_tp") return "rod";
  auto it = kinds().find(key);
  return it == kinds().end() ? std::string() : it->second;
}
// "pt:<kind>:<m1;m2..>:<haft>:<gem>" / "pt:=<item>:::<gem>" -> its base item and make-up (as buildItemModel reads it)
bool parsePt(const std::string& key, std::string& base, MixSpec& mx) {
  if (!startsWith(key, "pt:")) return false;
  std::vector<std::string> f; size_t a = 3;
  for (size_t b; (b = key.find(':', a)) != std::string::npos; a = b + 1) f.push_back(key.substr(a, b - a));
  f.push_back(key.substr(a));
  while (f.size() < 4) f.push_back("");
  if (f[0].empty()) return false;
  const bool plain = f[0][0] == '=';
  base = plain ? f[0].substr(1) : partToolBaseItem(f[0]);
  const ItemDef* bd = reg().item(base);
  mx.kind = plain ? (bd && bd->hasTool ? bd->tool.type : "") : partToolBaseKind(f[0]);
  mx.mats = modelKeyMaterials(f[1]); mx.haft = f[2]; mx.gem = f[3];
  return true;
}
}

bool isOurs(const std::string& key) {
  if (startsWith(key, "pt:")) {
    std::string base; MixSpec mx;
    return parsePt(key, base, mx) && !kindOf(base).empty();
  }
  return !kindOf(key).empty();
}

bool build(const std::string& key, const TileSet& ts, VoxelModel& out) {
  std::string base = key; MixSpec mx; const bool pt = parsePt(key, base, mx);
  std::string kind = kindOf(base);
  if (kind.empty()) return false;
  const bool head = startsWith(kind, "head:");   // (a loose head: its tool's shape, painted from its own picture, no haft)
  if (head) kind = kind.substr(5);
  std::string itemKey = base;
  if (kind == "bow") itemKey = "bow";
  if (kind == "rod") itemKey = "fishing_rod";
  const ItemDef* def = reg().item(itemKey);
  if (!def) return false;
  auto tileOf = [&](const std::string& n) { auto it = ts.index.find(n == "white_wool" ? "wool" : n); return it == ts.index.end() ? -1 : it->second; };
  // a loose head is painted from its tool's picture where there is one (the head lies where it does on the tool there;
  // the head's own picture draws it in the middle of its square)
  const ItemDef* paintDef = def;
  if (head) if (const ItemDef* tool = reg().item(base.substr(0, base.size() - 5)); tool && !tool->icon.empty() && tileOf(tool->icon) >= 0) paintDef = tool;
  const SpriteInfo I = SpriteInfo::of(ts, tileOf(paintDef->icon));
  const bool tiles = kind == "bow" || kind == "rod";   // (painted from tiles, as their voxel models are)
  if (I.empty() && !tiles) return false;
  Kit K(ts, I);
  Ctx C{K, I, ts, base, def, {}};
  C.fin.sz = itemSize(itemKey);
  if (kind == "pickaxe") pickaxe(C);
  else if (kind == "axe") axe(C);
  else if (kind == "shovel") shovel(C);
  else if (kind == "hoe") hoe(C);
  else if (kind == "chisel") chisel(C);
  else if (kind == "saw") saw(C);
  else if (kind == "scythe") scythe(C);
  else if (kind == "hammer") hammer(C);
  else if (kind == "shears") shears(C);
  else if (kind == "flint_and_steel") flintAndSteel(C);
  else if (kind == "spyglass") spyglass(C);
  else if (kind == "hook") grapplingHook(C);
  else if (kind == "rod") fishingRod(C, base == "fishing_rod");
  else if (kind == "wand") wand(C);
  else if (kind == "brush") paintbrush(C);
  else if (kind == "gun" || kind == "launcher") gun(C, kind == "launcher");
  else if (kind == "crown") crown(C);
  else if (kind == "skates") skate(C);
  else if (!buildWeapon(kind, C)) return false;
  if (head) {   // the haft gone, the head moved to the middle and made bigger, as its picture fills more of its square
    K.quads.erase(std::remove_if(K.quads.begin(), K.quads.end(), [](const LQuad& q) { return q.group == HAFT_GROUP; }), K.quads.end());
    vec3 lo(1e9f), hi(-1e9f);
    for (const LQuad& q : K.quads) for (const LVert& v : q.v) { lo = glm::min(lo, v.p); hi = glm::max(hi, v.p); }
    const vec3 mid = (lo + hi) * 0.5f;
    const float span = std::max({hi.x - lo.x, hi.y - lo.y, 1e-3f}), k = std::min(1.6f, 0.78f / span);
    for (LQuad& q : K.quads) for (LVert& v : q.v) v.p = vec3((v.p.x - mid.x) * k, (v.p.y - mid.y) * k, (v.p.z - mid.z) * k);
  } else for (LQuad& q : K.quads) if (q.group == HAFT_GROUP) q.group = 0;   // (the haft is the whole's first piece: a flail's chain swings off it)
  if (K.quads.empty()) return false;
  if (pt) C.fin.mix = &mx;
  K.finish(out, C.fin);
  out.key = key;
  return true;
}

} // namespace lpi

bool lowPolyItemKey(const std::string& key) { return lpi::isOurs(key) || lowPolyConsumableKey(key) || goodsItemKey(key); }
bool buildLowPolyItem(const std::string& key, const TileSet& ts, VoxelModel& out) { return lpi::build(key, ts, out) || buildLowPolyConsumable(key, ts, out) || buildGoodsItem(key, ts, out); }

} // namespace dq
