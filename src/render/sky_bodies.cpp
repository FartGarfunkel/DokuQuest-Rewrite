// render/sky_bodies.cpp — the Sky Kit's body layer: every planet and moon of the current star system (sim/system_model.h)
// drawn where it really is and at its real size from here, as a faceted globe (16 rows of 24 facets, one draw) painted
// with its own pixel picture: seas and land, craters, bands, dunes, ice. Its air's rim, its rings (with the two shadows)
// and, seen from a land with air, the air in front of it are assets/shaders/sky_body.glsl's. The pictures are painted
// once per look (512 x 256, nearest: the pixels show on the facets; painted on a thread of its own) and shared with the sky's world under the ship
// (render/sky.cpp). Drawn behind everything else at the far depth, far bodies first.
#include "render/sky.h"
#include "render/sky_bodies.h"
#include "client/session.h"
#include "sim/system_model.h"
#include <chrono>
#include <future>
#include <map>

namespace dq {

namespace {

constexpr int PW = 512, PH = 256, ROWS = 16, SEGS = 24, RING_SEGS = 64;
constexpr float SKY_D = 100.f;   // the sky's units: every body's centre this far out, its radius to match its size

// ---- painting a body's picture ----
inline u32 hsh(int x, int y, int z, u32 s) {
  u32 h = s ^ (u32)x * 0x8da6b343u ^ (u32)y * 0xd8163841u ^ (u32)z * 0xcb1ab31fu;
  h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15; return h;
}
inline float h01(int x, int y, int z, u32 s) { return (hsh(x, y, z, s) & 0xffffff) / (float)0x1000000; }
float vnoise(vec3 p, u32 s) {
  const vec3 i = glm::floor(p), f = p - i, u = f * f * (3.f - 2.f * f);
  const int x = (int)i.x, y = (int)i.y, z = (int)i.z;
  auto c = [&](int a, int b, int d) { return h01(x + a, y + b, z + d, s); };
  const float x00 = glm::mix(c(0, 0, 0), c(1, 0, 0), u.x), x10 = glm::mix(c(0, 1, 0), c(1, 1, 0), u.x);
  const float x01 = glm::mix(c(0, 0, 1), c(1, 0, 1), u.x), x11 = glm::mix(c(0, 1, 1), c(1, 1, 1), u.x);
  return glm::mix(glm::mix(x00, x10, u.y), glm::mix(x01, x11, u.y), u.z);
}
float fbm(vec3 p, u32 s, int oct = 5) {
  float sum = 0, a = 0.5f, n = 0;
  for (int k = 0; k < oct; k++) { sum += vnoise(p, s + k * 7919) * a; n += a; p = p * 2.03f + vec3(1.7f, 9.2f, 3.1f); a *= 0.5f; }
  return sum / n;
}
vec3 rampAt(const std::vector<vec3>& R, float t) {
  if (R.empty()) return vec3(t);
  t = std::clamp(t, 0.f, 1.f) * (R.size() - 1);
  const int i = std::min((int)t, (int)R.size() - 2);
  return R.size() == 1 ? R[0] : glm::mix(R[i], R[i + 1], t - i);
}

std::vector<u8> paint(const BodyLook& L) {
  std::vector<u8> px((size_t)PW * PH * 4);
  const u32 s = L.seed;
  // craters: a few dozen round pits (a direction and a size each)
  std::vector<vec4> pits;
  if (L.type == "cratered" || L.type == "volcanic" || L.type == "desert") {
    const int n = L.type == "cratered" ? 46 : 14;
    for (int k = 0; k < n; k++) {
      const float z = h01(k, 1, 0, s) * 2 - 1, a = h01(k, 2, 0, s) * 6.2831853f, r = std::sqrt(1 - z * z);
      pits.push_back(vec4(r * std::cos(a), z, r * std::sin(a), 0.03f + 0.11f * std::pow(h01(k, 3, 0, s), 2.f)));
    }
  }
  for (int y = 0; y < PH; y++) for (int x = 0; x < PW; x++) {
    const float lat = (0.5f - (y + 0.5f) / PH) * 3.14159265f, lon = (x + 0.5f) / PW * 6.2831853f;
    const vec3 p(std::cos(lat) * std::cos(lon), std::sin(lat), std::cos(lat) * std::sin(lon));
    const float al = std::fabs(p.y);
    vec3 c(0.5f);
    if (L.type == "terran") {
      const float land = fbm(p * 2.3f + 3.f, s), hi = fbm(p * 6.f + 11.f, s + 1);
      const float coast = std::clamp((land - 0.47f) / 0.05f, 0.f, 1.f);
      const vec3 sea = glm::mix(L.col[0], L.col[3], coast);
      const vec3 ground = glm::mix(L.col[1], L.col[2], std::clamp((hi - 0.45f) / 0.2f, 0.f, 1.f));
      c = land > 0.52f ? ground : sea;
      if (al + (fbm(p * 5.f, s + 2) - 0.5f) * 0.12f > 1 - L.caps) c = vec3(0.9f, 0.93f, 0.97f);
      if (L.clouds > 0) { const float cl = fbm(p * vec3(4.5f, 8.f, 4.5f) + 21.f, s + 3); if (cl > 0.64f - 0.1f * L.clouds) c = glm::mix(c, vec3(0.96f), 0.8f); }   // (streaks of cloud, not whole continents of it)
    } else if (L.type == "cratered" || L.type == "volcanic" || L.type == "desert" || L.type == "ice" || L.type == "spore") {
      const float m = fbm(p * 2.6f + 7.f, s), d = fbm(p * 8.f + 2.f, s + 5);
      c = glm::mix(L.col[1], L.col[0], std::clamp((m - 0.38f) / 0.18f, 0.f, 1.f));
      c = glm::mix(c, L.col[2], std::clamp((d - 0.58f) / 0.12f, 0.f, 1.f) * (L.type == "desert" ? 0.6f : 0.8f));
      if (L.type == "volcanic") { const float hot = fbm(p * 14.f + 4.f, s + 6); if (hot > 0.7f) c = glm::mix(c, L.col[3], std::clamp((hot - 0.7f) / 0.06f, 0.f, 1.f)); }
      if (L.type == "ice") { const float cr = std::fabs(fbm(p * 5.f + 9.f, s + 7) - 0.5f); if (cr < 0.025f) c = L.col[3]; }
      if (L.type == "spore") { const float pt = fbm(p * 4.f + 13.f, s + 8); if (pt > 0.63f) c = glm::mix(c, L.col[3], 0.8f); }
      for (const vec4& q : pits) {   // a pit: its floor darker, its rim bright
        const float dd = glm::length(p - vec3(q)) / q.w;
        if (dd < 1.f) c = glm::mix(c, L.type == "volcanic" ? L.col[1] : L.col[3], 0.45f * (1 - dd * dd));
        else if (dd < 1.25f) c = glm::mix(c, L.col[2], 0.35f);
      }
      if (L.caps > 0 && al + (fbm(p * 5.f, s + 2) - 0.5f) * 0.1f > 1 - L.caps) c = vec3(0.92f, 0.92f, 0.94f);
      if (L.clouds > 0) { const float cl = fbm(p * vec3(2.f, 5.f, 2.f) + 21.f, s + 3); if (cl > 0.66f - 0.1f * L.clouds) c = glm::mix(c, vec3(0.95f), 0.6f); }
    } else if (L.type == "clouded") {   // wrapped in cloud: soft bands stirred by the wind
      const float w = fbm(p * 3.f + 5.f, s), b = std::sin(p.y * 9.f + (w - 0.5f) * 5.f) * 0.5f + 0.5f;
      c = glm::mix(L.col[0], L.col[2], b);
      c = glm::mix(c, L.col[1], std::clamp((fbm(p * vec3(3.f, 9.f, 3.f) + 1.f, s + 1) - 0.58f) / 0.1f, 0.f, 1.f) * 0.6f);
    } else if (L.type == "gas") {   // bands by latitude, their edges stirred, a storm spot
      const float w = fbm(p * vec3(2.f, 0.6f, 2.f) * 2.f + 3.f, s);
      float b = 0.5f + 0.32f * std::sin(p.y * 17.f + (w - 0.5f) * 4.f) + 0.18f * std::sin(p.y * 41.f + 1.3f + (w - 0.5f) * 6.f);
      b = 0.5f + (b - 0.5f) * L.bandContrast;
      c = rampAt(L.ramp, 0.45f + 0.55f * b);
      c = glm::mix(c, L.col[2], std::clamp((al - 0.8f) / 0.2f, 0.f, 1.f) * 0.3f);
      const vec3 sp = glm::normalize(vec3(0.6f, -0.32f, 0.74f));
      const float sd = glm::length((p - sp) * vec3(0.6f, 1.6f, 0.6f));
      if (sd < 0.11f) c = glm::mix(c, L.col[3], 0.75f * (1 - sd / 0.11f) + 0.2f);
    }
    u8* o = &px[((size_t)y * PW + x) * 4];
    o[0] = (u8)std::clamp(c.x * 255.f, 0.f, 255.f); o[1] = (u8)std::clamp(c.y * 255.f, 0.f, 255.f); o[2] = (u8)std::clamp(c.z * 255.f, 0.f, 255.f); o[3] = 255;
  }
  return px;
}

std::map<std::pair<const BodyLook*, u32>, GLuint> g_tex;
std::map<std::pair<const BodyLook*, u32>, std::future<std::vector<u8>>> g_jobs;   // (pictures being painted)

// the faceted globe (y its axis): position and the facet's normal per corner
void buildGlobe(std::vector<float>& v) {
  auto P = [](int r, int s) {
    const float la = 3.14159265f * (0.5f - (float)r / ROWS), lo = 6.2831853f * s / SEGS;
    return vec3(std::cos(la) * std::cos(lo), std::sin(la), std::cos(la) * std::sin(lo));
  };
  auto tri = [&](vec3 a, vec3 b, vec3 c) {
    vec3 n = glm::normalize(glm::cross(b - a, c - a));
    if (glm::dot(n, a + b + c) < 0) { std::swap(b, c); n = -n; }   // (outward, counter-clockwise from outside)
    for (const vec3& q : {a, b, c}) { v.insert(v.end(), {q.x, q.y, q.z, n.x, n.y, n.z}); }
  };
  for (int r = 0; r < ROWS; r++) for (int s = 0; s < SEGS; s++) {
    const vec3 a = P(r, s), b = P(r, s + 1), c = P(r + 1, s), d = P(r + 1, s + 1);
    if (r > 0) tri(a, b, d);
    if (r < ROWS - 1) tri(a, d, c);
  }
}
void buildRing(std::vector<float>& v) {
  for (int s = 0; s < RING_SEGS; s++) {
    const float a0 = 6.2831853f * s / RING_SEGS, a1 = 6.2831853f * (s + 1) / RING_SEGS, R0 = 1.f, R1 = 2.7f;
    const vec3 p0(R0 * std::cos(a0), 0, R0 * std::sin(a0)), p1(R1 * std::cos(a0), 0, R1 * std::sin(a0));
    const vec3 p2(R0 * std::cos(a1), 0, R0 * std::sin(a1)), p3(R1 * std::cos(a1), 0, R1 * std::sin(a1));
    for (const vec3& q : {p0, p1, p3, p0, p3, p2}) v.insert(v.end(), {q.x, q.y, q.z, 0.f, 1.f, 0.f});
  }
}

class SkyBodiesLayer : public RenderLayer {
public:
  const char* name() const override { return "sky_bodies"; }
  int order() const override { return -100; }
  void drawOpaque(GameSession& s, const FrameCtx& f) override { (void)s; drawGlobes(f); }
  void drawGlobes(const FrameCtx& f) {
    const SkyEnv& e = skyOf(f);
    if (e.globes.empty() || e.underwater || e.bodyVis < 0.01f) return;
    if (!ready && !init()) return;
    GLboolean cull = glIsEnabled(GL_CULL_FACE), blend = glIsEnabled(GL_BLEND);
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_FALSE); glEnable(GL_BLEND);
    shader.use();
    f.apply(shader);
    shader.set("uViewProj", f.cam.proj * mat4(mat3(f.cam.view)));
    shader.set("uPaint", 15);
    shader.set("uLightCol", e.sysLight); shader.set("uNight", e.sysLight * 0.06f);
    shader.set("uDayAir", e.bodyDay); shader.set("uThick", e.bodyThick); shader.set("uHaze", e.bodyHaze);
    shader.set("uBelow", e.space ? vec4(glm::normalize(e.globeDir), e.globeDist) : vec4(0));
    glActiveTexture(GL_TEXTURE0 + 15);
    for (const SkyGlobe& g : e.globes) {
      if (!g.look) continue;
      const BodyLook& L = *g.look;
      // its frame: the axis up, its centre out along its way; a radius making it angRadius across from the eye
      const vec3 up = glm::normalize(g.pole);
      vec3 x = glm::cross(up, g.dir); if (glm::length(x) < 1e-4f) x = glm::cross(up, vec3(1, 0, 0)); x = glm::normalize(x);
      const vec3 z = glm::cross(x, up);
      const mat3 B(x, up, z), Bt = glm::transpose(B);
      const float R = SKY_D * std::sin(std::min(g.angRadius, 1.2f));
      const vec3 C = g.dir * SKY_D;
      shader.set("uCenter", C); glUniformMatrix3fv(shader.loc("uBasis"), 1, GL_FALSE, &B[0][0]); shader.set("uScale", R);
      shader.set("uSpin", g.spin);
      shader.set("uLightL", Bt * g.light); shader.set("uCamL", Bt * (-C) / R);
      shader.set("uAirCol", L.air); shader.set("uAirThick", L.airThick);
      shader.set("uRing", L.rings ? vec4(L.ringIn, L.ringOut, L.ringAlpha, 1) : vec4(0));
      shader.set("uRingA", L.ringCol[0]); shader.set("uRingB", L.ringCol[1]);
      shader.set("uFade", std::clamp(e.bodyVis, 0.f, 1.f));   // (behind rain cloud, mist, a storm: faded out)
      const GLuint tex = skyBodyTexture(&L);
      if (!tex) continue;   // (its picture is still being painted)
      glBindTexture(GL_TEXTURE_2D, tex);
      glEnable(GL_CULL_FACE); glCullFace(GL_BACK);
      glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
      shader.set("uMode", 0); globe.draw();
      if (L.hasAir()) {   // the air's halo, a little past the limb
        glBlendFunc(GL_ONE, GL_ONE);
        shader.set("uScale", R * 1.08f); shader.set("uCamL", Bt * (-C) / (R * 1.08f));
        shader.set("uMode", 1); globe.draw();
        shader.set("uScale", R); shader.set("uCamL", Bt * (-C) / R);
      }
      if (L.rings) {
        glDisable(GL_CULL_FACE); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        shader.set("uMode", 2); ring.draw();
      }
    }
    glActiveTexture(GL_TEXTURE0);
    glDepthMask(GL_TRUE); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    if (!blend) glDisable(GL_BLEND);
    if (cull) glEnable(GL_CULL_FACE); else glDisable(GL_CULL_FACE);
  }
private:
  bool ready = false, failed = false;
  Shader shader;
  Mesh globe, ring;
  bool init() {
    if (failed) return false;
    if (!shader.load("sky_body.glsl", "sky_body.glsl")) { failed = true; return false; }
    std::vector<float> g, r; buildGlobe(g); buildRing(r);
    const std::vector<VertexAttrib> at = {{0, 3, GL_FLOAT, GL_FALSE, false, 0}, {1, 3, GL_FLOAT, GL_FALSE, false, 12}};
    std::vector<u32> gi(g.size() / 6), ri(r.size() / 6);
    for (u32 i = 0; i < gi.size(); i++) gi[i] = i;
    for (u32 i = 0; i < ri.size(); i++) ri[i] = i;
    globe.setup(24, at); globe.upload(g.data(), g.size() * 4, gi.data(), gi.size());
    ring.setup(24, at); ring.upload(r.data(), r.size() * 4, ri.data(), ri.size());
    ready = true;
    return true;
  }
};

}  // namespace

GLuint skyBodyTexture(const BodyLook* L) {
  if (!L) return 0;
  const auto key = std::make_pair(L, L->seed);
  if (auto it = g_tex.find(key); it != g_tex.end()) return it->second;
  // painted off the render thread (tens of milliseconds each): until it's done the body isn't drawn
  auto job = g_jobs.find(key);
  if (job == g_jobs.end()) { BodyLook copy = *L; g_jobs.emplace(key, std::async(std::launch::async, [copy] { return paint(copy); })); return 0; }
  if (job->second.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return 0;
  const std::vector<u8> px = job->second.get();
  g_jobs.erase(job);
  GLuint t = 0;
  glGenTextures(1, &t);
  glBindTexture(GL_TEXTURE_2D, t);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, PW, PH, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  g_tex[key] = t;
  return t;
}

void drawSkyGlobes(const FrameCtx& f) { static SkyBodiesLayer L; L.drawGlobes(f); }   // (the title screen's view: render/menu_scene.cpp)

void registerSkyBodiesLayer() { registerRenderLayer([](GameSession&) { return std::make_shared<SkyBodiesLayer>(); }); }

} // namespace dq
