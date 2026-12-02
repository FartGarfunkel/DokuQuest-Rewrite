// sim/ship_modules.cpp — see ship_modules.h.
#include "sim/ship_modules.h"
#include "sim/ship.h"
#include "common/seeds.h"
#include <algorithm>
#include <mutex>

namespace dq {
namespace {

struct Registry {
  std::map<std::string, ShipModuleKind> kinds;
  std::map<std::string, ShipModuleDef> modules;
  json assemblies = json::object();
};

const Registry& reg() {
  static Registry R;
  static std::once_flag once;
  std::call_once(once, [] {
    auto j = readJson(dataDir() / "space" / "ship_modules.json");
    if (!j) { DQ_WARN("space: data/space/ship_modules.json missing (tools/port/ship_modules.py)"); return; }
    const json kinds = (*j).value("kinds", json::object()), modules = (*j).value("modules", json::object());   // (kept: their items are iterated)
    for (auto& [k, v] : kinds.items()) {
      ShipModuleKind K; K.key = k; K.name = v.value("name", k); K.spine = v.value("spine", false);
      if (v.contains("mount")) for (auto& f : v["mount"]) K.mount.push_back(f.get<std::string>());
      if (v.contains("branch")) for (auto& f : v["branch"]) K.branch.push_back(f.get<std::string>());
      R.kinds[k] = K;
    }
    for (auto& [k, v] : modules.items()) {
      ShipModuleDef D; D.key = k; D.kind = v.value("kind", std::string()); D.name = v.value("name", k); D.build = v.value("build", k);
      auto ki = R.kinds.find(D.kind); D.spine = ki != R.kinds.end() && ki->second.spine;
      D.branch = v.value("branch", false);
      D.length = v.value("length", 0); D.halfWidth = v.value("halfWidth", 4); D.roof = v.value("roof", 3);
      const json snaps = v.value("snaps", json::object()), stats = v.value("stats", json::object());
      for (auto& [f, ks] : snaps.items()) for (auto& x : ks) D.snaps[f].push_back(x.get<std::string>());
      D.params = v.value("params", json::object());
      if (v.contains("interior")) D.interior = v["interior"];
      if (v.contains("variants")) for (auto& x : v["variants"]) D.variants.push_back(x);
      if (D.variants.empty()) D.variants.push_back(json::object());
      {   // its cuts as a tree: one slot, "cut"
        json t = {{"slots", json::array({{{"slot", "cut"}, {"variants", json::array()}}})}};
        for (size_t i = 0; i < D.variants.size(); i++) {
          const std::string id = D.variants[i].value("id", "v" + std::to_string(i));
          D.cutIds.push_back(id);
          json p = D.variants[i]; if (p.is_object()) p.erase("id");
          json v = {{"id", id}, {"params", p}};
          if (D.variants[i].contains("weight")) v["weight"] = D.variants[i]["weight"];
          t["slots"][0]["variants"].push_back(v);
        }
        std::string why;
        if (!partTreeFromJson("ship/" + k, t, D.cuts, &why)) DQ_WARN("ship modules: %s's cuts: %s", k.c_str(), why.c_str());
      }
      for (auto& [s, x] : stats.items()) D.stats[s] = x.get<float>();
      R.modules[k] = D;
    }
    R.assemblies = (*j).value("assemblies", json::object());
  });
  return R;
}

json merged(const json& base, const json& over) {
  json o = base.is_object() ? base : json::object();
  if (over.is_object()) for (auto& [k, v] : over.items()) o[k] = v;
  return o;
}

} // namespace

const ShipModuleKind* shipModuleKind(const std::string& key) { auto& R = reg(); auto it = R.kinds.find(key); return it == R.kinds.end() ? nullptr : &it->second; }
const ShipModuleDef* shipModule(const std::string& key) { auto& R = reg(); auto it = R.modules.find(key); return it == R.modules.end() ? nullptr : &it->second; }
std::vector<std::string> shipModuleKeys() { std::vector<std::string> v; for (auto& [k, d] : reg().modules) v.push_back(k); return v; }
std::vector<std::string> shipAssemblyKeys() { std::vector<std::string> v; for (auto& [k, a] : reg().assemblies.items()) v.push_back(k); return v; }

int shipCutIndex(const ShipModuleDef& d, const std::string& id) {
  for (size_t i = 0; i < d.cutIds.size(); i++) if (d.cutIds[i] == id) return (int)i;
  return -1;
}

int shipModuleCut(const ShipModuleDef& d, i32 worldSeed, const json& fixed) {
  if (fixed.is_object() && fixed.contains("cut") && fixed["cut"].is_string()) {
    const int i = shipCutIndex(d, fixed["cut"].get<std::string>());
    if (i >= 0) return i;
  }
  if (worldSeed == 0 || d.variants.size() < 2) return 0;
  const PartPick p = pickParts(d.cuts, seeds::child(seeds::root(worldSeed), d.key, Purpose::ShipParts));
  const PartChoice* c = p.find("cut");
  return c ? std::max(0, shipCutIndex(d, c->id)) : 0;
}

json shipAssemblyCuts(const ShipAssembly& a) {
  json o = json::object();
  for (const auto* v : {&a.spine, &a.mounts}) for (const PlacedModule& m : *v) if (m.def) o[m.def->key] = m.cut;
  return o;
}

int shipModuleVariant(const ShipModuleDef& d, i32 seed) {
  if (seed == 0 || d.variants.size() < 2) return 0;
  u32 h = (u32)seed * 2654435761u;
  for (char c : d.key) h = (h ^ (u8)c) * 16777619u;
  h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
  return (int)(h % (u32)d.variants.size());
}

bool shipAssembly(const std::string& design, i32 seed, ShipAssembly& out, const json& cuts) {
  const Registry& R = reg();
  if (!R.assemblies.contains(design)) return false;
  const json& A = R.assemblies[design];
  out = ShipAssembly{}; out.design = design;
  auto place = [&](const json& e, PlacedModule& p) {
    p.def = shipModule(e.value("module", std::string()));
    if (!p.def) return false;
    p.z = e.value("z", 0); p.on = e.value("on", -1); p.face = e.value("face", std::string());
    json fixed;   // (an entry's own cut, else the ship record's for this module)
    if (e.contains("cut")) fixed = {{"cut", e["cut"]}};
    else if (cuts.is_object() && cuts.contains(p.def->key)) fixed = {{"cut", cuts[p.def->key]}};
    p.variant = e.contains("variant") ? e.value("variant", 0) : shipModuleCut(*p.def, seed, fixed);
    p.variant = std::clamp(p.variant, 0, (int)p.def->variants.size() - 1);
    p.cut = p.def->cutIds[(size_t)p.variant];
    if (e.contains("params") && e["params"].is_object()) p.own = e["params"];
    p.params = merged(merged(p.def->params, p.def->variants[(size_t)std::clamp(p.variant, 0, (int)p.def->variants.size() - 1)]), e.value("params", json::object()));
    return true;
  };
  for (auto& e : A.value("spine", json::array())) { PlacedModule p; if (place(e, p)) out.spine.push_back(p); else DQ_WARN("ship modules: no module %s", e.value("module", std::string()).c_str()); }
  for (auto& e : A.value("mounts", json::array())) { PlacedModule p; if (place(e, p)) out.mounts.push_back(p); else DQ_WARN("ship modules: no module %s", e.value("module", std::string()).c_str()); }
  return true;
}

bool shipPlace(const std::string& key, int variant, PlacedModule& out, int z, int on, const std::string& face) {
  out = PlacedModule{};
  out.def = shipModule(key);
  if (!out.def) return false;
  out.z = z; out.on = on; out.face = face;
  out.variant = std::clamp(variant, 0, (int)out.def->variants.size() - 1);
  out.cut = out.def->cutIds[(size_t)out.variant];
  out.params = merged(out.def->params, out.def->variants[(size_t)out.variant]);
  return true;
}

json shipCutsFor(const std::string& design, i32 seed, bool legacy) {
  ShipAssembly a;
  if (!shipAssembly(design, seed, a)) return json::object();
  if (!legacy) return shipAssemblyCuts(a);
  json o = json::object();   // (the pick before cuts were part trees)
  for (const auto* v : {&a.spine, &a.mounts}) for (const PlacedModule& m : *v)
    if (m.def) o[m.def->key] = m.def->cutIds[(size_t)std::clamp(shipModuleVariant(*m.def, seed), 0, (int)m.def->cutIds.size() - 1)];
  return o;
}

std::string shipAssemblyProblem(const ShipAssembly& a) {
  auto takes = [](const ShipModuleDef& d, const std::string& face, const std::string& kind) {
    auto it = d.snaps.find(face);
    return it != d.snaps.end() && std::find(it->second.begin(), it->second.end(), kind) != it->second.end();
  };
  if (a.spine.empty()) return "no spine";
  for (size_t i = 0; i < a.spine.size(); i++) {
    const PlacedModule& m = a.spine[i];
    if (!m.def->spine) return m.def->key + " isn't a spine module";
    if (i + 1 < a.spine.size()) {
      const PlacedModule& n = a.spine[i + 1];
      if (m.z + m.def->length != n.z) return m.def->key + " (z " + std::to_string(m.z) + ", " + std::to_string(m.def->length) + " long) doesn't meet " + n.def->key + " at z " + std::to_string(n.z);
      if (!takes(*m.def, "aft", n.def->kind)) return m.def->key + "'s aft face doesn't take a " + n.def->kind;
      if (!takes(*n.def, "fore", m.def->kind)) return n.def->key + "'s fore face doesn't take a " + m.def->kind;
    }
  }
  for (const PlacedModule& m : a.mounts) {
    if (m.on < 0 || m.on >= (int)a.spine.size()) return m.def->key + " is on no spine module";
    const ShipModuleKind* K = shipModuleKind(m.def->kind);
    if (m.def->spine) {   // (a branch room: beside or over its host, alone on that face)
      if (!m.def->branch || !K || std::find(K->branch.begin(), K->branch.end(), m.face) == K->branch.end()) return m.def->key + " can't branch onto a " + m.face + " face";
      if (m.def->length > a.spine[(size_t)m.on].def->length) return m.def->key + " is longer than the " + a.spine[(size_t)m.on].def->key + " it branches off (it would reach over its neighbours)";
      for (const PlacedModule& o : a.mounts) if (&o != &m && o.on == m.on && o.face == m.face && (o.def->spine || o.def->kind == "wing" || o.def->kind == "booster" || o.def->kind == "thrusters" || o.def->kind == "fin_thruster" || o.def->kind == "airlock"))
        return a.spine[(size_t)m.on].def->key + "'s " + m.face + " face has a room and " + o.def->key + " on it";
    } else
    if (!K || std::find(K->mount.begin(), K->mount.end(), m.face) == K->mount.end()) return m.def->key + " can't sit on a " + m.face + " face";
    if (!takes(*a.spine[(size_t)m.on].def, m.face, m.def->kind)) return a.spine[(size_t)m.on].def->key + "'s " + m.face + " face doesn't take a " + m.def->kind;
  }
  return "";
}

bool shipBranchOf(const ShipAssembly& a, const PlacedModule& m, ShipBranch& out) {
  if (!m.def || !m.def->spine || m.on < 0 || m.on >= (int)a.spine.size()) return false;
  const PlacedModule& h = a.spine[(size_t)m.on];
  out = ShipBranch{};
  out.z = h.z + (h.def->length - m.def->length) / 2;   // (centred along its host)
  const int mid = out.z + m.def->length / 2;
  // (its deck its host's ceiling row; the holo-tube a cell aft of the middle, clear of a pad or a fitting in the middle)
  if (m.face == "top") { out.side = 2; out.dy = h.def->roof + 1; out.pz0 = mid + 1; out.pz1 = mid + 2; }
  else if (m.face == "port" || m.face == "starboard") {
    out.side = m.face == "port" ? -1 : 1;
    out.dx = out.side * (h.def->halfWidth + m.def->halfWidth + 1);   // (wall to wall: the two rooms' walls side by side)
    out.pz0 = mid - 1; out.pz1 = mid + 1;
  } else return false;
  return true;
}

std::map<std::string, float> shipAssemblyStats(const ShipAssembly& a) {
  std::map<std::string, float> s;
  for (auto* L : {&a.spine, &a.mounts}) for (const PlacedModule& m : *L) for (auto& [k, v] : m.def->stats) s[k] += v;
  return s;
}

namespace {
float statOf(const std::map<std::string, float>& s, const char* k) { auto it = s.find(k); return it == s.end() ? 0.f : it->second; }
// the scout's sums: the measure (its tank SHIP_FUEL_MAX cells, its cruise as the charts give it)
const std::map<std::string, float>& scoutStats() {
  static const std::map<std::string, float> S = [] { ShipAssembly A; return shipAssembly("scout", 0, A) ? shipAssemblyStats(A) : std::map<std::string, float>(); }();
  return S;
}
}
int shipTankCells(const ShipAssembly& a) {
  const float base = statOf(scoutStats(), "fuel"), f = statOf(shipAssemblyStats(a), "fuel");
  if (base <= 0) return SHIP_FUEL_MAX;
  return std::clamp((int)std::lround(SHIP_FUEL_MAX * f / base), SHIP_FUEL_RESERVE, SHIP_FUEL_MAX * 3);
}
namespace {
float againstScout(const ShipAssembly& a, const char* k, float lo, float hi) {
  const float base = statOf(scoutStats(), k), v = statOf(shipAssemblyStats(a), k);
  return base > 0 ? std::clamp(v / base, lo, hi) : 1.f;
}
}
float shipScanScale(const ShipAssembly& a) { return againstScout(a, "scan", 0.25f, 6.f); }
float shipShieldPoints(const ShipAssembly& a) { return statOf(shipAssemblyStats(a), "shield"); }
float shipAgilityScale(const ShipAssembly& a) { return againstScout(a, "agility", 0.25f, 4.f); }
float shipJumpScale(const ShipAssembly& a) { return againstScout(a, "jump", 0.f, 8.f); }
float shipCruiseScale(const ShipAssembly& a) {
  const float base = statOf(scoutStats(), "speed"), v = statOf(shipAssemblyStats(a), "speed");
  if (base <= 0) return 1.f;
  return std::clamp(base / std::max(0.05f, v), 0.4f, 3.f);   // (a ship with no drive at all still crawls along: three times as long)
}

} // namespace dq
