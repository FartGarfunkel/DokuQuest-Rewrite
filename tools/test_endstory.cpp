// tools/test_endstory.cpp — headless checks of the End and its fight, dragons, the Deep Dark's guardian, the watcher
// and the story (sim/endstory*, end_fight, dragons, deepdark, haunt, rift).
//   test_endstory [--userdir DIR]       exit code 0 = everything passed
#include "core/init.h"
#include "sim/endstory.h"
#include "sim/endstory_int.h"
#include "sim/creature.h"
#include "sim/creature_rig.h"
#include "sim/mob_combat.h"
#include "sim/player.h"
#include "sim/content.h"
#include "sim/commands.h"
#include "sim/portals.h"
#include "sim/rpg.h"
#include "gen/dimgens.h"
#include <thread>
#include <cstdio>
namespace dq { bool tryWitherSummon(Level& lv, int realm, ivec3 at); }   // sim/wither.cpp
using namespace dq;

static int fails = 0, passes = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }
struct RecFx : LevelFx {
  std::vector<std::string> msgs, sounds;
  void message(u32, const std::string& t, const std::string&) override { msgs.push_back(t); }
  void sound(const std::string& n, vec3, float, float, float) override { sounds.push_back(n); }
  void soundUi(u32, const std::string& n) override { sounds.push_back(n); }
  bool heard(const std::string& s) const { for (auto& m : msgs) if (m.find(s) != std::string::npos) return true; return false; }
  bool sound_(const std::string& s) const { return std::find(sounds.begin(), sounds.end(), s) != sounds.end(); }
};

static Level* L; static Player* P; static EventBus bus; static RecFx fx;
static BlockId B(const char* k) { return reg().blockId(k); }
static void tick(double secs) { for (double t = 0; t < secs; t += TICK_DT) { L->tick(TICK_DT); P->hp = P->maxHp; P->hurtTime = 0; } }
static void load(vec3 at, int r) {
  World& w = L->world(P->realm);
  double t0 = nowSeconds();
  int dim = dimOfY(ifloor(at.y));
  while (nowSeconds() - t0 < 90) {
    w.stream({{at, r, false}}, 30);
    bool all = true;
    for (int cx = -r + 1; cx < r; cx++) for (int cz = -r + 1; cz < r; cz++) if (!w.chunk(dim, (ifloor(at.x) >> 4) + cx, (ifloor(at.z) >> 4) + cz)) all = false;
    if (all) return;
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
  }
}
static std::vector<Creature*> all(const std::string& type) {
  std::vector<Creature*> v;
  for (auto& e : L->entities()) if (!e->removed && e->type == type) if (auto* c = dynamic_cast<Creature*>(e.get())) v.push_back(c);
  return v;
}
static int countItems(const std::string& id) {
  int n = 0;
  for (auto& e : L->entities()) if (!e->removed && e->type == "item" && e->data.value("stack", json::object()).value("id", "") == id) n += e->data["stack"].value("n", 1);
  return n;
}
static void kill(Creature& c, Entity* by = nullptr) { DamageSrc s; s.type = "mob"; if (by) s.attacker = by->id; c.invulnT = 0; c.hurt(*L, 1e5f, s); }
static bool use(const std::string& item, ivec3 hit = ivec3(0), int face = -1) { return bus.emit("itemUse", json::array({P->name, item, hit.x, hit.y, hit.z, face})); }

static void testTwinVaultPlates() {
  World& w = L->world(REALM_MAIN);
  const int OB = dimBase(DIM_OVERWORLD);
  const int Y = OB + 80, px = 3204, pz = 40, py = Y + 1;
  const int px2 = 3210, pz2 = 40;
  P->realm = REALM_MAIN;
  P->dead = false;
  P->pos = vec3(px + 0.5f, (float)py, pz + 0.5f);
  load(P->pos, 2);
  for (int x = 3190; x < 3222; x++) for (int z = 28; z < 52; z++) {
    w.setBlock(x, Y, z, B("stone"));
    for (int y = Y + 1; y < Y + 8; y++) w.setBlock(x, y, z, AIR);
  }
  w.setBlock(px, py, pz, B("stone_pressure_plate"));
  w.setBlock(px2, py, pz2, B("stone_pressure_plate"));
  for (int dx = -1; dx <= 1; dx++) for (int dy = 0; dy < 3; dy++) w.setBlock(3207 + dx, py + dy, 36, B("ward_stone"));
  const vec3 plate((float)px, (float)py, (float)pz);
  const vec3 plate2((float)px2, (float)py, (float)pz2);
  json plates = json::array({json::array({px, py - OB, pz})});
  printf("\n[twin vault plates]\n");
  std::vector<Player*> players{P};
  P->pos = vec3(px + 0.5f, (float)py + 1.0f, pz + 0.5f);
  check(es::dartTargetOnPlate(*L, plates, players) == P, "dart plate: finds a player standing on the block");
  P->pos = vec3(px + 0.5f, (float)py + 2.5f, pz + 0.5f);
  check(es::dartTargetOnPlate(*L, plates, players) == nullptr, "dart plate: ignores a player well above it");
  {
    const int cx = 3196, cz = 32, fy = Y + 1;
    for (int y = fy; y < fy + 6; y++) w.setBlock(cx, y, cz, AIR);
    check(!es::enderCoveredAt(w, cx, fy, cz), "open ground is not a roof");
    w.setBlock(cx, fy + 3, cz, B("stone"));
    check(es::enderCoveredAt(w, cx, fy, cz), "three blocks of air under stone is cover");
    int ox = 0, oy = 0, oz = 0;
    check(es::enderNearestCover(w, cx + 4, fy, cz, 8, ox, oy, oz) && es::enderCoveredAt(w, ox, oy, oz),
          "rain cover search returns a roofed standing cell");
  }
  P->pos = vec3(px + 0.5f, (float)py, pz + 0.5f);
  check(es::onPlate(*L, plate), "onPlate: player feet in the plate cell (global y)");
  P->pos = vec3(px + 0.5f, (float)py + 1.0f, pz + 0.5f);
  check(es::onPlate(*L, plate), "onPlate: player standing on the plate block (AABB / global y)");
  P->pos = vec3(px + 2.5f, (float)py + 1.0f, pz + 0.5f);
  check(!es::onPlate(*L, plate), "onPlate: player two blocks away is off");
  P->pos = vec3(px + 0.5f, (float)py + 2.5f, pz + 0.5f);
  check(!es::onPlate(*L, plate), "onPlate: player well above the plate is off");
  P->pos = vec3(3100.5f, (float)py, 10.5f);
  check(!es::onPlate(*L, plate) && !es::onPlate(*L, plate2), "onPlate: empty plates are off");
  Entity* it = dropItem(*L, REALM_MAIN, ItemStack("cobblestone", 1), vec3(px2 + 0.5f, (float)py + 0.2f, pz2 + 0.5f), vec3(0));
  check(it && it->type == "item" && es::onPlate(*L, plate2), "onPlate: a dropped item holds the plate");
  if (it) it->removed = true;
}

int main(int argc, char** argv) {
  std::string ud = (fs::temp_directory_path() / "dq-test-endstory").string();
  bool onlyTwin = false;
  for (int i = 1; i < argc; i++) {
    if (std::string(argv[i]) == "--userdir" && i + 1 < argc) ud = argv[++i];
    if (std::string(argv[i]) == "--twin-vault") onlyTwin = true;
  }
  std::error_code ec; fs::remove_all(ud, ec);
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  ThreadPool pool(2);
  LevelInfo li; li.name = "EndTest"; li.seedText = "endstory"; li.seed = 12345;
  li.rules = json{{"mobSpawning", false}};
  auto lvp = Level::create(userSub("saves"), li, &pool, &bus);
  L = lvp.get(); L->fx = &fx;
  World& w = L->world();
  { auto p = std::make_unique<Player>(); p->name = "Tester"; P = static_cast<Player*>(L->spawn(std::move(p))); }
  if (onlyTwin) {
    testTwinVaultPlates();
    printf("\n%d passed, %d failed\n", passes, fails);
    L->close();
    return fails ? 1 : 0;
  }

  check(!isCreatureType("phantom"), "no phantoms, ever");
  check(rigModel("ender_dragon") && rigModel("ender_dragon")->rig == "dragon" && rigModel("end_crystal"), "dragon and crystal rigs load");

  // ------------------------------------------------------------ the End: the fight sets itself out
  const EndGen* eg = dynamic_cast<const EndGen*>(L->gen->forDim(DIM_END));
  check(eg != nullptr, "the End has its generator");
  int fy = dimBase(DIM_END) + eg->fountainY();
  P->pos = vec3(20.5f, fy + 2, 0.5f);
  load(vec3(0, fy, 0), 7);
  check(w.chunk(DIM_END, 0, 0) != nullptr, "the main island loads");
  tick(2.5);
  auto crystals = all("end_crystal"), dragons = all("ender_dragon");
  check(crystals.size() == eg->pillars().size() && crystals.size() == 10, "ten end crystals on the pillars (" + std::to_string(crystals.size()) + ")");
  check(dragons.size() == 1, "the Ender Dragon is roused");
  check(fx.heard("The Ender Dragon! Break the crystals"), "the fight's opening toast");
  tick(4.5);
  check(fx.heard("Somewhere over the main island, a dragon keeps watch"), "the first visit's warning (4 s later)");
  if (!dragons.empty()) {
    Creature& d = *dragons[0];
    d.hp = 300; tick(2);
    check(d.hp > 300, "the crystals heal the dragon (" + std::to_string((int)d.hp) + ")");
    tick(20);
    check(d.noGravity && ((d.pos.y > fy + 10) || d.state == "perch" || d.state == "climb" || d.state == "strafe"), "the dragon flies high over the island, perches and climbs again, or swoops at you (state " + d.state + ")");   // (it perches when it likes)
  }
  // break a crystal
  if (!crystals.empty()) {
    int idx = crystals[0]->data.value("crystalIdx", -1);
    kill(*crystals[0], P); tick(0.5);
    const json& E = L->info.data["end"];
    bool gone = false; for (auto& g : E["crystalsGone"]) if (g == idx) gone = true;
    check(gone, "a broken crystal stays broken (crystalsGone)");
    check(fx.heard("A crystal shatters"), "a crystal shatters toast");
    tick(1.5);
    check(all("end_crystal").size() == 9, "it isn't set out again");
  }
  // the dragon falls
  if (!dragons.empty()) {
    for (auto* c : all("end_crystal")) kill(*c, P);
    tick(0.2);
    check(fx.heard("The last crystal shatters"), "the last crystal");
    int xp0 = P->xp, lv0 = P->level;
    kill(*dragons[0], P);
    tick(8.5);   // the rise and the beam finish, then the portal, the egg and the experience arrive
    const json& E = L->info.data["end"];
    check(E.value("slain", 0) == 1 && E.value("gates", 0) == 1, "slain once, one gateway");
    check(w.getBlock(1, fy, 0) == B("end_portal") && w.getBlock(-2, fy, 1) == B("end_portal"), "the exit portal opens");
    check(w.getBlock(0, fy + 4, 0) == B("dragon_egg_ender"), "its egg rests on the pillar");
    check(P->level > lv0 || P->xp - xp0 >= 1200, "the dragon's experience");   // (xp is the progress within a level)
    vec3 g = endGatewaySpot(0);
    load(g, 3); tick(2.5);
    check(w.getBlock((int)g.x, (int)g.y, (int)g.z) == B("end_gateway"), "a gateway opens round the main island");
    check(countItems("dragon_scale") >= 14, "dragon scales drop");
    check(fx.heard("The Ender Dragon is slain!"), "the victory toast");
    // through the gateway
    P->pos = g + vec3(0.5f, -0.4f, 0.5f);
    tick(0.2);
    check(std::hypot(P->pos.x, P->pos.z) > 600, "the gateway flings you out to the far islands (" + std::to_string((int)std::hypot(P->pos.x, P->pos.z)) + ")");
    tick(2);
    { bool alive = false; for (auto* d : all("ender_dragon")) alive |= d->alive(); check(!alive, "no second dragon once slain"); }   // (the slain one may still be falling)
  }
  // ------------------------------------------------------------ endermen
  {
    P->pos = vec3(20.5f, fy + 2, 0.5f); load(P->pos, 3);
    Creature* m = spawnCreature(*L, REALM_MAIN, "enderman", vec3(26.5f, fy + 1, 0.5f));
    tick(0.5);
    DamageSrc a; a.type = "arrow"; a.attacker = P->id;
    float before = m->hp; float dealt = m->hurt(*L, 10, a);
    check(dealt == 0 && m->hp == before, "arrows never touch an enderman");
    for (int tries = 0; tries < 3 && !(m->angryT > 0 || m->foe == P->id); tries++) {   // (it may blink off before it sees you: look again)
      m->angryT = 0; P->pos = vec3(m->pos.x, m->pos.y, m->pos.z + 8); P->yaw = 0;   // looking toward -z: at it
      vec3 eye = P->pos + vec3(0, EYE, 0), to = m->pos + vec3(0, m->h - 0.3f, 0) - eye;
      P->yaw = std::atan2(-to.x, -to.z); P->pitch = std::atan2(to.y, std::hypot(to.x, to.z));
      tick(1);
    }
    check(m->angryT > 0 || m->foe == P->id, "meeting its eyes angers it");
    m->removed = true;
  }
  // ------------------------------------------------------------ pearls, eyes, chorus fruit
  {
    P->pos = vec3(20.5f, fy + 2, 0.5f); load(P->pos, 3);
    for (int x = 10; x < 40; x++) for (int z = -10; z < 10; z++) { w.setBlock(x, fy + 1, z, B("obsidian")); for (int y = fy + 2; y < fy + 8; y++) w.setBlock(x, y, z, AIR); }
    P->pos = vec3(14.5f, fy + 2, 0.5f); P->vel = vec3(0); P->yaw = -PI / 2; P->pitch = 0.1f;   // facing +x
    P->inv[0] = ItemStack("ender_pearl", 2); P->selected = 0;
    bool r = use("ender_pearl");
    check(!r && P->inv[0].n == 1, "a pearl is thrown (the use is taken)");
    tick(2);
    check(P->pos.x > 20, "the pearl carries you where it lands (x " + std::to_string((int)P->pos.x) + ")");
    P->inv[0] = ItemStack("chorus_fruit", 1); vec3 p0 = P->pos;
    use("chorus_fruit");
    check(glm::distance(P->pos, p0) > 0.5f && P->inv[0].empty(), "chorus fruit takes you somewhere nearby");
  }
  // ------------------------------------------------------------ a wild dragon in its lair, and its egg
  const int OB = dimBase(DIM_OVERWORLD), Y = OB + 200;
  {
    P->pos = vec3(1000.5f, Y + 1, 0.5f); load(P->pos, 2);
    for (int x = 970; x < 1030; x++) for (int z = -30; z < 30; z++) w.setBlock(x, Y, z, B("stone"));
    P->onGround = true; P->pos = vec3(1015.5f, Y + 1, 45.5f);   // far from it at first
    Creature* d = spawnCreature(*L, REALM_MAIN, "frost_dragon", vec3(1015.5f, Y + 1, 0.5f));
    d->state = "sleep"; d->sleeping = true; d->kept = true; d->data["lair"] = true; d->data["lairId"] = "Ltest";
    tick(1);
    check(d->state == "sleep", "a dragon asleep stays asleep while you're far");
    P->pos = vec3(1000.5f, Y + 1, 0.5f);
    d->pos = vec3(1010.5f, Y + 1, 0.5f);
    tick(0.5);
    check(d->state == "takeoff" || d->state == "circle", "it wakes when you come close");
    check(fx.heard("The Frost Dragon wakes!"), "the waking toast");
    // On the breath perch, facing you. The approach used to be whatever the shared random sequence did after the
    // End fight; the death show ticks longer now, so this check stands on its own.
    d->pos = P->pos + vec3(9.f, 6.f, 0.f);
    d->vel = vec3(0); d->state = "breath"; d->noGravity = true; d->breathT = 0;
    bool chilled = false;
    for (int i = 0; i < 40 && !chilled; i++) { tick(0.25); chilled = playerEffect(*P, "chill") > 0 || playerEffect(*P, "slow") > 0; }
    check(chilled, "its frost breath chills you (state " + d->state + ")");
    int xp0 = P->xp, lv0 = P->level;
    kill(*d, P); tick(1.2);
    check(L->info.data["dragons"]["Ltest"].value("slain", 0) == 1 && (P->level > lv0 || P->xp - xp0 >= 250), "slain, its lair is quiet for good");
    // an egg kept warm hatches a drake that is yours
    w.setBlock(1002, Y + 1, 0, B("dragon_egg_frost")); w.setBlock(1003, Y + 1, 0, B("campfire"));
    tick(1.5);
    json& eggs = L->info.data["eggs"];
    auto egg = [&]() -> json* { for (auto& e : eggs) if (e.value("x", 0) == 1002 && e.value("y", 0) == Y + 1) return &e; return nullptr; };
    check(egg() && (*egg()).value("owner", "") == "Tester", "a dragon egg set down is noticed");
    tick(4);
    check(egg() && (*egg()).value("t", 0) >= 3 && (*egg()).value("warm", false), "the campfire keeps it warm");
    if (egg()) (*egg())["t"] = 298;
    tick(3);
    auto drakes = all("frost_drake");
    check(drakes.size() == 1 && drakes[0]->owner == "Tester" && drakes[0]->baby, "it hatches: a frost drake, yours");
    check(fx.heard("A frost drake has hatched"), "the hatching toast");
    if (!drakes.empty()) {
      Creature& k = *drakes[0];
      P->inv[0] = ItemStack("beef", 3); P->selected = 0;
      float g0 = k.growT; useOnCreature(*L, *P, k, false);
      check(k.growT <= g0 - 150 && P->inv[0].n == 2, "feeding the young one makes it grow faster");
      k.growT = 0.01f; tick(0.2);
      check(!k.baby, "it grows up");
      P->inv[0] = ItemStack("saddle", 1); useOnCreature(*L, *P, k, false);
      check(k.saddled, "a grown drake takes a saddle");
      P->inv[0] = ItemStack(); useOnCreature(*L, *P, k, false);
      check(P->riding == k.id && k.riddenBy == P->id, "and you can ride it");
      rideControl(*L, *P, 1, 0, true, false, false); tick(0.4);
      check(k.noGravity, "jump: it takes to the air");
      rideControl(*L, *P, 0, 0, false, false, true); tick(0.1);
      check(P->riding == k.id, "sneaking in the air flies it down instead of throwing you off");
      dismount(*L, k, *P);
    }
    // hit volumes along the body
    Creature* b = spawnCreature(*L, REALM_MAIN, "sand_dragon", vec3(1020.5f, Y + 1, 10.5f)); b->yaw = 0;
    float t = dragonRayT(*b, vec3(1020.5f, Y + 2.5f, 0.5f), vec3(0, 0, 1));
    check(t > 0 && t < 10, "a boss dragon's hit volumes follow its body");
    b->removed = true;
  }
  // ------------------------------------------------------------ the Deep Dark: the sculk listens, the Warden comes
  {
    const json riftBefore = L->info.data.value("rift", json());
    const int DY = OB + 30;   // well inside the Deep Dark's depth
    P->pos = vec3(2000.5f, DY + 1, 0.5f); load(P->pos, 2);
    for (int x = 1985; x < 2016; x++) for (int z = -15; z < 16; z++) { w.setBlock(x, DY, z, B("stone")); for (int y = DY + 1; y < DY + 6; y++) w.setBlock(x, y, z, AIR); }
    w.setBlock(2004, DY + 1, 0, B("sculk_sensor"));
    w.setBlock(2006, DY + 1, 2, B("sculk_shrieker"), 1);   // one that can call it
    P->onGround = true; P->sneaking = false;
    L->info.data["playTime"] = 2000.0;
    for (int i = 0; i < 4; i++) {
      vibrate(*L, REALM_MAIN, P->pos, P->id, "step");
      // the shrieker's ten seconds of quiet between screams
      tick(i < 3 ? 10.5 : 0.3);
    }
    check(P->data.value("darkT", 0.0) > 0, "a shriek brings the dark down over your eyes");
    check(fx.heard("The sculk shrieks") && fx.heard("Another shriek") && fx.heard("It is coming closer"), "the warnings, one by one");
    auto wd = all("warden");
    check(wd.size() == 1 && fx.heard("It is here."), "the fourth time, it comes");
    if (!wd.empty()) {
      Creature& W = *wd[0];
      DamageSrc s; s.type = "mob"; s.attacker = P->id;
      check(W.hurt(*L, 5, s) == 0 && W.pos.y < P->pos.y - 0.5f, "rising out of the ground it can't be hurt");
      tick(5);
      check(fx.sound_("warden_roar"), "it rises and roars");
      W.hurt(*L, 5, s);
      P->pos = W.pos + vec3(4, 0, 0);
      bool hit = false; float hp = P->hp;
      for (int i = 0; i < 40 && !hit; i++) { L->tick(TICK_DT * 3); hit = P->hp < hp || fx.sound_("warden_boom") || fx.sound_("warden_hit"); }
      for (int i = 0; i < 200 && !hit; i++) { L->tick(TICK_DT); hit = P->hp < hp || fx.sound_("warden_boom") || fx.sound_("warden_hit"); }
      check(hit, "struck, it knows who did it and comes for them");
      W.removed = true; P->hp = P->maxHp;
    }
    // (that much play time lets the story's catalyst open the rift at the nearest village, if one is near enough and
    // its plan is already known: the story checks below start from before it)
    L->info.data["playTime"] = 0.0;
    if (riftBefore.is_null()) L->info.data.erase("rift"); else L->info.data["rift"] = riftBefore;
  }
  // ------------------------------------------------------------ the watcher
  {
    auto cmds = allChatCommands();
    bool listed = false; for (auto& c : cmds) if (c.name == "herobrine") listed = true;
    check(!listed && findChatCommand("herobrine"), "the command exists but is never listed");
    P->pos = vec3(1000.5f, Y + 1, 0.5f);
    std::string r = runCommand(*L, P, "/herobrine");
    check(r == "Removed Herobrine.", "it always says the same");
    tick(0.1);
    int watchers = 0; for (auto& e : L->entities()) if (!e->removed && e->type == "watcher") watchers++;
    check(watchers <= 1, "at most one figure at a time");
    check(runCommand(*L, P, "/herobrine trace") == "Removed Herobrine.", "a trace on demand");
  }
  // ------------------------------------------------------------ every home boss: its reward, the first time only
  // (the Realm Fragments are out among the stars now, one a system on the way to the centre: sim/trail.h. A home boss gives
  // rift crystals and a class-A tech module the first time its kind falls, the first one ever a star chart too)
  {
    for (auto& e : L->entities()) if (e->type == "item") e->removed = true;
    tick(0.05);
    const json& beaten = L->info.data.value("flags", json::object()).value("fragFoes", json::object());
    const bool firstEver = !beaten.is_object() || beaten.empty();
    const int f0 = countItems("realm_fragment"), c0 = countItems("rift_crystal"), s0 = countItems("star_chart");
    Entity n1; n1.type = "night_lord"; n1.pos = vec3(1000.5f, Y + 1, 4.5f); n1.realm = REALM_MAIN;
    onGreatFoeDied(*L, n1); tick(0.05);
    const int c1 = countItems("rift_crystal");
    check(c1 == c0 + 3 && countItems("realm_fragment") == f0 && countItems("star_chart") == s0 + (firstEver ? 1 : 0),
          strFormat("a home boss (the Night Lord) drops 3 rift crystals%s and no Realm Fragment (crystals %d, fragments %d, charts %d)",
                    firstEver ? " and a star chart (the first beaten)" : "", c1 - c0, countItems("realm_fragment") - f0, countItems("star_chart") - s0));
    onGreatFoeDied(*L, n1); tick(0.05);
    check(countItems("rift_crystal") == c1, "beaten again, it drops none (no farming)");
    Entity g; g.type = "ghoul"; g.pos = n1.pos; g.realm = REALM_MAIN;
    onGreatFoeDied(*L, g); tick(0.05);
    check(countItems("rift_crystal") == c1 && countItems("realm_fragment") == f0, "a plain creature drops none");
    for (auto& e : L->entities()) if (e->type == "item") e->removed = true;
    L->info.data["flags"]["fragFoes"].erase("night_lord");
    tick(0.05);
  }
  // ------------------------------------------------------------ the catalyst: only the first village actually found
  {
    json& D = L->info.data;
    const json riftWas = D.value("rift", json()), seenWas = P->stats.value("vseen", json());
    D.erase("rift"); D.erase("vknown"); D.erase("vfirst"); D.erase("vfirstAt"); D.erase("vfound");
    P->stats["vseen"] = json::object();
    D["playTime"] = 5000.0;
    tick(3.5);
    check(riftRec(*L).value("stage", 0) == 0 && !D.contains("vfirst"), "no village found, no rift, however long you play");
    P->stats["vseen"]["zz_second_by_name"] = 1; tick(1.2);
    P->stats["vseen"]["aa_first_by_name"] = 1; tick(1.2);
    check(D.value("vfirst", std::string()) == "zz_second_by_name", "the first village found is the one remembered, not the first by name (" + D.value("vfirst", std::string()) + ")");
    D.erase("vknown"); D.erase("vfirst"); D.erase("vfirstAt"); D["playTime"] = 0.0;
    if (riftWas.is_null()) D.erase("rift"); else D["rift"] = riftWas;
    if (seenWas.is_null()) P->stats.erase("vseen"); else P->stats["vseen"] = seenWas;
  }
  // ------------------------------------------------------------ the story
  {
    check(riftTier(*L) <= 0 && riftStability(*L) == 100, strFormat("before the rift: all quiet (tier %d, stability %d, stage %d)", riftTier(*L), riftStability(*L), L->info.data.value("rift", json::object()).value("stage", 0)));
    check(riftRec(*L).value("frags", 0) == 0, "a great foe's Realm Fragment is not counted until the rift drinks it");
    riftRec(*L)["frags"] = 0;
    int frag0 = countItems("realm_fragment");
    riftOpenAt(*L, "vtest", "Testvale", vec3(1000.5f, Y + 1, 10.5f), 0);
    tick(1.2);
    check(riftRec(*L).value("stage", 0) == 1 && riftTier(*L) == 1, "the rift opens in the square");
    PortalSystem* ps = portalSystem(*L);
    bool tear = false; float tearW = 0; if (ps) for (auto& win : ps->windows(REALM_MAIN)) if (win.kind == PortalKind::Rift && !win.walk) { tear = true; tearW = win.w; }
    check(tear, "a window onto his realm (a torn virtual portal, not walkable yet)");
    check(!riftElderLine(*L).empty() && riftElderLabel(*L) == "The rift in the square\xE2\x80\xA6", "the elder knows the old tale");
    RiftLine q = riftAsk(*L, *P, "guard", {"farmer"});
    check(!q.text.empty() && !q.toast.empty(), "a villager has something to say about it");
    // a keeper falls: its rift crystals drop (no fragment: they're out among the stars), and the boundary stays as it was
    const int crystals0 = countItems("rift_crystal");
    Creature* k = spawnCreature(*L, REALM_MAIN, "ghoul", vec3(1005.5f, Y + 1, 0.5f)); k->data["dungeon"] = "d1_1";
    kill(*k, P); tick(1.5);
    check(riftRec(*L).value("frags", 0) == 0 && riftStability(*L) == 100 && countItems("realm_fragment") == frag0 && countItems("rift_crystal") == crystals0 + 2,
          strFormat("a dungeon's keeper drops 2 rift crystals and no fragment, and the rift is as it was (crystals +%d, fragments +%d)", countItems("rift_crystal") - crystals0, countItems("realm_fragment") - frag0));
    // standing at the tear with it in the pack, but not held up, does not count
    P->pos = vec3(1001.5f, Y + 1, 10.5f);
    for (auto& s : P->inv) if (s.id == "realm_fragment") s = ItemStack();
    P->inv[3] = ItemStack("realm_fragment", 2);
    use("");
    check(riftRec(*L).value("frags", 0) == 0 && P->inv[3].n == 2 && fx.heard("Hold a Realm Fragment up to the rift"), "using empty-handed does not feed the rift");
    // one use, one fragment: the tear widens and the boundary thins
    use("realm_fragment");
    check(riftRec(*L).value("frags", 0) == 1 && riftStability(*L) == 100 - 92 / RIFT_NEED && P->inv[3].n == 1, "one fragment, offered, thins the boundary");
    tick(0.5);
    check(fx.heard("The world shudders. The tear opens a little wider. (1 of " + std::to_string(RIFT_NEED) + ")"), "the world shudders when the rift drinks it");
    float wider = 0; if (ps) for (auto& win : ps->windows(REALM_MAIN)) if (win.kind == PortalKind::Rift && !win.walk) wider = win.w;
    check(wider > tearW + 0.01f, "the tear opens a little wider");
    // the rest, one at a time; the tenth steadies the gateway
    P->inv[3] = ItemStack("realm_fragment", RIFT_NEED - 1);
    for (int i = 1; i < RIFT_NEED; i++) use("realm_fragment");
    check(riftRec(*L).value("stage", 0) == 3 && P->inv[3].empty() && riftTier(*L) == 4, "the tenth fragment: the gateway steadies");
    tick(1.2);
    bool gate = false; if (ps) for (auto& win : ps->windows(REALM_MAIN)) if (win.kind == PortalKind::Rift && win.walk) gate = true;
    check(gate, "the gateway can be walked through");
    // his realm
    riftTravel(*L, *P, true);
    check(P->realm == REALM_HIS && fx.heard("His realm."), "through the rift: his realm");
    load(P->pos, 2);
    P->pos = vec3(1 * 112 + 30.5f, dimBase(DIM_OVERWORLD) + 41, 0.5f); tick(1.2);
    check(all("rift_ghoul").size() + all("rift_skeleton").size() + all("rift_spider").size() >= 5, "each hall has its waiting crowd");
    for (const char* t : {"rift_ghoul", "rift_skeleton", "rift_spider"}) for (auto* c : all(t)) c->removed = true;
    P->pos = vec3(4 * 112 + 20.5f, dimBase(DIM_OVERWORLD) + 41, 0.5f); load(P->pos, 3); tick(1.2);
    auto him = all("herobrine");
    check(him.size() == 1, "the last hall: him");
    if (!him.empty()) {
      him[0]->hp = him[0]->maxHp * 0.6f; tick(0.2);
      check(all("rift_ghoul").size() + all("rift_skeleton").size() + all("rift_spider").size() >= 4, "he calls them through");
      kill(*him[0], P); tick(1.2);
      check(riftRec(*L).value("sealed", 0) == 1 && riftTier(*L) == 5 && countItems("watcher_blade") == 1, "beaten: the rift is sealed, his blade yours");
    }
    check(riftStability(*L) == 100 && riftCorruptSay(*L, "farmer").empty(), "the villages at peace");
    riftTravel(*L, *P, false);
    check(P->realm == REALM_MAIN, "and home again");
  }
  check(all("phantom").empty(), "still no phantoms");
  // the Travel Journal at every point of the story (it once crashed on the rift's sealed flag): every stage, fragment
  // count, sealed or not, the End's state, dragons slain, written as numbers or as true/false
  {
    const json saved = L->info.data;
    int combos = 0, bad = 0; std::string why;
    for (int stage = 0; stage <= 6; stage++) for (int frags : {0, 1, 5, 10, 12}) for (int sealed = 0; sealed < 3; sealed++) for (int end = 0; end < 3; end++) {
      json& D = L->info.data; if (!D.is_object()) D = json::object();
      D["rift"] = {{"stage", stage}, {"frags", frags}};
      if (sealed == 1) D["rift"]["sealed"] = 1; else if (sealed == 2) D["rift"]["sealed"] = true;
      D["end"] = end == 0 ? json::object() : end == 1 ? json{{"dragon", "slain"}, {"killed", 1}} : json{{"killed", true}, {"egg", true}};
      D["dragons"] = end == 2 ? json{{"ember", {{"slain", true}}}, {"frost", {{"slain", 1}}}} : json::object();
      try {
        Story st = storyOf(*L, *P);
        auto recs = journalRecords(*L, *P);
        combos++;
        if (st.ch.empty() || st.cur >= (int)st.ch.size()) { bad++; why = strFormat("stage %d frags %d sealed %d end %d: %zu chapters, current %d", stage, frags, sealed, end, st.ch.size(), st.cur); }
      } catch (const std::exception& e) { bad++; why = strFormat("stage %d frags %d sealed %d end %d: %s", stage, frags, sealed, end, e.what()); }
    }
    L->info.data = saved;
    check(bad == 0, strFormat("the Travel Journal reads right at every point of the story (%d tried)%s", combos, bad ? (": " + why).c_str() : ""));
  }
  // the finale (sim/rift.cpp): half beaten, Herobrine raises the Wither Storm in his last hall and hides behind it; while it
  // lives his ward holds. Breaking it (sim/wither_storm.cpp stormFalls) breaks his ward: then he is the one to defeat
  {
    const json saved = L->info.data;
    json& D = L->info.data; if (!D.is_object()) D = json::object();
    D["rift"] = {{"stage", 5}, {"frags", 10}};
    for (auto* c : all("wither_storm")) c->removed = true;
    World& w = L->world(P->realm);
    const ivec3 m(ifloor(P->pos.x) + 6, ifloor(P->pos.y) + 3, ifloor(P->pos.z));
    load(vec3(m), 2);
    Creature* c = spawnCreature(*L, P->realm, "wither_storm", vec3(m) + vec3(0.5f, 0, 0.5f));
    if (c) { c->data["finale"] = true; c->kept = true; c->persistent = true; c->data["spawnT"] = 99.f; c->invulnT = 0; }   // (as his scene raises it)
    check(c != nullptr, "the Storm he raises in his hall");
    if (c) {
      fx.msgs.clear();
      DamageSrc plain; plain.type = "mob"; plain.attacker = P->id; c->invulnT = 0;
      const float hp0 = c->hp; c->hurt(*L, 50, plain);
      check(c->hp == hp0 && c->alive(), "ordinary blows glance off it");
      { DamageSrc mg; mg.type = "magic"; mg.attacker = P->id; c->invulnT = 0; c->hurt(*L, 1e5f, mg); }   // (magic tells: worn to its last, it falls)
      const u32 cid = c->id;
      for (int i = 0; i < 100 && !jflag(L->info.data["rift"], "stormBroken"); i++) tick(0.2);   // (it falls, lies dying, and comes apart)
      c = dynamic_cast<Creature*>(L->entity(cid));
      check(jflag(L->info.data["rift"], "stormBroken") && fx.heard("ward round Herobrine breaks"), "breaking it breaks his ward");
      bool chapter = false; for (auto& ch : storyOf(*L, *P).ch) if (ch.t == "The Storm") chapter = ch.done;
      check(chapter, "the Travel Journal's Storm chapter is done");
      check(P->stats.is_object() && P->stats.contains("story") && P->stats["story"].value("storm", 0) == 1, "and it is in your story");
    }
    // without the seal (or from a command block) it's only a boss
    L->info.data["rift"] = {{"stage", 2}, {"frags", 3}};
    for (int dx = -1; dx <= 1; dx++) w.setBlock(m.x + dx, m.y - 1, m.z, B("soul_sand"), 0);
    w.setBlock(m.x, m.y - 2, m.z, B("soul_sand"), 0);
    for (int dx : {-1, 1}) { w.setBlock(m.x + dx, m.y, m.z, B("mob_head"), 0); w.setBlockEntity(m.x + dx, m.y, m.z, json{{"mob", "wither_skeleton"}}); }
    w.setBlock(m.x, m.y, m.z, B("rift_core"), 0);
    for (auto* o : all("wither_storm")) o->removed = true;
    tryWitherSummon(*L, P->realm, m);
    auto st2 = all("wither_storm");
    check(!st2.empty() && !jflag(st2[0]->data, "finale"), "before the rift is sealed a Rift Core's Storm is only a boss");
    for (auto* o : st2) o->removed = true;
    L->info.data = saved;
  }
  testTwinVaultPlates();
  printf("\n%d passed, %d failed\n", passes, fails);
  L->close();
  return fails ? 1 : 0;
}
