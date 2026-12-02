// ship_bolts.glsl — the ship fight's bolts and the raiders' drive glows (render/ship_combat_layer.cpp): plain quads,
// camera-relative positions, each vertex its own colour and alpha, added onto what's behind. No fog: out in space they
// burn bright however far off they are.
#include "common.glsl"
uniform mat4 uViewProj;
#ifdef VERTEX
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec4 aCol;
out vec4 vCol;
void main() {
  vCol = aCol;
  gl_Position = uViewProj * vec4(aPos, 1.0);
}
#endif
#ifdef FRAGMENT
in vec4 vCol;
out vec4 fragColor;
void main() {
  if (vCol.a < 0.004) discard;
  fragColor = vec4(vCol.rgb, vCol.a);
}
#endif
