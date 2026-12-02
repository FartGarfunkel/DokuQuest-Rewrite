// sim/ship_paint.cpp — the ships' paint schemes and the workshop's painting (see ship_paint.h).
#include "sim/ship_paint.h"
#include "sim/ship_builder.h"
#include "sim/ship_workshop.h"
#include "sim/content.h"
#include "sim/level.h"
#include "sim/player.h"
#include "common/seeds.h"
#include <map>
#include <mutex>

namespace dq {

namespace {

struct Paints { std::map<std::string, ShipPaint> schemes; std::map<std::string, std::vector<std::string>> families; std::map<std::string, u32> dyes; };
u32 hex(const json& v) { return v.is_string() ? (u32)std::strtoul(v.get<std::string>().c_str(), nullptr, 16) & 0xFFFFFFu : 0u; }
const Paints& paints() {
  static Paints P; static std::once_flag once;
  std::call_once(once, [] {
    auto j = readJson(dataDir() / "space" / "ship_paint.json");
    if (!j) { DQ_WARN("space: data/space/ship_paint.json missing (tools/port/ship_paint.py)"); return; }
    const json schemes = (*j).value("schemes", json::object()), families = (*j).value("families", json::object()), dyes = (*j).value("dyes", json::object());
    for (auto& [k, v] : schemes.items()) {
      ShipPaint s; s.id = k; s.name = v.value("name", k); s.bare = v.value("bare", false);
      s.primary = hex(v.value("primary", json())); s.secondary = hex(v.value("secondary", json())); s.trim = hex(v.value("trim", json()));
      s.stripe = hex(v.value("stripe", json())); s.light = hex(v.value("light", json()));
      P.schemes[k] = s;
    }
    for (auto& [k, v] : families.items()) for (const json& id : v) if (id.is_string()) P.families[k].push_back(id.get<std::string>());
    for (auto& [k, v] : dyes.items()) P.dyes[k] = hex(v);
  });
  return P;
}
std::string hexOf(u32 c) { char b[8]; snprintf(b, sizeof b, "%06X", c & 0xFFFFFFu); return b; }

} // namespace

const ShipPaint* shipPaint(const std::string& id) { auto it = paints().schemes.find(id); return it == paints().schemes.end() ? nullptr : &it->second; }
std::vector<std::string> shipPaintsOf(const std::string& family) { auto it = paints().families.find(family); return it == paints().families.end() ? std::vector<std::string>() : it->second; }
std::string shipPaintPick(const std::string& family, u64 seed) {
  const auto v = shipPaintsOf(family);
  return v.empty() ? std::string() : v[(size_t)(seeds::mix64(seed ^ 0x9A1E7ull) % v.size())];
}
u32 shipDyeColour(const std::string& item) { auto it = paints().dyes.find(item); return it == paints().dyes.end() ? 0u : it->second; }

bool shipPaintAct(Level& lv, Player& p, const json& a, std::string* said) {
  auto say = [&](const std::string& t) { if (said) *said = t; };
  if (shipDockedStation(lv).empty()) { say("Your ship isn't docked at a station's workshop"); return false; }
  ShipAssembly A;
  if (!shipAssemblyOf(lv, A)) { say("no ship"); return false; }
  if (a.value("next", false)) {   // the paint rack: the next scheme in turn
    const auto v = shipPaintsOf("player");
    if (v.empty()) { say("The paint rack is empty"); return false; }
    size_t at = 0; for (size_t i = 0; i < v.size(); i++) if (v[i] == (A.paint.empty() ? std::string("bare") : A.paint)) at = i;
    A.paint = v[(at + 1) % v.size()];
    if (A.paint == "bare") A.paint.clear();
    const ShipPaint* s = shipPaint(A.paint.empty() ? "bare" : A.paint);
    say("The ship's paint: " + (s ? s->name : std::string("Gunmetal")));
  } else {   // a dye on one part
    const bool spine = a.value("spine", false);
    const int index = a.value("index", -1);
    auto& L = spine ? A.spine : A.mounts;
    if (index < 0 || index >= (int)L.size()) { say("That part of the ship has changed: choose it again"); return false; }
    const u32 c = shipDyeColour(a.value("dye", std::string()));
    if (!c) { say("That isn't a dye"); return false; }
    PlacedModule& m = L[(size_t)index];
    const std::string want = hexOf(c);
    if (!m.params.is_object()) m.params = json::object();
    if (m.params.value("paint", std::string()) == want) {   // (the same dye again: back to the ship's scheme)
      m.params.erase("paint"); if (m.own.is_object()) m.own.erase("paint");
      say("The " + m.def->name + " back in the ship's paint");
    } else {
      m.params["paint"] = want; if (!m.own.is_object()) m.own = json::object(); m.own["paint"] = want;
      say("Painted the " + m.def->name);
    }
  }
  lv.info.data["ship"]["assembly"] = shipAssemblyToJson(A);
  return true;
}

bool shipPaintNextOrSend(Level& lv, Player& p, std::string* said) {
  const json a = {{"op", "paint"}, {"next", true}};
  if (lv.isRemote()) { contentAction(lv, p, "shipBuild", a); return true; }
  return shipPaintAct(lv, p, a, said);
}
bool shipPaintPartOrSend(Level& lv, Player& p, bool spine, int index, const std::string& dye, std::string* said) {
  const json a = {{"op", "paint"}, {"spine", spine}, {"index", index}, {"dye", dye}};
  if (lv.isRemote()) { contentAction(lv, p, "shipBuild", a); return true; }
  return shipPaintAct(lv, p, a, said);
}

} // namespace dq
