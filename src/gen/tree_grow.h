// gen/tree_grow.h — trees grown, not stamped: a trunk that tapers and leans as it climbs, limbs out of it at the species'
// angles, smaller limbs out of those, and leafy crowns round their ends, laid into cells: branch cells (each with its
// thickness: the dynamic trees' branch blocks, sim/dyntree.h) and leaf cells. Every species' settings are in
// data/tree_species.json (crown: round, spread, cone, column, weep, palm, umbrella, helix). Mushrooms and fungi aren't
// grown this way: they keep their own shapes.
#pragma once
#include "common/common.h"
#include <string>
#include <vector>

namespace dq {

constexpr int TREE_REACH = 7;    // no part of a grown tree is further than this from its trunk's foot (x, z)
constexpr int TREE_HEIGHT = 34;  // nor higher than this over it

struct TreeSpecies {
  std::string key, branch, leaves, crown = "round";
  float trunkMin = 5, trunkMax = 7;      // trunk height (blocks) at size 1
  float girthMin = 0.3f, girthMax = 0.4f;   // trunk radius at the foot (blocks) at size 1
  float taper = 0.5f;                    // radius at the top over radius at the foot
  float curve = 0.15f;                   // how much the trunk and limbs bend as they go
  float crownStart = 0.55f;              // where the limbs start, up the trunk
  int limbMin = 3, limbMax = 5;          // limbs out of the trunk
  float limbAngle = 50;                  // degrees from upright
  float limbLen = 0.45f;                 // limb length over trunk height
  int depth = 2;                         // limbs out of limbs
  float leafRadius = 2.2f;               // a leaf cluster's radius at a limb's end (blocks)
  float leafDensity = 0.85f;             // how full a cluster is
};

struct TreeCell { ivec3 at; bool leaf = false; u8 radius = 0; };   // at: from the trunk's foot (its first wood cell); radius 1..8: eighths of half a block

const TreeSpecies* treeSpecies(const std::string& key);
std::vector<std::string> treeSpeciesKeys();
// size 0 small, 1 grown, 2 great; cells in a fixed order for a seed (a guest grows the same tree)
void growTree(const TreeSpecies& sp, u32 seed, int size, std::vector<TreeCell>& out);

} // namespace dq
