// ui/settle_talk.cpp — talking to a settlement's folk (sim/settlements.h), on a sheet that comes up beside them where they
// stand (ui/world_screens.h: pointed at and pressed like any screen in the world, the pad's d-pad stepping between its
// buttons, A pressing, LB / RB its pages, B stepping back): no menu over the view.
//   TALK   who they are (their name, their trade, their people and their settlement), what they say (another word for
//          more), your standing with their people, and what you can do with them here: hand over a parcel that's for
//          them, rent a bed (the innkeeper), their wares, their work
//   WARES  their trade lines (what they sell, what they buy), the chosen one's price by your standing, your coins, BUY
//          or SELL; a line kept for their friends shows what standing it wants
//   WORK   today's job from them, what it pays, TAKE IT; the ones you've taken from them, how they stand, TURN IN
#include "ui/screen_apps.h"
#include "client/session.h"
#include "sim/settlements.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/crafting.h"
#include "sim/wallet.h"
#include "core/registry.h"
#include <algorithm>
#include <map>

namespace dq {

namespace {
constexpr float M = 6;
std::string upper(std::string s) { for (char& c : s) c = (char)std::toupper((unsigned char)c); return s; }
std::string fit(const TouchUi& ui, std::string s, float w, float size = 1) { while (s.size() > 1 && ui.textWidth(s, size) > w) s.pop_back(); return s; }
std::map<u32, std::string> g_said;   // (the last thing a settler said to you after a press: its words on the sheet)
}  // namespace

void settleTalkSaid(u32 npc, const std::string& s) { g_said[npc] = s; }

void settleTalkApp(TouchUi& ui, ScreenState& st, AppCtx& c, float y, SApp app) {
  Level* lv = c.s && c.s->level ? c.s->level.get() : nullptr;
  Player* p = c.s ? c.s->player : nullptr;
  Entity* e = lv ? lv->entity(c.npc) : nullptr;
  const json* F = e ? settlerOf(*e) : nullptr;
  if (!lv || !p || !F) { ui.text(vec2(M, y + 4), "...", ui.th.dim); return; }
  const SettleRef R = settlementOf(*e);
  if (!R.plan) { ui.text(vec2(M, y + 4), "...", ui.th.dim); return; }
  const SettlePlan& P = *R.plan;
  const int fi = F->value("i", -1);
  const std::string role = F->value("k", std::string("settle_folk")).substr(7), name = F->value("n", std::string("Someone"));
  const std::string people = settleTable()["cultures"].value(F->value("pk", std::string("human")), json::object()).value("name", std::string());
  json act = {{"site", F->value("site", json())}, {"i", fi}, {"realm", e->realm}};
  auto send = [&](json a, const char* word) {
    a.update(act);
    std::string said;
    if (lv->isRemote()) settleActOrSend(*lv, *p, a);
    else settleAct(*lv, *p, a, &said);
    if (!said.empty()) g_said[c.npc] = said;
    st.note = word; st.noteAt = ui.time;
  };
  const float W = ui.size.x - 2 * M;
  const std::string title = settleRoleTitle(role);
  if (app == SApp::Talk) {
    ui.text(vec2(M, y), fit(ui, upper(name) + (title.empty() ? "" : ", " + upper(title)), W), ui.th.hot);
    y += 15;
    ui.text(vec2(M, y), fit(ui, people + " of " + P.name, W), ui.th.dim);
    y += 18;
    std::string line;
    auto it = g_said.find(c.npc);
    if (it != g_said.end() && st.filter == 0) line = it->second;
    else line = settleLine(*lv, *e, st.filter);
    ui.wrap(vec2(M, y), W, "\"" + line + "\"", ui.th.ink, 1, 4, 14);
    y += 4 * 14 + 4;
    const double rep = settleRep(*p, P.people);
    ui.text(vec2(M, y), fit(ui, "To the " + people + ": " + std::string(settleStepName(settleStep(rep))), W), ui.th.accent);
    y += 18;
    // what you can do here, a button a row
    const float bh = 19, gap = 3;
    int row = 0;
    auto btn = [&](const char* id, const std::string& label, bool on = true) {
      const float yy = y + row * (bh + gap);
      const float x0 = M + (row % 2) * (W / 2 + 2), x1 = x0 + W / 2 - 2;
      const bool t = ui.button(touchId(id), vec2(x0, y + (row / 2) * (bh + gap)), vec2(x1, y + (row / 2) * (bh + gap) + bh), fit(ui, label, W / 2 - 10).c_str(), on);
      (void)yy;
      row++;
      return t;
    };
    bool parcel = false;
    for (const ItemStack& s : p->inv) if (!s.empty() && s.id == "settle_parcel" && s.tag.is_object() && s.tag.value("to", std::string()) == P.id && s.tag.value("toFolk", -1) == fi) parcel = true;
    if (parcel && btn("parcel", "GIVE PARCEL")) send(json{{"op", "parcel"}}, "GIVEN");
    if (role == "innkeeper" && btn("room", settleHasRoom(*lv, *p, P.id) ? "BED: PAID" : "RENT A BED")) send(json{{"op", "room"}}, "A BED");
    if (btn("more", "ANOTHER WORD")) { st.filter++; g_said.erase(c.npc); }
    if (!settleLines(*lv, *p, P, fi).empty() && btn("wares", "WARES")) { st.app = 1; st.sel = 0; st.scroll = 0; }
    if (btn("work", "WORK?")) { st.app = 2; st.sel = 0; st.scroll = 0; }
    if (btn("bye", "GOODBYE")) st.wantClose = true;
    return;
  }
  if (app == SApp::Wares) {
    const auto L = settleLines(*lv, *p, P, fi);
    const int n = (int)L.size();
    ui.text(vec2(M, y), fit(ui, upper(name) + "'S WARES", W), ui.th.hot);
    y += 15;
    ui.text(vec2(M, y), "COINS " + std::to_string(c.remote ? 0 : coinsCarried(*p)) + "  ACCOUNT " + std::to_string((long long)walletBalance(*p)), ui.th.accent);
    y += 18;
    if (!n) { ui.text(vec2(M, y), "NOTHING TO TRADE", ui.th.dim); return; }
    st.sel = std::clamp(st.sel, 0, n - 1);
    const float colW = std::floor(ui.size.x * 0.58f), rh = 18;
    const int shown = std::max(1, (int)((ui.size.y - M - y) / rh));
    st.scroll = std::clamp(st.scroll, 0.f, (float)std::max(0, n - shown));
    const int first = (int)st.scroll;
    for (int i = first; i < n && i < first + shown; i++) {
      const SettleLine& t = L[(size_t)i];
      const float yy = y + (i - first) * rh;
      const std::string label = std::string(t.sells ? "BUY " : "SELL ") + std::to_string(t.n) + " " + upper(t.shown) + (t.locked ? " *" : "");
      if (ui.button(TAB_ID + 50 + i, vec2(M, yy), vec2(colW - 5, yy + rh - 2), fit(ui, label, colW - M - 12).c_str(), true, i == st.sel)) st.sel = i;
    }
    const SettleLine& t = L[(size_t)st.sel];
    const float cx = colW + 4, cw = ui.size.x - cx - M;
    float yy = y;
    Bags bags{&p->inv, nullptr};
    for (const std::string& s : {upper(t.shown), std::string("X") + std::to_string(t.n), coinText(t.price), t.locked ? "FOR A " + upper(settleStepName(t.standing)) : t.sells ? std::string("FOR SALE") : "YOU HAVE " + std::to_string(bags.count(t.item))}) {
      ui.text(vec2(cx, yy), fit(ui, s, cw), yy == y ? ui.th.hot : ui.th.ink); yy += 14;
    }
    if (ui.button(touchId("deal"), vec2(cx, ui.size.y - M - 24), vec2(ui.size.x - M, ui.size.y - M), t.item == "room" ? "RENT" : t.sells ? "BUY" : "SELL", !c.remote && !t.locked))
      send(json{{"op", "deal"}, {"line", st.sel}}, t.sells ? "BOUGHT" : "SOLD");
    return;
  }
  // WORK
  ui.text(vec2(M, y), fit(ui, "WORK FROM " + upper(name), W), ui.th.hot);
  y += 18;
  const std::vector<std::string> mineQ = settleQuestsFrom(*p, P.id, fi);
  if (!mineQ.empty()) {
    const json* q = nullptr;
    for (auto& [k, v] : p->data["settle"]["q"].items()) if (k == mineQ[0]) q = &v;
    if (q) {
      const int lines = ui.wrap(vec2(M, y), W, q->value("text", std::string()), ui.th.ink, 1, 4, 14);
      y += lines * 14 + 4;
      ui.wrap(vec2(M, y), W, settleQuestStatus(*lv, *p, *q), ui.th.accent, 1, 2, 14);
      const bool ready = settleQuestReady(*lv, *p, *q);
      if (ui.button(touchId("turnin"), vec2(M, ui.size.y - M - 24), vec2(ui.size.x - M, ui.size.y - M), ready ? "TURN IN" : "NOT YET", !c.remote && ready))
        send(json{{"op", "turnin"}, {"q", mineQ[0]}}, "DONE");
    }
    return;
  }
  const json offer = settleOffer(*lv, *p, P, fi, e->realm);
  if (offer.is_null()) {
    const json& busy = settleTable()["talk"].value("busy", json::array());
    ui.wrap(vec2(M, y), W, "\"" + (busy.empty() ? std::string("Nothing today.") : busy[(size_t)(fi % std::max<size_t>(1, busy.size()))].get<std::string>()) + "\"", ui.th.dim, 1, 4, 14);
    return;
  }
  const int lines = ui.wrap(vec2(M, y), W, "\"" + offer.value("text", std::string()) + "\"", ui.th.ink, 1, 5, 14);
  y += lines * 14 + 6;
  std::string pay = coinText(offer.value("pay", 0));
  if (offer.contains("tech")) pay += " + AN UPGRADE MODULE";
  else if (offer.contains("gear")) { const ItemDef* d = reg().item(offer["gear"].get<std::string>()); pay += " + " + upper(d ? d->name : std::string("GEAR")); }
  ui.text(vec2(M, y), fit(ui, "PAYS " + upper(pay), W), ui.th.good);
  y += 15;
  ui.text(vec2(M, y), fit(ui, "STANDING +" + std::to_string(offer.value("rep", 0)) + " WITH THE " + upper(people), W), ui.th.dim);
  if (ui.button(touchId("take"), vec2(M, ui.size.y - M - 24), vec2(ui.size.x - M, ui.size.y - M), "TAKE IT", !c.remote)) send(json{{"op", "take"}}, "TAKEN");
}

}  // namespace dq
