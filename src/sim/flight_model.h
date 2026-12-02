// sim/flight_model.h — flying where nothing holds you up or slows you down: the suit's thrusters out round the ship, and
// the ship's own free flight when it comes (docs/research/OPEN_SPACE_NOTES.md 2.3-2.7, SUIT_AIR_PACK_NOTES.md 5). One
// model for both, its numbers in data/space/flight.json (tools/port/space_flight.py):
//   * thrust: the way you push, building up at `accel` toward `top` (a half push: half of each); boost (sprint) pushes
//     harder toward `boostTop` and burns `boostBurn` times the fuel
//   * dampening, on by default: let go and the thrusters bring you to a stop by themselves (a firm pull at `brake` while
//     you're quick, easing off over `settle` seconds as you slow, `floor` for the last of it: half a second to a second
//     from cruising); while you push they cancel any drift sideways and pull you back to `top` if you're over it, so you
//     go where you look
//   * dampening off (drift): nothing fires but what you push; you keep your way until you push against it. Thrust still
//     builds only to `top` along the way you push (no faster than the thrusters can carry you), what you had stays
//   * no fuel: nothing fires at all, you drift
// Fuel a second: `burn` x the push (x `boostBurn` boosting), and `dampBurn` x `burn` while the dampers pull their hardest.
#pragma once
#include "common/common.h"
#include <string>

namespace dq {

struct FlightModel {
  std::string key;
  float accel = 6, top = 7;            // thrust, blocks a second each second; the speed it carries you to
  float boostAccel = 12, boostTop = 11;
  float brake = 12;                    // the dampers' firmest pull (and the pull back to top speed)
  float settle = 0.15f, floor = 2;     // the dampers' ease near the stop (seconds), the last of it (b/s each second)
  float burn = 1, boostBurn = 2, dampBurn = 0.5f;
};
// the model by its key (data/space/flight.json "models"); an unknown key: the built-in numbers above
const FlightModel& flightModel(const std::string& key);

struct FlightIn {
  vec3 want{0};        // the way pushed, in the world (length 0..1: a stick's half push is half the thrust and top)
  bool boost = false;  // sprint held
  bool damp = true;    // the dampers on
  float fuel = 1e9f;   // what's left (none: nothing fires)
};
struct FlightOut {
  float fuel = 0;            // used this step
  bool thrust = false;       // pushing (the jets burning)
  bool correct = false;      // the dampers working (the little puffs)
  bool boosting = false;
  vec3 push{0}, fix{0};      // the change in speed this step from the push, from the dampers (b/s; the puffs blow the other way)
};
// one step of dt seconds: vel changed in place
FlightOut flightStep(const FlightModel& m, const FlightIn& in, vec3& vel, float dt);

// the dampers' pull on `excess` b/s of unwanted speed over dt: how much of it they take off this step
float flightDamp(const FlightModel& m, float excess, float dt);

} // namespace dq
