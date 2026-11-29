// gen/citadel.h — the Nether fortress of terrain version 28 (gen/structures_citadel.cpp): its entry points and a
// plain view of a plan for tests and tools (what stands where, what joins what).
#pragma once
#include "gen/structures.h"

namespace dq {

inline constexpr int CITADEL_GRID = 28;   // a node of the web every 28 blocks

struct CitadelView {
  int deckY = 0;                           // the level of every deck and ground floor (band y)
  struct Node { int x, z, half; const char* kind; u8 links; };   // kind: keep, tower, hall, wart, cage, lookout, crossing
  struct Edge { int a, b; bool gallery; };                       // gallery: roofed (the castle side); else an open bridge
  std::vector<Node> nodes;
  std::vector<Edge> edges;
};

bool fortressPlan28(const TerrainQuery& t, int x, int z, Mulberry32& rnd, StructurePlan& S);
void fortressBuild28(ChunkWriter& w, const StructurePlan& S);
bool fortressIs28(const StructurePlan& S);
CitadelView citadelView(const StructurePlan& S);

} // namespace dq
