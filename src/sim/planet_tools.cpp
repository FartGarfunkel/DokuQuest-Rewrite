// sim/planet_tools.cpp — the gadgets for the other worlds (tools/port/planet_life.py; their shapes in hand:
// assets/item_lowpoly_planet.cpp):
//   the vent tap ("ventTap"): used on a vent (a storm vent, an ash vent: blocks.json "planetVent") or a gas pocket it
//     draws off its gas (storm gas from a storm vent, a gas cell from the rest); a vent breathes again a minute later;
//   the survey scanner ("surveyScanner"): a world's card read out (its kind, air, warmth, radiation, the ores it holds and
//     how many kinds grow and live there), then the nearest creatures of each kind within its reach and which way;
//   the terrain shaper ("terrainShaper"): a ball of the land where you aim cut away (the world's own rock, soil, sand, ice;
//     never what was built, never bedrock), what it was put in your bags, a little wear each use.
#include "sim/content.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/events.h"
#include "sim/creature.h"
#include "gen/space_bodies.h"
#include "core/registry.h"
#include "core/tech_modules.h"
#include "sim/multitool.h"
#include "world/world.h"
#include "world/dims.h"
#include <map>
#include <set>
#include <unordered_map>

namespace dq {

struct ToolInfo;
int giveItem(Level& lv, Player& p, ItemStack s);   // sim/gameplay.h
std::vector<ItemStack> blockDrops(Level& lv, World& w, int x, int y, int z, BlockId id, u8 meta, const ToolInfo* tool, bool washed);

namespace {
std::string compassOf(float dx, float dz) {
  static const char* N[8] = {"north", "north-east", "east", "south-east", "south", "south-west", "west", "north-west"};
  const float a = std::atan2(dx, -dz);
  return N[((int)std::lround(a / (PI / 4)) % 8 + 8) % 8];
}
std::unordered_map<u64, double> g_ventT;                 // (each vent's last draw, by place)
std::unordered_map<u32, double> g_useT;                  // (each player's last use of a gadget)
double nowOf(const Level& lv) { return lv.info.time + lv.info.day * (double)DAY_LEN; }
bool cooling(Level& lv, Player& p, double secs) {
  const double now = nowOf(lv);
  double& t = g_useT[p.id];
  if (now - t < secs && now >= t) return true;
  t = now; return false;
}
void wear(Player& p, const ItemDef& d) {
  if (p.creative()) return;
  p.held().d++;
  if (p.held().d >= (int)d.num("durability", 200)) p.held().clear();
}
// what the shaper cuts: the land itself (a world's natural rock, soil, sand, snow, ice), not ores worth the pick, not built
bool landBlock(const BlockDef& b) {
  if (!b.solid || b.key == "bedrock" || b.has("planetDecor") || b.has("organic")) return false;
  if (b.key.size() > 4 && b.key.compare(b.key.size() - 4, 4, "_ore") == 0) return false;
  return b.has("natural") && b.hardness >= 0 && b.hardness <= 3.5;
}
} // namespace

bool planetToolUse(UseCtx& u) {
  Level& lv = u.lv; Player& p = u.p;
  const ItemDef* held = !p.held().empty() ? reg().item(p.held().id) : nullptr;
  if (!held) return false;
  const Registry& R = reg();
  if (held->has("ventTap")) {
    if (!u.hasHit()) return false;
    if (lv.isRemote()) return true;
    World& w = u.world();
    const BlockId b = w.getBlock(u.hit.x, u.hit.y, u.hit.z);
    const BlockDef& D = R.block(b);
    const std::string vent = D.str("planetVent");
    if (vent.empty() && D.key != "gas_pocket") { lv.fx->message(p.id, "The tap wants a vent or a gas pocket"); return true; }
    const u64 at = ((u64)(u32)u.hit.x << 40) ^ ((u64)(u32)u.hit.y << 20) ^ (u64)(u32)u.hit.z ^ ((u64)p.realm << 60);
    const double now = nowOf(lv);
    if (auto it = g_ventT.find(at); it != g_ventT.end() && now - it->second < 60 && now >= it->second) { lv.fx->message(p.id, "It has nothing left to give: let it breathe a minute"); return true; }
    g_ventT[at] = now;
    const std::string gas = vent == "storm" ? "storm_gas" : "gas_cell";
    if (R.item(gas)) { const int left = giveItem(lv, p, ItemStack(gas, 1)); if (left > 0) dropItem(lv, p.realm, ItemStack(gas, left), p.pos + vec3(0, 1, 0)); }
    if (D.key == "gas_pocket") w.setBlock(u.hit.x, u.hit.y, u.hit.z, R.blockId(D.str("drop").empty() ? "stone" : "basalt"));   // (a pocket drawn dry is just rock)
    const vec3 c = vec3(u.hit) + vec3(0.5f, 1.f, 0.5f);
    lv.fx->particles("smoke", c, 10); lv.fx->sound("fizz", c, 10, 0.7f, 1.4f);
    wear(p, *held);
    return true;
  }
  if (held->has("surveyScanner")) {
    if (lv.isRemote()) return true;
    if (cooling(lv, p, 2)) { lv.fx->message(p.id, "The scanner is still warming up"); return true; }
    const BodyCard* c = bodyOfRealm(p.realm);
    if (c) {
      lv.fx->message(p.id, c->name + ": " + c->kind, "good");
      lv.fx->message(p.id, "Air: " + c->air + ". Warmth " + std::to_string((int)c->tempDay) + " by day, " + std::to_string((int)c->tempNight) + " by night. Radiation " + std::to_string(c->rad) + ".");
      std::string ores; std::set<std::string> seen;
      for (const json& o : c->land.value("ores", json::array())) {
        const BlockId b = R.blockId(o.value("block", std::string()));
        if (!b || !seen.insert(R.block(b).name).second) continue;
        ores += (ores.empty() ? "" : ", ") + R.block(b).name + (o.value("to", 255) < 60 ? " (deep)" : "");
      }
      if (!ores.empty()) lv.fx->message(p.id, "In its rock: " + ores);
      std::set<std::string> grows, lives;
      for (const json& f : c->land.value("flora", json::array())) grows.insert(f.value("block", std::string()));
      for (const json& l : c->life) lives.insert(l.value("type", std::string()));
      lv.fx->message(p.id, std::to_string(grows.size()) + " kinds grow here, " + std::to_string(lives.size()) + " kinds live here");
    } else lv.fx->message(p.id, "Home: breathable air, the world you know", "good");
    // the creatures round you: the nearest of each kind within reach
    const float reach = (float)held->num("scanRange", 32);
    std::map<std::string, std::pair<float, vec3>> near;
    for (auto& e : lv.entities()) {
      if (!e || e->removed || e->realm != p.realm || e->isPlayer() || !R.mobs.contains(e->type)) continue;
      const float d = glm::distance(e->pos, p.pos);
      if (d > reach) continue;
      auto* cr = dynamic_cast<Creature*>(e.get());
      const std::string name = cr && cr->T && !cr->T->label.empty() ? cr->T->label : e->type;
      auto it = near.find(name);
      if (it == near.end() || d < it->second.first) near[name] = {d, e->pos - p.pos};
    }
    int n = 0;
    for (auto& [name, f] : near) { if (n++ >= 4) break; lv.fx->message(p.id, name + ": " + std::to_string((int)std::lround(f.first)) + " blocks " + compassOf(f.second.x, f.second.z)); }
    if (near.empty()) lv.fx->message(p.id, "Nothing living within " + std::to_string((int)reach) + " blocks");
    lv.fx->sound("scan_found", p.pos, 8, 0.5f, 1.f);
    lv.fx->particles("end_mote", p.pos + vec3(0, 1.2f, 0), 12);
    return true;
  }
  const bool mtTerrain = multitoolModeIs(p, "terrain");   // (the multitool's terrain tool: its radius, charge not wear)
  if (held->has("terrainShaper") || mtTerrain) {
    if (!u.hasHit()) return false;
    if (lv.isRemote()) return true;
    if (cooling(lv, p, 0.25)) return true;
    World& w = u.world();
    const float r = mtTerrain ? multitoolStats(multitoolSpec(p.held())).shape : (float)held->num("shapeRadius", 1.6);
    const float cost = mtTerrain ? 3.f * multitoolStats(multitoolSpec(p.held())).drain / 2.5f : 0.f;
    if (mtTerrain && !multitoolSpend(lv, p, cost)) return true;
    const int ri = (int)std::ceil(r);
    std::map<std::string, int> got;
    int cut = 0;
    for (int dy = -ri; dy <= ri; dy++) for (int dz = -ri; dz <= ri; dz++) for (int dx = -ri; dx <= ri; dx++) {
      if (dx * dx + dy * dy + dz * dz > r * r) continue;
      const int x = u.hit.x + dx, y = u.hit.y + dy, z = u.hit.z + dz;
      if (!inWorldY(y)) continue;
      const BlockId b = w.getBlock(x, y, z);
      if (!b || !landBlock(R.block(b))) continue;
      if (lv.events && !lv.events->emit("blockBreak", json::array({p.name, x, y, z, R.block(b).key}))) continue;   // (a protected place)
      for (const ItemStack& s : blockDrops(lv, w, x, y, z, b, w.getMeta(x, y, z), nullptr, false)) got[s.id] += s.n;
      w.setBlock(x, y, z, AIR);
      cut++;
    }
    if (!cut) { if (mtTerrain && !p.creative()) setMultitoolCharge(p.held(), multitoolCharge(static_cast<const ItemStack&>(p.held())) + cost); lv.fx->message(p.id, "Nothing the shaper can cut there"); return true; }
    if (!p.creative()) for (auto& [id, n] : got) { const int left = giveItem(lv, p, ItemStack(id, n)); if (left > 0) dropItem(lv, p.realm, ItemStack(id, left), p.pos + vec3(0, 1, 0)); }
    const vec3 c = vec3(u.hit) + vec3(0.5f);
    lv.fx->particles("poof", c, 14); lv.fx->sound("dig_stone", c, 12, 0.9f, 1.3f);
    if (!mtTerrain) wear(p, *held);
    return true;
  }
  return false;
}

} // namespace dq
