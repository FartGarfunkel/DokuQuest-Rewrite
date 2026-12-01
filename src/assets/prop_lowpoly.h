// assets/prop_lowpoly.h — the game's low-poly props: fittings and machines drawn as low-poly models where their blocks
// stand (docs/superpowers/specs/2026-12-01-lowpoly-ships-design.md). Each is built from the low-poly kit's planes
// (assets/item_lowpoly_kit.h) in the item models' space: one block across, x and z -0.5..0.5, its foot at y = -0.5, its
// back toward -z (turned as the block is: tools/port/ship_kit_models.py). A block names its prop with "lowpoly": "<name>";
// its model is the item model "prop:<name>" (built on the item workers), drawn by render/prop_layer.cpp, and the block's
// own boxes are kept for standing on, bumping into and picking only.
#pragma once
#include "common/common.h"
#include <string>
#include <vector>

namespace dq {
struct TileSet;
struct VoxelModel;

bool propKey(const std::string& key);                  // "prop:<name>" with a builder
bool buildProp(const std::string& name, const TileSet& ts, VoxelModel& out);
const std::vector<std::string>& propNames();
size_t propBudget(const std::string& name);           // triangles: 600 a fitting, 1,200 a machine
void registerPropLayer();                              // render/prop_layer.cpp

} // namespace dq
