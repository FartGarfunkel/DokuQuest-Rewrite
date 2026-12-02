// sim/trail.h — the fragment trail in play (gen/trail.h has the plan: which stars, which worlds, which guardians).
//
// The story belongs to the world: its state is the save's lv.info.data["trail"] (sent to friends with the rest of the
// story's state), each player's own share an echo in their record (p.stats["trail"]["echo"]):
//   plan    the plan as first made for this save (pinned: the galaxy's numbers may change, a save's trail never moves)
//   pre     the fragments the rift had already drunk when the trail came (an older save's, from the home world's keepers
//           and great foes): they stay given, and that many of the first guardians give rift crystals in place of theirs
//   sealed  the rift was sealed before the trail came: the trail is the next turning (no fragments; crystals)
//   down    {k: day} the guardians beaten         dropped {k: 1} the fragments their falls gave (never twice)
//   wells   {k: day} the rift wells tuned          plans  [drive...] the drive patterns the world's fabricators know
//   centreAt {realm, x, y, z} the Centre's arena floor (the gateway's foot there), once someone has stood in it
//
// Fragments are set at the rift in the village square as ever, or in the Rift Compass anywhere at all: either way the rift
// drinks it (rift.frags), the tear at home widens, and the tenth makes the gateway (sim/rift.cpp riftOpenGate), at home
// and at the Centre, where his realm (and the finale) waits.
//
// The ship: the colour drives (the Ember, Verdant, Azure and Violet Drives open red, green, blue and violet stars; the
// Heart Drive the Centre), made at the fabricator once a guardian has taught it and fitted by hand on the drive core like
// the coil boosters (shipRec "drives"). A colour the ship has no drive for is shut, but never the near six, home, or a star
// it has been to. The rift wells: each fragment taken tunes a well in its system that throws the ship (no fuel) to the
// arrival star at the next band's edge, and back.
#pragma once
#include "gen/trail.h"
#include "sim/level.h"
#include <string>
#include <vector>

namespace dq {

class Player;
struct NavDest;

json& trailRec(Level& lv);
const TrailPlan& trailPlanOf(Level& lv);       // the save's (pinned) plan
void trailEnsure(Level& lv);                   // the host's, on opening: the plan pinned, an older save's fragments counted (once)
int trailNext(Level& lv);                      // the step whose guardian is next (the lowest not beaten): 1..10; 11 all beaten
bool trailFallen(Level& lv, int k);
int trailPre(Level& lv);
bool trailGivesFragment(Level& lv, int k);     // its guardian's fall gives a fragment (not one given at home already; not after the seal)
std::vector<std::string> trailPlansKnown(Level& lv);   // "ember" ... "heart": the drive patterns the fabricators know
bool trailPlanKnown(Level& lv, const std::string& drive);
bool trailWellOpen(Level& lv, int k);          // F_k's well tuned (k 1..8)
// a guardian beaten (k 1..10): its drops at `at` in `realm` (the fragment, or crystals; a heart crystal; a suit module for
// the next band; the Rift-Crowned's flight), its well tuned, its drive's pattern learnt, an echo for each player near
void trailGuardianFell(Level& lv, int k, int realm, vec3 at);

// ---- the ship ----
std::vector<std::string> shipDrivesFitted(Level& lv);
bool shipDriveFitted(Level& lv, const std::string& drive);
bool trailFitDrive(Level& lv, Player& p);      // the drive in hand, used on the drive core aboard (sim/ship.cpp)
bool trailIsDrive(const std::string& itemId);
// a jump to `to` the ship's drives can't make: why (true: open)
bool trailJumpOpen(Level& lv, const GalaxyStar& to, std::string& why);
void trailNavDests(Level& lv, std::vector<NavDest>& out);   // the wells' jumps and the Heart Drive's, from where the ship is
// the next star on the way to the next fragment from where the ship is (a hop of its route, the well's far mouth, the Centre):
// its key, "" when the ship is off the way (tests and /ship goto trail)
std::string trailNextHop(Level& lv);
// off the way: the ship is at a star that isn't on the next fragment's route (nor the last guardian's star, whose well leads
// on), and the fragment's star is beyond the drive's reach. Then `star` is the guide star to go back to (the furthest along
// the route the drive reaches from here, else the nearest of them) and `ly` how far it is. false: on the way, or no need
bool trailWayBack(Level& lv, std::string& star, double& ly);
std::string trailStarName(const std::string& starKey);   // a star's name ("Pherren"), or "a star" when it has none
// where the teleporter can put you down by a fragment world's arena ({x, y, z}); false: no arena on this world
bool trailBeamSpot(Level& lv, int realm, vec3& at);

// ---- the Rift Compass ----
// the fragment in hand (or in the pack) set in the compass the player carries, or (atPanel) in the ship's Rift Compass
// panel it was used on
bool trailSetFragment(Level& lv, Player& p, bool atPanel = false);
struct TrailBearing {
  bool ok = false;      // something to point at
  int step = 0;         // its step (1..10)
  bool onWorld = false; // on the arena's world: dir and blocks are to the arena
  bool inSystem = false;// at its star (another of its worlds, its station, the ship over one): dir is meaningless
  vec3 dir{0, 0, -1};   // the way in the world's frame (x, z; the galaxy's x and z off-world)
  double ly = 0;        // light-years to its star (0 there)
  float blocks = 0;     // on its world: blocks to the arena
  int brightness = 0;   // fragments set (0..10)
  bool offRoute = false;// off the guide stars with the fragment out of reach: dir and text are the way back (trailWayBack)
  std::string backStar; double backLy = 0;
  std::string text;     // a short line: "The second fragment: 340 light-years, toward the core"
};
TrailBearing trailBearing(Level& lv, const Player& p);

// ---- the home world's great foes (sim/rpg.cpp onGreatFoeDied): their rewards now that the fragments are in space ----
void trailGreatFoeReward(Level& lv, int realm, vec3 at, bool firstEver);

// ---- what the journal and the map read ----
std::string trailStepName(int k);              // "the first fragment" ... "the tenth fragment"
std::string trailGuardianName(int k);          // "the Dune Maw"

void registerTrail();                          // the system (guardians in their arenas), its events, /trail (initCore)

} // namespace dq
