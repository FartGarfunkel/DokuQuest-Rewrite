#include "gen/structures.h"
#include "world/rug.h"
#include "world/land.h"
#include <algorithm>
#include <atomic>
#include <cmath>

namespace dq {

static std::vector<StructureType>& typeList() { static std::vector<StructureType> v; return v; }
int registerStructure(StructureType t) { typeList().push_back(std::move(t)); return (int)typeList().size() - 1; }
const std::vector<StructureType>& structureTypes() { return typeList(); }

// ---- ChunkWriter ----
int ChunkWriter::put(int x, int y, int z, BlockId id, u8 meta) {
  y += yShift;
  if (!in(x, z) || y < minY || y >= DIM_H) return -1;
  int i = colIdx(x - bx, y, z - bz);
  buf.blocks[i] = id; buf.meta[i] = meta; buf.coat[i] = 0;
  // (a Smooth world: what a structure builds is a cube to the land; a writer on a plan with no structure behind it — the
  // End's own lands, its moss and crystals — paints natural ground, which stays land)
  // (but the soil it lays down as ground — levelled grass, paths, farm plots — is land: it follows the land round it)
  // (2: an open cell it made, air or water where the land's shape says rock: a passage, a stairwell, a room it dug; its hollow
  //  opens to the cell's faces, gen/land_density.cpp, as a cell a player digs out does)
  buf.fixed[i] = !buf.landOn || S.type < 0 ? 0 : reg().tSolid[id] ? (landSoil(id) ? 0 : 1) : (landSeated(id) ? 0 : 2);
  ch.blockEntities.erase(i);
  return i;
}
void ChunkWriter::rug(int x, int y, int z, BlockId carpet) {
  y += yShift;
  if (!in(x, z) || y < minY || y >= DIM_H) return;
  const int i = colIdx(x - bx, y, z - bz);
  if (rugFloor(buf.blocks[i], 0)) buf.coat[i] = rugCodeOf(carpet);
}
BlockId ChunkWriter::get(int x, int y, int z) const {
  y += yShift;
  return in(x, z) && y >= 0 && y < DIM_H ? buf.blocks[colIdx(x - bx, y, z - bz)] : (BlockId)0xFFFF;
}
void ChunkWriter::fill(int x0, int y0, int z0, int x1, int y1, int z1, BlockId id, u8 meta) {
  int ax = std::max(x0, bx), ex = std::min(x1, bx + 15), az = std::max(z0, bz), ez = std::min(z1, bz + 15);
  for (int y = y0; y <= y1; y++) for (int z = az; z <= ez; z++) for (int x = ax; x <= ex; x++) put(x, y, z, id, meta);
}
void ChunkWriter::fill(int x0, int y0, int z0, int x1, int y1, int z1, const std::function<BlockId(int, int, int)>& f, u8 meta) {
  int ax = std::max(x0, bx), ex = std::min(x1, bx + 15), az = std::max(z0, bz), ez = std::min(z1, bz + 15);
  for (int y = y0; y <= y1; y++) for (int z = az; z <= ez; z++) for (int x = ax; x <= ex; x++) put(x, y, z, f(x, y, z), meta);
}
void ChunkWriter::blockEntity(int x, int y, int z, json be) {
  y += yShift;
  if (!in(x, z) || y < 0 || y >= DIM_H) return;
  ch.blockEntities[colIdx(x - bx, y, z - bz)] = std::move(be);
}

// ---- StructureIndex ----
static std::atomic<bool> gStructuresOn{true};
static std::atomic<u64> gIndexSerial{1};
void setStructuresEnabled(bool on) { gStructuresOn = on; }
int structureTypeIndex(const std::string& key) {
  const auto& all = structureTypes();
  for (int k = 0; k < (int)all.size(); k++) if (all[k].key == key) return k;
  return -1;
}

StructureIndex::StructureIndex(const TerrainQuery& t, int realm) : t(t), realm(realm), serial(gIndexSerial++) {
  if (!gStructuresOn) return;
  const auto& all = structureTypes();
  for (int k = 0; k < (int)all.size(); k++) {
    const StructureType& T = all[k];
    if (!(T.dims & (1u << t.dim())) || !(T.realms & (1u << realm)) || !T.build) continue;
    if (!T.plan && !T.place && !T.global) continue;
    types.push_back(k);
    if (T.flatten) anyFlatten = true;
  }
}

const std::vector<StructurePlan>& StructureIndex::globals(int k) const {
  {
    std::lock_guard<std::mutex> lk(mx);
    auto it = globalCache.find(k);
    if (it != globalCache.end()) return *it->second;
  }
  auto list = std::make_unique<std::vector<StructurePlan>>();
  structureTypes()[k].global(t, *list);
  for (auto& p : *list) { p.type = k; if (p.name.empty()) p.name = structureTypes()[k].name; }
  std::lock_guard<std::mutex> lk(mx);
  auto [it, fresh] = globalCache.emplace(k, std::move(list));
  return *it->second;
}

// a region's plan as its placer makes it, not yet kept clear of the others (cached)
const StructurePlan* StructureIndex::raw(int k, int rx, int rz) const {
  const StructureType& T = structureTypes()[k];
  if (T.global) return nullptr;
  u64 key = ((u64)(u32)k << 56) ^ ((u64)(u32)(rx & 0x0FFFFFFF) << 28) ^ (u64)(u32)(rz & 0x0FFFFFFF);
  {
    std::lock_guard<std::mutex> lk(mx);
    auto it = rawCache.find(key);
    if (it != rawCache.end()) return it->second.get();
  }
  // worked out without the lock: plan() may ask about other structures (earlier types) itself
  std::unique_ptr<StructurePlan> S;
  auto p = std::make_unique<StructurePlan>();
  if (T.place) {
    if (T.place(*this, t, rx, rz, *p)) { p->type = k; if (p->name.empty()) p->name = T.name; S = std::move(p); }
  } else {
    const i32 seed = t.seed();
    const int ji = T.jsIndex >= 0 ? T.jsIndex : k, jd = jsFromDim(t.dim());
    Mulberry32 rnd(lairSeed(seed, rx, rz, 9100 + ji * 37 + jd));
    if (rnd() < T.chance) {
      int m = T.margin;
      int x = rx * T.region + m + jsFloor(rnd() * (T.region - 2 * m)), z = rz * T.region + m + jsFloor(rnd() * (T.region - 2 * m));
      if (T.plan(t, x, z, rnd, *p)) {
        p->type = k;
        p->id = "s" + std::to_string(ji) + "_" + std::to_string(jd) + "_" + std::to_string(rx) + "_" + std::to_string(rz);
        p->seed = lairSeed(seed, rx, rz, 9200 + ji);
        if (p->name.empty()) p->name = T.name;
        S = std::move(p);
      }
    }
  }
  std::lock_guard<std::mutex> lk(mx);
  auto [it, fresh] = rawCache.emplace(key, std::move(S));
  return it->second.get();
}

const StructurePlan* StructureIndex::at(int k, int rx, int rz) const {
  const StructureType& T = structureTypes()[k];
  if (T.global) return nullptr;
  u64 key = ((u64)(u32)k << 56) ^ ((u64)(u32)(rx & 0x0FFFFFFF) << 28) ^ (u64)(u32)(rz & 0x0FFFFFFF);
  {
    std::lock_guard<std::mutex> lk(mx);
    auto it = cache.find(key);
    if (it != cache.end()) return it->second.get();
  }
  const StructurePlan* p = raw(k, rx, rz);
  bool clear = p != nullptr;
  if (p && !T.route) {
    // keep clear of everything registered before it (structures.js structAt, in the original's float maths).
    // T.place kinds (village, dungeon, lair) go through the same rule; place() already ran inside raw().
    const double cx = (p->x0 + p->x1) / 2.0, cz = (p->z0 + p->z1) / 2.0, rad = std::max(p->x1 - p->x0, p->z1 - p->z0) / 2.0;
    auto regionReach = [](double apart, int region) {
      return std::max(1, (int)std::ceil(apart / (double)std::max(1, region)));
    };
    for (int j : types) {
      if (j >= k || !clear) break;
      const StructureType& J = structureTypes()[j];
      const double pad = rad + J.clearance;
      // the centre-to-centre gap is between places that both keep one: a road (0) runs to the villages it joins and a
      // deep mineshaft (0) lies under them, so only the overlap rule above holds for those
      const double apart = T.separation > 0 && J.separation > 0 ? std::max(T.separation, J.separation) : 0;
      auto hit = [&](const StructurePlan* o) {
        if (!o) return false;
        if (cx >= o->x0 - pad && cx <= o->x1 + pad && cz >= o->z0 - pad && cz <= o->z1 + pad) return true;
        if (apart <= 0) return false;
        const double ox = (o->x0 + o->x1) / 2.0, oz = (o->z0 + o->z1) / 2.0;
        return (cx - ox) * (cx - ox) + (cz - oz) * (cz - oz) < apart * apart;
      };
      if (J.global) { for (const auto& o : globals(j)) if (hit(&o)) { clear = false; break; } continue; }
      const int qx = jsFloor(cx / J.region), qz = jsFloor(cz / J.region);
      const int reach = regionReach(apart, J.region);
      for (int dz = -reach; dz <= reach && clear; dz++) for (int dx = -reach; dx <= reach; dx++) if (hit(at(j, qx + dx, qz + dz))) { clear = false; break; }
    }
    // and of a neighbour of its own kind that comes first (row by row): a plan wider than its region (the big places)
    // was built over by the one next door. raw() so a later region does not recurse into at() of the same kind.
    if (clear) {
      const int reach = T.separation > 0 ? std::max(2, regionReach(T.separation, T.region)) : 2;
      for (int dz = -reach; dz <= reach && clear; dz++) for (int dx = -reach; dx <= reach; dx++) {
        if (dz > 0 || (dz == 0 && dx >= 0)) continue;
        const StructurePlan* o = raw(k, rx + dx, rz + dz);
        if (!o) continue;
        if (p->x0 - T.clearance <= o->x1 && p->x1 + T.clearance >= o->x0 && p->z0 - T.clearance <= o->z1 && p->z1 + T.clearance >= o->z0) { clear = false; break; }
        if (T.separation > 0) {
          const double ox = (o->x0 + o->x1) / 2.0, oz = (o->z0 + o->z1) / 2.0;
          if ((cx - ox) * (cx - ox) + (cz - oz) * (cz - oz) < (double)T.separation * (double)T.separation) { clear = false; break; }
        }
      }
    }
  }
  std::unique_ptr<StructurePlan> S;
  if (clear) S = std::make_unique<StructurePlan>(*p);
  std::lock_guard<std::mutex> lk(mx);
  auto [it, fresh] = cache.emplace(key, std::move(S));
  return it->second.get();
}

void StructureIndex::near(int x, int z, int pad, std::vector<const StructurePlan*>& out, int only) const {
  for (int k : types) {
    if (only >= 0 && k != only) continue;
    const StructureType& T = structureTypes()[k];
    if (only == NEAR_PLACES && (T.flags & SF_HIDDEN)) continue;
    if (T.global) {
      for (const auto& S : globals(k)) if (x >= S.x0 - pad && x <= S.x1 + pad && z >= S.z0 - pad && z <= S.z1 + pad) out.push_back(&S);
      continue;
    }
    int rx = floordiv(x, T.region), rz = floordiv(z, T.region);
    const int R = T.region < 160 ? 2 : 1;   // (a small region's plans can reach two regions out: the big places)
    for (int dz = -R; dz <= R; dz++) for (int dx = -R; dx <= R; dx++) {
      const StructurePlan* S = at(k, rx + dx, rz + dz);
      if (S && x >= S->x0 - pad && x <= S->x1 + pad && z >= S->z0 - pad && z <= S->z1 + pad) out.push_back(S);
    }
  }
}

// Every plan within 16 blocks of a chunk, remembered per thread for the chunk last asked about (column levelling
// and the tree filter ask once per column / tree).
const std::vector<const StructurePlan*>& StructureIndex::chunkPlans(int cx, int cz) const {
  struct Memo { u64 serial = 0; int cx = 0, cz = 0; std::vector<const StructurePlan*> list; };
  thread_local Memo memo;
  if (memo.serial == serial && memo.cx == cx && memo.cz == cz) return memo.list;
  std::vector<const StructurePlan*> list;
  near(cx * 16 + 8, cz * 16 + 8, 40, list);   // (a land blend reaches up to 29 blocks out)
  memo.serial = serial; memo.cx = cx; memo.cz = cz; memo.list = std::move(list);
  return memo.list;
}

void StructureIndex::build(GenBuf& buf, Chunk& c, int yShift, int minY, bool deepOnly) const {
  if (types.empty()) return;
  int bx = c.cx * 16, bz = c.cz * 16;
  std::vector<const StructurePlan*> list;
  near(bx + 8, bz + 8, 12, list);
  for (const StructurePlan* S : list) {
    if (S->x1 < bx || S->x0 > bx + 15 || S->z1 < bz || S->z0 > bz + 15) continue;
    if (deepOnly && !(structureTypes()[S->type].flags & SF_DEEP)) continue;
    ChunkWriter w(buf, c, *S, t); w.yShift = yShift; w.minY = minY;
    structureTypes()[S->type].build(w, *S);
    fallenInPlace(buf, c, structureTypes()[S->type].key, S->x0, S->z0, S->x1, S->z1, S->seed);   // (abandoned places only)
  }
}

bool StructureIndex::flatten(int x, int z, double& weight, int& targetY) const {
  if (!anyFlatten) return false;
  double best = 0; int ty = 0;
  for (const StructurePlan* S : chunkPlans(floordiv(x, 16), floordiv(z, 16))) {
    const StructureType& T = structureTypes()[S->type];
    if (!T.flatten || x < S->x0 - T.flattenPad || x > S->x1 + T.flattenPad || z < S->z0 - T.flattenPad || z > S->z1 + T.flattenPad) continue;
    double w = 0; int y = 0;
    if (T.flatten(*S, x, z, w, y) && w > best) { best = w; ty = y; }
  }
  if (best <= 0) return false;
  weight = best; targetY = ty;
  return true;
}

bool StructureIndex::flagged(int x, int z, int pad, u32 flag) const {
  if (types.empty()) return false;
  auto check = [&](const StructurePlan* S) {
    const StructureType& T = structureTypes()[S->type];
    if (flag == SF_SURFACE && T.treeOff) return x >= S->x0 - T.treePad && x <= S->x1 + T.treePad && z >= S->z0 - T.treePad && z <= S->z1 + T.treePad && T.treeOff(*S, x, z);
    const bool has = (T.flags & flag) || (flag == SF_SURFACE && S->surface);
    return has && x >= S->x0 - pad && x <= S->x1 + pad && z >= S->z0 - pad && z <= S->z1 + pad;
  };
  if (pad <= 12) { for (const StructurePlan* S : chunkPlans(floordiv(x, 16), floordiv(z, 16))) if (check(S)) return true; return false; }
  std::vector<const StructurePlan*> list;
  near(x, z, pad + 4, list);
  for (const StructurePlan* S : list) if (check(S)) return true;
  return false;
}

const StructurePlan* StructureIndex::nearest(int k, int x, int z, int maxRegions) const {
  const StructureType& T = structureTypes()[k];
  if (std::find(types.begin(), types.end(), k) == types.end()) return nullptr;
  const StructurePlan* best = nullptr; double bd = 1e300;
  auto consider = [&](const StructurePlan* S) {
    if (!S) return;
    double d = std::hypot((S->x0 + S->x1) / 2.0 - x, (S->z0 + S->z1) / 2.0 - z);
    if (d < bd) { bd = d; best = S; }
  };
  if (T.global) { for (const auto& S : globals(k)) consider(&S); return best; }
  const int rx = floordiv(x, T.region), rz = floordiv(z, T.region);
  for (int r = 0; r <= maxRegions; r++) {
    if (best && (r - 1) * (double)T.region > bd) break;
    for (int dz = -r; dz <= r; dz++) for (int dx = -r; dx <= r; dx++) {
      if (std::max(std::abs(dx), std::abs(dz)) != r) continue;
      consider(at(k, rx + dx, rz + dz));
    }
  }
  return best;
}

} // namespace dq
