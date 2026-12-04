// world/world.h — a realm's blocks: chunk storage, streaming (background generation/loading),
// block access in world coordinates (y 0..1023 across the stacked dimensions), block entities,
// change notification for meshing/lighting/mods, and saving.
#pragma once
#include "world/cube_sphere.h"
#include "world/chunk.h"
#include "gen/generator.h"
#include "common/threadpool.h"
#include <unordered_set>
#include <mutex>

namespace dq {

class RegionStore;
struct ShipHull;   // (sim/ship_collide.h)

struct StreamAnchor {
  vec3 pos;           // world position (y global)
  int radius;         // chunks
  bool nearDims = true;   // also prepare a neighbouring band when close to its edge (seamless crossing)
};

struct SectionKey {
  int dim, cx, sy, cz;
  bool operator==(const SectionKey& o) const { return dim == o.dim && cx == o.cx && sy == o.sy && cz == o.cz; }
};
struct SectionKeyHash { size_t operator()(const SectionKey& k) const { return ChunkKeyHash()({k.dim * 16 + k.sy, k.cx, k.cz}); } };

// Systems that tick with the world (fluids, random ticks, redstone...). Mods can add their own.
class WorldSystem {
public:
  virtual ~WorldSystem() = default;
  virtual const char* name() const = 0;
  virtual void tick(class World& w, double dt) {}
  virtual void onBlockChanged(class World& w, int x, int y, int z, BlockId oldId, BlockId newId) {}
  virtual void onChunkLoaded(class World& w, Chunk& c) {}
  virtual void onChunkUnloading(class World& w, Chunk& c) {}
  virtual void onBlockEntityChanged(class World& w, int x, int y, int z) {}   // setBlockEntity / blockEntityChanged
  virtual void onLandChanged(class World& w, int x, int y, int z) {}   // a Smooth world's cell distance changed alone (World::setDens)
  virtual void onPlaceChanged(class World& w, int x, int y, int z) {}  // where a thing sits in its cell changed (World::setPlaceRec)
  virtual void onAttachmentsChanged(class World& w, int x, int y, int z) {}   // a cell's attachments changed (added, removed, meta, entity)
};

namespace SetFlags { enum : u32 { None = 0, NoNotify = 1, NoRemesh = 2, NoModify = 4, Urgent = 8, NoLight = 16, FromNet = 32,
  KeepAttach = 64 }; }   // KeepAttach: the cell's attachments stay as they are (no promotion when the main block goes, none buried)   // FromNet: applied from the server/a client (net/)

class World {
public:
  int shipLevel = 0;        // the level's ship's repairs done (sim/ship.cpp), copied every tick: recipes opened by the ship (sim/crafting.h)
  int holdSlots = 0;        // the ship's hold's slots (sim/ship_hold.h), copied every tick: what its lockers' shelves can take
  bool immersive = false;   // sim/immersive.h: the level's rule, copied every tick (leaves don't hold you up, classic-only recipes are off)
  u64 editSerial = 0;       // one more each time a block changes (what's built on the blocks keeps its answer till then: sim/rooms.h)
  bool smooth = false;      // a Smooth land world (rules.smoothTerrain, chosen at creation): natural ground is a smooth surface (world/land.h)
  // a ship realm's hull as it's drawn (sim/ship_collide.h): its rooms' open space, what its invisible cells are cut back to
  // for walking; set by the level from the ship's assembly (both ends of a game: a guest's from the record it was sent)
  std::shared_ptr<ShipHull> shipHull;
  World(int realm, std::shared_ptr<WorldGen> gen, const fs::path& saveDir, ThreadPool* pool);
  ~World();
  const int realm;
  std::shared_ptr<WorldGen> gen;
  fs::path saveDir;

  // ---- chunk access ----
  Chunk* chunk(int dim, int cx, int cz) const;
  // a round planet's layout (world/cube_sphere.h; off: a flat world). Every block coordinate past a face's edge is read
  // and written on the face it's really on
  CubeSphere sphere{0, 0, 0};
  void sphereFix(int& x, int& z) const { if (sphere.chunks > 0 && !sphere.inFace(x, z)) { int t; sphere.remapXZ(x, z, x, z, t); } }
  Chunk* chunkAtBlock(int x, int y, int z) const { sphereFix(x, z); return inWorldY(y) ? chunk(dimOfY(y), x >> 4, z >> 4) : nullptr; }
  bool isLoaded(int x, int y, int z) const { return chunkAtBlock(x, y, z) != nullptr; }
  const std::unordered_map<ChunkKey, std::unique_ptr<Chunk>, ChunkKeyHash>& chunks() const { return map; }

  // ---- blocks in world coordinates (y global) ----
  BlockId getBlock(int x, int y, int z) const;
  u8 getMeta(int x, int y, int z) const;
  u8 getCarve(int x, int y, int z) const;   // chisel octant mask (parallel to meta; 0 = never carved)
  u8 getCoat(int x, int y, int z) const;    // snow caps on a carved block (not meta: fronts use the low bits)
  u8 getLight(int x, int y, int z) const;        // sky<<4 | block; unloaded -> full sky
  bool openToSky(int x, int y, int z) const;     // air from this cell up to the sky (a roofed room is not)
  bool setBlock(int x, int y, int z, BlockId id, u8 meta = 0, u32 flags = 0);
  bool setMeta(int x, int y, int z, u8 meta, u32 flags = 0);
  bool setCarve(int x, int y, int z, u8 carve, u32 flags = 0);
  bool setCoat(int x, int y, int z, u8 coat, u32 flags = 0);
  BlockId getBlockPhys(int x, int y, int z) const;   // unloaded chunks read as stone (no falling out of the world)
  json* blockEntity(int x, int y, int z, bool create = false);
  void setBlockEntity(int x, int y, int z, json e);   // null erases
  void blockEntityChanged(int x, int y, int z);       // call after editing a blockEntity() in place (chest contents...): saves + syncs it
  void markModified(int x, int y, int z);
  int surfaceY(int x, int z, int dim) const;          // global y of the highest non-air block in that band (-1 none)

  // ---- attachments: up to MAX_ATTACH small parts sharing a cell with its main block (world/attach.h) ----
  // getBlock stays the main block. When the main block goes (air, a liquid, something replaceable) the first attachment
  // takes its place; a full solid block set over them buries them (they're gone). KeepAttach skips both.
  // These do no gameplay checks (room, support): sim/attach_play.h does.
  const std::vector<Attachment>* attachments(int x, int y, int z) const;   // null = none
  // ---- Smooth land worlds (world/land.h): each cell's signed distance to the land (global y) ----
  // getDens reads LAND_OPEN where there's no land data or nothing is loaded. setDens remeshes every section whose land
  // surface reads that cell (its own and the ones beside it, diagonals too). In a Smooth world setBlock keeps the distance
  // right for the new block (landAfterSet) for every caller.
  i8 getDens(int x, int y, int z) const;
  void setDens(int x, int y, int z, i8 v, u32 flags = 0);
  void markLandDirty(int x, int y, int z, bool urgent = false);   // every section reading the cell (x..x±1 on each axis)
  // ---- where a thing sits in its cell (world/placement.h; any world). Cleared when the cell's block changes. setPlaceRec
  // cuts the offset back so the thing's boxes stay in its cell. ----
  const PlaceRec* placeRec(int x, int y, int z) const;
  void setPlaceRec(int x, int y, int z, PlaceRec r, u32 flags = 0);
  // ---- player-placed cells (Chunk::placed; saved with the chunk) ----
  bool placedAt(int x, int y, int z) const;
  void setPlacedAt(int x, int y, int z, bool on);
  bool hasAttachments(int x, int y, int z) const { return attachments(x, y, z) != nullptr; }
  bool addAttachment(int x, int y, int z, BlockId id, u8 meta, u32 flags = 0, json be = json());
  bool setAttachmentMeta(int x, int y, int z, int slot, u8 meta, u32 flags = 0);
  bool removeAttachment(int x, int y, int z, int slot, u32 flags = 0);
  void setAttachments(int x, int y, int z, std::vector<Attachment> parts, u32 flags = 0);   // the whole cell's (net, mods)
  json* attachmentEntity(int x, int y, int z, int slot);
  void attachmentEntityChanged(int x, int y, int z);   // after editing an attachmentEntity in place: saves + syncs it

  // ---- streaming ----
  void stream(const std::vector<StreamAnchor>& anchors, double budgetMs);
  void requestChunk(int dim, int cx, int cz, float priority);
  void unloadAll(bool save = true);
  // forget a chunk (unloaded unsaved, its stored copy dropped): it's made again from the seed when next needed (/regen)
  void regenerateChunk(int dim, int cx, int cz);
  int pendingGeneration() const { return (int)inFlight.size(); }
  bool hasNeighbours(const Chunk& c) const;

  // ---- change tracking (renderer / light engine drain these) ----
  std::vector<SectionKey> drainDirtySections();
  void markSectionDirty(int dim, int cx, int sy, int cz, bool urgent = false);
  void markBlockDirty(int x, int y, int z, bool urgent = false);   // + neighbours on section edges
  std::vector<ChunkKey> drainLoaded();     // chunks that arrived since the last call (for light/mesh/LOD)
  std::vector<ChunkKey> drainUnloaded();

  // ---- systems & listeners ----
  void addSystem(std::shared_ptr<WorldSystem> s) { systems.push_back(std::move(s)); }
  template <class T> T* system() { for (auto& s : systems) if (auto p = dynamic_cast<T*>(s.get())) return p; return nullptr; }
  std::vector<std::shared_ptr<WorldSystem>> systems;
  void tickSystems(double dt) { for (auto& s : systems) s->tick(*this, dt); }

  // ---- saving ----
  void saveDirty(bool all = false);        // writes modified chunks (background unless all)
  void flush();                            // wait for pending writes
  std::shared_ptr<RegionStore> regionStoreShared() const { return store; }   // saved chunks (distant terrain reads them on workers)

  u32 changeFlags = 0;     // SetFlags of the setBlock being reported to systems (net/ skips NoModify/FromNet changes)
  u8 changeOldMeta = 0;    // the meta before the setBlock being reported (render/swing_layer.cpp: doors opening)
  RegionStore* regionStore() const { return store.get(); }   // net/: a client keeps the server's chunk records here

  MainQueue mainQueue;   // results from workers (call pumpMain each frame)
  void pumpMain(double budgetMs);

private:
  std::unordered_map<ChunkKey, std::unique_ptr<Chunk>, ChunkKeyHash> map;
  std::unordered_set<ChunkKey, ChunkKeyHash> inFlight;
  std::unordered_set<ChunkKey, ChunkKeyHash> needPopulate;
  std::unordered_set<SectionKey, SectionKeyHash> dirtySecs;
  std::vector<SectionKey> urgentSecs;
  std::vector<ChunkKey> loadedQ, unloadedQ;
  ThreadPool* pool;
  struct Shared { std::shared_ptr<RegionStore> store; std::shared_ptr<WorldGen> gen; std::mutex mx; std::vector<std::unique_ptr<Chunk>> done; };
  std::shared_ptr<Shared> shared;   // background jobs hold this, never the World itself
  std::shared_ptr<RegionStore> store;
  mutable Chunk* lastChunk = nullptr;
  void insertChunk(std::unique_ptr<Chunk> c);
  void unloadChunk(const ChunkKey& k, bool save);
  void tryPopulate(Chunk& c);
  void attachChanged(int x, int y, int z, u32 flags);
};

} // namespace dq
