// sim/space_places.h — the places in a system's space that are not worlds or stations (stream 10): its asteroid fields
// (gen/asteroids.h) and its derelict freighter (gen/derelict_realm.h). Each lies off one of the system's worlds, at a
// spot in that world's land frame (blocks from its centre: x east, y up through its landing ground, z south; the frame
// turns with the world, so a place keeps station over the same ground, as a station does and as a ship at rest in free
// flight does). From there it is real everywhere: the system model finds where it is (sim/system_model.h placePosition and
// the sky from it), the ship goes there by the nav table (its key "<star>af<n>", "<star>dr"), the sky draws it
// (render/space_places_layer.cpp), free flight can fly among its rocks.
//
// A field is mined by hand: the ship parks in its clear spot among the rocks; out on a spacewalk, a multitool's beam held on
// a rock breaks it after its seconds (gen/asteroids.h rockBeamSeconds), and what it gives goes into the bag. Mined rocks
// stay gone a while (the world's record "spaceplaces": {"mined": {field: {rock: stationClock}}}, sent to guests), then a
// new one drifts in.
#pragma once
#include "gen/asteroids.h"
#include <string>
#include <vector>

namespace dq {
class Level; class Player; struct LevelInfo; struct SkyTurn;

struct SpacePlace {
  std::string key, system, body;   // its key, its star ("home", "s3"), the world it lies off
  char kind = 'f';                 // 'f' an asteroid field, 'd' a derelict freighter
  int index = 0;
  std::string name, about;         // "the rocks off Rust"; what it is, for the nav table
  glm::dvec3 at{0};                // its spot, blocks in its world's land frame
  FieldSpec field;                 // a field's makings
  u64 seed = 1;                    // a derelict's (its layout and its rooms)
  std::string layout;              // a derelict's layout ("medi_bugs")
  float yaw = 0;                   // a derelict's heading in that frame
};

// every space place of a star's system (the same world seed, the same places), and one by its key (null: none)
std::vector<SpacePlace> systemSpacePlaces(const std::string& systemKey, i32 worldSeed);
const SpacePlace* spacePlace(const std::string& key, i32 worldSeed);
// where it is in its system now (+ ahead seconds), in the system's units, and its world's land axes in the system's frame
bool spacePlacePosition(const LevelInfo& info, const std::string& key, glm::dvec3& pos, glm::dmat3* frame = nullptr, double ahead = 0);
// where a place lies off its world (blocks, that world's land-sky frame): its own spot, or the record's move of it (a
// derelict a pulse came upon: info.data spaceplaces.moved[key] = [x, y, z], sim/ship_fly.cpp's pulse encounters)
glm::dvec3 spacePlaceAt(const LevelInfo& info, const struct SpacePlace& P);
void spacePlaceMove(LevelInfo& info, const std::string& key, glm::dvec3 at);
// the sky from there: its world (the place the system model's sky is made over) and the turn (the eye at the place, the
// sky's axes its world's land axes)
bool spacePlaceSkyTurn(const LevelInfo& info, const std::string& key, SkyTurn& out, std::string& body);

// a field's rocks (made once per field and kept), and whether one is mined out just now
const std::vector<Rock>& spaceFieldRocks(const SpacePlace& f);
bool rockMined(const LevelInfo& info, const std::string& field, int rock);
int rocksMined(const LevelInfo& info, const std::string& field);   // (how many are gone now)
// where the ship's middle is in its realm (global blocks): the field's parking spot there
vec3 shipRealmMiddle(Level& lv);
// the field the ship is parked in now (null: none, or under way)
const SpacePlace* shipField(Level& lv);
// a ray (the ship realm's global blocks) against the field's rocks: the nearest hit within `reach`; false none
bool fieldRayRock(Level& lv, vec3 from, vec3 dir, float reach, int& rock, vec3& hit);
// a beam held on a rock for dt seconds: the host counts it up and breaks the rock (its yield into the player's bag); a
// guest's goes to the host (content action "rock"). Returns how far through it is (0..1)
float spaceRockBeam(Level& lv, Player& p, int rock, float dt);
void spaceRockBeamHost(Level& lv, Player& p, const std::string& field, int rock, float dt);   // (the host's side)
float spaceRockProgress(Level& lv, const std::string& field, int rock);   // 0..1 (the host's; a guest's own count)

// the spacewalk's reach round the ship (past the first its tractor beam pulls you back, past the second its teleporter
// catches you): wider while it is parked among rocks
void shipTetherRange(Level& lv, float& pull, float& catchAt);

void registerSpacePlaces();   // the rocks' system: mined rocks drifting back, a spacewalker kept out of the rocks (core/init.cpp)

// a rock broken by the ship's cannon (sim/ship_fly.cpp): out of the field a while, its pieces flying apart at realmAt (the ship
// realm's place), what it gives into the ship's hold; what went in, for the pilot ("" nothing, or it was gone already)
std::string spaceRockBreakToHold(Level& lv, const std::string& field, int rock, vec3 realmAt);

} // namespace dq
