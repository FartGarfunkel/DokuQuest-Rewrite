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
  if (page == 0) {
    std::string sys = "the home system";
    if (k->systemKey != "home") if (const StarSystem* s = starSystem(k->systemKey)) sys = s->name;
    ui::bookPageTitle(a, ("Market \xC2\xB7 " + sys).c_str());
    ImGui::TextDisabled("Sells %s cheap, pays well for %s \xC2\xB7 your account %s", economySells(k->economy), economyWants(k->economy), coinText(walletBalance(p)).c_str());
    ImGui::Dummy(ImVec2(1, 2 * z));
    ImGui::TextDisabled("%-20s %6s %6s %5s", "", "buy at", "sells", "you");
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
    ImGui::Dummy(ImVec2(1, 4 * z));
    ImGui::Text("The terminal sells one for %s", coinText(l.sell).c_str());
    ImGui::Text("It pays %s for one%s", coinText(l.buy).c_str(), l.trend < 0 ? " (less than usual: much sold here lately)" : "");
    ImGui::Text("You carry %d", bags.count(l.item));
    ImGui::Dummy(ImVec2(1, 6 * z));
    const float w = ImGui::GetContentRegionAvail().x;
    const int have = bags.count(l.item);
    if (ImGui::Button(("Buy 1  \xE2\x80\x94  " + coinText(l.sell)).c_str(), ImVec2(w, 26 * z))) marketDealOrSend(lv, p, l.item, 1, true);
    if (ImGui::Button(("Buy 10  \xE2\x80\x94  " + coinText(l.sell * 10)).c_str(), ImVec2(w, 26 * z))) marketDealOrSend(lv, p, l.item, 10, true);
    if (ImGui::Button("Sell 1", ImVec2(w, 26 * z))) marketDealOrSend(lv, p, l.item, 1, false);
    if (ImGui::Button("Sell 10", ImVec2(w, 26 * z))) marketDealOrSend(lv, p, l.item, 10, false);
    if (ImGui::Button(("Sell all (" + std::to_string(have) + ")").c_str(), ImVec2(w, 26 * z)) && have > 0) marketDealOrSend(lv, p, l.item, have, false);
    ImGui::Dummy(ImVec2(1, 6 * z));
    ImGui::TextDisabled("%s \xC2\xB7 %s \xC2\xB7 %s", economyName(k->economy), wealthName(k->wealth), conflictName(k->conflict));
  }
}

} // namespace dq
