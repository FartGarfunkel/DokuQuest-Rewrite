// sim/space_tools.cpp — hand tools for other worlds (docs/research/GAP_REPORT.md 6, "powered tools"): the ore scanner (use it:
// the most valuable finds within 24 blocks, each the nearest of its kind, how far and which way) and the hull welder (use it
// on a block's face: a hull plate welded into the gap there from a piece of ship's scrap, or an iron ingot; a quick patch for
// a holed room, aboard or in a base).
#include "sim/content.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/events.h"
#include "sim/crafting.h"
#include "sim/multitool.h"
#include "sim/first_hour.h"
#include "core/registry.h"
#include "world/world.h"
#include "world/dims.h"
#include <map>
#include <set>
#include <unordered_map>

namespace dq {

namespace {
std::string compass(float dx, float dz) {
  static const char* N[8] = {"north", "north-east", "east", "south-east", "south", "south-west", "west", "north-west"};
  const float a = std::atan2(dx, -dz);
  return N[((int)std::lround(a / (PI / 4)) % 8 + 8) % 8];
}
std::unordered_map<u32, double> g_scanT;   // (each player's last scan)
}
// an ore or a fuel deposit, worth the scanner's word (the scan wave's marks too: sim/scanner.cpp)
bool scannable(const BlockDef& b) {
  static const std::set<std::string> FUEL = {"frost_fuel", "gas_pocket", "frozen_crude", "crude_shale"};
  return (b.key.size() > 4 && b.key.compare(b.key.size() - 4, 4, "_ore") == 0) || FUEL.count(b.key);
}

// the ore round a player, the best four named with their way and distance (the ore scanner; the Scanner tech: sim/tech.h)
void scanOresAround(Level& lv, Player& p, int R) {
  shipRepairPing(lv, p, R);   // (a ship world: the next repair's wreck and metal first, sim/first_hour.h)
  World& w = lv.world(p.realm);
  const ivec3 c(ifloor(p.pos.x), ifloor(p.pos.y + 1), ifloor(p.pos.z));
  struct Find { std::string name; float d; ivec3 at; int worth; };
  std::map<BlockId, Find> best;
  const Registry& Rg = reg();
  for (int dy = -R; dy <= R; dy++) for (int dz = -R; dz <= R; dz++) for (int dx = -R; dx <= R; dx++) {
    const int y = c.y + dy; if (!inWorldY(y)) continue;
    const BlockId b = w.getBlock(c.x + dx, y, c.z + dz);
    if (b == AIR) continue;
    const BlockDef& d = Rg.block(b);
    if (!scannable(d)) continue;
    const float dist = std::sqrt((float)(dx * dx + dy * dy + dz * dz));
    auto it = best.find(b);
    if (it == best.end() || dist < it->second.d) best[b] = Find{d.name, dist, ivec3(dx, dy, dz), d.tier * 10 + (int)d.num("xp", 0)};
  }
  if (best.empty()) { lv.fx->message(p.id, "The scanner finds nothing of worth within " + std::to_string(R) + " blocks"); lv.fx->sound("click", p.pos, 8, 0.4f, 0.8f); return; }
  std::vector<Find> v; for (auto& [b, f] : best) v.push_back(f);
  std::sort(v.begin(), v.end(), [](const Find& a, const Find& b) { return a.worth != b.worth ? a.worth > b.worth : a.d < b.d; });
  for (size_t i = 0; i < v.size() && i < 4; i++) {
    const Find& f = v[i];
    const std::string vert = f.at.y > 2 ? ", " + std::to_string(f.at.y) + " up" : f.at.y < -2 ? ", " + std::to_string(-f.at.y) + " down" : "";
    const std::string dir = std::abs(f.at.x) + std::abs(f.at.z) <= 1 ? "straight" + std::string(f.at.y < 0 ? " down" : " up") : compass((float)f.at.x, (float)f.at.z) + vert;
    lv.fx->message(p.id, f.name + ": " + std::to_string((int)std::lround(f.d)) + " blocks, " + dir, i == 0 ? "good" : "");
  }
  lv.fx->sound("levelup", p.pos, 8, 0.3f, 2.f);
  lv.fx->particles("end_mote", p.pos + vec3(0, 1.2f, 0), 12);
}

bool spaceToolUse(UseCtx& u) {
  Level& lv = u.lv; Player& p = u.p;
  const ItemDef* held = !p.held().empty() ? reg().item(p.held().id) : nullptr;
  if (!held) return false;
  // the ore scanner
  if (held->has("oreScanner")) {
    if (lv.isRemote()) return true;
    const double now = lv.info.time + lv.info.day * (double)DAY_LEN;
    if (double& t = g_scanT[p.id]; now - t < 2 && now >= t) { lv.fx->message(p.id, "The scanner is still warming up"); return true; } else t = now;
    scanOresAround(lv, p, (int)held->num("scanRange", 24));
    return true;
  }
  // the hull welder: a plate into the gap on the face you aim at
  const bool mtWeld = multitoolModeIs(p, "weld");   // (the multitool's welder: charge, not wear)
  if (held->has("hullWelder") || mtWeld) {
    if (!u.hasHit()) return false;
    if (lv.isRemote()) return true;
    World& w = u.world();
    const ivec3 at = u.hit + u.normal();
    const BlockId there = w.getBlock(at.x, at.y, at.z);
    if (there != AIR && !reg().block(there).replaceable) { lv.fx->message(p.id, "Nothing to weld there"); return true; }
    if (glm::distance(vec3(at) + vec3(0.5f), p.pos + vec3(0, 0.9f, 0)) < 1.2f) { lv.fx->message(p.id, "Too close: you'd weld yourself in"); return true; }
    Bags bags{&p.inv, nullptr};
    const char* stock = bags.count("ship_scrap") > 0 ? "ship_scrap" : bags.count("iron_ingot") > 0 ? "iron_ingot" : nullptr;
    if (!stock && !p.creative()) { lv.fx->message(p.id, "The welder wants ship's scrap or an iron ingot for a plate"); return true; }
    const BlockId plate = reg().blockId("hull_plate");
    if (!plate) return true;
    if (lv.events && !lv.events->emit("blockPlace", json::array({p.name, at.x, at.y, at.z, "hull_plate"}))) return true;   // (the keel's zone, a protected place)
    if (mtWeld && !multitoolSpend(lv, p, 2)) return true;
    w.setBlock(at.x, at.y, at.z, plate);
    if (stock && !p.creative()) bags.remove(stock, 1);
    if (!mtWeld) { p.held().d++; if (p.held().d >= (int)held->num("durability", 200)) p.held().clear(); }
    const vec3 c = vec3(at) + vec3(0.5f);
    lv.fx->particles("crit", c, 18); lv.fx->particles("smoke", c, 4);
    lv.fx->sound("fizz", c, 12, 0.6f, 1.6f); lv.fx->sound("anvil_use", c, 10, 0.3f, 1.8f);
    return true;
  }
  return false;
}

} // namespace dq
