// sim/felled.h — spawning a felled tree (the "falling_tree" entity lives in sim/creature_entities.cpp).
#pragma once
#include "sim/entity.h"
#include "core/itemstack.h"
#include <array>
#include <vector>

namespace dq {
class Level;
// a felled tree tips over around its stump, then breaks up; its drops come down at the stump (where it was chopped)
struct FelledBlock { ivec3 p; BlockId id; u8 radius = 0; u8 meta = 0; };   // radius: a growing tree's branch's (sim/dyntree.h), 0 a whole block; meta: as it stood (a log's lie)
// a felled tree's blocks as they stand in the world (each branch with its thickness): its logs, then its leaves up to `cap` in all
std::vector<FelledBlock> felledBlocks(const class World& w, const std::vector<std::array<int, 4>>& logs, const std::vector<std::array<int, 4>>& leaves, size_t cap = 360);
Entity* spawnFallingTree(Level& lv, int realm, const std::vector<FelledBlock>& blocks, ivec3 stump, float dirYaw, const std::vector<ItemStack>& drops);
// the same from x,y,z,id records (sim/gameplay.h)
Entity* spawnFallingTree(Level& lv, int realm, const std::vector<std::array<int, 4>>& blocks, ivec3 pivot, float dirYaw, const std::vector<ItemStack>& drops);
class World;
// the whole tree a log belongs to: its logs, then the leaves round them (x,y,z,id); false = not one that falls
// (sim/controller.cpp: the player's felling and the village lumberjack's)
// a tree's wood (a log, a branch, a big mushroom's stem) and its crown (leaves, a big mushroom's cap, a fungus's wart)
bool fellTrunk(BlockId id);
bool fellCrown(BlockId id);
bool scanTreeAt(const World& w, int realm, int x, int y, int z, std::vector<std::array<int, 4>>& logs, std::vector<std::array<int, 4>>& leaves);
} // namespace dq
