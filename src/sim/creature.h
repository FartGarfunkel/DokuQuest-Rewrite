// sim/creature.h — creatures (game/entities.js Mob and the modules layered on it: nightmobs, monsters,
// quarrels, bestiary, husbandry, pets, aquatic, dismember, skymobs). One Creature class like the original's
// Mob; the type (reg().mobs = MOB_TYPES) decides the brain. Runs on the server (no GL).
//
// Brains live in: creature.cpp (core update, hurt, die), creature_monsters.cpp (night crowd, 0.8.3 monsters,
// the Cinder Golem, quarrels), creature_beasts.cpp (0.8 animals, farm animals, bees, pets, riding),
// creature_rig.cpp (rig animation + dismemberment), mobai.cpp (path finding).
#pragma once
#include "sim/level.h"
#include "core/itemstack.h"
#include <set>
#include <optional>

namespace dq {

class Player;

// One MOB_TYPES entry, parsed for the hot paths (the json stays in `j`).
// a mob whose model key names a PLAYER SKIN (e.g. herobrine with "herobrine.png"): it is drawn as a voxel
// character like the players (render/creature_layer), so its render rig is always the biped regardless of skin.
struct CreatureType {
  std::string key, model, label, voice, sound, ai, faction, family, element, ride;
  std::string ways;                   // a kit creature that behaves as another kind does (mobs.json "ways": a wisp's volleys, a slime's hops); "" its own
  const std::string& waysKey() const { return ways.empty() ? key : ways; }
  bool explicitSkin = false;          // mobs.json said "skin": "<file>.png" (as opposed to inferring it from the model name)
  std::string skin;   // a player-skin reference for this mob ("" = the voxel models in data/models.json)
  std::vector<std::string> variants, food, prey;
  float hp = 10, w = 0.3f, h = 0.9f, speed = 1, run = 0, fly = 0, swimSpeed = 0, damage = 0, knockResist = 0, skittish = 0, glows = 0;
  int xp = 0;
  bool hostile = false, special = false, boss = false, undead = false, fireImmune = false, ranged = false, climber = false, flyer = false,
       hopper = false, slimy = false, swims = false, walks = false, water = false, farm = false, woolly = false, layer = false, floaty = false,
       grazer = false, pecker = false, herd = false, pack = false, protective = false, angersWhenHurt = false, stalker = false, nocturnal = false,
       retaliates = false, rams = false, spit = false, curls = false, roosts = false, perches = false, stings = false, school = false, puffs = false,
       playful = false, needsAir = false, playsDead = false, frogTongue = false, ambient = false, displays = false, bear = false, snake = false,
       dayNeutral = false, noPush = false, fleesSun = false, npc = false, noDismember = false, carry = false, spirit = false, phase = false;   // phase: drifts through leaves (the October ghost)
  // what can be done with it (mobs.json; data/mob_traits.json for the imported creatures), read through sim/mob_carry.h:
  // "carry": "any" (true) anyone lifts it in their arms (sneak + use, empty hand; a tamed one only its owner), "pet" only
  // its owner once tamed (a wild one goes in a wicker basket), "basket" only in a wicker basket, false/absent never.
  // "tame": {"foods": [...], "chance": 0..1} what wins it over; "mount": {"speed", "jump"} ridden once tamed and saddled.
  // "aquatic": lives in water only (swims at depth, flops and suffocates on land); "amphibious": swims and walks.
  std::string carryMode;
  std::vector<std::string> tameFoods; float tameChance = 0;
  bool mount = false; float mountSpeed = 7, mountJump = 8, mountSeatY = 0;   // seatY: the rider's seat over its feet (blocks; 0: the model's, or 0.7 of its height)
  bool aquatic = false, amphibious = false;
  int medium = 1;   // what it swims in (data "swimsIn"): 1 water, 2 lava (the laviathan) — reg().tLiquid's numbers
  bool tameable() const { return !tameFoods.empty() && tameChance > 0; }
  bool tamesWith(const std::string& item) const { return std::find(tameFoods.begin(), tameFoods.end(), item) != tameFoods.end(); }
  bool hasTint = false; vec4 tint{0};
  std::vector<std::string> skinGlowParts;      // mobs.json "skinGlow": ["head"] — skin parts drawn unlit (herobrine's white eyes)
  bool eyeGlow = false;                        // mobs.json "eyeGlow": its skin's white eye pixels drawn unlit (herobrine's, by default)
  struct Drop { std::string id; int lo = 0, hi = 0; float chance = 1; };
  std::vector<Drop> drops;
  struct OnHit { float slow = 0, chill = 0, poison = 0, fire = 0, wither = 0; bool any = false; } onHit;
  // A look of its own with a story (mobs.json "variantDefs", tools/port/mob_variants.py): a model of its own, how often,
  // where it turns up (lands, underground, near a village, the dark), what it carries, what it drops on top of the usual.
  struct VariantDef {
    std::string model, label, held;
    float w = 1;
    std::vector<std::string> lands;      // habitats (sim/creature_spawn.cpp habitatAt names); empty = anywhere
    bool cave = false, surface = false, village = false, water = false;
    int dim = -1;                        // only in this dimension (-1 = any)
    std::vector<Drop> drops;
    bool open() const { return lands.empty() && !cave && !surface && !village && !water && dim < 0; }
  };
  std::vector<VariantDef> vdefs;
  const VariantDef* vdef(const std::string& model) const { for (auto& v : vdefs) if (v.model == model) return &v; return nullptr; }
  json j;
  bool eats(const std::string& item) const { return std::find(food.begin(), food.end(), item) != food.end(); }
  bool hunts(const std::string& t) const { return std::find(prey.begin(), prey.end(), t) != prey.end(); }
};
// true when this entity draws as a voxel character from a player skin instead of its data/models.json rig
// (a mobs.json entry with "skin": "<file>.png", e.g. herobrine); render/creature_layer.cpp checks it per frame.
bool isSkinMob(const std::string& key);
const CreatureType* creatureType(const std::string& key);   // nullptr if not a MOB_TYPES key
bool isCreatureType(const std::string& key);
void reloadCreatureTypes();                                  // after data packs / mods changed reg().mobs

// what hurt something (the original's src object)
struct DamageSrc {
  std::string type;      // "mob", "projectile", "arrow", "explosion", "lava", "burn", "drown", "poison", "magic", "cactus", "" ...
  std::string element;   // "fire", "frost", ""
  std::string tool;      // tool kind of the weapon ("axe", "sword", "arrow"...) — decides severing
  u32 attacker = 0;      // entity id (player or creature; for arrows the archer)
  float knock = -1;      // < 0 = default (5)
  bool weapon = false, noEffect = false, bypassArmor = false;
  bool hasRay = false; vec3 rayO{0}, rayD{0};   // where the blow came from (dismemberment)
  int ench = 0;          // an arrow: its bow's enchantment levels (sim/wither_storm.cpp)
  float pierce = 0;      // the share of its armour the attacker ignores (sim/balance.h)
  int armorSlot = -1;    // 0 helm, 1 chest, 2 legs, 3 boots; -1 the whole suit
  bool metGuard = false; // the claw met the shield / weapon guard
  int hitPart = -1;      // posed mesh part the blade overlapped; -1 none
};

struct Move { float want = 0, dir = 0; };
using OptMove = std::optional<Move>;

// A rig's per-creature animation memory (render/rigs2.js rigLife, anim.js turn lean, aquatic.js squid)
struct RigLife {
  bool init = false; float lifeT = 0, yaw = 0, turn = 0, sp = 0, acc = 0, tail = 0, tailV = 0, idle = 0, rest = 0, ear = 2, earK = 0, sink = 0, shake = 0;
  int earSide = 1; bool wet = false; float lookT = 0, look = 0, cock = 0;
  float anT = -1, anYaw = 0, anLean = 0;
  float aggro = 0, gallopW = 0, landK = 1;   // lifelike ramps: arms up while hunting, trot to gallop; how hard the last landing was
  float sqAge = -1, tilt = -1, sqYaw = 0, sqRoll = 0;
  // a fragment guardian's poses eased in and out (sim/guardian_pose.cpp): open to blows, roaring, its mouth, its last frame
  float gOpen = 0, gRoar = 0, gMaw = 0, gLast = -1;
  // sim/creature_rig.cpp rigBlend: easing from one state's pose to the next (sitting down, lying down, a jump, swimming)
  u32 bKey = 0; float bT = 0, bDur = 0, bLast = -1; std::vector<vec3> bFrom, bShown; vec3 bFrom3{0}, bShown3{0};
};

constexpr float DEATH_LINGER = 1.6f;   // seconds from the killing blow to the puff (the body topples, then lies there)

class Creature : public Entity {
public:
  explicit Creature(const std::string& type);
  const CreatureType* T;               // never null
  std::string variant;                 // model key when the type comes in coats/colours
  const std::string& modelKey() const { return variant.empty() ? T->model : variant; }
  std::string label() const;           // "a miner skeleton" for a variant with a story, else the type's label ("" if none)
  bool alive() const { return deathTime == 0; }
  bool ghost = false;                  // a network replica: only smooths toward snapshots
  bool calm = false;                   // dev zoo: stands still, never attacks

  // ---- motion / animation (rigs read these) ----
  float walk = 0, walkAmt = 0, speedNow = 0, lastWant = 0, landT = 0, fallV = 0, swingT = 0;
  u8 atkMove = 0, atkCombo = 0;          // a player-like cut (sim/attack_moves.h): zombies with swords swing these
  float atkT = 0, atkYaw = 0, atkPitch = 0;
  u32 atkTarget = 0;
  std::vector<u32> atkHit;
  bool hitWall = false, hitCeiling = false, wantJump = false, lockMove = false;
  bool seatedPin = false;   // sat on a seat (a townsfolk at a table, on a bench): held where it's put, not pushed up out of a chair's box
  float flyVy = 0, swimVy = 0, swimPitch = 0; bool hasFlyVy = false;
  float breathT = 0, hoverT = 0;       // dragons (sim/dragons.cpp): breathing / hovering, for the wing beat
  float headYawRel = 0, headPitch = 0;
  u32 lookAt = 0;
  RigLife life;
  RigLife ownLife;   // the life layer of its own body (sim/creature_rig.h ownRigModel) when an imported one replaced it
  std::vector<mat4> mats;              // last pose (part matrices, model space; empty = none)

  // ---- life ----
  float deathTime = 0, burn = 0, burnTick = 0, slowT = 0, attackCd = 0, invulnT = 0, poisonT = 0, poisonTick = 0, acidT = 0, witherT = 0, witherTick = 0;
  std::string state = "idle"; float stateT = 0;
  struct Attack { bool on = false; std::string kind; float tele = 0, progress = 0, yaw = 0, start = 0, t = 0; int left = 0; std::set<u32> hit; } attack;
  bool enragedOnce = false;
  float wanderT = 0, wanderDir = 0; bool wanderOn = false;
  float panicT = 0, soundT = 0, hopT = 0; u32 fleeFrom = 0; int fleeTurn = 0;
  // an animal's own temper (sim/creature.cpp temper(): 0 easy-going, 1 shy, 2 curious; kept in data "tp"), how long a curious
  // one still cares to look at you, and whether it's only stepping out of your way (a shy one of a calm kind)
  float curiousT = 12; bool shyStep = false;
  int temper();
  bool stag = false;
  // farm animals
  float loveT = 0, breedCd = 0, growT = 0, eggT = 0; bool baby = false, kept = false, sheared = false, fed = false;
  std::string color;
  std::string heldItem, offItem;
  void rollArmour();
  const std::string& armourPiece(int slot) const;    // data["armor"][slot]: 0 helmet .. 3 boots ("" = none)
  float armourPoints() const;
  // the night crowd
  bool aiming = false, sees = false, yelled = false; float shootT = -1, strafeT = 0, losT = 0, huntT = 0, alertT = 0, quarrelT = 0; int strafe = 1;
  // set by a ranged attacker's AI each tick it aims: its body turns to face this while its feet go the move's way (strafing,
  // backing off) — it shoots only once it faces its mark (facingTo). NAN: it faces the way it goes
  float aimYaw = NAN;
  bool facingTo(vec3 at, float within = 0.4f) const;
  u32 quarrel = 0, leader = 0, wary = 0; float waryT = 0;
  bool hasShade = false; vec3 shade{0}; float shadeT = 0;
  float fuse = 0; int size = 0;
  int surf = 0; float wallYaw = 0, pounceCd = 0, tp = 0, tr = 0; bool climbing = false, hasTilt = false; vec2 surfaceTilt{0};   // surf 0 ground 1 wall 2 ceiling
  float drinkT = 0, drinkCd = 0, throwT = 1.5f, retreatT = 0, volleyT = 2, dawnT = 0, leapCd = 0, slamT = 0; int shots = 0;
  float angryT = 0, lungeT = 0, restT = 0, dryT = 0, flopT = 0, seekT = 0; u32 foe = 0; int flopSide = 0; bool hasWaterTo = false; vec2 waterTo{0};
  float striking = 0, strikeCd = 0, rattleT = 0; int stings = 0; bool rattling = false, coiled = false, tongueOut = false;
  // the 0.8 animals
  float hunger = -1, scanT = 0, curlT = 0, rearT = 0, displayT = 0, croakT = 0, tongueT = 0, ramT = 0, spitT = 1, grazeT = 0, grazeMax = 1, peckT = 0, flutterT = 0;
  u32 nearPred = 0, nearPrey = 0, herdMate = 0, parent = 0; int herdCount = 0; float parentT = 0;
  bool curled = false, sitting = false, sleeping = false, ramming = false, ramOnce = false, roosting = false, perched = false, wantPerch = false, dancing = false;
  float roostT = -1, flitT = 0, flitDir = 0, flitUp = 0, perchT = 0, flyAlt = 0; bool hasHome = false, hasFlyAlt = false; vec3 home{0};
  float swimT = 0, swimDir = 0, swimY = 0, airT = 90, puffT = 0, playDeadT = 0, swimUp = 0; bool hasSwimDir = false, hasSwimY = false, puffed = false, inked = false, playDead = false;
  bool hasSting = false;
  // dismemberment
  std::set<std::string> lost;
  bool crawling = false; int limp = 0; bool noFloaty = false;
  struct Regrab { bool on = false; std::string id; u32 item = 0; float t = 0; } regrab;
  // pets and riding
  std::string owner, petName; bool tamed = false, saddled = false, stay = false;
  u32 petFoe = 0, riddenBy = 0, jockeyOf = 0, jockeyRider = 0;
  struct RideInput { float fwd = 0, strafe = 0; bool jump = false, sprint = false, descend = false; } rideIn;   // descend: sneak on a flying mount in the air
  // in a carriage's shafts (data "hitchTo", sim/carriage.cpp): the driver's say, set by the carriage each tick and good
  // until `until` (this creature's own age): fwd 1 on, below 0 backing, 0 stand; turn the way to turn
  struct HitchDrive { float fwd = 0, turn = 0, until = -1; bool sprint = false; } hitchIn;
  // bees
  bool hasHive = false, hasFlower = false, pollen = false; ivec3 hive{0}, flower{0}; int beeState = 0, visits = 0, wantVisits = -1; float beeSeekT = 0, workT = 0, beeWanderT = 0;   // 0 seek 1 work 2 home
  // path finding (mobai.cpp)
  float navT = 0, stuckT = 0; bool hasNavGoal = false; vec3 navGoal{0}; std::vector<ivec3> path; size_t pathI = 0; bool hasPath = false; vec2 navLast{0}; bool hasNavLast = false;
  // network replica target
  vec3 tpos{0}; float tyaw = 0; bool hasTarget = false;
  // sound3.js: footsteps and the night crowd's wandering calls (end of creature.cpp)
  float stepAcc = 0, ambT = -1;

  // ---- behaviour ----
  void tick(Level& lv, double dt) override;
  float hurt(Level& lv, float amount, const DamageSrc& src);   // damage actually dealt
  void die(Level& lv, const DamageSrc& src);
  void makeBaby();
  void grow(Level& lv);
  void setSize(int n);
  float weaponBonus() const;
  json save() const override;
  void load(const json& j) override;
  json snap() const;                    // compact state for guests (entities.js Mob.snap)
  void applySnap(const json& o);
  void glide(double dt) override;   // a network replica: glides to the snapshot, its legs walking as it goes

  // shared know-how (used across the brain files)
  void wander(float dt);
  Move wanderMove() const;
  vec2 light(Level& lv, float dy) const;   // sky, block 0..15
  Entity* ent(Level& lv, u32 id) const;
  std::optional<float> navDir(Level& lv, vec3 to, float dt);
  bool stepAhead(Level& lv) const;
  bool lineOfSight(Level& lv, Entity& p) const;
  struct Senses { bool near = false, sees = false, hunting = false; };
  Senses senses(Level& lv, Entity* p, float dist, float dyp, float dt, float range = 20);
  // stealth (sim/creature_monsters.cpp): has it caught on to `p`? A sneaking player out of its sight, or in the dark, beyond
  // four blocks goes unnoticed; one walking about is heard as before. unaware(): not after anyone, and not facing `p`
  bool notices(Level& lv, const Entity& p, float dist) const;
  bool unaware(const Entity& p) const;
  Move chase(Level& lv, Entity& p, float dist, float toPlayer, float dt, float k = 1);
  void voiceTick(Level& lv, float dt, float dist, float lo = 5, float span = 7);
  void meleeAt(Level& lv, Entity& p, float dist, float dyp);
  void tickMeleeBlow(Level& lv, float dt);   // the cut's clock: damage in hitFrom..hitTo so a raised guard can parry
  bool bite(Level& lv, Entity* target, float dmg);
  void provoke(Level& lv, Entity* who);
  float goToward(Level& lv, vec3 t, float dt);
  float fleeDir(Entity* from);
  int groundY(Level& lv) const;
  void say(Level& lv, const std::string& kind, float dy = -1);   // voice through LevelFx (kind say/hurt/death/angry...)

  // brains (one per original module)
  Move specialAI(Level& lv, Entity* p, float dist, float dyp, float toPlayer, float dt);
  Move archetypeAI(Level& lv, Entity* p, float dist, float dyp, float toPlayer, float dt);
  Move bossAI(Level& lv, Entity* p, float dist, float toPlayer, float dt);
  OptMove farmAI(Level& lv, Entity* p, float dist, float toPlayer, float dt);
  void farmTick(Level& lv, float dt);
  OptMove controlAI(Level& lv, float dt);
  OptMove fetchWeapon(Level& lv, float dt);
  Entity* aiTarget(Level& lv, Entity* p);
  void takeQuarrel(Creature& a);
  void tryDismember(Level& lv, const DamageSrc& src, float dealt);
  void dropWeapon(Level& lv, bool main);
  bool teleportNear(Level& lv, Entity& o);
  void breedWith(Level& lv, Creature& mate);
  Player* ownerPawn(Level& lv) const;
  bool isPetOf(const Entity* who) const;
  // the owner and its pet's particulars live in the members above; anything that wrote them into data (an old save, the
  // stable's book, a spell's summon, a mod) is taken in here and the data keys dropped, so there is one place to look
  void adoptDataOwner();
  float riderSeatY() const;   // where a rider sits, over its feet (blocks): "mount" seatY, else its model's seatY, else 0.7 of its height
  // the same on one of its two bodies (the import's, or its own in the low-poly look): riderSeatY takes the higher, and a
  // rider is drawn down onto the one it's drawn as (render/char_layer.cpp)
  float riderSeatYIn(bool ownBody) const;

private:
  void update(Level& lv, float dt);
  float hurtBase(Level& lv, float amount, const DamageSrc& src);
  OptMove brainHook(Level& lv, Entity* p, float dist, float dyp, float toPlayer, float dt);
  void idleHabits(Level& lv, float dt, float want);
  void ghostStep(Level& lv, float dt);
};

// ---- helpers shared by the creature files ----
float frand();                                                   // 0..1
#ifndef DQ_WRAP_ANGLE
#define DQ_WRAP_ANGLE
inline float wrapAngle(float a) { return std::fmod(std::fmod(a + PI * 3, TAU) + TAU, TAU) - PI; }
#endif
inline float heading(float fx, float fz, float tx, float tz) { return std::atan2(-(tx - fx), -(tz - fz)); }
float envDay(const Level& lv, int dim);                          // the original's env.day (0.2 night .. 1 noon)
int dimAt(const Entity& e);
bool isPawn(const Entity* e);                                    // a player that's in the game (not dead / spectating)
bool pawnSneaking(const Entity* e);
bool pawnCreative(const Entity* e);
Entity* nearestPawn(Level& lv, int realm, vec3 p, float maxD);
std::vector<Entity*> pawnsOf(Level& lv, int realm);
Entity* dropItem(Level& lv, int realm, const ItemStack& st, vec3 p, bool scatter, const vec3* vel = nullptr, float delay = 0);
Creature* spawnCreature(Level& lv, int realm, const std::string& type, vec3 p);
std::vector<std::string> creatureHomes(const std::string& type);   // where it's found (sim/creature_spawn.cpp), "" none known
Creature* mountJockey(Level& lv, Creature& spider);   // a skeleton put riding it (a spider jockey)
void mobBurst(Level& lv, vec3 p, const std::string& kind, int n, float spread = 0.6f);   // fx->particles
void flame(Level& lv, vec3 p);
void hearts(Level& lv, vec3 p, int n = 5);
void floatText(Level& lv, u32 playerId, vec3 p, const std::string& text, const std::string& color);
// sound3.js (end of creature.cpp): footsteps for everything with feet, and hostile ones calling as they
// wander. Called after each update with where it was and its soundT before.
void creatureSounds(Level& lv, Creature& m, vec3 from, float soundT0, float dt);
// The voice a creature speaks with (MOB_TYPES voice, else sound; voiceless ones borrow a fitting call).
const std::string& creatureVoice(const CreatureType& T);

// Using a creature (game/blocks2.js useOnAnimal + game/pets.js petUse): feeding, breeding, taming, milking,
// shearing, dyeing, saddling, riding, stay/follow. Returns true when something happened (the held stack is
// changed in place). Gameplay calls this from the player's "use" on an entity.
bool useOnCreature(Level& lv, Player& p, Creature& e, bool sneaking);
// swimming (sim/creature_beasts.cpp): the height it may keep here (under the surface, off the floor), a fresh place in open
// water to swim to, and the steering that keeps a water creature off the shore, at its depth and pitched the way it goes
float aquaticDepth(Level& lv, const Creature& m, float ty, float under);
bool aquaticWaypoint(Level& lv, Creature& m, bool deep);
void aquaticSteer(Level& lv, Creature& m, float& dir, float& ty, float& want, float dt, bool chasing, bool surfacing);
// Other areas' say in a creature's life (the villagers: their brain, who may hurt them, using them). All optional;
// a second user wraps the first (keep the old function and call it). Per-type hooks: CreatureHooks below.
struct CreatureGlobalHooks {
  std::function<OptMove(Level&, Creature&, Entity* p, float dist, float dt)> brain;   // a move = it replaces the AI
  std::function<bool(Level&, Creature&, float& amount, const DamageSrc&)> beforeHurt;  // false = no harm (amount may change)
  std::function<void(Level&, Creature&, float dealt, const DamageSrc&)> afterHurt;    // after a blow that did harm (dead or not)
  std::function<void(Level&, Creature&, const DamageSrc&)> died;                      // as it dies, before drops
  std::function<bool(Level&, Player&, Creature&, bool sneaking)> use;                // true = handled (checked first by useOnCreature)
  std::function<bool(Level&, int realm, const std::string& type, vec3 at)> naturalSpawn;  // false = the night spawner leaves it out
};
CreatureGlobalHooks& globalCreatureHooks();
// Riding: the client feeds the rider's input; sneak gets off. Returns the mount the player is on (or null).
Creature* rideControl(Level& lv, Player& p, float fwd, float strafe, bool jump, bool sprint, bool sneak);
void dismount(Level& lv, Creature& mount, Player& p);
// The owner's fights become the pets' fights (pets.js petsDefend): call when a player is hurt by / attacks e.
void petsDefend(Level& lv, Player& owner, Entity& foe);
// Stone mites from mined stone (monsters.js wakeMites; husbandry.js removed them: kept as a no-op hook)
void wakeMites(Level& lv, ivec3 at, int n, bool near);

// Habitat of a place (bestiary.js habitatAt): plains, forest, birch_forest, taiga, snowy_taiga, snowy_plains, snowy_peaks,
// mountains, savanna, desert, jungle, swamp, beach, snowy_beach, ocean. The terrain workstream can plug in the real
// biome (return "" to fall back to the built-in estimate from climate, ground and height).
using HabitatFn = std::function<std::string(World& w, int x, int z, BlockId ground)>;
void setHabitatProvider(HabitatFn f);
std::string habitatAt(World& w, int x, int z, BlockId ground);
void summonGolem(Level& lv, int realm, vec3 at, Entity* near);   // game.js summonGolem (boss arenas / commands)

// Per-type hooks other areas plug in (the End, dragons, the Deep Dark, the story: sim/endstory*). All optional.
//   brain       replaces the built-in AI while it returns a move (nullopt = the built-in chain runs: riding, pets, ...)
//   beforeHurt  may change the amount; false = the blow does nothing (Creature::hurt returns 0)
//   afterHurt   after the damage went in (dealt > 0 or not)
//   onUse       a player used something on it (before useOnCreature's own rules); true = handled
struct CreatureHooks {
  std::function<OptMove(Level&, Creature&, Entity* p, float dist, float dyp, float toPlayer, float dt)> brain;
  std::function<bool(Level&, Creature&, float& amount, const DamageSrc&)> beforeHurt;
  std::function<void(Level&, Creature&, float dealt, const DamageSrc&)> afterHurt;
  std::function<bool(Level&, Player&, Creature&, bool sneaking)> onUse;
};
void setCreatureHooks(const std::string& type, CreatureHooks h);
const CreatureHooks* creatureHooks(const std::string& type);   // nullptr = none

void registerSpawners();      // (see below)
void registerPocket();
void registerUsables();       // sim/usables.cpp: fireworks from the ground, the gust puff, the Ember Effigy        // sim/pocket.cpp: the Pocket Key takes you to your pocket dimension and back      // sim/spawners.cpp: monster cages in dungeons and fortresses
void registerCreatures();     // entity factories + the creature LevelSystem (called from initCore)

} // namespace dq
