// sim/ship_combat.cpp — see ship_combat.h
#include "sim/ship_combat.h"
#include "common/seeds.h"
#include <algorithm>
#include <cmath>
#include <mutex>

namespace dq {

using glm::dvec3; using glm::dquat; using glm::dmat3;

const CombatNums& combatNums() {
  static CombatNums N;
  static std::once_flag once;
  std::call_once(once, [] {
    auto j = readJson(dataDir() / "space" / "ship_flight.json");
    if (!j || !j->is_object() || !j->contains("combat") || !(*j)["combat"].is_object()) return;
    const json& c = (*j)["combat"];
    auto f = [&](const char* k, float& v) { if (c.contains(k) && c[k].is_number()) v = c[k].get<float>(); };
    f("gunDamage", N.gunDamage); f("gunRate", N.gunRate); f("gunHeatTime", N.gunHeatTime); f("gunCoolTime", N.gunCoolTime);
    f("gunRange", N.gunRange); f("gunSpeed", N.gunSpeed); f("gunPerModule", N.gunPerModule);
    f("assistPad", N.assistPad); f("assistMouse", N.assistMouse); f("lockCone", N.lockCone); f("lockRange", N.lockRange);
    f("shieldBase", N.shieldBase); f("shieldPerModule", N.shieldPerModule); f("shieldRegen", N.shieldRegen); f("shieldDelay", N.shieldDelay);
    f("hullBase", N.hullBase); f("faultEvery", N.faultEvery); f("hullRegen", N.hullRegen); f("hullRegenAfter", N.hullRegenAfter);
    f("aiHealth", N.aiHealth); f("aiShield", N.aiShield); f("aiShieldTime", N.aiShieldTime); f("aiShieldDelay", N.aiShieldDelay);
    f("aiGunDamage", N.aiGunDamage); f("aiGunSpeed", N.aiGunSpeed); f("aiGunRate", N.aiGunRate); f("aiBurst", N.aiBurst); f("aiBurstGap", N.aiBurstGap);
    f("aiRange", N.aiRange); f("aiAim", N.aiAim); f("aiCruise", N.aiCruise); f("aiBoost", N.aiBoost); f("aiTurn", N.aiTurn);
    f("aiFlee", N.aiFlee); f("aiFleeTime", N.aiFleeTime); f("aiRadius", N.aiRadius); f("aiSpawn", N.aiSpawn);
    if (c.contains("bountyCoins") && c["bountyCoins"].is_number()) N.bountyCoins = c["bountyCoins"].get<int>();
  });
  return N;
}

namespace {
constexpr double SHIP_R = 10;   // (the ship's hull about its middle, for a raider's bolt)
double rad(double deg) { return deg * FPI / 180.0; }
dvec3 fwdOf(const dquat& q) { return q * dvec3(0, 0, -1); }
dvec3 midOf(const ShipPose& me) { return me.p + glm::mat3_cast(me.q) * dvec3(0, 3, 0); }
// turn q's nose toward `want` at no more than rate radians a second
void steer(dquat& q, dvec3 want, double rate, double dt) {
  const dvec3 f = fwdOf(q);
  const double c = std::clamp(glm::dot(f, want), -1.0, 1.0), ang = std::acos(c);
  if (ang < 1e-5) return;
  dvec3 axis = glm::cross(f, want);
  if (glm::dot(axis, axis) < 1e-12) axis = q * dvec3(0, 1, 0);
  q = glm::normalize(glm::angleAxis(std::min(ang, rate * dt), glm::normalize(axis)) * q);
}
// a segment against a sphere: where along it (0..1) it first meets it; < 0 never
double segSphere(dvec3 a, dvec3 b, dvec3 c, double r) {
  const dvec3 d = b - a, m = a - c;
  const double A = glm::dot(d, d), B = glm::dot(m, d), C = glm::dot(m, m) - r * r;
  if (C <= 0) return 0;
  if (A < 1e-12) return -1;
  const double disc = B * B - A * C;
  if (disc < 0) return -1;
  const double t = (-B - std::sqrt(disc)) / A;
  return t >= 0 && t <= 1 ? t : -1;
}
}  // namespace

json CombatState::toJson() const {
  json S = json::array();
  for (const CombatShip& s : ships) if (s.state != CombatShip::GONE && s.state != CombatShip::DOWN)
    S.push_back(json::array({s.id, s.p.x, s.p.y, s.p.z, s.q.w, s.q.x, s.q.y, s.q.z, s.hpMax > 0 ? s.hp / s.hpMax : 0.f, s.shMax > 0 ? s.sh / s.shMax : 0.f, s.cls, s.look, s.pirate, (int)s.state, s.v.x, s.v.y, s.v.z}));
  json Mz = json::array();
  for (const vec3& m : muzzles) Mz.push_back(json::array({m.x, m.y, m.z}));
  json B = json::array();
  for (const Bolt& b : bolts) B.push_back(json::array({b.p.x, b.p.y, b.p.z, b.v.x, b.v.y, b.v.z, b.mine}));
  return {{"sh", sh}, {"shm", shMax}, {"hu", hull}, {"hum", hullMax}, {"ht", heat}, {"hot", hot}, {"fi", firing}, {"tg", target}, {"nf", fired}, {"nd", downs}, {"s", S}, {"b", B}, {"mz", Mz}};
}

void CombatState::fromJson(const json& j) {
  if (!j.is_object()) return;
  at = nowSeconds();
  sh = j.value("sh", sh); shMax = j.value("shm", shMax); hull = j.value("hu", hull); hullMax = j.value("hum", hullMax);
  heat = j.value("ht", heat); hot = j.value("hot", hot); firing = j.value("fi", false); target = j.value("tg", -1); fired = j.value("nf", fired); downs = j.value("nd", downs);
  ships.clear();
  if (j.contains("s") && j["s"].is_array()) for (const json& a : j["s"]) {
    if (!a.is_array() || a.size() < 14) continue;
    CombatShip s; s.id = a[0].get<int>(); s.p = dvec3(a[1].get<double>(), a[2].get<double>(), a[3].get<double>());
    s.q = glm::normalize(dquat(a[4].get<double>(), a[5].get<double>(), a[6].get<double>(), a[7].get<double>()));
    s.hpMax = s.shMax = 1; s.hp = a[8].get<float>(); s.sh = a[9].get<float>(); s.cls = a[10].get<std::string>(); s.look = a[11].get<int>();
    s.pirate = a[12].get<bool>(); s.state = (CombatShip::State)a[13].get<int>();
    if (a.size() >= 17) s.v = vec3(a[14].get<float>(), a[15].get<float>(), a[16].get<float>());
    ships.push_back(s);
  }
  muzzles.clear();
  if (j.contains("mz") && j["mz"].is_array()) for (const json& a : j["mz"]) if (a.is_array() && a.size() >= 3) muzzles.push_back(vec3(a[0].get<float>(), a[1].get<float>(), a[2].get<float>()));
  bolts.clear();
  if (j.contains("b") && j["b"].is_array()) for (const json& a : j["b"]) {
    if (!a.is_array() || a.size() < 7) continue;
    Bolt b; b.p = dvec3(a[0].get<double>(), a[1].get<double>(), a[2].get<double>()); b.v = vec3(a[3].get<float>(), a[4].get<float>(), a[5].get<float>()); b.mine = a[6].get<bool>(); b.life = 1;
    bolts.push_back(b);
  }
}

void combatFit(const CombatNums& N, CombatState& c, float firepower, float shieldModules, float gunTech, float shieldTech,
               float rateTech, float heatTech, float reachTech) {
  c.gunMul = (1 + N.gunPerModule * std::max(0.f, firepower)) * std::max(0.1f, gunTech);
  c.rateMul = std::max(0.1f, rateTech); c.heatMul = std::max(0.1f, heatTech); c.reachMul = std::max(0.1f, reachTech);
  const float sm = N.shieldBase * (1 + N.shieldPerModule * std::max(0.f, shieldModules)) * std::max(0.1f, shieldTech);
  if (std::fabs(sm - c.shMax) > 0.01f) { c.sh = c.shMax > 0 ? c.sh / c.shMax * sm : sm; c.shMax = sm; }
  if (c.hullMax != N.hullBase) { c.hull = c.hullMax > 0 ? c.hull / c.hullMax * N.hullBase : N.hullBase; c.hullMax = N.hullBase; }
  c.sh = std::clamp(c.sh, 0.f, c.shMax); c.hull = std::clamp(c.hull, 0.f, c.hullMax);
}

void combatSpawn(const CombatNums& N, CombatState& c, const ShipPose& me, int n, u64 seed) {
  static const char* CLS[4] = {"fighter", "fighter", "explorer", "hauler"};
  const dvec3 mid = midOf(me), f = fwdOf(me.q);
  for (int i = 0; i < n; i++) {
    u64 h = seeds::mix64(seed + (u64)i * 0x9E3779B97F4A7C15ull);
    const double a = (h % 6283) / 1000.0, e = ((h >> 16) % 1000) / 1000.0 - 0.5;
    const dvec3 side = glm::normalize(glm::cross(f, dvec3(0, 1, 0)) + dvec3(1e-6));
    const dvec3 dir = glm::normalize(f * std::cos(a) + side * std::sin(a) + dvec3(0, e, 0));
    CombatShip s; s.id = c.nextId++; s.cls = CLS[(h >> 24) % 4]; s.look = (int)((h >> 32) % 4); s.pirate = true;
    s.p = mid + dir * (double)(N.aiSpawn * (0.8 + 0.4 * (((h >> 40) % 100) / 100.0)));
    s.hp = s.hpMax = N.aiHealth; s.sh = s.shMax = N.aiShield;
    s.q = dquat(1, 0, 0, 0); steer(s.q, glm::normalize(mid - s.p), 10, 1);
    s.v = vec3(fwdOf(s.q) * (double)N.aiCruise);
    s.burst = (float)(i * 0.7);
    c.ships.push_back(s);
  }
}

dvec3 combatLead(const CombatNums& N, const CombatShip& s, dvec3 from) {
  const double t = glm::length(s.p - from) / std::max(1.f, N.gunSpeed);
  return s.p + dvec3(s.v) * t;
}

int combatPickTarget(const CombatNums& N, const CombatState& c, const ShipPose& me) {
  const dvec3 mid = midOf(me), f = fwdOf(me.q);
  int best = -1; double bestAng = rad(N.lockCone);
  for (const CombatShip& s : c.ships) {
    if (s.state >= CombatShip::GONE) continue;
    const dvec3 to = s.p - mid; const double d = glm::length(to);
    if (d < 1 || d > N.lockRange * c.reachMul) continue;
    const double ang = std::acos(std::clamp(glm::dot(f, to / d), -1.0, 1.0));
    if (ang < bestAng) { bestAng = ang; best = s.id; }
  }
  return best;
}

void combatStep(const CombatNums& N, CombatState& c, const ShipPose& me, const CombatIn& in, float dt, CombatEvents& ev, const RockRay& rocks) {
  if (dt <= 0) return;
  c.t += dt;
  const dmat3 R = glm::mat3_cast(me.q);
  const dvec3 mid = midOf(me), f = fwdOf(me.q), meV = dvec3(me.v);
  c.target = combatPickTarget(N, c, me);
  // ---- the cannon: held, it fires and heats; overheated, it's locked till it cools ----
  c.firing = in.fire && !c.hot;
  if (c.firing) {
    c.heat += dt / std::max(0.1f, N.gunHeatTime * c.heatMul);
    c.fireT -= dt;
    while (c.fireT <= 0) {
      c.fireT += 1.f / std::max(0.1f, N.gunRate * c.rateMul);
      const dvec3 muzzle = me.p + R * (c.muzzles.empty() ? dvec3(0, 2.5, -13) : dvec3(c.muzzles[(size_t)c.fired % c.muzzles.size()]));
      dvec3 dir = f;
      for (const CombatShip& s : c.ships) if (s.id == c.target) {   // (a bolt bends to the locked target near the nose: the pad's lock-on)
        const dvec3 lead = glm::normalize(combatLead(N, s, muzzle) - muzzle);
        if (std::acos(std::clamp(glm::dot(f, lead), -1.0, 1.0)) < rad(in.pad ? N.assistPad : N.assistMouse)) dir = lead;
      }
      Bolt b; b.p = muzzle; b.v = vec3(dir * (double)N.gunSpeed + meV); b.life = N.gunRange / std::max(1.f, N.gunSpeed); b.dmg = N.gunDamage * c.gunMul; b.mine = true;
      c.bolts.push_back(b); c.fired++;
    }
    if (c.heat >= 1) { c.heat = 1; c.hot = true; ev.overheat = true; }
  } else {
    c.fireT = std::max(0.f, c.fireT - dt);
    c.heat = std::max(0.f, c.heat - dt / std::max(0.1f, N.gunCoolTime));
    if (c.hot && c.heat <= 0) c.hot = false;
  }
  // ---- the raiders: each closes in, runs at the ship firing in bursts, breaks away, comes round; turns tail when hurt ----
  for (CombatShip& s : c.ships) {
    if (s.state >= CombatShip::GONE) continue;
    s.stateT += dt;
    const dvec3 to = mid - s.p; const double d = std::max(1e-6, glm::length(to));
    if (s.hp < N.aiFlee * s.hpMax && s.state != CombatShip::FLEE) { s.state = CombatShip::FLEE; s.stateT = 0; }
    dvec3 want = to / d; double speed = N.aiCruise;
    switch (s.state) {
      case CombatShip::APPROACH:
        speed = d > 3000 ? N.aiBoost : std::max((double)N.aiCruise * 2, glm::length(meV));
        if (d < N.aiRange) { s.state = CombatShip::ATTACK; s.stateT = 0; }
        break;
      case CombatShip::ATTACK: {
        const dvec3 lead = mid + meV * (d / std::max(1.f, N.aiGunSpeed));
        want = glm::normalize(lead - s.p);
        speed = std::clamp(glm::length(meV) * 0.9, (double)N.aiCruise, (double)N.aiBoost);
        if (s.stateT > 6 || d < 150) {
          s.state = CombatShip::BREAK; s.stateT = 0;
          const dvec3 side = glm::normalize(glm::cross(want, dvec3(0, 1, 0)) + dvec3(1e-6));
          s.breakTo = s.p + side * (s.id % 2 ? 800.0 : -800.0) + fwdOf(s.q) * 500.0;
        }
        break;
      }
      case CombatShip::BREAK:
        want = glm::normalize(s.breakTo - s.p + dvec3(1e-6)); speed = N.aiCruise * 3;
        if (s.stateT > 3) { s.state = CombatShip::APPROACH; s.stateT = 0; }
        break;
      case CombatShip::FLEE:
        want = -to / d; speed = s.stateT < N.aiFleeTime * 0.5f ? N.aiCruise * 2.0 : (double)N.aiBoost;   // (turning away while its drive spools up, then gone at full burn)
        if (s.stateT > N.aiFleeTime) { s.state = CombatShip::GONE; ev.fled.push_back(s.id); }
        break;
      default: break;
    }
    steer(s.q, want, N.aiTurn, dt);
    s.v = vec3(fwdOf(s.q) * speed);
    s.p += dvec3(s.v) * (double)dt;
    // its gun: bursts while it runs at the ship with its nose on it
    s.burst += dt;
    const float cycle = N.aiBurst + N.aiBurstGap;
    const bool inBurst = std::fmod(s.burst, cycle) < N.aiBurst;
    const double aim = std::acos(std::clamp(glm::dot(fwdOf(s.q), to / d), -1.0, 1.0));
    if (s.state == CombatShip::ATTACK && inBurst && aim < rad(N.aiAim) && d < N.aiRange * 1.4) {
      s.fireT -= dt;
      while (s.fireT <= 0) {
        s.fireT += 1.f / std::max(0.1f, N.aiGunRate);
        const dvec3 muzzle = s.p + fwdOf(s.q) * 10.0;
        const dvec3 dir = glm::normalize(mid + meV * (d / std::max(1.f, N.aiGunSpeed)) - muzzle);
        Bolt b; b.p = muzzle; b.v = vec3(dir * (double)N.aiGunSpeed); b.life = (float)(N.aiRange * 1.6 / N.aiGunSpeed); b.dmg = N.aiGunDamage; b.mine = false;
        c.bolts.push_back(b);
      }
    }
    if (c.t - s.hitAt > N.aiShieldDelay) s.sh = std::min(s.shMax, s.sh + s.shMax / std::max(0.1f, N.aiShieldTime) * dt);
  }
  // ---- the bolts: along their way this step, into a raider, the ship or a rock ----
  for (Bolt& b : c.bolts) {
    if (b.life <= 0) continue;
    const dvec3 a = b.p, e = b.p + dvec3(b.v) * (double)dt;
    b.p = e; b.life -= dt;
    if (b.mine) {
      for (CombatShip& s : c.ships) {
        if (s.state >= CombatShip::GONE) continue;
        if (segSphere(a, e, s.p, N.aiRadius) < 0) continue;
        b.life = 0; s.hitAt = c.t; ev.hits.push_back(s.p);
        float dmg = b.dmg;
        if (s.sh > 0) { const float took = std::min(s.sh, dmg); s.sh -= took; dmg -= took; }
        s.hp -= dmg;
        if (s.hp <= 0) { s.hp = 0; s.state = CombatShip::DOWN; ev.down.push_back(s.id); ev.downAt.push_back(s.p); c.downs++; }
        break;
      }
      std::string field; int rock = -1; dvec3 at;
      if (b.life > 0 && rocks && rocks(a, e, field, rock, at)) { b.life = 0; ev.rocks.push_back({field, rock}); }
    } else if (segSphere(a, e, mid, SHIP_R) >= 0) {
      b.life = 0; c.hitAt = c.t;
      if (c.sh > 0) { c.sh = std::max(0.f, c.sh - b.dmg); ev.shieldHits++; }
      else {
        c.hull = std::max(0.f, c.hull - b.dmg); ev.hullHits++;
        if (c.hull / std::max(1.f, c.hullMax) < c.faultMark - N.faultEvery) { c.faultMark -= N.faultEvery; ev.fault = true; }
      }
    }
  }
  c.bolts.erase(std::remove_if(c.bolts.begin(), c.bolts.end(), [](const Bolt& b) { return b.life <= 0; }), c.bolts.end());
  c.ships.erase(std::remove_if(c.ships.begin(), c.ships.end(), [](const CombatShip& s) { return s.state >= CombatShip::GONE; }), c.ships.end());
  // ---- the ship's own shields back after a while clear of hits; the hull mends slowly once the fight is over ----
  if (c.t - c.hitAt > N.shieldDelay) c.sh = std::min(c.shMax, c.sh + N.shieldRegen * dt);
  if (!c.fighting() && c.t - c.hitAt > N.hullRegenAfter) { c.hull = std::min(c.hullMax, c.hull + N.hullRegen * dt); if (c.hull >= c.hullMax) c.faultMark = 1; }
}

} // namespace dq
