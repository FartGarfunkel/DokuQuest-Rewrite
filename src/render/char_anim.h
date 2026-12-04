// render/char_anim.h — how a player's body moves (port of render/skins.js avatarAnim, the player half of
// game/anim.js and the matrices of avatarDraws / gear3d.js gearDraws): walk, run, sneak, swim (the crawl and
// treading water), crawl, ledge grab, swings, bow draw, eating, sit, sleep, falling and landing, flying, the
// hurt tilt; the body turns into the way you go while the head looks where you aim.
#pragma once
#include "assets/char_model.h"

namespace dq {

// skins.js avatarDraws' pose (+ anim.js's additions)
struct CharPose {
  u8 atkMove = 0; float atkT = 0;   // an attack move in progress (sim/attack_moves.h): drawn from its fitted keys (render/attack_poses.cpp)
  float yaw = 0, headPitch = 0, walk = 0, walkAmt = 0, swing = 0, time = 0, vy = 0, land = 0, landAmt = 1, bow = 0, eat = 0;   // landAmt: how hard (0.3 a hop .. 1.6 a long drop)
  float swimPh = 0, swimMv = 0, swimPitch = 0, climb = 0, deathT = 0, lean = 0, castWind = 0;
  float spellR = 0, spellL = 0, thrustR = 0, thrustL = 0;   // a spell held up before them in that hand after a cast (render/spell_hands.h), the cast's thrust
  bool crawl = false; float crawlPh = 0, crawlMv = 0;   // on your belly in a low gap: a commando crawl (charRig crawlLimbs), not the swim
  bool sneak = false, sit = false, sleep = false, swim = false, hang = false, air = false, sprint = false;
  bool bowArm = false;   // a bow carried in the right hand: that arm hangs at the side, still (no gestures turn the bow over)
  bool scope = false;    // a spyglass up to the eye: the arm raised, the elbow out, the glass level before the eye
  u8 mtool = 0;          // a multitool in the right hand (sim/multitool.h): 1 held ready before them, 2 at work (raised along the look)
  bool gun = false;      // a gun in the right hand (a tool of type "gun": sim/guns.cpp): aimed as the multitool is
  // the look's own pitch, eased (headPitch is the head's share of it): an aimed arm (a multitool, a gun, a crossbow, a bow)
  // follows the whole of it. Below -5: not given (the bodies that only have a head's look): the head's is used
  float aimPitch = -9.f;
  float reachOut = 0;    // 0..1: both arms held out before them (the undead hunting: render/creature_layer.cpp)
  bool gui = false;      // in a menu (render/activity_layer.cpp): both forearms up before them, the right hand tapping at a floating screen
  bool doze = false;     // idle a long while: dozing on their feet, the head dropped, breathing slow
  bool held = false, off = false, carry = false, paddle = false, fp = false, fpLeftArm = false;
  bool lanternR = false, lanternL = false;   // that hand carries a lantern: the arm stays forward and the cage hangs
  // anim.js: the body turned its own way, leans
  bool hasBodyYaw = false; float bodyYaw = 0, headTurn = 0, legTurn = 0, accLean = 0, turnLean = 0;
  bool fly = false; float flySpeed = 0, flyVy = 0;
  bool turned = false;      // set by charRig when the body yaw is used
  // capes.js
  float capeA = 0.1f, capeSway = 0;
  bool still = false;       // the rest pose (the skin editor's model)
  // movement.js: shimmying along a ledge, hand over hand; on a ladder or vines (climbing up or down)
  float shimPh = 0, shimMv = 0;
  bool ladder = false; float ladderPh = 0, ladderMv = 0;
  // maps.js: a paper map held up in front of the chest (both hands, or one)
  bool mapMain = false, mapOff = false;
  // game/villagers.js: the villagers' moves on the shared body (waving, talking, arms folded, reading, the head turning)
  float headYaw = 0, wave = 0, hoe = 0; bool talk = false, fold = false, read = false;
  // a villager at their trade's work (render/villager_layer.cpp from the sim's "wk"): which (CharWork) and how long since
  // the last stroke landed (0..1 over its follow-through; 1 between strokes, the hammer held up ready)
  u8 work = 0; float workU = 1;
  // working a station in first person (render/cinematic_hands.cpp): the body's own arms reach for these (render space,
  // the same space as charRig's base), bent at the elbows, instead of the hand view's arm
  bool reach = false; vec3 reachR{0}, reachL{0};
  vec3 reachPoleR{1, -1, 0.3f};   // (where the right elbow goes: out and down; tucked in under the hand at a screen in first person)
  // game/elytra.js: gliding on elytra (arms swept back, legs together; the wings open by wingOpen 0..1)
  bool glide = false; float wingOpen = 0;
  // lifelike idles (render/char_anim.cpp): how long it has stood idle (varied idles: looking round, a stretch, a
  // scratch of the head, a look at its hands, a tap of the foot), who it is (picks its idles), and the ground under each
  // foot relative to where it stands (blocks, + higher): the feet plant on steps and slabs, the hips drop, a knee bends
  float idleT = 0; u32 seed = 0; float footL = 0, footR = 0;
  // render/char_poses.cpp: drinking rather than eating (a
  // bottle tipped up, the head back), seconds since a hit (the flinch; 0: none), the jump's lead leg, walking backwards
  bool drink = false, airLeft = false, backward = false; float hurt = 0;
  // poses ready for the shield, crossbow, trident and spear (0..1 how far in): a shield raised across the body in the
  // off hand, a crossbow being wound / levelled to shoot, a trident drawn back over the shoulder, a spear couched for a charge
  float block = 0, xbowCharge = 0, throwCharge = 0, spearCharge = 0; bool xbowAim = false;
  bool atkOff = false;      // the attack move is the off hand's: drawn mirrored (render/attack_poses.cpp)
  bool blockMain = false;   // the shield in the main hand: the right arm raises it (block above is how far up)
  bool twoHand = false;     // a greatsword or a spear: both hands on it, and the guard is the weapon's
  bool greatsword = false;  // the two-hand blade stands from the grip in front, not along the forearm over the shoulder
  bool dual = false;        // a weapon in each hand: on guard they cross in front
  bool bladeGuard = false;  // blocking with a weapon, no shield up
  i8 shieldArm = 0;         // a shield strapped on a forearm (1: the left, -1: the right): carried with the forearm level
  // a dodge roll (sim/combat_rpg.h): 0..1 through it (0: none), tucked and over once about the middle; backwards when it
  // goes away from where they face (a step back), else forwards with the body turned the way it goes
  float roll = 0; bool rollBack = false;
  bool armed = false;
  bool pick = false;        // mining with a pick: the forearm pumps, the shoulder stays quiet
  u8 dig = 0;               // 1 clicking a block, 2 setting one down: that pump, and a place is the lighter one
  i8 hurtLeg = 0;           // 1 the right leg, -1 the left: that leg drags
  i8 hurtArm = 0;           // 1 the right arm, -1 the left: it stays short and does not swing the cut
  float runAmt = -1, sneakAmt = -1;   // eased amounts (-1: from sprint / sneak as they are)
  vec2 hurtDir{0, 1};             // the blow came from: x their right, y their front
  u8 swingKind = 0;               // 0 the classic swing; 1-3 a weapon combo's cuts; 4 an overhand throw (right arm); 5 the left (render/char_anim.cpp)
  float guardHit = 0;       // a blow taken on the shield: 1 when it lands, down to 0 (render/char_poses.cpp knocks the guard back)
  bool sitGround = false;
  float bed = -1, bedRecline = 0;   // getting into bed (render/char_layer.cpp bedFrame: 0 beside it .. 1 lying in it; -1 no), how far laid back   // sat on the ground (by a campfire: ui/cinematic_work.cpp), knees up, the seat down on it
};

// part angles (x, y, z; applied as rotY, rotX, rotZ) and the lift of the whole body (blocks)
enum CharWork : u8 { CW_NONE = 0, CW_HAMMER, CW_DIP, CW_BREW, CW_GRIND, CW_CHOP, CW_KNEAD, CW_CUT, CW_WEAVE, CW_TEND, CW_FIT, CW_SORT, CW_CRAFT, CW_HOE, CW_FEED, CW_CHISEL };
CharWork charWorkOf(const std::string& doing);
struct CharAngles { vec3 body{0}, head{0}, armR{0}, foreR{0}, armL{0}, foreL{0}, legR{0}, shinR{0}, legL{0}, shinL{0}; float lift = 0;
                    vec2 toolR{0}, toolL{0};   // toolR/L: the grip's turn at the fist (x, z), the held thing turned in the hand
                    u8 lanternShow = 0; };     // 1 the right arm, 2 the left: that arm is in the lantern carry
// an attack move's pose over the stance (render/attack_poses.cpp): the move's keys at its time, blended in from the stance
// and back out to it
void attackPose(CharAngles& A, const CharPose& pose);
// standing, walking and running from the locomotion loops (render/loco_poses.cpp): the base the other poses go over
void locoPose(CharAngles& A, const CharPose& pose);
// how much of an attack move shows now (0..1: in over its blend, out after its recovery)
float attackWeight(const CharPose& pose);
// tuning aid: DQ_DEV_ATK="move,t" draws your own player held in that attack move at that time (screenshots of a cut)
bool devAttackPose(u8& move, float& t);
// the held thing's frame from the forearm's, turned by the grip (the fist at 0,-6,-1 of the forearm)
mat4 gripTurn(const mat4& fore, vec2 turn);
// a lantern, a soul lantern, or a firefly lantern carried in the hand
bool isCarriedLantern(const std::string& id);
// the cage hung from the fist: the bail's top at the hand, upright, swaying a little
mat4 lanternHang(const mat4& fore, float time, const mat4& model);
// while running, a few degrees that open that forearm outward, so a blade along it passes the head.
// The item stays in the fist. Still, walking, a swing and a block are 0.
// Positive opens the right forearm (a right-handed turn about the forearm's +Z).
float runForeTwist(const CharPose& pose, bool left);
CharAngles charAnimate(const CharPose& pose);
// the look's pitch an aimed arm follows (CharPose::aimPitch, else the head's look)
inline float poseAim(const CharPose& p) { return p.aimPitch > -5.f ? p.aimPitch : p.headPitch; }
// a multitool or a gun held up aimed in the right hand (charRig: the arm out along the aim, the fist before the eye)
bool aimHeld(const CharPose& p);
// the newer poses on top of charAnimate's (render/char_poses.cpp; charAnimate calls it last)
void charMorePoses(CharAngles& A, const CharPose& pose);
// a bow in the hand (render/char_layer.cpp, render/villager_layer.cpp): its size (item units to blocks) and where the
// fist's middle is down the forearm (model px from the elbow)
constexpr float BOW_SCALE = 0.85f, BOW_FIST = 6.3f;

// every part's matrix for one frame: part space (model pixels about the part's pivot) -> render space.
// draw a skin part with part[i] * scale[i] * mesh.local().
struct CharRig {
  mat4 part[CP_COUNT];
  mat4 scale[CP_COUNT];
  mat4 body;                               // the body (scaled), for things hung on it (packs, capes, carried items)
  mat4 bodyRaw;                            // unscaled
  std::map<std::string, mat4> gear;        // gear3d parts (head neck body skirtF skirtB armR ... cape capeLo tail)
  bool fpTorso = false;
  vec2 toolR{0}, toolL{0};                 // the grips' turns (CharAngles), for heldInHand
};
// base: render space at the entity's feet (translation only; block units). Stature and the body shape apply here.
void charRig(const CharModel& m, CharPose pose, const mat4& base, CharRig& out, bool cloak, bool underPack);

#ifndef DQ_WRAP_ANGLE
#define DQ_WRAP_ANGLE
inline float wrapAngle(float a) { return std::fmod(std::fmod(a + PI * 3, TAU) + TAU, TAU) - PI; }
#endif

} // namespace dq
