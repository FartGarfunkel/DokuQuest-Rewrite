// ui/hud.cpp — one player's heads-up display (ui/hud.js): hotbar, hearts (poisoned, chilled, withered),
// armour, air bubbles, XP bar and level, held-item name, toasts and pick-ups, boss bar, dimension name,
// F3 debug / FPS / coordinates, screen effects, damage numbers, name tags; the chat log and chat line
// (game/commands.js chatEls/openChat/submitChat), the death screen. Also the in-game keys that open menus.
#include "sim/ship_fly.h"
#include "sim/scanner.h"
#include "sim/ship_combat.h"
#include "sim/station_kind.h"
#include "sim/space_places.h"
#include "sim/trail.h"
#include "sim/far_sites.h"
#include "sim/suit.h"
#include "sim/jetpack.h"
#include "sim/multitool.h"
#include "core/tech_modules.h"
#include "sim/air_lines.h"
#include "core/tool_parts.h"
#include <map>
#include "sim/inventory.h"
#include "ui/ui.h"
#include "ui/world_screens.h"
#include "ui/visor_hud.h"
#include "sim/weather.h"
#include "sim/magic.h"
#include "sim/magic_data.h"
#include "sim/effects.h"
#include "sim/mob_combat.h"
#include "sim/atlas.h"
#include "sim/maps.h"
#include "render/map_render.h"
#include "ui/theme.h"
#include "ui/hud_combat.h"
#include "client/app.h"
#include "client/session.h"
#include "sim/commands.h"
#include "audio/audio.h"
#include <imgui.h>
#include <deque>
#include <imgui_stdlib.h>

namespace dq {
float g_minimapBottom = 0;   // where the minimap ends this frame (0 = not shown): the right-hand tracks line up under it

// ---- the movable HUD (the rearrangeable HUD): each piece drawn between hudPieceBegin/End is shifted by its offset in
//      settings extra "hudLayout" {piece: [fx, fy]} (fractions of the screen), and its box is kept for the editor
//      (ui/hud_edit.cpp) ----
std::map<std::string, std::pair<ImVec2, ImVec2>>& hudPieceBoxes() { static std::map<std::string, std::pair<ImVec2, ImVec2>> m; return m; }
ImVec2 hudPieceOffset(App& a, const std::string& piece) {
  const json& L = a.settings.extra.contains("hudLayout") ? a.settings.extra["hudLayout"] : json();
  if (!L.is_object() || !L.contains(piece) || !L[piece].is_array() || L[piece].size() < 2) return ImVec2(0, 0);
  return ImVec2(L[piece][0].get<float>() * (float)a.width, L[piece][1].get<float>() * (float)a.height);
}
static int hudPieceBegin(ImDrawList* dl) { return dl->VtxBuffer.Size; }
static void hudPieceEnd(App& a, ImDrawList* dl, int start, const char* piece) {
  ImVec2 off = hudPieceOffset(a, piece), lo(1e9f, 1e9f), hi(-1e9f, -1e9f);
  for (int i = start; i < dl->VtxBuffer.Size; i++) {
    ImDrawVert& v = dl->VtxBuffer[i];
    v.pos.x += off.x; v.pos.y += off.y;
    lo.x = std::min(lo.x, v.pos.x); lo.y = std::min(lo.y, v.pos.y); hi.x = std::max(hi.x, v.pos.x); hi.y = std::max(hi.y, v.pos.y);
  }
  if (hi.x > lo.x) hudPieceBoxes()[piece] = {lo, hi};
}
using namespace ui;

bool localRespawn(GameSession& s, Player& p);   // client/play.h (its header and this file's sim headers clash)
namespace {
struct Toast { std::string text, kind; double t; double life; std::string pickId; int pickN = 0; };
struct ChatLine { std::string text, kind; double t; };
struct Floater { vec3 pos; std::string text; u32 rgb; float life; };
struct Caption { std::string text; vec3 pos; bool at; double t; };
static int who() { return app().session ? clampv(app().session->cur, 0, 3) : 0; }   // which split-screen person is selected (0 when playing alone)
struct HudState {
  std::deque<Toast> toasts;
  std::deque<ChatLine> chat;
  std::vector<std::string> history;
  std::vector<Floater> floaters;
  std::deque<Caption> captions;   // the sounds about you (settings.captions)
  double chatClosedAt = -100, chatShowUntil = -100;
  u64 menuFrame_[4] = {0, 0, 0, 0};   // per split-screen person; the last frame a menu was on screen: the key that shut it must not open one again in the same frame
  bool chatOpen = false;
  std::string dimName; double dimAt = -100;
  bool saving = false; double savingOff = -100;
  std::string heldId, heldName; double heldAt = -100; int lastSel = -1;
  std::string spellSeen; double spellAt = -100; float manaSeen = -1;   // the spell label shows a while after a change or a cast
  double dbgT = 0; std::string dbgText;
  bool deathShown_[4] = {false, false, false, false};   // per split-screen person
};
HudState& H() { static HudState h; return h; }
double now() { return app().time; }
}

void drawMenuToasts(App& a) {
  auto& h = H();
  while (!h.toasts.empty() && now() - h.toasts.front().t > h.toasts.front().life + 0.45) h.toasts.pop_front();
  if (h.toasts.empty()) return;
  ImDrawList* dl = ImGui::GetForegroundDrawList();
  const float z = Z(), vw = (float)a.width / std::max(0.1f, z), k = 14.f / 15.f;
  const float maxW = std::min(420.f, vw * 0.6f) * z - 23 * z;
  float y = 12 * z;
  for (auto& t : h.toasts) {
    const double age = now() - t.t;
    const float al = age < 0.2 ? (float)(age / 0.2) : age > t.life ? std::max(0.f, 1 - (float)((age - t.life) / 0.4)) : 1.f;
    const ImVec2 ts = textSize(F_BODY, t.text.c_str(), maxW, k);
    const ImVec2 p0(12 * z, y), p1(p0.x + ts.x + 23 * z, p0.y + ts.y + 10 * z);
    const ImU32 bar = t.kind == "good" ? col::xp : t.kind == "warn" || t.kind == "bad" ? col::bad : IM_COL32(120, 230, 255, 255);
    dl->AddRectFilled(p0, p1, withAlpha(IM_COL32(6, 30, 70, 225), al), 5 * z);
    glowRect(dl, p0, p1, 5 * z, withAlpha(IM_COL32(110, 215, 255, 210), al), std::max(1.f, z), 2 * z);
    dl->AddRectFilled(ImVec2(p0.x + 3 * z, p0.y + 4 * z), ImVec2(p0.x + 6 * z, p1.y - 4 * z), withAlpha(bar, al), 1.5f * z);
    text(dl, F_BODY, p0 + ImVec2(13, 5) * z, withAlpha(GLASS_TEXT, al), t.text.c_str(), maxW, k);
    y = p1.y + 6 * z;
  }
}

void hudToast(const std::string& text, const std::string& kind) {
  auto& t = H().toasts;
  t.push_back({text, kind, now(), kind == "boss" ? 4.2 : kind == "whisper" ? 2.6 : kind == "hint" ? 8.0 : 2.8});   // (a first-time hint: time to read it, sim/guidance.h)
  while (t.size() > 5) t.pop_front();
}
void hudPickup(const std::string& id, int n) {
  const ItemDef* d = reg().item(id); if (!d) return;
  auto& t = H().toasts;
  for (auto it = t.rbegin(); it != t.rend(); ++it) if (it->pickId == id && now() - it->t < 1.5) {
    it->pickN += n; it->t = now(); it->text = "+" + std::to_string(it->pickN) + " " + d->name; return;
  }
  Toast x{"+" + std::to_string(n) + " " + d->name, d->has("rarity") ? "rare" : "", now(), 2.2, id, n};
  t.push_back(x);
  while (t.size() > 5) t.pop_front();
}
void chatLine(const std::string& text, const std::string& kind) {
  auto& h = H();
  for (auto& line : splitStr(text, '\n')) h.chat.push_back({line, kind, now()});
  while (h.chat.size() > 60) h.chat.pop_front();
  h.chatShowUntil = now() + 9;
}
void hudDimName(const std::string& name) { H().dimName = name; H().dimAt = now(); }
void hudFloatText(vec3 pos, const std::string& text, u32 rgb) {
  auto& f = H().floaters; f.push_back({pos, text, rgb, 1.1f});
  if (f.size() > 24) f.erase(f.begin());
}
void hudCaption(const std::string& text, vec3 pos, bool positional) {
  if (text.empty()) return;
  auto& c = H().captions;
  for (auto& q : c) if (q.text == text) { q.pos = pos; q.at = positional; q.t = now(); return; }   // the same sound again: freshened
  c.push_back({text, pos, positional, now()});
  while (c.size() > 6) c.pop_front();
}
void hudSaving(bool on) { H().saving = on; if (!on) H().savingOff = now() + 0.6; }

void hudInitEvents(App& a) {
  auto str = [](const json& j, size_t i) { return i < j.size() && j[i].is_string() ? j[i].get<std::string>() : std::string(); };
  // [text, kind] from the app and mods. The game's own toasts also go out on this bus as [player, text, kind] (sim/gameplay.cpp
  // toast(), for mods to hear) and already reached the HUD through Level::fx: shown here too, the player's name popped up
  // as a toast of its own (a "Wanderer" under every "You died")
  a.events.on("toast", [str](const json& j) { if (j.size() >= 3) return true; hudToast(str(j, 0), str(j, 1)); return true; }, -100);
  a.events.on("pickup", [str](const json& j) { if (j.size() > 1 && j[1].is_number()) hudPickup(str(j, 0), j[1].get<int>()); return true; }, -100);
  a.events.on("chatLine", [str](const json& j) { chatLine(str(j, 0), str(j, 1)); return true; }, -100);
  a.events.on("dimName", [str](const json& j) { hudDimName(str(j, 0)); return true; }, -100);
  a.events.on("saving", [](const json& j) { hudSaving(!j.empty() && j[0].is_boolean() && j[0].get<bool>()); return true; }, -100);
  a.events.on("floatText", [str](const json& j) {
    if (j.size() < 4) return true;
    std::string c = str(j, 4); u32 rgb = c.size() == 7 ? (u32)std::strtoul(c.c_str() + 1, nullptr, 16) : 0xffffff;
    hudFloatText(vec3(j[0].get<float>(), j[1].get<float>(), j[2].get<float>()), str(j, 3), rgb); return true; }, -100);
}

// ---- the chat line ----------------------------------------------------------------------------------------
class ChatScreen : public Screen {
public:
  explicit ChatScreen(std::string p) : buf(std::move(p)) {}
  std::string buf; int hist = -1; bool first = true, refocus = false;
  const char* id() const override { return "chat"; }
  bool pausesGame() const override { return false; }
  void onOpen(App& a) override { H().chatOpen = true; }
  void onClose(App& a) override { H().chatOpen = false; H().chatClosedAt = now(); H().chatShowUntil = now() + 9; }
  void submit(App& a, const std::string& t) {
    auto& h = H().history; h.push_back(t); if (h.size() > 40) h.erase(h.begin());
    if (!a.session || !a.session->player) return;
    // a /command runs (its reply comes back through Level::fx->message) or the line is said to everyone
    submitChat(*a.session->level, a.session->player, t);
  }
  // Tab: complete a command name, or an item name in its arguments (commands.js completeChat)
  static std::string complete(const std::string& v) {
    if (!startsWith(v, "/")) return v;
    auto parts = splitStr(v, ' ');
    if (parts.size() <= 1) {
      std::string slash = startsWith(v, "//") ? "//" : "/", want = toLower(v.substr(slash.size()));
      std::vector<std::string> names;
      for (auto& c : allChatCommands()) if (startsWith(c.name, want)) names.push_back(c.name);
      if (names.size() == 1) return slash + names[0] + " ";
      if (names.size() > 1) { std::string l; for (auto& n : names) l += (l.empty() ? "" : "  ") + slash + n; chatLine(l, "dim"); }
      return v;
    }
    std::string last = toLower(parts.back());
    if (last.empty()) return v;
    std::vector<std::string> keys;
    for (auto& d : reg().items) if (startsWith(d.key, last)) { keys.push_back(d.key); if (keys.size() >= 12) break; }
    if (keys.size() == 1) { parts.back() = keys[0]; std::string o; for (auto& x : parts) o += (o.empty() ? "" : " ") + x; return o + " "; }
    if (!keys.empty()) { std::string l; for (auto& k : keys) l += (l.empty() ? "" : "  ") + k; chatLine(l, "dim"); }
    return v;
  }
  void draw(App& a) override {
    float z = Z(), W = (float)a.width, H0 = (float)a.height;
    float vw = W / z, vh = H0 / z;
    float slot = std::floor(clampv(std::min({(vw - 24) / 9.6f, (vh - 140) / 9.5f, 46.f}), 24.f, 46.f));
    float w = std::min(520.f, vw * 0.7f) * z, x = 10 * z, bottom = H0 - (slot * 2.6f + 40) * z;
    float ih = textSize(F_BODY, "Ag").y + 12 * z + 4 * z;
    {   // the emote picker: a row of faces to drop into the line
      static const char* EMOTES[] = {":)", ":D", ";)", ":P", ":(", ":O", "<3", "o/", "\\o/", "^_^", "T_T", "xD", ">:(", "-_-"};
      const float eh = textSize(F_SMALL, "Ag").y + 10 * z;
      ImGui::SetNextWindowPos(ImVec2(x, bottom - ih - eh - 4 * z)); ImGui::SetNextWindowSize(ImVec2(w, eh));
      ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0)); ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(3 * z, 0));
      ImGui::Begin("##emotes", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing);
      ImGui::PushFont(font(F_SMALL));
      ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(0, 0, 0, 150)); ImGui::PushStyleColor(ImGuiCol_ButtonHovered, IM_COL32(90, 60, 30, 220)); ImGui::PushStyleColor(ImGuiCol_Text, col::white);
      for (int i = 0; i < (int)(sizeof(EMOTES) / sizeof(*EMOTES)); i++) {
        if (i) ImGui::SameLine();
        ImGui::PushID(i);
        if (ImGui::Button(EMOTES[i], ImVec2(0, eh))) { if (!buf.empty() && buf.back() != ' ') buf += ' '; buf += EMOTES[i]; buf += ' '; refocus = true; }
        ImGui::PopID();
      }
      ImGui::PopStyleColor(3); ImGui::PopFont();
      ImGui::End(); ImGui::PopStyleVar(2);
    }
    ImGui::SetNextWindowPos(ImVec2(x, bottom - ih)); ImGui::SetNextWindowSize(ImVec2(w, ih));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin("##chat", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings);
    ImGui::PushFont(font(F_BODY));
    ImGui::PushStyleColor(ImGuiCol_FrameBg, IM_COL32(0, 0, 0, 184)); ImGui::PushStyleColor(ImGuiCol_Text, col::white);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8 * z, 6 * z)); ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 2 * z);
    if (first) { ImGui::SetKeyboardFocusHere(); ImGui::GetIO().InputQueueCharacters.resize(0); }   // the T or / that opened it isn't typed
    if (refocus) { refocus = false; ImGui::SetKeyboardFocusHere(); first = true; }   // back to the line after an emote, cursor at the end
    ImGui::SetNextItemWidth(w);
    auto cb = [](ImGuiInputTextCallbackData* d) -> int {
      auto* self = (ChatScreen*)d->UserData;
      if (d->EventFlag == ImGuiInputTextFlags_CallbackHistory) {
        auto& h = H().history; if (h.empty()) return 0;
        int i = self->hist < 0 ? (int)h.size() : self->hist;
        i = clampv(i + (d->EventKey == ImGuiKey_UpArrow ? -1 : 1), 0, (int)h.size());
        self->hist = i;
        d->DeleteChars(0, d->BufTextLen); if (i < (int)h.size()) d->InsertChars(0, h[i].c_str());
      }
      if (d->EventFlag == ImGuiInputTextFlags_CallbackCompletion) {
        std::string v(d->Buf, d->BufTextLen), c = complete(v);
        if (c != v) { d->DeleteChars(0, d->BufTextLen); d->InsertChars(0, c.c_str()); }
      }
      if (d->EventFlag == ImGuiInputTextFlags_CallbackAlways && self->first) { d->CursorPos = d->SelectionStart = d->SelectionEnd = d->BufTextLen; self->first = false; }
      return 0;
    };
    bool enter = ImGui::InputTextWithHint("##line", "Chat, or /command \xE2\x80\x94 /help for the list", &buf,
      ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_CallbackHistory | ImGuiInputTextFlags_CallbackCompletion | ImGuiInputTextFlags_CallbackAlways, cb, this);
    if (buf.size() > 256) buf.resize(256);
    ImGui::GetWindowDrawList()->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), col::line, 2 * z, 0, 2 * z);
    ImGui::PopStyleVar(2); ImGui::PopStyleColor(2); ImGui::PopFont();
    ImGui::End(); ImGui::PopStyleVar();
    if (enter) { std::string t = buf; a.popScreen(); if (!trimmed(t).empty()) submit(a, t); }
  }
  static std::string trimmed(const std::string& s) { size_t b = s.find_first_not_of(" \t"), e = s.find_last_not_of(" \t"); return b == std::string::npos ? "" : s.substr(b, e - b + 1); }
};
std::unique_ptr<Screen> makeChatScreen(const std::string& prefill) { return std::make_unique<ChatScreen>(prefill); }
void openChat(App& a, const std::string& prefill) { if (!a.topScreen()) a.pushScreen(makeChatScreen(prefill)); }

// ---- death ---------------------------------------------------------------------------------------------
class DeathScreen : public Screen {
public:
  DeathScreen(std::string c, int l) : cause(std::move(c)), level(l) {}
  std::string cause; int level; double openedAt = 0;
  const char* id() const override { return "death"; }
  bool pausesGame() const override { return false; }
  bool onBack(App&) override { return true; }
  void onOpen(App& a) override { openedAt = a.time; }
  void respawn(App& a) {
    if (!a.session || !a.session->player) { a.popScreen(); return; }
    Player& p = *a.session->player;
    // the sim's own respawn (sim/combat.cpp respawnPlayer): back to your bed in whatever realm it is (sim/beds.h: aboard the
    // ship wherever it has flown, on the Moon...), else the world's spawn on the home world; the rules and the event with it.
    // (It had set only the place, the realm left as it was: a bed aboard the ship put you at its spot on the Moon.)
    if (localRespawn(*a.session, p)) {}
    else if (a.events.emit("respawn", json::array({p.name}))) {   // (a mod may still take it: the plain fallback)
      p.dead = false; p.hp = p.maxHp; p.vel = vec3(0); p.fallDist = 0;
      p.pos = p.spawnPoint.y >= 0 ? p.spawnPoint : a.session->level->info.spawn;
    }
    H().deathShown_[who()] = false;
    a.popScreen();
  }
  // hardcore: one life. After it the world can only be watched (spectator, back where you fell) or left
  static bool graves(App& a) {   // (sim/corpse.h: the rule on, unless everything is kept anyway)
    if (!a.session || !a.session->level) return false;
    const json& r = a.session->level->info.rules;
    return !(r.is_object() && r.value("keepInventory", false)) && !(r.is_object() && r.contains("graves") && !r.value("graves", true));
  }
  static bool hardcore(App& a) { return a.session && a.session->level && a.session->level->info.rules.is_object() && a.session->level->info.rules.value("hardcore", false); }
  void spectate(App& a) {
    if (!a.session || !a.session->player) { a.popScreen(); return; }
    Player& p = *a.session->player;
    const vec3 at = p.pos;
    if (a.events.emit("respawn", json::array({p.name}))) { p.dead = false; p.hp = p.maxHp; p.vel = vec3(0); p.fallDist = 0; }
    p.mode = "spectator"; p.flying = true; p.pos = at + vec3(0, 1.5f, 0);
    p.data["hardcoreOver"] = true;
    H().deathShown_[who()] = false;
    a.popScreen();
  }
  void update(App& a, double) override {
    if (a.session && a.session->player && !a.session->player->dead) { H().deathShown_[who()] = false; a.popScreen(); return; }
    // controller players respawn with A after a short pause
    if (a.time - openedAt > 1.2 && a.input.usingPad() && a.input.pressed(Act::MenuOk)) { if (hardcore(a)) spectate(a); else respawn(a); }
  }
  void draw(App& a) override {
    float z = Z(), W = (float)a.width, H0 = (float)a.height;
    ImGui::GetBackgroundDrawList()->AddRectFilled(ImVec2(0, 0), ImVec2(W, H0), IM_COL32(90, 0, 0, 115));
    ImGui::SetNextWindowPos(ImVec2(W * 0.5f, H0 * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::Begin("##death", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float big = clampv(9 * W / z / 100.f, 40.f, 84.f) / fontPx(F_HUGE);
    const bool hc = hardcore(a);
    std::string note = hc ? "This was a hardcore world: there is no coming back. You can stay and watch it go on without you." : (graves(a) ? "Your body lies where you fell, holding what you carried: the death compass points to it. You keep level "
                                                            : "Your items were dropped where you fell. You keep level ") + std::to_string(level) + ".";
    float colW = std::max({textSize(F_HUGE, "You died", 0, big).x, textSize(F_BODY, cause.c_str()).x, textSize(F_MID, note.c_str()).x, 160 * z}) + 32 * z;
    auto centered = [&](FontId f, const char* t, ImU32 c, float k, ImU32 sh, ImVec2 off) {
      ImVec2 s = textSize(f, t, 0, k); ImVec2 p = ImGui::GetCursorScreenPos();
      ImVec2 q(p.x + (colW - s.x) * 0.5f, p.y);
      if (sh) text(dl, f, q + off, sh, t, 0, k);
      text(dl, f, q, c, t, 0, k);
      ImGui::Dummy(ImVec2(colW, s.y + 10 * z));
    };
    centered(F_HUGE, "You died", col::rgb(0xffd9d4), big, col::rgb(0x3a0000), ImVec2(0, 4 * z));
    centered(F_BODY, cause.c_str(), col::text, 1, 0, ImVec2());
    centered(F_MID, note.c_str(), col::muted, 1, 0, ImVec2());
    const char* main = hc ? "Spectate the world" : "Respawn";
    float bw = textSize(F_BODY, main).x + 40 * z;
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (colW - bw) * 0.5f);
    if (a.input.padCount() && ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
    if (button(main, BTN_PRIMARY, false, bw)) { if (hc) spectate(a); else respawn(a); }
    if (hc) {
      const float qw = textSize(F_BODY, "Title screen").x + 40 * z;
      ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (colW - qw) * 0.5f);
      if (button("Title screen", BTN_NORMAL, false, qw)) uiDefer([](App& app) { app.leaveWorld(true); });
    }
    ImGui::End();
  }
};
std::unique_ptr<Screen> makeDeathScreen(const std::string& cause, int level) { return std::make_unique<DeathScreen>(cause, level); }

// ---- the HUD layer ------------------------------------------------------------------------------------------
namespace {
int xpForLevel(int level) { return 12 + level * 6; }

// Level::fx messages (command replies, chat lines, server notices) reach this player's chat and toasts; every
// other effect goes on to whatever sink was there before (sounds, particles).
int gHudFx = 0;   // HudLayers alive (hudTakesMessages)

class HudFx : public LevelFx {
public:
  LevelFx* next = nullptr; u32 me = 0;
  void sound(const std::string& n, vec3 p, float r, float v, float pi) override { next->sound(n, p, r, v, pi); }
  void soundUi(u32 id, const std::string& n) override { next->soundUi(id, n); }
  void material(const std::string& m, const std::string& k, vec3 p) override { next->material(m, k, p); }
  void voice(const std::string& c, const std::string& k, vec3 p, float pi) override { next->voice(c, k, p, pi); }
  void particles(const std::string& k, vec3 p, int n, const json& e) override { next->particles(k, p, n, e); }
  void shake(u32 id, float s) override { next->shake(id, s); }
  void message(u32 id, const std::string& text, const std::string& kind) override {
    next->message(id, text, kind);
    if (id && id != me) return;
    if (kind.empty() || kind == "chat" || kind == "cmd" || kind == "ok" || kind == "err" || kind == "dim") chatLine(text, kind == "chat" || kind == "cmd" ? "" : kind);
    else hudToast(text, kind);
  }
};

class HudLayer : public RenderLayer {
public:
  explicit HudLayer(GameSession& s) : session(&s) {
    fx.next = s.level->fx; fx.me = s.player ? s.player->id : 0;
    s.level->fx = &fx; gHudFx++;
  }
  ~HudLayer() override { gHudFx--; if (session && session->level && session->level->fx == &fx) session->level->fx = fx.next; }
  GameSession* session; HudFx fx;
  const char* name() const override { return "hud"; }
  int order() const override { return 1000; }

  void update(GameSession& s, double dt) override {
    App& a = s.app; auto& h = H();
    if (!s.player) return;
    Player& p = *s.player;
    // the toasts and floaters age
    while (!h.toasts.empty() && now() - h.toasts.front().t > h.toasts.front().life + 0.45) h.toasts.pop_front();
    for (auto& f : h.floaters) { f.life -= (float)dt; f.pos.y += (float)dt * 0.8f; }
    h.floaters.erase(std::remove_if(h.floaters.begin(), h.floaters.end(), [](const Floater& f) { return f.life <= 0; }), h.floaters.end());
    // held-item name when the selection changes
    const ItemStack& held = p.inv[clampv(p.selected, 0, 8)];
    std::string hid = held.empty() ? "" : held.id;
    if (hid != h.heldId) { if (!hid.empty()) h.heldAt = now(); h.heldId = hid; }
    if (!held.empty() && now() - h.heldAt < 1.6) h.heldName = stackName(held);   // its own name: "Bronze Pickaxe", not "Pickaxe"
    // death
    if (p.dead && !h.deathShown_[who()]) {
      h.deathShown_[who()] = true;
      while (a.topScreen()) a.popScreen();
      a.pushScreen(makeDeathScreen(p.data.value("deathCause", std::string("You died")), p.level));
      return;
    }
    if (a.topScreen()) { h.menuFrame_[who()] = a.frame; return; }
    if (p.dead) return;
    // keys that open menus (local.js update). The screen's own update runs first, so E / M / the pad's Y that just closed
    // a menu is still "pressed" here: skip a frame, or the menu would open again at once (it looked like it never closed)
    if (a.frame <= h.menuFrame_[who()] + 1) return;
    Input& in = a.input;
    if (in.pressed(Act::Inventory)) { openInventory(a); return; }
    if (in.pressed(Act::Command)) { openChat(a, "/"); return; }
    if (in.pressed(Act::Chat)) { openChat(a, ""); return; }
    struct K { Act act; const char* tab; };
    for (K k : {K{Act::Map, "map"}, K{Act::Journal, "journal"}, K{Act::Skills, "skills"}, K{Act::Spellbook, "spells"}, K{Act::Stable, "stable"}})
      if (in.pressed(k.act)) for (auto& t : menuTabs()) if (t.key == k.tab && (!t.can || t.can(a))) { t.open(a); return; }
  }

  void drawHud(GameSession& s) override {
    App& a = s.app; auto& h = H();
    if (!s.player) return;
    Player& p = *s.player;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    float z = Z(), W = (float)a.width, H0 = (float)a.height, vw = W / z, vh = H0 / z;
    bool hidden = s.hudHidden;
    World& w = s.world();
    vec3 eye = p.pos + vec3(0, p.sneaking ? 1.5f : 1.62f, 0);
    BlockId eyeB = w.getBlock(ifloor(eye.x), ifloor(eye.y), ifloor(eye.z));
    bool eyeWater = reg().tLiquid[eyeB] == 1, eyeLava = reg().tLiquid[eyeB] == 2;
    // ---- screen effects (.fx) ----
    if (eyeWater) dl->AddRectFilled(ImVec2(0, 0), ImVec2(W, H0), IM_COL32(30, 70, 170, 97));
    if (eyeLava) dl->AddRectFilled(ImVec2(0, 0), ImVec2(W, H0), IM_COL32(255, 90, 10, 191));
    if (p.data.value("burn", 0.0) > 0) {
      float fl = 0.75f + 0.25f * (std::sin((float)a.time * 35.f) * 0.5f + 0.5f);
      dl->AddRectFilledMultiColor(ImVec2(0, H0 * 0.45f), ImVec2(W, H0), 0, 0, IM_COL32(255, 120, 20, (int)(140 * fl)), IM_COL32(255, 120, 20, (int)(140 * fl)));
    }
    float hurt = clampv(p.hurtTime * 2.f, 0.f, 1.f) * 0.9f + (p.hp <= 4 && !p.dead ? 0.25f + std::sin((float)a.time * 4) * 0.1f : 0);
    if (hurt > 0.01f) vignette(dl, W, H0, IM_COL32(200, 0, 0, (int)(140 * std::min(1.f, hurt))));
    // waking aboard on the teleporter pad (sim/ship.cpp: on your back, the ceiling over you): the eyes opening, a slit, a
    // blink, half open, a blink, then open, the dark lifting
    if (p.sleeping && p.data.value("padWake", false) && s.viewMode == 0 && p.data.contains("ship") && p.data["ship"].is_object()) {
      const float e = 5.f - (float)p.data["ship"].value("wakeT", 5.0);   // (seconds since you came to)
      struct Key { float t, open; };
      static const Key KEY[] = {{0.f, 0.f}, {0.7f, 0.f}, {1.3f, 0.3f}, {1.55f, 0.04f}, {1.8f, 0.04f}, {2.6f, 0.6f}, {2.8f, 0.15f}, {3.0f, 0.2f}, {3.8f, 1.f}};
      const int nk = (int)(sizeof(KEY) / sizeof(KEY[0]));
      float open = e <= 0 ? 0.f : 1.f;
      for (int i = 0; i + 1 < nk; i++) if (e >= KEY[i].t && e < KEY[i + 1].t) {
        const float u = (e - KEY[i].t) / (KEY[i + 1].t - KEY[i].t), sm = u * u * (3 - 2 * u);
        open = KEY[i].open + (KEY[i + 1].open - KEY[i].open) * sm; break;
      }
      if (open < 0.999f) {   // the lids: black from the top and the bottom, their edges soft
        const float half = H0 * 0.5f * (1 - open) + 1, soft = H0 * 0.12f;
        const ImU32 K0 = IM_COL32(0, 0, 0, 255), K1 = IM_COL32(0, 0, 0, 0);
        dl->AddRectFilled(ImVec2(0, 0), ImVec2(W, half), K0);
        dl->AddRectFilledMultiColor(ImVec2(0, half), ImVec2(W, half + soft), K0, K0, K1, K1);
        dl->AddRectFilled(ImVec2(0, H0 - half), ImVec2(W, H0), K0);
        dl->AddRectFilledMultiColor(ImVec2(0, H0 - half - soft), ImVec2(W, H0 - half), K1, K1, K0, K0);
      }
      const float dim = std::clamp(1.f - e / 4.5f, 0.f, 1.f);
      if (dim > 0.01f) dl->AddRectFilled(ImVec2(0, 0), ImVec2(W, H0), IM_COL32(0, 0, 0, (int)(170 * dim)));
    }
    float portal = p.data.value("portalTime", 0.0f);
    if (portal > 0) vignette(dl, W, H0, IM_COL32(120, 40, 160, (int)(153 * std::min(1.f, portal / 1.6f))));
    if (p.scoping && s.viewMode == 0 && !p.dead) {   // through the spyglass: the world in a round glass, black round it, a brass rim
      const float r = std::min(W, H0) * 0.45f, T = std::hypot(W, H0);
      const ImVec2 c(W * 0.5f, H0 * 0.5f);
      dl->AddCircle(c, r + T * 0.5f, IM_COL32(0, 0, 0, 255), 128, T);
      dl->AddCircle(c, r + 3, IM_COL32(150, 110, 40, 255), 128, 6);
      dl->AddCircle(c, r - 2, IM_COL32(0, 0, 0, 90), 128, 4);
    }
    // the helmet from inside, its readout on the glass (ui/visor_hud.h): it takes over the tank's and the pack's bars below
    drawVisor(s, dl, W, H0, z, hidden);
    // ---- floaters and name tags ----
    Camera& cam = s.frame.cam;
    auto project = [&](vec3 wp, ImVec2& out) {
      vec4 c = cam.viewProj * vec4(cam.rel(glm::dvec3(wp)), 1);
      if (c.w <= 0.1f) return false;
      out = ImVec2((c.x / c.w * 0.5f + 0.5f) * W, (1 - (c.y / c.w * 0.5f + 0.5f)) * H0); return true;
    };
    if (!hidden) {
      for (auto& f : h.floaters) {
        ImVec2 sp; if (!project(f.pos, sp)) continue;
        ImVec2 ts = textSize(F_H3, f.text.c_str());
        float al = std::min(1.f, f.life * 2);
        textShadow(dl, F_H3, sp - ts * 0.5f, withAlpha(col::rgb(f.rgb), al), f.text.c_str(), ImVec2(2, 2) * z, withAlpha(col::black, al));
      }
      for (auto& e : s.level->entities()) {
        if (s.split()) break;   // split screen: GameSession::drawNameTags draws everybody's (coloured per person)
        if (e.get() == &p || !e->isPlayer() || e->removed || e->realm != p.realm) continue;
        if (std::hypot(e->pos.x - (float)cam.pos.x, e->pos.z - (float)cam.pos.z) > 64) continue;
        ImVec2 sp; if (!project(e->pos + vec3(0, 2.1f, 0), sp)) continue;
        std::string nm = static_cast<Player*>(e.get())->name;
        ImVec2 ts = textSize(F_MID, nm.c_str());
        ImVec2 p0(sp.x - ts.x * 0.5f - 6 * z, sp.y - ts.y - 2 * z);
        dl->AddRectFilled(p0, p0 + ImVec2(ts.x + 12 * z, ts.y + 2 * z), IM_COL32(0, 0, 0, 115), 2 * z);
        text(dl, F_MID, p0 + ImVec2(6 * z, 1 * z), col::text, nm.c_str());
      }
    }
    // ---- the scanner (sim/scanner.h): the wave's ring sweeping out, its marks on what it found, the analysis visor ----
    if (!hidden && !a.topScreen()) {
      const ScanState& SC = scanStateOf(p);
      const double sc = SC.clock;
      const float waveK = (float)((sc - SC.waveAt) / scan::WAVE_TIME);
      if (waveK >= 0 && waveK < 1) {   // (a ring out from the middle of the view, thinning as it goes)
        const float R = std::hypot(W, H0) * 0.6f * waveK;
        dl->AddCircle(ImVec2(W * 0.5f, H0 * 0.5f), R, IM_COL32(120, 230, 255, (int)(170 * (1 - waveK))), 96, (6 - 4 * waveK) * z);
      }
      if (sc < SC.marksUntil) {
        const float fade = (float)std::clamp((SC.marksUntil - sc) / 3.0, 0.0, 1.0);
        const float shown = (float)std::clamp((sc - SC.waveAt) / scan::WAVE_TIME, 0.0, 1.0);   // (each mark lit as the ring passes it)
        std::vector<ImVec4> taken;   // (labels already placed: one that would land on another steps down past it)
        for (const ScanMark& m : SC.marks) {
          vec3 at = m.at;
          if (m.entity) if (const Entity* e = s.level->entity((u32)m.entity)) at = e->pos + vec3(0, e->h + 0.4f, 0);   // (a creature's mark rides with it)
          const float d = glm::distance(at, p.pos);
          if (d / std::max(1.f, (float)(m.kind == "ore" ? scan::ORE_REACH_TECH : scan::CREATURE_REACH_TECH)) > shown + 0.05f) continue;
          ImVec2 sp; if (!project(at, sp) || sp.x < 0 || sp.x > W || sp.y < 0 || sp.y > H0) continue;
          const bool ore = m.kind == "ore";
          const ImU32 cc = withAlpha(ore ? IM_COL32(255, 200, 90, 255) : m.fresh ? IM_COL32(140, 255, 150, 255) : IM_COL32(150, 220, 255, 255), fade);
          const float r = 6 * z;
          if (ore) dl->AddQuad(ImVec2(sp.x, sp.y - r), ImVec2(sp.x + r, sp.y), ImVec2(sp.x, sp.y + r), ImVec2(sp.x - r, sp.y), cc, 2 * z);
          else dl->AddCircle(sp, r, cc, 16, 2 * z);
          const std::string lab = m.label + (m.fresh ? "  NEW" : "") + "  " + std::to_string((int)std::lround(d)) + "m";
          const ImVec2 ls = textSize(F_SMALL, lab.c_str());
          ImVec2 lp(sp.x + r + 3 * z, sp.y - r);
          for (int tries = 0; tries < 8; tries++) {
            bool hit = false;
            for (const ImVec4& t : taken) if (lp.x < t.z && lp.x + ls.x > t.x && lp.y < t.w && lp.y + ls.y > t.y) { lp.y = t.w + 1 * z; hit = true; }
            if (!hit) break;
          }
          taken.push_back(ImVec4(lp.x, lp.y, lp.x + ls.x, lp.y + ls.y));
          if (lp.y - (sp.y - r) > 2 * z) dl->AddLine(ImVec2(sp.x + r, sp.y), ImVec2(lp.x, lp.y + ls.y * 0.5f), withAlpha(cc, 0.5f * fade), 1 * z);   // (a stepped label's line back to its mark)
          textOutline(dl, F_SMALL, lp, cc, lab.c_str(), 1 * z, withAlpha(IM_COL32(0, 0, 0, 200), fade));
        }
      }
      if (SC.visor) {   // the analysis visor: a tinted glass, corner brackets, the target's name and the scan's ring filling
        dl->AddRectFilled(ImVec2(0, 0), ImVec2(W, H0), IM_COL32(20, 60, 70, 60));
        vignette(dl, W, H0, IM_COL32(0, 20, 25, 150));
        const ImVec2 c(W * 0.5f, H0 * 0.5f); const float b = std::min(W, H0) * 0.18f, q = b * 0.25f;
        for (int sx : {-1, 1}) for (int sy : {-1, 1}) {
          const ImVec2 k(c.x + sx * b, c.y + sy * b);
          dl->AddLine(k, ImVec2(k.x - sx * q, k.y), IM_COL32(150, 235, 255, 200), 2 * z); dl->AddLine(k, ImVec2(k.x, k.y - sy * q), IM_COL32(150, 235, 255, 200), 2 * z);
        }
        if (SC.target) {
          const float k = std::clamp((SC.t - scan::VISOR_LOCK) / scan::VISOR_CREATURE, 0.f, 1.f);
          const float rr = b * 0.45f;
          dl->AddCircle(c, rr, IM_COL32(150, 235, 255, 80), 64, 3 * z);
          if (k > 0) dl->PathArcTo(c, rr, -1.5708f, -1.5708f + 6.2832f * k, 48), dl->PathStroke(SC.known ? IM_COL32(150, 235, 255, 230) : IM_COL32(140, 255, 150, 230), 0, 4 * z);
        }
        const std::string top = SC.target ? SC.label : std::string("ANALYSIS VISOR");
        const ImVec2 ts = textSize(F_MID, top.c_str());
        textOutline(dl, F_MID, ImVec2(c.x - ts.x * 0.5f, c.y + b + 8 * z), IM_COL32(200, 245, 255, 255), top.c_str(), 1 * z, IM_COL32(0, 0, 0, 200));
        if (!SC.status.empty()) {
          const ImVec2 t2 = textSize(F_SMALL, SC.status.c_str());
          textOutline(dl, F_SMALL, ImVec2(c.x - t2.x * 0.5f, c.y + b + 8 * z + ts.y + 4 * z), SC.status == "Discovered!" ? IM_COL32(140, 255, 150, 255) : IM_COL32(170, 220, 235, 255), SC.status.c_str(), 1 * z, IM_COL32(0, 0, 0, 200));
        }
      }
    }
    // ---- crosshair ----
    if (!hidden && !a.topScreen() && !worldScreenPointing()) {   // (on a screen: the fingertip is on its face instead, ui/world_screens.h)
      ImVec2 c(std::round(W * 0.5f), std::round(H0 * 0.5f)); float r = 9 * z, t = 1 * z;
      dl->AddRectFilled(ImVec2(c.x - t - 1, c.y - r - 1), ImVec2(c.x + t + 1, c.y + r + 1), IM_COL32(0, 0, 0, 70));
      dl->AddRectFilled(ImVec2(c.x - r - 1, c.y - t - 1), ImVec2(c.x + r + 1, c.y + t + 1), IM_COL32(0, 0, 0, 70));
      dl->AddRectFilled(ImVec2(c.x - t, c.y - r), ImVec2(c.x + t, c.y + r), IM_COL32(255, 255, 255, 230));
      dl->AddRectFilled(ImVec2(c.x - r, c.y - t), ImVec2(c.x + r, c.y + t), IM_COL32(255, 255, 255, 230));
    }
    if (!hidden && !a.topScreen()) drawCombatHud(s, dl, z, W, H0);   // stamina, shield and parry, the creature plate (ui/hud_combat.cpp)
    if (!hidden) {
      int b0 = hudPieceBegin(dl); drawBoss(s, dl, z, W); hudPieceEnd(a, dl, b0, "boss");
      drawBottom(s, dl, z, W, H0, vw, vh, eyeWater); drawDebug(s, dl, z);
      drawMinimap(s, dl, z, W);
      if (!visorHudOn(s)) drawObjective(s, dl, W, H0, z, false);   // (the ship's next step: ui/visor_hud.h; on the glass with a helmet on)
    }
    // dimension name (dimIn 3.2 s)
    double dt = now() - h.dimAt;
    if (!hidden && dt < 3.3 && !h.dimName.empty()) {
      float k = (float)(dt / 3.2), al = k < 0.15f ? k / 0.15f : k < 0.7f ? 1 : std::max(0.f, 1 - (k - 0.7f) / 0.3f), dy = k < 0.15f ? (1 - k / 0.15f) * 8 * z : 0;
      float sc = clampv(7 * vw / 100.f * 100.f / 100.f, 30.f, 64.f) / fontPx(F_TITLE);
      ImVec2 ts = textSize(F_TITLE, h.dimName.c_str(), 0, sc);
      ImVec2 p0(W * 0.5f - ts.x * 0.5f, H0 * 0.28f + dy);
      text(dl, F_TITLE, p0 + ImVec2(0, 4 * z), withAlpha(col::black, al), h.dimName.c_str(), 0, sc);
      text(dl, F_TITLE, p0, withAlpha(col::text, al), h.dimName.c_str(), 0, sc);
    }
    { int t0 = hudPieceBegin(dl); drawToasts(dl, z, vw); hudPieceEnd(a, dl, t0, "toasts"); }
    { int c0 = hudPieceBegin(dl); drawChat(dl, z, W, H0, vw, vh); hudPieceEnd(a, dl, c0, "chat"); }
    if (a.settings.captions) { int k0 = hudPieceBegin(dl); drawCaptions(s, dl, z, W, H0); hudPieceEnd(a, dl, k0, "captions"); }
    // saving badge
    if (h.saving || now() < h.savingOff) {
      const char* t = "Saving\xE2\x80\xA6"; ImVec2 ts = textSize(F_SMALL, t, 0, 12 / 12.5f);
      ImVec2 p1(W - 12 * z, H0 - 12 * z), p0 = p1 - ts - ImVec2(16, 6) * z;
      dl->AddRectFilled(p0, p1, IM_COL32(0, 0, 0, 128), 3 * z); text(dl, F_SMALL, p0 + ImVec2(8, 3) * z, col::muted, t, 0, 12 / 12.5f);
    }
  }

  static void vignette(ImDrawList* dl, float W, float H0, ImU32 c) {
    // radial-gradient(circle, transparent 45%, colour) — the circle reaches the far corner
    float R = std::hypot(W, H0) * 0.5f;
    radialVignette(dl, ImVec2(W * 0.5f, H0 * 0.5f), ImVec2(R, R), 0.45f, c, 1.01f);
  }

  void drawBoss(GameSession& s, ImDrawList* dl, float z, float W) {
    Player& p = *s.player;
    Entity* boss = nullptr; float bd = 48 * 48;
    const json& mobs = reg().mobs;
    for (auto& e : s.level->entities()) {
      if (e->removed || e->hp <= 0 || e->realm != p.realm || !mobs.contains(e->type) || !mobs[e->type].value("boss", false)) continue;
      vec3 d = e->pos - p.pos; float d2 = glm::dot(d, d);
      if (e->type == "wither_storm") d2 = std::max(0.f, d2 - (200 * 200 - 48 * 48));   // (seen from far off: its bar shows within 200)
      if (d2 < bd) { bd = d2; boss = e.get(); }
    }
    if (!boss) return;
    // dungeons.js: the bar names whichever keeper you're fighting
    bool golem = boss->type == "cinder_golem";
    std::string nm = golem ? "Cinder Golem" : mobs[boss->type].value("label", boss->type);
    if (startsWith(nm, "the ")) nm = "The " + nm.substr(4);
    float bw = std::min(520 * z, W * 0.8f), x = (W - bw) * 0.5f, y = 14 * z;
    float k = 26.f / fontPx(F_DISP);
    ImVec2 ts = textSize(F_DISP, nm.c_str(), 0, k), es = golem ? textSize(F_SMALL, "FIRE", 0, 11 / 12.5f) + ImVec2(12, 4) * z : ImVec2(0, 0);
    float tw = ts.x + (golem ? es.x + 8 * z : 0), tx = W * 0.5f - tw * 0.5f;
    textShadow(dl, F_DISP, ImVec2(tx, y), col::text, nm.c_str(), ImVec2(0, 2 * z), col::black, 0, k);
    if (golem) {
      ImVec2 e0(tx + ts.x + 8 * z, y + (ts.y - es.y) * 0.5f);
      dl->AddRectFilled(e0, e0 + es, col::rgb(0x5a1e0a), 3 * z); dl->AddRect(e0, e0 + es, col::emberDeep, 3 * z);
      text(dl, F_SMALL, e0 + ImVec2(6, 2) * z, col::rgb(0xffb07a), "FIRE", 0, 11 / 12.5f);
    }
    y += ts.y + 4 * z;
    ImVec2 t0(x, y), t1(x + bw, y + 12 * z);
    dl->AddRectFilled(t0, t1, col::rgb(0x2a0f08), 2 * z);
    float f = clampv(boss->hp / std::max(1.f, boss->maxHp), 0.f, 1.f);
    dl->AddRectFilledMultiColor(t0 + ImVec2(2, 2) * z, ImVec2(t0.x + 2 * z + (bw - 4 * z) * f, t1.y - 2 * z), col::rgb(0xff9a52), col::rgb(0xff9a52), col::rgb(0xc4321b), col::rgb(0xc4321b));
    dl->AddRect(t0, t1, col::black, 2 * z, 0, 2 * z);
  }

  void drawBottom(GameSession& s, ImDrawList* dl, float z, float W, float H0, float vw, float vh, bool eyeWater) {
    App& a = s.app; auto& h = H(); Player& p = *s.player;
    float slot = std::floor(clampv(std::min({(vw - 24) / 9.6f, (vh - 140) / 9.5f, 46.f}), 24.f, 46.f)) * z;
    float hs = clampv(std::min(vw / 900.f, vh / 560.f), 0.65f, 1.f), sp = 16 * hs * z;
    float rowW = slot * 9 + 16 * z, x0 = std::round((W - rowW) * 0.5f);
    float y = H0 - 8 * z;
    int hb0v = hudPieceBegin(dl);
    // hotbar (.hotbar: padding 4, gap 2, 2px border)
    float hbW = slot * 9 + 2 * z * 8 + 8 * z + 4 * z, hbH = slot + 12 * z;
    ImVec2 hb0(std::round((W - hbW) * 0.5f), y - hbH), hb1 = hb0 + ImVec2(hbW, hbH);
    dl->AddRectFilled(hb0, hb1, IM_COL32(8, 12, 10, 179), 4 * z);
    dl->AddRect(hb0, hb1, IM_COL32(0, 0, 0, 153), 4 * z, 0, 2 * z);
    for (int i = 0; i < 9; i++) {
      ImVec2 sp0(hb0.x + 6 * z + i * (slot + 2 * z), hb0.y + 6 * z);
      SlotLook lk; lk.inv = false; lk.sel = i == p.selected;
      drawSlot(dl, sp0, slot, lk);
      drawItem(dl, p.inv[i], sp0, slot);
    }
    if (!p.offhand.empty() && !p.offhand[0].empty()) {
      ImVec2 o0(hb0.x - 8 * z - slot - 4 * z, hb1.y - 6 * z - slot - 4 * z);
      dl->AddRectFilled(o0, o0 + ImVec2(slot + 4 * z, slot + 4 * z), IM_COL32(8, 12, 10, 179), 3 * z);
      SlotLook lk; lk.inv = false; drawSlot(dl, o0 + ImVec2(2, 2) * z, slot, lk); drawItem(dl, p.offhand[0], o0 + ImVec2(2, 2) * z, slot);
    }
    hudPieceEnd(a, dl, hb0v, "hotbar");
    {   // the rotary calendar, held: the season and the day, beside the hotbar
      auto cal = [](const ItemStack& s) { return !s.empty() && s.id == "rotary_calendar"; };
      if (cal(p.held()) || (!p.offhand.empty() && cal(p.offhand[0]))) {
        const int se = p.realm == REALM_DRIFT ? -1 : seasonOf(*s.level);
        std::string t = (se >= 0 ? std::string(seasonName(se)) + "  \xC2\xB7  " : std::string()) + "Day " + std::to_string((long long)s.level->info.day + 1);
        if (p.realm == REALM_DRIFT) { const int d = (int)(s.level->info.day % 56); t = std::string(d < 28 ? "Gold" : "Silver") + "  \xC2\xB7  " + t + "  \xC2\xB7  " + std::to_string(28 - d % 28) + " days to " + (d < 28 ? "Silver" : "Gold"); }
        if (se >= 0) { const int left = 7 - ((int)s.level->info.day % 7); t += "  \xC2\xB7  " + std::to_string(left) + (left == 1 ? " day" : " days") + " to " + seasonName((se + 1) & 3); }
        ImVec2 ts = textSize(F_MID, t.c_str());
        ImVec2 c0(hb1.x + 10 * z, hb1.y - ts.y - 14 * z), c1 = c0 + ImVec2(ts.x + 14 * z, ts.y + 8 * z);
        dl->AddRectFilled(c0, c1, IM_COL32(8, 12, 10, 179), 4 * z); dl->AddRect(c0, c1, IM_COL32(0, 0, 0, 153), 4 * z, 0, 2 * z);
        text(dl, F_MID, c0 + ImVec2(7, 4) * z, col::rgb(0xf0e0b8), t.c_str());
      }
    }
    int bars0 = hudPieceBegin(dl);
    y = hb0.y - 4 * z;
    // XP row (height 10: bar inset 2px, level number above its middle)
    ImVec2 xa(x0, y - 8 * z), xb(x0 + rowW, y - 2 * z);
    dl->AddRectFilled(xa, xb, IM_COL32(0, 0, 0, 153), 2 * z);
    float xf = clampv((float)p.xp / xpForLevel(p.level), 0.f, 1.f);
    if (xf > 0) dl->AddRectFilledMultiColor(xa + ImVec2(1, 1) * z, ImVec2(xa.x + 1 * z + (rowW - 2 * z) * xf, xb.y - 1 * z), col::xp, col::xp, col::rgb(0x5f9a20), col::rgb(0x5f9a20));
    dl->AddRect(xa, xb, col::black, 2 * z, 0, 1 * z);
    if (p.level > 0) {
      std::string lv = std::to_string(p.level); float k = 22.f / fontPx(F_H3);
      ImVec2 ts = textSize(F_H3, lv.c_str(), 0, k);
      textOutline(dl, F_H3, ImVec2(W * 0.5f - ts.x * 0.5f, y - 10 * z - 12 * z), col::xp, lv.c_str(), 2 * z, col::black, k);
    }
    y -= 10 * z + 4 * z;
    // hearts (wrap upward, ten to a row) and armour (right, glowing past twenty)
    int hearts = (int)std::ceil(p.maxHp / 2), hp = (int)std::ceil(p.hp);
    // (under it by a potion or spell: sim/effects.h, its stats' "fx"; by a creature's bite or sting: sim/mob_combat.h, its
    //  data's "fx". The hearts had looked for it straight in its data, where neither is kept, and never changed colour)
    auto under = [&](const char* k) { return effectTime(p, k) > 0 || playerEffect(p, k) > 0; };
    int tint = under("wither") ? HT_WITHER : under("poison") ? HT_POISON : under("chill") ? HT_CHILL : HT_NONE;
    int rows = (hearts + 9) / 10;
    float shake = p.hp <= 4 && !p.dead ? (std::sin((float)a.time * 30) > 0 ? -1.f : 1.f) * z : 0;
    for (int i = 0; i < hearts; i++) {
      int r = i / 10, c = i % 10;
      int spr = tint + (hp >= i * 2 + 2 ? SP_HEART : hp >= i * 2 + 1 ? SP_HEART_HALF : SP_HEART_EMPTY);
      drawSprite(dl, spr, ImVec2(x0 + c * (sp + 1 * z), y - (r + 1) * sp - r * 1 * z + shake), sp);
    }
    // mana, in the place a food bar would sit: ten crystals right of the hearts, emptying from the left as you cast
    // (once you know a spell or hold a staff). The spell in hand shows over them a moment when it changes or is cast.
    if (!knownSpells(p).empty() || heldStaff(p)) {
      MagicState& m = magicState(*s.level, p);
      const float max = std::max(1.f, manaMax(p)), mana = m.mana < 0 ? max : m.mana, per = max / 10;
      const float al = 1.f;
      for (int i = 0; i < 10; i++) {
        const float x = x0 + rowW - (i + 1) * sp - i * 1 * z, yy = y - sp;
        const float fill = clampv((mana - i * per) / per, 0.f, 1.f);   // the rightmost crystal is the last to empty
        const ImVec2 c(x + sp * 0.5f, yy + sp * 0.5f); const float r = sp * 0.46f, ri = sp * 0.30f;
        const ImVec2 o[4] = {ImVec2(c.x, c.y - r), ImVec2(c.x + r * 0.78f, c.y), ImVec2(c.x, c.y + r), ImVec2(c.x - r * 0.78f, c.y)};
        const ImVec2 n[4] = {ImVec2(c.x, c.y - ri), ImVec2(c.x + ri * 0.78f, c.y), ImVec2(c.x, c.y + ri), ImVec2(c.x - ri * 0.78f, c.y)};
        dl->AddConvexPolyFilled(o, 4, IM_COL32(12, 16, 46, (int)(230 * al)));          // the socket (the crystal's dark rim)
        dl->AddConvexPolyFilled(n, 4, IM_COL32(40, 48, 92, (int)(200 * al)));          // empty
        if (fill > 0) {
          dl->PushClipRect(ImVec2(c.x - r, c.y + r - 2 * r * fill), ImVec2(c.x + r, c.y + r), true);   // fills from the bottom up
          dl->AddConvexPolyFilled(n, 4, IM_COL32(72, 128, 255, (int)(255 * al)));
          const ImVec2 hi[3] = {n[0], ImVec2(c.x - ri * 0.4f, c.y - ri * 0.1f), n[3]};
          dl->AddConvexPolyFilled(hi, 3, IM_COL32(150, 200, 255, (int)(255 * al)));   // the light on its upper face
          dl->PopClipRect();
        }
      }
      std::string k = rightSpellReady(p) || heldStaff(p) ? activeSpell(p) : std::string();
      const std::string L = offSpell(p);
      if (k.empty()) k = L;
      if (k != h.spellSeen || (h.manaSeen >= 0 && mana < h.manaSeen - 0.5f)) h.spellAt = now();
      h.spellSeen = k; h.manaSeen = mana;
      const double age = now() - h.spellAt;
      if (!k.empty() && (age < 2.6 || m.ward > 0)) {
        const SpellDef* S = magicData().spell(k);
        std::string t = spellTitle(p, k) + (L.empty() ? "" : L == k ? " \xC3\x97 2" : " + " + spellTitle(p, L)) + (m.ward > 0 ? "  \xC2\xB7  ward " + std::to_string((int)std::round(m.ward)) : "");
        const u32 c = S ? hexColor(S->col) : 0x90b4ff; const int a = (int)(255 * clampv((float)(2.6 - age) / 0.5f, m.ward > 0 ? 1.f : 0.f, 1.f));
        ImVec2 ts = textSize(F_SMALL, t.c_str());
        ImVec2 q(x0 + rowW - ts.x, y - sp - ts.y - 3 * z);
        textOutline(dl, F_SMALL, q, IM_COL32((c >> 16) & 255, (c >> 8) & 255, c & 255, a), t.c_str(), 1 * z, IM_COL32(0, 0, 0, a));
      }
    }
    y -= std::max(rows, 1) * (sp + 1 * z) + 4 * z;
    // armour over the hearts
    if (int ap = armorPoints(p)) {
      for (int i = 0; i < 10; i++) drawSprite(dl, ap - 20 > i ? SP_SHIELD_GLOW : SP_SHIELD, ImVec2(x0 + i * (sp + 1 * z), y - sp), sp, ap >= i * 2 + 1 ? 1.f : 0.25f);
      y -= sp + 4 * z;
    }
    // air bubbles while your head is under water (and for a moment after)
    float airMax = std::max(0.01f, p.maxAir), air = p.air;
    if (air < airMax - 0.05f || (eyeWater && !p.creative())) {
      float tenths = air / airMax * 10;
      int n = (int)std::ceil(tenths - 0.001f); bool popping = tenths - std::floor(tenths) < 0.15f && n > 0;
      for (int i = 0; i < n && i < 10; i++) drawSprite(dl, i == n - 1 && popping ? SP_BUBBLE_POP : SP_BUBBLE, ImVec2(x0 + rowW - (n - i) * (sp + 1 * z), y - sp), sp);
      y -= sp + 4 * z;
    }
    // the helmet's tank (sim/suit.h), while the visor is down or it isn't full: a bar of air and its seconds, beating once
    // it's under a quarter
    if (const SuitStats S = suitOf(p); !visorHudOn(s) && S.airMax > 0 && (p.visorDown || (p.suitTank >= 0 && p.suitTank < S.airMax - 0.5f))) {
      const float tank = p.suitTank < 0 ? S.airMax : p.suitTank, f = clampv(tank / S.airMax, 0.f, 1.f);
      const float bw = rowW * 0.5f, bh = sp * 0.55f;
      const ImVec2 a0(x0 + rowW - bw, y - bh), a1(x0 + rowW, y);
      // on the air line (sim/air_lines.h) it's filling, never low: the bar steady, a sweep running along it, LINE beside it
      const bool line = p.airFlags & AIR_LINE;
      const bool low = f < 0.25f && !line;
      const float beat = low ? 0.5f + 0.5f * std::sin((float)now() * 8.f) : 1.f;
      dl->AddRectFilled(a0 - ImVec2(1, 1) * z, a1 + ImVec2(1, 1) * z, IM_COL32(0, 0, 0, 150), 2 * z);
      const ImU32 fill = low ? IM_COL32(230, 90, 60, (int)(160 + 95 * beat)) : IM_COL32(110, 210, 235, 230);
      if (f > 0) dl->AddRectFilled(a0, ImVec2(a0.x + bw * f, a1.y), fill, 2 * z);
      if (line && f < 0.999f) { const float sx = a0.x + bw * f * (float)std::fmod(now() * 0.8, 1.0); dl->AddRectFilled(ImVec2(sx, a0.y), ImVec2(std::min(sx + 3 * z, a0.x + bw * f), a1.y), IM_COL32(235, 250, 255, 220)); }
      // the Emergency Air tech's reserve: its seconds after the tank's
      const std::string res = S.reserveMax > 0 ? " +" + std::to_string((int)std::ceil(p.suitReserve < 0 ? S.reserveMax : p.suitReserve)) : "";
      const std::string t = (line ? "LINE \xC2\xB7 AIR " : "AIR ") + std::to_string((int)std::ceil(tank)) + "s" + res;
      const ImVec2 ts = textSize(F_SMALL, t.c_str());
      textOutline(dl, F_SMALL, ImVec2(a0.x - ts.x - 4 * z, a0.y + (bh - ts.y) * 0.5f), low ? IM_COL32(255, 150, 120, 255) : IM_COL32(200, 240, 255, 255), t.c_str(), 1 * z, IM_COL32(0, 0, 0, 200));
      y -= bh + 5 * z;
    }
    // the pack on your back (sim/jetpack.h): where there's gravity, its tank while it burns or fills (amber; red and beating
    // when it's too low to light); floating (sim/space_move.cpp: it never runs out there), whether its dampening is on (it
    // stops you when you let go) or off (drift), and how fast you're going
    if (const PackStats pk = packStats(p); !visorHudOn(s) && pk.worn() && pk.tank > 0 && (p.adrift || (!p.creative() && (p.packFiring || p.packFuel < pk.tank - 0.02f)))) {
      const float f = clampv(p.packFuel / pk.tank, 0.f, 1.f);
      if (!p.creative() && !p.adrift) {
        const float bw = rowW * 0.5f, bh = sp * 0.55f;
        const ImVec2 a0(x0 + rowW - bw, y - bh), a1(x0 + rowW, y);
        const bool low = p.packFuel < jetModel().minLight;
        const float beat = low ? 0.5f + 0.5f * std::sin((float)now() * 8.f) : 1.f;
        dl->AddRectFilled(a0 - ImVec2(1, 1) * z, a1 + ImVec2(1, 1) * z, IM_COL32(0, 0, 0, 150), 2 * z);
        if (f > 0) dl->AddRectFilled(a0, ImVec2(a0.x + bw * f, a1.y), low ? IM_COL32(230, 90, 60, (int)(160 + 95 * beat)) : IM_COL32(255, 186, 84, 230), 2 * z);
        // (where it can't be lit again: a tick at the light mark)
        const float mk = a0.x + bw * clampv(jetModel().minLight / pk.tank, 0.f, 1.f);
        dl->AddLine(ImVec2(mk, a0.y), ImVec2(mk, a1.y), IM_COL32(0, 0, 0, 170), 1 * z);
        const std::string t = f <= 0.001f ? "PACK EMPTY" : "PACK " + strFormat("%.1f", p.packFuel) + "s";
        const ImVec2 ts = textSize(F_SMALL, t.c_str());
        textOutline(dl, F_SMALL, ImVec2(a0.x - ts.x - 4 * z, a0.y + (bh - ts.y) * 0.5f), low ? IM_COL32(255, 150, 120, 255) : IM_COL32(255, 226, 180, 255), t.c_str(), 1 * z, IM_COL32(0, 0, 0, 200));
        y -= bh + 5 * z;
      }
      if (p.adrift) {
        const bool drift = p.dampOff;
        const std::string st = std::string(p.dampOff ? "DAMPENING OFF \xC2\xB7 DRIFT" : "DAMPENING ON") + strFormat("   %.1f m/s", glm::length(p.vel));
        const ImVec2 ss = textSize(F_SMALL, st.c_str());
        const ImU32 c = drift ? IM_COL32(255, 196, 92, 255) : IM_COL32(140, 226, 255, 255);
        textOutline(dl, F_SMALL, ImVec2(x0 + rowW - ss.x, y - ss.y), c, st.c_str(), 1 * z, IM_COL32(0, 0, 0, 200));
        y -= ss.y + 4 * z;
      }
    }
    // at the helm (sim/ship_fly.h): what the ship is doing, how fast, how high, the pulse drive charging, and the next move
    if (atHelm(*s.level, p)) {
      const ShipFlightInfo I = shipFlightInfo(*s.level);
      const int sp0 = (int)std::lround(I.speed), up = (int)std::lround(std::max(0.f, I.altitude));
      std::string t; ImU32 c = IM_COL32(140, 226, 255, 255);
      // (the reference's free look at the helm: LAlt held, or a pad's right stick: sim/controller.cpp)
      const std::string lookHint = s.app.input.usingPad() ? " \xC2\xB7 RIGHT STICK: LOOK" : " \xC2\xB7 ALT: LOOK ROUND";
      switch (I.phase) {
        case FlyPhase::Idle:
          t = stationKind(I.body, (i32)s.level->info.seed) ? "DOCKED \xC2\xB7 PUSH TO TAKE HER OUT" : spacePlace(I.body, (i32)s.level->info.seed) ? "PARKED \xC2\xB7 PUSH TO FLY"
            : shipFlyable(*s.level) ? "IN ORBIT \xC2\xB7 PUSH TO FLY" : "IN ORBIT";
          break;
        case FlyPhase::Docking: t = "DOCKING \xC2\xB7 THE BEAM HAS HER"; c = IM_COL32(255, 210, 120, 255); break;
        case FlyPhase::Undocking: t = "UNDOCKING"; c = IM_COL32(255, 210, 120, 255); break;
        case FlyPhase::Landed:
          t = strFormat("LANDED \xC2\xB7 LIFT %d/%d", (int)I.launch, (int)I.launchMax) + (I.launch >= I.launchCost ? " \xC2\xB7 HOLD JUMP TO LIFT OFF" : " \xC2\xB7 A FUEL CELL ON THE DRIVE CORE");
          if (I.launch < I.launchCost) c = IM_COL32(255, 150, 120, 255);
          break;
        case FlyPhase::Takeoff: t = "LIFTING OFF"; c = IM_COL32(255, 210, 120, 255); break;
        case FlyPhase::Landing: t = "LANDING"; c = IM_COL32(255, 210, 120, 255); break;
        case FlyPhase::Entry: case FlyPhase::Air:
          t = strFormat("AIR \xC2\xB7 %d b/s \xC2\xB7 %d UP", sp0, up) + (I.altitude >= 0 && I.altitude < 40 ? " \xC2\xB7 HOLD SNEAK TO LAND" : "") + lookHint; break;
        case FlyPhase::Exit: case FlyPhase::Space: t = strFormat("SPACE \xC2\xB7 %d b/s \xC2\xB7 HOLD JUMP: PULSE", sp0) + lookHint; break;
        case FlyPhase::PulseCharge: t = "PULSE CHARGING"; c = IM_COL32(255, 210, 120, 255); break;
        case FlyPhase::Pulse: case FlyPhase::PulseExit: t = strFormat("PULSE \xC2\xB7 %d b/s", sp0); c = IM_COL32(200, 170, 255, 255); break;
      }
      // her fight (sim/ship_combat.h): the shields, the hull and the cannon's heat while she's out in space or hurt
      const CombatState& CB = shipCombatOf(*s.level);
      if (I.mode == FlyMode::Space || CB.sh < CB.shMax - 0.5f || CB.hull < CB.hullMax - 0.5f) {
        const float bw = rowW * 0.5f, bh = sp * 0.42f;
        auto bar = [&](float v, ImU32 fill, const std::string& label, bool beat) {
          const ImVec2 a0(x0 + rowW - bw, y - bh), a1(x0 + rowW, y);
          const float k = beat ? 0.55f + 0.45f * std::sin((float)now() * 9.f) : 1.f;
          dl->AddRectFilled(a0 - ImVec2(1, 1) * z, a1 + ImVec2(1, 1) * z, IM_COL32(0, 0, 0, 150), 2 * z);
          if (v > 0) dl->AddRectFilled(a0, ImVec2(a0.x + bw * std::clamp(v, 0.f, 1.f), a1.y), (fill & 0x00FFFFFFu) | ((u32)(230 * k) << 24), 2 * z);
          const ImVec2 ts = textSize(F_SMALL, label.c_str());
          textOutline(dl, F_SMALL, ImVec2(a0.x - ts.x - 4 * z, a0.y + (bh - ts.y) * 0.5f), IM_COL32(220, 235, 255, 255), label.c_str(), 1 * z, IM_COL32(0, 0, 0, 200));
          y -= bh + 4 * z;
        };
        bar(CB.heat, CB.hot ? IM_COL32(240, 80, 60, 255) : IM_COL32(255, 186, 84, 255), CB.hot ? "OVERHEATED" : "CANNON", CB.hot);
        bar(CB.hull / std::max(1.f, CB.hullMax), IM_COL32(230, 150, 70, 255), "HULL " + std::to_string((int)std::lround(CB.hull)), CB.hull < CB.hullMax * 0.25f);
        bar(CB.sh / std::max(1.f, CB.shMax), IM_COL32(110, 190, 255, 255), "SHIELD " + std::to_string((int)std::lround(CB.sh)), false);
        // the raiders bracketed where they are on the screen, the one locked brighter with the mark where to aim to meet it
        if (I.mode == FlyMode::Space && !CB.ships.empty()) {
          const ShipPose dp = shipPoseDrawn(*s.level, nowSeconds());
          const Camera& cam = s.frame.cam;
          const float W = (float)s.app.width, H = (float)s.app.height;
          auto toScreen = [&](glm::dvec3 realm, ImVec2& out) {
            const vec4 c = cam.viewProj * vec4(vec3(realm - cam.origin), 1.f);
            if (c.w <= 0.1f) return false;
            out = ImVec2((c.x / c.w * 0.5f + 0.5f) * W, (1.f - (c.y / c.w * 0.5f + 0.5f)) * H);
            return out.x > -50 && out.x < W + 50 && out.y > -50 && out.y < H + 50;
          };
          for (const CombatShip& e : CB.ships) {
            ImVec2 c;
            const glm::dvec3 at = shipFrameToRealm(*s.level, e.p, dp);
            if (!toScreen(at, c)) continue;
            const float d = (float)glm::length(at - cam.pos);
            const float r = std::clamp(12.f / std::max(1.f, d) * H / (2.f * std::tan(glm::radians(cam.fov) * 0.5f)), 10.f * z, 90.f * z);
            const bool locked = e.id == CB.target;
            const ImU32 col = locked ? IM_COL32(255, 90, 70, 255) : IM_COL32(255, 150, 120, 170);
            const float q = r * 0.4f, th = (locked ? 2.5f : 1.5f) * z;
            for (int sx : {-1, 1}) for (int sy : {-1, 1}) {
              const ImVec2 k(c.x + sx * r, c.y + sy * r);
              dl->AddLine(k, ImVec2(k.x - sx * q, k.y), col, th); dl->AddLine(k, ImVec2(k.x, k.y - sy * q), col, th);
            }
            // its shield over its health under the bracket
            const float bw2 = r * 2;
            dl->AddRectFilled(ImVec2(c.x - r, c.y + r + 3 * z), ImVec2(c.x - r + bw2 * std::clamp(e.sh, 0.f, 1.f), c.y + r + 5 * z), IM_COL32(110, 190, 255, 220));
            dl->AddRectFilled(ImVec2(c.x - r, c.y + r + 6 * z), ImVec2(c.x - r + bw2 * std::clamp(e.hp, 0.f, 1.f), c.y + r + 8 * z), IM_COL32(255, 110, 80, 220));
            if (locked) {
              ImVec2 l;
              const glm::dvec3 lead = shipFrameToRealm(*s.level, combatLead(combatNums(), e, dp.p), dp);
              if (toScreen(lead, l)) dl->AddCircle(l, 5 * z, IM_COL32(255, 90, 70, 255), 12, 2 * z);
              const std::string dist = std::to_string((int)std::lround(d)) + " m";
              textOutline(dl, F_SMALL, ImVec2(c.x + r + 4 * z, c.y - r), col, dist.c_str(), 1 * z, IM_COL32(0, 0, 0, 200));
            }
          }
        }
      }
      // the reticle (sim/ship_flight.h steerAim, the reference's mouse flight): a stick on the screen, held off the middle as far
      // as the mouse put it (a pad's stick where it's pushed); the turn grows past the dead ring; a faint line out to it
      if (I.mode == FlyMode::Space || (I.mode == FlyMode::Air && I.phase != FlyPhase::Takeoff && I.phase != FlyPhase::Landing)) {
        const ShipPose dp = shipPoseDrawn(*s.level, nowSeconds());
        const auto& T = shipFlightNums().steer;
        const float W = (float)s.app.width, H = (float)s.app.height, px = std::max(0.5f, H / 1080.f);
        const ImVec2 c(W * 0.5f, H * 0.5f);
        const ImVec2 r(c.x - dp.aimY * T.mouseMaxPx * px, c.y - dp.aimP * T.mouseMaxPx * px);
        dl->AddCircle(c, T.mouseDeadPx * px, IM_COL32(150, 235, 255, 50), 32, 1.f * z);
        const float off = std::hypot(r.x - c.x, r.y - c.y);
        if (off > 2) dl->AddLine(c, r, IM_COL32(150, 235, 255, 38), 2.f * z);
        const ImU32 rc = off > T.mouseDeadPx * px ? IM_COL32(150, 235, 255, 230) : IM_COL32(150, 235, 255, 140);
        dl->AddCircle(r, 10 * z, rc, 24, 2 * z);
        dl->AddCircleFilled(r, 2.2f * z, rc);
      }
      if (I.phase == FlyPhase::PulseCharge) {
        const float bw = rowW * 0.5f, bh = sp * 0.5f;
        const ImVec2 a0(x0 + rowW - bw, y - bh), a1(x0 + rowW, y);
        dl->AddRectFilled(a0 - ImVec2(1, 1) * z, a1 + ImVec2(1, 1) * z, IM_COL32(0, 0, 0, 150), 2 * z);
        dl->AddRectFilled(a0, ImVec2(a0.x + bw * I.pulseCharge, a1.y), IM_COL32(200, 170, 255, 230), 2 * z);
        const ImVec2 ts = textSize(F_SMALL, t.c_str());
        textOutline(dl, F_SMALL, ImVec2(a0.x - ts.x - 4 * z, a0.y + (bh - ts.y) * 0.5f), c, t.c_str(), 1 * z, IM_COL32(0, 0, 0, 200));
        y -= bh + 5 * z;
      } else {
        const ImVec2 ss = textSize(F_SMALL, t.c_str());
        textOutline(dl, F_SMALL, ImVec2(x0 + rowW - ss.x, y - ss.y), c, t.c_str(), 1 * z, IM_COL32(0, 0, 0, 200));
        y -= ss.y + 4 * z;
      }
    }
    // the multitool in hand (sim/multitool.h): its mode, its charge (blue) and its heat (amber, red and beating when it has
    // overheated and is locked while it cools)
    if (holdingMultitool(p)) {
      const ItemStack& h = p.held();
      const MultitoolStats M = multitoolStats(multitoolSpec(h));
      const float bw = rowW * 0.5f, bh = sp * 0.5f;
      auto bar = [&](float f, ImU32 fill, const std::string& t, ImU32 ink) {
        const ImVec2 a0(x0 + rowW - bw, y - bh), a1(x0 + rowW, y);
        dl->AddRectFilled(a0 - ImVec2(1, 1) * z, a1 + ImVec2(1, 1) * z, IM_COL32(0, 0, 0, 150), 2 * z);
        if (f > 0) dl->AddRectFilled(a0, ImVec2(a0.x + bw * clampv(f, 0.f, 1.f), a1.y), fill, 2 * z);
        const ImVec2 ts = textSize(F_SMALL, t.c_str());
        textOutline(dl, F_SMALL, ImVec2(a0.x - ts.x - 4 * z, a0.y + (bh - ts.y) * 0.5f), ink, t.c_str(), 1 * z, IM_COL32(0, 0, 0, 200));
        y -= bh + 5 * z;
      };
      const bool locked = multitoolLocked(p);
      const float beat = locked ? 0.5f + 0.5f * std::sin((float)now() * 8.f) : 1.f;
      if (p.mtHeat > 0.01f || locked)
        bar(p.mtHeat, locked ? IM_COL32(235, 80, 50, (int)(160 + 95 * beat)) : IM_COL32(255, 160 - (int)(90 * p.mtHeat), 60, 230),
            locked ? "OVERHEATED" : "HEAT " + std::to_string((int)std::lround(p.mtHeat * 100)) + "%", locked ? IM_COL32(255, 150, 120, 255) : IM_COL32(255, 220, 180, 255));
      const float ch = multitoolCharge(h);
      const bool low = ch < M.chargeMax * 0.15f;
      bar(ch / std::max(1.f, M.chargeMax), low ? IM_COL32(230, 90, 60, 230) : IM_COL32(110, 190, 255, 230),
          "CHARGE " + std::to_string((int)std::lround(ch)), low ? IM_COL32(255, 150, 120, 255) : IM_COL32(200, 230, 255, 255));
      const MtMode* md = nullptr;
      if (!multitoolModes().empty()) md = &multitoolModes()[(size_t)std::clamp(multitoolSpec(h).mode, 0, (int)multitoolModes().size() - 1)];
      if (md) {
        const std::string t = md->name;
        const ImVec2 ts = textSize(F_SMALL, t.c_str());
        textOutline(dl, F_SMALL, ImVec2(x0 + rowW - ts.x, y - ts.y), IM_COL32(180, 240, 255, 255), t.c_str(), 1 * z, IM_COL32(0, 0, 0, 200));
        y -= ts.y + 4 * z;
      }
    }
    // the exposure meter (too cold or too hot for your suit) and the radiation taken in: a bar each, only while they matter
    {
      auto gauge = [&](float f, ImU32 fill, const std::string& t, bool beat) {
        const float bw = rowW * 0.5f, bh = sp * 0.55f;
        const ImVec2 a0(x0 + rowW - bw, y - bh), a1(x0 + rowW, y);
        const float k = beat ? 0.5f + 0.5f * std::sin((float)now() * 8.f) : 1.f;
        dl->AddRectFilled(a0 - ImVec2(1, 1) * z, a1 + ImVec2(1, 1) * z, IM_COL32(0, 0, 0, 150), 2 * z);
        if (f > 0) dl->AddRectFilled(a0, ImVec2(a0.x + bw * clampv(f, 0.f, 1.f), a1.y), (fill & 0x00ffffff) | ((u32)(140 + 115 * k) << 24), 2 * z);
        const ImVec2 ts = textSize(F_SMALL, t.c_str());
        textOutline(dl, F_SMALL, ImVec2(a0.x - ts.x - 4 * z, a0.y + (bh - ts.y) * 0.5f), IM_COL32(235, 235, 235, 255), t.c_str(), 1 * z, IM_COL32(0, 0, 0, 200));
        y -= bh + 5 * z;
      };
      if (p.exposure > 0.5f) {
        const bool cold = s.level && placeClimate(*s.level, p).temp < 15;
        gauge(p.exposure / 100.f, cold ? IM_COL32(120, 190, 255, 255) : IM_COL32(255, 140, 60, 255), std::string(cold ? "COLD " : "HEAT ") + std::to_string((int)p.exposure) + "%", p.exposure >= 100);
      }
      if (p.dose > 0.05f) {
        const int lost = std::min(5, (int)(p.dose / 30));
        gauge(lost >= 5 ? 1.f : std::fmod(p.dose, 30.f) / 30.f, IM_COL32(160, 230, 80, 255), "RAD" + std::string(lost ? " -" + std::to_string(lost) + "\xE2\x99\xA5" : ""), false);
      }
    }
    // held-item name (shown 1.6 s after a change)
    if (!h.heldId.empty() && now() - h.heldAt < 1.6) {
      const ItemDef* d = reg().item(h.heldId);
      std::string nm = !h.heldName.empty() ? h.heldName : d ? d->name : h.heldId; std::string rar = d ? d->str("rarity") : "";
      ImU32 c = rar == "rare" ? col::frost : rar == "epic" ? col::epic : col::text;
      ImVec2 ts = textSize(F_BODY, nm.c_str());
      ImVec2 q(W * 0.5f - ts.x * 0.5f, y - ts.y - 4 * z);
      for (ImVec2 o : {ImVec2(0, 2), ImVec2(1, 1), ImVec2(-1, 1), ImVec2(0, 0)}) text(dl, F_BODY, q + o * z, IM_COL32(0, 0, 0, 160), nm.c_str());
      text(dl, F_BODY, q, c, nm.c_str());
    }
    // the Rift Compass in hand: where its needle points, in a line over the hotbar (sim/trail.h)
    if (h.heldId == "rift_compass" && s.level) {
      const TrailBearing tb = trailBearing(*s.level, p);
      std::string say = tb.text;
      vec3 sd; std::string st2;   // (no fragment to point at: a far world's nearest place located, sim/far_sites.h)
      if (!(tb.ok && !tb.inSystem) && farSiteBearing(*s.level, p, sd, st2)) say = st2;
      if (!say.empty()) {
        const ImVec2 ts = textSize(F_BODY, say.c_str());
        const ImVec2 q(W * 0.5f - ts.x * 0.5f, y - ts.y * 2 - 10 * z);
        for (ImVec2 o : {ImVec2(0, 2), ImVec2(1, 1), ImVec2(-1, 1), ImVec2(0, 0)}) text(dl, F_BODY, q + o * z, IM_COL32(0, 0, 0, 160), say.c_str());
        text(dl, F_BODY, q, IM_COL32(206, 168, 255, 255), say.c_str());
      }
    }
    hudPieceEnd(a, dl, bars0, "bars");
    // carry hint
    if (p.data.contains("carrying") && p.data["carrying"].is_object()) {
      std::string t = "Carrying " + p.data["carrying"].value("name", std::string("something")) + " \xC2\xB7 use to set down";
      ImVec2 ts = textSize(F_MID, t.c_str()); ImVec2 q(W * 0.5f - ts.x * 0.5f - 10 * z, H0 - slot - 76 * z - ts.y);
      dl->AddRectFilled(q, q + ts + ImVec2(20, 8) * z, IM_COL32(0, 0, 0, 140), 3 * z); text(dl, F_MID, q + ImVec2(10, 4) * z, col::text, t.c_str());
    }
  }

  // the minimap (sim/atlas.h: a map and a compass in the book, switched on at the map page): the atlas round you, north up,
  // your arrow in the middle, where you are under it. The quest track on the right lines up under it (g_minimapBottom).
  void drawMinimap(GameSession& s, ImDrawList* dl, float z, float W) {
    g_minimapBottom = 0;
    Player& p = *s.player; Level& lv = *s.level;
    if (!atlasMinimap(p) || s.app.topScreen()) return;
    const float S = std::round(150 * z), view = 192;   // (blocks across)
    const ImVec2 o(W - 10 * z - S, 10 * z), c(o.x + S * 0.5f, o.y + S * 0.5f);
    const float k = S / view;
    const int d = jsDimOf(p), span = MAP_N << ATLAS_SCALE;
    dl->AddRectFilled(o - ImVec2(3, 3) * z, o + ImVec2(S, S) + ImVec2(3, 3) * z, IM_COL32(40, 28, 16, 220), 4 * z);
    dl->AddRectFilled(o, o + ImVec2(S, S), IM_COL32(205, 190, 150, 255));
    dl->PushClipRect(o, o + ImVec2(S, S), true);
    for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) {
      PaperMap* m = atlasTileAt(lv, d, ifloor(p.pos.x) + dx * span, ifloor(p.pos.z) + dz * span, false);
      if (!m) continue;
      const ImVec2 a0(c.x + (m->x0 - p.pos.x) * k, c.y + (m->z0 - p.pos.z) * k);
      dl->AddImage((ImTextureID)(intptr_t)mapTexture(*m), a0, a0 + ImVec2(span * k, span * k));
    }
    {   // you: an arrow the way you face
      const float yaw = p.yaw; const ImVec2 f(-std::sin(yaw), -std::cos(yaw)), sd(-f.y, f.x);
      const float L = 9 * z;
      const ImVec2 tip(c.x + f.x * L, c.y + f.y * L), bl(c.x - f.x * L * 0.6f + sd.x * L * 0.6f, c.y - f.y * L * 0.6f + sd.y * L * 0.6f), br(c.x - f.x * L * 0.6f - sd.x * L * 0.6f, c.y - f.y * L * 0.6f - sd.y * L * 0.6f);
      dl->AddTriangleFilled(tip, bl, br, IM_COL32(230, 60, 40, 255)); dl->AddTriangle(tip, bl, br, IM_COL32(40, 10, 5, 255), 1.5f * z);
    }
    dl->PopClipRect();
    dl->AddRect(o, o + ImVec2(S, S), IM_COL32(90, 64, 34, 255), 0, 0, 2 * z);
    text(dl, F_SMALL, ImVec2(c.x - textSize(F_SMALL, "N").x * 0.5f, o.y + 2 * z), IM_COL32(150, 30, 20, 255), "N");
    const std::string t = strFormat("%d  %d  %d", ifloor(p.pos.x), displayY(ifloor(p.pos.y)), ifloor(p.pos.z));
    const ImVec2 ts = textSize(F_SMALL, t.c_str());
    text(dl, F_SMALL, ImVec2(c.x - ts.x * 0.5f + 1, o.y + S + 5 * z + 1), IM_COL32(0, 0, 0, 180), t.c_str());
    text(dl, F_SMALL, ImVec2(c.x - ts.x * 0.5f, o.y + S + 5 * z), col::text, t.c_str());
    g_minimapBottom = o.y + S + 8 * z + ts.y;
  }

  void drawDebug(GameSession& s, ImDrawList* dl, float z) {
    App& a = s.app; auto& h = H(); Player& p = *s.player;
    bool coords = s.level->info.rules.is_object() && s.level->info.rules.value("showCoords", false);
    if (!s.debugOverlay && !a.settings.showFps && !coords) return;
    h.dbgT += a.dt;
    if (h.dbgT > 0.25 || h.dbgText.empty()) {
      h.dbgT = 0;
      int fps = (int)std::lround(1.0 / std::max(1e-3, a.dt));
      if (!s.debugOverlay && coords) {
        static const char* fac[] = {"north", "west", "south", "east"};
        float yw = std::fmod(std::fmod(p.yaw, TAU) + TAU, TAU);
        h.dbgText = (a.settings.showFps ? std::to_string(fps) + " fps\n" : "") +
          strFormat("XYZ %d %d %d \xC2\xB7 facing %s", ifloor(p.pos.x), displayY(ifloor(p.pos.y)), ifloor(p.pos.z), fac[(int)std::lround(yw / (PI / 2)) & 3]);
      } else if (s.debugOverlay) {
        World& w = s.world();
        int d = dimOfY(ifloor(p.pos.y));
        u8 l = w.getLight(ifloor(p.pos.x), ifloor(p.pos.y + 0.5f), ifloor(p.pos.z));
        h.dbgText = strFormat("%d fps\nXYZ %.1f %.1f %.1f\n%s \xC2\xB7 world y %d\nlight sky %d block %d\nchunks %zu \xC2\xB7 sections %d/%d \xC2\xB7 mesh jobs %d\nentities %zu\nstorage game folder\n%s %d.%d \xC2\xB7 %s",
          fps, p.pos.x, (double)displayY(ifloor(p.pos.y)) + (p.pos.y - std::floor(p.pos.y)), p.pos.z, dimName(d), ifloor(p.pos.y), l >> 4, l & 15, w.chunks().size(), s.worldRenderer.drawnSections,
          s.worldRenderer.totalSections, s.worldRenderer.pendingJobs, s.level->entities().size(), gfx.vulkan ? "Vulkan" : gfx.modern ? "Modern GL" : "Legacy GL", gfx.vulkan ? 1 : gfx.major, gfx.vulkan ? 3 : gfx.minor, gfx.renderer.c_str());
        h.dbgText += strFormat("\nmouse %s", a.input.captured() ? "held" : "loose");
      } else h.dbgText = std::to_string(fps) + " fps";
    }
    ImVec2 ts = textSize(F_MONO, h.dbgText.c_str());
    ImVec2 p0(10 * z, 50 * z);
    dl->AddRectFilled(p0, p0 + ts + ImVec2(16, 12) * z, IM_COL32(0, 0, 0, 140), 3 * z);
    text(dl, F_MONO, p0 + ImVec2(8, 6) * z, col::text, h.dbgText.c_str());
  }

  void drawToasts(ImDrawList* dl, float z, float vw) {
    auto& h = H();
    float y = 12 * z, maxW = std::min(360.f, vw * 0.6f) * z - 23 * z;
    for (auto& t : h.toasts) {
      double age = now() - t.t;
      float al = age < 0.2 ? (float)(age / 0.2) : age > t.life ? std::max(0.f, 1 - (float)((age - t.life) / 0.4)) : 1.f;
      float slide = age < 0.2 ? (1 - (float)(age / 0.2)) * -8 * z : 0;
      bool whisper = t.kind == "whisper";
      FontId f = F_BODY; float k = 14.f / 15.f;
      ImVec2 ts = textSize(f, t.text.c_str(), maxW, k);
      ImVec2 p0(12 * z + slide, y), p1 = p0 + ts + ImVec2(23, 10) * z;
      ImU32 border = t.kind == "good" ? col::xp : t.kind == "boss" ? col::ember : t.kind == "warn" || t.kind == "bad" ? col::bad : t.kind == "rare" ? col::frost : t.kind == "epic" ? col::epic : col::lineHi;
      if (!whisper) {
        dl->AddRectFilled(p0, p1, withAlpha(IM_COL32(10, 15, 13, 209), al), 2 * z);
        dl->AddRectFilled(p0, ImVec2(p0.x + 3 * z, p1.y), withAlpha(border, al));
      }
      ImU32 tc = whisper ? IM_COL32(220, 220, 220, 140) : t.kind == "boss" ? col::rgb(0xffd0b0) : col::text;
      text(dl, f, p0 + ImVec2(13, 5) * z, withAlpha(tc, al), t.text.c_str(), maxW, k);
      y = p1.y + 4 * z;
    }
  }

  // captions: bottom right, above the hotbar's height, newest at the bottom; an arrow on the side the sound is on
  void drawCaptions(GameSession& s, ImDrawList* dl, float z, float W, float H0) {
    auto& c = H().captions;
    while (!c.empty() && now() - c.front().t > 3.2) c.pop_front();
    if (c.empty() || !s.player) return;
    const Player& p = *s.player;
    const float k = 14.f / 15.f;
    float wMax = 0; for (auto& q : c) wMax = std::max(wMax, textSize(F_BODY, q.text.c_str(), 0, k).x);
    const float rowH = textSize(F_BODY, "Ag", 0, k).y + 6 * z, boxW = wMax + 64 * z;
    float y = H0 - 96 * z - rowH * (float)c.size();
    const float x1 = W - 12 * z, x0 = x1 - boxW;
    dl->AddRectFilled(ImVec2(x0, y - 4 * z), ImVec2(x1, y + rowH * c.size() + 4 * z), IM_COL32(10, 15, 13, 180), 3 * z);
    for (auto& q : c) {
      const float age = (float)(now() - q.t), al = age > 2.4f ? std::max(0.f, 1 - (age - 2.4f) / 0.8f) : 1.f;
      ImU32 tc = withAlpha(col::text, 0.45f + 0.55f * al);
      ImVec2 ts = textSize(F_BODY, q.text.c_str(), 0, k);
      text(dl, F_BODY, ImVec2((x0 + x1) * 0.5f - ts.x * 0.5f, y + 3 * z), tc, q.text.c_str(), 0, k);
      if (q.at) {   // which side: the sound's bearing against where you look (yaw 0 looks toward -z)
        const float dx = q.pos.x - p.pos.x, dz = q.pos.z - p.pos.z;
        if (dx * dx + dz * dz > 2.25f) {
          const float fx = -std::sin(p.yaw), fz = -std::cos(p.yaw), side = fx * dz - fz * dx, ahead = fx * dx + fz * dz;
          const char* arrow = std::fabs(side) < std::fabs(ahead) * 0.35f ? (ahead > 0 ? nullptr : "v") : side > 0 ? ">" : "<";
          if (arrow) text(dl, F_BODY, ImVec2(*arrow == '<' ? x0 + 8 * z : *arrow == '>' ? x1 - 16 * z : x1 - 16 * z, y + 3 * z), tc, arrow, 0, k);
        }
      }
      y += rowH;
    }
  }

  void drawChat(ImDrawList* dl, float z, float W, float H0, float vw, float vh) {
    auto& h = H();
    if (h.chat.empty()) return;
    bool open = h.chatOpen;
    if (!open && now() > h.chatShowUntil) return;
    float slot = std::floor(clampv(std::min({(vw - 24) / 9.6f, (vh - 140) / 9.5f, 46.f}), 24.f, 46.f));
    float w = std::min(520.f, vw * 0.7f) * z, x = 10 * z, bottom = H0 - (slot * 2.6f + 40) * z;
    if (open) bottom -= textSize(F_BODY, "Ag").y + 16 * z + 4 * z;
    float maxH = 0.4f * H0, y = bottom, k = 14.f / 15.f;
    dl->PushClipRect(ImVec2(x, bottom - maxH), ImVec2(x + w, bottom), true);
    for (auto it = h.chat.rbegin(); it != h.chat.rend() && y > bottom - maxH; ++it) {
      double age = now() - std::max(it->t, h.chatClosedAt);
      float al = open ? 1.f : age < 7.2 ? 1.f : std::max(0.f, 1 - (float)((age - 7.2) / 1.8));
      if (al <= 0) continue;
      FontId f = it->kind == "dim" ? F_SMALL : F_BODY; float kk = it->kind == "dim" ? 12.f / 12.5f : k;
      ImVec2 ts = textSize(f, it->text.c_str(), w - 14 * z, kk);
      y -= ts.y + 4 * z;
      dl->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + ts.y + 4 * z), withAlpha(IM_COL32(0, 0, 0, 115), al));
      ImU32 c = it->kind == "ok" ? col::rgb(0xc8f0a0) : it->kind == "err" ? col::rgb(0xff9a8a) : it->kind == "dim" ? col::rgb(0xb8b0a4) : col::rgb(0xf0ece4);
      text(dl, f, ImVec2(x + 8 * z, y + 3 * z), withAlpha(col::black, al), it->text.c_str(), w - 14 * z, kk);
      text(dl, f, ImVec2(x + 7 * z, y + 2 * z), withAlpha(c, al), it->text.c_str(), w - 14 * z, kk);
      y -= 1 * z;
    }
    dl->PopClipRect();
  }
};
}

void registerHudLayer() { registerRenderLayer([](GameSession& s) { return std::make_shared<HudLayer>(s); }); }

bool hudTakesMessages() { return gHudFx > 0; }

} // namespace dq
