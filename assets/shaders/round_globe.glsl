// round_globe.glsl — a round planet seen from space (render/round_globe_layer.cpp): its ground's own colours, lit by the sun
#ifdef VERTEX
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec4 aCol;
uniform mat4 uViewProj, uModel;
uniform vec3 uSun;
uniform vec3 uCentre;
out vec3 vCol;
out float vLight;
void main() {
  vec4 w = uModel * vec4(aPos, 1.0);
  vec3 n = normalize(w.xyz - uCentre);
  float l = dot(n, normalize(uSun));
  vLight = clamp(l * 1.1 + 0.08, 0.04, 1.0);
  vCol = aCol.rgb;
  gl_Position = uViewProj * vec4(w.xyz, 1.0);
}
#endif
#ifdef FRAGMENT
in vec3 vCol;
in float vLight;
out vec4 fragColor;
void main() { fragColor = vec4(vCol * vLight, 1.0); }
#endif
