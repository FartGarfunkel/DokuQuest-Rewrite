// tools/test/placement_test.cpp — things set down turned, moved or leaning in their cell (world/placement.h) stay whole:
// the placement as a matrix agrees with the mesher's point by point; a world point taken into a cell's own frame and back
// is where it was; the crosshair meets a turned chest's own box, not the bigger box round it (its corners were aimed at
// in thin air); a station's own frame (sim/hands.h handsLocal/handsWorld/handsFrame) goes through its placement; the
// crafting table's squares follow the table however it was turned and moved, and its recipes read from its own sides.
// Run: build/test_placement (exit code = failures)
#include "core/init.h"
#include "core/registry.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/events.h"
#include "sim/physics.h"
#include "sim/hands.h"
#include "sim/worktable.h"
#include "sim/crafting.h"
#include "world/placement.h"
#include "world/shapes.h"
#include "common/threadpool.h"
#include <thread>
#include <cstdio>
#include <random>

using namespace dq;
static int fails = 0, passes = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }
static bool near3(vec3 a, vec3 b, float e = 1e-4f) { return glm::length(a - b) < e; }

int main(int argc, char** argv) {
  std::string ud = (fs::temp_directory_path() / "dq-test-placement").string();
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) ud = argv[++i];
  std::error_code ec; fs::remove_all(ud, ec);
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }

  printf("[the matrix is the mesher's placement]\n");
  {
    std::mt19937 rng(7);
    std::uniform_int_distribution<int> off(-8, 8), yaw(0, 15), tilt(-20, 20);
    std::uniform_real_distribution<float> u(0, 1);
    float worst = 0;
    for (int k = 0; k < 400; k++) {
      PlaceRec r; r.dx = (i8)off(rng); r.dy = (i8)off(rng); r.dz = (i8)off(rng); r.yaw = (u8)yaw(rng); r.tiltX = (i8)tilt(rng); r.tiltZ = (i8)tilt(rng);
      const vec3 p(u(rng), u(rng), u(rng));
      float x = p.x, y = p.y, z = p.z; placeRecPoint(r, x, y, z);
      worst = std::max(worst, glm::length(vec3(placeRecMatrix(r) * vec4(p, 1)) - vec3(x, y, z)));
    }
    check(worst < 1e-5f, strFormat("400 records, offsets, turns and leans: the matrix moves each point where the mesher does (worst %.2g)", worst));
    check(placeRecMatrix(PlaceRec()) == mat4(1), "an empty record is no move at all");
  }

  ThreadPool pool(2); EventBus bus;
  LevelInfo li; li.name = "PlaceTest"; li.seedText = "place"; li.worldType = "debug";
  auto lvp = Level::create(userSub("saves"), li, &pool, &bus);
  Level* L = lvp.get();
  World& w = L->world();
  const int Y = dimBase(DIM_OVERWORLD) + 200;
  Player* P; { auto p = std::make_unique<Player>(); p->name = "Tester"; p->mode = "creative"; p->pos = vec3(8.5f, Y + 1, 8.5f); P = static_cast<Player*>(L->spawn(std::move(p))); }
  { double t0 = nowSeconds();
    while (nowSeconds() - t0 < 60) {
      w.stream({{P->pos, 2, false}}, 20);
      bool all = true;
      for (int cx = -1; cx <= 1; cx++) for (int cz = -1; cz <= 1; cz++) if (!w.chunk(DIM_OVERWORLD, cx, cz)) all = false;
      if (all) break;
      std::this_thread::sleep_for(std::chrono::milliseconds(20));
    } }
  check(w.chunk(DIM_OVERWORLD, 0, 0) != nullptr, "the test chunks load");
  const BlockId stone = reg().blockId("stone"), chest = reg().blockId("chest"), table = reg().blockId("crafting_table");
  for (int x = -2; x < 18; x++) for (int z = -2; z < 18; z++) { w.setBlock(x, Y, z, stone); for (int y = Y + 1; y < Y + 6; y++) w.setBlock(x, y, z, AIR); }

  printf("[a world point into a cell's own frame and back]\n");
  const ivec3 C(4, Y + 1, 4);
  w.setBlock(C.x, C.y, C.z, chest);
  { PlaceRec r; r.yaw = 2; w.setPlaceRec(C.x, C.y, C.z, r); }   // (an eighth of a turn: corner on)
  {
    float worst = 0;
    for (vec3 p : {vec3(0.1f, 0.2f, 0.3f), vec3(0.9f, 0.5f, 0.1f), vec3(0.5f, 1.4f, 0.5f)})
      worst = std::max(worst, glm::length(placeLocal(w, C, placeWorld(w, C, p)) - p));
    check(worst < 1e-4f, "placeLocal undoes placeWorld");
    check(near3(placeWorld(w, C, vec3(0.5f, 0, 0.5f)), vec3(C) + vec3(0.5f, 0, 0.5f)), "a turn alone keeps the middle where it was");
    check(std::fabs(placeYaw(w, C) - PI / 4) < 1e-5f, "its turn: an eighth");
  }

  printf("[the crosshair meets the turned chest itself]\n");
  {
    std::vector<PixBox> own;
    const bool shaped = worldBoxes(w, C.x, C.y, C.z, chest, SHAPE_SELECT | SHAPE_UNPLACED, own) && !own.empty();
    check(shaped, "a chest has its own boxes");
    float x0 = 16, z0 = 16; for (auto& b : own) { x0 = std::min(x0, b.x0); z0 = std::min(z0, b.z0); }
    // straight down at a corner of the cell: the corner-on chest isn't there (the box round it was)
    const RayHit corner = raycastBlocks(w, glm::dvec3(C.x + 0.07, C.y + 2.5, C.z + 0.07), vec3(0, -1, 0), 6);
    check(corner.hit && corner.block != C, strFormat("down past the cell's corner (its own box from %.0f, %.0f px): through to the floor", x0, z0));
    // straight down at its middle: its lid, facing up
    const RayHit mid = raycastBlocks(w, glm::dvec3(C.x + 0.5, C.y + 2.5, C.z + 0.5), vec3(0, -1, 0), 6);
    check(mid.hit && mid.block == C && mid.normal == ivec3(0, 1, 0), "down at its middle: its top");
    // along a side toward its middle, low: met on the face turned toward the ray (its nearest of the six)
    const RayHit side = raycastBlocks(w, glm::dvec3(C.x - 1.5, C.y + 0.3, C.z + 0.5), vec3(1, 0, 0), 6);
    check(side.hit && side.block == C && side.normal.x == -1, "from the west, low: its west-facing side");
    // where the ray first goes into its turned boxes, marched in thousandths (not by the ray code), and where the box round
    // them would have met it
    float first = -1;
    for (int i = 0; i < 1000 && first < 0; i++) {
      const vec3 q = vec3(C.x + i / 1000.f, C.y + 0.3f, C.z + 0.5f), l = placeLocal(w, C, q) * 16.f;
      for (auto& b : own) if (l.x > b.x0 && l.x < b.x1 && l.y > b.y0 && l.y < b.y1 && l.z > b.z0 && l.z < b.z1) first = i / 1000.f;
    }
    std::vector<PixBox> round; worldBoxes(w, C.x, C.y, C.z, chest, SHAPE_SELECT, round);
    float roundX = 1; for (auto& b : round) roundX = std::min(roundX, std::max(0.f, b.x0 / 16.f));
    check(side.hit && first >= 0 && std::fabs((side.point.x - C.x) - first) < 0.01f && first > roundX + 0.05f,
          strFormat("met where it is, %.3f into the cell (marched: %.3f; the box round it: %.3f)", side.point.x - C.x, first, roundX));
  }

  printf("[a station's own frame goes through its placement]\n");
  {
    const int f = handsFacing(w, C);
    float worst = 0;
    for (vec3 p : {vec3(0.2f, 0.6f, 0.1f), vec3(0.7f, 0.3f, 0.9f)}) worst = std::max(worst, glm::length(handsLocal(w, C, f, handsWorld(w, C, f, p)) - p));
    check(worst < 1e-4f, "handsLocal undoes handsWorld");
    const vec3 q(0.25f, 0.5f, 0.75f);
    check(near3(vec3(handsFrame(w, C, f) * vec4(q, 1)), handsWorld(w, C, f, q)), "handsFrame is handsWorld as a matrix (what the renderers draw with)");
    check(near3(handsWorld(w, C, f, q), placeWorld(w, C, handsFromNorth(f, q))), "the facing first, then where it was set down");
  }

  printf("[the crafting table's squares turn and move with it]\n");
  {
    const ivec3 T(10, Y + 1, 10);
    w.setBlock(T.x, T.y, T.z, table);
    PlaceRec r; r.yaw = 3; r.dx = 2; r.dz = -1;
    w.setPlaceRec(T.x, T.y, T.z, r);
    setWorktableGrid(vec4(1, 1, 15, 15) / 16.f);
    int right = 0;
    for (int k = 0; k < 9; k++) {
      RayHit h; h.hit = true; h.block = T; h.id = table; h.normal = ivec3(0, 1, 0); h.point = worktableCellCenter(w, T, k);
      right += worktableCell(w, h) == k;
    }
    check(right == 9, strFormat("each square's middle, turned and moved with the table, is that square (%d of 9)", right));
    RayHit h; h.hit = true; h.block = T; h.id = table; h.normal = ivec3(0, 1, 0);
    h.point = vec3(T) + vec3(0.5f, 1, 0.5f);   // (the cell's middle: off the table's middle, it was moved)
    const int unturnedMid = worktableCell(w, h);
    h.point = placeWorld(w, T, vec3(0.5f, 1, 0.5f));
    check(worktableCell(w, h) == 4, strFormat("the table's own middle is its middle square (the cell's middle: square %d)", unturnedMid));
    // the recipe read the way you face it across the turned table: nine iron ingots make a block from any side
    for (int c = 0; c < 9; c++) { P->inv[0] = ItemStack("iron_ingot", 1); P->selected = 0; worktablePut(*L, *P, w, T, c, P->held()); }
    bool any = false; for (float yaw : {0.f, 1.f, 2.5f, 4.f}) any = any || (bool)worktableMatch(w, T, yaw, false);
    check(any, "a full grid on the turned table makes its thing");
  }

  printf("[walking up to a turned table]\n");
  {   // a table turned a sixteenth of a turn: what's bumped stays in its own cell, so you come up against it cleanly
    const ivec3 D(12, Y + 1, 12);
    w.setBlock(D.x, D.y, D.z, table);
    { PlaceRec r; r.yaw = 1; w.setPlaceRec(D.x, D.y, D.z, r); }
    P->pos = vec3(D.x + 2.6f, Y + 1, D.z + 0.5f); P->vel = vec3(0); P->yaw = 1.5707963f; P->pitch = 0;   // (looking toward -x, at its side)
    float worstJump = 0, lastX = P->pos.x, minX = 1e9f;
    for (int t = 0; t < 90; t++) {
      PlayerInput in; in.mz = -1; P->move(w, in, 1 / 60.f, MoveOpts{});
      if (t > 50) worstJump = std::max(worstJump, std::fabs(P->pos.x - lastX));
      lastX = P->pos.x; minX = std::min(minX, P->pos.x - P->w);
    }
    check(minX >= D.x + 1 - 0.02f && P->pos.x - P->w <= D.x + 1 + 0.03f && worstJump < 0.005f && std::fabs(P->pos.y - (Y + 1)) < 0.01f,
          strFormat("pressing against a turned table's side stops you at its cell, still (%.3f from it, nearest %.3f, moved %.4f a frame, %.3f up)", P->pos.x - P->w - (D.x + 1), minX - (D.x + 1), worstJump, P->pos.y - (Y + 1)));
    // and along its side, still pressing against it (its corners turned out past its cell had caught you and shoved you)
    float worstX = 0; const float x0 = P->pos.x;
    for (int t = 0; t < 96; t++) {   // (back and forth along its side, a few steps each way: never past its ends)
      PlayerInput in; in.mz = -0.3f; in.mx = (t / 12) % 2 ? -0.35f : 0.35f; P->move(w, in, 1 / 60.f, MoveOpts{});
      if (std::fabs(P->pos.z - (D.z + 0.5f)) < 0.45f) worstX = std::max(worstX, std::fabs(P->pos.x - x0));
    }
    check(worstX < 0.03f && std::fabs(P->pos.y - (Y + 1)) < 0.01f, strFormat("walking along it you slide by smoothly, not shoved off it or up onto it (%.3f off, %.3f up)", worstX, P->pos.y - (Y + 1)));
  }

  printf("[walking up against a bench]\n");
  {   // a bench, square or turned, walked into from each side: it stops you as a block does, never lifting you onto its seat
      // and over its back in sudden hops
    const ivec3 D(20, Y + 1, 20);
    float worstUp = 0; int tried = 0;
    for (int variant = 0; variant < 2; variant++) for (int meta = 0; meta < 4; meta++) for (int dir = 0; dir < 8; dir += 2) {
      for (int x = -5; x <= 5; x++) for (int z = -5; z <= 5; z++) { w.setBlock(D.x + x, D.y - 1, D.z + z, reg().blockId("stone")); for (int y = 0; y < 4; y++) w.setBlock(D.x + x, D.y + y, D.z + z, AIR); w.setPlaceRec(D.x + x, D.y, D.z + z, PlaceRec{}); }
      w.setBlock(D.x, D.y, D.z, reg().blockId("oak_bench"), (u8)meta);
      PlaceRec r; if (variant) r.yaw = 2; w.setPlaceRec(D.x, D.y, D.z, r);
      const float a = dir * 0.7853982f;
      P->pos = vec3(D.x + 0.5f + std::sin(a) * 2.2f, Y + 1, D.z + 0.5f + std::cos(a) * 2.2f); P->vel = vec3(0); P->yaw = a; P->pitch = 0;
      for (int t = 0; t < 90; t++) { PlayerInput in; in.mz = -1; P->move(w, in, 1 / 60.f, MoveOpts{}); worstUp = std::max(worstUp, P->pos.y - (Y + 1)); }
      tried++;
    }
    check(worstUp < 0.02f, strFormat("walking up against a bench from any side stops you at it, never lifted onto it (%d tries; %.2f up at the most)", tried, worstUp));
    w.setBlock(D.x, D.y, D.z, AIR); w.setPlaceRec(D.x, D.y, D.z, PlaceRec{});
  }
  if (getenv("DQ_WALK_SURVEY")) {   // walking into tables and benches every way: where it pushes, jumps or jitters
    printf("[walking into furniture]\n");
    { const ivec3 D(20, Y + 1, 20); for (int m = 0; m < 4; m++) { w.setBlock(D.x, D.y, D.z, reg().blockId("oak_bench"), (u8)m); w.setPlaceRec(D.x, D.y, D.z, PlaceRec{}); std::vector<AABB> bx; blockBoxes(w, D.x, D.y, D.z, bx);
      printf("  bench meta %d boxes:", m); for (auto& b : bx) printf(" [%.2f %.2f %.2f - %.2f %.2f %.2f]", b.lo.x - D.x, b.lo.y - D.y, b.lo.z - D.z, b.hi.x - D.x, b.hi.y - D.y, b.hi.z - D.z); printf("\n"); } }
    for (const char* key : {"crafting_table", "oak_bench", "oak_table", "smithing_table", "fletching_table", "cartography_table"}) {
      const BlockId id = reg().blockId(key);
      for (int variant = 0; variant < 4; variant++) for (int dir = 0; dir < 8; dir++) for (int meta = 0; meta < 4; meta += (key == std::string("oak_bench") ? 1 : 4)) {
        const ivec3 D(20, Y + 1, 20);
        for (int x = -5; x <= 5; x++) for (int z = -5; z <= 5; z++) { w.setBlock(D.x + x, D.y - 1, D.z + z, reg().blockId("stone")); for (int y = 0; y < 4; y++) w.setBlock(D.x + x, D.y + y, D.z + z, AIR); w.setPlaceRec(D.x + x, D.y, D.z + z, PlaceRec{}); }
        w.setBlock(D.x, D.y, D.z, id, (u8)meta);
        PlaceRec r; if (variant == 1) r.yaw = 2; if (variant == 2) { r.dx = 3; r.dz = -2; } if (variant == 3) { r.yaw = 5; r.dx = -2; }
        w.setPlaceRec(D.x, D.y, D.z, r);
        const float a = dir * 0.7853982f;   // (from that side, walking toward its middle)
        P->pos = vec3(D.x + 0.5f + std::sin(a) * 2.2f, Y + 1, D.z + 0.5f + std::cos(a) * 2.2f); P->vel = vec3(0); P->yaw = a; P->pitch = 0;
        float maxUp = 0, prevD = 1e9f; int reversals = 0, lastSign = 0; float worstStep = 0; vec3 last = P->pos;
        for (int t = 0; t < 150; t++) {
          PlayerInput in; in.mz = -1; P->move(w, in, 1 / 60.f, MoveOpts{});
          maxUp = std::max(maxUp, P->pos.y - (Y + 1));
          const float d = std::hypot(P->pos.x - (D.x + 0.5f), P->pos.z - (D.z + 0.5f));
          if (t > 40) { const int sg = d > prevD + 1e-4f ? 1 : d < prevD - 1e-4f ? -1 : 0; if (sg && lastSign && sg != lastSign) reversals++; if (sg) lastSign = sg; worstStep = std::max(worstStep, glm::distance(P->pos, last)); }
          prevD = d; last = P->pos;
        }
        if (maxUp > 0.05f || reversals > 2 || worstStep > 0.06f)
          printf("     %s meta %d variant %d from %d: up %.2f, %d back-and-forths, biggest step %.3f, ends %.2f from it\n", key, meta, variant, dir, maxUp, reversals, worstStep, prevD);
      }
    }
  }
  printf("\n%d passed, %d failed\n", passes, fails);
  return fails;
}
