// sim/galaxy_view.h — what the galaxy map shows (gen/galaxy.h), for the star table's holo above it
// (render/holo_layer.cpp), its touch map on the table top and the helm's STARS screen (ui/screen_apps.cpp), and the nav
// screen (ui/nav_screen.cpp): the stars round the ship's star, each with its colour, how far, in the drive's reach or
// not, been to or not; the reach; the way to the Centre; the course under way. Read from the save's records (the ship's
// and the galaxy's, both sent to friends), so every map aboard agrees.
#pragma once
#include "gen/galaxy.h"
#include <string>
#include <vector>

namespace dq {

class Level;

struct GalaxyMapStar {
  GalaxyStar s;
  double ly = 0;                    // from the ship's star
  bool reach = false;               // within the hyperdrive's range
  bool visited = false;             // been there
  bool here = false;                // the ship's star
  bool course = false;              // under way to it
  bool trail = false;               // the next fragment's star (sim/trail.h)
  bool guide = false;               // a star on the way to it from here
  int sitesFound = 0, sitesLocated = 0;   // the places found on its worlds, and located and not yet found (sim/far_sites.h)
};
struct GalaxyMapView {
  std::string here = "home";        // the ship's star (under way: the one it left)
  glm::dvec3 herePos{0};
  double range = 0;                 // the hyperdrive's reach (0: the jump coil not mended; the map shows a base jump's)
  double shownRange = 100;          // the reach circle drawn (range, or a base jump's while there's none)
  double radius = 180;              // how far out the map shows (light-years)
  std::vector<GalaxyMapStar> stars; // nearest first; at most the map's maxStars
  glm::dvec3 toCore{0, 0, -1};      // the way to the Centre, unit (the galaxy's frame)
  double coreLy = 45000;            // light-years to the Centre
  int band = 0;                     // the band the ship's star is in (0 the rim)
  std::string to;                   // under way on a jump: the star it's going to ("" none)
  float progress = 0;               // and how far along (0..1)
  // the fragment trail (sim/trail.h), once the jump coil is mended: the next fragment's star and the way to it
  int trailStep = 0;                // 1..10 (0: nothing to show)
  std::string trailStar;
  glm::dvec3 trailPos{0};
  double trailLy = 0;
  bool trailReach = false;          // a jump the ship can make now
  std::vector<std::string> trailGuides;   // the next stars of its way from here (the guide stars)
  std::string trailWell;            // a tuned rift well's far mouth from the ship's star ("" none)
  bool trailHeart = false;          // the Heart Drive's jump to the Centre open from here
};
// the map round the ship (zoom 0 the reach, 1 wider, 2 the widest)
GalaxyMapView galaxyMapView(Level& lv, int zoom = 0);
int galaxyMapStarIndex(const GalaxyMapView& v, const std::string& key);   // -1: not on it

// the star chosen on this game's star table (the holo lights it and draws the course to it); "" none
void setGalaxyMapChoice(const std::string& starKey);
std::string galaxyMapChoice();
// a star's colour word ("an amber star") and the map's tint for it (data/space/galaxy.json classes)
std::string galaxyClassWord(const std::string& cls);
vec3 galaxyClassTint(const std::string& cls);

} // namespace dq
