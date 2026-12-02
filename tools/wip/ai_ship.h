// sim/ai_ship.h — the ships going about where your ship is, as agents, the open-space reference's way (its ship AI: a
// behaviour by role, each ship steered with its avoidance rays; data/space/ai_ships.json, tools/port/ai_ships.py):
//   traders   at a station: out of their jump on its approach a few thousand blocks out, along the trade route in at its
//             speed, slowing as they near (the reference's 800 m/s, down to 10 within 2,000), in through the mouth to a
//             free pad (waiting their turn out on the approach when the pads are full, or behind whatever's in the tube),
//             sat on the pad 20-60 s, out again and away, and off in their jump. Round a world, a field or a derelict: on
//             the trade routes past it (most well off, one in five a close fly-by), out of their jump and into it again
//   police    when you're wanted (a trader shot past what it shrugs off, with another trader near enough to see it): three
//             of them out of a red jump after five seconds, at you with their guns till it's over (you're away, or long
//             enough unhit and unseen), then off
//   fighting  a trader you keep shooting turns on you (past six hits, or a hundred of its hull and shields); traders near a
//             pirates' raid join it against them after a while
// Every ship steers the reference's way: its turn rate by its speed, its thrust to the speed it wants, and twelve rays out
// ahead of it (as long as six seconds of its speed, never under 40 m) pushing it off whatever they meet (your ship, the
// others, rocks), harder the nearer; in a station's tube, where there's no room to swerve, it holds back instead. Nothing
// they do ever puts a hull inside yours.
// The host runs them (sim/level.h systems) and keeps them in the world's record "aiships" (sent to guests with the rest);
// spaceTraffic and stationTraffic (sim/space_traffic.h, sim/station_traffic.h) hand them out to the drawing and the rest
// while they're there. Positions as theirs: a station's own frame, or blocks from where ships park at a place.
#pragma once
#include "common/common.h"
#include "sim/traffic_avoid.h"
#include <string>
#include <vector>

namespace dq {
class Level; class Player; struct LevelInfo;
struct SpaceShip; struct TrafficShip;

struct AiShip {
  int id = 0;
  enum Role { TRADER, POLICE } role = TRADER;
  enum State { WARP_IN, ROUTE, QUEUE, ENTER, DOCKED, LEAVE, DEPART, WARP_OUT, ATTACK, GONE } state = WARP_IN;
  std::string cls, name, design;   // its class and name (a place's traffic); a station's: the design its hull is built from
  int look = 0, seed = 0;          // its look's variant; a station's: its modules' variant
  bool pirateColours = false;
  int pad = -1;                    // (at a station: the pad it's bound for or on)
  vec3 p{0}, fwd{0, 0, -1};        // its middle, its nose
  float speed = 0;
  float u = 0;                     // along its dock path (0 far out .. 1 on the pad)
  double t = 0, wait = 0;          // seconds in its state; docked: how long it sits
  vec3 from{0}, to{0};             // its route: out of its jump at from, bound for to
  float cruise = 0;                // its route's speed
  float hull = 0, shield = 0;      // the reference's combat numbers (its definition's hull, its shield table's shield)
  double hitAt = -1e9, shotAt = 0; int hits = 0; float taken = 0;
  bool hostile = false;            // turned on you (or a policeman after you)
  int target = -1;                 // a pirate it's after (-1: you, when hostile)
};

struct AiSwarm {
  std::string place;               // where they are (a station's key: its frame; else the place's space)
  bool station = false;
  double clock = 0;                // the stations' clock this state is at
  u64 seed = 1;
  int nextId = 1;
  double nextSpawn = 0;            // the clock the next trader comes at
  double wantedTill = -1;          // you're wanted till then (police after you)
  double policeAt = -1;            // the clock they arrive at (-1: none called)
  std::vector<AiShip> ships;
  json toJson() const;
  static bool fromJson(const json& j, AiSwarm& out);
};

// what the ships can see this step, in their frame: your ship (sim/traffic_avoid.h) and the rocks (xyz, radius)
struct AiScene { ShipAvoid you; std::vector<vec4> rocks; std::vector<vec3> pirates; };
// a new swarm for a place (its traders as many as its business has, the first few already about)
AiSwarm aiSwarmFor(const LevelInfo& info, const std::string& place, bool station);
// a step of the ships (their behaviour, steering, avoidance); the shots they fire at you come back as hits (damage source,
// damage) for the caller to apply (sim/ship_damage.h); at pirates, as (pirate, damage)
struct AiShot { std::string source; float damage = 0; int pirate = -1; };
void aiSwarmStep(AiSwarm& S, const LevelInfo& info, const AiScene& scene, double dt, std::vector<AiShot>* shots = nullptr);
// the swarm in the world's record for a place, ahead seconds on (null: none there)
bool aiSwarmOf(const LevelInfo& info, const std::string& place, AiSwarm& out);
std::vector<SpaceShip> aiSpaceShips(const AiSwarm& S, double ahead);
std::vector<TrafficShip> aiStationShips(const AiSwarm& S, double ahead);

// your shots at them (a multitool's bolt out on a spacewalk): the ship in the way, and the hit (host; a guest's goes as
// content action "aiHit"). Shot past what it shrugs off a trader turns on you; seen by another, you're wanted
bool aiShipRay(Level& lv, vec3 from, vec3 dir, float reach, int& id, vec3& hit);
void aiShipHit(Level& lv, Player& p, int id, float boltDamage);

void registerAiShips();   // (through registerSpacePlaces)

} // namespace dq
