// sim/far_sites.cpp — the places to find on a far world (gen/far_sites.h), round whoever walks out to them:
//   found: coming within a few blocks of a site tells you what it is and why it is there (the save keeps which you have
//     found: lv.info.data "farSites" {world: ["x,z"...]});
//   its crates: each filled the first time it is opened, from its table (sim/ship_salvage.h) by its own seed (the world's,
//     the realm, its place), so the same crate always holds the same; a storage section found grows the ship's hold;
//   the locator chain: a beacon's console, or a site locator (from wrecks and abandoned crates) used, points you to the
//     nearest site there you haven't found: its name, how far and which way, and a trail of motes toward it.
#include "sim/level.h"
#include "sim/player.h"
#include "sim/gameplay.h"
#include "sim/redstone.h"
#include "sim/ship_salvage.h"
#include "sim/ship_hold.h"
#include "gen/far_sites.h"
#include "gen/space_bodies.h"
#include "gen/generator.h"
#include "core/registry.h"
#include "world/world.h"
#include "world/dims.h"
#include <cmath>

namespace dq {

void registerFarSites();

namespace {

const DimGenerator* landGen(Level& lv, int realm) {
  World& w = lv.world(realm);
  return w.gen ? w.gen->forDim(DIM_OVERWORLD) : nullptr;
}
const char* compassWord(float dx, float dz) {   // (north is -z)
  static const char* W[8] = {"north", "north-east", "east", "south-east", "south", "south-west", "west", "north-west"};
  const int k = (int)std::lround(std::atan2(dx, -dz) / 0.785398f);
  return W[((k % 8) + 8) % 8];
}
std::string nameOf(const FarSite& s) { return farSiteInfo(s.kind).value("name", std::string("Something")); }

struct FarSites : LevelSystem {
  Level& lv; int hUse = -1; double acc = 0;
  explicit FarSites(Level& l) : lv(l) { if (lv.events) hUse = lv.events->on("itemUse", [this](const json& a) { return use(a); }); }
  ~FarSites() override { if (lv.events && hUse >= 0) lv.events->off(hUse); }
  const char* name() const override { return "farSites"; }

  json& foundOf(const std::string& world) {
    json& F = lv.info.data["farSites"];
    if (!F.is_object()) F = json::object();
    json& w = F[world];
    if (!w.is_array()) w = json::array();
    return w;
  }
  bool isFound(const std::string& world, const std::string& id) {
    for (const json& j : foundOf(world)) if (j.is_string() && j.get<std::string>() == id) return true;
    return false;
  }

  // ---- found: what it is, and why it is there ----
  void tick(Level&, double dt) override {
    if (lv.isRemote() || (acc += dt) < 0.5) return;
    acc = 0;
    for (auto& e : lv.entities()) {
      if (!e || e->removed || !e->isPlayer() || e->realm < REALM_FAR0) continue;
      Player* p = static_cast<Player*>(e.get());
      if (p->dead) continue;
      const BodyCard* b = bodyOfRealm(p->realm);
      const DimGenerator* g = b && b->land.contains("sites") ? landGen(lv, p->realm) : nullptr;
      if (!g) continue;
      const int r = 12, px = (int)std::floor(p->pos.x), pz = (int)std::floor(p->pos.z);
      std::vector<FarSite> v;
      g->sitesIn(px - r, pz - r, px + r, pz + r, v);
      for (const FarSite& s : v) {
        if (std::hypot((float)(s.x - px), (float)(s.z - pz)) > r || isFound(b->key, farSiteId(s))) continue;
        foundOf(b->key).push_back(farSiteId(s));
        const json& I = farSiteInfo(s.kind);
        const json why = I.value("why", json::array());
        lv.fx->message(p->id, "Found: " + nameOf(s) + ".", "good");
        if (!why.empty()) lv.fx->message(p->id, why[(size_t)(s.h % why.size())].get<std::string>());
        lv.fx->sound("levelup", p->pos, 8, 0.4f, 1.6f);
      }
    }
  }

  // ---- the crates: filled the first time ----
  void fill(Player& p, World& w, ivec3 at, json& be) {
    const std::string table = be["farLoot"].is_string() ? be["farLoot"].get<std::string>() : std::string();
    be.erase("farLoot");
    if (!be.contains("items") || !be["items"].is_array()) be["items"] = json::array();
    json& items = be["items"];
    while (items.size() < 27) items.push_back(nullptr);
    const SalvageLoot L = salvageRoll(table, wreckSeed(lv.info.seed, w.realm, at), true);
    size_t slot = 0;
    for (const ItemStack& st : L.items) {
      while (slot < items.size() && !items[slot].is_null()) slot++;
      if (slot < items.size()) items[slot++] = st.toJson();
      else dropItem(lv, w.realm, st, vec3(at) + vec3(0.5f, 1.2f, 0.5f), true);
    }
    if (L.holdSlots > 0) {
      const int got = shipHoldAddSlots(lv, L.holdSlots);
      lv.fx->message(p.id, got > 0 ? "A storage section, still sound: the ship's hold gains " + std::to_string(got) + (got == 1 ? " slot" : " slots")
                                   : std::string("A storage section, but the ship's hold is as big as its class allows"), "rare");
    }
    w.blockEntityChanged(at.x, at.y, at.z);
  }

  // ---- the locator chain: the nearest site not yet found ----
  bool locate(Player& p, const std::string& what) {
    const BodyCard* b = bodyOfRealm(p.realm);
    const DimGenerator* g = b && b->land.contains("sites") ? landGen(lv, p.realm) : nullptr;
    if (!g) { lv.fx->message(p.id, what + " hears nothing here. Only the far worlds' places answer it."); return false; }
    const int px = (int)std::floor(p.pos.x), pz = (int)std::floor(p.pos.z);
    const FarSite* best = nullptr; float bestD = 1e9f;
    std::vector<FarSite> v;
    for (int r : {400, 1000, 2000}) {
      v.clear();
      g->sitesIn(px - r, pz - r, px + r, pz + r, v);
      for (const FarSite& s : v) {
        const float d = std::hypot((float)(s.x - px), (float)(s.z - pz));
        if (d < 16 || d > r || d >= bestD || isFound(b->key, farSiteId(s))) continue;
        best = &s; bestD = d;
      }
      if (best) break;
    }
    if (!best) { lv.fx->message(p.id, what + " hears nothing within two thousand blocks."); return true; }
    const float ddx = (float)(best->x - px), ddz = (float)(best->z - pz);
    lv.fx->message(p.id, what + " picks up a signal: " + nameOf(*best) + ", " + std::to_string((int)std::lround(bestD)) + " blocks " + compassWord(ddx, ddz) + ".", "good");
    const vec3 dir = glm::normalize(vec3(ddx, 0, ddz));
    for (int k = 1; k <= 12; k++) lv.fx->particles("end_mote", p.pos + dir * (1.2f * k) + vec3(0, 1.3f, 0), 3);
    lv.fx->sound("click", p.pos, 10, 0.8f, 1.7f);
    return true;
  }

  bool use(const json& a) {
    if (!a.is_array() || a.size() < 6) return true;
    Player* p = rs::playerNamed(lv, a[0].is_string() ? a[0].get<std::string>() : std::string());
    if (!p) return true;
    const std::string item = a[1].is_string() ? a[1].get<std::string>() : std::string();
    const int face = a[5].is_number() ? a[5].get<int>() : -1;
    World& w = lv.world(p->realm);
    const Registry& R = reg();
    if (face >= 0) {
      const ivec3 at(a[2].get<int>(), a[3].get<int>(), a[4].get<int>());
      const BlockDef& D = R.block(w.getBlock(at.x, at.y, at.z));
      if (D.has("farSignal")) { if (!lv.isRemote()) locate(*p, "The console"); return false; }
      if (D.has("container")) {   // (a crate opened: its loot in it first; the locator in hand waits)
        if (!lv.isRemote()) if (json* be = w.blockEntity(at.x, at.y, at.z); be && be->contains("farLoot")) fill(*p, w, at, *be);
        return true;
      }
    }
    if (const ItemDef* d = item.empty() ? nullptr : R.item(item); d && d->has("farLocator")) {
      if (lv.isRemote()) return true;
      if (locate(*p, "The locator") && !p->creative()) { ItemStack& h = p->held(); if (h.id == item && --h.n <= 0) h = ItemStack(); }
      return false;
    }
    return true;
  }
};

}  // namespace

void registerFarSites() { registerLevelSystem([](Level& lv) { return std::make_shared<FarSites>(lv); }); }

}  // namespace dq
