// assets/char_lowpoly.h — the low-poly character body: the same ten animated parts as the voxel body (assets/char_model.h),
// same pivots, same model pixels, but each part a sculpted shape in big flat planes instead of a box of voxels: a neck
// and shoulders, a chest with a ridge down it, a waist, a hem that flares and hangs over the hips; arms held a little
// out, narrowing to the elbow and opening into a cuff, hands with a palm, four fingers and a thumb; legs a little apart
// with a crease at the knee, boots with a turned top, a sole and a toe.
//
// The skin paints it texel for texel: a part's box is cut only where its shape bends (a profile of widths, ridges and
// offsets up the part, straight between its keys; corners cut; shoulders sloped; the toe pushed forward), so a sleeve
// is a tapered prism and a chest a few bevelled planes, and each plane carries its place in the skin (the standard
// 64x64 layout) for the shader to sample, nearest texel, so the pixels stay crisp on big clean planes. The outer layer
// is the same planes a little proud of the body, cut out where it is clear, its hems and sleeve ends closed.
// The head's hair, hat and beard are found in its pixels (either layer) and built as solid pieces: a cap of hair with a
// fringe and locks down the back, a hat's crown and brim, a beard as a wedge hanging from the jaw.
// Hands and boots are found from the skin: the rows at the end of an arm or leg up to the strongest change of colour.
// A hand is a palm, four fingers curled round what it holds, and a thumb.
//
// The meshes use the voxel vertex (assets/voxel.h): face 6 = a flat plane painted from the mesh's picture
// (VoxelMeshData::tex, the skin), face 7 = a flat plane in one colour; the voxel shader takes the plane's own normal
// from the surface, so every existing draw path (armour, first person, previews, clipping) draws them unchanged.
// Anything built from a skin through charModel (players, villagers, skinned creatures) gets this body.
#pragma once
#include "assets/char_model.h"

namespace dq {

constexpr u8 VOXEL_FACE_FLAT = 7;            // VoxelVertex::nao face: shade by the triangle's own normal (voxel.glsl)
constexpr float LOWPOLY_HEAD_SCALE = 1.0f;   // the head the classic 8 px (its hair and hat add to it)
constexpr size_t LOWPOLY_TRI_BUDGET = 4200;  // the whole body with a full outer layer (a plain skin is about 2,000)
constexpr size_t LOWPOLY_TRI_MAX = 9000;     // the worst there can be: an outer layer that is all holes, every row edged

struct LowPolyMesh {
  VoxelMeshData md;
  vec3 origin{0};                // the grid's corner in part space (model pixels from the pivot)
  float voxel = 1.f / 64.f;      // model pixels per grid unit
  size_t tris() const { return md.quads() * 2; }
  vec3 at(const VoxelVertex& v) const { return origin + vec3(v.x, v.y, v.z) * voxel; }   // part space
};
struct LowPolyBody {
  vec3 pivot[CP_COUNT];
  LowPolyMesh base[CP_COUNT], ovl[CP_COUNT];
  float headScale = 1, headDrop = 0;   // drawn head = pivot + (0, headDrop, 0) + headScale * (its part space)
  int handRows[2] = {0, 0}, bootRows[2] = {0, 0};   // right, left: skin rows shaped as the hand / the boot (boot 0 = bare foot)
  int hatBrim = -1;                    // the head's row (from the jaw) a hat's brim stands out at, -1: no hat
  bool hair = false, beard = false;    // a cap of hair was built; a beard hangs from the jaw
  bool bones = false;                  // built as a skeleton (BodyShape::bones): see buildLowPolyBones
  std::shared_ptr<VoxelTexture> tex;   // the picture every part is painted with: the skin (and, below it, what is only printed on the head)
  LowPolyMesh arm;                     // the whole right arm in one piece, hand and sleeve: the first-person arm.
                                       // Part space: model pixels from the middle of the arm's box at its hand end (y 0..12 up to the shoulder)
  size_t triangles() const { size_t n = 0; for (int i = 0; i < CP_COUNT; i++) n += base[i].tris() + ovl[i].tris(); return n; }
};
// any thread, no GL
void buildLowPolyBody(const SkinImage& skin, const BodyShape& shape, LowPolyBody& out);

// the colour a plane is drawn in at its middle (its texel of the picture, or its own colour)
u32 lowPolyQuadColour(const LowPolyMesh& m, size_t quad);

// the first-person arm of a skin: the low-poly body's own right arm (LowPolyBody::arm), in the first-person arm's frame
// (render/item_layers firstPersonArm: a skin pixel 1/16 block, the hand's end at y -0.34375, centred in x and z)
void lowPolyArm(const SkinImage& skin, VoxelMeshData& md, VoxelFrame& frame);

// gear3d's shapes (hair, beards, hats, ears, robes) as faceted blocks, origin relative to pivot; col = a facet's colour
// at a point (0: leave it out). False if nothing was made.
bool buildLowPolyShapes(const std::vector<const GearShape*>& shapes, const std::function<u32(const GearShape&, vec3)>& col, vec3 pivot, LowPolyMesh& out);

// ---- worn armour in the low-poly look
// Each slot's pieces are shells round the body's own parts (the shaped body's planes, or the skeleton's bones), a little
// proud of them, bevelled as the body is, closed by a hem where they stop. They're painted from an armour picture: a
// picture in the skin's 64 x 64 layout (ARMOUR_K texels a skin pixel), each texel the colour of the armour over that
// pixel of the body, clear where it doesn't cover — made by looking at the armour's own voxel pieces (char_model.h
// wornArmourGrids: the pack's pictures, our 3D sets or our tiles, with dye, trims and a mixed piece's cells) from outside.
constexpr int ARMOUR_K = 2;
constexpr size_t ARMOUR_TRI_BUDGET = 1600;   // one slot's pieces with what stands off them (a chestplate is the most)
constexpr float ARMOUR_EXTRA_REACH = 2.0f;   // a 3D set's box standing further off the body than this (skin px) is drawn as itself
struct LowPolyArmour {
  std::map<std::string, LowPolyMesh> byPart;   // by charPartName
  std::shared_ptr<VoxelTexture> tex;           // the armour picture they're painted with
  std::map<std::string, LowPolyMesh> extras;   // what stands off the body (a 3D set's crowns, horns, wings, spikes, crests,
                                               // capes): boxes as the set has them, painted from the set's own picture
  size_t tris() const;
};
// any thread, no GL: fit ARMOR_LOWPOLY (the shaped body) or ARMOR_BONES (the skeleton)
void lowPolyArmour(const std::string& itemKey, const std::string& dyeTrim, int slot, bool slim, int fit, const TileSet& ts, LowPolyArmour& out, WornArmourInfo* info = nullptr);
// the armour picture of some voxel pieces (tools/test)
std::shared_ptr<VoxelTexture> armourPicture(const std::vector<WornArmourGrid>& grids, bool slim, bool calm = true);   // (calm: its small noise flattened)
// one slot's shells painted from an armour picture made already (lowPolyArmour is wornArmourGrids + armourPicture + this).
// inside: each shell gets its inside too, facing in and darker: hollow pieces that stand on their own (an armour item,
// assets/item_lowpoly_armour.h)
void lowPolyArmourShells(const std::shared_ptr<VoxelTexture>& picture, int slot, bool slim, int fit, bool inside, LowPolyArmour& out);

// the look characters are built in: 0 voxel, 1 low-poly (Settings::charLook; the client sets it each frame)
int charLook();
void setCharLook(int look);

} // namespace dq
