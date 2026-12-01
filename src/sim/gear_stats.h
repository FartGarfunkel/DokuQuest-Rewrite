// sim/gear_stats.h — progression by gear (docs/superpowers/specs/2026-12-01-tablet-inventory-design.md): what you can take
// and what you can deal come from what you wear and hold — each piece, its level (gear levelling: sim/gear_level.h), the
// gems set in it and the bonuses it rolled (sim/spell_items.h), the charm and heart crystals you carry, your clothes, the
// space suit, and the active tech fitted to it (sim/tech.h). There are no character levels: no skills, no talent trees,
// no paths, no attribute points.
//
// The game plays by these numbers (max health, energy, mana, armour, a blow, speed, the helmet's air, warmth) and the
// tablet's stats panel shows them, so the panel always tells the truth: each StatLine has its total and every source that
// adds to it.
//
// Older characters: their skills, schools, trees, path and attribute points are set aside on load (moved under stats
// "setAside", never read again); their gear and its levels are untouched.
#pragma once
#include "common/common.h"
#include "common/fs.h"
#include <string>
#include <vector>

namespace dq {
class Player;
struct ItemStack;

// where a number comes from: b the base everyone has, p a piece worn or held, l a piece's level, g a gem or a rolled
// bonus, t a tech, e an enchantment, c a charm or the heart crystals, s the suit, w clothes, x the place (radiation)
struct StatSource { std::string what; float v = 0; char kind = 'b'; std::string unit; };
struct StatLine {
  std::string key, name, unit;   // "health", "Health", "hearts"
  float total = 0;
  std::vector<StatSource> src;
  std::string group;             // lines shown together ("resist": the resistances)
};

// ---- the attributes gems, rolls and tech add (the talent attributes of sim/balance.h TALENTS): flat and percentage ----
float gearAttr(const Player& p, const std::string& attr);      // flat
float gearAttrPct(const Player& p, const std::string& attr);   // fraction (0.1 = +10%)
// the attribute keys present that start with `prefix`, the prefix cut off ("grant_spell." -> spells a bonus grants)
std::vector<std::string> gearGrants(const Player& p, const std::string& prefix);

// ---- the game's numbers ------------------------------------------------------------------------------------------------
namespace gearbal {
constexpr float BASE_HEALTH = 20;          // ten hearts
constexpr float BASE_ENERGY = 100;         // stamina: what rolls, blocks, dashes and boosts spend
constexpr float BLOW_LEVEL = 0.40f;        // a weapon at its top level strikes this much harder (the old Melee skill's share moved onto it)
constexpr float WORK_LEVEL = 0.50f;        // a tool at its top level works this much faster (the old work skills' share moved onto it)
constexpr float ARMOUR_LEVEL = 0.05f;      // each armour piece at its top level takes this share more off a blow
constexpr float POINT_SHARE = 0.032f;      // each armour point takes this share off a blow...
constexpr float POINT_CAP = 0.8f;          // ...at most
constexpr float BASE_WARM_LO = -10, BASE_WARM_HI = 40;   // the cold and heat you bear without a suit (degrees C)
}
float maxHealthOf(const Player& p);        // before radiation (Player::recalcMax takes that off)
float maxEnergyOf(const Player& p);
float protectionPoints(const Player& p, float piecePoints);   // armour points after gems and the suit (piecePoints: what the pieces give, as struck)
float armourLevelShare(const Player& p);   // the share more the worn pieces' levels take off a blow
float blowLevelFactor(const ItemStack& held);   // a blow with it: its level (and a plain blade's make)
float workLevelFactor(const ItemStack& held);   // its work (breaking): its level
float clothesWarmth(const Player& p);      // degrees more cold your clothes keep out (no suit)
void warmthRange(const Player& p, float& lo, float& hi);   // the cold and heat you bear now (suit, or clothes)

// ---- the panel -------------------------------------------------------------------------------------------------------
StatLine statHealth(const Player& p);
StatLine statEnergy(const Player& p);
StatLine statMana(const Player& p);
StatLine statProtection(const Player& p);
StatLine statDamage(const Player& p);
std::vector<StatLine> statResists(const Player& p);   // fire, cold, heat, radiation, poison, falls (group "resist")
StatLine statSpeed(const Player& p);
StatLine statAir(const Player& p);
StatLine statWarmth(const Player& p);
std::vector<StatLine> gearStats(const Player& p);     // all of them, in the panel's order
std::string statValueText(const StatLine& l);         // "12.5 hearts", "-34% harm", "+8%"
std::string statSourceText(const StatSource& s);      // "+4 Iron Chestplate"

// the level creatures measure you by: what you wear and hold (each piece's rung and its own level), not who you are
int gearScore(const Player& p);
int gearRung(const ItemStack& s);          // 1 wood/leather .. 6 adamantite (0: not gear)

// an older save's character levels set aside: true if there was something
bool setAsideCharacterLevels(Player& p);

} // namespace dq
