// world/shapes_compat.cpp — the gameplay code's pixel-box view of the shared block shapes (world/shapes.cpp).
#include "world/shapes.h"
#include "world/carve_faces.h"
#include <algorithm>

namespace dq {

bool hasShapeBoxes(BlockId id);

bool worldBoxes(const World& w, int x, int y, int z, BlockId id, int purpose, std::vector<PixBox>& out) {
  out.clear();
  const bool placed = !(purpose & SHAPE_UNPLACED);
  purpose &= ~SHAPE_UNPLACED;
  u8 meta = w.getMeta(x, y, z);
  u8 carve = w.getCarve(x, y, z);
  if (carve && fullSolid(id)) {   // chisel geometry. A seat mark on a torch is not this.
    WorldShapeNb nb(w, x, y, z);
    static thread_local std::vector<ShapeBox> cboxes;
    if (!carveBoxes(cboxes, carve, nb)) return false;
    for (auto& b : cboxes) out.push_back({b.b[0], b.b[1], b.b[2], b.b[3], b.b[4], b.b[5]});
    if (purpose == ShapePurpose::Collide) {
      u8 coat = w.getCoat(x, y, z);
      if (coat & 0x0F) {
        float h = (coat & 0x10) ? 4.f : 2.f;
        for (int hx = 0; hx < 2; hx++) for (int hz = 0; hz < 2; hz++) {
          if (!(coat & colBit(hx, hz))) continue;
          int top = columnTopY(carve, hx, hz);
          if (top < 0) continue;
          if (top == 1 && reg().tSolid[w.getBlock(x, y + 1, z)]) continue;   // the cell above already holds the body
          float x0 = hx ? 8.f : 0.f, z0 = hz ? 8.f : 0.f, y0 = top ? 16.f : 8.f;
          out.push_back({x0, y0, z0, x0 + 8.f, y0 + h, z0 + 8.f});
        }
      }
    }
    return true;
  }
  WorldShapeNb nb(w, x, y, z);
  static thread_local std::vector<ShapeBox> boxes;
  if (!shapeBoxes(id, meta, nb, purpose, boxes)) return false;
  SeatShift sh = seatShiftOf(id, meta, carve, nb);
  float oy = 0, ox = 0, oz = 0;
  bool stretch = false;
  if (sh.micro) {
    ox = sh.x; oy = sh.y; oz = sh.z;
    stretch = sh.hang && sh.hy == 1;
  } else {
    int ix = 0, iy = 0, iz = 0;
    restShift(id, nb, ix, iy, iz);
    ox = (float)ix; oy = (float)iy; oz = (float)iz;
    if (reg().block(id).str("shape") == "chain" && fullSolid(w.getBlock(x, y + 1, z)) && carveFaceDepth(w.getCarve(x, y + 1, z), 0, -1, 0) == 8) stretch = true;
  }
  if (reg().tRender[id] == (u8)Render::Torch) {
    int m = meta & 7;
    const float back = torchSetBack((u8)m, nb);
    if (m && back > 0) {
      const float px = back * 16.f;
      const float sx = m == 1 ? -px : m == 2 ? px : 0, sz = m == 3 ? -px : m == 4 ? px : 0;
      if (sh.micro) { ox += sx; oz += sz; } else { ox = sx; oz = sz; }
    }
  }
  for (auto& b : boxes) {
    if (purpose == ShapePurpose::Collide && b.nocol) continue;
    float y1 = b.b[4];
    if (stretch && b.b[4] >= 15.5f) y1 += 8.f;   // the top link reaches an upper underside
    out.push_back({b.b[0] + ox, b.b[1] + oy, b.b[2] + oz, b.b[3] + ox, y1 + oy, b.b[5] + oz});
  }
  if (const PlaceRec* pr = placed ? w.placeRec(x, y, z) : nullptr) {
    placeRecApply(*pr, out);   // where it sits in its cell (world/placement.h)
    // what's bumped stays in its own cell across: a table turned a sixteenth of a turn has boxes round its turned top
    // reaching a few pixels into the cells beside it, met only once you were already in its own (walking along one you
    // caught on it, were shoved and shook: the owner's "glitchy" tables and benches)
    if (purpose == ShapePurpose::Collide && (pr->yaw || pr->dx || pr->dz)) {
      for (PixBox& b : out) { b.x0 = std::clamp(b.x0, 0.f, 16.f); b.x1 = std::clamp(b.x1, 0.f, 16.f); b.z0 = std::clamp(b.z0, 0.f, 16.f); b.z1 = std::clamp(b.z1, 0.f, 16.f); }
      out.erase(std::remove_if(out.begin(), out.end(), [](const PixBox& b) { return b.x1 - b.x0 < 0.05f || b.z1 - b.z0 < 0.05f; }), out.end());
    }
  }
  return true;
}
bool hasShapeBoxes(BlockId id) { float sb[6]; return reg().tShape[id] || !reg().block(id).str("shape").empty() || stationBounds(id, 0, sb) || hasPlacedShapes(id); }
float liquidHeight(BlockId id, u8 meta, BlockId above) {
  if (above == id) return 1;
  if (reg().tPortal[id]) return 1;
  int lvl = meta & 7;
  if (meta & 8) return 0.9f;
  return std::max(0.12f, 0.875f - lvl * 0.105f);
}
bool waterAt(const World& w, int x, int y, int z) {
  BlockId id = w.getBlock(x, y, z);
  if (reg().tLiquid[id] == 1) return true;
  if (!(w.getMeta(x, y, z) & WLOG)) return false;
  return reg().tWlog[id] || (reg().tOpaque[id] && w.getCarve(x, y, z));
}

} // namespace dq
