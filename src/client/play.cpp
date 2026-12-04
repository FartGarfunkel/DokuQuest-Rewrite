#include "sim/ship_fly.h"
#include <cstdio>
#include <cstdlib>
// client/play.cpp — local player glue (input -> PlayerController, camera). The rules are in sim/.
#include "client/play.h"
#include "render/travel_fx.h"
#include "assets/cape_tex.h"
#include "client/app.h"
#include "ui/screen.h"
#include "ui/book_ui.h"
#include "render/char_layer.h"
#include "client/photo_mode.h"
#include "ui/world_screens.h"
#include <random>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace dq {

std::unique_ptr<Screen> makePhotoModeScreen(bool fromPause = false);   // ui/photo_mode.cpp

struct LocalState {
  std::unique_ptr<PlayerController> ctl;
  Player* player = nullptr;
  Level* level = nullptr;
  float chaseLift = 0;   // (the helm's chase camera lifted clear of the land outside)
  glm::dquat chaseQ{1, 0, 0, 0}; bool chaseQOk = false;   // (the chase camera's own turn in the world outside: it follows the hull's, a beat behind)
  double sneakTapT = -10, deadT = 0;
  bool sneakWas = false;
  // camera smoothing
  bool hasEy = false, hasCamY = false, hasFov = false, hasShoulder = false, hasTp = false;
  float ey = 0, camY = 0, fov = 70, tpDist = 4;
  glm::dvec3 shoulder{0};
  int shoulderSide = 1;
  bool zoomKey = false;   // the Zoom key held (a quarter of the view)
  float scanHeldT = 0; bool visor = false;   // the scanner's button held this long; the analysis visor up (sim/scanner.h)
  u64 menuFrame = 0;   // the last frame a menu was open (a key that just closed / switched one must not act in the world)
  // leaning in (cameraLeanTo): where to, how far short, the last frame it was asked for, how far in it is now (0..1)
  glm::dvec3 leanTgt{0};
  float leanKeep = 0.9f, leanW = 0;
  vec3 leanOff{0};   // how far the eye has leaned in this frame (the first-person body goes in with it)
  u64 leanFrame = 0;
  // a menu opened in third person (the journal): the view mode it was in (-1: none), how far behind the eye the camera
  // still is as it comes in to read it
  int bookView = -1; float bookIn = 0;
  bool inBed = false; float bedPitch0 = 0;   // in bed (render/char_layer.cpp bedEyeWorld): your look when you lay down
};
static std::unordered_map<GameSession*, std::array<LocalState, 4>>& states() { static std::unordered_map<GameSession*, std::array<LocalState, 4>> m; return m; }
static LocalState& stateOf(GameSession& s) {
  LocalState& st = states()[&s][clampv(s.cur, 0, 3)];
  if (s.player && (!st.ctl || st.player != s.player || st.level != s.level.get())) {
    st = LocalState{};
    st.ctl = std::make_unique<PlayerController>(*s.level, *s.player); st.player = s.player; st.level = s.level.get();
  }
  return st;
}
float& controllerShake(PlayerController& c) { return c.shakeAmt; }
PlayerController* localController(GameSession& s) { return s.player ? stateOf(s).ctl.get() : nullptr; }
bool localRespawn(GameSession& s, Player& p) {
  PlayerController* c = localController(s);
  if (!c || &c->p != &p) return false;
  c->respawn();
  return true;
}
void cameraLeanTo(GameSession& s, glm::dvec3 target, float keep) {
  if (!s.player) return;
  LocalState& st = stateOf(s);
  st.leanTgt = target; st.leanKeep = keep; st.leanFrame = s.app.frame;
}

void clientTickLocalPlayer(GameSession& s, double dt) {
  if (!s.player) return;
  App& app = s.app;
  Input& in = app.input;
  LocalState& st = stateOf(s);
  PlayerController& c = *st.ctl;
  Player& p = *s.player;
  if (!s.split()) worldScreensTick(s, dt);   // the screens about you: what the crosshair is on (ui/world_screens.h)
  bool menu = app.topScreen() != nullptr;
  if (menu) st.menuFrame = app.frame;
  bool justMenu = app.frame <= st.menuFrame + 1;
  {   // the cape painted in the cape editor (Settings::cape) is worn by the local player; the character layer draws it
    std::string cur = p.data.is_object() && p.data.contains("customCape") && p.data["customCape"].is_string() ? p.data["customCape"].get<std::string>() : "";
    std::string want = wornCapeName(app.settings);
    if (cur != want) { if (want.empty()) p.data.erase("customCape"); else p.data["customCape"] = want; }
  }
  PlayerInput pi;
  if (!menu) {
    vec2 mv = in.moveAxis(), look = in.lookDelta();
    st.zoomKey = in.down(Act::Zoom);
    if (st.hasFov && app.settings.fov > 1) look *= clampv(st.fov / app.settings.fov, 0.05f, 1.f);   // zoomed in, the view turns as much slower
    pi.mx = mv.x; pi.mz = -mv.y; pi.lookX = look.x; pi.lookY = look.y;
    pi.jump = in.down(Act::Jump); pi.sneak = in.down(Act::Sneak); pi.sprint = in.down(Act::Sprint);
    pi.dodge = in.pressed(Act::Dodge);   // (sim/combat_rpg.cpp: stamina, a moment untouchable; or the body tech: sim/tech.h)
    {   // the scanner's button (sim/scanner.h): tapped, the wave (and the head tech); held a moment, the analysis visor
      if (in.pressed(Act::TechHead)) st.scanHeldT = 0;
      if (in.down(Act::TechHead)) st.scanHeldT += (float)dt;
      pi.visor = in.down(Act::TechHead) && st.scanHeldT >= 0.35f;
      pi.techHead = in.released(Act::TechHead) && st.scanHeldT < 0.35f;
      st.visor = pi.visor;
    }
    pi.dampers = in.pressed(Act::Dampers);   // (floating: the pack's dampening; sim/space_move.cpp)
    pi.attack = in.down(Act::Attack); pi.attackPressed = in.pressed(Act::Attack);
    pi.padAim = in.usingPad(); pi.padFire = in.usingPad() && in.padButtonDown(5);
    pi.use = in.down(Act::Use); pi.usePressed = in.pressed(Act::Use);
    // a press with the crosshair on a screen is the screen's: its button pressed where it stands (ui/world_screens.h)
    // (flying from the helm the triggers are the throttle and the brake, not the screens before the pilot: sim/ship_fly.h)
    if (!s.split() && !justMenu && !shipHelmSteers(*s.level, p) && worldScreensTakePress(s, pi.usePressed, pi.attackPressed)) { pi.use = pi.usePressed = pi.attack = pi.attackPressed = false; }
    pi.drop = in.pressed(Act::Drop) && !justMenu && !in.down(Act::Sprint); pi.dropAll = in.pressed(Act::Drop) && !justMenu && in.down(Act::Sprint);
    pi.pick = in.pressed(Act::PickBlock); pi.swap = in.pressed(Act::SwapHands); pi.place = in.pressed(Act::PlaceMode); pi.hotRow = in.pressed(Act::HotbarRow);
    // crawl: sneak tapped twice (keyboard and pads alike)
    if (in.pressed(Act::Sneak)) { if (app.time - st.sneakTapT < 0.3) { pi.crawl = true; st.sneakTapT = -10; } else st.sneakTapT = app.time; }
    for (int i = 0; i < 9; i++) if (in.pressed((Act)((int)Act::Hot1 + i))) pi.slot = i;
    pi.wheel = -(int)in.wheel();
    const bool padCast = in.usingPad() && in.down(Act::Sneak) && (in.padButtonDown(4) || in.padButtonDown(5));   // sneak + a bumper casts (render/magic_fx.cpp)
    const bool helmPad = in.usingPad() && shipHelmSteers(*s.level, p);   // (flying on a pad: the reference's pad flight, sim/ship_fly.cpp)
    if (in.pressed(Act::HotNext) && !padCast && !helmPad) pi.wheel += 1;
    if (in.pressed(Act::HotPrev) && !padCast && !helmPad) pi.wheel -= 1;
    pi.freeLook = in.keyDown(SDL_SCANCODE_LALT);   // (the reference's free look at the helm)
    if (helmPad) {
      pi.padHelm = true;
      for (const PadState& ps : in.pads()) if (glm::length(ps.rstick) > 0.2f) pi.freeLook = true;   // (a pad's right stick looks round)
      for (const PadState& ps : in.pads()) { pi.padRT = std::max(pi.padRT, ps.rt); pi.padLT = std::max(pi.padLT, ps.lt); }
      const bool lb = in.padButtonDown(4), rb = in.padButtonDown(5);
      pi.padRoll = (rb ? 1.f : 0.f) - (lb ? 1.f : 0.f); pi.padChord = lb && rb;
      pi.sprint = pi.sprint || in.padButtonDown(1);   // B: boost
      pi.sneak = in.padButtonDown(2);                  // X: land (held), not B
      pi.padAim = true; pi.padFire = in.padButtonDown(0);   // A: the ship's weapons (the reference's pad)
      pi.drop = pi.dropAll = false;
    } else if (in.usingPad() && atHelm(*s.level, p) && shipPoseOf(*s.level).mode == FlyMode::Landed && in.padButtonDown(2)) {
      pi.sneak = true;   // (landed, at the helm: X gets up out of the seat, the reference's pad exit)
    }
    if (in.pressed(Act::Debug)) s.debugOverlay = !s.debugOverlay;
    if (in.pressed(Act::HideHud)) s.hudHidden = !s.hudHidden;
    if (in.pressed(Act::View)) s.viewMode = (s.viewMode + 1) % 4;   // first person, over the shoulder, behind, in front
    if (in.pressed(Act::Screenshot)) app.takeScreenshot();
    if (in.pressed(Act::PhotoMode) && !s.split() && !p.dead) app.pushScreen(makePhotoModeScreen());
  }
  if (!s.split() && worldScreensInjectUse() && !p.dead) { pi.use = pi.usePressed = true; }   // (a screen's button that is the block's own use: the breaker thrown)
  // death: the UI's death screen calls localController(s)->respawn(); until one is open, jump/use respawns
  if (p.dead) {
    st.deadT += dt;
    if (!menu && st.deadT > 1.0 && (in.pressed(Act::Jump) || in.pressed(Act::Use) || in.pressed(Act::MenuOk))) { c.respawn(); st.deadT = 0; }
  } else st.deadT = 0;
  c.aimOverride = s.viewMode == 1 && st.hasShoulder;
  if (c.aimOverride) { c.aimOrigin = st.shoulder; c.aimDir = lookVector(p.yaw, p.pitch); }
  c.chestLids = app.settings.leaveChestsOpen;
  c.handsStations = app.settings.handsStations;
  c.update((float)dt, pi);
  // what the renderer and HUD read
  s.target = c.target;
  s.breaking = c.mining.active;
  s.breakBlock = ivec3(c.mining.x, c.mining.y, c.mining.z);
  s.breakProgress = c.mining.active ? std::min(1.f, c.mining.progress) : 0.f;
}

void clientPlayerCamera(GameSession& s, Camera& cam, double dtd) {
  Player& p = *s.player;
  LocalState& st = stateOf(s);
  PlayerController& c = *st.ctl;
  World& w = s.world();
  const Settings& set = s.app.settings;
  float dt = (float)dtd;
  cam.realm = p.realm;   // the side realms' own skies (His realm, the pocket, the Drift: render/sky.cpp) read it
  if (const PhotoMode& ph = photoMode(); ph.active && !s.split()) {   // photo mode's own camera (ui/photo_mode.cpp)
    cam.pos = ph.pos; cam.yaw = ph.yaw; cam.pitch = ph.pitch; cam.roll = ph.tilt * (float)(PI / 180.0);
    cam.fov = clampv(set.fov + ph.fovAdd, 20.f, 120.f);
    return;
  }
  if (const char* dc = std::getenv("DQ_DEV_CAM")) {   // (dev: a camera at an offset from you, in degrees: to see yourself as the others do)
    float o[5] = {0, 0, 0, 0, 0};
    if (std::sscanf(dc, "%f,%f,%f,%f,%f", &o[0], &o[1], &o[2], &o[3], &o[4]) == 5) {
      cam.pos = glm::dvec3(p.pos.x + o[0], p.pos.y + o[1], p.pos.z + o[2]); cam.yaw = o[3] * (float)(PI / 180.0); cam.pitch = o[4] * (float)(PI / 180.0); cam.roll = 0; cam.fov = set.fov;
      return;
    }
  }
  // a menu (the journal) opened in third person: the view comes in to your eyes and you read it in your hands, the
  // physical book as in first person (ui/book_ui.h; flat on the screen it was a different book); shut, it goes back out
  {
    const bool book = !s.split() && !p.dead && set.extra.value("bookMenus", true) && isBookScreen(s.app.topScreen());
    if (book && s.viewMode != 0 && st.bookView < 0) {
      st.bookView = s.viewMode;
      st.bookIn = s.viewMode == 3 ? 0.f : s.viewMode == 1 ? 2.6f : st.hasTp ? st.tpDist : 4.f;   // (from in front: straight in)
      s.viewMode = 0;
    } else if (!book && st.bookView >= 0) {
      if (s.viewMode == 0) { s.viewMode = st.bookView; st.hasTp = true; st.tpDist = 0.6f; st.hasShoulder = false; }   // (eases back out)
      st.bookView = -1; st.bookIn = 0;
    }
  }
  static thread_local std::mt19937 rng{1234};
  std::uniform_real_distribution<float> U(-0.5f, 0.5f);
  // view bobbing: one gentle dip with each step, a sway from side to side, a touch of roll and a little nod
  float bx = 0, by = 0, roll = 0, nod = 0;
  if (set.viewBob && p.bobAmt > 0.01f) {
    float ph = p.bob * 1.4f, sn = std::sin(ph), a = p.bobAmt;   // the legs' stride (render/char_layer.cpp): a dip as each foot comes down (sim/controller.cpp steps)
    bx = sn * 0.03f * a; by = -sn * sn * 0.05f * a; roll = sn * 0.0055f * a; nod = sn * sn * 0.006f * a;
  }
  if (p.hurtTilt != 0) { roll += p.hurtTilt; p.hurtTilt *= std::max(0.f, 1 - dt * 8); if (std::fabs(p.hurtTilt) < 0.002f) p.hurtTilt = 0; }
  float sx = 0, sy = 0;
  if (c.shakeAmt > 0) { sx = U(rng) * c.shakeAmt * 0.4f; sy = U(rng) * c.shakeAmt * 0.4f; c.shakeAmt = std::max(0.f, c.shakeAmt - dt * 1.5f); }
  float rx = std::cos(p.yaw), rz = -std::sin(p.yaw);
  float fov = set.fov + (p.sprinting ? 6.f : 0.f) + travelFovKick();   // (the drive's kick and the jump widen the view: render/travel_fx.h)
  if (c.bowPull > 0) fov -= std::min(1.f, c.bowPull) * 10;
  if (p.scoping) fov = set.fov * 0.1f;                       // through a spyglass: a tenth
  else if (st.zoomKey && !s.app.topScreen()) fov = set.fov * 0.25f;
  else if (st.visor && !s.app.topScreen()) fov = set.fov * 0.55f;   // (the analysis visor drawn in)
  if (!st.hasFov) { st.fov = fov; st.hasFov = true; }
  st.fov += (fov - st.fov) * std::min(1.f, dt * 8);
  bool seated = p.riding != 0;
  float ey = p.sleeping ? 0.45f : seated ? 1.0f : p.eye;
  // crouching, standing and swimming move your eyes smoothly; stepping up rises smoothly too
  if (!st.hasEy || p.sleeping || seated || p.dead || std::fabs(ey - st.ey) > 1.5f) { st.ey = ey; st.hasEy = true; }
  else st.ey += (ey - st.ey) * std::min(1.f, dt * (ey < st.ey ? 18.f : 11.f));
  float baseY = p.pos.y + st.ey;
  // up a step (stairs, slabs, a block's step-up): the view rises at a steady rate matched to the walk (about a stair's
  // slope), not an easing that starts and stops at each step; your own body goes with it (fpStepLag: render/char_layer.cpp)
  // (only on the ground: in a jump the view keeps up; sim/player.h viewRise)
  if (st.hasCamY && !p.flying && !seated) baseY = viewRise(baseY, st.camY, std::hypot(p.vel.x, p.vel.z), p.vel.y, p.onGround, dt);
  fpStepLag = baseY - (p.pos.y + st.ey);
  st.camY = baseY; st.hasCamY = true;
  cam.pos = glm::dvec3(p.pos.x + rx * bx + sx, baseY + by + sy, p.pos.z + rz * bx);
  cam.yaw = p.yaw; cam.pitch = p.pitch - nod; cam.roll = p.dead ? 0.6f : roll;
  cam.fov = st.fov;
  // getting into bed and lying in it (render/char_layer.cpp bedEyeWorld): the view from your own head as your body sits
  // on its edge, turns and lies down, and gets up again (immersive first person: what the others see, from your eyes)
  bool inBedView = false;
  if (vec3 be; s.viewMode == 0 && !s.split()) if (float byaw, brec; bedEyeWorld(be, byaw, brec)) {
    // (lying back, the eyes look up toward the foot of the bed; the mouse still looks about from there, down along your
    // body or up at the ceiling)
    if (!st.inBed) { st.inBed = true; st.bedPitch0 = p.pitch; }
    const float r = brec / (PI / 2), lying = std::clamp(0.85f + (p.pitch - st.bedPitch0), -0.1f, 1.5f);
    cam.pos = glm::dvec3(be); cam.yaw = byaw; cam.pitch = p.pitch * (1 - r) + lying * r; cam.roll = 0; st.hasCamY = false; inBedView = true;
  }
  if (!inBedView) st.inBed = false;
  if (st.bookIn > 0.01f) {   // coming in from behind to read the book (above): never through a wall
    const vec3 back = -lookVector(p.yaw, p.pitch);
    RayHit bh = raycastBlocks(w, cam.pos, back, st.bookIn + 0.25f);
    cam.pos += glm::dvec3(back) * (double)std::min(st.bookIn, bh.hit ? std::max(0.f, bh.dist - 0.25f) : st.bookIn);
    st.bookIn *= std::exp(-dt * 9.f);
  } else st.bookIn = 0;
  // leaning in over something (a lectern's book): along the line from your eyes to it, never through a wall
  {
    const float want = s.app.frame - st.leanFrame <= 1 && s.viewMode == 0 && !p.dead ? 1.f : 0.f;
    st.leanW += (want - st.leanW) * std::min(1.f, dt * 4.f);
    st.leanOff = vec3(0);
    if (st.leanW < 0.002f) st.leanW = 0;
    const glm::dvec3 d = st.leanTgt - cam.pos;
    const double dist = glm::length(d);
    if (st.leanW > 0 && s.viewMode == 0 && dist > 0.05 && dist < 8) {
      const vec3 dir = vec3(d / dist);
      double lean = std::clamp(dist - st.leanKeep, 0.0, 0.85);
      if (lean > 0) { RayHit h = raycastBlocks(w, cam.pos, dir, (float)lean + 0.25f); if (h.hit) lean = std::max(0.0, std::min(lean, (double)h.dist - 0.25)); }
      const float k = st.leanW * st.leanW * (3 - 2 * st.leanW);
      cam.pos += glm::dvec3(dir) * (lean * k);
      st.leanOff = dir * (float)(lean * k);
      const double rest = dist - lean;   // still far off: the view narrows (to 0.6 at most) as if you were near
      cam.fov *= 1.f - (1.f - (float)std::clamp((st.leanKeep + 0.15) / rest, 0.6, 1.0)) * k;
    }
  }
  // at the helm, the views past first person are a chase camera behind the hull (in front of it, the last), still in the
  // ship's own frame: the world outside turns round it (render/ship_outside_layer.cpp; sim/ship_fly.h)
  if (s.viewMode != 0 && !p.dead && !s.split() && atHelm(*s.level, p)) {
    const ShipFootprint fp = shipFootprint(*s.level);
    const double len = fp.hi.z - fp.lo.z, h = fp.hi.y - fp.lo.y, k = s.viewMode == 1 ? 0.42 : 0.62;
    const glm::dvec3 a = fp.anchor;
    if (s.viewMode == 3) { cam.pos = a + glm::dvec3(len * 0.35, h * 0.7 + 2.5, fp.lo.z - len * 0.45); cam.yaw = PI * 0.82f; cam.pitch = -0.16f; }   // (the nose, from a front quarter)
    else { cam.pos = a + glm::dvec3(0, h + 4.0 + len * 0.12 * k, fp.hi.z + len * k); cam.yaw = 0; cam.pitch = -0.2f; }
    cam.roll = 0;
    // the reference's chase camera: it keeps its own turn in the world outside and eases after the hull's, so the ship is
    // seen to turn and bank under the pilot's hand while the land, the sky and the traffic hold still (not a camera bolted
    // to the hull, which swings the whole world round with every touch of the stick)
    {
      ShipXform X;
      if (shipOuterXform(*s.level, X)) {
        const glm::dquat Rq = glm::normalize(glm::quat_cast(X.R));
        const glm::dquat Cl = glm::normalize(glm::quat_cast(glm::dmat3(glm::rotate(glm::dmat4(1), (double)cam.yaw, glm::dvec3(0, 1, 0)) *
                                                                       glm::rotate(glm::dmat4(1), (double)cam.pitch, glm::dvec3(1, 0, 0)))));
        const glm::dquat target = glm::normalize(Rq * Cl);
        if (!st.chaseQOk || glm::dot(st.chaseQ, target) < 0.5) { st.chaseQ = target; st.chaseQOk = true; }   // (first frame, or a jump: snap)
        st.chaseQ = glm::normalize(glm::slerp(st.chaseQ, target, 1.0 - std::exp(-(double)dt * 4.0)));    // (~0.25 s behind the hull)
        const glm::dquat lag = glm::normalize(glm::conjugate(Rq) * st.chaseQ * glm::conjugate(Cl));       // (the lag, in the ship's frame)
        const glm::dvec3 pivot(a.x, a.y + h * 0.5, (fp.lo.z + fp.hi.z) * 0.5);                             // (round the hull's middle)
        cam.pos = pivot + lag * (cam.pos - pivot);
        const glm::dmat3 C = glm::mat3_cast(glm::normalize(lag * Cl));
        const glm::dvec3 f = C * glm::dvec3(0, 0, -1);
        cam.pitch = (float)std::asin(std::clamp(f.y, -1.0, 1.0));
        cam.yaw = (float)std::atan2(-f.x, -f.z);
        const glm::dmat3 YP = glm::dmat3(glm::rotate(glm::dmat4(1), (double)cam.yaw, glm::dvec3(0, 1, 0)) * glm::rotate(glm::dmat4(1), (double)cam.pitch, glm::dvec3(1, 0, 0)));
        const glm::dmat3 Z = glm::transpose(YP) * C;
        cam.roll = (float)std::atan2(Z[0][1], Z[0][0]);
      } else st.chaseQOk = false;
    }
    // never under the land outside (a hillside behind the ship, a crater's rim before it): lifted clear of it, eased
    double oy = 0, gy = 0;
    const double lift = shipOuterGroundAt(*s.level, cam.pos, oy, gy) ? std::max(0.0, gy + 1.5 - oy) : 0.0;
    st.chaseLift += (float)((lift - st.chaseLift) * std::min(1.0, (double)dt * (lift > st.chaseLift ? 12.0 : 2.0)));
    cam.pos.y += st.chaseLift;
    return;
  }
  st.chaseQOk = false;   // (not at the helm's chase view: the next one starts fresh)
  vec3 L = lookVector(p.yaw, p.pitch);
  if (s.viewMode == 1 && !p.dead) {
    // over the shoulder: behind and off to one side, smoothly following
    int side = st.shoulderSide;
    glm::dvec3 h(cam.pos.x, p.pos.y + (seated ? 1.2f : p.eye) + 0.12f, cam.pos.z);
    RayHit sh = raycastBlocks(w, h, vec3(rx * side, 0, rz * side), 0.85f);
    double so = std::max(0.0, (sh.hit ? sh.dist : 0.75) - 0.2);
    glm::dvec3 o(h.x + rx * side * so, h.y, h.z + rz * side * so);
    RayHit bh = raycastBlocks(w, o, -L, 2.9f);
    double dist = std::max(0.4, (bh.hit ? bh.dist : 2.6) - 0.25);
    glm::dvec3 tgt = o - glm::dvec3(L) * dist;
    double k = st.hasShoulder ? std::min(1.f, dt * 14) : 1;
    if (!st.hasShoulder) st.shoulder = tgt;
    st.shoulder += (tgt - st.shoulder) * k;
    if (bh.hit && glm::length(st.shoulder - o) > dist + 0.05) st.shoulder = tgt;
    st.hasShoulder = true;
    cam.pos = st.shoulder; cam.roll = 0;
    return;
  }
  st.hasShoulder = false;
  if (s.viewMode >= 2 && !p.dead) {
    bool front = s.viewMode == 3;
    float d = front ? 1.f : -1.f;
    glm::dvec3 h(cam.pos.x, p.pos.y + (seated ? 1.2f : p.eye), cam.pos.z);
    // playtests (--smoke-script setting camOrbit, degrees): the camera swung round you, for a three-quarter look at the body
    const float orbit = set.extra.is_object() ? glm::radians(set.extra.value("camOrbit", 0.f)) : 0.f;
    if (orbit != 0) L = lookVector(p.yaw + orbit, p.pitch);
    const float far = set.extra.is_object() ? std::clamp(set.extra.value("camDist", 4.f), 0.8f, 4.f) : 4.f;   // (playtests: a closer look)
    if (set.extra.is_object()) h.y -= std::clamp(set.extra.value("camLower", 0.f), 0.f, 1.5f);   // (playtests: swung round a point lower on the body)
    // the camera has a size: the middle ray and four spread round it (a quarter block apart at the far end), so it can't
    // slip out between two blocks that meet at a corner; and it comes in as near as the wall is (it was held 0.6 out: a
    // wall nearer than that, or a corner slipped past, put the camera inside the ship's wall, the next room showing)
    const vec3 dir = L * d;
    vec3 u = glm::cross(dir, vec3(0, 1, 0));
    u = glm::length(u) > 1e-3f ? glm::normalize(u) : vec3(1, 0, 0);
    const vec3 v = glm::cross(u, dir);
    float want = far - 0.25f;
    static const float OFF[5][2] = {{0, 0}, {1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (const auto& o : OFF) {
      const vec3 rd = glm::normalize(dir * far + (u * o[0] + v * o[1]) * 0.25f);
      const RayHit hit = raycastBlocks(w, h, rd, far + 0.2f);
      if (hit.hit) want = std::min(want, hit.dist * glm::dot(rd, dir) - 0.25f);
    }
    want = std::max(0.1f, want);
    if (!st.hasTp) { st.tpDist = want; st.hasTp = true; }
    st.tpDist = std::min(want, st.tpDist + (want - st.tpDist) * std::min(1.f, dt * 5));
    cam.pos = h + glm::dvec3(L * d * st.tpDist);
    if (front) { cam.yaw = p.yaw + PI; cam.pitch = -p.pitch; }
    cam.yaw += orbit;
    cam.roll = 0;
  } else st.hasTp = false;
}

vec3 cameraLeanOffset(GameSession& s) { return s.player ? stateOf(s).leanOff : vec3(0); }
bool localSitOn(GameSession& s, int x, int y, int z) { PlayerController* c = localController(s); return c && c->sitOn(x, y, z); }

} // namespace dq
