// sim/ship_flight.h — the ship flown from its helm: take-off, flight in a world's air, out to space at the edge, the pulse
// drive between bodies, coming in through the air and landing (docs/research/SPACE_IDEAS_2.md d.3-d.5; numbers in
// data/space/ship_flight.json, tools/port/ship_flight.py). The ship's rooms never move: they stay the ship realm
// (gen/ship_realm.h), the floor's gravity plates keeping "down" at the deck. What moves is the ship's pose, kept in the
// world's record (lv.info.data["flight"]):
//   orbit   parked over ship.orbit as before (every older save, every nav-table trip's end): the old orbit view
//   space   flying near a body: its place and turn in that body's land frame (blocks from its centre: x east, y up through
//           its landing ground, z south; the frame turns with the body, so a ship at rest keeps station over the ground)
//   air     in that body's realm, flying: the anchor's place (global blocks), yaw / pitch / roll, the speed along the nose
//   landed  standing on its legs there
// The anchor is the hull's middle at its legs' foot (the ship realm's own coordinates in ShipFootprint::anchor): in a
// world, outer = R(yaw, pitch, roll) * (ship - anchor) + p.
// This file is the model alone (no world: the ground comes through a probe), stepped by sim/ship_fly.cpp and the tests.
#pragma once
#include "common/common.h"
#include "common/fs.h"
#include <glm/gtc/quaternion.hpp>
#include <functional>
#include <string>
#include <vector>

namespace dq {

constexpr double FPI = 3.14159265358979323846;   // (the flight's own pi, in double)

struct ShipFlightNums {
  double blocksPerUnit = 1538461.5384615385;   // one system unit (the home world's orbit) in blocks: the stations' scale
  struct Air {
    float thrust = 16, top = 30, topHigh = 45; int highFrom = 200;   // band-local y over which it may go faster
    float boostThrust = 34, boostTop = 45, boostTopHigh = 60;
    float coast = 4, brake = 15, reverseTop = 6;                       // let go: it slows to a hover; braking from a stop backs it
    float lift = 10, liftAccel = 16;                                   // the hover's own climb and drop
    float yawRate = 1, pitchRate = 1, rollRate = 2, rollAuto = 0.5f;   // radians a second; the roll levels itself in rollAuto s
    float bankTurn = 0.9f, bankMax = 50, pitchMin = -50, pitchMax = 45; // a bank turns it; degrees
    float aimMax = 0.6f, clearance = 3; int ceilingY = 252;            // the look's turn held back at most; over the ground
  } air;
  struct Space {
    float thrust = 40, top = 180, boostThrust = 500, boostTop = 1200, brake = 120, coast = 40;
    float yawRate = 0.8f, pitchRate = 0.8f, rollRate = 2, aimMax = 0.6f;
  } space;
  struct Pulse {
    float charge = 2, spool = 0.1f, speedMin = 2000, speedMax = 250000, speedPerBlock = 0.5f;   // speed: the clear space ahead x this
    float stopRadii = 0.15f, stopMin = 1500, exitSpeed = 180, cooldown = 2, cellSeconds = 20;   // drops out this far over a body
    float alignDeg = 10, alignRate = 0.6f;                                                     // a body near the nose draws it in
  } pulse;
  struct Takeoff { float height = 24, time = 2; } takeoff;
  struct Launch { float charge = 200, cost = 50, regenSeconds = 1440, cellCharge = 400; } launch;   // the launch thrusters' charge
  struct Landing {
    float reach = 40, maxSpeed = 20, maxAngle = 45, maxSlope = 25, hover = 3, time = 2.2f, press = 0.5f;
    float lowFrac = 0.3f, obstacle = 2, sink = 1.5f;   // ground this far under the legs counts as low; the uphill legs sink at most this
  } landing;
  struct Edge { int exitY = 250; float exitAlt = 0.12f, entryAlt = 0.08f; int entryY = 236; float park = 1.16f, poleDeg = 85; } edge;
};
const ShipFlightNums& shipFlightNums();

enum class FlyMode : u8 { Orbit, Space, Air, Landed };
// what the ship is doing (for the effects, the sounds and the screens): space-look's travel effects read it
enum class FlyPhase : u8 { Idle, Landed, Takeoff, Air, Landing, Exit, Space, PulseCharge, Pulse, PulseExit, Entry, Docking, Undocking };
const char* flyModeName(FlyMode m);
FlyMode flyModeOf(const std::string& s);
const char* flyPhaseName(FlyPhase p);
FlyPhase flyPhaseOf(const std::string& s);

// one step of what the pilot asks (sim/ship_fly.cpp makes it from the helm's input)
struct HelmIn {
  float thrust = 0, brake = 0;        // 0..1 (W / S, a pad's triggers or its stick)
  float roll = 0;                     // -1 left .. 1 right
  float up = 0, down = 0;             // 0..1: lift (and take off); down (and, held, land)
  float aimYaw = 0, aimPitch = 0;     // radians the look turned this step (+ left, + nose up)
  bool boost = false, pulse = false, land = false;
  bool fire = false, pad = false;     // the cannon held (attack / the right trigger); the pilot on a pad (its lock-on)
  bool any() const { return thrust > 0.05f || brake > 0.05f || std::fabs(roll) > 0.05f || up > 0.05f || down > 0.05f || std::fabs(aimYaw) > 1e-4f || std::fabs(aimPitch) > 1e-4f || boost || pulse; }
};

// the ship's hull about its anchor (ship-local: x across, y up from the legs' foot, z toward the stern; the nose is -z)
struct ShipFootprint {
  glm::dvec3 anchor{0};               // the anchor in the ship realm (global): the hull's middle at the legs' foot
  vec3 lo{-4, 0, -12}, hi{4, 7, 12};  // the hull's box about the anchor
  float legX = 2.5f, legZ = 6;        // the legs' spread (half) about it
};

struct ShipPose {
  FlyMode mode = FlyMode::Orbit;
  FlyPhase phase = FlyPhase::Idle;
  std::string body = "home";          // the place key it's at (ship.orbit)
  int realm = -1;                     // air / landed: the world's realm
  glm::dvec3 p{0};                    // air / landed: the anchor in the realm; space: in the body's land frame
  vec3 v{0};
  float yaw = 0, pitch = 0, roll = 0; // air / landed (roll > 0 banked right)
  glm::dquat q{1, 0, 0, 0};           // space: the ship's turn into the land frame
  float speed = 0, climb = 0;         // along the nose; the hover's up and down (air)
  float aimY = 0, aimP = 0;           // the look's turn still to make
  float t = 0;                        // the phase's own clock
  float gear = 1;                     // legs and ramp: 1 down .. 0 stowed
  float pulseCharge = 0, pulseCool = 0, pulseSpeed = 0;
  std::string pulseLeaving;   // (the station or place she's leaving as the pulse engages: it doesn't catch her course this run)
  double pulsePaid = 0;               // pulse seconds the cells already spent still cover
  float landHold = 0;                 // the land key held this long
  glm::dvec3 from{0}, to{0};          // a take-off's or a landing's start and end
  float fromYaw = 0, toYaw = 0;
  std::string entryBody;              // (space: the body it is coming in to, once it's low enough)
  // docking with a station by flight (sim/ship_fly.cpp; sim/station_dock.h's path): the station, how far through (0..1),
  // where the ship came into the station's reach (its own frame: the design's origin there) and how it was turned then
  std::string dockKey;
  float dockU = 0, dockFromYaw = 0, dockFromPitch = 0;
  vec3 dockFrom{0};
  vec3 dockO{0}; float dockYaw = 0, dockPitch = 0;   // (the path's pose now, in the station's frame: what the sky and the station draw)
  json toJson() const;
  static ShipPose fromJson(const json& j);
  glm::dmat3 turn() const;            // ship -> the frame (air: from yaw, pitch, roll; space: q)
  vec3 forward() const { return vec3(turn() * glm::dvec3(0, 0, -1)); }
};

// the land under a column (global): its top, water over it; known false: not loaded yet
struct GroundSample { bool known = false; double top = 0; bool water = false; };
using GroundFn = std::function<GroundSample(double x, double z)>;

struct FlyEvents {
  bool tookOff = false, landed = false, landingStarted = false, exited = false, entered = false;
  bool pulseStart = false, pulseEnd = false, dry = false, held = false;   // held: unloaded land ahead, it waited
  int cells = 0;                      // fuel cells spent this step
  float launch = 0;                   // the launch thrusters' charge spent this step (a take-off)
  std::string say;                    // a word for the pilot ("no landing here: too steep")
};

// air: the rotation of yaw, pitch, roll (ship -> world)
glm::dmat3 airTurn(float yaw, float pitch, float roll);
// a quarter turn's yaw nearest this one
float quarterYaw(float yaw);

// a landing judged: the ground under the legs where the ship stands (at s.p's x, z, turned to yaw): too steep, water, too
// uneven; footY where its feet would stand
struct LandCheck { bool ok = false; std::string why; double footY = 0; float slopeDeg = 0; };
LandCheck landingCheck(const ShipFlightNums& N, glm::dvec3 at, float yaw, const GroundFn& ground, const ShipFootprint& fp);
// where a landing settles: the anchor's place so the ship's cells lie on the world's (a quarter turn, whole blocks)
glm::dvec3 landingSpot(glm::dvec3 at, float yaw, double footY, const ShipFootprint& fp);

// one step in a world's air (or standing landed: the lift takes it off, if the launch thrusters hold a take-off's charge).
// bandBase: the world band's base (global y); launch: the launch thrusters' charge now
void flyAir(const ShipFlightNums& N, ShipPose& s, const HelmIn& in, const GroundFn& ground, const ShipFootprint& fp,
            int bandBase, float gravity, float launch, float dt, FlyEvents& ev);

// a body near the ship in space, in the frame body's land frame (blocks)
struct SpaceBody { std::string key; glm::dvec3 c{0}; double r = 1000; bool landable = false; bool solid = true; };   // solid false: a station or a place in space (the pulse drive stops short of it, nothing else)
// the pulse drive's speed with `clear` blocks of clear space ahead
float pulseSpeedFor(const ShipFlightNums& N, double clear);
// one step in space: thrust, turning, the pulse drive; entered: low over a landable body (s.entryBody)
void flySpace(const ShipFlightNums& N, ShipPose& s, const HelmIn& in, const std::vector<SpaceBody>& bodies, int fuel,
              float dt, FlyEvents& ev);

// the land of a realm against its globe: the last place the ship left it, and the globe's angles there (longitude
// east, latitude north, radians); the first time, the landing ground (0, 0) is (0, 0)
struct GlobeMark { double x = 0, z = 0, lam = 0, phi = 0; };
// the globe's way up at (lam, phi) in the land frame, and the land's own east and south there
void globeBasis(double lam, double phi, glm::dvec3& east, glm::dvec3& up, glm::dvec3& south);
// out of the air at the edge: the ship put over the globe (exitAlt of its radius up), its way and turn carried; the mark
// set to where it left
void airToSpace(const ShipFlightNums& N, ShipPose& s, double radiusBlocks, GlobeMark& mark);
// into the air from space: the ship put at entryY over the land under it (the mark keeps the land where it was)
void spaceToAir(const ShipFlightNums& N, ShipPose& s, double radiusBlocks, const GlobeMark& mark, int realm, int bandBase);
// parked in orbit: its place over the body (the old orbit view's), level in the land frame
void orbitToSpace(const ShipFlightNums& N, ShipPose& s, double radiusBlocks);

} // namespace dq
