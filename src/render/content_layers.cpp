// render/content_layers.cpp — the content features in the running game: the float and its line, the grappling
// hook and its rope, campfire smoke and sparks (Level::fx particles), the live instruments, the elytra glide for
// the local player, the M (map) and H (stable) keys, and opening the content screens.
#include "sim/creature.h"
#include "sim/station_work.h"
#include "render/content_layers.h"
#include "ui/world_screens.h"
#include "render/content_draw.h"
#include "render/map_render.h"
#include "render/instruments.h"
#include "client/app.h"
#include "client/session.h"
#include "ui/content_screens.h"
#include "assets/voxel.h"
#include "sim/maps.h"
#include "sim/leads.h"
#include "render/particles.h"
#include "sim/fishing.h"
#include "render/rod_tip.h"
#include "sim/camping.h"
#include "sim/player.h"
#include "sim/physics.h"
#include "sim/land_physics.h"
#include "sim/rope_swing.h"
#include "sim/elytra.h"
#include "sim/stable.h"
#include "ui/cinematic.h"
#include <SDL.h>

namespace dq {

namespace {
// ---- small voxel models: the float, the hook
struct SmallModel { VoxelMeshGL gl; ivec3 origin{0}; float voxel = 0.01f; bool built = false; };
void boxInto(VoxelGrid& g, ivec3 off, vec3 lo, vec3 hi, u32 col) {   // lo/hi in voxels (centimetres)
  for (int z = (int)std::round(lo.z); z < (int)std::round(hi.z); z++) for (int y = (int)std::round(lo.y); y < (int)std::round(hi.y); y++)
    for (int x = (int)std::round(lo.x); x < (int)std::round(hi.x); x++) g.set(x + off.x, y + off.y, z + off.z, col);
}
SmallModel& bobberModel() {
  static SmallModel& m = *new SmallModel();
  if (m.built) return m;
  m.built = true;
  VoxelGrid g(ivec3(14, 29, 14)); m.origin = ivec3(7, 4, 7);
  boxInto(g, m.origin, vec3(-7, 5, -7), vec3(7, 17, 7), voxRGBA(200, 40, 40));
  boxInto(g, m.origin, vec3(-7, -4, -7), vec3(7, 5, 7), voxRGBA(235, 235, 235));
  boxInto(g, m.origin, vec3(-1.5f, 17, -1.5f), vec3(1.5f, 25, 1.5f), voxRGBA(235, 235, 235));
  VoxelMeshData md; buildVoxelMesh(g, md); m.gl.upload(md);
  return m;
}
SmallModel& hookModel() {
  static SmallModel& m = *new SmallModel();
  if (m.built) return m;
  m.built = true;
  VoxelGrid g(ivec3(28, 6, 26)); m.origin = ivec3(14, 3, 14);
  u32 c = voxRGBA(154, 164, 174), d = voxRGBA(120, 128, 138);
  boxInto(g, m.origin, vec3(-3, -3, -12), vec3(3, 3, 12), c);
  for (float s : {1.f, -1.f}) {
    boxInto(g, m.origin, vec3(s > 0 ? 0 : -14, -2.5f, -14), vec3(s > 0 ? 14 : 0, 2.5f, -10), d);
    boxInto(g, m.origin, vec3(s > 0 ? 10 : -14, -2.5f, -14), vec3(s > 0 ? 14 : -10, 2.5f, -4), d);
  }
  VoxelMeshData md; buildVoxelMesh(g, md); m.gl.upload(md);
  return m;
}
vec2 lightAt(World& w, vec3 p) { u8 l = w.getLight(ifloor(p.x), ifloor(p.y), ifloor(p.z)); return vec2((l >> 4) / 15.f, (l & 15) / 15.f); }
// where the line leaves the player (the rod's tip, or the hand that threw the hook)
vec3 tipOf(const GameSession& s, const Player& p, float fwd, float side, float up) {
  vec3 l = lookVec(p), r(std::cos(p.yaw), 0, -std::sin(p.yaw));
  return p.pos + vec3(0, EYE, 0) + l * fwd + r * side + vec3(0, up, 0);
}
std::vector<vec3> sagLine(vec3 a, vec3 b, float sag, int N, const Camera& cam) {
  std::vector<vec3> out;
  for (int i = 0; i <= N; i++) {
    float t = (float)i / N;
    vec3 q = a + (b - a) * t; q.y -= sag * 4 * t * (1 - t);
    out.push_back(cam.rel(glm::dvec3(q)));
  }
  return out;
}

// ---- a grappling hook's free rope (sim/rope_swing.h): a chain of short pieces, each frame let fall and held to its length
// (verlet), pinned where it hangs and at the hands of whoever holds it, kept out of blocks and the land (it lies on the
// ground where it's longer than the drop); drawn as a strip of twisted rope turned to face you
struct RopeSim { std::vector<vec3> p, q; float seg = 0.25f; bool seen = false; };
std::unordered_map<u32, RopeSim>& ropeSims() { static std::unordered_map<u32, RopeSim> m; return m; }
void stepRope(World& w, RopeSim& R, vec3 top, int held, vec3 hand, float dt) {
  const int N = (int)R.p.size();
  const float h = std::min(dt, 1 / 30.f) * 0.5f;
  auto inside = [&](vec3 a) { return collides(w, a.x - 0.03f, a.y - 0.03f, a.z - 0.03f, a.x + 0.03f, a.y + 0.03f, a.z + 0.03f) || (w.smooth && landInsideAt(w, a.x, a.y, a.z)); };
  for (int sub = 0; sub < 2; sub++) {
    for (int i = 1; i < N; i++) {
      const vec3 v = (R.p[i] - R.q[i]) * 0.985f;
      R.q[i] = R.p[i];
      R.p[i] += v + vec3(0, -22.f * h * h, 0);
    }
    for (int it = 0; it < 14; it++) {
      R.p[0] = top;
      if (held > 0 && held < N) R.p[held] = hand;
      for (int i = 0; i + 1 < N; i++) {
        vec3 d = R.p[i + 1] - R.p[i]; const float L = glm::length(d);
        if (L < 1e-5f) continue;
        const vec3 c = d * ((L - R.seg) / L);
        const bool pinA = i == 0 || i == held, pinB = i + 1 == held;
        if (pinA && pinB) continue;
        if (pinA) R.p[i + 1] -= c; else if (pinB) R.p[i] += c; else { R.p[i] += c * 0.5f; R.p[i + 1] -= c * 0.5f; }
      }
    }
    // out of the ground: up onto what it lies on, and it lies still there
    for (int i = 1; i < N; i++) {
      if (i == held || !inside(R.p[i])) continue;
      vec3& a = R.p[i];
      float up = (float)std::floor(a.y) + 1.03f;
      if (w.smooth && landInsideAt(w, a.x, a.y, a.z)) { const float g = landSurfaceBelow(w, a.x, a.y + 1.2f, a.z, 1.5f); if (g > -INFINITY) up = g + 0.03f; }
      if (!inside(vec3(a.x, up, a.z))) a.y = up; else a = R.q[i];
      R.q[i] = vec3(a.x - (a.x - R.q[i].x) * 0.2f, a.y, a.z - (a.z - R.q[i].z) * 0.2f);
    }
  }
}

// ---- a client's stable answers come as messages: catch them before the chat does
class ContentFxTap : public LevelFx {
public:
  LevelFx* inner = nullptr;
  void sound(const std::string& n, vec3 p, float r, float v, float pi) override { inner->sound(n, p, r, v, pi); }
  void soundUi(u32 id, const std::string& n) override { inner->soundUi(id, n); }
  void material(const std::string& m, const std::string& k, vec3 p) override { inner->material(m, k, p); }
  void voice(const std::string& c, const std::string& k, vec3 p, float pi) override { inner->voice(c, k, p, pi); }
  void particles(const std::string& k, vec3 p, int n, const json& e) override { inner->particles(k, p, n, e); }
  void message(u32 id, const std::string& t, const std::string& k) override {
    if (k == "stable-list") { try { stableListArrived(json::parse(t)); } catch (...) {} return; }
    inner->message(id, t, k);
  }
  void shake(u32 id, float s) override { inner->shake(id, s); }
};

class ContentLayer : public RenderLayer {
public:
  explicit ContentLayer(GameSession& s) : app(s.app), lvp(s.level.get()) {
    hScreen = app.events.on("contentScreen", [this](const json& a) {
      GameSession* s2 = app.session.get();
      if (!s2 || !s2->player || !a.is_array() || a.size() < 3 || a[0] != s2->player->name) return true;
      std::string id = a[1].get<std::string>();
      const json& args = a[2];
      if (id == "map") app.pushScreen(makeMapScreen(args.value("slot", -1)));
      else if (id == "treasure_map") app.pushScreen(makeTreasureMapScreen(args.value("slot", -1), args.value("x", 0), args.value("z", 0)));
      else if (id == "waystones") {   // its holo where it stands (ui/world_screens.h); the old list where the screens in the world are off
        const json& P = args.value("pos", json());
        const ivec3 at = P.is_array() && P.size() == 3 ? ivec3(P[0].get<int>(), P[1].get<int>(), P[2].get<int>()) : ivec3(0);
        if (!(P.is_array() && P.size() == 3 && worldScreenOpen(app, "waystones", &at, ""))) app.pushScreen(makeWaystoneScreen(args.value("here", "")));
      }
      else if (id == "stable") app.pushScreen(makeStableScreen());
      else if (id == "places") app.pushScreen(makePlacesScreen());
      else if (id == "travel_journal") app.pushScreen(makeTravelJournalScreen());
      else if (id == "label") app.pushScreen(makeLabelScreen(args.value("slot", 0)));
      else if (id == "campfire" && args.contains("pos") && args["pos"].is_array() && args["pos"].size() == 3 && app.settings.extra.value("cinematicStations", true))
        app.pushScreen(makeCinematicCampfireScreen(ivec3(args["pos"][0].get<int>(), args["pos"][1].get<int>(), args["pos"][2].get<int>())));   // (sat by the fire)
      return true;
    });
  }
  ~ContentLayer() override { app.events.off(hScreen); if (tapped && lvp && lvp->fx == &tap) lvp->fx = tap.inner; }
  const char* name() const override { return "content"; }
  int order() const override { return 120; }

  void afterPlayerMove(GameSession& s, double dt) override {
    Player* p = s.player;
    if (!p || g_elytraByController) return;
    Level& lv = *s.level;
    bool menu = s.app.topScreen() != nullptr;
    if (p->gliding && haveSnap) { p->pos = snapPos; p->vel = snapVel; elytraMove(lv, *p, dt); }
    else if (!menu && s.app.input.pressed(Act::Jump)) elytraJump(lv, *p);
  }

  // a torch in hand burns: a flicker of flame at its head and a thread of smoke that trails behind as you move
  double flameAcc = 0, smokeAcc = 0;
  void heldFlames(GameSession& s, double dt) {
    ParticleSystem& P = particles();
    flameAcc += dt * 12; smokeAcc += dt * 5;
    const int nf = (int)flameAcc, ns = (int)smokeAcc;
    flameAcc -= nf; smokeAcc -= ns;
    if (!nf && !ns) return;
    for (auto& e : s.level->entities()) {
      auto* pl = dynamic_cast<Player*>(e.get());
      if (!pl || pl->removed || pl->dead || pl->realm != s.player->realm) continue;
      for (int hand = 0; hand < 2; hand++) {
        const ItemStack* it = hand == 0 ? &pl->held() : (pl->offhand.empty() ? nullptr : &pl->offhand[0]);
        if (!it || it->empty() || (it->id != "torch" && it->id != "soul_torch")) continue;
        const float side = hand == 0 ? 0.38f : -0.38f;
        const bool fp = pl == s.player && s.viewMode == 0;
        if (fp) continue;   // (your own, in first person: render/held_light_fx.cpp burns it at the torch's real head; here it hung
                            //  in front of your eyes, a flame the size of your face)
        vec3 r(std::cos(pl->yaw), 0, -std::sin(pl->yaw));
        vec3 tip = fp ? tipOf(s, *pl, 0.6f, side * 0.57f, -0.06f) : pl->pos + vec3(0, 1.3f, 0) + r * side * 0.9f + lookVec(*pl) * 0.45f;
        (void)nf;   // (the flame itself is the torch model's own, animated: render/char_layer.cpp heldInHand)
        for (int k = 0; k < ns; k++) P.spawn("smoke", tip + vec3(0, 0.08f, 0), 1);
      }
    }
  }
  void update(GameSession& s, double dt) override {
    Player* p = s.player;
    if (!p) return;
    Level& lv = *s.level;
    if (!tapped && lv.isRemote()) { tapped = true; tap.inner = lv.fx; lv.fx = &tap; }
    updateInstruments(s, dt);
    heldFlames(s, dt);
    snapPos = p->pos; snapVel = p->vel; haveSnap = true;
    // the M and H keys
    bool menu = s.app.topScreen() != nullptr;
    const u8* ks = SDL_GetKeyboardState(nullptr);
    bool hNow = ks && ks[SDL_SCANCODE_H];
    if (!menu && !p->dead) {
      if (s.app.input.pressed(Act::Map)) {
        int slot = mapBestSlot(lv, *p);
        if (slot == -1) toast(lv, *p, "No map with you \xE2\x80\x94 make one from 8 paper round a compass");
        else { sfxUi(lv, *p, "map_paper"); s.app.pushScreen(makeMapScreen(slot)); }
      }
      if (hNow && !hDown) {
        if (p->sneaking) {
          if (lv.isRemote()) contentAction(lv, *p, "stable", {{"op", "quick"}});
          else { std::string m = stableQuick(lv, *p); if (!m.empty()) toast(lv, *p, m); }
        } else { sfxUi(lv, *p, "whistle"); s.app.pushScreen(makeStableScreen()); }
      }
    }
    hDown = hNow;
    campfireFx(s, dt);
  }

  void drawOpaque(GameSession& s, const FrameCtx& f) override {
    if (f.portalDepth || !s.player) return;
    Level& lv = *s.level;
    World& w = s.world();
    std::vector<std::pair<std::vector<vec3>, std::pair<vec4, vec2>>> lines;
    VoxelRenderer& VR = voxelRenderer();
    bool begun = false;
    for (auto& e : lv.entities()) {
      if (e->removed || e->realm != s.player->realm) continue;
      if (auto* b = dynamic_cast<Bobber*>(e.get())) {
        Player* p = dynamic_cast<Player*>(lv.entity(b->owner));
        if (!p) continue;
        SmallModel& M = bobberModel();
        if (!begun) { VR.begin(f, f.cam.viewProj); begun = true; }
        vec2 L = lightAt(w, b->pos + vec3(0, 0.5f, 0));
        mat4 m = glm::translate(mat4(1), f.cam.rel(glm::dvec3(b->pos)));
        if (b->biteT > 0) m = glm::rotate(m, std::sin(b->age * 25) * 0.2f, vec3(0, 0, 1));
        m = glm::scale(m, vec3(M.voxel)); m = glm::translate(m, -vec3(M.origin));
        VR.draw(M.gl, m, VoxelLight{L.x, L.y});
        // the line, from the rod's tip, sagging unless something's pulling
        bool fp = p == s.player && s.viewMode == 0;
        vec3 tip = fp ? tipOf(s, *p, 0.95f, 0.42f, 0.18f) : p->pos + vec3(0, 1.9f, 0) + lookVec(*p) * vec3(1.1f, 0.6f, 1.1f) + vec3(std::cos(p->yaw), 0, -std::sin(p->yaw)) * 0.5f;
        vec3 real;
        if (getRodTip(p->id, f.time, real)) tip = real;   // where the rod's tip was drawn
        vec3 end = b->pos + vec3(0, 0.24f, 0);
        float d = std::hypot(end.x - tip.x, end.z - tip.z);
        float sag = b->biteT > 0 ? 0.02f : b->state == Bobber::Float ? 0.12f + d * 0.025f : 0.06f;
        lines.push_back({sagLine(tip, end, sag, 12, f.cam), {vec4(0.92f, 0.92f, 0.92f, 1), L}});
      } else if (auto* h = dynamic_cast<GrappleHook*>(e.get())) {
        Player* p = dynamic_cast<Player*>(lv.entity(h->owner));
        if (!p) continue;
        SmallModel& M = hookModel();
        if (!begun) { VR.begin(f, f.cam.viewProj); begun = true; }
        vec2 L = lightAt(w, h->pos);
        mat4 m = glm::translate(mat4(1), f.cam.rel(glm::dvec3(h->pos)));
        m = glm::rotate(m, std::atan2(-(h->pos.x - p->pos.x), -(h->pos.z - p->pos.z)) + PI, vec3(0, 1, 0));
        m = glm::scale(m, vec3(M.voxel)); m = glm::translate(m, -vec3(M.origin));
        VR.draw(M.gl, m, VoxelLight{L.x, L.y});
        bool fp = p == s.player && s.viewMode == 0;
        vec3 tip = fp ? tipOf(s, *p, 0.7f, 0.35f, -0.25f) : p->pos + vec3(std::cos(p->yaw) * 0.4f, 1.2f, -std::sin(p->yaw) * 0.4f);
        float D = glm::distance(tip, h->pos);
        lines.push_back({sagLine(tip, h->pos, 0.05f + D * 0.04f, 10, f.cam), {vec4(0.72f, 0.58f, 0.35f, 1), L}});
      }
    }
    // leads: from the animal's neck to the holder's hand, or to the knot on a fence post (sim/leads.cpp)
    for (auto& e : lv.entities()) {
      if (e->removed || e->realm != s.player->realm || !e->data.is_object() || !e->data.contains("leash")) continue;
      vec3 hold;
      if (!leashHolder(lv, *e, hold)) continue;
      const json& Ld = e->data["leash"];
      if (Ld.is_string()) {
        Player* hp = Ld.get<std::string>() == s.player->name ? s.player : nullptr;
        if (hp && s.viewMode == 0) hold = tipOf(s, *hp, 0.55f, 0.38f, -0.35f);   // your own hand, in first person
        else for (auto& o : lv.entities()) if (auto* op = dynamic_cast<Player*>(o.get())) if (op->name == Ld.get<std::string>()) {
          hold = op->pos + vec3(std::cos(op->yaw) * 0.38f, 0.95f, -std::sin(op->yaw) * 0.38f); break;   // the right hand
        }
      }
      float yw = e->yaw, fw = e->w * 0.9f;
      vec3 neck = e->pos + vec3(-std::sin(yw) * fw, e->h * 0.72f, -std::cos(yw) * fw);
      float D = glm::distance(neck, hold);
      vec2 L = lightAt(w, (neck + hold) * 0.5f);
      lines.push_back({sagLine(hold, neck, std::max(0.f, 0.35f - D * 0.03f), 12, f.cam), {vec4(0.55f, 0.4f, 0.24f, 1), L}});
    }
    // a rod in hand with its float not out: the float hangs from the tip on a short line, swaying as you move
    for (auto& e : lv.entities()) {
      Entity* hp = nullptr;
      if (auto* pl = dynamic_cast<Player*>(e.get())) { if (!pl->held().empty() && pl->held().id == "fishing_rod" && !fishingOf(lv, *pl)) hp = pl; }
      else if (auto* cr = dynamic_cast<Creature*>(e.get())) { if (cr->T && cr->T->npc && cr->heldItem == "fishing_rod") hp = cr; }   // a fisher villager's rod too
      if (!hp || hp->removed || hp->realm != s.player->realm) continue;
      if (auto* pl = dynamic_cast<Player*>(hp); pl && pl->dead) continue;
      vec3 tip;
      if (!getRodTip(hp->id, f.time, tip)) continue;
      float ph = (float)f.time * 1.8f + hp->id * 1.3f;
      vec3 end = tip + vec3(std::sin(ph) * 0.02f - hp->vel.x * 0.025f, -0.2f, std::cos(ph * 0.8f) * 0.015f - hp->vel.z * 0.025f);
      SmallModel& M = bobberModel();
      if (!begun) { VR.begin(f, f.cam.viewProj); begun = true; }
      vec2 L = lightAt(w, tip);
      mat4 m = glm::translate(mat4(1), f.cam.rel(glm::dvec3(end - vec3(0, 0.24f, 0))));
      m = glm::scale(m, vec3(M.voxel)); m = glm::translate(m, -vec3(M.origin));
      VR.draw(M.gl, m, VoxelLight{L.x, L.y});
      lines.push_back({sagLine(tip, end, 0.f, 4, f.cam), {vec4(0.92f, 0.92f, 0.92f, 1), L}});
    }
    if (begun) VR.end();
    if (!lines.empty() && contentDraw().begin(f, f.cam.viewProj)) {
      for (auto& [pts, cl] : lines) contentDraw().lines(pts, cl.first, cl.second);
      contentDraw().end();
    }
    drawRopes(s, f, w);
  }

private:
  // the free ropes (sim/rope_swing.h): let fall, held, drawn
  void drawRopes(GameSession& s, const FrameCtx& f, World& w) {
    Level& lv = *s.level;
    auto& sims = ropeSims();
    for (auto& [k, R] : sims) R.seen = false;
    static double lastT = 0;
    const float dt = (float)std::clamp(f.time - lastT, 0.0, 0.1); lastT = f.time;
    struct Quad { mat4 m; vec4 col; vec2 L; };
    std::vector<Quad> quads;
    for (auto& e : lv.entities()) {
      auto* r = dynamic_cast<RopeLine*>(e.get());
      if (!r || r->removed || r->realm != s.player->realm) continue;
      if (glm::distance(r->pos, s.player->pos) > 96) continue;
      const float len = r->len();
      const int N = std::clamp((int)std::ceil(len / 0.25f), 2, 200) + 1;
      RopeSim& R = sims[r->id];
      R.seen = true;
      if ((int)R.p.size() != N) {   // (new: hanging straight down from where it hangs)
        R.seg = len / (N - 1); R.p.resize(N); R.q.resize(N);
        for (int i = 0; i < N; i++) R.p[i] = R.q[i] = r->pos - vec3(0, R.seg * i, 0);
      }
      // held: by you, or another player (their data says which rope: sim/rope_swing.cpp ropeGrab)
      int held = -1; vec3 hand(0);
      for (auto& o : lv.entities()) if (auto* pl = dynamic_cast<Player*>(o.get())) {
        if (pl->removed || pl->dead || pl->realm != r->realm) continue;
        const bool mine = pl->ropeHold && pl->ropeHold->rope == r->id;
        if (!mine && !(pl->data.is_object() && pl->data.value("rope", 0u) == r->id)) continue;
        hand = pl->pos + vec3(0, ROPE_HANDS, 0);
        held = std::clamp((int)std::lround(glm::distance(r->pos, hand) / R.seg), 1, N - 1);
        break;
      }
      stepRope(w, R, r->pos, held, hand, dt);
      // the strip: each piece a quad along it, turned to face you, two tones by turns (the twist)
      for (int i = 0; i + 1 < N; i++) {
        const vec3 a = R.p[i], b = R.p[i + 1], c = (a + b) * 0.5f;
        vec3 dir = b - a; const float L = glm::length(dir);
        if (L < 1e-4f) continue;
        dir /= L;
        const vec3 rel = f.cam.rel(glm::dvec3(c));
        vec3 side = glm::cross(dir, -rel);
        if (glm::dot(side, side) < 1e-8f) side = glm::cross(dir, vec3(0, 0, 1));
        side = glm::normalize(side);
        const vec3 nrm = glm::cross(side, dir);
        mat4 m(1);
        m[0] = vec4(side * 0.075f, 0); m[1] = vec4(dir * (L + 0.02f), 0); m[2] = vec4(nrm, 0); m[3] = vec4(rel, 1);
        const vec4 col = (i & 1) ? vec4(0.66f, 0.52f, 0.33f, 1) : vec4(0.56f, 0.43f, 0.27f, 1);
        quads.push_back({m, col, lightAt(w, c + vec3(0, 0.3f, 0))});
      }
    }
    for (auto it = sims.begin(); it != sims.end();) if (!it->second.seen) it = sims.erase(it); else ++it;
    if (quads.empty()) return;
    if (!contentDraw().begin(f, f.cam.viewProj)) return;
    for (auto& Q : quads) contentDraw().picture(0, Q.m, vec4(0, 0, 1, 1), Q.col, Q.L, true);   // (its colour alone)
    contentDraw().end();
  }

  App& app;
  Level* lvp;
  int hScreen = 0;
  bool hDown = false, tapped = false, haveSnap = false;
  vec3 snapPos{0}, snapVel{0};
  ContentFxTap tap;
  double farAcc = 0;

  // campfire smoke, flames and sparks (camping.js campfireFx), and far columns of smoke beyond them
  void campfireFx(GameSession& s, double dtd) {
    Level& lv = *s.level;
    Player* pl = s.player;
    World& w = s.world();
    float step = (float)std::min(dtd, 0.1);
    float wind = s.frame.wind, wx = 0.35f * wind, wz = 0.15f * wind;
    vec3 c = vec3(s.frame.cam.pos);
    farAcc += dtd;
    bool farPass = farAcc >= 0.25;
    float farStep = (float)farAcc;
    if (farPass) farAcc = 0;
    float far = std::min((float)s.app.settings.renderDist * 16 + 8, 200.f);
    std::vector<std::pair<float, ivec3>> farFires;
    auto R = [] { return frand(); };
    for (const ivec3& q : campfiresIn(lv, pl->realm)) {
      u8 meta = w.getMeta(q.x, q.y, q.z);
      if (meta & CAMPFIRE_OUT) continue;
      float mx = (q.x & ~15) + 8.f, mz = (q.z & ~15) + 8.f;
      float dx = std::fabs(mx - c.x), dz = std::fabs(mz - c.z), d = std::hypot(dx, dz);
      if (std::fabs(q.y - c.y) > 160) continue;
      if (!(dx < 28 && dz < 28)) { if (farPass && d <= far) farFires.push_back({d, q}); continue; }
      bool soul = w.getBlock(q.x, q.y, q.z) == reg().blockId("soul_campfire");
      bool signal = w.getBlock(q.x, q.y - 1, q.z) == reg().blockId("hay_bale");
      auto flue = campFlue(w, q.x, q.y, q.z);
      // (from just over the fire: begun inside the campfire's own block, the smoke took it for a ceiling and pooled there)
      vec3 sp = flue ? *flue : vec3((float)q.x, q.y + 0.98f, (float)q.z);
      // a column of smoke, rising and spreading; out of a chimney a steady, fuller plume of grey that leans with the wind
      // (it was a thin trail of little puffs from the stack's top)
      for (int n = 0; n < 3; n++) if (R() < step * (signal ? 6 : flue ? 9 : 4.5f) / 3) {
        float life = signal ? 11 + R() * 4 : flue ? 8 + R() * 4 : 6 + R() * 3, sz = (flue ? 0.42f : 0.26f) + R() * (flue ? 0.2f : 0.12f);
        lv.fx->particles("campfire_smoke", vec3(sp.x + 0.5f + frand2() * (flue ? 0.25f : 0.4f), sp.y, sp.z + 0.5f + frand2() * (flue ? 0.25f : 0.4f)), 1,
          {{"vel", {frand2() * 0.1f, (signal ? 1.9f : flue ? 1.0f : 1.25f) + R() * 0.35f, frand2() * 0.1f}}, {"life", life}, {"size", sz}, {"grow", flue ? 3.4 : 2.8}, {"grav", -0.03}, {"rise", true},
           {"wind", {wx * (signal ? 1.2f : 2.f), wz * (signal ? 1.2f : 2.f)}}, {"light", flue ? 7 : 8}});
      }
      // in a hearth only thin wisps curl up into the flue
      if (flue && R() < step * 2) lv.fx->particles("smoke_puff", vec3(q.x + 0.3f + R() * 0.4f, q.y + 0.5f, q.z + 0.3f + R() * 0.4f), 1, {{"vel", {0, 0.45, 0}}, {"life", 0.8f + R() * 0.5f}, {"size", 0.1}, {"grow", 0.8}, {"grav", -0.02}, {"rise", true}});
      // flames licking up from the logs
      if (R() < step * 7) lv.fx->particles(soul ? "soul_flame" : "flame", vec3(q.x + 0.3f + R() * 0.4f, q.y + 0.3f + R() * 0.2f, q.z + 0.3f + R() * 0.4f), 1, {{"vel", {0, 0.9f + R() * 0.6f, 0}}, {"life", 0.3f + R() * 0.25f}, {"size", 0.07}, {"shrink", true}, {"glow", true}, {"grav", 0}});
      // sparks and glowing embers drifting up
      if (R() < step * 3.5f) lv.fx->particles(soul ? "soul_flame" : "ember_spark", vec3(q.x + 0.35f + R() * 0.3f, q.y + 0.5f, q.z + 0.35f + R() * 0.3f), 1,
        {{"vel", {frand2() * 0.7f, flue ? 0.5f + R() * 0.6f : 1.5f + R() * 1.8f, frand2() * 0.7f}}, {"life", 0.9f + R() * 1.2f}, {"size", 0.022}, {"shrink", true}, {"glow", true}, {"grav", 0.35}, {"flutter", 0.4}});
      // a pop: a little burst of sparks
      if (R() < step * 0.25f) {
        lv.fx->particles("ember_spark", vec3(q.x + 0.5f, q.y + 0.45f, q.z + 0.5f), 5 + (int)(R() * 5), {{"ring", 1.2}, {"vel", {0, flue ? 1.3 : 3.2, 0}}, {"life", 0.9}, {"size", 0.02}, {"glow", true}, {"grav", 4}});
        lv.fx->sound("campfire_pop", vec3(q.x + 0.5f, q.y + 0.5f, q.z + 0.5f), 14);
      }
      if (R() < step * 0.7f) lv.fx->sound("fire_crackle", vec3(q.x + 0.5f, q.y + 0.5f, q.z + 0.5f), 12);
      // food on it sizzles
      json* e = w.blockEntity(q.x, q.y, q.z);
      if (e && e->is_object() && (*e)["items"].is_array() && R() < step * 3)
        for (int k = 0; k < 4 && k < (int)(*e)["items"].size(); k++) if (!(*e)["items"][k].is_null()) {
          lv.fx->particles("smoke_puff", campfireSpot(w, ivec3(q.x, q.y, q.z), k), 1, {{"vel", {0, 0.5, 0}}, {"life", 1.4}, {"size", 0.06}, {"grow", 1.5}, {"grav", -0.05}, {"rise", true}});
          break;
        }
    }
    // (0.9.0.11) smoke you can see from far off: slow columns of big, long-lived puffs (no flames, sparks or sound)
    std::sort(farFires.begin(), farFires.end(), [](auto& a, auto& b) { return a.first < b.first; });
    for (size_t i = 0; i < farFires.size() && i < 16; i++) {
      ivec3 q = farFires[i].second;
      bool signal = w.getBlock(q.x, q.y - 1, q.z) == reg().blockId("hay_bale");
      if (R() > farStep * (signal ? 1.6f : 1.1f)) continue;
      auto flue = campFlue(w, q.x, q.y, q.z);
      vec3 sp = flue ? *flue : vec3((float)q.x, q.y + 0.98f, (float)q.z);
      lv.fx->particles("campfire_smoke", vec3(sp.x + 0.5f + frand2() * 0.3f, sp.y, sp.z + 0.5f + frand2() * 0.3f), 1,
        {{"vel", {frand2() * 0.1f, (signal ? 2.0f : 1.4f) + R() * 0.4f, frand2() * 0.1f}}, {"life", signal ? 16 + R() * 5 : 11 + R() * 4}, {"size", 0.42f + R() * 0.18f}, {"grow", 3.4},
         {"grav", -0.02}, {"rise", true}, {"wind", {wx * 1.6f, wz * 1.6f}}, {"light", 6}});
    }
  }
};
} // namespace

void registerContentLayers() {
  static bool done = false;
  if (done) return;
  done = true;
  registerHeldMap();
  registerInstruments();
  registerRenderLayer([](GameSession& s) { return std::make_shared<ContentLayer>(s); });
}

} // namespace dq
