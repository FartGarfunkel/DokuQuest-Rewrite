// sim/tech.cpp — see tech.h
#include "sim/tech.h"
#include "sim/jetpack.h"
#include "sim/suit.h"
#include "sim/player.h"
#include "sim/level.h"
#include "sim/content.h"
#include "core/registry.h"
#include <cmath>

namespace dq {

const char* techSlotName(int slot) { static const char* N[] = {"Head", "Body", "Legs"}; return slot >= 0 && slot < TECH_SLOTS ? N[slot] : ""; }

const std::vector<TechDef>& techDefs() {
  static const std::vector<TechDef> D = {
    {"scanner", "tech_scanner", "Scanner", TECH_HEAD, 15, 4.f, "A pulse that names the richest ore within 20 blocks and counts the creatures near"},
    {"dash", "tech_dash", "Dash", TECH_BODY, 20, 0.8f, "A burst of speed the way you are moving, on the ground or in the air"},
    {"tumble", "tech_tumble", "Tumble", TECH_BODY, 0, 0.f, "Your roll made better: 40% cheaper, half as long again untouchable"},
    {"jet_boost", "tech_jet_boost", "Jet Boost", TECH_BODY, 20, 1.5f, "With a jetpack on: a hard burst up and ahead from its fuel"},
    {"double_jump", "tech_double_jump", "Double Jump", TECH_LEGS, 12, 0.f, "One more jump in the air"},
    {"leap_jets", "tech_leap_jets", "Leap Jets", TECH_LEGS, 0, 0.f, "With a jetpack on: jump twice quickly and it throws you into a long low leap ahead"},
    // the air off the home world (sim/suit.h, sim/air_lines.h): the helmet's tank goes further
    {"rebreather", "tech_rebreather", "Rebreather", TECH_HEAD, 0, 0.f, "Your helmet's tank lasts longer: 30% less air used"},
    {"emergency_air", "tech_emergency_air", "Emergency Air", TECH_HEAD, 0, 2.f, "A 45-second reserve of air: it opens by itself when your tank runs dry, or on this button"},
  };
  return D;
}
const TechDef* techByKey(const std::string& key) { for (auto& t : techDefs()) if (key == t.key) return &t; return nullptr; }
const TechDef* techOfItem(const std::string& id) { for (auto& t : techDefs()) if (id == t.item) return &t; return nullptr; }
int techItemSlot(const std::string& id) { const TechDef* t = techOfItem(id); return t ? t->slot : -1; }
const TechDef* techFitted(const Player& p, int slot) {
  if (slot < 0 || slot >= (int)p.tech.size() || p.tech[(size_t)slot].empty()) return nullptr;
  const TechDef* t = techOfItem(p.tech[(size_t)slot].id);
  return t && t->slot == slot ? t : nullptr;
}
bool techHas(const Player& p, const std::string& key) { for (int s = 0; s < TECH_SLOTS; s++) if (const TechDef* t = techFitted(p, s); t && key == t->key) return true; return false; }

float techAttr(const Player& p, const std::string& attr, bool pct) {
  if (pct && attr == "roll_cost" && techHas(p, "tumble")) return tech::TUMBLE_COST;
  return packTechAttr(p, attr, pct);   // (the pack tech: your energy's recovery: sim/jetpack.h)
}
float techRollTimeFactor(const Player& p) { return techHas(p, "tumble") ? tech::TUMBLE_TIME : 1.f; }

float techCooldownLeft(const Player& p, int slot) { return slot >= 0 && slot < TECH_SLOTS ? std::max(0.f, p.techCd[slot]) : 0.f; }
void techTick(Player& p, float dt) {
  for (float& c : p.techCd) c = std::max(0.f, c - dt);
  if (p.techDashT > 0) p.techDashT = std::max(0.f, p.techDashT - dt);
  if (p.onGround || p.inWater || p.flying) p.airJumps = techHas(p, "double_jump") ? 1 : 0;
}

static bool canPay(Player& p, const TechDef& t) {
  if (p.techCd[t.slot] > 0 || p.dead) return false;
  if (!p.creative() && p.stamina < t.energy) return false;
  if (!p.creative()) p.stamina -= t.energy;
  p.techCd[t.slot] = t.cooldown;
  return true;
}
static void say(Level& lv, Player& p, const std::string& m, const char* kind = "") { if (lv.fx) lv.fx->message(p.id, m, kind); }

bool techBodyPress(Level& lv, Player& p, const PlayerInput& in) {
  const TechDef* t = techFitted(p, TECH_BODY);
  if (!t || std::string(t->key) == "tumble") return false;   // (the Tumble is the roll itself, made better)
  if (p.hang || p.climb || p.riding || p.sleeping) return true;
  if (std::string(t->key) == "dash") {
    if (!canPay(p, *t)) return true;
    const float s = std::sin(p.yaw), co = std::cos(p.yaw);
    const float fx = -s, fz = -co, rx = co, rz = -s;
    float tx = rx * in.mx - fx * in.mz, tz = rz * in.mx - fz * in.mz;
    const float len = std::hypot(tx, tz);
    if (len < 0.2f) { tx = fx; tz = fz; } else { tx /= len; tz /= len; }   // (standing still: ahead)
    p.techDashYaw = std::atan2(-tx, -tz);
    p.techDashT = tech::DASH_TIME;
    if (lv.fx) { lv.fx->sound("breeze_shoot", p.pos, 10, 0.5f, 1.4f); lv.fx->particles("cloud", p.pos + vec3(0, 0.4f, 0), 6); }
    return true;
  }
  if (std::string(t->key) == "jet_boost") {
    const bool pack = !p.cape.empty() && !p.cape[0].empty() && p.cape[0].def() && p.cape[0].def()->has("pack");
    if (!pack) { if (p.techCd[TECH_BODY] <= 0) { say(lv, p, "The Jet Boost needs a jetpack on your back"); p.techCd[TECH_BODY] = 1; } return true; }
    if (p.packFuel <= 0.05f) { if (p.techCd[TECH_BODY] <= 0) { say(lv, p, "Your jetpack is out of fuel"); p.techCd[TECH_BODY] = 1; } return true; }
    if (!canPay(p, *t)) return true;
    const vec3 L(-std::sin(p.yaw), 0, -std::cos(p.yaw));
    p.vel.x += L.x * tech::BOOST_AHEAD; p.vel.z += L.z * tech::BOOST_AHEAD;
    p.vel.y = std::max(p.vel.y, 0.f) + tech::BOOST_UP;
    p.packFuel = std::max(0.f, p.packFuel - tech::BOOST_FUEL);
    p.packFiring = true; p.hasFallStart = false;
    if (lv.fx) { lv.fx->sound("firework_launch", p.pos, 12, 0.6f, 0.8f); lv.fx->particles("flame", p.pos + vec3(0, 0.6f, 0), 10); }
    return true;
  }
  return false;
}

bool techAirJump(Player& p) {
  const TechDef* t = techFitted(p, TECH_LEGS);
  if (!t || p.airJumps <= 0 || p.onGround || p.inWater || p.flying || p.hang || p.climb || p.riding) return false;
  if (!p.creative() && p.stamina < t->energy) return false;
  if (!p.creative()) p.stamina -= t->energy;
  p.airJumps--;
  p.vel.y = JUMP_V * tech::AIR_JUMP;
  p.hasFallStart = false;
  return true;
}

void techHeadPress(Level& lv, Player& p) {
  const TechDef* t = techFitted(p, TECH_HEAD);
  if (!t) { if (p.techCd[TECH_HEAD] <= 0) { say(lv, p, "No head tech fitted (the tablet's Tech tab)"); p.techCd[TECH_HEAD] = 1.5f; } return; }
  if (std::string(t->key) == "scanner") {
    if (p.techCd[TECH_HEAD] > 0) return;
    if (!canPay(p, *t)) { say(lv, p, "Not enough energy for the Scanner"); return; }
    int near = 0;
    for (auto& e : lv.entities()) {
      if (e->removed || e.get() == &p || e->realm != p.realm || e->isPlayer() || e->type == "item" || e->hp <= 0 || e->maxHp <= 0) continue;
      if (glm::distance(e->pos, p.pos) <= tech::SCAN_CREATURES) near++;
    }
    scanOresAround(lv, p, tech::SCAN_RANGE);
    say(lv, p, "Scanner: " + std::to_string(near) + (near == 1 ? " creature" : " creatures") + " within " + std::to_string(tech::SCAN_CREATURES) + " blocks", "");
    if (lv.fx) lv.fx->particles("end_mote", p.pos + vec3(0, 1.6f, 0), 16);
  }
  if (std::string(t->key) == "emergency_air") {   // its reserve into the tank now (sim/suit.h)
    if (p.techCd[TECH_HEAD] > 0) return;
    p.techCd[TECH_HEAD] = t->cooldown;
    if (!suitOpenReserve(lv, p)) say(lv, p, p.suitReserve > 0.5f ? "Your tank is full: the reserve waits" : "The reserve is empty: good air or the air line fills it");
  }
  if (std::string(t->key) == "rebreather" && p.techCd[TECH_HEAD] <= 0) { say(lv, p, "The Rebreather works by itself: your tank lasts longer"); p.techCd[TECH_HEAD] = 2; }
}

} // namespace dq
