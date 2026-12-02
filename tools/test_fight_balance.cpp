// tools/test_fight_balance.cpp — the fights on the fragment trail against the gear a player has by then (the first-hour
// pass). Each guardian, a world's own boss, the pirates and a derelict's hazards are fought with the game's own code (its
// creatures' brains and the guardians' great moves, the multitool's bolts with their heat and charge, the suit's and the
// player's defences), by a player in the loadout the trail gives at that step, both ways:
//   - time to die (TTD): a player who stands still and never strikes back. Fair: 12-90 s, long enough to read the tells
//     and act (the tester's first guardian killed a standing player in about 5 s), short enough that the fight is a threat.
//   - time to kill (TTK): a player who keeps firing the multitool's bolts at it (breaking the wards and the brood first, as
//     the fight asks; a battery swapped in when it runs dry). Fair: a fight of a minute or two, never a chore or a blink.
// The loadout by step (what the game hands out by then: the newcomer's C-class Mk1 multitool; the station's Mk1-2 ones;
// the tech stall's and the guardians' modules, a class better every two steps; the suits by the repairs) is in LOADOUT.
// Run: build/test_fight_balance [--verbose]
#include "core/init.h"
#include "core/registry.h"
#include "core/tech_modules.h"
#include "common/fs.h"
#include "common/threadpool.h"
#include "gen/trail.h"
#include "gen/galaxy.h"
#include "gen/planet_record.h"
#include "gen/space_bodies.h"
#include "sim/creature.h"
#include "sim/creature_rig.h"
#include "sim/controller.h"
#include "sim/combat.h"
#include "sim/events.h"
#include "sim/level.h"
#include "sim/multitool.h"
#include "sim/player.h"
#include "sim/suit.h"
#include "sim/trail.h"
#include "world/world.h"
#include "world/dims.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <thread>

using namespace dq;
static int passes = 0, fails = 0;
static bool verbose = false, traceOnly = false, guardiansOnly = false;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }

// ---- the loadout by step: multitool class and mark, its modules, the suit and its modules ----
struct Loadout { int cls, mk; std::vector<std::string> toolMods; std::string suit; std::vector<std::string> suitMods; };
static Loadout loadoutFor(int k) {
  switch (k) {
    case 1:  return {CLS_C, 1, {}, "pathfinder", {}};                                      // the newcomer's tool; Rust's suit
    case 2:  return {CLS_C, 2, {"bolt_c#11"}, "deepfarer", {}};                            // the station's Mk2; a C module
    case 3:  return {CLS_B, 2, {"bolt_b#21"}, "deepfarer", {"shield_c#31"}};
    case 4:  return {CLS_B, 2, {"bolt_b#22", "bolt_b#23"}, "deepfarer", {"shield_b#32"}};
    case 5:  return {CLS_A, 2, {"bolt_a#41", "bolt_b#24"}, "deepfarer", {"shield_b#33"}};
    case 6:  return {CLS_A, 2, {"bolt_a#42", "bolt_a#43"}, "deepfarer", {"shield_a#51"}};
    case 7:  return {CLS_A, 2, {"bolt_a#44", "bolt_a#45", "bolt_b#25"}, "deepfarer", {"shield_a#52"}};
    case 8:  return {CLS_S, 2, {"bolt_a#46", "bolt_a#47", "bolt_a#48"}, "deepfarer", {"shield_a#53", "shield_b#34"}};
    default: return {CLS_S, 2, {"bolt_s#61", "bolt_a#49", "bolt_a#50", "bolt_a#40"}, "deepfarer", {"shield_s#71", "shield_a#54"}};
  }
}
static ThreadPool& pool() { static ThreadPool P(2); return P; }
static EventBus& bus() { static EventBus B; return B; }

struct Arena { std::unique_ptr<Level> lv; int y0 = 0; };
static Arena makeArena() {
  Arena A;
  LevelInfo li; li.name = "Balance"; li.seedText = "hello";
  A.lv = Level::create(userSub("saves"), li, &pool(), &bus());
  Level& L = *A.lv;
  trailEnsure(L);
  World& w = L.world(REALM_MAIN);
  A.y0 = dimBase(DIM_OVERWORLD) + 200;
  const int y0 = A.y0;
  auto allIn = [&] { for (int x : {-32, 0, 32}) for (int z : {-32, 0, 32}) if (!w.isLoaded(x, y0, z)) return false; return true; };
  for (auto t0 = std::chrono::steady_clock::now(); std::chrono::steady_clock::now() - t0 < std::chrono::seconds(120) && !allIn();) {
    w.stream({{vec3(0, (float)y0, 0), 3, false}}, 20); std::this_thread::sleep_for(std::chrono::milliseconds(20));
  }
  const BlockId stone = reg().blockId("stone");
  for (int x = -32; x <= 32; x++) for (int z = -32; z <= 32; z++) { w.setBlock(x, y0, z, stone, 0); for (int y = y0 + 1; y < y0 + 18; y++) w.setBlock(x, y, z, AIR, 0); }
  return A;
}
static void clearArena(Arena& A) {
  for (auto& e : A.lv->entities()) if (e && !e->isPlayer()) e->removed = true;
  for (int i = 0; i < 3; i++) A.lv->tick(0.05);
  World& w = A.lv->world(REALM_MAIN);
  for (int x = -32; x <= 32; x++) for (int z = -32; z <= 32; z++) for (int y = A.y0 + 1; y < A.y0 + 18; y++) if (w.getBlock(x, y, z) != AIR) w.setBlock(x, y, z, AIR, 0);
}
static Player& dress(Arena& A, const Loadout& G, const std::string& name) {
  auto pl = std::make_unique<Player>(); pl->name = name; pl->realm = REALM_MAIN; pl->pos = vec3(0.5f, (float)A.y0 + 1, 14.5f);
  Player& P = *static_cast<Player*>(A.lv->spawn(std::move(pl)));
  P.mode = "survival";
  P.suit.resize(3);
  P.suit[0] = ItemStack(G.suit + "_helmet", 1); P.suit[1] = ItemStack(G.suit + "_suit", 1); P.suit[2] = ItemStack(G.suit + "_boots", 1);
  if (!G.suitMods.empty()) P.suit[1].tag = json{{"mods", G.suitMods}};
  ItemStack t = makeMultitool(4242, G.cls, G.mk);
  MultitoolSpec m = multitoolSpec(t); m.mods = G.toolMods; m.mode = 3; setMultitoolSpec(t, m);   // (the bolt caster: data/space/tech_modules.json modes)
  P.selected = 0; P.inv[0] = t;
  P.hp = P.maxHp;
  return P;
}
static void bye(Arena& A, Player& P) { P.removed = true; for (int i = 0; i < 3; i++) A.lv->tick(0.05); }

static Creature* raise(Arena& A, const std::string& type, int step) {
  Creature* g = spawnCreature(*A.lv, REALM_MAIN, type, vec3(0.5f, (float)A.y0 + 1, 0.5f));
  if (!g) return nullptr;
  if (step > 0) { g->data["trailStep"] = step; g->data["gIntro"] = 3.0f; g->data["gFloor"] = (float)A.y0 + 1; g->data["gX"] = 0.5f; g->data["gZ"] = 0.5f; g->data["gR"] = 22.f; }
  g->persistent = true;
  return g;
}

// a guardian's listed parts (mobs.json "guardianFight"."parts"): its weak point (the highest share) and an armour plate
static bool partsOf(const std::string& type, std::string& weak, float& weakK, std::string& plate, float& plateK) {
  const json& M = reg().mobs.is_object() && reg().mobs.contains(type) ? reg().mobs[type] : json();
  const json P = M.is_object() ? M.value("guardianFight", json::object()).value("parts", json::object()) : json::object();
  weakK = 0; plateK = 9;
  for (auto& [k, v] : P.items()) { const float f = v.get<float>(); if (f > weakK) { weakK = f; weak = k; } if (f < plateK) { plateK = f; plate = k; } }
  return weakK > 1 && plateK < 1;
}
static int partIndex(Creature& g, const std::string& name) {
  const RigModel* RM = rigModel(g.modelKey());
  if (!RM) return -1;
  const bool pre = !name.empty() && name.back() == '*';
  for (size_t i = 0; i < RM->parts.size(); i++) if (pre ? RM->parts[i].name.rfind(name.substr(0, name.size() - 1), 0) == 0 : RM->parts[i].name == name) return (int)i;
  return -1;
}
// where a part is now (its box's middle, posed)
static bool partAt(Creature& g, int i, vec3& out) {
  const RigModel* RM = rigModel(g.modelKey());
  if (!RM || i < 0 || i >= (int)RM->parts.size()) return false;
  rigPose(g, *RM, creatureBase(g, false));
  if (i >= (int)g.mats.size()) return false;
  const RigPart& P = RM->parts[(size_t)i];
  out = vec3(g.mats[(size_t)i] * vec4((P.min + P.max) * 0.5f, 1)) + g.pos;
  return true;
}

// a player who stands where they are and never strikes back: seconds till they fall (cap: none in `cap` seconds)
static double timeToDie(Arena& A, const std::string& type, int step, const Loadout& G, double cap = 150) {
  clearArena(A);
  Player& P = dress(A, G, "Stander");
  Creature* g = raise(A, type, step);
  if (!g) { bye(A, P); return -1; }
  double t = 0;
  const float floorY = (float)A.y0 + 1;
  PlayerController pc(*A.lv, P); PlayerInput idle{};   // (a player who does nothing: the game's own step for them, as the client drives it)
  for (; t < cap && !P.dead; t += 0.05) {   // (knocked about as the blows throw it; lifted onto its back, set down in front of it)
    A.lv->tick(0.05);
    pc.update(0.05f, idle);
    if (Entity* ge = A.lv->entity(g->id); ge && P.onGround && P.pos.y > floorY + 1.2f) {
      vec3 d = P.pos - ge->pos; d.y = 0; if (glm::length(d) < 0.1f) d = vec3(0, 0, 1);
      P.pos = vec3(ge->pos.x, floorY, ge->pos.z) + glm::normalize(d) * (ge->w + 1.0f); P.prevPos = P.pos; P.vel = vec3(0);
    }
    if (verbose && std::fmod(t, 2.0) < 0.05) { Entity* ge = A.lv->entity(g->id);
      printf("     t %.0f P %.1f,%.1f,%.1f g%d inv %.1f hp %.1f/%.0f | %s at %.1f,%.1f,%.1f d %.1f state %s move %s sees %u\n", t, P.pos.x, P.pos.y, P.pos.z, (int)P.onGround, P.invuln, P.hp, P.maxHp, type.c_str(), ge ? ge->pos.x : 0, ge ? ge->pos.y : 0, ge ? ge->pos.z : 0,
             ge ? glm::distance(ge->pos, P.pos) : -1.f, ge ? ge->data.value("bfState", std::string("-")).c_str() : "-", ge && ge->data.contains("gMove") ? "yes" : "no", ge ? (unsigned)(dynamic_cast<Creature*>(ge) ? dynamic_cast<Creature*>(ge)->sees : 0) : 0u); }
  }
  const double out = P.dead ? t : cap;
  P.dead = false; P.hp = P.maxHp;
  bye(A, P);
  return out;
}

// a player who keeps firing bolts at it (breaking wards and the brood as the fight asks), kept alive: seconds till it falls
static double timeToKill(Arena& A, const std::string& type, int step, const Loadout& G, double cap = 400, float* dps = nullptr) {
  clearArena(A);
  Player& P = dress(A, G, "Shooter");
  Creature* g = raise(A, type, step);
  if (!g) { bye(A, P); return -1; }
  const u32 gid = g->id;
  const vec3 at = P.pos;
  World& w = A.lv->world(REALM_MAIN);
  const BlockId ward = reg().blockId("rift_ward");
  double t = 0, busy = 0, firing = 0; float dealt0 = g->maxHp;
  for (; t < cap; t += 0.05) {
    Entity* ge = A.lv->entity(gid);
    if (!ge || ge->removed || ge->hp <= 0) break;
    A.lv->tick(0.05);
    P.hp = P.maxHp; P.dead = false; P.pos = at; P.vel = vec3(0);
    multitoolTick(*A.lv, P, 0.05f, false, P.mtEnd);
    if (busy > 0) { busy -= 0.05; continue; }
    // the wards first: a second and a bit of fire each
    bool wardUp = false;
    for (int x = -24; x <= 24 && !wardUp; x++) for (int z = -24; z <= 24 && !wardUp; z++) for (int y = A.y0 + 1; y < A.y0 + 7; y++)
      if (w.getBlock(x, y, z) == ward) { w.setBlock(x, y, z, AIR, 0); wardUp = true; break; }
    if (wardUp) { busy = 1.3; continue; }
    // the brood that takes its blows: a second's fire each
    bool brood = false;
    for (auto& e : A.lv->entities()) if (e && !e->removed && e->hp > 0 && e->data.value("bossOf", 0u) == gid) { DamageSource ds; ds.attacker = P.id; ds.bypass = true; damageEntity(*A.lv, *e, 9999.f, ds); brood = true; break; }
    if (brood) { busy = 1.0; continue; }
    // a dry battery: a fresh one in (two seconds)
    if (multitoolCharge(static_cast<const ItemStack&>(P.inv[0])) < 6) { setMultitoolCharge(P.inv[0], 1e9f); busy = 2.0; continue; }
    // where to aim: its weak point while its window stands open (the tell says so), else the body's middle
    vec3 aim = ge->pos + vec3(0, ge->h * 0.5f, 0);
    if (Creature* gc = dynamic_cast<Creature*>(ge); gc && gc->data.value("gExposed", 0.f) > 0) {
      std::string wk, pl; float wkK = 0, plK = 0;
      if (partsOf(type, wk, wkK, pl, plK)) { vec3 at; if (partAt(*gc, partIndex(*gc, wk), at)) aim = at; }
    }
    const vec3 eye = P.pos + vec3(0, P.eye, 0), to = aim - eye;
    P.yaw = std::atan2(-to.x, -to.z); P.pitch = std::atan2(to.y, std::hypot(to.x, to.z));
    if (multitoolBolt(*A.lv, P)) firing += 1.0 / std::max(0.5f, multitoolStats(multitoolSpec(P.inv[0])).boltRate);
    if (verbose && std::fmod(t, 3.0) < 0.05) printf("     t %.0f %s hp %.0f/%.0f d %.1f fired %.1f s charge %.0f lock %.1f\n", t, type.c_str(), ge->hp, ge->maxHp, glm::distance(ge->pos, P.pos), firing, multitoolCharge(static_cast<const ItemStack&>(P.inv[0])), P.mtLock);
  }
  Entity* ge = A.lv->entity(gid);
  const bool down = !ge || ge->removed || ge->hp <= 0;
  if (dps && t > 0) *dps = (dealt0 - (down ? 0.f : ge->hp)) / (float)t;
  bye(A, P);
  return down ? t : cap;
}

int main(int argc, char** argv) {
  std::string ud = (fs::temp_directory_path() / "dq-test-fight-balance").string();
  for (int i = 1; i < argc; i++) { const std::string a = argv[i]; if (a == "--verbose") verbose = true; else if (a == "--trace") verbose = traceOnly = true; else if (a == "--guardians") guardiansOnly = true; else if (a == "--userdir" && i + 1 < argc) ud = argv[++i]; }
  std::error_code ec; fs::remove_all(ud, ec);
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  setGalaxySeed(1335831723);   // ("hello")
  Arena A = makeArena();

  if (verbose) { printf("[trace: the Maw against a stander]\n"); timeToDie(A, "dune_maw", 1, loadoutFor(1), 40); if (traceOnly) {
      const TrailPlan TP = trailPlan(1335831723);
      for (int b = 0; b < 6 && TP.ok(); b++) { const PlanetRecord* R = planetRecord(TP.step(2)->star + "p" + std::to_string(b), 1335831723);
        if (R && R->card.value("farLife", json::object()).contains("boss")) { const std::string bk = R->card["farLife"]["boss"].value("key", std::string()); printf("[trace: %s]\n", bk.c_str()); timeToKill(A, bk, 0, loadoutFor(2), 20); timeToDie(A, bk, 0, loadoutFor(2), 20); break; } }
      return 0; } }
  printf("[the loadouts: each step's multitool hits harder than the last, the suit holds as much or more]\n");
  {
    float last = 0; bool up = true; std::string line;
    for (int k = 1; k <= 10; k++) {
      const Loadout G = loadoutFor(k);
      MultitoolSpec m; m.cls = G.cls; m.mk = G.mk; m.mods = G.toolMods;
      const MultitoolStats S = multitoolStats(m);
      const float dps = S.boltDmg * S.boltRate;
      up &= dps >= last - 1e-3f; last = dps;
      char b[64]; snprintf(b, sizeof b, " %d:%.1f", k, dps); line += b;
    }
    check(up, "bolt damage a second by step:" + line);
  }

  printf("[the guardians' weak points and armour: where the blow lands]\n");
  {
    const char* GK[10] = {"dune_maw", "hollow_mother", "forge_titan", "swarm_mother", "bloom_queen", "geode_choir", "pale_colossus", "lantern_stalker", "starheart_engine", "rift_crowned"};
    for (const char* k : GK) {
      clearArena(A);
      std::string wk, pl; float wkK = 0, plK = 0;
      const bool listed = partsOf(k, wk, wkK, pl, plK);
      Creature* g = raise(A, k, 1);
      if (!g || !listed) { check(false, std::string(k) + ": its weak point and its plates listed"); continue; }
      g->data["gIntro"] = 0.f; g->hp = g->maxHp = 100000;
      Player& P = dress(A, loadoutFor(1), "Striker");
      auto blow = [&](int part) { DamageSource ds; ds.attacker = P.id; ds.knock = 0; ds.hitPart = part; g->data["bossDmgAt"] = 0.0; const float was = g->hp; damageEntity(*A.lv, *g, 10.f, ds); return was - g->hp; };
      const int wi = partIndex(*g, wk), pi = partIndex(*g, pl), bi = 0;
      const float w = blow(wi), q = blow(pi), b = blow(-1);
      char bb[200]; snprintf(bb, sizeof bb, "%s: its %s takes %.1f of a blow of 10, its %s %.1f, elsewhere %.1f", k, wk.c_str(), w, pl.c_str(), q, b);
      check(wi >= 0 && pi >= 0 && w >= b * 1.9f && q <= b * 0.55f && b > 0, bb);
      (void)bi;
      bye(A, P);
    }
  }

  printf("[the guardians: both ways, against the gear of their step]\n");
  const char* G[10] = {"dune_maw", "hollow_mother", "forge_titan", "swarm_mother", "bloom_queen", "geode_choir", "pale_colossus", "lantern_stalker", "starheart_engine", "rift_crowned"};
  for (int k = 1; k <= 10; k++) {
    const Loadout L = loadoutFor(k);
    const double ttd = timeToDie(A, G[k - 1], k, L);
    float dps = 0;
    const double ttk = timeToKill(A, G[k - 1], k, L, 400, &dps);
    char b[200];
    snprintf(b, sizeof b, "step %d, %s: a player who stands still lasts %.0f s (12-90); one who keeps firing beats it in %.0f s (45-180; %.1f a second)", k, G[k - 1], ttd, ttk, dps);
    check(ttd >= 12 && ttd <= 90 && ttk >= 45 && ttk <= 180, b);
  }

  if (guardiansOnly) { printf("\n%d passed, %d failed\n", passes, fails); return fails ? 1 : 0; }
  printf("[a world's own boss: both ways, against the gear of its band]\n");
  {
    const TrailPlan P = trailPlan(1335831723);
    int found = 0;
    for (int k = 1; k <= 9 && P.ok(); k++) {
      const TrailStep& S = *P.step(k);
      for (int b = 0; b < 6; b++) {
        const std::string key = S.star + "p" + std::to_string(b);
        const PlanetRecord* R = planetRecord(key, 1335831723);
        if (!R || !R->card.value("farLife", json::object()).contains("boss")) continue;
        const std::string boss = R->card["farLife"]["boss"].value("key", std::string());
        if (!creatureType(boss)) continue;
        const Loadout L = loadoutFor(k);
        const double ttd = timeToDie(A, boss, 0, L);
        float dps = 0;
        const double ttk = timeToKill(A, boss, 0, L, 400, &dps);
        char bb[220];
        snprintf(bb, sizeof bb, "band %d, %s's boss (tier %d): a player who stands still lasts %.0f s (12-90); firing, it falls in %.0f s (20-180)", k, key.c_str(), R->tier, ttd, ttk);
        check(ttd >= 12 && ttd <= 90 && ttk >= 20 && ttk <= 180, bb);
        found++;
        break;
      }
    }
    check(found >= 4, "a boss found on " + std::to_string(found) + " of the trail's bands");
  }

  printf("[the pirates and a derelict's hazards, against the first loadout and the fifth]\n");
  {
    const json SP = *readJson(dataDir() / "space" / "space_places.json");
    const json& PR = SP["pirates"];
    const json& HZ = SP["derelict"]["hazards"];
    for (int k : {1, 5}) {
      const Loadout L = loadoutFor(k);
      MultitoolSpec m; m.cls = L.cls; m.mk = L.mk; m.mods = L.toolMods;
      const MultitoolStats S = multitoolStats(m);
      // the raid: each raider's health and shield over the bolts' damage, at their rate, with the clip's heat between
      const float each = PR.value("health", 52.f) + PR.value("shield", 26.f);
      const float perBolt = std::min(20.f, S.boltDmg), rate = S.boltRate, clip = S.clip, cool = S.coolTime;
      const float bolts = std::ceil(each / perBolt), secsEach = bolts / rate + std::floor(bolts / std::max(1.f, clip)) * cool + 2.f;   // (+2 s to bring the next about)
      // how many come: by the system's lawlessness (data "count": calm, uneasy, unsafe, lawless); the first band's systems
      // are mostly uneasy (two), from the fifth on most are lawless (three)
      const int count = PR["count"][(size_t)(k >= 5 ? 3 : 1)].get<int>();
      const double window = PR.value("arrive", 3.0) + PR.value("battle", 20.0) + PR.value("interestTime", 30.0);
      const double driveOff = secsEach * count + 8;   // (+8 s: out through the airlock)
      // their shots at the ship: the first fault comes after the shields' soak and `faultEvery` hull hits
      const double perShot = PR.value("shotEvery", 1.6) / std::max(0.1, PR.value("hitOdds", 0.6) * count);
      const double firstFault = perShot * (2 + PR.value("faultEvery", 6));   // (the scout's shields soak a couple first)
      char b[220];
      snprintf(b, sizeof b, "step %d: %d raiders driven off in %.0f s of their %.0f s (at most three quarters of it); the first fault aboard after %.0f s (10 or more)", k, count, driveOff, window, firstFault);
      check(driveOff <= window * 0.75 && firstFault >= 10, b);
      // a derelict: a turret against you (its bolts, your suit) and you against it (its health in bolts)
      clearArena(A);
      Player& Pl = dress(A, L, "Boarder");
      double ttd = 0; int hits = 0;
      for (; ttd < 200 && !Pl.dead; ttd += HZ["turrets"].value("rate", 1.2)) { DamageSource src; src.type = "projectile"; damagePlayer(*A.lv, Pl, HZ["turrets"].value("damage", 2.f), src); hits++; Pl.invuln = 0; Pl.hurtTime = 0; }
      Pl.dead = false; Pl.hp = Pl.maxHp;
      const double turretTtk = std::ceil(HZ["turrets"].value("health", 10.f) / 3.f) / S.boltRate;
      DamageSource fsrc; fsrc.type = "explosion";
      const float before = Pl.hp; damagePlayer(*A.lv, Pl, HZ["floaters"].value("damage", 8.f), fsrc); const float burst = before - Pl.hp;
      Pl.dead = false; Pl.hp = Pl.maxHp;
      const float maxHp = Pl.maxHp;
      bye(A, Pl);
      snprintf(b, sizeof b, "step %d: a turret alone takes %.0f s to fell you (15 or more), you take %.1f s to break it; a mine's burst is %.1f of your %.0f health (under half)", k, ttd, turretTtk, burst, maxHp);
      check(ttd >= 15 && turretTtk <= 5 && burst < maxHp * 0.5f, b);
    }
  }
  printf("\n%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
