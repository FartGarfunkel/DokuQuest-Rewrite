// assets/prop_lowpoly.h — the game's low-poly props: fittings and machines drawn as low-poly models where their blocks
// stand (docs/superpowers/specs/2026-12-01-lowpoly-ships-design.md). Each is built from the low-poly kit's planes
// (assets/item_lowpoly_kit.h) in the item models' space: one block across, x and z -0.5..0.5, its foot at y = -0.5, its
// back toward -z (turned as the block is: tools/port/ship_kit_models.py). A block names its prop with "lowpoly": "<name>";
// its model is the item model "prop:<name>" (built on the item workers), drawn by render/prop_layer.cpp, and the block's
// own boxes are kept for standing on, bumping into and picking only. Its item takes the same model, or "lowpolyItem"'s
// (a bunk bed's item is the whole bunk, its block one quarter of it).
#pragma once
#include "common/common.h"
#include <string>
#include <vector>

namespace dq {
struct TileSet;
struct VoxelModel;
struct PlaceRec;

bool propKey(const std::string& key);                  // "prop:<name>" with a builder
bool buildProp(const std::string& name, const TileSet& ts, VoxelModel& out);
const std::vector<std::string>& propNames();
size_t propBudget(const std::string& name);           // triangles: 600 a fitting, 1,200 a machine, 2,400 a hull piece
bool propBounds(const std::string& name, vec3& lo, vec3& hi);
bool propOnWall(const std::string& name);              // hung on a wall (its foot isn't on the floor)   // what it spans (model space): its cell, or more for a hull piece
// a prop's live screens (model space): each a rectangle (its middle, half its width along `right`, half its height along
// `up`, its face toward right x up) and what it shows (1 the ship's status, 2 its power, 3 the system map, 4 the ship's log,
// 6 a scan of the world below, 7 the ship's systems, 8 the fabricator at work: render/ship_screens_layer.cpp; 5 a ship
// computer's picture: render/monitor_layer.cpp; 9 a repair panel's readout, live only while pointed at: ui/world_screens.h)
struct PropScreen { vec3 c, right, up; int kind = 0; };
const std::vector<PropScreen>& propScreens(const std::string& name);
u64 propModelsStamp(const TileSet& ts);                // a hash of every prop as built (the item icons' cache is made again when one changes)
// a container that opens in the world (the owner, 2026-12-01: crates and lockers open where they stand): its moving
// parts, cut from its own model — a crate's lid above its seam, a locker's two doors — each turning on its hinge (model
// space) to `angle` radians when fully open. Its body without them is the model "prop:<name>@base" (with its dark inside,
// so the open box isn't hollow), part i "prop:<name>@part<i>" (its underside or back painted dark).
struct PropHinge { vec3 pivot{0}, axis{1, 0, 0}; float angle = 0; };
struct PropOpening { int parts = 1; PropHinge hinge[2]; float splitY = 0; bool doors = false; bool printer = false; };   // printer: the fabricator (part 0 its print head, sliding along its gantry; its body without the head or the half-made part: sim/fabricator.h prints the real one)
const PropOpening* propOpening(const std::string& name);
// a lid cut at the seam splitY, hinged like a chest's along the seam's back edge (z back: the body's back face), thrown back
// a little past upright: its back edge stays on the body's rim all the way open (the owner, 2026-12-02: crates' lids floated)
PropOpening lidOpening(float splitY, float back);
mat4 propPartMatrix(const PropOpening& o, int part, float open);   // model space: part `part` turned `open` (0..1) of the way
// ... a lid turned about its own model's back edge (lidBack: the lid as built, its back face's z), so its hinge is the edge it has
mat4 propPartMatrix(const PropOpening& o, int part, float open, float lidBack);
void registerPropLayer();                              // render/prop_layer.cpp
float propOpenNow(ivec3 pos);                          // how far a container there stands open (0..1; render/prop_layer.cpp)
int propLidSideNow(ivec3 pos);                         // ... and the quarter turn of the edge its lid lifts on (sim/chest_work.h chestLidSide)
// where a prop is drawn over its cell (block units, the cell's low corner at 0): its model (foot at y = -0.5, back toward
// -z) turned by its block's quarter turn (meta & 3: its back toward -z, +x, +z, -x), sunk onto a bottom half slab under it
// (sinkPx: world/shapes.h sinkOffset, sixteenths), then placed as it was set down (placed: world/placement.h, the offset
// toward the aim, its extra turn, a Smooth world's height and lean; null: none) — as the mesher places a model block
mat4 propCellMatrix(const PlaceRec* placed, int sinkPx, u8 meta);
// a block's meta as a prop's turn (meta & 3 as above): a six-way machine's ("facing6": its front toward dir 0..5, down, up,
// -z, +z, -x, +x) turned so its front is that way (up or down: as at 0); any other block's as it is
u8 propMeta(bool facing6, u8 meta);

} // namespace dq
