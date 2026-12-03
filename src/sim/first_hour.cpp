// sim/first_hour.cpp — the first hours' guidance in a world begun aboard the ship (sim/first_hour.h).
#include "sim/first_hour.h"
#include "sim/ship.h"
#include "sim/ship_mind.h"
#include "sim/trail.h"
#include "sim/player.h"
#include "sim/events.h"
#include "core/registry.h"
#include "common/fs.h"
#include "world/world.h"
#include "world/dims.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>

namespace dq {

namespace {
bool shipWorld(const Level& lv) { return lv.info.rules.is_object() && lv.info.rules.value("shipStart", false); }
std::string upper(std::string s) { for (char& c : s) c = (char)std::toupper((unsigned char)c); return s; }
std::string label(const std::string& item) { const ItemDef* d = reg().item(item); return d ? d->name : item; }
// where a repair's materials are had (data/space/repairs.json "where")
std::string repairWhere(int n) {
  static const json R = [] { auto j = readJson(dataDir() / "space" / "repairs.json"); return j && j->contains("repairs") ? (*j)["repairs"] : json::array(); }();
  for (const json& r : R) if (r.value("n", 0) == n) {
    const std::string w = r.value("where", std::string());
    return w == "home" ? "the home world" : w == "moon" ? "the Moon" : w == "rust" ? "Rust" : w == "thane+brimstone" ? "Thane and Brimstone" : w;
  }
  return "";
}
std::string dirWord(float dx, float dz) {   // (x east, z south)
  static const char* N[8] = {"north", "north-east", "east", "south-east", "south", "south-west", "west", "north-west"};
  const float a = std::atan2(dx, -dz);
  return N[((int)std::lround(a / 0.785398f) % 8 + 8) % 8];
}
std::string ordinal(int k) {
  static const char* W[11] = {"", "FIRST", "SECOND", "THIRD", "FOURTH", "FIFTH", "SIXTH", "SEVENTH", "EIGHTH", "NINTH", "TENTH"};
  return k >= 1 && k <= 10 ? W[k] : std::to_string(k);
}
// motes along the way from the eye toward `to` (the scanner's trail)
void motes(Level& lv, const Player& p, vec3 to) {
  if (!lv.fx) return;
  const vec3 eye = p.pos + vec3(0, 1.3f, 0);
  vec3 d = to - eye; const float L = glm::length(d);
  if (L < 0.5f) return;
  d /= L;
  for (float s = 1.5f; s < std::min(L, 16.f); s += 1.5f) lv.fx->particles("end_mote", eye + d * s, 2);
}
}  // namespace

const std::vector<std::string>& sourceBlocksOf(const std::string& item) {
  static std::map<std::string, std::vector<std::string>> cache;
  auto it = cache.find(item);
  if (it != cache.end()) return it->second;
  const Registry& R = reg();
  // what each item comes from, one step back: a block's drop, a furnace, the refinery, a recipe
  static std::multimap<std::string, std::string> from;   // out -> in
  static std::multimap<std::string, BlockId> dropOf;     // item -> block
  if (from.empty()) {
    for (const BlockDef& b : R.blocks) { const std::string& d = b.drop; dropOf.insert({d.empty() ? b.key : d, b.id}); }
    for (auto& [in, out] : R.smelting) from.insert({out, in});
    if (auto j = readJson(dataDir() / "space" / "refining.json"))
      for (const json& r : j->value("recipes", json::array())) if (r.contains("out") && r["out"].is_array() && !r["out"].empty())
        for (const json& i : r.value("in", json::array())) if (i.is_array() && !i.empty()) from.insert({r["out"][0].get<std::string>(), i[0].get<std::string>()});
    if (auto j = readJson(dataDir() / "recipes.json"); j && j->contains("refining") && (*j)["refining"].is_object())   // (the refinery's one-to-one: raw ignium to a cell)
      for (auto& [in, o] : (*j)["refining"].items()) if (o.is_array() && !o.empty() && o[0].is_string()) from.insert({o[0].get<std::string>(), in});
    for (const Recipe& r : R.recipes) {
      for (const std::string& i : r.items) if (!i.empty() && i[0] != '#') from.insert({r.out, i});
      for (auto& [c, i] : r.key) if (!i.empty() && i[0] != '#') from.insert({r.out, i});
    }
  }
  std::set<std::string> seen{item}, frontier{item};
  std::set<BlockId> blocks;
  for (int depth = 0; depth < 3 && !frontier.empty(); depth++) {
    std::set<std::string> next;
    for (const std::string& x : frontier) {
      for (auto [a, b] = dropOf.equal_range(x); a != b; ++a) if (R.block(a->second).has("ore") || R.block(a->second).tier > 0 || R.block(a->second).key.find("_ore") != std::string::npos) blocks.insert(a->second);
      for (auto [a, b] = from.equal_range(x); a != b; ++a) if (seen.insert(a->second).second) next.insert(a->second);
    }
    if (!blocks.empty()) break;   // (the nearest step back that comes out of the ground)
    frontier = next;
  }
  std::vector<std::string> v;
  for (BlockId b : blocks) v.push_back(R.block(b).key);
  std::sort(v.begin(), v.end(), [&](const std::string& a, const std::string& b) { return R.block(R.blockId(a)).tier > R.block(R.blockId(b)).tier; });
  return cache[item] = v;
}

Objective shipObjective(Level& lv, Player& p) {
  Objective o;
  if (!shipWorld(lv)) return o;
  o.on = true;
  if (!shipMindAwake(lv)) { o.head = "WAKE THE SHIP'S MIND"; o.line = "Reboot it at the wall terminal beside the teleporter pad"; return o; }
  if (!shipPowered(lv)) { o.head = "RESTORE POWER"; o.line = "Ask the ship's mind at the wall terminal beside the pad"; return o; }
  RepairNext R;
  if (shipNextRepair(lv, &p, R)) {
    o.head = "MEND THE SHIP " + std::to_string(R.n) + "/8: " + upper(R.name);
    std::string need;
    if (!R.part.empty() && !R.partHeld) {
      need = label(R.part);
      if (R.siteKnown && !R.siteFound && p.realm == REALM_MAIN) {
        const float dx = R.siteAt.x - p.pos.x, dz = R.siteAt.z - p.pos.z;
        need += " (its wreck " + std::to_string((int)std::lround(std::hypot(dx, dz) / 10) * 10) + " " + dirWord(dx, dz) + ")";
      } else need += " (a wreck on the home world)";
    }
    for (auto& [k, n] : R.missing) need += (need.empty() ? "" : ", ") + std::to_string(n) + " " + label(k);
    if (need.empty()) o.line = "All aboard: fit it at its burnt-out panel";
    else { o.line = need; if (const std::string w = repairWhere(R.n); !w.empty() && !R.missing.empty() && w != "the home world") o.line += ": " + w; }
    return o;
  }
  if (!shipHasJumped(lv)) { o.head = "JUMP TO THE STARS"; o.line = "The star table: STARS, a star in the drive's reach"; return o; }
  const int k = trailNext(lv);
  if (k > 10) { o.on = false; return o; }
  o.head = "THE " + ordinal(k) + " FRAGMENT: " + upper(trailGuardianName(k));
  const TrailBearing b = trailBearing(lv, p);
  o.line = b.text;
  return o;
}

int shipRepairPing(Level& lv, Player& p, int range) {
  if (!shipWorld(lv) || !shipPowered(lv) || lv.isRemote()) return 0;
  RepairNext R;
  if (!shipNextRepair(lv, &p, R)) return 0;
  int told = 0;
  // the lost part: the debris scanner's wreck
  if (!R.part.empty() && !R.partHeld && R.siteKnown && !R.siteFound) {
    if (p.realm == REALM_MAIN) {
      const float dx = R.siteAt.x - p.pos.x, dz = R.siteAt.z - p.pos.z;
      lv.fx->message(p.id, "Debris: the " + label(R.part) + " for the " + R.name + ", in its wreck " + std::to_string((int)std::lround(std::hypot(dx, dz))) + " blocks " + dirWord(dx, dz), "rare");
      motes(lv, p, vec3(R.siteAt.x + 0.5f, p.pos.y + 1, R.siteAt.z + 0.5f));
    } else lv.fx->message(p.id, "Debris: the " + label(R.part) + " for the " + R.name + " lies in a wreck on the home world", "rare");
    told++;
  }
  // what it still needs: the nearest block that gives it, the rarest wanted first
  World& w = lv.world(p.realm);
  const Registry& Rg = reg();
  const ivec3 c(ifloor(p.pos.x), ifloor(p.pos.y + 1), ifloor(p.pos.z));
  const int H = std::max(range, 48);
  std::vector<std::pair<std::string, int>> want = R.missing;
  std::stable_sort(want.begin(), want.end(), [&](auto& a, auto& b) {
    const auto& A = sourceBlocksOf(a.first); const auto& B = sourceBlocksOf(b.first);
    return (A.empty() ? 0 : (int)Rg.block(Rg.blockId(A[0])).tier) > (B.empty() ? 0 : (int)Rg.block(Rg.blockId(B[0])).tier); });
  std::vector<std::string> elsewhere;
  for (auto& [item, n] : want) {
    if (told >= 3) break;
    std::set<BlockId> src; for (const std::string& k : sourceBlocksOf(item)) src.insert(Rg.blockId(k));
    if (src.empty()) continue;
    float best = 1e9f; ivec3 at(0);
    for (int dy = -24; dy <= 12; dy++) {
      const int y = c.y + dy;
      if (!inWorldY(y)) continue;
      for (int dz = -H; dz <= H; dz++) for (int dx = -H; dx <= H; dx++) {
        const BlockId b = w.getBlock(c.x + dx, y, c.z + dz);
        if (b == AIR || !src.count(b)) continue;
        const float d = std::sqrt((float)(dx * dx + dy * dy + dz * dz));
        if (d < best) { best = d; at = ivec3(dx, dy, dz); }
      }
    }
    if (best > 1e8f) { elsewhere.push_back(label(item)); continue; }
    const std::string vert = at.y > 2 ? ", " + std::to_string(at.y) + " up" : at.y < -2 ? ", " + std::to_string(-at.y) + " down" : "";
    const BlockId b = w.getBlock(c.x + at.x, c.y + at.y, c.z + at.z);
    lv.fx->message(p.id, "For the " + R.name + " (" + std::to_string(n) + " " + label(item) + "): " + Rg.block(b).name + ", " + std::to_string((int)std::lround(best)) + " blocks " + dirWord((float)at.x, (float)at.z) + vert, "good");
    motes(lv, p, vec3(c + at) + vec3(0.5f));
    told++;
  }
  if (told == 0 && !elsewhere.empty()) {
    const std::string w2 = repairWhere(R.n);
    std::string l; for (const std::string& e : elsewhere) l += (l.empty() ? "" : ", ") + e;
    const bool here = (w2 == "the home world" && p.realm == REALM_MAIN);
    lv.fx->message(p.id, "Nothing within " + std::to_string(H) + " blocks for the " + R.name + ": its " + l + (here ? std::string(" lies further out or deeper") : w2.empty() ? std::string(" is had elsewhere") : " is had on " + w2 + ", a seam of it near where you land"));
    told++;
  }
  return told;
}

} // namespace dq
