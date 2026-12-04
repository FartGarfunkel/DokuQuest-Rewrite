// gen/planet_gen.cpp — the land of the home system's other worlds (gen/space_bodies.h), from the card's "land" section:
//   a height from noise (base, amp, scale; "detail": a finer layer of [amp, scale]); craters (bowls with raised rims, a
//   few to a cell of the land); canyons (ridged noise cut down); polar caps (ice and snow past a distance north or south);
//   a lava (or other) sea filling the low ground up to its level;
//   the surface layers ("surface": [block, depth]...), then the rock by depth under the surface ("rock"), bedrock at the
//   floor; "patches": a block taking the top layer where a slow noise is past min (or under max); ice on the floor of
//   craters ("craterIce", the deepest share of the bowl);
//   caves (3D noise over a threshold, from y "from" up to "under" blocks below the surface; lava in them under "lava");
//   ores in veins ("per": veins a chunk, "size": blocks a vein, "from"/"to": band-local y, in rock only; "craterFloor":
//   on the floors of craters instead);
//   a giant's sky world ("deck": a rolling deck of cloud from the floor up to its level; "islands": skyrock islands
//   floating over it, a few to a cell, each domed on top and tapering to a point beneath, its layers from "surface" and
//   "rock"), the one over the landing ground always there;
//   its plants ("flora": [{block, on, per, below, cluster}]: on the surface's top, set into the ground's top, in caves on
//   their floors, on crater floors, or hanging under an island; per: plants a chunk; below: only where the land is lower;
//   cluster: a few together; stack: [lo, hi] pieces high, each piece's place in its meta; patch: [scale, min] only where a
//   slow noise is past min; above: only where the land is higher; noCrater: never in a crater's bowl);
//   its decor ("decor", the same form: stones, boulders, spires, bones, wreckage, vents: render/mesh_decor.cpp), placed
//   before the plants on a stream of numbers of its own, so the plants stand where they always stood less any a boulder takes.
// Every world the same for the same seed. No trees, no water (but a sea of what the card says).
// The height is a layer list (gen/terrain_layers.h): a hand-made card's old fields read as layers (the same land, block for
// block); a rolled world's card (gen/planet_record.h) brings its terrain kind's layers ("layers": noise, canyons, craters,
// and the 3D ones: shapes, arches, floating blobs, cut hollows), its ground by warmth and height bands ("grid", "climate"),
// its grass's tint ("tint": the palette's pick in the chunk's climate bytes) and winding tunnels ("tunnels"); its sea fills
// every open cell under its level.
#include "gen/space_bodies.h"
#include "gen/dimgens.h"
#include "gen/terrain_layers.h"
#include "core/registry.h"
#include "core/itemstack.h"
#include "world/dims.h"
#include "gen/gendefs.h"
#include <array>
#include <cmath>
#include <cstring>
#include <limits>
#include <mutex>
#include <unordered_map>
#include "gen/far_sites.h"
#include "gen/settlements.h"

namespace dq {

// ---- the cards ----
BodyCard cardFromJson(const std::string& k, const json& b) {
  BodyCard c; c.key = k;
  c.name = b.value("name", k); c.shortName = b.value("short", c.name); c.kind = b.value("kind", ""); c.notes = b.value("notes", "");
  c.realm = b.value("realm", -1); c.tier = b.value("tier", 0); c.gravity = b.value("gravity", 1.f); c.air = b.value("air", "breathable");
  if (b.contains("temp")) { const json& t = b["temp"]; c.tempDay = t.value("day", 15.f); c.tempNight = t.value("night", 5.f); c.tempDeep = t.value("deep", 10.f); c.tempCaps = t.value("caps", c.tempNight - 20); c.tempLava = t.value("lava", 200.f); }
  c.rad = b.value("rad", 0); c.dayDays = b.value("dayDays", 1.f);
  auto v3 = [](const json& a, vec3 d) { return a.is_array() && a.size() >= 3 ? vec3(a[0].get<float>(), a[1].get<float>(), a[2].get<float>()) : d; };
  if (b.contains("sky")) { const json& s = b["sky"]; c.skyKind = s.value("kind", "space"); c.globe = s.value("globe", ""); c.globeSize = s.value("globeSize", 12.f);
    c.haze = v3(s.value("haze", json()), vec3(0)); c.night = v3(s.value("night", json()), vec3(0)); c.dust = v3(s.value("dust", json()), vec3(0.5f)); }
  if (b.contains("trip")) { c.tripSeconds = b["trip"].value("seconds", 30.f); c.tripOut = b["trip"].value("out", 5); c.tripBack = b["trip"].value("back", 5); c.hops = b["trip"].value("hops", json::object()); }
  c.reach = b.value("reach", 7); c.storms = b.value("storms", std::string());
  c.land = b.value("land", json::object());
  c.life = b.value("life", json::array());
  c.places = b.value("places", json::array());
  c.orbitGlobe = b.value("orbitGlobe", -1); c.system = b.value("system", std::string());
  if (b.contains("orbit") && b["orbit"].is_object()) { const json& o = b["orbit"]; c.orbitA = o.value("a", 0.0); c.orbitPhase = o.value("phase", 0.0); c.orbitIncl = o.value("incl", 0.0); }
  c.radius = b.value("radius", 0.0); c.archetype = b.value("archetype", std::string()); c.parent = b.value("parent", std::string());
  return c;
}

const std::vector<BodyCard>& bodyCards() {
  static const std::vector<BodyCard> V = [] {
    std::vector<BodyCard> v;
    auto j = readJson(dataDir() / "space" / "bodies.json");
    if (!j || !j->contains("bodies")) return v;
    for (auto& [k, b] : (*j)["bodies"].items()) v.push_back(cardFromJson(k, b));
    std::sort(v.begin(), v.end(), [](const BodyCard& a, const BodyCard& b) { return a.realm < b.realm; });
    return v;
  }();
  return V;
}
const BodyCard* farCard(const std::string& key);   // gen/space_systems.cpp
const BodyCard* farCardOfRealm(int realm);
const BodyCard* bodyCard(const std::string& key) { for (auto& c : bodyCards()) if (c.key == key) return &c; return farCard(key); }
const BodyCard* bodyOfRealm(int realm) { if (realm >= REALM_FAR0) return farCardOfRealm(realm); for (auto& c : bodyCards()) if (c.realm == realm) return &c; return nullptr; }

namespace {

struct Layer { BlockId id; int depth; };
struct Patch { BlockId id; double scale, min, max; };
struct Ore { BlockId id; int from, to; double per; int size; bool craterFloor; };

class PlanetGen : public DimGenerator {
public:
  // on: 0 surface, 1 ground, 2 cave, 3 crater, 4 under; stack: pieces high (a range); patch: only where a slow noise is
  // past patchMin (scale patchScale); above/below: the land's height it keeps to; noCrater: never in a crater's bowl
  struct Flora { BlockId id; int on; double per; int below, cluster; int stackMin = 1, stackMax = 1; double patchScale = 0, patchMin = 0; int above = 0; bool noCrater = false; };
  PlanetGen(const BodyCard& card, i32 seed) : C(card), seed(seed), n1((u32)seed * 2654435761u + 11), n2((u32)seed * 40503u + 977), n3((u32)seed * 97u + 31337) {
    const Registry& R = reg();
    auto B = [&](const std::string& k) { const BlockId b = R.blockId(k); return b ? b : R.blockId("stone"); };
    const json& L = C.land;
    land.build(L, seed);   // (the height: the datum and its layers; an old card's fields read as layers, the same land)
    if (L.contains("caps")) { const json& c = L["caps"]; caps = true; capFrom = c.value("from", 2048); capTop = B(c.value("top", "snow_block")); capUnder = B(c.value("under", "packed_ice")); capDepth = c.value("depth", 10); capCrude = c.value("crude", 0.05); crude = B("frozen_crude"); }
    if (L.contains("fluid")) { fluid = B(L["fluid"].value("block", "lava")); fluidLevel = L["fluid"].value("level", -1); }
    for (const json& s : L.value("surface", json::array())) if (s.is_array() && s.size() == 2) surface.push_back({B(s[0].get<std::string>()), s[1].get<int>()});
    for (const json& s : L.value("rock", json::array())) if (s.is_array() && s.size() == 2) rock.push_back({B(s[0].get<std::string>()), s[1].get<int>()});
    if (rock.empty()) rock.push_back({B("stone"), 999});
    for (const json& p : L.value("patches", json::array())) patches.push_back({B(p.value("block", "stone")), p.value("scale", 200.0), p.value("min", 9.0), p.value("max", -9.0)});
    if (L.contains("craterIce")) { iceBlock = B(L["craterIce"].value("block", "packed_ice")); iceDepth = L["craterIce"].value("depth", 0.7); }
    if (L.contains("deck")) { const json& k = L["deck"]; deck = B(k.value("block", "snow_block")); deckLevel = k.value("level", 92.0); deckAmp = k.value("amp", 5.0); deckScale = k.value("scale", 80.0); }
    if (L.contains("islands")) { const json& k = L["islands"]; islands = true; iCell = std::max(32, k.value("cell", 72)); iChance = k.value("chance", 0.8); iRMin = k.value("rMin", 9.0); iRMax = k.value("rMax", 24.0);
      iYMin = k.value("yMin", 108.0); iYMax = k.value("yMax", 168.0); iDepth = k.value("depth", 1.0); }
    for (const json& f : L.value("flora", json::array())) {
      const BlockId id = R.blockId(f.value("block", std::string()));
      if (id) flora.push_back(floraOf(id, f));
    }
    for (const json& f : L.value("decor", json::array())) {
      const BlockId id = R.blockId(f.value("block", std::string()));
      if (id) decor.push_back(floraOf(id, f));
    }
    // the four basics' deposits (data/space/planet_kinds.json resources.basics, tools/port/items_space.py: a rolled world's
    // land out in the open galaxy names them, gen/planet_record.cpp)
    for (const json& f : L.value("basics", json::array())) if (const BlockId id = R.blockId(f.value("block", std::string()))) basics.push_back(floraOf(id, f));
    if (L.contains("caves")) { const json& c = L["caves"]; caves = true; vScale = c.value("scale", 32.0); vThr = c.value("threshold", 0.65); vFrom = c.value("from", 6); vUnder = c.value("under", 10); vLava = c.value("lava", -1); }
    for (const json& o : L.value("ores", json::array())) ores.push_back({B(o.value("block", "iron_ore")), o.value("from", 0), o.value("to", 255), o.value("per", 1.0), o.value("size", 4), o.value("craterFloor", false)});
    for (const json& o : L.value("landing", json::array())) {
      const json r = o.value("r", json::array({12, 56}));
      const BlockId id = R.blockId(o.value("block", std::string()));
      if (id && r.is_array() && r.size() == 2) landingOres.push_back({id, o.value("n", 1), r[0].get<int>(), r[1].get<int>(), o.value("size", 2.0), o.value("depth", 4), o.value("top", 0)});
    }
    bedrock = B("bedrock"); lava = B("lava");
    rockIds.clear(); for (auto& l : rock) rockIds.push_back(l.id);
    // a rolled world's (gen/planet_record.h): its ground by temperature and height bands, its climate, its grass's tint,
    // its winding tunnels
    if (L.contains("grid")) {
      const json& G = L["grid"];
      grid = true;
      for (auto& t : G.value("temps", json::array())) tempBands.push_back(t.get<double>());
      gLake = G.value("lake", -1.0); gHills = G.value("hills", 999.0); gMountains = G.value("mountains", 999.0);
      static const char* ROWS[4] = {"lake", "plains", "hills", "mountains"};
      for (int r = 0; r < 4; r++) {
        const json row = G.value("rows", json::object()).value(ROWS[r], json::array());
        for (int c = 0; c < 7; c++) {
          std::vector<Layer>& g = ground[r][c];
          if (c < (int)row.size()) for (const json& l : row[(size_t)c]) if (l.is_array() && l.size() == 2) g.push_back({B(l[0].get<std::string>()), l[1].get<int>()});
          if (g.empty()) g = surface.empty() ? std::vector<Layer>{{rock[0].id, 1}} : surface;
        }
      }
    }
    if (L.contains("climate")) { const json& c = L["climate"]; climT = c.value("temp", 15.0); poleDrop = c.value("poleDrop", -60.0); altDrop = c.value("altDrop", 0.5); wander = c.value("wander", 7.0); wanderWidth = std::max(16.0, c.value("wanderWidth", 900.0)); climSea = c.value("sea", 120); }
    if (L.contains("tint") && L["tint"].is_array() && L["tint"].size() == 2) { tintT = L["tint"][0].get<int>(); tintH = L["tint"][1].get<int>(); }
    if (L.contains("tunnels")) { const json& t = L["tunnels"]; tunnels = true; tScale = std::max(8.0, t.value("scale", 110.0)); tWidth = t.value("width", 0.07); tFrom = t.value("from", 14); tUnder = t.value("under", 10); }
    newLand = L.contains("layers");
  }

  // ---- a rolled world's ground: its warmth at a column, the ground set its band takes ----
  double warmth(int x, int z, int h) const {
    const double lat = std::min(1.0, std::abs(z) / 4096.0);
    return climT + poleDrop * lat * lat - altDrop * std::max(0, h - climSea) + wander * n2.noise2(x / wanderWidth + 51.3, z / wanderWidth - 18.9);
  }
  const std::vector<Layer>& groundAt(int x, int z, int h, int* bandOut = nullptr) const {
    const double t = warmth(x, z, h);
    int c = 0; while (c < (int)tempBands.size() && c < 6 && t >= tempBands[(size_t)c]) c++;
    const int r = h < gLake ? 0 : h >= gMountains ? 3 : h >= gHills ? 2 : 1;
    if (bandOut) *bandOut = r;
    return ground[r][c];
  }
  // the block `depth` under a column's top, from its ground set then the rock
  BlockId layered(const std::vector<Layer>& top, int depth) const {
    int d = depth;
    for (const Layer& l : top) { if (d < l.depth) return l.id; d -= l.depth; }
    for (const Layer& l : rock) { if (d < l.depth) return l.id; d -= l.depth; }
    return rock.back().id;
  }

  // the land's height here, and how far into a crater's bowl (0 rim .. 1 the middle; -1 not in one)
  double height(int x, int z, double* inCrater = nullptr) const {
    if (skyWorld()) { if (inCrater) *inCrater = -1; return std::max(isleTop(x, z), deck ? deckAt(x, z) : 0); }   // (a giant: the island's top, else the deck's)
    return land.height(x, z, inCrater);
  }
  bool capAt(int z) const { return caps && std::abs(z) >= capFrom; }

  // ---- a giant's sky world: the cloud deck and the islands over it ----
  struct Isle { double ox, oz, r, top; };
  // the islands whose reach covers (x, z): every one within a cell of it (each cell rolls its own; the landing ground's
  // cell always has one, over the landing ground)
  void islesNear(int x, int z, std::vector<Isle>& out) const {
    out.clear();
    if (!islands) return;
    const int gx = (int)std::floor((double)x / iCell), gz = (int)std::floor((double)z / iCell);
    for (int cz = gz - 1; cz <= gz + 1; cz++) for (int cx = gx - 1; cx <= gx + 1; cx++) {
      const u32 h = hash32(seed, cx, cz, 0x15E5);
      const bool home = cx == 0 && cz == 0;
      if (!home && (h & 1023) / 1023.0 >= iChance) continue;
      Isle I;
      I.r = home ? iRMax : iRMin + hashFloat(seed, cx, cz, 0x15E6) * (iRMax - iRMin);
      const double m = std::min(I.r + 4, iCell * 0.5);
      I.ox = home ? 0.0 : cx * iCell + m + ((h >> 10) & 1023) / 1023.0 * (iCell - 2 * m);
      I.oz = home ? 0.0 : cz * iCell + m + ((h >> 20) & 1023) / 1023.0 * (iCell - 2 * m);
      I.top = home ? (iYMin + iYMax) * 0.5 : iYMin + hashFloat(seed, cx, cz, 0x15E7) * (iYMax - iYMin);
      out.push_back(I);
    }
  }
  // an island's top and bottom over (x, z); false: it doesn't reach there
  bool isleSpan(const Isle& I, int x, int z, int& top, int& bottom) const {
    const double dx = x + 0.5 - I.ox, dz = z + 0.5 - I.oz;
    const double ang = std::atan2(dz, dx);
    const double edge = I.r * (0.82 + 0.3 * n2.noise2(std::cos(ang) * 1.6 + I.ox * 0.013, std::sin(ang) * 1.6 + I.oz * 0.013));   // (a ragged rim)
    const double dd = std::sqrt(dx * dx + dz * dz) / std::max(1.0, edge);
    if (dd >= 1) return false;
    const double dome = 3.0 * (1 - dd * dd) + 2.2 * n1.noise2(x / 21.0, z / 21.0) * (1 - dd);
    top = (int)std::floor(I.top + dome);
    const double under = iDepth * I.r * std::pow(1 - dd, 0.75) * (0.8 + 0.4 * (0.5 + 0.5 * n3.noise2(x / 9.0, z / 9.0))) + 1.5;
    bottom = (int)std::floor(I.top - under);
    return top > bottom;
  }
  int deckAt(int x, int z) const { return (int)std::floor(deckLevel + deckAmp * n1.fbm2(x / deckScale, z / deckScale, 3)); }
  // the highest island's top over (x, z) (its bottom too), else -1
  int isleTop(int x, int z, int* bottom = nullptr) const {
    std::vector<Isle> I; islesNear(x, z, I);
    int best = -1, bb = -1;
    for (const Isle& s : I) { int t, b; if (isleSpan(s, x, z, t, b) && t > best) { best = t; bb = b; } }
    if (bottom) *bottom = bb;
    return best;
  }
  bool skyWorld() const { return deck || islands; }
  void generateSky(Chunk& c) {
    const int bx = c.cx * 16, bz = c.cz * 16;
    int H[16][16]; double into[16][16];
    std::vector<Isle> near;
    islesNear(bx + 8, bz + 8, near);   // (a chunk is far smaller than a cell: the islands near its middle reach all of it)
    for (int lz = 0; lz < 16; lz++) for (int lx = 0; lx < 16; lx++) {
      const int x = bx + lx, z = bz + lz;
      into[lz][lx] = -1;
      int h = 0;
      if (deck) {
        h = deckAt(x, z);
        for (int y = 0; y <= h; y++) c.set(lx, y, lz, y <= 1 || (y == 2 && hash32(seed, x, z, 3) % 2) ? bedrock : deck);
      }
      for (const Isle& s : near) {
        int top, bottom;
        if (!isleSpan(s, x, z, top, bottom)) continue;
        for (int y = std::max(bottom, 3); y <= top && y < 255; y++) {
          int dd = top - y; BlockId b = 0;
          for (const Layer& l : surface) { if (dd < l.depth) { b = l.id; break; } dd -= l.depth; }
          if (!b) { for (const Layer& l : rock) { if (dd < l.depth) { b = l.id; break; } dd -= l.depth; } if (!b) b = rock.back().id; }
          c.set(lx, y, lz, b);
        }
        h = std::max(h, top);
      }
      H[lz][lx] = h;
    }
    veins(c, H, into);
    landingDeposits(c, H);
    plants(c, H, into);
    places(c);
    landOf(c, nullptr);
  }

  // a rolled world's chunk (gen/planet_record.h): the ground by its bands, the 3D spans over it (arches, blobs, shapes added;
  // hollows cut), the sea in every hollow under its level, caves and tunnels, the grass's tint
  void generateRolled(Chunk& c, int H[16][16], double into[16][16], const double (*HF)[16]) {
    const int bx = c.cx * 16, bz = c.cz * 16;
    ColumnSpans sp;
    for (int lz = 0; lz < 16; lz++) for (int lx = 0; lx < 16; lx++) {
      const int x = bx + lx, z = bz + lz, h = H[lz][lx];
      int band = 1;
      const std::vector<Layer>& top = grid ? groundAt(x, z, h, &band) : surface;
      BlockId patch = 0;
      if (band == 1 || band == 2) for (const Patch& p : patches) { const double v = n2.noise2(x / p.scale + 77.3, z / p.scale - 41.9); if (v >= p.min || v <= p.max) { patch = p.id; break; } }
      const int topDepth = top.empty() ? 0 : top[0].depth;
      for (int y = 0; y <= h; y++) {
        const int depth = h - y;
        BlockId b = (y <= 1 || (y == 2 && hash32(seed, x, z, 3) % 2)) ? bedrock : layered(top, depth);
        if (patch && depth < topDepth && y > 2) b = patch;
        if (iceBlock && into[lz][lx] > iceDepth && depth < 2 && y > 2) b = iceBlock;
        c.set(lx, y, lz, b);
      }
      if (land.has3D() && land.spans(x, z, h, sp)) {
        for (const LandSpan& s : sp.add) {   // (land added: its top the ground of its own height's band, then that ground's layers, then rock)
          const std::vector<Layer>& st = grid ? groundAt(x, z, s.y1) : top;
          for (int y = std::max(3, s.y0); y <= std::min(250, s.y1); y++) if (c.get(lx, y, lz) == AIR) c.set(lx, y, lz, layered(st, s.y1 - y));
        }
        for (const LandSpan& s : sp.cut) for (int y = std::max(3, s.y0); y <= std::min(250, s.y1); y++) c.set(lx, y, lz, AIR);
      }
      // the sea: every open cell up to its level
      if (fluid && fluidLevel > 0) for (int y = 3; y <= fluidLevel && y < 255; y++) if (c.get(lx, y, lz) == AIR) c.set(lx, y, lz, fluid);
      if (caves) for (int y = vFrom; y < h - vUnder; y++) {
        const double v = n3.noise3(x / vScale, y / (vScale * 0.7), z / vScale) * 0.5 + 0.5;
        if (v > vThr) c.set(lx, y, lz, y < vLava ? lava : AIR);
      }
      if (tunnels) for (int y = tFrom; y < h - tUnder; y++) {   // (winding tubes: where two noises both pass near nothing)
        const double a = n1.noise3(x / tScale, y / (tScale * 0.5), z / tScale), b = n2.noise3(x / tScale + 40.1, y / (tScale * 0.5) - 12.7, z / tScale + 3.3);
        if (std::fabs(a) < tWidth && std::fabs(b) < tWidth) c.set(lx, y, lz, y < vLava ? lava : AIR);
      }
      if (tintT >= 0) {   // (the world's grass colour: its palette's pick, wandering a little)
        const int w = (int)std::lround(10 * n1.noise2(x / 300.0 + 9.7, z / 300.0 - 4.1));
        c.climate[(size_t)(lz * 16 + lx) * 2] = (u8)std::clamp(tintT + w, 0, 255);
        c.climate[(size_t)(lz * 16 + lx) * 2 + 1] = (u8)std::clamp(tintH - w / 2, 0, 255);
      }
    }
    veins(c, H, into);
    landingDeposits(c, H);
    plants(c, H, into);
    double HFa[16][16]; std::memcpy(HFa, HF, sizeof HFa);   // (an arena's floor flattens the land's own top under it)
    places(c, HFa);
    sites(c);
    lair(c);
    settlements(c, HFa);   // (its peoples' villages: the land levelled under them, eased round them)
    landOf(c, HFa);   // (the smooth land fill: the ground near its height from its fraction; arches, blobs and hollows from their blocks)
  }

  void generate(Chunk& c) override {
    if (skyWorld()) { generateSky(c); return; }
    const int bx = c.cx * 16, bz = c.cz * 16;
    int H[16][16]; double into[16][16], HF[16][16];
    for (int lz = 0; lz < 16; lz++) for (int lx = 0; lx < 16; lx++) { HF[lz][lx] = height(bx + lx, bz + lz, &into[lz][lx]); H[lz][lx] = (int)std::floor(HF[lz][lx]); }
    if (newLand) { generateRolled(c, H, into, HF); return; }
    for (int lz = 0; lz < 16; lz++) for (int lx = 0; lx < 16; lx++) {
      const int x = bx + lx, z = bz + lz, h = H[lz][lx];
      const bool cap = capAt(z);
      // the top layer's block where a patch lies
      BlockId patch = 0;
      for (const Patch& p : patches) { const double v = n2.noise2(x / p.scale + 77.3, z / p.scale - 41.9); if (v >= p.min || v <= p.max) { patch = p.id; break; } }
      for (int y = 0; y <= h; y++) {
        const int depth = h - y;
        BlockId b;
        if (y <= 1 || (y == 2 && hash32(seed, x, z, 3) % 2)) b = bedrock;
        else if (cap && depth < capDepth) b = depth == 0 ? capTop : capUnder;
        else {
          int d = depth; b = 0;
          for (const Layer& l : surface) { if (d < l.depth) { b = l.id; break; } d -= l.depth; }
          if (b && depth < (surface.empty() ? 0 : surface[0].depth) && patch) b = patch;
          if (!b) { for (const Layer& l : rock) { if (d < l.depth) { b = l.id; break; } d -= l.depth; } if (!b) b = rock.back().id; }
          if (iceBlock && into[lz][lx] > iceDepth && depth < 2) b = iceBlock;   // (the dark floor of a crater: old ice)
        }
        c.set(lx, y, lz, b);
      }
      if (cap && capCrude > 0) for (int y = h - capDepth + 1; y < h - 1; y++) if (hashFloat(seed, x, y, z) < capCrude) c.set(lx, y, lz, crude);
      if (fluid && h < fluidLevel) for (int y = h + 1; y <= fluidLevel; y++) c.set(lx, y, lz, fluid);
      // caves
      if (caves) for (int y = vFrom; y < h - vUnder; y++) {
        const double v = n3.noise3(x / vScale, y / (vScale * 0.7), z / vScale) * 0.5 + 0.5;
        if (v > vThr) c.set(lx, y, lz, y < vLava ? lava : AIR);
      }
    }
    veins(c, H, into);
    landingDeposits(c, H);
    plants(c, H, into);
    places(c, HF);
    landOf(c, HF);
  }
  // A Smooth world's land (gen/land_density.h): the chunk's blocks handed to the land fill with this world's own shape near
  // its surface (the height's fraction: the land's top at height + 0.5, a slope through the columns), so the land runs in
  // slopes as the height does. Read from the blocks alone, a gentle slope had come out a flight of flat terraces, each
  // step's edge a dark band (the contour lines seen across the other worlds from above). Caves and the giant's islands
  // keep the estimate from the blocks (their shape isn't a height); the blocks always win.
  void landOf(Chunk& c, const double (*HF)[16]) const {
    GenBuf& b = GenBuf::local();
    if (!b.landOn) return;
    for (int sy = 0; sy < SECS; sy++) if (const Section* s = c.secs[sy].get()) {
      std::memcpy(b.blocks + sy * 4096, s->blocks, sizeof(s->blocks));
      std::memcpy(b.meta + sy * 4096, s->meta, sizeof(s->meta));
    }
    if (HF) {
      std::array<float, 256> top;
      for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) top[z * 16 + x] = (float)HF[z][x];
      b.landField = [top](int x, int y, int z) -> float {
        const float f = (float)y - top[z * 16 + x];   // (a cell's middle y + 0.5 against the surface at height + 0.5)
        return std::fabs(f) < 2.5f ? f : std::numeric_limits<float>::quiet_NaN();
      };
    }
    b.store(c);
  }
  // ores, in veins (deterministic per chunk)
  void veins(Chunk& c, const int H[16][16], const double into[16][16]) const {
    Mulberry32 rnd((u32)hash32(seed, c.cx, c.cz, 5501));
    for (size_t oi = 0; oi < ores.size(); oi++) {
      const Ore& o = ores[oi];
      int n = (int)o.per; if (rnd() < o.per - n) n++;
      for (int k = 0; k < n; k++) {
        int lx = (int)(rnd() * 16), lz = (int)(rnd() * 16);
        int y;
        if (o.craterFloor) { if (into[lz][lx] < 0.5) continue; y = H[lz][lx]; }
        else y = o.from + (int)(rnd() * std::max(1, o.to - o.from));
        for (int b = 0; b < o.size; b++) {   // (each step of the vein)
          if (lx >= 0 && lx < 16 && lz >= 0 && lz < 16 && y > 2 && y < 255) {
            const BlockId at = c.get(lx, y, lz);
            bool host = o.craterFloor ? at != AIR : false;
            for (BlockId r : rockIds) host |= at == r;
            if (host) c.set(lx, y, lz, o.id);
          }
          const int dir = (int)(rnd() * 6);
          if (dir == 0) lx++; else if (dir == 1) lx--; else if (dir == 2) lz++; else if (dir == 3) lz--; else if (dir == 4) y++; else y--;
        }
      }
    }
  }
  // ---- the landing ground's own seams (the card's "landing": [{block, n, r: [min, max], size, depth, top}]): a few seams of
  // the world's special metals a short walk from where you beam down (r blocks from the landing ground), each showing at
  // the surface (top 0: its middle open to the sky; top k: k blocks under it) and running a few blocks down (depth), as the
  // open-space reference seeds its opening (the first resource it sends you to is the nearest deposit to the crash). The
  // deep veins stay as they were: these are the landing's, enough for the repair the world is the way to.
  struct LandingOre { BlockId id; int n, rMin, rMax; double size; int depth, top; };
  struct Seam { BlockId id; int x, z, depth, top; double r; u32 salt; };
  std::vector<LandingOre> landingOres;
  mutable std::once_flag seamOnce; mutable std::vector<Seam> seams;
  void findSeams() const {
    int lx = 0, lz = 0;
    if (newLand && !skyWorld()) { std::call_once(padOnce, [this] { findPad(); }); lx = padX; lz = padZ; }
    int k = 0;
    for (const LandingOre& o : landingOres) for (int i = 0; i < o.n; i++, k++) {
      for (int t = 0; t < 12; t++) {   // (somewhere dry and on land: off the lava sea, on an island over the deck)
        const u32 h = hash32(seed, 7331 + k, t, 17);
        const double a = (h % 10000) / 10000.0 * 6.2831853 + k * 2.39996, d = o.rMin + ((h >> 14) % 1000) / 1000.0 * (o.rMax - o.rMin);
        const int x = lx + (int)std::lround(std::cos(a) * d), z = lz + (int)std::lround(std::sin(a) * d);
        if (skyWorld()) { const int top = isleTop(x, z); if (top < 0 || (deck && top <= deckAt(x, z) + 2)) continue; }
        else if (fluid && height(x, z) < fluidLevel + 2) continue;
        seams.push_back({o.id, x, z, o.depth, o.top, o.size, (u32)(k * 977 + 13)});
        break;
      }
    }
  }
  void landingDeposits(Chunk& c, const int H[16][16]) const {
    if (landingOres.empty()) return;
    std::call_once(seamOnce, [this] { findSeams(); });
    const int bx = c.cx * 16, bz = c.cz * 16;
    const BlockId flu = fluid;
    for (const Seam& sm : seams) {
      const int R = (int)std::ceil(sm.r) + 1;
      if (sm.x + R < bx || sm.x - R > bx + 15 || sm.z + R < bz || sm.z - R > bz + 15) continue;
      for (int dz = -R; dz <= R; dz++) for (int dx = -R; dx <= R; dx++) {
        const int x = sm.x + dx, z = sm.z + dz, lx = x - bx, lz = z - bz;
        if (lx < 0 || lx > 15 || lz < 0 || lz > 15) continue;
        const double d = std::hypot((double)dx, (double)dz) + 0.35 * ((hash32(x, z, sm.salt, 3) % 100) / 100.0);   // (a ragged edge)
        if (d > sm.r) continue;
        const int top = sm.top + (d > sm.r * 0.55 ? 1 : 0);   // (the middle open, the edge under a skin of the ground)
        const int bottom = sm.top + std::max(1, (int)std::lround(sm.depth * (1 - d / (sm.r + 0.5))));
        for (int k = top; k <= bottom; k++) {
          const int y = H[lz][lx] - k;
          if (y <= 3 || y >= 254) continue;
          const BlockId at = c.get(lx, y, lz);
          if (at == AIR || at == bedrock || at == deck || (flu && at == flu) || at == lava || at == sm.id) continue;
          if (hash32(x, y, z, sm.salt) % 100 >= 80) continue;   // (a seam, not a solid lump)
          bool host = false;
          for (BlockId r : rockIds) host |= at == r;
          for (const Layer& l : surface) host |= at == l.id;
          for (const Patch& pt : patches) host |= at == pt.id;
          if (iceBlock) host |= at == iceBlock;
          if (host) c.set(lx, y, lz, sm.id);
        }
      }
    }
  }
  // the plants (the card's "flora") and the land's decor (its "decor": stones, boulders, spires, bones, wreckage, vents),
  // deterministic per chunk: each on what holds it up. The decor first, on its own stream of numbers (so a world's plants
  // stand where they always stood, less any a boulder now takes); a stacked piece (a spire, a snag) gets its place in the
  // stack in its meta (render/mesh_decor.cpp)
  void plants(Chunk& c, const int H[16][16], const double into[16][16]) const {
    if (!decor.empty()) place(c, H, into, decor, 7717);
    if (!flora.empty()) place(c, H, into, flora, 7703);
    for (size_t i = 0; i < basics.size(); i++) place(c, H, into, {basics[i]}, 7741 + 131 * (int)i);   // (after the plants, each deposit on a stream of its own: they stand where they stood)
  }
  void place(Chunk& c, const int H[16][16], const double into[16][16], const std::vector<Flora>& list, int salt) const {
    const Registry& R = reg();
    Mulberry32 rnd((u32)hash32(seed, c.cx, c.cz, salt));
    auto solid = [&](int lx, int y, int lz) { const BlockId b = c.get(lx, y, lz); return b && R.tSolid[b] && !R.tLiquid[b] && b != deck && !R.tOrganic[b]; };
    auto open = [&](int lx, int y, int lz) { return y > 2 && y < 254 && c.get(lx, y, lz) == AIR; };
    auto topOf = [&](int lx, int lz) { for (int y = 253; y > 2; y--) if (c.get(lx, y, lz) != AIR) return y; return -1; };
    // a stack of h pieces from y up (h > 1: each piece's place in its meta), if there's room for all of it
    auto stand = [&](const Flora& f, int lx, int y, int lz, int h) {
      for (int k = 0; k < h; k++) if (!open(lx, y + k, lz)) { if (k == 0) return; h = k; break; }
      for (int k = 0; k < h; k++) c.set(lx, y + k, lz, f.id, h > 1 ? (u8)(((h - 1) << 4) | k) : (u8)0);
    };
    for (const Flora& f : list) {
      int n = (int)f.per; if (rnd() < f.per - n) n++;
      for (int k = 0; k < n; k++) {
        const int cx = (int)(rnd() * 16), cz = (int)(rnd() * 16);
        const int h = f.stackMax > 1 ? f.stackMin + (int)(rnd() * (f.stackMax - f.stackMin + 1)) : 1;
        for (int m = 0; m < f.cluster; m++) {
          const int lx = m == 0 ? cx : std::clamp(cx + (int)(rnd() * 5) - 2, 0, 15), lz = m == 0 ? cz : std::clamp(cz + (int)(rnd() * 5) - 2, 0, 15);
          if (f.patchScale > 0 && n1.noise2((c.cx * 16 + lx) / f.patchScale + 13.1, (c.cz * 16 + lz) / f.patchScale - 7.7) < f.patchMin) continue;   // (in its patches only)
          if (f.on != 2 && padNear(c.cx * 16 + lx, c.cz * 16 + lz)) continue;   // (the landing ground kept clear)
          if (f.on == 0 || f.on == 1 || f.on == 3) {   // the top of the land: on it, or set into it
            if (f.on == 3 && into[lz][lx] < 0.4) continue;
            if (f.noCrater && into[lz][lx] >= 0) continue;
            const int y = topOf(lx, lz);
            if (y < 0 || y > f.below || y < f.above || !solid(lx, y, lz)) continue;
            if (f.on == 1) c.set(lx, y, lz, f.id);
            else stand(f, lx, y + 1, lz, h);
          } else if (f.on == 2) {   // a cave's floor: up from somewhere in the rock to the first hollow
            const int top = std::min(H[lz][lx] - 6, 250);
            if (top < 8) continue;
            for (int y = 4 + (int)(rnd() * (top - 4)); y < top; y++) if (open(lx, y, lz) && solid(lx, y - 1, lz)) { stand(f, lx, y, lz, h); break; }
          } else if (f.on == 5) {   // the sea's floor: down through the water to the first ground, set there with the water kept round it
            int y = topOf(lx, lz);
            if (y < 0 || R.tLiquid[c.get(lx, y, lz)] != 1) continue;
            while (y > 3 && R.tLiquid[c.get(lx, y, lz)] == 1) y--;
            if (!solid(lx, y, lz) || R.tLiquid[c.get(lx, y + 1, lz)] != 1) continue;
            c.set(lx, y + 1, lz, f.id, (u8)0x80);   // (waterlogged: world/shapes.h WLOG)
          } else if (f.on == 4) {   // under an island: the first rock over the open air above the deck
            int y = 3;
            while (y < 250 && c.get(lx, y, lz) != AIR) y++;
            for (; y < 250; y++) if (solid(lx, y + 1, lz)) { if (open(lx, y, lz)) c.set(lx, y, lz, f.id); break; }
          }
        }
      }
    }
  }
  // ---- the places (the card's "places"): built into this chunk where they reach it ----
  struct Put {
    Chunk& c; int bx, bz;
    bool in(int x, int z) const { return x >= bx && x < bx + 16 && z >= bz && z < bz + 16; }
    void set(int x, int y, int z, BlockId id, u8 m = 0) { if (in(x, z) && y > 0 && y < 255) c.set(x - bx, y, z - bz, id, m); }
    void be(int x, int y, int z, json e) { if (in(x, z) && y > 0 && y < 255) c.blockEntities[colIdx(x - bx, y, z - bz)] = std::move(e); }
  };
  static json chestOf(const std::vector<std::pair<const char*, int>>& L) {
    json items = json::array(); for (int i = 0; i < 27; i++) items.push_back(nullptr);
    int n = 0; for (auto& [k, c] : L) if (reg().item(k) && n < 27) items[n++] = ItemStack(k, c).toJson();
    return json{{"type", "chest"}, {"items", items}};
  }
  void places(Chunk& c, double (*top)[16] = nullptr) const {
    if (!C.places.is_array() || C.places.empty()) return;
    const int bx = c.cx * 16, bz = c.cz * 16;
    Put P{c, bx, bz};
    for (const json& pl : C.places) {
      const std::string kind = pl.value("kind", std::string());
      if (kind == "arena") { arena(P, pl, top); continue; }
      if (pl.contains("x")) { const int x = pl.value("x", 0), z = pl.value("z", 0); if (std::abs(x - bx - 8) < 40 && std::abs(z - bz - 8) < 40) build(P, kind, x, z); continue; }
      const int cell = std::max(64, pl.value("cell", 448));
      const double chance = pl.value("chance", 0.5);
      const int gx = (int)std::floor((double)bx / cell), gz = (int)std::floor((double)bz / cell);
      for (int cz = gz - 1; cz <= gz + 1; cz++) for (int cx = gx - 1; cx <= gx + 1; cx++) {
        const u32 h = hash32(seed, cx, cz, 4242 + (int)kind.size());
        if ((h & 1023) / 1023.0 >= chance) continue;
        const int x = cx * cell + 24 + (int)((h >> 10) % (u32)(cell - 48)), z = cz * cell + 24 + (int)((h >> 20) % (u32)(cell - 48));
        if (std::abs(x - bx - 8) < 24 && std::abs(z - bz - 8) < 24) build(P, kind, x, z);
      }
    }
  }
  // a fragment guardian's arena (gen/trail.h; sim/trail.cpp wakes it): a round floor of the world's own ground set level
  // into the land (out of any sea), the land eased down or up to it all round, ten rift-stone pillars standing round its rim
  // and rift crystal formations clustered within (low-poly decor, render/mesh_decor.cpp); its middle clear for the guardian.
  // top: the land's own top here, flattened to match
  void arena(Put& P, const json& pl, double (*top)[16]) const {
    const int x0 = pl.value("x", 0), z0 = pl.value("z", 0), r = std::clamp(pl.value("r", 22), 8, 30), k = pl.value("step", 1), skirt = 11;
    if (std::abs(x0 - P.bx - 8) > r + skirt + 8 || std::abs(z0 - P.bz - 8) > r + skirt + 8) return;   // (the card's place reaches 40 round: r + skirt <= 41)
    const Registry& R = reg();
    auto B = [&](const char* key) { const BlockId b = R.blockId(key); return b ? b : R.blockId("stone"); };
    int F = (int)std::floor(height(x0, z0));
    if (fluid) F = std::max(F, fluidLevel + 1);
    F = std::clamp(F, 12, 226);
    const BlockId body = rock.empty() ? B("stone") : rock[0].id;
    for (int dz = -r - skirt; dz <= r + skirt; dz++) for (int dx = -r - skirt; dx <= r + skirt; dx++) {
      const int x = x0 + dx, z = z0 + dz;
      if (!P.in(x, z)) continue;
      const float d = std::hypot((float)dx, (float)dz);
      if (d > r + skirt + 0.5f) continue;
      const int hc = (int)std::floor(height(x, z));
      int fy = F;   // this column's top
      if (d > r + 0.5f) {   // the skirt: the land eased to the floor
        const float t = std::clamp((d - r) / (float)skirt, 0.f, 1.f), e = t * t * (3 - 2 * t);
        fy = (int)std::lround(F + (std::max(hc, fluid ? fluidLevel : 0) - F) * e);
      }
      // the world's own ground on top (its ground's layers here), its rock under
      const std::vector<Layer>& gl = grid ? groundAt(x, z, fy) : surface;
      int depth = 0;
      for (int y = fy; y >= std::min(hc, fy) - 3; y--, depth++) {
        BlockId b = body; int dd = depth;
        for (const Layer& l : gl) { if (dd < l.depth) { b = l.id; break; } dd -= l.depth; }
        P.set(x, y, z, b);
      }
      for (int y = fy + 1; y <= std::max(hc, fy) + 3 && y <= fy + 24; y++) P.set(x, y, z, fluid && y <= fluidLevel ? fluid : AIR);
      if (top) { const int lx = x - P.bx, lz = z - P.bz; top[lz][lx] = fy + 0.5; }
    }
    // its ring: standing stones of rift stone round its rim, the tall crags and the broken columns turn about, some fallen
    // (a gap, its rubble), crystal formations growing at their feet and within (stacked decor: render/mesh_decor.cpp reads a
    // piece's place and its stack's height from its meta)
    auto stack = [&](BlockId id, int x, int z, int h) { for (int q = 0; q < h; q++) P.set(x, F + 1 + q, z, id, (u8)(((h - 1) << 4) | q)); };
    const int N = 16;
    for (int i = 0; i < N; i++) {
      const float a = i * TAU / N + k * 0.37f;
      const u32 hh = hash32(seed, x0 + i, z0, 0xA7E2);
      const int px = x0 + (int)std::lround(std::cos(a) * (r - 0.5f)), pz = z0 + (int)std::lround(std::sin(a) * (r - 0.5f));
      if (hh % 7 == 0) { P.set(px, F + 1, pz, B("rift_pillar"), 0); continue; }   // (fallen: a stump)
      if (i % 2 == 0) stack(B("rift_spire"), px, pz, 5 + (int)(hh % 4));          // a crag, 5 to 8 high
      else stack(B("rift_pillar"), px, pz, 2 + (int)((hh >> 4) % 3));             // a broken column, 2 to 4
      if (i % 4 == 1) stack(B("rift_formation"), x0 + (int)std::lround(std::cos(a) * (r - 2.5f)), z0 + (int)std::lround(std::sin(a) * (r - 2.5f)), 2);
    }
    for (int i = 0; i < 5; i++) {   // inner crystal clusters, the guardian's cover and the pulse's shelter
      const float a = i * TAU / 5 + 0.3f + k * 0.21f;
      stack(B("rift_formation"), x0 + (int)std::lround(std::cos(a) * r * 0.6f), z0 + (int)std::lround(std::sin(a) * r * 0.6f), 3);
    }
  }
  void build(Put& P, const std::string& kind, int x0, int z0) const {
    const Registry& R = reg();
    auto B = [&](const char* k) { const BlockId b = R.blockId(k); return b ? b : R.blockId("stone"); };
    const int h = (int)std::floor(height(x0, z0));
    if (fluid && h < fluidLevel + 1) return;   // (not in a lava lake)
    if (kind == "lander") {   // an old survey lander on four legs, its door to the south, its log in its locker
      for (int sx : {-3, 3}) for (int sz : {-3, 3}) for (int y = h - 2; y <= h + 3; y++) P.set(x0 + sx, y, z0 + sz, B("iron_bars"));
      for (int dz = -3; dz <= 3; dz++) for (int dx = -3; dx <= 3; dx++) {
        P.set(x0 + dx, h + 4, z0 + dz, B("iron_block"));
        P.set(x0 + dx, h + 8, z0 + dz, B("gray_concrete"));
        const bool wall = std::abs(dx) == 3 || std::abs(dz) == 3;
        for (int y = h + 5; y <= h + 7; y++) P.set(x0 + dx, y, z0 + dz, wall ? (y == h + 6 && (dx == 0 || dz == 0) ? B("glass") : B("light_gray_concrete")) : AIR);
      }
      P.set(x0, h + 5, z0 + 3, AIR); P.set(x0, h + 6, z0 + 3, AIR);   // the door
      for (int y = h + 9; y <= h + 11; y++) P.set(x0, y, z0, B("iron_bars"));
      P.set(x0 - 2, h + 5, z0 - 2, B("sk_kit_locker"), 3);
      P.be(x0 - 2, h + 5, z0 - 2, chestOf({{"frost_chunk", 4}, {"raw_moonsilver", 3}, {"fuel_cell", 2}, {"bread", 3}, {"torch", 8}, {"lore_lander_log", 1}}));
      P.set(x0 + 2, h + 5, z0 - 2, B("spruce_sign"), 0);
      P.be(x0 + 2, h + 5, z0 - 2, json{{"type", "sign"}, {"lines", {"SURVEY LANDER", "", "air: none", "fuel: frost"}}});
      return;
    }
    if (kind == "camp") {   // two tents, a crate, a beam pad set in the ground
      for (int t : {-6, 2}) for (int dz = -2; dz <= 2; dz++) {
        const int col[5] = {1, 2, 3, 2, 1};
        for (int i = 0; i < 5; i++) P.set(x0 + t + i, h + col[i], z0 + dz, B("wool"));
      }
      P.set(x0, h + 1, z0 + 4, B("sk_cargo_crate"), 3);
      P.be(x0, h + 1, z0 + 4, chestOf({{"copper_ingot", 6}, {"heliotite_shard", 2}, {"fuel_cell", 2}, {"beam_pad", 1}, {"bread", 4}, {"lore_survey_notes", 1}}));
      P.set(x0 + 2, h + 1, z0 + 4, B("beam_pad"));
      P.set(x0 - 2, h + 1, z0 + 4, B("spruce_sign"), 8);
      P.be(x0 - 2, h + 1, z0 + 4, json{{"type", "sign"}, {"lines", {"SURVEY CAMP", "", "air: thin", ""}}});
      return;
    }
    if (kind == "probe") {   // a survey probe come down on an island: its pod on its side, a window, its aerial bent, its locker
      if (isleTop(x0, z0) < 0) return;
      for (int dz = -2; dz <= 2; dz++) for (int dx = -3; dx <= 3; dx++) for (int y = h + 1; y <= h + 4; y++) {
        const bool shell = std::abs(dz) == 2 || std::abs(dx) == 3 || y == h + 1 || y == h + 4;
        const bool corner = (std::abs(dz) == 2 && std::abs(dx) == 3) || ((y == h + 1 || y == h + 4) && (std::abs(dz) == 2 || std::abs(dx) == 3));
        if (corner) continue;   // (its corners rounded off)
        P.set(x0 + dx, y, z0 + dz, shell ? (y == h + 3 && dz == -2 && std::abs(dx) <= 1 ? B("glass") : (dx + y) % 3 == 0 ? B("iron_block") : B("light_gray_concrete")) : AIR);
      }
      P.set(x0 + 3, h + 2, z0, AIR); P.set(x0 + 3, h + 3, z0, AIR);   // its hatch, burst open
      for (int k = 0; k < 4; k++) P.set(x0 - 2 + k / 2, h + 5 + k, z0 + 1, B("iron_bars"));   // the bent aerial
      P.set(x0 - 1, h + 9, z0 + 1, B("lightning_rod"));
      P.set(x0 - 2, h + 2, z0, B("sk_kit_locker"), 3);
      P.be(x0 - 2, h + 2, z0, chestOf({{"storm_glass", 2}, {"raw_cloudgold", 3}, {"storm_gas", 2}, {"fuel_cell", 2}, {"bread", 3}, {"lore_survey_notes", 1}}));
      P.set(x0 + 2, h + 2, z0 - 1, B("spruce_sign"), 4);
      P.be(x0 + 2, h + 2, z0 - 1, json{{"type", "sign"}, {"lines", {"SURVEY PROBE", "", "air: none", "storms: always"}}});
      return;
    }
    if (kind == "rig") {   // an abandoned drilling rig: a platform, a derrick, its pipe down into the rock
      for (int dz = -3; dz <= 3; dz++) for (int dx = -3; dx <= 3; dx++) { P.set(x0 + dx, h + 1, z0 + dz, B("polished_blackstone")); for (int y = h + 2; y <= h + 10; y++) P.set(x0 + dx, y, z0 + dz, AIR); }
      for (int sx : {-2, 2}) for (int sz : {-2, 2}) for (int y = h + 2; y <= h + 9; y++) P.set(x0 + sx, y, z0 + sz, B("iron_bars"));
      for (int dz = -2; dz <= 2; dz++) for (int dx = -2; dx <= 2; dx++) if (std::abs(dx) == 2 || std::abs(dz) == 2) P.set(x0 + dx, h + 10, z0 + dz, B("iron_block"));
      for (int y = h - 6; y <= h + 9; y++) P.set(x0, y, z0, B("chain"));
      P.set(x0 + 3, h + 2, z0 + 3, B("sk_cargo_crate"), 3);
      P.be(x0 + 3, h + 2, z0 + 3, chestOf({{"gas_cell", 3}, {"fire_opal", 1}, {"steel_ingot", 2}, {"fuel_cell", 3}}));
      return;
    }
    if (kind == "observatory") {   // the Silent Observatory: a white dome on a platform, its telescope, its keeper's chest
      const int Pf = h + 2, Rp = 12, Rd = 9;
      for (int dz = -Rp; dz <= Rp; dz++) for (int dx = -Rp; dx <= Rp; dx++) {
        const float r = std::hypot((float)dx, (float)dz);
        if (r > Rp + 0.5f) continue;
        const int hc = (int)std::floor(height(x0 + dx, z0 + dz));
        for (int y = std::min(hc, Pf) - 2; y < Pf; y++) P.set(x0 + dx, y, z0 + dz, B("basalt"));
        P.set(x0 + dx, Pf, z0 + dz, r > Rp - 1 ? B("polished_diorite") : (std::abs(dx) == 5 && std::abs(dz) == 5) ? B("sea_lantern") : B("smooth_quartz"));
        for (int y = Pf + 1; y <= Pf + Rd + 2; y++) {
          const float d = std::sqrt((float)(dx * dx + dz * dz + (y - Pf) * (y - Pf)));
          BlockId b = AIR;
          if (d >= Rd - 0.5f && d <= Rd + 0.5f) b = (y == Pf + 3 || y == Pf + 4) ? B("glass") : (std::abs(dx) <= 1 && dz < 0 && y > Pf + 5) ? B("glass") : B("smooth_quartz");
          P.set(x0 + dx, y, z0 + dz, b);
        }
      }
      for (int dx = -1; dx <= 1; dx++) for (int y = Pf + 1; y <= Pf + 3; y++) for (int dz = Rd - 1; dz <= Rd + 1; dz++) P.set(x0 + dx, y, z0 + dz, AIR);   // the door, south
      P.set(x0, Pf + 1, z0, B("iron_block")); P.set(x0, Pf + 2, z0, B("iron_block"));   // the telescope on its pier
      P.set(x0, Pf + 3, z0 - 1, B("iron_block")); P.set(x0, Pf + 4, z0 - 2, B("iron_block")); P.set(x0, Pf + 5, z0 - 3, B("iron_block")); P.set(x0, Pf + 6, z0 - 4, B("glass"));
      P.set(x0 - 4, Pf + 1, z0, B("chest"), 1);
      P.be(x0 - 4, Pf + 1, z0, chestOf({{"moonsilver_ingot", 3}, {"frost_chunk", 6}, {"emerald", 6}, {"lore_observatory", 1}}));
      P.set(x0 + 4, Pf + 1, z0, B("spruce_sign"), 12);
      P.be(x0 + 4, Pf + 1, z0, json{{"type", "sign"}, {"lines", {"THE SILENT", "OBSERVATORY", "", ""}}});
      return;
    }
  }

  // ---- a far world's landing ground (gen/far_life.h): of 64 spots round the middle, the flattest and most open, out of the
  // sea, off any arch, never down a crevasse: its slope over 3 blocks and the sky seen from it (the horizon's height all
  // round, out to 14 blocks); the plants and decor keep off it ----
  bool landingSpot(int& wx, int& wz) const override {
    if (!newLand || skyWorld()) return false;
    std::call_once(padOnce, [this] { findPad(); });
    wx = padX; wz = padZ;
    return true;
  }
  bool padNear(int x, int z) const {
    if (!newLand || skyWorld()) return false;
    std::call_once(padOnce, [this] { findPad(); });
    return std::abs(x - padX) <= 3 && std::abs(z - padZ) <= 3;
  }
  // the ground's slope (degrees, over 3 blocks) and how much of the sky it sees (0..1) at a spot; false: in the sea, on a
  // floating span
  bool padLook(int x, int z, double& slope, double& sky) const {
    ColumnSample s; sample(x, z, s);
    if (s.floatBottom >= 0) return false;
    if (fluid && s.height < fluidLevel + 1) return false;
    const double h0 = s.height;
    double dh = 0;
    for (int k = 0; k < 8; k++) {
      const double a = k * 0.785398;
      ColumnSample q; sample(x + (int)std::lround(std::cos(a) * 3), z + (int)std::lround(std::sin(a) * 3), q);
      dh = std::max(dh, std::fabs(q.height - h0));
    }
    slope = std::atan(dh / 3.0) * 57.29578;
    double seen = 0;
    for (int k = 0; k < 12; k++) {   // (the horizon's rise in each of 12 ways: what it hides of that slice of sky)
      const double a = k * 0.5235988;
      double el = 0;
      for (int r : {2, 4, 7, 10, 14}) {
        ColumnSample q; sample(x + (int)std::lround(std::cos(a) * r), z + (int)std::lround(std::sin(a) * r), q);
        el = std::max(el, std::atan2((double)q.height - h0 - 1.6, (double)r));
      }
      seen += 1 - std::sin(std::max(0.0, el));
    }
    sky = seen / 12;
    return true;
  }
  void findPad() const {
    // (a round world: out from the middle of an equator face, not a face's corner: world/cube_sphere.h)
    const int ox = sphere.chunks > 0 ? CubeSphere::faceX0(4) + sphere.side() / 2 : 0, oz = sphere.chunks > 0 ? sphere.side() / 2 : 0;
    double best = 1e18; int bx = ox, bz = oz; bool good = false;
    auto consider = [&](int x0, int z0) {
      const int x = x0 + ox, z = z0 + oz;
      double slope, sky;
      if (!padLook(x, z, slope, sky)) return;
      const double r = std::sqrt((double)x0 * x0 + (double)z0 * z0);
      const double score = slope + 120 * std::max(0.0, 0.85 - sky) + (slope >= 19 ? 200 : 0) + (sky < 0.62 ? 400 : 0) + 0.04 * r;
      if (score < best) { best = score; bx = x; bz = z; good = slope < 19 && sky >= 0.62; }
    };
    // a spiral out from the middle (the first spot the middle itself); on rough land, further out, then the best spots'
    // own ground searched close round for the flat of it
    for (int i = 0; i < 64; i++) { const double r = i == 0 ? 0 : 6 + 2.2 * i, a = i * 2.39996; consider((int)std::lround(std::cos(a) * r), (int)std::lround(std::sin(a) * r)); }
    for (int i = 64; i < 192 && !good; i++) { const double r = 6 + 2.2 * i, a = i * 2.39996; consider((int)std::lround(std::cos(a) * r), (int)std::lround(std::sin(a) * r)); }
    for (int pass = 0; pass < 3 && !good; pass++) {
      const int cx = bx - ox, cz = bz - oz;
      for (int dz = -6; dz <= 6; dz += 2) for (int dx = -6; dx <= 6; dx += 2) if (dx || dz) consider(cx + dx, cz + dz);
    }
    padX = bx; padZ = bz;
  }
  // ---- the places to find on a far world (gen/far_sites.h): any whose reach comes into this chunk, built as far as it does ----
  const json* siteSpec() const {
    if (!newLand || skyWorld()) return nullptr;
    auto it = C.land.find("sites");
    return it != C.land.end() && it->is_object() ? &*it : nullptr;
  }
  bool siteLand(int x, int z) const {   // (out of the sea, under no arch, not on a cliff)
    ColumnSample s; sample(x, z, s);
    if (s.floatBottom >= 0 || s.water >= 0 || s.height < 8 || s.height > 236) return false;
    int dh = 0;
    for (int k = 0; k < 8; k++) {
      const double a = k * 0.785398;
      ColumnSample q; sample(x + (int)std::lround(std::cos(a) * 5), z + (int)std::lround(std::sin(a) * 5), q);
      if (q.water >= 0) return false;
      dh = std::max(dh, std::abs(q.height - s.height));
    }
    return dh <= 4;
  }
  bool siteSeen(int x, int z) const {   // (from the landing ground: an eye over it to the mast's lamp, over the land between)
    ColumnSample a, b; sample(padX, padZ, a); sample(x, z, b);
    const double e = a.height + 2.6, t = b.height + 7.0, L = std::hypot((double)(x - padX), (double)(z - padZ));
    const int n = std::max(4, (int)(L / 3));
    for (int k = 1; k < n; k++) {
      const double f = (double)k / n;
      ColumnSample q; sample(padX + (int)std::lround((x - padX) * f), padZ + (int)std::lround((z - padZ) * f), q);
      if (q.height + 0.5 > e + (t - e) * f) return false;
    }
    return true;
  }
  // (each place's answers kept: every chunk round a site asks the same few places again)
  bool siteMemo(int x, int z, bool sight) const {
    const u64 k = ((u64)(u32)x << 32) | (u32)z;
    const u8 known = sight ? 4 : 1, yes = sight ? 8 : 2;
    { std::lock_guard<std::mutex> lk(siteMx); auto it = siteMemoMap.find(k); if (it != siteMemoMap.end() && (it->second & known)) return (it->second & yes) != 0; }
    const bool v = sight ? siteSeen(x, z) : siteLand(x, z);
    std::lock_guard<std::mutex> lk(siteMx);
    u8& m = siteMemoMap[k]; m |= known | (v ? yes : 0);
    return v;
  }
  void sitesIn(int x0, int z0, int x1, int z1, std::vector<FarSite>& out) const override {
    const json* S = siteSpec();
    if (!S) return;
    std::call_once(padOnce, [this] { findPad(); });
    const std::function<bool(int, int)> seen = [this](int x, int z) { return siteMemo(x, z, true); };
    farSitesIn(*S, padX, padZ, x0, z0, x1, z1, [this](int x, int z) { return siteMemo(x, z, false); }, out, &seen);
  }
  void sites(Chunk& c) const {
    const json* S = siteSpec();
    if (!S) return;
    const int bx = c.cx * 16, bz = c.cz * 16;
    std::vector<FarSite> v;
    sitesIn(bx - FAR_SITE_REACH, bz - FAR_SITE_REACH, bx + 15 + FAR_SITE_REACH, bz + 15 + FAR_SITE_REACH, v);
    if (v.empty()) return;
    Put P{c, bx, bz};
    SiteWriter W;
    W.put = [&](int x, int y, int z, BlockId id, u8 m) { P.set(x, y, z, id, m); };
    W.be = [&](int x, int y, int z, json e) { P.be(x, y, z, std::move(e)); };
    W.ground = [&](int x, int z) { ColumnSample q; sample(x, z, q); return (int)q.height; };
    W.get = [&](int x, int y, int z) -> BlockId { return P.in(x, z) && y >= 0 && y < 256 ? c.get(x - bx, y, z - bz) : AIR; };
    W.seed = (u64)(u32)seed;
    for (const FarSite& s : v) buildFarSite(s, *S, W);
  }

  // ---- the settlements (gen/settlements.h): any whose reach comes into this chunk, built as far as it does ----
  const json* settleSpec() const {
    if (!newLand || skyWorld()) return nullptr;
    auto it = C.land.find("settlements");
    return it != C.land.end() && it->is_object() && it->value("inhabited", false) ? &*it : nullptr;
  }
  // a settlement of radius r at (x, z): its land flat enough (within the table's flatness over its disc), out of any sea,
  // on no floating span, clear of the far sites and the boss's lair; F its ground (the land's mean there)
  bool settleLand(int x, int z, int r, int& F, int& rough) const {
    const u64 key = ((u64)(u32)x << 32) ^ ((u64)(u32)z) ^ ((u64)r << 58);
    { std::lock_guard<std::mutex> lk(siteMx); auto it = settleMemo.find(key); if (it != settleMemo.end()) { F = it->second.first; rough = it->second.second; return F != INT32_MIN; } }
    const int flat = settleTable().value("numbers", json::object()).value("flatness", 14);
    int lo = INT32_MAX, hi = INT32_MIN; double sum = 0; int n = 0; bool ok = true;
    const double rr0 = r * 0.8;   // (its buildings come to about there; the land eased beyond)
    for (double rr : {0.0, rr0 * 0.35, rr0 * 0.7, rr0}) for (int k = 0; k < (rr == 0 ? 1 : 12) && ok; k++) {
      const double a = k * 0.5235988;
      ColumnSample q; sample(x + (int)std::lround(std::cos(a) * rr), z + (int)std::lround(std::sin(a) * rr), q);
      if (q.floatBottom >= 0 || q.water >= 0 || q.height < 12 || q.height > 226) { ok = false; break; }
      lo = std::min(lo, (int)q.height); hi = std::max(hi, (int)q.height); sum += q.height; n++;
    }
    if (ok && hi - lo > flat) ok = false;
    int f = ok ? (int)std::lround(0.5 * (sum / std::max(1, n)) + 0.25 * (lo + hi)) : INT32_MIN;   // (between its mean and its middle: the least cut and fill)
    rough = ok ? hi - lo : 0;
    if (ok && fluid && f <= fluidLevel) ok = false;
    if (ok && C.land.contains("lair") && C.land["lair"].is_object()) {
      const json& K = C.land["lair"];
      if (std::hypot((double)(x - K.value("x", 0)), (double)(z - K.value("z", 0))) < r + K.value("r", 14) + 30) ok = false;
    }
    if (ok && siteSpec()) {
      std::vector<FarSite> v;
      sitesIn(x - r - 24, z - r - 24, x + r + 24, z + r + 24, v);
      for (const FarSite& fs : v) if (std::hypot((double)(fs.x - x), (double)(fs.z - z)) < r + 22) { ok = false; break; }
    }
    if (!ok) f = INT32_MIN;
    std::lock_guard<std::mutex> lk(siteMx);
    settleMemo[key] = {f, rough};
    F = f;
    return ok;
  }
  void settlesIn(int x0, int z0, int x1, int z1, std::vector<SettleSite>& out) const override {
    const json* S = settleSpec();
    if (!S) return;
    std::call_once(padOnce, [this] { findPad(); });
    settleSitesIn(*S, padX, padZ, x0, z0, x1, z1, [this](int x, int z, int r, int& F, int& rough) { return settleLand(x, z, r, F, rough); }, out);
  }
  void settlements(Chunk& c, double (*top)[16]) const {
    const json* S = settleSpec();
    if (!S) return;
    const int bx = c.cx * 16, bz = c.cz * 16;
    std::vector<SettleSite> v;
    settlesIn(bx - SETTLE_REACH, bz - SETTLE_REACH, bx + 15 + SETTLE_REACH, bz + 15 + SETTLE_REACH, v);
    if (v.empty()) return;
    Put P{c, bx, bz};
    SettleWriter W;
    W.put = [&](int x, int y, int z, BlockId id, u8 m) { P.set(x, y, z, id, m); };
    W.be = [&](int x, int y, int z, json e) { P.be(x, y, z, std::move(e)); };
    W.ground = [&](int x, int z) { ColumnSample q; sample(x, z, q); return (int)q.height; };
    W.get = [&](int x, int y, int z) -> BlockId { return P.in(x, z) && y >= 0 && y < 256 ? c.get(x - bx, y, z - bz) : AIR; };
    W.groundBlock = [&](int x, int z, int depth) -> BlockId { const std::vector<Layer>& gl = grid ? groundAt(x, z, (int)std::floor(height(x, z))) : surface; return gl.empty() ? (rock.empty() ? AIR : rock[0].id) : layered(gl, depth); };
    W.bx = bx; W.bz = bz; W.fluid = fluid; W.fluidLevel = fluidLevel;
    for (const SettleSite& s : v) if (auto plan = settlePlan(s)) buildSettlement(*plan, W, top);
  }

  // ---- a boss's lair (gen/far_life.h): a ring of its world's spires and old bones round where it sleeps ----
  void lair(Chunk& c) const {
    const json& L = C.land;
    if (!L.contains("lair") || !L["lair"].is_object()) return;
    const json& K = L["lair"];
    const int x0 = K.value("x", 0), z0 = K.value("z", 0), r = std::max(6, K.value("r", 14));
    const int bx = c.cx * 16, bz = c.cz * 16;
    if (x0 + r + 2 < bx || x0 - r - 2 > bx + 15 || z0 + r + 2 < bz || z0 - r - 2 > bz + 15) return;
    const Registry& R = reg();
    const BlockId spire = R.blockId(K.value("spire", std::string())), bone = R.blockId(K.value("bone", std::string())), ribs = R.blockId(K.value("ribs", std::string()));
    auto topAt = [&](int lx, int lz) { for (int y = 250; y > 3; y--) { const BlockId b = c.get(lx, y, lz); if (b && R.tSolid[b] && !R.tOrganic[b] && !R.tLiquid[b]) return y; if (b && R.tLiquid[b]) return -1; } return -1; };
    auto stack = [&](BlockId id, int x, int z, int h) {
      const int lx = x - bx, lz = z - bz;
      if (!id || lx < 0 || lx > 15 || lz < 0 || lz > 15) return;
      const int y = topAt(lx, lz);
      if (y < 0) return;
      for (int k = 0; k < h; k++) { if (c.get(lx, y + 1 + k, lz) != AIR && !R.tOrganic[c.get(lx, y + 1 + k, lz)]) return; }
      for (int k = 0; k < h; k++) c.set(lx, y + 1 + k, lz, id, h > 1 ? (u8)(((h - 1) << 4) | k) : (u8)0);
    };
    const int n = 9;
    for (int i = 0; i < n; i++) {
      const double a = 6.2831853 * i / n + hashFloat(seed, x0, z0, 0x1A1 + i) * 0.3;
      const int x = x0 + (int)std::lround(std::cos(a) * r), z = z0 + (int)std::lround(std::sin(a) * r);
      stack(spire, x, z, 3 + (int)(hashFloat(seed, x, z, 0x1A2) * 4));
    }
    for (int i = 0; i < 6; i++) {   // (what it has eaten)
      const double a = hashFloat(seed, x0 + i, z0, 0x1A3) * 6.2831853, d = 2 + hashFloat(seed, x0, z0 + i, 0x1A4) * (r - 4);
      stack(i % 2 ? bone : ribs, x0 + (int)std::lround(std::cos(a) * d), z0 + (int)std::lround(std::sin(a) * d), 1);
    }
  }

  void sample(int wx, int wz, ColumnSample& s) const override {
    s = ColumnSample();
    if (skyWorld()) {   // (an island floats: its mass from its bottom to its top; else the deck)
      int bottom = -1; const int t = isleTop(wx, wz, &bottom), dk = deck ? deckAt(wx, wz) : -1;
      if (t > dk) { s.height = (i16)t; s.floatBottom = (i16)std::max(bottom, 0); s.top = surface.empty() ? rock[0].id : surface[0].id; s.under = rock[0].id; }
      else { s.height = (i16)dk; s.top = s.under = deck; }
      return;
    }
    double into = -1;
    s.height = (i16)std::floor(height(wx, wz, &into));
    if (newLand) {   // (a rolled world: its band's ground; the highest span over it, floating or not; its grass's tint)
      int band = 1;
      const std::vector<Layer>& top = grid ? groundAt(wx, wz, s.height, &band) : surface;
      s.top = top.empty() ? rock[0].id : top[0].id; s.under = layered(top, top.empty() ? 1 : top[0].depth);
      ColumnSpans sp;
      if (land.has3D() && land.spans(wx, wz, s.height, sp)) {
        for (const LandSpan& a : sp.add) if (a.y1 > s.height) { if (a.floating) s.floatBottom = (i16)std::max(0, a.y0); s.height = (i16)std::min(250, a.y1); }
        for (const LandSpan& k : sp.cut) if (k.y0 <= s.height && k.y1 >= s.height && s.floatBottom < 0) s.height = (i16)std::max(3, k.y0 - 1);
      }
      if (fluid && s.height < fluidLevel) { s.water = (i16)fluidLevel; s.fluid = fluid; }
      if (tintT >= 0) { s.temp = (u8)tintT; s.humid = (u8)tintH; }
      return;
    }
    const bool cap = capAt(wz);
    BlockId top = surface.empty() ? rock[0].id : surface[0].id;
    for (const Patch& p : patches) { const double v = n2.noise2(wx / p.scale + 77.3, wz / p.scale - 41.9); if (v >= p.min || v <= p.max) { top = p.id; break; } }
    if (iceBlock && into > iceDepth) top = iceBlock;
    if (cap) top = capTop;
    s.top = top; s.under = cap ? capUnder : rock[0].id;
    if (fluid && s.height < fluidLevel) { s.water = (i16)fluidLevel; s.fluid = fluid; }
  }
  int spawnHeight(int wx, int wz) const override {
    if (newLand) {   // (on the top of whatever's there: an arch, a lump, the floor of a hollow)
      ColumnSample s; sample(wx, wz, s);
      return std::max((int)s.height, fluid ? fluidLevel : 0) + 1;
    }
    return std::max((int)std::floor(height(wx, wz)), fluid ? fluidLevel : 0) + 1;
  }

private:
  const BodyCard C;   // (its own copy: a card handed in whole, for a sheet or a test, lives as long as the generator)
  i32 seed;
  SimplexNoise n1, n2, n3;
  TerrainLayers land;
  bool newLand = false;   // a rolled world's land (its "layers"): its 3D spans, the sea filling every hollow under it
  bool grid = false; std::vector<double> tempBands; double gLake = -1, gHills = 999, gMountains = 999;
  std::vector<Layer> ground[4][7];   // by height band (lake, plains, hills, mountains) and warmth band
  double climT = 15, poleDrop = -60, altDrop = 0.5, wander = 7, wanderWidth = 900; int climSea = 120;
  int tintT = -1, tintH = -1;
  bool tunnels = false; double tScale = 110, tWidth = 0.07; int tFrom = 14, tUnder = 10;
  bool caps = false; int capFrom = 2048, capDepth = 10; BlockId capTop = 0, capUnder = 0, crude = 0; double capCrude = 0;
  BlockId fluid = 0; int fluidLevel = -1;
  std::vector<Layer> surface, rock; std::vector<BlockId> rockIds;
  std::vector<Patch> patches;
  BlockId iceBlock = 0; double iceDepth = 0.7;
  bool caves = false; double vScale = 32, vThr = 0.65; int vFrom = 6, vUnder = 10, vLava = -1;
  std::vector<Ore> ores;
  BlockId bedrock = 0, lava = 0;
  BlockId deck = 0; double deckLevel = 92, deckAmp = 5, deckScale = 80;
  bool islands = false; int iCell = 72; double iChance = 0.8, iRMin = 9, iRMax = 24, iYMin = 108, iYMax = 168, iDepth = 1;
  std::vector<Flora> flora, decor, basics;
  mutable std::mutex siteMx; mutable std::unordered_map<u64, u8> siteMemoMap;   // (sitesIn's answers by place)
  mutable std::unordered_map<u64, std::pair<int, int>> settleMemo;   // (settleLand's answers by place and size: its ground (or INT32_MIN), its roughness)
  mutable std::once_flag padOnce; mutable int padX = 0, padZ = 0;   // (the landing ground: found once, the first time asked)
  static Flora floraOf(BlockId id, const json& f) {
    const std::string on = f.value("on", std::string("surface"));
    Flora F{id, on == "ground" ? 1 : on == "cave" ? 2 : on == "crater" ? 3 : on == "under" ? 4 : on == "seabed" ? 5 : 0, f.value("per", 1.0), f.value("below", 999), std::max(1, f.value("cluster", 1))};
    if (f.contains("stack") && f["stack"].is_array() && f["stack"].size() == 2) { F.stackMin = std::max(1, f["stack"][0].get<int>()); F.stackMax = std::clamp(f["stack"][1].get<int>(), F.stackMin, 8); }
    if (f.contains("patch") && f["patch"].is_array() && f["patch"].size() == 2) { F.patchScale = f["patch"][0].get<double>(); F.patchMin = f["patch"][1].get<double>(); }
    F.above = f.value("above", 0); F.noCrater = f.value("noCrater", false);
    return F;
  }
};

}  // namespace

void registerPlanetWorldGen() {
  WorldGen::registerType("planet", [](int d, const WorldGenOptions& o) -> std::unique_ptr<DimGenerator> {
    const BodyCard* card = o.extra.is_object() ? bodyCard(o.extra.value("body", std::string())) : nullptr;
    if (d == DIM_OVERWORLD && card) return std::make_unique<PlanetGen>(*card, o.seed);
    if (d == DIM_OVERWORLD && o.extra.is_object() && o.extra.contains("card") && o.extra["card"].is_object())   // (a card handed in whole: tests, sheets)
      return std::make_unique<PlanetGen>(cardFromJson(o.extra.value("body", std::string("custom")), o.extra["card"]), o.seed);
    return std::make_unique<VoidGen>();
  });
}

} // namespace dq
