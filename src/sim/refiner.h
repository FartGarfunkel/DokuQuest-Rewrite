// sim/refiner.h — the refiners (tools/port/items_space.py: the field refiner with one hopper, the refinery with three):
// worked by hand where they stand, never from a screen (the owner: no menus in the world; "a hands-on refiner station,
// like the fabricator"). Everything is the use button, so a pad works it as a mouse does:
//   * a material in hand, used on it: the whole stack goes into a hopper (into the one holding the same thing, else the
//     first empty one); sneaking, only one piece
//   * an empty hand: the tray's output taken up; with the tray empty, the last hopper's stack taken back; sneaking, every
//     hopper emptied back into your bag
// What's in its hoppers picks the recipe (data/space/refining.json, the recipe book's one-input "refining" lines too):
// the hoppers' things must be exactly a recipe's, each at least its count. It runs a batch every recipe's seconds while
// there's enough in and room on the tray, the output stacking on the tray, so what it makes doesn't depend on anyone
// watching: its record ("refine": {in, out, at, r}) holds when the batch began (the stations' clock, real seconds), and
// whoever looks next (a hand, the renderer, the card) settles every batch done since. The host decides; everyone sees it.
// An older refinery (a furnace's three slots) is taken over the first time it's used: its input in the first hopper,
// its output on the tray, its fuel back to whoever used it.
#pragma once
#include "common/common.h"
#include "core/itemstack.h"
#include <string>
#include <vector>

namespace dq {
class Level; class World; class Player;
struct UseCtx; struct BenchLine;

struct RefineRecipe {
  std::vector<std::pair<std::string, int>> in;   // 1 to 3 different things, each its count a batch
  std::string out; int n = 1;                     // what a batch makes
  float secs = 10;                                // a batch's time
  std::string shape;                              // what kind of refining it is (refine up, down, concentrate...)
};
const std::vector<RefineRecipe>& refineRecipes();
int refinerHoppers(World& w, ivec3 at);           // 0: not a refiner; else its hoppers (1 the field refiner, 3 the refinery)
bool refinerTakes(const std::string& item, int hoppers);   // a recipe of this many hoppers or fewer uses it

// a refiner's state at `now` (the stations' clock): its hoppers and tray with every batch done since settled, the recipe
// running (-1 none) and how far through its batch
struct RefinerView { std::vector<ItemStack> in; ItemStack out; int recipe = -1; float progress = 0; bool running = false; };
RefinerView refinerView(Level& lv, World& w, ivec3 at);
// the pure step (for tests): the record settled to `now`, every batch done since its last look; returns batches done
int refinerSettle(json& rec, int hoppers, double now);
int refinerMatch(const std::vector<ItemStack>& in);   // the recipe the hoppers hold exactly (-1 none)

bool refinerUse(UseCtx& u);                       // sim/content.cpp's itemUse
void refinerBreak(Level& lv, World& w, int x, int y, int z);   // broken: what's in it drops
// the card over a refiner aimed at (render/station_cards.cpp): what's in, what it makes, how long; tone as BenchLine's
std::vector<BenchLine> refinerCard(Level& lv, World& w, ivec3 at, const ItemStack& held);

} // namespace dq
