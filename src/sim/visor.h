// sim/visor.h — what the helmet shows (the owner: "our suits show our oxygen ... and our helmets show first person"): the
// readout on the inside of its visor in first person (ui/visor_hud.cpp draws it on the glass, only while a helmet is worn)
// and the O2 light bar on the back of the helmet that everyone else sees (render/char_layer.cpp; from the air the others are
// told: Player::airPct, airFlags, sim/air_lines.h, sent by net/). The bands follow the suit's own warnings (sim/suit.cpp:
// a word at half, AIR LOW at a quarter and a chime every four seconds after it): green, amber from half, red from a quarter,
// the red pulsing once a second; on an air line it's filling, never low.
#pragma once
#include "common/common.h"
#include <string>

namespace dq {
class Level; class Player;

constexpr float O2_CAUTION = 0.5f, O2_LOW = 0.25f;   // amber under half the tank, red under a quarter
constexpr float O2_BLINK = 1.0f;                      // a low tank's pulse: once a second, lit its first half
constexpr float O2_WARN_PULSE = 4.0f;                 // the warning word's swell (the suit's chime every four seconds)
constexpr int O2_CELLS = 5;                           // the light bar's cells
enum O2Band : u8 { O2_GOOD, O2_AMBER, O2_RED };
O2Band o2Band(float frac, bool onLine);

// the light bar on a helmet's back: how many of its cells are lit, their colour, whether they're lit this moment
struct O2Bar { int cells = O2_CELLS; O2Band band = O2_GOOD; bool lit = true; };
O2Bar o2Bar(int airPct, u8 airFlags, double now);

// the visor's readout (lv may be null: no reading of the air out here)
struct VisorReadout {
  bool on = false;                     // a helmet worn (it has a tank: sim/suit.h)
  float air = 1, airSecs = 0, reserve = 0;   // the tank's share, its seconds, the Emergency Air reserve's seconds
  O2Band band = O2_GOOD; bool lit = true;    // its colour, and this moment of a low tank's pulse
  bool line = false; std::string lineName;   // on an air line ("SHIP", "OXYGENATOR", "POST")
  std::string place;                   // the air out here: "BREATHABLE", "THIN", "NONE", "TOXIC"
  bool sealed = false;                 // the visor shut
  bool pack = false, packLow = false, packFiring = false, adrift = false; float packFrac = 1;   // the jetpack
  std::string warn;                    // across the top ("" none): NO AIR, AIR LOW, TOXIC AIR
  float warnGlow = 1;                  // its swell (0.6..1)
};
VisorReadout visorReadout(Level* lv, const Player& p, double now);

} // namespace dq
