// tools/test_ship_hull.cpp — the scout's outside, assembled from the ship-parts kit (assets/ship_hull.h, ship_parts.h) round
// its block interior (gen/ship_designs.cpp):
//   - its triangles within budget (low-poly and chunky), its far silhouette a fraction of them;
//   - nothing of the interior pokes through: from every outward face of every block of the frame ring, a look straight
//     out leaves through the hull (the first plane met is the hull's, from inside), but for the openings;
//   - the openings line up: the big doorway looks out clear through its octagonal frame and the frame closes round it, the
//     window strips look out clear, the canopy bay's glass is seen from outside and the canopy's chin and brow sit on its
//     sill and top rings; the ramp is hinged at the doorway's sill, as wide as it, short and low, its foot on the ground
//     the legs stand on;
//   - none of the hull comes into the rooms (no point of it in the rooms' air but in front of the bay's glass);
//   - the owner's landed ship: long and low; the cockpit a glass tube lower than the body and about half its width; the stern the tallest, its cowl
//     overhanging the drums; the doorway's frame nearly the flank's whole height; three drums a side with their plumes;
//   - painted in the pack's hand to the target's values: every plane but the lights a picture, each a tile; the plates
//     laid a cell at a time; the plates a warm charcoal, the light squares light, the frames rust-brown.
// --shots <dir>: black silhouettes on white from the side, the front three-quarter and the top. No GL.
#include "core/init.h"
#include "core/registry.h"
#include "assets/ship_hull.h"
#include "assets/tileset.h"
#include "gen/canopy_bay.h"
#include "gen/ship_realm.h"
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <tuple>

using namespace dq;
static int passes = 0, fails = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }

struct Tri { vec3 a, b, c, n; bool glass = false; };
// the first plane a ray meets (Moller-Trumbore, both sides): its distance and which (-1: none)
static int firstHit(const std::vector<Tri>& T, vec3 o, vec3 d, float maxT, float& tOut) {
  int best = -1; float bt = maxT;
  for (size_t i = 0; i < T.size(); i++) {
    const vec3 e1 = T[i].b - T[i].a, e2 = T[i].c - T[i].a, p = glm::cross(d, e2);
    const float det = glm::dot(e1, p);
    if (std::fabs(det) < 1e-9f) continue;
    const vec3 s = o - T[i].a;
    const float u = glm::dot(s, p) / det; if (u < 0 || u > 1) continue;
    const vec3 q = glm::cross(s, e1);
    const float v = glm::dot(d, q) / det; if (v < 0 || u + v > 1) continue;
    const float t = glm::dot(e2, q) / det;
    if (t > 1e-4f && t < bt) { bt = t; best = (int)i; }
  }
  tOut = bt;
  return best;
}
// along a ray: the planes it crosses on their way out (facing along it) less those it crosses on their way in (the glass
// not counted); coplanar repeats (a plane's two triangles at their shared edge) counted once
static bool g_dbg = false;
static int crossings(const std::vector<Tri>& T, vec3 o, vec3 d, float maxT) {
  std::vector<std::pair<float, int>> hits;
  for (size_t i = 0; i < T.size(); i++) {
    if (T[i].glass) continue;
    const vec3 e1 = T[i].b - T[i].a, e2 = T[i].c - T[i].a, p = glm::cross(d, e2);
    const float det = glm::dot(e1, p);
    if (std::fabs(det) < 1e-9f) continue;
    const vec3 s = o - T[i].a;
    const float u = glm::dot(s, p) / det; if (u < 0 || u > 1) continue;
    const vec3 q = glm::cross(s, e1);
    const float v = glm::dot(d, q) / det; if (v < 0 || u + v > 1) continue;
    const float t = glm::dot(e2, q) / det;
    if (t > 1e-4f && t < maxT) { hits.push_back({t, glm::dot(T[i].n, d) > 0 ? 1 : -1}); if (g_dbg) printf("        t %.3f %+d at (%.2f %.2f %.2f)\n", t, hits.back().second, (T[i].a.x + T[i].b.x + T[i].c.x) / 3, (T[i].a.y + T[i].b.y + T[i].c.y) / 3, (T[i].a.z + T[i].b.z + T[i].c.z) / 3); }
  }
  std::sort(hits.begin(), hits.end());
  int w = 0; float lastT = -1; int lastS = 0;
  for (auto [t, s] : hits) { if (std::fabs(t - lastT) < 1e-4f && s == lastS) continue; w += s; lastT = t; lastS = s; }
  return w;
}
static std::string f2(float v) { char b[32]; snprintf(b, sizeof b, "%.2f", v); return b; }

int main(int argc, char** argv) {
  CoreOptions co; co.server = true; co.userDirOverride = "build/scratch/dq-test-hull";
  std::string shots;
  for (int i = 1; i < argc; i++) {
    if (std::string(argv[i]) == "--userdir" && i + 1 < argc) co.userDirOverride = argv[++i];
    else if (std::string(argv[i]) == "--shots" && i + 1 < argc) shots = argv[++i];
  }
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  const Registry& R = reg();
  const hull::Model* M = hull::shipHull("scout");
  check(M && !M->quads.empty(), "the scout has its outside, assembled from the ship-parts kit");
  if (!M) return 1;
  check(!hull::shipHull("hauler"), "the other designs have none yet (their outsides follow from the same kit)");
  const size_t tris = M->triangles(), farTris = M->farTriangles();
  check(tris >= 4000 && tris <= 16000, "its triangles low-poly and chunky: " + std::to_string(tris) + " (4,000-16,000: a few thousand a part family)");
  check(farTris > 100 && farTris <= 1500 && farTris * 5 < tris, "its far silhouette cheap: " + std::to_string(farTris) + " triangles (at most 1,500, under a fifth)");

  // ---- the hull's triangles (design space), and the bay's glass as built (gen/canopy_bay.h, in the same space)
  const float D = (float)SHIP_DECK_Y;
  std::vector<Tri> T;
  for (const hull::Quad& q : M->quads) {
    if (q.part == hull::P_PLUME) continue;   // (light, not a surface)
    const vec3 n = q.normal();
    T.push_back({q.p[0], q.p[1], q.p[2], n});
    if (!q.tri()) T.push_back({q.p[0], q.p[2], q.p[3], n});
  }
  const size_t hullTris = T.size();
  const auto& RG = bay::rings();
  auto bayP = [&](const bay::Ring& r, int i) { return vec3(r.p[i].x + 0.5f, r.y + D, -9.5f + r.p[i].y); };
  std::vector<std::array<vec3, 4>> glass;
  for (int b = 0; b < 2; b++) for (int i = 0; i + 1 < bay::N; i++) glass.push_back({bayP(RG[b], i), bayP(RG[b], i + 1), bayP(RG[b + 1], i + 1), bayP(RG[b + 1], i)});
  for (auto& g : glass) {
    vec3 n = glm::normalize(glm::cross(g[1] - g[0], g[3] - g[0])); if (n.z > 0) n = -n;   // (outward: away from the cabin)
    T.push_back({g[0], g[1], g[2], n, true}); T.push_back({g[0], g[2], g[3], n, true});
  }

  // ---- every outward face of the frame ring: covered by the hull (a look out leaves through it), or an opening
  const ShipBuilt& sb = shipBuilt("scout");
  const ShipLayout& L = shipLayout("scout");
  const BlockId AIRB = AIR, canopy = R.blockId("sk_canopy"), bayB = R.blockId("sk_canopy_bay"), win = R.blockId("sk_frame_glass");
  auto cellAt = [&](int x, int y, int z) -> int { auto it = sb.cells.find({x, y, z}); return it == sb.cells.end() ? -1 : (int)it->second.id; };
  std::set<std::tuple<int, int, int>> doorCells;
  for (const ivec3& d : L.doorways) doorCells.insert({d.x, d.y, d.z});
  check(doorCells.size() == 10 && M->doorways.size() == doorCells.size(), "the scout's way aboard is its big doorway: " + std::to_string(doorCells.size()) + " cells (the hull knows " + std::to_string(M->doorways.size()) + ")");
  ivec3 blo(1 << 20), bhi(-(1 << 20));
  for (auto& [k, c] : sb.cells) { auto [x, y, z] = k; blo = glm::min(blo, ivec3(x, y, z)); bhi = glm::max(bhi, ivec3(x, y, z)); }
  blo -= ivec3(2); bhi += ivec3(2);
  std::set<std::tuple<int, int, int>> outside;
  {
    std::vector<ivec3> st = {blo};
    outside.insert({blo.x, blo.y, blo.z});
    while (!st.empty()) {
      const ivec3 p = st.back(); st.pop_back();
      for (const ivec3& d : {ivec3(1, 0, 0), ivec3(-1, 0, 0), ivec3(0, 1, 0), ivec3(0, -1, 0), ivec3(0, 0, 1), ivec3(0, 0, -1)}) {
        const ivec3 q = p + d;
        if (glm::any(glm::lessThan(q, blo)) || glm::any(glm::greaterThan(q, bhi))) continue;
        if (cellAt(q.x, q.y, q.z) > 0) continue;
        if (outside.insert({q.x, q.y, q.z}).second) st.push_back(q);
      }
    }
  }
  auto isOutside = [&](int x, int y, int z) { return outside.count({x, y, z}) > 0 || x < blo.x || y < blo.y || z < blo.z || x > bhi.x || y > bhi.y || z > bhi.z; };
  auto roomAir = [&](int x, int y, int z) { return cellAt(x, y, z) <= 0 && !isOutside(x, y, z); };
  const ivec3 DIR[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
  int faces = 0, covered = 0, winFaces = 0, winClear = 0, doorRays = 0, doorClear = 0;
  std::vector<std::string> bad, badDoor;
  for (auto& [k, c] : sb.cells) {
    auto [x, y, z] = k;
    if (c.id == AIRB || c.id == canopy || c.id == bayB) continue;
    for (const ivec3& d : DIR) {
      if (!isOutside(x + d.x, y + d.y, z + d.z)) continue;   // (a face on a room or another cell of the ship: inside)
      const vec3 dn(d);
      const vec3 fc = vec3(x, y, z) + vec3(0.5f) + dn * 0.5f;
      vec3 U = std::fabs(dn.x) > 0.5f ? vec3(0, 1, 0) : vec3(1, 0, 0), V = glm::cross(dn, U);
      if (doorCells.count({x, y, z})) {   // the doorway: clear out through the frame
        if (d.x != -1) continue;
        for (float a : {-0.3f, 0.f, 0.3f}) for (float b : {-0.3f, 0.f, 0.3f}) {
          float t; doorRays++;
          if (firstHit(T, fc + U * b + V * a, dn, 40.f, t) < 0) doorClear++;
          else if (badDoor.size() < 6) badDoor.push_back("(" + std::to_string(x) + "," + std::to_string(y) + "," + std::to_string(z) + ")");
        }
        continue;
      }
      if (c.id == win) {   // a pane: looks out clear (a side pane's front, at the cockpit's corner, may be framed)
        if (d.x == 0 && d.y != 1) continue;   // (the side panes look out sideways, the roof panes up)
        float t; winFaces++; { const int h = firstHit(T, fc, dn, 40.f, t); if (h < 0) winClear++; else if (getenv("DEBUG_GLASS")) printf("  glass (%d,%d,%d) dir (%d,%d,%d) hit at %.2f: tri %.2f %.2f %.2f\n", x, y, z, d.x, d.y, d.z, t, T[(size_t)h].a.x, T[(size_t)h].a.y, T[(size_t)h].a.z); }
        continue;
      }
      faces++;
      bool ok = true;
      for (float a : {-0.4f, 0.f, 0.4f}) for (float b : {-0.4f, 0.f, 0.4f}) {
        float t; const vec3 o = fc + U * a + V * b;
        const int h = firstHit(T, o, dn, 40.f, t);
        // inside the hull: the look out crosses more of its planes on their way out than on their way in (the parts are
        // closed shapes that may overlap: a drum runs through the stern housing), and the bay's glass isn't met first
        const int wind = h < 0 || T[(size_t)h].glass ? 0 : crossings(T, o, dn, 40.f);
        if (wind < 1) {
          ok = false;
          if (getenv("HULL_DEBUG") && bad.size() < 16) printf("     ray from (%.2f %.2f %.2f) along (%d %d %d): %s t %.3f n (%.2f %.2f %.2f) tri (%.2f %.2f %.2f)\n", o.x, o.y, o.z, d.x, d.y, d.z,
                                                h < 0 ? "escapes" : T[(size_t)h].glass ? "glass" : "front", t, h < 0 ? 0.f : T[(size_t)h].n.x, h < 0 ? 0.f : T[(size_t)h].n.y, h < 0 ? 0.f : T[(size_t)h].n.z,
                                                h < 0 ? 0.f : T[(size_t)h].a.x, h < 0 ? 0.f : T[(size_t)h].a.y, h < 0 ? 0.f : T[(size_t)h].a.z);
          if (getenv("HULL_DEBUG") && bad.size() < 4) { g_dbg = true; crossings(T, o, dn, 40.f); g_dbg = false; }
          break;
        }
      }
      if (ok) covered++;
      else if (bad.size() < 12) bad.push_back("(" + std::to_string(x) + "," + std::to_string(y) + "," + std::to_string(z) + ") facing " + std::to_string(d.x) + "," + std::to_string(d.y) + "," + std::to_string(d.z));
    }
  }
  std::string list; for (auto& s : bad) list += " " + s;
  check(faces > 200 && covered == faces, "every outward face of the frame ring is inside the hull: " + std::to_string(covered) + " of " + std::to_string(faces) + list);
  check(winFaces == 42 && winClear == winFaces, "the glass looks out clear through the hull (the cockpit's tube behind its nose: 24 side panes, 15 on top; the cabin's strip): " + std::to_string(winClear) + " of " + std::to_string(winFaces));
  std::string dl; for (auto& s : badDoor) dl += " " + s;
  check(doorRays == 90 && doorClear == doorRays, "the doorway looks out clear through its frame: " + std::to_string(doorClear) + " of " + std::to_string(doorRays) + dl);
  {   // and its frame is close: just past the aperture's edges (at its middle height and width) the hull covers the flank
    int n = 0, ok = 0;
    for (vec2 p : {vec2(-2.2f, 1.5f), vec2(2.2f, 1.5f), vec2(0.f, -0.2f), vec2(0.f, 3.2f)}) {
      float t; n++; const int h = firstHit(T, vec3(-4.0f, D + p.y, p.x), vec3(-1, 0, 0), 3.f, t);
      if (h >= 0 && !T[(size_t)h].glass && t < 1.5f) ok++;
    }
    check(ok == n, "the doorway's frame fits it: just past its edges the frame closes round it (" + std::to_string(ok) + " of " + std::to_string(n) + ")");
  }

  // ---- the ramp: at the doorway's sill, across it, short, wide and low, its foot on the ground the legs stand on
  const int rampI = M->mover("ramp"), legsI = M->mover("legs");
  check(rampI >= 0 && legsI >= 0, "the ramp and the gear are moving parts (landed and flight states)");
  const int RAMP = hull::P_MOVER + rampI, LEGS = hull::P_MOVER + legsI;
  float lowest = 1e9f, rampLow = 1e9f, zr0 = 1e9f, zr1 = -1e9f, keel = 1e9f;
  for (const hull::Quad& q : M->quads) for (const vec3& p : q.p) {
    if (q.part == RAMP) { rampLow = std::min(rampLow, p.y); zr0 = std::min(zr0, p.z); zr1 = std::max(zr1, p.z); }
    else if (q.part == LEGS) lowest = std::min(lowest, p.y);
  }
  for (const hull::Quad& q : M->quads) if (q.part == hull::P_BODY && q.normal().y < -0.95f) {   // the belly: the lowest downward face under the deck, legs aside
    const vec3 c = (q.p[0] + q.p[1] + q.p[2] + q.p[3]) * 0.25f;
    if (std::fabs(c.x - 0.5f) < 1.f && c.z > -2 && c.z < 2) keel = std::min(keel, c.y);
  }
  {
    float dz0 = 1e9f, dz1 = -1e9f;
    for (const ivec3& d : L.doorways) { dz0 = std::min(dz0, (float)d.z); dz1 = std::max(dz1, (float)d.z + 1); }
    check(M->hinge.y <= D + 0.01f && M->hinge.y > D - 0.45f && std::fabs(M->hinge.z - (dz0 + dz1) * 0.5f) < 0.05f && M->hinge.x < -4.f && M->hinge.x > -5.4f,
          "the ramp is hinged at the doorway's sill, across its middle (" + f2(M->hinge.x) + ", " + f2(M->hinge.y - D) + ", " + f2(M->hinge.z) + ")");
    const float w = zr1 - zr0, deg = M->rampAngle * 180.f / PI;
    check(w >= dz1 - dz0 && w <= dz1 - dz0 + 1.f, "the ramp as wide as the doorway, its rails either side: " + f2(w) + " (the doorway " + f2(dz1 - dz0) + ")");
    check(M->rampLen <= 5.f && deg >= 15.f && deg <= 26.f, "the ramp short and low: " + f2(M->rampLen) + " long at " + f2(deg) + " degrees");
  }
  check(std::fabs(rampLow - lowest) < 0.3f, "the ramp let down reaches the ground the legs stand on (" + f2(rampLow - D) + " / " + f2(lowest - D) + ")");
  check(keel - lowest > 0.35f && keel - lowest < 0.9f, "it sits low: the belly " + f2(keel - lowest) + " off the ground (the deck " + f2(D - lowest) + " up)");
  check(std::fabs(M->rampFoot.y - lowest) < 0.4f && M->rampFoot.x < M->hinge.x - 3.f, "the ramp knows its foot (where it looks for ground to rest on)");

  // ---- the owner's landed ship: its silhouette
  {
    vec3 lo(1e9f), hi(-1e9f);
    float cockTop = -1e9f, bodyTop = -1e9f, cockW = 0, bodyW = 0, stTop = -1e9f, stTopZ = 0;
    int plumes = 0, rings = 0;
    for (const hull::Quad& q : M->quads) {
      if (q.part == hull::P_PLUME) { plumes++; continue; }
      if (q.part != hull::P_BODY) continue;
      for (const vec3& p : q.p) {
        lo = glm::min(lo, p); hi = glm::max(hi, p);
        const float x = std::fabs(p.x - 0.5f);
        if (p.z > -9.f && p.z < -4.3f) { cockTop = std::max(cockTop, p.y); if (p.y < D + 3.5f && p.y > D) cockW = std::max(cockW, x); }
        if (p.z > -2.9f && p.z < 4.5f) { if (p.z < -2.f || (p.z > 2.f && p.z < 3.f)) bodyTop = std::max(bodyTop, p.y); if (p.y < D + 3.5f && p.y > D + 0.5f && std::fabs(p.z) > 3.2f && p.z < 4.5f) bodyW = std::max(bodyW, x); }
        if (p.y > stTop) { stTop = p.y; stTopZ = p.z; }
      }
      if (q.mat == hull::M_GLOW_AZURE) rings++;
    }
    const float len = hi.z - lo.z, height = bodyTop - lo.y;
    check(len / height > 2.8f && len / height < 5.f, "long and low: " + f2(len) + " long, the body " + f2(height) + " high on its legs (" + f2(len / height) + " to 1)");
    check(cockTop < bodyTop - 0.6f && cockW < bodyW * 0.7f, "the cockpit a glass tube well under the body's roof and about half its width (top " + f2(cockTop - D) + " / " + f2(bodyTop - D) + ", half width " + f2(cockW) + " / " + f2(bodyW) + ")");
    check(stTopZ > 9.f && stTop > bodyTop + 1.5f, "the stern the tallest: the cowl's top " + f2(stTop - D) + " at z " + f2(stTopZ) + " over the body's " + f2(bodyTop - D));
    // the cowl overhangs the drums: a look up from behind the stern wall, over the top drum, meets it
    {
      float t; const int h = firstHit(std::vector<Tri>(T.begin(), T.begin() + (long)hullTris), vec3(-4.25f, D + 3.8f, 12.0f), vec3(0, 1, 0), 4.f, t);
      check(h >= 0 && t < 0.6f, "the cowl overhangs the drums behind the stern wall (" + (h >= 0 ? f2(t) : std::string("nothing")) + " over them)");
    }
    check(plumes >= 6 * 8 && rings >= 6 * 12, "three drums a side with glow rings and their plumes (" + std::to_string(rings) + " ring planes, " + std::to_string(plumes) + " plume planes)");
    // the doorway's frame nearly the flank's whole height
    float fy0 = 1e9f, fy1 = -1e9f;
    for (const hull::Quad& q : M->quads) if (q.part == hull::P_BODY) for (const vec3& p : q.p) if (p.x < -4.7f && std::fabs(p.z) < 2.9f) { fy0 = std::min(fy0, p.y); fy1 = std::max(fy1, p.y); }
    check(fy0 < D - 0.8f && fy1 > D + 3.9f, "the doorway's frame spans nearly the whole side: from under the deck's frame (" + f2(fy0 - D) + ") up to the roof's edge (" + f2(fy1 - D) + ")");
  }

  // ---- the canopy: the bay's glass seen from outside, the canopy's chin and brow on its rings
  {
    int n = 0, clear = 0;
    for (size_t g = 0; g < glass.size(); g++) {
      const int i = (int)(g % (bay::N - 1));
      if (i == 0 || i == bay::N - 2) continue;   // (the side panes run in behind the pillars)
      const auto& G = glass[g];
      vec3 nn = glm::normalize(glm::cross(G[1] - G[0], G[3] - G[0])); if (nn.z > 0) nn = -nn;
      for (float u : {0.25f, 0.5f, 0.75f}) for (float v : {0.2f, 0.5f, 0.8f}) {
        const vec3 p = glm::mix(glm::mix(G[0], G[1], u), glm::mix(G[3], G[2], u), v) + nn * 0.02f;
        float t; n++;
        if (firstHit(std::vector<Tri>(T.begin(), T.begin() + (long)hullTris), p, nn, 40.f, t) < 0) clear++;
      }
    }
    check(n > 0 && clear == n, "the canopy bay's glass is seen from outside: its middle panes look out clear (" + std::to_string(clear) + " of " + std::to_string(n) + ")");
    auto near = [&](vec3 p, float tol) { for (const hull::Quad& q : M->quads) for (const vec3& v : q.p) if (glm::length(v - p) < tol) return true; return false; };
    int s = 0, t = 0;
    for (int i = 1; i + 1 < bay::N; i++) { s += near(bayP(RG[0], i) - vec3(0, 0, 0.04f), 0.06f); }
    for (int i = 0; i < bay::N; i++) { t += near(bayP(RG[2], i) - vec3(0, 0, 0.03f), 0.06f); }
    check(s == bay::N - 2, "the canopy's chin meets the glass along its sill ring (" + std::to_string(s) + " of " + std::to_string(bay::N - 2) + ")");
    check(t == bay::N, "the canopy's brow meets the glass along its top ring (" + std::to_string(t) + " of " + std::to_string(bay::N) + ")");
  }

  // ---- none of the hull in the rooms' air (but in front of the bay's glass, which is outside)
  {
    auto outsideGlass = [&](vec3 p) {   // the bay's frame: in front of its glass (or of its dash under the sill)
      const float bx = p.x - 0.5f, by = p.y - D, bz = p.z + 9.5f;
      if (bz > bay::ROOF_BACK || by < 0 || by > bay::TOP + 0.05f) return false;
      if (by < bay::SILL) return bz < bay::ringZ(RG[0], bx) + 0.02f;
      return bz < bay::glassZ(bx, by) + 0.02f;
    };
    int pts = 0, inside = 0; std::string where;
    for (const hull::Quad& q : M->quads) {
      if (q.part >= hull::P_MOVER) continue;   // (moving parts: stowed, the ramp slides in under the deck plating, the gear up under the belly)
      const vec3 c = (q.p[0] + q.p[1] + q.p[2] + q.p[3]) * 0.25f;
      std::vector<vec3> P = {c};
      for (int k = 0; k < 4; k++) { P.push_back(glm::mix(q.p[k], c, 0.03f)); P.push_back(glm::mix((q.p[k] + q.p[(k + 1) % 4]) * 0.5f, c, 0.03f)); }
      for (const vec3& p : P) {
        pts++;
        const ivec3 cell = ivec3(glm::floor(p));
        if (!roomAir(cell.x, cell.y, cell.z)) continue;
        if (outsideGlass(p)) continue;
        inside++;
        if (where.size() < 200) where += " (" + f2(p.x) + "," + f2(p.y) + "," + f2(p.z) + ")";
      }
    }
    check(inside == 0, "none of the hull comes into the rooms: " + std::to_string(inside) + " of " + std::to_string(pts) + " points in their air" + where);
  }

  // ---- the same for the scout as other worlds' seeds cut it (its modules' variants): still nothing of the rooms shows,
  // the glass and the doorway still look out clear
  for (i32 seed : {7919, 15838, 23757, 31676, 39595}) {
    const hull::Model* V = hull::shipHull("scout", seed);
    if (!V) { check(false, "the scout builds for seed " + std::to_string(seed)); continue; }
    std::vector<Tri> TV;
    for (const hull::Quad& q : V->quads) {
      if (q.part == hull::P_PLUME) continue;
      const vec3 n = q.normal();
      TV.push_back({q.p[0], q.p[1], q.p[2], n});
      if (!q.tri()) TV.push_back({q.p[0], q.p[2], q.p[3], n});
    }
    for (size_t i = hullTris; i < T.size(); i++) TV.push_back(T[i]);   // (the bay's glass)
    int vf = 0, vc = 0, vo = 0, vclear = 0;
    for (auto& [k, c] : sb.cells) {
      auto [x, y, z] = k;
      if (c.id == AIRB || c.id == canopy || c.id == bayB) continue;
      for (const ivec3& d : DIR) {
        if (!isOutside(x + d.x, y + d.y, z + d.z)) continue;
        const vec3 dn(d), fc = vec3(x, y, z) + vec3(0.5f) + dn * 0.5f;
        vec3 U = std::fabs(dn.x) > 0.5f ? vec3(0, 1, 0) : vec3(1, 0, 0), W = glm::cross(dn, U);
        if (doorCells.count({x, y, z}) || c.id == win) {   // an opening: its middle looks out clear
          if ((doorCells.count({x, y, z}) && d.x != -1) || (c.id == win && d.x == 0 && d.y != 1)) continue;
          float t; vo++; if (firstHit(TV, fc, dn, 40.f, t) < 0) vclear++;
          continue;
        }
        vf++;
        bool ok = true;
        for (float a : {-0.4f, 0.f, 0.4f}) for (float b : {-0.4f, 0.f, 0.4f}) {
          float t; const vec3 o = fc + U * a + W * b;
          const int h = firstHit(TV, o, dn, 40.f, t);
          if (h < 0 || TV[(size_t)h].glass || crossings(TV, o, dn, 40.f) < 1) { ok = false; break; }
        }
        vc += ok;
      }
    }
    check(vf == faces && vc == vf && vclear == vo, "seed " + std::to_string(seed) + "'s cut covers the frame ring too (" + std::to_string(vc) + " of " + std::to_string(vf) +
                                                    "), its openings clear (" + std::to_string(vclear) + " of " + std::to_string(vo) + ")");
  }

  // ---- painted in the pack's hand to the target's values
  {
    TileSet ts; loadBuiltinTiles(ts);
    int unpainted = 0, missing = 0, badCell = 0, cells = 0;
    for (const hull::Quad& q : M->quads) if (!hull::matGlows(q.mat) && !hull::matTile(q.mat)) unpainted++;
    for (int m = 0; m < hull::hullMaterialCount(); m++) if (const char* t = hull::matTile(m)) if (!ts.index.count(t)) { missing++; printf("     (no tile %s)\n", t); }
    for (const hull::Quad& q : M->quads) if (hull::matPlate(q.mat)) {
      cells++;
      for (const vec2& uv : q.uv) if (uv.x < -1e-3f || uv.x > 1.001f || uv.y < -1e-3f || uv.y > 1.001f) { badCell++; break; }
    }
    check(unpainted == 0, "every plane but the lights is painted from a picture");
    check(missing == 0, "every hull picture is a tile (tools/port/ship_hull_paint.py)");
    check(cells > 400 && badCell == 0, "the plates laid a picture a cell, their bevels on the cells' edges (" + std::to_string(cells) + " cells, " + std::to_string(badCell) + " off)");
    auto mean = [&](const char* t) {
      vec3 s(0); auto it = ts.index.find(t); if (it == ts.index.end()) return s;
      const u8* p = ts.tile(it->second); const int n = ts.size * ts.size;
      for (int i = 0; i < n; i++) s += vec3(p[i * 4], p[i * 4 + 1], p[i * 4 + 2]);
      return s / (255.f * n);
    };
    auto lum = [](vec3 c) { return 0.3f * c.r + 0.59f * c.g + 0.11f * c.b; };
    const vec3 pl = mean("sk_hull_plate"), li = mean("sk_hull_light"), fr = mean("sk_hull_frame"), br = mean("sk_hull_bronze");
    check(lum(pl) > 0.18f && lum(pl) < 0.34f && pl.r >= pl.b, "the plates a warm charcoal (" + f2(lum(pl)) + ": the target's #393435-#47463F)");
    check(lum(li) > 0.4f && lum(li) < 0.62f, "the light squares light (" + f2(lum(li)) + ")");
    check(br.r > br.g && br.g > br.b && fr.r > fr.b, "the frames rust-brown (" + f2(br.r) + " " + f2(br.g) + " " + f2(br.b) + ")");
    int glow = 0; for (const hull::Quad& q : M->quads) glow += hull::matGlows(q.mat) && q.part != hull::P_PLUME;
    check(glow > 100, "it has its lights: drum rings and throats, the doorway's warm lip, screens, nav and landing lights (" + std::to_string(glow) + " planes)");
  }

  // ---- the silhouettes (black on white): the side, the front three-quarter, the top
  if (!shots.empty()) {
    const int W = 768, H = 384;
    auto render = [&](const char* name, const mat3& rot) {
      std::vector<u8> px((size_t)W * H * 4, 255);
      vec3 lo(1e9f), hi(-1e9f);
      for (const Tri& t : T) if (!t.glass) for (const vec3& p : {t.a, t.b, t.c}) { const vec3 r = rot * p; lo = glm::min(lo, r); hi = glm::max(hi, r); }
      const float s = std::min((W - 40) / (hi.x - lo.x), (H - 40) / (hi.y - lo.y));
      auto scr = [&](vec3 p) { const vec3 r = rot * p; return vec2(20 + (r.x - lo.x) * s, H - 20 - (r.y - lo.y) * s); };
      for (const Tri& t : T) {
        const vec2 a = scr(t.a), b = scr(t.b), c = scr(t.c);
        const int x0 = std::max(0, (int)std::floor(std::min({a.x, b.x, c.x}))), x1 = std::min(W - 1, (int)std::ceil(std::max({a.x, b.x, c.x})));
        const int y0 = std::max(0, (int)std::floor(std::min({a.y, b.y, c.y}))), y1 = std::min(H - 1, (int)std::ceil(std::max({a.y, b.y, c.y})));
        const float d = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
        if (std::fabs(d) < 1e-6f) continue;
        for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
          const vec2 p(x + 0.5f, y + 0.5f);
          const float w0 = ((b.x - p.x) * (c.y - p.y) - (b.y - p.y) * (c.x - p.x)) / d, w1 = ((c.x - p.x) * (a.y - p.y) - (c.y - p.y) * (a.x - p.x)) / d, w2 = 1 - w0 - w1;
          if (w0 < 0 || w1 < 0 || w2 < 0) continue;
          u8* o = &px[((size_t)y * W + x) * 4];
          if (t.glass) { if (o[0] == 255) { o[0] = 150; o[1] = 175; o[2] = 190; } }
          else { o[0] = o[1] = o[2] = 0; }
        }
      }
      savePng(fs::path(shots) / name, W, H, px.data());
    };
    const mat3 side = mat3(glm::rotate(mat4(1), -PI / 2, vec3(0, 1, 0)));
    const mat3 quarter = mat3(glm::rotate(mat4(1), 0.33f, vec3(1, 0, 0)) * glm::rotate(mat4(1), -PI / 2 - 0.75f, vec3(0, 1, 0)));
    const mat3 top = mat3(glm::rotate(mat4(1), PI / 2, vec3(1, 0, 0)));
    render("silhouette_side.png", side); render("silhouette_quarter.png", quarter); render("silhouette_top.png", top);
    printf("     silhouettes in %s\n", shots.c_str());
  }

  printf("\n%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
