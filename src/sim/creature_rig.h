// sim/creature_rig.h — creature rigs (render/rigs.js, rigdefs*.js data in data/models.json) and their
// animation: the per-kind walks (rigs.js RIG_ANIM, rigdefs2.js, aquatic.js), the extra poses (RIG_POST:
// sitting, ramming, rearing, slithering, the fuseling's jaw...), the life layer (rigs2.js: tail springs,
// ear twitches, turn lean, lying down, paddling, shaking dry, flinching, the death crumple) and anim.js's
// creature additions. Pure math on the creature's state — the server uses it for dismemberment
// (which part a blow hit), the client to draw the voxel parts.
#pragma once
#include "sim/creature.h"

namespace dq {

struct RigPart {
  std::string name, role, limb, only, notFlag;
  int parent = -1, side = 0, idx = 0;
  bool front = false, antler = false, wool = false, undercoat = false, glow = false, unlit = false, noCull = false, eyes = false, hasHand = false;
  float alpha = 1;
  vec3 pivot{0}, min{0}, max{0}, rest{0}, hand{0};
  json tex;                       // tile name, per-face object/array (models.js tilesOf)
  // a part cut from the model's own picture (uvTex), box-UV fashion: uv = [u, v, w, h, d] texels, mirror; or built
  // straight from a voxel list (vox = {"n": [nx, ny, nz], "c": [[x, y, z, w, h, d, 0xRRGGBB]...]}; an empty list: a pivot
  // only, nothing drawn); res: voxels per block (default 32) for big parts (the Wither Storm's)
  json uv, vox; bool uvMirror = false; float res = 0;
  std::string item;               // a real block or item drawn filling the part's box (the Storm's command block: render/creature_layer.cpp)
  std::string pal;                // a far world's creature (gen/far_life.h): the palette ramp its pictures are turned to ("" main, belly, accent, glow, keep)
  // old (pre-rig) models: animation flags
  float swing = 0, look = 0, hop = 0, flap = 0, reach = 0, slam = 0;
};
struct RigModel {
  std::string key, rig, post;
  float scale = 1, hipY = 0, rollY = 0, bodyDepth = 4, height = 16, bodyY = 0, bodyLen = 12, legH = 6, pitch0 = 0, seatY = 0;
  bool hasRollY = false, gallop = false, armsReach = false, heavy = false, flukes = false, hasNeck = false;
  bool zyx = false;   // "rotOrder": "zyx": turns applied z, then y, then x (imported keyframe models: tools/local/boss_import.py)
  bool own = false;   // the game's own model of a kind an imported body replaced (ownRigModel): posed with Creature::ownLife
  std::vector<RigPart> parts;     // parents before children
  // a variant's model (tools/port/mob_variants.py): with a resource pack it wears its base's pack skin (packBase), the
  // pack's own picture for it when there is one (packTex), else the base's tinted (packTint {hue, sat, val, colVal, mix})
  std::string packBase; std::vector<std::string> packTex; json packTint;
  // a model made from a body plan and parts (tools/port/planet_life.py's creature kit: the other worlds' life): the species
  // whose low-poly shaper it takes (its plan's base: a wolf's, a moth's), with its own pictures (never the base's skin)
  std::string lowPolyAs;
  // a far world's creature (gen/far_life.h): its pictures (its body's own) turned along the world's ramps: {main, belly,
  // accent, glow: four colours dark to light} (render/creature_models.cpp)
  json farPalette;
  std::string uvTex; int uvTexW = 64;   // the model's own picture under data/ (its parts' uv), and how wide its uv count
  std::unordered_map<std::string, int> index;
  int find(const std::string& n) const { auto it = index.find(n); return it == index.end() ? -1 : it->second; }
};
const RigModel* rigModel(const std::string& key);   // data/models.json (MODEL_DEFS); nullptr if unknown
// The game's own model of a kind whose body an import (data/local_models) replaced: what the low-poly look draws (the
// voxel look draws the import). nullptr: no import replaced it. The sim keeps to rigModel's: everyone agrees on it.
const RigModel* ownRigModel(const std::string& key);

// The creature's base transform (entities.js draws): baby/slime/fuse scaling, yaw, the death topple and
// the surface tilt of a climbing spider. `full` = with the drawing-only parts (squash, topple).
mat4 creatureBase(const Creature& m, bool full);
// Every part's matrix (model space, relative to the creature's feet) into m.mats; a lost part (and what
// hangs from it) gets a zero matrix (mats[i][3][3] == 0). Advances the life layer from m.age.
void rigPose(Creature& m, const RigModel& M, const mat4& base);
inline bool rigPartPosed(const Creature& m, int i) { return i >= 0 && i < (int)m.mats.size() && m.mats[i][3][3] != 0; }
// Is this part drawn right now? (antlers on stags, wool until shorn, `only`/`not` state flags)
bool rigPartShown(const Creature& m, const RigPart& p);
// Ray (world space) against the posed parts: index of the closest part hit, -1 for none.
// outT, when set, receives the world-space ray distance (the part matrix already holds the scale).
int rigHitPart(const Creature& m, const RigModel& M, vec3 o, vec3 d, float* outT = nullptr);
// A blade segment (world) against the posed parts: closest part it overlaps, -1 for none. r is half the blade's thickness.
int rigSegHitPart(const Creature& m, const RigModel& M, vec3 a, vec3 b, float r = 0.08f);
// The same against what any look shows: M's parts posed (into m.mats), and its own body's too when an import replaced
// it (ownRigModel), so a blow at what you see lands whichever look you play in. A hit on the own body counts as M's part
// nearest the hit. m.mats is left posed on M.
int rigHitPartAny(Creature& m, const RigModel& M, vec3 o, vec3 d, float* outT = nullptr);
// The top of a body's back (blocks above its feet, a grown one standing at rest): the highest middle of its body parts
// (body, torso, chest...). Kept per model. 0: none.
float rigBackTop(const std::string& type, const RigModel& M);
int rigSegHitPartAny(Creature& m, const RigModel& M, vec3 a, vec3 b, float r = 0.08f);
// Walk parents until a part carries a limb tag. -1 means the blow landed on the torso.
int rigLimbPart(const RigModel& M, int part);

// Rig kinds animated outside this file (dragons, end crystals: sim/dragons.cpp). The function fills part turns
// (radians x/y/z, added to each part's rest; `has` marks the ones it set) and the root lift / pitch / roll.
struct RigAnimOut { std::vector<vec3>& rot; std::vector<u8>& has; float& lift; float& pitch; float& roll; std::vector<vec3>* pos = nullptr; };   // pos: each part moved off its pivot (blocks)
using RigAnimFn = void (*)(Creature& m, const RigModel& M, RigAnimOut& out);
void registerRigAnim(const std::string& rig, RigAnimFn f);
// A pose laid over a rig's own walk (models.json "post": its name): called after the rig's animation and its usual posts,
// the same out-parameters (turns already set by the walk are there to add to). The fragment guardians' jaws, petals,
// plates and lures (sim/guardian_pose.cpp).
void registerRigPost(const std::string& post, RigAnimFn f);

} // namespace dq
