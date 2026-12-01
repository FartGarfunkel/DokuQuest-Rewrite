// render/creature_models.h — creature bodies as voxel models (chunky voxel look). Every rig part
// (data/models.json) becomes a voxel box, 32 voxels to the block; its surface voxels take the part's face
// pictures — the original's code-painted tiles, or the resource pack's entity skin cut up box by box like
// render/packmobs.js — see-through pixels are carved out (a visual hull of the six pictures, so skeleton ribs
// and lion manes stay open), faces are recessed a voxel where their picture is dark (eyes, nostrils) and
// bigger boxes get their edges rounded. Built once per model (and pack), on the GL thread on first use.
// In the low-poly look (charLook() 1) a creature whose species is shaped (assets/creature_lowpoly.h: the farm animals so
// far) is built low-poly instead, part for part from the same pictures; its unshaped parts (a look's trappings) and
// every other creature keep these voxel models.
#pragma once
#include "assets/voxel.h"
#include "sim/creature_rig.h"

namespace dq {

struct CreaturePartMesh {
  VoxelMeshGL gl;
  mat4 local{1};           // grid units -> part space (the box min..max)
  vec3 lo{0}, size{0};     // that box in part space (blocks)
  bool hidden = false;     // put away while the resource pack is on (packmobs.js `hide`) or nothing to draw
  // a baby's proportions in the low-poly look (assets/creature_lowpoly.h LowPolyCreature::baby): draw a baby with
  // babyLocal in place of local (its head bigger, its legs shorter); babyShape false: a baby is the grown model, smaller
  mat4 babyLocal{1};
  bool babyShape = false;
  const mat4& localFor(bool baby) const { return baby && babyShape ? babyLocal : local; }
};
struct CreatureModelGL {
  std::string key, packSkin;   // packSkin: the pack picture used ("" = the original's tiles)
  std::vector<std::unique_ptr<CreaturePartMesh>> parts;   // same order as RigModel::parts
};
// The voxel model for a model key (MODEL_DEFS key: a creature type's model or variant). nullptr if unknown.
const CreatureModelGL* creatureModel(const std::string& key);
// The rig a creature model key is drawn on in a look (-1: the current one): its own body in the low-poly look where an
// imported body replaced it (sim/creature_rig.h ownRigModel), else its rig. creatureModel's parts follow this rig.
const RigModel* creatureDrawRig(const std::string& key, int look = -1);
void creatureModelsReset();   // the tiles or the resource pack changed
// The pictures a model's parts are drawn from, by the choice creatureModel makes (the resource pack's skin of this look,
// the model's own picture, else its tiles): per part (RigModel::parts order) six pictures of 32 x 32 voxel colours, faces
// +x -x top bottom back front, rows from the top; 0 = a clear texel, an empty picture = an open face. hidden = the parts
// put away while that skin is on. false: no such model. overlay: the pack skin's outer layer (a stray's rags) kept apart, per
// part, instead of laid over the part's own pictures (empty pictures: none)
bool creaturePartPics(const std::string& key, std::vector<std::array<std::vector<u32>, 6>>& out, std::vector<u8>& hidden, std::vector<std::array<std::vector<u32>, 6>>* overlay = nullptr);
// the same from a given tile set (no app needed: tests); the resource pack's skins are activePack()'s
struct TileSet;
bool creaturePartPicsFrom(const TileSet& ts, const std::string& key, std::vector<std::array<std::vector<u32>, 6>>& out, std::vector<u8>& hidden, std::vector<std::array<std::vector<u32>, 6>>* overlay = nullptr);
// A free-standing voxel box from a tile (fauna, projectiles): size in voxels, picture per face like a part.
void buildTileBox(VoxelGrid& g, ivec3 n, const std::string& tile, bool glow = false);
// the same box of gear in the low-poly look (assets/creature_lowpoly.h buildLowPolyBox): size in blocks; local maps the
// mesh's grid to the box's space, centred on its middle (blocks). tile "chest": a chest, its front on the +z side
void lowPolyGearBox(const std::string& tile, vec3 size, VoxelMeshData& md, mat4& local);
// A creature's head as a mob head (placed or worn): its head part and everything fixed to it (eyes, horns, fronds),
// fitted into the unit cube standing on (0.5, 0, 0.5) and facing -z. Each entry: part index into CM->parts, matrix.
// false: that creature has no head (a slime, a fish).
bool creatureHeadParts(const std::string& mob, const CreatureModelGL*& CM, std::vector<std::pair<int, mat4>>& out);
// the same head as one voxel grid (CPU, any thread; for the mob head items): a block wide, standing on y 0, facing +z;
// voxel (x, y, z) covers (lo32 + (x, y, z)) / 32 in block units. false: no head.
struct TileSet; struct VoxelGrid;
bool creatureHeadGrid(const std::string& mob, const TileSet& ts, VoxelGrid& out, ivec3& lo32);

} // namespace dq
