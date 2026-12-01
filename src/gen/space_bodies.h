// gen/space_bodies.h — the home system's other worlds (space, stage 4; data/space/bodies.json): each a realm of its own,
// its land made by gen/planet_gen.cpp from its card, its place (gravity, air, warmth, radiation, sky) read by the game.
#pragma once
#include "common/common.h"
#include "common/fs.h"
#include <string>
#include <vector>

namespace dq {

struct BodyCard {
  std::string key, name, shortName, kind, notes;
  int realm = -1, tier = 0;
  float gravity = 1;
  std::string air = "breathable";              // breathable thin none poison
  float tempDay = 15, tempNight = 5, tempDeep = 10, tempCaps = -40, tempLava = 200;
  int rad = 0;
  float dayDays = 1;                           // its day, in home days
  std::string skyKind = "space", globe;        // space: black and starry; thin: a hazy sky (haze: its day colour)
  float globeSize = 12;
  vec3 haze{0}, night{0}, dust{0.5f};
  float tripSeconds = 30; int tripOut = 5, tripBack = 5;   // from home orbit
  json land;                                   // the generator's (gen/planet_gen.cpp)
  json life;                                   // its creatures (sim/space_life.cpp)
  json places;                                 // its places (gen/planet_gen.cpp builds them; the observatory's warden: sim/space_life.cpp)
};

const std::vector<BodyCard>& bodyCards();
const BodyCard* bodyCard(const std::string& key);
const BodyCard* bodyOfRealm(int realm);       // null: not one of the worlds (the home world, the ship...)

void registerPlanetWorldGen();                // world type "planet" (gen/planet_gen.cpp)

} // namespace dq
