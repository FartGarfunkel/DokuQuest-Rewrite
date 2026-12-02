// assets/item_lowpoly_goods_pottery.cpp — the immersive pottery in the low-poly look (see item_lowpoly_goods.h): the thrown
// pots, jugs, vessels, bowls, pans and crucibles turned from their profiles (the voxel models' own, assets/pottery3d.cpp,
// in 32nds of a block, the foot at y = -0.5), open at their mouths with a lip and a floor; the jug's handle, the pot's
// lugs, the crucible's pouring lip; the spindle's whorl; and the molds: a clay block, the knapping pattern's chipped cells
// cut into its top. Painted from the pack's own clay (unfired), terracotta (fired) and white terracotta (fire clay).
#include "assets/item_lowpoly_goods.h"
#include "sim/knapping.h"
#include "core/tool_parts.h"
#include <algorithm>
#include <cmath>
#include <functional>

namespace dq::lpg {

namespace {
constexpr float V = 1.f / 32;   // a voxel of the voxel models

// a quad painted from a tile laid flat across it (a block's worth of tile to a block of model)
void tquad(Kit& K, vec3 a, vec3 b, vec3 c, vec3 d, int paint, vec3 hint) {
  const vec3 n = glm::abs(hint);
  auto st = [&](vec3 p) { return n.y >= n.x && n.y >= n.z ? vec2(p.x + 0.5f, p.z + 0.5f) : n.x >= n.z ? vec2(p.z + 0.5f, 0.5f - p.y) : vec2(p.x + 0.5f, 0.5f - p.y); };
  K.quad(a, b, c, d, paint, hint, st(a), st(b), st(c), st(d));
}
// a box of quads (no chamfer: a mold's cells), its bottom left open when it sits on something
void cellBox(Kit& K, vec3 lo, vec3 hi, int side, int top, bool bottom) {
  tquad(K, {lo.x, hi.y, lo.z}, {hi.x, hi.y, lo.z}, {hi.x, hi.y, hi.z}, {lo.x, hi.y, hi.z}, top, {0, 1, 0});
  if (bottom) tquad(K, {lo.x, lo.y, lo.z}, {hi.x, lo.y, lo.z}, {hi.x, lo.y, hi.z}, {lo.x, lo.y, hi.z}, side, {0, -1, 0});
  tquad(K, {lo.x, lo.y, hi.z}, {hi.x, lo.y, hi.z}, {hi.x, hi.y, hi.z}, {lo.x, hi.y, hi.z}, side, {0, 0, 1});
  tquad(K, {lo.x, lo.y, lo.z}, {hi.x, lo.y, lo.z}, {hi.x, hi.y, lo.z}, {lo.x, hi.y, lo.z}, side, {0, 0, -1});
  tquad(K, {hi.x, lo.y, lo.z}, {hi.x, hi.y, lo.z}, {hi.x, hi.y, hi.z}, {hi.x, lo.y, hi.z}, side, {1, 0, 0});
  tquad(K, {lo.x, lo.y, lo.z}, {lo.x, hi.y, lo.z}, {lo.x, hi.y, hi.z}, {lo.x, lo.y, hi.z}, side, {-1, 0, 0});
}

struct Clay { int body, lip, inner, floor; };

// thrown: radii (voxels) a row from the foot up; floorRows solid; the wall's thickness (voxels)
void thrown(Kit& K, const Clay& P, const std::vector<float>& prof, int floorRows, float wall, int sides = 12) {
  const int H = (int)prof.size();
  struct St { float y, r; };
  std::vector<St> out;
  out.push_back({-0.5f, prof[0] * V * 0.92f});
  for (int k = 0; k < H; k++) out.push_back({-0.5f + (k + 0.5f) * V, prof[(size_t)k] * V});
  out.push_back({-0.5f + H * V, prof[(size_t)H - 1] * V});
  // (straightened where the profile runs straight)
  std::vector<u8> keep(out.size(), 0); keep.front() = keep.back() = 1;
  std::function<void(size_t, size_t)> dp = [&](size_t a, size_t b) {
    if (b <= a + 1) return;
    float best = -1; size_t bi = a;
    for (size_t i = a + 1; i < b; i++) {
      const float f = (out[i].y - out[a].y) / std::max(1e-6f, out[b].y - out[a].y), d = std::fabs(out[i].r - (out[a].r + (out[b].r - out[a].r) * f));
      if (d > best) { best = d; bi = i; }
    }
    if (best > V * 0.3f) { keep[bi] = 1; dp(a, bi); dp(bi, b); }
  };
  dp(0, out.size() - 1);
  auto st = [&](float y, float r) { Sec s; s.c = vec3(0, y, 0); s.a = vec3(1, 0, 0); s.d = vec3(0, 0, 1); s.pts = ngon(sides, r, r, PI / sides); s.t = 0.5f - y; return s; };
  std::vector<Sec> S;
  for (size_t i = 0; i < out.size(); i++) if (keep[i]) S.push_back(st(out[i].y, out[i].r));
  K.loft(S, {P.body}, true, false);
  // the lip, the inside down to the floor
  const float top = -0.5f + H * V, rTop = prof[(size_t)H - 1] * V, rIn = std::max(V, (prof[(size_t)H - 1] - wall) * V);
  std::vector<Sec> In{st(top, rTop), st(top + V * 0.4f, (rTop + rIn) * 0.5f), st(top, rIn)};
  for (int k = H - 1; k >= floorRows; k--) {
    float in = prof[(size_t)k] - wall;
    if (k > 0) in = std::min(in, prof[(size_t)k - 1] - wall);
    if (k + 1 < H) in = std::min(in, prof[(size_t)k + 1] - wall);
    if (k == H - 1 || k == floorRows || (k % 3) == 0) In.push_back(st(-0.5f + (k + 0.5f) * V, std::max(V * 0.5f, in * V)));
  }
  In.push_back(st(-0.5f + floorRows * V, In.back().pts[0].x));
  std::vector<int> seg(In.size() - 1, P.inner); seg[0] = P.lip; seg[1] = P.lip;
  K.loft(In, seg, false, false);
  // the floor
  const float fy = -0.5f + floorRows * V, fr = In.back().pts[0].x;
  for (int i = 0; i < sides; i++) {
    const float a0 = PI / sides + TAU * i / sides, a1 = PI / sides + TAU * (i + 1) / sides;
    tquad(K, {0, fy, 0}, {std::cos(a0) * fr, fy, std::sin(a0) * fr}, {std::cos(a1) * fr, fy, std::sin(a1) * fr}, {std::cos(a1) * fr, fy, std::sin(a1) * fr}, P.floor, {0, 1, 0});
  }
}

// a mold: a block of clay 25 voxels square, 8 high, the pattern's chipped cells cut 3 deep into its top (metal >= 0: filled
// with it nearly to the brim)
void mold(Kit& K, const Clay& P, const std::string& unfiredKey, int metal = -1) {
  const KnapPattern* pat = nullptr;
  for (const KnapPattern& p : knapPatterns("clay")) if (p.out == unfiredKey) { pat = &p; break; }
  bool kept[5][5];
  for (auto& r : kept) for (bool& c : r) c = true;
  if (pat) {
    const int h = (int)pat->rows.size(), w = h ? (int)pat->rows[0].size() : 0, oy = (5 - h) / 2, ox = (5 - w) / 2;
    for (int y = 0; y < 5; y++) for (int x = 0; x < 5; x++) {
      const int px = x - ox, py = y - oy;
      kept[y][x] = px >= 0 && px < w && py >= 0 && py < h ? pat->rows[(size_t)py][(size_t)px] == '#' : pat->defOn;
    }
  }
  const float C5 = 5 * V, X0 = -12.5f * V, H = 8 * V, D = 3 * V, y0 = -0.5f;
  // the base under the cavity, chamfered
  K.box(vec3(0, y0 + (H - D) * 0.5f, 0), vec3(1, 0, 0), vec3(0, 0, 1), vec3(0, 1, 0), vec3(12.5f * V, 12.5f * V, (H - D) * 0.5f), V * 0.6f, P.body, P.floor);
  // the kept cells standing up round the cavity: rows of them joined into long blocks
  bool used[5][5] = {};
  for (int z = 0; z < 5; z++) for (int x = 0; x < 5; x++) {
    if (!kept[z][x] || used[z][x]) continue;
    int w = 1; while (x + w < 5 && kept[z][x + w] && !used[z][x + w]) w++;
    int d = 1;
    for (bool ok = true; ok && z + d < 5; ) { for (int k = 0; k < w; k++) if (!kept[z + d][x + k] || used[z + d][x + k]) ok = false; if (ok) d++; }
    for (int dz = 0; dz < d; dz++) for (int k = 0; k < w; k++) used[z + dz][x + k] = true;
    cellBox(K, vec3(X0 + x * C5, y0 + H - D, X0 + z * C5), vec3(X0 + (x + w) * C5, y0 + H, X0 + (z + d) * C5), P.body, P.lip, false);
  }
  if (metal >= 0) {   // the poured metal: the cavity's cells, joined the same way, a voxel short of the brim
    bool done[5][5] = {};
    for (int z = 0; z < 5; z++) for (int x = 0; x < 5; x++) {
      if (kept[z][x] || done[z][x]) continue;
      int w = 1; while (x + w < 5 && !kept[z][x + w] && !done[z][x + w]) w++;
      int d = 1;
      for (bool ok = true; ok && z + d < 5; ) { for (int k = 0; k < w; k++) if (kept[z + d][x + k] || done[z + d][x + k]) ok = false; if (ok) d++; }
      for (int dz = 0; dz < d; dz++) for (int k = 0; k < w; k++) done[z + dz][x + k] = true;
      cellBox(K, vec3(X0 + x * C5 + 0.002f, y0 + H - D, X0 + z * C5 + 0.002f), vec3(X0 + (x + w) * C5 - 0.002f, y0 + H - V, X0 + (z + d) * C5 - 0.002f), metal, metal, false);
    }
  }
}
}  // namespace

bool buildPottery(GCtx& C) {
  const std::string& key = C.key;
  const bool unfired = key.rfind("unfired_", 0) == 0, ceramic = key.rfind("ceramic_", 0) == 0;
  std::string shape = unfired || ceramic ? key.substr(8) : key;
  const bool crucible = key == "crucible" || key == "unfired_crucible";
  if (crucible) shape = "crucible";
  // painted from the pack's clay: unfired grey clay, fired terracotta, fire clay pale
  const std::string tn = crucible ? "white_terracotta" : unfired ? "clay" : "terracotta";
  const int t = C.tile(tn);
  Kit& K = C.K;
  Clay P;
  auto paintK = [&](float k) { if (t >= 0) { Paint q = tileP(t, vec4(0, 0, 16, 16), k); return K.paint(q); } return K.paint(flatP(unfired ? voxRGBA(150, 146, 140) : voxRGBA(150, 80, 54), k)); };
  P.body = paintK(1.f); P.lip = paintK(1.1f); P.inner = paintK(0.72f); P.floor = paintK(0.82f);
  C.fin.stand = true; C.fin.sz = 1;   // (the voxel model's size, its foot on the ground)
  if (shape.size() > 5 && shape.compare(shape.size() - 5, 5, "_mold") == 0) {
    int metal = -1;
    if (!C.metal.empty()) {   // (painted from the pack's block of that metal; one there isn't: the material's own colour)
      const int mt = C.tile(C.metal + "_block");
      metal = mt >= 0 ? K.paint(tileP(mt, vec4(0, 0, 16, 16))) : [&] { const vec3 b = materialPaint(C.metal).base; return K.paint(flatP(voxRGBA((int)(b.x * 255), (int)(b.y * 255), (int)(b.z * 255)))); }();
    }
    mold(K, P, "unfired_" + shape, metal);
    return true;
  }
  if (key == "firestarter") {   // a hearth board, its charred notch, the drill stick standing in it (the pack's oak)
    const int board = C.tile("planks"), log = C.tile("stripped_oak_log_side") >= 0 ? C.tile("stripped_oak_log_side") : C.tile("log_side"), coal = C.tile("coal_block");
    auto tp = [&](int t, float k, u32 fb) { return t >= 0 ? K.paint(tileP(t, vec4(0, 0, 16, 16), k)) : K.paint(flatP(fb, k)); };
    const int wood = tp(board, 1.f, voxRGBA(150, 112, 70)), woodE = tp(board, 0.86f, voxRGBA(150, 112, 70)), stickP = tp(log, 0.8f, voxRGBA(96, 70, 44)), burnt = tp(coal, 1.f, voxRGBA(40, 30, 24));
    K.box(vec3(0, -0.5f + 1.5f * V, 0), vec3(1, 0, 0), vec3(0, 0, 1), vec3(0, 1, 0), vec3(10 * V, 4 * V, 1.5f * V), V * 0.5f, woodE, wood);
    K.box(vec3(3.5f * V, -0.5f + 3.05f * V, 0), vec3(1, 0, 0), vec3(0, 0, 1), vec3(0, 1, 0), vec3(1.5f * V, 1.2f * V, 0.1f * V), V * 0.05f, burnt, burnt);
    K.shaft(vec3(3.5f * V, -0.5f + 3 * V, 0), vec3(3.5f * V, -0.5f + 24 * V, 0), V * 1.1f, V * 0.95f, stickP, 6);
    return true;
  }
  if (shape == "vessel") thrown(K, P, {4, 6, 7.5f, 8.5f, 9, 9.5f, 9.5f, 9.5f, 9, 8.5f, 7.5f, 6.5f, 5.5f, 5, 5, 5.5f, 6}, 2, 1.6f);
  else if (shape == "jug") {
    thrown(K, P, {4.5f, 6, 7, 7.5f, 8, 8, 8, 7.5f, 7, 6, 5, 4, 3.5f, 3.5f, 3.5f, 3.5f, 3.5f, 4, 4.5f}, 2, 1.5f);
    std::vector<Sec> S;   // its handle: out from the belly, up and back into the neck
    for (int i = 0; i <= 8; i++) {
      const float f = i / 8.f, y = -0.5f + (6.5f + f * 11) * V, x = (7.6f + std::sin(f * PI) * 3.4f) * V;
      const vec2 tg = glm::normalize(vec2(std::cos(f * PI) * 3.4f * PI, 11.f));
      Sec s; s.c = vec3(x, y, 0); s.a = vec3(tg.y, -tg.x, 0); s.d = vec3(0, 0, 1); s.pts = ngon(5, V * 0.9f, V * 1.1f); s.t = f;
      S.push_back(std::move(s));
    }
    K.loft(S, {P.body}, true, true);
  } else if (shape == "pot") {
    thrown(K, P, {7, 8.5f, 9.5f, 10, 10, 10, 10, 10, 10, 10, 10.5f}, 2, 1.4f);
    for (float sx : {-1.f, 1.f}) K.box(vec3(sx * 10.8f * V, -0.5f + 8 * V, 0), vec3(1, 0, 0), vec3(0, 1, 0), vec3(0, 0, 1), vec3(1.4f * V, 1.f * V, 1.2f * V), V * 0.4f, P.body, P.lip);
  } else if (shape == "bowl") thrown(K, P, {4, 6, 7.5f, 8.5f, 9.5f, 10}, 1, 1.3f);
  else if (shape == "pan") thrown(K, P, {7, 10, 11, 11.5f}, 1, 1.2f);
  else if (shape == "crucible") {
    thrown(K, P, {6, 6.5f, 7, 7.2f, 7.4f, 7.6f, 7.8f, 8, 8.2f, 8.4f, 8.6f, 8.8f, 9, 9.2f}, 3, 2.2f);
    K.box(vec3(9.6f * V, -0.5f + 13 * V, 0), vec3(1, 0, 0), vec3(0, 1, 0), vec3(0, 0, 1), vec3(1.6f * V, 1.f * V, 1.4f * V), V * 0.4f, P.body, P.lip);   // the pouring lip
  } else if (shape == "spindle_head") {   // the whorl: a disc with a hole through it
    const int n = 12;
    auto st = [&](float y, float r) { Sec s; s.c = vec3(0, y, 0); s.a = vec3(1, 0, 0); s.d = vec3(0, 0, 1); s.pts = ngon(n, r, r, PI / n); s.t = 0.5f - y; return s; };
    const float y0 = -0.5f, y1 = -0.5f + 3 * V, ro = 6.5f * V, ri = 1.4f * V;
    K.loft({st(y1, ri), st(y1, ro * 0.9f), st(y1 - V * 0.4f, ro), st(y0 + V * 0.4f, ro), st(y0, ro * 0.9f), st(y0, ri), st(y1, ri)}, {P.lip, P.body, P.body, P.body, P.floor, P.inner}, false, false);
  } else return false;
  return true;
}

} // namespace dq::lpg
