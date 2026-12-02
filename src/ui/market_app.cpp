// ui/market_app.cpp — the trade terminal's market app (ui/station_apps.h; sim/market.h): the left page the live list
// of the system's goods (each with what the terminal sells it for and pays for it, a mark when it's cheap here or wanted
// here, its trend, how many you carry), the right page the chosen good (buy one or ten, sell one, ten or all) and the
// system's economy, wealth and trouble. Up and down choose, A presses; every price redrawn as it moves.
#include "ui/station_apps.h"
#include "ui/ui.h"
#include "ui/book.h"
#include "ui/theme.h"
#include "client/app.h"
#include "sim/market.h"
#include "sim/station_kind.h"
#include "sim/wallet.h"
#include "sim/crafting.h"
#include "sim/level.h"
#include "sim/player.h"
#include "gen/space_bodies.h"
#include "core/registry.h"
#include <imgui.h>

namespace dq {

void marketAppDraw(App& a, Level& lv, Player& p, StationAppState& st, const StationAppIn& in, int page) {
  const float z = ui::Z();
  const std::string station = stationKeyOfRealm(p.realm);
  const StationKind* k = stationKind(station, (i32)lv.info.seed);
  if (!k) { if (page == 0) ui::bookPageTitle(a, "Market"); ImGui::TextDisabled("No market here."); return; }
  const auto L = marketLines(lv, station);
  const int n = (int)L.size();
  Bags bags{&p.inv, nullptr};
  auto name = [](const std::string& it) { const ItemDef* d = reg().item(it); return d ? d->name : it; };
  if (n) st.sel = std::clamp(st.sel, 0, n - 1);
  std::string sys = "the home system";
  if (k->systemKey != "home") if (const StarSystem* s = starSystem(k->systemKey)) sys = s->name;
  if (page == 0) {
    ui::bookPageTitle(a, "Market");
    ImGui::PushTextWrapPos(0);
    ImGui::TextDisabled("%s cheap, %s wanted", economySells(k->economy), economyWants(k->economy));   // (the system and your account: the right page)
    ImGui::PopTextWrapPos();
    ImGui::Dummy(ImVec2(1, 2 * z));
    {   // the columns' heads, over the rows' numbers (right-aligned like them): what you pay, what you get, what you carry
      const char* head = "buy  sell  have";
      const ImVec2 at = ImGui::GetCursorScreenPos();
      const ImVec2 ts = ui::textSize(ui::F_SMALL, head);
      ui::text(ImGui::GetWindowDrawList(), ui::F_SMALL, ImVec2(at.x + ImGui::GetContentRegionAvail().x - ts.x - 6 * z - ImGui::GetStyle().ScrollbarSize, at.y), ui::ink::muted, head);
      ImGui::Dummy(ImVec2(1, ts.y + 2 * z));
    }
    if (in.down) st.sel = (st.sel + 1) % std::max(1, n);
    if (in.up) st.sel = (st.sel + std::max(1, n) - 1) % std::max(1, n);
    ImGui::BeginChild("##market-list", ImVec2(0, ImGui::GetContentRegionAvail().y - 4 * z), false);
    std::string cat;
    for (int i = 0; i < n; i++) {
      const MarketLine& l = L[i];
      if (l.cat != cat) { cat = l.cat; ImGui::TextDisabled("%s", marketCategoryName(cat)); }
      ImGui::PushID(i);
      const bool chosen = st.sel == i;
      if (chosen) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonHovered));
      const ImVec2 at = ImGui::GetCursorScreenPos();
      const float h = 24 * z, w = ImGui::GetContentRegionAvail().x;
      if (ImGui::Button("##g", ImVec2(w, h))) st.sel = i;
      if (ImGui::IsItemFocused()) st.sel = i;
      if (chosen) ImGui::PopStyleColor();
      ImDrawList* dl = ImGui::GetWindowDrawList();
      ui::drawIcon(dl, l.item, ImVec2(at.x + 3 * z, at.y + 2 * z), h - 4 * z);
      const ImU32 tc = l.cheap ? ui::ink::good : l.wanted ? ui::ink::key : ui::ink::text;
      ui::text(dl, ui::F_SMALL, ImVec2(at.x + h + 4 * z, at.y + 5 * z), tc, name(l.item).c_str());
      char buf[64];
      std::snprintf(buf, sizeof buf, "%d%s  %d  %d", l.sell, l.trend < 0 ? "\xE2\x86\x93" : l.trend > 0 ? "\xE2\x86\x91" : " ", l.buy, bags.count(l.item));
      const ImVec2 ts = ui::textSize(ui::F_SMALL, buf);
      ui::text(dl, ui::F_SMALL, ImVec2(at.x + w - ts.x - 6 * z, at.y + 5 * z), ui::ink::text, buf);
      ImGui::PopID();
    }
    ImGui::EndChild();
  } else if (n) {
    const MarketLine& l = L[st.sel];
    ui::bookPageTitle(a, name(l.item).c_str());
    ImGui::TextDisabled("%s%s", marketCategoryName(l.cat), l.cheap ? " \xC2\xB7 made here: cheap" : l.wanted ? " \xC2\xB7 wanted here: it pays well" : "");
    ImGui::Dummy(ImVec2(1, 3 * z));
    ImGui::PushTextWrapPos(0);
    ImGui::Text("Buy for %s \xC2\xB7 sell for %s", coinText(l.sell).c_str(), coinText(l.buy).c_str());
    if (l.trend < 0) ImGui::TextDisabled("Paying less than usual: much sold here lately");
    else if (l.trend > 0) ImGui::TextDisabled("Dearer than usual: much bought here lately");
    ImGui::TextDisabled("You carry %d \xC2\xB7 your account %s", bags.count(l.item), coinText(walletBalance(p)).c_str());
    ImGui::PopTextWrapPos();
    ImGui::Dummy(ImVec2(1, 4 * z));
    const float gap = 4 * z, w = (ImGui::GetContentRegionAvail().x - gap) * 0.5f, bh = 26 * z;
    const int have = bags.count(l.item);
    if (ImGui::Button(("Buy 1 \xC2\xB7 " + std::to_string(l.sell)).c_str(), ImVec2(w, bh))) marketDealOrSend(lv, p, l.item, 1, true);
    ImGui::SameLine(0, gap);
    if (ImGui::Button(("Buy 10 \xC2\xB7 " + std::to_string(l.sell * 10)).c_str(), ImVec2(w, bh))) marketDealOrSend(lv, p, l.item, 10, true);
    if (ImGui::Button("Sell 1", ImVec2(w, bh))) marketDealOrSend(lv, p, l.item, 1, false);
    ImGui::SameLine(0, gap);
    if (ImGui::Button("Sell 10", ImVec2(w, bh))) marketDealOrSend(lv, p, l.item, 10, false);
    if (ImGui::Button(("Sell all (" + std::to_string(have) + ")").c_str(), ImVec2(w * 2 + gap, bh)) && have > 0) marketDealOrSend(lv, p, l.item, have, false);
    ImGui::Dummy(ImVec2(1, 4 * z));
    ImGui::PushTextWrapPos(0);
    ImGui::TextDisabled("%s \xC2\xB7 %s \xC2\xB7 %s \xC2\xB7 %s", sys.c_str(), economyName(k->economy), wealthName(k->wealth), conflictName(k->conflict));
    ImGui::PopTextWrapPos();
  }
}

} // namespace dq
