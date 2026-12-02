// sim/ship_salvage.cpp — wreckage on the other worlds salvaged for ship parts. A lander's wreckage, a probe's, a crashed
// hull (tools/port/planet_life.py: each wreck block's "salvage", the chance) now and then gives up a ship module when it's
// broken: which module, and whether this wreck holds one at all, the wreck's own (seeded by the world and where it lies, so
// the same wreck always holds the same); its cut rolled by that seed too (sim/ship_builder.h shipPartSalvaged: a bought
// part is exactly its cut, a salvaged one the wreck's pick). Fitted at a station's ship workshop like any other part.
#include "sim/ship_salvage.h"
#include "sim/ship_builder.h"
#include "sim/ship_modules.h"
#include "sim/gameplay.h"
#include "sim/level.h"
#include "common/seeds.h"
#include "common/noise.h"
#include "core/registry.h"
#include "world/world.h"

#include "core/tech_modules.h"

namespace dq {

u64 wreckSeed(i32 worldSeed, int realm, ivec3 at) {
  const u64 r = seeds::child(seeds::root(worldSeed), (u64)(u32)realm, Purpose::Loot);
  return seeds::child(r, ((u64)hash32(at.x, at.y, at.z, 0x5A1) << 32 | (u64)(u32)at.y), Purpose::Loot);
}

std::vector<std::string> salvageModules() {
  std::vector<std::string> out;
  for (const std::string& k : shipModuleKeys()) if (const ShipModuleDef* d = shipModule(k); d && d->kind != "cockpit") out.push_back(k);
  return out;
}

ItemStack wreckSalvage(i32 worldSeed, int realm, ivec3 at, float chance) {
  if (chance <= 0) return ItemStack();
  const u64 s = wreckSeed(worldSeed, realm, at);
  if (seeds::unit(seeds::child(s, 0, Purpose::Loot)) >= chance) return ItemStack();
  const std::vector<std::string> M = salvageModules();
  if (M.empty()) return ItemStack();
  const std::string& m = M[(size_t)(seeds::unit(seeds::child(s, 1, Purpose::Loot)) * M.size()) % M.size()];
  return shipPartSalvaged(m, s);
}

void registerShipSalvage() {
  hooks().drops.push_back([](Level& lv, World& w, int x, int y, int z, BlockId id, u8, const ToolInfo*, bool washed, std::vector<ItemStack>& out) {
    if (washed) return;
    const BlockDef& b = reg().block(id);
    if (!b.has("salvage")) return;
    ItemStack part = wreckSalvage(lv.info.seed, w.realm, ivec3(x, y, z), b.num("salvage", 0));
    if (!part.empty()) out.push_back(std::move(part));
    // and now and then a tech upgrade the wreck carried (core/tech_modules.h): for a multitool, a suit or a ship
    const u64 ws = wreckSeed(lv.info.seed, w.realm, ivec3(x, y, z));
    if (seeds::unit(seeds::child(ws, 2, Purpose::Loot)) < b.num("salvage", 0) * 0.6) {
      static const char* T[3] = {"tool", "suit", "ship"};
      const std::string id = rollTechModuleId(seeds::child(ws, 3, Purpose::Loot), T[seeds::child(ws, 4, Purpose::Loot) % 3], 1);
      if (!id.empty()) out.push_back(techModuleStack(id));
    }
  });
}

} // namespace dq
