// render/land_materials.cpp — the land shader's table of ground pictures (render/land_materials.h)
#include "render/land_materials.h"
#include "render/gl.h"
#include "world/shapes.h"
#include "assets/tileset.h"
#include <vector>

namespace dq {

namespace {
const TileSet* g_tiles = nullptr;
std::vector<signed char> g_framed;   // per picture: -1 not looked at yet, 0 open, 1 framed by a darker edge
// how much darker its outer ring is than its middle (luminance 0..255); framed past 5 (the Base pack's stone 8, deepslate
// 16, dark prismarine 13; its dirt, clay, sand and mud 1 or less: they meet seamlessly as they are)
bool framed(int layer) {
  if (!g_tiles || layer <= 0 || layer >= g_tiles->count) return false;
  if ((int)g_framed.size() < g_tiles->count) g_framed.assign((size_t)g_tiles->count, -1);
  signed char& f = g_framed[(size_t)layer];
  if (f < 0) {
    const int S = g_tiles->size; const u8* px = g_tiles->tile(layer);
    double ring = 0, mid = 0; int nr = 0, nm = 0;
    for (int y = 0; y < S; y++) for (int x = 0; x < S; x++) {
      const u8* c = px + ((size_t)y * S + x) * 4;
      const double l = 0.299 * c[0] + 0.587 * c[1] + 0.114 * c[2];
      if (x < 1 || y < 1 || x >= S - 1 || y >= S - 1) { ring += l; nr++; } else if (x >= 2 && y >= 2 && x < S - 2 && y < S - 2) { mid += l; nm++; }
    }
    f = (nr && nm && mid / nm - ring / nr > 5.0) ? 1 : 0;
  }
  return f == 1;
}
}  // namespace

void setLandTiles(const TileSet* ts) { g_tiles = ts; g_framed.clear(); }

LandMaterial landMaterialOf(BlockId id) {
  const BlockDef& b = reg().block(id);
  LandMaterial m;
  m.top = b.faces[2];    // +y
  m.side = b.faces[3];   // -y: the ground under the top (grass: dirt)
  m.tint = traits(id).tint;
  if (b.has("landTurn")) m.flags |= 1;   // (a far world's ground: its picture turned cell by cell, so its pattern never lines up in rows)
  if (framed(m.top) || framed(m.side)) m.flags |= 2;   // (its edges blended: no grid on the land, land.glsl)
  return m;
}

void bindLandMaterials(Shader& s, int unit, bool rebuild) {
  static GLuint tex = 0;
  if (rebuild && tex && !gfx.gone) { glDeleteTextures(1, &tex); tex = 0; }
  if (!tex) {
    std::vector<u16> px((size_t)MAX_BLOCKS * 4, 0);
    const Registry& R = reg();
    for (const BlockDef& b : R.blocks) if (b.id < MAX_BLOCKS) {
      const LandMaterial m = landMaterialOf(b.id);
      u16* p = &px[(size_t)b.id * 4];
      p[0] = m.top; p[1] = m.side; p[2] = m.tint; p[3] = m.flags;
    }
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16UI, 64, MAX_BLOCKS / 64, 0, GL_RGBA_INTEGER, GL_UNSIGNED_SHORT, px.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  }
  glActiveTexture(GL_TEXTURE0 + unit); glBindTexture(GL_TEXTURE_2D, tex);
  glActiveTexture(GL_TEXTURE0);
  s.set("uLandMats", unit);
}

} // namespace dq
