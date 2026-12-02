// planet.glsl — a world seen from far off, shaded a pixel at a time (sky_body.glsl's globes, sky.glsl's world under the
// ship): the ray from the eye against the globe and the shell of its air (in its own radii, its axis +y), its picture by
// longitude and latitude (turned by its spin; a giant's bands each turning at their own pace), its cloud shell drifting
// over the ground and throwing shadows on it, the sun's light with a soft edge where the air carries it round, a glint off
// its seas, and its air: a glow thickest along the rim, warm on the line between day and night, bright as a ring when the
// sun is behind it, and a halo just past the limb.
#ifndef DQ_PLANET
#define DQ_PLANET
#include "space_noise.glsl"
uniform sampler2D uNoise;   // tiling noise (render/space_backdrop.cpp spaceNoiseTexture)
const float DQ_PI = 3.14159265;

struct Globe {
  vec3 ro, rd;          // the eye and the ray, local (its radii)
  vec3 L;               // the way to the sun, local
  vec3 lightCol, night; // the system's light; the dark side's faint glow
  vec3 air; float airThick;   // its air's colour and how thick (0 none)
  float spin, cloudSpin, flow;   // radians turned; the clouds' own turn; a giant's band flow (radians a band drifts)
  float cover;          // how much of its cloud shell shows (0 none)
  float time, lod;      // (lod: the picture's level, about a texel a pixel)
  float detail;         // seen up close (the world under the ship): the fine grain painted over its picture, 0..1
  int gas;              // a giant: no ground, bands of cloud turning at their own pace
  vec4 ring;            // its rings: inner, outer edge (its radii), how solid, 1 if it has them (their shadow on it)
};

// the rings' bands: many fine ones, a faint inner run, the bright broad one, a dark gap, the outer run
float ringBand(vec4 ring, float r) {
  float t = (r - ring.x) / max(0.01, ring.y - ring.x);
  if (t < 0.0 || t > 1.0) return 0.0;
  float a = t < 0.22 ? 0.35 : t < 0.6 ? 0.95 : t < 0.67 ? 0.07 : 0.72;
  float fine = 0.75 + 0.25 * sin(t * 211.0) * sin(t * 57.0 + 1.3) + 0.12 * sin(t * 517.0);
  a *= clamp(fine, 0.0, 1.2) * smoothstep(0.0, 0.03, t) * smoothstep(1.0, 0.96, t);
  return a * ring.z;
}

// longitude and latitude of a point on the unit globe -> the picture's place
vec2 globeUv(vec3 p, float turn) {
  float lon = atan(p.z, p.x) + turn;
  return vec2(fract(lon / (2.0 * DQ_PI)), 0.5 - asin(clamp(p.y, -1.0, 1.0)) / DQ_PI);
}

// the ray against a sphere of radius r: (near, far), or (-1, -1)
vec2 sphereHit(vec3 ro, vec3 rd, float r) {
  float b = dot(ro, rd), c = dot(ro, ro) - r * r, h = b * b - c;
  if (h < 0.0) return vec2(-1.0);
  h = sqrt(h);
  return vec2(-b - h, -b + h);
}

// its air along the ray: rgb the light it sends, a how much of the ground's light gets through. hitT: where the ray meets
// the ground (or -1)
vec4 globeAir(Globe G, float hitT) {
  if (G.airThick <= 0.0) return vec4(0.0, 0.0, 0.0, 1.0);
  float top = 1.0 + 0.035 + G.airThick * 0.07;
  vec2 a = sphereHit(G.ro, G.rd, top);
  if (a.y <= 0.0) return vec4(0.0, 0.0, 0.0, 1.0);
  float t0 = max(a.x, 0.0), t1 = hitT > 0.0 ? hitT : a.y;
  float path = max(t1 - t0, 0.0) / (top - 1.0);          // in shell thicknesses
  // the air thins with height: weigh the path by how low it runs (its lowest point)
  float tm = clamp(-dot(G.ro, G.rd), t0, t1);
  vec3 pm = G.ro + G.rd * tm;
  float low = clamp((top - length(pm)) / (top - 1.0), 0.0, 1.0);
  float dens = path * (0.25 + 0.75 * low) * (0.4 + G.airThick * 1.2) * 0.25;   // (thin seen straight down, thick along the rim)
  float scat = 1.0 - exp(-dens);
  vec3 n = normalize(pm);
  float sunAt = dot(n, G.L);
  float lit = smoothstep(-0.45, 0.35, sunAt);                    // (light carried round past the line between day and night)
  float dusk = clamp(1.0 - abs(sunAt + 0.05) * 3.2, 0.0, 1.0);   // the warm band at the terminator
  float fwd = pow(max(dot(G.rd, G.L), 0.0), 10.0) * 1.6;          // the sun behind it: its rim a bright ring
  vec3 warm = mix(G.air, vec3(1.0, 0.55, 0.3), 0.65);
  vec3 col = mix(G.air, warm, dusk * 0.7) * G.lightCol;
  vec3 glow = col * scat * (lit * 1.25 + fwd * smoothstep(-0.6, 0.1, sunAt));
  float keep = exp(-dens * 0.4);
  return vec4(glow, keep);
}

// the lit ground (and its clouds) at p, the point the ray met: alb its picture, water how much of it is sea, cl the cloud there,
// shadow the cloud between it and the sun, ringShade the rings' shadow
vec3 globeGround(Globe G, vec3 p, vec3 alb, float water, float cl, float shadow, float ringShade) {
  vec3 n = p;
  float ndl = dot(n, G.L);
  float soft = G.airThick > 0.0 ? 0.18 : 0.06;
  float diff = smoothstep(-soft, soft, ndl) * (0.3 + 0.7 * max(ndl, 0.0)) * ringShade;
  vec3 ground = alb * (G.lightCol * diff * (1.0 - shadow * 0.55) + G.night);
  // the sun's glint off the sea
  vec3 h = normalize(G.L - G.rd);
  float spec = water * pow(max(dot(n, h), 0.0), 60.0) * 1.4 * smoothstep(0.0, 0.2, ndl) * (1.0 - cl);
  ground += G.lightCol * spec;
  // the clouds: white, lit softly (they catch the light a little past the terminator), the night side dim
  float cdiff = smoothstep(-0.25, 0.4, ndl) * (0.45 + 0.55 * max(ndl, 0.0)) * ringShade;
  vec3 cloud = vec3(0.96, 0.97, 1.0) * (G.lightCol * cdiff + G.night * 0.8);
  return mix(ground, cloud, cl);
}

// the whole of it along one ray: rgb premultiplied, a how much of what's behind it it hides (0 past the limb: its halo
// is light added over the sky)
vec4 globeShade(Globe G, sampler2D paint, sampler2D clouds) {
  vec2 h = sphereHit(G.ro, G.rd, 1.0);
  bool hit = h.x > 0.0;
  vec4 air = globeAir(G, hit ? h.x : -1.0);
  if (!hit) return vec4(air.rgb, 0.0);
  vec3 p = normalize(G.ro + G.rd * h.x);
  float lat = asin(clamp(p.y, -1.0, 1.0));
  // a giant's bands drift at their own pace by latitude; the ground turns with the world
  float turn = G.spin + (G.gas == 1 ? G.flow * (sin(lat * 7.0) * 0.6 + sin(lat * 17.0 + 1.3) * 0.4) : 0.0);
  vec4 tex = textureLod(paint, globeUv(p, turn), G.lod);
  if (G.detail > 0.0) {   // up close: the land's grain (hills, scree, scrub) and the sea's swell finer than the picture holds
    vec2 uv = globeUv(p, turn) * vec2(48.0, 24.0);
    float g = textureLod(uNoise, uv, G.lod).r, g2 = textureLod(uNoise, uv * 4.0 + 0.3, G.lod).a;
    float k = (1.0 - tex.a * 0.7) * G.detail;
    tex.rgb *= 1.0 + ((g - 0.5) * 0.5 + (g2 - 0.5) * 0.3) * k;
  }
  float cl = 0.0, sh = 0.0;
  if (G.cover > 0.0) {
    cl = textureLod(clouds, globeUv(p, G.cloudSpin), G.lod).r * G.cover;
    // the cloud's shadow: the cloud a little toward the sun from here
    vec3 ps = normalize(p + G.L * 0.025);
    sh = textureLod(clouds, globeUv(ps, G.cloudSpin), G.lod + 1.0).r * G.cover;
  }
  float ringShade = 1.0;
  if (G.ring.w > 0.5 && abs(G.L.y) > 0.001) {   // the rings between it and the sun: a band of shadow across the lit side
    float t = -p.y / G.L.y;
    if (t > 0.0) { vec3 q = p + G.L * t; ringShade = 1.0 - 0.85 * ringBand(G.ring, length(q.xz)); }
  }
  vec3 col = globeGround(G, p, tex.rgb, G.gas == 1 ? 0.0 : tex.a, clamp(cl, 0.0, 1.0), clamp(sh, 0.0, 1.0), ringShade);
  return vec4(col * air.a + air.rgb, 1.0);
}
#endif
