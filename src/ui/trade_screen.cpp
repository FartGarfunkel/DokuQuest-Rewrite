// ui/trade_screen.cpp — the waystation's trade (sim/station.h), written in the book: on the left what it sells, on the
// right what it buys, each with its price in gold coins and how many you have. Up and down (the d-pad) go through them all,
// A (or the button) deals once.
#include "ui/ui.h"
#include "ui/book.h"
#include "client/app.h"
#include "client/session.h"
#include "sim/station.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/crafting.h"
#include "core/registry.h"
#include <imgui.h>

namespace dq {

namespace {

class TradeScreen : public Screen {
public:
  TradeScreen(std::string stall, std::string title) : stall(std::move(stall)), title(std::move(title)) {}
  const char* id() const override { return "trade"; }
  bool pausesGame() const override { return false; }
  void update(App& a, double) override { if (a.input.pressed(Act::Inventory)) a.popScreen(); }
  void draw(App& a) override {
    GameSession* s = a.session && a.session->player ? a.session.get() : nullptr;
    if (!s) { a.popScreen(); return; }
    Level& lv = *s->level; Player& p = *s->player;
    const float z = ui::Z();
    stationTradeWorld(&lv);
    const auto T = stationTrade(stall);
    const int n = (int)T.size();
    Input& in = a.input;
    if (n) {
      if (in.pressed(Act::MenuDown) || in.pressed(Act::MenuRight)) sel = (sel + 1) % n;
      if (in.pressed(Act::MenuUp) || in.pressed(Act::MenuLeft)) sel = (sel + n - 1) % n;
      sel = std::clamp(sel, 0, n - 1);
    }
    const bool ok = in.pressed(Act::MenuOk);
    Bags bags{&p.inv, nullptr};
    auto name = [](const std::string& k) { const ItemDef* d = reg().item(k); return d ? d->name : k; };
    int deal = -1;
    auto line = [&](int i) {
      const TradeLine& t = T[i];
      ImGui::PushID(i);
      const bool chosen = sel == i;
      if (chosen) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonHovered));
      const int price = stationPrice(p, t);
      std::string label = t.stationSells ? std::to_string(t.n) + " " + name(t.item) + "  \xE2\x80\x94  " + std::to_string(price) + " coin" + (price == 1 ? "" : "s")
                                         : std::to_string(t.n) + " " + name(t.item) + "  \xE2\x86\x92  " + std::to_string(price) + " coin" + (price == 1 ? "" : "s");
      if (ImGui::Button(label.c_str(), ImVec2(ImGui::GetContentRegionAvail().x, 28 * z))) { sel = i; deal = i; }
      if (chosen) ImGui::PopStyleColor();
      if (!t.stationSells) ImGui::TextDisabled("   you have %d", bags.count(t.item));
      ImGui::PopID();
    };
    ui::bookPagesBegin(a, "##trade");
    ui::bookPageTitle(a, title.c_str());
    { const int purse = stationPurse(p); ImGui::TextDisabled("Your purse: %d gold coin%s \xC2\xB7 here you're a %s", purse, purse == 1 ? "" : "s", stationStandingName(p)); }
    ImGui::Dummy(ImVec2(1, 4 * z));
    ImGui::TextUnformatted("For sale");
    for (int i = 0; i < n; i++) if (T[i].stationSells) line(i);
    ui::bookPagesRight("##trade-r");
    ui::bookPageTitle(a, "Wanted");
    for (int i = 0; i < n; i++) if (!T[i].stationSells) line(i);
    ImGui::Dummy(ImVec2(1, 8 * z));
    ImGui::TextDisabled("Up and down choose \xC2\xB7 A deals once \xC2\xB7 E closes");
    ui::bookPagesEnd();
    if (ok && n) deal = sel;
    if (deal >= 0) stationDealOrSend(lv, p, stall, deal);   // (a guest's goes to the host)
  }
private:
  std::string stall, title; int sel = 0;
};

}  // namespace

std::unique_ptr<Screen> makeTradeScreen(const std::string& stall, const std::string& title) { return std::make_unique<TradeScreen>(stall, title); }

} // namespace dq
