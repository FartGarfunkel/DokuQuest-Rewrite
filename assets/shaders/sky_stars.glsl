// sky_stars.glsl — the galaxy's stars round you, each a real star you can jump to (render/sky_bodies.cpp, gen/galaxy.h): a
// soft round point where the galaxy has it, in its class's colour, brighter and bigger the nearer it is, a faint glow round
// the brightest. Drawn at the sky's depth (only where the land left it empty), added like light.
#ifdef VERTEX
layout(location = 0) in vec3 aDir;      // the way to it, in the system's frame
layout(location = 1) in vec2 aCorner;   // its quad's corner, -1..1
layout(location = 2) in vec4 aLook;     // rgb its colour (brightness in), a its size in pixels
uniform mat4 uViewProj;                 // the camera's turn only
uniform mat3 uToSky;                    // the system's frame -> this sky
uniform vec2 uPx;                       // the screen's pixel in clip units (2 / size)
uniform vec4 uBelow;                    // in orbit: the world under the ship (its way, how far in its radii; w 0 none)
out vec2 vCorner;
out vec3 vCol;
void main() {
  vec3 d = normalize(uToSky * aDir);
  if (uBelow.w > 0.5) {   // behind the world under the ship: none (it's solid, nothing shows through it)
    vec3 C = uBelow.xyz * uBelow.w;
    float bq = dot(d, C), disc = bq * bq - (dot(C, C) - 1.0);
    if (disc > 0.0 && bq > 0.0) { gl_Position = vec4(2.0, 2.0, 2.0, 1.0); vCorner = vec2(9.0); vCol = vec3(0.0); return; }
  }
  vec4 c = uViewProj * vec4(d * 100.0, 1.0);
  c.xy += aCorner * aLook.a * uPx * c.w;
  gl_Position = vec4(c.xy, c.w * 0.99995, c.w);
  vCorner = aCorner; vCol = aLook.rgb;
}
#endif
#ifdef FRAGMENT
in vec2 vCorner;
in vec3 vCol;
out vec4 fragColor;
uniform float uK;                       // how much of the sky's stars show here (space 1; a land's night)
void main() {
  float r = length(vCorner);
  float k = exp(-r * r * 9.0) + exp(-r * 3.2) * 0.12;
  fragColor = vec4(vCol * k * uK, 0.0);
}
#endif
