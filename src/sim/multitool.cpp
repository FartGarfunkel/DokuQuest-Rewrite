// sim/multitool.cpp — see multitool.h
#include "sim/multitool.h"
#include "core/tech_modules.h"
#include "core/registry.h"
#include "sim/content.h"
#include "sim/combat.h"
#include "sim/crafting.h"
#include "sim/magic_combat.h"
#include "sim/gear_stats.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/physics.h"
#include "world/world.h"
#include <cmath>

namespace dq {

namespace {
constexpr float SCAN_COST = 4, TERRAIN_COST = 3, WELD_COST = 2, BOLT_COST = 0.6f;
constexpr float COOL_DELAY = 0.35f;   // idle this long before it starts to cool by itself
constexpr float BOLT_RANGE = 32;

const MtMode* modeOf(const ItemStack& s) {
  const auto& M = multitoolModes();
  if (M.empty() || !isMultitool(s)) return nullptr;
  return &M[(size_t)std::clamp(multitoolSpec(s).mode, 0, (int)M.size() - 1)];
}
MultitoolStats statsOf(const ItemStack& s) { return multitoolStats(multitoolSpec(s)); }
float drainMul(const MultitoolStats& S) { return S.drain / 2.5f; }   // (the mark's own drain is 2.5 a second of beam)
void say(Level& lv, const Player& p, const std::string& t, const std::string& kind = "") { if (lv.fx) lv.fx->message(p.id, t, kind); }
void sfx(Level& lv, const char* s, vec3 at, float vol, float pitch) { if (lv.fx) lv.fx->sound(s, at, 12, vol, pitch); }
vec3 eyeOf(const Player& p) { return vec3(p.pos.x, p.pos.y + p.eye, p.pos.z); }
const ItemStack& heldOf(const Player& p) { static const ItemStack none; return p.selected >= 0 && p.selected < (int)p.inv.size() ? p.inv[(size_t)p.selected] : none; }
}

bool holdingMultitool(const Player& p) { return isMultitool(heldOf(p)); }
std::string multitoolModeKey(const Player& p) { const MtMode* m = modeOf(heldOf(p)); return m ? m->key : std::string(); }
bool multitoolModeIs(const Player& p, const char* mode) { const MtMode* m = modeOf(heldOf(p)); return m && m->key == mode; }
bool multitoolLocked(const Player& p) { return p.mtLock > 0; }

void multitoolCycleMode(Level& lv, Player& p) {
  ItemStack& h = p.held();
  if (!isMultitool(h) || multitoolModes().empty()) return;
  MultitoolSpec m = multitoolSpec(h);
  m.mode = (m.mode + 1) % (int)multitoolModes().size();
  if (m.charge < 0) m.charge = statsOf(h).chargeMax;
  setMultitoolSpec(h, m);
  const MtMode& M = multitoolModes()[(size_t)m.mode];
  (void)M;   // (what each mode does is in How to Play: the owner, 2026-12-03, "all this pop ups ... can be in the how to play
  // guide"; the one in use shows over the charge bar)
  sfx(lv, "mt_mode", eyeOf(p), 0.6f, 1.f);
}

float batteryChargeOf(const std::string& item) {
  if (item == "multitool_battery") return batteryCharge();
  const ItemDef* d = item.empty() ? nullptr : reg().item(item);
  return d && d->props.contains("mtBattery") && d->props["mtBattery"].is_number() ? d->props["mtBattery"].get<float>() : 0.f;
}

bool multitoolInsertBattery(ItemStack& tool, float charge) {
  if (!isMultitool(tool)) return false;
  const float have = multitoolCharge(static_cast<const ItemStack&>(tool)), cap = statsOf(tool).chargeMax;
  if (have >= cap - 0.01f) return false;
  setMultitoolCharge(tool, std::min(cap, have + (charge < 0 ? batteryCharge() : charge)));
  return true;
}

bool multitoolSpend(Level& lv, Player& p, float amount) {
  ItemStack& h = p.held();
  if (!isMultitool(h)) return false;
  if (p.creative()) return true;
  float have = multitoolCharge(static_cast<const ItemStack&>(h));
  if (have < amount) {   // a battery from the bag goes in by itself
    // (the weakest battery carried first: the strong ones kept for when they're wanted)
    ItemStack* bat = nullptr; float bc = 0;
    for (ItemStack& s : p.inv) { const float c = s.empty() ? 0.f : batteryChargeOf(s.id); if (c > 0 && (!bat || c < bc)) { bat = &s; bc = c; } }
    if (bat && multitoolInsertBattery(h, bc)) {
      bat->n--; if (bat->n <= 0) bat->clear();
      have = multitoolCharge(static_cast<const ItemStack&>(h));
      say(lv, p, "A fresh battery clicks into the multitool", "good");
      sfx(lv, "mt_battery", eyeOf(p), 0.7f, 1.f);
    }
  }
  if (have < amount) {
    static double hintAt = -10;
    if (lv.info.time - hintAt > 4 || lv.info.time < hintAt) { hintAt = lv.info.time; say(lv, p, "The multitool is out of charge: make a battery (copper, redstone and iron at a crafting table)", "warn"); sfx(lv, "mt_empty", eyeOf(p), 0.6f, 1.f); }
    return false;
  }
  setMultitoolCharge(h, have - amount);
  return true;
}

bool multitoolBeamReady(Level& lv, Player& p) {
  if (!multitoolModeIs(p, "laser") || p.mtLock > 0) return false;
  if (p.creative()) return true;
  const float have = multitoolCharge(static_cast<const ItemStack&>(p.held())) - p.mtDrain;
  return have > 0.01f || multitoolSpend(lv, p, 0.02f);
}

float multitoolReach(const Player& p, float hand) {
  if (!holdingMultitool(p)) return hand;
  if (multitoolModeIs(p, "laser")) return std::max(hand, statsOf(heldOf(p)).reach);
  return hand;
}

void multitoolTick(Level& lv, Player& p, float dt, bool beamOn, vec3 beamAt) {
  p.mtFlash = std::max(0.f, p.mtFlash - dt);
  p.mtShot = std::max(0.f, p.mtShot - dt);
  if (!holdingMultitool(p)) { p.mtBeam = false; p.mtHeat = std::max(0.f, p.mtHeat - dt * 0.5f); p.mtLock = std::max(0.f, p.mtLock - dt); return; }
  const MultitoolStats S = statsOf(p.held());
  p.mtBeam = beamOn && p.mtLock <= 0;
  if (p.mtBeam) {
    p.mtEnd = beamAt; p.mtIdle = 0;
    p.mtHeat += dt / std::max(0.5f, S.heatTime);
    p.mtDrain += dt * S.drain;
    if (p.mtDrain >= 0.25f) { const float d = p.mtDrain; p.mtDrain = 0; multitoolSpend(lv, p, d); }
  } else p.mtIdle += dt;
  if (p.mtHeat >= 1.f && p.mtLock <= 0) {   // overheated: locked till it has cooled
    p.mtLock = std::max(0.3f, S.coolTime); p.mtHeat = 1; p.mtBeam = false;
    say(lv, p, "Overheated! The multitool locks while it cools", "warn");
    sfx(lv, "mt_overheat", eyeOf(p), 0.8f, 1.f);
    if (lv.fx) lv.fx->particles("smoke", eyeOf(p) + lookVector(p.yaw, p.pitch) * 0.8f, 6);
  }
  if (p.mtLock > 0) {
    p.mtLock = std::max(0.f, p.mtLock - dt);
    p.mtHeat = std::max(0.f, p.mtLock / std::max(0.3f, S.coolTime));
    if (p.mtLock <= 0) { p.mtHeat = 0; sfx(lv, "mt_cooled", eyeOf(p), 0.5f, 1.f); }
  } else if (p.mtIdle > COOL_DELAY) p.mtHeat = std::max(0.f, p.mtHeat - dt / std::max(0.3f, S.coolTime * 0.8f));
}

void multitoolHostHit(Level& lv, Player& p, u32 entity, bool burn) {
  if (lv.isRemote() || !holdingMultitool(p)) return;
  Entity* e = lv.entity(entity);
  if (!e || e->removed || e->hp <= 0 || e->realm != p.realm || !isMob(*e)) return;
  const MultitoolStats S = statsOf(p.held());
  if (glm::distance(e->pos, p.pos) > (burn ? S.reach : BOLT_RANGE) + 3) return;   // (checked: within its reach)
  DamageSource src; src.attacker = p.id; src.type = burn ? "beam" : "projectile"; src.tool = "beam"; src.weapon = p.held().id; src.knock = burn ? 0 : 2;
  damageEntity(lv, *e, burn ? S.boltDmg * 0.125f : S.boltDmg, src);
}

void multitoolBurn(Level& lv, Player& p, u32 entity, float dt) {
  if (lv.isRemote()) {   // (a guest's beam: the host burns it, a quarter second's worth at a time)
    static thread_local float tg = 0;
    tg += dt;
    if (tg >= 0.25f) { tg = 0; contentAction(lv, p, "mtHit", json{{"e", entity}, {"burn", true}}); }
    return;
  }
  if (!holdingMultitool(p)) return;
  Entity* e = lv.entity(entity);
  if (!e || e->removed || e->hp <= 0) return;
  const MultitoolStats S = statsOf(p.held());
  static thread_local float t = 0;   // (the burn lands in quarter seconds)
  t += dt;
  if (t < 0.25f) return;
  DamageSource src; src.attacker = p.id; src.type = "beam"; src.tool = "beam"; src.weapon = p.held().id; src.knock = 0;
  damageEntity(lv, *e, S.boltDmg * 0.5f * t, src);
  t = 0;
  if (lv.fx) lv.fx->particles("flame", e->pos + vec3(0, e->h * 0.5f, 0), 2);
}

bool multitoolBolt(Level& lv, Player& p) {
  if (!multitoolModeIs(p, "bolt") || p.mtLock > 0 || p.mtShot > 0) return false;
  const MultitoolStats S = statsOf(p.held());
  if (!multitoolSpend(lv, p, BOLT_COST * drainMul(S))) { p.mtShot = 0.5f; return false; }
  p.mtShot = 1.f / std::max(0.5f, S.boltRate);
  p.mtHeat += 1.f / std::max(1.f, S.clip);
  p.mtIdle = 0;
  // along the look: the first creature before the first block
  World& w = lv.world(p.realm);
  const vec3 o = eyeOf(p), d = lookVector(p.yaw, p.pitch);
  const RayHit bh = raycastBlocks(w, glm::dvec3(o), d, BOLT_RANGE);
  double best = bh.hit ? bh.dist : BOLT_RANGE;
  Entity* hitE = nullptr;
  for (auto& e : lv.entities()) {
    if (!e || e->removed || e->realm != p.realm || e.get() == &p || e->hp <= 0 || !isMob(*e)) continue;
    const double tt = rayAABB(glm::dvec3(o), glm::dvec3(d), glm::dvec3(e->pos.x - e->w - 0.1, e->pos.y, e->pos.z - e->w - 0.1), glm::dvec3(e->pos.x + e->w + 0.1, e->pos.y + e->h, e->pos.z + e->w + 0.1));
    if (tt >= 0 && tt < best) { best = tt; hitE = e.get(); }
  }
  p.mtEnd = o + d * (float)best; p.mtFlash = 0.12f;
  sfx(lv, "mt_bolt", o, 0.6f, 1.f);
  if (lv.fx) for (float s = 1.5f; s < (float)best; s += 2.5f) lv.fx->particles("end_mote", o + d * s, 1);
  if (hitE && lv.isRemote()) contentAction(lv, p, "mtHit", json{{"e", hitE->id}, {"burn", false}});   // (a guest's bolt: the host lands it)
  else if (hitE) {
    DamageSource src; src.attacker = p.id; src.type = "projectile"; src.tool = "beam"; src.weapon = p.held().id; src.knock = 2;
    src.hasRay = true; src.rayO = o; src.rayD = d;
    damageEntity(lv, *hitE, S.boltDmg, src);
    if (lv.fx) lv.fx->particles("crit", p.mtEnd, 6);
  } else if (bh.hit && lv.fx) lv.fx->particles("smoke", p.mtEnd - d * 0.1f, 2);
  if (p.mtHeat >= 1.f && p.mtLock <= 0) multitoolTick(lv, p, 0.f, false, p.mtEnd);   // (the lock and its word)
  return true;
}

bool multitoolUse(UseCtx& u) {
  Level& lv = u.lv; Player& p = u.p;
  const ItemStack& h = p.held();
  // a battery used from the hand: into the multitool in the other hand, else the first in the bag
  if (!h.empty() && batteryChargeOf(h.id) > 0) {
    if (lv.isRemote()) return true;
    ItemStack* tool = !p.offhand.empty() && isMultitool(p.offhand[0]) ? &p.offhand[0] : nullptr;
    for (size_t i = 0; !tool && i < p.inv.size(); i++) if (isMultitool(p.inv[i]) && multitoolCharge(static_cast<const ItemStack&>(p.inv[i])) < statsOf(p.inv[i]).chargeMax - 0.01f) tool = &p.inv[i];
    if (!tool) { say(lv, p, "No multitool wants charge"); return true; }
    if (!multitoolInsertBattery(*tool, batteryChargeOf(h.id))) { say(lv, p, "That multitool is fully charged"); return true; }
    if (!p.creative()) { p.held().n--; if (p.held().n <= 0) p.held().clear(); }
    say(lv, p, "The battery goes in: " + std::to_string((int)std::lround(multitoolCharge(static_cast<const ItemStack&>(*tool)))) + " charge", "good");
    sfx(lv, "mt_battery", eyeOf(p), 0.7f, 1.f);
    return true;
  }
  if (!isMultitool(h)) return false;
  if (u.hasHit() && reg().block(u.world().getBlock(u.hit.x, u.hit.y, u.hit.z)).has("toolBench")) return false;   // (the bench takes it: sim/tool_bench.h)
  const std::string mode = multitoolModeKey(p);
  if (mode == "scan") {
    if (lv.isRemote()) return true;
    const MultitoolStats S = statsOf(h);
    if (p.mtShot > 0) { say(lv, p, "The scanner is still charging its pulse"); return true; }
    if (!multitoolSpend(lv, p, SCAN_COST * drainMul(S))) return true;
    p.mtShot = 2.f;
    sfx(lv, "mt_scan", eyeOf(p), 0.7f, 1.f);
    scanOresAround(lv, p, (int)std::lround(S.scan));
    // the creatures near: how many within its reach
    int n = 0; for (auto& e : lv.entities()) if (e && !e->removed && e->realm == p.realm && isMob(*e) && e->hp > 0 && glm::distance(e->pos, p.pos) < S.scan) n++;
    say(lv, p, std::to_string(n) + (n == 1 ? " creature" : " creatures") + " within " + std::to_string((int)std::lround(S.scan)) + " blocks");
    return true;
  }
  return false;   // (terrain and weld: sim/planet_tools.cpp and sim/space_tools.cpp take them, as their own tools)
}

std::vector<StatLine> statMultitool(const Player& p) {
  std::vector<StatLine> v;
  const ItemStack& h = heldOf(p);
  if (!isMultitool(h)) return v;
  const MultitoolSpec m = multitoolSpec(h);
  const MultitoolStats S = multitoolStats(m);
  auto line = [&](const char* key, const char* name, const char* unit, float total, const char* srcKey) {
    StatLine L; L.key = std::string("mt.") + key; L.name = name; L.unit = unit; L.group = "multitool"; L.total = total;
    auto it = S.src.find(srcKey);
    if (it != S.src.end()) for (const MtSource& s : it->second) {
      const char kind = s.op == '=' ? 'p' : s.from.find("-class") != std::string::npos ? 'g' : 't';
      L.src.push_back({s.from, s.op == '*' ? s.v - 1 : s.v, kind, s.op == '*' ? "%" : unit});
    }
    v.push_back(std::move(L));
  };
  line("mine", "Mining speed", "", S.speed, "mine");
  line("heat", "Beam before it overheats", "s", S.heatTime, "heat");
  line("cool", "Cool-down", "s", S.coolTime, "cool");
  line("charge", "Charge", "", S.chargeMax, "charge");
  line("drain", "Charge a second of beam", "", S.drain, "drain");
  line("scan", "Scan radius", "", S.scan, "scan");
  line("shape", "Terrain radius", "", S.shape, "shape");
  line("dmg", "Bolt damage", "", S.boltDmg, "dmg");
  line("rate", "Bolts a second", "", S.boltRate, "rate");
  line("clip", "Bolts before it heats", "", S.clip, "clip");
  {
    StatLine L; L.key = "mt.slots"; L.name = "Upgrade slots"; L.group = "multitool"; L.total = (float)m.mods.size();
    L.src.push_back({std::string(1, techClassLetter(m.cls)) + "-class: " + std::to_string(S.slots) + " slots", (float)S.slots, 'p', ""});
    for (const std::string& id : m.mods) { const TechRoll r = rollTechModule(id); if (r.ok()) L.src.push_back({techModuleName(r) + ": " + techModuleLine(r), 0, 't', ""}); }
    v.push_back(std::move(L));
  }
  return v;
}

} // namespace dq
