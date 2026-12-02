// sim/jetpack.cpp — see jetpack.h
#include "sim/jetpack.h"
#include "sim/player.h"
#include "sim/tech.h"
#include "sim/gear_stats.h"
#include "sim/crafting.h"
#include "core/registry.h"
#include "world/world.h"
#include "world/land.h"
#include "common/fs.h"
#include <algorithm>
#include <mutex>

#include "core/tech_modules.h"
#include "sim/suit.h"

namespace dq {

const JetModel& jetModel() {
  static JetModel J;
  static std::once_flag once;
  std::call_once(once, [] {
    auto j = readJson(dataDir() / "space" / "flight.json");
    if (!j || !j->is_object() || !j->contains("jetpack") || !(*j)["jetpack"].is_object()) return;
    const json& v = (*j)["jetpack"];
    auto num = [&](const char* n, float& f) { if (v.contains(n) && v[n].is_number()) f = v[n].get<float>(); };
    num("tank", J.tank); num("minLight", J.minLight); num("kick", J.kick); num("kickTime", J.kickTime); num("hold", J.hold); num("climb", J.climb);
    num("airAccel", J.airAccel); num("airTop", J.airTop); num("sideBurn", J.sideBurn); num("freeRange", J.freeRange); num("hover", J.hover);
    num("refill", J.refill); num("refillAir", J.refillAir); num("refillShip", J.refillShip);
    num("airlessKick", J.airlessKick); num("airlessHold", J.airlessHold); num("airlessAir", J.airlessAir);
    num("leapWindow", J.leapWindow); num("leapMin", J.leapMin); num("leapImpulse", J.leapImpulse); num("leapUp", J.leapUp);
    num("leapBoost", J.leapBoost); num("leapBoostTime", J.leapBoostTime); num("leapDrift", J.leapDrift); num("leapTop", J.leapTop);
    num("leapTime", J.leapTime); num("leapHeight", J.leapHeight); num("leapBoostBurn", J.leapBoostBurn); num("leapDriftBurn", J.leapDriftBurn);
  });
  return J;
}

namespace {
const json* packTechOf(const std::string& id) {
  const ItemDef* d = id.empty() ? nullptr : reg().item(id);
  return d && d->props.contains("packTech") && d->props["packTech"].is_object() ? &d->props["packTech"] : nullptr;
}
float heightOver(const World& w, vec3 pos, float most) {
  const Registry& R = reg();
  const int x = ifloor(pos.x), z = ifloor(pos.z), y0 = ifloor(pos.y - 0.02f);
  for (int i = 0; i <= (int)std::ceil(most); i++) {
    const int y = y0 - i;
    const BlockId b = w.getBlockPhys(x, y, z);
    if (R.tSolid[b] || (w.smooth && b == AIR && landInside(w.getDens(x, y, z)))) return std::max(0.f, pos.y - (float)(y + 1));   // (a Smooth world's land too)
  }
  return most + 1;
}
}  // namespace

bool packTechItem(const std::string& id) { return packTechOf(id) != nullptr; }
float packHeightOver(const World& w, vec3 pos, float most) { return heightOver(w, pos, most); }

PackStats packStats(const Player& p) {
  PackStats S;
  if (!p.cape.empty() && !p.cape[0].empty()) if (const ItemDef* d = reg().item(p.cape[0].id); d && d->props.contains("pack") && d->props["pack"].is_object()) {
    const json& j = d->props["pack"];
    S.item = d->key; S.kind = j.value("kind", std::string());
    S.baseTank = S.tank = j.value("tank", jetModel().tank);
    S.flight = j.value("flight", std::string(S.kind == "jet" ? "suit_jet" : "suit_thruster"));
  }
  for (int i = PACK_TECH0; i < TECH_ALL && i < (int)p.tech.size(); i++) {
    const json* t = packTechOf(p.tech[(size_t)i].id);
    if (!t || std::find(S.fitted.begin(), S.fitted.end(), p.tech[(size_t)i].id) != S.fitted.end()) continue;   // (one of each counts)
    S.fitted.push_back(p.tech[(size_t)i].id);
    S.tank *= t->value("tank", 1.f);   // (a multiplier, as the reference's jetpack upgrades: x1-1.5 ... x2-2.35)
    S.burn *= t->value("burn", 1.f); S.launch *= t->value("launch", 1.f); S.refill *= t->value("refill", 1.f);
    S.airRefill = S.airRefill || t->value("airRefill", false);
    S.energyRegen += t->value("energyRegen", 0.f); S.energy += t->value("energy", 0.f);
  }
  {   // the suit's rolled jetpack upgrades (core/tech_modules.h; fitted at an upgrade bench)
    const auto T = techSums(suitOf(p).tech, "suit");
    auto mul = [&](const char* k) { auto it = T.find(k); return it == T.end() ? 1.f : it->second; };
    S.tank *= mul("tank"); S.burn *= mul("burn"); S.refill *= mul("refill"); S.launch *= mul("launch");
  }
  if (!S.worn()) S.tank = 0;
  S.leap = techHas(p, "leap_jets");
  Bags b{const_cast<std::vector<ItemStack>*>(&p.inv), nullptr};
  S.canisters = b.count("pack_canister");
  return S;
}

bool jetpackStep(Player& p, const World& w, const PlayerInput& in, const MoveOpts& o, float dt, bool freshJump) {
  const JetModel& J = jetModel();
  const PackStats* S = o.packStats;
  p.packFlame = 0;
  if (!S || !S->worn() || !o.pack) { p.packBurning = false; p.leapT = 0; return false; }
  const float airK = o.airless ? J.airlessAir : 1.f;
  const vec3 F(-std::sin(p.yaw), 0, -std::cos(p.yaw)), Rt(std::cos(p.yaw), 0, -std::sin(p.yaw));
  // ---- the Leap Jets: a long low leap ahead, held a few blocks over the ground ----
  if (p.leapT > 0) {
    if (p.onGround || p.inWater || in.sneak || p.packFuel <= 0) p.leapT = 0;
    else {
      p.leapT -= dt;
      const bool boost = (p.leapBoostT -= dt) > 0;
      const float along = p.vel.x * F.x + p.vel.z * F.z;
      if (along < J.leapTop) { const float dv = std::min((boost ? J.leapBoost : J.leapDrift) * airK * dt, J.leapTop - along); p.vel.x += F.x * dv; p.vel.z += F.z * dv; }
      // turned while leaping: the way you face, the old way's sideways eased out (the air no longer slows you: Player::baseMove)
      const float al = p.vel.x * F.x + p.vel.z * F.z, sk = std::min(1.f, 4.f * dt);
      p.vel.x -= (p.vel.x - F.x * al) * sk; p.vel.z -= (p.vel.z - F.z * al) * sk;
      const float h = heightOver(w, p.pos, 8.f);
      const float wantVy = std::clamp((J.leapHeight - h) * 3.f, -6.f, 4.f);
      p.vel.y += (wantVy - p.vel.y) * std::min(1.f, 5.f * dt);
      p.packFuel = std::max(0.f, p.packFuel - (boost ? J.leapBoostBurn : J.leapDriftBurn) * S->burn * dt);
      p.packFiring = true; p.hasFallStart = false; p.packFlame = boost ? 1.5f : 0.8f;
      return true;
    }
  }
  if (S->leap && freshJump && !p.onGround && !p.inWater && p.airT < J.leapWindow && p.packFuel >= J.leapMin) {
    p.leapT = J.leapTime; p.leapBoostT = J.leapBoostTime;
    p.vel.x += F.x * J.leapImpulse; p.vel.z += F.z * J.leapImpulse; p.vel.y = std::max(p.vel.y, J.leapUp);
    p.packBurning = false; p.packFiring = true; p.hasFallStart = false; p.packFlame = 1.5f; p.leapStarted = true;
    return true;
  }
  // ---- lit by jump held in the air ----
  const bool canLift = o.packLift > o.gravity;   // (the thruster pack is too weak to lift you at home)
  const bool want = canLift && !p.onGround && !p.inWater && in.jump && (p.airT > 0.3f || freshJump || p.vel.y < 0);
  if (!want || p.packFuel <= 0) { p.packBurning = false; p.packIgnT = 0; return false; }
  if (!p.packBurning) {
    if (p.packFuel < J.minLight) { if (freshJump) p.packDry = true; return false; }   // (too little to light: the controller's dry click)
    p.packBurning = true; p.packIgnT = J.kickTime;
  }
  float burnK = 1;
  bool hovering = false;
  if (p.sneaking) {   // hovering where you are (this step's gravity held off, any climb or fall eased out)
    p.vel.y += o.gravity * GRAVITY * dt;
    p.vel.y += (0.f - p.vel.y) * std::min(1.f, 6 * dt); burnK = J.hover; p.packIgnT = 0; p.packFlame = 0.6f; hovering = true;
  } else {
    const bool kick = p.packIgnT > 0;
    const float holdK = o.airless ? J.airlessHold : 1.f, kickK = (o.airless ? J.airlessKick : 1.f) * S->launch;
    p.vel.y += (J.hold * holdK + (kick ? J.kick * kickK : 0.f)) * dt;
    p.vel.y = std::min(p.vel.y, J.climb * (o.airless ? 1.25f : 1.f));
    p.packIgnT = std::max(0.f, p.packIgnT - dt);
    p.packFlame = kick ? 1.4f : 1.f;
  }
  // a little steering through the air while it burns
  vec3 t = Rt * in.mx - F * in.mz;
  float a = glm::length(t);
  if (a > 1) { t /= a; a = 1; }
  if (a > 0.05f) {
    const vec3 d = t / a;
    const float top = J.airTop * airK * a, along = p.vel.x * d.x + p.vel.z * d.z;
    if (along < top) { const float dv = std::min(J.airAccel * airK * dt, top - along); p.vel.x += d.x * dv; p.vel.z += d.z * dv; }
  }
  // the burn: free hopping low over the ground (not hovering), more with the stick over
  if (hovering || heightOver(w, p.pos, J.freeRange) > J.freeRange)
    p.packFuel = std::max(0.f, p.packFuel - dt * S->burn * burnK * (1 + (J.sideBurn - 1) * a));
  p.packFiring = true; p.hasFallStart = false;
  return true;
}

void jetpackRefill(Player& p, const MoveOpts& o, float dt) {
  const PackStats* S = o.packStats;
  if (!S || !S->worn()) return;
  if (p.creative()) { p.packFuel = S->tank; return; }
  p.packFuel = std::clamp(p.packFuel, 0.f, S->tank);
  const JetModel& J = jetModel();
  float r = 0;
  if (p.adrift || o.zeroG) r = J.refill * J.refillShip;   // (floating: it never runs out there, burning or not)
  else if (p.packFiring) return;
  else if (p.onGround || p.magStuck || p.inWater) r = J.refill * (o.aboard ? J.refillShip : 1.f);
  else if (S->airRefill) r = J.refillAir;
  p.packFuel = std::min(S->tank, p.packFuel + r * S->refill * dt);
}

float packTechAttr(const Player& p, const std::string& attr, bool pct) {
  if (!pct || (attr != "stamina_regen" && attr != "stamina")) return 0;
  float v = 0;
  std::vector<std::string> seen;
  for (int i = PACK_TECH0; i < TECH_ALL && i < (int)p.tech.size(); i++) {
    const json* t = packTechOf(p.tech[(size_t)i].id);
    if (!t || std::find(seen.begin(), seen.end(), p.tech[(size_t)i].id) != seen.end()) continue;
    seen.push_back(p.tech[(size_t)i].id);
    v += t->value(attr == "stamina" ? "energy" : "energyRegen", 0.f);
  }
  const auto T = techSums(suitOf(p).tech, "suit");   // (the suit's rolled jetpack and stamina upgrades)
  if (auto it = T.find(attr == "stamina" ? "energy" : "energyRegen"); it != T.end()) v += it->second;
  return v;
}

std::vector<StatLine> statPack(const Player& p) {
  std::vector<StatLine> v;
  const PackStats S = packStats(p);
  if (!S.worn() && S.fitted.empty()) return v;
  auto name = [](const std::string& id) { const ItemDef* d = reg().item(id); return d ? d->name : id; };
  const std::string own = S.worn() ? name(S.item) : std::string("No pack worn");
  {
    StatLine L; L.key = "pack.tank"; L.name = "Jetpack tank"; L.unit = "s"; L.group = "pack";
    L.src.push_back({own, S.baseTank, S.worn() ? 'p' : 'b', "s"});
    for (const std::string& f : S.fitted) if (const json* t = packTechOf(f); t && std::fabs(t->value("tank", 1.f) - 1) > 1e-4f) L.src.push_back({name(f), t->value("tank", 1.f) - 1, 't', "%"});
    for (const std::string& id : suitOf(p).tech) { const TechRoll r = rollTechModule(id); if (r.get("tank", 1) != 1) L.src.push_back({techModuleName(r), r.get("tank", 1) - 1, 't', "%"}); }
    L.src.push_back({"Floating in no gravity: it never runs out", 0, 'b', ""});
    L.total = S.tank;
    v.push_back(std::move(L));
  }
  auto mult = [&](const char* key, const char* nm, const char* field, float total, bool lowerBetter) {
    StatLine L; L.key = key; L.name = nm; L.unit = "%"; L.group = "pack";
    L.src.push_back({"Your pack", 1, 'b', "%"});
    for (const std::string& f : S.fitted) if (const json* t = packTechOf(f); t && std::fabs(t->value(field, 1.f) - 1) > 1e-4f) L.src.push_back({name(f), t->value(field, 1.f) - 1, 't', "%"});
    for (const std::string& id : suitOf(p).tech) { const TechRoll r = rollTechModule(id); if (std::fabs(r.get(field, 1) - 1) > 1e-4f) L.src.push_back({techModuleName(r), r.get(field, 1) - 1, 't', "%"}); }
    (void)lowerBetter;
    L.total = total;
    v.push_back(std::move(L));
  };
  mult("pack.burn", "Jetpack burn", "burn", S.burn, true);
  mult("pack.launch", "Jetpack launch", "launch", S.launch, false);
  mult("pack.refill", "Jetpack refill", "refill", S.refill, false);
  if (S.airRefill) v.back().src.push_back({"It fills in the air too", 0, 't', ""});
  return v;
}

} // namespace dq
