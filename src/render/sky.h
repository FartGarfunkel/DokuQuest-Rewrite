// render/sky.h — the sky of each land (game/game.js computeEnv + game/weather.js + game/skies.js +
// game/seamless.js + game/theend.js + game/riftarc.js): gradient, sun, moon phases, stars, sunrise and
// sunset, the northern lights, rainbows, storm banks, mist and the cloud bank between the stacked
// bands; it also fills the frame's light/fog/wind values (FrameCtx) the other renderers use.
#pragma once
#include "render/frame.h"
#include "render/end_sky.h"
#include "sim/system_model.h"

namespace dq {

class Level;

// a body of the star system drawn as a globe (render/sky_bodies.cpp): where it is, its size from here, how it's lit
struct SkyGlobe { vec3 dir{0, 1, 0}, light{0, 1, 0}, pole{0, 1, 0}; float angRadius = 0.01f, spin = 0, lit = 1; const BodyLook* look = nullptr;
                  bool ground = false; };   // (ground: the world you are on or over, solid under the horizon: render/sky.cpp addGroundGlobe)

// One land's sky and light this frame (the original's `env`).
struct SkyEnv {
  float day = 1, minLight = 0.05f, fogStart = 0.55f, stars = 0;
  bool showSun = false, voidBelow = false, underwater = false;
  vec3 zenith{0.3f, 0.55f, 0.9f}, horizon{0.7f, 0.8f, 0.95f}, fog{0.7f, 0.8f, 0.95f};
  vec3 sunDir{0, 1, 0}, sunGlow{0};
  vec4 storm{0, 1, 1000, 0}; vec3 stormCol{0.3f, 0.3f, 0.35f}; bool hasStorm = false;
  float aurora = 0, rainbow = 0, mist = 0, cloud = 0, sea = 0, raining = 0, wind = 0;
  int moonPhase = 0;
  // the home system's sky from its orbits (sim/celestial.h): the moon where it really is, lit from the sun, eclipses, the
  // stars turning, the sibling planets (realSky false: the old fixed circle, the moon opposite the sun)
  bool realSky = false;
  vec3 moonDir{0, -1, 0};
  float moonSize = 10, eclipse = 0, lunarEclipse = 0;
  mat3 starRot{1};
  int nPlanets = 0; vec4 planet[6]{}; vec4 planetCol[6]{};   // (dir, size), (colour, brightness)
  bool space = false; float spin = 0;   // in orbit (your ship): black space all round, the home world below turning (spin: radians)
  // in orbit, the world under the ship: its direction and how far off in its own radii (1.16 in a low orbit: it fills half
  // the sky); painted with its look (belowLook below), or else one of the old painted kinds (0 the home world, 1 a grey
  // moon, 2 the red world, 3 the banded giant, 4 a volcanic moon)
  int globeKind = 0; vec3 globeDir{0.104f, -0.966f, 0.19f}; float globeDist = 1.16f;
  // the Sky Kit (sim/system_model.h): the star system's bodies where they really are, at their real size from here
  std::vector<SkyGlobe> globes;          // big enough to be globes, far to near (the rest are points: planet[])
  float bodyDay = 0, bodyThick = 0, bodyVis = 1;   // the land's day light over them, the air they're seen through, cloud cover
  vec3 bodyHaze{0}, sysLight{1};         // that air's haze; the system's light (their night sides keep a little of it)
  bool spaceGrad = false; vec3 palTop{0}, palMid{0}, palBottom{0}, sysUp{0, 0, -1}; float gradK = 1;   // space's three bands
  float sunDisc = 0; vec3 sunCol{1};     // the sun as a hot disc and its glow (its radius, radians; 0: the old square sun)
  bool airSky = false; vec3 skyLow{0}, solar{0};   // a land with air (not home's): its lower sky and the sky round the sun
  float spaceMix = 0;                    // just down from orbit: space still fading into the land's sky
  // space's backdrop (render/space_backdrop.cpp): the system it is painted for and how much of it shows here (1 in space,
  // most over airless land, faint through a land's air at night)
  const SystemModel* spaceSys = nullptr; float backK = 0;
  float deck = 0, deckAlpha = 0.92f, halo = 0; vec3 deckLit{1}, deckShade{0.5f};   // a land with air: its cloud deck and its colours lit; the sun's halo
  int nSuns2 = 0; vec4 sun2[2]{}; vec3 sun2Col[2]{};   // a star of two or three: its other suns (way, size) and colours
  i32 galaxySeed = 0;                    // the galaxy whose stars are drawn round this sky (render/sky_bodies.cpp)
  vec4 ownRing{0}; vec3 ownRingN{0, 1, 0}, ownRingA{0.8f}, ownRingB{0.6f};   // a ringed world's own rings across its sky (inner, outer, how solid, on)
  vec3 tripAxis{0, 0, -1};                // under way: the way ahead in this sky (render/travel_fx_layer.cpp streams the stars from it)
  const BodyLook* belowLook = nullptr;   // in orbit: the world under the ship (its paint, axis, turn)
  vec3 belowPole{0, 1, 0}; float belowSpin = 0;
  float endDensity = 0;      // the End: the land's fog density here (0 elsewhere); the fog closes in to view/density
  double beTicks = 0;       // the End: the world's time in ticks, for the End's turning sky
  int emberFog = 0;           // the classic Nether: 1 flat fog from the camera out, 2 the Old World's closer fog
  vec2 fogRange{64, 128};   // blocks (worked out by computeFrame)
};

// The sky of `dim` (a band of the stacked world) or a side realm, as seen from `camPos` (portal views
// call this for the other side).
SkyEnv computeSkyEnv(Level& lv, int dim, int realm, glm::dvec3 camPos, bool blendBands = true);

// The sky from a ship's place over `place` (a body's key) with no world open: the title screen's view (render/menu_scene.h).
// The same sky as aboard the ship in orbit: black space, every star, the sun as it is, every other body of the system where
// it really is and at its size from there, the world below painted with its look. turn: the view's own eye and frame
// (sim/system_model.h SkyTurn); the world below is found from there.
SkyEnv orbitSkyEnv(const LevelInfo& info, const std::string& place, const SkyTurn* turn);

// distant terrain reach this frame (render/distant.cpp sets it; the fog reaches that far)
void setSkyFarRange(float blocks);
float skyFarRange();

class SkyRenderer {
public:
  bool init();
  // fills f.skyColor/fogColor/daylight/sunDir/fog/wind/weather values from the level and camera band
  void computeFrame(const Level& lv, FrameCtx& f, int renderDistChunks, bool primary = true);   // primary=false: a portal view (leaves the shared sky state alone)
  void draw(const FrameCtx& f, bool behind = false);   // behind: drawn after the land, only where nothing is (depth-tested)
  SkyEnv env;               // this frame's sky (clouds, distant terrain and weather read it)
private:
  Shader shader;
  GLuint vao = 0;
  double skyT = 0;
  BeSky endSky;              // the End's sky (render/end_sky.cpp)
};
const SkyEnv& currentSkyEnv();   // the last computed sky (prefer skyOf(frame))
inline const SkyEnv& skyOf(const FrameCtx& f) { return f.sky ? *f.sky : currentSkyEnv(); }

// the air between the eye and something in a round world's sky (a ship, a traveller's ship, a station...): rgb the sky's
// colour, a how much to lay over it (more the farther through the air, by day; none once the eye is out of the air)
vec4 skyAirHaze(const class Level& lv, int realm, const glm::dvec3& eye, double dist);
} // namespace dq
