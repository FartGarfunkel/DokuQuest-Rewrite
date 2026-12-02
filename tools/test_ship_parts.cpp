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
// A new family's modules are picked up and checked here with no change to this file.
#include "core/init.h"
#include "core/registry.h"
#include "assets/ship_hull.h"
#include "assets/tileset.h"
#include "gen/ship_realm.h"
#include "gen/ship_shell.h"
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
    if (!d->spine) continue;
    auto it = d->snaps.find(face);
    if (it != d->snaps.end() && std::find(it->second.begin(), it->second.end(), kind) != it->second.end()) return k;
  }
  return "";
}
struct Box { vec3 lo{1e9f}, hi{-1e9f}; void add(vec3 p) { lo = glm::min(lo, p); hi = glm::max(hi, p); } };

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
        if (!finite || glm::length(n) < 1e-7f) bad++;
        if (!matGlows(q.mat) && (!matTile(q.mat) || !ts.index.count(matTile(q.mat)))) unpainted++;
        if (matPlate(q.mat)) for (const vec2& uv : q.uv) if (uv.x < -1e-3f || uv.x > 1.001f || uv.y < -1e-3f || uv.y > 1.001f) { offCell++; break; }
        if (q.part != P_PLUME) for (const vec3& p : q.p) box.add(p);
      }
      check(why.empty() && own > 20 && own <= 8000, tag + ": builds on the bench, " + std::to_string(own) + " triangles of its own" + (why.empty() ? "" : " (" + why + ")"));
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
    check(g("cargo") >= 9 && g("fuel") >= 20 && g("speed") >= 1.f && g("agility") > 0 && g("scan") > 0, "its stats add up from its modules (cargo " + f2(g("cargo")) + ", fuel " + f2(g("fuel")) + ", speed " + f2(g("speed")) + ", agility " + f2(g("agility")) + ")");
  }

  // ---- modules compose: a ship's cells from its modules' templates (gen/ship_shell.h) seal its rooms, a lift lays its
  // hatch, and its outside from the same assembly covers its frame ring (the scout, and a longer ship with a hab inserted)
  for (const std::string& design : shipAssemblyKeys()) {   // (every assembly: the scout, test_long, the showcases)
    ShipAssembly A;
    if (!shipAssembly(design, 0, A)) { check(false, std::string(design) + ": an assembly"); continue; }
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
        if (glm::any(glm::lessThan(p, lo)) || glm::any(glm::greaterThan(p, hi))) { leak = true; break; }
        if (solid(p.x, p.y, p.z) || !seen.insert({p.x, p.y, p.z}).second) continue;
        for (const ivec3& d : {ivec3(1, 0, 0), ivec3(-1, 0, 0), ivec3(0, 1, 0), ivec3(0, -1, 0), ivec3(0, 0, 1), ivec3(0, 0, -1)}) st.push_back(p + d);
      }
      room = seen.size();
    }
    check(!leak && room > 150, std::string(design) + ": its modules' cells seal its rooms (" + std::to_string(room) + " cells of air inside)");
    int hatches = 0;
    for (const PlacedModule& m : A.mounts) if (m.def->kind == "lift") {
      const auto at = m.params.value("at", json::array());
      const int hz = A.spine[(size_t)m.on].z + 6;
      hatches += solid(0, SHIP_DECK_Y - 1, hz) && cells[{0, SHIP_DECK_Y - 1, hz}]->key == "sk_floor_hatch" && at.size() >= 2 && std::fabs(at[1].get<float>() - 6.5f) < 0.6f;
    }
    if (std::string(design) == "test_long") check(hatches == 1, std::string(design) + ": its lift lays a floor hatch in the deck over the platform");
    // its outside covers the frame ring's outward faces (the openings looking out clear)
    auto M = buildHull(A);
    std::vector<std::array<vec3, 4>> T;   // (triangles and their normal)
    for (const Quad& q : M->quads) {
      if (q.part == P_PLUME) continue;
      const vec3 n = q.normal();
      T.push_back({q.p[0], q.p[1], q.p[2], n});
      if (!q.tri()) T.push_back({q.p[0], q.p[2], q.p[3], n});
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
    for (auto& [k, c] : cells) {
      if (c->air || c->key == "sk_canopy" || c->key == "sk_canopy_bay") continue;
      auto [x, y, z] = k;
      for (const ivec3& d : {ivec3(1, 0, 0), ivec3(-1, 0, 0), ivec3(0, 1, 0), ivec3(0, -1, 0), ivec3(0, 0, 1), ivec3(0, 0, -1)}) {
        const ivec3 q = ivec3(x, y, z) + d;
        if (cells.count({q.x, q.y, q.z})) continue;   // (a face on another cell or on the rooms' air: inside)
        bool inRoom = false;   // (a face on a room: the fill reached it)
        if (!inRoom) {
          const bool outsideBox = glm::any(glm::lessThan(q, lo)) || glm::any(glm::greaterThan(q, hi));
          // (an unset cell inside the box is the rooms' air when the fill from inside reaches it: approximate by its row
          // being within the walls and under the roof)
          if (!outsideBox && std::abs(q.x) < 4 && q.y >= SHIP_DECK_Y && q.y < SHIP_DECK_Y + 4) inRoom = true;
        }
        if (inRoom) continue;
        const vec3 dn(d), fc = vec3(x, y, z) + vec3(0.5f) + dn * 0.5f;
        const bool opening = c->doorway || c->key == "sk_frame_glass" || c->key == "sk_floor_hatch";
        int w = 0;
        if (opening) {
          if (c->doorway && d.x == 0) continue;
          if (c->key == "sk_frame_glass" && d.x == 0 && d.y != 1) continue;
          if (c->key == "sk_floor_hatch") continue;   // (under the belly: the lift's well)
          open++; if (!hits(fc, dn, w)) clear++;
          continue;
        }
        faces++;
        bool ok = true;
        const vec3 U = std::fabs(dn.x) > 0.5f ? vec3(0, 1, 0) : vec3(1, 0, 0), V = glm::cross(dn, U);
        for (float a : {-0.4f, 0.f, 0.4f}) for (float b : {-0.4f, 0.f, 0.4f}) if (!hits(fc + U * a + V * b, dn, w) || w < 1) { ok = false; break; }
        covered += ok;
      }
    }
    check(faces > 200 && covered == faces, std::string(design) + ": its outside covers its frame ring (" + std::to_string(covered) + " of " + std::to_string(faces) + " faces)");
    check(open > 10 && clear == open, std::string(design) + ": its openings look out clear (" + std::to_string(clear) + " of " + std::to_string(open) + ")");
  }

  printf("\n%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
