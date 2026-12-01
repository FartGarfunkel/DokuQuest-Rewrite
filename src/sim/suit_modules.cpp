// sim/suit_modules.cpp — fitting the suit's modules (tools/port/space_modules.py; sim/suit.cpp counts what they do). A
// module used from your hand goes into a free socket of the suit you wear (one socket a Mk), kept on the suit piece's
// stack (its tag "mods"), so it goes where the suit goes. A suit bench takes them all out again, back into your bag.
#include "sim/suit.h"
#include "sim/content.h"
#include "sim/level.h"
#include "sim/player.h"
#include "core/registry.h"
#include "core/itemstack.h"
#include "world/world.h"

namespace dq {

namespace {
std::string label(const std::string& k) { const ItemDef* d = reg().item(k); return d ? d->name : k; }
int socketsOf(const ItemStack& piece) {
  const ItemDef* d = reg().item(piece.id);
  return d && d->props.contains("suit") && d->props["suit"].is_object() ? d->props["suit"].value("sockets", 0) : 0;
}
}

bool suitModuleUse(UseCtx& u) {
  Level& lv = u.lv; Player& p = u.p;
  // the suit bench: every module out of the suit you wear, back into your bag
  if (u.hasHit() && reg().block(u.world().getBlock(u.hit.x, u.hit.y, u.hit.z)).has("suitBench")) {
    const ItemDef* held = !p.held().empty() ? reg().item(p.held().id) : nullptr;
    if (held && held->has("suitModule")) return false;   // (a module in hand: fitted below, as anywhere)
    if (lv.isRemote()) return true;
    if (p.suit.size() < 2 || p.suit[1].empty()) { lv.fx->message(p.id, "Wear a suit and the bench takes its modules out (hold a module and use it to fit one)"); return true; }
    const auto mods = suitModsOf(p.suit[1]);
    if (mods.empty()) { lv.fx->message(p.id, "Your suit has no modules in it. Hold one and use it to fit it (" + std::to_string(socketsOf(p.suit[1])) + " sockets)"); return true; }
    for (const std::string& m : mods) p.give(ItemStack(m, 1));
    p.suit[1].tag.erase("mods"); if (p.suit[1].tag.is_object() && p.suit[1].tag.empty()) p.suit[1].tag = nullptr;
    p.netSuit = true;
    lv.fx->message(p.id, "The bench takes " + std::to_string(mods.size()) + " module" + (mods.size() == 1 ? "" : "s") + " out of your suit");
    lv.fx->sound("anvil_use", p.pos, 10, 0.4f, 1.4f);
    return true;
  }
  // a module in hand: into a free socket of the suit you wear
  const ItemDef* held = !p.held().empty() ? reg().item(p.held().id) : nullptr;
  if (!held || !held->has("suitModule")) return false;
  if (lv.isRemote()) return true;
  if (p.suit.size() < 2 || p.suit[1].empty()) { lv.fx->message(p.id, "Wear a suit to fit it to"); return true; }
  ItemStack& suit = p.suit[1];
  auto mods = suitModsOf(suit);
  const int sockets = socketsOf(suit);
  if (std::find(mods.begin(), mods.end(), held->key) != mods.end()) { lv.fx->message(p.id, "Your suit has a " + held->name + " already"); return true; }
  if ((int)mods.size() >= sockets) { lv.fx->message(p.id, "No free socket (" + std::to_string(sockets) + " in this suit): a suit bench takes modules out"); return true; }
  mods.push_back(held->key);
  if (!suit.tag.is_object()) suit.tag = json::object();
  suit.tag["mods"] = mods;
  p.netSuit = true;
  if (!p.creative()) { p.held().n--; if (p.held().n <= 0) p.held().clear(); }
  lv.fx->message(p.id, "Fitted: " + held->name + " (" + std::to_string(mods.size()) + " of " + std::to_string(sockets) + " sockets)", "good");
  lv.fx->sound("click_on", p.pos, 8, 0.6f, 1.2f);
  return true;
}

std::string suitModsLine(const ItemStack& piece) {
  const auto mods = suitModsOf(piece);
  const int sockets = socketsOf(piece);
  if (sockets <= 0) return "";
  std::string s = "Modules " + std::to_string(mods.size()) + "/" + std::to_string(sockets);
  for (size_t i = 0; i < mods.size(); i++) s += (i ? ", " : ": ") + label(mods[i]);
  return s;
}

} // namespace dq
