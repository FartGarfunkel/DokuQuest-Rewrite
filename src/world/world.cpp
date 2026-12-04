#include "world/world.h"
#include <atomic>
#include <algorithm>
#include "world/carve_forms.h"
#include "world/region.h"
#include "world/light.h"
#include "world/shapes.h"
#include "world/attach.h"
#include "world/land.h"

namespace dq {

World::World(int realm, std::shared_ptr<WorldGen> gen, const fs::path& saveDir, ThreadPool* pool)
  : realm(realm), gen(std::move(gen)), saveDir(saveDir), pool(pool) {
  store = std::make_shared<RegionStore>(saveDir);
  shared = std::make_shared<Shared>();
  shared->store = store; shared->gen = this->gen;
  smooth = this->gen && this->gen->opts.smooth;
  initBlockTraits();
  addSystem(std::make_shared<LightEngine>());   // sky + block light across chunk/band borders, incremental (world/light.h)
}
World::~World() { flush(); }

Chunk* World::chunk(int dim, int cx, int cz) const {
  if (lastChunk && lastChunk->cx == cx && lastChunk->cz == cz && lastChunk->dim == dim) return lastChunk;
  auto it = map.find({dim, cx, cz});
  if (it == map.end()) return nullptr;
  lastChunk = it->second.get();
  return lastChunk;
}

BlockId World::getBlock(int x, int y, int z) const {
  sphereFix(x, z);   // (a round planet: past a face's edge is the next face: world/cube_sphere.h)
  if (!inWorldY(y)) return AIR;
  Chunk* c = chunk(dimOfY(y), x >> 4, z >> 4);
  return c ? c->get(x & 15, y & 255, z & 15) : AIR;
}
BlockId World::getBlockPhys(int x, int y, int z) const {
  sphereFix(x, z);   // (a round planet: past a face's edge is the next face: world/cube_sphere.h)
  if (y < 0) return AIR;            // the void under the End
  if (y >= WORLD_H) return AIR;
  // (a round planet: the open air over its land is never loaded, and is air, not a roof: you fly on up into space)
  if (sphere.chunks > 0 && dimBase(dimOfY(y)) > dimBase(DIM_OVERWORLD)) return AIR;
  Chunk* c = chunk(dimOfY(y), x >> 4, z >> 4);
  if (!c) return reg().blockId("stone");
  return c->get(x & 15, y & 255, z & 15);
}
u8 World::getMeta(int x, int y, int z) const {
  sphereFix(x, z);   // (a round planet: past a face's edge is the next face: world/cube_sphere.h)
  if (!inWorldY(y)) return 0;
  Chunk* c = chunk(dimOfY(y), x >> 4, z >> 4);
  return c ? c->getMeta(x & 15, y & 255, z & 15) : 0;
}
u8 World::getCarve(int x, int y, int z) const {
  sphereFix(x, z);   // (a round planet: past a face's edge is the next face: world/cube_sphere.h)
  if (!inWorldY(y)) return 0;
  Chunk* c = chunk(dimOfY(y), x >> 4, z >> 4);
  return c ? c->getCarve(x & 15, y & 255, z & 15) : 0;
}
bool World::setCarve(int x, int y, int z, u8 carve, u32 flags) {
  sphereFix(x, z);   // (a round planet: past a face's edge is the next face: world/cube_sphere.h)
  if (!inWorldY(y)) return false;
  Chunk* c = chunk(dimOfY(y), x >> 4, z >> 4);
  if (!c) return false;
  c->setCarve(x & 15, y & 255, z & 15, carve);
  markBlockDirty(x, y, z, flags & SetFlags::Urgent);
  BlockId id = c->get(x & 15, y & 255, z & 15);
  for (auto& s : systems) if (auto* le = dynamic_cast<LightEngine*>(s.get())) le->onBlockChanged(*this, x, y, z, id, id);   // carved blocks take light in
  return true;
}
u8 World::getCoat(int x, int y, int z) const {
  sphereFix(x, z);   // (a round planet: past a face's edge is the next face: world/cube_sphere.h)
  if (!inWorldY(y)) return 0;
  Chunk* c = chunk(dimOfY(y), x >> 4, z >> 4);
  return c ? c->getCoat(x & 15, y & 255, z & 15) : 0;
}
bool World::setCoat(int x, int y, int z, u8 coat, u32 flags) {
  sphereFix(x, z);   // (a round planet: past a face's edge is the next face: world/cube_sphere.h)
  if (!inWorldY(y)) return false;
  Chunk* c = chunk(dimOfY(y), x >> 4, z >> 4);
  if (!c) return false;
  c->setCoat(x & 15, y & 255, z & 15, coat);
  if (!(flags & SetFlags::NoModify)) { c->modified = true; c->dirty = true; }
  if (!(flags & SetFlags::NoRemesh)) markBlockDirty(x, y, z, flags & SetFlags::Urgent);
  return true;
}
u8 World::getLight(int x, int y, int z) const {
  sphereFix(x, z);   // (a round planet: past a face's edge is the next face: world/cube_sphere.h)
  if (!inWorldY(y)) return 0xF0;
  Chunk* c = chunk(dimOfY(y), x >> 4, z >> 4);
  return c ? c->getLight(x & 15, y & 255, z & 15) : 0xF0;
}
bool World::openToSky(int x, int y, int z) const {
  sphereFix(x, z);   // (a round planet: past a face's edge is the next face: world/cube_sphere.h)
  if (!inWorldY(y)) return y >= WORLD_H;
  const int dim = dimOfY(y);
  if (!skyTopLevel(dim)) return false;
  const Registry& R = reg();
  const int top = dimBase(dim) + DIM_H;
  for (int yy = y + 1; yy < top; yy++) {
    BlockId b = getBlock(x, yy, z);
    if (b && (R.tOpaque[b] || R.tAtt[b] || R.tLiquid[b] || R.tAbsR[b] || R.tAbsG[b] || R.tAbsB[b])) return false;
  }
  return true;
}
int World::surfaceY(int x, int z, int dim) const {
  Chunk* c = chunk(dim, x >> 4, z >> 4);
  if (!c) return -1;
  int ly = c->heightMap[(z & 15) * 16 + (x & 15)];
  if (ly == 0 && c->get(x & 15, 0, z & 15) == AIR) return -1;
  return dimBase(dim) + ly;
}

bool World::placedAt(int x, int y, int z) const {
  sphereFix(x, z);   // (a round planet: past a face's edge is the next face: world/cube_sphere.h)
  if (!inWorldY(y)) return false;
  const Chunk* c = chunk(dimOfY(y), x >> 4, z >> 4);
  return c && !c->placed.empty() && c->placed.count((u16)colIdx(x & 15, y & 255, z & 15));
}
void World::setPlacedAt(int x, int y, int z, bool on) {
  sphereFix(x, z);   // (a round planet: past a face's edge is the next face: world/cube_sphere.h)
  if (!inWorldY(y)) return;
  Chunk* c = chunk(dimOfY(y), x >> 4, z >> 4);
  if (!c) return;
  const u16 i = (u16)colIdx(x & 15, y & 255, z & 15);
  if (on ? c->placed.insert(i).second : c->placed.erase(i) > 0) { c->modified = true; c->dirty = true; }
}
bool World::setBlock(int x, int y, int z, BlockId id, u8 meta, u32 flags) {
  sphereFix(x, z);   // (a round planet: past a face's edge is the next face: world/cube_sphere.h)
  if (!inWorldY(y)) return false;
  Chunk* c = chunk(dimOfY(y), x >> 4, z >> 4);
  if (!c) return false;
  int lx = x & 15, ly = y & 255, lz = z & 15;
  BlockId old = c->get(lx, ly, lz);
  u8 oldMeta = c->getMeta(lx, ly, lz);
  u8 setCarveTo = 0;
  if (isSlabOrStairs(id)) { CarveForm f = carveFormOf(id, meta); if (f.base) { id = f.base; meta = f.meta; setCarveTo = f.carve; } }   // placed or built: its chiseled form
  u8 oldCarve = c->getCarve(lx, ly, lz);
  u8 oldCoat = c->getCoat(lx, ly, lz);
  if (old == id && oldMeta == meta && !oldCarve && !setCarveTo && !oldCoat) return false;   // set() clears carve and coat, so a carved block must fall through (and stairs over their own planks must carve)
  // carve-bit trace is now off: the layout moved to a full carve byte (meta&0x7F) on plain blocks,
  // which share bits with facing states on shape blocks, so an unconditional gate would be noisy.
  const i8 oldDens = smooth ? c->dens(lx, ly, lz) : LAND_OPEN;
  c->set(lx, ly, lz, id, meta);
  editSerial++;
  if (old != id) c->edits++;
  if (old != id && !c->placed.empty() && (id == AIR || reg().tLiquid[id])) c->placed.erase((u16)colIdx(lx, ly, lz));   // broken: no longer a player's block
  if (old != id && !c->placeRecs.empty()) c->placeRecs.erase((u16)colIdx(lx, ly, lz));   // (where the old thing sat goes with it)
  if (setCarveTo) c->setCarve(lx, ly, lz, setCarveTo);
  else if (old == id && oldCarve) c->setCarve(lx, ly, lz, oldCarve);   // same block (waterlog, a seat): keep its octants
  if (old == id && oldCoat) c->setCoat(lx, ly, lz, oldCoat);
  if (smooth) { const i8 nd = landAfterSet(oldDens, old, id, c->getCarve(lx, ly, lz)); if (nd != oldDens) c->setDens(lx, ly, lz, nd); }
  if (old != id) { auto it = c->blockEntities.find(colIdx(lx, ly, lz)); if (it != c->blockEntities.end() && !(flags & SetFlags::NoNotify)) c->blockEntities.erase(it); }
  if (!(flags & SetFlags::NoModify)) { c->modified = true; c->dirty = true; }
  if (!(flags & SetFlags::NoRemesh)) { if (smooth) markLandDirty(x, y, z, flags & SetFlags::Urgent); else markBlockDirty(x, y, z, flags & SetFlags::Urgent); }
  if (!(flags & SetFlags::NoNotify)) { u32 pf = changeFlags; changeFlags = flags; changeOldMeta = oldMeta; for (auto& s : systems) s->onBlockChanged(*this, x, y, z, old, id); changeFlags = pf; }
  if (!(flags & SetFlags::KeepAttach) && !c->attach.empty()) {
    auto it = c->attach.find(colIdx(lx, ly, lz));
    if (it != c->attach.end() && c->get(lx, ly, lz) == id) {
      const Registry& R = reg();
      if (old != id && (id == AIR || R.tLiquid[id] || R.tReplaceable[id])) {
        // the main block went: the first attachment takes its place (getBlock never reads air where something is)
        Attachment a = std::move(it->second.front());
        it->second.erase(it->second.begin());
        if (it->second.empty()) c->attach.erase(it);
        const bool wet = R.tLiquid[id] == 1 && R.tWlog[a.id];
        setBlock(x, y, z, a.id, (u8)(a.meta | (wet ? WLOG : 0)), flags | SetFlags::KeepAttach);
        if (!a.be.is_null()) setBlockEntity(x, y, z, std::move(a.be));
        attachChanged(x, y, z, flags);
      } else if (old != id && fullSolid(id) && !attachRoomFor(*this, x, y, z)) {   // a whole block set over them: buried
        c->attach.erase(it);
        attachChanged(x, y, z, flags);
      }
    }
  }
  return true;
}

// ---- attachments ----
const std::vector<Attachment>* World::attachments(int x, int y, int z) const {
  sphereFix(x, z);   // (a round planet: past a face's edge is the next face: world/cube_sphere.h)
  if (!inWorldY(y)) return nullptr;
  Chunk* c = chunk(dimOfY(y), x >> 4, z >> 4);
  if (!c || c->attach.empty()) return nullptr;
  auto it = c->attach.find(colIdx(x & 15, y & 255, z & 15));
  return it == c->attach.end() || it->second.empty() ? nullptr : &it->second;
}
void World::attachChanged(int x, int y, int z, u32 flags) {
  sphereFix(x, z);   // (a round planet: past a face's edge is the next face: world/cube_sphere.h)
  Chunk* c = chunkAtBlock(x, y, z);
  if (!c) return;
  if (!(flags & SetFlags::NoModify)) { c->modified = true; c->dirty = true; }
  if (!(flags & SetFlags::NoRemesh)) markBlockDirty(x, y, z, flags & SetFlags::Urgent);
  BlockId id = c->get(x & 15, y & 255, z & 15);
  if (!(flags & SetFlags::NoLight)) for (auto& s : systems) if (auto* le = dynamic_cast<LightEngine*>(s.get())) le->onBlockChanged(*this, x, y, z, id, id);   // a torch on the wall lights the cell
  if (!(flags & SetFlags::NoNotify)) { u32 pf = changeFlags; changeFlags = flags; for (auto& s : systems) s->onAttachmentsChanged(*this, x, y, z); changeFlags = pf; }
}
bool World::addAttachment(int x, int y, int z, BlockId id, u8 meta, u32 flags, json be) {
  sphereFix(x, z);   // (a round planet: past a face's edge is the next face: world/cube_sphere.h)
  Chunk* c = chunkAtBlock(x, y, z);
  if (!c || !id) return false;
  auto& v = c->attach[colIdx(x & 15, y & 255, z & 15)];
  if ((int)v.size() >= MAX_ATTACH) return false;
  v.push_back({id, meta, std::move(be)});
  attachChanged(x, y, z, flags);
  return true;
}
bool World::setAttachmentMeta(int x, int y, int z, int slot, u8 meta, u32 flags) {
  sphereFix(x, z);   // (a round planet: past a face's edge is the next face: world/cube_sphere.h)
  Chunk* c = chunkAtBlock(x, y, z);
  if (!c) return false;
  auto it = c->attach.find(colIdx(x & 15, y & 255, z & 15));
  if (it == c->attach.end() || slot < 0 || slot >= (int)it->second.size() || it->second[slot].meta == meta) return false;
  it->second[slot].meta = meta;
  attachChanged(x, y, z, flags);
  return true;
}
bool World::removeAttachment(int x, int y, int z, int slot, u32 flags) {
  sphereFix(x, z);   // (a round planet: past a face's edge is the next face: world/cube_sphere.h)
  Chunk* c = chunkAtBlock(x, y, z);
  if (!c) return false;
  auto it = c->attach.find(colIdx(x & 15, y & 255, z & 15));
  if (it == c->attach.end() || slot < 0 || slot >= (int)it->second.size()) return false;
  it->second.erase(it->second.begin() + slot);
  if (it->second.empty()) c->attach.erase(it);
  attachChanged(x, y, z, flags);
  return true;
}
void World::setAttachments(int x, int y, int z, std::vector<Attachment> parts, u32 flags) {
  sphereFix(x, z);   // (a round planet: past a face's edge is the next face: world/cube_sphere.h)
  Chunk* c = chunkAtBlock(x, y, z);
  if (!c) return;
  const int i = colIdx(x & 15, y & 255, z & 15);
  if ((int)parts.size() > MAX_ATTACH) parts.resize(MAX_ATTACH);
  if (parts.empty()) { if (!c->attach.erase(i)) return; }
  else c->attach[i] = std::move(parts);
  attachChanged(x, y, z, flags);
}
json* World::attachmentEntity(int x, int y, int z, int slot) {
  sphereFix(x, z);   // (a round planet: past a face's edge is the next face: world/cube_sphere.h)
  Chunk* c = chunkAtBlock(x, y, z);
  if (!c) return nullptr;
  auto it = c->attach.find(colIdx(x & 15, y & 255, z & 15));
  if (it == c->attach.end() || slot < 0 || slot >= (int)it->second.size()) return nullptr;
  return &it->second[slot].be;
}
void World::attachmentEntityChanged(int x, int y, int z) { attachChanged(x, y, z, 0); }
bool World::setMeta(int x, int y, int z, u8 meta, u32 flags) {
  sphereFix(x, z);   // (a round planet: past a face's edge is the next face: world/cube_sphere.h)
  return setBlock(x, y, z, getBlock(x, y, z), meta, flags);
}
json* World::blockEntity(int x, int y, int z, bool create) {
  sphereFix(x, z);   // (a round planet: past a face's edge is the next face: world/cube_sphere.h)
  Chunk* c = chunkAtBlock(x, y, z);
  if (!c) return nullptr;
  int i = colIdx(x & 15, y & 255, z & 15);
  auto it = c->blockEntities.find(i);
  if (it != c->blockEntities.end()) return &it->second;
  if (!create) return nullptr;
  c->modified = c->dirty = true;
  return &(c->blockEntities[i] = json::object());
}
void World::setBlockEntity(int x, int y, int z, json e) {
  sphereFix(x, z);   // (a round planet: past a face's edge is the next face: world/cube_sphere.h)
  Chunk* c = chunkAtBlock(x, y, z);
  if (!c) return;
  int i = colIdx(x & 15, y & 255, z & 15);
  if (e.is_null()) c->blockEntities.erase(i); else c->blockEntities[i] = std::move(e);
  c->modified = c->dirty = true;
  for (auto& s : systems) s->onBlockEntityChanged(*this, x, y, z);
}
void World::blockEntityChanged(int x, int y, int z) {
  sphereFix(x, z);   // (a round planet: past a face's edge is the next face: world/cube_sphere.h)
  markModified(x, y, z);
  for (auto& s : systems) s->onBlockEntityChanged(*this, x, y, z);
}
void World::markModified(int x, int y, int z) { if (Chunk* c = chunkAtBlock(x, y, z)) c->modified = c->dirty = true; }

void World::markSectionDirty(int dim, int cx, int sy, int cz, bool urgent) {
  if (sy < 0) { dim = dimBelow(dim); if (dim < 0) return; sy += SECS; }
  if (sy >= SECS) { dim = dimAbove(dim); if (dim < 0) return; sy -= SECS; }
  SectionKey k{dim, cx, sy, cz};
  if (urgent) urgentSecs.push_back(k); else dirtySecs.insert(k);
}
void World::markBlockDirty(int x, int y, int z, bool urgent) {
  sphereFix(x, z);   // (a round planet: past a face's edge is the next face: world/cube_sphere.h)
  int d = dimOfY(y), cx = x >> 4, cz = z >> 4, sy = (y & 255) >> 4;
  markSectionDirty(d, cx, sy, cz, urgent);
  int lx = x & 15, ly = y & 15, lz = z & 15;
  if (lx == 0) markSectionDirty(d, cx - 1, sy, cz, urgent);
  if (lx == 15) markSectionDirty(d, cx + 1, sy, cz, urgent);
  if (lz == 0) markSectionDirty(d, cx, sy, cz - 1, urgent);
  if (lz == 15) markSectionDirty(d, cx, sy, cz + 1, urgent);
  if (ly == 0) markSectionDirty(d, cx, sy - 1, cz, urgent);
  if (ly == 15) markSectionDirty(d, cx, sy + 1, cz, urgent);
}
void World::markLandDirty(int x, int y, int z, bool urgent) {
  sphereFix(x, z);   // (a round planet: past a face's edge is the next face: world/cube_sphere.h)
  // a section's land surface reads its cells and one more on every side: the sections of the cells x-1..x+1 (each axis)
  int xs[2], ys[2], zs[2]; int nx = 0, ny = 0, nz = 0;
  xs[nx++] = x >> 4; if ((x & 15) == 0) xs[nx++] = (x - 1) >> 4; else if ((x & 15) == 15) xs[nx++] = (x + 1) >> 4;
  zs[nz++] = z >> 4; if ((z & 15) == 0) zs[nz++] = (z - 1) >> 4; else if ((z & 15) == 15) zs[nz++] = (z + 1) >> 4;
  ys[ny++] = y; if ((y & 15) == 0) ys[ny++] = y - 1; else if ((y & 15) == 15) ys[ny++] = y + 1;
  for (int a = 0; a < nx; a++) for (int b = 0; b < ny; b++) for (int e = 0; e < nz; e++) {
    if (!inWorldY(ys[b])) continue;
    markSectionDirty(dimOfY(ys[b]), xs[a], (ys[b] & 255) >> 4, zs[e], urgent);
  }
}
i8 World::getDens(int x, int y, int z) const {
  sphereFix(x, z);   // (a round planet: past a face's edge is the next face: world/cube_sphere.h)
  if (!inWorldY(y)) return LAND_OPEN;
  const Chunk* c = chunk(dimOfY(y), x >> 4, z >> 4);
  return c ? c->dens(x & 15, y & 255, z & 15) : LAND_OPEN;
}
void World::setDens(int x, int y, int z, i8 v, u32 flags) {
  sphereFix(x, z);   // (a round planet: past a face's edge is the next face: world/cube_sphere.h)
  if (!inWorldY(y)) return;
  Chunk* c = chunk(dimOfY(y), x >> 4, z >> 4);
  if (!c || c->dens(x & 15, y & 255, z & 15) == v) return;
  c->setDens(x & 15, y & 255, z & 15, v);
  if (!(flags & SetFlags::NoModify)) { c->modified = true; c->dirty = true; }
  if (!(flags & SetFlags::NoRemesh)) markLandDirty(x, y, z, flags & SetFlags::Urgent);
  if (!(flags & SetFlags::NoNotify)) { u32 pf = changeFlags; changeFlags = flags; for (auto& s : systems) s->onLandChanged(*this, x, y, z); changeFlags = pf; }
}
const PlaceRec* World::placeRec(int x, int y, int z) const {
  sphereFix(x, z);   // (a round planet: past a face's edge is the next face: world/cube_sphere.h)
  if (!inWorldY(y)) return nullptr;
  const Chunk* c = chunk(dimOfY(y), x >> 4, z >> 4);
  if (!c || c->placeRecs.empty()) return nullptr;
  auto it = c->placeRecs.find((u16)colIdx(x & 15, y & 255, z & 15));
  return it == c->placeRecs.end() ? nullptr : &it->second;
}
void World::setPlaceRec(int x, int y, int z, PlaceRec r, u32 flags) {
  sphereFix(x, z);   // (a round planet: past a face's edge is the next face: world/cube_sphere.h)
  if (!inWorldY(y)) return;
  Chunk* c = chunk(dimOfY(y), x >> 4, z >> 4);
  if (!c) return;
  const u16 i = (u16)colIdx(x & 15, y & 255, z & 15);
  const BlockId id = c->get(x & 15, y & 255, z & 15);
  if (id && !r.empty()) {   // (its boxes, unplaced, keep it inside the cell)
    static thread_local std::vector<PixBox> bs;
    c->placeRecs.erase(i);
    if (worldBoxes(*this, x, y, z, id, ShapePurpose::Select, bs)) r = placeRecClamp(r, bs);
  }
  auto it = c->placeRecs.find(i);
  if (r.empty() || !id) { if (it == c->placeRecs.end()) return; c->placeRecs.erase(it); }
  else { if (it != c->placeRecs.end() && it->second == r) return; c->placeRecs[i] = r; }
  if (!(flags & SetFlags::NoModify)) { c->modified = true; c->dirty = true; }
  if (!(flags & SetFlags::NoRemesh)) markBlockDirty(x, y, z, flags & SetFlags::Urgent);
  if (!(flags & SetFlags::NoNotify)) { u32 pf = changeFlags; changeFlags = flags; for (auto& s : systems) s->onPlaceChanged(*this, x, y, z); changeFlags = pf; }
}
std::vector<SectionKey> World::drainDirtySections() {
  std::vector<SectionKey> out = std::move(urgentSecs);
  urgentSecs.clear();
  out.insert(out.end(), dirtySecs.begin(), dirtySecs.end());
  dirtySecs.clear();
  return out;
}
std::vector<ChunkKey> World::drainLoaded() { auto v = std::move(loadedQ); loadedQ.clear(); return v; }
std::vector<ChunkKey> World::drainUnloaded() { auto v = std::move(unloadedQ); unloadedQ.clear(); return v; }

bool World::hasNeighbours(const Chunk& c) const {
  for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) {
    if (!dx && !dz) continue;
    int ncx = c.cx + dx, ncz = c.cz + dz;
    if (sphere.chunks > 0 && !sphere.inFace(ncx * 16 + 8, ncz * 16 + 8)) { int x = ncx * 16 + 8, z = ncz * 16 + 8; sphereFix(x, z); ncx = x >> 4; ncz = z >> 4; }   // (past a seam: the next face's)
    if (!chunk(c.dim, ncx, ncz)) return false;
  }
  return true;
}

void World::requestChunk(int dim, int cx, int cz, float priority) {
  if (sphere.chunks > 0 && !sphere.inFace(cx * 16 + 8, cz * 16 + 8)) {   // (a round planet: past a face's edge, the next face's chunk)
    int x = cx * 16 + 8, z = cz * 16 + 8; sphereFix(x, z); cx = x >> 4; cz = z >> 4;
  }
  ChunkKey k{dim, cx, cz};
  if (map.count(k) || inFlight.count(k)) return;
  inFlight.insert(k);
  auto sh = shared;
  auto job = [sh, k] {
    auto c = std::make_unique<Chunk>(k.dim, k.cx, k.cz);
    std::vector<u8> blob;
    bool loaded = sh->store->load(k, blob) && decodeChunk(*c, blob.data(), blob.size());
    if (!loaded) {
      if (DimGenerator* g = sh->gen ? sh->gen->forDim(k.dim) : nullptr) g->generateChunk(*c);
      c->modified = false;
    } else if (std::all_of(c->climate.begin(), c->climate.end(), [](u8 v) { return v == 0; })) {
      // saved before chunks kept their climate: it comes from the generator again (once: it's saved with it from now on)
      if (DimGenerator* g = sh->gen ? sh->gen->forDim(k.dim) : nullptr) { auto tmp = std::make_unique<Chunk>(k.dim, k.cx, k.cz); g->generate(*tmp); c->climate = tmp->climate; }
    }
    convertSlabsStairs(*c);   // slabs and stairs arrive as chiseled blocks (generation and old saves)
    c->recomputeMaxY();
    initialChunkLight(*c);
    c->compact();
    if (loaded) c->extra["_loaded"] = true;
    std::lock_guard<std::mutex> lk(sh->mx);
    sh->done.push_back(std::move(c));
  };
  if (pool) pool->submit(job, priority); else job();
}

void World::insertChunk(std::unique_ptr<Chunk> c) {
  editSerial++;   // (what was open air or a sealed room may have changed with it: sim/rooms.h)
  ChunkKey k = c->key();
  inFlight.erase(k);
  if (map.count(k)) return;
  if (sphere.chunks > 0 && !sphere.inFace(k.cx * 16 + 8, k.cz * 16 + 8)) {   // (a round planet: nothing lives past a face's edge)
    static int said = 0; if (said++ < 5) DQ_WARN("round planet: a chunk past a face's edge (%d, %d) dropped", k.cx, k.cz);
    return;
  }
  bool wasLoaded = c->extra.is_object() && c->extra.contains("_loaded");
  if (wasLoaded) c->extra.erase("_loaded");
  Chunk* raw = c.get();
  { static std::atomic<u32> loads{0}; raw->loadId = ++loads; }
  map[k] = std::move(c);
  lastChunk = nullptr;
  if (!wasLoaded && !(raw->extra.is_object() && raw->extra.value("populated", false))) needPopulate.insert(k);
  for (auto& s : systems) s->onChunkLoaded(*this, *raw);
  for (int sy = 0; sy < SECS; sy++) markSectionDirty(k.dim, k.cx, sy, k.cz);
  // the band over and the band under, where they meet this one: their edge sections read this chunk's edge rows (a
  // Smooth world's land runs on across; meshed before it came, they stood it in with their own edge)
  if (dimBase(k.dim) + DIM_H < WORLD_H) { const int up = dimOfY(dimBase(k.dim) + DIM_H); for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) if (chunk(up, k.cx + dx, k.cz + dz)) markSectionDirty(up, k.cx + dx, 0, k.cz + dz); }
  if (dimBase(k.dim) > 0) { const int dn = dimOfY(dimBase(k.dim) - 1); for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) if (chunk(dn, k.cx + dx, k.cz + dz)) markSectionDirty(dn, k.cx + dx, SECS - 1, k.cz + dz); }
  // neighbours' edge faces can change now
  for (int sy = 0; sy < SECS; sy++) {
    if (chunk(k.dim, k.cx - 1, k.cz)) markSectionDirty(k.dim, k.cx - 1, sy, k.cz);
    if (chunk(k.dim, k.cx + 1, k.cz)) markSectionDirty(k.dim, k.cx + 1, sy, k.cz);
    if (chunk(k.dim, k.cx, k.cz - 1)) markSectionDirty(k.dim, k.cx, sy, k.cz - 1);
    if (chunk(k.dim, k.cx, k.cz + 1)) markSectionDirty(k.dim, k.cx, sy, k.cz + 1);
    if (smooth) for (int dz = -1; dz <= 1; dz += 2) for (int dx = -1; dx <= 1; dx += 2)   // (a Smooth world's land reads the corner ones too)
      if (chunk(k.dim, k.cx + dx, k.cz + dz)) markSectionDirty(k.dim, k.cx + dx, sy, k.cz + dz);
  }
  loadedQ.push_back(k);
  // populate this chunk and any neighbour that just became surrounded
  for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) {
    ChunkKey nk{k.dim, k.cx + dx, k.cz + dz};
    if (needPopulate.count(nk)) if (Chunk* n = chunk(nk.dim, nk.cx, nk.cz)) tryPopulate(*n);
  }
}

void World::tryPopulate(Chunk& c) {
  if (!hasNeighbours(c)) return;
  needPopulate.erase(c.key());
  if (DimGenerator* g = gen ? gen->forDim(c.dim) : nullptr) g->populate(*this, c);
  if (!c.extra.is_object()) c.extra = json::object();
  c.extra["populated"] = true;
}

void World::regenerateChunk(int dim, int cx, int cz) {
  const ChunkKey k{dim, cx, cz};
  unloadChunk(k, false);
  if (store) store->store(k, {});   // (written with the next save)
}
void World::unloadChunk(const ChunkKey& k, bool save) {
  editSerial++;   // (what was open air or a sealed room may have changed with it: sim/rooms.h)
  auto it = map.find(k);
  if (it == map.end()) return;
  Chunk& c = *it->second;
  for (auto& s : systems) s->onChunkUnloading(*this, c);
  if (save && c.modified && c.dirty) { c.savedAt = unixMillis(); store->store(k, encodeChunk(c)); }
  needPopulate.erase(k);
  unloadedQ.push_back(k);
  lastChunk = nullptr;
  map.erase(it);
}

void World::stream(const std::vector<StreamAnchor>& anchors, double budgetMs) {
  // wanted set: for each anchor, its band (and the neighbouring band when near the edge)
  struct Want { int dim, cx, cz; float pri; };
  std::vector<Want> want;
  std::unordered_set<ChunkKey, ChunkKeyHash> keep;
  for (auto& a : anchors) {
    int y = (int)std::floor(a.pos.y);
    int d = dimOfY(clampv(y, 0, WORLD_H - 1));
    int pcx = ifloor(a.pos.x) >> 4, pcz = ifloor(a.pos.z) >> 4;
    std::vector<std::pair<int, int>> bands = {{d, a.radius}};
    // (a round planet: high in the open air over it, its land under you stays (the land is drawn from the air: no band
    // between); the air's own bands are empty)
    if (sphere.chunks > 0 && d != DIM_OVERWORLD && dimBase(d) > dimBase(DIM_OVERWORLD)) bands = {{DIM_OVERWORLD, a.radius}};
    if (a.nearDims) {
      int ly = y - dimBase(d);
      if (ly > DIM_H - 64 && dimAbove(d) >= 0) bands.push_back({dimAbove(d), std::max(2, a.radius / 2)});
      if (ly < 48 && dimBelow(d) >= 0) bands.push_back({dimBelow(d), std::max(2, a.radius / 2)});
    }
    for (auto& [bd, R] : bands) {
      for (int dz = -R - 1; dz <= R + 1; dz++) for (int dx = -R - 1; dx <= R + 1; dx++) {
        int d2 = dx * dx + dz * dz;
        if (d2 > (R + 1) * (R + 1)) continue;
        ChunkKey k{bd, pcx + dx, pcz + dz};
        if (sphere.chunks > 0 && !sphere.inFace(k.cx * 16 + 8, k.cz * 16 + 8)) {   // (a round planet: past an edge, the next face's)
          int x = k.cx * 16 + 8, z = k.cz * 16 + 8; sphereFix(x, z); k.cx = x >> 4; k.cz = z >> 4;
        }
        keep.insert(k);
        if (d2 <= R * R + 1 && !map.count(k)) want.push_back({bd, k.cx, k.cz, (float)d2 + (bd == d ? 0 : 64)});
      }
    }
  }
  std::sort(want.begin(), want.end(), [](const Want& a, const Want& b) { return a.pri < b.pri; });
  int maxInFlight = pool ? pool->threads() * 4 + 4 : 2;
  for (auto& w : want) {
    if ((int)inFlight.size() >= maxInFlight) break;
    requestChunk(w.dim, w.cx, w.cz, w.pri);
  }
  pumpMain(budgetMs);
  // unload what no anchor needs (with hysteresis: keep includes radius+1)
  std::vector<ChunkKey> drop;
  for (auto& [k, c] : map) if (!keep.count(k)) {
    bool nearAny = false;
    for (auto& a : anchors) {
      int pcx = ifloor(a.pos.x) >> 4, pcz = ifloor(a.pos.z) >> 4;
      int dx = k.cx - pcx, dz = k.cz - pcz;
      if (dx * dx + dz * dz <= (a.radius + 3) * (a.radius + 3) && std::abs(worldLayout().posOf[k.dim] - worldLayout().posOf[dimOfY((int)a.pos.y)]) <= 1) { nearAny = true; break; }
    }
    if (!nearAny) drop.push_back(k);
  }
  // a couple of milliseconds of it a frame: a changed chunk is packed and saved as it goes, and a row of them left
  // behind at once held a frame for 150-220 ms (the rest go next frame; they're still out of reach)
  const double tu = nowSeconds();
  for (size_t i = 0; i < drop.size(); i++) {
    if (i > 0 && (nowSeconds() - tu) * 1000 > 2.0) break;
    unloadChunk(drop[i], true);
  }
}

void World::pumpMain(double budgetMs) {
  std::vector<std::unique_ptr<Chunk>> done;
  { std::lock_guard<std::mutex> lk(shared->mx); done.swap(shared->done); }
  double t0 = nowSeconds();
  size_t i = 0;
  for (; i < done.size(); i++) {
    insertChunk(std::move(done[i]));
    if ((nowSeconds() - t0) * 1000 > budgetMs) { i++; break; }
  }
  if (i < done.size()) {   // over budget: put the rest back for next frame
    std::lock_guard<std::mutex> lk(shared->mx);
    for (; i < done.size(); i++) shared->done.push_back(std::move(done[i]));
  }
  mainQueue.run(std::max(0.5, budgetMs - (nowSeconds() - t0) * 1000));
}

void World::unloadAll(bool save) {
  std::vector<ChunkKey> keys;
  for (auto& [k, c] : map) keys.push_back(k);
  for (auto& k : keys) unloadChunk(k, save);
  if (save) store->flush();
}

void World::saveDirty(bool all) {
  for (auto& [k, c] : map) if (c->modified && c->dirty) {
    c->dirty = false; c->savedAt = unixMillis();
    store->store(k, encodeChunk(*c));
  }
  if (all || !pool) store->flush();
  else { auto s = store; pool->submit([s] { s->flush(); }, -1); }
}
void World::flush() { if (store) store->flush(); }

} // namespace dq
