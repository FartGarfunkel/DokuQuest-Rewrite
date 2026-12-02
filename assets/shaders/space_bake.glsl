// space_bake.glsl — a star system's space, painted once into a picture of the whole sky (longitude across, latitude up:
// render/space_backdrop.cpp), in the system's own frame (+z its north): its three bands of colour (the darkest along its plane), its nebulae (soft clouds and thin wisps in
// its three nebula colours: the dusty one at their edges, the bright one in their hearts, a glow of their own round them,
// long tendrils drawn out of them), dark lanes of dust across them, and the galaxy's band of light with its dark rift. The
// stars, the sun and the bodies are drawn over it every frame (sky.glsl, sky_body.glsl). Alpha: how much the stars show
// there (x2: thinned by dust, crowded in the galaxy's band).
#include "space_noise.glsl"
#ifdef VERTEX
out vec2 vNdc;
void main() {
  vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2) * 2.0 - 1.0;
  vNdc = p;
  gl_Position = vec4(p, 0.0, 1.0);
}
#endif
#ifdef FRAGMENT
in vec2 vNdc;
out vec4 fragColor;
uniform vec2 uSize;                  // the picture's size (it is painted a strip at a time)
uniform vec3 uTop, uMid, uBottom;    // the three bands
uniform float uCentre;               // how tightly the middle band hugs the plane
uniform vec3 uNeb0, uNeb1, uNeb2;    // the nebula colours: mid, bright, dusty
uniform float uFreq, uSparse, uWisp, uTendril, uBright, uFog, uTurb, uDistort;
uniform int uSeed;
uniform vec3 uBandN, uBandCol;       // the galaxy's band: its plane's normal and its light
uniform float uBand;                 // how bright (0: none)
uniform vec3 uBlobs[4];              // the nebulae's hearts (ways), where the clouds gather
uniform float uBlobR[4];
uniform mat3 uSysToGal;             // the system's frame -> the galaxy's (the clouds and the band stand in the galaxy's)
uniform vec3 uCoreDir;               // the way to the galaxy's core (its frame): the band swells there

void main() {
  vec2 uv = gl_FragCoord.xy / uSize;
  float lon = (uv.x - 0.5) * 6.2831853, lat = (uv.y - 0.5) * 3.14159265;
  vec3 d = vec3(cos(lat) * cos(lon), cos(lat) * sin(lon), sin(lat));
  uint S = uint(uSeed);
  // the bands: top over the north, bottom under it, the middle pulled to the plane
  float s = d.z, m = pow(1.0 - abs(s), uCentre);
  vec3 grad = (s > 0.0 ? mix(uTop, uMid, m) : mix(uBottom, uMid, m)) * 0.62;
  // the rest stands in the galaxy's frame: neighbouring stars look out on the same clouds and the same band
  vec3 dg = normalize(uSysToGal * d);
  // where the nebulae live: a few great clouds round their hearts, the rest of the sky open
  float gather = 0.0;
  for (int i = 0; i < 4; i++) if (uBlobR[i] > 0.0) gather = max(gather, 1.0 - smoothstep(uBlobR[i] * 0.25, uBlobR[i], acos(clamp(dot(dg, uBlobs[i]), -1.0, 1.0))));
  // the field, stirred: a slow warp of the way in, then soft octaves (clouds) and ridged ones (wisps)
  vec3 q = dg * uFreq + vec3(float(S & 255u), float((S >> 8) & 255u), float((S >> 16) & 255u)) * 0.37;
  vec3 w = vec3(dqFbm(q * 0.6, S + 11u, 4), dqFbm(q * 0.6 + 5.2, S + 23u, 4), dqFbm(q * 0.6 + 9.7, S + 37u, 4)) - 0.5;
  q += w * (uDistort * 6.0 + uTurb * 0.9);
  // (the field's octaves sit round 0.46, a tenth either side: the sparseness sets how much of the sky they cover)
  float thr = 0.47 + (uSparse - 0.62) * 0.36;
  float base = dqFbm(q * 0.42, S + 3u, 5) + gather * 0.16;
  float cover = smoothstep(thr, thr + 0.13, base);           // where the clouds are
  float halo = smoothstep(thr - 0.09, thr + 0.13, base);     // their glow reaches a little past them
  float soft = dqFbm(q * 0.85 + w * 0.8, S + 5u, 6);         // their bodies: soft billows
  float wisp = dqRidged(q * 1.25 + w * 1.6, S + 7u, 5);      // their edges: thin wisps
  float n = mix(soft, soft * 0.5 + wisp * 0.55, uWisp * 0.8);
  float dens = cover * smoothstep(0.36, 0.78, n);
  float heart = cover * smoothstep(0.58, 0.86, soft) * smoothstep(0.3, 0.9, cover);   // bright hearts deep inside
  // tendrils: the field drawn out along the warp's flow into long thin streamers
  vec3 fl = normalize(w + vec3(1e-3));
  float ten = dqRidged(q * 1.6 - fl * dot(q, fl) * 1.4, S + 13u, 5);
  float tend = pow(ten, 4.0) * uTendril * 0.06 * halo;
  // the colour: dusty at the edges, the mid tone through the body, the bright one in the hearts; drifting between them
  float hue = dqFbm(q * 0.6 + 3.3, S + 17u, 3);
  vec3 body = mix(uNeb0, uNeb2, smoothstep(0.4, 0.62, hue));
  vec3 col = mix(uNeb2 * 0.7, body, smoothstep(0.0, 0.5, dens));
  col = mix(col, uNeb1, smoothstep(0.45, 1.0, dens) * 0.7);
  vec3 neb = col * (dens * 0.2 + dens * dens * 0.12) * uBright;
  neb += mix(uNeb1, vec3(1.0), 0.25) * heart * heart * uBright * 0.22;
  neb += mix(body, uNeb1, 0.5) * tend * uBright * 0.5;
  // bright knots: young stars lighting their clouds from inside, here and there in the thickest parts
  vec3 kp = dg * 11.0 + 3.7; vec3 kcell = floor(kp);
  vec3 kr = dqHash3(ivec3(kcell), S + 71u);
  float kd = length(kp - kcell - (0.2 + 0.6 * kr));
  float knot = step(0.62, kr.x) * smoothstep(0.35, 0.8, dens) * (exp(-kd * kd * 90.0) * 1.4 + exp(-kd * 7.0) * 0.25);
  neb += mix(uNeb1, vec3(0.95, 0.97, 1.0), 0.6) * knot * uBright * 0.35;
  // a glow filling the space round them (the fog)
  neb += mix(uNeb0, uNeb1, 0.3) * halo * soft * uFog * 0.22;
  // lanes of dust: dark ridged threads across the clouds, eating their light, the bands' and the stars'
  float lane = dqRidged(q * 1.5 + w * 2.4, S + 41u, 5);
  float dust = smoothstep(0.6, 0.9, lane) * smoothstep(0.2, 0.7, cover) * 0.75;
  // the galaxy's band: a great ring of light round the sky, mottled with star clouds, a dark rift down its middle
  float b = dot(dg, uBandN);
  float core = exp(-pow(acos(clamp(dot(dg, uCoreDir), -1.0, 1.0)), 2.0) / 0.35);   // (toward the core it swells and brightens)
  float bw = (0.11 + 0.04 * dqNoise(dg * 3.0, S + 53u)) * (1.0 + core * 1.6);
  float band = exp(-b * b / (bw * bw)) * uBand * (1.0 + core * 1.4);
  float mott = dqFbm(dg * 9.0, S + 59u, 5);
  float rift = smoothstep(0.012, 0.07, abs(b + 0.035 * dqNoise(dg * 5.0, S + 61u))) ;
  vec3 bandLight = uBandCol * band * (0.12 + 1.6 * mott * mott * mott) * mix(0.2, 1.0, rift);
  float bandDust = band * (1.0 - rift) * 0.6;
  vec3 c = grad * (1.0 - dust * 0.55) + neb * (1.0 - dust * 0.8) + bandLight * (1.0 - dust * 0.7);
  float stars = clamp(1.0 - dust * 0.9 - bandDust * 0.5 + band * 1.2 * mott + dens * 0.25 + knot * 0.6, 0.05, 2.0);
  // a little noise so the long gradients don't band in 8 bits
  c += (dqHash1(ivec3(gl_FragCoord.xy, 7), S) - 0.5) / 255.0;
  fragColor = vec4(max(c, vec3(0.0)), stars * 0.5);
}
#endif
