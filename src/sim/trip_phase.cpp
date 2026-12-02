// sim/trip_phase.cpp — see trip_phase.h
#include "sim/trip_phase.h"
#include "sim/level.h"

namespace dq {

TripPhase tripPhase(const LevelInfo& info) {
  TripPhase P;
  if (!info.data.is_object() || !info.data.contains("ship") || !info.data["ship"].is_object()) return P;
  const json& rec = info.data["ship"];
  P.from = rec.value("orbit", std::string("home"));
  if (!rec.contains("travel") || !rec["travel"].is_object()) return P;
  const json& T = rec["travel"];
  P.to = T.value("to", std::string("home"));
  P.jump = T.value("jump", false); P.crawl = T.value("crawl", false);
  P.t = T.value("t", 0.0); P.cruise = std::max(0.0, T.value("cruise", 20.0));
  P.left = std::max(0.0, TRIP_CHARGE_S + P.cruise - P.t);
  P.kind = P.t < TRIP_CHARGE_S ? TripPhase::CHARGE : TripPhase::CRUISE;
  return P;
}

} // namespace dq
