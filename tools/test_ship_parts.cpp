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
#include "assets/ship_hull.h"
#include "assets/tileset.h"
#include "gen/ship_realm.h"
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
        if (mv.name == "legs") {   // stowed: drawn up off the ground
          float low = 1e9f; for (const Quad& q : full->quads) if (q.part == P_MOVER + i) for (const vec3& p : q.p) low = std::min(low, vec3(F * vec4(p, 1)).y);
          check(low > mb.lo.y + 0.3f, tag + ": in flight the gear draws up (" + f2(low - mb.lo.y) + " off the ground)");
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

  printf("\n%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
