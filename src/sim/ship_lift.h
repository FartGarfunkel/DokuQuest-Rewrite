// sim/ship_lift.h — riding the ship's belly lift (a lift mount, e.g. lift_platform: assets/ship_parts/lifts.cpp draws its
// platform and well; its template lays the floor hatch in the deck over it). Landed (ground within reach under the
// platform), a player standing on the platform under the hatch who jumps is carried up through the hatch onto the deck;
// one standing on the hatch who uses it (or crouches) is carried down to the ground. The hatch opens as they pass and shuts behind
// them. The ride is the player's own movement (the controller runs it in place of walking), so a guest rides the same way;
// the outside's platform follows the local rider (shipLiftAt).
#pragma once
#include "common/common.h"

namespace dq {

class Level;
class Player;
struct PlayerInput;

// the ship's lift in the ship realm's world (global y): the platform's middle at the deck's foot, its half side, the hatch
struct ShipLift { bool has = false; vec3 centre{0}; float half = 1.2f; ivec3 hatch{0}; };
ShipLift shipLiftOf(Level& lv);
// the ground under the platform when the ship is landed: its top (global y); false in flight (none within reach)
bool shipLiftGround(Level& lv, const ShipLift& L, float& groundTop);
// one frame of a player's ride: starts one when they ask (jump on the platform, crouch on the hatch) and moves them;
// true while riding (the controller skips its own walking then)
bool shipLiftRide(Level& lv, Player& p, const PlayerInput& in, float dt);
// where the platform is for drawing: 0 down on the ground, 1 home under the hatch; < 0 no ride under way (then it rests
// as the ship stands: down landed, home in flight)
float shipLiftAt();
// landed: the spot on the ground under the lift's hatch, in the world the ship stands in (tests: client/test_script.cpp)
bool shipLiftGroundSpot(Level& lv, vec3& at, int& realm);
// a guest's ride (sim/content.cpp "shipHatch"): the host opens or shuts the hatch they're riding through, once checked
// (aboard, by the lift)
void shipLiftHatchAct(Level& lv, Player& p, bool open);

} // namespace dq
