// render/folk_look.h — a station's people's looks (sim/station_folk.h): a person of the creator's peoples from their seed
// (assets/char_creator.h ccNewLook, ccApplyPeople: their tones, their usual parts and build), dressed for space by what
// they do: the keepers in station coats and work shirts in the station's greys and teals, the mechanics and the depot's
// hands in coveralls with gloves and a tool belt, the medic in white over teal, travellers in flight jackets and roll
// necks. Painted once into a skin (its parts carried in it) and registered as "folk:<seed>:<people>:<kind>".
#pragma once
#include "common/fs.h"
#include <string>

namespace dq {
std::string folkSkinRef(const json& folk);
} // namespace dq
