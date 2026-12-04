// sim/hazard_packs.cpp — see hazard_packs.h
#include "sim/hazard_packs.h"
#include "sim/content.h"
#include "sim/level.h"
#include "sim/player.h"
#include "core/registry.h"
#include <algorithm>
#include <cmath>

namespace dq {

bool hazardPackUse(UseCtx& u) {
  Player& p = u.p; Level& lv = u.lv;
  if (p.held().empty()) return false;
  const ItemDef* d = reg().item(p.held().id);
  if (!d || !d->props.contains("hazardPack") || !d->props["hazardPack"].is_object()) return false;
  if (lv.isRemote()) return true;
  const json& h = d->props["hazardPack"];
  const float guard = h.value("guard", 0.f), dose = h.value("dose", 0.f), filter = h.value("filter", 0.f), heal = h.value("heal", 0.f);
  // (nothing it would do now: kept, and said why)
  const bool hurt = p.hp < p.maxHp - 0.01f;
  if (guard <= 0 && filter <= 0 && (dose <= 0 || p.dose <= 0.01f) && (heal <= 0 || !hurt)) {
    if (lv.fx) lv.fx->message(p.id, dose > 0 ? "You've taken in no radiation to flush" : heal > 0 ? "You're not hurt" : "Nothing to do with it now");
    return true;
  }
  std::string said;
  if (guard > 0) { p.exposure = 0; p.hazardGuard = std::max(p.hazardGuard, guard); said = "The suit's lining warms and cools to hold the outside off for " + std::to_string((int)guard) + " seconds"; }
  if (dose > 0 && p.dose > 0) { const int before = (int)(p.dose / 30); p.dose = std::max(0.f, p.dose - dose); if ((int)(p.dose / 30) != before) p.recalcMax(); said = "The flush draws the radiation out of you"; }
  if (filter > 0) { p.filterT = std::max(p.filterT, filter); said = "The filter clicks into your helmet: poison air breathes as thin air for " + std::to_string((int)filter) + " seconds"; }
  if (heal > 0 && hurt) { p.hp = std::min((float)p.maxHp, p.hp + heal); if (said.empty()) said = "The patch takes hold and the pain eases"; if (lv.fx) lv.fx->particles("heart", p.pos + vec3(0, 1.8f, 0), 2); }
  if (!p.creative()) { p.held().n--; if (p.held().n <= 0) p.held().clear(); }
  if (lv.fx) { lv.fx->message(p.id, said, "good"); lv.fx->sound("hazard_recharge", p.pos, 8, 0.6f, 1.f); }
  return true;
}

} // namespace dq
