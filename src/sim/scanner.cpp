// sim/scanner.cpp — the scan wave and the analysis visor (sim/scanner.h)
#include "sim/scanner.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/creature.h"
#include "sim/physics.h"
#include "sim/rpg.h"
#include "sim/tech.h"
#include "sim/content.h"
#include "core/registry.h"
#include "world/world.h"
#include "world/dims.h"
#include <algorithm>
#include <cstring>
#include <map>
#include <unordered_map>

namespace dq {
bool scannable(const BlockDef& b);   // (sim/space_tools.cpp: an ore or a rare stone worth the scanner's word)

namespace {
std::unordered_map<u32, ScanState> g_scan;
std::string mobName(const std::string& k) {   // (the Compendium's name for it: ui/magic_screens.cpp)
  const json& M = reg().mobs[k];
  std::string n = M.is_object() ? M.value("name", std::string()) : std::string();
  if (n.empty()) { n = M.is_object() ? M.value("label", k) : k; for (const char* a : {"a ", "an ", "the "}) if (n.rfind(a, 0) == 0) n = n.substr(std::strlen(a)); }
  for (char& c : n) if (c == '_') c = ' ';
  if (!n.empty()) n[0] = (char)std::toupper((unsigned char)n[0]);
  return n;
}
bool isCreature(const Entity& e) { return !e.removed && !e.isPlayer() && e.type != "item" && e.hp > 0 && e.maxHp > 0 && dynamic_cast<const Creature*>(&e); }
bool scannerFitted(const Player& p) { const TechDef* t = techFitted(p, TECH_HEAD); return t && std::string(t->key) == "scanner"; }
}  // namespace

ScanState& scanStateOf(const Player& p) { return g_scan[p.id]; }

bool scanWave(Level& lv, Player& p) {
  ScanState& S = scanStateOf(p);
  const double now = S.clock;
  if (now < S.nextWave) {
    if (lv.fx) lv.fx->message(p.id, "The scanner is charging: " + std::to_string((int)std::ceil(S.nextWave - now)) + " s");
    return false;
  }
  const bool tech = scannerFitted(p);
  S.marks.clear();
  S.waveAt = now; S.marksUntil = now + scan::MARK_TIME; S.nextWave = now + scan::WAVE_EVERY;
  // the nearest of each kind of ore in reach (a cube round you: the tech's further)
  World& w = lv.world(p.realm);
  const int R = tech ? scan::ORE_REACH_TECH : scan::ORE_REACH;
  const ivec3 c(ifloor(p.pos.x), ifloor(p.pos.y + 1), ifloor(p.pos.z));
  struct Best { float d; ivec3 at; };
  std::map<BlockId, Best> best;
  const Registry& Rg = reg();
  for (int dy = -R; dy <= R; dy++) {
    const int y = c.y + dy; if (!inWorldY(y)) continue;
    for (int dz = -R; dz <= R; dz++) for (int dx = -R; dx <= R; dx++) {
      const BlockId b = w.getBlock(c.x + dx, y, c.z + dz);
      if (b == AIR || !scannable(Rg.block(b))) continue;
      const float d = (float)(dx * dx + dy * dy + dz * dz);
      auto it = best.find(b);
      if (it == best.end() || d < it->second.d) best[b] = Best{d, ivec3(c.x + dx, y, c.z + dz)};
    }
  }
  for (auto& [b, f] : best) S.marks.push_back({vec3(f.at) + vec3(0.5f), Rg.block(b).name, "ore", false, 0});
  // every creature near: its name, and NEW while the Compendium hasn't got it
  const float CR = tech ? scan::CREATURE_REACH_TECH : scan::CREATURE_REACH;
  int creatures = 0;
  for (auto& e : lv.entities()) {
    if (!e || e->realm != p.realm || !isCreature(*e) || glm::distance(e->pos, p.pos) > CR) continue;
    if (++creatures > 24) break;
    S.marks.push_back({e->pos + vec3(0, e->h, 0), mobName(e->type), "creature", dexKills(p, e->type) < 0, (int)e->id});
  }
  if (lv.fx) {
    lv.fx->sound("scan_pulse", p.pos, 16, 0.6f, 1.f);
    const int ores = (int)best.size();
    lv.fx->message(p.id, "Scan: " + std::to_string(ores) + (ores == 1 ? " kind of ore, " : " kinds of ore, ") + std::to_string(std::min(creatures, 24)) +
                         (creatures == 1 ? " creature" : " creatures") + " (hold the scanner to look closer)");
  }
  return true;
}

void scanVisor(Level& lv, Player& p, bool held, float dt) {
  ScanState& S = scanStateOf(p);
  S.clock += dt;
  const double now = S.clock;
  if (!held) { S.visor = false; S.target = 0; S.t = 0; S.status.clear(); return; }
  S.visor = true;
  // what the visor's middle is on: the creature nearest the reticle within reach, inside a small cone round it (or its
  // body under it), the reference's visor holding a target near the middle rather than only a pixel-true line
  const vec3 eye = p.pos + vec3(0, p.eye, 0), dir = lookVector(p.yaw, p.pitch);
  Entity* hit = nullptr; float bestAng = 1e9f;
  for (auto& e : lv.entities()) {
    if (!e || e->realm != p.realm || !isCreature(*e)) continue;
    const vec3 mid = e->pos + vec3(0, e->h * 0.5f, 0), to = mid - eye;
    const float d = glm::length(to);
    if (d < 0.5f || d > scan::VISOR_REACH) continue;
    const float ang = std::acos(std::clamp(glm::dot(dir, to / d), -1.f, 1.f));
    const float allow = std::max(scan::VISOR_CONE, std::atan((std::max(e->w, e->h * 0.5f) + 0.25f) / d));
    if (ang > allow || ang >= bestAng) continue;
    bestAng = ang; hit = e.get();
  }
  if (!hit) { S.target = 0; S.t = 0; S.label.clear(); S.status = "Hold on a creature to identify it"; return; }
  if ((int)hit->id != S.target) { S.target = (int)hit->id; S.t = 0; S.foundAt = -1e9; }
  S.label = mobName(hit->type);
  S.known = dexKills(p, hit->type) >= 0;
  if (S.foundAt > 0) { S.status = S.known ? "In your Compendium" : ""; return; }
  S.t += dt;
  if (S.t < scan::VISOR_LOCK) { S.status = "Locking on"; return; }
  if (S.t < scan::VISOR_LOCK + scan::VISOR_CREATURE) { S.status = "Analysing"; return; }
  S.foundAt = now;
  const bool first = !S.known;
  dexNote(p, hit->type, false);
  S.known = true;
  S.status = first ? "Discovered!" : "In your Compendium";
  if (first) {
    grantXp(lv, p, scan::FIRST_FIND_XP, hit->pos);
    if (lv.fx) { lv.fx->message(p.id, "Discovered: " + S.label + " (into the Compendium)", "good"); lv.fx->sound("levelup", p.pos, 16, 0.6f, 1.4f); }
  }
}

} // namespace dq
