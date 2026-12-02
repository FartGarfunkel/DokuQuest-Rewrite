// render/menu_scene.h — the title screen's view: space where you last were, drawn by the game's own sky (render/sky.h
// orbitSkyEnv, the Sky Kit's globes, sim/system_model.h). Read from the save played last (its clock, its seed, where its
// player stood; Home on a first run):
//   on a world      that world from orbit filling the foot of the screen, its air's glow round its edge, its moons and
//                   neighbours where they really are; the view placed over its day side, turned so the sun lights it
//   at a station    the station's low-poly hull (assets/station_hull.h) where it hangs over its world, as it really lies
//   aboard the ship your ship as it stands, drawn as the game draws it (render/hull_layer.h ShipHullPicture: its modules,
//                   moving parts, glass and plumes), in orbit over the world it keeps station over
// Every body drawn is a real body of that system at its place now; the save's clock runs on while the title is up. The
// camera drifts slowly. Drawn straight to the window before the menus (ui/title.cpp).
#pragma once
#include "common/common.h"
#include "common/fs.h"
#include "sim/level.h"
#include <memory>
#include <string>

namespace dq {
class App;

struct MenuPlace {
  enum Kind { WORLD = 0, SHIP = 1, STATION = 2 } kind = WORLD;
  std::string place = "home";   // the world under the view (a body's key: "home", "moon", "s3p1")
  std::string station;          // STATION: its key ("waystation", "s3st")
  std::string caption;          // where it is, in words: "Over Home", "Docked at the Waystation", "Aboard your ship, over Rust"
  std::string world;            // the save's name ("" on a first run)
  LevelInfo info;               // the save's clock, seed and records
  fs::path folder;              // the save's folder ("" on a first run): its ship as the game builds it (sim/ship_builder.h)
  bool fromSave = false;
};
// where the player of the save played last stands (none: Home)
MenuPlace lastMenuPlace(const fs::path& savesDir, const std::string& playerName);
// a named place for tests and shots: "home", "moon" (or any body's key), "station" / a station's key, "ship" (over home), "ship:moon"
MenuPlace menuPlaceNamed(const std::string& what, const LevelInfo& info);

class MenuScene {
public:
  MenuScene();
  ~MenuScene();
  void start(const MenuPlace& p, float aspect = 16.f / 9.f);   // aspect: the window's (the view is chosen for it)
  void render(App& a);
  const MenuPlace& place() const { return place_; }
  bool ok() const { return started_; }
  struct Impl;
private:
  MenuPlace place_;
  bool started_ = false;
  std::unique_ptr<Impl> impl_;
};

} // namespace dq
