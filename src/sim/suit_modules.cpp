// sim/suit_modules.cpp — fitting the suit's modules (tools/port/space_modules.py; sim/suit.cpp counts what they do). A
// module used from your hand goes into a free socket of the suit you wear (one socket a Mk), kept on the suit piece's
// stack (its tag "mods"), so it goes where the suit goes. A suit bench takes them all out again, back into your bag.
#include "sim/suit.h"
#include "sim/jetpack.h"
#include "sim/rooms.h"
#include "sim/visitor_ships.h"
#include "world/dims.h"
#include "sim/content.h"
#include "sim/level.h"
#include "sim/player.h"
#include "core/registry.h"
#include "core/itemstack.h"
#include "core/tech_modules.h"
#include "world/world.h"

namespace dq {

namespace {
std::string label(const std::string& k) {
  if (k.find('#') != std::string::npos) { const TechRoll r = rollTechModule(k); if (r.ok()) return techModuleName(r); }   // (a rolled upgrade)
  const ItemDef* d = reg().item(k); return d ? d->name : k;
}
int socketsOf(const ItemStack& piece) {
  const ItemDef* d = reg().item(piece.id);
  return d && d->props.contains("suit") && d->props["suit"].is_object() ? d->props["suit"].value("sockets", 0) : 0;
}
}

bool suitModuleUse(UseCtx& u) {
  Level& lv = u.lv; Player& p = u.p;
  // a life support unit: is its room sealed? (and where the air gets out, if not)
  if (u.hasHit() && reg().block(u.world().getBlock(u.hit.x, u.hit.y, u.hit.z)).has("lifeSupport")) {
    if (lv.isRemote()) return true;
    // aboard a ship (yours, a station, a visitor's): the hull keeps the air in every room whatever their doorways (the
    // reference's rule: sim/suit.cpp), so it tells you that, not a base room's seal (the owner, 2026-12-03: "the room isn't
    // sealed" aboard, where you breathe fine)
    if (p.realm == REALM_SHIP || isStationRealm(p.realm) || isVisitorRealm(p.realm)) {
      lv.fx->message(p.id, "Life support running: the hull keeps the air in every room aboard good, warm and shielded", "good");
      return true;
    }
    static const ivec3 N[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
    ivec3 best(0); float bd = 1e9f;   // (the side that faces you)
    for (const ivec3& n : N) { const ivec3 c = u.hit + n; if (sealsAir(u.world(), c.x, c.y, c.z)) continue; const float d = glm::distance(vec3(c) + vec3(0.5f), p.pos + vec3(0, p.eye, 0)); if (d < bd) { bd = d; best = c; } }
    if (bd > 1e8f) { lv.fx->message(p.id, "It's walled in on every side: give it a room to keep"); return true; }
    const RoomCheck rc = roomAround(u.world(), best);
    if (rc.sealed) lv.fx->message(p.id, "The room is sealed (" + std::to_string(rc.cells) + " cells): the life support keeps its air good, warm and shielded", "good");
    else lv.fx->message(p.id, "The room isn't sealed: the air gets out near " + std::to_string(rc.leak.x) + " " + std::to_string(rc.leak.y - dimBase(DIM_OVERWORLD)) + " " + std::to_string(rc.leak.z) + " (or it's too big: " + std::to_string(ROOM_MAX_CELLS) + " cells at most)", "warn");
    return true;
  }
  // a pack canister: the jetpack's tank filled at once (it fills itself on the ground: this is for when you can't wait)
  {
    const ItemDef* held = !p.held().empty() ? reg().item(p.held().id) : nullptr;
    if (held && held->key == "pack_canister") {
      if (lv.isRemote()) return true;
      const PackStats S = packStats(p);
      if (!S.worn()) { lv.fx->message(p.id, "Wear a jetpack or a thruster pack in the cape slot to fill its tank"); return true; }
      if (p.packFuel >= S.tank - 0.05f) { lv.fx->message(p.id, "Your pack's tank is full"); return true; }
      p.packFuel = S.tank;
      if (!p.creative()) { p.held().n--; if (p.held().n <= 0) p.held().clear(); }
      lv.fx->message(p.id, "The canister fills your pack's tank", "good");
      lv.fx->sound("jet_refuel", p.pos, 8, 0.6f, 1.f);
      return true;
    }
  }
  // an air canister: a minute of air into the helmet's tank
  {
    const ItemDef* held = !p.held().empty() ? reg().item(p.held().id) : nullptr;
    if (held && held->has("airCanister")) {
      if (lv.isRemote()) return true;
      const SuitStats S = suitOf(p);
      if (S.airMax <= 0) { lv.fx->message(p.id, "Wear a space helmet to fill its tank"); return true; }
      const float have = p.suitTank < 0 ? S.airMax : p.suitTank;
      if (have >= S.airMax - 0.5f) { lv.fx->message(p.id, "Your tank is full"); return true; }
      p.suitTank = std::min(S.airMax, have + (float)held->num("airCanister", 60));
      if (!p.creative()) { p.held().n--; if (p.held().n <= 0) p.held().clear(); }
      lv.fx->message(p.id, "Air into your tank: " + std::to_string((int)p.suitTank) + " of " + std::to_string((int)S.airMax) + " seconds", "good");
      lv.fx->sound("suit_air_refill", p.pos, 8, 0.6f, 1.f);
      return true;
    }
  }
  // the suit bench: every module out of the suit you wear, back into your bag
  if (u.hasHit() && reg().block(u.world().getBlock(u.hit.x, u.hit.y, u.hit.z)).has("suitBench")) {
    const ItemDef* held = !p.held().empty() ? reg().item(p.held().id) : nullptr;
    if (held && held->has("suitModule")) return false;   // (a module in hand: fitted below, as anywhere)
    if (lv.isRemote()) return true;
    if (p.suit.size() < 2 || p.suit[1].empty()) { lv.fx->message(p.id, "Wear a suit and the bench takes its modules out (hold a module and use it to fit one)"); return true; }
    const auto mods = suitModsOf(p.suit[1]);
    if (mods.empty()) { lv.fx->message(p.id, "Your suit has no modules in it. Hold one and use it to fit it (" + std::to_string(socketsOf(p.suit[1])) + " sockets)"); return true; }
    for (const std::string& m : mods) p.give(m.find('#') != std::string::npos ? techModuleStack(m) : ItemStack(m, 1));   // (a rolled upgrade back as its item)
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
