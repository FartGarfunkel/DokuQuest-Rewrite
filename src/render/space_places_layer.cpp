// render/space_places_layer.cpp — the places in a system's space where they really are (sim/space_places.h):
//   - an asteroid field round the ship parked in it: every rock not mined out, low-poly, painted facet by facet with the Base
//     pack's stone and ore pictures (a picture a block, as the land's), lit by the system's sun. The rocks near the ship (a
//     spacewalk's reach and well past it) at full size where they are; the rest of the field out to its fade in the sky's
//     thin depth band (station_hull.glsl's far way), drawn shrunk about the eye, so they keep their true place and size in
//     the view and sit behind everything near;
//   - a derelict freighter: from the ship alongside, the whole hull off its bow (its mouth facing the ship); from the ship
//     anywhere else in its system, in the sky where it really is (shrunk into the sky's band as a station is); aboard it, the
//     hazards in its rooms (its floaters drifting, its turrets turning to follow you, its pools of slime);
//   - the ships going about the system round your ship (sim/space_traffic.h): each a corvette of the ship parts by its class,
//     out of its jump's flash and away into another; the near ones where they are, the rest shrunk into the sky's band;
//   - a pirate raid: the raiders circling the ship, their red bolts flying at it, red flashes as they come and go.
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
#include "sim/derelict.h"
#include "sim/station_traffic.h"
#include "assets/derelict_hull.h"
#include "sim/space_traffic.h"
#include "sim/traffic_avoid.h"
#include "sim/ship_fly.h"
#include "sim/ship_modules.h"
#include "render/travel_fx.h"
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
    if (!s.player || f.portalDepth > 0) return;
    Level& lv = *s.level;
    if (isDerelictRealm(s.player->realm)) { drawHazards(s, f); return; }
    if (s.player->realm != REALM_SHIP || shipInTransit(lv)) return;
    if (const SpacePlace* atField = shipField(lv)) drawField(s, f, *atField, glm::dmat3(1), glm::dvec3(0));
    else {   // flying free (sim/ship_fly.h): any field near, its rocks where they are in the world
      const ShipPose fp = shipPoseDrawn(lv, nowSeconds());
      if (fp.mode == FlyMode::Space) if (const SystemModel* S = systemOfPlace(fp.body))
        for (const SpacePlace& P : systemSpacePlaces(S->key, (i32)lv.info.seed)) {
          glm::dmat3 T; glm::dvec3 off;
          if (P.kind == 'f' && shipPlaceFrame(lv, P, T, off, &fp) && glm::length(off) < 60000) drawField(s, f, P, T, off);
        }
    }
    const SpacePlace* here = spacePlace(shipOrbitKey(lv), (i32)lv.info.seed);
    if (here && here->kind == 'd') drawDerelictAlongside(s, f, *here);
    else drawDerelictInSky(s, f);
    drawTraffic(s, f);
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
    {   // (from a round world's ground, through its air: the sky's colour laid over it, gone once the eye is out of the air)
      vec4 haze(0);
      if (s.level && f.cam.realm == REALM_MAIN && s.level->world(REALM_MAIN).sphere.chunks > 0) {
        const SkyEnv& E = currentSkyEnv();
        const float eyeAlt = (float)(f.cam.pos.y - (dimBase(DIM_OVERWORLD) + SEA_LEVEL));
        haze = vec4(glm::mix(E.horizon, E.zenith, 0.55f), 0.8f * (1.f - glm::smoothstep(120.f, 450.f, eyeAlt)) * std::clamp(E.day, 0.f, 1.f));
      }
      shader.set("uAirHaze", haze);
    }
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

  // T, off: the field's frame into the ship realm's (sim/ship_fly.h shipPlaceFrame): parked, as it is; flying free, turned
  void drawField(GameSession& s, const FrameCtx& f, const SpacePlace& F, const glm::dmat3& T, const glm::dvec3& off) {
    FieldMesh* M = meshFor(s, F);
    if (!M) return;
    Level& lv = *s.level;
    const SkyEnv& e = skyOf(f);
    const vec3 sunCol = glm::mix(vec3(1), e.sysLight, 0.35f);
    const vec3 rel = f.cam.rel(glm::dvec3(shipRealmMiddle(lv)) + off);
    const mat4 turn = mat4(glm::mat3(T));
    const vec3 eye = vec3(f.cam.pos - f.cam.origin);
    GLboolean cull = glIsEnabled(GL_CULL_FACE);
    if (M->hasFar) {   // (out in the sky's band: shrunk about the eye, the same picture)
      const mat4 model = glm::translate(mat4(1), eye) * glm::scale(mat4(1), vec3(FAR_DS)) * glm::translate(mat4(1), -eye) * glm::translate(mat4(1), rel) * turn;
      const float d0 = std::max(0.f, M->farLo - 300.f) * FAR_DS, d1 = (M->farHi + 300.f) * FAR_DS;
      begin(s, f, sunCol, true, vec2(d0, d1), 0.5f);
      shader.set("uModel", model);
      M->farM.draw();
    }
    if (M->hasNear) {
      begin(s, f, sunCol, false, vec2(0, 1), 1.f);
      shader.set("uModel", glm::translate(mat4(1), rel) * turn);
      M->nearM.draw();
    }
    if (!cull) glDisable(GL_CULL_FACE);
  }

  // ---- low-poly models (assets/ship_parts.h quads) as meshes, once each
  struct ModelMesh { Mesh m; const hull::Model* model = nullptr; std::string stamp; };
  std::map<std::string, ModelMesh> models;
  ModelMesh* meshForModel(GameSession& s, const hull::Model* M, const std::string& key, u8 sky = 255, u8 lamp = 0) {
    if (!M || !ready()) return nullptr;
    const TileSet& ts = s.app.tiles;
    const std::string stamp = ts.packName + "#" + std::to_string(ts.count);
    ModelMesh& B = models[key];
    if (B.model == M && B.stamp == stamp) return &B;
    B.model = M; B.stamp = stamp;
    std::vector<int> layer((size_t)std::max<int>(hull::M_COUNT, hull::hullMaterialCount()), -1);
    for (int i = 0; i < (int)layer.size(); i++) if (const char* tn = hull::matTile(i)) { auto it = ts.index.find(tn); if (it != ts.index.end()) layer[i] = it->second; }
    std::vector<HV> V;
    for (const hull::Quad& q : M->quads) {
      if (q.part == hull::P_PLUME) continue;
      const u32 col = q.paint && (hull::matGlows(q.mat) || (q.mat < hull::hullMaterialCount() && hull::matTile(q.mat))) ? (q.paint & 0xFFFFFFu) : hull::matColour(q.mat);   // (its paint: sim/ship_paint.h)
      const int lay = (size_t)q.mat < layer.size() ? layer[(size_t)q.mat] : -1;
      const bool glow = hull::matGlows(q.mat), flat = !glow && lay < 0;
      for (int k = 0; k < 4; k++) {
        HV h{};
        h.x = q.p[k].x; h.y = q.p[k].y; h.z = q.p[k].z; h.u = q.uv[k].x; h.v = q.uv[k].y;
        h.layer = (float)std::max(0, lay); h.shade = q.shade[k];
        h.col[0] = (u8)(col & 255); h.col[1] = (u8)((col >> 8) & 255); h.col[2] = (u8)((col >> 16) & 255);
        h.col[3] = glow ? 255 : flat ? 128 : q.paint ? 8 : 0;   // (8: a painted plate: its paint over its picture)
        h.light[0] = sky; h.light[1] = lamp;
        V.push_back(h);
      }
    }
    upload(B.m, V);
    return &B;
  }

  // ---- a derelict freighter: off the bow of the ship alongside it (derelict -> the ship's realm: turned half round about
  // the ship's middle, so its port flank and mouth face the ship's bow, the park spot at the ship's middle)
  static mat4 derelictToShip(vec3 rel) {
    return glm::translate(mat4(1), rel) * glm::rotate(mat4(1), PI, vec3(0, 1, 0)) * glm::translate(mat4(1), -hull::derelictParkSpot());
  }
  void drawDerelictAlongside(GameSession& s, const FrameCtx& f, const SpacePlace& D) {
    ModelMesh* M = meshForModel(s, hull::derelictHull(D.seed), "derelict#" + std::to_string(D.seed));
    if (!M) return;
    const SkyEnv& e = skyOf(f);
    const vec3 rel = f.cam.rel(glm::dvec3(shipRealmMiddle(*s.level)));
    GLboolean cull = glIsEnabled(GL_CULL_FACE);
    begin(s, f, glm::mix(vec3(1), e.sysLight, 0.35f), false, vec2(0, 1), 1.f);
    shader.set("uModel", derelictToShip(rel));
    M->m.draw();
    if (!cull) glDisable(GL_CULL_FACE);
  }
  // from anywhere else in its system: in the sky where it really is, its real size from there
  void drawDerelictInSky(GameSession& s, const FrameCtx& f) {
    Level& lv = *s.level;
    const SkyEnv& e = skyOf(f);
    if (!e.realSky) return;
    const std::string here = shipOrbitKey(lv);
    const SystemModel* sys = systemOfPlace(here);
    if (!sys) return;
    const SpacePlace* D = spacePlace(derelictKey(sys->key), (i32)lv.info.seed);
    if (!D) return;
    SkyTurn flyTurn; std::string flyPlace;   // (flying free: from where the ship really is, turned with it: sim/ship_fly.h)
    const ShipPose fp = shipPoseDrawn(lv, nowSeconds());
    const bool flying = shipFlightSkyTurn(lv, flyPlace, flyTurn, &fp);
    const SystemSkyView V = systemSkyView(lv.info, flying ? flyPlace : here, true, e.globeDir, e.globeDist, flying ? &flyTurn : nullptr);
    glm::dvec3 at; glm::dmat3 frame;
    if (!spacePlacePosition(lv.info, D->key, at, &frame)) return;
    // its middle: the park spot plus the hull's middle turned half round, in the system's frame
    const vec3 cOff = glm::rotate(mat4(1), PI, vec3(0, 1, 0)) * vec4(hull::derelictHullCentre() - hull::derelictParkSpot(), 0);
    const glm::dvec3 mid = at + frame * (glm::dvec3(cOff) / SPACE_BLOCKS_PER_UNIT);
    const glm::dvec3 relU = mid - V.eye;
    const double dist = glm::length(relU) * SPACE_BLOCKS_PER_UNIT;   // (blocks)
    const float R = hull::derelictHullRadius();
    if (dist < 1 || R / dist < 2e-4) return;
    ModelMesh* M = meshForModel(s, hull::derelictHull(D->seed), "derelict#" + std::to_string(D->seed));
    if (!M) return;
    const vec3 dir = vec3(glm::normalize(glm::dmat3(V.eclToSky) * relU));
    constexpr float DS = 600.f;
    const float k = (float)(DS / dist);
    const vec3 camFrac = vec3(f.cam.pos - f.cam.origin);
    if (!f.cam.frustum.sphere(camFrac + dir * DS, R * k * 1.2f)) return;
    // its axes in this sky: the land frame's, turned half round
    const mat3 axes = mat3(glm::dmat3(V.eclToSky) * frame) * mat3(glm::rotate(mat4(1), PI, vec3(0, 1, 0)));
    const mat4 model = glm::translate(mat4(1), camFrac + dir * DS) * mat4(axes) * glm::scale(mat4(1), vec3(k)) * glm::translate(mat4(1), -hull::derelictHullCentre());
    GLboolean cull = glIsEnabled(GL_CULL_FACE);
    begin(s, f, glm::mix(vec3(1), e.sysLight, 0.35f), true, vec2(DS - R * k, DS + R * k), 0.55f);
    shader.set("uModel", model);
    M->m.draw();
    if (!cull) glDisable(GL_CULL_FACE);
  }
  // aboard it: its hazards where they are now (the floaters drifting, the turrets turned toward you)
  void drawHazards(GameSession& s, const FrameCtx& f) {
    Level& lv = *s.level;
    const SpacePlace* SP = derelictOfRealm(lv, s.player->realm);
    const DerelictPlan* P = derelictPlanOf(lv, s.player->realm);
    if (!SP || !P) return;
    const double clock = stationClock(lv.info);
    if (clock != seenClock) { seenClock = clock; seenAt = f.time; }
    const double now = clock + std::clamp(f.time - seenAt, 0.0, 0.2);
    GLboolean cull = glIsEnabled(GL_CULL_FACE);
    bool begun = false;
    for (const DerelictHazard& h : P->hazards) {
      if (h.kind == "bugs" || derelictHazardGone(lv, SP->key, h.id)) continue;
      ModelMesh* M = meshForModel(s, hull::derelictHazardModel(h.kind), "hazard:" + h.kind, 0, 150);   // (in the dark: lit as by its beacons, its glows its own)
      if (!M) continue;
      const vec3 at = derelictHazardPos(h, now);
      if (glm::distance(at, s.player->pos) > 64) continue;
      mat4 model = glm::translate(mat4(1), f.cam.rel(glm::dvec3(at)));
      if (h.kind == "turrets") {
        const vec3 to = s.player->pos + vec3(0, 1, 0) - at;
        model = glm::translate(mat4(1), f.cam.rel(glm::dvec3(at + vec3(0, 0.8f, 0)))) * glm::rotate(mat4(1), std::atan2(-to.x, -to.z), vec3(0, 1, 0));
      } else if (h.kind == "floaters") model = model * glm::rotate(mat4(1), (float)std::fmod(now * 0.4 + h.id, 6.2832), glm::normalize(vec3(0.3f, 1, 0.2f)));
      if (!begun) { begin(s, f, vec3(1), false, vec2(0, 1), 1.f); shader.set("uFog", 1.f); shader.set("uSunK", 0.1f); begun = true; }
      shader.set("uModel", model);
      M->m.draw();
    }
    if (!cull) glDisable(GL_CULL_FACE);
  }
  double seenClock = -1, seenAt = 0;

  // ---- the ships about the system and a raid's pirates: each at its place from your ship's middle (the land's axes are
  // the ship realm's), nose along its way; past NEAR_R from the eye shrunk about it into the sky's band
  struct Glow { vec3 at; float size; vec3 way, col; float flash, line; };
  std::vector<Glow> glows;
  ModelMesh* shipMesh(GameSession& s, const std::string& cls, int look) {
    const std::string key = "ai:" + cls + "#" + std::to_string(look);
    auto it = assemblies.find(key);
    if (it == assemblies.end()) { ShipAssembly a; it = assemblies.emplace(key, spaceShipAssembly(cls, look, a) ? std::make_unique<ShipAssembly>(a) : nullptr).first; }
    if (!it->second) return nullptr;
    return meshForModel(s, hull::shipHullOf(*it->second), key);
  }
  std::map<std::string, std::unique_ptr<ShipAssembly>> assemblies;
  void drawShipAt(GameSession& s, const FrameCtx& f, ModelMesh* M, vec3 relPos, vec3 fwd, vec3 tint, float flashK) {
    const vec3 eye = vec3(f.cam.pos - f.cam.origin);
    const vec3 F = glm::normalize(fwd + vec3(1e-6f));
    vec3 R = glm::cross(F, vec3(0, 1, 0)); R = glm::length(R) < 1e-3f ? vec3(1, 0, 0) : glm::normalize(R);
    const vec3 U = glm::cross(R, F);
    const mat4 turn(vec4(R, 0), vec4(U, 0), vec4(-F, 0), vec4(0, 0, 0, 1));   // (the hull's nose is -z)
    const hull::Model* H = M->model;
    const vec3 mid = (H->lo + H->hi) * 0.5f;
    const float d = glm::distance(relPos, eye), rad = glm::length(H->hi - H->lo) * 0.5f;
    const bool far = d > NEAR_R;
    const float k = far ? NEAR_R / d : 1.f;
    mat4 model = glm::translate(mat4(1), relPos) * turn * glm::translate(mat4(1), -mid);
    if (far) model = glm::translate(mat4(1), eye) * glm::scale(mat4(1), vec3(k)) * glm::translate(mat4(1), -eye) * model;
    const vec3 at = far ? eye + (relPos - eye) * k : relPos;
    if (!f.cam.frustum.sphere(at, rad * k + 2)) return;
    begin(s, f, glm::mix(tint * 4.f, glm::mix(vec3(1), skyOf(f).sysLight, 0.35f), flashK), far, vec2(std::max(0.f, d * k - rad * k), d * k + rad * k), 0.6f);
    shader.set("uModel", model);
    M->m.draw();
  }
  void drawTraffic(GameSession& s, const FrameCtx& f) {
    Level& lv = *s.level;
    const double clock = stationClock(lv.info);
    if (clock != seenClock) { seenClock = clock; seenAt = f.time; }
    const double ahead = std::clamp(f.time - seenAt, 0.0, 0.2);
    const std::string place = shipOrbitKey(lv);
    const vec3 rel = f.cam.rel(glm::dvec3(shipRealmMiddle(lv)));
    GLboolean cull = glIsEnabled(GL_CULL_FACE);
    const vec3 white(0.85f, 0.92f, 1.f), red(1.f, 0.3f, 0.22f);
    const ShipPose fp = shipPoseDrawn(lv, nowSeconds());   // (flying free: the traffic stays where it is in the world, sim/ship_fly.h)
    ShipAvoid me; shipAvoidAtPlace(lv, place, me);   // (they swerve round your ship: sim/traffic_avoid.h)
    // over a world (in its air, taking off, landing, landed) the system's ships cross HIGH over the land, the reference's way
    // (its clouds 650-900 m: they cruise in and over that band, never down among the hills): placed in the land itself,
    // round a spot that keeps still as you fly (moved on only in 8,192-block steps), so they never ride along with the hull
    ShipXform OX; bool overLand = false; glm::dvec3 landAnchor(0);
    if (fp.mode != FlyMode::Space && fp.mode != FlyMode::Orbit && shipOuterXform(lv, OX, &fp)) {
      overLand = true;
      const glm::dvec3 here = OX.p;
      landAnchor = glm::dvec3(std::round(here.x / 8192.0) * 8192.0, dimBase(DIM_OVERWORLD) + 64.0 + 760.0, std::round(here.z / 8192.0) * 8192.0);
    }
    for (const SpaceShip& t : spaceTraffic(lv.info, place, ahead, overLand ? nullptr : me.on ? &me : nullptr)) {
      ModelMesh* M = shipMesh(s, t.cls, t.look);
      if (!M) continue;
      if (overLand) {   // (in the land: the cloud band's floor, a little higher by its own height in the place, level-ish)
        const glm::dvec3 at = landAnchor + glm::dvec3(t.pos.x, std::clamp((double)t.pos.y * 0.25, 0.0, 300.0), t.pos.z);
        glm::dvec3 fw(t.fwd.x, t.fwd.y * 0.15, t.fwd.z); fw = glm::length(fw) > 1e-6 ? glm::normalize(fw) : glm::dvec3(0, 0, -1);
        if (t.phase == SpaceShip::WARP_OUT && t.left < 0.05) continue;
        const WarpFlash wf = t.phase == SpaceShip::WARP_IN ? warpInFlash(t.since) : t.phase == SpaceShip::WARP_OUT ? warpOutFlash(t.left) : WarpFlash();
        const vec3 col = t.pirate ? red : white;
        const vec3 tp = vec3(OX.toShip(at) - glm::dvec3(shipRealmMiddle(lv))), tf = vec3(OX.dirToShip(fw));
        drawShipAt(s, f, M, rel + tp, tf, col, wf.fadeIn);
        if (wf.flash > 0.003f || wf.line > 0.003f) glows.push_back({rel + tp, 30.f, tf, col, wf.flash, wf.line});
        continue;
      }
      const WarpFlash wf = t.phase == SpaceShip::WARP_IN ? warpInFlash(t.since) : t.phase == SpaceShip::WARP_OUT ? warpOutFlash(t.left) : WarpFlash();
      if (t.phase == SpaceShip::WARP_OUT && t.left < 0.05) continue;
      const vec3 col = t.pirate ? red : white;
      const vec3 tp = vec3(shipPlaceToRealm(lv, place, glm::dvec3(t.pos), false, &fp)), tf = vec3(shipPlaceToRealm(lv, place, glm::dvec3(t.fwd), true, &fp));
      drawShipAt(s, f, M, rel + tp, tf, col, wf.fadeIn);
      if (wf.flash > 0.003f || wf.line > 0.003f) glows.push_back({rel + tp, 30.f, tf, col, wf.flash, wf.line});
    }
    // a raid: the raiders, their bolts in flight at the ship
    ShipAvoid hull; hull.on = true; hull.along = 34; hull.lateral = 18;   // (the raiders keep to your ship: round it, never into it)
    hull.fwd = fp.mode == FlyMode::Space ? vec3(glm::mat3_cast(fp.q) * glm::dvec3(0, 0, -1)) : vec3(0, 0, -1);
    const PirateRaid R = pirateRaid(lv.info, ahead, &hull);
    if (R.on && R.place == place && !shipCombatOwnsRaid(lv)) {   // (flying free they're real ships: render/ship_combat_layer.cpp)
      for (const Pirate& p : R.ships) {
        if (p.down || p.hidden) continue;
        ModelMesh* M = shipMesh(s, p.cls, p.look);
        if (!M) continue;
        const WarpFlash wf = R.t < 2.5 ? warpInFlash(std::max(0.0, R.t)) : WarpFlash();
        const vec3 pp = vec3(shipPlaceToRealm(lv, place, glm::dvec3(p.pos), true, &fp)), pf = vec3(shipPlaceToRealm(lv, place, glm::dvec3(p.fwd), true, &fp));   // (they keep to the ship, turned with it)
        drawShipAt(s, f, M, rel + pp, pf, red, wf.fadeIn);
        if (wf.flash > 0.003f || wf.line > 0.003f) glows.push_back({rel + pp, 30.f, pf, red, wf.flash, wf.line});
        if (p.firing) {   // (a red bolt flying from its nose at the ship)
          const vec3 a = rel + pp + pf * 6.f, b = rel + vec3(0, 2, 0);
          const vec3 at = glm::mix(a, b, p.shotT);
          glows.push_back({at, 4.f, glm::normalize(b - a), red, 0.6f, 0.9f});
        }
      }
    }
    if (!cull) glDisable(GL_CULL_FACE);
    for (const Glow& g : glows) drawWarpGlow(f, g.at, g.size, g.way, g.col, g.flash, g.line);
    glows.clear();
  }
};

}  // namespace

void registerSpacePlacesLayer() { registerRenderLayer([](GameSession&) { return std::make_shared<SpacePlacesLayer>(); }); }

} // namespace dq
