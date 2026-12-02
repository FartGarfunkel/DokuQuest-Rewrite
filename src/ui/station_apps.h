// ui/station_apps.h — the station's screen apps: what its terminals, stalls and board show and do (the bank, a stall's
// trade, the job board; the trade terminal's market). Each app is a plain draw over the UI library into the current
// ImGui window (its widgets, the d-pad's choice, A to press), so the same app runs on the book's or tablet's pages today
// (makeTerminalScreen) and on a screen's own face in the world once the in-world screens can host it: a host calls
// stationAppDraw for page 0 (the list) and page 1 (the detail), side by side or one under the other, with the presses
// it read this frame. What a button does goes through the same sim calls either way (a guest's to the host).
#pragma once
#include "ui/screen.h"
#include <string>
#include <vector>

namespace dq {
class App;
class Level;
class Player;

struct StationAppIn { bool up = false, down = false, ok = false; };   // this frame's presses (the d-pad, A) from the host
struct StationAppState {
  std::string app;            // "bank", "trade", "jobs", "market"
  std::string stall;          // a trade app's stall ("depot", "terminal", "shipyard", or a keeper's)
  int sel = 0;                // the chosen row
  int amount = 10;            // the bank's coins at a time
  bool focusFirst = false;    // (the host: put the controller's focus on the chosen row now: a screen just opened with the pad)
};
struct StationAppInfo { const char* key; const char* name; const char* icon; };
const std::vector<StationAppInfo>& stationAppList();      // every app (its key, name, icon item)
const StationAppInfo* stationAppInfo(const std::string& key);
// draws one page of the app into the current window and does what was pressed; page 0 the list, 1 the detail
void stationAppDraw(App& a, Level& lv, Player& p, StationAppState& st, const StationAppIn& in, int page);
// the fallback host: the apps on the book's (tablet's) pages, LB / RB between them
std::unique_ptr<Screen> makeTerminalScreen(const std::string& title, const std::vector<StationAppState>& apps, int start = 0);

} // namespace dq
