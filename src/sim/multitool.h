// sim/multitool.h — the multitool at work (its numbers: core/tech_modules.h). One tool, five modes, the mode button (the
// placing-mode key, R; the pad's d-pad down) stepping through them:
//   laser    the mining beam: attack held cuts what you aim at, from further off than a hand reaches (its mark's reach), at
//            its mark's tier and speed; it heats as it works (its heat capacity: seconds of beam) and uses charge. Let it
//            reach full heat and it locks till it has cooled (its cool-down); let go a moment and it cools by itself. The
//            beam burns a creature it's held on.
//   scan     use: a pulse that finds the richest ores and fuels round you (its scan radius), for a little charge
//   terrain  use on the land: a ball of the world's own rock, soil and sand cut away into your bags (its terrain radius)
//   bolt     attack: bolts at what you aim at (its damage, fire rate); each heats it by one of its "bolts before it heats"
//   weld     use on a block's face: a hull plate welded into the gap from ship's scrap or an iron ingot
// Charge: a battery (multitool_battery) puts batteryCharge() in. When the tool runs dry, a battery from your bag goes in by
// itself; a battery used from your hand tops up the multitool in your other hand, else the first in your bag.
// Upgrades are fitted at an upgrade bench (sim/tool_bench.h), never from a menu.
#pragma once
#include "common/common.h"
#include <string>
#include <vector>

namespace dq {
class Level;
class Player;
struct UseCtx;
struct StatLine;
struct ItemStack;

bool holdingMultitool(const Player& p);
std::string multitoolModeKey(const Player& p);       // "laser", "scan", ... ("" none held)
void multitoolCycleMode(Level& lv, Player& p);       // the mode button
bool multitoolLocked(const Player& p);               // overheated, cooling
// the beam can cut now: the laser mode, not locked, charge in it (or a battery that just went in)
bool multitoolBeamReady(Level& lv, Player& p);
// how far the held tool reaches in its mode (the beam's reach; else `hand`)
float multitoolReach(const Player& p, float hand);
// each step from the controller: the beam lit (cutting, or held on a creature, or into the air) heats it and uses charge;
// idle, it cools; a locked one counts down. `beamAt`: where the beam ends
void multitoolTick(Level& lv, Player& p, float dt, bool beamOn, vec3 beamAt);
// the beam held on a creature for dt (its burn)
void multitoolBurn(Level& lv, Player& p, u32 entity, float dt);
// the host's side of a guest's bolt or a quarter second of its beam on a creature (checked: in reach)
void multitoolHostHit(Level& lv, Player& p, u32 entity, bool burn);
// a bolt fired along the look, if it's ready (not locked, its wait over, charge in it): true when one went
bool multitoolBolt(Level& lv, Player& p);
// take charge for a use (a battery from the bag first if it's short): false and a word to the player if there's none
bool multitoolSpend(Level& lv, Player& p, float amount);
// a battery into a multitool (the stack), its charge topped up: false if it was full
bool multitoolInsertBattery(ItemStack& tool, float charge = -1);   // charge < 0: the plain battery's (batteryCharge())
// a battery's charge by its item (data "mtBattery": the plain one and its stronger tiers, tools/port/items_space.py); 0: not one
float batteryChargeOf(const std::string& item);
bool multitoolUse(UseCtx& u);                        // the use button: scan mode; a battery from the hand
bool multitoolModeIs(const Player& p, const char* mode);
// the tablet's lines for the multitool in hand (group "multitool"): each number and where it comes from
std::vector<StatLine> statMultitool(const Player& p);

} // namespace dq
