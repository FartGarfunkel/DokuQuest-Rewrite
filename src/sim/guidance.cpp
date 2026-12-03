// sim/guidance.cpp — the journal's "What next" and the first-time hints (sim/guidance.h).
#include "sim/guidance.h"
#include "sim/inventory.h"
#include "sim/rpg.h"
#include "sim/gear_level.h"
#include "sim/tech.h"
#include "sim/villagers.h"
#include "sim/magic_data.h"
#include "sim/creature.h"
#include "sim/content.h"
#include "sim/events.h"
#include "sim/ship.h"
#include "sim/trail.h"

namespace dq {

namespace {
// where a repair's materials are had (data/space/repairs.json "where"), in words: "" when unknown
std::string repairWhere(int n) {
  static const json R = [] { auto j = readJson(dataDir() / "space" / "repairs.json"); return j && j->contains("repairs") ? (*j)["repairs"] : json::array(); }();
  for (const json& r : R) if (r.value("n", 0) == n) {
    const std::string w = r.value("where", std::string());
    if (w == "home") return "the home world";
    if (w == "moon") return "the Moon";
    if (w == "rust") return "Rust";
    if (w == "thane+brimstone") return "Thane and its moon Brimstone";
    return w;
  }
  return "";
}
const json& sub(const json& j, const char* k) { static const json none = json::object(); return j.is_object() && j.contains(k) && j[k].is_object() ? j[k] : none; }
// a tech chip in the bag that would fill an empty slot (sim/tech.h)
const ItemStack* techToFit(const Player& p) {
  for (auto& s : p.inv) if (!s.empty()) if (const int sl = techItemSlot(s.id); sl >= 0 && !techFitted(p, sl)) return &s;
  return nullptr;
}
bool anyRep(const Player& p) { for (auto& [k, v] : sub(p.stats, "vrep").items()) if (v.is_number() && v.get<double>() != 0) return true; return false; }
bool anyGearLevel(const Player& p) { for (auto& s : p.armor) if (gearLevel(s) >= 2) return true; for (auto& s : p.inv) if (gearLevel(s) >= 2) return true; return false; }
std::string plural(int n, const std::string& one, const std::string& many) { return std::to_string(n) + " " + (n == 1 ? one : many); }
}

// ---- the first-time hints ----
const char* hintText(const std::string& k) {
  if (k == "tech") return "Tip: a tech chip! Fit it to your suit in your tablet's Tech tab (LB / RB in the menus). Body tech goes on the dodge button, legs tech on a jump in the air, head tech on its own button (Y, or the d-pad's right).";
  if (k == "rep") return "Tip: villages remember you. Jobs, trade and defending them raise your standing; Friends, the Trusted and the Honoured see more in the shops, and the best of them pay less. Harm a village and it falls.";
  if (k == "board") return "Tip: the quest board holds the day's bounties and supply runs. Take one (click, or A), do it, then come back here or to the villager for coins, experience and standing. New notes go up each day.";
  if (k == "gearlevel") return "Tip: your gear grows with use. Each level makes a tool work faster, a weapon strike harder and armour take more off a blow. Your tablet's Stats (K) shows where every number comes from.";
  if (k == "tame") return "Tip: a companion! It follows you and joins your stable (H, or a whistle). With an empty hand, sneak and use it to carry it; a War Horn calls all of yours to you.";
  return "";
}
bool hintSeen(const Player& p, const std::string& k) { return sub(p.stats, "hints").contains(k); }
bool hintOnce(Level& lv, Player& p, const std::string& k) {
  if (hintSeen(p, k) || !*hintText(k)) return false;
  if (!p.stats.is_object()) p.stats = json::object();
  if (!p.stats.contains("hints") || !p.stats["hints"].is_object()) p.stats["hints"] = json::object();
  p.stats["hints"][k] = 1;
  toast(lv, p, hintText(k), "hint");
  return true;
}
void hintsCheck(Level& lv, Player& p) {
  if (p.mode == "spectator") return;
  // (the points a new player starts with wait a couple of minutes: two tips in the first second of a world were noise)
  const bool settled = playTime(lv) >= 120;
  if (settled && techToFit(p)) hintOnce(lv, p, "tech");
  if (anyRep(p)) hintOnce(lv, p, "rep");
  if (settled && anyGearLevel(p)) hintOnce(lv, p, "gearlevel");
  if (!hintSeen(p, "tame"))
    for (auto& e : lv.entities()) if (auto* c = dynamic_cast<Creature*>(e.get())) if (!c->removed && c->tamed && c->owner == p.name && !isVillager(*c)) { hintOnce(lv, p, "tame"); break; }
}

// ---- What next ----
std::vector<NextGoal> whatNext(Level& lv, Player& p) {
  std::vector<NextGoal> g;
  // a world begun aboard the ship (the rule shipStart, sim/ship.h): the ship's next step is the most pressing, then (all
  // eight repairs done) the next fragment out among the stars
  if (lv.info.rules.is_object() && lv.info.rules.value("shipStart", false)) {
    if (!shipPowered(lv))
      g.push_back({"ship", "ship_beacon", "Get your ship's power back", "Reboot the ship's mind at the wall terminal beside the teleporter pad: it brings the main power back, the lights, the screens and the fabricator wake, and the debris scanner finds the first wreck."});
    else if (shipRepairsDone(lv) < 8) {
      for (const RepairLine& r : shipRepairs(lv, &p)) if (r.next) {
        const std::string where = repairWhere(r.n);
        std::string why = r.needs.empty() ? "You carry all it needs: use its burnt-out panel aboard to fit it."
                                          : "It still needs " + r.needs + ". Then use its burnt-out panel aboard.";
        if (!where.empty() && !r.needs.empty()) why += where == "the home world" ? " All of it is had on the home world." : " Its new metals are had on " + where + " (each one's card says where).";
        g.push_back({"ship", "ship_beacon", "Mend the ship: " + r.name + " (" + std::to_string(r.n) + " of 8)", why});
        break;
      }
    } else if (!shipHasJumped(lv))
      g.push_back({"ship", "star_chart", "Jump to the stars", "The jump coil is mended. At the star table open STARS, choose a star in the drive's reach and set off: the first fragment's star is a few jumps in toward the core, along the guide stars the map marks."});
    else if (const int k = trailNext(lv); k <= 10) {
      std::string why = trailGuardianName(k) + " guards it, out among the stars. The navigation table's STARS and the Rift Compass show the way; the journal's The Way In tells the stars.";
      std::string back; double bl = 0;
      if (trailWayBack(lv, back, bl)) why = "You are off the guide stars: jump back to " + trailStarName(back) + " (" + std::to_string((int)std::lround(bl)) + " light-years), then on along them. " + why;
      g.push_back({"ship", "rift_compass", "Follow the fragments: " + trailStepName(k), why});
    }
  }
  const bool shipEra = lv.info.rules.is_object() && lv.info.rules.value("shipStart", false) && shipRepairsDone(lv) < 8;
  // the story's next step: the journal's clue
  Story s = storyOf(lv, p);
  if (s.cur >= 0 && s.cur < (int)s.ch.size() && !s.ch[s.cur].done && s.ch[s.cur].id.rfind("ship_", 0) != 0 && !(s.ch[s.cur].id == "trail" && !g.empty() && g[0].key == "ship")) {
    const StoryChapter& c = s.ch[s.cur];
    g.push_back({"story", "book", "The story: " + c.t, "\"" + c.clue + "\" (Your story, a page back, reads it closer.)"});
  }
  // a tech chip waiting to be fitted
  if (const ItemStack* t = techToFit(p)) if (const TechDef* d = techOfItem(t->id))
    g.push_back({"tech", t->id, "Fit the " + std::string(d->name) + " tech", std::string(techSlotName(d->slot)) + " slot, in your tablet's Tech tab: " + d->does + "."});
  // a job: one to hand in, one under way, or the board
  {
    json& Q = npcStats(p)["quests"];
    const json* ready = nullptr; const json* going = nullptr;
    for (auto& q : Q) if (q.is_object()) { if (questReady(lv, p, q)) { if (!ready) ready = &q; } else if (!going) going = &q; }
    if (ready) g.push_back({"quest", "emerald", "Hand in: " + ready->value("title", std::string("a job")), "It's done: go back to the village for the reward."});
    else if (going) g.push_back({"quest", "paper", "Under way: " + going->value("title", std::string("a job")), going->value("text", std::string())});
    else if (!sub(p.stats, "vseen").empty()) g.push_back({"quest", "paper", "Take a job from a quest board", "Every village's board has bounties and supply runs, new each day: coins, experience and standing."});
    else if (!shipEra) g.push_back({"quest", "bell", "Find a village", "Villagers trade and give out jobs. Their quest board has work every day."});
  }
  // a piece of gear close to its next level
  {
    const ItemStack* best = nullptr; double left = 1e18;
    auto look = [&](const ItemStack& s) {
      if (s.empty() || !s.tag.is_object() || !s.tag.contains("gx")) return;
      const int L = gearLevel(s);
      if (L >= GEAR_MAX) return;
      const double need = gearXpFor(L + 1) - s.tag.value("gx", 0.0);
      if (need < left) { left = need; best = &s; }
    };
    for (auto& s : p.armor) look(s);
    look(p.held());
    if (best && left < 40)
      g.push_back({"gearlevel", best->id, itemName(*best) + ": nearly level " + std::to_string(gearLevel(*best) + 1), "Keep using it: each level makes it a little better at what it does."});
  }
  // a world not yet seen
  {
    const json& dims = sub(sub(p.stats, "explore"), "dims");
    static const std::vector<std::tuple<const char*, const char*, const char*, const char*>> W = {
      {"1", "netherrack", "Go down to the Ember Depths", "An obsidian frame (2 x 3 or more) lit with flint and steel opens the way."},
      {"2", "feather", "Go up to the Skylands", "A frame of glowstone filled from a water bucket opens the way up."},
      {"5", "end_stone", "Find the End", "A stronghold lies deep in the Overworld: twelve Eyes of Ender in its frames open the pool."}};
    for (auto& [k, icon, t, why] : W) if (!dims.contains(k)) { g.push_back({"world", icon, t, why}); break; }
  }
  // enough to choose from: the Compendium, new lands
  if (g.size() < 3) {
    int met = (int)sub(p.stats, "dex").size(), all = 0;
    if (reg().mobs.is_object()) for (auto& [k, m] : reg().mobs.items()) if (m.is_object() && !m.value("npc", false)) all++;
    g.push_back({"dex", "spawn_egg", "Meet new creatures", std::to_string(met) + " of " + std::to_string(all) + " met so far: the Compendium (in this journal) fills in as you get a good look at each."});
  }
  if (g.size() < 3) g.push_back({"lands", "empty_map", "Find a land you haven't seen", "Every new land has new creatures, plants and stones."});
  if (g.size() < 3) g.push_back({"gear", "anvil", "Better your gear", "Tools and armour gain levels as you use them; the anvil mends them and the smithing table upgrades them."});
  if (g.size() > 5) g.resize(5);
  return g;
}

namespace {
class GuidanceSystem : public LevelSystem {
public:
  explicit GuidanceSystem(Level& l) : lv(l) {
    if (!lv.events) return;
    // villagerScreen [player, "board", ...]: the quest board opened
    h = lv.events->on("villagerScreen", [this](const json& a) {
      if (lv.isRemote() || !a.is_array() || a.size() < 2 || !a[1].is_string() || a[1] != "board") return true;
      if (Player* p = findPlayer(lv, a[0].is_string() ? a[0].get<std::string>() : "")) hintOnce(lv, *p, "board");
      return true;
    });
  }
  ~GuidanceSystem() override { if (lv.events && h) lv.events->off(h); }
  const char* name() const override { return "guidance"; }
  void tick(Level& l, double dt) override {
    if (l.isRemote() || (acc += dt) < 1.5) return;
    acc = 0;
    for (auto& e : l.entities()) if (auto* p = dynamic_cast<Player*>(e.get())) if (!p->removed && !p->ghost && !p->dead) hintsCheck(l, *p);
  }
private:
  Level& lv; int h = 0; double acc = 0;
};
}

void registerGuidance() {
  static bool done = false;
  if (done) return;
  done = true;
  registerLevelSystem([](Level& l) -> std::shared_ptr<LevelSystem> { return std::make_shared<GuidanceSystem>(l); });
}

} // namespace dq
