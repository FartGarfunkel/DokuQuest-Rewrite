// tools/test_magic.cpp — headless rules test for magic, enchanting, brewing, skills and the RPG side.
// The enchanting offers and rune strings are checked against values taken from the running original
// (tools/port/jsdump.py: enchOffers / enchRunes / skillLevel). Run: build/test_magic
#include "sim/crafting.h"
namespace dq { bool interactable(BlockId id); }   // (sim/controller.cpp)
#include "sim/spell_items.h"
#include "core/tool_parts.h"
#include "sim/skilltree.h"
#include "sim/creature.h"
#include "core/init.h"
#include "sim/magic.h"
#include "sim/magic_entities.h"
#include "sim/enchanting.h"
#include "sim/brewing.h"
#include "sim/effects.h"
#include "sim/skills.h"
#include "sim/rpg.h"
#include "sim/commands.h"
#include "sim/controller.h"
#include "sim/blockfx.h"
#include "sim/combat_rpg.h"
#include "sim/balance.h"
#include "world/world.h"
#include "sim/combat.h"
#include "sim/mob_combat.h"
namespace dq { struct FishCatch { std::string id, kind; int cm = 0; }; FishCatch fishingCatch(Level& lv, int realm, vec3 at, float luck, float treasure); }   // (sim/fishing.h: its content.h clashes with gameplay.h here)
#include <functional>
#include <map>
#include <cstdio>
#include <cmath>
#include <thread>

using namespace dq;

static int fails = 0, passes = 0;
static void check(bool ok, const std::string& what) {
  printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  (ok ? passes : fails)++;
}
static bool near(double a, double b, double e = 1e-3) { return std::abs(a - b) <= e; }

struct RecFx : LevelFx {
  std::vector<std::string> msgs; std::vector<std::string> parts; int sounds = 0;
  void message(u32, const std::string& t, const std::string&) override { msgs.push_back(t); }
  void sound(const std::string&, vec3, float, float, float) override { sounds++; }
  void soundUi(u32, const std::string&) override { sounds++; }
  void particles(const std::string& k, vec3, int, const json& e) override { parts.push_back(k + ":" + (e.is_object() ? e.value("m", "") : "")); }
  bool heard(const std::string& s) const { for (auto& m : msgs) if (m.find(s) != std::string::npos) return true; return false; }
  bool saw(const std::string& s) const { for (auto& m : parts) if (m == s) return true; return false; }
};

// the original's enchOffers for these stacks / shelves / seeds (and enchRunes(777, 12))
static const char* REF = R"([{"id":"diamond_pickaxe","n":15,"s":12345,"o":[{"level":8,"cost":1,"en":{"eff":2,"unb":1}},{"level":17,"cost":2,"en":{"unb":2,"fortune":2}},{"level":30,"cost":3,"en":{"eff":4}}]},
{"id":"book","n":0,"s":99,"o":[{"level":1,"cost":1,"en":{"power":1}},{"level":2,"cost":2,"en":{"prot":1}},{"level":2,"cost":3,"en":{"feather":1}}]},
{"id":"iron_sword","n":8,"s":4242,"o":[{"level":3,"cost":1,"en":{"unb":1}},{"level":7,"cost":2,"en":{"frostasp":1}},{"level":16,"cost":3,"en":{"smite":4,"unb":2}}]},
{"id":"bow","n":15,"s":7,"o":[{"level":5,"cost":1,"en":{"unb":1}},{"level":11,"cost":2,"en":{"power":2,"unb":1}},{"level":30,"cost":3,"en":{"punch":2}}]},
{"id":"leather_boots","n":3,"s":1,"o":[{"level":2,"cost":1,"en":{"bprot":1}},{"level":5,"cost":2,"en":{"prot":1}},{"level":7,"cost":3,"en":{"feather":2}}]},
{"id":"apprentice_staff","n":12,"s":555,"o":[{"level":4,"cost":1,"en":{"unb":1}},{"level":10,"cost":2,"en":{"flow":1}},{"level":24,"cost":3,"en":{"unb":2,"arcane":2}}]},
{"id":"golden_helmet","n":15,"s":31337,"o":null}])";

int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IOLBF, 0);
  std::string ud = "/tmp/dq-test-magic";
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) ud = argv[++i];
  std::error_code ec; fs::remove_all(ud, ec);
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  const MagicData& md = magicData();
  check(md.loaded && md.spells.size() == 29 && md.ench.size() == 35 && md.potions.size() == 22 && md.skills.size() == 14, "data/magic.json: 29 spells, 35 enchantments, 22 potions, 14 skills");
  {
    bool six = true; std::string why;
    std::map<std::string, std::string> titles;
    for (const char* k : {"knight", "ranger", "mage", "rogue"}) {
      if (!md.paths.contains(k) || !md.paths[k].contains("tiers") || md.paths[k]["tiers"].size() != 3) {
        six = false; why += std::string(" ") + k + " tiers";
        continue;
      }
      int n = 0;
      for (const auto& row : md.paths[k]["tiers"]) {
        n += (int)row.size();
        for (const auto& t : row) if (t.is_array() && t.size() >= 2 && t[1].is_string()) {
          const std::string title = t[1].get<std::string>();
          if (titles.count(title)) { six = false; why += " path dup " + title; }
          titles[title] = k;
        }
      }
      if (n != 6) { six = false; why += std::string(" ") + k + "=" + std::to_string(n); }
    }
    check(six, "each path has 3 tiers and 6 talents" + why);
    bool collide = false; std::string cwhy;
    for (const auto& [sk, perks] : md.perks) for (const auto& pk : perks) {
      if (titles.count(pk.name)) { collide = true; cwhy += " " + pk.name; }
    }
    check(!collide, "perk names do not copy path talent names" + cwhy);
    Player q;
    q.stats["path"] = json{{"k", "rogue"}, {"t", {{"vanish", 1}}}};
    q.sneaking = true;
    check(noticeRange(q, 20.f) <= 20.f * 0.76f, "Vanish: sneaking, creatures notice you a quarter less far");
    q.stats["path"]["t"] = json{{"cutpurse", 1}};
    check(talent(q, "loot_double") >= 0.19f, "Cutpurse: one kill in five drops its loot twice");
  }

  // ---- skills ----
  // (2026-11-29, the re-paced road: sim/progression.h. The original's curve was 83 -> 2, 101,333 -> 50, 13,034,431 -> 99)
  check(skillLevel(99) == 1 && skillLevel(100) == 2 && skillLevel(skillXpFor(50)) == 50 && skillLevel(skillXpFor(50) - 1) == 49 && skillLevel(2e8) == 99 && skillXpFor(99) > 1.2e6 && skillXpFor(99) < 1.3e6,
        "skill curve: 100 -> 2, " + std::to_string((int)skillXpFor(50)) + " -> 50, " + std::to_string((int)skillXpFor(99)) + " -> 99");
  check(gearLevelOf(0) == 1 && gearLevelOf(30) == 2 && gearLevelOf(120) == 3 && gearLevelOf(1e9) == GEAR_MAX && near(gearXpFor(3), 120), "gear levels: sqrt(gx/30), max 50");

  // ---- enchanting (against the original) ----
  check(enchName("sharp", 3) == "Sharpness III" && enchName("silk", 1) == "Silk Touch" && enchName("mend", 1) == "Mending", "enchantment names with Roman levels");
  check(enchKind("diamond_sword") == "sword" && enchKind("iron_helmet") == "helmet" && enchKind("iron_boots") == "boots" && enchKind("book") == "book" && enchKind("apprentice_staff") == "staff" && enchKind("stone") == "", "what kind of thing an item is");
  check(enchLevelFor("sharp", 1) == 1 && enchLevelFor("sharp", 40) == 5 && enchLevelFor("silk", 14) == 0 && enchLevelFor("silk", 15) == 1, "enchLevelFor: power -> level, minimum power");
  check(!enchCompatible(json{{"sharp", 1}}, "smite") && !enchCompatible(json{{"inf", 1}}, "mend") && !enchCompatible(json{{"fire", 1}}, "frostasp") && enchCompatible(json{{"sharp", 1}}, "unb"), "groups and exclusions (damage, infinity/mending, fire/frost aspect)");
  json ref = json::parse(REF);
  for (auto& r : ref) {
    std::array<EnchOffer, 3> o;
    bool got = enchOffers(ItemStack(r["id"], 1), r["n"], r["s"].get<u32>(), o);
    bool same = got == !r["o"].is_null();
    if (got && same) for (int i = 0; i < 3; i++) same = same && o[i].level == r["o"][i]["level"] && o[i].cost == r["o"][i]["cost"] && o[i].en == r["o"][i]["en"];
    std::string desc = r["id"].get<std::string>() + " / " + std::to_string(r["n"].get<int>()) + " shelves";
    if (!same && got) for (int i = 0; i < 3; i++) printf("     got L%d %s\n", o[i].level, o[i].en.dump().c_str());
    check(same, "enchOffers matches the original: " + desc);
  }
  {
    std::string s;
    for (int i : enchRunes(777, 12)) s += i < 0 ? " " : md.runes[i];
    check(s == "\xE1\x9B\x8F \xE1\x9A\xB1 \xE1\x9B\x8A\xE1\x9A\xB7\xE1\x9B\x89\xE1\x9B\x8F\xE1\x9A\xA8\xE1\x9B\x88\xE1\x9B\x87 \xE1\x9B\x9E\xE1\x9B\x9F \xE1\x9A\xBA", "enchRunes matches the original");
  }
  {
    ItemStack sword("diamond_sword", 1); sword.tag = json{{"en", {{"sharp", 3}}}};
    ItemStack book("enchanted_book", 1); book.tag = json{{"en", {{"sharp", 3}, {"unb", 1}}}};
    StationResult r = anvilEnchant(sword, book);
    check(r.ok && r.out.tag["en"]["sharp"] == 4 && r.out.tag["en"]["unb"] == 1 && r.lv == 5, "anvil: Sharpness III + III -> IV, adds Unbreaking, costs 5 levels");
    ItemStack bow("bow", 1); bow.tag = json{{"en", {{"inf", 1}}}};
    ItemStack mb("enchanted_book", 1); mb.tag = json{{"en", {{"mend", 1}}}};
    check(!anvilEnchant(bow, mb).ok, "anvil: Mending won't go onto Infinity");
    StationResult g = grindstoneDisenchant(&book, nullptr);
    check(g.ok && g.out.id == "book" && g.xp == 12, "grindstone: a book back and 3 xp per level");
  }

  // ---- a level to play in ----
  ThreadPool pool(1);
  EventBus bus;
  LevelInfo info; info.name = "MagicTest"; info.seedText = "magic"; info.mode = "survival";
  auto lv = Level::create(userSub("saves"), info, &pool, &bus);
  RecFx fx; lv->fx = &fx;
  auto pp = std::make_unique<Player>(); pp->name = "Mage"; pp->mode = "survival"; pp->pos = vec3(0.5f, 700, 0.5f); pp->noGravity = true;
  Player& p = *static_cast<Player*>(lv->spawn(std::move(pp)));
  lv->tick(TICK_DT);
  check(lv->system<LevelSystem>() != nullptr && near(manaMax(p), 20) && near(magicState(*lv, p).mana, 20, 0.1), "the magic system runs; 20 mana to start");

  // armour and protection
  p.armor[0] = ItemStack("iron_helmet", 1); p.armor[1] = ItemStack("iron_chestplate", 1); p.armor[2] = ItemStack("iron_leggings", 1); p.armor[3] = ItemStack("iron_boots", 1);
  for (auto& s : p.armor) s.tag = json{{"en", {{"prot", 4}}}};
  check(near(protectionFactor(p, "mob"), 0.6f) && near(protectionFactor(p, "lava"), 0.6f), "Protection IV x4: 60% cap (0.9.0.24)");
  p.armor[3].tag = json{{"en", {{"feather", 4}}}};
  check(near(protectionFactor(p, "fall"), 1 - 12 * 0.025f), "Feather Falling IV: three points a level on falls");
  for (auto& s : p.armor) s.clear();

  // everyone starts knowing Firebolt and Home Teleport (the way in: casting grows Magic)
  check(knownSpells(p).size() == 2 && knownSpells(p)[0] == "firebolt" && knownSpells(p)[1] == "homeport" && fx.heard("You know Firebolt"), "starter spells: Firebolt and Home Teleport");
  // tomes
  ItemStack tome("tome_fireball", 1);
  learnTome(*lv, p, tome);
  check(fx.heard("Too deep to learn yet (Magic 28), but studying Fireball taught you something: +420 Magic XP") && tome.n == 1 && skillXp(p, "magic") == 420, "a tome too deep for you: studied once (+15 xp a level), kept");
  learnTome(*lv, p, tome);
  check(fx.heard("You need Magic 28 to learn Fireball") && skillXp(p, "magic") == 420, "...and only the first time");
  ItemStack t1("tome_frost", 1);
  learnTome(*lv, p, t1);
  check(fx.heard("You have learned Frost Shard! Ready it in a hand") && t1.empty() && knownSpells(p).size() == 3 && skillXp(p, "magic") == 460, "learning Frost Shard (+40 Magic xp)");
  check(!rightSpellReady(p), "learning a spell doesn't ready it: your hands stay empty till you choose");
  p.stats["spell"] = 0;   // Firebolt in the right hand again

  // casting a firebolt at a skeleton
  p.inv[0] = ItemStack("apprentice_staff", 1); p.selected = 0;
  p.yaw = 0; p.pitch = 0;   // looking down -z
  Entity* sk = spawnCreature(*lv, "skeleton", 0, p.pos + vec3(0, 0, -6));
  if (auto* c = dynamic_cast<Creature*>(sk)) { c->data.erase("armor"); c->variant = ""; }   // a plain one: no random armour or look to soak the blow
  float hp0 = sk ? sk->hp : 0;
  bool used = !bus.emit("itemUse", json::array({"Mage", "apprentice_staff", 0, 0, 0, -1}));
  MagicState& m = magicState(*lv, p);
  bool bolt = false; for (auto& e : lv->entities()) bolt |= e->type == "spell_bolt" && !e->removed;
  check(used && bolt && near(m.mana, 16, 0.05) && fx.saw("mana_fire:cast"), "itemUse with a staff casts Firebolt: 4 mana, a bolt, the cast for every machine");
  for (int i = 0; i < 15; i++) lv->tick(TICK_DT);
  // power = 1 * (1 + (lv-1)/98*0.6): Magic is level 1 here -> 6 damage
  check(sk && near(sk->hp, hp0 - 6) && mobStatus(*sk, "burnT") > 0, "the bolt hits: 6 damage and burning");
  check(skillXp(p, "magic") == 460 + 24 && gearLevel(p.inv[0]) == 1 && p.inv[0].tag.value("gx", 0) == 2 && p.inv[0].d == 1, "Magic +24 xp, the staff wears and grows");

  check(p.stats["schools"].value("fire", 0) == 24, "the Fire school grows with the cast");

  // not enough mana, the cooldown
  m.castCd = 0; m.mana = 2;
  castSpell(*lv, p);
  check(fx.heard("Not enough mana") && near(m.mana, 2), "not enough mana: a fizzle");
  // Mend at full health
  p.stats["spells"].push_back("heal"); p.stats["spells"].push_back("ward"); p.stats["spells"].push_back("flames");   // (Home Teleport is a starter)
  pickSpell(*lv, p, "heal");
  m.castCd = 0; m.mana = 20;
  castSpell(*lv, p);
  check(fx.heard("You are not hurt") && near(m.mana, 20), "Mend when you're not hurt: no cost");
  // Ward soaks harm
  pickSpell(*lv, p, "ward"); m.castCd = 0;
  castSpell(*lv, p);
  check(near(m.ward, 6) && fx.heard("Warded (6 harm)"), "Ward: 6 harm at power 1");
  json src{{"type", "mob"}};
  float left = magicIncomingDamage(*lv, p, 4, src);
  check(near(left, 0) && near(m.ward, 2), "the ward soaks a blow of 4");
  left = magicIncomingDamage(*lv, p, 5, src);
  check(near(left, 3) && m.ward == 0 && fx.heard("Your ward breaks"), "...and breaks on the next");
  m.stoneT = 10;
  json s2{{"type", "mob"}, {"knock", 4}};
  left = magicIncomingDamage(*lv, p, 10, s2);
  check(near(left, 6.6f) && near(s2["knock"].get<float>(), 1), "Stoneskin: a third less harm, a quarter of the knockback");
  m.stoneT = 0;
  // a spellcraft spell bare-handed: Flames at a skeleton close by
  p.inv[0].clear();
  sk->pos = p.pos + vec3(0, 0, -2.5f); sk->hp = sk->maxHp; sk->data.erase("burnT");
  pickSpell(*lv, p, "flames"); m.castCd = 0; m.mana = 20;
  castQuick(*lv, p);
  // bare: power 0.7 -> max(1, round(3.5 * 0.7 * skill)) = 2 or 3 (Magic is a few levels up by now: the studied tome)
  check((near(sk->hp, sk->maxHp - 2) || near(sk->hp, sk->maxHp - 3)) && near(m.mana, 15), "Flames without a staff (Z): weaker (2-3), 5 mana");
  // the old spells cast bare-handed too now (Firebolt needed a staff, so a new player could never start)
  pickSpell(*lv, p, "firebolt"); m.castCd = 0; m.mana = 20;
  castQuick(*lv, p);
  bool bolt2 = false; for (auto& e : lv->entities()) bolt2 |= e->type == "spell_bolt" && !e->removed;
  check(bolt2 && near(m.mana, 16, 0.05), "Firebolt without a staff (Z): a bolt, 4 mana");
  // Home Teleport has its own ten-minute cooldown
  pickSpell(*lv, p, "homeport"); m.castCd = 0;
  lv->info.spawn = vec3(10.5f, 600, 10.5f);
  castQuick(*lv, p);
  check(fx.heard("Home again") && near(p.pos.x, 10.5f), "Home Teleport to the world spawn");
  m.castCd = 0; castQuick(*lv, p);
  check(fx.heard("Home Teleport is ready in"), "...once every ten minutes");

  // ---- effects and potions ----
  giveEffect(*lv, p, "speed", 180, 0);
  check(near(effectSpeedFactor(p), 1.2f) && near(effectTime(p, "speed"), 180), "Swiftness: 20% faster");
  giveEffect(*lv, p, "speed", 90, 1);
  check(near(effectSpeedFactor(p), 1.4f) && effectLevel(p, "speed") == 1, "Swiftness II replaces I");
  lv->tick(1.0);
  check(near(effectTime(p, "speed"), 179, 0.01), "effects count down (II kept I's longer time, as the original)");
  p.hp = 10;
  ItemStack heal("potion_heal", 1);
  drinkPotion(*lv, p, heal);
  check(near(p.hp, 18) && heal.id == "glass_bottle", "Potion of Healing: 4 hearts, the bottle comes back");
  check(potionTooltip("potion_swift_long") == "Speed (8:00)" && potionTooltip("splash_potion_heal_strong") == "Heals 8 hearts (less at the edge)", "potion tooltips");
  ItemStack milk("milk_bucket", 1); p.inv[1] = milk; p.selected = 1;
  bus.emit("itemUse", json::array({"Mage", "milk_bucket", 0, 0, 0, -1}));
  check(effectsOn(p).empty(), "milk washes every effect away");
  p.selected = 0;
  // a splash potion of harming on a skeleton heals it (undead)
  sk->hp = 5;
  splashPotionAt(*lv, 0, sk->pos + vec3(0, 1, 0), "splash_potion_harm", &p);
  check(sk->hp > 5, "Splash Harming heals the undead");

  // ---- brewing ----
  check(brewResult("potion_water", "nether_wart_item") == "potion_awkward" && brewResult("potion_awkward", "sugar") == "potion_swift" &&
        brewResult("potion_swift", "redstone") == "potion_swift_long" && brewResult("potion_swift", "fermented_spider_eye") == "potion_slow" &&
        brewResult("potion_swift", "gunpowder") == "splash_potion_swift" && brewResult("potion_awkward", "ghast_tear") == "potion_regen", "brewing recipes (+ the ghast tear)");
  World& w = lv->world(0);
  w.stream({{p.pos, 1, false}}, 50);
  for (int i = 0; i < 400 && !w.isLoaded(0, 700, 0); i++) { w.stream({{p.pos, 1, false}}, 50); w.pumpMain(50); std::this_thread::sleep_for(std::chrono::milliseconds(10)); }
  // a staff aimed at something with a use of its own: that use, not a spell (your grave, a lever, a table)
  {
    World& ww = lv->world();
    const ivec3 g(4, 700, 4);
    const ItemStack keep0 = p.inv[0]; const int keepSel = p.selected;
    p.inv[0] = ItemStack("apprentice_staff", 1); p.selected = 0;
    const float mana0 = magicState(*lv, p).mana;
    for (const char* k : {"grave", "lever", "crafting_table"}) {
      ww.setBlock(g.x, g.y, g.z, reg().blockId(k));
      magicState(*lv, p).castCd = 0;
      bus.emit("itemUse", json::array({"Mage", "apprentice_staff", g.x, g.y, g.z, 2}));
      check(near(magicState(*lv, p).mana, mana0), std::string("a staff used on a ") + k + " doesn't cast");
    }
    p.sneaking = true;
    const int sp0 = p.stats.value("spell", 0);
    bus.emit("itemUse", json::array({"Mage", "apprentice_staff", g.x, g.y, g.z, 2}));
    check(p.stats.value("spell", 0) == sp0, "sneak-use on a crafting table (to pick it up) doesn't change your spell");
    p.sneaking = false;
    ww.setBlock(g.x, g.y, g.z, AIR);
    p.inv[0] = keep0; p.selected = keepSel;
  }
  check(w.isLoaded(0, 700, 0), "a chunk to brew in");
  w.setBlock(2, 700, 2, reg().blockId("brewing_stand"));
  json& be = brewEntity(w, 2, 700, 2);
  for (int i = 0; i < 3; i++) be["items"][i] = ItemStack("potion_water", 1).toJson();
  be["items"][3] = ItemStack("nether_wart_item", 2).toJson();
  be["items"][4] = ItemStack("cinder_powder", 1).toJson();
  check(brewStatus(be) == "", "a stand ready to brew");
  for (int i = 0; i < 6; i++) lv->tick(1.0);
  json* e2 = w.blockEntity(2, 700, 2);
  check(e2 && e2->value("t", 0.0) > 0 && (*e2)["items"][4].is_null() && e2->value("fuel", 0) == 20 && brewStatus(*e2) == "Brewing\xE2\x80\xA6", "cinder powder lit it: 20 brews");
  for (int i = 0; i < 7; i++) lv->tick(1.0);
  e2 = w.blockEntity(2, 700, 2);
  check(e2 && (*e2)["items"][0]["id"] == "potion_awkward" && (*e2)["items"][2]["id"] == "potion_awkward" && (*e2)["items"][3]["n"] == 1 && e2->value("fuel", 0) == 19, "twelve seconds later: three awkward potions, fuel 19");
  check(skillXp(p, "alchemy") == 105, "Alchemy +35 a potion for the brewer nearby");

  // ---- enchanting at the table ----
  p.level = 30; p.xp = 0;
  ItemStack pick("diamond_pickaxe", 1), lapis("lapis_lazuli", 5);
  p.stats["enchSeed"] = 12345u;
  std::string why = enchApplyOffer(*lv, p, pick, lapis, 2, 15, vec3(0, 700, 0), nullptr);
  check(why.empty() && enchLv(pick, "eff") == 4 && p.level == 27 && lapis.n == 2 && skillXp(p, "alchemy") == 105 + 40 + 90, "the third offer: Efficiency IV for 3 levels and 3 lapis (+ Alchemy)");
  check(near(enchMiningBonus(pick), 17), "Efficiency IV: +17 speed");
  ItemStack sw("iron_sword", 1), lp2("lapis_lazuli", 1);
  p.level = 0;
  why = enchApplyOffer(*lv, p, sw, lp2, 0, 0, vec3(0), nullptr);
  check(!why.empty() && why.rfind("You need level", 0) == 0, "not enough levels: the original's warning");

  // ---- skills from breaking ----
  double mx0 = skillXp(p, "mining");
  onBlockBroken(*lv, p, 5, 700, 5, reg().block(reg().blockId("iron_ore")), 0, true, false);
  check(skillXp(p, "mining") - mx0 == 32, "iron ore: +32 Mining");
  onBlockBroken(*lv, p, 5, 700, 5, reg().block(reg().blockId("iron_ore")), 0, true, true);
  check(skillXp(p, "mining") - mx0 == 32, "a block you put there yourself gives nothing (0.9.0.24)");

  // ---- the journal ----
  Story s = storyOf(*lv, p);
  check(s.ch.size() == 13 && s.cur == 0 && s.ch[0].t == "A Village at the Edge", "the journal starts at the village");
  p.stats["vseen"] = json{{"v1", 1}};
  s = storyOf(*lv, p);
  check(s.cur == 1 && s.ch[0].done, "...and moves on once you find one");

  // ---- commands ----
  CommandSource cs; cs.level = lv.get(); cs.player = &p; cs.name = p.name;
  std::string r = runCommand(*lv, cs, "/learn all");
  check(knownSpells(p).size() == 29, "/learn all (" + r + ")");

  // ---- the passive skill trees (sim/skilltree.h; data/skilltree.json) ----
  if (!skillTrees().empty()) {
    const SkillTree* W = nullptr; for (auto& t : skillTrees()) if (t.key == "warrior") W = &t;
    const TreeNode* start = nullptr; if (W) for (auto& n : W->nodes) if (n.start) start = &n;
    check(W && W->nodes.size() == 40, "the Knight tree: a start, three arms of six, a sprig of three and a mastery road of four on each");
    check(start && start->id == "warrior", "Knight start id stays warrior");
    {
      int armsUp = 0;
      if (W) for (const TreeNode& n : W->nodes) if (!n.start && n.y < -10.f) armsUp++;
      check(W && armsUp == (int)W->nodes.size() - 1, "the Knight tree is a Y: every arm leaves the start up the page");
    }
    {
      bool unique = true, mageOnHit = true, banned = false;
      std::string why;
      static const char* BAN[] = {
        "Last Stand", "Afterimage", "Thick Hide", "Light Feet", "Deep Breath", "Night Oil", "Kind Rest",
        "Wider Cut", "Hotter Word", "Deeper Cold", "Short Rest", "Ready Again", "Spring", "Bound",
        "Lessons Stick", "Quick Study", "Double Pouch", "Cut Purse", "Spark", "Kindling", "Numb Air", "Ember", "Rime", "Nick"
      };
      for (const SkillTree& t : skillTrees()) {
        std::map<std::string, std::string> titles, sigs;
        for (const TreeNode& n : t.nodes) {
          if (!n.start && titles.count(n.title)) { unique = false; why += " title " + n.title; }
          titles[n.title] = n.id;
          std::string sig;
          for (const auto& b : n.bonus) sig += b.attr + ":" + std::to_string(b.v) + ":" + std::to_string(b.pct) + ";";
          if (!n.start && !sig.empty() && sigs.count(sig)) { unique = false; why += " clone " + n.id + "/" + sigs[sig]; }
          if (!sig.empty()) sigs[sig] = n.id;
          if (t.key == "mage") for (const auto& b : n.bonus)
            if (b.attr == "burn_chance" || b.attr == "slow_chance" || b.attr == "bleed_chance" || b.attr == "poison_chance") {
              mageOnHit = false; why += " mage " + n.id + " " + b.attr;
            }
          for (const char* b : BAN) if (n.title == b) { banned = true; why += " banned " + n.title; }
        }
      }
      check(unique, "every tree node has its own title and its own bonus" + why);
      check(mageOnHit, "mage nodes use spell verbs, not melee-on-hit chances" + why);
      check(!banned, "no leftover clone or imported titles" + why);
    }
    int nTrees = 0, keystones = 0; bool fat = true, named = true;
    for (const SkillTree& t : skillTrees()) {
      nTrees++;
      for (const TreeNode& n : t.nodes) {
        if (n.title.empty() || n.desc.empty() || n.desc.find('(') != std::string::npos) named = false;
        for (const std::string& tg : n.tags) if (tg == "Keystone") keystones++;
        for (auto& b : n.bonus) {
          if (b.attr.rfind("grant_spell.", 0) == 0) continue;
          if (b.attr == "venom_undead" || b.attr == "venom_lethal") continue;
          if (b.pct && std::fabs(b.v) + 1e-5f < 0.04f) fat = false;
          if (!b.pct && std::fabs(b.v) + 1e-5f < 1.f) fat = false;
        }
      }
    }
    check(nTrees == 4, "four path trees");
    check(keystones == 12, "three keystones on each tree");
    check(named, "every node has a title and plain words");
    check(fat, "every bonus is fat enough to feel");
    if (W) {
      treeReset(p);
      const int before = treePointsEarned(p);
      for (auto& sk : magicData().skills) skillGain(*lv, p, sk.key, 200000);
      check(treePointsEarned(p) > before && treePointsEarned(p) >= 10, "skill levels earn tree points (" + std::to_string(treePointsEarned(p)) + ")");
      const float hp0 = p.maxHp;
      check(start && !treeLearn(p, "warrior", start->links.empty() ? start->id : start->links[0]) , "a node not joined to anything can't be learnt first");
      check(start && treeLearn(p, "warrior", start->id), "the tree's start can be");
      check(p.maxHp > hp0 && treeAttr(p, "damage") > 0, "and its bonuses apply (health " + std::to_string((int)hp0) + " -> " + std::to_string((int)p.maxHp) + ", damage +" + std::to_string(treeAttr(p, "damage")) + ")");
      check(start && !start->links.empty() && treeLearn(p, "warrior", start->links[0]), "then a node joined to it");
      const SkillTree* R = nullptr; for (auto& t : skillTrees()) if (t.key == "ranger") R = &t;
      const TreeNode* rs = nullptr; if (R) for (auto& n : R->nodes) if (n.start) rs = &n;
      check(rs && !treeLearn(p, "ranger", rs->id), "one class at a time: not the ranger's start as well");
      treeReset(p);
      check(treePointsSpent(p) == 0 && p.maxHp == hp0, "a reset gives the points back");
      p.stats["tree"]["nodes"] = json::array({"warrior", "warrior_159"});
      check(treeSanitise(p) == 1 && treeHas(p, "warrior") && !treeHas(p, "warrior_159"), "an old import id is dropped; the Knight start stays");
      p.stats["tree"]["nodes"] = json::array({"warrior", "warrior_159"});
      p.recalcMax();
      check(treeHas(p, "warrior") && !treeHas(p, "warrior_159"), "recalc drops old ids too, as a load would");
      treeReset(p);
      check(treeLearn(p, "warrior", "warrior"), "start again for a keystone");
      bool might = true;
      for (const char* id : {"w_might1", "w_might2", "w_might3", "w_might4", "w_might5", "w_might6"})
        if (!treeLearn(p, "warrior", id)) might = false;
      check(might && treeHas(p, "w_might6"), "the Might keystone can be learnt");
      const int iG = W->find("w_guard6"), iW = W->find("w_wound6");
      check(iG >= 0 && !treeWhyNot(p, *W, W->nodes[iG]).empty() && iW >= 0 && !treeWhyNot(p, *W, W->nodes[iW]).empty(),
            "one Keystone: the other two are refused");
      TreeNode sample; sample.title = "Keen";
      check(treeNodeGainLine(sample) == "Keen", "a node's toast is its title");
      sample.title.clear();
      check(treeNodeGainLine(sample) == "Learnt", "a nameless node still has a line");
    }
  }

  // ---- scrolls, spellbooks and the inscription table (sim/spell_items.h, docs/MAGIC_MERGE.md) ----
  {
    ItemStack sc = makeScroll("firebolt", 5);
    check(sc.id == "spell_scroll" && stackName(sc).find("Firebolt V (Rare)") != std::string::npos, "a scroll is named for its spell, rank and rarity (" + stackName(sc) + ")");
    check(std::string(spellRarityName(1)) == "Common" && std::string(spellRarityName(4)) == "Uncommon" && std::string(spellRarityName(10)) == "Legendary", "rarity by rank: I-II Common ... IX-X Legendary");
    ItemStack book("apprentice_spellbook", 1);
    ItemStack a1 = makeScroll("firebolt", 2), a2 = makeScroll("frost", 1), a3 = makeScroll("heal", 1), a4 = makeScroll("blink", 1);
    check(inscribeScroll(book, a1).empty() && inscribeScroll(book, a2).empty() && inscribeScroll(book, a3).empty() && a1.empty() && bookSpells(book).size() == 3, "an apprentice's book takes three spells (each scroll used up)");
    check(!inscribeScroll(book, a4).empty() && !a4.empty(), "...and no fourth");
    ItemStack low = makeScroll("firebolt", 1), high = makeScroll("firebolt", 6);
    check(!inscribeScroll(book, low).empty() && inscribeScroll(book, high).empty() && bookSpells(book)[0].second == 6, "a scroll of a spell already in it only goes over a lower rank");
    ItemStack out; check(extractSpell(book, 1, out).empty() && isScroll(out) && out.tag.value("spell", std::string()) == "frost" && bookSpells(book).size() == 2, "a spell taken back out as a scroll");
    ItemStack mb("mage_spellbook", 1); ItemStack fb = makeScroll("fireball", 8); inscribeScroll(mb, fb);
    p.offhand[0] = mb;
    check(effectiveSpellRank(p, "fireball") == 8 && bookRank(p, "fireball") == 8, "a book in the off hand: its spells at its ranks");
    p.offhand[0].clear();
    MagicState& mm = magicState(*lv, p); mm.castCd = 0; mm.mana = manaMax(p);
    for (auto& e : lv->entities()) if (e->type == "spell_bolt") e->removed = true;
    const float mana0 = mm.mana;
    ItemStack rd = makeScroll("firebolt", 3);
    const bool cast = readScroll(*lv, p, rd);
    bool bolt2 = false; for (auto& e : lv->entities()) bolt2 |= e->type == "spell_bolt" && !e->removed;
    check(cast && rd.empty() && bolt2 && near(mm.mana, mana0, 0.01), "reading a scroll casts it (a bolt), without mana, and uses it up");
    ItemStack paper("paper", 2), lap("lapis_lazuli", 2), w;
    check(writeScroll(p, "firebolt", paper, lap, w).empty() && isScroll(w) && paper.n == 1 && lap.n == 1, "writing a scroll of a spell you know: a paper and a lapis");
    json keep = p.stats["spells"]; json only = json::array(); for (auto& k : keep) if (k != "entangle") only.push_back(k); p.stats["spells"] = only;
    ItemStack wb("apprentice_spellbook", 1); ItemStack en = makeScroll("entangle", 2); inscribeScroll(wb, en); p.offhand[0] = wb;
    check(!writeScroll(p, "entangle", paper, lap, w).empty(), "...not one you only carry in a book");
    p.offhand[0].clear(); p.stats["spells"] = keep;
  }
  // ---- gem sockets: gear and a gem together in the grid; the gem's bonus while it's held or worn ----
  {
    ItemStack sw("iron_sword", 1); sw.tag = json{{"en", {{"sharp", 2}}}};
    std::vector<ItemStack> grid(4); grid[0] = sw; grid[1] = ItemStack("ruby", 1);
    CraftMatch cm = matchGrid(grid, 2);
    ItemStack got = cm.ok ? cm.result() : ItemStack();
    check(cm.ok && got.id == "iron_sword" && gearGems(got).size() == 1 && gearGems(got)[0] == "ruby" && got.tag["en"]["sharp"] == 2, "an iron sword and a ruby in the grid: the ruby set in its socket, its enchantment kept");
    const float d0 = treeAttrPct(p, "damage");
    p.inv[0] = got; p.selected = 0;
    check(near(treeAttrPct(p, "damage") - d0, 0.05f), "held, the ruby adds 5% damage");
    grid[0] = got; grid[1] = ItemStack("sapphire", 1);
    check(!matchGrid(grid, 2).ok, "an iron sword has one socket: no second gem");
    check(gearSockets(ItemStack("diamond_sword", 1)) == 2 && gearSockets(ItemStack("stone", 1)) == 0 && gemSocketsLine(got).find("Ruby") != std::string::npos, "a diamond sword has two sockets, a stone none; the tooltip names the gem");
    p.inv[0].clear();
  }

  // ---- cast types: a long cast winds up, then goes off by itself ----
  {
    MagicState& mm = magicState(*lv, p);
    p.inv[0] = ItemStack("apprentice_staff", 1); p.selected = 0; mm.castCd = 0; mm.mana = manaMax(p); mm.windK.clear();
    pickSpell(*lv, p, "fireball");
    const float mana0 = mm.mana;
    castHand(*lv, p, 0);
    check(mm.windK == "fireball" && near(mm.mana, mana0, 0.01) && magicData().spell("fireball")->cast == "long", "Fireball is a long cast: it winds up first (no mana spent yet)");
    for (int i = 0; i < 70 && !mm.windK.empty(); i++) lv->tick(TICK_DT);
    check(mm.windK.empty() && mm.mana < mana0 - 10, "...and goes off when its cast time is up (mana " + std::to_string((int)mana0) + " -> " + std::to_string((int)mm.mana) + ")");
    pickSpell(*lv, p, "firebolt"); mm.castCd = 0;
    const float m1 = mm.mana; castHand(*lv, p, 0);
    check(mm.windK.empty() && mm.mana < m1, "Firebolt is instant");
  }

  // ---- each hand on its own: the left casts right after the right, its own time between casts; bolts leave the hand ----
  {
    MagicState& mm = magicState(*lv, p);
    p.inv[0].clear(); p.offhand[0].clear(); mm.castCd = mm.castCdL = 0; mm.mana = manaMax(p); mm.windK.clear();
    pickSpell(*lv, p, "firebolt"); setOffSpell(*lv, p, "frost");
    for (auto& e : lv->entities()) if (e->type == "spell_bolt") e->removed = true;
    lv->tick(TICK_DT);
    const float m0 = mm.mana;
    castHand(*lv, p, 0);
    const float m1 = mm.mana, cdR = mm.castCd;
    castHand(*lv, p, 1);
    check(m1 < m0 && mm.mana < m1 && mm.castCd > 0 && mm.castCdL > 0 && near(mm.castCd, cdR, 0.001), "the right hand casts, and the left straight after it (each its own wait: right " + std::to_string(mm.castCd) + ", left " + std::to_string(mm.castCdL) + ")");
    const float m2 = mm.mana; castHand(*lv, p, 1);
    check(near(mm.mana, m2, 0.001), "...but not the left again before its own wait is over");
    const vec3 r(std::cos(p.yaw), 0, -std::sin(p.yaw));
    float sideR = 0, sideL = 0; int nb = 0;
    for (auto& e : lv->entities()) if (!e->removed && e->type == "spell_bolt") {
      auto* b = dynamic_cast<SpellBolt*>(e.get()); if (!b) continue;
      const float sd = glm::dot(b->pos - p.pos, r);
      if (b->spell == "firebolt") sideR = sd; else if (b->spell == "frost") sideL = sd;
      nb++;
    }
    check(nb >= 2 && sideR > 0.15f && sideL < -0.15f, "each bolt leaves its own hand (firebolt " + std::to_string(sideR) + " to the right, frost shard " + std::to_string(sideL) + " to the left)");
  }

  // ---- two-handed casting: each free hand's spell on its own button (attack the right, use the left), both at once dual ----
  {
    MagicState& mm = magicState(*lv, p);
    auto bolts = [&]() { std::vector<SpellBolt*> v; for (auto& e : lv->entities()) if (!e->removed && e->type == "spell_bolt") if (auto* b = dynamic_cast<SpellBolt*>(e.get())) v.push_back(b); return v; };
    auto clearBolts = [&]() { for (auto& e : lv->entities()) if (e->type == "spell_bolt") e->removed = true; lv->tick(TICK_DT); };
    auto fresh = [&]() { mm.castCd = mm.castCdL = 0; mm.mana = manaMax(p); mm.windK.clear(); p.stats.erase("spellCd"); clearBolts(); };
    p.inv[0].clear(); p.offhand[0].clear(); p.selected = 0;
    pickSpell(*lv, p, "firebolt"); p.stats["spellOff"] = "frost";
    check(handCasts(p, 0) && handCasts(p, 1), "both hands empty, a spell readied in each: both cast");
    toggleRightSpell(*lv, p, "firebolt");
    check(!handCasts(p, 0) && !rightSpellReady(p), "the spellbook on the readied spell again: the right hand emptied (a fist again)");
    toggleRightSpell(*lv, p, "firebolt");
    check(handCasts(p, 0), "...and readied again");
    p.inv[0] = ItemStack("iron_sword", 1);
    check(!handCasts(p, 0) && handCasts(p, 1), "a sword in the right hand: the right swings, the left still casts");
    p.inv[0].clear(); p.offhand[0] = ItemStack("shield", 1);
    check(handCasts(p, 0) && !handCasts(p, 1), "a shield in the left hand: the left doesn't cast");
    p.offhand[0].clear();
    PlayerController pc(*lv, p);
    pc.target.hit = false; pc.targetEnt = 0;
    fresh();
    PlayerInput in; in.attackPressed = in.attack = true;
    pc.handCasting(TICK_DT, in, nullptr);
    check(bolts().empty() && !in.attackPressed && !in.attack, "attack with the right hand's spell: the press is the spell's (a moment to see if the left joins)");
    for (int i = 0; i < 8; i++) { in = PlayerInput(); in.attack = true; pc.handCasting(TICK_DT, in, nullptr); }
    auto b1 = bolts();
    check(b1.size() == 1 && b1[0]->spell == "firebolt", "...then the right hand casts its firebolt (no punch)");
    for (int i = 0; i < 60; i++) { in = PlayerInput(); in.attack = true; mm.castCd = std::max(0.f, mm.castCd - (float)TICK_DT); pc.handCasting(TICK_DT, in, nullptr); }
    check(bolts().size() >= 2, "held, the attack spell keeps coming (" + std::to_string(bolts().size()) + " bolts)");
    in = PlayerInput(); pc.handCasting(TICK_DT, in, nullptr);
    fresh();
    in = PlayerInput(); in.usePressed = in.use = true;
    pc.handCasting(TICK_DT, in, nullptr);
    for (int i = 0; i < 8; i++) { in = PlayerInput(); in.use = true; pc.handCasting(TICK_DT, in, nullptr); }
    in = PlayerInput(); pc.handCasting(TICK_DT, in, nullptr);
    auto b2 = bolts();
    check(b2.size() == 1 && b2[0]->spell == "frost", "use casts the left hand's frost shard");
    fresh();
    p.stats["spellOff"] = "firebolt";   // the same spell in both hands
    in = PlayerInput(); in.attackPressed = in.attack = true; pc.handCasting(TICK_DT, in, nullptr);
    in = PlayerInput(); in.attack = true; in.usePressed = in.use = true; pc.handCasting(TICK_DT, in, nullptr);
    in = PlayerInput(); pc.handCasting(TICK_DT, in, nullptr);
    const vec3 r(std::cos(p.yaw), 0, -std::sin(p.yaw));
    int right = 0, left = 0; for (auto* b : bolts()) { const float sd = glm::dot(b->pos - p.pos, r); if (b->spell == "firebolt") (sd > 0.15f ? right : sd < -0.15f ? left : right) += sd > 0.15f || sd < -0.15f ? 1 : 0; }
    check(right == 1 && left == 1, "both buttons together, the same spell: a dual cast, a firebolt out of each hand");
    float dmg = 0; for (auto* b : bolts()) dmg += b->dmg;
    check(dmg > 6 * 1.2f * 0.7f, "...together stronger than one (" + std::to_string(dmg) + ")");
    in = PlayerInput(); in.attackPressed = in.attack = true; pc.target.hit = true; pc.target.id = reg().blockId("stone");
    fresh(); pc.handCasting(TICK_DT, in, nullptr);
    check(in.attackPressed && bolts().empty(), "attack on a block within reach, hand empty: it digs (no spell)");
    pc.target.hit = false;
    {   // a staff: anywhere it casts, but not at something for using (your grave, a chest, a lever): that's used
      const ItemStack keep = p.inv[p.selected]; p.inv[p.selected] = ItemStack("apprentice_staff", 1);
      for (const char* k : {"grave", "chest", "lever"}) {
        in = PlayerInput(); in.attackPressed = in.attack = true; pc.target.hit = true; pc.target.id = reg().blockId(k);
        fresh(); pc.handCasting(TICK_DT, in, nullptr);
        check(in.attackPressed && bolts().empty(), std::string("a staff's attack at a ") + k + ": no spell, the block's own");
      }
      in = PlayerInput(); in.attackPressed = in.attack = true; pc.target.hit = true; pc.target.id = reg().blockId("stone");
      fresh(); pc.handCasting(TICK_DT, in, nullptr);
      check(!in.attackPressed, "a staff's attack at stone: the spell (as ever)");
      check(interactable(reg().blockId("grave")) && interactable(reg().blockId("lever")), "a grave and a lever are for using");
      p.inv[p.selected] = keep; pc.target.hit = false;
      for (int i = 0; i < 20; i++) lv->tick(TICK_DT);
    }
    // ---- the quick spell (Morrowind): its own button, a heal with a sword and a shield in hand ----
    p.inv[0] = ItemStack("iron_sword", 1); p.offhand[0] = ItemStack("shield", 1);
    fresh();
    setQuickSpell(*lv, p, "heal");
    p.hp = p.maxHp - 8;
    const float hp0 = p.hp;
    castQuickSpell(*lv, p);
    check(quickSpell(p) == "heal" && p.hp > hp0, "the quick spell heals with a sword and a shield in hand (" + std::to_string((int)hp0) + " -> " + std::to_string((int)p.hp) + ")");
    p.inv[0].clear(); p.offhand[0].clear(); p.stats["spellOff"] = "frost";
  }

  // ---- fire takes where fire strikes: a firebolt, lightning, a flaming arrow (sim/blockfx.h igniteAt) ----
  {
    World& w = lv->world(0);
    const BlockId stone = reg().blockId("stone"), FIRE = reg().blockId("fire"), tnt = reg().blockId("tnt"), water = reg().blockId("water");
    for (int x = 4; x < 14; x++) for (int z = 4; z < 14; z++) { w.setBlock(x, 710, z, stone); for (int y = 711; y < 718; y++) w.setBlock(x, y, z, AIR); }
    igniteAt(*lv, 0, vec3(6.5f, 711.05f, 6.5f), vec3(0, -1, 0));
    check(FIRE && w.getBlock(6, 711, 6) == FIRE, "fire striking the ground: a fire on top of it");
    w.setBlock(10, 711, 10, tnt);
    igniteAt(*lv, 0, vec3(10.5f, 711.9f, 10.5f), vec3(0, -1, 0));
    bool primed = false; for (auto& e : lv->entities()) primed |= !e->removed && e->type == "tnt";
    check(w.getBlock(10, 711, 10) != tnt && primed, "...on TNT: it's lit");
    for (auto& e : lv->entities()) if (e->type == "tnt") e->removed = true;
    w.setBlock(12, 710, 12, water);
    check(!igniteAt(*lv, 0, vec3(12.5f, 711.05f, 12.5f), vec3(0, -1, 0)) && w.getBlock(12, 711, 12) != FIRE, "...never on water");
    auto b = std::make_unique<SpellBolt>();
    b->realm = 0; b->spell = "firebolt"; b->caster = p.id; b->pos = vec3(8.5f, 714.5f, 8.5f); b->vel = vec3(0, -26, 0); b->dmg = 6;
    SpellBolt* bp = static_cast<SpellBolt*>(lv->spawn(std::move(b)));
    for (int i = 0; i < 30 && !bp->removed; i++) bp->tick(*lv, TICK_DT);
    check(w.getBlock(8, 711, 8) == FIRE, "a firebolt into the ground sets it alight");
  }

  // ---- creature levels: set once from the party near it, elites, +8% health / +5% damage a level, a party's fight ----
  {
    const json keepSkills = p.stats.value("skills", json::object());
    json sk = json::object(); for (auto& d : magicData().skills) sk[d.key] = skillXpFor(20); p.stats["skills"] = sk;
    const int L = playerCombatLevel(p);
    const int want = 14 * 20 / 12 + progressMobLevels(progressTier(p));
    check(L == want, "all fourteen skills at 20: combat level " + std::to_string(L));
    check(L < 14 * 20 / 8, "the land trails a matching-every-eight-levels formula (" + std::to_string(L) + ")");
    int lo = 999, hi = 0, elites = 0, plain = 0, plainOk = 0; float base = 0;
    for (int i = 0; i < 300; i++) {
      Entity* z = spawnCreature(*lv, "skeleton", 0, p.pos + vec3(3, 0, 3));
      if (!z) continue;
      if (base == 0) base = z->maxHp;
      mobLevelUpdate(*lv, *z);
      const bool el = z->data.value("elite", false);
      if (el) elites++;
      else { plain++; lo = std::min(lo, z->mobLevel); hi = std::max(hi, z->mobLevel); if (near(z->maxHp, base * mobLevelHp(z->mobLevel), 0.01)) plainOk++; }
      z->removed = true;
    }
    lv->tick(TICK_DT);
    check(lo >= L - 1 && hi <= L + 2 && lo < hi, "a skeleton's level: the party's, give or take (" + std::to_string(lo) + ".." + std::to_string(hi) + " for level " + std::to_string(L) + ")");
    check(plainOk == plain, "...its health +8% a level (" + std::to_string(plainOk) + " of " + std::to_string(plain) + ")");
    check(elites >= 5 && elites <= 50, "about one in fourteen an elite (" + std::to_string(elites) + " of 300)");
    Entity* z = spawnCreature(*lv, "skeleton", 0, p.pos + vec3(3, 0, 3));
    z->data["lvlSet"] = false; mobLevelUpdate(*lv, *z);
    const int zl = z->mobLevel; const float hp1 = z->maxHp;
    mobLevelUpdate(*lv, *z);
    check(z->mobLevel == zl && near(z->maxHp, hp1, 0.01), "its level is set once (not again each time it's looked at)");
    check(near(combatRpgMobScale(*z, 10), 10 * mobLevelDmg(zl) * (z->data.value("elite", false) ? bal::ELITE_DMG : 1.f), 0.01), "its blows +5% a level (softer past level 20: sim/balance.h)");
    check(mobXpScale(*z) > 1.5f, "killing it is worth more experience (x" + std::to_string(mobXpScale(*z)) + ")");
    auto friendP = std::make_unique<Player>(); friendP->name = "Friend"; friendP->mode = "survival"; friendP->pos = p.pos + vec3(6, 0, 0); friendP->noGravity = true;
    Player& f2 = *static_cast<Player*>(lv->spawn(std::move(friendP)));
    z->hp = z->maxHp * 0.5f;
    mobLevelUpdate(*lv, *z);
    check(near(z->maxHp, hp1 * 1.4f, 0.05) && near(z->hp / z->maxHp, 0.5f, 0.01), "a second player near: its health x1.4, as wounded as it was");
    check(z->mobLevel == zl, "...its level kept");
    f2.removed = true; f2.pos = vec3(1e4f, 700, 1e4f);
    mobLevelUpdate(*lv, *z);
    check(near(z->maxHp, hp1, 0.05), "they leave: back as it was");
    z->removed = true; lv->tick(TICK_DT);
    p.stats["skills"] = keepSkills;
  }

  printf("[spell ranks: a long road to mastery]\n");
  {
    json keepX = p.stats.contains("spellXp") ? p.stats["spellXp"] : json::object();
    auto rankAfter = [&](double casts) { p.stats["spellXp"] = json{{"fireball", casts * 14 * 6}}; return spellRank(p, "fireball"); };
    check(rankAfter(10) == 2, "ten fireballs: rank II (" + std::to_string(rankAfter(10)) + ")");
    check(rankAfter(39) <= 4, "39 fireballs (mastery before): rank IV at most (" + std::to_string(rankAfter(39)) + ")");
    check(rankAfter(150) < 10 && rankAfter(150) >= 5, "150: well along, not yet mastered (" + std::to_string(rankAfter(150)) + ")");
    check(rankAfter(300) == 10, "about three hundred: mastered");
    p.stats["spellXp"] = keepX;
  }

  printf("[the skill perks: each does what its description says (data/magic.json, numbers in sim/balance.h)]\n");
  {
    const json keepSk = p.stats.value("skills", json::object());
    const vec3 keepPos = p.pos;
    p.pos = vec3(40.5f, 700, 40.5f);
    auto noSkills = [&]() { p.stats["skills"] = json::object(); };
    auto setSkill = [&](const char* k, int L) { json sk = p.stats.value("skills", json::object()); sk[k] = skillXpFor(L); p.stats["skills"] = sk; };
    auto rate = [](int n, const std::function<bool()>& f) { int k = 0; for (int i = 0; i < n; i++) k += f() ? 1 : 0; return k / (double)n; };
    auto plain = [&](const char* type, vec3 at) -> Creature* {
      auto* c = dynamic_cast<Creature*>(spawnCreature(*lv, type, 0, at));
      if (c) { c->data.erase("armor"); c->variant = ""; c->hp = c->maxHp = 40; c->invulnT = 0; }
      return c;
    };
    noSkills();
    // ---- Woodcutting ----
    {
      std::map<std::string, int> logs{{"birch_log", 10}}, extras;
      woodcuttingFelled(p, logs, extras, "birch_sapling");
      check(logs["birch_log"] == 10 && !extras.count("birch_sapling"), "no Woodcutting perks: a felled tree's logs as they were, no sapling promised");
      setSkill("woodcutting", 30);
      woodcuttingFelled(p, logs, extras, "birch_sapling");
      check(extras["birch_sapling"] == 1 && logs["birch_log"] == 10, "Forester: a felled tree always leaves a sapling");
      woodcuttingFelled(p, logs, extras, "birch_sapling");
      check(extras["birch_sapling"] == 1, "Forester: ...one, not one more when it already dropped one");
      setSkill("woodcutting", 60);
      std::map<std::string, int> l2{{"birch_log", 10}}, e2;
      woodcuttingFelled(p, l2, e2, "birch_sapling");
      check(l2["birch_log"] == 12, "Lumberjack: a fifth more logs (10 -> " + std::to_string(l2["birch_log"]) + ")");
      double avg = 0; for (int i = 0; i < 4000; i++) { std::map<std::string, int> l3{{"birch_log", 3}}, e3; woodcuttingFelled(p, l3, e3, ""); avg += l3["birch_log"]; }
      avg /= 4000;
      check(avg > 3.5 && avg < 3.7, "Lumberjack: three logs give 3.6 on average (" + std::to_string(avg) + ")");
      const double lone = rate(4000, [&] { return woodcuttingExtraLog(p); });
      check(lone > 0.17 && lone < 0.23, "Lumberjack: a log chopped on its own gives another one time in five (" + std::to_string(lone) + ")");
      check(woodcuttingFellWear(p, 10) == 5, "felling ten logs wears the axe 5 without Heartwood");
      check(rate(2000, [&] { return woodcuttingSavesWear(p); }) == 0, "...and every log chopped wears it");
      setSkill("woodcutting", 90);
      check(woodcuttingFellWear(p, 10) == 3 && woodcuttingFellWear(p, 1) == 1, "Heartwood: felling wears the axe half as much (10 logs: 3)");
      const double sv = rate(4000, [&] { return woodcuttingSavesWear(p); });
      check(sv > 0.45 && sv < 0.55, "Heartwood: a log chopped on its own wears the axe half the time (" + std::to_string(sv) + ")");
      noSkills();
      check(rate(2000, [&] { return woodcuttingExtraLog(p); }) == 0, "no extra logs without Lumberjack");
    }
    // ---- Fishing ----
    {
      check(near(fishingBiteFactor(p), 1) && fishingCatchCount(p, "fish") == 1 && near(fishingTreasureFactor(p), 1), "no Fishing perks: bites, catches and treasure as they were");
      auto treasure = [&] { int t = 0; for (int i = 0; i < 6000; i++) t += fishingCatch(*lv, 0, p.pos, 0, fishingTreasureFactor(p)).kind == "treasure"; return t / 6000.0; };
      const double t0 = treasure();
      setSkill("fishing", 30);
      check(near(fishingBiteFactor(p), 1.5f), "Patient Angler: a bite stays on the hook half again as long");
      setSkill("fishing", 60);
      const double dc = rate(4000, [&] { return fishingCatchCount(p, "fish") == 2; });
      check(dc > 0.17 && dc < 0.23 && fishingCatchCount(p, "treasure") == 1 && fishingCatchCount(p, "junk") == 1, "Double Catch: one fish in five comes with a second (" + std::to_string(dc) + "), never treasure or junk");
      setSkill("fishing", 90);
      const double t1 = treasure();
      check(t0 > 0.025 && t0 < 0.055 && t1 > 0.10 && t1 < 0.14, "Sea's Favour: treasure three times as often (" + std::to_string(t0) + " -> " + std::to_string(t1) + ")");
      noSkills();
    }
    // ---- Melee ----
    {
      p.mode = "survival"; p.statLck = 0;
      Creature* a = plain("skeleton", p.pos + vec3(0, 0, -2));
      auto crits = [&] { int n = 0; float base = 1e9f; std::vector<float> got;
        for (int i = 0; i < 6000; i++) { a->staggerT = 0; a->posture = 0; bool fin = false; got.push_back(combatRpgOutgoing(*lv, p, *a, 10, fin)); base = std::min(base, got.back()); }
        for (float g : got) n += g > base + 0.01f; return n / 6000.0; };
      const double c0 = crits();
      setSkill("melee", 30);
      const double c1 = crits();
      check(c1 - c0 > 0.045 && c1 - c0 < 0.08, "Keen Edge: a sixteenth more of your blows are critical (" + std::to_string(c0) + " -> " + std::to_string(c1) + ")");
      noSkills();
      Creature* b = plain("skeleton", p.pos + vec3(1.2f, 0, -2));
      p.inv[p.selected] = ItemStack("iron_sword", 1); p.attackCd = 0;
      float bh = b->hp;
      float dealt = attackEntity(*lv, p, *a);
      check(dealt > 0 && near(b->hp, bh), "without Cleave a blow touches only its target");
      setSkill("melee", 60);
      a->hp = a->maxHp = 400; a->invulnT = 0; b->invulnT = 0; p.attackCd = 0; bh = b->hp;   // (sturdy: a critical blow of a mastered blade must not kill it before the checks below)
      dealt = attackEntity(*lv, p, *a);
      check(dealt > 0 && near(bh - b->hp, dealt / 3, 0.6), "Cleave: the foe beside your target takes a third (" + std::to_string(dealt) + " -> " + std::to_string(bh - b->hp) + ")");
      Creature* far = plain("skeleton", p.pos + vec3(8, 0, -2));
      a->hp = a->maxHp = 400; a->invulnT = 0; b->removed = true; p.attackCd = 0; const float fh = far->hp;
      attackEntity(*lv, p, *a);
      check(near(far->hp, fh), "Cleave: ...not one across the field");
      far->removed = true;
      setSkill("melee", 90);
      a->hp = a->maxHp = 400; a->invulnT = 0; p.attackCd = 0; p.hp = 10;
      dealt = attackEntity(*lv, p, *a);
      check(dealt > 0 && near(p.hp, 10 + dealt * 0.05f, 0.01), "Bloodthirst: you heal a twentieth of the melee damage you deal (" + std::to_string(p.hp - 10) + ")");
      a->removed = true; p.hp = p.maxHp; p.inv[p.selected].clear();
      noSkills();
    }
    // ---- Archery ----
    {
      check(near(archerySpeedFactor(p), 1) && !archeryKeepsArrow(p) && near(archeryRangeFactor(p, 30), 1), "no Archery perks: arrows as they were");
      setSkill("archery", 30);
      check(near(archerySpeedFactor(p), 1.1f), "Steady Aim: arrows fly a tenth faster (their damage follows their speed)");
      setSkill("archery", 60);
      const double kept = rate(6000, [&] { return archeryKeepsArrow(p); });
      check(kept > 0.30 && kept < 0.37, "Retrieval: one arrow in three isn't used up (" + std::to_string(kept) + ")");
      setSkill("archery", 90);
      check(near(archeryRangeFactor(p, 25), 1.25f) && near(archeryRangeFactor(p, 20), 1.25f) && near(archeryRangeFactor(p, 12), 1), "Eagle Eye: from 20 blocks or more a quarter harder, not closer");
      noSkills();
    }
    // ---- Taming ----
    {
      Creature* wolf = plain("wolf", p.pos + vec3(-3, 0, 0));
      Creature* foe = plain("skeleton", p.pos + vec3(-3, 0, 2));
      check(wolf && foe, "a wolf and a skeleton to try it on");
      if (wolf && foe) {
        wolf->owner = p.name; wolf->tamed = true; wolf->kept = true;
        auto harm = [&] { wolf->hp = 40; wolf->invulnT = 0; damageEntity(*lv, *wolf, 8, nullptr, "generic"); return 40 - wolf->hp; };
        auto bite = [&] { foe->hp = 40; foe->invulnT = 0; DamageSrc s; s.knock = 0; damageEntity(*lv, *foe, 6, wolf, "mob", s); return 40 - foe->hp; };
        const float h0 = harm(), b0 = bite();
        setSkill("taming", 30);
        const float h1 = harm();
        check(near(h0, 8) && near(h1, 6), "Bonded: your creatures take a quarter less harm (8 -> " + std::to_string(h1) + ")");
        setSkill("taming", 60);
        const float b1 = bite();
        check(near(b0, 6) && near(b1, 8), "Pack Leader: your creatures hit a third harder (" + std::to_string(b0) + " -> " + std::to_string(b1) + ")");
        wolf->owner = "Somebody";
        check(near(harm(), 8), "...only your own creatures");
        wolf->removed = true; foe->removed = true;
      }
      setSkill("taming", 1);
      check(near(tameChanceOf(p, 0.3f), 0.3f), "taming without a perk: the creature's chance");
      setSkill("taming", 60);
      check(near(tameChanceOf(p, 0.3f), 0.3f * bal::PERK_KIND_HAND), "Kind Hand, until Beast Master: a quarter more readily");
      setSkill("taming", 90);
      check(near(tameChanceOf(p, 0.3f), 1), "Beast Master: taming always works the first time");
      noSkills();
    }
    // ---- Cooking ----
    {
      PlayerController pc(*lv, p);
      const ItemDef* beef = reg().item("cooked_beef");
      auto eat = [&] { p.foodCd = 0; p.hp = 4; clearEffects(p); ItemStack s("cooked_beef", 1); pc.eatFood(s, *beef, false); };
      eat();
      const float cd0 = p.foodCd;
      check(beef && cd0 > 2 && !hasEffect(p, "regen"), "eating without the perks: the usual wait, no Regeneration");
      setSkill("cooking", 60);
      eat();
      check(near(p.foodCd, cd0 * 0.6f), "Quick Bite: the wait between bites two-fifths shorter (" + std::to_string(p.foodCd) + "s)");
      setSkill("cooking", 90);
      eat();
      check(hasEffect(p, "regen") && near(effectTime(p, "regen"), 6, 0.05), "Feast: eating gives 6 seconds of Regeneration");
      clearEffects(p); p.hp = p.maxHp; p.foodPool = 0;
      noSkills();
    }
    // ---- Defence ----
    {
      p.armor[0] = ItemStack("iron_helmet", 1);
      for (int i = 0; i < 100; i++) wearArmor(p);
      const int w0 = p.armor[0].d;
      setSkill("defence", 90);
      p.armor[0].d = 0;
      for (int i = 0; i < 100; i++) wearArmor(p);
      const int w1 = p.armor[0].d;
      check(w0 == 100 && w1 > 30 && w1 < 70, "Unbreakable: armour wears half as fast (100 blows: " + std::to_string(w0) + " -> " + std::to_string(w1) + ")");
      p.armor[0].clear();
      noSkills();
    }
    // ---- Exploring ----
    {
      const float m0 = moveFactor(p);
      setSkill("exploring", 30);
      const float m1 = moveFactor(p);
      setSkill("exploring", 90);
      const float m2 = moveFactor(p);
      check(near(m1, m0 * 1.05f) && near(m2, m0 * 1.10f), "Pathfinder 5% faster on your feet, Wayfarer another 5% (" + std::to_string(m0) + " -> " + std::to_string(m1) + " -> " + std::to_string(m2) + ")");
    }
    p.stats["skills"] = keepSk; p.pos = keepPos;
  }

  printf("\n%d passed, %d failed\n", passes, fails);
  lv->close();
  return fails ? 1 : 0;
}
