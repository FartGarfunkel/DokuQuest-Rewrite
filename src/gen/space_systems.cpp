// gen/space_systems.cpp — the stars past the home system (space: jumps; docs/research/SPACE_IDEAS_2.md d.7): six stars in
// reach of the jump coil, two in each of three rings outward, each with two to four worlds. All of it follows from the
// world's seed: the stars' names and kinds, and each world's card, made from an archetype (data/space/archetypes.json:
// barren rock, dust, frost, ember, spore, garden) with its numbers picked between the archetype's bounds. The far ring's
// worlds also carry nebulite. A far world's card is made the first time it's asked for and kept; generators ask from
// their own threads, so the cards are kept under a lock and never move once made.
#include "gen/space_bodies.h"
#include "gen/planet_record.h"
#include "common/fs.h"
#include "common/noise.h"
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
  std::map<std::string, json> cardJson;               // each far world's card, as data
  std::map<std::string, std::unique_ptr<BodyCard>> cards;   // made when first asked for
};
std::map<i32, std::unique_ptr<Galaxy>> g_galaxies;   // by seed (kept: references handed out stay good)

Galaxy& galaxyLocked(i32 seed) {
  auto it = g_galaxies.find(seed);
  if (it != g_galaxies.end()) return *it->second;
  auto G = std::make_unique<Galaxy>();
  const json& A = archetypes();
  static const char* ROMAN[] = {"I", "II", "III", "IV", "V", "VI", "VII", "VIII"};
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
    // its worlds: each one's record rolled from its address (gen/planet_record.h: its kind by the star's colour among the
    // kinds that turn up in its ring, its land, palettes and resources; the far ring's rock carries nebulite), its card
    // from that
    const std::string starClass = planetKinds().value("starClasses", json::object()).value(S.star, std::string("amber"));
    const int n = std::min(FAR_PLANETS, r.i(2, 4));
    double orbitA = 0;   // (each world's orbit outward of the last: the system model, sim/system_model.h)
    for (int j = 0; j < n; j++) {
      const std::string key = S.key + "p" + std::to_string(j);
      PlanetAddress ad; ad.worldSeed = seed; ad.key = key; ad.system = S.key; ad.systemIndex = i; ad.body = j; ad.starClass = starClass; ad.ring = S.ring;
      ad.coreLy = 45000 - 400.0 * S.ring;
      const PlanetRecord rec = rollPlanet(ad);
      const std::string arch = rec.card.value("archetype", std::string("barren"));
      const json& a = rec.card;
      json c = json::object();
      c["name"] = S.name + " " + ROMAN[j]; c["short"] = c["name"];
      c["realm"] = REALM_FAR0 + i * FAR_PLANETS + j; c["tier"] = rec.tier;
      for (const char* k : {"kind", "air", "gravity", "temp", "dayDays", "sky"}) if (a.contains(k)) c[k] = a[k];
      c["rad"] = std::min(5, a.value("rad", 0) + (S.ring >= 3 ? 1 : 0));
      c["orbitGlobe"] = a.value("orbitGlobe", 0);
      c["trip"] = {{"seconds", 14 + 8 * j}, {"out", 2 + j / 2}, {"back", 2}};
      c["land"] = rec.land;
      if (!rec.storms.empty()) c["storms"] = rec.storms;
      c["life"] = a.value("life", json::array());
      c["notes"] = recordNotes(rec);
      // a place or two to find: an old lander on the bare rock, a camp in the dust and the ice, a rig by the lava
      static const std::map<std::string, std::string> PLACE = {{"barren", "lander"}, {"dust", "camp"}, {"frost", "camp"}, {"ember", "rig"}};
      if (auto pk = PLACE.find(arch); pk != PLACE.end()) c["places"] = json::array({{{"kind", pk->second}, {"cell", 512}, {"chance", 0.35}}});
      c["system"] = S.key;
      c["archetype"] = arch;
      c["biome"] = rec.biome;
      {   // its orbit and size, from a stream of their own (the numbers above stay as they were): the first world 0.42-0.67
          // out (the home world's orbit is 1), each next 1.45-1.85 times further; a little tilted; its radius by its kind
        Rand ro(hash32(seed, i, j + 1, 0x0B17A5));
        orbitA = j == 0 ? 0.42 + 0.25 * ro.f() : orbitA * (1.45 + 0.4 * ro.f());
        c["orbit"] = {{"a", std::round(orbitA * 1000) / 1000}, {"phase", std::round(ro.f() * 3600) / 10}, {"incl", std::round((ro.f() * 2 - 1) * 30) / 10}};
        const double rad = a.value("radius", 0.0), wob = ro.f();   // (its radius rolled in the record; the stream still steps)
        c["radius"] = rad > 0 ? std::round(rad * 10000) / 10000 : std::round((0.01 + 0.005 * wob) * 10000) / 10000;
      }
      G->cardJson[key] = c;
      S.worlds.push_back(key);
    }
    G->systems.push_back(S);
  }
  return *g_galaxies.emplace(seed, std::move(G)).first->second;
}

bool parseKey(const std::string& k, int& sys, int& planet) {
  if (k.size() < 4 || k[0] != 's') return false;
  const size_t p = k.find('p');
  if (p == std::string::npos || p < 2) return false;
  for (size_t i = 1; i < k.size(); i++) if (i != p && !std::isdigit((unsigned char)k[i])) return false;
  sys = std::atoi(k.c_str() + 1); planet = std::atoi(k.c_str() + p + 1);
  return sys >= 0 && sys < FAR_SYSTEMS && planet >= 0 && planet < FAR_PLANETS;
}

}  // namespace

void setGalaxySeed(i32 seed) { g_seed = seed; g_seedSet = true; }

const std::vector<StarSystem>& starSystems() {
  static const std::vector<StarSystem> none;
  if (!g_seedSet) return none;
  std::lock_guard<std::mutex> lk(g_mu);
  return galaxyLocked(g_seed).systems;
}
const StarSystem* starSystem(const std::string& key) { for (const StarSystem& s : starSystems()) if (s.key == key) return &s; return nullptr; }
const StarSystem* systemOfStation(const std::string& key) {
  if (key.size() < 4 || key[0] != 's' || key.compare(key.size() - 2, 2, "st") != 0) return nullptr;
  for (size_t i = 1; i + 2 < key.size(); i++) if (!std::isdigit((unsigned char)key[i])) return nullptr;
  const int s = std::atoi(key.c_str() + 1);
  const auto& S = starSystems();
  return s >= 0 && s < (int)S.size() && S[s].station ? &S[s] : nullptr;
}
const StarSystem* systemOfWorld(const std::string& worldKey) {
  if (const StarSystem* st = systemOfStation(worldKey)) return st;   // (a far station is at its star too)
  int s, p; if (!parseKey(worldKey, s, p)) return nullptr;
  const auto& S = starSystems();
  return s < (int)S.size() ? &S[s] : nullptr;
}

const BodyCard* farCard(const std::string& key) {
  int s, p;
  if (!g_seedSet || !parseKey(key, s, p)) return nullptr;
  std::lock_guard<std::mutex> lk(g_mu);
  Galaxy& G = galaxyLocked(g_seed);
  if (auto it = G.cards.find(key); it != G.cards.end()) return it->second.get();
  auto cj = G.cardJson.find(key);
  if (cj == G.cardJson.end()) return nullptr;   // (no such world at that star)
  auto c = std::make_unique<BodyCard>(cardFromJson(key, cj->second));
  return G.cards.emplace(key, std::move(c)).first->second.get();
}
const BodyCard* farCardOfRealm(int realm) {
  if (realm < REALM_FAR0 || realm >= REALM_FAR0 + FAR_SYSTEMS * FAR_PLANETS) return nullptr;
  const int i = realm - REALM_FAR0;
  return farCard("s" + std::to_string(i / FAR_PLANETS) + "p" + std::to_string(i % FAR_PLANETS));
}

} // namespace dq

namespace dq {

// ---- weather on other worlds: storms by the world's own clock (the same on every game in it) ----
int bodyStormKind(const BodyCard& b) {
  if (b.storms == "lightning") return 3;   // a giant's storms: lightning in a sky dark with cloud
  if (b.storms == "dust") return 1;
  if (b.storms == "snow") return 2;
  if (b.skyKind != "thin" || b.air == "breathable" && b.tempDay > 0) return 0;   // (airless worlds have no weather; garden worlds the home world's calm)
  if (b.tempDay < 0) return 2;                                                   // frozen: blizzards
  if (b.land.is_object() && (b.land.contains("canyons") || b.land.contains("caps"))) return 1;   // dry and windswept: dust storms
  return 0;
}
float bodyStorm(const BodyCard& b, i32 seed, i64 day, double time, int& kind) {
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
