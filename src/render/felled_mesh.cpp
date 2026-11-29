// render/felled_mesh.cpp — see felled_mesh.h
#include "render/felled_mesh.h"
#include "core/registry.h"
#include "sim/dyntree.h"
#include "world/land.h"
#include "world/shapes.h"
#include <algorithm>
#include <cstring>
#include <map>
#include <memory>
#include <tuple>

namespace dq {

namespace {
int fdiv16(int a) { return a >= 0 ? a / 16 : -((-a + 15) / 16); }
bool isWood(BlockId b) { if (!b) return false; const BlockTraits& t = traits(b); return t.branch || t.logLike; }
}  // namespace

std::vector<FelledCell> felledCells(const json& blocks, ivec3 stump) {
  std::vector<FelledCell> out;
  if (!blocks.is_array()) return out;
  const Registry& R = reg();
  out.reserve(blocks.size());
  for (auto& b : blocks) {
    if (!b.is_array() || b.size() < 4 || !b[0].is_number() || !b[1].is_number() || !b[2].is_number() || !b[3].is_string()) continue;
    const BlockId id = R.blockId(b[3].get<std::string>());
    if (!id) continue;
    const int radius = b.size() >= 5 && b[4].is_number_integer() ? b[4].get<int>() : 0;
    // its meta as it stood; an older record has only a branch's thickness
    const u8 meta = b.size() >= 6 && b[5].is_number_integer() ? (u8)b[5].get<int>() : radius > 0 && traits(id).branch ? branchMeta(radius) : (u8)0;
    out.push_back({stump + ivec3(b[0].get<int>(), b[1].get<int>(), b[2].get<int>()), id, meta});
  }
  return out;
}

void felledMeshInputs(const std::vector<FelledCell>& cells, const World* w, const std::function<void(ivec3, const MeshInput&)>& fn) {
  constexpr int N = MeshInput::N;
  const Registry& R = reg();
  std::map<std::tuple<int, int, int>, bool> groups;   // the sections it stood in
  for (const FelledCell& c : cells) if (inWorldY(c.p.y)) groups[{fdiv16(c.p.x), c.p.y >> 4, fdiv16(c.p.z)}] = true;
  auto in = std::make_unique<MeshInput>();
  for (auto& [gk, _] : groups) {
    const ivec3 corner(std::get<0>(gk) * 16, std::get<1>(gk) * 16, std::get<2>(gk) * 16);
    in->dim = dimOfY(corner.y); in->cx = std::get<0>(gk); in->cz = std::get<2>(gk); in->sy = (corner.y & 255) >> 4;
    in->smooth = false; in->empty = true;
    in->recs.clear(); in->potPlants.clear(); in->parts.clear(); in->feet.clear();
    std::memset(in->ids, 0, sizeof in->ids); std::memset(in->meta, 0, sizeof in->meta); std::memset(in->carve, 0, sizeof in->carve);
    std::memset(in->coat, 0, sizeof in->coat); std::memset(in->dens, LAND_OPEN, sizeof in->dens);
    std::memset(in->light, 0xF0, sizeof in->light); std::memset(in->climate, 128, sizeof in->climate);
    for (auto& r : in->rgb) r = fullSunRgb();
    if (w) for (int oz = -1; oz <= 16; oz++) for (int ox = -1; ox <= 16; ox++) {   // the light and the climate where it stood
      const int wx = corner.x + ox, wz = corner.z + oz;
      const Chunk* ch[DIM_COUNT] = {}; bool got[DIM_COUNT] = {};
      for (int y = MeshInput::Y0; y <= 16; y++) {
        const int gy = corner.y + y, i = MeshInput::idx(ox, y, oz);
        if (!inWorldY(gy)) { if (gy < 0) { in->light[i] = 0; in->rgb[i] = LightRgb{}; } continue; }
        const int d = dimOfY(gy);
        if (!got[d]) { ch[d] = w->chunk(d, wx >> 4, wz >> 4); got[d] = true; }
        if (!ch[d]) continue;
        in->light[i] = ch[d]->getLight(wx & 15, gy & 255, wz & 15); in->rgb[i] = ch[d]->getLightRgb(wx & 15, gy & 255, wz & 15);
        if (d == in->dim && y == 0) { const int ci = ((wz & 15) * 16 + (wx & 15)) * 2, ii = ((oz + 1) * N + (ox + 1)) * 2; in->climate[ii] = ch[d]->climate[ci]; in->climate[ii + 1] = ch[d]->climate[ci + 1]; }
      }
    }
    for (const FelledCell& c : cells) {   // (with the cells round the section too: wood joins across its sides)
      const ivec3 l = c.p - corner;
      if (l.x < -1 || l.x > 16 || l.z < -1 || l.z > 16 || l.y < MeshInput::Y0 || l.y > 16) continue;
      const int i = MeshInput::idx(l.x, l.y, l.z);
      in->ids[i] = c.id; in->meta[i] = c.meta;
      if (l.x >= 0 && l.x < 16 && l.y >= 0 && l.y < 16 && l.z >= 0 && l.z < 16) in->empty = false;
    }
    if (in->empty) continue;
    // a growing tree's wood with none of its own under it, where it stood on the ground or on the wood left standing: its foot
    if (w) for (const FelledCell& c : cells) {
      const ivec3 l = c.p - corner;
      if (l.x < 0 || l.x > 15 || l.y < 0 || l.y > 15 || l.z < 0 || l.z > 15) continue;
      if (!traits(c.id).branch || !(c.meta & DYN_BRANCH) || isWood(in->ids[MeshInput::idx(l.x, l.y - 1, l.z)])) continue;
      const BlockId dn = w->getBlock(c.p.x, c.p.y - 1, c.p.z);
      const i8 dd = w->smooth ? w->getDens(c.p.x, c.p.y - 1, c.p.z) : LAND_OPEN, dh = w->smooth ? w->getDens(c.p.x, c.p.y, c.p.z) : LAND_OPEN;
      if (w->smooth && landInside(dd) && !landInside(dh)) {   // on a Smooth world's land: down to its surface (as tree_mesh.cpp's foot)
        const float fa = std::clamp(landDecode(dd), -1.f, 1.f), fb = std::clamp(landDecode(dh > 0 ? dh : (i8)1), -1.f, 1.f);
        in->feet.push_back({MeshInput::idx(l.x, l.y, l.z), 0.5f - fa / (fa - fb) + 1.f / 64});
      } else if (isWood(dn) || (dn && R.tSolid[dn] && !R.tLeaves[dn] && !R.tLiquid[dn])) in->feet.push_back({MeshInput::idx(l.x, l.y, l.z), 0.f});
    }
    fn(corner, *in);
  }
}

} // namespace dq
