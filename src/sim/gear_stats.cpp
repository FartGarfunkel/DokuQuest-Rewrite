// sim/gear_stats.cpp — see gear_stats.h
#include "sim/gear_stats.h"
#include "sim/jetpack.h"
#include "sim/multitool.h"
#include "sim/gear_level.h"
#include "sim/gear_model.h"
#include "sim/balance.h"
#include "sim/player.h"
#include "sim/inventory.h"
#include "sim/enchanting.h"
#include "sim/spell_items.h"
#include "sim/suit.h"
#include "sim/clothing.h"
#include "sim/combat.h"
#include "sim/tech.h"
#include "sim/weapon_quality.h"
#include "core/tool_parts.h"
#include "core/registry.h"
#include <algorithm>
#include <cmath>

namespace dq {
using namespace gearbal;

// ---- the attributes ----------------------------------------------------------------------------------------------------
// gems and rolled bonuses on the gear worn and held (sim/spell_items.h), the fitted tech's (sim/tech.h), and bonuses
// granted from outside (mods, commands, the balance test): stats "attrBonus" {attr: [flat, pct]}
static float bonusAttr(const Player& p, const std::string& attr, bool pct) {
  float s = 0;
  if (auto it = p.stats.find("attrBonus"); it != p.stats.end() && it->is_object())
    if (auto a = it->find(attr); a != it->end() && a->is_array() && a->size() == 2 && (*a)[pct ? 1 : 0].is_number()) s += (*a)[pct ? 1 : 0].get<float>();
  return s;
}
float gearAttr(const Player& p, const std::string& attr) { return gemAttr(p, attr, false) + techAttr(p, attr, false) + bonusAttr(p, attr, false); }
float gearAttrPct(const Player& p, const std::string& attr) { return gemAttr(p, attr, true) + techAttr(p, attr, true) + bonusAttr(p, attr, true); }
std::vector<std::string> gearGrants(const Player& p, const std::string& prefix) {
  std::vector<std::string> out;
  if (auto it = p.stats.find("attrBonus"); it != p.stats.end() && it->is_object())
    for (auto& [k, v] : it->items())
      if (k.size() > prefix.size() && k.compare(0, prefix.size(), prefix) == 0) {
        const std::string g = k.substr(prefix.size());
        if (std::find(out.begin(), out.end(), g) == out.end()) out.push_back(g);
      }
  return out;
}

// ---- helpers for the panel -----------------------------------------------------------------------------------------------
static std::string nameOf(const ItemStack& s) { return s.empty() ? std::string() : isPartTool(s) ? stackName(s) : itemName(s); }
// each piece worn or held that carries gems or rolled bonuses for `attr`: its own line
static void gemSources(const Player& p, const std::string& attr, bool pct, std::vector<StatSource>& out, float scale = 1, const char* unit = "") {
  auto add = [&](const ItemStack& it) {
    if (it.empty()) return;
    float v = 0;
    for (const std::string& g : gearGems(it)) if (const GemDef* d = gemOf(g); d && d->pct == pct && attr == d->attr) v += d->v;
    if (it.tag.is_object() && it.tag.contains("roll") && it.tag["roll"].is_array())
      for (const json& b : it.tag["roll"]) if (b.is_object() && b.value("a", std::string()) == attr && (b.value("p", 0) != 0) == pct) v += b.value("v", 0.f);
    if (std::fabs(v) > 1e-5f) out.push_back({nameOf(it) + (pct ? "'s gems" : " gems"), v * scale, 'g', unit});
  };
  for (const ItemStack& a : p.armor) add(a);
  if (!p.inv.empty() && p.selected >= 0 && p.selected < (int)p.inv.size()) add(p.inv[(size_t)p.selected]);
  if (!p.offhand.empty()) add(p.offhand[0]);
  if (const float t = techAttr(p, attr, pct); std::fabs(t) > 1e-5f) out.push_back({"Tech", t * scale, 't', unit});
  if (const float b = bonusAttr(p, attr, pct); std::fabs(b) > 1e-5f) out.push_back({"Blessings", b * scale, 'g', unit});
}

// ---- health -------------------------------------------------------------------------------------------------------------
StatLine statHealth(const Player& p) {
  StatLine L; L.key = "health"; L.name = "Health"; L.unit = "hearts";
  L.src.push_back({"Your own", BASE_HEALTH / 2, 'b', "hearts"});
  if (const int hc = std::min(10, p.heartCrystals)) L.src.push_back({"Heart crystals x" + std::to_string(hc), (float)hc, 'c', "hearts"});
  if (const float ch = charmBonus(p, "hearts"); ch != 0) L.src.push_back({nameOf(p.charm.empty() ? ItemStack() : p.charm[0]), ch, 'c', "hearts"});
  gemSources(p, "health", false, L.src, 0.5f, "hearts");
  const float pct = talent(p, "health");
  if (std::fabs(pct) > 1e-5f) L.src.push_back({"Gems (all)", pct, 'g', "%"});
  L.total = maxHealthOf(p) / 2;
  return L;
}
float maxHealthOf(const Player& p) {
  const float m = BASE_HEALTH + 2 * std::min(10, p.heartCrystals) + 2 * charmBonus(p, "hearts") + gearAttr(p, "health");
  return std::max(2.f, std::round(m * (1 + talent(p, "health"))));
}

// ---- energy -------------------------------------------------------------------------------------------------------------
float maxEnergyOf(const Player& p) {
  return std::max(10.f, (BASE_ENERGY + gearAttr(p, "stamina")) * (1 + talent(p, "stamina")));
}
StatLine statEnergy(const Player& p) {
  StatLine L; L.key = "energy"; L.name = "Energy"; L.unit = "";
  L.src.push_back({"Your own", BASE_ENERGY, 'b'});
  gemSources(p, "stamina", false, L.src);
  if (const float pct = talent(p, "stamina"); std::fabs(pct) > 1e-5f) L.src.push_back({"Gems (all)", pct, 'g', "%"});
  if (const float r = staminaRegenFactor(p); std::fabs(r - 1) > 0.005f) L.src.push_back({r < 1 ? "comes back slower (your armour's weight)" : "comes back faster", r - 1, r < 1 ? 'p' : 'g', "%"});
  L.total = maxEnergyOf(p);
  return L;
}

// ---- mana -----------------------------------------------------------------------------------------------------------------
StatLine statMana(const Player& p) {
  StatLine L; L.key = "mana"; L.name = "Mana"; L.unit = "";
  float m = 20;
  L.src.push_back({"Your own", 20, 'b'});
  for (auto& s : p.armor) if (const ItemDef* d = s.def(); d && d->has("armor")) if (const float mv = d->props["armor"].value("mana", 0.f); mv != 0) { m += mv; L.src.push_back({nameOf(s), mv, 'p'}); }
  const float flat = gearAttr(p, "mana") * 0.5f, pct = gearAttrPct(p, "mana");
  gemSources(p, "mana", false, L.src, 0.5f);
  if (std::fabs(pct) > 1e-5f) L.src.push_back({"Gems (all)", pct, 'g', "%"});
  L.total = std::round((m + flat) * (1 + pct));
  return L;
}

// ---- protection ---------------------------------------------------------------------------------------------------------
float protectionPoints(const Player& p, float piecePoints) {
  return (piecePoints + suitOf(p).def + gearAttr(p, "armor")) * (1 + gearAttrPct(p, "armor"));
}
float armourLevelShare(const Player& p) {
  float k = 0;
  for (auto& s : p.armor) if (!s.empty()) k += gearBonus(s, ARMOUR_LEVEL);
  return k;
}
StatLine statProtection(const Player& p) {
  StatLine L; L.key = "protection"; L.name = "Protection"; L.unit = "% harm";
  float pieces = 0;
  for (auto& s : p.armor) if (!s.empty()) {
    const float v = armorPointsOf(s) * gearQualityFactor(s);
    pieces += v;
    if (v > 0) L.src.push_back({nameOf(s), v, 'p', "armour"});
  }
  if (const float d = suitOf(p).def; d != 0) L.src.push_back({"Space suit", d, 's', "armour"});
  gemSources(p, "armor", false, L.src, 1, "armour");
  if (const float pc = gearAttrPct(p, "armor"); std::fabs(pc) > 1e-5f) L.src.push_back({"Gems (all)", pc, 'g', "%"});
  const float pts = protectionPoints(p, pieces);
  const float byPoints = std::min(POINT_CAP, pts * POINT_SHARE), byLevels = armourLevelShare(p);
  for (auto& s : p.armor) if (!s.empty()) if (const float b = gearBonus(s, ARMOUR_LEVEL); b > 0) L.src.push_back({nameOf(s) + " level " + std::to_string(gearLevel(s)), b, 'l', "%"});
  if (const float f = protectionFactor(p, "hit"); f < 1) L.src.push_back({"Protection enchantments", 1 - f, 'e', "%"});
  L.total = 1 - (1 - byPoints) * (1 - byLevels) * protectionFactor(p, "hit");
  return L;
}

// ---- damage -----------------------------------------------------------------------------------------------------------------
float blowLevelFactor(const ItemStack& held) {
  float f = 1 + gearBonus(held, BLOW_LEVEL);
  if (!held.empty() && !isPartTool(held)) f *= weaponQualityFactor(held);
  return f;
}
float workLevelFactor(const ItemStack& held) { return 1 + gearBonus(held, WORK_LEVEL); }
StatLine statDamage(const Player& p) {
  StatLine L; L.key = "damage"; L.name = "Damage"; L.unit = "a blow";
  const ItemStack held = p.inv.empty() ? ItemStack() : p.inv[(size_t)clampv(p.selected, 0, (int)p.inv.size() - 1)];
  const ToolInfo* t = heldTool(p);
  const float base = t ? t->damage : 1.f;
  L.src.push_back({t ? nameOf(held) : std::string("Bare hands"), base, t ? 'p' : 'b'});
  float d = base;
  if (t) {
    if (const float b = gearBonus(held, BLOW_LEVEL); b > 0) L.src.push_back({"Its level " + std::to_string(gearLevel(held)), b, 'l', "%"});
    if (!isPartTool(held)) if (const float q = weaponQualityFactor(held); std::fabs(q - 1) > 0.005f) L.src.push_back({"Its make", q - 1, 'p', "%"});
    d *= blowLevelFactor(held);
  }
  gemSources(p, "damage", false, L.src);
  const float pct = talent(p, "damage");
  if (std::fabs(pct) > 1e-5f) L.src.push_back({"Gems (all)", pct, 'g', "%"});
  L.total = (d + gearAttr(p, "damage")) * (1 + pct);
  return L;
}

// ---- resistances ------------------------------------------------------------------------------------------------------------
std::vector<StatLine> statResists(const Player& p) {
  std::vector<StatLine> out;
  auto line = [&](const char* key, const char* name) -> StatLine& { out.push_back(StatLine()); StatLine& L = out.back(); L.key = std::string("resist.") + key; L.name = name; L.unit = "% less"; L.group = "resist"; return L; };
  {   // fire: the charm, the ember cape, armour's own and fire protection
    StatLine& L = line("fire", "Fire");
    const float fr = fireResist(p), ef = protectionFactor(p, "burn", "fire");
    if (const float c = charmBonus(p, "fire"); c > 0) L.src.push_back({nameOf(p.charm.empty() ? ItemStack() : p.charm[0]), c, 'c', "%"});
    for (auto& s : p.armor) if (!s.empty()) if (const float a = armorFireResistOf(s) * gearQualityFactor(s); a > 0) L.src.push_back({nameOf(s), a, 'p', "%"});
    if (ef < 1) L.src.push_back({"Fire protection", 1 - ef, 'e', "%"});
    L.total = 1 - (1 - fr) * ef;
  }
  for (auto [key, name, cause] : {std::tuple<const char*, const char*, const char*>{"blast", "Blasts", "explosion"}, {"arrow", "Arrows", "arrow"}}) {
    StatLine& L = line(key, name);
    const float ef = protectionFactor(p, cause);
    if (ef < 1) L.src.push_back({"Protection enchantments", 1 - ef, 'e', "%"});
    L.total = 1 - ef;
  }
  {
    StatLine& L = line("fall", "Falls");
    const float c = charmBonus(p, "fall"), sf = suitOf(p).fall, ef = protectionFactor(p, "fall"), tf = talent(p, "fall_soft");
    if (c > 0) L.src.push_back({nameOf(p.charm.empty() ? ItemStack() : p.charm[0]), c, 'c', "%"});
    if (sf > 0) L.src.push_back({"Suit boots", sf, 's', "%"});
    if (ef < 1) L.src.push_back({"Feather falling", 1 - ef, 'e', "%"});
    if (tf > 0) L.src.push_back({"Gems", tf, 'g', "%"});
    L.total = 1 - (1 - c) * (1 - sf) * ef * (1 - tf);
  }
  {
    StatLine& L = line("magic", "Magic");
    const float v = std::min(0.6f, gearAttrPct(p, "spell_resist") + gearAttr(p, "spell_resist"));
    gemSources(p, "spell_resist", true, L.src, 1, "%");
    L.total = v;
  }
  {
    StatLine& L = line("radiation", "Radiation"); L.unit = "shield";
    const SuitStats S = suitOf(p);
    if (S.rad) L.src.push_back({"Space suit", (float)S.rad, 's', "shield"});
    L.total = (float)S.rad;
  }
  return out;
}

// ---- speed -----------------------------------------------------------------------------------------------------------------
StatLine statSpeed(const Player& p) {
  StatLine L; L.key = "speed"; L.name = "Speed"; L.unit = "%";
  L.src.push_back({"Your own", 1, 'b', "%"});
  if (const float s = talent(p, "speed"); std::fabs(s) > 1e-5f) L.src.push_back({"Gems", s, 'g', "%"});
  if (const float w = talent(p, "weight"); std::fabs(w) > 1e-5f) L.src.push_back({"Load", -w, 'g', "%"});
  L.total = moveFactor(p);
  return L;
}

// ---- air -------------------------------------------------------------------------------------------------------------------
StatLine statAir(const Player& p) {
  StatLine L; L.key = "air"; L.name = "Air"; L.unit = "s";
  const float breath = AIR_MAX * (1 + charmBonus(p, "breath"));
  L.src.push_back({"Your breath", AIR_MAX, 'b', "s"});
  if (const float c = charmBonus(p, "breath"); c > 0) L.src.push_back({nameOf(p.charm.empty() ? ItemStack() : p.charm[0]), AIR_MAX * c, 'c', "s"});
  const SuitStats S = suitOf(p);
  L.total = breath;
  if (S.airMax <= 0) return L;
  // the helmet's tank and what's fitted to it: the oxygen tanks in the suit's sockets, the Air Reserve Module's share; the
  // head tech: Emergency Air's reserve, the Rebreather's longer breath (counted as the seconds more the tank lasts)
  L.src.push_back({"Helmet's tank" + std::string(S.seal ? "" : " (leaks: no sealed suit)"), S.airHelmet, 's', "s"});
  for (const std::string& m : S.mods) {
    const ItemDef* d = reg().item(m);
    if (!d || !d->props.contains("suitModule") || !d->props["suitModule"].is_object()) continue;
    const json& e = d->props["suitModule"];
    if (const float t = e.value("tank", 0.f); t > 0) L.src.push_back({d->name, t, 's', "s"});
    if (const float a = e.value("air", 0.f); a > 0) L.src.push_back({d->name, (S.airHelmet + S.airTanks) * a, 's', "s"});
  }
  L.total += S.airMax;
  if (S.reserveMax > 0) { L.src.push_back({"Emergency Air Tech (a reserve)", S.reserveMax, 't', "s"}); L.total += S.reserveMax; }
  if (S.airUse < 1) { const float more = S.airMax / S.airUse - S.airMax; L.src.push_back({"Rebreather Tech (" + std::to_string((int)std::lround((1 - S.airUse) * 100)) + "% less used)", more, 't', "s"}); L.total += more; }
  return L;
}

// ---- warmth ----------------------------------------------------------------------------------------------------------------
static float garmentWarmth(int slot) {
  static const float W[CL_COUNT] = {3, 0, 2, 3, 6, 2, 0, 3, 2, 1};   // head face neck shirt coat hands waist legs feet socks
  return slot >= 0 && slot < CL_COUNT ? W[slot] : 0.f;
}
float clothesWarmth(const Player& p) {
  float w = 0;
  const auto g = garmentsOf(p.clothes);
  for (int i = 0; i < CL_COUNT; i++) if (!g[(size_t)i].empty()) w += garmentWarmth(i);
  return w;
}
void warmthRange(const Player& p, float& lo, float& hi) {
  const SuitStats S = suitOf(p);
  if (S.mk > 0) { lo = S.warmLo; hi = S.warmHi; return; }
  lo = BASE_WARM_LO - clothesWarmth(p); hi = BASE_WARM_HI;
}
StatLine statWarmth(const Player& p) {
  StatLine L; L.key = "warmth"; L.name = "Warmth"; L.unit = "C";
  const SuitStats S = suitOf(p);
  float lo, hi; warmthRange(p, lo, hi);
  if (S.mk > 0) {
    // the suit's own, then the modules that keep out cold, by name (an oxygen tank has no part in it)
    std::vector<StatSource> mods; float colds = 0;
    for (auto& m : S.mods) {
      const ItemDef* d = reg().item(m);
      const float cold = d && d->props.contains("suitModule") && d->props["suitModule"].is_object() ? d->props["suitModule"].value("cold", 0.f) : 0.f;
      if (cold > 0) { mods.push_back({d->name, -cold, 's', "C"}); colds += cold; }
    }
    L.src.push_back({"Space suit Mk " + std::to_string(S.mk), S.warmLo + colds, 's', "C"});
    L.src.insert(L.src.end(), mods.begin(), mods.end());
  } else {
    L.src.push_back({"Your own", BASE_WARM_LO, 'b', "C"});
    const auto g = garmentsOf(p.clothes);
    for (int i = 0; i < CL_COUNT; i++) if (!g[(size_t)i].empty() && garmentWarmth(i) > 0) {
      const GarmentCut* c = garmentCut(g[(size_t)i].cut);
      L.src.push_back({c ? c->name : g[(size_t)i].cut, -garmentWarmth(i), 'w', "C"});
    }
  }
  L.total = lo;
  (void)hi;
  return L;
}

std::vector<StatLine> gearStats(const Player& p) {
  std::vector<StatLine> v = {statHealth(p), statEnergy(p), statMana(p), statProtection(p), statDamage(p)};
  for (auto& r : statResists(p)) v.push_back(std::move(r));
  v.push_back(statSpeed(p)); v.push_back(statAir(p)); v.push_back(statWarmth(p));
  for (auto& l : statPack(p)) v.push_back(std::move(l));   // (the jetpack and its pack tech: sim/jetpack.h)
  for (auto& l : statMultitool(p)) v.push_back(std::move(l));   // (the multitool in hand and its upgrades: sim/multitool.h)
  return v;
}

static std::string num(float v) {
  if (std::fabs(v - std::round(v)) < 0.05f) return std::to_string((int)std::lround(v));
  return strFormat("%.1f", v);
}
static std::string pc(float f, bool sign) { const int n = (int)std::lround(f * 100); return (sign && n > 0 ? "+" : "") + std::to_string(n) + "%"; }
std::string statValueText(const StatLine& l) {
  if (l.key == "health") return num(l.total) + " hearts";
  if (l.key == "protection") return pc(l.total, false) + " less harm";
  if (l.key == "damage") return num(l.total) + " a blow";
  if (l.key == "speed") return pc(l.total, false);
  if (l.key == "air") return num(l.total) + " s";
  if (l.key == "warmth") { float lo = l.total; return num(lo) + " \xC2\xB0" "C and colder hurts"; }
  if (l.key == "pack.tank") return num(l.total) + " s";
  if (l.key == "pack.burn") return pc(l.total, false) + " of the burn";
  if (l.key == "pack.launch" || l.key == "pack.refill") return pc(l.total, false);
  if (l.key == "resist.radiation") return l.total > 0 ? "Shield " + num(l.total) : "None";
  if (l.group == "resist") return l.total > 0.005f ? pc(l.total, false) + " less" : "None";
  return num(l.total);
}
std::string statSourceText(const StatSource& s) {
  std::string v;
  if (s.unit == "%") v = pc(s.v, s.kind != 'b');
  else if (s.unit == "C") v = num(s.v) + " \xC2\xB0" "C";
  else if (s.unit.empty() && s.v == 0) v = "";
  else v = (s.v > 0 && s.kind != 'b' ? "+" : "") + num(s.v) + (s.unit.empty() || s.unit == "armour" ? (s.unit.empty() ? "" : " armour") : " " + s.unit);
  return v.empty() ? s.what : v + "  " + s.what;
}

// ---- the level creatures measure you by -------------------------------------------------------------------------------------
int gearRung(const ItemStack& s) { return gearRungOf(s); }
int gearScore(const Player& p) {
  float sc = 1;
  auto add = [&](const ItemStack& s) {
    const int r = gearRungOf(s);
    if (r <= 0) return;
    sc += (r - 1) * 2 + (gearLevel(s) - 1) / 5.f;
  };
  for (auto& a : p.armor) add(a);
  if (!p.inv.empty()) add(p.inv[(size_t)clampv(p.selected, 0, (int)p.inv.size() - 1)]);
  return std::max(1, (int)std::lround(sc));
}

// ---- older saves -----------------------------------------------------------------------------------------------------------
bool setAsideCharacterLevels(Player& p) {
  bool any = false;
  if (!p.stats.is_object()) return false;
  json& A = p.stats["setAside"];
  if (!A.is_object()) A = json::object();
  for (const char* k : {"skills", "schools", "tree", "path", "rpgv", "skillHint", "studied", "pathHp"}) {
    auto it = p.stats.find(k);
    if (it == p.stats.end()) continue;
    if (!A.contains(k)) A[k] = *it;
    p.stats.erase(it);
    any = true;
  }
  if (p.data.is_object()) {
    if (auto d = p.data.find("deeds"); d != p.data.end() && d->is_object())
      for (const char* k : {"tp", "sp"}) if (d->contains(k)) { A["deed_" + std::string(k)] = (*d)[k]; d->erase(k); any = true; }
    for (const char* k : {"conSeen", "rideM", "bellowsAt"}) if (p.data.contains(k)) { p.data.erase(k); any = true; }
  }
  if (A.empty()) p.stats.erase("setAside");
  return any;
}

} // namespace dq
