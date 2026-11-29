// sim/progression.h — the pace of the long road (docs/superpowers/specs/2026-11-29-rpg-overhaul-design.md).
//  · The curve: a skill's experience for each level, 1..99. Kinder than the original's at the top (99 is a long game's
//    work, not several lifetimes'), a little slower through the first fifty so the early levels last.
//  · Talent points: one at every tenth level of every skill (10, 20 ... 90) and one at 99: ten a skill, 140 in all, on top
//    of the deeds' (sim/deeds.h). A new character has none; nothing comes just for existing.
//  · Perks: the original's at 30 / 60 / 90, and ours at 15 and 45 (data added to MagicData::perks; numbers in sim/balance.h).
//  · Older saves: experience kept on the old curve is moved to the same level (and the same way along it) on the new one;
//    tree nodes learnt under the old count of points stay learnt, paid for by "legacy" points (stats.tree.legacy).
// tools/test_pace.cpp plays the hours and checks the pace.
#pragma once
#include "common/common.h"
#include "common/fs.h"

namespace dq {
class Player;
struct MagicData;

namespace prog {
constexpr int RPG_VERSION = 2;            // stats "rpgv": 2 = this curve and these points (none / 1: the original's)
constexpr int SKILL_MAX = 99;
// experience for level L: STEP x (L-1) + K x ((L-1) / AT) ^ POW   (level 10: 1,352 · 30: 24,900 · 60: 238,000 · 99: 1,262,000)
constexpr double CURVE_STEP = 100, CURVE_K = 22000, CURVE_AT = 29, CURVE_POW = 3.32;
constexpr int TALENT_EVERY = 10;          // a talent point at each of these levels of a skill, and at SKILL_MAX
constexpr int PERK_EARLY = 15, PERK_MID = 45;   // our perk levels, between the original's 30 / 60 / 90
}

double progXpFor(int level);              // this curve (0 below level 2)
double progOldXpFor(int level);           // the original's table (data/magic.json "skillXp")
int progLevel(double xp);                 // 1..99 on this curve
int progOldLevel(double xp);              // 1..99 on the original's
double progConvertXp(double oldXp);       // the same level, the same share of the way to the next
int talentMilestones(int level);          // how many talent points a skill at `level` has given (0..10)
int skillTalentPoints(const Player& p);   // from all the skills
int legacyTalentPoints(const Player& p);  // an older save's: what it had spent past what the skills give now
// an older save (stats without "rpgv"): its skills and schools onto this curve, its learnt nodes kept. true: it was one
bool progressionMigrate(Player& p);
void progressionExtend(MagicData& d);     // our perks, added to the original's (called once the data is loaded)

} // namespace dq
