// ui/jobs_screen.cpp — the waystation's job board (sim/station.h), in the book: today's jobs on the left, the one chosen
// on the right with what it pays and how far along you are. Up and down (the d-pad) choose, A takes it or turns it in.
#include "ui/ui.h"
#include "ui/book.h"
#include "client/app.h"
#include "client/session.h"
#include "sim/station.h"
#include "sim/level.h"
#include "sim/player.h"
#include <imgui.h>

namespace dq {

namespace {

class JobsScreen : public Screen {
public:
  const char* id() const override { return "jobs"; }
  bool pausesGame() const override { return false; }
  void update(App& a, double) override { if (a.input.pressed(Act::Inventory)) a.popScreen(); }
  void draw(App& a) override {
    GameSession* s = a.session && a.session->player ? a.session.get() : nullptr;
    if (!s) { a.popScreen(); return; }
    Level& lv = *s->level; Player& p = *s->player;
    const float z = ui::Z();
    const auto J = stationJobs(lv, p.realm);
    const int n = (int)J.size();
    Input& in = a.input;
    if (n) {
      if (in.pressed(Act::MenuDown) || in.pressed(Act::MenuRight)) sel = (sel + 1) % n;
      if (in.pressed(Act::MenuUp) || in.pressed(Act::MenuLeft)) sel = (sel + n - 1) % n;
      sel = std::clamp(sel, 0, n - 1);
    }
    int act = -1;
    ui::bookPagesBegin(a, "##jobs");
    ui::bookPageTitle(a, "Job Board");
    ImGui::TextDisabled("Today's jobs at the waystation \xC2\xB7 you're a %s here (%d)", stationStandingName(p), stationStanding(p));
    ImGui::Dummy(ImVec2(1, 4 * z));
    for (int i = 0; i < n; i++) {
      const JobState st = stationJobState(p, J[i], lv.info.day);
      const std::string mark = st.done ? "  [done]" : st.taken ? (st.have >= J[i].need ? "  [ready]" : "  [" + std::to_string(st.have) + "/" + std::to_string(J[i].need) + "]") : "";
      ImGui::PushID(i);
      const bool chosen = sel == i;
      if (chosen) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonHovered));
      if (ImGui::Button((J[i].title + mark).c_str(), ImVec2(ImGui::GetContentRegionAvail().x, 30 * z))) { if (sel == i) act = i; sel = i; }
      if (chosen) ImGui::PopStyleColor();
      ImGui::PopID();
    }
    if (!n) ImGui::TextWrapped("The board is empty today.");
    ui::bookPagesRight("##jobs-r");
    if (n) {
      const StationJob& j = J[sel];
      const JobState st = stationJobState(p, j, lv.info.day);
      ui::bookPageTitle(a, j.title.c_str());
      ImGui::TextWrapped("%s", j.text.c_str());
      ImGui::Dummy(ImVec2(1, 6 * z));
      ImGui::Text("Pay: %d gold coins, %d experience", j.pay, j.xp);
      ImGui::Dummy(ImVec2(1, 6 * z));
      if (st.done) ImGui::TextDisabled("Done today.");
      else if (!st.taken) ImGui::TextDisabled("A takes it.");
      else if (st.have >= j.need) ImGui::Text("Ready: A turns it in.");
      else ImGui::Text("%s: %d of %d", j.kind == "deliver" ? "You carry" : "Killed", st.have, j.need);
      ImGui::Dummy(ImVec2(1, 8 * z));
      const char* btn = st.done ? "Done" : !st.taken ? "Take the job" : st.have >= j.need ? "Turn it in" : "Not yet";
      ImGui::BeginDisabled(st.done || (st.taken && st.have < j.need));
      if (ImGui::Button(btn, ImVec2(ImGui::GetContentRegionAvail().x, 34 * z))) act = sel;
      ImGui::EndDisabled();
    }
    ImGui::Dummy(ImVec2(1, 8 * z));
    ImGui::TextDisabled("Up and down choose \xC2\xB7 A takes or turns in \xC2\xB7 E closes");
    ui::bookPagesEnd();
    if (in.pressed(Act::MenuOk) && n) act = sel;
    if (act >= 0 && act < n) stationJobOrSend(lv, p, J[act].id);
  }
private:
  int sel = 0;
};

}  // namespace

std::unique_ptr<Screen> makeJobsScreen() { return std::make_unique<JobsScreen>(); }

} // namespace dq
