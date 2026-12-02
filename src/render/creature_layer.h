// render/creature_layer.h — draws creatures (voxel bodies posed by sim/creature_rig), what they hold,
// blob shadows, the Cinder Golem's telegraph decals, projectiles (arrows, fireballs, spit, snowballs, hex
// flasks), severed parts, felled trees and the ambient wildlife (game/fauna.js: butterflies, fireflies,
// songbirds, fish — client only, never saved or sent).
// Registered by registerCreatureLayers(), called once from GameSession's constructor.
//
// Dev aid: DQ_ZOO=<page>|all|type,type:variant,... lines creatures up in front of the player on a grass
// floor (like the original's tools/probes/zoo08.js): calm (no AI), noon, spawning off. Pages hold 16 types.
#pragma once
#include "client/session.h"
#include "assets/voxel.h"
#include <functional>

namespace dq {

class Fauna;

class CreatureLayer : public RenderLayer {
public:
  CreatureLayer();
  ~CreatureLayer() override;
  const char* name() const override { return "creatures"; }
  int order() const override { return 10; }
  bool anyRealm() const override { return true; }   // (the creatures seen through a portal's window into another realm)
  void update(GameSession& s, double dt) override;
  void drawOpaque(GameSession& s, const FrameCtx& f) override;
  void drawTranslucent(GameSession& s, const FrameCtx& f) override;
  int drawn = 0;            // creatures drawn last frame (debug)
private:
  std::unique_ptr<Fauna> fauna;
  bool zooDone = false;
  void zoo(GameSession& s);
};

void registerCreatureLayers();   // idempotent
// a creature dressed in a player skin (its mobs.json "skin") drawn at pos facing yaw: the watcher wears his this way
// (assets/char_creator.cpp resolveCharacter: the player's own skin for him first, else the game's herobrine.png);
// jitter nudges the whole figure, headTurn turns the head alone (his glitching as the boundary thins)
class Creature;
void drawSkinFigure(const Creature& m, vec3 pos, float yaw, World& w, const FrameCtx& f, vec3 jitter = vec3(0), float headTurn = 0);
// the skin a creature's model makes for the shared body (its parts' own pictures laid out as a 64 x 64 skin); null: that
// model keeps its own rig (not a person-sized biped, or it has parts the body has no place for)
struct CharacterSpec; struct RigModel; struct SkinImage;
std::shared_ptr<const CharacterSpec> creatureBodySpec(const std::string& key);
// its two halves, without the game running (tools/test/lowpoly_test.cpp): can this rig wear the shared body, and the
// skin its parts' pictures make (creaturePartPics' pictures, RigModel::parts order)
bool creatureWearsSharedBody(const RigModel& M);
// a skeleton (our skeleton models and their looks: the biped of thin bones with a spine): it wears the shared body as
// bones (BodyShape::bones). Whether a rig is drawn on the shared body in a look (Settings::charLook: 0 voxel, 1 low-poly)
bool creatureWearsBones(const RigModel& M);
bool creatureOnSharedBody(const RigModel& M, int look);
// (over: an outer layer's pictures, the same way, laid into the skin's outer layer: a skeleton's rags)
void creatureSkinFromPics(const RigModel& M, const std::vector<std::array<std::vector<u32>, 6>>& pics, SkinImage& img, const std::vector<std::array<std::vector<u32>, 6>>* over = nullptr);
// the same body with the voxelRenderer already begun: base = its feet in render space (the bestiary's picture)
void drawSkinMobBody(const Creature& m, float yaw, const mat4& base, VoxelLight L, vec4 tint, float headTurn = 0);
// a creature that wears the shared body (in this look) drawn on its own rig's part frames (block units, as its rig poses
// them: a body gone limp, one lying where it fell): frame(i) the frame of rig part i, shown(i) whether that part is there.
// Its trappings come too; nothing glows. The voxelRenderer already begun. false: it doesn't wear the shared body.
bool drawSharedBodyOnRig(const std::string& modelKey, const RigModel& RM, const std::function<mat4(int)>& frame, const std::function<bool(int)>& shown, VoxelLight L, vec4 tint, const std::string* armour = nullptr);   // armour: what it wears, 0 helmet .. 3 boots
// is this creature drawn from a player skin (mobs.json "skin") rather than a voxel model
bool drawnFromSkin(const Creature& m);
// the voxel model key a creature is drawn with right now (a "#state" face, a climate's coat), and its wool's dye tint
const std::string& creatureDrawKey(const Creature& m);
vec4 creatureWoolTint(const Creature& m);

} // namespace dq
