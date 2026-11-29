// sim/gear_model.cpp — see gear_model.h
#include "sim/gear_model.h"
#include "sim/skills.h"
#include "sim/rpg.h"
#include "sim/balance.h"
#include "sim/progression.h"
#include "sim/magic.h"
#include "core/registry.h"
#include "core/tool_parts.h"
#include <algorithm>
#include <cmath>

namespace dq {
using namespace gear;

static int askOfRung(int rung) { return ASK[std::clamp(rung, 0, (int)(sizeof ASK / sizeof ASK[0]) - 1)]; }
static const char* PIECES[] = {"_helmet", "_chestplate", "_leggings", "_boots"};
// "steel_chestplate" -> "steel" ("" if it isn't named as a piece)
static std::string pieceMaterial(const std::string& key) {
  for (const char* suf : PIECES) if (endsWith(key, suf)) return key.substr(0, key.size() - std::strlen(suf));
  return {};
}
// the rung a material's own pickaxe stands on (0: it has none)
static int rungOfMaterial(const std::string& prefix) {
  if (prefix.empty()) return 0;
  if (const ItemDef* d = reg().item(prefix + "_pickaxe"); d && d->hasTool) return d->tool.tier;
  if (const ToolMaterial* m = toolMaterial(prefix); m && m->stats) return m->sTier;
  return 0;
}
static bool isRobe(const ItemDef& d) { return d.has("armor") && d.props["armor"].is_object() && d.props["armor"].value("mana", 0.f) > 0; }
static int rungOfArmour(const ItemStack& s) {
  const ItemDef* d = s.def();
  if (!d) return 0;
  if (isPartArmor(s)) {   // a mixed piece: its hardest material
    int r = 0;
    const json& pa = s.tag["pa"];
    if (pa.contains("m") && pa["m"].is_array()) for (auto& m : pa["m"]) if (m.is_string()) {
      const ToolMaterial* tm = toolMaterial(m.get<std::string>());
      r = std::max(r, rungOfMaterial(tm && !tm->prefix.empty() ? tm->prefix : m.get<std::string>()));
    }
    return r;
  }
  const std::string mat = pieceMaterial(d->key);
  if (const int r = rungOfMaterial(mat)) return r;
  // a set with no pickaxe of its own (leather, robes, scale): by how its chestplate compares with iron's six points
  const ItemDef* chest = mat.empty() ? nullptr : reg().item(mat + "_chestplate");
  const float pts = chest && chest->has("armor") ? chest->props["armor"].value("points", 0.f) : 0.f;
  return pts <= 5 ? 1 : pts <= 6 ? 3 : pts <= 8 ? 4 : pts <= 9 ? 5 : 6;
}
static const char* skillOfTool(const std::string& type) {
  if (type == "pickaxe") return "mining";
  if (type == "axe") return "woodcutting";
  if (type == "shovel") return "excavation";
  if (type == "hoe" || type == "scythe") return "farming";
  if (type == "staff") return "magic";
  if (type == "bow") return "archery";
  if (type == "rod" || type.empty()) return "";
  return "melee";   // swords, knives, spears, maces, hammers: what is made to be swung at a foe
}

GearAsk gearAsk(const ItemStack& s) {
  GearAsk a;
  const ItemDef* d = s.def();
  if (s.empty() || !d) return a;
  if (d->has("armor")) { a.skill = "defence"; a.rung = rungOfArmour(s); a.level = isRobe(*d) ? 1 : askOfRung(a.rung); return a; }
  if (d->props.contains("staff") && d->props["staff"].is_object()) {
    const float pw = d->props["staff"].value("power", 1.f);
    a.skill = "magic"; a.rung = pw < STAFF_RUNG_POWER[0] ? 2 : pw < STAFF_RUNG_POWER[1] ? 4 : pw < STAFF_RUNG_POWER[2] ? 5 : 6;
    a.level = a.rung == 4 ? prog::PERK_EARLY : askOfRung(a.rung);   // (a gem staff: the first thing a young mage reaches for)
    return a;
  }
  if (!d->hasTool && !isPartTool(s)) return a;
  const ToolInfo t = toolOf(s);
  a.skill = skillOfTool(t.type); a.rung = t.tier;
  a.level = a.skill.empty() ? 1 : askOfRung(a.rung);
  return a;
}
GearAsk gearAskBlow(const ItemStack& s) {
  GearAsk a;
  const ItemDef* d = s.def();
  if (s.empty() || !d || !(d->hasTool || isPartTool(s))) return a;
  const ToolInfo t = toolOf(s);
  if (t.type == "bow" || t.type == "rod" || t.type == "staff" || t.type.empty()) return a;
  a.skill = "melee"; a.rung = t.tier; a.level = askOfRung(a.rung);
  return a;
}
Handling handlingOf(const Player& p, const GearAsk& a) {
  if (a.skill.empty() || p.creative()) return Handling::Practised;
  const int L = skillLv(p, a.skill);
  if (L < a.level) return Handling::Unfamiliar;
  return L >= (a.level <= 1 ? MASTER_MIN : a.level + MASTER_OVER) ? Handling::Mastered : Handling::Practised;
}
const char* handlingName(Handling h) { return h == Handling::Unfamiliar ? "Unfamiliar" : h == Handling::Mastered ? "Mastered" : "Practised"; }

static float pick(Handling h, float un, float ma) { return h == Handling::Unfamiliar ? un : h == Handling::Mastered ? ma : 1.f; }
float handlingWorkFactor(const Player& p, const ItemStack& held) {
  const GearAsk a = gearAsk(held);
  if (a.skill != "mining" && a.skill != "woodcutting" && a.skill != "excavation" && a.skill != "farming") return 1;
  return pick(handlingOf(p, a), UNFAMILIAR_WORK, MASTERED_WORK);
}
float handlingBlowFactor(const Player& p, const ItemStack& held) { return pick(handlingOf(p, gearAskBlow(held)), UNFAMILIAR_BLOW, MASTERED_BLOW); }
float handlingStaffFactor(const Player& p, const ItemStack& held) {
  const GearAsk a = gearAsk(held);
  return a.skill == "magic" ? pick(handlingOf(p, a), UNFAMILIAR_STAFF, MASTERED_STAFF) : 1.f;
}

float armourWeight(const ItemStack& s) {
  const ItemDef* d = s.def();
  if (s.empty() || !d || !d->has("armor") || isRobe(*d)) return 0;
  float w = armorPointsOf(s);
  if (startsWith(d->key, "mithril")) w *= MITHRIL_WEIGHT;
  return w;
}
float armourBurdenRaw(const Player& p) {
  float pts = 0;
  for (auto& s : p.armor) pts += armourWeight(s);
  return std::clamp((pts - BURDEN_FREE) / BURDEN_SPAN, 0.f, 1.f);
}
float armourBurden(const Player& p) {
  float b = armourBurdenRaw(p);
  if (p.creative()) return 0;
  if (b > 0) for (auto& s : p.armor) if (!s.empty() && armourWeight(s) > 0 && gearHandling(p, s) == Handling::Unfamiliar) b += UNFAMILIAR_ARMOUR;
  if (b <= 0) return 0;
  b *= 1 - BURDEN_DEFENCE * (skillLv(p, "defence") - 1) / 98.f;
  if (hasPerk(p, "defence", prog::PERK_MID)) b *= bal::PERK_WORN_IN;
  b *= 1 - talent(p, "burden");
  return std::clamp(b, 0.f, 1.2f);
}
float burdenSpellCost(const Player& p) { return 1 + BURDEN_SPELL_COST * armourBurden(p); }
float burdenManaRegen(const Player& p) { return 1 - BURDEN_MANA_REGEN * armourBurden(p); }
float burdenStaminaRegen(const Player& p) { return 1 - BURDEN_STAMINA_REGEN * armourBurden(p); }
float burdenRollCost(const Player& p) { return 1 + BURDEN_ROLL_COST * armourBurden(p); }
float attunementCost(const Player& p, const std::string& school) { return 1 - ATTUNE_COST * (schoolLv(p, school) - 1) / 98.f; }
float spellManaCost(const Player& p, const std::string& k, float handShare, int rank) {
  const SpellDef* S = magicData().spell(k);
  if (!S) return 0;
  return S->mana * handShare * (1 - 0.03f * (rank - 1)) * burdenSpellCost(p) * attunementCost(p, S->school) * (1 - talent(p, "spell_cost"));
}

std::string gearAskLine(const ItemStack& s, const Player* p) {
  const GearAsk a = gearAsk(s);
  if (a.skill.empty() || a.level <= 1) return {};
  std::string out = "Asks " + magicData().skillName(a.skill) + " " + std::to_string(a.level);
  if (p) {
    const Handling h = handlingOf(*p, a);
    out += std::string(" \xC2\xB7 ") + handlingName(h) + (h == Handling::Unfamiliar ? ": clumsy in your hands for now" : h == Handling::Mastered ? ": it does a little more for you" : "");
  }
  return out;
}
std::string gearWeightLine(const ItemStack& s) {
  const ItemDef* d = s.def();
  if (s.empty() || !d || !d->has("armor")) return {};
  if (isRobe(*d)) return "Woven for casting: no burden";
  const float w = armourWeight(s);
  if (w <= 0) return {};
  const int slot = d->props["armor"].value("slot", 1);
  static const float IRON[] = {2, 6, 5, 2};
  const float g = w / IRON[std::clamp(slot, 0, 3)];
  return std::string(g <= 0.6f ? "Light" : g <= 1.05f ? "Medium" : "Heavy") + " armour: weight " + strFormat("%g", std::round(w * 10) / 10);
}
std::string burdenLine(const Player& p) {
  const float b = armourBurden(p);
  if (b < 0.005f) return {};
  auto pc = [](float f) { return std::to_string((int)std::lround(f * 100)) + "%"; };
  return "Armour burden " + pc(b) + ": spells cost +" + pc(burdenSpellCost(p) - 1) + ", mana returns " + pc(1 - burdenManaRegen(p)) + " slower, stamina " +
         pc(1 - burdenStaminaRegen(p)) + " slower, rolls cost +" + pc(burdenRollCost(p) - 1);
}

} // namespace dq
