// render/menu_scene.cpp — the title screen's view (see menu_scene.h).
//
// The view's frame. Each frame the sky is the ship's sky in orbit (render/sky.h orbitSkyEnv) turned with a SkyTurn: the eye
// where the view is in the system and the turn from the sky's frame to the view's. Its basis B is chosen once, when the view
// starts, by a short search over where the eye sits and which way it looks, scoring each by what the real system puts in the
// picture there: the world's edge lit across the foot of the screen, the sun just off to the side (not in the picture), a
// neighbour or a moon in the open sky clear of the logo and the menu, and for a hull its near side lit. Then:
//   on a world   B is fixed in the system's frame (the eye a little way out over the day side): the world turns below at its
//                own rate, the sun and the stars stay put
//   ship/station B is fixed in the frame of the land below (a ship and a station both keep station over the landing ground):
//                the world below and the hull hold still while the sun and the other bodies go slowly round
#include "render/menu_scene.h"
#include "render/sky.h"
#include "render/sky_bodies.h"
#include "render/frame.h"
#include "render/gl.h"
#include "assets/ship_hull.h"
#include "assets/station_hull.h"
#include "assets/tileset.h"
#include "client/app.h"
#include "gen/ship_realm.h"
#include "gen/space_bodies.h"
#include "sim/ship_builder.h"
#include "sim/ship_modules.h"
#include "sim/station_dock.h"
#include "sim/station_kind.h"
#include "sim/system_model.h"
#include "world/dims.h"

namespace dq {

using glm::dvec3;
using glm::dmat3;

namespace {
constexpr double PI_D = 3.14159265358979323846;

std::string bodyName(const std::string& place) {
  if (place == "home") return "Home";
  if (const SystemModel* S = systemOfPlace(place)) { const int i = S->find(place); if (i >= 0 && !S->bodies[i].name.empty()) return S->bodies[i].name; }
  if (const BodyCard* c = bodyCard(place)) return c->name;
  return place;
}
std::string stationName(const std::string& key, i32 seed) {
  if (const StationKind* k = stationKind(key, seed)) if (!k->name.empty()) return k->name;
  return key == "waystation" ? "the Waystation" : key;
}
std::string captionOf(const MenuPlace& p) {
  if (p.kind == MenuPlace::STATION) return "Docked at " + stationName(p.station, p.info.seed);
  if (p.kind == MenuPlace::SHIP) return "Aboard your ship, above " + bodyName(p.place);
  return "Above " + bodyName(p.place);
}

// a ship's assembly from the save's record (sim/ship_builder.cpp shipAssemblyOf, without the world open)
bool shipAssemblyOfInfo(const LevelInfo& info, ShipAssembly& out) {
  const json rec = info.data.is_object() && info.data.contains("ship") && info.data["ship"].is_object() ? info.data["ship"] : json::object();
  if (rec.contains("assembly") && shipAssemblyFromJson(rec["assembly"], out)) return true;
  if (info.rules.is_object() && info.rules.contains("shipAssembly") && info.rules["shipAssembly"].is_string() && shipAssembly(info.rules["shipAssembly"].get<std::string>(), info.seed, out)) return true;
  std::string design = rec.value("design", std::string());
  if (design.empty() || design == "custom") design = chooseShipDesign(info.rules.is_object() ? info.rules.value("shipDesign", std::string("random")) : std::string("random"), info.seed);
  const json cuts = rec.contains("cuts") && rec["cuts"].is_object() ? rec["cuts"] : shipCutsFor(design, info.seed);
  return shipAssembly(design, info.seed, out, cuts);
}

struct HV { float x, y, z, u, v, layer, shade; u8 col[4]; u8 light[2], pad[2]; };   // (render/station_layer.cpp's)

}  // namespace

// ---- where ------------------------------------------------------------------------------------------------------------
MenuPlace menuPlaceNamed(const std::string& what, const LevelInfo& info) {
  MenuPlace p; p.info = info;
  setGalaxySeed(info.seed);
  if (what == "ship" || what.rfind("ship:", 0) == 0) { p.kind = MenuPlace::SHIP; p.place = what.size() > 5 ? what.substr(5) : "home"; }
  else if (what == "station" || stationKind(what, info.seed)) {
    p.kind = MenuPlace::STATION; p.station = what == "station" ? "waystation" : what;
    const StationKind* k = stationKind(p.station, info.seed);
    p.place = k && !k->world.empty() ? k->world : "home";
  } else p.place = what.empty() ? "home" : what;
  p.caption = captionOf(p);
  return p;
}

MenuPlace lastMenuPlace(const fs::path& savesDir, const std::string& playerName) {
  fs::path best; i64 bestT = -1; json bestJ;
  std::error_code ec;
  for (auto& e : fs::directory_iterator(savesDir, ec)) {
    if (!e.is_directory() || !fs::exists(e.path() / "level.json")) continue;
    auto j = readJson(e.path() / "level.json");
    if (!j || !j->is_object()) continue;
    const i64 t = j->value("lastPlayed", (i64)0);
    if (t > bestT) { bestT = t; best = e.path(); bestJ = *j; }
  }
  LevelInfo info;
  if (best.empty()) { MenuPlace p = menuPlaceNamed("home", info); return p; }
  info.fromJson(bestJ);
  setGalaxySeed(info.seed);
  setFarLandVersions(farLandFor(info, best));
  int realm = REALM_MAIN;
  if (auto pj = readJson(best / "players" / (playerName + ".json")); pj && pj->is_object()) realm = pj->value("realm", (int)REALM_MAIN);
  std::string what = "home";
  if (realm == REALM_SHIP) {
    std::string st; DockPose pose;
    if (shipStationPose(info, st, pose)) what = st;   // (docked, or on the way in: the station)
    else {
      const json& sr = info.data.is_object() && info.data.contains("ship") ? info.data["ship"] : json();
      what = "ship:" + (sr.is_object() ? sr.value("orbit", std::string("home")) : std::string("home"));
    }
  } else if (isStationRealm(realm)) {
    what = stationKeyOfRealm(realm);
    if (what.empty()) what = "station";
  } else if (const BodyCard* b = bodyOfRealm(realm)) what = b->key;
  MenuPlace p = menuPlaceNamed(what, info);
  p.fromSave = true; p.world = info.name;
  return p;
}

// ---- the view -----------------------------------------------------------------------------------------------------------
struct MenuScene::Impl {
  SkyRenderer sky; bool skyOk = false;
  Shader hullShader; bool hullFailed = false;
  struct Built { Mesh body; const hull::Model* model = nullptr; std::string stamp; vec3 lo{0}, hi{0}; };
  Built hullMesh;
  // the chosen view
  dmat3 B{1};                  // WORLD: system -> view; SHIP/STATION: the land's sky -> view
  dvec3 eyeOff{0};             // WORLD: the eye from the world's centre (system units)
  dvec3 camLand{0};            // SHIP/STATION: the eye in the land's sky (radii, from the world's centre)
  float pitch = -0.12f;
  const StationKind* station = nullptr;
  const hull::Model* hullModel = nullptr;
  vec3 hullAt{0}; float hullYaw = 0; float hullR = 1;   // SHIP: where the hull hangs in the view, turned
  mat3 stationAxes{1};         // STATION: its axes in the view
  double clock = 0;
  float hfovTan = 1, vfovTan = 0.5f;

  SkyTurn turnAt(const MenuPlace& p) const {
    SkyTurn t;
    dvec3 C; dmat3 M; double R = 0.02;
    if (!placeSkyFrame(p.info, p.place, C, M, R)) return t;
    if (p.kind == MenuPlace::WORLD) { t.eye = C + eyeOff; t.frame = B * glm::transpose(M); }
    else { t.eye = C + glm::transpose(M) * camLand * R; t.frame = B; }
    return t;
  }
  // a direction in the view onto the screen (-1..1 across and up; false: behind)
  bool toScreen(vec3 d, vec2& s) const {
    const float cp = std::cos(pitch), sp = std::sin(pitch);
    const float cx = d.x, cy = d.y * cp + d.z * sp, cz = d.y * sp - d.z * cp;   // (right, up, ahead: the view pitched by `pitch`)
    if (cz <= 0.02f) return false;
    s = vec2(cx / cz / hfovTan, cy / cz / vfovTan);
    return true;
  }
  float score(const MenuPlace& p, const SkyTurn& t) const {
    const SkyEnv e = orbitSkyEnv(p.info, p.place, &t);
    float sc = 0;
    const vec3 sun = glm::normalize(e.sunDir), below = glm::normalize(e.globeDir);
    const float d = std::max(1.01f, e.globeDist);
    // the sun: not in the picture; off to one side and up it lights the edge and the hull
    vec2 s;
    if (toScreen(sun, s) && std::fabs(s.x) < 1.15f && std::fabs(s.y) < 1.15f) sc -= 3.f;
    else if (sun.z > -0.45f && sun.y > -0.25f) sc += 0.4f;
    // the world's edge ahead, lit
    vec3 h = vec3(0, std::sin(pitch), -std::cos(pitch)); h -= below * glm::dot(h, below);
    if (glm::length(h) > 1e-4f) {
      h = glm::normalize(h);
      const vec3 m = -below * (1.f / d) + h * std::sqrt(std::max(0.f, 1.f - 1.f / (d * d)));
      sc += std::clamp(glm::dot(m, sun), -0.6f, 0.6f) * 2.5f;
    }
    // a neighbour or a moon in the open sky, clear of the logo (top middle) and the menu (low left); at a station a ringed
    // body of the system, where it really is, may stand behind the logo instead (the view turned to put it there)
    float best = 0, ringed = 0;
    const float hide = std::asin(std::min(1.f, 1.f / d));
    for (const SkyGlobe& g : e.globes) {
      if (!toScreen(g.dir, s)) continue;
      if (std::acos(std::clamp(glm::dot(glm::normalize(g.dir), below), -1.f, 1.f)) < hide + g.angRadius) continue;   // (behind the world)
      if (std::fabs(s.x) > 1.05f || std::fabs(s.y) > 1.05f) continue;
      if (p.kind == MenuPlace::STATION && g.look && g.look->rings) {
        const float k = 1.f - std::hypot(s.x / 0.45f, (s.y - 0.74f) / 0.22f);
        if (k > 0) { ringed = std::max(ringed, k * (0.5f + 0.5f * g.lit)); continue; }
      }
      if (s.y > 0.35f && std::fabs(s.x) < 0.55f) { sc -= 5.f; continue; }   // (behind the logo: not there)
      if (s.x < -0.85f || s.x > 0.9f || s.y < -0.35f || s.y > 0.8f) continue;
      if (s.x < -0.5f && s.y < 0.05f) continue;               // (the menu)
      const float deg = std::min(3.f, g.angRadius * 57.3f);
      best = std::max(best, (0.35f + deg) * (0.4f + 0.6f * g.lit));
    }
    sc += best * 1.5f + ringed * 6.f;
    // a hull's near side lit
    if (p.kind != MenuPlace::WORLD) sc += std::clamp(sun.z + 0.4f * sun.y, -0.5f, 1.f);
    if (station) {   // (the station's mouth toward the camera a little)
      const vec3 mouth = stationAxes * vec3(0, 0, -1);
      sc += 0.6f * glm::dot(mouth, -glm::normalize(hullAt));
    }
    return sc;
  }
  static dmat3 basis(dvec3 U, dvec3 F) {   // rows: right, up, back (the view's x, y, z)
    U = glm::normalize(U); F = glm::normalize(F - U * glm::dot(F, U));
    const dvec3 Rt = glm::normalize(glm::cross(F, U));
    return glm::transpose(dmat3(Rt, U, -F));
  }
  static dvec3 perp(dvec3 v) { dvec3 a = std::fabs(v.z) < 0.9 ? dvec3(0, 0, 1) : dvec3(1, 0, 0); return glm::normalize(glm::cross(v, a)); }

  void choose(const MenuPlace& p) {
    station = nullptr; hullModel = nullptr;
    dvec3 C; dmat3 M; double R = 0.02;
    if (!placeSkyFrame(p.info, p.place, C, M, R)) { B = dmat3(1); eyeOff = dvec3(0, 0, 0.05); return; }
    const dvec3 sunSys = glm::normalize(-C);
    float bestS = -1e9f;
    if (p.kind == MenuPlace::WORLD) {
      pitch = -0.15f;
      const double d = 1.12;
      const dvec3 a1 = perp(sunSys), a2 = glm::cross(sunSys, a1);
      for (double tilt : {0.65, 1.0}) for (int k = 0; k < 8; k++) {
        const double ph = k * PI_D / 4;
        const dvec3 n = glm::normalize(sunSys * std::cos(tilt) + (a1 * std::cos(ph) + a2 * std::sin(ph)) * std::sin(tilt));
        const dvec3 h0 = perp(n), h1 = glm::cross(n, h0);
        for (int j = 0; j < 24; j++) {
          const double be = j * PI_D / 12;
          const dmat3 b = basis(n, h0 * std::cos(be) + h1 * std::sin(be));
          const dmat3 keepB = B; const dvec3 keepE = eyeOff;
          B = b; eyeOff = n * d * R;
          const float s = score(p, turnAt(p));
          if (s > bestS) bestS = s; else { B = keepB; eyeOff = keepE; }
        }
      }
      return;
    }
    // ship and station: the eye where the hull is, in the land's sky
    dvec3 at(0.104, -0.966, 0.19);   // (the ship's place: the world's centre this way from it, render/sky.cpp)
    double dist = 1.16;
    vec3 size(30);
    if (p.kind == MenuPlace::STATION) {
      station = stationKind(p.station, (i32)p.info.seed);
      if (station) {
        const dvec3 sl = dvec3(0, 1, 0) + dvec3(station->skyDir) * STATION_ALT;   // (sim/station_kind.cpp stationPosition)
        at = -glm::normalize(sl); dist = glm::length(sl);
        hullModel = hull::stationHull(*station);
        const hull::StationShape S = hull::stationShape(*station);
        size = vec3(S.radius * 2);
      }
      pitch = -0.2f;
    } else {
      ShipAssembly sa;
      if (shipAssemblyOfInfo(p.info, sa)) hullModel = hull::shipHullOf(sa);
      if (hullModel) size = hullModel->hi - hullModel->lo;
      pitch = -0.13f;
    }
    hullR = std::max(8.f, glm::length(size) * 0.5f);
    const double Db = (p.kind == MenuPlace::STATION ? 2.5 : 2.35) * hullR;   // (blocks from the eye)
    hullAt = vec3(Db * 0.36, -Db * (p.kind == MenuPlace::STATION ? 0.1 : 0.12), -Db);
    const dvec3 U = -glm::normalize(at);
    const dvec3 sunLand = M * sunSys;
    const dvec3 h0 = glm::length(sunLand - U * glm::dot(sunLand, U)) > 1e-3 ? glm::normalize(sunLand - U * glm::dot(sunLand, U)) : perp(U), h1 = glm::cross(U, h0);
    const double blockToRadii = STATION_UNITS_PER_BLOCK / std::max(1e-9, R);
    for (int j = 0; j < 36; j++) {
      const double be = j * PI_D / 18;
      const dmat3 b = basis(U, h0 * std::cos(be) + h1 * std::sin(be));
      const dmat3 keepB = B; const dvec3 keepC = camLand; const mat3 keepA = stationAxes; const float keepY = hullYaw;
      B = b;
      // the hull at hullAt in the view: the eye that far back from it (in the land's sky, blocks to radii)
      camLand = -at * dist - glm::transpose(b) * dvec3(hullAt) * blockToRadii;
      stationAxes = mat3(b);   // (the station lies square to the land's sky: its axes are the land's)
      hullYaw = (float)(2.1 + 0.5 * std::sin(be * 3));
      const float s = score(p, turnAt(p));
      if (s > bestS) bestS = s; else { B = keepB; camLand = keepC; stationAxes = keepA; hullYaw = keepY; }
    }
    if (p.kind == MenuPlace::STATION) {   // (said in the log: whether the system's ringed body stands behind the logo here)
      const SkyTurn t = turnAt(p); const SkyEnv ev = orbitSkyEnv(p.info, p.place, &t);
      std::string where = "none in the picture";
      for (const SkyGlobe& g : ev.globes) {
        if (!g.look || !g.look->rings) continue;
        vec2 sc2;
        const float elev = std::asin(std::clamp(glm::normalize(g.dir).y, -1.f, 1.f)) * 57.3f;   // (over the station's level: the view's up is the land's)
        if (toScreen(g.dir, sc2) && std::fabs(sc2.x) < 1 && std::fabs(sc2.y) < 1) where = strFormat("at %.2f, %.2f (%.1f degrees across, %.0f up)", sc2.x, sc2.y, g.angRadius * 114.6f, elev);
        else where = strFormat("out of the picture (%.0f degrees up: the view can't turn to it under the logo)", elev);
      }
      DQ_LOG("menu scene: at the station, the ringed body %s", where.c_str());
    }
  }

  void buildHull(App& a) {
    if (!hullModel) return;
    const TileSet& ts = a.tiles;
    const std::string stamp = ts.packName + "#" + std::to_string(ts.count);
    if (hullMesh.model == hullModel && hullMesh.stamp == stamp) return;
    hullMesh.model = hullModel; hullMesh.stamp = stamp;
    std::vector<int> layer((size_t)std::max<int>(hull::M_COUNT, hull::hullMaterialCount()), -1);
    for (int i = 0; i < (int)layer.size(); i++)
      if (const char* t = hull::matTile(i)) { auto it = ts.index.find(t); if (it != ts.index.end()) layer[i] = it->second; }
    std::vector<HV> vb;
    vec3 lo(1e9f), hi(-1e9f);
    for (const hull::Quad& q : hullModel->quads) {
      if (q.part == hull::P_PLUME || q.part == hull::P_SHELL) continue;   // (no flames in the still picture; the tube's walls are inside)
      const u32 col = hull::matColour(q.mat);
      const int lay = (size_t)q.mat < layer.size() ? layer[(size_t)q.mat] : -1;
      const bool glow = hull::matGlows(q.mat), flat = !glow && lay < 0;
      for (int k = 0; k < 4; k++) {
        HV h{};
        h.x = q.p[k].x; h.y = q.p[k].y; h.z = q.p[k].z; h.u = q.uv[k].x; h.v = q.uv[k].y;
        h.layer = (float)std::max(0, lay); h.shade = q.shade[k];
        h.col[0] = (u8)(col & 255); h.col[1] = (u8)((col >> 8) & 255); h.col[2] = (u8)((col >> 16) & 255);
        h.col[3] = glow ? 255 : flat ? 128 : 0;
        h.light[0] = 255; h.light[1] = 0;
        lo = glm::min(lo, q.p[k]); hi = glm::max(hi, q.p[k]);
        vb.push_back(h);
      }
    }
    const std::vector<VertexAttrib> at = {{0, 3, GL_FLOAT, GL_FALSE, false, 0}, {1, 2, GL_FLOAT, GL_FALSE, false, 12}, {2, 1, GL_FLOAT, GL_FALSE, false, 20},
                                          {3, 1, GL_FLOAT, GL_FALSE, false, 24}, {4, 4, GL_UNSIGNED_BYTE, GL_TRUE, false, 28}, {5, 2, GL_UNSIGNED_BYTE, GL_TRUE, false, 32}};
    hullMesh.body.setup(sizeof(HV), at);
    if (!vb.empty()) hullMesh.body.uploadQuads(vb.data(), vb.size() * sizeof(HV), vb.size() / 4);
    hullMesh.lo = lo; hullMesh.hi = hi;
  }
};

MenuScene::MenuScene() : impl_(std::make_unique<Impl>()) {}
MenuScene::~MenuScene() = default;

void MenuScene::start(const MenuPlace& p, float aspect) {
  place_ = p;
  if (place_.caption.empty()) place_.caption = captionOf(place_);
  impl_->hfovTan = std::tan(glm::radians(56.f) * 0.5f) * std::max(0.5f, aspect); impl_->vfovTan = std::tan(glm::radians(56.f) * 0.5f);
  impl_->choose(place_);
  impl_->clock = 0;
  started_ = true;
}

void MenuScene::render(App& a) {
  if (!started_) return;
  Impl& I = *impl_;
  if (!I.skyOk) { if (!I.sky.init()) return; I.skyOk = true; }
  // the save's clock runs on (the bodies move as they really do)
  I.clock += a.dt;
  LevelInfo& info = place_.info;
  info.time += a.dt;
  while (info.time >= DAY_LEN) { info.time -= DAY_LEN; info.day++; }
  int dw, dh; SDL_GL_GetDrawableSize(a.window, &dw, &dh);
  FrameCtx f;
  f.settings = &a.settings; f.time = a.time; f.width = dw; f.height = dh; f.dim = DIM_OVERWORLD; f.land = DIM_OVERWORLD;
  const float t = (float)I.clock;
  Camera& cam = f.cam;
  cam.pos = glm::dvec3(0); cam.realm = 0;
  cam.yaw = 0.035f * std::sin(t * 0.045f) + 0.012f * std::sin(t * 0.11f + 1.3f);
  cam.pitch = I.pitch + 0.018f * std::sin(t * 0.06f + 0.4f);
  cam.roll = 0.008f * std::sin(t * 0.05f);
  cam.fov = 56; cam.aspect = dh > 0 ? (float)dw / dh : 16.f / 9.f; cam.nearZ = 0.5f; cam.farZ = 8192.f;
  cam.update();
  I.hfovTan = std::tan(glm::radians(cam.fov) * 0.5f) * cam.aspect; I.vfovTan = std::tan(glm::radians(cam.fov) * 0.5f);
  const SkyTurn turn = I.turnAt(place_);
  auto env = std::make_shared<SkyEnv>(orbitSkyEnv(info, place_.place, &turn));
  if (place_.kind == MenuPlace::WORLD && env->belowLook) {   // (the world turning below at its own rate: render/sky_bodies.cpp's spin)
    double dayDays = 1;
    if (const SystemModel* S = systemOfPlace(place_.place)) { const int i = S->find(place_.place == "station" ? "home" : place_.place); if (i >= 0) dayDays = S->bodies[i].dayDays; }
    const double T = (double)info.day + info.time / DAY_LEN;
    env->belowSpin = (float)std::fmod(2 * PI_D * T / std::max(0.05, dayDays) + (env->belowLook->seed % 628) / 100.0, 2 * PI_D);
  }
  f.sky = env;
  f.sunDir = env->sunDir; f.daylight = 1; f.minLight = env->minLight;
  f.skyColor = env->zenith; f.fogColor = env->fog; f.horizonColor = env->horizon; f.fogStart = 1e6f; f.fogEnd = 2e6f;
  glViewport(0, 0, dw, dh);
  glClear(GL_DEPTH_BUFFER_BIT);
  I.sky.draw(f);
  drawSkyGlobes(f);
  // the hull: the station as it lies (square to the land's sky), or your ship turned three-quarters on, bobbing a little
  if (I.hullModel) {
    I.buildHull(a);
    if (I.hullMesh.body.indexCount() && !I.hullFailed && (I.hullShader.ok() || I.hullShader.load("station_hull.glsl", "station_hull.glsl"))) {
      const vec3 mid = (I.hullMesh.lo + I.hullMesh.hi) * 0.5f;
      mat4 model;
      if (place_.kind == MenuPlace::STATION) {
        const hull::StationShape S = hull::stationShape(*I.station);
        model = glm::translate(mat4(1), I.hullAt) * mat4(I.stationAxes) * glm::rotate(mat4(1), 0.02f * std::sin(t * 0.07f), vec3(0, 1, 0)) * glm::translate(mat4(1), -S.centre);
      } else {
        const vec3 bob(0, 0.012f * I.hullR * std::sin(t * 0.4f), 0);
        model = glm::translate(mat4(1), I.hullAt + bob) * glm::rotate(mat4(1), I.hullYaw + 0.04f * std::sin(t * 0.09f), vec3(0, 1, 0))
              * glm::rotate(mat4(1), 0.05f + 0.015f * std::sin(t * 0.23f), vec3(1, 0, 0)) * glm::rotate(mat4(1), 0.03f * std::sin(t * 0.17f), vec3(0, 0, 1))
              * glm::translate(mat4(1), -mid);
      }
      const float dc = glm::length(I.hullAt);
      GLboolean cull = glIsEnabled(GL_CULL_FACE);
      glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_TRUE); glEnable(GL_CULL_FACE); glCullFace(GL_BACK); glDisable(GL_BLEND);
      Shader& sh = I.hullShader;
      sh.use();
      f.apply(sh);
      a.tileTex.bind(sh);
      sh.set("uViewProj", cam.viewProj);
      sh.set("uCamFrac", vec3(0));
      sh.set("uSunK", 1.f); sh.set("uSunCol", glm::mix(vec3(1), env->sysLight, 0.35f));
      sh.set("uFar", 1.f); sh.set("uFarRange", vec2(std::max(0.f, dc - I.hullR * 1.5f), dc + I.hullR * 1.5f)); sh.set("uLit", 1.05f);   // (its shaded side lit by the world below: the hull reads in the picture)
      sh.set("uFog", 0.f);
      sh.set("uModel", model);
      I.hullMesh.body.draw();
      if (!cull) glDisable(GL_CULL_FACE);
    } else if (!I.hullShader.ok()) I.hullFailed = true;
  }
  glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE);
}

} // namespace dq
