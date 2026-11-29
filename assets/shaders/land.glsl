// land.glsl — a Smooth world's land surface (render/land_mesh.h): triangles with real normals, lit and fogged as the
// block faces round it are (chunk.glsl). Each triangle carries its three corners' blocks; this first version shades
// them plainly (the pack's pictures come next).
#include "common.glsl"

#ifdef VERTEX
layout(location = 0) in vec3 aPos;      // section-relative
layout(location = 1) in vec4 aNrm;      // normal (xyz), corner / 127 (w)
layout(location = 2) in uvec3 aMat;     // the triangle's three corners' blocks
layout(location = 3) in uvec3 aTint;    // temperature, humidity, tint kind
layout(location = 4) in uint aLit;      // sun RGB then block RGB, 5 bits each
uniform sampler2DArray uClimate;
uniform sampler2DArray uTintLut;
uniform vec3 uOrigin;
uniform mat4 uViewProj;
uniform vec3 uWorldOrigin;
out vec3 vRel;
out vec3 vWorld;
out vec3 vN;
out vec3 vSun;
out vec3 vBlock;
out vec3 vTint;
void main() {
  vec3 rel = uOrigin + aPos;
  vRel = rel;
  vWorld = rel + uWorldOrigin;
  vN = aNrm.xyz;
  vSun = vec3(float((aLit >> 25u) & 31u), float((aLit >> 20u) & 31u), float((aLit >> 15u) & 31u));
  vBlock = vec3(float((aLit >> 10u) & 31u), float((aLit >> 5u) & 31u), float(aLit & 31u));
  vec3 tint = vec3(1.0);
  if (aTint.z > 0u && aTint.z < 3u) tint = textureLod(uTintLut, vec3((vec2(aTint.xy) + 0.5) / 256.0, float(aTint.z - 1u)), 0.0).rgb;
  vTint = tint;
  gl_Position = uViewProj * vec4(rel, 1.0);
}
#endif

#ifdef FRAGMENT
uniform vec3 uCamFrac;
uniform int uShadowPass;
in vec3 vRel;
in vec3 vWorld;
in vec3 vN;
in vec3 vSun;
in vec3 vBlock;
in vec3 vTint;
out vec4 fragColor;
void main() {
  if (uShadowPass != 0) { fragColor = vec4(1.0); return; }
  vec3 N = normalize(vN);
  vec3 base = mix(vec3(0.46, 0.43, 0.40), vTint * 0.75, smoothstep(0.55, 0.8, N.y));   // grass on the flats, rock on the steeps
  float shade = 0.62 + 0.38 * max(dot(N, normalize(vec3(0.35, 1.0, 0.2))), 0.0);
  vec3 c = base * shade * rgbCombine(vSun, vBlock);
  vec3 viewVec = vRel - uCamFrac;
  c = applyFog(c, length(viewVec), viewVec);
  fragColor = vec4(DQ_GRADE(c), 1.0);
}
#endif
