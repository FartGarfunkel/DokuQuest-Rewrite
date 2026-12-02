// sim/space_basics.cpp — the four basics on every world off home (docs/research/OPEN_SPACE_NOTES.md 3.2; data/space/basics.json
// from tools/port/items_space.py): every plant there gives biomass now and then, every rock iron dust, sand a salt crystal;
// a few plants breathe out aerium. The basics' own deposits (the salt crust, the aerium cluster, the ironstone, the husk
// scrub: gen/planet_gen.cpp sets them on every world) drop their own; these rules are the rest of the land's share, so a
// world is never without them.
#include "sim/space_basics.h"
#include "sim/gameplay.h"
#include "sim/blockinfo.h"
#include "sim/level.h"
#include "gen/space_bodies.h"
#include "core/registry.h"
#include "common/fs.h"
#include "world/world.h"
#include "common/noise.h"
#include <algorithm>
#include <cmath>

namespace dq {

namespace {
struct Rule { std::string what, item; int min = 1, max = 1; float chance = 1; };
const std::vector<Rule>& rules() {
  static const std::vector<Rule> V = [] {
    std::vector<Rule> v;
    if (auto j = readJson(dataDir() / "space" / "basics.json"); j && j->contains("rules"))
      for (const json& r : (*j)["rules"]) {
        Rule R; R.what = r.value("what", std::string()); R.item = r.value("item", std::string());
        R.min = r.value("min", 1); R.max = std::max(R.min, r.value("max", R.min)); R.chance = r.value("chance", 1.f);
        if (!R.what.empty() && reg().item(R.item)) v.push_back(R);
      }
    return v;
  }();
  return V;
}
}  // namespace

std::string basicKindOf(BlockId id) {
  if (!id) return "";
  const BlockDef& b = reg().block(id);
  if (b.has("basic")) return "";   // (a deposit drops its own)
  const Registry& R = reg();
  const std::string shape = b.str("organicShape");
  static const char* ROCKS[] = {"rocks", "rock", "boulder", "spire", "pillar", "formation"};
  for (const char* s : ROCKS) if (shape == s) return "rock";
  if (b.has("planetFlora") || R.tLeaves[id] || bhas(id, BF::IsLog)) return R.tLeaves[id] ? "leaves" : "plant";
  if (shape == "crystal") return "crystal";
  if (!shape.empty() && shape != "wreck" && shape != "ribs" && shape != "skull" && shape != "vent") return "plant";
  const std::string& k = b.key;
  if (k.find("ore") != std::string::npos) return "";
  if (k.find("sand") != std::string::npos || k.find("gravel") != std::string::npos || b.str("sound") == "sand") return "sand";
  if (b.has("natural") && b.str("tool") == "pickaxe" && b.str("sound") == "stone") return "rock";
  return "";
}

void basicsDrops(int realm, BlockId id, std::vector<ItemStack>& out, float r0, float r1) {
  if (!bodyOfRealm(realm)) return;   // (home, the ship, a station: not a world of their own)
  const std::string kind = basicKindOf(id);
  if (kind.empty()) return;
  int k = 0;
  for (const Rule& R : rules()) {
    if (R.what != kind) continue;
    const float u = k++ == 0 ? r0 : std::fmod(r0 * 7.31f + r1 * 3.17f + 0.137f * k, 1.f);
    if (u >= R.chance) continue;
    const int n = R.min + (int)(r1 * (R.max - R.min + 1)) % (R.max - R.min + 1);
    if (n > 0) out.push_back(ItemStack(R.item, n));
  }
}

void registerSpaceBasics() {
  hooks().drops.push_back([](Level&, World& w, int, int, int, BlockId id, u8, const ToolInfo*, bool washed, std::vector<ItemStack>& out) {
    if (washed) return;
    static thread_local Mulberry32 rnd(0xBA51C5u);
    basicsDrops(w.realm, id, out, (float)rnd(), (float)rnd());
  });
}

} // namespace dq
