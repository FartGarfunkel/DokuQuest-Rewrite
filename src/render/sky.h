// render/sky.h — the sky of each land (game/game.js computeEnv + game/weather.js + game/skies.js +
// game/seamless.js + game/theend.js + game/riftarc.js): gradient, sun, moon phases, stars, sunrise and
// sunset, the northern lights, rainbows, storm banks, mist and the cloud bank between the stacked
// bands; it also fills the frame's light/fog/wind values (FrameCtx) the other renderers use.
#pragma once
#include "render/frame.h"
#include "render/end_sky.h"

namespace dq {

class Level;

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
  // the world hanging in a black sky (space): which (0 the home world, 1 a grey moon, 2 the red world, 3 the banded giant,
  // 4 a volcanic moon), its direction, and how far off in its own radii (1.16 in a low orbit: it fills half the sky)
  int globeKind = 0; vec3 globeDir{0.104f, -0.966f, 0.19f}; float globeDist = 1.16f;
  float endDensity = 0;      // the End: the land's fog density here (0 elsewhere); the fog closes in to view/density
  double beTicks = 0;       // the End: the world's time in ticks, for the End's turning sky
  int emberFog = 0;           // the classic Nether: 1 flat fog from the camera out, 2 the Old World's closer fog
  vec2 fogRange{64, 128};   // blocks (worked out by computeFrame)
};

// The sky of `dim` (a band of the stacked world) or a side realm, as seen from `camPos` (portal views
// call this for the other side).
SkyEnv computeSkyEnv(Level& lv, int dim, int realm, glm::dvec3 camPos, bool blendBands = true);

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

} // namespace dq
