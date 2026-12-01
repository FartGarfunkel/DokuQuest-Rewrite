// sim/celestial.cpp — the home system's sky as orbits (sim/celestial.h)
#include "sim/celestial.h"
#include "sim/level.h"
#include "common/fs.h"
#include "common/noise.h"
#include <cmath>

namespace dq {

namespace {

struct PlanetDef { std::string key; float a = 1, incl = 0, size = 2, bright = 1; vec3 col{1}; int slot = 0; };   // slot: its start in the sky (its place in the list it was first in)
struct SystemDef {
  float yearDays = 28, tilt = 20, latitude = 32, equinoxDay = 3.5f;
  float moonSynodic = 8, moonIncl = 30, moonNodeDays = 150, moonSize = 14;
  std::vector<PlanetDef> planets;
};

const SystemDef& sys() {
  static const SystemDef S = [] {
    SystemDef s;
    auto r = readJson(dataDir() / "space" / "home_system.json");
    if (!r || !r->is_object()) { DQ_WARN("space: data/space/home_system.json missing (the sky keeps its own numbers)"); return s; }
    const json& j = *r;
    s.yearDays = j.value("yearDays", s.yearDays); s.tilt = j.value("tilt", s.tilt); s.latitude = j.value("latitude", s.latitude);
    s.equinoxDay = j.value("equinoxDay", s.equinoxDay);
    if (j.contains("moon") && j["moon"].is_object()) {
      const json& m = j["moon"];
      s.moonSynodic = m.value("synodicDays", s.moonSynodic); s.moonIncl = m.value("inclination", s.moonIncl);
      s.moonNodeDays = m.value("nodeDays", s.moonNodeDays); s.moonSize = m.value("size", s.moonSize);
    }
    if (j.contains("planets") && j["planets"].is_array()) for (const json& p : j["planets"]) if (p.is_object()) {
      PlanetDef d; d.key = p.value("key", std::string()); d.a = p.value("a", 1.f); d.incl = p.value("inclination", 0.f);
      d.size = p.value("size", 2.f); d.bright = p.value("bright", 1.f); d.slot = p.value("slot", (int)s.planets.size());
      if (p.contains("col") && p["col"].is_array() && p["col"].size() == 3) d.col = vec3(p["col"][0].get<float>(), p["col"][1].get<float>(), p["col"][2].get<float>());
      s.planets.push_back(d);
    }
    return s;
  }();
  return S;
}

constexpr double DEG = 3.14159265358979323846 / 180.0;
using dvec3 = glm::dvec3;

// a seed-fixed angle for one thing in the sky (where it started)
double startAngle(const LevelInfo& info, int salt) { return (hash32((i32)(info.seed & 0x7fffffff), (i32)(info.seed >> 31), salt, 77) % 100000) / 100000.0 * 2 * 3.14159265358979323846; }

// the ecliptic (the plane the home world goes round in, z its north) -> the world's own equator (z its north pole)
dvec3 toEquator(dvec3 e, double tilt) { return dvec3(e.x, e.y * std::cos(tilt) - e.z * std::sin(tilt), e.y * std::sin(tilt) + e.z * std::cos(tilt)); }

// the equator's frame -> the sky over the world at latitude lat, its stars turned by the local star time lst:
// x east, y up, z south
dvec3 toSky(dvec3 q, double lst, double lat) {
  const double ra = std::atan2(q.y, q.x), dec = std::asin(std::clamp(q.z / std::max(1e-12, glm::length(q)), -1.0, 1.0));
  const double H = lst - ra;
  const double east = -std::cos(dec) * std::sin(H);
  const double up = std::sin(lat) * std::sin(dec) + std::cos(lat) * std::cos(dec) * std::cos(H);
  const double north = std::cos(lat) * std::sin(dec) - std::sin(lat) * std::cos(dec) * std::cos(H);
  return dvec3(east, up, -north);
}

}  // namespace

bool realSkyOn(const Level& lv) { return realSkyOn(lv.info); }
bool realSkyOn(const LevelInfo& info) {
  const json& R = info.rules;
  return !(R.is_object() && R.contains("realSky") && R["realSky"] == false);
}

SkyView homeSkyView(const Level& lv, double ahead) { return homeSkyView(lv.info, ahead); }
HomeEphemeris homeEphemeris(const LevelInfo& info, double ahead) {
  const SystemDef& S = sys();
  HomeEphemeris E;
  const double secs = std::fmod(std::max(0.0, info.time), (double)DAY_LEN) + ahead;
  const double T = (double)info.day + secs / DAY_LEN;               // days, the world's own clock
  const double frac = std::fmod(secs / DAY_LEN, 1.0);                   // 0 dawn (the old), 0.25 noon, 0.5 dusk
  const double tilt = S.tilt * DEG, lat = S.latitude * DEG, year = std::max(1.f, S.yearDays);
  E.T = T;
  // the sun as seen from home: once round the year, the spring equinox at equinoxDay (the middle of spring)
  const double lsun = 2 * 3.14159265358979323846 * (T - S.equinoxDay) / year;
  E.yearPhase = (float)std::fmod(std::fmod((T - S.equinoxDay) / year, 1.0) + 1.0, 1.0);
  E.sunFromHome = dvec3(std::cos(lsun), std::sin(lsun), 0);
  const dvec3 sunEq = toEquator(E.sunFromHome, tilt);
  // the world turns: the sun's hour angle is the clock's own (noon at 0.25), and every other thing's comes from it
  const double raSun = std::atan2(sunEq.y, sunEq.x), Hsun = 2 * 3.14159265358979323846 * (frac - 0.25), lst = raSun + Hsun;
  {   // columns: where the equator's axes point in the sky; the plane's frame turned by the axis's tilt first
    const dvec3 ex = toSky(dvec3(1, 0, 0), lst, lat), ey = toSky(dvec3(0, 1, 0), lst, lat), ez = toSky(dvec3(0, 0, 1), lst, lat);
    E.eqToSky = glm::dmat3(ex, ey, ez);
    E.eclToSky = E.eqToSky * glm::dmat3(toEquator(dvec3(1, 0, 0), tilt), toEquator(dvec3(0, 1, 0), tilt), toEquator(dvec3(0, 0, 1), tilt));
  }
  // the moon: round the home world on a tilted orbit; full the night of day 0 and every synodic period after (as the old
  // phases were), its node drifting back round the year so its eclipses come in seasons of their own
  {
    const double syn = std::max(1.f, S.moonSynodic);
    const double lmoon = lsun + 3.14159265358979323846 + 2 * 3.14159265358979323846 * (T - 0.75) / syn;   // (full at midnight of day 0)
    const double node = startAngle(info, 11) - 2 * 3.14159265358979323846 * T / std::max(1.f, S.moonNodeDays);
    const double beta = S.moonIncl * DEG * std::sin(lmoon - node);
    E.moonFromHome = dvec3(std::cos(beta) * std::cos(lmoon), std::cos(beta) * std::sin(lmoon), std::sin(beta));
    E.moonElong = std::fmod(lmoon - lsun, 2 * 3.14159265358979323846); if (E.moonElong < 0) E.moonElong += 2 * 3.14159265358979323846;
    { const double i = S.moonIncl * DEG; E.moonPole = dvec3(std::sin(i) * std::sin(node), -std::sin(i) * std::cos(node), std::cos(i)); }   // (its orbit's north, the node turning it)
  }
  // the sibling planets: round the sun at their own distances (a year of a^1.5)
  for (size_t i = 0; i < S.planets.size(); i++) {
    const PlanetDef& P = S.planets[i];
    const double period = year * std::pow((double)std::max(0.05f, P.a), 1.5);
    const double ang = startAngle(info, 100 + P.slot) + 2 * 3.14159265358979323846 * T / period;
    const double inc = P.incl * DEG * std::sin(ang - startAngle(info, 200 + P.slot));
    E.planets.push_back((double)P.a * dvec3(std::cos(inc) * std::cos(ang), std::cos(inc) * std::sin(ang), std::sin(inc)));
    E.planetKeys.push_back(P.key);
  }
  return E;
}

SkyView homeSkyView(const LevelInfo& info, double ahead) {
  const SystemDef& S = sys();
  const HomeEphemeris E = homeEphemeris(info, ahead);
  SkyView v;
  v.yearPhase = E.yearPhase;
  const dvec3 sunEcl = E.sunFromHome;
  v.sunDir = vec3(glm::normalize(E.eclToSky * sunEcl));
  v.starRot = mat3(glm::transpose(E.eqToSky));   // the stars: a direction in the sky -> the equator's frame (they stand still in it)
  {
    const dvec3 moonEcl = E.moonFromHome;
    v.moonDir = vec3(glm::normalize(E.eclToSky * moonEcl));
    v.moonLit = (float)((1 - glm::dot(sunEcl, moonEcl)) * 0.5);
    // (the elongation round from new: 0 new, pi full; the phase numbered as the old was, 0 full and 4 new)
    v.moonPhase = ((int)std::lround(E.moonElong / (2 * 3.14159265358979323846) * 8) + 4) % 8;
    v.moonSize = S.moonSize;
    // eclipses: the billboards are 80 out, the sun 14 across (a disc of radius ~ 5 degrees), the moon moonSize
    const double rs = std::atan(7.0 / 80.0), rm = std::atan(S.moonSize * 0.5 * 12.0 / 16.0 / 80.0);
    const double sep = std::acos(std::clamp((double)glm::dot(v.sunDir, v.moonDir), -1.0, 1.0));
    if (sep < rs + rm) v.eclipse = (float)std::clamp((rs + rm - sep) / (2 * std::min(rs, rm)), 0.0, 1.0) * (float)std::min(1.0, (rm * rm) / (rs * rs));
    const double sepAnti = std::acos(std::clamp((double)glm::dot(-v.sunDir, v.moonDir), -1.0, 1.0)), shadow = rs * 1.4;
    if (sepAnti < shadow + rm) v.lunarEclipse = (float)std::clamp((shadow + rm - sepAnti) / (2 * rm), 0.0, 1.0);
  }
  // the sibling planets, seen from where home is now
  {
    const dvec3 home = -sunEcl;   // (home, 1 out from the sun)
    for (size_t i = 0; i < S.planets.size() && i < E.planets.size(); i++) {
      const PlanetDef& P = S.planets[i];
      const dvec3 rel = E.planets[i] - home;
      const double dist = glm::length(rel);
      SkyPlanet sp; sp.key = P.key; sp.col = P.col; sp.size = P.size;
      sp.dir = vec3(glm::normalize(E.eclToSky * (rel / dist)));
      // brighter close (an inner one near the far side of the sun is dimmer, and lost in its glare)
      sp.bright = P.bright * (float)std::clamp(std::pow(std::max(0.5, (double)P.a) / dist, 1.2), 0.25, 1.6);
      v.planets.push_back(sp);
    }
  }
  return v;
}

float homeSunHeight(const Level& lv) { return homeSunHeight(lv.info); }
float homeSunHeight(const LevelInfo& info) {
  if (!realSkyOn(info)) { const double f = std::fmod(info.time, (double)DAY_LEN) / DAY_LEN; return (float)std::sin(f * 2 * 3.14159265358979323846); }
  const SkyView v = homeSkyView(info);
  // (scaled so the noon sun of an equinox reads 1, as the old circle's did: the day's brightness keeps its old curve)
  static const float noonEq = [] { return (float)std::cos(sys().latitude * DEG); }();
  return v.sunDir.y / std::max(0.2f, noonEq);
}
int homeMoonPhase(const Level& lv) { return realSkyOn(lv) ? homeSkyView(lv).moonPhase : (int)(((lv.info.day % 8) + 8) % 8); }
float homeEclipse(const Level& lv) { return realSkyOn(lv) ? homeSkyView(lv).eclipse : 0.f; }

} // namespace dq
