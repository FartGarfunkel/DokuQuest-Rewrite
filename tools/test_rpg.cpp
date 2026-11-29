// tools/test_rpg.cpp — the re-paced road, the longer trees and the gear model (headless; the design:
// docs/superpowers/specs/2026-11-29-rpg-overhaul-design.md). The curve and an older save's move onto it; where talent
// points come from; the trees' rules (capstones opening as a tree fills, a second tree late, every node reachable and
// every bonus one the game reads); every perk of ours at 15 and 45 doing what it says; every new talent attribute
// applying and stopping at its cap; one ladder for tools, weapons, armour and staffs; armour's burden on spells and
// stamina; attunement; and all of it through a save and a load. The pace itself: tools/test_pace.cpp.
// Run: build/test_rpg [--userdir <dir>] (exit = failures)
#include "core/init.h"
#include "core/registry.h"
#include "core/tool_parts.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/skills.h"
#include "sim/skilltree.h"
#include "sim/progression.h"
#include "sim/gear_model.h"
#include "sim/balance.h"
#include "sim/talent_fx.h"
#include "sim/combat_rpg.h"
#include "sim/rpg.h"
#include "sim/deeds.h"
#include "sim/magic.h"
#include "sim/effects.h"
#include "sim/creature.h"
#include "sim/events.h"
#include "common/threadpool.h"
#include <cstdio>
#include <cmath>
#include <set>
#include <queue>

using namespace dq;

static int fails = 0, passes = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }
static bool near(double a, double b, double eps = 0.011) { return std::fabs(a - b) <= eps; }
static std::string F(double v) { return strFormat("%.3g", v); }
struct QuietFx : LevelFx {
  std::vector<std::string> msgs;
  void message(u32, const std::string& t, const std::string&) override { msgs.push_back(t); }
  bool heard(const std::string& s) const { for (auto& m : msgs) if (m.find(s) != std::string::npos) return true; return false; }
};

int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IOLBF, 0);
  std::string ud = (fs::temp_directory_path() / "dq-test-rpg").string();
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) ud = argv[++i];
  std::error_code ec; fs::remove_all(ud, ec);
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  ThreadPool pool(1); EventBus bus;
  LevelInfo info; info.name = "RpgTest"; info.seedText = "rpg"; info.mode = "survival";
  info.rules = json{{"mobSpawning", false}, {"hostileSpawns", false}, {"passiveSpawns", false}};
  auto lv = Level::create(userSub("saves"), info, &pool, &bus);
  QuietFx fx; lv->fx = &fx;
  auto pp = std::make_unique<Player>(); pp->name = "Tester"; pp->mode = "survival"; pp->pos = vec3(0.5f, 900, 0.5f); pp->noGravity = true;
  Player& p = *static_cast<Player*>(lv->spawn(std::move(pp)));
  lv->tick(TICK_DT);
  const MagicData& md = magicData();

  auto setSkill = [&](const char* k, int L) { json sk = p.stats.value("skills", json::object()); sk[k] = skillXpFor(L); p.stats["skills"] = sk; };
  auto allSkills = [&](int L) { json sk = json::object(); for (auto& d : md.skills) sk[d.key] = skillXpFor(L); p.stats["skills"] = sk; };
  auto bonus = [&](json a) { p.stats["attrBonus"] = a; };
  auto bare = [&] { for (auto& s : p.armor) s.clear(); for (auto& s : p.inv) s.clear(); p.selected = 0; p.sneaking = false; p.vel = vec3(0); };
  auto wear = [&](const std::string& mat) { p.armor[0] = ItemStack(mat + "_helmet", 1); p.armor[1] = ItemStack(mat + "_chestplate", 1); p.armor[2] = ItemStack(mat + "_leggings", 1); p.armor[3] = ItemStack(mat + "_boots", 1); };
  auto sweep = [&] { for (auto& e : lv->entities()) if (!e->isPlayer()) e->removed = true; lv->tick(TICK_DT); };
  auto dropped = [&](const std::string& id) { int n = 0; for (auto& e : lv->entities()) if (!e->removed && e->type == "item" && e->data.contains("stack") && e->data["stack"].value("id", "") == id) n += e->data["stack"].value("n", 1); return n; };
  auto held = [&](const std::string& id) { int n = 0; for (auto& s : p.inv) if (s.id == id) n += s.n; return n; };
  auto block = [&](const char* k) -> const BlockDef& { return reg().block(reg().blockId(k)); };
  auto rate = [&](std::function<bool()> f, int n = 4000) { int c = 0; for (int i = 0; i < n; i++) if (f()) c++; return c / (double)n; };

  // ------------------------------------------------------------------------------------------------------------------------
  printf("[the curve, and an older save's move onto it]\n");
  {
    check(progOldXpFor(2) == 83 && progOldXpFor(50) == 101333, "the original's table is still there to convert from (83, 101,333)");
    check(progLevel(progConvertXp(83)) == 2 && progLevel(progConvertXp(101333)) == 50 && progLevel(progConvertXp(13034431)) == 99 && progConvertXp(0) == 0, "old experience lands on the same level: 2, 50, 99");
    bool same = true; for (int L = 1; L <= 99; L++) if (progLevel(progConvertXp(progOldXpFor(L))) != L || (L > 1 && progLevel(progConvertXp(progOldXpFor(L) - 1)) != L - 1)) same = false;
    check(same, "...for every level, to the point");
    const double halfOld = (progOldXpFor(40) + progOldXpFor(41)) / 2, halfNew = (progXpFor(40) + progXpFor(41)) / 2;
    check(std::fabs(progConvertXp(halfOld) - halfNew) < 2, "...and the same share of the way to the next (half of 40 -> " + F(progConvertXp(halfOld)) + ")");
    // a save from before
    Player old;
    old.stats["skills"] = {{"mining", 101333}, {"melee", 13363}, {"magic", 4470}, {"fishing", 90}};
    old.stats["schools"] = {{"fire", 4470}};
    old.stats["tree"] = {{"nodes", json::array({"warrior", "w_might1", "w_might2", "w_might3", "w_might4", "w_might5", "w_might6", "w_guard1", "w_guard2", "w_guard3", "w_guard4", "w_guard5",
                                                 "w_wound1", "w_wound2", "w_wound3", "w_wound4", "w_wound5", "warrior_159"})}};
    json j = old.save(); j["stats"].erase("rpgv");
    Player q; q.load(j);
    check(skillLv(q, "mining") == 50 && skillLv(q, "melee") == 30 && skillLv(q, "magic") == 20 && skillLv(q, "fishing") == 2 && schoolLv(q, "fire") == 20,
          "an older save keeps its levels: Mining " + std::to_string(skillLv(q, "mining")) + ", Melee " + std::to_string(skillLv(q, "melee")) + ", Magic " + std::to_string(skillLv(q, "magic")) + ", Fire " + std::to_string(schoolLv(q, "fire")));
    check(q.stats.value("rpgv", 0) == prog::RPG_VERSION, "...and is marked as moved");
    check(treeHas(q, "w_might6") && treeHas(q, "w_wound5") && !treeHas(q, "warrior_159") && treePointsSpent(q) == 17, "what it learnt stays learnt (17 nodes; an id the trees no longer have is dropped)");
    check(legacyTalentPoints(q) == 17 - (5 + 3 + 2) && treePointsSpent(q) == treePointsEarned(q), "the points those cost past what its skills give now are its own: " + std::to_string(legacyTalentPoints(q)) + " legacy");
    json sk1 = q.stats["skills"];
    json j2 = q.save(); Player r; r.load(j2);
    check(r.stats["skills"] == sk1 && legacyTalentPoints(r) == legacyTalentPoints(q) && treePointsSpent(r) == 17, "saved and loaded again: nothing moves a second time");
    { json sk = r.stats["skills"]; sk["melee"] = skillXpFor(40); r.stats["skills"] = sk; }
    check(treePointsEarned(r) == treePointsEarned(q) + 1, "it goes on earning at the new pace: Melee 40 is one more point");
    treeReset(r);
    check(treePointsSpent(r) == 0 && legacyTalentPoints(r) == legacyTalentPoints(q), "starting the tree over gives the legacy points back with the rest");
    Player fresh; json jf = fresh.save(); Player f2; f2.load(jf);
    check(fresh.stats.value("rpgv", 0) == prog::RPG_VERSION && f2.stats.value("rpgv", 0) == prog::RPG_VERSION && treePointsEarned(f2) == 0 && statPointsEarned(f2) == 0, "a new character is on the new road from the start, with nothing to spend");
  }

  printf("[talent points: every tenth level of every skill]\n");
  {
    allSkills(1); p.stats.erase("tree"); p.data.erase("deeds");
    check(treePointsEarned(p) == 0, "level 1 in everything: none");
    setSkill("mining", 9); check(treePointsEarned(p) == 0, "Mining 9: none yet");
    setSkill("mining", 10); check(treePointsEarned(p) == 1, "Mining 10: one");
    setSkill("mining", 59); setSkill("fishing", 20); check(treePointsEarned(p) == 5 + 2, "Mining 59 and Fishing 20: seven");
    setSkill("mining", 98); check(talentMilestones(98) == 9 && talentMilestones(99) == 10, "ninety-eight is nine, ninety-nine is ten");
    allSkills(99); check(treePointsEarned(p) == 140, "everything at 99: 140");
    int nodes = 0; for (auto& t : skillTrees()) nodes += (int)t.nodes.size();
    check(nodes == 160 && treePointsEarned(p) < nodes, "the four trees hold 160 nodes: the skills alone never buy them all");
    deedGrant(*lv, p, "test:deed", 2, 0, "A test");
    check(treePointsEarned(p) == 142, "deeds come on top");
    p.data.erase("deeds");
    allSkills(1); fx.msgs.clear();
    skillGain(*lv, p, "melee", skillXpFor(10));
    check(fx.heard("Melee 10: a talent point to spend"), "the tenth level says so");
    fx.msgs.clear(); skillGain(*lv, p, "melee", skillXpFor(15) - skillXpFor(10));
    check(fx.heard("Perk: Follow Through") && !fx.heard("talent point"), "the fifteenth names its perk, and no point");
  }

  printf("[the trees: rules]\n");
  {
    allSkills(99); p.stats.erase("tree"); p.stats.erase("path"); p.stats.erase("attrBonus");
    const SkillTree* W = nullptr; const SkillTree* R = nullptr;
    for (auto& t : skillTrees()) { if (t.key == "warrior") W = &t; if (t.key == "ranger") R = &t; }
    check(skillTrees().size() == 4 && W && R, "four trees");
    auto learn = [&](std::initializer_list<const char*> ids) { bool ok = true; for (const char* id : ids) ok &= treeLearn(p, "warrior", id); return ok; };
    auto why = [&](const SkillTree& t, const char* id) { return treeWhyNot(p, t, t.nodes[t.find(id)]); };
    check(learn({"warrior", "w_might1", "w_might2", "w_might3", "w_might4", "w_might5", "w_might6"}), "an arm to its capstone: seven nodes");
    check(learn({"w_might7"}) && !treeLearn(p, "warrior", "w_guard7"), "the mastery road runs on past the capstone you took, and only that one");
    check(learn({"w_guard1", "w_guard2", "w_guard3", "w_guard4", "w_guard5"}), "another arm, up to its capstone");
    check(why(*W, "w_guard6").find("20") != std::string::npos && !treeLearn(p, "warrior", "w_guard6"), "a second capstone waits for 20 of the tree: \"" + why(*W, "w_guard6") + "\"");
    check(why(*R, "ranger_1").find("24") != std::string::npos, "another tree waits for 24: \"" + why(*R, "ranger_1") + "\"");
    check(learn({"w_might_s1", "w_might_s2", "w_might_s3", "w_guard_s1", "w_guard_s2", "w_guard_s3", "w_might8"}) && treeLearntIn(p, *W) == 20, "sprigs off the arms: twenty learnt");
    check(learn({"w_guard6"}), "now the second capstone opens");
    check(learn({"w_wound1", "w_wound2", "w_wound3", "w_wound4", "w_wound5"}) && !treeLearn(p, "warrior", "w_wound6") && why(*W, "w_wound6").find("32") != std::string::npos, "the third waits for 32");
    check(treeLearntIn(p, *W) == 26 && treeLearn(p, "ranger", "ranger_1") && treeLearn(p, "ranger", "r_shot1"), "with 24 of the Knight's learnt, the Ranger's tree may be begun");
    check(learn({"w_might9", "w_might10", "w_guard7", "w_guard8", "w_guard9", "w_guard10"}) && treeLearntIn(p, *W) == 32 && learn({"w_wound6"}), "at 32 the last capstone");
    bool all = true;
    for (const TreeNode& n : W->nodes) if (!treeHas(p, n.id)) all &= treeLearn(p, "warrior", n.id) || [&] { for (int pass = 0; pass < 8; pass++) for (const TreeNode& m : W->nodes) if (!treeHas(p, m.id)) treeLearn(p, "warrior", m.id); return treeHas(p, n.id); }();
    check(all && treeLearntIn(p, *W) == 40, "and in the end the whole tree: forty");
    treeReset(p);
    // every tree: reachable, known bonuses, names of its own
    std::set<std::string> direct = {"health", "damage", "armor", "mana", "mana_regen", "stamina", "spell_power", "spell_resist"};
    std::set<std::string> taken;
    for (auto& [k, v] : md.perks) for (auto& pk : v) taken.insert(pk.name);
    for (auto& [k, v] : md.paths.items()) if (v.contains("tiers")) for (auto& tier : v["tiers"]) for (auto& t : tier) taken.insert(t[1].get<std::string>());
    bool reach = true, known = true, own = true, shape = true; std::string bad;
    for (const SkillTree& t : skillTrees()) {
      std::set<std::string> seen; std::queue<std::string> q;
      for (auto& n : t.nodes) if (n.start) { seen.insert(n.id); q.push(n.id); }
      while (!q.empty()) { const TreeNode& n = t.nodes[t.find(q.front())]; q.pop(); for (auto& l : n.links) if (t.find(l) >= 0 && seen.insert(l).second) q.push(l); }
      if (seen.size() != t.nodes.size()) { reach = false; bad += " unreachable in " + t.key; }
      int keys = 0, mast = 0;
      for (const TreeNode& n : t.nodes) {
        for (auto& tg : n.tags) { if (tg == "Keystone") keys++; if (tg == "Mastery") mast++; }
        if (!n.start && taken.count(n.title)) { own = false; bad += " name " + n.title; }
        for (auto& b : n.bonus) {
          const bool ok = talentRule(b.attr) || direct.count(b.attr) || b.attr.rfind("spell_power.", 0) == 0 || (b.attr.rfind("grant_spell.", 0) == 0 && md.spell(b.attr.substr(12)));
          if (!ok) { known = false; bad += " attr " + b.attr; }
        }
      }
      if (t.nodes.size() != 40 || keys != 3 || mast != 3) shape = false;
    }
    check(reach, "every node of every tree can be walked to from its start" + bad);
    check(known, "every bonus is one the game reads" + bad);
    check(own, "no node borrows a perk's or a path talent's name" + bad);
    check(shape, "each tree: forty nodes, three capstones, three masteries");
  }

  // ------------------------------------------------------------------------------------------------------------------------
  printf("[our perks at 15 and 45: each does what it says]\n");
  {
    allSkills(1); bare(); bonus(json::object());
    int ours = 0; for (auto& [k, v] : md.perks) for (auto& pk : v) if (pk.lvl == prog::PERK_EARLY || pk.lvl == prog::PERK_MID) ours++;
    int total = 0; for (auto& [k, v] : md.perks) total += (int)v.size();
    check(ours == 28 && total == 70 && md.perks.size() == 14, "five perks a skill, at 15, 30, 45, 60 and 90: seventy (" + std::to_string(total) + ")");
    const ItemStack pick("stone_pickaxe", 1), axe("stone_axe", 1);
    // Mining
    setSkill("mining", 14); const float o0 = skillBreakDivisor(p, block("coal_ore"), pick), s0 = skillBreakDivisor(p, block("stone"), pick);
    setSkill("mining", 15); const float o1 = skillBreakDivisor(p, block("coal_ore"), pick), s1 = skillBreakDivisor(p, block("stone"), pick);
    check(o1 / o0 > 1.15f && o1 / o0 < 1.19f && s1 / s0 < 1.01f, "Ore Sense (Mining 15): ore a sixth faster (x" + F(o1 / o0) + "), plain stone as before");
    setSkill("mining", 44); const double g0 = rate([&] { return toolSavesWear(p, block("stone")); });
    setSkill("mining", 45); const double g1 = rate([&] { return toolSavesWear(p, block("stone")); }), g2 = rate([&] { return toolSavesWear(p, block("dirt")); });
    check(g0 == 0 && g1 > 0.2 && g1 < 0.3 && g2 == 0, "Sure Grip (Mining 45): one block in four spares the pickaxe (" + F(g1) + "), not the shovel's work");
    // Woodcutting
    setSkill("woodcutting", 14); const float l0 = skillBreakDivisor(p, block("log"), axe);
    setSkill("woodcutting", 15); const float l1 = skillBreakDivisor(p, block("log"), axe);
    check(l1 / l0 > 1.15f && l1 / l0 < 1.19f, "Clean Cut (Woodcutting 15): logs a sixth faster (x" + F(l1 / l0) + ")");
    setSkill("woodcutting", 30); sweep(); for (int i = 0; i < 400; i++) onBlockBroken(*lv, p, 0, 900, 0, block("log"), 0, true, false);
    const int k0 = dropped("stick"); sweep();
    setSkill("woodcutting", 45); for (int i = 0; i < 400; i++) onBlockBroken(*lv, p, 0, 900, 0, block("log"), 0, true, false);
    const int k1 = dropped("stick"); sweep();
    check(k0 == 0 && k1 > 140 && k1 < 270, "Kindling (Woodcutting 45): one log in four leaves two sticks (" + std::to_string(k1) + " from 400)");
    // Excavation
    setSkill("excavation", 1); for (int i = 0; i < 40; i++) onBlockBroken(*lv, p, 0, 900, 0, block("gravel"), 0, true, false);   // (few: digging teaches, and 15 would come by itself)
    const int f0 = dropped("flint"); sweep();
    setSkill("excavation", 15); for (int i = 0; i < 400; i++) onBlockBroken(*lv, p, 0, 900, 0, block("gravel"), 0, true, false);
    const int f1 = dropped("flint"); sweep();
    check(f0 == 0 && f1 > 65 && f1 < 140, "Sifter (Excavation 15): one gravel in four gives a flint too (" + std::to_string(f1) + " from 400)");
    setSkill("excavation", 45);
    const double h1 = rate([&] { return toolSavesWear(p, block("dirt")); });
    check(h1 > 0.2 && h1 < 0.3 && rate([&] { return toolSavesWear(p, block("log")); }, 500) == 0, "Soft Hands (Excavation 45): one dig in four spares the shovel (" + F(h1) + ")");
    // Farming
    const BlockDef& wheat = block("wheat_crop");
    const u8 ripe = (u8)(wheat.props["crop"].value("stages", 8) - 1);
    setSkill("farming", 1); p.hp = 10; for (int i = 0; i < 40; i++) onBlockBroken(*lv, p, 0, 900, 0, wheat, ripe, true, false);
    int seeds0 = 0; for (auto& e : lv->entities()) if (!e->removed && e->type == "item" && e->data["stack"].value("id", "").find("seed") != std::string::npos) seeds0++;
    const float hpA = p.hp; sweep();
    setSkill("farming", 15); for (int i = 0; i < 300; i++) onBlockBroken(*lv, p, 0, 900, 0, wheat, ripe, true, false);
    int seeds1 = 0; for (auto& e : lv->entities()) if (!e->removed && e->type == "item" && e->data["stack"].value("id", "").find("seed") != std::string::npos) seeds1++;
    sweep();
    check(seeds0 == 0 && seeds1 > 110 && seeds1 < 190 && hpA == 10, "Seed Saver (Farming 15): half the ripe harvests give a seed back (" + std::to_string(seeds1) + " from 300)");
    setSkill("farming", 45); p.hp = 10; onBlockBroken(*lv, p, 0, 900, 0, wheat, ripe, true, false); sweep();
    check(near(p.hp, 10 + bal::PERK_FARMERS_LUNCH), "Farmer's Lunch (Farming 45): a ripe harvest mends half a heart (" + F(p.hp) + ")");
    // Fishing
    setSkill("fishing", 14); p.hp = 10; onFishCaught(*lv, p, "fish"); const float fh0 = p.hp;
    setSkill("fishing", 15); p.hp = 10; onFishCaught(*lv, p, "fish");
    check(fh0 == 10 && near(p.hp, 11), "Fisher's Rest (Fishing 15): a catch heals half a heart");
    const double c0 = rate([&] { return fishingRerollsJunk(p); }, 500);
    setSkill("fishing", 45); const double c1 = rate([&] { return fishingRerollsJunk(p); });
    check(c0 == 0 && c1 > 0.44 && c1 < 0.56, "Clean Line (Fishing 45): half the junk is cast back for another roll (" + F(c1) + ")");
    // Melee, Archery
    auto kill = [&](const char* kind) {
      Entity* m = spawnCreature(*lv, "zombie", p.realm, p.pos + vec3(3, 0, 0));
      p.stamina = 50; if (m) { m->hp = 0; onPlayerHitMob(*lv, p, *m, kind, 5, 5); m->removed = true; }
      return p.stamina;
    };
    setSkill("melee", 14); const float st0 = kill("melee");
    setSkill("melee", 15); const float st1 = kill("melee"), st1a = kill("archery");
    check(near(st0, 50) && near(st1, 50 + p.maxStamina * bal::PERK_KILL_STAMINA) && near(st1a, 50), "Follow Through (Melee 15): a blade's kill gives a tenth of your stamina back (50 -> " + F(st1) + ")");
    setSkill("archery", 45); check(near(kill("archery"), 50 + p.maxStamina * bal::PERK_KILL_STAMINA), "Hunter's Breath (Archery 45): an arrow's kill does the same");
    Entity* foe = spawnCreature(*lv, "zombie", p.realm, p.pos + vec3(3, 0, 0));
    if (foe) {
      auto parry = [&] { p.stamina = 50; p.blockT = 0.01f; p.dodgeT = 0; p.data["stamIdle"] = 0; DamageSource s; s.attacker = foe->id; s.type = "mob"; const float left = combatRpgIncoming(*lv, p, 5, s); p.blockT = 0; return std::make_pair(left, p.stamina); };
      setSkill("melee", 44); const auto pr0 = parry();
      setSkill("melee", 45); const auto pr1 = parry();
      check(pr0.first == 0 && pr0.second < 50 && pr1.first == 0 && near(pr1.second, 50), "Riposte (Melee 45): a parry costs no stamina (50 -> " + F(pr0.second) + " before, " + F(pr1.second) + " with it)");
      foe->removed = true;
    }
    setSkill("archery", 14); const float d0 = drawSpeedFactor(p); setSkill("archery", 15);
    check(near(drawSpeedFactor(p) - d0, bal::PERK_QUICK_NOCK), "Quick Nock (Archery 15): the bow draws a tenth faster");
    // Defence
    setSkill("defence", 14); const float kr0 = knockResist(p); setSkill("defence", 15);
    check(kr0 == 0 && near(knockResist(p), bal::PERK_BRACED), "Braced (Defence 15): shoved a fifth less");
    wear("adamantite"); setSkill("defence", 55); const float wb0 = armourBurden(p);
    setSkill("defence", 99); const float wb99 = armourBurden(p);
    check(near(wb0, 1.f * (1 - 0.5 * 54 / 98.0) * bal::PERK_WORN_IN, 0.005) && near(wb99, 0.5 * bal::PERK_WORN_IN, 0.005), "Worn In (Defence 45): armour weighs a fifth less (adamantite at 55: " + F(wb0) + ", at 99: " + F(wb99) + ")");
    bare();
    // Smithing, Cooking
    setSkill("smithing", 1); onSmeltedTaken(*lv, p, "iron_ingot", 60); const int n0 = held("iron_nugget") + dropped("iron_nugget"); bare(); sweep();
    setSkill("smithing", 15); onSmeltedTaken(*lv, p, "iron_ingot", 2000); const int n1 = held("iron_nugget") + dropped("iron_nugget"); bare(); sweep();
    check(n0 == 0 && n1 > 150 && n1 < 260, "Scrap Sense (Smithing 15): one ingot in ten comes with a nugget (" + std::to_string(n1) + " from 2000)");
    setSkill("smithing", 44); double x0 = skillXp(p, "smithing"); workXp(*lv, p, "smithing", 100); const double w0 = skillXp(p, "smithing") - x0;
    setSkill("smithing", 45); x0 = skillXp(p, "smithing"); workXp(*lv, p, "smithing", 100); const double w1 = skillXp(p, "smithing") - x0;
    check(w0 == 100 && w1 == 125, "Sound Work (Smithing 45): the forge, anvil and table teach a quarter more (100 -> " + F(w1) + ")");
    setSkill("cooking", 1); onSmeltedTaken(*lv, p, "cooked_beef", 60); const int m0 = held("cooked_beef") + dropped("cooked_beef"); bare(); sweep();
    setSkill("cooking", 15); onSmeltedTaken(*lv, p, "cooked_beef", 2000); const int m1 = held("cooked_beef") + dropped("cooked_beef"); bare(); sweep();
    check(m0 == 0 && m1 > 150 && m1 < 260, "Second Helping (Cooking 15): one cooked meal in ten comes out double (" + std::to_string(m1) + " more from 2000)");
    MagicState& m = magicState(*lv, p);
    setSkill("cooking", 44); giveEffect(*lv, p, "poison", 10); perkOnEat(*lv, p); const bool still = hasEffect(p, "poison");
    setSkill("cooking", 45); perkOnEat(*lv, p);
    check(still && !hasEffect(p, "poison") && m.poison == 0, "Warm Belly (Cooking 45): eating clears poison");
    // Taming
    setSkill("taming", 14); const float t0 = tameChanceOf(p, 0.4f); setSkill("taming", 15);
    check(near(t0, 0.4) && near(tameChanceOf(p, 0.4f), 0.5), "Kind Hand (Taming 15): creatures take to you a quarter more readily");
    setSkill("taming", 44); x0 = skillXp(p, "taming"); workXp(*lv, p, "taming", 10); const double tw0 = skillXp(p, "taming") - x0;
    setSkill("taming", 45); x0 = skillXp(p, "taming"); workXp(*lv, p, "taming", 10);
    check(tw0 == 10 && skillXp(p, "taming") - x0 == 20, "Shared Road (Taming 45): riding and care teach twice as much");
    // Magic
    setSkill("magic", 14); p.sneaking = true; p.vel = vec3(0); const float r0 = manaRegen(p);
    setSkill("magic", 15); const float r1 = manaRegen(p); p.vel = vec3(3, 0, 0); const float r2 = manaRegen(p); p.sneaking = false; p.vel = vec3(0); const float r3 = manaRegen(p);
    check(near(r1 / r0, 2, 0.02) && near(r2, r0, 0.02) && near(r3, r0, 0.02), "Meditation (Magic 15): crouched and still, mana comes back twice as fast (" + F(r0) + " -> " + F(r1) + "), not on the move or standing");
    auto castFire = [&] {
      p.stats["spells"] = json::array({"firebolt"}); p.stats["spell"] = 0; p.stats["schools"] = json::object(); p.stats.erase("spellCd");
      p.inv[0] = ItemStack("apprentice_staff", 1); p.selected = 0; m.mana = 50; m.castCd = 0;
      castSpell(*lv, p); sweep();
      return p.stats["schools"].value("fire", 0.0);
    };
    setSkill("magic", 44); const double sx0 = castFire();
    setSkill("magic", 45); const double sx1 = castFire(); bare();
    check(sx0 == 24 && sx1 == 30, "Attuned (Magic 45): the school grows a quarter faster as you cast (24 -> " + F(sx1) + ")");
    // Exploring
    auto fall = [&](float amt) { json src{{"type", "fall"}}; return magicIncomingDamage(*lv, p, amt, src); };
    setSkill("exploring", 14); const float fa0 = fall(2);
    setSkill("exploring", 15); const float fa1 = fall(2), fa2 = fall(3);
    check(fa0 == 2 && fa1 == 0 && fa2 == 3, "Sure Step (Exploring 15): a heart's fall or less doesn't hurt; a longer one does");
    setSkill("exploring", 44); p.hp = 10; p.stamina = 5; perkOnDiscovery(*lv, p); const bool none = p.hp == 10 && p.stamina == 5;
    setSkill("exploring", 45); perkOnDiscovery(*lv, p);
    check(none && near(p.hp, 14) && p.stamina == p.maxStamina, "Second Sight (Exploring 45): a discovery fills your stamina and mends two hearts");
    // Alchemy
    setSkill("alchemy", 14); p.hp = 5; giveEffect(*lv, p, "heal", 4); const float ah0 = p.hp - 5;
    setSkill("alchemy", 15); p.hp = 5; giveEffect(*lv, p, "heal", 4); const float ah1 = p.hp - 5;
    check(near(ah0, 4) && near(ah1, 5), "Apothecary (Alchemy 15): healing potions heal a quarter more (4 -> " + F(ah1) + ")");
    setSkill("magic", 99);
    setSkill("alchemy", 44); m.mana = 0; giveEffect(*lv, p, "mana", 8); const float am0 = m.mana;
    setSkill("alchemy", 45); m.mana = 0; giveEffect(*lv, p, "mana", 8); const float am1 = m.mana;
    check(am0 > 0 && near(am1 / am0, 1.25, 0.02), "Clear Head (Alchemy 45): mana potions give a quarter more (" + F(am0) + " -> " + F(am1) + ")");
    p.hp = p.maxHp;
  }

  // ------------------------------------------------------------------------------------------------------------------------
  printf("[the new talents: each applies, each stops at its cap]\n");
  {
    allSkills(1); bare(); bonus(json::object()); p.stats.erase("tree");
    for (const char* a : {"execute", "first_strike", "backstab", "far_shot", "guard", "parry", "roll_cost", "fall_soft", "regen", "kill_heal", "kill_stamina", "kill_mana", "spell_crit", "spell_cost", "mana_shield", "burden"})
      if (!talentRule(a)) check(false, std::string("a rule for ") + a);
    auto pct = [&](const char* a, float v) { bonus(json{{a, {0.f, v}}}); };
    Entity* foe = spawnCreature(*lv, "zombie", p.realm, p.pos + vec3(3, 0, 0));
    if (foe) {
      foe->maxHp = 20;
      pct("execute", 0.2f); foe->hp = 5; const float e1 = meleeTechniqueFactor(p, *foe); foe->hp = 10; const float e2 = meleeTechniqueFactor(p, *foe);
      pct("execute", 2.f); foe->hp = 5;
      check(near(e1, 1.2) && e2 == 1 && near(meleeTechniqueFactor(p, *foe), 1.5), "execute: +20% on a foe under 30% of its health, none above; capped at +50%");
      pct("first_strike", 0.15f); foe->hp = 20; const float f1 = meleeTechniqueFactor(p, *foe), fa = arrowTechniqueFactor(p, *foe, 5); foe->hp = 19;
      check(near(f1, 1.15) && near(fa, 1.15) && meleeTechniqueFactor(p, *foe) == 1, "first_strike: a blow or an arrow on an unhurt foe, and only then");
      pct("backstab", 0.2f); p.sneaking = true; const float b1 = meleeTechniqueFactor(p, *foe), ba = arrowTechniqueFactor(p, *foe, 5); p.sneaking = false;
      check(near(b1, 1.2) && near(ba, 1.2) && meleeTechniqueFactor(p, *foe) == 1, "backstab: sneaking, blows and arrows +20%");
      pct("far_shot", 0.1f);
      check(near(arrowTechniqueFactor(p, *foe, 25), 1.1) && arrowTechniqueFactor(p, *foe, 10) == 1, "far_shot: arrows from 20 blocks or more");
      foe->removed = true;
    }
    bonus(json::object()); const float gk0 = guardKeep(p), gw0 = guardWindow(p), dc0 = dodgeCost(p);
    pct("guard", 0.2f); check(near(guardKeep(p) / gk0, 0.8), "guard: a fifth less of a blocked blow gets through");
    pct("parry", 0.3f); check(near(guardWindow(p) / gw0, 1.3), "parry: the moment lasts 30% longer");
    pct("roll_cost", 0.9f); check(near(dodgeCost(p) / dc0, 0.6), "roll_cost: capped at 40% off a roll");
    auto fall = [&](float amt) { json src{{"type", "fall"}}; return magicIncomingDamage(*lv, p, amt, src); };
    pct("fall_soft", 0.5f); check(near(fall(10), 5), "fall_soft: half the harm of a fall");
    pct("regen", 0.5f); check(near(regenFactor(p), 1.5), "regen: health comes back half again as fast (the wait is 4 s / 1.5)");
    MagicState& m = magicState(*lv, p);
    bonus(json{{"kill_heal", {2.f, 0.f}}, {"kill_stamina", {10.f, 0.f}}, {"kill_mana", {3.f, 0.f}}});
    p.hp = 10; p.stamina = 20; m.mana = 5; talentOnKill(*lv, p);
    check(near(p.hp, 12) && near(p.stamina, 30) && near(m.mana, 8), "a kill gives health, stamina and mana (10 -> " + F(p.hp) + ", 20 -> " + F(p.stamina) + ", 5 -> " + F(m.mana) + ")");
    bonus(json{{"kill_heal", {50.f, 0.f}}}); p.hp = 1; talentOnKill(*lv, p);
    check(near(p.hp, 7), "kill_heal is capped at three hearts");
    pct("spell_crit", 0.9f);
    double sum = 0; const json src{{"type", "magic"}};
    for (int i = 0; i < 4000; i++) sum += magicOutgoingDamage(*lv, p, 10, src);
    check(near(sum / 4000, 10 * (1 + 0.4 * (bal::SPELL_CRIT_MUL - 1)), 0.25), "spell_crit: capped at two spells in five, half again as hard (mean " + F(sum / 4000) + " of 10)");
    bonus(json::object()); const float sc0 = spellManaCost(p, "fireball", 1, 1);
    pct("spell_cost", 0.2f); check(near(spellManaCost(p, "fireball", 1, 1) / sc0, 0.8), "spell_cost: a fifth off a spell's mana (" + F(sc0) + " -> " + F(spellManaCost(p, "fireball", 1, 1)) + ")");
    pct("mana_shield", 0.3f); m.mana = 20; { json s2{{"type", "mob"}}; const float left = magicIncomingDamage(*lv, p, 10, s2); check(near(left, 7) && near(m.mana, 17), "mana_shield: 30% of the harm is paid in mana (10 -> " + F(left) + ", mana 20 -> " + F(m.mana) + ")"); }
    m.mana = 1; { json s2{{"type", "mob"}}; check(near(magicIncomingDamage(*lv, p, 10, s2), 9), "...only while there is mana to pay with"); }
    bonus(json::object()); wear("iron"); setSkill("defence", 10); const float b0 = armourBurden(p);
    pct("burden", 0.25f); check(b0 > 0 && near(armourBurden(p) / b0, 0.75), "burden: armour weighs a quarter less (" + F(b0) + " -> " + F(armourBurden(p)) + ")");
    bonus(json::object()); bare(); p.hp = p.maxHp;
  }

  // ------------------------------------------------------------------------------------------------------------------------
  printf("[one ladder: what each piece asks]\n");
  {
    allSkills(1); bare(); bonus(json::object());
    auto ask = [&](const char* id) { const GearAsk a = gearAsk(ItemStack(id, 1)); return a.skill + " " + std::to_string(a.level); };
    check(ask("wood_pickaxe") == "mining 1" && ask("stone_pickaxe") == "mining 1" && ask("copper_pickaxe") == "mining 1", "wood, stone and copper ask nothing");
    check(ask("iron_pickaxe") == "mining 10" && ask("steel_pickaxe") == "mining 25" && ask("diamond_pickaxe") == "mining 25" && ask("mithril_pickaxe") == "mining 40" && ask("adamantite_pickaxe") == "mining 55",
          "pickaxes: iron Mining 10, steel and diamond 25, mithril 40, adamantite 55");
    check(ask("iron_axe") == "woodcutting 10" && ask("iron_shovel") == "excavation 10" && ask("iron_hoe") == "farming 10", "each tool its own skill: " + ask("iron_axe") + ", " + ask("iron_shovel") + ", " + ask("iron_hoe"));
    check(ask("iron_sword") == "melee 10" && ask("adamantite_sword") == "melee 55" && gearAskBlow(ItemStack("iron_axe", 1)).skill == "melee", "weapons ask Melee, and so does an axe swung at a foe");
    check(ask("leather_chestplate") == "defence 1" && ask("copper_helmet") == "defence 1" && ask("iron_chestplate") == "defence 10" && ask("steel_boots") == "defence 25" && ask("mithril_leggings") == "defence 40" && ask("adamantite_helmet") == "defence 55",
          "armour asks Defence by the same rungs: " + ask("iron_chestplate") + ", " + ask("steel_boots") + ", " + ask("mithril_leggings") + ", " + ask("adamantite_helmet"));
    check(ask("mage_chestplate") == "defence 1" && ask("archmage_chestplate") == "defence 1", "robes ask nothing of Defence");
    check(ask("apprentice_staff") == "magic 1" && ask("ruby_staff") == "magic 15" && ask("mithril_staff") == "magic 40" && ask("rift_staff") == "magic 55", "staffs ask Magic: " + ask("ruby_staff") + ", " + ask("mithril_staff") + ", " + ask("rift_staff"));
    check(gearAsk(ItemStack("bow", 1)).level == 1 && gearAsk(ItemStack("fishing_rod", 1)).skill.empty() && gearAsk(ItemStack("bread", 1)).skill.empty(), "a bow, a rod and a loaf ask nothing");
    bool mono = true; for (int i = 1; i < 7; i++) if (gear::ASK[i] < gear::ASK[i - 1]) mono = false;
    check(mono, "a higher rung never asks less");
  }
  printf("[handling: unfamiliar, practised, mastered]\n");
  {
    allSkills(1); bare(); bonus(json::object());
    const ItemStack ip("iron_pickaxe", 1), is("iron_sword", 1), sp("stone_pickaxe", 1);
    setSkill("mining", 9); const Handling h9 = gearHandling(p, ip); const float w9 = handlingWorkFactor(p, ip), d9 = skillBreakDivisor(p, block("stone"), ip);
    setSkill("mining", 10); const Handling h10 = gearHandling(p, ip); const float w10 = handlingWorkFactor(p, ip), d10 = skillBreakDivisor(p, block("stone"), ip);
    setSkill("mining", 30); const Handling h30 = gearHandling(p, ip); const float w30 = handlingWorkFactor(p, ip);
    check(h9 == Handling::Unfamiliar && h10 == Handling::Practised && h30 == Handling::Mastered, "an iron pickaxe: unfamiliar under Mining 10, practised at it, mastered at 30");
    check(near(w9, gear::UNFAMILIAR_WORK) && w10 == 1 && near(w30, gear::MASTERED_WORK) && d10 / d9 > 1.15f, "it digs 15% slower, as made, then 10% faster (the break divisor at 9 and 10: " + F(d9) + ", " + F(d10) + ")");
    setSkill("mining", 1); check(gearHandling(p, sp) == Handling::Practised && handlingWorkFactor(p, sp) == 1, "a stone pickaxe is nobody's stranger");
    setSkill("mining", 20); check(gearHandling(p, sp) == Handling::Mastered, "...and mastered at 20");
    setSkill("melee", 9); const float b9 = skillHitFactor(p, "melee", is); setSkill("melee", 10); const float b10 = skillHitFactor(p, "melee", is);
    check(near(handlingBlowFactor(p, is), 1) && b10 / b9 > 1.1f && b10 / b9 < 1.12f, "an iron sword under Melee 10 strikes a tenth softer (x" + F(b10 / b9) + " at 10)");
    setSkill("melee", 30); check(near(handlingBlowFactor(p, is), gear::MASTERED_BLOW), "mastered, a twentieth harder");
    setSkill("melee", 99); check(near(skillHitFactor(p, "melee", is), 1.2, 0.01), "at Melee 99 a mastered blade hits a fifth harder than a novice's, as it always did (x" + F(skillHitFactor(p, "melee", is)) + ")");
    setSkill("magic", 14); const float s14 = handlingStaffFactor(p, ItemStack("ruby_staff", 1)); setSkill("magic", 15); const float s15 = handlingStaffFactor(p, ItemStack("ruby_staff", 1));
    check(near(s14, gear::UNFAMILIAR_STAFF) && s15 == 1 && handlingStaffFactor(p, ItemStack("apprentice_staff", 1)) == 1 && handlingStaffFactor(p, is) == 1, "a ruby staff under Magic 15 gives a tenth less; the apprentice's never");
    p.mode = "creative"; setSkill("mining", 1); const bool cr = gearHandling(p, ItemStack("adamantite_pickaxe", 1)) == Handling::Practised; p.mode = "survival";
    check(cr, "creative handles everything");
    check(gearAskLine(ip).find("Asks Mining 10") == 0 && gearAskLine(ip, &p).find("Unfamiliar") != std::string::npos && gearAskLine(sp).empty(), "the tooltip says what it asks: \"" + gearAskLine(ip, &p) + "\"");
  }
  printf("[armour's burden]\n");
  {
    allSkills(1); bare(); bonus(json::object());
    auto raw = [&](const char* mat) { wear(mat); return armourBurdenRaw(p); };
    const float rl = raw("leather"), rm = raw("mage"), rc = raw("copper"), ri = raw("iron"), rs = raw("steel"), rmi = raw("mithril"), ra = raw("adamantite");
    printf("     raw burden: leather %.2f, robes %.2f, copper %.2f, iron %.2f, steel %.2f, mithril %.2f, adamantite %.2f\n", rl, rm, rc, ri, rs, rmi, ra);
    check(rl == 0 && rm == 0, "leather and robes weigh nothing");
    check(rc > 0 && rc < ri && ri < rs && rs < ra && near(ra, 1), "copper < iron < steel < adamantite (1.0)");
    check(rmi > 0 && rmi < ri, "mithril: more protection than iron for less weight (" + F(rmi) + " against " + F(ri) + ")");
    bare(); const float cost0 = spellManaCost(p, "fireball", 1, 1), reg0 = manaRegen(p), st0 = staminaRegenFactor(p), roll0 = dodgeCost(p);
    wear("iron"); setSkill("defence", 10);
    const float b = armourBurden(p);
    check(near(b, ri * (1 - 0.5 * 9 / 98.0), 0.005), "iron at Defence 10: " + F(b));
    check(near(spellManaCost(p, "fireball", 1, 1) / cost0, 1 + 0.5 * b) && near(manaRegen(p) / reg0, 1 - 0.3 * b) && near(staminaRegenFactor(p) / st0, 1 - 0.2 * b) && near(dodgeCost(p) / roll0, 1 + 0.3 * b),
          "it costs: fireball " + F(cost0) + " -> " + F(spellManaCost(p, "fireball", 1, 1)) + " mana, mana back x" + F(manaRegen(p) / reg0) + ", stamina back x" + F(staminaRegenFactor(p) / st0) + ", a roll x" + F(dodgeCost(p) / roll0));
    setSkill("defence", 1); check(near(armourBurden(p), ri + 4 * gear::UNFAMILIAR_ARMOUR, 0.005), "under Defence 10 each iron piece sits badly: " + F(armourBurden(p)));
    bool down = true; float last = 9; for (int L : {1, 10, 25, 45, 60, 99}) { setSkill("defence", L); const float v = armourBurden(p); if (v >= last) down = false; last = v; }
    check(down, "the more Defence, the lighter it sits");
    wear("mage"); setSkill("defence", 1);
    check(armourBurden(p) == 0 && near(spellManaCost(p, "fireball", 1, 1), cost0) && manaMax(p) > 20 && manaRegen(p) > reg0, "robes: no burden, more mana and faster");
    wear("adamantite"); setSkill("defence", 1); const float worst = spellManaCost(p, "fireball", 1, 1) / cost0;
    check(worst > 1.5f && worst < 1.65f && burdenManaRegen(p) > 0.6f, "the worst case, adamantite on a novice: spells cost about three-fifths more (x" + F(worst) + "), never unusable");
    check(!burdenLine(p).empty() && gearWeightLine(p.armor[1]).find("Heavy") == 0 && gearWeightLine(ItemStack("mage_chestplate", 1)).find("no burden") != std::string::npos && gearWeightLine(ItemStack("leather_chestplate", 1)).find("Light") == 0,
          "the tooltips say so: \"" + gearWeightLine(p.armor[1]) + "\"; \"" + burdenLine(p) + "\"");
    p.mode = "creative"; const bool cr = armourBurden(p) == 0; p.mode = "survival"; check(cr, "creative carries no burden");
    bare();
  }
  printf("[attunement]\n");
  {
    allSkills(1); bare(); bonus(json::object()); p.stats["schools"] = json::object();
    const float c0 = spellManaCost(p, "fireball", 1, 1);
    p.stats["schools"]["fire"] = skillXpFor(50); const float c50 = spellManaCost(p, "fireball", 1, 1);
    p.stats["schools"]["fire"] = skillXpFor(99); const float c99 = spellManaCost(p, "fireball", 1, 1), frost = spellManaCost(p, "icenova", 1, 1);
    check(near(c50 / c0, 1 - 0.25 * 49 / 98.0) && near(c99 / c0, 0.75) && near(frost, md.spell("icenova")->mana), "a school you have cast much in costs less: Fire 50 x" + F(c50 / c0) + ", Fire 99 x" + F(c99 / c0) + "; Frost untouched");
    check(near(spellManaCost(p, "fireball", 1, 10) / c99, 1 - 0.03 * 9) && near(spellManaCost(p, "fireball", 1.8f, 1) / c99, 1.8), "on top of the spell's own rank and the hand's share");
    p.stats["schools"] = json::object();
  }

  // ------------------------------------------------------------------------------------------------------------------------
  printf("[through a save and a load]\n");
  {
    allSkills(1); bare(); p.stats.erase("tree"); p.stats.erase("path");
    setSkill("melee", 47); setSkill("mining", 33); setSkill("defence", 20);
    p.stats["schools"] = {{"fire", skillXpFor(12)}};
    const bool learnt = treeLearn(p, "warrior", "warrior") && treeLearn(p, "warrior", "w_might1") && treeLearn(p, "warrior", "w_might2");
    p.statStr = 3;
    json j = p.save(); Player q; q.load(j);
    check(learnt && skillLv(q, "melee") == 47 && skillLv(q, "mining") == 33 && skillXp(q, "melee") == skillXp(p, "melee") && schoolLv(q, "fire") == 12, "skills and schools come back as they were");
    check(treeHas(q, "w_might2") && treePointsSpent(q) == 3 && treePointsEarned(q) == 4 + 3 + 2 && legacyTalentPoints(q) == 0 && q.statStr == 3, "the tree, its points and the stats too (" + std::to_string(treePointsEarned(q)) + " earned, 3 spent)");
    check(hasPerk(q, "melee", prog::PERK_MID) && hasPerk(q, "melee", 30) && !hasPerk(q, "melee", 60), "and so the perks");
    treeReset(p); p.statStr = 0; p.stats.erase("schools");
  }

  printf("\n%d passed, %d failed\n", passes, fails);
  return fails;
}
