// sim/furnace_grid.h — the hands-on furnace, smoker and blast furnace cook on a grid of their own: each piece laid in a
// cell of its own, heating where it lies (ore glowing and melting down in its ingot mould, food browning on the rack)
// until it turns into what it makes right there (the ingot in its mould, the steak where the beef was), and left in its
// cell until it's taken. The fuel stacks and
// burns as before, for the whole grid, faster the more is cooking.
// The classic three slots stay as they were, so hoppers and the furnace screen still work: what comes in at slot 0 (a
// hopper, the screen) is dealt out into free cells one at a time, and what those make goes on out to slot 2.
// The block entity: {type: "furnace", items: [in, fuel, out], grid: [cell...], burn, burnMax, burnId, cook}; a cell is
// null or {i: the item, c: seconds it has cooked, d: done (what it made), a: it came in at slot 0}.
#pragma once
#include "sim/level.h"
#include "core/itemstack.h"

namespace dq {
class Player;

int furnaceGridSize(const std::string& kind);   // the furnace's and the blast furnace's moulds, the smoker's rack: 6 (3 across, 2 deep); 0 others
int furnaceGridCols(const std::string& kind);
// make the grid if it has none (an older save's four spots and their outputs go into it, nothing lost)
void furnaceGridEnsure(json& e, const std::string& kind);
// a step of dt seconds: slot 0 dealt into free cells, the fire lit from slot 1 when something can cook, each cell
// cooking, done cells that came from slot 0 moved on to slot 2. true when something visible changed
bool furnaceGridTick(json& e, double dt, const std::string& kind);
// a cell's middle on its station, in the hands-on north frame (sixteenths: x across its front, y the floor it lies on,
// z into it): render/hands_furnaces.cpp draws there, sim/hands.cpp picks the nearest to where you aim
vec3 furnaceGridSpot(const std::string& kind, int k);
// what's in a cell (empty: nothing), and whether it's done
ItemStack furnaceCellItem(const json& e, int k);
bool furnaceCellDone(const json& e, int k);
float furnaceCellHeat(const json& e, int k);   // 0..1: how far it has cooked (1: done)
// one of what's held into cell k (-1: the free cell nearest `near`, a north-frame point in sixteenths); false if it won't
// cook there or there's no free cell
bool furnaceCellPut(json& e, const std::string& kind, int k, ItemStack& held, vec3 near = vec3(8));
// cell k's piece back (done or not); empty if there's nothing there
ItemStack furnaceCellTake(json& e, int k);

}  // namespace dq
