// sim/celestial.h — the home system's sky as orbits (docs/PLAN_TOWNS_DUNGEONS_SPACE.md, space stage 1). The home world
// turns once a day and goes round its sun once a year (data/space/home_system.json: 28 days, its axis tilted, the
// world's latitude): the sun's path rises higher and the days run longer in summer, lower and shorter in winter. The moon
// goes round on a tilted orbit (its phase and the way it's lit come from where the sun is; now and then it passes in
// front of the sun, or into the world's shadow); the sibling planets go round the sun and wander against the stars, and
// the stars turn about the pole. All of it is a pure function of the world's clock and its seed: the same on every
// machine, nothing sent over the network.
//
// Directions are in the sky over the world: x east, y up, z south (the old sun rose at +x and stood to the south at noon).
#pragma once
#include "common/common.h"
#include <string>
#include <vector>

namespace dq {
class Level; struct LevelInfo;

struct SkyPlanet { vec3 dir{0, 1, 0}; vec3 col{1}; float size = 2; float bright = 1; std::string key; };
struct SkyView {
  vec3 sunDir{0, 1, 0};
  vec3 moonDir{0, -1, 0};
  float moonLit = 1;         // the share of the moon's face lit: 0 new .. 1 full
  int moonPhase = 0;         // 0 full, 1-3 waning, 4 new, 5-7 waxing (the old phases' numbering: shader packs, the harvest moon)
  float moonSize = 14;       // its disc, as the sun's billboard size is 14
  float eclipse = 0;         // how much of the sun the moon covers (0..1; 1 total)
  float lunarEclipse = 0;    // how far the moon is into the world's shadow (0..1)
  glm::mat3 starRot{1};      // a direction in the sky -> the stars' own frame (they turn with the world)
  std::vector<SkyPlanet> planets;
  float yearPhase = 0;       // 0..1 through the year (0: the spring equinox... at equinoxDay)
};

// the home system's orbits at a moment, in the plane the home world goes round in (x, y in it, z its north; the sun at the
// origin, the home world's orbit 1 across): both the sky over home (homeSkyView) and the system model every other sky,
// the view from orbit and the ship's travel read (sim/system_model.h) are made from this
struct HomeEphemeris {
  double T = 0;                          // days on the world's clock
  float yearPhase = 0;
  glm::dvec3 sunFromHome{1, 0, 0};       // unit, home -> the sun (home is at minus this)
  glm::dvec3 moonFromHome{-1, 0, 0};     // unit, home -> the moon
  double moonElong = 0;                  // the moon's angle round from new (radians)
  glm::dvec3 moonPole{0, 0, 1};          // its orbit's north (it keeps one face to home: its own axis)
  std::vector<glm::dvec3> planets;       // each sibling planet's place (home_system.json order)
  std::vector<std::string> planetKeys;
  glm::dmat3 eqToSky{1}, eclToSky{1};    // a direction in the equator's / the plane's frame -> the sky over the home land
};
HomeEphemeris homeEphemeris(const LevelInfo& info, double ahead = 0);

// the world's rule "realSky" (on unless set false): the sky from the orbits; off, the old fixed circle
bool realSkyOn(const Level& lv);
// the sky now (or `ahead` seconds on); for the home world's land and its open sky bands
SkyView homeSkyView(const Level& lv, double ahead = 0);
// the sun's height: the sine of its altitude (-1..1), with an eclipse darkening it; the sky's daylight follows it
float homeSunHeight(const Level& lv);
float homeEclipse(const Level& lv);
int homeMoonPhase(const Level& lv);   // 0..7 as SkyView::moonPhase (realSky off: the day's count, as before)
// (the same from a world's info alone: its clock, seed and rules)
bool realSkyOn(const LevelInfo& info);
SkyView homeSkyView(const LevelInfo& info, double ahead = 0);
float homeSunHeight(const LevelInfo& info);

} // namespace dq
