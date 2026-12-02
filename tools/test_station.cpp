// tools/test_station.cpp — the stations (sim/station_kind.h, assets/station_hull.h, gen/station_realm.cpp): each system's
// station picked from the variants by its seed (steady for a seed, spread over the shapes, rings and features across
// worlds); its outside wraps every room with a margin, its mouth's opening square with the tube's air; it's in budget and
// painted with real pictures; its place is real (over its world's landing ground, up its sky, steady from the land).
#include "assets/station_hull.h"
#include "sim/station_kind.h"
#include "sim/system_model.h"
#include "sim/level.h"
#include "gen/station_realm.h"
#include "gen/space_bodies.h"
#include "core/init.h"
#include "core/registry.h"
#include "render/skin_mesh.h"
#include "sim/rooms.h"
#include <map>
#include <cstdio>
#include <set>

using namespace dq;
static int passes = 0, fails = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }

int main(int argc, char** argv) {
  CoreOptions co; co.server = true; co.userDirOverride = "build/scratch/dq-test-station";
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) co.userDirOverride = argv[++i];
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }

  // ---- the variants
  {
    std::set<int> bodies, rings, tops, bottoms, tones, econ;
    std::set<std::string> names;
    bool steady = true;
    for (int s = 1; s <= 60; s++) {
      const StationKind* k = stationKind("waystation", s * 7919);
      const StationKind* again = stationKind("waystation", s * 7919);
      steady &= k == again && k && k->key == "waystation";
      if (!k) continue;
      bodies.insert(k->body); rings.insert(k->ring); tops.insert(k->top); bottoms.insert(k->bottom); tones.insert(k->tone);
      names.insert(k->variantName());
      steady &= !(k->top == ST_NONE && k->bottom == SBT_NONE);
    }
    check(steady, "a world's station is the same each time it's asked for, never a bare body");
    check(bodies.size() == SB_COUNT, "over many worlds every body shape turns up (" + std::to_string(bodies.size()) + ")");
    check(rings.size() == SR_COUNT && tops.size() == ST_COUNT && bottoms.size() == SBT_COUNT, "...every ring, every top and every underside");
    check(tones.size() == 3 && names.size() >= 30, "...in all three tones, " + std::to_string(names.size()) + " different stations of 60");
    setGalaxySeed(4242);
    std::set<std::string> far;
    int stations = 0;
    for (const StarSystem& st : starSystems()) if (st.station) {
      stations++;
      const StationKind* k = stationKind(st.stationKey(), 4242);
      check(k && k->systemKey == st.key && !k->world.empty() && k->world == st.worlds[0], st.stationKey() + ": " + (k ? k->variantName() : "none") + ", over " + (k ? k->world : "?"));
      if (k) { far.insert(k->variantName()); econ.insert(k->economy); }
      check(stationRealmOfKey(st.stationKey()) == REALM_FAR_STATION0 + st.index && stationKeyOfRealm(REALM_FAR_STATION0 + st.index) == st.stationKey(), st.stationKey() + ": its realm and key agree");
    }
    check(stations == 0 || (int)far.size() >= std::min(stations, 2), "the far stations differ from each other");
    check(stationKind("nowhere", 1) == nullptr && stationKeyOfRealm(REALM_SHIP).empty(), "no station for a key or realm that isn't one");
    const StationKind* home = stationKind("waystation", 4242);
    check(home && home->economy == EC_TRADING && home->conflict == 0, "the waystation is a calm trading post");
  }

  // ---- the outside wraps the rooms, the mouth lines up with the tube
  for (int s : {11, 23, 47, 91, 137, 211, 307, 401}) {
    const StationKind* k = stationKind("waystation", s);
    if (!k) continue;
    const hull::StationShape S = hull::stationShape(*k);
    bool wrapped = true; ivec3 bad(0);
    for (const StationBox& bx : stationRoomBoxes())   // (every corner of every room's cells; the tube's front stops at the mouth)
      for (int x : {bx.lo.x, bx.hi.x + 1}) for (int y : {bx.lo.y, bx.hi.y + 1}) for (int z : {bx.lo.z, bx.hi.z + 1}) {
        const vec3 p((float)x, (float)y, (float)std::max(z, ST_MOUTH_Z - 1));
        if (wrapped && !S.inside(p, z <= ST_MOUTH_Z - 1 ? 0.f : 1.f)) { wrapped = false; bad = ivec3(x, y, z); }
      }
    const std::string name = std::string("seed ") + std::to_string(s) + " (" + k->variantName() + ")";
    check(wrapped, name + ": every room inside the body, a block's margin and more" + (wrapped ? "" : " (out at " + std::to_string(bad.x) + " " + std::to_string(bad.y) + " " + std::to_string(bad.z) + ")"));
    const hull::Model* M = hull::stationHull(*k);
    check(M && hull::stationHull(*k) == M, name + ": its outside built once and kept");
    if (!M) continue;
    const size_t tris = M->triangles();
    check(tris >= 3000 && tris <= 16000, name + ": " + std::to_string(tris) + " triangles (3,000..16,000)");
    // the front face is cut at the mouth: nothing of the body in the tube's opening in front of the field
    const float D = (float)STATION_DECK_Y, zf = (float)ST_MOUTH_Z - 2;
    bool open = true, frame = false, shell = false, glow = false;
    for (const hull::Quad& q : M->quads) {
      const vec3 c = (q.p[0] + q.p[1] + q.p[2] + q.p[3]) * 0.25f;
      if (q.part == hull::P_SHELL) { shell = true; continue; }
      if (std::fabs(c.x) < ST_TUBE_HX - 1 && c.y > D + 1 && c.y < D + ST_TUBE_H - 1 && c.z > zf - 0.5f && c.z < (float)ST_MOUTH_Z && std::fabs(q.normal().z) > 0.9f) open = false;
      if (hull::matGlows(q.mat) && c.z < zf - 3 && std::fabs(c.x) < ST_TUBE_HX + 3 && std::fabs(c.x) > ST_TUBE_HX - 1) frame = true;
      if (hull::matGlows(q.mat)) glow = true;
    }
    check(open, name + ": the mouth's opening is clear in front of the tube's field");
    check(frame && glow, name + ": the mouth's frame is lit round its opening");
    check(shell, name + ": the tube's insides are there for afar");
    bool painted = true;
    for (const hull::Quad& q : M->quads) if (!hull::matGlows(q.mat) && (!hull::matTile(q.mat) || reg().tile(hull::matTile(q.mat)) < 0)) { painted = false; break; }
    check(painted, name + ": every plane not a light is painted with one of the hulls' pictures");
    // its lowest and highest reach: the features stand off it
    if (k->top != ST_NONE) check(M->hi.y > S.centre.y + 60, name + ": something stands on top (" + std::to_string((int)(M->hi.y - S.centre.y)) + " up)");
    if (k->ring != SR_NONE) {
      float wx = 0; while (wx < 400 && S.inside(S.centre + vec3(wx, 0, 0))) wx += 1;
      float wy = 0; while (wy < 400 && S.inside(S.centre + vec3(0, wy, 0))) wy += 1;
      check(M->hi.x - S.centre.x > std::max(wx, wy) + 25, name + ": its ring reaches out round it (" + std::to_string((int)(M->hi.x - S.centre.x)) + " out, the body " + std::to_string((int)std::max(wx, wy)) + ")");
    }
  }

  // ---- its place in the system
  {
    LevelInfo info; info.seed = 4242; info.day = 3; info.time = 4000;
    const StationKind* k = stationKind("waystation", 4242);
    glm::dvec3 a, b, c; glm::dmat3 F, M; double r = 0;
    const bool ok = k && stationPosition(*k, info, a, &F) && placeSkyFrame(info, "home", c, M, r);
    check(ok, "the waystation has a place in the home system");
    if (ok) {
      const double up = glm::length(a - c) / r;
      check(up > 1.1 && up < 1.3, "it keeps station over the home world, " + std::to_string(up).substr(0, 4) + " of its radii from its middle");
      const glm::dvec3 land = c + glm::transpose(M) * glm::dvec3(0, 1, 0) * r;
      const glm::dvec3 d = M * glm::normalize(a - land);
      check(d.y > 0.5, "from the landing ground it hangs high in the sky (up " + std::to_string(d.y).substr(0, 4) + ")");
      const double ang = 2 * std::atan(stationRadiusUnits(*k) / glm::length(a - land)) * 57.2958;
      check(ang > 1.5 && ang < 8, "and looks " + std::to_string(ang).substr(0, 4) + " degrees across from there");
      // an hour on, it's moved through the system with its world, yet hangs in the same spot of the land's sky
      LevelInfo later = info; later.time += 1000;
      glm::dvec3 a2, c2; glm::dmat3 M2; double r2;
      stationPosition(*k, later, a2) ; placeSkyFrame(later, "home", c2, M2, r2);
      const glm::dvec3 d2 = M2 * glm::normalize(a2 - (c2 + glm::transpose(M2) * glm::dvec3(0, 1, 0) * r2));
      check(glm::length(a2 - a) > 1e-6 && glm::length(d2 - d) < 1e-6, "it goes round with its world, still in the same spot of the land's sky");
      check(std::fabs(glm::determinant(F) - 1) < 1e-6, "its frame is square (its axes are its world's land's)");
    }
  }

  printf("\n%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
