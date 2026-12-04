// sky.glsl — the full-screen sky (render/gl.js skyFS): zenith-horizon gradient, sunset glow, stars,
// the northern lights, a storm's bank of cloud on the horizon, a rainbow, the void below; plus the
// sun and the moon (with its phases) drawn as the original's pixel-art billboards.
#include "common.glsl"
#include "space_noise.glsl"
#include "planet.glsl"
#ifdef VERTEX
out vec2 vNdc;
void main() {
  vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2) * 2.0 - 1.0;
  vNdc = p;
  gl_Position = vec4(p, 0.9999, 1.0);
}
#endif
#ifdef FRAGMENT
uniform mat4 uInvViewProj;
uniform vec3 uZenith, uHorizon, uSunGlow, uStormCol;
uniform float uFakeStars;   // 0: every point of light is a real system of the galaxy (render/sky_bodies.cpp GalaxyPoints), none painted
uniform float uStars, uVoid, uAurora, uRainbow, uSkyT, uShowSun, uSunFade;
uniform vec4 uStorm;
uniform int uMoonPhase;
uniform float uHarvest;   // Halloween: a full moon is a harvest moon, 1.6x bigger and orange
uniform float uDream;     // dreamlike light (render/dreamlight_layer.cpp): 0 off, 1, 1.6 strong
// the home system's sky from its orbits (sim/celestial.h): the moon where it is, lit from where the sun is; eclipses; the
// stars turning with the world; the sibling planets as bright points. uRealSky 0: the old circle, the moon opposite the sun
uniform float uRealSky;
uniform vec3 uMoonDir;
uniform float uMoonSize, uEclipse, uLunarEclipse;
uniform mat4 uStarRot;
uniform int uNPlanets;
uniform vec4 uPlanet[6], uPlanetCol[6];
uniform float uSpace, uSpin;   // in orbit: space all round, the home world below (turning uSpin radians)
uniform float uGlobeKind, uGlobeDist;   // the world hanging in the sky: 0 home, 1 grey moon, 2 red world, 3 banded giant, 4 volcanic moon; its distance in radii
uniform vec3 uGlobeDir;
// the Sky Kit (render/sky.cpp, sim/system_model.h): the star system's space colours in three bands (top over its north,
// the darkest along its plane, bottom under it), the sun as a hot many-sided disc in a wide glow of its own colour, a land's
// own air (lower sky, upper sky, the sky round the sun, horizon), the way down from orbit; the world under the ship painted
// with its own picture (render/sky_bodies.cpp), lit facet by facet
uniform float uSpaceGrad, uGradK, uSunDisc, uAirSky, uSpaceMix;
uniform vec3 uPalTop, uPalMid, uPalBottom, uSysUp, uSunCol, uSkyLow, uSolar;
uniform float uGlobeTexOn, uGlobeSpin;
uniform sampler2D uGlobeTex;
uniform vec3 uGlobePole, uGlobeAir, uGlobeLight, uGlobeFlat;
// space's backdrop (render/space_backdrop.cpp): the system's bands, nebulae, dust and the galaxy's band, painted once in its
// own frame (longitude across, latitude up); a: how thick the stars are there (x2). uBackK: how much of it shows here
uniform sampler2D uBackdrop;
uniform float uBackOn, uBackK, uPix;
// the world under the ship: its cloud shell, a giant's flow, its rings
uniform sampler2D uGlobeClouds;
uniform float uGlobeCover, uGlobeCloudSpin, uGlobeFlow, uGlobeThick;
uniform int uGlobeGas;
uniform vec4 uGlobeRing;
uniform vec3 uGlobeRingA, uGlobeRingB;
// a land with air: its cloud deck (how much, its colours lit), the sun's halo in it
uniform float uDeck, uDeckAlpha, uHalo;
// a ringed world's own rings over its land (inner, outer edge in its radii, how solid, on), their plane's normal in the sky
uniform vec4 uOwnRing;
// a star of two or three: its other suns (way, angular radius) and colours
uniform int uNSuns2;
uniform vec4 uSun2[2];
uniform vec3 uSun2Col[2];
uniform vec3 uOwnRingN, uOwnRingA, uOwnRingB;
uniform vec3 uDeckLit, uDeckShade;
in vec2 vNdc;
out vec4 fragColor;
float h(vec3 p) { return fract(sin(dot(p, vec3(12.9898, 78.233, 37.719))) * 43758.5453); }
float h2(vec2 p) { return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }
// value noise and a few octaves of it, for the home world seen from orbit
float vn(vec3 p) {
  vec3 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);
  float a = h(i), b = h(i + vec3(1, 0, 0)), c = h(i + vec3(0, 1, 0)), d = h(i + vec3(1, 1, 0));
  float e = h(i + vec3(0, 0, 1)), g = h(i + vec3(1, 0, 1)), k = h(i + vec3(0, 1, 1)), l = h(i + vec3(1, 1, 1));
  return mix(mix(mix(a, b, f.x), mix(c, d, f.x), f.y), mix(mix(e, g, f.x), mix(k, l, f.x), f.y), f.z);
}
float fbm(vec3 p) { float s = 0.0, a = 0.5; for (int i = 0; i < 5; i++) { s += vn(p) * a; p = p * 2.03 + vec3(1.7, 9.2, 3.1); a *= 0.5; } return s; }
vec3 turnAbout(vec3 v, vec3 ax, float ang) { float c = cos(ang), s = sin(ang); return v * c + cross(ax, v) * s + ax * dot(ax, v) * (1.0 - c); }

// a billboard in the sky toward `d` (renderer.js drawBillboard: 80 away, `size` across); returns the
// tile pixel (0..15) under this view direction, or -1
vec2 billboard(vec3 dir, vec3 d, float size) {
  float k = dot(dir, d);
  if (k <= 0.0) return vec2(-1.0);
  vec3 rr = vec3(d.z, 0.0, -d.x); float rl = length(rr); rr = rl > 1e-4 ? rr / rl : vec3(1.0, 0.0, 0.0);
  vec3 uu = cross(d, rr);
  vec2 q = vec2(dot(dir, rr), dot(dir, uu)) / k * 80.0 / size;   // -0.5..0.5 across the quad
  if (abs(q.x) >= 0.5 || abs(q.y) >= 0.5) return vec2(-1.0);
  return floor((q + 0.5) * 16.0);
}

// space: three bands by the system's north, the middle one pulled tight to its plane
vec3 spaceBands(vec3 d) {
  float s = dot(d, uSysUp), m = pow(1.0 - abs(s), 2.5);
  vec3 g = (s > 0.0 ? mix(uPalTop, uPalMid, m) : mix(uPalBottom, uPalMid, m)) * uGradK;
  return g * min(1.0, 0.4 / max(max(g.r, max(g.g, g.b)), 1e-3));   // (never brighter than a dark dusk: the stars and bodies read on it)
}
// space's backdrop toward d (the sky's way): its colour, and how thick the stars are there
vec3 spaceBack(vec3 d, out float starK) {
  starK = 1.0;
  if (uBackOn < 0.5) return spaceBands(d) * (0.75 / max(uGradK, 0.05));
  vec3 q = mat3(uStarRot) * d;
  vec2 uv = vec2(atan(q.y, q.x) / 6.2831853 + 0.5, asin(clamp(q.z, -1.0, 1.0)) / 3.14159265 + 0.5);
  vec4 b = textureLod(uBackdrop, uv, 0.0);
  starK = b.a * 2.0;
  return b.rgb;
}
// the stars: round points of their own size, brightness and colour on cells over the six faces of a cube round the sky
// (crisp at any size of screen): many faint ones, a few bright with a soft glow
vec3 starLayer(vec3 q, float cells, int layer, float dens, float tw) {
  vec3 a = abs(q); vec2 uv; int face;
  if (a.x >= a.y && a.x >= a.z) { face = q.x > 0.0 ? 0 : 1; uv = q.yz / a.x; }
  else if (a.y >= a.z) { face = q.y > 0.0 ? 2 : 3; uv = q.xz / a.y; }
  else { face = q.z > 0.0 ? 4 : 5; uv = q.xy / a.z; }
  vec2 g = (uv * 0.5 + 0.5) * cells;
  ivec2 c = ivec2(floor(g));
  vec3 r = dqHash3(ivec3(c, face + layer * 8), 0x5157u);
  if (r.x > dens) return vec3(0.0);
  vec3 r2 = dqHash3(ivec3(c, face + layer * 8 + 64), 0x5157u);
  vec2 sp = vec2(c) + 0.2 + 0.6 * r.yz;
  float dd = length(g - sp);
  float px = uPix * cells * 0.5 * (1.0 + 0.35 * dot(uv, uv));   // (a pixel, in cells; a little smaller toward a face's corners)
  float bright = pow(r2.x, 10.0) * 3.0 + 0.22 * r2.x * r2.x + 0.03;
  float size = px * (0.55 + 0.5 * r2.y);
  float core = exp(-dd * dd / (size * size));
  float glow = exp(-dd / (px * 2.5)) * 0.1 * max(bright - 0.8, 0.0);
  float k = r2.z;
  vec3 sc = k < 0.5 ? vec3(1.0) : k < 0.68 ? vec3(0.72, 0.82, 1.0) : k < 0.84 ? vec3(1.0, 0.95, 0.72) : k < 0.95 ? vec3(1.0, 0.78, 0.55) : vec3(1.0, 0.62, 0.52);
  return sc * (core * bright + glow) * tw;
}
vec3 starField(vec3 d, float starK, float twinkle) {
  vec3 q = uRealSky > 0.5 ? mat3(uStarRot) * d : d;   // (turning with the world: the pole stands still)
  float tw = 1.0;
  if (twinkle > 0.0) tw = 1.0 - twinkle * 0.3 * (0.5 + 0.5 * sin(uSkyT * 3.0 + dot(floor(q * 300.0), vec3(12.9, 78.2, 37.7))));
  // (through air the faintest are lost: only the brighter two layers, and dimmer)
  if (twinkle > 0.0) return (starLayer(q, 190.0, 1, clamp(0.08 * min(starK, 1.4), 0.0, 0.2), tw) + starLayer(q, 64.0, 2, 0.1, tw) * 1.3) * 0.75;
  vec3 s = starLayer(q, 560.0, 0, clamp(0.07 * starK, 0.0, 0.3), tw);
  s += starLayer(q, 190.0, 1, clamp(0.12 * min(starK, 1.4), 0.0, 0.3), tw);
  s += starLayer(q, 64.0, 2, 0.12, tw) * 1.5;
  return s;
}
// a land with air: its cloud deck overhead, drifting on the wind, lit by the sun (its edges glowing toward it, warm at dusk)
vec4 cloudDeck(vec3 d) {
  if (uDeck <= 0.0 || d.y <= 0.0) return vec4(0.0);
  vec2 p = d.xz / (d.y + 0.06) * 0.22 + vec2(uSkyT * 0.0007, uSkyT * 0.00025);
  float n = texture(uNoise, p).r * 0.65 + texture(uNoise, p * 2.3 + 0.37).g * 0.35;
  float wisp = texture(uNoise, p * vec2(3.1, 0.9) + 0.61).b;
  float cover = smoothstep(0.75 - uDeck * 0.45, 0.95 - uDeck * 0.35, n * 0.8 + wisp * 0.32);
  cover *= smoothstep(0.0, 0.18, d.y);
  float toSun = max(dot(d, uSunDir), 0.0);
  vec3 col = mix(uDeckShade, uDeckLit, 0.55 + 0.45 * (1.0 - cover) + pow(toSun, 6.0) * 0.5);
  return vec4(col, cover * uDeckAlpha);
}

// a land's own air: the lower sky rising to the upper, a pale band at the horizon, the glow round the sun and under it at dusk
vec3 airSky(vec3 d) {
  float el = d.y;
  vec3 col = mix(uSkyLow, uZenith, pow(clamp(el, 0.0, 1.0), 0.55));
  float hz = exp(-max(el, 0.0) * 7.0);
  col = mix(col, uHorizon, hz * 0.85);
  float sg = max(dot(d, uSunDir), 0.0);
  float low = 1.0 - smoothstep(0.0, 0.45, abs(uSunDir.y));
  float az = max(dot(normalize(d.xz + vec2(1e-5)), normalize(uSunDir.xz + vec2(1e-5))), 0.0);
  col = mix(col, uSolar, clamp(pow(sg, 8.0) * 0.75 + hz * pow(az, 4.0) * low * 0.7, 0.0, 1.0));
  if (el < 0.0) col = mix(uHorizon, uHorizon * 0.5, clamp(-el * 3.0, 0.0, 1.0));
  return col;
}

void main() {
  vec4 w = uInvViewProj * vec4(vNdc, 1.0, 1.0);
  vec3 d = normalize(w.xyz / w.w);
  float t = pow(clamp(d.y, 0.0, 1.0), 0.45);
  vec3 c = mix(uHorizon, uZenith, t);
  if (d.y < 0.0) c = mix(uHorizon, uHorizon * (1.0 - uVoid * 0.85), clamp(-d.y * 3.0, 0.0, 1.0));
  if (uAirSky > 0.5) c = airSky(d);
  // space's backdrop: all round in space and over airless land; faint through the air of a land at night
  float starK = 1.0;
  vec3 back = uBackK > 0.0 || uSpaceMix > 0.0 ? spaceBack(d, starK) : vec3(0.0);
  if (uSpaceGrad > 0.5) c += back * uBackK;
  else if (uBackK > 0.0) c += back * uBackK * clamp(d.y * 3.0, 0.0, 1.0);
  if (uSpaceMix > 0.0) c = mix(c, back, uSpaceMix);
  float sg = max(dot(d, uSunDir), 0.0);
  if (uHalo > 0.0 && uShowSun > 0.5) {   // the sun's halo in a land's air: a bright aureole, a wide soft glow round it
    float ang = acos(clamp(sg, -1.0, 1.0));
    c += uSunCol * (exp(-ang / 0.045) * 0.45 + exp(-ang / 0.3) * 0.12) * uHalo * uSunFade;
  }
  c += uSunGlow * pow(sg, 6.0) * clamp(1.0 - abs(d.y) * 2.0, 0.0, 1.0);
  if (uDream > 0.0 && uShowSun > 0.5) {   // Horizon's Golden Hour sky: warm round a low sun, a deeper blue overhead by day
    float day = smoothstep(-0.1, 0.1, uSunDir.y) * uSunFade, low = 1.0 - smoothstep(0.0, 0.35, abs(uSunDir.y));
    float nearH = 1.0 - smoothstep(0.0, 0.4, abs(d.y));
    float halo = pow(sg, 6.0) * 0.6 + nearH * sg * sg * 0.4;
    c += vec3(1.0, 0.55, 0.25) * halo * low * day * 0.6 * uDream;
    c *= 1.0 - smoothstep(0.1, 1.0, d.y) * day * 0.12 * uDream * vec3(0.5, 0.25, 0.0);
  }
  if (uStars > 0.0 && (d.y > 0.0 || uSpace > 0.5)) {
    // (they twinkle through air; in space and over airless land they hold still)
    c += starField(d, starK, uSpaceGrad > 0.5 ? 0.0 : 1.0) * uStars * uFakeStars * (uSpace > 0.5 ? 1.0 : clamp(d.y * 3.0, 0.0, 1.0));
  }
  // the northern lights: curtains of green, purple at the top, folding and drifting across the north
  if (uAurora > 0.001 && d.y > 0.0) {
    float az = atan(d.x, -d.z), north = smoothstep(-0.35, 0.45, -d.z / max(0.001, length(d.xz)));
    vec3 au = vec3(0.0);
    for (int i = 0; i < 3; i++) {
      float fi = float(i), x = az * (2.2 + fi * 0.9) + fi * 1.7;
      float fold = sin(x * 2.0 + uSkyT * (0.05 + fi * 0.02)) * 0.5 + sin(x * 4.7 - uSkyT * 0.07 + fi) * 0.3 + sin(x * 9.3 + uSkyT * 0.11) * 0.2;
      float base = 0.16 + fi * 0.07 + 0.05 * fold, hh = d.y - base;
      float curtain = smoothstep(-0.015, 0.02, hh) * exp(-max(hh, 0.0) * (5.0 + fi * 2.0));
      float rays = 0.55 + 0.45 * sin(az * (70.0 + fi * 23.0) + sin(az * 6.0 + uSkyT * 0.2 + fi) * 5.0);
      float glow = 0.6 + 0.4 * sin(az * 3.0 - uSkyT * 0.09 + fi * 2.1);
      vec3 col = mix(vec3(0.12, 1.0, 0.45), vec3(0.65, 0.25, 0.95), clamp(hh * 4.5, 0.0, 1.0));
      au += col * curtain * rays * glow * (1.0 - fi * 0.25);
    }
    c += au * north * uAurora * 0.55;
  }
  // a storm still far off: a dark bank of cloud along that side of the sky, its top rising as it comes closer
  if (uStorm.w > 0.001 && d.y > -0.06) {
    vec2 hd = normalize(d.xz + vec2(1e-5));
    float facing = dot(hd, uStorm.xy);
    if (facing > 0.0) {
      float az = atan(d.x, d.z);
      float top = 95.0 * facing / max(uStorm.z, 60.0);
      top += (0.012 * sin(az * 19.0) + 0.008 * sin(az * 47.0 + 1.3) + 0.005 * sin(az * 113.0 + 2.1)) * sqrt(facing);
      top = min(top, 0.9);
      float bank = smoothstep(top + 0.006, top - 0.006, d.y) * smoothstep(0.0, 0.3, facing);
      float rim = smoothstep(top - 0.035, top, d.y);
      c = mix(c, mix(uStormCol, uStormCol * 1.7 + 0.04, rim * 0.55), bank * uStorm.w);
    }
  }
  // a rainbow after the rain: the bow 42 degrees round the point opposite the sun, red outside, violet in
  if (uRainbow > 0.001 && d.y > -0.02) {
    float r = acos(clamp(dot(d, -uSunDir), -1.0, 1.0));
    float b = (r - 0.705) / 0.04;
    if (b > -0.25 && b < 1.25) {
      float hh = (1.0 - clamp(b, 0.0, 1.0)) * 0.78;
      vec3 bow = clamp(vec3(abs(hh * 6.0 - 3.0) - 1.0, 2.0 - abs(hh * 6.0 - 2.0), 2.0 - abs(hh * 6.0 - 4.0)), 0.0, 1.0);
      float edge = smoothstep(-0.25, 0.1, b) * smoothstep(1.25, 0.9, b);
      c += bow * edge * uRainbow * 0.22 * smoothstep(-0.02, 0.06, d.y);
    }
  }
  // the sibling planets: steady bright points (they don't twinkle), out at dusk with the first stars
  if (uRealSky > 0.5 && uStars > 0.0 && (d.y > 0.0 || uSpace > 0.5)) {
    for (int i = 0; i < 6; i++) {
      if (i >= uNPlanets) break;
      vec2 pp = billboard(d, uPlanet[i].xyz, uPlanet[i].w * 0.42);
      if (pp.x >= 0.0) {
        float r = length(pp - vec2(7.5)) / 8.0;
        c += uPlanetCol[i].rgb * uPlanetCol[i].a * clamp(1.4 - r * 1.3, 0.0, 1.0) * min(1.0, uStars * 1.6) * (uSpace > 0.5 ? 1.0 : clamp(d.y * 4.0, 0.0, 1.0));
      }
    }
  }
  // the sun (a bright square with a soft rim) and the moon (with its phase), added like light
  if (uShowSun > 0.5) {
    vec3 sunAdd = vec3(0.0);
    vec2 sp = uSunDisc > 0.0 ? vec2(-1.0) : billboard(d, uSunDir, 14.0);
    if (uSunDisc > 0.0) {
      // its real size from here: a hot twelve-sided disc (the game's faceted shapes) in a wide glow of the star's colour
      float ang = acos(clamp(dot(d, uSunDir), -1.0, 1.0));
      vec3 rr = vec3(uSunDir.z, 0.0, -uSunDir.x); float rl = length(rr); rr = rl > 1e-4 ? rr / rl : vec3(1.0, 0.0, 0.0);
      vec3 uu = cross(uSunDir, rr);
      float seg = 6.2831853 / 12.0, th = atan(dot(d, uu), dot(d, rr)) + 3.14159265;
      float poly = uSunDisc * cos(seg * 0.5) / cos(mod(th, seg) - seg * 0.5);
      float core = 1.0 - smoothstep(poly * 0.96, poly, ang);
      float glow = exp(-ang / max(uSunDisc * 2.5, 0.004)) * 0.55 + exp(-ang * 5.0) * 0.16;
      sunAdd = (mix(uSunCol, vec3(1.0), 0.55) * 1.3 * core + uSunCol * glow) * uSunFade;
    }
    for (int i = 0; i < 2; i++) {   // its other suns: smaller discs of their own colours, each in its own glow
      if (i >= uNSuns2) break;
      vec3 sd = uSun2[i].xyz; float rad = max(uSun2[i].w, 0.0015);
      float ang = acos(clamp(dot(d, sd), -1.0, 1.0));
      float core = 1.0 - smoothstep(rad * 0.9, rad, ang);
      float glow = exp(-ang / max(rad * 2.5, 0.004)) * 0.5 + exp(-ang * 7.0) * 0.1;
      sunAdd += (mix(uSun2Col[i], vec3(1.0), 0.5) * 1.2 * core + uSun2Col[i] * glow) * uSunFade;
    }
    if (sp.x >= 0.0) {
      float dd = max(abs(sp.x - 7.5), abs(sp.y - 7.5));
      if (dd < 4.5) sunAdd = vec3(1.0, 0.973, 0.847) * uSunFade;
      else if (dd < 7.5) sunAdd = vec3(1.0, 0.847, 0.416) * (200.0 - (dd - 4.5) * 60.0) / 255.0 * uSunFade;
    }
    if (uRealSky > 0.5) {
      // the moon where its orbit has it, each point of its face lit or not by where the sun is (its crescent turns the
      // way the sun lies); its dark face blots out the sun in an eclipse; in the world's shadow it goes a dull red
      vec2 mp2 = billboard(d, uMoonDir, uMoonSize);
      bool onMoon = mp2.x >= 2.0 && mp2.x < 14.0 && mp2.y >= 2.0 && mp2.y < 14.0;
      if (onMoon) {
        vec3 rr = vec3(uMoonDir.z, 0.0, -uMoonDir.x); float rl = length(rr); rr = rl > 1e-4 ? rr / rl : vec3(1.0, 0.0, 0.0);
        vec3 uu = cross(uMoonDir, rr);
        vec2 st = (mp2 - 7.5) / 6.0;
        vec3 n = st.x * rr + st.y * uu - sqrt(max(0.0, 1.0 - min(1.0, dot(st, st)))) * uMoonDir;
        vec3 mc = vec3(0.875, 0.894, 0.925) * (0.9 + h2(mp2) * 0.1);
        ivec2 ip = ivec2(mp2);
        if ((ip == ivec2(5, 5)) || (ip == ivec2(6, 5)) || (ip == ivec2(9, 9)) || (ip == ivec2(10, 9)) || (ip == ivec2(9, 10)) || (ip == ivec2(5, 10)) || (ip == ivec2(11, 4))) mc = vec3(0.682, 0.714, 0.769);
        mc = mix(mc, mc * vec3(1.0, 0.55, 0.22) * 1.12, uHarvest);
        mc = mix(mc, mc * vec3(0.55, 0.2, 0.12), uLunarEclipse);
        bool lit = dot(n, uSunDir) > 0.0;
        c += mc * (lit ? 1.0 : 0.07) * uSunFade;   // (the moon, in front of the sun: none of the sun shows through it)
      } else c += sunAdd;
    } else c += sunAdd;
    if (uRealSky > 0.5) {} else {
    vec2 mp = billboard(d, -uSunDir, 10.0 * (1.0 + 0.6 * uHarvest));
    if (mp.x >= 2.0 && mp.x < 14.0 && mp.y >= 2.0 && mp.y < 14.0) {
      vec3 mc = vec3(0.875, 0.894, 0.925) * (0.9 + h2(mp) * 0.1);
      ivec2 ip = ivec2(mp);
      if ((ip == ivec2(5, 5)) || (ip == ivec2(6, 5)) || (ip == ivec2(9, 9)) || (ip == ivec2(10, 9)) || (ip == ivec2(9, 10)) || (ip == ivec2(5, 10)) || (ip == ivec2(11, 4))) mc = vec3(0.682, 0.714, 0.769);
      mc = mix(mc, mc * vec3(1.0, 0.55, 0.22) * 1.12, uHarvest);
      // the phase: 0 full, 1-3 waning (lit on the left), 4 new, 5-7 waxing (lit on the right)
      float u = (mp.x - 7.5) / 6.0, s = cos(float(uMoonPhase) * 0.785398);
      bool lit = uMoonPhase == 0 || (uMoonPhase < 4 ? u < s : (uMoonPhase > 4 && u > -s));
      c += mc * (lit ? 1.0 : 0.07) * uSunFade;
    }
    }
  }
  if (uOwnRing.w > 0.5 && d.y > -0.02) {   // its own rings: the ray from the land (one radius up from its centre) to their plane
    vec3 C = vec3(0.0, -1.0, 0.0);
    float dn = dot(d, uOwnRingN);
    if (abs(dn) > 1e-4) {
      float t = dot(C, uOwnRingN) / dn;
      if (t > 0.0) {
        vec3 H = d * t - C; float r = length(H);
        float a = ringBand(uOwnRing, r);
        if (a > 0.003) {
          float tt = (r - uOwnRing.x) / max(0.01, uOwnRing.y - uOwnRing.x);
          vec3 alb = mix(uOwnRingA, uOwnRingB, 0.5 + 0.5 * sin(tt * 37.0) * sin(tt * 11.0 + 0.7));
          float lit = sphereHit(H, uSunDir, 1.0).x > 0.0 ? 0.05 : 1.0;   // (in the world's shadow)
          float face = abs(dot(uSunDir, uOwnRingN)) * 0.6 + 0.4;
          c = mix(c, alb * uSunCol * lit * face + c * 0.25, a * 0.85 * smoothstep(-0.02, 0.05, d.y));
        }
      }
    }
  }
  if (uDeck > 0.0) { vec4 dk = cloudDeck(d); c = mix(c, dk.rgb, dk.a); }
  // in orbit: the home world filling the sky below, lit by the sun, turning once a day: seas, land, ice at the poles,
  // cloud drifting over it, its night side dark, a thin blue rim of air at its edge (in front of anything behind it)
  if (uSpace > 0.5 && uGlobeDist > 0.5) {   // (none: a round planet's own globe is drawn from its land, render/round_globe_layer.cpp)
    vec3 pc = normalize(uGlobeDir);
    vec3 C = pc * uGlobeDist;
    float bq = dot(d, C), disc = bq * bq - (dot(C, C) - 1.0);
    vec3 axis = normalize(vec3(0.25, 0.35, -1.0));
    int kind = int(uGlobeKind + 0.5);
    vec3 airCol = kind == 0 ? vec3(0.25, 0.5, 1.0) : kind == 2 ? vec3(0.85, 0.5, 0.35) : kind == 3 ? vec3(0.7, 0.6, 0.45) : vec3(0.0);
    if (uGlobeTexOn > 0.5) airCol = uGlobeAir * 0.8;
    if (uGlobeTexOn > 0.5) {
      // the world's own picture and cloud shell (the same its globe wears in other skies), shaded a pixel at a time with its
      // air along the rim and its halo past it (planet.glsl), and its rings round it when it wears them
      vec3 P = normalize(uGlobePole);
      vec3 X = normalize(cross(P, abs(P.y) < 0.9 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0)));
      vec3 Z = cross(X, P);
      mat3 toL = transpose(mat3(X, P, Z));
      Globe G;
      G.ro = toL * (-C); G.rd = toL * d; G.L = toL * uSunDir;
      G.lightCol = uGlobeLight; G.night = uGlobeLight * 0.05; G.air = uGlobeAir; G.airThick = uGlobeThick;
      G.spin = uGlobeSpin; G.cloudSpin = uGlobeCloudSpin; G.flow = uGlobeFlow; G.cover = uGlobeTexOn > 0.75 ? uGlobeCover : 0.0;
      G.time = uSkyT; G.lod = 0.0; G.detail = 1.0; G.gas = uGlobeGas; G.ring = uGlobeRing;
      vec4 g;
      if (uGlobeTexOn > 0.75) g = globeShade(G, uGlobeTex, uGlobeClouds);
      else {   // (its picture still being painted: its plain colour)
        vec2 hh = sphereHit(G.ro, G.rd, 1.0);
        g = hh.x > 0.0 ? vec4(globeGround(G, normalize(G.ro + G.rd * hh.x), uGlobeFlat, 0.0, 0.0, 0.0, 1.0), 1.0) : vec4(0.0);
      }
      c = c * (1.0 - g.a) + g.rgb;
      if (uGlobeRing.w > 0.5 && abs(G.rd.y) > 1e-4) {
        float t = -G.ro.y / G.rd.y;
        vec2 hh = sphereHit(G.ro, G.rd, 1.0);
        if (t > 0.0 && (hh.x < 0.0 || t < hh.x)) {
          vec3 q = G.ro + G.rd * t;
          float r = length(q.xz), a = ringBand(uGlobeRing, r);
          if (a > 0.003) {
            float tt = (r - uGlobeRing.x) / max(0.01, uGlobeRing.y - uGlobeRing.x);
            vec3 alb = mix(uGlobeRingA, uGlobeRingB, 0.5 + 0.5 * sin(tt * 37.0) * sin(tt * 11.0 + 0.7));
            float lit = G.L.y * G.ro.y > 0.0 ? 0.75 + 0.25 * abs(G.L.y) : 0.32;
            vec2 sh = sphereHit(q, G.L, 1.0);
            if (sh.x > 0.0) lit *= 0.08;   // (in the world's shadow)
            c = mix(c, alb * (uGlobeLight * lit + uGlobeLight * 0.05), a);
          }
        }
      }
    } else if (disc > 0.0 && bq > 0.0) {
      vec3 n = normalize(d * (bq - sqrt(disc)) - C);
      vec3 pS = turnAbout(n, axis, -uSpin);
      float lat = abs(dot(pS, axis));
      vec3 col;
      if (kind == 0) {   // the home world: seas, land, ice at the poles, cloud drifting over it
        float land = fbm(pS * 2.2 + 3.0);
        float hgt = fbm(pS * 6.0 + 11.0);
        vec3 sea = mix(vec3(0.03, 0.10, 0.26), vec3(0.08, 0.30, 0.48), smoothstep(0.44, 0.52, land));
        vec3 ground = mix(vec3(0.22, 0.40, 0.15), vec3(0.55, 0.47, 0.30), smoothstep(0.45, 0.65, hgt));
        ground = mix(ground, vec3(0.42, 0.40, 0.37), smoothstep(0.62, 0.72, hgt));
        col = land > 0.52 ? ground : sea;
        col = mix(col, vec3(0.88, 0.92, 0.97), smoothstep(0.80, 0.88, lat + (fbm(pS * 5.0) - 0.5) * 0.12));   // the ice caps
        float cl = smoothstep(0.55, 0.72, fbm(turnAbout(pS, axis, uSkyT * 0.004) * 3.5 + 21.0));
        col = mix(col, vec3(0.95, 0.96, 0.98), cl * 0.85);
      } else if (kind == 1) {   // a grey moon: dark plains, bright highlands, craters
        float m = fbm(pS * 3.0 + 7.0), cr = fbm(pS * 14.0 + 2.0);
        col = mix(vec3(0.30, 0.30, 0.31), vec3(0.62, 0.61, 0.60), smoothstep(0.42, 0.58, m));
        col *= 0.85 + 0.3 * smoothstep(0.55, 0.75, cr);
      } else if (kind == 2) {   // the red world: rust and dark dust, white caps
        float m = fbm(pS * 2.6 + 5.0), h = fbm(pS * 8.0 + 13.0);
        col = mix(vec3(0.50, 0.22, 0.12), vec3(0.72, 0.40, 0.24), smoothstep(0.4, 0.62, m));
        col = mix(col, vec3(0.30, 0.16, 0.10), smoothstep(0.62, 0.74, h) * 0.6);
        col = mix(col, vec3(0.92, 0.90, 0.88), smoothstep(0.82, 0.9, lat));
      } else if (kind == 3) {   // the giant: bands across it, their edges stirred, a great storm
        float lt = dot(pS, axis);
        float band = sin(lt * 22.0 + (fbm(pS * 4.0 + vec3(uSkyT * 0.002, 0.0, 0.0)) - 0.5) * 3.0);
        col = mix(vec3(0.80, 0.68, 0.50), vec3(0.58, 0.40, 0.28), band * 0.5 + 0.5);
        col = mix(col, vec3(0.92, 0.86, 0.74), smoothstep(0.75, 0.95, abs(lt)) * 0.4);
        vec3 sp = normalize(vec3(0.6, -0.3, 0.74));
        float storm = 1.0 - smoothstep(0.03, 0.07, length(pS - sp) * vec2(1.0, 1.8).x);
        col = mix(col, vec3(0.72, 0.30, 0.20), storm);
      } else {   // a volcanic moon: yellow sulphur, black flows, glowing spots
        float m = fbm(pS * 4.0 + 9.0), hot = fbm(pS * 16.0 + 4.0);
        col = mix(vec3(0.78, 0.70, 0.30), vec3(0.16, 0.13, 0.10), smoothstep(0.45, 0.6, m));
        col += vec3(1.0, 0.4, 0.1) * smoothstep(0.74, 0.8, hot) * 0.8;
      }
      float lit = clamp(dot(n, uSunDir) * 1.4 + 0.15, 0.0, 1.0);
      vec3 world = col * (0.03 + lit * 1.05);
      float rim = pow(1.0 - clamp(dot(n, -d), 0.0, 1.0), 3.0);
      world += airCol * rim * (0.15 + lit * 0.7);
      c = world;
    } else if (dot(airCol, airCol) > 0.0) {
      // the air's glow just past the edge
      float edge = acos(clamp(dot(d, pc), -1.0, 1.0)) - asin(1.0 / uGlobeDist);
      if (edge > 0.0 && edge < 0.06) c += airCol * (1.0 - edge / 0.06) * 0.35 * clamp(dot(normalize(d - pc * dot(d, pc)), uSunDir) + 0.5, 0.0, 1.0);
    }
  }
  // a whisper of noise (half a step of the 8-bit picture) so the long gradients don't band
  c += (fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453) + fract(sin(dot(gl_FragCoord.xy, vec2(39.346, 11.135))) * 24634.6345) - 1.0) / 255.0;
  fragColor = vec4(DQ_GRADE(c), 1.0);
}
#endif
