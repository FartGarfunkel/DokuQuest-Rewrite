// render/mesh_home_flora.cpp — the home world's small plants low-poly (render/mesh_home_flora.h). Sizes in blocks, from
// the cell's floor at its middle; the plans:
//   tuft      blades from one foot (grass, seagrass, the grain crops), a head on some tips (an ear of wheat)
//   rosette   a ring of leaves at the foot and stalks rising from it, each with its head (ferns, flowers, root crops)
//   bush      forked twigs, a leaf or a head at each end (berry bushes, the leafy crops, a dead bush: no leaves)
//   sapling   a thin stem, a little crown of leafy lumps
//   mushroom  a short pale stem under a cap
//   sunflower a tall stalk, broad leaves up it, a big flat head turned to face the morning
//   cane      a stack of three jointed stalks, leaves from their joints, one strand however tall (sugar cane)
//   kelp      a stack of one swaying stalk, broad blades off it by turns (kelp)
//   vine      strands down the wall it clings to, leaves along them
//   pad       a round pad lying on the water, a notch cut in it
//   web       a cobweb: threads spun out from its middle in crossing sheets, a ring round each
//   pod       a cocoa pod hanging from its stalk on the side of its log, bigger with its age
//   litter    fallen leaves or petals lying flat on the ground (pink petals, leaf litter)
// A two-tall plant ("double") is drawn whole from its lower half, its upper half drawing nothing; a crop ("stages") grows
// from a quarter of its height to its full height by its stage, its heads on it at the last two.
#include "render/mesh_home_flora.h"
#include "render/mesh_organic_kit.h"
#include "world/shapes.h"
#include "common/part_tree.h"
#include "common/seeds.h"
#include "common/noise.h"
#include <mutex>
#include <unordered_map>

namespace dq {

using namespace okit;

namespace {

struct HomeSpec {
  std::string plan, leaf = "blade", head = "none";
  float count = 8, height = 0.5f, spread = 0.5f, heads = 0, scale = 1, width = 1;
  float leafLen = 0;   // a rosette's leaves this much of its height (0: short ones at its foot)
  float headSize = 0.8f;   // a bush's heads this big (a berry; a tall flower's blossoms bigger)
  std::string headTile;    // the head's own picture (a sunflower's face), if not the plant's
  bool dbl = false, stages = false, sway = true;
};

std::mutex g_mx;
u64 g_gen = ~0ull;
std::unordered_map<BlockId, const PartTree*> g_tree;
std::unordered_map<int, std::unique_ptr<Palette>> g_green;
std::unordered_map<int, std::unique_ptr<std::vector<vec3>>> g_cols;

void checkGen(const MeshCtx& c) {
  const u64 gen = c.tiles ? c.tiles->gen : 0;
  if (gen != g_gen) { g_gen = gen; g_green.clear(); g_cols.clear(); }
}
// the block's part tree (blocks.json "plantTree" naming one of data/parts/home_plant.json's): null if none
const PartTree* treeFor(const MeshCtx& c, BlockId id) {
  std::lock_guard<std::mutex> lk(g_mx);
  auto it = g_tree.find(id);
  if (it != g_tree.end()) return it->second;
  const BlockDef& b = c.R.block(id);
  const PartTree* t = nullptr;
  if (b.props.contains("plantTree") && b.props["plantTree"].is_string()) {
    t = partTree(b.str("plantTree"));
    if (t && !homeFloraPlanKnown(t->rig)) t = nullptr;   // (another world's tree: the organic path draws it)
  }
  g_tree.emplace(id, t);
  return t;
}
// this plant's leaf, head and numbers, picked for its place
HomeSpec specOf(const PartTree& T, u64 seed) {
  const PartPick pk = pickParts(T, seed);
  HomeSpec s;
  s.plan = T.rig;
  if (const PartChoice* lf = pk.bySlot("leaf")) s.leaf = lf->id;
  if (const PartChoice* hd = pk.bySlot("head")) s.head = hd->id;
  auto V = [&](const char* k, float def) { auto it = pk.values.find(k); return it == pk.values.end() ? def : it->second; };
  s.count = V("count", s.count); s.height = V("height", s.height); s.spread = V("spread", s.spread); s.heads = V("heads", s.heads);
  s.scale = V("scale", s.scale); s.width = V("width", s.width);
  s.leafLen = T.extra.value("leafLen", 0.f);
  s.headSize = T.extra.value("headSize", s.headSize); s.headTile = T.extra.value("headTile", std::string());
  s.dbl = T.extra.value("double", false); s.stages = T.extra.value("stages", false); s.sway = T.extra.value("sway", true);
  return s;
}
// the picture's unbroken runs of solid texels down each column, the longest of each (u, v at its top, v at its foot), the
// strips a leaf wears: the plant's own pixels from root to tip
const std::vector<vec3>& columnsOf(const MeshCtx& c, int tile) {
  std::lock_guard<std::mutex> lk(g_mx);
  checkGen(c);
  auto it = g_cols.find(tile);
  if (it != g_cols.end()) return *it->second;
  auto v = std::make_unique<std::vector<vec3>>();
  if (c.tiles && tile >= 0 && tile < c.tiles->count) {
    const int S = c.tiles->size;
    for (int i = 0; i < S; i++) {
      int best = 0, bj = 0, run = 0;
      for (int j = 0; j < S; j++) { run = c.tiles->px(tile, i, j)[3] >= 128 ? run + 1 : 0; if (run > best) { best = run; bj = j; } }
      if (best >= std::max(3, S / 8)) v->push_back(vec3((i + 0.5f) / S, (bj - best + 1 + 0.5f) / S, (bj + 0.5f) / S));
    }
  }
  return *g_cols.emplace(tile, std::move(v)).first->second;
}
// a window of the picture a round part wears (u0, v0, u1, v1): the box round its solid texels (its upper part only: a
// mushroom's cap), shrunk side by side till four in five of the texels in it are solid; x < 0: none
vec4 solidWindow(const MeshCtx& c, int tile, bool upper) {
  if (!c.tiles || tile < 0 || tile >= c.tiles->count) return vec4(-1);
  const int S = c.tiles->size, rows = upper ? std::max(2, S * 11 / 20) : S;
  auto solid = [&](int i, int j) { return c.tiles->px(tile, i, j)[3] >= 128; };
  int x0 = S, y0 = S, x1 = -1, y1 = -1;
  for (int j = 0; j < rows; j++) for (int i = 0; i < S; i++) if (solid(i, j)) { x0 = std::min(x0, i); x1 = std::max(x1, i); y0 = std::min(y0, j); y1 = std::max(y1, j); }
  if (x1 < 0) return vec4(-1);
  for (int guard = 0; guard < 64; guard++) {
    int n = 0, k = 0; for (int j = y0; j <= y1; j++) for (int i = x0; i <= x1; i++) { n++; k += solid(i, j); }
    if (k * 5 >= n * 4 || (x1 - x0 < 2 && y1 - y0 < 2)) break;
    // (the emptiest of its four edges goes)
    auto edge = [&](int side) { int e = 0, m = 0;
      if (side < 2) { const int i = side ? x1 : x0; for (int j = y0; j <= y1; j++) { m++; e += !solid(i, j); } }
      else { const int j = side == 3 ? y1 : y0; for (int i = x0; i <= x1; i++) { m++; e += !solid(i, j); } }
      return m ? (float)e / m : 0.f; };
    int worst = 0; float wv = -1; for (int sd = 0; sd < 4; sd++) { const float v = edge(sd); if (v > wv && ((sd < 2 && x1 > x0) || (sd >= 2 && y1 > y0))) { wv = v; worst = sd; } }
    if (worst == 0) x0++; else if (worst == 1) x1--; else if (worst == 2) y0++; else y1--;
  }
  return vec4((x0 + 0.5f) / S, (y0 + 0.5f) / S, (x1 + 0.5f) / S, (y1 + 0.5f) / S);
}
// a small window round the picture's brightest colour (a berry's red, a bulb's glow)
vec4 vividWindow(const MeshCtx& c, const Palette& pal) {
  const int S = c.tiles ? c.tiles->size : 32;
  const float h = 1.5f / S;
  return vec4(pal.vivid.x - h, pal.vivid.y - h, pal.vivid.x + h, pal.vivid.y + h);
}
// the picture's greens (its leaves and stalks), darkest to lightest: a flower's leaves are never cut from its petals.
// A picture with no greens to speak of (a grey one the climate tints, a dead bush) keeps all its colours.
const Palette& greensOf(const MeshCtx& c, int tile) {
  std::lock_guard<std::mutex> lk(g_mx);
  checkGen(c);
  auto it = g_green.find(tile);
  if (it != g_green.end()) return *it->second;
  auto P = std::make_unique<Palette>(paletteOf(c, tile));
  if (c.tiles && tile >= 0 && tile < c.tiles->count) {
    std::vector<std::pair<float, vec2>> g;
    const int S = c.tiles->size;
    for (int j = 0; j < S; j++) for (int i = 0; i < S; i++) {
      const u8* px = c.tiles->px(tile, i, j);
      if (px[3] < 128 || px[1] < px[0] * 1.05f || px[1] < px[2] * 1.05f) continue;
      g.push_back({0.3f * px[0] + 0.59f * px[1] + 0.11f * px[2], vec2((i + 0.5f) / S, (j + 0.5f) / S)});
    }
    if (g.size() >= 6 && g.size() * 5 >= P->byLum.size()) { std::sort(g.begin(), g.end(), [](const auto& a, const auto& b) { return a.first < b.first; }); P->byLum = std::move(g); }
  }
  return *g_green.emplace(tile, std::move(P)).first->second;
}

// a fern's frond: a stalk arching up and out, leaflets down both sides (the kit's frond curls right over, as an alien
// frond does; a fern's stands up and only bows at its tip)
void frond(Plant& P, const Palette& pal, vec3 foot, vec3 dir, float len, float w, bool sway) {
  vec3 p = foot, dd = glm::normalize(dir);
  const vec3 out = glm::normalize(vec3(dir.x, 0, dir.z) + vec3(1e-5f));
  for (int s = 0; s < 4; s++) {
    const vec3 q = p + dd * (len / 4);
    prism(P, p, dd, 0.018f * w, len / 4, 0, 3, pal.at(0.25f), pal.at(0.35f), pal.at(0.35f), sway, 0.013f * w);
    const vec3 side = glm::normalize(glm::cross(dd, vec3(0, 1, 0)) + vec3(1e-5f));
    for (int sd : {-1, 1}) leafBlade(P, (p + q) * 0.5f, glm::normalize(side * (float)sd + dd * 0.6f - vec3(0, 0.15f, 0)), (0.24f - 0.04f * s) * len, 0.045f * w, -0.02f, pal.at(0.4f + 0.1f * s), pal.at(0.6f + 0.08f * s), sway);
    p = q; dd = glm::normalize(dd + out * 0.12f - vec3(0, 0.12f, 0));
  }
}
void leaf(Plant& P, const Palette& pal, const std::string& kind, vec3 foot, vec3 dir, float len, float w, PlaceRand R, int salt, bool sway) {
  if (kind == "frond") frond(P, pal, foot, dir, len, w, sway);
  else leafPart(P, pal, kind, foot, dir, len, w, R, salt, sway);
}
// an ear of grain: a slim ribbed spike along `up`
void ear(Plant& P, const Palette& pal, vec3 at, vec3 up, float s, bool sway) {
  const vec3 u = glm::normalize(up);
  prism(P, at - u * 0.01f, u, 0.03f * s, 0.12f * s, 0.05f * s, 5, pal.at(0.65f), pal.at(0.8f), pal.at(0.95f), sway, 0.035f * s);
}
void head(Plant& P, const Palette& pal, const std::string& kind, vec3 at, vec3 up, float s, PlaceRand R, int salt, bool sway) {
  if (kind == "ear") ear(P, pal, at, up, s, sway);
  else if (kind == "cattail") {   // a fat dark spike on its stalk, a thin point over it
    const vec3 u = glm::normalize(up);
    prism(P, at - u * 0.2f * s, u, 0.045f * s, 0.2f * s, 0.07f * s, 6, pal.at(0.06f), pal.at(0.12f), pal.at(0.3f), sway, 0.045f * s);
  }
  else headPart(P, pal, kind, at, up, s, R, salt, sway);
}

// the plans ------------------------------------------------------------------------------------------------------------
struct Ctx {
  MeshCtx& c; Plant& P; Plant& Ph;           // the plant, and its head (a two-tall flower's upper picture)
  const Palette& leaves; const Palette& pal; const Palette& heads;
  HomeSpec S; PlaceRand R; vec3 o; float H, sc, turn; int n, nh;
};

void tuft(Ctx& k) {
  for (int i = 0; i < k.n; i++) {
    const float a = k.turn + TAU_F * i / k.n + k.R(i + 2) * 0.8f, rr = (0.04f + 0.26f * k.R(i + 3)) * std::min(1.f, k.sc);
    const vec3 foot = k.o + vec3(std::cos(a) * rr, -0.02f, std::sin(a) * rr);
    const float out = k.S.spread * (0.6f + 0.6f * k.R(i + 4));
    const vec3 dir = glm::normalize(vec3(std::cos(a) * out, 1.f, std::sin(a) * out));
    const float len = k.H * (0.55f + 0.45f * k.R(i + 5));
    leaf(k.P, k.leaves, k.S.leaf, foot, dir, len, k.S.width * k.sc, k.R, 10 + i * 7, k.S.sway);
    if (i < k.nh) head(k.Ph, k.heads, k.S.head, foot + dir * len, dir, k.sc, k.R, 200 + i * 5, k.S.sway);
  }
}
void rosette(Ctx& k) {
  const bool tall = k.S.leaf == "frond";
  for (int i = 0; i < k.n; i++) {
    const float a = k.turn + TAU_F * i / k.n + k.R(i + 2) * 0.4f;
    const bool up = tall || k.S.leafLen > 0;   // (leaves as tall as the plant: a fern's fronds, a cabbage's leaves)
    const vec3 dir = up ? glm::normalize(vec3(std::cos(a), 0, std::sin(a)) * (0.35f + 0.5f * k.S.spread) + vec3(0, 1, 0)) : glm::normalize(vec3(std::cos(a), 0.45f, std::sin(a)));
    const float len = tall ? k.H * (0.95f + 0.25f * k.R(i + 3)) : k.S.leafLen > 0 ? k.H * k.S.leafLen * (0.85f + 0.25f * k.R(i + 3)) : (0.16f + 0.1f * k.R(i + 3)) * k.sc;
    leaf(k.P, k.leaves, k.S.leaf, k.o + vec3(0, 0.02f, 0), dir, len, k.S.width * k.sc, k.R, 10 + i * 5, k.S.sway);
  }
  for (int i = 0; i < k.nh; i++) {
    const float a = k.turn + TAU_F * i / std::max(1, k.nh) + k.R(i + 40), rr = i == 0 ? 0.02f : 0.12f;
    const vec3 foot = k.o + vec3(std::cos(a) * rr, 0, std::sin(a) * rr);
    const float h = k.H * (i == 0 ? 1.f : 0.75f + 0.2f * k.R(i + 41));
    const vec3 top = foot + vec3(std::cos(a) * 0.04f, h, std::sin(a) * 0.04f);
    prism(k.P, foot, glm::normalize(top - foot), 0.016f * k.sc, glm::length(top - foot), 0, 3, k.leaves.at(0.3f), k.leaves.at(0.45f), k.leaves.at(0.45f), k.S.sway, 0.012f * k.sc);
    head(k.Ph, k.heads, k.S.head, top, vec3(0, 1, 0), k.sc, k.R, 100 + i * 9, k.S.sway);
  }
}
void bush(Ctx& k) {
  const vec2 twig = k.pal.at(0.12f), twig2 = k.pal.at(0.22f);
  int placed = 0;
  for (int i = 0; i < k.n; i++) {
    const float a = k.turn + TAU_F * i / k.n + k.R(i + 2) * 0.6f, out = k.S.spread * (0.6f + 0.6f * k.R(i + 3));
    const vec3 dir = glm::normalize(vec3(std::cos(a) * out, 1.f, std::sin(a) * out));
    const float L = k.H * (0.5f + 0.4f * k.R(i + 4));
    const vec3 m = k.o + dir * L;
    prism(k.P, k.o + vec3(0, -0.02f, 0), dir, 0.028f * k.sc, L, 0, 4, twig, twig2, twig2, k.S.sway, 0.018f * k.sc);
    for (int f = 0; f < 2; f++) {
      const float b2 = a + (f ? 0.7f : -0.7f);
      const vec3 d2 = glm::normalize(dir + vec3(std::cos(b2) * 0.6f, 0.15f, std::sin(b2) * 0.6f));
      const float L2 = k.H * (0.3f + 0.2f * k.R(i * 3 + f + 20));
      prism(k.P, m, d2, 0.018f * k.sc, L2, 0, 4, twig, twig2, twig2, k.S.sway, 0.01f * k.sc);
      if (k.S.leaf != "none") leaf(k.P, k.leaves, k.S.leaf, m + d2 * (L2 * 0.4f), d2, L2 * 0.8f, k.S.width * k.sc, k.R, 30 + i * 3 + f, k.S.sway);
      if (k.S.head != "none" && placed < k.nh && (f == 0 || k.nh > k.n)) { head(k.Ph, k.heads, k.S.head, m + d2 * L2, d2, k.sc * k.S.headSize, k.R, 300 + i * 2 + f, k.S.sway); placed++; }
    }
  }
}
void sapling(Ctx& k) {
  const float h = k.H * 0.62f;
  prism(k.P, k.o + vec3(0, -0.02f, 0), vec3(0, 1, 0), 0.03f * k.sc, h, 0, 5, k.pal.at(0.1f), k.pal.at(0.2f), k.pal.at(0.2f), k.S.sway, 0.018f * k.sc);
  for (int i = 0; i < k.n; i++) {
    const float a = k.turn + TAU_F * i / k.n + k.R(i + 2) * 0.5f, up = h + (k.H - h) * (0.2f + 0.6f * k.R(i + 3));
    const float r = (0.07f + 0.05f * k.R(i + 4)) * k.sc, out = (i == 0 ? 0.f : 0.08f + 0.06f * k.S.spread) * k.sc;
    const vec3 at = k.o + vec3(std::cos(a) * out, up, std::sin(a) * out);
    if (i) prism(k.P, k.o + vec3(0, h * 0.8f, 0), glm::normalize(at - (k.o + vec3(0, h * 0.8f, 0))), 0.012f * k.sc, glm::length(at - (k.o + vec3(0, h * 0.8f, 0))), 0, 3, k.pal.at(0.15f), k.pal.at(0.2f), k.pal.at(0.2f), k.S.sway);
    // (a little sprig of its own leaves at each twig's end: three of them out round it, from its picture)
    for (int j = 0; j < 3; j++) {
      const float b2 = a + TAU_F * j / 3 + k.R(i * 3 + j + 30) * 0.6f;
      leafBlade(k.P, at, glm::normalize(vec3(std::cos(b2), 0.45f + 0.3f * k.R(i * 3 + j + 40), std::sin(b2))), r * 2.6f, r * 0.9f, 0.01f, k.leaves.at(0.45f), k.leaves.at(0.8f), k.S.sway);
    }
  }
}
void mushroom(Ctx& k) {
  const float h = k.H * 0.6f;
  prism(k.P, k.o + vec3(0, -0.02f, 0), vec3(0, 1, 0), 0.045f * k.sc, h, 0, 6, k.pal.at(0.8f), k.pal.at(0.9f), k.pal.at(0.9f), false, 0.04f * k.sc);
  head(k.P, k.heads, "cap", k.o + vec3(0, h, 0), vec3(0, 1, 0), k.H * 0.55f, k.R, 7, false);
}
void sunflower(Ctx& k) {
  const float h = k.H;
  prism(k.P, k.o + vec3(0, -0.02f, 0), vec3(0, 1, 0), 0.04f * k.sc, h, 0, 5, k.leaves.at(0.3f), k.leaves.at(0.45f), k.leaves.at(0.45f), false, 0.03f * k.sc);
  for (int i = 0; i < 4; i++) {
    const float a = k.turn + i * 2.3f, y = h * (0.25f + 0.17f * i);
    leafPart(k.P, k.leaves, "broad", k.o + vec3(0, y, 0), glm::normalize(vec3(std::cos(a), 0.35f, std::sin(a))), 0.3f * k.sc, k.sc * 1.6f, k.R, 20 + i, k.S.sway);
  }
  // the head, facing east (+x) a little upward: a disc of the dark middle, the bright petals round it
  const vec3 f = glm::normalize(vec3(1, 0.6f, 0)), at = k.o + vec3(0.06f, h, 0);
  prism(k.Ph, at - f * 0.03f, f, 0.24f * k.sc, 0.07f, 0, 10, k.heads.at(0.05f), k.heads.at(0.12f), k.heads.at(0.1f), false);
  vec3 U, W; frame(f, U, W);
  for (int i = 0; i < 14; i++) {
    const float a = TAU_F * i / 14;
    const vec3 d = U * std::cos(a) + W * std::sin(a);
    leafBlade(k.Ph, at + d * 0.2f * k.sc + f * 0.04f, glm::normalize(d + f * 0.15f), 0.2f * k.sc, 0.055f * k.sc, 0.f, k.heads.vivid, k.heads.at(0.95f), false);
  }
}
// a stacked plant's place in its column: its own block's place, the column's foot's world height (so a strand runs on unbroken)
void stackAt(const MeshCtx& c, BlockId id, int x, int y, int z, int& below, int& total) { stackOf(c, id, x, y, z, below, total); }
void cane(Ctx& k, BlockId id, int x, int y, int z) {
  int below = 0, total = 1; stackAt(k.c, id, x, y, z, below, total);
  const bool top = below == total - 1;
  const PlaceRand Q{hash32(k.c.wx0 + x, 0, k.c.wz0 + z, 0xCA9E)};   // (the column's own: the same at every height)
  const int stalks = std::clamp(k.n, 1, 3);   // (sugar cane three; bamboo one, thick)
  for (int s = 0; s < stalks; s++) {
    const float a = Q(s) * TAU_F, rr = s == 0 ? 0.04f : 0.17f + 0.06f * Q(s + 3);
    const vec3 base = k.o + vec3(std::cos(a + s * 2.1f) * rr, 0, std::sin(a + s * 2.1f) * rr);
    const float h = top ? 0.75f + 0.2f * Q(s + 6) : 1.f, r = 0.055f * k.S.width;
    // two joints a block: a darker ring at each
    for (int j = 0; j < 2; j++) {
      const float y0 = 0.5f * j, y1 = std::min(h, 0.5f * (j + 1));
      if (y1 <= y0) continue;
      prism(k.P, base + vec3(0, y0, 0), vec3(0, 1, 0), r, y1 - y0 - 0.04f, 0, 5, k.leaves.at(0.45f), k.leaves.at(0.6f), k.leaves.at(0.6f), false);
      prism(k.P, base + vec3(0, y1 - 0.04f, 0), vec3(0, 1, 0), r * 1.15f, 0.04f, 0, 5, k.leaves.at(0.25f), k.leaves.at(0.3f), k.leaves.at(0.3f), false);
      if ((j + s + below) % 2 == 0) {
        const float la = a + j * 2.6f + s;
        leafPart(k.P, k.leaves, "blade", base + vec3(0, y1 - 0.05f, 0), glm::normalize(vec3(std::cos(la), 0.9f, std::sin(la))), 0.42f, 1.3f, k.R, 40 + s * 3 + j, false);
      }
    }
  }
}
void kelp(Ctx& k, BlockId id, int x, int y, int z) {
  int below = 0, total = 1; stackAt(k.c, id, x, y, z, below, total);
  const bool top = below == total - 1;
  const int wy = k.c.wy0 + y, wx = k.c.wx0 + x, wz = k.c.wz0 + z;
  const PlaceRand Q{hash32(wx, 0, wz, 0x4E1F)};
  auto at = [&](float yy) { const float t = yy + Q(1) * 9; return vec3(std::sin(t * 1.3f) * 0.1f, 0, std::cos(t * 1.1f) * 0.1f); };
  const vec3 a0 = k.o + at((float)wy), a1 = k.o + at((float)wy + (top ? 0.8f : 1.f)) + vec3(0, top ? 0.8f : 1.f, 0);
  prism(k.P, a0 - vec3(0, below == 0 ? 0.02f : 0.f, 0), glm::normalize(a1 - a0), 0.035f, glm::length(a1 - a0), top ? 0.06f : 0.f, 5, k.leaves.at(0.3f), k.leaves.at(0.45f), k.leaves.at(0.5f), false);
  for (int j = 0; j < 2; j++) {
    const float yy = 0.3f + 0.45f * j, la = (wy * 2 + j) * 2.4f + Q(2) * TAU_F;
    const vec3 foot = a0 + (a1 - a0) * yy;
    leafPart(k.P, k.leaves, "broad", foot, glm::normalize(vec3(std::cos(la), 0.9f, std::sin(la))), 0.35f, 1.4f, k.R, 60 + j, false);
  }
}
// the vine on the wall `f` turns to (as the plate it was: meta & 3), strands down it with leaves along them
void vine(Ctx& k, int f) {
  auto onWall = [&](float lx, float yy, float out) {   // (lx across the wall, out off it, in the cell's own frame)
    vec2 r;
    const float lz = 1.5f / 32 + out;
    switch (f) { case 1: r = vec2(1 - lz, lx); break; case 2: r = vec2(1 - lx, 1 - lz); break; case 3: r = vec2(lz, 1 - lx); break; default: r = vec2(lx, lz); }
    return vec3(k.o.x - 0.5f + r.x, k.o.y + yy, k.o.z - 0.5f + r.y);
  };
  for (int s = 0; s < k.n; s++) {
    const float lx = (s + 0.5f) / k.n + (k.R(s) - 0.5f) * 0.12f, len = 0.65f + 0.35f * k.R(s + 10);
    const vec3 top = onWall(lx, 1.f, 0.02f), bot = onWall(lx + (k.R(s + 20) - 0.5f) * 0.1f, 1.f - len, 0.03f);
    prism(k.P, top, glm::normalize(bot - top), 0.018f * k.S.width, glm::length(bot - top), 0, 3, k.leaves.at(0.2f), k.leaves.at(0.3f), k.leaves.at(0.3f), k.S.sway, 0.012f * k.S.width);
    for (int j = 0; j < 4; j++) {
      const float t = (j + 0.5f) / 4, side = (j + s) & 1 ? 1.f : -1.f;
      const vec3 p = top + (bot - top) * t, q = onWall(lx + side * 0.16f, 1.f - len * t - 0.06f, 0.05f);
      leafPart(k.P, k.leaves, "broad", p, glm::normalize(q - p), 0.15f * k.S.width, 1.2f, k.R, 80 + s * 4 + j, k.S.sway);
    }
  }
}
void pad(Ctx& k, int f) {
  const float y = 1.5f / 32, r = 0.42f * k.sc, notch = k.R(1) * TAU_F + f * 1.5708f;
  const int N = 12;
  const vec3 c0 = k.o + vec3((k.R(2) - 0.5f) * 0.1f, y, (k.R(3) - 0.5f) * 0.1f);
  for (int i = 0; i < N; i++) {
    const float a0 = notch + 0.35f + (TAU_F - 0.7f) * i / N, a1 = notch + 0.35f + (TAU_F - 0.7f) * (i + 1) / N;
    const float r0 = r * (0.95f + 0.07f * k.R(i + 4)), r1 = r * (0.95f + 0.07f * k.R(i + 5));
    const vec3 p0 = c0 + vec3(std::cos(a0) * r0, 0.012f, std::sin(a0) * r0), p1 = c0 + vec3(std::cos(a1) * r1, 0.012f, std::sin(a1) * r1);
    const vec3 top[4] = {c0 + vec3(0, 0.02f, 0), p1, p0, p0};   // (facing up: its own picture laid on it, seen from over it)
    auto uv = [&](vec3 q) { return vec2(std::clamp(0.5f + (q.x - c0.x) / (2.1f * r), 0.02f, 0.98f), std::clamp(0.5f + (q.z - c0.z) / (2.1f * r), 0.02f, 0.98f)); };
    const vec2 ut[4] = {uv(top[0]), uv(top[1]), uv(top[2]), uv(top[3])};
    k.P.faceUV(top, ut, false);
    const vec3 rim[4] = {p0, p1, p1 - vec3(0, 0.025f, 0), p0 - vec3(0, 0.025f, 0)};
    k.P.face(rim, k.leaves.at(0.25f), false);
  }
}


// a crystal growth: shards from one foot, the middle one tallest, six-sided and pointed (amethyst, emberglass)
void crystal(Ctx& k) {
  for (int i = 0; i < k.n; i++) {
    const float a = k.turn + TAU_F * i / k.n + k.R(i + 2) * 0.6f, lean = i == 0 ? 0.08f : 0.3f + 0.35f * k.R(i + 3);
    const vec3 A = glm::normalize(vec3(std::cos(a) * lean, 1, std::sin(a) * lean));
    const float len = k.H * (i == 0 ? 1.f : 0.45f + 0.45f * k.R(i + 4)), r = k.sc * (i == 0 ? 0.1f : 0.055f + 0.035f * k.R(i + 5));
    const vec3 base = k.o + vec3(std::cos(a), 0, std::sin(a)) * (i == 0 ? 0.f : 0.07f * k.sc) + vec3(0, -0.04f, 0);
    prism(k.P, base, A, r, len, r * 1.8f, 6, k.pal.at(0.55f), k.pal.at(0.78f), k.pal.at(0.97f), false, r * 0.9f);
  }
}
// a strand of a stack (cave vines, weeping vines, roots, the End's furs and vines): a few thin strands through the block
// from the side it hangs from, leaves (or berries, buds) along them, a tip where the stack ends; one strand up the whole stack
void strand(Ctx& k, BlockId id, int x, int y, int z, bool down) {
  const int wx = k.c.wx0 + x, wz = k.c.wz0 + z, wy = k.c.wy0 + y;
  const bool more = k.c.at(x, y + (down ? -1 : 1), z) == id;   // (the stack goes on past this block)
  const PlaceRand Q{hash32(wx, 0, wz, 0x57AD)};   // (the column's own: every block of it the same strands)
  const int n = std::max(1, k.n);
  for (int s = 0; s < n; s++) {
    const float a = Q(s) * TAU_F, rr = n == 1 ? 0.f : 0.08f + 0.18f * Q(s + 5);
    auto at = [&](float yy) { const float t = yy + Q(s + 9) * 7; return vec3(std::cos(a) * rr + std::sin(t * 2.1f) * 0.05f, 0, std::sin(a) * rr + std::cos(t * 1.7f) * 0.05f); };
    const float from = down ? 1.f : 0.f, len = more ? 1.f : 0.55f + 0.35f * Q(s + 13), to = down ? 1.f - len : len;
    const vec3 p0 = k.o + at((float)wy + from) + vec3(0, from, 0), p1 = k.o + at((float)wy + to) + vec3(0, to, 0);
    const float r = 0.025f * k.S.width;
    prism(k.P, p0, glm::normalize(p1 - p0), r, glm::length(p1 - p0), more ? 0.f : 0.04f, 4, k.leaves.at(0.25f), k.leaves.at(0.4f), k.leaves.at(0.5f), false, more ? r : r * 0.6f);
    for (int j = 0; j < 3; j++) {
      const float t = (j + 0.4f) / 3.f;
      if (t > len) break;
      const vec3 q = p0 + (p1 - p0) * (t / len);
      const float la = a + (j + s + wy) * 2.2f;
      leaf(k.P, k.leaves, k.S.leaf, q, glm::normalize(vec3(std::cos(la), down ? -0.5f : 0.6f, std::sin(la))), 0.16f * k.S.width, 1.f, k.R, 70 + s * 3 + j, false);
      if (k.S.head != "none" && (j + s + wy) % 2 == 0 && k.nh > 0) head(k.Ph, k.heads, k.S.head, q + vec3(std::cos(la), 0, std::sin(la)) * 0.05f, vec3(0, down ? -1 : 1, 0), k.sc * 0.6f, k.R, 90 + s * 3 + j, false);
    }
  }
}
// a coral: forked branches up from one foot, rounded at their tips (or, "lump", a brain coral's folded mound)
void coral(Ctx& k) {
  if (k.S.leaf == "lump") {
    lumpBall(k.P, k.o + vec3(0, k.H * 0.42f, 0), vec3(0.32f, k.H * 0.45f, 0.32f) * k.sc, 3, 7, k.pal.at(0.35f), k.pal.at(0.6f), k.pal.at(0.85f), false, k.turn);
    return;
  }
  for (int i = 0; i < k.n; i++) {
    const float a = k.turn + TAU_F * i / k.n + k.R(i + 2) * 0.5f, out = 0.25f + 0.35f * k.R(i + 3);
    const vec3 d0 = glm::normalize(vec3(std::cos(a) * out, 1, std::sin(a) * out));
    const float L = k.H * (0.45f + 0.25f * k.R(i + 4));
    const vec3 m = k.o + d0 * L;
    prism(k.P, k.o + vec3(0, -0.03f, 0), d0, 0.05f * k.sc, L, 0, 5, k.pal.at(0.4f), k.pal.at(0.55f), k.pal.at(0.55f), false, 0.04f * k.sc);
    for (int f = 0; f < 2; f++) {
      const float b2 = a + (f ? 0.8f : -0.8f);
      const vec3 d2 = glm::normalize(d0 + vec3(std::cos(b2) * 0.5f, 0.3f, std::sin(b2) * 0.5f));
      const float L2 = k.H * (0.3f + 0.2f * k.R(i * 3 + f + 20));
      prism(k.P, m, d2, 0.035f * k.sc, L2, 0.03f, 5, k.pal.at(0.5f), k.pal.at(0.65f), k.pal.at(0.85f), false, 0.03f * k.sc);
      if (k.S.head != "none") head(k.P, k.pal, k.S.head, m + d2 * L2, d2, k.sc * 0.7f, k.R, 40 + i * 2 + f, false);
    }
  }
}
// a coral fan: blades fanned out in one upright plane from its foot, a thin rib down each
void fan(Ctx& k) {
  const float a = k.turn;
  const vec3 side(std::cos(a), 0, std::sin(a));
  for (int i = 0; i < k.n; i++) {
    const float t = (i + 0.5f) / k.n - 0.5f;
    const vec3 dir = glm::normalize(side * (t * 1.6f) + vec3(0, 1, 0));
    leafBlade(k.P, k.o + vec3(0, 0.02f, 0), dir, k.H * (0.8f + 0.25f * k.R(i + 3)), 0.12f * k.sc, 0.f, k.pal.at(0.45f + 0.1f * (i & 1)), k.pal.at(0.75f), false);
  }
}
// a lichen on its wall (meta & 3, as a vine's): flat round patches of it pressed to the wall
void lichen(Ctx& k, int f) {
  auto onWall = [&](float lx, float yy, float out) {
    vec2 r; const float lz = 0.02f + out;
    switch (f) { case 1: r = vec2(1 - lz, lx); break; case 2: r = vec2(1 - lx, 1 - lz); break; case 3: r = vec2(lz, 1 - lx); break; default: r = vec2(lx, lz); }
    return vec3(k.o.x - 0.5f + r.x, k.o.y + yy, k.o.z - 0.5f + r.y);
  };
  const vec3 nrm = glm::normalize(onWall(0.5f, 0.5f, 0.1f) - onWall(0.5f, 0.5f, 0.f));
  for (int i = 0; i < k.n; i++) {
    const vec3 c0 = onWall(0.15f + 0.7f * k.R(i + 2), 0.15f + 0.7f * k.R(i + 3), 0.f);
    const float r = (0.08f + 0.08f * k.R(i + 4)) * k.sc;
    vec3 U, W; frame(nrm, U, W);
    const int N = 6;
    for (int j = 0; j < N; j++) {
      const float a0 = TAU_F * j / N, a1 = TAU_F * (j + 1) / N;
      const vec3 q[4] = {c0 + nrm * 0.02f, c0 + (U * std::cos(a0) + W * std::sin(a0)) * r, c0 + (U * std::cos(a1) + W * std::sin(a1)) * r, c0 + nrm * 0.02f};
      vec3 t[4] = {q[0], q[2], q[1], q[3]};
      if (glm::dot(glm::cross(q[1] - q[0], q[2] - q[0]), nrm) > 0) { t[1] = q[1]; t[2] = q[2]; }
      k.P.face(t, (j & 1) ? k.pal.at(0.6f) : k.pal.at(0.8f), false);
    }
  }
}
// a blossom hanging from the ceiling: its petals spread round under it, a ring of leaves over them
void blossom(Ctx& k) {
  const vec3 top = k.o + vec3(0, 0.98f, 0);
  for (int i = 0; i < 6; i++) {
    const float a = k.turn + TAU_F * i / 6;
    leafBlade(k.P, top, glm::normalize(vec3(std::cos(a), -0.1f, std::sin(a))), 0.42f * k.sc, 0.11f * k.sc, -0.02f, k.leaves.at(0.4f), k.leaves.at(0.6f), false);
    leafBlade(k.Ph, top - vec3(0, 0.05f, 0), glm::normalize(vec3(std::cos(a + 0.5f), -0.6f, std::sin(a + 0.5f))), 0.3f * k.sc, 0.08f * k.sc, 0.f, k.heads.vivid, k.heads.at(0.95f), false);
  }
  lumpBall(k.Ph, top - vec3(0, 0.1f, 0), vec3(0.08f) * k.sc, 2, 5, k.heads.at(0.85f), k.heads.vivid, k.heads.vivid, false);
}
// a little pile: a few faceted lumps (stones, bones, a boulder) lying on the ground
void pile(Ctx& k) {
  for (int i = 0; i < k.n; i++) {
    const float a = k.turn + TAU_F * i / k.n, rr = i == 0 ? 0.f : 0.18f + 0.1f * k.R(i + 2);
    const float r = (i == 0 ? 0.24f : 0.11f + 0.06f * k.R(i + 3)) * k.H * 2.f;
    lumpBall(k.P, k.o + vec3(std::cos(a) * rr, r * 0.6f, std::sin(a) * rr), vec3(r, r * 0.75f, r * 0.9f), 2, 5, k.pal.at(0.3f), k.pal.at(0.55f), k.pal.at(0.8f), false, k.R(i + 4) * TAU_F);
  }
}
// a spike of a hanging stack (a stalactite): wide at its root, to a point at its free end
void spike(Ctx& k, BlockId id, int x, int y, int z, bool down) {
  int ahead = 0; while (ahead < 8 && k.c.inside(y + (down ? -1 : 1) * (ahead + 1)) && k.c.at(x, y + (down ? -1 : 1) * (ahead + 1), z) == id) ahead++;
  const float rRoot = std::min(0.38f, 0.06f + 0.11f * (ahead + 1)), rTip = ahead == 0 ? 0.01f : std::min(0.38f, 0.06f + 0.11f * ahead);
  const vec3 a = k.o + vec3(0, down ? 1.f : 0.f, 0), b = k.o + vec3(0, down ? 0.f : 1.f, 0);
  prism(k.P, a, glm::normalize(b - a), rRoot, 1.f, 0, 7, k.pal.at(0.35f), k.pal.at(0.55f), k.pal.at(0.75f), false, rTip);
}

// a chorus plant: a knotted joint in the cell's middle, a faceted stem out to each piece of it beside it (and down to the
// end stone it grows from); its flower a round bloom of fat petals
void chorus(Ctx& k, int x, int y, int z, bool flower) {
  const vec3 m = k.o + vec3(0, 0.5f, 0);
  auto isC = [&](int dx, int dy, int dz) { const BlockId b = k.c.at(x + dx, y + dy, z + dz); return b && traits(b).chorus; };
  if (flower) {
    lumpBall(k.P, m, vec3(0.3f, 0.28f, 0.3f), 3, 6, k.pal.at(0.35f), k.pal.at(0.65f), k.pal.at(0.9f), false, k.turn);
    for (int i = 0; i < 5; i++) {
      const float a = k.turn + TAU_F * i / 5;
      leafBlade(k.P, m + vec3(0, 0.12f, 0), glm::normalize(vec3(std::cos(a), 0.5f, std::sin(a))), 0.32f, 0.12f, 0.06f, k.pal.at(0.75f), k.pal.at(0.95f), false);
    }
    if (isC(0, -1, 0)) prism(k.P, m, vec3(0, -1, 0), 0.16f, 0.5f, 0, 6, k.pal.at(0.3f), k.pal.at(0.45f), k.pal.at(0.45f), false);
    return;
  }
  lumpBall(k.P, m, vec3(0.24f), 2, 6, k.pal.at(0.3f), k.pal.at(0.55f), k.pal.at(0.75f), false, k.turn);
  const BlockId below = k.c.at(x, y - 1, z);
  const bool down = isC(0, -1, 0) || (below && k.c.R.block(below).key == "end_stone");
  const ivec3 D[6] = {{0, -1, 0}, {0, 1, 0}, {1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}};
  const bool on[6] = {down, isC(0, 1, 0), isC(1, 0, 0), isC(-1, 0, 0), isC(0, 0, 1), isC(0, 0, -1)};
  for (int i = 0; i < 6; i++) if (on[i])
    prism(k.P, m, vec3(D[i]), 0.18f, 0.5f, 0, 6, k.pal.at(0.35f), k.pal.at(0.5f), k.pal.at(0.5f), false, 0.17f);
}
// a cobweb: threads spun out from its middle in two crossing sheets, a ring of thread round each, thin as silk
void web(Ctx& k) {
  const vec3 m = k.o + vec3(0, 0.5f, 0);
  constexpr int N = 6;
  for (int s = 0; s < 2; s++) {
    const float a = k.turn + s * 1.35f;
    const vec3 U(std::cos(a), 0, std::sin(a)), V(0, 1, 0);
    vec3 tip[N];
    for (int i = 0; i < N; i++) {
      const float b = TAU_F * i / N + (k.R(s * 10 + i) - 0.5f) * 0.5f, L = 0.4f + 0.09f * k.R(s * 10 + i + 40);
      const vec3 d = U * std::cos(b) + V * std::sin(b);
      tip[i] = m + d * L;
      prism(k.P, m, d, 0.008f, L, 0, 3, k.pal.at(0.75f), k.pal.at(0.9f), k.pal.at(0.9f), false);
    }
    for (int i = 0; i < N; i++) {   // (a ring a little over halfway out, sagging between its spokes)
      const vec3 p0 = m + (tip[i] - m) * 0.55f, p1 = m + (tip[(i + 1) % N] - m) * 0.55f;
      prism(k.P, p0, glm::normalize(p1 - p0), 0.006f, glm::length(p1 - p0), 0, 3, k.pal.at(0.7f), k.pal.at(0.85f), k.pal.at(0.85f), false);
    }
  }
}
// a cocoa pod on the side of its log (meta & 3 its age, (meta >> 4) & 3 the side it hangs on, as its block's box): a
// ribbed pod, bigger and riper with age, hanging from a short stalk out of the bark
void pod(Ctx& k, int meta) {
  const int st = std::min(2, meta & 3), f = (meta >> 4) & 3;
  const float w = 4.f + st * 2, h = 5.f + st * 2;   // (px)
  auto at = [&](vec3 p) { for (int i = 0; i < f; i++) p = vec3(16 - p.z, p.y, p.x); return k.o + vec3(-0.5f, 0, -0.5f) + p / 16.f; };
  const vec3 c = at(vec3(8, 12 - h * 0.52f, 1 + w * 0.5f)), s0 = at(vec3(8, 12.8f, 0)), s1 = at(vec3(8, 11.4f, 1 + w * 0.5f));
  prism(k.P, s0, glm::normalize(s1 - s0), 0.03f, glm::length(s1 - s0), 0, 4, k.pal.at(0.15f), k.pal.at(0.25f), k.pal.at(0.25f), false);
  lumpBall(k.P, c, vec3(w / 32 * 1.08f, h / 32, w / 32 * 1.08f), 4, 8, k.pal.at(0.25f), k.pal.at(0.55f), k.pal.at(0.85f), false, k.turn);
}
// fallen leaves or petals lying on the ground (pink petals, leaf litter): small flat leaves at every angle, a little apart
// and a little over each other, in the picture's colours
void litter(Ctx& k) {
  for (int i = 0; i < k.n; i++) {
    const float a = k.R(i + 2) * TAU_F, len = (0.13f + 0.07f * k.R(i + 6)) * k.sc;
    const vec3 at = k.o + vec3((k.R(i + 3) - 0.5f) * 0.78f, 0.01f + 0.004f * (i % 3), (k.R(i + 4) - 0.5f) * 0.78f);
    leafBlade(k.P, at, glm::normalize(vec3(std::cos(a), 0, std::sin(a))), len, len * 0.38f, 0.012f, k.pal.at(0.35f + 0.45f * k.R(i + 5)), k.pal.at(0.75f + 0.2f * k.R(i + 7)), false);
  }
}
} // namespace

bool plantDrawnAsSprite(const Registry& R, BlockId id) {
  if (!id || id >= (BlockId)R.blocks.size()) return false;
  const BlockDef& b = R.block(id);
  const bool cross = R.tRender[id] == (u8)Render::Cross;
  const bool flatPlant = R.tRender[id] == (u8)Render::Shape && (R.tShape[id] == ShapeKind::Petals || R.tShape[id] == ShapeKind::Carpet) &&
                         b.key.find("_carpet") == std::string::npos && b.key != "puddle" && b.key != "conveyor";
  if (!cross && !flatPlant) return false;
  if (b.props.value("fire", false) || R.tOrganic[id] || b.key == "pointed_dripstone") return false;
  return !(b.props.contains("plantTree") && b.props["plantTree"].is_string() && b.str("plantTree").rfind("plant/home_", 0) == 0);
}

bool homeFloraPlanKnown(const std::string& p) {
  static const char* K[] = {"tuft", "rosette", "bush", "sapling", "mushroom", "sunflower", "cane", "kelp", "vine", "pad",
                            "crystal", "strand", "coral", "fan", "lichen", "blossom", "pile", "spike", "chorus", "web", "pod", "litter"};
  for (const char* k : K) if (p == k) return true;
  return false;
}

bool emitHomeFlora(MeshCtx& c, std::vector<ChunkVertex>& d, BlockId id, int x, int y, int z, u8 meta) {
  if (!c.tiles || c.opt.foliage == 0) return false;   // (foliage detail Low: the flat cross)
  // (past the plants' detail ring: the same plant, lighter: fewer blades and leaves, fewer heads; never a sprite)
  const bool far = !c.opt.detail;
  const PartTree* T = treeFor(c, id);
  if (!T) return false;
  const BlockDef& b = c.R.block(id);
  const BlockTraits& BT = traits(id);
  const int wx = c.wx0 + x, wy = c.wy0 + y, wz = c.wz0 + z;
  HomeSpec S = specOf(*T, seeds::at(0, wx, wy, wz, (u32)Purpose::Flora));
  if (S.dbl && (meta & 1)) return true;   // (the upper half: the lower half drew the whole plant)
  // its pictures: its stage's for a crop, its upper half's for a two-tall plant's head
  int tile = b.faces[0], headTile = tile;
  int stage = 0, stages = 1;
  if (S.stages && BT.crop) {
    stages = std::max<int>(1, b.props.contains("crop") ? b.props["crop"].value("stages", (int)BT.stageTiles.size()) : (int)BT.stageTiles.size());
    stage = std::min<int>(meta & 15, stages - 1);
    if (!BT.stageTiles.empty()) tile = headTile = BT.stageTiles[std::min<size_t>(stage, BT.stageTiles.size() - 1)];
  }
  if (S.dbl && BT.upperTile >= 0) headTile = BT.upperTile;
  if (!S.headTile.empty()) { const int t = c.R.tile(S.headTile); if (t >= 0) headTile = t; }
  float yy = (float)y;
  if (c.R.tShape[c.at(x, y - 1, z)] == ShapeKind::Path) yy -= 1 / 16.f;   // (crops sit down into farmland)
  if (BT.tint) { c.tint = c.cornerTint((float)x + 0.5f, (float)z + 0.5f, BT.tint == 2 ? 1 : 0); c.tintKind = (u8)(1 + (BT.tint == 2 ? 1 : 0)); }
  const Lit L{(float)c.skyAt(x, y, z), (float)std::max<int>(c.blAt(x, y, z), c.R.tLight[id])};
  Plant P{c, d, tile, L, yy}, Ph{c, d, headTile, L, yy};
  // (its leaves, blades and petals wear strips of its own pack pictures: the plant's, and its head's)
  P.textured = Ph.textured = true; P.texCols = &columnsOf(c, tile); Ph.texCols = &columnsOf(c, headTile);
  // (its round parts: a mushroom's cap its picture's cap; a berry, a bulb, a puff the head picture's brightest; a coral's
  // mound or a chorus knot its picture's solid middle)
  P.win = solidWindow(c, tile, S.plan == "mushroom");
  Ph.win = S.head == "cap" ? solidWindow(c, headTile, true) : vividWindow(c, cachedPalette(c, headTile));
  const Palette& pal = cachedPalette(c, tile);
  const Palette& heads = cachedPalette(c, headTile);
  const Palette& leaves = greensOf(c, tile);
  const PlaceRand R{hash32(wx, wy, wz, 0x4F1A)};
  const float grow = S.stages ? 0.3f + 0.7f * (stage + 1) / (float)stages : 1.f;
  const float sc = S.scale, H = S.height * sc * grow;
  P.swayH = Ph.swayH = std::max(0.3f, H);
  int nh = (int)std::lround(S.heads);
  if (S.stages && stage < stages - 2) nh = 0;   // (a crop's heads at its last two stages)
  int nCount = std::max(1, (int)std::lround(S.count));
  if (far) { nCount = std::max(2, (nCount + 1) / 2); nh = nh > 0 ? std::max(1, nh / 2) : 0; }
  Ctx k{c, P, Ph, leaves, pal, heads, S, R, vec3(x + 0.5f, yy, z + 0.5f), H, sc, R(0) * TAU_F, nCount, nh};
  if (S.plan == "tuft") tuft(k);
  else if (S.plan == "rosette") rosette(k);
  else if (S.plan == "bush") bush(k);
  else if (S.plan == "sapling") sapling(k);
  else if (S.plan == "mushroom") mushroom(k);
  else if (S.plan == "sunflower") sunflower(k);
  else if (S.plan == "cane") cane(k, id, x, y, z);
  else if (S.plan == "kelp") kelp(k, id, x, y, z);
  else if (S.plan == "vine") vine(k, meta & 3);
  else if (S.plan == "pad") pad(k, meta & 3);
  else if (S.plan == "crystal") crystal(k);
  else if (S.plan == "strand") strand(k, id, x, y, z, b.props.value("hangs", false));
  else if (S.plan == "coral") coral(k);
  else if (S.plan == "fan") fan(k);
  else if (S.plan == "lichen") lichen(k, meta & 3);
  else if (S.plan == "blossom") blossom(k);
  else if (S.plan == "pile") pile(k);
  else if (S.plan == "chorus") chorus(k, x, y, z, BT.chorusFlower);
  else if (S.plan == "web") web(k);
  else if (S.plan == "pod") pod(k, meta);
  else if (S.plan == "litter") litter(k);
  else if (S.plan == "spike") spike(k, id, x, y, z, b.props.value("hangs", false) || (b.props.value("altTile", false) && (meta & 1)));
  c.tint = 0xFFFFFF; c.tintKind = 0;
  return true;
}

} // namespace dq
