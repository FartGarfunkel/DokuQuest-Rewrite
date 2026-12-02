// ui/computer_screen.cpp — a ship computer's program (sim/shipcomp.h), written in the book: on the left the program's text
// (typed with the keyboard, or the on-screen keyboard on a controller); on the right Run (assemble it and start it
// afresh) and Stop, how it's doing (running, stopped, burnt out, the mistakes with their lines), its registers, and a word
// on its devices. And the keyboard's own panel: what you type goes to the computer as keys while it's open.
#include "ui/ui.h"
#include "ui/book.h"
#include "client/app.h"
#include "audio/audio.h"
#include "client/session.h"
#include "sim/shipcomp.h"
#include "sim/level.h"
#include "sim/player.h"
#include <imgui.h>
#include <imgui_stdlib.h>

namespace dq {

namespace {

class ComputerScreen : public Screen {
public:
  explicit ComputerScreen(ivec3 pos) : pos(pos) {}
  const char* id() const override { return "computer"; }
  bool pausesGame() const override { return false; }
  json act(const char* op) const { return json{{"op", op}, {"x", pos.x}, {"y", pos.y}, {"z", pos.z}}; }
  void onOpen(App& a) override { if (a.audio) a.audio->play("ship_ui_open"); }   // (the screen waking: audio/ship_sfx.cpp)
  void onClose(App& a) override { if (a.audio) a.audio->play("ship_ui_close"); if (GameSession* s = sess(a)) if (loaded) { json j = act("save"); j["src"] = src; compActOrSend(*s->level, *s->player, j); } }
  void update(App& a, double) override {
    if (!ImGui::GetIO().WantTextInput && a.input.pressed(Act::Inventory)) { onClose(a); a.popScreen(); }
  }
  void draw(App& a) override {
    GameSession* s = sess(a);
    if (!s) { a.popScreen(); return; }
    Level& lv = *s->level; Player& p = *s->player;
    const float z = ui::Z();
    ui::bookPagesBegin(a, "##computer");
    ui::bookPageTitle(a, "Ship Computer");
    CompState st = compState(lv, p.realm, pos);
    if (lv.isRemote()) { const json* e = lv.world(p.realm).blockEntity(pos.x, pos.y, pos.z); st.running = e && e->is_object() && e->value("run", false); }   // (a guest: the host runs it; its block says whether)
    if (!st.found) { ui::bookPagesRight("##computer-r"); ui::bookPagesEnd(); a.popScreen(); return; }
    if (!loaded) { src = st.src; loaded = true; }
    ImGui::TextDisabled("Its program (assembly: see the manual on the right)");
    const ImVec2 room = ImGui::GetContentRegionAvail();
    ImGui::InputTextMultiline("##src", &src, ImVec2(room.x, room.y - 6 * z), ImGuiInputTextFlags_AllowTabInput);
    ui::bookPagesRight("##computer-r");
    ui::bookPageTitle(a, st.burnt ? "Burnt out" : st.running ? "Running" : "Stopped");
    ImGui::PushTextWrapPos(0);
    if (ImGui::Button("Run##run", ImVec2(110 * z, 28 * z))) { json j = act("run"); j["src"] = src; compActOrSend(lv, p, j); }
    ImGui::SameLine();
    if (ImGui::Button("Stop##stop", ImVec2(110 * z, 28 * z))) compActOrSend(lv, p, act("stop"));
    ImGui::SameLine();
    if (ImGui::Button("Example##ex", ImVec2(110 * z, 28 * z))) src = SHIPCOMP_HELLO;
    ImGui::Dummy(ImVec2(1, 6 * z));
    if (!st.errors.empty()) {
      ImGui::TextColored(ImVec4(0.95f, 0.45f, 0.35f, 1), "It wouldn't assemble:");
      for (size_t i = 0; i < st.errors.size() && i < 8; i++) ImGui::TextColored(ImVec4(0.95f, 0.6f, 0.5f, 1), "  line %d: %s", st.errors[i].line, st.errors[i].what.c_str());
    }
    if (st.burnt) ImGui::TextColored(ImVec4(0.95f, 0.45f, 0.35f, 1), "Too many interrupts at once: it burnt out. Run it again.");
    ImGui::Dummy(ImVec2(1, 4 * z));
    static const char* RN[8] = {"A", "B", "C", "X", "Y", "Z", "I", "J"};
    for (int i = 0; i < 8; i++) { ImGui::Text("%s %04x", RN[i], st.regs[i]); if (i % 4 != 3) ImGui::SameLine(); }
    ImGui::Text("PC %04x  SP %04x  EX %04x  %llu cycles", st.pc, st.sp, st.ex, (unsigned long long)st.cycles);
    ImGui::Dummy(ImVec2(1, 6 * z));
    ImGui::TextDisabled("Devices: 0 the monitor (A=0 B=address shows the screen; 32 x 12 cells, ffffbbbbBccccccc), "
                        "1 the keyboard (A=1: C = the next key), 2 the clock (A=0 B=60/ticks a second; A=1 C = ticks), "
                        "3 the ship bus (A=1 B=channel: C = its value; A=2 B=channel C=value): 0 power, 1 repairs, 2 air, 3 fuel, "
                        "4 orbit, 5 under way, 6 hour, 7 crew, 8 fault (1 breaker, 2 drive, 3 fuel leak), 9 keel Mk; "
                        "16+2k / 17+2k airlock k's inner / outer door; 32 lamps; 33 alarm. "
                        "4 the redstone port, a Redstone Port block touching the computer (A=0: C = the signal coming in, 0-15; "
                        "A=1 B=level: it gives that out on every side; A=2: C = what it gives out; A=3: C = 1 if one is there). "
                        "A monitor and a keyboard within 8 blocks are wired to it.");
    ImGui::TextDisabled("E closes (the program is kept)");
    ImGui::PopTextWrapPos();
    ui::bookPagesEnd();
  }
private:
  static GameSession* sess(App& a) { return a.session && a.session->player ? a.session.get() : nullptr; }
  ivec3 pos; std::string src; bool loaded = false;
};

// typing to the computer: a small panel at the foot of the screen; each letter typed goes to it as a key, and return,
// backspace and the arrows too (so the monitor can be watched while typing)
class KeysScreen : public Screen {
public:
  explicit KeysScreen(ivec3 pos) : pos(pos) {}
  const char* id() const override { return "keys"; }
  bool pausesGame() const override { return false; }
  void draw(App& a) override {
    GameSession* s = a.session && a.session->player ? a.session.get() : nullptr;
    if (!s) { a.popScreen(); return; }
    Level& lv = *s->level; const int realm = s->player->realm;
    const float z = ui::Z(), w = 460 * z, h = 92 * z;
    ImGui::SetNextWindowPos(ImVec2(a.width * 0.5f, a.height - 20 * z), ImGuiCond_Always, ImVec2(0.5f, 1));
    ImGui::SetNextWindowSize(ImVec2(w, h));
    ImGui::Begin("##keys", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
    ImGui::TextUnformatted("Typing to the computer \xC2\xB7 Esc to stop");
    if (first) { ImGui::SetKeyboardFocusHere(); first = false; }
    ImGui::SetNextItemWidth(w - 20 * z);
    ImGui::InputText("##typed", &typed);
    const bool focused = ImGui::IsItemActive();
    ImGui::End();
    auto send = [&](u16 k) { compActOrSend(lv, *s->player, json{{"op", "key"}, {"x", pos.x}, {"y", pos.y}, {"z", pos.z}, {"key", (int)k}}); if (a.audio) a.audio->play("ship_ui_type"); };   // (a guest's go to the host; a key's tick)
    (void)realm;
    for (unsigned char c : typed) if (c >= 0x20 && c < 0x7f) send(c);
    typed.clear();
    if (ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter)) send(0x11);
    if (ImGui::IsKeyPressed(ImGuiKey_Backspace)) send(0x10);
    if (ImGui::IsKeyPressed(ImGuiKey_Delete)) send(0x13);
    if (ImGui::IsKeyPressed(ImGuiKey_UpArrow)) send(0x80);
    if (ImGui::IsKeyPressed(ImGuiKey_DownArrow)) send(0x81);
    if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow)) send(0x82);
    if (ImGui::IsKeyPressed(ImGuiKey_RightArrow)) send(0x83);
    if (!focused && !first) ImGui::SetKeyboardFocusHere(-1);
    if (ImGui::IsKeyPressed(ImGuiKey_Escape) || a.input.pressed(Act::MenuBack)) a.popScreen();
  }
private:
  ivec3 pos; std::string typed; bool first = true;
};

}  // namespace

std::unique_ptr<Screen> makeComputerScreen(ivec3 pos) { return std::make_unique<ComputerScreen>(pos); }
std::unique_ptr<Screen> makeKeysScreen(ivec3 pos) { return std::make_unique<KeysScreen>(pos); }

} // namespace dq
