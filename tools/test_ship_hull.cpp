// tools/test_ship_hull.cpp — the scout's outside, assembled from the ship-parts kit (assets/ship_hull.h, ship_parts.h) round
// its block interior (gen/ship_designs.cpp):
//   - its triangles within budget (low-poly and chunky), its far silhouette a fraction of them;
//   - nothing of the interior pokes through: from every outward face of every block of the frame ring, a look straight
//     out leaves through the hull (the first plane met is the hull's, from inside), but for the openings (a module drawn
//     as one mesh inside and out has no drawn cells: gen/module_shape.h);
//   - the openings line up: the big doorway looks out clear through its octagonal frame and the frame closes round it, the
//     window strips look out clear, from the captain's seat the looks out pass the cockpit's own glass and nothing else;
//     the ramp is hinged at the doorway's sill, as wide as it, short and low, its foot on the ground the legs stand on;
//   - none of the hull comes into the rooms (no point of it in the rooms' air but a mesh module's own inner faces);
//   - the owner's landed ship: short and stout; the canopy lower and narrower than the body; the stern the tallest, its cowl
//     overhanging the drums; the doorway's frame nearly the flank's whole height; three drums a side with their plumes;
//   - painted in the pack's hand to the target's values: every plane but the lights a picture, each a tile; the plates
//     laid a cell at a time; the plates a gunmetal mid-grey, the light squares light, the frames rust-brown.
// --shots <dir>: black silhouettes on white from the side, the front three-quarter and the top. No GL.
#include "core/init.h"
#include "core/registry.h"
#include "assets/ship_hull.h"
#include "assets/tileset.h"
#include "gen/module_shape.h"
#include "gen/ship_realm.h"
#include "sim/ship_modules.h"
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

  // ---- the hull's triangles (design space), a module's own glass panes marked
  const float D = (float)SHIP_DECK_Y;
  std::vector<Tri> T;
  for (const hull::Quad& q : M->quads) {
    if (q.part == hull::P_PLUME) continue;   // (light, not a surface)
    const vec3 n = q.normal();
    const bool g = hull::matGlass(q.mat);
    T.push_back({q.p[0], q.p[1], q.p[2], n, g});
    if (!q.tri()) T.push_back({q.p[0], q.p[2], q.p[3], n, g});
  }
  const size_t hullTris = T.size();
  // the spine modules drawn as one mesh inside and out (gen/module_shape.h): their own cells never drawn, their inner faces
  // their rooms' walls (the design's space: hull x + 0.5, y + the deck)
  std::vector<mshape::Shape> meshes;
  bool meshed = true;   // (every spine module one mesh: no frame ring drawn, its cells never seen)
  {
    ShipAssembly A;
    if (shipAssembly("scout", 0, A)) for (const PlacedModule& m : A.spine) {
      mshape::Shape s; if (m.params.contains("shape") && mshape::shapeFrom(m.params["shape"], (float)m.z, s)) meshes.push_back(s); else meshed = false;
    }
  }
  auto inMesh = [&](vec3 p) {   // (within a mesh module's length)
    for (const mshape::Shape& s : meshes) if ((p.z - s.zFlange) * s.dir >= -0.05f && (p.z - s.zNose()) * s.dir <= 1.f) return true;
    return false;
  };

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
  auto unseen = [&](BlockId id) { return id == AIRB || id == canopy || id == bayB || R.block(id).render == Render::None; };   // (never drawn: a mesh module's own cells)
  for (auto& [k, c] : sb.cells) {
    auto [x, y, z] = k;
    if (unseen(c.id)) continue;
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
  check((faces > 200 || meshed) && covered == faces, "every outward face of the frame ring (or of a fitting set in a mesh module's wall) is inside the hull: " + std::to_string(covered) + " of " + std::to_string(faces) + list);
  check((winFaces >= 3 || (meshed && winFaces == 0)) && winClear == winFaces, "the window cells look out clear through the hull (a mesh module's windows are its own glass): " + std::to_string(winClear) + " of " + std::to_string(winFaces));
  std::string dl; for (auto& s : badDoor) dl += " " + s;
  check(doorRays == 90 && doorClear == doorRays, "the doorway looks out clear through its frame: " + std::to_string(doorClear) + " of " + std::to_string(doorRays) + dl);
  {   // and its frame is close: just past the aperture's edges (at its middle height and width) the hull covers the flank
    int n = 0, ok = 0;
    float dz0 = 1e9f, dz1 = -1e9f, dy1 = 0, dx = 0;
    for (const ivec3& d : L.doorways) { dz0 = std::min(dz0, (float)d.z); dz1 = std::max(dz1, (float)d.z + 1); dy1 = std::max(dy1, (float)(d.y - D) + 1); dx = (float)d.x; }
    const float mid = (dz0 + dz1) * 0.5f, half = (dz1 - dz0) * 0.5f;
    for (vec2 p : {vec2(-half - 0.2f, 1.5f), vec2(half + 0.2f, 1.5f), vec2(0.f, -0.15f), vec2(0.f, dy1 + 0.1f)}) {
      float t; n++; const int h = firstHit(T, vec3(dx + 0.7f, D + p.y, mid + p.x), vec3(-1, 0, 0), 3.f, t);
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
    const float dx = L.doorways.empty() ? 0.f : (float)L.doorways.front().x;   // (the doorway's cells' x: its frame stands just outside them)
    check(M->hinge.y <= D + 0.01f && M->hinge.y > D - 0.45f && std::fabs(M->hinge.z - (dz0 + dz1) * 0.5f) < 0.05f && M->hinge.x < dx + 0.01f && M->hinge.x > dx - 1.3f,
          "the ramp is hinged at the doorway's sill, across its middle (" + f2(M->hinge.x) + ", " + f2(M->hinge.y - D) + ", " + f2(M->hinge.z) + ")");
    const float w = zr1 - zr0, deg = M->rampAngle * 180.f / PI;
    check(w >= dz1 - dz0 && w <= dz1 - dz0 + 1.f, "the ramp as wide as the doorway, its rails either side: " + f2(w) + " (the doorway " + f2(dz1 - dz0) + ")");
    check(M->rampLen <= 5.f && deg >= 15.f && deg <= 26.f, "the ramp short and low: " + f2(M->rampLen) + " long at " + f2(deg) + " degrees");
  }
  check(std::fabs(rampLow - lowest) < 0.3f, "the ramp let down reaches the ground the legs stand on (" + f2(rampLow - D) + " / " + f2(lowest - D) + ")");
  check(keel - lowest > 0.35f && keel - lowest < 0.9f, "it sits low: the belly " + f2(keel - lowest) + " off the ground (the deck " + f2(D - lowest) + " up)");
  check(std::fabs(M->rampFoot.y - lowest) < 0.4f && M->rampFoot.x < M->hinge.x - 2.f, "the ramp knows its foot (where it looks for ground to rest on)");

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
        // (the cockpit's bridge z -9..-4.3; the hab z -3..4, its width fore of the doorway)
        if (p.z > -9.f && p.z < -4.3f) { cockTop = std::max(cockTop, p.y); if (p.y < D + 3.5f && p.y > D) cockW = std::max(cockW, x); }
        if (p.z > -2.5f && p.z < 3.5f) { bodyTop = std::max(bodyTop, p.y); if (p.y < D + 3.f && p.y > D + 0.5f && p.z < -1.6f) bodyW = std::max(bodyW, x); }
        if (p.y > stTop) { stTop = p.y; stTopZ = p.z; }
      }
      if (q.mat == hull::M_GLOW_AZURE) rings++;
    }
    const float len = hi.z - lo.z, height = bodyTop - lo.y;
    // (the owner's shots: short and stout, about three to four times as long as it stands from the ground to the body's
    // roof; the reference's parts at 7/6 blocks a metre: its cockpit d, a 1x1 room core with the doorway and a 1x1 engine
    // room, 19 m; the drums and the cowl at the stern)
    // (the measured parts can't stand as tall for their length as the shots' hull: the body alone, gear in, about five to
    // one, against the 1x2 hab's six and a half; the whole ship, the cowl's top in, about three and a half)
    const float overall = hi.y - lo.y;
    check(len / height > 4.f && len / height < 5.2f && len / overall > 3.f && len / overall < 3.8f,
          "short and stout: " + f2(len) + " long, the body " + f2(height) + " high (" + f2(len / height) + " to 1), the whole ship " + f2(overall) + " (" + f2(len / overall) + " to 1)");
    check(cockTop < bodyTop + 0.3f && cockW < bodyW + 0.3f, "the nose no taller or wider than the body it leads: its back the body's own section (top " + f2(cockTop - D) + " / " + f2(bodyTop - D) + ", half width " + f2(cockW) + " / " + f2(bodyW) + ")");
    check(stTopZ > 7.f && stTop > bodyTop + 1.2f, "the stern the tallest: the cowl's top " + f2(stTop - D) + " at z " + f2(stTopZ) + " over the body's " + f2(bodyTop - D));
    // the cowl overhangs the drums: a look up from behind the stern wall, over the top drum, meets it
    {
      float t; const int h = firstHit(std::vector<Tri>(T.begin(), T.begin() + (long)hullTris), vec3(-3.82f, D + 2.95f, 10.0f), vec3(0, 1, 0), 4.f, t);
      check(h >= 0 && t < 0.6f, "the cowl overhangs the drums behind the stern wall (" + (h >= 0 ? f2(t) : std::string("nothing")) + " over them)");
    }
    check(plumes >= 6 * 8 && rings >= 6 * 12, "three drums a side with glow rings and their plumes (" + std::to_string(rings) + " ring planes, " + std::to_string(plumes) + " plume planes)");
    // the doorway's frame nearly the flank's whole height
    float fy0 = 1e9f, fy1 = -1e9f;
    for (const hull::Quad& q : M->quads) if (q.part == hull::P_BODY) for (const vec3& p : q.p) if (p.x < -3.05f && p.z > -1.4f && p.z < 3.4f && p.y < D + 4.f) { fy0 = std::min(fy0, p.y); fy1 = std::max(fy1, p.y); }
    check(fy0 < D - 0.05f && fy1 > D + 3.1f, "the doorway's frame spans nearly the whole side: from the keel (" + f2(fy0 - D) + ") up over the flank's top to the roof's edge (" + f2(fy1 - D) + ")");
  }

  // ---- the cockpit's own glass: from the captain's seat, most of the looks out (ahead and 60 degrees either side, level
  // to 40 degrees up) pass a pane of the module's glass and then nothing (the rest meet its frames and the roof's corners)
  {
    const vec3 eye(0.5f, D + 1.15f, -8.4f);   // (seated at the helm: the seat's cell z -9)
    std::vector<Tri> rest; for (const Tri& x : T) if (!x.glass) rest.push_back(x);
    int n = 0, clear = 0;
    for (int pitch = 0; pitch <= 40; pitch += 10) for (int yaw = -60; yaw <= 60; yaw += 15) {
      const float y = glm::radians((float)yaw), p = glm::radians((float)pitch);
      const vec3 dn(std::sin(y) * std::cos(p), std::sin(p), -std::cos(y) * std::cos(p));
      float t, t2; n++;
      const int h = firstHit(T, eye, dn, 40.f, t);
      clear += h >= 0 && T[(size_t)h].glass && firstHit(rest, eye, dn, 40.f, t2) < 0;
    }
    check(n > 0 && clear * 10 >= n * 6, "from the captain's seat the view out is the cockpit's own glass: " + std::to_string(clear) + " of " + std::to_string(n) + " looks out pass a pane and nothing else (the rest its frames)");
    int panes = 0; for (const Tri& x : T) panes += x.glass;
    check(panes >= 20, "the cockpit's glass is its own panes, seen through from both sides (" + std::to_string(panes) + " triangles)");
  }

  // ---- none of the hull in the rooms' air (but a mesh module's own: its inner faces are its room's walls, cut to cells)
  {
    auto outsideGlass = [&](vec3 p) { return inMesh(p); };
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
      const bool g = hull::matGlass(q.mat);
      TV.push_back({q.p[0], q.p[1], q.p[2], n, g});
      if (!q.tri()) TV.push_back({q.p[0], q.p[2], q.p[3], n, g});
    }
    int vf = 0, vc = 0, vo = 0, vclear = 0;
    for (auto& [k, c] : sb.cells) {
      auto [x, y, z] = k;
      if (unseen(c.id)) continue;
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
    check(lum(pl) > 0.3f && lum(pl) < 0.45f && pl.r >= pl.b, "the plates a gunmetal mid-grey (" + f2(lum(pl)) + ": the owner's lit plates #606057-#66645E)");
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
