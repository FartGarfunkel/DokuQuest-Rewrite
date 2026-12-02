// ui/world_screens.h — the ship's and the waystation's screens used where they stand (the owner, 2026-12-01: "all the new
// crates and screens and things need in world immersion ... screens need clickable touch style button interactions").
// No menu window comes up over the view: a screen's apps are drawn on its own face (ui/screen_apps.h, painted by
// render/world_screens_layer.cpp), and you use it by pointing at it.
//   - The crosshair on a screen within reach becomes a fingertip on its face; the button under it lights.
//   - Use or attack (the pad's triggers, A) presses it: your own arm reaches to the screen (Player::stationKind 20, its
//     workAt the spot, workTap each touch), a tap sounds, the button presses in. The first press also takes the screen:
//     the camera eases in toward it (client/play.h cameraLeanTo) and the world goes on round it.
//   - While you use it: the mouse or the right stick moves the fingertip over it (the view follows it), the d-pad steps
//     between its buttons, the wheel or a drag scrolls a list, LB / RB step through its apps; the computer's program
//     takes the keyboard (a pad's Y brings the on-screen keyboard). B, Esc, a step away or looking off it lets it go.
//   - The others see your arm reach and the screen show what you're doing on it (its app, choice and scroll ride along
//     with stationKind 20: Player::screenApp / screenSel / screenScroll).
// The old menus stay for anyone who wants them: Options "Screens in the world" off (or split screen) opens them as before.
#pragma once
#include "common/common.h"
#include "ui/screen_apps.h"
#include <string>
#include <vector>

struct ImDrawList;

namespace dq {

class App;
class GameSession;
struct FrameCtx;

bool worldScreensOn(App& a);
// each frame before the local player's input is read (client/play.cpp): what the crosshair is on, the others' screens
void worldScreensTick(GameSession& s, double dt);
// client/play.cpp: true when this frame's use or attack press went to a screen (the world doesn't get it)
bool worldScreensTakePress(GameSession& s, bool use, bool attack);
bool worldScreensInjectUse();       // a screen's button that stands for using its block: the use goes on to the world
bool worldScreenPointing();         // the crosshair is on a screen (the HUD shows the fingertip there, not its cross)
bool worldScreenEngaged();
// the readouts' layers (render/ship_screens_layer.cpp, render/monitor_layer.cpp) leave a screen shown live to us
bool worldScreenCovers(ivec3 pos, int idx);
// the sim's screenOpen (ui/ui_main.cpp): the computer, its keyboard, the helm's charts, a stall, the job board taken on
// their screens in the world (false: none there to use, the old menu opens)
bool worldScreenOpen(App& a, const std::string& kind, const ivec3* pos, const std::string& stall);
// a settlement's folk's talk sheet beside them (sim/settlements.h: a settler used); false: the screens in the world are off
bool worldScreenTalk(App& a, u32 npc);
// what render/world_screens_layer.cpp paints this frame: the screen you took, the one you point at, the others' in use
// (each with its fingertip), and the painting of one into its picture
struct ScreenPaintJob { ivec3 pos{0}; int idx = 0; ScreenFace face; vec2 px{0}, ptr{-1}; SiteKind kind = SiteKind::Computer; std::string stall; bool mine = true; u32 npc = 0; };
std::vector<ScreenPaintJob> worldScreensJobs();
void worldScreensPaintOne(GameSession& s, const ScreenPaintJob& j, ImDrawList* dl, double time);
void registerWorldScreensLayer();
// playtests (client/test_script.cpp): "engaged <kind> <APP> sel=<n>", "pointing <kind> <APP>" or "none"; and the view
// turned so the line from the camera meets the screen taken (or pointed at) at uv (false: none)
std::string worldScreenDebug();
bool worldScreenAim(GameSession& s, vec2 uv);
bool worldScreenLookAt(GameSession& s, ivec3 pos, int idx, vec2 uv);   // from your eyes at screen idx of the block there
// every screen about you, each of its apps laid out at its own size: how many lines of text cross the picture's edge
// (0: all fit), and what was checked (playtests' screenFit)
int worldScreensFitCheck(GameSession& s, std::string& report);

} // namespace dq
