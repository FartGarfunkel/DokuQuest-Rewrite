// render/space_places_layer.cpp — the places in a system's space where they really are (sim/space_places.h):
//   - an asteroid field round the ship parked in it: every rock not mined out, low-poly, painted facet by facet with the Base
//     pack's stone and ore pictures (a picture a block, as the land's), lit by the system's sun. The rocks near the ship (a
//     spacewalk's reach and well past it) at full size where they are; the rest of the field out to its fade in the sky's
//     thin depth band (station_hull.glsl's far way), drawn shrunk about the eye, so they keep their true place and size in
//     the view and sit behind everything near;
//   - the big landmark rocks of the system's other fields within sight of the ship, in the sky the same way.
// Each field's meshes are built once (and again when a rock is mined out or drifts back).
#include "client/session.h"
#include "client/app.h"
#include "assets/tileset.h"
#include "render/gl.h"
#include "render/sky.h"
#include "sim/space_places.h"
#include "sim/system_model.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/ship.h"
#include "world/dims.h"

namespace dq {
namespace {

struct HV { float x, y, z, u, v, layer, shade; u8 col[4]; u8 light[2], pad[2]; };   // (render/hull_layer.cpp's, station_hull.glsl's)
constexpr float NEAR_R = 700.f;   // rocks this near the ship's middle are drawn where they are; the rest in the sky's band
constexpr float FAR_DS = 0.08f;   // the far rocks drawn shrunk about the eye by this (their depth is the band's, not theirs)

struct FieldMesh { Mesh nearM, farM; bool hasNear = false, hasFar = false; std::string stamp; float farLo = 0, farHi = 1; };

class SpacePlacesLayer : public RenderLayer {
public:
  const char* name() const override { return "space places"; }
  int order() const override { return 113; }
  void drawOpaque(GameSession& s, const FrameCtx& f) override {
    if (!s.player || f.portalDepth > 0 || s.player->realm != REALM_SHIP) return;
    Level& lv = *s.level;
    if (shipInTransit(lv)) return;
    if (const SpacePlace* F = shipField(lv)) drawField(s, f, *F);
  }

private:
  Shader shader;
  bool failed = false;
  std::map<std::string, FieldMesh> fields;

  bool ready() { if (failed || (!shader.ok() && !shader.load("station_hull.glsl", "station_hull.glsl"))) { failed = true; return false; } return true; }
  void begin(GameSession& s, const FrameCtx& f, vec3 sunCol, bool far, vec2 range, float lit) {
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_TRUE); glEnable(GL_CULL_FACE); glCullFace(GL_BACK);
    shader.use();
    f.apply(shader);
    s.app.tileTex.bind(shader);
    shader.set("uViewProj", f.cam.viewProj);
    shader.set("uCamFrac", vec3(f.cam.pos - f.cam.origin));
    shader.set("uSunK", 1.f); shader.set("uSunCol", sunCol);
    shader.set("uFar", far ? 1.f : 0.f); shader.set("uFarRange", range); shader.set("uLit", lit);
    shader.set("uFog", 0.f);   // (no fog out in space)
  }

  // a rock's facets into the vertex list: each facet a picture laid across it by its own plane (a picture a block)
  static void addRock(std::vector<HV>& V, const Rock& k, vec3 at, int detail, const TileSet& ts) {
    const RockLook& L = rockLook(k.kind);
    const std::vector<RockTri> T = rockFacets(k, detail);
    for (size_t i = 0; i < T.size(); i++) {
      const RockTri& t = T[i];
      const vec3 n = glm::normalize(glm::cross(t.p[1] - t.p[0], t.p[2] - t.p[0]) + vec3(1e-6f));
      // the facet's own plane axes: along its first edge, and across
      const vec3 ua = glm::normalize(t.p[1] - t.p[0] + vec3(1e-6f)), va = glm::cross(n, ua);
      const std::string& pic = t.pic < L.body.size() ? L.body[t.pic] : L.vein[(t.pic - L.body.size()) % std::max<size_t>(1, L.vein.size())];
      auto it = ts.index.find(pic);
      const int lay = it == ts.index.end() ? -1 : it->second;
      const float shade = 0.9f + 0.12f * (float)((k.seed >> (i % 24)) & 7) / 7.f;
      const vec2 o((float)((k.seed >> 3) & 15), (float)((k.seed >> 7) & 15));
      for (int c = 0; c < 4; c++) {
        const vec3& p = t.p[std::min(c, 2)];
        HV h{};
        const vec3 w = at + p;
        h.x = w.x; h.y = w.y; h.z = w.z;
        h.u = glm::dot(p, ua) + o.x; h.v = glm::dot(p, va) + o.y;
        h.layer = (float)std::max(0, lay); h.shade = shade;
        const u32 col = L.col;
        h.col[0] = (u8)((col >> 16) & 255); h.col[1] = (u8)((col >> 8) & 255); h.col[2] = (u8)(col & 255);
        h.col[3] = lay < 0 ? 128 : 0;
        h.light[0] = 255; h.light[1] = 0;
        V.push_back(h);
      }
    }
  }
  static void upload(Mesh& m, const std::vector<HV>& V) {
    const std::vector<VertexAttrib> at = {{0, 3, GL_FLOAT, GL_FALSE, false, 0}, {1, 2, GL_FLOAT, GL_FALSE, false, 12}, {2, 1, GL_FLOAT, GL_FALSE, false, 20},
                                          {3, 1, GL_FLOAT, GL_FALSE, false, 24}, {4, 4, GL_UNSIGNED_BYTE, GL_TRUE, false, 28}, {5, 2, GL_UNSIGNED_BYTE, GL_TRUE, false, 32}};
    m.setup(sizeof(HV), at); m.uploadQuads(V.data(), V.size() * sizeof(HV), V.size() / 4);
  }

  FieldMesh* meshFor(GameSession& s, const SpacePlace& F) {
    if (!ready()) return nullptr;
    const LevelInfo& info = s.level->info;
    const TileSet& ts = s.app.tiles;
    const std::vector<Rock>& R = spaceFieldRocks(F);
    // (what makes it: the pack, and which rocks are out just now)
    std::string stamp = ts.packName + "#" + std::to_string(ts.count) + "#";
    u64 h = 1469598103934665603ull;
    for (size_t i = 0; i < R.size(); i++) if (rockMined(info, F.key, (int)i)) { h ^= i + 1; h *= 1099511628211ull; }
    stamp += std::to_string(h);
    FieldMesh& M = fields[F.key];
    if (M.stamp == stamp) return &M;
    M.stamp = stamp;
    std::vector<HV> nv, fv;
    float lo = 1e9f, hi = 0;
    for (size_t i = 0; i < R.size(); i++) {
      if (rockMined(info, F.key, (int)i)) continue;
      const float d = glm::length(R[i].at);
      if (d < NEAR_R) addRock(nv, R[i], R[i].at, 1, ts);
      else { addRock(fv, R[i], R[i].at, d < 2500 ? 1 : 0, ts); lo = std::min(lo, d - R[i].r); hi = std::max(hi, d + R[i].r); }
    }
    M.hasNear = !nv.empty(); M.hasFar = !fv.empty();
    if (M.hasNear) upload(M.nearM, nv);
    if (M.hasFar) upload(M.farM, fv);
    M.farLo = lo; M.farHi = hi;
    return &M;
  }

  void drawField(GameSession& s, const FrameCtx& f, const SpacePlace& F) {
    FieldMesh* M = meshFor(s, F);
    if (!M) return;
    Level& lv = *s.level;
    const SkyEnv& e = skyOf(f);
    const vec3 sunCol = glm::mix(vec3(1), e.sysLight, 0.35f);
    const vec3 rel = f.cam.rel(glm::dvec3(shipRealmMiddle(lv)));
    const vec3 eye = vec3(f.cam.pos - f.cam.origin);
    GLboolean cull = glIsEnabled(GL_CULL_FACE);
    if (M->hasFar) {   // (out in the sky's band: shrunk about the eye, the same picture)
      const mat4 model = glm::translate(mat4(1), eye) * glm::scale(mat4(1), vec3(FAR_DS)) * glm::translate(mat4(1), -eye) * glm::translate(mat4(1), rel);
      const float d0 = std::max(0.f, M->farLo - 300.f) * FAR_DS, d1 = (M->farHi + 300.f) * FAR_DS;
      begin(s, f, sunCol, true, vec2(d0, d1), 0.5f);
      shader.set("uModel", model);
      M->farM.draw();
    }
    if (M->hasNear) {
      begin(s, f, sunCol, false, vec2(0, 1), 1.f);
      shader.set("uModel", glm::translate(mat4(1), rel));
      M->nearM.draw();
    }
    if (!cull) glDisable(GL_CULL_FACE);
  }
};

}  // namespace

void registerSpacePlacesLayer() { registerRenderLayer([](GameSession&) { return std::make_shared<SpacePlacesLayer>(); }); }

} // namespace dq
