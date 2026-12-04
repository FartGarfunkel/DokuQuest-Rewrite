// render/station_layer.cpp — a station's outside (assets/station_hull.h) where it really is:
//   - in its own realm, at full size round its rooms (its tube's insides left out: the real tube is there), so from a
//     window, the mouth or a spacewalk you see the station you're in;
//   - from anywhere else in its system with a real sky (the ship in orbit, a world's land), in the sky: the station's place
//     from sim/station_kind.h against where you are, drawn at its real size from there (a few degrees from its world's land,
//     a speck from a neighbour), turned as it really lies, lit by the system's sun; hidden when its world stands between.
// Drawn with assets/shaders/station_hull.glsl (in the sky: in a thin band of depth behind any land, only where the sky is
// empty). One mesh per station kind, built once per tile set; a few thousand triangles in one draw.
#include "client/session.h"
#include "client/app.h"
#include "assets/station_hull.h"
#include "assets/tileset.h"
#include "gen/station_realm.h"
#include "gen/space_bodies.h"
#include "render/gl.h"
#include "render/sky.h"
#include "sim/station_kind.h"
#include "sim/station_dock.h"
#include "sim/ship_fly.h"
#include "sim/station_traffic.h"
#include "sim/traffic_avoid.h"
#include "render/travel_fx.h"
#include "sim/system_model.h"
#include "sim/level.h"
#include "sim/player.h"
#include "world/world.h"

namespace dq {
namespace {

i32 g_drawSeed = 0;   // (setStationDrawSeed: the variant gallery's playtest; 0: each world's own)

struct HV { float x, y, z, u, v, layer, shade; u8 col[4]; u8 light[2], pad[2]; };   // (render/hull_layer.cpp's)

struct Built { Mesh body, shell; const hull::Model* model = nullptr; std::string stamp; bool hasShell = false; };

class StationLayer : public RenderLayer {
public:
  const char* name() const override { return "station"; }
  int order() const override { return 112; }
  bool anyRealm() const override { return true; }   // (a portal's window into a station, or onto a sky with one in it)
  void drawOpaque(GameSession& s, const FrameCtx& f) override {
    if (!s.player) return;
    Level& lv = *s.level;
    const int realm = f.cam.realm;   // (the player's own, or a portal window's)
    const std::string here = stationKeyOfRealm(realm);
    if (!here.empty()) { drawHome(s, f, here); drawDockedShip(s, f, here); drawTraffic(s, f, here, glm::translate(mat4(1), f.cam.rel(glm::dvec3(0, dimBase(DIM_OVERWORLD), 0))), false, 1.f, vec2(0, 1), true); return; }
    std::string st; DockPose pose;
    if (realm == REALM_SHIP && shipStationPose(lv.info, st, pose)) { drawFromShip(s, f, st, pose); return; }
    drawSky(s, f);
  }
private:
  double seenClock = -1, seenAt = 0;   // the stations' clock as last seen, and the frame's time then (the traffic run on between ticks)
  // aboard your ship arriving at a station or docked in it: the station round the ship where the ship is on its way in (the
  // outside growing to fill the canopy, the mouth, the tube, the hangar's shell), drawn behind everything of the ship
  void drawFromShip(GameSession& s, const FrameCtx& f, const std::string& key, const DockPose& pose) {
    const StationKind* k = kindOf(key, (i32)s.level->info.seed);
    if (!k) return;
    Built* B = meshFor(s, *k);
    if (!B) return;
    const hull::StationShape S = hull::stationShape(*k);
    // station -> the ship's realm: undo the ship's pose (station = R design + origin), then the realm's band
    const mat4 R = glm::rotate(mat4(1), pose.yaw, vec3(0, 1, 0)) * glm::rotate(mat4(1), pose.pitch, vec3(1, 0, 0));
    const mat4 toShip = glm::translate(mat4(1), f.cam.rel(glm::dvec3(0, dimBase(DIM_OVERWORLD), 0))) * glm::inverse(R) * glm::translate(mat4(1), -pose.origin);
    const vec3 eye = vec3(f.cam.pos - f.cam.origin);
    const vec3 mid = vec3(toShip * vec4(S.centre, 1));
    const float dc = glm::length(mid - eye);
    const float kk = std::min(1.f, 900.f / (dc + S.radius));   // (drawn shrunk about the eye: the same picture, inside the far plane)
    const mat4 model = glm::translate(mat4(1), eye) * glm::scale(mat4(1), vec3(kk)) * glm::translate(mat4(1), -eye) * toShip;
    const bool inside = pose.origin.z > (float)(ST_MOUTH_Z - 2);   // (in the tube or the hangar: its own lamps, no sun)
    const SkyEnv& e = skyOf(f);
    GLboolean cull = glIsEnabled(GL_CULL_FACE);
    begin(s, f, inside ? 0.12f : 1.f, glm::mix(vec3(1), e.sysLight, 0.35f), true, vec2(std::max(0.f, dc - S.radius) * kk, (dc + S.radius) * kk), inside ? 1.05f : 0.55f);
    shader.set("uModel", model);
    B->body.draw();
    if (B->hasShell) B->shell.draw();
    if (!cull) glDisable(GL_CULL_FACE);
    drawTraffic(s, f, key, toShip, true, kk, vec2(std::max(0.f, dc - S.radius) * kk, (dc + S.radius) * kk), inside);   // (the other ships round you)
  }
  // the station's traffic (sim/station_traffic.h): each ship where it is on its round. stationTo: the station's frame -> the
  // camera's; far: drawn shrunk about the eye by kk into the depth band (seen from your ship), else at full size
  void drawTraffic(GameSession& s, const FrameCtx& f, const std::string& key, const mat4& stationTo, bool far, float kk, vec2 range, bool inside) {
    // (between the sim's ticks, run on by the frame's own time: smooth at any frame rate)
    const double clock = stationClock(s.level->info);
    if (clock != seenClock) { seenClock = clock; seenAt = f.time; }
    ShipAvoid me; shipAvoidInStation(*s.level, key, me);   // (they swerve round your ship: sim/traffic_avoid.h)
    const auto T = stationTraffic(s.level->info, key, std::clamp(f.time - seenAt, 0.0, 3 * TICK_DT), me.on ? &me : nullptr);
    if (T.empty()) return;
    const vec3 eye = vec3(f.cam.pos - f.cam.origin);
    const SkyEnv& e = skyOf(f);
    for (const TrafficShip& t : T) {
      const hull::Model* M = hull::shipHull(t.design, t.seed);
      if (!M) continue;
      const mat4 R = glm::rotate(mat4(1), t.pose.yaw, vec3(0, 1, 0)) * glm::rotate(mat4(1), t.pose.pitch, vec3(1, 0, 0));
      mat4 model = stationTo * glm::translate(mat4(1), t.pose.origin) * R;
      const bool inside = !far && glm::length(vec3(model * vec4((M->lo + M->hi) * 0.5f, 1)) - eye) - glm::length(M->hi - M->lo) * 0.5f < interiorReach(s);   // (its rooms only near)
      Built* B = meshForModel(s, M, "ship:" + t.design + "#" + std::to_string(t.seed), !inside);
      if (!B) continue;
      if (far) model = glm::translate(mat4(1), eye) * glm::scale(mat4(1), vec3(kk)) * glm::translate(mat4(1), -eye) * model;
      const vec3 mid = vec3(model * vec4((M->lo + M->hi) * 0.5f, 1));
      if (!f.cam.frustum.sphere(mid, glm::length(M->hi - M->lo) * 0.5f * (far ? kk : 1.f) + 2)) continue;
      GLboolean cull = glIsEnabled(GL_CULL_FACE);
      // dropping out of its jump far out (or jumping away): it comes into being out of a burst of light (render/travel_fx.h)
      const WarpFlash wf = t.phase == TrafficShip::ARRIVING ? warpInFlash(t.since) : t.phase == TrafficShip::LEAVING ? warpOutFlash(t.left) : WarpFlash();
      const vec3 lightCol = glm::mix(vec3(1), e.sysLight, 0.35f), burst = glm::mix(vec3(0.85f, 0.92f, 1.f), e.sysLight, 0.3f);
      begin(s, f, inside ? 0.15f : 1.f, glm::mix(burst * 4.f, lightCol, wf.fadeIn), far, range, inside ? 1.0f : 0.6f);
      if (!far) shader.set("uFog", 1.f);
      shader.set("uModel", model);
      B->body.draw();
      if (!cull) glDisable(GL_CULL_FACE);
      if (wf.flash > 0.003f || wf.line > 0.003f) {
        const vec3 way = glm::normalize(vec3(model * vec4(0, 0, -1, 0)) + vec3(1e-6f));
        glows.push_back({mid, glm::length(M->hi - M->lo) * 1.1f * (far ? kk : 1.f), way, burst, wf.flash, wf.line});
      }
    }
    for (const Glow& g : glows) drawWarpGlow(f, g.at, g.size, g.way, g.col, g.flash, g.line);
    glows.clear();
  }
  struct Glow { vec3 at; float size; vec3 way, col; float flash, line; };
  std::vector<Glow> glows;
  // in a station's realm: your ship on the build pad while it's docked (or on its way in and out through the hangar)
  void drawDockedShip(GameSession& s, const FrameCtx& f, const std::string& here) {
    std::string st; DockPose pose;
    if (!shipStationPose(s.level->info, st, pose) || st != here) return;
    const std::string design = shipDesignOf(*s.level);
    const hull::Model* M = hull::shipHullFor(*s.level);   // (as it stands, or the ship builder's preview: sim/ship_builder.h)
    if (!M) return;
    const mat4 R = glm::rotate(mat4(1), pose.yaw, vec3(0, 1, 0)) * glm::rotate(mat4(1), pose.pitch, vec3(1, 0, 0));
    const vec3 rel = f.cam.rel(glm::dvec3(0, dimBase(DIM_OVERWORLD), 0));
    const mat4 model = glm::translate(mat4(1), rel + pose.origin) * R;
    const float away = glm::length(vec3(model * vec4((M->lo + M->hi) * 0.5f, 1))) - glm::length(M->hi - M->lo) * 0.5f;   // (from its nearest)
    Built* B = meshForModel(s, M, "ship:" + design, away > interiorReach(s));
    if (!B) return;
    const vec3 mid = vec3(model * vec4((M->lo + M->hi) * 0.5f, 1));
    if (!f.cam.frustum.sphere(mid, glm::length(M->hi - M->lo) * 0.5f + 4)) return;
    const SkyEnv& e = skyOf(f);
    GLboolean cull = glIsEnabled(GL_CULL_FACE);
    begin(s, f, 0.15f, glm::mix(vec3(1), e.sysLight, 0.35f), false, vec2(0, 1), 1.f);
    shader.set("uFog", 1.f);
    shader.set("uModel", model);
    B->body.draw();
    if (!cull) glDisable(GL_CULL_FACE);
  }
  Shader shader;
  bool failed = false;
  std::map<std::string, Built> meshes;

  Built* meshFor(GameSession& s, const StationKind& k) { return meshForModel(s, hull::stationHull(k), k.key + "#" + std::to_string(k.seed)); }
  // the reference builder's interior visibility: a ship's rooms (its insides, drawn one mesh with its outside) only within
  // 25 / 45 / 80 / 150 m of the eye by the quality (blocks at 7/6); past it, its outside alone (its far silhouette's masses,
  // the glass dark)
  static float interiorReach(const GameSession& s) {
    const std::string& p = s.app.settings.preset;
    const float m = p == "potato" || p == "low" ? 25.f : p == "high" ? 80.f : p == "ultra" ? 150.f : 45.f;
    return m * 7.f / 6.f;
  }
  Built* meshForModel(GameSession& s, const hull::Model* M, const std::string& key, bool outsideOnly = false) {
    if (!M) return nullptr;
    if (outsideOnly && !M->far.empty()) return meshForQuads(s, M, M->far, key + "#far");
    return meshForQuads(s, M, M->quads, key);
  }
  Built* meshForQuads(GameSession& s, const hull::Model* M, const std::vector<hull::Quad>& quads, const std::string& key) {
    if (!M) return nullptr;
    if (failed || (!shader.ok() && !shader.load("station_hull.glsl", "station_hull.glsl"))) { failed = true; return nullptr; }
    const TileSet& ts = s.app.tiles;
    const std::string stamp = ts.packName + "#" + std::to_string(ts.count);
    Built& B = meshes[key];
    if (B.model == M && B.stamp == stamp) return &B;
    B.model = M; B.stamp = stamp;
    std::vector<int> layer((size_t)std::max<int>(hull::M_COUNT, hull::hullMaterialCount()), -1);   // (the families' own materials too: their ids run on past M_COUNT)
    for (int i = 0; i < (int)layer.size(); i++) {
      layer[i] = -1;
      if (const char* t = hull::matTile(i)) { auto it = ts.index.find(t); if (it != ts.index.end()) layer[i] = it->second; }
    }
    std::vector<HV> vb, vs;
    for (const hull::Quad& q : quads) {
      if (q.part == hull::P_PLUME) continue;   // (a ship's plumes burn only in flight)
      auto& V = q.part == hull::P_SHELL ? vs : vb;
      const u32 col = q.paint && (hull::matGlows(q.mat) || (q.mat < hull::hullMaterialCount() && hull::matTile(q.mat))) ? (q.paint & 0xFFFFFFu) : hull::matColour(q.mat);   // (its paint: sim/ship_paint.h)
      const int lay = (size_t)q.mat < layer.size() ? layer[(size_t)q.mat] : -1;
      const bool glow = hull::matGlows(q.mat), flat = !glow && lay < 0;
      for (int k2 = 0; k2 < 4; k2++) {
        HV h{};
        h.x = q.p[k2].x; h.y = q.p[k2].y; h.z = q.p[k2].z; h.u = q.uv[k2].x; h.v = q.uv[k2].y;
        h.layer = (float)std::max(0, lay); h.shade = q.shade[k2];
        h.col[0] = (u8)(col & 255); h.col[1] = (u8)((col >> 8) & 255); h.col[2] = (u8)((col >> 16) & 255);
        h.col[3] = glow ? 255 : flat ? 128 : q.paint ? 8 : 0;   // (8: a painted plate: its paint over its picture)
        h.light[0] = 255; h.light[1] = 0;   // (out in space: open to the sky, no lamp)
        V.push_back(h);
      }
    }
    const std::vector<VertexAttrib> at = {{0, 3, GL_FLOAT, GL_FALSE, false, 0}, {1, 2, GL_FLOAT, GL_FALSE, false, 12}, {2, 1, GL_FLOAT, GL_FALSE, false, 20},
                                          {3, 1, GL_FLOAT, GL_FALSE, false, 24}, {4, 4, GL_UNSIGNED_BYTE, GL_TRUE, false, 28}, {5, 2, GL_UNSIGNED_BYTE, GL_TRUE, false, 32}};
    B.body.setup(sizeof(HV), at); B.body.uploadQuads(vb.data(), vb.size() * sizeof(HV), vb.size() / 4);
    B.hasShell = !vs.empty();
    if (B.hasShell) { B.shell.setup(sizeof(HV), at); B.shell.uploadQuads(vs.data(), vs.size() * sizeof(HV), vs.size() / 4); }
    return &B;
  }

  void begin(GameSession& s, const FrameCtx& f, float sunK, vec3 sunCol, bool far, vec2 range, float lit) {
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_TRUE); glEnable(GL_CULL_FACE); glCullFace(GL_BACK);
    shader.use();
    f.apply(shader);
    s.app.tileTex.bind(shader);   // (the hulls' pictures)
    shader.set("uViewProj", f.cam.viewProj);
    shader.set("uCamFrac", vec3(f.cam.pos - f.cam.origin));
    {   // (seen from a round world's ground, through its air: the sky's colour laid over it, as the ship's hull and the
      // space places are; gone once the eye is out of the air)
      vec4 haze(0);
      if (s.level && f.cam.realm == REALM_MAIN && s.level->world(REALM_MAIN).sphere.chunks > 0) {
        const SkyEnv& E = currentSkyEnv();
        const float eyeAlt = (float)(f.cam.pos.y - (dimBase(DIM_OVERWORLD) + SEA_LEVEL));
        haze = vec4(glm::mix(E.horizon, E.zenith, 0.55f), 0.8f * (1.f - glm::smoothstep(120.f, 450.f, eyeAlt)) * std::clamp(E.day, 0.f, 1.f));
      }
      shader.set("uAirHaze", haze);
    }
    shader.set("uSunK", sunK); shader.set("uSunCol", sunCol);
    shader.set("uFar", far ? 1.f : 0.f); shader.set("uFarRange", range); shader.set("uLit", lit);
    shader.set("uFog", skyOf(f).space ? 0.f : 1.f);   // (no fog out in space)
  }
  // a station's kind: its own, or (the variant gallery's playtest: setStationDrawSeed) another world's look for it
  const StationKind* kindOf(const std::string& key, i32 seed) const { return stationKind(key, g_drawSeed ? g_drawSeed : seed); }

  // in its own realm: at full size round the rooms
  void drawHome(GameSession& s, const FrameCtx& f, const std::string& key) {
    const StationKind* k = kindOf(key, (i32)s.level->info.seed);
    if (!k) return;
    Built* B = meshFor(s, *k);
    if (!B) return;
    const glm::dvec3 origin(0, dimBase(DIM_OVERWORLD), 0);
    const vec3 rel = f.cam.rel(origin);
    const hull::Model& M = *B->model;
    if (!f.cam.frustum.box(rel + M.lo, rel + M.hi)) return;
    const SkyEnv& e = skyOf(f);
    GLboolean cull = glIsEnabled(GL_CULL_FACE);
    begin(s, f, 1.f, glm::mix(vec3(1), e.sysLight, 0.35f), false, vec2(0, 1), 1.f);
    shader.set("uModel", glm::translate(mat4(1), rel));
    B->body.draw();
    if (!cull) glDisable(GL_CULL_FACE);
  }

  // elsewhere in its system: in the sky, where it really is
  void drawSky(GameSession& s, const FrameCtx& f) {
    const SkyEnv& e = skyOf(f);
    if (!e.realSky || e.underwater) return;
    Level& lv = *s.level;
    const int realm = f.cam.realm;
    // where you are: the ship over (or under way between) the places of a system; a world's land
    std::string place; bool orbit = false;
    SkyTurn flyTurn; bool flying = false;
    if (realm == REALM_SHIP) {
      const json& sr = lv.info.data.is_object() && lv.info.data.contains("ship") ? lv.info.data["ship"] : json();
      if (sr.is_object() && sr.contains("travel")) return;   // (under way: the stars streaming past)
      place = sr.is_object() ? sr.value("orbit", std::string("home")) : std::string("home");
      orbit = true;
      // flying free (sim/ship_fly.h): from where the ship really is, in its turned sky, so the station is the size it is
      // from there right up to the docking taking her in (both at its true scale: no jump)
      const ShipPose sp = shipPoseDrawn(lv, nowSeconds());
      std::string fp;
      if (shipFlightSkyTurn(lv, fp, flyTurn, &sp)) { flying = true; place = fp; }
    } else if (realm == REALM_MAIN) place = "home";
    else if (const BodyCard* b = bodyOfRealm(realm)) place = b->key;
    else return;
    const SystemModel* sys = systemOfPlace(place);
    if (!sys) return;
    for (const std::string& key : stationsOfSystem(sys->key)) {
      const StationKind* k = kindOf(key, (i32)lv.info.seed);
      if (!k) continue;
      StationSight sight;
      if (!stationSight(lv.info, *k, place, orbit, e.globeDir, e.globeDist, sight, flying ? &flyTurn : nullptr) || sight.hidden) continue;   // (its world in the way)
      const double dist = sight.dist;
      const hull::StationShape S = hull::stationShape(*k);
      const double sizeUnits = S.radius * STATION_UNITS_PER_BLOCK;
      if (sizeUnits / dist < 4e-4) continue;   // (a hair under a pixel at any rate)
      Built* B = meshFor(s, *k);
      if (!B) continue;
      constexpr float DS = 600.f;   // drawn this far out, scaled to its size from here
      const float scale = (float)(DS / (dist / STATION_UNITS_PER_BLOCK));
      const vec3 d = sight.dir;
      const mat3 R = sight.axes;   // (its axes in this sky)
      const vec3 camFrac = vec3(f.cam.pos - f.cam.origin);
      if (!f.cam.frustum.sphere(camFrac + d * DS, S.radius * scale * 1.2f)) continue;
      mat4 model = glm::translate(mat4(1), camFrac + d * DS) * mat4(R) * glm::scale(mat4(1), vec3(scale)) * glm::translate(mat4(1), -S.centre);
      const float rr = S.radius * scale;
      GLboolean cull = glIsEnabled(GL_CULL_FACE);
      begin(s, f, 1.f, glm::mix(vec3(1), e.sysLight, 0.35f), true, vec2(DS - rr, DS + rr), e.space ? 0.55f : 0.45f + 0.4f * e.day);
      shader.set("uModel", model);
      B->body.draw();
      if (B->hasShell) B->shell.draw();
      if (!cull) glDisable(GL_CULL_FACE);
    }
  }
};

}  // namespace

void registerStationLayer() { registerRenderLayer([](GameSession&) { return std::make_shared<StationLayer>(); }); }
void setStationDrawSeed(i32 seed) { g_drawSeed = seed; }

} // namespace dq
