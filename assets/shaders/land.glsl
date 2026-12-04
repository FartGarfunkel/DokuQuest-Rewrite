// land.glsl — a Smooth world's land surface (render/land_mesh.h): triangles with real normals, painted with the pack's
// pictures of each corner's ground block (render/land_materials.h): projected from three sides in world space, one block
// to a picture, the top picture on the flats and the block's underside (grass: its dirt) on slopes and cliffs, blended
// between the three blocks of the triangle; the climate's tint on grass; lit, shaded and fogged as the block faces round
// it are (chunk.glsl). GLSL 330 and ES 3.00.
#include "common.glsl"

#ifdef VERTEX
layout(location = 0) in vec3 aPos;      // section-relative
layout(location = 1) in vec4 aNrm;      // normal (xyz); w unused
layout(location = 2) in uvec3 aMat;     // the triangle's three corners' blocks
layout(location = 3) in uvec3 aTint;    // temperature, humidity, tint kind (of this corner's block)
layout(location = 4) in uint aLit;      // sun RGB then block RGB, 5 bits each
uniform sampler2DArray uTintLut;
uniform vec3 uOrigin;
uniform mat4 uViewProj;
uniform vec3 uWorldOrigin;
out vec3 vRel;
out vec3 vWorld;
out vec3 vN;
out vec3 vSun;
out vec3 vBlock;
out vec3 vGrass;                        // the climate's grass tint here
out vec3 vW;                            // the triangle's corner weights
flat out uvec3 vMat;
void main() {
  vec3 rel = uPlanetOn != 0 ? planetBend(uOrigin, aPos) : uOrigin + aPos;
  vRel = rel;
  vWorld = rel + uWorldOrigin;
  vN = aNrm.xyz;
  vSun = vec3(float((aLit >> 25u) & 31u), float((aLit >> 20u) & 31u), float((aLit >> 15u) & 31u));
  vBlock = vec3(float((aLit >> 10u) & 31u), float((aLit >> 5u) & 31u), float(aLit & 31u));
  vGrass = textureLod(uTintLut, vec3((vec2(aTint.xy) + 0.5) / 256.0, 0.0), 0.0).rgb;
  int corner = gl_VertexID % 3;   // (3 vertices to a triangle, in order)
  vW = vec3(corner == 0 ? 1.0 : 0.0, corner == 1 ? 1.0 : 0.0, corner == 2 ? 1.0 : 0.0);
  vMat = aMat;
  gl_Position = uViewProj * vec4(rel, 1.0);
}
#endif

#ifdef FRAGMENT
uniform vec3 uCamFrac;
uniform int uShadowPass;
// the sun's shadow map (render/world_fx.cpp), as the blocks beside the land take it (chunk.glsl sunShadow)
uniform highp sampler2DShadow uShadowMap;
uniform mat4 uShadowVP;
uniform float uShadowK, uShadowTexel, uShadowBias;
float landIgn(vec2 p) { return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715)))); }
float landSunShadow(vec3 rel, vec3 N) {
  float ndl = dot(N, uSunDir);
  if (ndl <= 0.0) return 0.0;
  vec4 sp = uShadowVP * vec4(rel + N * 0.05, 1.0);
  vec3 s = sp.xyz / sp.w * 0.5 + 0.5;
  if (s.x <= 0.0 || s.y <= 0.0 || s.x >= 1.0 || s.y >= 1.0 || s.z >= 1.0) return 1.0;
  float edge = smoothstep(0.0, 0.08, min(min(s.x, s.y), min(1.0 - s.x, 1.0 - s.y)));
  float bias = uShadowBias * (1.0 + 3.0 * (1.0 - ndl));
  float a = landIgn(gl_FragCoord.xy) * 6.2831853, sum = 0.0;
  for (int i = 0; i < 8; i++) {
    float th = float(i) * 2.39996323 + a;
    sum += texture(uShadowMap, vec3(s.xy + vec2(cos(th), sin(th)) * sqrt((float(i) + 0.5) / 8.0) * 1.6 * uShadowTexel, s.z - bias));
  }
  return mix(1.0, sum / 8.0 * smoothstep(0.0, 0.18, ndl), edge);
}
uniform highp usampler2D uLandMats;     // per block: top picture, underside picture, tint kind, flags
in vec3 vRel;
in vec3 vWorld;
in vec3 vN;
in vec3 vSun;
in vec3 vBlock;
in vec3 vGrass;
in vec3 vW;
flat in uvec3 vMat;
out vec4 fragColor;

// a picture with its frame blended away (flag 2: render/land_materials.cpp): toward its edges the same picture shifted half a
// block shows through (its middle there), so the darker frames never meet in lines across the land
vec4 landPic(vec2 uv, float layer, vec2 dx, vec2 dy, bool blend) {
  vec4 a = tileColorGrad(uv, layer, dx, dy);
  if (!blend) return a;
  vec4 b = tileColorGrad(fract(uv + 0.5), layer, dx, dy);
  float e = min(min(uv.x, 1.0 - uv.x), min(uv.y, 1.0 - uv.y));
  return mix(b, a, smoothstep(0.04, 0.2, e));
}
// one block's colour here: its pictures projected along x, y and z, mixed by how much the surface faces each way
vec3 landColour(uint id, vec3 bw, float steep, vec3 p, vec3 dpx, vec3 dpy) {
  uvec4 m = texelFetch(uLandMats, ivec2(int(id & 63u), int(id >> 6u)), 0);
  float top = float(m.x), side = float(m.y);
  bool blend = (m.w & 2u) != 0u;
  // (the pictures' v runs down: up the world is up the picture)
  vec4 cx = landPic(fract(vec2(p.z, -p.y)), side, vec2(dpx.z, -dpx.y), vec2(dpy.z, -dpy.y), blend);
  vec4 cz = landPic(fract(vec2(p.x, -p.y)), side, vec2(dpx.x, -dpx.y), vec2(dpy.x, -dpy.y), blend);
  vec2 tq = fract(p.xz), tdx = dpx.xz, tdy = dpy.xz;
  if ((m.w & 1u) != 0u) {   // a far world's ground (render/land_materials.cpp): each cell's picture turned its own quarter way
    int k = int(landIgn(floor(p.xz) + vec2(0.37, 0.71)) * 4.0);
    if (k == 1) { tq = vec2(1.0 - tq.y, tq.x); tdx = vec2(-tdx.y, tdx.x); tdy = vec2(-tdy.y, tdy.x); }
    else if (k == 2) { tq = 1.0 - tq; tdx = -tdx; tdy = -tdy; }
    else if (k == 3) { tq = vec2(tq.y, 1.0 - tq.x); tdx = vec2(tdx.y, -tdx.x); tdy = vec2(tdy.y, -tdy.x); }
  }
  vec4 cyT = landPic(tq, top, tdx, tdy, blend);
  vec4 cyS = landPic(tq, side, tdx, tdy, blend);
  vec4 cy = mix(cyS, cyT, steep);
  if (m.z == 1u) {   // grass: its tint-marked pixels (alpha 253) take the climate's colour, as on the block
    float w = clamp((1.0 - cyT.a) * 127.5, 0.0, 1.0);
    vec3 tint = vGrass * 1.3;
    if (uSeason.a > 0.0) tint = mix(tint, uSeason.rgb * (dot(tint, vec3(0.299, 0.587, 0.114)) * 1.6), uSeason.a);
    cy.rgb = mix(cy.rgb, cyT.rgb * mix(vec3(1.0), tint, w), steep);
  }
  return cx.rgb * bw.x + cy.rgb * bw.y + cz.rgb * bw.z;
}

void main() {
  if (uShadowPass != 0) { fragColor = vec4(1.0); return; }
  vec3 N = normalize(vN);
  // the projections' weights: sharpened, so a slope shows one picture over most of it
  vec3 bw = max(abs(N) - 0.35, 0.0); bw = bw * bw; bw /= max(bw.x + bw.y + bw.z, 1e-4);
  float steep = N.y > 0.0 ? smoothstep(0.62, 0.8, N.y) : 0.0;   // the top picture on the flats; underneath, the underside's
  vec3 p = vWorld;
  vec3 dpx = dFdx(p), dpy = dFdy(p);
  // the triangle's blocks, by how near each corner is (a sharpened blend: each block over most of its own corner)
  vec3 cw = vW * vW * vW; cw /= max(cw.x + cw.y + cw.z, 1e-4);
  vec3 col = vec3(0.0);
  if (vMat.x == vMat.y && vMat.y == vMat.z) col = landColour(vMat.x, bw, steep, p, dpx, dpy);
  else {
    col = landColour(vMat.x, bw, steep, p, dpx, dpy) * cw.x;
    if (vMat.y == vMat.x) col += landColour(vMat.x, bw, steep, p, dpx, dpy) * cw.y; else col += landColour(vMat.y, bw, steep, p, dpx, dpy) * cw.y;
    if (vMat.z == vMat.x) col += landColour(vMat.x, bw, steep, p, dpx, dpy) * cw.z; else col += landColour(vMat.z, bw, steep, p, dpx, dpy) * cw.z;
  }
  // the blocks' face shading (top 1, z sides 0.8, x sides 0.6, underneath 0.5), by how the surface faces
  vec3 n2 = N * N;
  float shade = n2.x * 0.6 + n2.z * 0.8 + n2.y * (N.y > 0.0 ? 1.0 : 0.5);
  vec3 sun31 = vSun;
  vec3 block31 = vBlock;
  roomLight(sun31, block31, vRel, N);   // (indoors: the lamps' pools, the window's light falling away: common.glsl)
  if (uShadowK > 0.0) sun31 *= 1.0 - uShadowK * (1.0 - landSunShadow(vRel, N));   // in the sun's shade (trees, houses, hills)
  // a carried light (a torch or lantern in hand, a glowing creature: render/dyn_light.cpp) lights the land as it does blocks
  // (only the blocks took it: a held torch left a Smooth world's caves dark)
  if (uDynN > 0) block31 = max(block31, dynBlock31(vRel + N * 0.25, N));
  vec3 c = col * shade * rgbCombine(sun31, block31);
  vec3 viewVec = vRel - uCamFrac;
  c = applyFog(c, length(viewVec), viewVec);
  fragColor = vec4(DQ_GRADE(c), 1.0);
}
#endif
