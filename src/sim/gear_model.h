// sim/gear_model.h — one rule for everything you hold or wear (docs/superpowers/specs/2026-11-29-rpg-overhaul-design.md).
//  · The ladder. Every tool, weapon, piece of armour and staff sits on the same rungs the pickaxes already climb
//    (wood and gold 1, stone / flint / copper 2, bronze / iron / silver 3, steel / diamond / gems 4, mithril / cinderite 5,
//    adamantite 6). Each rung asks a level of the skill that governs the piece: Mining for a pickaxe, Woodcutting an axe
//    at work, Excavation a shovel, Farming a hoe, Melee anything swung at a foe, Defence armour, Magic a staff.
//  · Handling. Under the level the piece still works, a little clumsily (Unfamiliar); at it, as its numbers say
//    (Practised); well past it, a little better (Mastered). Nothing is locked: skill makes gear sing, it never forbids it.
//  · Burden. Armour that turns more aside weighs more. The weight costs what armour should cost: spells take more mana
//    and mana returns slower, stamina returns slower and a roll costs more. Robes and leather weigh nothing; mithril
//    half its worth. Defence, the Worn In perk and the trees' burden talents carry it for you.
//  · Attunement. A school you have cast much in (its level: sim/magic.h schoolLv) costs less mana.
// The numbers are in gear:: below; the hooks are called from skills.cpp (work, blows), magic.cpp / magic_spells.cpp (mana,
// staffs) and balance.cpp (stamina, rolls).
#pragma once
#include "sim/player.h"
#include "core/itemstack.h"
#include <string>

namespace dq {

namespace gear {
inline constexpr int ASK[] = {1, 1, 1, 10, 25, 40, 55};   // the level a rung asks (rung 0: bows, rods: nothing)
constexpr int MASTER_OVER = 20;           // Mastered: this many levels past what the piece asks...
constexpr int MASTER_MIN = 20;            // ...or, for a piece that asks nothing, at this level
constexpr float UNFAMILIAR_WORK = 0.85f, MASTERED_WORK = 1.10f;     // a tool's speed at its work
constexpr float UNFAMILIAR_BLOW = 0.90f, MASTERED_BLOW = 1.05f;     // a weapon's blow
constexpr float BLOW_SKILL = 0.14f;       // the Melee skill's own share of a blow at 99 (it was 0.20: with mastery's twentieth on top, 99 hits as hard as before)
constexpr float UNFAMILIAR_STAFF = 0.90f, MASTERED_STAFF = 1.05f;   // a staff's power
constexpr float UNFAMILIAR_ARMOUR = 0.05f;                          // burden added by each worn piece you aren't up to
// burden: (armour points worn - FREE) / SPAN, 0..1 (leather 7: none; iron 15: 0.44; adamantite 25: 1)
constexpr float BURDEN_FREE = 7, BURDEN_SPAN = 18, MITHRIL_WEIGHT = 0.5f;
constexpr float BURDEN_DEFENCE = 0.5f;    // the share of it Defence 99 carries for you
constexpr float BURDEN_SPELL_COST = 0.5f, BURDEN_MANA_REGEN = 0.3f, BURDEN_STAMINA_REGEN = 0.2f, BURDEN_ROLL_COST = 0.3f;   // at burden 1
constexpr float ATTUNE_COST = 0.25f;      // a school at 99: its spells cost this much less
inline constexpr float STAFF_RUNG_POWER[] = {1.2f, 1.5f, 2.0f};   // a staff's power under these: rungs 2, 4, 5; above: 6
}

enum class Handling { Unfamiliar, Practised, Mastered };
struct GearAsk { std::string skill; int level = 1, rung = 0; };   // skill "": the piece asks nothing

// what a piece asks at its own work (a pickaxe: Mining; a sword: Melee; armour: Defence; a staff: Magic)
GearAsk gearAsk(const ItemStack& s);
// ...and swung at a foe (any tool: Melee by its rung)
GearAsk gearAskBlow(const ItemStack& s);
Handling handlingOf(const Player& p, const GearAsk& a);
inline Handling gearHandling(const Player& p, const ItemStack& s) { return handlingOf(p, gearAsk(s)); }
const char* handlingName(Handling h);

float handlingWorkFactor(const Player& p, const ItemStack& held);    // break-time divisor x this
float handlingBlowFactor(const Player& p, const ItemStack& held);    // a melee blow x this
float handlingStaffFactor(const Player& p, const ItemStack& held);   // a staff's power x this

float armourWeight(const ItemStack& piece);      // what one piece adds to the points that weigh (0: a robe)
float armourBurdenRaw(const Player& p);          // 0..1 from what is worn, before anyone carries it
float armourBurden(const Player& p);             // ...after Defence, Worn In, the trees and unfamiliar pieces
float burdenSpellCost(const Player& p);          // a spell's mana x this (>= 1)
float burdenManaRegen(const Player& p);          // mana regeneration x this (<= 1)
float burdenStaminaRegen(const Player& p);       // stamina regeneration x this (<= 1)
float burdenRollCost(const Player& p);           // a roll's stamina x this (>= 1)
float attunementCost(const Player& p, const std::string& school);   // a spell's mana x this (<= 1)
// a spell's whole mana price for `p`: its base, the hand's share, its rank, armour, attunement and the trees' thrift
float spellManaCost(const Player& p, const std::string& spell, float handShare, int rank);

// tooltip lines ("" = nothing to say). With a player: how they handle it
std::string gearAskLine(const ItemStack& s, const Player* p = nullptr);   // "Asks Mining 25 · Unfamiliar: a little clumsy"
std::string gearWeightLine(const ItemStack& s);                           // "Heavy: weighs on spells and stamina"
std::string burdenLine(const Player& p);                                  // "Armour burden 44%: spells cost +22% ..." ("" with none)

} // namespace dq
