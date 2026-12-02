// render/mesh_decor.cpp — the other worlds' land decor as low-poly shapes (blocks.json "organicShape"; placed by
// gen/planet_gen.cpp from a card's "decor" list): faceted stones in the world's own rock, boulders, rock spires stacked a
// few blocks high, broken pillars of the old builders, crystal formations, vents, fossil rib cages and skulls, crashed
// hull plates and burnt snags. Each facet one colour of the block's own picture (render/mesh_organic_kit.h), the lit
// facets taken from the picture's light end and the shadowed ones from its dark end, so the rock reads in big flat planes
// like the low-poly creatures and trees. A stacked shape (spire, pillar, formation, snag) is one piece a cell: meta's low
// nibble is the piece's place from its foot, the high nibble the stack's height less one (set by the generator; a piece
// set down by hand has 0 and stands alone, or reads its stack from the blocks over and under it).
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
std::mutex g_palMx;
u64 g_palGen = ~0ull;
std::unordered_map<int, std::unique_ptr<Palette>> g_pal;
}

const Palette& okit::cachedPalette(const MeshCtx& c, int tile) {
  std::lock_guard<std::mutex> lk(g_palMx);
  const u64 gen = c.tiles ? c.tiles->gen : 0;
  if (gen != g_palGen) { g_palGen = gen; g_pal.clear(); }
  auto it = g_pal.find(tile);
  if (it != g_pal.end()) return *it->second;   // (never moved once made: the map holds pointers)
  auto p = std::make_unique<Palette>(paletteOf(c, tile));
  return *g_pal.emplace(tile, std::move(p)).first->second;
}

namespace {

// a facet's colour by the way it faces: lit tops from the picture's light end, sides from its middle, undersides dark;
// `j` jitters it a little so neighbouring facets differ as a painted rock's do
vec2 rockUv(const Palette& pal, vec3 n, float j, float lift = 0) {
  const float f = std::clamp(0.42f + 0.38f * n.y + 0.1f * (n.z - n.x) * 0.5f + (j - 0.5f) * 0.18f + lift, 0.03f, 0.97f);
  return pal.at(f);
}
vec3 facetNormal(const vec3 q[4]) { return glm::normalize(glm::cross(q[1] - q[0], q[3] - q[0]) + glm::cross(q[2] - q[1], q[0] - q[1]) + vec3(1e-6f)); }

// a faceted stone: `lat` rings from its sunk foot up to its crown, `lon` round, each corner pushed in or out a little by
// the place's numbers (rough: how much), squashed to its radii; its foot ring flat and a little under the ground
void stone(Plant& P, const Palette& pal, vec3 foot, vec3 r, int lat, int lon, float rough, PlaceRand R, int salt, float turn, float lift = 0) {
  std::vector<vec3> pts((size_t)(lat + 1) * lon);
  for (int i = 0; i <= lat; i++) for (int j = 0; j < lon; j++) {
    const float t = (float)i / lat;                       // 0 the foot ring, 1 the crown
    const float th = 1.5707963f * (0.08f + 0.92f * t);    // (from near the equator up to the pole: a stone rests on its widest)
    const float ph = TAU_F * j / lon + turn + (R(salt + i * 31 + j) - 0.5f) * (0.6f / lon) * TAU_F;
    float k = 1.f + (R(salt + 7 + i * 13 + j * 5) - 0.5f) * 2.f * rough;
    if (i == lat) k = 1.f;
    const float ring = std::cos(th) * k, up = std::sin(th);
    vec3 p = foot + vec3(std::cos(ph) * ring * r.x, (i == 0 ? -0.06f : up * r.y * (0.9f + 0.2f * R(salt + 3 + i))), std::sin(ph) * ring * r.z);
    if (i == lat) p = foot + vec3((R(salt + 91) - 0.5f) * r.x * 0.3f, r.y, (R(salt + 92) - 0.5f) * r.z * 0.3f);
    pts[(size_t)i * lon + j] = p;
  }
  for (int i = 0; i < lat; i++) for (int j = 0; j < lon; j++) {
    const int j1 = (j + 1) % lon;
    vec3 q[4] = {pts[(size_t)i * lon + j], pts[(size_t)i * lon + j1], pts[(size_t)(i + 1) * lon + j1], pts[(size_t)(i + 1) * lon + j]};
    if (i + 1 == lat) q[3] = q[2];   // (the crown: a fan of triangles)
    P.face(q, rockUv(pal, -facetNormal(q), R(salt + 200 + i * 17 + j), lift), false);
  }
}

// a ring of n corners about the axis at height y, radius r, its corners jittered by the place (the same ring is drawn the
// same by the piece under it and the piece over it: the jitter comes from the stack's foot and the ring's own height)
void ring(std::vector<vec3>& out, vec3 o, float y, float r, int n, float turn, float rough, u32 seed, int ringIx) {
  out.clear();
  PlaceRand R{seed ^ (u32)(ringIx * 0x45D9F3B)};
  for (int j = 0; j < n; j++) {
    const float a = turn + TAU_F * j / n + (R(j) - 0.5f) * 0.5f / n * TAU_F;
    const float k = 1.f + (R(j + 40) - 0.5f) * 2.f * rough;
    out.push_back(o + vec3(std::cos(a) * r * k, y, std::sin(a) * r * k));
  }
}
void band(Plant& P, const Palette& pal, const std::vector<vec3>& lo, const std::vector<vec3>& hi, PlaceRand R, int salt, float lift = 0) {
  const size_t n = lo.size();
  for (size_t j = 0; j < n; j++) {
    const size_t j1 = (j + 1) % n;
    const vec3 q[4] = {lo[j], lo[j1], hi[j1], hi[j]};
    P.face(q, rockUv(pal, -facetNormal(q), R(salt + (int)j), lift), false);
  }
}
void capOf(Plant& P, const Palette& pal, const std::vector<vec3>& rg, vec3 apex, PlaceRand R, int salt, float lift = 0) {
  for (size_t j = 0; j < rg.size(); j++) {
    const vec3 q[4] = {rg[j], rg[(j + 1) % rg.size()], apex, apex};
    P.face(q, rockUv(pal, -facetNormal(q), R(salt + (int)j), lift), false);
  }
}

// a stacked shape's place: meta (set by the generator) or the blocks over and under it
void stackPlace(const MeshCtx& c, BlockId id, int x, int y, int z, int& below, int& total) {
  const u8 m = c.metaAt(x, y, z);
  if (m) { below = m & 15; total = (m >> 4) + 1; if (below >= total) below = total - 1; return; }
  stackOf(c, id, x, y, z, below, total);
}

// a thin bone or strut from a to b, n sides, r0 wide at a and r1 at b
void rod(Plant& P, vec3 a, vec3 b, float r0, float r1, int n, vec2 uv, vec2 uv2) {
  const vec3 A = b - a; const float L = glm::length(A); if (L < 1e-4f) return;
  prism(P, a, A / L, r0, L, 0, n, uv, uv2, uv2, false, r1);
}

// a decor block's own numbers (blocks.json "rock": {scale, rough, flat, sides, count, satellites}), over its plan's: the same
// plan makes a world's chips, its knee-high rocks and its great boulders, each its own size, roughness and squash
struct RockSpec { float sLo = 1, sHi = 1, rough = -1, flat = 1, sat = -1; int sides = 0, nLo = 0, nHi = 0; };
std::mutex g_rockMx;
std::unordered_map<BlockId, RockSpec> g_rock;
RockSpec rockSpec(const MeshCtx& c, const BlockDef& b) {
  const BlockId id = c.R.blockId(b.key);
  std::lock_guard<std::mutex> lk(g_rockMx);
  auto it = g_rock.find(id);
  if (it != g_rock.end()) return it->second;
  RockSpec s;
  if (b.props.contains("rock") && b.props["rock"].is_object()) {
    const json& j = b.props["rock"];
    if (j.contains("scale")) { const json& v = j["scale"]; if (v.is_number()) s.sLo = s.sHi = v.get<float>(); else if (v.is_array() && v.size() == 2) { s.sLo = v[0].get<float>(); s.sHi = v[1].get<float>(); } }
    if (j.contains("count") && j["count"].is_array() && j["count"].size() == 2) { s.nLo = j["count"][0].get<int>(); s.nHi = j["count"][1].get<int>(); }
    s.rough = j.value("rough", s.rough); s.flat = j.value("flat", s.flat); s.sides = j.value("sides", s.sides); s.sat = j.value("satellites", s.sat);
  }
  g_rock.emplace(id, s);
  return s;
}
// a decor block that names its part tree (blocks.json "rockTree": data/parts/rock.json): its numbers picked for this
// piece from its place's seed (each rock its own size, roughness and facets within its tree's ranges)
std::mutex g_rtMx;
std::unordered_map<BlockId, const PartTree*> g_rt;
bool rockFromTree(const MeshCtx& c, const BlockDef& b, u64 seed, RockSpec& s) {
  if (!b.props.contains("rockTree")) return false;
  const BlockId id = c.R.blockId(b.key);
  const PartTree* T = nullptr;
  {
    std::lock_guard<std::mutex> lk(g_rtMx);
    auto it = g_rt.find(id);
    if (it != g_rt.end()) T = it->second;
    else { T = partTree(b.str("rockTree")); g_rt.emplace(id, T); }
  }
  if (!T) return false;
  const PartPick pk = pickParts(*T, seed);
  auto V = [&](const char* k, float def) { auto it = pk.values.find(k); return it == pk.values.end() ? def : it->second; };
  s.sLo = s.sHi = V("scale", 1); s.rough = V("rough", -1); s.flat = V("flat", 1); s.sat = V("satellites", -1); s.sides = (int)V("sides", 0);
  if (pk.values.count("count")) s.nLo = s.nHi = (int)V("count", 0);
  return true;
}

} // namespace

bool decorShapeKnown(const std::string& s) {
  static const char* K[] = {"rocks", "rock", "boulder", "spire", "pillar", "formation", "vent", "ribs", "skull", "wreck", "snag"};
  for (const char* k : K) if (s == k) return true;
  return false;
}

bool emitDecorShape(MeshCtx& c, std::vector<ChunkVertex>& d, const BlockDef& b, const std::string& shape, int x, int y, int z) {
  if (!decorShapeKnown(shape)) return false;
  const int tile = b.faces[0];
  const Palette& pal = cachedPalette(c, tile);
  Plant P{c, d, tile, Lit{(float)c.skyAt(x, y, z), (float)c.blAt(x, y, z)}, (float)y};
  const int wx = c.wx0 + x, wy = c.wy0 + y, wz = c.wz0 + z;   // (the world's place: the same shape whichever section draws it)
  const PlaceRand R{hash32(wx, wy, wz, 0xDEC0)};
  const vec3 o(x + 0.5f, (float)y, z + 0.5f);
  const float turn = R(0) * TAU_F;
  const BlockId id = c.R.blockId(b.key);
  RockSpec K;
  if (!rockFromTree(c, b, seeds::at(0, wx, wy, wz, (u32)Purpose::Decor), K)) K = rockSpec(c, b);
  const float scl = K.sLo + (K.sHi - K.sLo) * R(77), fl = K.flat;
  auto rough = [&](float def) { return K.rough >= 0 ? K.rough : def; };
  auto sides = [&](int def) { return K.sides > 0 ? K.sides : def; };

  if (shape == "rocks") {   // a scatter of small stones and chips
    const int n = K.nHi > 0 ? K.nLo + (int)(R(1) * (K.nHi - K.nLo + 1)) : 3 + (int)(R(1) * 4);
    for (int k = 0; k < n; k++) {
      const float a = turn + TAU_F * k / n + R(k + 2) * 1.2f, rr = 0.08f + 0.3f * R(k + 3);
      const float s = (k == 0 ? 0.16f + 0.08f * R(k + 4) : 0.06f + 0.09f * R(k + 4)) * scl;
      stone(P, pal, o + vec3(std::cos(a) * rr, 0, std::sin(a) * rr), vec3(s * (0.9f + 0.4f * R(k + 5)), s * (0.5f + 0.4f * R(k + 6)) * fl, s), 2, sides(5), rough(0.22f), R, 100 + k * 50, a);
    }
    return true;
  }
  if (shape == "rock") {   // a knee-high stone, a chip or two at its foot
    const float s = (0.34f + 0.12f * R(1)) * scl;
    stone(P, pal, o, vec3(s * (1.0f + 0.25f * R(2)), s * (0.75f + 0.35f * R(3)) * fl, s), 3, sides(7), rough(0.16f), R, 100, turn);
    for (int k = 0; k < 2; k++) {
      const float a = turn + 2.2f + k * 1.9f, rr = s + 0.08f;
      stone(P, pal, o + vec3(std::cos(a) * rr, 0, std::sin(a) * rr), vec3(0.08f, 0.06f, 0.07f), 2, 5, 0.2f, R, 300 + k * 40, a);
    }
    return true;
  }
  if (shape == "boulder") {   // a big boulder over its cell, a smaller one leaning on it
    const float s = (0.62f + 0.22f * R(1)) * scl;
    stone(P, pal, o, vec3(s * (1.0f + 0.3f * R(2)), s * (0.9f + 0.45f * R(3)) * fl, s * (0.85f + 0.2f * R(4))), 4, sides(8), rough(0.14f), R, 100, turn);
    if (R(5) < (K.sat >= 0 ? K.sat : 0.6f)) {
      const float a = turn + 1.3f + R(6), s2 = s * (0.38f + 0.15f * R(7));
      stone(P, pal, o + vec3(std::cos(a) * s * 0.95f, 0, std::sin(a) * s * 0.95f), vec3(s2 * 1.1f, s2 * 0.85f, s2), 3, 6, 0.18f, R, 400, a);
    }
    return true;
  }
  if (shape == "spire" || shape == "pillar" || shape == "snag") {   // stacked: a piece a cell
    int below = 0, total = 1;
    stackPlace(c, id, x, y, z, below, total);
    const vec3 foot(o.x, (float)(y - below), o.z);
    const u32 seed = hash32(wx, wy - below, wz, 0x5B1E);   // (the stack's own: every piece agrees)
    const PlaceRand S{seed};
    const float H = (float)total;
    if (shape == "spire") {   // a tapering crag of rock, leaning a little, ledged where it narrows
      const int n = sides(6 + (int)(S(1) * 2));
      const float r0 = (0.5f + 0.18f * S(2)) * scl, tw = S(3) * TAU_F, lean = 0.08f + 0.1f * S(4), la = S(5) * TAU_F;
      auto rAt = [&](float t) { return 0.05f + r0 * std::pow(1.f - t, 0.85f) * (1.f + 0.12f * std::sin(t * 9.f + S(6) * 6.f)); };
      auto at = [&](float yy) { const float t = yy / H; return foot + vec3(std::cos(la) * lean * t * H * 0.35f, 0, std::sin(la) * lean * t * H * 0.35f); };
      std::vector<vec3> lo, hi;
      const int steps = 2;   // (two bands a cell)
      for (int s = 0; s < steps; s++) {
        const float y0 = below + (float)s / steps, y1 = below + (float)(s + 1) / steps;
        const int ri0 = below * steps + s, ri1 = ri0 + 1;
        ring(lo, at(y0), y0 == 0 ? -0.08f : y0, rAt(y0 / H), n, tw + y0 * 0.4f, rough(0.12f), seed, ri0);
        if (y1 >= H - 0.01f) { capOf(P, pal, lo, at(H) + vec3(0, H + 0.15f, 0), S, 500 + ri0 * 11); break; }
        ring(hi, at(y1), y1, rAt(y1 / H), n, tw + y1 * 0.4f, rough(0.12f), seed, ri1);
        band(P, pal, lo, hi, S, 600 + ri0 * 13);
      }
      if (below == 0) {   // (rubble at its foot)
        for (int k = 0; k < 3; k++) { const float a = tw + k * 2.1f + S(30 + k); stone(P, pal, o + vec3(std::cos(a), 0, std::sin(a)) * (r0 + 0.1f), vec3(0.11f, 0.08f, 0.1f), 2, 5, 0.25f, S, 700 + k * 30, a); }
      }
      return true;
    }
    if (shape == "pillar") {   // a fluted column of the old builders, broken off: its plinth at the foot, a jagged top
      const int n = 10;
      const float r = 0.3f, tw = S(3) * 0.4f;
      std::vector<vec3> lo, hi;
      if (below == 0) {   // the plinth: a squat square block
        const float h = 0.22f, w = 0.44f;
        std::vector<vec3> a, bb;
        for (int k = 0; k < 4; k++) { const float an = tw + 0.785398f + k * 1.5707963f; a.push_back(o + vec3(std::cos(an) * w * 1.414f, -0.05f, std::sin(an) * w * 1.414f)); bb.push_back(o + vec3(std::cos(an) * w * 1.414f, h, std::sin(an) * w * 1.414f)); }
        band(P, pal, a, bb, S, 800, 0.05f);
        capOf(P, pal, bb, o + vec3(0, h, 0), S, 820, 0.1f);
      }
      const float y0 = below == 0 ? 0.22f : (float)below, y1 = (float)below + 1;
      auto flute = [&](std::vector<vec3>& rg, float yy) {
        rg.clear();
        for (int j = 0; j < n; j++) { const float a = tw + TAU_F * j / n, rr = (j & 1) ? r * 0.9f : r; rg.push_back(vec3(o.x + std::cos(a) * rr, (float)y + (yy - below), o.z + std::sin(a) * rr)); }
      };
      flute(lo, y0);
      const bool top = below == total - 1;
      flute(hi, top ? y1 - 0.25f : y1);
      if (top) for (size_t j = 0; j < hi.size(); j++) hi[j].y += 0.3f * S(40 + (int)j) * (j % 3 == 0 ? 1.f : 0.35f);   // (broken: jagged)
      band(P, pal, lo, hi, S, 900 + below * 20);
      if (top) capOf(P, pal, hi, o + vec3(0, (float)(y1 - below) - 0.12f + (float)below - (float)below, 0) + vec3(0, 0, 0), S, 950);
      return true;
    }
    // a burnt snag: a dead trunk, bare forks near its top
    {
      const int n = 6;
      const float r0 = 0.17f + 0.05f * S(2), lean = 0.06f + 0.06f * S(4), la = S(5) * TAU_F;
      auto at = [&](float yy) { return foot + vec3(std::cos(la) * lean * yy, 0, std::sin(la) * lean * yy); };
      auto rAt = [&](float t) { return r0 * (1.f - 0.7f * t); };
      std::vector<vec3> lo, hi;
      const float y0 = (float)below, y1 = (float)below + 1;
      ring(lo, at(y0), y0 == 0 ? -0.08f : y0, rAt(y0 / H), n, S(3) * TAU_F, 0.1f, seed, below);
      if (below == total - 1) { capOf(P, pal, lo, at(H) + vec3(0, H - 0.1f, 0), S, 500); }
      else { ring(hi, at(y1), y1, rAt(y1 / H), n, S(3) * TAU_F, 0.1f, seed, below + 1); band(P, pal, lo, hi, S, 600 + below * 13, -0.1f); }
      if (below >= total - 2 && total >= 2) {   // its forks: two or three bare limbs, each a fork of its own
        const int nb = 2 + (int)(S(10 + below) * 2);
        for (int k = 0; k < nb; k++) {
          const float a = S(20 + below * 5 + k) * TAU_F, yy = y0 + 0.3f + 0.5f * S(30 + below * 5 + k);
          const vec3 s0 = at(yy) + vec3(0, yy, 0);
          const vec3 dir = glm::normalize(vec3(std::cos(a), 0.9f + 0.5f * S(40 + k), std::sin(a)));
          const float L = 0.45f + 0.35f * S(50 + k);
          const vec3 e = s0 + dir * L;
          rod(P, s0, e, 0.06f, 0.03f, 5, pal.at(0.2f), pal.at(0.32f));
          const vec3 dir2 = glm::normalize(dir + vec3(std::cos(a + 1.4f) * 0.6f, 0.3f, std::sin(a + 1.4f) * 0.6f));
          rod(P, e, e + dir2 * L * 0.55f, 0.03f, 0.015f, 4, pal.at(0.25f), pal.at(0.35f));
        }
      }
      return true;
    }
  }
  if (shape == "formation") {   // a crystal formation: one great crystal (as tall as its stack) and smaller ones round it
    int below = 0, total = 1;
    stackPlace(c, id, x, y, z, below, total);
    if (below != 0) return true;   // (the foot draws the whole of it; the pieces over it hold the space)
    const float H = (float)total;
    const PlaceRand S{hash32(wx, wy, wz, 0xC2F5)};
    const float la = S(1) * TAU_F;
    const vec3 A = glm::normalize(vec3(std::cos(la) * 0.12f, 1, std::sin(la) * 0.12f));
    const float r = (0.2f + 0.06f * H) * scl;
    prism(P, o + vec3(0, -0.1f, 0), A, r, H * 0.82f, r * 1.6f, 6, pal.at(0.55f), pal.at(0.75f), pal.at(0.97f), false, r * 0.88f);
    const int n = 3 + (int)(S(2) * 4);
    for (int k = 0; k < n; k++) {
      const float a = la + TAU_F * k / n + S(k + 3) * 0.7f, lean = 0.35f + 0.4f * S(k + 4);
      const vec3 Ak = glm::normalize(vec3(std::cos(a) * lean, 1, std::sin(a) * lean));
      const float len = (0.3f + 0.4f * S(k + 5)) * (0.6f + 0.25f * H), rk = 0.07f + 0.06f * S(k + 6);
      prism(P, o + vec3(std::cos(a), 0, std::sin(a)) * (r * 0.9f) + vec3(0, -0.05f, 0), Ak, rk, len, rk * 1.7f, 6, pal.at(0.45f), pal.at(0.7f), pal.at(0.93f), false, rk * 0.85f);
    }
    return true;
  }
  if (shape == "vent") {   // a vent: a squat cone of its rock round a dark mouth (its breath: render/planet_fx_layer.cpp)
    const int n = 8;
    const float tw = R(1) * TAU_F;
    std::vector<vec3> r0, r1, r2, r3, r4;
    ring(r0, o, -0.06f, 0.5f, n, tw, 0.12f, hash32(wx, wy, wz, 1), 0);
    ring(r1, o, 0.28f, 0.38f, n, tw, 0.12f, hash32(wx, wy, wz, 1), 1);
    ring(r2, o, 0.55f, 0.24f, n, tw, 0.1f, hash32(wx, wy, wz, 1), 2);
    ring(r3, o, 0.48f, 0.14f, n, tw, 0.08f, hash32(wx, wy, wz, 1), 3);   // (the lip turns in and down)
    band(P, pal, r0, r1, R, 100);
    band(P, pal, r1, r2, R, 120, 0.05f);
    band(P, pal, r2, r3, R, 140, 0.15f);
    for (size_t j = 0; j < r3.size(); j++) {   // the mouth: the darkest of the picture
      const vec3 q[4] = {r3[j], r3[(j + 1) % r3.size()], o + vec3(0, 0.3f, 0), o + vec3(0, 0.3f, 0)};
      P.face(q, pal.at(0.02f), false);
    }
    for (int k = 0; k < 3; k++) { const float a = tw + k * 2.2f + R(k + 5); stone(P, pal, o + vec3(std::cos(a), 0, std::sin(a)) * 0.55f, vec3(0.1f, 0.07f, 0.09f), 2, 5, 0.25f, R, 300 + k * 30, a); }
    return true;
  }
  if (shape == "ribs") {   // a fossil: a spine half sunk in the ground, ribs arching up from it, the skull at its head
    const float a = turn, L = 1.1f + 0.5f * R(1);
    const vec3 dir(std::cos(a), 0, std::sin(a)), side(-std::sin(a), 0, std::cos(a)), up(0, 1, 0);
    const vec2 bone = pal.at(0.72f), bone2 = pal.at(0.55f), dark = pal.at(0.2f);
    const int segs = 6;
    for (int k = 0; k < segs; k++) {   // the spine: a gently arched line of vertebrae
      const float t0 = (float)k / segs, t1 = (float)(k + 1) / segs;
      auto sp = [&](float t) { return o + dir * ((t - 0.5f) * 2 * L) + up * (0.12f + 0.12f * std::sin(t * 3.14159f)); };
      rod(P, sp(t0), sp(t1) - dir * 0.04f, 0.075f, 0.065f, 5, bone, bone2);
    }
    const int ribs = 4 + (int)(R(2) * 2);
    for (int k = 0; k < ribs; k++) {
      const float t = 0.3f + 0.55f * k / (ribs - 1), s = 1.f - 0.45f * k / ribs;   // (smaller toward the tail)
      const vec3 root = o + dir * ((t - 0.5f) * 2 * L) + up * (0.12f + 0.12f * std::sin(t * 3.14159f));
      for (int sd : {-1, 1}) {
        const vec3 p1 = root + side * (sd * 0.3f * s) + up * 0.42f * s, p2 = root + side * (sd * 0.62f * s) + up * 0.38f * s, p3 = root + side * (sd * 0.78f * s) - up * 0.06f;
        rod(P, root, p1, 0.05f, 0.045f, 4, bone, bone2);
        rod(P, p1, p2, 0.045f, 0.04f, 4, bone, bone2);
        rod(P, p2, p3, 0.04f, 0.025f, 4, bone2, bone);
      }
    }
    // the skull at the head end: a long faceted head, its eye holes dark
    const vec3 head = o + dir * (L + 0.28f) + up * 0.18f;
    lumpBall(P, head, vec3(0.24f, 0.17f, 0.24f) * vec3(1.f), 3, 6, bone2, bone, bone, false, a);
    prism(P, head + dir * 0.12f, dir, 0.12f, 0.32f, 0.05f, 5, bone, bone2, bone2, false, 0.08f);   // the snout
    for (int sd : {-1, 1}) lumpBall(P, head + dir * 0.1f + side * (sd * 0.15f) + up * 0.05f, vec3(0.05f), 2, 4, dark, dark, dark, false);
    return true;
  }
  if (shape == "skull") {   // a great horned skull, half sunk, its jaw lying by it
    const float a = turn;
    const vec3 dir(std::cos(a), 0, std::sin(a)), side(-std::sin(a), 0, std::cos(a)), up(0, 1, 0);
    const vec2 bone = pal.at(0.75f), bone2 = pal.at(0.55f), dark = pal.at(0.12f);
    const vec3 head = o + up * 0.22f;
    lumpBall(P, head, vec3(0.42f, 0.32f, 0.42f), 3, 7, bone2, bone, bone, false, a);
    prism(P, head + dir * 0.2f - up * 0.05f, glm::normalize(dir - up * 0.15f), 0.22f, 0.45f, 0.06f, 6, bone, bone2, bone2, false, 0.14f);
    for (int sd : {-1, 1}) {
      lumpBall(P, head + dir * 0.28f + side * (sd * 0.22f) + up * 0.1f, vec3(0.09f, 0.07f, 0.09f), 2, 5, dark, dark, dark, false);
      // a horn sweeping back and up
      const vec3 h0 = head + side * (sd * 0.3f) + up * 0.18f - dir * 0.05f;
      const vec3 h1 = h0 + side * (sd * 0.35f) + up * 0.2f - dir * 0.15f, h2 = h1 + up * 0.35f - dir * 0.25f + side * (sd * 0.1f);
      rod(P, h0, h1, 0.09f, 0.07f, 5, bone2, bone);
      rod(P, h1, h2, 0.07f, 0.02f, 5, bone, bone2);
    }
    rod(P, o + dir * 0.55f + side * 0.35f, o + dir * 0.85f - side * 0.25f + up * 0.04f, 0.05f, 0.04f, 4, bone, bone2);   // the jaw, fallen away
    return true;
  }
  if (shape == "wreck") {   // crashed hull plates: two bent plates driven into the ground at a slant, a strut, scattered bits
    const float a = turn;
    const vec3 dir(std::cos(a), 0, std::sin(a)), side(-std::sin(a), 0, std::cos(a)), up(0, 1, 0);
    auto plate = [&](vec3 base, vec3 along, vec3 rise, float w, float h, float bend, int salt) {
      // a plate w wide along `along`, h up along `rise`, bent once along its middle, a little thick
      const vec3 nrm = glm::normalize(glm::cross(along, rise));
      const vec3 m = base + rise * (h * 0.5f) + nrm * bend;
      const vec3 c0 = base - along * (w * 0.5f), c1 = base + along * (w * 0.5f);
      const vec3 m0 = m - along * (w * 0.5f), m1 = m + along * (w * 0.5f);
      const vec3 t0 = base + rise * h - along * (w * 0.45f), t1 = base + rise * h + along * (w * 0.4f) + nrm * (bend * 0.4f);
      const float th = 0.05f;
      const vec2 face1 = pal.at(0.6f + 0.2f * R(salt)), face2 = pal.at(0.45f + 0.2f * R(salt + 1)), edge = pal.at(0.15f);
      { const vec3 q[4] = {c0, c1, m1, m0}; P.face(q, face1, false); const vec3 r[4] = {m0 - nrm * th, m1 - nrm * th, c1 - nrm * th, c0 - nrm * th}; P.face(r, face2, false); }
      { const vec3 q[4] = {m0, m1, t1, t0}; P.face(q, face2, false); const vec3 r[4] = {t0 - nrm * th, t1 - nrm * th, m1 - nrm * th, m0 - nrm * th}; P.face(r, face1, false); }
      { const vec3 q[4] = {t0, t1, t1 - nrm * th, t0 - nrm * th}; P.face(q, edge, false); }
      { const vec3 q[4] = {c1, c1 - nrm * th, m1 - nrm * th, m1}; P.face(q, edge, false); const vec3 r[4] = {m1, m1 - nrm * th, t1 - nrm * th, t1}; P.face(r, edge, false); }
      { const vec3 q[4] = {c0 - nrm * th, c0, m0, m0 - nrm * th}; P.face(q, edge, false); const vec3 r[4] = {m0 - nrm * th, m0, t0, t0 - nrm * th}; P.face(r, edge, false); }
    };
    const float tilt = 0.5f + 0.4f * R(1);
    plate(o - dir * 0.2f - up * 0.12f, side, glm::normalize(up * std::cos(tilt) + dir * std::sin(tilt)), 1.1f + 0.3f * R(2), 0.9f + 0.4f * R(3), 0.18f, 10);
    const float t2 = -0.3f - 0.4f * R(4);
    plate(o + dir * 0.45f + side * 0.3f - up * 0.1f, glm::normalize(side + dir * 0.4f), glm::normalize(up * std::cos(t2) + dir * std::sin(t2)), 0.7f, 0.6f + 0.3f * R(5), -0.12f, 20);
    rod(P, o - side * 0.6f - up * 0.1f, o - side * 0.3f + dir * 0.6f + up * 0.75f, 0.05f, 0.05f, 4, pal.at(0.3f), pal.at(0.5f));   // a strut
    for (int k = 0; k < 3; k++) {   // bits of it strewn about
      const float b2 = a + 1.f + k * 2.f + R(30 + k);
      const vec3 p0 = o + vec3(std::cos(b2), 0, std::sin(b2)) * (0.75f + 0.3f * R(40 + k));
      const vec3 q[4] = {p0 + vec3(-0.12f, 0.02f, -0.08f), p0 + vec3(0.12f, 0.06f, -0.1f), p0 + vec3(0.1f, 0.03f, 0.1f), p0 + vec3(-0.1f, 0.01f, 0.09f)};
      P.face(q, pal.at(0.55f), false);
    }
    return true;
  }
  return false;
}

} // namespace dq
