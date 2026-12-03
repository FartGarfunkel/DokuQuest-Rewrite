// ui/teleport_screen.cpp — the ship's teleporter (sim/ship.cpp: the pad's use opens it): the reference's teleporter menu,
// its list of places on the left, "Beam Down" (the landing site on the world below) first, then where you last beamed up
// from, each beam pad you've used and each crewmate down there (once the focus is mended); the chosen one on the right and
// the button that beams you (its one second's charge on the pad: step off and it lets go). Up and down choose, A beams,
// E closes. The choice goes to the host (shipPadBeamOrSend), checked again there.
#include "ui/ui.h"
#include "ui/book.h"
#include "client/app.h"
#include "audio/audio.h"
#include "client/session.h"
#include "sim/ship.h"
#include "sim/level.h"
#include <imgui.h>

namespace dq {

namespace {

class TeleportScreen : public Screen {
public:
  explicit TeleportScreen(const json& o) {
    if (o.contains("targets") && o["targets"].is_array()) for (const json& t : o["targets"]) if (t.is_string()) names.push_back(t.get<std::string>());
    sel = std::clamp(o.value("sel", 0), 0, std::max(0, (int)names.size() - 1));
    world = o.value("world", std::string());
  }
  const char* id() const override { return "teleporter"; }
  bool pausesGame() const override { return false; }
  void onOpen(App&) override {}
  void onClose(App& a) override { if (a.audio) a.audio->play("ship_ui_close"); }
  void update(App& a, double) override { if (a.input.pressed(Act::Inventory)) a.popScreen(); }
  void draw(App& a) override {
    GameSession* s = a.session && a.session->player ? a.session.get() : nullptr;
    if (!s || names.empty()) { a.popScreen(); return; }
    Level& lv = *s->level; Player& p = *s->player;
    const float z = ui::Z();
    Input& in = a.input;
    const int n = (int)names.size(), was = sel;
    bool moved = false;
    if (in.pressed(Act::MenuDown) || in.pressed(Act::MenuRight)) { sel = (sel + 1) % n; moved = true; }
    if (in.pressed(Act::MenuUp) || in.pressed(Act::MenuLeft)) { sel = (sel + n - 1) % n; moved = true; }
    bool beam = in.pressed(Act::MenuOk);
    ui::bookPagesBegin(a, "##tp");
    ui::bookPageTitle(a, "Teleporter");
    ImGui::TextDisabled("Destinations");
    ImGui::Dummy(ImVec2(1, 4 * z));
    ImGui::BeginChild("##tplist", ImVec2(0, std::max(120.f * z, ImGui::GetContentRegionAvail().y - 8 * z)), false);
    for (int i = 0; i < n; i++) {
      ImGui::PushID(i);
      const bool chosen = sel == i;
      if (chosen) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonHovered));
      if (ImGui::Button(label(i).c_str(), ImVec2(ImGui::GetContentRegionAvail().x, 30 * z))) sel = i;
      if (chosen && moved) ImGui::SetScrollHereY(0.4f);
      if (chosen) ImGui::PopStyleColor();
      ImGui::TextDisabled("   %s", names[(size_t)i].c_str());
      ImGui::PopID();
    }
    ImGui::EndChild();
    ui::bookPagesRight("##tp-r");
    ui::bookPageTitle(a, label(sel).c_str());
    ImGui::PushTextWrapPos(0);
    ImGui::TextUnformatted(("To " + names[(size_t)sel]).c_str());
    if (!world.empty()) ImGui::TextDisabled("In orbit over %s", world.c_str());
    ImGui::Dummy(ImVec2(1, 8 * z));
    ImGui::TextDisabled("Stay on the pad while the beam charges: step off and it lets go.");
    ImGui::Dummy(ImVec2(1, 8 * z));
    beam = ImGui::Button("Beam##go", ImVec2(160 * z, 30 * z)) || beam;
    ImGui::TextDisabled("Up and down choose \xC2\xB7 A beams \xC2\xB7 E closes");
    ImGui::PopTextWrapPos();
    ui::bookPagesEnd();
    if (sel != was && a.audio) a.audio->play("ship_ui_blip");
    if (beam) { if (a.audio) a.audio->play("ship_ui_confirm"); shipPadBeamOrSend(lv, p, sel); a.popScreen(); }
  }
private:
  std::vector<std::string> names;
  std::string world;
  int sel = 0;
  std::string label(int i) const { return i == 0 ? std::string("Beam Down") : names[(size_t)i].rfind("beside ", 0) == 0 ? "Beam to " + names[(size_t)i].substr(7) : "Beam to " + names[(size_t)i]; }
};

}  // namespace

std::unique_ptr<Screen> makeTeleportScreen(const json& o) { return std::make_unique<TeleportScreen>(o); }

} // namespace dq
