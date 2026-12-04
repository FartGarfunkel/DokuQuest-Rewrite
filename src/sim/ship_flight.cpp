// sim/ship_flight.cpp — see ship_flight.h
#include <cstdlib>
#include "sim/ship_flight.h"
#include <algorithm>
#include <cmath>
#include <mutex>

namespace dq {

using glm::dvec3; using glm::dmat3; using glm::dquat;

namespace {
constexpr double PI2 = 6.283185307179586;
float rad(float deg) { return deg * (float)(PI / 180.0); }
float ease(float u) { u = std::clamp(u, 0.f, 1.f); return u * u * (3 - 2 * u); }
double wrapPi(double a) { a = std::fmod(a + FPI, PI2); if (a < 0) a += PI2; return a - FPI; }
float angleTo(float from, float to) { return (float)wrapPi((double)to - (double)from); }
json v3j(dvec3 v) { return json::array({v.x, v.y, v.z}); }
json v3j(vec3 v) { return json::array({v.x, v.y, v.z}); }
dvec3 jv3(const json& j, dvec3 d = dvec3(0)) { return j.is_array() && j.size() >= 3 ? dvec3(j[0].get<double>(), j[1].get<double>(), j[2].get<double>()) : d; }
}  // namespace

const ShipFlightNums& shipFlightNums() {
  static ShipFlightNums N;
  static std::once_flag once;
  std::call_once(once, [] {
    auto j = readJson(dataDir() / "space" / "ship_flight.json");
    if (!j || !j->is_object()) { DQ_WARN("space: data/space/ship_flight.json missing (the built-in flight numbers)"); return; }
    const json& J = *j;
    auto f = [](const json& o, const char* k, float& v) { if (o.is_object() && o.contains(k) && o[k].is_number()) v = o[k].get<float>(); };
    auto i = [](const json& o, const char* k, int& v) { if (o.is_object() && o.contains(k) && o[k].is_number()) v = o[k].get<int>(); };
    if (J.contains("blocksPerUnit") && J["blocksPerUnit"].is_number()) N.blocksPerUnit = J["blocksPerUnit"].get<double>();
    const json a = J.value("air", json::object());
    f(a, "thrust", N.air.thrust); f(a, "top", N.air.top); f(a, "topHigh", N.air.topHigh); i(a, "highFrom", N.air.highFrom);
    f(a, "boostThrust", N.air.boostThrust); f(a, "boostTop", N.air.boostTop); f(a, "boostTopHigh", N.air.boostTopHigh);
    f(a, "coast", N.air.coast); f(a, "brake", N.air.brake); f(a, "reverseTop", N.air.reverseTop);
    f(a, "lift", N.air.lift); f(a, "liftAccel", N.air.liftAccel);
    f(a, "yawRate", N.air.yawRate); f(a, "pitchRate", N.air.pitchRate); f(a, "rollRate", N.air.rollRate); f(a, "rollAuto", N.air.rollAuto);
    f(a, "bankTurn", N.air.bankTurn); f(a, "bankMax", N.air.bankMax); f(a, "pitchMin", N.air.pitchMin); f(a, "pitchMax", N.air.pitchMax);
    f(a, "aimMax", N.air.aimMax); f(a, "clearance", N.air.clearance); i(a, "ceilingY", N.air.ceilingY);
    const json s = J.value("space", json::object());
    f(s, "thrust", N.space.thrust); f(s, "top", N.space.top); f(s, "boostThrust", N.space.boostThrust); f(s, "boostTop", N.space.boostTop);
    f(s, "brake", N.space.brake); f(s, "coast", N.space.coast);
    f(s, "yawRate", N.space.yawRate); f(s, "pitchRate", N.space.pitchRate); f(s, "rollRate", N.space.rollRate); f(s, "aimMax", N.space.aimMax);
    auto eng = [&](const json& o, ShipFlightNums::Engine& E) {
      f(o, "thrustForce", E.thrustForce); f(o, "maxSpeed", E.maxSpeed); f(o, "minSpeed", E.minSpeed); f(o, "falloff", E.falloff);
      f(o, "minSpeedForce", E.minSpeedForce); f(o, "boostThrustForce", E.boostThrustForce); f(o, "boostMaxSpeed", E.boostMaxSpeed);
      f(o, "boostFalloff", E.boostFalloff); f(o, "boostingTurnDamp", E.boostingTurnDamp); f(o, "directionBrakeMin", E.directionBrakeMin);
      f(o, "directionBrake", E.directionBrake); f(o, "reverseBrake", E.reverseBrake); f(o, "overspeedBrake", E.overspeedBrake);
      f(o, "lowSpeedTurnDamper", E.lowSpeedTurnDamper); f(o, "turnBrakeMin", E.turnBrakeMin); f(o, "turnBrakeMax", E.turnBrakeMax);
      f(o, "turnStrength", E.turnStrength); f(o, "rollAmount", E.rollAmount); f(o, "rollForce", E.rollForce); f(o, "rollAutoTime", E.rollAutoTime);
      f(o, "balanceTimeMin", E.balanceTimeMin); f(o, "balanceTimeMax", E.balanceTimeMax);
      f(o, "followP", E.followP); f(o, "followD", E.followD); f(o, "followI", E.followI);
      f(o, "followPLimit", E.followPLimit); f(o, "followDLimit", E.followDLimit); f(o, "followILimit", E.followILimit); f(o, "followIDecay", E.followIDecay);
    };
    const json en = J.value("engines", json::object());
    eng(en.value("space", json::object()), N.spaceEngine); eng(en.value("planet", json::object()), N.planetEngine);
    const json st = J.value("steer", json::object());
    auto& T = N.steer;
    for (auto [k, v] : std::initializer_list<std::pair<const char*, float*>>{
           {"kTurn", &T.kTurn}, {"turnRudder", &T.turnRudder}, {"mouseDeadPx", &T.mouseDeadPx}, {"mouseMaxPx", &T.mouseMaxPx},
           {"mouseRadPerPx", &T.mouseRadPerPx}, {"padDead", &T.padDead}, {"bankDown", &T.bankDown}, {"bankUp", &T.bankUp},
           {"rudderToRollSpace", &T.rudderToRollSpace}, {"levelRollMin", &T.levelRollMin}, {"levelRollMax", &T.levelRollMax},
           {"levelPitchMin", &T.levelPitchMin}, {"levelPitchMax", &T.levelPitchMax}, {"freeLookYaw", &T.freeLookYaw},
           {"freeLookPitch", &T.freeLookPitch}, {"freeLookReturn", &T.freeLookReturn}, {"thrustSmooth", &T.thrustSmooth},
           {"thrustDecay", &T.thrustDecay}, {"linearDamping", &T.linearDamping}, {"groundSoft", &T.groundSoft},
           {"groundSoftForce", &T.groundSoftForce}, {"groundHard", &T.groundHard}, {"pitchSoftDown", &T.pitchSoftDown},
           {"pitchMaxDown", &T.pitchMaxDown}, {"pitchSoftHeight", &T.pitchSoftHeight}, {"landingMaxSpeed", &T.landingMaxSpeed}, {"m2b", &T.m2b}})
      f(st, k, *v);
    const json p = J.value("pulse", json::object());
    f(p, "charge", N.pulse.charge); f(p, "spool", N.pulse.spool); f(p, "speedMin", N.pulse.speedMin); f(p, "speedMax", N.pulse.speedMax);
    f(p, "speedPerBlock", N.pulse.speedPerBlock); f(p, "stopRadii", N.pulse.stopRadii); f(p, "stopMin", N.pulse.stopMin);
    f(p, "exitSpeed", N.pulse.exitSpeed); f(p, "cooldown", N.pulse.cooldown); f(p, "cellSeconds", N.pulse.cellSeconds);
    f(p, "alignDeg", N.pulse.alignDeg); f(p, "alignRate", N.pulse.alignRate);
    f(p, "speed", N.pulse.speed); f(p, "corvetteBoost", N.pulse.corvetteBoost); f(p, "marginPlanet", N.pulse.marginPlanet);
    f(p, "marginDefault", N.pulse.marginDefault); f(p, "minPlanet", N.pulse.minPlanet); f(p, "noPulseStation", N.pulse.noPulseStation);
    f(p, "exitStation", N.pulse.exitStation);
    const json t = J.value("takeoff", json::object());
    f(t, "height", N.takeoff.height); f(t, "time", N.takeoff.time);
    const json ln = J.value("launch", json::object());
    f(ln, "charge", N.launch.charge); f(ln, "cost", N.launch.cost); f(ln, "regenSeconds", N.launch.regenSeconds); f(ln, "cellCharge", N.launch.cellCharge);
    const json l = J.value("landing", json::object());
    f(l, "reach", N.landing.reach); f(l, "maxSpeed", N.landing.maxSpeed); f(l, "maxAngle", N.landing.maxAngle); f(l, "maxSlope", N.landing.maxSlope);
    f(l, "hover", N.landing.hover); f(l, "time", N.landing.time); f(l, "press", N.landing.press); f(l, "lowFrac", N.landing.lowFrac);
    f(l, "obstacle", N.landing.obstacle); f(l, "sink", N.landing.sink); f(l, "helperTurn", N.landing.helperTurn); f(l, "helperRoll", N.landing.helperRoll);
    const json e = J.value("edge", json::object());
    i(e, "exitY", N.edge.exitY); f(e, "exitAlt", N.edge.exitAlt); f(e, "entryAlt", N.edge.entryAlt); i(e, "entryY", N.edge.entryY); f(e, "airTop", N.edge.airTop);
    f(e, "park", N.edge.park); f(e, "poleDeg", N.edge.poleDeg);
  });
  return N;
}

// ---- names ----
static const char* const MODES[] = {"orbit", "space", "air", "landed"};
static const char* const PHASES[] = {"idle", "landed", "takeoff", "air", "landing", "exit", "space", "pulse_charge", "pulse", "pulse_exit", "entry", "docking", "undocking"};
const char* flyModeName(FlyMode m) { return MODES[(int)m]; }
FlyMode flyModeOf(const std::string& s) { for (int i = 0; i < 4; i++) if (s == MODES[i]) return (FlyMode)i; return FlyMode::Orbit; }
const char* flyPhaseName(FlyPhase p) { return PHASES[(int)p]; }
FlyPhase flyPhaseOf(const std::string& s) { for (int i = 0; i < 13; i++) if (s == PHASES[i]) return (FlyPhase)i; return FlyPhase::Idle; }

// ---- the pose ----
json ShipPose::toJson() const {
  json j = {{"m", flyModeName(mode)}, {"ph", flyPhaseName(phase)}, {"body", body}, {"rl", realm}, {"p", v3j(p)}, {"v", v3j(v)},
            {"ypr", json::array({yaw, pitch, roll})}, {"q", json::array({q.w, q.x, q.y, q.z})}, {"sp", speed}, {"cl", climb},
            {"t", t}, {"gear", gear}, {"pc", pulseCharge}, {"pco", pulseCool}, {"ps", pulseSpeed}, {"pp", pulsePaid}};
  if (phase == FlyPhase::Takeoff || phase == FlyPhase::Landing) { j["from"] = v3j(from); j["to"] = v3j(to); j["fy"] = fromYaw; j["ty"] = toYaw; }
  if (!entryBody.empty()) j["eb"] = entryBody;
  // the turn, the reticle, the throttle and the thrusters' show (the guests draw the same burn)
  j["w"] = json::array({w.x, w.y, w.z}); j["aim"] = json::array({aimY, aimP}); j["thl"] = throttle;
  j["th"] = json::array({thr, retro, hover, rcs.x, rcs.y, rcs.z});
  if (!dockKey.empty()) j["dk"] = {{"st", dockKey}, {"u", dockU}, {"from", v3j(dockFrom)}, {"fy", dockFromYaw}, {"fp", dockFromPitch}, {"o", v3j(dockO)}, {"y", dockYaw}, {"pi", dockPitch}};
  return j;
}

ShipPose ShipPose::fromJson(const json& j) {
  ShipPose s;
  if (!j.is_object()) return s;
  s.mode = flyModeOf(j.value("m", std::string("orbit")));
  s.phase = flyPhaseOf(j.value("ph", std::string("idle")));
  s.body = j.value("body", std::string("home"));
  s.realm = j.value("rl", -1);
  s.p = jv3(j.value("p", json())); s.v = vec3(jv3(j.value("v", json())));
  if (j.contains("ypr") && j["ypr"].is_array() && j["ypr"].size() >= 3) { s.yaw = j["ypr"][0].get<float>(); s.pitch = j["ypr"][1].get<float>(); s.roll = j["ypr"][2].get<float>(); }
  if (j.contains("q") && j["q"].is_array() && j["q"].size() >= 4) s.q = glm::normalize(dquat(j["q"][0].get<double>(), j["q"][1].get<double>(), j["q"][2].get<double>(), j["q"][3].get<double>()));
  s.speed = j.value("sp", 0.f); s.climb = j.value("cl", 0.f); s.t = j.value("t", 0.f); s.gear = j.value("gear", 1.f);
  s.pulseCharge = j.value("pc", 0.f); s.pulseCool = j.value("pco", 0.f); s.pulseSpeed = j.value("ps", 0.f); s.pulsePaid = j.value("pp", 0.0);
  s.from = jv3(j.value("from", json()), s.p); s.to = jv3(j.value("to", json()), s.p); s.fromYaw = j.value("fy", s.yaw); s.toYaw = j.value("ty", s.yaw);
  s.entryBody = j.value("eb", std::string());
  if (j.contains("w") && j["w"].is_array() && j["w"].size() >= 3) s.w = vec3(j["w"][0].get<float>(), j["w"][1].get<float>(), j["w"][2].get<float>());
  if (j.contains("aim") && j["aim"].is_array() && j["aim"].size() >= 2) { s.aimY = j["aim"][0].get<float>(); s.aimP = j["aim"][1].get<float>(); }
  s.throttle = j.value("thl", 0.f);
  if (j.contains("th") && j["th"].is_array() && j["th"].size() >= 6) {
    const json& t = j["th"]; s.thr = t[0].get<float>(); s.retro = t[1].get<float>(); s.hover = t[2].get<float>(); s.rcs = vec3(t[3].get<float>(), t[4].get<float>(), t[5].get<float>());
  }
  if (j.contains("dk") && j["dk"].is_object()) {
    const json& d = j["dk"];
    s.dockKey = d.value("st", std::string()); s.dockU = d.value("u", 0.f); s.dockFrom = vec3(jv3(d.value("from", json())));
    s.dockFromYaw = d.value("fy", 0.f); s.dockFromPitch = d.value("fp", 0.f);
    s.dockO = vec3(jv3(d.value("o", json()))); s.dockYaw = d.value("y", 0.f); s.dockPitch = d.value("pi", 0.f);
  }
  return s;
}

dmat3 airTurn(float yaw, float pitch, float roll) {
  const glm::dmat4 m = glm::rotate(glm::dmat4(1), (double)yaw, dvec3(0, 1, 0)) * glm::rotate(glm::dmat4(1), (double)pitch, dvec3(1, 0, 0)) *
                       glm::rotate(glm::dmat4(1), -(double)roll, dvec3(0, 0, 1));
  return dmat3(m);
}

dmat3 ShipPose::turn() const {
  if (mode == FlyMode::Space) return glm::mat3_cast(q);
  if (mode == FlyMode::Orbit) return dmat3(1);
  return airTurn(yaw, pitch, roll);
}

float quarterYaw(float yaw) { const double q = FPI / 2; return (float)wrapPi(std::round((double)yaw / q) * q); }

// ---- the ground under the ship ----
namespace {
// the highest land under the legs' spread (3 x 3 samples), turned to yaw at `at`; false: some of it isn't loaded
bool groundTop(const GroundFn& g, dvec3 at, float yaw, const ShipFootprint& fp, double& top, bool* wet = nullptr) {
  const dmat3 R = airTurn(yaw, 0, 0);
  top = -1e9; bool any = false;
  for (int iz = -1; iz <= 1; iz++) for (int ix = -1; ix <= 1; ix++) {
    const dvec3 o = R * dvec3(ix * fp.legX, 0, iz * fp.legZ);
    const GroundSample s = g(at.x + o.x, at.z + o.z);
    if (!s.known) return false;
    top = std::max(top, s.top); any = true;
    if (wet && s.water && ix == 0 && iz == 0) *wet = true;
  }
  return any;
}
}  // namespace

LandCheck landingCheck(const ShipFlightNums& N, dvec3 at, float yaw, const GroundFn& ground, const ShipFootprint& fp) {
  LandCheck c;
  const dmat3 R = airTurn(yaw, 0, 0);
  struct S { double x, z, h; bool water; };
  std::vector<S> pts;
  for (int iz = -2; iz <= 2; iz++) for (int ix = -1; ix <= 1; ix++) {
    const double lx = ix * fp.legX, lz = iz * fp.legZ * 0.5;
    const dvec3 o = R * dvec3(lx, 0, lz);
    const GroundSample g = ground(at.x + o.x, at.z + o.z);
    if (!g.known) { c.why = "the ground below isn't in sight yet"; return c; }
    pts.push_back({lx, lz, g.top, g.water});
  }
  const double n = (double)pts.size();
  int water = 0; double mean = 0, gmax = -1e9;
  for (const S& s : pts) { water += s.water; mean += s.h; gmax = std::max(gmax, s.h); }
  mean /= n;
  if (water > N.landing.lowFrac * n) { c.why = "water below: nowhere for the legs to stand"; return c; }
  // the slope: the plane through the samples (a stray block or a step doesn't count, the lie of the land does)
  double sxx = 0, szz = 0, sxz = 0, sxh = 0, szh = 0;
  for (const S& s : pts) { sxx += s.x * s.x; szz += s.z * s.z; sxz += s.x * s.z; sxh += s.x * (s.h - mean); szh += s.z * (s.h - mean); }
  const double det = sxx * szz - sxz * sxz;
  double bx = 0, bz = 0;
  if (std::fabs(det) > 1e-9) { bx = (sxh * szz - szh * sxz) / det; bz = (szh * sxx - sxh * sxz) / det; }
  c.slopeDeg = (float)(std::atan(std::sqrt(bx * bx + bz * bz)) * 180.0 / FPI);
  if (c.slopeDeg > N.landing.maxSlope) { c.why = "too steep here (" + std::to_string((int)std::lround(c.slopeDeg)) + " degrees)"; return c; }
  c.footY = std::max(mean, gmax - N.landing.sink);
  int low = 0; for (const S& s : pts) if (s.h < c.footY - N.landing.obstacle) low++;
  if (low > N.landing.lowFrac * n) { c.why = "the ground is too broken under the legs"; return c; }
  c.ok = true;
  return c;
}

dvec3 landingSpot(dvec3 at, float yaw, double footY, const ShipFootprint& fp) {
  const dmat3 R = airTurn(quarterYaw(yaw), 0, 0);
  const dvec3 c = R * fp.anchor;   // (the ship's cells on the world's: p - R anchor whole in x and z)
  return dvec3(std::round(at.x - c.x) + c.x, footY, std::round(at.z - c.z) + c.z);
}

// ---- in the air ----
// ---- the reference's ship controls, shared by the air and space (their engines differ) ----
// the reticle: the mouse moves it (its offset in the reference's screen pixels / mouseMaxPx: aimY + left, aimP + up, at most
// 1 out) and it stays where it's left; a pad's stick is it, held out. The stick it makes: its way, its length past the dead
// zone eased out (ease-out-expo).
float easeOutExpo(float x) { return x >= 1.f ? 1.f : 1.f - std::pow(2.f, -10.f * std::max(0.f, x)); }
void steerAim(const ShipFlightNums& N, const ShipFlightNums::Engine&, ShipPose& s, const HelmIn& in) {
  const auto& T = N.steer;
  if (in.stick) { s.aimY = -in.stickX; s.aimP = in.stickY; }
  else {
    const float k = 1.f / std::max(1e-5f, T.mouseRadPerPx * T.mouseMaxPx);   // (radians of look -> the reticle's share of its reach)
    s.aimY += in.aimYaw * k; s.aimP += in.aimPitch * k;
  }
  const float m = std::sqrt(s.aimY * s.aimY + s.aimP * s.aimP);
  if (m > 1.f) { s.aimY /= m; s.aimP /= m; }
}
vec2 steerStick(const ShipFlightNums& N, const ShipPose& s, bool pad) {
  const auto& T = N.steer;
  const float m = std::sqrt(s.aimY * s.aimY + s.aimP * s.aimP);
  if (m < 1e-6f) return vec2(0);
  const float dead = pad ? T.padDead : T.mouseDeadPx / T.mouseMaxPx;
  const float x = std::clamp((m - dead) / std::max(1e-3f, 1.f - dead), 0.f, 1.f);
  const float k = (pad ? x : easeOutExpo(x)) / m;
  return vec2(s.aimY * k, s.aimP * k);   // (x: + left, y: + up)
}
// the turn: each axis's rate eases toward the stick's ask (kTurn x turnStrength at full stick; the yaw x turnRudder; less
// while boosting), the angular acceleration a quarter second's worth; the roll on its keys at rollAmount, eased in by
// rollForce, plus any bank asked (bankRate). Returns the turn made this step (pitch, yaw, roll radians).
vec3 steerTurn(const ShipFlightNums& N, const ShipFlightNums::Engine& E, ShipPose& s, const HelmIn& in, float rollWant, float dt, float slow, float bankRate = 0) {
  const vec2 st = steerStick(N, s, in.stick);
  const float boostK = in.boost ? 1.f / (1.f + E.boostingTurnDamp * std::max(0.f, s.speed) / 100.f) : 1.f;   // ([INFER] the boost's stiffer turn)
  const float k = N.steer.kTurn * E.turnStrength * slow * boostK;
  const float maxP = k, maxY = k * N.steer.turnRudder, maxR = E.rollAmount * slow;
  const float wantP = st.y * maxP, wantY = st.x * maxY;
  const float wantR = std::clamp(rollWant, -1.f, 1.f) * maxR + bankRate;
  auto ease = [&](float& w, float want, float maxRate, float force) {
    const float acc = std::max(0.2f, maxRate) / 0.25f * force;
    w += std::clamp(want - w, -acc * dt, acc * dt);
  };
  ease(s.w.x, wantP, maxP, 1.f); ease(s.w.y, wantY, maxY, 1.f); ease(s.w.z, wantR, std::max(maxR, std::fabs(bankRate)), std::max(0.5f, E.rollForce));
  s.rcs = vec3(maxP > 1e-3f ? s.w.x / maxP : 0.f, maxY > 1e-3f ? s.w.y / maxY : 0.f, maxR > 1e-3f ? std::clamp(s.w.z / maxR, -1.f, 1.f) : 0.f);
  return s.w * dt;
}
// the speed along the nose (the reference's engine [INFER: the shape from its keys, its numbers exact]): the throttle eased
// in (thrustSmooth), let go it falls away (thrustDecay); the speed it asks min + throttle x (max - min) (boosting: the
// boost's top); pushed toward it at thrustForce x (1 - v / v*)^falloff, never under minSpeedForce below the floor; over the
// top braked at overspeedBrake x the excess; let go above the ask it keeps its way (linearDamping); braked (S, the left
// trigger) down to the floor; a turn bleeds some (turnBrake). floorOff: landing (down to a stop). Sets the drive's show.
void engineSpeed(const ShipFlightNums& N, const ShipFlightNums::Engine& E, ShipPose& s, const HelmIn& in, float turnFrac, bool floorOff, float dt) {
  const auto& T = N.steer;
  const float want = std::clamp(in.thrust, 0.f, 1.f);
  if (want > s.throttle) s.throttle += (want - s.throttle) * std::min(1.f, dt / std::max(0.02f, T.thrustSmooth));
  else s.throttle += (want - s.throttle) * std::min(1.f, dt * T.thrustDecay);
  const bool braking = in.brake > 0.05f, boosting = in.boost && !braking;
  const float floor = floorOff ? 0.f : E.minSpeed;
  const float vstar = boosting ? E.boostMaxSpeed : floor + s.throttle * (E.maxSpeed - floor);
  float thr = 0, retro = 0;
  if (s.speed < vstar - 1e-3f && (boosting || s.throttle > 0.01f)) {
    const float k = std::pow(std::clamp(1.f - s.speed / std::max(1e-3f, vstar), 0.f, 1.f), boosting ? E.boostFalloff : E.falloff);
    const float a = (boosting ? E.boostThrustForce : E.thrustForce) * k;
    s.speed = std::min(vstar, s.speed + a * dt);
    thr = boosting ? 1.f + k : s.throttle * std::max(0.3f, k);
  }
  const float top = boosting ? E.boostMaxSpeed : E.maxSpeed;
  if (s.speed > top + 1e-3f) { s.speed = std::max(top, s.speed - E.overspeedBrake * (s.speed - top) * dt); retro = std::max(retro, 0.3f); }   // (after a boost)
  if (braking) {   // (the retro jets burn as long as the brake is held, down to the floor and while sitting on it)
    if (s.speed > floor) s.speed = std::max(floor, s.speed - E.thrustForce * (1 + 2 * E.reverseBrake) * std::min(1.f, in.brake) * dt);   // ([INFER] the brake's pull)
    retro = std::min(1.f, in.brake);
  }
  if (boosting) thr = std::max(thr, 1.4f);   // (held at its boost top the drive still flares: it is what holds her there)
  else if (s.throttle > 0.01f) thr = std::max(thr, s.throttle * 0.7f);   // (a held cruise shows a steady burn by the throttle)
  if (!braking && s.speed < floor) { s.speed = std::min(floor, s.speed + E.minSpeedForce * dt); thr = std::max(thr, 0.3f); }
  if (!braking && thr <= 0 && s.speed > floor) s.speed = std::max(floor, s.speed - s.speed * T.linearDamping * dt);   // (coasting: only the slow drag)
  if (turnFrac > 0.05f) {   // (a hard turn bleeds its way: turnBrake, by how hard it turns)
    const float tb = E.turnBrakeMin + (E.turnBrakeMax - E.turnBrakeMin) * std::clamp(turnFrac, 0.f, 1.f);
    s.speed -= s.speed * std::clamp(turnFrac, 0.f, 1.f) * tb * 0.05f * dt;
  }
  s.speed = std::max(0.f, s.speed);
  s.thr += (thr - s.thr) * std::min(1.f, dt * 8); s.retro += (retro - s.retro) * std::min(1.f, dt * 8);
}

void flyAir(const ShipFlightNums& N, ShipPose& s, const HelmIn& in, const GroundFn& ground, const ShipFootprint& fp,
            int bandBase, float gravity, float launch, float dt, FlyEvents& ev) {
  const auto& A = N.air;
  if (dt <= 0) return;
  if (s.mode == FlyMode::Landed) {
    s.phase = FlyPhase::Landed; s.gear = 1; s.v = vec3(0); s.speed = s.climb = 0; s.aimY = s.aimP = 0; s.pitch = s.roll = 0;
    s.w = vec3(0); s.thr = s.retro = s.hover = 0; s.rcs = vec3(0); s.throttle = 0;   // (standing: every thruster out)
    if (in.up > 0.5f) {   // lift off: up on the launch thrusters, the gear stowed on the way
      (void)gravity;
      if (launch < N.launch.cost) { ev.dry = true; ev.say = "The launch thrusters are drained: they fill again by themselves, or use a fuel cell on the drive core"; return; }
      s.mode = FlyMode::Air; s.phase = FlyPhase::Takeoff; s.t = 0;
      s.from = s.p; s.to = s.p + dvec3(0, N.takeoff.height, 0);
      s.to.y = std::max(s.p.y + 4.0, std::min(s.to.y, (double)bandBase + N.edge.exitY - 14));   // (kept under the edge of space)
      ev.tookOff = true; ev.launch += N.launch.cost;
    }
    return;
  }
  s.mode = FlyMode::Air;
  if (s.phase == FlyPhase::Takeoff) {
    s.t += dt;
    s.hover = 1; s.thr = 0; s.retro = 0; s.rcs = vec3(0);   // (up on the hover jets)
    const float u = std::clamp(s.t / std::max(0.1f, N.takeoff.time), 0.f, 1.f);
    const dvec3 np = glm::mix(s.from, s.to, (double)ease(u));
    s.v = vec3((np - s.p) / (double)dt); s.p = np;
    s.gear = std::clamp(1.f - u * 1.6f, 0.f, 1.f);
    s.aimY = s.aimP = 0;
    if (u >= 1) { s.phase = FlyPhase::Air; s.t = 0; s.v = vec3(0); s.gear = 0; }
    return;
  }
  if (s.phase == FlyPhase::Landing) {
    if (in.up > 0.5f) { s.phase = FlyPhase::Air; s.t = 0; s.gear = 0; ev.say = "Landing called off"; return; }   // (pulled up)
    s.t += dt;
    s.hover = 1; s.thr = 0; s.retro = std::max(0.f, s.retro - dt); s.w = vec3(0); s.rcs = vec3(0);   // (down on the hover jets)
    const float u = std::clamp(s.t / std::max(0.2f, N.landing.time), 0.f, 1.f);
    // over the spot at the hover height first, turning square to the land; then down onto the legs
    const dvec3 hover = s.to + dvec3(0, N.landing.hover, 0);
    const float a = std::min(1.f, u / 0.6f), b = std::clamp((u - 0.6f) / 0.4f, 0.f, 1.f);
    const dvec3 np = u < 0.6f ? glm::mix(s.from, hover, (double)ease(a)) : glm::mix(hover, s.to, (double)ease(b));
    s.yaw = s.fromYaw + angleTo(s.fromYaw, s.toYaw) * ease(a);
    s.pitch *= std::exp(-dt * 5); s.roll *= std::exp(-dt * 5);
    s.gear = std::clamp((u - 0.35f) / 0.45f, 0.f, 1.f);
    s.v = vec3((np - s.p) / (double)dt); s.p = np;
    if (u >= 1) {
      s.mode = FlyMode::Landed; s.phase = FlyPhase::Landed; s.p = s.to; s.yaw = s.toYaw; s.pitch = s.roll = 0;
      s.v = vec3(0); s.speed = s.climb = 0; s.gear = 1; s.landHold = 0;
      ev.landed = true;
    }
    return;
  }
  if (s.phase == FlyPhase::Entry) { s.t += dt; if (s.t >= 2.5f) { s.phase = FlyPhase::Air; s.t = 0; } }
  else s.phase = FlyPhase::Air;
  s.gear = std::max(0.f, s.gear - dt);
  s.hover = std::max(0.f, s.hover - dt * 2);
  // ---- turning (the reference's planet engine): the reticle is a stick, the nose turns at its rates; the pilot's roll on
  // its keys, or let go a bank into the yaw (rudder to roll: at most bankDown, bankUp nose-up) that rights itself in
  // rollAutoTime; the nose held above pitchMaxDown, and pitchSoftDown near the land ----
  const ShipFlightNums::Engine& E = N.planetEngine;
  steerAim(N, E, s, in);
  const vec3 turn = steerTurn(N, E, s, in, in.roll, dt, 1.f);
  const vec2 stk = steerStick(N, s, in.stick);
  const float dy = turn.y, dp = turn.x;
  const float np0 = s.pitch + dp;
  s.pitch = std::clamp(np0, -rad(N.steer.pitchMaxDown), rad(A.pitchMax));
  if (s.pitch != np0) s.w.x = 0;
  if (std::fabs(in.roll) > 0.05f) s.roll = std::clamp(s.roll + turn.z, -rad(A.bankMax), rad(A.bankMax));
  else {
    const float most = rad(s.pitch > rad(10) ? N.steer.bankUp : N.steer.bankDown);
    const float want = -stk.x * most;
    s.roll += (want - s.roll) * std::min(1.f, dt * 2.f / std::max(0.05f, E.rollAutoTime));
  }
  const float bankK = std::min(1.f, std::fabs(s.speed) / 12.f);
  const float bank = std::fabs(in.roll) > 0.05f ? s.roll : 0.f;   // (a bank the pilot holds turns the ship; the yaw's own lean doesn't add to it)
  s.yaw = (float)wrapPi((double)s.yaw + dy - std::sin(bank) * A.bankTurn * bankK * dt);
  // ---- speed along the nose (the planet engine): never under its floor in flight; held to land it slows right down ----
  {
    HelmIn e = in;
    if (in.land) { e.brake = std::max(e.brake, 0.6f); e.boost = false; e.thrust = 0; }
    engineSpeed(N, E, s, e, std::max(std::fabs(s.rcs.x), std::fabs(s.rcs.y)), in.land, dt);
  }
  // no hover in flight: only coming down to land (held low) does it sink
  const float wantClimb = in.land ? -A.lift : 0.f;
  s.climb += std::clamp(wantClimb - s.climb, -A.liftAccel * dt, A.liftAccel * dt);
  // ---- moving: never into land not loaded yet (it waits), always its clearance over the land (it rides up a slope) ----
  const vec3 fwd = s.forward();
  dvec3 np = s.p + dvec3(fwd * s.speed + vec3(0, s.climb, 0)) * (double)dt;
  double gtop = -1e9;
  bool known = groundTop(ground, np, s.yaw, fp, gtop);
  if (!known) {
    np.x = s.p.x; np.z = s.p.z;
    s.speed *= std::exp(-dt * 3); ev.held = true;
    known = groundTop(ground, np, s.yaw, fp, gtop);
  }
  if (known) {   // (the land's two layers: a soft one pushing her up, a hard floor; and the nose held up near it)
    const double h = np.y - gtop;
    if (!in.land && h < N.steer.groundSoft) {
      const float k = (float)std::sin(FPI * 0.5 * std::clamp(1.0 - h / N.steer.groundSoft, 0.0, 1.0));   // (ease-out-sine)
      np.y += N.steer.groundSoftForce * 0.25f * k * dt;
      if (h < N.steer.pitchSoftHeight && s.pitch < -rad(N.steer.pitchSoftDown)) s.pitch = std::min(-rad(N.steer.pitchSoftDown), s.pitch + 1.2f * dt);
    }
    const double floorY = gtop + std::max((double)A.clearance, in.land ? (double)A.clearance : (double)N.steer.groundHard);
    if (np.y < floorY) { np.y = floorY; s.climb = std::max(s.climb, 0.f); }
  }
  if (np.y - bandBase > A.ceilingY) np.y = bandBase + A.ceilingY;
  if (np.y - bandBase >= N.edge.exitY) ev.exited = true;   // (the edge: out to space, sim/ship_fly.cpp)
  s.v = vec3((np - s.p) / (double)dt); s.p = np;
  // ---- landing: hold the land key low, slow and level over ground that will take the legs ----
  const float wasHeld = s.landHold;
  s.landHold = in.land ? s.landHold + dt : 0.f;
  if (in.land) {   // the reference's landing helper: held, it levels her out (her nose over helperTurn, her roll over helperRoll)
    s.pitch += (0.f - s.pitch) * std::min(1.f, dt / std::max(0.05f, N.landing.helperTurn));
    s.roll += (0.f - s.roll) * std::min(1.f, dt / std::max(0.05f, N.landing.helperRoll));
  }
  if (s.landHold >= N.landing.press && known) {
    const bool sayNow = wasHeld < N.landing.press || std::floor((s.landHold - N.landing.press) / 2.f) != std::floor((wasHeld - N.landing.press) / 2.f);
    std::string why;
    if (s.p.y - gtop > N.landing.reach) why = "Too high to land: keep holding down to come lower";
    else if (std::fabs(s.speed) > N.steer.landingMaxSpeed) why = "Too fast to land: slow down first";
    else if (std::fabs(s.pitch) > rad(N.landing.maxAngle) || std::fabs(s.roll) > rad(N.landing.maxAngle)) why = "Level out to land";
    else {
      const float qy = quarterYaw(s.yaw);
      LandCheck c = landingCheck(N, s.p, qy, ground, fp);
      dvec3 at = s.p;
      // refused right under it: the nearest clear spot round it will do (six rings out to ~48 blocks, any of the four ways
      // she can sit), tried now and then while it's held, and glided to: the reference sets you down near where you ask
      float qyAt = qy;
      if (!c.ok && sayNow && c.why.find("isn't in sight") == std::string::npos)
        for (int ring = 1; ring <= 6 && !c.ok; ring++) {
          const int nk = 8 + ring * 4;
          for (int k = 0; k < nk && !c.ok; k++) {
            const double a = k * 2 * FPI / nk + ring * 0.4, r = ring * 8.0;
            const dvec3 q = s.p + dvec3(std::cos(a) * r, 0, std::sin(a) * r);
            for (int turn = 0; turn < 4 && !c.ok; turn++) {
              const float y2 = quarterYaw(qy + turn * (float)FPI * 0.5f);
              const LandCheck t = landingCheck(N, q, y2, ground, fp);
              if (t.ok) { c = t; at = q; qyAt = y2; }
            }
          }
        }
      if (!c.ok) why = "No landing here: " + c.why;
      else {
        s.phase = FlyPhase::Landing; s.t = 0; s.from = s.p; s.to = landingSpot(at, qyAt, c.footY, fp);
        s.fromYaw = s.yaw; s.toYaw = qyAt; s.speed = s.climb = 0; s.aimY = s.aimP = 0;
        ev.landingStarted = true;
      }
    }
    if (!why.empty() && sayNow) ev.say = why;
  }
}

// ---- in space ----
float pulseSpeedFor(const ShipFlightNums& N, double clear) {
  return std::clamp((float)(N.pulse.speedPerBlock * std::max(0.0, clear)), N.pulse.speedMin, N.pulse.speedMax);
}

void flySpace(const ShipFlightNums& N, ShipPose& s, const HelmIn& in, const std::vector<SpaceBody>& bodies, int fuel, float dt, FlyEvents& ev) {
  const auto& S = N.space; const auto& P = N.pulse;
  if (dt <= 0) return;
  s.mode = FlyMode::Space;
  s.pulseCool = std::max(0.f, s.pulseCool - dt);
  s.gear = std::max(0.f, s.gear - dt);
  if (s.phase == FlyPhase::Exit) { s.t += dt; if (s.t >= 2.f) { s.phase = FlyPhase::Space; s.t = 0; } }
  const bool pulsing = s.phase == FlyPhase::Pulse || s.phase == FlyPhase::PulseExit;
  // turning (slow while the pulse drive runs)
  const float slow = pulsing ? 0.35f : 1.f;
  const ShipFlightNums::Engine& E = N.spaceEngine;
  (void)S;
  // the nose follows the aim (the reticle) at the hull's rates, eased in and out; the roll on its keys (no levelling out here)
  steerAim(N, E, s, in);
  float bankRate = 0;
  if (std::fabs(in.roll) <= 0.05f) {   // (let go: a yaw leans her into it a little; rolled 5..110 degrees off the frame's up with the nose
    // between 10 down and 45 up, she rights herself over rollAutoTime)
    const dvec3 f0 = s.q * dvec3(0, 0, -1), r0 = s.q * dvec3(1, 0, 0), u0 = s.q * dvec3(0, 1, 0);
    const double pitch = std::asin(std::clamp(f0.y, -1.0, 1.0)), roll = std::atan2(-r0.y, u0.y);
    const double ar = std::fabs(roll) * 180 / FPI, ap = pitch * 180 / FPI;
    if (ar >= N.steer.levelRollMin && ar <= N.steer.levelRollMax && ap >= N.steer.levelPitchMin && ap <= N.steer.levelPitchMax)
      bankRate = (float)(-roll / std::max(0.1f, E.rollAutoTime));
    bankRate += -steerStick(N, s, in.stick).x * E.rollAmount * N.steer.rudderToRollSpace;
  }
  const vec3 turn = steerTurn(N, E, s, in, in.roll, dt, slow, bankRate);
  s.q = glm::normalize(s.q * glm::angleAxis((double)turn.y, dvec3(0, 1, 0)) * glm::angleAxis((double)turn.x, dvec3(1, 0, 0)) * glm::angleAxis(-(double)turn.z, dvec3(0, 0, 1)));
  dvec3 fwd = s.q * dvec3(0, 0, -1);
  double clear = 1e18;
  for (const SpaceBody& b : bodies) clear = std::min(clear, glm::length(b.c - s.p) - b.r);
  // ---- the pulse drive: held 2 s it charges, then it runs till a body comes up ahead, it's braked or the cells run out ----
  if (s.phase == FlyPhase::Pulse) {
    s.t += dt;
    {   // the body (or station, or place) nearest the nose within its cone draws the course in
      double bestAng = P.alignDeg * FPI / 180.0; dvec3 bestTo(0);
      for (const SpaceBody& b : bodies) {
        const dvec3 to = b.c - s.p; const double d = glm::length(to);
        if (d < 1 || s.pulseLeaving.find("|" + b.key + "|") != std::string::npos) continue;
        const double ang = std::acos(std::clamp(glm::dot(fwd, to / d), -1.0, 1.0));
        if (ang < bestAng) { bestAng = ang; bestTo = to / d; }
      }
      if (glm::dot(bestTo, bestTo) > 0.5 && bestAng > 1e-4) {
        const dvec3 axis = glm::normalize(glm::cross(fwd, bestTo));
        s.q = glm::normalize(glm::angleAxis(std::min(bestAng, (double)P.alignRate * dt), axis) * s.q);
        fwd = s.q * dvec3(0, 0, -1);
      }
    }
    const float target = P.speed * P.corvetteBoost;   // (the reference's: one speed, reached in a tenth of a second)
    s.pulseSpeed += (target - s.pulseSpeed) * std::min(1.f, dt / std::max(0.02f, P.spool));
    (void)clear;
    s.pulsePaid -= dt;
    bool stop = in.brake > 0.5f, dry = false;
    if (s.pulsePaid <= 0) { if (fuel - ev.cells >= 1) { ev.cells++; s.pulsePaid += P.cellSeconds; } else { stop = true; dry = true; } }
    {   // (the bodies she pulsed away from count again once she is well clear of them, so coming back still drops her out)
      std::string keep;
      for (const SpaceBody& b : bodies)
        if (s.pulseLeaving.find("|" + b.key + "|") != std::string::npos &&
            glm::length(b.c - s.p) - b.r < 2.0 * (b.solid ? P.marginPlanet : P.marginDefault)) keep += "|" + b.key + "|";
      s.pulseLeaving = keep;
    }
    for (const SpaceBody& b : bodies) {   // (a body ahead: out of the drive its margin short of its face)
      if (s.pulseLeaving.find("|" + b.key + "|") != std::string::npos) continue;   // (the one she is leaving, planet or station)
      const dvec3 to = b.c - s.p;
      const double d = glm::length(to), along = glm::dot(fwd, to);
      if (along <= 0 || d < 1e-6) continue;
      // (a planet: its margin short of its face; anything else: the default margin; within the cone the course is drawn
      // into (or right on it), and looked a step ahead at this speed plus the way the drop-out itself still runs)
      const double miss = std::sqrt(std::max(0.0, d * d - along * along));
      const bool onCourse = miss < b.r + (b.solid ? P.marginPlanet : P.marginDefault) || along / d > std::cos(P.alignDeg * FPI / 180.0);
      if (onCourse && d - b.r < (b.solid ? (double)P.marginPlanet : (double)P.marginDefault) + (double)s.pulseSpeed * (dt + 1.0 / 12.0)) stop = true;
    }
    if (stop) {
      s.phase = FlyPhase::PulseExit; s.t = 0; s.pulseCool = P.cooldown; s.pulseCharge = 0; ev.pulseEnd = true;
      if (dry) { ev.dry = true; ev.say = "The pulse drive dies: the tank is dry"; }
    }
    s.v = vec3(fwd * (double)s.pulseSpeed);
    s.p += fwd * (double)s.pulseSpeed * (double)dt;
    s.thr = 2.f; s.retro = 0;   // (the drive flaring)
  } else if (s.phase == FlyPhase::PulseExit) {
    s.thr += (0.5f - s.thr) * std::min(1.f, dt * 4); s.retro = 0.6f;
    s.t += dt;
    s.pulseSpeed = P.exitSpeed + (s.pulseSpeed - P.exitSpeed) * std::exp(-12.f * dt);   // (out over half a second)
    s.v = vec3(fwd * (double)s.pulseSpeed);
    s.p += fwd * (double)s.pulseSpeed * (double)dt;
    if (s.t >= 0.5f) { s.phase = FlyPhase::Space; s.t = 0; s.speed = P.exitSpeed; s.pulseSpeed = 0; }
  } else {
    bool nearStation = false;   // (no pulse within its reach of a station: the reference's)
    for (const SpaceBody& b : bodies) if (b.station && glm::length(b.c - s.p) - b.r < P.noPulseStation) nearStation = true;
    if (in.pulse && s.pulseCool <= 0 && nearStation && s.phase != FlyPhase::PulseCharge) { if (ev.say.empty()) ev.say = "Too near the station for the pulse drive"; }
    else if (in.pulse && s.pulseCool <= 0) {
      if (s.phase != FlyPhase::PulseCharge) { s.phase = FlyPhase::PulseCharge; s.pulseCharge = 0; }
      s.pulseCharge += dt;
      if (s.pulseCharge >= P.charge) {
        if (fuel < 1) { ev.dry = true; ev.say = "The tank is dry: the pulse drive runs on fuel cells"; s.phase = FlyPhase::Space; s.pulseCharge = 0; s.pulseCool = P.cooldown; }
        else {
          s.phase = FlyPhase::Pulse; s.t = 0; s.pulsePaid = P.cellSeconds; ev.cells += 1; ev.pulseStart = true; s.pulseSpeed = std::max(0.f, s.speed); s.pulseCharge = 0;
          s.pulseLeaving.clear();   // (a place or station she's still alongside: the one she's leaving, not where she's going)
          for (const SpaceBody& b : bodies) if (glm::length(b.c - s.p) < b.r + 2.0 * (b.solid ? P.marginPlanet : P.marginDefault)) s.pulseLeaving += "|" + b.key + "|";
        }
      }
    } else if (s.phase == FlyPhase::PulseCharge) { s.phase = FlyPhase::Space; s.pulseCharge = 0; }   // (let go too soon)
    else if (s.phase != FlyPhase::Exit) s.phase = FlyPhase::Space;
    // the engine: the throttle toward cruise, boost, the brake, the floor; the way swings onto the nose (directionBrake)
    const float turnFrac = std::max(std::fabs(s.rcs.x), std::fabs(s.rcs.y));
    ShipFlightNums::Engine EA = E;   // (in a world's air: the top speeds ease from space's to the planet's as she comes down)
    for (const SpaceBody& b : bodies) if (b.solid && b.landable) {
      const double alt = glm::length(s.p - b.c) - b.r;
      if (alt < N.edge.airTop) {
        const float k = (float)std::clamp((alt - N.edge.entryAlt) / std::max(1.0, (double)N.edge.airTop - N.edge.entryAlt), 0.0, 1.0);
        const float kk = k * k * (3 - 2 * k);
        EA.maxSpeed = std::min(EA.maxSpeed, glm::mix(N.planetEngine.maxSpeed, E.maxSpeed, kk));
        EA.boostMaxSpeed = std::min(EA.boostMaxSpeed, glm::mix(N.planetEngine.boostMaxSpeed, E.boostMaxSpeed, kk));
      }
    }
    engineSpeed(N, EA, s, in, turnFrac, false, dt);
    if (s.phase == FlyPhase::Exit) s.speed = std::max(s.speed, glm::dot(s.v, vec3(fwd)) * std::exp(-dt));   // (carried out of the air)
    const dvec3 v0(s.v);
    const dvec3 lateral = (v0 - fwd * glm::dot(v0, fwd)) * std::exp(-(double)std::max(E.directionBrakeMin, E.directionBrake) * dt);
    s.v = vec3(fwd * (double)s.speed + lateral);
    s.p += dvec3(s.v) * (double)dt;
  }
  // ---- never into a body; low over one with land, heading down: into its air ----
  for (const SpaceBody& b : bodies) {
    const dvec3 off = s.p - b.c; const double d = glm::length(off);
    if (!b.solid) continue;
    if (d < b.r + 40.0 && d > 1e-6) { s.p = b.c + off / d * (b.r + 40.0); s.speed = 0; }   // (never under the sea's sphere: the air takes her first)
    if (!b.landable || s.phase == FlyPhase::Pulse) continue;
    if (d - b.r < N.edge.entryAlt && glm::dot(dvec3(s.v), -off) > 0) { ev.entered = true; s.entryBody = b.key; }   // (at the land's own entry height: no drop at the hand-over)
  }
}

// ---- between the land and the globe ----
void globeBasis(double lam, double phi, dvec3& east, dvec3& up, dvec3& south) {
  up = dvec3(std::cos(phi) * std::sin(lam), std::cos(phi) * std::cos(lam), -std::sin(phi));
  east = dvec3(std::cos(lam), -std::sin(lam), 0);
  south = dvec3(std::sin(phi) * std::sin(lam), std::sin(phi) * std::cos(lam), std::cos(phi));
}

void airToSpace(const ShipFlightNums& N, ShipPose& s, double R, GlobeMark& mark) {
  R = std::max(1.0, R);
  const double pole = N.edge.poleDeg * FPI / 180.0;
  const double lam = mark.lam + (s.p.x - mark.x) / R;
  const double phi = std::clamp(mark.phi - (s.p.z - mark.z) / R, -pole, pole);
  mark = {s.p.x, s.p.z, lam, phi};
  dvec3 e, u, so; globeBasis(lam, phi, e, u, so);
  const dmat3 B(e, u, so);   // (the land's east, up, south: the land frame's)
  const dmat3 L = airTurn(s.yaw, s.pitch, s.roll);
  s.v = vec3(B * dvec3(s.v));
  s.q = glm::normalize(glm::quat_cast(B * L));
  s.p = u * (R + (double)N.edge.exitAlt);   // (the same height over the sea as the land's edge: no jump up)
  s.mode = FlyMode::Space; s.phase = FlyPhase::Exit; s.t = 0;
  s.speed = std::max(0.f, s.speed);   // (its way along the nose, carried)
  s.climb = 0; s.aimY = s.aimP = 0; s.realm = -1; s.landHold = 0; s.gear = 0;
}

void spaceToAir(const ShipFlightNums& N, ShipPose& s, double R, const GlobeMark& mark, int realm, int bandBase) {
  R = std::max(1.0, R);
  const dvec3 d = glm::normalize(s.p);
  const double lam = std::atan2(d.x, d.y), phi = std::asin(std::clamp(-d.z, -1.0, 1.0));
  dvec3 e, u, so; globeBasis(lam, phi, e, u, so);
  const dmat3 B(e, u, so), Bt = glm::transpose(B);
  const dmat3 L = Bt * glm::mat3_cast(s.q);
  const dvec3 f = L * dvec3(0, 0, -1);
  const vec3 vl = vec3(Bt * dvec3(s.v));
  s.yaw = (float)std::atan2(-f.x, -f.z);
  s.pitch = std::clamp((float)std::asin(std::clamp(f.y, -1.0, 1.0)), rad(N.air.pitchMin), rad(N.air.pitchMax));
  s.roll = 0;
  s.p = dvec3(mark.x + wrapPi(lam - mark.lam) * R, (double)(bandBase + N.edge.entryY), mark.z - (phi - mark.phi) * R);
  s.v = vl;
  s.speed = std::clamp(glm::dot(vl, vec3(f)), 0.f, N.air.boostTopHigh);
  s.climb = 0; s.aimY = s.aimP = 0;
  s.mode = FlyMode::Air; s.phase = FlyPhase::Entry; s.t = 0; s.realm = realm; s.gear = 0; s.landHold = 0;
}

// a round planet's frame at a flat place: east (+x cells), up, south (+z cells), square
static dmat3 roundBasis(const CubeSphere& S, const dvec3& flat) {
  const dmat3 J = S.frameAt(flat);
  const dvec3 u = glm::normalize(S.spaceOf(flat));
  dvec3 e = J[0] - u * glm::dot(J[0], u); e = glm::normalize(e);
  const dvec3 so = glm::cross(e, u);   // (x x y = z as the world's axes)
  return dmat3(e, u, so);
}
void airToSpaceRound(const ShipFlightNums& N, ShipPose& s, const CubeSphere& S) {
  const dvec3 flat(s.p.x, (double)S.datumY, s.p.z);
  const dmat3 B = roundBasis(S, flat);
  const dmat3 L = airTurn(s.yaw, s.pitch, s.roll);
  s.v = vec3(B * dvec3(s.v));
  s.q = glm::normalize(glm::quat_cast(B * L));
  s.p = glm::normalize(S.spaceOf(flat)) * (S.radius + (double)N.edge.exitAlt);   // (straight up over the spot it left)
  s.mode = FlyMode::Space; s.phase = FlyPhase::Exit; s.t = 0;
  s.speed = std::max(0.f, s.speed);
  s.climb = 0; s.aimY = s.aimP = 0; s.realm = -1; s.landHold = 0; s.gear = 0;
}
void spaceToAirRound(const ShipFlightNums& N, ShipPose& s, const CubeSphere& S, int realm, int bandBase) {
  const dvec3 flat = S.flatOf(glm::normalize(s.p) * S.radius);   // (the spot right under the ship)
  const dmat3 B = roundBasis(S, flat), Bt = glm::transpose(B);
  const dmat3 L = Bt * glm::mat3_cast(s.q);
  const dvec3 f = L * dvec3(0, 0, -1);
  const vec3 vl = vec3(Bt * dvec3(s.v));
  s.yaw = (float)std::atan2(-f.x, -f.z);
  s.pitch = std::clamp((float)std::asin(std::clamp(f.y, -1.0, 1.0)), rad(N.air.pitchMin), rad(N.air.pitchMax));
  s.roll = 0;
  s.p = dvec3(flat.x, (double)(bandBase + N.edge.entryY), flat.z);
  s.v = vl;
  s.speed = std::clamp(glm::dot(vl, vec3(f)), 0.f, N.air.boostTopHigh);
  s.climb = 0; s.aimY = s.aimP = 0;
  s.mode = FlyMode::Air; s.phase = FlyPhase::Entry; s.t = 0; s.realm = realm; s.gear = 0; s.landHold = 0;
}

void orbitToSpace(const ShipFlightNums& N, ShipPose& s, double R) {
  s.p = glm::normalize(dvec3(-0.104, 0.966, -0.19)) * (N.edge.park * std::max(1.0, R));   // (the old orbit view's place)
  s.q = dquat(1, 0, 0, 0); s.v = vec3(0); s.speed = 0; s.aimY = s.aimP = 0;
  s.mode = FlyMode::Space; s.phase = FlyPhase::Space; s.t = 0; s.realm = -1; s.gear = 0;
}

} // namespace dq
