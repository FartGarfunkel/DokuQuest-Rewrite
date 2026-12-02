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
  std::string plan = "tuft", leaf = "blade", head = "none", crown = "round";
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
  else if (shape == "tree") { s.plan = "tree"; }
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
    s->width = rangeOf(j.value("width", json()), s->width); s->sway = j.value("sway", s->sway); s->crown = j.value("crown", s->crown);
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
  s.crown = T.extra.value("crown", s.crown);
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

namespace {   // (the far worlds' trees: file-local, as on the main line)
// ---- the far worlds' trees (tools/port/far_life.py): a trunk stacked a few blocks high, its bark the block's side picture
// wrapped round it; at its top its branches, each ending in twigs that hold the leaves; the leaves are clumps of cards each
// cut from the block's leaf picture (its top), never floating: every clump sits on a twig's end, every twig on a branch,
// every branch on the trunk. A clump is shaded as one rounded mass (lighter up and out, darker in and under). Crowns:
// round (a broadleaf), tiers (a conifer's whorls, drooping), umbrella (long branches out to a flat top) ----
struct TexPainter {
  MeshCtx& c; std::vector<ChunkVertex>& d; int tile; Lit L; float y0, swayH; u8 mat;
  void quad(const vec3 p[4], const vec2 uv[4], const float sh[4], bool sway, bool both) {
    MV v[4];
    for (int k = 0; k < 4; k++) {
      const float up = std::clamp((p[k].y - y0) / swayH, 0.f, 1.f);
      v[3 - k] = {p[k], uv[k], L.sk, L.bl, sh[k], sway && up > 0.05f ? (u8)(16 + std::lround(15 * up)) : (u8)0};
    }
    if (both) c.quad2(d, v, tile, NORMAL_NONE, mat); else c.quad(d, v, tile, NORMAL_NONE, mat);
  }
};
// bark round a tapering limb from a to b (radius ra to rb), the picture wrapped once round it, along its length
void barkLimb(TexPainter& T, vec3 a, vec3 b, float ra, float rb, int sides, float v0, float v1, bool sway) {
  const vec3 A = glm::normalize(b - a + vec3(1e-6f));
  vec3 U, W; frame(A, U, W);
  for (int i = 0; i < sides; i++) {
    const float a0 = TAU_F * i / sides, a1 = TAU_F * (i + 1) / sides;
    const vec3 d0 = U * std::cos(a0) + W * std::sin(a0), d1 = U * std::cos(a1) + W * std::sin(a1);
    const vec3 q[4] = {a + d0 * ra, a + d1 * ra, b + d1 * rb, b + d0 * rb};
    const float u0 = (float)i / sides, u1 = (float)(i + 1) / sides;
    const vec2 uv[4] = {{u0, v1}, {u1, v1}, {u1, v0}, {u0, v0}};
    const vec3 n0 = glm::normalize(d0 + d1);
    const float sh = shadeOf(n0);
    const float S[4] = {sh, sh, sh, sh};
    T.quad(q, uv, S, sway, false);
  }
}
// a clump of leaf cards round `at` (radius r; squash: its height against its width; droop: hanging down), each card a
// window of the leaf picture
void leafClump(TexPainter& T, vec3 at, float r, float squash, float droop, PlaceRand R, int salt, int cards) {
  for (int k = 0; k < cards; k++) {
    const float az = R(salt + k * 5) * TAU_F, el = (R(salt + k * 5 + 1) * 1.6f - 0.5f) * (1 - droop);
    vec3 n(std::cos(az) * std::cos(el), std::sin(el) - droop * 0.6f, std::sin(az) * std::cos(el));
    n = glm::normalize(n + vec3(0, 0.15f, 0));
    const vec3 ctr = at + vec3(n.x * r * 0.45f, n.y * r * 0.45f * squash, n.z * r * 0.45f);
    vec3 U = glm::normalize(glm::cross(n, vec3(0, 1, 0)) + vec3(1e-4f)), V = glm::normalize(glm::cross(U, n));
    const float tw = (R(salt + k * 5 + 2) - 0.5f) * 1.2f;
    const vec3 U2 = U * std::cos(tw) + V * std::sin(tw), V2 = V * std::cos(tw) - U * std::sin(tw);
    const float half = r * (0.55f + 0.25f * R(salt + k * 5 + 3));
    const vec3 q[4] = {ctr - U2 * half - V2 * half * squash, ctr + U2 * half - V2 * half * squash, ctr + U2 * half + V2 * half * squash, ctr - U2 * half + V2 * half * squash};
    // (a window of the picture: half of it, somewhere in it)
    const float wu = 0.5f + 0.5f * R(salt + k * 5 + 4), ou = R(salt + k * 7 + 9) * (1 - wu), ov = R(salt + k * 7 + 10) * (1 - wu);
    const vec2 uv[4] = {{ou, ov + wu}, {ou + wu, ov + wu}, {ou + wu, ov}, {ou, ov}};
    float S[4];
    for (int j = 0; j < 4; j++) {   // (the clump one rounded mass: lighter up and out, darker in and under)
      const vec3 rel = glm::normalize(q[j] - at + vec3(0, 1e-4f, 0));
      S[j] = std::clamp(0.62f + 0.3f * rel.y + 0.12f * glm::length(vec2(rel.x, rel.z)), 0.4f, 1.f);
    }
    T.quad(q, uv, S, true, true);
  }
}
bool emitTree(MeshCtx& c, std::vector<ChunkVertex>& d, const BlockDef& b, const PlantSpec& S, int x, int y, int z) {
  int below = 0, total = 1;
  stackPlace(c, c.R.blockId(b.key), x, y, z, below, total);
  const int wx = c.wx0 + x, wy = c.wy0 + y, wz = c.wz0 + z;
  const PlaceRand Q{hash32(wx, wy - below, wz, 0x7EE5)};
  const vec3 o(x + 0.5f, (float)y, z + 0.5f);
  const int bark = b.faces[0], leaves = b.faces[2] >= 0 ? b.faces[2] : b.faces[0];
  const Lit L{(float)c.skyAt(x, y, z), (float)c.blAt(x, y, z)};
  const float H = (float)total;
  TexPainter T{c, d, bark, L, (float)(y - below), std::max(2.f, H + 2.f), Mat::NoRelief};
  TexPainter F{c, c.out.cutout, leaves, Lit{std::max(L.sk, (float)c.skyAt(x, y + 1, z)), L.bl}, (float)(y - below), std::max(2.f, H + 2.f), (u8)(Mat::NoRelief | Mat::Cutout)};
  // the trunk: leaning a little, tapering, flared at its foot
  const float la = Q(1) * TAU_F, lean = 0.06f + 0.05f * Q(2);
  auto axis = [&](float h) { const float k = h / H; return vec3(std::cos(la) * lean * h * k, h - below, std::sin(la) * lean * h * k); };   // (in this piece's space: y from its foot)
  const float r0 = 0.24f + 0.05f * Q(3) + 0.02f * H, rTop = 0.11f + 0.02f * H;
  auto rad = [&](float h) { return r0 + (rTop - r0) * (h / H); };
  const float h0 = (float)below, h1 = (float)below + 1;
  barkLimb(T, o + axis(h0) - vec3(0, below == 0 ? 0.08f : 0.f, 0), o + axis(h1), rad(h0), rad(h1), 7, 1 - h0 / H, 1 - h1 / H, false);
  if (below == 0) for (int k = 0; k < 4; k++) {   // (roots spreading into the ground)
    const float a = la + TAU_F * k / 4 + Q(10 + k) * 0.6f;
    const vec3 f = o + vec3(std::cos(a), 0, std::sin(a)) * (r0 * 0.7f) + vec3(0, 0.22f, 0);
    barkLimb(T, f, f + vec3(std::cos(a) * 0.38f, -0.3f, std::sin(a) * 0.38f), r0 * 0.38f, 0.03f, 5, 0.75f, 1.f, false);
  }
  if (below != total - 1) return true;
  // ---- the crown, from the top piece ----
  const vec3 top = o + axis(H);
  const int nb = S.crown == "tiers" ? 0 : 4 + (int)(Q(20) * 3);
  const float sc = S.scale.at(Q(21)) * (0.8f + 0.12f * H);
  auto twigsAndClump = [&](vec3 tip, vec3 dir, float r, float squash, float droop, int salt) {
    // (two or three twigs off the branch's end, a clump on each, and one on the end itself)
    const int nt = 2 + (int)(Q(salt) * 2);
    for (int t = 0; t < nt; t++) {
      const float ta = Q(salt + 1 + t) * TAU_F;
      vec3 td = glm::normalize(dir * 0.6f + vec3(std::cos(ta), 0.5f - droop, std::sin(ta)) * 0.7f);
      const float tl = r * (0.55f + 0.3f * Q(salt + 4 + t));
      const vec3 te = tip + td * tl;
      barkLimb(T, tip, te, 0.035f * sc, 0.018f * sc, 4, 0.3f, 0.6f, true);
      leafClump(F, te, r * (0.75f + 0.2f * Q(salt + 8 + t)), squash, droop, Q, salt * 13 + t * 31, 7);
    }
    leafClump(F, tip + dir * (r * 0.25f), r, squash, droop, Q, salt * 17 + 3, 8);
  };
  if (S.crown == "tiers") {   // whorls of drooping branches, shorter toward the top, a spike above
    const int tiers = 3 + (int)(Q(30) * 2);
    for (int t = 0; t < tiers; t++) {
      const float k = (t + 0.5f) / tiers, hy = -0.9f * (1 - k) * std::min(H, 3.f) + 0.25f;
      const vec3 base = top + vec3(0, hy, 0);
      const float len = (1.6f - 1.1f * k) * sc;
      const int arms = 4 + (t & 1);
      for (int a = 0; a < arms; a++) {
        const float ang = la + TAU_F * a / arms + t * 0.7f + Q(40 + t * 7 + a) * 0.4f;
        const vec3 dir = glm::normalize(vec3(std::cos(ang), -0.18f, std::sin(ang)));
        const vec3 tip = base + dir * len;
        barkLimb(T, base, tip, 0.06f * sc * (1.2f - k), 0.025f * sc, 5, 0.2f, 0.5f, true);
        leafClump(F, base + dir * (len * 0.55f), (0.42f + 0.25f * (1 - k)) * sc, 0.6f, 0.5f, Q, 300 + t * 31 + a * 7, 6);
        leafClump(F, tip, (0.36f + 0.2f * (1 - k)) * sc, 0.6f, 0.6f, Q, 500 + t * 31 + a * 7, 6);
      }
    }
    barkLimb(T, top, top + vec3(0, 0.8f * sc, 0), rTop, 0.02f, 5, 0.0f, 0.3f, true);
    leafClump(F, top + vec3(0, 0.55f * sc, 0), 0.32f * sc, 1.2f, 0.2f, Q, 911, 6);
    return true;
  }
  const bool umb = S.crown == "umbrella";
  for (int k = 0; k < nb; k++) {
    const float ang = la + TAU_F * k / nb + Q(50 + k) * 0.7f;
    const float out = umb ? 0.95f : 0.55f + 0.25f * Q(60 + k), upk = umb ? 0.55f : 0.75f + 0.35f * Q(70 + k);
    const vec3 dir = glm::normalize(vec3(std::cos(ang) * out, upk, std::sin(ang) * out));
    const float len = (umb ? 1.7f + 0.5f * Q(80 + k) : 1.05f + 0.45f * Q(80 + k)) * sc;
    const vec3 from = top - vec3(0, umb ? 0.1f : 0.35f + 0.3f * Q(90 + k), 0);
    // (a branch bending as it goes: two limbs, the second turned toward the open)
    const vec3 mid = from + dir * (len * 0.55f);
    const vec3 dir2 = glm::normalize(dir + vec3(std::cos(ang) * 0.4f, umb ? -0.25f : 0.05f, std::sin(ang) * 0.4f));
    const vec3 tip = mid + dir2 * (len * 0.45f);
    barkLimb(T, from, mid, rTop * 0.75f, rTop * 0.5f, 5, 0.1f, 0.4f, true);
    barkLimb(T, mid, tip, rTop * 0.5f, rTop * 0.3f, 5, 0.4f, 0.7f, true);
    twigsAndClump(tip, dir2, (umb ? 0.62f : 0.72f) * sc, umb ? 0.5f : 0.95f, 0.f, 100 + k * 23);
  }
  // (the top itself: a leader with its own clumps)
  const vec3 lead = top + vec3(std::cos(la) * 0.1f, (umb ? 0.35f : 0.75f) * sc, std::sin(la) * 0.1f);
  barkLimb(T, top - vec3(0, 0.1f, 0), lead, rTop * 0.7f, rTop * 0.35f, 5, 0.1f, 0.4f, true);
  twigsAndClump(lead, vec3(0, 1, 0), (umb ? 0.7f : 0.8f) * sc, umb ? 0.5f : 1.f, 0.f, 700);
  return true;
}

} // namespace

bool floraShapeKnown(const std::string& s) {
  static const char* K[] = {"grass", "scrub", "spines", "frond", "flower", "fungus", "tendril", "sponge", "glowcurve", "pod", "kit", "tree"};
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
  if (S.plan == "tree") return emitTree(c, d, b, S, x, y, z);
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
