// gen/build_kit.h — small building pieces the big places of terrain version 28 share (the Labyrinth, the Nether
// fortress, the mineshafts, the dungeons): a turned local frame, a walkable stair round a newel, deeper chests
// that hold more, weighted block mixes. Everything here writes through SP::put only and never reads the chunk, so a
// piece that crosses a chunk border comes out the same from both sides.
#pragma once
#include "gen/structures_common.h"

namespace dq::kit {

inline constexpr u8 TORCH_ON[4] = {3, 2, 4, 1};   // a wall torch's meta, by the side (N E S W) of the block it leans on

// a local frame: u runs along `dir`, v to its right; (0, 0) is (ox, oz)
struct Frame {
  int ox = 0, oz = 0, dir = 0;
  int x(int u, int v) const { return ox + DIRX[dir & 3] * u + DIRX[(dir + 1) & 3] * v; }
  int z(int u, int v) const { return oz + DIRZ[dir & 3] * u + DIRZ[(dir + 1) & 3] * v; }
  int fwd() const { return dir & 3; }
  int back() const { return (dir + 2) & 3; }
  int right() const { return (dir + 1) & 3; }
  int left() const { return (dir + 3) & 3; }
};

// does the box touch the writer's chunk?
inline bool touches(const SP& P, int x0, int z0, int x1, int z1) {
  return !(std::max(x0, x1) < P.bx || std::min(x0, x1) > P.bx + 15 || std::max(z0, z1) < P.bz || std::min(z0, z1) > P.bz + 15);
}

// a weighted mix of blocks, picked per position (a well-mixed hash: no stripes)
struct Mix {
  std::vector<std::pair<std::string, double>> parts;   // key, weight
  Mix() = default;
  Mix(std::initializer_list<std::pair<std::string, double>> l) {
    for (auto& p : l) if (hasBlock(p.first)) parts.push_back(p);
  }
  const std::string& at(int x, int y, int z, i32 seed) const {
    static const std::string none;
    if (parts.empty()) return none;
    double total = 0; for (auto& p : parts) total += p.second;
    double r = posHashF(x, y, z, seed) * total;
    for (auto& p : parts) { r -= p.second; if (r < 0) return p.first; }
    return parts.back().first;
  }
};

// a chest that lies deeper or behind more danger holds more of what its place keeps: `extra` more rolls of the same
// table into the free slots (never a new kind of find: the place's own table, as first rolled for a new world)
inline void richer(SP& P, int idx, const std::string& kind, int extra, u32 seed) {
  if (idx < 0 || extra <= 0) return;
  json* be = P.entity(idx);
  if (!be || !be->contains("items") || !(*be)["items"].is_array()) return;
  json& items = (*be)["items"];
  Mulberry32 r(seed ^ 0x51CE5u);
  for (int n = 0; n < extra; n++) {
    json more = structLoot(kind, r);
    for (auto& s : more) {
      if (!s.is_object()) continue;
      for (auto& slot : items) if (slot.is_null()) { slot = s; break; }
    }
  }
}

// A stair winding up round a newel post inside a 3x3 well: (cx, cz) the newel, the first step at `y0` (its block),
// climbing `rise` blocks clockwise from the side `startDir` of the newel. A step on each side, a landing on each corner:
// four up per turn, three clear over every tread. The well's air is cut as it goes (`clear` above each tread).
// stairKey rises toward its meta's side; blockKey makes the newel, the landings and the fill under each tread.
inline void newelStair(SP& P, int cx, int cz, int y0, int rise, int startDir, std::string_view stairKey, std::string_view blockKey, int clear = 3) {
  if (!touches(P, cx - 1, cz - 1, cx + 1, cz + 1)) return;
  // the ring clockwise from the north side's middle: N, NE, E, SE, S, SW, W, NW
  static const int RX[8] = {0, 1, 1, 1, 0, -1, -1, -1}, RZ[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
  // walking clockwise: on the north side heading east, on the east side heading south...
  static const int HEAD[4] = {1, 2, 3, 0};
  int k = (startDir & 3) * 2, y = y0;
  for (int yy = y0 - 1; yy <= y0 + rise + clear; yy++) P.put(cx, yy, cz, blockKey);
  for (int n = 0; y < y0 + rise; n++, k = (k + 1) & 7) {
    const int x = cx + RX[k], z = cz + RZ[k];
    if (!(k & 1)) {            // a side: one step up
      P.put(x, y, z, stairKey, (u8)HEAD[k >> 1]);
      for (int h = 1; h <= clear; h++) P.put(x, y + h, z, "air");
      y++;
    } else {                   // a corner: a landing level with the tread just climbed
      P.put(x, y - 1, z, blockKey);
      for (int h = 0; h < clear; h++) P.put(x, y + h, z, "air");
    }
  }
}

} // namespace dq::kit
