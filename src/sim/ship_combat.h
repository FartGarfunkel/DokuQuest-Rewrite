// sim/ship_combat.h — the ship's own fight in free flight (sim/ship_fly.cpp steps it on the host): its cannon fired from the
// helm (the reference's photon cannon: a bolt 7.5 times a second at 3,200, 320 a hit out to 1,500; held 7.5 s it
// overheats and is locked a moment while it cools), its shields (200 for the bare ship, more with the shield modules;
// back after 3 s clear of hits) over its hull (hits past the shields wear it, a fault now and then), and the raiders who
// come for it (the reference's pirate: 5,200 health under a 5,600 shield that recovers over 5 s after 6 s; its gun 15 a
// bolt at 3,000): each closes in, runs at the ship firing in bursts, breaks away and comes round again, and turns tail at a
// quarter of its health. Brought down, its wreck's salvage and the bounty go into the hold. Bolts break a field's rocks too.
// Numbers in data/space/ship_flight.json "combat" (tools/port/ship_flight.py). Everything is in the frame the ship flies
// in (its body's land frame, blocks): this file is the model alone, stepped by ship_fly.cpp and the tests.
#pragma once
#include "sim/ship_flight.h"
#include <functional>
#include <string>
#include <vector>

namespace dq {

struct CombatNums {
  float gunDamage = 320, gunRate = 7.5f, gunHeatTime = 7.5f, gunCoolTime = 1.5f, gunRange = 1500, gunSpeed = 3200;
  float gunPerModule = 0.25f;                          // each cannon module fitted: a quarter more a hit
  float assistPad = 10, assistMouse = 3;               // degrees a bolt bends to a target (a pad's lock-on, a mouse's nudge)
  float lockCone = 30, lockRange = 2600;               // the target picked: the raider nearest the nose within this
  float shieldBase = 200, shieldPerModule = 0.5f, shieldRegen = 20, shieldDelay = 3;
  float hullBase = 400, faultEvery = 0.25f, hullRegen = 2, hullRegenAfter = 30;
  float aiHealth = 5200, aiShield = 5600, aiShieldTime = 5, aiShieldDelay = 6;
  float aiGunDamage = 15, aiGunSpeed = 3000, aiGunRate = 6, aiBurst = 1.2f, aiBurstGap = 2.0f, aiRange = 900, aiAim = 15;
  float aiCruise = 90, aiBoost = 1200, aiTurn = 1.6f, aiFlee = 0.25f, aiFleeTime = 6, aiRadius = 12, aiSpawn = 2000;
  int bountyCoins = 4;
};
const CombatNums& combatNums();

struct CombatShip {
  int id = 0;
  std::string cls = "fighter";
  int look = 0;
  bool pirate = true;
  glm::dvec3 p{0};
  vec3 v{0};
  glm::dquat q{1, 0, 0, 0};
  float hp = 0, hpMax = 0, sh = 0, shMax = 0;
  double hitAt = -100;
  enum State { APPROACH = 0, ATTACK, BREAK, FLEE, GONE, DOWN } state = APPROACH;
  float stateT = 0, fireT = 0, burst = 0;
  glm::dvec3 breakTo{0};
};
struct Bolt { glm::dvec3 p{0}; vec3 v{0}; float life = 0, dmg = 0; bool mine = true; };
struct CombatState {
  float sh = 200, shMax = 200, hull = 400, hullMax = 400, heat = 0, gunMul = 1;
  float rateMul = 1, heatMul = 1, reachMul = 1;
  std::vector<vec3> muzzles;          // her guns' mouths about her middle (the fitted gun modules': each shot from the next; none: one at the nose)   // (the cannon's rate and heat time, the scanner's lock reach: the ship's tech)
  bool hot = false, firing = false;
  double t = 0, hitAt = -100;
  float fireT = 0, faultMark = 1;
  int target = -1;                    // the raider locked (its id; -1 none)
  std::vector<CombatShip> ships;
  std::vector<Bolt> bolts;
  int nextId = 1;
  int fired = 0, downs = 0;           // (bolts fired, raiders brought down, all told)
  u64 raid = 0;                       // (the pirate raid these are: space_traffic.h's seed)
  double at = 0;                      // (when this was so: the drawing carries the bolts and the raiders on from it)
  json toJson() const;
  void fromJson(const json& j);
  bool fighting() const { for (const CombatShip& s : ships) if (s.state < CombatShip::GONE) return true; return false; }
};
struct CombatIn { bool fire = false, pad = false; };
struct CombatEvents {
  std::vector<int> down, fled;        // raiders brought down, raiders gone
  std::vector<glm::dvec3> downAt;     // (where each came down)
  int shieldHits = 0, hullHits = 0;
  bool overheat = false, fault = false;
  std::vector<glm::dvec3> hits;       // where a bolt struck a raider
  std::vector<std::pair<std::string, int>> rocks;   // rocks a bolt broke (field, rock)
};
// a rock along a bolt's way (from, to: the frame's blocks): the nearest it meets (field, rock); false none
using RockRay = std::function<bool(glm::dvec3 from, glm::dvec3 to, std::string& field, int& rock, glm::dvec3& at)>;

// the ship's numbers from what's fitted (cannon modules, shield modules) and its tech's multipliers
// (gunTech, shieldTech: 1 + the tech's percentages; rate, heat, reach: the tech's multipliers)
void combatFit(const CombatNums& N, CombatState& c, float firepower, float shieldModules, float gunTech, float shieldTech,
               float rateTech = 1, float heatTech = 1, float reachTech = 1);
// raiders dropped out of a red flash round the ship (n of them, by the seed)
void combatSpawn(const CombatNums& N, CombatState& c, const ShipPose& me, int n, u64 seed);
// one step: the cannon, the bolts, the raiders' flying and firing, the shields and the hull
void combatStep(const CombatNums& N, CombatState& c, const ShipPose& me, const CombatIn& in, float dt, CombatEvents& ev, const RockRay& rocks = nullptr);
// the raider nearest the nose within the lock cone (-1 none), and where to aim to meet it (its lead)
int combatPickTarget(const CombatNums& N, const CombatState& c, const ShipPose& me);
glm::dvec3 combatLead(const CombatNums& N, const CombatShip& s, glm::dvec3 from);

} // namespace dq
