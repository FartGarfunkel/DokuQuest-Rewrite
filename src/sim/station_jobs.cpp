// sim/station_jobs.cpp — the waystation's job board (data/space/jobs.json; ui/jobs_screen.cpp): three jobs a day, the same
// for everyone, each player taking their own: deliveries (bring the board so many of a world's goods) and bounties (kill so
// many of a world's creatures, on that world). Take one at the board, come back and turn it in for its pay (into your bank
// account: sim/wallet.h) and experience. A player's jobs are kept in Player::data "jobs" ({day, taken: {id: have}, done: [ids]}); a guest's go to
// their game with the rest of their own record (net/server_host.cpp "jb").
#include "sim/station.h"
#include "sim/content.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/events.h"
#include "sim/crafting.h"
#include "sim/villagers_internal.h"
#include "sim/wallet.h"
#include "gen/space_bodies.h"
#include "sim/station_kind.h"
#include <set>
#include "sim/creature.h"
#include "core/registry.h"
#include "common/fs.h"
#include "common/noise.h"

namespace dq {

namespace {
const json& data() { static const json J = readJson(dataDir() / "space" / "jobs.json").value_or(json::object()); return J; }
std::string label(const std::string& k) { const ItemDef* d = reg().item(k); return d ? d->name : k; }
i64 today(Level& lv) { return lv.info.day; }

json& jobsOf(Player& p, i64 day) {
  if (!p.data.is_object()) p.data = json::object();
  json& J = p.data["jobs"];
  if (!J.is_object() || J.value("day", (i64)-1) != day) J = json{{"day", day}, {"taken", json::object()}, {"done", json::array()}};   // (a new day, a new board)
  return J;
}
}

std::vector<StationJob> stationJobs(Level& lv, int realm) {
  std::vector<StationJob> out;
  const json& D = data();
  const i64 day = today(lv);
  const int n = D.value("perDay", 3);
  // the work at this station: the waystation's from data/space/jobs.json; a far star's made from its own worlds (their
  // creatures to hunt there, their goods to bring, nebulite in the far ring)
  const StarSystem* far = nullptr;
  if (realm != REALM_STATION) { const std::string sk = stationKeyOfRealm(realm); far = sk.empty() ? nullptr : systemOfStation(sk); }
  json local = json::object();
  if (far) {
    local["deliver"] = json::array(); local["bounty"] = json::array();
    std::set<std::string> seenOre, seenMob;
    const int ring = far->open ? std::clamp(3 + far->band, 3, 12) : far->ring;   // (an open star's pay: a far ring's and more each band in)
    for (const std::string& wk : far->worlds) {
      const BodyCard* b = bodyCard(wk); if (!b) continue;
      if (b->land.contains("ores")) for (const json& o : b->land["ores"]) {
        const std::string blk = o.value("block", std::string());
        const BlockDef& bd = reg().block(reg().blockId(blk));
        const std::string drop = bd.str("drop");
        if (drop.empty() || !reg().item(drop) || !seenOre.insert(drop).second) continue;
        local["deliver"].push_back({{"item", drop}, {"min", 3}, {"max", 10}, {"base", 6 + 4 * ring}, {"per", 1 + ring + bd.tier}, {"xp", 2 + ring}});
      }
      for (const json& l : b->life) {
        const std::string t = l.value("type", std::string());
        const CreatureType* ct = creatureType(t);
        if (!ct || !seenMob.insert(wk + t).second) continue;
        std::string nm = ct->label; if (nm.rfind("a ", 0) == 0) nm = nm.substr(2); else if (nm.rfind("an ", 0) == 0) nm = nm.substr(3);
        local["bounty"].push_back({{"type", t}, {"world", wk}, {"name", nm + "s"}, {"min", 2}, {"max", 6}, {"base", 8 + 4 * ring}, {"per", 3 + ring}, {"xp", 6 + 3 * ring}});
      }
    }
  }
  const json& J = far ? local : D;
  std::vector<const json*> pool;
  for (const char* k : {"deliver", "bounty"}) if (J.contains(k)) for (const json& t : J[k]) pool.push_back(&t);
  if (pool.empty()) return out;
  const int salt = far ? 9191 + 31 * (far->index + 1) : 9191;
  std::set<size_t> used;
  for (int k = 0; k < n && used.size() < pool.size(); k++) {
    u32 h = hash32((i32)lv.info.seed, (int)day, k, salt);
    size_t i = h % pool.size(); while (used.count(i)) i = (i + 1) % pool.size();
    used.insert(i);
    const json& t = *pool[i];
    StationJob j; j.id = "d" + std::to_string(day) + (far ? "s" + std::to_string(far->index) : std::string()) + "j" + std::to_string(k);
    const int lo = t.value("min", 1), hi = std::max(lo, t.value("max", lo));
    j.need = lo + (int)((h >> 12) % (u32)(hi - lo + 1));
    j.pay = t.value("base", 0) + t.value("per", 1) * j.need; j.xp = t.value("xp", 1) * j.need;
    if (t.contains("item")) {
      j.kind = "deliver"; j.item = t.value("item", std::string());
      if (!reg().item(j.item)) continue;
      j.title = "Delivery: " + label(j.item);
      j.text = std::string(far ? "The station's" : "The waystation's") + " stores want " + std::to_string(j.need) + " " + label(j.item) + ". Bring them to the board.";
    } else {
      j.kind = "bounty"; j.type = t.value("type", std::string()); j.world = t.value("world", std::string());
      const BodyCard* b = bodyCard(j.world);
      const std::string nm = t.value("name", j.type), where = b ? b->name : j.world;
      j.title = "Bounty: " + nm + " on " + where;
      j.text = "The survey crews on " + where + " are troubled by " + nm + ". Kill " + std::to_string(j.need) + " of them there.";
    }
    out.push_back(j);
  }
  return out;
}

JobState stationJobState(Player& p, const StationJob& j, i64 day) {
  const json& J = jobsOf(p, day);
  for (const json& d : J["done"]) if (d == j.id) return JobState{true, true, j.need};
  if (!J["taken"].contains(j.id)) return JobState{false, false, 0};
  int have = J["taken"][j.id].get<int>();
  if (j.kind == "deliver") { Bags bags{&p.inv, nullptr}; have = bags.count(j.item); }
  return JobState{true, false, have};
}

bool stationJobAct(Level& lv, Player& p, const std::string& id) {
  const i64 day = today(lv);
  const auto jobs = stationJobs(lv, p.realm);
  const StationJob* j = nullptr; for (auto& x : jobs) if (x.id == id) j = &x;
  if (!j) { lv.fx->message(p.id, "That job's gone from the board"); return false; }
  json& J = jobsOf(p, day);
  const JobState s = stationJobState(p, *j, day);
  if (s.done) { lv.fx->message(p.id, "You've done that one today"); return false; }
  if (!s.taken) {
    J["taken"][j->id] = 0;
    lv.fx->message(p.id, "Taken: " + j->title, "good");
    lv.fx->sound("page", p.pos, 8, 0.6f, 1.f);
    return true;
  }
  if (s.have < j->need) { lv.fx->message(p.id, j->title + ": " + std::to_string(s.have) + " of " + std::to_string(j->need)); return false; }
  if (j->kind == "deliver") { Bags bags{&p.inv, nullptr}; bags.remove(j->item, j->need); }
  J["taken"].erase(j->id); J["done"].push_back(j->id);
  walletEarn(lv, p, j->pay, j->title);
  {   // (your standing at the waystation: sim/station.h)
    const int before = stationStandingLevel(p);
    if (!p.data.is_object()) p.data = json::object();
    p.data["standing"] = stationStanding(p) + std::max(4, j->pay / 2);
    if (stationStandingLevel(p) > before) lv.fx->message(p.id, std::string("The waystation counts you a ") + stationStandingName(p) + " now: its stalls give you a better price", "rare");
  }
  grantXp(lv, p, j->xp, p.pos + vec3(0, 1, 0));
  lv.fx->message(p.id, "Job done: " + j->title + ". " + coinText(j->pay) + " into your account and " + std::to_string(j->xp) + " experience", "rare");
  lv.fx->sound("levelup", p.pos, 10, 0.5f, 1.2f);
  return true;
}

namespace {
struct JobSystem : LevelSystem {
  EventBus* bus = nullptr; int hDeath = 0;
  explicit JobSystem(Level& lv) {
    bus = lv.events; if (!bus) return;
    Level* L = &lv;
    // a bounty's kills: the creature, killed by the player who took the job, on that job's world
    hDeath = bus->on("mobDeath", [L](const json& a) {
      if (L->isRemote() || !a.is_array() || a.size() < 2 || !a[0].is_object() || !a[1].is_string()) return true;
      Player* p = findPlayer(*L, a[1].get<std::string>());
      if (!p || !p->data.is_object() || !p->data.contains("jobs")) return true;
      const std::string type = a[0].value("type", std::string());
      const i64 day = L->info.day;
      json& J = jobsOf(*p, day);
      std::vector<StationJob> all = stationJobs(*L, REALM_STATION);   // (every station's: a bounty taken at any of them)
      for (int k = 0; k < (int)starSystems().size(); k++) if (starSystems()[k].station) { auto v = stationJobs(*L, REALM_FAR_STATION0 + k); all.insert(all.end(), v.begin(), v.end()); }
      if (L->info.data.is_object() && L->info.data.contains("galaxy") && L->info.data["galaxy"].contains("realms"))   // (the open stars' stations been to)
        for (auto& [sk, base] : L->info.data["galaxy"]["realms"].items()) if (const StarSystem* os = starSystem(sk); os && os->station && starStationRealm(*os) >= 0) {
          auto v = stationJobs(*L, starStationRealm(*os)); all.insert(all.end(), v.begin(), v.end());
        }
      for (const StationJob& j : all) {
        if (j.kind != "bounty" || j.type != type || !J["taken"].contains(j.id)) continue;
        const BodyCard* b = bodyCard(j.world);
        if (!b || p->realm != b->realm) continue;
        const int have = J["taken"][j.id].get<int>() + 1;
        if (have > j.need) continue;
        J["taken"][j.id] = have;
        L->fx->message(p->id, j.title + ": " + std::to_string(have) + " of " + std::to_string(j.need) + (have == j.need ? ". Back to the waystation's board for your pay" : ""), have == j.need ? "good" : "");
      }
      return true;
    }, -50);
  }
  ~JobSystem() override { if (bus) bus->off(hDeath); }
  const char* name() const override { return "station jobs"; }
};
}

void registerStationJobs() {
  registerLevelSystem([](Level& lv) -> std::shared_ptr<LevelSystem> { return std::make_shared<JobSystem>(lv); });
}

} // namespace dq
