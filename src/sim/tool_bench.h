// sim/tool_bench.h — the upgrade bench (tools/port/multitools.py "tool_bench"): tech upgrades are fitted here by hand,
// in the world, never from a menu (the owner: "a upgrade station for them"). Everything is the use button, so a pad works
// it as a mouse does:
//   * a multitool in hand, used on an empty bench: laid on it (its lit slots show what's fitted; its numbers float over it)
//   * a multitool upgrade in hand, used on the bench with a multitool on it: fitted into its next free slot
//   * an empty hand: the multitool taken back up; sneaking, its last-fitted upgrade taken out into your bag instead
//   * a suit upgrade in hand: fitted into the suit you wear (its sockets, one a Mk, shared with the suit's modules)
//   * a ship upgrade in hand, at a bench aboard your ship: fitted into the ship (shipTechSlots())
//   * sneaking with an empty hand at an empty bench: the last upgrade back out of your ship (aboard), else your suit
// What lies on it is the block's record ("bench": the stack), so everyone sees it; the host decides.
#pragma once
#include "common/common.h"
#include <map>
#include <string>
#include <vector>

namespace dq {
class Level; class World; class Player;
struct UseCtx; struct ItemStack;

bool toolBenchUse(UseCtx& u);
void toolBenchBreak(Level& lv, World& w, int x, int y, int z, int realm);   // broken: what lay on it drops
ItemStack benchItem(World& w, ivec3 at);                 // what lies on a bench (empty: nothing)
// the card over a bench with a tool on it (render/station_cards.cpp): its name and slots, each fitted upgrade and what it
// rolled, and with an upgrade in hand what fitting it would change (each number before and after) or why it won't fit.
// tone: 0 the title, 1 plain, 2 better, 3 worse or won't fit, 10 + class (C 10 .. S 13) an upgrade's name
struct BenchLine { std::string text; int tone = 1; };
std::vector<BenchLine> benchCard(World& w, ivec3 at, const ItemStack& held);
// the ship's fitted upgrades (lv.info.data ship.tech) and what they add up to: one stat (`def` when none add to it)
std::vector<std::string> shipTechIds(Level& lv);
float shipTechStat(Level& lv, const std::string& stat, float def);

} // namespace dq
