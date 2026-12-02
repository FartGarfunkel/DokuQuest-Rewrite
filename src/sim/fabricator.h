// sim/fabricator.h — the ship's fabricator works in the world (the owner, 2026-12-02: "the fabricator isn't immersive in
// world like all other things in my game ... no menu"): a recipe chosen on its holo (ui/screen_apps.h FAB) is paid from
// your bag and printed on its bed — the gantry's head sweeps and the part grows layer by layer (render/prop_layer.cpp) —
// and, done, it waits on the bed till a hand takes it (using the fabricator). The print lives in the block's record
// ("fab": {r recipe, out, n, at the world's clock when it began, dur}), so everyone aboard sees it; the host decides.
#pragma once
#include "common/common.h"
#include <string>
#include <vector>

namespace dq {

class Level; class Player; class World; struct Recipe;

struct FabState { bool printing = false, ready = false; std::string out; int n = 0; float progress = 0; double left = 0; };
FabState fabState(Level& lv, World& w, ivec3 at);
double fabClock(Level& lv);                      // real seconds the world has run (sim/station_traffic.h stationClock)
bool fabPowered(Level& lv, const Player& p);     // aboard the ship it runs once the power couplings are mended
// what it makes, in the recipe book's order: the fabricator's own recipes open at this ship's repairs (indices into the
// registry's recipes)
std::vector<int> fabRecipes(Level& lv);
float fabSeconds(const Recipe& r);               // how long a part prints (bigger kits longer)
// the holo's filter (ui/screen_apps.cpp FAB): what a recipe makes, by kind — "ship" (repair parts, modules, drives),
// "components", "packs" (the suit's packs, cells and batteries, its modules), "machines" (refiners, benches, tools),
// "furniture:<theme>" (the space furniture themes: tools/port/items_space_props.py), "other"; and the order they're listed in
std::string fabCategory(const Recipe& r);
const std::vector<std::string>& fabCategoryOrder();
std::string fabCategoryName(const std::string& cat);   // "SHIP", "FURNITURE: STATION", ...
// the host's: pay from the bag and start printing (false and a word to the player if it can't); take the finished part
bool fabStart(Level& lv, Player& p, ivec3 at, int recipe);
bool fabTake(Level& lv, Player& p, ivec3 at);
// a guest's go to the host (sim/content.cpp "fab"); the host's own are done at once
void fabStartOrSend(Level& lv, Player& p, ivec3 at, int recipe);
void fabTakeOrSend(Level& lv, Player& p, ivec3 at);

} // namespace dq
