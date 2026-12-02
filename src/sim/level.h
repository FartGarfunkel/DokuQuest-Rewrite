// sim/level.h — one open world (save): its realms (the stacked main world + side realms),
// entities, players, time of day, weather, rules and saved global state. Runs the same way in
// single player (inside the game), on the launcher's dedicated server and headless.
#pragma once
#include "world/world.h"
#include "sim/entity.h"
#include "sim/events.h"
#include <map>

namespace dq {

constexpr double DAY_LEN = 1200;   // seconds per full day (game/game.js)
constexpr double TICK_DT = 1.0 / 30.0;

struct LevelInfo {
  std::string name = "New World";
  std::string folder;          // folder name under saves/
  i32 seed = 0;
  std::string seedText;
  std::string mode = "survival";       // survival | creative | adventure | spectator
  std::string difficulty = "normal";   // peaceful | easy | normal | hard
  std::string worldType = "default";
  int genVersion = 28;  // new worlds: the newest terrain (28: the built places made over: the Labyrinth a true maze, the Nether fortress a keep with wings and towers, deeper mineshafts, dungeons with stairs: gen/generator.h; round tree trunks and grown shrubs; 27: trees grown by their species, gen/tree_grow.h; 26: the Dappled Forest and leaf litter under the woods; 25: the Shrine of Renewal in each village square; 24: corner towers' doors, their rooms onto the walks, windmill lifts; 23: no little scraps of land floating in the air, overhangs kept; 22: each village its windmill when it can; 21: the land's whole top (none cut off flat), plain stone in the Overworld; 20: cave mouths open, no hollow crusted hills; 19: the deep world, docs/WORLD_DEPTH.md; 18: no stripes in bedrock, ice and rock; 17: blended levelling, shore fixes; 16: the land's plants and features; 15: the land biomes' world, tools/port/worldgen; 14: the imported land, docs/WORLDGEN_MERGE.md) (old saves keep theirs: fromJson defaults to 3)
  int layout = 0;              // the column's layout (world/dims.h): 1 the four bands of old, 2 the deep world (the
  int underDepth = 4;          //   Underworld under the Overworld, underDepth bands of it, and open sky over it);
                               //   0 = a new world's: Level::create picks (the deep world for the land's own world types)
  double time = 300;           // seconds into the day (0 = sunrise in the original's clock)
  i64 day = 0;
  i64 created = 0, lastPlayed = 0;
  vec3 spawn{0, -1, 0};        // y < 0 = not chosen yet
  json rules = json::object(); // game rules (rules.js): keepInventory, mobGriefing, ...
  json data = json::object();  // global state for systems: portal links, maps, quests, towns, weather...
  bool remote = false;         // not saved: this level is a client's replica of a server's world (net/NetClient).
                               // The server simulates it: spawning, fluids, random ticks, AI etc. must skip remote levels.
  json toJson() const;
  void fromJson(const json& j);
};

// Sounds, particles and messages raised by the simulation. The client plugs in audio/particles/HUD,
// the server forwards them to players. Names follow the original game's sfx calls (game/audio.js).
class LevelFx {
public:
  virtual ~LevelFx() = default;
  virtual void sound(const std::string& name, vec3 pos, float range = 28, float volume = 1, float pitch = 1) {}   // sfx.playAt
  virtual void soundUi(u32 playerId, const std::string& name) {}                                                  // sfx.play (that player only)
  virtual void material(const std::string& mat, const std::string& kind, vec3 pos) {}                            // sfx.materialAt
  virtual void voice(const std::string& creature, const std::string& kind, vec3 pos, float pitch = 1) {}
  virtual void particles(const std::string& kind, vec3 pos, int count = 8, const json& extra = nullptr) {}       // burst / smoke / block crumbs...
  virtual void message(u32 playerId, const std::string& text, const std::string& kind = "") {}                   // toast / chat line (0 = everyone)
  virtual void shake(u32 playerId, float strength) {}
};

class Player;

// The network role of an open level (net/): a ServerHost (dedicated server, "Open to LAN") or a NetClient
// (joined someone's world). Gameplay code calls these where a client must ask the server instead of acting.
class LevelNet {
public:
  virtual ~LevelNet() = default;
  virtual bool isClient() const = 0;
  virtual void update(class Level& lv, double dt) {}                                  // every frame (game) / tick (server)
  virtual void streamAnchors(int realm, std::vector<StreamAnchor>& out) {}            // host: keep remote players' chunks loaded
  virtual bool chat(Player& from, const std::string& text) { return false; }          // client: true = sent to the server
  virtual void hitEntity(Player& by, u32 entityId, float amount, const json& src) {}   // client: hurt a server entity (ghost)
  virtual void action(Player& by, const std::string& name, const json& args) {}       // client: anything else the server must do
  virtual void portal(Player& who, int realm, vec3 to) {}                              // a player used a portal (others may follow)
  virtual std::vector<std::string> playerNames() const { return {}; }
};

class Level {
public:
  Level(LevelInfo info, const fs::path& folder, ThreadPool* pool, EventBus* events);
  ~Level();
  static std::unique_ptr<Level> open(const fs::path& folder, ThreadPool* pool, EventBus* events);   // nullptr if not a world
  static std::unique_ptr<Level> create(const fs::path& savesDir, LevelInfo info, ThreadPool* pool, EventBus* events);

  LevelInfo info;
  fs::path folder;
  ThreadPool* pool;
  EventBus* events;
  LevelFx* fx = &nullFx;            // never null
  LevelFx nullFx;
  // the realm whose doings are running now (tick sets it round each realm's systems and each entity; FxRealmScope round
  // anything else that knows): a sound, puff or voice raised meanwhile happened there, and only that realm's players get it
  // (net/server_sync.cpp, client/client_fx.cpp). -1: not known (heard by anyone near, in any realm)
  int fxRealm = -1;
  const Entity* fxEntity = nullptr;   // (while an entity ticks: its realm as it is at that moment, so one going through a portal is heard arriving)
  int fxRealmNow() const { return fxEntity ? fxEntity->realm : fxRealm; }
  std::shared_ptr<WorldGen> gen;

  World& world(int realm = REALM_MAIN);
  World* worldIfOpen(int realm) const { auto it = realms.find(realm); return it == realms.end() ? nullptr : it->second.get(); }
  // a realm shut and let go (a visiting ship gone with its owner: sim/visitor_ships.h); wipe: its folder on disk removed too
  void closeRealm(int realm, bool wipe);
  const std::map<int, std::unique_ptr<World>>& allRealms() const { return realms; }

  // entities
  Entity* spawn(std::unique_ptr<Entity> e);
  Entity* entity(u32 id) const { auto it = entityIndex.find(id); return it == entityIndex.end() ? nullptr : it->second; }
  std::vector<std::unique_ptr<Entity>>& entities() { return ents; }
  template <class F> void forEntitiesNear(int realm, vec3 p, float r, F f) {
    for (auto& e : ents) if (!e->removed && e->realm == realm && glm::distance(e->pos, p) <= r) f(*e);
  }

  // per-player saved data (inventory, position...) keyed by player name
  json loadPlayer(const std::string& name) const;
  void savePlayer(const std::string& name, const json& j);

  // simulation
  void tick(double dt);                // fixed-step: call with TICK_DT
  double dayFraction() const { return std::fmod(info.time, DAY_LEN) / DAY_LEN; }
  bool isNight() const;
  std::vector<std::shared_ptr<class LevelSystem>> systems;   // weather, spawning, villages... (added by subsystems)
  template <class T> T* system() { for (auto& s : systems) if (auto p = dynamic_cast<T*>(s.get())) return p; return nullptr; }

  void save(bool all = true);
  void close();
  double autosaveTimer = 0;
  double autosaveEvery = 60;   // seconds; 0 is off. The client and the dedicated server set this from Settings.
  std::shared_ptr<LevelNet> net;    // set while this level is served or joined over the network (net/)
  bool isRemote() const { return info.remote; }
  bool frameGlide = false;          // the game moves replicas every frame (client/session.cpp), not on the sim's ticks

private:
  std::map<int, std::unique_ptr<World>> realms;
  std::vector<std::unique_ptr<Entity>> ents;
  std::unordered_map<u32, Entity*> entityIndex;
  u32 nextEntityId = 1;
};

// Level::fxRealm set for a while (put back as it was after)
struct FxRealmScope {
  Level& lv; int was; const Entity* wasE;
  FxRealmScope(Level& l, int realm) : lv(l), was(l.fxRealm), wasE(l.fxEntity) { l.fxRealm = realm; l.fxEntity = nullptr; }
  ~FxRealmScope() { lv.fxRealm = was; lv.fxEntity = wasE; }
  FxRealmScope(const FxRealmScope&) = delete; FxRealmScope& operator=(const FxRealmScope&) = delete;
};

class LevelSystem {
public:
  virtual ~LevelSystem() = default;
  virtual const char* name() const = 0;
  virtual void tick(Level& lv, double dt) {}
  virtual void save(Level& lv) {}
};

using LevelSystemFactory = std::function<std::shared_ptr<LevelSystem>(Level&)>;
void registerLevelSystem(LevelSystemFactory f);   // added to every level when it opens

// the world's ship design (gen/ship_designs.cpp), chosen the first time it's asked for and kept in the level's data
std::string shipDesignOf(Level& lv);
// the same from a save's record with no world open (the title's view of your ship: render/menu_scene.cpp): its level.json
// and its folder (a copy of the record: what it notes stays there)
std::string shipDesignOfInfo(LevelInfo& info, const fs::path& folder);
json shipCutsOfInfo(LevelInfo& info, const fs::path& folder);
// the far worlds this save keeps on their land from before the planet records (gen/space_bodies.h setFarLandVersions):
// its note ("farLand" in its data) when it has one, else (a save from before the note) every far world whose realm the
// save already holds, at version 1. A new world's note is empty: every far world it visits rolls from its record.
json farLandFor(const LevelInfo& info, const fs::path& folder);
// the world's ship's module cuts, {module key: cut id} (kept in its record by shipDesignOf)
json shipCutsOf(Level& lv);

} // namespace dq
