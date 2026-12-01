// gen/structures_labyrinth.cpp — the Labyrinth of terrain version 28: a true maze, two or three levels deep.
//
// Each level is a grid of 3x3 cells with one-block walls (a cell every 4 blocks), carved by a depth-first walk so every
// cell can be reached and there is one way between any two, then braided a little (some dead ends opened into loops).
// Set into the maze before it is walked:
//   the Gate        a weathered gatehouse on the surface over a square well, a stair winding down its walls to level 1
//   stairs          two or three between each pair of levels (a flight, a landing, a flight back)
//   the Drop        a hole in the floor of level 1 over a pool on level 2: a one-way short cut
//   rooms           galleries of pillars, cisterns, fire halls, libraries, ossuaries, barracks, armouries, gardens...
//   the Heart       the great chamber in the middle of the lowest level, two levels high, where the Minotaur waits
//                   by the hoard; barred windows look down into it from the level above
// Every dead end left after the braiding holds something: a chest, a cache, a shrine, a guarded hoard, a grave, a trap.
// Chests hold more the deeper they lie. The stone is the land's: mossy brick, sandstone under the desert, permafrost
// under the cold lands; the lowest level of a stone labyrinth is cut in slate.
//
// A plan is a pure function of the seed and the region; build() draws a chunk from the plan alone (it never reads
// the chunk), so the maze is whole across chunk borders. Worlds older than terrain 28 keep the old labyrinth
// (gen/structures_places.cpp).
#include "gen/structures_common.h"
#include "gen/proc_rooms.h"
#include "gen/build_kit.h"
#include "gen/labyrinth.h"
#include "core/itemstack.h"

namespace dq {
using kit::Mix; using kit::TORCH_ON; using kit::touches;

namespace {
constexpr int CP = LABY_CELL;        // cell pitch: a 3x3 cell and one wall line
constexpr int LH = LABY_LEVEL_H;     // level pitch: floor, 4 clear, ceiling
constexpr u8 FREE = 255;
enum Cell : u8 { C_VOID = 0, C_MAZE, C_ROOM, C_STAIR };
enum Edge : u8 { E_WALL = 0, E_OPEN, E_DOOR, E_ARCH, E_BARS };
enum RoomKind : u8 { RK_HEART, RK_GATE, RK_STAIR, RK_DROP, RK_POOL, RK_GALLERY, RK_CISTERN, RK_GARDEN, RK_FIRE, RK_LIBRARY,
                     RK_OSSUARY, RK_BARRACKS, RK_ARMOURY, RK_SPIKES, RK_SHRINE, RK_STORE };
enum Feat : u8 { F_NONE = 0, F_STAIRHEAD, F_LOOT, F_CACHE, F_SHRINE, F_GUARD, F_GRAVE, F_TRAP, F_COLLAPSE };

struct LRoom { u8 kind; int lv, i0, j0, i1, j1, rot; u32 seed; };
struct LLevel { std::vector<u8> cell, feat, east, south; std::vector<i16> room; };
struct LTheme {
  Mix wall, floor, ceil;
  std::string post, chisel, slab, stairs, pillar, torch = "torch", hang = "lantern";
  int pal = PAL_MOSSY;
  std::vector<std::string> mobs;
};
struct Laby {
  int N = 0, L = 0, ox = 0, oz = 0, yTop = 0, theme = 0, gateG = 0;
  std::vector<LLevel> lv;
  std::vector<LRoom> rooms;
  int hx = 0, hz = 0, hy = 0, hoardSide = 0;   // the Heart: its middle, its floor, the wall the hoard stands against
  int id(int i, int j) const { return j * N + i; }
  bool inGrid(int i, int j) const { return i >= 0 && j >= 0 && i < N && j < N; }
  u8 cell(int l, int i, int j) const { return inGrid(i, j) ? lv[l].cell[id(i, j)] : (u8)C_VOID; }
  int room(int l, int i, int j) const { return inGrid(i, j) ? lv[l].room[id(i, j)] : -1; }
  int fy(int l) const { return yTop - l * LH; }
  int cx(int i) const { return ox + i * CP + 2; }
  int cz(int j) const { return oz + j * CP + 2; }
  // the edge on side d (N E S W) of a cell: a wall at the grid's rim; open inside one room
  u8 edge(int l, int i, int j, int d) const {
    const int ni = i + DIRX[d], nj = j + DIRZ[d];
    if (!inGrid(i, j) || !inGrid(ni, nj)) return E_WALL;
    const int ra = room(l, i, j), rb = room(l, ni, nj);
    if (ra >= 0 && ra == rb) return E_OPEN;
    switch (d) {
      case 0: return lv[l].south[id(i, j - 1)];
      case 1: return lv[l].east[id(i, j)];
      case 2: return lv[l].south[id(i, j)];
      default: return lv[l].east[id(i - 1, j)];
    }
  }
  void setEdge(int l, int i, int j, int d, u8 e) {
    switch (d) {
      case 0: lv[l].south[id(i, j - 1)] = e; break;
      case 1: lv[l].east[id(i, j)] = e; break;
      case 2: lv[l].south[id(i, j)] = e; break;
      default: lv[l].east[id(i - 1, j)] = e; break;
    }
  }
  int openings(int l, int i, int j) const { int n = 0; for (int d = 0; d < 4; d++) if (edge(l, i, j, d) != E_WALL && edge(l, i, j, d) != E_BARS) n++; return n; }
};

const LTheme& themeOf(int theme, bool deepest) {
  static const std::array<LTheme, 4> T = [] {
    std::array<LTheme, 4> t;
    // 0 stone: mossy brick
    t[0].wall = Mix{{"stone_bricks", 0.52}, {"mossy_stone_bricks", 0.22}, {"cracked_stone_bricks", 0.14}, {"cobblestone", 0.07}, {"mossy_cobblestone", 0.05}};
    t[0].floor = Mix{{"stone_bricks", 0.38}, {"cobblestone", 0.30}, {"mossy_cobblestone", 0.14}, {"andesite", 0.12}, {"cracked_stone_bricks", 0.06}};
    t[0].ceil = Mix{{"stone_bricks", 0.6}, {"cobblestone", 0.3}, {"mossy_stone_bricks", 0.1}};
    t[0].post = "stone_bricks"; t[0].chisel = "chiseled_stone_bricks"; t[0].slab = "stone_brick_slab"; t[0].stairs = "stone_brick_stairs";
    t[0].pillar = "polished_andesite"; t[0].pal = PAL_MOSSY; t[0].mobs = {"skeleton", "ghoul", "skeleton"};
    // 1 desert: sandstone
    t[1].wall = Mix{{"sandstone", 0.46}, {"cut_sandstone", 0.30}, {"smooth_sandstone", 0.16}, {"desert_sandstone_bricks", 0.08}};
    t[1].floor = Mix{{"smooth_sandstone", 0.5}, {"sandstone", 0.3}, {"cut_sandstone", 0.2}};
    t[1].ceil = Mix{{"sandstone", 0.7}, {"smooth_sandstone", 0.3}};
    t[1].post = "cut_sandstone"; t[1].chisel = "chiseled_sandstone"; t[1].slab = "sandstone_slab"; t[1].stairs = "sandstone_stairs";
    t[1].pillar = "cut_sandstone"; t[1].pal = PAL_SAND; t[1].mobs = {"husk", "skeleton", "husk"};
    // 2 cold: permafrost
    t[2].wall = Mix{{"permafrost_bricks", 0.6}, {"cobbled_permafrost", 0.2}, {"permafrost", 0.12}, {"packed_ice", 0.08}};
    t[2].floor = Mix{{"cobbled_permafrost", 0.5}, {"permafrost_bricks", 0.35}, {"permafrost", 0.15}};
    t[2].ceil = Mix{{"permafrost_bricks", 0.6}, {"permafrost", 0.4}};
    t[2].post = "permafrost_bricks"; t[2].chisel = PLK("blue_ice", "packed_ice"); t[2].slab = PLK("stone_brick_slab", "smooth_stone_slab"); t[2].stairs = "stone_brick_stairs";
    t[2].pillar = "packed_ice"; t[2].pal = PAL_ICE; t[2].torch = PLK("soul_torch", "torch"); t[2].hang = PLK("soul_lantern", "lantern"); t[2].mobs = {"stray", "stray", "skeleton"};
    // 3 the deep stone: the lowest level of a stone labyrinth, cut in slate
    t[3] = t[0];
    t[3].wall = Mix{{"slate_bricks", 0.6}, {"cracked_slate_bricks", 0.2}, {"polished_slate", 0.1}, {"tuff", 0.1}};
    t[3].floor = Mix{{"polished_slate", 0.4}, {"slate_bricks", 0.3}, {"tuff", 0.2}, {"slate", 0.1}};
    t[3].ceil = Mix{{"slate_bricks", 0.6}, {"slate", 0.4}};
    if (!t[3].wall.parts.empty()) {
      t[3].post = PLK("slate_bricks", "stone_bricks"); t[3].chisel = PLK("polished_slate", "chiseled_stone_bricks");
      t[3].slab = PLK("slate_brick_slab", "stone_brick_slab"); t[3].stairs = PLK("slate_brick_stairs", "stone_brick_stairs");
      t[3].pillar = PLK("polished_slate", "polished_andesite"); t[3].pal = PAL_SLATE;
    } else t[3].wall = t[0].wall;
    if (t[3].floor.parts.empty()) t[3].floor = t[0].floor;
    if (t[3].ceil.parts.empty()) t[3].ceil = t[0].ceil;
    return t;
  }();
  return T[theme == 0 && deepest ? 3 : theme];
}

// ---- the plan --------------------------------------------------------------------------------------------------------
struct Planner {
  Laby& M; Mulberry32& rnd;
  int ri(int n) { return n <= 0 ? 0 : jsFloor(rnd() * n); }
  bool freeBox(int l, int i0, int j0, int i1, int j1, bool mazeOk = false) const {
    for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) {
      if (!M.inGrid(i, j)) return false;
      const u8 c = M.lv[l].cell[M.id(i, j)];
      if (c != FREE && !(mazeOk && c == C_MAZE)) return false;
    }
    return true;
  }
  int addRoom(u8 kind, int l, int i0, int j0, int i1, int j1, int rot = 0) {
    const int r = (int)M.rooms.size();
    M.rooms.push_back({kind, l, i0, j0, i1, j1, rot, (u32)hash32(i0 * 131 + l, j0, kind, (i32)(u32)(rnd() * 4294967296.0))});
    for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) { M.lv[l].cell[M.id(i, j)] = kind == RK_STAIR ? C_STAIR : C_ROOM; M.lv[l].room[M.id(i, j)] = (i16)r; }
    return r;
  }
  // a room with a ring of maze round it, so a door can go anywhere and rooms never shut a corner off
  bool placeRoom(u8 kind, int l, int w, int tries = 40) {
    for (int t = 0; t < tries; t++) {
      const int i0 = 1 + ri(M.N - w - 1), j0 = 1 + ri(M.N - w - 1);
      if (!freeBox(l, i0 - 1, j0 - 1, i0 + w, j0 + w, true) || !freeBox(l, i0, j0, i0 + w - 1, j0 + w - 1)) continue;
      addRoom(kind, l, i0, j0, i0 + w - 1, j0 + w - 1, ri(4));
      return true;
    }
    return false;
  }
  // a stair from level l (above) down to l + 1: its head cell A stays maze on both, its body B is the stair
  bool placeStair(int l) {
    for (int t = 0; t < 80; t++) {
      const int i = 1 + ri(M.N - 2), j = 1 + ri(M.N - 2), d = ri(4);
      const int bi = i + DIRX[d], bj = j + DIRZ[d];
      if (bi < 1 || bj < 1 || bi > M.N - 2 || bj > M.N - 2) continue;
      bool ok = true;
      for (int k = l; k <= l + 1 && ok; k++) {
        if (M.lv[k].cell[M.id(i, j)] != FREE || M.lv[k].cell[M.id(bi, bj)] != FREE) ok = false;
        // nothing but open maze round both cells (no room against the stair's back)
        for (int dj = -1; dj <= 1 && ok; dj++) for (int di = -1; di <= 1 && ok; di++) {
          for (auto [ci, cj] : {std::pair{i + di, j + dj}, std::pair{bi + di, bj + dj}}) {
            const u8 c = M.cell(k, ci, cj);
            if (c == C_ROOM || c == C_STAIR || M.lv[k].feat[M.id(std::clamp(ci, 0, M.N - 1), std::clamp(cj, 0, M.N - 1))] == F_STAIRHEAD) ok = false;
          }
        }
      }
      if (!ok) continue;
      const int r = (int)M.rooms.size();
      M.rooms.push_back({RK_STAIR, l + 1, bi, bj, i, j, d, 0});   // (i1, j1 hold the head cell)
      for (int k = l; k <= l + 1; k++) {
        M.lv[k].cell[M.id(bi, bj)] = C_STAIR; M.lv[k].room[M.id(bi, bj)] = (i16)r;
        M.lv[k].cell[M.id(i, j)] = C_MAZE; M.lv[k].feat[M.id(i, j)] = F_STAIRHEAD;
      }
      return true;
    }
    return false;
  }
  void walk(int l) {
    LLevel& V = M.lv[l];
    const int N = M.N;
    for (auto& c : V.cell) if (c == FREE) c = C_MAZE;
    std::vector<u8> seen(N * N, 0);
    std::vector<int> stack;
    auto carveFrom = [&](int start) {
      seen[start] = 1; stack.push_back(start);
      while (!stack.empty()) {
        const int c = stack.back(), i = c % N, j = c / N;
        int opts[4], n = 0;
        for (int d = 0; d < 4; d++) {
          const int ni = i + DIRX[d], nj = j + DIRZ[d];
          if (M.inGrid(ni, nj) && V.cell[M.id(ni, nj)] == C_MAZE && !seen[M.id(ni, nj)]) opts[n++] = d;
        }
        if (!n) { stack.pop_back(); continue; }
        const int d = opts[ri(n)];
        M.setEdge(l, i, j, d, E_OPEN);
        const int nc = M.id(i + DIRX[d], j + DIRZ[d]);
        seen[nc] = 1; stack.push_back(nc);
      }
    };
    int first = -1;
    for (int c = 0; c < N * N && first < 0; c++) if (V.cell[c] == C_MAZE) first = c;
    if (first < 0) return;
    carveFrom(first);
    // any pocket the walk could not reach is joined to what it did (rooms never wall one off whole, but be sure)
    for (bool again = true; again;) {
      again = false;
      for (int c = 0; c < N * N; c++) {
        if (V.cell[c] != C_MAZE || seen[c]) continue;
        const int i = c % N, j = c / N;
        for (int d = 0; d < 4; d++) {
          const int ni = i + DIRX[d], nj = j + DIRZ[d];
          if (!M.inGrid(ni, nj) || V.cell[M.id(ni, nj)] != C_MAZE || !seen[M.id(ni, nj)]) continue;
          M.setEdge(l, i, j, d, E_OPEN); carveFrom(c); again = true; break;
        }
      }
    }
    for (int c = 0; c < N * N; c++) if (V.cell[c] == C_MAZE && !seen[c]) V.cell[c] = C_VOID;
  }
  // doors: a room's rim edges onto the maze; `want` of them opened, on different sides where it can
  void doors(int r, int l, int want, u8 how, int barSide = -1) {
    const LRoom R = M.rooms[r];
    struct Rim { int i, j, d; };
    std::vector<Rim> rim;
    for (int j = R.j0; j <= R.j1; j++) for (int i = R.i0; i <= R.i1; i++) for (int d = 0; d < 4; d++) {
      const int ni = i + DIRX[d], nj = j + DIRZ[d];
      if (M.room(l, ni, nj) == r || M.cell(l, ni, nj) != C_MAZE) continue;
      if (d == barSide) continue;
      rim.push_back({i, j, d});
    }
    u32 used = 0;
    for (int n = 0; n < want && !rim.empty(); n++) {
      int pick = -1;
      for (int t = 0; t < 12 && pick < 0; t++) { const int k = ri((int)rim.size()); if (!(used & (1u << rim[k].d)) || t >= 8) pick = k; }
      if (pick < 0) pick = ri((int)rim.size());
      M.setEdge(l, rim[pick].i, rim[pick].j, rim[pick].d, how);
      used |= 1u << rim[pick].d;
      rim.erase(rim.begin() + pick);
    }
  }
};

bool labyPlan(const TerrainQuery& t, int x, int z, Mulberry32& rnd, StructurePlan& S) {
  const TerrainColumn c = t.terrainColumn(x, z);
  if (!sLandy(c)) return false;
  auto e = std::make_shared<Laby>(); Laby& M = *e;
  M.N = 21 + 2 * jsFloor(rnd() * 4);                 // 21, 23, 25 or 27 cells a side: 85 to 109 blocks
  const int size = M.N * CP + 1;
  M.ox = x - size / 2; M.oz = z - size / 2;
  const Land land = sLand(t, M.ox, M.oz, M.ox + size - 1, M.oz + size - 1);
  // the top level's roof stays five under the lowest land over it; three levels where the rock is deep enough
  const int roofMax = land.lo - 5;
  M.L = roofMax - (3 * LH - 1) >= 10 ? 3 : 2;
  M.yTop = roofMax - (LH - 1);
  if (M.yTop - (M.L - 1) * LH < 10) return false;
  // the stone is the land's
  OwColumn oc; oc.h = c.jsY; oc.temp = c.temp; oc.humid = c.humid; oc.landBiome = c.landBiome;
  if (c.biome >= 0 && c.biome < BIOME_COUNT) oc.biome = (u8)c.biome;
  const LandVariant bv = landVariant(oc);
  M.theme = c.biome == BIOME_DESERT ? 1 : (c.biome == BIOME_TAIGA || bv == BV_GLACIER || (bv == BV_TUNDRA && c.temp < -0.38)) ? 2 : 0;
  if (M.theme == 2 && !hasBlock("permafrost_bricks")) M.theme = 0;
  M.lv.resize(M.L);
  for (auto& V : M.lv) { V.cell.assign(M.N * M.N, FREE); V.feat.assign(M.N * M.N, F_NONE); V.east.assign(M.N * M.N, E_WALL); V.south.assign(M.N * M.N, E_WALL); V.room.assign(M.N * M.N, -1); }
  Planner P{M, rnd};
  // the Heart: the middle of the lowest level, and the same cells of the level above (its upper half)
  const int mid = M.N / 2, bot = M.L - 1;
  const int heart = P.addRoom(RK_HEART, bot, mid - 2, mid - 2, mid + 2, mid + 2);
  for (int j = mid - 2; j <= mid + 2; j++) for (int i = mid - 2; i <= mid + 2; i++) { M.lv[bot - 1].cell[M.id(i, j)] = C_ROOM; M.lv[bot - 1].room[M.id(i, j)] = (i16)heart; }
  // the Gate: near the rim (a long way from the Heart), on the driest, most level ground of a few tries
  int gate = -1;
  {
    int best = 1 << 30, bi = -1, bj = -1, bg = 0;
    for (int n = 0; n < 16; n++) {
      const int side = P.ri(4), along = 1 + P.ri(M.N - 4), in = 1 + P.ri(3);
      const int i0 = side == 1 ? M.N - 2 - in - 1 : side == 3 ? in : along, j0 = side == 0 ? in : side == 2 ? M.N - 2 - in - 1 : along;
      if (!P.freeBox(0, i0 - 1, j0 - 1, i0 + 2, j0 + 2)) continue;
      const int gx = M.ox + i0 * CP + 4, gz = M.oz + j0 * CP + 4;
      int lo = 999, hi = -1; bool wet = false;
      for (int dz = -5; dz <= 5; dz += 5) for (int dx = -5; dx <= 5; dx += 5) {
        const TerrainColumn q = t.terrainColumn(gx + dx, gz + dz);
        lo = std::min(lo, q.y); hi = std::max(hi, q.y);
        if (q.water >= 0 || q.river || !sLandy(q)) wet = true;
      }
      if (wet) continue;
      const int g = t.terrainColumn(gx, gz).y;
      const int score = (hi - lo) * 4 + std::max(0, g - M.yTop - 30);
      if (score < best) { best = score; bi = i0; bj = j0; bg = g; }
    }
    if (bi < 0) return false;                       // no dry ground for the way in: not here
    gate = P.addRoom(RK_GATE, 0, bi, bj, bi + 1, bj + 1);
    M.gateG = bg;
    if (M.gateG < M.yTop + LH + 2) return false;
  }
  // stairs between each pair of levels, the Drop and its pool
  for (int l = 0; l + 1 < M.L; l++) {
    const int want = M.N >= 25 ? 3 : 2; int got = 0;
    for (int n = 0; n < want; n++) got += P.placeStair(l);
    if (!got) return false;
  }
  for (int t2 = 0; t2 < 40; t2++) {
    const int i0 = 2 + P.ri(M.N - 5), j0 = 2 + P.ri(M.N - 5);
    if (!P.freeBox(0, i0 - 1, j0 - 1, i0 + 2, j0 + 2, true) || !P.freeBox(1, i0 - 1, j0 - 1, i0 + 2, j0 + 2, true)) continue;
    if (!P.freeBox(0, i0, j0, i0 + 1, j0 + 1) || !P.freeBox(1, i0, j0, i0 + 1, j0 + 1)) continue;
    P.addRoom(RK_DROP, 0, i0, j0, i0 + 1, j0 + 1); P.addRoom(RK_POOL, 1, i0, j0, i0 + 1, j0 + 1);
    break;
  }
  // rooms: each level its share, every kind before a second of one
  static const u8 BAG[] = {RK_GALLERY, RK_LIBRARY, RK_CISTERN, RK_OSSUARY, RK_FIRE, RK_ARMOURY, RK_GARDEN, RK_BARRACKS, RK_SPIKES, RK_SHRINE, RK_STORE};
  int bagAt = P.ri(11);
  for (int l = 0; l < M.L; l++) {
    const int want = M.N * M.N / 70 + P.ri(3);
    for (int n = 0; n < want; n++) {
      const u8 k = BAG[bagAt++ % 11];
      P.placeRoom(k, l, k == RK_GALLERY || k == RK_CISTERN || k == RK_GARDEN ? 3 : 2);
    }
  }
  for (int l = 0; l < M.L; l++) P.walk(l);
  // doors
  for (int r = 0; r < (int)M.rooms.size(); r++) {
    const LRoom& R = M.rooms[r];
    switch (R.kind) {
      case RK_STAIR: break;                                      // (the stair cuts its own way through the wall)
      case RK_HEART: {
        M.hoardSide = P.ri(4);
        P.doors(r, bot, 2, E_ARCH, M.hoardSide);
        // the level above looks down through barred windows, one a cell
        for (int j = R.j0; j <= R.j1; j++) for (int i = R.i0; i <= R.i1; i++) for (int d = 0; d < 4; d++)
          if (M.room(bot - 1, i + DIRX[d], j + DIRZ[d]) != r && M.cell(bot - 1, i + DIRX[d], j + DIRZ[d]) == C_MAZE) M.setEdge(bot - 1, i, j, d, E_BARS);
        break;
      }
      case RK_GATE: P.doors(r, 0, 2, E_DOOR, 0); break;          // (the first flight runs along its north wall)
      case RK_GALLERY: case RK_CISTERN: case RK_GARDEN: P.doors(r, R.lv, 2 + (rnd() < 0.5), E_DOOR); break;
      default: P.doors(r, R.lv, 1 + (rnd() < 0.45), E_DOOR); break;
    }
  }
  // braid: some dead ends open into loops; what is left of them holds something
  json spawners = json::array();
  const LTheme& th = themeOf(M.theme, false);
  for (int l = 0; l < M.L; l++) {
    LLevel& V = M.lv[l];
    for (int j = 0; j < M.N; j++) for (int i = 0; i < M.N; i++) {
      const int c = M.id(i, j);
      if (V.cell[c] != C_MAZE || V.feat[c] == F_STAIRHEAD || M.openings(l, i, j) != 1) continue;
      if (rnd() < 0.36) {
        int opts[4], n = 0;
        for (int d = 0; d < 4; d++) if (M.edge(l, i, j, d) == E_WALL && M.cell(l, i + DIRX[d], j + DIRZ[d]) == C_MAZE && V.feat[M.id(i + DIRX[d], j + DIRZ[d])] == F_NONE) opts[n++] = d;
        if (n) { M.setEdge(l, i, j, opts[P.ri(n)], E_OPEN); continue; }
      }
      const double r = rnd();
      const u8 f = r < 0.28 ? F_LOOT : r < 0.46 ? F_CACHE : r < 0.60 ? F_GUARD : r < 0.70 ? F_TRAP : r < 0.80 ? F_SHRINE : r < 0.88 ? F_GRAVE : F_COLLAPSE;
      V.feat[c] = f;
      if (f == F_GUARD) spawners.push_back(mobAt(M.cx(i), M.fy(l) + 1, M.cz(j), th.mobs[(size_t)(i * 7 + j * 3 + l) % th.mobs.size()].c_str()));
    }
  }
  for (const LRoom& R : M.rooms) if (R.kind == RK_OSSUARY || R.kind == RK_BARRACKS)
    spawners.push_back(mobAt(M.ox + (R.i0 + R.i1 + 1) * CP / 2, M.fy(R.lv) + 1, M.oz + (R.j0 + R.j1 + 1) * CP / 2, th.mobs[(size_t)(R.i0 + R.j0) % th.mobs.size()].c_str()));
  M.hx = M.cx(mid); M.hz = M.cz(mid); M.hy = M.fy(bot);
  S.x0 = M.ox - 2; S.z0 = M.oz - 2; S.x1 = M.ox + size + 1; S.z1 = M.oz + size + 1; S.cx = x; S.cz = z;
  S.y = M.fy(bot); S.hashDy = 0;
  S.name = "The Labyrinth";
  const LRoom& G = M.rooms[gate];
  S.data = {{"gen", 28}, {"levels", M.L}, {"cells", M.N}, {"top", M.yTop},
            {"gate", jat(M.ox + G.i0 * CP + 4, M.gateG, M.oz + G.j0 * CP + 4)},
            {"heart", jat(M.hx, M.hy + 1, M.hz)},
            {"boss", {{"at", jat(M.hx, M.hy + 1, M.hz)}, {"type", "minotaur"},
                      {"box", {M.hx - 8, M.hy + 1, M.hz - 8, M.hx + 8, M.hy + 9, M.hz + 8}}}},
            {"spawners", spawners}};
  S.ext = e;
  return true;
}

// ---- the build -------------------------------------------------------------------------------------------------------
struct Draw {
  SP& P; const Laby& M; const StructurePlan& S;
  i32 seed() const { return (i32)S.seed; }
  const LTheme& th(int l) const { return themeOf(M.theme, l == M.L - 1 && M.L >= 3); }
  void wall(int l, int x, int y, int z) { P.put(x, y, z, th(l).wall.at(x, y, z, seed())); }
  void floor(int l, int x, int y, int z) { P.put(x, y, z, th(l).floor.at(x, y, z, seed() ^ 0x77)); }
  void ceil(int l, int x, int y, int z) { P.put(x, y, z, th(l).ceil.at(x, y, z, seed() ^ 0x99)); }
  double h(int a, int b, int c, int s) const { return posHashF(a * 31 + s, b, c, seed() ^ (s * 7919)); }
  void air(int x, int y0, int y1, int z) { for (int y = y0; y <= y1; y++) P.put(x, y, z, "air"); }
  int chest(int x, int y, int z, int f, const char* kind, int depth) {
    const int i = P.chest(x, y, z, f, kind);
    kit::richer(P, i, kind, depth, hash32(x, y, z, seed()));
    return i;
  }

  // the cells, walls and posts of every level over one column
  void column(int x, int z) {
    const int lx = x - M.ox, lz = z - M.oz, size = M.N * CP;
    if (lx < 0 || lz < 0 || lx > size || lz > size) return;
    const int mi = lx % CP, mj = lz % CP, i = lx / CP, j = lz / CP;
    for (int l = 0; l < M.L; l++) {
      const int fy = M.fy(l);
      auto open = [&] { floor(l, x, fy, z); air(x, fy + 1, fy + 4, z); ceil(l, x, fy + 5, z); };
      auto solid = [&] { floor(l, x, fy, z); for (int y = fy + 1; y <= fy + 4; y++) wall(l, x, y, z); ceil(l, x, fy + 5, z); };
      if (mi && mj) { if (M.cell(l, i, j) != C_VOID) open(); continue; }
      if (!mi && !mj) {
        // a post where four cells meet: open inside a room, else a pillar with a carved band
        const u8 a = M.cell(l, i - 1, j - 1), b = M.cell(l, i, j - 1), c = M.cell(l, i - 1, j), d = M.cell(l, i, j);
        if (!a && !b && !c && !d) continue;
        const int r = M.room(l, i, j);
        if (r >= 0 && M.room(l, i - 1, j - 1) == r && M.room(l, i, j - 1) == r && M.room(l, i - 1, j) == r) { open(); continue; }
        floor(l, x, fy, z);
        for (int y = fy + 1; y <= fy + 4; y++) P.put(x, y, z, y == fy + 3 && h(x, l, z, 3) < 0.55 ? th(l).chisel : th(l).post);
        ceil(l, x, fy + 5, z);
        continue;
      }
      // a wall line between two cells: (ai, aj) and the next one east or south of it
      const int ai = mi ? i : i - 1, aj = mi ? j - 1 : j, d = mi ? 2 : 1, t = mi ? mi : mj;
      const u8 a = M.cell(l, ai, aj), b = M.cell(l, ai + DIRX[d], aj + DIRZ[d]);
      if (!a && !b) continue;
      const u8 e = M.inGrid(ai, aj) ? M.edge(l, ai, aj, d) : (u8)E_WALL;
      switch (e) {
        case E_OPEN: open(); break;
        case E_DOOR:
          if (t == 2) { floor(l, x, fy, z); air(x, fy + 1, fy + 3, z); wall(l, x, fy + 4, z); ceil(l, x, fy + 5, z); }
          else solid();
          break;
        case E_ARCH:
          open();
          if (t != 2) P.put(x, fy + 4, z, th(l).stairs, (u8)(4 | (mi ? (t == 1 ? 3 : 1) : (t == 1 ? 0 : 2))));   // the arch's shoulders
          break;
        case E_BARS:
          solid();
          if (t == 2) { P.put(x, fy + 2, z, "iron_bars"); P.put(x, fy + 3, z, "iron_bars"); }
          break;
        default: solid(); break;
      }
    }
  }

  // what a plain maze cell carries: a torch here and there, a lantern over a crossing, webs, a trap, a dead end's find
  void mazeCell(int l, int i, int j) {
    const int cx = M.cx(i), cz = M.cz(j), fy = M.fy(l);
    if (!touches(P, cx - 1, cz - 1, cx + 1, cz + 1)) return;
    const LTheme& T = th(l);
    const u8 f = M.lv[l].feat[M.id(i, j)];
    const int nOpen = M.openings(l, i, j);
    if (f >= F_LOOT) { feature(l, i, j, f); return; }
    if (nOpen >= 3 && h(i, l, j, 11) < 0.5) P.put(cx, fy + 4, cz, T.hang, 1);
    else if (h(i, l, j, 12) < 0.13) {
      const int d0 = (int)(h(i, l, j, 13) * 4);
      for (int k = 0; k < 4; k++) {
        const int d = (d0 + k) & 3;
        if (M.edge(l, i, j, d) != E_WALL) continue;
        P.put(cx + DIRX[d], fy + 3, cz + DIRZ[d], T.torch, TORCH_ON[d]);
        break;
      }
    }
    // webs in the high corners, more of them the deeper it goes
    for (int k = 0; k < 4; k++) if (h(i * 4 + k, l, j, 14) < 0.05 + 0.03 * l) P.put(cx + (k & 1 ? 1 : -1), fy + 4, cz + (k & 2 ? 1 : -1), "cobweb");
    // an arrow trap under a plate, now and then, in the open floor of a passage (never at a stair's head)
    if (f == F_NONE && nOpen == 2 && h(i, l, j, 15) < 0.035 && hasBlock("dispenser") && hasBlock("stone_pressure_plate")) {
      const int k = P.put(cx, fy, cz, "dispenser", 1);
      if (k >= 0) {
        json items = json::array(); for (int s = 0; s < 9; s++) items.push_back(nullptr);
        Mulberry32 r(hash32(cx, fy, cz, seed()));
        for (int n = 0; n < 2; n++) items[jsFloor(r() * 9)] = ItemStack("arrow", 4 + jsFloor(r() * 4)).toJson();
        P.setEntity(k, json{{"type", "dispenser"}, {"items", items}});
      }
      P.put(cx, fy + 1, cz, "stone_pressure_plate");
    } else if (M.theme == 0 && h(i, l, j, 16) < 0.10 && hasBlock("moss_carpet"))
      P.put(cx + (int)(h(i, l, j, 17) * 3) - 1, fy + 1, cz + (int)(h(i, l, j, 18) * 3) - 1, "moss_carpet");
  }

  // a dead end's find. `od` the one way in; things stand against the wall opposite
  void feature(int l, int i, int j, u8 f) {
    const int cx = M.cx(i), cz = M.cz(j), fy = M.fy(l), y = fy + 1;
    const LTheme& T = th(l);
    int od = 0; for (int d = 0; d < 4; d++) { const u8 e = M.edge(l, i, j, d); if (e != E_WALL && e != E_BARS) { od = d; break; } }
    const int bd = (od + 2) & 3, sx = DIRX[(bd + 1) & 3], sz = DIRZ[(bd + 1) & 3];
    const int bx = cx + DIRX[bd], bz = cz + DIRZ[bd];
    const char* pot = hasBlock("decorated_pot") ? "decorated_pot" : "barrel";
    switch (f) {
      case F_LOOT:
        chest(bx, y, bz, od, "maze", l);
        P.put(bx + sx, y, bz + sz, pot); P.put(bx - sx, y, bz - sz, pot);
        P.put(bx, fy + 3, bz, T.torch, TORCH_ON[bd]);
        break;
      case F_CACHE:
        kit::richer(P, P.barrel(bx, y, bz, od, "maze"), "maze", l, hash32(bx, y, bz, seed()));
        P.put(bx + sx, y, bz + sz, "bone_block"); P.put(bx - sx, fy + 4, bz - sz, "cobweb"); P.put(bx + sx, fy + 4, bz + sz, "cobweb");
        if (h(i, l, j, 21) < 0.5) P.put(bx - sx, y, bz - sz, pot);
        break;
      case F_SHRINE:
        P.lectern(bx, y, bz, od);
        for (int s : {-1, 1}) { P.put(bx + sx * s, y, bz + sz * s, T.chisel); P.put(bx + sx * s, y + 1, bz + sz * s, "candle", (u8)(4 | (int)(h(i + s, l, j, 22) * 3))); }
        break;
      case F_GUARD:
        P.spawner(cx, y, cz, T.mobs[(size_t)(i * 7 + j * 3 + l) % T.mobs.size()]);
        chest(bx, y, bz, od, "maze", l + 1);
        for (int s : {-1, 1}) P.put(bx + sx * s, fy + 4, bz + sz * s, "cobweb");
        break;
      case F_GRAVE:
        P.put(bx, y, bz, hasBlock("grave") ? "grave" : "bone_block", (u8)od);
        P.put(bx + sx, y, bz + sz, "bone_block"); P.put(bx - sx, y, bz - sz, pot);
        P.put(bx, fy + 3, bz, PLK("soul_torch", "torch"), TORCH_ON[bd]);
        break;
      case F_TRAP: {
        chest(bx, y, bz, od, "maze", l + 1);
        if (hasBlock("dispenser") && hasBlock("stone_pressure_plate")) {
          const int k = P.put(cx, fy, cz, "dispenser", 1);
          if (k >= 0) {
            json items = json::array(); for (int s = 0; s < 9; s++) items.push_back(nullptr);
            Mulberry32 r(hash32(cx, fy, cz, seed()));
            for (int n = 0; n < 3; n++) items[jsFloor(r() * 9)] = ItemStack("arrow", 5 + jsFloor(r() * 4)).toJson();
            P.setEntity(k, json{{"type", "dispenser"}, {"items", items}});
          }
          P.put(cx, y, cz, "stone_pressure_plate");
        }
        P.put(bx, fy + 3, bz, T.torch, TORCH_ON[bd]);
        break;
      }
      case F_COLLAPSE: {
        // the roof came down on the back of it: a heap of stone, something still under it
        kit::richer(P, P.barrel(bx, y, bz, od, "maze"), "maze", l, hash32(bx, y, bz, seed()));
        for (int s : {-1, 1}) {
          const int hh = 1 + (int)(h(i + s, l, j, 23) * 3);
          for (int k = 0; k < hh; k++) P.put(bx + sx * s, y + k, bz + sz * s, h(i + s, l + k, j, 24) < 0.4 ? "gravel" : "cobblestone");
          if (h(i - s, l, j, 25) < 0.6) P.put(cx + sx * s, y, cz + sz * s, "cobblestone");
        }
        P.put(bx, y + 1, bz, "cobblestone"); if (h(i, l, j, 26) < 0.5) P.put(bx, y + 2, bz, "gravel");
        break;
      }
      default: break;
    }
  }

  // a stair between two levels (kit::Frame: u from the wall line into the body, v across; lane 0 climbs, lane 2 returns)
  void stair(const LRoom& R) {
    const int d = R.rot, Y0 = M.fy(R.lv);          // the lower level's floor
    const int l = R.lv;
    kit::Frame F{M.cx(R.i1) + DIRX[d] * 2 - DIRX[(d + 1) & 3], M.cz(R.j1) + DIRZ[d] * 2 - DIRZ[(d + 1) & 3], d};
    if (!touches(P, F.x(0, 0), F.z(0, 0), F.x(3, 2), F.z(3, 2))) return;
    const LTheme& T = th(l);
    auto blk = [&](int u, int v, int y) { wall(l, F.x(u, v), y, F.z(u, v)); };
    // the body: open from the lower floor to the upper ceiling
    for (int u = 1; u <= 3; u++) for (int v = 0; v <= 2; v++) air(F.x(u, v), Y0 + 1, Y0 + 10, F.z(u, v));
    // the lower flight (lane 0), through the wall line
    air(F.x(0, 0), Y0 + 1, Y0 + 4, F.z(0, 0));
    for (int u = 0; u <= 2; u++) {
      for (int y = Y0 + 1; y <= Y0 + u; y++) blk(u, 0, y);
      P.put(F.x(u, 0), Y0 + 1 + u, F.z(u, 0), T.stairs, (u8)F.fwd());
    }
    for (int v = 0; v <= 2; v++) for (int y = Y0 + 1; y <= Y0 + 3; y++) blk(3, v, y);   // the landing
    // the upper flight (lane 2), back through the wall line into the level above
    air(F.x(0, 2), Y0 + 7, Y0 + 10, F.z(0, 2));
    for (int u = 2; u >= 0; u--) {
      for (int y = Y0 + 1; y <= Y0 + 5 - u; y++) blk(u, 2, y);
      P.put(F.x(u, 2), Y0 + 6 - u, F.z(u, 2), T.stairs, (u8)F.back());
    }
    // the spine between the flights, a rail on it
    for (int u = 0; u <= 2; u++) {
      for (int y = Y0 + 1; y <= Y0 + 6; y++) blk(u, 1, y);
      if (u) P.put(F.x(u, 1), Y0 + 7, F.z(u, 1), PLK("iron_bars", "cobblestone_wall"));
    }
    P.put(F.x(3, 1), Y0 + 7, F.z(3, 1), T.torch, TORCH_ON[F.fwd()]);
    P.put(F.x(2, 1), Y0 + 10, F.z(2, 1), T.hang, 1);
  }

  // the Gate: the well, the stair round its walls, the gatehouse over it
  void gate(const LRoom& R) {
    const int x0 = M.ox + R.i0 * CP + 1, z0 = M.oz + R.j0 * CP + 1, fy = M.fy(0), G = M.gateG;
    if (!touches(P, x0 - 4, z0 - 4, x0 + 10, z0 + 10)) return;
    const LTheme& T = th(0);
    // the shaft: walls from the maze's roof to the top of the gatehouse, open inside
    for (int dz = -1; dz <= 7; dz++) for (int dx = -1; dx <= 7; dx++) {
      const int x = x0 + dx, z = z0 + dz;
      if (!P.in(x, z)) continue;
      const bool rim = dx < 0 || dz < 0 || dx > 6 || dz > 6, corner = (dx < 0 || dx > 6) && (dz < 0 || dz > 6);
      if (!rim) { air(x, fy + 1, G + 4, z); continue; }
      for (int y = fy + 6; y <= G; y++) wall(0, x, y, z);
      // above the ground: corner piers, an arch in the middle of each side
      const int a = (dx < 0 || dx > 6) ? dz : dx;                      // along the side, 0..6
      const bool arch = !corner && a >= 2 && a <= 4;
      for (int y = G + 1; y <= G + 4; y++) {
        if (arch && y <= G + 3) { P.put(x, y, z, "air"); continue; }
        if (y == G + 4 && !corner && h(x, y, z, 31) < 0.12) { P.put(x, y, z, "air"); continue; }   // a stone gone from the top course
        P.put(x, y, z, corner && y == G + 3 ? T.chisel : T.wall.at(x, y, z, seed()));
      }
      if (arch && a != 3) P.put(x, G + 3, z, T.stairs, (u8)(4 | ((dx < 0 || dx > 6) ? (a == 2 ? 0 : 2) : (a == 2 ? 3 : 1))));
      if (corner) { P.put(x, G + 5, z, T.post); P.put(x, G + 6, z, T.slab); }
      else if (h(x, 0, z, 32) < 0.8) P.put(x, G + 5, z, a & 1 ? T.slab : T.post);
    }
    // the roof: a ring one deep inside the walls, the well open to the sky
    for (int dz = 0; dz <= 6; dz++) for (int dx = 0; dx <= 6; dx++) {
      if (dx > 0 && dx < 6 && dz > 0 && dz < 6) continue;
      if (h(x0 + dx, 1, z0 + dz, 33) < 0.1) continue;
      P.put(x0 + dx, G + 5, z0 + dz, T.slab);
    }
    // the stair: clockwise from the north-west corner, five steps a side and a landing on each corner
    auto ring = [&](int r, int& dx, int& dz, int& head) {
      r %= 24;
      if (r < 6) { dx = r; dz = 0; head = 1; } else if (r < 12) { dx = 6; dz = r - 6; head = 2; }
      else if (r < 18) { dx = 6 - (r - 12); dz = 6; head = 3; } else { dx = 0; dz = 6 - (r - 18); head = 0; }
    };
    int topY[24]; for (int& v : topY) v = -9999;
    const int rise = G - fy;
    for (int n = 1, y = fy + 1; y <= fy + rise; n++) {
      int dx, dz, head; ring(n, dx, dz, head);
      const int x = x0 + dx, z = z0 + dz;
      if (n % 6) {
        P.put(x, y, z, T.stairs, (u8)head);
        if (n > 1) wall(0, x, y - 1, z);
        topY[n % 24] = y; y++;
      } else {
        wall(0, x, y - 1, z); wall(0, x, y - 2, z);
        topY[n % 24] = y - 1;
      }
    }
    // the walk round the well at ground level, left open where the stair comes up through it
    for (int r = 0; r < 24; r++) {
      int dx, dz, head; ring(r, dx, dz, head);
      if (topY[r] == G) continue;
      if (topY[r] > -9999 && G - topY[r] < 4) continue;
      floor(0, x0 + dx, G, z0 + dz);
    }
    // the well's water at the bottom, lit from under
    for (int dz = 2; dz <= 4; dz++) for (int dx = 2; dx <= 4; dx++) {
      P.put(x0 + dx, fy - 1, z0 + dz, dx == 3 && dz == 3 && hasBlock("sea_lantern") ? std::string("sea_lantern") : T.post);
      P.put(x0 + dx, fy, z0 + dz, "water");
    }
    // lamps under the roof by each arch, a step out of each arch onto the land
    for (int d = 0; d < 4; d++) {
      const int mx = x0 + 3 + DIRX[d] * 3, mz = z0 + 3 + DIRZ[d] * 3;
      P.put(mx - DIRZ[d] * 2, G + 4, mz + DIRX[d] * 2, T.hang, 1);
      for (int o = 5; o <= 6; o++) for (int s = -1; s <= 1; s++) {
        const int x = x0 + 3 + DIRX[d] * o - DIRZ[d] * s, z = z0 + 3 + DIRZ[d] * o + DIRX[d] * s;
        if (!P.in(x, z)) continue;
        const int g = P.ground(x, z);
        if (g >= G + 1) air(x, G + 1, G + 3, z);          // cut into a bank
        else if (g < G) { for (int y = std::max(g + 1, G - 4); y < G; y++) wall(0, x, y, z); floor(0, x, G, z); }   // built out over a dip
      }
    }
  }

  // ---- rooms ----
  struct Box { int x0, z0, x1, z1, fy, cx, cz; };
  Box boxOf(const LRoom& R) const {
    Box b{M.ox + R.i0 * CP + 1, M.oz + R.j0 * CP + 1, M.ox + R.i1 * CP + 3, M.oz + R.j1 * CP + 3, M.fy(R.lv), 0, 0};
    b.cx = (b.x0 + b.x1) / 2; b.cz = (b.z0 + b.z1) / 2;
    return b;
  }
  // the grid posts inside a room, kept as pillars
  template <class F> void innerPosts(const LRoom& R, F f) {
    for (int j = R.j0 + 1; j <= R.j1; j++) for (int i = R.i0 + 1; i <= R.i1; i++) f(M.ox + i * CP, M.oz + j * CP);
  }
  void pillar(int l, int x, int z, int y0, int y1) {
    const LTheme& T = th(l);
    for (int y = y0; y <= y1; y++) P.put(x, y, z, y == y0 || y == y1 ? T.chisel : T.pillar);
  }
  void furnish(const LRoom& R, const char* kind) {
    const Box b = boxOf(R);
    const int depth = R.lv;
    furnishPlaced(P, b.cx, b.fy + 1, b.cz, (b.x1 - b.x0) / 2, (b.z1 - b.z0) / 2, 4, kind, R.seed, th(R.lv).pal, 1 + (R.seed >> 5) % 2,
                  [&](int x, int y, int z, const char*, bool) {
                    const int dx = b.cx - x, dz = b.cz - z;
                    chest(x, y, z, std::abs(dx) >= std::abs(dz) ? (dx >= 0 ? 1 : 3) : (dz >= 0 ? 2 : 0), "maze", depth);
                  });
  }
  void room(const LRoom& R) {
    const Box b = boxOf(R);
    if (!touches(P, b.x0 - 1, b.z0 - 1, b.x1 + 1, b.z1 + 1)) return;
    const int l = R.lv, fy = b.fy, y = fy + 1;
    const LTheme& T = th(l);
    const std::string& mob = T.mobs[(size_t)(R.i0 + R.j0) % T.mobs.size()];
    switch (R.kind) {
      case RK_GALLERY: {
        innerPosts(R, [&](int x, int z) { pillar(l, x, z, y, fy + 4); });
        for (int z = b.z0; z <= b.z1; z++) for (int x = b.x0; x <= b.x1; x++) if (((x - b.x0) + (z - b.z0)) % 2 == 0 && x != b.x0 && x != b.x1 && z != b.z0 && z != b.z1) P.put(x, fy, z, T.pillar);
        P.put(b.cx, fy, b.cz, T.chisel); P.put(b.cx, y, b.cz, PLK("brazier", "campfire"));
        for (int sx : {-1, 1}) for (int sz : {-1, 1}) {
          P.put(sx < 0 ? b.x0 : b.x1, y, sz < 0 ? b.z0 : b.z1, hasBlock("decorated_pot") ? "decorated_pot" : "barrel");
          P.put(b.cx + sx * 2, fy + 4, b.cz + sz * 2, T.hang, 1);
        }
        break;
      }
      case RK_CISTERN: {
        // a flooded hall: a walk round the rim, pillars standing in the water, stepping stones to an island
        for (int z = b.z0 + 1; z <= b.z1 - 1; z++) for (int x = b.x0 + 1; x <= b.x1 - 1; x++) {
          P.put(x, fy - 1, z, hasBlock("sea_lantern") && h(x, l, z, 41) < 0.06 ? std::string("sea_lantern") : T.post);
          P.put(x, fy, z, "water");
        }
        innerPosts(R, [&](int x, int z) { pillar(l, x, z, fy, fy + 4); });
        for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) floor(l, b.cx + dx, fy, b.cz + dz);
        const int d = R.rot;
        for (int k = 2; k <= 4; k += 2) P.put(b.cx + DIRX[d] * k, fy, b.cz + DIRZ[d] * k, T.slab, 1);
        chest(b.cx, y, b.cz, d, "maze", l + 1);
        P.put(b.cx, fy + 4, b.cz, T.hang, 1);
        break;
      }
      case RK_GARDEN: {
        // a hall the green has taken: moss, a pond, leaves, a soft light in the roof
        const bool sand = M.theme == 1, cold = M.theme == 2;
        for (int z = b.z0; z <= b.z1; z++) for (int x = b.x0; x <= b.x1; x++) {
          const double q = h(x, l, z, 42);
          if (std::abs(x - b.cx) <= 1 && std::abs(z - b.cz) <= 1) { P.put(x, fy - 1, z, sand ? "sandstone" : "clay"); P.put(x, fy, z, cold ? "ice" : "water"); continue; }
          if (q < 0.7) P.put(x, fy, z, sand ? "sand" : cold ? "snow_block" : "moss_block");
          if (sand) { if (q < 0.08) P.put(x, y, z, "dead_bush"); }
          else if (!cold) {
            if (q < 0.16 && hasBlock("moss_carpet")) P.put(x, y, z, "moss_carpet");
            else if (q > 0.93 && hasBlock("azalea")) P.put(x, y, z, q > 0.97 && hasBlock("flowering_azalea") ? "flowering_azalea" : "azalea");
          }
        }
        innerPosts(R, [&](int x, int z) {
          for (int yy = y; yy <= fy + 4; yy++) P.put(x, yy, z, sand ? "cut_sandstone" : cold ? "packed_ice" : (yy == fy + 4 ? "mossy_stone_bricks" : "mossy_cobblestone"));
          if (!sand && !cold && hasBlock("leaves")) for (int d = 0; d < 4; d++) if (h(x + d, l, z, 43) < 0.6) P.put(x + DIRX[d], fy + 4, z + DIRZ[d], "leaves");
        });
        for (int sx : {-1, 1}) for (int sz : {-1, 1}) P.put(b.cx + sx * 3, fy + 5, b.cz + sz * 3, PLK("shroomlight", "glowstone"));
        chest(b.x0 + (R.rot & 1 ? 0 : b.x1 - b.x0), y, b.z0 + (R.rot & 2 ? 0 : b.z1 - b.z0), R.rot & 1 ? 1 : 3, "maze", l);
        break;
      }
      case RK_FIRE: {
        // a fire hall: lava across the middle, one narrow bridge, the prize on the far side
        const bool ax = R.rot & 1;       // the channel runs along x (true) or z
        for (int a = 0; a <= 6; a++) for (int w = 2; w <= 4; w++) {
          const int x = ax ? b.x0 + a : b.x0 + w, z = ax ? b.z0 + w : b.z0 + a;
          P.put(x, fy - 1, z, PLK("magma_block", "obsidian"));
          if (a == 3) { P.put(x, fy, z, T.pillar); continue; }
          P.put(x, fy, z, "lava");
        }
        const int side = R.rot & 2 ? 1 : -1;
        const int px = ax ? b.cx : b.cx + side * 3, pz = ax ? b.cz + side * 3 : b.cz;
        chest(px, y, pz, ax ? (side > 0 ? 0 : 2) : (side > 0 ? 3 : 1), "maze", l + 1);
        for (int s : {-2, 2}) P.put(ax ? px + s : px, y, ax ? pz : pz + s, PLK("brazier", "campfire"));
        break;
      }
      case RK_SPIKES: {
        // a ring of spikes round a plinth; one gap in it
        const char* spike = hasBlock("spike_trap") ? "spike_trap" : "cobweb";
        for (int dz = -2; dz <= 2; dz++) for (int dx = -2; dx <= 2; dx++) {
          const int m = std::max(std::abs(dx), std::abs(dz));
          if (m == 2 && !(dx == DIRX[R.rot] * 2 && dz == DIRZ[R.rot] * 2)) P.put(b.cx + dx, y, b.cz + dz, spike);
          else if (m == 1 && h(b.cx + dx, l, b.cz + dz, 44) < 0.4) P.put(b.cx + dx, y, b.cz + dz, spike);
        }
        P.put(b.cx, y, b.cz, T.chisel);
        chest(b.cx, y + 1, b.cz, R.rot, "maze", l + 2);
        for (int sx : {-1, 1}) for (int sz : {-1, 1}) P.put(sx < 0 ? b.x0 : b.x1, fy + 3, sz < 0 ? b.z0 : b.z1, "cobweb");
        P.put(b.cx, fy + 4, b.cz, T.hang, 1);
        break;
      }
      case RK_DROP: {
        // a hole in the floor over the pool below, a kerb round it
        for (int dz = -2; dz <= 2; dz++) for (int dx = -2; dx <= 2; dx++) {
          const int m = std::max(std::abs(dx), std::abs(dz));
          if (m <= 1) { air(b.cx + dx, fy - 1, fy, b.cz + dz); continue; }
          if ((dx == 0 || dz == 0) && m == 2) continue;                    // a gap in the kerb on each side
          P.put(b.cx + dx, y, b.cz + dz, T.slab);
        }
        for (int sx : {-1, 1}) for (int sz : {-1, 1}) P.put(b.cx + sx * 3, fy + 3, b.cz + sz * 3, "cobweb");
        P.put(b.x0, fy + 3, b.cz, T.torch, TORCH_ON[3]); P.put(b.x1, fy + 3, b.cz, T.torch, TORCH_ON[1]);
        break;
      }
      case RK_POOL: {
        for (int dz = -2; dz <= 2; dz++) for (int dx = -2; dx <= 2; dx++) {
          P.put(b.cx + dx, fy - 1, b.cz + dz, dx == 0 && dz == 0 && hasBlock("sea_lantern") ? std::string("sea_lantern") : T.post);
          P.put(b.cx + dx, fy, b.cz + dz, "water");
          if (std::abs(dx) <= 1 && std::abs(dz) <= 1) P.put(b.cx + dx, fy + 5, b.cz + dz, "air");
        }
        P.put(b.x0, fy + 3, b.z0 + 1, T.torch, TORCH_ON[3]); P.put(b.x1, fy + 3, b.z1 - 1, T.torch, TORCH_ON[1]);
        break;
      }
      case RK_LIBRARY: furnish(R, "library"); break;
      case RK_ARMOURY: furnish(R, "armoury"); break;
      case RK_SHRINE: furnish(R, "shrine"); break;
      case RK_STORE: furnish(R, "store"); break;
      case RK_OSSUARY: furnish(R, "crypt"); P.spawner(b.cx, y, b.cz, mob); break;
      case RK_BARRACKS: furnish(R, "barracks"); P.spawner(b.cx, y, b.cz, mob); break;
      default: break;
    }
  }

  // the Heart: nineteen blocks square and ten high, the hoard on a dais against one wall
  void heart(const LRoom& R) {
    const Box b = boxOf(R);
    if (!touches(P, b.x0 - 1, b.z0 - 1, b.x1 + 1, b.z1 + 1)) return;
    const int l = R.lv, fy = b.fy, top = fy + 10;
    const LTheme& T = th(l);
    for (int z = b.z0; z <= b.z1; z++) for (int x = b.x0; x <= b.x1; x++) {
      if (!P.in(x, z)) continue;
      air(x, fy + 1, top, z);
      // the floor: a border, a chequer, a medallion in the middle
      const int dx = std::abs(x - b.cx), dz = std::abs(z - b.cz), m = std::max(dx, dz);
      if (m == 9 || m == 3) P.put(x, fy, z, T.chisel);
      else if (m < 3) P.put(x, fy, z, m == 0 ? PLK("gold_block", T.chisel) : T.pillar);
      else P.put(x, fy, z, (dx + dz) & 1 ? T.pillar : T.post);
    }
    // four great pillars with flared heads and feet, lamps on chains between them
    for (int sx : {-1, 1}) for (int sz : {-1, 1}) {
      const int px = b.cx + sx * 5, pz = b.cz + sz * 5;
      for (int yy = fy + 1; yy <= top; yy++) P.put(px, yy, pz, yy == fy + 1 || yy == top || yy == fy + 6 ? T.chisel : T.pillar);
      for (int d = 0; d < 4; d++) {
        P.put(px + DIRX[d], top, pz + DIRZ[d], T.stairs, (u8)(4 | ((d + 2) & 3)));
        P.put(px + DIRX[d], fy + 1, pz + DIRZ[d], T.stairs, (u8)((d + 2) & 3));
      }
      P.put(b.cx + sx * 8, fy + 1, b.cz + sz * 8, PLK("brazier", "campfire"));
    }
    for (int d = 0; d < 4; d++) {
      const int lx = b.cx + DIRX[d] * 5, lz = b.cz + DIRZ[d] * 5;
      const char* chain = hasBlock("chain") ? "chain" : "iron_bars";
      for (int yy = top; yy >= top - 2; yy--) P.put(lx, yy, lz, chain);
      P.put(lx, top - 3, lz, T.hang, 1);
    }
    // the hoard: a dais along one wall, steps up to it, three chests, fires at its ends, banners over it
    const int d = M.hoardSide;
    kit::Frame F{b.cx + DIRX[d] * 9, b.cz + DIRZ[d] * 9, (d + 2) & 3};   // u out from the wall, v along it
    for (int v = -5; v <= 5; v++) {
      for (int u = 0; u <= 2; u++) P.put(F.x(u, v), fy + 1, F.z(u, v), u == 2 ? T.post : T.pillar);
      P.put(F.x(3, v), fy + 1, F.z(3, v), T.stairs, (u8)d);
    }
    for (int v : {-2, 0, 2}) {
      const int i = chest(F.x(0, v), fy + 2, F.z(0, v), F.fwd(), "maze_heart", 1);
      if (v == 0 && i >= 0 && hasItem("golden_quiver"))
        if (json* be = P.entity(i)) if (be->contains("items") && (*be)["items"].is_array() && !(*be)["items"].empty()) (*be)["items"][0] = ItemStack("golden_quiver", 1).toJson();
    }
    for (int v : {-5, 5}) P.put(F.x(1, v), fy + 2, F.z(1, v), PLK("brazier", "campfire"));
    if (hasBlock("red_banner")) for (int v : {-3, -1, 1, 3}) {
      const u8 f = (u8)(((d + 2) & 3) | 8);
      P.put(F.x(0, v), fy + 6, F.z(0, v), "red_banner", f);
      P.put(F.x(0, v), fy + 5, F.z(0, v), "red_banner", (u8)(f | 4));
    }
    for (int v : {-4, 4}) P.put(F.x(0, v), fy + 4, F.z(0, v), T.torch, TORCH_ON[d]);
  }
};

void labyBuild(ChunkWriter& w, const StructurePlan& S) {
  SP P(w); const Laby& M = extOf<Laby>(S);
  Draw D{P, M, S};
  for (int z = P.bz; z < P.bz + 16; z++) for (int x = P.bx; x < P.bx + 16; x++) D.column(x, z);
  // the cells that reach into this chunk
  const int i0 = std::max(0, floordiv(P.bx - M.ox, CP) - 1), i1 = std::min(M.N - 1, floordiv(P.bx + 15 - M.ox, CP) + 1);
  const int j0 = std::max(0, floordiv(P.bz - M.oz, CP) - 1), j1 = std::min(M.N - 1, floordiv(P.bz + 15 - M.oz, CP) + 1);
  for (int l = 0; l < M.L; l++) for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++)
    if (M.lv[l].cell[M.id(i, j)] == C_MAZE) D.mazeCell(l, i, j);
  for (const LRoom& R : M.rooms) {
    switch (R.kind) {
      case RK_STAIR: D.stair(R); break;
      case RK_GATE: D.gate(R); break;
      case RK_HEART: D.heart(R); break;
      default: D.room(R); break;
    }
  }
}
} // namespace

bool labyrinthPlan28(const TerrainQuery& t, int x, int z, Mulberry32& rnd, StructurePlan& S) { return labyPlan(t, x, z, rnd, S); }
void labyrinthBuild28(ChunkWriter& w, const StructurePlan& S) { labyBuild(w, S); }
bool labyrinthIs28(const StructurePlan& S) { return S.data.is_object() && S.data.value("gen", 0) == 28 && S.data.contains("cells"); }
// trees stay off the gatehouse (and only there: the rest of it lies deep under the land)
bool labyrinthTreeOff(const StructurePlan& S, int x, int z) {
  if (!labyrinthIs28(S) || !S.data.contains("gate")) return false;
  const json& g = S.data["gate"];
  return std::abs(x - g[0].get<int>()) <= 8 && std::abs(z - g[2].get<int>()) <= 8;
}

// what a test may ask about a plan (tools/test_structures.cpp): the maze's shape, cell by cell
LabyrinthView labyrinthView(const StructurePlan& S) {
  LabyrinthView v;
  if (!labyrinthIs28(S)) return v;
  const Laby& M = extOf<Laby>(S);
  v.cells = M.N; v.levels = M.L; v.ox = M.ox; v.oz = M.oz; v.yTop = M.yTop; v.gateY = M.gateG;
  v.kind.resize(M.L); v.open.resize(M.L); v.find.resize(M.L);
  for (int l = 0; l < M.L; l++) {
    v.kind[l].resize(M.N * M.N); v.open[l].resize(M.N * M.N); v.find[l].resize(M.N * M.N);
    for (int j = 0; j < M.N; j++) for (int i = 0; i < M.N; i++) {
      const int c = M.id(i, j);
      const u8 k = M.lv[l].cell[c];
      const int r = M.lv[l].room[c];
      v.kind[l][c] = k == C_MAZE ? 1 : k == C_ROOM ? (r >= 0 && M.rooms[r].lv != l ? 4 : 2) : k == C_STAIR ? 3 : 0;
      u8 o = 0;
      for (int d = 0; d < 4; d++) { const u8 e = M.edge(l, i, j, d); if (e == E_OPEN || e == E_DOOR || e == E_ARCH) o |= (u8)(1 << d); }
      v.open[l][c] = o;
      const u8 f = M.lv[l].feat[c];
      v.find[l][c] = f >= F_LOOT ? (f == F_SHRINE || f == F_GRAVE ? 1 : 2) : 0;
    }
  }
  for (const LRoom& R : M.rooms) {
    if (R.kind == RK_STAIR) v.stairs.push_back({R.lv - 1, R.i1, R.j1, R.i0, R.j0});
    else if (R.kind == RK_GATE) { v.gateI = R.i0; v.gateJ = R.j0; }
    else if (R.kind == RK_HEART) { v.heartI = (R.i0 + R.i1) / 2; v.heartJ = (R.j0 + R.j1) / 2; }
    else if (R.kind == RK_DROP) v.drops.push_back({R.i0, R.j0});
    v.rooms++;
  }
  return v;
}

} // namespace dq
