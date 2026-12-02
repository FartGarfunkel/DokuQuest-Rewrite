// ui/tablet_screens.cpp — see tablet_screens.h
#include "ui/tablet_screens.h"
#include "ui/ui.h"
#include "ui/book.h"
#include "ui/theme.h"
#include "client/app.h"
#include "client/session.h"
#include "sim/gear_stats.h"
#include "ui/wallet_ui.h"
#include "sim/gear_level.h"
#include "sim/combat_rpg.h"
#include "sim/tech.h"
#include "sim/suit.h"
#include "sim/player.h"
#include "sim/inventory.h"
#include "core/registry.h"
#include <imgui.h>
#include <cmath>

namespace dq {
using namespace ui;

namespace {
Player* me(App& a) { return a.session && a.session->player && !a.session->player->dead ? a.session->player : nullptr; }
std::string iconOr(std::initializer_list<const char*> ks) { for (const char* k : ks) if (k && reg().item(k)) return k; return std::string(); }   // (called with the list in place: it lives through the call)
ImU32 kindInk(char k) {
  switch (k) { case 'g': return ink::good; case 'l': return ink::key; case 't': return col::rgb(0x8fe3ff); case 'e': return col::rgb(0xc8a0ff); case 'x': return ink::bad; default: return ink::text; }
}
const char* kindWord(char k) {
  switch (k) { case 'b': return "base"; case 'p': return "gear"; case 'l': return "level"; case 'g': return "gem"; case 't': return "tech"; case 'e': return "enchant"; case 'c': return "charm"; case 's': return "suit"; case 'w': return "clothes"; default: return ""; }
}
std::string statIcon(const std::string& key) {
  if (key == "health") return iconOr({"golden_apple", "apple"});
  if (key == "energy") return iconOr({"sugar", "feather"});
  if (key == "mana") return iconOr({"lapis_lazuli", "enchanted_book"});
  if (key == "protection") return iconOr({"iron_chestplate", "shield"});
  if (key == "damage") return iconOr({"iron_sword"});
  if (key == "resist.fire") return iconOr({"magma_cream", "flint_and_steel"});
  if (key == "resist.blast") return iconOr({"tnt", "gunpowder"});
  if (key == "resist.arrow") return iconOr({"arrow"});
  if (key == "resist.fall") return iconOr({"feather"});
  if (key == "resist.magic") return iconOr({"enchanted_book", "book"});
  if (key == "resist.radiation") return iconOr({"patchwork_helmet", "glowstone_dust"});
  if (key == "speed") return iconOr({"leather_boots", "sugar"});
  if (key == "air") return iconOr({"patchwork_helmet", "glass_bottle"});
  if (key == "warmth") return iconOr({"homespun_jacket", "leather_chestplate", "wool"});
  return iconOr({"book"});
}
}  // namespace

// ---- Stats -----------------------------------------------------------------------------------------------------------
class StatsScreen : public Screen {
public:
  const char* id() const override { return "stats"; }
  bool pausesGame() const override { return false; }
  void update(App& a, double) override {
    frames++;
    if (!me(a)) { a.popScreen(); return; }
    if (frames > 1 && (inventoryClosePressed(a, true) || a.input.pressed(Act::Skills))) a.popScreen();
  }
  void draw(App& a) override {
    Player* p = me(a);
    if (!p) return;
    const float z = Z();
    book.keysTurn = true;
    book.begin(a, "##stats", {{"Stats", "iron_chestplate"}});
    const std::vector<StatLine> L = gearStats(*p);
    BookRows r;
    book.heading(r, "Your gear");
    book.para(r, "No levels of your own: what you can take and deal is what you wear and hold, its level, its gems and your tech.", ink::muted, F_SMALL);
    {   // the level creatures measure you by
      const int gs = gearScore(*p), cl = playerCombatLevel(*p);
      book.para(r, "Creatures size you up at level " + std::to_string(cl) + " (your gear " + std::to_string(gs) + (cl > gs ? ", and how far you have come" : "") + ")", ink::key, F_SMALL);
    }
    book.gap(r, 6 * z);
    bool resistHead = false;
    for (const StatLine& l : L) {
      if (l.group == "resist" && !resistHead) { resistHead = true; book.sub(r, "Resistances"); }
      statRows(r, l, z);
    }
    walletStatsRows(book, r, *p);   // your bank account (ui/wallet_ui.h)
    if (p->stats.is_object() && p->stats.contains("setAside")) {
      book.gap(r, 6 * z);
      book.para(r, "Your old skills, talents and attribute points are set aside: your gear and its levels carry you now.", ink::muted, F_SMALL);
    }
    book.draw({r});
    book.hint("Each number with where it comes from: the pieces you wear and hold, their levels, their gems, your tech \xC2\xB7 K or B closes");
    book.end();
  }
private:
  Book book;
  int frames = 0;
  void statRows(BookRows& r, const StatLine& l, float z) {
    const float lh = textSize(F_BODY, "Ag").y, ih = std::round(lh * 1.25f);
    BookRow head; head.h = ih + 4 * z; head.keep = true;
    const std::string icon = statIcon(l.key), name = l.name, val = statValueText(l);
    head.draw = [icon, name, val, ih, z](ImDrawList* dl, ImVec2 q, float w) {
      if (!icon.empty()) drawIcon(dl, icon, ImVec2(q.x, q.y), ih, 1.f);
      text(dl, F_BODY, ImVec2(q.x + ih + 5 * z, q.y + (ih - textSize(F_BODY, "Ag").y) * 0.5f), ink::head, name.c_str());
      const ImVec2 vs = textSize(F_BODY, val.c_str());
      text(dl, F_BODY, ImVec2(q.x + w - vs.x - 2 * z, q.y + (ih - vs.y) * 0.5f), ink::text, val.c_str());
    };
    r.push_back(std::move(head));
    for (const StatSource& s : l.src) {
      if (s.what.empty()) continue;
      const std::string t = statSourceText(s), kw = kindWord(s.kind);
      const ImU32 c = kindInk(s.kind);
      // (a long source wraps onto lines of its own: the row is as tall as they are)
      const float sh = textSize(F_SMALL, "Ag").y, kwW = textSize(F_SMALL, kw.c_str()).x + 8 * z;
      const std::vector<std::string> lines = Book::wrap(F_SMALL, t, book.pageW() - ih - 5 * z - kwW);
      BookRow row; row.h = std::max<size_t>(1, lines.size()) * sh + 2 * z;
      row.draw = [lines, kw, c, ih, z, sh](ImDrawList* dl, ImVec2 q, float w) {
        float y = q.y;
        for (const std::string& ln : lines) { text(dl, F_SMALL, ImVec2(q.x + ih + 5 * z, y), c, ln.c_str()); y += sh; }
        const ImVec2 ks = textSize(F_SMALL, kw.c_str());
        text(dl, F_SMALL, ImVec2(q.x + w - ks.x - 2 * z, q.y), ink::muted, kw.c_str());
      };
      r.push_back(std::move(row));
    }
    book.gap(r, 5 * z);
  }
};

// ---- Tech --------------------------------------------------------------------------------------------------------------
class TechScreen : public Screen {
public:
  const char* id() const override { return "tech"; }
  bool pausesGame() const override { return false; }
  void update(App& a, double) override {
    frames++;
    if (!me(a)) { a.popScreen(); return; }
    if (frames > 1 && inventoryClosePressed(a, true)) a.popScreen();
  }
  void draw(App& a) override {
    Player* p = me(a);
    if (!p) return;
    if (p->tech.size() < TECH_SLOTS) p->tech.resize(TECH_SLOTS);
    const float z = Z();
    // the rows the pad walks: the three slots (0..2), then each chip carried (100 + its bag index), then the kinds not found
    std::vector<int> order = {0, 1, 2};
    const PackInfo pk = packOf(*p);
    if (!pk.kind.empty()) order.push_back(3);   // (the pack on your back: its dampening switched)
    for (int i = 0; i < (int)p->inv.size(); i++) if (!p->inv[i].empty() && techOfItem(p->inv[i].id)) order.push_back(100 + i);
    bool press = false;
    if (!a.input.textActive) {
      Input& in = a.input;
      if (in.pressed(Act::MenuDown)) { cur = (cur + 1) % (int)order.size(); book.showSel(order[cur]); }
      if (in.pressed(Act::MenuUp)) { cur = (cur + (int)order.size() - 1) % (int)order.size(); book.showSel(order[cur]); }
      press = in.pressed(Act::MenuOk);
    }
    cur = std::clamp(cur, 0, (int)order.size() - 1);
    curId = order[cur];
    book.keysTurn = false;
    book.begin(a, "##tech", {{"Fitted", "tech_dash"}, {"Chips", "tech_scanner"}});
    BookRows fitted, chips;
    book.heading(fitted, "Fitted to your suit");
    book.para(fitted, "Three slots, each with its own button. Found and made over time: the ship's fabricator makes them, the waystation sells them.", ink::muted, F_SMALL);
    book.gap(fitted, 4 * z);
    for (int s = 0; s < TECH_SLOTS; s++) slotRow(a, *p, fitted, s, z, press && order[cur] == s);
    if (!pk.kind.empty()) { book.gap(fitted, 6 * z); book.sub(fitted, "The pack on your back"); packRow(a, *p, pk, fitted, z, press && order[cur] == 3); }
    book.heading(chips, "Your tech chips");
    bool any = false;
    for (int i = 0; i < (int)p->inv.size(); i++) if (!p->inv[i].empty() && techOfItem(p->inv[i].id)) { any = true; chipRow(*p, chips, i, z, press && order[cur] == 100 + i); }
    if (!any) book.para(chips, "None in your bag. Find them in the far places, make them at the ship's fabricator, or buy them at the waystation.", ink::text, F_SMALL);
    book.gap(chips, 6 * z);
    book.sub(chips, "Every kind of tech");
    for (const TechDef& t : techDefs()) {
      const std::string nm = std::string(t.name) + " \xC2\xB7 " + techSlotName(t.slot) + (t.energy > 0 ? " \xC2\xB7 " + std::to_string((int)t.energy) + " energy" : std::string());
      book.iconRow(chips, t.item, nm, t.does, techHas(*p, t.key) ? ink::good : ink::head, 1.f);
    }
    book.draw({fitted, chips});
    if (a.input.usingPad()) padHint(0, -1, "Fit / take off");
    book.hint("Click a chip to fit it, a slot to take its chip off \xC2\xB7 body tech: the dodge button \xC2\xB7 legs: jump in the air \xC2\xB7 head: Y");
    book.end();
    if (pendingFit >= 0) { fit(*p, pendingFit); pendingFit = -1; }
    if (pendingOff >= 0) { takeOff(*p, pendingOff); pendingOff = -1; }
    if (pendingDamp) { p->dampOff = !p->dampOff; pendingDamp = false; playClick(); }
  }
private:
  Book book;
  int frames = 0, cur = 0, curId = 0, pendingFit = -1, pendingOff = -1;
  bool pendingDamp = false;
  // the pack worn in the cape slot (sim/space_move.cpp): its fuel and canisters, and its dampening in no gravity (on: it
  // stops you when you let go; off: drift), switched by selecting the row
  void packRow(App& a, Player& p, const PackInfo& pk, BookRows& r, float z, bool press) {
    const float lh = textSize(F_BODY, "Ag").y, box = std::round(lh * 2.4f), sh = textSize(F_SMALL, "Ag").y;
    const ItemDef* d = reg().item(pk.item);
    const std::string icon = pk.item, name = d ? d->name : pk.item;
    const float f = pk.tank > 0 ? std::clamp(p.packFuel / pk.tank, 0.f, 1.f) : 0.f;
    const std::string fuel = p.creative() ? std::string("Fuel: no end to it in creative")
      : "Fuel " + std::to_string((int)std::ceil(f * 100)) + "% \xC2\xB7 " + std::to_string(pk.canisters) + " canister" + (pk.canisters == 1 ? "" : "s") + " in your bag";
    const bool off = p.dampOff;
    const std::string damp = off ? "Dampening off (drift): floating, you keep your way until you push against it"
                                 : "Dampening on: floating, the pack stops you when you let go and keeps you going where you look";
    const SDL_Scancode sc = a.input.keyFor(Act::Dampers);
    const std::string how = std::string("Select to switch \xC2\xB7 floating: tap sneak twice") + (sc != SDL_SCANCODE_UNKNOWN ? " or " + keyName(scancodeToCode(sc)) : std::string());
    const float tw = book.pageW() - box - 9 * z;
    const int nl = (int)Book::wrap(F_SMALL, fuel, tw).size() + (int)Book::wrap(F_SMALL, damp, tw).size() + (int)Book::wrap(F_SMALL, how, tw).size();
    BookRow row; row.h = std::max(box, lh * 1.75f + nl * sh) + 8 * z; row.sel = 3;
    if (press) pendingDamp = true;
    row.draw = [this, icon, name, fuel, damp, how, off, box, lh, sh, z](ImDrawList* dl, ImVec2 q, float w) {
      const ImVec2 mp = ImGui::GetIO().MousePos;
      const bool hot = mp.x >= q.x && mp.x < q.x + w && mp.y >= q.y && mp.y < q.y + box;
      if (hot || curId == 3) dl->AddRectFilled(ImVec2(q.x - 3 * z, q.y - 2 * z), ImVec2(q.x + w, q.y + box + 2 * z), ink::hilite, 4 * z);
      SlotLook lk; lk.round = true; lk.focus = curId == 3 && app().input.usingPad(); lk.hover = hot;
      drawSlot(dl, q, box, lk);
      drawIcon(dl, icon, ImVec2(q.x + box * 0.15f, q.y + box * 0.15f), box * 0.7f, 1.f);
      const float x = q.x + box + 7 * z, tw = w - box - 9 * z;
      text(dl, F_SMALL, ImVec2(x, q.y), ink::muted, "Cape slot \xC2\xB7 flies you in no gravity", tw);
      const char* tag = off ? "DRIFT" : "DAMPENING ON";
      const ImVec2 ts = textSize(F_SMALL, tag);
      text(dl, F_SMALL, ImVec2(q.x + w - ts.x - 2 * z, q.y), off ? col::rgb(0xffc45c) : col::rgb(0x8ce2ff), tag);
      text(dl, F_BODY, ImVec2(x, q.y + lh * 0.8f), ink::head, name.c_str(), tw);
      float yy = q.y + lh * 1.75f;
      for (const std::string& ln : Book::wrap(F_SMALL, fuel, tw)) { text(dl, F_SMALL, ImVec2(x, yy), ink::text, ln.c_str()); yy += sh; }
      for (const std::string& ln : Book::wrap(F_SMALL, damp, tw)) { text(dl, F_SMALL, ImVec2(x, yy), off ? col::rgb(0xffc45c) : col::rgb(0x8ce2ff), ln.c_str()); yy += sh; }
      for (const std::string& ln : Book::wrap(F_SMALL, how, tw)) { text(dl, F_SMALL, ImVec2(x, yy), ink::muted, ln.c_str()); yy += sh; }
      if (hot && ImGui::IsMouseClicked(0)) pendingDamp = true;
    };
    r.push_back(std::move(row));
  }
  static const char* buttonOf(int slot) { return slot == TECH_HEAD ? "Y / d-pad right" : slot == TECH_BODY ? "the dodge button (Alt / d-pad left)" : "jump again in the air"; }
  void fit(Player& p, int bagIdx) {
    if (bagIdx < 0 || bagIdx >= (int)p.inv.size()) return;
    ItemStack& s = p.inv[bagIdx];
    const int slot = techItemSlot(s.id);
    if (slot < 0) return;
    ItemStack one = s; one.n = 1;
    ItemStack was = p.tech[slot];
    p.tech[slot] = one;
    if (--s.n <= 0) s.clear();
    if (!was.empty()) { if (s.empty()) s = was; else p.give(was); }
    playClick();
  }
  void takeOff(Player& p, int slot) {
    if (slot < 0 || slot >= TECH_SLOTS || p.tech[slot].empty()) return;
    ItemStack was = p.tech[slot];
    p.tech[slot].clear();
    p.give(was);
    playClick();
  }
  void slotRow(App& a, Player& p, BookRows& r, int s, float z, bool press) {
    const float lh = textSize(F_BODY, "Ag").y, box = std::round(lh * 2.4f), sh = textSize(F_SMALL, "Ag").y;
    const TechDef* t = techFitted(p, s);
    const std::string icon = t ? t->item : std::string(), name = t ? t->name : std::string("Empty"), does = t ? t->does : std::string(techSlotName(s)) + " tech goes here";
    const int nl = std::max(1, (int)Book::wrap(F_SMALL, does, book.pageW() - box - 9 * z).size());
    BookRow row; row.h = std::max(box, lh * 1.75f + nl * sh) + 8 * z; row.sel = s;
    const float cd = techCooldownLeft(p, s);
    if (press && t) pendingOff = s;
    row.draw = [this, s, icon, name, does, cd, box, lh, z, t](ImDrawList* dl, ImVec2 q, float w) {
      const ImVec2 mp = ImGui::GetIO().MousePos;
      const bool hot = mp.x >= q.x && mp.x < q.x + w && mp.y >= q.y && mp.y < q.y + box;
      if (hot || curId == s) dl->AddRectFilled(ImVec2(q.x - 3 * z, q.y - 2 * z), ImVec2(q.x + w, q.y + box + 2 * z), ink::hilite, 4 * z);
      SlotLook lk; lk.round = true; lk.focus = curId == s && app().input.usingPad(); lk.hover = hot;
      drawSlot(dl, q, box, lk);
      if (!icon.empty()) drawIcon(dl, icon, ImVec2(q.x + box * 0.15f, q.y + box * 0.15f), box * 0.7f, 1.f);
      const float x = q.x + box + 7 * z;
      text(dl, F_SMALL, ImVec2(x, q.y), ink::muted, (std::string(techSlotName(s)) + " \xC2\xB7 " + buttonOf(s)).c_str(), w - box - 9 * z);
      text(dl, F_BODY, ImVec2(x, q.y + lh * 0.8f), t ? ink::head : ink::muted, name.c_str(), w - box - 9 * z);
      float yy = q.y + lh * 1.75f;
      for (const std::string& ln : Book::wrap(F_SMALL, does, w - box - 9 * z)) { text(dl, F_SMALL, ImVec2(x, yy), ink::text, ln.c_str()); yy += textSize(F_SMALL, "Ag").y; }
      if (cd > 0.05f) { const std::string c = strFormat("%.1f s", cd); const ImVec2 cs = textSize(F_SMALL, c.c_str()); text(dl, F_SMALL, ImVec2(q.x + w - cs.x, q.y), ink::bad, c.c_str()); }
      if (hot && ImGui::IsMouseClicked(0) && t) pendingOff = s;
    };
    r.push_back(std::move(row));
    (void)a;
  }
  void chipRow(Player& p, BookRows& r, int bagIdx, float z, bool press) {
    const TechDef* t = techOfItem(p.inv[bagIdx].id);
    if (!t) return;
    const float lh = textSize(F_BODY, "Ag").y, box = std::round(lh * 1.8f);
    const int me = 100 + bagIdx;
    BookRow row; row.h = box + 6 * z; row.sel = me;
    if (press) pendingFit = bagIdx;
    const std::string icon = t->item, nm = std::string(t->name) + " \xC2\xB7 " + techSlotName(t->slot), act = techFitted(p, t->slot) ? "Swap in" : "Fit";
    row.draw = [this, me, bagIdx, icon, nm, act, box, lh, z](ImDrawList* dl, ImVec2 q, float w) {
      const ImVec2 mp = ImGui::GetIO().MousePos;
      const bool hot = mp.x >= q.x && mp.x < q.x + w && mp.y >= q.y && mp.y < q.y + box;
      if (hot || curId == me) dl->AddRectFilled(ImVec2(q.x - 3 * z, q.y - 2 * z), ImVec2(q.x + w, q.y + box + 2 * z), ink::hilite, 4 * z);
      SlotLook lk; lk.focus = curId == me && app().input.usingPad(); lk.hover = hot;
      drawSlot(dl, q, box, lk);
      drawIcon(dl, icon, ImVec2(q.x + box * 0.12f, q.y + box * 0.12f), box * 0.76f, 1.f);
      text(dl, F_BODY, ImVec2(q.x + box + 6 * z, q.y + (box - lh) * 0.5f), ink::head, nm.c_str(), w - box - 60 * z);
      const ImVec2 as = textSize(F_SMALL, act.c_str());
      text(dl, F_SMALL, ImVec2(q.x + w - as.x - 2 * z, q.y + (box - as.y) * 0.5f), ink::key, act.c_str());
      if (hot && ImGui::IsMouseClicked(0)) pendingFit = bagIdx;
    };
    r.push_back(std::move(row));
  }
};

std::unique_ptr<Screen> makeStatsScreen() { return std::make_unique<StatsScreen>(); }
std::unique_ptr<Screen> makeTechScreen() { return std::make_unique<TechScreen>(); }

} // namespace dq
