// sim/player.h — the player (port of game/player.js + game/movement.js): movement (walk, sprint,
// sneak, swim, crawl, ladders, ledge hang/shimmy/climb, coyote time and jump buffering), health
// (no hunger: the original has none — rest heals 1 HP / 4 s, food heals), air, XP levels, armour
// slots, and the save record (the original's toJSON keys). Rules that need the level (damage,
// mining, placing...) live in sim/combat, sim/controller and sim/build.
#pragma once
#include "sim/entity.h"
#include "sim/physics.h"
#include "core/itemstack.h"
#include <optional>
#include <deque>
#include <memory>

namespace dq {

constexpr float EAT_ANIM = 0.75f;   // one bite's arm motion, seconds (the food in hand is bitten down over it)

constexpr int INV_MAIN = 36;     // 0..8 hotbar, 9..35 backpack rows
constexpr int INV_ARMOR = 4;     // head, chest, legs, feet
constexpr int INV_OFFHAND = 1;
constexpr int INV_ENDER = 27;

constexpr float PLAYER_W = 0.3f, PLAYER_H = 1.8f, EYE = 1.62f, EYE_SNEAK = 1.45f;
constexpr float GRAVITY = 28, JUMP_V = 8.6f;
// The view's height going up a step (stairs, slabs, a block's step-up): it rises at a steady rate matched to the walk,
// not an easing that starts and stops at each step (client/play.cpp; your body goes with it). Only a step: in the air
// (a jump) the view keeps up with you, catching up any step it was still climbing.
inline float viewRise(float want, float prev, float horizSpeed, float velY, bool onGround, float dt) {
  if (want <= prev || want - prev >= 1.05f) return want;
  const float rate = onGround ? 0.9f + 1.1f * horizSpeed : std::max(0.f, velY) + 6.f;
  return std::min(want, prev + rate * dt);
}
constexpr float WALK = 4.3f, SPRINT = 5.7f, SNEAK = 1.4f, SWIM = 4.4f;
constexpr float AIR_MAX = 15;    // seconds of breath (ten bubbles)
constexpr float SWIM_H = 0.6f, SWIM_EYE = 0.42f;
inline int xpForLevel(int level) { return 12 + level * 6; }

struct FlightModel;   // sim/flight_model.h
struct PackStats;     // sim/jetpack.h
// One frame of what the person wants (keyboard/mouse and pads merged). The original's convention:
// mz < 0 is forward, mx > 0 is right. *Pressed = this frame's press edge.
struct PlayerInput {
  float mx = 0, mz = 0, lookX = 0, lookY = 0;
  bool jump = false, sneak = false, sprint = false, attack = false, attackPressed = false, use = false, usePressed = false;
  bool drop = false, dropAll = false, pick = false, swap = false, place = false, crawl = false, crawlHeld = false, dodge = false;
  bool techHead = false;   // the head tech's button tapped (sim/tech.h; with none or the Scanner: the scan wave, sim/scanner.h)
  bool visor = false;      // the same button held: the analysis visor (sim/scanner.h)
  bool dampers = false;    // the pack's dampening switched (floating in no gravity: sim/space_move.cpp; tapping sneak twice does it too)
  bool hotRow = false;   // the hotbar swaps with the next row of the bag (the rows turn round like pages)
  bool padAim = false, padFire = false;   // (padFire: the right bumper held on a pad: the ship's cannon at the helm)   // the person plays on a pad just now (the ship's cannon locks on for them: sim/ship_combat.h)
  // at the helm in flight on a pad (src/client/play.cpp), the reference's pad flight: the left stick steers, the triggers
  // throttle and brake, B boosts, X lands, the bumpers roll (both at once: the pulse drive)
  bool padHelm = false; float padRT = 0, padLT = 0, padRoll = 0; bool padChord = false;
  bool freeLook = false;   // (at the helm: LAlt held, or a pad's right stick: the look free of the hull, the reticle still)
  int slot = -1, wheel = 0;
};
struct MoveOpts { bool autoJump = false; float slow = 1; bool noLedge = false, noSprint = false;
  // space (sim/space_move.cpp): the place's gravity (1 home; 0 open space: Player::spaceStep), the pack worn in the cape
  // slot (0 none, 1 jetpack, 2 thruster pack), its lift at home and how it flies in no gravity (sim/flight_model.h),
  // magnetic boots, a suit's puffs of air to drift by
  float gravity = 1; bool zeroG = false;
  int pack = 0; float packLift = 0, packClimb = 0;
  const FlightModel* flight = nullptr;
  const PackStats* packStats = nullptr;   // the pack and its tech summed (sim/jetpack.h)
  bool airless = false, aboard = false;          // an airless world (a harder kick); aboard a ship or station (it refills faster)
  bool magBoots = false, suitPuffs = false; };
struct MoveInfo { float horizSpeed = 0; bool landed = false; };
// floating, sneak held this long before it thrusts you down (shorter is a tap: twice is the dampening switch)
constexpr float SNEAK_TAP = 0.12f;

struct LedgeHang { int bx = 0, bz = 0, cy = 0; float surf = 0; int dx = 0, dz = 0; float t = 0, x = 0, z = 0; bool water = false; float shimPh = 0, shimT = 0, scrapeT = 0; };
struct LedgeClimb { float t = 0; vec3 from{0}, to{0}; float up = 0; };
// hanging on a free rope (sim/rope_swing.h): which, where it hangs from, how far down it your hands are, how long it is
struct RopeHold { u32 rope = 0; vec3 top{0}; float len = 1, maxLen = 1, t = 0; };

// how fast the arm's swing runs (swings a second) with this in the hand: a heavy axe, mace or hammer slower, a dagger or
// a knife quicker; digging never slower than a pick (the hand view and the body both play the player's one swing)
float armSwingRate(const std::string& heldId, bool digging);

class Player : public Entity {
public:
  Player();
  std::string name = "Wanderer";
  std::string skin;                 // skin id (file or creator model)
  std::string mode = "survival";    // survival | creative | adventure | spectator
  // inventory (game/inventory.js PlayerInventory): main 36 (0-8 hotbar), armour 4, backpack slot,
  // off hand, belt hook, charm, cape, the quiver (worn beside the backpack: sim/quiver.h), and the ender chest's 27
  std::vector<ItemStack> inv, armor, offhand, back, hook, charm, cape, quiver, ender;
  // the space suit, a second layer over the armour (space, stage 3; sim/suit.h): 0 helmet, 1 suit, 2 boots
  std::vector<ItemStack> suit;
  // clothes, under the armour (sim/clothing.h): 10 slots in ClothSlot order (head face neck shirt coat hands waist legs feet
  // socks). clothesSet: the starting clothes were handed out (a new player, or one from before clothes: the creator's)
  std::vector<ItemStack> clothes;
  // the suit's active tech (sim/tech.h): 3 slots, head body legs (saved as inv.tech); their cooldowns, the dash under way,
  // the jumps left in the air
  std::vector<ItemStack> tech;
  float techCd[3] = {0, 0, 0}, techDashT = 0, techDashYaw = 0;
  int airJumps = 0;
  bool clothesSet = false;
  float packFuel = 0;               // the pack's burn left, seconds (a canister from the bag fills it when it's out)
  float exposure = 0;               // 0..100: too cold or too hot for your suit (sim/suit.h); at 100 it hurts
  float dose = 0;                   // radiation taken in (every 30: a heart off your maximum, five at most; it drains slowly)
  float hazardGuard = 0, filterT = 0; // a thermal pack's guard and a toxin filter's breathing left, seconds (sim/hazard_packs.h; not saved)
  float hazardT = 0, hazardHurt = 0; // (the next look round for lava; harm waiting to be a whole point)
  bool packFiring = false, packWasJump = false, magStuck = false;   // (this step: the pack burning; the jump held last step; held to the hull)
  // floating in no gravity (sim/space_move.cpp): the pack's dampening switched off (drift; saved), and this step's push and
  // the dampers' correction (the change in speed each made: the puffs blow the other way), boosting, adrift at all; how
  // long sneak has been held (a tap is a gesture: down thrust waits for a hold)
  bool dampOff = false, packBoost = false, adrift = false;
  vec3 packPush{0}, packFix{0};
  float sneakHeldT = 0;
  // the pack where there's gravity (sim/jetpack.h): lit (burning), the ignition kick left, the Leap Jets' leap left and its
  // boost; the flame this step (0 none, 1 a steady burn, more the kick or a boost; the other players see packFiring);
  // a leap just started, a light tried with too little in the tank (the controller's sound)
  bool packBurning = false, leapStarted = false, packDry = false;
  float packIgnT = 0, leapT = 0, leapBoostT = 0, packFlame = 0;
  // the multitool in hand (sim/multitool.h): its heat (0..1; at 1 it locks), the seconds left till a locked one has cooled,
  // the next bolt's wait, how long it's been idle, charge used but not yet taken off the stack; the beam lit this step and
  // where it ends (what it's cutting), a bolt's flash and where it went (for the beam drawn: render/multitool_beam_layer.cpp)
  float mtHeat = 0, mtLock = 0, mtShot = 0, mtIdle = 0, mtDrain = 0, mtFlash = 0;
  bool mtBeam = false;
  vec3 mtEnd{0};
  float suitTank = -1;              // the helmet's tank, seconds of air (-1: full, the next time it's asked)
  bool visorDown = false;           // the helmet's visor, shut against bad air
  float visorT = 0, suitWarn = 0;   // good air breathed since it went bad (the visor lifts after half a second); the next warning chime
  float suitReserve = -1;           // the Emergency Air tech's reserve, seconds (-1: full, the next time it's asked: sim/suit.h)
  // what the others are told of your air (net/: the helm's and the tablets' warnings for the crew, the cord to your belt):
  // the tank's share (0..100) and AIR_* flags (sim/air_lines.h)
  u8 airPct = 100, airFlags = 0;
  float chokeT = 0;                 // the next gasp while choking (sim/controller.cpp)
  std::vector<ItemStack> shield;   // the shield slot: strapped on the forearm of the hand with no weapon in it, that hand still free
  bool atkOff = false;             // the swing going is the off hand's (sim/combat.cpp: the left hand's weapon, mirrored)
  ItemStack cursor;                 // stack held by the mouse in inventory screens
  int selected = 0;                 // hotbar slot
  bool flying = false, sneaking = false, sprinting = false, swimming = false, crawling = false, crawlWant = false;
  bool landCubes = false;   // a Smooth world: ground blocks go down as cubes, not into the land (the placing-mode key, held ground)
  bool dead = false;
  float eye = EYE;
  float air = AIR_MAX;
  int xp = 0, level = 0, heartCrystals = 0;
  float stamina = 100, maxStamina = 100, dodgeT = 0, dodgeYaw = 0, blockT = 0, parryFlash = 0, guardFlash = 0, secondChanceCd = 0;
  u8 atkMove = 0, atkCombo = 0;
  float atkT = 0, atkYaw = 0, atkPitch = 0, atkGap = 10;
  std::vector<u32> atkHit;
  float fuel = 0;
  float invuln = 0, hurtFlash = 0, hurtTilt = 0, burn = 0, slow = 0;
  float foodCd = 0, foodPool = 0, eatAnim = 0, attackCd = 0;
  float swingT = 0, eatT = 0, bowPull = 0;
  // what the others see of the hands (net/ sends them): a count of arm swings begun (render/char_layer.cpp counts your
  // own and plays a remote player's each time it moves on), and the block being dug and how far (its cracks drawn on
  // every screen: sim/controller.cpp damageCracks)
  u8 swingN = 0;
  float dodgeHeard = 0, parryHeard = 0, guardHeard = 0;   // (a remote player's roll and flashes as last heard: a rise is a new one)
  u8 atkHeardMv = 0; float atkHeardT = 0;   // (a remote player's weapon swing as last heard: net/protocol.cpp netAttack)
  u8 swingSeen = 0, swingQueue = 0; bool swingKnown = false;   // (a remote player's swings heard and still to play: remoteSwingStep)
  ivec3 mineAt{0}; float mineP = 0;
  json netCarry;                    // what a remote player carries in their arms, for drawing only (their own game has `carrying`)
  // a guest's hands and armour as their own game has them this moment (net/: the host draws and passes on these; its copy of
  // their bags only changes when their game saves them)
  bool netHands = false; std::string netHeld, netHeldModel, netOffItem, netOffItemModel; json netArmor, netHeldTag, netOffTag, netArmorTags;   // (the tags: their dyes and trims, net/protocol.h stackLookTag)
  json netSuit;                     // a guest's space suit as their game says (the ids of its three pieces: sim/suit.h)
  json netClothes;                  // ...and their clothes (sim/clothing.h clothesNetJson)
  // the host's drawing of a guest (net/server_host.cpp applyMe, client/session.cpp showReplicas): their news queued with its
  // moment and put on this copy when their smoothed body gets there, so what they do is seen with where they are
  std::shared_ptr<Player> netView; std::deque<std::pair<double, json>> netViewQ;
  bool fxSent = false;              // a remote player whose game is the host's: its sounds and dust come as the host's effects already
  // What Are They Up To: what the others see them doing (render/activity_layer.cpp sets your own, the net carries it)
  enum : u8 { ACT_TYPING = 1, ACT_SCREEN = 2, ACT_DOZE = 4 };
  u8 activity = 0;
  // the journal held open at their menus (render/book_model.h): a page turned each time this counts up (Q / LB back,
  // RB / another screen on); bookDir the way the last one went (+1 on, -1 back)
  u8 bookFlip = 0; i8 bookDir = 1;
  // what's on their open journal's pages, as the others see it (a small JPEG, base64; ui/book_ui.cpp), and its version
  std::string bookPic, bookLay; u32 bookPicV = 0; double bookPicAt = 0;   // bookPicAt: when it last changed (steady clock s; the host sends it on then, and now and again)   // bookLay: where the book and its ribbons are in the picture (render/journal_model.h)
  // working a station in the world (ui/cinematic.h): which (0 a table, 1 an anvil, 2 enchanting, 3 brewing, 4 a furnace;
  // -1 none), where the working hand is, a count of things set down / hammer blows: the others see the body do it
  i8 stationKind = -1; vec3 workAt{0}; u8 workTap = 0;
  // at a screen in the world (stationKind 20: ui/world_screens.h): the app shown on it (its place + 1; 0 none), the line
  // chosen and the list's scroll, so the others see the same screen as you use it
  u8 screenApp = 0, screenSel = 0, screenScroll = 0;
  float typeRate = 0;   // characters a second while typing (the bubble's dots bounce faster)
  std::string eatId;   // the food being eaten while eatAnim runs (bitten down in their hand: assets eatModelKey), sent to the others
  bool scoping = false;   // looking through a spyglass (use held): the view narrows (client/play.cpp), the arm up to the eye
  bool sleeping = false;            // in bed (until morning or getting up)
  float regenTimer = 0, drownT = 0, burnT = 0, hotT = 0, cactusT = 0, acidT = 0;
  double lastHurtT = -100;          // level clock (Level::info.time is wrapped; we use a running clock, see sim/gameplay)
  bool hasFallStart = false; float fallStart = 0;
  bool hasLastSafe = false; vec3 lastSafe{0};
  bool gliding = false; float glideBoost = 0;   // elytra (sim/elytra.h): the glide pose flag, a rocket's boost left
  float maxAir = AIR_MAX;
  vec3 spawnPoint{0, -1, 0};        // bed/respawn anchor (y < 0 = world spawn)
  int spawnRealm = 0;
  json grave;                       // {realm,x,y,z} of the last grave, or null
  json carrying;                    // carried in the arms: {kind:'block'|'mob', ...} or null
  json pocketReturn;
  json stats = json::object();      // blocksMined, mobsKilled, bossesKilled, deaths (+ rpg/skills keys owned by their systems)
  std::string brokeSomething;
  Contacts contacts;
  // movement state
  std::optional<LedgeHang> hang;
  std::optional<LedgeClimb> climb;
  std::optional<RopeHold> ropeHold;
  u32 ropeLast = 0; float ropeAgain = 0;   // (just let go of that one: not caught again at once)
  bool hitWall = false, hitWallLast = false, hitCeiling = false, bounced = false, justGrabbed = false;
  float airStep = 0, airT = 0, jumpBuf = 0, crawlHold = 0;
  bool jumpHeld = false, mvJumpHeld = false, jumped = false, shimSound = false;
  // animation (for renderers: view bob, arm swing, equip)
  float bob = 0, bobAmt = 0, swing = 0, equip = 1, stepAcc = 0, swimPh = 0, dustAcc = 0;
  bool swinging = false, wasWater = false;
  // an overhand throw just begun (render/char_layer.cpp copies it onto that swing): 1 the main hand, 2 the off hand
  u8 throwArm = 0; float throwArmFor = 0;
  // what started this swing (not saved, not sent), so the hand view and the body draw the one clock the same way:
  // 0 an attack (a blow at the air or a creature, a cast, a throw: the classic swing), 1 digging a block (the dig
  // pump), 2 a use (a block set down, a door, a pickup, a station: the place pump)
  u8 armJob = 0;
  // start the arm's swing (one at a time: a new one only once this one is past 0.6); job as armJob
  void startSwing(u8 job) { if (swing == 0 || swing > 0.6f) { swing = 0.0001f; armJob = job; } }

  ItemStack& held() { return inv[selected]; }
  bool creative() const { return mode == "creative"; }
  float health() const { return hp; }
  int give(ItemStack s);            // main slots then an equipped backpack; returns leftover count
  float heal(float n);              // returns the amount healed
  void recalcMax();                 // 20 + 2 per heart crystal (max 10) + charm hearts
  int addXP(int n);                 // returns levels gained

  // movement (Player.move + movement.js): updates pos/vel/onGround/eye/h
  MoveInfo move(const World& w, const PlayerInput& in, float dt, const MoveOpts& opts);

  json save() const override;
  void load(const json& j) override;
private:
  MoveInfo baseMove(const World& w, const PlayerInput& in, float dt, const MoveOpts& opts);
  MoveInfo climbStep(const World& w, float dt);
  MoveInfo ropeStep(const World& w, const PlayerInput& in, float dt);
  MoveInfo spaceStep(const World& w, const PlayerInput& in, float dt, const MoveOpts& opts);   // no gravity (sim/space_move.cpp)
  bool magFooting(const World& w) const;   // magnetic boots: something solid right under your feet to hold to
};

// ledges by the blocks' real heights (player.js 0.9.0.41)
bool ledgeSurface(const World& w, int x, int cy, int z, float& surf);
bool ledgeRoom(const World& w, int bx, int bz, float s, float halfW);

// A remote player's arm (sim/net_interp.cpp), every frame: the swings their game began (swingN, sent) played through at
// `rate` cycles a second, one after another — never cut short or restarted by a packet; while they dig, it keeps
// cycling on its own (the packets' timing never shows in it).
void remoteSwingStep(Player& p, float dt, float rate);
// The host's drawing copy of a guest (Player::netView), every frame: its own clocks run on (a swing, a roll, a flash, a hurt)
// and it takes the body's identity and the look kept in its data (hidden gear, cape, in bed, a cast rod)
void advanceReplicaView(const Player& body, Player& view, float dt);

} // namespace dq
