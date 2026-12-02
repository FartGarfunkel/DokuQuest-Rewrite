// gen/far_life.cpp — see far_life.h.
#include "gen/far_life.h"
#include "gen/space_bodies.h"
#include "common/seeds.h"
#include "core/registry.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <memory>
#include <mutex>
#include <set>
#include <unordered_map>

namespace dq {

namespace {

std::atomic<i32> g_seed{0};

double num(const json& j, const char* k, double d) { return j.is_object() && j.contains(k) && j[k].is_number() ? j[k].get<double>() : d; }

// a weighted pick over {name: weight}; "" when nothing weighs
std::string pickW(const json& weights, u64 seed, const std::set<std::string>& skip = {}) {
  std::vector<std::string> names; std::vector<double> w;
  for (auto& [k, v] : weights.items()) {
    if (skip.count(k)) continue;
    const double x = v.is_number() ? v.get<double>() : v.is_array() && !v.empty() && v[0].is_number() ? v[0].get<double>() : 0;
    names.push_back(k); w.push_back(x);
  }
  SeedStream r(seed);
  const int i = r.weighted(w);
  return i < 0 ? std::string() : names[(size_t)i];
}
// a weighted pick over [[name, weight, ...], ...]; -1 none
int pickRow(const json& rows, u64 seed, const std::set<std::string>& skip = {}) {
  std::vector<double> w;
  for (const json& r : rows) w.push_back(r.is_array() && r.size() >= 2 && !skip.count(r[0].get<std::string>()) ? r[1].get<double>() : 0);
  SeedStream s(seed);
  return s.weighted(w);
}

std::string hexOf(vec3 c) {
  char b[8]; snprintf(b, sizeof b, "#%02x%02x%02x", (int)std::lround(std::clamp(c.r, 0.f, 1.f) * 255), (int)std::lround(std::clamp(c.g, 0.f, 1.f) * 255), (int)std::lround(std::clamp(c.b, 0.f, 1.f) * 255));
  return b;
}
json rampJson(const std::vector<vec3>& r) { json a = json::array(); for (const vec3& c : r) a.push_back(hexOf(c)); return a; }

// the block names a world's land takes in place of the home ones (its ground family, its sands)
struct Swap { std::map<std::string, std::string> to; };
void swapIn(json& layers, const Swap& S) {   // [[block, depth], ...] or [{block...}, ...]
  if (!layers.is_array()) return;
  for (json& l : layers) {
    if (l.is_array() && !l.empty() && l[0].is_string()) { auto it = S.to.find(l[0].get<std::string>()); if (it != S.to.end()) l[0] = it->second; }
    else if (l.is_object() && l.contains("block") && l["block"].is_string()) { auto it = S.to.find(l["block"].get<std::string>()); if (it != S.to.end()) l["block"] = it->second; }
  }
}

// the roles' spawning: where, how often against the others, in groups of, by day or night
struct RoleWays { const char* where; double weight; int lo, hi; int time; };   // time: 0 any, 1 day, 2 night, 3 mostly night (half the kinds)
RoleWays waysOf(const std::string& role) {
  if (role == "grazer") return {"surface", 4, 3, 6, 1};
  if (role == "small") return {"surface", 3, 1, 3, 0};
  if (role == "giant") return {"surface", 1.2, 1, 2, 1};
  if (role == "hunter") return {"surface", 2, 1, 3, 3};
  if (role == "crawler") return {"surface", 2, 1, 2, 3};
  if (role == "flyer") return {"air", 2, 2, 4, 0};
  if (role == "swimmer") return {"water", 3, 2, 5, 0};
  if (role == "cave") return {"cave", 3, 1, 3, 0};
  if (role == "drifter") return {"surface", 2, 1, 3, 0};
  if (role == "rooted") return {"surface", 1.2, 1, 2, 0};
  return {"surface", 1, 1, 2, 0};
}

std::string syllables(SeedStream& r, int n) {
  static const char* SY[] = {"ka", "ve", "lor", "an", "tis", "mer", "os", "ul", "dra", "ne", "sha", "qui", "bel", "tor", "ix", "ae", "ren", "vo", "sel", "ma", "ith", "cor", "zan", "eph",
                             "gru", "mo", "thal", "wen", "yr", "op", "lu", "kesh"};
  std::string s;
  for (int k = 0; k < n; k++) s += SY[r.next() % (sizeof SY / sizeof *SY)];
  return s;
}

}  // namespace

const json& farLifeTable() {
  static const json T = [] { auto j = readJson(dataDir() / "space" / "far_life.json"); return j && j->is_object() ? *j : json::object(); }();
  return T;
}
void setFarLifeSeed(i32 seed) {
  // (another world: the last one's species are forgotten; each is made again for this one the first time it's asked for)
  if (seed != g_seed.exchange(seed)) {
    Registry& G = reg();
    for (json* t : {&G.mobs, &G.models}) if (t->is_object()) for (auto it = t->begin(); it != t->end();) { if (isFarSpeciesKey(it.key())) it = t->erase(it); else ++it; }
  }
}
i32 farLifeSeed() { return g_seed.load(); }
bool isFarSpeciesKey(const std::string& key) { return key.size() > 6 && key.compare(0, 4, "far_") == 0 && key.find('_', 4) != std::string::npos; }

std::atomic<bool> g_farOn{true};
void setFarLifeEnabled(bool on) { g_farOn = on; }

thread_local int t_noFar = 0;
NoFarLife::NoFarLife() { t_noFar++; }
NoFarLife::~NoFarLife() { t_noFar--; }

void farLifeApply(PlanetRecord& R, const PlanetAddress& a) {
  if (!g_farOn || t_noFar > 0) return;
  const json& T = farLifeTable();
  if (T.empty() || R.source != "rolled") return;
  const json& fams = T.value("families", json::object());
  const json B = T.value("biomes", json::object()).value(R.biome, json::object());
  const json ST = T.value("subTypes", json::object()).value(R.subType, json::object());
  const u64 s = R.seed;
  json far = json::object();

  // ---- its colours: the ground's family and the plants' (often the same), the flowers' ----
  const json famW = B.value("families", json::object({{"green", 1}}));
  std::string turfFam = pickW(famW, seeds::child(s, 0, Purpose::FarGround));
  if (!fams.contains(turfFam)) turfFam = fams.empty() ? std::string() : fams.begin().key();
  if (turfFam.empty()) return;
  std::string plantFam = seeds::unit(seeds::child(s, 1, Purpose::FarGround)) < 0.6 ? turfFam : pickW(famW, seeds::child(s, 2, Purpose::FarGround));
  if (!fams.contains(plantFam)) plantFam = turfFam;
  std::string flowerFam = seeds::unit(seeds::child(s, 3, Purpose::FarGround)) < 0.5 ? plantFam : pickW(famW, seeds::child(s, 4, Purpose::FarGround));
  if (!fams.contains(flowerFam)) flowerFam = plantFam;
  const json& TF = fams[turfFam];
  const json& PF = fams[plantFam];
  const json& FF = fams[flowerFam];
  far["turf"] = turfFam; far["plants"] = plantFam; far["flowers"] = flowerFam;

  // ---- its ground: the home world's Nether and End tiles, grass, moss and sand become its own ----
  {
    Swap S;
    const json turfs = TF.value("turf", json::array());
    const std::string turf = turfs.empty() ? std::string("grass") : turfs[(size_t)(seeds::child(s, 5, Purpose::FarGround) % turfs.size())].get<std::string>();
    const json sands = T.value("sands", json::array());
    std::string sandA = "sand", sandB = "red_sand";
    if (!sands.empty()) {   // (two sands of its own: the second a near kin of the first where it can)
      sandA = sands[(size_t)(seeds::child(s, 6, Purpose::FarGround) % sands.size())].value("block", std::string("sand"));
      sandB = sands[(size_t)(seeds::child(s, 7, Purpose::FarGround) % sands.size())].value("block", std::string("red_sand"));
    }
    const json ash = T.value("ash", json::array());
    const std::string ashB = ash.empty() ? std::string("coarse_dirt") : ash[(size_t)(seeds::child(s, 8, Purpose::FarGround) % ash.size())].get<std::string>();
    S.to = {{"grass", turf}, {"moss_block", TF.value("moss", turf)}, {"mycelium", TF.value("mycel", turf)}, {"warped_nylium", turf},
            {"crimson_nylium", fams[plantFam].value("mycel", turf)}, {"sculk", TF.value("moss", turf)}, {"end_stone", TF.value("crust", std::string("calcite"))},
            {"soul_soil", ashB}, {"soul_sand", ashB}, {"netherrack", TF.value("crust", std::string("tuff"))}, {"sand", sandA}, {"red_sand", sandB}};
    // (a cold dust world is a frost-bitten desert, not a snowfield: its coldest ground its second sand; a volcanic world's
    // plains its ash, not the home world's magma)
    if (R.biome == "arid") { S.to["snow_block"] = sandB; S.to["packed_ice"] = sandB; S.to["blue_ice"] = "sandstone"; }
    S.to["podzol"] = TF.value("moss", turf);   // (the home woods' litter: its own moss)
    if (R.biome == "volcanic") S.to["magma_block"] = ashB;
    // (on its ground's top only: the basalt flats of the pack's fine-grained smooth basalt, the mud its own mire)
    Swap top = S;
    if (const json mires = T.value("mires", json::array()); !mires.empty()) top.to["mud"] = mires[(size_t)(seeds::child(s, 9, Purpose::FarGround) % mires.size())].get<std::string>();
    const json flats = T.value("flats", json::object());   // (held: items() of a temporary runs off its end)
    for (auto& [k, v] : flats.items()) top.to[k] = v.get<std::string>();
    if (R.land.contains("grid") && R.land["grid"].contains("rows"))
      for (auto& [band, row] : R.land["grid"]["rows"].items()) for (json& cell : row) swapIn(cell, top);
    swapIn(R.land["patches"], S);
    swapIn(R.land["rock"], S);
    far["ground"] = {{"turf", turf}, {"sand", sandA}, {"sand2", sandB}};
  }

  // ---- its plants: a few of its kind's species, more and thicker the higher its flora level ----
  {
    json flora = json::array();
    const json pool = B.value("flora", json::object());
    const json lv = T.value("kindsByLevel", json::array());
    const int L = std::clamp(R.floraLevel, 0, 3);
    int nKinds = 0;
    if (lv.is_array() && (int)lv.size() > L) { SeedStream r(seeds::child(s, 0, Purpose::FarFlora)); nKinds = r.rangeInt(lv[(size_t)L][0].get<int>(), lv[(size_t)L][1].get<int>()); }
    std::set<std::string> chosen;
    std::vector<std::string> order;
    if (nKinds > 0 && pool.contains("blades")) { chosen.insert("blades"); order.push_back("blades"); }   // (ground cover first: the most of all)
    for (int k = 0; (int)order.size() < nKinds && k < 40; k++) {
      const std::string sp = pickW(pool, seeds::child(s, (u64)(10 + k), Purpose::FarFlora), chosen);
      if (sp.empty()) break;
      chosen.insert(sp); order.push_back(sp);
    }
    // (the reference's barest worlds still have their scrub: a dead world dry shrubs and a little cover)
    if (nKinds == 0 && order.empty()) for (const char* sp : {"shrub", "blades"}) order.push_back(sp);
    const double dens = std::max(0.25, (double)R.floraDensity) / 1.2 * num(ST, "flora", 1.0);
    for (const std::string& sp : order) {
      const json row = pool.value(sp, json::array({1, 1}));
      double per = row.size() > 1 ? row[1].get<double>() * dens : dens;
      const bool tree = sp.rfind("tree_", 0) == 0;
      if (tree) per *= num(ST, "trees", 1.0);
      per *= num(ST, sp.c_str(), 1.0);
      // (every kind it keeps is seen: a few to a chunk at the least; its ground cover and scrub enough that no world looks bare)
      per = std::max(per, tree ? 0.3 : sp == "blades" ? (L == 0 ? 5.0 : 14.0) : sp == "shrub" ? (L == 0 ? 1.2 : 2.5) : 0.6);
      const bool flowery = sp == "bloom" || sp == "glowhorn" || sp == "pod" || sp == "bulb";
      const json& F = flowery ? FF : PF;
      std::string block = tree ? F.value("trees", json::object()).value(sp.substr(5), std::string()) : F.value("flora", json::object()).value(sp, std::string());
      if (L == 0) block = fams.value(R.biome == "dead" ? std::string("dark") : std::string("pale"), json::object()).value("flora", json::object()).value(sp, block);   // (dry, dead scrub)
      if (block.empty()) continue;
      json e = {{"block", block}, {"on", "surface"}, {"per", std::round(per * 100) / 100}};
      if (sp == "blades") e["patch"] = json::array({90, -0.45});
      else if (tree) { e["patch"] = json::array({110, -0.2}); e["stack"] = sp == "tree_cap" ? json::array({3, 5}) : sp == "tree_tiers" ? json::array({4, 6}) : json::array({3, 5}); e["noCrater"] = true;
        if (R.seaLevel >= 0) e["above"] = R.seaLevel + 1; }
      else if (sp == "bloom" || sp == "bulb") { e["cluster"] = 3; if (per > 1.5) e["patch"] = json::array({70, 0.05}); }
      else if (sp == "spines" || sp == "fungus") e["stack"] = json::array({1, 3});
      else if (sp == "frond" || sp == "shrub") e["cluster"] = 2;
      if (per < 0.01) continue;
      flora.push_back(e);
    }
    R.land["flora"] = flora;
    far["flora"] = order;
  }

  // ---- its decor: the rock kit's densities for its kind, in the rock it's made of ----
  {
    json decor = json::array();
    const std::string kind = B.value("decor", std::string("living"));
    const json D = T.value("decor", json::object()).value(kind, json::object());
    std::string rockBlock = "stone";
    if (R.land.contains("rock") && R.land["rock"].is_array() && !R.land["rock"].empty() && R.land["rock"][0].is_array()) rockBlock = R.land["rock"][0][0].get<std::string>();
    std::string mat = T.value("rockOf", json::object()).value(rockBlock, std::string("stone"));
    const json rocks = T.value("rocks", json::object());
    if (!rocks.contains(mat)) mat = "stone";
    const json& RK = rocks[mat];
    const json shared = T.value("sharedDecor", json::object());
    const double m = num(ST, "decor", 1.0);
    for (auto& [piece, perJ] : D.items()) {
      const double per = perJ.get<double>() * (piece == "stones" || piece == "rock" ? 1.0 : m);
      std::string block;
      if (RK.contains(piece)) block = RK[piece].get<std::string>();
      else if (piece == "crystal") block = PF.value("crystal", std::string());
      else block = shared.value(piece, std::string());
      if (block.empty()) continue;
      json e = {{"block", block}, {"on", "surface"}, {"per", std::round(per * 100) / 100}};
      if (piece == "boulder") e["noCrater"] = true;
      if (piece == "spire") { e["stack"] = kind == "volcanic" ? json::array({1, 4}) : json::array({2, 5}); e["cluster"] = 2; e["patch"] = json::array({180, 0.15}); }
      if (piece == "crystal") { e["stack"] = json::array({1, 2}); e["cluster"] = 2; }
      if (piece == "snag") e["stack"] = json::array({2, 4});
      decor.push_back(e);
    }
    if (RK.contains("spire")) decor.push_back({{"block", RK["spire"]}, {"on", "cave"}, {"per", 4}, {"stack", json::array({1, 3})}});   // (its caves' stalagmites)
    R.land["decor"] = decor;
    far["rock"] = mat;

    // ---- its places to find (gen/far_sites.h): the grid's numbers for this world, more where more grows (as the
    // reference raises its buildings with the flora level), fewer monoliths on a dead world; its ruins in its own rock ----
    const json SI = T.value("sites", json::object());
    if (!SI.empty()) {
      json kinds = SI.value("kinds", json::object());
      const json deadKinds = SI.value("deadKinds", json::object());   // (held: items() of a temporary runs off its end)
      if (R.biome == "dead") for (auto& [k, w] : deadKinds.items()) kinds[k] = w;
      const json ch = SI.value("chance", json::array());
      const int L = std::clamp(R.floraLevel, 0, 3);
      json spec = {{"cell", SI.value("cell", 168)}, {"margin", SI.value("margin", 30)}, {"kinds", kinds},
                   {"chance", ch.is_array() && (int)ch.size() > L ? ch[(size_t)L].get<double>() : 0.6},
                   {"first", SI.value("first", json::object())}, {"second", SI.value("second", json::object())},
                   {"seed", (u32)seeds::child(s, 0x5173, Purpose::Places)}};
      if (RK.contains("rock")) spec["rock"] = RK["rock"];
      if (RK.contains("boulder")) spec["boulder"] = RK["boulder"];
      R.land["sites"] = spec;
    }
  }

  // ---- its creatures: a roster by its kind's ecosystem ----
  {
    json species = json::array(), life = json::array();
    const int L = std::clamp(R.lifeLevel, 0, 3);
    if (L > 0) {
      const std::string eco = pickW(T.value("archetypes", json::object()).value(R.biome, json::object({{"default", 1}})), seeds::child(s, 0, Purpose::FarFauna));
      const json roster = T.value("rosters", json::object()).value(eco.empty() ? std::string("default") : eco, json::object());
      const json bodies = T.value("bodies", json::object());
      const json parts = T.value("parts", json::object());
      const json sizes = T.value("sizes", json::object());
      const bool sea = R.sea != "none" && R.fluid == "water";
      std::set<std::string> used;
      int n = 0;
      // (the roles in a fixed order, so adding one to the table later moves no other world's creatures)
      static const char* ROLES[] = {"grazer", "small", "giant", "hunter", "crawler", "flyer", "swimmer", "cave", "drifter", "rooted"};
      for (const char* role : ROLES) {
        json range = roster.value(role, json());
        if (std::string(role) == "swimmer" && sea) range = json::array({1, 2});
        if (!range.is_array() || range.size() != 2) continue;
        SeedStream rr(seeds::child(s, std::string("count:") + role, Purpose::FarFauna));
        int count = rr.rangeInt(range[0].get<int>(), range[1].get<int>());
        if (L == 1 && count > 1) count--;   // (a low life level: fewer kinds)
        const json rows = bodies.value(role, json::array());
        for (int k = 0; k < count; k++) {
          const u64 ss = seeds::child(s, (u64)n * 7919 + 17, Purpose::Species);
          const int bi = pickRow(rows, ss, used);
          if (bi < 0) continue;
          const json row = rows[(size_t)bi];
          const std::string base = row[0].get<std::string>(), surface = row[2].get<std::string>(), cls = row[3].get<std::string>();
          used.insert(base);
          SeedStream r(ss ^ 0xA11E5);
          json sp = {{"key", "far_" + R.key + "_" + std::to_string(n)}, {"base", base}, {"role", role}, {"size", cls}};
          static const std::map<std::string, std::pair<double, double>> SCALE = {{"tiny", {0.75, 1.05}}, {"small", {0.85, 1.2}}, {"medium", {0.9, 1.3}}, {"large", {1.0, 1.4}}, {"huge", {1.5, 2.1}}};
          auto sc = SCALE.count(cls) ? SCALE.at(cls) : std::make_pair(0.9, 1.2);
          sp["scale"] = std::round(r.range(sc.first, sc.second) * 100) / 100;
          // the kit's parts on its back and head (none on fliers, swimmers, drifters and rooted ones: their bodies are their own)
          json pp = json::object();
          const std::string rs = role;
          if (rs != "flyer" && rs != "swimmer" && rs != "drifter" && rs != "rooted") {
            const std::string back = pickW(parts.value("back", json::object()), seeds::child(ss, "back", Purpose::Parts));
            const std::string crest = pickW(parts.value("crest", json::object()), seeds::child(ss, "crest", Purpose::Parts));
            if (!back.empty() && back != "none") pp["back"] = back;
            if (!crest.empty() && crest != "none" && rs != "crawler" && rs != "cave") pp["crest"] = crest;
            const std::string face = pickW(parts.value("face", json::object()), seeds::child(ss, "face", Purpose::Parts));
            const std::string tail = pickW(parts.value("tail", json::object()), seeds::child(ss, "tail", Purpose::Parts));
            if (!face.empty() && face != "none" && rs != "crawler" && rs != "cave") pp["face"] = face;
            if (!tail.empty() && tail != "none") pp["tail"] = tail;
          }
          sp["parts"] = pp;
          // the reference's way to an alien: parts of one body plan on another's (another animal's head, another's tail),
          // and the proportions pushed past any home animal's (a stilt-walker's legs, a long neck, a long low body)
          {
            const json R = T.value("recombine", json::object());
            const json heads = R.value("bodies", json::array());
            auto inList = [&](const json& a, const std::string& k) { for (const json& e : a) if (e.get<std::string>() == k) return true; return false; };
            SeedStream rc(ss ^ 0x2EC0);
            if (inList(heads, base) && heads.size() > 1) {
              const json noHead = R.value("noHead", json::array()), noTail = R.value("noTail", json::array()), groups = R.value("groups", json::object());
              // (from another kind of animal: a hoofed body takes a hunter's, a bear's or a reptile's head, never just another hoofed one's)
              std::string myGroup; for (auto& [g, list] : groups.items()) if (inList(list, base)) myGroup = g;
              auto donor = [&](const json& no) {
                std::vector<std::string> c;
                for (const json& e : heads) { const std::string d = e.get<std::string>(); bool same = false; if (!myGroup.empty() && groups.contains(myGroup)) same = inList(groups[myGroup], d); if (d != base && !same && !inList(no, d)) c.push_back(d); }
                return c.empty() ? std::string() : c[(size_t)(rc.next() % c.size())];
              };
              if (rc.chance(R.value("head", 0.85))) if (const std::string d = donor(noHead); !d.empty()) sp["head"] = d;
              if (base != "crocodile" && base != "kangaroo" && rc.chance(R.value("tail", 0.5))) if (const std::string d = donor(noTail); !d.empty()) sp["tailFrom"] = d;
              if (inList(R.value("stilts", json::array()), base) && rc.chance(R.value("stilt", 0.3))) sp["plan"] = "stilt";
            }
          }
          // its colours: the world's pick of its surface's palette (a kin swatch of it), or the world's own families (its
          // grass, its leaves, its flowers: alien), its belly the world's underbelly, its accent and glow the plants'
          const bool alienSkin = r.chance(R.rare || R.biome == "exotic" ? 0.8 : 0.5);
          json pal = json::object();
          if (!alienSkin) if (auto it = R.palette.find(surface); it != R.palette.end()) {
            const json& sw = paletteKinds().value(it->second.from, json::object()).value("swatches", json::array());
            std::vector<size_t> kin;
            const json myTags = it->second.index >= 0 && (size_t)it->second.index < sw.size() ? sw[(size_t)it->second.index].value("tags", json::array()) : json::array();
            for (size_t i = 0; i < sw.size(); i++) for (auto& t : sw[i].value("tags", json::array())) if (std::find(myTags.begin(), myTags.end(), t) != myTags.end()) { kin.push_back(i); break; }
            const size_t pick = kin.empty() ? (size_t)std::max(0, it->second.index) : kin[(size_t)(r.next() % kin.size())];
            if (pick < sw.size()) pal["main"] = sw[pick].value("ramp", json::array());
          }
          if (!pal.contains("main")) {
            static const char* FROM[] = {"turf", "leaf", "accent"};
            const json& Fm = r.chance(0.5) ? TF : (r.chance(0.5) ? PF : FF);
            pal["main"] = Fm.value("ramps", json::object()).value(FROM[r.next() % 3], json::array());
          }
          if (auto it = R.palette.find("underbelly"); it != R.palette.end()) pal["belly"] = rampJson(it->second.ramp);
          pal["accent"] = PF.value("ramps", json::object()).value("accent", json::array());
          pal["glow"] = PF.value("ramps", json::object()).value("glow", json::array());
          sp["palette"] = pal;
          sp["tier"] = R.tier;
          SeedStream nm(ss ^ 0x9A3E);
          sp["name"] = syllables(nm, 2);
          SeedStream sl(ss ^ 0x51DE);   // (its proportions: lanky or stocky, reaching or compact, long or short in the body)
          sp["sliders"] = {{"build", std::round(sl.range(-1, 1) * 100) / 100}, {"reach", std::round(sl.range(-1, 1) * 100) / 100}, {"length", std::round(sl.range(-1, 1) * 100) / 100}};
          const RoleWays W = waysOf(role);
          json e = {{"type", sp["key"]}, {"where", W.where}, {"weight", W.weight}, {"group", json::array({W.lo, W.hi})}};
          if (W.time == 1) e["day"] = true;
          if (W.time == 2 || (W.time == 3 && r.chance(0.5))) e["night"] = true;
          species.push_back(sp); life.push_back(e);
          n++;
        }
      }
    }
    far["species"] = species;
    R.card["life"] = life;
    far["eco"] = species.empty() ? "" : "rolled";
  }

  // ---- its boss: one or none, by its seed ----
  {
    const json BS = T.value("boss", json::object());
    const double chance = num(BS.value("chance", json::object()), R.biome.c_str(), 0.3);
    if (seeds::unit(seeds::child(s, 0, Purpose::Boss)) < chance) {
      SeedStream r(seeds::child(s, 1, Purpose::Boss));
      const json rows = BS.value("bodies", json::array());
      const int bi = pickRow(rows, seeds::child(s, 2, Purpose::Boss));
      if (bi >= 0) {
        const std::string base = rows[(size_t)bi][0].get<std::string>();
        const json scR = BS.value("scale", json::array({2.2, 3.2}));
        json pal = {{"main", (r.chance(0.5) ? TF : PF).value("ramps", json::object()).value(r.chance(0.5) ? "leaf" : "turf", json::array())},
                    {"accent", PF.value("ramps", json::object()).value("accent", json::array())}, {"glow", PF.value("ramps", json::object()).value("glow", json::array())}};
        if (auto it = R.palette.find("underbelly"); it != R.palette.end()) pal["belly"] = rampJson(it->second.ramp);
        static const char* BACK[] = {"plates", "spines", "crystals"};
        const json titles = BS.value("titles", json::array({"the Warden of"}));
        json boss = {{"key", "far_" + R.key + "_boss"}, {"base", base}, {"role", "boss"}, {"size", "huge"},
                     {"scale", std::round(r.range(scR[0].get<double>(), scR[1].get<double>()) * 100) / 100},
                     {"parts", {{"back", BACK[r.next() % 3]}, {"crest", "horns"}}}, {"palette", pal}, {"tier", R.tier},
                     {"title", titles[(size_t)(r.next() % titles.size())]}, {"name", "boss"}};
        // its lair: a ring of its world's spires some way out from where the ship sets you down, where it sleeps
        const json lr = BS.value("lair", json::array({170, 280}));
        const double ang = r.range(0, 6.2831853), dist = r.range(lr[0].get<double>(), lr[1].get<double>());
        const int lx = (int)std::lround(std::cos(ang) * dist), lz = (int)std::lround(std::sin(ang) * dist);
        const int wake = (int)num(BS, "wake", 14);
        boss["lair"] = {{"x", lx}, {"z", lz}, {"r", wake}, {"leash", (int)num(BS, "leash", 30)}};
        std::string spire = "far_spire_stone";
        if (const json rk = T.value("rocks", json::object()).value(far.value("rock", std::string("stone")), json::object()); rk.contains("spire")) spire = rk["spire"].get<std::string>();
        R.land["lair"] = {{"x", lx}, {"z", lz}, {"r", wake}, {"spire", spire}, {"bone", "fossil_skull"}, {"ribs", "fossil_ribs"}};
        far["boss"] = boss;
      }
    }
  }

  // ---- its weather (the timings: farStorm) ----
  far["stormKind"] = farStormKind(R);
  R.card["farLife"] = far;
}

// ------------------------------------------------------------------ the species as creature kinds
namespace {

const json* speciesSpec(const std::string& key, i32 seed, std::string& world, const PlanetRecord*& rec) {
  if (!isFarSpeciesKey(key)) return nullptr;
  const size_t us = key.rfind('_');
  if (us == std::string::npos || us <= 4) return nullptr;
  world = key.substr(4, us - 4);
  rec = planetRecord(world, seed);
  if (!rec || !rec->card.contains("farLife")) return nullptr;
  const json& far = rec->card["farLife"];
  if (far.contains("boss") && far["boss"].value("key", std::string()) == key) return &far["boss"];
  if (!far.contains("species")) return nullptr;
  const json& arr = far["species"];
  for (size_t i = 0; i < arr.size(); i++) if (arr[i].value("key", std::string()) == key) return &arr[i];
  return nullptr;
}

// the part a kit part sits on (its back) and its head, by the body's own names
std::string firstPart(const json& parts, std::initializer_list<const char*> names) {
  for (const char* n : names) for (const json& p : parts) if (p.value("name", std::string()) == n) return n;
  return "";
}
const json* partNamed(const json& parts, const std::string& n) { for (const json& p : parts) if (p.value("name", std::string()) == n) return &p; return nullptr; }

vec3 v3(const json& a) { return a.is_array() && a.size() >= 3 ? vec3(a[0].get<float>(), a[1].get<float>(), a[2].get<float>()) : vec3(0); }
json j3(vec3 v) { return json::array({std::round(v.x * 100000) / 100000, std::round(v.y * 100000) / 100000, std::round(v.z * 100000) / 100000}); }

// a kit part (blocks: pivot from its parent's, min/max about it)
void addPart(json& parts, const std::string& name, const std::string& parent, vec3 pivot, vec3 mn, vec3 mx, const std::string& tex, const std::string& pal, vec3 rest = vec3(0), bool glow = false) {
  json p = {{"name", name}, {"parent", parent}, {"pivot", j3(pivot)}, {"min", j3(mn)}, {"max", j3(mx)}, {"tex", tex}, {"pal", pal}, {"farPart", true}};
  if (rest != vec3(0)) p["rest"] = j3(rest);
  if (glow) p["glow"] = true;
  parts.push_back(p);
}

}  // namespace

// ---- pose sliders (the reference's: proportions that vary together, so two kinds on one body plan look related but not
// alike): build -1..1 (lanky: long legs, a slimmer body, a smaller head; stocky the other way), reach -1..1 (a long neck
// and tail, a bigger head). The legs' new length lifts or lowers the body so its feet stay on the ground. Only on four-legged
// bodies whose pictures are the game's own tiles (a pack skin sets its own boxes) ----
namespace {
bool slidable(const json& model, const std::string& modelKey) {
  static const std::set<std::string> SKINNED = {"wolf", "cow", "pig", "sheep", "chicken", "spider", "cave_spider", "bee", "slime", "stone_mite", "iron_golem", "enderman", "ghast",
                                                "lion", "lioness"};   // (and a mane that would open where the body narrows)
  return model.value("rig", std::string()) == "quad" && !SKINNED.count(modelKey) && !SKINNED.count(model.value("packBase", std::string()));
}
// another animal's part and all that hangs from it (its head: ears, horns, a trunk, a jaw; its tail) in place of this
// one's: rooted where this one's was, turned as it was, sized to it; pictures and all (each part keeps its own tiles; the
// whole creature is recoloured together, so the borrowed head wears the world's colours like the rest)
void transplant(json& model, const json& donor, const std::string& root) {
  json& parts = model["parts"];
  auto parentOf = [](const json& q) { return q.contains("parent") && q["parent"].is_string() ? q["parent"].get<std::string>() : std::string(); };
  auto subtree = [&](const json& list, const std::string& r) {
    std::set<std::string> in{r};
    for (int g = 0; g < 8; g++) for (const json& q : list) if (in.count(parentOf(q))) in.insert(q.value("name", std::string()));
    return in;
  };
  const json* mine = nullptr; for (const json& q : parts) if (q.value("name", std::string()) == root) mine = &q;
  const json* theirs = nullptr; for (const json& q : donor["parts"]) if (q.value("name", std::string()) == root) theirs = &q;
  if (!mine || !theirs) return;
  const json anchor = *mine;
  const vec3 mn = v3(anchor["max"]) - v3(anchor["min"]), dn = v3((*theirs)["max"]) - v3((*theirs)["min"]);
  const float k = root == "head" ? std::clamp((mn.y + mn.x) / std::max(0.01f, dn.y + dn.x), 0.65f, 1.5f)
                                 : std::clamp(std::max({mn.x, mn.y, mn.z}) / std::max(0.01f, std::max({dn.x, dn.y, dn.z})), 0.3f, 1.2f);   // (a tail no longer than its own)
  const std::set<std::string> gone = subtree(parts, root), take = subtree(donor["parts"], root);
  json kept = json::array();
  std::set<std::string> names;
  for (const json& q : parts) if (!gone.count(q.value("name", std::string()))) { kept.push_back(q); names.insert(q.value("name", std::string())); }
  for (const json& q0 : donor["parts"]) {
    const std::string n = q0.value("name", std::string());
    if (!take.count(n) || names.count(n)) continue;
    json q = q0;
    q["min"] = j3(v3(q0["min"]) * k); q["max"] = j3(v3(q0["max"]) * k);
    if (n == root) { q["parent"] = anchor.contains("parent") ? anchor["parent"] : json(); q["pivot"] = anchor["pivot"]; if (anchor.contains("rest")) q["rest"] = anchor["rest"]; else q.erase("rest"); }
    else if (parentOf(q0) == root) {   // (what grows from it set a little into it: this body's shaper rounds the borrowed head its own way)
      const vec3 c = (v3((*theirs)["min"]) + v3((*theirs)["max"])) * 0.5f * k;
      q["pivot"] = j3(c + (v3(q0["pivot"]) * k - c) * 0.82f);
    } else q["pivot"] = j3(v3(q0["pivot"]) * k);
    q["borrowed"] = true;
    if (n.rfind("eye", 0) == 0 && parentOf(q0) == root) q["name"] = "v_eye_" + n;   // (its eyes set onto this body's shaping of the head, as trappings are)
    kept.push_back(q);
  }
  parts = kept;
}
void applySliders(json& model, float build, float reach, float length = 0, bool stilt = false) {
  json& parts = model["parts"];
  // (the head keeps its size: its eyes and ears sit on its shaped surface; a tail only grows a little, so a long one never
  // drags through the ground mid-stride; a stilt-walker's legs half as long again and more, its neck long to reach down)
  const float L = stilt ? 1.45f + 0.15f * (build * 0.5f + 0.5f) : 1 + 0.17f * build, G = 1 - 0.14f * build, H = 1,
              N = stilt ? 1.6f + 0.3f * (reach * 0.5f + 0.5f) : 1 + (reach > 0 ? 0.6f : 0.25f) * reach, T = 1 + (reach < 0 ? 0.25f : 0.06f) * reach,
              Z = std::max(1 + (length > 0 ? 0.3f : 0.18f) * length, 0.92f + 0.8f * (L - 1));   // (never so short its legs meet mid-stride)
  std::map<std::string, size_t> at; for (size_t i = 0; i < parts.size(); i++) at[parts[i].value("name", std::string())] = i;
  auto parentOf = [&](const json& q) { return q.contains("parent") && q["parent"].is_string() ? q["parent"].get<std::string>() : std::string(); };
  auto rootOf = [&](size_t i) { std::string n = parts[i].value("name", std::string()); for (int g = 0; g < 16; g++) { const std::string pn = parentOf(parts[at[n]]); if (pn.empty() || !at.count(pn)) break; n = pn; } return n; };
  auto inLeg = [&](size_t i) { const std::string r = rootOf(i); return r.rfind("leg", 0) == 0 && parentOf(parts[at[r]]).empty(); };
  auto scaleBox = [&](json& q, vec3 k) { const vec3 a = v3(q["min"]) * k, b = v3(q["max"]) * k; q["min"] = j3(a); q["max"] = j3(b); };
  auto scaleKids = [&](const std::string& par, vec3 k) { for (json& q : parts) if (parentOf(q) == par) q["pivot"] = j3(v3(q["pivot"]) * k); };
  // the feet's lowest point (each leg's chain: its pivots down, its box's bottom), model space
  auto feetLow = [&]() {
    float low = 1e9f;
    for (size_t i = 0; i < parts.size(); i++) if (inLeg(i)) {
      float y = v3(parts[i]["pivot"]).y; std::string pn = parentOf(parts[i]);
      for (int g = 0; g < 16 && !pn.empty() && at.count(pn); g++) { y += v3(parts[at[pn]]["pivot"]).y; pn = parentOf(parts[at[pn]]); }
      low = std::min(low, y + v3(parts[i]["min"]).y);
    }
    return low;
  };
  const float low0 = feetLow();
  if (low0 > 1e8f) return;
  for (size_t i = 0; i < parts.size(); i++) {
    json& q = parts[i];
    const std::string n = q.value("name", std::string());
    if (inLeg(i)) {   // longer or shorter (and as much thicker or thinner, so its knee still meets), under a narrower or wider body
      const float W = 1 + 0.8f * (L - 1);
      scaleBox(q, vec3(W, L, W));
      if (parentOf(q).empty()) { vec3 pv = v3(q["pivot"]); pv.x *= G; pv.z *= Z; q["pivot"] = j3(pv); }
      else { vec3 pv = v3(q["pivot"]); pv.y *= L; q["pivot"] = j3(pv); }
    } else if (n == "body") {   // slimmer or stouter, longer or shorter, its underside kept on the tops of its legs
      const float y0 = v3(q["min"]).y;
      scaleBox(q, vec3(G, G, Z)); scaleKids(n, vec3(G, G, Z));
      vec3 pv = v3(q["pivot"]); pv.y += y0 * (1 - G) - (std::fabs(G - 1) > 0.01f ? 0.6f / 16 : 0.f); q["pivot"] = j3(pv);
    } else if (n == "head" && H != 1) { scaleBox(q, vec3(H)); scaleKids(n, vec3(H)); }
    else if (n == "neck") { scaleBox(q, vec3(1, N, 1)); scaleKids(n, vec3(1, N, 1)); }
    else if (n.rfind("tail", 0) == 0) { const vec3 e = glm::abs(v3(q["max"]) - v3(q["min"])); vec3 k(1); k[e.x >= e.y && e.x >= e.z ? 0 : e.y >= e.z ? 1 : 2] = T; scaleBox(q, k); }
  }
  const float delta = low0 - feetLow();   // (set down on the ground again)
  for (json& q : parts) if (parentOf(q).empty()) { vec3 pv = v3(q["pivot"]); pv.y += delta; q["pivot"] = j3(pv); }
  for (const char* f : {"hipY", "height", "bodyY"}) if (model.contains(f) && model[f].is_number()) model[f] = model[f].get<float>() + delta * 16;
  if (model.contains("legH") && model["legH"].is_number()) model["legH"] = model["legH"].get<float>() * L;
}
}  // namespace

bool farSpeciesJson(const std::string& key, i32 seed, json& mob, json& model) {
  std::string world; const PlanetRecord* rec = nullptr;
  const json* spp = speciesSpec(key, seed, world, rec);
  if (!spp) return false;
  const json& sp = *spp;
  const json& T = farLifeTable();
  const Registry& G = reg();
  const std::string base = sp.value("base", std::string());
  if (!G.mobs.is_object() || !G.mobs.contains(base)) return false;
  const json& bm = G.mobs[base];
  const std::string modelKey = bm.value("model", base);
  // (the game's own body of it: where a body imported on this computer replaced it, the own one the low-poly look draws)
  const bool own = G.ownModels.is_object() && G.ownModels.contains(modelKey);
  if (!own && (!G.models.is_object() || !G.models.contains(modelKey))) return false;
  const bool boss = sp.value("role", std::string()) == "boss";
  const float scale = sp.value("scale", 1.f);

  // ---- the model: the body's own, its pictures its own (the pack's skin, the game's tiles) turned to the palettes ----
  model = own ? G.ownModels[modelKey] : G.models[modelKey];
  if (!model.contains("packBase") || model["packBase"].get<std::string>().empty()) model["packBase"] = modelKey;
  if (!model.contains("lowPolyAs") || model["lowPolyAs"].get<std::string>().empty())   // (its body's shaper: a look's model, "llama_cream", is the llama's)
    model["lowPolyAs"] = modelKey != base && modelKey.rfind(base + "_", 0) == 0 ? json(base) : model["packBase"];
  model["farPalette"] = sp.value("palette", json::object());
  model["scale"] = std::round(model.value("scale", 1.0) * scale * 1000) / 1000;
  if (slidable(model, modelKey)) {   // another animal's head and tail on it (the reference's recombined parts), then its proportions
    for (const char* slot : {"head", "tailFrom"}) if (sp.contains(slot) && sp[slot].is_string()) {
      const std::string d = sp[slot].get<std::string>();
      const std::string dm = G.mobs.contains(d) ? G.mobs[d].value("model", d) : d;
      const json* donor = G.ownModels.is_object() && G.ownModels.contains(dm) ? &G.ownModels[dm] : G.models.is_object() && G.models.contains(dm) ? &G.models[dm] : nullptr;
      if (donor && slidable(*donor, dm)) transplant(model, *donor, std::string(slot) == "head" ? "head" : "tail");
    }
    if (sp.contains("sliders")) {
      float build = sp["sliders"].value("build", 0.f);
      if (modelKey == "crocodile" || modelKey == "kangaroo") build = std::max(0.f, build);   // (its tail rests near the ground already)
      applySliders(model, build, sp["sliders"].value("reach", 0.f), sp["sliders"].value("length", 0.f), sp.value("plan", std::string()) == "stilt");
    }
  }
  json& parts = model["parts"];
  const std::string backN = firstPart(parts, {"body", "thorax", "torso", "seg2", "cube"}), headN = firstPart(parts, {"head"});
  const json* back0 = backN.empty() ? nullptr : partNamed(parts, backN);
  const json* head0 = headN.empty() ? nullptr : partNamed(parts, headN);
  const bool back = back0 != nullptr, head = head0 != nullptr;   // (their boxes read now: the parts added below move the list)
  const vec3 backMn = back ? v3((*back0)["min"]) : vec3(0), backMx = back ? v3((*back0)["max"]) : vec3(0);
  const vec3 headMn = head ? v3((*head0)["min"]) : vec3(0), headMx = head ? v3((*head0)["max"]) : vec3(0);
  const json kp = sp.value("parts", json::object());
  const float P = 1.f / 16;
  if (back && kp.contains("back")) {
    const vec3 mn = backMn, mx = backMx, n = mx - mn;
    const float big = std::max(1.f, n.x / (7 * P));
    const std::string k = kp["back"].get<std::string>();
    const int cnt = k == "sail" || k == "shell" ? 1 : 3;
    for (int i = 0; i < cnt; i++) {
      const float z = mn.z + n.z * (i + 0.5f) / cnt;
      if (k == "plates") { const float w = n.x * 0.55f; addPart(parts, "v_plate" + std::to_string(i), backN, vec3(0, mx.y - 0.2f * P, z), vec3(-w / 2, 0, -1.2f * P * big), vec3(w / 2, 0.9f * P * big, 1.2f * P * big), "turtle_shell", "accent", vec3(-0.35f, 0, 0)); }
      else if (k == "spines") addPart(parts, "v_spine" + std::to_string(i), backN, vec3((i - 1) * 0.6f * P * big, mx.y - 0.2f * P, z), vec3(-0.35f, 0, -0.35f) * P * big, vec3(0.35f, 2.6f - 0.4f * i, 0.35f) * P * big, "goat_horn", "accent", vec3(-0.4f, 0, 0));
      else if (k == "crystals") addPart(parts, "v_crystal" + std::to_string(i), backN, vec3((i - 1) * 0.9f * P * big, mx.y - 0.2f * P, z), vec3(-0.8f, 0, -0.8f) * P * big, vec3(0.8f, 2.6f - 0.5f * i, 0.8f) * P * big, "amethyst_block", "glow", vec3((i - 1) * 0.25f, 0, (i - 1) * 0.2f), true);
      else if (k == "sail") addPart(parts, "v_sail", backN, vec3(0, mx.y - 0.2f * P, (mn.z + mx.z) / 2), vec3(-0.25f * P, 0, -n.z * 0.35f), vec3(0.25f * P, 3.2f * P * big, n.z * 0.35f), "turtle_shell", "accent");
      else if (k == "shell") addPart(parts, "v_shell", backN, vec3(0, mx.y - 0.4f * P, (mn.z + mx.z) / 2), vec3(-n.x * 0.55f, 0, -n.z * 0.45f), vec3(n.x * 0.55f, 1.6f * P * big, n.z * 0.45f), "turtle_shell", "accent");   // (a carapace draped over its back)
    }
  }
  if (head && kp.contains("crest")) {
    const vec3 mn = headMn, mx = headMx, n = mx - mn;
    const float big = std::max(1.f, n.x / (6 * P));
    const std::string k = kp["crest"].get<std::string>();
    if (k == "horns") for (int s : {1, -1}) addPart(parts, std::string("v_horn") + (s > 0 ? "R" : "L"), headN, vec3(s * n.x * 0.3f, mx.y - 0.3f * P, mn.z * 0.4f), vec3(-0.45f, 0, -0.45f) * P * big, vec3(0.45f, 2.6f, 0.45f) * P * big, "goat_horn", "accent", vec3(0.5f, 0, -s * 0.35f));
    else if (k == "feelers") for (int s : {1, -1}) addPart(parts, std::string("v_feeler") + (s > 0 ? "R" : "L"), headN, vec3(s * n.x * 0.22f, mx.y - 1.2f * P, mn.z + 1.0f * P), vec3(-0.25f, -0.8f, -0.25f) * P, vec3(0.25f, 3.4f, 0.25f) * P * big, "goat_horn", "accent", vec3(-0.6f, 0, -s * 0.3f));   // (rooted in the head: its rounded top is under the box's)
    else if (k == "frill") addPart(parts, "v_sail_frill", headN, vec3(0, mx.y - 0.2f * P, mx.z - 0.3f * P), vec3(-0.25f * P, 0, -n.z * 0.4f), vec3(0.25f * P, 2.4f * P * big, n.z * 0.3f), "turtle_shell", "accent", vec3(-0.5f, 0, 0));
    else if (k == "eyestalks") for (int s : {1, -1}) addPart(parts, std::string("v_feeler_eye") + (s > 0 ? "R" : "L"), headN, vec3(s * n.x * 0.28f, mx.y - 1.2f * P, mn.z + n.z * 0.35f), vec3(-0.35f, -0.8f, -0.35f) * P, vec3(0.35f, 4.2f, 0.35f) * P * big, "amethyst_block", "glow", vec3(-0.25f, 0, -s * 0.45f), true);
    else if (k == "fin") addPart(parts, "v_sail_fin", headN, vec3(0, mx.y - 0.3f * P, (mn.z + mx.z) * 0.5f), vec3(-0.25f * P, 0, -n.z * 0.45f), vec3(0.25f * P, 2.0f * P * big, n.z * 0.5f), "turtle_shell", "accent");
  }
  if (head && kp.contains("face")) {   // tusks out of the jaw, or mandibles closing in front of the mouth
    const vec3 mn = headMn, mx = headMx, n = mx - mn;
    const float big = std::max(1.f, n.x / (6 * P));
    const std::string k = kp["face"].get<std::string>();
    if (k == "tusks") for (int s : {1, -1}) addPart(parts, std::string("v_horn_tusk") + (s > 0 ? "R" : "L"), headN, vec3(s * n.x * 0.3f, mn.y + 0.8f * P, mn.z + 1.2f * P), vec3(-0.4f, -0.6f, -0.4f) * P, vec3(0.4f, 3.0f, 0.4f) * P * big, "goat_horn", "belly", vec3(-1.95f, 0, -s * 0.25f));
    else if (k == "mandibles") for (int s : {1, -1}) addPart(parts, std::string("v_horn_mand") + (s > 0 ? "R" : "L"), headN, vec3(s * n.x * 0.32f, mn.y + 0.9f * P, mn.z + 1.0f * P), vec3(-0.45f, -0.6f, -0.45f) * P, vec3(0.45f, 2.4f, 0.45f) * P * big, "goat_horn", "accent", vec3(-1.5f, 0, -s * 0.7f));
  }
  if (kp.contains("tail")) if (const std::string tn = firstPart(parts, {"tail"}); !tn.empty()) {   // spikes along its tail, or a club at its end
    const json* t = partNamed(parts, tn);
    const vec3 mn = v3((*t)["min"]), mx = v3((*t)["max"]), n = mx - mn;
    int ax = 0; for (int a : {1, 2}) if (n[a] > n[ax]) ax = a;
    const std::string k = kp["tail"].get<std::string>();
    if (k == "spikes") for (int i = 0; i < 3; i++) { vec3 at = (mn + mx) * 0.5f; at[ax] = mn[ax] + n[ax] * (0.25f + 0.25f * i); at.y = mx.y - 0.3f * P; addPart(parts, "v_spine_tail" + std::to_string(i), tn, at, vec3(-0.3f, -0.4f, -0.3f) * P, vec3(0.3f, 2.0f - 0.3f * i, 0.3f) * P, "goat_horn", "accent", vec3(0.35f, 0, 0)); }
    else if (k == "club") { vec3 at = (mn + mx) * 0.5f; at[ax] = (n[ax] >= 0 ? mx[ax] : mn[ax]) - 0.6f * P; addPart(parts, "v_club", tn, at, vec3(-1.3f) * P, vec3(1.3f) * P, "turtle_shell", "accent"); }
  }
  if (!kp.empty()) model["post"] = "";   // (no sitting pose with things on its back)

  // ---- the creature kind: the body's own ways, its role's temper, health and bite by size and danger ----
  mob = bm;
  for (const char* k : {"variantDefs", "variants", "spawnIn", "spawnInWater", "spawnDim", "tame", "farm", "food", "carry", "carryScale", "ride", "mount", "endLands", "paintedNether",
                        "startingSystem", "lands", "tint", "prey", "special", "lifeKit", "planetLife", "kit", "herdOf", "breed", "milk", "shear", "wool", "egg", "saddle"})
    mob.erase(k);
  mob["model"] = key;
  const std::string role = sp.value("role", std::string());
  const std::string cls = sp.value("size", std::string("medium"));
  const json sz = T.value("sizes", json::object()).value(cls, json::array({22, 3, 6}));
  const int tier = std::clamp(sp.value("tier", 3), 1, 6);
  const json th = T.value("tierHp", json::array()), td = T.value("tierDamage", json::array());
  const double hpM = th.is_array() && (int)th.size() > tier ? th[(size_t)tier].get<double>() : 1, dmM = td.is_array() && (int)td.size() > tier ? td[(size_t)tier].get<double>() : 1;
  double hp = sz[0].get<double>() * hpM * (role == "hunter" ? 1.2 : 1);
  double dmg = sz[1].get<double>() * dmM;
  mob["w"] = std::round(bm.value("w", 0.5) * scale * 1000) / 1000;
  mob["h"] = std::round(bm.value("h", 1.0) * scale * 1000) / 1000;
  mob["xp"] = (int)std::lround(sz[2].get<double>() * (1 + 0.25 * (tier - 1)));
  if (role == "grazer" || role == "small" || role == "giant") { mob["hostile"] = false; mob["grazer"] = role != "small"; mob["herd"] = role == "grazer"; if (!mob.contains("skittish")) mob["skittish"] = cls == "huge" ? 0 : 12; mob.erase("damage"); if (role == "giant") { mob["retaliates"] = true; mob["damage"] = std::round(dmg * 10) / 10; } }
  else if (role == "hunter") { mob["hostile"] = true; mob["ai"] = "predator"; mob["damage"] = std::round(dmg * 10) / 10; }
  else if (role == "crawler" || role == "cave" || role == "rooted") { if (mob.value("hostile", false) || role == "crawler") { mob["hostile"] = true; mob["damage"] = std::round(std::max(1.0, dmg) * 10) / 10; } }
  else if (role == "drifter") { mob["damage"] = std::round(std::max(1.0, dmg * 0.6) * 10) / 10; }
  if (role == "rooted") {   // a hostile plant (sim/planet_flora.cpp): its tell, then its bite, its burst or its sting, by its world
    const std::string bio = rec->biome;
    mob["plantKind"] = bio == "volcanic" || bio == "arid" ? "thistle" : bio == "toxic" || bio == "fungal" || bio == "exotic" ? "burst" : "snap";
    mob["speed"] = 0; mob["noPush"] = true; mob["knockResist"] = 1; mob["hostile"] = true;
    if (mob["plantKind"] == "thistle") mob["fireImmune"] = true;
  }
  if (boss) {
    const json BS = T.value("boss", json::object());
    const json huge = T.value("sizes", json::object()).value("huge", json::array({90, 7, 25}));
    hp = huge[0].get<double>() * hpM * num(BS, "hp", 8);
    dmg = huge[1].get<double>() * dmM * num(BS, "damage", 2.2) / 2.0;
    // (a fighter, not a beast: the beasts' "predator" way hunts prey animals, leaves players be and runs when hurt, so a
    // world's boss had wandered off from whoever woke it and never struck: the first-hour pass's balance test)
    mob["boss"] = true; mob["hostile"] = true; mob.erase("ai"); mob.erase("skittish"); mob.erase("prey"); mob.erase("pack"); mob["retaliates"] = true;
    mob["damage"] = std::round(dmg * 10) / 10; mob["knockResist"] = 0.9; mob["noPush"] = true;
    mob["xp"] = 120 + 40 * tier; mob["speed"] = std::max(1.6, bm.value("speed", 2.0) * 0.9);
    const BodyCard* wc = bodyCard(world);
    mob["label"] = sp.value("title", std::string("the Warden of")) + " " + (wc ? wc->name : world);
  } else {
    std::string nm = sp.value("name", std::string("creature"));
    mob["label"] = std::string(std::string("aeiou").find(nm[0]) != std::string::npos ? "an " : "a ") + nm;
  }
  mob["hp"] = (int)std::lround(hp);
  json drops = json::array();
  const int hides = cls == "tiny" ? 0 : cls == "small" ? 1 : cls == "medium" ? 2 : cls == "large" ? 3 : 4;
  if (role != "rooted" && role != "drifter") { drops.push_back({"alien_meat", 0, std::max(1, hides), 0.8}); drops.push_back({"alien_hide", 0, std::max(1, hides), 0.6}); }
  static const std::map<std::string, json> PD = {{"plates", {"shell_plate", 1, 2, 0.8}}, {"spines", {"alien_quill", 1, 3, 0.7}}, {"crystals", {"amethyst_shard", 1, 2, 0.6}},
                                                 {"horns", {"alien_horn", 1, 2, 0.6}}, {"frill", {"alien_hide", 0, 1, 0.5}}, {"feelers", {"alien_hide", 0, 1, 0.3}}, {"sail", {"alien_hide", 1, 1, 0.6}},
                                                 {"shell", {"shell_plate", 1, 3, 0.8}}, {"eyestalks", {"glow_organ", 0, 1, 0.5}}, {"fin", {"alien_hide", 0, 1, 0.5}}, {"tusks", {"alien_horn", 1, 2, 0.7}},
                                                 {"mandibles", {"alien_horn", 0, 2, 0.6}}, {"spikes", {"alien_quill", 1, 2, 0.6}}, {"club", {"alien_horn", 0, 1, 0.5}}};
  for (auto& [slot, v] : kp.items()) if (auto it = PD.find(v.get<std::string>()); it != PD.end()) drops.push_back(it->second);
  if (role == "rooted") drops.push_back({"fungal_mould", 1, 2, 0.8});
  if (role == "drifter") drops.push_back({"glow_organ", 0, 1, 0.5});
  if (boss) { drops.push_back({"heart_crystal", 1, 1, 1}); drops.push_back({"alien_horn", 2, 4, 1}); drops.push_back({"shell_plate", 2, 5, 1}); drops.push_back({"amethyst_shard", 3, 8, 1}); }
  json ok = json::array();
  for (const json& d : drops) if (G.item(d[0].get<std::string>())) ok.push_back(d);
  mob["drops"] = ok;
  mob["spaceLife"] = true;
  mob["farLife"] = {{"world", world}, {"role", role}, {"base", base}};
  return true;
}

bool ensureFarSpecies(const std::string& key) {
  Registry& G = reg();
  if (G.mobs.is_object() && G.mobs.contains(key) && G.models.is_object() && G.models.contains(key)) return true;
  json mob, model;
  if (!farSpeciesJson(key, g_seed.load(), mob, model)) return false;
  G.models[key] = model;
  G.mobs[key] = mob;
  return true;
}

// ------------------------------------------------------------------ the weather
int farStormKind(const PlanetRecord& R) {
  if (R.storms == "dust") return 1;
  if (R.storms == "snow") return 2;
  if (R.storms == "lightning") return 3;
  static const std::map<std::string, int> K = {{"dust", 1}, {"ash", 1}, {"toxic", 1}, {"hot", 1}, {"snow", 2}, {"clear_cold", 2}, {"rain", 3}};
  auto it = K.find(R.weather);
  return it == K.end() ? 0 : it->second;
}

float farStorm(const PlanetRecord& R, i64 day, double time, int& kind, float* warnIn) {
  kind = farStormKind(R);
  if (warnIn) *warnIn = 0;
  if (!kind) return 0;
  const json W = farLifeTable().value("weather", json::object());
  const json C = W.value(R.stormy > 0 ? "stormy" : "calm", json::object());
  const json wait = C.value("wait", json::array({900, 2400})), last = C.value("last", json::array({120, 180}));
  const double w0 = wait[0].get<double>(), w1 = wait[1].get<double>(), l0 = last[0].get<double>(), l1 = last[1].get<double>();
  const double warning = num(W, "warning", 25);
  // (the reference: calm worlds 900-2,400 s between 120-180 s storms, stormy ones 120-620 s between 150-320 s, a 25 s warning,
  // 20 s to build and to fade): a chain of cycles from the world's first moment, each a wait then a storm, both rolled for
  // that cycle; where the chain had got to is kept per world on each thread (time mostly runs forward)
  struct Cyc { i64 k = 0; double start = 0; };
  thread_local std::unordered_map<u64, Cyc> at;
  const double t = (double)day * 1200.0 + time;
  Cyc& c = at[R.seed];
  if (t < c.start) c = Cyc{};
  float storm = 0;
  for (int guard = 0; guard < 100000; guard++) {
    SeedStream r(seeds::child(R.seed, (u64)c.k, Purpose::FarWeather));
    const double ws = r.range(w0, w1), len = r.range(l0, l1), hard = 0.65 + 0.35 * r.f();
    const double begin = c.start + ws, end = begin + len;
    if (t < end) {
      const double into = t - begin;
      if (into >= 0) storm = (float)(std::min({into / 20.0, (len - into) / 20.0, 1.0}) * hard);
      else if (warnIn && -into <= warning) *warnIn = (float)-into;
      break;
    }
    c.start = end; c.k++;
  }
  return storm;
}

}  // namespace dq
