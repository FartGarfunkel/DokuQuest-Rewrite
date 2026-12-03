// tools/test_ship_parts.cpp — the ship modules and their part families (sim/ship_modules.h, assets/ship_parts/families.h):
//   - the registry: every module's kind is known, every module has its builder, every design's assembly holds together
//     (spine modules abut, each face takes what's on it, mounts sit on faces their kind may use);
//   - every module built on its own on a test bench (a spine module alone; a mount on a bench spine module that takes it),
//     in each of its variants: it adds planes, within budget, every plane sound (finite, not degenerate), painted (a
//     picture, or a glow), its plates laid a cell at a time; each variant stays the same module (its box near the first's);
//   - moving parts: each has planes, a window in the landing, a flight state that moves it, a probe that finds the ground
//     under it; stowed, gear is drawn up off the ground and a ramp is in under the deck; a turret's barrels look where its
//     head's traverse turned them, raised;
//   - the scout across world seeds: it holds together, its variants vary, a pair (the wings) match each other; its stats.
//   - a module measured from the reference (its "shape" and "silhouette": gen/module_shape.h): its side, top and front
//     silhouettes within a quarter block of the reference's; its cells under it: the room's air inside its room, a deck
//     under every cell of it you stand in, its glass cells under its glass, its doorway walked through.
// A new family's modules are picked up and checked here with no change to this file.
// (DUMP_MODULE=<key> DUMP_MODULE_OUT=<file>: that module's planes alone, in the reference's metres, for the overlay sheets)
#include "core/init.h"
#include "core/registry.h"
#include "assets/ship_hull.h"
#include "assets/ship_parts/families.h"
#include "assets/tileset.h"
#include "gen/module_shape.h"
#include "gen/ship_realm.h"
#include "gen/ship_shell.h"
#include "sim/ship_builder.h"
#include "sim/ship.h"
#include "sim/ship_salvage.h"
#include "sim/starships.h"
#include <map>
#include <tuple>
#include <cstdio>
#include <set>
#include <string>

using namespace dq;
using namespace dq::hull;
static int passes = 0, fails = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }
static std::string f2(float v) { char b[32]; snprintf(b, sizeof b, "%.2f", v); return b; }

// a bench spine module that takes a mount of this kind on this face
static std::string benchFor(const std::string& kind, const std::string& face) {
  for (const std::string& k : shipModuleKeys()) {
    const ShipModuleDef* d = shipModule(k);
    if (!d->spine || d->params.contains("hatch")) continue;   // (not a floor-hatch airlock: its ramp let down to a tall ship's gear)
    auto it = d->snaps.find(face);
    if (it != d->snaps.end() && std::find(it->second.begin(), it->second.end(), kind) != it->second.end()) return k;
  }
  return "";
}
struct Box { vec3 lo{1e9f}, hi{-1e9f}; void add(vec3 p) { lo = glm::min(lo, p); hi = glm::max(hi, p); } };

// every point of the triangles within a <= p[axis] <= b: their corners inside the slab and their edges' crossings of its
// two planes (the extremes of what's in the slab are among them)
using Tri = std::array<vec3, 3>;
static std::vector<vec3> slab(const std::vector<Tri>& T, int axis, float a, float b) {
  std::vector<vec3> out;
  for (const Tri& t : T) {
    float lo = 1e9f, hi = -1e9f; for (const vec3& p : t) { lo = std::min(lo, p[axis]); hi = std::max(hi, p[axis]); }
    if (hi < a || lo > b) continue;
    for (const vec3& p : t) if (p[axis] >= a && p[axis] <= b) out.push_back(p);
    for (int i = 0; i < 3; i++) {
      const vec3 p = t[(size_t)i], q = t[(size_t)(i + 1) % 3];
      for (float v : {a, b}) if ((p[axis] - v) * (q[axis] - v) < 0) out.push_back(p + (q - p) * ((v - p[axis]) / (q[axis] - p[axis])));
    }
  }
  return out;
}
// a module built alone, its planes (less plumes) in the reference's frame (metres), from its shape
static std::vector<Tri> moduleTris(const std::string& key, mshape::Shape& S, std::vector<u8>* glass = nullptr, int variant = 0) {
  std::vector<Tri> T;
  ShipAssembly A; A.design = "bench"; PlacedModule m;
  if (!shipPlace(key, variant, m, 0)) return T;
  A.spine.push_back(m);
  if (!m.params.contains("shape") || !mshape::shapeFrom(m.params["shape"], 0.f, S)) return T;
  auto M = buildHull(A);
  const vec3 off(0.5f, (float)SHIP_DECK_Y, 0.f);   // (the design's space: assets/ship_hull.cpp finish)
  for (const Quad& q : M->quads) {
    if (q.part == P_PLUME || q.part >= P_MOVER) continue;   // (plumes are light; a ramp or gear moves: neither the module's body)
    vec3 r[4]; for (int i = 0; i < 4; i++) r[i] = S.ref(q.p[i] - off);
    T.push_back({r[0], r[1], r[2]}); if (glass) glass->push_back(matGlass(q.mat));
    if (!q.tri()) { T.push_back({r[0], r[2], r[3]}); if (glass) glass->push_back(matGlass(q.mat)); }
  }
  return T;
}

int main(int argc, char** argv) {
  CoreOptions co; co.server = true; co.userDirOverride = "build/scratch/dq-test-parts";
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  registerPartFamilies();
  TileSet ts; loadBuiltinTiles(ts);
  if (const char* dump = getenv("DUMP_SHIP_CELLS")) {   // (a design's built cells, sorted, for comparing before and after a change)
    const char* design = getenv("DUMP_SHIP_DESIGN") ? getenv("DUMP_SHIP_DESIGN") : "scout";
    FILE* f = fopen(dump, "w");
    if (f) {
      const ShipBuilt& sb = shipBuilt(design);
      for (auto& [k, c] : sb.cells) { auto [x, y, z] = k; fprintf(f, "%d %d %d %s %d\n", x, y, z, c.id ? reg().block(c.id).key.c_str() : "air", (int)c.meta); }
      for (auto& [k, e] : sb.entities) { auto [x, y, z] = k; fprintf(f, "entity %d %d %d %s\n", x, y, z, e.dump().c_str()); }
      const ShipLayout& L = shipLayout(design);
      for (const ivec3& d : L.doorways) fprintf(f, "doorway %d %d %d\n", d.x, d.y, d.z);
      fclose(f);
    }
  }

  // ---- the registry
  const auto keys = shipModuleKeys();
  check(keys.size() >= 6, "the ship modules are registered: " + std::to_string(keys.size()));
  {
    std::string bad;
    for (const std::string& k : keys) {
      const ShipModuleDef* d = shipModule(k);
      if (!shipModuleKind(d->kind)) bad += " " + k + " (kind " + d->kind + ")";
      else if (!partBuilder(d->build)) bad += " " + k + " (no builder " + d->build + ")";
      else if (d->spine && d->length <= 0) bad += " " + k + " (no length)";
    }
    check(bad.empty(), "every module's kind is known and it has its builder" + bad);
    std::string why;
    for (const std::string& a : shipAssemblyKeys()) { ShipAssembly A; shipAssembly(a, 0, A); const std::string p = shipAssemblyProblem(A); if (!p.empty()) why += " " + a + ": " + p; }
    check(why.empty() && !shipAssemblyKeys().empty(), "every design's assembly holds together" + why);
  }

  // ---- the modules measured from the reference: their silhouettes, their cells
  for (const std::string& k : keys) {
    const ShipModuleDef* d = shipModule(k);
    if (!d->spine || !d->params.contains("shape")) continue;
    mshape::Shape S; std::vector<u8> gl;
    const std::vector<Tri> T = moduleTris(k, S, &gl);
    check(!T.empty() && S.st.size() >= 2, k + ": its shape reads and it builds (" + std::to_string(T.size()) + " triangles)");
    if (T.empty()) continue;
    const char* dumpKey = getenv("DUMP_MODULE");
    if (dumpKey && k == dumpKey && getenv("DUMP_MODULE_OUT")) {   // (its planes in the reference's metres: glass flag, three corners)
      if (FILE* f = fopen(getenv("DUMP_MODULE_OUT"), "w")) {
        for (size_t i = 0; i < T.size(); i++) fprintf(f, "%d %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f\n", (int)gl[i], T[i][0].x, T[i][0].y, T[i][0].z, T[i][1].x, T[i][1].y, T[i][1].z, T[i][2].x, T[i][2].y, T[i][2].z);
        fclose(f);
      }
    }
    // the silhouettes: each of the reference's bins, its extremes against ours in the same slab (a quarter block, in metres)
    const json sil = d->params.value("silhouette", json::object());
    if (sil.contains("side") && sil.contains("top") && sil.contains("front")) {
      // (a quarter block; a module whose sections the straight runs can't follow everywhere says how far, "silTol" blocks)
      const float dz = sil.value("dz", 0.25f), dy = sil.value("dy", 0.25f), tol = d->params.value("silTol", 0.25f) / S.metre;
      auto run = [&](const char* view, int axis, float w, int what) {
        float worst = 0; std::string at;
        for (const json& r : sil[view]) {
          const float c = r[0].get<float>();
          const std::vector<vec3> P = slab(T, axis, c - w * 0.5f, c + w * 0.5f);
          float e;
          if (P.empty()) e = 9.f;
          else if (what == 0) {   // the side: lowest and highest y
            float lo = 1e9f, hi = -1e9f; for (const vec3& p : P) { lo = std::min(lo, p.y); hi = std::max(hi, p.y); }
            e = std::max(std::fabs(lo - r[1].get<float>()), std::fabs(hi - r[2].get<float>()));
          } else {                // the top and the front: the widest |x|
            float x = 0; for (const vec3& p : P) x = std::max(x, std::fabs(p.x));
            e = std::fabs(x - r[1].get<float>());
          }
          if (e > worst) { worst = e; at = f2(c); }
        }
        check(worst <= tol, k + ": its " + view + " silhouette within " + (tol * S.metre > 0.26f ? f2(tol * S.metre) + " block" : std::string("a quarter block")) + " of the reference's (worst " + f2(worst * S.metre) + " blocks, at " + at + " m)");
      };
      run("side", 2, dz, 0); run("top", 2, dz, 1); run("front", 1, dy, 1);
    }
    // each other cut measured on its own (a canopy's head on another sides piece): its silhouettes against its own
    for (int v = 1; v < (int)d->variants.size(); v++) {
      if (!d->variants[(size_t)v].contains("silhouette")) continue;
      mshape::Shape Sv;
      const std::vector<Tri> Tv = moduleTris(k, Sv, nullptr, v);
      const json silv = d->variants[(size_t)v]["silhouette"];
      const float tol = d->params.value("silTol", 0.25f) / Sv.metre;
      float worst = 0; std::string at;
      for (const char* view : {"side", "top", "front"}) for (const json& r : silv[view]) {
        const float c = r[0].get<float>(), w = std::string(view) == "front" ? silv.value("dy", 0.25f) : silv.value("dz", 0.25f);
        const std::vector<vec3> P = slab(Tv, std::string(view) == "front" ? 1 : 2, c - w * 0.5f, c + w * 0.5f);
        float e;
        if (P.empty()) e = 9.f;
        else if (std::string(view) == "side") { float lo = 1e9f, hi = -1e9f; for (const vec3& p : P) { lo = std::min(lo, p.y); hi = std::max(hi, p.y); } e = std::max(std::fabs(lo - r[1].get<float>()), std::fabs(hi - r[2].get<float>())); }
        else { float x = 0; for (const vec3& p : P) x = std::max(x, std::fabs(p.x)); e = std::fabs(x - r[1].get<float>()); }
        if (e > worst) { worst = e; at = std::string(view) + " " + f2(c); }
      }
      check(!Tv.empty() && worst <= tol, k + " cut " + d->cutIds[(size_t)v] + ": its silhouettes within a quarter block of the reference's (worst " + f2(worst * Sv.metre) + " blocks, " + at + " m)");
    }
    // its cells: the air in its room (or doorway), a deck under every cell of it you stand in, sealed round, glass cells
    // under its glass, room to stand and walk
    const mshape::Cells C = mshape::cellsOf(S);
    std::set<std::tuple<int, int, int>> air, solid;
    for (const ivec3& c : C.air) air.insert({c.x, c.y, c.z});
    for (auto* V : {&C.hull, &C.glass}) for (const ivec3& c : *V) solid.insert({c.x, c.y, c.z});
    int outside = 0, noDeck = 0, leaks = 0, stand = 0;
    for (const ivec3& c : C.air) {
      const vec3 m((float)c.x, (float)c.y + 0.5f, (float)c.z + 0.5f);
      if (!mshape::insideRoom(S, m) && !mshape::insideDoor(S, m)) outside++;
      if (c.y == 0 && !solid.count({c.x, -1, c.z})) noDeck++;
      if (c.y == 0 && air.count({c.x, 1, c.z})) stand++;
      for (const ivec3& dd : {ivec3(1, 0, 0), ivec3(-1, 0, 0), ivec3(0, 1, 0), ivec3(0, -1, 0), ivec3(0, 0, 1), ivec3(0, 0, -1)}) {
        const ivec3 n = c + dd;
        if (air.count({n.x, n.y, n.z}) || solid.count({n.x, n.y, n.z})) continue;
        if (((float)n.z + 0.5f - S.zFlange) * S.dir < 0) continue;   // (past its flange: the next module's)
        if (S.openFront && ((float)n.z + 0.5f - S.zNose()) * S.dir > 0) continue;   // (past its open front: the next module's room)
        leaks++;
      }
    }
    check(outside == 0 && noDeck == 0 && leaks == 0 && stand >= 12,
          k + ": its cells: the air inside its room, a deck under it to build on, sealed round (" + std::to_string(C.air.size()) + " air, " + std::to_string(stand) +
          " to stand in; " + std::to_string(outside) + " outside the room, " + std::to_string(noDeck) + " without a deck, " + std::to_string(leaks) + " open)");
    bool anyGlass = false; for (const auto& st : S.st) for (u8 g : st.glass) anyGlass |= g != 0;
    check(!anyGlass || !C.glass.empty(), k + ": cells under its glass let the light in (" + std::to_string(C.glass.size()) + ")");
    if (S.door) {
      int through = 0;
      for (const ivec3& c : C.air) if (c.y == 0 && ((float)c.z + 0.5f - S.zFlange) * S.dir > 0 && ((float)c.z + 0.5f - S.zRoom()) * S.dir < 0 && air.count({c.x, 1, c.z})) through++;
      check(through >= 1, k + ": its doorway walked through (" + std::to_string(through) + " cells wide)");
    }
  }

  // ---- the mounts measured from the reference (assets/ship_parts/measured_mounts.cpp): each cut on the face it was
  // measured for (side: the port side; top; belly; aft: a stern), its own planes taken back into the reference's frame,
  // its silhouettes against the reference's within a quarter block (a folding wing laid out flat, as in flight)
  {
    int measured = 0, plumed = 0, engines = 0; std::string bad;
    for (const std::string& k : keys) {
      const ShipModuleDef* d = shipModule(k);
      if (d->spine || d->build != "measured_mount") continue;
      for (const char* cut : {"side", "top", "belly", "aft"}) {
        const json& G = d->params.value(cut, json());
        if (!G.is_object() || !G.contains("silhouette")) continue;
        const std::string face = std::string(cut) == "side" ? "port" : cut;
        ShipAssembly A; A.design = "bench"; PlacedModule h, m;
        if (!shipPlace(face == "aft" ? "engine_room" : "hab_1x2", 0, h, 0) || !shipPlace(k, 0, m, 0, 0, face)) { bad += " " + k + "(place)"; continue; }
        A.spine.push_back(h); ShipAssembly B = A; B.mounts.push_back(m);
        auto MA = buildHull(A), MB = buildHull(B);
        auto key = [](const Quad& q) { char b[160]; snprintf(b, sizeof b, "%.3f %.3f %.3f %.3f %.3f %.3f %d", q.p[0].x, q.p[0].y, q.p[0].z, q.p[2].x, q.p[2].y, q.p[2].z, (int)q.mat); return std::string(b); };
        std::multiset<std::string> hostQ; for (const Quad& q : MA->quads) hostQ.insert(key(q));
        Section sec; sec.z0 = 0.f; sec.z1 = (float)h.def->length; sec.o = outlineOf(h.params); sec.def = h.def;
        const mat4 inv = glm::inverse(measuredMountFrame(sec, face) * measuredCutLocal(d->params, G));
        const vec3 off(0.5f, (float)SHIP_DECK_Y, 0.f);
        std::vector<Tri> T; int plumes = 0;
        for (const Quad& q : MB->quads) {
          if (auto it = hostQ.find(key(q)); it != hostQ.end()) { hostQ.erase(it); continue; }
          if (q.part == P_PLUME) { plumes++; continue; }
          if (matGlows(q.mat)) continue;   // (a nozzle's glowing throat: light, as its plume, not its body)
          mat4 Mv(1);   // (a moving part laid as in flight: a folding wing out flat)
          if (q.part >= P_MOVER && (size_t)(q.part - P_MOVER) < MB->movers.size()) Mv = Model::moverMatrix(MB->movers[(size_t)(q.part - P_MOVER)], 0.f);
          vec3 r[4]; for (int i = 0; i < 4; i++) r[i] = vec3(inv * vec4(vec3(Mv * vec4(q.p[i], 1.f)) - off, 1.f));
          T.push_back({r[0], r[1], r[2]}); if (!q.tri()) T.push_back({r[0], r[2], r[3]});
        }
        const json sil = G["silhouette"];
        // (a quarter block, or the part's own measured "silTol" where its many small parts outrun our straight runs)
        const float tol = G.value("silTol", 0.25f) / (7.f / 6.f);
        if (const char* dir = getenv("DUMP_MOUNTS_DIR")) {   // (each cut's planes in the reference's frame, for a contact sheet)
          if (FILE* f = fopen((std::string(dir) + "/" + k + "_" + cut + ".txt").c_str(), "w")) {
            for (const Tri& t : T) fprintf(f, "0 %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f\n", t[0].x, t[0].y, t[0].z, t[1].x, t[1].y, t[1].z, t[2].x, t[2].y, t[2].z);
            fclose(f);
          }
        }
        if (getenv("DUMP_MOUNT") && k == getenv("DUMP_MOUNT")) {
          Box bx; for (const Tri& t : T) for (const vec3& p : t) bx.add(p);
          fprintf(stderr, "%s %s: ours %.2f %.2f %.2f .. %.2f %.2f %.2f, %zu tris\n", k.c_str(), cut, bx.lo.x, bx.lo.y, bx.lo.z, bx.hi.x, bx.hi.y, bx.hi.z, T.size());
          if (FILE* f = fopen("build/tmp/st2/dump_mount.txt", "w")) { for (const Tri& t : T) fprintf(f, "0 %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f\n", t[0].x, t[0].y, t[0].z, t[1].x, t[1].y, t[1].z, t[2].x, t[2].y, t[2].z); fclose(f); }
        }
        float worst = 0; std::string at;
        for (const char* view : {"side", "top", "front"}) for (const json& r : sil[view]) {
          const float c = r[0].get<float>(), w = std::string(view) == "front" ? sil.value("dy", 0.25f) : sil.value("dz", 0.25f);
          // (a hair wider than the bin: a face lying on a bin's edge, its frame's rounding either side of it)
          const std::vector<vec3> P = slab(T, std::string(view) == "front" ? 1 : 2, c - w * 0.5f - 0.002f, c + w * 0.5f + 0.002f);
          float e;
          if (P.empty()) e = 9.f;
          else if (std::string(view) == "side") { float lo = 1e9f, hi = -1e9f; for (const vec3& p : P) { lo = std::min(lo, p.y); hi = std::max(hi, p.y); } e = std::max(std::fabs(lo - r[1].get<float>()), std::fabs(hi - r[2].get<float>()));
            if (getenv("DUMP_MOUNT") && k == getenv("DUMP_MOUNT") && e > tol) fprintf(stderr, "  side %.3f: ours %.2f..%.2f ref %.2f..%.2f\n", c, lo, hi, r[1].get<float>(), r[2].get<float>()); }
          else { float x = 0; for (const vec3& p : P) x = std::max(x, std::fabs(p.x)); e = std::fabs(x - r[1].get<float>());
            if (getenv("DUMP_MOUNT") && k == getenv("DUMP_MOUNT") && e > tol) fprintf(stderr, "  %s %.3f: ours %.2f ref %.2f\n", view, c, x, r[1].get<float>()); }
          if (e > worst) { worst = e; at = std::string(view) + " " + f2(c); }
        }
        check(!T.empty() && worst <= tol, k + " (" + cut + "): its silhouettes within " + f2(tol * 7.f / 6.f) + " block of the reference's (worst " + f2(worst * 7.f / 6.f) + " blocks, " + at + " m; " + std::to_string(T.size()) + " triangles)");
        measured++;
        if (!G.value("nozzles", json::array()).empty()) { plumed += plumes > 0; engines++; }
      }
    }
    check(measured >= 30 && bad.empty(), "the measured wings, boosters and engines: " + std::to_string(measured) + " cuts built on their faces" + bad);
    check(engines > 0 && plumed == engines, "a plume out of every measured nozzle while the drive burns (" + std::to_string(plumed) + " of " + std::to_string(engines) + ")");
  }

  // ---- every module on its own, in each of its variants
  for (const std::string& k : keys) {
    const ShipModuleDef* d = shipModule(k);
    Box first;
    for (int v = 0; v < (int)d->variants.size(); v++) {
      ShipAssembly A; A.design = "bench";
      PlacedModule m;
      if (d->spine) { shipPlace(k, v, m, 0); A.spine.push_back(m); }
      else {
        const ShipModuleKind* K = shipModuleKind(d->kind);
        const std::string face = K && !K->mount.empty() ? K->mount[0] : "port";
        const std::string host = benchFor(d->kind, face);
        if (host.empty()) { check(false, k + ": no spine module takes a " + d->kind + " on a " + face + " face"); break; }
        PlacedModule h; shipPlace(host, 0, h, 0); A.spine.push_back(h);
        shipPlace(k, v, m, 0, 0, face); A.mounts.push_back(m);
      }
      const std::string tag = k + " (variant " + std::to_string(v) + ")";
      const std::string why = shipAssemblyProblem(A);
      // its own planes: the bench's with it, less the bench's alone
      auto full = buildHull(A);
      size_t own = full->triangles();
      if (!d->spine) { ShipAssembly B = A; B.mounts.clear(); own -= buildHull(B)->triangles(); }
      size_t bad = 0, unpainted = 0, offCell = 0;
      Box box;
      for (const Quad& q : full->quads) {
        bool finite = true;
        for (const vec3& p : q.p) if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) finite = false;
        const vec3 n = q.tri() ? glm::cross(q.p[1] - q.p[0], q.p[2] - q.p[0]) : glm::cross(q.p[2] - q.p[0], q.p[3] - q.p[1]);
        if (!finite || glm::length(n) < 1e-7f) {
          bad++;
          if (getenv("DUMP_BAD")) fprintf(stderr, "bad plane %s mat %d part %d: (%.3f %.3f %.3f) (%.3f %.3f %.3f) (%.3f %.3f %.3f) (%.3f %.3f %.3f)\n", tag.c_str(), q.mat, (int)q.part,
                                         q.p[0].x, q.p[0].y, q.p[0].z, q.p[1].x, q.p[1].y, q.p[1].z, q.p[2].x, q.p[2].y, q.p[2].z, q.p[3].x, q.p[3].y, q.p[3].z);
        }
        if (!matGlows(q.mat) && (!matTile(q.mat) || !ts.index.count(matTile(q.mat)))) unpainted++;
        if (matPlate(q.mat)) for (const vec2& uv : q.uv) if (uv.x < -1e-3f || uv.x > 1.001f || uv.y < -1e-3f || uv.y > 1.001f) { offCell++; break; }
        if (q.part != P_PLUME) for (const vec3& p : q.p) box.add(p);
      }
      // (a module measured from the reference and drawn inside and out, its room and its glass, or a mount measured into its
      // many parts: up to 12000)
      // (the reference's biggest boosters, measured, plated a cell at a time: up to 15000)
      const size_t budget = d->build == "measured_mount" ? 15000 : d->params.contains("shape") ? 12000 : 8000;
      check(why.empty() && own > 20 && own <= budget, tag + ": builds on the bench, " + std::to_string(own) + " triangles of its own" + (why.empty() ? "" : " (" + why + ")"));
      check(bad == 0 && unpainted == 0 && offCell == 0, tag + ": every plane sound and painted, plates a cell each (" + std::to_string(bad) + " bad, " + std::to_string(unpainted) + " unpainted, " + std::to_string(offCell) + " off their cell)");
      check(full->farTriangles() > 0 && full->farTriangles() < full->triangles(), tag + ": a cheaper far silhouette (" + std::to_string(full->farTriangles()) + ")");
      if (v == 0) first = box;
      else {
        const float drift = std::max(glm::length(box.lo - first.lo), glm::length(box.hi - first.hi));
        check(drift < 2.f, tag + ": still the same module (its box within " + f2(drift) + " of the first variant's)");
      }
      // its moving parts: each has planes, a window, a flight state that moves it, a probe on the ground
      for (size_t i = 0; i < full->movers.size(); i++) {
        const Mover& mv = full->movers[i];
        size_t n = 0; Box mb;
        for (const Quad& q : full->quads) if (q.part == P_MOVER + i) { n++; for (const vec3& p : q.p) mb.add(p); }
        const mat4 F = Model::moverMatrix(mv, 0.f), L = Model::moverMatrix(mv, 1.f);
        const vec3 c = (mb.lo + mb.hi) * 0.5f, cf = vec3(F * vec4(c, 1)), cl = vec3(L * vec4(c, 1));
        check(n > 0 && mv.t0 < mv.t1 && glm::length(cl - c) < 1e-3f && glm::length(cf - c) > 0.2f,
              tag + ": its " + mv.name + " moves between its landed state (as built) and its flight state (" + f2(glm::length(cf - c)) + " away)");
        if (mv.hasProbe) check(mv.probe.y < full->lo.y + 0.6f, tag + ": its " + mv.name + "'s probe looks for ground under it");
        if (mv.name.rfind("legs", 0) == 0) {   // stowed: drawn up off the ground (any gear)
          float low = 1e9f; for (const Quad& q : full->quads) if (q.part == P_MOVER + i) for (const vec3& p : q.p) low = std::min(low, vec3(F * vec4(p, 1)).y);
          check(low > mb.lo.y + 0.3f, tag + ": in flight the gear draws up (" + f2(low - mb.lo.y) + " off the ground)");
        }
        if (mv.name == "lift") {   // landed: its platform on the ground under it; in flight: drawn up flush with the belly
          float landedLow = 1e9f, flightLow = 1e9f;
          for (const Quad& q : full->quads) if (q.part == P_MOVER + i) for (const vec3& p : q.p) { landedLow = std::min(landedLow, p.y); flightLow = std::min(flightLow, vec3(F * vec4(p, 1)).y); }
          check(std::fabs(landedLow - mv.probe.y) < 0.15f && flightLow > mv.probe.y + 0.35f, tag + ": its lift's platform lands on the ground (" + f2(landedLow - mv.probe.y) + ") and draws up flush (" + f2(flightLow - mv.probe.y) + " up)");
        }
        if (mv.name == "ramp") {   // stowed: in under the deck, level
          Box sb; for (const Quad& q : full->quads) if (q.part == P_MOVER + i) for (const vec3& p : q.p) sb.add(vec3(F * vec4(p, 1)));
          check(sb.hi.y < (float)SHIP_DECK_Y + 0.05f && sb.lo.y > (float)SHIP_DECK_Y - 1.0f, tag + ": in flight the ramp lies in under the deck (" + f2(sb.lo.y - SHIP_DECK_Y) + ".." + f2(sb.hi.y - SHIP_DECK_Y) + ")");
        }
        if (mv.name == "turret_elevation" && i > 0 && full->movers[i - 1].name == "turret_traverse") {   // the barrels stay in the head:
          // in flight they look where its traverse turned them, raised over it
          const vec3 d0 = c - mv.pivot, dh = mat3(Model::moverMatrix(full->movers[i - 1], 0.f)) * d0, df = cf - mv.pivot;
          const vec2 hh = glm::normalize(vec2(dh.x, dh.z)), hf = glm::normalize(vec2(df.x, df.z));
          check(glm::dot(hh, hf) > 0.995f && df.y > dh.y + 0.05f, tag + ": in flight its barrels look where its head turned and rise (" + f2(glm::degrees(std::acos(std::min(1.f, glm::dot(hh, hf))))) + " degrees off the head's heading, " + f2(df.y - dh.y) + " up)");
        }
      }
    }
  }

  // ---- the scout across world seeds
  {
    std::set<std::string> picks; int held = 0, built = 0, matched = 0, pairs = 0;
    for (i32 seed = 1; seed <= 24; seed++) {
      ShipAssembly A; shipAssembly("scout", seed * 7919, A);
      held += shipAssemblyProblem(A).empty();
      std::string p; for (auto* L : {&A.spine, &A.mounts}) for (const PlacedModule& m : *L) p += std::to_string(m.variant);
      picks.insert(p);
      const Model* M = shipHull("scout", seed * 7919);
      built += M && M->triangles() > 4000;
      // the wings a matched pair: the port one's planes mirror the starboard one's
      std::map<std::string, std::vector<int>> byModule;
      for (size_t i = 0; i < A.mounts.size(); i++) byModule[A.mounts[i].def->key].push_back(A.mounts[i].variant);
      for (auto& [k, vs] : byModule) if (vs.size() > 1) { pairs++; matched += std::all_of(vs.begin(), vs.end(), [&](int x) { return x == vs[0]; }); }
    }
    check(held == 24 && built == 24, "the scout holds together and builds for every world seed (" + std::to_string(held) + ", " + std::to_string(built) + " of 24)");
    check(picks.size() >= 4, "its modules' variants vary from world to world (" + std::to_string(picks.size()) + " different cuts in 24 worlds)");
    check(pairs > 0 && matched == pairs, "a module used twice (the wings, the thruster stacks) takes the same variant both sides");
    ShipAssembly A; shipAssembly("scout", 0, A);
    const auto st = shipAssemblyStats(A);
    auto g = [&](const char* k) { auto it = st.find(k); return it == st.end() ? 0.f : it->second; };
    check(g("cargo") >= 5 && g("fuel") >= 20 && g("speed") >= 1.f && g("agility") > 0 && g("scan") > 0, "its stats add up from its modules (cargo " + f2(g("cargo")) + ", fuel " + f2(g("fuel")) + ", speed " + f2(g("speed")) + ", agility " + f2(g("agility")) + ")");
  }

  // ---- cuts: a module's variants are a part tree (common/part_tree.h: one slot, "cut", a variant a cut by id); a bought
  // part is exactly the cut bought, a salvaged one the seed's pick; a ship's record keeps its cuts and rebuilds the same
  // assembly from them; a ship saved before cuts were part trees keeps what the old pick gave it
  {
    const ShipModuleDef* w = shipModule("wing_swept");
    check(w && w->cuts.slots.size() == 1 && w->cuts.slots[0].name == "cut" && w->cuts.slots[0].variants.size() == w->variants.size() && w->cutIds.size() == w->variants.size(),
          "a module's cuts are a part tree: one slot, \"cut\", a variant a cut by its id");
    bool named = true;
    { ShipAssembly S; shipAssembly("scout", 0, S);
      for (const auto* v : {&S.spine, &S.mounts}) for (const PlacedModule& m : *v) for (const std::string& id : m.def->cutIds) named &= !(id.size() <= 3 && id[0] == 'v'); }
    check(named, "the scout's modules' cuts named in their families' data (a save keeps the name, never the list position)");
    {   // every family's every cut has its own id in the data, unique in its module
      bool ids = true; std::string which;
      if (auto sm = readJson(dataDir() / "space" / "ship_modules.json")) for (auto& [key, m] : (*sm)["modules"].items()) {
        std::set<std::string> seen;
        for (auto& v : m.value("variants", json::array())) { const std::string id = v.value("id", std::string()); if (id.empty() || !seen.insert(id).second) { ids = false; which = key; } }
      }
      check(ids, "every module's cuts carry their own ids in the data, unique in the module" + (which.empty() ? std::string() : " (" + which + ")"));
    }
    bool bought = w != nullptr;
    if (w) for (i32 s : {7, 99, 12345, -4}) bought &= shipModuleCut(*w, s, json{{"cut", "drooped"}}) == shipCutIndex(*w, "drooped");
    check(bought, "a bought part is exactly the cut bought, whatever the world's seed");
    std::set<std::string> seen; bool pair = true;
    for (i32 s = 1; s < 60; s++) {
      ShipAssembly A; shipAssembly("scout", s * 104729, A);
      std::string cut;
      for (const PlacedModule& m : A.mounts) if (m.def->key == "wing_swept") { if (cut.empty()) cut = m.cut; else pair &= cut == m.cut; }
      seen.insert(cut);
    }
    check(pair && seen.size() > 1, "a salvaged part rolls its cut by the world's seed: a pair matches, worlds differ (" + std::to_string(seen.size()) + " cuts seen)");
    ShipAssembly A, B; shipAssembly("scout", 4242, A);
    const json cuts = shipAssemblyCuts(A);
    shipAssembly("scout", 31337, B, cuts);
    check(shipAssemblyCuts(B) == cuts && !cuts.empty(), "a ship's record of cuts rebuilds the same assembly under any seed");
    const json legacy = shipCutsFor("scout", 4242, true);
    bool kept = !legacy.empty();
    for (auto& [k, id] : legacy.items()) { const ShipModuleDef* d = shipModule(k); kept &= d && id.get<std::string>() == d->cutIds[(size_t)shipModuleVariant(*d, 4242)]; }
    check(kept, "a ship saved before keeps the cuts the old pick gave it");
  }

  // ---- a template's cells by kind (a module drawn as a mesh keeps blocks only for its deck, collision and air)
  {
    ShipModuleDef d; d.key = "test_kinds"; d.kind = "hab"; d.spine = true; d.length = 3; d.halfWidth = 2; d.roof = 3;
    d.interior = json::parse(R"({"shell": [0, 2], "deck": "sk_frame", "ops": [
      {"op": "cells", "kind": "deck", "at": [[0, -1, 1]]}, {"op": "cells", "kind": "air", "at": [[2, 0, 1]]},
      {"op": "cells", "kind": "solid", "at": [[2, 1, 1]]}, {"op": "cells", "kind": "seal", "at": [[2, 2, 1]]},
      {"op": "cells", "kind": "doorway", "at": [[-2, 0, 1]]}, {"op": "cells", "block": "sk_frame_glass", "at": [[-2, 1, 1]]}]})");
    ShipAssembly A; PlacedModule m; m.def = &d; m.z = 0; A.spine.push_back(m);
    std::map<std::tuple<int, int, int>, ShellCell> got;
    for (const ShellCell& c : shipShell(A)) got[{c.p.x, c.p.y, c.p.z}] = c;
    const int D = SHIP_DECK_Y;
    auto at = [&](int x, int y, int z) { return got[{x, D + y, z}]; };
    check(at(0, -1, 1).key == "sk_frame" && at(2, 0, 1).air && at(2, 1, 1).key == "sk_canopy" && at(2, 2, 1).key == "sk_canopy"
          && at(-2, 0, 1).doorway && at(-2, 0, 1).key == "sk_air_curtain" && at(-2, 1, 1).key == "sk_frame_glass",
          "a template's cells by kind: deck, air, invisible solid, seal, doorway, or a block by key");
  }

  // ---- the ship builder (sim/ship_builder.h): where a part fits, the ship with it and without it, the limits; parts as
  // items, made exactly, salvaged rolled; the ship's record of its assembly
  std::map<std::string, ShipAssembly> built;   // (refitted scouts: their rooms and outside checked with the designs below)
  {
    ShipAssembly A; shipAssembly("scout", 0, A);
    const auto habSnaps = shipSnaps(A, "hab_core");
    check(!habSnaps.empty(), "a hab fits the scout's spine: " + std::to_string(habSnaps.size()) + " seams (" + (habSnaps.empty() ? std::string() : habSnaps.back().label) + ")");
    ShipAssembly B; std::string why;
    const bool fit = !habSnaps.empty() && shipFitted(A, habSnaps.back(), "", B, &why);
    const int hl = shipModule("hab_core")->length;
    check(fit && B.spine.size() == A.spine.size() + 1 && B.spine.back().z == A.spine.back().z + hl, "a hab goes in at a seam, the engine section moving aft by its length" + (fit ? std::string() : ": " + why));
    bool mountsFollow = fit;
    if (fit) for (size_t i = 0; i < A.mounts.size(); i++) mountsFollow &= B.mounts[i].def == A.mounts[i].def && B.spine[(size_t)B.mounts[i].on].def == A.spine[(size_t)A.mounts[i].on].def;
    check(mountsFollow, "... the mounts staying on their modules");
    std::vector<ShipSnap> wingSnaps;   // (a side of the new hab)
    if (fit) for (const ShipSnap& w : shipSnaps(B, "wing_swept")) if (w.on == habSnaps.back().spineAt) wingSnaps.push_back(w);
    ShipAssembly C;
    const bool wing = !wingSnaps.empty() && shipFitted(B, wingSnaps.front(), "short", C, &why);
    check(wing && C.mounts.back().cut == "short", "a wing fits a free side of the new hab, its cut the part's (" + (wingSnaps.empty() ? std::string("no place") : wingSnaps.front().label) + ")");
    ShipAssembly D;
    const bool off = wing && shipRemoved(C, true, (int)habSnaps.back().spineAt, D, &why);
    check(off && D.spine.size() == A.spine.size() && D.mounts.size() == A.mounts.size() && D.spine.back().z == A.spine.back().z, "the hab taken off again, its wing with it: the ship as it was (" + std::to_string(D.spine.size()) + " spine, " + std::to_string(D.mounts.size()) + " mounts of " + std::to_string(A.mounts.size()) + (off ? std::string() : "; " + why) + ")");
    check(!shipRemoved(A, true, 0, D) && !shipRemoved(A, true, (int)A.spine.size() - 1, D), "the cockpit and the engine section stay");
    ShipAssembly big = A;
    for (int i = 0; i < 101; i++) big.mounts.push_back(A.mounts.front());
    check(!shipLimitsProblem(big).empty(), "the builder's limits: " + shipLimitsProblem(big));
    {   // by kind: four wing pairs fit, a fifth refused; ten engines fit, an eleventh refused; four gear, a fifth refused
      auto withMounts = [&](const std::string& mod, const std::string& face, int n) {
        ShipAssembly X = A; PlacedModule m;
        for (int i = 0; i < n; i++) if (shipPlace(mod, 0, m, 0, 1, face == "both" ? (i % 2 ? "starboard" : "port") : face)) X.mounts.push_back(m);
        return X;
      };
      int wingsNow = 0; for (const PlacedModule& m : A.mounts) wingsNow += m.def->kind == "wing";
      const ShipAssembly W4 = withMounts("wing_e", "both", 8 - wingsNow), W5 = withMounts("wing_e", "both", 10 - wingsNow);
      check(shipLimitsProblem(W4).empty() && shipLimitsProblem(W5).find("wings") != std::string::npos, "four wing pairs fit, a fifth is refused (" + shipLimitsProblem(W5) + ")");
      int drivesNow = 0; for (const PlacedModule& m : A.mounts) drivesNow += m.def->kind == "drive" || m.def->kind == "thrusters" || m.def->kind == "booster";
      const ShipAssembly E10 = withMounts("booster_a", "both", 10 - drivesNow), E11 = withMounts("booster_a", "both", 11 - drivesNow);
      check(shipLimitsProblem(E10).empty() && shipLimitsProblem(E11).find("engines") != std::string::npos, "ten engines fit, an eleventh is refused (" + shipLimitsProblem(E11) + ")");
      int gearNow = 0; for (const PlacedModule& m : A.mounts) gearNow += m.def->kind == "legs";
      const ShipAssembly G5 = withMounts("legs_squat", "belly", 5 - gearNow);
      check(shipLimitsProblem(G5).find("landing gear") != std::string::npos, "a fifth landing gear is refused (" + shipLimitsProblem(G5) + ")");
    }
    ShipAssembly R;
    check(fit && shipAssemblyFromJson(shipAssemblyToJson(C), R) && shipAssemblyToJson(R) == shipAssemblyToJson(C), "the ship's record of its assembly rebuilds it");
    const ItemStack it = shipPartItem("wing_swept", "drooped");
    std::string m, c;
    check(shipPartOf(it, m, c) && m == "wing_swept" && c == "drooped" && it.tag.value("name", std::string()).find("Swept Wing") == 0, "a ship part is an item, its tag the module and its cut");
    std::set<std::string> cuts; bool same = true;
    for (u64 s = 1; s < 40; s++) { std::string mm, cc; shipPartOf(shipPartSalvaged("wing_swept", s * 7777), mm, cc); cuts.insert(cc); std::string m2, c2; shipPartOf(shipPartSalvaged("wing_swept", s * 7777), m2, c2); same &= cc == c2; }
    check(cuts.size() > 1 && same, "a part salvaged from a wreck rolls its cut by the wreck (" + std::to_string(cuts.size()) + " cuts seen), the same wreck the same");
    check(!shipPartMaterials("hab_core").empty() && !shipPartMaterials("wing_swept").empty(), "making a part takes materials");
    // wrecks salvaged (sim/ship_salvage.h; the odds over many wrecks: tools/test_ship_hold.cpp): every wreck on the other
    // worlds names its kind; a ship's wreck gives real parts, never a cockpit on the ground; the same wreck the same
    {
      int wrecks = 0; std::string bad;
      for (const BlockDef& b : reg().blocks) if (b.str("organicShape") == "wreck") { wrecks++; if (b.str("salvage").empty()) bad += " " + b.key; }
      check(wrecks >= 3 && bad.empty(), "every wreck on the other worlds names its salvage (" + std::to_string(wrecks) + " wrecks" + (bad.empty() ? std::string() : ", none in:" + bad) + ")");
      bool steady = true, real = true, cockpit = false; int parts = 0;
      for (int i = 0; i < 300; i++) {
        const ivec3 at(i * 37 - 5000, 1600 + i % 9, i * 53 - 900);
        const SalvageLoot a = wreckLoot(12345, 6, at, "ship_wreck"), b = wreckLoot(12345, 6, at, "ship_wreck");
        steady &= a.items.size() == b.items.size() && a.cls == b.cls;
        for (size_t k = 0; k < a.items.size() && k < b.items.size(); k++) steady &= a.items[k].id == b.items[k].id && a.items[k].tag == b.items[k].tag;
        for (const ItemStack& it : a.items) { std::string mm, cc; if (!shipPartOf(it, mm, cc)) continue; parts++; real &= shipModule(mm) && shipCutIndex(*shipModule(mm), cc) >= 0; cockpit |= shipModule(mm) && shipModule(mm)->kind == "cockpit"; }
      }
      check(steady, "the same wreck gives the same every time");
      check(parts > 300 && real && !cockpit, "a ship's wreck gives real ship parts with their cuts (" + std::to_string(parts) + " over 300 wrecks), never a cockpit on the ground");
    }
    if (fit) built["scout + a hab"] = B;
    // the builder's grid (sim/ship_modules.h ShipBranch): a walkway beside the scout's cabin (its doorway side kept) and a
    // second on its roof as the deck above; walked into, breathed, lit, climbed to by the holo-tube
    {
      const auto side = shipSnaps(A, "hab_1x1"), deck = shipSnaps(A, "hab_1x1");
      const ShipSnap* sSide = nullptr; const ShipSnap* sTop = nullptr;
      for (const ShipSnap& x : side) if (x.on == 1 && x.face == "starboard") sSide = &x;
      for (const ShipSnap& x : deck) if (x.on == 1 && x.face == "top") sTop = &x;
      bool portOffered = false; for (const ShipSnap& x : side) portOffered |= x.on == 1 && x.face == "port";
      check(sSide && sTop && !portOffered, "a room branches beside the cabin (" + std::string(sSide ? sSide->label : "none") + ") and on its roof (" + std::string(sTop ? sTop->label : "none") + "), never over its doorway");
      ShipAssembly G1, G2; std::string why;
      const bool fit1 = sSide && shipFitted(A, *sSide, "", G1, &why);
      const ShipSnap* sTop2 = nullptr; std::vector<ShipSnap> deck2;
      if (fit1) { deck2 = shipSnaps(G1, "hab_1x1"); for (const ShipSnap& x : deck2) if (x.on == 1 && x.face == "top") sTop2 = &x; }
      const bool fit2 = sTop2 && shipFitted(G1, *sTop2, "", G2, &why);
      check(fit1 && fit2 && shipAssemblyProblem(G2).empty(), "both fitted, the ship holding together" + (why.empty() ? std::string() : ": " + why));
      { ShipAssembly L; std::vector<ShipSnap> ls = shipSnaps(A, "hab_1x2"); const ShipSnap* t = nullptr; for (const ShipSnap& x : ls) if (x.on == 1 && x.face == "top") t = &x;
        check(t && !shipFitted(A, *t, "", L), "a room longer than the one it branches off is refused (it would reach over its neighbours)"); }
      bool wingRefused = true; for (const ShipSnap& x : shipSnaps(G2, "wing_swept")) wingRefused &= !(x.on == 1 && x.face == "starboard");
      check(wingRefused, "a wing no longer offered on the face the room took");
      if (fit2) {
        built["scout + a side room + a deck"] = G2;
        const std::vector<ShellCell> sh = shipShell(G2);
        std::map<std::tuple<int, int, int>, const ShellCell*> cl;
        for (const ShellCell& c : sh) cl[{c.p.x, c.p.y, c.p.z}] = &c;
        auto at = [&](int x, int y, int z) -> const ShellCell* { auto it = cl.find({x, y, z}); return it == cl.end() ? nullptr : it->second; };
        auto open = [&](int x, int y, int z) { const ShellCell* c = at(x, y, z); return c && (c->air || c->key == "sk_holo_tube"); };
        const int D = SHIP_DECK_Y;
        ShipBranch bs, bt; shipBranchOf(G2, G2.mounts[G2.mounts.size() - 2], bs); shipBranchOf(G2, G2.mounts.back(), bt);
        if (getenv("DEBUG_GRID")) { for (int z = -4; z <= 4; z++) for (int x : {3, 4, 5, 9, 10}) { const ShellCell* c = at(x, D, z); printf("  %d,0,%d: %s\n", x, z, c ? (c->air ? "air" : c->key.c_str()) : "none"); } for (int z = -3; z <= 1; z++) { const ShellCell* c = at(0, D, z); printf("  cabin 0,0,%d: %s\n", z, c ? (c->air ? "air" : c->key.c_str()) : "none"); }
          printf("  side z %d dx %d pz %d..%d; top z %d dy %d pz %d\n", bs.z, bs.dx, bs.pz0, bs.pz1, bt.z, bt.dy, bt.pz0); }
        // walkable from the cabin: a fill along the decks (air over a solid deck) and up the holo-tube
        std::set<std::tuple<int, int, int>> seen; std::vector<ivec3> st = {ivec3(0, D, 0)};
        while (!st.empty()) {
          const ivec3 q = st.back(); st.pop_back();
          if (!open(q.x, q.y, q.z) || !seen.insert({q.x, q.y, q.z}).second || seen.size() > 20000) continue;
          for (const ivec3& d : {ivec3(1, 0, 0), ivec3(-1, 0, 0), ivec3(0, 0, 1), ivec3(0, 0, -1), ivec3(0, 1, 0), ivec3(0, -1, 0)}) st.push_back(q + d);
        }
        const bool reachSide = seen.count({bs.dx, D, bs.z + 3}) > 0, reachDeck = seen.count({0, D + bt.dy, bt.z + 2}) > 0;
        check(reachSide && reachDeck, "the side room through its doorway and the deck above up the holo-tube, both in the cabin's air (" + std::to_string(seen.size()) + " cells)");
        int noDeck = 0, tube = 0, lamps = 0;
        for (auto& [kk, cp] : cl) {
          const ShellCell& c = *cp;
          if (c.key == "sk_holo_tube") tube++;
          if (c.key == "sk_lamp_cell" && (c.p.x >= bs.dx - 3 || c.p.y > D + 3)) lamps++;
          if (c.air && (c.p.x > 3 || c.p.y > D + 3)) { const ShellCell* u = at(c.p.x, c.p.y - 1, c.p.z); if (!u || u->air || u->key == "sk_holo_tube") if (c.p.y == D || c.p.y == D + bt.dy) { noDeck++; if (getenv("DEBUG_GRID")) printf("  no deck under %d,%d,%d\n", c.p.x, c.p.y - D, c.p.z); } }
        }
        check(noDeck == 0 && tube >= 4 && lamps >= 2, "the rooms walkable (" + std::to_string(noDeck) + " floor cells over nothing), the holo-tube a climbable column (" + std::to_string(tube) + " cells), lit (" + std::to_string(lamps) + " lamps)");
        const auto H = buildHull(G2);
        Box bx; for (const Quad& q : H->quads) for (const vec3& v : q.p) bx.add(v);
        check(bx.hi.x > 10.f && bx.hi.y > SHIP_DECK_Y + 6.f, "its outside built where the rooms stand (to x " + f2(bx.hi.x) + ", y " + f2(bx.hi.y - SHIP_DECK_Y) + ")");
      }
    }
    if (wing) built["scout + a hab + a wing"] = C;
  }

  // ---- modules compose: a ship's cells from its modules' templates (gen/ship_shell.h) seal its rooms, a lift lays its
  // hatch, and its outside from the same assembly covers its frame ring (the scout, and a longer ship with a hab inserted)
  std::vector<std::string> designs = shipAssemblyKeys();
  for (auto& [k, v] : built) designs.push_back(k);
  for (const std::string& design : designs) {   // (every assembly: the scout, test_long, the showcases; the builder's refits)
    ShipAssembly A;
    if (built.count(design)) A = built[design];
    else if (!shipAssembly(design, 0, A)) { check(false, std::string(design) + ": an assembly"); continue; }
    const std::vector<ShellCell> shell = shipShell(A);
    std::map<std::tuple<int, int, int>, const ShellCell*> cells;
    for (const ShellCell& c : shell) cells[{c.p.x, c.p.y, c.p.z}] = &c;
    auto solid = [&](int x, int y, int z) { auto it = cells.find({x, y, z}); return it != cells.end() && !it->second->air; };
    ivec3 lo(1 << 20), hi(-(1 << 20));
    for (auto& [k, c] : cells) { auto [x, y, z] = k; lo = glm::min(lo, ivec3(x, y, z)); hi = glm::max(hi, ivec3(x, y, z)); }
    // sealed: a fill from inside the first hab never leaves the shell's box
    bool leak = false; size_t room = 0;
    {
      const int hz = A.spine.size() > 1 ? A.spine[1].z + 2 : 0;
      std::set<std::tuple<int, int, int>> seen; std::vector<ivec3> st = {ivec3(0, SHIP_DECK_Y, hz)};
      while (!st.empty() && !leak) {
        const ivec3 p = st.back(); st.pop_back();
        if (glm::any(glm::lessThan(p, lo)) || glm::any(glm::greaterThan(p, hi))) { leak = true; if (getenv("DEBUG_GRID")) printf("  leak at %d,%d,%d\n", p.x, p.y - SHIP_DECK_Y, p.z); break; }
        if (solid(p.x, p.y, p.z) || !seen.insert({p.x, p.y, p.z}).second) continue;
        if (getenv("DEBUG_GRID") && !cells.count({p.x, p.y, p.z})) printf("  %s: open outside cell %d,%d,%d\n", design.c_str(), p.x, p.y - SHIP_DECK_Y, p.z);
        for (const ivec3& d : {ivec3(1, 0, 0), ivec3(-1, 0, 0), ivec3(0, 1, 0), ivec3(0, -1, 0), ivec3(0, 0, 1), ivec3(0, 0, -1)}) st.push_back(p + d);
      }
      room = seen.size();
    }
    check(!leak && room > 150, std::string(design) + ": its modules' cells seal its rooms (" + std::to_string(room) + " cells of air inside)");
    int hatches = 0;
    for (const PlacedModule& m : A.mounts) if (m.def->kind == "lift") {
      const auto at = m.params.value("at", json::array());
      if (at.size() < 2) continue;
      const int hx = (int)std::lround(at[0].get<float>()), hz = A.spine[(size_t)m.on].z + (int)std::floor(at[1].get<float>());   // (under the platform's middle)
      hatches += solid(hx, SHIP_DECK_Y - 1, hz) && cells[{hx, SHIP_DECK_Y - 1, hz}]->key == "sk_floor_hatch";
    }
    if (std::string(design) == "test_long" || std::string(design) == "showcase_gear") check(hatches == 1, std::string(design) + ": its lift lays a floor hatch in the deck over the platform");
    // its outside covers the frame ring's outward faces (the openings looking out clear)
    auto M = buildHull(A);
    std::vector<std::array<vec3, 4>> T, TB;   // (triangles and their normal; TB the body alone: a floor hatch looks down past its own ramp)
    for (const Quad& q : M->quads) {
      if (q.part == P_PLUME) continue;
      const vec3 n = q.normal();
      T.push_back({q.p[0], q.p[1], q.p[2], n});
      if (!q.tri()) T.push_back({q.p[0], q.p[2], q.p[3], n});
      if (q.part < P_MOVER) { TB.push_back({q.p[0], q.p[1], q.p[2], n}); if (!q.tri()) TB.push_back({q.p[0], q.p[2], q.p[3], n}); }
    }
    auto hits = [&](vec3 o, vec3 d, int& wind) {   // crossings out minus in, and whether anything is met
      std::vector<std::pair<float, int>> H;
      for (const auto& t : T) {
        const vec3 e1 = t[1] - t[0], e2 = t[2] - t[0], p = glm::cross(d, e2); const float det = glm::dot(e1, p);
        if (std::fabs(det) < 1e-9f) continue;
        const vec3 s = o - t[0]; const float u = glm::dot(s, p) / det; if (u < 0 || u > 1) continue;
        const vec3 qv = glm::cross(s, e1); const float v = glm::dot(d, qv) / det; if (v < 0 || u + v > 1) continue;
        const float tt = glm::dot(e2, qv) / det;
        if (tt > 1e-4f && tt < 40.f) H.push_back({tt, glm::dot(t[3], d) > 0 ? 1 : -1});
      }
      std::sort(H.begin(), H.end());
      wind = 0; float lt = -1; int ls = 0;
      for (auto [tt, sg] : H) { if (std::fabs(tt - lt) < 1e-4f && sg == ls) continue; wind += sg; lt = tt; ls = sg; }
      return !H.empty();
    };
    int faces = 0, covered = 0, open = 0, clear = 0;
    std::string bare;   // (the first faces not covered: block@x,y,z/its way out)
    for (auto& [k, c] : cells) {
      if (c->air || c->key == "sk_canopy" || c->key == "sk_canopy_bay") continue;
      if (const BlockId bid = reg().blockId(c->key); bid && reg().block(bid).render == Render::None) continue;   // (never drawn: a module's own cells, its mesh drawn round them)
      auto [x, y, z] = k;
      for (const ivec3& d : {ivec3(1, 0, 0), ivec3(-1, 0, 0), ivec3(0, 1, 0), ivec3(0, -1, 0), ivec3(0, 0, 1), ivec3(0, 0, -1)}) {
        const ivec3 q = ivec3(x, y, z) + d;
        if (cells.count({q.x, q.y, q.z})) continue;   // (a face on another cell or on the rooms' air: inside)
        bool inRoom = false;   // (a face on a room: the fill reached it)
        if (!inRoom) {
          const bool outsideBox = glm::any(glm::lessThan(q, lo)) || glm::any(glm::greaterThan(q, hi));
          // (an unset cell inside the box is the rooms' air when the fill from inside reaches it: approximate by its row
          // being within the walls and under the roof)
          int hw = 4, roof = 3;   // (the spine module over that row: its walls' half width and its roof)
          for (const PlacedModule& m : A.spine) if (q.z >= m.z && q.z < m.z + m.def->length) { hw = m.def->halfWidth; roof = m.def->roof; }
          if (!outsideBox && std::abs(q.x) < hw && q.y >= SHIP_DECK_Y && q.y < SHIP_DECK_Y + roof) inRoom = true;
        }
        if (inRoom) continue;
        const vec3 dn(d), fc = vec3(x, y, z) + vec3(0.5f) + dn * 0.5f;
        const bool opening = c->doorway || c->key == "sk_frame_glass" || c->key == "sk_floor_hatch";
        int w = 0;
        if (opening) {
          if (c->doorway && (y < SHIP_DECK_Y ? d.y != -1 : d.x == 0)) continue;   // (a floor hatch's doorway looks down, a wall's out sideways)
          if (c->key == "sk_frame_glass" && d.x == 0 && d.y != 1) continue;
          if (c->key == "sk_floor_hatch") continue;   // (under the belly: the lift's well)
          const bool hatch = c->doorway && y < SHIP_DECK_Y;
          if (hatch) std::swap(T, TB);
          const bool met = hits(fc, dn, w);
          if (hatch) std::swap(T, TB);
          open++; if (!met) clear++; else if (getenv("DEBUG_GLASS")) printf("  %s: opening (%d,%d,%d) dir (%d,%d,%d) blocked\n", std::string(design).c_str(), x, y, z, d.x, d.y, d.z);
          continue;
        }
        faces++;
        bool ok = true;
        const vec3 U = std::fabs(dn.x) > 0.5f ? vec3(0, 1, 0) : vec3(1, 0, 0), V = glm::cross(dn, U);
        for (float a : {-0.4f, 0.f, 0.4f}) for (float b : {-0.4f, 0.f, 0.4f}) if (!hits(fc + U * a + V * b, dn, w) || w < 1) { ok = false; break; }
        covered += ok;
        if (!ok && bare.size() < 120) bare += " " + c->key + "@" + std::to_string(x) + "," + std::to_string(y - SHIP_DECK_Y) + "," + std::to_string(z) + "/" + std::to_string(d.x) + std::to_string(d.y) + std::to_string(d.z);
      }
    }
    bool meshed = true;   // (every spine module one mesh inside and out: its cells never drawn, nothing of a frame ring to cover but a fitting's)
    for (const PlacedModule& m : A.spine) meshed &= m.params.contains("shape");
    check((faces > 200 || meshed) && covered == faces, std::string(design) + ": its outside covers its frame ring (" + std::to_string(covered) + " of " + std::to_string(faces) + " faces" + (bare.empty() ? "" : ";" + bare) + ")");
    check(open >= 8 && clear == open, std::string(design) + ": its openings look out clear (" + std::to_string(clear) + " of " + std::to_string(open) + ")");
  }

  // ---- the starship families (sim/starships.h): each a part tree of our ship parts; twenty seeds give twenty ships, each
  // holding together and building sound, none the same
  {
    const auto fams = starshipFamilies();
    check(fams.size() == 8, "the eight starship families have their trees (" + std::to_string(fams.size()) + ")");
    for (const std::string& f : fams) {
      std::set<std::string> seen; int held = 0, sound = 0, dressed = 0; std::string why;
      for (u64 seed = 1; seed <= 20; seed++) {
        ShipAssembly A;
        if (!starshipAssembly(f, seed * 7919u, A)) { why = "no assembly at seed " + std::to_string(seed); continue; }
        const std::string p = shipAssemblyProblem(A);
        if (p.empty()) held++; else why = p;
        seen.insert(shipAssemblyToJson(A).dump());
        dressed += A.mounts.size() >= 3;
        auto H = buildHull(A); size_t bad = 0;
        for (const Quad& q : H->quads) {
          const vec3 n = q.tri() ? glm::cross(q.p[1] - q.p[0], q.p[2] - q.p[0]) : glm::cross(q.p[2] - q.p[0], q.p[3] - q.p[1]);
          if (!std::isfinite(n.x) || glm::length(n) < 1e-7f) bad++;
        }
        sound += bad == 0 && H->triangles() > 1000;
      }
      check(held == 20 && sound == 20 && dressed == 20, f + ": twenty seeded ships hold together and build sound, each dressed (" + std::to_string(held) + ", " + std::to_string(sound) + ", " + std::to_string(dressed) + (why.empty() ? "" : "; " + why) + ")");
      check(seen.size() == 20, f + ": twenty seeds, twenty different ships (" + std::to_string(seen.size()) + ")");
    }
    ShipAssembly a, b; starshipAssembly("hauler", 42, a); starshipAssembly("hauler", 42, b);
    check(shipAssemblyToJson(a) == shipAssemblyToJson(b), "the same family and seed, the same ship");
    // their paint (sim/ship_paint.h): each family's ships in its own schemes, the plates coated, the stripe and the lights
    // the scheme's; the scout bare; a part's own colour on its plates only; the record keeps it all
    std::set<std::string> schemes; int coated = 0, striped = 0, lit = 0;
    for (const std::string& f : fams) for (u64 seed = 1; seed <= 6; seed++) {
      ShipAssembly A; if (!starshipAssembly(f, seed * 7919u, A)) continue;
      schemes.insert(A.paint);
      auto H = buildHull(A); size_t plates = 0, painted = 0; std::set<u32> cols;
      for (const Quad& q : H->quads) {
        if (matGlows(q.mat)) { lit += q.paint != 0; continue; }
        if (!matPlate(q.mat)) continue;
        plates++; if (q.paint) { painted++; cols.insert(q.paint); }
      }
      coated += plates > 0 && painted * 2 > plates;
      striped += cols.size() >= 2;
    }
    check(schemes.size() >= 12 && !schemes.count(""), "the starship families wear their own schemes (" + std::to_string(schemes.size()) + " seen over 48 ships)");
    check(coated == 48 && striped == 48 && lit > 0, "their plates coated, a second colour or stripe on each, their trim lights the scheme's (" + std::to_string(coated) + ", " + std::to_string(striped) + ", " + std::to_string(lit) + ")");
    ShipAssembly S0; shipAssembly("scout", 0, S0);
    size_t bare = 0; for (const Quad& q : buildHull(S0)->quads) bare += q.paint != 0;
    check(S0.paint.empty() && bare == 0, "the scout keeps its gunmetal (" + std::to_string(bare) + " painted)");
    ShipAssembly S1 = S0; S1.paint = "red_white"; S1.mounts[0].params["paint"] = "416EB4"; S1.mounts[0].own = json{{"paint", "416EB4"}};
    ShipAssembly S2; const bool back = shipAssemblyFromJson(shipAssemblyToJson(S1), S2);
    check(back && S2.paint == "red_white" && S2.mounts[0].params.value("paint", std::string()) == "416EB4", "a repainted ship's record keeps its scheme and a part's own colour");
    size_t blue = 0; for (const Quad& q : buildHull(S1)->quads) blue += (q.paint & 0xFFFFFFu) == ((0xB4u << 16) | (0x6Eu << 8) | 0x41u);
    check(blue > 10, "a part painted with a dye wears that colour (" + std::to_string(blue) + " planes)");
  }

  printf("\n%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
