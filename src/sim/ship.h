// sim/ship.h — the ship's state the screens read and the trips they start (sim/ship.cpp): where it orbits, its fuel, the
// places it can go and what each costs (the nav table's screen, ui/nav_screen.cpp).
#pragma once
#include "common/common.h"
#include <string>
#include <vector>

namespace dq {

class Level;
class Player;

constexpr int SHIP_FUEL_MAX = 40;   // fuel cells the tank holds (two tanks' worth)

struct NavDest {
  std::string key, name, kind, notes;   // "home" or a world's key (gen/space_bodies.h)
  int tier = 0, rad = 0;
  float gravity = 1, tempDay = 15, tempNight = 5;
  std::string air = "breathable";
  int cost = 0;          // fuel cells there
  int costBack = 0;      // and from there home
  float seconds = 0;     // the cruise
  bool here = false;     // where the ship is now
  bool can = false;      // it can go (fuel enough, the systems mended, nobody left below)
  bool crawl = false;    // home on the generator alone, slowly (no fuel)
  std::string why;       // why not, or a warning
};

std::string shipOrbitKey(Level& lv);         // "home", "moon", ...
std::string shipOrbitName(Level& lv);
int shipOrbitRealm(Level& lv);               // the realm under the ship: the home world's or the world's
int shipFuel(Level& lv);
bool shipInTransit(Level& lv);
float shipTransitLeft(Level& lv);            // seconds till it arrives
std::vector<NavDest> navDestinations(Level& lv);
// set off (the nav table's engage): false and a message to the player if it can't
bool shipTravel(Level& lv, Player& p, const std::string& to);

} // namespace dq
