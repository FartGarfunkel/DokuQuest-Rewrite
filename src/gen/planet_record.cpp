// gen/planet_record.cpp — see planet_record.h.
#include "gen/trail.h"
#include "gen/planet_record.h"
#include "gen/far_life.h"
#include "gen/settlements.h"
#include "gen/space_bodies.h"
#include "common/seeds.h"
#include <algorithm>
#include <cmath>
#include <memory>
#include <mutex>

namespace dq {
namespace {

const json& fileJson(const char* name, const char* key) {
  // (read once each; a missing file reads as an empty object, so a broken install rolls plain worlds, never crashes)
  static std::mutex mu;
  static std::map<std::string, std::unique_ptr<json>> cache;
  std::lock_guard<std::mutex> lk(mu);
  auto& slot = cache[name];
  if (!slot) {
    auto j = readJson(dataDir() / "space" / name);
    slot = std::make_unique<json>(j && j->is_object() ? (key ? j->value(key, json::object()) : *j) : json::object());
  }
  return *slot;
}

const json& archetypes() { return fileJson("archetypes.json", "archetypes"); }

// a template resolved (data/space/archetypes.json's form): {range:[a,b]} a number between, {rangeInt:[a,b]} a whole one,
// {pick:[...]} one of them
json resolve(const json& t, SeedStream& r) {
  if (t.is_object()) {
    if (t.contains("range") && t.size() == 1) { const double a = t["range"][0].get<double>(), b = t["range"][1].get<double>(); return std::round(r.range(a, b) * 100) / 100; }
    if (t.contains("rangeInt") && t.size() == 1) return r.rangeInt(t["rangeInt"][0].get<int>(), t["rangeInt"][1].get<int>());
    if (t.contains("pick") && t.size() == 1 && t["pick"].is_array() && !t["pick"].empty()) return resolve(t["pick"][(size_t)(r.next() % t["pick"].size())], r);
    json o = json::object(); for (auto& [k, v] : t.items()) o[k] = resolve(v, r); return o;
  }
  if (t.is_array()) { json a = json::array(); for (const json& v : t) a.push_back(resolve(v, r)); return a; }
  return t;
}

// a weighted pick over {name: weight} (or {name: [weight, rare weight, ...]}); "" when nothing weighs
std::string pickName(const json& weights, u64 seed, bool rare = false) {
  std::vector<std::string> names; std::vector<double> w;
  for (auto& [k, v] : weights.items()) {
    double x = 0;
    if (v.is_number()) x = v.get<double>();
    else if (v.is_array() && !v.empty()) x = v[rare && v.size() > 1 ? 1 : 0].get<double>();
    names.push_back(k); w.push_back(x);
  }
  SeedStream r(seed);
  const int i = r.weighted(w);
  return i < 0 ? std::string() : names[(size_t)i];
}

int pickIndex(const json& weights, u64 seed) {
  std::vector<double> w; for (const json& v : weights) w.push_back(v.get<double>());
  SeedStream r(seed);
  return std::max(0, r.weighted(w));
}

vec3 hexColour(const std::string& s) {
  if (s.size() != 7 || s[0] != '#') return vec3(0.5f);
  auto h = [&](int i) { return (float)std::stoi(s.substr((size_t)i, 2), nullptr, 16) / 255.f; };
  return vec3(h(1), h(3), h(5));
}

double num(const json& j, const char* k, double d) { return j.is_object() && j.contains(k) && j[k].is_number() ? j[k].get<double>() : d; }

// a terrain kind made a land: its [lo, hi] numbers picked, its layers scaled by the biome, taller on a rich world, wilder
// round a rare star
json terrainLand(const json& kind, const json& biome, const PlanetRecord& R, u64 seed) {
  const json& TK = terrainKinds();
  json land = json::object();
  land["datum"] = num(TK, "datum", 120);
  land["layers"] = json::array();
  const json scale = biome.value("terrainScale", json::object());
  int i = 0;
  for (json L : kind.value("layers", json::array())) {
    SeedStream r(seeds::child(seed, (u64)i++, Purpose::TerrainLayer));
    for (const char* k : {"height", "width", "depth", "octaves", "scale", "erode", "gain"})
      if (L.contains(k) && L[k].is_array() && L[k].size() == 2) {
        const double v = r.range(L[k][0].get<double>(), L[k][1].get<double>());
        L[k] = std::string(k) == "octaves" ? json((int)std::lround(v)) : json(std::round(v * 100) / 100);
      }
    const std::string role = L.value("role", std::string());
    const double s = scale.contains(role) ? scale[role].get<double>() : 1.0;
    if (L.contains("height")) L["height"] = L["height"].get<double>() * s;
    if (L.contains("chance")) L["chance"] = L["chance"].get<double>() * s;
    if (R.rich && role == "elevation") L["height"] = L["height"].get<double>() * num(TK, "rich", 1.6);
    if (R.rare) {   // (the rare star's worlds: every layer's numbers pushed further, some way)
      if (L.contains("height")) L["height"] = std::round(L["height"].get<double>() * r.range(0.6, 1.5) * 100) / 100;
      if (L.contains("width")) L["width"] = std::round(L["width"].get<double>() * r.range(0.6, 1.6) * 100) / 100;
      if (L.contains("octaves")) L["octaves"] = std::clamp(L["octaves"].get<int>() + r.rangeInt(-2, 2), 1, 9);
    }
    if (s <= 0) continue;
    land["layers"].push_back(L);
  }
  if (kind.contains("tunnels")) land["tunnels"] = kind["tunnels"];
  // under a high sea (or one over the whole world), dry ground where the ship sets you down
  if ((R.sea == "high" || R.sea == "ocean") && R.seaLevel > 0) land["layers"].push_back({{"type", "rise"}, {"role", "landing"}, {"r", 48}, {"top", R.seaLevel + 5}});
  return land;
}

}  // namespace

const json& planetKinds() { return fileJson("planet_kinds.json", nullptr); }
const json& terrainKinds() { return fileJson("terrain_kinds.json", nullptr); }
const json& paletteKinds() { return fileJson("palettes.json", "kinds"); }

float galaxyDifficulty(double coreLy) {
  const double R = 50000;   // (the galaxy's radius: the universe design's disc, 100,000 light-years across)
  return (float)std::clamp((R - coreLy) / R, 0.0, 1.0);
}

json PlanetRecord::toJson() const {
  json j = {{"key", key}, {"source", source}, {"version", version}, {"star", starClass}, {"biome", biome}, {"subType", subType},
            {"terrain", terrain}, {"rich", rich}, {"rare", rare}, {"sea", sea}, {"seaLevel", seaLevel}, {"fluid", fluid},
            {"flora", floraLevel}, {"life", lifeLevel}, {"weather", weather}, {"storms", storms}, {"stormy", stormy},
            {"hazards", hazards}, {"dominantTier", dominantTier}, {"difficulty", difficulty}, {"tier", tier}};
  json p = json::object();
  for (auto& [k, c] : palette) p[k] = c.from == k ? json(c.name) : json(c.from + ":" + c.name);
  j["palette"] = p;
  json res = json::array();
  for (const PlanetResource& r : resources) res.push_back({{"block", r.block}, {"tier", r.tier}, {"from", r.from}, {"to", r.to}, {"per", r.per}});
  j["resources"] = res;
  j["land"] = land; j["card"] = card;
  return j;
}

bool planetAddressOf(const std::string& key, i32 worldSeed, PlanetAddress& out) {
  out = PlanetAddress{}; out.worldSeed = worldSeed; out.key = key;
  if (key == "home" || bodyCard(key) && bodyCard(key)->system.empty()) {   // the home system's: by hand, on the rim
    static const char* ORDER[] = {"home", "moon", "rust", "thane", "brimstone"};
    for (int i = 0; i < 5; i++) if (key == ORDER[i]) out.body = i;
    out.system = "home"; out.ring = 0; out.starClass = "amber"; out.coreLy = 45000;
    return true;
  }
  const StarSystem* S = systemOfWorld(key);
  if (!S) return false;
  out.system = S->key; out.systemIndex = S->index; out.ring = S->ring;
  for (size_t j = 0; j < S->worlds.size(); j++) if (S->worlds[j] == key) { out.body = (int)j; farMoonAddress(*S, (int)j, out); }   // (a moon: its planet's body, its own number and kind)
  out.starClass = S->cls;   // (a near star's from its kind: planet_kinds.json starClasses; an open star's rolled with it)
  out.coreLy = S->open ? S->coreLy : 45000 - 400.0 * S->ring;   // (the near stars' records keep the place they were first rolled at)
  if (S->open && out.moon < 0) {   // (a fragment's world: its guardian's kind of world, as its card has it: gen/trail.h)
    TrailArena ta;
    if (trailArenaOf(worldSeed, S->key, trailPlanetsOf(*S), ta) && ta.world == out.body) out.force = trailWorldForce(ta.step);
  }
  return true;
}

PlanetRecord rollPlanet(const PlanetAddress& a) {
  const json& K = planetKinds();
  PlanetRecord R;
  R.key = a.key;
  R.version = K.value("version", 1);
  R.starClass = a.starClass;
  // the seed: the world's, then the star's, then the planet's (its moon's)
  u64 s = seeds::root(a.worldSeed);
  s = seeds::child(s, a.system, Purpose::System);
  s = seeds::child(s, (u64)a.body, Purpose::Body);
  if (a.moon >= 0) s = seeds::child(s, (u64)a.moon, Purpose::Moon);
  R.seed = s;
  R.difficulty = galaxyDifficulty(a.coreLy);
  R.tier = a.ring > 0 ? 2 + a.ring : 1 + (int)std::lround(R.difficulty * 5);
  const json& biomes = K.value("biomes", json::object());

  // ---- a named world: its override file says what it is; its land is its card's own ----
  json over;
  if (a.system == "home") if (auto o = readJson(dataDir() / "space" / "worlds" / (a.key + ".json")); o && o->is_object()) over = *o;
  if (!over.is_null()) {
    R.source = "worlds/" + a.key + ".json";
    R.biome = over.value("biome", std::string("barren")); R.subType = over.value("subType", std::string("standard")); R.terrain = over.value("terrain", std::string("hand-made"));
    R.sea = over.value("sea", std::string("none")); R.fluid = over.value("fluid", std::string());
    R.floraLevel = std::clamp(over.value("flora", 0), 0, 3); R.lifeLevel = std::clamp(over.value("life", 0), 0, 3);
    const json dens = K.value("levels", json::object()).value("density", json::array({0, 0.4, 0.7, 1.2}));
    R.floraDensity = dens[(size_t)R.floraLevel].get<float>(); R.lifeDensity = dens[(size_t)R.lifeLevel].get<float>();
    R.weather = over.value("weather", std::string("none")); R.storms = over.value("storms", std::string()); R.stormy = (float)num(over, "stormy", 0);
    for (auto& h : over.value("hazards", json::array())) R.hazards.push_back(h.get<std::string>());
    R.tier = over.value("tier", R.tier);
    if (const BodyCard* c = bodyCard(a.key)) {
      R.land = c->land;   // (the hand-made land, block for block)
      if (c->land.contains("fluid")) R.seaLevel = c->land["fluid"].value("level", -1);
      for (const json& o : c->land.value("ores", json::array()))
        R.resources.push_back({o.value("block", std::string()), o.value("from", 0), o.value("to", 255), o.value("per", 1.0), o.value("size", 4), o.value("tier", 1), o.value("craterFloor", false)});
    }
    for (const json& o : over.value("resources", json::array()))
      R.resources.push_back({o.value("block", std::string()), o.value("from", 0), o.value("to", 255), o.value("per", 1.0), o.value("size", 4), o.value("tier", 1), false});
    R.dominantTier = over.value("dominantTier", 1);
  } else {
    // ---- a rolled world ----
    const json rareClasses = K.value("rare", json::array());
    const bool rare = std::find(rareClasses.begin(), rareClasses.end(), json(a.starClass)) != rareClasses.end();
    R.rare = rare;
    // its kind: weighted by the star's colour, among the kinds that turn up this far out
    json weights = json::object();
    const json bw = K.value("biomeWeights", json::object()).value(a.starClass, json::object());
    for (auto& [b, w] : bw.items()) {
      if (!biomes.contains(b)) continue;
      const json& B = biomes[b];
      bool ok = R.difficulty + 1e-6 >= num(B, "minDifficulty", 0);
      if (a.ring > 0 && B.contains("rings")) { ok = false; for (auto& g : B["rings"]) if (g.get<int>() == a.ring) ok = true; }
      if (ok && w.get<double>() > 0) weights[b] = w;
    }
    const json F = a.force.is_object() ? a.force : json::object();
    auto forced = [&](const char* k, std::string& v) { if (F.contains(k) && F[k].is_string()) v = F[k].get<std::string>(); };
    R.biome = pickName(weights, seeds::child(s, 0, Purpose::Biome));
    forced("biome", R.biome);
    if (R.biome.empty() || !biomes.contains(R.biome)) R.biome = "barren";
    const json& B = biomes.value(R.biome, json::object());
    R.subType = pickName(B.value("subTypes", json::object()), seeds::child(s, 0, Purpose::SubType), rare);
    forced("subType", R.subType);
    // its land's kind: the biome's weights, or its sub-type's own
    json tw = B.value("terrain", json::object());
    if (const json st = B.value("subTypes", json::object()).value(R.subType, json()); st.is_array() && st.size() > 2 && st[2].is_object()) tw = st[2];
    R.terrain = pickName(tw, seeds::child(s, 0, Purpose::TerrainKind));
    forced("terrain", R.terrain);
    R.rich = seeds::unit(seeds::child(s, 1, Purpose::Flags)) < num(K, "rich", 0.17);
    if (F.contains("rich")) R.rich = F.value("rich", false);
    const json& TK = terrainKinds().value("kinds", json::object());
    if (!TK.contains(R.terrain)) R.terrain = TK.empty() ? std::string() : TK.begin().key();
    const json kind = TK.value(R.terrain, json::object());
    // its sea
    const json water = B.value("water", json::array({0, 0, 0}));
    SeedStream ws(seeds::child(s, 0, Purpose::Sea));
    const double pSea = water.size() > 0 ? water[0].get<double>() : 0, pHigh = water.size() > 1 ? water[1].get<double>() : 0, pAll = water.size() > 2 ? water[2].get<double>() : 0;
    const double u1 = ws.f(), u2 = ws.f(), u3 = ws.f(), u4 = ws.f();
    R.fluid = B.value("fluid", std::string());
    if (!R.fluid.empty() && kind.value("sea", false) && u1 < pSea) R.sea = u3 < pAll ? "ocean" : u2 < (rare ? std::min(pHigh, 0.2) : pHigh) ? "high" : u4 < 0.3 ? "low" : "standard";
    forced("sea", R.sea);
    if (R.sea != "none" && R.fluid.empty()) R.fluid = "water";
    if (R.sea != "none") R.seaLevel = (int)std::lround(num(terrainKinds(), "datum", 120) + num(K.value("seaClasses", json::object()), R.sea.c_str(), 0));
    // flora, life, weather, hazards
    const json dens = K.value("levels", json::object()).value("density", json::array({0, 0.4, 0.7, 1.2}));
    R.floraLevel = pickIndex(B.value("flora", json::array({1, 1, 1, 1})), seeds::child(s, 0, Purpose::FloraLevel));
    R.lifeLevel = pickIndex(B.value("life", json::array({1, 1, 1, 1})), seeds::child(s, 0, Purpose::LifeLevel));
    R.floraDensity = dens[(size_t)R.floraLevel].get<float>(); R.lifeDensity = dens[(size_t)R.lifeLevel].get<float>();
    R.weather = pickName(B.value("weather", json::object()), seeds::child(s, 0, Purpose::Weather));
    R.stormy = (float)(seeds::unit(seeds::child(s, 1, Purpose::Weather)) < num(B, "stormy", 0) ? 1 : 0);
    static const std::map<std::string, std::string> STORMS = {{"dust", "dust"}, {"snow", "snow"}, {"clear_cold", "snow"}, {"ash", "dust"}, {"rain", "lightning"}, {"toxic", "dust"}};
    if (auto it = STORMS.find(R.weather); it != STORMS.end() && R.stormy > 0) R.storms = it->second;
    int hk = 0;
    const json hazards = B.value("hazards", json::object());
    for (auto& [h, p] : hazards.items())
      if (seeds::unit(seeds::child(s, (u64)hk++, Purpose::Hazard)) < p.get<double>()) R.hazards.push_back(h);
    // its card: the biome's archetype with the biome's own fields over it, resolved by the record's own stream
    json card = archetypes().value(B.value("archetype", std::string("barren")), json::object());
    const json over2 = B.value("card", json::object());
    for (auto& [k, v] : over2.items()) card[k] = v;
    SeedStream cs(seeds::child(s, 0, Purpose::Record));
    for (const char* k : {"kind", "air", "gravity", "temp", "rad", "dayDays", "sky", "radius"})
      if (card.contains(k)) card[k] = resolve(card[k], cs);
    card.erase("land"); card.erase("rings"); card.erase("weight");
    card["archetype"] = B.value("archetype", std::string("barren"));
    R.card = card;
    // the land
    R.land = terrainLand(kind, B, R, seeds::child(s, 0, Purpose::Land));
  }

  // ---- every palette's pick (a named world's own names first) ----
  {
    const json& P = paletteKinds();
    const json& B = biomes.value(R.biome, json::object());
    const json rules = B.value("palettes", json::object());
    const json named = over.is_object() ? over.value("palette", json::object()) : json::object();
    const bool odd = R.source == "rolled" && seeds::unit(seeds::child(s, 2, Purpose::Flags)) < (R.rare ? 0.3 : 0.06);
    for (auto& [kind, def] : P.items()) {
      const json rule = rules.value(kind, json::object());
      std::string from = rule.value("from", kind);
      if (!P.contains(from)) from = kind;
      const json& sw = P[from].value("swatches", json::array());
      if (sw.empty()) continue;
      std::vector<int> ok;
      int fixed = -1;
      if (named.contains(kind)) for (size_t i = 0; i < sw.size(); i++) if (sw[i].value("name", std::string()) == named[kind].get<std::string>()) fixed = (int)i;
      const json tags = rule.value("tags", json::array());
      for (size_t i = 0; i < sw.size(); i++) {
        const json t = sw[i].value("tags", json::array());
        const bool alien = std::find(t.begin(), t.end(), json("alien")) != t.end();
        bool pass = tags.empty() ? (!alien || odd) : false;
        for (auto& x : tags) if (std::find(t.begin(), t.end(), x) != t.end()) pass = true;
        if (pass) ok.push_back((int)i);
      }
      if (ok.empty()) for (size_t i = 0; i < sw.size(); i++) ok.push_back((int)i);
      const int idx = fixed >= 0 ? fixed : ok[(size_t)(seeds::child(s, kind, Purpose::Palette) % ok.size())];
      PaletteChoice c; c.from = from; c.index = idx; c.name = sw[(size_t)idx].value("name", std::string());
      for (auto& h : sw[(size_t)idx].value("ramp", json::array())) c.ramp.push_back(hexColour(h.get<std::string>()));
      if (sw[(size_t)idx].contains("climate")) { c.climateT = sw[(size_t)idx]["climate"][0].get<int>(); c.climateH = sw[(size_t)idx]["climate"][1].get<int>(); }
      R.palette[kind] = c;
    }
  }

  // ---- a rolled world's ground, climate, rock, caves, sea and resources ----
  if (R.source == "rolled") {
    const json& B = biomes.value(R.biome, json::object());
    const double datum = num(R.land, "datum", 120);
    // its ground by temperature and height bands
    {
      const json& G = K.value("grounds", json::object());
      json rows = json::object();
      for (const char* band : {"lake", "plains", "hills", "mountains"}) {
        json row = json::array();
        for (auto& g : B.value("grid", json::object()).value(band, json::array())) row.push_back(G.value(g.get<std::string>(), json::array({json::array({"stone", 2})})));
        rows[band] = row;
      }
      const json hb = K.value("heightBands", json::object());
      R.land["grid"] = {{"temps", K.value("tempBands", json::array())}, {"hills", std::max(datum, (double)R.seaLevel) + num(hb, "hills", 14)}, {"mountains", std::max(datum, (double)R.seaLevel) + num(hb, "mountains", 36)},
                        {"lake", R.seaLevel >= 0 ? (double)R.seaLevel : datum - 24}, {"rows", rows}};
      const json cl = K.value("climate", json::object());
      SeedStream r(seeds::child(s, 0, Purpose::Climate));
      const json t = R.card.value("temp", json::object());
      const double day = num(t, "day", 15), night = num(t, "night", 5);
      double drop = -60;
      if (cl.contains("poleDrop") && cl["poleDrop"].is_array()) drop = r.range(cl["poleDrop"][0].get<double>(), cl["poleDrop"][1].get<double>());
      R.land["climate"] = {{"temp", std::round((0.7 * day + 0.3 * night) * 10) / 10}, {"poleDrop", std::round(drop * 10) / 10}, {"altDrop", num(cl, "altDrop", 0.5)},
                           {"wander", num(cl, "wander", 7)}, {"wanderWidth", num(cl, "wanderWidth", 900)}, {"sea", R.seaLevel >= 0 ? R.seaLevel : (int)datum}};
    }
    R.land["rock"] = B.value("rock", json::array({json::array({"stone", 999})}));
    R.land["patches"] = B.value("patches", json::array());
    if (B.contains("caves")) R.land["caves"] = B["caves"];
    if (R.seaLevel >= 0 && !R.fluid.empty()) R.land["fluid"] = {{"block", R.fluid}, {"level", R.seaLevel}};
    if (auto it = R.palette.find("grass"); it != R.palette.end() && it->second.climateT >= 0) R.land["tint"] = {it->second.climateT, it->second.climateH};
    // resources: iron, the kind's own, the star's metal, the fuel, the deep finds; one tier dominant
    const json& RS = K.value("resources", json::object());
    const json& tiers = RS.value("tiers", json::object());
    {
      std::vector<double> w; int t = 1;
      for (auto& x : RS.value("dominant", json::array({1, 1, 1, 1}))) w.push_back(x.get<double>() * (1 + R.difficulty * (t++ - 1)));
      SeedStream r(seeds::child(s, 0, Purpose::Resources));
      R.dominantTier = std::max(0, r.weighted(w)) + 1;
    }
    auto add = [&](const std::string& block, int tier, double perMul) {
      const json T = tiers.value(std::to_string(std::clamp(tier, 1, 4)), json::object());
      PlanetResource p; p.block = block; p.tier = tier;
      p.from = std::clamp((int)std::lround(datum + num(T, "from", -60)), 5, 250); p.to = std::clamp((int)std::lround(datum + num(T, "to", 0)), p.from + 1, 252);
      p.per = std::round(num(T, "per", 2) * perMul * (tier == R.dominantTier ? num(RS, "rich", 4) : num(RS, "thin", 0.333)) * 100) / 100;
      p.size = (int)num(T, "size", 4);
      R.resources.push_back(p);
    };
    {   // iron: the build metal, on every world, never thinned below its own
      const json I = RS.value("iron", json::object());
      add(I.value("block", std::string("iron_ore")), 1, 1);
      PlanetResource& p = R.resources.back(); p.per = std::max(p.per, num(I, "per", 5)); p.size = I.value("size", p.size);
    }
    for (const json& o : B.value("resources", json::array())) add(o.value("block", std::string()), o.value("tier", 1), 1);
    // the star's metal (the open galaxy's: tools/port/items_space.py; the near six keep the ones they always had, so a
    // save's worlds come out as they did: "starMetalNear")
    const json& SM = a.ring > 0 && RS.contains("starMetalNear") ? RS["starMetalNear"] : RS.value("starMetal", json::object());
    if (const std::string m = SM.value(a.starClass, std::string()); !m.empty()) add(m, 2, 0.8);
    if (const std::string f = RS.value("fuel", json::object()).value(R.biome, std::string()); !f.empty()) add(f, 3, 1.4);
    int k = 0;
    for (const json& d : RS.value("deep", json::array())) {
      const double u = seeds::unit(seeds::child(s, (u64)k++, Purpose::Ores));
      bool ok = R.difficulty + 1e-6 >= num(d, "minDifficulty", 0) && u < num(d, "chance", 1);
      if (d.contains("rings")) ok = a.ring > 0 && u < num(d["rings"], std::to_string(a.ring).c_str(), 0);
      if (ok && std::none_of(R.resources.begin(), R.resources.end(), [&](const PlanetResource& r) { return r.block == d.value("block", std::string()); }))
        add(d.value("block", std::string()), d.value("tier", 4), 1);
    }
    json ores = json::array();
    for (const PlanetResource& p : R.resources) ores.push_back({{"block", p.block}, {"from", p.from}, {"to", p.to}, {"per", p.per}, {"size", p.size}, {"tier", p.tier}});
    R.land["ores"] = ores;
    // the four basics' deposits (gen/planet_gen.cpp "basics"): every world out in the open galaxy (the near six's land as
    // it always was; their basics come from their plants and rock: sim/space_basics.cpp)
    if (a.ring < 0) {
      json B = RS.value("basics", json::array());
      if (R.seaLevel >= 0 && R.fluid == "water") for (const json& e : RS.value("seaBasics", json::array())) B.push_back(e);   // (a sea's own: on its floor)
      R.land["basics"] = B;
    }
    // its own ground, plants, decor, creatures, boss and weather (gen/far_life.h)
    farLifeApply(R, a);
    settlementsApply(R, a);   // (its peoples and their settlements: gen/settlements.h)
  }
  return R;
}

const PlanetRecord* planetRecord(const std::string& key, i32 worldSeed) {
  static std::mutex mu;
  static std::map<std::pair<i32, std::string>, std::unique_ptr<PlanetRecord>> kept;   // (in memory only: never saved)
  const bool v2 = farLandVersion(key) == 2;   // (set foot on in this save before far life: its record without it)
  const std::string ck = v2 ? key + "#2" : key;
  {
    std::lock_guard<std::mutex> lk(mu);
    if (auto it = kept.find({worldSeed, ck}); it != kept.end()) return it->second.get();
  }
  PlanetAddress a;
  if (!planetAddressOf(key, worldSeed, a)) return nullptr;
  std::unique_ptr<PlanetRecord> R;
  if (v2) { NoFarLife off; R = std::make_unique<PlanetRecord>(rollPlanet(a)); }
  else R = std::make_unique<PlanetRecord>(rollPlanet(a));
  std::lock_guard<std::mutex> lk(mu);
  return kept.emplace(std::make_pair(worldSeed, ck), std::move(R)).first->second.get();
}

}  // namespace dq
