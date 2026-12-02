// common/seeds.h — the seed tree: one way for every generator to get its numbers (docs/superpowers/specs/
// 2026-12-01-procgen-design.md, step 1).
//
// A place's address is its seed. A child's seed is hash(parent, index, purpose): the galaxy's seed -> a star's -> a
// planet's -> its moon's, and each of those -> one seed per purpose (its land, its life, its flora, its sky, its name...).
// Every purpose has one fixed salt here, so no two systems ever draw from the same numbers, and adding a new purpose never
// changes an old one's. Two kinds of randomness, kept apart:
//   - a SeedStream (a seeded generator stepped in order) for things made once: a planet's record, a species' body;
//   - posHash (stateless, of a seed and a position) for things scattered everywhere: whether this spot has a rock, which
//     one. A hash never depends on what was made before, so any chunk comes out the same in any order on any thread.
// Nothing here is stored: everything is remade from the address. Salts are part of the save's meaning: never renumber one.
#pragma once
#include "common/common.h"
#include <string_view>

namespace dq {

// what a seed is for (its salt). Fixed numbers: a new purpose takes a new number at the end of its group.
enum class Purpose : u32 {
  // places
  Galaxy = 0x51000001u, Region = 0x51000002u, System = 0x51000003u, Body = 0x51000004u, Moon = 0x51000005u,
  Station = 0x51000006u, SpacePlace = 0x51000007u,
  // a planet's record (gen/planet_record.h): one per roll, so changing one roll's table leaves the others as they were
  Record = 0x52000001u, Biome = 0x52000002u, SubType = 0x52000003u, TerrainKind = 0x52000004u, Sea = 0x52000005u,
  FloraLevel = 0x52000006u, LifeLevel = 0x52000007u, Weather = 0x52000008u, Hazard = 0x52000009u, Palette = 0x5200000Au,
  Resources = 0x5200000Bu, Flags = 0x5200000Cu, Climate = 0x5200000Du,
  // the land (gen/planet_gen.cpp, gen/terrain_layers.h)
  Land = 0x53000001u, TerrainLayer = 0x53000002u, Caves = 0x53000003u, Ores = 0x53000004u, Shapes = 0x53000005u,
  Features = 0x53000006u,
  // what grows and lives there
  Flora = 0x54000001u, Decor = 0x54000002u, Placement = 0x54000003u, Life = 0x54000004u, Species = 0x54000005u,
  Individual = 0x54000006u,
  // a rolled world's own (gen/far_life.h): its ground's colours, its plants, its creatures, its boss, its weather
  FarGround = 0x54000007u, FarFlora = 0x54000008u, FarFauna = 0x54000009u, Boss = 0x5400000Au, FarWeather = 0x5400000Bu,
  // places on the land
  Places = 0x55000001u, Settlement = 0x55000002u, Structure = 0x55000003u,
  // things made by seed
  Parts = 0x56000001u, Ship = 0x56000002u, ShipParts = 0x56000003u, Gear = 0x56000004u, Upgrade = 0x56000005u,
  Loot = 0x56000006u,
  // looks and words
  Sky = 0x57000001u, Name = 0x57000002u, Colour = 0x57000003u,
};

namespace seeds {

// splitmix64's finaliser: every bit of the input moves every bit of the output
constexpr u64 mix64(u64 z) {
  z += 0x9E3779B97F4A7C15ull;
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
  return z ^ (z >> 31);
}
// a label's number (FNV-1a, 64-bit): a slot's path, a module's key
constexpr u64 hashStr(std::string_view s) {
  u64 h = 0xCBF29CE484222325ull;
  for (char c : s) { h ^= (u8)c; h *= 0x100000001B3ull; }
  return h;
}
// the game's world seed (32-bit) as the root of the tree
constexpr u64 root(i32 worldSeed) { return mix64(0xD0C0'5EEDull ^ ((u64)(u32)worldSeed << 16)); }
// a child: the parent's seed, which child (a star's index, a planet's), what it's for
constexpr u64 child(u64 parent, u64 index, Purpose p) { return mix64(mix64(parent ^ (u64)(u32)p * 0x9E3779B97F4A7C15ull) + index); }
// a child named by a label (a slot's path, a key): the same as child(parent, hashStr(label), p)
constexpr u64 child(u64 parent, std::string_view label, Purpose p) { return child(parent, hashStr(label), p); }
// a seed's share of [0, 1) (53 bits)
constexpr double unit(u64 h) { return (double)(h >> 11) / 9007199254740992.0; }

// stateless: a seed at a place (a column, a cell of a grid) for one purpose; the same whatever was asked before
constexpr u64 at(u64 seed, i32 x, i32 y, i32 z, u32 salt) {
  return mix64(mix64(mix64(mix64(seed ^ salt) ^ (u64)(u32)x) ^ (u64)(u32)y) ^ (u64)(u32)z);
}
constexpr double atF(u64 seed, i32 x, i32 y, i32 z, u32 salt) { return unit(at(seed, x, y, z, salt)); }

}  // namespace seeds

// a seeded stream for things made once (xorshift64*: small, fast, no bad seeds)
struct SeedStream {
  u64 s;
  explicit SeedStream(u64 seed) : s(seeds::mix64(seed) | 1ull) {}
  u64 next() { s ^= s >> 12; s ^= s << 25; s ^= s >> 27; return s * 0x2545F4914F6CDD1Dull; }
  double f() { return seeds::unit(next()); }                                     // [0, 1)
  double range(double lo, double hi) { return lo + (hi - lo) * f(); }
  int rangeInt(int lo, int hi) { return hi <= lo ? lo : lo + (int)(next() % (u64)(hi - lo + 1)); }   // lo..hi inclusive
  bool chance(double p) { return f() < p; }
  // an index into weights (each >= 0), by weight; -1 when they sum to nothing
  template <class W> int weighted(const W& weights) {
    double total = 0; for (double w : weights) total += w > 0 ? w : 0;
    if (total <= 0) return -1;
    double r = f() * total; int i = 0, last = -1;
    for (double w : weights) { if (w > 0) { if (r < w) return i; r -= w; last = i; } i++; }
    return last;   // (rounding at the very top)
  }
};

}  // namespace dq
