// render/pack_flames.cpp — see pack_flames.h
#include "render/pack_flames.h"
#include "client/session.h"
#include "client/app.h"
#include "assets/item_lowpoly.h"
#include "assets/ship_parts.h"
#include "core/registry.h"
#include "render/gl.h"
#include <array>
#include <cmath>
#include <vector>

namespace dq {

namespace {
struct HV { float x, y, z, u, v, layer, shade; u8 col[4]; u8 light[2], pad[2]; };   // ship_hull.glsl's vertex (render/hull_layer.cpp)
struct Plume { mat4 m; float glow; bool jet; };
std::vector<Plume> g_plumes;

bool jetPack(const std::string& item) {
  const ItemDef* d = item.empty() ? nullptr : reg().item(item);
  return !d || !d->props.contains("pack") || !d->props["pack"].is_object() || d->props["pack"].value("kind", std::string()) != "thruster";
}

// a plume along +z from its root, its mouth's radius 1 and its length 1, as the ship's drive plumes are cut
// (assets/ship_parts.cpp thrusters()): a cone swelling to 0.82 a third along and narrowing to 0.35 at its tip, its burn
// 1 at the root, 0.65 at the swell, none at the tip; inside it a core, thinner and hotter, half as long. The jet's in the
// Base pack's fire ramp (block/fire_0: the hot yellow by the nozzle, the orange further out, a white core); the thruster
// pack's in the drive's own azure (the hull's plume colour) throughout
std::vector<HV> plumeMesh(bool jet) {
  auto rgb = [](u32 c) { return std::array<u8, 3>{(u8)(c & 255), (u8)((c >> 8) & 255), (u8)((c >> 16) & 255)}; };
  const std::array<u8, 3> azure = rgb(hull::matColour(hull::M_PLUME));
  const std::array<u8, 3> near = jet ? std::array<u8, 3>{240, 168, 52} : azure, far = jet ? std::array<u8, 3>{214, 96, 16} : azure,
                          core = jet ? std::array<u8, 3>{255, 232, 160} : azure;
  std::vector<HV> v;
  auto quad = [&](vec3 a, vec3 b, vec3 c, vec3 d, float sa, float sc, const std::array<u8, 3>& col) {
    const vec3 p[4] = {a, b, c, d}; const float s[4] = {sa, sa, sc, sc};
    for (int k = 0; k < 4; k++) {
      HV h{}; h.x = p[k].x; h.y = p[k].y; h.z = p[k].z; h.shade = s[k];
      h.col[0] = col[0]; h.col[1] = col[1]; h.col[2] = col[2]; h.col[3] = 255; h.light[0] = 255;
      v.push_back(h);
    }
  };
  const int n = 8;
  const float r0 = 0.62f / 0.62f, r1 = 0.82f / 0.62f, r2 = 0.35f / 0.62f, sw = 0.3f;   // (the ship's radii, its root's made 1)
  for (int k = 0; k < n; k++) {
    const float a0 = TAU * k / n, a1 = TAU * (k + 1) / n;
    const vec3 e0(std::cos(a0), std::sin(a0), 0), e1(std::cos(a1), std::sin(a1), 0), Z(0, 0, 1);
    quad(e0 * r0, e1 * r0, Z * sw + e1 * r1, Z * sw + e0 * r1, 1.f, 0.65f, near);
    quad(Z * sw + e0 * r1, Z * sw + e1 * r1, Z + e1 * r2, Z + e0 * r2, 0.65f, 0.f, far);
    quad(e0 * 0.65f, e1 * 0.65f, Z * 0.55f + e1 * 0.08f, Z * 0.55f + e0 * 0.08f, 1.6f, 0.f, core);   // the core
  }
  return v;
}

class PackFlameLayer : public RenderLayer {
public:
  explicit PackFlameLayer(App* a) : app(a) {}
  const char* name() const override { return "pack flames"; }
  int order() const override { return 112; }
  void drawTranslucent(GameSession&, const FrameCtx& f) override {
    if (g_plumes.empty()) return;
    if (failed || (!shader.ok() && !shader.load("ship_hull.glsl", "ship_hull.glsl"))) { failed = true; g_plumes.clear(); return; }
    if (!built) {
      const std::vector<VertexAttrib> at = {{0, 3, GL_FLOAT, GL_FALSE, false, 0}, {1, 2, GL_FLOAT, GL_FALSE, false, 12}, {2, 1, GL_FLOAT, GL_FALSE, false, 20},
                                            {3, 1, GL_FLOAT, GL_FALSE, false, 24}, {4, 4, GL_UNSIGNED_BYTE, GL_TRUE, false, 28}, {5, 2, GL_UNSIGNED_BYTE, GL_TRUE, false, 32}};
      for (int i = 0; i < 2; i++) {
        const std::vector<HV> v = plumeMesh(i == 0);
        mesh[i].setup(sizeof(HV), at);
        mesh[i].uploadQuads(v.data(), v.size() * sizeof(HV), v.size() / 4);
      }
      built = true;
    }
    shader.use();
    f.apply(shader);
    app->tileTex.bind(shader);
    shader.set("uViewProj", f.cam.viewProj);
    shader.set("uCamFrac", vec3(f.cam.pos - f.cam.origin));
    shader.set("uSunK", 0.f); shader.set("uSunCol", vec3(1));
    GLboolean cull = glIsEnabled(GL_CULL_FACE);
    glDisable(GL_CULL_FACE); glEnable(GL_DEPTH_TEST); glDepthMask(GL_FALSE);
    glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE);
    for (const Plume& p : g_plumes) {
      shader.set("uModel", p.m); shader.set("uPlume", p.glow);
      mesh[p.jet ? 0 : 1].draw();
    }
    shader.set("uPlume", 0.f);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_TRUE);
    if (cull) glEnable(GL_CULL_FACE);
    g_plumes.clear();
  }
private:
  App* app = nullptr;
  Shader shader;
  Mesh mesh[2];
  bool failed = false, built = false;
};
}  // namespace

void clearPackFlames() { g_plumes.clear(); }

void addPackFlames(const mat4& packModel, const std::string& item, float flame, u32 seed, double time) {
  if (flame < 0.03f) return;
  const std::vector<PackNozzle>& nz = packNozzles(item);
  if (nz.empty()) return;
  const bool jet = jetPack(item);
  const float t = (float)std::fmod(time, 1000.0), ph = (float)(seed % 97) * 0.61f;
  for (size_t i = 0; i < nz.size(); i++) {
    const PackNozzle& n = nz[i];
    const float pi = ph + (float)i * 2.3f;
    // the flicker: the length breathes and jumps (each nozzle its own), the light trembles as the drive's does
    const float lenK = 0.86f + 0.09f * std::sin(t * 37.f + pi) + 0.05f * std::sin(t * 71.f + pi * 1.7f);
    const float glow = (0.9f + 0.06f * std::sin(t * 31.f + pi) + 0.04f * std::sin(t * 13.f + 1.7f + pi)) * std::min(1.f, 0.45f + 0.55f * flame);
    const float len = (jet ? 1.3f : 0.7f) * std::min(1.6f, flame) * lenK;   // (the item's own units: the pack is worn at 0.62)
    const float r = n.r * (0.85f + 0.15f * std::min(1.5f, flame));
    // the plume's frame: +z along the way it blows
    const vec3 Z = glm::normalize(n.dir), X = glm::normalize(std::fabs(Z.y) > 0.9f ? glm::cross(vec3(1, 0, 0), Z) : glm::cross(vec3(0, 1, 0), Z)), Y = glm::cross(Z, X);
    mat4 F(1); F[0] = vec4(X * r, 0); F[1] = vec4(Y * r, 0); F[2] = vec4(Z * len, 0); F[3] = vec4(n.at, 1);
    g_plumes.push_back({packModel * F, glow, jet});
  }
}

float packFlameLight(const std::string& item, float flame, vec3& colour) {
  if (flame < 0.05f || packNozzles(item).empty()) return 0;
  const bool jet = jetPack(item);
  colour = jet ? vec3(1.f, 0.72f, 0.36f) : vec3(0.45f, 0.78f, 1.f);
  return (jet ? 9.f : 7.f) + 3.f * std::min(1.5f, flame);
}

void registerPackFlames() { registerRenderLayer([](GameSession& s) { return std::make_shared<PackFlameLayer>(&s.app); }); }

} // namespace dq
