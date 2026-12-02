// ui/folk_screen.cpp — talking to a station's people (sim/station_folk.h), on the tablet's pages: who they are and what they
// do, what they say (their greeting, then the system's news, then small talk, A for more), and for a keeper their stall's
// apps (its trade, the job board, the blueprints, and the bank: ui/station_apps.h)
#include "ui/ui.h"
#include "ui/book.h"
#include "ui/station_apps.h"
#include "client/app.h"
#include "client/session.h"
#include "sim/station_folk.h"
#include "sim/level.h"
#include "sim/player.h"
#include "assets/look_parts.h"
#include <imgui.h>

namespace dq {

namespace {
class FolkScreen : public Screen {
public:
  explicit FolkScreen(u32 id) : id_(id) {}
  const char* id() const override { return "folk"; }
  bool pausesGame() const override { return false; }
  void update(App& a, double) override { frames++; if (frames > 1 && a.input.pressed(Act::Inventory)) a.popScreen(); }
  void draw(App& a) override {
    GameSession* s = a.session && a.session->player ? a.session.get() : nullptr;
    Entity* e = s ? s->level->entity(id_) : nullptr;
    const json* F = e ? folkOf(*e) : nullptr;
    if (!s || !F || glm::distance(e->pos, s->player->pos) > 8.f) { a.popScreen(); return; }
    Level& lv = *s->level;
    const float z = ui::Z();
    const std::string kind = F->value("k", std::string()), name = F->value("n", std::string("Someone"));
    const auto& P = lookPeoples();
    const std::string people = P.empty() ? std::string() : P[(u32)F->value("pi", 0) % P.size()].name;
    ui::bookPagesBegin(a, "##folk");
    ui::bookPageTitle(a, name.c_str());
    ImGui::PushTextWrapPos(0);
    ImGui::TextDisabled("%s%s%s", people.c_str(), people.empty() ? "" : ", ", folkRoleName(kind).c_str());
    ImGui::PopTextWrapPos();
    ImGui::Dummy(ImVec2(1, 8 * z));
    std::string line = folkLine(lv, *e, said);
    if (line.empty()) line = folkLine(lv, *e, 0);
    ImGui::PushTextWrapPos(0);
    ImGui::TextWrapped("\"%s\"", line.c_str());
    ImGui::PopTextWrapPos();
    ui::bookPagesRight("##folk-r");
    const json apps = folkApps(kind);
    const float w = ImGui::GetContentRegionAvail().x;
    if (frames == 2 && a.input.usingPad()) ImGui::SetKeyboardFocusHere();
    if (!apps.empty() && ImGui::Button(kind == "jobs" ? "See the jobs" : kind == "blueprints" ? "See the blueprints" : "Trade", ImVec2(w, 32 * z))) {
      std::vector<StationAppState> st;
      for (const json& x : apps) { StationAppState q; q.app = x.value("app", std::string()); q.stall = x.value("stall", std::string()); st.push_back(q); }
      StationAppState b; b.app = "bank"; st.push_back(b);
      a.popScreen();
      a.pushScreen(makeTerminalScreen(folkRoleName(kind), st, 0));
      return;
    }
    if (ImGui::Button(said % 3 == 0 ? "What's the news?" : "Anything else?", ImVec2(w, 32 * z))) said++;
    if (ImGui::Button("Goodbye", ImVec2(w, 32 * z))) { a.popScreen(); return; }
    ImGui::Dummy(ImVec2(1, 8 * z));
    ImGui::TextDisabled("A chooses \xC2\xB7 E closes");
    ui::bookPagesEnd();
  }
private:
  u32 id_;
  int said = 0, frames = 0;
};
}  // namespace

std::unique_ptr<Screen> makeFolkScreen(u32 id) { return std::make_unique<FolkScreen>(id); }

} // namespace dq
