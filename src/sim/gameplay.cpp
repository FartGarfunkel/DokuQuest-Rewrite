// sim/gameplay.cpp — feedback, items on the ground (DroppedItem), block drops (game.js + obtain.js),
// falling trees, XP, and the per-level gameplay system (clock, item merging, crowding, world systems).
#include "sim/gameplay.h"
#include "sim/felled.h"
#include "sim/dyntree.h"
#include "sim/rules.h"
#include "sim/worldsys.h"
#include "sim/catchup.h"
#include "sim/blockfx.h"
#include "sim/combat.h"
#include "sim/controller.h"
#include <random>
#include <unordered_set>

namespace dq {

static double rnd() { static thread_local std::mt19937 g{std::random_device{}()}; return std::uniform_real_distribution<double>(0, 1)(g); }

GameplayHooks& hooks() { static GameplayHooks h; return h; }

// ---- feedback ---------------------------------------------------------------------------------
void toast(Level& lv, const Player& p, const std::string& msg, const std::string& kind) {
  lv.fx->message(p.id, msg, kind);
  if (lv.events) lv.events->emit("toast", json::array({p.name, msg, kind}));
}
void toastAll(Level& lv, const std::string& msg, const std::string& kind) { lv.fx->message(0, msg, kind); }
void sfxUi(Level& lv, const Player& p, const std::string& name) { lv.fx->soundUi(p.id, name); }
void sfxAt(Level& lv, const std::string& name, vec3 pos, float range) { lv.fx->sound(name, pos, range); }
void sfxMaterial(Level& lv, const std::string& mat, const std::string& kind, vec3 pos) { lv.fx->material(mat, kind, pos); }
void burst(Level& lv, vec3 pos, const std::string& tile, int count, float speed) { lv.fx->particles("burst", pos, count, {{"tile", tile}, {"speed", speed}}); }
void floatText(Level& lv, const Player& p, vec3 pos, const std::string& text, const std::string& color) {
  lv.fx->particles("text", pos, 1, {{"text", text}, {"color", color}, {"player", p.id}});
}
void openScreen(Level& lv, const Player& p, const std::string& kind, const json& opts) {
  if (lv.events) lv.events->emit("screenOpen", json::array({p.name, kind, opts}));
}

int dirOf(float nx, float nz) { return std::fabs(nx) > std::fabs(nz) ? (nx > 0 ? 1 : 3) : (nz > 0 ? 2 : 0); }
int lookDir(const Player& p) { return dirOf(-std::sin(p.yaw), -std::cos(p.yaw)); }
int facingMeta(const Player& p) {
  float fx = -std::sin(p.yaw), fz = -std::cos(p.yaw);
  return std::fabs(fx) > std::fabs(fz) ? (fx > 0 ? 3 : 1) : (fz > 0 ? 2 : 0);
}

std::vector<Player*> playersIn(Level& lv, int realm) {
  std::vector<Player*> out;
  for (auto& e : lv.entities()) if (!e->removed && e->isPlayer() && e->realm == realm) out.push_back(static_cast<Player*>(e.get()));
  return out;
}
bool isMob(const Entity& e) { return !e.isPlayer() && reg().mobs.is_object() && reg().mobs.contains(e.type); }

const std::vector<BlockId>& soilIds() {
  static std::vector<BlockId> v; static size_t built = 0;
  if (built != reg().blocks.size()) {
    const KnownBlocks& B = KB();
    v.clear();
    for (BlockId id : {B.grass, B.dirt, B.snowy_grass, B.sky_grass, B.podzol, B.coarse_dirt, B.moss_block, B.rooted_dirt, B.mycelium, B.farmland, B.mud,
                       B.dirt_with_dry_grass, B.dry_dirt_with_dry_grass, B.dirt_with_coniferous_litter, B.dirt_with_rainforest_litter, B.dry_dirt, B.peat}) if (id) v.push_back(id);
    for (const char* k : {"skyland_grass_block", "skyland_dirt", "end_moss", "end_mycelium", "chorus_nylium", "jungle_moss", "pink_moss", "shadow_grass", "amber_moss", "crystal_moss", "rutiscus", "sangnum", "cave_moss"})
      if (BlockId id = reg().blockId(k)) v.push_back(id);   // the Skylands' soil and the End lands' turf grow things too
    built = reg().blocks.size();
  }
  return v;
}

// ---- items ----------------------------------------------------------------------------------
int giveItem(Level& lv, Player& p, ItemStack s) {
  int n0 = s.n;
  int left = p.give(s);
  if (left < n0) {
    sfxUi(lv, p, "pop");
    if (lv.events) lv.events->emit("pickup", json::array({p.name, s.id, n0 - left}));
  }
  return left;
}


// A dropped item: floats, gets pulled in by players near it, merges, takes root, fades after 5 minutes.
static const std::unordered_set<std::string> KEEP_DROPS = {"realm_fragment", "heart_crystal", "watcher_blade", "rift_staff", "ember_blade", "cinder_core", "elytra", "dragon_egg_ender", "pocket_key"};
class ItemEntity : public Entity {
public:
  ItemEntity() { type = "item"; w = 0.15f; h = 0.3f; }
  ItemStack stack;
  float pickupDelay = 0.6f, plantT = -1;
  bool floating = false;
  void sync() { data["stack"] = stack.toJson(); data["pickupDelay"] = pickupDelay; }
  bool fireproof() const {
    const std::string& id = stack.id;
    return startsWith(id, "cinderite") || id == "ember_blade" || id == "cinder_core" || id == "realm_fragment" || id == "heart_crystal" || id == "watcher_blade" || id == "rift_staff";
  }
  void load(const json& j) override { Entity::load(j); type = "item"; readStack(); pickupDelay = data.value("pickupDelay", 0.6f); }
  // the stack lives in data.stack (older/other makers: data.item)
  void readStack() {
    stack = ItemStack::fromJson(data.contains("stack") && data["stack"].is_object() ? data["stack"] : data.value("item", json()));
    if (!stack.empty()) sync();
  }
  json save() const override { json j = Entity::save(); if (!stack.empty()) j["data"]["stack"] = stack.toJson(); return j; }
  void unstick(const World& w) {
    auto freeAt = [&](float x, float y, float z) { return !collides(w, x - this->w, y, z - this->w, x + this->w, y + h, z + this->w); };
    for (int up = 1; up <= 12; up++) { float y = std::floor(pos.y) + up + 0.01f; if (freeAt(pos.x, y, pos.z)) { pos.y = y; vel.y = 0; return; } }
    for (auto [dx, dz] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) if (freeAt(pos.x + dx, pos.y, pos.z + dz)) { pos.x += dx; pos.z += dz; return; }
  }
  void takeRoot(Level& lv, World& w) {
    auto* d = reg().item(stack.id);
    if (!d || d->block.empty() || !rule(lv, "saplingsPlant")) return;
    BlockId bid = reg().blockId(d->block);
    if (!bid) return;
    const BlockDef& b = reg().block(bid);
    bool fungus = endsWith(b.key, "_fungus");
    if (!(bhas(bid, BF::Tree) || endsWith(b.key, "_propagule") || fungus)) return;
    int x = ifloor(pos.x), y = ifloor(pos.y + 0.1f), z = ifloor(pos.z);
    BlockId cur = w.getBlock(x, y, z);
    if (cur != AIR && !(reg().tReplaceable[cur] && !reg().tLiquid[cur])) return;
    BlockId below = w.getBlock(x, y - 1, z);
    const KnownBlocks& B = KB();
    bool ok;
    if (fungus) ok = below && (below == B.crimson_nylium || below == B.warped_nylium || below == B.soul_soil);
    else { auto& s = soilIds(); ok = std::find(s.begin(), s.end(), below) != s.end() && below != B.farmland; }
    if (!ok) return;
    for (auto [dx, dz] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) { BlockId n = w.getBlock(x + dx, y, z + dz); if (bhas(n, BF::Tree) || bhas(n, BF::IsLog)) return; }
    w.setBlock(x, y, z, bid, 0);
    if (--stack.n <= 0) removed = true;
    sync();
  }
  void tick(Level& lv, double dtd) override {
    float dt = (float)dtd;
    if (lv.isRemote()) return;   // a joined world: the server moves it and hands it out
    World& w = lv.world(realm);
    if (stack.empty()) readStack();
    if (stack.empty()) { removed = true; return; }
    if (!w.isLoaded(ifloor(pos.x), ifloor(pos.y), ifloor(pos.z))) return;
    if (pickupDelay > 0) pickupDelay -= dt;
    if (collides(w, pos.x - this->w, pos.y, pos.z - this->w, pos.x + this->w, pos.y + h, pos.z + this->w)) unstick(w);
    Contacts c = sampleContacts(w, *this);
    if (c.lava && !fireproof()) { removed = true; sfxAt(lv, "fizz", pos); return; }
    if (c.water) {
      // float up to the surface and bob there
      int by = ifloor(pos.y + 0.15f), bx = ifloor(pos.x), bz = ifloor(pos.z);
      float top = by + liquidHeight(w.getBlock(bx, by, bz), w.getMeta(bx, by, bz), w.getBlock(bx, by + 1, bz));
      bool under = pos.y + 0.12f < top;
      vel.y += (under ? 14.f : -6.f) * dt;
      vel.y *= std::max(0.f, 1 - dt * 3);
      vel.x *= std::max(0.f, 1 - dt * 1.5f); vel.z *= std::max(0.f, 1 - dt * 1.5f);
      // running water carries it along (a stream of water leads drops to a collecting point)
      const vec3 fl = flowAt(w, bx, ifloor(pos.y + 0.05f), bz);
      vel.x += fl.x * 4.f * dt; vel.z += fl.z * 4.f * dt;
      floating = true;
    } else { vel.y -= 18 * dt; floating = false; }
    inWater = c.water;
    if (data.value("floating", false) != floating) data["floating"] = floating;
    float k = onGround ? std::min(1.f, dt * 6) : std::min(1.f, dt * 0.5f);
    vel.x -= vel.x * k; vel.z -= vel.z * k;
    // any player nearby pulls the item in
    if (pickupDelay <= 0) {
      // (how far from the player's body, feet to head: on a slope a thing lying below your feet, or up beside your head,
      //  is as near as one at your waist on flat ground; it was measured to the waist, and on Smooth land's slopes
      //  things lying a little downhill stayed out of reach)
      auto nearest = [&](const Player& q) { return vec3(q.pos.x, std::clamp(pos.y, q.pos.y - 0.4f, q.pos.y + std::max(0.6f, q.h - 0.2f)), q.pos.z); };
      Player* best = nullptr; float bd = 2.4f;
      for (Player* q : playersIn(lv, realm)) {
        if (q->dead || !q->carrying.is_null()) continue;
        float d = glm::distance(nearest(*q), pos);
        if (d < bd) { bd = d; best = q; }
      }
      if (best) {
        vec3 dv = best->pos + vec3(0, 0.8f, 0) - pos; float d = std::max(glm::length(dv), 0.01f);
        float s = (2.4f - bd) * 10 * dt;
        vel += dv / d * s * 8.f;
        if (bd < 1.0f) {
          int left = giveItem(lv, *best, stack);
          if (left <= 0) { removed = true; return; }
          stack.n = left; pickupDelay = 1; sync();
        }
      }
    }
    { MoveParams mp{0.6f, 0, false, true}; mp.itemId = &stack.id; mp.itemD = stack.d; moveEntity(w, *this, dt, mp); }
    // a sapling left lying on soil takes root, so forests grow back by themselves
    if (onGround && !floating) {
      if (plantT < 0) plantT = 10 + (float)rnd() * 25;
      if (age > plantT) { plantT = age + 15 + (float)rnd() * 30; takeRoot(lv, w); if (removed) return; }
    }
    float voidY = realm == REALM_MAIN ? -30.f : dimBase(DIM_OVERWORLD) - 30.f;
    if ((age > 300 && !KEEP_DROPS.count(stack.id) && !data.value("kept", false)) || pos.y < voidY) removed = true;   // (kept: tossed down by a player)
  }
};

Entity* dropItem(Level& lv, int realm, ItemStack s, vec3 p, bool scatter, float speed, const vec3* vel, float delay) {
  if (s.empty() || !reg().item(s.id)) return nullptr;
  auto e = std::make_unique<ItemEntity>();
  e->realm = realm; e->pos = p; e->stack = s;
  e->vel = {(float)(rnd() - 0.5) * 3, 3.5f, (float)(rnd() - 0.5) * 3};
  if (!scatter) { e->vel.x *= 0.3f; e->vel.z *= 0.3f; e->vel.y = 2; }
  if (speed) { e->vel.x *= speed / 2; e->vel.z *= speed / 2; }
  if (vel) e->vel = *vel;
  if (delay) e->pickupDelay = delay;
  e->yaw = (float)rnd() * TAU;
  e->sync();
  return lv.spawn(std::move(e));
}

std::vector<ItemStack> blockDrops(Level& lv, World& w, int x, int y, int z, BlockId id, u8 meta, const ToolInfo* tool, bool washed) {
  std::vector<ItemStack> out;
  if (!rule(lv, "blockDrops")) return out;
  const BlockDef& b = reg().block(id);
  const KnownBlocks& B = KB();
  const Registry& R = reg();
  bool shears = tool && tool->type == "shears";
  // washed off by a flow: the ground cover (grass, ferns, dead bushes... what a block placed there simply replaces) goes with
  // the water and leaves nothing; a flower or a sapling still floats loose. New land's settling streams turned whole
  // meadows into a litter of seeds and straw, and the loose items slowed the game.
  if (washed && R.tReplaceable[id] && !R.tLiquid[id]) return out;
  auto mk = [&](const std::string& k, int n) { if (n > 0 && R.item(k)) out.push_back(ItemStack(k, n)); };
  auto r = rnd;
  auto is = [&](BlockId v) { return v && id == v; };
  if (b.has("crop")) {
    const json& c = b.props["crop"];
    bool ripe = (meta & 15) >= c.value("stages", 1) - 1;
    std::string seed = c.value("seed", std::string()), drop = c.value("drop", std::string());
    if (b.key == "wheat_crop") { mk("wheat_seeds", ripe ? 1 + (int)(r() * 3) : 1); if (ripe) mk("wheat", 1); }
    else if (b.key == "beetroot_crop") { mk("beetroot_seeds", ripe ? 1 + (int)(r() * 3) : 1); if (ripe) mk("beetroot", 1); }
    else if (!seed.empty()) { mk(seed, ripe ? 1 + (int)(r() * 2) : 1); if (ripe) mk(drop, 1 + (int)(r() * 3)); }
    else mk(drop, ripe ? 2 + (int)(r() * 3) : 1);
  } else if (bhas(id, BF::IsLeaves)) {
    if (shears) mk(b.key, 1);
    else {
      if (r() < 0.06) mk(b.str("sapling", "sapling"), 1);
      if ((is(B.leaves) || is(B.dark_oak_leaves)) && r() < 0.025) mk("apple", 1);
      if (r() < 0.02) mk("stick", 1);
    }
  } else if (is(B.tall_grass) || is(B.fern) || is(B.tall_grass_double) || is(B.large_fern)) {
    if (shears) mk(is(B.tall_grass_double) ? "tall_grass_double" : b.key, 1);
    else { if (r() < 0.12) mk("wheat_seeds", 1); if (r() < 0.18) mk("straw", 1); }
  } else if (is(B.vine) || is(B.seagrass) || is(B.cobweb)) {
    if (shears) mk(b.key, 1); else if (is(B.cobweb)) mk("string", 1);
  } else if (is(B.gravel)) {
    mk(r() < 0.1 ? "flint" : "gravel", 1);
  } else if (R.tShape[id] == ShapeKind::Slab && (meta & 7) == 6) {
    mk(b.key, 2);
  } else if (R.tShape[id] == ShapeKind::Candle) {
    mk(b.key, (meta & 3) + 1);
  } else if (b.has("leafy") || is(B.glow_lichen) || is(B.hanging_roots) || is(B.weeping_vines) || is(B.twisting_vines) || is(B.cave_vines) || is(B.nether_sprouts)) {
    if (shears || is(B.weeping_vines) || is(B.twisting_vines)) mk(b.key, 1);
  } else if (is(B.cave_vines_lit)) {
    mk("glow_berries", 1);
  } else if (is(B.dry_grass) || is(B.marram_grass) || is(B.jungle_grass)) {
    if (shears) mk(b.key, 1); else if (r() < 0.15) mk("straw", 1);
  } else if (is(B.gilded_blackstone)) {
    if (r() < 0.3) mk("gold_nugget", 2 + (int)(r() * 4)); else mk("gilded_blackstone", 1);
  } else if (is(B.bee_nest) || is(B.beehive)) {
    mk(b.key, 1); if ((meta & 0x0c) == 0x0c) mk("honeycomb", 1);
  } else if (bhas(id, BF::Door) || bhas(id, BF::Bed) || bhas(id, BF::Double)) {
    if (!(bhas(id, BF::Double) && b.drop.empty())) mk(b.key, 1);
  } else if (b.props.contains("extraDrops") && b.props["extraDrops"].is_array()) {
    for (auto& e : b.props["extraDrops"]) if (e.is_array() && e.size() >= 4 && r() < e[1].get<double>()) { int a = e[2], bb = e[3]; mk(e[0], a + (int)(r() * (bb - a + 1))); }
  } else if (!b.drop.empty() && (!b.props.contains("dropChance") || r() < b.num("dropChance", 1))) {
    int n = 1;
    if (b.props.contains("dropCount") && b.props["dropCount"].is_array()) { int a = b.props["dropCount"][0], c = b.props["dropCount"][1]; n = a + (int)(r() * (c - a + 1)); }
    mk(b.drop, n);
  }
  // obtain.js: wild carrots and potatoes in the grass, nether wart among the Depths' roots
  if (!washed) {
    if (!shears && (is(B.tall_grass) || is(B.fern) || is(B.tall_grass_double) || is(B.large_fern))) {
      if (r() < 0.025) mk("carrot", 1); else if (r() < 0.025) mk("potato", 1);
    }
    if ((is(B.crimson_roots) || is(B.warped_roots) || is(B.nether_sprouts) || is(B.soul_sand) || is(B.soul_soil)) && r() < 0.08) mk("nether_wart_item", 1);
  }
  for (auto& h : hooks().drops) h(lv, w, x, y, z, id, meta, tool, washed, out);
  return out;
}

ItemStack droppedStack(Entity& e) {
  if (auto* it = dynamic_cast<ItemEntity*>(&e)) { if (it->stack.empty()) it->readStack(); return it->stack; }
  return ItemStack::fromJson(e.data.value("stack", json()));
}
void setDroppedStack(Entity& e, const ItemStack& s) {
  if (s.empty() || s.n <= 0) { e.removed = true; return; }
  if (auto* it = dynamic_cast<ItemEntity*>(&e)) { it->stack = s; it->sync(); }
  else e.data["stack"] = s.toJson();
}
vec3 flowAt(const World& w, int x, int y, int z) {
  const Registry& R = reg();
  const BlockId id = w.getBlock(x, y, z);
  const int kind = R.tLiquid[id];
  if (!kind) return vec3(0);
  const u8 m = w.getMeta(x, y, z);
  if (m & 8) return vec3(0, -1, 0);   // falling
  // the level as a height: a source 0, each step out one lower; the flow runs down that slope (an open cell beside it,
  // where the water is about to go or drops away, counts as lower still)
  const int lvl = m & 7;
  vec3 f(0);
  for (int d = 0; d < 4; d++) {
    const int nx = x + DIRX[d], nz = z + DIRZ[d];
    const BlockId n = w.getBlock(nx, y, nz);
    float diff = 0;
    if (R.tLiquid[n] == kind) { const u8 nm = w.getMeta(nx, y, nz); diff = (nm & 8) ? 1.f : (float)((nm & 7) - lvl); }
    else if (!R.tSolid[n] && !R.tLiquid[n]) { const BlockId b = w.getBlock(nx, y - 1, nz); diff = (!R.tSolid[b] || R.tLiquid[b]) ? 2.f : (lvl > 0 && lvl < 7 ? 1.f : 0.f); }
    f.x += DIRX[d] * diff; f.z += DIRZ[d] * diff;
  }
  const float l = std::sqrt(f.x * f.x + f.z * f.z);
  return l > 1e-3f ? f / l : vec3(0);
}

void dropBlockItems(Level& lv, World& w, int x, int y, int z, BlockId id, bool washed, u8 meta, const ToolInfo* tool) {
  for (auto& s : blockDrops(lv, w, x, y, z, id, meta, tool, washed)) dropItem(lv, w.realm, s, vec3(x + 0.5f, y + 0.4f, z + 0.5f), true);
}

void spillEntity(Level& lv, World& w, const json& ent, int x, int y, int z) {
  if (!ent.is_object()) return;
  std::vector<ItemStack> st;
  if (ent.contains("items") && ent["items"].is_array()) for (auto& s : ent["items"]) { ItemStack is = ItemStack::fromJson(s); if (!is.empty()) st.push_back(is); }
  if (ent.contains("stack")) { ItemStack is = ItemStack::fromJson(ent["stack"]); if (!is.empty()) st.push_back(is); }
  if (ent.contains("item")) { ItemStack is = ItemStack::fromJson(ent["item"]); if (!is.empty()) st.push_back(is); }
  if (ent.contains("rack") && ent["rack"].is_array()) for (auto& s : ent["rack"]) { ItemStack is = ItemStack::fromJson(s); if (!is.empty()) st.push_back(is); }   // weapon racks
  if (ent.contains("out") && ent["out"].is_array()) for (auto& s : ent["out"]) { ItemStack is = ItemStack::fromJson(s); if (!is.empty()) st.push_back(is); }   // a sluice's finds
  if (ent.contains("grid") && ent["grid"].is_array()) for (auto& c : ent["grid"]) if (c.is_object() && c.contains("i")) { ItemStack is = ItemStack::fromJson(c["i"]); if (!is.empty()) st.push_back(is); }   // a furnace's cooking grid (sim/furnace_grid.h)
  if (ent.contains("disc") && ent["disc"].is_string()) st.push_back(ItemStack(ent["disc"], 1));
  if (ent.value("book", false)) st.push_back(ItemStack("book", 1));
  for (auto& s : st) dropItem(lv, w.realm, s, vec3(x + 0.5f, y + 0.5f, z + 0.5f), true);
}

// ---- a felled tree topples, then its logs and leaves land as drops -------------------------------
// One entity kind for it: sim/creature_entities.cpp's "falling_tree" (the renderer reads its data layout).
std::vector<FelledBlock> felledBlocks(const World& w, const std::vector<std::array<int, 4>>& logs, const std::vector<std::array<int, 4>>& leaves, size_t cap) {
  std::vector<FelledBlock> out;
  const Registry& R = reg();
  for (auto& l : logs) {
    const u8 m = w.getMeta(l[0], l[1], l[2]);
    const bool grown = (m & DYN_BRANCH) && R.block((BlockId)l[3]).has("dynTree");
    out.push_back({ivec3(l[0], l[1], l[2]), (BlockId)l[3], (u8)(grown ? dynRadius(m) : 0), m});
  }
  // (a big crown past the cap: spread over all of it, every so many, not just its first blocks found)
  const size_t room = cap > out.size() ? cap - out.size() : 0;
  const double step = leaves.size() > room && room ? (double)leaves.size() / room : 1.0;
  for (double f = 0; room && (size_t)f < leaves.size() && out.size() < cap; f += step) {
    const auto& l = leaves[(size_t)f];
    out.push_back({ivec3(l[0], l[1], l[2]), (BlockId)l[3], 0, w.getMeta(l[0], l[1], l[2])});
  }
  return out;
}
Entity* spawnFallingTree(Level& lv, int realm, const std::vector<std::array<int, 4>>& blocks, ivec3 pivot, float dirYaw, const std::vector<ItemStack>& drops) {
  std::vector<FelledBlock> fb; fb.reserve(blocks.size());
  for (auto& b : blocks) fb.push_back({ivec3(b[0], b[1], b[2]), (BlockId)b[3]});
  return spawnFallingTree(lv, realm, fb, pivot, dirYaw, drops);
}

// ---- the per-level gameplay system --------------------------------------------------------------
class GameplaySystem : public LevelSystem {
public:
  explicit GameplaySystem(Level& lv) : lvp(&lv) {
    rules(lv);
    if (lv.events) hitHandler = lv.events->on("netHit", [this](const json& a) {   // [player, entityId, amount, src]
      if (!a.is_array() || a.size() < 4 || lvp->isRemote()) return true;
      Entity* e = lvp->entity(a[1].get<u32>());
      if (!e || e->removed) return true;
      const json& s = a[3];
      DamageSource src; src.attacker = s.value("attacker", 0u); src.element = s.value("element", std::string());
      src.knock = s.value("knock", 5.0f); src.tool = s.value("tool", std::string()); src.weapon = s.value("weapon", std::string());
      // the guest's aim (their eyes and look): the blow lands on the part they struck, a leg cut off where they swung at it
      // (without it the host took it for a blow from nowhere and tore off any limb)
      auto v3of = [](const json& j, vec3& out) { if (!j.is_array() || j.size() < 3 || !j[0].is_number() || !j[1].is_number() || !j[2].is_number()) return false; out = vec3(j[0].get<float>(), j[1].get<float>(), j[2].get<float>()); return std::isfinite(out.x) && std::isfinite(out.y) && std::isfinite(out.z); };
      vec3 ro, rd;
      if (s.contains("ro") && s.contains("rd") && v3of(s["ro"], ro) && v3of(s["rd"], rd) && glm::length(rd) > 0.5f && glm::distance(ro, e->pos) < 16) {
        src.hasRay = true; src.rayO = ro; src.rayD = glm::normalize(rd);
      }
      damageEntity(*lvp, *e, a[2].get<float>(), src);
      return false;
    });
  }
  ~GameplaySystem() override { if (lvp->events && hitHandler) lvp->events->off(hitHandler); }
  Level* lvp; int hitHandler = 0;
  const char* name() const override { return "gameplay"; }
  double clock = 0, mergeT = 0, randT = 0;
  int randSlice = 0;   // the random ticks: the next share of the chunks this second (tick)
  std::unordered_map<std::string, std::shared_ptr<void>> slots;
  void tick(Level& lv, double dt) override {
    clock += dt;
    if (lv.isRemote()) return;   // a joined world: the server simulates it (fluids, growth, furnaces, drops...)
    for (auto& [r, w] : lv.allRealms()) attachWorldSystems(lv, *w);
    // merge dropped items lying together
    if ((mergeT += dt) > 1) {
      mergeT = 0;
      std::vector<ItemEntity*> items;
      for (auto& e : lv.entities()) if (!e->removed && !e->ghost && e->type == "item") if (auto* it = dynamic_cast<ItemEntity*>(e.get())) items.push_back(it);
      for (size_t i = 0; i < items.size(); i++) for (size_t j = i + 1; j < items.size(); j++) {
        ItemEntity* a = items[i]; ItemEntity* b = items[j];
        if (a->removed || b->removed || a->realm != b->realm || !canMergeStacks(a->stack, b->stack)) continue;
        vec3 d = glm::abs(a->pos - b->pos);
        if (d.x < 0.8f && d.y < 0.8f && d.z < 0.8f && a->stack.n + b->stack.n <= maxStackOf(a->stack.id)) { a->stack.n += b->stack.n; a->sync(); b->removed = true; }
      }
    }
    // random ticks near every player, once a second
    // (the players first: a random tick can add an entity, and the list it grows mustn't be the one being walked)
    // spread over the second: each tick does its share of the chunks (all of them once a second, as before; done at once
    // it held one frame in thirty for 10-20 ms)
    {
      randT += dt;
      const int slices = 30, upTo = std::min(slices, (int)(randT * slices));
      if (randSlice < upTo) {
        std::vector<Entity*> players;
        for (auto& e : lv.entities()) if (e && e->isPlayer() && !e->removed) players.push_back(e.get());
        for (; randSlice < upTo; randSlice++) for (Entity* e : players) randomTicks(lv, lv.world(e->realm), e->pos.x, e->pos.z, randSlice, slices);
      }
      if (randT > 1) { randT -= 1; randSlice = 0; }
    }
    catchUpTick(lv, dt);   // time passes where nobody is (sim/catchup.h)
    tickFurnaces(lv, dt);
    tickSleep(lv, dt);
    crowdPush(lv, (float)dt);
  }
};
void registerArrowEntity();
double gameClock(Level& lv) { if (auto* s = lv.system<GameplaySystem>()) return s->clock; return 0; }
std::shared_ptr<void>& levelSlotRaw(Level& lv, const std::string& key) {
  if (auto* s = lv.system<GameplaySystem>()) return s->slots[key];
  static std::unordered_map<std::string, std::shared_ptr<void>> orphan;   // (a level without the gameplay system)
  return orphan[key];
}

void registerGameplay() {
  registerLevelSystem([](Level& lv) { return std::make_shared<GameplaySystem>(lv); });
  registerEntityFactory("item", [](const std::string&) { return std::unique_ptr<Entity>(new ItemEntity()); });
  registerBlockFxEntities();
  registerBuildEntities();
  registerArrowEntity();
  registerCombat();
}

} // namespace dq
