// gen/sphere_gen.cpp — a round planet's land (world type "round": world/cube_sphere.h). Every column samples its noise at
// its own point on the sphere (3D noise on the planet's surface direction), so the land runs on unbroken over the cube's
// seams. Its shells: the Overworld's crust (grass, dirt, stone, seas at the datum, sand at their shores), the Nether's
// mantle (netherrack, lava seas in its caves), the End's core (end stone); caves through all three. Smooth land in a
// Smooth world (the land's top as its field, gen/land_density.h).
// Milestone 1 of docs/superpowers/plans/2026-12-04-round-planets-m1.md: the shape; the biomes, features and ores by layer
// come in milestone 3.
#include "gen/generator.h"
#include "gen/gendefs.h"
#include "gen/sphere_gen.h"
#include "gen/space_bodies.h"
#include "world/chunk.h"
#include "world/cube_sphere.h"
#include "world/dims.h"
#include "core/registry.h"
#include "common/noise.h"
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <array>

namespace dq {

CubeSphere roundPlanetLayout(u32 seed) {
  const int datum = dimBase(DIM_OVERWORLD) + SEA_LEVEL;
  double r = planetRadiusFor((unsigned long long)seed * 2654435761ull + 17, false);
  if (const char* e = std::getenv("DQ_PLANET_RADIUS")) r = std::atof(e);   // (tests: a small one, its curve plain)
  // (the column's floor, the End's core, must stay well out from the centre: a face's cells there no smaller than a fifth)
  r = std::max(r, datum * 1.25);
  return cubeSphereFor(r, datum);
}

CubeSphere roundBodyLayout(const BodyCard& b) {
  unsigned long long h = 1469598103934665603ull; for (char c : b.key) h = (h ^ (u8)c) * 1099511628211ull;
  const bool moon = !b.parent.empty() || b.key == "moon" || b.kind == "moon";
  const int datum = dimBase(DIM_OVERWORLD) + SEA_LEVEL;
  return cubeSphereFor(std::max(planetRadiusFor(h, moon), datum * 1.25), datum);
}

namespace {

class SphereGen : public DimGenerator {
public:
  SphereGen(u32 seed, bool smooth) : seed(seed), smooth(smooth), n1(seed ^ 0x51A7u), n2(seed ^ 0x2B9Eu), n3(seed ^ 0x77C1u), S(roundPlanetLayout(seed)) {
    const Registry& R = reg();
    grass = R.blockId("grass"); dirt = R.blockId("dirt"); stone = R.blockId("stone"); sand = R.blockId("sand");
    water = R.blockId("water"); lava = R.blockId("lava"); bedrock = R.blockId("bedrock"); gravel = R.blockId("gravel");
    netherrack = R.blockId("netherrack"); endStone = R.blockId("end_stone"); snow = R.blockId("snow_block");
    deep = R.blockId("deepslate"); if (!deep) deep = stone;
  }
  // the land's height over the datum at a direction (blocks): continents, hills, mountains (fbm on the sphere's surface)
  double elevation(const glm::dvec3& d) const {
    const glm::dvec3 p = d * S.radius;
    const double cont = fbm(n1, p / 900.0, 4) * 46;            // continents and ocean basins
    const double hills = fbm(n2, p / 140.0, 4) * 14;
    double mtn = 1 - std::fabs(n3.noise3(p.x / 420.0, p.y / 420.0, p.z / 420.0));   // ridges
    mtn = std::max(0.0, mtn - 0.55) * 2.2; mtn *= mtn * std::max(0.0, cont / 46 + 0.2) * 70;
    return cont + hills + mtn + 4;
  }
  static double fbm(const SimplexNoise& n, glm::dvec3 p, int oct) {
    double s = 0, a = 1, w = 0;
    for (int o = 0; o < oct; o++) { s += a * n.noise3(p.x, p.y, p.z); w += a; a *= 0.5; p *= 2.03; }
    return s / w;
  }
  bool cave(const glm::dvec3& p, int depth) const {
    if (depth < 6) return false;
    const double a = n1.noise3(p.x / 38.0, p.y / 26.0, p.z / 38.0), b = n2.noise3(p.x / 38.0 + 31.7, p.y / 26.0 - 9.1, p.z / 38.0 + 4.3);
    return a * a + b * b < 0.018;   // winding tunnels where both are near nothing
  }

  void generate(Chunk& c) override {
    const int f = CubeSphere::faceOfX(c.cx * 16);
    if (f < 0 || f >= SPHERE_FACES) return;
    const int i0 = c.cx * 16 - CubeSphere::faceX0(f), j0 = c.cz * 16, Sd = S.side();
    if (i0 < 0 || i0 >= Sd || j0 < 0 || j0 >= Sd) return;   // (past a face: never asked for, the world reads the next face)
    const int base = dimBase(c.dim), land = landOf(c.dim);
    const int bottomY = 0;   // (the lowest band's floor: bedrock)
    double HF[16][16];
    for (int lz = 0; lz < 16; lz++) for (int lx = 0; lx < 16; lx++) {
      const double i = i0 + lx + 0.5, j = j0 + lz + 0.5;
      const glm::dvec3 d = CubeSphere::dirOf(f, S.abOf(i), S.abOf(j));
      const double e = elevation(d);
      const int top = S.datumY + (int)std::floor(e);   // (global y of the land's top)
      HF[lz][lx] = S.datumY + e - base;
      const double lat = std::fabs(d.y);
      for (int ly = 0; ly < DIM_H; ly++) {
        const int y = base + ly;
        const glm::dvec3 p = d * (S.radius + (y - S.datumY));
        BlockId b = AIR;
        if (y <= bottomY + 1) b = bedrock;
        else if (y <= top) {
          const int depth = top - y;
          if (cave(p, depth)) b = land == DIM_NETHER && y < dimBase(DIM_NETHER) + 40 ? lava : AIR;
          else if (land == DIM_OVERWORLD) {
            if (depth == 0) b = top < S.datumY + 2 ? sand : (lat > 0.9 || e > 70) ? snow : grass;
            else if (depth < 4) b = top < S.datumY + 2 ? sand : dirt;
            else b = y < dimBase(DIM_OVERWORLD) + 24 ? deep : stone;
          } else if (land == DIM_NETHER) b = netherrack;
          else if (land == DIM_END) b = endStone;
          else b = stone;
        } else if (y <= S.datumY && land == DIM_OVERWORLD) b = water;   // the seas
        if (b) c.set(lx, ly, lz, b);
      }
    }
    storeLand(c, HF);
  }
  void storeLand(Chunk& c, const double (*HF)[16]) const {
    GenBuf& b = GenBuf::local();
    if (!b.landOn) return;
    for (int sy = 0; sy < SECS; sy++) if (const Section* s = c.secs[sy].get()) {
      std::memcpy(b.blocks + sy * 4096, s->blocks, sizeof(s->blocks));
      std::memcpy(b.meta + sy * 4096, s->meta, sizeof(s->meta));
    }
    std::array<float, 256> top;
    for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) top[z * 16 + x] = (float)HF[z][x];
    b.landField = [top](int x, int y, int z) -> float {
      const float f = (float)y - top[z * 16 + x];
      return std::fabs(f) < 2.5f ? f : std::numeric_limits<float>::quiet_NaN();
    };
    b.store(c);
  }
  void sample(int wx, int wz, ColumnSample& s) const override {
    s = ColumnSample();
    // (past a face's edge: its grid carried on round the sphere, as the far land is drawn: common.glsl planetBend)
    const int L = FACE_STRIDE * 16;
    int f = (int)std::floor((double)wx / L), i = wx - f * L;
    if (i >= S.side() + (L - S.side()) / 2) { f++; i -= L; }
    if (f < 0 || f >= SPHERE_FACES) { s.height = -1; return; }
    const glm::dvec3 d = CubeSphere::dirOf(f, S.abOf(i + 0.5), S.abOf(wz + 0.5));
    const double e = elevation(d);
    s.height = S.datumY - dimBase(DIM_OVERWORLD) + (int)std::floor(e);
    s.water = e < 0 ? SEA_LEVEL : -1;
    s.top = e < 2 ? sand : grass;
  }

  u32 seed; bool smooth;
  SimplexNoise n1, n2, n3;
  CubeSphere S;
  BlockId grass = 0, dirt = 0, stone = 0, sand = 0, water = 0, lava = 0, bedrock = 0, gravel = 0, netherrack = 0, endStone = 0, snow = 0, deep = 0;
};

}  // namespace

void registerSphereWorldGen() {
  WorldGen::registerType("sphere_test", [](int d, const WorldGenOptions& o) -> std::unique_ptr<DimGenerator> {
    return std::make_unique<SphereGen>((u32)o.seed, o.smooth);
  });
}

}  // namespace dq
