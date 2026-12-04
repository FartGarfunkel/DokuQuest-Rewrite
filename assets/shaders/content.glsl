// content.glsl — flat pictures and lines in the world: the map held in your hands or hung in a frame, the
// instruments' live dials, the fishing line and the grappling hook's rope. Positions in model units; uModel maps
// them to render space (camera-relative) like voxel.glsl. A picture's alpha cuts it out.
#include "common.glsl"

uniform mat4 uViewProj;
uniform mat4 uModel;
uniform vec3 uCamFrac;
uniform vec2 uLight;         // sky, block light 0..1
uniform vec4 uColor;         // multiplies the picture (or is the colour, without one)
uniform vec4 uUV;            // u0, v0, u1, v1 of the picture
uniform float uUseTex;
uniform float uLit;          // 1 = lit like the world, 0 = as painted
uniform vec3 uCutTint;       // not white: alpha-253 texels take this colour, the same mark the chunk shader uses for leaves
uniform float uWorldLight;   // 1: standing in the world (render space): lit as the world lights things there (render/content_draw.h)
uniform float uFaceShade;    // 1: a block's part (a chest's lid): shaded by the way it faces, as the block's own faces are
uniform sampler2D uTex;

#ifdef VERTEX
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec2 aUV;
out vec2 vUV;
out vec3 vRel;
void main() {
  vec4 w = uModel * vec4(aPos, 1.0);
  vRel = w.xyz;
  vUV = mix(uUV.xy, uUV.zw, aUV);
  gl_Position = uViewProj * w;
}
#endif

#ifdef FRAGMENT
in vec2 vUV;
in vec3 vRel;
out vec4 fragColor;
void main() {
  // the side of it you see (both sides are drawn), worked out before anything is cut away
  vec3 n = cross(dFdx(vRel), dFdy(vRel));
  n = dot(n, n) > 1e-14 ? normalize(n) : vec3(0.0, 1.0, 0.0);
  if (dot(n, vRel - uCamFrac) > 0.0) n = -n;
  vec4 c = uColor;
  if (uUseTex > 0.5) {
    vec4 tex = texture(uTex, vUV);
    if (uCutTint.r + uCutTint.g + uCutTint.b < 2.99) {
      float w = clamp((1.0 - tex.a) * 127.5, 0.0, 1.0);
      tex.rgb *= mix(vec3(1.0), uCutTint * 1.3, w);
    }
    c *= tex;
  }
  if (c.a < 0.35) discard;
  if (uLit > 0.5) {
    // in the world, the light there as the blocks round it take it: the rooms' lamps, the coloured light, a torch or a lantern
    // carried near it (the block's light alone left an open chest's lid black by a torch in hand, its body lit by it)
    float shade = uFaceShade > 0.5 ? n.x * n.x * 0.8 + n.z * n.z * 0.65 + n.y * n.y * (n.y > 0.0 ? 1.0 : 0.5) : 1.0;
    c.rgb *= (uWorldLight > 0.5 ? lightingAt(uLight.x, uLight.y, false, vRel, n) : lighting(uLight.x, uLight.y, false)) * shade;
  }
  vec3 v = vRel - uCamFrac;
  fragColor = vec4(DQ_GRADE(applyFog(c.rgb, length(v), v)), 1.0);
}
#endif
