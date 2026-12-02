// sim/gear_level.h — gear that grows with you: tools, weapons, armour and bows level to 50 with use (ItemStack tag "gx"),
// each level making the piece a little better at what it does (sim/gear_stats.h: a weapon's blow, a tool's work, the share
// of a blow a worn piece takes off, the burden it puts on you). There are no character levels: what grows is the gear.
// The hooks below are what the gameplay code calls when gear is used.
#pragma once
#include "core/registry.h"
#include "core/itemstack.h"
#include <string>

namespace dq {
class Level;
class Player;
class Entity;

constexpr int GEAR_MAX = 50;
int gearLevelOf(double gx);
inline int gearLevel(const ItemStack& s) { return gearLevelOf(s.tag.is_object() ? s.tag.value("gx", 0.0) : 0.0); }
double gearXpFor(int level);
float gearBonus(const ItemStack& s, float max);                // 0 at level 1, max at 50
void gearGain(Level& lv, Player& p, ItemStack& s, double n);   // tools, armour, bows (a toast at each new level)

// a block's break-time divisor: the tool's own level and the effects on you (haste, mining fatigue)
float gearBreakDivisor(const Player& p, const BlockDef& b, const ItemStack& held);
// a block broken by `p` (survival, harvested; `placed`: put there by a player: nothing grows from it): the tool levels, and
// a well-levelled one now and then brings up one more of the drop
void onBlockBroken(Level& lv, Player& p, int x, int y, int z, const BlockDef& b, u8 meta, bool harvest, bool placed);
// a melee blow with `held`: its level and make (sim/gear_stats.h blowLevelFactor)
float gearHitFactor(const ItemStack& held);
// a blow landed on a creature: the weapon levels (kind melee | archery)
void onPlayerHitMob(Level& lv, Player& p, Entity& mob, const std::string& kind, float dealt, float hpBefore);
void onFishCaught(Level& lv, Player& p, const std::string& kind);   // the rod levels (fish | treasure | junk)

// blocks a player put down: breaking them again levels nothing (kept in the chunks and saved with them, world/chunk.h)
void blockNotePlaced(Level& lv, int realm, int x, int y, int z);
bool blockTakePlaced(Level& lv, int realm, int x, int y, int z);   // was it placed? (and forget it)
bool blockWasPlaced(Level& lv, int realm, int x, int y, int z);    // was it placed? (a look only)

} // namespace dq
