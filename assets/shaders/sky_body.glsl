// sky_body.glsl — a body of the star system in the sky (render/sky_bodies.cpp): a smooth globe shaded a pixel at a time
// (planet.glsl: the ray from the eye against it and its air), painted with its picture and wrapped in its drifting cloud
// shell, its air glowing along the rim and in a halo past it, and its rings (banded annuli: the globe's shadow falls across
// them and theirs across the globe). Seen from a land with air it sits inside that air: by day the sky's light lies over
// it and the haze thickens toward the horizon; by night, in space and on airless worlds it is crisp. Drawn behind
// everything (at the far depth, only where nothing else is), far bodies before near ones. uMode: 0 the globe and its air
// (a shell round it a little past the air, the globe found inside by the ray), 2 its rings.
#include "common.glsl"
#include "planet.glsl"
#ifdef VERTEX
layout(location = 0) in vec3 aPos;      // the local shape: a unit globe (y its axis) or the ring's annulus (y = 0)
layout(location = 1) in vec3 aFacet;    // (unused: the globe is shaded by its ray)
uniform mat4 uViewProj;                 // the camera's turn only (the sky is at infinity)
uniform vec3 uCenter;                   // where the body sits, in sky units
uniform mat3 uBasis;                    // local -> sky (columns: its x, its axis, its z)
uniform float uScale;                   // its radius in sky units
uniform float uShell;                   // the shell drawn round it (in its radii): past its air's halo
out vec3 vLocal;
out vec3 vDir;
void main() {
  vLocal = aPos * uShell;
  vec3 w = uCenter + uBasis * (vLocal * uScale);
  vDir = w;
  vec4 c = uViewProj * vec4(w, 1.0);
  gl_Position = vec4(c.xy, c.w * 0.99995, c.w);   // (the far depth: only where the land left the picture empty)
}
#endif
#ifdef FRAGMENT
in vec3 vLocal;
in vec3 vDir;
out vec4 fragColor;
uniform int uMode;
uniform sampler2D uPaint;               // its picture (rgb; a: how much is sea), longitude across, latitude down
uniform sampler2D uClouds;              // its cloud shell (r)
uniform float uSpin, uCloudSpin, uFlow; // radians turned: the ground, the clouds, a giant's bands' drift
uniform float uCover;                   // how much of its cloud shell shows
uniform float uLod;                     // the pictures' level (about a texel a pixel)
uniform int uGas;
uniform vec3 uLightL;                   // the way to the sun, local
uniform vec3 uCamL;                     // the eye, local (in its radii)
uniform vec3 uLightCol, uNight;         // the system's light; the night side's faint glow
uniform vec3 uAirCol; uniform float uAirThick;   // its own air
uniform vec4 uRing;                     // inner, outer edge (radii), how solid, 1 if it has rings
uniform vec3 uRingA, uRingB;
uniform float uDayAir;                  // the land's sky light over it (0 night, space, airless .. 1 bright day)
uniform float uThick;                   // the land's air it is seen through (0 none)
uniform vec3 uHaze;                     // that air's haze at the horizon
uniform vec4 uBelow;                    // in orbit: the world under the ship (way, how far in its radii); w 0: none
uniform float uFade;                    // 0..1 (coming into view)
uniform int uSolid;                     // 1: the ground under you (render/sky.cpp addGroundGlobe): never see-through
uniform vec3 uFogCol;                   // (the ground: the land's own fog, as its far land fades into it)

// the eye's ray to a point hits the globe first
bool hidden(vec3 p) {
  vec3 d = p - uCamL; float L = length(d); d /= L;
  float b = dot(uCamL, d), c = dot(uCamL, uCamL) - 1.0, h = b * b - c;
  if (h < 0.0) return false;
  float t = -b - sqrt(h);
  return t > 0.0 && t < L - 0.002;
}
// how much air lies between the eye and the sky toward d, and what it does to a body seen through it
vec4 throughAir(vec3 d) {
  if (uThick <= 0.0) return vec4(0.0, 0.0, 0.0, 1.0);
  float el = uSolid == 1 ? abs(d.y) : max(d.y, 0.0);   // (the ground: clear straight down, hazed toward the horizon)
  float mass = 1.0 / (el + 0.06);
  float T = exp(-uThick * mass * 0.35);                 // what gets through
  vec3 scat = uHaze * (1.0 - T) * uDayAir;              // the air's own light laid over it
  return vec4(scat, T);
}
void main() {
  vec3 d = normalize(vDir);
  if (uBelow.w > 0.5) {   // behind the world under the ship
    vec3 C = uBelow.xyz * uBelow.w;
    float bq = dot(d, C), disc = bq * bq - (dot(C, C) - 1.0);
    if (disc > 0.0 && bq > 0.0) discard;
  }
  vec4 air = throughAir(d);
  // the day sky's light over a body: its dark side gives way to the sky, its lit side pales
  float keep = mix(1.0, 0.3, uDayAir);
  if (uMode == 0) {
    Globe G;
    G.ro = uCamL; G.rd = normalize(vLocal - uCamL); G.L = normalize(uLightL);
    G.lightCol = uLightCol; G.night = uNight; G.air = uAirCol; G.airThick = uAirThick;
    G.spin = uSpin; G.cloudSpin = uCloudSpin; G.flow = uFlow; G.cover = uCover; G.time = 0.0; G.lod = uLod; G.detail = 0.0; G.gas = uGas; G.ring = uRing;
    vec4 g = globeShade(G, uPaint, uClouds);
    if (g.a <= 0.0 && dot(g.rgb, g.rgb) < 1e-7) discard;
    // its air's halo is washed out by a bright day sky; the land's own air lies over all of it
    vec3 col = g.rgb * air.a * mix(1.0, 0.55, uDayAir) + air.rgb * g.a;
    if (g.a <= 0.0) col *= 1.0 - 0.8 * uDayAir;
    float a = g.a * keep * mix(1.0, air.a, uDayAir) * uFade;
    if (uSolid == 1) {   // (the ground: its face whole, its air's rim beyond it left to the sky; seen through its air as far land is,
                         // the land's fog over it by the air's thickness: an airless world's ground keeps its own face)
      if (g.a < 0.5) discard;
      a = 1.0;
      col = mix(col, uFogCol * mix(0.78, 1.0, smoothstep(-0.35, 0.0, d.y)), clamp(uThick * 2.6, 0.0, 0.88));
    }
    fragColor = vec4(DQ_GRADE(col) * uFade, a);
  } else {
    vec3 q = vLocal;
    float r = length(q.xz);
    float a = ringBand(uRing, r);
    if (a < 0.01 || hidden(q)) discard;
    float t = (r - uRing.x) / max(0.01, uRing.y - uRing.x);
    vec3 alb = mix(uRingA, uRingB, 0.5 + 0.5 * sin(t * 37.0) * sin(t * 11.0 + 0.7));
    // lit on the sun's face, a dim glow through it on the other; the globe's shadow across it
    float sunSide = uLightL.y * (uCamL.y - q.y);
    float lit = sunSide > 0.0 ? 0.75 + 0.25 * abs(uLightL.y) : 0.32;   // (a sheet of ice and dust: bright on its sunlit face even with the sun low over it)
    vec3 L = uLightL; float b = dot(q, L), c = dot(q, q) - 1.0;
    if (b < 0.0 && b * b - c > 0.0) lit *= 0.08;
    vec3 col = alb * (uLightCol * lit + uNight);
    col = col * air.a * mix(1.0, 0.55, uDayAir) + air.rgb * a;
    a *= keep * mix(1.0, air.a, uDayAir) * uFade;
    fragColor = vec4(DQ_GRADE(col) * a * uFade, a);
  }
}
#endif
