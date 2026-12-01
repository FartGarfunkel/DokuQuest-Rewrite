// gen/station_realm.h — the waystation in home orbit (world type "station", the side realm REALM_STATION;
// gen/station_realm.cpp builds it, sim/station.cpp runs its services)
#pragma once
#include "common/common.h"

namespace dq {

constexpr int STATION_DECK_Y = 128;                     // band-local y you stand at aboard
constexpr int STATION_PAD_X = 0, STATION_PAD_Z = -21;   // the docking room's teleporter pad, set in the deck
inline vec3 stationStand() { return vec3(STATION_PAD_X + 0.5f, (float)STATION_DECK_Y, STATION_PAD_Z + 1.5f); }   // (band-local)
ivec3 stationLo();
ivec3 stationHi();
void registerStationWorldGen();

} // namespace dq
