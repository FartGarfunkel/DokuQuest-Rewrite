// sim/ship_fly.cpp — see ship_fly.h
#include "sim/ship_fly.h"
#include "sim/ship.h"
#include "sim/ship_builder.h"
#include "sim/ship_modules.h"
#include "sim/system_model.h"
#include "sim/space_places.h"
#include "sim/station_kind.h"
#include "sim/station_dock.h"
#include "sim/ship_damage.h"
#include "gen/station_realm.h"
#include "sim/tool_bench.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/content.h"
#include "sim/events.h"
#include "gen/ship_realm.h"
#include "gen/space_bodies.h"
#include "core/registry.h"
#include "world/world.h"
#include "world/dims.h"
#include "world/land.h"
#include <algorithm>
#include <map>

namespace dq {

using glm::dvec3; using glm::dmat3; using glm::dquat;

namespace {

constexpr double SEND_EVERY = 0.05;   // the pose to guests, 20 times a second

bool shipWorld(const Level& lv) { return lv.info.rules.is_object() && lv.info.rules.value("shipStart", false); }
json& shipRecOf(Level& lv) { json& d = lv.info.data["ship"]; if (!d.is_object()) d = json::object(); return d; }
std::string orbitKeyOf(Level& lv) { return shipRecOf(lv).value("orbit", std::string("home")); }
int bandBase() { return dimBase(DIM_OVERWORLD); }

// a body's size in blocks (its radius in the system's units, at the flight's scale); a body the model doesn't know: 1,000
double bodyRadiusBlocks(Level& lv, const std::string& key) {
  dvec3 c; dmat3 M; double r = 0;
  if (placeSkyFrame(lv.info, key, c, M, r)) return std::max(50.0, r * shipFlightNums().blocksPerUnit);
  return 1000;
}
// the frame a ship flies in out in space: centred on its body (which goes round its orbit) but with axes that stand still
// in the star system (the body's spin axis up), not the land's, which turns with the body's day. In it the system's
// bodies, its station and its places keep their ways as she turns and the day goes round; only her own motion moves them.
// The land's frame (placeSkyFrame) is used only at the edge, where she goes into a world's air or comes out of it.
}  // namespace
bool shipFlightFrame(const LevelInfo& info, const std::string& key, dvec3& c, dmat3& M, double& r, double ahead) {
  dmat3 land;
  if (!placeSkyFrame(info, key, c, land, r, ahead)) return false;
  const SystemModel* S = systemOfPlace(key);
  std::string place = key;
  if (const StarSystem* st = systemOfStation(key)) place = st->worlds.empty() ? std::string() : st->worlds[0];
  if (place == "station" || place == "waystation") place = "home";
  const int o = S ? S->find(place) : -1;
  dvec3 up = o >= 0 ? S->bodies[(size_t)o].pole : dvec3(0, 0, 1);
  up = glm::length(up) > 1e-9 ? glm::normalize(up) : dvec3(0, 0, 1);
  dvec3 x = glm::cross(up, std::fabs(up.z) < 0.9 ? dvec3(0, 0, 1) : dvec3(1, 0, 0)); x = glm::normalize(x);
  const dvec3 z = glm::cross(x, up);
  M = glm::transpose(dmat3(x, up, z));   // (system -> frame: its rows the frame's axes)
  return true;
}
namespace {
// the land's frame -> the flight's (now): what a pose over the land becomes out in space, and back
dmat3 landToFlight(const LevelInfo& info, const std::string& key) {
  dvec3 c, c2; dmat3 land, fl; double r;
  if (!placeSkyFrame(info, key, c, land, r) || !shipFlightFrame(info, key, c2, fl, r)) return dmat3(1);
  return fl * glm::transpose(land);
}
void poseTurned(ShipPose& s, const dmat3& T) { s.p = T * s.p; s.v = vec3(T * dvec3(s.v)); s.q = glm::normalize(glm::quat_cast(T) * s.q); }

// the realm of a body's land: the home world's is the main realm
int realmOfBody(const std::string& key) {
  if (key == "home") return REALM_MAIN;
  const BodyCard* b = bodyCard(key);
  return b ? b->realm : -1;
}
float gravityOf(const std::string& key) { const BodyCard* b = bodyCard(key); return b ? b->gravity : 1.f; }

ShipPose lerpPose(const ShipPose& a, const ShipPose& b, float k) {
  if (a.mode != b.mode || a.realm != b.realm || a.body != b.body) return b;
  ShipPose o = b;
  const double kd = k;
  o.p = a.p + (b.p - a.p) * kd;
  o.v = glm::mix(a.v, b.v, k);
  auto ang = [&](float x, float y) { float d = std::fmod(y - x + 3 * PI, 2 * PI) - PI; return x + d * k; };
  o.yaw = ang(a.yaw, b.yaw); o.pitch = ang(a.pitch, b.pitch); o.roll = ang(a.roll, b.roll);
  o.q = k <= 1.f ? glm::slerp(a.q, b.q, kd) : b.q;
  o.gear = glm::mix(a.gear, b.gear, std::min(1.f, k));
  o.speed = glm::mix(a.speed, b.speed, std::min(1.f, k));
  o.pulseSpeed = glm::mix(a.pulseSpeed, b.pulseSpeed, std::min(1.f, k));
  const float k1 = std::min(1.f, k);   // (the thrusters' show and the reticle eased between ticks)
  o.thr = glm::mix(a.thr, b.thr, k1); o.retro = glm::mix(a.retro, b.retro, k1); o.hover = glm::mix(a.hover, b.hover, k1); o.rcs = glm::mix(a.rcs, b.rcs, k1);
  o.aimY = glm::mix(a.aimY, b.aimY, k1); o.aimP = glm::mix(a.aimP, b.aimP, k1);
  return o;
}

}  // namespace

// ---- the system ----
struct ShipFly : LevelSystem {
  Level& lv;
  explicit ShipFly(Level& l) : lv(l) {
    if (!lv.events) return;
    // a guest at the helm: their input (checked: they sit at the helm aboard)
    hAct = lv.events->on("netAction", [this](const json& a) {
      if (!a.is_array() || a.size() < 3 || a[1] != "content" || !a[2].is_object()) return true;
      const std::string kind = a[2].value("k", std::string());
      if (kind == "launchFuel") {   // a guest's fuel cell on the drive core (checked: aboard, the cell in hand)
        for (Player* q : levelPlayers(lv, true)) if (a[0].is_string() && q->name == a[0].get<std::string>()) { shipLaunchRefill(lv, *q); break; }
        return true;
      }
      if (kind != "helm") return true;
      const std::string who = a[0].is_string() ? a[0].get<std::string>() : std::string();
      Player* p = nullptr;
      for (Player* q : levelPlayers(lv, true)) if (q->name == who) { p = q; if (!q->ghost) break; }
      if (!p || !atHelm(lv, *p)) return true;
      const json& m = a[2];
      HelmIn h;
      h.thrust = std::clamp(m.value("t", 0.f), 0.f, 1.f); h.brake = std::clamp(m.value("b", 0.f), 0.f, 1.f);
      h.roll = std::clamp(m.value("r", 0.f), -1.f, 1.f); h.up = std::clamp(m.value("u", 0.f), 0.f, 1.f); h.down = std::clamp(m.value("d", 0.f), 0.f, 1.f);
      h.boost = m.value("bo", false); h.pulse = m.value("pu", false); h.land = m.value("l", false);
      h.stick = m.value("sk", false); h.stickX = m.value("sx", 0.f); h.stickY = m.value("sy", 0.f);
      feed(*p, h, std::clamp(m.value("ay", 0.f), -1.f, 1.f), std::clamp(m.value("ap", 0.f), -1.f, 1.f));
      return true;
    });
  }
  ~ShipFly() override { if (lv.events && hAct) lv.events->off(hAct); }
  const char* name() const override { return "shipFly"; }
  int hAct = 0;

  bool loaded = false;
  ShipPose pose, prev;
  double tickAt = 0;
  std::map<int, GlobeMark> marks;
  HelmIn helm; float aimY = 0, aimP = 0; double helmAt = -10; u32 pilot = 0;
  double saveT = 0, sentAt = -10; std::string sentSig;
  std::string lastSay; double sayAt = -10;
  bool autoLand = false, pulseLatch = false, pushLatch = false;
  std::string justLeft;   // (the station it just undocked from: its reach doesn't take her back till she's well out)
  float lift = -1;   // the launch thrusters' charge (-1: not read yet: a full one)
  double searchT = 0; int searchN = 0; glm::dvec3 searchAt{0};   // (/ship touchdown looking round for ground that will take the legs)
  // a guest's: the last two poses heard and when
  ShipPose netFrom, netTo; double netAt = -1, netGap = SEND_EVERY;

  void load() {
    if (loaded) return;
    loaded = true;
    const json j = lv.info.data.is_object() && lv.info.data.contains("flight") && lv.info.data["flight"].is_object() ? lv.info.data["flight"] : json::object();
    pose = ShipPose::fromJson(j.value("pose", json()));
    if (!j.contains("pose")) { pose = ShipPose(); pose.body = orbitKeyOf(lv); }
    if (j.contains("marks") && j["marks"].is_object())
      for (auto& [k, v] : j["marks"].items()) if (v.is_array() && v.size() >= 4) marks[std::atoi(k.c_str())] = GlobeMark{v[0].get<double>(), v[1].get<double>(), v[2].get<double>(), v[3].get<double>()};
    autoLand = j.value("autoLand", false);
    lift = std::clamp(j.value("lift", shipFlightNums().launch.charge), 0.f, shipFlightNums().launch.charge);
    prev = pose; netFrom = netTo = pose;
  }
  void store() {
    json m = json::object();
    for (auto& [r, g] : marks) m[std::to_string(r)] = json::array({g.x, g.z, g.lam, g.phi});
    lv.info.data["flight"] = {{"pose", pose.toJson()}, {"marks", m}, {"autoLand", autoLand}, {"lift", lift}};
    writeDock(lv.info, pose);
  }
  void save(Level&) override { if (loaded && !lv.isRemote()) store(); }

  void feed(Player& p, const HelmIn& h, float ay, float ap) {
    helm = h; aimY += ay; aimP += ap; helmAt = nowSeconds(); pilot = p.id;
  }
  void say(const std::string& m, const char* tone = "") {
    if (m.empty() || (m == lastSay && nowSeconds() - sayAt < 3)) return;
    lastSay = m; sayAt = nowSeconds();
    if (std::getenv("DQ_FLY_DEBUG")) DQ_LOG("flight: %s", m.c_str());
    for (auto& e : lv.entities()) if (e && !e->removed && e->isPlayer() && (e->realm == REALM_SHIP || (pose.realm >= 0 && e->realm == pose.realm && e->id == pilot))) lv.fx->message(e->id, m, tone);
  }
  void sound(const char* n, float range = 60, float vol = 1) {
    const ShipLayout& L = shipLayoutOf(lv);
    const vec3 mid = vec3(L.lo + L.hi) * 0.5f + vec3(0.5f, (float)bandBase(), 0.5f);
    FxRealmScope fr(lv, REALM_SHIP); lv.fx->sound(n, mid, range, vol);
  }

  // ---- the bodies round the ship in space, in its frame body's land frame (blocks) ----
  std::vector<SpaceBody> bodiesNear(const std::string& frameKey) {
    std::vector<SpaceBody> out;
    const SystemModel* S = systemOfPlace(frameKey);
    dvec3 c0; dmat3 M; double r0;
    if (!S || !shipFlightFrame(lv.info, frameKey, c0, M, r0)) return out;
    const std::vector<dvec3> P = systemPositions(*S, lv.info);
    const double bpu = shipFlightNums().blocksPerUnit;
    for (size_t i = 0; i < S->bodies.size() && i < P.size(); i++) {
      const SysBody& b = S->bodies[i];
      SpaceBody sb; sb.key = b.key; sb.c = M * (P[i] - c0) * bpu; sb.r = b.radius * bpu;
      sb.landable = realmOfBody(b.key) >= 0 || b.key == "home";
      out.push_back(sb);
    }
    // the system's station and its places in space: where the pulse drive drops out short of them (not bodies of the frame)
    for (const std::string& key : stationsOfSystem(S->key)) {
      const StationKind* k = stationKind(key, (i32)lv.info.seed); glm::dvec3 at;
      if (k && stationPosition(*k, lv.info, at)) out.push_back({key, M * (at - c0) * bpu, std::max(5.0, stationRadiusUnits(*k) * bpu), false, false, true});
    }
    for (const SpacePlace& P : systemSpacePlaces(S->key, (i32)lv.info.seed)) {
      glm::dvec3 at;
      if (spacePlacePosition(lv.info, P.key, at)) out.push_back({P.key, M * (at - c0) * bpu, 30.0, false, false});
    }
    return out;
  }
  // the frame moved to another body (nearer now): the place, the way and the turn carried over
  bool rebase(const std::string& to) {
    dvec3 c0, c1; dmat3 M0, M1; double r;
    if (to == pose.body || !shipFlightFrame(lv.info, pose.body, c0, M0, r) || !shipFlightFrame(lv.info, to, c1, M1, r)) return false;
    const double bpu = shipFlightNums().blocksPerUnit;
    const dvec3 sys = c0 + glm::transpose(M0) * (pose.p / bpu);
    const dmat3 T = M1 * glm::transpose(M0);
    pose.p = M1 * (sys - c1) * bpu;
    pose.v = vec3(T * dvec3(pose.v));
    pose.q = glm::normalize(glm::quat_cast(T) * pose.q);
    pose.body = to;
    shipRecOf(lv)["orbit"] = to;
    return true;
  }

  // ---- the ground of the world the ship is in ----
  GroundFn groundFn(int realm) {
    World* w = &lv.world(realm);
    const int base = bandBase();
    return [w, base](double x, double z) {
      GroundSample g;
      const int xi = (int)std::floor(x), zi = (int)std::floor(z);
      if (!w->isLoaded(xi, base + 64, zi)) return g;
      g.known = true; g.top = base + 1;
      const Registry& R = reg();
      for (int y = base + 254; y > base; y--) {
        const BlockId b = w->getBlock(xi, y, zi);
        if (b == AIR) { if (landInside(w->getDens(xi, y, zi))) { g.top = y + 1; return g; } continue; }
        if (R.tLiquid[b]) { g.top = y + 1; g.water = true; return g; }
        if (R.tSolid[b] || landInside(w->getDens(xi, y, zi))) { g.top = y + 1; return g; }
      }
      return g;
    };
  }

  void tick(Level&, double dt) override {
    if (!shipWorld(lv)) return;
    load();
    if (lv.isRemote()) return;
    prev = pose; tickAt = nowSeconds();
    json& rec = shipRecOf(lv);
    const bool underWay = rec.contains("travel");
    // the pilot's input: fresh from the helm (a quarter second old at most: let go, the ship eases off)
    HelmIn in;
    bool piloted = false;
    if (nowSeconds() - helmAt < 0.3) {
      if (Entity* e = lv.entity(pilot); e && e->isPlayer() && atHelm(lv, *static_cast<Player*>(e))) { in = helm; in.aimYaw = aimY; in.aimPitch = aimP; piloted = true; }
    }
    aimY = aimP = 0;
    std::string why;
    const bool flyable = shipFlyable(lv, &why);
    if (underWay || pose.mode == FlyMode::Orbit) {
      if (pose.mode != FlyMode::Orbit) { pose = ShipPose(); }
      pose.mode = FlyMode::Orbit; pose.phase = FlyPhase::Idle; pose.body = orbitKeyOf(lv); pose.realm = -1;
      const bool push = in.thrust > 0.05f || in.brake > 0.05f || std::fabs(in.roll) > 0.05f || in.up > 0.05f || in.boost;   // (not sneak: that's getting up)
      if (pushLatch && piloted && !push) pushLatch = false;   // (just parked or docked: a fresh push takes her out, not the one still held; a stale helm proves nothing)
      if (!underWay && piloted && push && !pushLatch) {
        const std::string here = orbitKeyOf(lv);
        if (!flyable) say(why, "warn");
        else if (stationKind(here, (i32)lv.info.seed)) undock(here);
        else if (const SpacePlace* P = spacePlace(here, (i32)lv.info.seed)) leavePlace(*P);
        else if (shipFlightSpace(lv)) { say("The ship answers the helm: flying over " + shipOrbitName(lv), "rare"); sound("ship_engine_start", 40); pulseLatch = true; }
      }
      if (pose.mode == FlyMode::Orbit) { finish(dt); return; }
      if (pose.phase == FlyPhase::Undocking) { dockTick(dt); finish(dt); return; }
    }
    if (!piloted || !flyable) in = HelmIn();
    // the pulse drive answers a fresh press made in space (the lift held out of the air, or the push that woke the helm in
    // orbit, doesn't fire it)
    if (pulseLatch && piloted && !in.pulse) pulseLatch = false;
    if (pulseLatch) in.pulse = false;
    if (in.pulse && shipTechDamaged(lv, "pulse")) { say("The pulse drive is damaged: repair it (" + shipTechBillText("pulse") + ")", "warn"); in.pulse = false; }   // (sim/ship_damage.h)
    const int fuel = shipFuel(lv);
    FlyEvents ev;
    const ShipFlightNums& N = shipFlightNums();
    // the launch thrusters fill again by themselves (the ship's tech may hurry them: "launchRegen")
    lift = std::min(N.launch.charge, lift + N.launch.charge / std::max(1.f, N.launch.regenSeconds) * (float)dt * shipTechStat(lv, "launchRegen", 1.f));
    if (pose.mode == FlyMode::Space && (pose.phase == FlyPhase::Docking || pose.phase == FlyPhase::Undocking)) { dockTick(dt); finish(dt); return; }
    if (pose.mode == FlyMode::Space) {
      const std::vector<SpaceBody> B = bodiesNear(pose.body);
      flySpace(N, pose, in, B, fuel, (float)dt, ev);
      if (const BumpResult bump = shipBumpSpace(lv, pose, dt); bump.hit && bump.damage > 0) say("Bumped " + bump.what + ": thrown off it", "");   // (rocks, ships, hulls: sim/ship_damage.h)
      // the nearest body takes over the frame (a little nearer than the one it's in, so it doesn't flicker between them)
      double best = 1e18, here = 1e18; std::string bk;
      for (const SpaceBody& b : B) { if (!b.solid) continue; const double d = glm::length(b.c - pose.p) - b.r; if (b.key == pose.body) here = d; if (d < best) { best = d; bk = b.key; } }
      if (!bk.empty() && bk != pose.body && best < here * 0.8) rebase(bk);
      if (ev.entered) enter(pose.entryBody);
      else if (pose.phase == FlyPhase::Space || pose.phase == FlyPhase::Exit) nearPlaces(B);   // (a station's reach: docking; a field or a derelict: parked there)
      if (ev.pulseStart) { say("Pulse drive", "rare"); sound("ship_jump_charge", 60, 0.7f); }
      if (ev.pulseEnd && !ev.dry) sound("ship_arrive", 60, 0.6f);
    } else {
      if (pose.realm < 0) pose.realm = realmOfBody(pose.body);
      const GroundFn G = groundFn(pose.realm);
      const ShipFootprint fp = shipFootprint(lv);
      if (autoLand && pose.mode == FlyMode::Air && pose.phase == FlyPhase::Air) {   // (set down by /ship touchdown: lands by itself once the ground's in)
        const float qy = quarterYaw(pose.yaw);
        const LandCheck c = landingCheck(N, pose.p, qy, G, fp);
        if (c.ok) {
          pose.phase = FlyPhase::Landing; pose.t = 0; pose.from = pose.p; pose.to = landingSpot(pose.p, qy, c.footY, fp);
          pose.fromYaw = pose.yaw; pose.toYaw = qy; pose.speed = pose.climb = 0; autoLand = false; ev.landingStarted = true;
        } else if (c.why.find("isn't in sight") == std::string::npos && (searchT -= dt) <= 0 && searchN < 96) {   // (the ground there won't do: on round a widening spiral, giving the land time to come in)
          searchT = 0.2; searchN++;
          const double a = searchN * 0.7, r = 6.0 + searchN * 2.5;
          pose.p.x = searchAt.x + std::cos(a) * r; pose.p.z = searchAt.z + std::sin(a) * r;
        }
      }
      const bool noLaunch = shipTechDamaged(lv, "launcher");   // (the launch thrusters damaged: no take-off till they're repaired, sim/ship_damage.h)
      flyAir(N, pose, in, G, fp, bandBase(), gravityOf(pose.body), noLaunch ? 0.f : lift / std::max(0.1f, shipTechStat(lv, "launchCost", 1.f)), (float)dt, ev);
      if (noLaunch && ev.dry) ev.say = "The launch thrusters are damaged: repair them (" + shipTechBillText("launcher") + ") on the ship's status screen or at the drive";
      if (ev.launch > 0) lift = std::max(0.f, lift - ev.launch * shipTechStat(lv, "launchCost", 1.f));   // (efficient thrusters: less a take-off)
      if (ev.tookOff) { say("Lifting off", "rare"); sound("ship_liftoff", 60); sound("ship_gear_up", 30, 0.8f); }
      if (ev.landingStarted) { say("Coming in to land", ""); sound("ship_gear_down", 30, 0.8f); }
      if (ev.landed) { say("Touchdown on " + shipOrbitName(lv) + ". The ramp is down.", "rare"); sound("ship_touchdown", 60); sound("ship_ramp_down", 30, 0.8f); }
      if (ev.exited) leave();
    }
    if (ev.cells > 0) shipDebugFuel(lv, std::max(0, shipFuel(lv) - ev.cells));
    if (ev.dry) sound("ship_no_fuel", 30);
    if (!ev.say.empty()) say(ev.say, ev.dry ? "warn" : "");
    finish(dt);
  }
  void finish(double dt) {
    shipRecOf(lv)["orbit"] = pose.body;   // (the teleporter, the beacon, the nav table: where the ship is)
    shipRecOf(lv)["lift"] = (int)std::floor(lift);   // (the dash's and a guest's: whole points, so it changes now and then)
    if ((saveT += dt) >= 1.0) { saveT = 0; store(); }
  }
  // out of the air at the edge: over the globe
  void leave() {
    const int realm = pose.realm;
    GlobeMark& m = marks[realm];
    airToSpace(shipFlightNums(), pose, bodyRadiusBlocks(lv, pose.body), m);
    poseTurned(pose, landToFlight(lv.info, pose.body));   // (over the land as it turns now -> the system's still frame)
    pulseLatch = true;
    say("Out of the air: in space over " + shipOrbitName(lv), "rare");
    sound("ship_cruise_start", 60, 0.8f);
    store();
  }
  // ---- stations (sim/station_dock.h: the same path a trip's arrival takes) and the places in space ----
  static dmat3 dockTurn(float yaw, float pitch) { return dmat3(glm::rotate(glm::dmat4(1), (double)yaw, dvec3(0, 1, 0)) * glm::rotate(glm::dmat4(1), (double)pitch, dvec3(1, 0, 0))); }
  dvec3 anchorDesign() { return shipFootprint(lv).anchor - dvec3(0, bandBase(), 0); }
  // flying free (the body's land frame) -> a station's own frame (its blocks): the design's origin there, its yaw and pitch;
  // dist: the anchor from the station's middle
  bool flightToStation(const StationKind& k, vec3& origin, float& yaw, float& pitch, double& dist) {
    dvec3 c, at; dmat3 M, frame; double r;
    if (!shipFlightFrame(lv.info, pose.body, c, M, r) || !stationPosition(k, lv.info, at, &frame)) return false;
    const dvec3 sys = c + glm::transpose(M) * (pose.p / shipFlightNums().blocksPerUnit);
    const dvec3 q = dvec3(stationBodyCentre()) + glm::transpose(frame) * (sys - at) / STATION_UNITS_PER_BLOCK;
    const dvec3 f = glm::transpose(frame) * glm::transpose(M) * glm::mat3_cast(pose.q) * dvec3(0, 0, -1);
    yaw = (float)std::atan2(-f.x, -f.z); pitch = (float)std::asin(std::clamp(f.y, -1.0, 1.0));
    origin = vec3(q - dockTurn(yaw, pitch) * anchorDesign());
    dist = glm::length(q - dvec3(stationBodyCentre()));
    return true;
  }
  // out of a station's reach at the end of an undocking: flying free over the world it keeps station over
  void stationToFlight(const StationKind& k, const DockPose& P) {
    dvec3 c, at; dmat3 M, frame; double r;
    if (!shipFlightFrame(lv.info, k.world, c, M, r) || !stationPosition(k, lv.info, at, &frame)) { shipFlightToOrbit(lv); return; }
    const dmat3 R = dockTurn(P.yaw, P.pitch);
    const dvec3 sys = at + frame * (R * anchorDesign() + dvec3(P.origin) - dvec3(stationBodyCentre())) * STATION_UNITS_PER_BLOCK;
    ShipPose s; s.mode = FlyMode::Space; s.phase = FlyPhase::Space; s.body = k.world; s.gear = 0;
    s.p = M * (sys - c) * shipFlightNums().blocksPerUnit; s.q = glm::normalize(glm::quat_cast(M * frame * R)); s.speed = 30;
    pose = s; prev = s; shipRecOf(lv)["orbit"] = k.world; pulseLatch = true;
    say("Clear of " + k.name + ": flying over " + shipOrbitName(lv), "rare");
    store();
  }
  static void writeDock(LevelInfo& info, const ShipPose& s) {
    json& F = info.data["flight"];
    if (!F.is_object()) F = json::object();
    if (s.dockKey.empty() || (s.phase != FlyPhase::Docking && s.phase != FlyPhase::Undocking)) { F.erase("dock"); return; }
    F["dock"] = {{"st", s.dockKey}, {"o", json::array({s.dockO.x, s.dockO.y, s.dockO.z})}, {"yaw", s.dockYaw}, {"pitch", s.dockPitch}};
  }
  void dockTick(double dt) {
    const StationKind* k = stationKind(pose.dockKey, (i32)lv.info.seed);
    if (!k) { pose.phase = FlyPhase::Space; pose.dockKey.clear(); writeDock(lv.info, pose); return; }
    DockPose P;
    auto smooth = [](float t) { t = std::clamp(t, 0.f, 1.f); return t * t * (3 - 2 * t); };
    if (pose.phase == FlyPhase::Docking) {   // from where it came into reach to the approach point, then the station's path in
      pose.dockU = std::min(1.f, pose.dockU + (float)dt / 16.f);
      const float u = pose.dockU;
      if (u < 0.5f) {
        const DockPose A = dockPath(0.5f, STATION_BUILD_PAD);
        const float e = smooth(u / 0.5f);
        P.origin = glm::mix(pose.dockFrom, A.origin, e);
        const float dy = (float)std::remainder((double)A.yaw - pose.dockFromYaw, 2 * FPI);
        P.yaw = pose.dockFromYaw + dy * std::min(1.f, e * 1.6f); P.pitch = pose.dockFromPitch * (1 - e);
      } else P = dockPath(u, STATION_BUILD_PAD);
      if (u >= 1) {   // on the pad: docked as a trip leaves it (the workshop, the station's own ways in and out)
        shipRecOf(lv)["orbit"] = pose.dockKey;
        pose = ShipPose(); pose.body = shipRecOf(lv)["orbit"].get<std::string>(); prev = pose;
        writeDock(lv.info, pose);
        pushLatch = true;
        say("Docked at " + k->name + ". The pad beams you aboard the station; the helm takes her out again.", "rare");
        sound("ship_touchdown", 60); store();
        return;
      }
    } else {   // off the pad, turned to the mouth, out the way it came (the trip's leaving path)
      pose.dockU = std::min(1.f, pose.dockU + (float)dt / DOCK_LEAVE_S);
      const float lu = 1.f - pose.dockU * 0.66f;
      P = dockPath(lu, STATION_BUILD_PAD, +1);
      P.yaw = PI * smooth((lu - 0.9f) / 0.1f);
      if (pose.dockU >= 1) { justLeft = pose.dockKey; pose.dockKey.clear(); stationToFlight(*k, P); writeDock(lv.info, pose); return; }
    }
    pose.dockO = P.origin; pose.dockYaw = P.yaw; pose.dockPitch = P.pitch;
    writeDock(lv.info, pose);
  }
  void undock(const std::string& key) {
    for (auto& e : lv.entities()) if (e && !e->removed && e->isPlayer() && e->realm != REALM_SHIP && !static_cast<Player*>(e.get())->dead) {
      say(static_cast<Player*>(e.get())->name + " is still off the ship: she won't leave without them", "warn"); return;
    }
    pose = ShipPose(); pose.mode = FlyMode::Space; pose.phase = FlyPhase::Undocking; pose.body = key; pose.dockKey = key; pose.dockU = 0; pose.gear = 1;
    prev = pose;
    say("Undocking: off the pad and out through the mouth", "rare"); sound("ship_liftoff", 60);
  }
  void leavePlace(const SpacePlace& P) {
    dvec3 c, at; dmat3 M; double r;
    if (!shipFlightFrame(lv.info, P.body, c, M, r) || !spacePlacePosition(lv.info, P.key, at)) return;
    ShipPose s; s.mode = FlyMode::Space; s.phase = FlyPhase::Space; s.body = P.body; s.gear = 0;
    s.p = M * (at - c) * shipFlightNums().blocksPerUnit; s.speed = 20;
    pose = s; prev = s; shipRecOf(lv)["orbit"] = P.body; pulseLatch = true; justLeft = P.key;
    say("Away from " + P.name + ": flying over " + shipOrbitName(lv), "rare"); sound("ship_engine_start", 40);
    store();
  }
  // in a station's reach (2,000 of its blocks from its middle: the docking begins), or among a field's rocks or alongside
  // a derelict (parked there: what the nav table's trip would have done)
  void nearPlaces(const std::vector<SpaceBody>& B) {
    for (const SpaceBody& b : B) {
      if (b.solid) continue;
      if (const StationKind* k = stationKind(b.key, (i32)lv.info.seed)) {
        if (glm::length(b.c - pose.p) > 400) continue;   // (well out: not worth the frames)
        vec3 o; float y = 0, pt = 0; double d = 1e9;
        if (!flightToStation(*k, o, y, pt, d)) continue;
        if (b.key == justLeft) { if (d > 2600) justLeft.clear(); continue; }   // (just out of it: not taken straight back in)
        if (d > 2000) continue;
        pose.phase = FlyPhase::Docking; pose.dockKey = b.key; pose.dockU = 0; pose.dockFrom = o; pose.dockFromYaw = y; pose.dockFromPitch = pt;
        pose.dockO = o; pose.dockYaw = y; pose.dockPitch = pt; pose.speed = 0;
        say("In " + k->name + "'s reach: the docking beam has her", "rare"); sound("ship_tractor", 40);
        writeDock(lv.info, pose);
        return;
      }
      if (const SpacePlace* P = spacePlace(b.key, (i32)lv.info.seed)) {
        const double d = glm::length(b.c - pose.p);
        if (b.key == justLeft) { if (d > 700) justLeft.clear(); continue; }   // (just away from it: not parked straight back)
        if (d > (P->kind == 'f' ? 450.0 : 300.0)) continue;
        shipRecOf(lv)["orbit"] = P->key;
        pose = ShipPose(); pose.body = P->key; prev = pose; pushLatch = true;
        say(P->kind == 'f' ? "Parked among " + P->name + ": out on a spacewalk to mine; the helm takes her away" : "Alongside " + P->name + ": the teleporter reaches its hangar; the helm takes her away", "rare");
        sound("ship_arrive", 60); store();
        return;
      }
    }
  }
  // low over a body with land: into its air, over the land under the ship
  void enter(const std::string& key) {
    const BodyCard* card = bodyCard(key);
    if (card && shipRepairsDone(lv) < card->reach) {   // (the ship can't take that world's air yet: held off above it)
      const dvec3 d = glm::normalize(pose.p);
      if (key == pose.body) pose.p = d * (bodyRadiusBlocks(lv, key) * (1.0 + shipFlightNums().edge.entryAlt * 1.6));
      pose.speed = 0; pose.entryBody.clear();
      say("The hull can't take " + card->name + "'s air yet: more of the ship must be mended first", "warn");
      return;
    }
    if (key != pose.body) rebase(key);
    shipRecOf(lv)["orbit"] = key;
    const int realm = shipOrbitRealm(lv);   // (an open star's realms handed out: sim/ship.cpp)
    if (realm < 0 || realm == REALM_SHIP) { pose.entryBody.clear(); return; }
    lv.world(realm);
    poseTurned(pose, glm::transpose(landToFlight(lv.info, key)));   // (the system's still frame -> over the land as it turns now)
    spaceToAir(shipFlightNums(), pose, bodyRadiusBlocks(lv, key), marks[realm], realm, bandBase());
    pose.body = key; pose.entryBody.clear();
    say("Into " + shipOrbitName(lv) + "'s air", "rare");
    sound("ship_hull_creak", 40, 0.9f);
    store();
  }
};

namespace {
ShipFly* flyOf(Level& lv) { ShipFly* s = lv.system<ShipFly>(); if (s) s->load(); return s; }
}  // namespace

const ShipPose& shipPoseOf(Level& lv) {
  static const ShipPose none;
  ShipFly* s = flyOf(lv);
  if (!s) return none;
  return lv.isRemote() ? s->netTo : s->pose;
}

ShipPose shipPoseDrawn(Level& lv, double now) {
  ShipFly* s = flyOf(lv);
  if (!s) return ShipPose();
  if (lv.isRemote()) {
    if (s->netAt < 0) return s->netTo;
    const float k = (float)std::clamp((now - s->netAt) / std::max(0.02, s->netGap), 0.0, 1.5);
    return lerpPose(s->netFrom, s->netTo, k);
  }
  const float k = (float)std::clamp((now - s->tickAt) / TICK_DT, 0.0, 1.0);
  return lerpPose(s->prev, s->pose, k);
}

ShipFootprint shipFootprint(Level& lv) {
  ShipAssembly A;
  const bool has = shipAssemblyOf(lv, A);
  return shipFootprintOf(shipLayoutOf(lv), has ? &A : nullptr);
}

ShipFootprint shipFootprintOf(const ShipLayout& L, const ShipAssembly* A) {
  ShipFootprint fp;
  float ground = -1.95f; bool legs = false;
  if (A) for (const PlacedModule& m : A->mounts) if (m.def && m.def->kind == "legs") { const float g = m.params.value("ground", -1.95f); ground = legs ? std::min(ground, g) : g; legs = true; }
  const double base = bandBase();
  fp.anchor = dvec3((L.lo.x + L.hi.x + 1) * 0.5, base + SHIP_DECK_Y + ground, (L.lo.z + L.hi.z + 1) * 0.5);
  fp.lo = vec3(dvec3(L.lo.x, base + L.lo.y, L.lo.z) - fp.anchor);
  fp.hi = vec3(dvec3(L.hi.x + 1, base + L.hi.y + 1, L.hi.z + 1) - fp.anchor);
  fp.lo.y = std::max(fp.lo.y, 0.f);
  fp.legX = std::clamp((fp.hi.x - fp.lo.x) * 0.25f, 1.5f, 3.f);
  fp.legZ = std::clamp((fp.hi.z - fp.lo.z) * 0.25f, 3.f, 8.f);
  return fp;
}

bool shipOuterXform(Level& lv, ShipXform& out, const ShipPose* pose) {
  const ShipPose& s = pose ? *pose : shipPoseOf(lv);
  out = ShipXform();
  if (s.mode != FlyMode::Air && s.mode != FlyMode::Landed) return false;
  if (s.realm < 0) return false;
  out.on = true; out.realm = s.realm; out.p = s.p; out.R = s.turn();
  out.anchor = shipFootprint(lv).anchor;
  return true;
}

bool shipFlightSkyTurn(Level& lv, std::string& place, SkyTurn& out, const ShipPose* pose) {
  const ShipPose& s = pose ? *pose : shipPoseOf(lv);
  if (s.mode != FlyMode::Space) return false;
  dvec3 c; dmat3 M; double r;
  dmat3 land;
  if (!shipFlightFrame(lv.info, s.body, c, M, r) || !placeSkyFrame(lv.info, s.body, c, land, r)) return false;
  // the eye: the cockpit, a little ahead of the anchor (the canopy's view; the system's scale makes the rest nothing); the
  // sky turned from the land's axes (what the sky's view starts from) into the flight's still ones, then into the ship's
  out.eye = c + glm::transpose(M) * (s.p / shipFlightNums().blocksPerUnit);
  out.frame = glm::transpose(dmat3(glm::mat3_cast(s.q))) * M * glm::transpose(land);
  place = s.body;
  return true;
}

bool atHelm(Level& lv, const Player& p) {
  if (!p.riding || p.realm != REALM_SHIP) return false;
  const Entity* se = lv.entity(p.riding);
  if (!se || se->type != "seat" || !se->data.is_object()) return false;
  return reg().block(reg().blockId(se->data.value("block", std::string()))).has("helm");
}

bool shipFlyable(Level& lv, std::string* why) {
  auto no = [&](const char* w) { if (why) *why = w; return false; };
  if (!shipWorld(lv)) return no("It shows no ship to steer");
  if (shipInTransit(lv)) return no("Under way: the nav computer has the helm");
  if (!shipPowered(lv)) return no("Dead: there's no power. Throw the main breaker in the engine room first.");
  if (shipRepairsDone(lv) < shipRepairNo("cargo")) return no("The ship can't fly yet: the hull and the cargo beam come first");
  // (a damaged part never keeps her from the helm: it stops only itself, sim/ship_damage.h)
  const std::string o = orbitKeyOf(lv);
  (void)o;   // (docked at a station or parked at a field or a derelict: the helm takes her out: sim/ship_fly.cpp undock, leavePlace)
  return true;
}

namespace {
// the controller's look and moves read as the helm's: W / S (or the stick) thrust and brake, the triggers too, A / D roll,
// jump up (and lift off; in space, the pulse drive), sneak down (and land), sprint boost
HelmIn helmFrom(const PlayerInput& in) {
  HelmIn h;
  h.up = in.jump ? 1.f : 0.f; h.down = in.sneak ? 1.f : 0.f;
  h.boost = in.sprint; h.pulse = in.jump; h.land = in.sneak;
  h.aimYaw = in.freeLook ? 0.f : -in.lookX; h.aimPitch = in.freeLook ? 0.f : -in.lookY;   // (the mouse moves the reticle; free look holds it)
  if (in.padHelm) {   // the reference's pad: the left stick steers, the triggers throttle and brake, the bumpers roll, the right stick looks
    h.stick = true; h.stickX = std::clamp(in.mx, -1.f, 1.f); h.stickY = std::clamp(-in.mz, -1.f, 1.f);
    h.aimYaw = h.aimPitch = 0;
    h.thrust = std::clamp(std::max(in.padRT, in.attack ? 1.f : 0.f), 0.f, 1.f);
    h.brake = std::clamp(std::max(in.padLT, in.use ? 1.f : 0.f), 0.f, 1.f);
    h.roll = in.padChord ? 0.f : in.padRoll;
    h.pulse = in.jump || in.padChord;
    return h;
  }
  // keys and the mouse: W / S throttle and brake, A / D roll, the mouse the reticle
  h.thrust = std::clamp(std::max(0.f, -in.mz) + (in.attack ? 1.f : 0.f), 0.f, 1.f);
  h.brake = std::clamp(std::max(0.f, in.mz) + (in.use ? 1.f : 0.f), 0.f, 1.f);
  h.roll = std::clamp(in.mx, -1.f, 1.f);
  return h;
}
struct GuestHelm { double at = -10; float ay = 0, ap = 0; std::string sig; };
GuestHelm g_guestHelm;
}  // namespace

bool shipHelmInput(Level& lv, Player& p, const PlayerInput& in, float dt, bool* ownsSneak) {
  if (ownsSneak) *ownsSneak = false;
  if (!atHelm(lv, p) || !shipFlyable(lv)) return false;
  const ShipPose& s = shipPoseOf(lv);
  const bool flying = s.mode == FlyMode::Air || s.mode == FlyMode::Space;
  if (ownsSneak) *ownsSneak = s.mode == FlyMode::Air;
  HelmIn h = helmFrom(in);
  if (!flying) { h.aimYaw = h.aimPitch = 0; h.thrust = std::max(0.f, -in.mz); h.brake = std::max(0.f, in.mz); }   // (parked or landed: the look stays yours, the use is the seat's)
  if (lv.isRemote()) {   // a guest's helm: to the host, 15 times a second (the look's turn summed between)
    GuestHelm& G = g_guestHelm;
    G.ay += h.aimYaw; G.ap += h.aimPitch;
    const json m = {{"t", h.thrust}, {"b", h.brake}, {"r", h.roll}, {"u", h.up}, {"d", h.down}, {"bo", h.boost}, {"pu", h.pulse}, {"l", h.land}, {"sk", h.stick}, {"sx", h.stickX}, {"sy", h.stickY}};
    const std::string sig = m.dump();
    const double now = nowSeconds();
    if ((now - G.at > 1.0 / 15 && (sig != G.sig || G.ay != 0 || G.ap != 0)) || now - G.at > 0.2) {   // (changed, turning, or held: the host lets go of input older than 0.3 s)
      json a = m; a["ay"] = G.ay; a["ap"] = G.ap;
      contentAction(lv, p, "helm", a);
      G.at = now; G.ay = G.ap = 0; G.sig = sig;
    }
  } else if (ShipFly* f = flyOf(lv)) f->feed(p, h, h.aimYaw, h.aimPitch);
  if (flying) {   // the head on the glass ahead
    p.yaw += (0.f - std::remainder(p.yaw, 2 * PI)) * std::min(1.f, dt * 6.f);
    p.pitch += (-0.08f - p.pitch) * std::min(1.f, dt * 6.f);
  }
  (void)dt;
  return flying;
}

bool shipHelmSteers(Level& lv, const Player& p) {
  if (!atHelm(lv, p)) return false;
  const FlyMode m = shipPoseOf(lv).mode;
  return (m == FlyMode::Air || m == FlyMode::Space) && shipFlyable(lv);
}

ShipFlightInfo shipFlightInfo(Level& lv) {
  ShipFlightInfo I;
  const ShipPose& s = shipPoseOf(lv);
  I.mode = s.mode; I.phase = s.phase; I.body = s.body; I.gear = s.gear;
  I.speed = s.phase == FlyPhase::Pulse || s.phase == FlyPhase::PulseExit ? s.pulseSpeed : std::fabs(s.mode == FlyMode::Air || s.mode == FlyMode::Space ? glm::length(s.v) : 0.f);
  I.pulseCharge = s.phase == FlyPhase::PulseCharge ? std::clamp(s.pulseCharge / std::max(0.1f, shipFlightNums().pulse.charge), 0.f, 1.f) : 0.f;
  if (s.mode == FlyMode::Space) I.altitude = (float)(glm::length(s.p) - bodyRadiusBlocks(lv, s.body));
  else if ((s.mode == FlyMode::Air || s.mode == FlyMode::Landed) && s.realm >= 0 && lv.worldIfOpen(s.realm)) {
    if (ShipFly* f = flyOf(lv)) { const GroundSample g = f->groundFn(s.realm)(s.p.x, s.p.z); if (g.known) I.altitude = (float)(s.p.y - g.top); }
  }
  for (auto& e : lv.entities()) if (e && !e->removed && e->isPlayer() && atHelm(lv, *static_cast<Player*>(e.get()))) I.piloted = true;
  I.launch = shipLaunchCharge(lv); I.launchMax = shipFlightNums().launch.charge; I.launchCost = shipFlightNums().launch.cost * shipTechStat(lv, "launchCost", 1.f);
  return I;
}

float shipLaunchCharge(Level& lv) {
  if (lv.isRemote()) { const json& r = lv.info.data.value("ship", json::object()); return r.is_object() ? r.value("lift", shipFlightNums().launch.charge) : 0.f; }
  ShipFly* f = flyOf(lv);
  return f ? std::max(0.f, f->lift) : 0.f;
}

bool shipLaunchRefill(Level& lv, Player& p) {
  if (lv.isRemote()) { contentAction(lv, p, "launchFuel", json::object()); return true; }
  ShipFly* f = flyOf(lv);
  if (!f || p.realm != REALM_SHIP || p.held().empty() || p.held().id != "fuel_cell") return false;
  const ShipFlightNums& N = shipFlightNums();
  if (f->lift >= N.launch.charge - 0.5f) { lv.fx->message(p.id, "The launch thrusters are full (" + std::to_string((int)N.launch.charge) + ")"); return true; }
  f->lift = std::min(N.launch.charge, f->lift + N.launch.cellCharge);
  useUpHeld(p, 1);
  f->store(); shipRecOf(lv)["lift"] = (int)std::floor(f->lift);
  lv.fx->message(p.id, "The launch thrusters take the cell: " + std::to_string((int)f->lift) + "/" + std::to_string((int)N.launch.charge), "good");
  f->sound("ship_fuel_pour", 16, 0.8f);
  return true;
}

void shipFlightToOrbit(Level& lv) {
  ShipFly* f = flyOf(lv);
  if (!f) return;
  f->pose = ShipPose(); f->pose.body = orbitKeyOf(lv); f->prev = f->pose; f->autoLand = false;
  f->store();
}

bool shipFlightSpace(Level& lv) {
  ShipFly* f = flyOf(lv);
  if (!f || f->pose.mode != FlyMode::Orbit) return false;
  const std::string key = orbitKeyOf(lv);
  if (key == "waystation" || systemOfStation(key) || spacePlace(key, (i32)lv.info.seed)) return false;
  f->pose.body = key;
  orbitToSpace(shipFlightNums(), f->pose, bodyRadiusBlocks(lv, key));
  poseTurned(f->pose, landToFlight(lv.info, key));   // (the parked view's place over the land -> the system's still frame)
  f->prev = f->pose;
  f->store();
  return true;
}

bool shipFlightAim(Level& lv, const std::string& body) {
  ShipFly* f = flyOf(lv);
  if (!f || f->pose.mode != FlyMode::Space) return false;
  for (const SpaceBody& b : f->bodiesNear(f->pose.body)) if (b.key == body) {
    const glm::dvec3 d = glm::normalize(b.c - f->pose.p);
    const glm::dvec3 up = std::fabs(d.y) > 0.95 ? glm::dvec3(0, 0, 1) : glm::dvec3(0, 1, 0);
    const glm::dvec3 x = glm::normalize(glm::cross(d, up)), y = glm::cross(x, d);
    f->pose.q = glm::normalize(glm::quat_cast(glm::dmat3(x, y, -d)));   // (the nose, -z, on the body; level as near as it goes)
    f->pose.speed = 0; f->prev = f->pose;
    return true;
  }
  return false;
}

bool shipFlightTouchdown(Level& lv, const std::string& place, double x, double z, bool at, std::string* why) {
  ShipFly* f = flyOf(lv);
  if (!f) { if (why) *why = "no ship"; return false; }
  const int realm = realmOfBody(place);
  if (realm < 0) { if (why) *why = "no land there"; return false; }
  shipRecOf(lv)["orbit"] = place;
  shipRecOf(lv).erase("travel");
  const int r = shipOrbitRealm(lv);
  if (!at) {   // (its landing ground: the home world's start, a world's (0, 0))
    if (place == "home") { x = lv.info.spawn.x + 24; z = lv.info.spawn.z; } else { x = 0.5; z = 0.5; }
  }
  ShipPose s; s.mode = FlyMode::Air; s.phase = FlyPhase::Air; s.body = place; s.realm = r; s.gear = 0;
  s.p = dvec3(x, bandBase() + 200, z);
  f->pose = s; f->prev = s; f->autoLand = true; f->searchAt = s.p; f->searchN = 0; f->searchT = 0;
  lv.world(r);
  f->store();
  return true;
}

bool shipOuterGroundAt(Level& lv, glm::dvec3 shipPt, double& outerY, double& groundY) {
  ShipXform X;
  ShipFly* f = flyOf(lv);
  if (!f || !shipOuterXform(lv, X) || !lv.worldIfOpen(X.realm)) return false;
  const glm::dvec3 o = X.toOuter(shipPt);
  const GroundSample g = f->groundFn(X.realm)(o.x, o.z);
  if (!g.known) return false;
  outerY = o.y; groundY = g.top;
  return true;
}

bool shipBeamInRange(Level& lv) {
  const ShipPose& s = shipPoseOf(lv);
  if (s.mode != FlyMode::Space) return true;
  return glm::length(s.p) < bodyRadiusBlocks(lv, s.body) * 3.0;
}

glm::dvec3 shipPlaceToRealm(Level& lv, const std::string& place, glm::dvec3 v, bool dir, const ShipPose* pose) {
  const ShipPose& s = pose ? *pose : shipPoseOf(lv);
  if (s.mode != FlyMode::Space || s.phase == FlyPhase::Docking || s.phase == FlyPhase::Undocking) return v;
  const dmat3 T = glm::transpose(dmat3(glm::mat3_cast(s.q))) * landToFlight(lv.info, s.body);   // (the land's axes -> the still frame -> the ship's)
  if (dir || place != s.body) return T * v;
  const dvec3 spot = glm::normalize(dvec3(-0.104, 0.966, -0.19)) * (shipFlightNums().edge.park * bodyRadiusBlocks(lv, s.body));   // (where it parks over that world)
  return T * (spot + v) - glm::transpose(dmat3(glm::mat3_cast(s.q))) * s.p;
}

json shipFlightNetState(Level& lv) {
  ShipFly* f = flyOf(lv);
  if (!f || !shipWorld(lv)) return json();
  json j = f->pose.toJson();
  const std::string sig = j.dump();
  if (f->pose.mode == FlyMode::Orbit && sig == f->sentSig && nowSeconds() - f->sentAt < 2) return json();   // (parked: now and then)
  f->sentSig = sig; f->sentAt = nowSeconds();
  return j;
}

void shipFlightFromNet(Level& lv, const json& j) {
  ShipFly* f = flyOf(lv);
  if (!f || !j.is_object()) return;
  const double now = nowSeconds();
  f->netFrom = shipPoseDrawn(lv, now);
  f->netTo = ShipPose::fromJson(j);
  if (f->netAt > 0) f->netGap = std::clamp(now - f->netAt, 0.02, 0.25);
  f->netAt = now;
  f->pose = f->netTo;
  ShipFly::writeDock(lv.info, f->netTo);   // (the station's path for the sky and the station's drawing: sim/station_dock.h)
}

void registerShipFly() {
  registerLevelSystem([](Level& lv) -> std::shared_ptr<LevelSystem> { return std::make_shared<ShipFly>(lv); });
}

} // namespace dq
