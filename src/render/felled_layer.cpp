// render/felled_layer.cpp — a felled tree (sim/felled.h: the "falling_tree" entity) drawn all the way down exactly as it
// stood: its blocks are meshed once, when it is first seen, by the ordinary block mesher (render/felled_mesh.h: round
// wood with its joins, leafy cards or cubes by the foliage setting, the light where it stood), and drawn every frame
// through the terrain's own shader with the fall's tip about its stump as a model matrix. Freed when the entity goes.
#include "render/world_renderer.h"
#include "render/felled_mesh.h"
#include "client/session.h"
#include "sim/level.h"
#include "sim/player.h"
#include <map>

namespace dq {

namespace {
class FelledLayer : public RenderLayer {
public:
  const char* name() const override { return "felled"; }
  int order() const override { return 113; }

  void update(GameSession& s, double) override {
    if (!s.level) return;
    WorldRenderer& wr = s.worldRenderer;
    for (auto& [id, t] : trees) t.live = false;
    for (auto& up : s.level->entities()) {
      Entity& e = *up;
      if (e.removed || e.type != "falling_tree" || !e.data.is_object()) continue;
      auto it = trees.find(e.id);
      if (it == trees.end()) {   // (once: the mesh is the same all the way down)
        World* w = s.level->worldIfOpen(e.realm);
        if (!w || !e.data.contains("blocks")) continue;
        const ivec3 stump = ivec3(glm::floor(e.pos + vec3(0.5f)));
        Tree t; t.stump = stump;
        felledMeshInputs(felledCells(e.data["blocks"], stump), w, [&](ivec3 corner, const MeshInput& in) {
          if (const u32 m = wr.looseBuild(in)) t.pieces.push_back({corner - stump, m});
        });
        it = trees.emplace(e.id, std::move(t)).first;
      }
      it->second.live = true;
    }
    for (auto it = trees.begin(); it != trees.end();) {
      if (it->second.live) { ++it; continue; }
      for (auto& [at, m] : it->second.pieces) wr.looseFree(m);
      it = trees.erase(it);
    }
  }

  void drawOpaque(GameSession& s, const FrameCtx& f) override {
    if (trees.empty() || !s.level || !s.player) return;
    const float a = clampv((float)(s.tickAcc / TICK_DT), 0.f, 1.f);
    for (auto& up : s.level->entities()) {
      Entity& e = *up;
      if (e.removed || e.type != "falling_tree" || e.realm != s.player->realm) continue;
      auto it = trees.find(e.id);
      if (it == trees.end() || it->second.pieces.empty()) continue;
      const vec3 rel = f.cam.rel(glm::dvec3(it->second.stump));
      if (glm::dot(rel, rel) > 160.f * 160.f) continue;
      if (!f.cam.frustum.sphere(rel + vec3(0, 8, 0), 18.f)) continue;
      // it tips over about its stump, away from who felled it, faster as it goes (sim/creature_entities.cpp: down at 1.1 s)
      const float k = std::min(1.f, (e.data.value("t", 0.f) + a * (float)TICK_DT) / 1.1f), ang = k * k * PI / 2, dy = e.data.value("dirYaw", 0.f);
      mat4 m = glm::translate(mat4(1), rel + vec3(0.5f, 0, 0.5f));
      m = glm::rotate(m, dy, vec3(0, 1, 0));
      m = glm::rotate(m, -ang, vec3(1, 0, 0));
      m = glm::rotate(m, -dy, vec3(0, 1, 0));
      m = glm::translate(m, vec3(-0.5f, 0, -0.5f));
      for (auto& [at, id] : it->second.pieces) {
        const mat4 pm = m * glm::translate(mat4(1), vec3(at));
        for (int pass = 0; pass < 2; pass++) s.worldRenderer.drawLoose(f, pass, id, pm, true);
      }
    }
  }

private:
  struct Tree { ivec3 stump{0}; std::vector<std::pair<ivec3, u32>> pieces; bool live = true; };   // (a piece: its corner from the stump, its loose mesh)
  std::map<u32, Tree> trees;   // by entity
};
}  // namespace

void registerFelledLayer() { registerRenderLayer([](GameSession&) { return std::make_shared<FelledLayer>(); }); }

} // namespace dq
