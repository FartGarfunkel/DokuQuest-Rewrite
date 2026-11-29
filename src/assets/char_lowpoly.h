// assets/char_lowpoly.h — the low-poly character body: the same ten animated parts as the voxel body (assets/char_model.h),
// same pivots, same model pixels, but each part a sculpted shape in big flat planes instead of a box of voxels: a neck
// and shoulders, a chest with a ridge down it, a waist, a hem that flares and hangs over the hips; arms held a little
// out, narrowing to the elbow and opening into a cuff, hands with a palm, four fingers and a thumb; legs a little apart
// with a crease at the knee, boots with a turned top, a sole and a toe.
//
// The skin textures it pixel for pixel: the part's box is cut into one cell per pixel, the cells' outer faces take their
// pixel (the standard 64x64 layout, skinFacePixel), and each corner is then moved by the part's shape (a profile of
// widths, ridges and offsets up the part, straight between its keys, so the pixels between two keys lie in one plane;
// corners cut; shoulders sloped; the toe pushed forward). The skin's pixel noise is gathered into patches of one
// colour first (not the face). The outer layer is a shell of cells proud of that surface, so hair, a jacket and cuffs
// stand out in 3D; a hat on it gets a brim, and hair and a beard hang past the jaw.
// Hands and boots are found from the skin: the rows at the end of an arm or leg up to the strongest change of colour.
//
// The meshes use the voxel vertex (assets/voxel.h) with face 7 = "flat": the voxel shader takes the facet's own normal
// from the surface, so every existing draw path (armour, first person, previews, clipping) draws them unchanged.
// Anything built from a skin through charModel (players, villagers, skinned creatures) gets this body.
#pragma once
#include "assets/char_model.h"

namespace dq {

constexpr u8 VOXEL_FACE_FLAT = 7;            // VoxelVertex::nao face: shade by the triangle's own normal (voxel.glsl)
constexpr float LOWPOLY_HEAD_SCALE = 1.06f;  // the head a little bigger than the classic 8 px, sunk into the shoulders so the height stays 32
constexpr size_t LOWPOLY_TRI_BUDGET = 11000; // the whole body with a full outer layer (a plain skin is about 4,200)
constexpr size_t LOWPOLY_TRI_MAX = 14000;    // the worst there can be: an outer layer that is all holes, every pixel walled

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
  LowPolyMesh arm;                     // the whole right arm in one piece, hand and sleeve: the first-person arm.
                                       // Part space: model pixels from the middle of the arm's box at its hand end (y 0..12 up to the shoulder)
  size_t triangles() const { size_t n = 0; for (int i = 0; i < CP_COUNT; i++) n += base[i].tris() + ovl[i].tris(); return n; }
};
// any thread, no GL
void buildLowPolyBody(const SkinImage& skin, const BodyShape& shape, LowPolyBody& out);

// the first-person arm of a skin: the low-poly body's own right arm (LowPolyBody::arm), in the first-person arm's frame
// (render/item_layers firstPersonArm: a skin pixel 1/16 block, the hand's end at y -0.34375, centred in x and z)
void lowPolyArm(const SkinImage& skin, VoxelMeshData& md, VoxelFrame& frame);

// gear3d's shapes (hair, beards, hats, ears, robes) as faceted blocks, origin relative to pivot; col = a facet's colour
// at a point (0: leave it out). False if nothing was made.
bool buildLowPolyShapes(const std::vector<const GearShape*>& shapes, const std::function<u32(const GearShape&, vec3)>& col, vec3 pivot, LowPolyMesh& out);

// the look characters are built in: 0 voxel, 1 low-poly (Settings::charLook; the client sets it each frame)
int charLook();
void setCharLook(int look);

} // namespace dq
