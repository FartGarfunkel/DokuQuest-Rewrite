// sim/system_model.h — one model of a star system for everything that needs to know where its bodies are: the sun and
// every planet and moon, each on its real orbit, at any moment, in one frame (the system's plane: x and y in it, z its
// north; the sun at the origin; the home world's orbit 1 across). The sky from any world, the view from orbit, the ship's
// travel and the nav map all read the same places, so what you see in the sky is where it really is and where the ship
// goes. Bodies are drawn at their real size from where they are (a radius over a distance, both in the system's units),
// so a world grows as you near it and a giant looms only over its own moons.
//
// The home system: data/space/home_system.json (its orbits are sim/celestial.cpp's: the home sky is made from the same
// ephemeris). A far star's: its worlds from gen/space_systems.cpp (each world's orbit and radius rolled from the galaxy's
// seed). Looks and sky colours: data/space/sky_kit.json (our own palettes).
#pragma once
#include "common/common.h"
#include <string>
#include <vector>

namespace dq {
struct LevelInfo;

// how a body is painted on its faceted globe (data/space/sky_kit.json looks; render/sky_bodies.cpp)
struct BodyLook {
  std::string key;
  std::string type = "cratered";   // terran, cratered, clouded, desert, gas, volcanic, ice, spore
  vec3 col[4]{vec3(0.5f), vec3(0.4f), vec3(0.6f), vec3(0.3f)};
  vec3 air{0}; float airThick = 0; // its air's rim seen from space (none: 0)
  float clouds = 0, caps = 0, bandContrast = 1;
  std::vector<vec3> ramp;          // a gas giant's bands, dark to light
  bool rings = false; float ringIn = 1.5f, ringOut = 2.3f, ringAlpha = 0.85f; vec3 ringCol[2]{vec3(0.85f), vec3(0.65f)};
  u32 seed = 1;                    // its paint's own pattern
  bool hasAir() const { return airThick > 0; }
};

struct SysBody {
  std::string key, name;
  int parent = -1;                 // -1: goes round the sun; else the body it goes round
  enum Orbit { CIRCLE, HOME, HOME_MOON, SIBLING } orbit = CIRCLE;   // HOME..SIBLING: placed by the home ephemeris
  int sibling = -1;                // SIBLING: its index in home_system.json's planets
  double a = 1;                    // the orbit's radius (round the sun, or round its parent)
  double period = 28;              // days, once round (as the stars see it)
  double phase0 = 0, incl = 0;     // radians: where it started; its orbit's tilt to the system's plane
  double radius = 0.01;
  double dayDays = 1;              // its own day, in home days
  double landLat = 0.24495;        // radians: how far north of its equator the landing ground lies (14 degrees: the old sun path)
  bool locked = false;             // keeps one face to its parent (its day is its month)
  glm::dvec3 pole{0, 0, 1};        // its spin axis (its rings lie square to it)
  BodyLook look;
  std::string air;                 // the sky of its land, when it has air (data/space/sky_kit.json airSkies; "" none)
  bool landable = false;           // a place the ship goes (gen/space_bodies.h): every other body is a planet of the
                                   // system's own data, not yet a destination
};

// a star system's space (render/space_backdrop.cpp paints it): its nebulae rolled from its region's seed within
// data/space/sky_kit.json's "space" ranges (how big, how much open sky between, clouds to wisps, streamers, how bright, the
// glow round them, swirl, the warp of the field), the galaxy's band across its sky (the plane's normal in the system's
// frame, how bright, its light) and the hearts the great clouds gather round
struct SpaceLook {
  u32 seed = 1;
  float freq = 2.1f, sparse = 0.75f, wisp = 0.6f, tendril = 1.5f, bright = 2.f, fog = 0.25f, turb = 1.f, distort = 0.1f;
  float centre = 2.5f;              // how tightly the middle band hugs the system's plane
  vec3 bandN{0.3f, 0.2f, 0.93f}; float band = 0.6f; vec3 bandCol{0.85f, 0.82f, 0.78f};
  vec3 hearts[4]{vec3(1, 0, 0), vec3(0, 1, 0), vec3(-1, 0, 0), vec3(0, -1, 0)}; float heartR[4]{};   // (the galaxy's frame)
  glm::mat3 sysToGal{1};             // the system's frame -> the galaxy's: the clouds and the band stand in the galaxy's
  vec3 coreDir{1, 0, 0};             // the way to the galaxy's core (its frame): the band swells there
};

// another sun of a star of two or three (gen/space_systems.cpp rolls how many): far out past the worlds, its own colour
struct Companion { glm::dvec3 pos{0}; double radius = 0.01; vec3 col{1}; };

struct SystemModel {
  std::string key = "home", name;
  vec3 starCol{1};
  double sunRadius = 0.02;
  std::string palette = "amber";
  SpaceLook space;
  // where its star is in the galaxy (gen/galaxy.h: light-years) and the turn from the galaxy's frame to its own (its plane
  // tipped its own way to the galaxy's): every other star seen from here is where the galaxy has it
  glm::dvec3 galPos{0}; glm::dmat3 galToSys{1};
  std::vector<Companion> companions;
  std::vector<SysBody> bodies;
  int find(const std::string& key) const;
};

const SystemModel& homeSystem();
const SystemModel* systemByKey(const std::string& systemKey);   // "home", "s3" (a far star; null before the galaxy's seed is set)
const SystemModel* systemOfPlace(const std::string& placeKey);  // the system a world, the ship's orbit key or a station is in
// every body's centre now (+ ahead seconds), the sun at the origin, in bodies order
std::vector<glm::dvec3> systemPositions(const SystemModel& S, const LevelInfo& info, double ahead = 0);
// where a place is now, and how far apart two places are (the same system's; -1 if not): for travel and the nav map
bool placePosition(const std::string& placeKey, const LevelInfo& info, glm::dvec3& out, double ahead = 0);
double placeDistance(const std::string& a, const std::string& b, const LevelInfo& info);

// ---- the sky from a place ----
struct SkyPalette { vec3 top{0.06f, 0.23f, 0.32f}, mid{0.03f, 0.1f, 0.16f}, bottom{0.06f, 0.27f, 0.35f}, haze{0.1f, 0.63f, 0.88f}, light{0.92f, 0.97f, 1.f}, sun{1.f, 0.95f, 0.78f}; vec3 nebula[3]{}; };
struct AirSkySet { vec3 upper{0.4f, 0.6f, 0.9f}, sky{0.6f, 0.8f, 1.f}, solar{0.9f}, horizon{0.8f, 0.9f, 1.f}, sun{1.f}, fog{0.7f, 0.8f, 0.95f}, light{1.f}; };
struct AirSky { std::string key; AirSkySet day, dusk, night; float thick = 0.3f, clouds = 0.3f; bool custom = false; };   // clouds: its cloud deck's cover
const SkyPalette& skyPalette(const std::string& key);
const AirSky* airSky(const std::string& key);   // null: no such
const BodyLook* lookByKey(const std::string& key);

struct SkyBody {
  int index = -1;                  // in the system's bodies
  vec3 dir{0, 1, 0};               // from the eye, in the sky (x east, y up, z south)
  float angRadius = 0.01f;         // radians: atan(radius / distance)
  vec3 light{0, 1, 0};             // the sunlight's way at it (toward the sun), in the sky
  vec3 pole{0, 1, 0};              // its spin axis in the sky
  float spin = 0;                  // radians turned on its axis
  float lit = 1;                   // the share of its face lit, as seen: 0 new .. 1 full
  double dist = 1;
  const BodyLook* look = nullptr;
};
struct SunSight { vec3 dir{0, 1, 0}; float angRadius = 0.01f; vec3 col{1}; };
struct SystemSkyView {
  const SystemModel* sys = nullptr;
  std::vector<SunSight> otherSuns;  // a star of two or three: its other suns, where they are and their size from here
  int here = -1;                   // the body you are on (or over), -1 none
  bool orbit = false;              // seen from the ship in orbit over it
  vec3 sunDir{0, 1, 0};
  float sunAngRadius = 0.02f;
  vec3 sunCol{1};                  // its colour: the palette's sun tinted by the star's
  vec3 systemUp{0, 0, -1};         // the system's north in the sky (the gradient's top)
  glm::mat3 eclToSky{1};
  SkyPalette pal;
  const AirSky* air = nullptr;     // the land's air (null: none, or seen from orbit)
  vec3 herePole{0, 1, 0};          // the axis of the body you are on or over, in the sky
  vec3 belowDir{0, -1, 0};         // in orbit: the way to the body under the ship, and how far in its radii
  float belowDist = 1.16f;
  std::vector<SkyBody> bodies;     // every other body, far to near
  glm::dvec3 eye{0};               // where the view is from, in the system's frame (a land's: its world's centre)
};
// a body's sky frame now: its centre, its radius, and M (the system's frame -> the sky over its landing ground: x east, y
// up, z south). false: no such body here
bool placeSkyFrame(const LevelInfo& info, const std::string& place, glm::dvec3& centre, glm::dmat3& M, double& radius, double ahead = 0);
// the sky over `place` (a body's key: "home", "moon", "s3p1"; a station "s3st" is over its star's first world), or from
// the ship in orbit over it (orbit: belowDir/belowDist place the ship)
// turn: a ship on a way of its own over the place's land (into a station: sim/station_dock.h): the eye where it is (the
// system's frame) and the turn from the land's sky to the ship's; the world below is found from there
struct SkyTurn { glm::dvec3 eye{0}; glm::dmat3 frame{1}; };
SystemSkyView systemSkyView(const LevelInfo& info, const std::string& place, bool orbit,
                            vec3 belowDir = vec3(0.104f, -0.966f, 0.19f), float belowDist = 1.16f, const SkyTurn* turn = nullptr);
// the share of a body's face lit as seen: view (eye -> body) and light (body -> sun), unit
inline float litShare(vec3 view, vec3 light) { return 0.5f * (1.f + glm::dot(-view, light)); }
// the frame of a world other than home: its day clock puts the sun where the land's light has it (dawn east, noon high to
// the south, dusk west, the same timing as the suit's warmth and the creatures' days); the sky's frame turns with it
glm::dmat3 worldSkyFrame(const glm::dvec3& sunFromWorld, double dayFrac, const glm::dvec3& pole = glm::dvec3(0, 0, 1), double lat = 0.24495);   // (pole: its spin axis; lat: the land's latitude)

} // namespace dq
