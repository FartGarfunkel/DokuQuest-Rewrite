// sim/trip_phase.h — where the ship's trip is, read from its record (sim/ship.cpp keeps the trip; nothing here changes it):
// the drive's spool-up or the jump coil's charge, the cruise (or the jump), and how far through each. The travel effects
// (render/travel_fx_layer.cpp), the sky on the way (render/sky.cpp) and the trip's sounds hang on this alone, so the trip's
// own rules can change underneath without them.
#pragma once
#include "common/common.h"
#include <string>

namespace dq {
struct LevelInfo;

constexpr double TRIP_CHARGE_S = 3.0;   // the spool-up before the cruise (sim/ship.cpp tripTick: "cruising" from t = 3)

struct TripPhase {
  enum Kind { NONE, CHARGE, CRUISE } kind = NONE;
  bool jump = false, crawl = false;
  double t = 0;           // seconds since it set off (it stops while a fault stalls the drive)
  double cruise = 0;      // the cruise's length, after the charge
  double left = 0;        // seconds to arrival
  std::string from, to;   // the place it left (its orbit) and where it is going
  bool on() const { return kind != NONE; }
  double charged() const { return std::min(1.0, t / TRIP_CHARGE_S); }                       // 0..1 through the charge
  double through() const { return cruise > 0 ? std::clamp((t - TRIP_CHARGE_S) / cruise, 0.0, 1.0) : 0.0; }   // 0..1 through the cruise
};

TripPhase tripPhase(const LevelInfo& info);

} // namespace dq
