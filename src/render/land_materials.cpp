// render/land_materials.cpp — the land shader's table of ground pictures (render/land_materials.h)
#include "render/land_materials.h"
#include "render/gl.h"
#include "world/shapes.h"
#include <vector>

namespace dq {

LandMaterial landMaterialOf(BlockId id) {
  const BlockDef& b = reg().block(id);
  LandMaterial m;
  m.top = b.faces[2];    // +y
  m.side = b.faces[3];   // -y: the ground under the top (grass: dirt)
  m.tint = traits(id).tint;
  if (b.has("landTurn")) m.flags |= 1;   // (a far world's ground: its picture turned cell by cell, so its pattern never lines up in rows)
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
