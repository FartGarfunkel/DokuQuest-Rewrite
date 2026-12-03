// render/ship_screens_layer.cpp — the ship kit's live screens (tools/port/ship_kit.py): a status screen shows the ship's
// power, fuel, where it is and any fault, in green; a power board shows amber bars for the power, the fuel, the keel's Mk
// and the repairs done. Both read the ship's record (lv.info.data["ship"], synced to guests), so every screen aboard
// agrees. Painted into small pictures (only when what they say changes) and drawn glowing on the block's front face, over
// the dark screen its picture has there. The blocks are found by a light scan round the camera a few times a second.
// The helm console (assets/prop_ship.cpp) shows all three on its monitors (assets/prop_lowpoly.h propScreens): the status,
// the power, and in the middle the system map, live from the system model (sim/system_model.h): the sun, each world on its
// orbit where it is now, the ship at its world or, under way, along its course to where it's going, the course drawn.
// Every prop with screens is drawn the same way (the status kiosk, the wall terminal); the terminal scrolls the ship's
// log, a line a second and a blinking cursor (what a crewed ship's screens do), dark but for its cursor without power.
// A ship computer's tube monitor (assets/prop_computers.cpp) shows the machine waiting, READY and a cursor, while its
// computer runs nothing and the ship has power (the program's own picture is render/monitor_layer.cpp's).
#include "render/item_layers.h"
#include "render/content_draw.h"
#include "sim/ship.h"
#include "sim/ship_mind.h"
#include "sim/ship_fly.h"
#include "sim/ship_combat.h"
#include "sim/ship_alerts.h"
#include "sim/shipcomp_font.h"
#include "client/app.h"
#include "assets/prop_lowpoly.h"
#include "ui/world_screens.h"
#include "sim/system_model.h"
#include "gen/space_bodies.h"
#include "world/placement.h"
#include "world/shapes.h"
#include <map>

namespace dq {
namespace {

constexpr int TW = 64, TH = 40;          // 16 characters by 5 lines of the computers' 4 x 8 font
constexpr int SCAN_R = 16, SCAN_EVERY = 15;

// a line made to fit the screen from x0, inside its frame (3 texels each side): cut at a word where it can be, so no
// letter runs off the edge (the owner, 2026-12-02: "some text still runs off screens")
std::string fitLine(const std::string& s, int x0) {
  const int room = std::max(0, (TW - 3 - x0) / 4);
  if ((int)s.size() <= room) return s;
  const size_t sp = s.rfind(' ', (size_t)room);
  std::string t = sp != std::string::npos && (int)sp >= room / 2 ? s.substr(0, sp) : s.substr(0, (size_t)room);
  while (!t.empty() && t.back() == ' ') t.pop_back();
  return t;
}

void glyphs(std::vector<u8>& px, int x0, int y0, const std::string& s0, u32 rgb) {
  const std::string s = fitLine(s0, x0);
  for (size_t i = 0; i < s.size() && x0 + (int)i * 4 < TW; i++) {
    const int ch = (unsigned char)s[i] & 0x7f;
    const u16 c0 = SHIPCOMP_FONT[ch * 2], c1 = SHIPCOMP_FONT[ch * 2 + 1];
    const u8 cols[4] = {(u8)(c0 >> 8), (u8)(c0 & 255), (u8)(c1 >> 8), (u8)(c1 & 255)};
    for (int x = 0; x < 4; x++) for (int y = 0; y < 8; y++) if (cols[x] >> y & 1) {
      const int X = x0 + (int)i * 4 + x, Y = y0 + y;
      if (X < 0 || X >= TW || Y < 0 || Y >= TH) continue;
      u8* d = &px[((size_t)Y * TW + X) * 4]; d[0] = rgb >> 16 & 255; d[1] = rgb >> 8 & 255; d[2] = rgb & 255; d[3] = 255;
    }
  }
}

std::vector<u8> blank(u32 bg, u32 scan) {
  std::vector<u8> px((size_t)TW * TH * 4, 255);
  for (int y = 0; y < TH; y++) for (int x = 0; x < TW; x++) {
    const u32 c = (y & 1) ? scan : bg; u8* d = &px[((size_t)y * TW + x) * 4];
    d[0] = c >> 16 & 255; d[1] = c >> 8 & 255; d[2] = c & 255;
  }
  return px;
}

// a line for a screen: upper case, at most 15 characters (a character's margin inside the bezel; the texture holds 16)
std::string upper(std::string s) { for (char& c : s) c = (char)std::toupper((unsigned char)c); return s.size() > 15 ? s.substr(0, 15) : s; }
// a place's short name for a screen ("HOME", "THE MOON", "RUST"): the body's short name, else its name without "the"
std::string shortPlace(const std::string& key) {
  if (key.empty() || key == "home") return "HOME";
  if (const BodyCard* b = bodyCard(key)) {
    if (!b->shortName.empty()) return b->shortName;
    std::string n = b->name; if (n.rfind("the ", 0) == 0 || n.rfind("The ", 0) == 0) n = n.substr(4);
    return n;
  }
  return key;
}

// what each screen says, as the text that also keys its picture
std::vector<std::string> statusLines(Level& lv) {
  const json& sh = lv.info.data.value("ship", json::object());
  const bool power = sh.value("power", false);
  std::vector<std::string> L;
  L.push_back(power ? "POWER  ON" : "POWER  OFF");
  L.push_back("FUEL   " + std::to_string(shipFuel(lv)) + "/" + std::to_string(shipFuelCap(lv)));
  if (shipInTransit(lv)) L.push_back("UNDER WAY " + std::to_string((int)std::ceil(shipTransitLeft(lv))) + "S");
  else L.push_back(upper("AT " + shortPlace(shipOrbitKey(lv))));
  // the worst warning on (sim/ship_alerts.h: the same the alarms sound and the tablet shows), in red
  const std::vector<ShipAlert> A = shipAlerts(lv, nullptr);
  L.push_back(!A.empty() ? upper(A[0].text) : power ? "SYSTEMS OK" : "SYSTEMS DOWN");
  L.push_back("REPAIRS " + std::to_string(sh.value("level", 0)) + "/8");
  return L;
}

struct Bar { std::string label; float v; };
std::vector<Bar> powerBars(Level& lv) {
  const json& sh = lv.info.data.value("ship", json::object());
  return {{"PWR", sh.value("power", false) ? 1.f : 0.f}, {"FUEL", std::clamp(shipFuel(lv) / (float)shipFuelCap(lv), 0.f, 1.f)},
          {"LIFT", std::clamp(shipLaunchCharge(lv) / std::max(1.f, shipFlightNums().launch.charge), 0.f, 1.f)}, {"SHLD", std::clamp(shipCombatOf(lv).sh / std::max(1.f, shipCombatOf(lv).shMax), 0.f, 1.f)}};   // (the launch thrusters' charge, the shields: sim/ship_fly.h)
}

std::vector<u8> paintStatus(const std::vector<std::string>& L) {
  auto px = blank(0x06140B, 0x0B2414);
  for (size_t i = 0; i < L.size() && i < 5; i++) glyphs(px, 2, (int)i * 8, L[i], (i == 3 && L[i] != "SYSTEMS OK" && L[i] != "SYSTEMS DOWN") ? 0xFF3B30 : 0x39FF6A);
  return px;
}

std::vector<u8> paintPower(const std::vector<Bar>& B) {
  auto px = blank(0x1A0F00, 0x2A1800);
  for (size_t i = 0; i < B.size(); i++) {
    const int y = 2 + (int)i * 10;
    glyphs(px, 2, y, B[i].label, 0xFFB000);
    const int x0 = 20, x1 = TW - 2, fill = x0 + (int)std::lround((x1 - x0) * B[i].v);
    for (int yy = y + 1; yy < y + 7; yy++) for (int x = x0; x < x1; x++) {
      const bool on = x < fill, edge = yy == y + 1 || yy == y + 6 || x == x0 || x == x1 - 1;
      const u32 c = on ? ((x - x0) % 4 == 3 ? 0xB06A00 : 0xFFB000) : edge ? 0x8A5A00 : 0x1A0F00;
      u8* d = &px[((size_t)yy * TW + x) * 4]; d[0] = c >> 16 & 255; d[1] = c >> 8 & 255; d[2] = c & 255;
    }
  }
  return px;
}

// the system map: the sun in the middle, each world on its orbit where it is now (sizes by the square root of their
// distances, so the inner worlds don't crowd), moons by their worlds, the ship a bright blip at its world or along its
// course, the course dashed to where it's going; the place it's at, or going to, written along the top
std::string mapKey(Level& lv) {
  const json& sh = lv.info.data.value("ship", json::object());
  std::string to = shipInTransit(lv) && sh.contains("travel") ? sh["travel"].value("to", std::string()) : std::string();
  return shipOrbitKey(lv) + ">" + to + "@" + std::to_string((long long)(nowSeconds() * 2.0)) + (shipInTransit(lv) ? std::to_string((int)shipTransitLeft(lv)) : std::string());
}
std::vector<u8> paintMap(Level& lv) {
  auto px = blank(0x050B14, 0x081220);
  auto put = [&](int x, int y, u32 c) { if (x < 0 || y < 0 || x >= TW || y >= TH) return; u8* d = &px[((size_t)y * TW + x) * 4]; d[0] = c >> 16 & 255; d[1] = c >> 8 & 255; d[2] = c & 255; };
  const std::string here = shipOrbitKey(lv);
  const SystemModel* S = systemOfPlace(here);
  const json& sh = lv.info.data.value("ship", json::object());
  const bool moving = shipInTransit(lv);
  const std::string to = moving && sh.contains("travel") ? sh["travel"].value("to", std::string()) : std::string();
  const std::string toName = shortPlace(to);
  glyphs(px, 2, 0, upper(moving ? "TO " + toName : "AT " + shortPlace(shipOrbitKey(lv))), moving ? 0x39FF6A : 0x8FD6FF);
  if (!S) return px;
  const auto pos = systemPositions(*S, lv.info);
  double amax = 1e-9; for (size_t i = 0; i < S->bodies.size(); i++) if (S->bodies[i].parent < 0) amax = std::max(amax, glm::length(glm::dvec2(pos[i])));
  const vec2 C(TW * 0.5f, 9 + (TH - 9) * 0.5f); const float R = (TH - 11) * 0.5f;
  auto at = [&](glm::dvec3 p) { const double L = glm::length(glm::dvec2(p)); const double k = L > 1e-12 ? std::sqrt(L / amax) * R / L : 0; return C + vec2((float)(p.x * k), (float)(-p.y * k)); };
  for (size_t i = 0; i < S->bodies.size(); i++) if (S->bodies[i].parent < 0) {   // the orbits, dotted
    const float r = glm::length(at(pos[i]) - C);
    for (int a = 0; a < 64; a += 2) put((int)std::lround(C.x + std::cos(a * 0.0982f) * r), (int)std::lround(C.y + std::sin(a * 0.0982f) * r), 0x1E5A80);
  }
  for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) put((int)C.x + dx, (int)C.y + dy, dx || dy ? 0xFF9A3C : 0xFFF0C8);   // the sun
  auto bodyAt = [&](int i) { const SysBody& b = S->bodies[(size_t)i]; return b.parent < 0 ? at(pos[(size_t)i]) : at(pos[(size_t)b.parent]) + vec2(2, -1); };
  for (size_t i = 0; i < S->bodies.size(); i++) {
    const vec2 q = bodyAt((int)i); const vec3 c = S->bodies[i].look.col[0];
    const u32 col = (u32)std::clamp((int)(c.x * 255), 40, 255) << 16 | (u32)std::clamp((int)(c.y * 255), 40, 255) << 8 | (u32)std::clamp((int)(c.z * 255), 40, 255);
    put((int)q.x, (int)q.y, col); if (S->bodies[i].parent < 0) { put((int)q.x + 1, (int)q.y, col); put((int)q.x, (int)q.y + 1, col); put((int)q.x + 1, (int)q.y + 1, col); }
  }
  const int hi = S->find(here), ti = to.empty() ? -1 : S->find(to);
  vec2 ship = hi >= 0 ? bodyAt(hi) + vec2(0, -3) : C;
  if (moving && ti >= 0) {   // along the course, so far as it has come; the rest dashed
    const vec2 from = ship, dest = bodyAt(ti);
    const float total = sh["travel"].value("cruise", 1.0f), f = std::clamp(1.f - shipTransitLeft(lv) / std::max(1.f, total), 0.f, 1.f);
    const int n = (int)glm::length(dest - from) + 1;
    for (int k = 0; k <= n; k++) { const vec2 q = glm::mix(from, dest, k / (float)n); if ((k / 2) % 2 == 0 || k / (float)n < f) put((int)q.x, (int)q.y, k / (float)n < f ? 0x39FF6A : 0x1E8A3A); }
    ship = glm::mix(from, dest, f);
  }
  const bool blink = ((long long)(nowSeconds() * 3.0)) % 2 == 0;
  for (auto [dx, dy] : {std::pair{0, 0}, {1, 0}, {-1, 0}, {0, 1}, {0, -1}}) put((int)ship.x + dx, (int)ship.y + dy, (dx || dy) ? (blink ? 0xFFB45C : 0x8A5A00) : 0xFFFFFF);
  return px;
}

// the ship's log on a wall terminal: the systems' routine checks scrolling up, a line a second, the newest at the bottom with
// a blinking cursor; a fault named in red; without power only the cursor
const char* const LOG_LINES[] = {"DIAG BUS 1  OK", "COOLANT    71%", "HULL TEMP  OK", "NAV SYNC  ....", "O2 MIX     21%", "CELL BAL   OK",
                                 "AUX PWR  STBY", "SCAN SWEEP", "GYRO TRIM  OK", "COMMS  QUIET", "FILTER 3   OK", "PUMP 2     OK",
                                 "SEALS      OK", "GRAV TRIM  OK", "LOG ROTATE", "RAD  NOMINAL"};
constexpr int LOG_N = (int)(sizeof(LOG_LINES) / sizeof(LOG_LINES[0]));
// the ship's mind on the wall terminal by the pad (sim/ship_mind.h), on the reserve cells: asleep, asking to be rebooted;
// a line just said (for 15 seconds), its name over the line typed out at its speed, wrapped to the screen
struct MindPic { bool on = false; std::vector<std::string> rows; };
MindPic mindPic(Level& lv) {
  MindPic m;
  if (!lv.info.rules.is_object() || !lv.info.rules.value("shipStart", false)) return m;
  const MindView v = shipMindView(lv);
  static int seenId = -1; static double seenAt = 0;
  if (v.id != seenId) { seenId = v.id; seenAt = nowSeconds(); }
  const double age = nowSeconds() - seenAt;
  if (v.awake && !(v.talking && (age < 15 || v.more))) return m;
  m.on = true;
  if (!v.awake && !v.talking) { m.rows = {"SYSTEM DOWN", "", "PLEASE REBOOT"}; return m; }
  m.rows.push_back(upper(v.name) + ":");
  std::string t = v.text.substr(0, std::min(v.text.size(), (size_t)std::max(0.0, age * v.cps)));
  std::string row, word;
  for (size_t i = 0; i <= t.size() && m.rows.size() < 5; i++) {   // (a word at a time, 15 to a row; "$ ..." left off)
    const bool end = i == t.size() || t[i] == '\n' || t[i] == ' ';
    if (!end) { word += t[i]; continue; }
    if (word.rfind("$", 0) == 0 && row.empty() && m.rows.size() == 1) { while (i < t.size() && t[i] != '\n') i++; word.clear(); continue; }
    if (word != ">") { if (!row.empty() && row.size() + 1 + word.size() > 15) { m.rows.push_back(row); row.clear(); } row += (row.empty() ? "" : " ") + word; }
    word.clear();
    if (i < t.size() && t[i] == '\n' && !row.empty()) { m.rows.push_back(row); row.clear(); }
  }
  if (!row.empty() && m.rows.size() < 5) m.rows.push_back(row);
  if (m.rows.size() > 5) m.rows.resize(5);
  for (std::string& r : m.rows) r = upper(r);
  return m;
}
std::string logKey(Level& lv) {
  const json& sh = lv.info.data.value("ship", json::object());
  if (const MindPic m = mindPic(lv); m.on) { std::string k = "mind" + std::to_string((long long)(nowSeconds() * 2.0) % 2); for (auto& r : m.rows) k += "|" + r; return k; }
  return std::to_string(sh.value("power", false)) + shipFaultKind(lv) + "@" + std::to_string((long long)(nowSeconds() * 2.0));
}
std::vector<u8> paintLog(Level& lv) {
  auto px = blank(0x06140B, 0x0B2414);
  const json& sh = lv.info.data.value("ship", json::object());
  const long long t2 = (long long)(nowSeconds() * 2.0);   // (half seconds: the cursor blinks, the lines move every other)
  const bool cursor = t2 % 2 == 0;
  if (const MindPic m = mindPic(lv); m.on) {
    for (size_t i = 0; i < m.rows.size(); i++) glyphs(px, 2, (int)i * 8, m.rows[i] + (i + 1 == m.rows.size() && cursor ? "_" : ""), i == 0 ? 0x8CFFA8 : 0xD8FFE4);
    return px;
  }
  if (!sh.value("power", false)) { if (cursor) glyphs(px, 2, 32, "_", 0x39FF6A); return px; }
  const long long first = t2 / 2;
  for (int i = 0; i < 4; i++) glyphs(px, 2, i * 8, "> " + std::string(LOG_LINES[(first + i) % LOG_N]), i == 3 ? 0x8CFFA8 : 0x39FF6A);
  const std::string f = shipFaultKind(lv);
  glyphs(px, 2, 32, f.empty() ? std::string(cursor ? "> _" : "> ") : upper("! FAULT " + (f == "coil" ? std::string("drive") : f == "leak" ? std::string("fuel") : f)), f.empty() ? 0x39FF6A : 0xFF3B30);
  return px;
}

// a ship computer's monitor while the computer runs nothing (its program's picture is render/monitor_layer.cpp's): the
// machine waiting, a cursor blinking; dark without power
std::vector<u8> paintIdle(bool cursor) {
  auto px = blank(0x06140B, 0x0B2414);
  glyphs(px, 2, 0, "SHIP COMPUTER", 0x39FF6A); glyphs(px, 2, 8, "64K WORDS  OK", 0x1E8A3A); glyphs(px, 2, 16, "PROGRAM  HELD", 0x1E8A3A);
  glyphs(px, 2, 24, "READY.", 0x39FF6A); glyphs(px, 2, 32, cursor ? "> _" : "> ", 0x8CFFA8);
  return px;
}

// ---- the holo displays: line light on clear glass (a picture with no ground: its clear texels are cut away, render/
// content_draw), live from the game
std::vector<u8> clearPic() { return std::vector<u8>((size_t)TW * TH * 4, 0); }
void hline(std::vector<u8>& px, int x0, int x1, int y, u32 c) { for (int x = std::max(0, x0); x <= std::min(TW - 1, x1); x++) if (y >= 0 && y < TH) { u8* d = &px[((size_t)y * TW + x) * 4]; d[0] = c >> 16 & 255; d[1] = c >> 8 & 255; d[2] = c & 255; d[3] = 255; } }
void vline(std::vector<u8>& px, int x, int y0, int y1, u32 c) { for (int y = std::max(0, y0); y <= std::min(TH - 1, y1); y++) if (x >= 0 && x < TW) { u8* d = &px[((size_t)y * TW + x) * 4]; d[0] = c >> 16 & 255; d[1] = c >> 8 & 255; d[2] = c & 255; d[3] = 255; } }
void frameRect(std::vector<u8>& px, int x0, int y0, int x1, int y1, u32 c) { hline(px, x0, x1, y0, c); hline(px, x0, x1, y1, c); vline(px, x0, y0, y1, c); vline(px, x1, y0, y1, c); }
void glyphsA(std::vector<u8>& px, int x0, int y0, const std::string& s0, u32 rgb) {   // (glyphs on clear glass: lit texels opaque)
  const std::string s = fitLine(s0, x0);
  for (size_t i = 0; i < s.size() && x0 + (int)i * 4 < TW; i++) {
    const int ch = (unsigned char)s[i] & 0x7f;
    const u16 c0 = SHIPCOMP_FONT[ch * 2], c1 = SHIPCOMP_FONT[ch * 2 + 1];
    const u8 cols[4] = {(u8)(c0 >> 8), (u8)(c0 & 255), (u8)(c1 >> 8), (u8)(c1 & 255)};
    for (int x = 0; x < 4; x++) for (int y = 0; y < 8; y++) if (cols[x] >> y & 1) hline(px, x0 + (int)i * 4 + x, x0 + (int)i * 4 + x, y0 + y, rgb);
  }
}
// the world below, scanned: its name, its kind, its gravity and air, its heat by day and night, its radiation; a globe
// turning beside it
std::string scanKey(Level& lv) { return shipOrbitKey(lv) + (shipInTransit(lv) ? "~" : "") + "@" + std::to_string((long long)(nowSeconds() * 3.0) % 12); }
std::vector<u8> paintScan(Level& lv) {
  auto px = clearPic();
  const u32 C = 0x8FD6FF, D = 0x2FA8FF;
  frameRect(px, 0, 0, TW - 1, TH - 1, D);
  if (shipInTransit(lv)) { glyphsA(px, 3, 3, "SCAN", C); glyphsA(px, 3, 13, "UNDER WAY", D); glyphsA(px, 3, 23, "NO TARGET", D); return px; }
  const std::string key = shipOrbitKey(lv);
  const BodyCard* b = bodyCard(key);
  glyphsA(px, 3, 2, upper("SCAN " + shortPlace(key)).substr(0, 15), C);
  if (b) {
    char l1[24], l2[24], l3[24];
    std::snprintf(l1, sizeof l1, "G %.1f %s", b->gravity, b->air == "breathable" ? "AIR OK" : b->air == "thin" ? "AIR THIN" : b->air == "poison" ? "AIR BAD" : "NO AIR");
    std::snprintf(l2, sizeof l2, "T %d/%dC", (int)std::lround(b->tempDay), (int)std::lround(b->tempNight));
    std::snprintf(l3, sizeof l3, "RAD %d", b->rad);
    glyphsA(px, 3, 11, upper(b->kind).substr(0, 9), D); glyphsA(px, 3, 20, l1, C); glyphsA(px, 3, 29, std::string(l2) + " " + l3, C);
  }
  // a globe turning top right: a ring and its meridian sweeping round
  const int cx = TW - 9, cy = 9, r = 6; const float t = (float)std::fmod(nowSeconds(), 4.0) / 4.f * 6.2832f;
  for (int a = 0; a < 40; a++) { const float q = a * 6.2832f / 40; hline(px, cx + (int)std::lround(std::cos(q) * r), cx + (int)std::lround(std::cos(q) * r), cy + (int)std::lround(std::sin(q) * r), D); }
  for (int a = 0; a < 20; a++) { const float q = a * 3.1416f / 20 - 1.5708f; const int x = cx + (int)std::lround(std::cos(t) * std::cos(q) * r), y = cy + (int)std::lround(std::sin(q) * r); hline(px, x, x, y, C); }
  return px;
}
// the ship's systems: the ship's plan drawn in line, its eight repairs along it, each lit green when mended and red while
// burnt out, the count under it
const json& repairList() { static const json R = [] { auto j = readJson(dataDir() / "space" / "repairs.json"); return j && j->contains("repairs") ? (*j)["repairs"] : json::array(); }(); return R; }
std::string systemsKey(Level& lv) { const json& sh = lv.info.data.value("ship", json::object()); return std::to_string(sh.value("level", 0)) + (sh.value("power", false) ? "p" : "") + shipFaultKind(lv) + "@" + std::to_string((long long)(nowSeconds() * 2.0) % 2); }
std::vector<u8> paintSystems(Level& lv) {
  auto px = clearPic();
  const json& sh = lv.info.data.value("ship", json::object());
  const int level = sh.value("level", 0); const bool blink = (long long)(nowSeconds() * 2.0) % 2 == 0;
  const u32 V = 0xC478FF, Vd = 0x7A40C0;
  frameRect(px, 0, 0, TW - 1, TH - 1, Vd);
  glyphsA(px, 3, 2, sh.value("power", false) ? "SHIP SYSTEMS" : "SYSTEMS DOWN", V);
  // the plan: a long body, the nose to the left, the engine block to the right (the scout's sections)
  frameRect(px, 10, 15, 50, 25, V); hline(px, 4, 10, 18, V); hline(px, 4, 10, 22, V); vline(px, 4, 18, 22, V); frameRect(px, 50, 13, 58, 27, V);
  const json& R = repairList();
  for (int i = 0; i < (int)R.size() && i < 8; i++) {
    const int x = 13 + i * 5, y = i % 2 ? 22 : 18;
    const bool ok = i < level; const u32 c = ok ? 0x39FF6A : (blink ? 0xFF3B30 : 0x8A1A14);
    hline(px, x, x + 2, y, c); hline(px, x, x + 2, y + 1, c);
  }
  glyphsA(px, 3, 30, "REPAIRS " + std::to_string(level) + "/" + std::to_string(std::max<int>(8, (int)R.size())), V);
  return px;
}
// the fabricator at work: its power (it runs once the couplings are mended), the part the next repair wants, a bar sweeping
std::string fabKey(Level& lv) { const json& sh = lv.info.data.value("ship", json::object()); return std::to_string(sh.value("level", 0)) + (sh.value("power", false) ? "p" : "") + "@" + std::to_string((long long)(nowSeconds() * 4.0) % 16); }
std::vector<u8> paintFab(Level& lv) {
  auto px = clearPic();
  const json& sh = lv.info.data.value("ship", json::object());
  const int level = sh.value("level", 0); const bool power = sh.value("power", false);
  const u32 C = 0x8FD6FF, D = 0x2FA8FF;
  frameRect(px, 0, 0, TW - 1, TH - 1, D);
  glyphsA(px, 3, 2, "FABRICATOR", C);
  glyphsA(px, 3, 11, !power ? "NO POWER" : level >= 1 ? "READY" : "LOW POWER", power && level >= 1 ? 0x39FF6A : 0xFFB45C);
  const json& R = repairList();
  std::string next = level < (int)R.size() ? R[level].value("part", std::string()) : std::string();
  if (const ItemDef* d = next.empty() ? nullptr : reg().item(next)) next = d->name;
  glyphsA(px, 3, 20, upper(next.empty() ? std::string("ALL MENDED") : "NEXT " + next).substr(0, 15), D);
  const int sweep = (int)((long long)(nowSeconds() * 4.0) % 16);
  frameRect(px, 3, 30, TW - 4, 35, D); if (power) for (int x = 4; x < 4 + sweep * 3 && x < TW - 4; x++) for (int y = 31; y <= 34; y++) hline(px, x, x, y, C);
  return px;
}

struct Tex { GLuint tex = 0; std::string key; };

class ShipScreensLayer : public RenderLayer {
public:
  const char* name() const override { return "ship screens"; }
  int order() const override { return 114; }
  void drawOpaque(GameSession& s, const FrameCtx& f) override {
    if (!s.player || !s.level) return;
    World& w = s.world();
    const Registry& R = reg();
    if (kinds.empty()) {   // which blocks are live screens, and of what (a prop with screens: on its screens, each its own)
      kinds.assign(R.blocks.size(), 0); propOf.assign(R.blocks.size(), std::string()); propKinds.assign(R.blocks.size(), 0);
      for (size_t i = 1; i < R.blocks.size(); i++) {
        const std::string k = R.blocks[i].str("shipScreen"), lp = R.blocks[i].str("lowpoly");
        u16 mask = 0; for (const PropScreen& sc : propScreens(lp)) if (sc.kind >= 1 && sc.kind <= 8) mask |= (u16)(1u << sc.kind);
        if (mask) { kinds[i] = PROP; propOf[i] = lp; propKinds[i] = mask; }
        else kinds[i] = k == "status" ? 1 : k == "power" ? 2 : 0;
      }
    }
    if (frameNo++ % SCAN_EVERY == 0) {
      found.clear();
      const ivec3 c = ivec3(glm::floor(vec3(s.player->pos)));
      for (int x = c.x - SCAN_R; x <= c.x + SCAN_R; x++) for (int z = c.z - SCAN_R; z <= c.z + SCAN_R; z++) for (int y = c.y - SCAN_R; y <= c.y + SCAN_R; y++) {
        const BlockId b = w.getBlock(x, y, z);
        if (b < kinds.size() && kinds[b]) found.push_back({ivec3(x, y, z), kinds[b]});
      }
    }
    if (found.empty()) return;
    Level& lv = *s.level;
    u16 want = 0;   // the pictures the screens about need
    for (auto& [fp, fk] : found) { const BlockId fb = w.getBlock(fp.x, fp.y, fp.z); want |= fk == PROP ? (fb < propKinds.size() ? propKinds[fb] : 0) : (u16)(1u << fk); }
    std::string keys[9];
    const bool power = lv.info.data.value("ship", json::object()).value("power", false);
    const bool cursor = (long long)(nowSeconds() * 2.0) % 2 == 0;
    if (want & 2) for (auto& l : statusLines(lv)) keys[1] += l + "\n";
    if (want & 4) for (auto& b : powerBars(lv)) keys[2] += b.label + std::to_string((int)(b.v * 100)) + ";";
    if (want & 8) keys[3] = mapKey(lv);
    if (want & 16) keys[4] = logKey(lv);
    if (want & 32) keys[5] = cursor ? "idle*" : "idle";
    if (want & 64) keys[6] = scanKey(lv);
    if (want & 128) keys[7] = systemsKey(lv);
    if (want & 256) keys[8] = fabKey(lv);
    for (int k = 1; k <= 8; k++) if ((want & (1u << k)) && (tex[k].key != keys[k] || !tex[k].tex)) {
      auto px = k == 1 ? paintStatus(statusLines(lv)) : k == 2 ? paintPower(powerBars(lv)) : k == 3 ? paintMap(lv) : k == 4 ? paintLog(lv) : k == 5 ? paintIdle(cursor)
              : k == 6 ? paintScan(lv) : k == 7 ? paintSystems(lv) : paintFab(lv);
      if (tex[k].tex) updateTexRGBA(tex[k].tex, TW, TH, px.data(), false); else tex[k].tex = makeTexRGBA(TW, TH, px.data(), true, false);
      tex[k].key = keys[k];
    }
    ContentDraw& cd = contentDraw();
    bool begun = false;
    static const float ANG[4] = {0.f, PI * 0.5f, PI, -PI * 0.5f};   // (a front picture's face: +z, +x, -z, -x: render/mesher.cpp FACING_FACE)
    for (auto& [p, k] : found) {
      if (w.getBlock(p.x, p.y, p.z) >= kinds.size() || kinds[w.getBlock(p.x, p.y, p.z)] != k) continue;   // (gone since the scan)
      const vec3 rel = f.cam.rel(glm::dvec3(p.x, p.y, p.z));
      if (!f.cam.frustum.sphere(rel + vec3(0.5f), 1.f)) continue;
      if (k == PROP) {   // a prop's screens (the helm console's monitors, a kiosk's, a terminal's): each its own picture, where they are
        const BlockId pb = w.getBlock(p.x, p.y, p.z);
        const WorldShapeNb nb(w, p.x, p.y, p.z);
        const mat4 cell = glm::translate(mat4(1), f.cam.rel(glm::dvec3(p.x, p.y, p.z))) * propCellMatrix(w.placeRec(p.x, p.y, p.z), sinkOffset(pb, nb), propMeta(R.blocks[pb].has("facing6"), w.getMeta(p.x, p.y, p.z)));
        int si = -1;
        for (const PropScreen& sc : propScreens(propOf[pb])) {
          si++;
          if (worldScreenCovers(p, si)) continue;   // (shown live with its apps: ui/world_screens.h)
          if (sc.kind < 1 || sc.kind > 8 || !tex[sc.kind].tex) continue;
          if (sc.kind == 5) {   // (a monitor: waiting only while its computer shows nothing, and only with power)
            const json* e = w.blockEntity(p.x, p.y, p.z);
            if (!power || (e && e->value("on", false))) continue;
          }
          mat4 F(1); F[0] = vec4(sc.right * 2.f, 0); F[1] = vec4(sc.up * 2.f, 0); F[2] = vec4(glm::normalize(glm::cross(sc.right, sc.up)), 0); F[3] = vec4(sc.c, 1);
          if (!begun) { if (!cd.begin(f, f.cam.viewProj)) return; begun = true; }
          cd.picture(tex[sc.kind].tex, cell * F, vec4(0, 0, 1, 1), vec4(1), vec2(1, 1), false);
        }
        continue;
      }
      if (worldScreenCovers(p, 0)) continue;
      const int meta = w.getMeta(p.x, p.y, p.z) & 3;
      const vec3 n(std::sin(ANG[meta]), 0, std::cos(ANG[meta]));
      if (glm::dot(-(rel + vec3(0.5f) + n * 0.5f), n) < 0) continue;   // (seen from behind)
      mat4 m = glm::translate(mat4(1), rel + vec3(0.5f, 0.5f + 1.f / 32, 0.5f));   // (the screen sits a pixel above the middle)
      m = glm::rotate(m, ANG[meta], vec3(0, 1, 0));
      m = glm::translate(m, vec3(0, 0, 0.5f + 0.003f));
      m = glm::scale(m, vec3(26.f / 32, 22.f / 32, 1));   // (the dark screen in the block's picture: 26 x 22 of its 32 x 32)
      if (!begun) { if (!cd.begin(f, f.cam.viewProj)) return; begun = true; }
      cd.picture(tex[k].tex, m, vec4(0, 0, 1, 1), vec4(1), vec2(1, 1), false);   // (a screen: its own light)
    }
    if (begun) cd.end();
  }
private:
  std::vector<u8> kinds;
  std::vector<std::string> propOf;   // a prop with screens: its name
  std::vector<u16> propKinds;        // ... and which pictures it shows (bit per kind)
  std::vector<std::pair<ivec3, u8>> found;
  Tex tex[9];
  static constexpr u8 PROP = 10;
  u64 frameNo = 0;
};

}  // namespace

void registerShipScreensLayer() { registerRenderLayer([](GameSession&) { return std::make_shared<ShipScreensLayer>(); }); }

} // namespace dq
