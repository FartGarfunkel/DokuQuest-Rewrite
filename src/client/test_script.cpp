// client/test_script.cpp — scripted playtests: `dokuquest --smoke-script steps.json` drives the real game the
// way a person does (keys, mouse, a virtual controller), runs commands, checks state and takes screenshots,
// so bugs can be reproduced headless. Each step waits `wait` frames (default 1) after the previous one (and, with untilFly, for
// the ship's flight to reach that phase, mode or place, at most `max` seconds), and `secs` real
// seconds too if given (for what runs on the clock: lying down in bed, the night's fade).
//   {"steps":[{"wait":120,"do":"give","item":"chest"}, {"do":"key","key":"E","hold":3},
//             {"do":"pad","button":"a"}, {"do":"expect","screen":"inventory"}, {"do":"shot","path":"/tmp/a.png"}]}
// do: key{key,hold} type{text} mouse{button,hold,x?,y?} move{dx,dy} pad{button,hold,id?} padaxis{axis,value,hold,id?}
// (local = which split-screen player the look/tp/give/... steps act on; id = which virtual controller, 0..3: they attach on first use; Start on a free one joins split screen)
//     furnace{x,y,z,in,fuel,out,n,cook,burn} (a furnace's record filled)
//     cmd{text} look{yaw,pitch (degrees)} lookAt{x,y,z} tp{x,y,z} give{item,n,clear?,hand?} select{slot} setBlock{x,y,z,key}
//     anchor (remember the player's block; x/y/z, from/to and block in steps with "rel":true are relative to it)
//     fill{from:[x,y,z],to:[x,y,z],key}
//     expect{screen | block:[x,y,z],is | entity,near} report shot{path} save leave open{world} unjoin{local} quit
//     unfocus (another window takes the focus and goes away: the window is no longer in front) focus (it comes back)
//     hurt{entity,amount,tool,type,at} (strike the nearest creature of that type as the player, e.g. tool "axe")
//     kill (the player / "local" dies)  drop{path} (a file dropped on the window) screen{name} (open a screen; "close" pops) data{key,value} wear{item,slot?}
//     expect{screen | block:[x,y,z],is | entity,near | held | inv:slot,item,n | count:item,n | cursor:item |
//            container:[x,y,z],slot,item,n | blockEntity:[x,y,z],has:text | worktable:[x,y,z],cell,item,filled | bedEye:[lo,hi] (lying in bed, your eyes' height; rel: over the anchor) | typing (the text box being edited holds it; null: none) | tooltipNear (true: a tooltip beside the pad's highlight; false: none) | nav (the highlight is on an item with this text in its label)} navlog{tag} setting{key,value} lookAt{entity,job?,dist?: aim at (and stand dist south of) the nearest creature of a type} report{near?,ents?: a type, to list where each stands} shot{path} save leave open{world} quit
// give takes "d" (wear) and "tag" (enchantments, gear xp). pad buttons: a b x y back guide start ls rs lb rb up down left right, lt / rt (triggers).
// The log gets "TEST PASS/FAIL ..." lines and a final "TEST DONE passes=N fails=M".
#include "sim/ship_fly.h"
#include "render/sky.h"
#include "sim/felled.h"
#include "sim/dyntree.h"
#include "sim/worktable.h"
#include "world/shapes.h"
#include "sim/ship_lift.h"
#include "sim/ship_combat.h"
#include "sim/space_places.h"
#include "sim/derelict.h"
#include "sim/space_traffic.h"
#include "sim/trail.h"
#include "sim/endstory.h"
#include "gen/galaxy.h"
#include "ui/book_ui.h"
#include "gen/space_bodies.h"
#include "sim/wallet.h"
#include "sim/chest_work.h"
#include "sim/ship_workshop.h"
#include "sim/ship_builder.h"
#include "sim/ship_build_hands.h"
#include "sim/rooms.h"
#include "sim/station.h"
#include "sim/shipcomp.h"
#include "sim/ship_damage.h"
#include "sim/ship.h"
#include "sim/ship_hold.h"
#include "sim/suit.h"
#include "sim/ship_collide.h"
#include <deque>
#include <set>
#include <tuple>
#include "sim/air_lines.h"
#include "sim/physics.h"
#include "gen/ship_realm.h"
#include "sim/celestial.h"
#include "sim/system_model.h"
#include "sim/creature_rig.h"
#include "world/land.h"
#include "world/placement.h"
#include "sim/vehicles.h"
#include "sim/minecart.h"
#include "sim/atlas.h"
#include "sim/blockfx.h"
#include "world/rug.h"
#include "sim/magic.h"
#include "client/test_script.h"
#include "sim/way_net.h"
#include "ui/world_screens.h"
#include "sim/fabricator.h"
#include "assets/prop_lowpoly.h"
#include "gen/village_pieces.h"
#include "client/app.h"
#include "audio/audio.h"
#include "client/session.h"
#include "client/netplay.h"
#include "ui/screen.h"
#include "ui/ui.h"
#include "ui/char_screens.h"
#include "ui/villager_screens.h"
#include "ui/magic_screens.h"
#include "ui/content_screens.h"
#include "ui/osk.h"
#include "ui/theme.h"
#include "ui/layout_check.h"
#include <imgui_internal.h>
#include "sim/commands.h"
#include "sim/endstory_int.h"
#include "sim/rpg.h"
#include "sim/scanner.h"
#include "sim/player.h"
#include "sim/combat.h"
#include "render/instruments.h"
#include "render/char_layer.h"
#include "render/creature_sheet.h"
#include "render/mesh_home_flora.h"
#include "gen/tree_grow.h"
#include "render/item_sheet.h"
#include "core/registry.h"
#include "core/tool_parts.h"
#include "sim/crafting.h"
#include "sim/villagers.h"
#include "sim/machines.h"
#include "world/world.h"
#include <SDL.h>
#include <map>
#include "sim/quiver.h"
#include "sim/creature_entities.h"
#include "gen/structures_api.h"
#include "gen/structures.h"

// SDL's internal focus switch (SDL is linked in statically): the state a real focus change leaves, on any video driver
extern "C" void SDL_SetKeyboardFocus(SDL_Window* window);

namespace dq {
bool inventoryQuickMove(App& a, const std::string& grp, int slot);   // ui/inventory.cpp
void openScreen(Level& lv, const Player& p, const std::string& kind, const json& opts);   // sim/gameplay.h
bool localSitOn(GameSession& s, int x, int y, int z);   // client/play.cpp (its header brings the sim's controller: a clash here)
Entity* dropItem(Level& lv, int realm, ItemStack s, vec3 pos, bool scatter, float speed, const vec3* vel, float delay);   // sim/gameplay.h (the same clash)

std::unique_ptr<Screen> makeGuideScreen(const std::string& item);
bool stationTestStep(App& a, const json& st, const std::string& op, void (*result)(bool, const std::string&));   // client/test_station_steps.cpp
bool travellerTestStep(App& a, const json& st, const std::string& op, void (*result)(bool, const std::string&));   // client/test_traveller_steps.cpp
void primeFormidi(Level& lv, World& w, int x, int y, int z, const std::string& key);   // sim/wither_storm.cpp

namespace {
struct Later { u64 frame; std::function<void()> fn; };
struct Runner {
  std::vector<json> steps; size_t next = 0; u64 due = 0; bool on = false, done = false;
  double dueT = 0;           // a step's "secs": real seconds to wait as well as its frames (what runs on the clock: sleep, ticks)
  double untilAt = -1;       // (a step's untilFly: how long it may wait)
  std::vector<Later> later;
  SDL_Joystick* vjoy = nullptr;               // virtual pad 0 (the one every step used before)
  std::vector<SDL_Joystick*> vjoys;           // virtual pads 0..3 (split screen: a step's "id" picks one)
  int passes = 0, fails = 0;
  float cParry = 0, cHp = -1, cDodge = 0;   // the combat watcher (testScriptFrame): logs each parry, roll and hit taken
  ivec3 anchor{0};           // "anchor": the player's block; steps with "rel": true are relative to it
  ivec3 lastFound{0};        // the first block the last "find" found (explode "at": "rug")
  fs::path lastWorld;        // the world the last "leave" left ("open" with no "world" opens it again, whatever --create named it)
};
Runner R;

void pushKey(SDL_Scancode sc, bool down) {
  SDL_Event e{}; e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
  e.key.state = down ? SDL_PRESSED : SDL_RELEASED; e.key.keysym.scancode = sc; e.key.keysym.sym = SDL_GetKeyFromScancode(sc);
  e.key.windowID = SDL_GetWindowID(app().window);
  SDL_PushEvent(&e);
}
void pushMouseButton(int button, bool down, int x, int y) {
  SDL_Event e{}; e.type = down ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
  e.button.button = (Uint8)button; e.button.state = down ? SDL_PRESSED : SDL_RELEASED; e.button.clicks = 1;
  e.button.x = x; e.button.y = y; e.button.windowID = SDL_GetWindowID(app().window);
  SDL_PushEvent(&e);
}
void pushMotion(int x, int y, int dx, int dy) {
  SDL_Event e{}; e.type = SDL_MOUSEMOTION; e.motion.x = x; e.motion.y = y; e.motion.xrel = dx; e.motion.yrel = dy;
  e.motion.windowID = SDL_GetWindowID(app().window);
  SDL_PushEvent(&e);
}
int padButton(const std::string& n) {
  static const std::map<std::string, int> M = {
      {"a", SDL_CONTROLLER_BUTTON_A}, {"b", SDL_CONTROLLER_BUTTON_B}, {"x", SDL_CONTROLLER_BUTTON_X}, {"y", SDL_CONTROLLER_BUTTON_Y},
      {"back", SDL_CONTROLLER_BUTTON_BACK}, {"guide", SDL_CONTROLLER_BUTTON_GUIDE}, {"start", SDL_CONTROLLER_BUTTON_START},
      {"ls", SDL_CONTROLLER_BUTTON_LEFTSTICK}, {"rs", SDL_CONTROLLER_BUTTON_RIGHTSTICK}, {"lb", SDL_CONTROLLER_BUTTON_LEFTSHOULDER},
      {"rb", SDL_CONTROLLER_BUTTON_RIGHTSHOULDER}, {"up", SDL_CONTROLLER_BUTTON_DPAD_UP}, {"down", SDL_CONTROLLER_BUTTON_DPAD_DOWN},
      {"left", SDL_CONTROLLER_BUTTON_DPAD_LEFT}, {"right", SDL_CONTROLLER_BUTTON_DPAD_RIGHT}};
  auto it = M.find(n); return it == M.end() ? -1 : it->second;
}
int padAxis(const std::string& n) {
  static const std::map<std::string, int> M = {{"leftx", SDL_CONTROLLER_AXIS_LEFTX}, {"lefty", SDL_CONTROLLER_AXIS_LEFTY},
      {"rightx", SDL_CONTROLLER_AXIS_RIGHTX}, {"righty", SDL_CONTROLLER_AXIS_RIGHTY}, {"lt", SDL_CONTROLLER_AXIS_TRIGGERLEFT}, {"rt", SDL_CONTROLLER_AXIS_TRIGGERRIGHT}};
  auto it = M.find(n); return it == M.end() ? -1 : it->second;
}
bool ensurePad(int id = 0) {
  SDL_InitSubSystem(SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER);
  while ((int)R.vjoys.size() <= id) {
    int idx = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, SDL_CONTROLLER_AXIS_MAX, SDL_CONTROLLER_BUTTON_MAX, 0);
    if (idx < 0) { DQ_WARN("test: no virtual controller (%s)", SDL_GetError()); return false; }
    SDL_Joystick* j = SDL_JoystickOpen(idx);
    DQ_LOG("test: virtual controller %d attached (%s)", (int)R.vjoys.size(), j ? "open" : SDL_GetError());
    if (!j) return false;
    SDL_JoystickSetVirtualAxis(j, SDL_CONTROLLER_AXIS_TRIGGERLEFT, SDL_JOYSTICK_AXIS_MIN);    // triggers rest at the minimum
    SDL_JoystickSetVirtualAxis(j, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, SDL_JOYSTICK_AXIS_MIN);
    R.vjoys.push_back(j);
    if (R.vjoys.size() == 1) R.vjoy = j;
  }
  return true;
}
std::string screenStack(App& a) {
  std::string s;
  for (auto& sc : a.screens) { if (!s.empty()) s += " > "; s += sc->id(); }
  return s.empty() ? "(none)" : s;
}
void result(bool ok, const std::string& what) {
  (ok ? R.passes : R.fails)++;
  DQ_LOG("TEST %s %s", ok ? "PASS" : "FAIL", what.c_str());
}
float deg(const json& j, const char* k, float d) { return j.value(k, d) * (float)PI / 180.f; }
ivec3 at(const json& st, const char* k = nullptr) {
  ivec3 v = k ? ivec3(st[k][0].get<int>(), st[k][1].get<int>(), st[k][2].get<int>()) : ivec3(st.value("x", 0), st.value("y", 0), st.value("z", 0));
  return st.value("rel", false) ? v + R.anchor : v;
}

// a step's block found by its kind ("find": a block key, or "@prop" a block property: the nearest to you within 24 blocks,
// in the world you're in): its x, y, z set from it, plus "off" [dx, dy, dz] (a tp beside it), so a playtest keeps working
// when a fitting moves (the ship's bridge refitted, a module's mesh redrawn)
static json resolveFind(App& a, const json& st0) {
  if (!st0.contains("find") || !a.session || !a.session->player) return st0;
  json st = st0;
  const std::string what = st.value("find", std::string());
  const bool prop = !what.empty() && what[0] == '@';
  World& w = a.session->world();
  const vec3 me = a.session->player->pos;
  float best = 1e9f; ivec3 at(0); bool found = false;
  for (int dy = -6; dy <= 6; dy++) for (int dz = -24; dz <= 24; dz++) for (int dx = -24; dx <= 24; dx++) {
    const ivec3 q = ivec3(glm::floor(me)) + ivec3(dx, dy, dz);
    const BlockId b = w.getBlock(q.x, q.y, q.z);
    if (!b) continue;
    const BlockDef& d = reg().block(b);
    if (prop ? !d.has(what.substr(1).c_str()) : d.key != what) continue;
    const float dd = glm::length(vec3(q) + vec3(0.5f) - me);
    if (dd < best) { best = dd; at = q; found = true; }
  }
  if (!found) { DQ_WARN("test: nothing to find (%s) near you", what.c_str()); return st0; }
  const json off = st.value("off", json::array({0, 0, 0}));
  const bool frac = st.value("do", std::string()) == "tp";   // (a tp stands you beside it: its middle plus the offset)
  st["x"] = frac ? at.x + 0.5f + off[0].get<float>() : (float)at.x; st["y"] = frac ? at.y + off[1].get<float>() : (float)at.y; st["z"] = frac ? at.z + 0.5f + off[2].get<float>() : (float)at.z;
  if (!frac) { st["x"] = at.x + (int)std::lround(off[0].get<float>()); st["y"] = at.y + (int)std::lround(off[1].get<float>()); st["z"] = at.z + (int)std::lround(off[2].get<float>()); }   // (a cell that far from it: a fitting set down beside another)
  for (const char* k : {"propOpen", "blockEntity", "container"}) if (st.value(k, json()) == "found") st[k] = json::array({at.x, at.y, at.z});   // (an expect on what was found)
  return st;
}

// (ship collision's checks, sim/ship_collide.h) is (x, y, z) one of a ship's invisible hull cells: the world's, or the drawn
// hull's where the world has something else
static bool shipHullCellAt(const World& w, const ShipHull* H, int x, int y, int z) {
  const std::string& k = reg().block(w.getBlock(x, y, z)).key;
  return k == "sk_hull_cell" || k == "sk_glass_cell" || (H && H->solid.count(ShipHull::key(x, y, z)));
}
// the signed gap from a body's face toward d (across: x, z) to the hull as drawn (gen/ship_volume.h insideDrawn), the least
// over the face from "from" over the feet: + short of it, - into it; 99 none
static float shipHullGapAhead(const World& w, const ShipHull& H, vec3 pos, float hw, float h, vec2 d, float* atY = nullptr, float from = 0.06f) {
  const vec2 side(-d.y, d.x);
  float best = 99.f;
  for (int k = 0; k <= 20; k++) for (float sd : {-0.995f, -0.5f, 0.f, 0.5f, 0.995f}) {
    // (from "from" over the feet, where a wall leaning out from the floor meets them; to the top, where a sloping ceiling
    // meets the top's corner)
    const float hy = from + (h - from - 0.005f) * (float)k / 20.f;
    const vec2 o = vec2(pos.x, pos.z) + d * hw + side * (sd * hw);
    for (float t = -0.25f; t <= 4.f; t += 0.01f) {
      const vec3 wp(o.x + d.x * t, pos.y + hy, o.y + d.y * t);
      if (shipHullCellAt(w, &H, ifloor(wp.x), ifloor(wp.y), ifloor(wp.z)) && !H.vol.insideDrawn(H.hullOf(wp))) {
        if (t < best) { best = t; if (atY) *atY = hy; }
        break;
      }
    }
  }
  return best;
}

void runStep(App& a, const json& st1) {
  const json st = resolveFind(a, st1);
  std::string op = st.value("do", "wait");
  u64 f = a.frame;
  GameSession* s = a.session.get();
  Player* p = s ? s->player : nullptr;
  { int li = st.value("local", 0); if (s && li > 0 && li < (int)s->locals.size()) p = s->locals[li].player; }   // "local": 1..3 aims look/tp/give/... at a split-screen partner
  int hold = std::max(0, st.value("hold", 2));   // 0: down and up in the same frame (a quick click at a low frame rate)
  if (op == "wait") return;
  bool more = false;   // none of the first chain's steps: try the second (below)
  if (op == "key") {
    SDL_Scancode sc = SDL_GetScancodeFromName(st.value("key", "").c_str());
    if (sc == SDL_SCANCODE_UNKNOWN) { DQ_WARN("test: unknown key '%s'", st.value("key", "").c_str()); return; }
    pushKey(sc, true); R.later.push_back({f + hold, [sc] { pushKey(sc, false); }});
  } else if (op == "press" || op == "release") {   // press{key | button}: a key or a mouse button held down until a release step lets it go
    const bool down = op == "press";
    if (st.contains("button")) {   // ("left", "right", "middle": the mouse's)
      const std::string b = st.value("button", "left");
      pushMouseButton(b == "right" ? SDL_BUTTON_RIGHT : b == "middle" ? SDL_BUTTON_MIDDLE : SDL_BUTTON_LEFT, down, a.width / 2, a.height / 2);
    } else {
      SDL_Scancode sc = SDL_GetScancodeFromName(st.value("key", "").c_str());
      if (sc != SDL_SCANCODE_UNKNOWN) pushKey(sc, down);
    }
  } else if (op == "type") {
    SDL_Event e{}; e.type = SDL_TEXTINPUT; std::string t = st.value("text", "");
    std::snprintf(e.text.text, sizeof e.text.text, "%s", t.c_str()); e.text.windowID = SDL_GetWindowID(a.window);
    SDL_PushEvent(&e);
  } else if (op == "screenAim" && s) {   // screenAim{u,v}: the view turned so the crosshair is at that spot on the screen taken or pointed at
    result(worldScreenAim(*s, vec2(st.value("u", 0.5f), st.value("v", 0.5f))), "aimed at a screen's spot " + std::to_string(st.value("u", 0.5f)) + " " + std::to_string(st.value("v", 0.5f)));
  } else if (op == "screenFit" && s) {   // screenFit: every screen about you, each app at its own size: no text over its edge
    std::string rep; const int bad = worldScreensFitCheck(*s, rep);
    result(bad == 0 && rep.rfind("0 apps", 0) != 0, "every screen's text fits it: " + rep);
  } else if (op == "screenLook" && s) {   // screenLook{x,y,z (rel) | found: true, idx, u, v}: from your eyes at that spot of a block's screen
    const ivec3 b = st.value("found", false) ? R.lastFound : at(st);
    result(worldScreenLookAt(*s, b, st.value("idx", 0), vec2(st.value("u", 0.5f), st.value("v", 0.5f))), "looked at screen " + std::to_string(st.value("idx", 0)) + " of the block at " + std::to_string(b.x) + " " + std::to_string(b.y) + " " + std::to_string(b.z));
  } else if (op == "pointer") {   // pointer{x,y}: the pointer to a window point (no click)
    const int x = st.value("x", a.width / 2), y = st.value("y", a.height / 2);
    SDL_WarpMouseInWindow(a.window, x, y); pushMotion(x, y, 0, 0);
  } else if (op == "mouse") {
    std::string b = st.value("button", "left");
    int btn = b == "right" ? SDL_BUTTON_RIGHT : b == "middle" ? SDL_BUTTON_MIDDLE : SDL_BUTTON_LEFT;
    int x = st.value("x", a.width / 2), y = st.value("y", a.height / 2);
    // the pointer itself goes there too: ImGui's SDL backend reads the system pointer each frame while no button is
    // down, which put a made-up motion event straight back where the real pointer sat (clicks on the menu tabs missed)
    if (st.contains("x")) { SDL_WarpMouseInWindow(a.window, x, y); pushMotion(x, y, 0, 0); }
    if (st.value("hover", false)) return;   // just move the pointer (tooltips)
    R.later.push_back({f + 1, [btn, x, y] { pushMouseButton(btn, true, x, y); }});
    R.later.push_back({f + 1 + hold, [btn, x, y] { pushMouseButton(btn, false, x, y); }});
  } else if (op == "atlas" && p) {   // the book's atlas: a map and a compass in its slots, the minimap on (sim/atlas.h)
    ItemStack mp("empty_map", 1), cp("compass", 1), back;
    atlasPut(*p, "map", mp, back); atlasPut(*p, "compass", cp, back); setAtlasMinimap(*p, st.value("mini", true));
  } else if (op == "move") {
    pushMotion(a.width / 2, a.height / 2, st.value("dx", 0), st.value("dy", 0));
  } else if (op == "pad" && (st.value("button", "") == "lt" || st.value("button", "") == "rt")) {
    int ax = st.value("button", "") == "lt" ? SDL_CONTROLLER_AXIS_TRIGGERLEFT : SDL_CONTROLLER_AXIS_TRIGGERRIGHT;
    int pid = st.value("id", 0);
    if (!ensurePad(pid)) return;
    SDL_Joystick* vj = R.vjoys[pid];
    SDL_JoystickSetVirtualAxis(vj, ax, 32767);
    // a trigger at rest is the axis minimum, not 0 (0 reads as half pulled, past the 25% let-go mark: LT stayed held
    // after every test press, so the next press never counted as one and a held use kept placing blocks)
    R.later.push_back({f + hold, [ax, vj] { SDL_JoystickSetVirtualAxis(vj, ax, SDL_JOYSTICK_AXIS_MIN); }});
  } else if (op == "pad") {
    int b = padButton(st.value("button", "a")), pid = st.value("id", 0);
    if (b < 0 || !ensurePad(pid)) return;
    SDL_Joystick* vj = R.vjoys[pid];
    SDL_JoystickSetVirtualButton(vj, b, SDL_PRESSED);
    R.later.push_back({f + hold, [b, vj] { SDL_JoystickSetVirtualButton(vj, b, SDL_RELEASED); }});
  } else if (op == "padaxis") {
    int ax = padAxis(st.value("axis", "leftx")), pid = st.value("id", 0);
    if (ax < 0 || !ensurePad(pid)) return;
    SDL_Joystick* vj = R.vjoys[pid];
    bool trig = ax == SDL_CONTROLLER_AXIS_TRIGGERLEFT || ax == SDL_CONTROLLER_AXIS_TRIGGERRIGHT;
    float v = st.value("value", 0.f); if (trig) v = v * 2 - 1;   // a trigger's 0..1 spans the whole axis
    SDL_JoystickSetVirtualAxis(vj, ax, (Sint16)std::clamp(v * 32767.f, -32768.f, 32767.f));
    Sint16 rest = trig ? SDL_JOYSTICK_AXIS_MIN : 0;
    R.later.push_back({f + hold, [ax, vj, rest] { SDL_JoystickSetVirtualAxis(vj, ax, rest); }});
  } else if (op == "setting") {   // an engine setting (settings.extra[key] = value), e.g. {"key":"bookMenus","value":false}: the menus flat, not in the journal
    const std::string key = st.value("key", std::string());
    json all = a.settings.toJson();
    if (all.contains(key)) { all[key] = st.contains("value") ? st["value"] : json(); a.settings.fromJson(all); }   // (a named setting: handsStations...)
    else a.settings.extra[key] = st.contains("value") ? st["value"] : json();
  } else if (op == "hoverRect") {   // the pointer onto one of the pages' tabs ("tab", the tablet's strip) or bookmarks ("mark"), by number
    ImVec2 c;
    if (!bookUiRectOnWindow(st.value("kind", std::string("tab")), st.value("i", 0), c)) { result(false, "hoverRect: no such " + st.value("kind", std::string("tab")) + " drawn"); return; }
    SDL_WarpMouseInWindow(a.window, (int)c.x, (int)c.y); pushMotion((int)c.x, (int)c.y, 0, 0);
    if (st.value("click", false)) {   // (and a click on it)
      const int x = (int)c.x, y = (int)c.y;
      R.later.push_back({f + 1, [x, y] { pushMouseButton(SDL_BUTTON_LEFT, true, x, y); }});
      R.later.push_back({f + 3, [x, y] { pushMouseButton(SDL_BUTTON_LEFT, false, x, y); }});
    }
  } else if (op == "layout") {   // the tablet's pages checked for writing laid out wrong (ui/layout_check.h): over other writing, cut off, off the glass, a word broken
    const std::string tag = st.value("tag", std::string());
    if (st.value("flat", false)) {   // (the window's own menus: a flat screen, not the tablet's pages)
      layoutAskMain();
      R.later.push_back({f + 3, [tag] {
        std::vector<std::string> issues;
        if (!layoutMainFound(issues)) { result(false, "layout " + tag + ": no picture drawn"); return; }
        for (auto& i : issues) DQ_LOG("test: layout %s: %s", tag.c_str(), i.c_str());
        char sc[96]; std::snprintf(sc, sizeof sc, "%dx%d zoom %.2f", app().width, app().height, ui::Z());
        result(issues.empty(), "layout " + tag + " (" + sc + ")" + (issues.empty() ? std::string() : ": " + std::to_string(issues.size()) + " problems"));
      }});
    } else {
    bookUiLayoutAsk();
    R.later.push_back({f + 3, [tag] {
      std::vector<std::string> issues; std::string scale;
      if (!bookUiLayoutFound(issues, scale)) { result(false, "layout " + tag + ": no picture of the pages was drawn"); return; }
      for (auto& i : issues) DQ_LOG("test: layout %s: %s", tag.c_str(), i.c_str());
      result(issues.empty(), "layout " + tag + " (" + scale + ")" + (issues.empty() ? std::string() : ": " + std::to_string(issues.size()) + " problems"));
    }});
    }
  } else if (op == "navlog") {   // log what the pad's highlight is on (exploring a screen)
    std::string got; for (auto& l : ui::navLabels(true)) got += (got.empty() ? "" : " | ") + l;
    const std::string inv = inventoryPadFocus();
    DQ_LOG("test: nav %s: %s%s [%s]", st.value("tag", std::string()).c_str(), got.empty() ? "(nothing)" : got.c_str(), inv.empty() ? "" : (" | inv " + inv).c_str(), screenStack(a).c_str());
  } else if (op == "unfocus") {   // the window stops being the one in front: SDL's own focus change, as when another program takes it
    SDL_SetKeyboardFocus(nullptr); a.args.scriptFocusPause = true;
  } else if (op == "focus") {   // the window comes back to the front
    SDL_SetKeyboardFocus(a.window);
  } else if (op == "cmd") {
    if (!s) return;
    if (s->level->info.rules.is_object()) s->level->info.rules["commands"] = true;   // tests may always use commands
    std::string out = runCommand(*s->level, p, st.value("text", ""));
    DQ_LOG("test: %s -> %s", st.value("text", "").c_str(), out.c_str());
  } else if (op == "lan" && s) {   // lan{port}: open the world to friends on that port (no announcing, no router)
    LanOpenOptions o; o.port = st.value("port", 25580); o.announce = false; o.internet = false;
    std::string err;
    result(openToLan(a, o, &err), "open to LAN on port " + std::to_string(o.port) + " " + err);
  } else if (op == "look" && p) {   // look{yaw, pitch} (degrees), or turn{degrees}: from where you face now
    if (st.contains("turn")) { p->yaw += st.value("turn", 0.f) * (float)PI / 180.f; p->pitch = deg(st, "pitch", 0); }
    else { p->yaw = deg(st, "yaw", p->yaw * 180.f / (float)PI); p->pitch = deg(st, "pitch", 0); }
  } else if (op == "anchor" && p) {
    R.anchor = ivec3(glm::floor(p->pos));
    DQ_LOG("test: anchor %d %d %d", R.anchor.x, R.anchor.y, R.anchor.z);
  } else if (op == "fill" && s) {
    ivec3 a0 = at(st, "from"), a1 = at(st, "to"); BlockId id = reg().blockId(st.value("key", "air"));
    if (!id && st.value("key", "air") != "air") { result(false, "fill: no block called " + st.value("key", "")); return; }
    const BlockId only = st.contains("only") ? reg().blockId(st.value("only", std::string())) : (BlockId)0;   // "only": that block's cells alone (a post broken wherever it stood)
    for (int x = std::min(a0.x, a1.x); x <= std::max(a0.x, a1.x); x++) for (int y = std::min(a0.y, a1.y); y <= std::max(a0.y, a1.y); y++)
      for (int z = std::min(a0.z, a1.z); z <= std::max(a0.z, a1.z); z++) if (!only || s->world().getBlock(x, y, z) == only) s->world().setBlock(x, y, z, id, (u8)st.value("meta", 0));
  } else if (op == "landRamp" && s) {   // landRamp{from, to (rel), slope, key}: Smooth land from `from` (its surface at from.y) rising `slope` a block along +x, over the box
    ivec3 a0 = at(st, "from"), a1 = at(st, "to"); BlockId id = reg().blockId(st.value("key", "grass"));
    if (!id) id = reg().blockId("stone");
    const float slope = st.value("slope", 0.5f);
    World& w = s->world();
    const int x0 = std::min(a0.x, a1.x), x1 = std::max(a0.x, a1.x), z0 = std::min(a0.z, a1.z), z1 = std::max(a0.z, a1.z), y0 = std::min(a0.y, a1.y), y1 = std::max(a0.y, a1.y);
    for (int x = x0; x <= x1; x++) for (int z = z0; z <= z1; z++) for (int y = y0 - 4; y <= y1; y++) {
      const float surf = a0.y + (x + 0.5f - x0) * slope, d = (y + 0.5f) - surf;
      w.setBlock(x, y, z, d < 0 ? id : AIR, 0);
      if (w.smooth) w.setDens(x, y, z, landEncode(d));
    }
  } else if (op == "lookAt" && p) {
    ivec3 b = at(st);
    vec3 t(b.x + st.value("fx", 0.5f), b.y + st.value("fy", 0.5f), b.z + st.value("fz", 0.5f));   // fx/fy/fz: where in the cell to aim
    if (st.contains("entity") && s) {   // lookAt{entity:"villager",job?}: aim at the nearest one's head (it may have wandered off its spot)
      const std::string want = st["entity"].get<std::string>(), job = st.value("job", "");
      Entity* best = nullptr; float bd = 1e9f;
      for (auto& e : s->level->entities()) if (e && !e->removed && e.get() != p && e->realm == p->realm && e->type == want) {
        if (!job.empty() && !(e->data.is_object() && e->data.contains("npc") && e->data["npc"].is_object() && e->data["npc"].value("j", "") == job)) continue;
        if (st.value("eating", false) && !(e->data.is_object() && e->data.contains("npc") && e->data["npc"].is_object() && e->data["npc"].contains("meal"))) continue;   // (one at a meal)
        float d = glm::distance(e->pos, p->pos); if (d < bd) { bd = d; best = e.get(); }
      }
      if (!best) { result(false, "lookAt: no " + want + (job.empty() ? "" : " (" + job + ")") + " near"); return; }
      if (st.value("eating", false) && best->data["npc"]["meal"].is_array()) {   // across the table from them, a little above it
        const json& ml = best->data["npc"]["meal"]; const vec3 tc(ml[0].get<int>() + 0.5f, (float)ml[1].get<int>(), ml[2].get<int>() + 0.5f);
        vec3 away = tc - best->pos; away.y = 0; away = glm::length(away) > 1e-3f ? glm::normalize(away) : vec3(0, 0, 1);
        p->pos = tc + away * st.value("dist", 1.4f) + vec3(0, st.value("up", 0.2f), 0); p->vel = vec3(0);
        DQ_LOG("test: lookAt eating %s (%s) at %.1f %.1f %.1f yaw %.0f, the table %.0f %.0f %.0f, %s", best->data["npc"].value("n", std::string()).c_str(), best->data["npc"].value("j", std::string()).c_str(),
               best->pos.x, best->pos.y, best->pos.z, best->yaw * 180 / PI, tc.x, tc.y, tc.z, ml[3].is_string() ? ml[3].get<std::string>().c_str() : "?");
      }
      else if (st.contains("dist")) { p->pos = vec3(best->pos.x, (st.value("level", false) ? best->pos.y : p->pos.y) + st.value("up", 0.f), best->pos.z + st.value("dist", 2.5f)); p->vel = vec3(0); }   // ("level": at its height)   // stand that far south of it first ("up": and that far over)
      t = best->pos + vec3(0, best->h * st.value("eh", 0.9f), 0);   // its head ("eh": that far up it; 0 its feet): stalls and counters stand in front of the chest
    }
    vec3 d = glm::normalize(t - (p->pos + vec3(0, p->eye, 0)));
    p->pitch = std::asin(std::clamp(d.y, -1.f, 1.f)); p->yaw = std::atan2(-d.x, -d.z);
  } else if (op == "aimWorktop" && p && s) {   // aimWorktop{x,y,z, cell, dx, dz}: from your eyes at the middle of a bench's drawn square
    // (0..8, row-major in its model; dx, dz: that far off the middle, in squares) where its model is drawn
    // (assets/prop_lowpoly.h propCellMatrix, as render/prop_layer.cpp places it), not where the sim reads its squares
    World& w = s->world();
    const ivec3 b = at(st);
    const BlockId id = w.getBlock(b.x, b.y, b.z);
    const WorkTop* T = worktopAt(w, b);
    if (!T) { result(false, "aimWorktop: no bench with its own top at " + std::to_string(b.x) + " " + std::to_string(b.y) + " " + std::to_string(b.z)); return; }
    const int c = std::clamp(st.value("cell", 4), 0, 8);
    const float cw = (T->x1 - T->x0) / 3, cd = (T->z1 - T->z0) / 3;
    const vec3 mp(T->x0 + (c % 3 + 0.5f + st.value("dx", 0.f)) * cw, T->y, T->z0 + (c / 3 + 0.5f + st.value("dz", 0.f)) * cd);
    const WorldShapeNb nb(w, b.x, b.y, b.z);
    const vec3 t = vec3(b) + vec3(propCellMatrix(w.placeRec(b.x, b.y, b.z), sinkOffset(id, nb), propMeta(reg().block(id).has("facing6"), w.getMeta(b.x, b.y, b.z))) * vec4(mp, 1));
    const vec3 d = glm::normalize(t - (p->pos + vec3(0, p->eye, 0)));
    p->pitch = std::asin(std::clamp(d.y, -1.f, 1.f)); p->yaw = std::atan2(-d.x, -d.z);
    DQ_LOG("test: aimWorktop cell %d: its drawn middle %.3f %.3f %.3f", c, t.x, t.y, t.z);
  } else if (op == "lookSky" && p && s && st.value("what", std::string()) == "body") {   // lookSky{what: body, key, dx, dy}: aim at a body of the
    // star system from where you are (sim/system_model.h: the ship's orbit, a world's land, home), dx/dy degrees aside
    const BodyCard* here = bodyOfRealm(p->realm);
    const bool up = p->realm == REALM_SHIP;
    const std::string place = up ? shipOrbitKey(*s->level) : here ? here->key : std::string("home");
    const SystemSkyView v = systemSkyView(s->level->info, place, up);
    const std::string key = st.value("key", std::string("sun"));
    vec3 d = v.sunDir; float ang = v.sunAngRadius;
    for (const SkyBody& b : v.bodies) if (v.sys->bodies[b.index].key == key) { d = b.dir; ang = b.angRadius; }
    p->pitch = std::asin(std::clamp(d.y, -1.f, 1.f)) + st.value("dy", 0.f) * (float)PI / 180.f; p->yaw = std::atan2(-d.x, -d.z) + st.value("dx", 0.f) * (float)PI / 180.f;
    DQ_LOG("test: lookSky %s from %s%s: at %.2f %.2f %.2f, %.2f degrees across", key.c_str(), place.c_str(), up ? " (orbit)" : "", d.x, d.y, d.z, ang * 2 * 180 / PI);
  } else if (op == "skyFind" && p && s) {   // skyFind{key, bodyMin, sunMin, sunMax, litMin, litMax}: the clock moved on (in steps of a hundredth
    // of a day) until, from where you are, that body stands at least bodyMin high (the sine of its height), the sun's height
    // is between sunMin and sunMax and the body is between litMin and litMax lit; never in a storm on the world
    const BodyCard* here = bodyOfRealm(p->realm);
    const bool up = p->realm == REALM_SHIP;
    const std::string place = up ? shipOrbitKey(*s->level) : here ? here->key : std::string("home"), key = st.value("key", std::string("sun"));
    LevelInfo I = s->level->info;
    const double T0 = (double)I.day + I.time / DAY_LEN;
    bool found = false;
    for (int k = 0; k < 8000 && !found; k++) {
      const double T = T0 + k * 0.01;
      I.day = (i64)std::floor(T); I.time = (T - std::floor(T)) * DAY_LEN;
      if (here) { int kind = 0; if (bodyStorm(*here, I.seed, I.day, I.time, kind) > 0.02f) continue; }
      const SystemSkyView v = systemSkyView(I, place, up);
      if (v.sunDir.y < st.value("sunMin", -1.f) || v.sunDir.y > st.value("sunMax", 1.f)) continue;
      for (const SkyBody& b : v.bodies) if (v.sys->bodies[b.index].key == key && b.dir.y >= st.value("bodyMin", -1.f) && b.lit >= st.value("litMin", 0.f) && b.lit <= st.value("litMax", 1.f)) {
        // (a ringed body: ringMin/ringMax how open its rings stand to you, degrees; ringLit: you see their sunlit face)
        const float open = std::asin(std::min(1.f, std::fabs(glm::dot(b.pole, b.dir)))) * 180.f / (float)PI;
        if (open < st.value("ringMin", 0.f) || open > st.value("ringMax", 90.f)) continue;
        if (st.value("ringLit", false) && glm::dot(b.pole, b.light) * glm::dot(b.pole, -b.dir) <= 0) continue;
        found = true;
      }
      if (key == "sun") found = true;
      if (found) { s->level->info.day = I.day; s->level->info.time = I.time; DQ_LOG("test: skyFind %s from %s: day %lld time %.0f (sun height %.2f)", key.c_str(), place.c_str(), (long long)I.day, I.time, v.sunDir.y); }
    }
    result(found, "a moment with " + key + " in view from " + place);
  } else if (op == "lookSky" && p && s) {   // lookSky{what: sun|moon|planet, i}: aim at it in the home system's sky (sim/celestial.h)
    const SkyView v = homeSkyView(*s->level);
    const std::string what = st.value("what", std::string("sun"));
    vec3 d = what == "moon" ? v.moonDir : what == "planet" && !v.planets.empty() ? v.planets[std::clamp(st.value("i", 0), 0, (int)v.planets.size() - 1)].dir : v.sunDir;
    p->pitch = std::asin(std::clamp(d.y, -1.f, 1.f)); p->yaw = std::atan2(-d.x, -d.z);
    DQ_LOG("test: lookSky %s at %.2f %.2f %.2f (moon lit %.2f phase %d, eclipse %.2f)", what.c_str(), d.x, d.y, d.z, v.moonLit, v.moonPhase, v.eclipse);
  } else if (op == "nearRock" && p && s) {   // nearRock{i, dist, side}: out by an asteroid field's rock (the i-th that breaks), aimed at it (sim/space_places.h)
    const SpacePlace* F = shipField(*s->level);
    if (!F) { result(false, "nearRock: the ship is in no field"); return; }
    const std::vector<Rock>& R = spaceFieldRocks(*F);
    int want = st.value("i", 0), k = -1;
    for (size_t i = 0; i < R.size() && k < 0; i++) if (rockMineable(R[i].kind) && !rockMined(s->level->info, F->key, (int)i) && want-- == 0) k = (int)i;
    if (k < 0) { result(false, "nearRock: no such rock"); return; }
    const vec3 c = shipRealmMiddle(*s->level) + R[(size_t)k].at;
    vec3 side = glm::normalize(-R[(size_t)k].at);   // (on its side toward the ship, unless told)
    if (st.contains("side") && st["side"].is_array()) side = glm::normalize(vec3(st["side"][0].get<float>(), st["side"][1].get<float>(), st["side"][2].get<float>()));
    const vec3 eye = c + side * (R[(size_t)k].r + st.value("dist", 3.f));
    p->pos = eye - vec3(0, p->eye, 0); p->vel = vec3(0); p->hasFallStart = false; p->fallDist = 0;
    const vec3 d = glm::normalize(c - eye);
    p->pitch = std::asin(std::clamp(d.y, -1.f, 1.f)); p->yaw = std::atan2(-d.x, -d.z);
    DQ_LOG("test: nearRock %d (r %.1f) at %.1f %.1f %.1f", k, R[(size_t)k].r, c.x, c.y, c.z);
  } else if (op == "derelictRoom" && p && s) {   // derelictRoom{i | kind, store}: aboard a derelict, in its room i (or the first of a kind), a few steps from one of its stores and facing it ("found" for useBlock), or its middle (sim/derelict.h)
    const DerelictPlan* P = derelictPlanOf(*s->level, p->realm);
    if (!P) { result(false, "derelictRoom: not aboard a derelict"); return; }
    int ri = st.value("i", -1);
    if (st.contains("kind")) for (size_t i = 0; i < P->rooms.size() && ri < 0; i++) if (P->rooms[i].kind == st.value("kind", std::string())) ri = (int)i;
    if (ri < 0 || ri >= (int)P->rooms.size()) { result(false, "derelictRoom: no such room"); return; }
    const DerelictRoom& rm = P->rooms[(size_t)ri];
    const float base = (float)dimBase(DIM_OVERWORLD);
    vec3 eye = vec3((rm.lo.x + rm.hi.x) * 0.5f + 0.5f, (float)rm.lo.y + base, (rm.lo.z + rm.hi.z) * 0.5f + 0.5f);
    vec3 look = eye + vec3(0, 0, -4);
    int k = 0;
    for (const DerelictStore& sd : P->stores) if (sd.room == ri && k++ == st.value("store", 0)) {
      const vec3 c = vec3(sd.at) + vec3(0.5f, base + 0.5f, 0.5f);
      vec3 away = vec3(eye.x, c.y, eye.z) - c; away = glm::length(away) > 0.1f ? glm::normalize(away) : vec3(0, 0, 1);
      eye = c + away * st.value("dist", 2.2f) - vec3(0, 0.5f, 0); look = c;
      R.lastFound = sd.at + ivec3(0, (int)base, 0);
    }
    p->pos = eye; p->vel = vec3(0); p->hasFallStart = false; p->fallDist = 0;
    const vec3 d = glm::normalize(look - (p->pos + vec3(0, p->eye, 0)));
    p->pitch = std::asin(std::clamp(d.y, -1.f, 1.f)); p->yaw = std::atan2(-d.x, -d.z);
    DQ_LOG("test: derelictRoom %d (%s: %d %d %d .. %d %d %d) at %.1f %.1f %.1f", ri, rm.kind.c_str(), rm.lo.x, rm.lo.y, rm.lo.z, rm.hi.x, rm.hi.y, rm.hi.z, p->pos.x, p->pos.y, p->pos.z);
  } else if (op == "lookShip" && p && s) {   // lookShip{pirate, near}: aim at the nearest ship going about the system (or a raiding pirate), standing "near" blocks from it if given (sim/space_traffic.h)
    const vec3 mid = shipRealmMiddle(*s->level);
    vec3 best(0); float bd = 1e9f;
    if (st.value("pirate", false)) { for (const Pirate& q : pirateRaid(s->level->info).ships) if (!q.down && glm::length(q.pos) < bd) { bd = glm::length(q.pos); best = q.pos; } }
    else for (const SpaceShip& q : spaceTraffic(s->level->info, shipOrbitKey(*s->level))) if (q.phase == SpaceShip::CRUISE && glm::length(q.pos) < bd) { bd = glm::length(q.pos); best = q.pos; }
    if (bd > 1e8f) { result(false, "lookShip: none about"); return; }
    if (st.contains("near")) { p->pos = mid + best - glm::normalize(best) * st.value("near", 60.f); p->vel = vec3(0); }
    const vec3 d = glm::normalize(mid + best - (p->pos + vec3(0, p->eye, 0)));
    p->pitch = std::asin(std::clamp(d.y, -1.f, 1.f)); p->yaw = std::atan2(-d.x, -d.z);
    DQ_LOG("test: lookShip %.0f blocks off", bd);
  } else if (op == "lookPlace" && p && s) {   // lookPlace{key}: aim at a space place (a field, a derelict) from where the ship is (sim/space_places.h)
    const std::string here = shipOrbitKey(*s->level);
    const SystemSkyView V = systemSkyView(s->level->info, here, true);
    glm::dvec3 at;
    if (!spacePlacePosition(s->level->info, st.value("key", std::string()), at)) { result(false, "lookPlace: no such place"); return; }
    const vec3 d = vec3(glm::normalize(glm::dmat3(V.eclToSky) * (at - V.eye)));
    p->pitch = std::asin(std::clamp(d.y, -1.f, 1.f)); p->yaw = std::atan2(-d.x, -d.z);
    DQ_LOG("test: lookPlace %s %.0f blocks off", st.value("key", std::string()).c_str(), glm::length(at - V.eye) * SPACE_BLOCKS_PER_UNIT);
  } else if (op == "tp" && p) {
    if (st.value("rel", false)) { ivec3 b = at(st); p->pos = vec3(b) + vec3(0.5f, 0, 0.5f); }
    else p->pos = vec3(st.value("x", p->pos.x), st.value("y", p->pos.y), st.value("z", p->pos.z));
    p->vel = vec3(0); p->hasFallStart = false; p->fallDist = 0;   // (a jump across, not a fall)
  } else if (op == "fly" && p) {   // fly{on}: flying (creative's), as a double jump sets it
    p->flying = st.value("on", true);
  } else if (op == "give" && p) {
    ItemStack gs(st.value("item", "stone"), st.value("n", 1), st.value("d", 0));
    if (st.contains("tag") && st["tag"].is_object()) gs.tag = st["tag"];   // e.g. {"en":{"sharp":3},"gx":900}
    if (st.value("offhand", false)) { if (p->offhand.empty()) p->offhand.resize(1); p->offhand[0] = gs; return; }   // straight into the other hand
    if (st.value("shieldSlot", false)) { if (p->shield.empty()) p->shield.resize(1); p->shield[0] = gs; return; }   // into the shield slot
    if (st.contains("armor")) { const int k = std::clamp(st.value("armor", 0), 0, 3); if ((int)p->armor.size() <= k) p->armor.resize(4); p->armor[k] = gs; return; }   // worn: 0 helmet .. 3 boots
    if (st.value("clear", false)) for (auto& it : p->inv) it = ItemStack();   // an empty bag first (whatever the spawn put in it)
    if (st.value("hand", false) && p->selected < (int)p->inv.size()) { p->inv[p->selected] = gs; return; }   // straight into the held slot
    int left = p->give(gs);
    if (left) DQ_WARN("test: give %s left %d", st.value("item", "").c_str(), left);
  } else if (op == "dropItem" && s && p) {   // dropItem{item, tag?, x,y,z (rel)}: an item lying there, left where it lies (not picked up for a minute)
    ItemStack gs(st.value("item", "stone"), st.value("n", 1));
    if (st.contains("tag") && st["tag"].is_object()) gs.tag = st["tag"];
    const ivec3 b = at(st);
    const vec3 still(0);
    dropItem(*s->level, p->realm, gs, vec3(b) + vec3(st.value("fx", 0.5f), 0.1f, st.value("fz", 0.5f)), false, 0.f, &still, 60.f);
  } else if (op == "be" && s) {   // set a block entity (a monster cage: {"type":"spawner","mob":"zombie"})
    ivec3 b = at(st);
    if (json* e = s->world().blockEntity(b.x, b.y, b.z, true)) *e = st.value("data", json::object());
  } else if (op == "sit" && s && p) {   // sit{x,y,z (rel)}: sat on that seat (a chair, stairs, a carved step), as the use does
    const ivec3 b = at(st);
    const bool ok = localSitOn(*s, b.x, b.y, b.z);
    DQ_LOG("test: sit at %d %d %d -> %s (riding %u)", b.x, b.y, b.z, ok ? "sat" : "no seat", p->riding);
  } else if (op == "ride" && s && p) {   // ride{kind:"boat"|"cart", x,y,z (rel: a water cell / a rail)}: one put there and you in it
    const ivec3 b = at(st);
    Vehicle* v = nullptr;
    if (st.value("kind", "boat") == "cart") v = placeCart(*s->level, p->realm, "minecart", b.x, b.y, b.z, 0);
    else v = static_cast<Vehicle*>(spawnBoat(*s->level, p->realm, st.value("boat", "rowboat"), vec3(b) + vec3(0.5f, 0.6f, 0.5f), p->yaw));
    if (v) v->mount(*s->level, *p);
  } else if (op == "lightSurvey" && s && p) {   // lightSurvey{from, to (rel), tag}: the light over the box's air cells (block and sky: mean, least, most), logged
    const ivec3 a0 = at(st, "from"), a1 = at(st, "to"); World& w = s->world();
    double sb = 0, ss = 0; int n = 0, bmin = 15, bmax = 0;
    for (int x = std::min(a0.x, a1.x); x <= std::max(a0.x, a1.x); x++) for (int y = std::min(a0.y, a1.y); y <= std::max(a0.y, a1.y); y++) for (int z = std::min(a0.z, a1.z); z <= std::max(a0.z, a1.z); z++) {
      if (w.getBlock(x, y, z) != AIR) continue;
      if (st.value("rooms", false) && (!w.shipHull || !w.shipHull->rooms.count(ShipHull::key(x, y, z)))) continue;   // (rooms: the ship's room cells alone)
      const u8 l = w.getLight(x, y, z); const int b = l & 15, k = l >> 4;
      sb += b; ss += k; n++; bmin = std::min(bmin, b); bmax = std::max(bmax, b);
      if (st.contains("listSky") && k >= st.value("listSky", 15)) DQ_LOG("test light %s: sky %d at %d %d %d", st.value("tag", std::string()).c_str(), k, x, y, z);   // (listSky: n, each air cell with that much sky light or more)
    }
    DQ_LOG("test light %s: %d air cells, block light mean %.2f (least %d, most %d), sky light mean %.2f", st.value("tag", std::string()).c_str(), n, n ? sb / n : 0.0, bmin, bmax, n ? ss / n : 0.0);
  } else if (op == "growTree" && s) {   // growTree{species, x, y, z, size, seed}: a tree of that kind grown whole there (its foot at x y z)
    const TreeSpecies* sp = treeSpecies(st.value("species", std::string("oak")));
    if (!sp) { result(false, "growTree: no tree species " + st.value("species", std::string())); return; }
    std::vector<GrownBlock> gb; grownTreeBlocks(*sp, st.value("seed", 4242u), st.value("size", 1), gb);
    World& w = s->world();
    const int x = st.value("x", 0), y = st.value("y", 0), z = st.value("z", 0);
    for (const GrownBlock& g : gb) w.setBlock(x + g.at.x, y + g.at.y, z + g.at.z, g.id, g.meta);
  } else if (op == "fellScan" && s && p) {   // fellScan{r}: every tree standing within r of you, cut at its foot: does it all come down (sim/felled.h)?
    const int r = st.value("r", 48); World& w = s->world(); const ivec3 me(glm::floor(p->pos));
    std::map<std::string, std::array<int, 3>> by;   // trunk key: trees, felled whole, not felled
    int bad = 0;
    for (int x = me.x - r; x <= me.x + r; x++) for (int z = me.z - r; z <= me.z + r; z++) for (int y = me.y - 40; y <= me.y + 40; y++) {
      const BlockId id = w.getBlock(x, y, z);
      if (!fellTrunk(id) || fellTrunk(w.getBlock(x, y - 1, z)) || w.placedAt(x, y, z)) continue;
      const BlockId g = w.getBlock(x, y - 1, z);
      if (!g || g == AIR || !reg().block(g).solid || fellCrown(g)) continue;   // (a foot on the ground)
      std::vector<std::array<int, 4>> logs, leaves;
      const bool ok = scanTreeAt(w, p->realm, x, y, z, logs, leaves);
      auto& c = by[reg().block(id).key]; c[0]++;
      if (!ok) { c[2]++; bad++; DQ_LOG("fellScan: %s at %d %d %d stands (logs %zu leaves %zu, on %s)", reg().block(id).key.c_str(), x, y, z, logs.size(), leaves.size(), reg().block(g).key.c_str()); continue; }
      std::set<std::tuple<int, int, int>> in;
      for (auto& l : logs) in.insert({l[0], l[1], l[2]});
      for (auto& l : leaves) in.insert({l[0], l[1], l[2]});
      // what it would leave up: leaves by it no other wood holds (wood left with nothing under it comes down after:
      // dropLooseBranches, as the felling does)
      int left = 0;
      std::set<std::tuple<int, int, int>> counted;
      for (auto& l : leaves) for (int k = 0; k < 6; k++) {
        static const int D[6][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
        const int a = l[0] + D[k][0], b = l[1] + D[k][1], cz = l[2] + D[k][2];
        if (in.count({a, b, cz}) || counted.count({a, b, cz}) || !fellCrown(w.getBlock(a, b, cz))) continue;
        bool heldUp = false;
        for (int ey = -3; ey <= 3 && !heldUp; ey++) for (int ez = -3; ez <= 3 && !heldUp; ez++) for (int ex = -3; ex <= 3 && !heldUp; ex++)
          if (fellTrunk(w.getBlock(a + ex, b + ey, cz + ez)) && !in.count({a + ex, b + ey, cz + ez})) heldUp = true;
        if (!heldUp) {
          left++; counted.insert({a, b, cz});
          if (left <= 4) DQ_LOG("fellScan:   left %s at %d %d %d", reg().block(w.getBlock(a, b, cz)).key.c_str(), a, b, cz);
        }
      }
      if (left) { c[2]++; bad++; DQ_LOG("fellScan: %s at %d %d %d leaves %d blocks of it up (logs %zu leaves %zu)", reg().block(id).key.c_str(), x, y, z, left, logs.size(), leaves.size()); }
      else c[1]++;
    }
    std::string sum; for (auto& [k, c] : by) sum += strFormat(" %s %d/%d", k.c_str(), c[1], c[0]);
    result(bad == 0, strFormat("fellScan: %d trees that don't come down whole within %d:%s", bad, r, sum.c_str()));
  } else if (op == "spriteScan" && s && p) {   // spriteScan{r}: the loaded land within r of you: how many plants would be drawn as sprites (must be none)
    const int r = st.value("r", 48); World& w = s->world(); const ivec3 me(glm::floor(p->pos));
    std::map<std::string, int> left; int plants = 0, sprites = 0;
    for (int x = me.x - r; x <= me.x + r; x++) for (int z = me.z - r; z <= me.z + r; z++) for (int y = me.y - 24; y <= me.y + 24; y++) {
      const BlockId id = w.getBlock(x, y, z);
      if (!id || id == AIR) continue;
      const auto rt = reg().tRender[id];
      if (rt != (u8)Render::Cross && rt != (u8)Render::Shape) continue;
      if (reg().block(id).props.contains("plantTree")) plants++;
      if (plantDrawnAsSprite(reg(), id)) { sprites++; left[reg().block(id).key]++; }
    }
    std::string ls; for (auto& [k, n] : left) ls += " " + k + "x" + std::to_string(n);
    result(sprites == 0, strFormat("spriteScan: %d plants on the kit within %d, %d drawn as sprites%s", plants, r, sprites, ls.c_str()));
  } else if (op == "probe" && s && p) {   // probe{r, key}: blocks whose key holds "key" within r of you, each with what's round it (meta, neighbours)
    const int r = st.value("r", 8); const std::string want = st.value("key", "torch");
    World& w = s->world(); const ivec3 me(glm::floor(p->pos));
    for (int x = me.x - r; x <= me.x + r; x++) for (int y = me.y - r; y <= me.y + r; y++) for (int z = me.z - r; z <= me.z + r; z++) {
      const BlockId id = w.getBlock(x, y, z); if (!id) continue;
      const std::string& k = reg().block(id).key; if (k.find(want) == std::string::npos) continue;
      std::string nb; static const int D[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
      for (auto& d : D) nb += " " + reg().block(w.getBlock(x + d[0], y, z + d[1])).key + "(m" + std::to_string(w.getMeta(x + d[0], y, z + d[1])) + ")";
      DQ_LOG("probe: %s at %d %d %d meta %d carve %d | +x -x +z -z:%s", k.c_str(), x, y, z, w.getMeta(x, y, z), w.getCarve(x, y, z), nb.c_str());
      if (Mechanics* M = mechanicsOf(*s->level, p->realm)) for (auto& [mk, n] : M->nodes()) if (n.p == ivec3(x, y, z))
        DQ_LOG("probe:   machine %s axis %d power %.2f blocked %d speed %.2f", n.kind.c_str(), n.axis, n.power, (int)n.blocked, M->speedAt(x, y, z));
    }
  } else if (op == "cells" && s) {   // cells{from,to}: each layer of the box as a grid, a cell "kk:m:dens" (block key's first 2 letters, meta, land distance): water against a Smooth world's land
    const ivec3 a0 = at(st, "from"), a1 = at(st, "to"); World& w = s->world();
    for (int y = std::max(a0.y, a1.y); y >= std::min(a0.y, a1.y); y--) {
      DQ_LOG("cells: y %d (x %d..%d across, z %d..%d down)", y, std::min(a0.x, a1.x), std::max(a0.x, a1.x), std::min(a0.z, a1.z), std::max(a0.z, a1.z));
      for (int z = std::min(a0.z, a1.z); z <= std::max(a0.z, a1.z); z++) {
        std::string row;
        for (int x = std::min(a0.x, a1.x); x <= std::max(a0.x, a1.x); x++) {
          const BlockId id = w.getBlock(x, y, z); const std::string& k = reg().block(id).key;
          row += strFormat(" %-2.2s:%x:%4d", id ? k.c_str() : "..", w.getMeta(x, y, z), (int)w.getDens(x, y, z));
        }
        DQ_LOG("cells:%s", row.c_str());
      }
    }
  } else if (op == "rigprobe" && s && p) {   // rigprobe{r}: each rigged creature within r: its posed parts' reach against its box (feet gap, height, width)
    const float r = st.value("r", 12.f);
    for (auto& e : s->level->entities()) {
      auto* c = dynamic_cast<Creature*>(e.get()); if (!c || c->removed || glm::distance(c->pos, p->pos) > r) continue;
      const RigModel* M = rigModel(c->modelKey()); if (!M || M->parts.empty()) continue;
      rigPose(*c, *M, creatureBase(*c, false));
      vec3 lo(1e9f), hi(-1e9f); std::string lowPart;
      for (size_t i = 0; i < M->parts.size() && i < c->mats.size(); i++) {
        if (!rigPartPosed(*c, (int)i) || !rigPartShown(*c, M->parts[i])) continue;
        const RigPart& q = M->parts[i];
        for (int k = 0; k < 8; k++) {
          const vec3 cl((k & 1) ? q.max.x : q.min.x, (k & 2) ? q.max.y : q.min.y, (k & 4) ? q.max.z : q.min.z);
          const vec3 wpt = vec3(c->mats[i] * vec4(cl, 1));
          if (wpt.y < lo.y) lowPart = q.name;
          lo = glm::min(lo, wpt); hi = glm::max(hi, wpt);
        }
      }
      DQ_LOG("rigprobe: %s (%s) onGround %d vel.y %.2f | lowest part %s %.3f above its feet, top %.2f (box h %.2f), reach x %.2f..%.2f z %.2f..%.2f (box w %.2f)",
             c->type.c_str(), c->modelKey().c_str(), (int)c->onGround, c->vel.y, lowPart.c_str(), lo.y, hi.y, c->h, lo.x, hi.x, lo.z, hi.z, c->w);
    }
  } else if (op == "invQuick") {   // invQuick{grp: main|cont, slot | item}: shift-click that slot on the open inventory page (or the first holding item)
    int slot = st.value("slot", -1);
    if (st.contains("item") && s && p) {
      if (st.value("grp", std::string("main")) == "main") { for (size_t i = 0; i < p->inv.size(); i++) if (p->inv[i].id == st.value("item", std::string())) { slot = (int)i; break; } }
      else { const json& h = shipHoldItems(*s->level); for (size_t i = 0; i < h.size(); i++) if (!h[i].is_null() && ItemStack::fromJson(h[i]).id == st.value("item", std::string())) { slot = (int)i; break; } }
    }
    result(inventoryQuickMove(a, st.value("grp", std::string("main")), slot), "moved slot " + std::to_string(slot) + " of the " + st.value("grp", std::string("main")));
  } else if (op == "select" && p) {
    p->selected = std::clamp(st.value("slot", 0), 0, 8);
  } else if (op == "furnace" && s) {   // furnace{x,y,z,in,fuel,out,n,cook,burn}: a furnace's record, filled (render/furnace_layer.cpp screenshots)
    ivec3 b = at(st); World& w = s->world();
    json e = {{"type", "furnace"}, {"items", json::array({nullptr, nullptr, nullptr})}, {"burn", st.value("burn", 0.0)}, {"burnMax", 80.0}, {"cook", st.value("cook", 0.0)}};
    if (st.contains("in")) e["items"][0] = ItemStack(st["in"].get<std::string>(), st.value("n", 4)).toJson();
    if (st.contains("fuel")) e["items"][1] = ItemStack(st["fuel"].get<std::string>(), 12).toJson();
    if (st.contains("out")) e["items"][2] = ItemStack(st["out"].get<std::string>(), 3).toJson();
    w.setBlockEntity(b.x, b.y, b.z, e);
  } else if (op == "chest" && s) {   // chest{x,y,z,items:[[slot,id,n]...]}: a chest's record, filled (the chest scene's screenshots)
    ivec3 b = at(st); World& w = s->world();
    json e = {{"type", "chest"}, {"items", json::array()}};
    for (int i = 0; i < 27; i++) e["items"].push_back(nullptr);
    if (st.contains("items")) for (auto& it : st["items"]) if (it.is_array() && it.size() >= 2) e["items"][it[0].get<int>()] = ItemStack(it[1].get<std::string>(), it.size() > 2 ? it[2].get<int>() : 1).toJson();
    w.setBlockEntity(b.x, b.y, b.z, e);
  } else if (op == "level" && p) {   // level{n}: your level
    p->level = st.value("n", 30);
  } else if (op == "openAt") {   // openAt{kind, x,y,z, opts}: a screen as using the block would ask for it
    ivec3 b = at(st); json o = st.value("opts", json::object()); o["pos"] = {b.x, b.y, b.z};
    if (s && p) a.events.emit("screenOpen", json::array({p->name, st.value("kind", "station"), o}));
  } else if (op == "chestScene") {   // chestScene{x,y,z}: open the chest scene as using the chest would (ui/cinematic.h)
    ivec3 b = at(st);
    if (s && p) a.events.emit("screenOpen", json::array({p->name, "container", json{{"pos", {b.x, b.y, b.z}}}}));
  } else if (op == "setBlock" && s) {
    BlockId id = reg().blockId(st.value("key", "air")); ivec3 b = at(st);
    s->world().setBlock(b.x, b.y, b.z, id, (u8)st.value("meta", 0));
    if (st.contains("carve")) s->world().setCarve(b.x, b.y, b.z, (u8)st.value("carve", 0));   // octants cut away (bit (x<<2)|(y<<1)|z)
    if (st.contains("place")) s->world().setPlaceRec(b.x, b.y, b.z, placeRecFromJson(st["place"]));   // where it sits: [dx, dy, dz, yaw, tiltX, tiltZ] (world/placement.h)
  } else if (op == "fillBlocks" && s && st.contains("from") && st.contains("to")) {   // fillBlocks{from:[x,y,z], to:[x,y,z], key, meta}: a box set
    // straight in the world you're in (any height: the side realms' bands too, which /fill leaves alone)
    const BlockId id = reg().blockId(st.value("key", "air"));
    const u8 fm = (u8)st.value("meta", 0);
    const ivec3 a(st["from"][0].get<int>(), st["from"][1].get<int>(), st["from"][2].get<int>()), b(st["to"][0].get<int>(), st["to"][1].get<int>(), st["to"][2].get<int>());
    const ivec3 lo = glm::min(a, b), hi = glm::max(a, b);
    for (int y = lo.y; y <= hi.y; y++) for (int z = lo.z; z <= hi.z; z++) for (int x = lo.x; x <= hi.x; x++) s->world().setBlock(x, y, z, id, fm);
  } else if (op == "tpsite" && p && s) {   // tpsite{n, off}: to the ship's debris site n (sim/ship.cpp), "off" blocks south of it
    const json& rec = s->level->info.data.contains("ship") ? s->level->info.data["ship"] : json();
    if (rec.is_object() && rec.contains("sites")) for (const json& site : rec["sites"]) if (site.value("n", 0) == st.value("n", 1)) {
      p->realm = REALM_MAIN; const float off = st.value("off", 6.f);
      const float y = site.contains("y") ? (float)site.value("y", 0) + st.value("up", 8.f) : (float)(dimBase(DIM_OVERWORLD) + 200);   // (built: just over it)
      p->pos = vec3(site.value("x", 0) + 0.5f, y, site.value("z", 0) + 0.5f + off); p->vel = vec3(0); p->hasFallStart = false;
      DQ_LOG("test: tpsite %d at %d %d", site.value("n", 1), site.value("x", 0), site.value("z", 0));
      return;
    }
    result(false, "tpsite: no such site (the ship's power on yet?)");
  } else if (op == "lookGlobe" && p) {   // lookGlobe{nth}: aim at the sky's nth biggest body globe drawn now (0 the biggest), logging them all
    const SkyEnv& E = currentSkyEnv();
    std::vector<const SkyGlobe*> G; for (const SkyGlobe& g : E.globes) if (!g.ground) G.push_back(&g);
    std::sort(G.begin(), G.end(), [](const SkyGlobe* a, const SkyGlobe* b) { return a->angRadius > b->angRadius; });
    DQ_LOG("test: sky sun %.2f %.2f %.2f day %.2f time %.0f", E.sunDir.x, E.sunDir.y, E.sunDir.z, E.day, s ? s->level->info.time : -1.0);
    for (const SkyGlobe* g : G) DQ_LOG("test: globe %s dir %.2f %.2f %.2f r %.4f lit %.2f", g->look ? g->look->key.c_str() : "?", g->dir.x, g->dir.y, g->dir.z, g->angRadius, g->lit);
    const size_t n = (size_t)st.value("nth", 0);
    if (n < G.size()) { const vec3 d = G[n]->dir; p->yaw = std::atan2(-d.x, -d.z); p->pitch = std::asin(std::clamp(d.y, -1.f, 1.f)); }
    else result(false, "lookGlobe: no such globe in the sky");
  } else if (op == "toMain" && p && s) {   // toMain: off the ship, down on the home world at its spawn
    p->realm = REALM_MAIN; p->pos = s->level->info.spawn; p->vel = vec3(0); p->hasFallStart = false; p->fallDist = 0;
  } else if (op == "nearParked" && p && s) {   // nearParked{dx,dy,dz}: that far off the parked ship's hull middle (world axes) in the world it hangs over
    ShipXform X;
    if (shipParkedOverXform(*s->level, X)) {
      const ShipFootprint F = shipFootprint(*s->level);
      const glm::dvec3 mid = X.toOuter(F.anchor + glm::dvec3((F.lo + F.hi) * 0.5f));
      p->realm = X.realm; p->pos = vec3(mid + glm::dvec3(st.value("dx", 0.0), st.value("dy", 0.0), st.value("dz", 0.0))); p->vel = vec3(0);
      DQ_LOG("test: parked ship's middle %.1f %.1f %.1f (realm %d); you at %.1f %.1f %.1f", mid.x, mid.y, mid.z, X.realm, p->pos.x, p->pos.y, p->pos.z);
    } else result(false, "nearParked: the ship isn't hanging over a round world");
  } else if (op == "tpship" && p && s) {   // aboard your ship, by its pad
    const ShipLayout& L = shipLayout(shipDesignOf(*s->level));
    p->realm = REALM_SHIP; p->pos = L.stand() + vec3(0, (float)dimBase(DIM_OVERWORLD), 0); p->vel = vec3(0); p->hasFallStart = false;
  } else if (op == "viewDocked" && p && s) {   // viewDocked{dx, dy, dz}: stand that far (blocks, the ship's own axes) off the docked ship's middle, looking at it
    ShipAssembly A; vec3 mid, eye;
    if (!shipAssemblyOf(*s->level, A) || A.spine.empty()) { result(false, "a docked ship to look at"); return; }
    const float zm = (float)(A.spine.front().z + A.spine.back().z + A.spine.back().def->length) * 0.5f;
    if (!handHullToWorld(*s->level, vec3(0, 1.5f, zm), mid) || !handHullToWorld(*s->level, vec3(st.value("dx", 14.f), 1.5f + st.value("dy", 4.f), zm + st.value("dz", 10.f)), eye)) { result(false, "the ship docked"); return; }
    p->pos = eye - vec3(0, p->eye, 0); p->prevPos = p->pos; p->vel = vec3(0);
    const vec3 look = glm::normalize(mid - eye);
    p->pitch = std::asin(std::clamp(look.y, -1.f, 1.f)); p->yaw = std::atan2(-look.x, -look.z);
  } else if (op == "aimSnap" && p && s) {   // aimSnap{i, dist}: stand dist blocks off the i'th lit place of the hands-on builder (sim/ship_build_hands.h) and look at it
    const auto S = handSnaps(*s->level, *p);
    const int k = st.value("i", 0) < 0 ? (int)S.size() + st.value("i", 0) : st.value("i", 0);   // (-1: the last)
    if (k < 0 || k >= (int)S.size()) { result(false, "a lit place " + std::to_string(k) + " (" + std::to_string(S.size()) + " lit)"); return; }
    vec3 mid; handHullToWorld(*s->level, vec3(0, 2, 0), mid);
    vec3 d = S[(size_t)k].at - mid; d.y = 0;
    if (glm::length(d) < 0.5f) d = vec3(1, 0, 0);
    d = glm::normalize(d);
    const float dist = st.value("dist", 7.f);
    p->pos = vec3(S[(size_t)k].at.x + d.x * dist, p->pos.y, S[(size_t)k].at.z + d.z * dist); p->prevPos = p->pos; p->vel = vec3(0);
    const vec3 look = glm::normalize(S[(size_t)k].at - (vec3(p->pos) + vec3(0, p->eye, 0)));
    p->pitch = std::asin(std::clamp(look.y, -1.f, 1.f)); p->yaw = std::atan2(-look.x, -look.z);
    result(true, "looking at lit place " + std::to_string(k) + " of " + std::to_string(S.size()) + ": " + S[(size_t)k].label);
  } else if (op == "aimShip" && p && s) {   // aimShip{what: breaker|pad|status|fault, key}: stand within reach of it aboard this world's ship, looking at it
    const ShipLayout& L = shipLayout(shipDesignOf(*s->level));
    const std::string what = st.value("what", std::string("fault"));
    ivec3 t = what == "breaker" ? L.breaker : what == "pad" ? L.pad : what == "status" ? L.status : ivec3(0, -1000, 0);
    if (what == "fault") { auto it = L.faults.find(st.value("key", std::string())); if (it != L.faults.end()) t = it->second; }
    const int base = dimBase(DIM_OVERWORLD);
    t.y += base;
    R.lastFound = t;   // (screenLook {found: true}: its readout)
    World& w = s->level->world(REALM_SHIP);
    const Registry& R = reg();
    const vec3 tc = vec3(t) + vec3(0.5f);
    auto clear = [&](int x, int y, int z) { const BlockId b = w.getBlock(x, y, z); return b == 0 || !R.tSolid[b]; };
    vec3 best(0); float bd = 1e9f;
    for (int dz = -5; dz <= 5; dz++) for (int dx = -5; dx <= 5; dx++) {
      const int x = t.x + dx, z = t.z + dz, y = base + SHIP_DECK_Y;
      if (!clear(x, y, z) || !clear(x, y + 1, z) || clear(x, y - 1, z) || ivec3(x, y, z) == t || ivec3(x, y + 1, z) == t) continue;
      const vec3 eye(x + 0.5f, y + p->eye, z + 0.5f);
      const float dist = glm::distance(eye, tc);
      if (dist > 4.6f || dist >= bd) continue;   // (the reach is 5; test_ship holds every panel to 4.5)
      const RayHit h = raycastBlocks(w, glm::dvec3(eye), glm::normalize(tc - eye), 6.f);   // (the look itself lands on it: nothing in the way)
      if (h.hit && h.block == t) { bd = dist; best = vec3(x + 0.5f, (float)y, z + 0.5f); }
    }
    if (bd > 100) { result(false, "aimShip: nowhere to stand within reach of the " + what + " " + st.value("key", std::string())); return; }
    p->realm = REALM_SHIP; p->pos = best; p->vel = vec3(0); p->hasFallStart = false;
    const vec3 d = glm::normalize(tc - (p->pos + vec3(0, p->eye, 0)));
    p->pitch = std::asin(std::clamp(d.y, -1.f, 1.f)); p->yaw = std::atan2(-d.x, -d.z);
    const RayHit h = raycastBlocks(w, glm::dvec3(p->pos) + glm::dvec3(0, p->eye, 0), d, 6.f);
    DQ_LOG("test: aimShip %s %s at %d %d %d from %.1f %.1f %.1f: the look hits %d %d %d (%s)", what.c_str(), st.value("key", std::string()).c_str(), t.x, t.y, t.z,
           p->pos.x, p->pos.y, p->pos.z, h.block.x, h.block.y, h.block.z, h.hit ? R.block(h.id).key.c_str() : "nothing");
  } else if (op == "shipBuild" && s && p) {   // shipBuild{...}: the station workshop's builder (sim/ship_builder.h), as its screen
    // would: open (the terminal's use), earn (coins), buy (a blueprint), make (a part from it), salvage (a part from a wreck
    // with seed), fit (the part in the bags at the snap'th place it fits), remove (spine: true/false, index)
    Level& lv = *s->level; std::string why;
    if (st.value("open", false)) result(stationOpenShipBuilder(lv, *p), "the ship builder opened at the workshop");
    if (st.contains("earn")) walletEarn(lv, *p, st.value("earn", 0), "a test's coins");
    if (st.contains("buy")) result(buyBlueprint(lv, *p, st.value("buy", std::string())), "bought the " + st.value("buy", std::string()) + " blueprint");
    if (st.contains("make")) { why.clear(); const bool ok = shipPartMake(lv, *p, st.value("make", std::string()), &why); result(ok, "made a " + st.value("make", std::string()) + (why.empty() ? std::string() : ": " + why)); }
    if (st.contains("salvage")) { const ItemStack part = shipPartSalvaged(st.value("salvage", std::string()), st.value("seed", 1ull)); p->inv.push_back(part); for (size_t i = 0; i + 1 < p->inv.size(); i++) if (p->inv[i].empty()) { p->inv[i] = part; p->inv.pop_back(); break; } }
    if (st.contains("fit")) {
      why.clear();
      const std::string mod = st.value("fit", std::string());
      int slot = -1; for (size_t i = 0; i < p->inv.size(); i++) { std::string m, c; if (shipPartOf(p->inv[i], m, c) && m == mod) { slot = (int)i; break; } }
      ShipAssembly A; shipAssemblyOf(lv, A);
      const auto snaps = shipSnaps(A, mod);
      const int k = st.value("snap", 0);
      const bool ok = slot >= 0 && k >= 0 && k < (int)snaps.size() && shipBuilderFit(lv, *p, snaps[(size_t)k], slot, &why);
      result(ok, "fitted the " + mod + (k >= 0 && k < (int)snaps.size() ? " on " + snaps[(size_t)k].label : std::string()) + (why.empty() ? std::string() : ": " + why));
    }
    if (st.contains("remove")) { why.clear(); const bool ok = shipBuilderRemove(lv, *p, st.value("spine", false), st.value("remove", 0), &why); result(ok, "took a module off" + (why.empty() ? std::string() : ": " + why)); }
    if (st.contains("expectPaint") || st.contains("expectPainted")) {   // the ship's paint scheme; how many parts wear their own colour
      ShipAssembly A; shipAssemblyOf(lv, A);
      if (st.contains("expectPaint")) result(A.paint == st.value("expectPaint", std::string()), "the ship's paint " + (A.paint.empty() ? std::string("(bare)") : A.paint));
      int own = 0; for (auto* L : {&A.spine, &A.mounts}) for (const PlacedModule& m : *L) own += m.params.is_object() && m.params.contains("paint");
      if (st.contains("expectPainted")) result(own == st.value("expectPainted", 0), std::to_string(own) + " parts in their own colour");
    }
    if (st.contains("expectSpine") || st.contains("expectMounts")) {
      ShipAssembly A; shipAssemblyOf(lv, A);
      if (st.contains("expectSpine")) result((int)A.spine.size() == st.value("expectSpine", 0), "the ship's spine " + std::to_string(A.spine.size()) + " modules");
      if (st.contains("expectMounts")) result((int)A.mounts.size() == st.value("expectMounts", 0), "the ship's mounts " + std::to_string(A.mounts.size()));
    }
    if (st.contains("expectPart")) {   // a part in the bags of that module (and cut, if given)
      bool has = false; for (auto& it : p->inv) { std::string m, c; if (shipPartOf(it, m, c) && m == st.value("expectPart", std::string()) && (!st.contains("cut") || c == st.value("cut", std::string()))) has = true; }
      result(has, "a " + st.value("expectPart", std::string()) + " part in the bags");
    }
  } else if (op == "shipState" && s) {   // shipState{level, fuel, power}: the ship's record set straight (sim/ship.cpp)
    json& r = s->level->info.data["ship"]; if (!r.is_object()) r = json::object();
    for (const char* k : {"level", "fuel", "power", "orbit"}) if (st.contains(k)) r[k] = st[k];
    if (st.value("arrive", false) && r.contains("travel") && r["travel"].is_object()) { json& T = r["travel"]; T["t"] = 3.0 + T.value("cruise", 0.0) - 0.05; T["cruising"] = true; }   // (the trip's end, next tick)
  } else if (op == "compRun" && s && p) {   // compRun{x, y, z (rel: from the anchor), src?}: a ship computer runs its program (the example if none)
    std::vector<ShipAsmError> errs;
    const bool ok = compRun(*s->level, p->realm, at(st), st.value("src", std::string(SHIPCOMP_HELLO)), errs);
    result(ok, "the computer runs its program" + (errs.empty() ? std::string() : " (line " + std::to_string(errs[0].line) + ": " + errs[0].what + ")"));
  } else if (op == "room" && s && p) {   // room: is the air where you stand shut in? (sim/rooms.h) and if not, where it gets out
    const RoomCheck rc = roomAround(s->level->world(p->realm), ivec3(ifloor(p->pos.x), ifloor(p->pos.y + p->eye), ifloor(p->pos.z)));
    DQ_LOG("test: room %s, %d cells, leak at %d %d %d", rc.sealed ? "sealed" : "open", rc.cells, rc.leak.x, rc.leak.y, rc.leak.z);
  } else if (op == "tpHatch" && s && p) {   // tpHatch{down, wing}: beside the keel's hatch on the deck; (down) on the lower deck's floor; (wing -1/1) in that wing
    const json& R = s->level->info.data["ship"];
    const json& h = R["hatch"]; const json& d = R["lowerDeck"];
    if (!h.is_array() || h.size() != 3 || !d.is_array() || d.size() != 6) result(false, "the ship has a hatch and a lower deck");
    else {
      const int base = dimBase(DIM_OVERWORLD);
      const ivec3 c(h[0].get<int>(), h[1].get<int>(), h[2].get<int>());
      const int floor = d[1].get<int>() + 1, wing = st.value("wing", 0);
      if (wing) p->pos = vec3((wing < 0 ? d[0].get<int>() - 3 : d[3].get<int>() + 3) + 0.5f, (float)(base + floor), c.z + 0.5f);
      else if (st.value("down", false)) p->pos = vec3(c.x + 0.5f, (float)(base + floor), c.z + 2.5f);
      else p->pos = vec3(c.x + 0.5f, (float)(base + c.y), c.z + 2.5f);
      p->vel = vec3(0);
    }
  } else if (op == "tryPlace" && s && p) {   // tryPlace{x,y,z,key,expect}: as if the player put the block there (the blockPlace event says yes or no)
    const ivec3 b = at(st);
    const bool ok = !s->level->events || s->level->events->emit("blockPlace", json::array({p->name, b.x, b.y, b.z, st.value("key", std::string("stone"))}));
    result(ok == st.value("expect", true), std::string("a block put down at ") + std::to_string(b.x) + " " + std::to_string(b.y) + " " + std::to_string(b.z) + (ok ? " allowed" : " refused"));
  } else more = true;
  // The steps go on as a second chain: MSVC counts each else-if as one more nested block and stops past ~128 (C1061).
  if (!more) return;
  if (op == "slay" && s && p) {   // slay{entity, near}: the nearest creature of that type, killed by the player's hand
    std::string t = st.value("entity", ""); Entity* best = nullptr; float bd = st.value("near", 64.f);
    for (auto& e : s->level->entities()) if (e && !e->removed && e.get() != p && e->type == t && glm::distance(e->pos, p->pos) < bd) { bd = glm::distance(e->pos, p->pos); best = e.get(); }
    if (!best) result(false, "slay: no " + t + " near");
    else { DamageSource ds; ds.attacker = p->id; ds.bypass = true; ds.knock = 0; damageEntity(*s->level, *best, 100000.f, ds); }
  } else if (op == "job" && s && p) {   // job{index, expect}: take or turn in today's job at the waystation's board (sim/station.h)
    const auto J = stationJobs(*s->level, p->realm);
    const int i = st.value("index", 0);
    if (i < 0 || i >= (int)J.size()) result(false, "job: no job " + std::to_string(i));
    else {
      DQ_LOG("test: job %d is %s (%s, need %d)", i, J[i].title.c_str(), J[i].kind.c_str(), J[i].need);
      const bool ok = stationJobAct(*s->level, *p, J[i].id);
      result(ok == st.value("expect", true), "job " + J[i].title + (ok ? " taken or turned in" : " refused"));
    }
  } else if (op == "jobPrep" && s && p) {   // jobPrep{index}: what a job needs, handed over (a delivery's goods), or where (a bounty's world, its creature beside you)
    const auto J = stationJobs(*s->level, p->realm);
    const int i = st.value("index", 0);
    if (i >= 0 && i < (int)J.size()) {
      if (J[i].kind == "deliver") p->give(ItemStack(J[i].item, J[i].need));
      DQ_LOG("test: jobPrep %d: %s %s %s x%d", i, J[i].kind.c_str(), J[i].item.c_str(), J[i].type.c_str(), J[i].need);
    }
  } else if (op == "stars") {   // stars: the stars past the home system and their worlds, logged (gen/space_bodies.h)
    for (const StarSystem& S : starSystems()) {
      DQ_LOG("test: star %s %s (%s, ring %d, jump %d cells)", S.key.c_str(), S.name.c_str(), S.star.c_str(), S.ring, S.jumpCost);
      for (const std::string& w : S.worlds) if (const BodyCard* b = bodyCard(w))
        DQ_LOG("test:   %s %s: %s, air %s, gravity %.2f, %d/%d C, rad %d, realm %d", w.c_str(), b->name.c_str(), b->kind.c_str(), b->air.c_str(), b->gravity, (int)b->tempDay, (int)b->tempNight, b->rad, b->realm);
    }
  } else if (op == "fault" && s) {   // fault{kind}: a part damaged now (sim/ship_damage.h: "pulse", "shield" ...; the old names "coil", "breaker" too)
    shipStartFault(*s->level, st.value("kind", std::string("pulse")));
  } else if (op == "repairTech" && s && p) {   // repairTech{key}: the damaged part repaired from the bag, as the status screen's REPAIR
    shipTechRepairOrSend(*s->level, *p, st.value("key", std::string("pulse")));
  } else if (op == "stormNow" && s && p) {   // stormNow: the clock moved on to the next storm on this world, two minutes in (gen/space_bodies.h)
    const BodyCard* b = bodyOfRealm(p->realm);
    bool found = false;
    if (b) for (int k = 0; k < 2000 && !found; k++) {
      const double t = std::floor(((double)s->level->info.day * DAY_LEN + s->level->info.time) / 600.0 + k / 4) * 600.0 + 100.0 + 60.0 * (k % 4);
      int kind = 0;
      const double sunT = std::fmod(t / ((double)DAY_LEN * std::max(0.05f, b->dayDays)), 1.0);
      if (st.value("day", true) && std::sin(sunT * 6.2831853) < 0.4) continue;   // (by day, so it can be seen)
      if (bodyStorm(*b, s->level->info.seed, (i64)std::floor(t / DAY_LEN), std::fmod(t, (double)DAY_LEN), kind) > 0.3f) {
        s->level->info.day = (i64)std::floor(t / DAY_LEN); s->level->info.time = std::fmod(t, (double)DAY_LEN); found = true;
        DQ_LOG("test: a %s on %s, day %lld", kind == 2 ? "blizzard" : kind == 3 ? "lightning storm" : "dust storm", b->name.c_str(), (long long)s->level->info.day);
      }
    }
    result(found, "a storm to be had on this world");
  } else if (op == "deal" && s && p) {   // deal{stall, index | item + sells}: buy (or sell) once at the waystation (sim/station.h); "item": its line by name (sells: the stall's sale, else what it buys)
    const std::string stall = st.value("stall", std::string("depot"));
    const int idx = st.contains("item") ? stationLineIndex(*s->level, stall, st.value("item", std::string()), st.value("sells", true)) : st.value("index", 0);
    const bool ok = idx >= 0 && stationDeal(*s->level, *p, stall, idx);
    result(ok == st.value("expect", true), "a deal at the " + st.value("stall", std::string("depot")) + (ok ? " made" : " refused"));
  } else if (op == "behind" && s && p) {   // behind{dist}: stand that far behind the nearest other player, looking at their head (their back to you)
    Entity* best = nullptr; float bd = 1e9f;
    for (auto& e : s->level->entities()) if (e && !e->removed && e.get() != p && e->realm == p->realm && e->isPlayer()) { const float d = glm::distance(e->pos, p->pos); if (d < bd) { bd = d; best = e.get(); } }
    if (!best) { result(false, "behind: no other player here"); return; }
    const vec3 fwd(-std::sin(best->yaw), 0, -std::cos(best->yaw));
    p->pos = best->pos - fwd * st.value("dist", 2.5f); p->vel = vec3(0); p->prevPos = p->pos;
    const vec3 d = best->pos + vec3(0, 1.5f, 0) - (p->pos + vec3(0, p->eye, 0));
    p->yaw = std::atan2(-d.x, -d.z); p->pitch = std::atan2(d.y, std::hypot(d.x, d.z));
  } else if (op == "suit" && p) {   // suit{tank}: the helmet's tank set to that many seconds of air (sim/suit.h; shots of a low tank)
    if (st.contains("tank")) p->suitTank = st.value("tank", -1.f);
  } else if (op == "aimSlot" && s && p) {   // aimSlot{x,y,z (rel), slot}: look at a store's slot as a hand would reach it (sim/chest_work.h chestSlotAim)
    const ivec3 b = at(st); const vec3 t = chestSlotAim(s->world(), b, st.value("slot", 0));
    const vec3 d = glm::normalize(t - (p->pos + vec3(0, p->eye, 0)));
    p->pitch = std::asin(std::clamp(d.y, -1.f, 1.f)); p->yaw = std::atan2(-d.x, -d.z);
  } else if (op == "useBlock" && s && p) {   // useBlock{x,y,z}: as if the player used that block (aimed and right-clicked)
    const ivec3 b = st.value("found", false) ? R.lastFound : at(st); const vec3 c = vec3(b) + vec3(0.5f);   // ("found": the block "find" found)
    const vec3 d = glm::normalize(c - (p->pos + vec3(0, p->eye, 0)));
    p->pitch = std::asin(std::clamp(d.y, -1.f, 1.f)); p->yaw = std::atan2(-d.x, -d.z);
  } else if (op == "travel" && s && p) {   // travel{to}: set off as the nav table would
    shipTravel(*s->level, *p, st.value("to", std::string("home")));
  } else if (op == "rule" && s) {   // rule{key, value}: set a world rule (shipStart, realSky...) on the open world
    if (!s->level->info.rules.is_object()) s->level->info.rules = json::object();
    s->level->info.rules[st.value("key", std::string())] = st.contains("value") ? st["value"] : json(true);
  } else if (op == "hearReset") {   // hearReset: forget the sounds heard so far (the next "heard" counts only what's after)
    if (a.audio) a.audio->heard(true);
  } else if (op == "shipLevel" && s) {   // shipLevel{n}: the ship's repairs done set straight (shots of a mended ship: sim/ship.cpp)
    json& d = s->level->info.data["ship"]; if (!d.is_object()) d = json::object();
    d["level"] = st.value("n", 0);
  } else if (op == "expect") {
    if (st.contains("realm") && p) result(p->realm == st.value("realm", 0), "in realm " + std::to_string(st.value("realm", 0)) + " (in " + std::to_string(p->realm) + ")");
    if (st.contains("wayGates") && s) {   // wayGates: how many waystone gates stand open in the world (sim/way_net.h); "wayPlace": the realm you're in is that place
      const json& G = s->level->info.data.value("wayGates", json::object());
      result((int)G.size() == st.value("wayGates", 0), "waystone gates open: " + std::to_string(G.size()) + " (want " + std::to_string(st.value("wayGates", 0)) + ")");
    }
    if (st.contains("wayPlace") && s && p) result(wayPlaceOfRealm(*s->level, p->realm) == st.value("wayPlace", std::string()), "at " + wayPlaceOfRealm(*s->level, p->realm) + " (want " + st.value("wayPlace", std::string()) + ")");
    if ((st.contains("feetAbove") || st.contains("feetBelow")) && p) {   // where the player's feet are (global y)
      const float y = p->pos.y, lo = st.value("feetAbove", -1e9f), hi = st.value("feetBelow", 1e9f);
      result(y > lo && y < hi, "feet at " + std::to_string(y) + " (between " + std::to_string(lo) + " and " + std::to_string(hi) + ")");
    }
    // the sound (audio/): a sound made on the fly started lately ("heard"), a layer of the place's bed sounding ("bed") or
    // silent ("noBed"), the music's mood ("music": the start of its name, or of one of several split by |)
    if (a.audio && (st.contains("heard") || st.contains("bed") || st.contains("noBed") || st.contains("music"))) {
      static const char* BN[] = {"air", "fan", "hum", "buzz", "engine", "", "", "", "roar", "hyper", "wind", "", "", "hiss", "", "rumble", "", "drone", "", "crackle", "", "breath", "", "murmur", "machine", "star", "muffle"};
      auto layer = [&](const std::string& n) { for (int i = 0; i < (int)(sizeof(BN) / sizeof(BN[0])); i++) if (n == BN[i]) return a.audio->bedLevel(i); return -1.f; };
      if (st.contains("heard")) { bool h = false; for (auto& n : a.audio->heard()) h |= n == st.value("heard", std::string()); result(h, "heard " + st.value("heard", std::string())); }
      if (st.contains("bed")) for (auto& n : st["bed"]) { const float v = layer(n.get<std::string>()); result(v > 0.05f, "the bed's " + n.get<std::string>() + " sounding (" + std::to_string(v) + ")"); }
      if (st.contains("noBed")) for (auto& n : st["noBed"]) { const float v = layer(n.get<std::string>()); result(v >= 0 && v < 0.05f, "the bed's " + n.get<std::string>() + " quiet (" + std::to_string(v) + ")"); }
      if (st.contains("music")) {
        const std::string m = a.audio->musicMood(), want = st.value("music", std::string());
        bool ok = false; size_t b = 0;
        for (size_t e = 0; e <= want.size(); e++) if (e == want.size() || want[e] == '|') { const std::string w = want.substr(b, e - b); ok |= !m.empty() && m.rfind(w, 0) == 0; b = e + 1; }
        result(ok, "the music: " + want + " (playing '" + m + "')");
      }
    }
    // the Compendium (sim/rpg.h): dexMet "deer" (in it), and the scanner's marks out (scanMarks n: at least that many)
    if (st.contains("dexMet") && p) { const std::string k = st.value("dexMet", std::string()); result(dexKills(*p, k) >= 0, "the Compendium has " + k); }
    if (st.contains("visorDone") && p) { const ScanState& S = scanStateOf(*p); result(S.target != 0 && S.foundAt > 0, "the analysis visor identified " + S.label + " (" + S.status + ")"); }
    if (st.contains("scanMarks") && p) { const int n = (int)scanStateOf(*p).marks.size(); result(n >= st.value("scanMarks", 1), "the scan marked " + std::to_string(n)); }
    // the screens in the world (ui/world_screens.h): wscreen "engaged computer PROG" (each word must be in it; "none")
    if (st.contains("wscreen")) {
      const std::string got = worldScreenDebug(), want = st.value("wscreen", std::string());
      bool ok = true; size_t a0 = 0;
      while (a0 < want.size()) { size_t b0 = want.find(' ', a0); if (b0 == std::string::npos) b0 = want.size(); if (b0 > a0 && got.find(want.substr(a0, b0 - a0)) == std::string::npos) ok = false; a0 = b0 + 1; }
      if (!want.empty() && want[0] == '!') ok = got.find(want.substr(1)) == std::string::npos;   // ("!engaged": let go)
      result(ok, "screen in the world: " + want + " (" + got + ")");
    }
    if (st.contains("fab") && s) {   // fab: "printing" | "ready" | "none", the fabricator "find" found (sim/fabricator.h)
      const FabState fs = fabState(*s->level, s->world(), R.lastFound);
      const std::string got = fs.ready ? "ready" : fs.printing ? "printing" : "none";
      result(got == st.value("fab", std::string()), "the fabricator " + st.value("fab", std::string()) + " (" + got + (fs.out.empty() ? "" : " " + fs.out) + ")");
    }
    if (st.contains("propOpen") && st["propOpen"].is_array()) {   // propOpen:[x,y,z] (rel), open:true/false: a crate's lid up, a locker's doors wide
      const ivec3 b = at(st, "propOpen"); const float o = propOpenNow(b); const bool want = st.value("open", true);
      result(want ? o > 0.9f : o < 0.05f, std::string("the container at ") + std::to_string(b.x) + " " + std::to_string(b.y) + " " + std::to_string(b.z) + (want ? " open" : " shut") + " (" + std::to_string(o) + ")");
    }
    if (st.contains("underWay") && s) result(shipInTransit(*s->level) == st.value("underWay", true), std::string("the ship ") + (st.value("underWay", true) ? "under way" : "in orbit") + (shipInTransit(*s->level) ? " (under way to " + s->level->info.data["ship"]["travel"].value("to", std::string()) + ")" : " (in orbit)"));
    if (st.contains("inHold") && s && st["inHold"].is_object()) for (auto& [k, v] : st["inHold"].items())   // inHold{item: n}: in the ship's hold (sim/ship_hold.h)
      result(shipHoldCount(*s->level, k) == v.get<int>(), "the ship's hold holds " + std::to_string(shipHoldCount(*s->level, k)) + " " + k + " (want " + std::to_string(v.get<int>()) + ")");
    if (st.contains("rocksMined") && s) {   // rocksMined: at least that many of the field's rocks broken just now (sim/space_places.h)
      const SpacePlace* F = shipField(*s->level);
      const int n = F ? rocksMined(s->level->info, F->key) : -1;
      result(n >= st.value("rocksMined", 1), "rocks mined in the field: " + std::to_string(n) + " (want " + std::to_string(st.value("rocksMined", 1)) + ")");
    }
    if (st.contains("holdSlots") && s) result(shipHoldSlots(*s->level) == st.value("holdSlots", 0), "the ship's hold has " + std::to_string(shipHoldSlots(*s->level)) + " slots");
    if (st.contains("spawnRealm") && p) result(p->spawnPoint.y >= 0 && p->spawnRealm == st.value("spawnRealm", 0), "spawn in realm " + std::to_string(st.value("spawnRealm", 0)) + " (in " + std::to_string(p->spawnRealm) + (p->spawnPoint.y >= 0 ? "" : ", none set") + ")");   // (a bed anywhere: sim/beds.h)
    if (st.contains("sleeping") && p) result(p->sleeping == st.value("sleeping", false), std::string(st.value("sleeping", false) ? "asleep" : "awake") + (p->sleeping ? " (asleep)" : " (awake)"));
    if ((st.contains("settleQuests") || st.contains("settleDone") || st.contains("settleRoom")) && p) {   // your settlement jobs (sim/settlements.h)
      const json S = p->data.is_object() ? p->data.value("settle", json::object()) : json::object();
      const int nq = (int)S.value("q", json::object()).size(), done = S.value("n", 0);
      if (st.contains("settleQuests")) result(nq == st.value("settleQuests", 0), "settlement jobs taken: " + std::to_string(st.value("settleQuests", 0)) + " (" + std::to_string(nq) + ")");
      if (st.contains("settleDone")) result(done >= st.value("settleDone", 0), "settlement jobs done: " + std::to_string(st.value("settleDone", 0)) + " at least (" + std::to_string(done) + ")");
      if (st.contains("settleRoom")) result(S.contains("room") == st.value("settleRoom", false), std::string("a bed rented: ") + (S.contains("room") ? "yes" : "no"));
    }
    if (st.contains("itemAtLeast") && p) {   // {"itemAtLeast": n, "item": key}: so many in the bags
      int n = 0; for (const ItemStack& s2 : p->inv) if (!s2.empty() && s2.id == st.value("item", std::string())) n += s2.n;
      result(n >= st.value("itemAtLeast", 0), st.value("item", std::string()) + " in the bags: " + std::to_string(st.value("itemAtLeast", 0)) + " at least (" + std::to_string(n) + ")");
    }
    if (st.contains("techSlot") && p) {   // techSlot (0 head, 1 body, 2 legs) holds the chip "tech" ("" empty): sim/tech.h
      const int sl = st.value("techSlot", 0); const std::string want = st.value("tech", std::string());
      const std::string has = sl >= 0 && sl < (int)p->tech.size() ? p->tech[(size_t)sl].id : std::string();
      result(has == want, "tech slot " + std::to_string(sl) + " holds " + (want.empty() ? std::string("nothing") : want) + " (" + (has.empty() ? std::string("empty") : has) + ")");
    }
    if (st.contains("bedEye") && st["bedEye"].is_array() && st["bedEye"].size() == 2) {   // bedEye:[lo, hi]: lying down, your eyes this high (rel: over the anchor)
      vec3 be; float by = 0, br = 0;
      const bool lying = bedEyeWorld(be, by, br);
      const float y = be.y - (st.value("rel", false) ? (float)R.anchor.y : 0.f), lo = st["bedEye"][0].get<float>(), hi = st["bedEye"][1].get<float>();
      result(lying && y >= lo && y <= hi, lying ? strFormat("in bed, eyes %.2f up (want %.2f..%.2f)", y, lo, hi) : std::string("not lying in a bed"));
    }
    if (st.contains("riding") && p) result((p->riding != 0) == st.value("riding", false), std::string(st.value("riding", false) ? "sitting or riding" : "on foot") + " (riding " + std::to_string(p->riding) + ")");
    if (st.contains("air") && s && p) {   // the air where you are (sim/suit.h: breathable thin none poison)
      const std::string a = placeAirName(placeAir(*s->level, *p));
      result(a == st.value("air", std::string()), "the air here is " + st.value("air", std::string()) + " (" + a + ")");
    }
    if (st.contains("gravity") && s && p) result(std::fabs(placeGravity(*s->level, *p) - st.value("gravity", 1.f)) < 0.01f, "gravity here " + strFormat("%g", st.value("gravity", 1.f)) + " (" + strFormat("%g", placeGravity(*s->level, *p)) + ")");
    if (st.contains("speedBelow") && p) result(glm::length(p->vel) < st.value("speedBelow", 0.f), "moving slower than " + strFormat("%g", st.value("speedBelow", 0.f)) + " (" + strFormat("%.2f", glm::length(p->vel)) + ")");
    if (st.contains("speedAbove") && p) result(glm::length(p->vel) > st.value("speedAbove", 0.f), "moving faster than " + strFormat("%g", st.value("speedAbove", 0.f)) + " (" + strFormat("%.2f", glm::length(p->vel)) + ")");
    if (st.contains("packFuelBelow") && p) result(p->packFuel < st.value("packFuelBelow", 0.f), "the pack's fuel under " + strFormat("%g", st.value("packFuelBelow", 0.f)) + " (" + strFormat("%.1f", p->packFuel) + ")");
    if (st.contains("packFuelAbove") && p) result(p->packFuel > st.value("packFuelAbove", 0.f), "the pack's fuel over " + strFormat("%g", st.value("packFuelAbove", 0.f)) + " (" + strFormat("%.1f", p->packFuel) + ")");
    if (st.contains("drift") && p) result(p->dampOff == st.value("drift", false), std::string("the pack's dampening ") + (st.value("drift", false) ? "off (drift)" : "on") + (p->dampOff ? " (off)" : " (on)"));   // (sim/space_move.cpp)
    if (st.contains("adrift") && p) result(p->adrift == st.value("adrift", true), std::string(st.value("adrift", true) ? "floating" : "not floating") + (p->adrift ? " (floating)" : " (not floating)"));
    if (st.contains("yAbove") && p) result(p->pos.y > st.value("yAbove", 0.f), "higher than " + strFormat("%g", st.value("yAbove", 0.f)) + " (" + strFormat("%.2f", p->pos.y) + ")");
    if (st.contains("visor") && p) result(p->visorDown == st.value("visor", false), std::string("the visor ") + (st.value("visor", false) ? "down" : "up") + " (" + (p->visorDown ? "down" : "up") + ")");
    if (st.contains("othersAirBelow") && s && p) {   // the nearest other player's air as we're told it (Player::airPct: net/)
      const Player* o = nullptr; float bd = 1e9f;
      for (auto& e : s->level->entities()) if (e && !e->removed && e.get() != p && e->isPlayer() && glm::distance(e->pos, p->pos) < bd) { bd = glm::distance(e->pos, p->pos); o = static_cast<const Player*>(e.get()); }
      result(o && o->airPct < st.value("othersAirBelow", 100), std::string("the other player's air under ") + std::to_string(st.value("othersAirBelow", 100)) + "% (" + (o ? std::to_string(o->airPct) + "%" : std::string("no one")) + ")");
    }
    if (st.contains("tankBelow") && p) result(p->suitTank < st.value("tankBelow", 0.f), "the helmet's tank under " + strFormat("%g", st.value("tankBelow", 0.f)) + " (" + strFormat("%.1f", p->suitTank) + ")");
    if (st.contains("tankAbove") && p) result(p->suitTank > st.value("tankAbove", 0.f), "the helmet's tank over " + strFormat("%g", st.value("tankAbove", 0.f)) + " (" + strFormat("%.1f", p->suitTank) + ")");
    // the air line (sim/air_lines.h): on it or not; how many tether posts carry air here
    if (st.contains("line") && p) result(((p->airFlags & AIR_LINE) != 0) == st.value("line", false), std::string("on the air line: ") + (st.value("line", false) ? "yes" : "no") + " (" + ((p->airFlags & AIR_LINE) ? "yes" : "no") + ")");
    if (st.contains("linkedPosts") && s && p) { int n = 0; for (const AirNode& a : airNet(*s->level, p->realm).nodes) n += a.kind == AirKind::Post && a.live; result(n == st.value("linkedPosts", 0), "tether posts linked: " + std::to_string(st.value("linkedPosts", 0)) + " (" + std::to_string(n) + ")"); }
    if (st.contains("hpBelow") && p) result(p->hp < st.value("hpBelow", 0.f), "health under " + strFormat("%g", st.value("hpBelow", 0.f)) + " (" + strFormat("%.1f", p->hp) + ")");
    if (st.contains("hpAbove") && p) result(p->hp > st.value("hpAbove", 0.f), "health over " + strFormat("%g", st.value("hpAbove", 0.f)) + " (" + strFormat("%.1f", p->hp) + ")");
    if (st.contains("exposureAbove") && p) result(p->exposure > st.value("exposureAbove", 0.f), "exposure over " + strFormat("%g", st.value("exposureAbove", 0.f)) + " (" + strFormat("%.1f", p->exposure) + ")");
    if (st.contains("exposureBelow") && p) result(p->exposure < st.value("exposureBelow", 0.f), "exposure under " + strFormat("%g", st.value("exposureBelow", 0.f)) + " (" + strFormat("%.1f", p->exposure) + ")");
    if (st.contains("doseAbove") && p) result(p->dose > st.value("doseAbove", 0.f), "radiation dose over " + strFormat("%g", st.value("doseAbove", 0.f)) + " (" + strFormat("%.1f", p->dose) + ")");
    if (st.contains("doseBelow") && p) result(p->dose < st.value("doseBelow", 0.f), "radiation dose under " + strFormat("%g", st.value("doseBelow", 0.f)) + " (" + strFormat("%.1f", p->dose) + ")");
    if (st.contains("monitorOn") && s) { const ivec3 m = at(st); const json* e = s->world().blockEntity(m.x, m.y, m.z); result(e && e->value("on", false) == st.value("monitorOn", true), std::string("the monitor ") + (st.value("monitorOn", true) ? "on" : "off")); }
    if (st.contains("shipLevel") && s) { const int l = s->level->info.data["ship"].value("level", 0); result(l >= st.value("shipLevel", 0), "the ship mended to repair " + std::to_string(l)); }
    if (st.contains("fuelAtLeast") && s) result(shipFuel(*s->level) >= st.value("fuelAtLeast", 0), "the tank holds " + std::to_string(shipFuel(*s->level)));
    if (st.contains("realmNot") && p) result(p->realm != st.value("realmNot", 0), "out of realm " + std::to_string(st.value("realmNot", 0)) + " (in " + std::to_string(p->realm) + ")");
    if (st.contains("underWay") && s) result(shipInTransit(*s->level) == st.value("underWay", true), std::string("the ship ") + (shipInTransit(*s->level) ? "under way" : "in orbit"));
    if (st.contains("orbitPrefix") && s) result(shipOrbitKey(*s->level).rfind(st.value("orbitPrefix", std::string()), 0) == 0, "the ship over " + shipOrbitKey(*s->level));
    if (st.contains("starFromHomeAtLeast") && s) {   // the ship's star (gen/galaxy.h) at least this many light-years from home
      GalaxyStar g; const bool ok = galaxyStar((i32)s->level->info.seed, shipStarKey(*s->level), g);
      const double ly = ok ? glm::distance(g.pos, galaxyHomePos()) : -1;
      result(ok && ly >= st.value("starFromHomeAtLeast", 0.0), "the ship's star " + shipStarKey(*s->level) + " is " + std::to_string((int)std::lround(ly)) + " light-years from home");
    }
    // the fragment trail (sim/trail.h): the fragments the rift has, the next guardian's step, the ship at a step's star
    if (st.contains("riftFrags") && s) { const int f = riftRec(*s->level).value("frags", 0); result(f == st.value("riftFrags", 0), "the rift has drunk " + std::to_string(st.value("riftFrags", 0)) + " fragments (" + std::to_string(f) + ")"); }
    if (st.contains("trailNext") && s) result(trailNext(*s->level) == st.value("trailNext", 0), "the trail's next step " + std::to_string(st.value("trailNext", 0)) + " (" + std::to_string(trailNext(*s->level)) + ")");
    if (st.contains("atFragmentStar") && s) { const TrailPlan& TP = trailPlanOf(*s->level); const int k = st.value("atFragmentStar", 0); const bool ok = TP.ok() && TP.step(k) && shipStarKey(*s->level) == TP.step(k)->star;
      result(ok, "the ship at " + trailStepName(k) + "'s star (at " + shipStarKey(*s->level) + ")"); }
    if (st.contains("driveFitted") && s) result(shipDriveFitted(*s->level, st.value("driveFitted", std::string())), "the drive core carries the " + st.value("driveFitted", std::string()) + " drive");
    if (st.contains("riftStageAtLeast") && s) { const int g = riftRec(*s->level).value("stage", 0); result(g >= st.value("riftStageAtLeast", 0), "the rift at stage " + std::to_string(g)); }
    if (st.contains("jumpRangeAtLeast") && s) result(shipJumpRange(*s->level) >= st.value("jumpRangeAtLeast", 0.0), "the jump range is " + std::to_string((int)std::lround(shipJumpRange(*s->level))) + " light-years");
    if (st.contains("orbit") && s) result(shipOrbitKey(*s->level) == st.value("orbit", std::string()), "the ship over " + st.value("orbit", std::string()) + " (over " + shipOrbitKey(*s->level) + ")");
    if (st.contains("flyMode") && s) { const ShipFlightInfo I = shipFlightInfo(*s->level); result(flyModeName(I.mode) == st.value("flyMode", std::string()), "the ship " + st.value("flyMode", std::string()) + " (" + flyModeName(I.mode) + ", " + flyPhaseName(I.phase) + " over " + I.body + ", " + std::to_string((int)I.speed) + " b/s, " + std::to_string((int)I.altitude) + " up)"); }
    if (st.contains("raidersDownAtLeast") && s) { const CombatState& C = shipCombatOf(*s->level); result(C.downs >= st.value("raidersDownAtLeast", 1), "raiders brought down: " + std::to_string(C.downs) + " (bolts fired " + std::to_string(C.fired) + ")"); }
    if (st.contains("shieldsHit") && s) { const CombatState& C = shipCombatOf(*s->level); result((C.sh < C.shMax || C.hull < C.hullMax) == st.value("shieldsHit", true), "the ship's shields " + std::to_string((int)C.sh) + "/" + std::to_string((int)C.shMax) + ", hull " + std::to_string((int)C.hull)); }
    if (st.contains("firedAtLeast") && s) { const CombatState& C = shipCombatOf(*s->level); result(C.fired >= st.value("firedAtLeast", 1), "the cannon has fired " + std::to_string(C.fired) + " bolts"); }
    {   // (fireMark: the bolts fired so far marked; firedSinceMark: n, at least n more since)
      static int mark = 0;
      if (st.contains("fireMark") && s) { mark = shipCombatOf(*s->level).fired; result(true, "the cannon's count marked at " + std::to_string(mark)); }
      if (st.contains("firedSinceMark") && s) { const int n = shipCombatOf(*s->level).fired - mark; result(n >= st.value("firedSinceMark", 1), "the cannon has fired " + std::to_string(n) + " bolts since the mark"); }
    }
    if (st.contains("raidersOn") && s) { int on = 0; for (const CombatShip& e : shipCombatOf(*s->level).ships) on += e.state < CombatShip::GONE; result(on == st.value("raidersOn", 0), "raiders on: " + std::to_string(on)); }
    if (st.contains("holdHas") && s) { const int n = shipHoldCount(*s->level, st.value("holdHas", std::string())); result(n > 0, "the hold has " + std::to_string(n) + " " + st.value("holdHas", std::string())); }
    if (st.contains("flySpeedAbove") && s) { const ShipFlightInfo I = shipFlightInfo(*s->level); result(I.speed > st.value("flySpeedAbove", 0.f), "the ship faster than " + std::to_string(st.value("flySpeedAbove", 0)) + " b/s (" + std::to_string((int)I.speed) + ")"); }
    if (st.contains("flyPhase") && s) { const ShipFlightInfo I = shipFlightInfo(*s->level); result(flyPhaseName(I.phase) == st.value("flyPhase", std::string()), std::string("the ship's phase ") + st.value("flyPhase", std::string()) + " (" + flyPhaseName(I.phase) + ")"); }
    if (st.contains("fuel") && s) result(shipFuel(*s->level) == st.value("fuel", 0), "the ship's fuel " + std::to_string(st.value("fuel", 0)) + " (has " + std::to_string(shipFuel(*s->level)) + ")");
    if (st.contains("mods") && p) { const SuitStats S = suitOf(*p); result((int)S.mods.size() == st.value("mods", 0), "the suit's modules " + std::to_string(st.value("mods", 0)) + " (has " + std::to_string(S.mods.size()) + ", tank " + std::to_string((int)S.airMax) + " s)"); }
    if (st.contains("airMax") && p) result(std::abs(suitOf(*p).airMax - st.value("airMax", 0.f)) < 0.5f, "the helmet holds " + std::to_string((int)st.value("airMax", 0.f)) + " s of air (" + std::to_string((int)suitOf(*p).airMax) + ")");
    if (st.contains("fault") && s) result(st.value("fault", std::string()) == "*" ? !shipFaultKind(*s->level).empty() : shipFaultKind(*s->level) == st.value("fault", std::string()), "the ship's fault '" + st.value("fault", std::string()) + "' ('" + shipFaultKind(*s->level) + "')");
    if (st.contains("damaged") && s) {   // damaged: a part's key that must be damaged; "" none at all; "*" any (sim/ship_damage.h)
      const std::string want = st.value("damaged", std::string()); const std::vector<std::string> D = shipDamagedTech(*s->level);
      std::string have; for (const std::string& k : D) have += (have.empty() ? "" : ",") + k;
      result(want == "*" ? !D.empty() : want.empty() ? D.empty() : std::find(D.begin(), D.end(), want) != D.end(), "the ship's damaged parts '" + want + "' ('" + have + "')");
    }
    if (st.contains("design") && s) result(shipDesignOf(*s->level) == st.value("design", std::string()), "the ship's design " + st.value("design", std::string()) + " (" + shipDesignOf(*s->level) + ")");
    if (st.contains("keel") && s) result(shipKeel(*s->level) == st.value("keel", 1), "the ship's keel Mk " + std::to_string(st.value("keel", 1)) + " (Mk " + std::to_string(shipKeel(*s->level)) + ")");
    if (st.contains("shipPower") && s) result(shipPowered(*s->level) == st.value("shipPower", true), std::string("the ship's power ") + (st.value("shipPower", true) ? "on" : "off") + (shipPowered(*s->level) ? " (on)" : " (off)"));
    if (st.contains("shipLevel") && s) {   // the ship's repairs done (sim/ship.cpp)
      const int lvl = s->level->info.data.contains("ship") ? s->level->info.data["ship"].value("level", 0) : 0;
      result(lvl == st.value("shipLevel", 0), "ship's repairs " + std::to_string(st.value("shipLevel", 0)) + " (has " + std::to_string(lvl) + ")");
    }
    if (st.contains("siteChest") && s && p) {   // a salvage crate at debris site n, holding its part
      const json& rec = s->level->info.data.contains("ship") ? s->level->info.data["ship"] : json();
      bool ok = false; std::string what = "no site";
      if (rec.is_object() && rec.contains("sites")) for (const json& site : rec["sites"]) if (site.value("n", 0) == st.value("siteChest", 1)) {
        what = site.value("placed", false) ? "placed" : "not placed";
        World& w = s->level->world(REALM_MAIN);
        for (int y = dimBase(DIM_OVERWORLD); y < dimBase(DIM_OVERWORLD) + 256 && !ok; y++) if (json* e = w.blockEntity(site.value("x", 0), y, site.value("z", 0)))
          if (e->contains("items")) for (auto& it : (*e)["items"]) if (it.is_object() && reg().item(it.value("id", std::string())) && reg().item(it.value("id", std::string()))->has("shipPart")) { ok = true; what = "a crate with " + it.value("id", std::string()); }
      }
      result(ok, "debris site " + std::to_string(st.value("siteChest", 1)) + ": " + what);
    }
    if (st.contains("screen")) {
      std::string want = st["screen"].is_null() ? "(none)" : st["screen"].get<std::string>();
      std::string top = a.topScreen() ? a.topScreen()->id() : "(none)";
      std::string open = screenStack(a);
      int li = st.value("local", -1);   // split screen: that person's own menu ("local": 0 is the first person)
      if (li >= 0 && s && s->split() && li < (int)s->locals.size() && !s->entered) {
        auto& v = s->locals[li].screens; top = v.empty() ? "(none)" : v.back()->id(); open = "local " + std::to_string(li) + ": " + top;
      }
      result(top == want, "screen " + want + " (open: " + open + ")");
    }
    // where the player stands: "pos": [x,y,z] (a block, "rel" from the anchor) within "within" blocks of its middle;
    // "minY": at least that high (from the anchor with "rel")
    if (st.contains("pos") && p) {
      ivec3 b = at(st, "pos"); vec3 c = vec3(b) + vec3(0.5f, 0, 0.5f);
      float d = glm::distance(vec2(p->pos.x, p->pos.z), vec2(c.x, c.z)) + std::fabs(p->pos.y - c.y), r = st.value("within", 1.f);
      char buf[160]; std::snprintf(buf, sizeof buf, "player near %s (off by %.2f, at %.2f %.2f %.2f)", st["pos"].dump().c_str(), d, p->pos.x, p->pos.y, p->pos.z);
      result(d <= r, buf);
    }
    if (st.contains("near") && st["near"].is_array() && p) {   // near: [x, y, z] a world point (a number is the "entity" check's radius) (floats, not a cell), within "within" across and up
      const vec3 c(st["near"][0].get<float>(), st["near"][1].get<float>(), st["near"][2].get<float>());
      const float d = glm::distance(vec2(p->pos.x, p->pos.z), vec2(c.x, c.z)) + std::fabs(p->pos.y - c.y), r = st.value("within", 0.2f);
      result(d <= r, strFormat("player near %.2f %.2f %.2f (off by %.2f, at %.2f %.2f %.2f)", c.x, c.y, c.z, d, p->pos.x, p->pos.y, p->pos.z));
    }
    // "hullGap": max — from the player's body to the ship's hull as drawn (gen/ship_volume.h insideDrawn: the rooms' walls,
    // glass, ceilings), straight ahead (or along "dir" [dx, dz]), the least over its height and width; logs it
    if (st.contains("hullGap") && p && s) {
      const World& w = s->level->world(p->realm);
      const std::shared_ptr<ShipHull> H = w.shipHull;
      if (!H) result(false, "hullGap: no ship hull in this realm");
      else {
        vec2 d = st.contains("dir") ? vec2(st["dir"][0].get<float>(), st["dir"][1].get<float>()) : vec2(-std::sin(p->yaw), -std::cos(p->yaw));
        d = glm::normalize(d);
        float bestY = 0;
        const float best = shipHullGapAhead(w, *H, p->pos, p->w, p->h, d, &bestY);
        const float want = st.value("hullGap", 0.1f);
        // (and the eye in the open: not inside a light-tight cell, where the view and the hand would go dark)
        const ivec3 e(ifloor(p->pos.x), ifloor(p->pos.y + p->eye), ifloor(p->pos.z));
        const BlockDef& eb = reg().block(w.getBlock(e.x, e.y, e.z));
        result(best <= want && !eb.opaque, strFormat("hull %.2f ahead of the body (at %.2f up; want <= %.2f), the eye in %s, at %.2f %.2f %.2f", best, bestY, want, eb.key.c_str(), p->pos.x, p->pos.y, p->pos.z));
      }
    }
    if (st.contains("minY") && p) {
      float want = st.value("minY", 0.f) + (st.value("rel", false) ? (float)R.anchor.y : 0.f);
      char buf[120]; std::snprintf(buf, sizeof buf, "player at least at y %.1f (got %.2f)", want, p->pos.y);
      result(p->pos.y >= want, buf);
    }
    if (st.contains("rugAt") && s) {   // the rug on the block there: "rug" its carpet ("" none, world/rug.h)
      ivec3 b = at(st, "rugAt"); const BlockId r = rugBlockOf(s->world().getCoat(b.x, b.y, b.z));
      const std::string got = r ? reg().block(r).key : "";
      result(got == st.value("rug", ""), "rug on " + st["rugAt"].dump() + " is '" + st.value("rug", "") + "' (got '" + got + "')");
    }
    if (st.contains("block") && s) {
      ivec3 b = at(st, "block");
      std::string got = reg().block(s->world().getBlock(b.x, b.y, b.z)).key;
      result(got == st.value("is", "air"), "block " + st["block"].dump() + " is " + st.value("is", "air") + " (got " + got + ")");
      if (st.contains("stageAtLeast")) { const int m = s->world().getMeta(b.x, b.y, b.z) & 15; result(m >= st.value("stageAtLeast", 0), "block " + st["block"].dump() + " grown to stage " + std::to_string(st.value("stageAtLeast", 0)) + " (at " + std::to_string(m) + ")"); }
      if (st.contains("stageAtMost")) { const int m = s->world().getMeta(b.x, b.y, b.z) & 15; result(m <= st.value("stageAtMost", 0), "block " + st["block"].dump() + " no further than stage " + std::to_string(st.value("stageAtMost", 0)) + " (at " + std::to_string(m) + ")"); }
    }
    if (st.contains("entity") && s && p) {
      std::string t = st["entity"]; float r = st.value("near", 16.f); int n = 0;
      for (auto& e : s->level->entities()) if (e && !e->removed && e->type == t && glm::distance(e->pos, p->pos) < r) n++;
      bool ok = st.value("none", false) ? n == 0 : n >= st.value("count", 1);
      result(ok, "entity " + t + " within " + std::to_string((int)r) + " count " + std::to_string(n));
    }
    auto stackOk = [&](const ItemStack& got, const std::string& what) {
      std::string want = st.value("item", "");
      bool ok = want.empty() ? got.empty() : got.id == want && (!st.contains("n") || got.n == st.value("n", 1));
      result(ok, what + " has " + (want.empty() ? std::string("nothing") : want + (st.contains("n") ? " x" + std::to_string(st.value("n", 1)) : "")) +
                     " (got " + (got.empty() ? std::string("nothing") : got.id + " x" + std::to_string(got.n)) + ")");
    };
    if (st.contains("inv") && p) { int i = st["inv"]; stackOk(i >= 0 && i < (int)p->inv.size() ? p->inv[i] : ItemStack(), "inv slot " + std::to_string(i)); }
    if (st.contains("cursor") && p) {
      std::string w = st["cursor"].is_string() ? st["cursor"].get<std::string>() : "";
      bool ok = w.empty() ? p->cursor.empty() : p->cursor.id == w;
      result(ok, "cursor " + (w.empty() ? std::string("empty") : w) + " (got " + (p->cursor.empty() ? std::string("empty") : p->cursor.id + " x" + std::to_string(p->cursor.n)) + ")");
    }
    if (st.contains("count") && st["count"].is_string() && p) {   // (count{item}: how many in the bags; a number is the entity check's)
      std::string id = st["count"]; int n = 0;
      for (auto& x : p->inv) if (x.id == id) n += x.n;
      int want = st.value("n", 1);
      result(st.value("atLeast", false) ? n >= want : n == want, "player carries " + std::to_string(want) + " " + id + " (got " + std::to_string(n) + ")");
    }
    if (st.contains("container") && s) {
      ivec3 b = at(st, "container"); int i = st.value("slot", 0);
      json* e = s->world().blockEntity(b.x, b.y, b.z);
      ItemStack got = e && e->contains("items") && (*e)["items"].is_array() && i < (int)(*e)["items"].size() ? ItemStack::fromJson((*e)["items"][i]) : ItemStack();
      stackOk(got, "container " + st["container"].dump() + " slot " + std::to_string(i));
    }
    if (st.contains("worktable") && s) {   // worktable:[x,y,z], cell, item, filled: what lies on a crafting table's square (sim/worktable.h)
      const ivec3 b = at(st, "worktable");
      const json* e = s->world().blockEntity(b.x, b.y, b.z);
      const std::vector<ItemStack> g = worktableGrid(e ? *e : json());
      std::string got; int n = 0;
      for (int k = 0; k < 9; k++) { got += g[k].empty() ? "." : g[k].id.substr(0, 1); n += !g[k].empty(); }
      if (st.contains("cell")) { const int k = std::clamp(st.value("cell", 0), 0, 8); result(g[k].id == st.value("item", std::string()), "the table's square " + std::to_string(k) + " holds " + st.value("item", std::string()) + " (squares " + got + ")"); }
      if (st.contains("filled")) result(n == st.value("filled", 0), "the table has " + std::to_string(st.value("filled", 0)) + " squares filled (squares " + got + ")");
    }
    if (st.contains("blockEntity") && s) {
      ivec3 b = at(st, "blockEntity");
      json* e = s->world().blockEntity(b.x, b.y, b.z);
      std::string dump = e ? e->dump() : "null", want = st.value("has", "");
      result(dump.find(want) != std::string::npos, "block entity " + st["blockEntity"].dump() + " has '" + want + "' (got " + dump.substr(0, 200) + ")");
    }
    if (st.contains("invCursor")) {   // the inventory's pad cursor ("slot Cont 3", "recipe 2"...)
      const std::string got = inventoryPadFocus(), want = st["invCursor"].get<std::string>();
      result(got == want || (want.back() == '*' && got.rfind(want.substr(0, want.size() - 1), 0) == 0), "inventory cursor on \"" + want + "\" (on: \"" + got + "\")");
    }
    if (st.contains("skin")) {   // the skin worn (settings.skin, the profile being edited) holds this text
      const std::string want = st.value("skin", std::string());
      result(a.settings.skin.find(want) != std::string::npos, "wearing a skin \"" + want + "\" (wearing \"" + a.settings.skin + "\")");
    }
    if (st.contains("nav")) {   // the pad's highlight is on an item whose label holds this text
      std::string want = st["nav"].get<std::string>(), got; bool ok = false;
      for (auto& l : ui::navLabels()) { ok = ok || l.find(want) != std::string::npos; got += (got.empty() ? "" : " | ") + l; }
      result(ok, "highlight on \"" + want + "\" (on: " + (got.empty() ? std::string("nothing") : got) + ")");
    }
    if (st.contains("tooltipNear")) {   // true: a tooltip shows beside the highlighted item (the pad); false: none placed by an item
      const ui::LastTip& t = ui::lastTooltip();
      const bool recent = t.frame + 2 >= a.frame;
      const float gx = std::max({0.f, t.a.x - (t.pos.x + t.size.x), t.pos.x - t.b.x}), gy = std::max({0.f, t.a.y - (t.pos.y + t.size.y), t.pos.y - t.b.y});
      const bool near = recent && t.byItem && gx <= 40 * ui::Z() && gy <= 40 * ui::Z();
      char b[200]; std::snprintf(b, sizeof b, "tooltip %s (last: frame %llu of %llu, %s, item %.0f,%.0f-%.0f,%.0f, tip at %.0f,%.0f)", st["tooltipNear"].get<bool>() ? "beside the highlight" : "not by a highlight",
        (unsigned long long)t.frame, (unsigned long long)a.frame, t.byItem ? "by an item" : "by the mouse", t.a.x, t.a.y, t.b.x, t.b.y, t.pos.x, t.pos.y);
      result(st["tooltipNear"].get<bool>() ? near : !(recent && t.byItem), b);
    }
    if (st.contains("typing")) {   // a text box is being edited and holds this text (null: none is being edited)
      std::string got; const bool on = ui::oskSeenEditing(a, &got);   // (in the main context, a viewport or the journal's pages)
      bool ok = st["typing"].is_null() ? !on : on && got == st["typing"].get<std::string>();
      result(ok, "typing " + st["typing"].dump() + " (got " + (on ? "\"" + got + "\"" : std::string("no text box")) + ")");
    }
    if (st.contains("held") && p) result(p->held().id == st["held"].get<std::string>(), "held " + st["held"].get<std::string>() + " (got " + p->held().id + ")");
  } else if (op == "arrow" && s && p) {   // a skeleton's arrow at the player: from [right, up, ahead] of the feet (the body's frame), aimed at
    // "at" [right, up, ahead] (default the chest), "speed" blocks/s; logs the player's hp and stamina, the arrow's id
    const float sn = std::sin(p->yaw), cs = std::cos(p->yaw);
    const vec3 right(cs, 0, -sn), fwd(-sn, 0, -cs), up(0, 1, 0);
    auto body = [&](const json& v, vec3 d) { if (v.is_array() && v.size() == 3) d = vec3(v[0].get<float>(), v[1].get<float>(), v[2].get<float>()); return p->pos + right * d.x + up * d.y + fwd * d.z; };
    const vec3 from = body(st.value("from", json()), vec3(0, 1.2f, 4)), to = body(st.value("at", json()), vec3(0, 1.2f, 0));
    Entity* ar = spawnArrow(*s->level, p->realm, from, glm::normalize(to - from) * st.value("speed", 30.f), nullptr, st.value("damage", 5.f), false);
    char b[160]; std::snprintf(b, sizeof b, "arrow %u shot: hp %.1f stamina %.1f blockT %.3f", ar ? ar->id : 0u, p->hp, p->stamina, p->blockT);
    DQ_LOG("test: %s", b);
  } else if (op == "watcher" && s && p) {   // watcher{dist, mode}: one of his sightings (sim/haunt.cpp) that far ahead of you, on your level
    const float d = st.value("dist", 6.f);
    const vec3 at(std::floor(p->pos.x - std::sin(p->yaw) * d) + 0.5f, p->pos.y, std::floor(p->pos.z - std::cos(p->yaw) * d) + 0.5f);
    Entity* w = es::spawnWatcher(*s->level, *p, at, st.value("mode", "far"), st.value("stare", 30.f));
    DQ_LOG("test: watcher %u at %.1f %.1f %.1f", w ? w->id : 0u, at.x, at.y, at.z);
  } else if (op == "dex" && p) {   // dex{entity}: that creature met, in the journal's Compendium (sim/rpg.h)
    dexNote(*p, st.value("entity", ""), false);
  } else if (op == "hurt" && s && p) {   // strike the nearest creature of a type as the player would (tool kind, the ray from the eyes)
    std::string t = st.value("entity", ""); Entity* best = nullptr; float bd = st.value("near", 24.f);
    for (auto& e : s->level->entities()) if (e && !e->removed && e.get() != p && e->type == t && e->hp > 0 && glm::distance(e->pos, p->pos) < bd) { bd = glm::distance(e->pos, p->pos); best = e.get(); }
    if (!best) { result(false, "hurt: no " + t + " near"); return; }
    DamageSource ds; ds.attacker = p->id; ds.tool = st.value("tool", ""); ds.type = st.value("type", ""); ds.knock = st.value("knock", -1.f); ds.ench = st.value("ench", 0);   // ench: an arrow from a bow of so many enchantment levels
    ds.hasRay = true; ds.rayO = p->pos + vec3(0, p->eye, 0); ds.rayD = glm::normalize(best->pos + vec3(0, best->h * st.value("at", 0.5f), 0) - ds.rayO);
    float dealt = damageEntity(*s->level, *best, st.value("amount", 4.f), ds);
    DQ_LOG("test: hurt %s #%u by %.1f -> dealt %.1f, hp %.1f", t.c_str(), best->id, st.value("amount", 4.f), dealt, best->hp);
  } else if (op == "report") {
    std::string msg = "screens: " + screenStack(a);
    if (s && s->split()) for (int i = 0; i < (int)s->locals.size(); i++) if (!s->locals[i].screens.empty() && !s->entered) msg += " | local " + std::to_string(i) + " menu " + s->locals[i].screens.back()->id();
    if (p) {
      char b[256]; std::snprintf(b, sizeof b, " | pos %.1f %.1f %.1f yaw %.0f pitch %.0f hp %.1f realm %d held %s x%d", p->pos.x, p->pos.y, p->pos.z,
                                 p->yaw * 180 / PI, p->pitch * 180 / PI, p->hp, p->realm, p->held().id.c_str(), p->held().n);
      msg += b;
      std::map<std::string, int> inv;
      for (auto& st : p->inv) if (!st.empty()) inv[st.id] += st.n;
      msg += " | inv:"; for (auto& [k, n] : inv) msg += " " + k + "=" + std::to_string(n);
      if (!p->quiver.empty() && !p->quiver[0].empty()) { int qn = 0; for (auto& q : quiverLoad(p->quiver[0])) qn += q.empty() ? 0 : q.n; msg += " | quiver " + p->quiver[0].id + " " + std::to_string(qn); }
      std::map<std::string, int> near;
      for (auto& e : s->level->entities()) if (e && !e->removed && e.get() != p && e->realm == p->realm && glm::distance(e->pos, p->pos) < st.value("near", 48.f)) near[e->type]++;
      if (!knownSpells(*p).empty()) {   // magic: the hands, ranks and mana
        MagicState& m = magicState(*s->level, *p);
        std::string L = offSpell(*p), R0 = activeSpell(*p);
        msg += " | spells R " + spellTitle(*p, R0) + " L " + (L.empty() ? std::string("-") : spellTitle(*p, L)) + " mana " + std::to_string((int)m.mana);
        if (!m.bladeEl.empty()) msg += " blade " + m.bladeEl;
      }
      { const InstrumentState& I = instruments(); char ib[96]; std::snprintf(ib, sizeof ib, " | compass %d death %d clock %d grave %s", I.compassF, I.deathF, I.clockF, p->grave.is_object() ? "yes" : "no"); msg += ib; }
      msg += " | near:";
      for (auto& [k, n] : near) msg += " " + k + "=" + std::to_string(n);
    }
    DQ_LOG("test report: %s", msg.c_str());
    if (s && p && st.contains("ents") && st["ents"].is_string()) {   // report{ents:"villager"}: where each one of that type stands (to lookAt / tp to it)
      const std::string want = st["ents"].get<std::string>();
      for (auto& e : s->level->entities()) if (e && !e->removed && e.get() != p && e->realm == p->realm && e->type == want && glm::distance(e->pos, p->pos) < st.value("near", 48.f))
        DQ_LOG("test report ent: %s #%u at %.1f %.1f %.1f p %d job %s", e->type.c_str(), e->id, e->pos.x, e->pos.y, e->pos.z, e->data.is_object() && e->data.contains("npc") ? e->data["npc"].value("p", 0) : -1,
               e->data.is_object() && e->data.contains("npc") && e->data["npc"].is_object() ? e->data["npc"].value("j", std::string()).c_str() : "-");
    }
  } else if (op == "perf" && s) {   // perf: frame time, chunks, sections, entities, particles (watching for something that grows)
    DQ_LOG("test perf: %.1f ms/frame (%.0f fps) | chunks %zu | sections drawn %d of %d | mesh jobs %d | entities %zu",
           a.dt * 1000, 1.0 / std::max(1e-4, a.dt), s->world().chunks().size(), s->worldRenderer.drawnSections, s->worldRenderer.totalSections,
           s->worldRenderer.pendingJobs, s->level->entities().size());
    DQ_LOG("test perf arena: %.0f MB in pages, %.0f MB in use, %zu free blocks", s->worldRenderer.arenaBytes / 1048576.0, s->worldRenderer.usedBytes / 1048576.0, s->worldRenderer.freeBlocks());
    if (st.value("items", false)) { std::map<std::string, int> n; for (auto& e : s->level->entities()) if (e && !e->removed && e->type == "item") n[(e->data.is_object() && e->data.contains("stack") ? e->data["stack"].value("id", std::string("?")) : std::string("?")) + strFormat(" y%d", displayY(ifloor(e->pos.y)) / 50 * 50)]++;
      for (auto& [k, c] : n) DQ_LOG("test perf item: %d %s", c, k.c_str()); }
  } else if (op == "tripShot") {   // tripShot{left, path}: held (polled each frame) until the trip has `left` seconds to go (-1: till
    // it is over), then a shot (none without a path)
    if (s && shipInTransit(*s->level) && shipTransitLeft(*s->level) > st.value("left", 0.f)) { R.next--; return; }
    if (!st.contains("path")) return;
    if (p) DQ_LOG("test: trip shot with %.2f s to go", s ? shipTransitLeft(*s->level) : 0.f);
    a.takeScreenshot(st.value("path", "/tmp/dq_test.png"));
  } else if (op == "shot") {
    if (p) DQ_LOG("test: shot pos %.2f %.2f %.2f yaw %.1f pitch %.1f", p->pos.x, p->pos.y, p->pos.z, p->yaw * 180.f / (float)PI, p->pitch * 180.f / (float)PI);
    a.takeScreenshot(st.value("path", "/tmp/dq_test.png"));
  } else if (op == "creatureSheet" && s) {   // creatures posed still side by side, into a PNG (render/creature_sheet.h)
    renderCreatureSheet(*s, st, st.value("path", "/tmp/dq_sheet.png"));
  } else if (op == "itemSheet" && s) {   // item models side by side, into a PNG (render/item_sheet.h)
    renderItemSheet(*s, st, st.value("path", "/tmp/dq_items.png"));
  } else if (op == "drop") {   // a file dragged onto the window
    std::string f = st.value("path", "");
    SDL_Event e{}; e.type = SDL_DROPFILE; e.drop.file = SDL_strdup(f.c_str()); e.drop.windowID = SDL_GetWindowID(a.window);
    SDL_PushEvent(&e);
  } else if (op == "view" && st.contains("name")) {   // (a menu page; view{mode} below is the camera) one of the top screen's inner views (ui/screen.h showView): "create", "settings" + page, "add"...
    const std::string v = st.value("name", std::string());
    Screen* top = a.topScreen();
    const bool ok = top && top->showView(a, v, st.value("page", 0));
    result(ok, "view " + v + " on " + (top ? std::string(top->id()) : std::string("(none)")));
  } else if (op == "screen") {   // open a screen: players creator skineditor inventory pause ...
    std::string n = st.value("name", "");
    if (n == "creator") a.pushScreen(makeCreatorScreen());
    else if (n == "skineditor") a.pushScreen(makeSkinEditorScreen());
    else if (n == "capeeditor") a.pushScreen(makeCapeEditorScreen());
    else if (n == "joining") a.pushScreen(makeJoiningScreen(st.value("address", std::string("10.255.255.1:25580")), st.value("label", std::string("A friend's world"))));   // (an address that never answers: the joining screen, then its failure)
    else if (n == "close") { if (a.topScreen()) a.popScreen(); }
    else if (n == "nav" || n == "jobs") { if (s && p) openScreen(*s->level, *p, n, json::object()); }   // (the ship's nav table, the waystation's job board)
    else if (n == "hud_edit") a.pushScreen(makeHudEditScreen());
    else if (n == "pause") a.pushScreen(makePauseScreen());
    else if (n == "inventory") openInventory(a);
    else if (n == "howto") a.pushScreen(makeHowToScreen());
    else if (n == "journal") { while (a.topScreen()) a.popScreen(); a.pushScreen(makeJournalScreen()); }
    else if (n == "guide") { while (a.topScreen()) a.popScreen(); a.pushScreen(makeGuideScreen(st.value("item", std::string()))); }
    else if (n == "options") a.pushScreen(st.contains("page") ? makeOptionsScreenAt(st.value("page", 0)) : makeOptionsScreen());
    else if (n == "players") a.pushScreen(makePlayersScreen());
    else if (n == "board" && p) a.pushScreen(makeQuestBoardScreen(ivec3(ifloor(p->pos.x), ifloor(p->pos.y), ifloor(p->pos.z))));   // the village's quest board (stand in the village)
    else if (n == "stats") a.pushScreen(makeStatsScreen());
    else if (n == "tech") a.pushScreen(makeTechScreen());
    else if (n == "galaxy") a.pushScreen(makeGalaxyScreen());
    else if (n == "map") a.pushScreen(makeMapScreen(-1));
    else if (n == "spellbook") a.pushScreen(makeSpellbookScreen());
    else if (n == "sign") a.pushScreen(makeSignScreen(at(st)));   // writing on the sign at x,y,z ("rel": from the anchor)
    else if (n == "brew" && p) a.pushScreen(makeBrewScreen(ivec3(ifloor(p->pos.x), ifloor(p->pos.y), ifloor(p->pos.z)) + ivec3(st.value("dx", 0), st.value("dy", 0), st.value("dz", 0))));
    else if (n == "inscribe" && p) a.pushScreen(makeInscriptionScreen(ivec3(ifloor(p->pos.x), ifloor(p->pos.y), ifloor(p->pos.z)) + ivec3(st.value("dx", 0), st.value("dy", 0), st.value("dz", 0))));
    else if (n == "enchant" && p) a.pushScreen(makeEnchantScreen(ivec3(ifloor(p->pos.x), ifloor(p->pos.y), ifloor(p->pos.z)) + ivec3(st.value("dx", 0), st.value("dy", 0), st.value("dz", 0))));
    else if (n == "waystones") a.pushScreen(makeWaystoneScreen(""));
    else if (n == "places") a.pushScreen(makePlacesScreen());
    else if (n == "travel_journal") a.pushScreen(makeTravelJournalScreen());
    else if (auto sc = makeScreenByName(a, n)) a.pushScreen(std::move(sc));
  } else if (op == "tame" && s && p) {   // tame{entity}: the nearest creature of that type is yours (a companion for the tablet's Pets tab)
    Creature* best = nullptr; float bd = 64.f;
    for (auto& e : s->level->entities()) if (auto* c = dynamic_cast<Creature*>(e.get()); c && !c->removed && c->type == st.value("entity", "") && glm::distance(c->pos, p->pos) < bd) { bd = glm::distance(c->pos, p->pos); best = c; }
    if (best) { best->owner = p->name; best->tamed = true; best->kept = true; if (st.contains("name")) best->petName = st.value("name", std::string()); }
    result(best != nullptr, "tame: a " + st.value("entity", std::string()) + (best ? " is yours" : " near: none"));
  } else if (op == "mobdata" && s && p) {   // set data[key] = value on the nearest creature of a type
    std::string t = st.value("entity", ""); Entity* best = nullptr; float bd = st.value("near", 24.f);
    for (auto& e : s->level->entities()) if (e && !e->removed && e.get() != p && e->type == t && glm::distance(e->pos, p->pos) < bd) { bd = glm::distance(e->pos, p->pos); best = e.get(); }
    if (best) best->data[st.value("key", "")] = st.contains("value") ? st["value"] : json(); else result(false, "mobdata: no " + t + " near");
  } else if (op == "mob" && s && p) {   // the nearest creature of a type: hp, where, its data (logged); "hp" sets its health
    std::string t = st.value("entity", ""); Entity* best = nullptr; float bd = st.value("near", 64.f);
    for (auto& e : s->level->entities()) if (e && !e->removed && e.get() != p && e->type == t && glm::distance(e->pos, p->pos) < bd) { bd = glm::distance(e->pos, p->pos); best = e.get(); }
    if (!best) { result(false, "mob: no " + t + " near"); return; }
    if (st.contains("hp")) best->hp = st["hp"].get<float>();
    if (st.contains("posture")) best->posture = st["posture"].get<float>();   // (sim/combat_rpg.h)
    if (st.contains("at") && st["at"].is_array() && st["at"].size() == 3) {   // put it somewhere (relative to the anchor), standing still
      best->pos = vec3(st["at"][0].get<float>(), st["at"][1].get<float>(), st["at"][2].get<float>()) + vec3(R.anchor) + vec3(0.5f, 0, 0.5f);
      best->vel = vec3(0);
    }
    if (st.contains("stagger")) best->staggerT = st["stagger"].get<float>();
    std::string d = best->data.dump(); if (d.size() > 600) d = d.substr(0, 600) + "...";
    DQ_LOG("test: mob %s hp %.1f/%.1f at %.1f,%.1f,%.1f yaw %.2f posture %.1f/%.0f stagger %.2f lv %d | %s", t.c_str(), best->hp, best->maxHp, best->pos.x, best->pos.y, best->pos.z, best->yaw,
           best->posture, best->maxPosture, best->staggerT, best->mobLevel, d.c_str());
  } else if (op == "formidi" && s && p) {   // light a Formidibomb (or "key":"super_tnt") at x,y,z as flint and steel would
    const ivec3 b = at(st); primeFormidi(*s->level, s->world(), b.x, b.y, b.z, st.value("key", std::string("formidibomb")));
  } else if (op == "health" && p) {   // set your health ("hp", half hearts): hurt, so food can be eaten
    p->hp = clampv(st.value("hp", p->hp), 1.f, p->maxHp);
  } else if (op == "tpRamp" && s && p) {   // tpRamp: aboard the landed ship, on its doorway's sill facing down the ramp (sim/ship_fly.h)
    vec3 at; float yaw = 0;
    const bool ok = shipRampTop(*s->level, at, yaw);
    if (ok) { p->riding = 0; p->realm = REALM_SHIP; p->pos = p->prevPos = at; p->vel = vec3(0); p->yaw = yaw; p->pitch = -0.2f; p->hasFallStart = false; p->fallDist = 0; }
    result(ok, "at the top of the ship's ramp");
  } else if (op == "tpLift" && s && p) {   // tpLift: in the world, on the ground under the landed ship's lift (sim/ship_lift.h)
    vec3 at; int realm = 0;
    const bool ok = shipLiftGroundSpot(*s->level, at, realm);
    if (ok) { p->riding = 0; p->realm = realm; p->pos = p->prevPos = at; p->vel = vec3(0); p->hasFallStart = false; p->fallDist = 0; }
    result(ok, "under the ship's lift");
  } else if (op == "view" && s) {   // view{mode}: 0 first person, 1 over the shoulder, 2 behind, 3 in front
    s->viewMode = std::clamp(st.value("mode", 0), 0, 3);
  } else if (op == "pack" && p) {   // pack{fuel?, drift?, vel?:[x,y,z]}: the worn pack's fuel, its dampening off, a push (sim/space_move.cpp)
    if (st.contains("fuel")) p->packFuel = st.value("fuel", 0.f);
    if (st.contains("drift")) p->dampOff = st.value("drift", false);
    if (st.contains("vel") && st["vel"].is_array() && st["vel"].size() == 3) p->vel = vec3(st["vel"][0].get<float>(), st["vel"][1].get<float>(), st["vel"][2].get<float>());
  } else if (op == "worldData" && s) {   // worldData{key, value}: set the world's data[key] (a story flag: warden_moon ...)
    s->level->info.data[st.value("key", "")] = st.contains("value") ? st["value"] : json(true);
  } else if (op == "dealItem" && s && p) {   // dealItem{stall, item, sells, expect}: a deal named by what it is (as a guest's is)
    const int i = stationLineIndex(*s->level, st.value("stall", std::string("terminal")), st.value("item", std::string()), st.value("sells", true));
    const bool ok = i >= 0 && stationDeal(*s->level, *p, st.value("stall", std::string("terminal")), i);
    result(ok == st.value("expect", true), "a deal for " + st.value("item", std::string()) + (ok ? " made" : " refused or not on offer"));
  } else if (op == "data" && p) {   // set Player::data[key] = value (hideGear, cape ...)
    p->data[st.value("key", "")] = st.contains("value") ? st["value"] : json();
  } else if (op == "mobData" && p && s) {   // mobData{entity,key,value,calm?,yaw? (degrees)}: set data[key] on the nearest creature of that type (a charged fuseling, an enderman's carried block)
    Creature* best = nullptr; float bd = 1e9f;
    for (auto& e : s->level->entities()) if (auto* c = dynamic_cast<Creature*>(e.get()); c && !c->removed && c->type == st.value("entity", "")) { float d = glm::distance(c->pos, p->pos); if (d < bd) { bd = d; best = c; } }
    if (best) { best->data[st.value("key", "")] = st.contains("value") ? st["value"] : json(); if (st.contains("calm")) best->calm = st.value("calm", false); if (st.contains("yaw")) best->yaw = best->prevYaw = st.value("yaw", 0.f) * PI / 180;
      if (st.contains("held")) best->heldItem = st.value("held", std::string());   // held{item}: what it holds
      if (st.contains("aim")) { best->aiming = st.value("aim", 0.f) >= 0; best->shootT = st.value("aim", 0.f); }   // aim{shootT}: an archer held drawing (a calm one keeps it; < 0: not aiming)
      if (st.contains("pitch")) best->headPitch = st.value("pitch", 0.f) * PI / 180;
      if (st.contains("lose")) best->lost.insert(st.value("lose", std::string())); }   // lose{part}: a part knocked off (a skull, an arm)
    else result(false, "mobData: no " + st.value("entity", std::string()) + " near");
  } else if (op == "explode" && s) {   // a blast there ("power", default 3; "at": "rug" the first rug "find" found)
    ivec3 b = at(st); if (st.value("at", std::string()) == "found" || st.value("at", std::string()) == "rug") b = R.lastFound;
    explode(*s->level, REALM_MAIN, vec3(b) + vec3(0.5f, 0.5f, 0.5f), st.value("power", 3.f));
    DQ_LOG("test: explode at %d %d %d", b.x, b.y, b.z);
  } else if (op == "vdamage" && p && s) {   // the nearest village's damage records, for its builders (count, a few)
    auto vs = villagesNear(*s->level, p->pos.x, p->pos.z, 200);
    if (vs.empty()) { result(false, "vdamage: no village"); return; }
    const json& rec = s->level->info.data.value("villages", json::object());
    const json D = rec.contains(vs[0]->id) && rec[vs[0]->id].contains("damage") ? rec[vs[0]->id]["damage"] : json::array();
    int full = 0, goods = 0; std::string eg;
    if (D.is_array()) for (auto& d : D) { if (d.size() >= 8) { full++; if (d[7].is_object()) { goods++; if (eg.size() < 300) eg += " " + d.dump(); } } }
    DQ_LOG("test: vdamage %d to mend, %d with chiselling/rug/goods, %d with goods:%s", D.is_array() ? (int)D.size() : 0, full, goods, eg.c_str());
    if (st.contains("max")) result(D.is_array() && (int)D.size() <= st.value("max", 0), "village damage mended to <= " + std::to_string(st.value("max", 0)) + " (left " + std::to_string(D.is_array() ? (int)D.size() : 0) + ")");
  } else if (op == "find" && p && s) {   // the first few blocks of a kind within "r" of you (logged): where to look
    const BlockId want = reg().blockId(st.value("key", "stone")); const int r = st.value("r", 48);
    const int nMax = st.value("max", 8);   // "max": how many to list
    const bool rugs = st.value("key", "") == "rug";   // key "rug": floors with a rug on them (world/rug.h)
    std::string out; int n = 0; World& w = s->world(); ivec3 first(0, -1, 0);
    const bool nearest = st.value("nearest", false);   // "nearest": the one nearest you (not the first in the scan), out of all within r
    float bestD = 1e9f;
    const int yLo = st.contains("y0") ? st.value("y0", 0) : ifloor(p->pos.y) - 16;   // "y0": no lower than that (the surface's water, not the sea floor's)
    for (int y = std::max(yLo, ifloor(p->pos.y) - 16); y <= ifloor(p->pos.y) + 16 && (n < nMax || nearest); y++) for (int z = ifloor(p->pos.z) - r; z <= ifloor(p->pos.z) + r && (n < nMax || nearest); z++)
      for (int x = ifloor(p->pos.x) - r; x <= ifloor(p->pos.x) + r && (n < nMax || nearest); x++) if (w.isLoaded(x, y, z) && (rugs ? isRugCoat(w.getCoat(x, y, z)) : w.getBlock(x, y, z) == want)) {
          if (nearest) { const float dd = glm::distance(vec3(x, y, z) + vec3(0.5f), p->pos); if (dd < bestD) { bestD = dd; first = ivec3(x, y, z); } if (n >= nMax) continue; }
          if (first.y < 0) first = ivec3(x, y, z); out += " " + std::to_string(x) + "," + std::to_string(y) + "," + std::to_string(z) + "/m" + std::to_string(w.getMeta(x, y, z));
          if (const json* e = w.blockEntity(x, y, z); e && e->contains("items") && (*e)["items"].is_array()) { int k = 0; for (auto& it : (*e)["items"]) k += !it.is_null(); out += "/items" + std::to_string(k); }   // (what it holds)
          n++; }
    DQ_LOG("test: find %s:%s", st.value("key", "stone").c_str(), out.c_str());
    if (first.y >= 0) R.lastFound = first;
    if (st.contains("go") && first.y >= 0) {   // "go": [dx,dy,dz]: stand that far from the first one found, looking at it
      p->pos = vec3(first) + vec3(0.5f, 0, 0.5f) + vec3(st["go"][0].get<float>(), st["go"][1].get<float>(), st["go"][2].get<float>());
      p->vel = vec3(0); p->prevPos = p->pos; p->hasFallStart = false;
      const vec3 d = vec3(first) + vec3(0.5f, 1.f, 0.5f) - (p->pos + vec3(0, 1.62f, 0)); p->yaw = std::atan2(-d.x, -d.z); p->pitch = std::atan2(d.y, std::hypot(d.x, d.z));
    }
  } else if (op == "ground" && p && s) {   // ground{dy}: just over the land (or the water) here, "dy" above it
    World& w = s->world(); const int x = ifloor(p->pos.x), z = ifloor(p->pos.z), base = dimBase(dimOfY(ifloor(p->pos.y)));
    for (int y = base + DIM_H - 1; y > base; y--)
      if (w.isLoaded(x, y, z) && (reg().tSolid[w.getBlock(x, y, z)] || reg().tLiquid[w.getBlock(x, y, z)] || (w.smooth && w.getBlock(x, y, z) == AIR && landInside(w.getDens(x, y, z))))) { p->pos.y = (float)(y + 1 + st.value("dy", 2)); break; }   // (a Smooth world's land too)
    p->vel = vec3(0); p->hasFallStart = false; p->fallDist = 0;   // (set down, not fallen)
  } else if (op == "lanterns" && s) {   // hanging lanterns in a box and what's over them (logged): where a chain falls short
    ivec3 a0 = at(st, "from"), a1 = at(st, "to"); World& w = s->world(); std::map<std::string, int> kinds; std::string eg;
    static const BlockId L = reg().blockId("lantern"), CH = reg().blockId("chain");
    for (int y = std::min(a0.y, a1.y); y <= std::max(a0.y, a1.y); y++) for (int z = std::min(a0.z, a1.z); z <= std::max(a0.z, a1.z); z++)
      for (int x = std::min(a0.x, a1.x); x <= std::max(a0.x, a1.x); x++) {
        if (w.getBlock(x, y, z) != L || !(w.getMeta(x, y, z) & 1)) continue;
        int yy = y + 1, ch = 0; while (w.getBlock(x, yy, z) == CH) { yy++; ch++; }
        const BlockId up = w.getBlock(x, yy, z);
        const std::string k = std::to_string(ch) + " chain, then " + reg().block(up).key + "/m" + std::to_string(w.getMeta(x, yy, z)) + "/c" + std::to_string(w.getCarve(x, yy, z)) + " lmeta " + std::to_string(w.getMeta(x, y, z));
        if (!kinds[k]++) eg += " | " + k + " @" + std::to_string(x) + "," + std::to_string(y) + "," + std::to_string(z);
      }
    for (auto& [k, n] : kinds) DQ_LOG("lanterns: %d x %s", n, k.c_str());
    DQ_LOG("lanterns eg:%s", eg.c_str());
  } else if (op == "list" && s) {   // the blocks in a box whose key holds one of "keys" (logged): key x,y,z/meta
    ivec3 a0 = at(st, "from"), a1 = at(st, "to"); World& w = s->world(); std::string out; int n = 0;
    std::vector<std::string> keys; if (st.contains("keys")) for (auto& k : st["keys"]) keys.push_back(k.get<std::string>());
    for (int y = std::min(a0.y, a1.y); y <= std::max(a0.y, a1.y); y++) for (int z = std::min(a0.z, a1.z); z <= std::max(a0.z, a1.z); z++)
      for (int x = std::min(a0.x, a1.x); x <= std::max(a0.x, a1.x); x++) {
        const BlockId id = w.getBlock(x, y, z); if (!id) continue;
        const std::string& k = reg().block(id).key; bool hit = false; for (auto& q : keys) if (k.find(q) != std::string::npos) hit = true;
        if (!hit) continue;
        if (st.value("count", false)) { n++; continue; }
        out += " " + k + "@" + std::to_string(x) + "," + std::to_string(y) + "," + std::to_string(z) + "/" + std::to_string(w.getMeta(x, y, z));
        if (++n % 12 == 0) { DQ_LOG("list:%s", out.c_str()); out.clear(); }
      }
    if (st.value("count", false)) DQ_LOG("count %s: %d", st.value("tag", std::string()).c_str(), n); else DQ_LOG("list:%s", out.c_str());
  } else if (op == "hullSpans" && s && p) {   // the ship's drawn rooms at points [[x, z]...] (world): their open spans, sections
    const std::shared_ptr<ShipHull> H = s->level->world(p->realm).shipHull;
    if (H && st.contains("at")) for (const auto& q : st["at"]) {
      const vec3 h = H->hullOf(vec3(q[0].get<float>(), 0.f, q[1].get<float>()));
      DQ_LOG("test: hull at %.2f %.2f (hull x %.2f): %s", q[0].get<float>(), q[1].get<float>(), h.x, H->vol.describe(h.x, h.z).c_str());
    }
  } else if (op == "boxes" && s && p) {   // boxes{from, to}: the collision boxes a body meets in that box (world), each with its cell's block
    const World& w = s->level->world(p->realm);
    // (or "around": r, the player's body grown by r each way)
    const float r = st.value("around", -1.f);
    const vec3 a0 = r >= 0 ? p->pos - vec3(p->w + r, r, p->w + r) : vec3(st["from"][0].get<float>(), st["from"][1].get<float>(), st["from"][2].get<float>());
    const vec3 a1 = r >= 0 ? p->pos + vec3(p->w + r, p->h + r, p->w + r) : vec3(st["to"][0].get<float>(), st["to"][1].get<float>(), st["to"][2].get<float>());
    DQ_LOG("test: boxes round %.3f %.3f %.3f (hang %d climb %d ground %d fly %d vel %.2f %.2f %.2f g %.2f)", p->pos.x, p->pos.y, p->pos.z, (int)(bool)p->hang, (int)(bool)p->climb, (int)p->onGround, (int)p->flying, p->vel.x, p->vel.y, p->vel.z, placeGravity(*s->level, *p));
    std::vector<DBox> bs;
    gatherBoxes(w, a0.x, a0.y, a0.z, a1.x, a1.y, a1.z, bs);
    for (const DBox& b : bs) {
      const BlockId id = w.getBlock(ifloor((float)(b.x0 + b.x1) * 0.5f), ifloor((float)(b.y0 + b.y1) * 0.5f), ifloor((float)(b.z0 + b.z1) * 0.5f));
      DQ_LOG("test: box %.3f %.3f %.3f .. %.3f %.3f %.3f (%s)", b.x0, b.y0, b.z0, b.x1, b.y1, b.z1, reg().block(id).key.c_str());
    }
  } else if (op == "aboardFlood" && s && p) {   // every spot a body can get to aboard from where you stand (walking: a step
    // up of 0.6, a jump up of 1.2, a drop of up to 8, down a holo-tube to the deck under it; on a grid "step" across; a drop to
    // nothing is a way out of the ship), and at each pressed against what's round it
    // (slid a step each way): the ship's gravity, air and warmth there (sim/suit.h). Where it's pressed against one of the
    // hull's invisible cells, how far the body stops from the hull as drawn (gen/ship_volume.h insideDrawn: + short of it,
    // - into it). Passes when every spot is aboard and every gap is within "gap" (0.15) and no deeper in than "into" (0.15)
    const World& w = s->level->world(p->realm);
    const std::shared_ptr<ShipHull> H = w.shipHull;
    const float stp = st.value("step", 0.25f), hw = p->w - 0.001f, h = p->h - 0.002f, q = 1.f / 64.f;
    const float wantGap = st.value("gap", 0.15f), wantInto = st.value("into", 0.15f);
    const vec3 keep = p->pos;
    auto fits = [&](float x, float y, float z) { return !collides(w, x - hw, y + 0.001, z - hw, x + hw, y + h, z + hw); };
    auto grounded = [&](float x, float y, float z) { return collides(w, x - hw, y - 0.03, z - hw, x + hw, y - 0.0005, z + hw); };
    // (from a top, the first fit going down no lower than fitMin, then down onto the floor under it, no lower than dropMin;
    //  -inf: no floor that far down, a way to fall out of the ship)
    auto settle = [&](float x, float top, float fitMin, float dropMin, float z) {
      float y = top;
      while (!fits(x, y, z)) { y -= q; if (y < fitMin - 1e-4f) return NAN; }
      for (; y >= dropMin - 1e-4f; y -= q) { if (!fits(x, y, z)) return NAN; if (grounded(x, y, z)) return y; }
      return -INFINITY;
    };
    // (how far short of the drawn hull: from the feet, where a wall leaning out from the floor meets them; how far into it:
    //  from a fifth up, over a floor drawn rising a little over the deck, where the cells' floor is the deck's flat top)
    auto gapAt = [&](vec3 pos, vec2 d) { return shipHullGapAhead(w, *H, pos, hw, h, d); };
    auto intoAt = [&](vec3 pos, vec2 d) { return shipHullGapAhead(w, *H, pos, hw, h, d, nullptr, 0.2f); };
    auto key = [&](float x, float y, float z) { return std::make_tuple((int)std::lround(x / stp), (int)std::lround(y / q), (int)std::lround(z / stp)); };
    std::set<std::tuple<int, int, int>> seen;
    std::deque<vec3> todo;
    const float y0 = settle(keep.x, keep.y + 0.5f, keep.y, keep.y - 2.f, keep.z);
    if (!std::isnan(y0)) { todo.push_back(vec3(keep.x, y0, keep.z)); seen.insert(key(keep.x, y0, keep.z)); }
    vec3 lo(1e9f), hi(-1e9f), rgAt(0); float raisedGap = -99; int holes = 0, ledges = 0; std::string holeAt;
    int spots = 0, bad = 0, pressed = 0, hullPressed = 0, gapBad = 0; float worstGap = -99, worstInto = 99; vec3 wgAt(0), wiAt(0);
    std::string first, gapFirst;
    auto check = [&](vec3 at, const char* how) {
      p->pos = at;
      const float g = placeGravity(*s->level, *p);
      const PlaceAir air = placeAir(*s->level, *p);
      const PlaceClimate cl = placeClimate(*s->level, *p);
      if (g < 0.99f || air != PlaceAir::Breathable || !cl.harmless)
        if (++bad <= 10) first += strFormat(" [%s %.2f %.2f %.2f: g %g, air %s, %.0fC]", how, at.x, at.y, at.z, g, placeAirName(air), cl.temp);
    };
    // (a box is the hull's: in one of its cells, or its cut where the world has nothing solid; a solid fitting in a wall's
    //  cell could be either, so it's the fitting's)
    auto hullBox = [&](const DBox& b) {
      const int cx = ifloor((float)(b.x0 + b.x1) * 0.5f), cy = ifloor((float)(b.y0 + b.y1) * 0.5f), cz = ifloor((float)(b.z0 + b.z1) * 0.5f);
      const BlockId bb = w.getBlock(cx, cy, cz);
      const std::string& bk = reg().block(bb).key;
      return bk == "sk_hull_cell" || bk == "sk_glass_cell" || (H && H->solid.count(ShipHull::key(cx, cy, cz)) && !reg().tSolid[bb]);
    };
    // (stood on the hull's own floor, not up on a fitting)
    auto onHullFloor = [&](vec3 at) {
      static std::vector<DBox> under;
      gatherBoxes(w, at.x - hw, at.y - 0.04, at.z - hw, at.x + hw, at.y, at.z + hw, under);
      bool any = false;
      for (const DBox& b : under) {
        if (b.y1 < at.y - 0.04 || b.y1 > at.y + 0.001 || b.x1 <= at.x - hw || b.x0 >= at.x + hw || b.z1 <= at.z - hw || b.z0 >= at.z + hw) continue;
        if (!hullBox(b)) return false;
        any = true;
      }
      return any;
    };
    // (sim/player.cpp's: a ledge within 1 to 2.7 over the feet, room on it, and room over the body to hang from it)
    auto tryLedge = [&](vec3 c, vec2 d) {
      const int bx = ifloor(c.x + d.x * (hw + 0.2f)), bz = ifloor(c.z + d.y * (hw + 0.2f));
      for (int cy = ifloor(c.y); cy <= ifloor(c.y + 2.7f); cy++) {
        float S;
        if (!ledgeSurface(w, bx, cy, bz, S) || S - c.y < 1.0f || S - c.y > 2.7f || !ledgeRoom(w, bx, bz, S, hw)) continue;
        if (collides(w, c.x - hw, std::min(c.y, S - 1.75f) + 0.001, c.z - hw, c.x + hw, S + h, c.z + hw)) continue;
        const vec3 to(d.x != 0 ? bx + 0.5f - d.x * 0.15f : c.x, S, d.y != 0 ? bz + 0.5f - d.y * 0.15f : c.z);
        if (seen.insert(key(to.x, to.y, to.z)).second) { todo.push_back(to); ledges++; }
        return;
      }
    };
    const vec2 dirs[4] = {vec2(1, 0), vec2(-1, 0), vec2(0, 1), vec2(0, -1)};
    while (!todo.empty() && spots < 400000) {
      const vec3 c = todo.front(); todo.pop_front();
      spots++; lo = glm::min(lo, c); hi = glm::max(hi, c);
      check(c, "at");
      // (an air curtain's doorway is the way out: stood in it you're aboard, past it out in the open, so no further)
      static const BlockId curtain = reg().blockId("sk_air_curtain");
      const bool atDoor = curtain && w.getBlock(ifloor(c.x), ifloor(c.y + 0.1f), ifloor(c.z)) == curtain;
      for (const vec2& d : dirs) {
        // pressed against what's that way: slid up to a step's length (up a step as you'd walk: a floor rising in steps isn't
        // a wall), checked where it stops
        vec3 at = c; moveBox(w, at, hw, h, vec3(d.x, 0, d.y) * stp, 0.6f);
        const float moved = glm::length(vec2(at.x - c.x, at.z - c.z));
        vec3 pressedAt(-1e9f);
        if (moved < stp - 1e-3f) {
          pressedAt = at;
          pressed++;
          check(at, "pressed");
          // against the hull's own cells alone (every box a hair ahead of the face one of theirs: not a fitting)?
          bool hull = false, other = false;
          {
            static std::vector<DBox> ahead;
            const float fx = at.x + d.x * hw, fz = at.z + d.y * hw, sx = std::fabs(d.y) * hw, sz = std::fabs(d.x) * hw;
            gatherBoxes(w, std::min(fx, fx + d.x * 0.02f) - sx, at.y + 0.001, std::min(fz, fz + d.y * 0.02f) - sz,
                        std::max(fx, fx + d.x * 0.02f) + sx, at.y + h, std::max(fz, fz + d.y * 0.02f) + sz, ahead);
            for (const DBox& b : ahead) {
              if (b.y1 <= at.y + 0.001 || b.y0 >= at.y + h) continue;
              if (b.x1 <= std::min(fx, fx + d.x * 0.02f) - sx || b.x0 >= std::max(fx, fx + d.x * 0.02f) + sx || b.z1 <= std::min(fz, fz + d.y * 0.02f) - sz || b.z0 >= std::max(fz, fz + d.y * 0.02f) + sz) continue;
              (hullBox(b) ? hull : other) = true;
            }
          }
          if (other) hull = false;
          if (hull && H) {
            hullPressed++;
            const float gp = gapAt(at, d), in = intoAt(at, d);
            // (stood up on a fitting, a wall bulging out over the floor's edge is out of reach: the floor's edge is the wall
            //  all the way up, so you can't climb the wall's slope. Only the gaps stood on the hull's own floor count)
            if (gp < 90.f && !onHullFloor(at)) { if (gp > raisedGap) { raisedGap = gp; rgAt = at; } }
            else if (gp < 90.f) {
              if (gp > worstGap) { worstGap = gp; wgAt = at; }
              if (in < worstInto) { worstInto = in; wiAt = at; }
              if (gp > wantGap || in < -wantInto) if (++gapBad <= 10) gapFirst += strFormat(" [%.2f %.2f %.2f toward %+.0f %+.0f: %.2f short, %.2f in]", at.x, at.y, at.z, d.x, d.y, gp, std::max(0.f, -in));
            }
          }
        }
        if (atDoor) continue;
        // a ledge that way to hang from and pull yourself up onto, from here or pressed against what's that way
        tryLedge(c, d); if (pressedAt.x > -1e8f) tryLedge(pressedAt, d);
        // the next spot that way: walked (a step up), or jumped up onto
        const float nx = c.x + d.x * stp, nz = c.z + d.y * stp;
        for (float up : {0.6f, 1.25f}) {
          float lift = up;   // (a step: as high as the headroom lets the body rise, up to 0.6; a jump needs all its 1.25)
          while (!fits(c.x, c.y + lift, c.z) && up < 1.f && lift > 0) lift = std::max(0.f, lift - q);
          if (!fits(c.x, c.y + lift, c.z)) break;
          const float ny = up > 1.f ? settle(nx, c.y + lift, c.y + 0.6f, c.y + 0.6f, nz) : settle(nx, c.y + lift, c.y, c.y - 8.f, nz);
          if (std::isinf(ny) && up < 1.f) { if (++holes <= 5) holeAt += strFormat(" [%.2f %.2f %.2f]", nx, c.y, nz); continue; }   // (a hole: nothing under it)
          if (std::isnan(ny) || std::isinf(ny) || (up > 1.f && ny <= c.y + 0.6f)) continue;
          if (ny > c.y && !fits(c.x, ny, c.z)) continue;
          if (seen.insert(key(nx, ny, nz)).second) todo.push_back(vec3(nx, ny, nz));
        }
      }
    }
    p->pos = keep;
    DQ_LOG("test: aboardFlood: over x %.2f..%.2f y %.2f..%.2f z %.2f..%.2f; stood on something, the gap at most %.3f (at %.2f %.2f %.2f)", lo.x, hi.x, lo.y, hi.y, lo.z, hi.z, raisedGap, rgAt.x, rgAt.y, rgAt.z);
    DQ_LOG("test: aboardFlood: %d spots (%d pulled up onto a ledge), %d pressed (%d on the hull's cells): gap at most %.3f (at %.2f %.2f %.2f), into at most %.3f (at %.2f %.2f %.2f)",
           spots, ledges, pressed, hullPressed, worstGap, wgAt.x, wgAt.y, wgAt.z, -worstInto, wiAt.x, wiAt.y, wiAt.z);
    result(spots > 50 && bad == 0, strFormat("aboard everywhere a body gets to: %d spots and %d pressed to a wall, %d not aboard%s", spots, pressed, bad, first.c_str()));
    result(holes == 0, strFormat("no way to fall out of the ship: %d steps onto nothing%s", holes, holeAt.c_str()));
    if (H && !st.value("noGap", false)) result(gapBad == 0, strFormat("pressed to the hull, the body at its drawn surface: %d of %d further than %.2f or deeper in than %.2f%s", gapBad, hullPressed, wantGap, wantInto, gapFirst.c_str()));
  } else if (op == "dump" && s) {   // the blocks of a box, layer by layer (logged): "from", "to" [x,y,z]
    ivec3 a0 = at(st, "from"), a1 = at(st, "to"); World& w = s->world();
    std::map<std::string, char> leg; std::string out;
    DQ_LOG("test: dump x %d..%d z %d..%d (west->east, north->south)", std::min(a0.x, a1.x), std::max(a0.x, a1.x), std::min(a0.z, a1.z), std::max(a0.z, a1.z));
    for (int y = std::max(a0.y, a1.y); y >= std::min(a0.y, a1.y); y--) {
      if (!out.empty()) DQ_LOG("%s", out.c_str());
      out = "dump y" + std::to_string(y) + ":";
      for (int z = std::min(a0.z, a1.z); z <= std::max(a0.z, a1.z); z++) {
        out += "\n ";
        for (int x = std::min(a0.x, a1.x); x <= std::max(a0.x, a1.x); x++) {
          const BlockId id = w.getBlock(x, y, z);
          if (!id) { out += '.'; continue; }
          const u8 cv = w.getCarve(x, y, z);   // a chiseled block shows its carve mask: key/meta^carve
          const std::string k = reg().block(id).key + "/" + std::to_string(w.getMeta(x, y, z)) + (cv ? "^" + std::to_string(cv) : "");
          auto it = leg.find(k);
          if (it == leg.end()) { const int n = (int)leg.size(); it = leg.emplace(k, (char)(n < 26 ? 'A' + n : n < 52 ? 'a' + n - 26 : '0' + (n - 52) % 10)).first; }
          out += it->second;
        }
      }
    }
    if (!out.empty()) DQ_LOG("%s", out.c_str());
    std::string lg; for (auto& [k, c] : leg) { lg += std::string(" ") + c + "=" + k; if (lg.size() > 1500) { DQ_LOG("legend:%s", lg.c_str()); lg.clear(); } }
    DQ_LOG("legend:%s", lg.c_str());
  } else if (op == "pathcheck" && p && s) {   // the street blocks within "r": steps of 2+ between neighbours, and ones built over (logged)
    World& w = s->world(); const int r = st.value("r", 60);
    static const std::unordered_set<std::string> PATHS = {"dirt_path", "dirt_path_stairs", "dirt_path_slab"};
    auto topPath = [&](int x, int z, int& y) {
      for (y = ifloor(p->pos.y) + 24; y > ifloor(p->pos.y) - 40; y--) {
        if (!w.isLoaded(x, y, z)) return false;
        const BlockId id = w.getBlock(x, y, z);
        if (!id || !reg().tSolid[id]) continue;
        return PATHS.count(reg().block(id).key) > 0;
      }
      return false;
    };
    int cols = 0, steep = 0, roofed = 0; std::string eg;
    for (int z = ifloor(p->pos.z) - r; z <= ifloor(p->pos.z) + r; z++) for (int x = ifloor(p->pos.x) - r; x <= ifloor(p->pos.x) + r; x++) {
      int y; if (!topPath(x, z, y)) continue;
      cols++;
      for (int d = 0; d < 2; d++) { int y2; const int nx = x + (d ? 1 : 0), nz = z + (d ? 0 : 1); if (topPath(nx, nz, y2) && std::abs(y2 - y) >= 2) { steep++; if (eg.size() < 200) eg += " " + std::to_string(x) + "," + std::to_string(y) + "," + std::to_string(z) + "~" + std::to_string(y2); } }
      for (int k = 1; k <= 2; k++) { const BlockId u = w.getBlock(x, y + k, z); if (u && reg().tSolid[u] && reg().tShape[u] != ShapeKind::Slab && reg().tShape[u] != ShapeKind::Stairs) { roofed++; break; } }
    }
    DQ_LOG("test: pathcheck %d path columns, %d steps of 2+, %d built over:%s", cols, steep, roofed, eg.c_str());
  } else if (op == "piece" && s) {   // a village piece set down at the anchor, unturned ("pool": "plains/houses", "name"): to look at it
    const VillagePieces* vp = villagePieces();
    const std::vector<VPPiece>* pl = vp ? vp->pool(st.value("pool", "plains/houses")) : nullptr;
    const VPPiece* pc = nullptr; if (pl) for (auto& q : *pl) if (q.name == st.value("name", "")) pc = &q;
    if (!pc) { result(false, "piece: no " + st.value("name", "")); return; }
    const int cut = st.value("cut", 999);   // a cutaway: nothing above this layer (to look down into the rooms)
    int rugs = 0;
    for (const VPBlock& b : pc->blocks) {
      if (b.y > cut) continue;
      const VPState& vs = pc->states[b.s]; s->world().setBlock(R.anchor.x + b.x, R.anchor.y + b.y, R.anchor.z + b.z, vs.id, vs.meta[0]);
      if (vs.rug) { s->world().setCoat(R.anchor.x + b.x, R.anchor.y + b.y, R.anchor.z + b.z, rugCodeOf(vs.rug)); rugs++; }
    }
    DQ_LOG("test: piece %s %dx%dx%d at %d %d %d, %d rugs", pc->name.c_str(), pc->sx, pc->sy, pc->sz, R.anchor.x, R.anchor.y, R.anchor.z, rugs);
  } else if (op == "meals" && p && s) {   // the nearest village's homes with a table to eat at, and its inn's tables
    if (VillageRef v = villageAtPos(*s->level, REALM_MAIN, p->pos, 120)) DQ_LOG("test: meals %s (%s): %s", v->name.c_str(), v->style.c_str(), villageMealSurvey(*s->level, *v).c_str());
    else DQ_LOG("test: meals: no village");
  } else if (op == "folk" && p && s) {   // every villager within 200: job@x,y,z (who's where, doing their work or not)
    std::string out;
    for (auto& e : s->level->entities()) if (e && !e->removed && e->type == "villager" && glm::distance(e->pos, p->pos) < 200) {
      const std::string j = e->data.is_object() && e->data.contains("npc") && e->data["npc"].is_object() ? e->data["npc"].value("j", std::string("?")) : std::string("?");
      const bool wet = reg().tLiquid[s->world().getBlock(ifloor(e->pos.x), ifloor(e->pos.y + 0.1f), ifloor(e->pos.z))] != 0;
      const bool eating = e->data.is_object() && e->data.contains("npc") && e->data["npc"].is_object() && e->data["npc"].contains("meal");
      const std::string dbg = e->data.is_object() && e->data.contains("npc") && e->data["npc"].is_object() ? e->data["npc"].value("dbg", std::string()) : std::string();
      char b[200]; snprintf(b, sizeof b, " %s@%.0f,%.0f,%.0f%s%s%s%s", j.c_str(), e->pos.x, e->pos.y, e->pos.z, wet ? "(IN WATER)" : "", eating ? "(EATING)" : "", dbg.empty() ? "" : "|", dbg.c_str()); out += b;
    }
    DQ_LOG("test: folk%s", out.c_str());
  } else if (op == "tpvillage" && p && s && s->level->gen) {   // to the nearest village (as /locate finds it), "off" [dx, dy, dz] from its centre
    const StructurePlan* sp = locateStructure(*s->level->gen, DIM_OVERWORLD, "village", ifloor(p->pos.x), ifloor(p->pos.z), 24);
    if (!sp) { result(false, "tpvillage: none"); return; }
    vec3 o(0, 30, 0); if (st.contains("off")) o = vec3(st["off"][0].get<float>(), st["off"][1].get<float>(), st["off"][2].get<float>());
    p->pos = vec3(sp->cx + 0.5f, dimBase(DIM_OVERWORLD) + sp->y, sp->cz + 0.5f) + o; p->vel = vec3(0); p->prevPos = p->pos; p->hasFallStart = false;
    R.anchor = ivec3(sp->cx, dimBase(DIM_OVERWORLD) + sp->y, sp->cz);
    DQ_LOG("test: tpvillage %s (%s) at %d,%d,%d", sp->name.c_str(), sp->data.value("style", std::string("?")).c_str(), sp->cx, dimBase(DIM_OVERWORLD) + sp->y, sp->cz);
  } else if (op == "tpstruct" && p && s && s->level->gen) {   // the nearest structure of a kind, seen from above on a diagonal ("side" 0..3), the whole footprint in view
    const StructurePlan* sp = locateStructure(*s->level->gen, DIM_OVERWORLD, st.value("kind", std::string("poi")), ifloor(p->pos.x), ifloor(p->pos.z), st.value("regions", 48));
    if (!sp) { result(false, "tpstruct: none"); return; }
    const float W = (float)std::max(sp->x1 - sp->x0, sp->z1 - sp->z0) + 8, k = st.value("dist", 0.75f);
    const int side = st.value("side", 0);
    const float sx = side == 1 || side == 2 ? 1.f : -1.f, sz = side >= 2 ? 1.f : -1.f;
    const vec3 c((sp->x0 + sp->x1) * 0.5f + 0.5f, dimBase(DIM_OVERWORLD) + sp->y + 4, (sp->z0 + sp->z1) * 0.5f + 0.5f);
    if (side == 4) {   // inside: on the start's floor at its middle, looking along it
      p->pos = vec3(sp->cx + 0.5f, dimBase(DIM_OVERWORLD) + sp->y + 0.2f, sp->cz + 0.5f); p->yaw = 0.6f; p->pitch = -0.15f;
    } else {
      p->pos = c + vec3(sx * W * k, W * k * 0.9f + 6, sz * W * k);
      const vec3 d = c - (p->pos + vec3(0, 1.6f, 0));
      p->yaw = std::atan2(-d.x, -d.z); p->pitch = std::atan2(d.y, std::hypot(d.x, d.z));
    }
    p->vel = vec3(0); p->prevPos = p->pos; p->hasFallStart = false;
    R.anchor = ivec3(sp->cx, dimBase(DIM_OVERWORLD) + sp->y, sp->cz);
    DQ_LOG("test: tpstruct %s %s at %d,%d,%d size %dx%d", sp->name.c_str(), sp->data.value("poi", std::string("")).c_str(), sp->cx, sp->y, sp->cz, sp->x1 - sp->x0 + 1, sp->z1 - sp->z0 + 1);
  } else if (op == "village" && p && s) {   // the nearest village: its buildings, who works where, what it has in store
    auto vs = villagesNear(*s->level, p->pos.x, p->pos.z, 200);
    if (vs.empty()) { result(false, "village: none near"); return; }
    const Village& v = *vs[0];
    std::string out = v.name + " (" + v.tier + ") at " + std::to_string(v.x) + "," + std::to_string(v.y) + "," + std::to_string(v.z) + " |";
    for (auto& b : v.blds) out += " " + b.type + (b.job.empty() ? "" : "[" + b.job + "]") + "@" + std::to_string(b.door.x) + "," + std::to_string(b.door.y) + "," + std::to_string(b.door.z) + " r" + std::to_string(b.r);
    out += " | folk:"; for (auto& f : v.folk) out += " " + f.job;
    out += " | roads " + std::to_string(v.roads.size());
    if (v.hasWall) {
      out += " | wall " + v.wallKind + " " + std::to_string(v.wx0) + "," + std::to_string(v.wz0) + " to " + std::to_string(v.wx1) + "," + std::to_string(v.wz1) + " gates:";
      for (auto& g : v.gates) out += " " + g.name + "@" + std::to_string((int)g.center.x) + "," + std::to_string((int)g.center.y) + "," + std::to_string((int)g.center.z);
    }
    const json& rec = s->level->info.data.value("villages", json::object());
    out += " | stock: " + (rec.contains(v.id) && rec[v.id].contains("stock") ? rec[v.id]["stock"].dump() : std::string("{}"));
    if (Mechanics* mc = mechanicsOf(*s->level, REALM_MAIN)) for (auto& [k, n] : mc->nodes()) {
      if (std::hypot(n.p.x - v.x, n.p.z - v.z) > 80) continue;
      if (n.kind == "windmill") {
        for (int k = -4; k <= 4; k++) { ivec3 q = n.p + (n.axis == 1 ? ivec3(k, 0, 0) : ivec3(0, 0, k)); out += std::string(k == -4 ? " | axle line:" : "") + " " + reg().block(s->world().getBlock(q.x, q.y, q.z)).key + "/" + std::to_string(s->world().getMeta(q.x, q.y, q.z)); }
        out += " | axis " + std::to_string(n.axis);
      }
      if (n.kind == "windmill") { auto sp = mc->sourcePower(n); out += " | sails " + std::to_string(n.p.x) + "," + std::to_string(n.p.y) + "," + std::to_string(n.p.z) + " power " + std::to_string(sp.power) + (sp.blocked ? " BLOCKED" : "") + " speed " + std::to_string(mc->speedAt(n.p.x, n.p.y, n.p.z)); }
      if (n.kind == "millstone") if (const json* be = s->world().blockEntity(n.p.x, n.p.y, n.p.z)) out += " | millstone " + be->dump();
    }
    DQ_LOG("test: village %s", out.c_str());
  } else if (op == "vstock" && p && s) {   // set the nearest village's stores: {"key": item, "value": n}
    auto vs = villagesNear(*s->level, p->pos.x, p->pos.z, 200);
    if (!vs.empty()) { json& r = s->level->info.data["villages"][vs[0]->id]; r["stock"][st.value("key", "wheat")] = st.value("value", 0); }
  } else if (op == "tpbld" && p && s) {   // stand at a building of a kind: its door plus "off" [dx,dy,dz]
    auto vs = villagesNear(*s->level, p->pos.x, p->pos.z, 200);
    const std::string want = st.value("type", "windmill"), wantJob = st.value("job", std::string());   // job: that trade's building
    for (auto& vr : vs) for (auto& b : vr->blds) if ((want.empty() || b.type == want) && (wantJob.empty() || b.job == wantJob)) {
      if (st.value("look", false)) {   // stand "off" from its work spot, looking at it
        vec3 o(0); if (st.contains("off")) o = vec3(st["off"][0].get<float>(), st["off"][1].get<float>(), st["off"][2].get<float>());
        const vec3 at = vec3(b.hasWork ? b.work : b.door) + vec3(0.5f, 0.5f, 0.5f);
        p->pos = at + o; p->vel = vec3(0); p->prevPos = p->pos; p->hasFallStart = false;
        const vec3 d = at - (p->pos + vec3(0, 1.62f, 0)); p->yaw = std::atan2(-d.x, -d.z); p->pitch = std::atan2(d.y, std::hypot(d.x, d.z));
        DQ_LOG("test: tpbld %s/%s work %d,%d,%d", b.type.c_str(), b.job.c_str(), b.work.x, b.work.y, b.work.z);
        return;
      }
      vec3 o(0); if (st.contains("off")) o = vec3(st["off"][0].get<float>(), st["off"][1].get<float>(), st["off"][2].get<float>());
      p->pos = vec3(b.door) + vec3(0.5f, 0, 0.5f) + o; p->vel = vec3(0); p->prevPos = p->pos; p->hasFallStart = false;
      DQ_LOG("test: tpbld %s door %d,%d,%d r%d", want.c_str(), b.door.x, b.door.y, b.door.z, b.r);
      return;
    }
    result(false, "tpbld: no " + want);
  } else if (op == "craft" && p) {   // the crafting matcher on a W x W grid ("grid": item keys, "" empty): the result into the hand
    std::vector<ItemStack> slots; const int W = st.value("w", 3);
    for (auto& k : st["grid"]) { std::string id = k.is_string() ? k.get<std::string>() : ""; slots.push_back(id.empty() ? ItemStack() : ItemStack(id, 1)); }
    slots.resize((size_t)W * W);
    CraftMatch m = matchGrid(slots, W);
    if (!m.ok) { result(false, "craft: nothing"); return; }
    ItemStack out = m.result();
    const ToolInfo t = toolOf(out);
    DQ_LOG("test: craft -> %s (%s) tier %d speed %.2f dmg %.1f dur %d armour %.2f", out.id.c_str(), stackName(out).c_str(), t.tier, t.speed, t.damage, toolMaxDurability(out), armorPointsOf(out));
    if (st.value("wear", false)) { const ItemDef* d = out.def(); int sl = d && d->props.contains("armor") ? d->props["armor"].value("slot", 0) : -1; if (sl >= 0 && sl < (int)p->armor.size()) p->armor[sl] = out; }
    else p->give(out);
  } else if (op == "wear" && p) {   // put an item on: armour slot, or cape/back/hook
    std::string k = st.value("item", ""); const ItemDef* d = reg().item(k);
    if (k == "none" && st.value("slot", std::string()).rfind("suit", 0) == 0) { const int n = std::clamp(std::atoi(st.value("slot", std::string("suit0")).c_str() + 4), 0, 2); if ((int)p->suit.size() > n) p->suit[n].clear(); }   // (a suit's piece off: suit0..suit2)
    else if (k == "none") { const std::string g = st.value("slot", "back"); auto* v = g == "back" ? &p->back : g == "quiver" ? &p->quiver : g == "cape" ? &p->cape : nullptr; if (v && !v->empty()) (*v)[0].clear(); }   // take it off
    else if (d && d->props.contains("armor") && d->props["armor"].is_object()) { int sl = d->props["armor"].value("slot", 0); if (sl >= 0 && sl < (int)p->armor.size()) p->armor[sl] = ItemStack(k, 1); }
    else if (d && d->props.contains("suit") && d->props["suit"].is_object()) { const int sl = d->props["suit"].value("slot", 0); if (p->suit.size() < 3) p->suit.resize(3); if (sl >= 0 && sl < 3) p->suit[sl] = ItemStack(k, 1); }   // (a space suit's piece)
    else if (d) { std::string g = d->has("cape") || d->has("pack") ? "cape" : d->has("backpack") ? "back" : (k == "quiver" || k == "golden_quiver") ? "quiver" : st.value("slot", "off");
      if (g == "off") { if (!p->offhand.empty()) p->offhand[0] = ItemStack(k, 1); }
      else if (g == "quiver") { if (p->quiver.empty()) p->quiver.resize(1); p->quiver[0] = ItemStack(k, 1); if (st.contains("arrows")) { ItemStack a("arrow", st["arrows"].get<int>()); quiverStow(*p, a); } }   // arrows: put that many in
      else if (g == "cape" && !p->cape.empty()) p->cape[0] = ItemStack(k, 1);
      else if (g == "back" && !p->back.empty()) p->back[0] = ItemStack(k, 1);
      else p->data[g] = json::array({ItemStack(k, 1).toJson()}); }
  } else if (op == "save" && s) {
    s->save();
  } else if (op == "leave") {
    if (a.session && a.session->level) R.lastWorld = a.session->level->folder;
    a.leaveWorld(st.value("toTitle", true));
  } else if (op == "open") {
    a.openWorld(!st.contains("world") && !R.lastWorld.empty() ? R.lastWorld : a.savesDir() / st.value("world", "Test"));
  } else if (op == "kill" && s && p) {   // the player (or split-screen "local") dies: the death screen opens in their viewport
    DamageSource ds; p->hp = 0; playerDie(*s->level, *p, ds);
  } else if (op == "unjoin") {   // split screen: the partner "local" (1..3) leaves (the pause screen's Leave button)
    if (s) s->removeLocal(st.value("local", 1));
  } else if (op == "quit") {
    a.quit = true;
  } else if (stationTestStep(a, st, op, result)) {   // the stations' steps (client/test_station_steps.cpp)
  } else if (travellerTestStep(a, st, op, result)) {   // travellers' steps (client/test_traveller_steps.cpp)
  } else DQ_WARN("test: unknown step '%s'", op.c_str());
}
} // namespace

void testScriptFrame(App& a) {
  if (!R.on) {
    if (R.done || a.args.smokeScript.is_null()) return;
    const json& j = a.args.smokeScript;
    const json& arr = j.is_array() ? j : j.value("steps", json::array());
    for (auto& s : arr) R.steps.push_back(s);
    R.on = true; R.due = a.frame + (R.steps.empty() ? 1 : R.steps[0].value("wait", 1));
    DQ_LOG("test: script with %zu steps", R.steps.size());
  }
  for (size_t i = 0; i < R.later.size();) {
    if (R.later[i].frame <= a.frame) { auto fn = std::move(R.later[i].fn); R.later.erase(R.later.begin() + i); fn(); }
    else i++;
  }
  if (GameSession* s = a.session.get(); s && s->player) {   // (sim/combat_rpg.h) "test: combat ..." lines to grep for
    Player& p = *s->player;
    if (p.parryFlash > R.cParry + 0.01f) DQ_LOG("test: combat parry (stamina %.0f)", p.stamina);
    if (p.dodgeT > R.cDodge + 0.01f) DQ_LOG("test: combat roll (stamina %.0f)", p.stamina);
    if (R.cHp >= 0 && p.hp < R.cHp - 0.01f) DQ_LOG("test: combat hit -%.1f hp (shield %s, block %.2f, stamina %.0f)", R.cHp - p.hp, p.blockT > 0 ? "up" : "down", p.blockT, p.stamina);
    R.cParry = p.parryFlash; R.cDodge = p.dodgeT; R.cHp = p.hp;
  }
  while (R.next < R.steps.size() && a.frame >= R.due && nowSeconds() >= R.dueT) {
    // untilFly{phase | mode | place, max}: the step waits (at most max seconds) for the ship's flight to get there (sim/ship_fly.h)
    if (const json& pk = R.steps[R.next]; pk.contains("untilFly") && pk["untilFly"].is_string() && a.session && a.session->level) {
      if (R.untilAt < 0) R.untilAt = nowSeconds() + pk.value("max", 60.0);
      const ShipFlightInfo I = shipFlightInfo(*a.session->level);
      const std::string want = pk["untilFly"].get<std::string>();
      bool there = want == flyPhaseName(I.phase) || want == flyModeName(I.mode) || want == shipOrbitKey(*a.session->level);
      if (pk.contains("within")) { const double d = shipDistanceTo(*a.session->level, want); there = d >= 0 && d < pk.value("within", 0.0); }   // (untilFly a place within so far)
      if (want == "raiders" || want == "clear") {   // (her fight: raiders on, or none left)
        int on = 0; for (const CombatShip& e : shipCombatOf(*a.session->level).ships) on += e.state < CombatShip::GONE;
        there = want == "raiders" ? on > 0 : on == 0;
      }
      if (!there && nowSeconds() < R.untilAt) break;
      R.untilAt = -1;
    }
    const json st = R.steps[R.next++];
    try { runStep(a, st); } catch (const std::exception& e) { result(false, std::string("step threw: ") + e.what()); }
    if (R.next < R.steps.size()) {
      R.due = a.frame + std::max(0, R.steps[R.next].value("wait", 1));
      R.dueT = nowSeconds() + std::max(0.0, R.steps[R.next].value("secs", 0.0));
      if (R.due > a.frame || R.dueT > nowSeconds()) break;
    }
  }
  if (R.next >= R.steps.size() && R.later.empty() && !R.done) {
    R.done = true; R.on = false;
    DQ_LOG("TEST DONE passes=%d fails=%d", R.passes, R.fails);
    if (a.args.smokeScript.is_object() ? a.args.smokeScript.value("quitAtEnd", true) : true) a.quit = true;
  }
}

} // namespace dq
