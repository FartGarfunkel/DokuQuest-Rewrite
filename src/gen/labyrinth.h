// gen/labyrinth.h — the Labyrinth of terrain version 28 (gen/structures_labyrinth.cpp): its measures, and a plain
// view of a plan's maze for tests and tools (which cells are passage, room or stair, which sides are open).
#pragma once
#include "gen/structures.h"

namespace dq {

inline constexpr int LABY_CELL = 4;      // a cell every 4 blocks: 3 open, 1 wall
inline constexpr int LABY_LEVEL_H = 6;   // a level every 6: a floor, 4 clear, a ceiling

struct LabyrinthView {
  int cells = 0, levels = 0;             // cells a side; levels (0 = the top one, under the Gate)
  int ox = 0, oz = 0, yTop = 0;          // the grid's north-west corner (world x, z); the top level's floor (band y)
  int gateI = -1, gateJ = -1, gateY = 0; // the Gate's north-west cell on level 0; the ground it stands on
  int heartI = -1, heartJ = -1;          // the Heart's middle cell (on the lowest level)
  int rooms = 0;
  // per level, per cell (j * cells + i): kind 0 none, 1 passage, 2 room, 3 stair, 4 the upper half of the Heart; open: bit d set = a way through on
  // side d (0 north, 1 east, 2 south, 3 west); find: 0 nothing, 1 a shrine or grave, 2 something to take
  std::vector<std::vector<u8>> kind, open, find;
  struct Stair { int upper, headI, headJ, bodyI, bodyJ; };   // joins level `upper` and the one under it at the head cell
  std::vector<Stair> stairs;
  std::vector<std::array<int, 2>> drops;                      // the Drop: level 0 down to level 1 (one way)
};

bool labyrinthPlan28(const TerrainQuery& t, int x, int z, Mulberry32& rnd, StructurePlan& S);
void labyrinthBuild28(ChunkWriter& w, const StructurePlan& S);
bool labyrinthIs28(const StructurePlan& S);
bool labyrinthTreeOff(const StructurePlan& S, int x, int z);
LabyrinthView labyrinthView(const StructurePlan& S);

} // namespace dq
