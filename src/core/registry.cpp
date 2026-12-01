#include "core/registry.h"

namespace dq {

Registry& reg() { static Registry r; return r; }

static BlockDef blockFromJson(const json& d) {
  BlockDef b;
  b.props = d;
  b.key = d.value("key", "");
  b.name = d.value("name", b.key);
  if (d.contains("tex") && d["tex"].is_string()) b.tex = d["tex"];
  b.render = (Render)d.value("render", 1);
  b.solid = d.value("solid", true);
  b.opaque = d.value("opaque", b.render == Render::Cube);
  b.replaceable = d.value("replaceable", false);
  b.hardness = d.value("hardness", 1.0f);
  if (d.contains("tool") && d["tool"].is_string()) b.tool = d["tool"];
  b.tier = (u8)d.value("tier", 0);
  b.drop = d.contains("drop") && d["drop"].is_string() ? d["drop"].get<std::string>() : (d.contains("drop") && d["drop"].is_null() ? "" : b.key);
  b.light = (u8)d.value("light", 0);
  b.lightAtt = (u8)d.value("lightAtt", 0);
  if (d.contains("sound") && d["sound"].is_string()) b.sound = d["sound"];
  b.shapeKind = (u8)d.value("shapeKind", 0);
  return b;
}

static ItemDef itemFromJson(const json& d) {
  ItemDef it;
  it.props = d;
  it.key = d.value("key", "");
  it.name = d.value("name", it.key);
  it.icon = d.value("icon", it.key);
  if (d.contains("block") && d["block"].is_string()) it.block = d["block"];
  it.maxStack = d.value("maxStack", 64);
  if (d.contains("tool") && d["tool"].is_object()) {
    auto& t = d["tool"]; it.hasTool = true;
    it.tool.type = t.value("type", ""); it.tool.tier = t.value("tier", 0); it.tool.speed = t.value("speed", 1.0f);
    it.tool.damage = t.value("damage", 1.0f); it.tool.durability = t.value("durability", 0);
  }
  return it;
}

static Recipe recipeFromJson(const json& d) {
  Recipe r; r.props = d;
  r.out = d.value("out", ""); r.n = d.value("n", 1);
  if (d.contains("shape")) for (auto& row : d["shape"]) r.shape.push_back(row.get<std::string>());
  if (d.contains("key")) for (auto& [k, v] : d["key"].items()) if (!k.empty() && v.is_string()) r.key[k[0]] = v.get<std::string>();
  if (d.contains("items")) for (auto& v : d["items"]) if (v.is_string()) r.items.push_back(v.get<std::string>());
  r.h = (int)r.shape.size();
  for (auto& row : r.shape) r.w = std::max(r.w, (int)row.size());
  r.group = d.value("group", "");
  return r;
}

bool Registry::loadBase(const fs::path& dir) {
  auto tj = readJson(dir / "tiles.json");
  if (tj) for (auto& [k, v] : (*tj)["names"].items()) tileIndex[k] = v.get<int>();
  auto bj = readJson(dir / "blocks.json");
  auto ij = readJson(dir / "items.json");
  auto rj = readJson(dir / "recipes.json");
  if (!bj || !ij || !rj) { DQ_ERR("game data missing in %s", dir.string().c_str()); return false; }
  const json& bl = (*bj)["blocks"];
  const json& faces = (*bj)["faces"];
  for (size_t i = 0; i < bl.size(); i++) {
    if (bl[i].is_null()) continue;
    BlockDef b = blockFromJson(bl[i]);
    if (i < faces.size() && faces[i].is_array()) for (int f = 0; f < 6 && f < (int)faces[i].size(); f++) b.faces[f] = faces[i][f].get<u16>();
    registerBlock(std::move(b));
  }
  if ((*bj).contains("aliases")) for (auto& [k, v] : (*bj)["aliases"].items()) if (v.is_string()) blockAliases[k] = v;
  for (auto& [k, v] : ij->items()) registerItem(itemFromJson(v));
  for (auto& r : (*rj)["recipes"]) recipes.push_back(recipeFromJson(r));
  for (auto& [k, v] : (*rj)["smelting"].items()) if (v.is_string()) smelting[k] = v;
  for (auto& [k, v] : (*rj)["tags"].items()) for (auto& s : v) tags[k].push_back(s.get<std::string>());
  if (auto m = readJson(dir / "mobs.json")) mobs = *m;
  if (auto m = readJson(dir / "models.json")) models = *m;
  // imported models (tools/local/boss_import.py: git-ignored, the mods' art): their rigs, clips and attack tables
  clips = json::object(); kits = json::object();
  { std::error_code ec;
    for (const fs::path& ep : listDataFiles(dir / "local_models")) {   // (the archive's too: a release keeps them there)
      if (ep.extension() != ".json") continue;
      auto j = readJson(ep); if (!j || !j->is_object()) continue;
      if (j->contains("models")) for (auto& [k, v] : (*j)["models"].items()) {
        if (models.contains(k) && !ownModels.contains(k)) ownModels[k] = models[k];   // (ours, kept for the low-poly look)
        models[k] = v;
      }
      if (j->contains("clips")) for (auto& [k, v] : (*j)["clips"].items()) clips[k] = v;
      if (j->contains("kits")) for (auto& [k, v] : (*j)["kits"].items()) kits[k] = v;
      // whole creatures (the creature import): new kinds only; a kind we have keeps its own ways (and wears the model)
      if (j->contains("mobs") && mobs.is_object()) for (auto& [k, v] : (*j)["mobs"].items()) if (!mobs.contains(k)) mobs[k] = v;
      // and a few things of a kind we have (its imported voice): merged field by field
      if (j->contains("mobPatch") && mobs.is_object()) for (auto& [k, v] : (*j)["mobPatch"].items()) if (mobs.contains(k) && v.is_object()) mobs[k].update(v);
    } }
  // what the imported creatures can be (carried, tamed, ridden; in the water or in and out of it: sim/creature.h), kept
  // apart from the import file, which its tool writes afresh; merged field by field over whatever kind is there
  if (auto t = readJson(dir / "mob_traits.json"); t && t->is_object() && mobs.is_object())
    for (auto& [k, v] : t->items()) if (mobs.contains(k) && v.is_object()) mobs[k].update(v);
  // a creature the traits say is "removed" is not in the game at all (no spawning, no egg, no entry in the book)
  if (mobs.is_object()) for (auto it = mobs.begin(); it != mobs.end();) { if (it->is_object() && it->value("removed", false)) it = mobs.erase(it); else ++it; }
  ensureSpawnEggs();
  finalize();
  DQ_LOG("registry: %zu blocks, %zu items, %zu recipes, %zu tiles", blocks.size(), items.size(), recipes.size(), tileIndex.size());
  return true;
}

bool Registry::loadDataPack(const fs::path& dir, const std::string& modId) {
  // A data pack may hold any of: blocks.json ([{key,...}] with "tex" naming a tile or a png in textures/),
  // items.json ({key:{...}} or [...]), recipes.json ({recipes:[], smelting:{}, tags:{}}), mobs.json
  bool any = false;
  if (auto bj = readJson(dir / "blocks.json")) {
    const json& arr = bj->is_array() ? *bj : (*bj)["blocks"];
    for (auto& d : arr) { BlockDef b = blockFromJson(d); b.mod = modId;
      int t = tile(b.tex); if (t >= 0) b.faces.fill((u16)t);
      registerBlock(std::move(b)); any = true; }
  }
  if (auto ij = readJson(dir / "items.json")) {
    auto add = [&](const json& d) { ItemDef it = itemFromJson(d); it.mod = modId; registerItem(std::move(it)); any = true; };
    if (ij->is_array()) for (auto& d : *ij) add(d); else for (auto& [k, d] : ij->items()) add(d);
  }
  if (auto rj = readJson(dir / "recipes.json")) {
    if (rj->contains("recipes")) for (auto& r : (*rj)["recipes"]) recipes.push_back(recipeFromJson(r));
    if (rj->contains("smelting")) for (auto& [k, v] : (*rj)["smelting"].items()) smelting[k] = v;
    if (rj->contains("tags")) for (auto& [k, v] : (*rj)["tags"].items()) for (auto& s : v) tags[k].push_back(s);
    any = true;
  }
  if (auto mj = readJson(dir / "mobs.json")) { for (auto& [k, v] : mj->items()) mobs[k] = v; any = true; }
  return any;
}

BlockId Registry::registerBlock(BlockDef def) {
  auto it = blockIds.find(def.key);
  if (it != blockIds.end()) { def.id = it->second; blocks[def.id] = std::move(def); return it->second; }
  if (blocks.size() >= MAX_BLOCKS) { DQ_ERR("too many block kinds, %s ignored", def.key.c_str()); return AIR; }
  def.id = (BlockId)blocks.size();
  blockIds[def.key] = def.id;
  blocks.push_back(std::move(def));
  return blocks.back().id;
}
void Registry::ensureSpawnEggs() {
  // a spawn egg for every creature, so the compendium, the creative list and a monster cage can all call one up.
  // kinds that already have their own egg keep it. The story's figure and its climax stay out. Called again after
  // the seasonal creatures are added (they are not in mobs.json).
  if (!mobs.is_object()) return;
  int made = 0;
  for (auto& [k, m] : mobs.items()) {
    if (!m.is_object() || m.value("npc", false)) continue;
    if (k == "herobrine" || k == "wither_storm" || k == "end_crystal") continue;
    if (item(k + "_spawn_egg")) continue;
    std::string n = m.value("name", std::string());
    if (n.empty()) n = m.value("label", std::string());
    if (n.rfind("a ", 0) == 0) n = n.substr(2);
    else if (n.rfind("an ", 0) == 0) n = n.substr(3);
    else if (n.rfind("the ", 0) == 0) n = n.substr(4);
    if (n.empty()) { n = k; for (char& c : n) if (c == '_') c = ' '; }
    if (!n.empty()) n[0] = (char)std::toupper((unsigned char)n[0]);
    ItemDef egg;
    egg.key = k + "_spawn_egg";
    egg.name = n + " Spawn Egg";
    egg.maxStack = 64;
    egg.icon = tile(std::string("spawn_egg_") + k) >= 0 ? std::string("spawn_egg_") + k : "egg";
    egg.props = json{{"spawnEgg", k}};
    registerItem(std::move(egg));
    made++;
  }
  if (made) DQ_LOG("registry: %d creatures gained a spawn egg", made);
}

u16 Registry::registerItem(ItemDef def) {
  auto it = itemIds.find(def.key);
  if (it != itemIds.end()) { def.id = it->second; items[def.id] = std::move(def); return it->second; }
  def.id = (u16)items.size();
  itemIds[def.key] = def.id;
  items.push_back(std::move(def));
  return items.back().id;
}

void Registry::finalize() {
  // shaped blocks inherit textures from what they are made of
  for (auto& b : blocks) if (b.tex.empty() && b.has("base")) { BlockId p = blockId(b.str("base")); if (p) b.tex = blocks[p].tex; }
  static const char* tickKeys[] = {"berry_bush_empty", "sugar_cane", "cactus", "kelp", "bamboo", "twisting_vines", "weeping_vines", "cave_vines",
                                   "budding_amethyst", "redstone_ore_lit", "moving_block", "puddle", "snow_layer", "ice", "farmland"};
  for (auto& b : blocks) {
    u16 i = b.id;
    tOpaque[i] = b.opaque; tSolid[i] = b.solid; tRender[i] = (u8)b.render; tLight[i] = b.light; tAtt[i] = b.lightAtt;
    tAbsR[i] = tAbsG[i] = tAbsB[i] = 0;
    // stained glass absorbedLight per dye. light_blue and light_gray: same strength as the others.
    if (b.key.find("stained_glass") != std::string::npos) {
      const std::string dye = b.str("color");
      u32 hex = 0;
      if (dye == "white") hex = 0x0f0f0f;
      else if (dye == "orange") hex = 0x1183ee;
      else if (dye == "magenta") hex = 0x0d9f35;
      else if (dye == "light_blue") hex = 0xc54c25;
      else if (dye == "yellow") hex = 0x0d36f1;
      else if (dye == "lime") hex = 0xa03ed0;
      else if (dye == "pink") hex = 0x056830;
      else if (dye == "gray") hex = 0x656565;
      else if (dye == "light_gray") hex = 0x373737;
      else if (dye == "cyan") hex = 0xc62031;
      else if (dye == "purple") hex = 0x83d66a;
      else if (dye == "blue") hex = 0xdc923c;
      else if (dye == "brown") hex = 0x96bdd8;
      else if (dye == "green") hex = 0xd966d9;
      else if (dye == "red") hex = 0x2ad6d6;
      else if (dye == "black") hex = 0xe6e6e6;
      if (hex) { tAbsR[i] = (u8)(hex >> 16); tAbsG[i] = (u8)(hex >> 8); tAbsB[i] = (u8)hex; }
    }
    tReplaceable[i] = b.replaceable;
    std::string liq = b.str("liquid");
    tLiquid[i] = liq == "water" ? 1 : liq == "lava" ? 2 : liq == "acid" ? 3 : 0;   // 3: the Sulfur Pools' acid (swum like water, it burns)
    tPortal[i] = (u8)b.num("portal", 0);
    // a sleeping bag and an oak coffin are one bed: foot here, head in front (meta bit 4). Their own mesh stays.
    { const std::string sh = b.str("shape");
      if (sh == "sleeping_bag" || sh == "oak_coffin" || b.key == "sleeping_bag" || b.key == "oak_coffin") b.shapeKind = ShapeKind::Bed; }
    tShape[i] = b.shapeKind; tWlog[i] = b.has("wlog") || b.has("isLeaves"); tSink[i] = b.has("sink"); tTrans[i] = b.has("translucent") || b.key == "ice";   // ice is see-through too (its tile carries the alpha); the JS data only flags the glass family
    tLMeta[i] = b.has("lightMeta") || b.key == "sculk_sensor"; tLeaves[i] = b.has("isLeaves");   // (a sculk sensor brightens while it hears: metaLight)
    tTerrain[i] = b.has("terrain") && b.solid;
    tOrganic[i] = b.has("organic");
    tCampfire[i] = (u8)b.num("campfireKind");
    bool tick = b.has("tree") || b.has("crop") || b.has("fire") || b.has("oxidizes") || b.has("hive") || b.has("randomTick") || b.has("refill");
    for (auto* k : tickKeys) if (b.key == k) tick = true;
    tTick[i] = tick;
  }
  for (const char* k : {"grass", "sky_grass", "mycelium", "dirt_with_dry_grass"}) { BlockId id = blockId(k); if (id) tGrassy[id] = 1; }
  for (auto& [a, b] : std::vector<std::pair<const char*, const char*>>{{"copper_block", "exposed_copper"}, {"exposed_copper", "weathered_copper"},
       {"weathered_copper", "oxidized_copper"}, {"cut_copper", "exposed_cut_copper"}, {"exposed_cut_copper", "weathered_cut_copper"}, {"weathered_cut_copper", "oxidized_cut_copper"}}) {
    BlockId id = blockId(a); if (id) { blocks[id].props["oxidizes"] = b; tTick[id] = 1; }
  }
}

BlockId Registry::blockId(const std::string& key) const {
  auto it = blockIds.find(key);
  if (it != blockIds.end()) return it->second;
  auto al = blockAliases.find(key);
  if (al != blockAliases.end()) { auto it2 = blockIds.find(al->second); if (it2 != blockIds.end()) return it2->second; }
  return AIR;
}
const ItemDef* Registry::itemOfBlock(BlockId id) const {
  const auto& b = block(id);
  if (auto* it = item(b.key)) return it;
  return nullptr;
}
bool Registry::itemMatches(const std::string& itemKey, const std::string& pattern) const {
  if (pattern.empty()) return false;
  if (pattern[0] != '#') return itemKey == pattern;
  auto it = tags.find(pattern);
  if (it == tags.end()) return false;
  return std::find(it->second.begin(), it->second.end(), itemKey) != it->second.end();
}
u8 Registry::metaLight(BlockId id, u8 meta) const {
  if (!tLMeta[id]) return tLight[id];
  const auto& b = blocks[id]; int n = (meta & 3) + 1;
  std::string lm = b.str("lightMeta");
  if (lm == "candle") return (meta & 4) ? 3 * n : 0;
  if (lm == "pickle") return (meta & 0x80) ? 3 + 3 * n : 0;
  if (lm == "campfire") return (meta & 8) ? 0 : b.light;
  if (b.key == "sculk_sensor") return (meta & 15) ? 6 : b.light;   // (it heard something: its signal is up, sim/redstone.cpp vibration)
  if (lm == "cauldron") return (meta & 4) && (meta & 3) ? 13 : 0;   // a cauldron of lava (sim/cave_drips.h)   // camping.js: a fire that's out gives no light
  return b.light;
}

} // namespace dq
