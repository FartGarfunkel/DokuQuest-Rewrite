// sim/ship_mind.h — the ship's mind (data/space/ship_mind.json): the voice of the ship you start aboard, at the wall
// terminal beside the teleporter pad. A new world's ship has it asleep: two seconds after you wake aboard it asks to be
// rebooted, a line each 14 seconds till its list runs out. Used (the terminal's own use, or its screen's REBOOT), it
// reboots and introduces itself, a line each 5 seconds (a use skips to the next); it asks for the main breaker, and once
// main power is back it tells you where the ship is and to beam down for what mends it. Used after that, its status: what
// the ship can reach (the world below; this system's worlds once the thrusters are mended; the galaxy with the jump coil)
// and what to do next. The teleporter answers only once it's awake. Each line it says goes to everyone aboard as a
// message and onto its screen (ui/screen_apps.cpp, the terminal's AI app), typed at its characters a second.
#pragma once
#include "common/common.h"
#include <string>

namespace dq {

class Level;
class Player;

bool shipMindAwake(Level& lv);
void shipMindTick(Level& lv, double dt);
// a use of the terminal: reboot it, the next line, or its status (the host's)
void shipMindUse(Level& lv, Player& p);
// main power just restored (sim/ship.cpp powerOn): woken if it wasn't, then the lines about the world below
void shipMindPowered(Level& lv, Player& p);

// what its screen shows: the line it's saying (id: a new line each time), how fast it types, whether more are waiting
struct MindView {
  bool awake = false, talking = false, more = false;
  int id = 0;
  std::string name, text, anim;
  float cps = 45;
};
MindView shipMindView(Level& lv);

} // namespace dq
