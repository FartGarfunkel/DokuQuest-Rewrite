// travel_fx.glsl — the ship's trip seen from aboard (render/travel_fx_layer.cpp): drawn where the sky shows (through the
// glass, past the hull), at the sky's depth.
//   uMode 0, the way out: the stars drawn out into streaks streaming past from the point ahead (and closing on the point
//            behind), longer and faster with the speed; then the jump's tunnel: a tube of light round the way ahead, two
//            layers of streaming wisps in the new system's nebula colours over a bright heart at its far end, turning
//   uMode 1, the flash: a wash of light over everything (the jump in and out, the drive's kick, the arrival)
//   uMode 2, a ship dropping out of its jump (or jumping away) out there: a burst of light where it is, its spikes, a line of
//            light along its way (drawn at its depth: hidden behind what stands in front of it)
#include "space_noise.glsl"
#ifdef VERTEX
out vec2 vNdc;
uniform float uDepth;
void main() {
  vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2) * 2.0 - 1.0;
  vNdc = p;
  gl_Position = vec4(p, uDepth, 1.0);
}
#endif
#ifdef FRAGMENT
in vec2 vNdc;
out vec4 fragColor;
uniform int uMode;
uniform mat4 uInvViewProj;
uniform vec3 uAxis;              // the way ahead, in the sky
uniform float uStreak, uSpeed, uLen;   // the streaks: how strong, how fast they stream, how long
uniform float uTunnel, uTunnelT;       // the tunnel: how far in (0..1) and its own clock
uniform vec3 uColA, uColB, uCore, uStreakCol;
uniform float uTime;
uniform sampler2D uNoise;        // tiling noise (render/space_backdrop.cpp)
uniform vec4 uFlash;             // rgb, how strong
uniform vec4 uGlow;              // a ship's burst: its centre on the screen (-1..1), its size (in the screen's heights), the screen's width over height
uniform vec3 uGlowCol; uniform float uGlowK, uLineK; uniform vec2 uGlowLine;

// the streaks round one way (axis): stars on rays out from it, each a dash moving outward
float streaks(vec3 d, vec3 axis, float t, uint seed) {
  float c = dot(d, axis);
  if (c < 0.02) return 0.0;
  float th = acos(clamp(c, -1.0, 1.0));
  vec3 a1 = normalize(cross(axis, abs(axis.y) < 0.9 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0)));
  vec3 a2 = cross(axis, a1);
  float phi = atan(dot(d, a2), dot(d, a1));
  float k = 0.0;
  for (int L = 0; L < 2; L++) {
    float N = L == 0 ? 220.0 : 90.0;                     // rays round the way
    float fi = (phi / 6.2831853 + 0.5) * N;
    float ci = floor(fi), fr = fract(fi);
    vec3 r = dqHash3(ivec3(int(ci), L, 3), seed);
    if (r.x > 0.55) continue;                            // (not every ray carries a star)
    float w = abs(fr - (0.25 + 0.5 * r.y)) * 6.2831853 / N * sin(th);   // (how far off the ray, in radians)
    float pw = 0.0012 + 0.0016 * r.z;
    float across = exp(-w * w / (pw * pw));
    // along it: log of the angle off the way, the dash moving outward with time
    float u = log(th + 0.002) * 2.2 - t * (0.6 + r.z * 0.8) * uSpeed - r.y * 13.0;
    float cell = floor(u), f = fract(u);
    vec3 q = dqHash3(ivec3(int(ci), int(cell), L + 7), seed);
    float len = clamp(uLen * (0.35 + 0.65 * q.x), 0.02, 0.95);
    float dash = smoothstep(0.0, 0.04, f) * smoothstep(len, len * 0.6, f) * step(q.y, 0.75);
    k += across * dash * (0.5 + q.z) * smoothstep(0.03, 0.25, th);
  }
  return k;
}

vec3 tunnel(vec3 d, vec3 axis) {
  float c = dot(d, axis);
  float th = acos(clamp(c, -1.0, 1.0));
  vec3 a1 = normalize(cross(axis, abs(axis.y) < 0.9 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0)));
  vec3 a2 = cross(axis, a1);
  float phi = atan(dot(d, a2), dot(d, a1));
  // the tube: a point on it at depth z down the way shows at the angle atan(1 / z); its depth runs to the far end
  float z = 1.0 / max(tan(min(th, 1.5)), 0.02);
  float depth = log(1.0 + z);
  float t = uTunnelT;
  float tw = phi + t * 0.45 + depth * 1.1;                 // (the tube turns, and twists the deeper it goes)
  // two layers of wisps streaming toward you, stretched along the tube (round it the picture tiles: no seam)
  float u = tw / 6.2831853;
  float a = texture(uNoise, vec2(u * 3.0, depth * 0.35 - t * 0.55)).r;
  float b = texture(uNoise, vec2(u * 5.0 - t * 0.05, depth * 0.55 - t * 0.85)).b;
  float streak = texture(uNoise, vec2(u * 9.0, depth * 0.08 - t * 0.3)).b;
  vec3 col = uColB * 0.1 + uColA * 0.06;
  col += uColA * smoothstep(0.42, 0.8, a) * 0.95;
  col += uColB * pow(b, 2.4) * 0.9;
  col += mix(uColA, vec3(1.0), 0.45) * pow(streak, 9.0) * 0.55;
  // its far end: a bright heart the wisps pour out of; behind you it closes into the dark
  col += uCore * (exp(-th * th / 0.008) * 1.4 + exp(-th / 0.22) * 0.22);
  col *= smoothstep(-0.2, 0.6, c) * 0.85 + 0.15;
  return col;
}

void main() {
  if (uMode == 1) { fragColor = vec4(uFlash.rgb * uFlash.a, uFlash.a); return; }
  if (uMode == 2) {
    vec2 q = (vNdc - uGlow.xy) * vec2(uGlow.w, 1.0);
    float R = max(uGlow.z, 1e-4), r = length(q) / R;
    float core = exp(-r * r * 5.0) * 1.6 + exp(-r * 1.6) * 0.35;
    vec2 ld = normalize(uGlowLine * vec2(uGlow.w, 1.0) + vec2(1e-5));
    float along = dot(q, ld), across = length(q - ld * along);
    float line = exp(-across * across / (R * R * 0.003)) * exp(-abs(along) / (R * 7.0)) * uLineK;
    float spikes = exp(-abs(q.x) / (R * 0.04)) * exp(-abs(q.y) / (R * 1.6)) + exp(-abs(q.y) / (R * 0.04)) * exp(-abs(q.x) / (R * 1.6));
    fragColor = vec4(uGlowCol * (core + line * 1.4 + spikes * 0.35) * uGlowK, 0.0);
    return;
  }
  vec4 w = uInvViewProj * vec4(vNdc, 1.0, 1.0);
  vec3 d = normalize(w.xyz / w.w);
  vec3 col = vec3(0.0); float a = 0.0;
  if (uStreak > 0.001) {
    float s = streaks(d, uAxis, uTime, 17u) + 0.6 * streaks(d, -uAxis, -uTime * 0.6, 29u);
    col += uStreakCol * s * uStreak;
  }
  if (uTunnel > 0.001) {
    vec3 tc = tunnel(d, uAxis);
    col = mix(col, tc, uTunnel);
    a = uTunnel;
  }
  // premultiplied: the tunnel covers the sky behind it; the streaks are added light
  fragColor = vec4(col, a);
}
#endif
