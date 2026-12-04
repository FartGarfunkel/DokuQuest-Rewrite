#include "gen/sphere_gen.h"
#include "sim/sphere_carry.h"
#include "sim/level.h"
#include "sim/space_places.h"
#include "gen/derelict_realm.h"
#include "sim/ship_hold.h"
#include "sim/ship_modules.h"
#include "gen/ship_realm.h"
#include "gen/space_bodies.h"
#include "gen/far_life.h"
#include "gen/galaxy.h"
#include "sim/celestial.h"
#include "sim/moving.h"
#include "sim/attack_moves.h"
#include "sim/player.h"
#include "common/noise.h"
#include "sim/rules.h"
#include "sim/crafting.h"
#include "sim/visitor_ships.h"
#include <map>

namespace dq {
void creatureGhostSwing(Entity& e, float dt);   // sim/creature.cpp (creature.h clashes here)

// the host's clock a little behind, for net replicas to be drawn at (net/client.cpp sets it; < 0: none)



// ---- entities ----
json Entity::save() const {
  return {{"type", type}, {"realm", realm}, {"pos", {pos.x, pos.y, pos.z}}, {"vel", {vel.x, vel.y, vel.z}}, {"yaw", yaw}, {"pitch", pitch},
          {"hp", hp}, {"maxHp", maxHp}, {"posture", posture}, {"mobLevel", mobLevel}, {"age", age}, {"persistent", persistent}, {"data", data}};
}
void Entity::load(const json& j) {
  type = j.value("type", type); realm = j.value("realm", 0);
  if (j.contains("pos")) pos = {j["pos"][0], j["pos"][1], j["pos"][2]};
  if (j.contains("vel")) vel = {j["vel"][0], j["vel"][1], j["vel"][2]};
  yaw = j.value("yaw", 0.0f); pitch = j.value("pitch", 0.0f); hp = j.value("hp", hp); maxHp = j.value("maxHp", maxHp);
  posture = j.value("posture", 0.0f); mobLevel = j.value("mobLevel", 1);
  age = j.value("age", 0.0f); persistent = j.value("persistent", false);
  if (j.contains("data")) data = j["data"];
  prevPos = pos;
}
static std::vector<std::pair<std::string, EntityFactory>>& entFactories() { static std::vector<std::pair<std::string, EntityFactory>> f; return f; }
void registerEntityFactory(const std::string& t, EntityFactory f) { entFactories().insert(entFactories().begin(), {t, std::move(f)}); }
std::unique_ptr<Entity> createEntity(const std::string& type) {
  for (auto& [k, f] : entFactories()) if (k == type) if (auto e = f(type)) return e;
  for (auto& [k, f] : entFactories()) if (!k.empty() && k.back() == '*' && startsWith(type, k.substr(0, k.size() - 1))) if (auto e = f(type)) return e;
  for (auto& [k, f] : entFactories()) if (k.empty()) if (auto e = f(type)) return e;
  auto e = std::make_unique<Entity>(); e->type = type; return e;
}

// ---- level info ----
// what a world keeps of its record: never a visiting traveller's ship (sim/visitor_ships.h: it leaves with its owner)
static json dataToKeep(const json& d) {
  if (!d.is_object() || !d.contains("visitors")) return d;
  json k = d; k.erase("visitors"); return k;
}
json LevelInfo::toJson() const {
  return {{"name", name}, {"seed", seed}, {"seedText", seedText}, {"mode", mode}, {"difficulty", difficulty}, {"worldType", worldType},
          {"genVersion", genVersion}, {"layout", layout}, {"underDepth", underDepth}, {"time", time}, {"day", day}, {"created", created}, {"lastPlayed", lastPlayed},
          {"spawn", {spawn.x, spawn.y, spawn.z}}, {"rules", rules}, {"data", dataToKeep(data)}, {"format", 1}, {"gameVersion", DQ_VERSION}};
}
void LevelInfo::fromJson(const json& j) {
  name = j.value("name", name); seed = j.value("seed", 0); seedText = j.value("seedText", ""); mode = j.value("mode", mode);
  difficulty = j.value("difficulty", difficulty); worldType = j.value("worldType", worldType); genVersion = j.value("genVersion", 3);
  layout = j.value("layout", 1); underDepth = j.value("underDepth", 4);   // (a world from before the deep world: layout 1)
  time = j.value("time", 300.0); day = j.value("day", (i64)0); created = j.value("created", (i64)0); lastPlayed = j.value("lastPlayed", (i64)0);
  if (j.contains("spawn")) spawn = {j["spawn"][0], j["spawn"][1], j["spawn"][2]};
  if (j.contains("rules")) rules = j["rules"];
  if (j.contains("data")) data = j["data"];
}

static std::vector<LevelSystemFactory>& lsFactories() { static std::vector<LevelSystemFactory> f; return f; }
void registerLevelSystem(LevelSystemFactory f) { lsFactories().push_back(std::move(f)); }

Level::Level(LevelInfo i, const fs::path& folder, ThreadPool* pool, EventBus* events)
  : info(std::move(i)), folder(folder), pool(pool), events(events) {
  if (!info.layout) info.layout = 1;
  setWorldLayout(info.layout, info.underDepth);   // (before anything asks where a dimension is)
  setGalaxySeed(info.seed);                        // (the stars past the home system follow from it: gen/space_systems.cpp)
  setFarLifeSeed(info.seed);                       // (and the far worlds' creatures: gen/far_life.h)
  info.data["farLand"] = farLandFor(info, folder);  // (far worlds set foot on before the planet records keep their land)
  setFarLandVersions(info.data["farLand"]);
  {   // the open galaxy's realms handed out so far (gen/galaxy.h); an older save's stars been to: the near worlds set foot
      // on, and where the ship is
    json& g = info.data["galaxy"];
    if (!g.is_object()) g = json::object();
    if (!g.contains("visited") && !info.remote) {
      galaxyMarkVisited(g, "home", info.day);
      for (auto& [k, v] : info.data["farLand"].items()) galaxyMarkVisited(g, galaxySystemKeyOf(k), info.day);
      if (info.data.contains("ship") && info.data["ship"].is_object())
        if (const std::string o = galaxySystemKeyOf(info.data["ship"].value("orbit", std::string("home"))); !o.empty()) galaxyMarkVisited(g, o, info.day);
    }
    setGalaxyRealms(g);
  }
  // far worlds an older save set foot on before far life (gen/far_life.h): each kept whole on the land it was made with then
  // (its record's ground, no new tiles, plants or creatures), so its saved chunks never meet new ground; a world made
  // fresh takes its far life. Noted once per save ("farLife")
  if (!info.data.contains("farLife") && !info.remote) {
    json& fl = info.data["farLand"];
    if (!fl.is_object()) fl = json::object();
    std::error_code ec;
    for (const auto& de : fs::directory_iterator(folder, ec)) {
      const std::string n = de.path().filename().string();
      if (n.rfind("realm", 0) != 0 || n.size() < 6 || !std::isdigit((unsigned char)n[5])) continue;
      const int r = std::atoi(n.c_str() + 5);
      std::string key;
      if (r >= REALM_FAR0 && r < REALM_FAR0 + FAR_SYSTEMS * FAR_PLANETS) key = "s" + std::to_string((r - REALM_FAR0) / FAR_PLANETS) + "p" + std::to_string((r - REALM_FAR0) % FAR_PLANETS);
      else if (r >= REALM_GALAXY0) {
        const std::string star = galaxyStarOfRealm(r);
        const int j = star.empty() ? -1 : r - galaxyRealmBase(star);
        if (j >= 0 && j < OPEN_PLANETS) key = star + "p" + std::to_string(j);
      }
      if (!key.empty() && !fl.contains(key)) fl[key] = 2;
    }
    setFarLandVersions(fl);
  }
  info.data["farLife"] = 1;
  WorldGenOptions o; o.seed = info.seed; o.genVersion = info.genVersion; o.worldType = info.worldType;
  if (const char* gv = std::getenv("DQ_FORCE_GENVER")) o.genVersion = std::atoi(gv);   // (tests: compare terrain versions)
  o.looseGround = info.rules.is_object() && info.rules.value("immersive", false);
  o.smooth = smoothWorld(*this);   // (the side realms below stay Classic: their own generators)
  gen = std::make_shared<WorldGen>(o);
  realms[REALM_MAIN] = std::make_unique<World>(REALM_MAIN, gen, folder, pool);
  if (info.worldType == "round" || info.worldType == "sphere_test") realms[REALM_MAIN]->sphere = roundPlanetLayout((u32)info.seed);   // (a round planet: world/cube_sphere.h)
  if (auto ej = readJson(folder / "entities.json")) for (auto& e : *ej) {
    auto ent = createEntity(e.value("type", "?")); ent->load(e); spawn(std::move(ent));
  }
  for (auto& f : lsFactories()) if (auto s = f(*this)) systems.push_back(s);
}
Level::~Level() { close(); }

json farLandFor(const LevelInfo& info, const fs::path& folder) {
  if (info.data.is_object() && info.data.contains("farLand") && info.data["farLand"].is_object()) return info.data["farLand"];
  json fl = json::object();
  std::error_code ec;
  for (int r = REALM_FAR0; r < REALM_FAR0 + FAR_SYSTEMS * FAR_PLANETS; r++)
    if (fs::exists(folder / ("realm" + std::to_string(r)), ec))
      fl["s" + std::to_string((r - REALM_FAR0) / FAR_PLANETS) + "p" + std::to_string((r - REALM_FAR0) % FAR_PLANETS)] = 1;
  return fl;
}

// the world's ship design, chosen once and kept in its data: the rule shipDesign, else by the seed; a ship already built
// before there were designs (its realm saved, no design noted) is the scout it was built as
std::string shipDesignOf(Level& lv) { return shipDesignOfInfo(lv.info, lv.folder); }
std::string shipDesignOfInfo(LevelInfo& info, const fs::path& folder) {
  json& rec = info.data["ship"];
  if (!rec.is_object()) rec = json::object();
  std::string d = rec.value("design", std::string());
  bool fresh = false;
  if (d.empty()) {
    std::error_code ec;
    if (fs::exists(folder / ("realm" + std::to_string(REALM_SHIP)), ec)) d = "scout";
    else { d = chooseShipDesign(info.rules.is_object() ? info.rules.value("shipDesign", std::string("random")) : std::string("random"), info.seed); fresh = true; }
    rec["design"] = d;
  }
  // its modules' cuts (sim/ship_modules.h), kept: a new ship's the seed's picks; a ship saved before cuts were part trees
  // keeps the cuts the old pick gave it (stored here once)
  if (!rec.contains("cuts") && d != "custom") rec["cuts"] = shipCutsFor(d, info.seed, !fresh);
  if (d == "custom") {   // (a ship the crew built: its layout from the record, set again only when it changes)
    static std::string seen;
    const std::string sig = rec.contains("custom") ? rec["custom"].dump() : std::string();
    if (sig != seen) { seen = sig; if (rec.contains("custom")) setCustomShipLayout(customLayoutFromJson(rec["custom"])); }
  }
  return d;
}

json shipCutsOf(Level& lv) { return shipCutsOfInfo(lv.info, lv.folder); }
json shipCutsOfInfo(LevelInfo& info, const fs::path& folder) {
  shipDesignOfInfo(info, folder);
  const json& rec = info.data["ship"];
  return rec.is_object() && rec.contains("cuts") && rec["cuts"].is_object() ? rec["cuts"] : json::object();
}

World& Level::world(int realm) {
  auto it = realms.find(realm);
  if (it != realms.end()) return *it->second;
  // side realms get their own generator set (their worldType is chosen by the realm's system)
  WorldGenOptions o; o.seed = (i32)((u32)info.seed + (u32)realm * 1013u); o.genVersion = info.genVersion;   // (wrapping, not overflowing: realm ids are 32 bits wide; the same seeds as before for every realm that fitted)
  if (realm >= REALM_GALAXY0) {   // an open star's (gen/galaxy.h): seeded by its address, not by the realm it was handed (the same land whatever order its stars are visited in)
    const std::string star = galaxyStarOfRealm(realm);
    u32 packed;
    if (!star.empty() && galaxyPackedOf(star, packed)) o.seed = (i32)((u32)info.seed + hash32((i32)packed, realm - galaxyRealmBase(star), 0x5EED, 1));
  }
  o.worldType = realm == REALM_POCKET ? "pocket" : realm == REALM_HIS ? "realm" : realm == REALM_DRIFT ? "drift" : realm == REALM_SHIP ? "ship" : info.worldType;
  if (realm == REALM_SHIP) o.extra = json{{"shipDesign", shipDesignOf(*this)}};   // (the ship's design: gen/ship_designs.cpp)
  if (isVisitorRealm(realm)) {   // a traveller's ship's rooms (sim/visitor_ships.h): its design, its changed chunks laid in by the host
    const std::string d = visitorDesignOfRealm(info.data, realm);
    o.worldType = "ship"; o.extra = json{{"shipDesign", d.empty() ? std::string("custom") : d}};
  }
  if (isStationRealm(realm)) o.worldType = "station";   // (the waystation, or a far star's station: gen/station_realm.cpp)
  if (const SpacePlace* dp = isDerelictRealm(realm) ? spacePlace(derelictKey(derelictSystemOfRealm(realm)), (i32)info.seed) : nullptr) {   // (a derelict freighter's rooms: gen/derelict_realm.h)
    o.worldType = "derelict"; o.extra = json{{"seed", std::to_string(dp->seed)}, {"layout", dp->layout}};
  }
  if (const BodyCard* body = bodyOfRealm(realm)) { o.worldType = "planet"; o.extra = json{{"body", body->key}}; o.smooth = smoothWorld(*this); }   // (another world: gen/planet_gen.cpp, smooth land if the world's is)
  if (o.worldType == "round") o.worldType = "default";   // (only the home world's realm is the round home world itself)
  auto g = std::make_shared<WorldGen>(o);
  auto w = std::make_unique<World>(realm, g, folder / ("realm" + std::to_string(realm)), pool);
  // a world of a round home world's system is round too (world/cube_sphere.h): its size from its own key, a moon smaller
  if (const BodyCard* body = bodyOfRealm(realm); body && info.worldType == "round") {
    const CubeSphere S = roundBodyLayout(*body);
    w->sphere = S;
    if (DimGenerator* dg = g->forDim(DIM_OVERWORLD)) { dg->sphere = S; dg->seamBlend = true; }
  }
  World& ref = *w;
  realms[realm] = std::move(w);
  return ref;
}

std::unique_ptr<Level> Level::open(const fs::path& folder, ThreadPool* pool, EventBus* events) {
  auto j = readJson(folder / "level.json");
  if (!j) return nullptr;
  LevelInfo info; info.fromJson(*j); info.folder = folder.filename().string();
  auto lv = std::make_unique<Level>(info, folder, pool, events);
  return lv;
}
std::unique_ptr<Level> Level::create(const fs::path& savesDir, LevelInfo info, ThreadPool* pool, EventBus* events) {
  std::string base;
  for (char c : info.name) base += (isalnum((unsigned char)c) || c == '-' || c == '_') ? c : '_';
  if (base.empty()) base = "World";
  std::string name = base; int n = 1;
  while (fs::exists(savesDir / name)) name = base + "_" + std::to_string(++n);
  fs::create_directories(savesDir / name);
  if (info.seedText.empty()) info.seed = (i32)(u32)(unixMillis() * 2654435761u);
  else info.seed = seedFromString(info.seedText);
  info.created = info.lastPlayed = unixMillis();
  info.folder = name;
  if (!info.layout) {   // the deep world (docs/WORLD_DEPTH.md) for the land's own kinds; the made-up ones keep the old column
    const std::string& t = info.worldType;
    info.layout = info.genVersion >= 19 && (t.empty() || t == "default" || t == "round" || t == "large_biomes" || t == "amplified") ? 3 : 1;   // (3: no Skylands)
  }
  writeJson(savesDir / name / "level.json", info.toJson());
  return std::make_unique<Level>(info, savesDir / name, pool, events);
}

Entity* Level::spawn(std::unique_ptr<Entity> e) {
  if (!e->id) e->id = nextEntityId++;
  else nextEntityId = std::max(nextEntityId, e->id + 1);
  e->prevPos = e->pos;
  Entity* raw = e.get();
  entityIndex[raw->id] = raw;
  ents.push_back(std::move(e));
  if (events) events->emit("entitySpawn", json::array({raw->id, raw->type}));
  return raw;
}

json Level::loadPlayer(const std::string& name) const {
  auto j = readJson(folder / "players" / (name + ".json"));
  return j ? *j : json();
}
void Level::savePlayer(const std::string& name, const json& j) { writeJson(folder / "players" / (name + ".json"), j); }

bool Level::isNight() const {
  // the sun under the horizon (sim/celestial.h: its real height, the nights longer in winter); the old: from dusk at half
  // the day till just before dawn
  if (realSkyOn(*this)) return homeSunHeight(*this) < -0.06f;
  double f = dayFraction(); return f > 0.5 && f < 0.95;
}

void Level::tick(double dt) {
  advanceDayTime(*this, dt);   // sim/rules: day and night lengths from the world's rules
  // DQ_PROFILE_SIM=1: the slowest systems and the entities, in the log every 600 ticks
  // (DQ_BENCH too: then any one system or entity over 3 ms in a tick is named in the log, for the benchmark's spikes)
  static const bool prof = std::getenv("DQ_PROFILE_SIM") != nullptr || std::getenv("DQ_BENCH") != nullptr;
  auto hitch = [](const std::string& k, double s) { if (s > 0.003) DQ_LOG("sim hitch: %s %.1f ms", k.c_str(), s * 1000); };
  static std::map<std::string, double> pms; static int pticks = 0;
  { const bool im = rule(*this, "immersive"); for (auto& [r, w] : realms) w->immersive = im; recipeGate().immersive = im; }
  { const int sl = info.data.is_object() && info.data.contains("ship") && info.data["ship"].is_object() ? info.data["ship"].value("level", 0) : 0;
    for (auto& [r, w] : realms) w->shipLevel = sl;
    const int hs = info.rules.is_object() && info.rules.value("shipStart", false) ? shipHoldSlots(*this) : 0;   // (sim/ship_hold.h)
    for (auto& [r, w] : realms) w->holdSlots = hs;
    recipeGate().shipLevel = sl; recipeGate().fabricator = false;
    u32 tp = 0;   // (the drive patterns the trail's guardians have taught: sim/trail.h)
    if (info.data.is_object() && info.data.contains("trail") && info.data["trail"].is_object() && info.data["trail"].contains("plans") && info.data["trail"]["plans"].is_array())
      for (const json& p : info.data["trail"]["plans"]) if (p.is_string()) tp |= trailPlanBit(p.get<std::string>());
    recipeGate().trailPlans = tp; }   // (the gate: sim/crafting.h, for every recipe and smelt this tick)
  if (prof) {
    for (auto& [r, w] : realms) for (auto& s : w->systems) { FxRealmScope in(*this, r); double t = nowSeconds(); s->tick(*w, dt); t = nowSeconds() - t; pms[std::string("world.") + s->name()] += t; hitch(std::string("world.") + s->name(), t); }
    for (auto& s : systems) { double t = nowSeconds(); s->tick(*this, dt); t = nowSeconds() - t; pms[s->name()] += t; hitch(s->name(), t); }
  } else {
    for (auto& [r, w] : realms) { FxRealmScope in(*this, r); w->tickSystems(dt); }   // (what a realm's own systems raise is heard there)
    for (auto& s : systems) s->tick(*this, dt);
  }
  const double tEnt = prof ? nowSeconds() : 0;
  for (size_t i = 0; i < ents.size(); i++) {   // entities may spawn others while ticking
    Entity* e = ents[i].get();
    if (e->removed) continue;
    e->prevPos = e->pos; e->prevYaw = e->yaw;
    e->age += (float)dt;
    if (e->ghost) {   // net replica: simulated elsewhere
      if (info.remote && !frameGlide) e->glide(dt);   // (a game drawing it glides it every frame instead: client/session.cpp)
      // a swing in progress plays on between the snapshots (its owner's game runs it; net/ sends move, time and facing)
      if (e->isPlayer()) {
        if (auto* pl = static_cast<Player*>(e); pl->atkMove) {
          pl->atkT += (float)dt;
          if (pl->atkMove >= MV_COUNT || pl->atkT >= attackMove(pl->atkMove).len) { pl->atkMove = MV_NONE; pl->atkT = 0; }
        }
      } else creatureGhostSwing(*e, (float)dt);
      continue;
    }
    fxEntity = e;   // (its sounds and puffs are its realm's: fxRealmNow)
    if (prof) { const double t = nowSeconds(); e->tick(*this, dt); hitch("entity " + e->type, nowSeconds() - t); }
    else e->tick(*this, dt);
    if (!e->removed) if (World* ew = worldIfOpen(e->realm)) sphereCarry(*ew, *e);   // (a round planet: past a face's edge, onto the next)
    fxEntity = nullptr;
  }
  ents.erase(std::remove_if(ents.begin(), ents.end(), [&](const std::unique_ptr<Entity>& e) {
    if (e->removed) { entityIndex.erase(e->id); return true; } return false; }), ents.end());
  if (prof) {
    pms["entities (" + std::to_string(ents.size() / 50 * 50) + "+)"] += nowSeconds() - tEnt;
    if (++pticks == 600 && std::getenv("DQ_PROFILE_SIM")) {
      std::vector<std::pair<double, std::string>> v; for (auto& [k, t] : pms) v.push_back({t / 600 * 1000, k});
      std::sort(v.rbegin(), v.rend()); std::string o;
      for (size_t i = 0; i < v.size() && i < 12; i++) { char b[96]; snprintf(b, sizeof b, "%s %.2f | ", v[i].second.c_str(), v[i].first); o += b; }
      DQ_LOG("sim profile (ms/tick): %s", o.c_str()); pms.clear(); pticks = 0;
    }
  }
  if (events) events->emit("tick", json::array({dt}));
  if (autosaveEvery <= 0) autosaveTimer = 0;
  else {
    autosaveTimer += dt;
    // (a save sets every moving piece down at once: while one moves, the autosave waits for it, 15 s at most)
    if (autosaveTimer >= autosaveEvery && (movingBodiesList(*this).empty() || autosaveTimer >= autosaveEvery + 15)) {
      autosaveTimer = 0;
      const double t = prof ? nowSeconds() : 0;
      save(false);
      if (prof) hitch("autosave", nowSeconds() - t);
    }
  }
}

void Level::save(bool all) {
  info.lastPlayed = unixMillis();
  for (auto& s : systems) s->save(*this);
  writeJson(folder / "level.json", info.toJson());
  json ej = json::array();
  for (auto& e : ents) if (!e->removed && !e->isPlayer() && (e->persistent || e->type != "item") && !isVisitorRealm(e->realm)) ej.push_back(e->save());   // (a visiting ship's things leave with it)
  writeJson(folder / "entities.json", ej, false);
  for (auto& [r, w] : realms) if (!isVisitorRealm(r)) w->saveDirty(all);   // (a visiting ship is never this world's to keep)
}

void Level::closeRealm(int realm, bool wipe) {
  auto it = realms.find(realm);
  fs::path dir = folder / ("realm" + std::to_string(realm));
  if (it != realms.end()) {
    it->second->systems.clear();
    it->second->unloadAll(false);
    realms.erase(it);
  }
  for (auto& e : ents) if (!e->removed && !e->isPlayer() && e->realm == realm) e->removed = true;
  if (wipe) { std::error_code ec; fs::remove_all(dir, ec); }
}

void Level::close() {
  if (realms.empty()) return;
  save(true);
  for (auto& [r, w] : realms) w->unloadAll(true);
  realms.clear();
}

} // namespace dq
