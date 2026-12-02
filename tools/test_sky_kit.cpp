// tools/test_sky_kit.cpp — the Sky Kit's system model (sim/system_model.h), no GL: every body of the home system and of the
// six far stars has a look (its kind of globe, its size, rings or none) and a real orbit; the sun's way and each body's phase
// agree with the land's clock and with the home sky; sizes come from radius over distance (a body grows as you near it);
// locked moons keep their parent still in their sky; travel's distances read the same places.
#include "sim/system_model.h"
#include "sim/celestial.h"
#include "sim/level.h"
#include "gen/space_bodies.h"
#include "core/init.h"
#include "sim/trip_phase.h"
#include "gen/galaxy.h"
#include <cstdio>
#include <cmath>
#include <optional>
#include <set>
#include <string>

using namespace dq;
static int passes = 0, fails = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }
static LevelInfo at(double day) { LevelInfo i; i.seed = 424242; i.day = (i64)std::floor(day); i.time = (day - std::floor(day)) * DAY_LEN; return i; }
static float deg(float rad) { return rad * 180.f / 3.14159265f; }
static std::optional<SkyBody> find(const SystemSkyView& v, const std::string& key) {   // (a copy: the views are temporaries)
  for (const SkyBody& b : v.bodies) if (v.sys->bodies[b.index].key == key) return b;
  return std::nullopt;
}
static const std::set<std::string> TYPES = {"terran", "cratered", "clouded", "desert", "gas", "volcanic", "ice", "spore"};
static bool hasLook(const SysBody& b) { return TYPES.count(b.look.type) && b.look.key != "plain" && b.radius > 0; }

int main(int argc, char** argv) {
  CoreOptions co; co.server = true; co.userDirOverride = "build/scratch/dq-test-sky-kit";
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) co.userDirOverride = argv[++i];
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  setGalaxySeed(424242);

  printf("[every body has a look]\n");
  {
    const SystemModel& H = homeSystem();
    std::string list; bool all = H.bodies.size() == 5;   // (home, its Moon, Rust, the giant Thane and its moon Brimstone: every one a place)
    for (const SysBody& b : H.bodies) {
      all = all && hasLook(b);
      char t[160]; snprintf(t, sizeof t, "%s%s (%s, r %.4f%s)", list.empty() ? "" : ", ", b.key.c_str(), b.look.type.c_str(), b.radius, b.look.rings ? ", rings" : "");
      list += t;
    }
    check(all, "the home system: " + list);
    const int th = H.find("thane"), br = H.find("brimstone"), ru = H.find("rust");
    check(th >= 0 && H.bodies[th].look.rings && H.bodies[th].look.type == "gas" && !H.bodies[H.find("moon")].look.rings, "the giant is a banded gas globe with rings; the Moon has none");
    check(br >= 0 && H.bodies[br].parent == th && H.bodies[br].locked, "Brimstone goes round the giant, one face to it");
    check(ru >= 0 && H.bodies[ru].landable && H.bodies[ru].look.hasAir() && !H.bodies[H.find("moon")].look.hasAir(), "Rust has air (a rim from space), the Moon none");
    check(th >= 0 && H.bodies[th].landable && H.bodies[th].air == "thane", "the giant is a place too: landable, under its own stormy sky");
    const auto& SS = starSystems();
    check(SS.size() == 6, "six far stars (" + std::to_string(SS.size()) + ")");
    int worlds = 0; bool allFar = true; std::set<std::string> pals;
    for (const StarSystem& st : SS) {
      const SystemModel* F = systemByKey(st.key);
      if (!F) { allFar = false; continue; }
      pals.insert(F->palette);
      std::string l;
      for (const SysBody& b : F->bodies) {
        worlds++;
        const BodyCard* c = bodyCard(b.key);
        const bool ok = hasLook(b) && c && c->orbitA > 0 && b.a == c->orbitA && b.landable;
        allFar = allFar && ok;
        char t[160]; snprintf(t, sizeof t, " %s=%s(a %.2f r %.4f%s%s)", b.key.c_str(), b.look.type.c_str(), b.a, b.radius, b.look.rings ? " rings" : "", b.air.empty() ? "" : " air");
        l += t;
      }
      allFar = allFar && F->bodies.size() == st.worlds.size();
      printf("     %s %s (%s, palette %s):%s\n", st.key.c_str(), st.name.c_str(), st.star.c_str(), F->palette.c_str(), l.c_str());
    }
    check(allFar && worlds >= 12, "every far world is in its star's model with a look, a radius and an orbit (" + std::to_string(worlds) + " worlds)");
    check(pals.size() >= 2, "the far stars' skies are not all one palette (" + std::to_string(pals.size()) + " kinds)");
  }

  printf("[one model: the home sky and the system agree]\n");
  {
    const LevelInfo i = at(3.3);
    const SkyView hv = homeSkyView(i);
    const SystemSkyView sv = systemSkyView(i, "home", false);
    char b[220]; snprintf(b, sizeof b, "the sun over home is the same both ways (dot %.6f)", glm::dot(hv.sunDir, sv.sunDir));
    check(glm::dot(hv.sunDir, sv.sunDir) > 0.99999f, b);
    const auto moon = find(sv, "moon");
    // (its phase is lit from where the sun really is from the Moon, 0.14 out from home: a little off the home sky's
    // sun-at-infinity reckoning, which the old moon over home keeps)
    snprintf(b, sizeof b, "the Moon is where the home sky has it (dot %.5f), lit near as it says (%.3f vs %.3f), 7.5 degrees across (%.2f)",
             moon ? glm::dot(moon->dir, hv.moonDir) : 0.f, moon ? moon->lit : -1.f, hv.moonLit, moon ? deg(moon->angRadius) * 2 : 0.f);
    check(moon && glm::dot(moon->dir, hv.moonDir) > 0.9999f && std::fabs(moon->lit - hv.moonLit) < 0.1f && std::fabs(deg(moon->angRadius) * 2 - 7.5f) < 0.3f, b);
    bool planets = true;
    for (const SkyPlanet& p : hv.planets) { const auto q = find(sv, p.key); planets = planets && q && glm::dot(q->dir, p.dir) > 0.9999f; }
    check(planets, "each sibling planet is where the home sky's points were");
    const SystemSkyView ov = systemSkyView(i, "home", true);
    snprintf(b, sizeof b, "in orbit over home the sun is the land's, but for the ship's own height (dot %.5f)", glm::dot(ov.sunDir, sv.sunDir));
    check(glm::dot(ov.sunDir, sv.sunDir) > 0.999f, b);
  }

  printf("[phases]\n");
  {
    check(std::fabs(litShare(vec3(0, 0, 1), vec3(0, 0, -1)) - 1.f) < 1e-5f, "a body with the sun behind you is full");
    check(std::fabs(litShare(vec3(0, 0, 1), vec3(0, 0, 1))) < 1e-5f, "a body between you and the sun is new");
    check(std::fabs(litShare(vec3(0, 0, 1), vec3(1, 0, 0)) - 0.5f) < 1e-5f, "lit from the side, half");
    // the full moon (the night of day 0): from the Moon, home shows its night side
    const LevelInfo full = at(0.75);
    const SkyView hv = homeSkyView(full);
    const SystemSkyView mv = systemSkyView(full, "moon", false);
    const auto home = find(mv, "home");
    char b[220]; snprintf(b, sizeof b, "at full moon (lit %.2f from home) home is new from the Moon (lit %.2f)", hv.moonLit, home ? home->lit : -1.f);
    check(hv.moonLit > 0.9f && home && home->lit < 0.1f, b);
    const LevelInfo newM = at(0.75 + 4.15);
    const auto home2 = find(systemSkyView(newM, "moon", false), "home");
    snprintf(b, sizeof b, "at new moon home is full from the Moon (lit %.2f)", home2 ? home2->lit : -1.f);
    check(home2 && home2->lit > 0.9f, b);
  }

  printf("[the land's clock and the sun]\n");
  {
    const SystemModel& H = homeSystem();
    const double dd = H.bodies[H.find("rust")].dayDays;
    auto sunAt = [&](double frac) { return systemSkyView(at(dd * (10 + frac)), "rust", false).sunDir; };
    const vec3 dawn = sunAt(0.0), noon = sunAt(0.25), dusk = sunAt(0.5), night = sunAt(0.75);
    char b[220]; snprintf(b, sizeof b, "on Rust the sun rises east (x %.2f), stands high at noon (y %.2f), sets west (x %.2f), is down at midnight (y %.2f)", dawn.x, noon.y, dusk.x, night.y);
    check(dawn.x > 0.95f && noon.y > 0.9f && dusk.x < -0.95f && night.y < -0.9f, b);
    float worst = 0;   // the old fixed path (render/sky.cpp before the model; the suit's warmth still reads it): the same sun height
    for (int k = 0; k < 24; k++) {
      const double f = k / 24.0; const float a = (float)(f * 6.2831853);
      const vec3 old = glm::normalize(vec3(std::cos(a), std::sin(a), 0.25f));
      worst = std::max(worst, std::fabs(old.y - sunAt(f).y));
    }
    snprintf(b, sizeof b, "the sun stands as high as the land's clock had it all day (worst %.3f off)", worst);
    check(worst < 0.03f, b);
    check(systemSkyView(at(10.25), "rust", false).air != nullptr && systemSkyView(at(10.25), "moon", false).air == nullptr, "Rust's land has an air sky, the Moon's none");
  }

  printf("[sizes come from radius and distance]\n");
  {
    const LevelInfo i = at(7.4);
    const SystemSkyView bv = systemSkyView(i, "brimstone", false), hv = systemSkyView(i, "home", false);
    const auto gB = find(bv, "thane"); const auto gH = find(hv, "thane");
    char b[220]; snprintf(b, sizeof b, "the giant fills %.1f degrees over Brimstone, %.1f over home", gB ? deg(gB->angRadius) * 2 : 0.f, gH ? deg(gH->angRadius) * 2 : 0.f);
    check(gB && gH && deg(gB->angRadius) * 2 > 30 && deg(gB->angRadius) * 2 < 40 && deg(gH->angRadius) * 2 < 6, b);
    const auto hM = find(systemSkyView(i, "moon", false), "home");
    snprintf(b, sizeof b, "home hangs %.1f degrees across over the Moon", hM ? deg(hM->angRadius) * 2 : 0.f);
    check(hM && std::fabs(deg(hM->angRadius) * 2 - 16) < 1.f, b);
    bool exact = true;
    const auto P = systemPositions(homeSystem(), i);
    for (const SkyBody& q : hv.bodies) exact = exact && std::fabs(q.angRadius - (float)std::atan(homeSystem().bodies[q.index].radius / glm::length(P[q.index] - P[0]))) < 1e-4f;
    check(exact, "from home every body is drawn at atan(radius / its real distance)");
    // nearer is bigger: Rust seen from home over a year, the size follows the distance
    float lo = 99, hi = 0; double dlo = 9, dhi = 0;
    for (int d = 0; d < 56; d++) { const auto r = find(systemSkyView(at(d), "home", false), "rust"); if (!r) continue; lo = std::min(lo, r->angRadius); hi = std::max(hi, r->angRadius); dlo = std::min(dlo, r->dist); dhi = std::max(dhi, r->dist); }
    snprintf(b, sizeof b, "Rust from home grows from %.2f to %.2f degrees as it comes from %.2f to %.2f away", deg(lo) * 2, deg(hi) * 2, dhi, dlo);
    check(hi > lo * 2.5f && dhi > dlo * 2.5, b);
  }

  printf("[locked moons keep their parent still]\n");
  {
    float drift = 0, drift2 = 0, elev = 0;
    vec3 first(0), first2(0);
    for (int k = 0; k <= 12; k++) {
      const LevelInfo i = at(20 + k / 12.0);
      const auto g = find(systemSkyView(i, "brimstone", false), "thane");
      const auto h = find(systemSkyView(i, "moon", false), "home");
      if (!g || !h) continue;
      if (k == 0) { first = g->dir; first2 = h->dir; elev = deg(std::asin(g->dir.y)); }
      drift = std::max(drift, deg(std::acos(std::min(1.f, glm::dot(first, g->dir)))));
      drift2 = std::max(drift2, deg(std::acos(std::min(1.f, glm::dot(first2, h->dir)))));
    }
    char b[220]; snprintf(b, sizeof b, "over a day the giant stays put over Brimstone (moves %.2f deg, %.0f deg up); home over the Moon sways %.1f deg (the sun seen from 0.14 to either side of home)", drift, elev, drift2);
    check(drift < 1.f && elev > 30 && drift2 < 10.f, b);
  }

  printf("[travel reads the same places]\n");
  {
    const LevelInfo i = at(5.5);
    const double dm = placeDistance("home", "moon", i), db = placeDistance("thane", "brimstone", i), dr = placeDistance("home", "rust", i);
    const auto r = find(systemSkyView(i, "home", false), "rust");
    char b[220]; snprintf(b, sizeof b, "home to the Moon %.4f, the giant to Brimstone %.3f, home to Rust %.3f (the sky's %.3f)", dm, db, dr, r ? r->dist : -1.0);
    check(std::fabs(dm - 0.1423) < 1e-3 && std::fabs(db - 0.523) < 1e-3 && r && std::fabs(r->dist - dr) < 1e-6, b);
    const auto& SS = starSystems();
    check(!SS.empty() && SS[0].worlds.size() >= 2 && placeDistance(SS[0].worlds[0], SS[0].worlds[1], i) > 0.1 && placeDistance("home", SS[0].worlds[0], i) < 0,
          "far worlds are apart in their own system; no distance across stars");
  }
  printf("[space is coloured: brighter bands, nebulae rolled by region]\n");
  {
    // every palette's top and bottom bands bright and coloured enough to read as colour (the darkest band along the plane)
    auto hsv = [](vec3 c, float& sOut, float& vOut) { const float mx = std::max({c.x, c.y, c.z}), mn = std::min({c.x, c.y, c.z}); vOut = mx; sOut = mx > 0 ? (mx - mn) / mx : 0; };
    std::set<std::string> keys = {"amber"};
    for (const StarSystem& st : starSystems()) if (const SystemModel* S = systemByKey(st.key)) keys.insert(S->palette);
    float meanS = 0; int n = 0; bool bright = true; std::string dull;
    for (const std::string& k : keys) {
      const SkyPalette& P = skyPalette(k);
      for (vec3 c : {P.top, P.bottom}) { float sv, vv; hsv(c, sv, vv); meanS += sv; n++; if (vv < 0.22f || vv > 0.8f) { bright = false; dull += " " + k; } }
    }
    meanS /= std::max(1, n);
    char b[200]; snprintf(b, sizeof b, "the systems' space bands are coloured (mean saturation %.2f over %d bands) and lit (value 0.22..0.8)%s", meanS, n, dull.c_str());
    check(meanS >= 0.25f && bright, b);
    // each system its own nebulae, inside the kit's ranges, the galaxy's band across its sky
    std::set<u32> seeds; bool inRange = true;
    auto ok = [&](const SpaceLook& L) {
      return L.freq >= 1.75f && L.freq <= 2.5f && L.sparse >= 0.6f && L.sparse <= 0.9f && L.wisp >= 0.2f && L.wisp <= 0.99f && L.tendril >= 0 && L.tendril <= 4.5f
          && L.bright >= 1.f && L.bright <= 3.f && L.band > 0.f && std::fabs(glm::length(L.bandN) - 1.f) < 1e-3f && L.heartR[0] > 0.f;
    };
    inRange = ok(homeSystem().space); seeds.insert(homeSystem().space.seed);
    for (const StarSystem& st : starSystems()) if (const SystemModel* S = systemByKey(st.key)) { inRange = inRange && ok(S->space); seeds.insert(S->space.seed); }
    // the clouds' field is the galaxy region's (neighbouring stars look out on the same clouds); the rest each star's own
    std::set<float> freqs; freqs.insert(homeSystem().space.freq);
    for (const StarSystem& st : starSystems()) if (const SystemModel* S = systemByKey(st.key)) freqs.insert(S->space.freq);
    snprintf(b, sizeof b, "every system's nebulae rolled in the kit's ranges: %zu region fields, %zu looks for %zu systems", seeds.size(), freqs.size(), starSystems().size() + 1);
    check(inRange && freqs.size() == starSystems().size() + 1 && seeds.size() >= 1, b);
    const SpaceLook a = homeSystem().space, a2 = homeSystem().space;
    check(a.seed == a2.seed && a.freq == a2.freq, "the home system's space is the same every time (its own seed)");
  }

  printf("[rings on about a third of the far worlds; skies of air from several sets]\n");
  {
    int worlds = 0, ringed = 0; std::set<std::string> airs; bool ringsSane = true;
    for (const StarSystem& st : starSystems()) if (const SystemModel* S = systemByKey(st.key))
      for (const SysBody& b : S->bodies) {
        worlds++;
        if (b.look.rings) { ringed++; ringsSane = ringsSane && b.look.ringIn >= 1.2f && b.look.ringOut > b.look.ringIn + 0.25f && b.look.ringAlpha > 0.3f; }
        if (!b.air.empty()) { airs.insert(b.air); ringsSane = ringsSane && airSky(b.air) != nullptr; }
      }
    char b[200]; snprintf(b, sizeof b, "%d of %d far worlds wear rings (about a third), each band sane", ringed, worlds);
    check(ringed >= 1 && ringed <= worlds * 0.65f && ringsSane, b);
    std::string list; for (const std::string& k : airs) list += " " + k;
    snprintf(b, sizeof b, "the far worlds with air don't all share one sky (%zu:%s)", airs.size(), list.c_str());
    check(airs.size() >= 2, b);
    const AirSky* lilac = airSky("lilac");
    check(lilac && lilac->custom && lilac->clouds > 0 && airSky("rust")->clouds > 0, "the alien skies have their own palettes and cloud decks");
  }

  printf("[the stars round you are the galaxy's; a star of two or three suns shows them all]\n");
  {
    const SystemModel& H = homeSystem();
    const auto near = galaxyStarsNear(424242, H.galPos, 450.0);
    int found = 0; for (const GalaxyStar& g : near) if (g.nearStar) found++;
    char b[200]; snprintf(b, sizeof b, "from home the galaxy's stars within 450 ly are drawn (%zu), the six near stars among them (%d)", near.size(), found);
    check(near.size() > 100 && found == 6, b);
    // a near star seen from home is where the galaxy has it: its way in home's frame, and from it home's the opposite way
    const StarSystem& s0 = starSystems()[0];
    const SystemModel* S0 = systemByKey(s0.key);
    const glm::dvec3 w = glm::normalize(s0.pos - H.galPos);
    const glm::dvec3 inHome = H.galToSys * w, back = S0 ? S0->galToSys * (-w) : glm::dvec3(0);
    check(S0 && std::fabs(glm::length(inHome) - 1) < 1e-6 && std::fabs(glm::length(back) - 1) < 1e-6 && glm::length(S0->galPos - s0.pos) < 1e-6,
          "a near star's place is the galaxy's; the turn into each system's frame keeps every way");
    // an open star of two or three suns: its other suns in its model and in its sky
    const StarSystem* multi = nullptr;
    for (const GalaxyStar& g : near) if (!g.home && !g.nearStar) if (const StarSystem* st = starSystem(g.key); st && st->suns > 1 && !st->worlds.empty()) { multi = st; break; }
    const SystemModel* M = multi ? systemByKey(multi->key) : nullptr;
    const SystemSkyView v = M ? systemSkyView(at(3.0), multi->worlds[0], true) : SystemSkyView();
    snprintf(b, sizeof b, "a star of %d suns (%s): %zu more in its model, %zu more in its sky", multi ? multi->suns : 0, multi ? multi->key.c_str() : "none", M ? M->companions.size() : 0, v.otherSuns.size());
    check(M && (int)M->companions.size() == multi->suns - 1 && (int)v.otherSuns.size() == multi->suns - 1, b);
  }

  printf("[the trip's phases, read from the ship's record]\n");
  {
    LevelInfo i = at(3.0);
    i.data = json::object();
    i.data["ship"] = {{"orbit", "home"}};
    check(!tripPhase(i).on() && tripPhase(i).from == "home", "in orbit: no trip");
    i.data["ship"]["travel"] = {{"to", "moon"}, {"t", 1.5}, {"cruise", 20.0}, {"jump", false}, {"crawl", false}};
    TripPhase P = tripPhase(i);
    check(P.kind == TripPhase::CHARGE && std::fabs(P.charged() - 0.5) < 1e-6 && std::fabs(P.left - 21.5) < 1e-6 && P.to == "moon" && P.from == "home", "1.5 s after setting off: half through the spool-up, 21.5 s to go");
    i.data["ship"]["travel"]["t"] = 13.0; i.data["ship"]["travel"]["jump"] = true;
    P = tripPhase(i);
    check(P.kind == TripPhase::CRUISE && P.jump && std::fabs(P.through() - 0.5) < 1e-6 && std::fabs(P.left - 10.0) < 1e-6, "13 s in: a jump half through its 20 s, 10 s to go");
  }

  printf("\n%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
