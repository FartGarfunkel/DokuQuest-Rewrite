// gen/ship_realm.cpp — the ship you start aboard (space, stage 2; world type "ship", the side realm REALM_SHIP): open space
// all round, and in it the starter ship, built where the realm's chunks are made (like a structure: what you change in it
// is saved as any land you change): the world's design (gen/ship_designs.cpp; the level picks it, sim/level.cpp), some of
// its lights out and its engines cold (sim/ship.cpp: what's broken, and the beam down).
#include "gen/dimgens.h"
#include "gen/ship_realm.h"
#include "core/registry.h"
#include "world/chunk.h"

namespace dq {

namespace {

class ShipRealmGen : public DimGenerator {
public:
  explicit ShipRealmGen(std::string design) : B(shipBuilt(design)), L(shipLayout(design)) {}
  const ShipBuilt& B;
  const ShipLayout& L;
  void generate(Chunk& c) override {
    const int bx = c.cx * 16, bz = c.cz * 16;
    if (bx > L.hi.x || bx + 15 < L.lo.x || bz > L.hi.z || bz + 15 < L.lo.z) return;
    for (auto& [k, cell] : B.cells) {
      auto [x, y, z] = k;
      if (x < bx || x > bx + 15 || z < bz || z > bz + 15) continue;
      c.set(x - bx, y, z - bz, cell.id, cell.meta);
    }
    for (auto& [k, e] : B.entities) {
      auto [x, y, z] = k;
      if (x < bx || x > bx + 15 || z < bz || z > bz + 15) continue;
      c.blockEntities[colIdx(x - bx, y, z - bz)] = e;
    }
    for (auto& [k, r] : B.placed) {   // (the fittings set flush on the rooms' real walls: gen/ship_designs.cpp)
      auto [x, y, z] = k;
      if (x < bx || x > bx + 15 || z < bz || z > bz + 15 || r.empty()) continue;
      c.placeRecs[(u16)colIdx(x - bx, y, z - bz)] = r;
    }
  }
  void sample(int wx, int wz, ColumnSample& s) const override {
    s = ColumnSample();
    s.height = (wx >= L.lo.x && wx <= L.hi.x && wz >= L.lo.z && wz <= L.hi.z) ? (i16)(L.hi.y) : (i16)-1;
  }
  int spawnHeight(int, int) const override { return SHIP_DECK_Y; }
};

}  // namespace

void registerShipWorldGen() {
  WorldGen::registerType("ship", [](int d, const WorldGenOptions& o) -> std::unique_ptr<DimGenerator> {
    if (d == DIM_OVERWORLD) return std::make_unique<ShipRealmGen>(o.extra.is_object() ? o.extra.value("shipDesign", std::string("scout")) : std::string("scout"));
    return std::make_unique<VoidGen>();
  });
}

} // namespace dq
