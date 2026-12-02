// gen/space_systems.cpp — the stars past the home system (space: jumps; docs/research/SPACE_IDEAS_2.md d.7): six stars in
// reach of the jump coil, two in each of three rings outward, each with two to four worlds. All of it follows from the
// world's seed: the stars' names and kinds, and each world's card, made from an archetype (data/space/archetypes.json:
// barren rock, dust, frost, ember, spore, garden) with its numbers picked between the archetype's bounds. The far ring's
// worlds also carry nebulite. A far world's card is made the first time it's asked for and kept; generators ask from
// their own threads, so the cards are kept under a lock and never move once made.
#include "gen/asteroids.h"
#include "gen/space_bodies.h"
#include "gen/planet_record.h"
#include "gen/far_life.h"
#include "gen/galaxy.h"
#include "gen/trail.h"
#include "common/fs.h"
#include "common/noise.h"
#include "common/seeds.h"
#include "core/registry.h"
#include <atomic>
#include <map>
#include <memory>
#include <mutex>

namespace dq {

namespace {

std::atomic<i32> g_seed{0};
std::atomic<bool> g_seedSet{false};
std::mutex g_mu;

const json& archetypes() {
  static const json A = [] {
    auto j = readJson(dataDir() / "space" / "archetypes.json");
    return j && j->contains("archetypes") ? (*j)["archetypes"] : json::object();
  }();
  return A;
}

struct Rand {   // a small seeded stream
  u32 s;
  explicit Rand(u32 seed) : s(seed ? seed : 0x9e3779b9u) {}
  u32 next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
  double f() { return (next() & 0xffffff) / (double)0x1000000; }
  int i(int lo, int hi) { return lo + (int)(next() % (u32)(hi - lo + 1)); }
};

// a template resolved: {range:[a,b]} a number between, {rangeInt:[a,b]} a whole one, {pick:[...]} one of them
json resolve(const json& t, Rand& r) {
  if (t.is_object()) {
    if (t.contains("range") && t.size() == 1) { const double a = t["range"][0].get<double>(), b = t["range"][1].get<double>(); return std::round((a + (b - a) * r.f()) * 100) / 100; }
    if (t.contains("rangeInt") && t.size() == 1) return r.i(t["rangeInt"][0].get<int>(), t["rangeInt"][1].get<int>());
    if (t.contains("pick") && t.size() == 1 && t["pick"].is_array() && !t["pick"].empty()) return resolve(t["pick"][r.next() % t["pick"].size()], r);
    json o = json::object(); for (auto& [k, v] : t.items()) o[k] = resolve(v, r); return o;
  }
  if (t.is_array()) { json a = json::array(); for (const json& v : t) a.push_back(resolve(v, r)); return a; }
  return t;
}

std::string syllableName(Rand& r) {
  static const char* SY[] = {"ka", "ve", "lor", "an", "tis", "mer", "os", "ul", "dra", "ne", "sha", "qui", "bel", "tor", "ix", "ae", "ren", "vo", "sel", "ma", "ith", "cor", "zan", "eph"};
  const int n = r.i(2, 3);
  std::string s;
  for (int k = 0; k < n; k++) s += SY[r.next() % (sizeof SY / sizeof *SY)];
  s[0] = (char)std::toupper((unsigned char)s[0]);
  return s;
}

// a world's notes from its record: its land, its sea, what its rock holds
std::string recordNotes(const PlanetRecord& R) {
  const Registry& G = reg();
  std::string t = R.terrain;
  if (const json k = terrainKinds().value("kinds", json::object()).value(R.terrain, json()); k.is_object()) t = k.value("name", t);
  for (char& ch : t) ch = (char)std::tolower((unsigned char)ch);
  std::string o = "Land of " + t + (R.rich ? ", towering" : "") + ".";
  if (R.sea == "ocean") o += " Nearly all of it under its sea.";
  else if (R.sea == "high") o += " A high sea over the low ground.";
  else if (R.sea == "standard" || R.sea == "low") o += " Seas in the low ground.";
  std::vector<std::string> finds;
  for (const PlanetResource& p : R.resources) {
    if (p.block == "iron_ore") continue;
    const BlockId b = G.blockId(p.block);
    std::string nm = b ? G.block(b).name : p.block;
    if (p.tier == R.dominantTier) nm += " (rich)";
    finds.push_back(nm);
  }
  if (!finds.empty()) {
    o += " Iron near the top;";
    for (size_t i = 0; i < finds.size(); i++) o += std::string(i ? (i + 1 == finds.size() ? " and " : ", ") : " ") + finds[i];
    o += " deeper.";
  }
  return o;
}

struct Galaxy {
  std::vector<StarSystem> systems;
  std::map<std::string, json> cardJson;               // each far world's card, as data (from its record)
  std::map<std::string, json> cardJsonV1;             // ... and as it was before the records (an archetype's)
  std::map<std::string, json> cardJsonV2;             // ... and its record's before far life (gen/far_life.h): made when asked for
  std::map<std::string, std::unique_ptr<BodyCard>> cards;   // made when first asked for (an old one's key ends "#1"; an open
                                                            // star's world before its realms are handed out "#pre")
  std::map<u32, std::unique_ptr<StarSystem>> open;    // the open galaxy's systems, made when first asked for (null: no star there)
};
std::map<std::string, int> g_farLand;   // far worlds this save keeps on their old land (version 1); the rest: their records
std::map<i32, std::unique_ptr<Galaxy>> g_galaxies;   // by seed (kept: references handed out stay good)

static const char* ROMAN[] = {"I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "X", "XI", "XII", "XIII", "XIV", "XV"};

// a world's card from its record: its name, its land, its place, its orbit round its star (h: the star's own number in
// the streams: a near star's index, an open star's packed address; an open star's realm -1: given when the card is made).
// Its orbit is outward of the world before it's: that one's stepped from its own stream, so any world's card can be made alone
json recordCard(i32 seed, const StarSystem& S, i32 h, int j);
// an open star's moon's card: its own record (rolled as a moon of its planet: a moon's kind of world), small, going round
// its planet a few of the planet's sizes out, its trip a short hop from it
json moonCard(i32 seed, const StarSystem& S, i32 h, int j) {
  const int pi = S.moonOf[(size_t)j];
  const json P = recordCard(seed, S, h, pi);
  PlanetAddress ad; ad.worldSeed = seed; ad.key = S.worlds[(size_t)j]; ad.system = S.key; ad.systemIndex = S.index; ad.starClass = S.cls; ad.ring = S.ring; ad.coreLy = S.coreLy;
  farMoonAddress(S, j, ad);
  const PlanetRecord rec = rollPlanet(ad);
  const json& a = rec.card;
  json c = json::object();
  static const char* LETTER[] = {"a", "b", "c", "d"};
  c["name"] = P.value("name", std::string("?")) + "-" + LETTER[std::clamp(ad.moon, 0, 3)]; c["short"] = c["name"];
  c["realm"] = -1; c["tier"] = rec.tier;
  for (const char* k : {"kind", "air", "gravity", "temp", "dayDays", "sky"}) if (a.contains(k)) c[k] = a[k];
  c["gravity"] = std::round(std::min(a.value("gravity", 1.0), 0.45 + 0.25 * (ad.moon % 2)) * 100) / 100;   // (a moon: light underfoot)
  c["rad"] = std::min(5, a.value("rad", 0));
  c["orbitGlobe"] = a.value("orbitGlobe", 0);
  const json pt = P.value("trip", json::object());
  c["trip"] = {{"seconds", pt.value("seconds", 20.0) + 6 + 3 * ad.moon}, {"out", pt.value("out", 2) + 1}, {"back", 2}};
  c["land"] = rec.land;
  if (!rec.storms.empty()) c["storms"] = rec.storms;
  c["life"] = a.value("life", json::array());
  c["notes"] = "A moon of " + P.value("name", std::string("its planet")) + ". " + recordNotes(rec);
  c["system"] = S.key; c["archetype"] = a.value("archetype", std::string("barren")); c["biome"] = rec.biome;
  c["parent"] = S.worlds[(size_t)pi];
  {   // round its planet (the system's units), a few of its sizes out, each next one further; a little tilted
    Rand ro(hash32(seed, h, j + 1, 0x300B7));
    const double pr = P.value("radius", 0.012);
    c["radius"] = std::round(pr * (0.22 + 0.13 * ro.f()) * 100000) / 100000;
    c["orbit"] = {{"a", std::round(pr * (7.0 + 5.0 * ad.moon + 3.0 * ro.f()) * 100000) / 100000}, {"phase", std::round(ro.f() * 3600) / 10}, {"incl", std::round((ro.f() * 2 - 1) * 120) / 10}};
  }
  return c;
}
json recordCard(i32 seed, const StarSystem& S, i32 h, int j) {
  if (j >= 0 && (size_t)j < S.moonOf.size() && S.moonOf[(size_t)j] >= 0) return moonCard(seed, S, h, j);
  double orbitA = 0;
  for (int k = 0; k < j; k++) { Rand ro(hash32(seed, h, k + 1, 0x0B17A5)); orbitA = k == 0 ? 0.42 + 0.25 * ro.f() : orbitA * (1.45 + 0.4 * ro.f()); }
  const std::string key = S.key + "p" + std::to_string(j);
  PlanetAddress ad; ad.worldSeed = seed; ad.key = key; ad.system = S.key; ad.systemIndex = S.index; ad.body = j; ad.starClass = S.cls; ad.ring = S.ring;
  ad.coreLy = S.open ? S.coreLy : 45000 - 400.0 * S.ring;   // (the near stars' records keep the place they were rolled at)
  TrailArena ta;   // (a fragment's world: forced to its guardian's kind of world, gen/trail.h)
  const bool arenaHere = S.open && trailArenaOf(seed, S.key, trailPlanetsOf(S), ta) && ta.world == j;
  if (arenaHere) ad.force = trailWorldForce(ta.step);
  const PlanetRecord rec = rollPlanet(ad);
  const std::string arch = rec.card.value("archetype", std::string("barren"));
  const json& a = rec.card;
  json c = json::object();
  c["name"] = S.name + " " + ROMAN[std::min(j, 14)]; c["short"] = c["name"];
  c["realm"] = S.open ? -1 : REALM_FAR0 + S.index * FAR_PLANETS + j; c["tier"] = rec.tier;
  for (const char* k : {"kind", "air", "gravity", "temp", "dayDays", "sky"}) if (a.contains(k)) c[k] = a[k];
  c["rad"] = std::min(5, a.value("rad", 0) + (S.ring >= 3 ? 1 : 0));
  if (S.open) {   // the danger tiers in toward the core (rec.tier 1..6 by its distance): the heat and the cold further from
                  // mild, a pocket of radiation from tier 3 (what the guardians' suit upgrades answer: gen/trail.h)
    const float k = 1.f + 0.12f * std::max(0, rec.tier - 1);
    if (c.contains("temp") && c["temp"].is_object()) for (const char* t : {"day", "night"}) if (c["temp"].contains(t) && c["temp"][t].is_number())
      c["temp"][t] = std::round((15.0 + (c["temp"][t].get<double>() - 15.0) * k) * 10) / 10;
    c["rad"] = std::min(5, c["rad"].get<int>() + std::max(0, rec.tier - 2) / 2);
  }
  c["orbitGlobe"] = a.value("orbitGlobe", 0);
  c["trip"] = {{"seconds", 14 + 8 * j}, {"out", 2 + j / 2}, {"back", 2}};
  c["land"] = rec.land;
  if (!rec.storms.empty()) c["storms"] = rec.storms;
  c["life"] = a.value("life", json::array());
  c["notes"] = recordNotes(rec);
  // a place or two to find: an old lander on the bare rock, a camp in the dust and the ice, a rig by the lava
  static const std::map<std::string, std::string> PLACE = {{"barren", "lander"}, {"dust", "camp"}, {"frost", "camp"}, {"ember", "rig"}};
  if (auto pk = PLACE.find(arch); pk != PLACE.end()) c["places"] = json::array({{{"kind", pk->second}, {"cell", 512}, {"chance", 0.35}}});
  if (arenaHere) {   // the fragment trail's arena on one world of each fragment system (gen/trail.h), shardglass in its rock
    if (c["land"].is_object()) { json& o = c["land"]["ores"]; if (!o.is_array()) o = json::array(); o.push_back({{"block", "shardglass_ore"}, {"from", 8}, {"to", 90}, {"per", 1.4}, {"size", 3}}); }
    if (!c.contains("places") || !c["places"].is_array()) c["places"] = json::array();
    c["places"].push_back(trailArenaPlace(ta));
    c["notes"] = c["notes"].get<std::string>() + " A ring of rift stone stands on it, a pillar of violet light over it: something old keeps it.";
  }
  c["system"] = S.key;
  c["archetype"] = arch;
  c["biome"] = rec.biome;
  {   // its orbit and size, from a stream of their own (the numbers above stay as they were): the first world 0.42-0.67
      // out (the home world's orbit is 1), each next 1.45-1.85 times further; a little tilted; its radius by its kind
    Rand ro(hash32(seed, h, j + 1, 0x0B17A5));
    orbitA = j == 0 ? 0.42 + 0.25 * ro.f() : orbitA * (1.45 + 0.4 * ro.f());
    c["orbit"] = {{"a", std::round(orbitA * 1000) / 1000}, {"phase", std::round(ro.f() * 3600) / 10}, {"incl", std::round((ro.f() * 2 - 1) * 30) / 10}};
    const double rad = a.value("radius", 0.0), wob = ro.f();   // (its radius rolled in the record; the stream still steps)
    c["radius"] = rad > 0 ? std::round(rad * 10000) / 10000 : std::round((0.01 + 0.005 * wob) * 10000) / 10000;
  }
  return c;
}

Galaxy& galaxyLocked(i32 seed) {
  auto it = g_galaxies.find(seed);
  if (it != g_galaxies.end()) return *it->second;
  auto G = std::make_unique<Galaxy>();
  const json& A = archetypes();
  static const struct { const char* kind; float r, g, b; } STARS[] = {
    {"a yellow star", 1.f, 0.95f, 0.8f}, {"an orange dwarf", 1.f, 0.78f, 0.55f}, {"a red dwarf", 1.f, 0.55f, 0.42f}, {"a white star", 0.95f, 0.97f, 1.f}, {"a blue giant", 0.7f, 0.8f, 1.f}};
  for (int i = 0; i < FAR_SYSTEMS; i++) {
    Rand r(hash32(seed, i, 0, 0x5717A2));
    StarSystem S; S.index = i; S.key = "s" + std::to_string(i); S.ring = 1 + i / 2;
    S.name = syllableName(r);
    const int sk = S.ring >= 3 ? r.i(0, 4) : r.i(0, 3);
    S.star = STARS[sk].kind; S.starCol = vec3(STARS[sk].r, STARS[sk].g, STARS[sk].b);
    S.jumpCost = 10 + 2 * S.ring; S.jumpSeconds = 40.f + 15.f * S.ring;
    S.station = i == 0 || hash32(seed, i, 77, 0x57A710) % 100 < 60;   // (about three stars in five keep a station; the nearest always does. Its own hash: the worlds stay as they were)
    // where it stands in the galaxy (gen/galaxy.h: its ring's distance from home, toward the core) and its colour
    S.cls = planetKinds().value("starClasses", json::object()).value(S.star, std::string("amber"));
    S.pos = galaxyNearPos(seed, i); S.coreLy = glm::length(S.pos); S.band = galaxyBand(S.coreLy);
    S.ringed.assign(FAR_PLANETS, false);
    // its worlds: each one's record rolled from its address (gen/planet_record.h: its kind by the star's colour among the
    // kinds that turn up in its ring, its land, palettes and resources; the far ring's rock carries nebulite), its card
    // from that
    const int n = std::min(FAR_PLANETS, r.i(2, 4));
    // the cards these worlds had before the records (an archetype by the ring's weights, its numbers picked between its
    // bounds), kept for saves that set foot on them then: their land stays what was saved round it (setFarLandVersions)
    std::vector<std::pair<std::string, int>> pool; int total = 0;
    for (auto& [k, a] : A.items()) {
      bool ok = false; for (const json& g : a.value("rings", json::array())) if (g.get<int>() == S.ring) ok = true;
      if (ok) { pool.push_back({k, a.value("weight", 1)}); total += a.value("weight", 1); }
    }
    Rand rl = r;   // (the old picks came off the star's stream, after its worlds' count)
    double orbitL = 0;
    for (int j = 0; j < n && total > 0; j++) {
      int w = (int)(rl.next() % (u32)total); std::string arch;
      for (auto& [k, wt] : pool) { if (w < wt) { arch = k; break; } w -= wt; }
      const json& a = A[arch];
      Rand rw(hash32(seed, i, j + 1, 0x77A2C1));
      json c = json::object();
      const std::string key = S.key + "p" + std::to_string(j);
      c["name"] = S.name + " " + ROMAN[j]; c["short"] = c["name"];
      c["realm"] = REALM_FAR0 + i * FAR_PLANETS + j; c["tier"] = 2 + S.ring;
      c["kind"] = resolve(a.value("kind", json("a world")), rw);
      c["air"] = resolve(a.value("air", json("none")), rw);
      c["gravity"] = resolve(a.value("gravity", json(1)), rw);
      c["temp"] = resolve(a.value("temp", json::object()), rw);
      c["rad"] = std::min(5, resolve(a.value("rad", json(0)), rw).get<int>() + (S.ring >= 3 ? 1 : 0));
      c["dayDays"] = resolve(a.value("dayDays", json(1)), rw);
      c["sky"] = resolve(a.value("sky", json::object()), rw);
      c["orbitGlobe"] = a.value("orbitGlobe", 0);
      c["notes"] = a.value("notes", std::string());
      c["trip"] = {{"seconds", 14 + 8 * j}, {"out", 2 + j / 2}, {"back", 2}};
      json land = resolve(a.value("land", json::object()), rw);
      if (S.ring >= 3 || (S.ring == 2 && rw.f() < 0.3)) {
        if (!land.contains("ores")) land["ores"] = json::array();
        land["ores"].push_back({{"block", "nebulite_ore"}, {"from", 6}, {"to", 70}, {"per", S.ring >= 3 ? 1.2 : 0.6}, {"size", 3}});
        c["notes"] = c["notes"].get<std::string>() + " Nebulite deep in its rock.";
      }
      c["land"] = land;
      c["life"] = a.value("life", json::array());
      static const std::map<std::string, std::string> PLACE = {{"barren", "lander"}, {"dust", "camp"}, {"frost", "camp"}, {"ember", "rig"}};
      if (auto pk = PLACE.find(arch); pk != PLACE.end()) c["places"] = json::array({{{"kind", pk->second}, {"cell", 512}, {"chance", 0.35}}});
      c["system"] = S.key;
      c["archetype"] = arch;
      Rand ro(hash32(seed, i, j + 1, 0x0B17A5));
      orbitL = j == 0 ? 0.42 + 0.25 * ro.f() : orbitL * (1.45 + 0.4 * ro.f());
      c["orbit"] = {{"a", std::round(orbitL * 1000) / 1000}, {"phase", std::round(ro.f() * 3600) / 10}, {"incl", std::round((ro.f() * 2 - 1) * 30) / 10}};
      double lo = 0.01, hi = 0.015;
      if (const json rr = a.value("radius", json()); rr.is_object() && rr.contains("range")) { lo = rr["range"][0].get<double>(); hi = rr["range"][1].get<double>(); }
      c["radius"] = std::round((lo + (hi - lo) * ro.f()) * 10000) / 10000;
      G->cardJsonV1[key] = c;
    }
    for (int j = 0; j < n; j++) {   // (each world's orbit outward of the last: the system model, sim/system_model.h)
      const std::string key = S.key + "p" + std::to_string(j);
      G->cardJson[key] = recordCard(seed, S, i, j);
      S.worlds.push_back(key);
    }
    G->systems.push_back(S);
  }
  return *g_galaxies.emplace(seed, std::move(G)).first->second;
}

// an open star's system, rolled from its address alone (gen/galaxy.h): its name and kind, its suns, its worlds (2 to 6,
// each from its record, a third of the systems with a rich extra one, three worlds in ten ringed), its people by its
// colour (no people at all, or gone: no station), pirates. Null: no star there.
double pick(Rand& r, const json& weights, double dflt) {   // [[value, weight], ...]
  if (!weights.is_array() || weights.empty()) return dflt;
  double total = 0; for (const json& e : weights) total += e[1].get<double>();
  double roll = r.f() * total;
  for (const json& e : weights) { roll -= e[1].get<double>(); if (roll < 0) return e[0].get<double>(); }
  return weights.back()[0].get<double>();
}
const StarSystem* openStarLocked(i32 seed, Galaxy& G, u32 packed) {
  auto it = G.open.find(packed);
  if (it != G.open.end()) return it->second.get();
  GalaxyStar gs;
  if (!galaxyStar(seed, galaxyKeyOf(packed), gs) || gs.home || gs.nearStar) { G.open.emplace(packed, nullptr); return nullptr; }
  auto S = std::make_unique<StarSystem>();
  const json& D = galaxyData();
  const json cls = D.value("classes", json::object()).value(gs.cls, json::object());
  Rand r(hash32(seed, (i32)packed, 0, 0x0FE57A2));
  S->open = true; S->index = (int)(packed & 0x7fffffff); S->ring = -1; S->key = gs.key;
  S->pos = gs.pos; S->cls = gs.cls; S->coreLy = gs.coreLy(); S->band = galaxyBand(S->coreLy); S->centre = gs.centre;
  S->name = syllableName(r);
  const json kinds = cls.value("stars", json::array({"a yellow star"}));
  S->star = kinds.empty() ? std::string("a star") : kinds[r.next() % kinds.size()].get<std::string>();
  if (gs.centre) { const json c = D.value("centre", json::object()); S->name = c.value("name", std::string("the Centre")); S->star = c.value("star", std::string("the heart of the galaxy")); }
  static const std::map<std::string, vec3> COL = {
    {"a yellow star", vec3(1.f, 0.95f, 0.8f)}, {"an orange dwarf", vec3(1.f, 0.78f, 0.55f)}, {"a red dwarf", vec3(1.f, 0.55f, 0.42f)},
    {"a red giant", vec3(1.f, 0.5f, 0.38f)}, {"a white star", vec3(0.95f, 0.97f, 1.f)}, {"a green star", vec3(0.82f, 1.f, 0.78f)},
    {"a blue giant", vec3(0.7f, 0.8f, 1.f)}, {"a blue-white star", vec3(0.82f, 0.9f, 1.f)}, {"a violet star", vec3(0.86f, 0.72f, 1.f)}};
  auto ci = COL.find(S->star);
  S->starCol = ci != COL.end() ? ci->second : vec3(0.9f, 0.8f, 1.f);
  S->suns = (int)pick(r, D.value("suns", json::array()), 1);
  const double pe = r.f(), pa = r.f();
  S->people = pe < cls.value("empty", 0.0) ? "empty" : pa < cls.value("abandoned", 0.0) ? "abandoned" : "settled";
  S->station = S->people == "settled";
  S->pirates = r.f() < cls.value("pirates", 0.0);
  const int n = std::clamp((int)pick(r, D.value("worlds", json::array()), 3), 1, OPEN_PLANETS);
  S->ringed.assign((size_t)n, false);
  for (int j = 0; j < n; j++) S->ringed[(size_t)j] = r.f() < D.value("ringed", 0.3);
  if (r.f() < D.value("prime", 0.33)) S->prime = (int)(r.next() % (u32)n);
  const double home = glm::distance(S->pos, galaxyHomePos());
  S->jumpCost = galaxyJumpFuel(home); S->jumpSeconds = galaxyJumpSeconds(home);
  for (int j = 0; j < n; j++) S->worlds.push_back(S->key + "p" + std::to_string(j));   // (their cards rolled when first asked for: farCard)
  // its moons, on a stream of their own (the planets above stay as they were): by the references' odds, a planet has moons
  // 35% of the time, one or two; the prime world half the time, up to three; never past the star's room for worlds
  S->moonOf.assign((size_t)n, -1);
  {
    const json M = farLifeTable().value("moons", json::object());
    Rand rm(hash32(seed, (i32)packed, 0, 0x300A5));
    for (int j = 0; j < n && (int)S->worlds.size() < OPEN_PLANETS; j++) {
      const bool prime = j == S->prime;
      const double ch = prime ? M.value("primeChance", 0.5) : M.value("chance", 0.35);
      const int most = prime ? M.value("primeMost", 3) : M.value("most", 2);
      const double u = rm.f(); const int k = 1 + (int)(rm.next() % (u32)std::max(1, most));
      if (u >= ch) continue;
      for (int m = 0; m < k && (int)S->worlds.size() < OPEN_PLANETS; m++) { S->worlds.push_back(S->key + "p" + std::to_string(S->worlds.size())); S->moonOf.push_back(j); }
    }
  }
  return G.open.emplace(packed, std::move(S)).first->second.get();
}

// "s3" / "s1048923745" and what follows it ("p1", "st", ""): false when it isn't a star's
bool splitKey(const std::string& k, std::string& star, std::string& rest) {
  if (k.size() < 2 || k[0] != 's') return false;
  size_t e = 1;
  while (e < k.size() && std::isdigit((unsigned char)k[e])) e++;
  if (e == 1 || e > 12) return false;
  star = k.substr(0, e); rest = k.substr(e);
  return true;
}
// a star's system by its key, the lock held (null: none)
const StarSystem* starLocked(Galaxy& G, i32 seed, const std::string& star) {
  if (star.size() <= 3) { const int i = std::atoi(star.c_str() + 1); return star == "s" + std::to_string(i) && i >= 0 && i < (int)G.systems.size() ? &G.systems[(size_t)i] : nullptr; }
  u32 p; return galaxyPackedOf(star, p) ? openStarLocked(seed, G, p) : nullptr;
}
bool parseWorld(const std::string& k, std::string& star, int& planet) {
  std::string rest;
  if (!splitKey(k, star, rest) || rest.size() < 2 || rest[0] != 'p') return false;
  for (size_t i = 1; i < rest.size(); i++) if (!std::isdigit((unsigned char)rest[i])) return false;
  planet = std::atoi(rest.c_str() + 1);
  return rest.size() <= 3 && planet >= 0 && planet < OPEN_PLANETS;
}

}  // namespace

void setGalaxySeed(i32 seed) { g_seed = seed; g_seedSet = true; }

const std::vector<StarSystem>& starSystems() {
  static const std::vector<StarSystem> none;
  if (!g_seedSet) return none;
  std::lock_guard<std::mutex> lk(g_mu);
  return galaxyLocked(g_seed).systems;
}
const StarSystem* starSystem(const std::string& key) {
  std::string star, rest;
  if (!g_seedSet || !splitKey(key, star, rest) || !rest.empty()) return nullptr;
  std::lock_guard<std::mutex> lk(g_mu);
  return starLocked(galaxyLocked(g_seed), g_seed, star);
}
const StarSystem* systemOfStation(const std::string& key) {
  std::string star, rest;
  if (!g_seedSet || !splitKey(key, star, rest) || rest != "st") return nullptr;
  std::lock_guard<std::mutex> lk(g_mu);
  const StarSystem* s = starLocked(galaxyLocked(g_seed), g_seed, star);
  return s && s->station ? s : nullptr;
}
const StarSystem* systemOfWorld(const std::string& worldKey) {
  if (const StarSystem* st = systemOfStation(worldKey)) return st;   // (a far station is at its star too)
  { SpacePlaceKey pk; if (parseSpacePlace(worldKey, pk)) return pk.system == "home" ? nullptr : starSystem(pk.system); }   // (an asteroid field, a derelict)
  std::string star; int p;
  if (!g_seedSet || !parseWorld(worldKey, star, p)) return nullptr;
  std::lock_guard<std::mutex> lk(g_mu);
  const StarSystem* s = starLocked(galaxyLocked(g_seed), g_seed, star);
  return s && p < (int)s->worlds.size() ? s : nullptr;
}
int starWorldRealm(const StarSystem& s, int n) {
  if (n < 0 || n >= (int)s.worlds.size()) return -1;
  if (!s.open) return REALM_FAR0 + s.index * FAR_PLANETS + n;
  const int b = galaxyRealmBase(s.key);
  return b < 0 ? -1 : b + n;
}
int starStationRealm(const StarSystem& s) {
  if (!s.station) return -1;
  if (!s.open) return REALM_FAR_STATION0 + s.index;
  const int b = galaxyRealmBase(s.key);
  return b < 0 ? -1 : b + GALAXY_REALMS - 1;
}

const BodyCard* farCard(const std::string& key) {
  std::string star; int p;
  if (!g_seedSet || !parseWorld(key, star, p)) return nullptr;
  trailPlan(g_seed);   // (the fragment trail's plan made first, outside the lock: making it asks for the near stars, which take it)
  std::lock_guard<std::mutex> lk(g_mu);
  Galaxy& G = galaxyLocked(g_seed);
  const StarSystem* S = starLocked(G, g_seed, star);
  if (!S || p >= (int)S->worlds.size()) return nullptr;   // (no such world at that star)
  std::string ck = key;
  int realm = -1;
  auto v = g_farLand.find(key);
  const int ver = v == g_farLand.end() ? 0 : v->second;
  if (S->open) { const int b = galaxyRealmBase(S->key); realm = b < 0 ? -1 : b + p; if (b < 0) ck += "#pre"; }
  else if (ver == 1) ck += "#1";
  const bool v2 = ver == 2;   // (set foot on before far life: its record's land without it, whole)
  if (v2) ck += "#2";
  if (auto it = G.cards.find(ck); it != G.cards.end()) return it->second.get();
  const bool old = !S->open && ver == 1;
  if (v2 && !G.cardJsonV2.count(key)) { NoFarLife off; G.cardJsonV2[key] = recordCard(g_seed, *S, (i32)(S->index), p); }
  if (!v2 && S->open && !G.cardJson.count(key)) G.cardJson[key] = recordCard(g_seed, *S, (i32)(S->index), p);   // (an open star's world: rolled now)
  const auto& src = old ? G.cardJsonV1 : v2 ? G.cardJsonV2 : G.cardJson;
  auto cj = src.find(key);
  if (cj == src.end()) return nullptr;
  auto c = std::make_unique<BodyCard>(cardFromJson(key, cj->second));
  if (S->open) c->realm = realm;   // (an open star's: its handed-out realm, or none yet)
  return G.cards.emplace(ck, std::move(c)).first->second.get();
}
int farLandVersion(const std::string& key) {
  std::lock_guard<std::mutex> lk(g_mu);
  auto v = g_farLand.find(key);
  return v == g_farLand.end() ? 0 : v->second;
}
void setFarLandVersions(const json& v) {
  std::lock_guard<std::mutex> lk(g_mu);
  g_farLand.clear();
  if (v.is_object()) for (auto& [k, n] : v.items()) if (n.is_number_integer()) g_farLand[k] = n.get<int>();
}
const BodyCard* farCardOfRealm(int realm) {
  if (realm >= REALM_GALAXY0) {
    const std::string star = galaxyStarOfRealm(realm);
    const int j = star.empty() ? -1 : realm - galaxyRealmBase(star);
    return j >= 0 && j < GALAXY_REALMS - 1 ? farCard(star + "p" + std::to_string(j)) : nullptr;
  }
  if (realm < REALM_FAR0 || realm >= REALM_FAR0 + FAR_SYSTEMS * FAR_PLANETS) return nullptr;
  const int i = realm - REALM_FAR0;
  return farCard("s" + std::to_string(i / FAR_PLANETS) + "p" + std::to_string(i % FAR_PLANETS));
}

} // namespace dq

namespace dq {

// ---- weather on other worlds: storms by the world's own clock (the same on every game in it) ----
// a rolled far world's (its record's weather: gen/far_life.h), not a save's old far land
static const PlanetRecord* rolledOf(const BodyCard& b, i32 seed) {
  if (b.system.empty() || !b.land.is_object() || !b.land.contains("layers")) return nullptr;
  const PlanetRecord* R = planetRecord(b.key, seed);
  return R && R->source == "rolled" ? R : nullptr;
}
int bodyStormKind(const BodyCard& b) {
  if (const PlanetRecord* R = g_seedSet ? rolledOf(b, g_seed) : nullptr) return farStormKind(*R);
  if (b.storms == "lightning") return 3;   // a giant's storms: lightning in a sky dark with cloud
  if (b.storms == "dust") return 1;
  if (b.storms == "snow") return 2;
  if (b.skyKind != "thin" || b.air == "breathable" && b.tempDay > 0) return 0;   // (airless worlds have no weather; garden worlds the home world's calm)
  if (b.tempDay < 0) return 2;                                                   // frozen: blizzards
  if (b.land.is_object() && (b.land.contains("canyons") || b.land.contains("caps"))) return 1;   // dry and windswept: dust storms
  return 0;
}
float bodyStorm(const BodyCard& b, i32 seed, i64 day, double time, int& kind) {
  if (const PlanetRecord* R = rolledOf(b, seed)) return farStorm(*R, day, time, kind);   // (the reference's storm timings)
  kind = bodyStormKind(b);
  if (!kind) return 0;
  const double t = (double)day * 1200.0 + time;   // (DAY_LEN seconds a day)
  const double period = 600, into = std::fmod(t, period);
  const i64 n = (i64)std::floor(t / period);
  const u32 h = hash32(seed, b.realm, (int)n, 0x570A3);
  if (h % 100 >= (kind == 3 ? 70u : 33u)) return 0;   // (a giant storms most of the time)
  const double len = 200 + (h >> 8) % 200;       // 200 to 400 seconds of it
  if (into > len) return 0;
  const double ramp = std::min({into / 60.0, (len - into) / 60.0, 1.0});
  return (float)(ramp * (0.6 + 0.4 * ((h >> 16) % 100) / 100.0));
}

} // namespace dq

namespace dq {

bool farMoonAddress(const StarSystem& S, int n, PlanetAddress& a) {
  if (n < 0 || (size_t)n >= S.moonOf.size() || S.moonOf[(size_t)n] < 0) return false;
  const int pi = S.moonOf[(size_t)n];
  int m = 0; for (int k = 0; k < n; k++) if (S.moonOf[(size_t)k] == pi) m++;
  a.body = pi; a.moon = m;
  // its kind: a moon's (data/space/far_life.json "moons" kinds: airless rock the most, ice, dead stone, now and then a
  // volcanic or a crystal one), by its own seed; never a sea
  const json kinds = farLifeTable().value("moons", json::object()).value("kinds", json::object({{"barren", 3}, {"frozen", 2}, {"dead", 1.5}}));
  std::vector<std::string> names; std::vector<double> w;
  for (auto& [k, v] : kinds.items()) { names.push_back(k); w.push_back(v.get<double>()); }
  SeedStream r(seeds::child(seeds::child(seeds::root(a.worldSeed), S.key, Purpose::System), (u64)(n * 31 + 7), Purpose::Moon));
  const int i = r.weighted(w);
  json f = a.force.is_object() ? a.force : json::object();
  f["biome"] = i >= 0 ? names[(size_t)i] : std::string("barren");
  f["sea"] = "none";
  a.force = f;
  return true;
}

}  // namespace dq
