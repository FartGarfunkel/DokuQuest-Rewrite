// sim/tech.h — active tech: the suit's movement and utility tech (docs/superpowers/specs/2026-12-01-tablet-inventory-design.md),
// found and made over time like the ship's parts (tools/port/tech_chips.py: "tech_*" items, made at the ship's
// fabricator, sold at the waystation). Three slots, each with its own button:
//   head  utility   the Scanner: a pulse that names the richest ore round you and counts the creatures near
//                   — its own button (Act::TechHead: the pad's d-pad right, Y on the keyboard); or for the helmet's
//                   air (tools/port/oxygen_tethers.py): the Rebreather (the tank drawn 30% slower) or Emergency Air (a
//                   45 s reserve that opens by itself when the tank runs dry, or on the button: sim/suit.h)
//   body  movement  the Dash (a burst along the way you're moving, on the ground or in the air), the Tumble (the roll
//                   made better: cheaper, longer untouchable, a longer reach) or the Jet Boost (a jetpack worn: a hard
//                   burst up and ahead from its fuel) — on the dodge button; with no body tech the dodge button rolls
//   legs  movement  the Double Jump: one more jump in the air — the jump button again while airborne (a jetpack worn
//                   takes the jump in the air while it has fuel); or the Leap Jets: with a jetpack on, jump pressed again
//                   just after leaving the ground throws you into a long low leap (sim/jetpack.h)
// Three more sockets after these hold the pack tech (passive: the jetpack's tank, burn, launch and refill; sim/jetpack.h).
// Each costs energy (stamina) and has a cooldown. Fitted in the tablet's Tech tab (or dropped on its slot in the
// inventory); kept in Player::tech (saved as inv.tech). The other players see the dash and the boost as they see a roll.
#pragma once
#include "core/itemstack.h"
#include <string>
#include <vector>

namespace dq {
class Level;
class Player;
struct PlayerInput;

enum TechSlot : int { TECH_HEAD, TECH_BODY, TECH_LEGS, TECH_SLOTS };
const char* techSlotName(int slot);   // Head, Body, Legs

struct TechDef {
  const char* key;    // dash, tumble, jet_boost, double_jump, scanner
  const char* item;   // tech_dash ...
  const char* name;
  int slot;
  float energy;       // stamina a use costs
  float cooldown;     // seconds
  const char* does;   // the panel's line
};
const std::vector<TechDef>& techDefs();
const TechDef* techByKey(const std::string& key);
const TechDef* techOfItem(const std::string& itemId);   // null: not a tech chip
int techItemSlot(const std::string& itemId);            // -1: not a tech chip
const TechDef* techFitted(const Player& p, int slot);
bool techHas(const Player& p, const std::string& key);

// the numbers a fitted tech changes (sim/gear_stats.h gearAttr): the Tumble's roll_cost
float techAttr(const Player& p, const std::string& attr, bool pct);
float techRollTimeFactor(const Player& p);   // the roll's untouchable moment x this (the Tumble)

namespace tech {
constexpr float DASH_SPEED = 17, DASH_TIME = 0.16f;       // blocks a second, seconds (about 2.7 blocks)
constexpr float TUMBLE_COST = 0.4f, TUMBLE_TIME = 1.5f;   // a roll's stamina x (1 - this); its moment x this
constexpr float BOOST_UP = 9, BOOST_AHEAD = 7, BOOST_FUEL = 0.6f;   // the jet boost: speed up and ahead; seconds of pack fuel
constexpr float AIR_JUMP = 0.9f;                          // the double jump's height, of a jump's
constexpr int SCAN_RANGE = 20, SCAN_CREATURES = 32;
}

// the buttons (sim/controller.cpp, each tick): the body tech takes the dodge press when one is fitted (true: it did, the
// plain roll doesn't happen); the head tech its own
bool techBodyPress(Level& lv, Player& p, const PlayerInput& in);
void techHeadPress(Level& lv, Player& p);
// the legs tech, from the movement (sim/player.cpp): a fresh jump press in the air. true: it jumped
bool techAirJump(Player& p);
void techTick(Player& p, float dt);   // cooldowns; the air jumps back on the ground
float techCooldownLeft(const Player& p, int slot);   // seconds (the HUD and the panel)

} // namespace dq
