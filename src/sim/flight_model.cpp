// sim/flight_model.cpp — see flight_model.h
#include "sim/flight_model.h"
#include "common/fs.h"
#include <algorithm>
#include <map>
#include <mutex>

namespace dq {

namespace {
struct Models { std::map<std::string, FlightModel> byKey; FlightModel plain; };
const Models& models() {
  static Models M;
  static std::once_flag once;
  std::call_once(once, [] {
    M.plain.key = "plain";
    auto j = readJson(dataDir() / "space" / "flight.json");
    if (!j || !j->is_object() || !j->contains("models") || !(*j)["models"].is_object()) { DQ_WARN("space: data/space/flight.json missing (the built-in flight numbers)"); return; }
    for (auto& [k, v] : (*j)["models"].items()) {
      if (!v.is_object()) continue;
      FlightModel m; m.key = k;
      auto num = [&](const char* n, float& f) { if (v.contains(n) && v[n].is_number()) f = v[n].get<float>(); };
      num("accel", m.accel); num("top", m.top); num("boostAccel", m.boostAccel); num("boostTop", m.boostTop);
      num("brake", m.brake); num("settle", m.settle); num("floor", m.floor);
      num("burn", m.burn); num("boostBurn", m.boostBurn); num("dampBurn", m.dampBurn);
      M.byKey[k] = m;
    }
  });
  return M;
}
}  // namespace

const FlightModel& flightModel(const std::string& key) {
  const Models& M = models();
  auto it = M.byKey.find(key);
  return it == M.byKey.end() ? M.plain : it->second;
}

float flightDamp(const FlightModel& m, float excess, float dt) {
  if (excess <= 0 || dt <= 0) return 0;
  // firm while quick, easing off as it slows (excess / settle), never softer than the floor so the stop ends
  const float a = std::clamp(excess / std::max(0.01f, m.settle), std::min(m.floor, m.brake), m.brake);
  return std::min(excess, a * dt);
}

FlightOut flightStep(const FlightModel& m, const FlightIn& in, vec3& vel, float dt) {
  FlightOut o;
  if (in.fuel <= 0 || dt <= 0) return o;   // dry: nothing fires, you drift
  float amt = glm::length(in.want);
  const bool pushing = amt > 0.05f;
  const vec3 dir = pushing ? in.want / amt : vec3(0);
  amt = std::min(amt, 1.f);
  o.boosting = pushing && in.boost;
  const float accel = (o.boosting ? m.boostAccel : m.accel) * amt, top = (o.boosting ? m.boostTop : m.top) * amt;
  if (pushing) {
    o.thrust = true;
    const float along = glm::dot(vel, dir);
    if (along < top) { const float dv = std::min(accel * dt, top - along); vel += dir * dv; o.push = dir * dv; }
  }
  if (in.damp) {
    // what they take off: all of it when you've let go; pushing, the drift sideways, any way back against the push and
    // anything over top speed along it
    vec3 unwanted = vel;
    if (pushing) {
      const float al = glm::dot(vel, dir);
      unwanted = vel - dir * al + dir * (al > top ? al - top : al < 0 ? al : 0.f);
    }
    const float u = glm::length(unwanted);
    if (u > 1e-5f) {
      const float d = flightDamp(m, u, dt);
      const vec3 dv = -unwanted / u * d;
      vel += dv; o.fix = dv; o.correct = d > 1e-5f;
      if (!pushing && d >= u) vel = vec3(0);   // (stopped: exactly)
    }
  }
  o.fuel = m.burn * ((pushing ? amt * (o.boosting ? m.boostBurn : 1.f) * dt : 0.f) + m.dampBurn * glm::length(o.fix) / std::max(0.01f, m.brake));
  return o;
}

} // namespace dq
