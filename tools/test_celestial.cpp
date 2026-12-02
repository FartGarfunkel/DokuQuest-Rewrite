// tools/test_celestial.cpp — the home system's sky from its orbits (sim/celestial.h): the sun's path through the year, the
// days longer in summer, the moon's phases and its tilted orbit, eclipses now and then, the planets wandering, the stars
// turning, and all of it the same for the same world and clock. No GL, no world: a LevelInfo's clock and seed.
#include "sim/celestial.h"
#include "sim/level.h"
#include "core/init.h"
#include <cstdio>
#include <cmath>
#include <string>

using namespace dq;
static int passes = 0, fails = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }

static LevelInfo at(double day) {   // (day, with its fraction as the time of day)
  LevelInfo i; i.seed = 424242; i.day = (i64)std::floor(day); i.time = (day - std::floor(day)) * DAY_LEN; return i;
}
// the share of a day the sun is up, on a day
static float dayLength(double day) {
  int up = 0; const int N = 240;
  for (int k = 0; k < N; k++) if (homeSkyView(at(std::floor(day) + (k + 0.5) / N)).sunDir.y > 0) up++;
  return (float)up / N;
}
static float noonHeight(double day) { return homeSkyView(at(std::floor(day) + 0.25)).sunDir.y; }

int main(int argc, char** argv) {
  CoreOptions co; co.server = true; co.userDirOverride = "build/scratch/dq-test-celestial";
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) co.userDirOverride = argv[++i];
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  printf("[the sun through the year]\n");
  {
    const float spring = dayLength(3.5), summer = dayLength(10.5), autumn = dayLength(17.5), winter = dayLength(24.5);
    char b[200]; snprintf(b, sizeof b, "the sun's up longer in summer than winter, about half the day at the equinoxes (spring %.2f summer %.2f autumn %.2f winter %.2f)", spring, summer, autumn, winter);
    check(summer > 0.55f && winter < 0.45f && std::fabs(spring - 0.5f) < 0.04f && std::fabs(autumn - 0.5f) < 0.04f, b);
    const float hs = noonHeight(10.5), hw = noonHeight(24.5);
    snprintf(b, sizeof b, "it stands higher at noon in summer (%.2f) than in winter (%.2f)", hs, hw);
    check(hs > hw + 0.3f && hw > 0.2f, b);
    const SkyView dawn = homeSkyView(at(3 + 0.0)), noon = homeSkyView(at(3 + 0.25)), dusk = homeSkyView(at(3 + 0.5));   // (day 3: the equinox falls in it)
    snprintf(b, sizeof b, "at the equinox it rises in the east, stands to the south at noon and sets in the west (dawn x %.2f, noon z %.2f, dusk x %.2f)", dawn.sunDir.x, noon.sunDir.z, dusk.sunDir.x);
    check(dawn.sunDir.x > 0.9f && noon.sunDir.z > 0.3f && dusk.sunDir.x < -0.9f, b);
    check(homeSunHeight(at(3 + 0.75)) < -0.5f && homeSunHeight(at(3 + 0.25)) > 0.95f, "midnight's sun is well down, the equinox noon's reads full height");
  }
  printf("[the moon]\n");
  {
    const SkyView full = homeSkyView(at(0.75)), newM = homeSkyView(at(0.75 + 4.15)), full2 = homeSkyView(at(0.75 + 8.3));
    char b[200]; snprintf(b, sizeof b, "full the night of day 0 and a month (8.3 days) on, new half way (lit %.2f %.2f, %.2f)", full.moonLit, full2.moonLit, newM.moonLit);
    check(full.moonLit > 0.9f && full2.moonLit > 0.9f && newM.moonLit < 0.1f && full.moonPhase == 0 && newM.moonPhase == 4, b);
    snprintf(b, sizeof b, "the full moon is up at midnight (height %.2f)", full.moonDir.y);
    check(full.moonDir.y > 0.2f, b);
    // its orbit is tilted: most new moons pass beside the sun, now and then one goes over it
    int eclipses = 0, newMoons = 0; double firstAt = -1;
    for (double t = 0; t < 400; t += 0.01) {
      const SkyView v = homeSkyView(at(t));
      if (v.eclipse > 0.3f && v.sunDir.y > 0) { eclipses++; if (firstAt < 0) firstAt = t; t += 4; }
    }
    for (double t = 4.9; t < 400; t += 8.3) newMoons++;
    snprintf(b, sizeof b, "eclipses of the sun come now and then, not every new moon (%d in %d new moons, the first on day %.1f)", eclipses, newMoons, firstAt);
    check(eclipses >= 1 && eclipses < newMoons / 2, b);
  }
  printf("[planets and stars]\n");
  {
    // (the home system's siblings: Rust and Thane since the starting system, Brimstone being Thane's moon; once four)
    const SkyView a = homeSkyView(at(2.75)), b2 = homeSkyView(at(12.75));
    bool moved = a.planets.size() >= 2 && a.planets.size() == b2.planets.size();
    for (size_t i = 0; i < a.planets.size() && i < b2.planets.size(); i++) if (glm::dot(a.planets[i].dir, b2.planets[i].dir) > 0.9999f) moved = false;
    check(moved, "the planets wander from night to night (" + std::to_string(a.planets.size()) + " of them)");
    // the pole: the stars' frame turns round it, the direction of the pole stays put
    const SkyView n1 = homeSkyView(at(2.75)), n2 = homeSkyView(at(2.95));
    const vec3 pole = glm::normalize(vec3(0, std::sin(32.f * PI / 180), -std::cos(32.f * PI / 180)));   // (north, as high as the latitude)
    const vec3 p1 = n1.starRot * pole, p2 = n2.starRot * pole, e1 = n1.starRot * vec3(1, 0, 0), e2 = n2.starRot * vec3(1, 0, 0);
    char b[200]; snprintf(b, sizeof b, "the stars turn round the pole (the pole's star frame %.3f apart, the east's %.3f)", glm::length(p1 - p2), glm::length(e1 - e2));
    check(glm::length(p1 - p2) < 0.01f && glm::length(e1 - e2) > 0.2f, b);
  }
  printf("[the same for everyone]\n");
  {
    const SkyView a = homeSkyView(at(17.3)), b2 = homeSkyView(at(17.3));
    check(a.sunDir == b2.sunDir && a.moonDir == b2.moonDir && a.eclipse == b2.eclipse, "the same clock and seed give the same sky");
    LevelInfo off = at(10 + 0.25); off.rules = json{{"realSky", false}};
    check(!realSkyOn(off) && std::fabs(homeSunHeight(off) - 1.f) < 1e-3f, "realSky off: the old circle (noon height 1)");
  }
  printf("\n%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
