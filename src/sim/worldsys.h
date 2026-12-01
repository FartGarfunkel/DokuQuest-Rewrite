// sim/worldsys.h — the world's own systems (port of world/world.js fluids + random ticks, the
// growth parts of game/blocks2.js, Game.tickFurnaces/tickFurnace + itemfix.js, game/crowd.js).
//   FluidSystem (WorldSystem): water/lava flow with the original levels and rates (water max 7 every
//     5 ticks of 1/20 s, lava max 3 every 28 — max 6 every 10 in the Ember Depths), sources from two
//     neighbours, waterlogged blocks as still sources, water+lava -> obsidian/cobblestone/stone,
//     plants washed away (with their drops), newly loaded chunks waking their liquids.
//   BlockRules (WorldSystem): Game.onBlockChanged reactions (sim/blockfx).
//   randomTicks: once a second around each player — saplings, crops, cane/cactus/kelp/bamboo, vines,
//     berry bushes, fire burning out, copper weathering, amethyst, hives, grass spreading/dying.
//   tickFurnaces: furnaces/smokers/blast furnaces smelt in loaded chunks (block entity JSON in the
//     original's format: {type:'furnace', items:[input, fuel, output], burn, burnMax, cook}).
#pragma once
#include "sim/level.h"

namespace dq {

constexpr float SMELT_TIME = 5;   // seconds per item at speed 1
// how fast each kind cooks: the smoker its food in half the time, the blast furnace its ore in SMELT_TIME, the furnace
// anything in twice that (the owner: the furnace slower than the blast furnace, half as fast as it had been)
inline double furnaceSpeed(const std::string& kind) { return kind == "smoker" ? 2.0 : kind == "blast" ? 1.0 : 0.5; }
void attachWorldSystems(Level& lv, World& w);
// While one of these lives, block changes are still reported (saving, net sync) but the gameplay reactions
// (fluids waking, supports, falling, hardening) stay quiet: world editing, lit/unlit furnace swaps.
struct QuietEdits { QuietEdits(); ~QuietEdits(); };
bool quietEdits();
// slice/slices: only the chunks in that share (each chunk is in one of them), so a second's random ticks are spread over
// the ticks of that second instead of all landing in one (10-20 ms every second on a desktop processor)
void randomTicks(Level& lv, World& w, float px, float pz, int slice = 0, int slices = 1);
bool growTree(Level& lv, World& w, int x, int y, int z, double r);
// the pieces of a random tick the catch-up (sim/catchup.h) shares with it
bool saplingStep(Level& lv, World& w, int x, int y, int z, BlockId id, u8 meta);   // a sapling's next stage (then its tree)
bool stemFruit(World& w, int x, int y, int z, const BlockDef& stem);               // a ripe stem sets its fruit beside it (true = one grew)
bool waterNear(World& w, int x, int y, int z, int r);
float bandDaylight(Level& lv, int y);
bool farmlandMoist(World& w, int x, int y, int z);              // moist farmland at (x,y,z): crops on it grow twice as fast
bool farmlandTick(Level& lv, World& w, int x, int y, int z, u8 meta);   // wetting, drying, back to dirt (true = it changed)
void trampleFarmland(Level& lv, World& w, int x, int y, int z); // landed on hard: back to dirt (what grew on it drops)
void tickFurnaces(Level& lv, double dt);
bool tickFurnace(json& e, double dt, const std::string& kind);   // true when something visible changed
float fuelValue(const std::string& itemKey);
std::string smeltResult(const std::string& input, const std::string& kind);   // "" if it doesn't smelt there
int smeltCount(const std::string& input, const std::string& kind);           // how many it makes (the refinery's fuel cells: more than one)
void crowdPush(Level& lv, float dt);
int fluidPending(World& w);   // queued fluid updates (tests/debug)
// two neighbouring water sources only fill a third at or below the sea (hillsides stay dry)
bool waterFormsInfiniteSourceAt(int y);
// A chisel changed (x,y,z): water in the empty octants, and no source left floating over a low step.
void settleCarvedFluids(World& w, int x, int y, int z);

} // namespace dq
