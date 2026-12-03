// ui/screen_apps.h — what the ship's and the waystation's screens show and do, drawn on the screens themselves with the
// touch kit (ui/touch_screen.h) and pressed where they stand (ui/world_screens.h). Each kind of screen carries a few apps
// (tabs along its top; LB / RB step through them). The buttons do what the old menus did, with the same calls: the
// computer's Run / Stop / its keys (sim/shipcomp.h compActOrSend), the helm's course (sim/ship.h shipTravelOrSend), the
// waystation's deals and jobs (sim/station.h); a breaker's or a panel's own button is the block's use (the world's).
//   Computer   the tube monitor by a ship computer: RUN (its program's picture; keys typed go to it), PROG (its program,
//              typed at the keyboard: Run, Stop, Example), SHIP, POWER, LOG
//   HelmNav    the helm's big middle screen: NAV (the system map; the places, the chosen one's card, Set off), STARS
//   StarMap    the star table's top (the nav table, a star table: the galaxy's holo stands over it, render/holo_layer.cpp):
//              STARS (the galaxy round the ship from above: every star by its colour, the drive's reach, the stars been
//              to, the way to the Centre; a star touched, its card and JUMP), NAV
//   HelmStatus the helm's left screen: SHIP;  HelmPower the right one: POWER
//   Kiosk      the status kiosk: SHIP, REPAIRS, LOG;  Terminal the wall terminal: AI (the ship's mind, sim/ship_mind.h:
//              its face, the line it's saying typed out, REBOOT / NEXT / STATUS as the terminal's own use), LOG, REPAIRS, SHIP
//   PowerBoard the power board: POWER;  Breaker the breaker panel: its main breaker (thrown by the block's use)
//   Trade      the waystation's depot, trade terminal and shipyard: the stall's deals;  Jobs the job board
//   Repair     a burnt-out panel's readout: the repair it stands for, what it still wants from your bags, Fit (its use)
//   Holo       a holo panel's sheet, the ship's systems holo (see-through): SHIP, POWER, REPAIRS
//   Scan       the scan holo: SCAN (the world below: its kind, danger, air, warmth), SHIP
//   Fab        the fabricator's holo: FAB (what it makes, the chosen part's materials against your bag, PRINT: the part
//              prints on its bed and waits there for your hand: sim/fabricator.h)
//   Waystone   a waystone's holo before its address ring: WAYS (every waystone you know, this land's first, then this
//              system's, then the stars' by light-years; the chosen one's card with its address, OPEN GATE: the gate
//              opens beside the stone onto it, sim/way_net.h; CLOSE GATE while one is open)
#pragma once
#include "ui/touch_screen.h"
#include <string>
#include <vector>

namespace dq {

class GameSession;

enum class SiteKind : u8 { Computer, HelmNav, HelmStatus, HelmPower, Kiosk, Terminal, PowerBoard, Breaker, Trade, Jobs, Repair, Holo, Scan, Fab, StarMap, Waystone, Talk, Count };
enum class SApp : u8 { Run, Prog, Ship, Power, Log, Repairs, Nav, Trade, Jobs, Breaker, Fix, Scan, Fab, Debug, Stars, Ways, Talk, Wares, Work, Mind };
const std::vector<SApp>& siteApps(SiteKind k);
const char* siteKindName(SiteKind k);
const char* appName(SApp a);
constexpr int TAB_ID = 100;   // the tabs' buttons: TAB_ID + the app's place

// one screen's own state (the world screens keep one per screen; the others' come over the network: app, sel, scroll)
struct ScreenState {
  SiteKind kind = SiteKind::Computer;
  int app = 0;                // its place in siteApps(kind)
  int sel = 0;                // the chosen line (a destination, a deal, a job)
  float scroll = 0;           // the list's scroll, in lines
  int flashId = -1; double flashAt = -10;   // (the kit's: the button just pressed)
  std::string src; bool srcLoaded = false; int cursor = -1;   // the program being written (PROG), and where its cursor is
  bool typing = false;        // the keys go to the screen (PROG: the program; RUN: the computer's keyboard)
  std::string note; double noteAt = -10;   // a word on the screen after a press ("COURSE SET")
  bool wantType = false;      // set by a pass: the PROG app's Type button (a pad's on-screen keyboard)
  int zoom = 0;               // STARS: how far out the map shows (0 the reach, 1 wider, 2 the widest)
  int filter = 0;             // FAB: which kind of thing the list shows (its place in the kinds it has: 0 all); TALK: which of their lines
  bool wantClose = false;     // set by a pass: the sheet's Goodbye (the screen lets it go)
};
SApp currentApp(const ScreenState& st);
void screenAppStep(ScreenState& st, int dir);   // LB / RB
bool appTakesTyping(const ScreenState& st);     // the computer's PROG or RUN

struct AppCtx {
  GameSession* s = nullptr;   // null: no world (the apps draw what they can)
  ivec3 pos{0};               // the screen's block (global y)
  ivec3 comp{0}; bool hasComp = false;   // a monitor's computer (within 8)
  std::string stall;          // the trade screens' stall: depot, terminal, shipyard
  bool remote = false;        // someone else's screen, shown (nothing pressed)
  bool usingPad = false;      // hints in the pad's words
  u32 npc = 0;                // a settler's talk sheet: whose (ui/settle_talk.cpp)
};
//   Talk       a settlement's folk's sheet beside them (no block: their own): TALK, WARES, WORK (ui/settle_talk.cpp)
void settleTalkApp(TouchUi& ui, ScreenState& st, AppCtx& c, float y, SApp app);   // ui/settle_talk.cpp
void settleTalkSaid(u32 npc, const std::string& s);
// lays out (and with ui.dl draws) the screen's app; a tap (ui.tap at ui.ptr) presses what's under it
void drawScreenApp(TouchUi& ui, ScreenState& st, AppCtx& c);
// the screens' looks by kind
const TouchTheme& siteTheme(SiteKind k);

} // namespace dq
