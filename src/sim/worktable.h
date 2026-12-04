// sim/worktable.h — the crafting table worked in the world (normal and immersive worlds; crafting
// in the world): its top is a 3 x 3 grid. Look at a square and use with an item: one goes down there. Use
// with an empty hand on a filled square: it comes back. Use with an empty hand on an empty square while the grid makes
// something: it's made (the same recipes, the same result as the crafting screen; leftovers like buckets come back).
// An empty table with an empty hand, or its sides, open the crafting screen as ever. Its block entity
// {type: "worktable", items: [9]}: synced like every block entity, spilled when the table is broken, drawn by
// render/pile_layer.cpp (the pieces on their squares, what they make hovering over the middle).
#pragma once
#include "sim/level.h"
#include "sim/physics.h"
#include "core/itemstack.h"
#include <array>

namespace dq {
class Player;
// true: handled (the table's top was used); false: let the table open its screen
bool worktableUse(Level& lv, Player& p, World& w, const RayHit& hit, ItemStack& held);
// the same, one at a time (the crafting table scene, ui/cinematic_table.cpp): a piece of what's held onto a square, the
// piece on a square back into the bag, and the grid made (read from where p stands) — false if nothing happened
bool worktablePut(Level& lv, Player& p, World& w, ivec3 at, int cell, ItemStack& held);
bool worktableTake(Level& lv, Player& p, World& w, ivec3 at, int cell);
bool worktableCraft(Level& lv, Player& p, World& w, ivec3 at);
// a recipe laid out on the table from your bag (the crafting guide's "Lay it out"): what's on the grid back to you first,
// then one of each piece onto its square as you'd read the recipe standing where you are. "" done, else why not (toasted)
std::string worktableLayout(Level& lv, Player& p, World& w, ivec3 at, int recipe);
struct CraftMatch;
CraftMatch worktableMatch(World& w, ivec3 at, float yaw, bool immersiveWorld);   // what the grid makes, read from that facing
// the 3 x 3 grid on a table (empty stacks where nothing lies), and what it makes now ("" if nothing)
std::vector<ItemStack> worktableGrid(const json& be);
// where the 3 x 3 is drawn on the table's top (x0, z0, x1, z1 of the block; the client measures it from the texture:
// render/pile_layer.cpp), each square's middle on the top, and the square a point on the top falls in. The grid is the
// table's own: it turns and moves with the table as it was set down (world/placement.h)
void setWorktableGrid(vec4 rect);
vec4 worktableGridRect();
vec3 worktableCellSpot(int cell);                            // a square's middle on the top, in the table's own frame (0..1)
vec3 worktableCellCenter(const World& w, ivec3 at, int cell);   // ... in the world
int worktableCellAt(vec3 local);       // the square a point on the top (the table's own frame) falls in, -1 if not on the grid
int worktableCell(const World& w, const RayHit& hit);   // 0..8 (row-major from the north-west), -1 if not on the grid
bool worktableOffGrid(const World& w, const RayHit& hit);   // on the top, but on the rim round the drawn squares
// A crafting bench with its own top (a prop with its 3 x 3 inlaid: assets/prop_ship_fittings.cpp maint_bench): its grid in
// its model's space (one block across, the floor at y -0.5, its back toward -z), the cells' surface at y, the squares over
// x0..x1 and z0..z1. The grid turns with the bench (its block's facing) and sits where the bench sits (world/placement.h).
// Any other table: its picture's squares (setWorktableGrid) on its block's top.
struct WorkTop { float y, x0, z0, x1, z1; float hx = 0.48f, hz = 0.4f; };   // hx, hz: its whole top's half size (the rim round the squares)
const WorkTop* worktopOfProp(const std::string& prop);
const WorkTop* worktopAt(const World& w, ivec3 at);   // the bench's there (null: a plain table's top)
// a bench's top stands over its cell (the owner, 2026-12-03: "the crafting grid on the bench still doesn't line up to the
// physical grid"): the box it's picked by ends at its cell's top, 0.18 under the drawn squares, so a look at a drawn square
// went on down to that box and met it further along, a square or more beyond the one aimed at. A look from eye along dir
// (unit) that meets a bench's drawn top before what it hit (hit: raycastBlocks's, out to reach) aims at the bench's top
// there: the hit becomes the bench, its top's face, at the point on its drawn top (a cell drawn by nothing, a ship's hull
// cell its far squares stand in, doesn't hide it). true: the hit was changed
bool worktopAim(const World& w, glm::dvec3 eye, vec3 dir, float reach, RayHit& hit);
// the same squares for any table at `at`, in its cell's own frame (0..1 over the cell, before it was set down where it sits):
// a square's middle on its top, the square a point on its top falls in (-1: off the grid), its top's height (the cells'
// surface), and a square's four corners (the crafting scene lights the one aimed at)
vec3 worktableCellSpot(const World& w, ivec3 at, int cell);
int worktableCellAt(const World& w, ivec3 at, vec3 local);
float worktableTopY(const World& w, ivec3 at);
void worktableCellCorners(const World& w, ivec3 at, int cell, vec3 out[4]);
float worktableCellSize(const World& w, ivec3 at);   // a square's side (blocks)
float worktableYawOff(const World& w, ivec3 at);
vec3 worktableResultSpot(const World& w, ivec3 at);  // where what it makes hovers (the world), over the middle square     // the grid's own turn (a look's yaw less this reads the recipe as you stand)
// the made thing hovering over a table, met along a look before maxT (true: at = that table)
bool worktableResultAlong(World& w, vec3 eye, vec3 dir, float maxT, float yaw, ivec3& at);
// recipe slot (row-major, row 0 the side away from someone looking along yaw, the yaw in the table's own frame: world/
// placement.h placeYaw taken off) -> the table's cell
std::array<int, 9> worktableOrder(float yaw);
}
