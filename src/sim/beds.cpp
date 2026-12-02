// sim/beds.cpp — a bed anywhere (sim/beds.h): the night where a bed lies, the morning it wakes to, your spawn there.
#include "sim/beds.h"
#include "sim/catchup.h"
#include "sim/celestial.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/rules.h"
#include "sim/system_model.h"
#include "gen/space_bodies.h"
#include "world/dims.h"
#include <algorithm>
#include <cmath>

namespace dq {

namespace {
constexpr double STEP = DAY_LEN / 240;       // the sunrise looked for this often (five clock seconds)
// the daylight a sun's height gives (sim/rules.cpp daylight: the same curve), the night it makes, and the morning you wake
// to (a little lighter than the night's edge, so you don't wake into it)
float lightOf(float h) { const float t = std::clamp((h + 0.2f) / 0.45f, 0.f, 1.f); return 0.2f + 0.8f * t * t * (3 - 2 * t); }
bool nightOf(float h) { return lightOf(h) < 0.45f; }
bool morningOf(float h) { return lightOf(h) >= 0.55f; }
// the home world's sky `ahead` clock seconds on (its clock, seed and rules are all it's made from: sim/celestial.h)
float homeSunAhead(const Level& lv, double ahead) {
  LevelInfo i; i.seed = lv.info.seed; i.rules = lv.info.rules; i.day = lv.info.day; i.time = lv.info.time + ahead;
  while (i.time >= DAY_LEN) { i.time -= DAY_LEN; i.day++; }
  return homeSunHeight(i);
}
// the builder's row moves so far (sim/ship_builder.cpp; read only: the ship's record is the ship's to make)
const json& rowShifts(const Level& lv) {
  static const json none = json::array();
  const json& D = lv.info.data;
  if (!D.is_object() || !D.contains("ship") || !D["ship"].is_object() || !D["ship"].contains("rowShifts") || !D["ship"]["rowShifts"].is_array()) return none;
  return D["ship"]["rowShifts"];
}
}

std::string bedSkyOf(const Level&, int realm) {
  if (realm == REALM_MAIN || realm == REALM_SHIP || isStationRealm(realm)) return "";
  const BodyCard* b = bodyOfRealm(realm);
  return b ? b->key : std::string();
}

float bedSunHeight(const Level& lv, int realm, double ahead) {
  const std::string key = bedSkyOf(lv, realm);
  if (!key.empty()) {
    glm::dvec3 c; glm::dmat3 M; double r;
    if (placeSkyFrame(lv.info, key, c, M, r, ahead)) return (float)(M * glm::normalize(-c)).y;
  }
  return ahead == 0 ? homeSunHeight(lv) : homeSunAhead(lv, ahead);
}

bool bedNightAt(const Level& lv, int realm, double ahead) {
  if (bedSkyOf(lv, realm).empty() && ahead == 0) return isNightForSleep(lv);   // (the home world's hours: as ever)
  return nightOf(bedSunHeight(lv, realm, ahead));
}

double bedSecondsToMorning(const Level& lv, int realm) {
  for (double a = STEP; a < BED_LONGEST_NIGHT; a += STEP) if (morningOf(bedSunHeight(lv, realm, a))) return a;
  return BED_LONGEST_NIGHT;
}

std::string bedDayLine(const Level& lv, int realm) {
  const std::string key = bedSkyOf(lv, realm);
  if (const BodyCard* b = key.empty() ? nullptr : bodyCard(key)) return "Spawn point set. You can only sleep in " + b->name + "'s night.";
  if (realm == REALM_SHIP) return "Spawn point set. The ship keeps the home world's hours: you can sleep in its night.";
  if (isStationRealm(realm)) return "Spawn point set. The station keeps the home world's hours: you can sleep in its night.";
  return "Spawn point set. You can only sleep at night.";
}

void bedSetSpawn(Level& lv, Player& p, ivec3 bed) {
  p.spawnPoint = vec3(bed.x + 0.5f, bed.y + 0.6f, bed.z + 0.5f);
  p.spawnRealm = p.realm;
  if (!p.stats.is_object()) p.stats = json::object();
  if (p.realm == REALM_SHIP) p.stats["bedRows"] = (int)rowShifts(lv).size();   // (the builder's moves seen so far)
  else p.stats.erase("bedRows");
}

vec3 bedSpawnNow(Level& lv, Player& p) {
  if (p.spawnPoint.y < 0 || p.spawnRealm != REALM_SHIP || !p.stats.is_object() || !p.stats.contains("bedRows")) return p.spawnPoint;
  const json& S = rowShifts(lv);
  int seen = std::max(0, p.stats.value("bedRows", 0));
  for (; seen < (int)S.size(); seen++) {   // each a spine module in (dz > 0) or out (dz < 0): the rows from z0 aft move with it
    const json& s = S[seen];
    if (!s.is_array() || s.size() < 2) continue;
    const int z0 = s[0].get<int>(), dz = s[1].get<int>();
    if (ifloor(p.spawnPoint.z) >= z0) p.spawnPoint.z += (float)dz;
  }
  p.stats["bedRows"] = seen;
  return p.spawnPoint;
}

double bedPassNight(Level& lv, const std::vector<Player*>& sleepers) {
  double skip = -1;
  for (const Player* p : sleepers) { const double d = bedSecondsToMorning(lv, p->realm); if (skip < 0 || d < skip) skip = d; }
  if (skip <= 0) skip = bedSecondsToMorning(lv, REALM_MAIN);
  const double from = lv.info.time;
  advanceSimClock(lv, playSecondsBetween(lv, from, from + skip));   // the night slept away still passes (sim/catchup.h)
  lv.info.time += skip;
  while (lv.info.time >= DAY_LEN) { lv.info.time -= DAY_LEN; lv.info.day++; }
  return skip;
}

} // namespace dq
