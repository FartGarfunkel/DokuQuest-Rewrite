// sim/station_kind.h — what each station is (docs/research/SHIPS_AND_STATIONS_NOTES.md part 4, 6c): one station per system,
// picked from the variants by the system's seed like a ship from its slots: a faceted body (one of the body shapes), a ring
// round its long axis or none (full, or broken into arcs), a feature on top and one underneath, its colours (the plates'
// tone, the livery band, the lights); and its economy (stage 5: the trade terminal's prices). Its place in the star system:
// it keeps station over its world's landing ground as the ship does in orbit (so from the land it hangs still in the sky),
// at its own spot in that sky; seen from anywhere it is drawn where it really is, at its real size
// (STATION_UNITS_PER_BLOCK: its blocks in the system model's units).
//
// The station's own frame (the station realm's space): x across, y up, z along its axis with the mouth facing -z. In the
// system it lies square to its world's sky frame over the landing ground: up away from the world, the mouth to the north.
#pragma once
#include "common/common.h"
#include <string>
#include <vector>

namespace dq {
struct LevelInfo;
struct SystemModel;

constexpr double STATION_UNITS_PER_BLOCK = 6.5e-7;   // (the home world's radius is 0.02: a station 400 blocks across is
                                                       // about 3 degrees of its sky; the ship's orbit 4,900 blocks up)
constexpr double STATION_ALT = 0.25;                  // how far it is from the landing ground, up its sky, in its world's radii

enum StationBody : u8 { SB_OCTA = 0, SB_CUBE, SB_ICOSA, SB_DRUM, SB_COUNT };
enum StationRing : u8 { SR_NONE = 0, SR_ARCS, SR_FULL, SR_COUNT };
enum StationTop : u8 { ST_NONE = 0, ST_DOME, ST_TOWER, ST_MAST, ST_PODS, ST_COUNT };
enum StationBottom : u8 { SBT_NONE = 0, SBT_WHEEL, SBT_SPIRE, SBT_TOWER, SBT_PODS, SBT_COUNT };

// the seven economies (two loops: each sells its own goods cheap and wants the next loop's), wealth and conflict
enum StationEconomy : u8 { EC_MINING = 0, EC_POWER, EC_TECH, EC_MAKING, EC_TRADING, EC_SCIENCE, EC_FUSION, EC_COUNT };
const char* economyName(int e);       // "Mining", "Power", ...
const char* economySells(int e);      // the goods it sells cheap: "minerals", "energy", "tech", "components", "commodities", "exotics", "alloys"
const char* economyWants(int e);      // the goods it pays well for
const char* wealthName(int w);        // "Poor", "Average", "Wealthy"
const char* conflictName(int c);      // "Calm", "Uneasy", "Unsafe", "Lawless"

struct StationKind {
  std::string key, name;              // "waystation" / "s3st"; its name
  std::string systemKey = "home", world = "home";   // its star system and the world it keeps station over
  u32 seed = 1;
  StationBody body = SB_OCTA;
  float scale = 1;                    // its body's size, 1.0..1.25 of the least that holds its rooms
  StationRing ring = SR_NONE;
  int arcs = 3;                       // SR_ARCS: how many
  StationTop top = ST_NONE;
  StationBottom bottom = SBT_NONE;
  int tone = 0;                       // its plates (the ships' dark plated values): 0 charcoal with light squares, 1 darker, 2 darkest
  int band = 0;                       // its livery band: 0 bronze, 1 hazard, 2 stencil
  int lights = 0;                     // its strip lights: 0 azure, 1 amber
  // its structure kit, each piece's count (0: none): docking arms out of its flanks, panel arrays on trusses (arrayKind 0
  // solar, 1 radiator), antenna masts with dishes, clusters of tanks and pods at its stern, bands of lit windows round it
  int arms = 0, arrays = 0, arrayKind = 0, masts = 0, tanks = 0, bands = 1;
  int economy = EC_TRADING, wealth = 1, conflict = 0;
  double alt = STATION_ALT;           // how far out it hangs from that world, in its radii (seeded: out in the system, the open-space reference's way)
  vec3 skyDir{0.45f, 0.62f, -0.64f};  // where it hangs in its world's sky over the landing ground (unit, x east, y up, z south)
  std::string variantName() const;    // e.g. "a ringed octahedron with a dome and a wheel"
};

// the station with this key ("waystation", "s3st"), for a world of this seed; null for a key that's no station
const StationKind* stationKind(const std::string& key, i32 worldSeed);
std::string stationKeyOfRealm(int realm);           // "" for a realm that's no station
int stationRealmOfKey(const std::string& key);       // -1 for a key that's no station
std::vector<std::string> stationsOfSystem(const std::string& systemKey);   // its station's key (none: empty)

// where it is in its system's frame now (+ ahead seconds), and its frame there (columns: its x, y, z in the system's frame)
bool stationPosition(const StationKind& k, const LevelInfo& info, glm::dvec3& pos, glm::dmat3* frame = nullptr, double ahead = 0);
// how big it is in the system's units (its radius: half its widest)
double stationRadiusUnits(const StationKind& k);
// the station seen from a place in its system: from the ship over `place` (orbit: the ship's spot as the sky has it,
// belowDir and belowDist) or from a world's landing ground (place: "home" or a body's key). dir: its way in the sky there
// (x east, y up, z south), dist in the system's units, axes: its own x, y, z in that sky; hidden: its world stands between
struct StationSight { vec3 dir{0, 1, 0}; double dist = 1; mat3 axes{1}; bool hidden = false; };
// turn: the ship flying free (sim/ship_fly.h shipFlightSkyTurn): seen from where it really is, in its own turned sky
struct SkyTurn;
bool stationSight(const LevelInfo& info, const StationKind& k, const std::string& place, bool orbit, vec3 belowDir, float belowDist, StationSight& out, const SkyTurn* turn = nullptr);

} // namespace dq
