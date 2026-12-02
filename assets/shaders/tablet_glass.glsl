// tablet_glass.glsl — the menu tablet's screen (render/tablet_glass.h): blue glass you see the world through, softly
// blurred and tinted (a copy of the frame drawn so far, read behind each point of the glass), a faint scan line and a
// sheen, its edge lit, and the menus drawn on it over that. Without the copy (the others' tablets: their pictures come
// over the network) it shows the glass's own blue under the menus.
#include "common.glsl"

uniform mat4 uViewProj;
uniform mat4 uModel;
uniform vec4 uUV;          // the menus' part of their picture (u0, v0, u1, v1)
uniform sampler2D uMenu;   // the menus drawn on the glass (straight alpha)
uniform sampler2D uScene;  // the world behind (the frame so far, the window's size)
uniform vec4 uView;        // the viewport: x, y, width, height (window pixels)
uniform float uHasMenu;
uniform float uHasScene;
uniform float uLightK;     // how lit the place is (day 1 .. a dark night 0.25): the glass's own glow stays

#ifdef VERTEX
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec2 aUV;
out vec2 vUV;
out vec2 vQ;
void main() {
  vUV = mix(uUV.xy, uUV.zw, aUV);
  vQ = aUV;
  gl_Position = uViewProj * (uModel * vec4(aPos, 1.0));
}
#endif

#ifdef FRAGMENT
in vec2 vUV;
in vec2 vQ;
out vec4 fragColor;
void main() {
  vec3 world = vec3(0.05, 0.14, 0.24) * uLightK;
  if (uHasScene > 0.5) {   // a soft blur of the world behind: 25 taps, nearer ones counted more
    vec2 suv = (gl_FragCoord.xy - uView.xy) / uView.zw;
    vec2 px = 1.0 / uView.zw;
    vec3 acc = vec3(0.0); float ws = 0.0;
    for (int i = -2; i <= 2; i++) for (int j = -2; j <= 2; j++) {
      float w = 1.0 / (1.0 + float(i * i + j * j));
      acc += texture(uScene, suv + vec2(float(i), float(j)) * px * 2.2).rgb * w;
      ws += w;
    }
    world = acc / ws;
  }
  // the glass: a deep, luminous blue, the world through it darker and drawn into the blue (it lights in the dark)
  float lum = dot(world, vec3(0.299, 0.587, 0.114));
  vec3 seen = mix(vec3(lum), world, 0.45) * vec3(0.36, 0.64, 1.0);
  vec3 col = seen * 0.66 + vec3(0.025, 0.15, 0.36) * (0.62 + 0.38 * uLightK);
  // a faint scan line drifting down, a brighter band now and then, the sheen from the top left
  float scan = 0.5 + 0.5 * sin(vQ.y * 260.0 - uTime * 4.0);
  col += vec3(0.010, 0.032, 0.060) * scan;
  float band = smoothstep(0.08, 0.0, abs(fract(vQ.y * 0.5 - uTime * 0.07) - 0.5) - 0.42);
  col += vec3(0.02, 0.06, 0.10) * band * 0.6;
  float sheen = smoothstep(0.62, 0.0, vQ.x * 0.65 + vQ.y * 0.75);   // (vQ.y 0 at the top)
  col += vec3(0.08, 0.14, 0.20) * sheen * 0.5;
  // the edge: a bright cyan line right at it, a glow coming in from it
  vec2 e = min(vQ, 1.0 - vQ);
  float d = min(e.x, e.y * 1.6);
  col += vec3(0.55, 0.95, 1.0) * smoothstep(0.010, 0.0, d) * 0.9;
  col += vec3(0.10, 0.55, 1.0) * smoothstep(0.075, 0.0, d) * 0.55;
  if (uHasMenu > 0.5) {
    vec4 m = texture(uMenu, vUV);
    col = col * (1.0 - clamp(m.a, 0.0, 1.0)) + m.rgb;   // (the menus drawn over black: their colours already carry their alpha)
  }
  fragColor = vec4(col, 1.0);
}
#endif
