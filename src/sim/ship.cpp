// sim/ship.cpp — the ship you start aboard (space, stage 2; docs/PLAN_TOWNS_DUNGEONS_SPACE.md: "start aboard a broken-down
// ship in orbit, beam down to the world below"). A world made with the rule shipStart begins each newcomer aboard the
// ship in orbit (the side realm REALM_SHIP; gen/ship_realm.cpp builds it), beside its teleporter pad, with the ship's
// beacon in hand. Stand on the pad and use it: you're beamed down to the world below, to where you last beamed up from (the
// first time, the world's spawn). Use the beacon anywhere in the home world and you're beamed back up to the pad.
// No loading screen either way: a flash of light where you stood, and you're there.
#include "gen/station_realm.h"
#include "sim/ship_builder.h"
#include "sim/content.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/combat.h"
#include "sim/creature.h"
#include "sim/world_spawn.h"
#include "sim/physics.h"
#include "gen/ship_realm.h"
#include "gen/space_bodies.h"
#include "gen/galaxy.h"
#include "sim/ship.h"
#include "sim/ship_fly.h"
#include "sim/trail.h"
#include "sim/suit.h"
#include "sim/station.h"
#include "sim/shipcomp.h"
#include "sim/ship_mind.h"
#include "sim/blockfx.h"
#include "gen/ship_shell.h"
#include "sim/content.h"
#include "gen/generator.h"
#include "core/registry.h"
#include "world/world.h"
#include "world/land.h"
#include "world/dims.h"
#include "sim/crafting.h"
#include "common/fs.h"
#include "common/noise.h"

#include <cctype>

#include "sim/tool_bench.h"
#include "sim/space_places.h"
#include "sim/ship_damage.h"
#include "sim/derelict.h"
#include "core/tech_modules.h"
#include "common/seeds.h"

namespace dq {

void openScreen(Level& lv, const Player& p, const std::string& kind, const json& opts);   // sim/gameplay.h (EventBus screenOpen)

namespace {

constexpr double BEAM_OUT = 1.0;   // the beam's charge, the reference's teleport out time (seconds)
constexpr float BEAM_IN = 1.0f;    // unhurt on arriving, the reference's beam in (seconds)
constexpr float PAD_TOP = 0.125f;   // the teleporter pad's plate over the deck (data/shapes.json sk_teleporter_pad: two pixels)
bool shipWorld(const Level& lv) { return lv.info.rules.is_object() && lv.info.rules.value("shipStart", false); }

// the world's ship: its design's layout (gen/ship_designs.cpp); where you stand coming aboard (on the pad)
const ShipLayout& layout(Level& lv) { lv.world(REALM_SHIP); return shipLayoutOf(lv); }   // (moved with the rows the builder moved)
// where you stand beamed aboard (and wake): on the pad itself, a plate in the deck two pixels up (you stand on it to use
// it, the reference's way); a design without a pad, the spot its layout gives
vec3 padStand(Level& lv) {
  const ShipLayout& L = layout(lv);
  const int b = dimBase(DIM_OVERWORLD);
  if (L.pad.y < -100) return L.stand() + vec3(0, (float)b, 0);
  return vec3(L.pad.x + 0.5f, (float)(b + L.pad.y) + PAD_TOP, L.pad.z + 0.5f);
}
}  // namespace
// standing on a teleporter pad at cell c (global y): your feet over its plate
bool standingOnPad(const Player& p, ivec3 c) {
  return std::fabs(p.pos.x - (c.x + 0.5f)) < 0.62f && std::fabs(p.pos.z - (c.z + 0.5f)) < 0.62f && p.pos.y > c.y - 0.05f && p.pos.y < c.y + 0.75f;
}
namespace {
}  // namespace
vec3 shipRealmMiddle(Level& lv) { const ShipLayout& Ly = layout(lv); return vec3(Ly.lo + Ly.hi) * 0.5f + vec3(0.5f, (float)dimBase(DIM_OVERWORLD), 0.5f); }
namespace {

void loadShip(Level& lv) {
  World& w = lv.world(REALM_SHIP);
  const ShipLayout& L = layout(lv);
  for (int cz = (L.lo.z >> 4) - 1; cz <= (L.hi.z >> 4) + 1; cz++) for (int cx = (L.lo.x >> 4) - 1; cx <= (L.hi.x >> 4) + 1; cx++) w.requestChunk(DIM_OVERWORLD, cx, cz, 1000);
}
bool shipLoaded(Level& lv) {
  World& w = lv.world(REALM_SHIP);
  const ShipLayout& L = layout(lv);
  for (int cz = L.lo.z >> 4; cz <= L.hi.z >> 4; cz++) for (int cx = L.lo.x >> 4; cx <= L.hi.x >> 4; cx++) if (!w.chunk(DIM_OVERWORLD, cx, cz)) return false;
  return true;
}

// ---- the repairs (data/space/repairs.json): in order, each a burnt-out panel aboard, a salvaged part and materials ----
struct Repair { int n = 0; std::string key, name, part, fixed, unlocks; int site = 0; bool locked = false; std::vector<std::pair<std::string, int>> needs; };
const std::vector<Repair>& repairs() {
  static const std::vector<Repair> R = [] {
    std::vector<Repair> v;
    auto rj = readJson(dataDir() / "space" / "repairs.json");
    if (!rj || !rj->contains("repairs")) { DQ_WARN("space: data/space/repairs.json missing"); return v; }
    for (const json& r : (*rj)["repairs"]) {
      Repair x; x.n = r.value("n", 0); x.key = r.value("key", std::string()); x.name = r.value("name", std::string());
      x.part = r.value("part", std::string()); x.fixed = r.value("fixed", std::string()); x.unlocks = r.value("unlocks", std::string());
      x.site = r.value("site", 0); x.locked = r.value("locked", false);
      if (r.contains("needs") && r["needs"].is_object()) for (auto& [k, c] : r["needs"].items()) x.needs.push_back({k, c.get<int>()});
      v.push_back(x);
    }
    return v;
  }();
  return R;
}
std::string itemLabel(const std::string& k) { const ItemDef* d = reg().item(k); return d ? d->name : k; }
// a sound aboard the ship (its realm's: not heard on a world at the same place), from where it's made (audio/ship_sfx.cpp)
void shipSound(Level& lv, const char* name, vec3 at, float range = 24, float vol = 1, float pitch = 1) { FxRealmScope fr(lv, REALM_SHIP); lv.fx->sound(name, at, range, vol, pitch); }
std::string compassWord(float dx, float dz) {   // (x east, z south)
  static const char* N[8] = {"north", "north-east", "east", "south-east", "south", "south-west", "west", "north-west"};
  const float a = std::atan2(dx, -dz);   // 0 north, clockwise
  return N[((int)std::lround(a / (PI / 4)) % 8 + 8) % 8];
}

// the ship's own state, shared by its crew (the world's): power on or not
json& shipRec(Level& lv) { json& d = lv.info.data["ship"]; if (!d.is_object()) d = json::object(); return d; }
bool shipPower(Level& lv) { return shipRec(lv).value("power", false); }
int shipLevel(Level& lv) { return shipRec(lv).value("level", 0); }   // repairs done (after the breaker)
// a repair's burnt-out panel aboard this world's ship (band-local; none: far off, never matched)
ivec3 spotOf(Level& lv, const Repair& r) { const auto& F = layout(lv).faults; auto it = F.find(r.key); return it == F.end() ? ivec3(0, -1000, 0) : it->second; }
// what a repair's panel becomes mended there: its "fixed" block ("@hull" the design's plating); a machine that stands on
// the deck (the nav table) mends into a mended panel where its burnt panel is set in a wall, above the deck (the starter
// corvette's nav, beside the hull's: gen/ship_designs.cpp)
BlockId fixedAt(Level& lv, const Repair& r, ivec3 spot) {
  const ShipLayout& Ly = layout(lv);
  if (r.fixed == "@hull") return reg().blockId(Ly.hullBlock);
  if (spot.y > SHIP_DECK_Y && !r.fixed.empty() && !shipMountOf(r.fixed) && reg().blockId("sk_mended_panel")) return reg().blockId("sk_mended_panel");
  return reg().blockId(r.fixed);
}
// the drive (its panel in the engine room; a ship without one: the stern), where its sounds come from
vec3 drivePos(Level& lv) {
  const ShipLayout& L = layout(lv);
  auto it = L.faults.find("drive");
  const ivec3 c = it != L.faults.end() ? it->second : ivec3((L.lo.x + L.hi.x) / 2, SHIP_DECK_Y + 1, L.hi.z - 2);
  return vec3(c.x + 0.5f, dimBase(DIM_OVERWORLD) + c.y + 0.5f, c.z + 0.5f);
}
const Repair* nextRepair(Level& lv) { const auto& R = repairs(); const int l = shipLevel(lv); return l < (int)R.size() ? &R[l] : nullptr; }
int repairNo(const char* key) { for (const Repair& r : repairs()) if (r.key == key) return r.n; return 99; }
// what the tank holds now: the reserve bay alone till the fuel tank is mended (the trips to the Moon and to Rust and back
// fit in it; the giant and its moon need the whole tank)
// the ship's modules summed (sim/ship_modules.h): its tank once mended, its cruise (the scout's own: SHIP_FUEL_MAX cells, the
// charts' seconds); a ship of the older designs, with no assembly, keeps the scout's
// (and the ship upgrades fitted at a bench aboard: sim/tool_bench.h, more cells, a quicker cruise)
int tankCells(Level& lv) { ShipAssembly A; return (shipAssemblyOf(lv, A) ? shipTankCells(A) : SHIP_FUEL_MAX) + (int)std::lround(shipTechStat(lv, "cells", 0)); }
}   // namespace
float shipStat(Level& lv, const std::string& key) { ShipAssembly A; if (!shipAssemblyOf(lv, A)) return 0; const auto s = shipAssemblyStats(A); auto it = s.find(key); return it == s.end() ? 0.f : it->second; }
float shipScanScale(Level& lv) { ShipAssembly A; return shipAssemblyOf(lv, A) ? shipScanScale(A) : 1.f; }
float shipAgilityScale(Level& lv) { ShipAssembly A; return shipAssemblyOf(lv, A) ? shipAgilityScale(A) : 1.f; }
float shipJumpScale(Level& lv) { ShipAssembly A; return shipAssemblyOf(lv, A) ? shipJumpScale(A) : 1.f; }
namespace {
float cruiseScale(Level& lv) { ShipAssembly A; return (shipAssemblyOf(lv, A) ? shipCruiseScale(A) : 1.f) / std::max(0.5f, shipTechStat(lv, "cruise", 1)); }
int fuelCap(Level& lv) { return shipLevel(lv) >= repairNo("tank") ? tankCells(lv) : SHIP_FUEL_RESERVE; }

// where the ship is: in orbit over the home world ("home") or one of the others; under way between them
i32 g_placeSeed = 0;   // (the world's seed for the places in space that take no level: its asteroid fields' and derelicts' names)
std::string orbitKey(Level& lv) { g_placeSeed = (i32)lv.info.seed; return shipRec(lv).value("orbit", std::string("home")); }
// an open star's realms (gen/galaxy.h), handed out the first time the ship sets off for it (the host's; a friend's game is
// told with the ship's record)
json& galaxyRec(Level& lv) { json& g = lv.info.data["galaxy"]; if (!g.is_object()) g = json::object(); return g; }
void ensureRealms(Level& lv, const std::string& placeKey) {
  if (lv.isRemote()) return;
  const std::string star = galaxySystemKeyOf(placeKey);
  u32 p;
  if (galaxyPackedOf(star, p) && galaxyRealmBase(star) < 0) galaxyAllocate(galaxyRec(lv), star);
}
int orbitRealm(Level& lv) {
  const std::string k = orbitKey(lv);
  if (k == "waystation") return REALM_STATION;
  if (const SpacePlace* sp = spacePlace(k, (i32)lv.info.seed)) {   // (an asteroid field: nothing under the ship; a derelict: its rooms)
    if (sp->kind != 'd') return REALM_SHIP;
    ensureRealms(lv, k);
    const int r = derelictRealmOf(sp->system);
    return r >= 0 ? r : REALM_SHIP;
  }
  ensureRealms(lv, k);   // (a save whose ship is over an open star's world: its realms are there)
  if (const StarSystem* st = systemOfStation(k)) { const int r = starStationRealm(*st); return r >= 0 ? r : REALM_SHIP; }
  const BodyCard* b = bodyCard(k); return b ? (b->realm >= 0 ? b->realm : REALM_SHIP) : REALM_MAIN;
}
std::string placeName(const std::string& key) {
  if (key == "waystation") return "the waystation";
  if (isSpacePlaceKey(key)) { if (const SpacePlace* sp = spacePlace(key, g_placeSeed)) return sp->name; }
  if (const StarSystem* st = systemOfStation(key)) return st->stationName();
  const BodyCard* b = bodyCard(key); return b ? b->name : std::string("the home world");
}
bool underWay(Level& lv) { return shipRec(lv).contains("travel"); }
// a world's landing site: its ground at (0, 0) (the home world: its own start)
vec3 landingSite(Level& lv, int realm) {
  if (isStationRealm(realm)) return stationStand() + vec3(0, (float)dimBase(DIM_OVERWORLD), 0);   // (a station's docking room)
  if (isDerelictRealm(realm)) return derelictArrival(lv, realm);   // (a derelict's hangar, by its beam pad: sim/derelict.h)
  World& w = lv.world(realm);
  const DimGenerator* g = w.gen ? w.gen->forDim(DIM_OVERWORLD) : nullptr;
  int x = 0, z = 0;
  if (g) g->landingSpot(x, z);   // (a far world's: the flattest, most open ground near its middle, never down a crevasse)
  return vec3(x + 0.5f, (float)(dimBase(DIM_OVERWORLD) + (g ? g->spawnHeight(x, z) : 160) + 1), z + 0.5f);
}

// ---- the debris sites: where the ship's lost parts came down, round where you first beamed down ----
// shipRec "sites": [{n, x, z, placed, found}]; made once the world's start is known, each built when its land is loaded.
// Their rings are the open-space reference's opening: its crash site 150-600 blocks from the start, its shelter 500-1000;
// ours stay within that, the first close (a short walk), each next a little further out (the first-hour pass: they were
// 1,000-3,600 blocks out from the third on, a 1-2 km walk before the ship could fly)
}  // namespace
const float SITE_RING[6][2] = {{150, 260}, {200, 340}, {260, 420}, {320, 500}, {400, 600}, {450, 650}};
bool shipSiteSpot(i32 seed, vec3 spawn, int n, const DimGenerator* g, int& bx, int& bz) {
  if (n < 1 || n > 6) return false;
  // somewhere in its ring, on dry land (the land's plan: no water over it), a dozen tries
  for (int t = 0; t < 12; t++) {
    const u32 h = hash32((i32)(seed & 0x7fffffff), n, 911 + t, 3);
    const float ang = (h % 10000) / 10000.f * TAU, d = SITE_RING[n - 1][0] + ((h >> 14) % 1000) / 1000.f * (SITE_RING[n - 1][1] - SITE_RING[n - 1][0]);
    bx = (int)std::lround(spawn.x + std::sin(ang) * d); bz = (int)std::lround(spawn.z - std::cos(ang) * d);
    if (!g) break;
    ColumnSample cs; g->sample(bx, bz, cs);
    if (cs.water < 0 && cs.height > 0) break;
  }
  return true;
}
float shipSiteRingMax(int n) { return n >= 1 && n <= 6 ? SITE_RING[n - 1][1] : 0.f; }
void makeSites(Level& lv) {
  json& rec = shipRec(lv);
  if (lv.info.spawn.y < 0) return;
  const DimGenerator* g = lv.gen ? lv.gen->forDim(DIM_OVERWORLD) : nullptr;
  if (rec.contains("sites")) {
    // a world whose sites were made on the old far rings: the ones not yet built (nobody has been near) come in to the
    // new rings, once; the ones built or found stay where they are
    if (rec.value("sitesV", 0) >= 2 || !rec["sites"].is_array()) return;
    rec["sitesV"] = 2;
    for (json& s : rec["sites"]) {
      const int n = s.value("n", 0);
      if (s.value("placed", false) || s.value("found", false) || n < 1 || n > 6) continue;
      const float d = std::hypot(s.value("x", 0) - lv.info.spawn.x, s.value("z", 0) - lv.info.spawn.z);
      if (d <= shipSiteRingMax(n) * 1.25f) continue;
      int bx = 0, bz = 0;
      if (shipSiteSpot((i32)lv.info.seed, vec3(lv.info.spawn), n, g, bx, bz)) { s["x"] = bx; s["z"] = bz; }
    }
    return;
  }
  json sites = json::array();
  for (int n = 1; n <= 6; n++) {
    int bx = 0, bz = 0;
    shipSiteSpot((i32)lv.info.seed, vec3(lv.info.spawn), n, g, bx, bz);
    sites.push_back({{"n", n}, {"x", bx}, {"z", bz}, {"placed", false}, {"found", false}});
  }
  rec["sites"] = sites; rec["sitesV"] = 2;
}
namespace {
json* siteOf(Level& lv, int n) {
  json& rec = shipRec(lv);
  if (!rec.contains("sites")) return nullptr;
  for (json& s : rec["sites"]) if (s.value("n", 0) == n) return &s;
  return nullptr;
}
// "the wreck 540 blocks north-east of the landing site"
std::string siteHint(Level& lv, int n) {
  json* s = siteOf(lv, n);
  if (!s) return "";
  const float dx = s->value("x", 0) - lv.info.spawn.x, dz = s->value("z", 0) - lv.info.spawn.z;
  return "the wreck " + std::to_string((int)std::lround(std::hypot(dx, dz) / 10) * 10) + " blocks " + compassWord(dx, dz) + " of where you first came down";
}

// the first ground going down a column (a block that's solid, or land): the y over it; a lake's water is gone through to
// its bed (a wreck half sunk in a lake). -1: nothing
int groundOver(World& w, int x, int z, int from) {
  const Registry& R = reg();
  for (int y = from; y > dimBase(DIM_OVERWORLD) + 1; y--) {
    const BlockId b = w.getBlock(x, y, z);
    if ((R.tSolid[b] && !R.block(b).has("isLeaves") && !R.block(b).has("log")) || landInside(w.getDens(x, y, z))) return y + 1;
  }
  return -1;
}

// a piece of the ship down in the land: a scorched crater, torn plating and a salvage crate with the part in it
void buildSite(Level& lv, json& site) {
  World& w = lv.world(REALM_MAIN);
  const int n = site.value("n", 0), x = site.value("x", 0), z = site.value("z", 0);
  const int top = groundOver(w, x, z, dimBase(DIM_OVERWORLD) + 250);
  if (top < 0) return;
  const Registry& R = reg();
  const BlockId scorch = R.blockId("coal_block"), ash = R.blockId("black_concrete_powder"), plate = R.blockId("gray_concrete"), rust = R.blockId("oxidized_copper"),
                bars = R.blockId("iron_bars"), ember = R.blockId("magma_block"), gravel = R.blockId("gravel");
  const int r = 5 + (int)(hash32(x, z, n, 5) % 4);
  // the trees round it flattened and burnt away: a clearing, the wreck open to the sky (its smoke seen over the woods)
  // (everything over the ground: trunks, crowns, the snow that lay on them, plants; the ground itself left)
  for (int dz = -r - 3; dz <= r + 3; dz++) for (int dx = -r - 3; dx <= r + 3; dx++) {
    if (std::hypot((float)dx, (float)dz) > r + 3.5f) continue;
    // the ground here: the first solid that isn't a tree (or land) from a little over the crater's own level down (snow
    // lying up on a crown is no ground); everything over it, to the treetops, swept away
    int g = top - 4;
    for (int y = top + 6; y >= top - 4; y--) {
      const BlockId b = w.getBlock(x + dx, y, z + dz);
      const BlockDef& bd = R.block(b);
      const bool tree = bd.has("isLeaves") || bd.has("log") || bd.key.find("_log") != std::string::npos || bd.key.find("leaves") != std::string::npos;
      if (landInside(w.getDens(x + dx, y, z + dz)) || (!tree && R.tSolid[b] && R.block(w.getBlock(x + dx, y - 1, z + dz)).key.find("leaves") == std::string::npos && !R.block(w.getBlock(x + dx, y - 1, z + dz)).has("isLeaves"))) { g = y + 1; break; }
    }
    for (int y = top + 30; y >= g; y--) if (w.getBlock(x + dx, y, z + dz) != AIR) w.setBlock(x + dx, y, z + dz, AIR);
  }
  for (int dz = -r; dz <= r; dz++) for (int dx = -r; dx <= r; dx++) {
    const float d = std::hypot((float)dx, (float)dz);
    if (d > r + 0.5f) continue;
    const int depth = (int)std::lround(std::max(0.f, (r - d) * 0.6f));
    const int gx = x + dx, gz = z + dz;
    for (int y = top - depth; y <= top + 3; y++) w.setBlock(gx, y, gz, AIR);   // the bowl it dug
    const u32 hh = hash32(gx, gz, n, 7);
    // (embers glowing in the bowl, but none within 3.5 of the crate: you stand there to reach into it, and embers burn
    // feet. Nearer, they burnt a newcomer at the first wreck about a heart a second while the part was taken out)
    const BlockId floor = d < 0.5f ? scorch : d >= 3.5f && d < r - 0.5f && hh % 2 == 0 ? ember : hh % 5 == 0 ? gravel : hh % 3 == 0 ? ash : scorch;
    w.setBlock(gx, top - depth - 1, gz, floor);
  }
  // torn plating thrown about it, and the salvage crate in the middle
  for (int k = 0; k < 9; k++) {
    const u32 hh = hash32(x, z, n, 100 + k);
    const float a = (hh % 1000) / 1000.f * TAU, d = 1.5f + ((hh >> 10) % 100) / 100.f * (r - 1);
    const int gx = x + (int)std::lround(std::cos(a) * d), gz = z + (int)std::lround(std::sin(a) * d);
    const int gy = groundOver(w, gx, gz, top + 4);
    if (gy < 0) continue;
    w.setBlock(gx, gy, gz, k % 3 == 0 ? rust : k % 4 == 1 ? bars : plate);
    if (k % 2 == 0) w.setBlock(gx, gy + 1, gz, plate);
  }
  const int cy = groundOver(w, x, z, top + 2);
  if (cy >= 0) {
    w.setBlock(x, cy, z, R.blockId(R.blockId("sk_cargo_crate") ? "sk_cargo_crate" : "chest"), 0);   // (a low-poly crate, opened where it stands: sim/prop_store.h)
    json items = json::array(); for (int i = 0; i < 27; i++) items.push_back(nullptr);
    int k = 0;
    for (const Repair& rp : repairs()) if (rp.site == n && !rp.part.empty() && R.item(rp.part)) items[k++] = ItemStack(rp.part, 1).toJson();
    if (R.item("ship_scrap")) items[k++] = ItemStack("ship_scrap", 4 + (int)(hash32(x, z, n, 9) % 6)).toJson();
    if (R.item("written_book")) {
      static const char* LOG[6] = {
        "Log, day 212. The drive coils ran hot through the asteroid field. We lost the couplings first; the housing tore off the engine room wall and went out through the hull.",
        "Log, day 212. Emergency beam. The focus lens cracked in its mount and the teleporter lost its range. I set it to throw the lens clear so the next of us could find it.",
        "Log, day 213. The stern breached. The pressure seal blew out with half the plating. Whoever reads this: patch her before you trust her with air.",
        "Log, day 213. The cargo coil went with the hold. It was the last of the gold in her.",
        "Log, day 214. The drive core is gone, down somewhere below the cloud. Without it she won't answer the stick.",
        "Log, day 214. The tank is holed and the valve with it. If you find this, she can fly again. Fill her deep: the fuel lies low in this world."};
      ItemStack book("written_book", 1);
      book.tag = {{"title", "Ship's Log, part " + std::to_string(n)}, {"author", "The ship's last log"}, {"pages", json::array({LOG[(n - 1) % 6]})}};
      items[k++] = book.toJson();
    }
    w.setBlockEntity(x, cy, z, json{{"type", "chest"}, {"items", items}});
  }
  site["placed"] = true; site["y"] = top;
}

const json* shipFault(Level& lv);   // (a fault in flight, below)
void writeStatus(Level& lv) {
  World& w = lv.world(REALM_SHIP);
  const int b = dimBase(DIM_OVERWORLD);
  const char* L[4]; shipStatusLines(shipPower(lv), L);
  // (once the power's on: the next repair, and how many are done)
  std::string l1 = L[1], l2 = L[2], l3 = L[3];
  if (shipPower(lv)) {
    const int lvl = shipLevel(lv);
    if (lvl >= 1) l1 = "POWER: FULL";
    if (const Repair* r = nextRepair(lv)) { l2 = "NEXT: " + r->name; l3 = "REPAIRS: " + std::to_string(lvl) + "/" + std::to_string(repairs().size()); }
    else { l2 = "ALL SYSTEMS"; l3 = "READY"; }
    const std::string fuelLine = "FUEL: " + std::to_string(shipFuel(lv)) + "/" + std::to_string(fuelCap(lv));
    if (lvl >= repairNo("cargo")) {   // (it cruises: the next repair, the fuel, and where the ship is)
      std::string o = underWay(lv) ? "UNDER WAY" : "ORBIT: " + (bodyCard(orbitKey(lv)) ? bodyCard(orbitKey(lv))->shortName : std::string("HOME"));
      for (char& ch : o) ch = (char)std::toupper((unsigned char)ch);
      l1 = l2; l2 = fuelLine; l3 = o.substr(0, 16);
    }
    if (l2.size() > 16) l2 = l2.substr(0, 16);
    if (const json* f = shipFault(lv)) {   // (a fault in flight: first on the board)
      const std::string k = f->value("kind", std::string());
      l1 = k == "breaker" ? "FAULT: BREAKER" : k == "coil" ? "FAULT: DRIVE" : "FAULT: FUEL LEAK";
    }
  }
  const ivec3 st = layout(lv).status;
  if (st.y < -100) return;   // (a ship the crew built without a sign for its status)
  w.setBlockEntity(st.x, b + st.y, st.z, json{{"type", "sign"}, {"lines", {L[0], l1, l2, l3}}});
}

u8 roomFacing(World& w, ivec3 p);   // (below)
void setKeepingPlace(World& w, int x, int y, int z, BlockId id, u8 meta);   // (below)
// a repair done: the panel becomes working kit, what it brings back comes back
void finishRepair(Level& lv, Player& p, const Repair& r) {
  World& w = lv.world(REALM_SHIP);
  const int b = dimBase(DIM_OVERWORLD);
  const ShipLayout& Ly = layout(lv);
  const ivec3 spot = spotOf(lv, r);
  const vec3 at = vec3(spot.x + 0.5f, b + spot.y + 0.5f, spot.z + 0.5f);
  const BlockId fixed = fixedAt(lv, r, spot);   // ("@hull": the design's own plating)
  setKeepingPlace(w, spot.x, b + spot.y, spot.z, fixed ? fixed : reg().blockId("iron_block"), fixed ? roomFacing(w, ivec3(spot.x, b + spot.y, spot.z)) : 0);
  shipRec(lv)["level"] = r.n;
  if (r.key == "couplings") {   // full power: the last lamps
    const BlockId lit = reg().blockId(Ly.litLamp) ? reg().blockId(Ly.litLamp) : reg().blockId("sea_lantern");
    for (size_t i = Ly.mainLamps; i < Ly.lamps.size(); i++) w.setBlock(Ly.lamps[i].x, b + Ly.lamps[i].y, Ly.lamps[i].z, lit);
  }
  writeStatus(lv);
  lv.fx->particles("white", at, 30); lv.fx->particles("crit", at, 20);
  shipSound(lv, "ship_repair_done", at, 24);
  lv.fx->message(p.id, "Repaired: " + r.name + ". " + r.unlocks, "rare");
  if (const Repair* nx = nextRepair(lv)) {
    if (nx->locked) lv.fx->message(p.id, "Next: " + nx->name + ". What it needs isn't to be had on this world yet.");
    else lv.fx->message(p.id, "Next: " + nx->name + ". The debris scanner puts its part at " + siteHint(lv, nx->site) + ".");
  }
}

// the repair whose burnt-out panel this is (null: none)
const Repair* repairAt(Level& lv, ivec3 hit) {
  const int b = dimBase(DIM_OVERWORLD);
  const Repair* r = nullptr;
  for (const Repair& x : repairs()) if (spotOf(lv, x) + ivec3(0, b, 0) == hit) r = &x;
  if (!r) {   // (a panel a step from where its design now puts it: a ship built before a design's panels moved)
    float bd = 1.5f;
    for (const Repair& x : repairs()) { const float d = glm::distance(vec3(spotOf(lv, x) + ivec3(0, b, 0)), vec3(hit)); if (d <= bd) { bd = d; r = &x; } }
  }
  return r;
}
// what a repair still wants from your bags ("" when you have it all)
std::string stillNeeds(Level& lv, Player& p, const Repair& r);
// using a burnt-out panel: the next repair if it's this one and you have what it takes
void fitRepair(Level& lv, Player& p, ivec3 hit) {
  const Repair* r = repairAt(lv, hit);
  if (!r) { lv.fx->message(p.id, "Burnt out"); return; }
  if (!shipPower(lv)) { lv.fx->message(p.id, "Dead: there's no power. Reboot the ship's mind at the wall terminal first."); return; }
  const Repair* nx = nextRepair(lv);
  if (!nx || r->n < nx->n) { lv.fx->message(p.id, "Mended already"); return; }
  if (r->n > nx->n) { lv.fx->message(p.id, "This waits on the " + nx->name + ": that comes first"); return; }
  if (r->locked) { lv.fx->message(p.id, r->name + ": what it needs isn't to be had on this world yet"); return; }
  Bags bags{&p.inv, nullptr};
  const std::string missing = stillNeeds(lv, p, *r);
  if (!missing.empty()) { lv.fx->message(p.id, r->name + " still needs: " + missing); return; }
  if (!r->part.empty()) bags.remove(r->part, 1);
  for (auto& [k, c] : r->needs) bags.remove(k, c);
  finishRepair(lv, p, *r);
}

std::string stillNeeds(Level& lv, Player& p, const Repair& r) {
  Bags bags{&p.inv, nullptr};
  std::string missing;
  if (!r.part.empty() && bags.count(r.part) < 1) { const std::string at = siteHint(lv, r.site); missing += itemLabel(r.part) + (at.empty() ? std::string() : " (from " + at + ")"); }   // (no wreck known yet: just the part)
  for (auto& [k, c] : r.needs) { const int have = bags.count(k); if (have < c) missing += std::string(missing.empty() ? "" : ", ") + std::to_string(c - have) + " " + itemLabel(k); }
  return missing;
}
}  // namespace
bool shipNextRepair(Level& lv, Player* p, RepairNext& out) {
  const Repair* r = nextRepair(lv);
  if (!r) return false;
  out = RepairNext{};
  out.n = r->n; out.key = r->key; out.name = r->name; out.part = r->part; out.locked = r->locked; out.site = r->site;
  Bags bags{p ? &p->inv : nullptr, nullptr};
  out.partHeld = r->part.empty() || (p && bags.count(r->part) >= 1);
  if (json* s = siteOf(lv, r->site)) { out.siteKnown = true; out.siteFound = s->value("found", false); out.siteAt = ivec3(s->value("x", 0), s->value("y", 0), s->value("z", 0)); }
  for (auto& [k, c] : r->needs) { const int have = p ? bags.count(k) : 0; if (have < c) out.missing.push_back({k, c - have}); }
  return true;
}
namespace {
// fuel cells from your hand into the tank (or, while it's cracked, its reserve bay)
void pourFuel(Level& lv, Player& p, ivec3 at) {
  int fuel = shipFuel(lv);
  const int cap = fuelCap(lv), room = cap - fuel, n = std::min(room, p.held().n);
  const bool bay = shipLevel(lv) < repairNo("tank");
  const char* what = bay ? "the reserve bay" : "the tank";
  if (n <= 0) { lv.fx->message(p.id, std::string(bay ? "The reserve bay is full (" : "The tank is full (") + std::to_string(fuel) + "/" + std::to_string(cap) + ")"); return; }
  p.held().n -= n; if (p.held().n <= 0) p.held().clear();
  fuel += n; shipRec(lv)["fuel"] = fuel; writeStatus(lv);
  shipSound(lv, "ship_fuel_pour", vec3(at) + vec3(0.5f), 16);
  lv.fx->message(p.id, "Poured in " + std::to_string(n) + " fuel cell" + (n == 1 ? "" : "s") + ": " + what + " holds " + std::to_string(fuel) + "/" + std::to_string(cap));
}
// the way a prop set at p (global) faces: toward the open cell beside it (its back to the wall it's set in), on the deck
// toward the ship's middle line (a prop's meta 0..3: its back toward -z, +x, +z, -x)
u8 roomFacing(World& w, ivec3 p) {
  static const ivec3 N[4] = {{0, 0, -1}, {1, 0, 0}, {0, 0, 1}, {-1, 0, 0}};
  u8 m = 0; float best = -1e9f;
  for (u8 t = 0; t < 4; t++) {
    const ivec3 f = -N[t];
    if (reg().tSolid[w.getBlock(p.x + f.x, p.y, p.z + f.z)]) continue;
    const float score = -std::abs((float)(p.x + f.x)) * 2.f + (f.z > 0 ? 0.5f : 0.f);
    if (score > best) { best = score; m = t; }
  }
  return m;
}
// an emergency light lit or out (out: the design's dark beacon, or gone), a beacon facing off the wall beside it (its back
// to the wall: meta 0..3 the wall toward -z, +x, +z, -x)
// a fitting swapped for another of its shape where it stands (a lamp lit or out, a panel mended): it keeps its place in its
// cell (world/placement.h: set flush on its wall, gen/ship_designs.cpp), which a block's change would clear
void setKeepingPlace(World& w, int x, int y, int z, BlockId id, u8 meta) {
  const PlaceRec* r = w.placeRec(x, y, z);
  const PlaceRec keep = r ? *r : PlaceRec{};
  w.setBlock(x, y, z, id, meta);
  if (!keep.empty() && id && reg().block(id).has("lowpoly")) w.setPlaceRec(x, y, z, keep);
}
void setEmergency(World& w, const ShipLayout& Ly, ivec3 e, bool lit) {
  const int b = dimBase(DIM_OVERWORLD);
  const std::string& key = lit ? Ly.emergencyLamp : Ly.emergencyOff;
  const BlockId id = key.empty() ? (BlockId)AIR : reg().blockId(key);
  u8 meta = 0;
  if (id && reg().block(id).has("lowpoly")) {
    const BlockId was = w.getBlock(e.x, b + e.y, e.z);
    if (was && reg().block(was).has("lowpoly")) meta = w.getMeta(e.x, b + e.y, e.z) & 3;   // (as it was laid: its back to its wall)
    else {
      meta = e.x > 0 ? 1 : e.x < 0 ? 3 : 0;
      static const ivec3 N[4] = {{0, 0, -1}, {1, 0, 0}, {0, 0, 1}, {-1, 0, 0}};
      if (e.x == 0) for (u8 k = 0; k < 4; k++) if (reg().tOpaque[w.getBlock(e.x + N[k].x, b + e.y, e.z + N[k].z)]) { meta = k; break; }   // (the wall, not a crate)
    }
  }
  setKeepingPlace(w, e.x, b + e.y, e.z, id, meta);
}
// an emergency light's place still holds one (lit or out, or the old red torch an older ship has), or nothing: a light
// the crew broke or built over is left alone
bool emergencySpot(World& w, const ShipLayout& Ly, ivec3 e) {
  const BlockId c = w.getBlock(e.x, dimBase(DIM_OVERWORLD) + e.y, e.z);
  return c == AIR || c == reg().blockId(Ly.emergencyLamp) || (!Ly.emergencyOff.empty() && c == reg().blockId(Ly.emergencyOff)) || c == reg().blockId("redstone_torch");
}
// a ship built before its lamps were the kit's (a dark lamp's old block, the old red torches): swapped for the design's own
// once, the first time it's loaded; then the lamps and lights go on and off as ever
void upgradeLights(Level& lv) {
  json& rec = shipRec(lv);
  if (rec.value("lightsKit", false)) return;
  const ShipLayout& Ly = layout(lv);
  rec["lightsKit"] = true;
  if (Ly.darkLamp == "redstone_lamp" && Ly.emergencyLamp == "redstone_torch") return;
  World& w = lv.world(REALM_SHIP);
  const int b = dimBase(DIM_OVERWORLD);
  const BlockId oldDark = reg().blockId("redstone_lamp"), dark = reg().blockId(Ly.darkLamp), oldEm = reg().blockId("redstone_torch");
  for (const ivec3& l : Ly.lamps) if (dark && w.getBlock(l.x, b + l.y, l.z) == oldDark) w.setBlock(l.x, b + l.y, l.z, dark);
  const json* f = shipFault(lv);
  const bool lit = !shipPower(lv) || (f && f->value("kind", std::string()) == "breaker");
  for (const ivec3& e : Ly.emergency) { const BlockId c = w.getBlock(e.x, b + e.y, e.z); if (c == oldEm || c == AIR) setEmergency(w, Ly, e, lit); }
}

// a ship built before its machines were the kit's props, or mended with the older blocks: once, the first time it's loaded,
// its mended panels' old blocks (copper, a sea lantern) become what a repair makes now (data/space/repairs.json "fixed"), the
// scout's drive core its three courses, and the scout's machines turned to face their rooms as props
void upgradeKit(Level& lv) {
  json& rec = shipRec(lv);
  if (rec.value("kitV2", false)) return;
  rec["kitV2"] = true;
  World& w = lv.world(REALM_SHIP);
  const int b = dimBase(DIM_OVERWORLD);
  const ShipLayout& Ly = layout(lv);
  const BlockId oldA = reg().blockId("copper_block"), oldB = reg().blockId("sea_lantern"), oldC = reg().blockId("cut_copper");
  for (const Repair& r : repairs()) {
    if (r.n > shipLevel(lv) || r.fixed.empty() || r.fixed == "@hull") continue;
    const ivec3 s = spotOf(lv, r), g(s.x, b + s.y, s.z);
    const BlockId c = w.getBlock(g.x, g.y, g.z), now = fixedAt(lv, r, s);
    if (now && c != now && (c == oldA || c == oldB || c == oldC)) setKeepingPlace(w, g.x, g.y, g.z, now, roomFacing(w, g));
  }
  if (Ly.key != "scout") return;
  const int D = SHIP_DECK_Y;
  static const char* OLD[3] = {"sk_panel_pipes", "sk_server_wall", "sk_panel_cables"}, *NEW[3] = {"sk_drive_base", "sk_drive_coil", "sk_drive_cap"};
  for (int x = -1; x <= 1; x++) for (int k = 0; k < 3; k++)
    if (w.getBlock(x, b + D + k, 9) == reg().blockId(OLD[k])) w.setBlock(x, b + D + k, 9, reg().blockId(NEW[k]), 2);   // (the drive core, facing the room)
  auto turn = [&](ivec3 p, const char* key, u8 meta) { if (w.getBlock(p.x, b + p.y, p.z) == reg().blockId(key)) w.setBlock(p.x, b + p.y, p.z, reg().blockId(key), meta); };
  turn(Ly.fabricator, "fabricator", 5); turn(Ly.breaker, "breaker_panel", 5);   // (six-way: their fronts toward +x, into the room)
  turn(ivec3(-3, D, 8), "fuel_tank", 3); turn(ivec3(3, D, 8), "life_support", 1);
}

// a scout built before its fittings were set onto its rooms' real walls (the owner, 2026-12-02): once, the first time it's
// loaded, each fitting the design sets flush (gen/ship_designs.cpp, ShipBuilt::placed) takes its place where it still
// stands as built; the galley counter becomes the maintenance bench (its own pegboard: the tool rack over it goes); the
// tank's burnt panel (or the tank it was mended into), set in the stern's wall at head height, goes to the deck below it
// beside the other tank; the hull's patch is the wall's own mesh again
// the Navigation Core off the windscreen (2026-12-02): an old scout's nav panel or star table under the windscreen at
// (0, deck, -9) moved to the bridge's starboard side (2, deck, -7), its record with it (gen/ship_designs.cpp scout faults)
void upgradeNav(Level& lv) {
  json& rec = shipRec(lv);
  if (rec.value("navV1", false)) return;
  rec["navV1"] = true;
  const ShipLayout& Ly = layout(lv);
  if (Ly.key != "scout") return;
  World& w = lv.world(REALM_SHIP);
  const int b = dimBase(DIM_OVERWORLD), D = SHIP_DECK_Y;
  const BlockId was = w.getBlock(0, b + D, -9);
  if ((was == reg().blockId("ship_fault") || was == reg().blockId("nav_table")) && w.getBlock(2, b + D, -7) == AIR) {
    if (const json* e = w.blockEntity(0, b + D, -9)) { const json keep = *e; w.setBlockEntity(2, b + D, -7, keep); w.setBlockEntity(0, b + D, -9, nullptr); }
    w.setBlock(2, b + D, -7, was, roomFacing(w, ivec3(2, b + D, -7)));
    w.setBlock(0, b + D, -9, AIR);
  }
}

void upgradeFit(Level& lv) {
  json& rec = shipRec(lv);
  if (rec.value("fitV1", false)) return;
  rec["fitV1"] = true;
  const ShipLayout& Ly = layout(lv);
  if (Ly.key != "scout" && Ly.key != "scout_c9") return;
  World& w = lv.world(REALM_SHIP);
  const int b = dimBase(DIM_OVERWORLD), D = SHIP_DECK_Y;
  auto id = [](const char* k) { return reg().blockId(k); };
  if (w.getBlock(2, b + D, -1) == id("sk_galley_counter")) {
    w.setBlock(2, b + D, -1, id("sk_maint_bench"), 1);
    if (w.getBlock(2, b + D + 1, -1) == id("sk_tool_rack")) w.setBlock(2, b + D + 1, -1, AIR);
  }
  const BlockId tank = w.getBlock(-3, b + D + 2, 9);
  if ((tank == id("ship_fault") || tank == id("fuel_tank")) && w.getBlock(-2, b + D, 9) == AIR) {
    if (const json* e = w.blockEntity(-3, b + D + 2, 9)) { const json keep = *e; w.setBlockEntity(-2, b + D, 9, keep); w.setBlockEntity(-3, b + D + 2, 9, nullptr); }
    w.setBlock(-2, b + D, 9, tank, roomFacing(w, ivec3(-2, b + D, 9)));
    w.setBlock(-3, b + D + 2, 9, id("sk_hull_cell"));
  }
  if (w.getBlock(-3, b + D + 1, -3) == id("sk_frame")) w.setBlock(-3, b + D + 1, -3, id("sk_hull_cell"));
  const ShipBuilt& B = shipBuilt(Ly.key);
  for (auto& [k, r] : B.placed) {
    auto [x, y, z] = k;
    const auto it = B.cells.find(k);
    if (it == B.cells.end()) continue;
    const BlockId now = w.getBlock(x, b + y, z), was = it->second.id;
    const bool kin = now == was || (reg().block(now).has("lowpoly") && reg().block(was).has("lowpoly") && reg().block(now).str("shape") == reg().block(was).str("shape"));   // (lit or out, burnt or mended)
    if (kin) w.setPlaceRec(x, b + y, z, r);
  }
}

// main power back (the ship's mind rebooted; an older ship's main breaker thrown): the first lamps come up white, the red
// emergency lights go out, the status board says so
void powerOn(Level& lv, Player& p, bool byBreaker) {
  World& w = lv.world(REALM_SHIP);
  const int b = dimBase(DIM_OVERWORLD);
  const ShipLayout& Ly = layout(lv);
  const BlockId lit = reg().blockId(Ly.litLamp) ? reg().blockId(Ly.litLamp) : reg().blockId("sea_lantern");
  for (int i = 0; i < Ly.mainLamps && i < (int)Ly.lamps.size(); i++) w.setBlock(Ly.lamps[i].x, b + Ly.lamps[i].y, Ly.lamps[i].z, lit);
  for (auto& e : Ly.emergency) if (emergencySpot(w, Ly, e)) setEmergency(w, Ly, e, false);
  shipRec(lv)["power"] = true;
  writeStatus(lv);
  if (byBreaker) {
    const vec3 at(Ly.breaker.x + 0.5f, b + Ly.breaker.y + 0.5f, Ly.breaker.z + 0.5f);
    lv.fx->particles("crit", at, 16); shipSound(lv, "ship_breaker", at, 24); shipSound(lv, "ship_power_up", at, 48);
    lv.fx->message(p.id, "The main breaker thunks over. The lights come up, the screens wake: the ship has power again.", "rare");
  } else {
    shipSound(lv, "ship_power_up", p.pos + vec3(0, 1.5f, 0), 48);
    lv.fx->message(p.id, "The ship's mind brings the main power back: the lights come up, the screens wake.", "rare");
  }
  lv.fx->message(p.id, "Two of its lights are still out: the power couplings burnt through. The drive is dead and the tank empty.");
  makeSites(lv);
  shipMindPowered(lv, p);   // (its lines about the world below: sim/ship_mind.h)
  if (const Repair* nx = nextRepair(lv)) lv.fx->message(p.id, "The debris scanner puts the " + itemLabel(nx->part) + " at " + siteHint(lv, nx->site) + ".");
}

// the shimmer of a beam where you stand (going: the beam out) and where you arrive (the beam in), each heard in its realm
void beamFx(Level& lv, int realm, vec3 at, bool in) {
  FxRealmScope fr(lv, realm);
  for (int k = 0; k < 4; k++) lv.fx->particles("end_mote", at + vec3(0, 0.4f + 0.5f * k, 0), 10);
  lv.fx->particles("white", at + vec3(0, 1, 0), 24);
  lv.fx->sound(in ? "ship_beam_in" : "ship_beam_out", at + vec3(0, 1, 0), 24, 0.8f);
}

void arrive(Level& lv, Player& p, int realm, vec3 at, float yaw) {
  beamFx(lv, p.realm, p.pos, false);
  lv.world(realm);
  p.realm = realm; p.pos = at; p.prevPos = at; p.vel = vec3(0); p.hasFallStart = false; p.fallDist = 0; p.yaw = yaw;
  p.invuln = std::max(p.invuln, BEAM_IN);   // (the reference's beam in: a second unhurt while you take shape)
  beamFx(lv, realm, at, true);
  sfxUi(lv, p, "ship_beam_in");   // (the one beamed hears it too: their ears are still where they left this tick)
}

void beamUp(Level& lv, Player& p) {
  const json spot = {{"x", p.pos.x}, {"y", p.pos.y}, {"z", p.pos.z}};
  if (p.realm == REALM_MAIN) p.data["ship"]["down"] = spot; else p.data["ship"]["downs"][std::to_string(p.realm)] = spot;   // (where you last beamed up from, each world its own)
  // beamed up from a beam pad: it's a place the teleporter can set you down from now on
  { World& w = lv.world(p.realm); const ivec3 f(ifloor(p.pos.x), ifloor(p.pos.y - 0.2f), ifloor(p.pos.z));
    if (reg().block(w.getBlock(f.x, f.y, f.z)).has("beamPad")) {
      json& pads = shipRec(lv)["pads"]; if (!pads.is_array()) pads = json::array();
      bool known = false; for (const json& q : pads) known |= q.value("x", 0) == f.x && q.value("y", 0) == f.y && q.value("z", 0) == f.z && q.value("r", 0) == p.realm;
      if (!known) { pads.push_back({{"x", f.x}, {"y", f.y}, {"z", f.z}, {"r", p.realm}}); lv.fx->message(p.id, "The teleporter has this beam pad's place now"); }
    } }
  loadShip(lv);
  p.data["ship"]["arriving"] = true;   // (held where the pad is till the ship is in: sim/ship tick)
  arrive(lv, p, REALM_SHIP, padStand(lv), 0.f);
}

// where the teleporter can set you down (the console's targets): the landing site always; once its focus is mended
// (repair 2), where you last beamed up from, each beam pad you've used, and beside each crewmate down on the world
struct BeamTarget { std::string name; bool spawn = false; vec3 at{0}; };
std::vector<BeamTarget> beamTargets(Level& lv, Player& p) {
  std::vector<BeamTarget> T;
  const int realm = orbitRealm(lv);
  T.push_back({(isDerelictRealm(realm) ? "the hangar of " : "the landing site on ") + placeName(orbitKey(lv)), realm == REALM_MAIN, realm == REALM_MAIN ? vec3(0) : landingSite(lv, realm)});
  // where you last beamed up from on this world (the reference's return warp: the world and your place on it, kept as you
  // leave): there from the first beam, not a repair's; the menu's first pick (shipReturnChoice)
  const json d = !p.data.contains("ship") ? json() : realm == REALM_MAIN ? p.data["ship"].value("down", json())
               : p.data["ship"].contains("downs") ? p.data["ship"]["downs"].value(std::to_string(realm), json()) : json();
  if (d.is_object()) T.push_back({"where you last beamed up from", false, vec3(d.value("x", 0.f), d.value("y", 0.f), d.value("z", 0.f))});
  if (shipLevel(lv) < 2) return T;
  if (vec3 ar; realm != REALM_MAIN && trailBeamSpot(lv, realm, ar)) T.push_back({"the rift's mark, by the arena", false, ar});   // (sim/trail.h)
  if (shipRec(lv).contains("pads") && shipRec(lv)["pads"].is_array())
    for (const json& q : shipRec(lv)["pads"]) if (q.value("r", 0) == realm)
      T.push_back({"the beam pad at " + std::to_string(q.value("x", 0)) + ", " + std::to_string(q.value("z", 0)), false, vec3(q.value("x", 0) + 0.5f, (float)q.value("y", 0) + 1.f, q.value("z", 0) + 0.5f)});
  for (auto& e : lv.entities()) if (e && !e->removed && e->isPlayer() && e.get() != &p && e->realm == realm)
    T.push_back({"beside " + static_cast<Player*>(e.get())->name, false, e->pos + vec3(0.6f, 0, 0)});
  return T;
}
// the menu opens on where you last beamed up from, when there is one (else the landing site): back down where you were
int returnChoice(Level& lv, Player& p) { const auto T = beamTargets(lv, p); return T.size() > 1 && !T[1].spawn && T[1].name == "where you last beamed up from" ? 1 : 0; }
int beamChoice(Level& lv, Player& p) { const int n = (int)beamTargets(lv, p).size(); return n ? std::clamp(p.data["ship"].value("target", 0), 0, n - 1) : 0; }

void beamDown(Level& lv, Player& p) {
  const auto T = beamTargets(lv, p);
  const BeamTarget& t = T[beamChoice(lv, p)];
  const json d = t.spawn ? json() : json{{"x", t.at.x}, {"y", t.at.y}, {"z", t.at.z}};
  const int realm = orbitRealm(lv);
  beamFx(lv, p.realm, p.pos, false);
  if (d.is_object()) {
    const vec3 at(d.value("x", 0.f), d.value("y", 0.f), d.value("z", 0.f));
    World& w = lv.world(realm);
    for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) w.requestChunk(dimOfY(std::clamp(ifloor(at.y), 0, WORLD_H - 1)), (ifloor(at.x) >> 4) + dx, (ifloor(at.z) >> 4) + dz, 1000);
    arrive(lv, p, realm, at, p.yaw);
    p.data["ship"]["landAt"] = {{"x", at.x}, {"y", at.y}, {"z", at.z}, {"t", 20.0}};   // (held there till its ground is in: the tick)
  } else {
    placeAtSpawn(lv, p, false);   // (the first time: the world's own start)
    p.invuln = std::max(p.invuln, BEAM_IN);
    beamFx(lv, REALM_MAIN, p.pos, true); sfxUi(lv, p, "ship_beam_in");
  }
  lv.fx->message(p.id, "Beamed down", "rare");
}

// ---- the old faults in flight (the breaker, the drive coil, the fuel leak) are gone: the reference's ships never stall, a
// hit or a bump breaks one listed part instead (sim/ship_damage.h). A save that still has one turns it into the part it was
// (shipFaultMigrate). shipRec "fault" is only ever read now, to turn it.
const json* shipFault(Level& lv) { const json& r = shipRec(lv); return r.contains("fault") && r["fault"].is_object() ? &r["fault"] : nullptr; }
std::string faultKind(Level& lv) { const json* f = shipFault(lv); return f ? f->value("kind", std::string()) : std::string(); }
void tellAboard(Level& lv, const std::string& m, const char* tone) { for (auto& e : lv.entities()) if (e && !e->removed && e->isPlayer() && e->realm == REALM_SHIP) lv.fx->message(e->id, m, tone); }
void lampsTo(Level& lv, bool on) {   // the lamps the repairs have earned, on or dark; the emergency lights the other way
  World& w = lv.world(REALM_SHIP);
  const int b = dimBase(DIM_OVERWORLD);
  const ShipLayout& Ly = layout(lv);
  const BlockId lit = reg().blockId(Ly.litLamp) ? reg().blockId(Ly.litLamp) : reg().blockId("sea_lantern");
  const BlockId dark = reg().blockId(Ly.darkLamp) ? reg().blockId(Ly.darkLamp) : reg().blockId("redstone_lamp");
  const int n = shipLevel(lv) >= 1 ? (int)Ly.lamps.size() : Ly.mainLamps;
  for (int i = 0; i < n && i < (int)Ly.lamps.size(); i++) w.setBlock(Ly.lamps[i].x, b + Ly.lamps[i].y, Ly.lamps[i].z, on ? lit : dark);
  for (auto& e : Ly.emergency) if (emergencySpot(w, Ly, e)) setEmergency(w, Ly, e, !on);
}

struct ShipSystem : LevelSystem {
  const char* name() const override { return "ship"; }
  double siteT = 0, sparkT = 0;
  // under way: the drive spools up (3 s), the ship cruises, then settles into orbit over where it was going
  void tripTick(Level& lv, double dt) {
    json& rec = shipRec(lv);
    if (!rec.contains("travel") || !rec["travel"].is_object()) return;
    json& T = rec["travel"];
    // a trip always runs on to its end (the reference's drives never strand you mid-way, and nothing aboard stops one): a
    // save from before, its drive stalled mid-trip by an old fault, simply goes on (its fault turned into a damaged part)
    if (T.contains("faultAt") || T.contains("faultT")) { T.erase("faultAt"); T.erase("faultT"); }
    const double t = T.value("t", 0.0) + dt, cruise = T.value("cruise", 20.0);
    T["t"] = t;
    const std::string to = T.value("to", std::string("home"));
    auto tellAboard = [&](const std::string& m, const char* tone) { for (auto& e : lv.entities()) if (e && !e->removed && e->isPlayer() && e->realm == REALM_SHIP) lv.fx->message(e->id, m, tone); };
    if (t >= 3 && !T.value("cruising", false)) {
      T["cruising"] = true;
      tellAboard((T.value("jump", false) ? "The jump coil flares and the stars smear: jumping to " : "Under way to ") + placeName(to) + (T.value("crawl", false) ? ", crawling on the generator" : "") + ": about " + std::to_string((int)std::lround(cruise)) + " seconds", "rare");
      shipSound(lv, T.value("jump", false) ? "ship_jump" : "ship_cruise_start", drivePos(lv), 80);
    }
    if (t >= 3 + cruise) {
      const bool jumped = T.value("jump", false);   // (read before the trip's record goes)
      if (jumped) rec["jumps"] = rec.value("jumps", 0) + 1;   // (the story's "Past the Rim": sim/rpg.cpp)
      rec["orbit"] = to; rec.erase("travel");
      galaxyMarkVisited(galaxyRec(lv), galaxySystemKeyOf(to), lv.info.day);   // (the galaxy map marks it)
      shipSound(lv, jumped ? "ship_jump_out" : "ship_arrive", drivePos(lv), 80);
      writeStatus(lv);
      if (const SpacePlace* sp = spacePlace(to, (i32)lv.info.seed))
        tellAboard(sp->kind == 'f' ? "Holding among " + sp->name + ". Out through the airlock to mine them: a multitool's beam held on a rock breaks it."
                                   : "Alongside " + sp->name + ". It's dark and cold aboard, with no air: the teleporter can put you in its hangar.", "rare");
      else if (const StarSystem* S = systemOfWorld(to); S && jumped)
        tellAboard("Out of the jump at " + S->name + ", " + S->star + ". In orbit over " + placeName(to) + ". The teleporter can set you down there now.", "rare");
      else tellAboard("In orbit over " + placeName(to) + ". The teleporter can set you down there now.", "rare");
    }
  }
  void sites(Level& lv) {
    makeSites(lv);
    json& rec = shipRec(lv);
    if (!rec.contains("sites")) return;
    World& w = lv.world(REALM_MAIN);
    for (json& st : rec["sites"]) {
      const int x = st.value("x", 0), z = st.value("z", 0);
      if (!st.value("placed", false)) { if (w.isLoaded(x, dimBase(DIM_OVERWORLD) + 64, z) && w.isLoaded(x + 9, dimBase(DIM_OVERWORLD) + 64, z + 9) && w.isLoaded(x - 9, dimBase(DIM_OVERWORLD) + 64, z - 9)) buildSite(lv, st); continue; }
      if (st.value("found", false)) continue;
      const vec3 at(x + 0.5f, (float)st.value("y", 0) + 1.f, z + 0.5f);
      for (auto& e : lv.entities()) {
        if (!e || e->removed || !e->isPlayer() || e->realm != REALM_MAIN) continue;
        const float d = glm::distance(vec2(e->pos.x, e->pos.z), vec2(at.x, at.z));
        if (d < 10) { st["found"] = true; lv.fx->message(e->id, "A piece of your ship, down in a scorched crater. The salvage crate is still whole.", "rare"); break; }
        if (d < 220) { for (int k = 0; k < 3; k++) lv.fx->particles("campfire_smoke", at + vec3(0, 1.5f + k * 2.5f, 0), 2); }   // (smoke rising till it's found)
      }
    }
  }
  void sparks(Level& lv) {   // the burnt-out panels spark now and then while someone's aboard to see
    bool aboard = false;
    for (auto& e : lv.entities()) if (e && !e->removed && e->isPlayer() && e->realm == REALM_SHIP) aboard = true;
    if (!aboard) return;
    World& w = lv.world(REALM_SHIP);
    const int b = dimBase(DIM_OVERWORLD);
    for (const Repair& r : repairs()) {
      const ivec3 sp = spotOf(lv, r);
      if (!reg().block(w.getBlock(sp.x, b + sp.y, sp.z)).has("shipFault")) continue;
      if (hash32(sp.x, sp.z, (i32)(lv.info.time * 3), 17) % 3) continue;
      lv.fx->particles("crit", vec3(sp.x + 0.5f, b + sp.y + 0.5f, sp.z + 0.5f), 4);
    }
  }
  // flown up to her where she hangs over a round world (creative flight, sim/ship_fly.h shipParkedOverXform): touching
  // her hull takes you in through the airlock to the pad, as the teleporter would, with no beam (the way down: her helm, or
  // the teleporter as ever)
  void boardFromOutside(Level& lv) {
    ShipXform X;
    bool have = false, tried = false;
    for (auto& e : lv.entities()) {
      if (!e || e->removed || !e->isPlayer()) continue;
      Player& p = *static_cast<Player*>(e.get());
      if (p.dead || p.riding || p.realm == REALM_SHIP || p.ghost) continue;
      if (!tried) { tried = true; have = shipParkedOverXform(lv, X); }
      if (!have || X.realm != p.realm) return;
      const ShipFootprint F = shipFootprint(lv);
      const glm::dvec3 q = X.toShip(glm::dvec3(p.pos) + glm::dvec3(0, 0.9, 0)) - F.anchor;
      constexpr double M = 1.5;   // (a hand's reach off the hull)
      if (q.x < F.lo.x - M || q.x > F.hi.x + M || q.y < F.lo.y - M || q.y > F.hi.y + M || q.z < F.lo.z - M || q.z > F.hi.z + M) continue;
      const json spot = {{"x", p.pos.x}, {"y", p.pos.y}, {"z", p.pos.z}};
      if (!p.data.contains("ship") || !p.data["ship"].is_object()) p.data["ship"] = json::object();
      if (p.realm == REALM_MAIN) p.data["ship"]["down"] = spot; else p.data["ship"]["downs"][std::to_string(p.realm)] = spot;
      loadShip(lv);
      p.data["ship"]["arriving"] = true;
      lv.world(REALM_SHIP);
      p.realm = REALM_SHIP; p.pos = padStand(lv); p.prevPos = p.pos; p.vel = vec3(0); p.hasFallStart = false; p.fallDist = 0; p.yaw = 0;
      sfxUi(lv, p, "ship_airlock_open");
      lv.fx->message(p.id, "Aboard through the airlock. Her helm flies you back down; the teleporter beams you down.", "rare");
      DQ_LOG("ship: %s came aboard from outside (over realm %d at %.0f %.0f %.0f)", p.name.c_str(), X.realm, spot["x"].get<double>(), spot["y"].get<double>(), spot["z"].get<double>());
    }
  }
  void tick(Level& lv, double dt) override {
    if (lv.isRemote() || !shipWorld(lv)) return;
    if ((siteT -= dt) <= 0) { siteT = 0.5; sites(lv); }
    if ((sparkT -= dt) <= 0) { sparkT = 0.7; sparks(lv); }
    tripTick(lv, dt);
    boardFromOutside(lv);
    shipMindTick(lv, dt);
    commissionTick(lv);
    if (!lv.info.data.value("ship", json::object()).value("lightsKit", false) && shipLoaded(lv)) upgradeLights(lv);
    if (!lv.info.data.value("ship", json::object()).value("kitV2", false) && shipLoaded(lv)) upgradeKit(lv);
    if (!lv.info.data.value("ship", json::object()).value("fitV1", false) && shipLoaded(lv)) upgradeFit(lv);
    if (!lv.info.data.value("ship", json::object()).value("navV1", false) && shipLoaded(lv)) upgradeNav(lv);
    if (!lv.info.data.value("ship", json::object()).value("spawnV1", false)) {
      // a world whose spawn the start's "out of the ground" lift moved onto the cabin roof (the newcomer lying on the pad
      // read as buried: client/session.cpp): its land spawn chosen again, the same one the seed gave it
      shipRec(lv)["spawnV1"] = true;
      const ShipLayout& Ly = layout(lv);
      const vec3 sp = lv.info.spawn;
      if (Ly.pad.y > -100 && sp.x == Ly.pad.x + 0.5f && sp.z == Ly.pad.z + 0.5f && sp.y > (float)(dimBase(DIM_OVERWORLD) + Ly.pad.y)) {
        lv.info.spawn.y = -1;
        chooseWorldSpawn(lv);
        DQ_LOG("ship: the world spawn off the cabin roof, back to the land (%.1f %.1f %.1f)", lv.info.spawn.x, lv.info.spawn.y, lv.info.spawn.z);
      }
    }
    for (auto& e : lv.entities()) {
      if (!e || e->removed || !e->isPlayer()) continue;
      Player& p = *static_cast<Player*>(e.get());
      if (p.dead) continue;
      // a newcomer: aboard the ship, by its pad, the beacon in hand
      if (!p.data.contains("ship") || !p.data["ship"].is_object()) {
        p.data["ship"] = json::object();
        loadShip(lv);
        p.data["ship"]["arriving"] = true;
        p.realm = REALM_SHIP; p.pos = padStand(lv); p.prevPos = p.pos; p.vel = vec3(0); p.hasFallStart = false; p.fallDist = 0; p.yaw = 0;
        // you wake lying on the teleporter pad (the reference's first moments: lounged in the teleporter, then up), a few
        // seconds or till you move (sim/blockfx.cpp tickSleep: on the pad, not a night's sleep)
        {
          const ShipLayout& Ly = layout(lv);
          p.sleeping = true;
          p.data["padWake"] = true;
          p.data["bedFrom"] = {p.pos.x, p.pos.y, p.pos.z};
          p.data["bedHead"] = {Ly.pad.x, Ly.pad.y + dimBase(DIM_OVERWORLD), Ly.pad.z, 4};
          p.data["bedBag"] = true; p.data["bedLift"] = PAD_TOP + 0.02f; p.data["bedMoved"] = false; p.data["sleepT"] = 0.0;
          p.data["ship"]["wakeT"] = 5.0;
          p.pitch = 1.55f;   // (on your back: the first thing you see, the ceiling; straight up, as far as the look goes. It
                             //  was 80 radians, out of range: the body's eased look came out a whole turn off, render/char_layer.cpp)
        }
        if (reg().item("ship_beacon")) p.give(ItemStack("ship_beacon", 1));
        if (reg().item("multitool")) {   // your own multitool, a plain C-class Mk1 of your own shape, and two batteries (core/tech_modules.h)
          p.give(makeMultitool((u32)(seeds::mix64(seeds::hashStr(p.name) ^ (u64)(u32)lv.info.seed) % 100000u), CLS_C, 1));
          if (reg().item("multitool_battery")) p.give(ItemStack("multitool_battery", 2));
        }
        // the basic space suit (the Mk 1 helmet, suit and boots, tools/port/space_suit.py, and its jetpack): the ship's first
        // crew finds it in the kit locker with the rest of what's aboard (the reference's start: your own clothes, the ship's
        // locker holding the kit; gen/ship_designs.cpp locker); anyone who comes aboard after gets their own in their bag.
        // The fabricator still makes them for spares.
        const bool firstCrew = !shipRec(lv).value("crewed", false) && !shipRec(lv).value("power", false) && shipRec(lv).value("level", 0) == 0;
        shipRec(lv)["crewed"] = true;
        if (!firstCrew) {
          for (const char* k : {"patchwork_helmet", "patchwork_suit", "patchwork_boots", "jetpack"}) if (reg().item(k)) p.give(ItemStack(k, 1));
        }
        lv.fx->message(p.id, "You wake aboard your ship, in orbit. Its engines are cold and half its lights are out.", "rare");
        if (shipMindAwake(lv)) lv.fx->message(p.id, "Stand on the teleporter pad and use it to beam down to the world below. The ship's beacon brings you back up.");
        else lv.fx->message(p.id, "Its screens are dark but one: the wall terminal beside the pad is asking to be rebooted.");
        continue;
      }
      // a beam charging: the light rises round you; moved away, it lets go; charged, it fires
      if (p.data["ship"].contains("wakeT")) {   // up off the pad (or already up: a move gets you up, sim/controller.cpp)
        const double t = p.data["ship"].value("wakeT", 0.0) - dt;
        if (t <= 0 || !p.sleeping) { if (p.sleeping) { riseFromBed(p); p.sleeping = false; p.pitch = 0; } p.data["ship"].erase("wakeT"); p.data.erase("padWake"); }
        else p.data["ship"]["wakeT"] = t;
      }
      if (p.data["ship"].contains("charge")) {
        json& C = p.data["ship"]["charge"];
        const vec3 from(C.value("x", 0.f), C.value("y", 0.f), C.value("z", 0.f));
        if (glm::distance(vec2(p.pos.x, p.pos.z), vec2(from.x, from.z)) > 1.2f) {
          p.data["ship"].erase("charge"); lv.fx->message(p.id, "The beam lets go");
          { FxRealmScope fr(lv, p.realm); lv.fx->sound("ship_beam_cancel", p.pos + vec3(0, 1, 0), 16, 0.8f); }
          continue;
        }
        const double t = C.value("t", 0.0) - dt; C["t"] = t;
        if (std::fmod(t, 0.1) < dt) lv.fx->particles("end_mote", p.pos + vec3(0, 0.2f + (float)((BEAM_OUT - t) / BEAM_OUT) * 1.8f, 0), 6);
        if (t <= 0) {
          const std::string dir = C.value("dir", std::string("down"));
          p.data["ship"].erase("charge");
          if (dir == "down" && p.realm == REALM_SHIP) beamDown(lv, p);
          else if (dir == "up" && p.realm == orbitRealm(lv)) { beamUp(lv, p); lv.fx->message(p.id, "Beamed aboard", "rare"); }
        }
        continue;
      }
      // just beamed down to a spot of your own (where you beamed up from, a pad, beside a crewmate): held there till its
      // ground is in, then stood in the first room above if something was built over it since
      if (p.data["ship"].contains("landAt")) {
        json& A = p.data["ship"]["landAt"];
        const vec3 at(A.value("x", 0.f), A.value("y", 0.f), A.value("z", 0.f));
        const double t = A.value("t", 0.0) - dt; A["t"] = t;
        World& w = lv.world(p.realm);
        const int bx = ifloor(at.x), by = std::clamp(ifloor(at.y), 0, WORLD_H - 1), bz = ifloor(at.z);
        if (p.realm != orbitRealm(lv) || p.dead || t <= 0 || glm::distance(vec2(p.pos.x, p.pos.z), vec2(at.x, at.z)) > 0.5f) p.data["ship"].erase("landAt");
        else if (!w.isLoaded(bx, by, bz) || !w.isLoaded(bx, std::max(by - 1, 0), bz)) { p.pos = at; p.vel = vec3(0); p.hasFallStart = false; p.fallDist = 0; }
        else {
          auto room = [&](float y) { return !collides(w, at.x - 0.3, y + 0.01, at.z - 0.3, at.x + 0.3, y + 1.8, at.z + 0.3); };
          if (!room(p.pos.y)) for (int y = by + 1; y < std::min(by + 64, WORLD_H - 2); y++) if (room((float)y)) { p.pos.y = (float)y; p.vel = vec3(0); break; }
          p.data["ship"].erase("landAt");
        }
      }
      // just beamed aboard: held at the pad until the ship's deck is there under you
      if (p.realm == REALM_SHIP && p.data["ship"].value("arriving", false)) {
        if (shipLoaded(lv)) { p.data["ship"].erase("arriving"); p.data["ship"].erase("holdAt"); }
        else {
          const json h = p.data["ship"].value("holdAt", json());   // (woken at a bed aboard: held there, sim/beds.h)
          p.pos = h.is_array() && h.size() >= 3 ? vec3(h[0].get<float>(), h[1].get<float>(), h[2].get<float>()) : padStand(lv);
          p.vel = vec3(0); p.hasFallStart = false; p.fallDist = 0;
        }
      }
      // adrift in open space round the ship: past 40 blocks its tractor beam draws you back toward it, past 64 its teleporter
      // catches you and brings you back aboard (and anything that falls far below the deck)
      if (p.realm == REALM_SHIP) {
        const ShipLayout& Ly = layout(lv);
        const vec3 mid = vec3(Ly.lo + Ly.hi) * 0.5f + vec3(0.5f, (float)dimBase(DIM_OVERWORLD), 0.5f);
        const float d = glm::distance(p.pos, mid);
        float pull = 40, catchAt = 64; shipTetherRange(lv, pull, catchAt);   // (wider parked among rocks: sim/space_places.h)
        if (d > catchAt || p.pos.y < dimBase(DIM_OVERWORLD) + SHIP_DECK_Y - catchAt - 6) {
          lv.fx->message(p.id, "The ship's teleporter catches you and brings you back aboard");
          arrive(lv, p, REALM_SHIP, padStand(lv), p.yaw);
          p.data["ship"].erase("tractor");
        } else if (d > pull) {
          p.vel += glm::normalize(mid - p.pos) * 3.f * (float)dt;
          if (!p.data["ship"].value("tractor", false)) { p.data["ship"]["tractor"] = true; lv.fx->message(p.id, "Too far out: the ship's tractor beam draws you back"); shipSound(lv, "ship_tractor", p.pos, 16); }
        } else if (d < pull - 10) p.data["ship"].erase("tractor");
      }
    }
  }
};

}  // namespace

// the beam charges a moment first (the light rises round you; step away and it lets go), then fires: the reference's
// teleport out time, one second (BEAM_OUT)
void startCharge(Level& lv, Player& p, const char* dir) {
  json& S = p.data["ship"];
  if (S.contains("charge")) { lv.fx->message(p.id, "The teleporter is charging"); return; }
  S["charge"] = {{"t", BEAM_OUT}, {"dir", dir}, {"x", p.pos.x}, {"y", p.pos.y}, {"z", p.pos.z}};
  { FxRealmScope fr(lv, p.realm); lv.fx->sound("ship_beam_charge", p.pos + vec3(0, 1, 0), 20, 0.8f); }
  lv.fx->message(p.id, std::string(dir) == "down" ? "The teleporter charges... hold still" : "The beacon calls the ship... hold still");
}

bool shipUse(UseCtx& u) {
  Level& lv = u.lv; Player& p = u.p;
  if (stationUse(u)) return true;   // (the waystation's depot, terminal and med bay: sim/station.cpp)
  if (shipKeelUse(u)) return true;  // (a Ship Keel: a hull of your own commissioned: sim/ship_commission.cpp)
  // the wall terminal by the pad: the ship's mind (sim/ship_mind.h): rebooted, the next line, or its status
  // (its screen stands in the measured wall, past its cell: a press on the hull cell it's set in is its use too)
  auto terminalAt = [&](ivec3 h) {
    World& w = u.world();
    const std::string& k = reg().block(w.getBlock(h.x, h.y, h.z)).key;
    if (k == "sk_wall_terminal") return true;
    if (k != "sk_hull_cell") return false;
    for (int dx = -1; dx <= 1; dx++) for (int dy = -1; dy <= 1; dy++) for (int dz = -1; dz <= 1; dz++)
      if (reg().block(w.getBlock(h.x + dx, h.y + dy, h.z + dz)).key == "sk_wall_terminal") return true;
    return false;
  };
  if (u.hasHit() && p.realm == REALM_SHIP && shipWorld(lv) && terminalAt(u.hit)) {
    if (!lv.isRemote()) shipMindUse(lv, p);
    return true;
  }
  // a ship computer: its program (ui/computer_screen.cpp); a keyboard: typing to the nearest computer (sim/shipcomp.h)
  if (u.hasHit() && !p.sneaking) {
    const BlockDef& bd = reg().block(u.world().getBlock(u.hit.x, u.hit.y, u.hit.z));
    if (bd.has("computer")) { if (!lv.isRemote()) openScreen(lv, p, "computer", {{"pos", {u.hit.x, u.hit.y, u.hit.z}}}); return true; }
    if (bd.has("keyboard")) {
      if (lv.isRemote()) return true;
      ivec3 c;
      if (!compNear(lv, p.realm, u.hit, c)) { lv.fx->message(p.id, "No computer within 8 blocks to type to"); return true; }
      openScreen(lv, p, "keys", {{"pos", {c.x, c.y, c.z}}});
      return true;
    }
  }
  // a damaged part (sim/ship_damage.h) repaired by hand at the drive (its core or its panel; the jump coil's panel for the
  // coil): half its build bill from the bag, empty-handed or holding some of it. The ship's status screen and /ship fix do
  // the same from anywhere
  if (u.hasHit() && p.realm == REALM_SHIP && !shipDamagedTech(lv).empty()) {
    const BlockDef& hb = reg().block(u.world().getBlock(u.hit.x, u.hit.y, u.hit.z));
    const Repair* at = repairAt(lv, u.hit);
    const bool coil = at && at->key == "jump", drive = !coil && (hb.key.rfind("sk_drive_", 0) == 0 || (at && at->key == "drive"));
    std::string part;
    if (coil || drive) for (const std::string& k : shipDamagedTech(lv)) if ((k == "hyperdrive") == coil) { part = k; break; }
    if (!part.empty()) {
      const std::map<std::string, int> bill = shipTechRepairBill(part);
      if (p.held().empty() || bill.count(p.held().id)) {
        if (lv.isRemote()) return true;
        std::string why;
        if (!shipTechRepair(lv, p, part, &why) && !why.empty()) lv.fx->message(p.id, why);
        return true;
      }
    }
  }
  // the fuel tank (repair 6): fuel cells poured in from your hand; looked at, how full it is
  if (u.hasHit() && reg().block(u.world().getBlock(u.hit.x, u.hit.y, u.hit.z)).has("fuelTank")) {
    if (lv.isRemote()) return true;
    if (p.realm != REALM_SHIP) { lv.fx->message(p.id, "It isn't plumbed to anything here"); return true; }
    if (!p.held().empty() && p.held().id == "fuel_cell") { pourFuel(lv, p, u.hit); return true; }
    lv.fx->message(p.id, "The fuel tank holds " + std::to_string(shipFuel(lv)) + "/" + std::to_string(fuelCap(lv)) + " cells. Use fuel cells on it to fill it.");
    return true;
  }
  // the nav table (repair 7): the star charts; the captain's seat (tools/port/ship_kit.py) is the helm: use while sitting
  // in it opens them the same way
  bool helm = false;
  if (p.riding) if (Entity* se = lv.entity(p.riding)) if (se->type == "seat" && se->data.is_object())
    helm = reg().block(reg().blockId(se->data.value("block", std::string()))).has("helm");
  const bool table = u.hasHit() && (reg().block(u.world().getBlock(u.hit.x, u.hit.y, u.hit.z)).has("navTable") || reg().block(u.world().getBlock(u.hit.x, u.hit.y, u.hit.z)).str("holo") == "globe");
  if (helm || table) {   // (a star table of the kit's too: the galaxy over it)
    if (lv.isRemote()) return true;
    if (p.realm != REALM_SHIP) { lv.fx->message(p.id, "It shows no ship to steer"); return true; }
    if (shipLevel(lv) < repairNo("cargo")) { lv.fx->message(p.id, "The ship can't cruise yet: the hull and the cargo beam come first"); return true; }
    openScreen(lv, p, "nav", table && !helm ? json{{"pos", {u.hit.x, u.hit.y, u.hit.z}}} : json::object());
    return true;
  }
  // a fuel cell on the drive core: into the launch thrusters' charge (sim/ship_fly.h: the reference's launch fuel)
  if (u.hasHit() && p.realm == REALM_SHIP && !p.held().empty() && p.held().id == "fuel_cell" && reg().block(u.world().getBlock(u.hit.x, u.hit.y, u.hit.z)).key.rfind("sk_drive_", 0) == 0) {
    shipLaunchRefill(lv, p);
    return true;
  }
  // ship's scrap on the drive core: the hull patched by hand (sim/ship_damage.h: a quarter of it a piece)
  if (u.hasHit() && p.realm == REALM_SHIP && !p.held().empty() && p.held().id == "ship_scrap" && reg().block(u.world().getBlock(u.hit.x, u.hit.y, u.hit.z)).key.rfind("sk_drive_", 0) == 0) {
    if (lv.isRemote()) return true;
    const ShipHealth h = shipHealth(lv);
    if (h.hull >= h.hullMax) { lv.fx->message(p.id, "The hull is whole"); return true; }
    shipRec(lv)["hull"] = std::min(h.hullMax, h.hull + h.hullMax * 0.25f);
    if (!p.creative()) { p.held().n--; if (p.held().n <= 0) p.held().clear(); }
    lv.fx->message(p.id, "The hull patched: " + std::to_string((int)std::lround(shipHealth(lv).hull)) + "/" + std::to_string((int)h.hullMax), "good");
    shipSound(lv, "ship_repair_done", p.pos, 24);
    return true;
  }
  // a jump coil booster (tools/port/galaxy.py) fitted by hand: used on the jump coil's panel or on the drive core, it's
  // the coil's for good (shipRec "boosters"), and the hyperdrive reaches further (shipJumpRange)
  if (u.hasHit() && !p.held().empty()) if (const ItemDef* bi = reg().item(p.held().id); bi && (bi->num("coilBooster", 0) > 0 || !bi->str("starDrive").empty())) {
    const BlockDef& hb = reg().block(u.world().getBlock(u.hit.x, u.hit.y, u.hit.z));
    const Repair* at = p.realm == REALM_SHIP ? repairAt(lv, u.hit) : nullptr;
    if ((at && at->key == "jump") || hb.key.rfind("sk_drive_", 0) == 0) {
      if (lv.isRemote()) { contentAction(lv, p, "coilBooster", json{{"x", u.hit.x}, {"y", u.hit.y}, {"z", u.hit.z}}); return true; }
      if (!bi->str("starDrive").empty()) trailFitDrive(lv, p); else shipFitBooster(lv, p);   // (a colour drive: sim/trail.h)
      return true;
    }
  }
  // a burnt-out panel: a repair fitted
  if (u.hasHit() && reg().block(u.world().getBlock(u.hit.x, u.hit.y, u.hit.z)).has("shipFault")) {
    if (lv.isRemote()) return true;
    if (p.realm != REALM_SHIP) { lv.fx->message(p.id, "It isn't part of your ship"); return true; }
    const Repair* at = repairAt(lv, u.hit);
    const int lvl = shipLevel(lv);
    // the cracked tank: its reserve bay takes fuel cells till the tank is mended
    if (at && at->key == "tank" && lvl < at->n && !p.held().empty() && p.held().id == "fuel_cell") {
      if (!shipPower(lv)) { lv.fx->message(p.id, "Dead: there's no power. Reboot the ship's mind at the wall terminal first."); return true; }
      pourFuel(lv, p, u.hit); return true;
    }
    // the half-burnt navigation core: till it's mended its charts still plot the near places (once the ship can cruise)
    if (at && at->key == "nav" && lvl >= repairNo("cargo") && lvl < at->n && !(nextRepair(lv) == at && stillNeeds(lv, p, *at).empty())) {
      lv.fx->message(p.id, "The navigation core is half burnt out: its charts show only the near places. Mending it (" + (nextRepair(lv) == at ? stillNeeds(lv, p, *at) : std::string("after the ") + (nextRepair(lv) ? nextRepair(lv)->name : std::string("rest"))) + ") brings back the far ones.");
      openScreen(lv, p, "nav", json::object());
      return true;
    }
    fitRepair(lv, p, u.hit);
    return true;
  }
  // the breaker panel: the ship's power back
  if (u.hasHit() && reg().block(u.world().getBlock(u.hit.x, u.hit.y, u.hit.z)).has("breakerPanel")) {
    if (lv.isRemote()) return true;
    if (p.realm != REALM_SHIP) { lv.fx->message(p.id, "It isn't wired to anything here"); return true; }
    if (shipPower(lv)) { lv.fx->message(p.id, "The main breaker is on"); return true; }
    powerOn(lv, p, true);
    return true;
  }
  // the airlock's ramp button: lets the ramp down landed, folds it up again (sim/ship_cross.cpp)
  if (u.hasHit() && p.realm == REALM_SHIP && reg().block(u.world().getBlock(u.hit.x, u.hit.y, u.hit.z)).has("rampButton")) {
    if (lv.isRemote()) return true;
    shipRampButton(lv, p);
    return true;
  }
  // the teleporter pad, stood on and used (looking down at it): its menu of where it can set you down (the reference's
  // way: you step onto the pad to use it)
  if (u.hasHit() && reg().block(u.world().getBlock(u.hit.x, u.hit.y, u.hit.z)).has("teleporter")) {
    if (lv.isRemote()) return true;
    if (isStationRealm(p.realm) || isDerelictRealm(p.realm)) {   // a station's docking pad, a derelict's: back aboard the ship, if it's still here
      if (orbitRealm(lv) != p.realm || underWay(lv)) { lv.fx->message(p.id, isDerelictRealm(p.realm) ? "Your ship isn't alongside" : "Your ship isn't docked here"); return true; }
      if (!standingOnPad(p, u.hit)) { lv.fx->message(p.id, "Step onto the pad to beam back to your ship"); return true; }
      startCharge(lv, p, "up");
      return true;
    }
    if (p.realm != REALM_SHIP) { lv.fx->message(p.id, "This pad answers only aboard your ship"); return true; }
    if (!standingOnPad(p, u.hit)) { lv.fx->message(p.id, "Step onto the pad to use it"); return true; }
    if (!shipMindAwake(lv)) { lv.fx->message(p.id, "The teleporter won't answer: the ship's systems are down. Reboot its mind at the wall terminal beside the pad"); shipSound(lv, "ship_ui_deny", p.pos, 8, 0.8f); return true; }
    if (underWay(lv)) { lv.fx->message(p.id, "The teleporter is off while the ship is under way"); return true; }
    if (!shipBeamInRange(lv)) { lv.fx->message(p.id, "The teleporter can't reach the world from out here: bring the ship nearer"); return true; }   // (free flight, far out: sim/ship_fly.h)
    if (shipField(lv)) { lv.fx->message(p.id, "Nothing under the ship to beam down to: the way out to the rocks is the airlock"); return true; }
    if (!p.carrying.is_null() && shipLevel(lv) < 4) { lv.fx->message(p.id, "The teleporter can't take what you're carrying: the cargo beam is out (repair 4)"); return true; }
    {   // its menu: where it can set you down, the world below first (ui/teleport_screen.cpp; the choice: shipPadBeam)
      json names = json::array();
      for (const BeamTarget& t : beamTargets(lv, p)) names.push_back(t.name);
      p.data["ship"]["padAt"] = {u.hit.x, u.hit.y, u.hit.z};
      openScreen(lv, p, "teleporter", json{{"pos", {u.hit.x, u.hit.y, u.hit.z}}, {"targets", names}, {"sel", returnChoice(lv, p)}, {"world", placeName(orbitKey(lv))}});
      shipSound(lv, "ship_ui_open", p.pos, 8, 0.8f);
    }
    return true;
  }
  // the ship's beacon: back up to the pad, from anywhere in the home world
  const ItemDef* held = !p.held().empty() ? reg().item(p.held().id) : nullptr;
  if (held && held->has("shipBeacon")) {
    // (aimed at a store, a crate or a locker, its use comes first: the beacon in hand doesn't stop your hands opening it)
    if (u.hasHit() && reg().block(u.world().getBlock(u.hit.x, u.hit.y, u.hit.z)).has("container")) return false;
    if (lv.isRemote()) return true;
    if (!shipWorld(lv) && !p.data.contains("ship")) { lv.fx->message(p.id, "It's silent: no ship answers"); return true; }
    if (p.realm == REALM_SHIP) { lv.fx->message(p.id, "You're aboard already"); return true; }
    if (underWay(lv)) { lv.fx->message(p.id, "No answer: the ship is under way"); return true; }
    if (!shipBeamInRange(lv)) { lv.fx->message(p.id, "No answer: the ship is too far out"); return true; }
    if (p.realm != orbitRealm(lv)) { lv.fx->message(p.id, bodyOfRealm(p.realm) || p.realm == REALM_MAIN ? "No signal: your ship is over " + placeName(orbitKey(lv)) : "No signal reaches the ship from here"); return true; }
    if (!p.creative() && !isStationRealm(p.realm) && !isDerelictRealm(p.realm)) {   // (aboard a station or a derelict alongside, the beam reaches anywhere)
      // the beam reaches only open sky, not the depths; it won't lock with something hostile close by
      const int land = landOf(dimOfY(ifloor(p.pos.y)));
      if (land == DIM_NETHER || land == DIM_END) { lv.fx->message(p.id, "Too deep: the beam can't reach you here"); return true; }
      const ivec3 head(ifloor(p.pos.x), ifloor(p.pos.y + p.eye), ifloor(p.pos.z));
      bool sky = (u.world().getLight(head.x, head.y, head.z) >> 4) >= 15;
      if (!sky && suitOf(p).signal)   // (the signal booster: open sky within 32 blocks straight up)
        for (int y = head.y + 1; y <= head.y + 32 && !sky; y++) sky = (u.world().getLight(head.x, y, head.z) >> 4) >= 15 && u.world().getBlock(head.x, y, head.z) == AIR;
      if (!sky) { lv.fx->message(p.id, suitOf(p).signal ? "No signal: too deep even for the booster" : "No signal: the beam needs open sky over you"); return true; }
      for (auto& e : lv.entities()) if (auto* c = dynamic_cast<Creature*>(e.get()); c && !c->removed && c->realm == p.realm && c->T->hostile && glm::distance(c->pos, p.pos) < 8) {
        lv.fx->message(p.id, "The beam won't lock: something hostile is too close"); return true;
      }
      if (!p.carrying.is_null() && shipLevel(lv) < 4) { lv.fx->message(p.id, "The beam can't take what you're carrying: the cargo beam is out (repair 4)"); return true; }
    }
    startCharge(lv, p, "up");
    return true;
  }
  return keelKitUse(u);   // (a keel kit, last: the pad and the panels come first: sim/ship_keel.cpp)
}

// ---- what the nav table's screen reads, and the trip it starts ----
std::string shipOrbitKey(Level& lv) { return orbitKey(lv); }
std::string shipOrbitName(Level& lv) { return placeName(orbitKey(lv)); }
int shipOrbitRealm(Level& lv) { return orbitRealm(lv); }
int shipFuel(Level& lv) { return shipRec(lv).value("fuel", 0); }
int shipRepairNo(const std::string& key) { return repairNo(key.c_str()); }
bool shipInTransit(Level& lv) { return underWay(lv); }
bool shipDriveMended(Level& lv) { return shipLevel(lv) >= repairNo("drive"); }
bool shipDriveMendedInfo(const LevelInfo& info) {
  const json* rec = info.data.is_object() && info.data.contains("ship") && info.data["ship"].is_object() ? &info.data["ship"] : nullptr;
  return rec && rec->value("level", 0) >= repairNo("drive");
}
int shipFuelCap(Level& lv) { return fuelCap(lv); }
float shipTransitLeft(Level& lv) {
  if (!underWay(lv)) return 0;
  const json& T = shipRec(lv)["travel"];
  return (float)std::max(0.0, 3 + T.value("cruise", 20.0) - T.value("t", 0.0));
}
std::vector<NavDest> navDestinations(Level& lv) {
  std::vector<NavDest> out;
  const std::string here = orbitKey(lv);
  const SpacePlace* herePlace = spacePlace(here, (i32)lv.info.seed);   // (at an asteroid field or a derelict: off one of the worlds)
  const std::string hereBody = herePlace ? herePlace->body : here;
  const BodyCard* from = bodyCard(hereBody);
  const StarSystem* hereSys = systemOfWorld(here);   // (null: the home system)
  const int fuel = shipFuel(lv);
  const float scale = cruiseScale(lv);   // (the cruise: the ship's drives and thrusters against the scout's)
  // someone still down on a world: the ship won't leave them
  std::string below;
  for (auto& e : lv.entities()) if (e && !e->removed && e->isPlayer() && e->realm != REALM_SHIP && !static_cast<Player*>(e.get())->dead) { below = static_cast<Player*>(e.get())->name; break; }
  const float tripFuel = shipTechStat(lv, "tripFuel", 1);   // (the ship's cruise and launch upgrades: each trip takes less)
  auto judge = [&](NavDest& d, int needLevel, const char* notYet) {
    if (tripFuel < 0.999f) { if (d.cost > 0) d.cost = std::max(1, (int)std::lround(d.cost * tripFuel)); if (d.costBack > 0) d.costBack = std::max(1, (int)std::lround(d.costBack * tripFuel)); }
    if (d.here) { d.why = "The ship is here"; return; }
    if (underWay(lv)) d.why = "Under way: " + std::to_string((int)std::ceil(shipTransitLeft(lv))) + " s to go (or call the trip off)";
    else if (shipLevel(lv) < needLevel) d.why = notYet;
    else if (!below.empty()) d.why = below + " is still down on the world below";
    else if (!d.jump && shipTechDamaged(lv, "pulse")) {   // (the pulse drive damaged: the generator's crawl home still goes)
      if (d.key == "home") { d.can = true; d.crawl = true; d.seconds *= 10; d.why = "The pulse drive is damaged: the ship will crawl home on its generator (repair it: " + shipTechBillText("pulse") + ")"; }
      else d.why = "The pulse drive is damaged: repair it (" + shipTechBillText("pulse") + "), on the ship's status screen or at the drive";
    }
    else if (fuel < d.cost) {
      if (d.key == "home" && !d.jump) { d.can = true; d.crawl = true; d.why = "Not enough fuel: the ship will crawl home on its generator, slowly"; d.seconds *= 10; }
      else d.why = "Not enough fuel: " + std::to_string(d.cost) + " cells needed, the tank holds " + std::to_string(fuel);
    } else {
      d.can = true;
      if (d.key != "home" && fuel - d.cost < d.costBack) d.why = "One way: you'll need fuel there to come back";
    }
  };
  auto card = [&](NavDest& d, const BodyCard* b) {
    d.name = b->name; d.kind = b->kind; d.notes = b->notes; d.tier = b->tier; d.gravity = b->gravity; d.air = b->air; d.tempDay = b->tempDay; d.tempNight = b->tempNight; d.rad = b->rad;
  };
  // the worlds of the star the ship is at (the home system's: home is the hub; a far star's: the star is)
  auto add = [&](const std::string& key) {
    NavDest d; d.key = key;
    const BodyCard* b = bodyCard(key);
    const bool way = key == "waystation";
    if (b) card(d, b);
    else if (way) { d.name = "the waystation"; d.kind = "a trading post in home orbit"; d.notes = "Fuel and refining, a med bay that clears radiation, a shipyard, a suit bench, a trader and a job board. They take gold coins."; d.tempDay = d.tempNight = 18; }
    else { d.name = "the home world"; d.kind = "your own world"; d.notes = "Where the landing site is."; }
    if (hereSys && b) d.star = hereSys->name + ", " + hereSys->star;
    d.here = key == here;
    d.cost = (from ? from->tripBack : here == "waystation" ? 1 : 0) + (b ? b->tripOut : way ? 1 : 0);
    d.costBack = b ? b->tripBack : way ? 1 : 0;
    d.seconds = ((from ? from->tripSeconds : here == "waystation" ? 8.f : 0.f) + (b ? b->tripSeconds : way ? 8.f : 0.f)) * scale;   // (its drives' push)
    if (from && from->hops.is_object() && from->hops.contains(key) && from->hops[key].is_object()) {   // (a neighbour: the giant and its moon)
      d.cost = from->hops[key].value("cost", d.cost); d.seconds = from->hops[key].value("seconds", d.seconds / scale) * scale;
    }
    if (herePlace) {   // (out at a field or a derelict: back to its world's orbit is a short hop; anywhere else, that and the way on)
      if (key == hereBody) { d.cost = 1; d.costBack = 1; d.seconds = 8.f * scale; }
      else { d.cost += 1; d.seconds += 8.f * scale; }
    }
    if (hereSys) judge(d, 7, "The drive, the tank and the navigation core must all be mended");
    else {
      const int need = b ? b->reach : repairNo("cargo");
      judge(d, need, need <= repairNo("cargo") ? "The hull and the cargo beam must be mended first"
                   : need <= repairNo("drive") ? "The drive must be mended first: its coils want moonsilver from the Moon"
                   : "The fuel tank and the navigation core must be mended first: what they want is on Rust");
    }
    out.push_back(d);
  };
  if (!hereSys) { add("home"); add("waystation"); for (const BodyCard& b : bodyCards()) add(b.key); }
  else {
    for (const std::string& w : hereSys->worlds) add(w);
    if (hereSys->station) {   // (its station: a short hop from anywhere at the star)
      NavDest d; d.key = hereSys->stationKey(); d.name = hereSys->stationName(); d.kind = "a station in orbit"; d.star = hereSys->name + ", " + hereSys->star;
      d.notes = "Fuel, a med bay, a shipyard, a suit bench, a trader and a job board, as at home. They take gold coins."; d.tempDay = d.tempNight = 18;
      d.here = d.key == here; d.cost = (from ? from->tripBack : 0) + 1; d.costBack = 1; d.seconds = (from ? from->tripSeconds : 0.f) + 8.f;
      judge(d, 7, "The drive, the tank and the navigation core must all be mended");
      out.push_back(d);
    }
  }
  // the system's places in space (sim/space_places.h): its asteroid fields and its derelict, each off one of its worlds: a
  // short hop from that world's orbit (or from another place off it), else as far as that world and the hop
  for (const SpacePlace& sp : systemSpacePlaces(hereSys ? hereSys->key : std::string("home"), (i32)lv.info.seed)) {
    const NavDest* w = nullptr;
    for (const NavDest& o : out) if (o.key == sp.body) w = &o;
    NavDest d; d.key = sp.key; d.name = sp.name; d.kind = sp.about; d.here = sp.key == here;
    d.notes = sp.kind == 'f' ? "Rocks of every size drift here. Out on a spacewalk, hold a multitool's beam on one till it breaks: gold, silver, crude and now and then a find."
                             : "Its hangar still stands open. Inside, no air and a killing cold; something may still be moving in there. Its crew's stores and the captain's room are deep inside.";
    d.tempDay = d.tempNight = sp.kind == 'd' ? -60.f : -100.f; d.air = "none"; d.gravity = sp.kind == 'd' ? 1.f : 0.f;
    if (hereSys) d.star = hereSys->name + ", " + hereSys->star;
    const bool near = hereBody == sp.body;
    d.cost = near ? 1 : (w ? w->cost : 1) + 1; d.costBack = 1 + (w ? w->costBack : 0);
    d.seconds = (near ? 8.f : (w ? w->seconds : 0.f) + 8.f) * (near ? scale : 1.f);
    const BodyCard* bc = bodyCard(sp.body);
    int need = hereSys ? 7 : bc ? bc->reach : repairNo("cargo");
    if (sp.kind == 'd') need = std::max(need, repairNo("drive"));
    judge(d, need, sp.kind == 'd' ? "The drive must be mended to go alongside it" : need <= repairNo("cargo") ? "The hull and the cargo beam must be mended first" : "The ship must be mended further to reach it");
    out.push_back(d);
  }
  // jumps: to the stars in the hyperdrive's reach (gen/galaxy.h), nearest first, arriving over a star's first world (home a
  // star like the others: over the home world); the list keeps the nearest few (and home when it's in reach): every star in
  // reach can be jumped to from the galaxy map (shipJumpDest). Till the coil is mended, the stars a base jump would reach,
  // shown and not yet open
  const i32 seed = (i32)lv.info.seed;
  GalaxyStar hs;
  if (!galaxyStar(seed, shipStarKey(lv), hs)) return out;
  const double range = shipJumpRange(lv), baseLy = galaxyData().value("hyperdrive", json::object()).value("baseLy", 100.0);
  const size_t most = (size_t)galaxyData().value("map", json::object()).value("navJumps", 40);
  size_t listed = 0;
  for (const GalaxyStar& g : galaxyStarsNear(seed, hs.pos, range > 0 ? range : baseLy)) {
    if (g.key == hs.key || (listed >= most && !g.home)) continue;
    NavDest d;
    if (!shipJumpDest(lv, g.key, d)) continue;
    out.push_back(d); listed++;
  }
  trailNavDests(lv, out);   // (the rift wells' jumps and the Heart Drive's: sim/trail.h)
  return out;
}
static ShipTechStatsFn g_techStats;   // (the rolled ship tech's, when it's there: setShipTechStats)
bool shipJumpDest(Level& lv, const std::string& starKey, NavDest& d) {
  const i32 seed = (i32)lv.info.seed;
  GalaxyStar hs, g;
  if (!galaxyStar(seed, shipStarKey(lv), hs) || !galaxyStar(seed, starKey, g) || g.key == hs.key) return false;
  const double range = shipJumpRange(lv);
  const json grec = lv.info.data.is_object() ? lv.info.data.value("galaxy", json::object()) : json::object();
  d = NavDest();
  d.ly = glm::distance(g.pos, hs.pos); d.starKey = g.key; d.cls = g.cls; d.coreLy = g.coreLy(); d.visited = galaxyVisited(grec, g.key);
  const std::string ly = std::to_string((int)std::lround(d.ly)) + " light-years";
  if (g.home) { d.key = "home"; d.name = "the home world"; d.star = "the home system"; d.kind = "a jump home, " + ly; d.notes = "Back to the home system, over the home world."; }
  else {
    const StarSystem* S = starSystem(g.key);
    if (!S || S->worlds.empty()) return false;
    d.key = S->worlds[0];
    if (const BodyCard* b = bodyCard(d.key)) { d.name = b->name; d.notes = b->notes; d.tier = b->tier; d.gravity = b->gravity; d.air = b->air; d.tempDay = b->tempDay; d.tempNight = b->tempNight; d.rad = b->rad; }
    d.star = S->name + ", " + S->star;
    d.kind = "a jump to " + S->star + ", " + ly + ": " + std::to_string(S->worlds.size()) + " worlds" + (S->station ? " and a station" : "");
  }
  d.jump = true; d.cost = d.costBack = galaxyJumpFuel(d.ly); d.seconds = galaxyJumpSeconds(d.ly);
  const int fuel = shipFuel(lv);
  if (underWay(lv)) d.why = "Under way: " + std::to_string((int)std::ceil(shipTransitLeft(lv))) + " s to go (or call the trip off)";
  else if (shipLevel(lv) < repairNo("jump")) d.why = "The jump coil must be mended (it needs the Star Chart)";
  else if (range <= 0) d.why = "The ship has no jump drive: its engine carries the jump coil";
  else if (shipTechDamaged(lv, "hyperdrive")) d.why = "The jump coil is damaged: repair it (" + shipTechBillText("hyperdrive") + "), on the ship's status screen or at its panel";
  else if (d.ly > range + 1e-9) d.why = std::to_string((int)std::lround(d.ly - range)) + " light-years past the drive's reach";
  else if (std::string shut; !trailJumpOpen(lv, g, shut)) d.why = shut;   // (a colour the drives don't open: sim/trail.h)
  else {
    std::string below;
    for (auto& e : lv.entities()) if (e && !e->removed && e->isPlayer() && e->realm != REALM_SHIP && !static_cast<Player*>(e.get())->dead) { below = static_cast<Player*>(e.get())->name; break; }
    if (!below.empty()) d.why = below + " is still down on the world below";
    else if (fuel < d.cost) d.why = "Not enough fuel: " + std::to_string(d.cost) + " cells needed, the tank holds " + std::to_string(fuel);
    else { d.can = true; if (fuel - d.cost < d.costBack) d.why = "One way: you'll need fuel there to come back"; }
  }
  return true;
}
std::map<std::string, float> shipStats(Level& lv) {
  ShipAssembly A;
  std::map<std::string, float> s = shipAssemblyOf(lv, A) ? shipAssemblyStats(A) : std::map<std::string, float>{{"jump", 1.f}};   // (an older design: the scout's coil)
  const json& rec = shipRec(lv);
  if (rec.contains("boosters") && rec["boosters"].is_array())
    for (const json& b : rec["boosters"]) if (b.is_string()) if (const ItemDef* d = reg().item(b.get<std::string>())) s["jumpLy"] += (float)d->num("coilBooster", 0);
  if (rec.contains("tech") && rec["tech"].is_array()) {
    std::vector<std::string> ids;   // (the rolled upgrades fitted at a bench: "template#seed", core/tech_modules.h)
    for (const json& t : rec["tech"]) {
      if (t.is_string() && shipTechDamaged(lv, t.get<std::string>())) continue;   // (damaged: nothing till it's repaired, sim/ship_damage.h)
      if (g_techStats) { g_techStats(t, s); continue; }
      if (t.is_string()) ids.push_back(t.get<std::string>());
      else if (t.is_object() && t.contains("stats") && t["stats"].is_object()) for (auto& [k, v] : t["stats"].items()) if (v.is_number()) s[k] += v.get<float>();
    }
    if (!ids.empty()) for (auto& [k, v] : techSums(ids, "ship")) if (k == "jumpLy" || k == "jumpPct") s[k] += v;   // (a jump upgrade's light-years and share)
  }
  return s;
}
void setShipTechStats(ShipTechStatsFn f) { g_techStats = std::move(f); }
double shipJumpRange(Level& lv) { return shipLevel(lv) >= repairNo("jump") ? galaxyJumpRange(shipStats(lv)) : 0.0; }
bool shipHasJumped(Level& lv) {
  const json& rec = shipRec(lv);
  return rec.value("jumps", 0) > 0 || shipStarKey(lv) != "home";   // (an older save's ship out at another star has jumped)
}
std::string shipStarKey(Level& lv) {
  const json& rec = shipRec(lv);
  if (underWay(lv) && rec["travel"].is_object() && rec["travel"].contains("from")) return rec["travel"].value("from", std::string("home"));
  const std::string s = galaxySystemKeyOf(orbitKey(lv));
  return s.empty() ? std::string("home") : s;
}
bool shipTravel(Level& lv, Player& p, const std::string& to) {
  std::vector<NavDest> D = navDestinations(lv);
  {   // a star in reach that the list doesn't keep (the galaxy map's): its own jump
    bool listed = false; for (const NavDest& d : D) listed |= d.key == to;
    const std::string star = to == "home" ? std::string("home") : galaxySystemKeyOf(to);
    NavDest j;
    if (!listed && !star.empty() && (to == "home" || to == star + "p0") && shipJumpDest(lv, star, j) && j.key == to) D.push_back(j);
  }
  for (const NavDest& d : D) if (d.key == to) {
    if (!d.can) { lv.fx->message(p.id, d.why.empty() ? "The ship can't go there" : d.why); return false; }
    json& rec = shipRec(lv);
    if (d.jump) ensureRealms(lv, to);   // (an open star's realms, handed out as the ship sets off for it)
    const std::string from = shipStarKey(lv);
    if (!d.crawl) rec["fuel"] = shipFuel(lv) - d.cost;
    rec["travel"] = {{"to", to}, {"t", 0.0}, {"cruise", d.seconds}, {"crawl", d.crawl}, {"jump", d.jump}, {"from", from}};
    if (d.jump) rec["travel"]["ly"] = std::round(d.ly * 10) / 10;
    writeStatus(lv);
    lv.fx->message(p.id, d.jump ? "The jump coil charges: " + (d.star.empty() ? d.name : d.star) : "The drive spools up: course for " + d.name, "rare");
    shipSound(lv, d.jump ? "ship_jump_charge" : "ship_engine_start", drivePos(lv), 80, 1, d.crawl ? 0.8f : 1.f);
    return true;
  }
  lv.fx->message(p.id, "No such place on the charts");
  return false;
}

bool shipFitBooster(Level& lv, Player& p) {
  const ItemDef* bi = !p.held().empty() ? reg().item(p.held().id) : nullptr;
  if (!bi || bi->num("coilBooster", 0) <= 0) return false;
  if (p.realm != REALM_SHIP) { lv.fx->message(p.id, "It fits only your own ship's jump coil"); return false; }
  if (shipLevel(lv) < repairNo("jump")) { lv.fx->message(p.id, "The jump coil must be mended before a booster can go on it"); return false; }
  json& B = shipRec(lv)["boosters"];
  if (!B.is_array()) B = json::array();
  for (const json& k : B) if (k == bi->key) { lv.fx->message(p.id, "The coil already carries a " + bi->name + ": one of each Mk"); return false; }
  const double was = shipJumpRange(lv);
  B.push_back(bi->key);
  if (!p.creative()) { p.held().n--; if (p.held().n <= 0) p.held().clear(); }
  writeStatus(lv);
  lv.fx->message(p.id, "The " + bi->name + " is fitted to the jump coil: the jump range is " + std::to_string((int)std::lround(shipJumpRange(lv))) +
                 " light-years (it was " + std::to_string((int)std::lround(was)) + ")", "rare");
  shipSound(lv, "ship_repair_done", drivePos(lv), 24);
  return true;
}

std::string shipFaultKind(Level& lv) { return faultKind(lv); }
void shipStartFault(Level& lv, const std::string& kind) {   // (the old faults' names: the part each is now)
  const std::string part = kind == "breaker" ? "shield" : kind == "coil" ? "pulse" : kind;
  if (std::find(shipTechKeys().begin(), shipTechKeys().end(), part) == shipTechKeys().end()) return;
  shipTechBreak(lv, part);
  writeStatus(lv);
}
void shipLampsRestore(Level& lv) { lampsTo(lv, true); }
void shipHoldAt(Level& lv, Player& p, vec3 at) {
  if (lv.isRemote() || !shipWorld(lv) || !p.data.contains("ship") || !p.data["ship"].is_object()) return;
  loadShip(lv);
  p.data["ship"]["arriving"] = true; p.data["ship"]["holdAt"] = json::array({at.x, at.y, at.z});
}

bool shipTravelAbort(Level& lv, Player* p) {
  if (lv.isRemote() || !underWay(lv)) return false;
  json& rec = shipRec(lv);
  const std::string to = rec["travel"].value("to", std::string());
  rec.erase("travel");   // (its orbit is still the place it set out from: a trip writes it only on arriving)
  writeStatus(lv);
  shipSound(lv, "ship_engine_stall", drivePos(lv), 64, 0.8f);
  for (auto& e : lv.entities()) if (e && !e->removed && e->isPlayer() && e->realm == REALM_SHIP && lv.fx)
    lv.fx->message(e->id, (p ? p->name + " calls the trip off" : std::string("The trip is called off")) + ": the drive spools down. Holding over " + placeName(orbitKey(lv)) + "; the helm has her.", "rare");
  return true;
}
void shipTravelAbortOrSend(Level& lv, Player& p) {
  if (lv.isRemote()) contentAction(lv, p, "shipAbort", json::object());
  else shipTravelAbort(lv, &p);
}

void shipPowerUp(Level& lv, Player& p) { if (!lv.isRemote() && !shipPower(lv)) powerOn(lv, p, false); }

// the teleporter menu's choice (ui/teleport_screen.cpp): checked again here (the host's), then the beam
void shipPadBeam(Level& lv, Player& p, int choice) {
  if (lv.isRemote() || p.realm != REALM_SHIP || !shipWorld(lv) || !p.data.contains("ship") || p.data["ship"].contains("charge")) return;
  const json at = p.data["ship"].value("padAt", json());
  if (!at.is_array() || at.size() < 3) return;
  if (!standingOnPad(p, ivec3(at[0].get<int>(), at[1].get<int>(), at[2].get<int>()))) { lv.fx->message(p.id, "Step onto the pad to beam down"); return; }
  if (!shipMindAwake(lv) || underWay(lv) || !shipBeamInRange(lv) || shipField(lv)) { lv.fx->message(p.id, "The teleporter can't reach the world from here"); return; }
  if (!p.carrying.is_null() && shipLevel(lv) < 4) { lv.fx->message(p.id, "The teleporter can't take what you're carrying: the cargo beam is out (repair 4)"); return; }
  const auto T = beamTargets(lv, p);
  if (T.empty()) return;
  p.data["ship"]["target"] = std::clamp(choice, 0, (int)T.size() - 1);
  lv.fx->message(p.id, "Beaming down to " + T[beamChoice(lv, p)].name);
  startCharge(lv, p, "down");
}
void shipPadBeamOrSend(Level& lv, Player& p, int choice) {
  if (lv.isRemote()) contentAction(lv, p, "padBeam", json{{"i", choice}});
  else shipPadBeam(lv, p, choice);
}

void shipTravelOrSend(Level& lv, Player& p, const std::string& to) {
  if (lv.isRemote()) contentAction(lv, p, "shipTravel", json{{"to", to}});
  else shipTravel(lv, p, to);
}

std::vector<RepairLine> shipRepairs(Level& lv, Player* p) {
  std::vector<RepairLine> out;
  const int done = shipLevel(lv);
  for (const Repair& r : repairs()) {
    RepairLine L; L.n = r.n; L.key = r.key; L.name = r.name; L.fixed = r.fixed; L.done = r.n <= done; L.next = r.n == done + 1; L.locked = r.locked;   // (n counts from 1; the level is how many are done)
    if (L.next && p) L.needs = stillNeeds(lv, *p, r);
    out.push_back(L);
  }
  return out;
}
bool shipRepairAt(Level& lv, Player* p, ivec3 at, RepairLine& out) {
  const Repair* r = repairAt(lv, at);
  if (!r) return false;
  const int done = shipLevel(lv);
  out = RepairLine(); out.n = r->n; out.key = r->key; out.name = r->name; out.fixed = r->fixed; out.locked = r->locked;
  out.done = r->n <= done; out.next = r->n == done + 1;
  if (out.next && p) out.needs = stillNeeds(lv, *p, *r);
  return true;
}
int shipRepairsDone(Level& lv) { return shipLevel(lv); }
bool shipNewcomerSpot(Level& lv, int& realm, vec3& at) {
  if (!shipWorld(lv)) return false;
  realm = REALM_SHIP; at = padStand(lv);
  return true;
}
bool shipPowered(Level& lv) { return shipPower(lv); }

// ---- for testing (sim/ship_debug.cpp: /ship, and the computer's DEBUG page in creative) ----
int shipDebugRepair(Level& lv, Player* p, int upTo) {
  World& w = lv.world(REALM_SHIP);
  const int b = dimBase(DIM_OVERWORLD);
  const ShipLayout& Ly = layout(lv);
  const BlockId lit = reg().blockId(Ly.litLamp) ? reg().blockId(Ly.litLamp) : reg().blockId("sea_lantern");
  if (!shipPower(lv)) {   // the breaker thrown (quietly): the first lamps lit, the emergency lights out, the debris sites made
    for (int i = 0; i < Ly.mainLamps && i < (int)Ly.lamps.size(); i++) w.setBlock(Ly.lamps[i].x, b + Ly.lamps[i].y, Ly.lamps[i].z, lit);
    for (auto& e : Ly.emergency) if (emergencySpot(w, Ly, e)) setEmergency(w, Ly, e, false);
    shipRec(lv)["power"] = true;
    makeSites(lv);
  }
  for (const Repair& r : repairs()) {   // each panel mended as if fitted by hand
    if (r.n > upTo || r.n <= shipLevel(lv)) continue;
    const ivec3 spot = spotOf(lv, r);
    const BlockId fixed = fixedAt(lv, r, spot);
    if (spot.y > -1000) setKeepingPlace(w, spot.x, b + spot.y, spot.z, fixed ? fixed : reg().blockId("iron_block"), fixed ? roomFacing(w, ivec3(spot.x, b + spot.y, spot.z)) : 0);
    shipRec(lv)["level"] = r.n;
    if (r.key == "couplings") for (size_t i = Ly.mainLamps; i < Ly.lamps.size(); i++) w.setBlock(Ly.lamps[i].x, b + Ly.lamps[i].y, Ly.lamps[i].z, lit);
  }
  shipRec(lv).erase("fault");
  shipRec(lv)["fuel"] = fuelCap(lv);
  writeStatus(lv);
  if (p && lv.fx) lv.fx->message(p->id, "The ship is mended up to repair " + std::to_string(shipLevel(lv)) + ", its tank full", "rare");
  return shipLevel(lv);
}
void shipDebugFuel(Level& lv, int n) { shipRec(lv)["fuel"] = std::clamp(n, 0, fuelCap(lv)); writeStatus(lv); }
void shipDebugArriveNow(Level& lv) {   // (the trip under way over at once: in orbit where it was going)
  json& r = shipRec(lv);
  if (!r.contains("travel") || !r["travel"].is_object()) return;
  const std::string to = r["travel"].value("to", std::string("home"));
  r["orbit"] = to; r.erase("travel");
  galaxyMarkVisited(galaxyRec(lv), galaxySystemKeyOf(to), lv.info.day);
  writeStatus(lv);
}
void shipDebugBeamDown(Level& lv, Player& p) { beamDown(lv, p); }
void shipDebugBoard(Level& lv, Player& p) { arrive(lv, p, REALM_SHIP, padStand(lv), 0.f); }

void registerShip() {
  registerLevelSystem([](Level& lv) -> std::shared_ptr<LevelSystem> { (void)lv; return std::make_shared<ShipSystem>(); });
}

} // namespace dq
