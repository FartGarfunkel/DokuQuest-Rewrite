// sim/derelict.h — aboard a derelict freighter (stream 10; its rooms: gen/derelict_realm.h; its place in its system:
// sim/space_places.h). The ship goes alongside; its teleporter puts you on the beam pad in the hangar, and that pad (or the
// ship's beacon, from anywhere aboard) takes you back. Its life support long dead: no air, a killing cold (its numbers in
// data/space/space_places.json "derelict"), its gravity plating still working. Its stores hold the reference's abandoned-
// freighter tables (rolled the first time someone comes near one, the same for everyone: its own seed). What went wrong
// aboard, by its layout:
//   bugs      crawlers lurking in its rooms, woken when you first come aboard
//   floaters  drifting mines that burst when you come close (a beam or a bolt sets them off from afar)
//   turrets   ceiling turrets still on guard, firing at anyone they see (a beam held on one breaks it)
//   slime     pools of something that eats through boots
// Its record: the world's "derelicts": {key: {"woke": bool, "gone": [hazard ids]}} (sent to guests with the story's state).
#pragma once
#include "gen/derelict_realm.h"
#include <string>

namespace dq {
class Level; class Player;
struct SpacePlace;

const SpacePlace* derelictOfRealm(Level& lv, int realm);        // the derelict whose rooms a realm holds (null: none)
int derelictRealmFor(Level& lv, const std::string& key);       // a derelict's realm by its place key (-1: none yet)
const DerelictPlan* derelictPlanOf(Level& lv, int realm);       // its plan (null: no derelict there)
vec3 derelictArrival(Level& lv, int realm);                      // where you beam in (global)
bool derelictHazardGone(Level& lv, const std::string& key, u32 id);
vec3 derelictHazardPos(const DerelictHazard& h, double clock);   // where it is now (global): a floater drifts about its spot
// a ray (global, the derelict's realm) against its live floaters and turrets: the nearest within reach (false none)
bool derelictRayHazard(Level& lv, int realm, vec3 from, vec3 dir, float reach, u32& id, vec3& hit);
// the beam (or a bolt: dt 0, a hit) on a hazard: the host's side; a guest's goes as content action "dhz"
void derelictHazardHit(Level& lv, Player& p, u32 id, float dt);
void registerDerelicts();   // its system: the stores' rolls, the hazards (core/init.cpp through registerSpacePlaces)

} // namespace dq
