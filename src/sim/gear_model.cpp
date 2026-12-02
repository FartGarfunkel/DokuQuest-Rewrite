// sim/gear_model.cpp — see gear_model.h
#include "sim/gear_model.h"
#include "sim/gear_level.h"
#include "sim/balance.h"
#include "sim/magic.h"
#include "sim/magic_data.h"
#include "core/registry.h"
#include "core/tool_parts.h"
#include <algorithm>
#include <cmath>

namespace dq {
using namespace gear;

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
int gearRungOf(const ItemStack& s) {
  const ItemDef* d = s.def();
  if (s.empty() || !d) return 0;
  if (d->has("armor")) return rungOfArmour(s);
  if (d->props.contains("staff") && d->props["staff"].is_object()) {
    const float pw = d->props["staff"].value("power", 1.f);
    return pw < STAFF_RUNG_POWER[0] ? 2 : pw < STAFF_RUNG_POWER[1] ? 4 : pw < STAFF_RUNG_POWER[2] ? 5 : 6;
  }
  if (!d->hasTool && !isPartTool(s)) return 0;
  return std::max(1, toolOf(s).tier);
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
  if (p.creative()) return 0;
  float b = armourBurdenRaw(p);
  if (b <= 0) return 0;
  // armour worn in sits easier: each piece's own level carries its share of the weight
  float wl = 0, w = 0;
  for (auto& s : p.armor) if (const float aw = armourWeight(s); aw > 0) { w += aw; wl += aw * (gearLevel(s) - 1) / (float)(GEAR_MAX - 1); }
  if (w > 0) b *= 1 - BURDEN_WORN_IN * wl / w;
  b *= 1 - talent(p, "burden");
  return std::clamp(b, 0.f, 1.2f);
}
float burdenSpellCost(const Player& p) { return 1 + BURDEN_SPELL_COST * armourBurden(p); }
float burdenManaRegen(const Player& p) { return 1 - BURDEN_MANA_REGEN * armourBurden(p); }
float burdenStaminaRegen(const Player& p) { return 1 - BURDEN_STAMINA_REGEN * armourBurden(p); }
float burdenRollCost(const Player& p) { return 1 + BURDEN_ROLL_COST * armourBurden(p); }
float spellManaCost(const Player& p, const std::string& k, float handShare, int rank) {
  const SpellDef* S = magicData().spell(k);
  if (!S) return 0;
  return S->mana * handShare * (1 - 0.03f * (rank - 1)) * burdenSpellCost(p) * (1 - talent(p, "spell_cost"));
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
