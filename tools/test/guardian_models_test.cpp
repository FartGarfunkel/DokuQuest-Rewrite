// tools/test/guardian_models_test.cpp — the fragment guardians' sculpted bodies (assets/creature_lowpoly_guardians*.cpp, their
// rigs and materials from tools/port/guardian_bodies.py, their poses sim/guardian_pose.cpp): every guardian of the trail
// (data/mobs.json "trailGuardian" 1..10)
//   sculpted   a low-poly body of its own in both looks (never its old voxel boxes), every part shaped from the game's own
//              pictures (the DokuQuest Base pack's, turned to its world); no part a plain box, and the share of its surface
//              lying in planes square to its part's axes (a box's faces) kept low: tapered, bevelled, faceted
//   budget     within its triangle budget, and enough of them to be sculpted at all
//   painted    every textured plane from its materials (no grey for want of a picture); something on it glows (an eye, a
//              seam, a heart), and the glowing pixels its materials list are pictures the game has
//   joints     it moves by its joints: legs or segments, wings or tendrils turn as it walks or idles; its rig's parts are
//              joined to what they hang from (each part's box touches its parent's)
//   weak point what the fight does shows on the body: standing open to blows (gExposed) moves parts (a mouth gapes, plates
//              swing open, petals part, a shell splits) and lays bare something that glows
//   scale      the size the fight was built for: the nine 5 to 10 blocks tall (the Maw a worm as long; reared, as tall as
//              its hit box and more), the Rift-Crowned a man's height
// No GL. Run: ./build/test_guardian_models [--table] (exit code = failures)
#include "assets/creature_lowpoly.h"
#include "assets/tileset.h"
#include "render/creature_models.h"
#include "sim/creature_rig.h"
#include "sim/creature.h"
#include "core/registry.h"
#include "core/init.h"
#include <cstdio>
#include <cmath>
#include <set>
#include <map>
#include <algorithm>

using namespace dq;
static int fails = 0, passes = 0;
#define CHECK(c, ...) do { if (c) { printf("  ok   " __VA_ARGS__); passes++; } else { printf("  FAIL " __VA_ARGS__); fails++; } printf("\n"); } while (0)

namespace {
constexpr float BOX_SHARE = 0.30f;   // at most this share of a guardian's surface in planes square to its parts' axes
constexpr size_t MIN_TRIS = 2500;    // a sculpted guardian has at least this many triangles

struct Posed { std::vector<mat4> mats; };
Posed posed(const std::string& type, const RigModel& M, float age, float walk, float amt, const json& data) {
  Creature m(type);
  m.pos = vec3(0); m.yaw = 0; m.age = age; m.onGround = true; m.walk = walk; m.walkAmt = amt; m.speedNow = amt * 2.f;
  if (data.is_object()) m.data = data;
  rigPose(m, M, creatureBase(m, true));
  return {m.mats};
}
float matDiff(const mat4& a, const mat4& b) { float d = 0; for (int c = 0; c < 4; c++) for (int r = 0; r < 4; r++) d = std::max(d, std::fabs(a[c][r] - b[c][r])); return d; }
// the parts that moved between two poses (more than a hair)
std::vector<int> moved(const Posed& a, const Posed& b) {
  std::vector<int> out;
  for (size_t i = 0; i < a.mats.size() && i < b.mats.size(); i++) if (matDiff(a.mats[i], b.mats[i]) > 0.02f) out.push_back((int)i);
  return out;
}
bool isGlowQuad(const LowPolyMesh& m, size_t q) {
  const VoxelVertex& v = m.md.verts[q * 4];
  if ((v.nao & 7) != VOXEL_FACE_TEX) return (v.rgba >> 24) == VOXEL_GLOW;
  if (!m.md.tex) return false;
  vec2 uv(0); for (int k = 0; k < 4; k++) uv += voxelUV(m.md.verts[q * 4 + k].rgba) * 0.25f;
  return m.md.tex->at((int)std::floor(uv.x), (int)std::floor(uv.y))[3] == LOWPOLY_GLOW_TEXEL;
}
}  // namespace

int main(int argc, char** argv) {
  bool table = false;
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--table") table = true;
  CoreOptions co; co.server = true; co.userDirOverride = (fs::temp_directory_path() / "dq-test-guardian-models").string();
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  setCharLook(1);
  TileSet ts;
  if (!loadBuiltinTiles(ts)) { printf("FAIL the built-in tiles load\n"); return 1; }
  applyResourcePack(ts, "");

  std::map<int, std::string> trail;
  for (auto& [k, m] : reg().mobs.items()) if (m.is_object() && m.contains("trailGuardian")) trail[m.value("trailGuardian", 0)] = k;
  CHECK(trail.size() == 10, "ten guardians on the trail (%zu)", trail.size());

  // the glowing pixels the guardians' materials list are pictures the game has
  {
    auto gj = readJson(dataDir() / "creature_glow.json");
    std::string bad; size_t n = 0;
    if (gj && gj->contains("tiles")) for (auto& [name, v] : (*gj)["tiles"].items()) { n++; if (!ts.index.count(name)) bad += " " + name; }
    CHECK(n > 0 && bad.empty(), "the guardians' glowing pixels name pictures the game has (%zu)%s", n, bad.c_str());
  }

  for (auto& [step, type] : trail) {
    const CreatureType* T = creatureType(type);
    const RigModel* M = T ? creatureDrawRig(T->model, 1) : nullptr;
    printf("[%d %s]\n", step, type.c_str());
    if (!T || !M) { CHECK(false, "%s has a model", type.c_str()); continue; }
    // sculpted, in both looks
    CHECK(lowPolyCreatureFor(*M, 1) && lowPolyCreatureFor(*M, 0) && lowPolySpeciesOf(*M) == M->key, "%s: a sculpted body of its own, in both looks", type.c_str());
    std::vector<CreaturePics> pics; std::vector<u8> hidden;
    if (!creaturePartPicsFrom(ts, T->model, pics, hidden)) { CHECK(false, "%s: its pictures", type.c_str()); continue; }
    LowPolyCreature C;
    if (!buildLowPolyCreature(*M, pics, hidden, C)) { CHECK(false, "%s builds", type.c_str()); continue; }
    std::string unshaped, boxes, grey;
    double area = 0, square = 0;
    size_t glowQ = 0;
    std::set<int> glowParts;
    for (size_t i = 0; i < M->parts.size(); i++) {
      const RigPart& p = M->parts[i];
      if (i < hidden.size() && hidden[i]) continue;
      if (!C.shaped[i] || C.part[i].md.verts.empty()) { unshaped += " " + p.name; continue; }
      const LowPolyMesh& m = C.part[i];
      std::set<std::array<int, 4>> planes;
      for (size_t q = 0; q < m.md.quads(); q++) {
        const vec3 a = m.at(m.md.verts[q * 4]), b = m.at(m.md.verts[q * 4 + 1]), c = m.at(m.md.verts[q * 4 + 2]), d = m.at(m.md.verts[q * 4 + 3]);
        vec3 n = glm::cross(b - a, c - a) + glm::cross(c - a, d - a);
        const float ar = glm::length(n) * 0.5f;
        if (ar < 1e-6f) continue;
        n /= ar * 2;
        area += ar;
        const float ax = std::max({std::fabs(n.x), std::fabs(n.y), std::fabs(n.z)});
        if (ax > 0.9976f) square += ar;   // (within four degrees of an axis)
        planes.insert({(int)std::lround(n.x * 20), (int)std::lround(n.y * 20), (int)std::lround(n.z * 20), (int)std::lround(glm::dot(n, a) * 8)});
        if (isGlowQuad(m, q)) { glowQ++; glowParts.insert((int)i); }
        if ((m.md.verts[q * 4].nao & 7) == VOXEL_FACE_TEX && m.md.tex) {
          vec2 uv(0); for (int k = 0; k < 4; k++) uv += voxelUV(m.md.verts[q * 4 + k].rgba) * 0.25f;
          const u8* t = m.md.tex->at((int)std::floor(uv.x), (int)std::floor(uv.y));
          if (t[0] == 200 && t[1] == 200 && t[2] == 200 && grey.find(" " + p.name) == std::string::npos) grey += " " + p.name;
        }
      }
      int corners = 0;
      const vec3 lo = p.min * 16.f, hi = p.max * 16.f;
      for (int c = 0; c < 8; c++) {
        const vec3 k((c & 1) ? hi.x : lo.x, (c & 2) ? hi.y : lo.y, (c & 4) ? hi.z : lo.z);
        for (auto& v : m.md.verts) if (glm::length(m.at(v) - k) < 0.05f) { corners++; break; }
      }
      if (planes.size() <= 6 || corners > 2) boxes += " " + p.name + "(" + std::to_string(planes.size()) + " planes, " + std::to_string(corners) + " of its box's corners)";
    }
    const float share = area > 0 ? (float)(square / area) : 1.f;
    const size_t tris = C.triangles(), budget = lowPolyCreatureBudget(*M);
    CHECK(unshaped.empty(), "%s: every part shaped%s", type.c_str(), unshaped.c_str());
    CHECK(boxes.empty() && share < BOX_SHARE, "%s: no plain boxes, %.0f%% of its surface square to its axes (under %.0f%%)%s", type.c_str(), share * 100, BOX_SHARE * 100, boxes.c_str());
    CHECK(tris <= budget && tris >= MIN_TRIS, "%s: %zu triangles (%zu to its budget of %zu)", type.c_str(), tris, MIN_TRIS, budget);
    CHECK(grey.empty() && glowQ > 0, "%s: painted from its materials, %zu glowing planes on %zu parts%s", type.c_str(), glowQ, glowParts.size(), grey.empty() ? "" : (" (grey:" + grey + ")").c_str());

    // joints: parts touching their parents; limbs moving as it walks (or idles, for what does not walk)
    std::string loose;
    for (size_t i = 0; i < M->parts.size(); i++) {
      const RigPart& p = M->parts[i];
      if (p.parent < 0 || p.role == "rod") continue;   // (a shard circling its heart is loose by design)
      const RigPart& q = M->parts[p.parent];
      const vec3 lo = p.pivot + p.min, hi = p.pivot + p.max;   // (in the parent's frame, its rest turn aside: near enough for a touch)
      const float g = std::max({q.min.x - hi.x, lo.x - q.max.x, q.min.y - hi.y, lo.y - q.max.y, q.min.z - hi.z, lo.z - q.max.z});
      if (g > 1.f / 16) loose += " " + p.name;
    }
    const Posed rest = posed(type, *M, 1.f, 0, 0, json()), walk = posed(type, *M, 1.f, 1.6f, 1.f, json()), later = posed(type, *M, 2.7f, 0, 0, json());
    const auto mw = moved(rest, walk), mi = moved(rest, later);
    std::set<int> movers(mw.begin(), mw.end()); movers.insert(mi.begin(), mi.end());
    CHECK(loose.empty() && movers.size() >= 4, "%s: joined at its joints, %zu parts moving as it walks or idles%s", type.c_str(), movers.size(), loose.empty() ? "" : (" (loose:" + loose + ")").c_str());

    // its weak point shows: standing open moves parts, and something glows among or under what moved
    const Posed open = posed(type, *M, 1.f, 0, 0, json{{"gExposed", 2.0}});
    const auto mo = moved(rest, open);
    std::string names; for (int i : mo) if (names.size() < 80) names += " " + M->parts[i].name;
    bool bared = false;
    for (int i : mo) for (int k = 0; k < (int)M->parts.size() && !bared; k++) {
      if (!glowParts.count(k)) continue;
      for (int q = k; q >= 0; q = M->parts[q].parent) if (q == i || M->parts[q].parent == M->parts[i].parent) { bared = true; break; }
    }
    CHECK(!mo.empty() && bared, "%s: standing open shows on it (%zu parts move:%s), something glowing laid bare", type.c_str(), mo.size(), names.c_str());

    // scale: its posed extent
    vec3 lo(1e9f), hi(-1e9f);
    for (size_t i = 0; i < M->parts.size() && i < rest.mats.size(); i++) {
      if (rest.mats[i][3][3] == 0) continue;
      const RigPart& p = M->parts[i];
      for (int k = 0; k < 8; k++) { const vec3 q = vec3(rest.mats[i] * vec4((k & 1) ? p.max.x : p.min.x, (k & 2) ? p.max.y : p.min.y, (k & 4) ? p.max.z : p.min.z, 1)); lo = glm::min(lo, q); hi = glm::max(hi, q); }
    }
    const vec3 ext = hi - lo;
    const float tall = ext.y, longest = std::max({ext.x, ext.y, ext.z});
    const bool him = step == 10;
    const bool sized = him ? (tall > 1.5f && tall < 3.f) : (longest >= 5.f && longest <= 24.f && tall >= std::min(5.f, T->h) * 0.9f && tall <= std::max(10.f, T->h * 1.3f));
    CHECK(sized, "%s: %.1f blocks tall, %.1f at its longest (its hit box %.1f tall)", type.c_str(), tall, longest, T->h);
    if (table) printf("    %-18s parts %2zu tris %5zu square %4.1f%% glow %zu  ext %.1f %.1f %.1f\n", type.c_str(), M->parts.size(), tris, share * 100, glowQ, ext.x, ext.y, ext.z);
  }
  printf("%d passed, %d failed\n", passes, fails);
  return fails;
}
