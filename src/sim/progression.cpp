// sim/progression.cpp — see progression.h
#include "sim/progression.h"
#include "sim/player.h"
#include "sim/magic_data.h"
#include "sim/skills.h"
#include "sim/skilltree.h"
#include "sim/deeds.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace dq {
using namespace prog;

static const std::array<double, SKILL_MAX + 2>& curve() {
  static const std::array<double, SKILL_MAX + 2> T = [] {
    std::array<double, SKILL_MAX + 2> t{};
    for (int L = 2; L <= SKILL_MAX; L++) t[L] = std::round(CURVE_STEP * (L - 1) + CURVE_K * std::pow((L - 1) / CURVE_AT, CURVE_POW));
    t[SKILL_MAX + 1] = t[SKILL_MAX];
    return t;
  }();
  return T;
}
double progXpFor(int L) { return curve()[std::clamp(L, 0, SKILL_MAX)]; }
double progOldXpFor(int L) {
  const auto& t = magicData().skillXp;
  if (t.empty()) return progXpFor(L);
  return t[std::clamp(L, 0, (int)t.size() - 1)];
}
int progLevel(double xp) {
  const auto& t = curve();
  return (int)(std::upper_bound(t.begin() + 2, t.begin() + SKILL_MAX + 1, xp) - t.begin()) - 1;
}
int progOldLevel(double xp) { int L = 1; while (L < SKILL_MAX && xp >= progOldXpFor(L + 1)) L++; return L; }
double progConvertXp(double oldXp) {
  if (!(oldXp > 0)) return 0;
  const int L = progOldLevel(oldXp);
  if (L >= SKILL_MAX) return progXpFor(SKILL_MAX);
  const double lo = progOldXpFor(L), hi = progOldXpFor(L + 1);
  const double part = hi > lo ? std::clamp((oldXp - lo) / (hi - lo), 0.0, 1.0) : 0.0;
  return std::floor(progXpFor(L) + part * (progXpFor(L + 1) - progXpFor(L)));
}

int talentMilestones(int level) { return std::clamp(level, 0, SKILL_MAX) / TALENT_EVERY + (level >= SKILL_MAX ? 1 : 0); }
int skillTalentPoints(const Player& p) {
  int n = 0;
  for (auto& s : magicData().skills) n += talentMilestones(skillLv(p, s.key));
  return n;
}
int legacyTalentPoints(const Player& p) {
  auto t = p.stats.find("tree");
  if (t == p.stats.end() || !t->is_object()) return 0;
  auto l = t->find("legacy");
  return l != t->end() && l->is_number_integer() ? std::max(0, l->get<int>()) : 0;
}

bool progressionMigrate(Player& p) {
  if (!p.stats.is_object()) p.stats = json::object();
  if (p.stats.value("rpgv", 0) >= RPG_VERSION) return false;
  bool had = false;
  for (const char* k : {"skills", "schools"}) {
    auto it = p.stats.find(k);
    if (it == p.stats.end() || !it->is_object()) continue;
    for (auto& [name, v] : it->items()) if (v.is_number() && v.get<double>() > 0) { v = progConvertXp(v.get<double>()); had = true; }
  }
  p.stats["rpgv"] = RPG_VERSION;
  // what was learnt stays learnt: the points it cost past what the skills give now are kept as the save's own
  if (auto t = p.stats.find("tree"); t != p.stats.end() && t->is_object()) {
    treeSanitise(p);   // (ids the trees no longer have cost nothing)
    t = p.stats.find("tree");
    t->erase("legacy");
    const int over = treePointsSpent(p) - treePointsEarned(p);
    if (over > 0) { (*t)["legacy"] = over; had = true; }
  }
  return had;
}

// ---- our perks (their numbers: sim/balance.h; where each one works: sim/skills.h) ---------------------------------------------
void progressionExtend(MagicData& d) {
  struct P { const char* skill; int lvl; const char* name; const char* desc; };
  static const P ours[] = {
      {"mining", PERK_EARLY, "Ore Sense", "Ore breaks a sixth faster"},
      {"mining", PERK_MID, "Sure Grip", "One block in four doesn't wear your pickaxe"},
      {"woodcutting", PERK_EARLY, "Clean Cut", "Logs chop a sixth faster"},
      {"woodcutting", PERK_MID, "Kindling", "One log in four you chop leaves a pair of sticks as well"},
      {"excavation", PERK_EARLY, "Sifter", "One gravel in four also gives a flint"},
      {"excavation", PERK_MID, "Soft Hands", "One dig in four doesn't wear your shovel"},
      {"farming", PERK_EARLY, "Seed Saver", "Half your ripe harvests give a seed back"},
      {"farming", PERK_MID, "Farmer's Lunch", "Harvesting a ripe crop mends you a little"},
      {"fishing", PERK_EARLY, "Fisher's Rest", "Landing a catch heals half a heart"},
      {"fishing", PERK_MID, "Clean Line", "Half the junk you would pull up is a fish instead"},
      {"melee", PERK_EARLY, "Follow Through", "A kill with a blade gives back a tenth of your stamina"},
      {"melee", PERK_MID, "Opening", "Your blow on an unhurt foe strikes a fifth harder"},
      {"archery", PERK_EARLY, "Quick Nock", "The bow draws a tenth faster"},
      {"archery", PERK_MID, "Hunter's Breath", "A kill with an arrow gives back a tenth of your stamina"},
      {"defence", PERK_EARLY, "Braced", "Blows shove you a fifth less"},
      {"defence", PERK_MID, "Worn In", "Armour weighs on you a fifth less"},
      {"smithing", PERK_EARLY, "Scrap Sense", "One iron, gold or copper ingot in ten out of the furnace comes with a nugget"},
      {"smithing", PERK_MID, "Sound Work", "The forge, the anvil and the table teach you a quarter more"},
      {"cooking", PERK_EARLY, "Second Helping", "One cooked meal in ten comes out double"},
      {"cooking", PERK_MID, "Warm Belly", "Eating clears poison from you"},
      {"taming", PERK_EARLY, "Kind Hand", "Creatures take to you a quarter more readily"},
      {"taming", PERK_MID, "Shared Road", "Riding and caring for your creatures teaches you twice as much"},
      {"magic", PERK_EARLY, "Meditation", "Crouched and still, your mana comes back twice as fast"},
      {"magic", PERK_MID, "Attuned", "Your schools grow a quarter faster as you cast"},
      {"exploring", PERK_EARLY, "Sure Step", "Short falls don't hurt: a heart or less is shrugged off"},
      {"exploring", PERK_MID, "Second Sight", "A new land or place found fills your stamina and mends two hearts"},
      {"alchemy", PERK_EARLY, "Apothecary", "Healing potions heal a quarter more"},
      {"alchemy", PERK_MID, "Clear Head", "Mana potions give a quarter more"},
  };
  for (const P& o : ours) {
    auto& v = d.perks[o.skill];
    bool dup = false; for (auto& q : v) if (q.lvl == o.lvl) dup = true;
    if (!dup) v.push_back({o.lvl, o.name, o.desc});
  }
  for (auto& [k, v] : d.perks) std::stable_sort(v.begin(), v.end(), [](const PerkDef& a, const PerkDef& b) { return a.lvl < b.lvl; });
}

} // namespace dq
