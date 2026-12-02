// sim/gear_level.cpp — see gear_level.h
#include "sim/gear_level.h"
#include "sim/gear_stats.h"
#include "sim/player.h"
#include "sim/level.h"
#include "sim/effects.h"
#include "sim/creature.h"
#include "sim/content.h"
#include "sim/magic_data.h"
#include "core/tool_parts.h"
#include <cmath>

namespace dq {

static double rnd() { return mrand(); }

int gearLevelOf(double gx) { return std::min(GEAR_MAX, 1 + (int)std::floor(std::sqrt(std::max(0.0, gx) / 30))); }
double gearXpFor(int L) { return (double)(L - 1) * (L - 1) * 30; }
float gearBonus(const ItemStack& s, float max) {
  if (s.empty() || !s.tag.is_object() || !s.tag.contains("gx")) return 0;
  return (gearLevel(s) - 1) / (float)(GEAR_MAX - 1) * max;
}
void gearGain(Level& lv, Player& p, ItemStack& s, double n) {
  if (s.empty() || n <= 0 || p.creative()) return;
  const ItemDef* d = s.def();
  if (!d || !(d->hasTool || d->has("armor") || d->has("bow") || isPartTool(s))) return;
  const int before = gearLevel(s);
  if (!s.tag.is_object()) s.tag = json::object();
  s.tag["gx"] = std::floor(s.tag.value("gx", 0.0) + n);
  const int after = gearLevel(s);
  if (after > before && lv.fx) { lv.fx->message(p.id, (isPartTool(s) ? stackName(s) : d->name) + " is now level " + std::to_string(after), after % 10 == 0 ? "epic" : "good"); lv.fx->soundUi(p.id, "xp"); }
}

// what a block is worth to the tool that broke it (ores more, the original's ORE_XP), and whether it is ore
static bool blockWorth(const BlockDef& b, bool& ore) {
  const auto& oreXp = magicData().oreXp;
  ore = oreXp.count(b.key) > 0;
  return ore || b.has("isLog") || b.tool == "pickaxe" || b.tool == "shovel" || b.tool == "axe";
}

float gearBreakDivisor(const Player& p, const BlockDef& b, const ItemStack& held) {
  (void)b;
  const ItemDef* d = held.def();
  const float k = d && (d->hasTool || isPartTool(held)) ? workLevelFactor(held) : 1.f;
  return k * effectBreakDivisor(p);
}

static std::string seedFor(const BlockDef& b) {
  const json& c = b.props.value("crop", json());
  std::string s = c.is_object() ? c.value("seed", "") : "";
  if (!s.empty() && reg().item(s)) return s;
  for (auto& it : reg().items) if (it.str("plants") == b.key || (it.block == b.key && !it.has("food"))) return it.key;
  return "";
}

void onBlockBroken(Level& lv, Player& p, int x, int y, int z, const BlockDef& b, u8 meta, bool harvest, bool placed) {
  if (p.creative() || placed) return;
  const vec3 at(x + 0.5f, y + 0.5f, z + 0.5f);
  auto drop = [&](const std::string& k, int n = 1) { if (reg().item(k)) dropStack(lv, p.realm, ItemStack(k, n), at); };
  ItemStack& held = p.held();
  bool ore = false;
  if (harvest && blockWorth(b, ore)) {
    gearGain(lv, p, held, ore ? 4 : 1);
    // a well-levelled tool now and then brings up one more (ore, logs, earth: not plain stone)
    if ((ore || b.tool != "pickaxe") && !b.drop.empty() && rnd() < gearBonus(held, 0.3f)) drop(b.drop);
  }
  const json& crop = b.props.value("crop", json());
  const bool ripe = crop.is_object() && meta >= crop.value("stages", 1) - 1;
  if (ripe) {   // a ripe crop cut with a hoe or a scythe: the blade levels, and a well-levelled one gives a little more
    const ItemDef* d = held.def();
    const bool blade = d && d->hasTool && (d->tool.type == "hoe" || d->tool.type == "scythe");
    if (blade) {
      gearGain(lv, p, held, 1);
      if (crop.contains("drop") && rnd() < gearBonus(held, 0.4f)) drop(crop["drop"]);
      if (rnd() < gearBonus(held, 0.5f)) { const std::string seed = seedFor(b); if (!seed.empty()) drop(seed); }
    }
  }
}

float gearHitFactor(const ItemStack& held) { return blowLevelFactor(held); }
void onPlayerHitMob(Level& lv, Player& p, Entity& mob, const std::string& kind, float dealt, float hpBefore) {
  (void)mob; (void)hpBefore;
  if (kind.empty() || dealt <= 0) return;
  if (kind == "melee" || kind == "archery") gearGain(lv, p, p.held(), std::ceil(dealt));
}
void onFishCaught(Level& lv, Player& p, const std::string& kind) { gearGain(lv, p, p.held(), kind == "treasure" ? 6 : 3); }

// the record of player-placed blocks lives in the chunks (world/chunk.h Chunk::placed), saved with them
void blockNotePlaced(Level& lv, int realm, int x, int y, int z) { lv.world(realm).setPlacedAt(x, y, z, true); }
bool blockTakePlaced(Level& lv, int realm, int x, int y, int z) {
  World& w = lv.world(realm);
  if (!w.placedAt(x, y, z)) return false;
  w.setPlacedAt(x, y, z, false);
  return true;
}
bool blockWasPlaced(Level& lv, int realm, int x, int y, int z) { return lv.world(realm).placedAt(x, y, z); }

} // namespace dq
