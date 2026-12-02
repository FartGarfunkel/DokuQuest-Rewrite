// tools/test_far_life.cpp — the far worlds' own land and life (gen/far_life.h, tools/port/far_life.py), checked over many
// rolled worlds (several world seeds, every near star's worlds):
//   determinism: the same world rolls the same record, land, plants, roster and boss twice; another seed another world;
//   no home Nether or End tile on any rolled world's ground (its grid, patches, rock), each world's ground its own family's;
//   plants: every world with plants has three kinds at least, each a plant-kit shape painted from the pack; trees in woods;
//   in the generated land: no banned block on the surface, three plant kinds at least within 32 blocks of where you come
//     down (flora level 1 and up), the landing ground flat (under 20 degrees) and open (60% of the sky at least), never a
//     crevasse, nothing floating;
//   creatures: every living world has a roster (three kinds at least), each kind a home animal's animated body that is shaped
//     low-poly whole (no part left voxel), painted (its pictures turned to the world's colours, not the body's own), its
//     kit parts shaped; 50 frost worlds give 40 rosters at least; the same world the same roster;
//   the boss roll: some worlds have one, some don't (by seed), each a boss of the kit's tier with its lair on its land;
//   storms: the reference's timings (calm worlds wait 900-2,400 s between 120-180 s storms) and a warning first.
// Run: build/test_far_life [--worlds N] (exit code = failures)
#include "gen/far_life.h"
#include "gen/space_bodies.h"
#include "gen/generator.h"
#include "gen/far_sites.h"
#include "sim/ship_salvage.h"
#include "sim/far_sites.h"
#include "sim/galaxy_view.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/events.h"
#include "common/threadpool.h"
#include "common/seeds.h"
#include <algorithm>
#include "core/init.h"
#include "core/registry.h"
#include "common/fs.h"
#include "common/noise.h"
#include "world/chunk.h"
#include "world/dims.h"
#include "sim/creature.h"
#include "sim/system_model.h"
#include "gen/galaxy.h"
#include "sim/creature_rig.h"
#include "assets/creature_lowpoly.h"
#include "assets/tileset.h"
#include "render/creature_models.h"
#include "render/mesh_organic.h"
#include <cstdio>
#include <cmath>
#include <map>
#include <set>
#include <string>

using namespace dq;
static int passes = 0, fails = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }

struct World1 { i32 seed; std::string key; };
// the seed a far world's land is made with in the game (sim/level.cpp Level::world: the world's seed and its realm)
static i32 genSeed(i32 seed, const std::string& key) { const BodyCard* b = bodyCard(key); return (i32)((u32)seed + (u32)(b ? b->realm : 0) * 1013u); }

static std::vector<World1> worldsOf(const std::vector<i32>& seeds) {
  std::vector<World1> out;
  for (i32 s : seeds) { setGalaxySeed(s); for (const StarSystem& S : starSystems()) for (const std::string& k : S.worlds) out.push_back({s, k}); }
  return out;
}

int main(int argc, char** argv) {
  std::string ud = (fs::temp_directory_path() / "dq-test-far-life").string();
  int landN = 14;
  for (int i = 1; i < argc; i++) { const std::string a = argv[i]; if (a == "--userdir" && i + 1 < argc) ud = argv[++i]; else if (a == "--worlds" && i + 1 < argc) landN = std::atoi(argv[++i]); }
  std::error_code ec; fs::remove_all(ud, ec);
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  const Registry& R = reg();
  for (int i = 1; i + 2 < argc; i++) if (std::string(argv[i]) == "--land") {   // (one far world's land, as its card has it)
    const i32 seed = seedFromString(argv[i + 1]);
    setGalaxySeed(seed); setFarLifeSeed(seed);
    starSystems();
    if (const BodyCard* c = bodyCard(argv[i + 2])) printf("%s\n", c->land.dump(1).c_str());
    {   // (and the tops of the ground round its landing ground, counted)
      const std::string k = argv[i + 2];
      WorldGenOptions o; o.seed = genSeed(seed, k); o.extra = json{{"body", k}}; o.worldType = "planet";
      auto gen = std::make_unique<WorldGen>(o);
      if (DimGenerator* g = gen->forDim(DIM_OVERWORLD)) {
        int px = 0, pz = 0; g->landingSpot(px, pz);
        std::map<std::string, int> tops;
        for (int cz = (pz >> 4) - 2; cz <= (pz >> 4) + 2; cz++) for (int cx = (px >> 4) - 2; cx <= (px >> 4) + 2; cx++) {
          Chunk c(DIM_OVERWORLD, cx, cz); g->generate(c);
          for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) for (int y = 250; y > 2; y--) { const BlockId b = c.get(x, y, z); if (b && reg().tSolid[b] && !reg().tOrganic[b]) { tops[reg().block(b).key]++; break; } }
        }
        fprintf(stderr, "tops round the landing ground:"); for (auto& [b, n] : tops) fprintf(stderr, " %s=%d", b.c_str(), n); fprintf(stderr, "\n");
      }
    }
    return 0;
  }
  for (int i = 1; i + 1 < argc; i++) if (std::string(argv[i]) == "--list") {   // (a world seed's far worlds, for playtests and sheets)
    const i32 seed = seedFromString(argv[i + 1]);
    setGalaxySeed(seed); setFarLifeSeed(seed);
    for (const StarSystem& S : starSystems()) for (const std::string& k : S.worlds) {
      const PlanetRecord* P = planetRecord(k, seed);
      if (!P) continue;
      const json far = P->card.value("farLife", json::object());
      int px = 0, pz = 0;
      WorldGenOptions o; o.seed = genSeed(seed, k); o.extra = json{{"body", k}}; o.worldType = "planet";
      auto gen = std::make_unique<WorldGen>(o);
      if (DimGenerator* g = gen->forDim(DIM_OVERWORLD)) g->landingSpot(px, pz);
      printf("%s %s/%s %s flora %d life %d sea %s turf %s plants %s rock %s pad %d,%d%s\n   flora:", k.c_str(), P->biome.c_str(), P->subType.c_str(), P->terrain.c_str(), P->floraLevel, P->lifeLevel, P->sea.c_str(),
             far.value("ground", json::object()).value("turf", std::string()).c_str(), far.value("plants", std::string()).c_str(), far.value("rock", std::string()).c_str(), px, pz,
             far.contains("boss") ? (" boss " + far["boss"].value("key", std::string()) + " (" + far["boss"].value("base", std::string()) + ") at " + std::to_string(far["boss"]["lair"].value("x", 0)) + "," + std::to_string(far["boss"]["lair"].value("z", 0))).c_str() : "");
      for (const json& f : P->land.value("flora", json::array())) printf(" %s(%.1f)", f.value("block", std::string()).c_str(), f.value("per", 0.0));
      printf("\n   life:");
      for (const json& sp : far.value("species", json::array())) printf(" %s=%s/%s%s%s%s", sp.value("key", std::string()).c_str(), sp.value("base", std::string()).c_str(), sp.value("role", std::string()).c_str(),
                                                                         sp.contains("head") ? ("+head:" + sp["head"].get<std::string>()).c_str() : "", sp.contains("tailFrom") ? ("+tail:" + sp["tailFrom"].get<std::string>()).c_str() : "",
                                                                         sp.contains("sliders") ? ("[" + sp["sliders"].dump() + (sp.value("plan", std::string()) == "stilt" ? " stilt" : "") + "]").c_str() : "");
      printf("\n   hazards:"); for (auto& h : P->hazards) printf(" %s", h.c_str());
      printf(" weather %s storms %s\n   sites:", P->weather.c_str(), P->storms.c_str());
      if (DimGenerator* g = gen->forDim(DIM_OVERWORLD)) {
        std::vector<FarSite> v; g->sitesIn(px - 400, pz - 400, px + 400, pz + 400, v);
        std::sort(v.begin(), v.end(), [&](const FarSite& a, const FarSite& b) { return std::hypot(a.x - px, a.z - pz) < std::hypot(b.x - px, b.z - pz); });
        for (const FarSite& s : v) printf(" %s@%d,%d,%d", s.kind.c_str(), s.x, s.z, (int)(s.h % 16));
      }
      printf("\n");
    }
    for (const GalaxyStar& gs : galaxyStarsNear(seed, galaxyHomePos(), 100)) {   // (the open stars in the drive's first reach, with their moons)
      const StarSystem* S = starSystem(gs.key);
      if (!S || !S->open) continue;
      std::string m;
      for (size_t j = 0; j < S->moonOf.size(); j++) if (S->moonOf[j] >= 0) { const PlanetRecord* P = planetRecord(S->worlds[j], seed); m += " " + S->worlds[j] + "(" + S->worlds[(size_t)S->moonOf[j]] + ", " + (P ? P->biome : std::string("?")) + ")"; }
      printf("open %s %.0f ly worlds %zu moons:%s\n", S->key.c_str(), glm::distance(gs.pos, galaxyHomePos()), S->worlds.size(), m.c_str());
    }
    return 0;
  }
  const json& T = farLifeTable();
  check(!T.empty() && T.contains("families") && T["families"].size() >= 10, "the far life table is there (" + std::to_string(T.value("families", json::object()).size()) + " colour families)");
  std::set<std::string> banned;
  for (auto& b : T.value("banned", json::array())) banned.insert(b.get<std::string>());

  // ---- every far block exists, plants and decor of the kits' shapes ----
  {
    int n = 0; std::string bad;
    for (auto& [f, F] : T["families"].items()) {
      std::vector<std::string> ks;
      for (auto& t : F.value("turf", json::array())) ks.push_back(t.get<std::string>());
      for (const char* k : {"moss", "mycel", "crust", "crystal"}) if (F.contains(k)) ks.push_back(F[k].get<std::string>());
      const json fl = F.value("flora", json::object()), tr = F.value("trees", json::object());   // (held: items() of a temporary runs off its end)
      for (auto& [s, b] : fl.items()) ks.push_back(b.get<std::string>());
      for (auto& [s, b] : tr.items()) ks.push_back(b.get<std::string>());
      for (const std::string& k : ks) {
        n++;
        const BlockId id = R.blockId(k);
        if (!id) { bad += " " + k + "(none)"; continue; }
        const BlockDef& D = R.block(id);
        if (D.has("organic") && !organicShapeKnown(D.str("organicShape"))) bad += " " + k + "(shape " + D.str("organicShape") + ")";
        if (D.faces[0] < 0) bad += " " + k + "(no picture)";
      }
    }
    check(n >= 220 && bad.empty(), "every family's grounds, plants, trees and crystal are blocks with their pictures and kit shapes (" + std::to_string(n) + ")" + bad);
  }

  // ---- determinism ----
  {
    setGalaxySeed(77);
    const StarSystem& S = starSystems().at(1);
    PlanetAddress a; planetAddressOf(S.worlds[0], 77, a);
    const PlanetRecord r1 = rollPlanet(a), r2 = rollPlanet(a);
    check(r1.toJson() == r2.toJson() && r1.card.contains("farLife"), "the same world rolls the same land, plants, roster and boss twice");
    PlanetAddress b = a; b.worldSeed = 78;
    const PlanetRecord r3 = rollPlanet(b);
    check(r3.toJson().dump() != r1.toJson().dump(), "another world seed: another world");
  }

  // ---- an older save's far worlds set foot on before far life keep their land whole (no seams); fresh ones take it ----
  {
    const i32 seed = 9191;
    setGalaxySeed(seed); setFarLifeSeed(seed);
    setFarLandVersions(json{{"s1p0", 2}});
    const BodyCard* kept = bodyCard("s1p0");
    const BodyCard* fresh = bodyCard("s1p1");
    const PlanetRecord* kr = planetRecord("s1p0", seed);
    auto farIn = [](const json& land) { const std::string d = land.dump(); return d.find("\"far_") != std::string::npos || land.contains("flora") || land.contains("lair"); };
    check(kept && fresh && kr && !farIn(kept->land) && !kr->card.contains("farLife") && farIn(fresh->land),
          "an older save's far world set foot on before far life keeps its record's land whole; a fresh one takes its own");
    setFarLandVersions(json::object());
    const PlanetRecord* nr = planetRecord("s1p0", seed);
    check(nr && nr->card.contains("farLife"), "the same world in a new save takes its far life");
  }

  // ---- over many worlds: grounds, plants, rosters, bosses ----
  std::vector<i32> seeds; for (int i = 0; i < 14; i++) seeds.push_back(1000 + i * 37);
  const std::vector<World1> W = worldsOf(seeds);
  {
    int nw = 0, withFlora = 0, floraOk = 0, living = 0, rosterOk = 0, bosses = 0, nonBoss = 0;
    std::string badGround, badFlora, badRoster, bareOk;
    std::set<std::string> turfs, plantFams;
    for (const World1& w : W) {
      setGalaxySeed(w.seed);
      const PlanetRecord* P = planetRecord(w.key, w.seed);
      if (!P || P->source != "rolled") continue;
      nw++;
      auto scan = [&](const json& layers) {
        if (!layers.is_array()) return;
        for (const json& l : layers) { std::string b = l.is_array() && !l.empty() ? l[0].get<std::string>() : l.is_object() ? l.value("block", std::string()) : std::string();
          if (banned.count(b) && badGround.size() < 200) badGround += " " + w.key + ":" + b; }
      };
      if (P->land.contains("grid")) for (auto& [band, row] : P->land["grid"]["rows"].items()) for (const json& cell : row) scan(cell);
      scan(P->land.value("patches", json::array()));
      scan(P->land.value("rock", json::array()));
      const json far = P->card.value("farLife", json::object());
      turfs.insert(far.value("ground", json::object()).value("turf", std::string()));
      plantFams.insert(far.value("plants", std::string()));
      if (P->land.value("flora", json::array()).empty() && bareOk.size() < 200) bareOk += " " + w.key + "(" + P->biome + ")";
      if (P->floraLevel >= 1) {
        withFlora++;
        std::set<std::string> kinds;
        for (const json& f : P->land.value("flora", json::array())) { const BlockId id = R.blockId(f.value("block", std::string())); if (id && f.value("per", 0.0) > 0) kinds.insert(f.value("block", std::string())); else if (badFlora.size() < 200) badFlora += " " + w.key + ":" + f.value("block", std::string()); }
        if (kinds.size() >= 3) floraOk++; else if (badFlora.size() < 200) badFlora += " " + w.key + "(" + std::to_string(kinds.size()) + " kinds, flora " + std::to_string(P->floraLevel) + ")";
      }
      if (P->lifeLevel >= 1) {
        living++;
        const json sp = far.value("species", json::array());
        bool ok = sp.size() >= 3;
        for (const json& s : sp) { json mob, model; if (!farSpeciesJson(s.value("key", std::string()), w.seed, mob, model)) { ok = false; badRoster += " " + s.value("key", std::string()); } }
        if (ok) rosterOk++; else if (badRoster.size() < 200) badRoster += " " + w.key + "(" + std::to_string(sp.size()) + ")";
      }
      if (far.contains("boss")) { bosses++; json mob, model; if (!farSpeciesJson(far["boss"].value("key", std::string()), w.seed, mob, model) || !mob.value("boss", false) || !P->land.contains("lair")) badRoster += " boss:" + w.key; }
      else nonBoss++;
    }
    printf("     %d rolled worlds: %d with plants, %d with life, %d with a boss; %zu swards, %zu plant families\n", nw, withFlora, living, bosses, turfs.size(), plantFams.size());
    check(nw >= 150 && badGround.empty(), "no rolled world (" + std::to_string(nw) + ") has a home Nether or End tile in its ground" + badGround);
    check(turfs.size() >= 16 && plantFams.size() >= 9, "the worlds' grounds and plants come in many colours (" + std::to_string(turfs.size()) + " swards, " + std::to_string(plantFams.size()) + " plant families)");
    check(bareOk.empty(), "no world bare: the lowest flora level still has its scrub" + bareOk);
    check(withFlora > 0 && floraOk == withFlora, "every world with plants has three kinds at least (" + std::to_string(floraOk) + "/" + std::to_string(withFlora) + ")" + badFlora);
    check(living > 0 && rosterOk == living, "every living world has a roster of three kinds at least, each one made (" + std::to_string(rosterOk) + "/" + std::to_string(living) + ")" + badRoster);
    check(bosses > nw / 8 && nonBoss > nw / 3, "some worlds have a boss and some don't (" + std::to_string(bosses) + " of " + std::to_string(nw) + ")");
  }
  // ---- 50 frost worlds: 40 rosters at least; the same world the same roster ----
  {
    std::set<std::string> rosters; int n = 0;
    for (int i = 0; i < 400 && n < 50; i++) {
      PlanetAddress a; a.worldSeed = 5000 + i; a.key = "s1p0"; a.system = "s1"; a.systemIndex = 1; a.body = 0; a.ring = 2; a.starClass = "blue"; a.coreLy = 44000;
      a.force = {{"biome", "frozen"}};
      const PlanetRecord P = rollPlanet(a);
      if (P.lifeLevel < 1) continue;
      n++;
      std::string sig;
      for (const json& s : P.card["farLife"].value("species", json::array())) sig += s.value("base", std::string()) + "/" + s["palette"].value("main", json::array()).dump() + "/" + s["parts"].dump() + ";";
      rosters.insert(sig);
      if (i < 3) { const PlanetRecord Q = rollPlanet(a); std::string s2; for (const json& s : Q.card["farLife"].value("species", json::array())) s2 += s.value("base", std::string()) + "/" + s["palette"].value("main", json::array()).dump() + "/" + s["parts"].dump() + ";"; check(s2 == sig, "a frost world's roster is the same rolled again"); }
    }
    check(n == 50 && rosters.size() >= 40, "50 frost worlds give " + std::to_string(rosters.size()) + " different rosters (40 at least)");
  }
  // ---- storms: the reference's timings ----
  {
    PlanetAddress a; a.worldSeed = 321; a.key = "s0p0"; a.system = "s0"; a.systemIndex = 0; a.body = 0; a.ring = 1; a.starClass = "amber"; a.coreLy = 44600;
    a.force = {{"biome", "arid"}};
    PlanetRecord P = rollPlanet(a);
    P.stormy = 0; P.weather = "dust"; P.storms.clear();   // (a calm dust world)
    int kind = 0;
    std::vector<double> waits, lasts; double t = 0, start = -1, endT = 0; bool in = false, warned = false; int unwarned = 0;
    for (; t < 1200.0 * 80; t += 2) {
      float warn = 0;
      const float s = farStorm(P, (i64)(t / 1200), std::fmod(t, 1200.0), kind, &warn);
      if (warn > 0) warned = true;
      if (!in && s > 0) { in = true; if (endT > 0) waits.push_back(t - endT); start = t; if (!warned) unwarned++; warned = false; }
      if (in && s <= 0) { in = false; lasts.push_back(t - start); endT = t; }
    }
    bool ok = kind == 1 && waits.size() >= 10;
    for (double w : waits) ok &= w >= 896 && w <= 2400 + 180 + 4;
    for (double l : lasts) ok &= l >= 116 && l <= 184;
    check(ok && unwarned <= 1, "a calm dust world storms by the reference's timings (" + std::to_string(waits.size()) + " storms, each warned 25 s before)");
  }

  // ---- moons: an open star's planets have them by the references' odds, each its own small world with its own record, in
  // the system model round its planet (so the sky draws it), a place the ship goes; the six near stars keep no moons ----
  {
    const i32 seed = 2024;
    setGalaxySeed(seed); setFarLifeSeed(seed);
    int stars = 0, planets = 0, withMoons = 0, moons = 0; std::string bad; std::set<std::string> kinds;
    for (const GalaxyStar& gs : galaxyStarsNear(seed, galaxyHomePos(), 300)) {
      const StarSystem* S = starSystem(gs.key);
      if (!S || !S->open || stars >= 60) continue;
      stars++;
      std::set<int> hasMoon;
      for (size_t j = 0; j < S->worlds.size(); j++) {
        const int pj = j < S->moonOf.size() ? S->moonOf[j] : -1;
        if (pj < 0) { planets++; continue; }
        moons++; hasMoon.insert(pj);
        const BodyCard* c = bodyCard(S->worlds[j]);
        const BodyCard* pc = bodyCard(S->worlds[(size_t)pj]);
        const PlanetRecord* R = planetRecord(S->worlds[j], seed);
        if (!c || !pc || !R) { bad += " " + S->worlds[j] + "(no card)"; continue; }
        kinds.insert(R->biome);
        if (c->parent != pc->key || c->radius >= pc->radius || R->sea != "none") bad += " " + c->key + "(not a moon of " + pc->key + ")";
        if (R->toJson() != rollPlanet([&] { PlanetAddress a; planetAddressOf(c->key, seed, a); return a; }()).toJson()) bad += " " + c->key + "(its record not its own)";
        const SystemModel* SM = systemByKey(S->key);
        const int bi = SM ? SM->find(c->key) : -1;
        if (bi < 0 || SM->bodies[(size_t)bi].parent != SM->find(pc->key) || !SM->bodies[(size_t)bi].landable) bad += " " + c->key + "(not in the sky round its planet)";
      }
      withMoons += (int)hasMoon.size();
      if ((int)S->worlds.size() > OPEN_PLANETS) bad += " " + S->key + "(too many worlds)";
    }
    const double share = planets ? (double)withMoons / planets : 0;
    printf("     %d open stars: %d planets, %d with moons (%.0f%%), %d moons (%zu kinds)\n", stars, planets, withMoons, share * 100, moons, kinds.size());
    check(stars >= 30 && share > 0.25 && share < 0.5 && kinds.size() >= 3 && bad.size() < 2, "an open star's planets have moons by the references' odds, each its own world round its planet in the sky" + bad);
    bool near = true; for (const StarSystem& S : starSystems()) for (size_t j = 0; j < S.moonOf.size(); j++) near &= S.moonOf[j] < 0;
    check(near, "the six near stars keep no moons (old saves' stars unchanged)");
  }

  // ---- the land itself: generated round where you come down ----
  {
    int n = 0, floraWorlds = 0, floraNear = 0, padOk = 0; std::string badLand, badPad, badNear, floating;
    std::set<std::string> kindsSeen;
    for (size_t wi = 0; wi < W.size() && n < landN; wi += 7) {
      const World1& w = W[wi];
      setGalaxySeed(w.seed);
      const PlanetRecord* P = planetRecord(w.key, w.seed);
      const BodyCard* card = bodyCard(w.key);
      if (!P || !card || P->source != "rolled" || !card->land.contains("layers")) continue;
      WorldGenOptions o; o.seed = genSeed(w.seed, w.key); o.extra = json{{"body", w.key}}; o.worldType = "planet";
      auto gen = std::make_unique<WorldGen>(o);
      DimGenerator* g = gen ? gen->forDim(DIM_OVERWORLD) : nullptr;
      if (!g) continue;
      n++;
      kindsSeen.insert(P->biome);
      int px = 0, pz = 0;
      g->landingSpot(px, pz);
      const int cx0 = (px >> 4) - 2, cz0 = (pz >> 4) - 2;
      std::map<std::pair<int, int>, std::unique_ptr<Chunk>> C;
      for (int cz = cz0; cz < cz0 + 5; cz++) for (int cx = cx0; cx < cx0 + 5; cx++) { auto c = std::make_unique<Chunk>(DIM_OVERWORLD, cx, cz); g->generate(*c); C[{cx, cz}] = std::move(c); }
      auto at = [&](int x, int y, int z) -> BlockId { auto it = C.find({x >> 4, z >> 4}); return it == C.end() || y < 0 || y > 255 ? AIR : it->second->get(x & 15, y, z & 15); };
      auto top = [&](int x, int z) { for (int y = 253; y > 2; y--) { const BlockId b = at(x, y, z); if (b && R.tSolid[b] && !R.tOrganic[b]) return y; if (b && R.tLiquid[b]) return -y; } return -1; };
      std::set<std::string> plantsNear;
      for (int z = cz0 * 16; z < (cz0 + 5) * 16; z++) for (int x = cx0 * 16; x < (cx0 + 5) * 16; x++) {
        const int h = top(x, z);
        if (h > 0) { const std::string k = R.block(at(x, h, z)).key; if (banned.count(k) && badLand.size() < 200) badLand += " " + w.key + ":" + k; }
        for (int y = std::max(3, std::abs(h) - 1); y < std::min(254, std::abs(h) + 8); y++) {
          const BlockId b = at(x, y, z);
          if (!b) continue;
          const BlockDef& D = R.block(b);
          if (D.has("planetFlora") && (std::abs(x - px) <= 32 && std::abs(z - pz) <= 32)) plantsNear.insert(D.key);
          if ((D.has("planetFlora") || D.has("planetDecor")) && (at(x, y, z) != at(x, y - 1, z))) {   // (a foot: on something solid)
            const BlockId u = at(x, y - 1, z);
            if ((!u || !R.tSolid[u] || R.tOrganic[u]) && floating.size() < 200) floating += " " + w.key + ":" + D.key;
          }
        }
      }
      if (P->floraLevel >= 1) { floraWorlds++; if (plantsNear.size() >= 3) floraNear++; else badNear += " " + w.key + "(" + P->biome + ", flora " + std::to_string(P->floraLevel) + ": " + std::to_string(plantsNear.size()) + ")"; }
      // the landing ground: its slope over 3 blocks, and how much of the sky it sees (rays up in a hemisphere, 24 ways)
      const int h0 = std::abs(top(px, pz));
      int dh = 0; for (int k = 0; k < 8; k++) { const double a = k * 0.785398; dh = std::max(dh, std::abs(std::abs(top(px + (int)std::lround(std::cos(a) * 3), pz + (int)std::lround(std::sin(a) * 3))) - h0)); }
      const double slope = std::atan(dh / 3.0) * 57.29578;
      int open = 0, rays = 0;
      for (int e = 0; e < 3; e++) for (int k = 0; k < 8; k++) {
        const double el = (15 + 25 * e) * 0.0174533, az = k * 0.785398 + e * 0.3;
        const vec3 d(std::cos(el) * std::cos(az), std::sin(el), std::cos(el) * std::sin(az));
        bool hit = false;
        for (float s = 0.5f; s < 40 && !hit; s += 0.5f) { const vec3 p = vec3(px + 0.5f, h0 + 1.7f, pz + 0.5f) + d * s; const BlockId b = at((int)std::floor(p.x), (int)std::floor(p.y), (int)std::floor(p.z)); hit = b && R.tSolid[b] && !R.tOrganic[b]; }
        rays++; if (!hit) open++;
      }
      const double sky = (double)open / rays;
      if (slope < 20 && sky >= 0.6 && top(px, pz) > 0) padOk++;
      else badPad += " " + w.key + "(" + P->terrain + ": " + std::to_string((int)slope) + " deg, " + std::to_string((int)(sky * 100)) + "% sky" + (top(px, pz) < 0 ? ", in the sea" : "") + ")";
    }
    printf("     %d worlds made round their landing ground (%zu kinds of world)\n", n, kindsSeen.size());
    check(n >= std::min(landN, 8) && badLand.empty(), "no Nether or End tile on the generated ground of " + std::to_string(n) + " worlds" + badLand);
    check(padOk == n, "every landing ground flat (under 20 degrees) and open (60% of the sky at least): " + std::to_string(padOk) + "/" + std::to_string(n) + badPad);
    check(floraNear == floraWorlds, "three plant kinds at least within 32 blocks of the landing ground on every world with plants (" + std::to_string(floraNear) + "/" + std::to_string(floraWorlds) + ")" + badNear);
    check(floating.empty(), "no plant or decor standing in the air" + floating);
  }

  // ---- places to find (stream 8): two sites at least within 300 blocks of the landing ground on 20 worlds; every kind
  // somewhere; a site built whole into its chunks (its shell, its crates with their tables); the crates' tables by their
  // numbers over 1,000 rolls ----
  {
    int n = 0, ok = 0, built = 0; std::string bad, badBuilt; std::map<std::string, int> kinds;
    for (size_t wi = 0; wi < W.size() && n < 20; wi += 3) {
      const World1& w = W[wi];
      setGalaxySeed(w.seed);
      const PlanetRecord* P = planetRecord(w.key, w.seed);
      const BodyCard* card = bodyCard(w.key);
      if (!P || !card || P->source != "rolled" || !card->land.contains("sites")) continue;
      WorldGenOptions o; o.seed = genSeed(w.seed, w.key); o.extra = json{{"body", w.key}}; o.worldType = "planet";
      auto gen = std::make_unique<WorldGen>(o);
      DimGenerator* g = gen ? gen->forDim(DIM_OVERWORLD) : nullptr;
      int px = 0, pz = 0;
      if (!g || !g->landingSpot(px, pz)) continue;   // (a giant's sky world: no ground to walk out on)
      n++;
      std::vector<FarSite> v;
      g->sitesIn(px - 300, pz - 300, px + 300, pz + 300, v);
      int near = 0; std::string got;
      for (const FarSite& s : v) if (std::hypot((double)(s.x - px), (double)(s.z - pz)) <= 300) { near++; got += " " + s.kind; }
      if (near >= 2) ok++; else bad += " " + w.key + "(" + P->biome + ":" + got + ")";
      std::vector<FarSite> wide;
      g->sitesIn(px - 1500, pz - 1500, px + 1500, pz + 1500, wide);
      for (const FarSite& s : wide) kinds[s.kind]++;
      if (built < 3 && !v.empty()) {   // (the nearest site's chunks made: its kind's blocks there, every crate with a table)
        const FarSite& s = v[0];
        std::map<std::pair<int, int>, std::unique_ptr<Chunk>> C;
        for (int cz = ((s.z - 16) >> 4); cz <= ((s.z + 16) >> 4); cz++) for (int cx = ((s.x - 16) >> 4); cx <= ((s.x + 16) >> 4); cx++) {
          auto c = std::make_unique<Chunk>(DIM_OVERWORLD, cx, cz); g->generate(*c); C[{cx, cz}] = std::move(c);
        }
        int shells = 0, crates = 0, tables = 0, consoles = 0;
        for (auto& [k, c] : C) {
          for (int i = 0; i < 16 * 16 * 256; i++) { const BlockDef& D = R.block(c->get(i & 15, i >> 8, (i >> 4) & 15)); if (D.has("farSite")) shells++; if (D.has("farSignal")) consoles++; }
          for (auto& [i, e] : c->blockEntities) if (e.is_object() && e.value("type", std::string()) == "chest") { crates++; if (e.contains("farLoot")) tables++; }
        }
        const bool wantShell = s.kind == "outpost" || s.kind == "beacon" || s.kind == "monolith" || s.kind == "pod" || s.kind == "crash";
        const bool good = (!wantShell || shells >= 1) && (s.kind != "beacon" || consoles >= 1) && (s.kind == "beacon" || s.kind == "monolith" || (crates >= 1 && tables == crates));
        printf("     %s's %s at %d,%d: %d shell, %d console, %d crates (%d with a table)\n", w.key.c_str(), s.kind.c_str(), s.x, s.z, shells, consoles, crates, tables);
        built++;
        if (!good) badBuilt += " " + w.key + ":" + s.kind;
      }
    }
    // an outpost and a crash site built whole: their shells solid where their meshes are (walls you can't walk through, the
    // door open, the hull's body), their floors eased into the land round them (no trench's wall)
    {
      int outposts = 0, hulls = 0; std::string badShell;
      const BlockId SHELL = R.blockId("far_shell"), DOME = R.blockId("far_site_dome"), HULL = R.blockId("far_site_hull");
      for (size_t wi = 0; wi < W.size() && (outposts < 2 || hulls < 1); wi += 3) {
        const World1& w = W[wi];
        setGalaxySeed(w.seed);
        const BodyCard* card = bodyCard(w.key);
        if (!card || !card->land.contains("sites")) continue;
        WorldGenOptions o; o.seed = genSeed(w.seed, w.key); o.extra = json{{"body", w.key}}; o.worldType = "planet";
        auto gen = std::make_unique<WorldGen>(o);
        DimGenerator* g = gen ? gen->forDim(DIM_OVERWORLD) : nullptr;
        int px = 0, pz = 0;
        if (!g || !g->landingSpot(px, pz)) continue;
        std::vector<FarSite> v; g->sitesIn(px - 900, pz - 900, px + 900, pz + 900, v);
        for (const FarSite& s : v) {
          const bool isOut = s.kind == "outpost" && outposts < 2, isCrash = s.kind == "crash" && hulls < 1;
          if (!isOut && !isCrash) continue;
          std::map<std::pair<int, int>, std::unique_ptr<Chunk>> C;
          for (int cz = ((s.z - 14) >> 4); cz <= ((s.z + 14) >> 4); cz++) for (int cx = ((s.x - 14) >> 4); cx <= ((s.x + 14) >> 4); cx++) {
            auto c = std::make_unique<Chunk>(DIM_OVERWORLD, cx, cz); g->generate(*c); C[{cx, cz}] = std::move(c);
          }
          auto at = [&](int x, int y, int z) -> BlockId { auto it = C.find({x >> 4, z >> 4}); return it == C.end() || y < 0 || y > 255 ? AIR : it->second->get(x & 15, y, z & 15); };
          auto metaAt = [&](int x, int y, int z) -> u8 { auto it = C.find({x >> 4, z >> 4}); return it == C.end() || y < 0 || y > 255 ? 0 : it->second->getMeta(x & 15, y, z & 15); };
          int h = -1;
          for (int y = 250; y > 2 && h < 0; y--) if (at(s.x, y, s.z) == (isOut ? DOME : HULL)) h = y - 1;
          if (h < 0) { badShell += " " + w.key + ":" + s.kind + "(no shell)"; continue; }
          // a point solid to walk into: a shell cell's eighth, or any whole solid block that isn't a plant
          auto solidAt = [&](float fx, float fy, float fz) {
            const int x = (int)std::floor(fx), y = (int)std::floor(fy), z = (int)std::floor(fz);
            const BlockId b = at(x, y, z);
            if (b == SHELL) { const int i = (fx - x >= 0.5f) | (fy - y >= 0.5f) << 1 | (fz - z >= 0.5f) << 2; return (metaAt(x, y, z) >> i & 1) != 0; }
            return b && R.tSolid[b] && !R.tOrganic[b] && !R.block(b).has("farSite");
          };
          const float a = (s.h % 16) * 6.2831853f / 16, dx = std::cos(a), dz = std::sin(a), ox = s.x + 0.5f, oz = s.z + 0.5f;
          if (isOut) {
            outposts++;
            bool doorOpen = true, wallSolid = false, wallBack = false;
            for (float t = 1.f; t <= 5.f; t += 0.25f) for (float yy : {1.2f, 1.9f}) if (solidAt(ox + dx * t, h + yy, oz + dz * t)) doorOpen = false;
            for (float l = 2.6f; l <= 4.6f; l += 0.1f) { if (solidAt(ox - dz * l, h + 1.5f, oz + dx * l)) wallSolid = true; if (solidAt(ox - dx * l, h + 1.5f, oz - dz * l)) wallBack = true; }
            // (its floor's edge eased into the land: round the pad no step between neighbouring columns more than two blocks)
            int cliffs = 0;
            auto top = [&](int x, int z) { for (int y = 250; y > 2; y--) { const BlockId b = at(x, y, z); if (b && R.tSolid[b] && !R.tOrganic[b] && b != SHELL) return y; } return -1; };
            for (int zz = -8; zz <= 8; zz++) for (int xx = -8; xx <= 8; xx++) {
              const float d = std::hypot((float)xx, (float)zz);
              if (d < 5.6f || d > 7.6f) continue;
              const int t0 = top(s.x + xx, s.z + zz), t1 = top(s.x + xx + 1, s.z + zz), t2 = top(s.x + xx, s.z + zz + 1);
              if (std::abs(t0 - t1) > 2 || std::abs(t0 - t2) > 2) cliffs++;
            }
            printf("     %s's outpost at %d,%d: door %s, walls %s/%s, %d steeper than two round its pad\n", w.key.c_str(), s.x, s.z, doorOpen ? "open" : "BLOCKED", wallSolid ? "solid" : "OPEN", wallBack ? "solid" : "OPEN", cliffs);
            if (!doorOpen || !wallSolid || !wallBack || cliffs > 2) badShell += " " + w.key + ":outpost";
          } else {
            hulls++;
            bool body = false, nose = false;
            for (float t = -3.f; t <= 3.f; t += 0.5f) if (solidAt(ox + dx * t, h + 1 + farHullMidY(t) + 0.2f, oz + dz * t)) body = true;
            for (float t = 4.f; t <= 5.f; t += 0.25f) if (solidAt(ox + dx * t, h + 1 + farHullMidY(t) + 0.1f, oz + dz * t)) nose = true;
            printf("     %s's crash at %d,%d: its body %s, its nose %s\n", w.key.c_str(), s.x, s.z, body ? "solid" : "OPEN", nose ? "solid" : "OPEN");
            if (!body) badShell += " " + w.key + ":crash";
          }
        }
      }
      check(outposts >= 2 && hulls >= 1 && badShell.empty(), "the sites' shells are solid where their meshes are (an outpost's walls, its door open; a hull's body), their floors eased into the land" + badShell);
    }
    std::string ks; for (auto& [k, c] : kinds) ks += " " + k + "=" + std::to_string(c);
    printf("     sites over %d worlds (3,000 blocks round each landing ground):%s\n", n, ks.c_str());
    check(n >= 20 && ok == n, "two sites at least within 300 blocks of the landing ground on " + std::to_string(ok) + "/" + std::to_string(n) + " worlds" + bad);
    bool every = true; for (const char* k : {"outpost", "beacon", "depot", "monolith", "cave", "wreck", "pod", "crash"}) every &= kinds[k] > 0;
    check(every, "every kind of site is found somewhere:" + ks);
    check(built >= 3 && badBuilt.empty(), "a site built into its chunks: its shell, its console, its crates each with its table" + badBuilt);
    std::string badT;
    for (const std::string& t : {std::string("far_abandoned_crate"), std::string("far_abandoned_lootbox"), std::string("far_little_wreck"), std::string("crash_container_s"), std::string("crash_container_m")}) {
      std::map<std::string, int> hits; int empty = 0;
      for (int i = 0; i < 1000; i++) {
        const SalvageLoot L = salvageRoll(t, seeds::child(0xC0FFEEull, (u64)i, Purpose::Loot), true);
        for (const std::string& l : L.lines) hits[l]++;
        if (L.items.empty() && L.holdSlots == 0) empty++;
      }
      if (empty > 20 && t.rfind("far_", 0) == 0) badT += " " + t + " gave nothing " + std::to_string(empty) + " times in 1000";
      const json tabs = farLifeTable().value("tables", json::object());
      json lines;
      if (tabs.contains(t)) lines = tabs[t]["lines"];
      else if (auto j = readJson(dataDir() / "space" / "salvage.json")) lines = (*j)["tables"][t]["lines"];
      double sum = 0; for (const json& l : lines) sum += l.value("chance", 0.0);
      for (size_t i = 0; i < lines.size(); i++) {
        const double want = lines[i].value("chance", 0.0) / sum, got = hits[t + "#" + std::to_string(i)] / 1000.0;
        if (std::fabs(want - got) > 0.03) badT += " " + t + "#" + std::to_string(i) + "(" + std::to_string(got) + " for " + std::to_string(want) + ")";
      }
    }
    check(badT.empty(), "each site's crate table gives its lines by the reference's numbers over 1,000 rolls (within 3%)" + badT);
    bool tabsOk = true; const std::vector<std::string> all = salvageTables();
    for (auto& [k, I] : farLifeTable()["sites"]["kindsInfo"].items()) for (const json& t : I.value("loot", json::array())) tabsOk &= std::find(all.begin(), all.end(), t.get<std::string>()) != all.end();
    check(tabsOk, "every site's crates name tables there are");
  }

  // ---- the sites on the maps (sim/far_sites.h): a save's marks counted on its star's map, the Rift Compass's way to the
  // nearest located one ----
  {
    const i32 seed = 4242;
    setGalaxySeed(seed); setFarLifeSeed(seed);
    ThreadPool pool(1); EventBus bus;
    LevelInfo li; li.name = "FarSitesMap"; li.seedText = "farsites"; li.seed = seed;
    auto lvp = Level::create(userSub("saves"), li, &pool, &bus);
    Level& L = *lvp;
    L.info.data["farSiteMarks"] = {{"s0p0", json::array({{{"i", "100,40"}, {"k", "outpost"}, {"x", 100}, {"z", 40}, {"f", true}},
                                                         {{"i", "-60,300"}, {"k", "monolith"}, {"x", -60}, {"z", 300}, {"f", false}}})},
                                   {"s0p1", json::array({{{"i", "5,5"}, {"k", "beacon"}, {"x", 5}, {"z", 5}, {"f", true}}})}};
    int f = 0, l = 0; farSiteMarkCounts(L, "s0", f, l);
    int f1 = 0, l1 = 0; farSiteMarkCounts(L, "s1", f1, l1);
    const GalaxyMapView V = galaxyMapView(L, 2);
    int mapF = -1, mapL = -1; for (const GalaxyMapStar& m : V.stars) if (m.s.key == "s0") { mapF = m.sitesFound; mapL = m.sitesLocated; }
    auto pp = std::make_unique<Player>(); pp->name = "Mapper";
    const BodyCard* c0 = bodyCard("s0p0");
    pp->realm = c0 ? c0->realm : REALM_FAR0; pp->pos = vec3(-60.5f, 100, 100.5f);
    vec3 dir; std::string text;
    const bool br = farSiteBearing(L, *pp, dir, text);
    printf("     marks: star s0 %d found %d located (s1 %d/%d), on its map %d/%d; the compass: %s\n", f, l, f1, l1, mapF, mapL, text.c_str());
    check(f == 2 && l == 1 && f1 == 0 && l1 == 0 && (mapF < 0 || (mapF == 2 && mapL == 1)) && br && dir.z > 0.99f && text.find("Monolith") != std::string::npos,
          "the sites found and located are counted on their star's map, and the Rift Compass points to the one located and not yet found");
  }

  // ---- creatures: shaped low-poly whole, painted in the world's colours ----
  {
    TileSet ts; loadBuiltinTiles(ts); applyResourcePack(ts, "");
    setCharLook(1);
    int n = 0, bossN = 0; std::string bad;
    std::set<std::string> bases;
    std::set<i32> seedsUsed;
    for (size_t wi = 0; wi < W.size() && n < 260; wi += 2) {
      const World1& w = W[wi];
      setGalaxySeed(w.seed); setFarLifeSeed(w.seed);
      const PlanetRecord* P = planetRecord(w.key, w.seed);
      if (!P) continue;
      const json far = P->card.value("farLife", json::object());
      std::vector<std::string> keys;
      for (const json& s : far.value("species", json::array())) keys.push_back(s.value("key", std::string()));
      if (far.contains("boss")) keys.push_back(far["boss"].value("key", std::string()));
      for (const std::string& k : keys) {
        const CreatureType* CT = creatureType(k);
        const RigModel* M = rigModel(k);
        if (!CT || !M) { bad += " " + k + "(not made)"; continue; }
        n++; if (CT->boss) bossN++;
        bases.insert(M->packBase);
        std::vector<CreaturePics> pics; std::vector<u8> hidden; LowPolyCreature LP;
        if (lowPolySpeciesOf(*M).empty()) { const RigModel* B0 = rigModel(M->lowPolyAs); bad += " " + k + "(" + M->packBase + "/" + M->lowPolyAs + " rig " + M->rig + " base rig " + (B0 ? B0->rig + " base shaper " + lowPolySpeciesOf(*B0) : std::string("-")) + ": no shaper)"; continue; }
        if (!creaturePartPicsFrom(ts, k, pics, hidden)) { bad += " " + k + "(" + M->packBase + ": no pictures)"; continue; }
        if (!buildLowPolyCreature(*M, pics, hidden, LP)) { bad += " " + k + "(" + M->packBase + ": not built)"; continue; }
        for (size_t i = 0; i < M->parts.size(); i++) if (!hidden[i] && !LP.shaped[i]) { bad += " " + k + "(" + M->packBase + "." + M->parts[i].name + " voxel)"; break; }
        // (painted: its pictures are the world's colours, not its body's own)
        std::vector<CreaturePics> own; std::vector<u8> oh;
        if (creaturePartPicsFrom(ts, M->packBase, own, oh)) {
          size_t same = 0, all = 0;
          for (size_t i = 0; i < own.size() && i < pics.size(); i++) for (int f = 0; f < 6; f++) for (size_t t = 0; t < own[i][f].size() && t < pics[i][f].size(); t++) if (own[i][f][t]) { all++; same += own[i][f][t] == pics[i][f][t]; }
          if (all && same > all * 0.7) bad += " " + k + "(" + M->packBase + " in its own colours)";
        }
      }
    }
    printf("     %d far creatures (%d bosses) on %zu bodies\n", n, bossN, bases.size());
    check(n >= 150 && bad.empty(), "every far creature (" + std::to_string(n) + ") is its body shaped low-poly whole, painted in its world's colours" + bad);
    check(bases.size() >= 25, "the far creatures stand on " + std::to_string(bases.size()) + " different animated bodies (25 at least)");
  }

  printf("\n%d passed, %d failed\n", passes, fails);
  return fails;
}
