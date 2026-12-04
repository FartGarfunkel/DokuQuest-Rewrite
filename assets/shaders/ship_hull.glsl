// ship_hull.glsl — a ship's outside, the ship-parts kit's pieces (render/hull_layer.cpp, assets/ship_parts.h): flat faceted
// planes painted with the hull's pictures from the block pictures' arrays (a plate's laid a picture a cell, a fill's a
// picture a block, repeating); lit by the sun where it really is (in space: the star system's sun, from any side) over a
// fill from the sky, times the light in the cell each corner looks into (the cabin's lamps through a window, the open
// doorway); glowing planes unlit; the drive's plumes added to what's behind them.
#include "common.glsl"

uniform mat4 uViewProj;
uniform mat4 uModel;
uniform vec4 uAirHaze;      // the air between the eye and the hull (rgb its colour, a how much): seen from the ground hanging over the planet
uniform vec3 uCamFrac;      // the camera inside its block (fog distance)
uniform float uSunK;        // how much the sun lights (1 in space; by its height on a land)
uniform vec3 uSunCol;       // its colour (the system's light)
uniform float uPlume;       // > 0: drawing the drive's plumes, this bright (unlit, each corner's shade its burn there)
uniform float uPlumeLen;    // the plumes' length (1 the drive at full thrust): each corner from its root (aUV.x: the root's z) scaled
uniform float uGlass;       // > 0: drawing a module's windows (blended: a faint tint, more at a glancing look, a sheen band)
// landed on uneven ground (render/hull_layer.cpp): each leg reaches down (or up) to the land under it, the ramp's foot to
// the land under it. Legs: below the keel (uLeg.x) a point goes down toward the ground plane uLegPlane (y = a + b x + c z) as
// far through the leg as it is (0 at the keel, 1 at the foot, uLeg.y), times uLeg.z (0 off). Ramp: a point uRampA.xyz's
// hinge along the way uRampB.xyz (horizontal, unit) as far out as uRampA.w (its reach) is moved up or down by that share
// of uRampB.w (the foot's change)
uniform vec3 uLeg;
uniform vec3 uLegPlane;
uniform vec4 uRampA, uRampB;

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
  vec3 p = aPos;
  if (uLeg.z > 0.0 && p.y < uLeg.x) {
    float t = clamp((uLeg.x - p.y) / max(0.05, uLeg.x - uLeg.y), 0.0, 1.25);
    p.y += t * (uLegPlane.x + uLegPlane.y * p.x + uLegPlane.z * p.z - uLeg.y) * uLeg.z;
  }
  if (uRampA.w > 0.0) p.y += clamp(dot(p - uRampA.xyz, uRampB.xyz) / uRampA.w, 0.0, 1.0) * uRampB.w;
  if (uPlume > 0.0) p.z = aUV.x + (p.z - aUV.x) * uPlumeLen;   // (a plume as long as the thrust)
  vec4 w = uModel * vec4(p, 1.0);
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
  if (vCol.a > 0.75) { fragColor = vec4(DQ_GRADE(mix(applyFog(vCol.rgb, length(v), v), uAirHaze.rgb, uAirHaze.a)), 1.0); return; }
  // the plane's own normal (flat: the facets read), turned to the eye
  vec3 n = cross(dFdx(vRel), dFdy(vRel));
  n = dot(n, n) > 0.0 ? normalize(n) : vec3(0.0, 1.0, 0.0);
  if (dot(n, v) > 0.0) n = -n;
  vec3 c = vCol.a > 0.25 ? vCol.rgb : tile(vUV, vLayer).rgb;
  if (vCol.a > 0.01 && vCol.a < 0.05) {   // a painted plate: its coat over the picture's own shading (seams and rivets stay), its brightest edges worn back to the metal
    float l = dot(c, vec3(0.299, 0.587, 0.114));
    c = mix(vCol.rgb * clamp(l / 0.37, 0.0, 1.5), c, smoothstep(0.52, 0.72, l));
  }
  // the sun on the side facing it, a fill from the sky and the world below on every side (the shadow side never black),
  // held to the plates' own paint in full daylight (the owner's lit plates: gunmetal, never pale); a face inside a module's
  // room has the sun only as far as the sky reaches in (its windows). A room's own faces (vCol.a 0.1: its pictures) are lit
  // by the lamps (block light) as the props beside them are (a face's shade by its facing, as the world's blocks), so a lit
  // room reads warm through its doorway and windows; the hull's outside keeps the lamps' light under the fill (a corner
  // of it looking into the room's cells takes their light dimly)
  float sun = max(dot(n, normalize(uSunDir)), 0.0) * uSunK * clamp(vLight.x * 1.25, 0.0, 1.0);
  float fill = 0.29 + 0.06 * n.y;
  vec3 lit = lightingAt(vLight.x, vLight.y, false, vRel, n) * (vec3(fill) + uSunCol * (0.58 * sun));
  if (vCol.a > 0.05 && vCol.a < 0.2) {   // (a room's own face: its lamps light it as they light the props beside it)
    float face = n.y > 0.5 ? 1.0 : n.y < -0.5 ? 0.55 : 0.68 + 0.12 * abs(n.x);
    lit = max(lit, lightingAtBlock(vLight.y, vRel, n) * face);
  }
  if (uGlass > 0.0) {   // a pane: its tint lit like the hull, a glancing look and a sheen band brighter and less clear
    float glance = 1.0 - abs(dot(n, normalize(-v)));
    float s = fract((vUV.x + vUV.y * 0.6) * 0.22);
    float band = smoothstep(0.0, 0.03, s) * (1.0 - smoothstep(0.05, 0.09, s));
    vec3 g = vCol.rgb * (0.55 + 0.45 * lit) + vec3(0.10 + 0.22 * band);
    fragColor = vec4(DQ_GRADE(mix(applyFog(g, length(v), v), uAirHaze.rgb, uAirHaze.a)), clamp(0.10 + 0.32 * glance * glance + 0.16 * band, 0.0, 0.6));
    return;
  }
  c *= vShade * lit;
  fragColor = vec4(DQ_GRADE(mix(applyFog(c, length(v), v), uAirHaze.rgb, uAirHaze.a)), 1.0);
}
#endif
