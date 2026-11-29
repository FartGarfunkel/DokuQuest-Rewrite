// tools/structures_checks.h — what tools/test_structures.cpp checks every built place with: a Site (one band of a
// world, its chunks generated as they are asked for), a Walker (where someone on foot can get to from a start: a step
// up, a step along, a drop of up to three, swimming), and the Holdings of a place (its chests, cages and what is in them).
#pragma once
#include "core/registry.h"
#include "gen/structures_api.h"
#include "world/dims.h"
#include <deque>
#include <map>
#include <memory>
#include <string>
#include <unordered_set>

namespace dq {

struct Site {
  WorldGenOptions opts; std::unique_ptr<WorldGen> g; int dim; DimGenerator* dg = nullptr;
  std::map<std::pair<int, int>, std::unique_ptr<Chunk>> chunks;
  Site(i32 seed, int ver, int dim, bool smooth = false) : dim(dim) {
    opts.seed = seed; opts.genVersion = ver; opts.smooth = smooth;
    g = std::make_unique<WorldGen>(opts); dg = g->forDim(dim);
  }
  const StructurePlan* nearest(const char* kind, int x = 0, int z = 0, int reach = 6) const { return locateStructure(*g, dim, kind, x, z, reach); }
  const Chunk& chunk(int cx, int cz) {
    auto& c = chunks[{cx, cz}];
    if (!c) { c = std::make_unique<Chunk>(dim, cx, cz); if (opts.smooth) dg->generateChunk(*c); else dg->generate(*c); }
    return *c;
  }
  BlockId at(int x, int y, int z) { return y < 0 || y >= DIM_H ? AIR : chunk(x >> 4, z >> 4).get(x & 15, y, z & 15); }
  u8 meta(int x, int y, int z) { return y < 0 || y >= DIM_H ? 0 : chunk(x >> 4, z >> 4).getMeta(x & 15, y, z & 15); }
  const std::string& key(int x, int y, int z) { return reg().block(at(x, y, z)).key; }
  bool is(int x, int y, int z, const char* k) { return key(x, y, z) == k; }
  bool liquid(int x, int y, int z) { return reg().tLiquid[at(x, y, z)]; }
  bool solid(int x, int y, int z) { const BlockId b = at(x, y, z); return reg().tSolid[b] && !reg().tLiquid[b]; }
};

// Someone on foot: stands where two blocks are clear over something solid (or in water); steps to a neighbour column
// level, one up (a jump or a stair), or down a drop of up to three; climbs ladders, chains and scaffolding.
struct Walker {
  Site& S; int x0, y0, z0, x1, y1, z1;
  std::unordered_set<u64> seen; std::deque<std::array<int, 3>> q;
  Walker(Site& s, int x0, int y0, int z0, int x1, int y1, int z1) : S(s), x0(x0), y0(y0), z0(z0), x1(x1), y1(y1), z1(z1) {}
  static u64 k(int x, int y, int z) { return ((u64)(u32)(x + 0x80000) << 40) | ((u64)(u32)(z + 0x80000) << 16) | (u32)(y & 0xFFFF); }
  // (carpets, plates and what lies of a fallen traveller are stepped over; doors open)
  bool clear(int x, int y, int z) {
    const BlockId b = S.at(x, y, z); if (!reg().tSolid[b]) return true;
    const BlockDef& d = reg().block(b);
    return d.has("climb") || d.has("door") || d.key.find("carpet") != std::string::npos || d.key.find("pressure_plate") != std::string::npos || d.key.rfind("remains_", 0) == 0;
  }
  bool climb(int x, int y, int z) { return reg().block(S.at(x, y, z)).has("climb"); }
  bool stand(int x, int y, int z) {
    if (x < x0 || x > x1 || z < z0 || z > z1 || y < y0 || y > y1) return false;
    if (!clear(x, y, z) || !clear(x, y + 1, z)) return false;
    return S.solid(x, y - 1, z) || S.liquid(x, y, z) || S.liquid(x, y - 1, z) || climb(x, y, z) || climb(x, y - 1, z);
  }
  bool start(int x, int y, int z) { if (!stand(x, y, z)) return false; if (seen.insert(k(x, y, z)).second) q.push_back({x, y, z}); return true; }
  void go(int x, int y, int z) { if (stand(x, y, z) && seen.insert(k(x, y, z)).second) q.push_back({x, y, z}); }
  void run() {
    while (!q.empty()) {
      const auto [x, y, z] = q.front(); q.pop_front();
      const bool water = S.liquid(x, y, z), rungs = climb(x, y, z) || climb(x, y + 1, z);
      if (water || rungs) go(x, y + 1, z);
      if (climb(x, y - 1, z) || S.liquid(x, y - 1, z)) go(x, y - 1, z);
      for (int d = 0; d < 4; d++) {
        const int nx = x + DIRX[d], nz = z + DIRZ[d];
        go(nx, y, nz);
        if (clear(x, y + 2, z)) go(nx, y + 1, nz);
        if (clear(nx, y, nz) && clear(nx, y + 1, nz)) for (int dy = 1; dy <= 3; dy++) { if (!clear(nx, y - dy, nz)) break; go(nx, y - dy, nz); }
      }
    }
  }
  bool reached(int x, int y, int z) const { return seen.count(k(x, y, z)) != 0; }
  bool reachedNear(int x, int y, int z, int r) const {
    for (int dy = -1; dy <= 1; dy++) for (int dz = -r; dz <= r; dz++) for (int dx = -r; dx <= r; dx++) if (reached(x + dx, y + dy, z + dz)) return true;
    return false;
  }
  size_t count() const { return seen.size(); }
};

// Two chunks the same: every block and meta, every block entity — but for the quality stamped on a tool or a piece of
// armour in a chest, which the game rolls afresh each time a chest is filled (core/tool_parts.cpp stampGearQuality; so it
// was before terrain 28 too).
inline std::string noQuality(std::string d) {
  for (size_t k; (k = d.find("\"qual\":\"")) != std::string::npos;) { const size_t e = d.find('"', k + 8); d.erase(k, e == std::string::npos ? std::string::npos : e - k + 1); }
  return d;
}
inline bool sameChunk(const Chunk& a, const Chunk& b) {
  for (int y = 0; y < DIM_H; y++) for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) if (a.get(x, y, z) != b.get(x, y, z) || a.getMeta(x, y, z) != b.getMeta(x, y, z)) return false;
  if (a.blockEntities.size() != b.blockEntities.size()) return false;
  for (const auto& [i, e] : a.blockEntities) { auto it = b.blockEntities.find(i); if (it == b.blockEntities.end() || noQuality(it->second.dump()) != noQuality(e.dump())) return false; }
  return true;
}

struct Holdings {
  std::map<std::string, int> chests;   // by loot table ("s:maze", "d:rare"...)
  int spawners = 0, badItems = 0, badSlots = 0, badMobs = 0, torn = 0, items = 0;
  std::map<std::string, int> mobs;
};
// every chest, barrel and cage in the chunks a plan's footprint crosses (within its footprint)
inline Holdings holdingsOf(Site& A, const StructurePlan& S) {
  Holdings H;
  for (int cz = S.z0 >> 4; cz <= S.z1 >> 4; cz++) for (int cx = S.x0 >> 4; cx <= S.x1 >> 4; cx++) {
    const Chunk& c = A.chunk(cx, cz);
    for (const auto& [i, e] : c.blockEntities) {
      const int lx = i & 15, lz = (i >> 4) & 15, y = i >> 8, x = cx * 16 + lx, z = cz * 16 + lz;
      if (x < S.x0 || x > S.x1 || z < S.z0 || z > S.z1 || !e.is_object()) continue;
      if (e.value("dungeon", false)) continue;   // (a classic monster room that happens to lie here: not this place's)
      const std::string type = e.value("type", "");
      const std::string& bk = reg().block(c.get(lx, y, lz)).key;
      if (type == "chest") {
        if (bk != "chest" && bk != "barrel" && !reg().block(c.get(lx, y, lz)).has("container")) { H.torn++; if (getenv("DQ_TEST_VERBOSE")) printf("     torn chest at %d %d %d: block %s, %s\n", x, y, z, bk.c_str(), e.value("lk", "").c_str()); }
        H.chests[e.value("lk", "")]++;
        if (!e.contains("items") || !e["items"].is_array() || e["items"].size() != 27) { H.badSlots++; continue; }
        for (const auto& s : e["items"]) {
          if (s.is_null()) continue;
          H.items++;
          if (!s.is_object() || !s.contains("id") || !s["id"].is_string() || (!reg().item(s["id"].get<std::string>()) && s["id"].get<std::string>().rfind("lore_", 0) != 0) || s.value("n", 1) < 1) { H.badItems++; if (getenv("DQ_TEST_VERBOSE")) printf("     bad item %s\n", s.dump().c_str()); }
        }
      } else if (type == "spawner") {
        if (bk != "monster_spawner") { H.torn++; if (getenv("DQ_TEST_VERBOSE")) printf("     torn cage at %d %d %d: block %s, %s\n", x, y, z, bk.c_str(), e.dump().c_str()); }
        H.spawners++;
        const std::string mob = e.value("mob", "");
        H.mobs[mob]++;
        if (!reg().mobs.is_object() || !reg().mobs.contains(mob)) H.badMobs++;
      } else if (type == "dispenser") {
        if (bk != "dispenser") H.torn++;
      }
    }
  }
  return H;
}

// the cages a plan lists (data.spawners: where the creatures workstream looks) against the cages really built
inline int listedCagesMissing(Site& A, const StructurePlan& S) {
  int missing = 0;
  if (!S.data.is_object() || !S.data.contains("spawners") || !S.data["spawners"].is_array()) return 0;
  for (const auto& sp : S.data["spawners"]) {
    const json& at = sp["at"];
    if (!A.is(at[0].get<int>(), at[1].get<int>(), at[2].get<int>(), "monster_spawner")) missing++;
  }
  return missing;
}

// is the column under (x, top, z) built down to the rock: nothing but solid from `top` to the first block that is not `brick`?
inline bool seated(Site& A, int x, int top, int z, const char* brick, int maxDrop = 120) {
  for (int y = top; y > std::max(4, top - maxDrop); y--) {
    if (!A.solid(x, y, z)) return false;
    if (A.key(x, y, z).find(brick) == std::string::npos) return true;
  }
  return true;
}

} // namespace dq
