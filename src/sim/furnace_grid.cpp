// sim/furnace_grid.cpp — see furnace_grid.h
#include "sim/furnace_grid.h"
#include "sim/worldsys.h"
#include "core/registry.h"
#include <algorithm>
#include <cmath>

namespace dq {

int furnaceGridSize(const std::string& kind) { return kind == "furnace" || kind == "smoker" || kind == "blast" ? 6 : 0; }
int furnaceGridCols(const std::string&) { return 3; }

vec3 furnaceGridSpot(const std::string& kind, int k) {
  const int col = k % 3, row = k / 3;
  if (kind == "smoker") {   // (its rack in the smoke chamber's opening, two rows deep)
    static const float X[3] = {5.3f, 8.f, 10.7f};
    return vec3(X[col], 9.1f, row ? 7.2f : 3.2f);
  }
  // the furnace's and the blast furnace's ingot moulds, on the plate in the chamber behind the front opening: each spot the
  // floor of a mould's hollow (tools/models/kiln.py MOULD_X, MOULD_Z)
  static const float X[3] = {4.6f, 8.f, 11.4f};
  return vec3(X[col], kind == "blast" ? 6.5f : 6.9f, row ? 9.f : 4.4f);
}

namespace {
json& cells(json& e, const std::string& kind) {
  const int n = furnaceGridSize(kind);
  if (!e.contains("grid") || !e["grid"].is_array()) e["grid"] = json::array();
  json& g = e["grid"];
  while ((int)g.size() < n) g.push_back(nullptr);
  return g;
}
const json* cellAt(const json& e, int k) {
  if (!e.contains("grid") || !e["grid"].is_array() || k < 0 || k >= (int)e["grid"].size()) return nullptr;
  const json& c = e["grid"][k];
  return c.is_object() && c.contains("i") ? &c : nullptr;
}
// a stack into slot 2 (the classic output), as far as it goes; what's left over
int intoOutput(json& items, const ItemStack& s) {
  ItemStack out = ItemStack::fromJson(items[2]);
  if (!out.empty() && !(out.id == s.id && out.canMerge(s))) return s.n;
  const int room = (out.empty() ? s.maxStack() : out.maxStack() - out.n), n = std::min(room, s.n);
  if (n <= 0) return s.n;
  if (out.empty()) { out = s; out.n = 0; }
  out.n += n; items[2] = out.toJson();
  return s.n - n;
}
}  // namespace

void furnaceGridEnsure(json& e, const std::string& kind) {
  if (!furnaceGridSize(kind)) return;
  if (!e.contains("items") || !e["items"].is_array()) e["items"] = json::array({nullptr, nullptr, nullptr});
  json& items = e["items"];
  while (items.size() < 3) items.push_back(nullptr);
  const bool had = e.contains("grid") && e["grid"].is_array();
  json& g = cells(e, kind);
  if (had || items.size() <= 3) return;
  // an older save's hands-on furnace: four spots to cook on (0, 3, 4, 5), four for what was done (2, 6, 7, 8). What
  // cooked there goes into the cells as laid by hand (its cooking kept), what was done goes on to slot 2, and whatever
  // won't fit waits in slot 0 to be dealt in, or stays in its old slot to be taken by hand (sim/hands.cpp)
  const json cooks = e.contains("cooks") && e["cooks"].is_array() ? e["cooks"] : json::array();
  int free = 0;
  for (int s : {3, 4, 5}) {
    if ((int)items.size() <= s) continue;
    ItemStack in = ItemStack::fromJson(items[s]);
    const double c = (int)cooks.size() > s - 2 && cooks[s - 2].is_number() ? cooks[s - 2].get<double>() : 0.0;
    while (!in.empty()) {
      while (free < (int)g.size() && !g[free].is_null()) free++;
      if (free >= (int)g.size()) break;
      ItemStack one = in; one.n = 1;
      g[free] = {{"i", one.toJson()}, {"c", c}, {"d", false}, {"a", false}};
      if (--in.n <= 0) in = ItemStack();
    }
    items[s] = in.empty() ? json() : in.toJson();
  }
  for (int s : {6, 7, 8}) {
    if ((int)items.size() <= s) continue;
    ItemStack out = ItemStack::fromJson(items[s]);
    if (out.empty()) continue;
    out.n = intoOutput(items, out);
    items[s] = out.n <= 0 ? json() : out.toJson();
  }
  e.erase("cooks");
  // (anything still in 3..8 stays there: hands.cpp takes it back by hand, the spill takes it if the block breaks)
  bool rest = false; for (size_t s = 3; s < items.size(); s++) rest = rest || !items[s].is_null();
  if (!rest) items.erase(items.begin() + 3, items.end());
}

ItemStack furnaceCellItem(const json& e, int k) { const json* c = cellAt(e, k); return c ? ItemStack::fromJson((*c)["i"]) : ItemStack(); }
bool furnaceCellDone(const json& e, int k) { const json* c = cellAt(e, k); return c && c->value("d", false); }
float furnaceCellHeat(const json& e, int k) {
  const json* c = cellAt(e, k);
  if (!c) return 0;
  return c->value("d", false) ? 1.f : std::clamp((float)(c->value("c", 0.0) / SMELT_TIME), 0.f, 1.f);
}

bool furnaceCellPut(json& e, const std::string& kind, int k, ItemStack& held, vec3 near) {
  if (held.empty() || smeltResult(held.id, kind).empty()) return false;
  json& g = cells(e, kind);
  if (k < 0) {   // the free cell nearest where you aim
    float best = 1e9f;
    for (int i = 0; i < (int)g.size(); i++) {
      if (!g[i].is_null()) continue;
      const float d = glm::distance(furnaceGridSpot(kind, i), near);
      if (d < best) { best = d; k = i; }
    }
  }
  if (k < 0 || k >= (int)g.size() || !g[k].is_null()) return false;
  ItemStack one = held; one.n = 1;
  g[k] = {{"i", one.toJson()}, {"c", 0.0}, {"d", false}, {"a", false}};
  if (--held.n <= 0) held = ItemStack();
  return true;
}

ItemStack furnaceCellTake(json& e, int k) {
  if (!cellAt(e, k)) return ItemStack();
  ItemStack s = ItemStack::fromJson(e["grid"][k]["i"]);
  e["grid"][k] = nullptr;
  return s;
}

bool furnaceGridTick(json& e, double dt, const std::string& kind) {
  furnaceGridEnsure(e, kind);
  json& items = e["items"];
  json& g = cells(e, kind);
  if (kind == "smoker" || kind == "blast") dt *= 2;
  bool changed = false;
  // slot 0 (a hopper, the screen) dealt into the free cells, one each
  {
    ItemStack in = ItemStack::fromJson(items[0]);
    const bool cooks = !in.empty() && !smeltResult(in.id, kind).empty();
    for (int k = 0; cooks && k < (int)g.size() && !in.empty(); k++) {
      if (!g[k].is_null()) continue;
      ItemStack one = in; one.n = 1;
      g[k] = {{"i", one.toJson()}, {"c", 0.0}, {"d", false}, {"a", true}};
      if (--in.n <= 0) in = ItemStack();
      changed = true;
    }
    if (changed) items[0] = in.empty() ? json() : in.toJson();
  }
  // what came in at slot 0 and is done goes on to slot 2 (a hand's own stays in its cell to be taken)
  auto passOn = [&](int k) {
    json& c = g[k];
    if (!c.is_object() || !c.value("d", false) || !c.value("a", false)) return;
    ItemStack s = ItemStack::fromJson(c["i"]);
    const int left = intoOutput(items, s);
    if (left == s.n) return;
    if (left <= 0) c = nullptr; else { s.n = left; c["i"] = s.toJson(); }
    changed = true;
  };
  for (int k = 0; k < (int)g.size(); k++) passOn(k);
  // what can cook
  std::string result[16]; int active = 0;
  for (int k = 0; k < (int)g.size() && k < 16; k++) {
    const json& c = g[k];
    if (!c.is_object() || c.value("d", false)) continue;
    result[k] = smeltResult(ItemStack::fromJson(c["i"]).id, kind);
    active += !result[k].empty();
  }
  double burn = e.value("burn", 0.0);
  ItemStack fuel = ItemStack::fromJson(items[1]);
  if (burn <= 0 && active > 0 && !fuel.empty() && fuelValue(fuel.id) > 0) {
    burn = fuelValue(fuel.id) * SMELT_TIME; e["burnMax"] = burn; e["burnId"] = fuel.id;   // (what burns: drawn in the fire, burning down)
    if (fuel.id == "lava_bucket") items[1] = ItemStack("bucket", 1).toJson();
    else { fuel.n--; items[1] = fuel.n <= 0 ? json() : fuel.toJson(); }
    changed = true;
  }
  double screenCook = 0;
  if (burn > 0) {
    burn = std::max(0.0, burn - dt * std::max(1, active));   // (the more cooking, the faster the fire goes: each piece takes its own share)
    for (int k = 0; k < (int)g.size() && k < 16; k++) {
      if (result[k].empty()) continue;
      json& c = g[k];
      const double was = c.value("c", 0.0), now = was + dt;
      // the heat shows (glowing, browning): a fifth at a time reaches players (render/hands_furnaces.cpp eases between)
      if (std::floor(now / SMELT_TIME * 5) != std::floor(was / SMELT_TIME * 5)) changed = true;
      if (now >= SMELT_TIME) {   // done: what it makes, where it lay
        ItemStack made(result[k], 1);
        c["i"] = made.toJson(); c["c"] = 0.0; c["d"] = true;
        passOn(k);
        changed = true;
      } else c["c"] = now;
      if (c.is_object() && c.value("a", false) && !c.value("d", false)) screenCook = std::max(screenCook, c.value("c", 0.0));
    }
    if (burn <= 0) changed = true;
  } else for (auto& c : g) if (c.is_object() && !c.value("d", false) && c.value("c", 0.0) > 0) c["c"] = std::max(0.0, c.value("c", 0.0) - dt * 2);   // (cooling off)
  e["burn"] = burn; e["cook"] = screenCook;   // (the screen's arrow: the furthest along of what came in at slot 0)
  return changed;
}

}  // namespace dq
