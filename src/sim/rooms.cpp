// sim/rooms.cpp — see rooms.h
#include "sim/rooms.h"
#include "sim/blockinfo.h"
#include "core/registry.h"
#include "world/world.h"
#include "world/land.h"
#include <deque>
#include <mutex>
#include <unordered_map>
#include <unordered_set>

namespace dq {

namespace {
// each block's part in it: 0 lets air by, 1 seals, 2 a door (seals shut), 3 a trapdoor (seals shut)
const std::vector<u8>& sealTable() {
  static const std::vector<u8> T = [] {
    const Registry& R = reg();
    std::vector<u8> t(R.blocks.size(), 0);
    for (size_t i = 1; i < R.blocks.size(); i++) {
      const BlockId id = (BlockId)i;
      const std::string& k = R.blocks[i].key;
      if (R.blocks[i].has("sealsAir")) { t[i] = 1; continue; }   // (an air curtain: walked through, the air kept in)
      if (bhas(id, BF::Door)) { t[i] = 2; continue; }
      if (bhas(id, BF::Trapdoor)) { t[i] = 3; continue; }
      if (R.tLiquid[id]) continue;
      if (k.find("glass_pane") != std::string::npos) { t[i] = 1; continue; }   // (a pane sits sealed in its frame)
      if (R.blocks[i].has("isLeaves") || k.find("leaves") != std::string::npos || k.find("fence") != std::string::npos || k.find("_bars") != std::string::npos ||
          k == "chain" || k.find("scaffold") != std::string::npos || k.find("ladder") != std::string::npos || k.find("cobweb") != std::string::npos) continue;
      t[i] = R.tSolid[id] ? 1 : 0;
    }
    return t;
  }();
  return T;
}
u64 cellKey(int x, int y, int z) { return ((u64)(u32)(x + (1 << 20)) << 42) | ((u64)(u32)(y & 0x3FFFF) << 21) | (u64)(u32)(z + (1 << 20)); }
}  // namespace

bool blockSealsAir(u16 b, u8 meta, u8 lowerMeta) {
  if (b == AIR) return false;
  const auto& T = sealTable();
  const u8 s = b < T.size() ? T[b] : 1;
  if (s == 2) return !(lowerMeta & 4);
  if (s == 3) return !(meta & 4);
  return s == 1;
}
int roomMaxCells(const World& w) { return isStationRealm(w.realm) ? ROOM_HALL_CELLS : ROOM_MAX_CELLS; }
int roomMaxSpan(const World& w) { return isStationRealm(w.realm) ? ROOM_HALL_SPAN : ROOM_MAX_SPAN; }
bool sealsAir(const World& w, int x, int y, int z) {
  if (!inWorldY(y)) return false;
  const BlockId b = w.getBlock(x, y, z);
  if (b == AIR) return w.smooth && landInside(w.getDens(x, y, z));   // (a Smooth world's land seals too)
  const auto& T = sealTable();
  const u8 s = b < T.size() ? T[b] : 1;
  if (s == 2) { const int lower = (w.getMeta(x, y, z) & 16) ? y - 1 : y; return !(w.getMeta(x, lower, z) & 4); }
  if (s == 3) return !(w.getMeta(x, y, z) & 4);
  return s == 1;
}

RoomCheck roomAround(const World& w, ivec3 from) {
  RoomCheck out;
  if (sealsAir(w, from.x, from.y, from.z)) { out.sealed = true; return out; }   // (inside something solid: no air to lose)
  std::unordered_set<u64> seen; seen.reserve(ROOM_MAX_CELLS * 2);
  std::deque<ivec3> q; q.push_back(from); seen.insert(cellKey(from.x, from.y, from.z));
  static const int D[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
  while (!q.empty()) {
    const ivec3 c = q.front(); q.pop_front();
    out.cells++;
    for (auto& d : D) {
      const ivec3 n(c.x + d[0], c.y + d[1], c.z + d[2]);
      if (seen.count(cellKey(n.x, n.y, n.z))) continue;
      if (!inWorldY(n.y) || !w.isLoaded(n.x, n.y, n.z)) { out.leak = n; return out; }
      if (sealsAir(w, n.x, n.y, n.z)) continue;
      if (std::abs(n.x - from.x) > roomMaxSpan(w) || std::abs(n.y - from.y) > roomMaxSpan(w) || std::abs(n.z - from.z) > roomMaxSpan(w) || (int)seen.size() >= roomMaxCells(w)) { out.leak = n; return out; }
      seen.insert(cellKey(n.x, n.y, n.z)); q.push_back(n);
    }
  }
  out.sealed = true;
  return out;
}

static bool lifeSupportAt(const World& w, int x, int y, int z) {
  static const std::vector<u8> T = [] { const Registry& R = reg(); std::vector<u8> t(R.blocks.size(), 0); for (size_t i = 1; i < R.blocks.size(); i++) t[i] = R.blocks[i].has("lifeSupport"); return t; }();
  const BlockId b = w.getBlock(x, y, z);
  return b < T.size() && T[b];
}
static bool sealedRoomFill(const World& w, ivec3 cell, bool* life);
bool inSealedRoom(const World& w, ivec3 cell) { return sealedRoomFill(w, cell, nullptr); }
bool inLifeSupportedRoom(const World& w, ivec3 cell) { bool life = false; return sealedRoomFill(w, cell, &life) && life; }
static bool sealedRoomFill(const World& w, ivec3 cell, bool* life) {
  // the last answer per world: the cells the fill went through and whether they were shut in, until the world changes
  struct Last { u64 serial = ~0ull; std::unordered_set<u64> cells; bool sealed = false, life = false; };
  static std::mutex mu;
  static std::unordered_map<const World*, Last> last;
  std::lock_guard<std::mutex> lk(mu);
  Last& L = last[&w];
  const u64 k = cellKey(cell.x, cell.y, cell.z);
  if (L.serial == w.editSerial && L.cells.count(k)) { if (life) *life = L.life; return L.sealed; }
  // fill again, keeping the cells it went through (a leak's fill: all of them open to it), and whether a life support unit
  // is in the room's walls or floor
  L.serial = w.editSerial; L.cells.clear(); L.life = false;
  if (sealsAir(w, cell.x, cell.y, cell.z)) { L.sealed = true; L.cells.insert(k); if (life) *life = false; return true; }
  std::deque<ivec3> q; q.push_back(cell); L.cells.insert(k);
  static const int D[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
  bool leak = false;
  while (!q.empty() && !leak) {
    const ivec3 c = q.front(); q.pop_front();
    for (auto& d : D) {
      const ivec3 n(c.x + d[0], c.y + d[1], c.z + d[2]);
      const u64 nk = cellKey(n.x, n.y, n.z);
      if (L.cells.count(nk)) continue;
      if (!inWorldY(n.y) || !w.isLoaded(n.x, n.y, n.z)) { leak = true; break; }
      if (sealsAir(w, n.x, n.y, n.z)) { if (!L.life && lifeSupportAt(w, n.x, n.y, n.z)) L.life = true; continue; }
      if (std::abs(n.x - cell.x) > roomMaxSpan(w) || std::abs(n.y - cell.y) > roomMaxSpan(w) || std::abs(n.z - cell.z) > roomMaxSpan(w) || (int)L.cells.size() >= roomMaxCells(w)) { leak = true; break; }
      if (!L.life && lifeSupportAt(w, n.x, n.y, n.z)) L.life = true;   // (breathleaf growing in the room)
      L.cells.insert(nk); q.push_back(n);
    }
  }
  L.sealed = !leak;   // (a leak: every cell the fill went through is open to it, so they're all known)
  if (life) *life = L.life;
  return L.sealed;
}

} // namespace dq
