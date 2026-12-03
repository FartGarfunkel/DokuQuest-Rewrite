// ui/world_screens.cpp — see world_screens.h
#include "ui/world_screens.h"
#include "ui/screen_apps.h"
#include "ui/screen.h"
#include "ui/theme.h"
#include "client/app.h"
#include "client/session.h"
#include "client/play.h"
#include "audio/audio.h"
#include "assets/prop_lowpoly.h"
#include "core/registry.h"
#include "sim/player.h"
#include "sim/level.h"
#include "sim/physics.h"
#include "sim/shipcomp.h"
#include "sim/way_net.h"
#include "world/world.h"
#include "world/shapes.h"
#include "world/placement.h"
#include <imgui.h>
#include <imgui_internal.h>
#include <imgui_stdlib.h>
#include <SDL.h>
#include <map>
#include <tuple>

namespace dq {

namespace {

constexpr float REACH = 3.6f;        // how far from your eyes a screen can be pointed at
constexpr i8 WORK_SCREEN = 20;       // Player::stationKind while you use a screen (char_layer: the arm reaches on a touch)

struct Site {
  bool ok = false;
  ivec3 pos{0}; int idx = 0;
  SiteKind kind = SiteKind::Computer;
  ScreenFace face;                   // relative to the block's low corner
  vec2 px{0};                        // its picture's size
  std::string stall;
  u32 npc = 0;                       // a settler's talk sheet: theirs (no block; its face set where they stood when it came up)
  bool same(const Site& o) const { return ok && o.ok && pos == o.pos && idx == o.idx && npc == o.npc; }
};
using Key = std::tuple<int, int, int, int>;
Key keyOf(const Site& s) { return s.npc ? Key{INT32_MIN, (int)(s.npc & 0x7fffffff), 0, -7} : Key{s.pos.x, s.pos.y, s.pos.z, s.idx}; }

// the face of a cube block's front (the breaker panel, a power board, the waystation's stalls): the screen in its picture
// (26 x 22 of its 32, a pixel above the middle) on the face its front is drawn on
bool frontFace(const World& w, ivec3 p, const BlockDef& b, ScreenFace& f) {
  static const int FACING_FACE[4] = {4, 0, 5, 1}, D6_FACE[6] = {3, 2, 5, 4, 1, 0};
  static const ivec3 N[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
  const u8 meta = w.getMeta(p.x, p.y, p.z);
  const int face = b.has("facing6") ? D6_FACE[std::min(5, meta & 7)] : FACING_FACE[meta & 3];
  const vec3 n = vec3(N[face]);
  const vec3 up = std::fabs(n.y) > 0.5f ? vec3(0, 0, -1) : vec3(0, 1, 0);
  const vec3 right = glm::normalize(glm::cross(up, n));
  f.c = vec3(0.5f, 0.5f, 0.5f) + n * 0.504f + (std::fabs(n.y) > 0.5f ? vec3(0) : vec3(0, 1.f / 32, 0));
  f.right = right * (13.f / 32); f.up = up * (11.f / 32);
  return true;
}

vec2 pictureSize(const ScreenFace& f) {
  // pixels a block across, so the letters are sharp from close in; a big face (a cube block's whole front) no wider than
  // 360, so its letters stay big enough to read from where you stand
  const float w = glm::length(f.right) * 2, h = glm::length(f.up) * 2;
  const float k = std::min(780.f, 360.f / std::max(0.05f, w));
  return vec2(std::max(120.f, std::round(w * k)), std::max(90.f, std::round(h * k)));
}

// the screens a block carries (none: not a screen)
void sitesOf(const World& w, ivec3 p, std::vector<Site>& out) {
  const BlockId id = w.getBlock(p.x, p.y, p.z);
  if (!id) return;
  const BlockDef& b = reg().block(id);
  const std::string lp = b.str("lowpoly");
  const auto& S = propScreens(lp);
  if (!S.empty()) {
    const WorldShapeNb nb(w, p.x, p.y, p.z);
    const mat4 cell = propCellMatrix(w.placeRec(p.x, p.y, p.z), sinkOffset(id, nb), propMeta(b.has("facing6"), w.getMeta(p.x, p.y, p.z)));
    for (size_t i = 0; i < S.size(); i++) {
      Site s; s.ok = true; s.pos = p; s.idx = (int)i;
      const int k = S[i].kind;   // (assets/prop_lowpoly.h PropScreen kinds)
      s.kind = lp == "helm_console" ? (k == 3 ? SiteKind::HelmNav : k == 1 ? SiteKind::HelmStatus : SiteKind::HelmPower)
             : k == 5 ? SiteKind::Computer : k == 1 ? SiteKind::Kiosk : k == 2 ? SiteKind::PowerBoard : k == 3 ? SiteKind::HelmNav
             : k == 6 ? SiteKind::Scan : k == 7 ? SiteKind::Holo : k == 8 ? SiteKind::Fab : k == 9 ? SiteKind::Repair : k == 10 ? SiteKind::StarMap : SiteKind::Terminal;
      s.face = screenFaceOf(cell, S[i].c, S[i].right, S[i].up);
      s.px = pictureSize(s.face);
      out.push_back(s);
    }
    return;
  }
  if (b.has("waystone") && !b.has("statueUpper")) {   // a waystone's holo, hung before its shaft under the address ring (sim/way_net.h)
    Site s; s.ok = true; s.pos = p; s.kind = SiteKind::Waystone;
    wayHoloFace(w.getMeta(p.x, p.y, p.z) & 3, s.face.c, s.face.right, s.face.up);
    s.px = pictureSize(s.face);
    out.push_back(s);
    return;
  }
  if (!lp.empty()) return;   // (a prop with no screen: the breaker's lever, worked by hand as ever)
  Site s; s.ok = true; s.pos = p;
  const std::string ss = b.str("shipScreen");
  if (b.has("breakerPanel")) s.kind = SiteKind::Breaker;
  else if (ss == "power") s.kind = SiteKind::PowerBoard;
  else if (ss == "status") s.kind = SiteKind::Kiosk;
  else if (ss == "log") s.kind = SiteKind::Terminal;
  else if (b.has("tradeTerminal") || b.has("fuelDepot") || b.has("shipyard")) { s.kind = SiteKind::Trade; s.stall = b.has("fuelDepot") ? "depot" : b.has("shipyard") ? "shipyard" : "terminal"; }
  else if (b.has("jobBoard")) s.kind = SiteKind::Jobs;
  else if (b.str("holo") == "globe") {   // a star table's top (the kit's, not a prop): its map, the galaxy's holo over it
    static const float ANG[4] = {0.f, -PI * 0.5f, PI, PI * 0.5f};
    const float a = ANG[w.getMeta(p.x, p.y, p.z) & 3];
    s.kind = SiteKind::StarMap;
    s.face.c = vec3(0.5f, 0.6f, 0.5f);
    s.face.right = vec3(std::cos(a), 0, -std::sin(a)) * 0.3f; s.face.up = -vec3(std::sin(a), 0, std::cos(a)) * 0.3f;
    s.px = pictureSize(s.face);
    out.push_back(s);
    return;
  }
  else if (b.str("holo") == "panel") {   // a holo panel's sheet, where render/holo_layer.cpp hangs it off the wall
    static const float ANG[4] = {0.f, -PI * 0.5f, PI, PI * 0.5f};
    const float a = ANG[w.getMeta(p.x, p.y, p.z) & 3];
    const vec3 n(std::sin(a), 0, std::cos(a));
    s.kind = SiteKind::Holo;
    s.face.c = vec3(0.5f, 0.58f, 0.5f) - n * 0.375f + n * 0.004f;
    s.face.right = vec3(std::cos(a), 0, -std::sin(a)) * 0.43f; s.face.up = vec3(0, 0.43f * 0.75f, 0);
    s.px = pictureSize(s.face);
    out.push_back(s);
    return;
  }
  else return;
  frontFace(w, p, b, s.face);
  s.px = pictureSize(s.face);
  out.push_back(s);
}

struct WS {
  std::vector<ivec3> near;                 // blocks with screens about you (scanned a few times a second)
  u64 scanFrame = 0; ivec3 scanAt{INT32_MIN};
  std::map<Key, ScreenState> states;       // each screen's app, choice and scroll (kept while you're about)
  std::map<Key, ScreenState> others;       // the others' screens as they use them
  Site point; vec2 pointUV{-1};            // the screen under the crosshair (not taken)
  bool engaged = false; Site eng; vec2 ptr{-1};   // the screen taken, and the fingertip on it (picture pixels)
  std::vector<std::pair<Site, vec2>> shown;       // painted live this frame: the taken one, the pointed one, the others' (with their fingers)
  std::vector<int> shownOwner;                    // 0 yours, else the other player's id
  int injectUse = 0;                       // frames: a use left to the world
  double now = 0;
  int typedKeysLast = 0;
};
WS& G() { static WS w; return w; }

ScreenState& stateOf(const Site& s) {
  ScreenState& st = G().states[keyOf(s)];
  if (st.kind != s.kind) { st = ScreenState(); st.kind = s.kind; }
  return st;
}

AppCtx ctxOf(GameSession& s, const Site& site, bool remote) {
  AppCtx c; c.s = &s; c.pos = site.pos; c.stall = site.stall; c.remote = remote; c.usingPad = s.app.input.usingPad(); c.npc = site.npc;
  if (site.kind == SiteKind::Computer && s.level && s.player) c.hasComp = compNear(*s.level, s.player->realm, site.pos, c.comp);
  return c;
}

// one pass of the screen's app: lay out (and press) without drawing
TouchUi pass(GameSession& s, const Site& site, ScreenState& st, vec2 ptr, bool tap) {
  TouchUi ui; ui.size = site.px; ui.ptr = ptr; ui.tap = tap; ui.time = G().now;
  AppCtx c = ctxOf(s, site, false);
  ui.begin();
  drawScreenApp(ui, st, c);
  return ui;
}

// the line from your eyes (the camera's, in first person: it leans in with you)
void eyeRay(GameSession& s, glm::dvec3& o, vec3& d) {
  Player& p = *s.player;
  if (s.viewMode == 0) o = s.frame.cam.pos; else o = glm::dvec3(p.pos) + glm::dvec3(0, p.eye, 0);
  d = lookVector(p.yaw, p.pitch);
}

// the nearest screen the line meets within reach, not behind a wall
bool pick(GameSession& s, glm::dvec3 o, vec3 d, Site& out, vec2& uv, float margin = 0.f) {
  World& w = s.world();
  float best = REACH;
  bool got = false;
  for (const ivec3& p : G().near) {
    std::vector<Site> S; sitesOf(w, p, S);
    for (const Site& site : S) {
      vec2 u; float t;
      const vec3 lo = vec3(o - glm::dvec3(site.pos));
      if (!screenRayHit(site.face, lo, d, u, t, margin) || t > best) continue;
      if (margin <= 0 && (u.x < 0 || u.y < 0 || u.x > 1 || u.y > 1)) continue;
      const RayHit h = raycastBlocks(w, o, d, t);
      if (h.hit && h.dist < t - 0.06f && h.block != site.pos) {   // (behind something: a hull piece reaching over its cell is part of it)
        const BlockDef& hb = reg().block(w.getBlock(h.block.x, h.block.y, h.block.z));
        if ((hb.str("lowpoly").empty() && hb.key != "sk_hull_cell") || glm::length(vec3(h.block - site.pos)) > 1.5f) continue;   // (a fitting flushed into the measured wall: its screen inside the hull cell it's set in)
      }
      best = t; out = site; uv = u; got = true;
    }
  }
  return got;
}

void sound(GameSession& s, const char* name, vec3 at, float vol, float pitch) { if (s.app.audio) s.app.audio->playAt(name, at, 10, vol, pitch); }

// where the hand goes for a touch at uv: the fist just below and to the right of the spot, off the glass, so a finger
// from it is on the spot and the hand doesn't cover what you press (the body's rig puts the fist there: render/char_layer.cpp)
vec3 fistAt(const Site& s, vec2 uv) {
  return vec3(s.pos) + screenPoint(s.face, uv) + screenNormal(s.face) * 0.035f + glm::normalize(s.face.right) * 0.045f - glm::normalize(s.face.up) * 0.075f;
}

// a touch: the arm reaches there (others see it), the tap sounds
void touch(GameSession& s, const Site& site, vec2 ptrPx) {
  Player& p = *s.player;
  const vec2 uv = ptrPx / site.px;
  const vec3 at = fistAt(site, uv);
  p.stationKind = WORK_SCREEN; p.workAt = at; p.workTap++;
  sound(s, "click", at, 0.55f, 1.75f);
}

class WorldScreenScene;
WorldScreenScene* g_scene = nullptr;

// ---- the screen taken: the fingertip, the lean, the keys ----
class WorldScreenScene : public Screen {
public:
  explicit WorldScreenScene(Site s, int app, bool typing) : site(std::move(s)) { startApp = app; startTyping = typing; }
  const char* id() const override { return "world_screen"; }
  bool pausesGame() const override { return false; }
  bool wantsMouse() const override { return false; }
  void onOpen(App& a) override {
    g_scene = this; WS& g = G(); g.engaged = true; g.eng = site; bornFrame = a.frame;
    ScreenState& st = stateOf(site);
    if (startApp >= 0) { st.app = startApp; st.sel = 0; st.scroll = 0; }
    st.typing = startTyping;
    if (a.session && a.session->player) {
      Player& p = *a.session->player;
      p.stationKind = WORK_SCREEN; p.workAt = vec3(site.pos) + site.face.c;
      sound(*a.session, "click", p.workAt, 0.35f, 1.2f);
      // turn to it if it was taken from elsewhere (its keyboard, the helm's seat): the eyes go to its middle
      glm::dvec3 o; vec3 d; eyeRay(*a.session, o, d);
      vec2 uv; float t;
      if (!screenRayHit(site.face, vec3(o - glm::dvec3(site.pos)), d, uv, t, 0.f)) aimTo = vec2(0.5f);
    }
  }
  void onClose(App& a) override {
    WS& g = G();
    if (a.session && a.session->player) {
      Player& p = *a.session->player;
      if (p.stationKind == WORK_SCREEN) p.stationKind = -1;
      ScreenState& st = stateOf(site);
      if (st.srcLoaded && st.kind == SiteKind::Computer && a.session->level) {   // the program kept (as the old screen did on closing)
        AppCtx c = ctxOf(*a.session, site, false);
        if (c.hasComp) compActOrSend(*a.session->level, p, json{{"op", "save"}, {"x", c.comp.x}, {"y", c.comp.y}, {"z", c.comp.z}, {"src", st.src}});
        st.srcLoaded = false;
      }
      st.typing = false;
      a.session->uiWantsText = false;
    }
    if (noMouse) { ImGui::GetIO().ConfigFlags &= ~ImGuiConfigFlags_NoMouse; noMouse = false; }
    g.engaged = false; g.eng = Site(); if (g_scene == this) g_scene = nullptr;
  }
  bool onBack(App& a) override {
    ScreenState& st = stateOf(site);
    if (st.typing && currentApp(st) == SApp::Prog && a.input.usingPad()) { st.typing = false; return true; }   // (the pad's keyboard put away first)
    return false;
  }
  void update(App& a, double dt) override {
    GameSession* s = a.session.get();
    if (!s || !s->player || s->player->dead) { a.popScreen(); return; }
    Player& p = *s->player;
    Input& in = a.input;
    WS& g = G();
    // still there?
    if (site.npc) {   // (a settler's sheet: while they're there)
      Entity* e = s->level ? s->level->entity(site.npc) : nullptr;
      if (!e || e->removed) { a.popScreen(); return; }
      g.eng = site;
    } else {
      std::vector<Site> S; sitesOf(s->world(), site.pos, S);
      bool found = false; for (const Site& x : S) if (x.idx == site.idx && x.kind == site.kind) { site.face = x.face; site.px = x.px; found = true; }
      if (!found) { a.popScreen(); return; }
      g.eng = site;
    }
    ScreenState& st = stateOf(site);
    const vec3 mid = vec3(site.pos) + site.face.c;
    const float far = glm::distance(vec3(p.pos) + vec3(0, p.eye, 0), mid);
    if (far > std::max(REACH + 1.f, reachAtOpen + 0.5f)) { a.popScreen(); return; }
    // stepping away (the walk keys, the left stick) lets it go; not while the keys are typing to it
    const vec2 mv = in.moveAxis();
    const bool typingKeys = st.typing && appTakesTyping(st) && !in.usingPad();
    if ((!typingKeys && glm::length(mv) > 0.5f) || (!typingKeys && in.pressed(Act::Sneak))) { a.popScreen(); return; }   // (not a jump: the pad's A is the press)
    // the lean: the eyes ease in toward it, stopping short so it fills a good part of the view
    const float wide = glm::length(site.face.right) * 2;
    cameraLeanTo(*s, glm::dvec3(site.pos) + glm::dvec3(site.face.c), std::clamp(wide * 1.05f, 0.38f, 1.f));
    // the fingertip: the view moves it (the mouse a little finer than looking about), the d-pad steps between buttons
    const float oldYaw = p.yaw, oldPitch = p.pitch;
    vec2 look = in.lookDelta() * (in.usingPad() ? 0.45f : 0.6f);
    if (aimTo.x >= 0) {   // (turning to it when taken from elsewhere: eased)
      glm::dvec3 o; vec3 d; eyeRay(*s, o, d);
      const vec3 tgt = vec3(glm::dvec3(site.pos) + glm::dvec3(screenPoint(site.face, aimTo)) - o);
      const vec3 dir = glm::normalize(tgt);
      const float wy = std::atan2(-dir.x, -dir.z), wp = std::asin(std::clamp(dir.y, -1.f, 1.f));
      float dy = wy - p.yaw; while (dy > PI) dy -= 2 * PI; while (dy < -PI) dy += 2 * PI;
      const float k = std::min(1.f, (float)dt * 9.f);
      p.yaw += dy * k; p.pitch += (wp - p.pitch) * k;
      if (std::fabs(dy) < 0.01f && std::fabs(wp - p.pitch) < 0.01f) aimTo = vec2(-1);
      look = vec2(0);
    }
    p.yaw -= look.x; p.pitch = std::clamp(p.pitch - look.y, -1.55f, 1.55f);
    TouchUi lay = pass(*s, site, st, g.ptr, false);   // (this frame's buttons, for the d-pad)
    const ivec2 nav = in.usingPad() ? in.navStep() : ivec2(0);
    if (nav != ivec2(0) && !(st.typing && currentApp(st) == SApp::Prog)) {
      const vec2 from = g.ptr.x >= 0 ? g.ptr : site.px * 0.5f;
      const int to = touchNearest(lay.buttons, from, vec2(nav));
      if (to >= 0) { for (const TouchButton& b : lay.buttons) if (b.id == to) aimTo = ((b.lo + b.hi) * 0.5f) / site.px; }
      else if (nav.y != 0) st.scroll = std::max(0.f, st.scroll + nav.y);   // (past a list's end: it scrolls)
    }
    glm::dvec3 o; vec3 d; eyeRay(*s, o, d);
    vec2 uv; float t;
    const bool on = screenRayHit(site.face, vec3(o - glm::dvec3(site.pos)), d, uv, t, 0.6f);
    const bool inside = on && uv.x >= 0 && uv.y >= 0 && uv.x <= 1 && uv.y <= 1;
    if (!inside && aimTo.x < 0) {
      if (in.usingPad() || typingKeys) { p.yaw = oldYaw; p.pitch = oldPitch; }   // (the pad's fingertip stays on the screen)
      else { offFor += dt; if (!on || offFor > 0.3) { a.popScreen(); return; } }   // (looked away: let go)
    } else offFor = 0;
    if (inside) g.ptr = uv * site.px;
    p.stationKind = WORK_SCREEN;
    p.workAt = fistAt(site, glm::clamp(g.ptr / site.px, vec2(0), vec2(1)));
    p.screenApp = (u8)(st.app + 1); p.screenSel = (u8)std::clamp(st.sel, 0, 255); p.screenScroll = (u8)std::clamp((int)st.scroll, 0, 255);
    // LB / RB: its apps
    if (in.padButtonPressed(4)) { screenAppStep(st, -1); sound(*s, "click", mid, 0.3f, 1.4f); }
    if (in.padButtonPressed(5)) { screenAppStep(st, 1); sound(*s, "click", mid, 0.3f, 1.4f); }
    // the wheel, or a drag with a button held, scrolls
    if (in.wheel() != 0) st.scroll = std::max(0.f, st.scroll - in.wheel() * 2.f);
    if ((in.down(Act::Use) || in.down(Act::Attack)) && g.ptr.y >= 0) { if (dragFrom >= 0) st.scroll = std::max(0.f, st.scroll + (dragFrom - g.ptr.y) / 15.f); dragFrom = g.ptr.y; }
    else dragFrom = -1;
    // a press: use, attack, A
    const bool tap = inside && a.frame > bornFrame + 1 && (in.pressed(Act::Use) || in.pressed(Act::Attack) || in.padButtonPressed(0));   // (not the press that took it)
    if (tap) {
      TouchUi ui = pass(*s, site, st, g.ptr, true);
      touch(*s, site, g.ptr);
      if (ui.passUse) { G().injectUse = 2; a.popScreen(); return; }
      if (st.wantClose) { st.wantClose = false; a.popScreen(); return; }   // (the sheet's Goodbye)
      if (st.wantType) { st.wantType = false; st.typing = true; }
    }
    if (in.padButtonPressed(3) && currentApp(st) == SApp::Prog) st.typing = !st.typing;   // Y: the pad's keyboard
    // the keyboard: the program being written (PROG: the hidden box in draw), or keys to the running program (RUN)
    if (!in.usingPad() && appTakesTyping(st)) st.typing = true;
    s->uiWantsText = st.typing && appTakesTyping(st);
    if (st.typing && currentApp(st) == SApp::Run) {
      AppCtx c = ctxOf(*s, site, false);
      if (c.hasComp && s->level) {
        auto send = [&](u16 k) { compActOrSend(*s->level, p, json{{"op", "key"}, {"x", c.comp.x}, {"y", c.comp.y}, {"z", c.comp.z}, {"key", (int)k}}); };
        for (unsigned char ch : in.typed) if (ch >= 0x20 && ch < 0x7f) send(ch);
        const std::pair<SDL_Scancode, u16> K[] = {{SDL_SCANCODE_RETURN, 0x11}, {SDL_SCANCODE_KP_ENTER, 0x11}, {SDL_SCANCODE_BACKSPACE, 0x10}, {SDL_SCANCODE_DELETE, 0x13},
                                                  {SDL_SCANCODE_UP, 0x80}, {SDL_SCANCODE_DOWN, 0x81}, {SDL_SCANCODE_LEFT, 0x82}, {SDL_SCANCODE_RIGHT, 0x83}};
        for (auto& [sc, k] : K) if (in.keyPressed(sc)) send(k);
      }
    }
  }
  void draw(App& a) override {
    GameSession* s = a.session.get();
    if (!s || !s->player) return;
    ScreenState& st = stateOf(site);
    // the program typed through a text box of the interface's own (out of sight): every key, the cursor, the pad's
    // on-screen keyboard; the screen in the world shows the text and the cursor
    if (st.typing && currentApp(st) == SApp::Prog && st.srcLoaded) {
      ImGui::SetNextWindowPos(ImVec2(0, (float)a.height - 2), ImGuiCond_Always);
      ImGui::SetNextWindowSize(ImVec2(4, 2), ImGuiCond_Always);
      ImGui::SetNextWindowBgAlpha(0);
      ImGui::Begin("##wscr-type", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoFocusOnAppearing);
      if (st.src != lastSrc && boxActive) { ImGui::ClearActiveID(); boxActive = false; }   // (changed from the screen: Example)
      if (!boxActive) ImGui::SetKeyboardFocusHere();
      ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NoMouse; noMouse = true;   // (the presses are the screen's: a click mustn't take the keys from the box)
      ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 0.f);
      ImGui::InputTextMultiline("##wscr-src", &st.src, ImVec2(4, 2), ImGuiInputTextFlags_AllowTabInput);
      ImGui::PopStyleVar();
      const bool was = boxActive;
      boxActive = ImGui::IsItemActive();
      if (ImGuiInputTextState* ts = ImGui::GetInputTextState(ImGui::GetItemID())) if (boxActive) {
        if (!was) ts->ClearSelection();   // (taken by the keys: nothing selected, so a letter typed adds, never replaces it all)
        st.cursor = ts->GetCursorPos();
      }
      lastSrc = st.src;
      ImGui::End();
    } else {
      if (boxActive) boxActive = false;
      if (noMouse) { ImGui::GetIO().ConfigFlags &= ~ImGuiConfigFlags_NoMouse; noMouse = false; }
    }
    // a line of hints at the foot of the view
    const float z = ui::Z();
    const bool pad = a.input.usingPad();
    std::string hint = pad ? "A press  \xC2\xB7  B step back  \xC2\xB7  LB / RB apps" : "Click to press  \xC2\xB7  Esc or look away to step back";
    if (currentApp(st) == SApp::Prog) hint += pad ? (st.typing ? "  \xC2\xB7  B keyboard away" : "  \xC2\xB7  Y type") : "  \xC2\xB7  type to write the program";
    if (currentApp(st) == SApp::Run && !pad) hint += "  \xC2\xB7  keys go to the program";
    ImDrawList* fg = ImGui::GetForegroundDrawList();
    const ImVec2 ts = ui::textSize(ui::F_MID, hint.c_str());
    const ImVec2 at(a.width * 0.5f - ts.x * 0.5f, a.height - ts.y - 132 * z);   // (over the hotbar and the hearts)
    fg->AddRectFilled(ImVec2(at.x - 8 * z, at.y - 4 * z), ImVec2(at.x + ts.x + 8 * z, at.y + ts.y + 4 * z), IM_COL32(0, 0, 0, 110), 4 * z);
    ui::text(fg, ui::F_MID, at, IM_COL32(220, 235, 225, 230), hint.c_str());
  }
  Site site;
  int startApp = -1; bool startTyping = false;
  vec2 aimTo{-1};
  float reachAtOpen = 0;
  double offFor = 0; float dragFrom = -1;
  bool boxActive = false, noMouse = false; std::string lastSrc;
  u64 bornFrame = 0;
};

void engage(App& a, const Site& site, int app, bool typing) {
  if (!a.session || !a.session->player) return;
  auto sc = std::make_unique<WorldScreenScene>(site, app, typing);
  const Player& p = *a.session->player;
  sc->reachAtOpen = glm::distance(vec3(p.pos) + vec3(0, p.eye, 0), vec3(site.pos) + site.face.c);
  a.pushScreen(std::move(sc));
}

// the nearest block within r of `from` that is a screen of this kind (the monitor by a computer, the helm by its seat)
bool nearestSite(GameSession& s, vec3 from, int r, SiteKind kind, Site& out) {
  World& w = s.world();
  const ivec3 c = ivec3(glm::floor(from));
  float best = 1e9f;
  for (int x = c.x - r; x <= c.x + r; x++) for (int y = c.y - r; y <= c.y + r; y++) for (int z = c.z - r; z <= c.z + r; z++) {
    const BlockId id = w.getBlock(x, y, z);
    if (!id) continue;
    const BlockDef& b = reg().block(id);
    if (b.str("lowpoly").empty() && !b.has("waystone") && !b.has("breakerPanel") && b.str("shipScreen").empty() && !b.has("tradeTerminal") && !b.has("fuelDepot") && !b.has("shipyard") && !b.has("jobBoard") && b.str("holo") != "panel" && b.str("holo") != "globe") continue;
    std::vector<Site> S; sitesOf(w, ivec3(x, y, z), S);
    for (const Site& si : S) if (si.kind == kind) { const float d = glm::distance(vec3(si.pos) + si.face.c, from); if (d < best) { best = d; out = si; } }
  }
  return best < 1e8f;
}

}  // namespace

bool worldScreensOn(App& a) {
  return a.settings.extra.value("worldScreens", true) && a.session && !a.session->split() && a.session->player;
}

void worldScreensTick(GameSession& s, double dt) {
  WS& g = G();
  (void)dt;
  g.now = s.app.time;
  g.shown.clear(); g.shownOwner.clear(); g.point = Site(); g.pointUV = vec2(-1);
  if (!s.player || !s.level || !worldScreensOn(s.app)) return;
  Player& p = *s.player;
  World& w = s.world();
  // the blocks with screens about you
  const ivec3 at = ivec3(glm::floor(p.pos));
  if (s.app.frame >= g.scanFrame + 12 || glm::length(vec3(at - g.scanAt)) > 2) {
    g.scanFrame = s.app.frame; g.scanAt = at; g.near.clear();
    const int R = 6;
    for (int x = at.x - R; x <= at.x + R; x++) for (int y = at.y - 3; y <= at.y + 4; y++) for (int z = at.z - R; z <= at.z + R; z++) {
      const BlockId id = w.getBlock(x, y, z);
      if (!id) continue;
      const BlockDef& b = reg().block(id);
      const bool screen = !propScreens(b.str("lowpoly")).empty() || (b.has("waystone") && !b.has("statueUpper")) || b.has("breakerPanel") || !b.str("shipScreen").empty() || b.has("tradeTerminal") || b.has("fuelDepot") || b.has("shipyard") || b.has("jobBoard") || b.str("holo") == "panel" || b.str("holo") == "globe";
      if (screen) g.near.push_back(ivec3(x, y, z));
    }
  }
  // the screen taken
  if (g.engaged && g.eng.ok) { g.shown.push_back({g.eng, g.ptr}); g.shownOwner.push_back(0); }
  // the screen under the crosshair (none while a menu is up, or the one taken)
  else if (!s.app.topScreen() && !p.dead && s.viewMode != 3) {
    glm::dvec3 o; vec3 d; eyeRay(s, o, d);
    vec2 uv;
    if (pick(s, o, d, g.point, uv)) {
      g.pointUV = uv;
      g.shown.push_back({g.point, uv * g.point.px}); g.shownOwner.push_back(0);
    }
    if (p.stationKind == WORK_SCREEN) p.stationKind = -1;
  }
  // the others' screens as they use them (their arm, their app, their choice)
  for (auto& e : s.level->entities()) {
    if (!e || e.get() == s.player || e->removed || !e->isPlayer() || e->realm != p.realm) continue;
    Player& o = *static_cast<Player*>(e.get());
    if (o.stationKind != WORK_SCREEN || !o.screenApp) continue;
    if (glm::distance(o.pos, p.pos) > 24) continue;
    const ivec3 c = ivec3(glm::floor(o.workAt));
    Site found; vec2 uv(-1); float best = 0.08f;
    for (int dx = -1; dx <= 1; dx++) for (int dy = -1; dy <= 1; dy++) for (int dz = -1; dz <= 1; dz++) {
      std::vector<Site> S; sitesOf(w, c + ivec3(dx, dy, dz), S);
      for (const Site& si : S) {   // (their fingertip's spot: on which face, where)
        const vec3 tip = o.workAt - glm::normalize(si.face.right) * 0.045f + glm::normalize(si.face.up) * 0.075f;   // (their fist is off to the side of the spot: fistAt)
        const vec3 n = screenNormal(si.face), q = tip - vec3(si.pos) - si.face.c;
        const float off = std::fabs(glm::dot(q, n));
        if (off > best) continue;
        const vec2 u((glm::dot(q, si.face.right) / glm::dot(si.face.right, si.face.right) + 1) * 0.5f, (1 - glm::dot(q, si.face.up) / glm::dot(si.face.up, si.face.up)) * 0.5f);
        if (u.x < -0.05f || u.y < -0.05f || u.x > 1.05f || u.y > 1.05f) continue;
        best = off; found = si; uv = u;
      }
    }
    if (!found.ok) continue;
    bool mine = false; for (auto& [si, pt] : g.shown) if (si.same(found)) mine = true;
    if (mine) continue;   // (yours takes it: the same records, so the same picture)
    ScreenState& st = g.others[keyOf(found)];
    st.kind = found.kind; st.app = o.screenApp - 1; st.sel = o.screenSel; st.scroll = o.screenScroll;
    g.shown.push_back({found, uv * found.px}); g.shownOwner.push_back(o.id ? (int)o.id : 1);
  }
}

bool worldScreensTakePress(GameSession& s, bool use, bool attack) {
  WS& g = G();
  if (!(use || attack) || !g.point.ok || g.engaged || !worldScreensOn(s.app)) return false;
  const Site site = g.point;
  ScreenState& st = stateOf(site);
  const vec2 ptr = g.pointUV * site.px;
  TouchUi ui = pass(s, site, st, ptr, true);
  if (ui.passUse) { if (use) { touch(s, site, ptr); return false; } return true; }   // (the world's use of the block: the breaker thrown)
  touch(s, site, ptr);
  if (site.kind == SiteKind::Breaker) return !use;   // (a one-button panel: nothing to take; its use is the world's, as ever)
  g.ptr = ptr;
  engage(s.app, site, -1, false);
  if (st.wantType) { st.wantType = false; st.typing = true; }
  return true;
}

bool worldScreensInjectUse() { WS& g = G(); if (g.injectUse > 0) { g.injectUse--; return true; } return false; }
bool worldScreenPointing() { return G().point.ok && !G().engaged; }
bool worldScreenEngaged() { return G().engaged; }
bool worldScreenCovers(ivec3 pos, int idx) { for (auto& [s, p] : G().shown) if (s.pos == pos && (s.idx == idx || idx < 0)) return true; return false; }

bool worldScreenOpen(App& a, const std::string& kind, const ivec3* pos, const std::string& stall) {
  if (!worldScreensOn(a)) return false;
  GameSession& s = *a.session;
  Player& p = *s.player;
  WS& g = G();
  if (g.engaged) return true;   // (already on one: the press came from it)
  const vec3 eye = vec3(p.pos) + vec3(0, p.eye, 0);
  Site site;
  if ((kind == "computer" || kind == "keys") && pos) {   // the computer's tube monitor (the nearest within 8 of it)
    if (!nearestSite(s, vec3(*pos) + vec3(0.5f), 8, SiteKind::Computer, site)) return false;
    ScreenState& st = stateOf(site);
    const auto& A = siteApps(SiteKind::Computer);
    const int app = (int)(std::find(A.begin(), A.end(), kind == "keys" ? SApp::Run : SApp::Prog) - A.begin());
    (void)st;
    engage(a, site, app, kind == "keys" || !a.input.usingPad());
    return true;
  }
  if (kind == "fabricator" && pos) {   // its holo over the bed: the recipes, PRINT
    std::vector<Site> S; sitesOf(s.world(), *pos, S);
    for (const Site& si : S) if (si.kind == SiteKind::Fab) { engage(a, si, 0, false); return true; }
    return false;
  }
  if (kind == "nav") {   // a star table's top (the table used: its map), else the helm's big screen, before the seat
    if (pos) { std::vector<Site> S; sitesOf(s.world(), *pos, S); for (const Site& si : S) if (si.kind == SiteKind::StarMap) { engage(a, si, 0, false); return true; } }
    if (!nearestSite(s, eye, 3, SiteKind::HelmNav, site)) return false;
    engage(a, site, 0, false);
    return true;
  }
  if (kind == "waystones" && pos) {   // a waystone's holo (its lower block's)
    std::vector<Site> S; sitesOf(s.world(), *pos, S);
    for (const Site& si : S) if (si.kind == SiteKind::Waystone) { engage(a, si, 0, false); return true; }
    return false;
  }
  if (kind == "trade" || kind == "jobs") {   // the stall or board you used
    const ivec3 t = s.target.hit ? s.target.block : ivec3(glm::floor(eye + lookVector(p.yaw, p.pitch) * 1.5f));
    std::vector<Site> S; sitesOf(s.world(), t, S);
    for (const Site& si : S) if ((kind == "jobs") == (si.kind == SiteKind::Jobs) && (si.kind == SiteKind::Trade || si.kind == SiteKind::Jobs)) {
      Site x = si; if (!stall.empty()) x.stall = stall;
      engage(a, x, 0, false);
      return true;
    }
    return false;
  }
  return false;
}

bool worldScreenTalk(App& a, u32 npc) {
  if (!worldScreensOn(a)) return false;
  GameSession& s = *a.session;
  Player& p = *s.player;
  WS& g = G();
  if (g.engaged) return true;
  Entity* e = s.level ? s.level->entity(npc) : nullptr;
  if (!e) return false;
  // the sheet beside them, at their shoulder's height, square to you and a little to your right of them
  const vec3 eye = vec3(p.pos) + vec3(0, p.eye, 0);
  vec3 to = e->pos - eye; to.y = 0;
  if (glm::length(to) < 0.05f) to = vec3(0, 0, -1);
  to = glm::normalize(to);
  const vec3 right = glm::normalize(glm::cross(to, vec3(0, 1, 0)));
  const vec3 mid = e->pos + vec3(0, 1.5f, 0) + right * 1.0f - to * 0.3f;   // (clear of their head and shoulder as you lean in to it)
  Site site; site.ok = true; site.npc = npc; site.kind = SiteKind::Talk; site.idx = 0;
  site.pos = ivec3(glm::floor(mid));
  site.face.c = mid - vec3(site.pos);
  site.face.right = right * 0.5f; site.face.up = vec3(0, 0.36f, 0);
  site.px = pictureSize(site.face);
  ScreenState& st = stateOf(site);
  st.filter = 0; st.wantClose = false;
  engage(a, site, 0, false);
  return true;
}

std::string worldScreenDebug() {
  WS& g = G();
  const Site& s = g.engaged ? g.eng : g.point;
  if (!s.ok) return "none";
  const ScreenState& st = stateOf(s);
  return std::string(g.engaged ? "engaged " : "pointing ") + siteKindName(s.kind) + " " + appName(currentApp(st)) + " sel=" + std::to_string(st.sel) + (st.typing ? " typing" : "");
}

bool worldScreenAim(GameSession& s, vec2 uv) {
  WS& g = G();
  const Site& site = g.engaged ? g.eng : g.point;
  if (!site.ok || !s.player) return false;
  glm::dvec3 o; vec3 d; eyeRay(s, o, d);
  const vec3 dir = glm::normalize(vec3(glm::dvec3(site.pos) + glm::dvec3(screenPoint(site.face, uv)) - o));
  s.player->yaw = std::atan2(-dir.x, -dir.z); s.player->pitch = std::asin(std::clamp(dir.y, -1.f, 1.f));
  if (g.engaged) g.ptr = uv * site.px;
  return true;
}

bool worldScreenLookAt(GameSession& s, ivec3 pos, int idx, vec2 uv) {
  if (!s.player) return false;
  std::vector<Site> S; sitesOf(s.world(), pos, S);
  for (const Site& site : S) if (site.idx == idx) {
    const glm::dvec3 o = glm::dvec3(s.player->pos) + glm::dvec3(0, s.player->riding ? 1.0 : s.player->eye, 0);
    const vec3 dir = glm::normalize(vec3(glm::dvec3(pos) + glm::dvec3(screenPoint(site.face, uv)) - o));
    s.player->yaw = std::atan2(-dir.x, -dir.z); s.player->pitch = std::asin(std::clamp(dir.y, -1.f, 1.f));
    return true;
  }
  return false;
}

int worldScreensFitCheck(GameSession& s, std::string& report) {
  int bad = 0, apps = 0, lines = 0;
  for (const ivec3& p : G().near) {
    std::vector<Site> S; sitesOf(s.world(), p, S);
    for (const Site& site : S) {
      const int n = (int)siteApps(site.kind).size();
      for (int a = 0; a < n; a++) {
        ScreenState st = stateOf(site); st.app = a; st.typing = false;
        const TouchUi ui = pass(s, site, st, vec2(-1), false);
        apps++;
        for (const auto& t : ui.texts) {
          lines++;
          if (t.lo.x < 0 || t.lo.y < 0 || t.hi.x > site.px.x + 0.5f || t.hi.y > site.px.y + 0.5f) {
            bad++;
            report += std::string(" [") + siteKindName(site.kind) + " " + appName(siteApps(site.kind)[(size_t)a]) + ": '" + t.t + "']";
          }
        }
      }
    }
  }
  report = std::to_string(apps) + " apps, " + std::to_string(lines) + " lines" + report;
  return bad;
}

std::vector<ScreenPaintJob> worldScreensJobs() {
  std::vector<ScreenPaintJob> out;
  WS& g = G();
  for (size_t i = 0; i < g.shown.size(); i++) {
    const Site& s = g.shown[i].first;
    out.push_back({s.pos, s.idx, s.face, s.px, g.shown[i].second, s.kind, s.stall, g.shownOwner[i] == 0, s.npc});
  }
  return out;
}
void worldScreensPaintOne(GameSession& s, const ScreenPaintJob& j, ImDrawList* dl, double time) {
  WS& g = G();
  Site site; site.ok = true; site.pos = j.pos; site.idx = j.idx; site.face = j.face; site.px = j.px; site.kind = j.kind; site.stall = j.stall; site.npc = j.npc;
  ScreenState& st = j.mine ? stateOf(site) : g.others[keyOf(site)];
  TouchUi ui; ui.dl = dl; ui.size = j.px; ui.ptr = j.ptr; ui.time = time;
  AppCtx c = ctxOf(s, site, !j.mine);
  ui.begin();
  drawScreenApp(ui, st, c);
}

} // namespace dq
