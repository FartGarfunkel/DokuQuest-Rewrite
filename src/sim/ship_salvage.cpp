// sim/ship_salvage.cpp — see ship_salvage.h.
#include "sim/ship_salvage.h"
#include "sim/ship_builder.h"
#include "sim/ship_hold.h"
#include "sim/ship_modules.h"
#include "sim/gameplay.h"
#include "sim/level.h"
#include "common/fs.h"
#include "common/seeds.h"
#include "common/noise.h"
#include "core/registry.h"
#include "gen/space_bodies.h"
#include "gen/far_life.h"
#include "world/world.h"
#include <algorithm>
#include <map>

#include "core/tech_modules.h"

namespace dq {

namespace {
const json& data() {
  static const json D = [] { auto j = readJson(dataDir() / "space" / "salvage.json"); return j ? *j : json::object(); }();
  return D;
}
// (a part of the data by reference: value() would hand back a copy, gone at the end of the line)
const json& sub(const json& j, const std::string& k) { static const json none; return j.is_object() && j.contains(k) ? j[k] : none; }
// (a derelict's stores and the pirates' wrecks: their tables in data/space/space_places.json, tools/port/space_places.py)
const json& extra() {
  static const json D = [] { auto j = readJson(dataDir() / "space" / "space_places.json"); return j && j->contains("tables") ? (*j)["tables"] : json::object(); }();
  return D;
}
// (the far worlds' sites add their crates' own: data/space/far_life.json "tables", gen/far_sites.h)
const json& tableOf(const std::string& k) {
  const json& t = sub(sub(data(), "tables"), k);
  if (t.is_object()) return t;
  const json& e = sub(extra(), k);
  return e.is_object() ? e : sub(sub(farLifeTable(), "tables"), k);
}
// the market's goods by kind (data/space/market.json): the made ones first
std::vector<std::string> goodsOf(const std::string& cat) {
  static std::map<std::string, std::vector<std::string>> cache;
  auto it = cache.find(cat);
  if (it != cache.end()) return it->second;
  std::vector<std::string> made, raw;
  if (auto j = readJson(dataDir() / "space" / "market.json"); j && j->contains("goods") && (*j)["goods"].is_array())
    for (const json& g : (*j)["goods"]) {
      if (!g.is_object() || (cat != "any" && g.value("cat", std::string()) != cat) || !reg().item(g.value("item", std::string()))) continue;
      (g.value("raw", false) ? raw : made).push_back(g.value("item", std::string()));
    }
  return cache[cat] = made.empty() ? raw : made;
}
double unitOf(u64 s, u64 k) { return seeds::unit(seeds::child(s, k, Purpose::Loot)); }
int between(u64 s, u64 k, int lo, int hi) { return hi <= lo ? lo : lo + std::min(hi - lo, (int)(unitOf(s, k) * (hi - lo + 1))); }

void give(const json& L, u64 s, bool cockpits, SalvageLoot& out) {
  const std::string what = L.value("give", std::string("none"));
  const int n = between(s, 1, L.value("min", 1), L.value("max", L.value("min", 1)));
  if (what == "item") {
    const std::string k = L.value("item", std::string());
    if (reg().item(k)) out.items.push_back(ItemStack(k, n));
  } else if (what == "goods") {
    const auto G = goodsOf(L.value("cat", std::string("any")));
    if (!G.empty()) out.items.push_back(ItemStack(G[(size_t)(unitOf(s, 2) * G.size()) % G.size()], n));
  } else if (what == "holdSlot") {
    out.holdSlots += n;
  } else if (what == "tech") {   // a rolled tech module (core/tech_modules.h) for a target, of a class (the found ship's, or the line's)
    const int cls = techClassOf(L.value("class", std::string(1, out.cls ? out.cls : 'C'))[0]);
    std::vector<const TechTemplate*> T;
    for (const TechTemplate* t : techTemplates(L.value("target", std::string("ship")))) if (t->cls == cls) T.push_back(t);
    for (int i = 0; i < n && !T.empty(); i++) {
      const u64 ts = seeds::child(s, 200 + (u64)i, Purpose::Upgrade);
      const ItemStack m = techModuleStack(techModuleId(T[(size_t)(unitOf(ts, 0) * T.size()) % T.size()]->key, (u32)(ts >> 16)));
      if (!m.empty()) out.items.push_back(m);
    }
  } else if (what == "parts") {
    std::vector<std::pair<std::string, double>> kinds;   // (the kinds with modules of ours, by the reference's counts)
    double sum = 0;
    if (L.contains("kinds") && L["kinds"].is_object())
      for (auto& [k, w] : L["kinds"].items()) {
        if (!w.is_number() || salvageModulesOfKind(k, cockpits && L.value("cockpits", true)).empty()) continue;
        kinds.push_back({k, w.get<double>()}); sum += w.get<double>();
      }
    for (int i = 0; i < n && sum > 0; i++) {
      const u64 ps = seeds::child(s, 100 + (u64)i, Purpose::ShipParts);
      double r = unitOf(ps, 0) * sum;
      std::string kind = kinds.back().first;
      for (auto& [k, w] : kinds) { if (r < w) { kind = k; break; } r -= w; }
      const auto M = salvageModulesOfKind(kind, cockpits && L.value("cockpits", true));
      const std::string& m = M[(size_t)(unitOf(ps, 1) * M.size()) % M.size()];
      ItemStack part = shipPartSalvaged(m, ps);
      if (!part.empty()) out.items.push_back(part);
    }
  }
}
}  // namespace

std::string salvageGoodOf(const std::string& cat, u64 seed) {
  const auto G = goodsOf(cat);
  return G.empty() ? std::string() : G[(size_t)(unitOf(seed, 2) * G.size()) % G.size()];
}

u64 wreckSeed(i32 worldSeed, int realm, ivec3 at) {
  const u64 r = seeds::child(seeds::root(worldSeed), (u64)(u32)realm, Purpose::Loot);
  return seeds::child(r, ((u64)hash32(at.x, at.y, at.z, 0x5A1) << 32 | (u64)(u32)at.y), Purpose::Loot);
}

std::vector<std::string> salvageModulesOfKind(const std::string& kind, bool cockpits) {
  std::vector<std::string> out;
  if (kind == "cockpit" && !cockpits) return out;
  for (const std::string& k : shipModuleKeys()) if (const ShipModuleDef* d = shipModule(k); d && d->kind == kind) out.push_back(k);
  return out;
}

std::vector<std::string> salvageTables() {
  std::vector<std::string> v;
  const json& T = sub(data(), "tables");
  if (T.is_object()) for (auto& [k, t] : T.items()) v.push_back(k);
  if (extra().is_object()) for (auto& [k, t] : extra().items()) if (!T.is_object() || !T.contains(k)) v.push_back(k);
  const json& F = sub(farLifeTable(), "tables");
  if (F.is_object()) for (auto& [k, t] : F.items()) v.push_back(k);
  return v;
}

SalvageLoot salvageRoll(const std::string& table, u64 seed, bool cockpits) {
  SalvageLoot out;
  const json& T = tableOf(table);
  if (!T.is_object() || !T.contains("lines") || !T["lines"].is_array()) return out;
  const json& L = T["lines"];
  if (T.value("mode", std::string("all")) == "one") {   // one pick, weighted by the chances
    double sum = 0; for (const json& l : L) sum += l.value("chance", 0.0);
    double r = unitOf(seed, 0) * sum;
    for (size_t i = 0; i < L.size(); i++) {
      const double c = L[i].value("chance", 0.0);
      if (r < c || i + 1 == L.size()) { give(L[i], seeds::child(seed, 10 + i, Purpose::Loot), cockpits, out); out.lines.push_back(table + "#" + std::to_string(i)); break; }
      r -= c;
    }
  } else {   // every line on its own
    for (size_t i = 0; i < L.size(); i++)
      if (unitOf(seed, 10 + i) * 100.0 < L[i].value("chance", 0.0)) { give(L[i], seeds::child(seed, 1000 + i, Purpose::Loot), cockpits, out); out.lines.push_back(table + "#" + std::to_string(i)); }
  }
  // a second table rolled beside it (items_space.py's goods: their own pick, so the reference's stays as it is)
  if (const json& a = sub(T, "also"); a.is_string() && a.get<std::string>() != table) {
    SalvageLoot l = salvageRoll(a.get<std::string>(), seeds::child(seed, 4242, Purpose::Loot), cockpits);
    out.items.insert(out.items.end(), l.items.begin(), l.items.end()); out.holdSlots += l.holdSlots; out.lines.insert(out.lines.end(), l.lines.begin(), l.lines.end());
  }
  return out;
}

char salvageClass(u64 seed, const std::string& wealth) {
  const json& O = sub(data(), "classOdds");
  const json w = sub(O, wealth).is_array() ? sub(O, wealth) : sub(O, "average").is_array() ? sub(O, "average") : json::array({49, 35, 15, 1});
  static const char C[4] = {'C', 'B', 'A', 'S'};
  double sum = 0; for (size_t i = 0; i < 4 && i < w.size(); i++) sum += w[i].get<double>();
  double r = seeds::unit(seed) * sum;
  for (size_t i = 0; i < 4 && i < w.size(); i++) { const double c = w[i].get<double>(); if (r < c) return C[i]; r -= c; }
  return 'C';
}

std::string salvageWealth(int realm) {
  const json& W = sub(data(), "wealth");
  const BodyCard* b = bodyOfRealm(realm);
  const StarSystem* st = b ? systemOfWorld(b->key) : nullptr;
  if (!st && realm >= REALM_FAR_STATION0 && realm < REALM_FAR_STATION0 + 6)
    for (const StarSystem& S : starSystems()) if (S.index == realm - REALM_FAR_STATION0) st = &S;
  const std::string k = st ? "ring" + std::to_string(st->ring) : std::string("home");
  return sub(W, k).is_string() ? sub(W, k).get<std::string>() : std::string(st ? "average" : "poor");
}

SalvageLoot wreckLoot(i32 worldSeed, int realm, ivec3 at, const std::string& kind) {
  SalvageLoot out;
  const json& w = sub(sub(data(), "wrecks"), kind);
  if (!w.is_object()) return out;
  const u64 s = wreckSeed(worldSeed, realm, at);
  const bool cockpits = w.value("cockpits", true);
  u64 k = 0;
  for (const json& t : w.value("tables", json::array())) {
    SalvageLoot l = salvageRoll(t.get<std::string>(), seeds::child(s, k++, Purpose::Loot), cockpits);
    out.items.insert(out.items.end(), l.items.begin(), l.items.end()); out.holdSlots += l.holdSlots; out.lines.insert(out.lines.end(), l.lines.begin(), l.lines.end());
  }
  if (w.value("classed", false)) {   // a found ship: its class by its system's wealth, then its class's own table
    out.cls = salvageClass(seeds::child(s, 777, Purpose::Loot), salvageWealth(realm));
    std::string t = "ship_class_"; t += (char)std::tolower(out.cls);
    SalvageLoot l = salvageRoll(t, seeds::child(s, 778, Purpose::Loot), cockpits);
    out.items.insert(out.items.end(), l.items.begin(), l.items.end()); out.holdSlots += l.holdSlots; out.lines.insert(out.lines.end(), l.lines.begin(), l.lines.end());
  }
  return out;
}

void registerShipSalvage() {
  hooks().drops.push_back([](Level& lv, World& w, int x, int y, int z, BlockId id, u8, const ToolInfo*, bool washed, std::vector<ItemStack>& out) {
    if (washed) return;
    const BlockDef& b = reg().block(id);
    if (!b.has("salvage") || !b.props["salvage"].is_string()) return;
    SalvageLoot L = wreckLoot(lv.info.seed, w.realm, ivec3(x, y, z), b.str("salvage"));
    for (ItemStack& s : L.items) out.push_back(std::move(s));
    if (L.holdSlots > 0 && !lv.isRemote()) {   // storage slot tokens: the ship's hold grows (sim/ship_hold.h)
      const int got = shipHoldAddSlots(lv, L.holdSlots);
      if (lv.fx) lv.fx->message(0, got > 0 ? "Salvaged a storage section: the ship's hold gains " + std::to_string(got) + (got == 1 ? " slot" : " slots")
                                           : std::string("Salvaged a storage section, but the ship's hold is as big as its class allows"), "rare");
    }
  });
}

} // namespace dq
