// tools/test_ship_hull.cpp — the scout's sculpted hull (assets/ship_hull.h) round its block interior (gen/ship_designs.cpp):
//   - its triangles within the notes' budget (3,000-4,500);
//   - nothing of the interior pokes through: from every outward face of every block of the frame ring, a look straight
//     out leaves through the hull (the first plane met is the hull's, from inside), but for the openings;
//   - the openings line up: the airlock's outer door looks out clear through the octagonal frame, the window strips look
//     out clear, the canopy bay's glass is seen from outside (its middle facets look out clear) and the hull's canopy edge
//     sits on the glass's sill and top rings; the ramp is hinged at the door's sill, across the door;
//   - none of the hull comes into the rooms (no point of it in the rooms' air but in front of the bay's glass);
//   - painted: every plane but the glowing ones takes a hull picture, and the pictures are tiles.
// --shots <dir>: black silhouettes on white from the side, the front three-quarter and the top (DIRECTION_NOTES B2's test
// before detail). No GL.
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
  check(M && !M->quads.empty(), "the scout has a sculpted hull");
  if (!M) return 1;
  check(!hull::shipHull("hauler"), "the other designs have none yet (their hulls follow)");
  const size_t tris = M->triangles();
  check(tris >= 3000 && tris <= 4500, "its triangles within the notes' budget: " + std::to_string(tris) + " (3,000-4,500)");

  // ---- the hull's triangles (design space), and the bay's glass as built (gen/canopy_bay.h, in the same space)
  const float D = (float)SHIP_DECK_Y;
  std::vector<Tri> T;
  for (const hull::Quad& q : M->quads) {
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
  const BlockId AIRB = AIR, canopy = R.blockId("sk_canopy"), bayB = R.blockId("sk_canopy_bay"), win = R.blockId("sk_frame_glass");
  auto cellAt = [&](int x, int y, int z) -> int { auto it = sb.cells.find({x, y, z}); return it == sb.cells.end() ? -1 : (int)it->second.id; };
  // outside: the space a fill from past the ship's box reaches through the cells it doesn't build (or builds as air); the
  // rooms' air is the rest of those (the hull is shut: doors, glass and frame close it)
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
        const int id = cellAt(q.x, q.y, q.z);
        if (id > 0) continue;
        if (outside.insert({q.x, q.y, q.z}).second) st.push_back(q);
      }
    }
  }
  auto isOutside = [&](int x, int y, int z) { return outside.count({x, y, z}) > 0 || x < blo.x || y < blo.y || z < blo.z || x > bhi.x || y > bhi.y || z > bhi.z; };
  auto roomAir = [&](int x, int y, int z) { return cellAt(x, y, z) <= 0 && !isOutside(x, y, z); };
  const ivec3 door = M->outerDoor;
  const ivec3 DIR[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
  int faces = 0, covered = 0, winFaces = 0, winClear = 0, doorRays = 0, doorClear = 0;
  std::vector<std::string> bad;
  for (auto& [k, c] : sb.cells) {
    auto [x, y, z] = k;
    if (c.id == AIRB || c.id == canopy || c.id == bayB) continue;
    for (const ivec3& d : DIR) {
      if (!isOutside(x + d.x, y + d.y, z + d.z)) continue;   // (a face on a room or another cell of the ship: inside)
      const vec3 dn(d);
      const vec3 fc = vec3(x, y, z) + vec3(0.5f) + dn * 0.5f;
      vec3 U = std::fabs(dn.x) > 0.5f ? vec3(0, 1, 0) : vec3(1, 0, 0), V = glm::cross(dn, U);
      const bool isDoor = ivec3(x, y, z) == door || ivec3(x, y, z) == door + ivec3(0, 1, 0);
      if (isDoor && d.x == -1) {   // the outer door: clear through the frame
        for (float a : {-0.35f, 0.f, 0.35f}) for (float b : {-0.4f, 0.f, 0.4f}) { float t; doorRays++; if (firstHit(T, fc + U * b + V * a, dn, 40.f, t) < 0) doorClear++; }
        continue;
      }
      if (c.id == win) {   // a window strip: looks out clear
        float t; winFaces++; if (firstHit(T, fc, dn, 40.f, t) < 0) winClear++;
        continue;
      }
      faces++;
      bool ok = true;
      for (float a : {-0.4f, 0.f, 0.4f}) for (float b : {-0.4f, 0.f, 0.4f}) {
        float t; const vec3 o = fc + U * a + V * b;
        const int h = firstHit(T, o, dn, 40.f, t);
        if (h < 0 || T[(size_t)h].glass || glm::dot(T[(size_t)h].n, dn) <= 0) {
          ok = false;
          if (getenv("HULL_DEBUG") && bad.size() < 12) printf("     ray from (%.2f %.2f %.2f) along (%d %d %d): %s t %.3f n (%.2f %.2f %.2f) tri (%.2f %.2f %.2f)\n", o.x, o.y, o.z, d.x, d.y, d.z,
                                                h < 0 ? "escapes" : T[(size_t)h].glass ? "glass" : "front", t, h < 0 ? 0.f : T[(size_t)h].n.x, h < 0 ? 0.f : T[(size_t)h].n.y, h < 0 ? 0.f : T[(size_t)h].n.z,
                                                h < 0 ? 0.f : T[(size_t)h].a.x, h < 0 ? 0.f : T[(size_t)h].a.y, h < 0 ? 0.f : T[(size_t)h].a.z);
          break;
        }
      }
      if (ok) covered++;
      else if (bad.size() < 12) bad.push_back("(" + std::to_string(x) + "," + std::to_string(y) + "," + std::to_string(z) + ") facing " + std::to_string(d.x) + "," + std::to_string(d.y) + "," + std::to_string(d.z));
    }
  }
  std::string list; for (auto& s : bad) list += " " + s;
  check(faces > 200 && covered == faces, "every outward face of the frame ring is inside the hull: " + std::to_string(covered) + " of " + std::to_string(faces) + list);
  check(winFaces == 6 && winClear == winFaces, "the window strips look out clear through the hull: " + std::to_string(winClear) + " of " + std::to_string(winFaces));
  check(doorRays > 0 && doorClear == doorRays, "the airlock's outer door looks out clear through its frame: " + std::to_string(doorClear) + " of " + std::to_string(doorRays));
  {   // and the frame round it is close: just past the door's edges, the hull covers the airlock's face
    int n = 0, ok = 0;
    for (vec2 p : {vec2(-6.25f, 1.f), vec2(-4.75f, 1.f), vec2(-5.5f, -0.25f), vec2(-5.5f, 2.25f)}) {
      float t; n++; const int h = firstHit(T, vec3(door.x, door.y + p.y, p.x), vec3(-1, 0, 0), 3.f, t);
      if (h >= 0 && !T[(size_t)h].glass && t < 0.7f) ok++;
    }
    check(ok == n, "the door's frame fits it: the frame and its recess close round the door within a quarter block (" + std::to_string(ok) + " of " + std::to_string(n) + ")");
  }
  check(std::fabs(M->hinge.y - D) < 0.1f && std::fabs(M->hinge.z - (door.z + 0.5f)) < 0.05f && M->hinge.x < door.x && M->hinge.x > door.x - 1.f,
        "the ramp is hinged at the door's sill, across the door");
  {   // the ramp let down reaches the ground under the gear (the belly half a block up)
    float lowest = 1e9f, rampLow = 1e9f;
    for (const hull::Quad& q : M->quads) for (const vec3& p : q.p) { if (q.part == hull::P_RAMP) rampLow = std::min(rampLow, p.y); else lowest = std::min(lowest, p.y); }
    check(std::fabs(rampLow - lowest) < 0.35f, "the ramp let down reaches the ground the gear stands on (" + std::to_string(rampLow - D) + " / " + std::to_string(lowest - D) + ")");
    check(lowest > D - 3.4f && lowest < D - 3.0f, "it sits low: the feet " + std::to_string(D - lowest) + " under the deck (the keel two cells, the belly about half a block off the ground)");
  }

  // ---- the canopy: the bay's glass seen from outside, the hull's edge on its rings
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
    check(s == bay::N - 2, "the hull's chin meets the glass along its sill ring (" + std::to_string(s) + " of " + std::to_string(bay::N - 2) + ")");
    check(t == bay::N, "the hull's brow meets the glass along its top ring (" + std::to_string(t) + " of " + std::to_string(bay::N) + ")");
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
      if (hull::matGlows(q.mat) && q.part == hull::P_BODY && false) continue;
      const vec3 c = (q.p[0] + q.p[1] + q.p[2] + q.p[3]) * 0.25f;
      std::vector<vec3> P = {c};
      for (int k = 0; k < 4; k++) { P.push_back(glm::mix(q.p[k], c, 0.03f)); P.push_back(glm::mix((q.p[k] + q.p[(k + 1) % 4]) * 0.5f, c, 0.03f)); }
      for (const vec3& p : P) {
        pts++;
        const ivec3 cell = ivec3(glm::floor(p));
        if (!roomAir(cell.x, cell.y, cell.z)) continue;
        if (outsideGlass(p)) continue;
        inside++;
        if (where.size() < 200) where += " (" + std::to_string(p.x) + "," + std::to_string(p.y) + "," + std::to_string(p.z) + ")";
      }
    }
    check(inside == 0, "none of the hull comes into the rooms: " + std::to_string(inside) + " of " + std::to_string(pts) + " points in their air" + where);
  }

  // ---- painted: every plane but the glowing ones a hull picture, and each picture a tile
  {
    TileSet ts; loadBuiltinTiles(ts);
    int unpainted = 0, missing = 0;
    for (const hull::Quad& q : M->quads) if (!hull::matGlows(q.mat) && !hull::matTile(q.mat)) unpainted++;
    for (int m = 0; m < hull::M_COUNT; m++) if (const char* t = hull::matTile(m)) if (!ts.index.count(t)) { missing++; printf("     (no tile %s)\n", t); }
    check(unpainted == 0, "every plane but the lights is painted from a picture");
    check(missing == 0, "every hull picture is a tile (tools/port/ship_hull_paint.py)");
    int glow = 0, plates = 0;
    for (const hull::Quad& q : M->quads) { glow += hull::matGlows(q.mat); plates += q.mat == hull::M_MID || q.mat == hull::M_MID_B || q.mat == hull::M_LIGHT; }
    check(glow > 40, "it has its lights: engine bands and throats, the door's rim, nav and landing lights (" + std::to_string(glow) + " planes)");
  }

  // ---- the silhouettes (black on white): the side, the front three-quarter, the top
  if (!shots.empty()) {
    const int W = 768, H = 384;
    auto render = [&](const char* name, const mat3& rot) {
      std::vector<u8> px((size_t)W * H * 4, 255);
      vec3 lo(1e9f), hi(-1e9f);
      std::vector<vec3> P;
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
          if (t.glass) { if (o[0] == 255) { o[0] = 150; o[1] = 175; o[2] = 190; } }   // (the glass, pale: the canopy reads)
          else { o[0] = o[1] = o[2] = 0; }
        }
      }
      savePng(fs::path(shots) / name, W, H, px.data());
    };
    const mat3 side = mat3(glm::rotate(mat4(1), -PI / 2, vec3(0, 1, 0)));                                  // from the left (the door)
    const mat3 quarter = mat3(glm::rotate(mat4(1), 0.33f, vec3(1, 0, 0)) * glm::rotate(mat4(1), -PI / 2 - 0.75f, vec3(0, 1, 0)));
    const mat3 top = mat3(glm::rotate(mat4(1), PI / 2, vec3(1, 0, 0)));
    render("silhouette_side.png", side); render("silhouette_quarter.png", quarter); render("silhouette_top.png", top);
    printf("     silhouettes in %s\n", shots.c_str());
  }

  printf("\n%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
