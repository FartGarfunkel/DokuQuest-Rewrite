// ship_hull.glsl — a ship's outside, the ship-parts kit's pieces (render/hull_layer.cpp, assets/ship_parts.h): flat faceted
// planes painted with the hull's pictures from the block pictures' arrays (a plate's laid a picture a cell, a fill's a
// picture a block, repeating); lit by the sun where it really is (in space: the star system's sun, from any side) over a
// fill from the sky, times the light in the cell each corner looks into (the cabin's lamps through a window, the open
// doorway); glowing planes unlit; the drive's plumes added to what's behind them.
#include "common.glsl"

uniform mat4 uViewProj;
uniform mat4 uModel;
uniform vec3 uCamFrac;      // the camera inside its block (fog distance)
uniform float uSunK;        // how much the sun lights (1 in space; by its height on a land)
uniform vec3 uSunCol;       // its colour (the system's light)
uniform float uPlume;       // > 0: drawing the drive's plumes, this bright (unlit, each corner's shade its burn there)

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
void main() {
  vec4 w = uModel * vec4(aPos, 1.0);
  vRel = w.xyz;
  vUV = aUV; vLayer = aLayer; vShade = aShade; vCol = aCol; vLight = aLight;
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
out vec4 fragColor;

vec4 tile(vec2 uv, float layer) {
  return layer < uPageSize ? texture(uTiles, vec3(uv, layer)) : layer < 2.0 * uPageSize ? texture(uTiles2, vec3(uv, layer - uPageSize))
                           : texture(uTiles3, vec3(uv, layer - 2.0 * uPageSize));
}

void main() {
  vec3 v = vRel - uCamFrac;
  if (uPlume > 0.0) { fragColor = vec4(DQ_GRADE(vCol.rgb * vShade * uPlume), 1.0); return; }   // (a plume: added to what's behind)
  if (vCol.a > 0.75) { fragColor = vec4(DQ_GRADE(applyFog(vCol.rgb, length(v), v)), 1.0); return; }
  // the plane's own normal (flat: the facets read), turned to the eye
  vec3 n = cross(dFdx(vRel), dFdy(vRel));
  n = dot(n, n) > 0.0 ? normalize(n) : vec3(0.0, 1.0, 0.0);
  if (dot(n, v) > 0.0) n = -n;
  vec3 c = vCol.a > 0.25 ? vCol.rgb : tile(vUV, vLayer).rgb;
  // the sun on the side facing it, a fill from the sky and the world below on every side (the shadow side never black)
  float sun = max(dot(n, normalize(uSunDir)), 0.0) * uSunK;
  float fill = 0.34 + 0.08 * n.y;
  vec3 lit = lightingAt(vLight.x, vLight.y, false, vRel, n) * (vec3(fill) + uSunCol * (0.78 * sun));
  c *= vShade * lit;
  fragColor = vec4(DQ_GRADE(applyFog(c, length(v), v)), 1.0);
}
#endif
