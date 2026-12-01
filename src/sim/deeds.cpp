// sim/deeds.cpp — see deeds.h
#include "sim/deeds.h"
#include "sim/rpg.h"
#include "sim/creature.h"
#include "sim/content.h"
#include "sim/villagers.h"
#include "sim/achievements.h"
#include "sim/magic_data.h"
#include "core/metals.h"
#include "core/registry.h"
#include <cmath>
#include <unordered_map>

namespace dq {

// ---- deeds ----------------------------------------------------------------------------------------------------------------
static const json& deedsOf(const Player& p) {
  static const json none = json::object();
  if (!p.data.is_object()) return none;
  auto it = p.data.find("deeds");
  return it != p.data.end() && it->is_object() ? *it : none;
}
bool deedDone(const Player& p, const std::string& key) { const json& D = deedsOf(p); return D.contains("got") && D["got"].is_object() && D["got"].contains(key); }

bool deedGrant(Level& lv, Player& p, const std::string& key, const std::string& why, const ItemStack& keepsake) {
  if (deedDone(p, key)) return false;
  if (!p.data.is_object()) p.data = json::object();
  json& D = p.data["deeds"];
  if (!D.is_object()) D = json::object();
  if (!D["got"].is_object()) D["got"] = json::object();
  D["got"][key] = 1;
  std::string what = why;
  if (!keepsake.empty()) {
    const std::string nm = keepsake.tag.is_object() && keepsake.tag.contains("name") && keepsake.tag["name"].is_string() ? keepsake.tag["name"].get<std::string>() : keepsake.id;
    what += " \xE2\x80\x94 a keepsake: " + nm;
    static_cast<void (*)(Level&, Player&, const ItemStack&)>(&giveOrDrop)(lv, p, keepsake);   // into the bag, else at their feet (sim/content.h)
  }
  if (lv.fx) lv.fx->message(p.id, what, "epic");
  if (lv.fx) lv.fx->soundUi(p.id, "levelup");
  return true;
}

// a small thing to keep from each chapter of the story: an item of the chapter's own, with its name on it
ItemStack deedKeepsake(const std::string& chapter, const std::string& title) {
  static const std::unordered_map<std::string, std::pair<const char*, const char*>> K = {
    {"village", {"emerald", "Token of the First Village"}},   {"iron", {"iron_nugget", "First Iron"}},
    {"tear", {"amethyst_shard", "Shard of the Tear"}},         {"keepers", {"compass", "The Keepers' Compass"}},
    {"depths", {"cinder_powder", "Ember from Below"}},         {"skylands", {"feather", "Feather from the Clouds"}},
    {"gateway", {"glowstone_dust", "Light of the Gateway"}},   {"realm", {"rift_crystal", "Splinter of His Realm"}},
    {"storm", {"ghast_tear", "The Storm's Last Tear"}},        {"seal", {"nether_star", "Star of the Seal"}},
    {"end", {"ender_pearl", "Pearl of the End"}},              {"deepdark", {"echo_shard", "Echo of the Deep"}},
    {"dragons", {"dragon_scale", "The Dragonslayer's Scale"}},
  };
  auto it = K.find(chapter);
  if (it == K.end() || !reg().item(it->second.first)) return {};
  ItemStack s(it->second.first, 1);
  s.tag = json{{"name", it->second.second}, {"keepsake", chapter}, {"chapter", title}};
  return s;
}

void deedsCheckStory(Level& lv, Player& p) {
  if (p.creative()) return;
  const Story s = storyOf(lv, p);
  for (const StoryChapter& c : s.ch)
    if (c.done && !deedDone(p, "ch:" + c.id)) deedGrant(lv, p, "ch:" + c.id, "Chapter done: " + c.t, deedKeepsake(c.id, c.t));
}

// the achievements that take a real journey or a real fight: deeds
bool deedHardAchievement(const std::string& id) {
  static const char* H[] = {"diamond", "enchant", "forge", "nether", "blaze", "sky", "end", "dragon", "glide", "wither", "storm"};
  for (const char* h : H) if (id == h) return true;
  return false;
}
void deedsOnAchievement(Level& lv, Player& p, const std::string& id) {
  if (lv.isRemote() || p.creative() || !deedHardAchievement(id)) return;
  std::string title = id;
  for (auto& d : achievementList()) if (id == d.id) title = d.title;
  deedGrant(lv, p, "ach:" + id, "Achievement: " + title);
}

static void bossBeaten(Level& lv, Player& p, const std::string& type) {
  if (p.creative() || p.dead) return;
  const CreatureType* ct = creatureType(type);
  std::string nm = ct && !ct->label.empty() ? ct->label : type;
  if (!nm.empty()) nm[0] = (char)std::toupper((unsigned char)nm[0]);
  deedGrant(lv, p, "boss:" + type, "First time beating " + nm);
}

// ---- the checker --------------------------------------------------------------------------------------------------------
void registerDeeds() {
  static bool done = false;
  if (done) return;
  done = true;
  registerLevelSystem([](Level& lv) -> std::shared_ptr<LevelSystem> {
    struct S : LevelSystem {
      Level* L = nullptr; double t = 0; std::vector<int> hs;
      const char* name() const override { return "deeds"; }
      ~S() override { if (L && L->events) for (int h : hs) L->events->off(h); }
      void tick(Level& lv, double dt) override {
        if (lv.isRemote() || (t += dt) < 2) return;
        t = 0;
        for (auto& e : lv.entities()) if (!e->removed && e->isPlayer()) {
          auto* p = static_cast<Player*>(e.get());
          if (!p->dead) deedsCheckStory(lv, *p);
        }
      }
    };
    auto s = std::make_shared<S>(); s->L = &lv;
    if (lv.events) {
      // a boss falls: a deed the first time, to whoever struck it down and everyone close by
      s->hs.push_back(lv.events->on("mobDeath", [&lv](const json& a) {
        if (lv.isRemote() || !a.is_array() || a.empty() || !a[0].is_object()) return true;
        const std::string type = a[0].value("type", std::string());
        const CreatureType* ct = creatureType(type);
        if (!ct || !ct->boss) return true;
        const vec3 at(a[0].value("x", 0.f), a[0].value("y", 0.f), a[0].value("z", 0.f));
        Player* killer = nullptr;   // (a guest's copy too: their deeds are kept here, the host's)
        if (a.size() > 1 && a[1].is_string()) for (Player* p : levelPlayers(lv, true)) if (p->name == a[1].get<std::string>()) killer = p;
        if (killer) bossBeaten(lv, *killer, type);
        for (auto& e : lv.entities()) {
          if (e->removed || !e->isPlayer() || e.get() == killer) continue;
          if (killer && e->realm != killer->realm) continue;
          if (glm::distance(e->pos, at) < 48) bossBeaten(lv, *static_cast<Player*>(e.get()), type);
        }
        return true;
      }));
    }
    return s;
  });
}

} // namespace dq
