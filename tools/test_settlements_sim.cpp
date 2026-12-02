// tools/test_settlements_sim.cpp — the folk's half of tools/test_settlements.cpp (sim/settlements.h): their day, their
// coming and going, the quests (each kind taken and finished with only what the world gives), trade and its prices,
// standing, the inn's bed, and the save.
#include "sim/settlements.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/events.h"
#include "sim/creature.h"
#include "sim/crafting.h"
#include "sim/wallet.h"
#include "sim/gameplay.h"
#include "common/fs.h"
#include "gen/settlements.h"
#include "gen/far_life.h"
#include "gen/galaxy.h"
#include "gen/generator.h"
#include "gen/planet_record.h"
#include "gen/space_bodies.h"
#include "core/registry.h"
#include "common/threadpool.h"
#include "common/noise.h"
#include "world/dims.h"
#include <cmath>
#include <cstdio>
#include <map>
#include <set>

using namespace dq;

static int* P_ = nullptr; static int* F_ = nullptr;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? *P_ : *F_)++; }

void settleSimTests(int& passes, int& fails) {
  P_ = &passes; F_ = &fails;
  const json& T = settleTable();
  // ---- the day: every role asleep at night (a guard on watch), at work by day, most folk at the tavern at dusk ----
  {
    std::string bad;
    int duskTavern = 0, duskAll = 0;
    for (auto& [role, R] : T["roles"].items()) {
      for (u32 seed = 0; seed < 40; seed++) {
        const std::string night = settleActivity(role, -0.5f, false, seed), noon = settleActivity(role, 0.9f, true, seed), dusk = settleActivity(role, 0.1f, false, seed);
        if (role == "guard") { if (night != "watch") bad += " guard@night=" + night; continue; }
        if (night != "sleep") bad += " " + role + "@night=" + night;
        if (role != "folk" && noon != "work") bad += " " + role + "@noon=" + noon;
        if (role == "folk" && noon != "wander" && noon != "tavern") bad += " folk@noon=" + noon;
        if (role != "innkeeper") { duskAll++; duskTavern += dusk == "tavern"; }
        else if (dusk != "work") bad += " innkeeper@dusk=" + dusk;
      }
    }
    check(bad.empty(), "the day: asleep at night (the guards on watch), at work by day, the innkeeper behind the bar till late" + bad.substr(0, 300));
    check(duskAll > 0 && duskTavern * 10 >= duskAll * 7, "most of the folk at the tavern at dusk (" + std::to_string(duskTavern) + "/" + std::to_string(duskAll) + ")");
  }

  // ---- a world with a village on it ----
  const i32 seed = seedFromString("hello");
  setGalaxySeed(seed); setFarLifeSeed(seed);
  std::string world; SettleSite site; int realm = 0;
  for (const StarSystem& S : starSystems()) for (const std::string& k : S.worlds) {
    if (!world.empty()) break;
    const PlanetRecord* Pr = planetRecord(k, seed);
    if (!Pr || !Pr->land.contains("settlements") || !Pr->land["settlements"].value("inhabited", false)) continue;
    const BodyCard* b = bodyCard(k);
    if (!b) continue;
    WorldGenOptions o; o.seed = (i32)((u32)seed + (u32)b->realm * 1013u); o.extra = json{{"body", k}}; o.worldType = "planet";
    WorldGen g(o);
    int px = 0, pz = 0; g.forDim(DIM_OVERWORLD)->landingSpot(px, pz);
    std::vector<SettleSite> v; g.forDim(DIM_OVERWORLD)->settlesIn(px - 600, pz - 600, px + 600, pz + 600, v);
    for (const SettleSite& s : v) if (s.size != "hamlet") { world = k; site = s; realm = b->realm; break; }
  }
  check(!world.empty(), "a world of seed hello with a village or town on it (" + world + ")");
  if (world.empty()) return;
  auto plan = settlePlan(site);
  check(plan != nullptr, "its plan");
  if (!plan) return;
  printf("     %s on %s: %s of the %s, %zu buildings, %zu folk\n", plan->name.c_str(), world.c_str(), plan->size.c_str(), plan->people.c_str(), plan->blds.size(), plan->folk.size());

  ThreadPool pool(1); EventBus bus;
  LevelInfo li; li.name = "Settle"; li.seedText = "hello"; li.seed = seed;
  auto lvp = Level::create(userSub("saves"), li, &pool, &bus);
  Level& L = *lvp;
  L.world(realm);   // (its world open: its land's generator)
  auto pp = std::make_unique<Player>(); pp->name = "Walker"; pp->realm = realm;
  pp->pos = vec3(plan->cx + 0.5f, (float)(plan->F + 1 + dimBase(DIM_OVERWORLD)), plan->cz + 0.5f);
  Player& p = *pp;
  L.spawn(std::move(pp));

  // ---- the folk come when someone's near, the same ones each time ----
  {
    const SettleRef R = settlementAtPos(L, realm, p.pos);
    check(R.plan && R.plan->id == plan->id, "the settlement found from its own plaza");
    for (int i = 0; i < 3; i++) L.tick(0.5);
    const int n = settlersIn(L, realm);
    check(n == (int)plan->folk.size(), "its folk come when someone's in town (" + std::to_string(n) + " of " + std::to_string(plan->folk.size()) + ")");
    std::set<std::string> roles;
    for (auto& e : L.entities()) if (e && !e->removed && e->type == "settler") if (const json* F = settlerOf(*e)) roles.insert(F->value("k", std::string()));
    bool all = true;
    for (const char* r : {"settle_leader", "settle_innkeeper", "settle_trader", "settle_guard", "settle_smith"}) all &= roles.count(r) > 0;
    check(all, "among them the leader, the innkeeper, a trader, a guard and the smith (" + std::to_string(roles.size()) + " roles)");
  }

  // ---- the quests: every kind, taken and finished with what the world gives ----
  {
    std::map<std::string, int> taken, finished;
    std::string why;
    const json basics = readJson(dataDir() / "space" / "basics.json").value_or(json::object());
    const std::string bdump = basics.dump();
    for (i64 day = 1; day < 40 && finished.size() < 5; day++) {
      L.info.day = day;
      for (size_t fi = 0; fi < plan->folk.size(); fi++) {
        const json q = settleOffer(L, p, *plan, (int)fi, realm);
        if (q.is_null()) continue;
        const std::string kind = q.value("kind", std::string()), qid = q.value("id", std::string());
        if (finished.count(kind) && kind != "fetch") continue;
        std::string said;
        if (!settleTake(L, p, *plan, (int)fi, realm, said)) { why += " [take " + kind + ": " + said + "]"; continue; }
        taken[kind]++;
        json* mine = settleQuest(p, qid);
        if (!mine) { why += " [" + kind + " not kept]"; continue; }
        bool done = false;
        if (kind == "fetch") {   // (one of the basics every world gives: the land's drop rules name it)
          const std::string item = mine->value("item", std::string());
          if (bdump.find("\"" + item + "\"") == std::string::npos) why += " [fetch " + item + ": no world gives it]";
          giveItem(L, p, ItemStack(item, mine->value("need", 1)));
          done = settleTurnIn(L, p, *plan, (int)fi, qid, said);
        } else if (kind == "hunt") {   // (its beast is a creature there is; it falls, the job's done)
          const std::string beast = mine->value("beast", std::string());
          Creature* c = creatureType(beast) ? spawnCreature(L, realm, beast, p.pos + vec3(6, 0, 0)) : nullptr;
          if (!c) { why += " [hunt: no " + beast + "]"; continue; }
          c->data["settleQ"] = qid;
          DamageSrc ds; ds.type = "magic"; ds.attacker = p.id;
          for (int k = 0; k < 40 && c->alive(); k++) c->hurt(L, 50, ds);
          for (int k = 0; k < 4; k++) L.tick(0.1);
          done = settleTurnIn(L, p, *plan, (int)fi, qid, said);
        } else if (kind == "defend") {   // (the raid comes; when the last raider's down, it's won)
          std::vector<Creature*> rs;
          for (int k = 0; k < mine->value("raiders", 3); k++) if (Creature* c = spawnCreature(L, realm, "raider", p.pos + vec3(8 + k, 0, 0))) { c->data["settleQ"] = qid; rs.push_back(c); }
          (*mine)["state"] = "raid";
          DamageSrc ds; ds.type = "magic"; ds.attacker = p.id;
          for (size_t k = 0; k < rs.size(); k++) {
            for (int h = 0; h < 40 && rs[k]->alive(); h++) rs[k]->hurt(L, 50, ds);
            for (int t = 0; t < 3; t++) L.tick(0.1);
            if (k + 1 < rs.size() && settleQuestReady(L, p, *settleQuest(p, qid))) why += " [defend done before the last raider]";
          }
          done = settleTurnIn(L, p, *plan, (int)fi, qid, said);
        } else if (kind == "deliver") {   // (a parcel in your bag; the one it's for takes it)
          const std::string to = mine->value("to", std::string());
          const int toFolk = mine->value("toFolk", -1);
          SettleSite ts; settleSiteFrom(mine->value("toSite", json()), ts);
          auto tp = settlePlan(ts);
          bool parcel = false;
          for (const ItemStack& s : p.inv) if (!s.empty() && s.id == "settle_parcel" && s.tag.value("q", std::string()) == qid) parcel = true;
          if (!parcel) why += " [deliver: no parcel]";
          if (!tp || toFolk < 0 || toFolk >= (int)tp->folk.size()) { why += " [deliver: nobody to take it]"; continue; }
          if (tp->folk[(size_t)toFolk].role == "guard") why += " [deliver: to a guard]";
          done = settleHandOver(L, p, *tp, toFolk, said);
          (void)to;
        } else if (kind == "find") {   // (a site out there; walk to it)
          const vec3 at(mine->value("tx", 0) + 0.5f, p.pos.y, mine->value("tz", 0) + 0.5f);
          const vec3 back = p.pos;
          p.pos = at;
          for (int t = 0; t < 12; t++) L.tick(0.1);
          p.pos = back;
          done = settleTurnIn(L, p, *plan, (int)fi, qid, said);
        }
        if (done) finished[kind]++;
        else why += " [" + kind + " couldn't be finished: " + said + "]";
      }
    }
    std::string got; for (auto& [k, n] : finished) got += " " + k + "=" + std::to_string(n);
    printf("     quests taken:"); for (auto& [k, n] : taken) printf(" %s=%d", k.c_str(), n); printf("; finished:%s\n", got.c_str());
    check(why.empty(), "every quest taken was finished with only what the world gives" + why.substr(0, 600));
    check(finished.size() >= 4, "at least four kinds of quest offered and done in a month (" + got + ")");
    const double rep = settleRep(p, plan->people);
    check(rep > 0 && settleStep(rep) >= 1, "standing with the " + plan->people + " grows with the jobs done (" + std::to_string(rep) + ", " + settleStepName(settleStep(rep)) + ")");
  }

  // ---- trade: no line bought back for more than it's sold; standing takes a share off; a deal goes through ----
  {
    std::string bad;
    std::map<std::string, double> sellEach, buyEach;
    for (auto& [role, R] : T["roles"].items()) for (const json& l : R.value("lines", json::array())) {
      const std::string it = l.value("item", std::string()); const double each = (double)l.value("price", 1) / std::max(1, l.value("n", 1));
      if (it.rfind("tech:", 0) == 0 || it == "room") continue;
      if (l.value("sells", true)) sellEach[it] = sellEach.count(it) ? std::min(sellEach[it], each) : each;
      else buyEach[it] = std::max(buyEach[it], each);
    }
    for (auto& [it, b] : buyEach) if (sellEach.count(it) && b * 1.15 > sellEach[it]) bad += " " + it;   // (bought back at a Hero's rate)
    check(bad.empty(), "no settlement buys a thing back for what it sells it at, even to a Hero" + bad);
    int tr = -1;
    for (size_t i = 0; i < plan->folk.size(); i++) if (plan->folk[i].role == "innkeeper") tr = (int)i;
    const auto L0 = settleLines(L, p, *plan, tr);
    int bread = -1; for (size_t i = 0; i < L0.size(); i++) if (L0[i].item == "bread") bread = (int)i;
    Bags b{&p.inv, nullptr};
    b.remove(WALLET_COIN, b.count(WALLET_COIN));
    giveItem(L, p, ItemStack(WALLET_COIN, 20));
    const int before = b.count("bread"), coins = b.count(WALLET_COIN);
    std::string said;
    const bool ok = bread >= 0 && settleDeal(L, p, *plan, tr, bread, said);
    check(ok && b.count("bread") == before + L0[(size_t)bread].n && b.count(WALLET_COIN) == coins - L0[(size_t)bread].price,
          "a deal at the bar: the bread in your bag, the coins out of it (" + said + ")");
    // the standing's share
    Player q; q.name = "Fresh";
    const auto Lq = settleLines(L, q, *plan, tr);
    settleRepAdd(L, q, plan->people, 200);
    const auto Lh = settleLines(L, q, *plan, tr);
    bool cheaper = !Lq.empty();
    for (size_t i = 0; i < Lq.size() && i < Lh.size(); i++) if (Lq[i].sells && Lq[i].price >= 4 && Lh[i].price >= Lq[i].price) cheaper = false;
    check(cheaper, "a Hero pays less than a stranger at every stall");
  }

  // ---- the inn: a bed rented for the night ----
  {
    std::string said;
    Bags b{&p.inv, nullptr};
    giveItem(L, p, ItemStack(WALLET_COIN, 5));
    const bool had = settleHasRoom(L, p, plan->id);
    const bool ok = settleRentRoom(L, p, *plan, said);
    const bool now = settleHasRoom(L, p, plan->id);
    L.info.day += 3;
    const bool later = settleHasRoom(L, p, plan->id);
    check(!had && ok && now && !later, "a bed at the inn rented for the night, gone in three days (" + said + ")");
    bool innBeds = false;
    for (const SettleSpot& s : plan->spots) if (s.kind == "inn") innBeds = true;
    check(innBeds, "the tavern has beds for travellers");
  }

  // ---- the save: your standing and your jobs kept ----
  {
    std::string said;
    for (size_t fi = 0; fi < plan->folk.size(); fi++) if (!settleOffer(L, p, *plan, (int)fi, realm).is_null()) { settleTake(L, p, *plan, (int)fi, realm, said); break; }
    const json saved = p.save();
    Player back; back.load(saved);
    const json& a = p.data["settle"]; const json& c = back.data.value("settle", json::object());
    check(!a.empty() && a == c && settleRep(back, plan->people) == settleRep(p, plan->people) && c.value("q", json::object()).size() == a["q"].size(),
          "your standing and your jobs kept through a save and a load (" + std::to_string(c.value("q", json::object()).size()) + " jobs)");
  }
}
