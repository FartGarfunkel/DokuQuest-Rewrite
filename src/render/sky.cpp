// render/sky.cpp — see sky.h. Ports the computeEnv chain of the original (game.js base, then
// weather.js, skies.js, seamless.js, theend.js and riftarc.js) and the sky pass (renderer.js + gl.js skyFS).
#include "render/clouds.h"
#include <algorithm>
#include "gen/space_bodies.h"
#include "gen/asteroids.h"
#include "gen/derelict_realm.h"
#include "common/holiday.h"
#include "sim/endstory.h"
#include "render/sky.h"
#include "render/sky_bodies.h"
#include "render/space_backdrop.h"
#include "sim/trip_phase.h"
#include "sim/celestial.h"
#include "render/height_fog.h"
#include "sim/level.h"
#include "sim/weather.h"
#include "core/registry.h"
#include "gen/gendefs.h"
#include "gen/dimgens.h"
#include "gen/nether_painted.h"
#include "sim/station_kind.h"
#include "sim/station_dock.h"
#include "sim/ship_fly.h"
#include "sim/visitor_ships.h"
#include <glm/gtc/quaternion.hpp>

namespace dq {
double netherExactTemperature(i32 seed, int x, int z);   // gen/nether_exact.cpp

namespace {
float g_farRange = 0;
SkyEnv g_env;
inline float sat(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
inline float smooth01(float v) { v = sat(v); return v * v * (3 - 2 * v); }
vec3 rgb(u32 hex) { return vec3(((hex >> 16) & 255) / 255.f, ((hex >> 8) & 255) / 255.f, (hex & 255) / 255.f); }
vec3 mixc(vec3 a, vec3 b, float t) { return a + (b - a) * t; }
vec3 grey(vec3 c, float k) { float l = (c.x + c.y + c.z) / 3; return mixc(c, vec3(l), k); }

glm::dvec3 g_cam(0);
double g_roundRadius = 0;   // (a round home world's radius: world/cube_sphere.h; 0 flat)   // where the sky is seen from (computeSkyEnv / computeFrame set it)
// the classic Nether (gen/nether_lands.h): each land its own haze, and light enough to find your way across it
// the classic Nether's fog ramp (textures/colormap/fog/nether.png) by temperature, and each land's mean temperature
vec3 emberFogRamp(float t) {
  static const float T[10] = {0.0f, 0.1f, 0.25f, 0.35f, 0.5f, 0.6f, 0.72f, 0.8f, 0.9f, 1.0f};
  static const u32 C[10] = {0x10100F, 0x160E0D, 0x210606, 0x2C0002, 0x450500, 0x5F1A00, 0x863900, 0xA34F00, 0xC16700, 0xD67900};
  t = std::clamp(t, 0.f, 1.f);
  for (int i = 1; i < 10; i++) if (t <= T[i]) return mixc(rgb(C[i - 1]), rgb(C[i]), (t - T[i - 1]) / (T[i] - T[i - 1]));
  return rgb(C[9]);
}
float emberLandTemp(u8 land) {
  switch (land) {
    case NB_VOLCANIC: return 0.99f; case NB_CRAG: case NB_SULFUR: return 0.88f; case NB_SHELF: return 0.73f;
    case NB_CRYSTAL: case NB_CRYSTAL_PLAINS: return 0.59f; default: return 0.26f;
  }
}
void emberNetherEnv(Level& lv, SkyEnv& e, const Settings* st) {
  if (lv.info.genVersion >= 6) {
    // the classic Nether: no sky. The fog and the background are one flat colour from the fog ramp at the temperature where you
    // stand, darkened for the render distance (1 - rds) and a little for the light (fogBrightness)
    u8 a, b; float m;
    netherLandAt(lv.info.seed, lv.info.genVersion, (int)std::floor(g_cam.x), (int)std::floor(g_cam.y), (int)std::floor(g_cam.z), a, b, m);
    // terrain 7: the classic Nether's own temperature at the camera (exact and smooth); older: the land's mean
    const float t = lv.info.genVersion >= 7 ? (float)netherExactTemperature(lv.info.seed, (int)std::floor(g_cam.x), (int)std::floor(g_cam.z))
                                            : emberLandTemp(a) * m + emberLandTemp(b) * (1 - m);
    const float rd = st ? (float)std::clamp(st->renderDist, 2, 32) : 8.f;
    const float k = std::pow(1.f / (40.f - rd), 0.25f) * 0.86f;
    static vec3 eased(-1);   // the fog eases; a land's edge isn't a jump
    vec3 want = emberFogRamp(t) * k;
    // terrain 13: the newer Nether lands tint it their own fog colour (gen/nether_painted.h)
    if (const u8 bn = netherBnLand(lv.info.seed, lv.info.genVersion, (int)std::floor(g_cam.x), (int)std::floor(g_cam.z)))
      want = mixc(want, rgb(bnFogColour(bn)) * k * 0.8f, 0.55f);
    if (eased.x < 0) eased = want; else eased += (want - eased) * 0.04f;
    e.fog = e.zenith = e.horizon = eased;
    e.stars = 0; e.voidBelow = false; e.showSun = false;
    e.emberFog = a == NB_OLDWORLD || a == NB_OLD_DESERT ? 2 : 1;
    e.minLight = std::max(e.minLight, 0.15f); e.day = std::max(e.day, 0.30f);
    return;
  }
  // Crag, volcanic, sulphur, crystal, old world, shelf, crystal plains, old desert.
  // Each haze is its own colour so a flight from one land into the next is obvious.
  static const u32 FOG[NB_COUNT] = {0x6a1a12, 0x2a0a06, 0x8a8a28, 0x6a2868, 0x5a3a22, 0x3a4a58, 0x7a5888, 0x6a5030};
  static const u32 ZEN[NB_COUNT] = {0x2a0806, 0x140402, 0x3a3a10, 0x2a1028, 0x24160e, 0x141c28, 0x301828, 0x2a1c10};
  u8 a, b; float m;
  netherLandAt(lv.info.seed, lv.info.genVersion, (int)std::floor(g_cam.x), (int)std::floor(g_cam.y), (int)std::floor(g_cam.z), a, b, m);
  if (a >= NB_COUNT) a = NB_CRAG;
  if (b >= NB_COUNT) b = a;
  e.fog = mixc(rgb(FOG[b]), rgb(FOG[a]), m); e.zenith = mixc(rgb(ZEN[b]), rgb(ZEN[a]), m); e.horizon = mixc(e.fog, e.zenith, 0.35f);
  if (lv.info.genVersion >= 6) { e.fogStart = 0.14f; e.minLight = std::max(e.minLight, 0.18f); e.day = std::max(e.day, 0.30f); }
  else { e.fogStart = std::max(e.fogStart, 0.38f); e.minLight = std::max(e.minLight, 0.27f); e.day = std::max(e.day, 0.3f); }
}
// ---- the Sky Kit (sim/system_model.h): the star system's bodies over a place, where they really are ----
// every other body: a globe when it's big enough to show a face (0.4 degrees: a few pixels), else a point of light
// the world you are on (or over, in its air) as a solid globe under the horizon, at its real size from your height: drawn
// only where no land is (the land not streamed in yet on the way down, past the far land's reach), so the world under you
// never goes see-through to the sky beyond it, the reference's way (its planet is always whole under you)
void addGroundGlobe(SkyEnv& e, const SystemSkyView& V) {
  if (V.here < 0 || !V.sys) return;
  const SysBody& me = V.sys->bodies[V.here];
  double r = std::max(100.0, me.radius * SPACE_BLOCKS_PER_UNIT);
  if (me.key == "home" && g_roundRadius > 0) r = g_roundRadius;   // (a round home world: its real size)
  const double alt = std::max(2.0, g_cam.y - (dimBase(DIM_OVERWORLD) + 64.0));
  SkyGlobe g; g.dir = vec3(0, -1, 0); g.light = e.sunDir; g.pole = V.herePole; g.spin = 0; g.lit = 1; g.look = &me.look; g.ground = true;
  g.angRadius = (float)std::asin(std::clamp(r / (r + alt), 0.0, 0.99995));
  e.globes.push_back(g);
}
float roundAirK(float alt) { return smoothstepf(120.f, 450.f, alt); }   // (how far out of a round world's air: 0 in it, 1 in space)
void fillBodies(SkyEnv& e, const SystemSkyView& V, bool homeLand) {
  e.globes.clear(); e.nPlanets = 0;
  for (const SkyBody& b : V.bodies) {
    const SysBody& sb = V.sys->bodies[b.index];
    if (homeLand && sb.orbit == SysBody::HOME_MOON) continue;   // (home's own moon over home: the old moon, with its eclipses)
    if (b.angRadius >= 0.0035f) { SkyGlobe g; g.dir = b.dir; g.light = b.light; g.pole = b.pole; g.angRadius = b.angRadius; g.spin = b.spin; g.lit = b.lit; g.look = b.look; e.globes.push_back(g); }
    else if (e.nPlanets < 6) {
      const vec3 col = b.look ? glm::mix(b.look->col[0], b.look->col[2], 0.5f) * 0.5f + 0.5f : vec3(1);
      e.planet[e.nPlanets] = vec4(b.dir, 2.0f); e.planetCol[e.nPlanets] = vec4(col, 0.3f + 0.7f * b.lit); e.nPlanets++;
    }
  }
  e.sysLight = V.pal.light;
  e.starRot = glm::transpose(V.eclToSky);   // (the stars stand still in the system's frame)
  // the system's space colours (drawn in space and on airless land; a land with air keeps them for the way down from orbit)
  e.palTop = V.pal.top; e.palMid = V.pal.mid; e.palBottom = V.pal.bottom; e.sysUp = V.systemUp;
  e.sunCol = V.sunCol;
  e.spaceSys = V.sys;
  e.nSuns2 = 0;
  for (const SunSight& o : V.otherSuns) if (e.nSuns2 < 2) { e.sun2[e.nSuns2] = vec4(o.dir, o.angRadius); e.sun2Col[e.nSuns2] = o.col; e.nSuns2++; }
}
// under way (sim/trip_phase.h): the sky from where the ship really is on its way. The drive's trip: the ship turns its nose
// to where it is going over the spool-up, crosses the space between (its eye carried from the one orbit to the other, eased
// in and out, so the world ahead grows as it nears and the one behind shrinks), and turns into its new orbit over the last
// 3 s, arriving at the very sky the orbit there has. The jump: the coil charges under the old system's sky, its nose's way
// ahead; then the tunnel hides it (render/travel_fx_layer.cpp) and the drop out opens on the new system's.
glm::dmat3 slerpFrame(const glm::dmat3& a, const glm::dmat3& b, double k) {
  const glm::dquat qa = glm::quat_cast(a), qb = glm::quat_cast(b);
  return glm::mat3_cast(glm::slerp(qa, qb, std::clamp(k, 0.0, 1.0)));
}
void tripSky(const LevelInfo& info, SkyEnv& e) {
  const TripPhase P = tripPhase(info);
  e.tripAxis = vec3(0, 0, -1);
  if (!P.on()) return;
  const SystemModel* SA = systemOfPlace(P.from), *SB = systemOfPlace(P.to);
  if (P.jump || !SA || SA != SB) return;   // (the jump: the orbit's sky till the tunnel takes it)
  const SystemSkyView VA = systemSkyView(info, P.from, true), VB = systemSkyView(info, P.to, true);
  if (VA.here < 0 || VB.here < 0) return;
  const glm::dvec3 EA = VA.eye, EB = VB.eye;
  const glm::dmat3 MA = glm::dmat3(VA.eclToSky), MB = glm::dmat3(VB.eclToSky);
  glm::dvec3 f = EB - EA; const double len = glm::length(f);
  if (len < 1e-9) return;
  f /= len;
  // the way's own frame: the nose along it, the system's north as near up as it can be
  glm::dvec3 up(0, 0, 1); if (std::fabs(glm::dot(up, f)) > 0.95) up = glm::dvec3(1, 0, 0);
  up = glm::normalize(up - f * glm::dot(up, f));
  const glm::dvec3 r = glm::cross(f, up);
  const glm::dmat3 T = glm::transpose(glm::dmat3(r, up, -f));   // (rows: r, up, -f: the way ahead is the sky's -z, the ship's nose)
  auto ease = [](double x) { x = std::clamp(x, 0.0, 1.0); return 0.5 - 0.5 * std::cos(x * 3.14159265358979); };
  glm::dmat3 F;
  double s = 0;
  if (P.kind == TripPhase::CHARGE) F = slerpFrame(MA, T, ease(P.charged()));
  else {
    s = ease(P.through());
    F = P.left > 3 ? T : slerpFrame(T, MB, ease(1.0 - P.left / 3.0));
  }
  const bool nearB = s >= 0.5;
  SkyTurn turn; turn.eye = EA + (EB - EA) * s; turn.frame = F * glm::transpose(nearB ? MB : MA);
  const SystemSkyView V = systemSkyView(info, nearB ? P.to : P.from, true, e.globeDir, e.globeDist, &turn);
  e.sunDir = V.sunDir; e.sunDisc = V.sunAngRadius;
  fillBodies(e, V, false);
  e.globeDir = V.belowDir; e.globeDist = V.belowDist;
  if (V.here >= 0) {
    const SysBody& me = V.sys->bodies[V.here];
    e.belowLook = &me.look; e.belowPole = V.herePole; e.belowSpin = (float)((me.look.seed % 628) / 100.0);
  }
  e.tripAxis = vec3(glm::normalize(F * f));
}

// a land with air: its day, dusk and night colours by the sun's height
AirSkySet blendAir(const AirSky& A, float sunH) {
  const float day = smoothstepf(-0.04f, 0.28f, sunH), night = 1.f - smoothstepf(-0.3f, -0.04f, sunH), dusk = std::max(0.f, 1.f - day - night);
  auto m = [&](vec3 AirSkySet::*f) { return A.day.*f * day + A.dusk.*f * dusk + A.night.*f * night; };
  AirSkySet o;
  o.upper = m(&AirSkySet::upper); o.sky = m(&AirSkySet::sky); o.solar = m(&AirSkySet::solar); o.horizon = m(&AirSkySet::horizon);
  o.sun = m(&AirSkySet::sun); o.fog = m(&AirSkySet::fog); o.light = m(&AirSkySet::light);
  return o;
}

// game.js computeEnv (+ theend.js, riftarc.js): the land's own sky
SkyEnv baseEnv(Level& lv, int dim, int realm, const Settings* st) {
  SkyEnv e;
  float bright = st ? st->brightness : 0.35f;
  e.minLight = 0.025f + bright * 0.07f;
  WeatherSystem* W = weatherOf(lv);
  float ws = W ? W->windStrength : 0.5f;
  e.wind = !st || st->wavingPlants ? 0.45f + ws * 0.9f : 0.f;
  e.moonPhase = (int)floormod((int)(lv.info.day % 8), 8);
  if (realm == REALM_HIS) {   // riftarc.js: a bruised purple dark
    e.day = 0.3f; e.zenith = rgb(0x14041e); e.horizon = rgb(0x4a0e5a); e.fog = rgb(0x2c0838); e.fogStart = 0.35f; e.voidBelow = true;
    e.minLight = std::max(e.minLight, 0.06f); return e;
  }
  if (realm == REALM_SHIP) {   // your ship in a world's air or landed on it (sim/ship_fly.h): that world's sky and light, turned to the ship's frame
    const ShipPose sp = shipPoseDrawn(lv, nowSeconds());
    ShipXform X;
    if (shipOuterXform(lv, X, &sp) && X.realm != REALM_SHIP) {
      SkyEnv o = baseEnv(lv, dim, X.realm, st);
      const glm::mat3 Rt = glm::transpose(glm::mat3(X.R));
      o.sunDir = Rt * o.sunDir; o.moonDir = Rt * o.moonDir;   // (the hull lit from where the sun really is; render/ship_outside_layer.cpp draws the sky itself)
      return o;
    }
  }
  if (isVisitorRealm(realm)) {   // a traveller's own ship (sim/visitor_ships.h): the sky and light of the world it stands in or flies over
    const std::string owner = visitorOwnerOf(lv, realm);
    const ShipPose vp = visitorPoseDrawn(lv, owner, nowSeconds());
    ShipXform X;
    if (!owner.empty() && visitorXform(lv, owner, X, &vp) && !isVisitorRealm(X.realm)) {
      SkyEnv o = baseEnv(lv, dim, X.realm, st);
      const glm::mat3 Rt = glm::transpose(glm::mat3(X.R));
      o.sunDir = Rt * o.sunDir; o.moonDir = Rt * o.moonDir;
      return o;
    }
  }
  if (realm == REALM_SHIP || isStationRealm(realm) || isDerelictRealm(realm)) {   // your ship in orbit (sim/ship.cpp), the waystation, a derelict: black space, every star, the sun as it is, the world below
    e.day = 1; e.zenith = rgb(0x000003); e.horizon = rgb(0x02030b); e.fog = rgb(0x000000); e.fogStart = 0.92f;
    e.stars = 1; e.showSun = true; e.voidBelow = false; e.minLight = std::max(e.minLight, 0.22f);
    e.realSky = true; e.moonSize = 0;   // (every body, home's moon too, is a globe of the system model here)
    e.space = true;
    // what the ship is over (sim/ship.h): the home world, or the world it went to (the waystation is always in home orbit, a
    // far star's station over that star's first world); under way, the world it left falls away behind
    const json& sr = lv.info.data.is_object() && lv.info.data.contains("ship") ? lv.info.data["ship"] : json();
    std::string place = sr.is_object() ? sr.value("orbit", std::string("home")) : std::string("home");
    if (realm == REALM_STATION) place = "home";
    else if (isDerelictRealm(realm)) place = derelictKey(derelictSystemOfRealm(realm));   // (aboard a derelict: from where it drifts, sim/space_places.h)
    else if (realm != REALM_SHIP) { const std::string k = stationKeyOfRealm(realm); place = k.empty() ? std::string("home") : k; }
    if (realm != REALM_SHIP) if (const StationKind* sk = stationKind(stationKeyOfRealm(realm), (i32)lv.info.seed)) {   // (a station: from where it hangs, sim/station_kind.h)
      const vec3 up = vec3(0, 1, 0) + sk->skyDir * (float)STATION_ALT;   // (its world's centre is down this way, so far in its radii)
      e.globeDir = -glm::normalize(up); e.globeDist = glm::length(up);
    }
    // the ship keeps station over the landing ground below: the world under it stays put while the sun and the sky go round
    // once in its day (the land's clock: day and night sweep across the ground below)
    // your ship on its way into a station, or docked in it (sim/station_dock.h): the sky from where the ship really is on the
    // way, turned with it; the world below found from there
    SkyTurn turn; bool turned = false;
    {
      std::string dst; DockPose pose;
      if (realm == REALM_SHIP && shipStationPose(lv.info, dst, pose))
        if (const StationKind* sk = stationKind(dst, (i32)lv.info.seed)) { turned = stationSkyTurn(lv.info, *sk, pose, turn); if (turned) place = dst; }
    }
    if (!turned && realm == REALM_SHIP) {   // flown by its own helm in space (sim/ship_fly.h): from where it is, turned with it
      const ShipPose sp = shipPoseDrawn(lv, nowSeconds());
      std::string fp;
      if (shipFlightSkyTurn(lv, fp, turn, &sp)) { turned = true; place = fp; }
    }
    const SystemSkyView V = systemSkyView(lv.info, place, true, e.globeDir, e.globeDist, turned ? &turn : nullptr);
    if (turned || isSpacePlaceKey(place)) { e.globeDir = V.belowDir; e.globeDist = V.belowDist; }   // (out at an asteroid field or a derelict: its world where it really is)
    e.sunDir = V.sunDir;
    fillBodies(e, V, false);
    e.spaceGrad = true; e.gradK = 0.75f; e.sunDisc = V.sunAngRadius; e.backK = 1;
    if (V.here >= 0) {
      const SysBody& me = V.sys->bodies[V.here];
      e.belowLook = &me.look; e.belowPole = V.herePole; e.belowSpin = (float)((me.look.seed % 628) / 100.0);
    }
    // a round home world (world/cube_sphere.h): the planet itself is drawn from its own land (render/round_globe_layer.cpp),
    // not its painted picture
    if (lv.world(REALM_MAIN).sphere.chunks > 0) {   // (the world the ship is at: drawn from its own land, render/round_globe_layer.cpp)
      const std::string hereKey = V.here >= 0 ? V.sys->bodies[V.here].key : std::string();
      const ShipPose sp = shipPoseDrawn(lv, nowSeconds());
      const std::string atKey = sp.mode == FlyMode::Space ? sp.body : std::string();
      if (V.here >= 0) { e.belowLook = nullptr; e.globeDist = 0; e.globeDir = vec3(0); }
      e.globes.erase(std::remove_if(e.globes.begin(), e.globes.end(), [&](const SkyGlobe& g) { return g.look && (g.look->key == hereKey || g.look->key == atKey); }), e.globes.end());
    }
    if (realm == REALM_SHIP && sr.is_object() && sr.contains("travel") && !turned) tripSky(lv.info, e);
    if (realm == REALM_SHIP && lv.world(REALM_MAIN).sphere.chunks > 0 && !(sr.is_object() && sr.contains("travel"))) {
      // over the round home world, still in its upper air (parked, or climbing out from the hand-over at the air's edge):
      // the sky's blue fades as it would for someone flying up there on foot, not black the moment the ship's in space
      ShipPose sp = shipPoseDrawn(lv, nowSeconds());
      const CubeSphere& HS = lv.world(REALM_MAIN).sphere;
      if (sp.mode == FlyMode::Orbit && sp.body == "home") { sp.p = glm::normalize(glm::dvec3(-0.104, 0.966, -0.19)) * (1.16 * HS.radius); sp.q = glm::dquat(1, 0, 0, 0); sp.mode = FlyMode::Space; }
      if (sp.mode == FlyMode::Space && sp.body == "home") {
        const double alt = glm::length(sp.p) - HS.radius;
        const float k = roundAirK((float)alt), kh = smoothstepf(200.f, 600.f, (float)alt);
        if (k < 1) {
          const vec3 up = vec3(glm::normalize(glm::transpose(glm::dmat3(glm::mat3_cast(sp.q))) * glm::normalize(sp.p)));
          const float sh = glm::dot(glm::normalize(e.sunDir), up), dayF = smoothstepf(-0.2f, 0.25f, sh);
          e.zenith = mixc(mixc(rgb(0x03060f), rgb(0x4f8ee8), dayF), e.zenith, k);
          e.horizon = mixc(mixc(rgb(0x0b1222), rgb(0xb9d6f5), dayF), e.horizon, kh);
          e.fog = mixc(mixc(rgb(0x0a101c), rgb(0xb3d0ee), dayF), e.fog, kh);
          e.stars = std::max(e.stars * k, 1 - dayF); e.backK *= std::max(k, 1 - dayF);
          e.spaceGrad = k > 0.5f; e.gradK *= k;
        }
      }
    }
    return e;
  }
  if (const BodyCard* body = bodyOfRealm(realm)) {   // another world of the home system (gen/space_bodies.h): its own sky
    // the sun where the land's clock has it (dawn east, noon high, dusk west: the suit's warmth and the creatures' days keep
    // the same clock), and every other body of its system where its orbit has it, at its real size from here
    const SystemSkyView V = systemSkyView(lv.info, body->key, false);
    e.sunDir = V.sunDir;
    const float sh = e.sunDir.y, dayF = smoothstepf(-0.12f, 0.2f, sh);
    e.realSky = true; e.showSun = true; e.voidBelow = false;
    e.moonDir = vec3(0, -1, 0); e.moonSize = 0;
    fillBodies(e, V, false);
    addGroundGlobe(e, V);
    e.sunDisc = V.sunAngRadius;
    if (V.here >= 0) {   // its own rings, if it wears them: a great arch across its sky, the world's shadow across them at night
      const BodyLook& L = V.sys->bodies[V.here].look;
      if (L.rings) { e.ownRing = vec4(L.ringIn, L.ringOut, L.ringAlpha, 1); e.ownRingN = V.herePole; e.ownRingA = L.ringCol[0]; e.ownRingB = L.ringCol[1]; }
    }
    if (body->skyKind == "thin") {   // air: a sky of its own colours by day, at dusk and by night, stars through it at night
      e.day = 0.12f + 0.88f * dayF;
      const AirSky* A = V.air ? V.air : airSky("rust");
      AirSkySet s = A ? blendAir(*A, sh) : AirSkySet();
      if (glm::length(body->haze) > 0.05f) {   // (each world's own haze tints its day)
        const float k = 0.25f * dayF;
        s.sky = mixc(s.sky, body->haze, k); s.horizon = mixc(s.horizon, mixc(body->haze, vec3(1), 0.45f), k); s.fog = mixc(s.fog, body->haze * 0.9f, k); s.upper = mixc(s.upper, body->haze * 0.6f, k * 0.5f);
      }
      e.airSky = true; e.zenith = s.upper; e.skyLow = s.sky; e.solar = s.solar; e.horizon = s.horizon; e.fog = s.fog;
      e.sunCol = mixc(V.sunCol, s.sun, 0.6f * dayF);
      e.fogStart = 0.5f;
      e.stars = std::max(0.f, 1.f - dayF * 1.1f); e.minLight = std::max(e.minLight, 0.08f);
      e.bodyDay = dayF; e.bodyThick = A ? A->thick : 0.25f; e.bodyHaze = s.horizon;
      // its cloud deck (lit by the sun, warm at dusk, dim at night), the sun's halo in its air, the galaxy faint at night
      e.deck = A ? A->clouds : 0.3f;
      e.deckLit = glm::mix(glm::mix(s.horizon, vec3(1), 0.35f) * (0.25f + 0.75f * dayF), s.solar, 0.25f * (1.f - std::fabs(sh) * 3.f > 0 ? 1.f - std::fabs(sh) * 3.f : 0.f));
      e.deckShade = glm::mix(s.fog, s.upper, 0.35f) * (0.45f + 0.35f * dayF);
      e.deckAlpha = 0.92f * (0.4f + 0.6f * dayF);   // (by night thin and dim: the stars through its gaps, not blots on them)
      if (dayF < 0.5f) { const vec3 nightC = glm::mix(s.upper, s.light * 0.25f, 0.3f); e.deckShade = glm::mix(nightC * 0.7f, e.deckShade, dayF * 2); e.deckLit = glm::mix(nightC * 1.3f, e.deckLit, dayF * 2); }
      e.halo = (A ? A->thick : 0.25f) * 1.4f * dayF;
      e.backK = 0.28f * e.stars;
      int sk = 0; float storm = bodyStorm(*body, lv.info.seed, lv.info.day, lv.info.time, sk);   // a dust storm or a blizzard: the air thick with it
      if (storm > 0.01f) {
        static float open = 1;   // (eased: under a roof the storm's haze gives way)
        if (World* w = lv.worldIfOpen(realm)) { const float want = std::clamp(((w->getLight(ifloor(g_cam.x), ifloor(g_cam.y), ifloor(g_cam.z)) >> 4) - 3) / 9.f, 0.f, 1.f); open += (want - open) * 0.05f; }
        storm *= open;
        const vec3 sc = sk == 2 ? mixc(vec3(0.12f, 0.13f, 0.16f), vec3(0.86f, 0.88f, 0.92f), dayF)
                      : sk == 3 ? mixc(vec3(0.05f, 0.04f, 0.07f), vec3(0.46f, 0.38f, 0.4f), dayF)   // (a giant's storm: banks of dark cloud)
                      : mixc(vec3(body->night) * 2.f, vec3(body->haze) * 0.8f, dayF);
        e.fog = mixc(e.fog, sc, storm); e.horizon = mixc(e.horizon, sc, storm); e.zenith = mixc(e.zenith, sc, storm * 0.8f); e.skyLow = mixc(e.skyLow, sc, storm * 0.9f);
        e.fogStart = e.fogStart + (0.04f - e.fogStart) * storm; e.stars *= 1 - storm; e.mist = std::max(e.mist, storm * 0.9f);
        e.bodyVis *= 1 - storm;
        e.deck = std::min(1.f, e.deck + storm); e.deckShade = glm::mix(e.deckShade, sc * 0.8f, storm); e.deckLit = glm::mix(e.deckLit, sc, storm); e.halo *= 1 - storm; e.backK *= 1 - storm;
        if (storm > 0.6f) e.showSun = false;
      }
      if (WeatherSystem* W = weatherOf(lv); W && W->flashT > 0 && bodyStormKind(*body) == 3) {   // (its lightning lights the clouds)
        const float k = std::min(1.f, W->flashT / 0.2f);
        e.day = std::max(e.day, 0.95f * k + e.day * (1 - k));
        e.zenith = mixc(e.zenith, vec3(0.85f, 0.8f, 1.f), k * 0.55f); e.horizon = mixc(e.horizon, vec3(0.9f, 0.88f, 1.f), k * 0.55f); e.fog = mixc(e.fog, vec3(0.8f, 0.78f, 0.95f), k * 0.4f);
      }
    } else {   // no air: the system's dark space colours and the stars by day; the sun a hard disc; its neighbours crisp
      e.day = 0.06f + 0.94f * dayF;
      e.spaceGrad = true; e.gradK = 0.55f; e.backK = 0.9f - 0.3f * dayF;
      e.zenith = vec3(0); e.horizon = mixc(vec3(0), vec3(body->dust) * 0.12f, dayF);
      e.fog = mixc(e.palMid * e.gradK, vec3(body->dust) * 0.18f, dayF);
      e.fogStart = 0.9f; e.stars = 1; e.minLight = std::max(e.minLight, 0.05f);
    }
    return e;
  }
  if (realm == REALM_DRIFT) {   // the Drift: a warm golden sky, the nights only dim
    float t = (float)(lv.info.time / DAY_LEN), sh = std::sin(t * TAU);
    float dayF = smoothstepf(-0.2f, 0.25f, sh), sunset = clampv(1 - std::abs(sh) / 0.32f, 0.f, 1.f);
    e.day = 0.47f + 0.53f * dayF;
    e.zenith = mixc(rgb(0x3a2a52), rgb(0xffc687), dayF);
    e.horizon = mixc(mixc(rgb(0x5a3a5a), rgb(0xffe6b8), dayF), rgb(0xff9a5a), sunset * 0.5f);
    e.fog = mixc(rgb(0x4a3654), rgb(0xffd8a0), dayF);
    e.stars = (1 - dayF) * 0.7f; e.showSun = true; e.voidBelow = true; e.fogStart = 0.5f;
    e.minLight = std::max(e.minLight, 0.3f);
    return e;
  }
  if (realm == REALM_POCKET) {
    e.day = 0.7f; e.zenith = rgb(0x0e0820); e.horizon = rgb(0x2a1a4a); e.fog = rgb(0x1b1132); e.stars = 1; e.voidBelow = true; return e;
  }
  switch (dim) {
    case DIM_OVERWORLD: {
      float t = (float)(lv.info.time / DAY_LEN), ang = t * TAU, sh = std::sin(ang);
      // the home system's sky (sim/celestial.h): the sun's height from its real place (higher in summer, the days longer),
      // an eclipse dimming the day
      SkyView sv; bool real = realSkyOn(lv);
      // a round planet (world/cube_sphere.h): the sun stays put in space and the planet turns under it, so it's day on
      // one side of the world and night on the other; here, the sun as it stands over this spot
      const CubeSphere& PS = lv.world(REALM_MAIN).sphere;
      vec3 roundSun(0); float altK = 0;
      SystemSkyView RV;   // (a round home world: the system's sky turned to the spot you stand on)
      if (PS.chunks > 0 && realm == REALM_MAIN) {
        // the system model (sim/system_model.h) gives the sky over the landing ground, whose axes are the planet's own space
        // (x east, y up through it, z south: sim/ship_flight.h airToSpaceRound): its sun, its planets and moons where their
        // orbits have them now, the stars turning with the planet's day. Here they're turned to the ground under you, so
        // it's day on one side of the planet and night on the other, and the moon rises and sets as you walk round
        RV = systemSkyView(lv.info, "home", false);
        const glm::dvec3 flat(g_cam.x, (double)PS.datumY, g_cam.z);
        const glm::dvec3 u = glm::normalize(PS.spaceOf(flat)), j0 = PS.frameAt(flat)[0];
        const glm::dvec3 ea = glm::normalize(j0 - u * glm::dot(j0, u)), so = glm::cross(ea, u);
        const glm::mat3 L = glm::mat3(glm::transpose(glm::dmat3(ea, u, so)));   // (the planet's space -> the sky here)
        auto T = [&](vec3 d) { return glm::normalize(L * d); };
        RV.sunDir = T(RV.sunDir); RV.systemUp = T(RV.systemUp); RV.herePole = T(RV.herePole); RV.eclToSky = L * RV.eclToSky;
        for (SkyBody& b : RV.bodies) { b.dir = T(b.dir); b.light = T(b.light); b.pole = T(b.pole); }
        for (SunSight& o : RV.otherSuns) o.dir = T(o.dir);
        roundSun = RV.sunDir;
        sh = roundSun.y; real = false;
      }
      if (real) { sv = homeSkyView(lv); sh = homeSunHeight(lv); }
      // (a partial eclipse barely dims the day; near totality it falls to dusk and the stars come out)
      float dayF = smoothstepf(-0.2f, 0.25f, sh) * (1.f - 0.88f * std::pow(sv.eclipse, 2.5f)), sunset = clampv(1 - std::abs(sh) / 0.32f, 0.f, 1.f);
      e.day = 0.2f + 0.8f * dayF;
      e.zenith = mixc(rgb(0x03060f), rgb(0x4f8ee8), dayF);
      e.horizon = mixc(mixc(rgb(0x0b1222), rgb(0xb9d6f5), dayF), rgb(0xff8c4a), sunset * 0.65f);
      e.fog = mixc(mixc(rgb(0x0a101c), rgb(0xb3d0ee), dayF), rgb(0xe88a5a), sunset * 0.4f);
      e.stars = 1 - dayF; e.showSun = true;
      e.sunDir = roundSun != vec3(0) ? roundSun : glm::normalize(vec3(std::cos(ang), sh, 0.25f));
      if (roundSun != vec3(0)) {   // (rising out of a round planet's air: the sky goes to space's black and its stars)
        const float alt = (float)(g_cam.y - (dimBase(DIM_OVERWORLD) + SEA_LEVEL));
        // (the air thins over 120..450 overhead and 200..600 along the horizon, so the blue sinks to a band low round the
        // planet's rim before it's gone: the open-space reference's 600..1276, scaled to our smaller worlds)
        const float k = roundAirK(alt), kh = smoothstepf(200.f, 600.f, alt);
        altK = k;
        if (k > 0) {
          e.zenith = mixc(e.zenith, rgb(0x000003), k); e.horizon = mixc(e.horizon, rgb(0x02030b), kh);
          e.fog = mixc(e.fog, rgb(0x000000), kh); e.stars = std::max(e.stars, k); e.sunGlow *= 1 - kh;
          e.cloud = 0; e.mist = 0;
          if (k > 0.9f) { e.globeDist = 0; e.globeDir = vec3(0); e.belowLook = nullptr; e.space = true; e.spaceGrad = true; e.gradK = 0.75f * k; e.backK = k; }   // (out of the air: space's own sky, no fog over the planet)
        }
      }
      e.sunGlow = vec3(sunset * 0.9f, sunset * 0.45f, sunset * 0.15f);
      if (real) {
        e.realSky = true; e.moonPhase = sv.moonPhase; e.sunDir = sv.sunDir; e.moonDir = sv.moonDir; e.moonSize = sv.moonSize; e.eclipse = sv.eclipse; e.lunarEclipse = sv.lunarEclipse;
        e.starRot = sv.starRot;
        e.stars = std::max(e.stars, smoothstepf(0.75f, 1.f, sv.eclipse) * 0.8f);   // (the stars come out in a total eclipse)
        // the system's other bodies (sim/system_model.h), where they are and at their size from here, seen through home's air:
        // by day the sky's light lies over them, low down the haze thickens
        const SystemSkyView V = systemSkyView(lv.info, "home", false);
        fillBodies(e, V, true);
        if (g_roundRadius <= 0) addGroundGlobe(e, V);   // (a round home world: the planet itself is drawn, render/round_globe_layer.cpp)
        e.starRot = sv.starRot;
        e.bodyDay = dayF; e.bodyThick = 0.32f; e.bodyHaze = e.horizon;
        e.backK = 0.2f * e.stars;   // (the galaxy's band and the nebulae faint over a clear night)
      }
      if (roundSun != vec3(0) && RV.sys) {   // (the round world: every other body of the system a real globe, home's moon too)
        e.realSky = true; e.moonSize = 0; e.moonDir = vec3(0, -1, 0);
        const float st = e.stars, bk = e.backK;
        fillBodies(e, RV, false);
        e.sunDir = roundSun; e.sunDisc = RV.sunAngRadius;
        e.bodyDay = dayF * (1 - altK); e.bodyThick = 0.32f * (1 - altK); e.bodyHaze = e.horizon;   // (out of the air: solid, unwashed)
        e.stars = st; e.backK = std::max(bk, 0.2f * e.stars);
      }
      if (realm == REALM_MAIN && riftStability(lv) < 15) {   // riftarc.js: the Overworld's sky going wrong near the end
        e.zenith = mixc(e.zenith, rgb(0x3a0a5a), 0.35f); e.horizon = mixc(e.horizon, rgb(0x8a2aa0), 0.35f); e.fog = mixc(e.fog, rgb(0x4a1a5a), 0.35f);
      }
      break;
    }
    case DIM_NETHER:
      e.day = 0.22f; e.zenith = rgb(0x1e0604); e.horizon = rgb(0x4a1408); e.fog = rgb(0x3a1006); e.fogStart = 0.25f; e.minLight = std::max(e.minLight, 0.07f);
      if (realm == REALM_MAIN && lv.info.genVersion >= 5) emberNetherEnv(lv, e, st);
      break;
    case DIM_SKYLANDS:
      // A bright high sky, a warm sun, and a pale cloud haze. The islands stay in clear air.
      e.day = 1; e.zenith = rgb(0x6eb6ff); e.horizon = rgb(0xfff6e4); e.fog = rgb(0xe7f4ff); e.fogStart = 0.55f;
      e.showSun = true; e.voidBelow = st && !st->clouds;
      e.sunDir = glm::normalize(vec3(0.45f, 0.82f, 0.22f));
      e.sunGlow = vec3(0.45f, 0.32f, 0.12f);
      e.minLight = std::max(e.minLight, 0.22f);
      if (lv.info.genVersion >= 7) {   // the Skylands: a periwinkle sky (#C0C0FF), lavender fog (#9393BC) from half the view out
        e.zenith = rgb(0xC0C0FF); e.horizon = rgb(0xB0B0E8); e.fog = rgb(0xA4A4D2); e.fogStart = 0.5f;
        e.voidBelow = false;   // the Skylands draw no dark disc below: the sky stays sky-coloured all round
        e.sunGlow = vec3(0.30f, 0.18f, 0.22f);   // its sunsets are pink
      }
      break;
    default: {
      // the End's lands (render/end_sky.cpp): the End's sky is its fog colour all round, under turning nebulae and stars,
      // and each land's fog has its own colour and density. The dragon's island is the plain End (#A080A0, density 1).
      static const u32 FOG[19] = {
        0x571A57, 0xF192E5, 0x297AAD, 0x63E4F7, 0xA080A0, 0xCFC23E, 0x57DFDD, 0x000000,
        0xE0F5FE, 0xFFB847, 0xB2D1F8, 0xBD5246, 0xE2EFA8, 0xE2EFA8, 0xF42E4F, 0x84230D,
        0xE2EFA8, 0x646464, 0xB2D1F8
      };
      static const float DEN[19] = {1.5f, 1.7f, 3.0f, 1.3f, 1.0f, 1.5f, 2.3f, 2.5f, 2.2f, 2.0f, 1.75f, 1.1f, 2.0f, 2.0f, 1.3f, 1.2f, 2.0f, 1.0f, 2.0f};
      e.day = 0.78f; e.stars = 0; e.voidBelow = false;
      e.minLight = std::max(e.minLight, 0.12f);
      vec3 fogc = rgb(0xA080A0); float dens = 1;
      if (realm == REALM_MAIN) {
        // the fog density: interpolated between the corners of the 32-block cell round the eye (the colour too)
        const double gx = g_cam.x / 32.0, gz = g_cam.z / 32.0;
        const int x0 = (int)std::floor(gx), z0 = (int)std::floor(gz);
        const float fx = (float)(gx - x0), fz = (float)(gz - z0);
        vec3 col(0); float den = 0, dayK = 0;
        for (int k = 0; k < 4; k++) {
          int cx = (x0 + (k & 1)) * 32, cz = (z0 + (k >> 1)) * 32;
          float w = ((k & 1) ? fx : 1 - fx) * ((k >> 1) ? fz : 1 - fz);
          vec3 c = rgb(0xA080A0); float d = 1, dd = 0.78f;
          if (std::hypot((double)cx, (double)cz) > 300) {
            int land = endLandAt(lv.info.seed, lv.info.genVersion, cx, cz);
            if (land < 0 || land > 18) land = 0;
            c = rgb(FOG[land]); d = DEN[land]; dd = land == 7 ? 0.46f : land == 8 ? 0.78f : 0.66f;
          }
          col += c * w; den += d * w; dayK += dd * w;
        }
        fogc = col; dens = den; e.day = dayK;
        if (dayK < 0.5f) e.minLight = std::max(e.minLight, 0.10f); else e.minLight = std::max(e.minLight, 0.16f);
      }
      // the plain End fog (x0.15), the lands' x4, dimmed toward the far render distances (spec §1.7)
      const float rdc = st ? (float)st->renderDist : 8.f;
      const float hk = 1 - std::pow(0.25f + 0.75f * std::min(rdc, 32.f) / 32.f, 0.25f);
      vec3 fc = fogc * 0.6f * (1 - hk);
      e.fog = fc; e.zenith = fc; e.horizon = fc;
      e.endDensity = std::max(0.5f, dens);
      e.beTicks = ((double)lv.info.day * DAY_LEN + lv.info.time) * 20.0;
      e.fogStart = 0.25f / e.endDensity;
      break;
    }
  }
  return e;
}

// weather.js + skies.js: the weather on the sky
void weatherEnv(Level& lv, int dim, int realm, SkyEnv& e) {
  WeatherSystem* W = weatherOf(lv);
  if (!W || realm != REALM_MAIN) return;
  if (dim == DIM_OVERWORLD && (W->rain > 0 || W->flashT > 0)) {   // weather.js: the sky greys and dims; lightning lights it up
    float r = W->rain, th = W->thunderK;
    auto gr = [&](vec3 c, float k) { float l = (c.x + c.y + c.z) / 3 * (1 - 0.35f * th); return vec3(lerpf(c.x, l, k), lerpf(c.y, l, k), lerpf(c.z, l * 1.05f, k)); };
    e.zenith = gr(e.zenith, 0.75f * r); e.horizon = gr(e.horizon, 0.75f * r); e.fog = gr(e.fog, 0.7f * r);
    e.day *= 1 - 0.28f * r - 0.25f * th;
    e.stars *= 1 - r; e.sunGlow *= 1 - r;
    e.fogStart = std::max(0.25f, e.fogStart - 0.2f * r);
    if (W->flashT > 0) {
      float k = std::min(1.f, W->flashT / 0.2f);
      e.day = std::max(e.day, 0.95f * k + e.day * (1 - k));
      e.zenith = mixc(e.zenith, vec3(0.9f), k * 0.6f); e.horizon = mixc(e.horizon, vec3(0.95f), k * 0.6f);
    }
    e.raining = r; e.bodyVis *= 1 - std::min(1.f, r * 1.3f);   // (the bodies behind the rain cloud)
    e.backK *= 1 - std::min(1.f, r * 1.3f);
  }
  float mist = std::min(1.f, W->mistNow);
  if (W->leadDim != dim) mist = dim == DIM_NETHER ? 0.12f + std::max(0.f, W->ash - 0.2f) * 0.55f : 0.f;   // a sky for another land than the weather's
  if (dim == DIM_OVERWORLD) {
    float pre = std::max(0.f, W->over * 0.6f - W->rain);   // the storm's clouds overhead before its rain: the light goes grey
    if (pre > 0.01f) { e.zenith = grey(e.zenith, pre * 0.6f); e.horizon = grey(e.horizon, pre * 0.5f); e.fog = grey(e.fog, pre * 0.4f); e.day *= 1 - 0.18f * pre; e.sunGlow *= 1 - pre * 0.6f; e.bodyVis *= 1 - std::min(1.f, pre * 1.2f); }
    // a storm far off, or one moving away: its bank of cloud on the horizon
    vec4 bank(0); std::string bk; bool has = false;
    if (W->front.on && W->front.edge > 0) { bank = vec4(W->front.ux, W->front.uz, W->front.edge, (0.55f + 0.45f * sat(1 - W->front.edge / WeatherSystem::FRONT_START)) * smooth01((W->front.edge - 40) / 260)); bk = W->front.kind; has = true; }
    else if (W->trail.on && W->trail.edge < 0 && W->kind == "clear") { bank = vec4(-W->trail.ux, -W->trail.uz, -W->trail.edge, smooth01((-W->trail.edge - 40) / 260) * sat(1 - (-W->trail.edge - 1200) / 1000)); bk = W->lastStorm; has = true; }
    if (has && bank.w > 0.001f) {
      bool th = bk == "thunder"; float lum = 0.22f + 0.78f * sat((e.day - 0.2f) / 0.8f);
      float fl = W->bankFlash > 0 ? W->bankFlash / 0.25f : 0.f;
      e.storm = bank; e.stormCol = (th ? vec3(0.25f, 0.26f, 0.31f) : vec3(0.48f, 0.5f, 0.55f)) * lum + vec3(fl * 0.35f); e.hasStorm = true;
    }
    e.sea = sat(0.1f + W->windStrength * 0.3f + W->thunderK * 0.55f + W->rain * 0.2f + W->approach * 0.2f + (W->zone == "ocean" ? 0.15f : 0.f));
    // the northern lights: cold lands, clear nights (some nights more than others)
    WeatherColumn c = W->column(lv, ifloor(W->leadPos.x), ifloor(W->leadPos.z));
    float cold = sat((-c.temp - 0.12f) / 0.3f) + (W->leadPos.y - dimBase(DIM_OVERWORLD) > vmap::owSurface(100) ? 0.3f : 0.f);
    float night = sat((0.55f - e.day) / 0.3f), clearSky = 1 - std::min(1.f, W->rain * 2 + W->over);
    i32 nightNo = (i32)std::floor(lv.info.time / DAY_LEN + (double)lv.info.day);
    float strong = 0.45f + 0.55f * ((hash32(nightNo, 7, 3, lv.info.seed) & 255) / 255.f);
    e.aurora = sat(cold) * night * night * clearSky * (1 - mist) * strong;
    if (W->rainbowT > 0) e.rainbow = sat(W->rainbowT / 25) * sat((110 - W->rainbowT) / 10) * (1 - mist) * (1 - W->rain) * sat((e.day - 0.5f) / 0.3f);
  }
  if (mist > 0.01f && (dim == DIM_OVERWORLD || dim == DIM_NETHER)) {
    // mist (white by day, dark by night), a sandstorm's dust, the Depths' ash
    float dayK = sat((e.day - 0.2f) / 0.8f);
    vec3 col = dim == DIM_NETHER ? vec3(0.24f, 0.12f, 0.08f) : vec3(lerpf(0.08f, 0.76f, dayK), lerpf(0.09f, 0.79f, dayK), lerpf(0.11f, 0.82f, dayK));
    float sand = std::min(1.f, W->sand * 1.2f);
    if (dim == DIM_OVERWORLD && sand > 0.01f) col = mixc(col, vec3(0.74f, 0.58f, 0.38f) * (0.35f + 0.65f * dayK), sand);
    e.fog = mixc(e.fog, col, std::min(1.f, mist * 1.1f));
    e.horizon = mixc(e.horizon, e.fog, mist);
    e.zenith = mixc(e.zenith, e.fog, mist * 0.85f);
    e.sunGlow *= 1 - mist; e.stars *= 1 - mist; e.bodyVis *= 1 - std::min(1.f, mist * 1.2f); e.backK *= 1 - std::min(1.f, mist * 1.2f);
    if (mist > 0.6f) e.showSun = false;
    e.mist = mist;
  }
}

SkyEnv landEnv(Level& lv, int dim, int realm, const Settings* st) {
  SkyEnv e = baseEnv(lv, dim, realm, st);
  weatherEnv(lv, dim, realm, e);
  return e;
}
const Settings* g_settings = nullptr;
} // namespace

SkyEnv orbitSkyEnv(const LevelInfo& info, const std::string& place, const SkyTurn* turn) {
  SkyEnv e;   // (as baseEnv's ship in orbit)
  e.day = 1; e.zenith = rgb(0x000003); e.horizon = rgb(0x02030b); e.fog = rgb(0x000000); e.fogStart = 0.92f;
  e.stars = 1; e.showSun = true; e.voidBelow = false; e.minLight = 0.22f;
  e.realSky = true; e.moonSize = 0; e.space = true;
  const SystemSkyView V = systemSkyView(info, place, true, e.globeDir, e.globeDist, turn);
  e.globeDir = V.belowDir; e.globeDist = V.belowDist;
  e.sunDir = V.sunDir;
  fillBodies(e, V, false);
  e.galaxySeed = (i32)info.seed;
  e.spaceGrad = true; e.gradK = 0.75f; e.sunDisc = V.sunAngRadius; e.backK = 1;
  if (V.here >= 0) {
    const SysBody& me = V.sys->bodies[V.here];
    e.belowLook = &me.look; e.belowPole = V.herePole; e.belowSpin = (float)((me.look.seed % 628) / 100.0);
  }
  return e;
}

void setSkyFarRange(float b) { g_farRange = b; }
float skyFarRange() { return g_farRange; }
const SkyEnv& currentSkyEnv() { return g_env; }

vec4 skyAirHaze(const Level& lv, int realm, const glm::dvec3& eye, double dist) {
  if (realm != REALM_MAIN || const_cast<Level&>(lv).world(REALM_MAIN).sphere.chunks <= 0) return vec4(0);
  const SkyEnv& E = g_env;
  const float eyeAlt = (float)(eye.y - (dimBase(DIM_OVERWORLD) + SEA_LEVEL));
  const float a = 0.8f * (1.f - glm::smoothstep(120.f, 450.f, eyeAlt)) * std::clamp((float)dist / 500.f, 0.f, 1.f) * std::clamp(E.day, 0.f, 1.f);
  return vec4(glm::mix(E.horizon, E.zenith, 0.55f), a);
}

SkyEnv computeSkyEnv(Level& lv, int dim, int realm, glm::dvec3 camPos, bool blend) {
  g_cam = camPos;
  g_roundRadius = lv.world(REALM_MAIN).sphere.chunks > 0 ? lv.world(REALM_MAIN).sphere.radius : 0;
  g_cloudRound = g_roundRadius;
  SkyEnv e = landEnv(lv, landOf(dim), realm, g_settings);   // (the Underworld and the open sky: the Overworld's)
  e.galaxySeed = (i32)lv.info.seed;
  if (isUnderworld(dim) && realm == REALM_MAIN) {
    // the Underworld: no sky, a cave's dark (its top band eases into the Overworld's look on the way up)
    const float up = dim == DIM_UNDER1 ? smoothstepf(DIM_H - 40, DIM_H, (float)(camPos.y - dimBase(dim))) : 0.f;
    const vec3 dark(0.035f, 0.035f, 0.045f);
    e.zenith = mixc(dark, e.zenith, up); e.horizon = mixc(dark, e.horizon, up); e.fog = mixc(dark, e.fog, up);
    e.sunGlow *= up; e.stars *= up; e.bodyVis *= up; e.aurora *= up; e.rainbow = 0; e.mist = 0; e.raining = 0; e.cloud = 0;
    if (up < 0.5f) { e.showSun = false; e.voidBelow = false; e.hasStorm = false; }
    return e;
  }
  if (!blend || realm != REALM_MAIN) return e;
  // seamless.js: near the edge between two stacked lands their skies meet halfway, and between the
  // Overworld and the Skylands lies a bank of cloud (bands of the same land, the deep world's, meet without a seam)
  float ly = (float)(camPos.y - dimBase(dim));
  float k = 0; int other = -1; bool cloudy = false;
  const int up = dimAbove(dim), dn = dimBelow(dim);
  const float topEdge = up == DIM_SKYLANDS ? 22.f : 16.f, botEdge = dim == DIM_SKYLANDS ? 30.f : 16.f;
  if (up >= 0 && landOf(up) != landOf(dim) && ly > DIM_H - topEdge) { k = smoothstepf(DIM_H - topEdge, DIM_H, ly); other = landOf(up); cloudy = up == DIM_SKYLANDS; }
  else if (dn >= 0 && landOf(dn) != landOf(dim) && ly < botEdge) { k = smoothstepf(botEdge, 0, ly); other = landOf(dn); cloudy = dim == DIM_SKYLANDS; }
  if (!(k > 0) || other < 0) return e;
  SkyEnv o = landEnv(lv, other, realm, g_settings);
  float h = k * 0.5f;   // halfway through, the two worlds' skies and light are the same on either side
  e.zenith = mixc(e.zenith, o.zenith, h); e.horizon = mixc(e.horizon, o.horizon, h); e.fog = mixc(e.fog, o.fog, h); e.sunGlow = mixc(e.sunGlow, o.sunGlow, h);
  e.day = lerpf(e.day, o.day, h); e.stars = lerpf(e.stars, o.stars, h); e.minLight = lerpf(e.minLight, o.minLight, h); e.fogStart = lerpf(e.fogStart, o.fogStart, h);
  if (!cloudy) return e;
  // and in the middle of it all, cloud
  float c = smoothstepf(0.15f, 0.85f, k), lum = 0.3f + 0.7f * clampv((e.day - 0.2f) / 0.8f, 0.f, 1.f);
  vec3 cloud = mixc(e.fog, vec3(1), 0.6f) * lum;
  e.fog = mixc(e.fog, cloud, c); e.horizon = mixc(e.horizon, cloud, c); e.zenith = mixc(e.zenith, cloud, c * 0.9f);
  e.sunGlow *= 1 - c;
  if (c > 0.55f) e.showSun = false;
  if (c > 0.3f) e.voidBelow = false;
  e.cloud = c * 0.93f; e.bodyVis *= 1 - c;
  return e;
}

bool SkyRenderer::init() {
  glGenVertexArrays(1, &vao);
  return shader.load("sky.glsl", "sky.glsl");
}

void SkyRenderer::computeFrame(const Level& clv, FrameCtx& f, int rd, bool primary) {
  Level& lv = const_cast<Level&>(clv);
  g_settings = f.settings;
  int realm = f.cam.realm;
  int d = realm == REALM_MAIN ? dimOfY(clampv((int)std::floor(f.cam.pos.y), 0, WORLD_H - 1)) : DIM_OVERWORLD;
  SkyEnv e = computeSkyEnv(lv, d, realm, f.cam.pos, true);
  // weather.js: rain, mist and sandstorms are out under the sky. Below ground or indoors (no sky light at the
  // head) the weather's fog and grey give way to the clear land's sky, smoothly, so a cave isn't filled with a storm.
  if (realm == REALM_MAIN && (e.mist > 0.01f || e.raining > 0.01f)) {
    if (World* w = lv.worldIfOpen(realm)) {
      int sky = w->getLight(ifloor(f.cam.pos.x), ifloor(f.cam.pos.y), ifloor(f.cam.pos.z)) >> 4;
      static float openMain = 1; float want = std::clamp((sky - 3) / 9.f, 0.f, 1.f);
      float viewOpen = want;   // a portal view takes its far side as it is; the eased value is the player's own
      float& open = primary ? openMain : viewOpen;
      if (primary) open += (want - open) * 0.05f;
      if (open < 0.999f) {
        SkyEnv c = baseEnv(lv, d, realm, g_settings);
        auto mixv = [&](vec3 a, vec3 b) { return b + (a - b) * open; };
        e.fog = mixv(e.fog, c.fog); e.horizon = mixv(e.horizon, c.horizon); e.zenith = mixv(e.zenith, c.zenith);
        e.day = c.day + (e.day - c.day) * open; e.fogStart = c.fogStart + (e.fogStart - c.fogStart) * open;
        e.mist *= open; e.raining *= open;
      }
    }
  }
  // Halloween: the Overworld's nights are foggier, with a cold blue-grey mist. Caves and rooms (no sky light at the head) keep
  // the plain sky; the eased openness follows you in and out.
  float hwFog = 0;
  if (halloween() && realm == REALM_MAIN && d == DIM_OVERWORLD) {
    float night = smoothstepf(0.55f, 0.25f, e.day);
    if (night > 0.01f)
      if (World* w = lv.worldIfOpen(realm)) {
        int sky = w->getLight(ifloor(f.cam.pos.x), ifloor(f.cam.pos.y), ifloor(f.cam.pos.z)) >> 4;
        static float openHw = 1; float want = std::clamp((sky - 3) / 9.f, 0.f, 1.f), viewOpen = want;
        float& open = primary ? openHw : viewOpen;
        if (primary) open += (want - open) * 0.05f;
        hwFog = night * open;
        e.fog = mixc(e.fog, rgb(0x3a4a60), 0.5f * hwFog); e.horizon = mixc(e.horizon, e.fog, 0.35f * hwFog);
      }
  }
  // looking out from under water or lava (game.js viewEnv)
  u8 eyeLiq = 0;
  if (World* w = lv.worldIfOpen(realm)) {
    BlockId eye = w->getBlock(ifloor(f.cam.pos.x), ifloor(f.cam.pos.y), ifloor(f.cam.pos.z));
    u8 liq = reg().tLiquid[eye];
    if (liq) { e.fog = liq == 1 ? vec3(0.09f, 0.23f, 0.48f) : vec3(1, 0.35f, 0.04f); e.fogStart = 0; e.underwater = true; eyeLiq = liq; }
    // the classic Nether: its water a murky red, its lava all but opaque
    if (liq && e.emberFog) e.fog = liq == 1 ? vec3(0.5f, 0.098f, 0.063f) * 0.8f : vec3(0.6f, 0.1f, 0.f);
    // down in the caves the far end of a tunnel fades into the dark, not into the day's sky-coloured fog (it showed the
    // sky down there): the fog darkens as the skylight at your eye falls (the eye's cell and the two over it, eased)
    if (d == DIM_OVERWORLD && !liq) {
      const int ex = ifloor(f.cam.pos.x), ey = ifloor(f.cam.pos.y), ez = ifloor(f.cam.pos.z);
      int sky = 0; for (int k = 0; k < 3; k++) sky = std::max(sky, w->getLight(ex, ey + k, ez) >> 4);
      const float want = 1.f - smoothstepf(2.f, 11.f, (float)sky);
      static float cave = 0; static double caveT = -1;
      if (primary) { const float dt = caveT < 0 ? 1.f : (float)std::clamp(f.time - caveT, 0.0, 0.25); caveT = f.time; cave += (want - cave) * std::min(1.f, dt * 1.2f); }
      const float k = primary ? cave : want;
      if (k > 0.001f) {
        const vec3 dark(0.03f, 0.033f, 0.042f);
        e.fog = glm::mix(e.fog, dark, 0.92f * k); e.horizon = glm::mix(e.horizon, dark, 0.92f * k);
      }
    }
  }
  // the fog: at the edge of the land you can see (renderer.js render)
  float far = std::max(48.f, rd * 16.f);
  float viewFar = g_farRange > 0 ? std::max(far, g_farRange) : far;
  vec2 fr = e.underwater ? (e.emberFog ? (eyeLiq == 1 ? vec2(0, 30) : vec2(0, 2.5f)) : vec2(0, 22)) : vec2(viewFar * e.fogStart, viewFar - 6);
  // (a round planet seen from high over it: the fog is the air's, thinning as you rise, not a wall at a distance from the
  // eye: the land straight under you stays in view, and from orbit there's none)
  if (g_roundRadius > 0 && !e.underwater && realm == REALM_MAIN) {
    const float alt = std::max(0.f, (float)(f.cam.pos.y - (dimBase(DIM_OVERWORLD) + SEA_LEVEL)) - 60.f);
    fr += vec2(alt * 2.5f, alt * 6.f);   // (thinning fast: from a few hundred up the whole land below is clear)
  }
  const float dtSky = primary && skyT > 0 ? (float)std::clamp(f.time - skyT, 0.0, 0.25) : 0.f;
  if (e.emberFog && !e.underwater) {   // linear from the camera to the render distance (512 at most); the Old World closer
    // the Old World's fog eases in and out rather than snapping at the land's edge
    static float ow = -1; const float tgt = e.emberFog == 2 ? 1.f : 0.f;
    if (ow < 0 || !primary) ow = ow < 0 ? tgt : ow; else ow += (tgt - ow) * std::min(1.f, dtSky * 0.6f);
    fr = glm::mix(vec2(0.f, std::min(far, 512.f)), vec2(far * 0.15f, far * 0.45f), ow);
  }
  if (e.endDensity > 0 && !e.underwater) {   // the End's lands: fog from a quarter of the view to all of it, over the density
    float vd = std::max(96.f, far);
    fr = vec2(vd * 0.25f / e.endDensity, vd / e.endDensity);
  }
  // inside a bank of cloud the world closes in: white all round well before the edge between the lands,
  // so crossing it is a walk through cloud (only the camera's own land is drawn; see world_renderer.cpp)
  if (e.cloud > 0 && !e.underwater) { float s = smoothstepf(0.f, 0.75f, e.cloud); fr = vec2(fr.x * (1 - s), lerpf(fr.y, 14, s)); }
  if (e.mist > 0.01f && !e.underwater) { float end = 24 + (fr.y - 24) * std::pow(1 - std::min(1.f, e.mist), 2.f); fr = vec2(std::min(fr.x, end * 0.12f), std::min(fr.y, end)); }
  if (hwFog > 0.01f && !e.underwater) fr = vec2(fr.x * (1 - 0.4f * hwFog), std::max(fr.x * (1 - 0.4f * hwFog) + 24, fr.y * (1 - 0.3f * hwFog)));
  // the old fog: in dread, and on nights once the boundary has thinned, the land closes in the way it did in the earliest
  // days, a thick wall a few chunks out, with the far lands only faint beyond it (layered: chunk shaders, uNearFog)
  float oldFog = 0;
  {
    const Entity* me = nullptr; float bd = 8;
    for (auto& u : lv.entities()) if (u && u->isPlayer() && u->realm == realm) { float dd = glm::distance(vec3(f.cam.pos), u->pos); if (dd < bd) { bd = dd; me = u.get(); } }
    auto jf = [](const json& j, const char* k) { return j.contains(k) && j[k].is_number() ? j[k].get<float>() : 0.f; };
    if (me) oldFog = std::min(1.f, std::max(jf(me->data, "dreadT"), jf(me->data, "dreadAll")) / 0.6f);
    if (realm == REALM_MAIN && d == DIM_OVERWORLD) {
      const int st = riftStability(lv);
      if (st < 75) oldFog = std::max(oldFog, smoothstepf(0.55f, 0.25f, e.day) * (75 - st) / 67.f * 0.85f);
    }
    static float eased = 0;
    if (primary) { eased += (oldFog - eased) * 0.02f; oldFog = eased; }
  }
  // seasons (sim/weather.h): spring fresh, summer as it is, autumn gold and rust, winter dull; eased across a day
  if (realm == REALM_MAIN && d == DIM_OVERWORLD) {
    const float ph = seasonPhase(lv);
    if (ph >= 0) {
      static const vec4 S[4] = {vec4(0.62f, 1.0f, 0.42f, 0.18f), vec4(1, 1, 1, 0), vec4(1.0f, 0.56f, 0.18f, 0.6f), vec4(0.72f, 0.68f, 0.56f, 0.5f)};
      const int a = (int)ph & 3, b = (a + 1) & 3;
      const float k = smoothstepf(6.f / 7.f, 1.f, ph - std::floor(ph));   // the last day of a season turns into the next
      vec4 A = S[a], B = S[b];
      if (A.a == 0) A = vec4(vec3(B), 0); if (B.a == 0) B = vec4(vec3(A), 0);
      f.season = glm::mix(A, B, k);
    } else f.season = vec4(0);
  } else f.season = vec4(0);
  f.nearFog = oldFog > 0.01f && !e.underwater ? vec3(lerpf(fr.y, 8, oldFog), lerpf(fr.y, 46, oldFog), 0.92f * oldFog) : vec3(0);
  // a grown Wither Storm darkens the sky round it to a bruised purple (sky 20,0,19, fog
  // 133,69,62; full within 200 blocks, gone by 400; most of the way once it has grown past its first great form)
  {
    float k = 0;
    for (auto& up : lv.entities()) {
      const Entity& q = *up;
      if (q.removed || q.type != "wither_storm" || q.realm != realm) continue;
      const int ph = q.data.value("phase", 0);
      if (ph < 4 || q.data.value("st", 0) == 4) continue;
      const float dd = (float)glm::distance(glm::dvec3(q.pos), f.cam.pos);
      k = std::max(k, (ph >= 5 ? 0.85f : 0.6f) * clampv((400.f - dd) / 200.f, 0.f, 1.f));
    }
    static float sk = 0; sk += (k - sk) * std::min(1.f, dtSky * 0.5f);
    if (sk > 0.005f && !e.underwater) {
      e.zenith = glm::mix(e.zenith, vec3(20, 0, 19) / 255.f, sk); e.horizon = glm::mix(e.horizon, vec3(58, 14, 56) / 255.f, sk);
      e.fog = glm::mix(e.fog, vec3(133, 69, 62) / 255.f * 0.7f, sk * 0.8f);
    }
  }
  // down from orbit (the beam, the ship's ramp): space's dark colours and stars give way to the land's own sky over three
  // seconds, the air thickening in front of the bodies in it
  if (primary) {
    static int lastRealm = -99; static float down = 0;
    const bool wasUp = lastRealm == REALM_SHIP || isStationRealm(lastRealm) || isDerelictRealm(lastRealm), isUp = realm == REALM_SHIP || isStationRealm(realm) || isDerelictRealm(realm);
    // (only down from orbit: off a ship standing in that world (its ramp, landed or hovering) the sky is already the land's
    // from aboard, render/sky.cpp's ship branch, so stepping off it must not flash space's black and stars over it)
    ShipXform onLand;
    const bool shipInWorld = lastRealm == REALM_SHIP && shipOuterXform(const_cast<Level&>(clv), onLand) && onLand.realm == realm;
    if (lastRealm != -99 && wasUp && !isUp && !shipInWorld) down = 1;
    lastRealm = realm;
    if (down > 0) {
      down = std::max(0.f, down - dtSky / 3.f);
      e.spaceMix = down * down * (3 - 2 * down);
      e.bodyDay *= 1 - e.spaceMix; e.bodyThick *= 1 - e.spaceMix; e.bodyVis = glm::mix(e.bodyVis, 1.f, e.spaceMix);
      e.stars = std::max(e.stars, e.spaceMix);
    }
  }
  // through a portal into another land: its air fades in over 0.7 s from the one you left instead of in one frame
  if (primary && !e.underwater) {
    static int pd = -99, pr = -99; static float fade = 1; static vec3 aFog, aZen, aHor, lFog, lZen, lHor; static vec2 aFr, lFr;
    if (pd != -99 && (pd != d || pr != realm) && e.spaceMix <= 0) { aFog = lFog; aZen = lZen; aHor = lHor; aFr = lFr; fade = 0; }
    pd = d; pr = realm;
    if (fade < 1) {
      fade = std::min(1.f, fade + dtSky / 0.7f);
      const float k = fade * fade * (3 - 2 * fade);
      e.fog = glm::mix(aFog, e.fog, k); e.zenith = glm::mix(aZen, e.zenith, k); e.horizon = glm::mix(aHor, e.horizon, k);
      fr = glm::mix(aFr, fr, k);
    }
    lFog = e.fog; lZen = e.zenith; lHor = e.horizon; lFr = fr;
  }
  e.fogRange = fr;
  if (primary) { env = e; g_env = e; }
  f.sky = std::make_shared<const SkyEnv>(e);
  WeatherSystem* W = weatherOf(lv);
  f.dim = d; f.land = landOf(d);
  if (d == DIM_END) f.blockLightColor = vec3(0.90f, 0.84f, 1.0f);
  else if (d == DIM_NETHER) f.blockLightColor = vec3(1.0f, 0.62f, 0.38f);
  else if (d == DIM_SKYLANDS) f.blockLightColor = vec3(1.0f, 0.97f, 0.88f);
  else f.blockLightColor = vec3(1.0f, 0.85f, 0.62f);
  f.skyColor = e.zenith; f.horizonColor = e.horizon; f.fogColor = e.fog;
  f.daylight = e.day; f.minLight = e.minLight;
  f.sunDir = e.showSun || d == DIM_OVERWORLD ? e.sunDir : vec3(0, 1, 0);
  f.fogStart = fr.x; f.fogEnd = fr.y;
  // A shader pack draws its own air: light shafts, bloom fog, the tonemap. The game's fog would
  // flatten the far land to one colour before that, which is not how the pack is meant to look.
  // Water, lava, a cloud bank, mist and the dread wall stay, because the pack does not replace those.
  if (f.settings && !f.settings->shaderPack.empty() && !e.underwater && e.cloud <= 0.f && e.mist <= 0.01f && oldFog <= 0.01f) {
    f.fogStart = 1.0e6f;
    f.fogEnd = 2.0e6f;
    f.nearFog = vec3(0);
  }
  f.wind = e.wind;
  f.windDir = W ? vec2(-std::sin(W->windDir), -std::cos(W->windDir)) : vec2(1, 0);
  f.rain = e.raining; f.thunder = W && d == DIM_OVERWORLD ? W->thunderK : 0.f;
  f.flash = W && W->flashT > 0 ? std::min(1.f, W->flashT / 0.2f) : 0.f;
  f.mist = e.mist; f.sea = e.sea; f.cloudBank = e.cloud; f.underwater = e.underwater;
  {   // fog lying low in the valleys (not under water, not with a shader pack: it draws its own air)
    const bool hf = f.settings && f.settings->heightFog && f.settings->shaderPack.empty() && !e.underwater;
    // only under the open sky: in a cave or a closed room it fades away (eased, like the weather's fog above)
    float hfOpen = 1;
    if (realm == REALM_MAIN) if (World* w = lv.worldIfOpen(realm)) {
      const int sky = w->getLight(ifloor(f.cam.pos.x), ifloor(f.cam.pos.y), ifloor(f.cam.pos.z)) >> 4;
      static float eased = 1; const float want = std::clamp((sky - 3) / 9.f, 0.f, 1.f);
      if (primary) { eased += (want - eased) * 0.05f; hfOpen = eased; } else hfOpen = want;
    }
    f.heightFog = heightFogParams((float)f.cam.pos.y, isOverSky(d) ? (int)DIM_OVERWORLD : d, e.mist, f.rain, hf, hfOpen);
  }
  if (primary && W && f.settings) W->farRange = (float)std::max(f.settings->farTerrain, rd * 16);
  if (primary) skyT = f.time;
}

static int viewportH() { GLint vp[4]; glGetIntegerv(GL_VIEWPORT, vp); return vp[3]; }

void SkyRenderer::draw(const FrameCtx& f, bool behind) {
  const SkyEnv& e = f.sky ? *f.sky : env;
  // Full-screen triangle. It has no back face: leave culling off for this draw.
  // Vulkan's framebuffer winding does not match this triangle's OpenGL winding,
  // so leaving GL_CULL_FACE on drops the whole sky and the clear colour shows through.
  GLboolean cull = glIsEnabled(GL_CULL_FACE);
  glDisable(GL_DEPTH_TEST); glDepthMask(GL_FALSE); glDisable(GL_BLEND); glDisable(GL_CULL_FACE);
  // (behind the land: only the pixels it left empty are shaded, the sky's sums no longer run under every hill and wall)
  if (behind) { glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); }
  shader.use();
  f.apply(shader);
  shader.set("uInvViewProj", glm::inverse(f.cam.proj * mat4(mat3(f.cam.view))));
  shader.set("uZenith", e.zenith); shader.set("uHorizon", e.horizon);
  shader.set("uSunGlow", e.sunGlow); shader.set("uStars", e.stars); shader.set("uFakeStars", e.spaceSys && e.galaxySeed ? 0.f : 1.f); shader.set("uVoid", e.voidBelow ? 1.f : 0.f);
  shader.set("uStorm", e.hasStorm ? e.storm : vec4(0, 1, 1000, 0)); shader.set("uStormCol", e.stormCol);
  shader.set("uAurora", e.aurora); shader.set("uRainbow", e.rainbow); shader.set("uSkyT", (float)std::fmod(skyT, 10000.0));
  shader.set("uShowSun", e.showSun && !e.underwater ? 1.f : 0.f); shader.set("uSunFade", 1.f - e.cloud);
  { const int dl = g_settings ? g_settings->extra.value("dreamLight", 0) : 0; shader.set("uDream", dl <= 0 ? 0.f : dl >= 2 ? 1.6f : 1.f); }   // dreamlight.glsl's sky
  shader.set("uMoonPhase", e.moonPhase);
  shader.set("uHarvest", halloween() && f.land == DIM_OVERWORLD && e.moonPhase == 0 ? 1.f : 0.f);
  shader.set("uSunDir", e.sunDir);
  shader.set("uRealSky", e.realSky ? 1.f : 0.f);
  shader.set("uSpace", e.space ? 1.f : 0.f); shader.set("uSpin", e.spin);
  shader.set("uGlobeKind", (float)e.globeKind); shader.set("uGlobeDir", glm::normalize(e.globeDir)); shader.set("uGlobeDist", e.globeDist <= 0.f && g_roundRadius > 0 ? 0.f : std::max(1.01f, e.globeDist));
  // the Sky Kit: space's three bands, the sun's disc and glow, a land's own air, the world under the ship's paint
  shader.set("uSpaceGrad", e.spaceGrad ? 1.f : 0.f); shader.set("uGradK", e.gradK);
  shader.set("uPalTop", e.palTop); shader.set("uPalMid", e.palMid); shader.set("uPalBottom", e.palBottom); shader.set("uSysUp", e.sysUp);
  shader.set("uSunDisc", e.sunDisc); shader.set("uSunCol", e.sunCol);
  shader.set("uAirSky", e.airSky ? 1.f : 0.f); shader.set("uSkyLow", e.skyLow); shader.set("uSolar", e.solar); shader.set("uSpaceMix", e.spaceMix);
  {
    const BodyLook* L = e.space ? e.belowLook : nullptr;
    const GLuint tex = L ? skyBodyTexture(L) : 0, clouds = L ? skyBodyClouds(L) : 0;   // (while its picture is being painted: its plain colour)
    shader.set("uGlobeTexOn", !L ? 0.f : tex ? 1.f : 0.6f);
    if (L) {
      glActiveTexture(GL_TEXTURE0 + 15); glBindTexture(GL_TEXTURE_2D, tex);
      glActiveTexture(GL_TEXTURE0 + 11); glBindTexture(GL_TEXTURE_2D, clouds); glActiveTexture(GL_TEXTURE0);
      shader.set("uGlobeFlat", L->col[0]);
      shader.set("uGlobeTex", 15); shader.set("uGlobeClouds", 11); shader.set("uGlobePole", e.belowPole); shader.set("uGlobeSpin", e.belowSpin);
      shader.set("uGlobeAir", L->air * (L->airThick > 0 ? 1.f : 0.f)); shader.set("uGlobeThick", L->airThick); shader.set("uGlobeLight", e.sysLight);
      const double clock = std::fmod(f.time, 100000.0);
      shader.set("uGlobeCover", L->hasAir() && L->type != "gas" ? std::max(L->clouds, 0.15f) * 1.6f : 0.f);
      shader.set("uGlobeCloudSpin", e.belowSpin * 1.04f + (float)std::fmod(clock * 0.004, 6.2831853));
      shader.set("uGlobeFlow", L->type == "gas" ? (float)std::fmod(clock * 0.006, 628.0) : 0.f); shader.set("uGlobeGas", L->type == "gas" ? 1 : 0);
      shader.set("uGlobeRing", L->rings ? vec4(L->ringIn, L->ringOut, L->ringAlpha, 1) : vec4(0));
      shader.set("uGlobeRingA", L->ringCol[0]); shader.set("uGlobeRingB", L->ringCol[1]);
    }
  }
  // space's backdrop for the system this sky is of (painted a few strips a frame the first time it's wanted)
  {
    const GLuint bd = e.spaceSys && e.backK > 0.f ? spaceBackdrop(*e.spaceSys, skyPalette(e.spaceSys->palette)) : 0;
    shader.use();
    glActiveTexture(GL_TEXTURE0 + 14); glBindTexture(GL_TEXTURE_2D, bd);
    glActiveTexture(GL_TEXTURE0 + 12); glBindTexture(GL_TEXTURE_2D, spaceNoiseTexture()); glActiveTexture(GL_TEXTURE0);
    shader.set("uNoise", 12); shader.set("uBackdrop", 14); shader.set("uBackOn", bd ? 1.f : 0.f); shader.set("uBackK", e.backK);
    shader.set("uPix", 2.f / std::max(1.f, f.cam.proj[1][1] * (float)std::max(1, viewportH())));
    shader.set("uNSuns2", e.nSuns2);
    shader.set("uSun2[0]", e.sun2[0]); shader.set("uSun2[1]", e.sun2[1]); shader.set("uSun2Col[0]", e.sun2Col[0]); shader.set("uSun2Col[1]", e.sun2Col[1]);
    shader.set("uOwnRing", e.ownRing); shader.set("uOwnRingN", e.ownRingN); shader.set("uOwnRingA", e.ownRingA); shader.set("uOwnRingB", e.ownRingB);
    shader.set("uDeck", e.deck); shader.set("uDeckAlpha", e.deckAlpha); shader.set("uDeckLit", e.deckLit); shader.set("uDeckShade", e.deckShade); shader.set("uHalo", e.halo);
  }
  if (e.realSky) {
    shader.set("uMoonDir", e.moonDir); shader.set("uMoonSize", std::max(0.001f, e.moonSize)); shader.set("uEclipse", e.eclipse); shader.set("uLunarEclipse", e.lunarEclipse);
    shader.set("uStarRot", mat4(e.starRot)); shader.set("uNPlanets", e.nPlanets);
    static const char* PN[6] = {"uPlanet[0]", "uPlanet[1]", "uPlanet[2]", "uPlanet[3]", "uPlanet[4]", "uPlanet[5]"};
    static const char* PC[6] = {"uPlanetCol[0]", "uPlanetCol[1]", "uPlanetCol[2]", "uPlanetCol[3]", "uPlanetCol[4]", "uPlanetCol[5]"};
    for (int i = 0; i < e.nPlanets; i++) { shader.set(PN[i], e.planet[i]); shader.set(PC[i], e.planetCol[i]); }
  }
  glBindVertexArray(vao);
  glDrawArrays(GL_TRIANGLES, 0, 3);
  if (f.dim == DIM_END && e.endDensity > 0 && !e.underwater && endSky.init()) {
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    endSky.draw(f.cam.proj * mat4(mat3(f.cam.view)), e.beTicks, e.fog, e.endDensity, 1.f);
    glDisable(GL_BLEND);
  }
  glDepthMask(GL_TRUE); glEnable(GL_DEPTH_TEST);
  if (cull) glEnable(GL_CULL_FACE);
}

} // namespace dq
