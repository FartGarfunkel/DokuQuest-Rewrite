// sky_body.glsl — a body of the star system in the sky (render/sky_bodies.cpp): a faceted globe painted with its pixel
// picture (lit facet by facet from the sun's way, its night side a faint glow of the system's light), its air's rim, and
// rings (flat banded annuli: the globe's shadow falls across them and theirs across the globe). Seen from a land with air
// it sits inside that air: by day the sky's light lies over it and the haze thickens toward the horizon; by night, in
// space and on airless worlds it is crisp. Drawn behind everything (at the far depth, only where nothing else is), far
// bodies before near ones. uMode: 0 the globe, 1 its rim, 2 its rings.
#include "common.glsl"
#ifdef VERTEX
layout(location = 0) in vec3 aPos;      // the local shape: a unit globe (y its axis) or the ring's annulus (y = 0)
layout(location = 1) in vec3 aFacet;    // the facet's normal (flat: one per triangle)
uniform mat4 uViewProj;                 // the camera's turn only (the sky is at infinity)
uniform vec3 uCenter;                   // where the body sits, in sky units
uniform mat3 uBasis;                    // local -> sky (columns: its x, its axis, its z)
uniform float uScale;                   // its radius in sky units
out vec3 vLocal;
out vec3 vFacet;
out vec3 vDir;
void main() {
  vLocal = aPos; vFacet = aFacet;
  vec3 w = uCenter + uBasis * (aPos * uScale);
  vDir = w;
  vec4 c = uViewProj * vec4(w, 1.0);
  gl_Position = vec4(c.xy, c.w * 0.99995, c.w);   // (the far depth: only where the land left the picture empty)
}
#endif
#ifdef FRAGMENT
in vec3 vLocal;
in vec3 vFacet;
in vec3 vDir;
out vec4 fragColor;
uniform int uMode;
uniform sampler2D uPaint;               // its picture, longitude across, latitude down
uniform float uSpin;                    // radians turned
uniform vec3 uLightL;                   // the way to the sun, local
uniform vec3 uCamL;                     // the eye, local (in its radii)
uniform vec3 uLightCol, uNight;         // the system's light; the night side's faint glow
uniform vec3 uAirCol; uniform float uAirThick;   // its own air's rim
uniform vec4 uRing;                     // inner, outer edge (radii), how solid, 1 if it has rings
uniform vec3 uRingA, uRingB;
uniform float uDayAir;                  // the land's sky light over it (0 night, space, airless .. 1 bright day)
uniform float uThick;                   // the land's air it is seen through (0 none)
uniform vec3 uHaze;                     // that air's haze at the horizon
uniform vec4 uBelow;                    // in orbit: the world under the ship (way, how far in its radii); w 0: none
uniform float uFade;                    // 0..1 (coming into view)

const float PI = 3.14159265;
// the rings' bands: a faint inner band, the bright broad one, a dark gap, the outer band (stepped: painted, not smooth)
float ringBand(float r) {
  float t = (r - uRing.x) / max(0.01, uRing.y - uRing.x);
  if (t < 0.0 || t > 1.0) return 0.0;
  t = floor(t * 40.0) / 40.0;
  float a = t < 0.22 ? 0.35 : t < 0.6 ? 0.95 : t < 0.67 ? 0.07 : 0.72;
  a *= 0.85 + 0.15 * sin(t * 97.0) * sin(t * 31.0);
  return a * uRing.z;
}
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
  float el = max(d.y, 0.0);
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
    vec3 p = normalize(vLocal);
    float lon = atan(p.z, p.x) + uSpin;
    vec2 uv = vec2(fract(lon / (2.0 * PI)), 0.5 - asin(clamp(p.y, -1.0, 1.0)) / PI);
    vec3 alb = texture(uPaint, uv).rgb;
    vec3 n = normalize(vFacet);
    float nl = dot(n, uLightL);
    float lit = clamp(nl * 1.15 + 0.08, 0.0, 1.0);
    // the rings' shadow: a band across the lit side where they stand between it and the sun
    if (uRing.w > 0.5 && abs(uLightL.y) > 0.001) {
      float t = -p.y / uLightL.y;
      if (t > 0.0) { vec3 q = p + uLightL * t; lit *= 1.0 - 0.85 * ringBand(length(q.xz)); }
    }
    vec3 col = alb * (uLightCol * lit + uNight);
    if (uAirThick > 0.0) {   // its own air: a rim on the lit limb
      float rim = pow(1.0 - clamp(dot(p, normalize(uCamL - p)), 0.0, 1.0), 2.5);
      col += uAirCol * rim * clamp(dot(p, uLightL) + 0.2, 0.0, 1.0) * (0.35 + uAirThick) * (1.0 - 0.7 * uDayAir);
    }
    col = col * air.a * mix(1.0, 0.55, uDayAir) + air.rgb;
    float a = keep * mix(1.0, air.a, uDayAir) * uFade;
    fragColor = vec4(DQ_GRADE(col) * uFade, a);
  } else if (uMode == 1) {
    // the halo of its air past the limb: brightest at the edge, on the sunward side
    vec3 p = normalize(vLocal);
    float edge = 1.0 - clamp(dot(p, normalize(uCamL - p * 1.08)), 0.0, 1.0);
    float g = pow(edge, 4.0) * clamp(dot(p, uLightL) * 1.3 + 0.1, 0.0, 1.3);
    vec3 col = uAirCol * g * (0.2 + uAirThick * 0.6) * air.a * (1.0 - 0.8 * uDayAir);   // (a thin halo; washed out by a bright day sky)
    fragColor = vec4(DQ_GRADE(col) * uFade, 0.0);
  } else {
    vec3 q = vLocal;
    float r = length(q.xz);
    float a = ringBand(r);
    if (a < 0.01 || hidden(q)) discard;
    float t = (r - uRing.x) / max(0.01, uRing.y - uRing.x);
    vec3 alb = mix(uRingA, uRingB, 0.5 + 0.5 * sin(floor(t * 40.0) * 1.7));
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
