// sim/beds.h — a bed anywhere (the owner: "we should be able to sleep anywhere and set our spawn anywhere, like our ships
// or any planet we are on"). A bed or a bunk works wherever it stands: on the home world, aboard the ship, on any other
// world or moon, in a station, in the pocket or the Ember Depths. Lying down sets your spawn there (that realm, that bed);
// you sleep through the night where you are: a world's own night under its own sun (the home world's, the Moon's...), the
// home world's hours where there's no sky of your own (the ship and the stations keep them, as do the deep bands and the
// side realms). Everyone in bed: the clock goes on to the morning where they lie. Dying brings you back to the bed
// wherever it is now — aboard the ship wherever it has flown (its bed moved with the rows the station builder moved).
#pragma once
#include "common/common.h"
#include <string>
#include <vector>

namespace dq {

class Level;
class Player;

// the sky a bed lies under: the key of the world whose own sun lights it ("moon", "rust", "s3p1"), or "" where the home
// world's hours are kept (the home world itself, the ship, the stations, the side realms)
std::string bedSkyOf(const Level& lv, int realm);
// the sun's height there (the sine of its altitude, -1..1), `ahead` clock seconds from now
float bedSunHeight(const Level& lv, int realm, double ahead = 0);
// night where the bed is: the place's own night, or the home world's hours
bool bedNightAt(const Level& lv, int realm, double ahead = 0);
// clock seconds till it's light where the bed is (the home world's hours: its dawn; a world's own: its sunrise, a long
// night's at most BED_LONGEST_NIGHT on)
constexpr double BED_LONGEST_NIGHT = 10 * 1200.0;
double bedSecondsToMorning(const Level& lv, int realm);
// the line for a bed used in the day: the spawn set, and when sleep comes
std::string bedDayLine(const Level& lv, int realm);
// lying down: your spawn set to this bed (its realm; aboard the ship, the builder's row moves seen so far)
void bedSetSpawn(Level& lv, Player& p, ivec3 bed);
// your spawn now: a bed aboard the ship moved with the rows the builder moved since you lay down (sim/ship_builder.cpp
// "rowShifts"); the player's spawn point kept up to date
vec3 bedSpawnNow(Level& lv, Player& p);
// everyone asleep: the clock on to the morning where the first of them wakes (the night that passes still passes for
// everything: sim/catchup.h); returns the clock seconds slept
double bedPassNight(Level& lv, const std::vector<Player*>& sleepers);

} // namespace dq
