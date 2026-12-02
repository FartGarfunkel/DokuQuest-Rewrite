// tools/test_skin.cpp — the rooms' low-poly skin (render/skin_mesh.h): a room of frame cells round open air gets panels on
// every face that looks into the room and nowhere else, runners along the floor, strips on the walls at waist height,
// chamfered fillets along every floor and ceiling edge; a wall knocked through loses its panel and the hole's sides get
// theirs. And a block-built ship's rooms (the long test ship's portal habs and cowled engine room from their modules'
// templates, gen/ship_shell.h: the scout's own modules are each one mesh inside and out now): every strip, bar and raised piece of trim
// lies on the frame face it belongs to, within it, sits on a surface (nothing glowing hangs in the air), no two quads lie
// one over another in the same plane, and no raised piece is left open where it stands clear of a wall. No GL: the quads
// as built.
#include "render/skin_mesh.h"
#include "core/init.h"
#include "core/registry.h"
#include "gen/ship_realm.h"
#include "gen/ship_shell.h"
#include "sim/ship_modules.h"
#include <cmath>
#include <cstdlib>
#include <unordered_map>
#include <cstdio>
#include <map>
#include <set>
#include <string>

using namespace dq;
static int passes = 0, fails = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }

static vec3 mid(const SkinQuad& q) { return (q.p[0] + q.p[1] + q.p[2] + q.p[3]) * 0.25f; }
static vec3 normal(const SkinQuad& q) { vec3 n = glm::cross(q.p[1] - q.p[0], q.p[2] - q.p[0]); if (glm::length(n) < 1e-6f) n = glm::cross(q.p[2] - q.p[0], q.p[3] - q.p[0]); return glm::normalize(n); }

static void scoutChecks(const char* userDir);

int main(int argc, char** argv) {
  // a 5 x 4 x 7 room: frame cells 0..6 x 0..5 x 0..8, the floor's frame (y 0) a floor, the inside open air
  std::set<std::tuple<int, int, int>> holes;
  auto room = [&](ivec3 c) {
    if (c.x < 0 || c.y < 0 || c.z < 0 || c.x > 6 || c.y > 5 || c.z > 8) return (int)SKIN_AIR;   // (outside it: open)
    if (holes.count({c.x, c.y, c.z})) return (int)SKIN_AIR;
    const bool inside = c.x >= 1 && c.x <= 5 && c.y >= 1 && c.y <= 4 && c.z >= 1 && c.z <= 7;
    if (inside) return (int)SKIN_AIR;
    return c.y == 0 ? (int)SKIN_FLOOR : (int)SKIN_WALL;
  };
  auto isAir = [&](ivec3 c) { return room(c) == SKIN_AIR; };
  auto insideAir = [&](ivec3 c) { return c.x >= 1 && c.x <= 5 && c.y >= 1 && c.y <= 4 && c.z >= 1 && c.z <= 7 && !holes.count({c.x, c.y, c.z}); };
  std::vector<SkinQuad> Q;
  buildSkin(room, ivec3(0), ivec3(6, 5, 8), Q);
  check(!Q.empty(), "the room has a skin (" + std::to_string(Q.size()) + " quads)");

  // every face of a frame cell that looks into the room has quads on it
  static const ivec3 DIRS[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
  int faces = 0, bare = 0;
  for (int x = 0; x <= 6; x++) for (int y = 0; y <= 5; y++) for (int z = 0; z <= 8; z++) {
    const ivec3 c(x, y, z);
    if (room(c) <= 0) continue;
    for (const ivec3& d : DIRS) {
      if (!insideAir(c + d)) continue;
      faces++;
      const vec3 fc = vec3(c) + vec3(0.5f) + vec3(d) * 0.5f;   // the face's middle
      bool any = false;
      for (auto& q : Q) { const vec3 m = mid(q), r = m - fc; if (std::fabs(glm::dot(r, vec3(d))) < 0.12f && std::fabs(r.x * (1 - std::abs(d.x))) <= 0.5f && std::fabs(r.y * (1 - std::abs(d.y))) <= 0.5f && std::fabs(r.z * (1 - std::abs(d.z))) <= 0.5f) { any = true; break; } }
      if (!any) bare++;
    }
  }
  check(faces == 166 && bare == 0, "every one of the room's 166 inside faces is panelled (" + std::to_string(faces) + " faces, " + std::to_string(bare) + " bare)");
  // nothing inside the frame: every quad's middle is in the room's air (or on its boundary)
  int buried = 0;
  for (auto& q : Q) { const vec3 m = mid(q) + normal(q) * 0.01f; if (!isAir(ivec3(glm::floor(m)))) { buried++; if (std::getenv("DQ_SKIN_DUMP")) { printf("  buried dir %d %d %d pic %d glow %d:", q.dir.x, q.dir.y, q.dir.z, q.pic, q.glow); for (auto& pt : q.p) printf(" (%.3f %.3f %.3f)", pt.x, pt.y, pt.z); printf("\n"); } } }
  check(buried == 0, "no panel faces into the frame (" + std::to_string(buried) + ")");
  // runners: glowing quads lying on the floor
  int runners = 0, strips = 0, fillets = 0;
  std::set<int> filletSides;
  for (auto& q : Q) {
    const vec3 m = mid(q), n = normal(q);
    if (q.glow && std::fabs(n.y) > 0.9f && m.y >= 1.0f && m.y < 1.1f) runners++;
    if (q.glow && std::fabs(n.y) < 0.1f && m.y >= 2.f && m.y < 3.f) strips++;
    const bool sloped = std::fabs(n.y) > 0.3f && std::fabs(n.y) < 0.95f;
    if (sloped) {
      fillets++;
      const int side = m.x < 1.5f ? 0 : m.x > 5.5f ? 1 : m.z < 1.5f ? 2 : m.z > 7.5f ? 3 : -1;
      if (side >= 0) filletSides.insert(side + (m.y < 3.f ? 0 : 4));
    }
  }
  check(runners >= 4, "glowing runners on the floor (" + std::to_string(runners) + ")");
  check(strips >= 4, "accent strips on the walls at waist height (" + std::to_string(strips) + ")");
  check(filletSides.size() == 8, "chamfered fillets along all four floor edges and all four ceiling edges (" + std::to_string(filletSides.size()) + " of 8, " + std::to_string(fillets) + " quads)");

  // a wall knocked through into the room beside it (a second room west of it, x -4..0, sharing the wall at x = 0): the
  // face that was there goes, the hole's own sides are panelled (the two rooms are one now)
  auto twoRooms = [&](ivec3 c) {
    if (c.x >= 0) return room(c);
    if (c.x < -4 || c.y < 0 || c.z < 0 || c.y > 5 || c.z > 8) return (int)SKIN_AIR;
    const bool inside = c.x >= -3 && c.y >= 1 && c.y <= 4 && c.z >= 1 && c.z <= 7;
    return inside ? (int)SKIN_AIR : c.y == 0 ? (int)SKIN_FLOOR : (int)SKIN_WALL;
  };
  holes.insert({0, 2, 3});
  std::vector<SkinQuad> H;
  buildSkin(twoRooms, ivec3(-4, 0, 0), ivec3(6, 5, 8), H);
  bool gone = true, sides = false;
  for (auto& q : H) {
    const vec3 m = mid(q);
    if (normal(q).x > 0.9f && std::fabs(m.x - 1.f) < 0.12f && m.y > 2.f && m.y < 3.f && m.z > 3.f && m.z < 4.f && q.p[0] != q.p[1] && q.p[1] != q.p[2] && q.p[2] != q.p[3] && q.p[3] != q.p[0]) gone = false;   // the old inside face (facing into the room; not the hole's sill's and lintel's end caps)
    if (m.x > 0.f && m.x < 1.f && ((std::fabs(m.y - 2.f) < 0.12f || std::fabs(m.y - 3.f) < 0.12f) || (std::fabs(m.z - 3.f) < 0.12f || std::fabs(m.z - 4.f) < 0.12f)) && m.y > 1.9f && m.y < 3.1f && m.z > 2.9f && m.z < 4.1f) sides = true;
  }
  check(gone, "a wall knocked through has no panel left where its face was");
  check(sides, "the hole's sides are panelled");
  // a hole out to the open world: the room is breached, its air the world's, and it stands bare (the frame's own hull
  // panels show) until it's sealed again
  std::vector<SkinQuad> Br;
  buildSkin(room, ivec3(0), ivec3(6, 5, 8), Br);
  check(Br.empty(), "a room breached to the open world is left bare (" + std::to_string(Br.size()) + " quads)");
  holes.clear();

  // ---- inside is a sealed room's air, found by a fill (not a straight look across the air)
  // a hill and a tree beside the hull, an air gap between: the hull's outside faces look across that gap at land, but the
  // air there is the open world's, so they stay bare (the hull's own model covers them)
  {
    auto world = [&](ivec3 c) {
      const int r = room(c);
      if (r != SKIN_AIR || (c.x >= 0 && c.x <= 6 && c.y >= 0 && c.y <= 5 && c.z >= 0 && c.z <= 8)) return r;
      if (c.y <= -1) return (int)SKIN_OTHER;                                   // the ground under it all
      if (c.x >= -5 && c.x <= -2 && c.y <= 2 && c.z >= 1 && c.z <= 7) return (int)SKIN_OTHER;   // a hill on its west, a gap of air
      if (c.x == 3 && c.z == -3 && c.y <= 6) return (int)SKIN_OTHER;          // a tree trunk off its north end
      if (c.x >= 8 && c.x <= 12 && c.y <= 4 && c.z >= 0 && c.z <= 8) return (int)SKIN_OTHER;   // another building to its east
      return (int)SKIN_AIR;
    };
    std::vector<SkinQuad> W;
    buildSkin(world, ivec3(0), ivec3(6, 5, 8), W);
    int outsideQ = 0;
    for (auto& q : W) { const vec3 m = mid(q); if (m.x < -0.001f || m.x > 7.001f || m.z < -0.001f || m.z > 9.001f || m.y > 6.001f) outsideQ++; }
    check(outsideQ == 0, "land, a tree and another building near the hull's outside: no skin outside it (" + std::to_string(outsideQ) + " quads)");
    int insideQ = 0; for (auto& q : W) { const vec3 m = mid(q); if (m.x > 0.9f && m.x < 6.1f && m.z > 0.9f && m.z < 8.1f && m.y > 0.9f && m.y < 5.1f) insideQ++; }
    check(insideQ > 100, "... and its inside still is (" + std::to_string(insideQ) + " quads)");
  }
  // a hall 40 wide: its end walls are 40 across the air from each other, and still panelled
  {
    auto hall = [](ivec3 c) {
      if (c.x < 0 || c.y < 0 || c.z < 0 || c.x > 41 || c.y > 5 || c.z > 7) return (int)SKIN_AIR;
      const bool inside = c.x >= 1 && c.x <= 40 && c.y >= 1 && c.y <= 4 && c.z >= 1 && c.z <= 6;
      return inside ? (int)SKIN_AIR : c.y == 0 ? (int)SKIN_FLOOR : (int)SKIN_WALL;
    };
    std::vector<SkinQuad> Hq;
    buildSkin(hall, ivec3(0), ivec3(41, 5, 7), Hq);
    int endFaces = 0, endBare = 0;
    for (int xe : {0, 41}) for (int y = 1; y <= 4; y++) for (int z = 1; z <= 6; z++) {
      endFaces++;
      const float fx = xe == 0 ? 1.f : 41.f;
      bool any = false;
      for (auto& q : Hq) { const vec3 m = mid(q); if (std::fabs(m.x - fx) < 0.12f && m.y > y && m.y < y + 1 && m.z > z && m.z < z + 1) { any = true; break; } }
      if (!any) endBare++;
    }
    check(endFaces == 48 && endBare == 0, "a hall 40 wide: both end walls panelled (" + std::to_string(endBare) + " of " + std::to_string(endFaces) + " faces bare)");
  }
  // the accents are the room's own: the same room skinned through two different windows comes out the same colours
  {
    std::vector<SkinQuad> A, Bq;
    buildSkin(room, ivec3(0), ivec3(6, 5, 8), A);
    buildSkin(room, ivec3(0), ivec3(6, 5, 4), Bq);   // (only its north half in the window)
    int matched = 0, differ = 0;
    for (auto& b : Bq) {
      if (!b.glow) continue;
      const vec3 mb = mid(b);
      for (auto& a : A) if (a.glow && glm::distance(mid(a), mb) < 1e-3f && glm::distance(a.p[0], b.p[0]) < 1e-3f) { matched++; if (a.rgba != b.rgba) differ++; break; }
    }
    check(matched > 8 && differ == 0, "the same room through two windows: its strips the same colours (" + std::to_string(differ) + " of " + std::to_string(matched) + " differ)");
  }
  // each quad knows the cell of air its face looks into (its light is read there)
  {
    int wrong = 0;
    for (auto& q : Q) {
      const vec3 m = mid(q), c = vec3(q.cell) + vec3(0.5f);
      if (room(q.cell) != SKIN_AIR || glm::length(m - c) > 1.0f) wrong++;
    }
    check(!Q.empty() && wrong == 0, "every quad's light is read in the air it faces (" + std::to_string(wrong) + " wrong)");
  }
  // ---- the light (docs/research/DIRECTION_NOTES.md B5.3): no squares of light on a plain ceiling; a lamp set into the
  // ceiling is a trough segment, lit or dark with it; the creases where walls meet floor and ceiling are shaded
  {
    int ceilingGlow = 0;
    for (auto& q : Q) if (q.glow && normal(q).y < -0.9f) ceilingGlow++;
    check(ceilingGlow == 0, "a plain ceiling has no squares of light (" + std::to_string(ceilingGlow) + " glowing quads on it)");
    auto withLamp = [&](int kind) {
      return [&, kind](ivec3 c) { if (c == ivec3(3, 5, 4)) return kind; return room(c); };
    };
    for (int kind : {(int)SKIN_LAMP_ON, (int)SKIN_LAMP_OFF}) {
      std::vector<SkinQuad> Lq;
      buildSkin(withLamp(kind), ivec3(0), ivec3(6, 5, 8), Lq);
      int lit = 0, trough = 0;
      for (auto& q : Lq) {
        const vec3 m = mid(q);
        if (m.x > 3.f && m.x < 4.f && m.z > 4.f && m.z < 5.f && std::fabs(m.y - 5.f) < 0.1f) { trough++; if (q.glow) lit++; }
      }
      check(trough >= 4 && (kind == SKIN_LAMP_ON ? lit >= 1 : lit == 0),
            std::string("a lamp in the ceiling, ") + (kind == SKIN_LAMP_ON ? "lit" : "dark") + ": a trough segment (" + std::to_string(trough) + " quads, " + std::to_string(lit) + " glowing)");
    }
    float crease = 0, open = 0; int nc = 0, no = 0;
    for (auto& q : Q) for (int k = 0; k < 4; k++) {
      if (std::fabs(normal(q).y) > 0.65f && std::fabs(normal(q).y) < 0.75f) { crease += q.ao[k]; nc++; }        // (the fillets, at 45 degrees)
      else if (std::fabs(normal(q).y) < 0.1f && q.p[k].y > 2.6f && q.p[k].y < 3.4f) { open += q.ao[k]; no++; }   // (mid-wall)
    }
    check(nc && no && crease / nc < 1.6f && open / no > 2.5f, "the creases shaded, open wall not (fillets " + std::to_string(nc ? crease / nc : 0) + ", mid-wall " + std::to_string(no ? open / no : 0) + " of 3)");
  }
  // ---- painted, not flat (DIRECTION_NOTES B5, "On texture"): every quad but a light is painted from a ship picture, read
  // inside it; the lower band one plate three blocks long; two bands up the wall; thin dashed strips, two colours a room;
  // the deck's twill aisle between an amber runner (left) and an azure one (right); wood in a cabin's frame
  {
    int flat = 0, outside = 0;
    for (auto& q : Q) {
      if (q.glow) continue;
      if (q.pic < 0) { flat++; continue; }
      for (int k = 0; k < 4; k++) if (q.uv[k].x < -0.01f || q.uv[k].y < -0.01f || q.uv[k].x > 32.01f || q.uv[k].y > 32.01f) outside++;
    }
    check(flat == 0 && outside == 0, "every quad but the lights is painted from a ship picture (" + std::to_string(flat) + " flat, " + std::to_string(outside) + " corners off their picture)");
    // the long walls (x = 0, inside faces at x = 1, z 1..7): the lower band's pieces along z
    std::map<int, std::set<int>> lowerAt;   // z cell -> lower pictures there
    std::set<int> bandsOnWall;
    for (auto& q : Q) {
      const vec3 m = mid(q);
      if (q.pic < 0 || normal(q).x < 0.9f || m.x < 0.99f || m.x > 1.35f) continue;
      bandsOnWall.insert(q.pic);
      if (q.pic >= SP_LOWER_L && q.pic <= SP_LOWER_R) lowerAt[(int)std::floor(m.z)].insert(q.pic);
    }
    std::string seq; for (auto& [z, s] : lowerAt) for (int p : s) seq += p == SP_LOWER_L ? 'L' : p == SP_LOWER_M ? 'M' : 'R';
    const bool capped = (seq.front() == 'L' && seq.back() == 'R') || (seq.front() == 'R' && seq.back() == 'L');   // (read either way along it: as you face it, left to right)
    check(seq.size() == 7 && (seq.find("LMR") != std::string::npos || seq.find("RML") != std::string::npos) && capped, "the lower band: plates three blocks long, ends capped (" + seq + ")");
    check(bandsOnWall.count(SP_SKIRT) && bandsOnWall.count(SP_UPPER_M) && bandsOnWall.count(SP_RIB), "the wall: a skirt, the lower plates, the upper plates and the ribs");
    // strips: bold but slim (a tenth of a block), dashed, one colour all along a wall, the waist's and the ceiling edge's
    // two colours; a bar along the wall's foot in the edge's colour, a bar up each rib in the waist's
    std::set<u32> waist, edge, foot, ribs; int thick = 0; float lenOn = 0, footY = 1e9f;
    for (auto& q : Q) {
      const vec3 m = mid(q), n = normal(q);
      if (!q.glow || std::fabs(n.y) > 0.1f || std::fabs(m.x - 1.f) > 0.3f) continue;
      float y0 = 1e9f, y1 = -1e9f; for (auto& p : q.p) { y0 = std::min(y0, p.y); y1 = std::max(y1, p.y); }
      if (y1 - y0 < 0.3f) footY = std::min(footY, m.y);
    }
    for (auto& q : Q) {
      const vec3 m = mid(q), n = normal(q);
      if (!q.glow || std::fabs(n.y) > 0.1f || std::fabs(m.x - 1.f) > 0.3f) continue;
      float y0 = 1e9f, y1 = -1e9f, z0 = 1e9f, z1 = -1e9f; for (auto& p : q.p) { y0 = std::min(y0, p.y); y1 = std::max(y1, p.y); z0 = std::min(z0, p.z); z1 = std::max(z1, p.z); }
      if (y1 - y0 >= 0.3f) { ribs.insert(q.rgba); continue; }   // (a bar up a rib)
      if (y1 - y0 > 0.111f) thick++;
      if (m.y < footY + 0.2f) foot.insert(q.rgba);
      else if (m.y < 3.f) { waist.insert(q.rgba); lenOn += z1 - z0; } else edge.insert(q.rgba);
    }
    check(thick == 0 && waist.size() == 1 && edge.size() == 1 && *waist.begin() != *edge.begin(), "the strips slim, one colour each along the wall, the waist's and the ceiling edge's a pair");
    check(foot.size() == 1 && *foot.begin() == *edge.begin() && ribs.size() == 1 && *ribs.begin() == *waist.begin(), "a bar along the wall's foot in the edge's colour, one up each rib in the waist's");
    check(lenOn > 4.f && lenOn < 6.5f, "the waist strip dashed (" + std::to_string(lenOn) + " of 7 lit)");
    // the deck: the room is 5 wide (x 1..6): its aisle 2 wide round x 3.5, the runners at x 2.5 (amber) and 4.5 (azure)
    int twillIn = 0, twillOut = 0, amberL = 0, azureR = 0, wrongRunner = 0;
    for (auto& q : Q) {
      const vec3 m = mid(q);
      if (normal(q).y < 0.9f || m.y > 1.2f) continue;
      if (q.pic == SP_TWILL) { if (std::fabs(m.x - 3.5f) <= 1.f) twillIn++; else twillOut++; }
      if (q.glow) { if (std::fabs(m.x - 2.5f) < 0.1f && q.rgba == skinRGB(255, 180, 92)) amberL++; else if (std::fabs(m.x - 4.5f) < 0.1f && q.rgba == skinRGB(143, 214, 255)) azureR++; else wrongRunner++; }
    }
    check(twillIn > 0 && twillOut == 0 && amberL > 0 && azureR > 0 && wrongRunner == 0, "the deck: twill down the aisle, an amber runner on its left, an azure one on its right (" +
          std::to_string(twillIn) + " twill, " + std::to_string(amberL) + " amber, " + std::to_string(azureR) + " azure, " + std::to_string(wrongRunner) + " astray)");
    // a cabin's frame: wood in the upper band
    auto cabin = [&](ivec3 c) { const int k = room(c); return k == SKIN_WALL ? (int)SKIN_WALL_WOOD : k; };
    std::vector<SkinQuad> Cq; buildSkin(cabin, ivec3(0), ivec3(6, 5, 8), Cq);
    int wood = 0, metalUpper = 0; for (auto& q : Cq) { if (q.pic >= SP_WOOD_L && q.pic <= SP_WOOD_R) wood++; if (q.pic >= SP_UPPER_L && q.pic <= SP_UPPER_R) metalUpper++; }
    check(wood > 20 && metalUpper == 0, "a cabin's wood-infill frame: wood in its upper band (" + std::to_string(wood) + " quads)");
  }
  std::string ud = "build/scratch/dq-test-skin";
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) ud = argv[++i];
  scoutChecks(ud.c_str());
  printf("%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}

// ---- a block-built ship (the long test ship), its skin's quads where they belong
static void scoutChecks(const char* userDir) {
  CoreOptions co; co.server = true; co.userDirOverride = userDir;
  if (!initCore(co)) { check(false, "initCore"); return; }
  std::vector<signed char> kinds, tags;
  skinClassify(kinds, tags);
  // (a ship whose rooms are frame cells: the long test ship's, from its modules' templates)
  ShipBuilt B; ShipLayout L;
  { ShipAssembly A; if (shipAssembly("test_long", 0, A)) for (const ShellCell& c : shipShell(A)) B.cells[{c.p.x, c.p.y, c.p.z}] = ShipCell{c.air ? AIR : reg().blockId(c.key), c.meta}; }
  L.lo = ivec3(1 << 20); L.hi = ivec3(-(1 << 20));
  for (auto& [k, c] : B.cells) { auto [x, y, z] = k; L.lo = glm::min(L.lo, ivec3(x, y, z)); L.hi = glm::max(L.hi, ivec3(x, y, z)); }
  auto idAt = [&](ivec3 c) -> BlockId { auto it = B.cells.find({c.x, c.y, c.z}); return it == B.cells.end() ? 0 : it->second.id; };
  const ivec3 lo = L.lo - ivec3(1), hi = L.hi + ivec3(1);
  auto kindAt = [&](ivec3 c) -> int {
    if (c.x < lo.x - 30 || c.x > hi.x + 30 || c.y < lo.y - 30 || c.y > hi.y + 30 || c.z < lo.z - 30 || c.z > hi.z + 30) return (int)SKIN_VOID;
    const BlockId b = idAt(c); return b < kinds.size() ? kinds[b] : (int)SKIN_OTHER;
  };
  const std::function<int(ivec3)> tagAt = [&](ivec3 c) -> int { const BlockId b = idAt(c); return b < tags.size() ? tags[b] : 0; };
  std::vector<SkinQuad> Q;
  buildSkin(kindAt, L.lo, L.hi, Q, &tagAt);
  printf("[the long test ship's skin: %zu quads]\n", Q.size());
  if (const char* near = std::getenv("DQ_SKIN_NEAR")) {   // (a look at the quads round a point: "x y z")
    vec3 pt; std::sscanf(near, "%f %f %f", &pt.x, &pt.y, &pt.z);
    for (auto& q : Q) { const vec3 m = mid(q); if (glm::distance(m, pt) < 1.0f && (q.glow || std::getenv("DQ_SKIN_ALL"))) { printf("  near dir %d %d %d cell %d %d %d pic %d glow %d rgba %06x:", q.dir.x, q.dir.y, q.dir.z, q.cell.x, q.cell.y, q.cell.z, q.pic, q.glow, q.rgba); for (auto& p2 : q.p) printf(" (%.3f %.3f %.3f)", p2.x, p2.y, p2.z); printf("\n"); } }
  }
  check(Q.size() > 1000, "a block-built ship's rooms are skinned (" + std::to_string(Q.size()) + " quads)");
  auto inQuad = [](const SkinQuad& q, vec3 p, vec3 n) {   // p in q's plane: inside it (two triangles)
    auto inTri = [&](vec3 a, vec3 b, vec3 c) {
      const vec3 c0 = glm::cross(b - a, p - a), c1 = glm::cross(c - b, p - b), c2 = glm::cross(a - c, p - c);
      const float d0 = glm::dot(c0, n), d1 = glm::dot(c1, n), d2 = glm::dot(c2, n);
      return (d0 >= -1e-6f && d1 >= -1e-6f && d2 >= -1e-6f) || (d0 <= 1e-6f && d1 <= 1e-6f && d2 <= 1e-6f);
    };
    return inTri(q.p[0], q.p[1], q.p[2]) || inTri(q.p[0], q.p[2], q.p[3]);
  };
  // the face a quad dresses: its frame cell behind `cell`, the face's plane
  auto baseOf = [](const SkinQuad& q) { const vec3 d(q.dir); return std::pair<vec3, vec3>{vec3(q.cell) + vec3(0.5f) - d * 0.5f, d}; };
  auto lift = [&](const SkinQuad& q, vec3 p) { auto [fc, d] = baseOf(q); return glm::dot(p - fc, d); };
  // (1) every glowing quad and every raised piece of trim lies on a frame face of its room: each point (a hair in from its
  // corners) over a frame cell's face with the room's air in front of it, at most a rib's depth out from it
  {
    int bad = 0, n = 0; std::string where;
    for (auto& q : Q) {
      if (q.dir == ivec3(0)) { bad++; continue; }
      const vec3 m = mid(q);
      const bool raised = lift(q, m) > 0.045f;
      if (!q.glow && !raised) continue;
      { const vec3 nq = normal(q); if (std::fabs(nq.x) < 0.99f && std::fabs(nq.y) < 0.99f && std::fabs(nq.z) < 0.99f) continue; }   // (a fillet or chamfer: on its crease)
      n++;
      bool ok = true;
      for (int k = 0; k < 4 && ok; k++) {
        const vec3 p = q.p[k] + (m - q.p[k]) * std::min(1.f, 0.05f / std::max(1e-4f, glm::length(m - q.p[k])));   // (a strip wrapping an outside corner reaches 0.042 past it)
        auto [fc, d] = baseOf(q);
        const vec3 toward = vec3(q.cell) + vec3(0.5f) - p;
        const vec3 pn = p + vec3(toward.x > 0 ? 1e-3f : -1e-3f, toward.y > 0 ? 1e-3f : -1e-3f, toward.z > 0 ? 1e-3f : -1e-3f);   // (off a cell boundary, toward its own cell)
        const float h = glm::dot(p - fc, d);
        const vec3 on = pn - d * glm::dot(pn - fc, d);
        const int behind = kindAt(ivec3(glm::floor(on - d * 0.01f))), front = kindAt(ivec3(glm::floor(on + d * 0.01f)));
        if (h < -0.002f || h > 0.36f || behind <= 0 || behind == SKIN_DOOR || front != SKIN_AIR) ok = false;
      }
      if (!ok && std::getenv("DQ_SKIN_DUMP")) { printf("  astray dir %d %d %d cell %d %d %d glow %d pic %d:", q.dir.x, q.dir.y, q.dir.z, q.cell.x, q.cell.y, q.cell.z, q.glow, q.pic); for (auto& pt : q.p) printf(" (%.3f %.3f %.3f)", pt.x, pt.y, pt.z); printf("\n"); }
      if (!ok) { bad++; if (where.size() < 160) { char b[96]; std::snprintf(b, sizeof b, " (%.2f %.2f %.2f%s)", m.x, m.y, m.z, q.glow ? " glow" : ""); where += b; } }
    }
    check(bad == 0, "every strip, bar and raised trim lies on a frame face of its room, within it (" + std::to_string(bad) + " of " + std::to_string(n) + " astray" + where + ")");
  }
  // (2) nothing glowing hangs in the air: right behind each strip or bar (a hair behind its middle and near each corner)
  // is a painted surface of the skin
  {
    std::unordered_map<long long, std::vector<const SkinQuad*>> byPlane;   // painted quads by their plane (axis, offset)
    auto planeKey = [](vec3 n, float off) { const int ax = std::fabs(n.x) > 0.99f ? 0 : std::fabs(n.y) > 0.99f ? 1 : std::fabs(n.z) > 0.99f ? 2 : 3; return ((long long)ax << 40) | (long long)(std::lround(off * 1000.f) & 0xFFFFFFFFFFll); };
    for (auto& q : Q) { if (q.glow) continue; const vec3 nq = normal(q); const int ax = std::fabs(nq.x) > 0.99f ? 0 : std::fabs(nq.y) > 0.99f ? 1 : std::fabs(nq.z) > 0.99f ? 2 : 3; if (ax == 3) continue; byPlane[planeKey(nq, q.p[0][ax])].push_back(&q); }
    int hanging = 0, n = 0; std::string where;
    for (auto& q : Q) {
      if (!q.glow) continue;
      const vec3 nq = normal(q), m = mid(q);
      const int ax = std::fabs(nq.x) > 0.99f ? 0 : std::fabs(nq.y) > 0.99f ? 1 : std::fabs(nq.z) > 0.99f ? 2 : 3;
      if (ax == 3) continue;
      n++;
      const vec3 out = vec3(q.dir);   // (the way off its face)
      bool sits = true;
      for (int k = -1; k < 4 && sits; k++) {
        const vec3 p = k < 0 ? m : q.p[k] + (m - q.p[k]) * 0.2f;
        bool found = false;
        for (int step = 1; step <= 30 && !found; step++) {   // (the surfaces under it, up to 0.03 behind)
          const float off = p[ax] - out[ax] * step * 0.001f;
          auto it = byPlane.find(planeKey(nq, off));
          if (it == byPlane.end()) continue;
          for (const SkinQuad* s2 : it->second) if (inQuad(*s2, vec3(off * (ax == 0), off * (ax == 1), off * (ax == 2)) + p * vec3(ax != 0, ax != 1, ax != 2), nq)) { found = true; break; }
        }
        sits = found;
      }
      if (!sits && std::getenv("DQ_SKIN_DUMP")) { printf("  hanging dir %d %d %d cell %d %d %d rgba %06x:", q.dir.x, q.dir.y, q.dir.z, q.cell.x, q.cell.y, q.cell.z, q.rgba); for (auto& pt : q.p) printf(" (%.3f %.3f %.3f)", pt.x, pt.y, pt.z); printf("\n"); }
      if (!sits) { hanging++; if (where.size() < 160) { char b[64]; std::snprintf(b, sizeof b, " (%.2f %.2f %.2f)", m.x, m.y, m.z); where += b; } }
    }
    check(n > 50 && hanging == 0, "every strip and bar sits on a surface, none hanging in the air (" + std::to_string(hanging) + " of " + std::to_string(n) + where + ")");
  }
  // (3) no two quads one over another in the same plane (they'd flicker), each a rectangle on its axis
  {
    struct R2 { float a0, a1, b0, b1; const SkinQuad* q; };
    std::unordered_map<long long, std::vector<R2>> planes;
    for (auto& q : Q) {
      const vec3 nq = normal(q);
      const int ax = std::fabs(nq.x) > 0.99f ? 0 : std::fabs(nq.y) > 0.99f ? 1 : std::fabs(nq.z) > 0.99f ? 2 : 3;
      if (ax == 3) continue;
      const int ua = ax == 0 ? 1 : 0, va = ax == 2 ? 1 : 2;
      R2 r{1e9f, -1e9f, 1e9f, -1e9f, &q};
      for (auto& pt : q.p) { r.a0 = std::min(r.a0, pt[ua]); r.a1 = std::max(r.a1, pt[ua]); r.b0 = std::min(r.b0, pt[va]); r.b1 = std::max(r.b1, pt[va]); }
      const long long key = ((long long)(ax * 2 + (nq[ax] > 0)) << 40) | (long long)(std::lround(q.p[0][ax] * 1000.f) & 0xFFFFFFFFFFll);
      planes[key].push_back(r);
    }
    int over = 0; std::string where;
    for (auto& [k, v] : planes) for (size_t i = 0; i < v.size(); i++) for (size_t j = i + 1; j < v.size(); j++) {
      const float w = std::min(v[i].a1, v[j].a1) - std::max(v[i].a0, v[j].a0), h = std::min(v[i].b1, v[j].b1) - std::max(v[i].b0, v[j].b0);
      if (w > 0.01f && h > 0.01f && std::getenv("DQ_SKIN_DUMP")) { const SkinQuad* A = v[i].q; const SkinQuad* Bq = v[j].q; printf("  over dir %d %d %d cell %d %d %d pic %d glow %d / dir %d %d %d cell %d %d %d pic %d glow %d at %.3f %.3f %.3f\n", A->dir.x, A->dir.y, A->dir.z, A->cell.x, A->cell.y, A->cell.z, A->pic, A->glow, Bq->dir.x, Bq->dir.y, Bq->dir.z, Bq->cell.x, Bq->cell.y, Bq->cell.z, Bq->pic, Bq->glow, mid(*A).x, mid(*A).y, mid(*A).z); }
      if (w > 0.01f && h > 0.01f) { over++; if (where.size() < 160) { const vec3 m = mid(*v[i].q); char b[64]; std::snprintf(b, sizeof b, " (%.2f %.2f %.2f)", m.x, m.y, m.z); where += b; } }
    }
    check(over == 0, "no two quads lie one over another in the same plane (" + std::to_string(over) + " pairs" + where + ")");
  }
  // (4) no raised piece left open: a rib, post, beam or plate standing out from its face has a side wherever it stands
  // clear of the wall beside it (its edge over open air, not against the next frame face it runs on to)
  {
    int open = 0, n = 0; std::string where;
    for (auto& q : Q) {
      if (q.glow) continue;
      const vec3 nq = normal(q), m = mid(q);
      const float h = lift(q, m);
      if (h < 0.1f || glm::dot(nq, vec3(q.dir)) < 0.99f) continue;   // (the front of a raised piece)
      n++;
      for (int e = 0; e < 4; e++) {
        const vec3 a = q.p[e], b = q.p[(e + 1) % 4], em = (a + b) * 0.5f;
        vec3 side = em - m; side -= vec3(q.dir) * glm::dot(side, vec3(q.dir));
        if (glm::length(side) < 1e-4f) continue;
        side = glm::normalize(side);
        const vec3 probe = em - vec3(q.dir) * (h * 0.5f) + side * 0.01f;   // (just past the side, half way down it)
        const int k2 = kindAt(ivec3(glm::floor(probe)));
        if (k2 != SKIN_AIR) continue;   // (against a solid: hidden)
        // covered: a quad facing out that way through this edge, or the piece runs on (another raised front beside it)
        bool covered = false;
        for (auto& s2 : Q) {
          if (&s2 == &q || s2.glow) continue;
          const vec3 n2 = normal(s2);
          const vec3 m2 = mid(s2);
          if (glm::dot(n2, side) > 0.99f && std::fabs(glm::dot(m2 - em, side)) < 0.003f && glm::distance(m2, probe - side * 0.01f) < 0.75f && inQuad(s2, probe - side * (0.01f + glm::dot(probe - side * 0.01f - s2.p[0], side)), n2)) { covered = true; break; }
          if (glm::dot(n2, nq) > 0.99f && std::fabs(glm::dot(m2 - m, nq)) < 0.003f && inQuad(s2, em + side * 0.01f, nq)) { covered = true; break; }
        }
        if (!covered && std::getenv("DQ_SKIN_DUMP")) printf("  open dir %d %d %d cell %d %d %d pic %d edge at %.3f %.3f %.3f side %.0f %.0f %.0f\n", q.dir.x, q.dir.y, q.dir.z, q.cell.x, q.cell.y, q.cell.z, q.pic, em.x, em.y, em.z, side.x, side.y, side.z);
        if (!covered) { open++; if (where.size() < 160) { char b2[64]; std::snprintf(b2, sizeof b2, " (%.2f %.2f %.2f)", em.x, em.y, em.z); where += b2; } }
      }
    }
    check(n > 20 && open == 0, "no raised trim left open at its sides (" + std::to_string(open) + " open edges of " + std::to_string(n) + " pieces" + where + ")");
  }
  // (5) every strip and runner runs whole: each end meets the next strip of its colour (on along the wall, or round a
  // corner), stops against a post's side, or ends at its face's end where nothing else lit is near (an opening, a window,
  // a corner with no strip across it); no strip ends in the middle of a panel
  {
    struct Rect { const SkinQuad* q; vec3 n, lo, hi; };
    std::vector<Rect> lit, sides;
    for (auto& q : Q) {
      const vec3 nq = normal(q);
      if (std::fabs(nq.x) < 0.99f && std::fabs(nq.y) < 0.99f && std::fabs(nq.z) < 0.99f) continue;
      Rect r{&q, nq, vec3(1e9f), vec3(-1e9f)};
      for (auto& pt : q.p) { r.lo = glm::min(r.lo, pt); r.hi = glm::max(r.hi, pt); }
      (q.glow ? lit : sides).push_back(r);
    }
    auto distTo = [](const Rect& r, vec3 p) { const vec3 c = glm::clamp(p, r.lo, r.hi); return glm::distance(c, p); };
    int loose = 0, n = 0; std::string where;
    for (const Rect& r : lit) {
      const SkinQuad& q = *r.q;
      const vec3 ext = r.hi - r.lo;
      // its long way: along the face (a strip), never up it (a rib's bar)
      const vec3 d(q.dir);
      int ax = -1; float best = 0;
      for (int i = 0; i < 3; i++) if (std::fabs(d[i]) < 0.5f && ext[i] > best) { best = ext[i]; ax = i; }
      if (ax < 0 || ax == 1 || best < 0.2f) continue;   // (up a rib, or a small light)
      float other = 0; for (int i = 0; i < 3; i++) if (i != ax && std::fabs(d[i]) < 0.5f) other = ext[i];
      if (other > 0.15f) continue;   // (not a strip: a lamp's lens, a screen)
      n++;
      const vec3 faceMid = vec3(q.cell) + vec3(0.5f) - d * 0.5f;
      for (int e = 0; e < 2; e++) {
        vec3 E = (r.lo + r.hi) * 0.5f; E[ax] = e ? r.hi[ax] : r.lo[ax];
        bool ok = false;
        for (const Rect& o : lit) if (o.q != r.q && o.q->rgba == q.rgba && distTo(o, E) < 0.004f) { ok = true; break; }   // (meets the next)
        if (!ok) for (const Rect& o : sides) {   // (stops against a post's side, facing back along the strip)
          if (std::fabs(o.n[ax]) < 0.99f) continue;
          if (std::fabs(o.lo[ax] - E[ax]) < 0.003f && distTo(o, E) < 0.01f) { ok = true; break; }
        }
        if (!ok) {   // (at its face's end, nothing else lit near)
          const float off = std::fabs(E[ax] - faceMid[ax]);
          bool near = false;
          for (const Rect& o : lit) if (o.q != r.q && distTo(o, E) < 0.12f && !(o.q->dir == q.dir && std::fabs((o.lo[ax] + o.hi[ax]) * 0.5f - E[ax]) > 0.004f && distTo(o, E) > 0.004f && std::fabs(o.n[ax]) < 0.5f && std::fabs(o.lo[1] - r.lo[1]) > 0.05f)) { near = true; break; }
          ok = off > 0.45f && off < 0.55f && !near;
        }
        if (!ok) { loose++; if (where.size() < 160) { char b[64]; std::snprintf(b, sizeof b, " (%.2f %.2f %.2f)", E.x, E.y, E.z); where += b; }
          if (std::getenv("DQ_SKIN_DUMP")) printf("  loose end dir %d %d %d cell %d %d %d rgba %06x at %.3f %.3f %.3f\n", q.dir.x, q.dir.y, q.dir.z, q.cell.x, q.cell.y, q.cell.z, q.rgba, E.x, E.y, E.z); }
      }
    }
    check(n > 30 && loose == 0, "every strip runs whole, each end meeting the next, a post, or its face's end (" + std::to_string(loose) + " loose ends of " + std::to_string(n) + " strips" + where + ")");
  }
}
