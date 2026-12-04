// station_hull.glsl — a station's outside and the ships at it (render/station_layer.cpp, assets/station_hull.h): the hulls'
// faceted planes painted with their pictures (ship_hull.glsl's way), lit by the system's sun over a fill, glowing planes
// unlit. In its own realm it stands at full size among the rooms (uFar 0). Seen from elsewhere in its system it's in the sky:
// drawn small at its real size from here, its depth written into a thin band just short of the empty sky's (past any land
// drawn), so it sits behind everything else and is drawn only where nothing is, yet its own parts still hide each other.
#include "common.glsl"

uniform mat4 uViewProj;
uniform mat4 uModel;
uniform vec3 uCamFrac;      // the camera inside its block (fog distance)
uniform float uSunK;        // how much the sun lights
uniform vec3 uSunCol;       // its colour (the system's light)
uniform float uFar;         // 1: in the sky (no fog; the depth band)
uniform vec2 uFarRange;     // in the sky: the nearest and farthest it reaches from the eye (in what uModel makes of it)
uniform float uLit;         // in the sky: its fill light (the light where it hangs)
uniform vec4 uAirHaze;      // seen from a round world's ground: its air's colour over it (a: how much)
uniform float uFog;         // 0: no fog (out in space round its own rooms)

#ifdef VERTEX
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec2 aUV;
layout(location = 2) in float aLayer;
layout(location = 3) in float aShade;
layout(location = 4) in vec4 aCol;     // a = 1: a glow (unlit, this colour); 0.5: a plain lit colour (no picture); 0: painted
layout(location = 5) in vec2 aLight;   // sky, block light where the corner looks (0..1)
out vec3 vRel;
out vec2 vUV;
flat out float vLayer;
out float vShade;
flat out vec4 vCol;
out vec2 vLight;
out float vT;
void main() {
  vec4 w = uModel * vec4(aPos, 1.0);
  vRel = w.xyz;
  vUV = aUV; vLayer = aLayer; vShade = aShade; vCol = aCol; vLight = aLight;
  vT = clamp((length(w.xyz) - uFarRange.x) / max(1e-4, uFarRange.y - uFarRange.x), 0.0, 1.0);
  gl_Position = uViewProj * w;
}
#endif

#ifdef FRAGMENT
in vec3 vRel;
in vec2 vUV;
flat in float vLayer;
in float vShade;
flat in vec4 vCol;
in vec2 vLight;
in float vT;
out vec4 fragColor;

vec4 tile(vec2 uv, float layer) {
  return layer < uPageSize ? texture(uTiles, vec3(uv, layer)) : layer < 2.0 * uPageSize ? texture(uTiles2, vec3(uv, layer - uPageSize))
                           : texture(uTiles3, vec3(uv, layer - 2.0 * uPageSize));
}

void main() {
  // (in the sky: a depth between 0.99999 and 0.9999985, by how far along its own depth: past every land, short of the sky)
  gl_FragDepth = uFar > 0.5 ? 0.99999 + 0.0000085 * vT : gl_FragCoord.z;
  vec3 v = vRel - uCamFrac;
  if (vCol.a > 0.75) { fragColor = vec4(uFar > 0.5 || uFog < 0.5 ? DQ_GRADE(mix(vCol.rgb, uAirHaze.rgb, uAirHaze.a)) : DQ_GRADE(applyFog(vCol.rgb, length(v), v)), 1.0); return; }
  vec3 n = cross(dFdx(vRel), dFdy(vRel));
  n = dot(n, n) > 0.0 ? normalize(n) : vec3(0.0, 1.0, 0.0);
  if (dot(n, v) > 0.0) n = -n;
  vec3 c = vCol.a > 0.25 ? vCol.rgb : tile(vUV, vLayer).rgb;
  if (vCol.a > 0.01 && vCol.a < 0.05) {   // a painted plate: its coat over the picture's own shading (seams and rivets stay), its brightest edges worn back to the metal
    float l = dot(c, vec3(0.299, 0.587, 0.114));
    c = mix(vCol.rgb * clamp(l / 0.37, 0.0, 1.5), c, smoothstep(0.52, 0.72, l));
  }
  float sun = max(dot(n, normalize(uSunDir)), 0.0) * uSunK;
  float fill = 0.36 + 0.06 * n.y + 0.12 * max(-n.y, 0.0);   // (and the light off the world below)
  vec3 lit;
  if (uFar > 0.5) lit = vec3(fill * uLit) + uSunCol * (0.85 * sun);
  else lit = lightingAt(vLight.x, vLight.y, false, vRel, n) * (vec3(fill) + uSunCol * (0.78 * sun));
  c *= vShade * lit;
  fragColor = vec4(uFar > 0.5 || uFog < 0.5 ? DQ_GRADE(mix(c, uAirHaze.rgb, uAirHaze.a)) : DQ_GRADE(applyFog(c, length(v), v)), 1.0);
}
#endif
