// sim/fabricator.cpp — see fabricator.h
#include "sim/fabricator.h"
#include "sim/trail.h"
#include "sim/crafting.h"
#include "sim/content.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/ship.h"
#include "sim/station_traffic.h"
#include "sim/blockfx.h"
#include "gen/ship_realm.h"
#include "core/registry.h"
#include "world/world.h"
#include <cmath>
#include <cctype>

namespace dq {

// real seconds the world has run (the stations' clock, kept by the host and sent to guests): the day's own clock runs at a
// sixth of that in the day and stops with the day-night cycle off, which left a print never done
double fabClock(Level& lv) { return stationClock(lv.info); }

bool fabPowered(Level& lv, const Player& p) { return p.realm != REALM_SHIP || (shipPowered(lv) && shipRepairsDone(lv) >= 1); }

std::vector<int> fabRecipes(Level& lv) {
  const RecipeGate keep = recipeGate();
  recipeGate().fabricator = true; recipeGate().shipLevel = shipRepairsDone(lv);
  recipeGate().trailPlans = 0; for (const std::string& d : trailPlansKnown(lv)) recipeGate().trailPlans |= trailPlanBit(d);   // (sim/trail.h)
  std::vector<int> out;
  const auto& R = reg().recipes;
  for (size_t i = 0; i < R.size(); i++) if (R[i].props.is_object() && R[i].props.value("fabricator", false) && recipeOpen(R[i]) && reg().item(R[i].out)) out.push_back((int)i);
  recipeGate() = keep;
  return out;
}

float fabSeconds(const Recipe& r) {
  int n = 0; for (auto& [k, c] : recipeIngredients(r)) n += c;
  return std::clamp(3.5f + n * 0.4f, 4.f, 12.f);
}

std::string fabCategory(const Recipe& r) {
  const ItemDef* d = reg().item(r.out);
  if (!d) return "other";
  const std::string& k = d->key;
  if (d->has("theme") && d->props["theme"].is_string()) { std::string t = d->props["theme"].get<std::string>(); for (char& c : t) c = (char)std::tolower((unsigned char)c); return "furniture:" + t; }
  static const char* COMP[] = {"metal_plating", "carbon_weave", "seal_strip", "micro_chip", "wiring_loom", "bonding_gel", "flux_core", "logic_lattice",
                               "copper_wire", "circuit_board", "logic_core", "copper_coil", "prism_alloy"};
  for (const char* c : COMP) if (k == c) return "components";
  if (d->has("hazardPack") || d->has("airCanister") || d->has("mtBattery") || d->has("suitModule") || k == "pack_canister" || k == "multitool_battery") return "packs";
  if (d->has("shipPart") || d->has("shipModule") || d->has("starDrive") || d->has("coilBooster") || d->has("keelKit") || d->has("shipBeacon") || k.rfind("sk_", 0) == 0) return "ship";
  if (d->has("tool") || d->has("techModule") || d->has("oreScanner") || d->has("hullWelder") || d->has("shipWrench") || d->has("ventTap") || d->has("surveyScanner")
      || d->has("terrainShaper") || k.find("multitool") != std::string::npos || k == "tool_bench" || k == "field_refiner" || k == "refinery" || k == "fabricator" || k == "suit_bench") return "machines";
  if (const BlockDef* b = d->block.empty() ? nullptr : &reg().block(reg().blockId(d->block)); b && (b->has("refiner") || b->has("fabricator") || b->has("toolBench"))) return "machines";
  return "other";
}
const std::vector<std::string>& fabCategoryOrder() {
  static const std::vector<std::string> O = {"", "ship", "components", "packs", "machines", "furniture:station", "furniture:outpost", "furniture:alien", "furniture:derelict", "other"};
  return O;
}
std::string fabCategoryName(const std::string& cat) {
  if (cat.empty()) return "ALL";
  if (cat.rfind("furniture:", 0) == 0) { std::string t = cat.substr(10); for (char& c : t) c = (char)std::toupper((unsigned char)c); return "FURNITURE: " + t; }
  std::string t = cat; for (char& c : t) c = (char)std::toupper((unsigned char)c);
  return t == "PACKS" ? "PACKS AND CELLS" : t == "MACHINES" ? "MACHINES AND TOOLS" : t;
}

FabState fabState(Level& lv, World& w, ivec3 at) {
  FabState s;
  const json* e = w.blockEntity(at.x, at.y, at.z);
  if (!e || !e->is_object() || !e->contains("fab") || !(*e)["fab"].is_object()) return s;
  const json& f = (*e)["fab"];
  s.out = f.value("out", std::string()); s.n = f.value("n", 1);
  const double dur = std::max(0.5, f.value("dur", 6.0)), t = fabClock(lv) - f.value("at", 0.0);
  s.progress = (float)std::clamp(t / dur, 0.0, 1.0);
  s.left = std::max(0.0, dur - t);
  s.ready = s.progress >= 1.f; s.printing = !s.ready;
  return s;
}

bool fabStart(Level& lv, Player& p, ivec3 at, int ri) {
  World& w = lv.world(p.realm);
  if (!reg().block(w.getBlock(at.x, at.y, at.z)).has("fabricator")) return false;
  if (!fabPowered(lv, p)) { lv.fx->message(p.id, "The fabricator is dark: it needs full power (mend the power couplings)"); return false; }
  const FabState s = fabState(lv, w, at);
  if (s.printing) { lv.fx->message(p.id, "It's printing already"); return false; }
  if (s.ready) { lv.fx->message(p.id, "Take the part off its bed first"); return false; }
  const auto open = fabRecipes(lv);
  if (std::find(open.begin(), open.end(), ri) == open.end()) return false;
  const Recipe& r = reg().recipes[(size_t)ri];
  Bags bags{&p.inv, nullptr};
  if (!p.creative()) {
    if (!canCraft(bags, r)) { lv.fx->message(p.id, "You haven't what it takes"); return false; }
    for (auto& [k, c] : recipeIngredients(r)) bags.removeTag(k, c);
  }
  json* e = w.blockEntity(at.x, at.y, at.z, true);
  (*e)["fab"] = json{{"r", ri}, {"out", r.out}, {"n", r.n}, {"at", fabClock(lv)}, {"dur", fabSeconds(r)}};
  w.blockEntityChanged(at.x, at.y, at.z);
  lv.fx->sound("fab_start", vec3(at) + vec3(0.5f), 10, 0.6f, 1.f);
  return true;
}

bool fabTake(Level& lv, Player& p, ivec3 at) {
  World& w = lv.world(p.realm);
  const FabState s = fabState(lv, w, at);
  if (!s.ready || s.out.empty()) return false;
  p.give(ItemStack(s.out, std::max(1, s.n)));
  json* e = w.blockEntity(at.x, at.y, at.z);
  if (e && e->is_object()) { e->erase("fab"); w.blockEntityChanged(at.x, at.y, at.z); }
  lv.fx->sound("item_take", vec3(at) + vec3(0.5f, 0.6f, 0.5f), 10, 0.6f, 1.f);
  const ItemDef* d = reg().item(s.out);
  lv.fx->message(p.id, "You take the " + (d ? d->name : s.out) + " off the fabricator's bed");
  return true;
}

void fabStartOrSend(Level& lv, Player& p, ivec3 at, int recipe) {
  if (lv.isRemote()) contentAction(lv, p, "fab", json{{"op", "start"}, {"x", at.x}, {"y", at.y}, {"z", at.z}, {"r", recipe}});
  else fabStart(lv, p, at, recipe);
}
void fabTakeOrSend(Level& lv, Player& p, ivec3 at) {
  if (lv.isRemote()) contentAction(lv, p, "fab", json{{"op", "take"}, {"x", at.x}, {"y", at.y}, {"z", at.z}});
  else fabTake(lv, p, at);
}

} // namespace dq
