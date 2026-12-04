// render/hull_layer.cpp — the ship's outside (assets/ship_hull.h: its modules dressed by the ship-part families) drawn round
// its rooms where the ship is: in the ship realm (seen from a spacewalk, out of the doorway), at the design's own place in
// the realm's band, its modules' variants picked by the world's seed. Built once per tile set (its pictures are the block
// pictures' layers: a plate's laid a picture a cell, a fill's a picture a block, repeating), drawn with
// assets/shaders/ship_hull.glsl: lit by the sun where it really is, each corner by the light in the cell it looks into (a
// lamp's glow through a window or the open doorway reaches it), glowing parts unlit.
//   moving parts  gear, ramps and lifts (the model's movers): landed (ground under any of their probes: the ramp's foot,
//                 a leg's pad) they let down, gear first and then the ramp; with none (in space) they stow, over a second
//                 or so. Landing itself comes with free flight; this is the state it will drive.
//   the plumes    the drive's flames behind the thruster drums, added to what's behind them (the translucent pass): a soft
//                 idle burn once the drive is mended, full while the ship is under way, none while it's burnt out
//   far off       past the model's farFrom blocks, its silhouette alone (the masses, a few hundred triangles)
//   the glass     a module's own windows (gen/module_shape.h: a module drawn as one mesh inside and out), drawn blended
//                 over what's behind them from either side, a faint tint and a sheen; the faces inside a module are lit by
//                 its room (the light in the cell they look into, past the module's own light-tight cells)
// What it costs: one draw for the body and one a moving part, one for the plumes; the light under its corners is looked up
// again twice a second and uploaded only when it changed.
#include "render/hull_layer.h"
#include "sim/ship_lift.h"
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
#include "sim/ship_fly.h"
#include "world/world.h"

namespace dq {
namespace {

struct HV { float x, y, z, u, v, layer, shade; u8 col[4]; u8 light[2], pad[2]; };   // 36 bytes
// a mesh, its vertices, the cell each takes its light from and the way on past it (a face inside a module looks into its
// room; where the cell it looks into is one of the module's light-tight cells, the light is the next one's on)
struct Part { Mesh mesh; std::vector<HV> v; std::vector<ivec3> c, d; };

class HullLayer : public RenderLayer {
public:
  explicit HullLayer(App* a) : app(a) {}
  const char* name() const override { return "ship hull"; }
  int order() const override { return 110; }
  bool anyRealm() const override { return true; }   // (a portal's window into the ship's realm: its rooms' outside and modules)
  void update(GameSession& s, double dt) override {
    if (!model) return;
    deploy = std::clamp(deploy + (landed ? 1.f : -1.f) * (float)dt / 2.2f, 0.f, 1.f);
    rampDep = std::clamp(rampDep + (landed && rampOpen ? 1.f : -1.f) * (float)dt / 2.2f, 0.f, 1.f);   // (a hatch's ramp: at its button)
    plume += (burn - plume) * std::min(1.f, (float)dt * 6.f);
    plumeLen += (burnLen - plumeLen) * std::min(1.f, (float)dt * 6.f);
    clock += dt;
  }
  void drawOpaque(GameSession& s, const FrameCtx& f) override {
    visible = false;
    if (!s.player) { model = nullptr; return; }
    // aboard: round its rooms where they are; in a world the ship flies in or stands on: at its pose there (sim/ship_fly.h).
    // The realm the frame looks into: the player's own, or a portal window's (a waystone's gate aboard, or onto the land
    // where the ship stands)
    const ShipPose pose = shipPoseDrawn(*s.level, nowSeconds());
    ShipXform X;
    const int realm = f.cam.realm;
    const bool flownIn = realm != REALM_SHIP && shipOuterXform(*s.level, X, &pose);
    const bool parked = !flownIn && realm != REALM_SHIP && shipParkedOverXform(*s.level, X, &pose);
    const bool aboard = realm == REALM_SHIP, outside = !aboard && (flownIn || parked) && X.realm == realm;
    haze = vec4(0);
    if (outside && parked) {   // hanging over the planet, seen from below through its air: the sky's own colour over it,
      // thicker the more air lies between (the eye low and the hull far), none once the eye is out of the air
      // (the open-space reference's far ships and stations fading into the haze of a planet's sky)
      const SkyEnv& E = currentSkyEnv();
      const double eyeAlt = f.cam.pos.y - (dimBase(DIM_OVERWORLD) + SEA_LEVEL), dist = glm::length(X.p - f.cam.pos);
      const float inAir = 1.f - glm::smoothstep(120.f, 450.f, (float)eyeAlt);
      const float a = inAir * std::clamp((float)dist / 500.f, 0.f, 1.f) * 0.72f;
      haze = vec4(glm::mix(E.horizon, E.zenith, 0.55f), a);
    }
    if (!aboard && !outside) { if (f.portalDepth == 0) model = nullptr; return; }
    if (frameNo++ % 60 == 0 || design.empty()) {   // (the rule shipAssembly shows another assembly's outside: a showcase of parts on the test pad)
      design = shipDesignOf(*s.level);
      const json& rules = s.level->info.rules;
      if (rules.is_object() && rules.contains("shipAssembly") && rules["shipAssembly"].is_string()) design = rules["shipAssembly"].get<std::string>();
    }
    if (frameNo % 60 == 1 || cuts.is_null()) cuts = shipCutsOf(*s.level);   // (the record's cuts: the ship as built and refitted)
    const hull::Model* M = hull::shipHullFor(*s.level);   // (as it stands: its record's assembly, or the builder's preview)
    if (!M) { model = nullptr; return; }
    if (failed || (!shader.ok() && !shader.load("ship_hull.glsl", "ship_hull.glsl"))) { failed = true; return; }
    const TileSet& ts = app->tiles;
    const std::string stamp = ts.packName + "#" + std::to_string(ts.count);
    if (M != model || stamp != tilesStamp) { model = M; tilesStamp = stamp; build(ts); lightAt = 0; }
    World& w = s.level->world(REALM_SHIP);   // (its own cells' light, wherever it's seen from)
    const int base = dimBase(DIM_OVERWORLD);
    if (frameNo >= lightAt) { lightAt = frameNo + 30; relight(w, base); landed = pose.mode == FlyMode::Orbit ? groundUnder(w, base) : pose.gear > 0.5f; rampOpen = shipRampOpen(*s.level); }
    // the plumes: full under way and in the pulse drive, with the thrust in flight, an idle burn once the drive's mended
    // the drive shows its thrust (sim/ship_flight.h ShipPose::thr): a faint idle glow coasting, the flame's length and
    // light with the thrust, a long flare boosting and in the pulse drive; out landed, docked or powered down
    const bool flying = pose.mode == FlyMode::Air || pose.mode == FlyMode::Space;
    const bool powered = shipPowered(*s.level) && shipDriveMended(*s.level);
    if (shipInTransit(*s.level)) { burn = 1.f; burnLen = 1.f; }
    else if (flying && powered && pose.phase != FlyPhase::Takeoff && pose.phase != FlyPhase::Landing && pose.phase != FlyPhase::Docking) {
      const float t = std::max(0.f, pose.thr);
      burn = 0.12f + 0.88f * std::min(1.f, t) + 0.5f * std::max(0.f, t - 1.f);
      burnLen = 0.12f + 0.88f * std::min(1.f, t) + 0.9f * std::max(0.f, t - 1.f);
    } else { burn = 0; burnLen = 0.1f; }
    rel = f.cam.rel(glm::dvec3(0, base, 0));
    place = glm::translate(mat4(1), rel);
    vec3 mid = (M->lo + M->hi) * 0.5f;
    if (outside) {   // ship realm -> the world: (band-local + base - anchor), turned, at the pose
      place = glm::translate(mat4(1), vec3(X.p - f.cam.origin)) * mat4(glm::mat3(X.R)) * glm::translate(mat4(1), vec3(glm::dvec3(0, base, 0) - X.anchor));
      mid = vec3(X.toOuter(glm::dvec3(mid) + glm::dvec3(0, base, 0)) - f.cam.origin);
    } else mid += rel;
    if (!f.cam.frustum.sphere(mid, glm::length(M->hi - M->lo) * 0.5f + 8.f)) return;
    if (frameNo % 15 == 0 || pose.mode != FlyMode::Landed) fitLegs(*s.level, *M, pose);
    visible = true;
    farView = glm::length(mid) > M->farFrom;
    drawModel(f, place);
  }
  // the title's view (render/hull_layer.h ShipHullPicture): the same model drawn with no world open, at m
  void drawStandalone(const hull::Model& M, const FrameCtx& f, const mat4& m, float burnK, double dt, float deployK = 0) {
    if (failed || (!shader.ok() && !shader.load("ship_hull.glsl", "ship_hull.glsl"))) { failed = true; return; }
    const TileSet& ts = app->tiles;
    const std::string stamp = ts.packName + "#" + std::to_string(ts.count);
    if (&M != model || stamp != tilesStamp) { model = &M; tilesStamp = stamp; build(ts); }   // (its corners lit as under the open sky: build's)
    deploy = deployK; rampDep = deployK; burn = burnK; plume = burnK; burnLen = plumeLen = 1; farView = false; visible = true; clock += dt;
    drawModel(f, m);
    drawModelClear(f, m);
  }
  // the body and its moving parts (or far off its silhouette) at m
  vec4 haze{0};   // (the air between the eye and the hull, when it hangs over the planet: drawModel)
  void drawModel(const FrameCtx& f, const mat4& m) {
    const hull::Model* M = model;
    setup(f);
    shader.set("uAirHaze", haze);
    GLboolean cull = glIsEnabled(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST); glDepthMask(GL_TRUE); glEnable(GL_CULL_FACE); glCullFace(GL_BACK);
    shader.set("uModel", m); shader.set("uPlume", 0.f);
    shader.set("uLeg", vec3(0)); shader.set("uRampA", vec4(0)); shader.set("uRampB", vec4(0)); shader.set("uLegPlane", legPlane);
    if (farView) farMesh.mesh.draw();
    else {
      body.mesh.draw();
      for (size_t i = 0; i < movers.size() && i < M->movers.size(); i++) {
        if (!movers[i]->mesh.indexCount()) continue;
        const std::string& n = M->movers[i].name;
        const bool liftPart = n == "lift" || n == "lift_rams";   // (the lift follows a ride: sim/ship_lift.h)
        const bool rampPart = n == "ramp";
        const float dp = liftPart && shipLiftAt() >= 0.f ? 0.35f + 0.65f * (1.f - shipLiftAt()) : rampPart ? std::min(deploy, rampDep) : deploy;
        shader.set("uModel", m * hull::Model::moverMatrix(M->movers[i], dp));
        // the gear and the ramp let down to the land as it lies under them (landed on uneven ground: legReach)
        const bool gear = n.find("leg") != std::string::npos || n.find("gear") != std::string::npos || n.find("wheel") != std::string::npos || n.find("skid") != std::string::npos;
        const float k = std::clamp(((rampPart ? std::min(deploy, rampDep) : deploy) - 0.6f) / 0.4f, 0.f, 1.f) * legOn;
        shader.set("uLeg", gear ? vec3(legKeel, legFoot, k) : vec3(0));
        shader.set("uRampA", n == "ramp" && k > 0 ? vec4(M->hinge, rampReach) : vec4(0));
        { const vec3 rd = glm::length(M->rampDir) > 0.5f ? M->rampDir : vec3((float)M->rampSide, 0, 0);
          shader.set("uRampB", n == "ramp" && k > 0 ? vec4(rd, rampDelta * k) : vec4(0)); }
        movers[i]->mesh.draw();
      }
      shader.set("uLeg", vec3(0)); shader.set("uRampA", vec4(0)); shader.set("uRampB", vec4(0));
    }
    if (!cull) glDisable(GL_CULL_FACE);
  }
  void drawTranslucent(GameSession& s, const FrameCtx& f) override {
    if (!visible || !model || farView) return;
    drawModelClear(f, place);
  }
  // what's drawn over what's behind it at m: the modules' glass, then the plumes
  void drawModelClear(const FrameCtx& f, const mat4& m) {
    const bool panes = glass.mesh.indexCount() > 0, flames = plume >= 0.02f && plumes.mesh.indexCount() > 0;
    if (!panes && !flames) return;
    setup(f);
    GLboolean cull = glIsEnabled(GL_CULL_FACE);
    glDisable(GL_CULL_FACE); glEnable(GL_DEPTH_TEST); glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    shader.set("uModel", m);
    if (panes) {   // the modules' own windows: seen through from both sides, a faint tint and sheen
      glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
      shader.set("uPlume", 0.f); shader.set("uGlass", 1.f);
      glass.mesh.draw();
      shader.set("uGlass", 0.f);
    }
    if (flames) {
      glBlendFunc(GL_ONE, GL_ONE);
      const float flicker = 0.9f + 0.06f * std::sin((float)clock * 31.f) + 0.04f * std::sin((float)clock * 13.f + 1.7f);
      shader.set("uPlume", plume * flicker); shader.set("uPlumeLen", std::max(0.05f, plumeLen * (0.96f + 0.04f * std::sin((float)clock * 23.f))));
      plumes.mesh.draw();
      shader.set("uPlume", 0.f);
    }
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_TRUE);
    if (cull) glEnable(GL_CULL_FACE);
  }
private:
  // landed on a world (sim/ship_fly.h): the land under the legs as a plane in the model's own space (y = a + b x + c z), the
  // keel and the feet's height, and how much the ramp's foot moves to meet the land under it
  vec3 legPlane{0}; float legKeel = 0, legFoot = 0, legOn = 0, rampReach = 0, rampDelta = 0;
  void fitLegs(Level& lv, const hull::Model& M, const ShipPose& pose) {
    legOn = 0; rampDelta = 0;
    if (pose.mode != FlyMode::Landed) return;
    const ShipFootprint fp = shipFootprint(lv);
    const double base = dimBase(DIM_OVERWORLD);
    legFoot = (float)(fp.anchor.y - base);                 // (the model's y of the feet: the design's band-local)
    legKeel = legFoot + 1.4f;                               // (the struts' tops, about the keel)
    double sx = 0, sz = 0, sxx = 0, szz = 0, sxz = 0, sh = 0, sxh = 0, szh = 0; int n = 0;
    for (int iz = -1; iz <= 1; iz++) for (int ix = -1; ix <= 1; ix++) {
      const glm::dvec3 q = fp.anchor + glm::dvec3(ix * fp.legX, 0, iz * fp.legZ);
      double oy = 0, gy = 0;
      if (!shipOuterGroundAt(lv, q, oy, gy)) continue;
      const double x = q.x, z = q.z, h = std::clamp(gy - oy, -2.5, 2.5) + legFoot;   // (the land there, in the model's y)
      sx += x; sz += z; sxx += x * x; szz += z * z; sxz += x * z; sh += h; sxh += x * h; szh += z * h; n++;
    }
    if (n < 6) return;
    // least squares: h = a + b x + c z
    const double mx = sx / n, mz = sz / n, mh = sh / n;
    const double cxx = sxx / n - mx * mx, czz = szz / n - mz * mz, cxz = sxz / n - mx * mz, cxh = sxh / n - mx * mh, czh = szh / n - mz * mh;
    const double det = cxx * czz - cxz * cxz;
    double b = 0, c = 0;
    if (std::fabs(det) > 1e-9) { b = (cxh * czz - czh * cxz) / det; c = (czh * cxx - cxh * cxz) / det; }
    legPlane = vec3((float)(mh - b * mx - c * mz), (float)b, (float)c);
    legOn = 1;
    // the ramp's foot: the land under it against where the ramp's built to reach
    if (M.rampLen > 0) {
      const glm::dvec3 foot = glm::dvec3(M.rampFoot) + glm::dvec3(0, base, 0);
      double oy = 0, gy = 0;
      const vec3 rd = glm::length(M.rampDir) > 0.5f ? M.rampDir : vec3((float)M.rampSide, 0, 0);
      rampReach = std::max(0.5f, std::fabs(glm::dot(vec3(M.rampFoot.x - M.hinge.x, 0, M.rampFoot.z - M.hinge.z), rd)));
      if (shipOuterGroundAt(lv, foot, oy, gy)) rampDelta = (float)std::clamp(gy - oy, -2.5, 2.0);
    }
  }
  App* app = nullptr;
  Shader shader;
  bool failed = false, visible = false, farView = false;
  const hull::Model* model = nullptr;
  std::string design, tilesStamp;
  json cuts;   // (the ship record's module cuts)
  Part body, plumes, farMesh, glass;
  std::vector<std::unique_ptr<Part>> movers;
  u64 frameNo = 0, lightAt = 0;
  bool landed = false, rampOpen = true;
  float deploy = 0, rampDep = 0, burn = 0, plume = 0, burnLen = 1, plumeLen = 1;   // the landing: 0 in flight (all stowed), 1 landed; the plumes' burn
  double clock = 0;
  vec3 rel{0};
  mat4 place{1};   // (this frame's: the model to the camera's space, aboard or at the ship's pose)

  void setup(const FrameCtx& f) {
    shader.use();
    f.apply(shader);
    app->tileTex.bind(shader);
    // the sun: in space from wherever the star is; on a land by its height over the horizon
    const SkyEnv& e = skyOf(f);
    const float sunK = e.space ? 1.f : std::clamp((f.sunDir.y + 0.05f) / 0.25f, 0.f, 1.f) * f.daylight;
    const vec3 sunCol = e.space ? glm::mix(vec3(1), e.sysLight, 0.35f) : vec3(1);
    shader.set("uViewProj", f.cam.viewProj);
    shader.set("uCamFrac", vec3(f.cam.pos - f.cam.origin));
    shader.set("uSunK", sunK); shader.set("uSunCol", sunCol);
  }
  // is the ship landed: a solid block within a block and a half under any moving part's probe (the ramp's foot, a pad)?
  bool groundUnder(World& w, int base) const {
    if (!model) return false;
    const Registry& R = reg();
    for (const hull::Mover& m : model->movers) {
      if (!m.hasProbe) continue;
      for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) for (int dy = -2; dy <= 0; dy++) {
        const int x = (int)std::floor(m.probe.x) + dx, y = (int)std::floor(m.probe.y) + dy + base, z = (int)std::floor(m.probe.z) + dz;
        const BlockId id = w.getBlock(x, y, z);
        if (id != AIR && R.tSolid[id]) return true;
      }
    }
    return false;
  }
  void build(const TileSet& ts) {
    for (Part* p : {&body, &plumes, &farMesh, &glass}) { p->v.clear(); p->c.clear(); p->d.clear(); }
    movers.clear();
    for (size_t i = 0; i < model->movers.size(); i++) movers.push_back(std::make_unique<Part>());
    std::vector<int> layer((size_t)hull::hullMaterialCount(), -1);
    std::vector<bool> room((size_t)hull::hullMaterialCount(), false);   // (a room's own pictures: its faces lit by its lamps as its props are)
    for (int i = 0; i < hull::hullMaterialCount(); i++) {
      layer[i] = -1;
      if (const char* t = hull::matTile(i)) {
        auto it = ts.index.find(t); if (it != ts.index.end()) layer[i] = it->second;
        const std::string n(t); room[(size_t)i] = n.rfind("sk_skin", 0) == 0 || n == "sk_carbon_deck";
      }
    }
    auto add = [&](const hull::Quad& q, Part& P) {
      const vec3 n = q.normal();
      const u32 col = q.paint && (hull::matGlows(q.mat) || (q.mat < hull::hullMaterialCount() && hull::matTile(q.mat))) ? (q.paint & 0xFFFFFFu) : hull::matColour(q.mat);   // (its paint: sim/ship_paint.h)
      const bool glow = hull::matGlows(q.mat), flat = !glow && (q.mat >= layer.size() || layer[q.mat] < 0);
      for (int k = 0; k < 4; k++) {
        HV h{};
        h.x = q.p[k].x; h.y = q.p[k].y; h.z = q.p[k].z; h.u = q.uv[k].x; h.v = q.uv[k].y;
        h.layer = (float)std::max(0, q.mat < layer.size() ? layer[q.mat] : 0); h.shade = q.shade[k];
        h.col[0] = (u8)(col & 255); h.col[1] = (u8)((col >> 8) & 255); h.col[2] = (u8)((col >> 16) & 255);
        h.col[3] = glow ? 255 : flat ? 128 : q.mat < room.size() && room[q.mat] ? 26 : q.paint ? 8 : 0;   // (26: a room's face; 8: a painted plate)
        h.light[0] = 255; h.light[1] = 0;
        P.v.push_back(h);
        P.c.push_back(ivec3(glm::floor(q.p[k] + n * 0.45f)));   // (the cell its face looks into)
        const vec3 a = glm::abs(n);
        P.d.push_back(a.x >= a.y && a.x >= a.z ? ivec3(n.x > 0 ? 1 : -1, 0, 0) : a.y >= a.z ? ivec3(0, n.y > 0 ? 1 : -1, 0) : ivec3(0, 0, n.z > 0 ? 1 : -1));
      }
    };
    for (const hull::Quad& q : model->quads) {
      if (q.part == hull::P_PLUME) add(q, plumes);
      else if (hull::matGlass(q.mat)) add(q, glass);
      else if (q.part >= hull::P_MOVER && (size_t)(q.part - hull::P_MOVER) < movers.size()) add(q, *movers[(size_t)(q.part - hull::P_MOVER)]);
      else add(q, body);
    }
    for (HV& h : plumes.v) {   // (each plume corner keeps its root's z in u: the shader stretches it from there by the thrust)
      float rz = h.z;
      for (const HV& o : plumes.v) if ((o.x - h.x) * (o.x - h.x) + (o.y - h.y) * (o.y - h.y) < 9.f) rz = std::min(rz, o.z);
      h.u = rz;
    }
    for (const hull::Quad& q : model->far) add(q, farMesh);
    const std::vector<VertexAttrib> at = {{0, 3, GL_FLOAT, GL_FALSE, false, 0}, {1, 2, GL_FLOAT, GL_FALSE, false, 12}, {2, 1, GL_FLOAT, GL_FALSE, false, 20},
                                          {3, 1, GL_FLOAT, GL_FALSE, false, 24}, {4, 4, GL_UNSIGNED_BYTE, GL_TRUE, false, 28}, {5, 2, GL_UNSIGNED_BYTE, GL_TRUE, false, 32}};
    auto upload = [&](Part& P) { P.mesh.setup(sizeof(HV), at); if (!P.v.empty()) P.mesh.uploadQuads(P.v.data(), P.v.size() * sizeof(HV), P.v.size() / 4); };
    upload(body); upload(plumes); upload(farMesh); upload(glass);
    for (auto& m : movers) upload(*m);
  }
  // the light under each corner, looked up again; uploaded when it changed (a moving part takes the light where it's built;
  // a corner looking into a light-tight cell takes the light a cell or two on past it)
  void relight(World& w, int base) {
    const Registry& R = reg();
    auto pass = [&](Part& P) {
      bool changed = false;
      for (size_t i = 0; i < P.v.size(); i++) {
        ivec3 c = P.c[i];
        for (int k = 0; k < 2; k++) { const BlockId b = w.getBlock(c.x, c.y + base, c.z); if (b == AIR || !R.tOpaque[b]) break; c += P.d[i]; }
        const u8 l = w.getLight(c.x, c.y + base, c.z);
        const u8 sky = (u8)((l >> 4) * 17), blk = (u8)((l & 15) * 17);
        if (P.v[i].light[0] != sky || P.v[i].light[1] != blk) { P.v[i].light[0] = sky; P.v[i].light[1] = blk; changed = true; }
      }
      if (changed && !P.v.empty()) P.mesh.uploadQuads(P.v.data(), P.v.size() * sizeof(HV), P.v.size() / 4);
    };
    pass(body); pass(farMesh); pass(glass);
    for (auto& m : movers) pass(*m);
  }
};

}  // namespace

void registerHullLayer() { registerRenderLayer([](GameSession& s) { return std::make_shared<HullLayer>(&s.app); }); }

struct ShipHullPicture::Impl { HullLayer layer; explicit Impl(App* a) : layer(a) {} };
ShipHullPicture::ShipHullPicture(App& a) : impl_(std::make_unique<Impl>(&a)) {}
ShipHullPicture::~ShipHullPicture() = default;
void ShipHullPicture::draw(const hull::Model& M, const FrameCtx& f, const mat4& model, float burn, double dt, float deploy, vec4 haze) { impl_->layer.haze = haze; impl_->layer.drawStandalone(M, f, model, burn, dt, deploy); impl_->layer.haze = vec4(0); }

} // namespace dq
