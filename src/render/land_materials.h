// render/land_materials.h — what a Smooth world's land shader paints each ground block with (land.glsl): its picture on
// the flats (the block's top), on slopes and cliffs (its underside: grass shows its dirt, snow its soil), and whether its
// picture takes the climate's tint. One texel per block id, RGBA16UI in a 64 x 64 texture (GLES 3 friendly).
#pragma once
#include "common/common.h"
#include "core/registry.h"

namespace dq {

struct LandMaterial { u16 top = 0, side = 0, tint = 0, flags = 0; };
LandMaterial landMaterialOf(BlockId id);
// the pictures the table reads (set as the atlas is (re)made): a picture framed by a darker edge (a cut-stone look) is
// marked to blend its edges (flag 2): on a Smooth land one picture a block, its frame would draw the land as a grid
void setLandTiles(const struct TileSet* ts);
// (re)make the table's texture when the blocks' pictures change; bind it on texture unit `unit` as uLandMats
void bindLandMaterials(class Shader& s, int unit, bool rebuild);

} // namespace dq
