// sim/gear_model.h — one ladder for everything you hold or wear, and what armour weighs.
//  · The ladder. Every tool, weapon, piece of armour and staff sits on the same rungs the pickaxes already climb
//    (wood and gold 1, stone / flint / copper 2, bronze / iron / silver 3, steel / diamond / gems 4, mithril / cinderite 5,
//    adamantite 6). What you wear and hold is what creatures measure you by (sim/gear_stats.h gearScore).
//  · Burden. Armour that turns more aside weighs more. The weight costs what armour should cost: spells take more mana
//    and mana returns slower, stamina returns slower and a roll costs more. Robes and leather weigh nothing; mithril
//    half its worth. Armour worn in (its own level: sim/gear_level.h) sits easier, and gems can lighten it.
// The numbers are in gear:: below; the hooks are called from magic.cpp / magic_spells.cpp (mana) and balance.cpp
// (stamina, rolls).
#pragma once
#include "sim/player.h"
#include "core/itemstack.h"
#include <string>

namespace dq {

namespace gear {
// burden: (armour points worn - FREE) / SPAN, 0..1 (leather 7: none; iron 15: 0.44; adamantite 25: 1)
constexpr float BURDEN_FREE = 7, BURDEN_SPAN = 18, MITHRIL_WEIGHT = 0.5f;
constexpr float BURDEN_WORN_IN = 0.5f;    // the share of it armour at its top level carries for you
constexpr float BURDEN_SPELL_COST = 0.5f, BURDEN_MANA_REGEN = 0.3f, BURDEN_STAMINA_REGEN = 0.2f, BURDEN_ROLL_COST = 0.3f;   // at burden 1
inline constexpr float STAFF_RUNG_POWER[] = {1.2f, 1.5f, 2.0f};   // a staff's power under these: rungs 2, 4, 5; above: 6
}

int gearRungOf(const ItemStack& s);              // 1..6 on the ladder (0: not gear)

float armourWeight(const ItemStack& piece);      // what one piece adds to the points that weigh (0: a robe)
float armourBurdenRaw(const Player& p);          // 0..1 from what is worn, before anything carries it
float armourBurden(const Player& p);             // ...after the pieces' own levels and the gems' burden
float burdenSpellCost(const Player& p);          // a spell's mana x this (>= 1)
float burdenManaRegen(const Player& p);          // mana regeneration x this (<= 1)
float burdenStaminaRegen(const Player& p);       // stamina regeneration x this (<= 1)
float burdenRollCost(const Player& p);           // a roll's stamina x this (>= 1)
// a spell's whole mana price for `p`: its base, the hand's share, its rank, armour and the gems' thrift
float spellManaCost(const Player& p, const std::string& spell, float handShare, int rank);

// tooltip lines ("" = nothing to say)
std::string gearWeightLine(const ItemStack& s);                           // "Heavy: weighs on spells and stamina"
std::string burdenLine(const Player& p);                                  // "Armour burden 44%: spells cost +22% ..." ("" with none)

} // namespace dq
