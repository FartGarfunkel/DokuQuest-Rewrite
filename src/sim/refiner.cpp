// sim/refiner.cpp — see refiner.h
#include "sim/refiner.h"
#include "sim/content.h"
#include "sim/inventory.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/station_traffic.h"
#include "sim/tool_bench.h"
#include "core/registry.h"
#include "world/world.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>

namespace dq {

namespace {
void say(Level& lv, const Player& p, const std::string& t, const std::string& kind = "") { if (lv.fx) lv.fx->message(p.id, t, kind); }
void sfx(Level& lv, const char* s, ivec3 at, float pitch) { if (lv.fx) lv.fx->sound(s, vec3(at) + vec3(0.5f, 0.8f, 0.5f), 10, 0.6f, pitch); }
std::string nameOf(const std::string& k) { const ItemDef* d = reg().item(k); return d ? d->name : k; }
std::string secs(float s) { char b[24]; snprintf(b, sizeof b, s < 10 ? "%.1f s" : "%.0f s", s); return b; }

// the book: data/space/refining.json's recipes, then the recipe book's one-input "refining" lines (raw fuels into cells)
std::vector<RefineRecipe> loadRecipes() {
  std::vector<RefineRecipe> v;
  std::set<std::string> single;   // (the one-input things refining.json already has: its line wins)
  if (auto j = readJson(dataDir() / "space" / "refining.json"); j && j->contains("recipes") && (*j)["recipes"].is_array()) {
    for (const json& r : (*j)["recipes"]) {
      RefineRecipe R;
      for (const json& i : r.value("in", json::array()))
        if (i.is_array() && i.size() >= 2 && i[0].is_string()) R.in.push_back({i[0].get<std::string>(), std::max(1, i[1].get<int>())});
      const json o = r.value("out", json::array());
      if (o.is_array() && o.size() >= 2 && o[0].is_string()) { R.out = o[0].get<std::string>(); R.n = std::max(1, o[1].get<int>()); }
      R.secs = std::max(1.f, r.value("secs", 10.f)); R.shape = r.value("shape", std::string());
      if (R.in.empty() || R.in.size() > 3 || R.out.empty() || !reg().item(R.out)) continue;
      bool ok = true; for (auto& [k, n] : R.in) if (!reg().item(k)) ok = false;
      if (!ok) continue;
      if (R.in.size() == 1) single.insert(R.in[0].first);
      v.push_back(std::move(R));
    }
  }
  if (auto rj = readJson(dataDir() / "recipes.json"); rj && rj->contains("refining") && (*rj)["refining"].is_object()) {
    for (auto& [k, o] : (*rj)["refining"].items()) {
      if (single.count(k) || !o.is_array() || o.size() < 2 || !o[0].is_string() || !reg().item(k) || !reg().item(o[0].get<std::string>())) continue;
      RefineRecipe R; R.in = {{k, 1}}; R.out = o[0].get<std::string>(); R.n = std::max(1, o[1].get<int>()); R.secs = 8; R.shape = "fuel";
      v.push_back(std::move(R));
    }
  }
  return v;
}

json& rec(json& e) { json& r = e["refine"]; if (!r.is_object()) r = json::object(); return r; }
std::vector<ItemStack> hoppersOf(const json& r, int n) {
  std::vector<ItemStack> v((size_t)std::max(0, n));
  const json in = r.value("in", json::array());
  for (int i = 0; i < n && i < (int)in.size(); i++) v[(size_t)i] = ItemStack::fromJson(in[(size_t)i]);
  return v;
}
void setHoppers(json& r, const std::vector<ItemStack>& v) { json a = json::array(); for (const ItemStack& s : v) a.push_back(s.toJson()); r["in"] = a; }
int capOf(const std::string& k) { const ItemDef* d = reg().item(k); return d ? std::max(1, d->maxStack) : 64; }

// can recipe ri run a batch on these hoppers and tray
bool canRun(int ri, const std::vector<ItemStack>& in, const ItemStack& out) {
  if (ri < 0) return false;
  const RefineRecipe& R = refineRecipes()[(size_t)ri];
  for (auto& [k, n] : R.in) {
    bool have = false;
    for (const ItemStack& s : in) if (!s.empty() && s.id == k && s.n >= n) have = true;
    if (!have) return false;
  }
  return out.empty() || (out.id == R.out && out.tag.is_null() && out.n + R.n <= capOf(R.out));
}

// an older refinery's furnace record taken over: its input into the first hopper, its output onto the tray; its fuel back
// (to `p`, or dropped there)
void takeOver(Level& lv, World& w, ivec3 at, json& e, Player* p) {
  if (!e.contains("items") || !e["items"].is_array()) return;
  const json items = e["items"];
  ItemStack in = items.size() > 0 ? ItemStack::fromJson(items[0]) : ItemStack(), fuel = items.size() > 1 ? ItemStack::fromJson(items[1]) : ItemStack(),
            out = items.size() > 2 ? ItemStack::fromJson(items[2]) : ItemStack();
  json& r = rec(e);
  std::vector<ItemStack> h = hoppersOf(r, std::max(1, refinerHoppers(w, at)));
  if (!in.empty()) { if (h[0].empty()) h[0] = in; else if (p) p->give(in); else dropItem(lv, w.realm, in, vec3(at) + vec3(0.5f, 1.1f, 0.5f)); }
  setHoppers(r, h);
  if (!out.empty()) r["out"] = out.toJson();
  if (!fuel.empty()) { if (p) p->give(fuel); else dropItem(lv, w.realm, fuel, vec3(at) + vec3(0.5f, 1.1f, 0.5f)); }
  for (const char* k : {"items", "burn", "burnMax", "burnId", "cook", "grid"}) e.erase(k);
  e["type"] = "refiner";
}

// the record there, made if asked, settled to now
json* recordAt(Level& lv, World& w, ivec3 at, bool make, Player* p = nullptr) {
  json* e = w.blockEntity(at.x, at.y, at.z, make);
  if (!e || !e->is_object()) return nullptr;
  if (e->contains("items") && !lv.isRemote()) takeOver(lv, w, at, *e, p);
  if (make && !e->contains("type")) (*e)["type"] = "refiner";
  return e;
}
}  // namespace

const std::vector<RefineRecipe>& refineRecipes() { static const std::vector<RefineRecipe> V = loadRecipes(); return V; }

int refinerHoppers(World& w, ivec3 at) {
  const BlockDef& b = reg().block(w.getBlock(at.x, at.y, at.z));
  return b.has("refiner") && b.props["refiner"].is_number_integer() ? std::clamp(b.props["refiner"].get<int>(), 1, 3) : 0;
}

bool refinerTakes(const std::string& item, int hoppers) {
  for (const RefineRecipe& R : refineRecipes()) {
    if ((int)R.in.size() > hoppers) continue;
    for (auto& [k, n] : R.in) if (k == item) return true;
  }
  return false;
}

int refinerMatch(const std::vector<ItemStack>& in) {
  std::multiset<std::string> have;
  for (const ItemStack& s : in) if (!s.empty()) have.insert(s.id);
  if (have.empty()) return -1;
  const auto& V = refineRecipes();
  for (size_t i = 0; i < V.size(); i++) {
    if (V[i].in.size() != have.size()) continue;
    std::multiset<std::string> want; for (auto& [k, n] : V[i].in) want.insert(k);
    if (want != have) continue;
    bool enough = true;
    for (auto& [k, n] : V[i].in) for (const ItemStack& s : in) if (!s.empty() && s.id == k && s.n < n) enough = false;
    if (enough) return (int)i;
  }
  return -1;
}

int refinerSettle(json& r, int hoppers, double now) {
  std::vector<ItemStack> in = hoppersOf(r, hoppers);
  ItemStack out = ItemStack::fromJson(r.value("out", json()));
  int done = 0;
  for (int guard = 0; guard < 100000; guard++) {
    const int ri = refinerMatch(in);
    if (!canRun(ri, in, out)) { r.erase("at"); r.erase("r"); break; }
    const RefineRecipe& R = refineRecipes()[(size_t)ri];
    if (!r.contains("at") || !r["at"].is_number() || r.value("r", -1) != ri) { r["at"] = now; r["r"] = ri; break; }   // (begun now)
    const double at = r["at"].get<double>();
    if (now < at + R.secs) break;   // (still at it)
    for (auto& [k, n] : R.in) for (ItemStack& s : in) if (!s.empty() && s.id == k) { s.n -= n; if (s.n <= 0) s.clear(); break; }
    if (out.empty()) out = ItemStack(R.out, R.n); else out.n += R.n;
    r["at"] = at + R.secs;
    done++;
  }
  setHoppers(r, in);
  if (out.empty()) r.erase("out"); else r["out"] = out.toJson();
  return done;
}

RefinerView refinerView(Level& lv, World& w, ivec3 at) {
  RefinerView v;
  const int H = refinerHoppers(w, at);
  if (!H) return v;
  const json* e = w.blockEntity(at.x, at.y, at.z);
  json r = e && e->is_object() && e->contains("refine") ? (*e)["refine"] : json::object();
  if (e && e->is_object() && e->contains("items") && (*e)["items"].is_array()) {   // (an older refinery not yet taken over: shown as it would be)
    const json& it = (*e)["items"];
    json a = json::array(); a.push_back(it.size() > 0 ? it[0] : json()); r["in"] = a;
    if (it.size() > 2 && !it[2].is_null()) r["out"] = it[2];
  }
  const double now = stationClock(lv.info);
  refinerSettle(r, H, now);
  v.in = hoppersOf(r, H); v.out = ItemStack::fromJson(r.value("out", json()));
  v.recipe = r.value("r", -1);
  if (v.recipe >= 0 && v.recipe < (int)refineRecipes().size() && r.contains("at") && r["at"].is_number()) {
    v.running = true;
    v.progress = (float)std::clamp((now - r["at"].get<double>()) / refineRecipes()[(size_t)v.recipe].secs, 0.0, 1.0);
  }
  return v;
}

bool refinerUse(UseCtx& u) {
  if (!u.hasHit()) return false;
  World& w = u.world();
  const int H = refinerHoppers(w, u.hit);
  if (!H) return false;
  Level& lv = u.lv; Player& p = u.p;
  if (lv.isRemote()) return true;
  const ivec3 at = u.hit;
  json* e = recordAt(lv, w, at, true, &p);
  if (!e) return true;
  json& r = rec(*e);
  const double now = stationClock(lv.info);
  refinerSettle(r, H, now);
  std::vector<ItemStack> in = hoppersOf(r, H);
  ItemStack out = ItemStack::fromJson(r.value("out", json()));
  ItemStack& h = p.held();
  const char* what = H == 1 ? "field refiner" : "refinery";
  if (!h.empty()) {
    if (!refinerTakes(h.id, H)) { say(lv, p, std::string("The ") + what + " has no recipe for " + nameOf(h.id) + (H == 1 ? " (the refinery's three hoppers do more)" : ""), "warn"); return true; }
    int slot = -1;
    for (int i = 0; i < H; i++) if (!in[(size_t)i].empty() && in[(size_t)i].id == h.id && in[(size_t)i].tag.is_null() && h.tag.is_null()) slot = i;
    for (int i = 0; slot < 0 && i < H; i++) if (in[(size_t)i].empty()) slot = i;
    if (slot < 0) { say(lv, p, std::string("Its hoppers are full: take something back first (use it with an empty hand)")); return true; }
    ItemStack& s = in[(size_t)slot];
    const int room = capOf(h.id) - (s.empty() ? 0 : s.n);
    const int n = std::min(p.sneaking ? 1 : h.n, room);
    if (n <= 0) { say(lv, p, "That hopper is full"); return true; }
    if (s.empty()) { s = h; s.n = n; } else s.n += n;
    if (!p.creative()) { h.n -= n; if (h.n <= 0) h.clear(); }
    sfx(lv, "item_lay", at, 1.f);
  } else if (p.sneaking) {
    int back = 0;
    for (ItemStack& s : in) if (!s.empty()) { back += s.n; p.give(s); s.clear(); }
    if (!back) { say(lv, p, std::string("The ") + what + "'s hoppers are empty"); return true; }
    say(lv, p, "You take back what was in its hoppers");
    sfx(lv, "item_take", at, 0.9f);
  } else if (!out.empty()) {
    const std::string nm = nameOf(out.id); const int n = out.n;
    p.give(out); out.clear();
    say(lv, p, "You take " + std::to_string(n) + " " + nm + " off the tray", "good");
    sfx(lv, "item_take", at, 1.f);
  } else {
    int last = -1; for (int i = 0; i < H; i++) if (!in[(size_t)i].empty()) last = i;
    if (last < 0) { say(lv, p, H == 1 ? "Put a material into the field refiner's hopper (use it with the material in hand)" : "Put materials into the refinery's three hoppers (use it with them in hand): what they hold together picks what it makes"); return true; }
    p.give(in[(size_t)last]); in[(size_t)last].clear();
    sfx(lv, "item_take", at, 0.9f);
  }
  setHoppers(r, in);
  if (out.empty()) r.erase("out"); else r["out"] = out.toJson();
  r.erase("at"); r.erase("r");   // (what's in it changed: whatever it makes now starts afresh)
  refinerSettle(r, H, now);
  w.blockEntityChanged(at.x, at.y, at.z);
  const int ri = r.value("r", -1);
  if (ri >= 0) {
    const RefineRecipe& R = refineRecipes()[(size_t)ri];
    std::string line = "Refining: ";
    for (size_t i = 0; i < R.in.size(); i++) line += (i ? " + " : "") + std::to_string(R.in[i].second) + " " + nameOf(R.in[i].first);
    say(lv, p, line + " -> " + std::to_string(R.n) + " " + nameOf(R.out) + ", " + secs(R.secs) + " a batch");
  } else if (!h.empty() || std::any_of(in.begin(), in.end(), [](const ItemStack& s) { return !s.empty(); })) {
    bool any = std::any_of(in.begin(), in.end(), [](const ItemStack& s) { return !s.empty(); });
    if (any && !out.empty() && refinerMatch(in) >= 0) say(lv, p, "The tray is full of something else: take it off to go on", "warn");
    else if (any) say(lv, p, "Nothing to make from that mix yet (or not enough of it)");
  }
  return true;
}

void refinerBreak(Level& lv, World& w, int x, int y, int z) {
  const ivec3 at(x, y, z);
  const int H = refinerHoppers(w, at);
  if (!H) return;
  json* e = w.blockEntity(x, y, z);
  if (!e || !e->is_object() || !e->contains("refine")) return;
  json& r = (*e)["refine"];
  refinerSettle(r, H, stationClock(lv.info));
  const vec3 c = vec3(at) + vec3(0.5f, 0.6f, 0.5f);
  for (ItemStack& s : hoppersOf(r, H)) if (!s.empty()) dropItem(lv, w.realm, s, c);
  const ItemStack out = ItemStack::fromJson(r.value("out", json()));
  if (!out.empty()) dropItem(lv, w.realm, out, c);
  e->erase("refine");
}

std::vector<BenchLine> refinerCard(Level& lv, World& w, ivec3 at, const ItemStack& held) {
  std::vector<BenchLine> v;
  const int H = refinerHoppers(w, at);
  if (!H) return v;
  const RefinerView R = refinerView(lv, w, at);
  v.push_back({H == 1 ? "Field Refiner" : "Refinery", 0});
  bool any = false;
  for (const ItemStack& s : R.in) if (!s.empty()) { v.push_back({std::to_string(s.n) + "  " + nameOf(s.id), 1}); any = true; }
  if (!any) v.push_back({H == 1 ? "Its hopper is empty" : "Its three hoppers are empty", 1});
  if (R.recipe >= 0 && R.recipe < (int)refineRecipes().size()) {
    const RefineRecipe& rr = refineRecipes()[(size_t)R.recipe];
    v.push_back({"-> " + std::to_string(rr.n) + " " + nameOf(rr.out) + " every " + secs(rr.secs), 2});
    v.push_back({std::to_string((int)std::lround(R.progress * 100)) + "% through this batch", 1});
  } else if (any) v.push_back({"Nothing to make from this mix", 3});
  if (!R.out.empty()) v.push_back({"Tray: " + std::to_string(R.out.n) + " " + nameOf(R.out.id) + " (an empty hand takes it)", 2});
  if (!held.empty() && !refinerTakes(held.id, H)) v.push_back({"No recipe here for " + nameOf(held.id), 3});
  else if (!held.empty()) {   // what it could make with the held thing in
    std::vector<ItemStack> in = R.in;
    int slot = -1;
    for (int i = 0; i < H; i++) if (!in[(size_t)i].empty() && in[(size_t)i].id == held.id) slot = i;
    for (int i = 0; slot < 0 && i < H; i++) if (in[(size_t)i].empty()) slot = i;
    if (slot >= 0) {
      ItemStack& s = in[(size_t)slot];
      if (s.empty()) s = held; else s.n += held.n;
      const int ri = refinerMatch(in);
      if (ri >= 0) v.push_back({"With it in: " + nameOf(refineRecipes()[(size_t)ri].out), 2});
    }
  }
  return v;
}

} // namespace dq
