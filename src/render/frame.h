// render/frame.h — per-frame values every renderer shares (camera, time, sky, fog, settings).
#pragma once
#include "render/camera.h"
#include "render/gl.h"
#include "world/cube_sphere.h"

namespace dq {

// Tile arrays are split in pages (GL guarantees 2048 layers on the hardware we target).
struct TileTextures { GLuint color[3] = {0, 0, 0}, height[3] = {0, 0, 0}, normal[3] = {0, 0, 0}; int page = 2048; void bind(Shader& s, int firstUnit = 0) const; };   // (a third page: units 16..18)

struct SkyEnv;   // render/sky.h
struct DynLight { glm::dvec3 pos; float level; vec3 color{1.f, 0.85f, 0.62f}; };   // point light: world position, level 0..15, its own colour (render/dyn_light.cpp)

// day ambient: 1 at noon, 0.1 when daylight is at its night floor (0.2), and never under the blue night colour.
// Near chunks multiply by the colour. Distant land uses the luminance, so an open top meets the near mesh.
inline vec3 rgbAmbient(float daylight) {
  float dayF = (daylight - 0.2f) / 0.8f;
  if (dayF < 0.f) dayF = 0.f;
  if (dayF > 1.f) dayF = 1.f;
  vec3 amb(0.1f + 0.9f * dayF);
  if (amb.x < 0.15f) amb.x = 0.15f;
  if (amb.y < 0.20f) amb.y = 0.20f;
  if (amb.z < 0.25f) amb.z = 0.25f;
  return amb;
}
inline float rgbDayLuma(float daylight) {
  vec3 a = rgbAmbient(daylight);
  return a.x * 0.299f + a.y * 0.587f + a.z * 0.114f;
}

struct FrameCtx {
  Camera cam;
  CubeSphere planet{0, 0, 0};   // a round planet's layout (chunks 0: a flat world): the world drawn round (common.glsl planetBend)
  double time = 0;           // seconds since start (animation)
  float daylight = 1;        // sky light multiplier
  vec3 sunDir{0, 1, 0};
  vec3 skyColor{0.5f, 0.7f, 1.f}, fogColor{0.7f, 0.8f, 1.f};
  float fogStart = 64, fogEnd = 128;
  vec4 season{0};            // seasons: the colour the grass and leaves turn toward (rgb) and how far (a)
  vec3 nearFog{0};           // the old fog, layered in front of the far one: x start, y end, z how thick (0 = none)
  float wind = 0.3f;
  float sea = 0;             // storm swell on open water (weather), 0..1
  float minLight = 0.05f;    // light floor (original env.minLight: 0.025 + brightness * 0.07, more in the Depths/End)
  int eyeFluid = 0;          // camera eye in 0 air, 1 water, 2 lava (underwater fog + tint)
  vec3 blockLightColor{1.0f, 0.85f, 0.62f};
  GLuint lightVol = 0; bool lightVolOn = false; glm::dvec3 lightVolMin{0};   // coloured block light (render/light_colour_layer.cpp, unit 12)
  GLuint roomVol = 0; bool roomOn = false; glm::dvec3 roomMin{0};           // the light in rooms (render/room_light.h, unit 19)
  int width = 1280, height = 720;
  const Settings* settings = nullptr;
  int dim = 2;               // band the camera is in
  int land = 2;              // whose land that is (world/dims.h landOf: the Underworld and the open sky are the Overworld's)
  // sky & weather extras (render/sky.cpp fills them every frame)
  vec3 horizonColor{0.7f, 0.8f, 1.f};
  float rain = 0, thunder = 0, flash = 0;   // rain/snow 0..1 where the camera is (wet look), thunderstorm, lightning flash
  float mist = 0;            // mist, fog bank, sandstorm, blizzard 0..1
  vec4 heightFog{0};         // fog lying low (render/height_fog.h): density at the camera, falloff height, on
  float cloudBank = 0;       // inside the cloud bank between the Overworld and the Skylands
  vec2 windDir{1, 0};        // the way the wind blows (x, z); strength is `wind`
  bool underwater = false;
  std::vector<DynLight> dyn;   // up to 8 carried/dropped/burning lights of the camera's realm (set by DynLightLayer)
  int dynRealm = -1;
  std::shared_ptr<const SkyEnv> sky;   // this view's full sky (render/sky.h; portal views get their own)
  int portalDepth = 0;       // > 0 while drawing the view through a portal (render/portal_view.cpp)
  // set common.glsl uniforms on a bound shader
  void apply(Shader& s) const;
};

} // namespace dq
