// render/hull_layer.cpp — the ship's sculpted hull (assets/ship_hull.h) drawn round its rooms where the ship is: in the
// ship realm (seen from a spacewalk, out of the airlock), at the design's own place in the realm's band. One mesh, built
// once per tile set (its pictures are the block pictures' layers, sampled a picture a block and repeated), drawn with
// assets/shaders/ship_hull.glsl: lit by the sun where it really is, each corner by the light in the cell it looks into (a
// lamp's glow through a window or the open door reaches it), glowing parts unlit. The ramp follows the airlock's outer
// door: let down when it's open, drawn up level and slid in under the deck when it's shut (over a second or so). What it
// costs: a few thousand triangles in one draw (two with the ramp moving); the light under its corners is looked up again
// twice a second and uploaded only when it changed.
#include "client/session.h"
#include "client/app.h"
#include "assets/ship_hull.h"
#include "assets/tileset.h"
#include "gen/ship_realm.h"
#include "render/gl.h"
#include "render/sky.h"
#include "sim/level.h"
#include "sim/player.h"
#include "world/world.h"

namespace dq {
namespace {

struct HV { float x, y, z, u, v, layer, shade; u8 col[4]; u8 light[2], pad[2]; };   // 36 bytes

class HullLayer : public RenderLayer {
public:
  const char* name() const override { return "ship hull"; }
  int order() const override { return 110; }
  void update(GameSession& s, double dt) override {
    if (!model) return;
    deploy = std::clamp(deploy + (doorOpen ? 1.f : -1.f) * (float)dt / 1.4f, 0.f, 1.f);
  }
  void drawOpaque(GameSession& s, const FrameCtx& f) override {
    if (!s.player || s.player->realm != REALM_SHIP || f.portalDepth > 0) { model = nullptr; return; }
    if (frameNo++ % 60 == 0 || design.empty()) design = shipDesignOf(*s.level);
    const hull::Model* M = hull::shipHull(design);
    if (!M) { model = nullptr; return; }
    if (failed || (!shader.ok() && !shader.load("ship_hull.glsl", "ship_hull.glsl"))) { failed = true; return; }
    const TileSet& ts = s.app.tiles;
    const std::string stamp = ts.packName + "#" + std::to_string(ts.count);
    if (M != model || stamp != tilesStamp) { model = M; tilesStamp = stamp; build(ts); lightAt = 0; }
    World& w = s.world();
    const int base = dimBase(DIM_OVERWORLD);
    const ivec3 od = M->outerDoor + ivec3(0, base, 0);   // (design space is band-local)
    const BlockId db = w.getBlock(od.x, od.y, od.z);
    doorOpen = db != AIR && (w.getMeta(od.x, od.y, od.z) & 4);
    if (frameNo >= lightAt) { lightAt = frameNo + 30; relight(w, base); }
    const glm::dvec3 origin(0, base, 0);
    const vec3 rel = f.cam.rel(origin);
    const vec3 mid = (M->lo + M->hi) * 0.5f;
    if (!f.cam.frustum.sphere(rel + mid, glm::length(M->hi - M->lo) * 0.5f + 8.f)) return;
    // the sun: in space from wherever the star is; on a land by its height over the horizon
    const SkyEnv& e = skyOf(f);
    const float sunK = e.space ? 1.f : std::clamp((f.sunDir.y + 0.05f) / 0.25f, 0.f, 1.f) * f.daylight;
    const vec3 sunCol = e.space ? glm::mix(vec3(1), e.sysLight, 0.35f) : vec3(1);
    GLboolean cull = glIsEnabled(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST); glDepthMask(GL_TRUE); glEnable(GL_CULL_FACE); glCullFace(GL_BACK);
    shader.use();
    f.apply(shader);
    s.app.tileTex.bind(shader);
    shader.set("uViewProj", f.cam.viewProj);
    shader.set("uCamFrac", vec3(f.cam.pos - f.cam.origin));
    shader.set("uSunK", sunK); shader.set("uSunCol", sunCol);
    const mat4 m = glm::translate(mat4(1), rel);
    shader.set("uModel", m);
    body.draw();
    if (deploy > 0.001f && ramp.indexCount()) { shader.set("uModel", m * rampMatrix(*M)); ramp.draw(); }
    if (!cull) glDisable(GL_CULL_FACE);
  }
private:
  Shader shader;
  bool failed = false;
  const hull::Model* model = nullptr;
  std::string design, tilesStamp;
  Mesh body, ramp;
  std::vector<HV> vb, vr;          // the vertices (kept: their light is updated in place)
  std::vector<ivec3> cb, cr;       // the cell each vertex takes its light from (design space)
  u64 frameNo = 0, lightAt = 0;
  bool doorOpen = false;
  float deploy = 0;                // the ramp: 0 stowed, 1 let down

  // the ramp's turn: let down (1) as built; at 0.5 turned up level; at 0 slid in under the deck its whole length
  mat4 rampMatrix(const hull::Model& M) const {
    const float turn = -M.rampAngle * (1.f - std::clamp((deploy - 0.5f) * 2.f, 0.f, 1.f));
    const float slide = M.rampLen * std::clamp(1.f - deploy * 2.f, 0.f, 1.f);
    return glm::translate(mat4(1), M.hinge + vec3(slide, 0, 0)) * glm::rotate(mat4(1), turn, vec3(0, 0, 1)) * glm::translate(mat4(1), -M.hinge);
  }
  void build(const TileSet& ts) {
    vb.clear(); vr.clear(); cb.clear(); cr.clear();
    int layer[hull::M_COUNT];
    for (int i = 0; i < hull::M_COUNT; i++) {
      layer[i] = -1;
      if (const char* t = hull::matTile(i)) { auto it = ts.index.find(t); if (it != ts.index.end()) layer[i] = it->second; }
    }
    for (const hull::Quad& q : model->quads) {
      auto& V = q.part == hull::P_RAMP ? vr : vb;
      auto& C = q.part == hull::P_RAMP ? cr : cb;
      const vec3 n = q.normal();
      const u32 col = hull::matColour(q.mat);
      const bool glow = hull::matGlows(q.mat), flat = !glow && layer[q.mat] < 0;
      for (int k = 0; k < 4; k++) {
        HV h{};
        h.x = q.p[k].x; h.y = q.p[k].y; h.z = q.p[k].z; h.u = q.uv[k].x; h.v = q.uv[k].y;
        h.layer = (float)std::max(0, layer[q.mat]); h.shade = q.shade[k];
        h.col[0] = (u8)(col & 255); h.col[1] = (u8)((col >> 8) & 255); h.col[2] = (u8)((col >> 16) & 255);
        h.col[3] = glow ? 255 : flat ? 128 : 0;
        h.light[0] = 255; h.light[1] = 0;
        V.push_back(h);
        C.push_back(ivec3(glm::floor(q.p[k] + n * 0.45f)));   // (the cell its face looks into)
      }
    }
    const std::vector<VertexAttrib> at = {{0, 3, GL_FLOAT, GL_FALSE, false, 0}, {1, 2, GL_FLOAT, GL_FALSE, false, 12}, {2, 1, GL_FLOAT, GL_FALSE, false, 20},
                                          {3, 1, GL_FLOAT, GL_FALSE, false, 24}, {4, 4, GL_UNSIGNED_BYTE, GL_TRUE, false, 28}, {5, 2, GL_UNSIGNED_BYTE, GL_TRUE, false, 32}};
    body.setup(sizeof(HV), at); ramp.setup(sizeof(HV), at);
    body.uploadQuads(vb.data(), vb.size() * sizeof(HV), vb.size() / 4);
    if (!vr.empty()) ramp.uploadQuads(vr.data(), vr.size() * sizeof(HV), vr.size() / 4);
  }
  // the light under each corner, looked up again; uploaded when it changed
  void relight(World& w, int base) {
    auto pass = [&](std::vector<HV>& V, const std::vector<ivec3>& C, Mesh& mesh) {
      bool changed = false;
      for (size_t i = 0; i < V.size(); i++) {
        const ivec3 c = C[i];
        const u8 l = w.getLight(c.x, c.y + base, c.z);
        const u8 sky = (u8)((l >> 4) * 17), blk = (u8)((l & 15) * 17);
        if (V[i].light[0] != sky || V[i].light[1] != blk) { V[i].light[0] = sky; V[i].light[1] = blk; changed = true; }
      }
      if (changed && !V.empty()) mesh.uploadQuads(V.data(), V.size() * sizeof(HV), V.size() / 4);
    };
    pass(vb, cb, body); pass(vr, cr, ramp);
  }
};

}  // namespace

void registerHullLayer() { registerRenderLayer([](GameSession&) { return std::make_shared<HullLayer>(); }); }

} // namespace dq
