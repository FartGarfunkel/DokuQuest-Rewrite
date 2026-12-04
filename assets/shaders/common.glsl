// common.glsl — shared lighting, fog, wind and micro-voxel helpers (include from any shader).
// Coloured light: sun and block are added in quadrature, sun scaled by uAmbient (1 by day,
// a blue floor at night). Nothing falls below env.minLight.
#ifndef DQ_COMMON
#define DQ_COMMON
#ifndef MICRO_VOXELS
#define MICRO_VOXELS 1
#endif
// Shader packs: the colour grade every world shader puts on its final colour. A pack's common.glsl can
// define it and then include builtin:common.glsl (the game's own file) to change the whole look in two lines.
#ifndef DQ_GRADE
#define DQ_GRADE(c) (c)
#endif

uniform float uTime;
uniform float uDaylight;      // sky light multiplier (original env.day)
uniform vec3 uSunDir;
uniform vec3 uSkyColor;
uniform vec3 uFogColor;
// the open sky (render/world_renderer.cpp FrameCtx::apply): its horizon and the sun's glow, as sky.glsl paints them, and how far
// the far fog turns to the sky behind the land (0: the fog colour only: the Nether, the End, under water, a thick mist)
uniform vec3 uSkyHorizon, uSkyGlow;
uniform float uFogSky;
uniform float uFogStart;
uniform float uFogEnd;
uniform vec3 uNearFog;
uniform vec4 uSeason;    // seasons: grass and leaves turn toward rgb by a (0 = summer green)   // the old fog: start, end, how thick (0 = none); the far lands stay faint beyond it
uniform float uBrightness;    // settings.brightness: the brightness curve (curveBrightness), 0 moody .. 1 bright
uniform float uMicroDist;     // micro-voxel relief distance
uniform float uWind;          // wind strength (original env.wind: 0.45 + strength * 0.9, 0 when waving is off)
uniform float uSea;           // storm swell on open water
uniform float uMinLight;      // light floor
uniform vec3 uAmbient;        // max(night blue, day scalar). Item previews set this to 1.
uniform int uEyeFluid;        // camera in 0 air, 1 water, 2 lava
// a round planet (world/cube_sphere.h): the world's flat face-local cells drawn where they are on the sphere, round the
// camera's own spot (render/planet_bend.h). uRoundPlanet: radius, datum y, a face's side in cells, a face's lane in x
uniform int uPlanetOn;
uniform vec4 uRoundPlanet;
uniform vec3 uCamBlock;                 // the camera's integer block, unwrapped (exact in float to 16M)
uniform vec3 uCamSphere;                // its point on the sphere (the planet's centre at 0)
uniform mat3 uPlanetInvJ;               // the sphere's frame there back to the camera's cells (near it: as the flat world)
vec3 planetDir(int f, float a, float b) {
  float ta = tan(clamp(a, -1.9, 1.9) * 0.78539816), tb = tan(clamp(b, -1.9, 1.9) * 0.78539816);
  vec3 n, u, v;
  if (f == 0) { n = vec3(1, 0, 0); u = vec3(0, 0, -1); }
  else if (f == 1) { n = vec3(-1, 0, 0); u = vec3(0, 0, 1); }
  else if (f == 2) { n = vec3(0, 1, 0); u = vec3(1, 0, 0); }
  else if (f == 3) { n = vec3(0, -1, 0); u = vec3(1, 0, 0); }
  else if (f == 4) { n = vec3(0, 0, 1); u = vec3(1, 0, 0); }
  else { n = vec3(0, 0, -1); u = vec3(-1, 0, 0); }
  v = cross(u, n);
  return normalize(n + u * ta + v * tb);
}
// a section's origin (relative to the camera's block) and a point in it, to where it's drawn relative to that block
vec3 planetBend(vec3 secRel, vec3 p) {
  vec3 sec = uCamBlock + secRel;
  float L = uRoundPlanet.w;
  int f = int(floor(sec.x / L));
  float i0 = sec.x - float(f) * L;
  if (i0 >= uRoundPlanet.z + (L - uRoundPlanet.z) * 0.5) { f += 1; i0 -= L; }   // (the far half of a lane: the next face's negative side)
  f = clamp(f, 0, 5);
  float i = i0 + p.x, j = sec.z + p.z, y = sec.y + p.y;   // (past an edge: the face's own grid carried on round the sphere)
  vec3 S = planetDir(f, i / uRoundPlanet.z * 2.0 - 1.0, j / uRoundPlanet.z * 2.0 - 1.0) * (uRoundPlanet.x + y - uRoundPlanet.y);
  return uPlanetInvJ * (S - uCamSphere);
}
uniform vec3 uBlockLightColor;

// tile pages (see TileTextures): layer < uPageSize in the first array, the rest in the second
uniform sampler2DArray uTiles;
uniform sampler2DArray uTiles2;
uniform sampler2DArray uHeights;
uniform sampler2DArray uHeights2;
uniform sampler2DArray uNormals;      // baked smooth normal maps: xy = tangent-space normal, z = crevice darkening, w = blurred depth
uniform sampler2DArray uNormals2;
uniform sampler2DArray uTiles3;       // the third page (render/world_renderer.cpp TileTextures::bind): layers from 2 x uPageSize
uniform sampler2DArray uHeights3;
uniform sampler2DArray uNormals3;
uniform float uPageSize;
// animated tiles: which layer each tile shows now (render/tile_anim.cpp; 128 x 128, one entry per layer). The frames
// are layers of their own, so an animation is this little table changing, not pictures copied into the array.
uniform usampler2D uAnimMap;
float animLayer(float layer) { int l = int(layer); return float(texelFetch(uAnimMap, ivec2(l & 127, l >> 7), 0).r); }
vec4 tileColorGrad(vec2 uv, float layer, vec2 dx, vec2 dy) {
  return layer < uPageSize ? textureGrad(uTiles, vec3(uv, layer), dx, dy) : layer < 2.0 * uPageSize ? textureGrad(uTiles2, vec3(uv, layer - uPageSize), dx, dy)
                           : textureGrad(uTiles3, vec3(uv, layer - 2.0 * uPageSize), dx, dy);
}
vec4 tileColorLod(vec2 uv, float layer, float lod) {
  return layer < uPageSize ? textureLod(uTiles, vec3(uv, layer), lod) : layer < 2.0 * uPageSize ? textureLod(uTiles2, vec3(uv, layer - uPageSize), lod)
                           : textureLod(uTiles3, vec3(uv, layer - 2.0 * uPageSize), lod);
}
vec4 tileHeightAt(vec2 uv, float layer) {
  return layer < uPageSize ? textureLod(uHeights, vec3(uv, layer), 0.0) : layer < 2.0 * uPageSize ? textureLod(uHeights2, vec3(uv, layer - uPageSize), 0.0)
                           : textureLod(uHeights3, vec3(uv, layer - 2.0 * uPageSize), 0.0);
}

vec4 tileNormalAt(vec2 uv, float layer) {
  return layer < uPageSize ? textureLod(uNormals, vec3(uv, layer), 0.0) : layer < 2.0 * uPageSize ? textureLod(uNormals2, vec3(uv, layer - uPageSize), 0.0)
                           : textureLod(uNormals3, vec3(uv, layer - 2.0 * uPageSize), 0.0);
}

vec3 faceNormal(int n) {
  if (n == 0) return vec3(1, 0, 0);
  if (n == 1) return vec3(-1, 0, 0);
  if (n == 2) return vec3(0, 1, 0);
  if (n == 3) return vec3(0, -1, 0);
  if (n == 4) return vec3(0, 0, 1);
  if (n == 5) return vec3(0, 0, -1);
  return vec3(0, 1, 0);
}
// Face shading by direction, the same ratios as the near mesh and the distant walls
// (x 170/255, up 1, down 145/255, z 205/255). Micro-voxel side walls use this so they agree with the block face.
float axisShade(vec3 n) {
  vec3 a = abs(n);
  if (a.y >= a.x && a.y >= a.z) return n.y > 0.0 ? 1.0 : 145.0 / 255.0;
  return a.x >= a.z ? 170.0 / 255.0 : 205.0 / 255.0;
}
float faceShade(int n) { return n == 6 ? 1.0 : axisShade(faceNormal(n)); }
float lightCurve(float l) { return l / (3.2 - 2.2 * l); }
// Dynamic point lights (render/dyn_light.cpp, port of the original dynLight): carried torches, glowing drops, lit TNT,
// fireballs. Position relative to the camera's block, w = level 0..15. Light falls off one level per block and
// only lights faces turned toward it. Each light has its own colour (uDynColor): a held torch is warm even when the
// block-light volume here is some other colour, such as glow lichen's green. Returns a block light 0..1.
uniform vec4 uDyn[8];
uniform vec3 uDynColor[8];
uniform int uDynN;
float dynLight(vec3 pos, vec3 n) {
  float best = 0.0;
  for (int i = 0; i < 8; i++) {
    if (i >= uDynN) break;
    vec3 d = uDyn[i].xyz - pos;
    float l = length(d);
    float lv = (uDyn[i].w - l) / 15.0;
    if (lv <= best) continue;
    float face = clamp(dot(n, d / max(l, 0.001)) * 2.0 + 0.6, 0.0, 1.0);
    best = max(best, lv * face);
  }
  return clamp(best, 0.0, 1.0);
}
// the same lights, already through lightCurve and tinted by each light's own colour
vec3 dynLightRgb(vec3 pos, vec3 n) {
  vec3 acc = vec3(0.0);
  for (int i = 0; i < 8; i++) {
    if (i >= uDynN) break;
    vec3 d = uDyn[i].xyz - pos;
    float l = length(d);
    float lv = (uDyn[i].w - l) / 15.0;
    if (lv <= 0.0) continue;
    float face = clamp(dot(n, d / max(l, 0.001)) * 2.0 + 0.6, 0.0, 1.0);
    acc = max(acc, vec3(lightCurve(clamp(lv * face, 0.0, 1.0))) * uDynColor[i]);
  }
  return acc;
}
// The brightness option (1 - (1 - l)^4, mixed in by the gamma setting): dark places open up,
// full light stays as it is. Options → Brightness 0 (Moody) leaves the light as it was.
vec3 curveBrightness(vec3 l) {
  vec3 inv = 1.0 - clamp(l, 0.0, 1.0);
  return mix(l, 1.0 - inv * inv * inv * inv, clamp(uBrightness, 0.0, 1.0));
}
// sun31 and block31 are the coloured light's 0..31 channels. sqrt(sun^2 + block^2), the brightness curve, then the floor.
vec3 rgbCombine(vec3 sun31, vec3 block31) {
  vec3 amb = sun31 * uAmbient;
  vec3 q = sqrt(amb * amb + block31 * block31);
  return max(curveBrightness(min(q, vec3(31.0)) / 31.0), vec3(uMinLight));
}
// A carried light, in the same 0..31 units: level*17 is the byte, one step of 8 per block.
// faceMin: the least a face turned away from the light still takes (0 for the world's faces; a character's own carried
// light is inside its body, so its every face is turned away from it: they took none and the holder stood black)
vec3 dynBlock31(vec3 pos, vec3 n, float faceMin) {
  vec3 acc = vec3(0.0);
  for (int i = 0; i < 8; i++) {
    if (i >= uDynN) break;
    vec3 d = uDyn[i].xyz - pos;
    float l = length(d);
    float raw = uDyn[i].w * 17.0 - l * 8.0;
    if (raw <= 0.0) continue;
    float face = max(clamp(dot(n, d / max(l, 0.001)) * 2.0 + 0.6, 0.0, 1.0), faceMin);
    acc = max(acc, vec3((raw / 8.0) * face) * uDynColor[i]);
  }
  return acc;
}
vec3 dynBlock31(vec3 pos, vec3 n) { return dynBlock31(pos, n, 0.0); }
vec3 lighting(float sky, float block, bool emissive) {
  if (emissive) return vec3(1.0);
  return rgbCombine(vec3(sky * 31.0), vec3(block * 31.0) * uBlockLightColor);
}
// coloured block light (render/light_colour_layer.cpp): the colour of the light where this point is, from the volume
// round the camera; rel = the point relative to the camera's block (as vRel)
uniform sampler3D uLightVol;
uniform int uLightVolOn;
uniform vec3 uLightVolOrigin, uLightVolSize;
// The light in rooms (render/room_light.h): a volume of 64 cells a side round the camera, 128 x 64 x 64: x < 64 the light
// engine's block RGB with its sun's level in a, x >= 64 each lamp's pool (RGB, 255 = 2.0) with how indoors (under a roof)
// in a. Indoors the lamps light in their pools and daylight through a window or a door falls away within a few steps; under
// the open sky (a = 0) nothing changes.
uniform sampler3D uRoomVol;
uniform int uRoomOn;
uniform vec3 uRoomOrigin;     // the volume's low corner relative to the camera's block
// where a point (plus half a cell along its surface's normal: the air in front of it) falls in the volume: its cells, and
// how far in from its sides (0 at a side, 1 four cells in); false outside
bool roomCell(vec3 rel, vec3 n, out vec3 c, out float edge) {
  c = rel + n * 0.5 - uRoomOrigin;
  edge = 0.0;
  if (uRoomOn == 0 || any(lessThan(c, vec3(0.0))) || any(greaterThan(c, vec3(64.0)))) return false;
  vec3 e = min(c, vec3(64.0) - c);
  edge = clamp(min(e.x, min(e.y, e.z)) * 0.25, 0.0, 1.0);
  return true;
}
vec4 roomTex(vec3 c, float side) { return texture(uRoomVol, vec3((clamp(c.x, 0.5, 63.5) + side * 64.0) / 128.0, c.yz / 64.0)); }
// a point indoors (k: how much) takes the sun and the lamps as a room does (sun31, block31 in 0..31 units)
void roomShape(inout vec3 sun31, inout vec3 block31, float k, vec3 pool) {
  if (k <= 0.004) return;
  float s = max(sun31.r, max(sun31.g, sun31.b)) / 31.0;
  float d = max(0.0, 1.0 - s) * 31.875;   // (about the steps in from the open sky)
  sun31 *= mix(1.0, 1.0 / (1.0 + d * d / 4.0), k);
  float bm = max(block31.r, max(block31.g, block31.b)) / 31.0;
  vec3 tail = block31 * (bm * bm * bm * 0.3);   // (lights the pools don't hold: the engine's own spread, steeper and dimmer)
  block31 = mix(block31, max(pool * 31.0, tail), k);
}
// the blocks' own faces (their sun and block light baked per corner): indoors, the pools and the room's falling daylight
void roomLight(inout vec3 sun31, inout vec3 block31, vec3 rel, vec3 n) {
  vec3 c; float edge;
  if (!roomCell(rel, n, c, edge)) return;
  vec4 p = roomTex(c, 1.0);
  roomShape(sun31, block31, p.a * edge, p.rgb * 2.0);
}
vec3 lightingAt(float sky, float block, bool emissive, vec3 rel, vec3 n) {
  if (emissive) return vec3(1.0);
  {   // in the rooms' volume: the light of the cells round it (as the blocks beside it are lit), read between them
    vec3 c; float edge;
    if (roomCell(rel, n, c, edge)) {
      vec4 e = roomTex(c, 0.0), p = roomTex(c, 1.0);
      vec3 sun31 = mix(vec3(sky * 31.0), vec3(e.a * 31.875), edge);
      vec3 block31 = mix(vec3(block * 31.0) * uBlockLightColor, e.rgb * 31.875, edge);
      roomShape(sun31, block31, p.a * edge, p.rgb * 2.0);
      if (uDynN > 0) block31 = max(block31, dynBlock31(rel, n, 0.75));
      return rgbCombine(sun31, block31);
    }
  }
  vec3 col = uBlockLightColor;
  if (uLightVolOn != 0) {
    vec3 t = (rel - uLightVolOrigin) / uLightVolSize;
    if (all(greaterThan(t, vec3(0.0))) && all(lessThan(t, vec3(1.0)))) col = texture(uLightVol, t).rgb;
  }
  // Entities and particles only have a 0..1 nibble. The volume tints that gray. Terrain carries its own RGB
  // and does not sample the volume (that would paint the colour a second time).
  vec3 block31 = vec3(block * 31.0) * col;
  if (uDynN > 0) block31 = max(block31, dynBlock31(rel, n, 0.75));   // (a character holding a light is lit by it all round)
  return rgbCombine(vec3(sky * 31.0), block31);
}
// the lamps' light only (no sun): a ship room's own faces (ship_hull.glsl)
vec3 lightingAtBlock(float block, vec3 rel, vec3 n) {
  vec3 c; float edge;
  if (roomCell(rel, n, c, edge)) {
    vec4 e = roomTex(c, 0.0), p = roomTex(c, 1.0);
    vec3 sun31 = vec3(0.0), block31 = mix(vec3(block * 31.0) * uBlockLightColor, e.rgb * 31.875, edge);
    roomShape(sun31, block31, p.a * edge, p.rgb * 2.0);
    if (uDynN > 0) block31 = max(block31, dynBlock31(rel, n, 0.75));
    return rgbCombine(sun31, block31);
  }
  return lightingAt(0.0, block, false, rel, n);
}
// the sky behind something seen along dir (sky.glsl's zenith-horizon gradient and the sun's glow round a low sun; looking down,
// the horizon): far land fades into exactly the sky behind it, no band of fog colour between them at sunset
vec3 fogSkyColour(vec3 dir) {
  vec3 d = normalize(dir);
  vec3 c = mix(uSkyHorizon, uSkyColor, pow(clamp(d.y, 0.0, 1.0), 0.45));
  c += uSkyGlow * pow(max(dot(d, uSunDir), 0.0), 6.0) * clamp(1.0 - abs(d.y) * 2.0, 0.0, 1.0);
  return c;
}
// fog lying low (render/height_fog.h): x density at the camera, y falloff height, z on
uniform vec4 uHeightFog;
vec3 applyFog(vec3 c, float dist, vec3 dir) {
  float far = smoothstep(uFogStart, uFogEnd, dist), f = far;
  if (uNearFog.z > 0.0) f = max(f, smoothstep(uNearFog.x, uNearFog.y, dist) * uNearFog.z);
  if (uHeightFog.z > 0.0 && dot(dir, dir) > 1e-8) {
    // the fog met along the ray through an exponential layer: x * H * (1 - e^-k) / dy, k = dist * dy / H
    // going down it thickens only to the floor's cap (w): past that point the rest of the ray is at the cap
    float dy = normalize(dir).y, k = dist * dy / uHeightFog.y, depth;
    if (abs(k) < 1e-3) depth = uHeightFog.x * dist;
    else if (k < -uHeightFog.w) {
      float tc = -uHeightFog.w * uHeightFog.y / dy;   // where the cap is reached
      depth = uHeightFog.x * uHeightFog.y * (1.0 - exp(uHeightFog.w)) / dy + (dist - tc) * uHeightFog.x * exp(uHeightFog.w);
    } else depth = uHeightFog.x * uHeightFog.y * (1.0 - exp(-k)) / dy;
    f = max(f, 1.0 - exp(-max(depth, 0.0)));
  }
  vec3 fc = uFogSky > 0.0 ? mix(uFogColor, fogSkyColour(dir), far * uFogSky) : uFogColor;   // (the thicker, the more it's the sky)
  return mix(c, fc, f);
}

// Wind sway and waves — the original sway codes (render/gl.js terrainVS):
//   1 plant tip, 2 leaves, 3 water, 4..15 hanging (swing grows), 16..31 partway up a solid plant,
//   32..47 water surface + how open it is, 48..63 / 64..79 cloth flapping across z / x,
//   80..95 the tip of a 3D grass blade (fades into the ground with distance: chunk.glsl)
vec3 waveOffset(float sway, vec3 world) {
  if (sway < 0.5) return vec3(0.0);
  vec3 o = vec3(0.0);
  float t = uTime;
  vec2 w = world.xz;
  float gust = 0.6 + 0.4 * sin(t * 0.35 + w.x * 0.02 + w.y * 0.015);
  if (sway > 95.5) {
    // a sculk sensor's tendril (render/mesh_shapes.cpp): listening, a slow searching sway of its own, wind or none (in the
    // deep dark there is none), the tip the most; each sensor its own time
    // (112 and over: it has just heard something: its tendrils flick, quick and wide)
    bool heard = sway > 111.5;
    float k = (sway - (heard ? 112.0 : 96.0)) / 15.0;
    float ph = floor(world.x) * 1.9 + floor(world.z) * 2.7 + floor(world.y) * 0.6;
    float f = heard ? 4.2 : 1.0, a = heard ? 2.2 : 1.0;
    o.x += (sin(t * 1.3 * f + ph) + 0.35 * sin(t * 3.7 * f + ph * 1.7)) * 0.045 * k * a;
    o.z += (cos(t * 1.1 * f + ph * 0.8) + 0.3 * sin(t * 2.9 * f - ph)) * 0.04 * k * a;
    return o;
  }
  if (sway > 79.5) {
    // the tip of a 3D grass blade (render/mesh_plants.cpp emitGrassTufts): a quick flutter on the gusts
    float k = (sway - 80.0) / 15.0;
    o.x += (sin(t * 2.3 + w.x * 0.9 + w.y * 0.4) + 0.5 * sin(t * 4.1 + w.x * 2.3 - w.y * 1.7)) * 0.05 * uWind * gust * k;
    o.z += cos(t * 1.9 + w.y * 0.8 + w.x * 0.3) * 0.04 * uWind * gust * k;
    return o;
  }
  if (sway > 47.5) {
    bool acrossX = sway > 63.5;
    float k = (sway - (acrossX ? 64.0 : 48.0)) / 15.0;
    // a travelling wave from what holds it out to the free edge (world/shapes.cpp clothBoxes hangs the cloth in strips for
    // it): the edge whips most, ripples run down it faster in a stronger wind, and the gusts lift it
    float ph = w.x * 0.37 + w.y * 0.29;
    float speed = 1.0 + 0.6 * uWind;
    float wave = sin(t * 4.6 * speed - k * 6.2 + ph) * 0.6 + sin(t * 7.9 * speed - k * 10.5 + ph * 1.3) * 0.22 + sin(t * 2.1 - k * 2.4 + ph * 0.7) * 0.4;
    float a = pow(k, 1.25) * (0.06 + 0.26 * uWind) * gust * wave;
    if (acrossX) o.x += a; else o.z += a;
    o.y -= abs(a) * 0.25 * k;
  } else if (sway > 31.5) {
    float k = (sway - 32.0) / 15.0, A = k * (0.04 + 0.14 * uSea);
    float ripple = sin(t * 1.6 + w.x * 0.8 + w.y * 0.55) * 0.035 + sin(t * 1.05 - w.x * 0.37 + w.y * 0.77) * 0.025;
    float swell = sin(t * 0.9 + w.x * 0.21 + w.y * 0.13) * 0.6 + sin(t * 0.63 - w.x * 0.09 + w.y * 0.17) * 0.4;
    float chop = sin(t * 2.7 + w.x * 1.3 - w.y * 0.9) * uSea * k;
    o.y += ripple * (1.0 + 0.6 * uSea * k) + swell * A + chop * 0.025 - A * 0.7 - 0.06;
  } else if (sway < 1.5 || sway > 15.5) {
    float pk = sway > 15.5 ? (sway - 16.0) / 15.0 : 1.0;
    o.x += (sin(t * 1.9 + w.x * 0.37 + w.y * 0.23) + 0.4 * sin(t * 3.3 + w.x * 1.1)) * 0.075 * uWind * gust * pk;
    o.z += cos(t * 1.5 + w.y * 0.31 + w.x * 0.11) * 0.055 * uWind * gust * pk;
  } else if (sway < 2.5) {
    float ph = w.x * 0.45 + w.y * 0.38 + world.y * 0.5;
    o.x += sin(t * 1.4 + ph) * 0.028 * uWind * gust;
    o.y += sin(t * 1.9 + ph * 1.3) * 0.018 * uWind * gust;
    o.z += cos(t * 1.2 + ph) * 0.028 * uWind * gust;
  } else if (sway < 3.5) {
    o.y += sin(t * 1.6 + w.x * 0.8 + w.y * 0.55) * 0.035 + sin(t * 1.05 - w.x * 0.37 + w.y * 0.77) * 0.025 - 0.06;
  } else {
    float k = (sway - 4.0) / 11.0;
    float ph = floor(w.x) * 1.7 + floor(w.y) * 2.3;
    o.x += sin(t * 1.7 + ph) * 0.07 * k * (0.35 + uWind) * gust;
    o.z += cos(t * 1.3 + ph * 0.7) * 0.05 * k * (0.35 + uWind) * gust;
  }
  return o;
}

// older call form (kinds 0 none, 1 plant, 2 leaves, 3 liquid, 4 hanging) kept for other shaders
vec3 waveOffset(uint wave, vec3 world, vec3 local) { return waveOffset(wave == 4u ? 10.0 : float(wave), world); }
vec3 waterColor(vec3 c, vec3 viewVec, vec3 n) {
  vec3 v = normalize(-viewVec);
  float fres = pow(1.0 - max(0.0, dot(v, n)), 3.0);
  vec3 h = normalize(v + uSunDir);
  float spec = pow(max(0.0, dot(h, n)), 120.0) * uDaylight;
  return mix(c, mix(uSkyColor, uFogColor, 0.3), fres * 0.6) + spec * 0.6;
}

float hash12(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * 0.1031); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.x + p3.y) * p3.z); }
float vnoise(vec2 p) {
  vec2 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);
  return mix(mix(hash12(i), hash12(i + vec2(1, 0)), f.x), mix(hash12(i + vec2(0, 1)), hash12(i + vec2(1, 1)), f.x), f.y);
}
#endif
