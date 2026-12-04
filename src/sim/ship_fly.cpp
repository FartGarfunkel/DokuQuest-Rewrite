// sim/ship_fly.cpp — see ship_fly.h
#include "gen/sphere_gen.h"
#include <map>
#include "sim/ship_fly.h"
#include "sim/ship.h"
#include "sim/ship_builder.h"
#include "sim/ship_modules.h"
#include "sim/system_model.h"
#include "sim/space_places.h"
#include "sim/space_traffic.h"
#include "sim/ship_combat.h"
#include "common/seeds.h"
#include "sim/ship_hold.h"
#include "sim/ship_salvage.h"
#include "gen/asteroids.h"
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
int realmOfBody(const std::string& key);
// a round planet's layout when the body's realm is one (world/cube_sphere.h), else null
const CubeSphere* roundOf(Level& lv, int realm) {
  if (realm < 0 || realm == REALM_SHIP) return nullptr;
  const World& home = lv.world(REALM_MAIN);
  if (home.sphere.chunks <= 0) return nullptr;   // (a flat home world: its system's worlds are their painted globes)
  if (realm == REALM_MAIN) return &home.sphere;
  if (const World* w = lv.worldIfOpen(realm)) return w->sphere.chunks > 0 ? &w->sphere : nullptr;
  // (not opened yet: its layout as it will be: gen/sphere_gen.h roundBodyLayout)
  static std::map<std::string, CubeSphere> known;
  const BodyCard* b = bodyOfRealm(realm);
  if (!b) return nullptr;
  auto it = known.find(b->key);
  if (it == known.end()) it = known.emplace(b->key, roundBodyLayout(*b)).first;
  return &it->second;
}
double bodyRadiusBlocks(Level& lv, const std::string& key) {
  if (const CubeSphere* S = roundOf(lv, realmOfBody(key))) return S->radius;   // (a round planet: its real size)
  dvec3 c; dmat3 M; double r = 0;
  if (placeSkyFrame(lv.info, key, c, M, r)) return std::max(50.0, r * shipFlightNums().blocksPerUnit);
  return 30769;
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
      h.boost = m.value("bo", false); h.pulse = m.value("pu", false); h.land = m.value("l", false); h.fire = m.value("fi", false); h.pad = m.value("pd", false);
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
  CombatState combat;   // her own fight (sim/ship_combat.h): her shields, hull and heat, raiders, bolts
  bool track = false;   // (/ship fight track: the nose kept on the locked raider's lead, for playtests)
  std::map<std::pair<std::string, int>, float> rockDmg;   // (a field's rocks hit by her bolts: how much each has taken)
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
    combat.sh = j.value("sh", combat.sh); combat.hull = j.value("hull", combat.hull);
    prev = pose; netFrom = netTo = pose;
  }
  void store() {
    json m = json::object();
    for (auto& [r, g] : marks) m[std::to_string(r)] = json::array({g.x, g.z, g.lam, g.phi});
    lv.info.data["flight"] = {{"pose", pose.toJson()}, {"marks", m}, {"autoLand", autoLand}, {"lift", lift}, {"sh", combat.sh}, {"hull", combat.hull}};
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
      if (const CubeSphere* RS = roundOf(lv, realmOfBody(b.key))) sb.r = RS->radius;   // (a round planet: its real size)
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
    if (!piloted || !flyable) { const bool fi = piloted && in.fire, pd = in.pad; in = HelmIn(); in.fire = fi; in.pad = pd; }   // (a stalled drive still leaves her the cannon)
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
      if (pose.phase != FlyPhase::Pulse && pose.phase != FlyPhase::PulseExit) rockBumps(dt);   // (a field's rocks are solid: she glances off them, slowed; the pulse drive's field shoulders them aside)
      fight(in, piloted, dt);   // (her cannon, her shields, the raiders: sim/ship_combat.h)
      encounters(dt);           // (the pulse's: something met out in the dark)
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
      if (ev.landed) {   // (a hatch's ramp waits for its button on the airlock's wall: sim/ship_cross.cpp)
        if (shipRampHatch(lv)) { say("Touchdown on " + shipOrbitName(lv) + ". The ramp button is on the airlock's wall.", "rare"); sound("ship_touchdown", 60); }
        else { say("Touchdown on " + shipOrbitName(lv) + ". The ramp is down.", "rare"); sound("ship_touchdown", 60); sound("ship_ramp_down", 30, 0.8f); }
      }
      if (ev.exited) leave();
    }
    if (ev.cells > 0) shipDebugFuel(lv, std::max(0, shipFuel(lv) - ev.cells));
    if (ev.dry) sound("ship_no_fuel", 30);
    if (!ev.say.empty()) { say(ev.say, ev.dry ? "warn" : ""); if (std::getenv("DQ_FLY_DEBUG")) DQ_LOG("fly: %s", ev.say.c_str()); }
    finish(dt);
  }
  // ---- the pulse drive's encounters, the reference's (gcgameplayglobals PulseEncounter*; its table's standard ones,
  // metadata/simulation/scene/experiencespawntable PulseEncounters SPACE_EGG and DERELICT_1..3): every second after the
  // first in the drive, a roll by the star's colour (a yellow star 0.0033, red 0.0005, green and blue 0.001); met, the drive
  // stops hard (its StopPower) and the system's derelict freighter drifts ahead of her, its own place moved out here (its
  // hangar, its loot and its teleporter's reach as ever: sim/derelict.h). /ship encounter makes the next second meet it.
  double encT = 0; bool encForce = false;
  void encounters(double dt) {
    if (pose.phase != FlyPhase::Pulse) { encT = 0; return; }
    const double was = encT; encT += dt;
    if (!encForce && (encT < 1.0 || std::floor(encT) == std::floor(was))) return;   // (once a second, after the first)
    const SystemModel* S = systemOfPlace(pose.body);
    if (!S) return;
    const StarSystem* st = S->key == "home" ? nullptr : starSystem(S->key);
    const std::string cls = st ? st->cls : std::string("amber");
    const double chance = cls == "red" ? 0.0005 : (cls == "green" || cls == "blue") ? 0.001 : 0.0033;
    if (!encForce && frand() >= chance) return;
    encForce = false;
    const std::string dk = derelictKey(S->key);
    const SpacePlace* P = spacePlace(dk, (i32)lv.info.seed);
    if (!P) return;   // (no derelict in this system)
    const dvec3 fwd = pose.q * dvec3(0, 0, -1), up = pose.q * dvec3(0, 1, 0);
    const dvec3 q = pose.p + fwd * 3500.0 + up * 150.0;   // (ahead of her nose and a little over her line)
    dvec3 c0, cP; dmat3 M0, MP; double r;
    if (!shipFlightFrame(lv.info, pose.body, c0, M0, r) || !placeSkyFrame(lv.info, P->body, cP, MP, r)) return;
    const dvec3 sys = c0 + glm::transpose(M0) * (q / shipFlightNums().blocksPerUnit);
    spacePlaceMove(lv.info, dk, MP * (sys - cP) * SPACE_BLOCKS_PER_UNIT);
    pose.pulseSpeed = std::min(pose.pulseSpeed, 2500.f);   // (the encounter's hard stop, then the drop-out's last half second)
    pose.phase = FlyPhase::PulseExit; pose.t = 0; pose.pulseCool = shipFlightNums().pulse.cooldown; pose.pulseCharge = 0;
    say("Out of the pulse drive: something drifts in the dark ahead (" + P->name + ")", "rare");
    sound("ship_klaxon", 40, 0.5f); sound("ship_arrive", 60, 0.6f);
    store();
  }
  // ---- her own fight: the cannon from the helm, a raid's raiders as real ships, what's brought down into the hold ----
  dvec3 realmOf(dvec3 framePoint) { return shipFootprint(lv).anchor + shipFrameTurn(pose) * (framePoint - pose.p); }
  bool rockRay(dvec3 a, dvec3 b, std::string& field, int& rock, dvec3& at) {
    const SystemModel* S = systemOfPlace(pose.body);
    dvec3 c; dmat3 M; double r;
    if (!S || !placeSkyFrame(lv.info, pose.body, c, M, r)) return false;
    double best = 2;
    for (const SpacePlace& P : systemSpacePlaces(S->key, (i32)lv.info.seed)) {
      if (P.kind != 'f') continue;
      dvec3 pa, cw; dmat3 Mw; double rw;
      if (!spacePlacePosition(lv.info, P.key, pa) || !placeSkyFrame(lv.info, P.body, cw, Mw, rw)) continue;
      const dvec3 spot = M * (pa - c) * shipFlightNums().blocksPerUnit;
      if (glm::length(a - spot) > 40000) continue;
      const dmat3 W = M * glm::transpose(Mw);
      const std::vector<Rock>& R = spaceFieldRocks(P);
      for (size_t i = 0; i < R.size(); i++) {
        const dvec3 rc = spot + W * dvec3(R[i].at), d = b - a, m = a - rc;
        const double A = glm::dot(d, d), Bq = glm::dot(m, d), C = glm::dot(m, m) - (double)R[i].r * R[i].r;
        double t = C <= 0 ? 0 : -1;
        if (t < 0 && A > 1e-9) { const double disc = Bq * Bq - A * C; if (disc >= 0) { t = (-Bq - std::sqrt(disc)) / A; if (t > 1) t = -1; } }
        if (t >= 0 && t < best && !rockMined(lv.info, P.key, (int)i)) { best = t; field = P.key; rock = (int)i; at = a + d * t; }
      }
    }
    return best <= 1;
  }
  void fight(const HelmIn& in, bool piloted, double dt) {
    const CombatNums& C = combatNums();
    combatFit(C, combat, shipStat(lv, "firepower"), shipStat(lv, "shield"), 1 + shipTechStat(lv, "shipGun", 0.f), 1 + shipTechStat(lv, "shipShield", 0.f),
              shipTechStat(lv, "gunRate", 1.f), shipTechStat(lv, "gunHeat", 1.f), shipTechStat(lv, "shipScan", 1.f));   // (her modules and tech)
    {   // her guns: one at the nose bare, a pair out on her flanks with two or more gun modules fitted, firing in turn
      const ShipFootprint& fp = shipFootprint(lv);
      const int guns = std::clamp((int)std::lround(shipStat(lv, "firepower")), 1, 4);
      combat.muzzles.clear();
      if (guns < 2) combat.muzzles.push_back(vec3(0, 2.5f, fp.lo.z - 1));
      else for (int g = 0; g < guns; g++) combat.muzzles.push_back(vec3((g % 2 ? 1 : -1) * fp.hi.x * (g < 2 ? 0.85f : 0.45f), g < 2 ? 2.f : 4.f, fp.lo.z * (g < 2 ? 0.7f : 0.9f)));
    }
    // a raid where she is: its raiders drop out of a red flash as real ships
    const PirateRaid R = pirateRaid(lv.info);
    if (combat.raid && (!R.on || R.seed != combat.raid)) { combat.raid = 0; combat.ships.clear(); }   // (the raid over or left behind)
    if (R.on && R.place == pose.body && combat.raid != R.seed) {
      combat.raid = R.seed; combat.ships.clear();
      combatSpawn(C, combat, pose, std::max(1, R.count), R.seed);
      say("Pirates! They drop out of a red flash: fight them off or run", "warn"); sound("ship_klaxon", 60);
      for (const CombatShip& sh : combat.ships) { FxRealmScope fr(lv, REALM_SHIP); lv.fx->particles("flash", vec3(realmOf(sh.p)), 12); }
    }
    if (track && pose.phase == FlyPhase::Space) {   // (the playtests' gunner: the nose turned on the nearest raider's lead, 120 degrees a second)
      const int t = combatPickTarget(C, combat, pose) >= 0 ? combatPickTarget(C, combat, pose) : -1;
      const CombatShip* aim = nullptr; double best = 1e18;
      for (const CombatShip& e : combat.ships) if (e.state < CombatShip::GONE && (e.id == t || (t < 0 && glm::length(e.p - pose.p) < best))) { aim = &e; best = glm::length(e.p - pose.p); if (e.id == t) break; }
      if (aim) {
        const dvec3 d = glm::normalize(combatLead(C, *aim, pose.p) - pose.p);
        const dvec3 up = std::fabs(d.y) > 0.95 ? dvec3(0, 0, 1) : dvec3(0, 1, 0);
        const dvec3 x = glm::normalize(glm::cross(d, up)), y = glm::cross(x, d);
        const glm::dquat want = glm::normalize(glm::quat_cast(dmat3(x, y, -d)));
        const double ang = 2 * std::acos(std::clamp(std::fabs(glm::dot(pose.q, want)), 0.0, 1.0)), step = glm::radians(120.0) * dt;
        pose.q = glm::normalize(ang <= step ? want : glm::slerp(pose.q, want, step / ang));
      }
    }
    CombatIn ci; ci.fire = piloted && in.fire && pose.phase != FlyPhase::Pulse; ci.pad = in.pad;
    if (std::getenv("DQ_FLY_DEBUG") && std::fmod(combat.t, 1.0) < dt) DQ_LOG("fight: piloted %d fire %d pad %d phase %s ships %zu fired %d", (int)piloted, (int)in.fire, (int)in.pad, flyPhaseName(pose.phase), combat.ships.size(), combat.fired);
    CombatEvents ev;
    combatStep(C, combat, pose, ci, (float)dt, ev, [this](dvec3 a, dvec3 b, std::string& f, int& k, dvec3& at) { return rockRay(a, b, f, k, at); });
    combat.at = nowSeconds();
    if (ev.shieldHits) sound("ship_shield_hit", 50, 0.8f);
    if (ev.hullHits) { sound("ship_hull_hit", 60, 0.9f); FxRealmScope fr(lv, REALM_SHIP); lv.fx->particles("crit", vec3(shipRealmMiddle(lv)), 6); }
    if (ev.fault && shipFaultKind(lv).empty()) shipStartFault(lv, "leak");   // (the hull holed: a leak to patch; the drive keeps going)
    if (ev.overheat) { say("The cannon has overheated: let it cool", "warn"); sound("ship_warning", 30, 0.7f); }
    for (const dvec3& h : ev.hits) { FxRealmScope fr(lv, REALM_SHIP); lv.fx->particles("crit", vec3(realmOf(h)), 4); }
    for (size_t i = 0; i < ev.down.size(); i++) {   // brought down: its wreck's salvage and the bounty into the hold
      const vec3 at = vec3(realmOf(ev.downAt[i]));
      { FxRealmScope fr(lv, REALM_SHIP); lv.fx->particles("explosion", at, 8); lv.fx->particles("smoke", at, 30); lv.fx->sound("explode", at, 600, 1.f, 0.8f); }
      std::string got;
      const SalvageLoot L = salvageRoll("pirate_loot", seeds::child(combat.raid, 100 + (u64)ev.down[i], Purpose::Loot));
      for (const ItemStack& st : L.items) { shipHoldPut(lv, st); if (reg().item(st.id)) got += (got.empty() ? "" : ", ") + std::to_string(st.n) + " " + reg().item(st.id)->name; }
      const int bounty = C.bountyCoins * (1 + systemConflict(lv.info, systemOfPlace(pose.body) ? systemOfPlace(pose.body)->key : std::string("home")));
      if (reg().item("gold_coin")) shipHoldPut(lv, ItemStack("gold_coin", bounty));
      say("A pirate breaks apart. Into the hold: " + (got.empty() ? std::string("") : got + " and ") + "a bounty of " + std::to_string(bounty) + " gold", "good");
    }
    for (auto& [field, rock] : ev.rocks) {   // her bolts on a field's rocks: enough of them and one breaks, its yield into the hold
      const SpacePlace* F = spacePlace(field, (i32)lv.info.seed);
      if (!F || rock < 0) continue;
      const std::vector<Rock>& RR = spaceFieldRocks(*F);
      if (rock >= (int)RR.size()) continue;
      float& d = rockDmg[{field, rock}];
      d += C.gunDamage * combat.gunMul;
      dvec3 c, pa, cw; dmat3 M, Mw; double r;
      vec3 at = vec3(shipRealmMiddle(lv));
      if (placeSkyFrame(lv.info, pose.body, c, M, r) && spacePlacePosition(lv.info, field, pa) && placeSkyFrame(lv.info, F->body, cw, Mw, r))
        at = vec3(realmOf(M * (pa - c) * shipFlightNums().blocksPerUnit + M * glm::transpose(Mw) * dvec3(RR[(size_t)rock].at)));
      if (d < rockHealth(RR[(size_t)rock].kind)) { FxRealmScope fr(lv, REALM_SHIP); lv.fx->particles("crit", at, 3); continue; }
      rockDmg.erase({field, rock});
      const std::string got = spaceRockBreakToHold(lv, field, rock, at);
      say(got.empty() ? "The rock breaks apart: nothing worth keeping in it" : "The rock breaks apart. Into the hold: " + got, "good");
    }
    if (combat.raid && R.on && R.seed == combat.raid && !combat.fighting()) {   // all down or gone: the raid is over
      pirateRaidEnd(lv); say(ev.down.empty() && !ev.fled.empty() ? "The last of the raiders runs" : "The raiders are driven off", "good");
    }
    if (combat.hull <= 0) {   // beaten: they take a share of the hold and break off; the hull holds at a quarter
      const std::string took = pirateTakeShare(lv, 0.1f);
      for (CombatShip& sh : combat.ships) if (sh.state < CombatShip::FLEE) { sh.state = CombatShip::FLEE; sh.stateT = 0; }
      combat.hull = combat.hullMax * 0.25f;
      say(took.empty() ? "The hull is failing: the pirates break off" : "The hull is failing: the pirates break off with " + took + " from the hold", "warn");
    }
  }
  void finish(double dt) {
    if (pose.mode != FlyMode::Space && (!combat.ships.empty() || !combat.bolts.empty())) { combat.ships.clear(); combat.bolts.clear(); }
    shipRecOf(lv)["orbit"] = pose.body;   // (the teleporter, the beacon, the nav table: where the ship is)
    shipRecOf(lv)["lift"] = (int)std::floor(lift);   // (the dash's and a guest's: whole points, so it changes now and then)
    if ((saveT += dt) >= 1.0) { saveT = 0; store(); }
  }
  // out of the air at the edge: over the globe
  void leave() {
    const int realm = pose.realm;
    GlobeMark& m = marks[realm];
    if (const CubeSphere* S = roundOf(lv, realm)) airToSpaceRound(shipFlightNums(), pose, *S);   // (a round planet: exact)
    else airToSpace(shipFlightNums(), pose, bodyRadiusBlocks(lv, pose.body), m);
    poseTurned(pose, landToFlight(lv.info, pose.body));   // (over the land as it turns now -> the system's still frame)
    pulseLatch = true;
    say("Out of the air: in space over " + shipOrbitName(lv), "rare");
    sound("ship_cruise_start", 60, 0.8f);
    store();
  }
  // ---- a field's rocks, flying free among them: each solid, the hull's middle kept off it, the way into it taken off and
  // most of the speed with it (a bump, a creak), the pulse drive knocked out ----
  double bumpAt = -10;
  void rockBumps(double dt) {
    (void)dt;
    const SystemModel* S = systemOfPlace(pose.body);
    if (!S) return;
    dvec3 c; dmat3 M; double r;
    if (!placeSkyFrame(lv.info, pose.body, c, M, r)) return;
    const dvec3 mid = pose.p + glm::mat3_cast(pose.q) * dvec3(0, 3, 0);   // (the hull's middle, over the anchor)
    constexpr double SHIP_R = 8;
    for (const SpacePlace& P : systemSpacePlaces(S->key, (i32)lv.info.seed)) {
      if (P.kind != 'f') continue;
      dvec3 at, cw; dmat3 Mw; double rw;
      if (!spacePlacePosition(lv.info, P.key, at) || !placeSkyFrame(lv.info, P.body, cw, Mw, rw)) continue;
      const dvec3 spot = M * (at - c) * shipFlightNums().blocksPerUnit;
      if (glm::length(mid - spot) > 40000) continue;
      const dmat3 W = M * glm::transpose(Mw);   // (the field's land axes -> the frame's)
      const std::vector<Rock>& R = spaceFieldRocks(P);
      for (size_t i = 0; i < R.size(); i++) {
        const dvec3 rc = spot + W * dvec3(R[i].at);
        const dvec3 d = mid - rc; const double dist = glm::length(d), reach = R[i].r + SHIP_R;
        if (dist >= reach || dist < 1e-6 || rockMined(lv.info, P.key, (int)i)) continue;
        const dvec3 n = d / dist;
        pose.p += n * (reach - dist);
        const vec3 nv = vec3(n);
        const float into = glm::dot(pose.v, nv);
        if (into < 0) pose.v -= nv * into;
        pose.speed *= 0.35f;
        if (nowSeconds() - bumpAt > 0.6) { bumpAt = nowSeconds(); sound("ship_hull_hit", 40, 0.9f); say("She glances off a rock", "warn"); }
      }
    }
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
        if (glm::length(b.c - pose.p) > 2600) continue;   // (well out: not worth the frames)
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
      if (key == pose.body) pose.p = d * (bodyRadiusBlocks(lv, key) + shipFlightNums().edge.entryAlt * 1.6 + 200.0);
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
    if (const CubeSphere* S = roundOf(lv, realm)) spaceToAirRound(shipFlightNums(), pose, *S, realm, bandBase());
    else spaceToAir(shipFlightNums(), pose, bodyRadiusBlocks(lv, key), marks[realm], realm, bandBase());
    pose.body = key; pose.entryBody.clear();
    say("Into " + shipOrbitName(lv) + "'s air", "rare");
    sound("ship_hull_creak", 40, 0.9f);
    store();
  }
};

namespace {
ShipFly* flyOf(Level& lv) { ShipFly* s = lv.system<ShipFly>(); if (s) s->load(); return s; }
}  // namespace

bool shipLandBelow(Level& lv, int& realm, glm::dvec3& at, const ShipPose* pose) {
  ShipFly* f = flyOf(lv);
  if (!f) return false;
  ShipPose s = pose ? *pose : shipPoseOf(lv);
  if (s.mode != FlyMode::Space || s.phase == FlyPhase::Pulse || s.phase == FlyPhase::Docking || s.phase == FlyPhase::Undocking) return false;
  realm = realmOfBody(s.body);
  if (realm < 0 || realm == REALM_SHIP) return false;
  const double R = bodyRadiusBlocks(lv, s.body), alt = glm::length(s.p) - R;
  if (alt < 0 || alt > 3000) return false;
  poseTurned(s, glm::transpose(landToFlight(lv.info, s.body)));
  if (const CubeSphere* S = roundOf(lv, realm)) spaceToAirRound(shipFlightNums(), s, *S, realm, bandBase());
  else spaceToAir(shipFlightNums(), s, R, f->marks[realm], realm, bandBase());
  at = s.p;
  return true;
}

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

bool shipParkedOverXform(Level& lv, ShipXform& out, const ShipPose* pose) {
  out = ShipXform();
  if (!shipWorld(lv) || shipInTransit(lv)) return false;
  ShipPose s = pose ? *pose : shipPoseOf(lv);
  if (s.body.empty()) return false;
  const int realm = realmOfBody(s.body);
  if (realm < 0 || realm == REALM_SHIP) return false;
  const CubeSphere* S = roundOf(lv, realm);
  if (!S) return false;
  const dmat3 LF = landToFlight(lv.info, s.body);
  if (s.mode == FlyMode::Orbit) {   // (where shipRoundPlanetFrame parks her: the bridge's view and the hull seen from below agree)
    s.p = LF * (glm::normalize(dvec3(-0.104, 0.966, -0.19)) * (shipFlightNums().edge.park * bodyRadiusBlocks(lv, s.body)));
    s.q = dquat(1, 0, 0, 0); s.v = vec3(0); s.mode = FlyMode::Space; s.phase = FlyPhase::Space;
  }
  if (s.mode != FlyMode::Space || s.phase == FlyPhase::Pulse || s.phase == FlyPhase::Docking || s.phase == FlyPhase::Undocking) return false;
  poseTurned(s, glm::transpose(LF));   // (the system's still frame -> over the land as it turns now)
  const double alt = glm::length(s.p) - S->radius;
  if (alt < 0 || alt > 4000) return false;
  spaceToAirRound(shipFlightNums(), s, *S, realm, bandBase());
  s.p.y = (double)(bandBase() + SEA_LEVEL) + alt;   // (its real height over the sea, not the air's entry height)
  out.on = true; out.realm = realm; out.p = s.p; out.R = s.turn();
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
  if (!shipPowered(lv)) return no("Dead: there's no power. Reboot the ship's mind at the wall terminal first.");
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
    h.thrust = std::clamp(in.padRT, 0.f, 1.f);
    h.fire = in.padFire; h.pad = true;   // (the reference's pad: A shoots)
    h.brake = std::clamp(std::max(in.padLT, in.use ? 1.f : 0.f), 0.f, 1.f);
    h.roll = in.padChord ? 0.f : in.padRoll;
    h.pulse = in.padChord;   // (the reference's pad: both bumpers pulse; A shoots)
    return h;
  }
  // keys and the mouse: W / S throttle and brake, A / D roll, the mouse the reticle
  h.thrust = std::clamp(std::max(0.f, -in.mz), 0.f, 1.f);
  h.fire = in.attack;   // (the reference: the left button shoots; W is the throttle)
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
    const json m = {{"t", h.thrust}, {"b", h.brake}, {"r", h.roll}, {"u", h.up}, {"d", h.down}, {"bo", h.boost}, {"pu", h.pulse}, {"l", h.land}, {"fi", h.fire}, {"pd", h.pad}, {"sk", h.stick}, {"sx", h.stickX}, {"sy", h.stickY}};
    const std::string sig = m.dump();
    const double now = nowSeconds();
    if ((now - G.at > 1.0 / 15 && (sig != G.sig || G.ay != 0 || G.ap != 0)) || now - G.at > 0.2) {   // (changed, turning, or held: the host lets go of input older than 0.3 s)
      json a = m; a["ay"] = G.ay; a["ap"] = G.ap;
      contentAction(lv, p, "helm", a);
      G.at = now; G.ay = G.ap = 0; G.sig = sig;
    }
  } else if (ShipFly* f = flyOf(lv)) f->feed(p, h, h.aimYaw, h.aimPitch);
  // (the head at the helm: sim/controller.cpp's helm look alone, straight out of the glass with the free look's offset
  // easing back; a second pull here fought it every frame by the frame's own length: the free look shook)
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

std::string shipFlightLineNote(Level& lv, const std::string& key) {
  ShipFly* f = flyOf(lv);
  if (!f || f->pose.mode != FlyMode::Space) return "";
  const std::vector<SpaceBody> B = f->bodiesNear(f->pose.body);
  glm::dvec3 to(0); bool found = false;
  for (const SpaceBody& b : B) if (b.key == key) { to = b.c; found = true; }
  if (!found) return "";
  const glm::dvec3 a = f->pose.p, d = to - a;
  const double L = glm::length(d);
  char at[96]; snprintf(at, sizeof at, " away, at %.0f %.0f %.0f", to.x, to.y, to.z);
  std::string out = std::to_string((int)std::lround(L)) + at;
  for (const SpaceBody& b : B) {
    if (!b.solid || b.key == key) continue;
    const double t = std::clamp(glm::dot(b.c - a, d) / std::max(1e-9, L * L), 0.0, 1.0);
    const double miss = glm::length(a + d * t - b.c) - b.r;
    if (miss < 20000) out += "; the line passes " + std::to_string((int)std::lround(miss)) + " over " + b.key;
  }
  return out;
}

bool shipFightTrack(Level& lv, bool on) { ShipFly* f = flyOf(lv); if (!f) return false; f->track = on; return true; }

bool shipFlightAimAt(Level& lv, glm::dvec3 at) {
  ShipFly* f = flyOf(lv);
  if (!f || f->pose.mode != FlyMode::Space || glm::length(at - f->pose.p) < 1) return false;
  const glm::dvec3 d = glm::normalize(at - f->pose.p);
  const glm::dvec3 up = std::fabs(d.y) > 0.95 ? glm::dvec3(0, 0, 1) : glm::dvec3(0, 1, 0);
  const glm::dvec3 x = glm::normalize(glm::cross(d, up)), y = glm::cross(x, d);
  f->pose.q = glm::normalize(glm::quat_cast(glm::dmat3(x, y, -d)));
  f->pose.speed = 0; f->prev = f->pose;
  return true;
}

void shipPulseEncounterNext(Level& lv) { if (ShipFly* f = flyOf(lv)) f->encForce = true; }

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

bool shipPlaceFrame(Level& lv, const SpacePlace& P, glm::dmat3& T, glm::dvec3& off, const ShipPose* pose) {
  const ShipPose& s = pose ? *pose : shipPoseOf(lv);
  if (s.mode == FlyMode::Orbit) {
    if (shipOrbitKey(lv) != P.key || shipInTransit(lv)) return false;
    T = dmat3(1); off = dvec3(0); return true;
  }
  if (s.mode != FlyMode::Space || s.phase == FlyPhase::Docking || s.phase == FlyPhase::Undocking) return false;
  dvec3 c, at; dmat3 M; double r;
  if (!placeSkyFrame(lv.info, s.body, c, M, r) || !spacePlacePosition(lv.info, P.key, at)) return false;
  const SystemModel* A = systemOfPlace(s.body), *B = systemOfPlace(P.key);
  if (!A || A != B) return false;
  T = glm::transpose(dmat3(glm::mat3_cast(s.q)));
  off = T * (M * (at - c) * shipFlightNums().blocksPerUnit - s.p);
  // (the place's world's land axes and the frame body's are not the same: turned into the frame's)
  dvec3 cw; dmat3 Mw; double rw;
  if (placeSkyFrame(lv.info, P.body, cw, Mw, rw)) T = T * M * glm::transpose(Mw);
  return true;
}

double shipDistanceTo(Level& lv, const std::string& key) {
  const ShipPose& s = shipPoseOf(lv);
  if (s.mode != FlyMode::Space) return -1;
  dvec3 c, at; dmat3 M; double r;
  if (!placeSkyFrame(lv.info, s.body, c, M, r)) return -1;
  if (const StationKind* k = stationKind(key, (i32)lv.info.seed)) { if (!stationPosition(*k, lv.info, at)) return -1; }
  else if (!spacePlacePosition(lv.info, key, at) && !placePosition(key, lv.info, at)) return -1;
  return glm::length(M * (at - c) * shipFlightNums().blocksPerUnit - s.p);
}

const CombatState& shipCombatOf(Level& lv) { static const CombatState none; ShipFly* f = flyOf(lv); return f ? f->combat : none; }
bool shipRoundPlanetFrame(Level& lv, double now, dmat3& T, dvec3& off, const CubeSphere*& S, int* realmOut) {
  ShipPose pose = shipPoseDrawn(lv, now);
  if (pose.mode == FlyMode::Orbit && !pose.body.empty() && !shipInTransit(lv)) {
    // parked in orbit (the start over the home world): the planet under her where she parks (as shipPlaceToRealm), so
    // the real planet is seen below from the bridge
    const dvec3 spot = glm::normalize(dvec3(-0.104, 0.966, -0.19)) * (shipFlightNums().edge.park * bodyRadiusBlocks(lv, pose.body));
    pose.mode = FlyMode::Space; pose.q = glm::dquat(1, 0, 0, 0); pose.p = landToFlight(lv.info, pose.body) * spot;
  }
  if (pose.mode != FlyMode::Space || pose.body.empty()) return false;
  const int realm = realmOfBody(pose.body);
  if (realmOut) *realmOut = realm;
  S = roundOf(lv, realm);
  if (!S) return false;
  const dmat3 LF = landToFlight(lv.info, pose.body);
  off = shipFrameToRealm(lv, dvec3(0), pose);
  T = shipFrameTurn(pose) * LF;
  return true;
}
dmat3 shipFrameTurn(const ShipPose& s) { return s.mode == FlyMode::Space ? glm::transpose(dmat3(glm::mat3_cast(s.q))) : dmat3(1); }
dvec3 shipFrameToRealm(Level& lv, dvec3 frameP, const ShipPose& s) { return shipFootprint(lv).anchor + shipFrameTurn(s) * (frameP - s.p); }
bool shipCombatOwnsRaid(Level& lv) {
  const ShipPose& s = shipPoseOf(lv);
  if (s.mode != FlyMode::Space || s.phase == FlyPhase::Docking || s.phase == FlyPhase::Undocking) return false;
  const PirateRaid R = pirateRaid(lv.info);
  return R.on && R.place == s.body;
}

json shipFlightNetState(Level& lv) {
  ShipFly* f = flyOf(lv);
  if (!f || !shipWorld(lv)) return json();
  json j = f->pose.toJson();
  if (f->pose.mode == FlyMode::Space || f->combat.sh < f->combat.shMax || f->combat.hull < f->combat.hullMax) j["cb"] = f->combat.toJson();   // (her fight: what the guests see)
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
  if (j.contains("cb")) f->combat.fromJson(j["cb"]); else { f->combat.ships.clear(); f->combat.bolts.clear(); }
  ShipFly::writeDock(lv.info, f->netTo);   // (the station's path for the sky and the station's drawing: sim/station_dock.h)
}

void registerShipFly() {
  registerLevelSystem([](Level& lv) -> std::shared_ptr<LevelSystem> { return std::make_shared<ShipFly>(lv); });
}

} // namespace dq
