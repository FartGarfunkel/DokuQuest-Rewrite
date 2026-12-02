// ui/station_apps.cpp — see station_apps.h. The apps:
//   bank    your account: the balance, the coins you carry; cash coins in (all, or so many), draw so many out; the
//           account's last entries (sim/wallet.h)
//   trade   a stall's goods: what it sells, then what it wants, each with its price against your account (sim/station.h)
//   jobs    the job board: today's jobs, the one chosen with its pay and how far along you are
//   market  the trade terminal's goods at this system's prices (sim/market.h), when the market is built
// Up and down (the d-pad) choose a row, A presses it; the mouse (or a screen's pointer) clicks the same buttons.
#include "ui/station_apps.h"
#include "ui/ui.h"
#include "ui/book.h"
#include "client/app.h"
#include "client/session.h"
#include "sim/station.h"
#include "sim/wallet.h"
#include "sim/ship_workshop.h"
#include "sim/ship_modules.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/crafting.h"
#include "core/registry.h"
#include <imgui.h>
#include <functional>

namespace dq {

// the market's app lives with the market (ui/market_app.cpp); null until it's there
void marketAppDraw(App& a, Level& lv, Player& p, StationAppState& st, const StationAppIn& in, int page);

namespace {

std::string label(const std::string& k) { const ItemDef* d = reg().item(k); return d ? d->name : k; }

// a run of choosable buttons, each always pressable (a press with nothing to do says why): the chosen one lit. Under the
// UI library's own controller focus (the book's, the tablet's host) the focused one is the choice and A or a click
// presses it; a host without that focus passes its d-pad and A in `in`. Returns the one pressed (-1 none); dim: rows that
// would do nothing now, drawn faint
int buttonRun(StationAppState& st, const StationAppIn& in, const std::vector<std::pair<std::string, bool>>& rows, float h) {
  const int n = (int)rows.size();
  if (!n) return -1;
  st.sel = std::clamp(st.sel, 0, n - 1);
  if (in.down) st.sel = (st.sel + 1) % n;
  if (in.up) st.sel = (st.sel + n - 1) % n;
  int hit = -1;
  for (int i = 0; i < n; i++) {
    ImGui::PushID(i);
    const bool chosen = st.sel == i;
    if (chosen) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonHovered));
    if (st.focusFirst && i == st.sel) { ImGui::SetKeyboardFocusHere(); st.focusFirst = false; }   // (opened with the pad: the chosen row lit)
    if (!rows[i].second) ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * 0.55f);
    if (ImGui::Button(rows[i].first.c_str(), ImVec2(ImGui::GetContentRegionAvail().x, h))) { st.sel = i; hit = i; }
    if (ImGui::IsItemFocused()) st.sel = i;   // (the controller's focus is the choice)
    if (!rows[i].second) ImGui::PopStyleVar();
    if (chosen) ImGui::PopStyleColor();
    ImGui::PopID();
  }
  if (in.ok) hit = st.sel;
  return hit;
}

// ---- bank ----
void bankDraw(App& a, Level& lv, Player& p, StationAppState& st, const StationAppIn& in, int page) {
  const float z = ui::Z();
  const i64 bal = walletBalance(p);
  const int carried = coinsCarried(p);
  if (page == 0) {
    ui::bookPageTitle(a, "Bank");
    ImGui::TextDisabled("Your account, kept on you wherever you go");
    ImGui::Dummy(ImVec2(1, 4 * z));
    {
      ImDrawList* dl = ImGui::GetWindowDrawList();
      const ImVec2 at = ImGui::GetCursorScreenPos();
      const float is = 28 * z;
      ui::drawIcon(dl, WALLET_COIN, at, is);
      const std::string t = coinText(bal);
      ui::text(dl, ui::F_BIG, ImVec2(at.x + is + 8 * z, at.y + (is - ui::textSize(ui::F_BIG, t.c_str()).y) * 0.5f), ui::ink::head, t.c_str());
      ImGui::Dummy(ImVec2(1, is + 4 * z));
    }
    ImGui::Text("Carried in your bags: %s", coinText(carried).c_str());
    ImGui::Dummy(ImVec2(1, 6 * z));
    const int amt = std::max(1, st.amount);
    std::vector<std::pair<std::string, bool>> rows = {
      {"Cash in all your coins (" + coinNumber(carried) + ")", carried > 0},
      {"Cash in " + coinText(std::min(amt, std::max(carried, 1))), carried > 0},
      {"Draw out " + coinText(amt), bal >= amt},
      {"Coins at a time: " + coinNumber(amt) + "  (A for more)", true}};
    const int hit = buttonRun(st, in, rows, 30 * z);
    auto say = [&](const std::string& t) { if (lv.fx) lv.fx->message(p.id, t); };
    if ((hit == 0 || hit == 1) && carried <= 0) say("You carry no gold coins to cash in");
    else if (hit == 0) walletOrSend(lv, p, "deposit", -1);
    else if (hit == 1) walletOrSend(lv, p, "deposit", std::min(amt, carried));
    else if (hit == 2 && bal < amt) say("Your account holds only " + coinText(bal));
    else if (hit == 2) walletOrSend(lv, p, "withdraw", amt);
    else if (hit == 3) { static const int STEPS[] = {1, 10, 50, 100, 500}; int k = 0; while (k < 4 && STEPS[k] <= amt) k++; st.amount = STEPS[k] == amt || STEPS[k] < amt ? 1 : STEPS[k]; if (amt >= 500) st.amount = 1; }
    ImGui::Dummy(ImVec2(1, 6 * z));
    ImGui::TextWrapped("Coins drawn out are good in the villages. Everything at a station is paid from the account.");
  } else {
    ui::bookPageTitle(a, "The account");
    const json& L = walletLog(p);
    if (L.empty()) ImGui::TextDisabled("Nothing in or out yet.");
    for (int i = (int)L.size() - 1; i >= 0; i--) {
      const json& e = L[i];
      const i64 n = e.value("n", (i64)0);
      const std::string what = e.value("w", std::string());
      ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(n >= 0 ? ui::ink::good : ui::ink::bad));
      ImGui::Text("%s%s", n >= 0 ? "+" : "-", coinNumber(n < 0 ? -n : n).c_str());
      ImGui::PopStyleColor();
      ImGui::SameLine(90 * z);
      ImGui::TextUnformatted(what.c_str());
      ImGui::SameLine(ImGui::GetContentRegionAvail().x + ImGui::GetCursorPosX() - 50 * z);
      ImGui::TextDisabled("day %d", (int)e.value("d", (i64)0) + 1);
    }
  }
}

// ---- trade (a stall's) ----
void tradeDraw(App& a, Level& lv, Player& p, StationAppState& st, const StationAppIn& in, int page) {
  const float z = ui::Z();
  stationTradeWorld(&lv);
  const auto T = stationTrade(st.stall);
  Bags bags{&p.inv, nullptr};
  // one choice across both pages: what it sells, then what it wants
  std::vector<int> order;
  for (int i = 0; i < (int)T.size(); i++) if (T[i].stationSells) order.push_back(i);
  const int nSell = (int)order.size();
  for (int i = 0; i < (int)T.size(); i++) if (!T[i].stationSells) order.push_back(i);
  const int n = (int)order.size();
  if (page == 0 && n) {
    st.sel = std::clamp(st.sel, 0, n - 1);
    if (in.down) st.sel = (st.sel + 1) % n;
    if (in.up) st.sel = (st.sel + n - 1) % n;
  }
  int deal = -1;
  auto line = [&](int k) {
    const TradeLine& t = T[order[k]];
    ImGui::PushID(k);
    const bool chosen = st.sel == k;
    if (chosen) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonHovered));
    const int price = stationPrice(p, t);
    const std::string lbl = std::to_string(t.n) + " " + (t.shown.empty() ? label(t.item) : t.shown) + (t.stationSells ? "  \xE2\x80\x94  " : "  \xE2\x86\x92  ") + coinText(price);
    if (ImGui::Button(lbl.c_str(), ImVec2(ImGui::GetContentRegionAvail().x, 28 * z))) { st.sel = k; deal = k; }
    if (ImGui::IsItemFocused()) st.sel = k;   // (the controller's focus is the choice)
    if (chosen) ImGui::PopStyleColor();
    if (!t.stationSells) ImGui::TextDisabled("   you have %d", bags.count(t.item));
    ImGui::PopID();
  };
  if (page == 0) {
    ui::bookPageTitle(a, "For sale");
    ImGui::TextDisabled("Your account: %s \xC2\xB7 here you're a %s", coinText(walletBalance(p)).c_str(), stationStandingName(p));
    ImGui::Dummy(ImVec2(1, 4 * z));
    for (int k = 0; k < nSell; k++) line(k);
    if (!nSell) ImGui::TextDisabled("Nothing for sale here.");
    if (in.ok && n) deal = st.sel;
  } else {
    ui::bookPageTitle(a, "Wanted");
    for (int k = nSell; k < n; k++) line(k);
    if (nSell == n) ImGui::TextDisabled("They buy nothing here.");
  }
  if (deal >= 0 && deal < n) stationDealOrSend(lv, p, st.stall, order[deal]);
}

// ---- jobs ----
void jobsDraw(App& a, Level& lv, Player& p, StationAppState& st, const StationAppIn& in, int page) {
  const float z = ui::Z();
  const auto J = stationJobs(lv, p.realm);
  const int n = (int)J.size();
  if (page == 0) {
    ui::bookPageTitle(a, "Job Board");
    ImGui::TextDisabled("Today's jobs \xC2\xB7 you're a %s here (%d)", stationStandingName(p), stationStanding(p));
    ImGui::Dummy(ImVec2(1, 4 * z));
    std::vector<std::pair<std::string, bool>> rows;
    for (int i = 0; i < n; i++) {
      const JobState s = stationJobState(p, J[i], lv.info.day);
      const std::string mark = s.done ? "  [done]" : s.taken ? (s.have >= J[i].need ? "  [ready]" : "  [" + std::to_string(s.have) + "/" + std::to_string(J[i].need) + "]") : "";
      rows.push_back({J[i].title + mark, !s.done && !(s.taken && s.have < J[i].need)});
    }
    if (!n) ImGui::TextWrapped("The board is empty today.");
    const int hit = buttonRun(st, in, rows, 30 * z);
    if (hit >= 0) stationJobOrSend(lv, p, J[hit].id);
  } else if (n) {
    const StationJob& j = J[std::clamp(st.sel, 0, n - 1)];
    const JobState s = stationJobState(p, j, lv.info.day);
    ui::bookPageTitle(a, j.title.c_str());
    ImGui::TextWrapped("%s", j.text.c_str());
    ImGui::Dummy(ImVec2(1, 6 * z));
    ImGui::Text("Pay: %s into your account, %d experience", coinText(j.pay).c_str(), j.xp);
    ImGui::Dummy(ImVec2(1, 6 * z));
    if (s.done) ImGui::TextDisabled("Done today.");
    else if (!s.taken) ImGui::TextDisabled("A takes it.");
    else if (s.have >= j.need) ImGui::Text("Ready: A turns it in.");
    else ImGui::Text("%s: %d of %d", j.kind == "deliver" ? "You carry" : "Killed", s.have, j.need);
  }
}

// ---- blueprints (the vendor's: sim/ship_workshop.h, the modules registry)
void blueprintsDraw(App& a, Level& lv, Player& p, StationAppState& st, const StationAppIn& in, int page) {
  const float z = ui::Z();
  const auto keys = blueprintStock();
  const int n = (int)keys.size();
  if (page == 0) {
    ui::bookPageTitle(a, "Ship Blueprints");
    ImGui::TextDisabled("Your account: %s \xC2\xB7 the workshop by the build pad builds what you know", coinText(walletBalance(p)).c_str());
    ImGui::Dummy(ImVec2(1, 4 * z));
    std::vector<std::pair<std::string, bool>> rows;
    for (const std::string& k : keys) {
      const ShipModuleDef* d = shipModule(k);
      const bool known = blueprintKnown(p, k);
      rows.push_back({(d ? d->name : k) + (known ? "  [known]" : "  \xE2\x80\x94  " + coinText(blueprintPrice(k))), !known && walletBalance(p) >= blueprintPrice(k)});
    }
    if (!n) ImGui::TextWrapped("No blueprints on offer.");
    const int hit = buttonRun(st, in, rows, 28 * z);
    if (hit >= 0 && hit < n) buyBlueprintOrSend(lv, p, keys[hit]);
  } else if (n) {
    const std::string& k = keys[std::clamp(st.sel, 0, n - 1)];
    const ShipModuleDef* d = shipModule(k);
    const ShipModuleKind* kind = d ? shipModuleKind(d->kind) : nullptr;
    ui::bookPageTitle(a, d ? d->name.c_str() : k.c_str());
    ImGui::TextDisabled("%s%s", kind ? kind->name.c_str() : "", d && d->spine ? " \xC2\xB7 a section of the hull" : " \xC2\xB7 mounted on a section");
    ImGui::Dummy(ImVec2(1, 6 * z));
    if (d) for (auto& [s, v] : d->stats) ImGui::Text("%s %s%g", s.c_str(), v >= 0 ? "+" : "", v);
    if (d && d->stats.empty()) ImGui::TextDisabled("Its look and its fittings, nothing more to the ship's numbers.");
    ImGui::Dummy(ImVec2(1, 6 * z));
    if (blueprintKnown(p, k)) ImGui::TextDisabled("Known: build it at the workshop with your ship on the build pad.");
    else ImGui::Text("%s from your account. A buys it.", coinText(blueprintPrice(k)).c_str());
  }
}

}  // namespace

const std::vector<StationAppInfo>& stationAppList() {
  static const std::vector<StationAppInfo> L = {{"market", "Market", "emerald"}, {"trade", "Trade", "chest"}, {"bank", "Bank", "gold_coin"}, {"jobs", "Jobs", "writable_book"},
                                                {"blueprints", "Blueprints", "paper"}};
  return L;
}
const StationAppInfo* stationAppInfo(const std::string& key) { for (const auto& i : stationAppList()) if (key == i.key) return &i; return nullptr; }

void stationAppDraw(App& a, Level& lv, Player& p, StationAppState& st, const StationAppIn& in, int page) {
  if (st.app == "bank") bankDraw(a, lv, p, st, in, page);
  else if (st.app == "trade") tradeDraw(a, lv, p, st, in, page);
  else if (st.app == "jobs") jobsDraw(a, lv, p, st, in, page);
  else if (st.app == "market") marketAppDraw(a, lv, p, st, in, page);
  else if (st.app == "blueprints") blueprintsDraw(a, lv, p, st, in, page);
}

namespace {
class TerminalScreen : public Screen {
public:
  TerminalScreen(std::string title, std::vector<StationAppState> apps, int start) : title(std::move(title)), apps(std::move(apps)), cur(start) {}
  const char* id() const override { return "terminal"; }
  bool pausesGame() const override { return false; }
  void update(App& a, double) override {
    frames++;
    if (frames > 1 && a.input.pressed(Act::Inventory)) a.popScreen();
  }
  void draw(App& a) override {
    GameSession* s = a.session && a.session->player ? a.session.get() : nullptr;
    if (!s || apps.empty()) { a.popScreen(); return; }
    Level& lv = *s->level; Player& p = *s->player;
    Input& in = a.input;
    const int n = (int)apps.size();
    if (n > 1 && frames > 1) {
      if (in.pressed(Act::MenuTabRight)) cur = (cur + 1) % n;
      if (in.pressed(Act::MenuTabLeft)) cur = (cur + n - 1) % n;
    }
    cur = std::clamp(cur, 0, n - 1);
    if (frames == 2 && in.usingPad()) apps[cur].focusFirst = true;
    const StationAppIn ain;   // (the d-pad and A go through the UI library's own focus here: the app's buttons take them)
    const float z = ui::Z();
    ui::bookPagesBegin(a, "##terminal");
    if (n > 1) {   // the apps along the top: the open one lit (LB / RB, or a click)
      for (int i = 0; i < n; i++) {
        const StationAppInfo* I = stationAppInfo(apps[i].app);
        if (i) ImGui::SameLine();
        const bool on = i == cur;
        if (on) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
        if (ImGui::Button(I ? I->name : apps[i].app.c_str(), ImVec2(0, 24 * z))) cur = i;
        if (on) ImGui::PopStyleColor();
      }
      ImGui::SameLine(); ImGui::TextDisabled(in.usingPad() ? "LB / RB" : "Q / E");
      ImGui::Dummy(ImVec2(1, 2 * z));
    } else ImGui::TextDisabled("%s", title.c_str());
    stationAppDraw(a, lv, p, apps[cur], ain, 0);
    ui::bookPagesRight("##terminal-r");
    StationAppIn none;
    stationAppDraw(a, lv, p, apps[cur], none, 1);
    ImGui::Dummy(ImVec2(1, 8 * z));
    ImGui::TextDisabled("Up and down choose \xC2\xB7 A presses \xC2\xB7 E closes");
    ui::bookPagesEnd();
  }
private:
  std::string title;
  std::vector<StationAppState> apps;
  int cur = 0, frames = 0;
};
}  // namespace

std::unique_ptr<Screen> makeTerminalScreen(const std::string& title, const std::vector<StationAppState>& apps, int start) {
  return std::make_unique<TerminalScreen>(title, apps, start);
}

} // namespace dq
