// sim/ship_alerts.h — what the ship is warning about now, read from its record (synced to guests, so every client aboard
// agrees) and the player's own state: a fault in flight (the breaker: power failure; the coil: a drive fault; the fuel
// line: a leak), the reserve power it wakes on, fuel running low, a room aboard that has lost its seal (a hull breach),
// a crewmate adrift too far from the ship, the suit's air running low. Each has a severity the way the references layer
// their warnings (a caution's chime, a warning's pulse, a critical klaxon): the sound (audio/ship_director.h), the helm's
// status screen (render/ship_screens_layer.cpp) and the tablet's banner all read this one list.
#pragma once
#include "common/common.h"
#include <string>
#include <vector>

namespace dq {

class Level;
class Player;

enum ShipAlertLevel : int { SHIP_CAUTION = 1, SHIP_WARNING = 2, SHIP_CRITICAL = 3 };

struct ShipAlert {
  std::string key;      // "power", "breach", "drive", "leak", "fuel", "emergency", "range", "air"
  int level = SHIP_CAUTION;
  std::string text;     // as the screens show it ("POWER FAILURE")
  bool tones = true;    // the ship sounds it (the suit's air warnings are the suit's own: sim/suit.cpp)
  float urgency = 0;    // 0..1: how pressing (the range pings quicken as you drift out)
};

// the ship's warnings now, the most severe first; p: the player to judge their own (a breach where they stand, their
// drift, their air), null for the ship's alone (the helm)
std::vector<ShipAlert> shipAlerts(Level& lv, const Player* p);
// the voice phrase that names an alert (audio/ship_sfx.cpp "ship_voice_*"), "" for none
const char* shipAlertVoice(const std::string& key);

} // namespace dq
