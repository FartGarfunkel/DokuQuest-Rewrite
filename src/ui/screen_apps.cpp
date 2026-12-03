// ui/screen_apps.cpp — see screen_apps.h. Every app reads the same records the old menus and the screens' readouts read
// (the ship's in lv.info.data["ship"], synced to guests; a computer's block; the waystation's lines), so every screen
// aboard agrees, and its buttons make the same calls the menus made.
#include "ui/screen_apps.h"
#include "client/session.h"
#include "sim/ship.h"
#include "sim/ship_fly.h"
#include "sim/ship_combat.h"
#include "sim/commands.h"
#include "sim/shipcomp.h"
#include "sim/shipcomp_font.h"
#include "sim/station.h"
#include "sim/fabricator.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/crafting.h"
#include "sim/system_model.h"
#include "sim/ship_damage.h"
#include "sim/galaxy_view.h"
#include "gen/space_bodies.h"
#include "gen/ship_realm.h"
#include "sim/way_net.h"
#include "sim/travel.h"
#include "core/registry.h"
#include "world/world.h"
#include "sim/ship_mind.h"
#include <map>
#include <algorithm>
#include <cmath>
#include <set>

namespace dq {

const std::vector<SApp>& siteApps(SiteKind k) {
  static const std::vector<SApp> A[(int)SiteKind::Count] = {
      {SApp::Run, SApp::Prog, SApp::Ship, SApp::Power, SApp::Log, SApp::Debug},   // Computer (DEBUG: in creative, the ship for testing)
      {SApp::Nav, SApp::Stars},                                       // HelmNav
      {SApp::Ship},                                                   // HelmStatus
      {SApp::Power},                                                  // HelmPower
      {SApp::Ship, SApp::Repairs, SApp::Log},                         // Kiosk
      {SApp::Mind, SApp::Log, SApp::Repairs, SApp::Ship},             // Terminal (AI: the ship's mind)
      {SApp::Power},                                                  // PowerBoard
      {SApp::Breaker},                                                // Breaker
      {SApp::Trade},                                                  // Trade
      {SApp::Jobs},                                                   // Jobs
      {SApp::Fix},                                                    // Repair
      {SApp::Ship, SApp::Power, SApp::Repairs},                       // Holo
      {SApp::Scan, SApp::Ship},                                       // Scan
      {SApp::Fab},                                                    // Fab
      {SApp::Stars, SApp::Nav},                                       // StarMap (the star table)
      {SApp::Ways},                                                   // Waystone (its holo)
      {SApp::Talk, SApp::Wares, SApp::Work}};                         // Talk (a settler's sheet)
  return A[std::clamp((int)k, 0, (int)SiteKind::Count - 1)];
}
const char* siteKindName(SiteKind k) {
  static const char* N[] = {"computer", "helm-nav", "helm-status", "helm-power", "kiosk", "terminal", "power-board", "breaker", "trade", "jobs", "repair", "holo", "scan", "fab", "star-table", "waystone", "talk"};
  return N[std::clamp((int)k, 0, (int)SiteKind::Count - 1)];
}
const char* appName(SApp a) {
  static const char* N[] = {"RUN", "PROG", "SHIP", "POWER", "LOG", "REPAIRS", "NAV", "TRADE", "JOBS", "BREAKER", "FIX", "SCAN", "FAB", "DEBUG", "STARS", "WAYS", "TALK", "WARES", "WORK", "AI"};
  return N[(int)a];
}
SApp currentApp(const ScreenState& st) { const auto& A = siteApps(st.kind); return A[(size_t)std::clamp(st.app, 0, (int)A.size() - 1)]; }
void screenAppStep(ScreenState& st, int dir) {
  const int n = (int)siteApps(st.kind).size();
  st.app = ((st.app + dir) % n + n) % n; st.sel = 0; st.scroll = 0;
}
bool appTakesTyping(const ScreenState& st) { const SApp a = currentApp(st); return a == SApp::Prog || a == SApp::Run; }
const TouchTheme& siteTheme(SiteKind k) {
  switch (k) {
    case SiteKind::HelmNav: case SiteKind::Trade: case SiteKind::Jobs: return themeAzure();
    case SiteKind::HelmPower: case SiteKind::PowerBoard: case SiteKind::Breaker: return themeAmber();
    case SiteKind::Holo: case SiteKind::Scan: case SiteKind::Fab: case SiteKind::StarMap: case SiteKind::Waystone: return themeHolo();
    case SiteKind::Talk: return themeSpeech();
    default: return themeGreen();
  }
}

namespace {

constexpr float M = 6;   // the margin inside the bezel

std::string upper(std::string s) { for (char& c : s) c = (char)std::toupper((unsigned char)c); return s; }
std::string itemName(const std::string& k) { const ItemDef* d = reg().item(k); return d ? d->name : k; }
std::string fit(const TouchUi& ui, std::string s, float w, float size = 1) {   // cut to the width, with a dot or two
  while (s.size() > 1 && ui.textWidth(s, size) > w) s.pop_back();
  return s;
}
std::string shortPlace(const std::string& key) {
  if (key.empty() || key == "home") return "HOME";
  if (const BodyCard* b = bodyCard(key)) {
    if (!b->shortName.empty()) return upper(b->shortName);
    std::string n = b->name; if (n.rfind("the ", 0) == 0 || n.rfind("The ", 0) == 0) n = n.substr(4);
    return upper(n);
  }
  return upper(key);
}
Level* levelOf(AppCtx& c) { return c.s && c.s->level ? c.s->level.get() : nullptr; }
Player* playerOf(AppCtx& c) { return c.s ? c.s->player : nullptr; }
const json& shipOf(Level& lv) { static const json none = json::object(); auto it = lv.info.data.find("ship"); return it != lv.info.data.end() && it->is_object() ? *it : none; }

void note(ScreenState& st, TouchUi& ui, const std::string& w) { st.note = w; st.noteAt = ui.time; }

// a list that scrolls: rows of h pixels in [lo, hi]; the wheel, a drag or the pad move st.scroll (lines); the rows shown
struct Rows { int first = 0, shown = 0; float h = 16; vec2 lo, hi; };
Rows rows(TouchUi& ui, ScreenState& st, vec2 lo, vec2 hi, int n, float h) {
  Rows r; r.h = h; r.lo = lo; r.hi = hi;
  r.shown = std::max(1, (int)((hi.y - lo.y) / h));
  st.scroll = std::clamp(st.scroll, 0.f, (float)std::max(0, n - r.shown));
  r.first = (int)st.scroll;
  if (n > r.shown && ui.dl) {   // its scroll bar
    const float th = (hi.y - lo.y) * r.shown / n, ty = lo.y + (hi.y - lo.y - th) * (st.scroll / std::max(1, n - r.shown));
    ui.rect(vec2(hi.x - 3, ty), vec2(hi.x, ty + th), ui.th.ink, 160);
  }
  return r;
}

void header(TouchUi& ui, float y, const std::string& title) {
  ui.text(vec2(M, y), title, ui.th.ink);
  const bool blink = std::fmod(ui.time, 1.0) < 0.5;
  if (blink) ui.rect(vec2(ui.size.x - M - 6, y + 3), vec2(ui.size.x - M, y + 9), ui.th.good);
  ui.line(vec2(M, y + 15), vec2(ui.size.x - M, y + 15), ui.th.dim, 200);
}

void noSignal(TouchUi& ui, float y, const char* why) { ui.text(vec2(M, y + 4), why, ui.th.dim); }

// ---- SHIP: the ship's state at a glance ----
void appShip(TouchUi& ui, ScreenState& st, AppCtx& c, float y) {
  Level* lv = levelOf(c);
  header(ui, y, "SHIP STATUS");
  y += 20;
  if (!lv) { noSignal(ui, y, "NO SHIP ON THE BUS"); return; }
  const json& sh = shipOf(*lv);
  const bool power = sh.value("power", false);
  const float lh = ui.size.y < 150 ? 14 : 16, x2 = std::min(70.f, ui.size.x * 0.34f), bw = ui.size.x - x2 - M;
  auto row = [&](const char* k, const std::string& v, u32 col) { ui.text(vec2(M, y), k, ui.th.dim); ui.text(vec2(x2, y), fit(ui, v, ui.size.x - x2 - M), col); y += lh; };
  row("POWER", power ? "ON" : "OFF", power ? ui.th.good : ui.th.warn);
  row("FUEL", std::to_string(shipFuel(*lv)) + "/" + std::to_string(shipFuelCap(*lv)), ui.th.ink);
  if (bw > 30) { ui.bar(vec2(x2, y - 2), vec2(x2 + bw, y + 6), shipFuel(*lv) / (float)std::max(1, shipFuelCap(*lv)), ui.th.ink); y += 10; }
  {   // the launch thrusters' charge (sim/ship_fly.h): a take-off's worth or not
    const ShipFlightInfo FI = shipFlightInfo(*lv);
    row("LIFT", std::to_string((int)FI.launch) + "/" + std::to_string((int)FI.launchMax), FI.launch >= FI.launchCost ? ui.th.ink : ui.th.warn);
    const CombatState& CB = shipCombatOf(*lv);   // (her fight: sim/ship_combat.h)
    row("SHIELD", std::to_string((int)std::lround(CB.sh)) + "/" + std::to_string((int)std::lround(CB.shMax)), CB.sh < CB.shMax * 0.25f ? ui.th.warn : ui.th.ink);
    row("HULL", std::to_string((int)std::lround(CB.hull)) + "/" + std::to_string((int)std::lround(CB.hullMax)), CB.hull < CB.hullMax * 0.5f ? ui.th.warn : ui.th.ink);
    row("CANNON", CB.hot ? std::string("OVERHEATED") : std::to_string((int)std::lround(CB.heat * 100)) + "% HEAT", CB.hot ? ui.th.warn : ui.th.ink);
  }
  if (shipInTransit(*lv)) {
    std::string to = sh.contains("travel") && sh["travel"].is_object() ? sh["travel"].value("to", std::string()) : std::string();
    row("UNDER WAY", std::to_string((int)std::ceil(shipTransitLeft(*lv))) + "S TO " + shortPlace(to), ui.th.hot);
  } else row("AT", shortPlace(shipOrbitKey(*lv)), ui.th.ink);
  const bool blink = std::fmod(ui.time, 0.8) < 0.5;
  const std::vector<std::string> dmg = shipDamagedTech(*lv);
  if (dmg.empty()) row("SYSTEMS", power ? "OK" : "DOWN", power ? ui.th.good : ui.th.warn);
  for (const std::string& k : dmg) {   // a damaged part and its REPAIR, touched here: half its build bill from the bag (sim/ship_damage.h)
    if (y + lh > ui.size.y - 2) break;
    const float bx = ui.size.x - M - std::max(46.f, ui.textWidth("REPAIR") + 10);
    ui.text(vec2(M, y), "DAMAGED", blink ? ui.th.warn : ui.th.dim);
    ui.text(vec2(x2, y), fit(ui, upper(shipTechName(k)), bx - x2 - 4), ui.th.warn);
    if (ui.button(touchId(("fix-" + k).c_str()), vec2(bx, y - 2), vec2(ui.size.x - M, y + lh - 3), "REPAIR", true))
      if (Player* pl = playerOf(c)) { shipTechRepairOrSend(*lv, *pl, k); note(st, ui, "REPAIR: " + upper(shipTechBillText(k))); }
    y += lh;
  }
  const int done = shipRepairsDone(*lv);
  row("REPAIRS", std::to_string(done) + "/8", ui.th.ink);
  if (bw > 30 && y + 8 < ui.size.y) { ui.bar(vec2(x2, y - 2), vec2(x2 + bw, y + 6), done / 8.f, ui.th.ink); y += 10; }
  if (y + lh < ui.size.y) row("KEEL", "MK " + std::to_string(shipKeel(*lv)), ui.th.ink);
}

// ---- POWER: the board's bars ----
void appPower(TouchUi& ui, ScreenState&, AppCtx& c, float y) {
  Level* lv = levelOf(c);
  header(ui, y, "POWER");
  y += 20;
  if (!lv) { noSignal(ui, y, "NO SHIP ON THE BUS"); return; }
  const json& sh = shipOf(*lv);
  struct B { const char* k; float v; std::string n; };
  const int done = shipRepairsDone(*lv);
  const B bars[4] = {{"PWR", sh.value("power", false) ? 1.f : 0.f, sh.value("power", false) ? "ON" : "OFF"},
                     {"FUEL", shipFuel(*lv) / (float)std::max(1, shipFuelCap(*lv)), std::to_string(shipFuel(*lv))},
                     {"KEEL", shipKeel(*lv) / (float)std::max(1, shipKeelMax()), "MK" + std::to_string(shipKeel(*lv))},
                     {"REP", done / 8.f, std::to_string(done) + "/8"}};
  const float avail = ui.size.y - y - M, lh = std::min(28.f, avail / 4), nw = ui.textWidth("MK0 ");
  for (const B& b : bars) {
    ui.text(vec2(M, y + lh * 0.5f - 7), b.k, ui.th.ink);
    ui.bar(vec2(M + 40, y + lh * 0.2f), vec2(ui.size.x - M - nw - 4, y + lh * 0.8f), b.v, ui.th.ink);
    ui.text(vec2(ui.size.x - M - nw, y + lh * 0.5f - 7), b.n, ui.th.hot);
    y += lh;
  }
}

// ---- DEBUG (creative): the ship for testing, each button the /ship command's (sim/ship_debug.cpp): every repair done
// and the tank filled, the tank topped up, each place it can go (arriving at once), beamed down where it is ----
void appDebug(TouchUi& ui, ScreenState&, AppCtx& c, float y) {
  Level* lv = levelOf(c); Player* p = playerOf(c);
  header(ui, y, "DEBUG");
  y += 20;
  if (!lv || !p) { noSignal(ui, y, "NO SHIP ON THE BUS"); return; }
  if (!p->creative()) { ui.text(vec2(M, y), "CREATIVE MODE ONLY", ui.th.warn); return; }
  ui.text(vec2(M, y), "REP " + std::to_string(shipRepairsDone(*lv)) + "/8  FUEL " + std::to_string(shipFuel(*lv)) + "/" + std::to_string(shipFuelCap(*lv)), ui.th.ink);
  y += 15;
  const float bh = 16, gap = 3;
  auto btn = [&](const std::string& id, const std::string& label, const std::string& cmd) {
    if (y + bh > ui.size.y - M) return;
    if (ui.button(touchId(id.c_str()), vec2(M, y), vec2(ui.size.x - M, y + bh), label.c_str(), !c.remote)) submitChat(*lv, p, cmd);
    y += bh + gap;
  };
  btn("dbg_repair", "REPAIR ALL", "/ship repair");
  btn("dbg_fuel", "FILL TANK", "/ship fuel 999");
  btn("dbg_land", "BEAM DOWN HERE", "/ship land " + shipOrbitKey(*lv));
  for (const NavDest& d : navDestinations(*lv)) if (!d.here) btn("dbg_go_" + d.key, std::string(d.jump ? "JUMP " : "GO ") + upper(d.name), "/ship goto " + d.key);
}

// ---- LOG: the ship's log, the newest at the bottom ----
const char* const CHECKS[] = {"DIAG BUS 1  OK", "COOLANT    71%", "HULL TEMP  OK", "NAV SYNC  ....", "O2 MIX     21%", "CELL BAL   OK",
                              "AUX PWR  STBY", "SCAN SWEEP", "GYRO TRIM  OK", "COMMS  QUIET", "FILTER 3   OK", "PUMP 2     OK",
                              "SEALS      OK", "GRAV TRIM  OK", "LOG ROTATE", "RAD  NOMINAL"};
void appLog(TouchUi& ui, ScreenState& st, AppCtx& c, float y) {
  Level* lv = levelOf(c);
  header(ui, y, "SHIP'S LOG");
  y += 20;
  if (!lv) { noSignal(ui, y, "NO SHIP ON THE BUS"); return; }
  const json& sh = shipOf(*lv);
  std::vector<std::pair<std::string, u32>> L;
  for (const RepairLine& r : shipRepairs(*lv, nullptr)) if (r.done) L.push_back({"FIXED " + upper(r.name), ui.th.ink});
  if (!sh.value("power", false)) L.push_back({"MAIN POWER OFF", ui.th.warn});
  else {
    const long long t = (long long)ui.time;
    for (int i = 0; i < 6; i++) L.push_back({"> " + std::string(CHECKS[(t + i) % 16]), i == 5 ? ui.th.hot : ui.th.dim});
  }
  for (const std::string& k : shipDamagedTech(*lv)) L.push_back({"! DAMAGED: " + upper(shipTechName(k)), ui.th.warn});   // (sim/ship_damage.h)
  L.push_back({std::fmod(ui.time, 1.0) < 0.5 ? "> _" : "> ", ui.th.ink});
  const Rows r = rows(ui, st, vec2(M, y), vec2(ui.size.x - M, ui.size.y - M), (int)L.size(), 15);
  for (int i = r.first; i < (int)L.size() && i < r.first + r.shown; i++) ui.text(vec2(M, y + (i - r.first) * 15), fit(ui, L[(size_t)i].first, ui.size.x - 2 * M - 4), L[(size_t)i].second);
}

// ---- AI: the ship's mind (sim/ship_mind.h): its face, the line it's saying typed out, the terminal's use as a button ----
void appMind(TouchUi& ui, ScreenState&, AppCtx& c, float y) {
  Level* lv = levelOf(c);
  if (!lv) { header(ui, y, "SHIP'S MIND"); noSignal(ui, y + 20, "NO SHIP ON THE BUS"); return; }
  const MindView v = shipMindView(*lv);
  header(ui, y, v.name + (v.awake ? "  ONLINE" : "  OFFLINE"));
  y += 20;
  // the line's start, as this screen saw it (a new id: typed from the first letter)
  static std::map<std::string, std::pair<int, double>> seen;
  std::pair<int, double>& S = seen[std::to_string(c.pos.x) + "," + std::to_string(c.pos.y) + "," + std::to_string(c.pos.z)];
  if (S.first != v.id) { S.first = v.id; S.second = ui.time; }
  const size_t shown = (size_t)std::max(0.0, (ui.time - S.second) * v.cps);
  const bool typing = v.talking && shown < v.text.size();
  // its face: a screen in the screen, scan lines over it; asleep its eyes shut and static, rebooting its eyes sweep,
  // talking its mouth works (two frames a half second), idle a blink every few seconds
  const float fs = std::min(ui.size.y - y - 44, ui.size.x * 0.36f);
  const vec2 f0(M, y), f1(M + fs, y + fs);
  if (ui.dl && fs > 20) {
    ui.rect(f0, f1, ui.th.bg, 255); ui.frame(f0, f1, ui.th.dim);
    const vec2 cc = (f0 + f1) * 0.5f; const float u = fs / 16;
    const std::string anim = !v.awake && v.id == 0 ? "sleep" : v.anim;
    if (anim == "sleep") {
      ui.line(cc + vec2(-4.5f * u, -1.5f * u), cc + vec2(-1.5f * u, -1.5f * u), ui.th.dim, 255, u * 0.6f);
      ui.line(cc + vec2(1.5f * u, -1.5f * u), cc + vec2(4.5f * u, -1.5f * u), ui.th.dim, 255, u * 0.6f);
      ui.line(cc + vec2(-1.5f * u, 3 * u), cc + vec2(1.5f * u, 3 * u), ui.th.dim, 255, u * 0.5f);
      const float zt = (float)std::fmod(ui.time, 3.0);
      ui.text(cc + vec2(3 * u + zt * u, -5 * u - zt * 1.5f * u), "z", ui.th.dim, 1, (int)(255 * (1 - zt / 3)));
    } else {
      const bool blink = std::fmod(ui.time, 3.0) < 0.12;
      const float sweep = anim == "unique" ? (float)std::sin(ui.time * 6) * 1.5f * u : 0;
      for (int s = -1; s <= 1; s += 2) {
        const vec2 e = cc + vec2(s * 3 * u + sweep, -1.5f * u);
        if (blink) ui.line(e - vec2(1.2f * u, 0), e + vec2(1.2f * u, 0), ui.th.hot, 255, u * 0.6f);
        else ui.rect(e - vec2(1.1f * u, 1.4f * u), e + vec2(1.1f * u, 1.4f * u), ui.th.hot);
      }
      const bool open = typing && std::fmod(ui.time, 0.5) < 0.25;
      if (open) ui.rect(cc + vec2(-2 * u, 2.4f * u), cc + vec2(2 * u, 4.2f * u), ui.th.hot);
      else ui.line(cc + vec2(-2.5f * u, 3.2f * u), cc + vec2(2.5f * u, 3.2f * u), ui.th.hot, 255, u * 0.5f);
    }
    for (float sy = f0.y + 1; sy < f1.y; sy += 3) ui.line(vec2(f0.x + 1, sy), vec2(f1.x - 1, sy), ui.th.scan, 60);
    if (anim == "sleep" || anim == "unique")   // (static: a few specks a frame)
      for (int i = 0; i < 24; i++) {
        const u32 h = ((u32)i * 2654435761u) ^ ((u32)(ui.time * 20) * 40503u);
        const vec2 at(f0.x + 1 + (h % 997) / 997.f * (fs - 3), f0.y + 1 + ((h >> 10) % 991) / 991.f * (fs - 3));
        ui.rect(at, at + vec2(2, 2), ui.th.ink, 50);
      }
  }
  // (asleep, the whole screen is the terminal's use: a press anywhere on it reboots it; awake, a press brings its page up)
  if (!v.awake && ui.spot(touchId("mind-face"), vec2(0, y), vec2(ui.size.x, ui.size.y - M - 34), !c.remote)) ui.passUse = true;
  // the line, typed: "$ ..." its command (dim), the last line of a status green
  const float tx = fs > 20 ? f1.x + M : M, tw = ui.size.x - tx - M;
  float ty = y;
  if (v.talking) {
    const std::string t = v.text.substr(0, std::min(shown, v.text.size()));
    const bool status = v.text.rfind("$ ", 0) == 0;
    const size_t lastNl = v.text.rfind('\n');
    size_t a = 0; int li = 0;
    while (ty < ui.size.y - 44) {
      const size_t b = t.find('\n', a);
      const std::string part = t.substr(a, b == std::string::npos ? std::string::npos : b - a);
      const bool cmd = status && li == 0, last = status && lastNl != std::string::npos && a > lastNl;
      ty += 14.f * (float)std::max(1, ui.wrap(vec2(tx, ty), tw, part, cmd ? ui.th.dim : last ? ui.th.good : ui.th.ink, 1, 8, 14));
      if (b == std::string::npos) break;
      a = b + 1; li++;
    }
    if (!typing && v.more && std::fmod(ui.time, 1.0) < 0.6) ui.text(vec2(ui.size.x - M - 10, ui.size.y - 56), "v", ui.th.hot);
  } else ui.wrap(vec2(tx, ty), tw, v.awake ? "Ready." : "...", ui.th.dim, 1, 4, 14);
  // the button: the terminal's own use (the world's: a guest's goes to the host)
  const char* label = !v.awake ? "REBOOT" : v.more ? "NEXT" : "STATUS";
  if (ui.button(touchId("mind"), vec2(M, ui.size.y - M - 34), vec2(ui.size.x - M, ui.size.y - M), label, !c.remote, false, true)) ui.passUse = true;
}

// ---- REPAIRS: the list in order, the next one's needs ----
void appRepairs(TouchUi& ui, ScreenState& st, AppCtx& c, float y) {
  Level* lv = levelOf(c);
  header(ui, y, "REPAIRS");
  y += 20;
  if (!lv) { noSignal(ui, y, "NO SHIP ON THE BUS"); return; }
  std::vector<std::pair<std::string, u32>> L;
  for (const RepairLine& r : shipRepairs(*lv, c.remote ? nullptr : playerOf(c))) {
    L.push_back({std::string(r.done ? "[X] " : r.next ? "[>] " : "[ ] ") + upper(r.name), r.done ? ui.th.dim : r.next ? ui.th.hot : ui.th.ink});
    if (r.next) {
      if (r.locked) L.push_back({"    NOT TO BE HAD HERE YET", ui.th.warn});
      else if (!r.needs.empty()) {   // (wrapped to the screen)
        std::string w = "    NEEDS " + upper(r.needs);
        const float room = ui.size.x - 2 * M - 6;
        while (!w.empty()) { std::string part = fit(ui, w, room); if (part.size() < w.size()) { const size_t sp = part.rfind(' '); if (sp != std::string::npos && sp > 6) part = part.substr(0, sp); }
          L.push_back({part, ui.th.accent}); w = w.substr(part.size()); if (!w.empty()) w = "    " + w.substr(w.find_first_not_of(' ') == std::string::npos ? w.size() : w.find_first_not_of(' ')); }
      } else if (c.s) L.push_back({"    READY: FIT IT AT ITS PANEL", ui.th.good});
    }
  }
  const Rows r = rows(ui, st, vec2(M, y), vec2(ui.size.x - M, ui.size.y - M), (int)L.size(), 15);
  for (int i = r.first; i < (int)L.size() && i < r.first + r.shown; i++) ui.text(vec2(M, y + (i - r.first) * 15), fit(ui, L[(size_t)i].first, ui.size.x - 2 * M - 4), L[(size_t)i].second);
}

// ---- NAV: the system map, the places, the chosen one's card, Set off (the nav table's screen, on the helm) ----
void drawMap(TouchUi& ui, Level& lv, vec2 lo, vec2 hi, const std::string& chosen) {
  if (!ui.dl) return;
  ui.frame(lo, hi, ui.th.dim, 160);
  const std::string here = shipOrbitKey(lv);
  const SystemModel* S = systemOfPlace(here);
  if (!S) return;
  const auto pos = systemPositions(*S, lv.info);
  double amax = 1e-9; for (size_t i = 0; i < S->bodies.size(); i++) if (S->bodies[i].parent < 0) amax = std::max(amax, glm::length(glm::dvec2(pos[i])));
  const vec2 C = (lo + hi) * 0.5f; const float R = std::min(hi.x - lo.x, hi.y - lo.y) * 0.46f;
  auto at = [&](glm::dvec3 p) { const double L = glm::length(glm::dvec2(p)); const double k = L > 1e-12 ? std::sqrt(L / amax) * R / L : 0; return C + vec2((float)(p.x * k), (float)(-p.y * k)); };
  for (size_t i = 0; i < S->bodies.size(); i++) if (S->bodies[i].parent < 0) { const float r = glm::length(at(pos[i]) - C); ui.ring(C, vec2(r), ui.th.dim, 150); }
  ui.dot(C, 4, 0xFFF0C8); ui.ring(C, vec2(6), 0xFF9A3C, 200);
  auto bodyAt = [&](int i) { const SysBody& b = S->bodies[(size_t)i]; return b.parent < 0 ? at(pos[(size_t)i]) : at(pos[(size_t)b.parent]) + vec2(5, -3); };
  for (size_t i = 0; i < S->bodies.size(); i++) {
    const vec3 cc = S->bodies[i].look.col[0];
    const u32 col = (u32)std::clamp((int)(cc.x * 255), 60, 255) << 16 | (u32)std::clamp((int)(cc.y * 255), 60, 255) << 8 | (u32)std::clamp((int)(cc.z * 255), 60, 255);
    const vec2 q = bodyAt((int)i);
    ui.dot(q, S->bodies[i].parent < 0 ? 3.f : 2.f, col);
    if (S->bodies[i].key == chosen && chosen != here) ui.ring(q, vec2(6), ui.th.accent, 255, 1.5f);
    if (S->bodies[i].key == here) ui.ring(q, vec2(7), ui.th.hot, std::fmod(ui.time, 0.8) < 0.5 ? 255 : 120, 1.5f);
  }
}

void appNav(TouchUi& ui, ScreenState& st, AppCtx& c, float y) {
  Level* lv = levelOf(c); Player* p = playerOf(c);
  if (!lv || !p) { header(ui, y, "NAVIGATION"); noSignal(ui, y + 20, "NO SHIP TO STEER"); return; }
  header(ui, y, "NAV  " + shortPlace(shipOrbitKey(*lv)) + "  FUEL " + std::to_string(shipFuel(*lv)) + "/" + std::to_string(shipFuelCap(*lv)));
  y += 20;
  if (p->realm != REALM_SHIP) { noSignal(ui, y, "NO SHIP TO STEER"); return; }
  int cargo = 99; for (const RepairLine& r : shipRepairs(*lv, nullptr)) if (r.key == "cargo") cargo = r.n;
  if (shipRepairsDone(*lv) < cargo) { noSignal(ui, y, "CAN'T CRUISE YET:"); noSignal(ui, y + 15, "THE HULL AND THE CARGO"); noSignal(ui, y + 30, "BEAM COME FIRST"); drawMap(ui, *lv, vec2(M, y + 52), vec2(ui.size.x - M, ui.size.y - M), ""); return; }
  const auto D = navDestinations(*lv);
  const int n = (int)D.size();
  st.sel = n ? std::clamp(st.sel, 0, n - 1) : 0;
  const float colW = std::floor(ui.size.x * 0.46f), mapH = std::min(88.f, (ui.size.y - y) * 0.38f);
  drawMap(ui, *lv, vec2(M, y), vec2(colW, y + mapH), n ? D[(size_t)st.sel].key : std::string());
  if (shipInTransit(*lv)) ui.text(vec2(M + 3, y + 2), "UNDER WAY " + std::to_string((int)std::ceil(shipTransitLeft(*lv))) + "S", ui.th.hot);
  // the places
  const float ly = y + mapH + 4, rh = 18;
  const Rows r = rows(ui, st, vec2(M, ly), vec2(colW, ui.size.y - M), n, rh);
  for (int i = r.first; i < n && i < r.first + r.shown; i++) {
    const NavDest& d = D[(size_t)i];
    const float yy = ly + (i - r.first) * rh;
    std::string label = (d.jump ? "J " : "") + upper(d.jump && !d.star.empty() ? d.star : d.name) + (d.here ? " *" : "");
    if (ui.button(TAB_ID + 50 + i, vec2(M, yy), vec2(colW - 5, yy + rh - 2), fit(ui, label, colW - M - 12).c_str(), true, i == st.sel)) st.sel = i;
  }
  // the chosen one's card
  const float cx = colW + 6, cw = ui.size.x - cx - M;
  if (!n) { ui.text(vec2(cx, y), "NO CHARTS", ui.th.dim); return; }
  const NavDest& d = D[(size_t)st.sel];
  float yy = y;
  auto line = [&](const std::string& s, u32 col) { if (yy + 14 > ui.size.y - 30) return; yy += 14.f * ui.wrap(vec2(cx, yy), cw, s, col, 1, std::max(1, (int)((ui.size.y - 30 - yy) / 14))); };   // (a long one wraps)
  line(upper(d.name), ui.th.hot);
  if (!d.star.empty()) line((d.jump ? "JUMP TO " : "AT ") + upper(d.star), ui.th.dim);
  line(upper(d.kind), ui.th.ink);
  if (d.tier) { static const char* T[] = {"SAFE", "HARSH", "HOSTILE", "DEADLY", "LETHAL"}; line(std::string("DANGER ") + T[std::clamp(d.tier, 0, 4)], d.tier >= 2 ? ui.th.warn : ui.th.accent); }
  if (d.key != "home") {
    line("GRAVITY " + std::to_string((int)std::lround(d.gravity * 100)) + "%", ui.th.ink);
    line("AIR " + upper(d.air), d.air == "breathable" ? ui.th.good : ui.th.accent);
    line(std::to_string((int)d.tempDay) + "C DAY  " + std::to_string((int)d.tempNight) + "C NIGHT", ui.th.ink);
    if (d.rad) line("RADIATION " + std::to_string(d.rad), ui.th.accent);
  }
  if (!d.here) {
    line("TRIP ~" + std::to_string((int)std::lround(d.seconds + 3)) + "S", ui.th.ink);
    line("FUEL " + std::to_string(d.crawl ? 0 : d.cost) + "  AFTER " + std::to_string(d.crawl ? shipFuel(*lv) : shipFuel(*lv) - d.cost), ui.th.ink);
  }
  if (!d.why.empty()) line(upper(d.why), d.can ? ui.th.accent : ui.th.warn);
  if (shipInTransit(*lv)) {   // under way: the trip can always be called off (the drive spools down; the ship holds where it set out)
    const bool off = ui.button(touchId("nav-go"), vec2(cx, ui.size.y - M - 24), vec2(ui.size.x - M, ui.size.y - M), "CALL OFF", true, false, false);
    if (off) { shipTravelAbortOrSend(*lv, *p); note(st, ui, "TRIP CALLED OFF"); }
    return;
  }
  const bool go = ui.button(touchId("nav-go"), vec2(cx, ui.size.y - M - 24), vec2(ui.size.x - M, ui.size.y - M), d.here ? "HERE" : d.crawl ? "CRAWL HOME" : "SET OFF", d.can && !d.here && !c.remote, false, false);
  if (go && !c.remote) { shipTravelOrSend(*lv, *p, d.key); note(st, ui, "COURSE SET: " + upper(d.name)); }   // (a guest's goes to the host)
}

// ---- STARS: the galaxy round the ship (gen/galaxy.h, sim/galaxy_view.h) seen from above, the way the holo over the star
// table shows it: every star by its colour (faint past the drive's reach), the reach ringed, the stars been to ringed in
// green, the ship's star blinking, the way to the Centre an arrow at the edge; a star touched (or stepped to with the
// d-pad) is chosen: its card beside the map, and JUMP ----
u32 rgbOf(vec3 c) { return (u32)std::clamp((int)(c.x * 255), 0, 255) << 16 | (u32)std::clamp((int)(c.y * 255), 0, 255) << 8 | (u32)std::clamp((int)(c.z * 255), 0, 255); }
std::string lyText(double ly) {
  const long n = std::lround(ly);
  std::string t = std::to_string(n);
  for (int i = (int)t.size() - 3; i > 0; i -= 3) t.insert((size_t)i, ",");
  return t + " LY";
}
void appStars(TouchUi& ui, ScreenState& st, AppCtx& c, float y) {
  Level* lv = levelOf(c); Player* p = playerOf(c);
  if (!lv || !p) { header(ui, y, "STARS"); noSignal(ui, y + 20, "NO CHARTS HERE"); return; }
  const GalaxyMapView V = galaxyMapView(*lv, st.zoom);
  header(ui, y, fit(ui, "STARS  RANGE " + (V.range > 0 ? lyText(V.range) : std::string("NONE")) + "  FUEL " + std::to_string(shipFuel(*lv)), ui.size.x - 2 * M - 12));
  y += 20;
  // the layout: the map square on the left with the card beside it on a wide screen, the card under it on a square one
  const bool wide = ui.size.x >= ui.size.y * 0.9f;
  const float cardH = wide ? 0.f : 112.f;
  const float side = wide ? std::min(ui.size.y - y - M, std::floor(ui.size.x * 0.56f)) : std::min(ui.size.x - 2 * M, ui.size.y - y - M - cardH);
  const vec2 lo = wide ? vec2(M, y) : vec2((ui.size.x - side) * 0.5f, y), hi = lo + vec2(side);
  const vec2 C = (lo + hi) * 0.5f;
  const float R = side * 0.5f - 3;
  const double k = R / V.radius;
  auto at = [&](const glm::dvec3& g) { const glm::dvec3 d = g - V.herePos; return C + vec2((float)(d.x * k), (float)(d.z * k)); };   // (the galaxy's -z is up the map: the holo's way)
  // the chosen star: this game's choice if it's on the map, else the nearest not been to within reach (else the nearest)
  std::string chosen = galaxyMapChoice();
  if (galaxyMapStarIndex(V, chosen) < 0) {
    chosen.clear();
    for (const GalaxyMapStar& m : V.stars) if (!m.here && m.reach && !m.visited) { chosen = m.s.key; break; }
    if (chosen.empty()) for (const GalaxyMapStar& m : V.stars) if (!m.here) { chosen = m.s.key; break; }
    if (!c.remote && !chosen.empty()) setGalaxyMapChoice(chosen);
  }
  const int ci = galaxyMapStarIndex(V, chosen);
  st.sel = std::max(0, ci);
  if (ui.dl) {
    ui.frame(lo, hi, ui.th.dim, 160);
    ui.ring(C, vec2(R), ui.th.dim, 90);
    const float rr = (float)(V.shownRange * k);
    if (rr < R * 1.02f) ui.ring(C, vec2(rr), V.range > 0 ? ui.th.accent : ui.th.dim, 230, 1.5f);   // (the reach)
    // the way to the Centre: a dashed arrow out to the edge, its distance written there
    const vec2 dir = glm::length(vec2((float)V.toCore.x, (float)V.toCore.z)) > 1e-4f ? glm::normalize(vec2((float)V.toCore.x, (float)V.toCore.z)) : vec2(0, -1);
    for (float t = 0.2f; t < 0.92f; t += 0.08f) ui.line(C + dir * (R * t), C + dir * (R * (t + 0.045f)), ui.th.hot, 170, 1.2f);
    const vec2 tip = C + dir * (R * 0.98f), side2(-dir.y, dir.x);
    ui.line(tip, tip - dir * 7.f + side2 * 4.f, ui.th.hot, 230, 1.5f); ui.line(tip, tip - dir * 7.f - side2 * 4.f, ui.th.hot, 230, 1.5f);
    const std::string cl = "CORE " + lyText(V.coreLy);
    const float tw = ui.textWidth(cl);
    vec2 lp = C + dir * (R * 0.78f) + side2 * 9.f - vec2(tw * 0.5f, 7);
    lp = glm::clamp(lp, lo + vec2(2), hi - vec2(tw + 2, 14));
    ui.text(lp, cl, ui.th.hot, 1, 220);
  }
  // the stars (far ones first, so the near ones sit on top and take the press)
  for (int i = (int)V.stars.size() - 1; i >= 0; i--) {
    const GalaxyMapStar& m = V.stars[(size_t)i];
    const vec2 q = at(m.s.pos);
    if (glm::distance(q, C) > R + 2) continue;
    if (ui.dl) {
      const float r = 1.1f + m.s.size * 0.42f;
      ui.dot(q, r, rgbOf(galaxyClassTint(m.s.cls)), m.reach || m.here ? 255 : 110);
      if (m.visited && !m.here) ui.ring(q, vec2(r + 2.2f), ui.th.good, 200);
      if (m.here) ui.ring(q, vec2(r + 3.5f), ui.th.hot, std::fmod(ui.time, 0.8) < 0.5 ? 255 : 110, 1.5f);
      if (m.s.centre) ui.ring(q, vec2(r + 5.f), ui.th.hot, 200, 1.5f);
      if (m.sitesFound || m.sitesLocated) {   // (places marked on its worlds, sim/far_sites.h: a small diamond over it, warm while one is still to find)
        const u32 sc = m.sitesLocated ? ui.th.hot : ui.th.good; const vec2 d = q + vec2(0, -r - 5.f);
        ui.line(d + vec2(0, -3), d + vec2(3, 0), sc, 230, 1.2f); ui.line(d + vec2(3, 0), d + vec2(0, 3), sc, 230, 1.2f);
        ui.line(d + vec2(0, 3), d + vec2(-3, 0), sc, 230, 1.2f); ui.line(d + vec2(-3, 0), d + vec2(0, -3), sc, 230, 1.2f);
      }
    }
    if (!m.here && ui.spot(5000 + i, q - vec2(5), q + vec2(5)) && !c.remote) { setGalaxyMapChoice(m.s.key); chosen = m.s.key; st.sel = i; }
  }
  if (ui.dl) {
    if (!V.to.empty()) if (const int ti = galaxyMapStarIndex(V, V.to); ti >= 0) {   // under way: the course, the ship along it
      const vec2 a = at(V.herePos), b = at(V.stars[(size_t)ti].s.pos);
      ui.line(a, b, ui.th.hot, 230, 1.5f);
      ui.dot(a + (b - a) * V.progress, 2.5f, ui.th.hot);
    }
    if (const int k2 = galaxyMapStarIndex(V, chosen); k2 >= 0) {
      const vec2 q = at(V.stars[(size_t)k2].s.pos);
      ui.line(at(V.herePos), q, ui.th.accent, 150, 1.f);
      ui.ring(q, vec2(6.5f), ui.th.accent, std::fmod(ui.time, 1.0) < 0.6 ? 255 : 140, 1.5f);
    }
    // the fragment trail (sim/trail.h): its star ringed violet with its step, or a violet way to it at the edge with how far
    if (V.trailStep > 0) {
      const u32 RIFT = 0xC488FF;
      const vec2 q = at(V.trailPos);
      for (const GalaxyMapStar& m : V.stars) if (m.guide) ui.ring(at(m.s.pos), vec2(4.f), RIFT, 170, 1.f);
      const std::string lab = (V.trailStep == 10 ? std::string("THE TENTH") : "FRAGMENT " + std::to_string(V.trailStep)) + "  " + lyText(V.trailLy);
      if (glm::distance(q, C) < R) {
        ui.ring(q, vec2(7.5f + (std::fmod(ui.time, 1.2) < 0.6 ? 1.5f : 0.f)), RIFT, 255, 1.8f);
        const float tw = ui.textWidth(lab);
        ui.text(glm::clamp(q + vec2(-tw * 0.5f, 9), lo + vec2(2), hi - vec2(tw + 2, 14)), lab, RIFT, 1, 230);
      } else {
        vec2 dir = q - C; dir = glm::length(dir) > 1e-4f ? glm::normalize(dir) : vec2(0, -1);
        for (float t = 0.15f; t < 0.95f; t += 0.07f) ui.line(C + dir * (R * t), C + dir * (R * (t + 0.035f)), RIFT, 200, 1.4f);
        const vec2 tip = C + dir * (R * 0.98f);
        ui.ring(tip, vec2(4.5f), RIFT, 255, 1.8f);
        const float tw = ui.textWidth(lab);
        ui.text(glm::clamp(tip - dir * 18.f - vec2(tw * 0.5f, 7), lo + vec2(2), hi - vec2(tw + 2, 14)), lab, RIFT, 1, 230);
      }
    }
    // the zoom: how far out it shows
  }
  if (ui.button(touchId("stars-zoom"), hi - vec2(40, 18), hi - vec2(2, 2), st.zoom == 0 ? "ZOOM" : st.zoom == 1 ? "WIDE" : "NEAR", !c.remote)) { st.zoom = (st.zoom + 1) % 3; }
  // a tuned rift well here, or the Heart Drive's jump to the Centre (sim/trail.h): its own button on the map
  if (!V.trailWell.empty() || V.trailHeart) {
    NavDest wd; bool found = false;
    const std::string want = V.trailHeart ? V.trailStar : V.trailWell;
    for (const NavDest& d : navDestinations(*lv)) if (d.starKey == want && d.jump) { wd = d; found = true; }
    const bool can = found && wd.can && !c.remote;
    if (found && ui.button(touchId("stars-well"), vec2(lo.x + 2, hi.y - 18), vec2(lo.x + 70, hi.y - 2), V.trailHeart ? "CENTRE" : "RIFT WELL", can) && can) {
      shipTravelOrSend(*lv, *p, wd.key);
      note(st, ui, V.trailHeart ? "THE HEART DRIVE: THE CENTRE" : "THE RIFT WELL: " + upper(wd.star.empty() ? wd.name : wd.star.substr(0, wd.star.find(','))));
    }
  }
  // the chosen star's card
  const float cx = wide ? hi.x + 6 : M, cw = (wide ? ui.size.x - M : ui.size.x - M) - cx;
  float yy = wide ? y : hi.y + 4;
  const float foot = ui.size.y - M - 26;
  auto line = [&](const std::string& t, u32 col) { if (yy + 14 > foot) return; yy += 14.f * ui.wrap(vec2(cx, yy), cw, t, col, 1, std::max(1, (int)((foot - yy) / 14))); };
  const int k3 = galaxyMapStarIndex(V, chosen);
  if (k3 < 0) { line("NO STAR CHOSEN", ui.th.dim); return; }
  const GalaxyMapStar& m = V.stars[(size_t)k3];
  NavDest nd;
  const bool listed = shipJumpDest(*lv, m.s.key, nd);
  if (m.s.home) { line("HOME", ui.th.hot); line("THE HOME SYSTEM", ui.th.dim); }
  else if (const StarSystem* S = starSystem(m.s.key)) {
    line(upper(S->name), ui.th.hot);
    line(upper(S->star), ui.th.dim);
    line(std::to_string(S->worlds.size()) + " WORLDS" + (S->station ? "  STATION" : S->people == "abandoned" ? "  ABANDONED" : "  NO PEOPLE") + (S->pirates ? "  PIRATES" : ""), ui.th.ink);
  }
  line(upper(galaxyClassWord(m.s.cls)).substr(upper(galaxyClassWord(m.s.cls)).find(' ') + 1) + "  " + lyText(m.ly), rgbOf(galaxyClassTint(m.s.cls)));
  if (m.reach && V.range > 0) line("IN REACH", ui.th.good);
  else if (V.range > 0) line(lyText(m.ly - V.range) + " PAST YOUR DRIVE", ui.th.warn);
  else line("NO JUMP DRIVE YET", ui.th.warn);
  if (m.visited) line("BEEN HERE", ui.th.good);
  if (m.sitesFound || m.sitesLocated) line("SITES " + std::to_string(m.sitesFound) + " FOUND" + (m.sitesLocated ? "  " + std::to_string(m.sitesLocated) + " LOCATED" : std::string()), m.sitesLocated ? ui.th.hot : ui.th.good);
  { const int b = galaxyBand(m.s.coreLy()); line(m.s.centre ? "THE CENTRE" : b == 0 ? "THE RIM" : "BAND " + std::to_string(b) + " IN", ui.th.dim); }
  if (listed) line("FUEL " + std::to_string(nd.cost) + "  ~" + std::to_string((int)std::lround(nd.seconds + 3)) + "S", ui.th.ink);
  if (listed && !nd.why.empty() && !nd.can && m.reach && V.range > 0) line(upper(nd.why), ui.th.warn);
  const bool can = listed && nd.can && !c.remote;
  const char* label = m.here ? "HERE" : shipInTransit(*lv) ? "UNDER WAY" : !listed ? "NO CHART" : nd.can ? "JUMP" : m.reach || V.range <= 0 ? "CAN'T JUMP" : "OUT OF REACH";
  if (ui.button(touchId("stars-jump"), vec2(cx, ui.size.y - M - 24), vec2(ui.size.x - M, ui.size.y - M), label, can) && can) {
    shipTravelOrSend(*lv, *p, nd.key);   // (a guest's goes to the host)
    note(st, ui, "JUMP SET: " + upper(nd.star.empty() ? nd.name : nd.star.substr(0, nd.star.find(','))));
  }
}

// ---- the computer: its program's picture (RUN), its program (PROG) ----
CompState compOf(AppCtx& c, Level& lv, Player& p) {
  CompState cs = compState(lv, p.realm, c.comp);
  if (lv.isRemote()) { const json* e = lv.world(p.realm).blockEntity(c.comp.x, c.comp.y, c.comp.z); cs.running = e && e->is_object() && e->value("run", false); }   // (a guest: the host runs it)
  return cs;
}
json compAct(AppCtx& c, const char* op) { return json{{"op", op}, {"x", c.comp.x}, {"y", c.comp.y}, {"z", c.comp.z}}; }

void runStop(TouchUi& ui, ScreenState& st, AppCtx& c, Level& lv, Player& p, const CompState& cs, float x, float y, float h) {
  const float bw = 54;
  if (ui.button(touchId("run"), vec2(x, y), vec2(x + bw, y + h), "RUN", !c.remote)) {
    json j = compAct(c, "run"); j["src"] = st.srcLoaded ? st.src : cs.src; compActOrSend(lv, p, j); note(st, ui, "RUN");
  }
  if (ui.button(touchId("stop"), vec2(x + bw + 4, y), vec2(x + 2 * bw + 4, y + h), "STOP", !c.remote && cs.running)) { compActOrSend(lv, p, compAct(c, "stop")); note(st, ui, "STOPPED"); }
}

const u16 PAL[16] = {0x000, 0x00a, 0x0a0, 0x0aa, 0xa00, 0xa0a, 0xa50, 0xaaa, 0x555, 0x55f, 0x5f5, 0x5ff, 0xf55, 0xf5f, 0xff5, 0xfff};
u32 rgb12(u16 c) { return (u32)(((c >> 8) & 15) * 17) << 16 | (u32)(((c >> 4) & 15) * 17) << 8 | (u32)((c & 15) * 17); }

void appRun(TouchUi& ui, ScreenState& st, AppCtx& c, float y) {
  Level* lv = levelOf(c); Player* p = playerOf(c);
  if (!lv || !p || !c.hasComp) { header(ui, y, "SHIP COMPUTER"); noSignal(ui, y + 20, c.hasComp || !lv ? "NO SIGNAL" : "NO COMPUTER WITHIN 8"); return; }
  const CompState cs = compOf(c, *lv, *p);
  // its picture (the monitor's block: 32 x 12 cells, 128 x 96 dots), as big as the screen allows
  const float bh = 20, availW = ui.size.x - 2 * M, availH = ui.size.y - y - M - bh - 4;
  const float k = std::max(1.f, std::floor(std::min(availW / 136.f, availH / 104.f) * 4) / 4);
  const vec2 sz(136 * k, 104 * k), o(std::floor((ui.size.x - sz.x) * 0.5f), y);
  const json* e = lv->world(p->realm).blockEntity(c.pos.x, c.pos.y, c.pos.z);
  const bool on = e && e->is_object() && e->value("on", false);
  if (ui.dl) {
    if (!on) {
      ui.rect(o, o + sz, 0x020804);
      ui.text(o + vec2(8, 8), cs.burnt ? "BURNT OUT" : cs.running ? "NO PICTURE" : "READY.", cs.burnt ? ui.th.warn : ui.th.ink);
      if (std::fmod(ui.time, 1.0) < 0.5) ui.text(o + vec2(8, 24), "> _", ui.th.ink);
    } else {
      u16 pal[16]; for (int i = 0; i < 16; i++) pal[i] = PAL[i];
      if (e->contains("pal") && (*e)["pal"].is_array()) for (int i = 0; i < 16 && i < (int)(*e)["pal"].size(); i++) pal[i] = (u16)(*e)["pal"][i].get<int>();
      u16 font[256]; for (int i = 0; i < 256; i++) font[i] = SHIPCOMP_FONT[i];
      if (e->contains("font") && (*e)["font"].is_array()) for (int i = 0; i < 256 && i < (int)(*e)["font"].size(); i++) font[i] = (u16)(*e)["font"][i].get<int>();
      ui.rect(o, o + sz, rgb12(pal[e->value("border", 0) & 15]));
      const json& scr = e->value("scr", json::array());
      const bool blinkOn = std::fmod(ui.time, 1.0) < 0.5;
      const vec2 g = o + vec2(4 * k);
      for (int cy = 0; cy < 12; cy++) for (int cx = 0; cx < 32; cx++) {
        const int i = cy * 32 + cx;
        const u16 w = i < (int)scr.size() && scr[(size_t)i].is_number() ? (u16)scr[(size_t)i].get<int>() : 0;
        const vec2 cell = g + vec2(cx * 4 * k, cy * 8 * k);
        ui.rect(cell, cell + vec2(4 * k, 8 * k), rgb12(pal[(w >> 8) & 15]));
        if ((w & 0x80) && !blinkOn) continue;
        const int ch = w & 0x7f; const u32 fg = rgb12(pal[(w >> 12) & 15]);
        const u16 c0 = font[ch * 2], c1 = font[ch * 2 + 1];
        const u8 cols[4] = {(u8)(c0 >> 8), (u8)(c0 & 255), (u8)(c1 >> 8), (u8)(c1 & 255)};
        for (int x = 0; x < 4; x++) for (int yy = 0; yy < 8; yy++) if (cols[x] >> yy & 1) ui.rect(cell + vec2(x * k, yy * k), cell + vec2((x + 1) * k, (yy + 1) * k), fg);
      }
    }
  }
  const float by = ui.size.y - M - bh;
  runStop(ui, st, c, *lv, *p, cs, M, by, bh);
  ui.text(vec2(M + 120, by + 3), cs.burnt ? "BURNT OUT" : cs.running ? "RUNNING" : "STOPPED", cs.burnt ? ui.th.warn : cs.running ? ui.th.good : ui.th.dim);
  if (!c.remote && st.typing) ui.text(vec2(ui.size.x - M - ui.textWidth("KEYS > PROGRAM"), by + 3), "KEYS > PROGRAM", ui.th.accent);
}

void appProg(TouchUi& ui, ScreenState& st, AppCtx& c, float y) {
  Level* lv = levelOf(c); Player* p = playerOf(c);
  if (!lv || !p || !c.hasComp) { header(ui, y, "PROGRAM"); noSignal(ui, y + 20, c.hasComp || !lv ? "NO SIGNAL" : "NO COMPUTER WITHIN 8"); return; }
  const CompState cs = compOf(c, *lv, *p);
  if (!st.srcLoaded && cs.found) { st.src = cs.src; st.srcLoaded = true; }
  // the buttons along the foot; the text above
  const float bh = 20, by = ui.size.y - M - bh;
  runStop(ui, st, c, *lv, *p, cs, M, by, bh);
  if (ui.button(touchId("example"), vec2(M + 116, by), vec2(M + 186, by + bh), "EXAMPLE", !c.remote)) { st.src = SHIPCOMP_HELLO; st.srcLoaded = true; st.cursor = 0; note(st, ui, "EXAMPLE LOADED"); }
  if (c.usingPad && ui.button(touchId("type"), vec2(M + 190, by), vec2(std::min(ui.size.x - M, M + 250.f), by + bh), "TYPE", !c.remote)) st.wantType = true;
  // its lines (numbered), the cursor where it is
  std::vector<std::string> L; { size_t a = 0; for (;;) { const size_t b = st.src.find('\n', a); L.push_back(st.src.substr(a, b == std::string::npos ? std::string::npos : b - a)); if (b == std::string::npos) break; a = b + 1; } }
  int cl = -1, cc = 0;   // the cursor's line and column
  if (st.cursor >= 0) { int n = 0; for (int i = 0; i < (int)L.size(); i++) { if (st.cursor <= n + (int)L[(size_t)i].size()) { cl = i; cc = st.cursor - n; break; } n += (int)L[(size_t)i].size() + 1; } }
  const int errs = std::min(2, (int)cs.errors.size());
  const float textBot = by - 4 - errs * 14;
  const float lh = 14;
  const float gx = M + ui.textWidth("000 "), cw = std::max(7.f, ui.textWidth("0")), width = ui.size.x - gx - M - 4;
  const int perRow = std::max(4, (int)(width / cw));   // (the code's font is fixed-width: a long line wraps at this many)
  struct VRow { int line, col; };   // each screen row: which line of the program, from which column
  std::vector<VRow> V;
  int cursorRow = -1;
  for (int i = 0; i < (int)L.size(); i++) {
    const int n = (int)L[(size_t)i].size();
    for (int c0 = 0; c0 == 0 || c0 < n; c0 += perRow) {
      if (i == cl && cc >= c0 && (cc < c0 + perRow || c0 + perRow >= n)) cursorRow = (int)V.size();
      V.push_back({i, c0});
    }
  }
  const int shown = std::max(1, (int)((textBot - y) / lh));
  if (cursorRow >= 0 && st.typing) {   // (the cursor kept in view)
    if (cursorRow < (int)st.scroll) st.scroll = (float)cursorRow;
    if (cursorRow >= (int)st.scroll + shown) st.scroll = (float)(cursorRow - shown + 1);
  }
  const Rows r = rows(ui, st, vec2(M, y), vec2(ui.size.x - M, textBot), (int)V.size(), lh);
  for (int k = r.first; k < (int)V.size() && k < r.first + r.shown; k++) {
    const float yy = y + (k - r.first) * lh;
    const int i = V[(size_t)k].line, c0 = V[(size_t)k].col;
    const std::string& s = L[(size_t)i];
    if (c0 == 0) {   // the line's number on its first row; a wrapped line's rows go on under it
      char num[8]; std::snprintf(num, sizeof num, "%3d", i + 1);
      bool bad = false; for (const auto& er : cs.errors) if (er.line == i + 1) bad = true;
      ui.text(vec2(M, yy), num, bad ? ui.th.warn : ui.th.dim);
    }
    const std::string part = s.substr((size_t)std::min(c0, (int)s.size()), (size_t)perRow);
    const size_t semi = s.find(';');
    const int split = semi == std::string::npos ? (int)part.size() : std::clamp((int)semi - c0, 0, (int)part.size());
    const float w0 = ui.text(vec2(gx, yy), part.substr(0, (size_t)split), ui.th.ink);
    if (split < (int)part.size()) ui.text(vec2(gx + (split ? w0 : 0.f), yy), part.substr((size_t)split), ui.th.dim);   // (its remarks dimmer)
    if (k == cursorRow && st.typing && std::fmod(ui.time, 1.0) < 0.6) { const float cx = gx + ui.textWidth(s.substr((size_t)c0, (size_t)std::clamp(cc - c0, 0, perRow))); ui.rect(vec2(cx, yy), vec2(cx + 2, yy + 13), ui.th.hot); }
  }
  for (int i = 0; i < errs; i++) ui.text(vec2(M, textBot + 2 + i * 14), "LINE " + std::to_string(cs.errors[(size_t)i].line) + ": " + upper(cs.errors[(size_t)i].what), ui.th.warn);
  if (!c.remote && !st.typing && ui.dl) ui.text(vec2(ui.size.x - M - ui.textWidth(c.usingPad ? "TYPE: Y" : "TYPE AWAY"), by + 3), c.usingPad ? "TYPE: Y" : "TYPE AWAY", ui.th.dim);
}

// ---- the breaker panel: its main breaker, thrown with your hand (the block's own use) ----
void appBreaker(TouchUi& ui, ScreenState&, AppCtx& c, float y) {
  Level* lv = levelOf(c);
  header(ui, y, "MAIN BREAKER");
  y += 20;
  const bool power = lv && shipOf(*lv).value("power", false), fault = lv && shipFaultKind(*lv) == "breaker";
  const float big = ui.size.y > 200 ? 3.f : 2.f;
  ui.text(vec2(M, y), fault ? "TRIPPED" : power ? "ON" : "OFF", fault || !power ? ui.th.warn : ui.th.good, big);
  ui.text(vec2(M, y + 15 * big), power ? "SHIP'S POWER UP" : "SHIP'S POWER DOWN", ui.th.dim);
  const float by = std::max(y + 15 * big + 20, ui.size.y * 0.55f);
  if (ui.button(touchId("throw"), vec2(M, by), vec2(ui.size.x - M, ui.size.y - M), fault || !power ? "THROW IT" : "ON", !c.remote && (fault || !power), false, true))
    ui.passUse = true;   // (the world's use of the block: sim/ship.cpp powerOn / clearFault, as the hand on it always did)
}

// ---- a burnt-out panel's readout: its repair, what it still wants, Fit (the panel's own use: sim/ship.cpp fitRepair) ----
void appFix(TouchUi& ui, ScreenState&, AppCtx& c, float y) {
  Level* lv = levelOf(c); Player* p = playerOf(c);
  RepairLine r;
  if (!lv || !shipRepairAt(*lv, c.remote ? nullptr : p, c.pos, r)) { ui.text(vec2(M, y), "NO DATA", ui.th.dim); return; }
  const bool power = shipOf(*lv).value("power", false);
  const float lh = 13, w = ui.size.x - 2 * M;
  ui.text(vec2(M, y), fit(ui, upper(r.name), w), ui.th.hot); y += lh + 1;
  std::vector<std::pair<std::string, u32>> L;
  if (r.done) L.push_back({"MENDED", ui.th.good});
  else if (!power) L.push_back({"NO POWER", ui.th.warn});
  else if (!r.next) L.push_back({"WAITS ITS TURN", ui.th.accent});
  else if (r.locked) L.push_back({"PARTS NOT HERE", ui.th.warn});
  else if (r.needs.empty()) L.push_back({c.remote ? "READY" : "READY TO FIT", ui.th.good});
  else {   // what it still wants, wrapped
    std::string s = "NEEDS " + upper(r.needs);
    while (!s.empty() && L.size() < 4) { std::string part = fit(ui, s, w); if (part.size() < s.size()) { const size_t sp = part.rfind(' '); if (sp != std::string::npos && sp > 3) part = part.substr(0, sp); } L.push_back({part, ui.th.accent}); s = s.substr(part.size()); while (!s.empty() && s[0] == ' ') s.erase(0, 1); }
  }
  const float by = ui.size.y - M - 18;
  for (const auto& [t, col] : L) { if (y + lh > by - 2) break; ui.text(vec2(M, y), t, col); y += lh; }
  if (ui.button(touchId("fit"), vec2(M, by), vec2(ui.size.x - M, ui.size.y - M), r.done ? "OK" : "FIT", !c.remote && !r.done && power && r.next && !r.locked && r.needs.empty()))
    ui.passUse = true;   // (the panel used: the repair fitted as by hand)
}

// ---- the scan holo: the world under the ship (the nav's card of where it is), or where it's going while under way ----
void appScan(TouchUi& ui, ScreenState&, AppCtx& c, float y) {
  Level* lv = levelOf(c);
  if (!lv) { header(ui, y, "SCAN"); noSignal(ui, y + 20, "NO SIGNAL"); return; }
  const bool moving = shipInTransit(*lv);
  const json& sh = shipOf(*lv);
  const std::string to = moving && sh.contains("travel") && sh["travel"].is_object() ? sh["travel"].value("to", std::string()) : std::string();
  const std::string key = moving ? to : shipOrbitKey(*lv);
  header(ui, y, std::string(moving ? "SCAN AHEAD  " : "SCAN BELOW  ") + shortPlace(key));
  y += 20;
  const float w = ui.size.x - 2 * M;
  auto line = [&](const std::string& s, u32 col) { if (y + 14 > ui.size.y - M) return; ui.text(vec2(M, y), fit(ui, s, w), col); y += 14; };
  for (const NavDest& d : navDestinations(*lv)) {
    if (d.key != key) continue;
    line(upper(d.kind), ui.th.ink);
    if (d.tier) { static const char* T[] = {"SAFE", "HARSH", "HOSTILE", "DEADLY", "LETHAL"}; line(std::string("DANGER ") + T[std::clamp(d.tier, 0, 4)], d.tier >= 2 ? ui.th.warn : ui.th.accent); }
    if (d.key != "home") {
      line("GRAVITY " + std::to_string((int)std::lround(d.gravity * 100)) + "%", ui.th.ink);
      line("AIR " + upper(d.air), d.air == "breathable" ? ui.th.good : ui.th.accent);
      line(std::to_string((int)d.tempDay) + "C DAY  " + std::to_string((int)d.tempNight) + "C NIGHT", ui.th.ink);
      if (d.rad) line("RADIATION " + std::to_string(d.rad), ui.th.accent);
    }
    std::string n = upper(d.notes);   // (its notes, wrapped)
    while (!n.empty() && y + 14 <= ui.size.y - M) { std::string part = fit(ui, n, w); if (part.size() < n.size()) { const size_t sp = part.rfind(' '); if (sp != std::string::npos && sp > 3) part = part.substr(0, sp); } line(part, ui.th.dim); n = n.substr(part.size()); while (!n.empty() && n[0] == ' ') n.erase(0, 1); }
    return;
  }
  line(moving ? "UNDER WAY" : "NO READING", ui.th.dim);
}

// ---- the fabricator's holo (sim/fabricator.h): what it makes, the chosen part's materials against your bag, PRINT; while it
// prints, how far; done, the part waits on the bed for your hand (using the fabricator takes it) ----
void appFab(TouchUi& ui, ScreenState& st, AppCtx& c, float y) {
  Level* lv = levelOf(c); Player* p = playerOf(c);
  if (!lv || !p) { header(ui, y, "FABRICATOR"); noSignal(ui, y + 20, "OFFLINE"); return; }
  World& w = lv->world(p->realm);
  const FabState fs = fabState(*lv, w, c.pos);
  const bool power = fabPowered(*lv, *p);
  header(ui, y, power ? "FABRICATOR" : "FABRICATOR  NO POWER");
  y += 20;
  const float W = ui.size.x - 2 * M;
  auto nameOf = [](const std::string& k) { const ItemDef* d = reg().item(k); return upper(d ? d->name : k); };
  if (fs.printing || fs.ready) {   // the print on the bed
    ui.wrap(vec2(M, y), W, (fs.ready ? "READY: " : "PRINTING ") + nameOf(fs.out) + (fs.n > 1 ? " X" + std::to_string(fs.n) : ""), fs.ready ? ui.th.good : ui.th.hot, 1, 2);
    y += 32;
    ui.bar(vec2(M, y), vec2(ui.size.x - M, y + 14), fs.progress, ui.th.ink); y += 22;
    if (fs.ready) ui.wrap(vec2(M, y), W, "TAKE IT OFF THE BED: REACH IN (USE THE FABRICATOR)", ui.th.accent, 1, 3);
    else ui.text(vec2(M, y), std::to_string((int)std::ceil(fs.left)) + "S LEFT", ui.th.dim);
    return;
  }
  if (!power) { ui.wrap(vec2(M, y), W, "DARK: IT RUNS ONCE THE POWER COUPLINGS ARE MENDED", ui.th.warn, 1, 3); return; }
  const auto all = fabRecipes(*lv);
  if (all.empty()) { ui.text(vec2(M, y), "NOTHING TO MAKE YET", ui.th.dim); return; }
  // the filter: the kinds of thing it can make here (all first), stepped through with the arrows either side of its name
  // (touched, or the d-pad onto them and A); the list below shows that kind's alone
  std::vector<std::string> cats;
  {
    std::set<std::string> have; for (int i : all) have.insert(fabCategory(reg().recipes[(size_t)i]));
    for (const std::string& k : fabCategoryOrder()) if (k.empty() || have.count(k)) cats.push_back(k);
  }
  st.filter = std::clamp(st.filter, 0, (int)cats.size() - 1);
  {
    const float bw = 22, by = y, bh = 18;
    int step = 0;
    if (ui.button(touchId("fabPrev"), vec2(M, by), vec2(M + bw, by + bh), "<", cats.size() > 1)) step = -1;
    if (ui.button(touchId("fabNext"), vec2(ui.size.x - M - bw, by), vec2(ui.size.x - M, by + bh), ">", cats.size() > 1)) step = 1;
    if (step) { st.filter = ((st.filter + step) % (int)cats.size() + (int)cats.size()) % (int)cats.size(); st.sel = 0; st.scroll = 0; }
    int cnt = 0; for (int i : all) if (cats[(size_t)st.filter].empty() || fabCategory(reg().recipes[(size_t)i]) == cats[(size_t)st.filter]) cnt++;
    const std::string label = fit(ui, fabCategoryName(cats[(size_t)st.filter]) + "  " + std::to_string(cnt), ui.size.x - 2 * M - 2 * bw - 12);
    ui.text(vec2(std::floor((ui.size.x - ui.textWidth(label)) * 0.5f), by + 2), label, ui.th.accent);
    y += bh + 4;
  }
  std::vector<int> R;
  for (int i : all) if (cats[(size_t)st.filter].empty() || fabCategory(reg().recipes[(size_t)i]) == cats[(size_t)st.filter]) R.push_back(i);
  const int n = (int)R.size();
  if (!n) { ui.text(vec2(M, y), "NOTHING OF THIS KIND", ui.th.dim); return; }
  st.sel = std::clamp(st.sel, 0, n - 1);
  Bags bags{&p->inv, nullptr};
  const float colW = std::floor(ui.size.x * 0.48f), rh = 18;
  const Rows r = rows(ui, st, vec2(M, y), vec2(colW, ui.size.y - M), n, rh);
  for (int i = r.first; i < n && i < r.first + r.shown; i++) {
    const Recipe& rc = reg().recipes[(size_t)R[(size_t)i]];
    const float yy = y + (i - r.first) * rh;
    const bool can = c.remote || p->creative() || canCraft(bags, rc);
    if (ui.button(TAB_ID + 50 + i, vec2(M, yy), vec2(colW - 5, yy + rh - 2), fit(ui, (can ? "" : "- ") + nameOf(rc.out), colW - M - 12).c_str(), true, i == st.sel)) st.sel = i;
  }
  // the chosen part: what it takes against what you carry, PRINT
  const Recipe& rc = reg().recipes[(size_t)R[(size_t)st.sel]];
  const float cx = colW + 4, cw = ui.size.x - cx - M, foot = ui.size.y - M - 26;
  float yy = y;
  yy += 14.f * ui.wrap(vec2(cx, yy), cw, nameOf(rc.out) + (rc.n > 1 ? " X" + std::to_string(rc.n) : ""), ui.th.hot, 1, 2);
  for (auto& [k, need] : recipeIngredients(rc)) {
    if (yy + 14 > foot) break;
    const int have = k.size() && k[0] == '#' ? bags.countTag(k) : bags.count(k);
    yy += 14.f * ui.wrap(vec2(cx, yy), cw, std::to_string(std::min(have, need)) + "/" + std::to_string(need) + " " + upper(ingredientLabel(k)), have >= need ? ui.th.ink : ui.th.warn, 1, 2);
  }
  const bool can = p->creative() || canCraft(bags, rc);
  if (ui.button(touchId("print"), vec2(cx, ui.size.y - M - 22), vec2(ui.size.x - M, ui.size.y - M), "PRINT", !c.remote && can) && !c.remote) {
    fabStartOrSend(*lv, *p, c.pos, R[(size_t)st.sel]); note(st, ui, "PRINTING");   // (paid from your bag: the host's)
  }
}

// ---- the waystation's stalls ----
void appTrade(TouchUi& ui, ScreenState& st, AppCtx& c, float y) {
  Level* lv = levelOf(c); Player* p = playerOf(c);
  const std::string stall = c.stall.empty() ? "terminal" : c.stall;
  header(ui, y, stall == "depot" ? "FUEL DEPOT" : stall == "shipyard" ? "SHIPYARD" : "TRADE TERMINAL");
  y += 20;
  if (!lv || !p) { noSignal(ui, y, "OFFLINE"); return; }
  stationTradeWorld(lv);
  const auto T = stationTrade(stall);
  const int n = (int)T.size();
  st.sel = n ? std::clamp(st.sel, 0, n - 1) : 0;
  const int purse = c.remote ? 0 : stationPurse(*p);
  if (!c.remote) ui.text(vec2(M, y), "PURSE " + std::to_string(purse) + "  " + upper(stationStandingName(*p)), ui.th.accent);
  y += 20;
  Bags bags{&p->inv, nullptr};
  const float colW = std::floor(ui.size.x * 0.58f), rh = 18;
  const Rows r = rows(ui, st, vec2(M, y), vec2(colW, ui.size.y - M), n, rh);
  for (int i = r.first; i < n && i < r.first + r.shown; i++) {
    const TradeLine& t = T[(size_t)i];
    const float yy = y + (i - r.first) * rh;
    const std::string label = std::string(t.stationSells ? "BUY " : "SELL ") + std::to_string(t.n) + " " + upper(t.shown.empty() ? itemName(t.item) : t.shown);
    if (ui.button(TAB_ID + 50 + i, vec2(M, yy), vec2(colW - 5, yy + rh - 2), fit(ui, label, colW - M - 12).c_str(), true, i == st.sel)) st.sel = i;
  }
  if (!n) return;
  const TradeLine& t = T[(size_t)st.sel];
  const float cx = colW + 4, cw = ui.size.x - cx - M;
  float yy = y;
  const int price = stationPrice(*p, t);
  for (const std::string& s : {upper(t.shown.empty() ? itemName(t.item) : t.shown), std::string("X") + std::to_string(t.n), std::to_string(price) + " COIN" + (price == 1 ? "" : "S"),
                               t.stationSells ? std::string("FOR SALE") : "YOU HAVE " + std::to_string(bags.count(t.item))}) {
    ui.text(vec2(cx, yy), fit(ui, s, cw), yy == y ? ui.th.hot : ui.th.ink); yy += 14;
  }
  if (ui.button(touchId("deal"), vec2(cx, ui.size.y - M - 24), vec2(ui.size.x - M, ui.size.y - M), t.stationSells ? "BUY" : "SELL", !c.remote)) {
    stationDealOrSend(*lv, *p, stall, st.sel); note(st, ui, t.stationSells ? "BOUGHT" : "SOLD");   // (a guest's goes to the host)
  }
}

void appJobs(TouchUi& ui, ScreenState& st, AppCtx& c, float y) {
  Level* lv = levelOf(c); Player* p = playerOf(c);
  header(ui, y, "JOB BOARD");
  y += 20;
  if (!lv || !p) { noSignal(ui, y, "OFFLINE"); return; }
  const auto J = stationJobs(*lv, p->realm);
  const int n = (int)J.size();
  if (!n) { ui.text(vec2(M, y), "THE BOARD IS EMPTY TODAY", ui.th.dim); return; }
  st.sel = std::clamp(st.sel, 0, n - 1);
  const float colW = std::floor(ui.size.x * 0.5f), rh = 18;
  const Rows r = rows(ui, st, vec2(M, y), vec2(colW, ui.size.y - M), n, rh);
  for (int i = r.first; i < n && i < r.first + r.shown; i++) {
    const JobState js = stationJobState(*p, J[(size_t)i], lv->info.day);
    const float yy = y + (i - r.first) * rh;
    const std::string mark = js.done ? " OK" : js.taken ? (js.have >= J[(size_t)i].need ? " !" : " ..") : "";
    if (ui.button(TAB_ID + 50 + i, vec2(M, yy), vec2(colW - 5, yy + rh - 2), fit(ui, upper(J[(size_t)i].title) + mark, colW - M - 12).c_str(), true, i == st.sel)) st.sel = i;
  }
  const StationJob& j = J[(size_t)st.sel];
  const JobState js = stationJobState(*p, j, lv->info.day);
  const float cx = colW + 4, cw = ui.size.x - cx - M;
  float yy = y;
  ui.text(vec2(cx, yy), fit(ui, upper(j.title), cw), ui.th.hot); yy += 14;
  ui.text(vec2(cx, yy), "PAY " + std::to_string(j.pay) + "  XP " + std::to_string(j.xp), ui.th.ink); yy += 14;
  ui.text(vec2(cx, yy), js.done ? "DONE TODAY" : js.taken ? std::string(j.kind == "deliver" ? "CARRY " : "KILLED ") + std::to_string(js.have) + "/" + std::to_string(j.need) : "OPEN", js.done ? ui.th.dim : ui.th.accent);
  const char* btn = js.done ? "DONE" : !js.taken ? "TAKE IT" : js.have >= j.need ? "TURN IN" : "NOT YET";
  if (ui.button(touchId("job"), vec2(cx, ui.size.y - M - 24), vec2(ui.size.x - M, ui.size.y - M), btn, !c.remote && !js.done && !(js.taken && js.have < j.need))) {
    stationJobOrSend(*lv, *p, j.id); note(st, ui, !js.taken ? "JOB TAKEN" : "TURNED IN");
  }
}


// ---- WAYS: a waystone's holo (sim/way_net.h): every waystone you know (this land's first, then this system's, then the
// stars' by light-years) down the left; the chosen one's card on the right, its address in the ring's glyphs; OPEN GATE
// opens the gate beside the stone onto it (CLOSE GATE while one is open from here) ----
// a glyph of the address ring: a few strokes on a 3 x 3 lattice (sixteen kinds)
void drawGlyph(TouchUi& ui, vec2 c, float r, int g, u32 col) {
  static const signed char G[16][4][4] = {
    {{-1, -1, 1, -1}, {1, -1, 1, 1}, {1, 1, -1, 1}, {-1, 1, -1, -1}}, {{0, -1, 0, 1}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{-1, -1, -1, 1}, {1, -1, 1, 1}, {0, 0, 0, 0}, {0, 0, 0, 0}},     {{-1, 1, 0, -1}, {0, -1, 1, 1}, {1, 1, -1, 1}, {0, 0, 0, 0}},
    {{0, -1, 1, 0}, {1, 0, 0, 1}, {0, 1, -1, 0}, {-1, 0, 0, -1}},     {{-1, -1, 1, 1}, {1, -1, -1, 1}, {0, 0, 0, 0}, {0, 0, 0, 0}},
    {{0, 1, 0, -1}, {-1, 0, 0, -1}, {0, -1, 1, 0}, {0, 0, 0, 0}},     {{-1, -1, 0, 0}, {1, -1, 0, 0}, {0, 0, 0, 1}, {0, 0, 0, 0}},
    {{-1, -1, 1, 1}, {-1, 1, 1, 1}, {-1, -1, 1, -1}, {0, 0, 0, 0}},   {{-1, -1, 1, -1}, {-1, 1, 1, 1}, {-1, -1, 1, 1}, {1, -1, -1, 1}},
    {{-1, 0, 1, 0}, {0, -1, 0, 1}, {-1, -1, 1, -1}, {0, 0, 0, 0}},    {{-1, 1, 1, 1}, {0, 1, 0, -1}, {-1, -1, 0, -1}, {0, 0, 0, 0}},
    {{-1, -1, -1, 1}, {-1, 0, 1, -1}, {-1, 0, 1, 1}, {0, 0, 0, 0}},   {{1, -1, -1, -1}, {-1, -1, -1, 1}, {-1, 1, 1, 1}, {0, 0, 0, 0}},
    {{-1, 1, 0, -1}, {0, -1, 1, 1}, {0, 0, 0, 0}, {0, 0, 0, 0}},      {{-1, -1, 1, -1}, {0, -1, 0, 1}, {-1, 1, 1, 1}, {-1, 0, 1, 0}}};
  ui.ring(c, vec2(r * 1.25f), col, 70);
  for (const auto& s : G[g & 15]) {
    if (!s[0] && !s[1] && !s[2] && !s[3]) continue;
    ui.line(c + vec2(s[0], s[1]) * r * 0.75f, c + vec2(s[2], s[3]) * r * 0.75f, col, 255, 1.5f);
  }
}
void drawAddress(TouchUi& ui, vec2 at, float w, const WayAddress& a, u32 col) {
  if (!ui.dl) return;
  const float step = w / 12.f, r = std::min(step * 0.36f, 6.f);
  for (int i = 0; i < 12; i++) drawGlyph(ui, at + vec2(step * (i + 0.5f), r * 1.3f), r, a[(size_t)i], col);
}
void appWays(TouchUi& ui, ScreenState& st, AppCtx& c, float y) {
  Level* lv = levelOf(c); Player* p = playerOf(c);
  if (!lv || !p || !c.s) { header(ui, y, "WAYSTONE"); noSignal(ui, y + 20, "NO SIGNAL"); return; }
  World& w = lv->world(p->realm);
  const std::string here = wayIdAt(w, c.pos.x, c.pos.y, c.pos.z);
  WayStone hs; const bool hsOk = wayStone(*lv, here, hs, p);
  header(ui, y, upper(hsOk ? hs.name : std::string("A waystone")));
  y += 18;
  if (hsOk) { ui.text(vec2(M, y), upper(wayPlaceTitle(*lv, hs.place)), ui.th.dim); drawAddress(ui, vec2(ui.size.x * 0.46f, y - 2), ui.size.x * 0.54f - M, wayAddress(*lv, hs), ui.th.dim); }
  y += 18;
  const std::string open = wayGateTo(*lv, here);
  const auto D = wayDests(*lv, *p, here);
  const int n = (int)D.size();
  st.sel = n ? std::clamp(st.sel, 0, n - 1) : 0;
  const float colW = std::floor(ui.size.x * 0.48f), rh = 30;
  if (!n) {
    ui.wrap(vec2(M, y + 4), ui.size.x - 2 * M, "NO OTHER WAYSTONE KNOWN. SET ONE DOWN ON ANOTHER WORLD, OR BOARD A STATION, AND IT JOINS YOUR NETWORK.", ui.th.dim);
    return;
  }
  // the places
  const Rows r = rows(ui, st, vec2(M, y), vec2(colW, ui.size.y - M), n, rh);
  for (int i = r.first; i < n && i < r.first + r.shown; i++) {
    const WayDest& d = D[(size_t)i];
    const float yy = y + (i - r.first) * rh;
    const bool isOpen = d.s.id == open;
    if (ui.button(TAB_ID + 50 + i, vec2(M, yy), vec2(colW - 5, yy + rh - 3), "", true, i == st.sel)) st.sel = i;
    ui.text(vec2(M + 5, yy + 2), fit(ui, (isOpen ? "> " : "") + upper(d.s.name), colW - M - 14), isOpen ? ui.th.good : i == st.sel ? ui.th.hot : ui.th.ink);
    const std::string where = d.blocks >= 0 ? std::to_string((int)d.blocks) + " BLOCKS" : d.ly > 0 ? lyText(d.ly) : d.ly < 0 ? std::string("FAR") : upper(d.placeTitle);
    ui.text(vec2(M + 5, yy + 15), fit(ui, where, colW - M - 14, 0.8f), ui.th.dim, 0.8f);
  }
  // the chosen one's card
  const WayDest& d = D[(size_t)st.sel];
  const float cx = colW + 6, cw = ui.size.x - cx - M;
  float yy = y;
  auto line = [&](const std::string& s, u32 col) { if (yy + 14 > ui.size.y - 34) return; yy += 14.f * ui.wrap(vec2(cx, yy), cw, s, col, 1, std::max(1, (int)((ui.size.y - 34 - yy) / 14))); };
  line(upper(d.s.name), ui.th.hot);
  line(upper(d.placeTitle), ui.th.ink);
  line(d.ly != 0 ? upper(d.starTitle) + (d.ly > 0 ? "  " + lyText(d.ly) : std::string()) : d.blocks >= 0 ? std::string("THIS LAND  ") + std::to_string((int)d.blocks) + " BLOCKS" : std::string("THIS SYSTEM"), ui.th.ink);
  if (yy + 18 < ui.size.y - 34) { drawAddress(ui, vec2(cx, yy), cw, d.addr, ui.th.accent); yy += 18; }
  line(d.cost ? "COSTS " + std::to_string(d.cost) + " LEVEL" + (d.cost > 1 ? "S" : "") : std::string("NO COST"), d.can ? ui.th.good : ui.th.warn);
  if (!d.why.empty()) line(upper(d.why), ui.th.warn);
  const bool isOpen = d.s.id == open;
  const vec2 blo(cx, ui.size.y - M - 26), bhi(ui.size.x - M, ui.size.y - M);
  if (!open.empty() && isOpen) {
    if (ui.button(touchId("way-close"), blo, bhi, "CLOSE GATE", !c.remote, false, true) && !c.remote) { wayCloseOrSend(*lv, *p, here); note(st, ui, "GATE CLOSED"); }
  } else if (ui.button(touchId("way-open"), blo, bhi, "OPEN GATE", d.can && !c.remote, false, true) && !c.remote) {
    wayOpenOrSend(*lv, *p, here, d.s.id); note(st, ui, "GATE OPEN: " + upper(d.s.name));
  }
}

}  // namespace

void drawScreenApp(TouchUi& ui, ScreenState& st, AppCtx& c) {
  ui.flashId = st.flashId; ui.flashAt = st.flashAt;
  ui.th = siteTheme(st.kind);
  ui.background();
  const auto& A = siteApps(st.kind);
  st.app = std::clamp(st.app, 0, (int)A.size() - 1);
  float y = M;
  if (A.size() > 1) {   // the tabs: one per app
    const float gap = 3, w = (ui.size.x - 2 * M - gap * (A.size() - 1)) / A.size();
    for (size_t i = 0; i < A.size(); i++) {
      const vec2 lo(M + i * (w + gap), M), hi(lo.x + w, M + 18);
      if (ui.button(TAB_ID + (int)i, lo, hi, appName(A[i]), true, (int)i == st.app) && (int)i != st.app) { st.app = (int)i; st.sel = 0; st.scroll = 0; }
    }
    y = M + 24;
  }
  switch (A[(size_t)st.app]) {
    case SApp::Run: appRun(ui, st, c, y); break;
    case SApp::Prog: appProg(ui, st, c, y); break;
    case SApp::Ship: appShip(ui, st, c, y); break;
    case SApp::Power: appPower(ui, st, c, y); break;
    case SApp::Debug: appDebug(ui, st, c, y); break;
    case SApp::Log: appLog(ui, st, c, y); break;
    case SApp::Repairs: appRepairs(ui, st, c, y); break;
    case SApp::Nav: appNav(ui, st, c, y); break;
    case SApp::Trade: appTrade(ui, st, c, y); break;
    case SApp::Jobs: appJobs(ui, st, c, y); break;
    case SApp::Breaker: appBreaker(ui, st, c, y); break;
    case SApp::Fix: appFix(ui, st, c, y); break;
    case SApp::Scan: appScan(ui, st, c, y); break;
    case SApp::Fab: appFab(ui, st, c, y); break;
    case SApp::Stars: appStars(ui, st, c, y); break;
    case SApp::Ways: appWays(ui, st, c, y); break;
    case SApp::Mind: appMind(ui, st, c, y); break;
    case SApp::Talk: case SApp::Wares: case SApp::Work: settleTalkApp(ui, st, c, y, A[(size_t)st.app]); break;
  }
  if (ui.time - st.noteAt < 1.6 && !st.note.empty() && ui.dl) {   // a word after a press
    const float w = ui.textWidth(st.note) + 12, x = (ui.size.x - w) * 0.5f, yy = ui.size.y * 0.5f - 10;
    ui.rect(vec2(x, yy), vec2(x + w, yy + 20), ui.th.bg, 235); ui.frame(vec2(x, yy), vec2(x + w, yy + 20), ui.th.hot);
    ui.text(vec2(x + 6, yy + 3), st.note, ui.th.hot);
  }
  ui.finger();
  st.flashId = ui.flashId; st.flashAt = ui.flashAt;
}

} // namespace dq
