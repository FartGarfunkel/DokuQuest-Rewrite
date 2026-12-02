// sim/starships.cpp — a starship family's ship from its part tree (see starships.h).
#include "sim/starships.h"
#include "common/part_tree.h"
#include "sim/ship_paint.h"
#include <set>
#include <tuple>

namespace dq {

std::vector<std::string> starshipFamilies() {
  std::vector<std::string> out;
  for (const std::string& k : partTreeKeys("starship")) out.push_back(k.substr(k.find('/') + 1));
  return out;
}

json starshipPick(const std::string& family, u64 seed) {
  const PartTree* t = partTree("starship/" + family);
  return t ? pickParts(*t, seed).ids() : json();
}

bool starshipAssembly(const std::string& family, u64 seed, ShipAssembly& out) {
  const PartTree* t = partTree("starship/" + family);
  if (!t) return false;
  const PartPick pick = pickParts(*t, seed);
  out = ShipAssembly{}; out.design = "starship_" + family;
  out.paint = shipPaintPick(family, seed);   // (its family's colours, by its seed: sim/ship_paint.h)
  auto cutOf = [](const ShipModuleDef* d, const json& p) { const int i = d ? shipCutIndex(*d, p.value("cut", std::string())) : -1; return std::max(0, i); };
  // the spine: the cockpit, the body's rooms, the engine room
  std::vector<std::pair<std::string, int>> spine;
  if (const PartChoice* c = pick.bySlot("cockpit"); c && c->variant) {
    const std::string k = c->variant->params.value("module", std::string());
    spine.push_back({k, cutOf(shipModule(k), c->variant->params)});
  }
  if (spine.empty()) return false;
  if (const PartChoice* b = pick.bySlot("body"); b && b->variant)
    for (const json& r : b->variant->params.value("rooms", json::array())) if (r.is_string()) spine.push_back({r.get<std::string>(), (int)(seed % 4)});
  if (spine.size() < 2) spine.push_back({"hab_1x1", 0});   // (a cockpit needs a room behind it before the engines)
  spine.push_back({"engine_room", (int)((seed >> 8) % 3)});
  int len = 0;
  for (const auto& [k, v] : spine) { const ShipModuleDef* d = shipModule(k); if (!d) return false; len += d->length; }
  int z = -len / 2;
  for (const auto& [k, v] : spine) {
    PlacedModule m; if (!shipPlace(k, v, m, z)) return false;
    z += m.def->length; out.spine.push_back(m);
  }
  if (!shipAssemblyProblem(out).empty()) return false;
  const int rooms = (int)out.spine.size() - 2, engine = (int)out.spine.size() - 1;
  // the outside parts, each where its variant says; one of a kind on a face, a part a face won't take left off
  std::set<std::tuple<int, std::string, std::string>> taken;
  auto fit = [&](const std::string& key, int cut, int on, const std::string& face) {
    const ShipModuleDef* d = shipModule(key);
    if (!d || on < 0 || on >= (int)out.spine.size() || !taken.insert({on, face, d->kind}).second) return;
    PlacedModule m; if (!shipPlace(key, cut, m, 0, on, face)) return;
    out.mounts.push_back(m);
    if (!shipAssemblyProblem(out).empty()) { out.mounts.pop_back(); taken.erase({on, face, d->kind}); }
  };
  std::map<std::string, int> copies;   // (a counted slot's copies go to the rooms in turn)
  for (const PartChoice& c : pick.parts) {
    if (!c.variant || c.slot == "cockpit" || c.slot == "body") continue;
    const json& p = c.variant->params;
    const std::string key = p.value("module", std::string()), on = p.value("on", std::string("engine")), face = p.value("face", std::string("top"));
    if (key.empty()) continue;
    const int cut = cutOf(shipModule(key), p);
    int host = engine;
    if (on == "cockpit") host = 0;
    else if (on == "first") host = 1;
    else if (on == "last") host = rooms;
    else if (on == "rooms") host = 1 + copies[c.slot]++ % std::max(1, rooms);
    if (face == "sides") { fit(key, cut, host, "port"); fit(key, cut, host, "starboard"); }
    else fit(key, cut, host, face);
  }
  return true;
}

} // namespace dq
