// gen/scatter.h — placement: where a world's things stand (docs/superpowers/specs/2026-12-01-procgen-design.md, step 5;
// docs/research/PROCGEN_OPEN_SPACE_NOTES.md 3.2-3.3, PROCGEN_SIDE_ON_NOTES.md 3.1). Things are scattered by rules, never
// placed by hand, in one of three styles:
//   everywhere  an even cover (grass, pebbles): a density per square block;
//   patches     soft-edged patches from a noise (woods, drifts of flowers, rock clumps): coverage is the share of the land
//               they cover, and a second "type noise" picks the variant, so variants come in groves, not salt and pepper;
//   grid        one cluster in a cell of a grid every N blocks (fuel crystals every ~140, rare finds every ~600), jittered.
// Each entry of an object list also says how thick it grows on flat ground and on slopes, the steepest ground it takes,
// its height window over the sea, its scale ranges, how far it tilts and turns, whether it leans with the ground, its LOD
// distances, and how far out it's made. Positions come from hashing world cells (common/seeds.h), so a chunk's things come
// out the same in any order on any thread, a thing near a chunk's edge belongs to exactly one chunk, and every thing has an
// id that stays the same (a thing the player removed is kept as that id; nothing else is stored).
//
// An object list (data: the planet-life kits' lists; see scatterListFromJson):
//   {"key": "lush_full", "entries": [{"key": "plant/fern", "category": "detail", "style": "patches",
//     "density": 0.08, "slopeDensity": 0.03, "coverage": 0.4, "patch": 48, "typeSize": 30, "variants": 3,
//     "cell": 140, "cluster": [2, 5], "cellChance": 1, "spread": 5,
//     "maxSlope": 40, "height": [-1, 128], "scale": [0.8, 1.3], "heightScale": [1, 1.4], "tilt": 5, "turn": 180,
//     "align": false, "lod": [0, 15, 35, 45, 500], "radius": 6, "on": ["grass", "moss_block"]}]}
#pragma once
#include "common/common.h"
#include "common/fs.h"
#include <functional>
#include <string>
#include <vector>

namespace dq {

struct ScatterEntry {
  std::string key, category = "object";
  enum Style { EVERYWHERE, PATCHES, GRID } style = EVERYWHERE;
  double density = 0.02, slopeDensity = -1;          // per square block (slopeDensity < 0: the same as flat)
  double coverage = 0.5, patch = 64, typeSize = 40;  // patches
  int variants = 1;
  int cell = 140, clusterMin = 1, clusterMax = 3; double cellChance = 1, spread = 6;   // grid
  double maxSlope = 40, minHeight = -1, maxHeight = 128;   // degrees; over the sea
  double scaleMin = 1, scaleMax = 1, hScaleMin = 1, hScaleMax = 1, tilt = 5, turn = 180;
  bool align = false;
  float lod[5]{0, 20, 40, 60, 500};
  int radius = 6;                                    // chunks out it's made
  std::vector<std::string> on;                       // the ground it grows on (empty: any)
};
struct ScatterList { std::string key; std::vector<ScatterEntry> entries; };

struct ScatterThing {
  int entry = 0, variant = 0;
  vec3 pos{0};          // world: its foot on the ground
  float yaw = 0, scale = 1, heightScale = 1;
  vec3 up{0, 1, 0};     // its axis: straight up tilted a little, or the ground's normal when it leans with the ground
  u64 id = 0;           // the same every time (what a removal keeps)
};

// what the scatter asks of the ground: its height at a column (band-local or world y, as the caller likes), the top block's
// key there ("" when it doesn't matter), and the sea's level (-1 none)
struct ScatterGround {
  std::function<double(int x, int z)> height;
  std::function<std::string(int x, int z)> top;
  double seaLevel = -1;
};

bool scatterListFromJson(const json& j, ScatterList& out, std::string* why = nullptr);
// the things of a list in [x0, x0+w) x [z0, z0+d) (a chunk: x0 = cx*16, w = 16). densityMul: the world's flora level
void scatterArea(const ScatterList& L, u64 seed, int x0, int z0, int w, int d, const ScatterGround& g, std::vector<ScatterThing>& out, double densityMul = 1);
inline void scatterChunk(const ScatterList& L, u64 seed, int cx, int cz, const ScatterGround& g, std::vector<ScatterThing>& out, double densityMul = 1) {
  scatterArea(L, seed, cx * 16, cz * 16, 16, 16, g, out, densityMul);
}
// a world's ground for the scatter: its generator's column samples (gen/generator.h)
class DimGenerator;
ScatterGround scatterGroundOf(const DimGenerator& g, double seaLevel);

}  // namespace dq
