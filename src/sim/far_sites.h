// sim/far_sites.h — the far worlds' places as the save knows them (gen/far_sites.h places them): each site a player has
// located (a beacon's console or a locator named it) or found (walked up to it), kept per world in lv.info.data
// "farSiteMarks" {world: [{i: "x,z", k: kind, x, z, f: found}]} and sent to friends with the story's state, so every map
// agrees: the STARS map counts them by star (sim/galaxy_view.h), the Rift Compass points to the nearest located one when
// it has no fragment to point at (render/instruments.cpp, ui/hud.cpp).
#pragma once
#include "common/common.h"
#include <string>
#include <vector>

namespace dq {

class Level;
class Player;

struct FarSiteMark { std::string id, kind, name; int x = 0, z = 0; bool found = false; };
std::vector<FarSiteMark> farSiteMarks(const Level& lv, const std::string& world);
// over a star's worlds (world keys "<star>p<n>"): how many sites found, how many located and not yet found
void farSiteMarkCounts(const Level& lv, const std::string& starKey, int& found, int& located);
// the nearest site on the player's world located and not yet found: the way to it (x, z) and a line for a readout
bool farSiteBearing(const Level& lv, const Player& p, vec3& dir, std::string& text);

}  // namespace dq
