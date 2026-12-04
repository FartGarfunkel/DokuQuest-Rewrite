// render/creature_layer.cpp — drawing creatures and their things (see creature_layer.h).
// Ports the drawing half of game/entities.js (Mob.draws / drawRig: tints, wool colours, the death topple,
// held items; Projectile.glow; FallingTree.draws; telegraphDecal), game/dismember.js Gib.draws and
// game/blocks2.js Arrow.draws.
#include "sim/land_physics.h"
#include "render/creature_layer.h"
#include "render/pack_geom.h"
#include "sim/hallow.h"
#include "render/creature_draw.h"
#include "render/creature_models.h"
#include "render/ragdoll_layer.h"
#include "render/char_anim.h"
#include "render/char_layer.h"
#include "sim/attack_moves.h"
#include "assets/char_model.h"
#include "assets/char_lowpoly.h"
#include "assets/voxel_paint.h"
#include "assets/skin.h"
#include "assets/char_creator.h"
#include "assets/item_models.h"
#include "assets/tileset.h"
#include "assets/pack_fs.h"
#include "client/app.h"
#include "render/tile_box.h"
#include "render/mesher.h"
#include "world/shapes.h"
#include "sim/creature_rig.h"
#include "core/registry.h"
#include <cstdlib>

namespace dq {

// the model to draw: a "#state" variant while the creature shows another face (a ghast opening its mouth to fire)
static const CreatureModelGL* modelFor(const Creature& m) {
  if (m.type == "ghast") { auto it = m.data.find("chargeT"); if (it != m.data.end() && it->is_number() && it->get<float>() > 0) if (auto* v = creatureModel(m.modelKey() + "#shooting")) return v; }
  if (m.type == "bee" && (m.angryT > 0 || m.pollen)) {   // angry (red eyes), and/or with pollen on its legs
    const std::string k = m.modelKey() + (m.angryT > 0 && m.pollen ? "#angry_nectar" : m.angryT > 0 ? "#angry" : "#nectar");
    if (auto* v = creatureModel(k)) return v;
  }
  // a pig, cow or chicken of a cold or warm land: the pack's own picture of that one (sim/creature.cpp spawnCreature)
  if (auto it = m.data.find("climate"); it != m.data.end() && it->is_string() && *it != "temperate" && (m.type == "pig" || m.type == "cow" || m.type == "chicken"))
    if (auto* v = creatureModel(m.modelKey() + "#" + it->get<std::string>())) return v;
  return creatureModel(m.modelKey());
}


static constexpr float RPX = 1.f / 16;

// a mount's gear (sim/mount_gear.h) as boxes of a picture, 32 voxels to the block, kept per picture and size
struct GearBox { VoxelMeshGL gl; vec3 n{1}; mat4 lp{1}; bool lowPoly = false; };
static const GearBox& gearBox(const std::string& tile, vec3 size) {
  static auto& cache = *new std::unordered_map<std::string, std::unique_ptr<GearBox>>();   // (never freed: GL is gone by exit)
  const ivec3 n = glm::max(ivec3(glm::round(size * 32.f)), ivec3(1));
  const bool lowPoly = charLook() == 1;   // (the low-poly look: a bevelled box, assets/creature_lowpoly.h buildLowPolyBox)
  const std::string key = tile + "|" + std::to_string(n.x) + "," + std::to_string(n.y) + "," + std::to_string(n.z) + (lowPoly ? "|lp" : "");
  auto& slot = cache[key];
  if (!slot) {
    slot = std::make_unique<GearBox>(); slot->n = vec3(n); slot->lowPoly = lowPoly;
    VoxelMeshData md;
    if (lowPoly) lowPolyGearBox(tile, vec3(n) / 32.f, md, slot->lp);
    else { VoxelGrid g; buildTileBox(g, n, tile); buildVoxelMesh(g, md); }
    slot->gl.upload(md);
  }
  return *slot;
}
// the box lo..hi (part space, blocks) of a rig part's frame, from that picture
static void drawGearBox(CreatureDraw& D, const mat4& partM, vec3 lo, vec3 hi, const std::string& tile, VoxelLight L, vec4 tint) {
  const vec3 size = glm::max(hi - lo, vec3(0.01f));
  const GearBox& B = gearBox(tile, size);
  if (!B.gl.ready()) return;
  if (B.lowPoly) { D.draw(B.gl, partM * glm::translate(mat4(1), (lo + hi) * 0.5f) * glm::scale(mat4(1), size * 32.f / B.n) * B.lp, L, tint); return; }
  D.draw(B.gl, partM * glm::scale(glm::translate(mat4(1), lo), size / B.n), L, tint);
}

// ------------------------------------------------------------------ the shader
CreatureDraw& creatureDraw() { static CreatureDraw* d = new CreatureDraw(); return *d; }   // kept past exit (no GL calls after the context is gone)
bool CreatureDraw::begin(const FrameCtx& f) {
  if (!sh && !tried) { tried = true; sh = std::make_unique<Shader>(); if (!sh->load("creature.glsl", "creature.glsl")) { DQ_ERR("creature.glsl failed to compile"); sh.reset(); } }
  if (!sh || !sh->ok()) return false;
  if (ownFor != shaderPack()) {   // (a pack's creature.glsl without the low-poly planes: those parts drawn with ours)
    ownFor = shaderPack(); own.reset();
    if (shaderPackLacks("creature.glsl", "vFlat")) { own = std::make_unique<Shader>(); if (!own->load("builtin:creature.glsl", "builtin:creature.glsl")) own.reset(); }
  }
  for (Shader* s : {own.get(), sh.get()}) {
    if (!s) continue;
    s->use();
    f.apply(*s);
    s->set("uViewProj", f.cam.viewProj);
    s->set("uCamFrac", vec3(f.cam.pos - f.cam.origin));
    s->set("uNeutral", 0.f);
    s->set("uGlint", vec2(0));
    s->set("uSkin", 15);   // a low-poly part's picture (assets/voxel.cpp VOXEL_SKIN_UNIT)
  }
  cur = sh.get();
  return true;
}
void CreatureDraw::draw(const VoxelMeshGL& m, const mat4& model, VoxelLight light, vec4 tint, float alpha) {
  if (!sh || !m.ready()) return;
  Shader* sh = m.flat && own ? own.get() : this->sh.get();   // (planes under a pack that doesn't know them: ours)
  if (sh != cur) { sh->use(); cur = sh; }
  sh->set("uModel", model);
  sh->set("uLight", vec2(light.sky, light.block));
  sh->set("uTint", tint);
  sh->set("uAlpha", alpha);
  bool mirrored = glm::determinant(mat3(model)) < 0;
  const GLuint skin = m.tex ? m.tex->gl : 0;   // (a low-poly creature's part: assets/creature_lowpoly.h)
  if (skin) { glActiveTexture(GL_TEXTURE0 + 15); glBindTexture(GL_TEXTURE_2D, skin); glActiveTexture(GL_TEXTURE0); }
  if (mirrored) glFrontFace(GL_CW);
  m.mesh->draw();
  if (mirrored) glFrontFace(GL_CCW);
  // Translucent decals (blob shadows, telegraphs) did not write a depth the pack can match.
  if (alpha >= 0.99f && m.mesh) packVoxelNote(m.mesh.get(), model, light.sky, light.block, tint, skin);
}
void CreatureDraw::end() { glBindVertexArray(0); }
// (on Smooth land: the open cell over it, sim/land_physics.h). A point inside a solid block, or one keeping the light out
// (a creature set down against a post, a wall, a beam or a trough, its middle in it) has no light of its own: the
// brightest open cell round it lights it, sky and block each. (It had been drawn solid black: the owner's pigs set down
// by a fence or under a roof. In a dark cave the cells round it are as dark: still dark)
VoxelLight lightAt(const World& w, vec3 p) {
  if (p.y >= WORLD_H - 1) return {1.f, 0.f};   // (over the world's column, high over a round planet: the open sun)
  const ivec3 c = lightCellOf(w, p);
  const Registry& R = reg();
  const u8 l0 = w.getLight(c.x, c.y, c.z);
  if (!R.tOpaque[w.getBlock(c.x, c.y, c.z)] && l0 != 0) return {(l0 >> 4) / 15.f, (l0 & 15) / 15.f};
  // (no light there at all: a solid block, or one that keeps the light out without looking solid, a trough, a hopper)
  int sky = l0 >> 4, blk = l0 & 15;
  static const int N[7][3] = {{0, 1, 0}, {1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}, {0, -1, 0}, {0, 2, 0}};
  for (auto& n : N) {
    const int x = c.x + n[0], y = c.y + n[1], z = c.z + n[2];
    if (R.tOpaque[w.getBlock(x, y, z)]) continue;
    const u8 l = w.getLight(x, y, z); sky = std::max(sky, l >> 4); blk = std::max(blk, l & 15);
  }
  return {sky / 15.f, blk / 15.f};
}

// ------------------------------------------------------------------ small meshes (shadow disc, square, glowing balls)
struct SmallMeshes {
  VoxelMeshGL disc, square, fireball, spit, snow;
  bool built = false;
  void build() {
    if (built) return;
    built = true;
    VoxelMeshData md;
    VoxelGrid d(ivec3(16, 1, 16)), s(ivec3(16, 1, 16));
    for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) {
      float dx = x - 7.5f, dz = z - 7.5f;
      if (dx * dx + dz * dz <= 64) d.set(x, 0, z, voxRGBA(0, 0, 0));
      s.set(x, 0, z, voxRGBA(255, 255, 255));
    }
    buildVoxelMesh(d, md); disc.upload(md);
    md = {}; buildVoxelMesh(s, md); square.upload(md);
    auto ball = [&](VoxelMeshGL& out, int n, const char* tile, bool glow) {
      VoxelGrid g; buildTileBox(g, ivec3(n), tile, glow);
      float r = n * 0.5f;
      for (int z = 0; z < n; z++) for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { vec3 q = vec3(x, y, z) + 0.5f - r; if (glm::dot(q, q) > r * r) g.set(x, y, z, 0); }
      VoxelMeshData m2; buildVoxelMesh(g, m2); out.upload(m2);
    };
    ball(fireball, 8, "fireball", true); ball(spit, 4, "white", false); ball(snow, 6, "snow", false);
  }
};
static SmallMeshes& small() { static SmallMeshes* m = new SmallMeshes(); m->build(); return *m; }

// ------------------------------------------------------------------ helpers
static vec4 dyeTint(const std::string& c) {
  static const std::unordered_map<std::string, u32> C = {{"white", 0xe9ecec}, {"orange", 0xf07613}, {"magenta", 0xbd44b3}, {"light_blue", 0x3aafd9}, {"yellow", 0xf8c627}, {"lime", 0x70b919},
    {"pink", 0xed8dac}, {"gray", 0x3e4447}, {"light_gray", 0x8e8e86}, {"cyan", 0x158991}, {"purple", 0x792aac}, {"blue", 0x35399d}, {"brown", 0x724728}, {"green", 0x546d1b}, {"red", 0xa12722}, {"black", 0x141519}};
  auto it = C.find(c);
  u32 h = it == C.end() ? 0xffffff : it->second;
  return vec4(((h >> 16) & 255) / 255.f, ((h >> 8) & 255) / 255.f, (h & 255) / 255.f, 0.62f);
}
const std::string& creatureDrawKey(const Creature& m) {
  static std::string k;
  const CreatureModelGL* M = modelFor(m);
  k = m.modelKey();
  if (!M || M == creatureModel(k)) return k;
  std::vector<std::string> alt = {"#shooting", "#angry_nectar", "#angry", "#nectar"};
  if (auto it = m.data.find("climate"); it != m.data.end() && it->is_string()) alt.push_back("#" + it->get<std::string>());
  for (auto& a : alt) if (creatureModel(k + a) == M) { k += a; break; }
  return k;
}
vec4 creatureWoolTint(const Creature& m) { return m.T->woolly && !m.color.empty() && m.color != "white" ? dyeTint(m.color) : vec4(0); }
static mat4 heldMatrix(float tilt, float s, vec2 grip, bool upright) {
  vec3 X, Y;
  if (upright) { X = vec3(0, 0, -s); Y = vec3(0, s * std::cos(tilt), -s * std::sin(tilt)); }
  else {
    vec3 F(0, std::sin(tilt), -std::cos(tilt)), Bn(0, -std::cos(tilt), -std::sin(tilt));
    float r2 = std::sqrt(0.5f); X = (F - Bn) * r2 * s; Y = (F + Bn) * r2 * s;
  }
  vec3 Z(s, 0, 0), t = -(grip.x * X + grip.y * Y);
  return mat4(vec4(X, 0), vec4(Y, 0), vec4(Z, 0), vec4(t, 1));
}
// a bow carried by its grip at the side, as archers walk with one: level, its limbs fore and aft, held as it's shot with
// the arm lowered: its belly (the stave's curve, the sprite's upper left) down and the string on top, the fist round the
// middle of the stave.
// (The player's matrix, turned half round about the upright: in a creature's arm frame that one held it string out, the
// fletcher's and the skeletons' bows backwards.)
static mat4 bowHeldMatrix(float s, vec2 grip) {
  const float r2 = std::sqrt(0.5f);
  const vec3 X(0, r2 * s, r2 * s), Y(0, -r2 * s, r2 * s), Z(s, 0, 0), t = -(grip.x * X + grip.y * Y);
  return mat4(vec4(X, 0), vec4(Y, 0), vec4(Z, 0), vec4(t, 1));
}
static bool isBowKey(const std::string& id) { return id == "bow" || id.rfind("bow_pulling", 0) == 0 || id.rfind("bow_pq", 0) == 0; }
// the bow drawn, the arm out at the target: upright across the arm (the chord along the arm's z, which the raised arm
// points up), its belly out along the arm toward the target and the string back toward the archer, the fist round the
// middle of the stave however far it's bent (it lay flat along the arm)
static mat4 bowDrawnMatrix(const std::string& id) {
  const float s = 0.8f, r2 = std::sqrt(0.5f);
  const float pull = id == "bow_pulling_0" ? 0.35f : id == "bow_pulling_1" ? 0.65f : id == "bow_pulling_2" ? 1.f : 0.f;
  const vec3 X(0, r2 * s, r2 * s), Y(0, -r2 * s, r2 * s), Z(s, 0, 0);
  const vec2 g = vec2(-0.235f, 0.235f) * (1 + 0.3f * pull);
  return mat4(vec4(X, 0), vec4(Y, 0), vec4(Z, 0), vec4(-(g.x * X + g.y * Y), 1));
}
static const mat4& heldMat(const std::string& id) {
  static const mat4 BOW = bowHeldMatrix(0.8f, {-0.235f, 0.235f});   // (the fist round the middle of the stave: it was 1.5 px off it)
  if (isBowKey(id)) return BOW;
  static const mat4 TOOL = heldMatrix(0.25f, 0.85f, vec2(-0.34f, -0.24f), false), ITEM = heldMatrix(0.2f, 0.55f, vec2(0, -0.25f), true), ROD = heldMatrix(0.75f, 0.85f, vec2(-0.34f, -0.24f), false);
  if (id == "fishing_rod" || id == "fishing_rod_cast") return ROD;
  return isHandheld(id) ? TOOL : ITEM;
}
static float groundBelow(const World& w, vec3 p, float maxDrop) {
  int x = ifloor(p.x), z = ifloor(p.z);
  for (int y = ifloor(p.y + 0.2f); y > p.y - maxDrop; y--) if (reg().tSolid[w.getBlock(x, y - 1, z)]) return (float)y;
  return -1e9f;
}

// ------------------------------------------------------------------ the layer
CreatureLayer::CreatureLayer() : fauna(std::make_unique<Fauna>()) {}
CreatureLayer::~CreatureLayer() = default;

void registerCreatureLayers() {
  static bool done = false;
  if (done) return;
  done = true;
  registerRenderLayer([](GameSession&) { return std::make_shared<CreatureLayer>(); });
  registerRagdollLayer();   // render/ragdoll_layer.cpp: limp bodies (creatures that died, players' bodies)
}

void CreatureLayer::update(GameSession& s, double dt) {
  if (!zooDone) { zooDone = true; if (std::getenv("DQ_ZOO")) zoo(s); }
  if (!s.paused()) fauna->update(s, (float)dt);
}

struct Interp { vec3 pos; float yaw, age; };

// a blow's stagger (sim/combat.cpp sets data["hitStun"], the AI holds still for it): the whole body snaps back about its
// feet as the blow lands, holds, and comes back over the stun's last 0.15 s; a heavier blow (a longer stun) leans further
static mat4 staggerOf(const Creature& m, float yaw) {
  const float stun = m.data.is_object() ? m.data.value("hitStun", 0.f) : 0.f;
  if (stun <= 0 || m.deathTime > 0) return mat4(1);
  const float u = std::clamp(stun / 0.15f, 0.f, 1.f), k = u * u * (3 - 2 * u);
  const float lean = (0.16f + std::min(stun, 0.35f) * 0.6f) * k;   // radians
  const vec3 right(std::cos(yaw), 0, -std::sin(yaw)), back(std::sin(yaw), 0, std::cos(yaw));
  return glm::rotate(glm::translate(mat4(1), back * (0.08f * k)), lean, right);   // (about right: + tips the top back)
}
static Interp interp(const Entity& e, float a) {
  return {glm::mix(e.prevPos, e.pos, a), e.prevYaw + wrapAngle(e.yaw - e.prevYaw) * a, e.age + a * (float)TICK_DT};
}

// The low-poly look (assets/char_lowpoly.h): the undead that are a plain person in shape (the ghoul and its like: a biped
// of the ten standard boxes whose arms reach for you) are drawn on the shared body, in a skin painted from their model's
// own tiles: each box's tile laid over that part of the 64x64 layout, the lower boxes over the limbs' lower halves.
// Null: not such a model (its own rig draws it).
// the ten parts of a two-legged creature that the shared body stands in for, and the body's part each one is
static const std::pair<const char*, int> BODY_PARTS[10] = {{"head", CP_HEAD}, {"body", CP_BODY}, {"armR", CP_ARMR_U}, {"foreR", CP_ARMR_D}, {"armL", CP_ARML_U}, {"foreL", CP_ARML_D},
                                                           {"legR", CP_LEGR_U}, {"shinR", CP_LEGR_D}, {"legL", CP_LEGL_U}, {"shinL", CP_LEGL_D}};
// Can this model wear the shared body? A person-sized biped whose arms reach, with the ten parts in the player's sizes;
// anything more it has must be a look's own trappings ("v_": a hat, a pack, growths) or its glowing eyes, which are
// drawn on the body as they are (a snout, a tail, a cloak: no, that creature keeps its own rig)
bool creatureWearsSharedBody(const RigModel& M) {
  if (creatureWearsBones(M)) return true;
  if (M.rig != "biped" || !M.armsReach || M.scale != 1.f) return false;
  for (auto& bp : BODY_PARTS) if (M.find(bp.first) < 0) return false;
  for (const RigPart& p : M.parts) {
    bool core = false; for (auto& bp : BODY_PARTS) core = core || p.name == bp.first;
    if (!core && p.name.rfind("v_", 0) != 0 && p.name != "eyes") return false;
  }
  const RigPart& b = M.parts[M.find("body")]; const RigPart& a = M.parts[M.find("armR")];
  return std::fabs((b.max.x - b.min.x) * 16 - 8) < 0.01f && std::fabs((a.max.x - a.min.x) * 16 - 4) < 0.01f;
}
// A skeleton: the biped of our skeleton models (and every look of theirs), the ten parts with a person's head and ribs
// (8 px) on limbs that are bare bones (2 px), and a spine. It wears the body as bones (BodyShape::bones); the spine is the
// body's own, a stray's cloak and a look's trappings are drawn over it. Any size (the wither skeleton stands taller).
bool creatureWearsBones(const RigModel& M) {
  if (M.rig != "biped" || M.armsReach || M.find("spine") < 0) return false;
  for (auto& bp : BODY_PARTS) if (M.find(bp.first) < 0) return false;
  for (const RigPart& p : M.parts) {
    bool core = false; for (auto& bp : BODY_PARTS) core = core || p.name == bp.first;
    if (!core && p.name.rfind("v_", 0) != 0 && p.name != "eyes" && p.name != "spine" && p.name != "cloak") return false;
  }
  auto px = [&](const char* n) { const RigPart& p = M.parts[M.find(n)]; return (p.max.x - p.min.x) * 16; };
  return std::fabs(px("body") - 8) < 0.01f && std::fabs(px("head") - 8) < 0.01f && std::fabs(px("armR") - 2) < 0.01f && std::fabs(px("legR") - 2) < 0.01f;
}
bool creatureOnSharedBody(const RigModel& M, int look) { return look == 1 && creatureWearsSharedBody(M); }
// The skin a creature's model makes: its parts' own pictures (render/creature_models creaturePartPics: the resource
// pack's skin of that look when it has one, else the look's own tiles) laid out as a 64 x 64 skin, so every ghoul,
// husk and drowned, whatever its look, is the shared body in its own colours. Null: that model keeps its own rig.
std::shared_ptr<const CharacterSpec> creatureBodySpec(const std::string& key) {
  static std::unordered_map<std::string, std::shared_ptr<const CharacterSpec>> cache;
  static std::string cacheFor;
  const TileSet& ts = app().tiles;
  PackFS* pk = activePack();
  const std::string stamp = ts.packName + "#" + std::to_string(ts.count) + "#" + (pk ? pk->name() : "");
  if (stamp != cacheFor) { cache.clear(); cacheFor = stamp; }
  if (auto it = cache.find(key); it != cache.end()) return it->second;
  auto& slot = cache[key];
  const RigModel* RM = rigModel(key);
  if (!RM || !creatureWearsSharedBody(*RM)) return slot;
  const bool bones = creatureWearsBones(*RM);   // a skeleton: the body in bone, painted from its own pictures
  std::vector<std::array<std::vector<u32>, 6>> pics, over; std::vector<u8> hidden;
  // (a skeleton's pack skin's outer layer, a stray's rags, is its skin's outer layer: hung round the bones, not painted on them)
  if (!creaturePartPics(key, pics, hidden, bones ? &over : nullptr)) return slot;
  auto sp = std::make_shared<CharacterSpec>();
  creatureSkinFromPics(*RM, pics, sp->skin, bones ? &over : nullptr);
  sp->body.bones = bones;
  sp->ref = "mob:" + key; sp->hash = sp->skin.hash() ^ 0x6d6f623a626f6479ull ^ sp->body.hash();
  return slot = sp;
}
void creatureSkinFromPics(const RigModel& M, const std::vector<std::array<std::vector<u32>, 6>>& pics, SkinImage& img, const std::vector<std::array<std::vector<u32>, 6>>* over) {
  const RigModel* RM = &M;
  auto& D = skinParts(false);
  const int T = 32;
  const bool bones = creatureWearsBones(M);   // (a ghoul's face stays crisp nearest-sampled: averaged it went muddy)
  for (int pi = 0; pi < 6; pi++) {
    // the outer layer from the overlay's pictures: a texel where most of its patch is drawn, see-through elsewhere
    if (over) {   // (the head's too: a stray's hood)
      auto RO = skinRects(D[pi].ov.x, D[pi].ov.y, D[pi].sz.x, D[pi].sz.y, D[pi].sz.z);
      const bool limb = pi >= 2;
      const int up = M.find(BODY_PARTS[limb ? 2 + (pi - 2) * 2 : pi].first), lo = limb ? M.find(BODY_PARTS[3 + (pi - 2) * 2].first) : up;
      for (int f = 0; f < 6; f++) for (int y = 0; y < RO[f].h; y++) for (int x = 0; x < RO[f].w; x++) {
        const bool sideFace = f != 2 && f != 3;
        const int half = limb && sideFace ? RO[f].h / 2 : RO[f].h;
        const int q = limb && (sideFace ? y >= half : f == 3) ? lo : up;
        if (q < 0 || (size_t)q >= over->size() || (*over)[q][f].size() != (size_t)T * T) continue;
        const std::vector<u32>& pic = (*over)[q][f];
        float u0 = (float)x / RO[f].w, u1 = (x + 1.f) / RO[f].w, v0 = (float)(sideFace ? y % half : y) / half, v1 = v0 + 1.f / half;
        if (f == 2) { std::swap(u0, u1); u0 = 1 - u0; u1 = 1 - u1; std::swap(v0, v1); v0 = 1 - v0; v1 = 1 - v1; }
        const int x0 = clampv((int)std::floor(u0 * T + 0.01f), 0, T - 1), x1 = clampv((int)std::ceil(u1 * T - 0.01f), x0 + 1, T);
        const int y0 = clampv((int)std::floor(v0 * T + 0.01f), 0, T - 1), y1 = clampv((int)std::ceil(v1 * T - 0.01f), y0 + 1, T);
        u32 r = 0, g = 0, b = 0, n = 0;
        for (int yy = y0; yy < y1; yy++) for (int xx = x0; xx < x1; xx++) if (u32 c = pic[(size_t)yy * T + xx]) { r += c & 255; g += (c >> 8) & 255; b += (c >> 16) & 255; n++; }
        if (n * 2 < (u32)((x1 - x0) * (y1 - y0))) continue;
        u8* o = img.at(RO[f].x + x, RO[f].y + y);
        o[0] = (u8)(r / n); o[1] = (u8)(g / n); o[2] = (u8)(b / n); o[3] = 255;
      }
    }
    auto R = skinRects(D[pi].uv.x, D[pi].uv.y, D[pi].sz.x, D[pi].sz.y, D[pi].sz.z);
    const bool limb = pi >= 2;
    const int up = RM->find(BODY_PARTS[limb ? 2 + (pi - 2) * 2 : pi].first), lo = limb ? RM->find(BODY_PARTS[3 + (pi - 2) * 2].first) : up;
    // what a clear texel takes: the part's own mean colour (the inner layer of a skin is solid)
    u32 mean = voxRGBA(96, 118, 92);
    { u64 r = 0, g = 0, b = 0, n = 0;
      for (int q : {up, lo}) for (auto& pic : pics[q]) for (u32 c : pic) if (c) { r += c & 255; g += (c >> 8) & 255; b += (c >> 16) & 255; n++; }
      if (n) mean = voxRGBA((int)(r / n), (int)(g / n), (int)(b / n)); }
    for (int f = 0; f < 6; f++) for (int y = 0; y < R[f].h; y++) for (int x = 0; x < R[f].w; x++) {
      const bool sideFace = f != 2 && f != 3;
      const int half = limb && sideFace ? R[f].h / 2 : R[f].h;
      const bool lower = limb && (sideFace ? y >= half : f == 3);
      const std::vector<u32>& pic = pics[lower ? lo : up][f];
      float u = (x + 0.5f) / R[f].w, v = ((sideFace ? y % half : y) + 0.5f) / half;
      if (f == 2) { u = 1 - u; v = 1 - v; }   // (the top's picture is kept turned half round: render/creature_models pmFaces)
      u32 c = 0;
      if (pic.size() != (size_t)T * T) {}
      else if (!bones) c = pic[(size_t)clampv((int)(v * T), 0, T - 1) * T + clampv((int)(u * T), 0, T - 1)];
      else {   // a skeleton's: each texel the mean of the patch of picture it covers (the small eyes in a skull's sockets
               // keep their colour; one texel of four missed them)
        const float du = 0.5f / R[f].w, dv = 0.5f / half;
        const int x0 = clampv((int)std::floor((u - du) * T + 0.01f), 0, T - 1), x1 = clampv((int)std::ceil((u + du) * T - 0.01f), x0 + 1, T);
        const int y0 = clampv((int)std::floor((v - dv) * T + 0.01f), 0, T - 1), y1 = clampv((int)std::ceil((v + dv) * T - 0.01f), y0 + 1, T);
        u32 r = 0, g = 0, b = 0, n = 0;
        for (int yy = y0; yy < y1; yy++) for (int xx = x0; xx < x1; xx++) if (u32 q = pic[(size_t)yy * T + xx]) { r += q & 255; g += (q >> 8) & 255; b += (q >> 16) & 255; n++; }
        if (n * 3 >= (u32)((x1 - x0) * (y1 - y0))) c = voxRGBA((int)(r / n), (int)(g / n), (int)(b / n));   // (mostly see-through: the part's own colour)
      }
      if (!c) c = mean;
      u8* o = img.at(R[f].x + x, R[f].y + y);
      o[0] = (u8)(c & 255); o[1] = (u8)((c >> 8) & 255); o[2] = (u8)((c >> 16) & 255); o[3] = 255;
    }
  }
}
static std::shared_ptr<const CharacterSpec> lowPolyBodyOf(const Creature& m) {
  if (m.T->explicitSkin) return nullptr;
  const RigModel* RM = rigModel(m.modelKey());
  if (!RM || !creatureOnSharedBody(*RM, charLook())) return nullptr;
  return creatureBodySpec(m.modelKey());
}

// a mob dressed in a player skin (mobs.json "skin": "<file>.png"): the voxel-character pipeline from
// render/char_layer.cpp (the same meshes, rig and face the players get), with the mob's own pose fields.
// The body itself, the voxelRenderer already begun: base = where its feet are (render space), L its light, tint over it,
// headTurn a turn of the head alone (the watcher's twitch). The bestiary's picture draws it this way too.
void drawSkinMobBody(const Creature& m, float yaw, const mat4& base0, VoxelLight L, vec4 tint, float headTurn) {
  auto body = lowPolyBodyOf(m);
  auto spec = body ? body : resolveCharacter(m.T->skin);
  const bool bones = body && body->body.bones;   // a skeleton (creatureWearsBones)
  const RigModel* RMs = body ? rigModel(m.modelKey()) : nullptr;
  // (a bigger one, the wither skeleton, is the same body scaled about its feet, as its rig is)
  const mat4 base = RMs && RMs->scale != 1.f ? glm::scale(base0, vec3(RMs->scale)) : base0;
  CharPose ps;
  if (body && !bones) {   // the arms come up while it hunts you, as its own rig has them (sim/creature_rig.cpp)
    const bool hunting = m.T->hostile && !m.calm && (m.sees || m.huntT > 0 || m.alertT > 0 || m.swingT > 0);
    float& ag = const_cast<Creature&>(m).life.aggro;
    ag = clampv(ag + (hunting ? 1.6f : -2.f) / 60.f, 0.f, 1.f);
    ps.reachOut = ag * ag * (3 - 2 * ag);
  }
  ps.yaw = yaw; ps.headTurn = headTurn; ps.walk = m.walk * 1.4f; ps.walkAmt = std::min(1.f, m.walkAmt); ps.time = (float)m.age;
  ps.headPitch = m.headPitch;
  ps.swing = m.swingT > 0 ? std::sin(std::min(1.f, m.swingT / 0.3f) * PI) : 0;   // the same strike curve rigPose gives voxel mobs
  ps.hasBodyYaw = true; ps.bodyYaw = yaw;
  if (m.atkMove && m.atkMove < MV_COUNT && m.atkT < attackMove(m.atkMove).len) {
    ps.atkMove = m.atkMove; ps.atkT = m.atkT; ps.swing = 0;
    ps.headPitch = m.atkPitch; ps.bodyYaw = m.atkYaw;
  }
  if (m.deathTime > 0) ps.deathT = std::min(1.f, m.deathTime * 2);   // villagers clamp the topple the same way
  ps.held = !m.heldItem.empty(); ps.off = !m.offItem.empty();       // the pose flags must follow the wear, like char_layer
  ps.armed = ps.held || ps.off;
  CharWear wear;
  wear.held = m.heldItem; wear.off = m.offItem;
  if (bones) {   // a skeleton's bow: carried level at its side as a player carries one; aiming, drawn and held out at you as a player draws it
    ps.bowArm = wear.held == "bow";
    if (m.aiming && isBowKey(wear.held) && m.deathTime <= 0) ps.bow = std::max(0.02f, clampv(1 - m.shootT / 1.6f, 0.f, 1.f));
  }
  if (body) for (int slot = 0; slot < 4; slot++) wear.armor[slot] = m.armourPiece(slot);   // (armour hides the outer layer under it)
  auto glowPart = [&](int i) {   // mobs.json "skinGlow": whole parts of the skin drawn unlit (a pumpkin-headed skin's face)
    for (const std::string& g : m.T->skinGlowParts) { if (g == "head" && i == CP_HEAD) return true; if (g == "body" && i == CP_BODY) return true; }
    return false; };
  VoxelRenderer& VR = voxelRenderer();
  CharRig R;
  charRig(charModel(*spec), ps, base, R, false, !wear.back.empty());
  const CharModel& M = charModel(*spec);
  bool hid[CP_COUNT] = {};
  hid[CP_HEAD] = !wear.armor[0].empty();
  for (int i : {CP_BODY, CP_ARMR_U, CP_ARMR_D, CP_ARML_U, CP_ARML_D}) hid[i] = !wear.armor[1].empty();
  hid[CP_LEGR_U] = hid[CP_LEGL_U] = !wear.armor[2].empty();
  hid[CP_LEGR_D] = hid[CP_LEGL_D] = !wear.armor[2].empty() || !wear.armor[3].empty();
  // a part knocked off (sim's Creature::lost: a skull, an arm) is gone with what hangs from it, as on its own rig
  bool gone[CP_COUNT] = {};
  if (body) for (auto& bp : BODY_PARTS) gone[bp.second] = m.lost.count(bp.first) > 0;
  for (int i : {CP_ARMR_U, CP_ARML_U, CP_LEGR_U, CP_LEGL_U}) gone[i + 1] = gone[i + 1] || gone[i];
  for (int i = 0; i < CP_COUNT; i++) {
    if (gone[i]) continue;
    mat4 pm = R.part[i] * R.scale[i];
    if (M.base[i].ready()) VR.draw(M.base[i].gl, pm * M.base[i].local(), glowPart(i) ? VoxelLight{1, 1} : L, tint);
    if (!hid[i] && M.ovl[i].ready()) VR.draw(M.ovl[i].gl, pm * M.ovl[i].local(), glowPart(i) ? VoxelLight{1, 1} : L, tint);
    if (i == CP_HEAD) {
      // the classic net's white eye pixels, unlit like the stock rig's eyes, for a creature whose eyes glow (mobs.json
      // "eyeGlow": a skinned herobrine glows only in the eyes); mobs.json "skinGlow" parts stay fully unlit instead — a
      // pumpkin-headed skin wants that. (Every skinned creature's had glowed: a ghoul's pale eyes shone in the dark)
      if (!glowPart(i) && m.T->eyeGlow && M.eyesBand.ready()) VR.draw(M.eyesBand.gl, pm * M.eyesBand.local(), VoxelLight{1, 1}, tint);
      drawCharFace(M, ps, pm, glowPart(i) ? VoxelLight{1, 1} : L, tint);   // the blink and the talking mouth (endstory dialogue)
    }
  }
  // a crown worn on its head (mobs.json "crown": an item's low-poly model: the Rift-Crowned's, sim/trail.h)
  if (!gone[CP_HEAD] && reg().mobs.is_object() && reg().mobs.contains(m.type) && reg().mobs[m.type].is_object() && reg().mobs[m.type].contains("crown")) {
    const std::string cid = reg().mobs[m.type].value("crown", std::string());
    if (reg().item(cid)) if (const VoxelModel& cm = itemModel(cid); cm.ready()) {
      const mat4 hm = R.part[CP_HEAD] * R.scale[CP_HEAD] * glm::scale(glm::translate(mat4(1), vec3(0, 10.5f, 0)), vec3(15.f));   // (the head box: x,z -4..4, y 0..8 px)
      VR.draw(cm.gl, hm * cm.matrix(), VoxelLight{1, std::max(L.block, 0.6f)}, tint);
    }
  }
  auto drawSkinHeld = [&](const std::string& id, int part, const vec2& tool) {
    if (id.empty() || !reg().item(id)) return;
    const VoxelModel& im = itemModel(id);
    if (!im.ready()) return;
    mat4 hm = glm::translate(gripTurn(R.part[part], tool), vec3(0, -6, -1));
    if (im.kind == VoxelModel::Block) {
      hm = glm::translate(hm, vec3(0, 0, -1.5f));
      hm = glm::scale(hm, vec3(1.f / CHAR_PX));
      hm = glm::rotate(hm, -0.3f, vec3(1, 0, 0));
      hm = glm::scale(hm, vec3(0.375f));
    } else hm = glm::scale(hm, vec3(1.f / CHAR_PX)) * heldMat(id);
    VR.draw(im.gl, hm * im.matrix(), L, tint);
  };
  if (ps.bow > 0) { if (!gone[CP_ARMR_D] && !gone[CP_ARML_D]) charDrawnBow(R, L, tint); }   // (the bow in the left fist, the string back to the right)
  else if (gone[CP_ARMR_D]) {}
  else if (bones) { if (!wear.held.empty() && reg().item(wear.held)) charHeldInHand(gripTurn(R.part[CP_ARMR_D], R.toolR), wear.held, 1.f, L, tint); }
  else drawSkinHeld(wear.held, CP_ARMR_D, R.toolR);
  if (gone[CP_ARML_D] || ps.bow > 0) {}
  else if (bones) { if (!wear.off.empty() && reg().item(wear.off)) charHeldInHand(gripTurn(R.part[CP_ARML_D], R.toolL), wear.off, -1.f, L, tint); }
  else drawSkinHeld(wear.off, CP_ARML_D, R.toolL);
  // armour (an armoured ghoul or skeleton, sim Creature::rollArmour): the players' own pieces, on the body's parts
  if (body) for (int slot = 0; slot < 4; slot++) {
    const std::string& key = wear.armor[slot];
    if (key.empty() || !reg().item(key)) continue;
    const ArmorSet& A = armorMeshes(key, "", slot, false, false, app().tiles, armourFitOf(M));   // (fitted to the body it wears: a skeleton's to its bones)
    for (auto& [pn, list] : A.byPart) for (int i = 0; i < CP_COUNT; i++) if (pn == charPartName(i) && !gone[i]) for (const CharMesh* cm : list) VR.draw(cm->gl, R.part[i] * R.scale[i] * cm->local(), L, tint);
  }
  // Halloween: a carved pumpkin or jack-o'-lantern over the head (rolled in sim/creature.cpp tick); the jack glows
  if (body && m.data.is_object() && m.data.contains("hat") && m.data["hat"].is_string() && !m.lost.count("head")) {
    const std::string hat = m.data["hat"].get<std::string>();
    const VoxelModel& im = itemModel(hat);
    if (im.ready()) {   // (the head's block is x, z -4..4 and y 0..8 of its part; the carved face looks out the front)
      const mat4 hm = glm::scale(glm::rotate(glm::translate(R.part[CP_HEAD] * R.scale[CP_HEAD], vec3(0, 4.32f, 0)), PI, vec3(0, 1, 0)), vec3(8 * 1.14f));
      VR.draw(im.gl, hm * im.matrix(), hat == "jack_o_lantern" ? VoxelLight{1, 1} : L, tint);
    }
  }
  // a look's own trappings (a miner's helmet and pick, a farmer's hat, growths, a drowned one's lit eyes): its rig's
  // extra parts as they are, each fixed to the body's part its parent is
  if (body) if (const RigModel* RM = rigModel(m.modelKey())) if (const CreatureModelGL* CM = creatureModel(m.modelKey())) {
    const size_t n = RM->parts.size();
    std::vector<mat4> X(n); std::vector<u8> ok(n, 0), core(n, 0);
    for (auto& bp : BODY_PARTS) if (int i = RM->find(bp.first); i >= 0) { X[i] = R.part[bp.second] * R.scale[bp.second]; core[i] = 1; ok[i] = !gone[bp.second]; }   // (what hung from a lost part went with it)
    for (size_t i = 0; i < n && i < CM->parts.size(); i++) {
      const RigPart& p = RM->parts[i];
      if (core[i] || p.parent < 0 || !ok[p.parent] || (bones && p.name == "spine")) continue;   // (a skeleton's spine is the body's own)
      mat4 mm = glm::translate(X[p.parent], p.pivot * 16.f);   // (the rig counts in blocks, the body in model pixels)
      if (p.rest.y) mm = glm::rotate(mm, p.rest.y, vec3(0, 1, 0));
      if (p.rest.x) mm = glm::rotate(mm, p.rest.x, vec3(1, 0, 0));
      if (p.rest.z) mm = glm::rotate(mm, p.rest.z, vec3(0, 0, 1));
      X[i] = mm; ok[i] = 1;
      const CreaturePartMesh& pm = *CM->parts[i];
      if (pm.hidden || !pm.gl.ready() || p.alpha < 1) continue;
      VR.draw(pm.gl, glm::scale(mm, vec3(16.f)) * pm.local, p.glow ? VoxelLight{1, 1} : L, tint);
    }
  }
}

bool drawSharedBodyOnRig(const std::string& modelKey, const RigModel& RM, const std::function<mat4(int)>& frame, const std::function<bool(int)>& shown, VoxelLight L, vec4 tint, const std::string* armour) {
  const auto spec = creatureOnSharedBody(RM, charLook()) ? creatureBodySpec(modelKey) : nullptr;
  const CreatureModelGL* CM = spec ? creatureModel(modelKey) : nullptr;
  if (!spec || !CM) return false;
  const CharModel& M = charModel(*spec);
  VoxelRenderer& VR = voxelRenderer();
  // each rig part's frame; the arms (and what hangs from them) from the body's shoulders, a pixel further out than the rig's
  const size_t n = RM.parts.size();
  std::vector<mat4> pf(n);
  const int bi = RM.find("body");
  for (size_t i = 0; i < n; i++) {
    pf[i] = frame((int)i);
    for (int q = (int)i; q >= 0 && bi >= 0; q = RM.parts[q].parent) {
      const std::string& pn = RM.parts[q].name;
      if (pn != "armR" && pn != "armL") continue;
      const float dx = (pn == "armR" ? 1.f : -1.f) * (4 + M.aw / 2) - RM.parts[q].pivot.x * 16;
      pf[i] = glm::translate(mat4(1), vec3(frame(bi) * vec4(dx / 16, 0, 0, 0))) * pf[i];
      break;
    }
  }
  std::vector<u8> core(n, 0);
  mat4 partAt[CP_COUNT]; bool on[CP_COUNT] = {};
  for (auto& [pn, cp] : BODY_PARTS) {
    const int ri = RM.find(pn);
    if (ri < 0) continue;
    core[ri] = 1;
    if (!shown(ri)) continue;
    mat4 pm = glm::scale(pf[ri], vec3(1.f / 16));   // (the rig counts in blocks, the body in model pixels)
    if (cp == CP_HEAD) pm = glm::scale(glm::translate(pm, vec3(0, M.headDrop, 0)), vec3(M.headScale));
    partAt[cp] = pm; on[cp] = true;
    if (M.base[cp].ready()) VR.draw(M.base[cp].gl, pm * M.base[cp].local(), L, tint);
    // (its outer layer under what it wears: a helmet over the head, a chestplate over the torso and arms, leggings over the
    //  legs, boots over the shins too)
    const bool under = armour && (cp == CP_HEAD ? !armour[0].empty() : cp <= CP_ARML_D ? !armour[1].empty()
                                 : cp == CP_LEGR_U || cp == CP_LEGL_U ? !armour[2].empty() : !armour[2].empty() || !armour[3].empty());
    if (M.ovl[cp].ready() && !under) VR.draw(M.ovl[cp].gl, pm * M.ovl[cp].local(), L, tint);
  }
  if (armour) for (int slot = 0; slot < 4; slot++) {   // what it wore, still on it (fitted to it: a skeleton's to its bones)
    if (armour[slot].empty() || !reg().item(armour[slot])) continue;
    const ArmorSet& A = armorMeshes(armour[slot], "", slot, false, false, app().tiles, armourFitOf(M));
    for (auto& [pn, list] : A.byPart) for (int i = 0; i < CP_COUNT; i++) if (on[i] && pn == charPartName(i)) for (const CharMesh* cm : list) VR.draw(cm->gl, partAt[i] * cm->local(), L, tint);
  }
  if (const int si = RM.find("spine"); si >= 0) core[si] = 1;   // (a skeleton's spine is the body's own)
  for (size_t i = 0; i < n && i < CM->parts.size(); i++) {      // a look's trappings, as they are (nothing glowing: dead)
    const CreaturePartMesh& pm = *CM->parts[i];
    const RigPart& p = RM.parts[i];
    if (core[i] || pm.hidden || !pm.gl.ready() || p.alpha < 1 || p.glow || !shown((int)i)) continue;
    VR.draw(pm.gl, pf[i] * pm.local, L, tint);
  }
  return true;
}

static void drawSkinMob(const Creature& m, const Interp& ip, World& w, const FrameCtx& f, bool& begun, vec3 jitter = vec3(0), float headTurn = 0) {
  VoxelLight L = lightAt(w, ip.pos + vec3(0, std::min(1.5f, m.h * 0.6f), 0));
  if (m.T->glows > 0) L = {1, 1};
  vec4 tint = m.hurtTime > 0 || m.deathTime > 0 ? vec4(1, 0.15f, 0.1f, 0.45f) : (m.T->hasTint ? m.T->tint : vec4(0));
  if (tint.a == 0 && m.data.is_object() && m.data.value("corrupt", false)) {   // corrupted (sim/rift.cpp): his purple flicker
    float fl = 0.5f + 0.5f * std::sin(m.age * 23.f + (float)(m.id % 97));
    tint = vec4(0.42f, 0.08f, 0.62f, fl > 0.92f ? 0.6f : 0.28f + 0.12f * fl);
  }
  // draw it through the voxelRenderer pipeline exactly like villagers and players do — NOT CreatureDraw's
  // creature.glsl batch: that shader never gets uDynN/uDyn set (only world_renderer does), so under a lantern
  // the skin mob rendered black-on-black and looked invisible at night.
  VoxelRenderer& VR = voxelRenderer();
  if (!begun) { VR.begin(f, f.cam.viewProj); begun = true; }
  vec3 rel = f.cam.rel(glm::dvec3(ip.pos)) + jitter;
  drawSkinMobBody(m, ip.yaw, glm::translate(mat4(1), rel) * staggerOf(m, ip.yaw), L, tint, headTurn);
}

bool drawnFromSkin(const Creature& m) { return m.T->explicitSkin || (!m.T->skin.empty() && !reg().models.contains(m.modelKey())) || lowPolyBodyOf(m); }

void drawSkinFigure(const Creature& m, vec3 pos, float yaw, World& w, const FrameCtx& f, vec3 jitter, float headTurn) {
  bool begun = false;
  drawSkinMob(m, Interp{pos, yaw, m.age}, w, f, begun, jitter, headTurn);
  if (begun) voxelRenderer().end();
}

void CreatureLayer::drawOpaque(GameSession& s, const FrameCtx& f) {
  if (!s.player) return;
  World& w = s.level->world(f.cam.realm);   // (the player's realm, or a portal window's)
  CreatureDraw& D = creatureDraw();
  if (!D.begin(f)) return;
  bool skinBegun = false;   // the voxelRenderer batch for skin mobs (separate from CreatureDraw's)
  float a = clampv((float)(s.tickAcc / TICK_DT), 0.f, 1.f);
  drawn = 0;
  float maxD = std::min(128.f, (float)s.app.settings.renderDist * 16);
  for (auto& up : s.level->entities()) {
    Entity& e = *up;
    if (e.removed || e.realm != f.cam.realm) continue;
    Interp ip = interp(e, a);
    vec3 rel = f.cam.rel(glm::dvec3(ip.pos));
    if (glm::dot(rel, rel) > maxD * maxD && !(e.type == "wither_storm" && glm::dot(rel, rel) < 480.f * 480.f)) continue;   // (a Storm is seen from afar)
    if (auto* m = dynamic_cast<Creature*>(&e)) {
      if (m->T->npc) continue;
      if (m->deathTime > 0 && clientRagdolls().find(m->id)) continue;   // gone limp: render/ragdoll_layer.cpp draws the body   // villagers are voxel people (render/villager_layer)
      // a mob whose mobs.json says "skin": "<file>.png" is drawn as a voxel character from that player skin,
      // exactly like the players (and villagers): so herobrine.png — or any regular 64x64 skin dropped in
      // userDir()/skins — dresses it. Its render rig is always the biped, whatever the skin's arms are.
      if (drawnFromSkin(*m)) { drawSkinMob(*m, ip, w, f, skinBegun); continue; }
      if (!f.cam.frustum.sphere(rel + vec3(0, m->h * 0.5f, 0), std::max(m->h, m->w * 2) + 1)) continue;
      const RigModel* RM = creatureDrawRig(m->modelKey());
      const CreatureModelGL* CM = modelFor(*m);
      if (!RM || !CM) continue;
      // pose at the interpolated moment
      float sy = m->yaw, sa = m->age; m->yaw = ip.yaw; m->age = ip.age;
      rigPose(*m, *RM, creatureBase(*m, true));
      m->yaw = sy; m->age = sa;
      drawn++;
      VoxelLight L = lightAt(w, ip.pos + vec3(0, std::min(1.5f, m->h * 0.6f), 0));
      if (m->type == "cinder_golem") L.block = std::max(L.block, 12 / 15.f);
      if (m->T->glows > 0) L = {1, 1};
      vec4 tint = m->T->hasTint ? m->T->tint : vec4(0);
      if (m->hurtTime > 0 || m->deathTime > 0) tint = vec4(1, 0.15f, 0.1f, 0.45f);
      if (m->type == "cinder_golem" && m->state == "tele") tint = vec4(1, 0.55f, 0.15f, 0.25f + 0.25f * std::sin(m->age * 30));
      if (m->fuse > 0 && std::sin(m->fuse * 18) > 0.2f) tint = vec4(1, 1, 1, 0.55f);
      // corrupted (sim/rift.cpp): his purple flicker over it, and white eyes
      const bool corrupt = m->data.is_object() && m->data.value("corrupt", false);
      if (corrupt && tint.a == 0) { float fl = 0.5f + 0.5f * std::sin(m->age * 23.f + (float)(m->id % 97)); tint = vec4(0.42f, 0.08f, 0.62f, fl > 0.92f ? 0.6f : 0.28f + 0.12f * fl); }
      vec4 wool = m->T->woolly && !m->color.empty() && m->color != "white" ? dyeTint(m->color) : vec4(0);
      mat4 T0 = glm::translate(mat4(1), rel) * staggerOf(*m, ip.yaw);
      for (size_t i = 0; i < RM->parts.size(); i++) {
        const RigPart& p = RM->parts[i];
        const CreaturePartMesh& pm = *CM->parts[i];
        if (pm.hidden || !rigPartPosed(*m, (int)i) || !rigPartShown(*m, p) || p.alpha < 1) continue;
        mat4 model = T0 * m->mats[i] * pm.localFor(m->baby);
        if (p.glow) { D.draw(pm.gl, model, {1, 1}, m->hurtTime > 0 ? tint : vec4(0)); continue; }
        D.draw(pm.gl, model, L, (p.wool || p.undercoat) && wool.a > 0 && tint.a == 0 ? wool : tint);
      }
      // parts that are a real block (the Wither Storm's command block in its cage of ribs): the block itself, as it is in
      // the world (its own pictures, the pack's when there is one), filling the part's box
      for (size_t i = 0; i < RM->parts.size(); i++) {
        const RigPart& p = RM->parts[i];
        if (p.item.empty() || !rigPartPosed(*m, (int)i) || !rigPartShown(*m, p)) continue;
        const VoxelModel& im = itemModel(p.item);
        if (!im.ready()) continue;
        const vec3 ctr = (p.min + p.max) * 0.5f, ext = glm::max(p.max - p.min, vec3(0.01f));
        D.draw(im.gl, glm::scale(glm::translate(T0 * m->mats[i], ctr), ext) * im.matrix(), L, tint);
      }
      if (corrupt) {
        int hi = RM->find("head");
        const VoxelModel& eye = itemModel("white_concrete");
        if (hi >= 0 && eye.ready() && rigPartPosed(*m, hi) && rigPartShown(*m, RM->parts[hi]) && !m->lost.count("head")) {
          const RigPart& hp = RM->parts[hi];
          vec3 ctr = (hp.min + hp.max) * 0.5f, ext = glm::max(hp.max - hp.min, vec3(0.05f));
          for (float sx : {-1.f, 1.f}) {
            mat4 em = glm::translate(T0 * m->mats[hi], vec3(ctr.x + sx * ext.x * 0.22f, ctr.y + ext.y * 0.08f, hp.min.z - 0.004f));
            D.draw(eye.gl, glm::scale(em, vec3(ext.x * 0.16f, ext.y * 0.12f, 0.01f)) * eye.matrix(), VoxelLight{1, 1}, vec4(1, 1, 1, 1));
          }
        }
      }
      // what it holds: the bow out in the left hand while aiming, else the right
      std::string held = m->heldItem;
      if (held == "bow" && m->aiming) { float k = clampv(1 - m->shootT / 1.6f, 0.f, 1.f); held = k > 0.9f ? "bow_pulling_2" : k > 0.6f ? "bow_pulling_1" : k > 0.3f ? "bow_pulling_0" : "bow"; }
      auto drawHeld = [&](const std::string& id, const char* handPart) {
        int hi = RM->find(handPart);
        if (id.empty() || hi < 0 || !rigPartPosed(*m, hi) || !reg().item(id.rfind("bow_", 0) == 0 ? "bow" : id)) return;
        const VoxelModel& im = itemModel(id == "fishing_rod" ? "fishing_rod_tp" : id);
        if (!im.ready()) return;
        const RigPart& hp = RM->parts[hi];
        vec3 hand = hp.hasHand ? hp.hand : vec3(0, -5, 0);
        mat4 hm = T0 * m->mats[hi];
        hm = glm::translate(hm, vec3(hand.x * RPX, hand.y * RPX, -0.5f * RPX));
        if (RM->heavy) hm = glm::scale(hm, vec3(2));
        if (im.kind == VoxelModel::Block) { hm = glm::translate(hm, vec3(0, 0, -1.5f * RPX)); hm = glm::rotate(hm, -0.3f, vec3(1, 0, 0)); hm = glm::scale(hm, vec3(0.375f)); }
        else hm = hm * (isBowKey(id) && m->aiming ? bowDrawnMatrix(id) : heldMat(id));
        D.draw(im.gl, hm * im.matrix(), L, tint);
      };
      drawHeld(held, held.rfind("bow", 0) == 0 && m->aiming ? "foreL" : "foreR");
      drawHeld(m->offItem, "foreL");
      // the block an enderman carries (sim/world_life.h): between its two hands, square to its body
      if (m->data.is_object() && m->data.contains("carry") && m->data["carry"].is_string()) {
        const int hr = RM->find("foreR"), hl = RM->find("foreL"), bi = RM->find("body");
        const VoxelModel& im = itemModel(m->data["carry"].get<std::string>());
        if (hr >= 0 && hl >= 0 && bi >= 0 && im.ready() && rigPartPosed(*m, hr) && rigPartPosed(*m, hl) && rigPartPosed(*m, bi)) {
          auto tip = [&](int i) { const RigPart& hp = RM->parts[i]; return vec3(m->mats[i] * vec4(0, hp.min.y * 0.85f, 0, 1)); };
          vec3 c = (tip(hr) + tip(hl)) * 0.5f;
          mat3 rot(m->mats[bi]); for (int k = 0; k < 3; k++) rot[k] = glm::normalize(rot[k]);
          mat4 bm = T0 * glm::translate(mat4(1), c + rot[1] * 0.1f + rot[2] * 0.14f) * mat4(rot);
          D.draw(im.gl, glm::scale(bm, vec3(0.62f)) * im.matrix(), L, tint);
        }
      }
      // Halloween: a carved pumpkin or jack-o'-lantern on its head (rolled in sim/creature.cpp tick); the jack glows
      if (m->data.contains("hat") && m->data["hat"].is_string() && !m->lost.count("head")) {
        const std::string hat = m->data["hat"].get<std::string>();
        int hi = RM->find("head");
        const VoxelModel& im = itemModel(hat);
        if (hi >= 0 && im.ready() && rigPartPosed(*m, hi) && rigPartShown(*m, RM->parts[hi])) {
          const RigPart& hp = RM->parts[hi];
          vec3 ctr = (hp.min + hp.max) * 0.5f, ext = glm::max(hp.max - hp.min, vec3(0.05f)) * 1.14f;
          mat4 hm = glm::scale(glm::rotate(glm::translate(T0 * m->mats[hi], ctr + vec3(0, 0.02f, 0)), PI, vec3(0, 1, 0)), ext);   // (the carved face looks out the front)
          D.draw(im.gl, hm * im.matrix(), hat == "jack_o_lantern" ? VoxelLight{1, 1} : L, tint);
        }
      }
      // armour (an armoured zombie or skeleton, sim Creature::rollArmour): the players' armour meshes, each made for a
      // standard-sized skin part, stretched from that part's box onto the rig part's (a skeleton's thin bones get slim plates)
      if (m->data.contains("armor")) {
        struct AP { const char* charPart; const char* rigPart; vec3 lo, hi; };
        static const AP MAP[] = {
          {"head", "head", {-4, 0, -4}, {4, 8, 4}}, {"body", "body", {-4, 0, -2}, {4, 12, 2}},
          {"armR_u", "armR", {-2, -4, -2}, {2, 2, 2}}, {"armL_u", "armL", {-2, -4, -2}, {2, 2, 2}},
          {"armR_d", "foreR", {-2, -6, -2}, {2, 0, 2}}, {"armL_d", "foreL", {-2, -6, -2}, {2, 0, 2}},
          {"legR_u", "legR", {-2, -6, -2}, {2, 0, 2}}, {"legL_u", "legL", {-2, -6, -2}, {2, 0, 2}},
          {"legR_d", "shinR", {-2, -6, -2}, {2, 0, 2}}, {"legL_d", "shinL", {-2, -6, -2}, {2, 0, 2}}};
        for (int slot = 0; slot < 4; slot++) {
          const std::string& key = m->armourPiece(slot);
          if (key.empty() || !reg().item(key)) continue;
          const ArmorSet& A = armorMeshes(key, "", slot, false, false, app().tiles);
          for (auto& [pn, list] : A.byPart) {
            const AP* ap = nullptr; for (const AP& q : MAP) if (pn == q.charPart) ap = &q;
            int ri = ap ? RM->find(ap->rigPart) : -1;
            if (ri < 0 || !rigPartPosed(*m, ri) || m->lost.count(ap->rigPart)) continue;
            const RigPart& rp = RM->parts[ri];
            if (!rigPartShown(*m, rp)) continue;
            vec3 k = (rp.max - rp.min) / glm::max(ap->hi - ap->lo, vec3(0.01f));
            mat4 pm = glm::translate(T0 * m->mats[ri], rp.min) * glm::scale(mat4(1), k) * glm::translate(mat4(1), -ap->lo);
            for (const CharMesh* cm : list) D.draw(cm->gl, pm * cm->local(), L, tint);
          }
        }
      }
      // wolf armour (sim/extra_items.cpp): the material's helmet and chestplate plates stretched over the wolf's head and
      // body, a little larger than them
      if (m->data.contains("wolfArmor") && m->data["wolfArmor"].is_string()) {
        const ItemDef* wd = reg().item(m->data["wolfArmor"].get<std::string>());
        const std::string mat = wd && wd->props.contains("wolfArmor") ? wd->props["wolfArmor"].value("mat", std::string()) : std::string();
        struct WP { int slot; const char* charPart; const char* rigPart; vec3 lo, hi; };
        static const WP WMAP[] = {{0, "head", "head", {-4, 0, -4}, {4, 8, 4}}, {1, "body", "body", {-4, 0, -2}, {4, 12, 2}}};
        for (const WP& q : WMAP) {
          static const char* PIECE[] = {"helmet", "chestplate"};
          const std::string key = mat + "_" + PIECE[q.slot];
          if (mat.empty() || !reg().item(key)) continue;
          const ArmorSet& A = armorMeshes(key, "", q.slot, false, false, app().tiles);
          int ri = RM->find(q.rigPart);
          if (ri < 0 || !rigPartPosed(*m, ri)) continue;
          const RigPart& rp = RM->parts[ri];
          for (auto& [pn, list] : A.byPart) {
            if (pn != q.charPart) continue;
            const vec3 ctr = (rp.min + rp.max) * 0.5f, ext = (rp.max - rp.min) * 1.12f;
            vec3 kk = ext / glm::max(q.hi - q.lo, vec3(0.01f));
            mat4 pm = glm::translate(T0 * m->mats[ri], ctr - ext * 0.5f) * glm::scale(mat4(1), kk) * glm::translate(mat4(1), -q.lo);
            for (const CharMesh* cm : list) D.draw(cm->gl, pm * cm->local(), L, tint);
          }
        }
      }
      // a mount's gear (sim/mount_gear.h, synced as data "horseArmor" / "pack"): horse armour as barding over the body,
      // the neck and the top of the face; a chest on each flank (its latch outward); saddle bags as leather pouches
      if (!m->baby && m->data.is_object() && (m->data.contains("horseArmor") || m->data.contains("pack") || m->data.contains("bags"))) {
        const int bi = RM->find("body");
        const bool bodyOk = bi >= 0 && rigPartPosed(*m, bi) && rigPartShown(*m, RM->parts[bi]);
        const float e = 0.6f * RPX;
        if (m->data.contains("horseArmor") && m->data["horseArmor"].is_string()) {
          const ItemDef* ad = reg().item(m->data["horseArmor"].get<std::string>());
          const std::string mat = ad && ad->props.contains("horseArmor") ? ad->props["horseArmor"].value("mat", std::string()) : std::string();
          const std::string tile = mat == "leather" ? "saddle_leather" : mat == "gold" ? "gold_block" : mat == "diamond" ? "diamond_block" : mat == "steel" ? "steel_block" : "iron_block";
          const vec4 mt = tint.a > 0 ? tint : mat == "chainmail" ? vec4(0.42f, 0.45f, 0.5f, 0.45f) : mat == "leather" ? vec4(0.32f, 0.2f, 0.1f, 0.25f) : vec4(0);
          if (bodyOk) {
            const RigPart& b = RM->parts[bi]; const float h = b.max.y - b.min.y;
            drawGearBox(D, T0 * m->mats[bi], vec3(b.min.x - e, b.min.y + 0.3f * h, b.min.z - e), vec3(b.max.x + e, b.max.y + e, b.max.z + e * 0.5f), tile, L, mt);
          }
          if (int ni = RM->find("neck"); ni >= 0 && rigPartPosed(*m, ni) && rigPartShown(*m, RM->parts[ni])) {
            const RigPart& n = RM->parts[ni];
            drawGearBox(D, T0 * m->mats[ni], vec3(n.min.x - e, n.min.y, n.min.z - e), vec3(n.max.x + e, n.min.y + 0.85f * (n.max.y - n.min.y), n.max.z + e * 0.5f), tile, L, mt);
          }
          if (int hi = RM->find("head"); hi >= 0 && rigPartPosed(*m, hi) && rigPartShown(*m, RM->parts[hi]) && !m->lost.count("head")) {
            const RigPart& hp = RM->parts[hi]; const float hh = hp.max.y - hp.min.y, hd = hp.max.z - hp.min.z;
            drawGearBox(D, T0 * m->mats[hi], vec3(hp.min.x - e * 0.5f, hp.max.y - 0.3f * hh, hp.min.z - e), vec3(hp.max.x + e * 0.5f, hp.max.y + e, hp.max.z - 0.35f * hd), tile, L, mt);
          }
        }
        std::string pack = m->data.contains("pack") && m->data["pack"].is_string() ? m->data["pack"].get<std::string>() : std::string();
        if (pack.empty() && m->data.contains("bags")) pack = "bags";
        if (bodyOk && !pack.empty()) {
          const RigPart& b = RM->parts[bi];
          const mat4 PM = T0 * m->mats[bi];
          const float zc = (b.min.z + b.max.z) * 0.5f;
          for (float sx : {-1.f, 1.f}) {
            const float x0 = sx > 0 ? b.max.x : b.min.x;
            if (pack == "chest") {   // a chest, 8 long, 7 high, 3 thick, its front to the outside
              const vec3 ctr(x0 + sx * 1.5f * RPX, b.max.y - 4.5f * RPX, zc + 1.5f * RPX);
              mat4 cm = glm::rotate(glm::translate(PM, ctr), sx * PI * 0.5f, vec3(0, 1, 0));
              if (charLook() == 1) { drawGearBox(D, cm, vec3(-4, -3.5f, -1.5f) * RPX, vec3(4, 3.5f, 1.5f) * RPX, "chest", L, tint); continue; }   // (low-poly)
              const VoxelModel& im = itemModel("chest");
              if (!im.ready()) continue;
              D.draw(im.gl, glm::scale(cm, vec3(8, 7, 3) * RPX) * im.matrix(), L, tint);
            } else {                 // a leather pouch with a brass buckle, behind the saddle
              const float zb = zc + 1.f * RPX;
              const vec3 lo(sx > 0 ? x0 : x0 - 2.5f * RPX, b.max.y - 7.5f * RPX, zb), hi(sx > 0 ? x0 + 2.5f * RPX : x0, b.max.y - 1.5f * RPX, zb + 6 * RPX);
              drawGearBox(D, PM, lo, hi, "saddle_leather", L, tint.a > 0 ? tint : vec4(0.2f, 0.12f, 0.06f, 0.3f));
              const float bx = sx > 0 ? hi.x : lo.x - 0.5f * RPX;
              drawGearBox(D, PM, vec3(bx, hi.y - 2.5f * RPX, zb + 2.25f * RPX), vec3(bx + 0.5f * RPX, hi.y - 1 * RPX, zb + 3.75f * RPX), "gold_block", L, tint);
            }
          }
        }
      }
      continue;
    }
    if (!f.cam.frustum.sphere(rel, e.type == "block_cluster" ? 5.f : 2.5f)) continue;
    const std::string& t = e.type;
    if (t == "arrow") {
      const VoxelModel& im = itemModel(e.data.value("item", std::string("arrow")));   // (a golden, flaming or purple arrow shows as itself)
      if (!im.ready()) continue;
      mat4 m = glm::translate(mat4(1), rel);
      m = glm::rotate(m, e.yaw, vec3(0, 1, 0)); m = glm::rotate(m, e.pitch, vec3(1, 0, 0));
      m = glm::rotate(m, PI / 2, vec3(0, 1, 0)); m = glm::rotate(m, -PI / 4, vec3(0, 0, 1)); m = glm::scale(m, vec3(0.7f));
      D.draw(im.gl, m * im.matrix(), lightAt(w, ip.pos));
    } else if (t == "falling_block" || t == "block_cluster") {   // blocks in flight: one falling, or a clump the Wither Storm
      // tore out of the world (trembling a moment where it was, then turning as it flies into a maw)
      const float spin = e.data.value("spin", 0.f), shake = e.data.value("shake", 0.f);
      const vec3 jit = shake > 0 ? vec3(std::sin(ip.age * 53 + e.id), std::sin(ip.age * 61 + e.id * 3.f), std::cos(ip.age * 47 + e.id)) * 0.07f : vec3(0);
      const bool cl = t == "block_cluster";
      const vec3 base = rel + jit + (cl ? vec3(0) : vec3(0, 0.5f, 0));
      const VoxelLight L = lightAt(w, ip.pos + vec3(0, 0.5f, 0));
      auto one = [&](const std::string& key, vec3 off) {
        const VoxelModel& im = itemModel(key); if (!im.ready()) return;
        mat4 m = glm::translate(mat4(1), base);
        if (cl && shake <= 0) m = glm::rotate(m, spin, glm::normalize(vec3(0.3f, 1, 0.2f)));
        m = glm::translate(m, off);
        D.draw(im.gl, m * im.matrix(), L);
      };
      if (!cl) one(e.data.value("block", std::string()), vec3(0));
      else if (auto bl = e.data.find("blocks"); bl != e.data.end() && bl->is_array())
        for (auto& b : *bl) if (b.is_array() && b.size() >= 4 && b[3].is_string()) one(b[3].get<std::string>(), vec3(b[0].get<float>(), b[1].get<float>(), b[2].get<float>()));
    } else if (t == "projectile" && (e.data.value("kind", "") == "cannonball" || e.data.value("kind", "") == "rocket")) {
      const std::string k = e.data.value("kind", "");
      const VoxelModel& im = itemModel(k);
      if (!im.ready()) continue;
      mat4 m = glm::translate(mat4(1), rel);
      if (k == "rocket") { vec3 v = e.vel; m = glm::rotate(m, std::atan2(-v.x, -v.z), vec3(0, 1, 0)); m = glm::rotate(m, std::atan2(v.y, std::hypot(v.x, v.z)) - PI / 4, vec3(1, 0, 0)); }
      else m = glm::rotate(m, ip.age * 8, vec3(1, 0, 0));
      m = glm::scale(m, vec3(k == "rocket" ? 0.6f : 0.35f));
      D.draw(im.gl, m * im.matrix(), lightAt(w, ip.pos));
    } else if (t == "projectile" && e.data.value("kind", "") == "wither_skull") {   // a Wither's skull: a little wither
      // skeleton's head, flying face first (a blue one lit from within)
      const VoxelModel& im = itemModel("wither_skeleton_skull");
      if (!im.ready()) continue;
      const vec3 v = e.vel; const float yaw = std::atan2(-v.x, -v.z), pitch = std::atan2(v.y, std::max(0.001f, std::hypot(v.x, v.z)));
      mat4 m = glm::translate(mat4(1), rel + vec3(0, 0.15f, 0));
      m = glm::rotate(m, yaw, vec3(0, 1, 0)); m = glm::rotate(m, pitch, vec3(1, 0, 0)); m = glm::scale(m, vec3(0.5f));
      D.draw(im.gl, m * im.matrix(), e.data.value("blue", false) ? VoxelLight{1, 1} : lightAt(w, ip.pos));
    } else if (t == "projectile") {
      std::string k = e.data.value("kind", "fireball");
      SmallMeshes& S = small();
      bool gust = k == "gust", big = k == "ghast";   // a zephyr's gust: a pale puff; a ghast's fireball: bigger
      const VoxelMeshGL& mesh = k == "spit" ? S.spit : k == "snow" || gust ? S.snow : S.fireball;
      float sz = k == "spit" ? 0.12f : k == "snow" ? 0.22f : gust ? 0.45f + std::sin(ip.age * 20) * 0.05f : big ? 0.7f : 0.35f;
      int n = k == "spit" ? 4 : k == "snow" || gust ? 6 : 8;
      mat4 m = glm::translate(mat4(1), rel);
      m = glm::rotate(m, ip.age * 6, vec3(0.3f, 1, 0.2f));
      m = glm::scale(glm::translate(m, vec3(-sz / 2)), vec3(sz / n));
      if (k == "arcane" || k == "boss_rock" || k == "web") {   // a boss's shots (sim/boss_brains.cpp)
        const bool arc = k == "arcane";
        const vec4 tint = arc ? (e.data.value("frost", false) ? vec4(0.7f, 0.9f, 1.f, 0.85f) : vec4(0.62f, 0.32f, 1.f, 0.85f)) : k == "web" ? vec4(0.95f, 0.95f, 0.95f, 0.9f) : vec4(0.45f, 0.43f, 0.4f, 0.95f);
        const float ss = arc ? 0.42f : k == "web" ? 0.3f : 0.5f;
        mat4 q = glm::translate(mat4(1), rel); q = glm::rotate(q, ip.age * 6, vec3(0.3f, 1, 0.2f));
        q = glm::scale(glm::translate(q, vec3(-ss / 2)), vec3(ss / 6));
        D.draw(S.snow, q, arc ? VoxelLight{1, 1} : lightAt(w, ip.pos), tint);
        continue;
      }
      D.draw(mesh, m, k == "fireball" || big ? VoxelLight{1, 1} : lightAt(w, ip.pos));
    } else if (t == "hex_flask") {
      const VoxelModel& im = itemModel("hex_flask");
      if (!im.ready()) continue;
      mat4 m = glm::translate(mat4(1), rel);
      m = glm::rotate(m, ip.age * 9, vec3(1, 0, 0)); m = glm::scale(m, vec3(0.4f));
      D.draw(im.gl, m * im.matrix(), lightAt(w, ip.pos));
    } else if (t == "gib") {
      const CreatureModelGL* CM = creatureModel(e.data.value("model", ""));
      const RigModel* RM = creatureDrawRig(e.data.value("model", ""));
      if (!CM || !RM) continue;
      int pi = RM->find(e.data.value("part", ""));
      if (pi < 0 || CM->parts[pi]->hidden) continue;
      mat3 rot(1); const json& r = e.data["rot"];
      if (r.is_array() && r.size() == 9) for (int c = 0; c < 3; c++) for (int k = 0; k < 3; k++) rot[c][k] = r[c * 3 + k].get<float>();
      mat4 m = glm::translate(mat4(1), rel + vec3(0, 0.08f, 0));
      m = glm::rotate(m, e.data.value("ax", 0.f), vec3(1, 0, 0)); m = glm::rotate(m, e.data.value("az", 0.f), vec3(0, 0, 1));
      m = m * mat4(rot);
      float fade = e.age > 23 ? 1 - (25 - e.age) / 2 : 0;
      const CreatureType* T = creatureType(e.data.value("from", ""));
      vec4 tint = fade > 0 ? vec4(0, 0, 0, fade * 0.6f) : (T && T->hasTint ? T->tint : vec4(0));
      D.draw(CM->parts[pi]->gl, m * CM->parts[pi]->local, lightAt(w, ip.pos + vec3(0, 0.2f, 0)), tint);
    }
  }
  fauna->draw(s, f);
  D.end();
}

// (a felled tree: render/felled_layer.cpp)

void CreatureLayer::drawTranslucent(GameSession& s, const FrameCtx& f) {
  if (!s.player) return;
  World& w = s.level->world(f.cam.realm);
  CreatureDraw& D = creatureDraw();
  if (!D.begin(f)) return;
  glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glDepthMask(GL_FALSE);
  float a = clampv((float)(s.tickAcc / TICK_DT), 0.f, 1.f);
  SmallMeshes& S = small();
  for (auto& up : s.level->entities()) {
    auto* m = dynamic_cast<Creature*>(up.get());
    if (!m || m->removed || m->realm != f.cam.realm || m->mats.empty()) continue;
    if (m->deathTime > 0 && clientRagdolls().find(m->id)) continue;
    Interp ip = interp(*m, a);
    vec3 rel = f.cam.rel(glm::dvec3(ip.pos));
    if (glm::dot(rel, rel) > 64.f * 64.f || !f.cam.frustum.sphere(rel + vec3(0, m->h * 0.5f, 0), std::max(m->h, m->w * 2) + 1)) continue;
    const RigModel* RM = creatureDrawRig(m->modelKey());
    const CreatureModelGL* CM = modelFor(*m);
    if (!RM || !CM || CM->parts.size() != m->mats.size()) continue;
    VoxelLight L = lightAt(w, ip.pos + vec3(0, std::min(1.5f, m->h * 0.6f), 0));
    vec4 tint = m->hurtTime > 0 || m->deathTime > 0 ? vec4(1, 0.15f, 0.1f, 0.45f) : vec4(0);
    // see-through parts (slime jelly, wraith cloth)
    for (size_t i = 0; i < RM->parts.size(); i++) {
      const RigPart& p = RM->parts[i];
      if (p.alpha >= 1 || CM->parts[i]->hidden || !rigPartPosed(*m, (int)i) || !rigPartShown(*m, p)) continue;
      // (glowing see-through parts are drawn full bright: the pumpkin creature's faint face, the ghost's eyes; the ghost fades with data["hw"].fa)
      D.draw(CM->parts[i]->gl, glm::translate(mat4(1), rel) * m->mats[i] * CM->parts[i]->local, p.glow ? VoxelLight{1, 1} : L, tint, p.alpha * (m->T->phase ? hwGet(*m, "fa", 1.f) : 1.f));
    }
    // a charged fuseling (struck by lightning, sim/world_life.h): a shell of crackling blue light round every part, each
    // a little larger than the part, flickering part by part
    if (m->data.is_object() && m->data.value("charged", false) && m->deathTime == 0) {
      glBlendFunc(GL_SRC_ALPHA, GL_ONE);
      const float t = (float)m->age;
      for (size_t i = 0; i < RM->parts.size(); i++) {
        const RigPart& p = RM->parts[i];
        if (CM->parts[i]->hidden || !rigPartPosed(*m, (int)i) || !rigPartShown(*m, p)) continue;
        const vec3 ctr = (p.min + p.max) * 0.5f, ext = glm::max(p.max - p.min, vec3(0.02f));
        const vec3 grow = (ext + vec3(0.09f)) / ext;   // the shell stands ~1.5 px off every face
        const float fl = 0.5f + 0.5f * std::sin(t * 17.f + i * 2.3f) * std::sin(t * 7.3f + i * 0.9f);
        const float a = 0.22f + 0.3f * fl * fl + (std::fmod(t * 3.1f + i * 0.37f, 1.f) < 0.08f ? 0.35f : 0.f);   // now and then a spark runs over it
        mat4 sm = glm::translate(mat4(1), rel) * m->mats[i] * glm::translate(mat4(1), ctr) * glm::scale(mat4(1), grow) * glm::translate(mat4(1), -ctr) * CM->parts[i]->local;
        D.draw(CM->parts[i]->gl, sm, {1, 1}, vec4(0.3f, 0.6f, 1.f, 1.f), a);
      }
      glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }
    // a soft round shadow on the ground under it
    if (!m->T->flyer || m->onGround) {
      float gy = groundBelow(w, ip.pos, 4);
      if (gy > -1e8f) {
        float lift = ip.pos.y - gy, k = clampv(1 - lift / 4, 0.f, 1.f) * (m->deathTime > 0 ? 1 - std::min(1.f, m->deathTime) : 1);
        float r = std::max(0.25f, m->w * (m->baby ? 0.7f : 1.2f) + 0.1f);
        vec3 c = f.cam.rel(glm::dvec3(ip.pos.x, gy + 0.015f, ip.pos.z));
        mat4 sm = glm::scale(glm::translate(mat4(1), c - vec3(r, 0, r)), vec3(2 * r / 16, 0.001f, 2 * r / 16));
        if (k > 0.02f) D.draw(S.disc, sm, {1, 1}, vec4(0, 0, 0, 1), 0.32f * k);
      }
    }
    // the Cinder Golem's warnings: where the slam lands, which way the charge goes
    if (m->type == "cinder_golem" && m->state == "tele" && m->attack.on) {
      float gy = (float)m->groundY(*s.level) + 0.02f;
      vec3 c = f.cam.rel(glm::dvec3(ip.pos.x, gy, ip.pos.z));
      float pr = m->attack.progress;
      if (m->attack.kind == "slam") {
        float R = 4.6f;
        D.draw(S.disc, glm::scale(glm::translate(mat4(1), c - vec3(R, 0, R)), vec3(2 * R / 16, 0.001f, 2 * R / 16)), {1, 1}, vec4(1, 0.25f, 0.1f, 1), 0.25f);
        float r2 = R * pr;
        D.draw(S.disc, glm::scale(glm::translate(mat4(1), c + vec3(0, 0.01f, 0) - vec3(r2, 0, r2)), vec3(2 * r2 / 16 + 1e-4f, 0.001f, 2 * r2 / 16 + 1e-4f)), {1, 1}, vec4(1, 0.25f, 0.1f, 1), 0.45f);
      } else if (m->attack.kind == "charge") {
        mat4 cm = glm::translate(mat4(1), c);
        cm = glm::rotate(cm, m->attack.yaw, vec3(0, 1, 0));
        cm = glm::translate(cm, vec3(-0.7f, 0, -14));
        D.draw(S.square, glm::scale(cm, vec3(1.4f / 16, 0.001f, 14 * pr / 16 + 1e-4f)), {1, 1}, vec4(1, 0.45f, 0.1f, 1), 0.5f);
        D.draw(S.square, glm::scale(cm, vec3(1.4f / 16, 0.001f, 14.f / 16)), {1, 1}, vec4(1, 0.45f, 0.1f, 1), 0.2f);
      }
    }
  }
  glDepthMask(GL_TRUE);
  glDisable(GL_BLEND);
  D.end();
}

// ------------------------------------------------------------------ DQ_ZOO: a line-up for screenshots
void CreatureLayer::zoo(GameSession& s) {
  Level& lv = *s.level;
  Player& p = *s.player;
  World& w = s.world();
  std::string arg = std::getenv("DQ_ZOO");
  std::vector<std::pair<std::string, std::string>> list;   // type, variant
  std::vector<std::string> all;
  for (auto& [k, v] : reg().mobs.items()) all.push_back(k);
  bool page = !arg.empty() && std::all_of(arg.begin(), arg.end(), ::isdigit);
  if (arg == "all") for (auto& k : all) list.push_back({k, ""});
  else if (page) { int n = std::max(1, std::atoi(arg.c_str())); for (size_t i = (n - 1) * 16; i < all.size() && i < (size_t)n * 16; i++) list.push_back({all[i], ""}); }
  else {
    size_t a = 0;
    while (a <= arg.size()) { size_t b = arg.find(',', a); if (b == std::string::npos) b = arg.size(); std::string t = arg.substr(a, b - a);
      size_t c = t.find(':'); if (!t.empty()) list.push_back({t.substr(0, c), c == std::string::npos ? "" : t.substr(c + 1)}); a = b + 1; }
  }
  lv.info.rules["mobSpawning"] = false;
  lv.info.time = 300;
  for (auto& e : lv.entities()) if (!e->isPlayer()) e->removed = true;
  int X = ifloor(p.pos.x), Z = ifloor(p.pos.z), Y = ifloor(p.pos.y) + 2;
  int perRow = 8, rows = ((int)list.size() + perRow - 1) / perRow;
  BlockId grass = reg().blockId("grass"), water = reg().blockId("water"), glass = reg().blockId("glass");
  for (int x = X - 22; x <= X + 22; x++) for (int z = Z - 8 - rows * 6; z <= Z + 4; z++) {
    for (int y = Y; y < Y + 12; y++) w.setBlock(x, y, z, AIR, 0, SetFlags::Urgent);
    w.setBlock(x, Y - 1, z, grass, 0, SetFlags::Urgent);
  }
  for (size_t i = 0; i < list.size(); i++) {
    int row = (int)i / perRow, col = (int)i % perRow, inRow = std::min(perRow, (int)list.size() - row * perRow);
    const CreatureType* T = creatureType(list[i].first);
    if (!T) { DQ_WARN("zoo: no creature '%s'", list[i].first.c_str()); continue; }
    float sp = 5.2f;
    float x = X + 0.5f + (col - (inRow - 1) * 0.5f) * sp, z = Z - 8.5f - row * 6;
    bool swimmer = T->swims && !T->walks;
    if (swimmer) for (int dx = -1; dx <= 1; dx++) for (int dz = -1; dz <= 1; dz++) for (int y = Y - 3; y <= Y - 1; y++)
      w.setBlock(ifloor(x) + dx, y, ifloor(z) + dz, (std::abs(dx) == 1 || std::abs(dz) == 1) && y == Y - 1 ? glass : water, 0, SetFlags::Urgent);
    Creature* m = spawnCreature(lv, p.realm, list[i].first, vec3(x, swimmer ? Y - 2.2f : Y, z));
    if (!m) continue;
    if (!list[i].second.empty()) m->variant = list[i].second;
    m->calm = true; m->kept = true; m->persistent = false;
    m->yaw = PI - 0.45f;
    if (m->T->woolly && i % 2) m->color = "light_blue";
    if (list[i].first == "deer") m->stag = true;
    if (m->T->flyer || m->T->ai == "flyer") { m->noGravity = true; m->pos.y += 1; }
  }
  p.pos = vec3(X + 0.5f, Y + 3.5f, Z + 1.5f); p.prevPos = p.pos; p.vel = vec3(0);
  p.yaw = 0; p.pitch = -0.3f; p.flying = true; p.mode = "creative";
  DQ_LOG("zoo: %zu creatures in %d rows", list.size(), rows);
}

} // namespace dq
