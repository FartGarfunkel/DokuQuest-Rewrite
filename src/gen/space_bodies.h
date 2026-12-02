// gen/space_bodies.h — the home system's other worlds (space, stage 4; data/space/bodies.json): each a realm of its own,
// its land made by gen/planet_gen.cpp from its card, its place (gravity, air, warmth, radiation, sky) read by the game.
#pragma once
#include "common/common.h"
#include "common/fs.h"
#include "world/dims.h"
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
  json hops;                                   // shorter ways to a neighbour (a moon and its giant): {key: {cost, seconds}}
  int reach = 7;                               // the ship's repairs done before it can go there (sim/ship.cpp)
  std::string storms;                          // its weather when the card says ("lightning": a giant's storms); "" by its land
  json land;                                   // the generator's (gen/planet_gen.cpp)
  json life;                                   // its creatures (sim/space_life.cpp)
  json places;                                 // its places (gen/planet_gen.cpp builds them; the observatory's warden: sim/space_life.cpp)
  int orbitGlobe = -1;                         // the globe the ship sees under it in orbit (render/sky.cpp kinds; -1: by its key)
  std::string system;                          // a far world's star ("s3"); "" for the home system's
  // a far world's orbit round its star and its size (the system model, sim/system_model.h; home worlds' are in
  // data/space/home_system.json): radius of the orbit and of the world in the system's units, where it started (degrees)
  double orbitA = 0, orbitPhase = 0, orbitIncl = 0, radius = 0;
  std::string archetype;
  std::string parent;                          // a moon's planet ("s1048923745p1"); "" a world that goes round its star
};

const std::vector<BodyCard>& bodyCards();      // the home system's (data/space/bodies.json)
const BodyCard* bodyCard(const std::string& key);   // the home system's, or a far world's ("s3p1")
const BodyCard* bodyOfRealm(int realm);       // null: not one of the worlds (the home world, the ship...)
BodyCard cardFromJson(const std::string& key, const json& b);   // a card from its data (bodies.json's form)

// ---- the stars past the home system (gen/space_systems.cpp; data/space/archetypes.json). The six near stars every save
// has ("s0".."s5": near enough for the jump coil, in three rings toward the core, each with two to four worlds); a near
// world is a realm of its own: REALM_FAR0 + its star's index * FAR_PLANETS + its own, its station REALM_FAR_STATION0 +
// index. Past them the open galaxy (gen/galaxy.h): every other star ("s" + 1000 + its packed address), its system rolled
// when first asked for, its realms handed out the first time the ship sets off for it ----
constexpr int REALM_FAR0 = 32, FAR_SYSTEMS = 6, FAR_PLANETS = 8;
constexpr int OPEN_PLANETS = GALAXY_REALMS - 1;   // an open star's worlds at most (its station takes its last realm)
struct StarSystem {
  std::string key, name, star;                 // "s3", "Velor", "a red dwarf"
  int index = 0, ring = 1;                     // ring 1 near, 3 far: harder worlds, rarer finds (an open star: ring -1, its
                                               // index its packed address)
  vec3 starCol{1};
  std::vector<std::string> worlds;             // its worlds' keys, "s3p0" ...
  int jumpCost = 12; float jumpSeconds = 50;   // a near star's fuel cells and seconds from home (a jump's are by its distance)
  bool station = false;                        // a station in orbit there (its key "s3st")
  // where it is and what it is (gen/galaxy.h)
  bool open = false;                           // one of the open galaxy's (not one of the six near stars)
  glm::dvec3 pos{0};                           // light-years, the galaxy's frame
  std::string cls = "amber";                   // its colour class: amber red green blue violet
  double coreLy = 45000; int band = 0;         // how far from the core, and its band toward it (0 the rim)
  int suns = 1;                                // (an open star's roll: 1, 2 or 3)
  std::string people = "settled";              // settled, abandoned or empty (an open star's roll by its colour)
  bool pirates = false, centre = false;
  int prime = -1;                              // its rich extra world (its place in worlds), -1 none
  std::vector<bool> ringed;                    // its worlds with rings
  std::vector<int> moonOf;                     // an open star's: each of its worlds' planet (its place in worlds) when it is a
                                               // moon of it, -1 a planet; its moons come after its planets
  std::string stationKey() const { return key + "st"; }
  std::string stationName() const { return name + " Station"; }
};
// a star's realms: its nth world's and its station's (-1: an open star the ship has never set off for, or no such)
int starWorldRealm(const StarSystem& s, int n);
// an open star's moon (its nth world, a moon of one of its planets): its address (the planet's body, its own moon number, a
// moon's kind of world: airless, icy, dead, now and then volcanic or crystal) for its record (gen/planet_record.h); false: a
// planet (the address untouched)
struct PlanetAddress;
bool farMoonAddress(const StarSystem& s, int n, PlanetAddress& a);
int starStationRealm(const StarSystem& s);
const StarSystem* systemOfStation(const std::string& key);   // "s3st" -> its star; null otherwise
void setGalaxySeed(i32 seed);                 // the open world's (sim/level.cpp, before anything asks)
// far worlds this save keeps on the land they had before the planet records ({"s0p1": 1}: an archetype's card, land and
// look, so its saved chunks meet land made the same way); every other far world's card is its record's (sim/level.cpp)
void setFarLandVersions(const json& v);
// the land a far world keeps in this save: 0 its record's (with its far life), 1 an archetype's (set foot on before the
// records), 2 its record's without its far life (set foot on before it: gen/far_life.h)
int farLandVersion(const std::string& key);
const std::vector<StarSystem>& starSystems();   // the six near stars
const StarSystem* starSystem(const std::string& key);   // a near star or an open one ("s3", "s1048923745"); null: none
const StarSystem* systemOfWorld(const std::string& worldKey);   // a far world's star; null for the home system's

// weather on other worlds (gen/space_systems.cpp): what storms a world has (0 none, 1 dust, 2 snow, 3 lightning), and how hard one blows
// now (0..1) by its own clock: about a third of the ten-minute stretches bring one, building and fading over a minute
int bodyStormKind(const BodyCard& b);
float bodyStorm(const BodyCard& b, i32 seed, i64 day, double time, int& kind);

void registerPlanetWorldGen();                // world type "planet" (gen/planet_gen.cpp)

} // namespace dq
