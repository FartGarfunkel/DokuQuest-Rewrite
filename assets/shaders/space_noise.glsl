// space_noise.glsl — the hashing and noise space's shaders share (space_bake.glsl, sky.glsl, sky_body.glsl, travel_fx.glsl):
// integer hashes (the same on every card, no sine), smooth gradient noise in 3D, its octaves, and a ridged form of it for
// wisps and lanes of dust
#ifndef DQ_SPACE_NOISE
#define DQ_SPACE_NOISE
uvec3 dqPcg3(uvec3 v) {
  v = v * 1664525u + 1013904223u;
  v.x += v.y * v.z; v.y += v.z * v.x; v.z += v.x * v.y;
  v ^= v >> 16u;
  v.x += v.y * v.z; v.y += v.z * v.x; v.z += v.x * v.y;
  return v;
}
// three numbers 0..1 from a cell and a seed
vec3 dqHash3(ivec3 c, uint seed) { return vec3(dqPcg3(uvec3(c) + uvec3(seed, seed * 7u, seed * 13u)) & uvec3(0xFFFFFFu)) / 16777215.0; }
float dqHash1(ivec3 c, uint seed) { return dqHash3(c, seed).x; }
// gradient noise, -1..1
float dqNoise(vec3 p, uint seed) {
  ivec3 i = ivec3(floor(p)); vec3 f = fract(p);
  vec3 u = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
  float n[8];
  for (int k = 0; k < 8; k++) {
    ivec3 o = ivec3(k & 1, (k >> 1) & 1, (k >> 2) & 1);
    vec3 g = dqHash3(i + o, seed) * 2.0 - 1.0;
    n[k] = dot(g, f - vec3(o));
  }
  float x0 = mix(n[0], n[1], u.x), x1 = mix(n[2], n[3], u.x), x2 = mix(n[4], n[5], u.x), x3 = mix(n[6], n[7], u.x);
  return mix(mix(x0, x1, u.y), mix(x2, x3, u.y), u.z) * 1.6;
}
// octaves, 0..1 round 0.5
float dqFbm(vec3 p, uint seed, int oct) {
  float s = 0.0, a = 0.5, n = 0.0;
  for (int k = 0; k < 8; k++) {
    if (k >= oct) break;
    s += dqNoise(p, seed + uint(k) * 101u) * a; n += a;
    p = p * 2.03 + vec3(1.7, 9.2, 3.1); a *= 0.5;
  }
  return s / n * 0.5 + 0.5;
}
// ridged octaves: thin bright lines where the noise crosses zero, 0..1
float dqRidged(vec3 p, uint seed, int oct) {
  float s = 0.0, a = 0.5, n = 0.0, w = 1.0;
  for (int k = 0; k < 8; k++) {
    if (k >= oct) break;
    float r = 1.0 - abs(dqNoise(p, seed + uint(k) * 211u));
    r *= r; r *= w; w = clamp(r * 1.6, 0.0, 1.0);
    s += r * a; n += a;
    p = p * 2.11 + vec3(5.3, 1.1, 7.7); a *= 0.5;
  }
  return s / n;
}
#endif
