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
#include "gen/citadel.h"
#include "gen/mineshaft.h"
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
      n++; same += sameChunk(A.chunk(cx, cz), B.chunk(cx, cz));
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
    check(listedCagesMissing(A, *S) == 0, tag + ": every cage the plan lists is there (" + std::to_string(listedCagesMissing(A, *S)) + " missing)");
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

// ---- the Nether fortress ---------------------------------------------------------------------------------------------
static void fortressPlanChecks(const StructurePlan& S, const std::string& tag) {
  const CitadelView V = citadelView(S);
  std::map<std::string, int> kinds; for (const auto& n : V.nodes) kinds[n.kind]++;
  check(V.nodes.size() >= 8 && kinds["keep"] == 1, tag + ": a keep and " + std::to_string(V.nodes.size() - 1) + " more places round it");
  check(kinds["tower"] >= 2 && kinds["hall"] >= 2 && kinds["wart"] >= 1 && kinds["cage"] >= 1,
        tag + ": towers, wings, a wart garden and a cage platform (" + std::to_string(kinds["tower"]) + " towers, " + std::to_string(kinds["hall"]) + " halls)");
  int galleries = 0, bridges = 0; for (const auto& e : V.edges) (e.gallery ? galleries : bridges)++;
  check(galleries >= 1 && bridges >= 2, tag + ": roofed galleries and open bridges (" + std::to_string(galleries) + " and " + std::to_string(bridges) + ")");
  std::vector<int> seen(V.nodes.size(), 0); std::deque<int> q{0}; seen[0] = 1; int got = 1;
  while (!q.empty()) { const int c = q.front(); q.pop_front(); for (const auto& e : V.edges) { const int o = e.a == c ? e.b : e.b == c ? e.a : -1; if (o >= 0 && !seen[o]) { seen[o] = 1; got++; q.push_back(o); } } }
  check(got == (int)V.nodes.size(), tag + ": every place joined to the keep");
  check(S.x1 - S.x0 >= 100 || S.z1 - S.z0 >= 100, tag + ": a mega place (" + std::to_string(S.x1 - S.x0 + 1) + " by " + std::to_string(S.z1 - S.z0 + 1) + " blocks)");
  bool apart = true;
  for (size_t i = 0; i < V.nodes.size(); i++) for (size_t j = i + 1; j < V.nodes.size(); j++) {
    const auto &a = V.nodes[i], &b = V.nodes[j];
    if (std::max(std::abs(a.x - b.x), std::abs(a.z - b.z)) < a.half + b.half + 4) apart = false;
  }
  check(apart, tag + ": no two of its places run into each other");
}

static void testFortress(int layout) {
  const std::string tag = std::string("fortress (") + (layout >= 2 ? "deep" : "classic") + " column)";
  setWorldLayout(layout, 4);
  Site A(4242, 28, DIM_NETHER);
  const StructurePlan* S = A.nearest("nether_fortress");
  check(S && fortressIs28(*S), tag + ": terrain 28 makes the new fortress");
  if (!S || !fortressIs28(*S)) return;
  fortressPlanChecks(*S, tag);
  const CitadelView V = citadelView(*S);
  const int y = V.deckY;
  {
    Site B(4242, 28, DIM_NETHER);
    B.chunk(-777, 555);
    const StructurePlan* S2 = B.nearest("nether_fortress");
    check(S2 && S2->x0 == S->x0 && S2->z0 == S->z0 && S2->y == S->y && S2->data == S->data, tag + ": the same seed plans the same fortress");
    int same = 0, n = 0;
    for (int k = 0; k < 6; k++) { const int cx = (S->cx >> 4) + (k % 3) - 1, cz = (S->cz >> 4) + (k / 3) * 2 - 1; n++; same += sameChunk(A.chunk(cx, cz), B.chunk(cx, cz)); }
    check(same == n, tag + ": and builds the same blocks (" + std::to_string(same) + " of " + std::to_string(n) + " chunks)");
  }
  // on foot from the keep's hall to every place, up to the keep's roof and the tops of the towers
  {
    Walker W(A, S->x0 - 2, y - 1, S->z0 - 2, S->x1 + 2, y + 26, S->z1 + 2);
    check(W.start(V.nodes[0].x, y + 1, V.nodes[0].z + 2) || W.start(V.nodes[0].x + 2, y + 1, V.nodes[0].z), tag + ": the keep's hall has a floor to stand on");
    W.run();
    int reached = 0, towers = 0, tops = 0;
    for (const auto& n : V.nodes) {
      const bool r = W.reachedNear(n.x, y + 1, n.z, 3);
      reached += r;
      if (!r && getenv("DQ_TEST_VERBOSE")) printf("     not walked to: %s at %d %d\n", n.kind, n.x, n.z);
      if (!strcmp(n.kind, "tower")) { towers++; tops += W.reachedNear(n.x + 1, y + 19, n.z - 2, 3); }
    }
    check(reached == (int)V.nodes.size(), tag + ": on foot from the keep to every place (" + std::to_string(reached) + " of " + std::to_string(V.nodes.size()) + ")");
    check(tops == towers, tag + ": up the stair of every tower to its top walk (" + std::to_string(tops) + " of " + std::to_string(towers) + ")");
    check(W.reachedNear(V.nodes[0].x + 3, y + 15, V.nodes[0].z + 3, 3), tag + ": up the keep's stair to its roof walk");
    check(W.reachedNear(V.nodes[0].x + 6, y + 9, V.nodes[0].z + 2, 2), tag + ": and onto its upper floor");
  }
  // seated: the keep, the towers and every long bridge stand on legs that reach the rock
  {
    int legs = 0, hanging = 0;
    for (const auto& n : V.nodes) {
      if (strcmp(n.kind, "keep") && strcmp(n.kind, "tower")) continue;
      for (int sx : {-1, 0, 1}) for (int sz : {-1, 0, 1}) if (sx || sz) { legs++; if (!seated(A, n.x + sx * n.half, y - 1, n.z + sz * n.half, "nether_brick")) hanging++; }
    }
    check(hanging == 0, tag + ": the keep and the towers are built down to the rock (" + std::to_string(hanging) + " of " + std::to_string(legs) + " legs hang)");
    int piers = 0, short_ = 0;
    for (const auto& e : V.edges) {
      const auto &a = V.nodes[e.a], &b = V.nodes[e.b];
      const int dx = (b.x > a.x) - (b.x < a.x), dz = (b.z > a.z) - (b.z < a.z);
      const int s0 = a.half + 1, s1 = CITADEL_GRID - b.half - 1, mid = (s0 + s1) / 2;
      if (s1 - s0 < 6) continue;
      piers++; if (!seated(A, a.x + dx * mid, y - 2, a.z + dz * mid, "nether_brick")) short_++;
    }
    check(short_ == 0, tag + ": every span has a pier under its middle down to the rock (" + std::to_string(short_) + " of " + std::to_string(piers) + " short)");
  }
  {
    Holdings H = holdingsOf(A, *S);
    check(H.chests["s:nether_fortress"] >= 10, tag + ": chests through it (" + std::to_string(H.chests["s:nether_fortress"]) + ")");
    check(H.badItems == 0 && H.badSlots == 0 && H.torn == 0, tag + ": every chest whole, real things in it");
    check(H.spawners >= 4 && H.badMobs == 0 && H.mobs.count("cinder_wisp") && H.mobs.count("wither_skeleton"), tag + ": cages of wisps and wither skeletons (" + std::to_string(H.spawners) + ")");
    check(listedCagesMissing(A, *S) == 0, tag + ": every cage the plan lists is there (" + std::to_string(listedCagesMissing(A, *S)) + " missing)");
  }
  int found = 0;
  for (i32 seed : {7, 99, 31337}) {
    Site C(seed, 28, DIM_NETHER);
    const StructurePlan* T = C.nearest("nether_fortress");
    if (T && fortressIs28(*T)) { found++; fortressPlanChecks(*T, tag + " seed " + std::to_string(seed)); }
  }
  check(found >= 2, tag + ": other seeds have theirs too (" + std::to_string(found) + " of 3)");
  { Site Old(4242, 27, DIM_NETHER); const StructurePlan* T = Old.nearest("nether_fortress"); check(T && !fortressIs28(*T), tag + ": terrain 27 keeps the old fortress"); }
}

// ---- mineshafts ------------------------------------------------------------------------------------------------------
static void testMineshaft() {
  const std::string tag = "mineshaft";
  setWorldLayout(1);
  int twoLevels = 0, caveIns = 0, faces = 0, found = 0, acacia = 0;
  const StructurePlan* S = nullptr; std::unique_ptr<Site> A;
  for (i32 seed : {4242, 7, 99, 31337}) {
    auto C = std::make_unique<Site>(seed, 28, DIM_OVERWORLD);
    const StructurePlan* T = C->nearest("mineshaft");
    if (!T) continue;
    const MineshaftView V = mineshaftView(*T);
    found++; twoLevels += V.levels == 2; caveIns += V.caveIns; faces += V.faces; acacia += V.wood == 1;
    if (!S && V.levels == 2 && V.faces > 0) { S = T; A = std::move(C); }
  }
  check(found >= 3 && twoLevels >= 2, tag + ": most have their lower workings (" + std::to_string(twoLevels) + " of " + std::to_string(found) + ")");
  check(caveIns >= 2 && faces >= 4, tag + ": cave-ins and working faces among them (" + std::to_string(caveIns) + " and " + std::to_string(faces) + ")");
  check(S != nullptr, tag + ": one with two levels and a working face to look at");
  if (!S) return;
  const MineshaftView V = mineshaftView(*S);
  check(V.lowerY <= V.y - 10 && V.lowerY >= 9 && V.lowerSegs >= 3 && V.winze, tag + ": the lower workings lie " + std::to_string(V.y - V.lowerY) + " under the first level, a winze down to them");
  {
    Site B(A->opts.seed, 28, DIM_OVERWORLD);
    B.chunk(123, -456);
    const StructurePlan* S2 = B.nearest("mineshaft");
    int same = 0, n = 0;
    if (S2) for (int k = 0; k < 6; k++) {
      const int cx = (V.x >> 4) + (k % 3) - 1, cz = (V.z >> 4) + (k / 3) * 2 - 1; n++;
      const Chunk &ca = A->chunk(cx, cz), &cb = B.chunk(cx, cz);
      const bool eq = sameChunk(ca, cb); same += eq;
      if (!eq && getenv("DQ_TEST_VERBOSE")) {
        int shown = 0;
        for (int y = 0; y < DIM_H && shown < 6; y++) for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++)
          if ((ca.get(x, y, z) != cb.get(x, y, z) || ca.getMeta(x, y, z) != cb.getMeta(x, y, z)) && shown++ < 6) printf("     differs at %d %d %d: %s/%d vs %s/%d\n", cx * 16 + x, y, cz * 16 + z, reg().block(ca.get(x, y, z)).key.c_str(), ca.getMeta(x, y, z), reg().block(cb.get(x, y, z)).key.c_str(), cb.getMeta(x, y, z));
        for (auto& [i, e] : ca.blockEntities) if (!cb.blockEntities.count(i) || cb.blockEntities.at(i) != e) { if (shown++ < 9) printf("     entity differs at %d %d %d: %s\n", cx * 16 + (i & 15), i >> 8, cz * 16 + ((i >> 4) & 15), e.dump().substr(0, 150).c_str()); if (cb.blockEntities.count(i)) { const std::string da = e.dump(), db = cb.blockEntities.at(i).dump(); size_t k = 0; while (k < da.size() && k < db.size() && da[k] == db[k]) k++; printf("       first difference at %zu: %s | %s\n", k, da.substr(k > 60 ? k - 60 : 0, 160).c_str(), db.substr(k > 60 ? k - 60 : 0, 160).c_str()); } }
      }
    }
    check(S2 && S2->data == S->data && same == n, tag + ": the same seed makes the same mine (" + std::to_string(same) + " of " + std::to_string(n) + " chunks)");
  }
  // on foot along the first level, down the winze, along the lower workings — over the cave-ins
  {
    Walker W(*A, S->x0 - 2, V.lowerY - 2, S->z0 - 2, S->x1 + 2, V.y + 16, S->z1 + 2);
    bool started = false;
    for (int k = 2; k <= 6 && !started; k++) for (int d = 0; d < 4 && !started; d++) started = W.start(V.x + DIRX[d] * k, V.y, V.z + DIRZ[d] * k);
    check(started, tag + ": its first corridor has a floor");
    W.run();
    int up = 0, upAll = 0, low = 0, lowAll = 0;
    for (const auto& c : V.cells) {
      const bool r = W.reachedNear(c[0], c[1], c[2], 2);
      if (c[1] == V.y) { upAll++; up += r; } else { lowAll++; low += r; }
      if (!r && getenv("DQ_TEST_VERBOSE")) printf("     not walked to: %d %d %d\n", c[0], c[1], c[2]);
    }
    check(up * 100 >= upAll * 85, tag + ": the first level walked end to end (" + std::to_string(up) + " of " + std::to_string(upAll) + " corridor ends)");
    check(W.reachedNear(V.wzX, V.lowerY, V.wzZ, 3), tag + ": down the winze to the lower workings");
    check(low * 100 >= lowAll * 85, tag + ": the lower workings walked (" + std::to_string(low) + " of " + std::to_string(lowAll) + " corridor ends)");
  }
  {
    int ore = 0, n = 0;
    for (const auto& f : V.faceAt) {
      n++;
      bool any = false;
      for (int o = 2; o <= 3; o++) for (int wv = -1; wv <= 1; wv++) for (int hh = 0; hh <= 2; hh++)
        if (A->key(f[0] + DIRX[f[3]] * o - DIRZ[f[3]] * wv, f[1] + hh, f[2] + DIRZ[f[3]] * o + DIRX[f[3]] * wv).find("_ore") != std::string::npos) any = true;
      ore += any;
    }
    check(n > 0 && ore == n, tag + ": ore in the rock at every working face (" + std::to_string(ore) + " of " + std::to_string(n) + ")");
    Holdings H = holdingsOf(*A, *S);
    if (getenv("DQ_TEST_VERBOSE")) printf("     holdings: bad items %d, bad slots %d, torn %d\n", H.badItems, H.badSlots, H.torn);
    check(H.chests["s:mineshaft"] >= 4 && H.badItems == 0 && H.badSlots == 0 && H.torn == 0, tag + ": its chests and barrels whole, real things in them (" + std::to_string(H.chests["s:mineshaft"]) + ")");
    check(listedCagesMissing(*A, *S) == 0, tag + ": the spiders' cage where the plan lists it");
  }
  if (getenv("DQ_TEST_VERBOSE")) { Site Old(A->opts.seed, 27, DIM_OVERWORLD); const StructurePlan* T = Old.nearest("mineshaft"); if (T) { Holdings H = holdingsOf(Old, *T); printf("     terrain 27 here: torn %d\n", H.torn); } }
  { Site Old(4242, 27, DIM_OVERWORLD); const StructurePlan* T = Old.nearest("mineshaft"); check(T && mineshaftView(*T).levels == 1 && mineshaftView(*T).faces == 0 && !T->data.contains("gen"), tag + ": terrain 27 keeps the mine it had"); }
  // a deep world's mines (under the Overworld's band): the same additions in their plans
  setWorldLayout(2, 4);
  int deepFound = 0, deepTwo = 0;
  for (i32 seed : {4242, 7, 99}) {
    Site C(seed, 28, DIM_OVERWORLD);
    const StructurePlan* T = C.nearest("mineshaft_deep");
    if (!T) continue;
    deepFound++; deepTwo += mineshaftView(*T).levels == 2;
    C.chunk(T->cx >> 4, T->cz >> 4);
  }
  check(deepFound >= 2 && deepTwo >= 1, tag + ": a deep world's mines have their lower workings too (" + std::to_string(deepTwo) + " of " + std::to_string(deepFound) + ")");
}

// ---- dungeons --------------------------------------------------------------------------------------------------------
static void testDungeon() {
  const std::string tag = "dungeon";
  setWorldLayout(2, 4);
  Site A(4242, 28, DIM_OVERWORLD);
  const StructurePlan* S = A.nearest("dungeon");
  check(S && S->data.value("gen", 0) == 28, tag + ": terrain 28 dresses the dungeons");
  if (!S) return;
  {
    Site B(4242, 28, DIM_OVERWORLD);
    B.chunk(55, 66);
    const StructurePlan* S2 = B.nearest("dungeon");
    int same = 0, n = 0;
    if (S2) for (int k = 0; k < 6; k++) { const int cx = (S->cx >> 4) + (k % 3) - 1, cz = (S->cz >> 4) + (k / 3) * 2 - 1; n++; same += sameChunk(A.chunk(cx, cz), B.chunk(cx, cz)); }
    check(S2 && S2->data == S->data && same == n, tag + ": the same seed makes the same dungeon (" + std::to_string(same) + " of " + std::to_string(n) + " chunks)");
  }
  const int entX = S->data["ent"][0].get<int>(), entZ = S->data["ent"][1].get<int>(), surf = S->data.value("surf", 0);
  int ladders = 0, treads = 0;
  for (int y = S->y; y <= surf; y++) for (int dz = 1; dz <= 3; dz++) for (int dx = 1; dx <= 3; dx++) {
    const std::string& k = A.key(entX + dx, y, entZ + dz);
    ladders += k == "ladder"; treads += k.find("stairs") != std::string::npos;
  }
  check(ladders == 0 && treads >= surf - S->y - 2, tag + ": the way in is a stair down the well, not a ladder (" + std::to_string(treads) + " steps)");
  {
    Walker W(A, S->x0 - 6, S->y - 40, S->z0 - 6, S->x1 + 6, surf + 8, S->z1 + 6);
    check(W.start(entX, S->y, entZ) || W.start(entX - 1, S->y, entZ) || W.start(entX, S->y, entZ - 1), tag + ": the entry room has a floor");
    W.run();
    bool out = false;
    for (int dz = -4; dz <= 4 && !out; dz++) for (int dx = -4; dx <= 4 && !out; dx++) for (int y = surf - 2; y <= surf + 4 && !out; y++)
      if (std::max(std::abs(dx), std::abs(dz)) == 4) out = W.reached(entX + 2 + dx, y, entZ + 2 + dz);
    if (!out && getenv("DQ_TEST_VERBOSE")) for (int y = S->y; y <= surf + 3; y++) {
      printf("     y %d reached:", y);
      for (int dz = -3; dz <= 3; dz++) for (int dx = -3; dx <= 3; dx++) if (W.reached(entX + 2 + dx, y, entZ + 2 + dz)) printf(" (%d,%d)", dx, dz);
      printf("\n");
    }
    check(out, tag + ": on foot up the stair and out of the shrine onto the land");
    const json& at = S->data["boss"]["at"];
    check(W.reachedNear(at[0].get<int>(), at[1].get<int>(), at[2].get<int>(), 3), tag + ": and down to the keeper's hall, floor by floor");
  }
  {
    Holdings H = holdingsOf(A, *S);
    int chests = 0; for (auto& [k, n] : H.chests) if (k.rfind("d:", 0) == 0) chests += n;
    check(chests >= 4 && H.badItems == 0 && H.badSlots == 0 && H.torn == 0, tag + ": its chests whole, real things in them (" + std::to_string(chests) + ")");
    check(H.spawners >= 2 && H.badMobs == 0 && listedCagesMissing(A, *S) == 0, tag + ": its cages where the plan lists them (" + std::to_string(H.spawners) + ")");
  }
  { Site Old(4242, 27, DIM_OVERWORLD); const StructurePlan* T = Old.nearest("dungeon"); check(T && !T->data.contains("gen"), tag + ": terrain 27 keeps its ladders"); }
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
      if (fortressIs28(*S)) for (const auto& n : citadelView(*S).nodes) printf("WHERE   %s at %d %d (deck %d)\n", n.kind, n.x, n.z, S->y);
      if (T.key.rfind("mineshaft", 0) == 0) {
        const MineshaftView V = mineshaftView(*S);
        printf("WHERE   mine origin %d %d %d levels %d lowerY %d winze %d %d caveIns %d faces %d\n", V.x, V.y, V.z, V.levels, V.lowerY, V.wzX, V.wzZ, V.caveIns, V.faces);
        for (size_t i = 0; i < V.faceAt.size() && i < 3; i++) printf("WHERE   face %d %d %d dir %d\n", V.faceAt[i][0], V.faceAt[i][1], V.faceAt[i][2], V.faceAt[i][3]);
        for (size_t i = 0; i < V.cells.size() && i < 4; i++) printf("WHERE   corridor end %d %d %d\n", V.cells[i][0], V.cells[i][1], V.cells[i][2]);
      }
      if (T.key == "dungeon") printf("WHERE   dungeon ent %s surf %d boss %s\n", S->data["ent"].dump().c_str(), S->data.value("surf", 0), S->data["boss"]["at"].dump().c_str());
      if (labyrinthIs28(*S)) printf("WHERE   heart %s levels %d cells %d top %d\n", S->data["heart"].dump().c_str(), S->data.value("levels", 0), S->data.value("cells", 0), S->data.value("top", 0));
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
  if (want("mineshaft")) { printf("[mineshafts]\n"); testMineshaft(); }
  if (want("dungeon")) { printf("[dungeons]\n"); testDungeon(); }
  if (want("fortress")) { printf("[the Nether fortress]\n"); testFortress(2); testFortress(1); }
  printf("\n%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
