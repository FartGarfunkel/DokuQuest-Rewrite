// tools/test_smooth_move.cpp — headless checks for moving over a Smooth world's land (sim/land_physics.h): going down
// steep slopes and off ledges, dropping into hollows, standing on the land as it is drawn (not sunk into it), and never
// being laid down to crawl on open land. Run: build/test_smooth_move (exit code = failures)
//   --survey <world folder>  walks a saved world's land round a point (--at x z, --r blocks) and lists where a body sinks
//                            into the drawn land, is laid down, or gets nowhere going downhill (a copy: it is opened to write)
//   ... --trace x y z yaw [--ticks n]  one walk there tick by tick, then the land's cells and the boxes round where it ends
#include "core/init.h"
#include "core/registry.h"
#include "sim/level.h"
#include "sim/events.h"
#include "common/threadpool.h"
#include "world/world.h"
#include "world/dims.h"
#include "world/land.h"
#include "world/shapes.h"
#include "sim/dyntree.h"
#include "world/dirs.h"
#include "sim/land_physics.h"
#include "sim/physics.h"
#include "sim/player.h"
#include "sim/controller.h"
#include "sim/creature.h"
#include "common/fs.h"
#include <map>
#include <functional>
#include <thread>
#include <cstdio>
#include <cmath>
#include <algorithm>

using namespace dq;
static int fails = 0, passes = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }

// The height of the land AS DRAWN (the surface net of render/land_mesh.h, from world/land.h landDualVertex) under (px, pz):
// the highest point of it at or below yTop, looking down `depth` blocks; -INFINITY if none. Only faces whose normal
// points up count (a top, not the underside of an overhang).
static float drawnTop(const World& w, float px, float yTop, float pz, float depth = 4.f) {
  auto D = [&](int x, int y, int z) { return w.getDens(x, y, z); };
  const int cx = (int)std::floor(px), cz = (int)std::floor(pz);
  float best = -INFINITY;
  auto tri = [&](const float a[3], const float b[3], const float c[3]) {
    const float d = (b[2] - c[2]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[2] - c[2]);
    if (std::fabs(d) < 1e-9f) return;
    const float u = ((b[2] - c[2]) * (px - c[0]) + (c[0] - b[0]) * (pz - c[2])) / d, v = ((c[2] - a[2]) * (px - c[0]) + (a[0] - c[0]) * (pz - c[2])) / d;
    if (u < -1e-4f || v < -1e-4f || u + v > 1 + 1e-4f) return;
    const float y = u * a[1] + v * b[1] + (1 - u - v) * c[1];
    if (y <= yTop && y > best) best = y;
  };
  for (int y = (int)std::floor(yTop) + 1; y >= (int)std::floor(yTop - depth) - 1; y--) for (int z = cz - 2; z <= cz + 2; z++) for (int x = cx - 2; x <= cx + 2; x++) {
    const i8 a = D(x, y, z);
    for (int ax = 0; ax < 3; ax++) {
      const int nx = x + (ax == 0), ny = y + (ax == 1), nz = z + (ax == 2);
      const i8 b = D(nx, ny, nz);
      if (a == LAND_CUBE || b == LAND_CUBE || landInside(a) == landInside(b)) continue;
      if (ax == 1 && !landInside(a)) continue;   // (land over open: an underside)
      // the 4 dual cells round the face between the two cells
      float q[4][3]; bool ok = true;
      for (int k = 0; k < 4 && ok; k++) {
        const int i = k & 1, j = (k >> 1) & 1;
        const int dx = ax == 0 ? x : x - 1 + i, dy = ax == 1 ? y : (ax == 0 ? y - 1 + i : y - 1 + j), dz = ax == 2 ? z : z - 1 + j;
        ok = landDualVertex(D, dx, dy, dz, q[k]);
      }
      if (!ok) continue;
      tri(q[0], q[1], q[3]); tri(q[0], q[3], q[2]);
    }
  }
  return best;
}

static bool loadAround(World& w, vec3 p, int r) {
  const int pcx = (int)std::floor(p.x) >> 4, pcz = (int)std::floor(p.z) >> 4;
  for (int i = 0; i < 60000; i++) {   // (up to five minutes: a chunk of new land takes a second or two to make)
    w.stream({{p, r, false}}, 20);
    bool all = true;
    for (int dz = -r; dz <= r && all; dz++) for (int dx = -r; dx <= r && all; dx++) if (dx * dx + dz * dz <= r * r) all = w.chunk(dimOfY((int)p.y), pcx + dx, pcz + dz) != nullptr;
    if (all) return true;
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  return false;
}

static Player* spawnAt(Level& lv, vec3 at, float yaw = 0) {
  for (auto& e : lv.entities()) if (dynamic_cast<Player*>(e.get())) e->removed = true;
  auto p = std::make_unique<Player>(); p->name = "Walker"; p->pos = at; p->yaw = yaw; p->pitch = 0;
  return static_cast<Player*>(lv.spawn(std::move(p)));
}

// ---- a saved world's land walked over: where it goes wrong ----
static int survey(const std::string& folder, float ax, float az, int r, ThreadPool& pool, EventBus& bus) {
  auto lv = Level::open(folder, &pool, &bus);
  if (!lv) { printf("not a world: %s\n", folder.c_str()); return 1; }
  World& w = lv->world();
  const float B = (float)dimBase(DIM_OVERWORLD);
  printf("survey %s smooth=%d round %.0f %.0f r %d\n", folder.c_str(), (int)w.smooth, ax, az, r);
  if (!loadAround(w, vec3(ax, B + 70, az), r / 16 + 3)) { printf("the land did not load\n"); return 1; }
  int n = 0, sunkN = 0, crawlN = 0, hungN = 0, floatN = 0, sneakN = 0;
  for (float z = az - r; z <= az + r; z += 3.f) for (float x = ax - r; x <= ax + r; x += 3.f) {
    const float g = landSurfaceBelow(w, x, B + 250, z, 250);
    if (!(g > -INFINITY)) continue;
    if (reg().tLiquid[w.getBlock((int)std::floor(x), (int)std::floor(g + 0.6f), (int)std::floor(z))]) continue;
    n++;
    // standing: let it settle, then compare the feet with the land as drawn
    Player* P = spawnAt(*lv, vec3(x, g + 0.3f, z));
    for (int t = 0; t < 40; t++) { PlayerInput in; P->move(w, in, 1 / 60.f, MoveOpts{}); }
    const float dt = drawnTop(w, P->pos.x, P->pos.y + 1.5f, P->pos.z);
    if (P->crawling) { crawlN++; if (crawlN <= 8) printf("  laid down standing at %.1f %.1f %.1f\n", P->pos.x, P->pos.y, P->pos.z); }
    if (dt > -INFINITY && dt - P->pos.y > 0.25f) { sunkN++; if (sunkN <= 12) printf("  sunk %.2f at %.2f %.2f %.2f (walked top %.2f, drawn top %.2f) onGround %d\n", dt - P->pos.y, P->pos.x, P->pos.y, P->pos.z, landSurfaceBelow(w, P->pos.x, P->pos.y + 1.5f, P->pos.z, 4), dt, (int)P->onGround); }
    if (dt > -INFINITY && P->pos.y - dt > 0.25f && P->onGround) { floatN++; if (floatN <= 6) printf("  floating %.2f at %.2f %.2f %.2f\n", P->pos.y - dt, P->pos.x, P->pos.y, P->pos.z); }
    {   // sneaking along for a second
      Player* Q = spawnAt(*lv, vec3(x, g + 0.05f, z), 0.4f);
      for (int t = 0; t < 20; t++) { PlayerInput in; Q->move(w, in, 1 / 60.f, MoveOpts{}); }
      const vec3 a0 = Q->pos;
      for (int t = 0; t < 60; t++) { PlayerInput in; in.mz = -1; in.sneak = true; Q->move(w, in, 1 / 60.f, MoveOpts{}); }
      if (glm::distance(vec2(a0.x, a0.z), vec2(Q->pos.x, Q->pos.z)) < 0.3f) { sneakN++; if (sneakN <= 4) printf("  sneaking gets nowhere at %.1f %.1f %.1f\n", a0.x, a0.y, a0.z); }
    }
    // walking 8 ways for 2 s each: getting nowhere where the land ahead goes down is being hung up
    for (int d = 0; d < 8; d++) {
      const float yaw = d * 0.7853982f;
      Player* Q = spawnAt(*lv, vec3(x, g + 0.05f, z), yaw);
      vec3 last = Q->pos; int still = 0; bool crawled = false;
      for (int t = 0; t < 150; t++) {
        PlayerInput in; in.mz = -1; Q->move(w, in, 1 / 60.f, MoveOpts{});
        crawled = crawled || Q->crawling;
        if (t % 30 == 29) {
          const float moved = glm::distance(vec2(last.x, last.z), vec2(Q->pos.x, Q->pos.z)), fell = last.y - Q->pos.y;
          if (moved < 0.25f && fell < 0.25f) {
            // what's ahead: the land 0.7 on, is it lower than a step up from here and is there room over it?
            const float hx = Q->pos.x - std::sin(yaw) * 0.7f, hz = Q->pos.z - std::cos(yaw) * 0.7f;
            const float ahead = landSurfaceBelow(w, hx, Q->pos.y + 1.2f, hz, 6);
            const bool room = !landInsideAt(w, hx, std::max(ahead, Q->pos.y) + 1.f, hz) && !collides(w, hx - 0.3, std::max(ahead, Q->pos.y) + 0.05, hz - 0.3, hx + 0.3, std::max(ahead, Q->pos.y) + 1.8, hz + 0.3);
            if (ahead < Q->pos.y - 0.1f && room && ++still >= 1) {
              hungN++;
              if (hungN <= 25) printf("  hung up at %.2f %.2f %.2f yaw %.2f (land ahead %.2f lower) onGround %d crawl %d hang %d vel %.2f %.2f %.2f from %.2f %.2f %.2f\n", Q->pos.x, Q->pos.y, Q->pos.z, yaw, Q->pos.y - ahead, (int)Q->onGround, (int)Q->crawling, (int)(bool)Q->hang, Q->vel.x, Q->vel.y, Q->vel.z, x, g + 0.05f, z);
              break;
            }
          }
          last = Q->pos;
        }
      }
      if (crawled) { crawlN++; if (crawlN <= 8) printf("  laid down walking from %.1f %.1f %.1f yaw %.2f, now %.1f %.1f %.1f\n", x, g, z, yaw, Q->pos.x, Q->pos.y, Q->pos.z); }
    }
  }
  printf("survey: %d spots, %d sunk, %d floating, %d laid down, %d hung up, %d sneaking nowhere\n", n, sunkN, floatN, crawlN, hungN, sneakN);
  for (auto& e : lv->entities()) if (dynamic_cast<Player*>(e.get())) e->removed = true;
  return 0;
}

// every ladder run round a point of a saved world (--survey <folder> --ladders --at x z --r n): let go at its top, a little
// to each side of the cell's middle; does a body get to its foot?
static int ladders(const std::string& folder, float ax, float az, int r, ThreadPool& pool, EventBus& bus) {
  auto lv = Level::open(folder, &pool, &bus);
  if (!lv) return 1;
  World& w = lv->world();
  const int B = dimBase(DIM_OVERWORLD);
  if (!loadAround(w, vec3(ax, B + 70, az), r / 16 + 2)) { printf("the land did not load\n"); return 1; }
  const BlockId ladder = reg().blockId("ladder");
  int runs = 0, drops = 0, held = 0, inLand = 0;
  for (int x = (int)ax - r; x <= (int)ax + r; x++) for (int z = (int)az - r; z <= (int)az + r; z++) for (int y = B + 250; y > B + 2; y--) {
    if (w.getBlock(x, y, z) != ladder || w.getBlock(x, y + 1, z) == ladder) continue;
    int foot = y; while (w.getBlock(x, foot - 1, z) == ladder) foot--;
    if (y - foot < 3) continue;
    runs++;
    int land = 0; for (int d = 0; d < 4; d++) land += landInside(w.getDens(x + (d == 0) - (d == 1), y - 1, z + (d == 2) - (d == 3)));
    inLand += land > 0;
    for (int k = 0; k < 4; k++) {
      Player* Q = spawnAt(*lv, vec3(x + 0.5f + ((k & 1) ? 0.15f : -0.15f), y - 0.9f, z + 0.5f + ((k & 2) ? 0.15f : -0.15f)));   // (its head just under the top of the run: whatever caps the shaft is over it)
      for (int t = 0; t < 60 * 12 && Q->pos.y > foot + 0.3f; t++) { Q->contacts = sampleContacts(w, *Q, Q->eye); Q->move(w, PlayerInput{}, 1 / 60.f, MoveOpts{}); }
      drops++;
      const bool lip = Q->onGround && collides(w, Q->pos.x - 0.3, Q->pos.y - 0.05, Q->pos.z - 0.3, Q->pos.x + 0.3, Q->pos.y - 0.001, Q->pos.z + 0.3);
      if (Q->pos.y > foot + 0.3f && !lip) { held++; if (held <= 12) printf("  held at %.2f %.2f %.2f on the ladder %d %d..%d %d (%d land cells by its top)\n", Q->pos.x, Q->pos.y, Q->pos.z, x, foot, y, z, land); }
    }
  }
  printf("ladders: %d runs (%d with land beside the top), %d drops, %d held part way\n", runs, inLand, drops, held);
  for (auto& e : lv->entities()) if (dynamic_cast<Player*>(e.get())) e->removed = true;
  return 0;
}

// one walk traced tick by tick (--trace x y z yaw, in a --survey world)
static int trace(const std::string& folder, vec3 at, float yaw, int ticks, ThreadPool& pool, EventBus& bus) {
  auto lv = Level::open(folder, &pool, &bus);
  if (!lv) return 1;
  World& w = lv->world();
  if (!loadAround(w, at, 3)) { printf("the land did not load\n"); return 1; }
  Player* Q = spawnAt(*lv, at, yaw);
  for (int t = 0; t < ticks; t++) {
    PlayerInput in; in.mz = -1; Q->move(w, in, 1 / 60.f, MoveOpts{});
    const float top = landSurfaceBelow(w, Q->pos.x, Q->pos.y + 0.6f, Q->pos.z, 4), dr = drawnTop(w, Q->pos.x, Q->pos.y + 0.6f, Q->pos.z);
    printf("%3d pos %.3f %.3f %.3f vel %.2f %.2f %.2f gnd %d wall %d hang %d climb %d crawl %d | walked top %.3f drawn %.3f field %.2f\n", t, Q->pos.x, Q->pos.y, Q->pos.z, Q->vel.x, Q->vel.y, Q->vel.z,
           (int)Q->onGround, (int)Q->hitWall, (int)(bool)Q->hang, (int)(bool)Q->climb, (int)Q->crawling, top, dr, landField(w, Q->pos.x, Q->pos.y + 0.05f, Q->pos.z));
  }
  const int bx = (int)std::floor(Q->pos.x), by = (int)std::floor(Q->pos.y), bz = (int)std::floor(Q->pos.z);
  for (int y = by + 2; y >= by - 2; y--) {
    printf("y %d:", y);
    for (int z = bz - 2; z <= bz + 2; z++) { printf("  |"); for (int x = bx - 2; x <= bx + 2; x++) printf(" %4d", (int)w.getDens(x, y, z)); }
    printf("\n");
  }
  for (int y = by + 2; y >= by - 2; y--) for (int z = bz - 1; z <= bz + 1; z++) for (int x = bx - 1; x <= bx + 1; x++) if (w.getDens(x, y, z) == LAND_CUBE || (!landInside(w.getDens(x, y, z)) && w.getBlock(x, y, z) != AIR)) printf("  %d %d %d: %s\n", x, y, z, reg().block(w.getBlock(x, y, z)).key.c_str());
  {
    std::vector<DBox> bs;
    gatherBoxes(w, Q->pos.x - 0.4, Q->pos.y - 0.1, Q->pos.z - 0.4, Q->pos.x + 0.4, Q->pos.y + 1.9, Q->pos.z + 0.4, bs);
    for (auto& b : bs) printf("  box %.2f %.2f %.2f .. %.2f %.2f %.2f: %s phys %s\n", b.x0, b.y0, b.z0, b.x1, b.y1, b.z1, reg().block(w.getBlock((int)std::floor(b.x0), (int)std::floor(b.y0), (int)std::floor(b.z0))).key.c_str(),
                               reg().block(w.getBlockPhys((int)std::floor(b.x0), (int)std::floor(b.y0), (int)std::floor(b.z0))).key.c_str());
  }
  Q->removed = true;
  return 0;
}

// built floors round a point of a saved world (--survey <folder> --floors --at x z --r n): every open cell over a cube (a
// dungeon's or a house's floor) with room over it; where the walk finds land in it (an invisible bump), what's round it
static int floors(const std::string& folder, float ax, float az, int r, ThreadPool& pool, EventBus& bus) {
  auto lv = Level::open(folder, &pool, &bus);
  if (!lv) { printf("not a world: %s\n", folder.c_str()); return 1; }
  World& w = lv->world();
  const int B = dimBase(DIM_OVERWORLD);
  if (!loadAround(w, vec3(ax, B + 70, az), r / 16 + 3)) { printf("the land did not load\n"); return 1; }
  const Registry& R = reg();
  int n = 0, bumps = 0; std::map<std::string, int> why;
  for (int z = (int)az - r; z <= (int)az + r; z++) for (int x = (int)ax - r; x <= (int)ax + r; x++) for (int y = B + 1; y < B + 250; y++) {
    const BlockId fl = w.getBlock(x, y - 1, z), here = w.getBlock(x, y, z), up = w.getBlock(x, y + 1, z);
    if (!fl || !R.tSolid[fl] || w.getDens(x, y - 1, z) != LAND_CUBE) continue;   // (a built floor)
    if ((here && R.tSolid[here]) || (up && R.tSolid[up]) || R.tLiquid[here]) continue;
    n++;
    const float top = landSurfaceBelow(w, x + 0.5f, y + 1.2f, z + 0.5f, 1.4f);
    const bool in = landInsideAt(w, x + 0.5f, y + 0.3f, z + 0.5f);
    if ((top > -INFINITY && top > y + 0.05f) || in) {
      bumps++;
      std::string k = R.block(here).key + " dens " + std::to_string((int)w.getDens(x, y, z));
      for (int d = 0; d < 4; d++) { static const int DX4[4] = {1, -1, 0, 0}, DZ4[4] = {0, 0, 1, -1}; const int nx = x + DX4[d], nz = z + DZ4[d]; const i8 dn = w.getDens(nx, y, nz); if (landInside(dn)) k += " | beside: " + R.block(w.getBlock(nx, y, nz)).key + " " + std::to_string((int)dn); }
      why[k]++;
      if (bumps <= 10) printf("  bump at %d %d %d over %s: land top %.2f, inside %d; cell %s\n", x, y, z, R.block(fl).key.c_str(), top - y, (int)in, k.c_str());
    }
  }
  printf("floors: %d open cells over built floors, %d with land in them\n", n, bumps);
  {   // walking across built floors: on a flat floor the body should never rise (an invisible bump lifts it)
    int walks = 0, rises = 0;
    for (int z = (int)az - r; z <= (int)az + r; z += 2) for (int x = (int)ax - r; x <= (int)ax + r; x += 2) for (int y = B + 1; y < B + 250; y++) {
      const BlockId fl = w.getBlock(x, y - 1, z), here = w.getBlock(x, y, z), up = w.getBlock(x, y + 1, z);
      if (!fl || !R.tSolid[fl] || w.getDens(x, y - 1, z) != LAND_CUBE || (here && R.tSolid[here]) || (up && R.tSolid[up]) || R.tLiquid[here]) continue;
      for (int d = 0; d < 4; d++) {
        // (only along a run of flat floor two blocks on: the floor ahead is a cube at the same height, room over it)
        static const int DX4[4] = {1, -1, 0, 0}, DZ4[4] = {0, 0, 1, -1};
        bool flat = true;
        for (int s = 1; s <= 2 && flat; s++) {
          const int fx = x + DX4[d] * s, fz = z + DZ4[d] * s; const BlockId f2 = w.getBlock(fx, y - 1, fz), h2 = w.getBlock(fx, y, fz), u2 = w.getBlock(fx, y + 1, fz);
          flat = f2 && R.tSolid[f2] && w.getDens(fx, y - 1, fz) == LAND_CUBE && !(h2 && R.tSolid[h2]) && !(u2 && R.tSolid[u2]) && !R.tLiquid[h2] && !w.getBlock(fx, y, fz);
        }
        if (!flat || w.getBlock(x, y, z)) continue;
        walks++;
        const float yaw = std::atan2(-(float)DX4[d], -(float)DZ4[d]);
        Player* Q = spawnAt(*lv, vec3(x + 0.5f, y + 0.001f, z + 0.5f), yaw);
        float hi = Q->pos.y; vec3 at = Q->pos;
        for (int t = 0; t < 40; t++) { PlayerInput in; in.mz = -1; Q->move(w, in, 1 / 60.f, MoveOpts{}); if (Q->pos.y > hi) { hi = Q->pos.y; at = Q->pos; } if (glm::distance(vec2(Q->pos.x, Q->pos.z), vec2(x + 0.5f, z + 0.5f)) > 1.6f) break; }
        Q->removed = true;
        if (hi - (y + 0.001f) > 0.06f) { rises++; if (rises <= 10) printf("  walking %d from %d %d %d rose %.2f at %.2f %.2f %.2f\n", d, x, y, z, hi - y, at.x, at.y, at.z); }
      }
    }
    printf("floors walked: %d runs, %d rose\n", walks, rises);
  }
  int shown = 0; for (auto& [k, c] : why) if (shown++ < 12) printf("   %d x %s\n", c, k.c_str());
  return 0;
}

// ---- a saved world's caves: jumping up at their walls, every way, from every floor; where the body ends up in the land ----
static int jumps(const std::string& folder, float ax, float ay, float az, int r, ThreadPool& pool, EventBus& bus) {
  auto lv = Level::open(folder, &pool, &bus);
  if (!lv) { printf("not a world: %s\n", folder.c_str()); return 1; }
  World& w = lv->world();
  if (!loadAround(w, vec3(ax, ay, az), r / 16 + 2)) { printf("the land did not load\n"); return 1; }
  int spots = 0, bad = 0, grabbed = 0;
  if (getenv("DQ_WATER_SURVEY")) {   // water standing with an open side (air beside it, not held by land or a block) on the land
    int n = 0, open = 0; std::map<int, int> byMeta; std::vector<std::string> eg;
    const BlockId water = reg().blockId("water");
    for (int z = (int)az - r; z <= (int)az + r; z++) for (int x = (int)ax - r; x <= (int)ax + r; x++) for (int y = (int)ay - 60; y < (int)ay + 60; y++) {
      if (w.getBlock(x, y, z) != water) continue;
      if (getenv("DQ_WATER_HIGH") && y <= (int)dimBase(DIM_OVERWORLD) + 64) continue;   // (over the sea's level only)
      { bool loaded = true; for (int q = 0; q < 4; q++) if (!w.isLoaded(x + DIRX[q] * 2, y, z + DIRZ[q] * 2)) loaded = false; if (!loaded) continue; }
      n++;
      int sides = 0;
      for (int q = 0; q < 4; q++) { const int nx = x + DIRX[q], nz = z + DIRZ[q]; if (w.getBlock(nx, y, nz) == AIR && !landInside(w.getDens(nx, y, nz)) && (getenv("DQ_WATER_STEP") ? w.getBlock(nx, y - 1, nz) != water : (w.getBlock(nx, y - 1, nz) == AIR && !landInside(w.getDens(nx, y - 1, nz))))) sides++; }   // (over a drop: nothing under the open side either; DQ_WATER_STEP: any open side, over land too)
      if (!sides) continue;
      open++; byMeta[w.getMeta(x, y, z) & 15]++;
      const bool sky = (w.getLight(x, y + 1, z) >> 4) >= 15 && w.getBlock(x, y + 1, z) == AIR;
      if (getenv("DQ_WATER_SKY") && !sky) continue;
      if (eg.size() < 12 && (w.getMeta(x, y, z) & 15) == 0) eg.push_back(strFormat("%d %d %d (open %d, under %s dens %d)", x, y, z, sides, reg().block(w.getBlock(x, y - 1, z)).key.c_str(), (int)w.getDens(x, y - 1, z)));
    }
    printf("%d water cells, %d with an open side\n", n, open);
    for (auto& [m, c] : byMeta) printf("  meta %d: %d\n", m, c);
    for (auto& e : eg) printf("  source open: %s\n", e.c_str());
    return 0;
  }
  if (getenv("DQ_LOG_SURVEY")) {   // the wood round here: drawn round (a growing tree's) or as cubes, by kind
    std::map<std::string, std::array<int, 3>> kinds;   // (round, cube with the branch trait, cube without it)
    std::map<std::string, std::string> where;
    int thickPairs = 0; std::string thickWhere;
    for (int z = (int)az - r; z <= (int)az + r; z++) for (int x = (int)ax - r; x <= (int)ax + r; x++) for (int y = (int)ay - 60; y < (int)ay + 60; y++) {
      const BlockId id = w.getBlock(x, y, z);
      if (!id || !traits(id).logLike) continue;
      const std::string& k = reg().block(id).key;
      const bool br = traits(id).branch, dyn = w.getMeta(x, y, z) & 0x10;
      auto& a = kinds[k]; a[br && dyn ? 0 : br ? 1 : 2]++;
      if (br && dyn && dynRadius(w.getMeta(x, y, z)) >= 8) {   // (a full-thick piece beside another: drawn as a cube, render/tree_mesh.cpp)
        bool fat = false;
        for (int q = 0; q < 4; q++) { const int nx = x + DIRX[q], nz = z + DIRZ[q]; const BlockId nb = w.getBlock(nx, y, nz); if (traits(nb).branch && (w.getMeta(nx, y, nz) & 0x10) && dynRadius(w.getMeta(nx, y, nz)) >= 8) fat = true; }
        if (fat) { thickPairs++; if (thickWhere.empty()) thickWhere = strFormat("%s %d %d %d", k.c_str(), x, y, z); }
      }
      if (!(br && dyn) && !where.count(k)) where[k] = strFormat("%d %d %d", x, y, z);
    }
    for (auto& [k, a] : kinds) printf("  %-28s round %5d  cube(branch) %5d  cube(no branch) %5d  e.g. %s\n", k.c_str(), a[0], a[1], a[2], where.count(k) ? where[k].c_str() : "-");
    printf("  full-thick wood beside full-thick wood (drawn as cubes): %d, e.g. %s\n", thickPairs, thickWhere.c_str());
    return 0;
  }
  if (const char* bk = getenv("DQ_GAPS_UNDER")) {   // "key[,key...]": each of those blocks round here, and the land under it
    std::vector<BlockId> ids; { std::string all = bk; size_t a = 0; while (a <= all.size()) { size_t b = all.find(',', a); if (b == std::string::npos) b = all.size(); if (BlockId id = reg().blockId(all.substr(a, b - a))) ids.push_back(id); a = b + 1; } }
    int n = 0, gapN = 0; std::map<std::string, int> openBelow;
    for (int z = (int)az - r; z <= (int)az + r; z++) for (int x = (int)ax - r; x <= (int)ax + r; x++) for (int y = (int)ay - 40; y < (int)ay + 40; y++) {
      const BlockId id = w.getBlock(x, y, z);
      if (std::find(ids.begin(), ids.end(), id) == ids.end()) continue;
      n++;
      const i8 below = w.getDens(x, y - 1, z), own = w.getDens(x, y, z);
      const float top = landSurfaceBelow(w, x + 0.5f, y + 0.5f, z + 0.5f, 3), dtop = landDrawnTopBelow(w, x + 0.5f, y + 0.5f, z + 0.5f, 3);
      const BlockId bid = w.getBlock(x, y - 1, z);
      if (!landInside(below)) openBelow[reg().block(bid).key + (below == LAND_CUBE ? " (cube)" : "")]++;
      if (getenv("DQ_GAP_FLOWING") && (w.getMeta(x, y, z) & 15) && landInside(below) && !reg().tLiquid[w.getBlock(x, y + 1, z)]) printf("  flowing %s at %d %d %d meta %d\n", reg().block(id).key.c_str(), x, y, z, (int)w.getMeta(x, y, z));
      if (getenv("DQ_GAP_CORNERS") && y - std::max(top, dtop) > 0.15f) {
        float c[4]; for (int q = 0; q < 4; q++) c[q] = landDrawnTopBelow(w, x + (q & 1 ? 0.96f : 0.04f), y + 0.5f, z + (q & 2 ? 0.96f : 0.04f), 3) - y;
        printf("    corners %.2f %.2f %.2f %.2f middle %.2f\n", c[0], c[1], c[2], c[3], dtop - y);
      }
      if (y - std::max(top, dtop) > 0.15f) { gapN++; if (gapN <= 25) printf("  %s at %d %d %d: gap %.2f (blend top %.2f drawn %.2f) below %s dens %d own dens %d\n", reg().block(id).key.c_str(), x, y, z, y - std::max(top, dtop), top - y, dtop - y, reg().block(bid).key.c_str(), (int)below, (int)own); }
    }
    printf("%d found, %d with a gap over 0.15 under them\n", n, gapN);
    for (auto& [k, c] : openBelow) printf("  not land under it: %s x%d\n", k.c_str(), c);
    return 0;
  }
  if (const char* tj = getenv("DQ_TRACE_JUMP")) {   // "x y z yaw": that one jump, tick by tick
    float x, y, z, yaw; if (sscanf(tj, "%f %f %f %f", &x, &y, &z, &yaw) != 4) return 1;
    Player* P = spawnAt(*lv, vec3(x, y + 0.05f, z), yaw);
    for (int t = 0; t < 10; t++) { PlayerInput in; P->move(w, in, 1 / 60.f, MoveOpts{}); }
    for (int t = 0; t < 150; t++) {
      PlayerInput in; in.mz = -1; in.jump = true; P->move(w, in, 1 / 60.f, MoveOpts{});
      const float m = landField(w, P->pos.x, P->pos.y + 0.9f, P->pos.z), hd = landField(w, P->pos.x, P->pos.y + 1.7f, P->pos.z), f = landField(w, P->pos.x, P->pos.y + 0.3f, P->pos.z);
      printf("%3d pos %.3f %.3f %.3f vel %.2f %.2f %.2f gnd %d wall %d ceil %d hang %d crawl %d | field feet %.2f mid %.2f head %.2f top %.2f under %.2f\n", t, P->pos.x, P->pos.y, P->pos.z, P->vel.x, P->vel.y, P->vel.z,
             (int)P->onGround, (int)P->hitWall, (int)P->hitCeiling, (int)(bool)P->hang, (int)P->crawling, f, m, hd, landSurfaceBelow(w, P->pos.x, P->pos.y + 1.f, P->pos.z, 3) - P->pos.y, landSurfaceAbove(w, P->pos.x, P->pos.y + 0.05f, P->pos.z, 3) - P->pos.y);
    }
    return 0;
  }
  for (float z = az - r; z <= az + r; z += 2.f) for (float x = ax - r; x <= ax + r; x += 2.f) for (float y = ay + 16; y > ay - 16; y -= 1.f) {
    const float g = landSurfaceBelow(w, x, y, z, 1.f);
    if (!(g > -INFINITY) || g < y - 1.f) continue;
    if (!landHeadroom(w, x, g, z, PLAYER_H) || collides(w, x - 0.3, g + 0.05, z - 0.3, x + 0.3, g + 1.8, z + 0.3)) continue;
    if (reg().tLiquid[w.getBlock((int)std::floor(x), (int)std::floor(g + 0.5f), (int)std::floor(z))]) continue;
    spots++;
    for (int d = 0; d < 8; d++) {
      const float yaw = d * 0.7853982f;
      Player* P = spawnAt(*lv, vec3(x, g + 0.05f, z), yaw);
      for (int t = 0; t < 10; t++) { PlayerInput in; P->move(w, in, 1 / 60.f, MoveOpts{}); }
      float worst = 0, worstFeet = 0; vec3 at(0); bool hung = false; int deepT = 0;
      for (int t = 0; t < 150; t++) {
        PlayerInput in; in.mz = -1; in.jump = true; P->move(w, in, 1 / 60.f, MoveOpts{});
        hung = hung || P->hang || P->climb;
        const float m = -landField(w, P->pos.x, P->pos.y + 0.9f, P->pos.z), f = -landField(w, P->pos.x, P->pos.y + 0.3f, P->pos.z);
        if (m > 0.2f || f > 0.3f) deepT++;
        if (m > worst) { worst = m; at = P->pos; }
        worstFeet = std::max(worstFeet, f);
      }
      if (hung) grabbed++;
      if (deepT > 3) { bad++; if (bad <= 30) printf("  in the land: from %.2f %.2f %.2f yaw %.2f: %d ticks, middle %.2f deep at %.2f %.2f %.2f (feet %.2f) hung %d crawl %d end %.2f %.2f %.2f\n", x, g, z, yaw, deepT, worst, at.x, at.y, at.z, worstFeet, (int)hung, (int)P->crawling, P->pos.x, P->pos.y, P->pos.z); }
    }
    y = g - 1.8f;   // (on down to the next floor under this one)
  }
  printf("%d floors, %d jumps ended in the land, %d grabbed a ledge\n", spots, bad, grabbed);
  return 0;
}

int main(int argc, char** argv) {
  std::string ud = (fs::temp_directory_path() / "dq-test-smooth-move").string(), surveyDir;
  float ax = 0, az = 0, ay = 0; int r = 32; bool tr = false, lad = false, flo = false, jmp = false; vec3 tAt(0); float tYaw = 0; int tTicks = 60;
  for (int i = 1; i < argc; i++) {
    const std::string a = argv[i];
    if (a == "--userdir" && i + 1 < argc) ud = argv[++i];
    else if (a == "--survey" && i + 1 < argc) surveyDir = argv[++i];
    else if (a == "--at" && i + 2 < argc) { ax = std::stof(argv[i + 1]); az = std::stof(argv[i + 2]); i += 2; }
    else if (a == "--trace" && i + 4 < argc) { tr = true; tAt = vec3(std::stof(argv[i + 1]), std::stof(argv[i + 2]), std::stof(argv[i + 3])); tYaw = std::stof(argv[i + 4]); i += 4; }
    else if (a == "--ticks" && i + 1 < argc) tTicks = std::stoi(argv[++i]);
    else if (a == "--ladders") lad = true;
    else if (a == "--floors") flo = true;
    else if (a == "--jumps" && i + 1 < argc) { jmp = true; ay = std::stof(argv[++i]); }
    else if (a == "--r" && i + 1 < argc) r = std::stoi(argv[++i]);
  }
  std::error_code ec;
  if (surveyDir.empty()) fs::remove_all(ud, ec);
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  ThreadPool pool{4}; EventBus bus;
  if (!surveyDir.empty() && lad) return ladders(surveyDir, ax, az, r, pool, bus);
  if (!surveyDir.empty() && flo) return floors(surveyDir, ax, az, r, pool, bus);
  if (!surveyDir.empty() && jmp) return jumps(surveyDir, ax, ay, az, r, pool, bus);
  if (!surveyDir.empty() && tr) return trace(surveyDir, tAt, tYaw, tTicks, pool, bus);
  if (!surveyDir.empty()) return survey(surveyDir, ax, az, r, pool, bus);

  LevelInfo li; li.name = "SmoothMove"; li.seedText = "smooth"; li.rules = json{{"_v", 1}, {"smoothTerrain", true}};
  auto sl = Level::create(userSub("saves"), li, &pool, &bus);
  World& w = sl->world();
  const int B = dimBase(DIM_OVERWORLD) + 200;   // our own ground, high over the generated land
  for (int i = 0; i < 6000 && !(w.chunk(DIM_OVERWORLD, -3, -3) && w.chunk(DIM_OVERWORLD, 2, 2)); i++) {
    w.stream({{vec3(0, B, 0), 4, false}}, 20); std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  const BlockId stone = reg().blockId("stone"), planks = reg().blockId("planks"), litter = reg().blockId("leaf_litter_red"), leaves = reg().blockId("leaves");
  // land from a signed distance (negative inside) over the test area
  auto build = [&](const std::function<float(float, float, float)>& sd) {
    for (int x = -24; x < 28; x++) for (int z = -30; z < 16; z++) for (int y = B - 8; y < B + 22; y++) {
      const float s = sd(x + 0.5f, y + 0.5f - B, z + 0.5f);
      w.setBlock(x, y, z, s < 0 ? stone : AIR, 0, SetFlags::NoRemesh | SetFlags::NoNotify);
      w.setDens(x, y, z, landEncode(s), SetFlags::NoRemesh | SetFlags::NoNotify);
    }
  };
  // a walk: `secs` of an input; the longest it got nowhere (ticks without a fifth of a block any way), whether it ever
  // hung from a ledge, was laid down, or had the middle of its feet in the land
  struct Walk { int stall = 0; bool hung = false, crawled = false, inside = false; float sink = 0; };
  auto walk = [&](Player* P, float secs, PlayerInput in, Walk* out = nullptr) {
    Walk r; vec3 mark = P->pos; int since = 0;
    for (float t = 0; t < secs; t += 1 / 60.f) {
      P->move(w, in, 1 / 60.f, MoveOpts{});
      in.crawl = false;
      if (glm::distance(mark, P->pos) > 0.2f) { mark = P->pos; since = 0; } else r.stall = std::max(r.stall, ++since);
      r.hung = r.hung || P->hang || P->climb; r.crawled = r.crawled || P->crawling;
      r.inside = r.inside || landInsideAt(w, P->pos.x, P->pos.y + 0.15f, P->pos.z);
      if (P->onGround) { const float d = drawnTop(w, P->pos.x, P->pos.y + 1.f, P->pos.z); if (d > -INFINITY) r.sink = std::max(r.sink, d - P->pos.y); }
    }
    if (out) *out = r;
  };
  PlayerInput fwd; fwd.mz = -1;   // (yaw 0 looks toward -z)

  printf("[down a steep slope and off a ledge]\n");
  {   // a height from z: a top, a slope of about 72 degrees down four blocks, a shelf, a ledge three blocks down, a floor
    auto hgt = [](float z) { return z >= 2 ? 12.f : z >= 0.667f ? 12.f - (2 - z) * 3.f : z >= -3 ? 8.f : 5.f; };
    build([&](float, float y, float z) { const float d = y - hgt(z); return z < 2 && z >= 0.667f ? d * 0.316f : d; });
    Player* P = spawnAt(*sl, vec3(4.5f, B + 12.05f, 5.5f));
    Walk r; walk(P, 6.f, fwd, &r);
    check(P->pos.z < -6 && P->onGround && std::fabs(P->pos.y - (B + 5)) < 0.15f, strFormat("walking down a steep slope and off a ledge, you get to the bottom (now at z %.2f, %.2f over the floor)", P->pos.z, P->pos.y - (B + 5)));
    check(r.stall < 20, strFormat("...without being held up on the way (%d ticks at the longest)", r.stall));
    check(!r.hung && !r.crawled && !r.inside, strFormat("...never hanging, laid down or in the land (hung %d, laid down %d, inside %d)", (int)r.hung, (int)r.crawled, (int)r.inside));
    // the same from a stand on the slope itself, every way but straight up it
    int stuck = 0;
    for (int d = 0; d < 8; d++) {
      Player* Q = spawnAt(*sl, vec3(4.5f, B + hgt(1.3f) + 0.3f, 1.3f), d * 0.7853982f);
      walk(Q, 0.5f, PlayerInput{});
      const vec3 a0 = Q->pos; Walk q; walk(Q, 1.5f, fwd, &q);
      const bool uphill = std::cos(Q->yaw) < -0.5f;   // (yaw pi looks toward +z: up the slope, too steep to walk)
      if (!uphill && glm::distance(a0, Q->pos) < 1.f) { stuck++; printf("     held on the slope heading %d: %.2f %.2f %.2f -> %.2f %.2f %.2f\n", d, a0.x, a0.y - B, a0.z, Q->pos.x, Q->pos.y - B, Q->pos.z); }
    }
    check(stuck == 0, strFormat("standing on a steep slope you can walk off it across and down (%d headings held)", stuck));
    // up it: too steep to walk
    Player* J = spawnAt(*sl, vec3(4.5f, B + 8.05f, -1.f), 3.14159265f);
    Walk u; walk(J, 3.f, fwd, &u);
    check(J->pos.y < B + 9.2f && !u.hung && !u.inside, strFormat("a slope that steep isn't walked up (%.2f up)", J->pos.y - (B + 8)));
  }

  printf("[dropping into a cave]\n");
  {   // flat ground with a shaft three across and eight deep; at its foot a passage (2.2 high) that goes on lower (1.1 high)
    auto open = [](float x, float y, float z) {
      const float sx = 1.5f - std::fabs(x - 4.5f);
      const float shaft = std::min({sx, 1.5f - std::fabs(z + 3.f), y - 4.f});
      const float hall = std::min({sx, std::min(z + 12.f, -1.5f - z), std::min(y - 4.f, 6.2f - y)});
      const float low = std::min({sx, std::min(z + 20.f, -11.5f - z), std::min(y - 4.f, 5.1f - y)});
      return std::max({shaft, hall, low});
    };
    build([&](float x, float y, float z) { return std::max(y - 12.f, open(x, y, z)); });
    Player* P = spawnAt(*sl, vec3(4.5f, B + 12.05f, 1.5f));
    Walk r; walk(P, 4.f, fwd, &r);
    check(P->onGround && std::fabs(P->pos.y - (B + 4)) < 0.2f && !r.hung, strFormat("walking into a shaft you drop to its foot (%.2f over it, hung %d, at z %.2f)", P->pos.y - (B + 4), (int)r.hung, P->pos.z));
    walk(P, 2.5f, fwd, &r);
    check(P->pos.z < -9 && !P->crawling && !r.crawled, strFormat("...and walk on down the passage standing (z %.2f, laid down %d)", P->pos.z, (int)r.crawled));
    walk(P, 2.f, fwd, &r);
    check(P->pos.z > -13.2f && !r.inside, strFormat("the low part stops you standing (z %.2f)", P->pos.z));
    PlayerInput cr = fwd; cr.crawl = true; walk(P, 3.f, cr, &r);
    check(P->crawling && P->pos.z < -15, strFormat("...crawling you go in (z %.2f, crawling %d)", P->pos.z, (int)P->crawling));
    cr = PlayerInput(); cr.crawl = true; walk(P, 1.f, cr, &r);   // (asked to stand up under the low roof)
    check(P->crawling, "...and can't stand up under the low roof");
    PlayerInput back; back.mz = 1; walk(P, 4.f, back, &r);
    check(!P->crawling && P->pos.z > -11.5f, strFormat("...till you're back where there's room (z %.2f, crawling %d)", P->pos.z, (int)P->crawling));
    // the other way in: from six places and at a run, forward held all the way down
    int hung = 0, short_ = 0;
    for (int k = 0; k < 6; k++) {
      Player* Q = spawnAt(*sl, vec3(k < 3 ? 4.5f + (k - 1) * 0.9f : 8.5f, B + 12.05f, k < 3 ? 1.5f : -3.f + (k - 4) * 0.9f), k < 3 ? 0.f : 1.5708f);
      PlayerInput in = fwd; in.sprint = k % 2 == 0;
      Walk q; walk(Q, 4.f, in, &q);
      hung += q.hung; short_ += !(Q->onGround && Q->pos.y < B + 4.6f);
    }
    check(hung == 0 && short_ == 0, strFormat("dropping in from six places, forward held: never caught on the way down (%d hung, %d not at the foot)", hung, short_));
  }

  printf("[a street down a slope]\n");
  {   // ground falling one in four toward -z, a wall of planks either side of the way, leaf litter the land runs up into
    auto hgt = [](float z) { return 8.f + (z + 10.f) * 0.25f; };
    build([&](float, float y, float z) { return (y - hgt(z)) * 0.97f; });
    for (int z = -24; z < 12; z++) for (int y = B + 2; y < B + 16; y++) for (int x : {2, 7}) if (y - B < hgt(z + 0.5f) + 2.5f) w.setBlock(x, y, z, planks, 0, SetFlags::NoRemesh | SetFlags::NoNotify);
    std::vector<ivec3> lumps;
    for (int z = -20; z < 8; z += 3) {   // (the first open cell over the land, as a seated plant's cell is: land, just)
      const int x = 4 + ((z + 20) / 3) % 2; int y = B + 2;   // (not against the walls: a cube's own box stops you there) while (landInside(w.getDens(x, y, z))) y++;
      w.setBlock(x, y, z, litter, 0, SetFlags::NoRemesh | SetFlags::NoNotify); w.setDens(x, y, z, -1, SetFlags::NoRemesh | SetFlags::NoNotify);
      lumps.push_back(ivec3(x, y, z));
    }
    Player* P = spawnAt(*sl, vec3(4.5f, B + hgt(8.f) + 0.05f, 8.f));
    Walk r; walk(P, 7.f, fwd, &r);
    check(P->pos.z < -18 && r.stall < 12 && !r.crawled && !r.hung, strFormat("walking down the street you keep going (z %.2f, %d ticks at the longest, laid down %d)", P->pos.z, r.stall, (int)r.crawled));
    // from a stand beside each lump, toward it and every other way: a lump is walked over, not a wall
    int held = 0, n = 0;
    for (const ivec3& L : lumps) for (int d = 0; d < 8; d++) for (float off : {0.55f, 0.8f, 1.1f}) {
      const float yaw = d * 0.7853982f;
      const vec3 at(L.x + 0.5f + std::sin(yaw) * off, 0, L.z + 0.5f + std::cos(yaw) * off);   // (so that walking forward goes over the lump)
      if (at.x < 3.4f || at.x > 6.6f) continue;
      const float g = landSurfaceBelow(w, at.x, (float)B + 20, at.z, 30);
      Player* Q = spawnAt(*sl, vec3(at.x, g + 0.02f, at.z), yaw);
      walk(Q, 0.3f, PlayerInput{});
      const vec3 a0 = Q->pos; walk(Q, 1.f, fwd);
      n++;
      if (glm::distance(vec2(a0.x, a0.z), vec2(Q->pos.x, Q->pos.z)) < 1.2f && Q->pos.x > 3.5f && Q->pos.x < 6.5f) { held++; if (held <= 3) printf("     held at %.2f %.2f %.2f heading %d\n", Q->pos.x, Q->pos.y - B, Q->pos.z, d); }
    }
    check(held == 0 && n > 100, strFormat("starting from a stand beside a tuft the land runs into, you walk over it (%d of %d held)", held, n));
  }

  printf("[standing on the land]\n");
  {   // slopes of 0, 1 in 3, 1 in 1 and 2 in 1: the feet on the land as it's drawn; never laid down; sneaking moves
    float worst = 0; bool crawl = false; int sneakStuck = 0; float footWorst = 0;
    for (float k : {0.f, 0.333f, 1.f, 2.f}) {
      const float n = 1 / std::sqrt(1 + k * k);
      build([&](float, float y, float z) { return (y - (8.f - z * k)) * n; });
      for (float z : {-1.3f, -0.5f, 0.2f, 0.9f}) for (float x : {4.5f, 5.f, 5.3f}) {
        Player* P = spawnAt(*sl, vec3(x, B + 8.f - z * k + 0.3f, z));
        Walk r; walk(P, 0.7f, PlayerInput{}, &r);
        const float d = drawnTop(w, P->pos.x, P->pos.y + 1.f, P->pos.z);
        worst = std::max(worst, std::fabs(d - P->pos.y)); crawl = crawl || r.crawled;
        footWorst = std::max(footWorst, std::fabs(landFootingAt(w, P->pos.x, P->pos.y, P->pos.z)));
        if (k <= 1.f) {
          P->yaw = 1.5708f;   // (across the slope)
          PlayerInput sn = fwd; sn.sneak = true; const vec3 a0 = P->pos; walk(P, 1.f, sn, &r);
          sneakStuck += glm::distance(a0, P->pos) < 0.5f; crawl = crawl || r.crawled;
        }
      }
    }
    check(worst < 0.15f, strFormat("standing on flat land and on slopes, your feet are on the land as it's drawn (%.3f off at the most)", worst));
    check(footWorst < 0.1f, strFormat("...and the ground each foot is planted on is that land, not a pit under it (%.3f at the most)", footWorst));
    check(!crawl, "...and you are never laid down on open land");
    check(sneakStuck == 0, strFormat("sneaking over the land you move (%d of 36 got nowhere)", sneakStuck));
    // levelled ground, as a village lays it: every ground cell "just inside" (-1), the open ones well clear, a terrace one
    // block up. The surface drawn through those lies well over the blend the walls are found in at the bank: you stand on
    // what is drawn, walking down the bank and standing on it
    {
      build([&](float, float y, float z) { return y < (z >= 0 ? 10.f : 9.f) ? (y > (z >= 0 ? 8.f : 7.f) ? -0.0625f : -0.5f) : 1.5f; });
      float off = 0, foot = 0; int n = 0;
      Player* T = spawnAt(*sl, vec3(4.5f, B + 10.7f, 3.5f));
      walk(T, 0.5f, PlayerInput{});
      for (int t = 0; t < 100 && T->pos.z > -3; t++) {
        T->move(w, fwd, 1 / 60.f, MoveOpts{});
        if (!T->onGround) continue;
        const float d = drawnTop(w, T->pos.x, T->pos.y + 1.f, T->pos.z);
        if (d > -INFINITY) { off = std::max(off, d - T->pos.y); n++; }
      }
      for (float z : {0.9f, 0.6f, 0.3f, 0.f, -0.3f, -0.6f}) {
        Player* P = spawnAt(*sl, vec3(5.3f, B + 11.f, z));
        walk(P, 0.8f, PlayerInput{});
        const float d = drawnTop(w, P->pos.x, P->pos.y + 1.f, P->pos.z);
        off = std::max(off, d - P->pos.y); foot = std::max(foot, std::fabs(landFootingAt(w, P->pos.x, P->pos.y, P->pos.z)));
      }
      check(off < 0.12f && n > 20 && T->pos.z < -2, strFormat("down a terrace's bank in levelled ground you stand on the land as drawn, not in it (%.3f under it at the most; z %.2f)", off, T->pos.z));
      check(foot < 0.12f, strFormat("...your feet planted on it (%.3f off at the most)", foot));
    }
    // sneaking at a drop: you stay on the top
    build([&](float, float y, float z) { return y - (z >= 0 ? 8.f : 3.f); });
    Player* S = spawnAt(*sl, vec3(4.5f, B + 8.05f, 2.5f));
    PlayerInput sn = fwd; sn.sneak = true; walk(S, 3.f, sn); const float sy = S->pos.y; walk(S, 2.f, sn);
    check(S->onGround && S->pos.y > B + 6.f && S->pos.z < 1.f && std::fabs(S->pos.y - sy) < 0.01f, strFormat("sneaking to the edge of a drop you stop on its brink, and stay (z %.2f, %.2f under the top, %.3f lower two seconds on)", S->pos.z, (B + 8) - S->pos.y, sy - S->pos.y));
    // ...leaning out over it, as at a block's edge: held by the land under any of your corners, your middle past its lip
    // (held only by the land under your middle, you stopped half a body short and couldn't build out from it)
    // (where its top turns down into the lip: steeper than about 45 degrees on)
    float zEdge = 2, zLip = 0, yLip = 0;
    for (float z = 2.f; z > -1.f; z -= 0.02f) { const float t = landSurfaceBelow(w, 4.5f, B + 8.5f, z, 7); if (t > -INFINITY && landNormalAt(w, vec3(4.5f, t, z)).y < 0.7f) { zEdge = z; break; } }
    for (float z = zEdge; z > -1.f; z -= 0.02f) { const float t = landSurfaceBelow(w, 4.5f, B + 8.5f, z, 7); if (t > -INFINITY && std::fabs(landNormalAt(w, vec3(4.5f, t, z)).z) >= 0.5f) { zLip = z; yLip = t; break; } }
    check(S->pos.z < zEdge - 0.15f && S->pos.y > B + 7.7f, strFormat("...leaning out over its lip, as at a block's edge, on its top (your middle at z %.2f, the top turns down at %.2f; %.2f under the top)", S->pos.z, zEdge, (B + 8) - S->pos.y));
    {   // bridging: facing out over the drop, looking down at the land's lip under you, a block goes out beside it
      const vec3 eye = S->pos + vec3(0, S->eye, 0), to = vec3(4.5f, yLip - 0.05f, zLip) - eye;
      S->yaw = std::atan2(-to.x, -to.z); S->pitch = std::atan2(to.y, std::hypot(to.x, to.z));
      S->inv[0] = ItemStack("cobblestone", 4); S->selected = 0; S->sneaking = true;
      PlayerController pc(*sl, *S);
      pc.updateTarget();
      const RayHit t = pc.target;
      pc.use(false, PlayerInput{});
      const ivec3 at = t.block + t.normal;
      check(t.hit && t.normal == ivec3(0, 0, -1) && w.getBlock(at.x, at.y, at.z) == reg().blockId("cobblestone"),
            strFormat("sneaking at the land's edge and aiming down at its lip, the block goes out beside it, not on top (aimed at %d %d %d face %d %d %d)", t.block.x, t.block.y - (int)B, t.block.z, t.normal.x, t.normal.y, t.normal.z));
    }
    // sneaking under leaves low over the land: pushed through standing, not laid down
    build([&](float, float y, float) { return y - 8.f; });
    for (int z = -8; z < 0; z++) for (int x = 3; x < 6; x++) w.setBlock(x, B + 9, z, leaves, 0, SetFlags::NoRemesh | SetFlags::NoNotify);
    Player* L = spawnAt(*sl, vec3(4.5f, B + 8.05f, 3.5f));
    Walk r; walk(L, 5.f, sn, &r);
    check(!r.crawled && L->pos.z < -1.f, strFormat("sneaking in under low leaves doesn't lay you down (z %.2f, laid down %d)", L->pos.z, (int)r.crawled));
  }
  printf("[ladders down through the land]\n");
  {   // flat ground, a room under it, and a ladder shaft one cell across from the top down into the room (a well, a winze)
    const BlockId ladder = reg().blockId("ladder");
    auto room = [](float x, float y, float z) { return std::min({2.f - std::fabs(x - 4.5f), 2.f - std::fabs(z + 2.5f), std::min(y - 4.f, 7.f - y)}); };
    // the same, with the game's contacts each tick (the ladder is one); the lowest and highest it got
    auto climb = [&](Player* P, float secs, PlayerInput in, Walk* out, float* lo = nullptr, float* hi = nullptr) {
      Walk r; vec3 mark = P->pos; int since = 0;
      for (float t = 0; t < secs; t += 1 / 60.f) {
        P->contacts = sampleContacts(w, *P, P->eye);
        P->move(w, in, 1 / 60.f, MoveOpts{});
        if (glm::distance(mark, P->pos) > 0.2f) { mark = P->pos; since = 0; } else r.stall = std::max(r.stall, ++since);
        r.hung = r.hung || P->hang || P->climb; r.crawled = r.crawled || P->crawling;
        if (lo) *lo = std::min(*lo, P->pos.y); if (hi) *hi = std::max(*hi, P->pos.y);
      }
      *out = r;
    };
    for (int wide = 1; wide <= 2; wide++) for (int meta = 0; meta < 4; meta++) {
      build([&](float x, float y, float z) { return std::max(y - 12.f, room(x, y, z)); });
      for (int y = B + 4; y < B + 12; y++) for (int dx = 0; dx < wide; dx++) {
        w.setBlock(4 + dx, y, -3, dx == 0 ? ladder : AIR, dx == 0 ? meta : 0, SetFlags::NoRemesh | SetFlags::NoNotify);
        if (wide == 2 && dx == 1) w.setBlock(4 + dx, y, -3, AIR, 0, SetFlags::NoRemesh | SetFlags::NoNotify);
      }
      const std::string tag = strFormat("a ladder shaft %d across (ladder facing %d)", wide, meta);
      // let down from its mouth, hands off: down the ladder to the room's floor
      Player* P = spawnAt(*sl, vec3(4.5f, B + 12.3f, -2.5f));
      Walk r; float lo = 1e9f; climb(P, 6.f, PlayerInput{}, &r, &lo);
      check(P->onGround && std::fabs(P->pos.y - (B + 4)) < 0.1f, strFormat("%s: let go at its mouth you go down it to the floor (%.2f over the floor, at %.2f %.2f)", tag.c_str(), P->pos.y - (B + 4), P->pos.x, P->pos.z));
      // ...and not only from the dead middle of the cell: a little to any side
      int short_ = 0;
      for (int k = 0; k < 6; k++) {
        const float ox = k < 4 ? ((k & 1) ? 0.17f : -0.17f) : (k == 4 ? 0.19f : -0.19f), oz = k < 4 ? ((k & 2) ? 0.17f : -0.17f) : 0.f;
        Player* Q = spawnAt(*sl, vec3(4.5f + ox, B + 12.3f, -2.5f + oz), k * 1.1f);
        Walk q; climb(Q, 6.f, PlayerInput{}, &q);
        // (stood on the ladder's own top edge, its box under your feet: as on any ladder, a step away from its wall and you're down)
        const bool lip = Q->onGround && collides(w, Q->pos.x - 0.3, Q->pos.y - 0.05, Q->pos.z - 0.3, Q->pos.x + 0.3, Q->pos.y - 0.001, Q->pos.z + 0.3);
        if (!lip && !(Q->onGround && std::fabs(Q->pos.y - (B + 4)) < 0.1f)) { short_++; printf("     %d: stopped %.2f over the floor at %.2f %.2f\n", k, Q->pos.y - (B + 4), Q->pos.x, Q->pos.z); }
      }
      check(short_ == 0, strFormat("%s: the same a little off its middle (%d of 6 stopped part way)", tag.c_str(), short_));
      // and back up: forward and jump held, facing the ladder's wall
      P->pos = vec3(4.5f, B + 4.02f, -2.5f); P->vel = vec3(0);
      { std::vector<AABB> lb; blockBoxes(w, 4, B + 5, -3, lb); const vec3 c = lb.empty() ? vec3(4.5f, 0, -3.f) : (lb[0].lo + lb[0].hi) * 0.5f; P->yaw = std::atan2(-(c.x - 4.5f), -(c.z + 2.5f)); }
      PlayerInput up = fwd; up.jump = true; float hi = -1e9f; climb(P, 6.f, up, &r, nullptr, &hi);
      check(hi > B + 11.5f, strFormat("%s: and climb back up it (%.2f under the top at the highest)", tag.c_str(), (B + 12) - hi));
      // walking in over the mouth from each side
      int stuck = 0;
      for (int d = 0; d < 4; d++) {
        const float yaw = d * 1.5708f;
        Player* Q = spawnAt(*sl, vec3(4.5f + std::sin(yaw) * 1.6f, B + 12.05f, -2.5f + std::cos(yaw) * 1.6f), yaw);
        PlayerInput in = fwd; Walk q;
        for (int t = 0; t < 360; t++) {
          Q->contacts = sampleContacts(w, *Q, Q->eye);
          if ((Q->contacts.ladder && Q->pos.y < B + 11.6f) || glm::distance(vec2(Q->pos.x, Q->pos.z), vec2(4.5f, -2.5f)) > 1.7f && t > 30) in = PlayerInput{};   // (on the ladder, or over the mouth and across: let go)
          Q->move(w, in, 1 / 60.f, MoveOpts{});
        }
        const bool across = Q->onGround && Q->pos.y > B + 11.8f && glm::distance(vec2(Q->pos.x, Q->pos.z), vec2(4.5f, -2.5f)) > 1.2f;   // (walked over a mouth one cell across: fine too)
        if (!across && !(Q->onGround && std::fabs(Q->pos.y - (B + 4)) < 0.2f)) { stuck++; printf("     held at %.2f %.2f %.2f coming from side %d\n", Q->pos.x, Q->pos.y - B, Q->pos.z, d); }
      }
      check(stuck == 0, strFormat("%s: walking onto its mouth from any side you go down or across, never held part way (%d of 4 held)", tag.c_str(), stuck));
    }
  }
  printf("[a spider on the land's walls]\n");
  {   // a steep rock face (rising 6 over a block and a half, curved at its foot and lip): a spider after you on top climbs it
      // on its surface, held to the rock all the way up, not standing off it or stuck at its foot
    build([&](float x, float y, float) { return y - std::clamp((x - 6.f) * 4.f, 0.f, 6.f); });
    for (auto& e : sl->entities()) if (e && e->type != "player") e->removed = true;
    sl->info.time = 18000;   // (night: it's angry)
    Player* P = spawnAt(*sl, vec3(10.5f, B + 6.02f, 3.5f));
    Creature* S = spawnCreature(*sl, P->realm, "spider", vec3(3.5f, B + 0.02f, 3.5f));
    float top = S ? S->pos.y : 0, worstOff = 0; int onWall = 0;
    for (int t = 0; S && t < 20 * 12 && !S->removed; t++) {
      P->pos = vec3(10.5f, B + 6.02f, 3.5f); P->vel = vec3(0); S->panicT = 5;   // (provoked: after you)
      sl->tick(TICK_DT);
      top = std::max(top, S->pos.y);
      if (std::getenv("DQ_SPIDER_TRACE") && t % 20 == 0) printf("  t %d pos %.2f %.2f %.2f surf %d want %.2f wall %d ground %d removed %d hp %.1f\n", t, S->pos.x, S->pos.y - B, S->pos.z, S->surf, S->lastWant, (int)S->hitWall, (int)S->onGround, (int)S->removed, S->hp);
      if (S->pos.y > B + 1.f && S->pos.y < B + 5.f) {   // (on the face: how far its middle is from the rock)
        const vec3 c = S->pos + vec3(0, S->h * 0.5f, 0);
        float off = 9;
        for (float d = 0; d <= 2.f; d += 0.05f) if (landInsideAt(w, c.x + d, c.y, c.z)) { off = d; break; }
        onWall++; worstOff = std::max(worstOff, off - S->w);
      }
    }
    check(S && top > B + 5.5f && onWall > 5 && worstOff < 0.45f,
          strFormat("a spider climbs a rock face of land after you, on its surface (up to %.2f of 6; %d ticks on the face, at most %.2f off it)", S ? top - B : -1.f, onWall, worstOff));
  }
  printf("[jumping up at a ledge of land]\n");
  {   // a cave's floor, a ledge of land ahead (its lip rounded or sharp), a roof over it or none; run and jump at it: up
      // onto it, never in the land on the way
    int bad = 0, tried = 0, topped = 0;
    for (int roof = 0; roof < 2; roof++) for (int round = 0; round < 2; round++) for (float H : {1.2f, 1.5f, 1.8f, 2.2f}) for (float yaw : {0.f, 0.45f}) {
      build([&](float, float y, float z) {
        float ledge = std::max(z + 2.f, y - (4.f + H));
        if (round) { const float qz = z + 2.f + 0.6f, qy = y - (4.f + H) + 0.6f; if (qz > 0 && qy > 0) ledge = std::hypot(qz, qy) - 0.6f; }
        float d = std::min(y - 4.f, ledge);
        if (roof) d = std::min(d, (4.f + H + 2.6f) - y);
        return d;
      });
      Player* P = spawnAt(*sl, vec3(4.5f, B + 4.05f, 2.5f), yaw);
      int deep = 0; float worst = 0, sideW = 0;
      for (float t = 0; t < 4.f; t += 1 / 60.f) {
        PlayerInput in; if (P->pos.z > -3.f && t < 3.f) { in = fwd; in.jump = true; }   // (on top: let go)
        P->move(w, in, 1 / 60.f, MoveOpts{});
        // (its sides: how far its corners are in the land, over its knees; a graze of a fifth of a block is no matter)
        float side = 0;
        for (int c = 0; c < 4; c++) for (float hy : {0.5f, 0.9f, 1.4f}) side = std::max(side, -landField(w, P->pos.x + ((c & 1) ? 1 : -1) * (P->w - 0.05f), P->pos.y + hy, P->pos.z + ((c & 2) ? 1 : -1) * (P->w - 0.05f)));
        if (side > 0.2f) { deep++; sideW = std::max(sideW, side); }   // (pulled up over a lip on the slant, a corner brushes it a moment)
        worst = std::max(worst, -landField(w, P->pos.x, P->pos.y + 0.9f, P->pos.z));
      }
      tried++;
      const bool up = P->pos.z < -2.3f && P->onGround && std::fabs(P->pos.y - (B + 4 + H)) < 0.3f;
      if (up) topped++;
      if (deep > 6 || worst > 0.15f) { bad++; printf("     roof %d round %d H %.1f yaw %.2f: %d ticks a side in the land (%.2f; its middle %.2f), now %.2f %.2f %.2f\n", roof, round, H, yaw, deep, sideW, worst, P->pos.x, P->pos.y - B, P->pos.z); }
      if (!up) printf("     roof %d round %d H %.1f yaw %.2f: not up (now %.2f %.2f %.2f ground %d)\n", roof, round, H, yaw, P->pos.x, P->pos.y - B, P->pos.z, (int)P->onGround);
    }
    check(bad == 0, strFormat("jumping up at a ledge of land in a cave or out, never in the land (%d of %d were)", bad, tried));
    check(topped == tried, strFormat("...and up onto it (%d of %d)", topped, tried));
  }
  {   // a cave narrowing ahead: its floor rising and its roof coming down to meet it. Walking or jumping on into it you stop
      // where it gets too low for you, never wedged on in with your head in the roof (the floor lifted you into it)
    auto flo = [](float z) { return 4.f + 0.3f * std::max(0.f, 1.f - z); };
    auto rf = [](float z) { return 7.f - 0.4f * std::max(0.f, 1.f - z); };
    build([&](float, float y, float z) { return std::min(y - flo(z), rf(z) - y); });
    int bad = 0;
    for (int jump = 0; jump < 2; jump++) for (float yaw : {0.f, 0.3f, -0.3f}) {
      Player* P = spawnAt(*sl, vec3(4.5f, B + 4.05f, 3.5f), yaw);
      PlayerInput in = fwd; in.jump = jump;
      float head = 0, mid = 0;
      for (float t = 0; t < 3.f; t += 1 / 60.f) {
        P->move(w, in, 1 / 60.f, MoveOpts{});
        head = std::max(head, -landField(w, P->pos.x, P->pos.y + P->h - 0.1f, P->pos.z));
        mid = std::max(mid, -landField(w, P->pos.x, P->pos.y + 0.9f, P->pos.z));
      }
      if (head > 0.2f || mid > 0.05f) { bad++; printf("     %s yaw %.2f: head %.2f into the roof, middle %.2f, now z %.2f (room there %.2f)\n", jump ? "jumping" : "walking", yaw, head, mid, P->pos.z, rf(P->pos.z) - flo(P->pos.z)); }
    }
    check(bad == 0, strFormat("walking or jumping into a cave that narrows, you stop where it's too low, not wedged in its roof (%d of 6 were)", bad));
  }
  sl->close();
  printf("\n%d passed, %d failed\n", passes, fails);
  return fails;
}
