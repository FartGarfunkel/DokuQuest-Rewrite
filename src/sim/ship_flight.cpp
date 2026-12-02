// sim/ship_flight.cpp — see ship_flight.h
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
    const json p = J.value("pulse", json::object());
    f(p, "charge", N.pulse.charge); f(p, "spool", N.pulse.spool); f(p, "speedMin", N.pulse.speedMin); f(p, "speedMax", N.pulse.speedMax);
    f(p, "speedPerBlock", N.pulse.speedPerBlock); f(p, "stopRadii", N.pulse.stopRadii); f(p, "stopMin", N.pulse.stopMin);
    f(p, "exitSpeed", N.pulse.exitSpeed); f(p, "cooldown", N.pulse.cooldown); f(p, "cellSeconds", N.pulse.cellSeconds);
    f(p, "alignDeg", N.pulse.alignDeg); f(p, "alignRate", N.pulse.alignRate);
    const json t = J.value("takeoff", json::object());
    f(t, "height", N.takeoff.height); f(t, "time", N.takeoff.time);
    const json ln = J.value("launch", json::object());
    f(ln, "charge", N.launch.charge); f(ln, "cost", N.launch.cost); f(ln, "regenSeconds", N.launch.regenSeconds); f(ln, "cellCharge", N.launch.cellCharge);
    const json l = J.value("landing", json::object());
    f(l, "reach", N.landing.reach); f(l, "maxSpeed", N.landing.maxSpeed); f(l, "maxAngle", N.landing.maxAngle); f(l, "maxSlope", N.landing.maxSlope);
    f(l, "hover", N.landing.hover); f(l, "time", N.landing.time); f(l, "press", N.landing.press); f(l, "lowFrac", N.landing.lowFrac);
    f(l, "obstacle", N.landing.obstacle); f(l, "sink", N.landing.sink);
    const json e = J.value("edge", json::object());
    i(e, "exitY", N.edge.exitY); f(e, "exitAlt", N.edge.exitAlt); f(e, "entryAlt", N.edge.entryAlt); i(e, "entryY", N.edge.entryY);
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
void flyAir(const ShipFlightNums& N, ShipPose& s, const HelmIn& in, const GroundFn& ground, const ShipFootprint& fp,
            int bandBase, float gravity, float launch, float dt, FlyEvents& ev) {
  const auto& A = N.air;
  if (dt <= 0) return;
  if (s.mode == FlyMode::Landed) {
    s.phase = FlyPhase::Landed; s.gear = 1; s.v = vec3(0); s.speed = s.climb = 0; s.aimY = s.aimP = 0; s.pitch = s.roll = 0;
    if (in.up > 0.5f) {   // lift off: up on the launch thrusters, the gear stowed on the way
      (void)gravity;
      if (launch < N.launch.cost) { ev.dry = true; ev.say = "The launch thrusters are drained: they fill again by themselves, or use a fuel cell on the drive core"; return; }
      s.mode = FlyMode::Air; s.phase = FlyPhase::Takeoff; s.t = 0;
      s.from = s.p; s.to = s.p + dvec3(0, N.takeoff.height, 0);
      ev.tookOff = true; ev.launch += N.launch.cost;
    }
    return;
  }
  s.mode = FlyMode::Air;
  if (s.phase == FlyPhase::Takeoff) {
    s.t += dt;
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
  // ---- turning: the nose follows the look at the hull's own rates; a bank into the turn, the pilot's own roll ----
  s.aimY = std::clamp(s.aimY + in.aimYaw, -A.aimMax, A.aimMax);
  s.aimP = std::clamp(s.aimP + in.aimPitch, -A.aimMax, A.aimMax);
  const float dy = std::clamp(s.aimY, -A.yawRate * dt, A.yawRate * dt); s.aimY -= dy;
  const float dp = std::clamp(s.aimP, -A.pitchRate * dt, A.pitchRate * dt); s.aimP -= dp;
  const float np0 = s.pitch + dp;
  s.pitch = std::clamp(np0, rad(A.pitchMin), rad(A.pitchMax));
  if (s.pitch != np0) s.aimP = 0;
  // the nose eases up out of a dive the pilot isn't holding (to 10 degrees down), and level while the land key is held
  if (std::fabs(s.aimP) < 1e-3f) {
    const float floorP = in.land ? 0.f : -rad(10), ceilP = in.land ? 0.f : rad(A.pitchMax);
    if (s.pitch < floorP) s.pitch = std::min(floorP, s.pitch + 0.6f * dt);
    else if (s.pitch > ceilP) s.pitch = std::max(ceilP, s.pitch - 0.6f * dt);
  }
  if (std::fabs(in.roll) > 0.05f) s.roll = std::clamp(s.roll + in.roll * A.rollRate * dt, -rad(A.bankMax), rad(A.bankMax));
  else {
    const float want = std::clamp(-(dy / dt) / std::max(0.1f, A.yawRate), -1.f, 1.f) * rad(10.5f);   // (into the look's turn)
    s.roll += (want - s.roll) * std::min(1.f, dt * 3.f / std::max(0.05f, A.rollAuto));
  }
  const float bankK = std::min(1.f, std::fabs(s.speed) / 12.f);
  const float bank = std::fabs(in.roll) > 0.05f ? s.roll : 0.f;   // (a bank the pilot holds turns the ship; the look's own lean doesn't add to it)
  s.yaw = (float)wrapPi((double)s.yaw + dy - std::sin(bank) * A.bankTurn * bankK * dt);
  // ---- speed along the nose: thrust toward its top, let go and it slows to a hover, braked to a stop and backed ----
  const bool high = s.p.y - bandBase > A.highFrom;
  const float top = in.boost ? (high ? A.boostTopHigh : A.boostTop) : (high ? A.topHigh : A.top);
  const bool thrusting = in.thrust > 0.05f, braking = in.brake > 0.05f;
  float target = thrusting ? top * std::min(1.f, in.thrust) : 0.f;
  if (braking) target = s.speed > 0.5f ? 0.f : -A.reverseTop * std::min(1.f, in.brake);
  if (s.speed < target) s.speed = std::min(target, s.speed + (thrusting ? (in.boost ? A.boostThrust : A.thrust) : braking ? A.brake * 0.5f : A.coast) * dt);
  else s.speed = std::max(target, s.speed - (braking ? A.brake * std::max(0.3f, in.brake) : A.coast) * dt);
  // the hover's own climb and drop
  const float wantClimb = (in.up - in.down) * A.lift;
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
  if (known && np.y < gtop + A.clearance) { np.y = gtop + A.clearance; s.climb = std::max(s.climb, 0.f); }
  if (np.y - bandBase > A.ceilingY) np.y = bandBase + A.ceilingY;
  if (np.y - bandBase >= N.edge.exitY) ev.exited = true;   // (the edge: out to space, sim/ship_fly.cpp)
  s.v = vec3((np - s.p) / (double)dt); s.p = np;
  // ---- landing: hold the land key low, slow and level over ground that will take the legs ----
  const float wasHeld = s.landHold;
  s.landHold = in.land ? s.landHold + dt : 0.f;
  if (s.landHold >= N.landing.press && known) {
    const bool sayNow = wasHeld < N.landing.press || std::floor((s.landHold - N.landing.press) / 2.f) != std::floor((wasHeld - N.landing.press) / 2.f);
    std::string why;
    if (s.p.y - gtop > N.landing.reach) why = "Too high to land: keep holding down to come lower";
    else if (std::fabs(s.speed) > N.landing.maxSpeed) why = "Too fast to land: slow down first";
    else if (std::fabs(s.pitch) > rad(N.landing.maxAngle) || std::fabs(s.roll) > rad(N.landing.maxAngle)) why = "Level out to land";
    else {
      const float qy = quarterYaw(s.yaw);
      LandCheck c = landingCheck(N, s.p, qy, ground, fp);
      dvec3 at = s.p;
      // refused right under it: a clear spot close by (two rings round it) will do, tried now and then while it's held
      if (!c.ok && sayNow && c.why.find("isn't in sight") == std::string::npos)
        for (int ring = 1; ring <= 2 && !c.ok; ring++) for (int k = 0; k < 8 && !c.ok; k++) {
          const double a = k * FPI / 4 + ring * 0.4, r = ring * 7.0;
          const dvec3 q = s.p + dvec3(std::cos(a) * r, 0, std::sin(a) * r);
          const LandCheck t = landingCheck(N, q, qy, ground, fp);
          if (t.ok) { c = t; at = q; }
        }
      if (!c.ok) why = "No landing here: " + c.why;
      else {
        s.phase = FlyPhase::Landing; s.t = 0; s.from = s.p; s.to = landingSpot(at, qy, c.footY, fp);
        s.fromYaw = s.yaw; s.toYaw = qy; s.speed = s.climb = 0; s.aimY = s.aimP = 0;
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
  s.aimY = std::clamp(s.aimY + in.aimYaw, -S.aimMax, S.aimMax);
  s.aimP = std::clamp(s.aimP + in.aimPitch, -S.aimMax, S.aimMax);
  const float dy = std::clamp(s.aimY, -S.yawRate * slow * dt, S.yawRate * slow * dt); s.aimY -= dy;
  const float dp = std::clamp(s.aimP, -S.pitchRate * slow * dt, S.pitchRate * slow * dt); s.aimP -= dp;
  const float dr = in.roll * S.rollRate * dt;
  s.q = glm::normalize(s.q * glm::angleAxis((double)dy, dvec3(0, 1, 0)) * glm::angleAxis((double)dp, dvec3(1, 0, 0)) * glm::angleAxis(-(double)dr, dvec3(0, 0, 1)));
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
        if (d < 1 || (!b.solid && s.pulseLeaving.find("|" + b.key + "|") != std::string::npos)) continue;
        const double ang = std::acos(std::clamp(glm::dot(fwd, to / d), -1.0, 1.0));
        if (ang < bestAng) { bestAng = ang; bestTo = to / d; }
      }
      if (glm::dot(bestTo, bestTo) > 0.5 && bestAng > 1e-4) {
        const dvec3 axis = glm::normalize(glm::cross(fwd, bestTo));
        s.q = glm::normalize(glm::angleAxis(std::min(bestAng, (double)P.alignRate * dt), axis) * s.q);
        fwd = s.q * dvec3(0, 0, -1);
      }
    }
    const float target = pulseSpeedFor(N, clear);
    s.pulseSpeed += (target - s.pulseSpeed) * std::min(1.f, dt / std::max(0.02f, P.spool));
    s.pulsePaid -= dt;
    bool stop = in.brake > 0.5f, dry = false;
    if (s.pulsePaid <= 0) { if (fuel - ev.cells >= 1) { ev.cells++; s.pulsePaid += P.cellSeconds; } else { stop = true; dry = true; } }
    for (const SpaceBody& b : bodies) {   // (a body its course runs into: out of the drive that far short of its face)
      if (!b.solid && s.pulseLeaving.find("|" + b.key + "|") != std::string::npos) continue;
      const dvec3 to = b.c - s.p;
      const double along = glm::dot(fwd, to), miss2 = glm::dot(to, to) - along * along, rr = b.r * b.r;
      if (along <= 0 || miss2 >= rr) continue;
      const double hit = along - std::sqrt(rr - miss2);
      // (a body: well short of its face; a station or a place in space: close enough to fly the rest in a few seconds)
      if (hit < (b.solid ? std::max((double)P.stopMin, (double)P.stopRadii * b.r) : (double)P.stopMin * 0.6)) stop = true;
    }
    if (stop) {
      s.phase = FlyPhase::PulseExit; s.t = 0; s.pulseCool = P.cooldown; s.pulseCharge = 0; ev.pulseEnd = true;
      if (dry) { ev.dry = true; ev.say = "The pulse drive dies: the tank is dry"; }
    }
    s.v = vec3(fwd * (double)s.pulseSpeed);
    s.p += fwd * (double)s.pulseSpeed * (double)dt;
  } else if (s.phase == FlyPhase::PulseExit) {
    s.t += dt;
    s.pulseSpeed += (P.exitSpeed - s.pulseSpeed) * std::min(1.f, dt * 8.f);
    s.v = vec3(fwd * (double)s.pulseSpeed);
    s.p += fwd * (double)s.pulseSpeed * (double)dt;
    if (s.t >= 0.5f) { s.phase = FlyPhase::Space; s.t = 0; s.speed = P.exitSpeed; s.pulseSpeed = 0; }
  } else {
    if (in.pulse && s.pulseCool <= 0) {
      if (s.phase != FlyPhase::PulseCharge) { s.phase = FlyPhase::PulseCharge; s.pulseCharge = 0; }
      s.pulseCharge += dt;
      if (s.pulseCharge >= P.charge) {
        if (fuel < 1) { ev.dry = true; ev.say = "The tank is dry: the pulse drive runs on fuel cells"; s.phase = FlyPhase::Space; s.pulseCharge = 0; s.pulseCool = P.cooldown; }
        else {
          s.phase = FlyPhase::Pulse; s.t = 0; s.pulsePaid = P.cellSeconds; ev.cells += 1; ev.pulseStart = true; s.pulseSpeed = std::max(0.f, s.speed); s.pulseCharge = 0;
          s.pulseLeaving.clear();   // (a place or station she's still alongside: the one she's leaving, not where she's going)
          for (const SpaceBody& b : bodies) if (!b.solid && glm::length(b.c - s.p) < b.r + 2.0 * P.stopMin) s.pulseLeaving += "|" + b.key + "|";
        }
      }
    } else if (s.phase == FlyPhase::PulseCharge) { s.phase = FlyPhase::Space; s.pulseCharge = 0; }   // (let go too soon)
    else if (s.phase != FlyPhase::Exit) s.phase = FlyPhase::Space;
    // thrust along the nose; let go and the dampers bring it to rest
    const bool thrusting = in.thrust > 0.05f, braking = in.brake > 0.05f;
    const float top = in.boost ? S.boostTop : S.top;
    const float target = braking ? 0.f : thrusting ? top * std::min(1.f, in.thrust) : 0.f;
    if (s.speed < target) s.speed = std::min(target, s.speed + (in.boost ? S.boostThrust : S.thrust) * dt);
    else s.speed = std::max(target, s.speed - (braking ? S.brake : S.coast) * dt);
    if (s.phase == FlyPhase::Exit) s.speed = std::max(s.speed, glm::dot(s.v, vec3(fwd)) * std::exp(-dt));   // (carried out of the air)
    s.v = vec3(fwd * (double)s.speed);
    s.p += dvec3(s.v) * (double)dt;
  }
  // ---- never into a body; low over one with land, heading down: into its air ----
  for (const SpaceBody& b : bodies) {
    const dvec3 off = s.p - b.c; const double d = glm::length(off);
    if (!b.solid) continue;
    if (d < b.r * 1.005 && d > 1e-6) { s.p = b.c + off / d * (b.r * 1.005); s.speed = 0; }
    if (!b.landable || s.phase == FlyPhase::Pulse) continue;
    if (d - b.r < N.edge.entryAlt * b.r && glm::dot(dvec3(s.v), -off) > 0) { ev.entered = true; s.entryBody = b.key; }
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
  s.p = u * (R * (1.0 + N.edge.exitAlt));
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

void orbitToSpace(const ShipFlightNums& N, ShipPose& s, double R) {
  s.p = glm::normalize(dvec3(-0.104, 0.966, -0.19)) * (N.edge.park * std::max(1.0, R));   // (the old orbit view's place)
  s.q = dquat(1, 0, 0, 0); s.v = vec3(0); s.speed = 0; s.aimY = s.aimP = 0;
  s.mode = FlyMode::Space; s.phase = FlyPhase::Space; s.t = 0; s.realm = -1; s.gear = 0;
}

} // namespace dq
