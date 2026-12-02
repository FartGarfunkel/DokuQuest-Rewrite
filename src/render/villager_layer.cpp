// render/villager_layer.cpp — villagers drawn as voxel people, their name tags and marks, your jobs on the HUD, and the
// screens the villages open (see villager_layer.h).
#include "render/rod_tip.h"
#include "render/villager_layer.h"
#include "common/holiday.h"
#include "render/halloween_costumes.h"
#include "render/char_anim.h"
#include "render/char_layer.h"
#include "assets/item_models.h"
#include "render/fp_motion.h"
#include "assets/char_model.h"
#include "assets/skin.h"
#include "client/app.h"
#include "ui/theme.h"
#include "ui/villager_screens.h"
#include "sim/villagers.h"
#include "sim/station_folk.h"
#include "render/folk_look.h"
#include "sim/settlements.h"
#include "ui/world_screens.h"
#include "sim/attack_moves.h"
#include "core/registry.h"
#include <cstdlib>
#include <unordered_map>

namespace dq {
extern float g_storyTrackBottom;
extern float g_minimapBottom;   // ui/hud.cpp   // render/endstory_layer.cpp

using ui::operator*; using ui::operator+; using ui::operator-;

namespace {
float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
mat4 heldMatrix(float tilt, float s, vec2 grip, bool upright) {   // render/char_layer.cpp's, for the hands
  vec3 X, Y;
  if (upright) { X = vec3(0, 0, -s); Y = vec3(0, s * std::cos(tilt), -s * std::sin(tilt)); }
  else {
    float r2 = std::sqrt(0.5f);
    vec3 F(0, std::sin(tilt), -std::cos(tilt)), Bn(0, -std::cos(tilt), -std::sin(tilt));
    X = (F - Bn) * r2 * s; Y = (F + Bn) * r2 * s;
  }
  vec3 Z(s, 0, 0), t = -(grip.x * X + grip.y * Y);
  return mat4(vec4(X, 0), vec4(Y, 0), vec4(Z, 0), vec4(t, 1));
}
// a bow carried level at the side by its grip, the limbs fore and aft, the belly down and the string on top
// (render/char_layer.cpp's: the same arm frame).
// (It fell to TOOL, held like a sword, tip first: the fletcher held his bow backwards.)
mat4 bowHeldMatrix(float s, vec2 grip) {
  const float r2 = std::sqrt(0.5f);
  const vec3 X(0, r2 * s, -r2 * s), Y(0, -r2 * s, -r2 * s), Z(-s, 0, 0), t = -(grip.x * X + grip.y * Y);
  return mat4(vec4(X, 0), vec4(Y, 0), vec4(Z, 0), vec4(t, 1));
}
// a 3D tool built upright (the hammers, a torch: VoxelModel::torch3d) in the fist as a pickaxe is held: out of the fist along
// the handle, a little up, held at its foot. (They fell to the block grip, a third the size and tipped: the smith's hammer
// was a toy in his hand.) The same grip as render/char_layer.cpp heldInHand's.
static mat4 torchGrip(const mat4& fist) {
  mat4 t = glm::scale(fist, vec3(1 / CHAR_PX));
  t = glm::rotate(t, 0.25f - 1.5708f, vec3(1, 0, 0));
  t = glm::scale(t, vec3(0.75f));
  return glm::translate(t, vec3(0, 0.78f, 0));
}
const mat4& heldMat(const std::string& id) {
  static const mat4 TOOL = heldMatrix(0.25f, 0.85f, {-0.34f, -0.24f}, false), ITEM = heldMatrix(0.2f, 0.55f, {0, -0.25f}, true), ROD = heldMatrix(0.75f, 0.85f, {-0.34f, -0.24f}, false);
  static const mat4 BOW = bowHeldMatrix(BOW_SCALE, {-0.235f, 0.235f});   // the fist round the middle of the stave (it was 1.5 px off it)
  if (id == "bow" || id.rfind("bow_pulling", 0) == 0) return BOW;
  return id == "fishing_rod" || id == "fishing_rod_tp" ? ROD : isHandheld(id) ? TOOL : ITEM;
}
// a villager's skin, registered once as "npc:<seed>:<job>" (villagers.js NPC_SKINS)
std::string npcSkinRef(u32 seed, const std::string& job) {
  static std::unordered_map<std::string, bool> made;
  std::string ref = "npc:" + std::to_string(seed) + ":" + job;
  if (!made.count(ref)) {
    SkinImage img; std::vector<u8> px; npcSkinPixels(seed, job, px); npcSkinTouches(seed, job, px);
    if (px.size() == img.px.size()) img.px = px;
    registerSkin(ref, img);
    made[ref] = true;
  }
  return ref;
}
}

class VillagerLayer : public RenderLayer {
public:
  explicit VillagerLayer(GameSession& s) : app(s.app) {
    hScreen = app.events.on("villagerScreen", [this](const json& a) {
      GameSession* s2 = app.session.get();
      if (!s2 || !s2->player || !a.is_array() || a.size() < 3 || a[0] != s2->player->name) return true;
      std::string id = a[1].get<std::string>(); const json& args = a[2];
      if (id == "close") { if (Screen* t = app.topScreen(); t && std::string(t->id()) == "npc-talk") app.popScreen(); return true; }
      if (app.topScreen()) {   // already in a menu: a word instead (villagers.js: not in play mode)
        if (id == "talk" && args.value("confront", false)) if (Entity* e = s2->level->entity(args.value("npc", 0u))) if (const json* N = npcOf(*e))
          s2->level->fx->message(s2->player->id, N->value("n", std::string("A guard")) + " the guard: \"Hey! I saw that. Watch yourself.\"", "warn");
        return true;
      }
      if (id == "talk") app.pushScreen(makeVillagerTalkScreen(args.value("npc", 0u), args.value("confront", false), args.value("victim", std::string())));
      else if (id == "board") app.pushScreen(makeQuestBoardScreen(ivec3(args.value("x", 0), args.value("y", 0), args.value("z", 0))));
      return true;
    });
  }
  ~VillagerLayer() override { app.events.off(hScreen); }
  const char* name() const override { return "villagers"; }
  int order() const override { return 205; }

  void update(GameSession& s, double dt) override {
    time += dt;
    devSwitches(s);
    // the head turns to whoever is looking (smoothed, villagers.js this.hy)
    Player* me = s.player;
    for (auto& up : s.level->entities()) {
      auto* c = dynamic_cast<Creature*>(up.get());
      if (!c || c->removed || !c->T->npc || !me) continue;
      Look& L = looks[c->id];
      const json* N = npcOf(*c);
      bool sleep = N && (N->value("p", 0) & NP_SLEEP), bow = N && (N->value("p", 0) & NP_BOW);
      float want = 0, pitch = 0;
      if (bow) pitch = 0.6f;   // bowed before the chapel's banners
      else if (!sleep) {
        float lx = me->pos.x - c->pos.x, lz = me->pos.z - c->pos.z, ly = me->pos.y + 1.5f - (c->pos.y + 1.6f), d = std::hypot(lx, lz);
        if (d < 8) { want = clampf(wrapAngle(std::atan2(-lx, -lz) - c->yaw), -1.1f, 1.1f); pitch = clampf(-std::atan2(ly, d), -0.5f, 0.5f); }
      }
      L.hy += (want - L.hy) * std::min(1.f, (float)dt * 9); L.pitch = pitch; L.seen = frameNo;
    }
    if (++frameNo % 600 == 0) for (auto it = looks.begin(); it != looks.end();) { if (frameNo - it->second.seen > 300) it = looks.erase(it); else ++it; }
  }

  void drawOpaque(GameSession& s, const FrameCtx& f) override {
    if (!s.player) return;
    float a = clampv((float)(s.tickAcc / TICK_DT), 0.f, 1.f);
    bool begun = false;
    VoxelRenderer& VR = voxelRenderer();
    const TileSet& ts = s.app.tiles;
    World& w = s.world();
    for (auto& up : s.level->entities()) {
      auto* c = dynamic_cast<Creature*>(up.get());
      if (!c || c->removed || !c->T->npc || c->realm != s.player->realm) continue;
      const json* N = npcOf(*c);
      vec3 pos = glm::mix(c->prevPos, c->pos, a);
      vec3 rel = f.cam.rel(glm::dvec3(pos));
      if (glm::dot(rel, rel) > 128.f * 128.f || !f.cam.frustum.sphere(rel + vec3(0, 1, 0), 1.8f)) continue;
      if (!begun) { VR.begin(f, f.cam.viewProj); begun = true; }
      u32 seed = N ? N->value("s", 0u) : 0; std::string job = N ? N->value("j", std::string("none")) : "none";
      const json* FK = folkOf(*c);   // (a station's people: render/folk_look.cpp)
      if (FK) seed = FK->value("s", 0u);
      auto spec = resolveCharacter(FK ? folkSkinRef(*FK) : npcSkinRef(seed, job));
      const CharModel& M = charModel(*spec);
      const int P = N ? N->value("p", 0) : FK ? (FK->value("p", 0) | (FK->value("sit", false) ? (int)NP_SIT : 0)) : 0;   // (a settlement's folk: their pose, sim/settlements.h)
      const bool sleep = P & NP_SLEEP, sit = P & NP_SIT;
      u8 l = w.getLight(ifloor(pos.x), ifloor(pos.y + 1), ifloor(pos.z));
      VoxelLight light{(l >> 4) / 15.f, (l & 15) / 15.f};
      vec4 tint = c->hurtTime > 0 ? vec4(1, 0.15f, 0.1f, 0.4f) : vec4(0);
      Look& L = looks[c->id];
      CharPose ps;
      ps.yaw = c->prevYaw + wrapAngle(c->yaw - c->prevYaw) * a;
      ps.headPitch = sleep ? 0 : L.pitch; ps.headYaw = sleep ? 0 : L.hy;
      ps.walk = c->walk * 1.4f; ps.walkAmt = std::min(1.f, c->walkAmt);
      ps.swing = c->swingT > 0 ? 1 - c->swingT / 0.3f : 0;
      if (c->atkMove && c->atkMove < MV_COUNT && c->atkT < attackMove(c->atkMove).len) {
        ps.atkMove = c->atkMove; ps.atkT = c->atkT; ps.swing = 0;
        ps.headPitch = c->atkPitch; ps.hasBodyYaw = true; ps.bodyYaw = c->atkYaw;
      }
      ps.sit = sit; ps.sleep = sleep; ps.time = (float)time + (float)(seed % 50);
      ps.deathT = c->deathTime > 0 ? std::min(1.f, c->deathTime * 2) : 0;
      ps.wave = P & NP_WAVE ? 1.f : 0.f; ps.talk = P & NP_TALK; ps.fold = P & NP_FOLD; ps.read = P & NP_READ;
      const json* WK = N ? N : FK;
      if (WK && WK->contains("wk") && (*WK)["wk"].is_string()) {   // at the trade's work: the body acts it (render/char_anim.cpp charWorkAngles)
        ps.work = charWorkOf((*WK)["wk"].get<std::string>());
        ps.workU = ps.swing > 0 ? ps.swing : 1.f; ps.swing = 0;
      }
      {   // standing about with nothing to do: the same idles as the players' (a look round, a stretch, a scratch...)
        const float dtv = L.lastT < 0 ? 0.f : (float)std::min(0.1, time - L.lastT); L.lastT = time;
        const bool still = c->walkAmt < 0.05f && !sit && !sleep && !(P & (NP_WAVE | NP_TALK | NP_READ)) && c->onGround;
        L.idleT = still ? L.idleT + dtv : 0;
        ps.idleT = L.idleT; ps.seed = seed;
      }
      std::string held = c->heldItem;
      if (sleep || ((P & NP_READ) && job != "librarian")) held.clear();
      else if (sit && N && N->contains("sh") && reg().item(N->value("sh", std::string()))) held = N->value("sh", std::string());
      ps.held = !held.empty(); ps.bowArm = held == "bow"; ps.armed = ps.held;
      std::string heldModel;   // (supper: the food bitten down as they eat; a bite every few seconds, the hand to the mouth)
      if ((P & NP_EAT) && !held.empty()) {
        const float cyc = std::fmod(ps.time * 0.27f + (float)(seed % 7) * 0.13f, 1.f);
        ps.eat = cyc < 0.3f ? 1.f - cyc / 0.3f : 0.f;
        ps.drink = isDrinkItem(held);
        if (!ps.drink) heldModel = eatModelKey(held, std::fmod(ps.time * 0.03f + (float)(seed % 5) * 0.2f, 0.85f));
      }
      mat4 base = glm::translate(mat4(1), rel);
      if (c->baby) base = glm::scale(base, vec3(0.62f));   // (a child of the village: sim/villager_family.cpp)
      if (sit) base = glm::translate(base, vec3(0, -0.45f, 0));
      if (sleep) base = glm::translate(base, vec3(0, -0.2f, 0));
      CharRig R;
      charRig(M, ps, base, R, false, false);
      if (ps.work == CW_HAMMER && N && N->contains("wa") && (*N)["wa"].is_array() && (*N)["wa"].size() == 3) {   // the iron on the anvil, glowing
        const ivec3 an((*N)["wa"][0].get<int>(), (*N)["wa"][1].get<int>(), (*N)["wa"][2].get<int>());
        if (reg().block(w.getBlock(an.x, an.y, an.z)).key.find("anvil") != std::string::npos) {
          const VoxelModel& ing = itemModel("iron_ingot");
          if (ing.ready()) {
            mat4 m = glm::translate(mat4(1), f.cam.rel(glm::dvec3(an.x + 0.5, an.y + 1.0, an.z + 0.5)));
            m = glm::rotate(m, ps.yaw + 0.4f, vec3(0, 1, 0)); m = glm::rotate(m, -PI / 2, vec3(1, 0, 0)); m = glm::scale(m, vec3(0.32f));
            const float g = 0.75f + 0.25f * std::sin((float)time * 3.f + c->id);
            VR.draw(ing.gl, m * ing.matrix(), VoxelLight{1, 1}, vec4(1.f, 0.42f * g, 0.08f, 0.62f));   // (white-hot to orange)
          }
        }
      }
      // guards in iron: the 3D outer layer goes under the armour
      std::string AR[4];
      if ((N || FK) && c->data.contains("npcArmor") && c->data["npcArmor"].is_array()) for (int i = 0; i < 4 && i < (int)c->data["npcArmor"].size(); i++) if (c->data["npcArmor"][i].is_string()) AR[i] = c->data["npcArmor"][i];
      // Halloween: who dresses up is a hash of the id (stable, nothing stored): ~30% a carved pumpkin or jack-o'-lantern, and of the
      // rest about half a costume (render/halloween_costumes.h); the ghost sheet covers the arms and the body
      u32 hh = 0; bool hwPumpkin = false; Costume hwCos = Costume::None;
      if (halloween()) {
        hh = c->id * 2654435761u; hh ^= hh >> 15; hh *= 2246822519u; hh ^= hh >> 13;
        hwPumpkin = AR[0].empty() && hh % 100 < 30;
        if (AR[0].empty() && AR[1].empty()) hwCos = villagerCostume(hh, hwPumpkin);
      }
      const bool sheet = hwCos == Costume::GhostSheet;
      bool hid[CP_COUNT] = {};
      hid[CP_HEAD] = !AR[0].empty();
      for (int i : {CP_BODY, CP_ARMR_U, CP_ARMR_D, CP_ARML_U, CP_ARML_D}) hid[i] = !AR[1].empty();
      hid[CP_LEGR_U] = hid[CP_LEGL_U] = !AR[2].empty();
      hid[CP_LEGR_D] = hid[CP_LEGL_D] = !AR[2].empty() || !AR[3].empty();
      for (int i = 0; i < CP_COUNT; i++) {
        if (sheet && i >= CP_BODY && i <= CP_ARML_D) continue;
        mat4 m = R.part[i] * R.scale[i];
        if (M.base[i].ready()) VR.draw(M.base[i].gl, m * M.base[i].local(), light, tint);
        if (!hid[i] && M.ovl[i].ready()) VR.draw(M.ovl[i].gl, m * M.ovl[i].local(), light, tint);
        if (i == CP_HEAD) drawCharFace(M, ps, m, light, tint);   // the blink, and the mouth while they talk
      }
      static const std::map<std::string, int> PART = {{"head", CP_HEAD}, {"body", CP_BODY}, {"armR_u", CP_ARMR_U}, {"armR_d", CP_ARMR_D}, {"armL_u", CP_ARML_U},
                                                      {"armL_d", CP_ARML_D}, {"legR_u", CP_LEGR_U}, {"legR_d", CP_LEGR_D}, {"legL_u", CP_LEGL_U}, {"legL_d", CP_LEGL_D}};
      for (int slot = 0; slot < 4; slot++) {
        if (AR[slot].empty() || !reg().item(AR[slot])) continue;
        const ArmorSet& A = armorMeshes(AR[slot], "", slot, M.slim, false, ts, armourFitOf(M));
        for (auto& [pn, list] : A.byPart) { auto it = PART.find(pn); if (it == PART.end()) continue; mat4 m = R.part[it->second] * R.scale[it->second]; for (const CharMesh* cm : list) VR.draw(cm->gl, m * cm->local(), light, tint); }
      }
      if (halloween()) {
        if (hwPumpkin) {
          const std::string hat = (hh >> 8) % 5 < 2 ? "jack_o_lantern" : "carved_pumpkin";
          const VoxelModel& hm = itemModel(hat);
          if (hm.ready()) VR.draw(hm.gl, glm::scale(glm::rotate(glm::translate(R.part[CP_HEAD], vec3(0, 4.8f, 0)), PI, vec3(0, 1, 0)), vec3(10.4f)) * hm.matrix(), hat == "jack_o_lantern" ? VoxelLight{1, 1} : light, tint);
        }
        const mat4 headM = R.part[CP_HEAD] * R.scale[CP_HEAD];
        auto piece = [&](int pc, const mat4& m) { const CharMesh& cm = hwPiece(pc); if (cm.ready()) VR.draw(cm.gl, m * cm.local(), light, tint); };
        switch (hwCos) {
          case Costume::WitchHat: piece(HW_WITCH_HAT, headM); break;
          case Costume::SkullPaint: piece(HW_SKULL_FACE, headM); break;
          case Costume::GhostSheet: piece(HW_SHEET_HEAD, headM); piece(HW_SHEET_BODY, R.body); held.clear(); break;
          case Costume::Vampire: piece(HW_COLLAR, headM); break;
          default: break;
        }
        // many more wear a black, orange or purple cape; the vampire always has the dark one
        const bool cape = hwCos == Costume::Vampire || (hwCos == Costume::None && (hh >> 12) % 100 < 45);
        if (!sleep && cape) {
          static const char* CAPES[3] = {"black_cape", "orange_cape", "purple_cape"};
          if (const CharMesh* cm = capeMesh(hwCos == Costume::Vampire ? "black_cape" : CAPES[(hh >> 20) % 3], 0, ts)) {
            mat4 m = glm::rotate(glm::translate(R.body, vec3(0, 12, 2.1f)), -0.12f - 0.5f * ps.walkAmt, vec3(1, 0, 0));
            VR.draw(cm->gl, m * cm->local(), light, tint);
          }
        }
      }
      if (christmas()) {   // December: red winter caps and striped scarves (render/halloween_costumes.h)
        u32 wh = c->id * 2654435761u; wh ^= wh >> 15; wh *= 2246822519u; wh ^= wh >> 13;
        const int wear = villagerWinterWear(wh);
        auto piece = [&](int pc, const mat4& m) { const CharMesh& cm = hwPiece(pc); if (cm.ready()) VR.draw(cm.gl, m * cm.local(), light, tint); };
        if ((wear & 1) && AR[0].empty()) piece(HW_WINTER_CAP, R.part[CP_HEAD] * R.scale[CP_HEAD]);
        if ((wear & 2) && AR[1].empty()) piece(HW_SCARF, R.body);
      }
      if (!held.empty()) {
        std::string id = held == "fishing_rod" ? "fishing_rod_tp" : held;
        const VoxelModel& im = itemModel(heldModel.empty() ? id : heldModel);
        if (im.ready()) {
          mat4 hm = glm::translate(gripTurn(R.part[CP_ARMR_D], R.toolR), vec3(0, -6, -1));
          if (im.torch3d) hm = torchGrip(hm);   // (the smith's hammer, a torch: as the players' bodies hold them, render/char_layer.cpp)
          else if (im.kind == VoxelModel::Block) { hm = glm::translate(hm, vec3(0, 0, -1.5f)); hm = glm::scale(hm, vec3(1 / CHAR_PX)); hm = glm::rotate(hm, -0.3f, vec3(1, 0, 0)); hm = glm::scale(hm, vec3(0.375f)); }
          else hm = glm::scale(hm, vec3(1 / CHAR_PX)) * heldMat(id);
          VR.draw(im.gl, hm * im.matrix(), light, tint);
          if (held == "fishing_rod") setRodTip(c->id, f.cam.origin + glm::dvec3(hm * vec4(0.47f, 0.47f, 0, 1)), f.time);   // its float hangs from here (render/content_layers.cpp)
        }
      }
      // supper's plate on the table in front of them (sim/villager_ai.cpp "meal": the table, the dish): a bowl lying on the
      // tabletop, the dish in it, toward their seat
      if (N && N->contains("meal") && (*N)["meal"].is_array() && (*N)["meal"].size() == 4) {
        const json& ml = (*N)["meal"];
        const vec3 tc = vec3(ml[0].get<int>() + 0.5f, ml[1].get<int>() + 1.0f, ml[2].get<int>() + 0.5f);
        vec3 toward = pos - tc; toward.y = 0; const float tl = glm::length(toward);
        const vec3 at = tc + (tl > 1e-3f ? toward / tl * 0.27f : vec3(0)) + vec3(0, 0.01f, 0);
        const vec3 prel = f.cam.rel(glm::dvec3(at));
        const std::string dish = ml[3].is_string() ? ml[3].get<std::string>() : std::string();
        const VoxelModel& bowl = itemModel("bowl");
        if (bowl.ready()) {
          mat4 bm = glm::translate(mat4(1), prel); bm = glm::rotate(bm, -PI / 2, vec3(1, 0, 0)); bm = glm::scale(bm, vec3(0.42f));
          VR.draw(bowl.gl, bm * bowl.matrix(), light, vec4(0));
        }
        if (!dish.empty() && reg().item(dish) && dish != "mushroom_stew" && dish != "beetroot_soup") {   // (a stew is its bowl)
          const VoxelModel& dm = itemModel(dish);
          if (dm.ready()) {
            mat4 dmm = glm::translate(mat4(1), prel + vec3(0, 0.05f, 0)); dmm = glm::rotate(dmm, ps.yaw, vec3(0, 1, 0));
            dmm = glm::rotate(dmm, -PI / 2, vec3(1, 0, 0)); dmm = glm::scale(dmm, vec3(0.3f));
            VR.draw(dm.gl, dmm * dm.matrix(), light, vec4(0));
          }
        }
      }
      // the other hand: the work held on the anvil (sim/villager_ai.cpp npcTaskWork "off")
      if (!c->offItem.empty() && !sleep && !sit) {
        const VoxelModel& im = itemModel(c->offItem);
        if (im.ready()) {
          mat4 hm = glm::translate(R.part[CP_ARML_D], vec3(0, -6, -1));
          hm = im.torch3d ? torchGrip(hm) : glm::scale(hm, vec3(1 / CHAR_PX)) * heldMat(c->offItem);
          VR.draw(im.gl, hm * im.matrix(), light, tint);
        }
      }
    }
    // towns3.js: the town gates (shut = the barrier blocks are there): a portcullis of iron bars in a stone wall, timber
    // doors banded with iron in a palisade. Each gate eases between shut and open (about a second): the portcullis
    // slides up into the wall, the two timber leaves swing in on their hinges, so a gate never pops in or out.
    static const BlockId bar = reg().blockId("gate_barrier");
    if (bar && s.player->realm == REALM_MAIN) {
      static std::unordered_map<i64, float> openK;   // per gate: 0 shut .. 1 open
      static double lastT = f.time;
      float gdt = (float)std::clamp(f.time - lastT, 0.0, 0.1); lastT = f.time;
      const VoxelModel& iron = itemModel("iron_block"); const VoxelModel& wood = itemModel("spruce_planks"); const VoxelModel& log = itemModel("spruce_log");
      for (auto& v : villagesNear(*s.level, (float)f.cam.pos.x, (float)f.cam.pos.z, 96)) for (const VGate& G : v->gates) {
        bool shut = false;
        for (const ivec3& c : G.cells) if (w.getBlock(c.x, c.y, c.z) == bar) { shut = true; break; }
        i64 gk = ((i64)ifloor(G.center.x) << 32) ^ (i64)(u32)ifloor(G.center.z);
        auto it = openK.find(gk);
        if (it == openK.end()) it = openK.emplace(gk, shut ? 0.f : 1.f).first;   // first seen: as it stands
        float& k = it->second;
        k = std::clamp(k + (shut ? -gdt : gdt) * 1.1f, 0.f, 1.f);
        float ease = k * k * (3 - 2 * k);
        vec3 rc = f.cam.rel(glm::dvec3(G.center));
        if (glm::dot(rc, rc) > 160.f * 160.f || !f.cam.frustum.sphere(rc + vec3(0, 2.5f, 0), G.span + 3.f)) continue;
        if (G.stone && ease >= 0.999f) continue;   // a portcullis fully up is inside the wall
        const bool along = G.d == 0 || G.d == 2;   // the wall runs east-west here: the gate is thin in z
        int hgt = 0; for (const ivec3& c : G.cells) hgt = std::max(hgt, c.y - G.h0 + 1);
        for (const ivec3& c : G.cells) {
          if (!begun) { VR.begin(f, f.cam.viewProj); begun = true; }
          u8 l = w.getLight(c.x + G.inX, c.y, c.z + G.inZ);
          VoxelLight light{(l >> 4) / 15.f, (l & 15) / 15.f};
          vec3 cc = f.cam.rel(glm::dvec3(c) + glm::dvec3(0.5));
          int s2 = along ? c.x - G.cx : c.z - G.cz;
          mat4 place = glm::translate(mat4(1), cc);
          if (G.stone) place = glm::translate(mat4(1), cc + vec3(0, ease * hgt, 0));   // the portcullis rises
          else {
            // a leaf: the cells left of the middle (and the middle) swing on the left hinge, the rest on the right. The
            // outermost column (the posts) swings with its leaf too: it stood on alone in the open gateway, a ghost panel.
            float side = s2 <= 0 ? -1.f : 1.f;
            float hingeOff = side * (G.hw + 1.5f) - (float)s2;   // from this cell's centre to its hinge, across
            vec3 across = along ? vec3(1, 0, 0) : vec3(0, 0, 1), in(G.inX, 0, G.inZ);
            vec3 hinge = cc + across * hingeOff;
            float ang = ease * 1.75f * side * ((across.x * in.z - across.z * in.x) >= 0 ? 1.f : -1.f);   // swing in, towards the village
            place = glm::translate(glm::rotate(glm::translate(mat4(1), hinge), ang, vec3(0, 1, 0)), cc - hinge);
          }
          auto box = [&](const VoxelModel& m, vec3 off, vec3 size) {   // a unit block model scaled to a box (across, up, through)
            if (!m.ready()) return;
            vec3 o = along ? off : vec3(off.z, off.y, off.x), sz = along ? size : vec3(size.z, size.y, size.x);
            VR.draw(m.gl, glm::scale(glm::translate(place, o), sz) * m.matrix(), light);
          };
          if (G.stone) {
            for (float x : {-0.25f, 0.25f}) box(iron, vec3(x, 0, 0), vec3(0.14f, 1, 0.14f));
            if ((c.y - G.h0) % 2 == 0) box(iron, vec3(0, 0.1f, 0), vec3(1, 0.12f, 0.18f));
          } else {
            box(wood, vec3(0), vec3(1, 1, 0.24f));
            if (c.y - G.h0 == 1 || c.y - G.h0 == 3 || c.y - G.h0 == 5) box(iron, vec3(0, -0.1f, 0), vec3(1, 0.18f, 0.34f));
            if (std::abs(s2) == G.hw + 1 || s2 == 0) box(log, vec3(0), vec3(0.3f, 1, 0.32f));
          }
        }
      }
    }
    if (begun) VR.end();
  }

  void drawHud(GameSession& s) override {
    if (!s.player || s.hudHidden) return;
    Player& me = *s.player; Level& lv = *s.level;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const float W = (float)s.app.width, H = (float)s.app.height, z = ui::Z();
    Camera& cam = s.frame.cam;
    auto project = [&](vec3 wp, ImVec2& out) {
      vec4 c = cam.viewProj * vec4(cam.rel(glm::dvec3(wp)), 1);
      if (c.w <= 0.1f) return false;
      out = ImVec2((c.x / c.w * 0.5f + 0.5f) * W, (1 - (c.y / c.w * 0.5f + 0.5f)) * H); return true;
    };
    // marks are worked out once a second (a ! is today's errand, a ? one you can hand in)
    if ((markT -= ImGui::GetIO().DeltaTime) <= 0) {
      markT = 1; marks.clear();
      json& S = npcStats(me);
      for (auto& up : lv.entities()) {
        auto* c = dynamic_cast<Creature*>(up.get()); const json* N = c ? npcOf(*c) : nullptr;
        if (!N || !c->T->npc || c->removed || std::hypot(c->pos.x - me.pos.x, c->pos.z - me.pos.z) > 26) continue;
        int i = N->value("i", 0); if (i >= 100) continue;
        VillageRef v = villageById(lv, N->value("v", std::string())); if (!v) continue;
        json* mine = nullptr; for (auto& q : S["quests"]) if (q.value("vid", "") == v->id && q.value("giver", -9) == i) mine = &q;
        if (mine) { if (questReady(lv, me, *mine)) marks[c->id] = '?'; }
        else { json q = npcQuestFor(lv, *v, i); if (q.is_object() && !S["qdone"].contains(q.value("id", ""))) marks[c->id] = '!'; }
      }
    }
    // names over their heads up close, and ! or ? over anyone with work for you
    for (auto& up : lv.entities()) {
      auto* c = dynamic_cast<Creature*>(up.get()); const json* N = c ? npcOf(*c) : nullptr;
      if (!N || !c->T->npc || c->removed || !c->alive() || c->realm != me.realm || (N->value("p", 0) & NP_SLEEP)) continue;
      float d = std::hypot(c->pos.x - (float)cam.pos.x, c->pos.z - (float)cam.pos.z);
      auto mk = marks.find(c->id); char mark = mk == marks.end() ? 0 : mk->second;
      // what they're saying (sim/villager_social.cpp): a bubble over the speaker, for as long as the line takes
      std::string saying;
      if (N->contains("say") && (*N)["say"].is_object()) {
        const json& b = (*N)["say"];
        Bubble& B = bubbles[c->id];
        const int k = b.value("k", 0);
        if (k != B.k) { B.k = k; B.at = time; }
        if (time - B.at < b.value("d", 3.0)) saying = b.value("t", std::string());
      } else bubbles.erase(c->id);   // (the talk is over: its next first line is new)
      if (d > 24 || (d > 8 && !mark && (saying.empty() || d > 16))) continue;
      ImVec2 sp; if (!project(c->pos + vec3(0, c->baby ? 1.4f : 2.15f, 0), sp)) continue;
      float y = sp.y;
      if (!saying.empty()) {
        const float wrap = 230 * z;
        const ImVec2 ts = ui::textSize(ui::F_MID, saying.c_str(), wrap);
        const float pad = 7 * z, by = y - (d <= 8 ? 50 * z : 4 * z) - ts.y - pad * 2 - 10 * z;
        const ImVec2 b0(sp.x - ts.x / 2 - pad, by), b1(sp.x + ts.x / 2 + pad, by + ts.y + pad * 2);
        const float fade = std::min(1.f, (float)(16 - d) / 4);
        const ImU32 fill = IM_COL32(250, 246, 236, (int)(235 * fade)), edge = IM_COL32(60, 45, 30, (int)(220 * fade));
        dl->AddRectFilled(b0, b1, fill, 8 * z);
        dl->AddRect(b0, b1, edge, 8 * z, 0, 1.5f * z);
        const ImVec2 t0(sp.x - 7 * z, b1.y - 1), t1(sp.x + 7 * z, b1.y - 1), t2(sp.x, b1.y + 9 * z);
        dl->AddTriangleFilled(t0, t1, t2, fill);
        dl->AddLine(t0, t2, edge, 1.5f * z); dl->AddLine(t1, t2, edge, 1.5f * z);
        ui::text(dl, ui::F_MID, ImVec2(b0.x + pad, b0.y + pad), IM_COL32(40, 30, 20, (int)(255 * fade)), saying.c_str(), wrap);
      }
      if (d <= 8) {
        std::string nm = N->value("n", std::string()), jt = jobTitle(N->value("j", std::string("none")));
        ImVec2 t2 = ui::textSize(ui::F_SMALL, jt.c_str()), t1 = ui::textSize(ui::F_MID, nm.c_str());
        y -= t2.y; ui::textShadow(dl, ui::F_SMALL, ImVec2(sp.x - t2.x / 2, y), ui::col::gold, jt.c_str(), ImVec2(1, 1) * z, ui::col::black);
        y -= t1.y + 2 * z;
        dl->AddRectFilled(ImVec2(sp.x - t1.x / 2 - 6 * z, y), ImVec2(sp.x + t1.x / 2 + 6 * z, y + t1.y), IM_COL32(0, 0, 0, 107), 2 * z);
        ui::textShadow(dl, ui::F_MID, ImVec2(sp.x - t1.x / 2, y), ui::col::white, nm.c_str(), ImVec2(1, 1) * z, ui::col::black);
      }
      if (mark) {
        char m[2] = {mark, 0};
        float bob = std::sin((float)time * 5.2f) * 2 * z;
        ImVec2 ts = ui::textSize(ui::F_DISP, m);
        ui::textOutline(dl, ui::F_DISP, ImVec2(sp.x - ts.x / 2, y - ts.y + bob), mark == '?' ? ui::col::rgb(0x9ff07a) : ui::col::rgb(0xffd84a), m, 1 * z, ui::col::rgb(0x3a2a00));
      }
    }
    drawSettlers(s, dl, project);
    // your jobs, top right (.quest-track)
    json& S = npcStats(me);
    float x1 = W - 10 * z, y0 = std::max({120 * z, g_storyTrackBottom, g_minimapBottom}), maxW = 260 * z;   // under the story line when it shows
    int n = 0;
    for (auto& q : S["quests"]) {
      if (n++ >= 5) break;
      int need = q.value("need", 1), have = std::min(need, questHave(lv, me, q));
      bool done = have >= need;
      std::string title = ui::ellipsize(ui::F_MID, q.value("title", std::string()), maxW - 70 * z), cnt = std::to_string(have) + "/" + std::to_string(need) + (done ? " \xE2\x9C\x93" : "");
      ImVec2 tt = ui::textSize(ui::F_MID, title.c_str()), tc = ui::textSize(ui::F_BIG, cnt.c_str());
      float w = std::min(maxW, tt.x + tc.x + 26 * z), h = std::max(tt.y, tc.y) + 6 * z;
      ImVec2 a0(x1 - w, y0);
      dl->AddRectFilled(a0, ImVec2(x1, y0 + h), IM_COL32(10, 15, 13, 158));
      dl->AddRectFilled(a0, ImVec2(a0.x + 3 * z, y0 + h), done ? ui::col::xp : ui::col::gold);
      ui::text(dl, ui::F_MID, ImVec2(a0.x + 11 * z, y0 + 3 * z), ui::col::rgb(0xfff3d6), title.c_str());
      ui::text(dl, ui::F_BIG, ImVec2(x1 - tc.x - 8 * z, y0 + 3 * z + (tt.y - tc.y) / 2), done ? ui::col::xp : ui::col::muted, cnt.c_str());
      y0 += h + 3 * z;
    }
    if (me.data.is_object() && me.data.contains("settle") && me.data["settle"].contains("q") && me.data["settle"]["q"].is_object())   // (the settlements' jobs)
      for (auto& [qid, q] : me.data["settle"]["q"].items()) {
        if (n++ >= 6) break;
        const bool done = settleQuestReady(lv, me, q);
        const std::string title = ui::ellipsize(ui::F_MID, settleQuestStatus(lv, me, q), maxW - 26 * z);
        const ImVec2 tt = ui::textSize(ui::F_MID, title.c_str());
        const float w = std::min(maxW, tt.x + 20 * z), h = tt.y + 6 * z;
        const ImVec2 a0(x1 - w, y0);
        dl->AddRectFilled(a0, ImVec2(x1, y0 + h), IM_COL32(10, 15, 13, 158));
        dl->AddRectFilled(a0, ImVec2(a0.x + 3 * z, y0 + h), done ? ui::col::xp : ui::col::gold);
        ui::text(dl, ui::F_MID, ImVec2(a0.x + 11 * z, y0 + 3 * z), done ? ui::col::xp : ui::col::rgb(0xfff3d6), title.c_str());
        y0 += h + 3 * z;
      }
  }

private:
  // a settlement's folk (sim/settlements.h): their name and trade over their heads up close, a ! over anyone with work for
  // you today and a ? over anyone you can hand a job in to, their word in a bubble when you come up to them (not while
  // their sheet is up); your settlement jobs under the others, top right
  std::unordered_map<u32, char> smarks; float smarkT = 0;
  template <class Proj> void drawSettlers(GameSession& s, ImDrawList* dl, Proj project) {
    Player& me = *s.player; Level& lv = *s.level;
    const float z = ui::Z();
    Camera& cam = s.frame.cam;
    if ((smarkT -= ImGui::GetIO().DeltaTime) <= 0) {
      smarkT = 1; smarks.clear();
      for (auto& up : lv.entities()) {
        auto* c = dynamic_cast<Creature*>(up.get()); const json* F = c ? settlerOf(*c) : nullptr;
        if (!F || c->removed || std::hypot(c->pos.x - me.pos.x, c->pos.z - me.pos.z) > 26) continue;
        const SettleRef R = settlementOf(*c);
        if (!R.plan) continue;
        const int fi = F->value("i", -1);
        const auto mine = settleQuestsFrom(me, R.plan->id, fi);
        bool ready = false;
        if (me.data.is_object() && me.data.contains("settle")) for (const std::string& q : mine) if (me.data["settle"]["q"].contains(q) && settleQuestReady(lv, me, me.data["settle"]["q"][q])) ready = true;
        for (const ItemStack& st : me.inv) if (!st.empty() && st.id == "settle_parcel" && st.tag.is_object() && st.tag.value("to", std::string()) == R.plan->id && st.tag.value("toFolk", -1) == fi) ready = true;
        if (ready) smarks[c->id] = '?';
        else if (mine.empty() && !settleOffer(lv, me, *R.plan, fi, c->realm).is_null()) smarks[c->id] = '!';
      }
    }
    const bool talking = worldScreenEngaged();
    for (auto& up : lv.entities()) {
      auto* c = dynamic_cast<Creature*>(up.get()); const json* F = c ? settlerOf(*c) : nullptr;
      if (!F || c->removed || !c->alive() || c->realm != me.realm || (F->value("p", 0) & NP_SLEEP)) continue;
      const float d = std::hypot(c->pos.x - (float)cam.pos.x, c->pos.z - (float)cam.pos.z);
      auto mk = smarks.find(c->id); const char mark = mk == smarks.end() ? 0 : mk->second;
      if (d > 24 || (d > 8 && !mark)) continue;
      ImVec2 sp; if (!project(c->pos + vec3(0, 2.15f, 0), sp)) continue;
      float y = sp.y;
      if (d < 4.5f && !talking) {   // their word as you come up
        const std::string saying = settleLine(lv, *c, 0);
        const float wrap = 230 * z;
        const ImVec2 ts = ui::textSize(ui::F_MID, saying.c_str(), wrap);
        const float pad = 7 * z, by = y - 50 * z - ts.y - pad * 2 - 10 * z;
        const ImVec2 b0(sp.x - ts.x / 2 - pad, by), b1(sp.x + ts.x / 2 + pad, by + ts.y + pad * 2);
        const ImU32 fill = IM_COL32(250, 246, 236, 235), edge = IM_COL32(60, 45, 30, 220);
        dl->AddRectFilled(b0, b1, fill, 8 * z);
        dl->AddRect(b0, b1, edge, 8 * z, 0, 1.5f * z);
        const ImVec2 t0(sp.x - 7 * z, b1.y - 1), t1(sp.x + 7 * z, b1.y - 1), t2(sp.x, b1.y + 9 * z);
        dl->AddTriangleFilled(t0, t1, t2, fill);
        dl->AddLine(t0, t2, edge, 1.5f * z); dl->AddLine(t1, t2, edge, 1.5f * z);
        ui::text(dl, ui::F_MID, ImVec2(b0.x + pad, b0.y + pad), IM_COL32(40, 30, 20, 255), saying.c_str(), wrap);
      }
      if (d <= 8) {
        const std::string nm = F->value("n", std::string()), jt = settleRoleTitle(F->value("k", std::string("settle_folk")).substr(7));
        const ImVec2 t2 = ui::textSize(ui::F_SMALL, jt.c_str()), t1 = ui::textSize(ui::F_MID, nm.c_str());
        if (!jt.empty()) { y -= t2.y; ui::textShadow(dl, ui::F_SMALL, ImVec2(sp.x - t2.x / 2, y), ui::col::gold, jt.c_str(), ImVec2(1, 1) * z, ui::col::black); }
        y -= t1.y + 2 * z;
        dl->AddRectFilled(ImVec2(sp.x - t1.x / 2 - 6 * z, y), ImVec2(sp.x + t1.x / 2 + 6 * z, y + t1.y), IM_COL32(0, 0, 0, 107), 2 * z);
        ui::textShadow(dl, ui::F_MID, ImVec2(sp.x - t1.x / 2, y), ui::col::white, nm.c_str(), ImVec2(1, 1) * z, ui::col::black);
      }
      if (mark) {
        char m[2] = {mark, 0};
        const float bob = std::sin((float)time * 5.2f) * 2 * z;
        const ImVec2 ts = ui::textSize(ui::F_DISP, m);
        ui::textOutline(dl, ui::F_DISP, ImVec2(sp.x - ts.x / 2, y - ts.y + bob), mark == '?' ? ui::col::rgb(0x9ff07a) : ui::col::rgb(0xffd84a), m, 1 * z, ui::col::rgb(0x3a2a00));
      }
    }
  }
  struct Bubble { int k = -1; double at = 0; };   // a line said: when it started (its number in npc.say)
  std::unordered_map<u32, Bubble> bubbles;
  struct Look { float hy = 0, pitch = 0; u64 seen = 0; float idleT = 0; double lastT = -1; };   // idleT: standing about (lifelike idles)
  App& app;
  int hScreen = 0;
  double time = 0; u64 frameNo = 0;
  std::unordered_map<u32, Look> looks;
  std::unordered_map<u32, char> marks; float markT = 0;
  int devFrames = 0;
  void devSwitches(GameSession& s) {
    devFrames++;
    if (!s.player) return;
    if (devFrames == 2) if (const char* t = std::getenv("DQ_DAYTIME")) s.level->info.time = std::floor(s.level->info.time / DAY_LEN) * DAY_LEN + std::atof(t) * DAY_LEN;
    if (devFrames == 20) if (const char* v = std::getenv("DQ_VILLAGERS")) {
      std::vector<std::string> jobs; std::string l = v; size_t c;
      while ((c = l.find(',')) != std::string::npos) { jobs.push_back(l.substr(0, c)); l = l.substr(c + 1); }
      if (!l.empty()) jobs.push_back(l);
      for (Creature* e : spawnDevVillagers(*s.level, *s.player, jobs)) { e->yaw = s.player->yaw + PI; e->prevYaw = e->yaw; }
    }
    if (devFrames == 60) if (const char* o = std::getenv("DQ_VILLAGER_OPEN")) {
      std::string what = o;
      Creature* best = nullptr; float bd = 1e9f;
      for (auto& up : s.level->entities()) if (auto* c = dynamic_cast<Creature*>(up.get())) if (npcOf(*c) && c->T->npc) {
        bool want = what == "path" ? npcOf(*c)->value("j", "") == "guard" : what == "shop" ? hasShop(npcOf(*c)->value("j", "")) : true;
        float d = glm::distance(c->pos, s.player->pos); if (want && d < bd) { bd = d; best = c; }
      }
      if (what == "board") app.pushScreen(makeQuestBoardScreen(ivec3(ifloor(s.player->pos.x), ifloor(s.player->pos.y), ifloor(s.player->pos.z))));
      else if (best) app.pushScreen(makeVillagerTalkScreen(best->id, false, "", what == "shop"));
    }
  }
};

void registerVillagerClient() {
  static bool done = false;
  if (done) return;
  done = true;
  registerRenderLayer([](GameSession& s) { return std::make_shared<VillagerLayer>(s); });
}

} // namespace dq
