// ui/ship_builder_screen.cpp — the station workshop's ship builder (sim/ship_builder.h; the terminal opens it while your
// ship is on the hangar's build pad). On the left page your ship, module by module, fore to aft, each spine module's mounts
// under it; on the right the parts in your bags and the blueprints you know. A part from your bags: left and right go
// through the places it fits (the ship on the pad shows it fitted there), A fits it. A module of the ship: X takes it off
// (back into your bags). A blueprint: A makes its part from the materials in your bags. Up and down choose; E or B closes.
#include "gen/galaxy.h"
#include "sim/ship.h"
#include "ui/ui.h"
#include "ui/book.h"
#include "client/app.h"
#include "client/session.h"
#include "audio/audio.h"
#include "assets/ship_hull.h"
#include "sim/ship_builder.h"
#include "sim/ship_workshop.h"
#include "sim/level.h"
#include "sim/player.h"
#include <imgui.h>

namespace dq {

namespace {

struct Row { int kind = 0; bool spine = false; int index = -1; int slot = -1; std::string module, cut, text; };   // kind 0 ship, 1 bag part, 2 blueprint

class ShipBuilderScreen : public Screen {
public:
  const char* id() const override { return "ship_builder"; }
  void onOpen(App& a) override { if (a.audio) a.audio->play("ship_ui_open"); }
  void onClose(App& a) override { hull::setShipHullPreview(nullptr); if (a.audio) a.audio->play("ship_ui_close"); }
  void update(App& a, double) override { if (a.input.pressed(Act::Inventory)) a.popScreen(); }
  bool onBack(App& a) override { if (snap >= 0) { snap = -1; hull::setShipHullPreview(nullptr); return true; } return false; }
  void draw(App& a) override {
    GameSession* s = a.session && a.session->player ? a.session.get() : nullptr;
    if (!s) { a.popScreen(); return; }
    Level& lv = *s->level; Player& p = *s->player;
    const float z = ui::Z();
    ShipAssembly A;
    if (!shipAssemblyOf(lv, A)) { a.popScreen(); return; }
    // the rows: the ship, the parts in the bags, the blueprints known
    std::vector<Row> rows;
    for (size_t i = 0; i < A.spine.size(); i++) {
      Row r; r.kind = 0; r.spine = true; r.index = (int)i; r.module = A.spine[i].def->key; r.cut = A.spine[i].cut; r.text = A.spine[i].def->name;
      rows.push_back(r);
      for (size_t k = 0; k < A.mounts.size(); k++) if (A.mounts[k].on == (int)i) {
        Row m; m.kind = 0; m.spine = false; m.index = (int)k; m.module = A.mounts[k].def->key; m.cut = A.mounts[k].cut;
        m.text = "   " + A.mounts[k].def->name + " (" + A.mounts[k].face + ")";
        rows.push_back(m);
      }
    }
    const size_t shipRows = rows.size();
    for (size_t i = 0; i < p.inv.size(); i++) { std::string mod, cut; if (shipPartOf(p.inv[i], mod, cut)) { Row r; r.kind = 1; r.slot = (int)i; r.module = mod; r.cut = cut; r.text = p.inv[i].tag.value("name", mod); rows.push_back(r); } }
    for (const std::string& k : blueprintsKnown(p)) { const ShipModuleDef* d = shipModule(k); if (!d) continue; Row r; r.kind = 2; r.module = k; r.text = d->name; rows.push_back(r); }
    const int n = (int)rows.size();
    Input& in = a.input;
    const int was = sel;
    if (n) {
      if (snap < 0) {
        if (in.pressed(Act::MenuDown)) sel = (sel + 1) % n;
        if (in.pressed(Act::MenuUp)) sel = (sel + n - 1) % n;
      }
      sel = std::clamp(sel, 0, n - 1);
    }
    const Row* cur = n ? &rows[(size_t)sel] : nullptr;
    std::vector<ShipSnap> snaps = cur && cur->kind == 1 ? shipSnaps(A, cur->module) : std::vector<ShipSnap>();
    if (cur && cur->kind == 1 && !snaps.empty()) {   // placing: left and right go through where it fits; the pad shows it
      if (snap < 0 && in.pressed(Act::MenuOk)) snap = 0;
      else if (snap >= 0) {
        if (in.pressed(Act::MenuRight)) snap = (snap + 1) % (int)snaps.size();
        if (in.pressed(Act::MenuLeft)) snap = (snap + (int)snaps.size() - 1) % (int)snaps.size();
      }
    } else snap = -1;
    snap = snap >= (int)snaps.size() ? -1 : snap;
    ShipAssembly fitted; std::string why;
    const bool canFit = snap >= 0 && shipFitted(A, snaps[(size_t)snap], cur->cut, fitted, &why);
    hull::setShipHullPreview(canFit ? &fitted : nullptr);
    std::string say;
    ui::bookPagesBegin(a, "##shipbuild");
    ui::bookPageTitle(a, "Your ship");
    {
      const auto st = shipAssemblyStats(A);
      std::string line;
      for (auto& [k, v] : st) line += (line.empty() ? "" : "  \xC2\xB7  ") + k + " " + std::to_string((int)std::lround(v));
      {   // the hyperdrive's reach with this build (gen/galaxy.h: the modules' jump points; the coil's boosters as fitted)
        auto all = st;
        if (a.session && a.session->level) for (auto& [k, v] : shipStats(*a.session->level)) if (k == "jumpLy" || k == "jumpPct") all[k] += v;
        line += std::string(line.empty() ? "" : "  \xC2\xB7  ") + "jump range " + std::to_string((int)std::lround(galaxyJumpRange(all))) + " ly";
      }
      ImGui::TextDisabled("%d parts  \xC2\xB7  %s", (int)(A.spine.size() + A.mounts.size()), line.c_str());
    }
    ImGui::BeginChild("##shiplist", ImVec2(0, std::max(120.f * z, ImGui::GetContentRegionAvail().y - 8 * z)), false);
    for (size_t i = 0; i < shipRows; i++) {
      ImGui::PushID((int)i);
      const bool chosen = sel == (int)i;
      if (chosen) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonHovered));
      if (ImGui::Button(rows[i].text.c_str(), ImVec2(ImGui::GetContentRegionAvail().x, 26 * z))) { sel = (int)i; snap = -1; }
      if (chosen) ImGui::PopStyleColor();
      ImGui::PopID();
    }
    ImGui::EndChild();
    ui::bookPagesRight("##shipbuild-r");
    ui::bookPageTitle(a, "Parts");
    ImGui::PushTextWrapPos(0);
    for (size_t i = shipRows; i < rows.size(); i++) {
      if (i == shipRows && rows[i].kind == 1) ImGui::TextDisabled("In your bags");
      if (rows[i].kind == 2 && (i == shipRows || rows[i - 1].kind != 2)) { ImGui::Dummy(ImVec2(1, 4 * z)); ImGui::TextDisabled("Blueprints"); }
      ImGui::PushID((int)i);
      const bool chosen = sel == (int)i;
      if (chosen) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonHovered));
      if (ImGui::Button(rows[i].text.c_str(), ImVec2(ImGui::GetContentRegionAvail().x, 26 * z))) { sel = (int)i; snap = -1; }
      if (chosen) ImGui::PopStyleColor();
      ImGui::PopID();
    }
    ImGui::Dummy(ImVec2(1, 8 * z));
    if (cur) {
      if (cur->kind == 0) {   // a module of the ship: X takes it off
        ImGui::Text("%s", cur->text.c_str());
        ShipAssembly off; std::string w;
        const bool can = shipRemoved(A, cur->spine, cur->index, off, &w);
        if (!can) ImGui::TextColored(ImVec4(0.95f, 0.6f, 0.35f, 1), "%s", w.c_str());
        ImGui::BeginDisabled(!can);
        if ((ImGui::Button("Take it off##off", ImVec2(160 * z, 28 * z)) || in.pressed(Act::MenuX)) && can) {
          std::string w2;
          if (shipBuilderRemoveOrSend(lv, p, cur->spine, cur->index, &w2)) say = lv.isRemote() ? "Sent to the workshop" : "Taken off: back in your bags"; else say = w2;
        }
        ImGui::EndDisabled();
      } else if (cur->kind == 1) {   // a part in the bags: where it fits
        if (snaps.empty()) ImGui::TextColored(ImVec4(0.95f, 0.6f, 0.35f, 1), "Nowhere on your ship takes it");
        else if (snap < 0) ImGui::TextDisabled("A: choose where it goes (%d places)", (int)snaps.size());
        else {
          ImGui::Text("Fit it on %s", snaps[(size_t)snap].label.c_str());
          if (!canFit) ImGui::TextColored(ImVec4(0.95f, 0.45f, 0.35f, 1), "%s", why.c_str());
          ImGui::TextDisabled("Left and right: the next place \xC2\xB7 A fits it \xC2\xB7 B back");
          ImGui::BeginDisabled(!canFit);
          const bool press = ImGui::Button("Fit it##fit", ImVec2(160 * z, 28 * z)) || (in.pressed(Act::MenuOk) && was == sel && snapWas >= 0);
          if (press && canFit) {
            std::string w;
            if (shipBuilderFitOrSend(lv, p, cur->module, snap, cur->slot, &w)) { say = lv.isRemote() ? "Sent to the workshop" : "Fitted"; snap = -1; hull::setShipHullPreview(nullptr); }
            else say = w;
          }
          ImGui::EndDisabled();
        }
      } else {   // a blueprint: what its part takes; A makes it
        ImGui::Text("%s", cur->text.c_str());
        for (auto& [item, k] : shipPartMaterials(cur->module)) ImGui::BulletText("%d %s", k, item.c_str());
        if (ImGui::Button("Make it##make", ImVec2(160 * z, 28 * z)) || in.pressed(Act::MenuOk)) {
          std::string w;
          say = shipPartMakeOrSend(lv, p, cur->module, &w) ? (lv.isRemote() ? "Sent to the workshop" : "Made: it's in your bags") : w;
        }
      }
    }
    if (!say.empty()) msg = say;
    if (!msg.empty()) ImGui::TextColored(ImVec4(0.6f, 0.85f, 1, 1), "%s", msg.c_str());
    ImGui::TextDisabled("Up and down choose \xC2\xB7 E closes");
    ImGui::PopTextWrapPos();
    ui::bookPagesEnd();
    if (sel != was && a.audio) a.audio->play("ship_ui_blip");
    if (!say.empty() && a.audio) a.audio->play("ship_ui_confirm");
    snapWas = snap;
  }
private:
  int sel = 0, snap = -1, snapWas = -1;
  std::string msg;
};

}  // namespace

std::unique_ptr<Screen> makeShipBuilderScreen() { return std::make_unique<ShipBuilderScreen>(); }

} // namespace dq
