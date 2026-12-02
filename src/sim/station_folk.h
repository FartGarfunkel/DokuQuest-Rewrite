// sim/station_folk.h — a station's people (creature type "station_folk"): a keeper at every stall and room (the stalls of
// gen/station_realm.h: they stand behind their counter facing the walkway, turn to you when you come up), and travellers
// walking the decks, the concourse and the hangar's floor by the pads or sat in the crew rest. They're people of the
// creator's peoples dressed for space (their look from their seed: render/villager_layer.cpp), each with a name. They come
// when someone is aboard the station and go when everyone has left (not saved: the same ones come back, from the station's
// seed). Use one: it talks (data/space/station.json "talk": by its stall, the system's economy, wealth and trouble), and a
// keeper opens their stall's apps (its trade, the job board, the blueprints, the bank) on the tablet's pages.
//
// A folk's record (Entity::data "folk"): k its stall's kind or "traveller", s its seed, pi its people (an index the look
// takes modulo the peoples), n its name, at its spot [x, y, z] (global y), yaw, w its walk (travellers), sit (seated).
#pragma once
#include "common/common.h"
#include "common/fs.h"
#include <string>
#include <vector>

namespace dq {

class Level;
class Player;
class Entity;

const json* folkOf(const Entity& e);                    // data["folk"] or null
std::string folkLine(Level& lv, const Entity& e, int k);   // a thing it says (k: which of them)
std::string folkRoleName(const std::string& kind);       // "the fuel depot's keeper", "a traveller", ...
// the apps a keeper's stall opens (ui/station_apps.h keys and their stall): "trade" with its stall, "jobs", "blueprints", "bank"
json folkApps(const std::string& kind);
int stationFolkCount(Level& lv, int realm);             // how many are aboard (tests)
void registerStationFolk();                              // the creature's hooks and the system (core/init.cpp)

} // namespace dq
