// sim/suit.h — the space suit (space, stage 3; docs/research/SPACE_IDEAS_2.md part b, SUIT_AIR_PACK_NOTES.md): three
// pieces worn in Player::suit over the armour (0 helmet, 1 suit, 2 boots; tools/port/space_suit.py), what they add up to,
// what the air is where you are, and the helmet's tank.
//
// Air: where there's none (open space round the ship; a room whose seal has gone) you breathe the helmet's tank first,
// then hold your breath as under water (AIR_MAX), then choke: a tenth of your health a second, armour or not. Breathable
// air fills the tank again, a quarter of it a second; a helmet without a sealed suit under it loses its air twice as fast.
// The visor drops at once when the air goes bad, and lifts once you've had good air for half a second.
#pragma once
#include "common/common.h"
#include "common/fs.h"

namespace dq {

class Level;
class Player;

struct SuitStats {
  float airMax = 0;               // the helmet's tank, seconds (0: no helmet): (its own + the oxygen tanks fitted) x the reserve module
  float airHelmet = 0, airTanks = 0, airMul = 1;   // (what makes it up: the helmet's own, the tanks', the Air Reserve Module's share)
  float airUse = 1;               // the tank drawn on this much faster (the Rebreather tech: less)
  float reserveMax = 0;           // the Emergency Air tech's reserve, seconds (a helmet worn)
  bool seal = false;              // the suit is sealed (without it the tank leaks out twice as fast)
  float warmLo = -1e9f, warmHi = 1e9f;   // the warmth it keeps you in, degrees C (no suit: any)
  int rad = 0, pressure = 0;      // radiation shield, pressure rating
  float energy = 0; int sockets = 0;
  bool grip = false, mag = false; // the boots: no slipping; magnetic soles
  float fall = 0;                 // the boots: the share of a fall's harm they take off
  float def = 0;                  // the pieces' own defence
  int mk = 0;                     // the suit piece's Mk (0: none)
  // its modules (sim/suit_modules.cpp; tools/port/space_modules.py), what they add already counted in the numbers above
  std::vector<std::string> mods;
  std::vector<std::string> tech;  // the rolled upgrades among them ("jet_b#01234": core/tech_modules.h), what they add counted too
  bool signal = false, gel = false, spores = false;   // the beacon reaches you underground; hazards' harm healed back; poison air thin
};
SuitStats suitOf(const Player& p);
// the modules fitted to a suit piece (its stack's tag "mods"); the tooltip's line for them ("Modules 2/3: Heater, ...")
std::vector<std::string> suitModsOf(const struct ItemStack& piece);
std::string suitModsLine(const struct ItemStack& piece);
bool suitModuleUse(struct UseCtx& u);   // a module used from the hand (fitted), or a suit bench (all taken out)

enum class PlaceAir : u8 { Breathable, Thin, None, Poison };
const char* placeAirName(PlaceAir a);
// the open air of a realm, the one place every world's air is read from (its card today; a planet's record will feed the
// card): the home world and its side realms breathe; another world its card's ("thin": the tank drawn on a quarter as fast;
// "none" or "poison": all of it); the ship and the stations, open space outside their sealed rooms
PlaceAir realmAir(int realm);
// the air where the player's head is now: the home world breathes; aboard the ship, inside its sealed hull (its life
// support) it does and outside it is open space; a room's own seal decides wherever there's no air outside it
PlaceAir placeAir(Level& lv, const Player& p);

// the gravity where the player is (1 the home world's): aboard the ship its gravity plating works in its sealed rooms;
// out past them (open space, a breached room, an airlock open to space) there is none (sim/space_move.cpp)
float placeGravity(Level& lv, const Player& p);


// how warm it is where the player is (degrees C) and the radiation reaching them (0-5): the home world's are mild and
// harmless; another world's come from its card (day and night by its own sun, deep under the rock, its polar caps, beside
// lava); the ship's sealed rooms are warm, open space round the home world cold
struct PlaceClimate { float temp = 15; int rad = 0; bool harmless = true; };
PlaceClimate placeClimate(Level& lv, const Player& p);
// the suit against the place, dt seconds: the exposure meter rises by the degrees outside your suit's range / 10 a second
// (no suit: -10 to 40 C) and falls by 20 a second within it; at 100 it hurts. What your suit doesn't shield of the
// radiation adds to your dose. Returns the harm to do now (a twentieth of your health a second while the meter is full)
float suitHazards(Level& lv, Player& p, float dt);

// a breath of the place, dt seconds (PlayerController::breathe): the tank drawn on or filled, the visor up or down, the
// warnings. On another world's bad air within reach of your ship or a linked tether post (sim/air_lines.h) you're on the
// air line: the tank holds and fills, 10 seconds of air a second. When the tank runs dry the Emergency Air tech's reserve
// opens. Returns true when the player's own breath is being used (no air and no tank left, or the head under water with
// none in the tank)
bool suitBreathe(Level& lv, Player& p, float dt, bool eyesUnderWater);
// the Emergency Air tech's reserve into the tank now (its button; by itself when the tank runs dry): false if there's none
bool suitOpenReserve(Level& lv, Player& p);

} // namespace dq
