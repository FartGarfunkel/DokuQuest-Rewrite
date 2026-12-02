// assets/derelict_hull.h — a derelict freighter's outside (stream 10; its rooms: gen/derelict_realm.h), low-poly in the
// ships' and stations' plated style: a long faceted hull round its rooms (its hangar's mouth on its port flank where the rooms
// have it), a tapered prow, a bridge tower aft, the engine block with its cold nozzles, cargo containers racked along its
// back, one section of it broken through to the girders; plates scorched dark or gone, its windows dead, a few red lights
// still blinking. Painted with the hulls' pictures (the Base pack's metals), laid a picture a block by position. Its space is
// the derelict realm's (band-local blocks). No GL: render/space_places_layer.cpp draws it from the ship alongside, and from
// further off in the sky where it really is.
#pragma once
#include "assets/ship_hull.h"

namespace dq::hull {

const Model* derelictHull(u64 seed);       // built once per derelict (by its seed), kept
vec3 derelictHullCentre();                 // its middle (band-local), and how far it reaches from there
float derelictHullRadius();
vec3 derelictParkSpot();                   // where a ship alongside sits (band-local): off its port flank, its mouth ahead
// its hazards' looks (sim/derelict.h), each about its own middle: a floater (a spiked mine, its red band glowing), a turret
// (hung from its top at y 0: a mount, a dome, twin barrels toward -z, a red eye), a pool of slime (flat on the floor, glowing)
const Model* derelictHazardModel(const std::string& kind);

} // namespace dq::hull
