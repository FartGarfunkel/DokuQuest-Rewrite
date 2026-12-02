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
#include "sim/station_dock.h"
#include "sim/station_traffic.h"
#include "sim/ship_workshop.h"
#include "gen/ship_realm.h"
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
    check(tris >= 3000 && tris <= 22000, name + ": " + std::to_string(tris) + " triangles (3,000..22,000)");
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

  // ---- the rooms (gen/station_realm.cpp)
  {
    const Registry& R = reg();
    const int D = STATION_DECK_Y;
    auto key = [&](int x, int y, int z) { const u16 b = stationPlanBlock(x, y, z); return b ? R.block(b).key : std::string(); };
    auto isA = [&](int x, int y, int z, const char* k) { return key(x, y, z) == k; };
    // what keeps the air in: a whole block (the frame, glass, the field, a lamp set in the ceiling, the pads), a door
    auto seals = [&](int x, int y, int z) {
      const u16 b = stationPlanBlock(x, y, z);
      if (!b) return false;
      const BlockDef& d = R.block(b);
      return d.has("door") || (int)d.render == 1 || (int)d.render == 2;
    };
    // the field closes the mouth across the tube's whole opening
    bool field = true;
    for (int y = D; y < D + ST_TUBE_H; y++) for (int x = -ST_TUBE_HX; x < ST_TUBE_HX; x++) field &= isA(x, y, ST_MOUTH_Z - 1, "sk_dock_field");
    check(field, "the docking field fills the mouth (" + std::to_string(2 * ST_TUBE_HX) + " x " + std::to_string(ST_TUBE_H) + ")");
    // sealed: a fill through the air from the hangar never gets out of the plan; it reaches the tube, the concourse, the
    // decks and the side rooms' corridors (the doors closed), and how big that hall is
    const ivec3 lo = stationLo() - ivec3(1), hi = stationHi() + ivec3(1);
    std::set<std::tuple<int, int, int>> seen; std::vector<ivec3> q{ivec3(0, D + 2, -20)};
    seen.insert({0, D + 2, -20});
    bool leak = false;
    for (size_t i = 0; i < q.size() && !leak && seen.size() < 600000; i++) {
      const ivec3 c = q[i];
      for (ivec3 d : {ivec3(1, 0, 0), ivec3(-1, 0, 0), ivec3(0, 1, 0), ivec3(0, -1, 0), ivec3(0, 0, 1), ivec3(0, 0, -1)}) {
        const ivec3 n = c + d;
        if (n.x < lo.x || n.y < lo.y || n.z < lo.z || n.x > hi.x || n.y > hi.y || n.z > hi.z) { leak = true; break; }
        if (seen.count({n.x, n.y, n.z}) || seals(n.x, n.y, n.z)) continue;
        seen.insert({n.x, n.y, n.z}); q.push_back(n);
      }
    }
    check(!leak, "the hangar, tube and concourse are sealed (the field, the frame, the doors shut)");
    check(seen.count({0, D + 2, ST_MOUTH_Z + 1}) && seen.count({0, D + 2, 30}) && seen.count({-ST_HANGAR_HX + 2, D + ST_DECK_UP + 1, -20}),
          "...one hall: the tube to the field, the concourse, the decks");
    check((int)seen.size() < ROOM_HALL_CELLS && (int)seen.size() < SKIN_HALL_CELLS, "the hall is " + std::to_string(seen.size()) + " cells: within what the air and the skin fill (" + std::to_string(ROOM_HALL_CELLS) + ")");
    // the services are all there
    std::map<std::string, std::vector<ivec3>> found;
    for (int y = D - 2; y <= D + ST_HANGAR_H; y++) for (int z = ST_MOUTH_Z - 2; z <= ST_CORE_Z1 + 2; z++) for (int x = -60; x <= 60; x++) {
      const std::string k = key(x, y, z);
      if (!k.empty()) found[k].push_back(ivec3(x, y, z));
    }
    for (const char* k : {"fuel_depot", "shipyard", "trade_terminal", "job_board", "med_bay", "fabricator", "suit_bench", "crafting_table", "teleporter_pad",
                          "sk_workshop_terminal", "sk_blueprint_terminal", "refinery", "fuel_tank", "sk_floodlight", "sk_pad_post", "sk_railing", "sk_stair", "sk_shop_counter"})
      check(found.count(k) > 0, std::string("the station has its ") + k + " (" + std::to_string(found.count(k) ? found[k].size() : 0) + ")");
    check(found.count("teleporter_pad") && found["teleporter_pad"][0] == ivec3(STATION_PAD_X, D, STATION_PAD_Z), "the arrival pad by the build pad, where its layout says");
    {   // the build pad: plates and hazard edges in the floor where its centre is
      const ivec3 c = stationPadCentre(STATION_BUILD_PAD);
      check(isA(c.x, D - 1, c.z, "sk_carbon_deck") && isA(c.x - ST_PAD_W / 2, D - 1, c.z, "sk_hazard_deck"), "the build pad set in the hangar's floor with its hazard edge");
    }
    // on foot from the arrival: every service within reach (two cells to stand in over something solid, a step up or down)
    auto passable = [&](int x, int y, int z) { const u16 b = stationPlanBlock(x, y, z); return !b || !R.tSolid[b] || R.block(b).has("door"); };
    auto standable = [&](int x, int y, int z) { return passable(x, y, z) && passable(x, y + 1, z) && !passable(x, y - 1, z); };
    const vec3 st = stationStand();
    const ivec3 s0((int)std::floor(st.x), D, (int)std::floor(st.z));
    check(standable(s0.x, s0.y, s0.z), "room to stand where you arrive");
    std::set<std::tuple<int, int, int>> reach; std::vector<ivec3> fr{s0}; reach.insert({s0.x, s0.y, s0.z});
    for (size_t i = 0; i < fr.size(); i++) {
      const ivec3 c = fr[i];
      for (ivec3 d : {ivec3(1, 0, 0), ivec3(-1, 0, 0), ivec3(0, 0, 1), ivec3(0, 0, -1)}) for (int dy : {0, 1, -1}) {
        const ivec3 n = c + d + ivec3(0, dy, 0);
        if (n.x < lo.x || n.z < lo.z || n.x > hi.x || n.z > hi.z || reach.count({n.x, n.y, n.z}) || !standable(n.x, n.y, n.z)) continue;
        if (dy == 1 && !passable(c.x, c.y + 2, c.z)) continue;   // (head room for the step up)
        reach.insert({n.x, n.y, n.z}); fr.push_back(n); break;
      }
    }
    auto within = [&](ivec3 p) {
      for (auto& [x, y, z] : reach) if (glm::distance(vec3(x + 0.5f, y + 1.62f, z + 0.5f), vec3(p) + vec3(0.5f)) < 4.2f) return true;
      return false;
    };
    for (const char* k : {"fuel_depot", "shipyard", "trade_terminal", "job_board", "med_bay", "fabricator", "suit_bench", "crafting_table", "sk_workshop_terminal", "sk_blueprint_terminal"}) {
      int ok = 0, n = 0;
      if (found.count(k)) for (const ivec3& p : found[k]) { n++; if (within(p)) ok++; }
      check(n > 0 && ok == n, std::string("every ") + k + " is in reach on foot from where you arrive (" + std::to_string(ok) + " of " + std::to_string(n) + ")");
    }
    check(reach.count({-ST_HANGAR_HX + 2, D + ST_DECK_UP, -20}) && reach.count({ST_HANGAR_HX - 3, D + ST_DECK_UP, -20}), "both decks reached by the stairs");
  }

  // ---- the way in (sim/station_dock.h): from far out on the axis, through the mouth and the tube, onto the build pad
  {
    const DockPose a = dockPath(0, STATION_BUILD_PAD), z = dockPath(1, STATION_BUILD_PAD);
    ShipBuildSite site; stationBuildSite("waystation", site);
    check(a.origin.z < ST_MOUTH_Z - 1000 && std::fabs(a.origin.x) < 40, "the way in starts far out along the station's axis (in its lane), in front of the mouth");
    check(glm::distance(z.origin, site.shipOrigin) < 0.01f && std::fabs(z.yaw - site.yaw) < 0.01f, "...and ends settled on the build pad, where the workshop works on it");
    bool clear = true; float worst = 1e9f;
    for (int i = 0; i <= 400; i++) {
      const DockPose p = dockPath(i / 400.f, STATION_BUILD_PAD);
      const vec3 deck = p.origin + vec3(0, SHIP_DECK_Y, 0);
      if (deck.z < ST_MOUTH_Z - 2) continue;   // (still outside)
      // inside: the ship's deck in the tube's air or the hangar's, its keel over the floor and its roof under the ceiling
      const bool tube = deck.z <= ST_TUBE_Z1 + 1 && std::fabs(deck.x) < ST_TUBE_HX - 4;
      const bool hang = deck.z >= ST_HANGAR_Z0 - 1 && deck.z <= ST_HANGAR_Z1 && std::fabs(deck.x) < ST_HANGAR_HX - ST_DECK_W;
      const bool high = deck.y - 3 >= STATION_DECK_Y - 0.01f && deck.y + 6 <= STATION_DECK_Y + ST_HANGAR_H;
      if (!(tube || hang) || !high) { clear = false; worst = deck.z; }
    }
    check(clear, "inside, the ship stays in the tube's and the hangar's air, clear of the floor, the ceiling and the decks" + (clear ? std::string() : " (out at z " + std::to_string(worst) + ")"));
    LevelInfo li; li.seed = 1;
    std::string st; DockPose p;
    li.data = json{{"ship", {{"orbit", "home"}}}};
    check(!shipStationPose(li, st, p), "in orbit over a world: no station pose");
    li.data = json{{"ship", {{"orbit", "home"}, {"travel", {{"to", "waystation"}, {"t", 1.0}, {"cruise", 60.0}}}}}};
    check(!shipStationPose(li, st, p), "early in a long trip to the station: still far off");
    li.data = json{{"ship", {{"orbit", "home"}, {"travel", {{"to", "waystation"}, {"t", 55.0}, {"cruise", 60.0}}}}}};
    check(shipStationPose(li, st, p) && st == "waystation" && p.origin.z < ST_MOUTH_Z, "the trip's last seconds: on the way in, out in front of the mouth");
    li.data = json{{"ship", {{"orbit", "waystation"}}}};
    check(shipStationPose(li, st, p) && glm::distance(p.origin, site.shipOrigin) < 0.01f, "docked: on the build pad");
    li.data = json{{"ship", {{"orbit", "waystation"}, {"travel", {{"to", "home"}, {"t", 8.0}, {"cruise", 8.0}}}}}};
    check(shipStationPose(li, st, p) && p.origin.z < (float)ST_TUBE_Z1 && std::fabs(p.yaw) < 0.01f, "leaving: out through the tube, its bow to the mouth");
  }

  // ---- the traffic (sim/station_traffic.h): ships coming and going at the other pads, on the way in and out
  {
    LevelInfo li; li.seed = 77; li.day = 2;
    bool buildFree = true, onePerPad = true, clear = true, lanes = true;
    std::set<std::pair<int, int>> phases; std::set<std::string> looks;
    int samples = 0, ships = 0;
    for (int s = 0; s < (int)(TRAFFIC_ROUND * 3); s++) {
      li.data["stationClock"] = (double)s;
      const auto T = stationTraffic(li, "waystation");
      std::set<int> pads;
      samples++; ships += (int)T.size();
      for (const TrafficShip& t : T) {
        buildFree &= t.pad != STATION_BUILD_PAD;
        onePerPad &= pads.insert(t.pad).second;
        phases.insert({t.pad, (int)t.phase});
        looks.insert(t.design + "#" + std::to_string(t.seed));
        const vec3 deck = t.pose.origin + vec3(0, SHIP_DECK_Y, 0);
        if (deck.z >= ST_MOUTH_Z - 2) {
          const bool tube = deck.z <= ST_TUBE_Z1 + 1 && std::fabs(deck.x) < ST_TUBE_HX - 4;
          const bool hang = deck.z >= ST_HANGAR_Z0 - 1 && deck.z <= ST_HANGAR_Z1 && std::fabs(deck.x) < ST_HANGAR_HX - ST_DECK_W;
          clear &= (tube || hang) && deck.y - 3 >= STATION_DECK_Y - 0.01f;
        }
      }
      for (size_t i = 0; i < T.size(); i++) for (size_t j = i + 1; j < T.size(); j++) {   // (two in the tube at once: apart, or in their own lanes)
        const vec3 a = T[i].pose.origin, b = T[j].pose.origin;
        if (a.z < ST_TUBE_Z1 && b.z < ST_TUBE_Z1 && a.z > ST_MOUTH_Z - 300 && b.z > ST_MOUTH_Z - 300 && glm::distance(a, b) < 14.f) lanes = false;
      }
    }
    check(buildFree, "the traffic never takes the build pad (it's your ship's)");
    check(onePerPad, "one ship a pad at a time");
    check(phases.size() == 9, "every other pad sees ships come in, sit and leave (" + std::to_string(phases.size()) + " of 9)");
    check(clear, "inside, every ship stays in the tube's and hangar's air");
    check(lanes, "ships meeting in the tube pass in their own lanes");
    check(looks.size() >= 3, "they differ (" + std::to_string(looks.size()) + " looks over three rounds)");
    check(ships > samples / 2, "the hangar's busy: " + std::to_string(ships * 100 / std::max(1, samples)) + " ships a hundred moments");
    li.data["stationClock"] = 40.0; const auto A = stationTraffic(li, "waystation"); const auto B = stationTraffic(li, "waystation");
    check(A.size() == B.size() && (A.empty() || glm::distance(A[0].pose.origin, B[0].pose.origin) < 1e-4f), "the same moment, the same ships in the same places (for everyone)");
  }

  printf("\n%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
