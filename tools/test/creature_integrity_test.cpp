// tools/test/creature_integrity_test.cpp — every creature the mobs use (data/mobs.json and the creature import's, every look of each), drawn as the
// low-poly look draws it (assets/creature_lowpoly.h; its unshaped parts as their voxel boxes) from the game's own pictures
// (the DokuQuest Base pack), posed as it stands and mid-stride, checked for what reads as broken:
//   joined     every drawn part touches the rest of the creature (no leg, eye or fin floating loose of the body)
//   grounded   a walker stands with its lowest point on the ground and each of its legs reaching it; nothing of it far
//              under the ground mid-stride
//   in bounds  every shaped part keeps near its rig box (no slab grown past its part), and the whole creature is the size
//              of its voxel model
//   covered    no part hides most of another it is not joined to (a body swallowed by its shell, a head buried in a
//              chest), and no part's open edge is left in sight (a missing face)
//   painted    every drawn part has its pictures (no part grey or black for want of them)
//   low-poly   every creature of the home world drawn low-poly in the low-poly look: a species shapes every part it draws (a
//              voxel list and a see-through part too), and an imported creature (data/local_models) has a body of ours
// The parts are laid on a grid of small cells (a quarter of a model pixel) and filled solid, so "touches" and "inside" are
// exact to a cell. No GL. Run: ./build/test_creature_integrity [--table] [model...] (exit code = failures)
#include "assets/creature_lowpoly.h"
#include "assets/char_lowpoly.h"
#include "assets/tileset.h"
#include "render/creature_models.h"
#include "render/creature_layer.h"
#include "sim/creature_rig.h"
#include "sim/creature.h"
#include "core/registry.h"
#include "core/init.h"
#include "gen/far_life.h"
#include "common/noise.h"
#include "gen/space_bodies.h"
#include <set>
#include <map>
#include <deque>
#include <cstdio>
#include <cmath>
#include <algorithm>
#include <functional>

using namespace dq;
static int fails = 0, passes = 0;
#define CHECK(c, ...) do { if (c) { printf("  ok   " __VA_ARGS__); passes++; } else { printf("  FAIL " __VA_ARGS__); fails++; } printf("\n"); } while (0)

namespace {
struct Tri { vec3 a, b, c; };
struct PartGeo {
  int idx = -1;
  std::vector<Tri> tris;
  vec3 lo{1e9f}, hi{-1e9f};
  vec3 rlo{1e9f}, rhi{-1e9f};        // its rig box, posed (the voxel model's part)
  bool lowpoly = false;
  void add(const Tri& t) { tris.push_back(t); for (const vec3& p : {t.a, t.b, t.c}) { lo = glm::min(lo, p); hi = glm::max(hi, p); } }
};
// a part's cells on the creature's grid: 1 its surface, 2 inside it, 0 outside
struct Solid {
  ivec3 o{0}, n{0};
  std::vector<u8> v;
  size_t cells = 0;
  u8 at(ivec3 p) const {
    p -= o;
    if (p.x < 0 || p.y < 0 || p.z < 0 || p.x >= n.x || p.y >= n.y || p.z >= n.z) return 0;
    return v[((size_t)p.z * n.y + p.y) * n.x + p.x];
  }
};
struct Posed {
  const RigModel* M = nullptr;
  std::vector<mat4> X;               // each rig part's drawing matrix (part space, blocks -> model space)
  std::vector<PartGeo> parts;        // the drawn parts
  std::vector<Solid> solid;          // the same order
  float cell = 1.f / 64;             // blocks a cell
  vec3 lo{1e9f}, hi{-1e9f};          // the whole creature (its drawn geometry)
  vec3 rlo{1e9f}, rhi{-1e9f};        // its rig's boxes, posed the same (the voxel model)
};

ivec3 cellOf(vec3 p, float c) { return ivec3(glm::floor(p / c)); }

void fill(const PartGeo& g, float c, Solid& s) {
  s.o = cellOf(g.lo, c) - ivec3(1);
  s.n = cellOf(g.hi, c) - s.o + ivec3(2);
  s.v.assign((size_t)s.n.x * s.n.y * s.n.z, 0);
  auto idx = [&](ivec3 p) { p -= s.o; return ((size_t)p.z * s.n.y + p.y) * s.n.x + p.x; };
  for (const Tri& t : g.tris) {
    const float e = std::max({glm::length(t.b - t.a), glm::length(t.c - t.a), glm::length(t.c - t.b)});
    const int k = std::max(1, (int)std::ceil(e / (c * 0.45f)));
    for (int i = 0; i <= k; i++) for (int j = 0; i + j <= k; j++) {
      const vec3 p = t.a + (t.b - t.a) * (i / (float)k) + (t.c - t.a) * (j / (float)k);
      s.v[idx(cellOf(p, c))] = 1;
    }
  }
  // the outside: every cell reached from the box's border without crossing the surface
  std::deque<ivec3> q;
  auto push = [&](ivec3 p) { const size_t i = idx(p); if (!s.v[i]) { s.v[i] = 3; q.push_back(p); } };
  for (int z = 0; z < s.n.z; z++) for (int y = 0; y < s.n.y; y++) for (int x = 0; x < s.n.x; x++)
    if (x == 0 || y == 0 || z == 0 || x == s.n.x - 1 || y == s.n.y - 1 || z == s.n.z - 1) push(s.o + ivec3(x, y, z));
  const ivec3 nb[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
  while (!q.empty()) {
    const ivec3 p = q.front(); q.pop_front();
    for (const ivec3& d : nb) { const ivec3 r = p + d - s.o; if (r.x >= 0 && r.y >= 0 && r.z >= 0 && r.x < s.n.x && r.y < s.n.y && r.z < s.n.z) push(p + d); }
  }
  s.cells = 0;
  for (u8& x : s.v) { x = x == 3 ? 0 : x == 1 ? 1 : 2; if (x) s.cells++; }
}

// does a touch b (a cell of one on or beside a cell of the other)?
// (a cell short of it counts: a gap under a quarter of a model pixel, too fine to see from any distance a creature is
// seen from)
bool touches(const Solid& a, const Solid& b) {
  const ivec3 lo = glm::max(a.o, b.o - ivec3(2)), hi = glm::min(a.o + a.n, b.o + b.n + ivec3(2));
  if (lo.x >= hi.x || lo.y >= hi.y || lo.z >= hi.z) return false;
  const ivec3 nb[13] = {{0, 0, 0}, {1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}, {2, 0, 0}, {-2, 0, 0}, {0, 2, 0}, {0, -2, 0}, {0, 0, 2}, {0, 0, -2}};
  for (int z = lo.z; z < hi.z; z++) for (int y = lo.y; y < hi.y; y++) for (int x = lo.x; x < hi.x; x++) {
    if (!a.at({x, y, z})) continue;
    for (const ivec3& d : nb) if (b.at(ivec3(x, y, z) + d)) return true;
  }
  return false;
}
// how many of a's cells lie inside b (b's inside, not its surface)
size_t inside(const Solid& a, const Solid& b) {
  const ivec3 lo = glm::max(a.o, b.o), hi = glm::min(a.o + a.n, b.o + b.n);
  size_t n = 0;
  for (int z = lo.z; z < hi.z; z++) for (int y = lo.y; y < hi.y; y++) for (int x = lo.x; x < hi.x; x++)
    if (a.at({x, y, z}) && b.at({x, y, z}) == 2) n++;
  return n;
}
// how many cells a and b share (a joint: the leg's top sunk in the body, or two faces flush; an edge: a line of them)
size_t shared(const Solid& a, const Solid& b) {
  const ivec3 lo = glm::max(a.o, b.o), hi = glm::min(a.o + a.n, b.o + b.n);
  size_t n = 0;
  for (int z = lo.z; z < hi.z; z++) for (int y = lo.y; y < hi.y; y++) for (int x = lo.x; x < hi.x; x++)
    if (a.at({x, y, z}) && b.at({x, y, z})) n++;
  return n;
}
// a joint is at least this share of the smaller part's cross-section (its two smaller sides) in shared cells
constexpr float JOIN = 0.2f;
// the gap between two parts (blocks): the nearest of their surface cells, measured centre to centre less a cell
float gapOf(const Solid& a, const Solid& b, float c) {
  std::vector<ivec3> pa, pb;
  for (int z = 0; z < a.n.z; z++) for (int y = 0; y < a.n.y; y++) for (int x = 0; x < a.n.x; x++) if (a.v[((size_t)z * a.n.y + y) * a.n.x + x] == 1) pa.push_back(a.o + ivec3(x, y, z));
  for (int z = 0; z < b.n.z; z++) for (int y = 0; y < b.n.y; y++) for (int x = 0; x < b.n.x; x++) if (b.v[((size_t)z * b.n.y + y) * b.n.x + x] == 1) pb.push_back(b.o + ivec3(x, y, z));
  const size_t sa = std::max<size_t>(1, pa.size() / 1500), sb = std::max<size_t>(1, pb.size() / 1500);   // (sampled: a report, not a test)
  int best = 1 << 30;
  for (size_t i = 0; i < pa.size(); i += sa) for (size_t j = 0; j < pb.size(); j += sb) { const ivec3 d = pa[i] - pb[j]; best = std::min(best, d.x * d.x + d.y * d.y + d.z * d.z); }
  return std::max(0.f, std::sqrt((float)best) - 1) * c;
}

struct Built { const RigModel* M = nullptr; LowPolyCreature LP; std::vector<CreaturePics> pics; std::vector<u8> hidden; };

// a shaped part's open edges (part space, model pixels): an edge of one plane that no other plane of the part shares, nor
// runs along (a plane's edge met in its middle by two others)
std::vector<std::pair<vec3, vec3>> openEdges(const LowPolyMesh& lm) {
  using K = std::array<u16, 3>;
  auto key = [&](const VoxelVertex& v) { return K{v.x, v.y, v.z}; };
  std::map<std::pair<K, K>, int> n;
  std::vector<std::pair<K, K>> all;
  for (size_t q = 0; q + 3 < lm.md.verts.size(); q += 4) for (int k = 0; k < 4; k++) {
    K a = key(lm.md.verts[q + k]), b = key(lm.md.verts[q + (k + 1) % 4]);
    if (a == b) continue;
    if (b < a) std::swap(a, b);
    if (n[{a, b}]++ == 0) all.push_back({a, b});
  }
  auto P = [](const K& k) { return vec3(k[0], k[1], k[2]); };
  std::vector<std::pair<vec3, vec3>> out;
  for (auto& e : all) {
    if (n[e] != 1) continue;
    const vec3 a = P(e.first), b = P(e.second), m = (a + b) * 0.5f;
    bool along = false;   // (a T-joint: its middle lies on another edge of the part)
    for (auto& f : all) {
      if (f == e) continue;
      const vec3 c = P(f.first), d = P(f.second), cd = d - c;
      const float L2 = glm::dot(cd, cd), t = glm::dot(m - c, cd) / std::max(L2, 1e-6f);
      if (t <= 0.001f || t >= 0.999f) continue;
      if (glm::length(c + cd * t - m) < 1.5f) { along = true; break; }
    }
    if (!along) out.push_back({lm.origin + a * lm.voxel, lm.origin + b * lm.voxel});
  }
  return out;
}

// the creature as drawn, posed: each drawn part's triangles in model space (blocks)
Posed pose(const Built& B, const std::string& type, const std::string& key, float walk, bool baby, bool water) {
  Posed P; P.M = B.M;
  const RigModel& M = *B.M;
  Creature m(type);
  m.variant = key == creatureType(type)->model ? "" : key;
  m.pos = vec3(0); m.yaw = 0; m.age = 1; m.onGround = true; m.baby = baby; m.inWater = water;
  if (walk >= 0) { m.walk = walk; m.walkAmt = 1; m.speedNow = 2; }
  rigPose(m, M, creatureBase(m, true));
  P.X.assign(M.parts.size(), mat4(0));
  for (size_t i = 0; i < M.parts.size() && i < m.mats.size(); i++) P.X[i] = m.mats[i] * (baby && B.LP.baby.size() == M.parts.size() ? B.LP.baby[i] : mat4(1));
  for (size_t i = 0; i < M.parts.size() && i < m.mats.size(); i++) {
    const RigPart& rp = M.parts[i];
    if (!rigPartPosed(m, (int)i) || !rigPartShown(m, rp) || (i < B.hidden.size() && B.hidden[i])) continue;
    PartGeo g; g.idx = (int)i;
    const mat4 X = m.mats[i] * (baby && B.LP.baby.size() == M.parts.size() ? B.LP.baby[i] : mat4(1));
    auto W = [&](vec3 p) { return vec3(X * vec4(p, 1)); };
    if (i < B.LP.shaped.size() && B.LP.shaped[i]) {
      const LowPolyMesh& lm = B.LP.part[i];
      if (lm.md.verts.empty()) continue;   // (shaped as nothing: a doubled horn)
      g.lowpoly = true;
      for (size_t q = 0; q + 3 < lm.md.verts.size(); q += 4) {
        vec3 v[4]; for (int k = 0; k < 4; k++) v[k] = W(lm.at(lm.md.verts[q + k]) / 16.f);
        g.add({v[0], v[1], v[2]}); g.add({v[0], v[2], v[3]});
      }
    } else {
      if ((rp.vox.is_object() && (!rp.vox.contains("c") || (rp.vox["c"].is_array() && rp.vox["c"].empty()))) || (rp.vox.is_array() && rp.vox.empty())) continue;   // (a pivot only)
      const int F[6][4] = {{0, 1, 3, 2}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 3, 7, 6}, {0, 2, 6, 4}, {1, 3, 7, 5}};
      auto addBox = [&](vec3 lo, vec3 hi) {
        vec3 c[8]; for (int k = 0; k < 8; k++) c[k] = W(vec3((k & 1) ? hi.x : lo.x, (k & 2) ? hi.y : lo.y, (k & 4) ? hi.z : lo.z));
        for (auto& f : F) { g.add({c[f[0]], c[f[1]], c[f[2]]}); g.add({c[f[0]], c[f[2]], c[f[3]]}); }
      };
      // (a voxel list as its voxels' own runs, as the voxel look draws it: a hollow case is hollow, not a solid box)
      if (rp.vox.is_object() && rp.vox.contains("n") && rp.vox.contains("c") && rp.vox["c"].is_array() && !rp.vox["c"].empty()) {
        const json& nn = rp.vox["n"]; const vec3 n(nn[0].get<float>(), nn[1].get<float>(), nn[2].get<float>()), vs = (rp.max - rp.min) / glm::max(n, vec3(1));
        for (auto& e : rp.vox["c"]) if (e.is_array() && e.size() >= 6) {
          const vec3 a(e[0].get<float>(), e[1].get<float>(), e[2].get<float>()), d(e[3].get<float>(), e[4].get<float>(), e[5].get<float>());
          addBox(rp.min + a * vs, rp.min + (a + d) * vs);
        }
      } else addBox(rp.min, rp.max);
    }
    P.lo = glm::min(P.lo, g.lo); P.hi = glm::max(P.hi, g.hi);
    for (int k = 0; k < 8; k++) { const vec3 q = vec3(m.mats[i] * vec4((k & 1) ? rp.max.x : rp.min.x, (k & 2) ? rp.max.y : rp.min.y, (k & 4) ? rp.max.z : rp.min.z, 1)); P.rlo = glm::min(P.rlo, q); P.rhi = glm::max(P.rhi, q); g.rlo = glm::min(g.rlo, q); g.rhi = glm::max(g.rhi, q); }
    P.parts.push_back(std::move(g));
  }
  const vec3 sz = P.hi - P.lo;
  P.cell = std::max(1.f / 64, std::max({sz.x, sz.y, sz.z}) / 160);
  for (const PartGeo& g : P.parts) { Solid s; fill(g, P.cell, s); P.solid.push_back(std::move(s)); }
  return P;
}

// a part and what hangs from it: a leg and its shin and foot
bool under(const RigModel& M, int part, int root) { for (int q = part; q >= 0; q = M.parts[q].parent) if (q == root) return true; return false; }
bool isLegRoot(const RigPart& p) {
  return p.parent < 0 && (p.role == "qleg" || p.role == "bleg" || p.role == "legR" || p.role == "legL" || p.role == "sleg");
}
// what a creature stands on: a leg from the body (not a shin: that is joined to its leg by touching it), a flipper
bool bearer(const RigPart& p) { return isLegRoot(p) || p.role == "flip"; }
// the leg a part belongs to (its root's index), -1: none
int legOf(const RigModel& M, int part) {
  int q = part; while (q >= 0 && M.parts[q].parent >= 0) q = M.parts[q].parent;
  return q >= 0 && isLegRoot(M.parts[q]) ? q : -1;
}
// parts apart by design: a wisp's orbiting rods and a whirlwind's debris, an end crystal over its base
bool looseByDesign(const RigModel& M, const RigPart& p) { return p.role == "rod" || M.rig == "crystal"; }
// rigs that hover or swim rather than stand (their lowest point is anywhere)
bool hovers(const RigModel& M) {
  static const std::set<std::string> H = {"wisp", "ghast", "zephyr", "squid", "fish", "aerwhale", "crystal", "wither", "wither_storm", "wraith", "bat", "bee"};
  return H.count(M.rig) > 0;
}

// imported: a creature of the creature import (data/local_models) with no body of ours (data/models.json) to draw in the
// low-poly look: the import's voxel body is all it has (checked only for that); skin: drawn from a player skin as the
// low-poly character body (herobrine)
struct Model { std::string type, key; bool walker = false, water = false, imported = false, skin = false; };
std::vector<std::string> g_far;   // (--far N: the far worlds' rolled creatures too, gen/far_life.h)
std::vector<Model> allModels(const std::vector<std::string>& only) {
  std::vector<Model> out; std::set<std::string> seen;
  for (const std::string& k : g_far) {
    const CreatureType* T = creatureType(k);
    if (!T || !rigModel(k)) continue;
    Model m; m.type = k; m.key = k;
    m.water = T->aquatic || (T->water && !T->walks);
    m.walker = !m.water && !T->flyer && !T->floaty && T->fly <= 0;
    out.push_back(m);
  }
  // (every creature the game has: data/mobs.json and the creature import's, as the registry holds them)
  auto ownj = readJson(dataDir() / "models.json");
  if (!ownj || !reg().mobs.is_object()) return out;
  const json& own = *ownj;
  std::set<std::string> imp;   // (the creature import's bodies: data/local_models)
  for (const fs::path& ep : listDataFiles(dataDir() / "local_models")) {
    if (ep.extension() != ".json") continue;
    if (auto j = readJson(ep); j && j->is_object() && j->contains("models")) for (auto& [k, v] : (*j)["models"].items()) imp.insert(k);
  }
  for (auto& [type, d] : reg().mobs.items()) {
    const CreatureType* T = creatureType(type);
    if (!T) continue;
    std::vector<std::string> ks{T->model};
    if (d.contains("variantDefs") && d["variantDefs"].is_array()) for (auto& v : d["variantDefs"]) if (v.is_object() && v.contains("model")) ks.push_back(v["model"].get<std::string>());
    for (const std::string& k : ks) {
      if (seen.count(k) || !rigModel(k)) continue;
      if (!only.empty() && std::find(only.begin(), only.end(), k) == only.end() && std::find(only.begin(), only.end(), type) == only.end()) continue;
      seen.insert(k);
      Model m; m.type = type; m.key = k;
      m.imported = imp.count(k) && !own.contains(k);   // (the import's own body only: no body of ours drawn in the low-poly look)
      m.skin = T->explicitSkin || (!T->skin.empty() && !own.contains(k));
      m.water = T->aquatic || (T->water && !T->walks);
      m.walker = !m.water && !T->flyer && !T->floaty && T->fly <= 0;
      out.push_back(m);
    }
  }
  return out;
}
} // namespace

int main(int argc, char** argv) {
  std::string ud = (fs::temp_directory_path() / "dq-test-creature-integrity").string();
  bool table = false; std::vector<std::string> only; int farN = 0; i32 farSeed = 4242;
  for (int i = 1; i < argc; i++) {
    const std::string a = argv[i];
    if (a == "--userdir" && i + 1 < argc) ud = argv[++i];
    else if (a == "--table") table = true;
    else if (a == "--far" && i + 1 < argc) farN = std::atoi(argv[++i]);
    else if (a == "--far-seed" && i + 1 < argc) { const std::string v = argv[++i]; farSeed = !v.empty() && (std::isdigit((unsigned char)v[0]) || v[0] == '-') ? std::atoi(v.c_str()) : seedFromString(v); }
    else only.push_back(a);
  }
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  setCharLook(1);
  TileSet ts;
  if (!loadBuiltinTiles(ts)) { printf("FAIL the built-in tiles load\n"); return 1; }
  applyResourcePack(ts, "");
  if (farN > 0) {   // (only the far worlds' creatures: one world seed's near stars' worlds, every species and boss of their rosters)
    const i32 seed = farSeed;
    setGalaxySeed(seed); setFarLifeSeed(seed);
    for (const StarSystem& S : starSystems()) for (const std::string& w : S.worlds) if (const PlanetRecord* P = planetRecord(w, seed)) {
      const json far = P->card.value("farLife", json::object());
      for (const json& sp : far.value("species", json::array())) g_far.push_back(sp.value("key", std::string()));
      if (far.contains("boss")) g_far.push_back(far["boss"].value("key", std::string()));
    }
    if ((int)g_far.size() > farN) g_far.resize((size_t)farN);
    printf("%zu far creatures (world seed %d)\n", g_far.size(), seed);
  }
  const std::vector<Model> models = farN > 0 && only.empty() ? allModels({"-none-"}) : allModels(only);
  printf("%zu creature models\n", models.size());
  std::map<std::string, std::string> bad[7], importOwn;
  const char* what[7] = {"joined", "grounded", "in bounds", "the size of its voxel model", "covered, its legs clear of each other", "painted",
                         "low-poly in the low-poly look (no part left a voxel box)"};
  for (const Model& md : models) {
    Built B;
    B.M = creatureDrawRig(md.key, 1);
    if (!B.M || !creaturePartPicsFrom(ts, md.key, B.pics, B.hidden)) { bad[5][md.key] = "no pictures"; continue; }
    buildLowPolyCreature(*B.M, B.pics, B.hidden, B.LP);
    const RigModel& M = *B.M;
    std::string why[7];
    // (the checks on its shape, as drawn: B its low-poly body, or the cubed model it is made from)
    auto shapeChecks = [&](const Built& B, std::string* why) {
    const RigModel& M = *B.M;
    for (int ps = 0; ps < 2; ps++) {
      if (ps && (!md.walker || hovers(M))) continue;   // (mid-stride: what walks)
      const Posed P = pose(B, md.type, md.key, ps ? 1.57f : -1, false, md.water);
      const char* pn = ps ? "mid-stride" : "standing";
      if (P.parts.empty()) continue;   // (nothing of it shown as it rests: a pumpkin creature lying hidden)
      // joined: one piece, each part joined to the rest by more than a touch at an edge or a corner (a contact as big
      // as a fair share of the smaller part's cross-section)
      const size_t n = P.parts.size();
      std::vector<int> grp(n); for (size_t i = 0; i < n; i++) grp[i] = (int)i;
      std::function<int(int)> root = [&](int i) { return grp[i] == i ? i : grp[i] = root(grp[i]); };
      // (a part's cross-section in cells: its solid over its length, so a leg slanting across its box counts as the leg it is)
      auto area = [&](size_t i) { const vec3 e = (P.parts[i].hi - P.parts[i].lo) / P.cell; return std::max(1.f, (float)P.solid[i].cells / std::max({1.f, e.x, e.y, e.z})); };
      std::vector<size_t> contact(n * n, 0);
      for (size_t i = 0; i < n; i++) for (size_t j = i + 1; j < n; j++) {
        const size_t k = shared(P.solid[i], P.solid[j]);
        contact[i * n + j] = contact[j * n + i] = k;
        // (a leg or a flipper the creature stands on is joined by a real joint, its root sunk in the body or flush with it;
        // anything else by touching it)
        const int pi = P.parts[i].idx, pj = P.parts[j].idx;
        const bool limb = (bearer(M.parts[pi]) && legOf(M, pj) < 0) || (bearer(M.parts[pj]) && legOf(M, pi) < 0);
        // (an imported creature's chamfered edges may open a seam of a pixel or two where its cubed parts only met at a corner)
        auto near = [&]() { const vec3 lo = glm::max(P.parts[i].lo, P.parts[j].lo), hi = glm::min(P.parts[i].hi, P.parts[j].hi); return glm::all(glm::lessThanEqual(lo, hi + vec3(2.5f / 16))); };
        const bool kin = md.imported && near();
        if (limb ? k >= std::max(3.f, JOIN * std::min(area(i), area(j))) : (touches(P.solid[i], P.solid[j]) || (md.imported && kin && gapOf(P.solid[i], P.solid[j], P.cell) * 16 <= 2.5f)))
          grp[root((int)i)] = root((int)j);
      }
      size_t big = 0; for (size_t i = 0; i < n; i++) if (P.solid[i].cells > P.solid[big].cells) big = i;
      std::vector<int> drawnAt(M.parts.size(), -1); for (size_t i = 0; i < n; i++) drawnAt[P.parts[i].idx] = (int)i;
      for (size_t i = 0; i < n; i++) {
        const RigPart& rp = M.parts[P.parts[i].idx];
        if (root((int)i) == root((int)big) || looseByDesign(M, rp)) continue;
        // (only where a loose piece comes off: a part whose parent is joined, or a loose root; what hangs from it comes along)
        const int par = rp.parent >= 0 ? drawnAt[rp.parent] : -1;
        if (par >= 0 && root(par) != root((int)big)) continue;
        size_t best = 0; float gap = 1e9f;
        for (size_t j = 0; j < n; j++) if (par >= 0 ? (int)j == par : root((int)j) == root((int)big)) { best = std::max(best, contact[i * n + j]); if (!best) gap = std::min(gap, gapOf(P.solid[i], P.solid[j], P.cell)); }
        if (best) why[0] += strFormat(" %s(%s, touching only at an edge: %zu cells of the %.0f a joint needs)", rp.name.c_str(), pn, best, std::max(3.f, JOIN * area(i)));
        else why[0] += strFormat(" %s(%s, %.2f px off)", rp.name.c_str(), pn, gap * 16);
      }
      // nothing through what it shouldn't be: a leg through another leg (standing or mid-stride)
      if (md.walker) for (size_t i = 0; i < n; i++) for (size_t j = i + 1; j < n; j++) {
        const int ra = legOf(M, P.parts[i].idx), rb = legOf(M, P.parts[j].idx);
        if (ra < 0 || rb < 0 || ra == rb) continue;
        // (where the two meet in sight: not where both are sunk in the body they grow from)
        size_t k = 0;
        const ivec3 lo = glm::max(P.solid[i].o, P.solid[j].o), hi = glm::min(P.solid[i].o + P.solid[i].n, P.solid[j].o + P.solid[j].n);
        for (int z = lo.z; z < hi.z; z++) for (int y = lo.y; y < hi.y; y++) for (int x = lo.x; x < hi.x; x++) {
          const ivec3 c(x, y, z);
          if (!P.solid[i].at(c) || !P.solid[j].at(c) || (P.solid[i].at(c) == 1 && P.solid[j].at(c) == 1)) continue;   // (both surfaces at once: legs side by side)
          bool buried = false;
          for (size_t q = 0; q < n && !buried; q++) buried = legOf(M, P.parts[q].idx) < 0 && P.solid[q].at(c) == 2;
          if (!buried) k++;
        }
        if (k > std::max(6.f, 0.2f * std::min(P.solid[i].cells, P.solid[j].cells)))   // (a fifth of the smaller one: through it, not two feet bulging into each other)
          why[4] += strFormat(" %s through %s(%s)", M.parts[P.parts[i].idx].name.c_str(), M.parts[P.parts[j].idx].name.c_str(), pn);
      }
      // grounded
      if (md.walker && !hovers(M)) {
        const float px = 1.f / 16 * std::max(0.25f, M.scale);   // (a model pixel of this model: a dragon's are bigger)
        // standing: its lowest point on the ground (a foot within a third of a pixel either way; a tail or a fist resting on
        // it may sink into the grass three quarters of one; no deeper than its voxel model's own: a dragon's claws dug in);
        // mid-stride, a planted foot pushing into it three at most
        std::string lowest; bool leg = false;
        { float l = 1e9f; for (const PartGeo& g : P.parts) if (g.lo.y < l) { l = g.lo.y; lowest = M.parts[g.idx].name; leg = legOf(M, g.idx) >= 0; } }
        if (!ps && (P.lo.y > 0.35f * px || P.lo.y < std::min(0.f, P.rlo.y) - (leg ? 0.35f : 0.75f) * px))
          why[1] += strFormat(" (its lowest point, its %s, %.2f px %s the ground)", lowest.c_str(), std::fabs(P.lo.y) / px, P.lo.y > 0 ? "over" : "under");
        if (ps && P.lo.y < -3.0f * px) why[1] += strFormat(" (mid-stride its %s %.2f px under the ground)", lowest.c_str(), -P.lo.y / px);
        // each leg reaching the ground (a leg its voxel model holds up, a kangaroo's arms, as high as that)
        if (!ps) for (size_t r = 0; r < M.parts.size(); r++) {
          if (!isLegRoot(M.parts[r])) continue;
          float low = 1e9f, vlow = 1e9f;
          for (const PartGeo& g : P.parts) if (under(M, g.idx, (int)r)) { low = std::min(low, g.lo.y); vlow = std::min(vlow, g.rlo.y); }
          if (low < 1e8f && low > std::max(0.f, vlow) + 0.5f * px) why[1] += strFormat(" %s(%.2f px over the ground)", M.parts[r].name.c_str(), low / px);
        }
      }
      // in bounds: no part reaching far out of the creature's own outline (its voxel model's): a slab, a fin or a leg
      // grown past what the creature is
      // (grown out of it by design: a dragonfly's long slender tail, which its voxel model has none of)
      static const std::set<std::pair<std::string, std::string>> GROWN = {{"dragonfly", "body"}};
      if (!ps) for (const PartGeo& g : P.parts) {
        if (GROWN.count({lowPolySpeciesOf(M), M.parts[g.idx].name})) continue;
        const vec3 ext = P.rhi - P.rlo;
        for (int k = 0; k < 3; k++) {
          const float allow = std::max(3.f / 16 * M.scale, 0.2f * ext[k]), over = std::max(P.rlo[k] - g.lo[k], g.hi[k] - P.rhi[k]);
          if (over > allow) { why[2] += strFormat(" %s(%c %.1f px out of the creature's outline)", M.parts[g.idx].name.c_str(), "xyz"[k], over * 16 / std::max(0.25f, M.scale)); break; }
        }
      }
      // the whole creature the size of its voxel model
      if (!ps) {
        const vec3 a = P.hi - P.lo, b = P.rhi - P.rlo;
        for (int k = 0; k < 3; k++) if (b[k] > 0.1f && (a[k] > b[k] * 1.3f + 0.1f || a[k] < b[k] * 0.5f - 0.05f)) why[3] += strFormat(" (%c %.2f of the voxel model's %.2f)", "xyz"[k], a[k], b[k]);
      }
      // covered: no hole in a shaped part in sight: a missing face, its rim a loop of open edges a pixel and more across
      // not buried in some other part (a filament's open root a fifth of a pixel wide is no hole anyone sees)
      if (!ps) for (size_t i = 0; i < n; i++) {
        const int a = P.parts[i].idx;
        // (a look's own pieces laid on a surface are open by design: a mat of moss or snow lying on the back, a hood open
        // at the face)
        if (!P.parts[i].lowpoly || M.parts[a].alpha < 1 || M.parts[a].name.rfind("v_", 0) == 0) continue;
        std::vector<std::pair<vec3, vec3>> seen;
        for (auto& e : openEdges(B.LP.part[a])) {
          const vec3 mid = vec3(P.X[a] * vec4((e.first + e.second) * 0.5f / 16.f, 1));
          const ivec3 c = cellOf(mid, P.cell);
          // (hidden: in some other part, or inside a closed piece of its own, a horn's open root in the head it grows from)
          bool hid = false;
          for (size_t j = 0; j < n && !hid; j++)
            for (int d = 0; d < 7 && !hid; d++) { ivec3 q = c; if (d) q[(d - 1) / 2] += (d & 1) ? 1 : -1; hid = j == i ? P.solid[j].at(q) == 2 : P.solid[j].at(q) != 0; }
          if (!hid) seen.push_back(e);
        }
        // the open edges in sight as loops (joined end to end), each as wide as its bounds
        std::vector<int> g(seen.size()); for (size_t k = 0; k < g.size(); k++) g[k] = (int)k;
        std::function<int(int)> rt = [&](int k) { return g[k] == k ? k : g[k] = rt(g[k]); };
        for (size_t p = 0; p < seen.size(); p++) for (size_t q = p + 1; q < seen.size(); q++)
          for (const vec3& u : {seen[p].first, seen[p].second}) for (const vec3& w : {seen[q].first, seen[q].second}) if (glm::length(u - w) < 0.02f) g[rt((int)p)] = rt((int)q);
        std::map<int, std::pair<vec3, vec3>> box; std::map<int, float> len;
        for (size_t k = 0; k < seen.size(); k++) {
          auto it = box.find(rt((int)k));
          if (it == box.end()) it = box.emplace(rt((int)k), std::make_pair(vec3(1e9f), vec3(-1e9f))).first;
          for (const vec3& u : {seen[k].first, seen[k].second}) { it->second.first = glm::min(it->second.first, u); it->second.second = glm::max(it->second.second, u); }
          len[rt((int)k)] += glm::length(seen[k].second - seen[k].first);
        }
        float open = 0;
        for (auto& [r, b] : box) if (glm::length(b.second - b.first) >= 1.2f) open += len[r];
        if (open > 2.0f) why[4] += strFormat(" %s(a hole in sight, %.1f px round)", M.parts[a].name.c_str(), open);
      }
      if (table && !ps) {
        printf("%-28s %-12s parts %2zu cell %.3f px  lo.y %+.2f px  size %.2f %.2f %.2f (voxel %.2f %.2f %.2f)\n", md.key.c_str(), M.rig.c_str(), n, P.cell * 16, P.lo.y * 16,
               P.hi.x - P.lo.x, P.hi.y - P.lo.y, P.hi.z - P.lo.z, P.rhi.x - P.rlo.x, P.rhi.y - P.rlo.y, P.rhi.z - P.rlo.z);
      }
    }
    };
    shapeChecks(B, why);
    // an imported creature (data/local_models) is checked against its cubed model: a flaw that model has too (where its
    // parts are posed apart by its own animation, a hovering one off the ground) is the import's own, noted, not failed
    if (md.imported) {
      Built C = B; C.LP.shaped.assign(C.LP.shaped.size(), 0); C.LP.baby.clear();
      std::string whyC[7]; shapeChecks(C, whyC);
      for (int c = 0; c < 5; c++) if (!whyC[c].empty()) { importOwn[md.key] += whyC[c]; why[c].clear(); }
    }
    // low-poly: a species shapes it (or it wears the shared low-poly body), every part it draws shaped; a voxel list, a
    // real block or item it carries, and the see-through ones (a slime's jelly, a whirlwind) are their own kind of thing
    // (strict: a voxel list with voxels in it is a box of voxels too, and a see-through part is shaped see-through; only a
    // pivot with nothing in it and a real block or item it carries, drawn in the items' own look, stand as they are)
    if (md.skin) {}
    else if (!creatureWearsSharedBody(M)) {
      if (lowPolySpeciesOf(M).empty()) why[6] = " (no low-poly shape: drawn in voxels)";
      else for (size_t i = 0; i < M.parts.size(); i++) {
        const RigPart& rp = M.parts[i];
        const bool pivot = rp.vox.is_array() || (rp.vox.is_object() && (!rp.vox.contains("c") || rp.vox["c"].empty()));
        if ((i < B.hidden.size() && B.hidden[i]) || pivot || !rp.item.empty()) continue;
        if (i >= B.LP.shaped.size() || !B.LP.shaped[i]) why[6] += " " + rp.name + (rp.vox.is_object() ? "(voxel list)" : rp.alpha < 1 ? "(see-through)" : "");
      }
    }
    // painted: every drawn part has pictures of its own (or a voxel list), none all dark
    for (size_t i = 0; i < M.parts.size(); i++) {
      const RigPart& rp = M.parts[i];
      if ((i < B.hidden.size() && B.hidden[i]) || rp.vox.is_object() || rp.vox.is_array() || !rp.item.empty() || rp.alpha < 1) continue;   // (a see-through part: tinted)
      if (i < B.LP.shaped.size() && B.LP.shaped[i] && B.LP.part[i].md.verts.empty()) continue;
      size_t k = 0; for (auto& f : B.pics[i]) for (u32 c : f) if (c) k++;
      if (!k) why[5] += " " + rp.name + "(no pictures)";
    }
    for (int c = 0; c < 7; c++) if (!why[c].empty()) bad[c][md.key] = why[c];
  }
  for (int c = 0; c < 7; c++) {
    std::string s; for (auto& [k, w] : bad[c]) s += "\n      " + k + ":" + w;
    CHECK(bad[c].empty(), "every creature %s (%zu not)%s", what[c], bad[c].size(), s.c_str());
  }
  if (!importOwn.empty()) { printf("  (the import's own, as its cubed model is: %zu)", importOwn.size()); for (auto& [k, w] : importOwn) printf(" %s", k.c_str()); printf("\n"); }
  printf("%d passed, %d failed\n", passes, fails);
  return fails;
}
