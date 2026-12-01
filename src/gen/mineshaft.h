// gen/mineshaft.h — a mineshaft's plan (gen/structures_places.cpp builds its levels' corridors, halls, rooms and
// the way in; gen/structures_mine28.cpp adds what terrain version 28 brought: the lower workings and the winze down
// to them, cave-ins, working faces with ore in the rock, timber by the land).
#pragma once
#include "gen/structures_common.h"

namespace dq {

struct MineSeg { int x, z, ex, ez, dir, x0, x1, z0, z1; bool chest, spider; };
struct MineCaveIn { int x, y, z; bool alongX; int len, lane; };         // a stretch of corridor the roof came down on
struct MineFace { int x, y, z, dir; int level; };                        // a dead end's working face: the rock beyond it
struct MineExt {
  std::vector<MineSeg> segs;
  int x, z, sp[3];
  int pal = 0;
  int atriumX = 0, atriumZ = 0;
  bool atrium = false;
  int corridorH = 4;
  int atriumH = 14;
  // ---- terrain 28 ----
  int wood = 0;                              // timber by the land: 0 as the palette says, 1 acacia (dry lands), 2 dark oak (the lower workings)
  std::shared_ptr<MineExt> lower;            // the lower workings: their own corridors, a level below
  int lowerY = 0;                            // their floor (band y)
  bool winze = false; int wzX = 0, wzZ = 0, wzDir = 0;   // the stair down to them: its newel, the side its first step is on
  std::vector<MineCaveIn> caveIns;
  std::vector<MineFace> faces;
  bool ore = false;                          // deep enough for the richer ores
};

// corridors branching out from (sx, sz): the same walk for every level (the upper level's is the original's, random for random)
void mineGrow(std::vector<MineSeg>& segs, Mulberry32& rnd, int ox, int oz, int sx, int sz, int dir0, int wantSegs, int LIM);
// one level's corridors, supports, rails, halls and side rooms at floor y; `top`: with the way in, the atrium and the cage
void mineBuildLevel(SP& P, const StructurePlan& S, const MineExt& M, int y, bool top);
// terrain 28 (gen/structures_mine28.cpp)
void minePlan28(const TerrainQuery& t, Mulberry32& rnd, StructurePlan& S, MineExt& M, const TerrainColumn& c);
void mineBuild28(SP& P, const StructurePlan& S, const MineExt& M);

struct MineshaftView {
  int levels = 1, y = 0, lowerY = 0, segs = 0, lowerSegs = 0, caveIns = 0, faces = 0, wood = 0;
  int x = 0, z = 0; bool winze = false; int wzX = 0, wzZ = 0;
  std::vector<std::array<int, 3>> cells;     // every corridor's two ends (x, the level a walker's feet are at, z): places to walk to
  std::vector<std::array<int, 4>> faceAt;    // the working faces: the dead end (x, y, z) and the side the rock is on
};
MineshaftView mineshaftView(const StructurePlan& S);

} // namespace dq
