// sim/galaxy_view.cpp — see galaxy_view.h
#include "sim/galaxy_view.h"
#include "sim/far_sites.h"
#include "sim/ship.h"
#include "sim/trail.h"
#include "sim/level.h"
#include <algorithm>
#include <mutex>

namespace dq {

namespace {
std::mutex g_mu;
std::string g_choice;
}  // namespace

GalaxyMapView galaxyMapView(Level& lv, int zoom) {
  GalaxyMapView v;
  const i32 seed = (i32)lv.info.seed;
  v.here = shipStarKey(lv);
  GalaxyStar hs;
  if (!galaxyStar(seed, v.here, hs)) { v.here = "home"; galaxyStar(seed, "home", hs); }
  v.herePos = hs.pos;
  const json& G = galaxyData();
  const json M = G.value("map", json::object());
  const double base = G.value("hyperdrive", json::object()).value("baseLy", 100.0);
  v.range = shipJumpRange(lv);
  v.shownRange = v.range > 0 ? v.range : base;
  static const double ZOOM[3] = {1.0, 1.6, 2.4};
  v.radius = std::clamp(v.shownRange * M.value("reachScale", 1.7), M.value("minRadiusLy", 180.0), M.value("maxRadiusLy", 420.0)) * ZOOM[std::clamp(zoom, 0, 2)];
  v.coreLy = glm::length(v.herePos);
  v.toCore = v.coreLy > 1e-6 ? -v.herePos / v.coreLy : glm::dvec3(0, 0, -1);
  v.band = galaxyBand(v.coreLy);
  const json& rec = lv.info.data.is_object() && lv.info.data.contains("ship") && lv.info.data["ship"].is_object() ? lv.info.data["ship"] : json::object();
  if (rec.contains("travel") && rec["travel"].is_object() && rec["travel"].value("jump", false)) {
    v.to = galaxySystemKeyOf(rec["travel"].value("to", std::string()));
    const double t = rec["travel"].value("t", 0.0), cruise = rec["travel"].value("cruise", 20.0);
    v.progress = (float)std::clamp((t - 3) / std::max(1.0, cruise), 0.0, 1.0);
  }
  const json grec = lv.info.data.is_object() ? lv.info.data.value("galaxy", json::object()) : json::object();
  auto S = galaxyStarsNear(seed, v.herePos, v.radius);
  const size_t cap = (size_t)M.value("maxStars", 700);
  if (S.size() > cap) S.resize(cap);
  v.stars.reserve(S.size());
  for (GalaxyStar& s : S) {
    GalaxyMapStar m;
    m.ly = glm::distance(s.pos, v.herePos);
    m.reach = m.ly <= v.shownRange + 1e-9;
    m.visited = galaxyVisited(grec, s.key);
    farSiteMarkCounts(lv, s.key, m.sitesFound, m.sitesLocated);
    m.here = s.key == v.here;
    m.course = !v.to.empty() && s.key == v.to;
    m.s = std::move(s);
    v.stars.push_back(std::move(m));
  }
  // the trail: shown once the coil is mended (the star chart's margins chart it)
  const TrailPlan& P = trailPlanOf(lv);
  const int k = trailNext(lv);
  if (P.ok() && k <= TRAIL_CENTRE && shipRepairsDone(lv) >= shipRepairNo("jump")) {
    const TrailStep& S = *P.step(k);
    GalaxyStar ts;
    if (galaxyStar(seed, S.star, ts)) {
      v.trailStep = k; v.trailStar = S.star; v.trailPos = ts.pos; v.trailLy = glm::distance(ts.pos, v.herePos);
      NavDest d; v.trailReach = shipJumpDest(lv, S.star, d) && d.can;
      for (size_t i = 0; i < S.route.size(); i++) if (S.route[i] == v.here) for (size_t j = i + 1; j < S.route.size() && j <= i + 3; j++) v.trailGuides.push_back(S.route[j]);
      if (k > 1 && trailWellOpen(lv, k - 1) && v.here == P.step(k - 1)->star) v.trailWell = P.step(k - 1)->arrival;
      if (k == TRAIL_CENTRE && shipDriveFitted(lv, "heart") && galaxyBand(v.coreLy) >= TRAIL_SYSTEMS) v.trailHeart = true;
      for (GalaxyMapStar& m : v.stars) {
        m.trail = m.s.key == v.trailStar;
        m.guide = std::find(v.trailGuides.begin(), v.trailGuides.end(), m.s.key) != v.trailGuides.end();
      }
    }
  }
  return v;
}

int galaxyMapStarIndex(const GalaxyMapView& v, const std::string& key) {
  for (size_t i = 0; i < v.stars.size(); i++) if (v.stars[i].s.key == key) return (int)i;
  return -1;
}

void setGalaxyMapChoice(const std::string& k) { std::lock_guard<std::mutex> lk(g_mu); g_choice = k; }
std::string galaxyMapChoice() { std::lock_guard<std::mutex> lk(g_mu); return g_choice; }

std::string galaxyClassWord(const std::string& cls) {
  return cls == "red" ? "a red star" : cls == "green" ? "a green star" : cls == "blue" ? "a blue star" : cls == "violet" ? "a violet star" : "an amber star";
}
vec3 galaxyClassTint(const std::string& cls) {
  const std::string h = galaxyData().value("classes", json::object()).value(cls, json::object()).value("tint", std::string("#ffcf10"));
  const unsigned v = h.size() == 7 && h[0] == '#' ? (unsigned)std::strtoul(h.c_str() + 1, nullptr, 16) : 0xffcf10u;
  return vec3(((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f);
}

} // namespace dq
