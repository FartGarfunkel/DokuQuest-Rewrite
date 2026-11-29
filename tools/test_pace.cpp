// tools/test_pace.cpp — how fast a character grows (headless). A scripted "typical hour" of play (mining, digging,
// chopping, farming, fishing, fighting with blade, bow and spell, taking blows, smelting, cooking, smithing, keeping
// animals, exploring, brewing) is fed through the game's own experience hooks (sim/skills.h, sim/rpg.h), hour after
// hour, and the skills, the talent points, the stat points and how much of the trees they buy are printed and checked
// against the pace the design asks for (docs/superpowers/specs/2026-11-29-rpg-overhaul-design.md).
// The hour is a model, written down here so it can be argued with: see typicalHour(). Later hours bring richer ore and
// tougher creatures, as a real game does. Run: build/test_pace [--report] (--report: print only, check nothing)
#include "core/init.h"
#include "core/registry.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/skills.h"
#include "sim/skilltree.h"
#include "sim/balance.h"
#include "sim/rpg.h"
#include "sim/deeds.h"
#include "sim/magic.h"
#include "sim/creature.h"
#include "sim/events.h"
#include "common/threadpool.h"
#include <cstdio>
#include <cmath>

using namespace dq;
namespace dq { int combatLevel(const Player& p); }   // (sim/villagers.h: a Path opens at combat level 20)

static int fails = 0, passes = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }
struct QuietFx : LevelFx { void message(u32, const std::string&, const std::string&) override {} };

struct Sim {
  Level& lv; Player& p; EventBus& bus;
  void sweep() { for (auto& e : lv.entities()) if (!e->isPlayer()) e->removed = true; }
  void blocks(const char* key, int n) {
    const BlockId id = reg().blockId(key);
    if (id == AIR) { printf("     (no block %s)\n", key); return; }
    const BlockDef& b = reg().block(id);
    for (int i = 0; i < n; i++) onBlockBroken(lv, p, 0, 900, 0, b, 0, true, false);
    sweep();
  }
  // a creature of `hp` health brought down in `blows` (kind: melee | archery | magic)
  void kills(const char* kind, int n, float hp, int blows) {
    for (int i = 0; i < n; i++) {
      Entity* m = spawnCreature(lv, "zombie", p.realm, p.pos + vec3(3, 0, 0));
      if (!m) { printf("     (no zombie)\n"); return; }
      for (int b = 0; b < blows; b++) {
        const float before = hp * (1 - b / (float)blows), dealt = hp / blows;
        m->hp = b == blows - 1 ? 0 : before - dealt;
        if (std::string(kind) == "magic") { if (b == blows - 1) skillGain(lv, p, "magic", 6.0 + 5 * 3.0); }   // (sim/creature.cpp: a spell's kill)
        else onPlayerHitMob(lv, p, *m, kind, dealt, before);
      }
      m->removed = true;
    }
  }
  void casts(int n, int mana) { for (int i = 0; i < n; i++) skillGain(lv, p, "magic", std::max(mana, 2) * 6.0); }   // (sim/magic_spells.cpp)
  void hurt(float total) { for (float t = 0; t < total; t += 4) skillGain(lv, p, "defence", std::round(4 * bal::DEFENCE_XP_PER_HARM)); }   // (sim/magic.cpp afterPlayerHurt)
  void craftMetal(int n) { for (int i = 0; i < n; i++) { onCrafted(lv, p, "iron_pickaxe", 1, true, false); workXp(lv, p, "smithing", workxp::TABLE_METAL); } }
  void smelt(const char* id, int n) { onSmeltedTaken(lv, p, id, n); }
  void fish(int n) { for (int i = 0; i < n; i++) onFishCaught(lv, p, i % 8 == 7 ? "treasure" : i % 4 == 3 ? "junk" : "fish"); }
  void crops(int n) { for (int i = 0; i < n; i++) skillGain(lv, p, "farming", 10); }   // (a ripe crop: sim/skills.cpp onBlockBroken)
  void explore(int places, int lands, float km) { skillGain(lv, p, "exploring", places * 120.0 + lands * 60.0 + std::floor(km * 1000 / 64) * 4); }   // (sim/rpg.cpp exploreTick)
  void brew(int potions, int enchantLevels) { if (potions) skillGain(lv, p, "alchemy", 35.0 * potions); if (enchantLevels) skillGain(lv, p, "alchemy", 40 + enchantLevels * 30.0); }
  void animals(int bred, int cared, int tamed) { for (int i = 0; i < bred; i++) onBred(lv, p); workXp(lv, p, "taming", cared * workxp::CARE + tamed * workxp::TAME); }

  // ---- one hour of ordinary, mixed play; `h` is the hour (0 = the first): the world you reach gets richer ----
  void typicalHour(int h, double part = 1.0) {
    auto N = [&](double n) { return (int)std::lround(n * part); };
    const double deep = std::min(1.0, h / 10.0), far = std::min(1.0, h / 40.0);   // how far down and how far on you are
    // the mine: mostly stone, the ores of your depth
    blocks("stone", N(300)); blocks("coal_ore", N(24)); blocks("copper_ore", N(16)); blocks("tin_ore", N(8));
    blocks("iron_ore", N(6 + 14 * deep)); blocks("gold_ore", N(5 * deep)); blocks("redstone_ore", N(6 * deep));
    blocks("diamond_ore", N(3 * deep)); blocks("mithril_ore", N(4 * far)); blocks("adamantite_ore", N(3 * far));
    // the spade and the axe
    blocks("dirt", N(120)); blocks("sand", N(40)); blocks("gravel", N(20));
    blocks("log", N(90));
    crops(N(h >= 1 ? 40 : 10)); fish(N(6));
    // fights: creatures get tougher as you do (their health with their level)
    const float mobHp = 20 * (1 + 2.0f * (float)far + 0.5f * (float)deep);
    kills("melee", N(30), mobHp, 3); kills("archery", N(8), mobHp, 2);
    if (h >= 1) { casts(N(50), 4 + (int)(10 * far)); kills("magic", N(8), mobHp, 3); }
    hurt((float)(80 * (1 + far) * part));
    // the fires and the anvil
    smelt("iron_ingot", N(30)); smelt("cooked_beef", N(16)); craftMetal(N(5));
    animals(N(1), N(4), h % 3 == 0 ? N(1) : 0);
    explore(N(1), h < 6 ? N(2) : h % 4 == 0 ? N(1) : 0, (float)(3 * part));
    if (h >= 4) brew(N(6), h % 2 ? N(2) : 0);
    sweep();
  }
};

static int nodesAll() { int n = 0; for (auto& t : skillTrees()) n += (int)t.nodes.size(); return n; }
// what one tree lets you take: its nodes, less the capstones past its limit (a list of thresholds opens them all in the end)
static int nodesOneTree() {
  if (skillTrees().empty()) return 0;
  const SkillTree& t = skillTrees()[0];
  int n = (int)t.nodes.size();
  for (auto it = t.limits.begin(); it != t.limits.end(); ++it) {
    int tagged = 0; for (auto& nd : t.nodes) for (auto& tg : nd.tags) if (tg == it.key()) tagged++;
    const int cap = it->is_number() ? it->get<int>() : it->is_array() ? (int)it->size() : tagged;
    if (tagged > cap) n -= tagged - cap;
  }
  return n;
}
// an arm to its capstone: the start and the six nodes of the arm
static int nodesFirstArm() { return 7; }
static int perksHeld(const Player& p) {
  int n = 0;
  for (auto& [k, v] : magicData().perks) for (auto& pk : v) if (hasPerk(p, k, pk.lvl)) n++;
  return n;
}
static int perksAll() { int n = 0; for (auto& [k, v] : magicData().perks) n += (int)v.size(); return n; }

struct Snap { double hours; int total, tree, stat, perks, top, low, combat; };
static Snap snap(const Player& p, double hours) {
  Snap s{hours, totalLevel(p), treePointsEarned(p), statPointsEarned(p), perksHeld(p), 0, 99, combatLevel(p)};
  for (auto& sk : magicData().skills) { s.top = std::max(s.top, skillLv(p, sk.key)); s.low = std::min(s.low, skillLv(p, sk.key)); }
  return s;
}
static void row(const Player& p, const Snap& s) {
  printf("%6.1f h | total %4d | tree pts %3d (%3d%% of one tree, %3d%% of all) | stat pts %3d | perks %2d/%d |", s.hours, s.total, s.tree,
         (int)std::lround(100.0 * s.tree / std::max(1, nodesOneTree())), (int)std::lround(100.0 * s.tree / std::max(1, nodesAll())), s.stat, s.perks, perksAll());
  for (auto& sk : magicData().skills) printf(" %.3s %2d", sk.key.c_str(), skillLv(p, sk.key));
  printf(" | combat %d\n", s.combat);
}

int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IOLBF, 0);
  std::string ud = (fs::temp_directory_path() / "dq-test-pace").string();
  bool report = false;
  for (int i = 1; i < argc; i++) {
    if (std::string(argv[i]) == "--userdir" && i + 1 < argc) ud = argv[++i];
    if (std::string(argv[i]) == "--report") report = true;
  }
  std::error_code ec; fs::remove_all(ud, ec);
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  ThreadPool pool(1); EventBus bus;
  LevelInfo info; info.name = "PaceTest"; info.seedText = "pace"; info.mode = "survival";
  info.rules = json{{"mobSpawning", false}, {"hostileSpawns", false}, {"passiveSpawns", false}};
  auto lv = Level::create(userSub("saves"), info, &pool, &bus);
  QuietFx fx; lv->fx = &fx;
  auto pp = std::make_unique<Player>(); pp->name = "Tester"; pp->mode = "survival"; pp->pos = vec3(0.5f, 900, 0.5f); pp->noGravity = true;
  Player& p = *static_cast<Player*>(lv->spawn(std::move(pp)));
  lv->tick(TICK_DT);
  Sim S{*lv, p, bus};

  printf("[the trees: %d nodes in all, %d takeable in one tree; %d skill perks]\n", nodesAll(), nodesOneTree(), perksAll());
  printf("[a new character]\n");
  const Snap s0 = snap(p, 0); row(p, s0);

  printf("[the first hour, ten minutes at a time]\n");
  Snap s30{}, s60{};
  for (int i = 1; i <= 6; i++) { S.typicalHour(0, 1.0 / 6); const Snap s = snap(p, i / 6.0); row(p, s); if (i == 3) s30 = s; if (i == 6) s60 = s; }
  printf("[the long game]\n");
  std::vector<Snap> at;
  const int marks[] = {2, 3, 5, 10, 20, 40, 70, 100, 150, 200, 300};
  int h = 1;
  for (int mark : marks) { for (; h < mark; h++) S.typicalHour(h); const Snap s = snap(p, mark); row(p, s); at.push_back(s); }
  auto atHour = [&](int hr) { for (auto& s : at) if ((int)s.hours == hr) return s; return Snap{}; };

  printf("[one skill at a time: an hour of nothing else, from nothing]\n");
  auto focused = [&](const char* skill, std::function<void()> f) {
    p.stats["skills"] = json::object(); f();
    printf("  an hour of only %-11s -> level %2d (%.0f xp)\n", skill, skillLv(p, skill), skillXp(p, skill));
    return skillLv(p, skill);
  };
  const int fMine = focused("mining", [&] { S.blocks("stone", 1500); S.blocks("coal_ore", 120); S.blocks("iron_ore", 60); });
  const int fMelee = focused("melee", [&] { S.kills("melee", 150, 20, 3); });
  const int fWood = focused("woodcutting", [&] { S.blocks("log", 700); });
  const int fMagic = focused("magic", [&] { S.casts(500, 5); S.kills("magic", 100, 20, 3); });
  (void)fWood;

  if (!report) {
    printf("[the pace the design asks for]\n");
    const int one = nodesOneTree(), all = nodesAll();
    auto S_ = [](int n) { return std::to_string(n); };
    check(s0.tree == 0, "a new character has no talent points to spend before doing anything (" + S_(s0.tree) + ")");
    check(s30.tree <= 2, "half an hour in: at most a couple of talent points (" + S_(s30.tree) + ")");
    check(s60.tree >= 1 && s60.tree <= 6, "an hour in: a first point or few, far from a tree (" + S_(s60.tree) + " of " + S_(one) + ")");
    check(s60.tree * 5 <= one, "...under a fifth of one tree");
    const Snap h5 = atHour(5), h20 = atHour(20), h40 = atHour(40), h100 = atHour(100), h300 = atHour(300);
    check(h5.tree >= nodesFirstArm() && h5.tree * 2 <= one, "five hours: a first specialisation (an arm to its capstone, " + S_(nodesFirstArm()) + " nodes), under half a tree (" + S_(h5.tree) + ")");
    check(atHour(2).tree < nodesFirstArm(), "...and not in the first two (" + S_(atHour(2).tree) + ")");
    check(atHour(2).combat < 20 && atHour(10).combat >= 20, "a Path (combat level 20) opens after the first hours, well inside the first ten (2 h: " + S_(atHour(2).combat) + ", 5 h: " + S_(h5.combat) + ", 10 h: " + S_(atHour(10).combat) + ")");
    check(h20.tree < one, "twenty hours: one tree is not yet done (" + S_(h20.tree) + " of " + S_(one) + ")");
    check(h40.tree >= one * 3 / 4 || h100.tree >= one, "mastery of one path comes in tens of hours (40 h: " + S_(h40.tree) + ", 100 h: " + S_(h100.tree) + " of " + S_(one) + ")");
    check(h100.tree < all * 3 / 4, "a hundred hours: still well short of everything (" + S_(h100.tree) + " of " + S_(all) + ")");
    check(h300.tree < all, "three hundred hours of ordinary play: not everything yet (" + S_(h300.tree) + " of " + S_(all) + ")");
    bool grows = true; for (size_t i = 1; i < at.size(); i++) if (at[i].tree <= at[i - 1].tree || at[i].total <= at[i - 1].total) grows = false;
    check(grows, "every stretch of the long game brings more: levels and points keep coming");
    check(atHour(2).perks >= 1 && atHour(5).perks >= 4, "the first perks come in the first couple of hours, more by the fifth (2 h: " + S_(atHour(2).perks) + ", 5 h: " + S_(atHour(5).perks) + ")");
    check(h20.perks * 5 >= perksAll() && h20.perks * 2 < perksAll(), "twenty hours: a fifth to a half of the perks (" + S_(h20.perks) + " of " + S_(perksAll()) + ")");
    check(h300.perks * 2 > perksAll() && h300.perks < perksAll(), "three hundred: most of them, not all (" + S_(h300.perks) + " of " + S_(perksAll()) + ")");
    // the curve itself
    bool mono = true; for (int L = 2; L <= 99; L++) if (!(skillXpFor(L) > skillXpFor(L - 1)) || (L > 2 && skillXpFor(L) - skillXpFor(L - 1) < skillXpFor(L - 1) - skillXpFor(L - 2))) mono = false;
    check(mono && skillXpFor(1) == 0, "the curve only climbs, and each level asks more than the last (2: " + S_((int)skillXpFor(2)) + ", 10: " + S_((int)skillXpFor(10)) + ", 30: " + S_((int)skillXpFor(30)) + ", 60: " + S_((int)skillXpFor(60)) + ", 99: " + S_((int)skillXpFor(99)) + ")");
    bool lv = true; for (int L = 1; L <= 99; L++) if (skillLevel(skillXpFor(L)) != L || (L > 1 && skillLevel(skillXpFor(L) - 1) != L - 1)) lv = false;
    check(lv, "a level is reached exactly at its experience, and not a point before");
    check(h300.top >= 90, "the top of a skill is reachable in a long game (best skill " + S_(h300.top) + " at 300 h)");
    check(fMine >= 12 && fMine <= 30 && fMelee >= 12 && fMelee <= 30 && fMagic >= 12 && fMagic <= 30,
          "an hour given to one skill takes it into its teens or twenties (mining " + S_(fMine) + ", melee " + S_(fMelee) + ", magic " + S_(fMagic) + ")");
  }
  printf("\n%d passed, %d failed\n", passes, fails);
  return fails;
}
