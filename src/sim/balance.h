// sim/balance.h — the fighting numbers in one place: what each attribute the gear brings (gems set in it, the bonuses it
// rolled, the tech fitted to the suit: sim/gear_stats.h) does and where it stops, how creature levels and elites scale,
// and what they drop. Progression is by gear: there are no character stats or skills. Tune here; the systems only call
// the helpers at the bottom. tools/test_balance.cpp checks the outcome stays sane (time to kill, time to die, nothing
// immune) for gear tier x gear level x creature level x elite.
#pragma once
#include "common/common.h"
#include <string>

namespace dq {
class Player;
class Entity;
struct ItemStack;

namespace bal {
// ---- the combat base numbers that the gear scales ----------------------------------------------------------------------
constexpr float STAMINA_MAX = 100, STAMINA_REGEN = 28, DODGE_COST = 30, DODGE_TIME = 0.40f;
constexpr float POSTURE_PER_DMG = 2.f;     // a blow's posture damage: its damage x this
constexpr float CRIT_MUL = 1.5f;
constexpr float CRIT_CHANCE_CAP = 0.5f;    // gems and rolls together
constexpr float CRIT_DAMAGE_CAP = 1.5f;    // extra crit multiplier from talents (1.5 -> at most 3.0)
constexpr float MOVE_FACTOR_MIN = 0.85f, MOVE_FACTOR_MAX = 1.25f;   // speed - load
constexpr float ATTACK_SPEED_CAP = 0.35f;  // attack speed from gems and rolls
constexpr float DRAW_SPEED_MIN = -0.4f, DRAW_SPEED_MAX = 0.6f;

// ---- the attributes gear brings (gems, rolled bonuses, tech) ----------------------------------------------------------------------
// value = flat x flatScale + pct, clamped to [lo, hi]. flatScale 0: the flat part is used elsewhere as it is (health, armour,
// mana, stamina, damage add their flat amount directly) and only the percentage is capped here.
struct TalentRule { const char* attr; float flatScale, lo, hi; const char* what; bool flag = false; bool amount = false; };   // flag: on (any amount) or off; amount: a plain number, not a share
inline constexpr TalentRule TALENTS[] = {
    {"damage", 0, -0.5f, 1.0f, "melee damage %"},
    {"health", 0, -0.5f, 1.0f, "max health %"},
    {"stamina", 0, -0.5f, 1.0f, "max stamina %"},
    {"crit_chance", 1, 0, CRIT_CHANCE_CAP, "crit chance"},
    {"crit_damage", 1, 0, CRIT_DAMAGE_CAP, "crit damage"},
    {"armor_pierce", 0.025f, 0, 0.5f, "share of a target's armour ignored (a flat point = 2.5%)"},
    {"arrow_damage", 0, -0.3f, 0.6f, "arrow damage"},
    {"arrow_speed", 0, -0.3f, 0.4f, "arrow speed"},
    {"draw_speed", 0, DRAW_SPEED_MIN, DRAW_SPEED_MAX, "bow draw speed"},
    {"attack_speed", 0.1f, -0.2f, ATTACK_SPEED_CAP, "melee attack speed (a flat point = 10%)"},
    {"posture_damage", 0.04f, 0, 0.6f, "posture damage (a flat point = 4%)"},
    {"dodge", 1, 0, 0.2f, "chance to evade a blow outright"},
    {"speed", 0, -0.1f, 0.15f, "movement speed"},
    {"weight", 0.0025f, -0.1f, 0.1f, "load: slows you and makes rolls cost more (negative = lighter; a flat point = 0.25%)"},
    {"step", 0.5f, 0, 0.5f, "step height in blocks (a flat point = half a block)"},
    {"stamina_regen", 0, -0.3f, 0.6f, "stamina regeneration"},
    {"knockback", 0.1f, 0, 0.6f, "knockback dealt (a flat point = 10%)"},
    {"knock_resist", 1, 0, 0.6f, "knockback resisted"},
    {"stun_armor", 0.02f, 0, 0.5f, "stagger resistance: shorter slows and chills, cheaper blocks (a flat point = 2%)"},
    {"cooldown", 0, 0, 0.4f, "spell cooldown reduction"},
    {"cast_time", 0, 0, 0.4f, "spell wind-up reduction"},
    {"overheal", 1, 0, 0.3f, "healing past full kept as a ward, up to this share of max health"},
    {"summon_damage", 0, 0, 0.5f, "summoned allies' damage"},
    {"luck", 0.05f, 0, 0.3f, "loot luck (a flat point = 5%)"},
    {"fishing", 0.1f, 0, 0.5f, "fishing luck (a flat point = 10%)"},
    // what a blow or arrow can carry besides the numbers above (sim/talent_fx.h)
    {"stealth", 0, 0, 0.6f, "sneaking: creatures notice you only this much nearer"},
    {"bleed_chance", 0, 0, 0.6f, "chance a blow or arrow that lands makes the foe bleed"},
    {"poison_chance", 0, 0, 0.6f, "chance a blow or arrow that lands poisons the foe"},
    {"slow_chance", 0, 0, 0.6f, "chance a blow or arrow that lands slows the foe"},
    {"burn_chance", 0, 0, 0.75f, "chance a blow or arrow that lands sets the foe alight"},
    {"loot_double", 0, 0, 0.5f, "chance a creature you kill drops its loot twice"},
    {"arrow_return", 0, 0, 0.6f, "chance an arrow you loose isn't used up"},
    {"multishot", 0, 0, 0.5f, "chance a second arrow flies with the first"},
    {"heal_received", 0, -0.5f, 0.5f, "healing received"},
    {"effect_duration", 0, 0, 0.6f, "how much longer good potion and spell effects last on you"},
    {"xp_gain", 0, 0, 0.5f, "experience gained"},
    {"damage_reduction", 0, -0.3f, 0.25f, "less harm taken from everything but the void"},
    {"jump", 0, 0, 0.15f, "jump strength"},
    {"use_move", 0, 0, 0.4f, "movement speed while drawing a bow or holding a shield up"},
    {"lifesteal", 0, 0, 0.15f, "share of the harm your blows and arrows deal that heals you"},
    {"rage", 0, 0, 0.6f, "melee damage as your health runs out (all of it at the last heart)"},
    {"venom_undead", 1, 0, 1, "your poison takes hold even on the undead", true},
    {"venom_lethal", 1, 0, 1, "your poison can kill (it doesn't stop at the last half heart)", true},
    // techniques that change how a fight goes
    {"execute", 0, 0, 0.5f, "melee damage against a foe on its last legs (under EXECUTE_BELOW of its health)"},
    {"first_strike", 0, 0, 0.5f, "damage of a blow or arrow against a foe that hasn't been hurt yet"},
    {"backstab", 0, 0, 0.5f, "melee and arrow damage while sneaking"},
    {"far_shot", 0, 0, 0.5f, "arrow damage from far off (FAR_SHOT_RANGE blocks or more)"},
    {"guard", 0, 0, 0.4f, "less of a blocked blow gets through your guard"},
    {"parry", 0, 0, 0.5f, "the moment for a parry lasts this much longer"},
    {"roll_cost", 0, 0, 0.4f, "a roll costs this much less stamina"},
    {"fall_soft", 0, 0, 0.75f, "less harm from falling"},
    {"regen", 0, 0, 1.0f, "your health comes back this much faster on its own"},
    {"kill_heal", 1, 0, 6, "health a hostile creature's death gives you", false, true},
    {"kill_stamina", 1, 0, 30, "stamina a hostile creature's death gives you", false, true},
    {"kill_mana", 1, 0, 10, "mana a hostile creature's death gives you", false, true},
    {"spell_crit", 0, 0, 0.4f, "chance a spell strikes SPELL_CRIT_MUL as hard"},
    {"spell_cost", 0, 0, 0.4f, "spells cost this much less mana"},
    {"mana_shield", 0, 0, 0.4f, "share of the harm you take that is paid in mana while you have it"},
    {"burden", 0, 0, 0.6f, "armour's burden counts this much less (sim/gear_model.h)"},
};
constexpr float FAR_SHOT_RANGE = 20;          // "far off": this many blocks or more
constexpr float EXECUTE_BELOW = 0.3f;        // "on its last legs": this share of its health or less
constexpr float SPELL_CRIT_MUL = 1.5f;
// the statuses a talent's blow leaves (bleed_chance ... burn_chance): how long each lasts
constexpr float HIT_BLEED_SECS = 4, HIT_BLEED_TICK = 1.0f;   // a heart's half each tick, through armour
constexpr float HIT_POISON_SECS = 6, HIT_SLOW_SECS = 3, HIT_BURN_SECS = 4;
constexpr float MULTISHOT_SPREAD = 0.06f;                    // the second arrow's angle off the first (radians)
constexpr float SNEAK_NOTICE_MIN = 2.5f;                     // however stealthy, a creature this near notices you

// ---- creature levels and elites ---------------------------------------------------------------------------------------------
constexpr float MOB_HP_PER_LEVEL = 0.08f, MOB_DMG_PER_LEVEL = 0.05f, MOB_XP_PER_LEVEL = 0.06f;
// past MOB_SOFT_LEVEL a level counts MOB_SOFT_SLOPE of one toward health, damage and posture (experience keeps the whole):
// a well-geared party reaches creature level 100 and more, and +5% damage a level unchecked outran every armour
constexpr int MOB_SOFT_LEVEL = 20; constexpr float MOB_SOFT_SLOPE = 0.4f;
constexpr float MOB_POSTURE_BASE = 40, MOB_POSTURE_PER_LEVEL = 2;
constexpr float ELITE_CHANCE = 1.f / 14, ELITE_HP = 1.6f, ELITE_DMG = 1.25f, ELITE_XP = 2.f, ELITE_POSTURE = 1.4f;
constexpr int ELITE_LEVELS = 3;
// what they drop (a player's kill): each entry's chance x (1 + level bonus + luck), and a chance of one more of it
constexpr float LOOT_CHANCE_PER_LEVEL = 0.03f, LOOT_CHANCE_MAX = 2.0f;   // a multiplier on each entry's chance, at most x2
constexpr float LOOT_EXTRA_PER_LEVEL = 0.015f, LOOT_EXTRA_MAX = 0.5f;    // chance of +1 of an entry that dropped
constexpr int ELITE_ROLLS = 2;                                          // an elite rolls its table twice
// a piece of gear: an elite's chance, and a high-level creature's (from level GEAR_FROM)
constexpr float ELITE_GEAR = 0.35f, ELITE_GEAR_PER_LEVEL = 0.005f, ELITE_GEAR_MAX = 0.6f;
constexpr int GEAR_FROM = 12; constexpr float GEAR_CHANCE_PER_LEVEL = 0.004f, GEAR_CHANCE_MAX = 0.12f;
constexpr int GEAR_LEVELS_PER_TIER = 6;                                  // copper 1-6, bronze 7-12, iron 13-18... (+1 tier for an elite)
inline constexpr const char* GEAR_TIERS[] = {"copper", "bronze", "iron", "steel", "mithril", "adamantite"};
inline constexpr const char* GEAR_PIECES[] = {"sword", "axe", "helmet", "chestplate", "leggings", "boots"};
constexpr float GEAR_WORN_MIN = 0.2f, GEAR_WORN_MAX = 0.6f;              // dropped gear comes this worn

// ---- progress: what the world gives and asks follows how far YOU have come, never how far from spawn you walk ----------------
// tier = (gear score / TIER_GEAR_PER + chapters done x TIER_PER_CHAPTER + bosses beaten x TIER_PER_BOSS) / TIER_DIV, at most TIER_MAX.
// Everything it feeds grows with log2(1 + tier), so the first steps matter most and it flattens out.
constexpr int TIER_GEAR_PER = 10; constexpr float TIER_PER_CHAPTER = 1.f, TIER_PER_BOSS = 2.f, TIER_DIV = 2.f; constexpr int TIER_MAX = 10;
// a structure chest, first opened: LOOT_TIER_ROLLS x log2(1+tier) more passes over its own table (a fraction is a chance), each
// entry's chance x (1 + LOOT_TIER_CHANCE x log2(1+tier)): the same kind of find, more of it and likelier the good ones
constexpr float LOOT_TIER_ROLLS = 0.3f, LOOT_TIER_CHANCE = 0.08f, LOOT_TIER_CHANCE_MAX = 1.4f;
// a creature's level band: + MOB_TIER_LEVELS x log2(1+tier) levels, at most MOB_TIER_MAX
constexpr float MOB_TIER_LEVELS = 1.f; constexpr int MOB_TIER_MAX = 4;

} // namespace bal

// ---- helpers (sim/balance.cpp) --------------------------------------------------------------------------------------------
float talent(const Player& p, const std::string& attr);   // the capped talent value (see TALENTS)
const bal::TalentRule* talentRule(const std::string& attr);
float critChance(const Player& p);
float critMultiplier(const Player& p);
float moveFactor(const Player& p);        // speed - load (gems, rolls)
float stepBonus(const Player& p);
float dodgeCost(const Player& p);
float dodgeTime(const Player& p);
float dodgeChance(const Player& p);
float attackSpeedFactor(const Player& p); // divide a swing's recovery by this
float drawSpeedFactor(const Player& p);   // the bow draws this much faster
float arrowDamageFactor(const Player& p);
float arrowSpeedFactor(const Player& p);
float armorPierce(const Player& p);
float postureFactor(const Player& p);
float staminaRegenFactor(const Player& p);
float knockbackFactor(const Player& p);
float knockResist(const Player& p);
float stunResist(const Player& p);
float cooldownFactor(const Player& p);    // multiply a cooldown by this
float castTimeFactor(const Player& p);
float overhealShare(const Player& p);
float summonDamageFactor(const Player& p);
float lootLuck(const Player& p);
float fishingLuck(const Player& p);
float noticeRange(const Player& p, float range);   // how far a creature notices `p` (sneaking: less, by stealth)
float healReceivedFactor(const Player& p);
float effectDurationFactor(const Player& p);       // good effects on you: their seconds x this
float xpGainFactor(const Player& p);
float damageTakenFactor(const Player& p);          // 1 - damage reduction
float jumpFactor(const Player& p);                 // the jump's speed x this
float useMoveFactor(const Player& p);              // drawing a bow / shield up: speed x this
float rageFactor(const Player& p);                 // melee damage x this (more as your health runs out)
float meleeTechniqueFactor(const Player& p, const Entity& foe);   // execute, first strike, backstab: a melee blow x this
float arrowTechniqueFactor(const Player& p, const Entity& foe, float dist);   // far shot, first strike, backstab: an arrow x this
float regenFactor(const Player& p);                // the wait between a health point coming back, divided by this

// creature levels
float mobEffLevel(int lvl);   // the level its health, damage and posture scale by (soft past MOB_SOFT_LEVEL)
float mobLevelHp(int lvl);
float mobLevelDmg(int lvl);
// what a creature's death adds to its drop table: rolls of the table, each entry's chance multiplier, the chance of one
// more of an entry that drops, and a chance at a piece of gear of a tier fitting its level
int progressTier(const Player& p);               // 0..TIER_MAX from chapters, bosses and the gear worn
float progressLootRolls(int tier);               // extra passes over a structure chest's table
float progressLootChance(int tier);              // multiplier on each entry's chance in those passes
int progressMobLevels(int tier);                 // levels added to a creature's band
struct MobLoot { int rolls = 1; float chanceMul = 1, extra = 0, gearChance = 0, twice = 0; int gearTier = 0, gearCap = 0; };   // twice: the chance of one more roll (loot_double)
MobLoot mobLoot(int level, bool elite, const Player* killer);
ItemStack mobGearRoll(const MobLoot& l, double r1, double r2, double r3);   // r* in [0,1): which piece, its tier, its wear
} // namespace dq
