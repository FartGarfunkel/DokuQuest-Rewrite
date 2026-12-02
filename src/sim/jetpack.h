// sim/jetpack.h — the pack in the cape slot where there is gravity, and the pack tech that makes it better (the open-space
// reference's jetpack and its movement upgrades: docs/research/OPEN_SPACE_NOTES.md 2.2; the numbers in
// data/space/flight.json "jetpack", tools/port/space_flight.py). Floating in no gravity it never runs out (sim/space_move.cpp).
//   * a small tank (2.75 s of burn), filling itself on the ground (half a second's burn a second; five times as fast aboard
//     a ship or station); in the air only with the Updraft Recycler fitted
//   * jump held in the air lights it (a fresh press up there, or held a moment from the ground), if there's half a second
//     in the tank: a kick for the first 0.4 s, then a steady push a little stronger than gravity, up to 12 a second; it
//     steers you a little through the air (to 6 a second). Sneak held too: it hovers you where you are
//   * the burn: a second a second, two and a half times that with the stick fully over; hops within 3 blocks of the
//     ground are free. Airless worlds: a harder kick and push
//   * the pack tech (Player::tech slots PACK_TECH0.., fitted in the tablet's Tech tab): each item's "packTech" adds to
//     the tank (seconds), or multiplies the burn, the launch kick and the refill, or lets the tank fill in the air, or
//     speeds your energy's recovery
//   * the Leap Jets (a legs tech, sim/tech.h): jump pressed again just after you leave the ground throws you into a long
//     low leap ahead, the pack holding you a few blocks over the ground for up to two seconds
#pragma once
#include "common/common.h"
#include <string>
#include <vector>

namespace dq {
class Player;
class World;
struct PlayerInput;
struct MoveOpts;
struct StatLine;

struct JetModel {
  float tank = 2.75f, minLight = 0.5f;               // seconds of burn; what lighting it needs
  float kick = 56, kickTime = 0.4f;                  // the ignition kick (on top of the push) and how long
  float hold = 34, climb = 12;                       // the push while held (gravity is 28), the climb's top speed
  float airAccel = 14, airTop = 6;                   // steering in the air while it burns
  float sideBurn = 2.5f, freeRange = 3, hover = 0.6f;
  float refill = 0.5f, refillAir = 0.25f, refillShip = 5;
  float airlessKick = 1.75f, airlessHold = 1.33f, airlessAir = 1.5f;
  // the Leap Jets
  float leapWindow = 0.3f, leapMin = 1.f, leapImpulse = 5, leapUp = 4, leapBoost = 40, leapBoostTime = 0.25f;
  float leapDrift = 16, leapTop = 14, leapTime = 2.f, leapHeight = 3, leapBoostBurn = 6, leapDriftBurn = 1;
};
const JetModel& jetModel();

// the pack tech: three sockets after the three active tech slots in Player::tech
constexpr int PACK_TECH0 = 3, PACK_TECH_SLOTS = 3, TECH_ALL = PACK_TECH0 + PACK_TECH_SLOTS;
bool packTechItem(const std::string& id);   // fits a pack socket (its item has "packTech")

// the pack worn and the pack tech fitted, summed
struct PackStats {
  std::string item, kind, flight;   // the pack (kind "jet", "thruster"; "" none), its flight model in no gravity
  float tank = 0;                   // seconds of burn: the pack's own and the tech's
  float baseTank = 0;
  float burn = 1, launch = 1, refill = 1;   // multipliers
  bool airRefill = false;           // fills in the air (not while it burns)
  float energyRegen = 0, energy = 0;   // your energy comes back this share faster; this share more of it
  bool leap = false;                // the Leap Jets fitted (legs tech)
  int canisters = 0;                // pack canisters in the bag (one used from the hand fills it at once)
  std::vector<std::string> fitted;  // the pack tech's items, socket order (empty sockets skipped)
  bool worn() const { return !kind.empty(); }
};
PackStats packStats(const Player& p);

// one step where there's gravity (Player::baseMove, gravity already applied): the Leap Jets, or the pack lit by jump held
// in the air. True: it burned (Player::packFiring, packFlame set)
bool jetpackStep(Player& p, const World& w, const PlayerInput& in, const MoveOpts& o, float dt, bool freshJump);
// the tank filling (each step after the move): on the ground, aboard (x5), floating in no gravity (x5: it never runs out
// there), in the air with the Updraft Recycler; never while it burns
void jetpackRefill(Player& p, const MoveOpts& o, float dt);

// how far the feet are over solid ground, looking no further than `most` down (more than `most`: none that close)
float packHeightOver(const World& w, vec3 pos, float most);

// what the pack tech adds to the gear attributes (sim/tech.h techAttr): stamina_regen, stamina (fractions)
float packTechAttr(const Player& p, const std::string& attr, bool pct);
// the tablet's Stats lines for the pack (group "pack"): its tank, burn, launch and refill, each with where it comes from
std::vector<StatLine> statPack(const Player& p);

} // namespace dq
