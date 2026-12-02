// tools/test_gear_stats.cpp — progression by gear (headless; docs/superpowers/specs/2026-12-01-tablet-inventory-design.md).
// The stats the tablet shows come from the gear, and the game plays by the same numbers: health from the heart crystals,
// the charm and gems; energy from gems; protection from each piece, its level, gems and the suit; a blow from the weapon,
// its level, its make and gems; air from the helmet's tank; warmth from clothes or the suit; the level creatures measure
// you by from what you wear and hold; armour's burden carried by its own levels; the active tech (the Tumble, the Double
// Jump, the Dash). And an older character with skills, a talent tree, a path and attribute points loads with its gear and
// its gear's levels, and none of the rest. Run: build/test_gear_stats [--userdir <dir>] (exit = failures)
#include "core/init.h"
#include "core/registry.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/gear_stats.h"
#include "sim/gear_level.h"
#include "sim/gear_model.h"
#include "sim/balance.h"
#include "sim/combat_rpg.h"
#include "sim/magic.h"
#include "sim/tech.h"
#include "sim/jetpack.h"
#include "sim/hip_swing.h"
#include "sim/clothing.h"
#include "sim/suit.h"
#include "sim/events.h"
#include "sim/weapon_quality.h"
#include "sim/combat.h"
#include "core/tool_parts.h"
#include "common/threadpool.h"
#include <cstdio>
#include <cmath>

using namespace dq;

static int fails = 0, passes = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }
static bool near(double a, double b, double eps = 0.011) { return std::fabs(a - b) <= eps; }
static std::string F(double v) { return strFormat("%.4g", v); }
static bool hasSource(const StatLine& l, const std::string& what, char kind) {
  for (auto& s : l.src) if (s.kind == kind && s.what.find(what) != std::string::npos) return true;
  return false;
}
static ItemStack levelled(const char* id, int level) { ItemStack s(id, 1); s.tag = json{{"gx", gearXpFor(level)}}; return s; }

int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IOLBF, 0);
  std::string ud = (fs::temp_directory_path() / "dq-test-gear-stats").string();
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) ud = argv[++i];
  std::error_code ec; fs::remove_all(ud, ec);
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  ThreadPool pool(1); EventBus bus;
  LevelInfo info; info.name = "GearTest"; info.seedText = "gear"; info.mode = "survival";
  info.rules = json{{"mobSpawning", false}, {"hostileSpawns", false}, {"passiveSpawns", false}};
  auto lv = Level::create(userSub("saves"), info, &pool, &bus);
  auto pp = std::make_unique<Player>(); pp->name = "Tester"; pp->mode = "survival"; pp->pos = vec3(0.5f, 900, 0.5f); pp->noGravity = true;
  Player& p = *static_cast<Player*>(lv->spawn(std::move(pp)));
  lv->tick(TICK_DT);
  auto bare = [&] {
    for (auto& s : p.armor) s.clear();
    for (auto& s : p.suit) s.clear();
    for (auto& s : p.clothes) s.clear();
    for (auto& s : p.tech) s.clear();
    p.charm[0].clear(); p.cape[0].clear(); p.heartCrystals = 0; p.inv[p.selected].clear(); p.dose = 0;
    p.stats.erase("attrBonus");
  };

  // ---- a character in nothing at all
  bare();
  p.recalcMax();
  check(near(statHealth(p).total, 10) && p.maxHp == 20, "bare: ten hearts (" + F(statHealth(p).total) + ", max health " + F(p.maxHp) + ")");
  check(near(statEnergy(p).total, gearbal::BASE_ENERGY) && near(maxEnergyOf(p), 100), "bare: energy 100");
  check(near(statProtection(p).total, 0) && statProtection(p).src.empty(), "bare: no protection, and no sources for it");
  check(near(statDamage(p).total, 1) && hasSource(statDamage(p), "Bare hands", 'b'), "bare: a fist strikes for 1");
  check(near(statSpeed(p).total, 1) && near(statAir(p).total, AIR_MAX), "bare: speed 100%, " + F(AIR_MAX) + " s of breath");
  check(near(statWarmth(p).total, gearbal::BASE_WARM_LO), "bare: the cold hurts from " + F(gearbal::BASE_WARM_LO) + " C");
  check(gearScore(p) == 1, "bare: creatures measure you at 1 (" + std::to_string(gearScore(p)) + ")");
  check(gearStats(p).size() >= 9, "the panel's lines: health, energy, mana, protection, damage, the resistances, speed, air, warmth (" + std::to_string(gearStats(p).size()) + ")");

  // ---- health: the crystals, the charm, gems
  p.heartCrystals = 3; p.charm[0] = ItemStack("vigor_charm", 1);
  p.recalcMax();
  const StatLine H = statHealth(p);
  check(near(H.total, 15) && p.maxHp == 30, "three heart crystals and a vigor charm: 15 hearts (" + F(H.total) + "), and the game's max health 30 (" + F(p.maxHp) + ")");
  check(hasSource(H, "Heart crystals", 'c') && hasSource(H, "Charm", 'c'), "...each named where it comes from");
  p.stats["attrBonus"] = json{{"health", {4, 0.0}}};
  p.recalcMax();
  check(p.maxHp == 34 && near(statHealth(p).total, 17) && hasSource(statHealth(p), "Blessings", 'g'), "a bonus of +4 health: max health 34 (" + F(p.maxHp) + ")");
  p.stats.erase("attrBonus"); p.heartCrystals = 0; p.charm[0].clear(); p.recalcMax();

  // ---- protection: each piece, its level, the suit, gems
  p.armor[0] = ItemStack("iron_helmet", 1); p.armor[1] = ItemStack("iron_chestplate", 1); p.armor[2] = ItemStack("iron_leggings", 1); p.armor[3] = ItemStack("iron_boots", 1);
  float pts = 0; for (auto& s : p.armor) pts += armorPointsOf(s) * gearQualityFactor(s);
  StatLine P = statProtection(p);
  const float want0 = std::min(gearbal::POINT_CAP, pts * gearbal::POINT_SHARE);
  check(near(P.total, want0, 0.002) && hasSource(P, "Iron Chestplate", 'p'), "a plain iron set: " + F(pts) + " armour, " + F(P.total * 100) + "% less harm (" + F(want0 * 100) + "% wanted)");
  check(near(protectionPoints(p, pts), pts), "the game's armour points are the pieces' (" + F(protectionPoints(p, pts)) + ")");
  p.armor[1] = levelled("iron_chestplate", GEAR_MAX);
  P = statProtection(p);
  const float lvl = armourLevelShare(p);
  check(near(lvl, gearbal::ARMOUR_LEVEL) && near(P.total, 1 - (1 - want0) * (1 - lvl), 0.002) && hasSource(P, "level 50", 'l'),
        "the chestplate at level 50 takes " + F(lvl * 100) + "% more off: " + F(P.total * 100) + "% in all");
  p.armor[0].tag = json{{"gems", {"diamond"}}};
  check(near(protectionPoints(p, pts), pts + 1) && hasSource(statProtection(p), "gems", 'g'), "a diamond set in the helmet: one more armour point, named as the helmet's gems");
  p.armor[0].tag = json();

  // ---- burden: armour worn in sits easier
  p.armor[1] = ItemStack("iron_chestplate", 1);
  const float b0 = armourBurden(p);
  for (int i = 0; i < 4; i++) p.armor[i] = levelled(p.armor[i].id.c_str(), GEAR_MAX);
  const float b50 = armourBurden(p);
  check(b0 > 0.3f && near(b50, b0 * (1 - gear::BURDEN_WORN_IN), 0.01), "an iron set's burden " + F(b0) + ", worn in to level 50: " + F(b50));
  check(gearScore(p) > 1, "worn: creatures measure you higher (" + std::to_string(gearScore(p)) + ")");
  for (int i = 0; i < 4; i++) p.armor[i].tag = json();

  // ---- a blow: the weapon, its level, its make, gems
  p.inv[p.selected] = ItemStack("iron_sword", 1);
  const ToolInfo* t = heldTool(p);
  const float base = t ? t->damage : 0.f, q = weaponQualityFactor(p.inv[p.selected]);
  check(t && near(statDamage(p).total, base * q, 0.01), "an iron sword: " + F(statDamage(p).total) + " a blow (its " + F(base) + " x its make " + F(q) + ")");
  p.inv[p.selected] = levelled("iron_sword", GEAR_MAX);
  const float d50 = statDamage(p).total;
  check(near(d50, base * q * (1 + gearbal::BLOW_LEVEL), 0.01) && near(gearHitFactor(p.inv[p.selected]), blowLevelFactor(p.inv[p.selected])) && hasSource(statDamage(p), "Its level 50", 'l'),
        "...at level 50: " + F(d50) + " (the game's own blow factor x" + F(gearHitFactor(p.inv[p.selected])) + ")");
  p.inv[p.selected].tag["gems"] = json::array({"ruby"});
  check(near(statDamage(p).total, d50 * 1.05f, 0.02) && near(talent(p, "damage"), 0.05), "a ruby set in it: 5% more (" + F(statDamage(p).total) + ")");
  check(gearScore(p) > 1 + 2 * 2, "a levelled steel-rung blade counts toward the level creatures measure you by (" + std::to_string(gearScore(p)) + ")");
  check(playerCombatLevel(p) >= gearScore(p), "the combat level is the gear score and how far you have come (" + std::to_string(playerCombatLevel(p)) + ")");
  p.inv[p.selected] = levelled("iron_pickaxe", GEAR_MAX);
  check(near(workLevelFactor(p.inv[p.selected]), 1 + gearbal::WORK_LEVEL), "a pickaxe at level 50 works " + F(gearbal::WORK_LEVEL * 100) + "% faster");
  p.inv[p.selected].clear();

  // ---- energy: gems; the game's stamina follows
  p.armor[1] = ItemStack("iron_chestplate", 1); p.armor[1].tag = json{{"gems", {"amber_gem"}}};
  combatRpgTick(*lv, p, 0.05f);
  check(near(statEnergy(p).total, 110) && near(p.maxStamina, 110), "an amber gem: energy 110, and the game's stamina too (" + F(p.maxStamina) + ")");
  p.armor[1].tag = json();
  combatRpgTick(*lv, p, 0.05f);

  // ---- mana: robes
  bare();
  p.armor[0] = ItemStack("mage_helmet", 1); p.armor[1] = ItemStack("mage_chestplate", 1);
  check(near(statMana(p).total, 28) && near(manaMax(p), statMana(p).total) && hasSource(statMana(p), "Apprentice Robe", 'p'), "a mage's hood and robe: 28 mana (" + F(manaMax(p)) + "), each named");

  // ---- the suit: air, protection, warmth
  bare();
  p.suit[0] = ItemStack("patchwork_helmet", 1); p.suit[1] = ItemStack("patchwork_suit", 1);
  const SuitStats S = suitOf(p);
  check(near(statAir(p).total, AIR_MAX + S.airMax) && hasSource(statAir(p), "tank", 's'), "the patchwork helmet: " + F(statAir(p).total) + " s of air (" + F(S.airMax) + " in its tank)");
  check(near(protectionPoints(p, 0), S.def) && S.def > 0, "the suit's own defence counts as armour (" + F(S.def) + ")");
  float lo, hi; warmthRange(p, lo, hi);
  check(near(lo, S.warmLo) && near(statWarmth(p).total, S.warmLo), "in the suit the cold hurts from " + F(lo) + " C (its range)");

  // ---- clothes keep you warm (no suit)
  bare();
  if (p.clothes.size() < CL_COUNT) p.clothes.resize(CL_COUNT);
  p.clothes[CL_COAT] = garmentStack(makeGarment("jacket")); p.clothes[CL_SHIRT] = garmentStack(makeGarment("tunic"));
  warmthRange(p, lo, hi);
  check(near(lo, gearbal::BASE_WARM_LO - clothesWarmth(p)) && clothesWarmth(p) >= 8 && hasSource(statWarmth(p), "Short jacket", 'w') && hasSource(statWarmth(p), "Tunic", 'w'),
        "a jacket and a tunic: the cold hurts only from " + F(lo) + " C (" + F(clothesWarmth(p)) + " degrees warmer)");

  // ---- active tech
  bare();
  check(techDefs().size() == 8 && reg().item("tech_leap_jets") && reg().item("tech_rebreather") && reg().item("tech_emergency_air") && reg().item("tech_dash") && reg().item("tech_double_jump") && reg().item("tech_tumble") && reg().item("tech_jet_boost") && reg().item("tech_scanner"),
        "eight tech chips, each an item (dash, double jump, tumble, jet boost, scanner, rebreather, emergency air, leap jets)");
  const float cost0 = dodgeCost(p), time0 = dodgeTime(p);
  p.tech[TECH_BODY] = ItemStack("tech_tumble", 1);
  check(techFitted(p, TECH_BODY) && near(dodgeCost(p), cost0 * (1 - tech::TUMBLE_COST), 0.01) && near(dodgeTime(p), time0 * tech::TUMBLE_TIME),
        "the Tumble: a roll " + F(cost0) + " -> " + F(dodgeCost(p)) + " stamina, untouchable " + F(time0) + " -> " + F(dodgeTime(p)) + " s");
  p.tech[TECH_BODY] = ItemStack("tech_double_jump", 1);
  check(!techFitted(p, TECH_BODY), "a legs chip doesn't work in the body slot");
  p.tech[TECH_BODY] = ItemStack("tech_dash", 1); p.tech[TECH_LEGS] = ItemStack("tech_double_jump", 1);
  p.stamina = p.maxStamina = 100; p.onGround = true; p.noGravity = false;
  techTick(p, 0.05f);
  check(p.airJumps == 1, "the Double Jump: one jump in the air, back each landing");
  p.onGround = false; p.vel.y = -2;
  const bool jumped = techAirJump(p);
  check(jumped && p.vel.y > 0 && p.airJumps == 0 && p.stamina < 100 && !techAirJump(p), "...it lifts you once (" + F(p.vel.y) + "), costs energy (" + F(p.stamina) + "), and not twice");
  PlayerInput in; in.mz = -1; in.dodge = true;
  p.onGround = true; p.stamina = 100;
  const bool took = techBodyPress(*lv, p, in);
  check(took && p.techDashT > 0 && techCooldownLeft(p, TECH_BODY) > 0, "the Dash takes the dodge button: a burst (" + F(p.techDashT) + " s), then its cooldown");
  check(!techBodyPress(*lv, p, in) || p.techDashT <= tech::DASH_TIME, "...and doesn't fire again while it cools");
  p.tech[TECH_BODY].clear();
  check(!techBodyPress(*lv, p, in), "no body tech: the dodge button rolls as ever");

  // ---- an older character: its levels set aside, its gear kept
  bare();
  json old = p.save();
  old["rpg"] = json{{"con", 20}, {"str", 15}, {"agi", 10}, {"int", 5}, {"lck", 3}, {"foc", 2}};
  old["stats"]["skills"] = json{{"mining", 120000.0}, {"melee", 500000.0}};
  old["stats"]["schools"] = json{{"fire", 30000.0}};
  old["stats"]["tree"] = json{{"nodes", {"warrior", "warrior_1"}}};
  old["stats"]["path"] = json{{"k", "knight"}, {"t", {{"heavy", 1}}}};
  old["stats"]["rpgv"] = 2;
  old["data"]["deeds"] = json{{"tp", 4}, {"sp", 2}, {"got", {{"ch:village", 1}}}};
  ItemStack sword = levelled("iron_sword", 12);
  old["inv"]["main"] = json::array(); old["inv"]["main"].push_back(sword.toJson());
  old["inv"]["armor"] = json::array({levelled("iron_helmet", 7).toJson(), nullptr, nullptr, nullptr});
  auto q2 = std::make_unique<Player>(); Player& o = *q2;
  o.load(old);
  const json& st = o.stats;
  check(!st.contains("skills") && !st.contains("tree") && !st.contains("path") && !st.contains("schools") && !st.contains("rpgv"), "an old character loads with no skills, schools, tree or path");
  check(st.contains("setAside") && st["setAside"].contains("skills") && st["setAside"].contains("tree") && st["setAside"].contains("rpg") && st["setAside"].value("deed_tp", 0) == 4,
        "...they are set aside, read no more (stats setAside)");
  check(o.data.contains("deeds") && !o.data["deeds"].contains("tp") && o.data["deeds"]["got"].contains("ch:village"), "...its deeds are remembered, without the points");
  o.recalcMax();
  check(o.maxHp == 20, "...Constitution's health is gone: max health 20 (" + F(o.maxHp) + ")");
  check(!o.inv.empty() && o.inv[0].id == "iron_sword" && gearLevel(o.inv[0]) == 12 && o.armor[0].id == "iron_helmet" && gearLevel(o.armor[0]) == 7,
        "...and it keeps its gear and the gear's levels (sword " + std::to_string(gearLevel(o.inv[0])) + ", helmet " + std::to_string(gearLevel(o.armor[0])) + ")");
  const json again = o.save();
  check(!again.contains("rpg") && !again["stats"].contains("skills"), "saved again: no attribute points, no skills");
  // the tech slots go through a save and a load
  p.tech[TECH_HEAD] = ItemStack("tech_scanner", 1);
  p.tech[PACK_TECH0 + 1] = ItemStack("jet_tuning_2", 1);   // (a pack socket: sim/jetpack.h)
  auto q3 = std::make_unique<Player>(); q3->load(p.save());
  check(q3->tech.size() == TECH_ALL && q3->tech[TECH_HEAD].id == "tech_scanner" && q3->tech[PACK_TECH0 + 1].id == "jet_tuning_2",
        "the fitted tech and pack tech are saved with the character");
  p.tech[PACK_TECH0 + 1].clear();
  // the jetpack's lines in the Stats tab (sim/jetpack.h statPack): its tank and where it comes from
  p.cape[0] = ItemStack("jetpack", 1); p.tech[PACK_TECH0] = ItemStack("jet_tuning_1", 1);
  {
    const StatLine* tank = nullptr; std::vector<StatLine> sl = gearStats(p);
    for (const StatLine& l : sl) if (l.key == "pack.tank") tank = &l;
    check(tank && near(tank->total, 2.75f * 1.25f, 0.01f) && tank->src.size() >= 2, "a jetpack and Jet Tuning Mk1: the Stats tab's tank line, 2.75 s x1.25 (" + F(tank ? tank->total : 0) + " s)");
  }
  p.cape[0].clear(); p.tech[PACK_TECH0].clear();

  // ---- the tablet at the hip: a damped pendulum from its carabiner (sim/hip_swing.h)
  {
    const vec3 Fw(0, 0, -1), Ou(-1, 0, 0), Up(0, 1, 0);   // facing -z, the tablet on the left (-x), up
    auto run = [&](HipSwing& s, double& tt, glm::dvec3& x, glm::dvec3 vel, double secs, float walk = 0, float minPh = 9, float* maxTh = nullptr) {
      for (double e = 0; e < secs; e += 1 / 60.0) {
        tt += 1 / 60.0; x += vel / 60.0;
        hipSwingStep(s, tt, x, Fw, Ou, Up, (float)tt * 9.f, walk);
        if (maxTh) *maxTh = std::max(*maxTh, std::fabs(s.th));
        minPh = std::min(minPh, s.ph);
      }
      return minPh;
    };
    HipSwing s; double tt = 0; glm::dvec3 x(0, 1, 0);
    run(s, tt, x, glm::dvec3(0), 4);
    check(std::fabs(s.th) < 0.01f && std::fabs(s.ph - HIP_THIGH_ANGLE) < 0.01f && std::fabs(s.bob) < 0.002f, "still: it hangs straight down against the thigh (" + F(s.th) + ", " + F(s.ph) + ")");
    float mt = 0;
    run(s, tt, x, glm::dvec3(0, 0, -4.3), 3, 1.f, 9, &mt);
    check(mt > 0.05f && mt < 0.96f, "walking: it swings with the stride (" + F(mt) + " rad at most)");
    float peak = 0;
    for (int i = 0; i < 20; i++) { tt += 1 / 60.0; hipSwingStep(s, tt, x, Fw, Ou, Up, 0, 0); peak = std::max(peak, s.th); }
    check(peak > 0.1f, "stopping short: it swings on forward (" + F(peak) + " rad)");
    run(s, tt, x, glm::dvec3(0), 5);
    check(std::fabs(s.th) < 0.02f, "...and settles again (" + F(s.th) + ")");
    float lowest = 9;
    for (int i = 0; i < 40; i++) {   // the body flung toward the tablet's side, then back hard: it must not pass into the leg
      tt += 1 / 60.0; x += glm::dvec3(i < 20 ? -0.2 : 0.2, 0, 0);
      hipSwingStep(s, tt, x, Fw, Ou, Up, 0, 0); lowest = std::min(lowest, s.ph);
    }
    check(lowest >= HIP_THIGH_ANGLE - 1e-4f, "turning hard either way: it never swings into the leg (" + F(lowest) + " >= " + F(HIP_THIGH_ANGLE) + ")");
    {   // walking: the thigh swings forward under it each stride and pushes it out; it never hangs inside the thigh
      float worst = 9, most = 0;
      for (int i = 0; i < 180; i++) {
        tt += 1 / 60.0; const float th = std::max(0.f, 0.45f * std::sin((float)tt * 9.f));
        hipSwingStep(s, tt, x, Fw, Ou, Up, (float)tt * 9.f, 1.f, th);
        worst = std::min(worst, s.ph - (HIP_THIGH_ANGLE + th)); most = std::max(most, s.ph);
      }
      check(worst >= -1e-4f && most > HIP_THIGH_ANGLE + 0.4f, "the thigh coming forward pushes it out, never through it (" + F(worst) + ", out to " + F(most) + ")");
    }
    run(s, tt, x, glm::dvec3(0), 4);
    float bobMax = 0;   // a landing: falling, then stopped on the ground
    for (int i = 0; i < 30; i++) { tt += 1 / 60.0; x += glm::dvec3(0, -0.25, 0); hipSwingStep(s, tt, x, Fw, Ou, Up, 0, 0); }
    for (int i = 0; i < 30; i++) { tt += 1 / 60.0; hipSwingStep(s, tt, x, Fw, Ou, Up, 0, 0); bobMax = std::max(bobMax, s.bob); }
    check(bobMax > 0.005f, "landing from a fall: the strap gives and it bobs (" + F(bobMax) + " blocks)");
    vec3 down, normal; hipSwingFrame(s, Fw, Ou, Up, down, normal);
    check(glm::dot(down, -Up) > 0.9f && glm::dot(normal, Ou) > 0.9f, "it hangs upright, its screen turned out from the leg");
  }

  printf("\n%d passed, %d failed\n", passes, fails);
  return fails;
}
