// sim/controller.h — one person playing (port of game/local.js LocalPlayer's rules + game/build.js,
// the player side of game/blocks2.js, blockfx.js flint/bone meal, furniture.js sitting and shelves,
// furnish.js sneak-placing, game/itemfix.js eating, fairplay.js food over time).
//
// A PlayerController drives a Player each frame from a PlayerInput: movement, breath, regen, fire,
// falls, the crosshair target, mining (speeds, tool tiers, drops, XP, tree felling), placing every
// block kind, using blocks and items, eating, attacking, carrying things, ground storage, beds, seats,
// buckets, dropping, pick block, creative flight. It runs in dqcore, so the dedicated server can
// drive remote players with the same code. Screens are asked for through the EventBus
// ("screenOpen" [player, kind, opts]) and the UI calls back into the controller/inventory.
#pragma once
#include "sim/jetpack.h"
#include "sim/hands.h"
#include "sim/gameplay.h"
#include "sim/combat.h"

namespace dq {

struct Mining { bool active = false; int x = 0, y = 0, z = 0; BlockId id = 0; float progress = 0, time = 0, pt = 0; };
struct Crack { int x, y, z, stage; };

class PlayerController {
public:
  PlayerController(Level& lv, Player& p);
  Level& lv;
  Player& p;
  World& world() { return lv.world(p.realm); }

  void update(float dt, const PlayerInput& in);   // LocalPlayer.update (call every frame the player is in the world)
  void respawn();                                 // from the death screen

  // the crosshair
  RayHit target;                 // block under the crosshair (hit=false: none)
  u32 targetEnt = 0;             // creature/vehicle under the crosshair
  vec3 targetPoint{0};
  bool aimOverride = false; glm::dvec3 aimOrigin{0}; vec3 aimDir{0};   // over-the-shoulder camera: aim from the camera
  Mining mining;
  bool mtBeamNow = false; vec3 mtAtNow{0};   // the multitool's beam lit this step and where it ends (sim/multitool.h)
  int placeMode = 0;             // 0 normal, 1 vertical slabs / upside-down stairs and trapdoors (R)
  float breakCd = 0, useRepeat = 0, bowPull = 0, landT = 0, shakeAmt = 0;
  bool useArmed = false, jumpWas = false, sneakWas = false, fightHold = false;
  bool jumpFromBed = false;   // (the jump that got you up: no leap off the bed or pad till it's let go)
  bool helmTip = false;   // (told once how the helm takes sneak in the air)
  bool helmLookOn = false; float helmYaw0 = 0, helmPitch0 = 0, helmOffY = 0, helmOffP = 0;   // (the helm's free look: the hull's view and the look off it)
  bool handsStations = false;   // Options → Hands-on Stations (set each frame by the client): the grindstone, smithing, loom, fletching and
                                  // cartography tables worked in the world (the hands-on stations): use lays what's held on the spot you point at (an empty
                                  // hand takes it back), striking it does the work; sneak + use opens its scene
  ivec3 strikeAt{0, -9999, 0}; int strikes = 0; double strikeT = -10;   // the blows on a station's work so far
  bool handsStrike(const RayHit& hit);
  double handsHoldAt = -10;
  GrindSession grind;           // a piece held to a grindstone's wheel (sim/hands.h)
  bool grindPose = false;       // your body holding it there (stationKind 6, workAt the wheel), let go a moment after   // when use was first pressed on a hands-on station (held a second: the whole stack goes in)   // true: a blow on a station's work (no digging)
  bool chestLids = false;   // Options → Leave Chests Open (set each frame by the client): use lifts a chest's lid and leaves it up
  float castWaitR = -1, castWaitL = -1; bool castHoldR = false, castHoldL = false;   // the spell hands (interact)
  double t = 0;                  // this controller's clock (the original's g.time)
  double lastJump = -10, interactAt = -10, carryHint = -10;
  bool ledgeTip = false, chewTip = false, ropeTip = false;
  void packFx(float dt);   // the pack's burn, seen and heard (floating: its jets and the dampers' puffs)
  void packOpts(MoveOpts& mo);   // the pack and its tech into the move's options (sim/jetpack.h)
  PlayerInput floatInput(const MoveOpts& mo, const PlayerInput& in);   // floating: the dampening switched; the move's input
  void packAfterMove(const MoveOpts& mo, float dt);   // the tank's refill, the pack's sounds and burn
  PackStats packNow;       // the pack and its tech this step (sim/jetpack.h)
  float packFxT = 0;   // the next puff of the pack's burn (sim/space_move.cpp)
  float packHissT = 0, packPuffT = 0, packWashT = 0, packWashA = 0; int puffSide = 1; bool adriftTip = false;   // (washT/A: the jet wash's next puffs, their turn)   // (floating: the jets' hiss, the dampers' puffs and which side puffs next; the first float's hint)
  bool usedOnEntity = false;   // (the use held down was spent on a creature or a cart: use())
  float fallDistSeen = 0;
  float breathAcc = 0;           // a breath of fog in the cold, every few seconds        // the fall we last wrote to Entity::fallDist
  json we = json::object();      // world editing: pos1, pos2, clip, undo, redo
  std::vector<std::string> chatHist;

  // ---- rules (local.js) ----
  void updateTarget();
  void interact(float dt, const PlayerInput& in);
  void handCasting(float dt, PlayerInput& in, Entity* te);
  void use(bool repeat, const PlayerInput& in, bool fromOff = false);
  void useOffhand(bool repeat, const PlayerInput& in);
  float breakTime(BlockId id, const RayHit* hit);
  bool canHarvest(BlockId id);
  void breakBlock(int x, int y, int z);
  void swingArm();                 // the arm's swing for a use (Player::armJob 2, the place pump)
  void swingAttack();              // the arm's swing for a blow at the air or a cast (armJob 0, the classic swing)
  void swingPlace();               // swingArm, and that swing is setting a block down
  void swingThrow(bool offhand);   // swingArm, and that swing is an overhand throw (Player::throwArm)
  bool useFromOff = false;         // use() is the off hand's stack this call (swapped into the main hand)
  int targetQuarter() const;
  vec3 hitFrac(const RayHit& hit) const;
  ivec3 placeTarget(const RayHit& hit) const;
  bool blockedByBody(int x, int y, int z);
  void liftBodiesOnto(int x, int y, int z);   // (a Smooth world: whoever's feet dip into a block just put down stands on its top)
  void pickBlock(const RayHit& hit);
  void dropHeld(bool all);
  void throwStack(ItemStack s);
  void breathe(float dt);
  void hurt(float amount, const DamageSource& src) { damagePlayer(lv, p, amount, src); }
  void toastMsg(const std::string& m, const std::string& kind = "") { toast(lv, p, m, kind); }
  void weClick(int which);

  // ---- building (build.js + blocks2.js + furniture.js) ----
  bool placement(const RayHit& hit, BlockId bid, Placement& out);    // false = refused
  void placeBlock(const RayHit& hit, const ItemDef& def, ItemStack& held);
  bool useBlockAt(const RayHit& hit, ItemStack* held, const ItemDef* def);
  bool supportOK(BlockId bid, int x, int y, int z, u8 meta);
  bool plantItem(const ItemDef& def, const RayHit& hit, ItemStack& held);
  void useBonemeal(const RayHit& hit, ItemStack& held);
  void useFlint(const RayHit* hit, ItemStack& held);
  void useBucket(const ItemDef& def, ItemStack& held);
  bool bucketWaterlog(const ItemDef& def, ItemStack& held);
  void afterBreak(int x, int y, int z, BlockId id, u8 meta);
  void sleep(int x, int y, int z, u8 meta);
  bool sitOn(int x, int y, int z);
  void dismount();
  bool putDown(const RayHit& hit, ItemStack& held);
  bool leanDown(const RayHit& hit, ItemStack& held);   // a long thing set down against a wall leans on it
  void usePile(const RayHit& hit, ItemStack* held);
  void pickUpBlock(int x, int y, int z);
  void placeCarried();
  void editSign(int x, int y, int z);
  bool eatFood(ItemStack& held, const ItemDef& def, bool repeat);
  void heldBecomes(ItemStack s);   // replace the held stack (bucket emptied, bowl left...)
  void consumeHeld(int n = 1);     // creative keeps it

private:
  void scanTree(int x, int y, int z, std::vector<std::array<int, 4>>& logs, std::vector<std::array<int, 4>>& leaves, bool& ok);
  void fellTree(int x, int y, int z, const std::vector<std::array<int, 4>>& logs, const std::vector<std::array<int, 4>>& leaves);
  void updateHeldTools(float dt, const PlayerInput& in);
  void tickSurvival(float dt, const MoveInfo& mv);
};

// Blocks left half-broken keep their cracks for a while and slowly mend (blockfx.js).
void rememberDamage(Level& lv, const Mining& m);
float damageFor(Level& lv, int x, int y, int z, BlockId id);
void forgetDamage(Level& lv, int x, int y, int z);
std::vector<Crack> damageCracks(Level& lv, World& w, vec3 cam, const Mining* current);   // for the renderer

// A joined world: the creatures and much of the world's state are the host's, so a use that changes them is asked of
// the host (net ACT "use"): useOnHost sends it (kind "ent" / "block" / "item", our slot, sneak, look, the target) and
// returns true; the host's runGuestUse does it with that player's mirror, running the same hooks as for its own player.
// What changes comes back in snapshots, block updates and the guest's bags.
bool useOnHost(PlayerController& pc, const std::string& kind, const RayHit* hit = nullptr, u32 ent = 0);
void runGuestUse(Level& lv, Player& mirror, const json& a);

// sitting: where can you sit, how high (pixels) and facing which way (furniture.js seatAt)
bool seatAt(World& w, int x, int y, int z, float& top, float& yaw, bool& hasYaw);
void registerBuildEntities();
// Block entities in the original's format, created on first use: chest/barrel {type:'chest', items[27]},
// furnaces {type:'furnace', items[3], burn, burnMax, cook}, shelves/bookcases, piles. Null if the block has none.
json* containerEntity(World& w, int x, int y, int z);
// The other half of a double chest (ui/invui.js chestPartner), if any.
bool chestPartner(World& w, int x, int y, int z, ivec3& out);

} // namespace dq
