// tools/test_ship_fit.cpp — the ship fitted to its rooms (the owner's playtest, 2026-12-02: "the crates in the ship open and
// don't hinge right ... the computers and terminals ... a little higher off the ground ... floating things that don't sit
// right against the walls ... misaligned textures where I can see through the ship"; and the bench "its grid does not
// align and it's not obviously a crafting table"):
//   - every crate's lid hinges on its body's back edge: that edge doesn't move through the whole swing, at any turn;
//   - what's used standing (the computer, its monitor, the status kiosk, the wall terminal, the bench) works at a standing
//     player's height: its desk, keys or top at a metre or so, its screen's middle near the eyes;
//   - every fitting on a wall or hung from the ceiling sits on the module meshes' real surface (the hull model as drawn);
//   - from inside the cabin no ray reaches the sky but through glass or the open doorway;
//   - the bench's squares (sim/worktable.h) lie on its inlaid grid at every facing and however it was set down.
// No GL: the models and the hull as built.
#include "core/init.h"
#include "core/registry.h"
#include "assets/tileset.h"
#include "assets/item_models.h"
#include "assets/prop_lowpoly.h"
#include "assets/ship_hull.h"
#include "gen/ship_realm.h"
#include "gen/ship_shell.h"
#include "sim/ship_modules.h"
#include "sim/worktable.h"
#include "sim/physics.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/events.h"
#include "world/world.h"
#include "world/placement.h"
#include "common/threadpool.h"
#include "common/fs.h"
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <thread>

using namespace dq;
static int passes = 0, fails = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }
static std::string f2(float v) { char b[32]; snprintf(b, sizeof b, "%.3f", v); return b; }

// a model's points (model space), and its triangles
static std::vector<vec3> pointsOf(const VoxelModel& m) {
  std::vector<vec3> P;
  for (auto& v : m.data.verts) P.push_back(m.frame.toModel(vec3(v.x, v.y, v.z)));
  return P;
}
struct Tri { vec3 a, b, c; bool glass = false; };
static std::vector<Tri> trisOf(const VoxelModel& m, const mat4& M = mat4(1)) {
  std::vector<Tri> T;
  const std::vector<vec3> P = pointsOf(m);
  for (size_t q = 0; q + 3 < P.size(); q += 4) {
    vec3 c[4]; for (int k = 0; k < 4; k++) c[k] = vec3(M * vec4(P[q + k], 1));
    T.push_back({c[0], c[1], c[2]}); T.push_back({c[0], c[2], c[3]});
  }
  return T;
}
// a ray against a triangle (both faces, or only its front: counter-clockwise seen from the ray's start)
static bool hitTri(const Tri& t, vec3 o, vec3 d, float& at, bool frontOnly, bool* front = nullptr) {
  const vec3 e1 = t.b - t.a, e2 = t.c - t.a, p = glm::cross(d, e2);
  const float det = glm::dot(e1, p);
  if (std::fabs(det) < 1e-9f) return false;
  const bool isFront = glm::dot(glm::cross(e1, e2), d) < 0;
  if (frontOnly && !isFront) return false;
  const float inv = 1.f / det; const vec3 s = o - t.a;
  const float u = glm::dot(s, p) * inv; if (u < 0 || u > 1) return false;
  const vec3 q = glm::cross(s, e1);
  const float v = glm::dot(d, q) * inv; if (v < 0 || u + v > 1) return false;
  at = glm::dot(e2, q) * inv;
  if (front) *front = isFront;
  return at > 1e-5f;
}

// the hull as drawn (its body; its quads' fronts the faces you see: back faces are culled), binned in a grid for rays
struct HullRays {
  std::vector<Tri> T;
  vec3 lo{1e9f}, hi{-1e9f};
  std::map<std::tuple<int, int, int>, std::vector<int>> grid;
  explicit HullRays(const hull::Model& M) {
    for (const hull::Quad& q : M.quads) {
      if (q.part != hull::P_BODY) continue;
      const bool g = hull::matGlass(q.mat);
      T.push_back({q.p[0], q.p[1], q.p[2], g});
      if (!q.tri()) T.push_back({q.p[0], q.p[2], q.p[3], g});
    }
    for (int i = 0; i < (int)T.size(); i++) {
      const vec3 a = glm::min(T[i].a, glm::min(T[i].b, T[i].c)), b = glm::max(T[i].a, glm::max(T[i].b, T[i].c));
      lo = glm::min(lo, a); hi = glm::max(hi, b);
      for (int x = (int)std::floor(a.x); x <= (int)std::floor(b.x); x++) for (int y = (int)std::floor(a.y); y <= (int)std::floor(b.y); y++)
        for (int z = (int)std::floor(a.z); z <= (int)std::floor(b.z); z++) grid[{x, y, z}].push_back(i);
    }
  }
  // the first face met along a ray within maxT (front faces, or glass either way): its distance, whether glass
  bool cast(vec3 o, vec3 d, float maxT, float& t, bool& glass) const {
    t = 1e9f; glass = false;
    std::set<int> seen;
    ivec3 c(glm::floor(o));
    const ivec3 step(d.x > 0 ? 1 : -1, d.y > 0 ? 1 : -1, d.z > 0 ? 1 : -1);
    vec3 tMax, tDelta;
    for (int k = 0; k < 3; k++) {
      if (std::fabs(d[k]) < 1e-9f) { tMax[k] = 1e9f; tDelta[k] = 1e9f; continue; }
      const float edge = d[k] > 0 ? (float)c[k] + 1.f : (float)c[k];
      tMax[k] = (edge - o[k]) / d[k]; tDelta[k] = 1.f / std::fabs(d[k]);
    }
    float t0 = 0;
    while (t0 <= maxT) {
      auto it = grid.find({c.x, c.y, c.z});
      if (it != grid.end()) for (int i : it->second) {
        if (!seen.insert(i).second) continue;
        float a; bool fr;
        if (hitTri(T[(size_t)i], o, d, a, !T[(size_t)i].glass, &fr) && a < t && a <= maxT) { t = a; glass = T[(size_t)i].glass; }
      }
      const int k = tMax.x < tMax.y ? (tMax.x < tMax.z ? 0 : 2) : (tMax.y < tMax.z ? 1 : 2);
      t0 = tMax[k];
      if (t < t0) return true;   // (the nearest hit lies in a cell already crossed)
      c[k] += step[k]; tMax[k] += tDelta[k];
      if ((float)c.x < lo.x - 2 || (float)c.x > hi.x + 2 || (float)c.y < lo.y - 2 || (float)c.y > hi.y + 2 || (float)c.z < lo.z - 2 || (float)c.z > hi.z + 2) break;
    }
    return t < 1e8f;
  }
};

// a ray through a cell's box (the doorway's air curtains)
static bool throughBox(vec3 o, vec3 d, vec3 lo, vec3 hi) {
  float t0 = 0, t1 = 1e9f;
  for (int k = 0; k < 3; k++) {
    if (std::fabs(d[k]) < 1e-9f) { if (o[k] < lo[k] || o[k] > hi[k]) return false; continue; }
    float a = (lo[k] - o[k]) / d[k], b = (hi[k] - o[k]) / d[k];
    if (a > b) std::swap(a, b);
    t0 = std::max(t0, a); t1 = std::min(t1, b);
    if (t0 > t1) return false;
  }
  return true;
}

int main(int argc, char** argv) {
  CoreOptions co; co.server = true; co.userDirOverride = "build/scratch/dq-test-shipfit";
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) co.userDirOverride = argv[++i];
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  const Registry& R = reg();
  TileSet ts;
  check(loadBuiltinTiles(ts), "the built-in tiles load");

  // ---- 1. a crate's lid hinges on its body's back edge (a chest's lid): its back-bottom edge stays put through the whole
  // swing, at every turn its lid lifts on (render/prop_layer.cpp: the edge away from its opener), and it does open
  {
    std::vector<std::string> lids;
    for (const std::string& n : propNames()) if (const PropOpening* o = propOpening(n); o && !o->doors && !o->printer && o->parts == 1) lids.push_back(n);
    check(lids.size() >= 6, "the crates and containers with a lid (" + std::to_string(lids.size()) + ")");
    for (const std::string& n : lids) {
      const PropOpening& o = *propOpening(n);
      VoxelModel lid, base;
      if (!buildProp(n + "@part0", ts, lid) || !buildProp(n + "@base", ts, base) || lid.data.verts.empty() || base.data.verts.empty()) { check(false, n + ": its lid and body build"); continue; }
      const std::vector<vec3> L = pointsOf(lid), B = pointsOf(base);
      vec3 llo(1e9f), lhi(-1e9f), blo(1e9f), bhi(-1e9f);
      for (const vec3& p : L) { llo = glm::min(llo, p); lhi = glm::max(lhi, p); }
      for (const vec3& p : B) { blo = glm::min(blo, p); bhi = glm::max(bhi, p); }
      // its hinge edge: the lid's back bottom (the seam's back edge), which a chest's lid turns about
      std::vector<vec3> edge;
      for (const vec3& p : L) if (p.z <= llo.z + 0.01f && p.y <= llo.y + 0.01f) edge.push_back(p);
      check(!edge.empty() && std::fabs(llo.y - o.splitY) < 0.03f, n + ": the lid sits on the seam (" + f2(llo.y) + ", seam " + f2(o.splitY) + ")");
      check(std::fabs(llo.z - blo.z) < 0.04f, n + ": the lid's back is the body's back (" + f2(llo.z) + " / " + f2(blo.z) + ")");
      float worst = 0, rise = 0;
      for (int side = 0; side < 4; side++) {
        const mat4 turn = glm::rotate(mat4(1), side * PI / 2, vec3(0, 1, 0));   // (as render/prop_layer.cpp turns it)
        for (int k = 1; k <= 10; k++) {
          const mat4 M = turn * propPartMatrix(o, 0, k / 10.f, llo.z) * glm::inverse(turn);   // (about the lid's own back edge, as the layers turn it)
          for (const vec3& p : edge) worst = std::max(worst, glm::distance(vec3(M * vec4(glm::mat3(turn) * p, 1)), glm::mat3(turn) * p));
          if (side == 0 && k == 10) for (const vec3& p : L) if (p.z > lhi.z - 0.03f) rise = std::max(rise, vec3(M * vec4(p, 1)).y - p.y);
        }
      }
      check(worst < 0.03f, n + ": its hinge edge stays on the body's back edge all the way open, at every turn (moves " + f2(worst) + ")");
      check(rise > 0.6f, n + ": the lid does open (its front edge up " + f2(rise) + ")");
    }
  }

  // ---- 2. standing work at a standing player's height (the owner: "a little higher off the ground so when standing they
  // aren't down so far, kinda working height"): desk, keys and bench tops 1.10..1.30 blocks over the deck (about a metre
  // at 7/6), a screen's middle 1.45..1.90 (round the eyes, 1.62); the helm's dash stays a seated pilot's
  const float WORK_LO = 1.10f, WORK_HI = 1.30f, EYE_LO = 1.45f, EYE_HI = 1.90f;
  struct Work { const char* block; vec2 at; };   // (where the hand works it: a point over its keys, desk or grid, model x, z)
  const Work WORK[] = {{"computer_monitor", {0.f, 0.3f}}, {"ship_computer", {0.12f, 0.36f}}, {"sk_status_screen", {0.f, 0.2f}},
                       {"sk_wall_terminal", {0.f, 0.1f}}, {"sk_maint_bench", {-0.02f, 0.05f}}};
  for (const std::string design : {"scout", "scout_c9"}) {
    const ShipBuilt& S = shipBuilt(design);
    int seen = 0;
    for (auto& [k, cell] : S.cells) {
      const std::string key = R.blocks[cell.id].key;
      const Work* wk = nullptr;
      for (const Work& w : WORK) if (key == w.block) wk = &w;
      if (!wk) continue;
      seen++;
      auto [x, y, z] = k;
      const std::string prop = R.blocks[cell.id].str("lowpoly");
      auto pr = S.placed.find(k);
      const mat4 M = glm::translate(mat4(1), vec3((float)x, (float)y, (float)z)) * propCellMatrix(pr == S.placed.end() ? nullptr : &pr->second, 0, propMeta(R.blocks[cell.id].has("facing6"), cell.meta));
      VoxelModel m;
      if (!buildProp(prop, ts, m)) { check(false, design + " " + key + ": builds"); continue; }
      // the work: a look straight down onto it at its spot
      float top = -1e9f;
      for (const Tri& t : trisOf(m)) { float a; if (hitTri(t, vec3(wk->at.x, 3.f, wk->at.y), vec3(0, -1, 0), a, false)) top = std::max(top, 3.f - a); }
      const float workH = vec3(M * vec4(wk->at.x, top, wk->at.y, 1)).y - SHIP_DECK_Y;
      check(top > -1e8f && workH >= WORK_LO && workH <= WORK_HI, design + " " + key + ": its work at a standing hand's height (" + f2(workH) + " blocks over the deck, want " + f2(WORK_LO) + ".." + f2(WORK_HI) + ")");
      for (const PropScreen& sc : propScreens(prop)) {
        const float h = vec3(M * vec4(sc.c, 1)).y - SHIP_DECK_Y;
        check(h >= EYE_LO && h <= EYE_HI, design + " " + key + ": its screen's middle near a standing player's eyes (" + f2(h) + " blocks over the deck, want " + f2(EYE_LO) + ".." + f2(EYE_HI) + ")");
      }
    }
    check(seen >= 4, design + ": its standing work found (" + std::to_string(seen) + ")");
  }

  // ---- 3. every fitting on a wall or hung from the ceiling sits on the module meshes' real surface (the hull as drawn): from
  // each point of what it puts to its surface (gen/ship_shell.h ShipMount), out along its way, the mesh's face is there,
  // within a sixteenth or so (no gap, not sunk in)
  for (const std::string design : {"scout", "scout_c9"}) {
    const hull::Model* H = hull::shipHull(design);
    check(H != nullptr, design + ": its hull builds");
    if (!H) continue;
    const HullRays HR(*H);
    const ShipBuilt& S = shipBuilt(design);
    ShipAssembly A; shipAssembly(design, 0, A);
    const ShipRooms rooms = shipRooms(A);
    int fittings = 0, flush = 0;
    std::string worstOne; float worstGap = 0;
    for (auto& [k, cell] : S.cells) {
      if (!cell.id) continue;
      const std::string key = R.blocks[cell.id].key;
      const ShipMount* mt = shipMountOf(key);
      if (!mt) continue;
      auto [x, y, z] = k;
      auto pr = S.placed.find(k);
      const PlaceRec* rec = pr == S.placed.end() ? nullptr : &pr->second;
      const mat4 M = glm::translate(mat4(1), vec3((float)x, (float)y, (float)z)) * propCellMatrix(rec, 0, propMeta(R.blocks[cell.id].has("facing6"), cell.meta));
      // a panel's face set in a wall: only one in a wall's cell, its back in the wall (on the deck it stands free)
      if (mt->kind == ShipMount::SET) {
        const vec3 back = vec3(glm::translate(mat4(1), vec3((float)x, (float)y, (float)z)) * propCellMatrix(nullptr, 0, propMeta(R.blocks[cell.id].has("facing6"), cell.meta)) * vec4(0, 0, -0.3f, 1));
        if (shipInRoom(rooms, back - vec3(0.5f, (float)SHIP_DECK_Y, 0.f))) continue;
      }
      const std::string prop = R.blocks[cell.id].str("lowpoly");
      VoxelModel m;
      if (!buildProp(prop, ts, m)) { check(false, design + " " + key + ": builds"); continue; }
      vec3 way(0, 0, -1); std::vector<vec3> contact;
      for (const vec3& p : pointsOf(m)) {
        if (mt->kind == ShipMount::CEIL) { way = vec3(0, 1, 0); if (p.y >= mt->z0 - 0.02f && p.x >= mt->x0 - 0.02f && p.x <= mt->x1 + 0.02f && p.z >= mt->y0 - 0.02f && p.z <= mt->y1 + 0.02f) contact.push_back(p); }
        else if (std::fabs(p.z - mt->z0) <= 0.025f && p.x >= mt->x0 - 0.02f && p.x <= mt->x1 + 0.02f && p.y >= mt->y0 - 0.02f && p.y <= mt->y1 + 0.02f) contact.push_back(p);
      }
      fittings++;
      const vec3 o0 = vec3(M * vec4(0, 0, 0, 1)), dWay = glm::normalize(vec3(M * vec4(way, 1)) - o0);
      float lo = 1e9f, hi = -1e9f; int found = 0;
      for (const vec3& p : contact) {
        const vec3 q = vec3(M * vec4(p, 1));
        float t; bool g;
        if (HR.cast(q - dWay * 0.25f, dWay, 1.25f, t, g)) { found++; lo = std::min(lo, t - 0.25f); hi = std::max(hi, t - 0.25f); }
      }
      const bool ok = !contact.empty() && found == (int)contact.size() && lo >= (mt->kind == ShipMount::SET ? -0.15f : -0.09f) && hi <= 0.1f;   // (a panel set in a wall may sit a hair recessed)
      if (ok) flush++;
      const float gap = found ? std::max(hi, -lo) : 9.f;
      if (gap > worstGap) { worstGap = gap; worstOne = key + " at " + std::to_string(x) + "," + std::to_string(y - SHIP_DECK_Y) + "," + std::to_string(z); }
      check(ok, design + " " + key + " at " + std::to_string(x) + "," + std::to_string(y - SHIP_DECK_Y) + "," + std::to_string(z) + ": on its surface (" + std::to_string(found) + "/" + std::to_string(contact.size()) +
                " points meet the mesh, " + (found ? f2(lo) + ".." + f2(hi) : std::string("none")) + " off it; set " +
                (rec ? std::to_string(rec->dx) + "," + std::to_string(rec->dy) + "," + std::to_string(rec->dz) + " yaw " + std::to_string(rec->yaw) + " lean " + std::to_string(rec->tiltX) + "," + std::to_string(rec->tiltZ) : std::string("as laid")) + ")");
    }
    check(fittings >= 6 && flush == fittings, design + ": every fitting on a wall or ceiling flush (" + std::to_string(flush) + "/" + std::to_string(fittings) + ", worst " + worstOne + " " + f2(worstGap) + ")");
  }

  // ---- 4. no sky through the cabin's walls: from every room cell at a standing player's eyes and at the deck, rays every
  // way meet the mesh's face (or its glass, or go out through the open doorway) before they leave the hull
  for (const std::string design : {"scout", "scout_c9"}) {
    const hull::Model* H = hull::shipHull(design);
    if (!H) continue;
    const HullRays HR(*H);
    if (const char* dump = std::getenv("DQ_FIT_DUMP")) {   // (the hull's body quads for a look at a seam: x y z x4, mat, glass)
      FILE* f = std::fopen((std::string(dump) + "_" + design + ".txt").c_str(), "w");
      if (f) { for (const hull::Quad& q : H->quads) if (q.part == hull::P_BODY) { for (int k = 0; k < 4; k++) std::fprintf(f, "%.4f %.4f %.4f ", q.p[k].x, q.p[k].y - SHIP_DECK_Y, q.p[k].z); std::fprintf(f, "%d %d\n", q.mat, hull::matGlass(q.mat) ? 1 : 0); } std::fclose(f); }
    }
    const ShipBuilt& S = shipBuilt(design);
    const ShipLayout& Ly = shipLayout(design);
    ShipAssembly A; shipAssembly(design, 0, A);
    const ShipRooms rooms = shipRooms(A);
    std::vector<vec3> eyes;
    for (auto& [k, cell] : S.cells) {
      auto [x, y, z] = k;
      if (cell.id != AIR || y < SHIP_DECK_Y || y > SHIP_DECK_Y + 1) continue;
      const vec3 e(x + 0.5f, y + (y == SHIP_DECK_Y ? 0.3f : 0.62f), z + 0.5f);
      if (shipInRoom(rooms, e - vec3(0.5f, (float)SHIP_DECK_Y, 0.f))) eyes.push_back(e);   // (where an eye can be: in a room, not in a doorway tunnel's wall)
    }
    std::vector<vec3> dirs;   // (evenly round the sphere)
    const int N = 400;
    for (int i = 0; i < N; i++) {
      const float yy = 1 - 2 * (i + 0.5f) / N, r = std::sqrt(std::max(0.f, 1 - yy * yy)), a = i * 2.39996323f;
      dirs.push_back(vec3(std::cos(a) * r, yy, std::sin(a) * r));
    }
    int rays = 0, leaks = 0; std::map<std::tuple<int, int, int>, int> where;
    for (const vec3& e : eyes) for (const vec3& d : dirs) {
      rays++;
      float t; bool g;
      if (HR.cast(e, d, 60.f, t, g)) continue;
      bool door = false;
      for (const ivec3& c : Ly.doorways) if (throughBox(e, d, vec3(c), vec3(c) + vec3(1, 2, 1))) { door = true; break; }   // (its aperture's cut corners over its cells)
      if (door) continue;
      leaks++;
      // where it got out: where it first leaves the rooms' measured shape (the seam in the mesh there; hull space)
      vec3 q = e; for (float s = 0; s < 30; s += 0.05f) { const vec3 p = e + d * s - vec3(0.5f, (float)SHIP_DECK_Y, 0.f); q = p; if (!shipInRoom(rooms, p)) break; }
      where[{(int)std::lround(q.x * 4), (int)std::lround(q.y * 4), (int)std::lround(q.z * 4)}]++;
      static const int SHOW = std::getenv("DQ_FIT_LEAKS") ? std::atoi(std::getenv("DQ_FIT_LEAKS")) : 3;
      if (leaks <= SHOW) printf("     leak from %.2f %.2f %.2f along %.2f %.2f %.2f, out of the rooms at %.2f %.2f %.2f (hull)\n", e.x, e.y - SHIP_DECK_Y, e.z, d.x, d.y, d.z, q.x, q.y, q.z);
    }
    std::string spots;
    int n = 0;
    std::vector<std::pair<int, std::tuple<int, int, int>>> top;
    for (auto& [c, k] : where) top.push_back({k, c});
    std::sort(top.rbegin(), top.rend());
    for (auto& [k, c] : top) { if (n++ >= 10) break; spots += " (" + f2(std::get<0>(c) / 4.f) + "," + f2(std::get<1>(c) / 4.f) + "," + f2(std::get<2>(c) / 4.f) + ")x" + std::to_string(k); }
    check(leaks == 0, design + ": no sky seen through the cabin's walls (" + std::to_string(leaks) + " of " + std::to_string(rays) + " rays from " + std::to_string(eyes.size()) + " spots got out" + (spots.empty() ? "" : ", out by" + spots) + ")");
  }

  // ---- 5. the bench's squares lie on its inlaid grid (sim/worktable.h): each square's middle where the model's mat is, at
  // every facing and turned or moved as it was set down
  {
    const WorkTop* T = worktopOfProp("maint_bench");
    check(T != nullptr && R.blockId("sk_maint_bench") && R.block(R.blockId("sk_maint_bench")).has("table"), "the maintenance bench is a crafting table with its own top");
    VoxelModel m;
    if (T && buildProp("maint_bench", ts, m)) {
      // the mats: the model's up-facing squares at its cells' surface
      std::vector<vec3> mats;
      const std::vector<vec3> P = pointsOf(m);
      for (size_t q = 0; q + 3 < P.size(); q += 4) {
        bool flat = true; vec3 c(0);
        for (int k = 0; k < 4; k++) { flat = flat && std::fabs(P[q + k].y - T->y) < 0.002f; c += P[q + k] * 0.25f; }
        const float w = glm::distance(P[q], P[q + 1]);
        if (flat && w > 0.1f) mats.push_back(c);
      }
      check(mats.size() == 9, "the bench's top has its nine squares inlaid (" + std::to_string(mats.size()) + ")");
      ThreadPool pool(1); EventBus bus;
      LevelInfo li; li.name = "Bench"; li.seedText = "bench";
      auto lvp = Level::create(userSub("saves"), li, &pool, &bus);
      Level& L = *lvp;
      World& w = L.world(REALM_MAIN);
      const int Y = dimBase(DIM_OVERWORLD) + 240;
      auto pl = std::make_unique<Player>(); pl->name = "Bench"; pl->pos = vec3(8.5f, Y + 1, 10.5f);
      L.spawn(std::move(pl));
      for (double t0 = nowSeconds(); !w.chunk(DIM_OVERWORLD, 0, 0) && nowSeconds() - t0 < 90;) { w.stream({{vec3(8.5f, Y + 1, 10.5f), 1, false}}, 20); std::this_thread::sleep_for(std::chrono::milliseconds(10)); }
      const ivec3 at(8, Y, 8);
      const BlockId bench = R.blockId("sk_maint_bench");
      float worst = 0; int bad = 0;
      PlaceRec moved; moved.dx = 5; moved.dz = -3; moved.yaw = 2;
      for (int meta = 0; meta < 4; meta++) for (int placed = 0; placed < 2; placed++) {
        w.setBlock(at.x, at.y, at.z, bench, (u8)meta);
        if (placed) w.setPlaceRec(at.x, at.y, at.z, moved);
        const mat4 M = glm::translate(mat4(1), vec3(at)) * propCellMatrix(w.placeRec(at.x, at.y, at.z), 0, (u8)meta);
        for (int c = 0; c < 9; c++) {
          const vec3 sim = worktableCellCenter(w, at, c);
          float best = 1e9f; for (const vec3& mp : mats) best = std::min(best, glm::distance(sim, vec3(M * vec4(mp, 1))));
          worst = std::max(worst, best); if (best > 0.02f) bad++;
          // and a point on that mat is read back as that square
          const vec3 l = placeLocal(w, at, sim);
          if (worktableCellAt(w, at, l) != c) bad++;
        }
      }
      check(bad == 0, "each of the bench's squares on its inlaid mat at every facing, set down square or turned (worst " + f2(worst) + " off)");
      // and pointed at as you'd point at it (the owner, 2026-12-03: "the crafting grid on the bench still doesn't line up to the
      // physical grid"): from a standing body's eyes in front of it, near and back, left and right, a look at each drawn
      // mat's middle and at points near its corners — the controller's own aim (raycastBlocks, then worktopAim) — lands
      // on that square. The box it's picked by ends 0.18 under the drawn top: without worktopAim the look went on to it
      {
        static const vec3 FRONT[4] = {{0, 0, 1}, {-1, 0, 0}, {0, 0, -1}, {1, 0, 0}};   // (its front at meta 0..3: its back toward -z, +x, +z, -x)
        int looks = 0, wrong = 0, wrongBefore = 0; std::string firstWrong;
        const BlockId hull = R.blockId("sk_hull_cell");
        for (int meta = 0; meta < 4; meta++) for (int placed = 0; placed < 3; placed++) {
          // (placed 2: as the ship's own, moved half a block back flush against its room's wall, its back half and the far
          //  squares over it in the wall's invisible hull cells)
          const ivec3 back = -ivec3(FRONT[meta]);
          w.setBlock(at.x, at.y, at.z, bench, (u8)meta);
          if (placed == 1) w.setPlaceRec(at.x, at.y, at.z, moved);
          if (placed == 2) {
            PlaceRec flush; flush.dx = (i8)(8 * back.x); flush.dz = (i8)(8 * back.z);
            w.setPlaceRec(at.x, at.y, at.z, flush);
            for (int dy = 0; dy <= 1; dy++) w.setBlock(at.x + back.x, at.y + dy, at.z + back.z, hull);
          }
          const mat4 M = glm::translate(mat4(1), vec3(at)) * propCellMatrix(w.placeRec(at.x, at.y, at.z), 0, (u8)meta);
          const vec3 front = FRONT[meta], side(front.z, 0, -front.x), mid = vec3(at) + vec3(0.5f, 0, 0.5f);
          for (float back : {0.75f, 1.1f, 1.5f}) for (float aside : {-0.5f, 0.f, 0.5f}) for (float eyeH : {1.45f, 1.62f, 1.8f}) {
            const glm::dvec3 eye(mid + front * back + side * aside + vec3(0, eyeH, 0));
            for (int c = 0; c < 9; c++) for (int k = 0; k < 5; k++) {   // (its middle, and a third of the way to each corner)
              static const float OFF[5][2] = {{0, 0}, {-0.3f, -0.3f}, {0.3f, -0.3f}, {-0.3f, 0.3f}, {0.3f, 0.3f}};
              const float cw = (T->x1 - T->x0) / 3, cd = (T->z1 - T->z0) / 3;
              const vec3 mp(T->x0 + (c % 3 + 0.5f + OFF[k][0]) * cw, T->y, T->z0 + (c / 3 + 0.5f + OFF[k][1]) * cd);
              const vec3 aim = vec3(M * vec4(mp, 1)), dir = glm::normalize(aim - vec3(eye));
              RayHit h = raycastBlocks(w, eye, dir, 5);
              const int before = h.hit && h.block == at ? worktableCell(w, h) : -1;
              worktopAim(w, eye, dir, 5, h);
              const int got = h.hit && h.block == at ? worktableCell(w, h) : -1;
              looks++;
              if (before != c) wrongBefore++;
              if (got != c) { if (!wrong) firstWrong = "meta " + std::to_string(meta) + (placed == 2 ? " flush" : "") + " square " + std::to_string(c) + " read as " + std::to_string(got); wrong++; }
            }
          }
          if (placed == 2) for (int dy = 0; dy <= 1; dy++) w.setBlock(at.x + back.x, at.y + dy, at.z + back.z, 0);
        }
        printf("  (bench looks: %d, %d off their square by the box's top alone)\n", looks, wrongBefore);
        check(wrong == 0, "every look at a drawn square of the bench lands on that square (" + std::to_string(looks - wrong) + " of " + std::to_string(looks) + (wrong ? "; " + firstWrong : "") + ")");
      }
      w.setBlock(at.x, at.y, at.z, bench, 1);
      check(std::fabs(worktableTopY(w, at) - (T->y + 0.5f)) < 1e-4f && worktableTopY(w, at) > 1.1f, "the bench's grid on its own top, at a standing hand's height (" + f2(worktableTopY(w, at)) + " up its cell)");
      // the scout's bench is that bench
      bool inScout = false;
      for (auto& [k, cell] : shipBuilt("scout").cells) if (cell.id == bench) inScout = true;
      check(inScout, "the scout's crafting bench is the maintenance bench (its grid inlaid; no galley counter's patch)");
    }
  }

  printf("passes=%d fails=%d\n", passes, fails);
  return fails ? 1 : 0;
}
