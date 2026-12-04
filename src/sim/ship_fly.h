// sim/ship_fly.h — the ship flown in the world (sim/ship_fly.cpp): the model of sim/ship_flight.h stepped on the host with the
// pilot's input from the captain's seat (the helm), the handovers between a world's air and space, fuel, the crew told,
// the pose kept in the world's record (lv.info.data["flight"]) and sent to guests 20 times a second. Everything that draws
// or crosses between the ship and the world it's in reads the pose here:
//   - render/ship_outside_layer.cpp: aboard, the world outside drawn through the pose; outside, the ship drawn at it
//   - render/sky.cpp: in space, the sky from where the ship is, turned with it (shipFlightSkyTurn)
//   - render/hull_layer.cpp: the gear and ramp let down by the pose's gear
//   - sim/controller.cpp: the helm takes the pilot's input; walking down the ramp and out (shipCrossing)
// The travel effects (space-look) read shipFlightInfo: the phase, the speed, the pulse charge.
#pragma once
#include "sim/ship_flight.h"

namespace dq {

class Level; class Player; struct PlayerInput; struct LevelInfo; struct SkyTurn;

// the pose now (host: this tick's; a guest: as the host last sent it)
const ShipPose& shipPoseOf(Level& lv);
// the pose for drawing at this moment: between the last two ticks (the guest's: between the last two it heard)
ShipPose shipPoseDrawn(Level& lv, double now);
// the hull about its anchor: the design's bounds, its legs' foot (gen/ship_realm.h, sim/ship_modules.h)
ShipFootprint shipFootprint(Level& lv);
// the same for any ship: its layout (gen/ship_realm.h) and assembly (its legs' foot; null: the scout's)
ShipFootprint shipFootprintOf(const struct ShipLayout& L, const struct ShipAssembly* A);

// the ship realm placed in the world it's in (air, landed): outer = R (ship - anchor) + p
struct ShipXform {
  bool on = false;
  int realm = -1;
  glm::dvec3 anchor{0}, p{0};
  glm::dmat3 R{1};
  glm::dvec3 toOuter(glm::dvec3 q) const { return R * (q - anchor) + p; }
  glm::dvec3 toShip(glm::dvec3 q) const { return glm::transpose(R) * (q - p) + anchor; }
  glm::dvec3 dirToOuter(glm::dvec3 d) const { return R * d; }
  glm::dvec3 dirToShip(glm::dvec3 d) const { return glm::transpose(R) * d; }
};
bool shipOuterXform(Level& lv, ShipXform& out, const ShipPose* pose = nullptr);
// the ship hanging over a round world (parked in orbit at the start, or left in space near it, under 4,000 up): where it
// is in that world's own terms, as if flying in its air. render/hull_layer.cpp draws it there and someone flying up
// (creative) can reach it and come aboard by touching its hull (sim/ship.cpp shipBoardFromOutside)
bool shipParkedOverXform(Level& lv, ShipXform& out, const ShipPose* pose = nullptr);
// coming down in space over a world with land (the last few thousand blocks): its realm and the land spot under the ship, as
// the hand-over into its air will put her (render/ship_outside_layer.cpp streams and meshes it ahead, so the land is in)
bool shipLandBelow(Level& lv, int& realm, glm::dvec3& at, const ShipPose* pose = nullptr);
// in space: the sky from where the ship is (its place in the system, turned with it), for render/sky.cpp; place: the body
// whose land frame it flies in
bool shipFlightSkyTurn(Level& lv, std::string& place, SkyTurn& out, const ShipPose* pose = nullptr);
// the frame a ship flies in out in space (a pose's p and q): centred on the body, its axes still in the star system (the
// body's spin axis up), not turning with the land's day; system -> frame M
bool shipFlightFrame(const LevelInfo& info, const std::string& key, glm::dvec3& c, glm::dmat3& M, double& r, double ahead = 0);

// ---- the helm ----
// sitting in the captain's seat aboard (a seat whose block is the helm)
bool atHelm(Level& lv, const Player& p);
// the ship answers the helm: the repairs it needs (the hull and the cargo beam), power, not under way, not docked
bool shipFlyable(Level& lv, std::string* why = nullptr);
// the pilot's input this frame (the controller calls it while they sit at the helm). True: the helm took the movement and
// the look (the head stays on the glass); ownsSneak: sneak is the ship's (down / land in the air), not getting up
bool shipHelmInput(Level& lv, Player& p, const PlayerInput& in, float dt, bool* ownsSneak = nullptr);
// at the helm with the ship flying (air or space): the look steers it
bool shipHelmSteers(Level& lv, const Player& p);

// ---- what the effects and screens read (space-look's travel layer: the phase, the speed, the pulse) ----
struct ShipFlightInfo {
  FlyMode mode = FlyMode::Orbit;
  FlyPhase phase = FlyPhase::Idle;
  std::string body;
  float speed = 0;          // blocks a second (the pulse drive's too)
  float pulseCharge = 0;    // 0..1 while it charges
  float altitude = -1;      // over the land (air) or the body's surface (space), blocks; -1 unknown
  float gear = 1;           // 1 down .. 0 stowed
  bool piloted = false;     // someone at the helm
  float launch = 0, launchMax = 200, launchCost = 50;   // the launch thrusters' charge, its most, a take-off's cost
};
ShipFlightInfo shipFlightInfo(Level& lv);
// the launch thrusters' charge (200 full; a take-off 50; it fills again by itself over 1,440 s), and a fuel cell from that
// player's hand into it (used on the drive core aboard: 400, so a cell fills them; a guest's goes to the host)
float shipLaunchCharge(Level& lv);
bool shipLaunchRefill(Level& lv, Player& p);

// ---- walking between the ship and the world it stands in (the controller, after each move) ----
// the ramp's floor under a player aboard (landed), the hull solid from outside, and the crossing either way
void shipCrossing(Level& lv, Player& p, float dt);
// the same for any landed ship: its rooms' realm, its pose, layout and footprint (sim/visitor_ships.cpp: a visiting ship)
// groundAt: a point of the ship's rooms to its place in the world (oy) and the land's top under it (gy): the ramp's foot let
// down to uneven land as it's drawn
using ShipGroundAt = std::function<bool(glm::dvec3 shipPt, double& outerY, double& groundY)>;
void shipCrossingOf(Level& lv, Player& p, int shipRealm, const ShipPose& s, const struct ShipLayout& L, const ShipFootprint& fp, const ShipGroundAt& groundAt = {}, bool rampOpen = true);
// the airlock's floor hatch and its ramp, let down landed at the button on the airlock's wall (sk_ramp_button) and folded
// up again at lift-off: whether the design's way out is such a hatch, whether it's open now (its cells, as a guest sees
// them too; true for a doorway in a wall), and the button pressed (the host's: a guest's use reaches it as the host's)
bool shipRampHatch(Level& lv);
bool shipRampOpen(Level& lv);
void shipRampButton(Level& lv, Player& p);
// the top of the ramp aboard (the doorway's sill, just inside), facing down it: false if the design has no ramp
bool shipRampTop(Level& lv, vec3& at, float& yaw);

// ---- set straight (sim/ship_debug.cpp /ship fly, playtests, nav trips) ----
void shipFlightToOrbit(Level& lv);                       // parked over ship.orbit (a nav trip sets off; arrival)
// over the landing ground of `place` (or x, z there), coming down to land on its own
bool shipFlightTouchdown(Level& lv, const std::string& place, double x, double z, bool at, std::string* why = nullptr);
bool shipFlightSpace(Level& lv);                         // from orbit to flying in space (as the helm's first push)
bool shipFlightAim(Level& lv, const std::string& body);
void shipPulseEncounterNext(Level& lv);   // (playtests: the pulse drive's next second meets the system's derelict: sim/ship_fly.cpp encounters)
bool shipFlightAimAt(Level& lv, glm::dvec3 at);           // (playtests: the nose on a point of the frame she flies in)
bool shipFightTrack(Level& lv, bool on);
std::string shipFlightLineNote(Level& lv, const std::string& key);   // (debug: how far, and how near the line passes the bodies)                  // (playtests: the nose kept on the nearest raider's lead)    // (playtests: in space, the nose turned to a body)
// the beam can reach the world under the ship (in orbit, near a body in space, in its air, landed on it)
bool shipBeamInRange(Level& lv);
// the land's top under a point of the ship realm, in the world the ship stands in or flies over (the chase camera kept out
// of a hill); false: not in a world, or that land isn't loaded
bool shipOuterGroundAt(Level& lv, glm::dvec3 shipPt, double& outerY, double& groundY);

// a place's own space (blocks from where the ship parks there, along its world's land axes: the system's traffic) into the
// ship realm's (from its middle) as the ship is now: parked, as it is; flying free near that world, turned and moved with
// the ship so the traffic stays where it is in the world (dir: a way, turned only; the raiders keep to the ship, turned)
glm::dvec3 shipPlaceToRealm(Level& lv, const std::string& place, glm::dvec3 v, bool dir = false, const ShipPose* pose = nullptr);

// a place in space's own frame (its spot, its world's land axes) against the ship realm's, as the ship is now: realm point =
// the realm's middle + T x + off. Parked at it: T 1, off 0; flying free in its system: turned and moved with the ship.
// false: neither (another system, under way, in a world's air)
struct SpacePlace;
bool shipPlaceFrame(Level& lv, const SpacePlace& P, glm::dmat3& T, glm::dvec3& off, const ShipPose* pose = nullptr);

// flying free in space round a round planet (world/cube_sphere.h): its own space (the planet's centre at 0, blocks) into
// the ship realm's as the ship is drawn (realm point = off + T x), and its layout; false: not over a round planet
struct CubeSphere;
bool shipRoundPlanetFrame(Level& lv, double now, glm::dmat3& T, glm::dvec3& off, const CubeSphere*& S, int* realm = nullptr);
// flying free: how far the ship is from a station's middle, a place in space or a body's centre (blocks); < 0: not known
double shipDistanceTo(Level& lv, const std::string& key);

// ---- the ship's fight (sim/ship_combat.h), for the HUD, the dash and the drawing ----
struct CombatState;
const CombatState& shipCombatOf(Level& lv);
// a point of the frame the ship flies in (its body's land frame) in the ship realm, as the ship is (pose: the drawn one)
glm::dvec3 shipFrameToRealm(Level& lv, glm::dvec3 framePoint, const ShipPose& pose);
glm::dmat3 shipFrameTurn(const ShipPose& pose);   // (the frame's axes -> the ship realm's)
// flying free with a pirate raid on where she is: its raiders are real ships fought here (space_traffic.h stands back)
bool shipCombatOwnsRaid(Level& lv);

// a guest's game: the pose the host sent (net/client.cpp)
void shipFlightFromNet(Level& lv, const json& j);
json shipFlightNetState(Level& lv);   // (the host's: what goes out; null while parked and unchanged)

void registerShipFly();

} // namespace dq
