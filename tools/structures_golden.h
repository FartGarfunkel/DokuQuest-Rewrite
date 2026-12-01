// tools/structures_golden.h — a fingerprint of a built place as an older terrain version generates it: the blocks, their
// metas and the block entities of the chunks round its middle. tools/test_structures.cpp holds the fingerprints taken
// from the game as it was before terrain 28, so a world made before keeps its places block for block.
#pragma once
#include "gen/structures_api.h"
#include "core/registry.h"
#include "world/dims.h"
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace dq {

inline u64 goldenChunkHash(const Chunk& c, u64 h = 1469598103934665603ull) {
  auto mix = [&](u64 v) { h = (h ^ v) * 1099511628211ull; };
  for (int y = 0; y < DIM_H; y++) for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) {
    const BlockId id = c.get(x, y, z);
    if (id == AIR) continue;
    mix((u64)colIdx(x, y, z)); for (char ch : reg().block(id).key) mix((u8)ch); mix(c.getMeta(x, y, z));
  }
  std::vector<int> keys; for (auto& [k, v] : c.blockEntities) keys.push_back(k);
  std::sort(keys.begin(), keys.end());
  for (int k : keys) { mix((u64)k); for (char ch : c.blockEntities.at(k).dump()) mix((u8)ch); }
  return h;
}

// "<kind> <layout> <x0> <z0> <x1> <z1> <y> <hash>" for the nearest place of a kind to the origin ("" = none within reach)
inline std::string goldenLine(i32 seed, int ver, int layout, int dim, const char* kind) {
  setWorldLayout(layout, 4);
  WorldGenOptions o; o.seed = seed; o.genVersion = ver; WorldGen g(o);
  const StructurePlan* S = locateStructure(g, dim, kind, 0, 0, 6);
  if (!S) return "";
  const int ccx = ((S->x0 + S->x1) / 2) >> 4, ccz = ((S->z0 + S->z1) / 2) >> 4;
  u64 h = 1469598103934665603ull;
  for (int cz = ccz - 2; cz <= ccz + 2; cz++) for (int cx = ccx - 2; cx <= ccx + 2; cx++) {
    if (cx * 16 + 15 < S->x0 || cx * 16 > S->x1 || cz * 16 + 15 < S->z0 || cz * 16 > S->z1) continue;
    Chunk ch(dim, cx, cz); g.forDim(dim)->generate(ch);
    h = goldenChunkHash(ch, h);
  }
  char buf[256];
  snprintf(buf, sizeof buf, "%s %d %d %d %d %d %d %016llx", kind, layout, S->x0, S->z0, S->x1, S->z1, S->y, (unsigned long long)h);
  return buf;
}

struct GoldenSite { int layout, dim; const char* kind; };
inline const std::vector<GoldenSite>& goldenSites() {
  static const std::vector<GoldenSite> v = {
    {1, DIM_OVERWORLD, "labyrinth"}, {1, DIM_OVERWORLD, "mineshaft"}, {1, DIM_OVERWORLD, "dungeon"}, {1, DIM_NETHER, "nether_fortress"},
    {1, DIM_OVERWORLD, "ruin"}, {1, DIM_OVERWORLD, "tower"},
    {2, DIM_OVERWORLD, "labyrinth"}, {2, DIM_OVERWORLD, "mineshaft_deep"}, {2, DIM_OVERWORLD, "dungeon"}, {2, DIM_NETHER, "nether_fortress"},
  };
  return v;
}

} // namespace dq
