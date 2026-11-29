// gen/tree_grow.cpp — growing a tree into cells (gen/tree_grow.h)
#include "gen/tree_grow.h"
#include "common/fs.h"
#include "core/registry.h"
#include "sim/dyntree.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <mutex>
#include <tuple>

namespace dq {

namespace {
std::map<std::string, TreeSpecies>& table() {
  static std::map<std::string, TreeSpecies> t;
  static std::once_flag once;
  std::call_once(once, [] {
    auto j = readJson(dataDir() / "tree_species.json");
    if (!j || !j->is_object()) return;
    for (auto& [k, v] : j->items()) {
      if (!v.is_object()) continue;
      TreeSpecies s; s.key = k;
      s.branch = v.value("branch", std::string("oak_branch")); s.leaves = v.value("leaves", std::string("leaves")); s.crown = v.value("crown", std::string("round"));
      auto pair = [&](const char* n, float& a, float& b) { if (v.contains(n) && v[n].is_array() && v[n].size() == 2) { a = v[n][0].get<float>(); b = v[n][1].get<float>(); } };
      pair("trunk", s.trunkMin, s.trunkMax); pair("girth", s.girthMin, s.girthMax);
      if (v.contains("limbs") && v["limbs"].is_array() && v["limbs"].size() == 2) { s.limbMin = v["limbs"][0].get<int>(); s.limbMax = v["limbs"][1].get<int>(); }
      s.taper = v.value("taper", s.taper); s.curve = v.value("curve", s.curve); s.crownStart = v.value("crownStart", s.crownStart);
      s.limbAngle = v.value("limbAngle", s.limbAngle); s.limbLen = v.value("limbLen", s.limbLen); s.depth = v.value("depth", s.depth);
      s.leafRadius = v.value("leafRadius", s.leafRadius); s.leafDensity = v.value("leafDensity", s.leafDensity);
      t[k] = s;
    }
  });
  return t;
}

struct Rng {
  u32 s;
  u32 next() { s += 0x9E3779B9u; u32 z = s; z = (z ^ (z >> 16)) * 0x85EBCA6Bu; z = (z ^ (z >> 13)) * 0xC2B2AE35u; return z ^ (z >> 16); }
  float f() { return (next() >> 8) * (1.f / 16777216.f); }
  float range(float a, float b) { return a + (b - a) * f(); }
};

struct Grower {
  const TreeSpecies& sp; Rng r; int size; int reach = TREE_REACH; bool round = true;
  std::map<std::tuple<int, int, int>, TreeCell> cells;
  float lim = reach + 0.49f;
  bool inReach(vec3 p) const { return std::fabs(p.x - 0.5f) <= lim - 0.5f && std::fabs(p.z - 0.5f) <= lim - 0.5f && p.y < TREE_HEIGHT; }
  void woodAt(int x, int y, int z, u8 rad) {
    if (std::max(std::abs(x), std::abs(z)) > reach || y < 0 || y > TREE_HEIGHT) return;
    auto& c = cells[{x, y, z}];
    c.at = ivec3(x, y, z); c.leaf = false; c.radius = std::max(c.radius, rad);
  }
  // wood along a straight piece, its radius going from ra to rb (thick ones fill the cells round them)
  void segment(vec3 a, vec3 b, float ra, float rb) {
    const float len = glm::length(b - a);
    const int n = std::max(1, (int)std::ceil(len / 0.25f));
    for (int i = 0; i <= n; i++) {
      const float t = (float)i / n; const vec3 p = a + (b - a) * t; const float rad = ra + (rb - ra) * t;
      // (terrain 28: no thicker than its own cell, so the wood is drawn round — a trunk spread over the cells round it was
      // drawn as square blocks of wood. Terrain 27 keeps its trees as they grew: spread, whole blocks round a thick one)
      const u8 r8 = (u8)std::clamp((int)std::lround(rad * 16.f), 1, round ? 7 : 8);
      const int cx = (int)std::floor(p.x), cy = (int)std::floor(p.y), cz = (int)std::floor(p.z);
      woodAt(cx, cy, cz, r8);
      if (!round && rad > 0.55f) {   // (terrain 27) a thick trunk: the cells whose middles it covers
        const int k = (int)std::ceil(rad);
        for (int dz = -k; dz <= k; dz++) for (int dx = -k; dx <= k; dx++) {
          if (!dx && !dz) continue;
          const float ex = cx + dx + 0.5f - p.x, ez = cz + dz + 0.5f - p.z;
          if (ex * ex + ez * ez <= rad * rad) woodAt(cx + dx, cy, cz + dz, 8);
        }
      }
    }
  }
  void leafBall(vec3 c, float rad, vec3 squash) {
    rad = std::clamp(rad, 1.f, 3.f);
    const int k = (int)std::ceil(rad + 0.5f);
    const int cx = (int)std::floor(c.x), cy = (int)std::floor(c.y), cz = (int)std::floor(c.z);
    for (int dy = -k; dy <= k; dy++) for (int dz = -k; dz <= k; dz++) for (int dx = -k; dx <= k; dx++) {
      const int x = cx + dx, y = cy + dy, z = cz + dz;
      if (std::max(std::abs(x), std::abs(z)) > reach || y < 1 || y > TREE_HEIGHT) continue;
      const vec3 d = (vec3(x, y, z) + vec3(0.5f) - c) * squash;
      const float dist = glm::length(d);
      if (dist > rad) continue;
      if (dist > rad * 0.55f && r.f() > sp.leafDensity) continue;   // (the edge thinner)
      auto it = cells.find({x, y, z});
      if (it != cells.end()) continue;   // (wood stays wood)
      TreeCell t; t.at = ivec3(x, y, z); t.leaf = true;
      cells[{x, y, z}] = t;
    }
  }
  vec3 bend(vec3 dir, float amount) {
    dir += vec3(r.range(-1, 1), r.range(-0.4f, 0.4f), r.range(-1, 1)) * amount;
    return glm::normalize(dir);
  }
  // a limb: from p along dir, length len, radius from rad down; limbs out of it while depth lasts, leaves at its end
  void limb(vec3 p, vec3 dir, float len, float rad, int depth) {
    const float step = 0.5f; const int n = std::max(1, (int)std::round(len / step));
    const float endRad = std::max(0.06f, rad * 0.35f);
    vec3 q = p; bool branched = false;
    for (int i = 0; i < n; i++) {
      vec3 d2 = bend(dir, sp.curve * 0.6f);
      if (sp.crown == "weep" || sp.crown == "spread") d2.y -= 0.04f * i / n;
      dir = glm::normalize(d2);
      const vec3 nq = q + dir * step;
      if (!inReach(nq)) break;
      const float ra = rad + (endRad - rad) * i / n, rb = rad + (endRad - rad) * (i + 1) / n;
      segment(q, nq, ra, rb);
      q = nq;
      if (depth > 0 && !branched && i >= n * 0.55f) {   // limbs out of this one, past its middle
        branched = true;
        const int k = 2 + (r.f() < 0.4f ? 1 : 0);
        for (int j = 0; j < k; j++) {
          const float a = (j - (k - 1) * 0.5f) * 0.9f + r.range(-0.3f, 0.3f);
          const vec3 side = glm::normalize(vec3(-dir.z, 0.f, dir.x) + vec3(0, 1e-4f, 0));
          vec3 nd = glm::normalize(dir * std::cos(a) + side * std::sin(a) + vec3(0, 0.25f, 0));
          limb(q, nd, len * 0.45f, rb * 0.7f, depth - 1);
        }
      }
    }
    leafEnd(q);
  }
  void leafEnd(vec3 q) {
    const float sz = size == 0 ? 0.8f : size == 2 ? 1.15f : 1.f;
    const float rr = sp.leafRadius * sz * r.range(0.85f, 1.15f);
    if (sp.crown == "spread") leafBall(q + vec3(0, 0.4f, 0), rr, vec3(1, 2.0f, 1));
    else if (sp.crown == "column") leafBall(q, rr, vec3(1.3f, 0.6f, 1.3f));
    else if (sp.crown == "umbrella") leafBall(q + vec3(0, 0.3f, 0), rr, vec3(1, 3.f, 1));
    else if (sp.crown == "weep") {
      leafBall(q, rr * 0.8f, vec3(1, 1, 1));
      const int hang = 1 + (int)(r.f() * 2.99f);   // (strands hanging from it, never more than three under its wood)
      for (int s = 0; s < 3; s++) {
        const int x = (int)std::floor(q.x) + (s - 1) * (r.f() < 0.5f ? 1 : -1), z = (int)std::floor(q.z) + (r.f() < 0.5f ? 1 : -1);
        if (std::max(std::abs(x), std::abs(z)) > reach) continue;
        for (int h = 1; h <= hang; h++) {
          const int y = (int)std::floor(q.y) - h;
          if (y < 1 || cells.count({x, y, z})) break;
          TreeCell t; t.at = ivec3(x, y, z); t.leaf = true; cells[{x, y, z}] = t;
        }
      }
    }
    else leafBall(q, rr, vec3(1, 1.15f, 1));
  }
  void grow() {
    const float sc = size == 0 ? 0.6f : size == 2 ? 1.35f : 1.f;
    const float H = r.range(sp.trunkMin, sp.trunkMax) * sc;
    const float R0 = r.range(sp.girthMin, sp.girthMax) * (size == 0 ? 0.75f : size == 2 ? 1.3f : 1.f);
    // the trunk: up, leaning a little as it goes (a palm's leans more, a helix's winds)
    vec3 p(0.5f, 0.f, 0.5f), dir(0, 1, 0);
    std::vector<std::pair<vec3, float>> path;   // points up the trunk and their radii
    const float step = 0.5f; const int n = std::max(2, (int)std::round(H / step));
    float spin = r.range(0.f, 6.283f);
    for (int i = 0; i < n; i++) {
      const float t = (float)i / n, rad = R0 * (1 - (1 - sp.taper) * t);
      path.push_back({p, rad});
      if (sp.crown == "helix") { spin += 0.6f; dir = glm::normalize(vec3(std::cos(spin) * 0.6f, 1.f, std::sin(spin) * 0.6f)); }
      else { dir = bend(dir, sp.curve * (sp.crown == "palm" ? 0.5f : 0.25f)); if (dir.y < 0.78f) dir = glm::normalize(vec3(dir.x, 0.78f, dir.z)); }
      vec3 nq = p + dir * step;
      nq.x = std::clamp(nq.x, -(reach - 2.f) + 0.5f, reach - 2.f + 0.5f); nq.z = std::clamp(nq.z, -(reach - 2.f) + 0.5f, reach - 2.f + 0.5f);
      segment(p, nq, rad, R0 * (1 - (1 - sp.taper) * (i + 1.f) / n));
      p = nq;
    }
    const vec3 top = p; const float topR = R0 * sp.taper;
    if (sp.crown == "palm") {   // fronds from the top, out and drooping
      const int k = 6 + (int)(r.f() * 3);
      for (int j = 0; j < k; j++) {
        const float a = j * 6.283f / k + r.range(-0.2f, 0.2f);
        vec3 q = top;
        for (int s = 1; s <= 3; s++) {   // (within three of the top's wood)
          q += vec3(std::cos(a), s <= 1 ? 0.35f : -0.45f, std::sin(a)) * 0.85f;
          const int x = (int)std::floor(q.x), y = (int)std::floor(q.y), z = (int)std::floor(q.z);
          if (std::max(std::abs(x), std::abs(z)) > reach || y < 1 || cells.count({x, y, z})) continue;
          TreeCell t; t.at = ivec3(x, y, z); t.leaf = true; cells[{x, y, z}] = t;
        }
      }
      leafBall(top + vec3(0, 0.5f, 0), 1.2f, vec3(1, 1.5f, 1));
      return;
    }
    // limbs
    const int limbs = sp.limbMin + (int)(r.f() * (sp.limbMax - sp.limbMin + 1));
    const float golden = 2.39996f; float az = r.range(0.f, 6.283f);
    if (sp.crown == "cone") {   // whorls up the trunk, longest at the bottom
      const int startI = std::max(1, (int)(path.size() * sp.crownStart));
      for (size_t i = startI; i < path.size(); i += 3) {
        const float t = (float)(i - startI) / std::max<size_t>(1, path.size() - startI);
        const float L = sp.limbLen * H * (1 - t * 0.8f);
        for (int j = 0; j < limbs; j++) {
          az += golden;
          const float el = glm::radians(sp.limbAngle + r.range(-8.f, 8.f));
          const vec3 d(std::cos(az) * std::sin(el), std::cos(el), std::sin(az) * std::sin(el));
          limb(path[i].first, d, std::max(0.8f, L), path[i].second * 0.55f, 0);
        }
      }
      leafBall(top + vec3(0, 0.6f, 0), 1.4f * (size == 2 ? 1.2f : 1.f), vec3(1.2f, 0.8f, 1.2f));
      return;
    }
    const int startI = std::clamp((int)(path.size() * sp.crownStart), 1, (int)path.size() - 1);
    for (int j = 0; j < limbs; j++) {
      az += golden;
      const int at = startI + (int)((path.size() - 1 - startI) * (limbs > 1 ? (float)j / (limbs - 1) : 1.f) * r.range(0.7f, 1.f));
      const auto& base = path[std::clamp(at, 0, (int)path.size() - 1)];
      const float el = glm::radians(sp.limbAngle + r.range(-10.f, 10.f));
      const vec3 d(std::cos(az) * std::sin(el), std::cos(el), std::sin(az) * std::sin(el));
      limb(base.first, d, sp.limbLen * H * r.range(0.8f, 1.1f), std::max(0.08f, base.second * 0.6f), sp.depth);
    }
    // the top keeps going a little, into leaves
    limb(top, glm::normalize(dir + vec3(0, 0.5f, 0)), std::max(0.8f, H * 0.15f), topR, 0);
  }
};
}  // namespace

const TreeSpecies* treeSpecies(const std::string& key) {
  auto& t = table(); auto it = t.find(key);
  return it == t.end() ? nullptr : &it->second;
}
std::vector<std::string> treeSpeciesKeys() { std::vector<std::string> v; for (auto& [k, s] : table()) v.push_back(k); return v; }

void growTree(const TreeSpecies& sp, u32 seed, int size, std::vector<TreeCell>& out, int reach, bool round) {
  Grower g{sp, Rng{seed * 2654435761u + 0x7F4A7C15u}, std::clamp(size, 0, 2), std::clamp(reach, 2, TREE_REACH), round};
  g.grow();
  out.clear(); out.reserve(g.cells.size());
  for (auto& [k, c] : g.cells) out.push_back(c);
}

void grownTreeBlocks(const TreeSpecies& sp, u32 seed, int size, std::vector<GrownBlock>& out, int reach, BlockId leaves, bool bare, bool round) {
  out.clear();
  const Registry& R = reg();
  const BlockId wood = R.blockId(sp.branch), leaf = leaves ? leaves : R.blockId(sp.leaves);
  if (!wood) return;
  std::vector<TreeCell> cells; growTree(sp, seed, size, cells, reach, round);
  for (const TreeCell& c : cells) if (!c.leaf) out.push_back({c.at, wood, branchMeta(c.radius), false});
  if (bare || !leaf) return;
  for (const TreeCell& c : cells) if (c.leaf) out.push_back({c.at, leaf, 0, true});
}

const TreeSpecies* speciesForBranch(BlockId branch, BlockId leaves) {
  const Registry& R = reg();
  if (!branch) return nullptr;
  const std::string& bk = R.block(branch).key, lk = leaves ? R.block(leaves).key : std::string();
  const TreeSpecies* any = nullptr;
  for (auto& [k, s] : table()) {
    if (s.branch != bk) continue;
    if (s.leaves == lk) return &s;
    if (!any) any = &s;
  }
  return any;
}

} // namespace dq
