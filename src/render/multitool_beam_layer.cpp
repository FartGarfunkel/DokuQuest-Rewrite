// render/multitool_beam_layer.cpp — the multitool's mining beam and its bolts' flashes (sim/multitool.h): a lit ribbon from
// the tool's mouth to what it's cutting, a bright core in a soft glow of its class's light, flickering a little as it
// works, and a hot spot where it bites. Its mouth: in first person under and right of the eye where the held tool's
// barrel ends; seen from outside, at the holder's right hand. Drawn for every player whose beam is lit (Player::mtBeam).
#include "client/session.h"
#include "render/gl.h"
#include "render/item_layers.h"
#include "render/multitool_beam.h"
#include <unordered_map>
#include "sim/player.h"
#include "sim/physics.h"
#include "core/tech_modules.h"
#include <cmath>

namespace dq {

namespace {
struct Muzzle { glm::dvec3 at; double t; };
std::unordered_map<u32, Muzzle>& muzzles() { static std::unordered_map<u32, Muzzle> m; return m; }
}
void noteMultitoolMuzzle(u32 player, glm::dvec3 world) { muzzles()[player] = Muzzle{world, nowSeconds()}; }
bool multitoolMuzzle(u32 player, glm::dvec3& world) {
  auto it = muzzles().find(player);
  if (it == muzzles().end() || nowSeconds() - it->second.t > 0.25) return false;
  world = it->second.at; return true;
}

namespace {
struct BV { float x, y, z; u8 r, g, b, a; };

u32 classGlow(int cls) {
  static const u32 G[4] = {0x6EC8FF, 0x78F096, 0xD296FF, 0xFFC85A};
  return G[std::clamp(cls, 0, 3)];
}

class MultitoolBeamLayer : public RenderLayer {
public:
  const char* name() const override { return "multitool-beam"; }
  int order() const override { return 61; }
  void drawTranslucent(GameSession& s, const FrameCtx& f) override {
    if (!s.player) return;
    v.clear();
    const float t = (float)f.time;
    for (auto& e : s.level->entities()) {
      if (e->removed || !e->isPlayer() || e->realm != s.player->realm) continue;
      const Player& p = *static_cast<const Player*>(e.get());
      if (p.dead || !(p.mtBeam || p.mtFlash > 0)) continue;
      if (&p == s.player && !isMultitool(p.inv[(size_t)p.selected])) continue;   // (the others': as the network says)
      const vec3 fwd = lookVector(p.yaw, p.pitch), right = glm::normalize(glm::cross(fwd, vec3(0, 1, 0))), up = glm::cross(right, fwd);
      const bool mine = &p == s.player && s.viewMode == 0;
      const vec3 eye(p.pos.x, p.pos.y + p.eye, p.pos.z);
      vec3 from = mine ? eye + fwd * 0.62f + right * 0.2f - up * 0.17f : vec3(p.pos.x, p.pos.y + p.eye - 0.45f, p.pos.z) + fwd * 0.7f + right * 0.32f;
      if (glm::dvec3 m; multitoolMuzzle(p.id, m) && glm::distance(vec3(m), eye) < 3.f) from = vec3(m);   // (its muzzle as their body holds it: render/char_layer.cpp)
      const vec3 to = p.mtEnd;
      if (glm::distance(from, to) < 0.05f) continue;
      int cls = isMultitool(p.inv[(size_t)p.selected]) ? multitoolSpec(p.inv[(size_t)p.selected]).cls : CLS_C;
      if (p.data.is_object() && p.data.contains("hm") && p.data["hm"].is_string()) { u32 sd; int c2, mk; if (parseMultitoolModelKey(p.data["hm"].get<std::string>(), sd, c2, mk)) cls = c2; }
      const u32 c = classGlow(cls);
      const float flick = p.mtBeam ? 0.85f + 0.15f * std::sin(t * 53.f + (float)p.id) : std::clamp(p.mtFlash / 0.12f, 0.f, 1.f);
      const vec3 a = f.cam.rel(glm::dvec3(from)), b = f.cam.rel(glm::dvec3(to));
      ribbon(a, b, p.mtBeam ? 0.09f : 0.05f, c, 0.35f * flick);    // the glow
      ribbon(a, b, p.mtBeam ? 0.025f : 0.018f, 0xFFFFFF, 0.9f * flick);   // the white-hot core
      if (p.mtBeam) {   // where it bites: a hot spot facing the eye
        const vec3 toCam = glm::normalize(-b);
        const vec3 r2 = glm::normalize(glm::cross(toCam, vec3(0, 1, 0))), u2 = glm::cross(r2, toCam);
        const float sz = 0.16f + 0.04f * std::sin(t * 31.f);
        put(b - r2 * sz - u2 * sz, c, 0.f); put(b + r2 * sz - u2 * sz, c, 0.f); put(b + r2 * sz + u2 * sz, c, 0.f); put(b - r2 * sz + u2 * sz, c, 0.f);
        // (a lit cross through the spot)
        put(b - r2 * sz, 0xFFFFFF, 0.9f); put(b - u2 * sz * 0.25f, 0xFFFFFF, 0.9f); put(b + r2 * sz, 0xFFFFFF, 0.9f); put(b + u2 * sz * 0.25f, 0xFFFFFF, 0.9f);
      }
    }
    if (v.empty()) return;
    if (!tried) {
      tried = true; sh = std::make_unique<Shader>();
      if (!sh->load("weapon_trail.glsl", "weapon_trail.glsl")) { DQ_WARN("multitool beam: shader failed"); sh.reset(); }
      mesh.setup(sizeof(BV), {{0, 3, GL_FLOAT, GL_FALSE, false, 0}, {1, 4, GL_UNSIGNED_BYTE, GL_TRUE, false, 12}});
    }
    if (!sh) return;
    sh->use(); f.apply(*sh); sh->set("uViewProj", f.cam.viewProj);
    glEnable(GL_DEPTH_TEST); glDepthMask(GL_FALSE); glDisable(GL_CULL_FACE); glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);   // (light adds)
    mesh.uploadQuads(v.data(), v.size() * sizeof(BV), v.size() / 4, GL_DYNAMIC_DRAW); mesh.draw();
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_TRUE); glEnable(GL_CULL_FACE);
  }

private:
  std::vector<BV> v;
  std::unique_ptr<Shader> sh; bool tried = false;
  Mesh mesh;
  void put(vec3 p, u32 c, float a) { v.push_back({p.x, p.y, p.z, (u8)((c >> 16) & 255), (u8)((c >> 8) & 255), (u8)(c & 255), (u8)std::lround(std::clamp(a, 0.f, 1.f) * 255)}); }
  // a flat strip from a to b turned to face the eye (the camera sits at the origin of these coordinates), soft at its edges
  void ribbon(vec3 a, vec3 b, float w, u32 c, float alpha) {
    const vec3 d = glm::normalize(b - a), mid = (a + b) * 0.5f;
    vec3 side = glm::cross(d, glm::normalize(-mid));
    if (glm::length(side) < 1e-4f) side = vec3(0, 1, 0);
    side = glm::normalize(side) * w;
    put(a - side, c, 0.f); put(a, c, alpha); put(b, c, alpha); put(b - side, c, 0.f);
    put(a, c, alpha); put(a + side, c, 0.f); put(b + side, c, 0.f); put(b, c, alpha);
  }
};
}  // namespace

void registerMultitoolBeamLayer() { registerRenderLayer([](GameSession&) { return std::make_shared<MultitoolBeamLayer>(); }); }

}  // namespace dq
