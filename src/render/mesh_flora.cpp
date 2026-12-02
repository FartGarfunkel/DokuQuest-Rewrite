// render/mesh_flora.cpp — the other worlds' plants from a kit of parts (blocks.json "plant", placed by gen/planet_gen.cpp
// from a card's "flora" list), low-poly as the rest (render/mesh_organic_kit.h): each facet one colour of the plant's own
// picture, the soft parts swaying in the wind as the home world's foliage does (the sway rising from the foot to the tips).
//
// A plant is a body plan with parts swapped in, its numbers between the plan's bounds, picked for each plant by its place
// (so no two stand the same), its colours its picture's:
//   plan   tuft (leaves from one foot), bush (forked twigs), rosette (a ring of leaves, stalks rising from it), column (a
//          ribbed stem stacked a few high, arms on the tall ones), stalk (a stem stacked a few high under its head), curls
//          (stalks curling over), mound (a lumpy growth, pocked)
//   leaf   blade (narrow), broad (wide, drooping), frond (a stem with leaflets down it), lump (a tuft of leaves in a ball), none
//   head   none, flower (a ring of petals round a bright heart), bulb, pod (fat, ribbed), cap (a broad mushroom cap with
//          gills), glow (a bright round bulb), puff (a seed puff), crown (a domed top with a bloom)
//   count, height, spread, curl, heads: ranges ([a, b]) or numbers; scale: the whole plant (a range)
// The same kit makes every kind of world's plants (grass, scrub, succulents, fronds, flowers, fungal trees, tendrils,
// sponges, glowing horns, pods); "organicShape" names a preset of it when a block gives no "plant" of its own.
#include "render/mesh_organic.h"
#include "render/mesh_organic_kit.h"
#include "common/noise.h"
#include "common/part_tree.h"
#include "common/seeds.h"
#include <mutex>
#include <unordered_map>

namespace dq {

using namespace okit;

namespace {

struct Range { float lo, hi; float at(float t) const { return lo + (hi - lo) * t; } };
struct PlantSpec {
  std::string plan = "tuft", leaf = "blade", head = "none";
  Range count{7, 11}, height{0.3f, 0.6f}, spread{0.3f, 0.8f}, curl{0, 0}, heads{0, 0}, scale{1, 1}, width{1, 1};
  bool sway = true;
};

Range rangeOf(const json& j, Range def) {
  if (j.is_number()) { const float v = j.get<float>(); return {v, v}; }
  if (j.is_array() && j.size() == 2 && j[0].is_number() && j[1].is_number()) return {j[0].get<float>(), j[1].get<float>()};
  return def;
}

// a preset by the old shape names (the plant kinds the study gave), then the block's own "plant" over it
PlantSpec presetOf(const std::string& shape) {
  PlantSpec s;
  if (shape == "grass") { s.plan = "tuft"; s.leaf = "blade"; s.count = {7, 11}; s.height = {0.28f, 0.6f}; }
  else if (shape == "scrub") { s.plan = "bush"; s.leaf = "lump"; s.count = {5, 8}; s.height = {0.3f, 0.55f}; }
  else if (shape == "spines") { s.plan = "column"; s.head = "crown"; s.sway = false; }
  else if (shape == "frond") { s.plan = "rosette"; s.leaf = "frond"; s.count = {5, 8}; s.height = {0.7f, 1.05f}; s.heads = {0, 0}; }
  else if (shape == "flower") { s.plan = "rosette"; s.leaf = "blade"; s.count = {4, 4}; s.height = {0.3f, 0.55f}; s.head = "flower"; s.heads = {1, 3}; }
  else if (shape == "fungus") { s.plan = "stalk"; s.head = "cap"; s.sway = false; }
  else if (shape == "tendril") { s.plan = "curls"; s.head = "glow"; s.count = {3, 5}; s.height = {1.0f, 1.6f}; s.curl = {2.4f, 3.4f}; s.width = {0.7f, 0.7f}; }
  else if (shape == "sponge") { s.plan = "mound"; s.sway = false; }
  else if (shape == "glowcurve") { s.plan = "curls"; s.head = "glow"; s.count = {3, 6}; s.height = {0.6f, 1.2f}; s.curl = {1.1f, 1.6f}; s.width = {1.2f, 1.2f}; }
  else if (shape == "pod") { s.plan = "rosette"; s.leaf = "broad"; s.count = {4, 4}; s.height = {0.22f, 0.22f}; s.head = "pod"; s.heads = {1, 1}; }
  else s.plan.clear();
  return s;
}

std::mutex g_specMx;
std::unordered_map<BlockId, std::unique_ptr<PlantSpec>> g_spec;
const PlantSpec* specOf(const MeshCtx& c, const BlockDef& b, const std::string& shape) {
  const BlockId id = c.R.blockId(b.key);
  std::lock_guard<std::mutex> lk(g_specMx);
  auto it = g_spec.find(id);
  if (it != g_spec.end()) return it->second.get();
  auto s = std::make_unique<PlantSpec>(presetOf(shape));
  if (b.props.contains("plant") && b.props["plant"].is_object()) {
    const json& j = b.props["plant"];
    s->plan = j.value("plan", s->plan); s->leaf = j.value("leaf", s->leaf); s->head = j.value("head", s->head);
    s->count = rangeOf(j.value("count", json()), s->count); s->height = rangeOf(j.value("height", json()), s->height);
    s->spread = rangeOf(j.value("spread", json()), s->spread); s->curl = rangeOf(j.value("curl", json()), s->curl);
    s->heads = rangeOf(j.value("heads", json()), s->heads); s->scale = rangeOf(j.value("scale", json()), s->scale);
    s->width = rangeOf(j.value("width", json()), s->width); s->sway = j.value("sway", s->sway);
  }
  if (s->plan.empty()) s.reset();
  const PlantSpec* out = s.get();
  g_spec.emplace(id, std::move(s));
  return out;
}

// a plant whose block names its part tree (blocks.json "plantTree": data/parts/plant.json): its plan the tree's rig, its
// leaf and head the slots' picks and its numbers the tree's ranges, picked for this plant from its place's seed
std::mutex g_treeMx;
std::unordered_map<BlockId, const PartTree*> g_tree;
const PartTree* treeOf(const MeshCtx& c, const BlockDef& b) {
  if (!b.props.contains("plantTree")) return nullptr;
  const BlockId id = c.R.blockId(b.key);
  std::lock_guard<std::mutex> lk(g_treeMx);
  auto it = g_tree.find(id);
  if (it != g_tree.end()) return it->second;
  const PartTree* t = partTree(b.str("plantTree"));
  g_tree.emplace(id, t);
  return t;
}
PlantSpec specFromPick(const PartTree& T, u64 seed) {
  const PartPick pk = pickParts(T, seed);
  PlantSpec s;
  s.plan = T.rig;
  const PartChoice* lf = pk.bySlot("leaf"); s.leaf = lf ? lf->id : "none";
  const PartChoice* hd = pk.bySlot("head"); s.head = hd ? hd->id : "none";
  auto V = [&](const char* k, Range def) { auto it = pk.values.find(k); return it == pk.values.end() ? def : Range{it->second, it->second}; };
  s.count = V("count", s.count); s.height = V("height", s.height); s.spread = V("spread", s.spread); s.curl = V("curl", s.curl);
  s.heads = V("heads", s.heads); s.scale = V("scale", s.scale); s.width = V("width", s.width);
  s.sway = T.extra.value("sway", true);
  return s;
}

// a stacked plant's place (as the decor's: meta, else the blocks over and under it)
void stackPlace(const MeshCtx& c, BlockId id, int x, int y, int z, int& below, int& total) {
  const u8 m = c.metaAt(x, y, z);
  if (m) { below = m & 15; total = (m >> 4) + 1; if (below >= total) below = total - 1; return; }
  stackOf(c, id, x, y, z, below, total);
}

// a stalk bending as it goes: segs segments from foot along dir, turning by `curlA` (radians over its length) about axis
// `ax`; r0 at its foot to r1 at its tip; returns the tip (and the way it points there)
vec3 curl(Plant& P, vec3 foot, vec3 dir, vec3 ax, float len, float curlA, float r0, float r1, int segs, int sides, vec2 uv, vec2 uv2, bool sway, vec3* tipDir = nullptr) {
  vec3 p = foot, d = glm::normalize(dir);
  for (int s = 0; s < segs; s++) {
    const float t0 = (float)s / segs, t1 = (float)(s + 1) / segs, a = curlA / segs, L = len / segs;
    prism(P, p, d, r0 + (r1 - r0) * t0, L, 0, sides, uv, uv2, uv2, sway, r0 + (r1 - r0) * t1);
    p += d * L;
    d = glm::normalize(d * std::cos(a) + glm::cross(ax, d) * std::sin(a) + ax * glm::dot(ax, d) * (1 - std::cos(a)));
  }
  if (tipDir) *tipDir = d;
  return p;
}

} // namespace

// ---- the parts (okit: the home world's small plants are built from them too, render/mesh_home_flora.cpp) ----
// a leaf of its kind from foot along dir (len long, w wide)
void okit::leafPart(Plant& P, const Palette& pal, const std::string& kind, vec3 foot, vec3 dir, float len, float w, PlaceRand R, int salt, bool sway) {
  if (kind == "none") return;
  if (kind == "frond") {   // a stem up and out, curling over, leaflets down both sides
    vec3 p = foot, dd = dir;
    const vec3 out = glm::normalize(vec3(dir.x, 0, dir.z) + vec3(1e-5f));
    for (int s = 0; s < 4; s++) {
      const vec3 q = p + dd * (len / 4);
      prism(P, p, dd, 0.02f * w, len / 4, 0, 3, pal.at(0.2f), pal.at(0.3f), pal.at(0.3f), sway, 0.015f * w);
      const vec3 side = glm::normalize(glm::cross(dd, vec3(0, 1, 0)) + vec3(1e-5f));
      for (int sd : {-1, 1}) leafBlade(P, (p + q) * 0.5f, glm::normalize(side * (float)sd + dd * 0.5f - vec3(0, 0.25f, 0)), (0.2f - 0.03f * s) * len, 0.05f * w, -0.03f, pal.at(0.4f + 0.1f * s), pal.at(0.6f + 0.08f * s), sway);
      p = q; dd = glm::normalize(dd + out * 0.35f - vec3(0, 0.38f, 0));
    }
    return;
  }
  if (kind == "lump") {
    if (P.textured) {   // (the home world's: a little clump of leaves from its own picture, not a ball of one colour)
      const vec3 c0 = foot + dir * len;
      const float r = (0.08f + 0.05f * R(salt)) * w;
      for (int j = 0; j < 4; j++) {
        const float a = R(salt + j + 3) * TAU_F;
        leafBlade(P, c0 - dir * (r * 0.4f), glm::normalize(dir * 0.6f + vec3(std::cos(a), 0.3f * R(salt + j + 9), std::sin(a))), r * 2.4f, r * 0.85f, 0.01f, pal.at(0.45f), pal.at(0.8f), sway);
      }
      return;
    }
    lumpBall(P, foot + dir * len, vec3(0.08f + 0.05f * R(salt)) * w, 2, 5, pal.at(0.45f), pal.at(0.65f), pal.at(0.85f), sway); return;
  }
  if (kind == "broad") { leafBlade(P, foot, dir, len, 0.08f * w, 0.04f, pal.at(0.25f + 0.1f * R(salt)), pal.at(0.4f + 0.1f * R(salt + 1)), sway); return; }
  // a blade: narrow, the lighter colour toward its tip, some bent over
  leafBlade(P, foot, dir, len, (0.03f + 0.015f * R(salt)) * w, -0.06f * R(salt + 1), pal.at(0.3f + 0.3f * R(salt + 2)), pal.at(0.6f + 0.35f * R(salt + 3)), sway);
}
// a head of its kind at `at` (s: its size), on a stalk pointing along `up`
void okit::headPart(Plant& P, const Palette& pal, const std::string& kind, vec3 at, vec3 up, float s, PlaceRand R, int salt, bool sway) {
  if (kind == "none" || kind.empty()) return;
  if (kind == "flower") {
    for (int i = 0; i < 5; i++) { const float pa = R(salt) * TAU_F + TAU_F * i / 5; leafBlade(P, at, glm::normalize(vec3(std::cos(pa), 0.35f, std::sin(pa)) + up * 0.2f), (0.1f + 0.03f * R(salt + 1)) * s, 0.045f * s, 0.02f * s, pal.vivid, pal.at(0.9f), sway); }
    lumpBall(P, at + vec3(0, 0.015f, 0), vec3(0.035f * s), 2, 5, pal.at(0.95f), pal.at(0.97f), pal.at(1.f), sway);
  } else if (kind == "bulb" || kind == "glow") {
    const bool g = kind == "glow";
    lumpBall(P, at, vec3(0.09f, 0.11f, 0.09f) * s * (g ? 1.f : 1.4f), 3, 6, pal.vivid, g ? pal.at(0.95f) : pal.vivid, pal.at(g ? 1.f : 0.85f), sway);
  } else if (kind == "pod") {
    lumpBall(P, at + up * (0.28f * s), vec3(0.22f, 0.3f, 0.22f) * s, 4, 8, pal.at(0.5f), pal.vivid, pal.at(0.85f), false, R(salt) * TAU_F);
  } else if (kind == "puff") {
    lumpBall(P, at, vec3(0.055f) * s, 3, 5, pal.at(0.85f), pal.at(0.95f), pal.at(1.f), sway);
  } else if (kind == "cap") {   // a broad cap: its rim turned down, gills under it, its crown pale
    const float Rc = 0.55f * s;
    const int N = 10; const float tw = R(salt) * TAU_F;
    for (int i = 0; i < N; i++) {
      const float a0 = TAU_F * i / N + tw, a1 = TAU_F * (i + 1) / N + tw;
      auto rg = [&](float a, float rr, float yy) { return at + vec3(std::cos(a) * rr, yy * s, std::sin(a) * rr); };
      const vec3 rim[4] = {rg(a0, Rc, -0.12f), rg(a1, Rc, -0.12f), rg(a1, Rc * 0.92f, 0.08f), rg(a0, Rc * 0.92f, 0.08f)};
      const vec3 mid[4] = {rg(a0, Rc * 0.92f, 0.08f), rg(a1, Rc * 0.92f, 0.08f), rg(a1, Rc * 0.5f, 0.24f), rg(a0, Rc * 0.5f, 0.24f)};
      const vec3 crown[4] = {rg(a0, Rc * 0.5f, 0.24f), rg(a1, Rc * 0.5f, 0.24f), at + vec3(0, 0.3f * s, 0), at + vec3(0, 0.3f * s, 0)};
      const vec3 gill[4] = {rg(a1, Rc, -0.12f), rg(a0, Rc, -0.12f), at + vec3(0, -0.02f, 0), at + vec3(0, -0.02f, 0)};
      if (P.textured && P.win.x >= 0) {   // (the home world's: its cap seen from over it is its picture's cap, laid on)
        auto uv = [&](vec3 p) { return vec2(P.win.x + (P.win.z - P.win.x) * std::clamp(0.5f + (p.x - at.x) / (2 * Rc), 0.f, 1.f),
                                             P.win.y + (P.win.w - P.win.y) * std::clamp(0.5f + (p.z - at.z) / (2 * Rc), 0.f, 1.f)); };
        for (const vec3* f : {rim, mid, crown, gill}) { const vec2 u[4] = {uv(f[0]), uv(f[1]), uv(f[2]), uv(f[3])}; P.faceUV(f, u, false); }
        continue;
      }
      P.face(rim, pal.at(0.7f), false);
      P.face(mid, (i & 1) ? pal.vivid : pal.at(0.82f), false);
      P.face(crown, pal.at(0.9f), false);
      P.face(gill, pal.at(0.15f), false);
    }
  } else if (kind == "crown") {   // a domed top (radius s) with a bloom
    lumpBall(P, at, vec3(s, 0.08f, s), 2, 8, pal.at(0.45f), pal.at(0.45f), pal.at(0.6f), false);
    for (int k = 0; k < 5; k++) { const float a = R(salt) * TAU_F + TAU_F * k / 5; leafBlade(P, at + vec3(0, 0.06f, 0), glm::normalize(vec3(std::cos(a), 0.8f, std::sin(a))), 0.14f, 0.05f, 0.04f, pal.vivid, pal.at(0.97f), sway); }
  }
}


bool floraShapeKnown(const std::string& s) {
  static const char* K[] = {"grass", "scrub", "spines", "frond", "flower", "fungus", "tendril", "sponge", "glowcurve", "pod", "kit"};
  for (const char* k : K) if (s == k) return true;
  return false;
}

bool emitFloraShape(MeshCtx& c, std::vector<ChunkVertex>& d, const BlockDef& b, const std::string& shape, int x, int y, int z) {
  if (!floraShapeKnown(shape)) return false;
  const int wx = c.wx0 + x, wy = c.wy0 + y, wz = c.wz0 + z;
  const PlantSpec* sp = specOf(c, b, shape);
  PlantSpec picked;
  if (const PartTree* T = treeOf(c, b)) { picked = specFromPick(*T, seeds::at(0, wx, wy, wz, (u32)Purpose::Flora)); sp = &picked; }
  if (!sp) return false;
  const PlantSpec& S = *sp;
  const int tile = b.faces[0];
  const Palette& pal = cachedPalette(c, tile);
  Plant P{c, d, tile, Lit{(float)c.skyAt(x, y, z), (float)c.blAt(x, y, z)}, (float)y};
  const PlaceRand R{hash32(wx, wy, wz, 0xF10A)};
  const vec3 o(x + 0.5f, (float)y, z + 0.5f);
  const float turn = R(0) * TAU_F, sc = S.scale.at(R(90)), W = S.width.at(R(91));
  const bool sw = S.sway;
  const int n = (int)std::lround(S.count.at(R(1)));
  const float H = S.height.at(R(92)) * sc;
  P.swayH = std::max(0.4f, H);

  if (S.plan == "tuft") {   // leaves from one foot, fanning out; a head on a few of their tips
    const int nh = (int)std::lround(S.heads.at(R(93)));
    for (int k = 0; k < n; k++) {
      const float a = turn + TAU_F * k / n + R(k + 2) * 0.8f, rr = 0.04f + 0.28f * R(k + 3) * sc;
      const vec3 foot = o + vec3(std::cos(a) * rr, -0.02f, std::sin(a) * rr);
      const float out = S.spread.at(R(k + 4));
      const vec3 dir = glm::normalize(vec3(std::cos(a) * out, 1.f, std::sin(a) * out));
      const float len = H * (0.5f + 0.5f * R(k + 5));
      leafPart(P, pal, S.leaf, foot, dir, len, W * sc, R, 10 + k * 7, sw);
      if (k < nh) headPart(P, pal, S.head, foot + dir * len + vec3(0, 0.04f, 0), dir, sc, R, 200 + k * 5, sw);
    }
    return true;
  }
  if (S.plan == "bush") {   // forked twigs fanning from the foot, a leaf (or a head) at each end
    const vec2 twig = pal.at(0.15f), twig2 = pal.at(0.25f);
    for (int k = 0; k < n; k++) {
      const float a = turn + TAU_F * k / n + R(k + 2) * 0.6f, out = S.spread.at(R(k + 3));
      const vec3 dir = glm::normalize(vec3(std::cos(a) * out, 1.f, std::sin(a) * out));
      const float L = H * (0.55f + 0.45f * R(k + 4));
      const vec3 m = o + dir * L;
      prism(P, o + vec3(0, -0.02f, 0), dir, 0.03f * sc, L, 0, 4, twig, twig2, twig2, sw, 0.02f * sc);
      for (int f = 0; f < 2; f++) {
        const float b2 = a + (f ? 0.6f : -0.6f);
        const vec3 d2 = glm::normalize(dir + vec3(std::cos(b2) * 0.6f, 0.2f, std::sin(b2) * 0.6f));
        const float L2 = (0.18f + 0.15f * R(k * 3 + f + 20)) * sc;
        prism(P, m, d2, 0.02f * sc, L2, 0, 4, twig, twig2, twig2, sw, 0.012f * sc);
        if (S.head != "none" && f == 0 && k % 2 == 0) headPart(P, pal, S.head, m + d2 * L2, d2, sc * 0.8f, R, 300 + k, sw);
        else leafPart(P, pal, S.leaf, m, d2, L2, W * sc, R, 30 + k * 3 + f, sw);
      }
    }
    return true;
  }
  if (S.plan == "rosette") {   // a ring of leaves at the foot, stalks rising from it, each with its head
    for (int k = 0; k < n; k++) {
      const float a = turn + TAU_F * k / n + R(k + 2) * 0.4f;
      const bool tall = S.leaf == "frond";
      const vec3 dir = tall ? glm::normalize(vec3(std::cos(a), 0, std::sin(a)) * 0.5f + vec3(0, 1, 0)) : glm::normalize(vec3(std::cos(a), 0.3f, std::sin(a)));
      leafPart(P, pal, S.leaf, o + vec3(0, 0.02f, 0), dir, tall ? H * (0.7f + 0.3f * R(k + 3)) : (0.22f + 0.1f * R(k + 3)) * sc, W * sc, R, 10 + k * 5, sw);
    }
    const int nh = (int)std::lround(S.heads.at(R(93)));
    for (int k = 0; k < nh; k++) {
      const float a = turn + TAU_F * k / std::max(1, nh) + R(k + 40), rr = k == 0 ? 0.02f : 0.18f;
      const vec3 foot = o + vec3(std::cos(a) * rr, 0, std::sin(a) * rr);
      const float h = S.head == "pod" ? H : H * (0.6f + 0.4f * R(k + 41));
      const vec3 top = foot + vec3(std::cos(a) * 0.05f, h, std::sin(a) * 0.05f);
      prism(P, foot, glm::normalize(top - foot), (S.head == "pod" ? 0.05f : 0.018f) * sc, glm::length(top - foot), 0, S.head == "pod" ? 5 : 3, pal.at(0.22f), pal.at(0.3f), pal.at(0.3f), sw && S.head != "pod", (S.head == "pod" ? 0.05f : 0.014f) * sc);
      headPart(P, pal, S.head, top, vec3(0, 1, 0), sc, R, 100 + k * 9, sw);
    }
    return true;
  }
  if (S.plan == "column") {   // a ribbed stem stacked a few high: alternate ribs and grooves, spines on the ribs, arms on the tall ones
    int below = 0, total = 1;
    stackPlace(c, c.R.blockId(b.key), x, y, z, below, total);
    const PlaceRand Q{hash32(wx, wy - below, wz, 0x5B1F)};
    const int N = 10;
    const float r = (0.3f - 0.03f * below) * sc, rTop = (below == total - 1 ? 0.18f : 0.3f - 0.03f * (below + 1)) * sc;
    const vec2 rib = pal.at(0.45f), groove = pal.at(0.25f), spine = pal.at(0.92f);
    for (int i = 0; i < N; i++) {
      const float a0 = Q(1) * TAU_F + TAU_F * i / N, a1 = Q(1) * TAU_F + TAU_F * (i + 1) / N;
      const float k0 = (i & 1) ? 0.8f : 1.f, k1 = ((i + 1) & 1) ? 0.8f : 1.f;
      const float yb = below == 0 ? -0.05f : 0.f;
      const vec3 p[4] = {o + vec3(std::cos(a0) * r * k0, yb, std::sin(a0) * r * k0), o + vec3(std::cos(a1) * r * k1, yb, std::sin(a1) * r * k1),
                         o + vec3(std::cos(a1) * rTop * k1, 1.f, std::sin(a1) * rTop * k1), o + vec3(std::cos(a0) * rTop * k0, 1.f, std::sin(a0) * rTop * k0)};
      P.face(p, (i & 1) ? groove : rib, false);
      if (!(i & 1)) for (int s = 0; s < 2; s++) {
        const float yy = 0.3f + 0.45f * s, rr = r + (rTop - r) * yy;
        const vec3 at = o + vec3(std::cos(a0) * rr, yy, std::sin(a0) * rr), out(std::cos(a0), 0.25f, std::sin(a0));
        P.tri(at, at + vec3(0, 0.03f, 0), at + out * 0.12f, spine, false);
      }
    }
    if (below == total - 1) headPart(P, pal, S.head, o + vec3(0, 1.f, 0), vec3(0, 1, 0), rTop, Q, 2, sw);
    if (total >= 3 && below == 1) {
      const float a = Q(3) * TAU_F;
      const vec3 f = o + vec3(std::cos(a) * r * 0.8f, 0.4f, std::sin(a) * r * 0.8f);
      const vec3 e = f + vec3(std::cos(a) * 0.35f, 0.05f, std::sin(a) * 0.35f) * sc;
      prism(P, f, glm::normalize(e - f), 0.12f * sc, glm::length(e - f), 0, 8, rib, groove, rib, false, 0.12f * sc);
      prism(P, e, vec3(0, 1, 0), 0.12f * sc, 0.45f * sc, 0.08f * sc, 8, rib, groove, rib, false, 0.1f * sc);
    }
    return true;
  }
  if (S.plan == "stalk") {   // a stem stacked a few high, swollen at its foot, leaning a little; its head at its top
    int below = 0, total = 1;
    stackPlace(c, c.R.blockId(b.key), x, y, z, below, total);
    const PlaceRand Q{hash32(wx, wy - below, wz, 0xF06E)};
    const float lean = 0.05f, la = Q(1) * TAU_F;
    auto at = [&](float yy) { return vec3(std::cos(la) * lean * yy, 0, std::sin(la) * lean * yy); };
    const float r0 = (below == 0 ? 0.24f : 0.14f) * sc, r1 = 0.13f * sc;
    const vec3 f0 = o + at((float)below) + vec3(0, below == 0 ? -0.05f : 0.f, 0), f1 = o + at((float)below + 1) + vec3(0, 1, 0);
    prism(P, f0, glm::normalize(f1 - f0), r0, glm::length(f1 - f0), 0, 7, pal.at(0.6f), pal.at(0.5f), pal.at(0.6f), false, r1);
    if (below == total - 1) headPart(P, pal, S.head, f1, vec3(0, 1, 0), sc * (1.f + 0.25f * total * 0.25f + 0.3f * Q(2)), Q, 4, false);
    return true;
  }
  if (S.plan == "curls") {   // stalks bowing out and curling over from one foot, a head at each tip
    for (int k = 0; k < n; k++) {
      const float a = turn + TAU_F * k / n + R(k + 2) * 0.5f;
      const vec3 out(std::cos(a), 0, std::sin(a));
      const vec3 ax = glm::normalize(glm::cross(vec3(0, 1, 0), out));
      const float L = H * (0.6f + 0.4f * R(k + 3));
      vec3 td;
      const vec3 tip = curl(P, o + out * 0.06f + vec3(0, -0.03f, 0), glm::normalize(vec3(0, 1, 0) + out * 0.15f), ax, L, S.curl.at(R(k + 4)), 0.06f * W * sc, 0.02f * W * sc, 6, 5, pal.at(0.3f), pal.at(0.5f), sw, &td);
      headPart(P, pal, S.head, tip, td, sc * W * 0.8f, R, 400 + k * 3, sw);
    }
    return true;
  }
  if (S.plan == "mound") {   // a squat lumpy growth pocked with dark pores
    const float s = (0.38f + 0.1f * R(1)) * sc;
    lumpBall(P, o + vec3(0, s * 0.7f, 0), vec3(s, s * 0.75f, s), 4, 8, pal.at(0.35f), pal.at(0.6f), pal.at(0.8f), false, turn);
    for (int k = 0; k < 7; k++) {
      const float a = turn + k * 0.9f + R(k + 2), e = 0.2f + 0.9f * R(k + 3);
      const vec3 nrm = glm::normalize(vec3(std::cos(a) * std::cos(e), std::sin(e), std::sin(a) * std::cos(e)));
      lumpBall(P, o + vec3(0, s * 0.7f, 0) + nrm * vec3(s, s * 0.75f, s) * 1.01f, vec3(0.06f), 2, 5, pal.at(0.02f), pal.at(0.04f), pal.at(0.06f), false);
    }
    headPart(P, pal, S.head, o + vec3(0, s * 1.4f, 0), vec3(0, 1, 0), sc, R, 500, sw);
    return true;
  }
  return false;
}

} // namespace dq
