// render/hull_layer.cpp — the ship's outside (assets/ship_hull.h: the ship-parts kit's pieces) drawn round its rooms where
// the ship is: in the ship realm (seen from a spacewalk, out of the doorway), at the design's own place in the realm's
// band. Built once per tile set (its pictures are the block pictures' layers: a plate's laid a picture a cell, a fill's a
// picture a block, repeating), drawn with assets/shaders/ship_hull.glsl: lit by the sun where it really is, each corner by
// the light in the cell it looks into (a lamp's glow through a window or the open doorway reaches it), glowing parts unlit.
//   the ramp    lets down from the doorway's sill when there's ground under its foot to rest on (landed); with none (in
//               space) it turns up level and slides in under the deck through its slot, over a second or so
//   the plumes  the drive's flames behind the thruster drums, added to what's behind them (the translucent pass): a soft
//               idle burn once the drive is mended, full while the ship is under way, none while it's burnt out
//   far off     past the model's farFrom blocks, its silhouette alone (the masses, a few hundred triangles)
// What it costs: a few thousand triangles in one draw (two with the ramp moving, one more for the plumes); the light under
// its corners is looked up again twice a second and uploaded only when it changed.
#include "client/session.h"
#include "client/app.h"
#include "assets/ship_hull.h"
#include "assets/tileset.h"
#include "gen/ship_realm.h"
#include "core/registry.h"
#include "render/gl.h"
#include "render/sky.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/ship.h"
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
    deploy = std::clamp(deploy + (landed ? 1.f : -1.f) * (float)dt / 1.6f, 0.f, 1.f);
    const float want = burn;
    plume += (want - plume) * std::min(1.f, (float)dt * 2.5f);
    clock += dt;
  }
  void drawOpaque(GameSession& s, const FrameCtx& f) override {
    visible = false;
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
    if (frameNo >= lightAt) { lightAt = frameNo + 30; relight(w, base); landed = groundUnderRamp(w, base); }
    burn = shipInTransit(*s.level) ? 1.f : shipDriveMended(*s.level) ? 0.45f : 0.f;
    const glm::dvec3 origin(0, base, 0);
    rel = f.cam.rel(origin);
    const vec3 mid = (M->lo + M->hi) * 0.5f;
    if (!f.cam.frustum.sphere(rel + mid, glm::length(M->hi - M->lo) * 0.5f + 8.f)) return;
    visible = true;
    farView = glm::length(rel + mid) > M->farFrom;
    setup(f);
    GLboolean cull = glIsEnabled(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST); glDepthMask(GL_TRUE); glEnable(GL_CULL_FACE); glCullFace(GL_BACK);
    const mat4 m = glm::translate(mat4(1), rel);
    shader.set("uModel", m); shader.set("uPlume", 0.f);
    if (farView) farMesh.draw();
    else {
      body.draw();
      if (deploy > 0.001f && ramp.indexCount()) { shader.set("uModel", m * rampMatrix(*M)); ramp.draw(); }
    }
    if (!cull) glDisable(GL_CULL_FACE);
  }
  void drawTranslucent(GameSession& s, const FrameCtx& f) override {
    if (!visible || !model || farView || plume < 0.02f || !plumes.indexCount()) return;
    setup(f);
    GLboolean cull = glIsEnabled(GL_CULL_FACE);
    glDisable(GL_CULL_FACE); glEnable(GL_DEPTH_TEST); glDepthMask(GL_FALSE);
    glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE);
    const float flicker = 0.9f + 0.06f * std::sin((float)clock * 31.f) + 0.04f * std::sin((float)clock * 13.f + 1.7f);
    shader.set("uModel", glm::translate(mat4(1), rel)); shader.set("uPlume", plume * flicker);
    plumes.draw();
    shader.set("uPlume", 0.f);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_TRUE);
    if (cull) glEnable(GL_CULL_FACE);
  }
private:
  Shader shader;
  bool failed = false, visible = false, farView = false;
  const hull::Model* model = nullptr;
  std::string design, tilesStamp;
  Mesh body, ramp, plumes, farMesh;
  std::vector<HV> vb, vr, vf;      // the vertices (kept: their light is updated in place)
  std::vector<ivec3> cb, cr, cf;   // the cell each vertex takes its light from (design space)
  u64 frameNo = 0, lightAt = 0;
  bool landed = false;
  float deploy = 0, burn = 0, plume = 0;   // the ramp: 0 stowed, 1 let down; the plumes' burn
  double clock = 0;
  vec3 rel{0};

  void setup(const FrameCtx& f) {
    shader.use();
    f.apply(shader);
    // (the tiles: GameSession's app; bound by the opaque pass each frame, the same unit)
    // the sun: in space from wherever the star is; on a land by its height over the horizon
    const SkyEnv& e = skyOf(f);
    const float sunK = e.space ? 1.f : std::clamp((f.sunDir.y + 0.05f) / 0.25f, 0.f, 1.f) * f.daylight;
    const vec3 sunCol = e.space ? glm::mix(vec3(1), e.sysLight, 0.35f) : vec3(1);
    shader.set("uViewProj", f.cam.viewProj);
    shader.set("uCamFrac", vec3(f.cam.pos - f.cam.origin));
    shader.set("uSunK", sunK); shader.set("uSunCol", sunCol);
    if (tilesApp) tilesApp->tileTex.bind(shader);
  }
  App* tilesApp = nullptr;

  // is there ground under the ramp's foot (a solid block within a block and a half under it, across its width)?
  bool groundUnderRamp(World& w, int base) const {
    if (!model || model->rampLen <= 0) return false;
    const Registry& R = reg();
    const vec3 f = model->rampFoot;
    for (int dz = -2; dz <= 2; dz++) for (int dx = -1; dx <= 1; dx++) for (int dy = -2; dy <= 0; dy++) {
      const int x = (int)std::floor(f.x) + dx, y = (int)std::floor(f.y) + dy + base, z = (int)std::floor(f.z) + dz;
      const BlockId id = w.getBlock(x, y, z);
      if (id != AIR && R.tSolid[id]) return true;
    }
    return false;
  }
  // the ramp's motion: let down (1) as built; turned up level by 0.45; slid in under the deck its whole length by 0
  mat4 rampMatrix(const hull::Model& M) const {
    const float rot = std::clamp((deploy - 0.45f) / 0.55f, 0.f, 1.f), out = std::clamp(deploy / 0.45f, 0.f, 1.f);
    const float turn = (float)M.rampSide * M.rampAngle * (1.f - rot);
    const float slide = -(float)M.rampSide * M.rampLen * (1.f - out);
    return glm::translate(mat4(1), M.hinge + vec3(slide, 0, 0)) * glm::rotate(mat4(1), turn, vec3(0, 0, 1)) * glm::translate(mat4(1), -M.hinge);
  }
  void build(const TileSet& ts) {
    vb.clear(); vr.clear(); vf.clear(); cb.clear(); cr.clear(); cf.clear();
    std::vector<HV> vp;
    int layer[hull::M_COUNT];
    for (int i = 0; i < hull::M_COUNT; i++) {
      layer[i] = -1;
      if (const char* t = hull::matTile(i)) { auto it = ts.index.find(t); if (it != ts.index.end()) layer[i] = it->second; }
    }
    auto add = [&](const hull::Quad& q, std::vector<HV>& V, std::vector<ivec3>* C) {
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
        if (C) C->push_back(ivec3(glm::floor(q.p[k] + n * 0.45f)));   // (the cell its face looks into)
      }
    };
    for (const hull::Quad& q : model->quads) {
      if (q.part == hull::P_PLUME) add(q, vp, nullptr);
      else if (q.part == hull::P_RAMP) add(q, vr, &cr);
      else add(q, vb, &cb);
    }
    for (const hull::Quad& q : model->far) add(q, vf, &cf);
    const std::vector<VertexAttrib> at = {{0, 3, GL_FLOAT, GL_FALSE, false, 0}, {1, 2, GL_FLOAT, GL_FALSE, false, 12}, {2, 1, GL_FLOAT, GL_FALSE, false, 20},
                                          {3, 1, GL_FLOAT, GL_FALSE, false, 24}, {4, 4, GL_UNSIGNED_BYTE, GL_TRUE, false, 28}, {5, 2, GL_UNSIGNED_BYTE, GL_TRUE, false, 32}};
    for (Mesh* m : {&body, &ramp, &plumes, &farMesh}) m->setup(sizeof(HV), at);
    body.uploadQuads(vb.data(), vb.size() * sizeof(HV), vb.size() / 4);
    if (!vr.empty()) ramp.uploadQuads(vr.data(), vr.size() * sizeof(HV), vr.size() / 4);
    if (!vp.empty()) plumes.uploadQuads(vp.data(), vp.size() * sizeof(HV), vp.size() / 4);
    if (!vf.empty()) farMesh.uploadQuads(vf.data(), vf.size() * sizeof(HV), vf.size() / 4);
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
    pass(vb, cb, body); pass(vr, cr, ramp); pass(vf, cf, farMesh);
  }
public:
  explicit HullLayer(App* a) : tilesApp(a) {}
};

}  // namespace

void registerHullLayer() { registerRenderLayer([](GameSession& s) { return std::make_shared<HullLayer>(&s.app); }); }

} // namespace dq
