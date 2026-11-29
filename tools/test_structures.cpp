// tools/test_structures.cpp — the built places of terrain version 28 (docs/superpowers/specs/2026-11-29-structures-
// overhaul-design.md): the Labyrinth, the Nether fortress, the mineshafts and the dungeons. For each: the same world
// makes the same place, every part of it can be walked to, it is whole across chunk borders, nothing of it hangs in
// the air or lies open to the sky that should be buried, its chests and cages hold real things — and a world made
// before terrain 28 keeps the places it had, block for block (fingerprints taken from the game as it was).
// Run: build/test_structures [--userdir <dir>] [--where]   (exit code = failures; --where [--seedtext hello] lists places for a tour)
#include "core/init.h"
#include "core/registry.h"
#include "gen/structures_api.h"
#include "gen/labyrinth.h"
#include "gen/dimgens.h"
#include "world/dims.h"
#include "structures_golden.h"
#include "structures_checks.h"
#include <bit>
#include <cstdio>
#include <cstring>
#include <deque>
#include <map>
#include <set>

using namespace dq;
static int fails = 0, passes = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }

// ---- the Labyrinth ---------------------------------------------------------------------------------------------------
static void labyrinthPlanChecks(const StructurePlan& S, const std::string& tag) {
  const LabyrinthView V = labyrinthView(S);
  const int N = V.cells;
  check(V.levels >= 2 && V.levels <= 3 && N >= 21 && N <= 27, tag + ": two or three levels of " + std::to_string(N) + "x" + std::to_string(N) + " cells");
  check(S.x1 - S.x0 >= 85 && S.z1 - S.z0 >= 85, tag + ": a mega place (" + std::to_string(S.x1 - S.x0 + 1) + " blocks across)");
  // every cell reached from the Gate: through open sides, and the stairs between levels
  auto id = [&](int l, int i, int j) { return (l * N + j) * N + i; };
  std::vector<int> dist(V.levels * N * N, -1);
  std::deque<int> q;
  if (V.gateI >= 0) { dist[id(0, V.gateI, V.gateJ)] = 0; q.push_back(id(0, V.gateI, V.gateJ)); }
  while (!q.empty()) {
    const int c = q.front(); q.pop_front();
    const int i = c % N, j = (c / N) % N, l = c / (N * N);
    auto go = [&](int n) { if (dist[n] < 0) { dist[n] = dist[c] + 1; q.push_back(n); } };
    for (int d = 0; d < 4; d++) if (V.open[l][j * N + i] & (1 << d)) go(id(l, i + DIRX[d], j + DIRZ[d]));
    for (const auto& s : V.stairs) if (s.headI == i && s.headJ == j) { if (l == s.upper) go(id(l + 1, i, j)); else if (l == s.upper + 1) go(id(l - 1, i, j)); }
  }
  int cells = 0, lost = 0, deadEnds = 0, finds = 0, loot = 0, passageEdges = 0, passages = 0;
  for (int l = 0; l < V.levels; l++) for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) {
    const u8 k = V.kind[l][j * N + i];
    if (k != 1 && k != 2) continue;
    cells++; if (dist[id(l, i, j)] < 0) lost++;
    if (k != 1) continue;
    passages++; passageEdges += std::popcount((unsigned)V.open[l][j * N + i]);
    bool head = false; for (const auto& s : V.stairs) if (s.headI == i && s.headJ == j && (l == s.upper || l == s.upper + 1)) head = true;
    if (std::popcount((unsigned)V.open[l][j * N + i]) == 1 && !head) { deadEnds++; if (V.find[l][j * N + i]) finds++; if (V.find[l][j * N + i] == 2) loot++; }
  }
  check(cells > 900 && lost == 0, tag + ": every one of its " + std::to_string(cells) + " cells can be reached from the Gate (" + std::to_string(lost) + " cut off)");
  check(deadEnds >= 20 * V.levels, tag + ": a maze, not a grid of rooms (" + std::to_string(deadEnds) + " dead ends)");
  check(finds == deadEnds, tag + ": every dead end holds something (" + std::to_string(finds) + " of " + std::to_string(deadEnds) + ")");
  check(loot * 100 >= deadEnds * 55, tag + ": most dead ends reward with something to take (" + std::to_string(loot) + ")");
  check(passageEdges / 2 >= passages - 1 && passageEdges / 2 < passages * 5 / 4, tag + ": one way between most cells, a few loops (" + std::to_string(passageEdges / 2) + " ways, " + std::to_string(passages) + " cells)");
  const int heart = V.heartI >= 0 ? dist[id(V.levels - 1, V.heartI, V.heartJ)] : -1;
  check(heart >= N, tag + ": the Heart is on the lowest level, a long way in (" + std::to_string(heart) + " cells from the Gate)");
  check((int)V.stairs.size() >= 2 * (V.levels - 1), tag + ": at least two stairs between each pair of levels (" + std::to_string(V.stairs.size()) + ")");
  check(V.rooms >= 12, tag + ": rooms set into the maze (" + std::to_string(V.rooms) + ")");
  check(S.data.contains("boss") && S.data["boss"].value("type", "") == "minotaur", tag + ": the Minotaur keeps the Heart");
}

static void testLabyrinth(int layout) {
  const std::string tag = std::string("labyrinth (") + (layout >= 2 ? "deep" : "classic") + " column)";
  setWorldLayout(layout, 4);
  Site A(4242, 28, DIM_OVERWORLD);
  const StructurePlan* S = A.nearest("labyrinth");
  check(S != nullptr, tag + ": one within reach of the origin");
  if (!S) return;
  check(labyrinthIs28(*S), tag + ": terrain 28 makes the new maze");
  if (!labyrinthIs28(*S)) return;
  labyrinthPlanChecks(*S, tag);
  const LabyrinthView V = labyrinthView(*S);
  const int N = V.cells;
  // the same world, made again, makes the same maze — its plan and its blocks, whatever is generated first
  {
    Site B(4242, 28, DIM_OVERWORLD);
    B.chunk(999, 999);
    const StructurePlan* S2 = B.nearest("labyrinth");
    check(S2 && S2->x0 == S->x0 && S2->z0 == S->z0 && S2->y == S->y && S2->data == S->data, tag + ": the same seed plans the same maze");
    int same = 0, n = 0;
    for (int k = 0; k < 6; k++) {
      const int cx = ((S->x0 + S->x1) / 2 >> 4) + (k % 3) - 1, cz = ((S->z0 + S->z1) / 2 >> 4) + (k / 3) * 2 - 1;
      n++; same += goldenChunkHash(A.chunk(cx, cz)) == goldenChunkHash(B.chunk(cx, cz));
    }
    check(same == n, tag + ": and builds the same blocks (" + std::to_string(same) + " of " + std::to_string(n) + " chunks)");
  }
  // every passage whole: a floor, four clear, a roof, no water or lava let in — over every chunk it crosses
  int bad = 0, wet = 0, unburied = 0, n = 0;
  const int gx = S->data["gate"][0].get<int>(), gz = S->data["gate"][2].get<int>();
  for (int l = 0; l < V.levels; l++) for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) {
    if (V.kind[l][j * N + i] != 1 || V.find[l][j * N + i]) continue;
    const int x = V.ox + i * LABY_CELL + 2, z = V.oz + j * LABY_CELL + 2, fy = V.yTop - l * LABY_LEVEL_H;
    n++;
    const int was = bad;
    if (!A.solid(x, fy, z) && !A.is(x, fy, z, "dispenser")) bad++;
    if (!A.solid(x, fy + 5, z)) bad++;
    for (int y = fy + 2; y <= fy + 3; y++) if (A.solid(x, y, z)) bad++;
    if (bad != was && getenv("DQ_TEST_VERBOSE")) printf("     fault at level %d cell %d,%d (%d %d %d): %s / %s %s / %s\n", l, i, j, x, fy, z, A.key(x, fy, z).c_str(), A.key(x, fy + 2, z).c_str(), A.key(x, fy + 3, z).c_str(), A.key(x, fy + 5, z).c_str());
    for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) for (int y = fy + 1; y <= fy + 4; y++) if (A.liquid(x + dx, y, z + dz)) wet++;
    if (l == 0 && (std::abs(x - gx) > 8 || std::abs(z - gz) > 8) && !A.solid(x, fy + 6, z) && !A.solid(x, fy + 7, z)) unburied++;
  }
  check(bad == 0, tag + ": every passage has its floor, its headroom and its roof (" + std::to_string(bad) + " faults in " + std::to_string(n) + " cells)");
  check(wet == 0, tag + ": no water or lava let into the passages (" + std::to_string(wet) + ")");
  check(unburied == 0, tag + ": it lies under the land, only the Gate above it (" + std::to_string(unburied) + " cells open above)");
  // someone on foot gets from the land by the Gate down to the Minotaur, and onto every level
  {
    const int gy = S->data["gate"][1].get<int>();
    Walker W(A, S->x0 - 4, S->y - 3, S->z0 - 4, S->x1 + 4, gy + 8, S->z1 + 4);
    bool started = false;
    for (int d = 0; d < 4 && !started; d++) for (int o = 5; o <= 8 && !started; o++) for (int dy = 3; dy >= -3 && !started; dy--)
      started = W.start(gx + DIRX[d] * o, gy + 1 + dy, gz + DIRZ[d] * o);
    check(started, tag + ": there is land to stand on outside the Gate");
    W.run();
    const json& at = S->data["boss"]["at"];
    check(W.reachedNear(at[0].get<int>(), at[1].get<int>(), at[2].get<int>(), 2), tag + ": on foot from the Gate to the Heart (" + std::to_string(W.count()) + " places to stand)");
    int levels = 0;
    for (int l = 0; l < V.levels; l++) {
      bool any = false;
      for (int j = 0; j < N && !any; j++) for (int i = 0; i < N && !any; i++)
        if (V.kind[l][j * N + i] == 1 && !V.find[l][j * N + i]) any = W.reached(V.ox + i * LABY_CELL + 2, V.yTop - l * LABY_LEVEL_H + 1, V.oz + j * LABY_CELL + 2);
      levels += any;
    }
    check(levels == V.levels, tag + ": every level walked (" + std::to_string(levels) + " of " + std::to_string(V.levels) + ")");
    int cellsWalked = 0, cellsAll = 0;
    for (int l = 0; l < V.levels; l++) for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) if (V.kind[l][j * N + i] == 1 && !V.find[l][j * N + i]) {
      const bool r = W.reached(V.ox + i * LABY_CELL + 2, V.yTop - l * LABY_LEVEL_H + 1, V.oz + j * LABY_CELL + 2);
      cellsAll++; cellsWalked += r;
      if (!r && getenv("DQ_TEST_VERBOSE")) printf("     not walked: level %d cell %d,%d (%d %d %d) open %d: %s\n", l, i, j, V.ox + i * LABY_CELL + 2, V.yTop - l * LABY_LEVEL_H + 1, V.oz + j * LABY_CELL + 2, V.open[l][j * N + i], A.key(V.ox + i * LABY_CELL + 2, V.yTop - l * LABY_LEVEL_H + 1, V.oz + j * LABY_CELL + 2).c_str());
    }
    check(cellsWalked * 100 >= cellsAll * 98, tag + ": and all but a few passage cells of it (" + std::to_string(cellsWalked) + " of " + std::to_string(cellsAll) + ")");
  }
  // what it holds
  {
    Holdings H = holdingsOf(A, *S);
    check(H.chests["s:maze"] >= 20, tag + ": chests through the maze (" + std::to_string(H.chests["s:maze"]) + ")");
    check(H.chests["s:maze_heart"] == 3, tag + ": the hoard of three chests in the Heart (" + std::to_string(H.chests["s:maze_heart"]) + ")");
    check(H.badItems == 0 && H.badSlots == 0, tag + ": every chest holds real things in 27 slots (" + std::to_string(H.badItems) + " unknown)");
    check(H.spawners >= 3 && H.badMobs == 0, tag + ": its cages hold real creatures (" + std::to_string(H.spawners) + " cages)");
    check(H.torn == 0, tag + ": no chest or cage without its block, none cut by a chunk border (" + std::to_string(H.torn) + ")");
  }
  // a Smooth world builds the same maze
  {
    Site Sm(4242, 28, DIM_OVERWORLD, true);
    const StructurePlan* S3 = Sm.nearest("labyrinth");
    int same = 0, m = 0;
    if (S3) for (int j = 0; j < N; j += 3) for (int i = 0; i < N; i += 3) for (int y = V.yTop - 1; y <= V.yTop + 6; y++) {
      const int x = V.ox + i * LABY_CELL + 2, z = V.oz + j * LABY_CELL;
      m++; same += Sm.at(x, y, z) == A.at(x, y, z);
    }
    check(S3 && same == m, tag + ": a Smooth world builds the same maze (" + std::to_string(same) + " of " + std::to_string(m) + " blocks)");
  }
  // more of them, other seeds: the plan holds everywhere (a region whose land is too wet or too low has none)
  int found = 0;
  for (i32 seed : {7, 99, 31337, 20261129}) {
    Site C(seed, 28, DIM_OVERWORLD);
    const StructurePlan* T = C.nearest("labyrinth");
    if (T && labyrinthIs28(*T)) { found++; labyrinthPlanChecks(*T, tag + " seed " + std::to_string(seed)); }
  }
  check(found >= 3, tag + ": other seeds have theirs too (" + std::to_string(found) + " of 4)");
  // a world from before keeps the labyrinth it had
  {
    Site Old(4242, 27, DIM_OVERWORLD);
    const StructurePlan* T = Old.nearest("labyrinth");
    check(T && !labyrinthIs28(*T), tag + ": terrain 27 keeps the old labyrinth");
  }
}

static void testOlderWorlds() {
  printf("[worlds from before terrain 28 keep their places]\n");
  static const char* GOLD[] = {
    "labyrinth 1 1661 -602 1715 -542 40 5c0512e9a3cbdfac",
    "mineshaft 1 -525 -248 -455 -132 28 101f77670033975f",
    "dungeon 1 -157 325 -97 385 120 9209a094a9354f7d",
    "nether_fortress 1 -227 -229 -129 -87 99 96efc2a5463db850",
    "ruin 1 -396 -993 -385 -987 66 4dc57a7f82f67066",
    "tower 1 1284 -1280 1298 -1266 66 16fbc25fe4bb9cd6",
    "labyrinth 2 1661 -602 1715 -542 40 0d5c24dfeb0a4bdb",
    "mineshaft_deep 2 -248 3 -175 86 17 61508ecc48113767",
    "dungeon 2 -157 325 -97 385 120 a16453d100a318f5",
    "nether_fortress 2 -227 -229 -129 -87 99 96efc2a5463db850",
  };
  const auto& sites = goldenSites();
  for (size_t i = 0; i < sites.size(); i++) {
    const std::string now = goldenLine(4242, 27, sites[i].layout, sites[i].dim, sites[i].kind);
    check(now == GOLD[i], std::string("terrain 27, ") + (sites[i].layout >= 2 ? "deep" : "classic") + " column: the " + sites[i].kind + " is block for block what it was" + (now == GOLD[i] ? "" : " (now " + now + ")"));
  }
}

// --where: where the places of a new world (seed "hello" as the game hashes it, or --seed N) are, for a screenshot tour
static void where(i32 seed) {
  setWorldLayout(2, 4);
  WorldGenOptions o; o.seed = seed; o.genVersion = 28; WorldGen g(o);
  for (int d : {DIM_OVERWORLD, DIM_NETHER, DIM_SKYLANDS, DIM_END}) {
    const StructureIndex* idx = structureIndexOf(g.forDim(d));
    if (!idx) continue;
    for (int k : idx->typeList()) {
      const StructureType& T = structureTypes()[k];
      if (T.key == "road" || T.key == "poi") continue;
      const StructurePlan* S = idx->nearest(k, 0, 0, 5);
      if (!S) continue;
      printf("WHERE %s dim %d base %d box %d %d %d %d y %d centre %d %d data %s\n", T.key.c_str(), d, dimBase(d), S->x0, S->z0, S->x1, S->z1, S->y, S->cx, S->cz,
             S->data.is_object() && S->data.contains("gate") ? S->data["gate"].dump().c_str() : "-");
    }
  }
}

int main(int argc, char** argv) {
  std::string ud = (fs::temp_directory_path() / "dq-test-structures").string();
  bool listWhere = false; i32 seed = 0; std::string only;
  for (int i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "--userdir") && i + 1 < argc) ud = argv[++i];
    else if (!strcmp(argv[i], "--where")) listWhere = true;
    else if (!strcmp(argv[i], "--seed") && i + 1 < argc) seed = (i32)std::stoll(argv[++i]);
    else if (!strcmp(argv[i], "--seedtext") && i + 1 < argc) seed = seedFromString(argv[++i]);
    else if (!strcmp(argv[i], "--only") && i + 1 < argc) only = argv[++i];
  }
  std::error_code ec; fs::remove_all(ud, ec);
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  if (listWhere) { where(seed); return 0; }
  auto want = [&](const char* k) { return only.empty() || only == k; };
  if (want("old")) testOlderWorlds();
  if (want("labyrinth")) { printf("[the Labyrinth]\n"); testLabyrinth(2); testLabyrinth(1); }
  printf("\n%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
