// tools/test_settlements.cpp — settlements on the rolled worlds (gen/settlements.h, sim/settlements.h,
// tools/port/settlements.py), over many rolled worlds of several world seeds:
//   where: no dead world lived on, most living ones; the first settlement a few minutes' walk from the landing ground on
//     most lived-on worlds; its people one of its kind of world's; the same world the same settlements, another seed others;
//   the plan: every kind of building its size wants (a village: tavern, hall, workshop, storehouse, shrine or crypt,
//     alchemist's or mage's room), no two buildings on each other, every doorway open with room inside it, a roof over
//     every building, its people's walls; every resident a bed, every home a bed, a seat at a table and a light (the
//     housing rule); the rooms as full as the references' (pieces to a floor cell); every worker a place to work;
//   in the land: the plaza paved at its ground, the well on it, a doorway clear, the land level under it;
//   the folk (sim): their day (asleep at night in their beds, at work by day, the tavern at dusk), the quests (every kind
//     taken and finished with only what the world gives: no quest that can't be done), the trade lines' prices, standing,
//     and the save: taken quests and standing kept through a save and a load.
// Run: build/test_settlements [--worlds N] (exit code = failures)
#include "gen/settlements.h"
#include "gen/far_life.h"
#include "gen/space_bodies.h"
#include "gen/generator.h"
#include "gen/galaxy.h"
#include "gen/planet_record.h"
#include "core/init.h"
#include "core/registry.h"
#include "common/fs.h"
#include "common/noise.h"
#include "common/seeds.h"
#include "world/chunk.h"
#include "world/dims.h"
#include "world/dirs.h"
#include "world/light.h"
#include "render/room_light.h"
#include "render/frame.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <string>

using namespace dq;
static int passes = 0, fails = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }

void settleSimTests(int& passes, int& fails);   // (the folk's half: tools/test_settlements_sim.cpp)

static i32 genSeed(i32 seed, const std::string& key) { const BodyCard* b = bodyCard(key); return (i32)((u32)seed + (u32)(b ? b->realm : 0) * 1013u); }

struct Found { i32 seed; std::string key, biome; int life; SettleSite s; int padX, padZ; };

static std::unique_ptr<WorldGen> genOf(i32 seed, const std::string& key) {
  WorldGenOptions o; o.seed = genSeed(seed, key); o.extra = json{{"body", key}}; o.worldType = "planet";
  return std::make_unique<WorldGen>(o);
}

int main(int argc, char** argv) {
  std::string ud = (fs::temp_directory_path() / "dq-test-settlements").string();
  int nWorlds = 40;
  for (int i = 1; i < argc; i++) { const std::string a = argv[i]; if (a == "--userdir" && i + 1 < argc) ud = argv[++i]; else if (a == "--worlds" && i + 1 < argc) nWorlds = std::atoi(argv[++i]); }
  std::error_code ec; fs::remove_all(ud, ec);
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  const Registry& R = reg();
  const json& T = settleTable();
  check(!T.empty() && T.value("cultures", json::object()).size() == 13, "the settlements table: a way of building for each of the thirteen peoples");
  for (int i = 1; i + 1 < argc; i++) if (std::string(argv[i]) == "--list") {   // (a world seed's settlements, for playtests and sheets)
    const i32 seed = seedFromString(argv[i + 1]);
    setGalaxySeed(seed); setFarLifeSeed(seed);
    for (const StarSystem& S : starSystems()) for (const std::string& k : S.worlds) {
      const PlanetRecord* P = planetRecord(k, seed);
      if (!P || !P->land.contains("settlements") || !P->land["settlements"].value("inhabited", false)) continue;
      auto gen = genOf(seed, k);
      DimGenerator* g = gen->forDim(DIM_OVERWORLD);
      int px = 0, pz = 0; g->landingSpot(px, pz);
      std::vector<SettleSite> v; g->settlesIn(px - 1000, pz - 1000, px + 1000, pz + 1000, v);
      printf("%s %s life %d air %s main %s pad %d,%d:", k.c_str(), P->biome.c_str(), P->lifeLevel, P->card.value("air", std::string("?")).c_str(), P->land["settlements"].value("main", std::string()).c_str(), px, pz);
      for (const SettleSite& s : v) { auto p = settlePlan(s); printf(" [%s %s %s at %d,%d,%d %s]", s.size.c_str(), s.people.c_str(), p ? p->name.c_str() : "?", s.x, s.F, s.z, s.order == 0 ? "first" : ""); }
      printf("\n");
    }
    return 0;
  }

  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--flat") {   // (how flat the land runs round the landing grounds: tuning)
    const i32 seed = seedFromString("hello");
    setGalaxySeed(seed); setFarLifeSeed(seed);
    int nw = 0;
    for (const StarSystem& S : starSystems()) for (const std::string& k : S.worlds) {
      const PlanetRecord* P = planetRecord(k, seed);
      if (!P || !P->land.contains("settlements") || !P->land["settlements"].value("inhabited", false) || nw++ > 14) continue;
      auto gen = genOf(seed, k); DimGenerator* g = gen->forDim(DIM_OVERWORLD);
      int px = 0, pz = 0; g->landingSpot(px, pz);
      std::vector<int> best(3, 999); int water = 0;
      for (int t = 0; t < 120; t++) {
        const double a = t * 2.39996, d = 230 + (t % 12) * 18;
        const int x = px + (int)(std::cos(a) * d), z = pz + (int)(std::sin(a) * d);
        int ri = 0;
        for (int r : {22, 30, 40}) {
          int lo = 9999, hi = -9999; bool wet = false;
          for (double rr : {0.0, r * 0.35, r * 0.7, (double)r}) for (int q = 0; q < (rr == 0 ? 1 : 12); q++) {
            ColumnSample cs; g->sample(x + (int)std::lround(std::cos(q * 0.5236) * rr), z + (int)std::lround(std::sin(q * 0.5236) * rr), cs);
            if (cs.water >= 0 || cs.floatBottom >= 0) wet = true;
            lo = std::min(lo, (int)cs.height); hi = std::max(hi, (int)cs.height);
          }
          if (wet) { water++; break; }
          best[(size_t)ri] = std::min(best[(size_t)ri], hi - lo); ri++;
        }
      }
      printf("%s %s %s: flattest range r22 %d r30 %d r40 %d (wet tries %d)\n", k.c_str(), P->biome.c_str(), P->terrain.c_str(), best[0], best[1], best[2], water);
    }
    return 0;
  }
  // ---- where: lived on by life level; the first settlement near the landing ground ----
  std::vector<Found> found;
  int byLife[4] = {}, livedBy[4] = {}, firstNear = 0, lived = 0, peopleOk = 0, peopleN = 0;
  std::map<std::string, int> sizes, peoples;
  const std::vector<i32> seeds = {seedFromString("hello"), seedFromString("settle-a"), seedFromString("settle-b"), seedFromString("orbit-7")};
  int scanned = 0;
  for (i32 seed : seeds) {
    setGalaxySeed(seed); setFarLifeSeed(seed);
    for (const StarSystem& S : starSystems()) for (const std::string& k : S.worlds) {
      const PlanetRecord* P = planetRecord(k, seed);
      if (!P || P->source != "rolled" || !P->land.contains("settlements")) continue;
      const json& sp = P->land["settlements"];
      const int L = std::clamp(P->lifeLevel, 0, 3);
      byLife[L]++;
      if (!sp.value("inhabited", false)) continue;
      livedBy[L]++;
      if (scanned >= nWorlds) continue;
      scanned++; lived++;
      auto gen = genOf(seed, k);
      DimGenerator* g = gen->forDim(DIM_OVERWORLD);
      int px = 0, pz = 0; g->landingSpot(px, pz);
      std::vector<SettleSite> v; g->settlesIn(px - 600, pz - 600, px + 600, pz + 600, v);
      bool near = false;
      for (const SettleSite& s : v) {
        const double d = std::hypot((double)(s.x - px), (double)(s.z - pz));
        if (s.order == 0 && d >= 150 && d <= 470) near = true;
        found.push_back({seed, k, P->biome, L, s, px, pz});
        sizes[s.size]++; peoples[s.people]++;
        peopleN++;
        const json bp = T["biomePeoples"].value(P->biome, json::object());
        if (bp.contains(s.people) || s.people == sp.value("main", std::string()) || T["cultures"].contains(s.people)) peopleOk++;
      }
      firstNear += near ? 1 : 0;
    }
  }
  printf("     worlds by life level (lived on / all): dead %d/%d, low %d/%d, mid %d/%d, full %d/%d; %zu settlements on %d worlds scanned\n",
         livedBy[0], byLife[0], livedBy[1], byLife[1], livedBy[2], byLife[2], livedBy[3], byLife[3], found.size(), lived);
  printf("     sizes:"); for (auto& [k, n] : sizes) printf(" %s=%d", k.c_str(), n); printf("; peoples:"); for (auto& [k, n] : peoples) printf(" %s=%d", k.c_str(), n); printf("\n");
  check(byLife[0] > 0 && livedBy[0] == 0, "no dead world is lived on (" + std::to_string(byLife[0]) + " dead worlds)");
  check(byLife[3] > 0 && livedBy[3] * 10 >= byLife[3] * 7, "most worlds full of life are lived on (" + std::to_string(livedBy[3]) + "/" + std::to_string(byLife[3]) + ")");
  check(lived > 0 && firstNear * 4 >= lived * 3, "the first settlement a few minutes' walk from where you come down on most lived-on worlds (" + std::to_string(firstNear) + "/" + std::to_string(lived) + ")");
  check(peopleN > 0 && peopleOk == peopleN, "every settlement's people is one of the creator's");
  check(peoples.size() >= 6, "many peoples' settlements among them (" + std::to_string(peoples.size()) + ")");
  check(sizes.count("hamlet") && sizes.count("village"), "hamlets and villages both");

  // ---- the same world, the same settlements; another seed, others ----
  if (!found.empty()) {
    const Found& f = found[0];
    setGalaxySeed(f.seed); setFarLifeSeed(f.seed);
    auto g1 = genOf(f.seed, f.key), g2 = genOf(f.seed, f.key);
    std::vector<SettleSite> a, b;
    g1->forDim(DIM_OVERWORLD)->settlesIn(f.padX - 600, f.padZ - 600, f.padX + 600, f.padZ + 600, a);
    g2->forDim(DIM_OVERWORLD)->settlesIn(f.padX - 600, f.padZ - 600, f.padX + 600, f.padZ + 600, b);
    bool same = a.size() == b.size();
    for (size_t i = 0; same && i < a.size(); i++) same = a[i].x == b[i].x && a[i].z == b[i].z && a[i].F == b[i].F && a[i].size == b[i].size && a[i].people == b[i].people;
    check(same && !a.empty(), "the same world places the same settlements (" + std::to_string(a.size()) + ")");
    // the chunks round its plaza made twice the same
    const SettleSite& s = a.empty() ? f.s : a[0];
    u64 h1 = 0, h2 = 0;
    for (int pass = 0; pass < 2; pass++) {
      auto g = genOf(f.seed, f.key);
      u64& h = pass ? h2 : h1;
      for (int cz = (s.z >> 4) - 1; cz <= (s.z >> 4) + 1; cz++) for (int cx = (s.x >> 4) - 1; cx <= (s.x >> 4) + 1; cx++) {
        Chunk c(DIM_OVERWORLD, cx, cz); g->forDim(DIM_OVERWORLD)->generate(c);
        for (int y = 0; y < 256; y++) for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) h = seeds::mix64(h ^ ((u64)c.get(x, y, z) << 8) ^ c.getMeta(x, y, z));
      }
    }
    check(h1 == h2, "a settlement's chunks come out the same each time they're made");
    // another world seed: other places
    std::set<std::string> ids;
    for (const Found& q : found) if (q.seed == seeds[0]) ids.insert(q.key + "@" + settleId(q.s));
    int same2 = 0;
    for (const Found& q : found) if (q.seed != seeds[0] && ids.count(q.key + "@" + settleId(q.s))) same2++;
    check(same2 == 0, "another world seed, other settlements");
  }

  // ---- the plans ----
  int plans = 0, reqOk = 0, overlapBad = 0, doorBad = 0, roofBad = 0, wallBad = 0, bedBad = 0, homeBad = 0, workBad = 0, sparse = 0, dark = 0;
  // the rooms' small things (tools/port/interiors.py, gen/settlements.cpp dress): how many, their triangles, never in the way
  int sameTwice = 0, cutOff = 0, overBudget = 0, galleries = 0, galleryBad = 0, galleryWanted = 0;
  std::map<std::string, std::pair<int, int>> clutterBy;   // kind -> small things, floor cells
  long maxRoomTris = 0;
  std::map<std::string, int> propBudget;
  {
    const json PI = readJson(dataDir() / "space" / "props_interior.json").value_or(json::object());
    const json props = PI.value("props", json::object());
    for (auto& [k, v] : props.items()) propBudget[k] = v.value("budget", 0);
  }
  std::string why;
  std::map<std::string, std::pair<int, int>> density;   // kind -> pieces, cells
  const BlockId AIRB = 0;
  for (const Found& f : found) {
    auto P = settlePlan(f.s);
    if (!P) { why += " [no plan " + f.key + " " + settleId(f.s) + "]"; continue; }
    plans++;
    const json& C = T["cultures"][P->people];
    // what it wants
    std::set<std::string> want;
    for (const json& k : T["numbers"]["sizes"][P->size]["kinds"]) {
      std::string q = k.get<std::string>();
      if (q == "holy") q = C.value("holy", std::string()); else if (q == "lore") q = C.value("lore", std::string());
      want.insert(q);
    }
    std::set<std::string> have;
    for (const SettleBld& b : P->blds) have.insert(b.kind);
    bool all = true;
    for (const std::string& k : want) if (!have.count(k)) { all = false; why += " [" + P->id + " lacks " + k + "]"; }
    reqOk += all ? 1 : 0;
    // the cells as they end (last over first)
    std::map<std::tuple<int, int, int>, std::pair<BlockId, u8>> V;
    for (const SettleCell& c : P->cells) V[{c.x, c.y, c.z}] = {c.id, c.meta};
    auto at = [&](int x, int y, int z) -> BlockId { auto it = V.find({x, y, z}); return it == V.end() ? AIRB : it->second.first; };
    const BlockId wall = R.blockId(C.value("wall", std::string()));
    for (size_t i = 0; i < P->blds.size(); i++) {
      const SettleBld& b = P->blds[i];
      for (size_t j = i + 1; j < P->blds.size(); j++) {
        const SettleBld& o = P->blds[j];
        if (!(b.x1 < o.x0 || o.x1 < b.x0 || b.z1 < o.z0 || o.z1 < b.z0)) { overlapBad++; why += " [" + P->id + " " + b.kind + " on " + o.kind + "]"; }
      }
      // its doorway open, two high; the cell inside it and the one outside walkable
      const ivec3 d = b.doorAt;
      const ivec2 in = ivec2(d.x, d.z) - ivec2(DIRX[b.door], DIRZ[b.door]), out = ivec2(d.x, d.z) + ivec2(DIRX[b.door], DIRZ[b.door]);
      auto clear = [&](int x, int y, int z) { const BlockId q = at(x, y, z); return q == AIRB || !R.tSolid[q]; };
      if (!clear(d.x, d.y, d.z) || !clear(d.x, d.y + 1, d.z) || !clear(in.x, d.y, in.y) || !clear(in.x, d.y + 1, in.y) || !clear(out.x, d.y, out.y) || !clear(out.x, d.y + 1, out.y)) {
        doorBad++; why += " [" + P->id + " " + b.kind + " doorway blocked]";
      }
      // a roof over every column of it
      for (int x = b.x0; x <= b.x1; x++) for (int z = b.z0; z <= b.z1; z++) {
        bool roofed = false;
        for (int y = P->F + b.h; y <= P->F + b.h + 14 && !roofed; y++) { const BlockId q = at(x, y, z); roofed = q && R.block(q).has("settleRoof"); }
        if (!roofed) { roofBad++; break; }
      }
      // its people's walls
      int wallN = 0;
      for (int x = b.x0; x <= b.x1; x++) wallN += at(x, P->F + 1, b.z0) == wall;
      if (wallN == 0 && b.x1 - b.x0 > 2) { wallBad++; why += " [" + P->id + " " + b.kind + " not in " + C.value("wall", std::string()) + "]"; }
      // its pieces: how full, how lit
      int pieces = 0, lights = 0, cells = 0;
      for (int x = b.x0 + 1; x < b.x1; x++) for (int z = b.z0 + 1; z < b.z1; z++) {
        cells++;
        for (int y = P->F + 1; y <= P->F + b.h; y++) {
          const BlockId q = at(x, y, z);
          if (q && R.tLight[q] > 0) lights++;   // (a people's own lamp may be another set's)
          if (!q || !R.block(q).has("settleProp")) continue;
          if (R.block(q).key.rfind("sv_rug", 0) != 0) pieces++;
        }
      }
      auto& dn = density[b.kind]; dn.first += pieces; dn.second += cells;
      {   // its small things: how many a floor cell, their triangles together
        int small = 0; long tris = 0;
        for (int x = b.x0 + 1; x < b.x1; x++) for (int z = b.z0 + 1; z < b.z1; z++) for (int y = P->F + 1; y <= P->F + b.h; y++) {
          const BlockId q = at(x, y, z);
          if (!q || !R.block(q).has("interiorClutter")) continue;
          small++; tris += propBudget.count(R.block(q).key) ? propBudget[R.block(q).key] : 2000;
        }
        auto& cb = clutterBy[b.kind]; cb.first += small; cb.second += cells;
        maxRoomTris = std::max(maxRoomTris, tris);
        if (tris > 90000) { overBudget++; why += " [" + P->id + " " + b.kind + " " + std::to_string(tris) + " tris of small things]"; }
      }
      {   // never in the way: from the door, every floor cell reached without the small things is reached with them (but their own)
        const ivec2 dIn = ivec2(b.doorAt.x, b.doorAt.z) - ivec2(DIRX[b.door], DIRZ[b.door]);
        auto walk = [&](bool withClutter) {
          std::set<std::pair<int, int>> seen;
          auto ok = [&](int x, int z) {
            if (x <= b.x0 || x >= b.x1 || z <= b.z0 || z >= b.z1) return false;
            for (int y : {P->F + 1, P->F + 2}) { const BlockId q = at(x, y, z); if (!q || !R.tSolid[q] || R.block(q).has("hungPiece")) continue; if (!withClutter && R.block(q).has("interiorClutter")) continue; return false; }
            return true;
          };
          if (!ok(dIn.x, dIn.y)) return seen;
          std::vector<ivec2> st = {dIn}; seen.insert({dIn.x, dIn.y});
          while (!st.empty()) { const ivec2 c = st.back(); st.pop_back(); for (int d = 0; d < 4; d++) { const ivec2 n = c + ivec2(DIRX[d], DIRZ[d]); if (seen.count({n.x, n.y}) || !ok(n.x, n.y)) continue; seen.insert({n.x, n.y}); st.push_back(n); } }
          return seen;
        };
        const auto without = walk(false), with = walk(true);
        for (const auto& c : without) {
          if (with.count(c)) continue;
          bool own = false;
          for (int y : {P->F + 1, P->F + 2}) { const BlockId q = at(c.first, y, c.second); own |= q && R.block(q).has("interiorClutter"); }
          if (!own) { cutOff++; why += " [" + P->id + " " + b.kind + " cell cut off by the small things]"; break; }
        }
      }
      // a gallery where the room is a tavern or a hall: three steps up along a side wall to a deck, room over each step
      if (interiorTable().contains("galleries") && interiorTable()["galleries"].contains(b.kind)) galleryWanted++;
      if (b.h >= 6) {
        galleries++;
        std::vector<ivec3> st;
        for (int x = b.x0 + 1; x < b.x1; x++) for (int z = b.z0 + 1; z < b.z1; z++) for (int y = P->F + 1; y <= P->F + 3; y++) { const BlockId q = at(x, y, z); if (q && R.tShape[q] == ShapeKind::Stairs) st.push_back(ivec3(x, y, z)); }
        bool ok = st.size() == 3;
        std::sort(st.begin(), st.end(), [](const ivec3& a, const ivec3& c) { return a.y < c.y; });
        for (size_t k = 0; ok && k < st.size(); k++) {
          ok = st[k].y == P->F + 1 + (int)k && (k == 0 || std::abs(st[k].x - st[k - 1].x) + std::abs(st[k].z - st[k - 1].z) == 1);
          for (int y = st[k].y + 1; ok && y <= st[k].y + 2; y++) { const BlockId q = at(st[k].x, y, st[k].z); ok = !q || !R.tSolid[q]; }
        }
        if (ok) {   // the deck beyond the top step, and room to stand on it
          const ivec3 top = st[2], step = top - st[1];
          const BlockId d = at(top.x + step.x, P->F + 3, top.z + step.z);
          ok = d && R.tSolid[d];
          for (int y = P->F + 4; ok && y <= P->F + 5; y++) { const BlockId q = at(top.x + step.x, y, top.z + step.z); ok = !q || !R.tSolid[q] || R.block(q).key.rfind("iv_rail", 0) == 0; }
        }
        if (!ok) { galleryBad++; why += " [" + P->id + " " + b.kind + " gallery's stair or deck wrong]"; }
      }
      const double per = (double)pieces / std::max(1, cells);
      if (per < (b.kind.rfind("house", 0) == 0 ? 0.3 : 0.38)) { sparse++; why += " [" + P->id + " " + b.kind + " sparse " + std::to_string(per).substr(0, 4) + "]"; }
      if (lights < (b.kind.rfind("house", 0) == 0 ? 1 : 2)) { dark++; why += " [" + P->id + " " + b.kind + " dark]"; }
      // the housing rule: a home has a bed, a seat at its table, a light
      const bool home = b.kind.rfind("house", 0) == 0 || b.kind.rfind("hall", 0) == 0;
      if (home) {
        const bool bed = P->spotOf("bed", (int)i) >= 0, seat = P->spotOf("seat", (int)i) >= 0;
        if (!bed || !seat || lights < 1) { homeBad++; why += " [" + P->id + " " + b.kind + " not a home]"; }
      }
      if (!b.worker.empty() && b.work < 0) { workBad++; why += " [" + P->id + " " + b.kind + " no work spot]"; }
    }
    for (const SettleFolk& fk : P->folk) {
      if (fk.role == "guard") { if (fk.work < 0) workBad++; continue; }
      if (fk.bed < 0) { bedBad++; why += " [" + P->id + " " + fk.role + " has no bed]"; }
      if (fk.role != "folk" && fk.work < 0) { workBad++; why += " [" + P->id + " " + fk.role + " has nowhere to work]"; }
    }
  }
  printf("     room fullness (pieces a floor cell):"); for (auto& [k, v] : density) printf(" %s %.2f", k.c_str(), (double)v.first / std::max(1, v.second)); printf("\n");
  if (!why.empty()) printf("     %s\n", why.substr(0, 1500).c_str());
  check(plans > 0 && plans == (int)found.size(), "every settlement has its plan (" + std::to_string(plans) + ")");
  check(plans > 0 && reqOk == plans, "every settlement has every kind of building its size wants (" + std::to_string(reqOk) + "/" + std::to_string(plans) + ")");
  check(overlapBad == 0, "no building stands on another");
  check(doorBad == 0, "every doorway open, two high, with room inside it and out (" + std::to_string(doorBad) + " blocked)");
  check(roofBad == 0, "a roof over every building, every column of it (" + std::to_string(roofBad) + " not)");
  check(wallBad == 0, "every building in its people's walls");
  check(bedBad == 0, "everyone who lives there has a bed");
  check(homeBad == 0, "every home a bed, a seat at its table and a light");
  check(workBad == 0, "every worker a place to work, every guard a post");
  check(sparse == 0, "every room as full as the references' (pieces a floor cell: houses 0.3, the rest 0.38)");
  check(dark == 0, "every room lit (two lights at least; a house one)");
  {
    printf("     small things a floor cell:"); double minRest = 9;
    for (auto& [k, v] : clutterBy) { const double per = (double)v.first / std::max(1, v.second); printf(" %s %.2f", k.c_str(), per); if (k.rfind("house", 0) != 0) minRest = std::min(minRest, per); }
    printf("; the most triangles of small things in a room %ld; galleries %d of %d taverns and halls\n", maxRoomTris, galleries, galleryWanted);
    check(minRest >= 0.2 && minRest < 9, "every room dressed with its small things (on its tables and shelves, along its walls: " + std::to_string(minRest).substr(0, 4) + " a floor cell at the least)");
    check(overBudget == 0, "the small things within a room's triangle budget (90k; the most " + std::to_string(maxRoomTris) + ")");
    check(cutOff == 0, "the small things never in the way: every floor cell reached from the door without them is reached with them");
    check(galleries > 0 && galleries * 2 >= galleryWanted && galleryBad == 0, "galleries in the taverns and halls where the room allows (" + std::to_string(galleries) + "/" + std::to_string(galleryWanted) + "), each a stair of three steps up along a side wall to its deck, room to stand");
    for (const Found& f : found) {
      auto P1 = settlePlan(f.s); auto P2 = settlePlanFresh(f.s);
      bool same = P1 && P2 && P1->cells.size() == P2->cells.size();
      for (size_t i = 0; same && i < P1->cells.size(); i++) same = P1->cells[i].x == P2->cells[i].x && P1->cells[i].y == P2->cells[i].y && P1->cells[i].z == P2->cells[i].z && P1->cells[i].id == P2->cells[i].id && P1->cells[i].meta == P2->cells[i].meta;
      sameTwice += same;
    }
    check(sameTwice == (int)found.size(), "the same settlement dressed the same each time it's made (" + std::to_string(sameTwice) + "/" + std::to_string(found.size()) + ")");
  }

  // ---- in the land ----
  if (!found.empty()) {
    const Found& f = found[0];
    setGalaxySeed(f.seed); setFarLifeSeed(f.seed);
    auto gen = genOf(f.seed, f.key);
    DimGenerator* g = gen->forDim(DIM_OVERWORLD);
    auto P = settlePlan(f.s);
    std::map<std::pair<int, int>, std::unique_ptr<Chunk>> CH;
    auto chunkAt = [&](int x, int z) -> Chunk& {
      auto& c = CH[{x >> 4, z >> 4}];
      if (!c) { c = std::make_unique<Chunk>(DIM_OVERWORLD, x >> 4, z >> 4); g->generate(*c); }
      return *c;
    };
    auto get = [&](int x, int y, int z) { Chunk& c = chunkAt(x, z); return c.get(x & 15, y, z & 15); };
    const json& C = T["cultures"][P->people];
    const BlockId plaza = R.blockId(C.value("plaza", std::string())), well = R.blockId("sv_well");
    check(get(P->cx + 2, P->F, P->cz + 2) == plaza && get(P->cx - 3, P->F, P->cz + 1) == plaza, "the plaza paved at its ground in its people's stone (" + C.value("plaza", std::string()) + ")");
    check(get(P->cx, P->F + 1, P->cz) == well, "the well on the plaza");
    const SettleBld& b = P->blds[0];
    check(get(b.doorAt.x, b.doorAt.y, b.doorAt.z) == AIRB && get(b.doorAt.x, b.doorAt.y + 1, b.doorAt.z) == AIRB, "the " + b.kind + "'s doorway clear in the land");
    int bumps = 0, cols = 0;
    for (int dz = -P->plaza; dz <= P->plaza; dz += 2) for (int dx = -P->plaza; dx <= P->plaza; dx += 2) {
      cols++;
      if (get(P->cx + dx, P->F + 1, P->cz + dz) && R.tSolid[get(P->cx + dx, P->F + 1, P->cz + dz)] && !R.block(get(P->cx + dx, P->F + 1, P->cz + dz)).has("settleProp")) bumps++;
    }
    check(bumps == 0, "the land level under the plaza: nothing of it standing up through the paving (" + std::to_string(bumps) + "/" + std::to_string(cols) + ")");

    // ---- the rooms' light (render/room_light.h): the tavern's props lit as the cells they stand in, warm in its lamps'
    // pools and dim where none reaches; the plaza under the open sky as it always was
    const SettleBld* tv = P->bldOf("tavern"); if (!tv) tv = P->bldOf("tavern_small"); if (!tv) tv = &P->blds[0];
    const ivec3 mid((tv->x0 + tv->x1) / 2, P->F + 1, (tv->z0 + tv->z1) / 2);
    for (int cz = (mid.z - 48) >> 4; cz <= (mid.z + 48) >> 4; cz++) for (int cx = (mid.x - 48) >> 4; cx <= (mid.x + 48) >> 4; cx++) {
      Chunk& c = chunkAt(cx * 16, cz * 16);
      if (!c.lightReady) { initialChunkLight(c); c.lightReady = true; }
    }
    const int base = dimBase(DIM_OVERWORLD);
    auto blockG = [&](int x, int y, int z) -> BlockId { const int ly = y - base; return ly < 0 || ly >= DIM_H ? AIRB : chunkAt(x, z).get(x & 15, ly, z & 15); };
    auto lightG = [&](int x, int y, int z) -> LightRgb { const int ly = y - base; return ly < 0 || ly >= DIM_H ? fullSunRgb() : chunkAt(x, z).getLightRgb(x & 15, ly, z & 15); };
    const ivec3 camG = mid + ivec3(0, base, 0);
    const RoomJob job = roomCopy(camG - ivec3(ROOM_V / 2), camG, blockG, lightG, [&](int y) { return y >= base && y < base + DIM_H; });
    RoomVolume vol; roomBake(job, vol);
    struct Lit { ivec3 at; vec3 noon, night; float lampD; };
    std::vector<Lit> props;
    std::vector<ivec3> lamps;
    for (int x = tv->x0; x <= tv->x1; x++) for (int z = tv->z0; z <= tv->z1; z++) for (int y = P->F + 1; y <= P->F + tv->h; y++) {
      const BlockId q = get(x, y, z);
      if (q && R.tLight[q] > 0) lamps.push_back(ivec3(x, y, z));
    }
    for (int x = tv->x0 + 1; x < tv->x1; x++) for (int z = tv->z0 + 1; z < tv->z1; z++) {
      const BlockId q = get(x, P->F + 1, z);
      if (!q || !R.block(q).has("settleProp") || R.tLight[q] > 0 || R.tOpaque[q]) continue;
      const vec3 p = vec3(x + 0.5f, P->F + 1 + base + 0.45f, z + 0.5f);
      float d = 99;
      for (const ivec3& l : lamps) d = std::min(d, glm::length(vec3(l) - vec3(x, P->F + 1, z)));
      props.push_back({ivec3(x, P->F + 1, z), roomLit(vol, p, vec3(0, 1, 0)), roomLit(vol, p, vec3(0, 1, 0), rgbAmbient(0.2f)), d});
    }
    auto lum = [](vec3 c) { return 0.299f * c.x + 0.587f * c.y + 0.114f * c.z; };
    // (by its lamps' light: the prop most in a lamp's pool first, the one least in any last)
    auto poolAt = [&](const Lit& l) { const RoomTap t = roomTap(vol, vec3(l.at.x + 0.5f, l.at.y + base + 0.45f, l.at.z + 0.5f), vec3(0, 1, 0)); return lum(t.pool); };
    std::sort(props.begin(), props.end(), [&](const Lit& a, const Lit& b) { return poolAt(a) > poolAt(b); });
    auto warmth = [](vec3 c) { return c.x - c.z; };   // (how much redder than blue: a warm cast, unclamped by bright red)
    if (props.size() >= 4 && !lamps.empty()) {
      const Lit& nearL = props.front(); const Lit& farL = props.back();
      printf("     tavern light: %zu props, %zu lamps; by a lamp (%.1f off) noon %.2f %.2f %.2f night %.2f %.2f %.2f; in the shade (%.1f off) noon %.2f %.2f %.2f night %.2f %.2f %.2f\n",
             props.size(), lamps.size(), nearL.lampD, nearL.noon.x, nearL.noon.y, nearL.noon.z, nearL.night.x, nearL.night.y, nearL.night.z,
             farL.lampD, farL.noon.x, farL.noon.y, farL.noon.z, farL.night.x, farL.night.y, farL.night.z);
      for (const Lit* l : {&nearL, &farL}) {
        const RoomTap t = roomTap(vol, vec3(l->at.x + 0.5f, l->at.y + base + 0.45f, l->at.z + 0.5f), vec3(0, 1, 0));
        printf("     tap (%d,%d,%d): inside %d indoor %.2f sun %.1f engine %.1f %.1f %.1f pool %.2f %.2f %.2f\n", l->at.x, l->at.y, l->at.z, (int)t.inside, t.indoor, t.sun, t.engine.x, t.engine.y, t.engine.z, t.pool.x, t.pool.y, t.pool.z);
      }
      check(lum(nearL.night) > lum(farL.night) * 1.5f && lum(nearL.noon) > lum(farL.noon), "a prop by a lamp is lit brighter than one in the shade (night " + std::to_string(lum(nearL.night)).substr(0, 4) + " vs " + std::to_string(lum(farL.night)).substr(0, 4) + ")");
      check(warmth(nearL.noon) > warmth(farL.noon) && warmth(nearL.night) > warmth(farL.night) && nearL.night.x > 1.3f * nearL.night.z, "and warmer: the lamp's colour on it (red over blue, noon " + std::to_string(warmth(nearL.noon)).substr(0, 4) + " vs " + std::to_string(warmth(farL.noon)).substr(0, 4) + ")");
      // a prop's light is the light of the cell it stands in: the floor's face under it reads the same light
      int same = 0;
      for (const Lit& l : props) {
        const vec3 floorLit = roomLit(vol, vec3(l.at.x + 0.5f, l.at.y + base + 0.0f, l.at.z + 0.5f), vec3(0, 1, 0), rgbAmbient(0.2f));
        same += glm::length(l.night - floorLit) < 0.2f;
      }
      check(same == (int)props.size(), "every prop lit as the floor it stands on (" + std::to_string(same) + "/" + std::to_string(props.size()) + ")");
      // the room by day darker than the plaza: lamps make pools, the windows' light falls away
      const vec3 plazaNoon = roomLit(vol, vec3(P->cx + 2.5f, P->F + 1 + base + 0.1f, P->cz + 2.5f), vec3(0, 1, 0));
      const RoomTap pt = roomTap(vol, vec3(P->cx + 2.5f, P->F + 1 + base + 0.1f, P->cz + 2.5f), vec3(0, 1, 0));
      const RoomTap it = roomTap(vol, vec3(mid) + vec3(0.5f, base + 0.1f, 0.5f), vec3(0, 1, 0));
      check(pt.indoor < 0.01f && it.indoor > 0.9f, "the plaza under the open sky, the tavern indoors (" + std::to_string(pt.indoor).substr(0, 4) + ", " + std::to_string(it.indoor).substr(0, 4) + ")");
      check(lum(plazaNoon) > 0.95f && lum(farL.noon) < 0.7f * lum(plazaNoon), "by day the room is dim where no lamp reaches (" + std::to_string(lum(farL.noon)).substr(0, 4) + ") and the plaza as bright as ever (" + std::to_string(lum(plazaNoon)).substr(0, 4) + ")");
    } else check(false, "the tavern has props and lamps to light them");
  }

  settleSimTests(passes, fails);
  printf("passes=%d fails=%d\n", passes, fails);
  return fails;
}
