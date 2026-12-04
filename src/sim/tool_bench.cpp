// sim/tool_bench.cpp — see tool_bench.h
#include "sim/tool_bench.h"
#include "core/tech_modules.h"
#include "core/tool_parts.h"
#include "core/registry.h"
#include "sim/content.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include "sim/level.h"
#include "sim/player.h"
#include "sim/suit.h"
#include "gen/ship_realm.h"
#include "world/world.h"

namespace dq {

namespace {
void say(Level& lv, const Player& p, const std::string& t, const std::string& kind = "") { if (lv.fx) lv.fx->message(p.id, t, kind); }
void sfx(Level& lv, const char* s, ivec3 at, float pitch) { if (lv.fx) lv.fx->sound(s, vec3(at) + vec3(0.5f, 0.9f, 0.5f), 10, 0.6f, pitch); }
void sparks(Level& lv, ivec3 at) { if (lv.fx) lv.fx->particles("crit", vec3(at) + vec3(0.5f, 1.f, 0.5f), 10); }

void setBench(World& w, ivec3 at, const ItemStack& s) {
  json* e = w.blockEntity(at.x, at.y, at.z, true);
  if (!e) return;
  if (s.empty()) e->erase("bench"); else (*e)["bench"] = s.toJson();
  w.blockEntityChanged(at.x, at.y, at.z);
}
int suitSockets(const ItemStack& piece) {
  const ItemDef* d = piece.empty() ? nullptr : reg().item(piece.id);
  return d && d->props.contains("suit") && d->props["suit"].is_object() ? d->props["suit"].value("sockets", 0) : 0;
}
json& shipRec(Level& lv) { json& d = lv.info.data["ship"]; if (!d.is_object()) d = json::object(); return d; }
std::string slotsLine(const ItemStack& tool) {
  const MultitoolSpec m = multitoolSpec(tool);
  std::string s = multitoolName(tool) + " \xC2\xB7 " + std::to_string(m.mods.size()) + "/" + std::to_string(multitoolSlots(m.cls)) + " upgrades";
  return s;
}
}

ItemStack benchItem(World& w, ivec3 at) {
  const json* e = w.blockEntity(at.x, at.y, at.z);
  if (!e || !e->is_object() || !e->contains("bench")) return ItemStack();
  return ItemStack::fromJson((*e)["bench"]);
}

std::vector<BenchLine> benchCard(World& w, ivec3 at, const ItemStack& held) {
  std::vector<BenchLine> v;
  const ItemStack on = benchItem(w, at);
  if (!isMultitool(on)) return v;
  const MultitoolSpec m = multitoolSpec(on);
  v.push_back({multitoolName(on), 0});
  v.push_back({"Upgrades " + std::to_string(m.mods.size()) + " of " + std::to_string(multitoolSlots(m.cls)), 1});
  for (const std::string& id : m.mods) { const TechRoll r = rollTechModule(id); if (!r.ok()) continue; v.push_back({techModuleName(r), 10 + r.cls}); v.push_back({"  " + techModuleLine(r), 1}); }
  const std::string mod = techModuleOf(held);
  if (mod.empty()) return v;
  const TechRoll r = rollTechModule(mod);
  if (!r.ok() || r.target != "tool") return v;
  v.push_back({"Fitting " + techModuleName(r) + ":", 10 + r.cls});
  const std::string why = fitModuleProblem(on, r.id);
  if (!why.empty()) { v.push_back({why, 3}); return v; }
  ItemStack after = on; fitModule(after, r.id);
  const MultitoolStats A = multitoolStats(m), B = multitoolStats(multitoolSpec(after));
  auto field = [](const MultitoolStats& S, const std::string& k) {
    return k == "mine" ? S.speed : k == "heat" ? S.heatTime : k == "drain" ? S.drain : k == "cool" ? S.coolTime : k == "scan" ? S.scan : k == "dmg" ? S.boltDmg
         : k == "rate" ? S.boltRate : k == "clip" ? S.clip : k == "shape" ? S.shape : k == "charge" ? S.chargeMax : 0.f;
  };
  auto num = [](float x) { char b[24]; snprintf(b, sizeof b, std::fabs(x - std::round(x)) < 0.05f ? "%.0f" : "%.1f", x); return std::string(b); };
  for (auto& [k, val] : r.stats) {
    const TechStatDef* d = techStat(k);
    const float a = field(A, k), b = field(B, k);
    const bool better = d && d->better == "low" ? b < a : b > a;
    v.push_back({(d ? d->name : k) + "  " + num(a) + "  ->  " + num(b), better ? 2 : 3});
    (void)val;
  }
  return v;
}

std::vector<std::string> shipTechIds(Level& lv) {
  std::vector<std::string> v;
  const json& d = lv.info.data;
  if (!d.is_object() || !d.contains("ship") || !d["ship"].is_object() || !d["ship"].contains("tech") || !d["ship"]["tech"].is_array()) return v;
  for (const json& x : d["ship"]["tech"]) if (x.is_string()) v.push_back(x.get<std::string>());
  return v;
}

float shipTechStat(Level& lv, const std::string& stat, float def) {
  const auto T = techSums(shipTechIds(lv), "ship");
  auto it = T.find(stat);
  return it == T.end() ? def : it->second;
}

bool toolBenchUse(UseCtx& u) {
  if (!u.hasHit()) return false;
  World& w = u.world();
  if (!reg().block(w.getBlock(u.hit.x, u.hit.y, u.hit.z)).has("toolBench")) return false;
  Level& lv = u.lv; Player& p = u.p;
  if (lv.isRemote()) return true;
  const ivec3 at = u.hit;
  ItemStack& h = p.held();
  ItemStack on = benchItem(w, at);
  const std::string mod = techModuleOf(h);
  const TechRoll r = mod.empty() ? TechRoll{} : rollTechModule(mod);
  // a multitool laid on the bench
  if (isMultitool(h)) {
    if (!on.empty()) { say(lv, p, "There's a multitool on the bench already: take it up first (use it with an empty hand)"); return true; }
    setBench(w, at, h); h.clear();
    on = benchItem(w, at);
    say(lv, p, "Laid on the bench: " + slotsLine(on) + ". Use an upgrade on it to fit it; an empty hand takes it up again.");
    sfx(lv, "item_lay", at, 1.f);
    return true;
  }
  // an upgrade in hand
  if (r.ok()) {
    if (r.target == "tool") {
      if (on.empty()) { say(lv, p, "Lay a multitool on the bench first, then fit the upgrade to it"); return true; }
      const std::string why = fitModuleProblem(on, r.id);
      if (!why.empty()) { say(lv, p, why, "warn"); return true; }
      fitModule(on, r.id); setBench(w, at, on);
      if (!p.creative()) h.clear();
      say(lv, p, "Fitted: " + techModuleName(r) + " (" + techModuleLine(r) + "). " + slotsLine(on), "good");
    } else if (r.target == "suit") {
      if (p.suit.size() < 2 || p.suit[1].empty()) { say(lv, p, "Wear a space suit to fit a suit upgrade to it"); return true; }
      ItemStack& suit = p.suit[1];
      std::vector<std::string> mods = suitModsOf(suit);
      const int sockets = suitSockets(suit);
      if (std::find(mods.begin(), mods.end(), r.id) != mods.end()) { say(lv, p, "That very upgrade is in your suit already"); return true; }
      if ((int)mods.size() >= sockets) { say(lv, p, "Your suit has no free socket (" + std::to_string(sockets) + ")", "warn"); return true; }
      mods.push_back(r.id);
      if (!suit.tag.is_object()) suit.tag = json::object();
      suit.tag["mods"] = mods;
      if (!p.creative()) h.clear();
      say(lv, p, "Fitted to your suit: " + techModuleName(r) + " (" + techModuleLine(r) + "). " + std::to_string(mods.size()) + "/" + std::to_string(sockets) + " sockets", "good");
    } else {
      if (p.realm != REALM_SHIP) { say(lv, p, "Ship upgrades are fitted at a bench aboard your ship"); return true; }
      std::vector<std::string> ids = shipTechIds(lv);
      if (std::find(ids.begin(), ids.end(), r.id) != ids.end()) { say(lv, p, "That very upgrade is in the ship already"); return true; }
      if ((int)ids.size() >= shipTechSlots()) { say(lv, p, "The ship has no free upgrade slot (" + std::to_string(shipTechSlots()) + ")", "warn"); return true; }
      ids.push_back(r.id);
      shipRec(lv)["tech"] = ids;
      if (!p.creative()) h.clear();
      say(lv, p, "Fitted to the ship: " + techModuleName(r) + " (" + techModuleLine(r) + "). " + std::to_string(ids.size()) + "/" + std::to_string(shipTechSlots()) + " slots", "good");
    }
    sfx(lv, "anvil_use", at, 1.8f); sparks(lv, at);
    return true;
  }
  // an empty hand
  if (h.empty()) {
    if (!on.empty() && p.sneaking) {   // the last upgrade out of the tool on the bench
      const MultitoolSpec m = multitoolSpec(on);
      if (m.mods.empty()) { say(lv, p, "Nothing is fitted to it"); return true; }
      const std::string id = takeModule(on, (int)m.mods.size() - 1);
      setBench(w, at, on);
      p.give(techModuleStack(id));
      say(lv, p, "Taken out: " + techModuleName(rollTechModule(id)) + ". " + slotsLine(on));
      sfx(lv, "module_remove", at, 1.f);
      return true;
    }
    if (!on.empty()) {
      p.give(on); setBench(w, at, ItemStack());
      say(lv, p, "You take up the " + multitoolName(on));
      sfx(lv, "item_take", at, 1.f);
      return true;
    }
    if (p.sneaking) {   // the last upgrade out of the ship (aboard) or the suit
      if (p.realm == REALM_SHIP) {
        std::vector<std::string> ids = shipTechIds(lv);
        if (!ids.empty()) {
          const std::string id = ids.back(); ids.pop_back(); shipRec(lv)["tech"] = ids;
          p.give(techModuleStack(id));
          say(lv, p, "Taken out of the ship: " + techModuleName(rollTechModule(id)));
          sfx(lv, "module_remove", at, 1.f);
          return true;
        }
      }
      if (p.suit.size() > 1 && !p.suit[1].empty()) {
        std::vector<std::string> mods = suitModsOf(p.suit[1]);
        for (int i = (int)mods.size() - 1; i >= 0; i--) if (mods[(size_t)i].find('#') != std::string::npos) {
          const std::string id = mods[(size_t)i];
          mods.erase(mods.begin() + i); p.suit[1].tag["mods"] = mods;
          p.give(techModuleStack(id));
          say(lv, p, "Taken out of your suit: " + techModuleName(rollTechModule(id)));
          sfx(lv, "module_remove", at, 1.f);
          return true;
        }
      }
      say(lv, p, "No upgrades to take out");
      return true;
    }
    say(lv, p, "The upgrade bench: lay a multitool on it, or bring a suit or ship upgrade");
    return true;
  }
  return false;   // (anything else: the block's own use, or placing against it)
}

void toolBenchBreak(Level& lv, World& w, int x, int y, int z, int realm) {
  const ItemStack on = benchItem(w, ivec3(x, y, z));
  if (on.empty()) return;
  dropItem(lv, realm, on, vec3(x + 0.5f, y + 1.f, z + 0.5f));
  setBench(w, ivec3(x, y, z), ItemStack());
}

} // namespace dq
