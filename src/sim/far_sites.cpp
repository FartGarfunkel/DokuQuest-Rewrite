// sim/far_sites.cpp — the places to find on a far world (gen/far_sites.h, sim/far_sites.h), round whoever walks out to them:
//   found: coming within a few blocks of a site tells you what it is and why it is there; the save keeps it (and every site
//     located) per world, "farSiteMarks", sent to friends so their maps agree;
//   its crates: each filled the first time it is opened, from its table (sim/ship_salvage.h) by its own seed (the world's,
//     the realm, its place), so the same crate always holds the same; a storage section found grows the ship's hold;
//   the locator chain: a beacon's console, or a site locator (from wrecks and abandoned crates) used, points you to the
//     nearest site there you haven't found: its name, how far and which way, a trail of motes toward it; it is marked;
//   a monolith touched: its glyphs wake (its meta's 16), a line of what its makers left, and its gift (a rolled module);
//   an outpost's log console touched: the last entries of whoever lived there;
//   a guest's use of any of these done on the host (netAction "farSiteUse"), whose world is the real one;
//   the shells' collision: an invisible shell cell solid in the eighths its meta names, a shell's own block in the eighths
//     its shape fills (gen/far_sites.h farShellOctants), so doors are open and walls are solid where the mesh is.
#include "sim/far_sites.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/gameplay.h"
#include "sim/redstone.h"
#include "sim/ship_salvage.h"
#include "sim/ship_hold.h"
#include "gen/far_sites.h"
#include "gen/far_life.h"
#include "gen/space_bodies.h"
#include "gen/generator.h"
#include "core/registry.h"
#include "world/world.h"
#include "world/dims.h"
#include "world/shapes.h"
#include "common/noise.h"
#include <cmath>
#include <unordered_map>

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
std::string nameOf(const std::string& kind) { return farSiteInfo(kind).value("name", std::string("Something")); }

// ---- the shells' boxes ----
void octantBoxes(u8 m, std::vector<ShapeBox>& out) {
  for (int i = 0; i < 8; i++) if (m & (1 << i)) {
    const float x = (i & 1) * 8.f, y = ((i >> 1) & 1) * 8.f, z = ((i >> 2) & 1) * 8.f;
    out.push_back(ShapeBox(x, y, z, x + 8, y + 8, z + 8));
  }
}
bool shellCellBoxes(BlockId, u8 meta, ivec3, int purpose, std::vector<ShapeBox>& out, const World*) {
  if (purpose == ShapePurpose::Draw) return false;
  octantBoxes(meta, out);
  return true;
}
std::vector<std::string> g_shellOf;   // block id -> its shell ("dome", "hull", ...)
bool shellBlockBoxes(BlockId id, u8 meta, ivec3, int purpose, std::vector<ShapeBox>& out, const World*) {
  if (purpose == ShapePurpose::Draw) return false;
  if (purpose == ShapePurpose::Select) { out.push_back(ShapeBox(0, 0, 0, 16, 16, 16)); return true; }
  octantBoxes(farShellOctants(id < g_shellOf.size() ? g_shellOf[id] : std::string(), meta & 15, -0.5f, 0.f, -0.5f), out);
  return true;
}

// ---- the marks ----
json& marksOf(Level& lv, const std::string& world) {
  json& F = lv.info.data["farSiteMarks"];
  if (!F.is_object()) F = json::object();
  json& w = F[world];
  if (!w.is_array()) w = json::array();
  return w;
}
const json* marksOfC(const Level& lv, const std::string& world) {
  const json& D = lv.info.data;
  if (!D.is_object() || !D.contains("farSiteMarks") || !D["farSiteMarks"].is_object() || !D["farSiteMarks"].contains(world)) return nullptr;
  const json& w = D["farSiteMarks"][world];
  return w.is_array() ? &w : nullptr;
}
// a site marked: located (found false) or found; true when that's news
bool mark(Level& lv, const std::string& world, const FarSite& s, bool found) {
  json& W = marksOf(lv, world);
  const std::string id = farSiteId(s);
  for (json& m : W) if (m.value("i", std::string()) == id) {
    if (found && !m.value("f", false)) { m["f"] = true; return true; }
    return false;
  }
  W.push_back({{"i", id}, {"k", s.kind}, {"x", s.x}, {"z", s.z}, {"f", found}});
  return true;
}
bool isFound(const Level& lv, const std::string& world, const std::string& id) {
  if (const json* W = marksOfC(lv, world)) for (const json& m : *W) if (m.value("i", std::string()) == id) return m.value("f", false);
  // (a save from before the marks: the found ones by their places alone)
  const json& D = lv.info.data;
  if (D.is_object() && D.contains("farSites") && D["farSites"].is_object() && D["farSites"].contains(world) && D["farSites"][world].is_array())
    for (const json& j : D["farSites"][world]) if (j.is_string() && j.get<std::string>() == id) return true;
  return false;
}

struct FarSites : LevelSystem {
  Level& lv; int hUse = -1, hAct = -1; double acc = 0;
  explicit FarSites(Level& l) : lv(l) {
    if (!lv.events) return;
    hUse = lv.events->on("itemUse", [this](const json& a) { return use(a); });
    // netAction [player, "farSiteUse", [the itemUse args]]: a guest's use, done here on the host (whose world is the real one)
    hAct = lv.events->on("netAction", [this](const json& a) {
      if (lv.isRemote() || !a.is_array() || a.size() < 3 || a[1] != "farSiteUse" || !a[2].is_array()) return true;
      use(a[2]); return false;
    });
  }
  ~FarSites() override { if (lv.events) { if (hUse >= 0) lv.events->off(hUse); if (hAct >= 0) lv.events->off(hAct); } }
  const char* name() const override { return "farSites"; }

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
        if (std::hypot((float)(s.x - px), (float)(s.z - pz)) > r || isFound(lv, b->key, farSiteId(s))) continue;
        mark(lv, b->key, s, true);
        const json why = farSiteInfo(s.kind).value("why", json::array());
        lv.fx->message(p->id, "Found: " + nameOf(s.kind) + ".", "good");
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
    std::vector<FarSite> v;
    int best = -1; float bestD = 1e9f;
    for (int r : {400, 1000, 2000}) {
      v.clear(); best = -1; bestD = 1e9f;
      g->sitesIn(px - r, pz - r, px + r, pz + r, v);
      for (size_t i = 0; i < v.size(); i++) {
        const float d = std::hypot((float)(v[i].x - px), (float)(v[i].z - pz));
        if (d < 16 || d > r || d >= bestD || isFound(lv, b->key, farSiteId(v[i]))) continue;
        best = (int)i; bestD = d;
      }
      if (best >= 0) break;
    }
    if (best < 0) { lv.fx->message(p.id, what + " hears nothing within two thousand blocks."); return true; }
    const FarSite& s = v[(size_t)best];
    mark(lv, b->key, s, false);
    const float ddx = (float)(s.x - px), ddz = (float)(s.z - pz);
    lv.fx->message(p.id, what + " picks up a signal: " + nameOf(s.kind) + ", " + std::to_string((int)std::lround(bestD)) + " blocks " + compassWord(ddx, ddz) + ". It is on your maps.", "good");
    const vec3 dir = glm::normalize(vec3(ddx, 0, ddz));
    for (int k = 1; k <= 12; k++) lv.fx->particles("end_mote", p.pos + dir * (1.2f * k) + vec3(0, 1.3f, 0), 3);
    lv.fx->sound("click", p.pos, 10, 0.8f, 1.7f);
    return true;
  }

  // ---- a monolith touched: its marks wake, its makers' words, its gift ----
  void touchMonolith(Player& p, World& w, ivec3 at) {
    const u8 m = w.getMeta(at.x, at.y, at.z);
    const vec3 c = vec3(at) + vec3(0.5f, 3.f, 0.5f);
    if (m & 16) { lv.fx->message(p.id, "The glyphs glow quietly. They have said what they had to say."); return; }
    w.setMeta(at.x, at.y, at.z, (u8)(m | 16));
    const json lore = farLifeTable().value("monolithLore", json::array());
    if (!lore.empty()) lv.fx->message(p.id, lore[(size_t)(hash32(at.x, at.y, at.z, 0x4D0) % lore.size())].get<std::string>(), "rare");
    const SalvageLoot L = salvageRoll("far_monolith", wreckSeed(lv.info.seed, w.realm, at), true);
    for (const ItemStack& st : L.items) {
      lv.fx->message(p.id, "Something forms in your hand from the light: " + (reg().item(st.id) ? reg().item(st.id)->name : st.id) + ".", "good");
      const int left = giveItem(lv, p, st);
      if (left > 0) { ItemStack r = st; r.n = left; dropItem(lv, w.realm, r, p.pos + vec3(0, 1, 0), true); }
    }
    lv.fx->particles("end_mote", c, 24); lv.fx->particles("portal", c, 16);
    lv.fx->sound("levelup", c, 16, 0.6f, 0.7f);
    if (const BodyCard* b = bodyOfRealm(w.realm)) if (const DimGenerator* g = landGen(lv, w.realm)) {   // (it counts as found)
      std::vector<FarSite> v; g->sitesIn(at.x - 2, at.z - 2, at.x + 2, at.z + 2, v);
      for (const FarSite& s : v) mark(lv, b->key, s, true);
    }
  }
  // the monolith a hit belongs to: its own block, or the shell round it
  bool monolithAt(World& w, ivec3 hit, ivec3& out) {
    static const BlockId MONO = reg().blockId("far_site_monolith"), SHELL = reg().blockId("far_shell");
    const BlockId b = w.getBlock(hit.x, hit.y, hit.z);
    if (MONO && b == MONO) { out = hit; return true; }
    if (!SHELL || b != SHELL) return false;
    for (int dy = 0; dy >= -10; dy--) for (int dz = -2; dz <= 2; dz++) for (int dx = -2; dx <= 2; dx++)
      if (w.getBlock(hit.x + dx, hit.y + dy, hit.z + dz) == MONO) { out = hit + ivec3(dx, dy, dz); return true; }
    return false;
  }
  // an outpost's log console: one by a far site's dome
  bool logAt(World& w, ivec3 hit, ivec3& dome) {
    static const BlockId DOME = reg().blockId("far_site_dome");
    const BlockDef& D = reg().block(w.getBlock(hit.x, hit.y, hit.z));
    if (!DOME || (D.key != "op_console" && D.key != "op_wall_screen")) return false;
    for (int dz = -3; dz <= 3; dz++) for (int dx = -3; dx <= 3; dx++) if (w.getBlock(hit.x + dx, hit.y, hit.z + dz) == DOME) { dome = hit + ivec3(dx, 0, dz); return true; }
    return false;
  }
  void readLog(Player& p, ivec3 dome) {
    const json logs = farLifeTable().value("outpostLogs", json::array());
    if (logs.empty()) return;
    const json& L = logs[(size_t)(hash32(dome.x, dome.y, dome.z, 0x106) % logs.size())];
    lv.fx->message(p.id, "The console wakes on battery. Its last entries:");
    for (const json& t : L) if (t.is_string()) lv.fx->message(p.id, t.get<std::string>());
    lv.fx->sound("click", vec3(dome) + vec3(0.5f), 8, 0.6f, 1.2f);
  }

  bool use(const json& a) {
    if (!a.is_array() || a.size() < 6) return true;
    Player* p = rs::playerNamed(lv, a[0].is_string() ? a[0].get<std::string>() : std::string());
    if (!p) return true;
    const std::string item = a[1].is_string() ? a[1].get<std::string>() : std::string();
    const int face = a[5].is_number() ? a[5].get<int>() : -1;
    World& w = lv.world(p->realm);
    const Registry& R = reg();
    auto toHost = [&] { if (lv.net) lv.net->action(*p, "farSiteUse", a); };
    if (face >= 0) {
      const ivec3 at(a[2].get<int>(), a[3].get<int>(), a[4].get<int>());
      const BlockDef& D = R.block(w.getBlock(at.x, at.y, at.z));
      if (D.has("farSignal")) { if (lv.isRemote()) toHost(); else locate(*p, "The console"); return false; }
      ivec3 mono, dome;
      if (monolithAt(w, at, mono)) { if (lv.isRemote()) toHost(); else touchMonolith(*p, w, mono); return false; }
      if (logAt(w, at, dome)) { readLog(*p, dome); return false; }   // (words alone: read where you stand, guest or host)
      if (D.has("container")) {   // (a crate opened: its loot in it first; the locator in hand waits)
        if (json* be = w.blockEntity(at.x, at.y, at.z); be && be->contains("farLoot")) { if (lv.isRemote()) toHost(); else fill(*p, w, at, *be); }
        return true;
      }
    }
    if (const ItemDef* d = item.empty() ? nullptr : R.item(item); d && d->has("farLocator")) {
      if (lv.isRemote()) { toHost(); return false; }
      if (locate(*p, "The locator") && !p->creative()) { ItemStack& h = p->held(); if (h.id == item && --h.n <= 0) h = ItemStack(); }
      return false;
    }
    return true;
  }
};

}  // namespace

std::vector<FarSiteMark> farSiteMarks(const Level& lv, const std::string& world) {
  std::vector<FarSiteMark> out;
  if (const json* W = marksOfC(lv, world)) for (const json& m : *W) {
    FarSiteMark k; k.id = m.value("i", std::string()); k.kind = m.value("k", std::string()); k.name = nameOf(k.kind);
    k.x = m.value("x", 0); k.z = m.value("z", 0); k.found = m.value("f", false);
    out.push_back(k);
  }
  return out;
}
void farSiteMarkCounts(const Level& lv, const std::string& starKey, int& found, int& located) {
  found = located = 0;
  const json& D = lv.info.data;
  if (!D.is_object() || !D.contains("farSiteMarks") || !D["farSiteMarks"].is_object()) return;
  const std::string pre = starKey + "p";
  for (auto& [world, W] : D["farSiteMarks"].items()) {
    if (world.compare(0, pre.size(), pre) != 0 || !W.is_array()) continue;
    for (const json& m : W) (m.value("f", false) ? found : located)++;
  }
}
bool farSiteBearing(const Level& lv, const Player& p, vec3& dir, std::string& text) {
  const BodyCard* b = bodyOfRealm(p.realm);
  if (!b) return false;
  const FarSiteMark* best = nullptr; float bd = 1e9f;
  const std::vector<FarSiteMark> M = farSiteMarks(lv, b->key);
  for (const FarSiteMark& m : M) {
    if (m.found) continue;
    const float d = std::hypot(m.x + 0.5f - p.pos.x, m.z + 0.5f - p.pos.z);
    if (d < bd) { bd = d; best = &m; }
  }
  if (!best) return false;
  const vec3 to(best->x + 0.5f - p.pos.x, 0, best->z + 0.5f - p.pos.z);
  dir = bd > 0.5f ? to / bd : vec3(0, 0, -1);
  text = best->name + " (located): " + std::to_string((int)std::lround(bd)) + " blocks " + compassWord(to.x, to.z);
  return true;
}

void registerFarSites() {
  const Registry& R = reg();
  if (const BlockId sh = R.blockId("far_shell")) setPlacedShapes(sh, &shellCellBoxes);
  for (const BlockDef& b : R.blocks) if (b.has("farSite") && b.solid) {
    const std::string shape = b.str("organicShape");
    if (g_shellOf.size() <= b.id) g_shellOf.resize((size_t)b.id + 1);
    g_shellOf[b.id] = shape.rfind("site_", 0) == 0 ? shape.substr(5) : shape;
    setPlacedShapes(b.id, &shellBlockBoxes);
  }
  registerLevelSystem([](Level& lv) { return std::make_shared<FarSites>(lv); });
}

}  // namespace dq
