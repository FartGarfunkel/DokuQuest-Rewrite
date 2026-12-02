// sim/system_model.cpp — see system_model.h
#include "gen/galaxy.h"
#include "sim/system_model.h"
#include "sim/space_places.h"
#include "sim/celestial.h"
#include "sim/level.h"
#include "gen/space_bodies.h"
#include "common/fs.h"
#include "common/noise.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <mutex>

namespace dq {

namespace {

constexpr double PI_D = 3.14159265358979323846, DEG = PI_D / 180.0;
using dvec3 = glm::dvec3;

vec3 hexCol(const json& j, vec3 d) {
  if (j.is_string()) {
    const std::string s = j.get<std::string>();
    if (s.size() == 7 && s[0] == '#') { const u32 v = (u32)std::stoul(s.substr(1), nullptr, 16); return vec3((v >> 16 & 255) / 255.f, (v >> 8 & 255) / 255.f, (v & 255) / 255.f); }
  }
  if (j.is_array() && j.size() >= 3) return vec3(j[0].get<float>(), j[1].get<float>(), j[2].get<float>());
  return d;
}

// ---- the kit's data (data/space/sky_kit.json) ----
struct Kit {
  std::string home = "amber";
  std::map<std::string, SkyPalette> palettes;
  std::map<std::string, std::vector<std::pair<std::string, int>>> byStar;
  std::map<std::string, AirSky> airs;
  std::map<std::string, BodyLook> looks;
  std::map<std::string, std::string> byArch, airByBody;
  std::map<std::string, std::vector<std::string>> airByArch;   // (a far world picks one by its own hash)
  json space = json::object(), rings = json::object();         // the ranges a system's nebulae and a world's rings roll in
};
const Kit& kit() {
  static const Kit K = [] {
    Kit k;
    auto r = readJson(dataDir() / "space" / "sky_kit.json");
    if (!r || !r->is_object()) { DQ_WARN("space: data/space/sky_kit.json missing (plain skies)"); return k; }
    const json& j = *r;
    k.home = j.value("home", k.home);
    if (j.contains("palettes")) for (auto& [key, p] : j["palettes"].items()) {
      SkyPalette s;
      s.top = hexCol(p.value("top", json()), s.top); s.mid = hexCol(p.value("mid", json()), s.mid); s.bottom = hexCol(p.value("bottom", json()), s.bottom);
      s.haze = hexCol(p.value("haze", json()), s.haze); s.light = hexCol(p.value("light", json()), s.light); s.sun = hexCol(p.value("sun", json()), s.sun);
      if (p.contains("nebula") && p["nebula"].is_array()) for (int i = 0; i < 3 && i < (int)p["nebula"].size(); i++) s.nebula[i] = hexCol(p["nebula"][i], vec3(0));
      k.palettes[key] = s;
    }
    if (j.contains("byStar")) for (auto& [star, list] : j["byStar"].items()) for (const json& e : list)
      if (e.is_array() && e.size() == 2) k.byStar[star].push_back({e[0].get<std::string>(), e[1].get<int>()});
    if (j.contains("airSkies")) for (auto& [key, a] : j["airSkies"].items()) {
      AirSky s; s.key = key; s.thick = a.value("thick", s.thick); s.clouds = a.value("clouds", s.clouds); s.custom = a.contains("day");
      auto set = [&](const char* n, AirSkySet& o) {
        if (!a.contains(n)) return;
        const json& q = a[n];
        o.upper = hexCol(q.value("upper", json()), o.upper); o.sky = hexCol(q.value("sky", json()), o.sky); o.solar = hexCol(q.value("solar", json()), o.solar);
        o.horizon = hexCol(q.value("horizon", json()), o.horizon); o.sun = hexCol(q.value("sun", json()), o.sun); o.fog = hexCol(q.value("fog", json()), o.fog);
        o.light = hexCol(q.value("light", json()), o.light);
      };
      set("day", s.day); set("dusk", s.dusk); set("night", s.night);
      k.airs[key] = s;
    }
    if (j.contains("looks")) for (auto& [key, l] : j["looks"].items()) {
      BodyLook b; b.key = key; b.type = l.value("type", b.type);
      if (l.contains("colours")) for (int i = 0; i < 4 && i < (int)l["colours"].size(); i++) b.col[i] = hexCol(l["colours"][i], b.col[i]);
      if (l.contains("air")) { b.air = hexCol(l["air"], vec3(0)); b.airThick = l.value("thick", 0.25f); }
      b.clouds = l.value("clouds", 0.f); b.caps = l.value("caps", 0.f); b.bandContrast = l.value("bandContrast", 1.f);
      if (l.contains("ramp")) for (const json& c : l["ramp"]) b.ramp.push_back(hexCol(c, vec3(0.5f)));
      if (l.contains("rings") && l["rings"].is_object()) {
        const json& g = l["rings"]; b.rings = true;
        b.ringIn = g.value("inner", b.ringIn); b.ringOut = g.value("outer", b.ringOut); b.ringAlpha = g.value("alpha", b.ringAlpha);
        if (g.contains("colours")) for (int i = 0; i < 2 && i < (int)g["colours"].size(); i++) b.ringCol[i] = hexCol(g["colours"][i], b.ringCol[i]);
      }
      u32 h = 2166136261u; for (char c : key) h = (h ^ (u8)c) * 16777619u; b.seed = h;
      k.looks[key] = b;
    }
    auto strMap = [&](const char* n, std::map<std::string, std::string>& o) { if (j.contains(n)) for (auto& [a, b] : j[n].items()) o[a] = b.get<std::string>(); };
    strMap("byArchetype", k.byArch); strMap("airByBody", k.airByBody);
    if (j.contains("airByArchetype")) for (auto& [a, b] : j["airByArchetype"].items()) {
      if (b.is_string()) k.airByArch[a] = {b.get<std::string>()};
      else if (b.is_array()) for (const json& e : b) if (e.is_string()) k.airByArch[a].push_back(e.get<std::string>());
    }
    if (j.contains("space") && j["space"].is_object()) k.space = j["space"];
    if (j.contains("rings") && j["rings"].is_object()) k.rings = j["rings"];
    return k;
  }();
  return K;
}

BodyLook lookOrPlain(const std::string& key) {
  const auto& L = kit().looks;
  auto it = L.find(key);
  if (it != L.end()) return it->second;
  BodyLook b; b.key = key.empty() ? "plain" : key; return b;
}

// a number in a [lo, hi] range of the kit's (or the default), by a 0..1 roll
float inRange(const json& R, const char* key, float roll, float lo, float hi) {
  if (R.contains(key) && R[key].is_array() && R[key].size() == 2) { lo = R[key][0].get<float>(); hi = R[key][1].get<float>(); }
  else if (R.contains(key) && R[key].is_number()) return R[key].get<float>();
  return lo + (hi - lo) * roll;
}
// a star system's space, rolled from its region's seed (and its palette's colours for the galaxy's band)
SpaceLook rollSpace(u32 seed, const SkyPalette& pal, u32 field = 0) {
  const json& R = kit().space;
  SpaceLook L; L.seed = field ? field : seed;   // (the clouds' field: the region's; their look: the star's own)
  int n = 0;
  auto roll = [&]() { return (hash32((i32)seed, n++, 0x5BACE, 17) & 0xFFFFFF) / 16777215.f; };
  L.freq = inRange(R, "freq", roll(), 1.75f, 2.5f); L.sparse = inRange(R, "sparse", roll(), 0.62f, 0.86f);
  L.wisp = inRange(R, "wisp", roll(), 0.2f, 0.95f); L.tendril = inRange(R, "tendril", roll(), 0.f, 4.5f);
  L.bright = inRange(R, "bright", roll(), 1.2f, 3.f); L.fog = inRange(R, "fog", roll(), 0.05f, 0.5f);
  L.turb = inRange(R, "turb", roll(), 0.25f, 2.f); L.distort = inRange(R, "distort", roll(), 0.01f, 0.2f);
  L.band = inRange(R, "band", roll(), 0.35f, 0.85f); L.centre = inRange(R, "centre", 0.f, 2.5f, 2.5f);
  // the great clouds' hearts: the region's (in the galaxy's frame, so neighbouring stars see the same ones)
  int nf = 0; const u32 fs = L.seed;
  auto froll = [&]() { return (hash32((i32)fs, nf++, 0x4EA27, 19) & 0xFFFFFF) / 16777215.f; };
  auto way = [&]() { const float z = froll() * 2 - 1, a = froll() * 6.2831853f, r = std::sqrt(std::max(0.f, 1 - z * z)); return vec3(r * std::cos(a), r * std::sin(a), z); };
  L.bandN = vec3(0, 1, 0);   // (the galaxy's own plane: y its north)
  L.bandCol = glm::mix(glm::mix(vec3(0.86f, 0.82f, 0.76f), pal.light, 0.35f), pal.nebula[1], 0.12f) * 0.75f;
  const int lo = R.contains("hearts") && R["hearts"].is_array() ? R["hearts"][0].get<int>() : 1, hi = R.contains("hearts") && R["hearts"].is_array() ? R["hearts"][1].get<int>() : 4;
  const int nh = lo + (int)(froll() * (hi - lo + 1)) % std::max(1, hi - lo + 1);
  for (int i = 0; i < 4; i++) { L.hearts[i] = way(); L.heartR[i] = i < nh ? 0.22f + 0.38f * froll() : 0.f; }
  return L;
}

// the turn from the galaxy's frame (y its north) to a system's (z its north): the system's plane tipped its own way
glm::dmat3 galaxyTurn(u32 h) {
  const double tilt = 0.35 + 0.9 * ((h & 0xFFFF) / 65535.0), spin = ((h >> 16) & 0xFFFF) / 65535.0 * 2 * PI_D, yaw = ((h * 2654435761u) >> 16) / 65535.0 * 2 * PI_D;
  // galaxy (x, y, z) -> a frame with z = the galaxy's north, then tipped by tilt about x and turned by spin, yaw
  const glm::dmat3 toZUp(1, 0, 0, 0, 0, 1, 0, -1, 0);   // (columns: x -> x, y -> z, z -> -y)
  auto rot = [](int axis, double a) { const double c = std::cos(a), s = std::sin(a); glm::dmat3 m(1);
    if (axis == 0) { m[1][1] = c; m[1][2] = s; m[2][1] = -s; m[2][2] = c; } else { m[0][0] = c; m[0][1] = s; m[1][0] = -s; m[1][1] = c; } return m; };
  return rot(2, spin) * rot(0, tilt) * rot(2, yaw) * toZUp;
}
// the region of the galaxy a star stands in (300 light-years a side): its nebulae's field comes from it, so neighbouring
// stars look out on the same great clouds
u32 regionSeed(const glm::dvec3& pos) {
  const int rx = (int)std::floor(pos.x / 300.0), ry = (int)std::floor(pos.y / 300.0), rz = (int)std::floor(pos.z / 300.0);
  return hash32(rx, ry, rz, 0x4E6105);
}

dvec3 poleOf(const json& p) {
  if (!p.is_object()) return dvec3(0, 0, 1);
  const double t = p.value("tilt", 0.0) * DEG, l = p.value("lon", 0.0) * DEG;
  return dvec3(std::sin(t) * std::cos(l), std::sin(t) * std::sin(l), std::cos(t));
}

// the equator's frame -> the sky over a land at latitude lat, its stars turned by the local star time lst (x east, y up,
// z south); the same rule as the home sky's (sim/celestial.cpp)
dvec3 toSky(dvec3 q, double lst, double lat) {
  const double ra = std::atan2(q.y, q.x), dec = std::asin(std::clamp(q.z / std::max(1e-12, glm::length(q)), -1.0, 1.0));
  const double H = lst - ra;
  const double east = -std::cos(dec) * std::sin(H);
  const double up = std::sin(lat) * std::sin(dec) + std::cos(lat) * std::cos(dec) * std::cos(H);
  const double north = std::cos(lat) * std::sin(dec) - std::sin(lat) * std::cos(dec) * std::cos(H);
  return dvec3(east, up, -north);
}

SystemModel buildHome() {
  SystemModel S; S.key = "home"; S.name = "the home system"; S.palette = kit().home;
  S.galPos = galaxyHomePos(); S.galToSys = galaxyTurn(0x40E5EEDu);
  S.space = rollSpace(0x40E5EEDu, skyPalette(S.palette), regionSeed(S.galPos));   // (the home system's space: the same in every world)
  S.space.sysToGal = glm::mat3(glm::transpose(S.galToSys)); S.space.coreDir = vec3(glm::normalize(-S.galPos));
  auto r = readJson(dataDir() / "space" / "home_system.json");
  const json j = r && r->is_object() ? *r : json::object();
  const double year = j.value("yearDays", 28.0);
  S.sunRadius = j.contains("sun") ? j["sun"].value("radius", 0.02) : 0.02;
  auto card = [](const std::string& k) { return bodyCard(k); };
  auto airOf = [&](const std::string& key, const BodyCard* c) -> std::string {
    if (key == "home") return "home";
    if (auto it = kit().airByBody.find(key); it != kit().airByBody.end()) return it->second;
    return c && c->skyKind == "thin" ? std::string("rust") : std::string();
  };
  {   // the home world
    SysBody b; b.key = "home"; b.name = "home"; b.orbit = SysBody::HOME; b.a = 1; b.period = year; b.dayDays = 1; b.landable = true;
    const json h = j.value("home", json::object());
    b.radius = h.value("radius", 0.02); b.look = lookOrPlain(h.value("look", std::string("home_world"))); b.air = "home";
    b.pole = dvec3(0, std::sin(j.value("tilt", 20.0) * DEG), std::cos(j.value("tilt", 20.0) * DEG));   // (its tilt, as the ephemeris turns it)
    S.bodies.push_back(b);
  }
  {   // its moon
    const json m = j.value("moon", json::object());
    SysBody b; b.key = "moon"; b.name = "the Moon"; b.orbit = SysBody::HOME_MOON; b.parent = 0;
    b.a = m.value("distance", 0.1423); b.radius = m.value("radius", 0.0093); b.look = lookOrPlain(m.value("look", std::string("grey_moon")));
    b.period = m.value("synodicDays", 8.3); b.locked = true; b.landable = card("moon") != nullptr;
    b.dayDays = card("moon") ? card("moon")->dayDays : b.period; b.air = airOf("moon", card("moon"));
    S.bodies.push_back(b);
  }
  if (j.contains("planets")) {
    int i = 0;
    for (const json& p : j["planets"]) {
      SysBody b; b.key = p.value("key", std::string()); b.name = b.key; b.orbit = SysBody::SIBLING; b.sibling = i++;
      b.a = p.value("a", 1.0); b.period = year * std::pow(std::max(0.05, b.a), 1.5); b.radius = p.value("radius", 0.01);
      b.look = lookOrPlain(p.value("look", std::string())); b.pole = poleOf(p.value("pole", json()));
      const BodyCard* c = card(b.key);
      b.landable = c != nullptr; b.dayDays = c ? c->dayDays : (b.look.type == "gas" ? 0.45 : 1.0); b.air = airOf(b.key, c);
      if (c) b.name = c->name;
      S.bodies.push_back(b);
    }
  }
  if (j.contains("moons")) for (const json& m : j["moons"]) {
    SysBody b; b.key = m.value("key", std::string()); b.name = b.key; b.orbit = SysBody::CIRCLE;
    b.parent = S.find(m.value("parent", std::string()));
    if (b.parent < 0) continue;
    b.a = m.value("distance", 0.05); b.radius = m.value("radius", 0.005); b.incl = m.value("inclination", 0.0) * DEG;
    b.look = lookOrPlain(m.value("look", std::string()));
    const BodyCard* c = card(b.key);
    b.landable = c != nullptr; b.dayDays = c ? c->dayDays : m.value("dayDays", 1.0); b.air = airOf(b.key, c);
    if (c) b.name = c->name;
    b.locked = m.value("locked", false);
    if (m.contains("landLat")) b.landLat = m.value("landLat", 14.0) * DEG;
    b.phase0 = m.value("parentHour", 0.0) * DEG;   // (locked: where its parent hangs; see systemPositions)
    b.period = b.locked ? 1.0 / (1.0 / std::max(0.05, b.dayDays) + 1.0 / std::max(0.05, S.bodies[b.parent].period)) : m.value("periodDays", 2.0);
    S.bodies.push_back(b);
  }
  return S;
}

// a far star's system, from its worlds' cards (gen/space_systems.cpp)
SystemModel buildFar(const StarSystem& st) {
  SystemModel S; S.key = st.key; S.name = st.name; S.starCol = st.starCol;
  const Kit& K = kit();
  {   // its sky's colours: a set its kind of star rolls (by its own hash); a kind of star no near one has, by its colour
      // (data/space/galaxy.json skyByClass)
    auto it = K.byStar.find(st.star);
    S.palette = K.home;
    std::vector<std::pair<std::string, int>> byClass;
    if (it == K.byStar.end())
      for (const json& e : galaxyData().value("skyByClass", json::object()).value(st.cls, json::array())) if (e.is_array() && e.size() == 2) byClass.push_back({e[0].get<std::string>(), e[1].get<int>()});
    const auto& list = it != K.byStar.end() ? it->second : byClass;
    if (!list.empty()) {
      int total = 0; for (auto& [k, w] : list) total += std::max(0, w);
      u32 nh = 2166136261u; for (char ch : st.name) nh = (nh ^ (u8)ch) * 16777619u;   // (the name comes from the galaxy's seed)
      int roll = total > 0 ? (int)(hash32((i32)nh, st.index, 0x5C1E5, 9) % (u32)total) : 0;
      for (auto& [k, w] : list) { if (roll < w) { S.palette = k; break; } roll -= w; }
    }
  }
  {   // its space: from its region's seed (the galaxy's: its name and place come from it)
    u32 nh = 2166136261u; for (char ch : st.name) nh = (nh ^ (u8)ch) * 16777619u;
    S.galPos = st.pos; S.galToSys = galaxyTurn(hash32((i32)nh, st.index, st.ring, 0x6A1));
    S.space = rollSpace(hash32((i32)nh, st.index, st.ring, 0x4E8), skyPalette(S.palette), regionSeed(st.pos));
    S.space.sysToGal = glm::mat3(glm::transpose(S.galToSys)); S.space.coreDir = glm::length(st.pos) > 1 ? vec3(glm::normalize(-st.pos)) : vec3(1, 0, 0);
    // its other suns: far out past its worlds, each its own colour (a class of its own, by its hash)
    for (int k = 1; k < st.suns && k < 3; k++) {
      const u32 hk = hash32((i32)nh, st.index, k, 0x5025);
      const double ang = (hk & 0xFFFF) / 65535.0 * 2 * PI_D, dist = 7.0 + 5.0 * k + ((hk >> 16) & 255) / 64.0, z = (((hk >> 24) & 255) / 255.0 - 0.5) * 2.0;
      Companion c; c.pos = dvec3(std::cos(ang) * dist, std::sin(ang) * dist, z);
      static const char* CLS[5] = {"amber", "red", "green", "blue", "violet"};
      const json& cl = galaxyData().value("classes", json::object()).value(CLS[(hk >> 8) % 5], json::object());
      c.col = glm::mix(hexCol(cl.value("tint", json()), vec3(1)), vec3(1), 0.45f);
      c.radius = 0.015 + 0.02 * (((hk >> 12) & 255) / 255.0);
      S.companions.push_back(c);
    }
  }
  // the star's own size: a dwarf small, a giant big
  S.sunRadius = st.star.find("giant") != std::string::npos ? 0.035 : st.star.find("dwarf") != std::string::npos ? 0.014 : 0.02;
  for (const std::string& wk : st.worlds) {
    const BodyCard* c = bodyCard(wk);
    if (!c) continue;
    SysBody b; b.key = wk; b.name = c->name; b.orbit = SysBody::CIRCLE; b.landable = true;
    b.a = c->orbitA > 0 ? c->orbitA : 0.5 + 0.7 * (double)S.bodies.size();
    b.period = 28.0 * std::pow(b.a, 1.5); b.phase0 = c->orbitPhase * DEG; b.incl = c->orbitIncl * DEG;
    if (!c->parent.empty()) {   // a moon (an open star's, gen/space_systems.cpp): round its planet, listed after it, a few days a turn
      b.parent = S.find(c->parent);
      if (b.parent < 0) continue;
      b.period = 2.0 + 30.0 * b.a;
    }
    b.radius = c->radius > 0 ? c->radius : 0.012; b.dayDays = c->dayDays;
    auto la = K.byArch.find(c->archetype);
    b.look = lookOrPlain(la != K.byArch.end() ? la->second : std::string("barren_rock"));
    // each world's own paint: its haze (or its dust) tints the kind's colours, and its key moves the pattern
    const vec3 tint = c->skyKind == "thin" ? c->haze : c->dust;
    if (glm::length(tint) > 0.05f) for (int i = 0; i < 3; i++) b.look.col[i] = glm::mix(b.look.col[i], tint * (i == 1 ? 0.7f : i == 2 ? 1.15f : 1.f), 0.45f);
    if (b.look.hasAir() && glm::length(c->haze) > 0.05f) b.look.air = glm::mix(b.look.air, c->haze, 0.5f);
    u32 h = b.look.seed; for (char ch : wk) h = (h ^ (u8)ch) * 16777619u; b.look.seed = h;
    if (c->skyKind == "thin") {   // its sky: one of its kind's, by its own hash
      auto aa = K.airByArch.find(c->archetype);
      b.air = aa != K.airByArch.end() && !aa->second.empty() ? aa->second[hash32((i32)h, 3, 0xA1, 5) % aa->second.size()] : std::string("rust");
    } else b.look.airThick = 0;
    {   // rings: an open star's worlds wear them as its own roll has it (gen/space_systems.cpp); a near star's about a third
        // of its worlds (giants more often); their edges, how solid and their bands' colours from the kit's ranges
      const json& R = K.rings;
      const float chance = b.look.type == "gas" ? R.value("gasChance", 0.7f) : R.value("chance", 0.3f);
      const size_t wi = S.bodies.size();
      int n = 0; auto roll = [&]() { return (hash32((i32)h, n++, 0x819C5, 23) & 0xFFFFFF) / 16777215.f; };
      const bool ringed = st.open ? (wi < st.ringed.size() && st.ringed[wi]) : roll() < chance;
      if (!b.look.rings && ringed) {
        b.look.rings = true;
        b.look.ringIn = inRange(R, "inner", roll(), 1.25f, 1.6f); b.look.ringOut = std::max(b.look.ringIn + 0.3f, inRange(R, "outer", roll(), 1.8f, 2.7f));
        b.look.ringAlpha = inRange(R, "alpha", roll(), 0.5f, 0.9f);
        const vec3 dust(0.72f, 0.68f, 0.62f);
        b.look.ringCol[0] = glm::mix(b.look.col[2], dust, 0.45f + 0.3f * roll()); b.look.ringCol[1] = glm::mix(b.look.col[1], dust * 0.7f, 0.4f + 0.3f * roll());
        // (a ringed world's axis is tipped so the rings show from its neighbours)
        const float tilt = 0.25f + 0.5f * roll(), lon = roll() * 6.2831853f;
        b.pole = dvec3(std::sin(tilt) * std::cos(lon), std::sin(tilt) * std::sin(lon), std::cos(tilt));
      }
    }
    S.bodies.push_back(b);
  }
  return S;
}

std::mutex g_mu;
std::map<std::pair<const void*, int>, std::unique_ptr<SystemModel>> g_far;   // by the galaxy's systems list and the star

}  // namespace

int SystemModel::find(const std::string& k) const { for (size_t i = 0; i < bodies.size(); i++) if (bodies[i].key == k) return (int)i; return -1; }

const SystemModel& homeSystem() { static const SystemModel S = buildHome(); return S; }

const SystemModel* systemByKey(const std::string& key) {
  if (key.empty() || key == "home") return &homeSystem();
  const auto& SS = starSystems();
  for (const StarSystem& st : SS) if (st.key == key) {
    std::lock_guard<std::mutex> lk(g_mu);
    auto id = std::make_pair((const void*)&SS, st.index);
    auto it = g_far.find(id);
    if (it == g_far.end()) it = g_far.emplace(id, std::make_unique<SystemModel>(buildFar(st))).first;
    return it->second.get();
  }
  if (const StarSystem* st = starSystem(key); st && st->open) {   // (an open star's: kept by the star itself, made once)
    std::lock_guard<std::mutex> lk(g_mu);
    auto id = std::make_pair((const void*)st, -1);
    auto it = g_far.find(id);
    if (it == g_far.end()) it = g_far.emplace(id, std::make_unique<SystemModel>(buildFar(*st))).first;
    return it->second.get();
  }
  return nullptr;
}

const SystemModel* systemOfPlace(const std::string& place) {
  if (const StarSystem* st = systemOfWorld(place)) return systemByKey(st->key);   // (a far world or a far station)
  return &homeSystem();
}

std::vector<dvec3> systemPositions(const SystemModel& S, const LevelInfo& info, double ahead) {
  std::vector<dvec3> P(S.bodies.size(), dvec3(0));
  const bool home = S.key == "home";
  HomeEphemeris E; if (home) E = homeEphemeris(info, ahead);
  const double T = home ? E.T : (double)info.day + (std::fmod(std::max(0.0, info.time), (double)DAY_LEN) + ahead) / DAY_LEN;
  // (bodies are listed parents first: a moon's place is its parent's plus its own)
  for (size_t i = 0; i < S.bodies.size(); i++) {
    const SysBody& b = S.bodies[i];
    const dvec3 base = b.parent >= 0 ? P[b.parent] : dvec3(0);
    switch (b.orbit) {
      case SysBody::HOME: P[i] = -E.sunFromHome; break;
      case SysBody::HOME_MOON: P[i] = base + b.a * E.moonFromHome; break;
      case SysBody::SIBLING: P[i] = b.sibling >= 0 && b.sibling < (int)E.planets.size() ? E.planets[b.sibling] : dvec3(b.a, 0, 0); break;
      default: {
        auto at = [&](double ang) { return base + b.a * dvec3(std::cos(ang), std::sin(ang) * std::cos(b.incl), std::sin(ang) * std::sin(b.incl)); };
        if (b.locked && b.parent >= 0) {
          // keeping one face to its parent: its orbit runs with its day, placed so the parent stands at the hour angle
          // phase0 over its landing ground (the sky frame puts the sun where the land's clock has it, seen from where the
          // moon really is: a few steps take up the sun's shift across its orbit, so the parent hangs quite still)
          const double sunWay = std::atan2(-base.y, -base.x);   // (the sun as its parent sees it)
          const double ang0 = sunWay - PI_D + 2 * PI_D * T / std::max(0.05, b.dayDays) - PI_D / 2 - b.phase0;
          double ang = ang0;
          for (int k = 0; k < 4; k++) { const dvec3 q = at(ang); ang = ang0 + std::remainder(std::atan2(-q.y, -q.x) - sunWay, 2 * PI_D); }
          P[i] = at(ang);
        } else P[i] = at(b.phase0 + 2 * PI_D * T / std::max(0.05, b.period));
      }
    }
  }
  return P;
}

bool placePosition(const std::string& place, const LevelInfo& info, dvec3& out, double ahead) {
  if (isSpacePlaceKey(place)) return spacePlacePosition(info, place, out, nullptr, ahead);   // (an asteroid field, a derelict: sim/space_places.h)
  const SystemModel* S = systemOfPlace(place);
  if (!S) return false;
  std::string k = place;
  if (const StarSystem* st = systemOfStation(place)) { if (st->worlds.empty()) return false; k = st->worlds[0]; }   // (a station is over its star's first world)
  if (k == "station") k = "home";
  const int i = S->find(k);
  if (i < 0) return false;
  out = systemPositions(*S, info, ahead)[i];
  return true;
}
double placeDistance(const std::string& a, const std::string& b, const LevelInfo& info) {
  if (systemOfPlace(a) != systemOfPlace(b)) return -1;
  dvec3 pa, pb;
  if (!placePosition(a, info, pa) || !placePosition(b, info, pb)) return -1;
  return glm::length(pa - pb);
}

const SkyPalette& skyPalette(const std::string& key) {
  static const SkyPalette plain;
  const auto& P = kit().palettes;
  auto it = P.find(key);
  return it != P.end() ? it->second : plain;
}
const AirSky* airSky(const std::string& key) { auto it = kit().airs.find(key); return it != kit().airs.end() ? &it->second : nullptr; }
const BodyLook* lookByKey(const std::string& key) { auto it = kit().looks.find(key); return it != kit().looks.end() ? &it->second : nullptr; }

glm::dmat3 worldSkyFrame(const dvec3& sunFromWorld, double dayFrac, const dvec3& poleIn, double LAT) {
  // the land stands LAT north of the world's equator (14 degrees for most; its axis `pole`: square to the system's plane), so the
  // sun crosses the sky the way the old fixed path had it: up in the east at dawn, high to the south at noon (0.25), down in
  // the west at dusk (0.5); the land's clock and the sun agree
  const dvec3 z = glm::normalize(poleIn);
  dvec3 x = dvec3(1, 0, 0) - z * z.x; if (glm::length(x) < 1e-6) x = dvec3(0, 1, 0) - z * z.y;
  x = glm::normalize(x);
  const dvec3 y = glm::cross(z, x);
  const glm::dmat3 toEq = glm::transpose(glm::dmat3(x, y, z));   // the system's frame -> the world's equator's
  const dvec3 s = toEq * sunFromWorld;
  const double ra = std::atan2(s.y, s.x), lst = ra + 2 * PI_D * (dayFrac - 0.25);
  return glm::dmat3(toSky(dvec3(1, 0, 0), lst, LAT), toSky(dvec3(0, 1, 0), lst, LAT), toSky(dvec3(0, 0, 1), lst, LAT)) * toEq;
}

bool placeSkyFrame(const LevelInfo& info, const std::string& placeIn, dvec3& centre, glm::dmat3& M, double& radius, double ahead) {
  const SystemModel* S = systemOfPlace(placeIn);
  if (!S) return false;
  std::string place = placeIn;
  if (const StarSystem* st = systemOfStation(placeIn)) place = st->worlds.empty() ? std::string() : st->worlds[0];
  if (place == "station" || place == "waystation") place = "home";
  const int o = S->find(place);
  if (o < 0) return false;
  const std::vector<dvec3> P = systemPositions(*S, info, ahead);
  const SysBody& me = S->bodies[o];
  centre = P[o]; radius = me.radius;
  if (me.orbit == SysBody::HOME) M = homeEphemeris(info, ahead).eclToSky;
  else {
    const double T = (double)info.day + (std::fmod(std::max(0.0, info.time), (double)DAY_LEN) + ahead) / DAY_LEN;
    const dvec3 pole = me.orbit == SysBody::HOME_MOON ? homeEphemeris(info, ahead).moonPole : me.pole;
    M = worldSkyFrame(glm::normalize(-P[o]), std::fmod(T / std::max(0.05, me.dayDays), 1.0), pole, me.landLat);
  }
  return true;
}

SystemSkyView systemSkyView(const LevelInfo& info, const std::string& placeIn, bool orbit, vec3 belowDir, float belowDist, const SkyTurn* turn) {
  if (isSpacePlaceKey(placeIn)) {   // an asteroid field or a derelict (sim/space_places.h): the eye there, the sky its world's land axes
    SkyTurn T; std::string body;
    if (spacePlaceSkyTurn(info, placeIn, T, body)) return systemSkyView(info, body, orbit, belowDir, belowDist, turn ? turn : &T);
  }
  SystemSkyView V;
  const SystemModel* S = systemOfPlace(placeIn);
  if (!S) S = &homeSystem();
  V.sys = S; V.orbit = orbit;
  std::string place = placeIn;
  if (const StarSystem* st = systemOfStation(placeIn)) place = st->worlds.empty() ? std::string() : st->worlds[0];
  if (place == "station") place = "home";
  int o = S->find(place);
  if (o < 0) o = S->key == "home" ? 0 : (S->bodies.empty() ? -1 : 0);
  V.here = o;
  const std::vector<dvec3> P = systemPositions(*S, info);
  const double T = (double)info.day + std::fmod(std::max(0.0, info.time), (double)DAY_LEN) / DAY_LEN;
  HomeEphemeris E; if (S->key == "home") E = homeEphemeris(info);
  // (home's moon turns about its tilted orbit's north, keeping its face to home; every other body about its own pole)
  auto poleOf = [&](const SysBody& b) { return b.orbit == SysBody::HOME_MOON ? E.moonPole : b.pole; };
  glm::dmat3 M(1);
  dvec3 eye(0);
  if (o >= 0) {
    const SysBody& me = S->bodies[o];
    eye = P[o];
    if (me.orbit == SysBody::HOME) M = E.eclToSky;
    else M = worldSkyFrame(glm::normalize(-P[o]), std::fmod(T / std::max(0.05, me.dayDays), 1.0), poleOf(me), me.landLat);
    if (orbit) {   // the ship: over the land, the world's centre belowDist of its radii away along belowDir
      V.belowDir = glm::normalize(belowDir); V.belowDist = belowDist;
      eye = P[o] - glm::transpose(M) * dvec3(V.belowDir) * (double)belowDist * me.radius;
    }
    if (!orbit && !me.air.empty()) V.air = airSky(me.air);
    V.herePole = vec3(glm::normalize(M * poleOf(me)));
  }
  if (turn) {   // (a ship of its own way in the sky: sim/station_dock.h): its eye, the sky turned with it, the world below found from there
    eye = turn->eye; M = turn->frame * M;
    if (o >= 0) {
      const SysBody& me = S->bodies[o];
      const dvec3 down = P[o] - eye;
      V.belowDist = (float)(glm::length(down) / std::max(1e-9, me.radius)); V.belowDir = vec3(glm::normalize(M * down));
      V.herePole = vec3(glm::normalize(M * poleOf(me)));
    }
  }
  V.eclToSky = mat3(M);
  V.eye = eye;
  const double sunDist = std::max(1e-6, glm::length(eye));
  V.sunDir = vec3(glm::normalize(M * (-eye / sunDist)));
  V.sunAngRadius = (float)std::atan(S->sunRadius / sunDist);
  V.systemUp = vec3(glm::normalize(M * dvec3(0, 0, 1)));
  V.pal = skyPalette(S->palette);
  V.sunCol = glm::mix(V.pal.sun, V.pal.sun * glm::normalize(S->starCol) * 1.7f, 0.5f);
  for (const Companion& c : S->companions) {
    const dvec3 rel = c.pos - eye; const double d = std::max(1e-6, glm::length(rel));
    SunSight o; o.dir = vec3(glm::normalize(M * (rel / d))); o.angRadius = (float)std::atan(c.radius / d); o.col = c.col;
    V.otherSuns.push_back(o);
  }
  for (size_t i = 0; i < S->bodies.size(); i++) {
    if ((int)i == o) continue;
    const SysBody& b = S->bodies[i];
    const dvec3 rel = P[i] - eye;
    const double d = glm::length(rel);
    if (d < 1e-9) continue;
    SkyBody sb; sb.index = (int)i; sb.dist = d;
    sb.dir = vec3(glm::normalize(M * (rel / d)));
    sb.angRadius = (float)std::atan(b.radius / d);
    sb.light = vec3(glm::normalize(M * glm::normalize(-P[i])));
    sb.pole = vec3(glm::normalize(M * poleOf(b)));
    sb.spin = (float)std::fmod(2 * PI_D * T / std::max(0.05, b.dayDays) + (b.look.seed % 628) / 100.0, 2 * PI_D);
    sb.lit = litShare(sb.dir, sb.light);
    sb.look = &b.look;
    V.bodies.push_back(sb);
  }
  std::sort(V.bodies.begin(), V.bodies.end(), [](const SkyBody& a, const SkyBody& b) { return a.dist > b.dist; });
  return V;
}

} // namespace dq
