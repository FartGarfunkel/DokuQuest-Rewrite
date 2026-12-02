// client/test_station_steps.cpp — the stations' playtest steps (client/test_script.cpp hands on the ones it doesn't know):
//   {"do":"bank","op":"deposit"|"withdraw","n":N}     the bank used as its app does (a guest's goes to the host)
//   {"do":"balance","n":N}                            the account set to N (a test's start)
//   {"do":"expectBalance","n":N}                      (or "min": N) the account holds that
//   {"do":"expectCoins","n":N}                        the gold coins carried
//   {"do":"openApp","app":"bank"|"trade"|"jobs"|"market","stall":S}   a station terminal's screen opened on that app
//   {"do":"traffic","u":U}                            the stations' clock on to a ship coming in at U on its way (sim/station_traffic.h)
#include "client/app.h"
#include "client/session.h"
#include "sim/wallet.h"
#include "sim/market.h"
#include "sim/station_traffic.h"
#include "sim/level.h"
#include "sim/player.h"
#include "ui/station_apps.h"
#include "assets/station_hull.h"
#include "sim/station_kind.h"
#include "sim/system_model.h"
#include "gen/space_bodies.h"
#include "render/sky.h"

namespace dq {

bool stationTestStep(App& a, const json& st, const std::string& op, void (*result)(bool, const std::string&)) {
  GameSession* s = a.session.get();
  Player* p = s ? s->player : nullptr;
  if (!s || !p) return false;
  Level& lv = *s->level;
  if (op == "bank") {
    walletOrSend(lv, *p, st.value("op", std::string("deposit")), st.value("n", -1));
    return true;
  }
  if (op == "balance") {
    const i64 want = st.value("n", (i64)0), have = walletBalance(*p);
    if (want > have) walletEarn(lv, *p, want - have, "a test"); else if (want < have) walletPay(lv, *p, have - want, "a test");
    return true;
  }
  if (op == "expectBalance") {
    const i64 b = walletBalance(*p);
    if (st.contains("min")) result(b >= st.value("min", (i64)0), "the account holds at least " + coinText(st.value("min", (i64)0)) + " (" + coinText(b) + ")");
    else result(b == st.value("n", (i64)0), "the account holds " + coinText(st.value("n", (i64)0)) + " (" + coinText(b) + ")");
    return true;
  }
  if (op == "expectCoins") {
    const int c = coinsCarried(*p);
    result(c == st.value("n", 0), "carrying " + coinText(st.value("n", 0)) + " (" + coinText(c) + ")");
    return true;
  }
  if (op == "stationSeed") {   // every station drawn as a world of this seed would have it (the variant gallery)
    setStationDrawSeed(st.value("n", 0));
    if (const StationKind* k = stationKind(stationKeyOfRealm(p->realm).empty() ? std::string("waystation") : stationKeyOfRealm(p->realm), st.value("n", 0)))
      DQ_LOG("test: station variant %d: %s (%s, %s, %s)", st.value("n", 0), k->variantName().c_str(), economyName(k->economy), wealthName(k->wealth), conflictName(k->conflict));
    return true;
  }
  if (op == "stationView") {   // in a station's realm: out on its sunlit side, `dist` from its middle, turned `turn` degrees from the sun round its
    // axis (positive: toward its mouth's side), `up` the height over the middle as a share of dist; looking at its middle
    const SkyEnv& e = currentSkyEnv();
    vec3 sh(e.sunDir.x, 0, e.sunDir.z);
    sh = glm::length(sh) > 1e-3f ? glm::normalize(sh) : vec3(0, 0, -1);
    const float t = st.value("turn", 0.f) * 0.0174533f;
    sh = vec3(sh.x * std::cos(t) - sh.z * std::sin(t), 0, sh.x * std::sin(t) + sh.z * std::cos(t));
    const float dist = st.value("dist", 700.f), up = st.value("up", 0.25f);
    const vec3 mid(0, (float)dimBase(DIM_OVERWORLD) + 135.5f, -15.f);
    p->pos = mid + sh * dist + vec3(0, up * dist, 0); p->vel = vec3(0);
    const vec3 d = glm::normalize(mid - (p->pos + vec3(0, p->eye, 0)));
    p->pitch = std::asin(std::clamp(d.y, -1.f, 1.f)); p->yaw = std::atan2(-d.x, -d.z);
    DQ_LOG("test: stationView at %.0f %.0f %.0f (the sun %.2f %.2f %.2f)", p->pos.x, p->pos.y, p->pos.z, e.sunDir.x, e.sunDir.y, e.sunDir.z);
    return true;
  }
  if (op == "lookStation") {   // aim at the system's station in the sky from where you are (the ship's orbit, a world's land); dx/dy degrees aside
    const BodyCard* here = bodyOfRealm(p->realm);
    const bool up = p->realm == REALM_SHIP;
    const json& sr = lv.info.data.is_object() && lv.info.data.contains("ship") ? lv.info.data["ship"] : json();
    const std::string place = up ? (sr.is_object() ? sr.value("orbit", std::string("home")) : std::string("home")) : here ? here->key : std::string("home");
    const SystemModel* sys = systemOfPlace(place);
    const std::vector<std::string> keys = sys ? stationsOfSystem(sys->key) : std::vector<std::string>();
    const StationKind* k = keys.empty() ? nullptr : stationKind(keys[0], (i32)lv.info.seed);
    StationSight sg;
    const SkyEnv& e = currentSkyEnv();
    const bool ok = k && stationSight(lv.info, *k, place, up, e.globeDir, e.globeDist, sg);
    if (!ok) { result(false, "lookStation: no station in this system from " + place); return true; }
    vec3 d = sg.dir;
    const float yaw0 = std::atan2(-d.x, -d.z) + st.value("dx", 0.f) * 0.0174533f, pitch0 = std::asin(std::clamp(d.y, -1.f, 1.f)) + st.value("dy", 0.f) * 0.0174533f;
    p->yaw = yaw0; p->pitch = std::clamp(pitch0, -1.55f, 1.55f);
    DQ_LOG("test: lookStation %s from %s: up %.2f, %.2f degrees across%s", keys[0].c_str(), place.c_str(), d.y, 2 * std::atan(stationRadiusUnits(*k) / sg.dist) * 57.2958, sg.hidden ? " (hidden by its world)" : "");
    return true;
  }
  if (op == "traffic") {   // {"do":"traffic","u":U}: the stations' clock moved on to the next moment a ship coming in is at U on its way
    const std::string key = stationKeyOfRealm(p->realm).empty() ? std::string("waystation") : stationKeyOfRealm(p->realm);
    const float want = st.value("u", 0.75f);
    const double c0 = stationClock(lv.info);
    for (double t = 0; t < 4 * TRAFFIC_ROUND; t += 0.05) {
      bool hit = false;
      for (const TrafficShip& s : stationTraffic(lv.info, key, t)) {
        if (s.phase != TrafficShip::ARRIVING) continue;
        const DockPose at = dockPath(want, s.pad);
        if (glm::distance(at.origin, s.pose.origin) < 0.6f) hit = true;
      }
      if (hit) { lv.info.data["stationClock"] = c0 + t; result(true, "the traffic: a ship coming in, " + std::to_string((int)t) + " s on"); return true; }
    }
    result(false, "the traffic: no ship coming in within four rounds");
    return true;
  }
  if (op == "market") {   // {"do":"market","item":K,"n":N,"buy":true|false}: a deal at the trade terminal, as its app makes it
    marketDealOrSend(lv, *p, st.value("item", std::string()), st.value("n", 1), st.value("buy", true));
    return true;
  }
  if (op == "openApp") {
    StationAppState sa; sa.app = st.value("app", std::string("bank")); sa.stall = st.value("stall", std::string());
    std::vector<StationAppState> apps{sa};
    if (sa.app != "bank") { StationAppState b; b.app = "bank"; apps.push_back(b); }
    a.pushScreen(makeTerminalScreen(st.value("name", std::string("Terminal")), apps, 0));
    return true;
  }
  return false;
}

} // namespace dq
