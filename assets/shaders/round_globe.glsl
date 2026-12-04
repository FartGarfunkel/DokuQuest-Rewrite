// round_globe.glsl — a round planet seen from high up or from space (render/round_globe_layer.cpp): its ground's own
// colours lit by the sun, with a soft day/night line; its air (uShell 1) a glowing shell, brightest at the rim
#ifdef VERTEX
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec4 aCol;
uniform mat4 uViewProj, uModel;
uniform vec3 uSun;
uniform vec3 uCentre;
out vec3 vCol;
out vec3 vN;
out vec3 vW;
uniform float uShell;
uniform float uRad;
void main() {
  // (its air: a true sphere, not the land's bumps blown up; it shimmered where the peaks poked through)
  vec3 ap = uShell > 0.5 ? normalize(aPos) * uRad : aPos;
  vec4 w = uModel * vec4(ap, 1.0);
  vN = normalize(w.xyz - uCentre);
  vW = w.xyz;
  vCol = aCol.rgb;
  gl_Position = uViewProj * vec4(w.xyz, 1.0);
  // (behind every piece of the land, in front of the sky; near to far within that, so its own hills hide each other
  // steadily instead of flickering at one shared depth)
  gl_Position.z = gl_Position.w * (0.99990 + 0.0000999 * clamp(length(w.xyz) / 1600.0, 0.0, 1.0));
}
#endif
#ifdef FRAGMENT
in vec3 vCol;
in vec3 vN;
in vec3 vW;
uniform vec3 uSun;
uniform float uShell;
out vec4 fragColor;
void main() {
  vec3 n = normalize(vN), v = normalize(-vW), sd = normalize(uSun);
  float l = dot(n, sd);
  if (uShell < 0.5) {
    // (lit as the land itself is near by: the day's skylight over all of the day side, the sun's slant a little on top,
    // so the drawn land and the globe round it are one brightness)
    float day = smoothstep(-0.15, 0.15, l);
    float lit = 0.06 + day * (0.72 + 0.28 * clamp(l, 0.0, 1.0));
    // (a little haze over the ground toward the limb: the air seen slant)
    float slant = pow(1.0 - clamp(dot(n, v), 0.0, 1.0), 3.0);
    vec3 c = vCol * lit + vec3(0.35, 0.55, 0.95) * slant * 0.35 * day;
    fragColor = vec4(c, 1.0);
  } else {
    float rim = pow(1.0 - abs(dot(n, v)), 2.6);
    float day = smoothstep(-0.25, 0.3, l);
    vec3 air = mix(vec3(0.95, 0.5, 0.25), vec3(0.35, 0.6, 1.0), smoothstep(-0.05, 0.35, l));   // (dusk-red at the edge of night)
    fragColor = vec4(air, rim * day * 0.9);
  }
}
#endif
