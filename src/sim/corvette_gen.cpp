// sim/corvette_gen.cpp — every world's own starting corvette, rolled from its seed the corvette builder's way (sim/
// ship_modules.h): the rooms stay the starter's (cockpit, the closed hab, the engine room with the repairs' machines, the
// stern airlock with its floor hatch and ramp: their cells are the ship realm's, gen/ship_designs.cpp), and every part
// bolted onto them is picked from the measured parts that kind's faces take: a wing pair on the hab's flanks, side
// boosters or thruster stacks on the engine room, a reactor (on the engine room's roof, or the airlock's under a cowl),
// a gun on the hab's roof, a sensor on the airlock's or engine room's roof now and then, a rear engine on the stern, a paint scheme. Each pick is
// kept only while the assembly holds together (shipAssemblyProblem: the same rules the workshop builds by), so the ship
// always has its cockpit, hab, gear, thrusters, reactor, accessway and weapon.
#include "sim/ship_modules.h"
#include "sim/ship_paint.h"
#include <algorithm>

namespace dq {

namespace {
struct Roll {
  u64 s;
  explicit Roll(i32 seed) : s(((u64)(u32)seed + 0x51ED27A1ull) * 0x9E3779B97F4A7C15ull) {}
  u64 next() { u64 z = (s += 0x9E3779B97F4A7C15ull); z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull; z = (z ^ (z >> 27)) * 0x94D049BB133111EBull; return z ^ (z >> 31); }
  float f() { return (float)(next() >> 40) / (float)(1ull << 24); }
  // one of the keys that are real modules ("" when none is)
  std::string pick(const std::vector<std::string>& keys) {
    std::vector<std::string> ok;
    for (const auto& k : keys) if (shipModule(k)) ok.push_back(k);
    return ok.empty() ? std::string() : ok[(size_t)(next() % ok.size())];
  }
};
}  // namespace

bool corvetteAssembly(i32 seed, ShipAssembly& out, const json& cuts) {
  if (!shipAssembly("corvette", seed, out, cuts)) return false;
  if (seed == 0) return true;   // (the starter as the data lays it out: the rooms' own cells are built from this one)
  // the base's tuned stacks and wings, kept for when the roll picks them again
  json stackParams = json::object(), wingParams = json::object();
  for (const PlacedModule& m : out.mounts) {
    if (m.def->key == "thrusters_stack3" && stackParams.empty()) stackParams = m.own;
    if (m.def->key == "wing_swept" && wingParams.empty()) wingParams = m.own;
  }
  // everything but the legs comes off (the legs' heights are the ramp's and the hatch's: kept as built)
  out.mounts.erase(std::remove_if(out.mounts.begin(), out.mounts.end(), [](const PlacedModule& m) { return m.def->kind != "legs"; }), out.mounts.end());
  Roll R(seed);
  enum { COCKPIT = 0, HAB = 1, ENGINE = 2, AIRLOCK = 3 };
  if (out.spine.size() < 4) return true;
  auto fit = [&](const std::string& key, int on, const std::string& face, const json& own = json::object()) {
    if (key.empty()) return false;
    const ShipModuleDef* d = shipModule(key);
    PlacedModule m;
    if (!shipPlace(key, (int)(R.next() % std::max<size_t>(1, d->variants.size())), m, 0, on, face)) return false;
    if (own.is_object() && !own.empty()) { m.own = own; for (auto& [k, v] : own.items()) m.params[k] = v; }
    out.mounts.push_back(m);
    if (!shipAssemblyProblem(out).empty()) { out.mounts.pop_back(); return false; }
    return true;
  };
  auto pair = [&](const std::string& key, int on, const json& own = json::object()) {
    const ShipModuleDef* d = shipModule(key);
    if (!d) return false;
    const int v = (int)(R.next() % std::max<size_t>(1, d->variants.size()));   // (both sides the same cut: a matched pair)
    bool ok = true;
    for (const char* face : {"port", "starboard"}) {
      PlacedModule m;
      if (!shipPlace(key, v, m, 0, on, face)) { ok = false; break; }
      if (own.is_object() && !own.empty()) { m.own = own; for (auto& [k, vv] : own.items()) m.params[k] = vv; }
      out.mounts.push_back(m);
      if (!shipAssemblyProblem(out).empty()) { out.mounts.pop_back(); ok = false; break; }
    }
    return ok;
  };
  // ---- the wings on the hab's flanks (the reference starter's pair over its hab)
  {
    const std::string w = R.pick({"wing_swept", "wing_swept", "wing_e", "wing_g", "wing_i", "wing_j", "wing_k", "wing_m", "wing_o_0", "wing_o_2",
                                  "wing_t", "wing_u", "wing_v", "wing_delta", "wing_blade"});
    if (!pair(w, HAB, w == "wing_swept" ? wingParams : json::object())) pair("wing_swept", HAB, wingParams);
  }
  // ---- the engine room's flanks: side boosters, or the stacked thrusters
  {
    const std::string s = R.pick({"thrusters_stack3", "booster_a", "booster_c", "booster_d", "booster_n"});
    if (!pair(s, ENGINE, s == "thrusters_stack3" ? stackParams : json::object())) pair("thrusters_stack3", ENGINE, stackParams);
  }
  // ---- the reactor: on the engine room's roof, or under a cowl there with the reactor on the airlock's roof
  {
    const std::vector<std::string> reactors = {"reactor_0", "reactor_1", "reactor_2", "reactor_3", "reactor_4", "reactor_5", "reactor_6"};
    const bool cowl = R.f() < 0.4f && fit("cowl_raked", ENGINE, "top");
    if (cowl) fit(R.pick(reactors), AIRLOCK, "top");
    else {
      fit(R.pick(reactors), ENGINE, "top");
      if (R.f() < 0.5f) fit(R.pick({"shield_a", "shield_b", "shield_c", "shield_d", "shield_e"}), AIRLOCK, "top");
    }
  }
  // ---- the gun on the hab's roof (the starter's turret)
  if (!fit(R.pick({"gun_a", "gun_b", "gun_c", "gun_d", "gun_e", "gun_f", "gun_h", "turret_cannon", "turret_twin", "turret_rotary"}), HAB, "top"))
    fit("turret_cannon", HAB, "top");
  // ---- a sensor now and then: on the airlock's roof, else the engine room's (never the cockpit's: nothing bolts onto a
  // cockpit's roof, the reference's rule, the owner 2026-12-03)
  if (R.f() < 0.45f) { const std::string s = R.pick({"scanner_dish", "scanner_array", "scanner_radome"}); if (!fit(s, AIRLOCK, "top")) fit(s, ENGINE, "top"); }
  // ---- a rear engine on the stern
  if (R.f() < 0.75f) fit(R.pick({"engine_a", "engine_b", "engine_c", "engine_d", "engine_e", "engine_f", "engine_g", "engine_h", "engine_j", "drive_twin", "drive_ring"}), AIRLOCK, "aft");
  // ---- its paint: bare plates now and then, else one of the paint rack's schemes
  {
    const std::vector<std::string> P = shipPaintsOf("player");
    if (!P.empty() && R.f() < 0.75f) out.paint = P[(size_t)(R.next() % P.size())];
  }
  static i32 told = 0;
  if (told != seed) { told = seed; std::string s; for (const PlacedModule& m : out.mounts) s += " " + m.def->key + "@" + std::to_string(m.on) + m.face; DQ_LOG("corvette %d:%s paint %s", seed, s.c_str(), out.paint.c_str()); }
  return true;
}

}  // namespace dq
