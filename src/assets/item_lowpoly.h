// assets/item_lowpoly.h — tools and weapons in the low-poly look (Options -> Player -> Character Look: Low-Poly), the
// same look as the low-poly bodies (assets/char_lowpoly.h) and creatures: big clean planes cut only where a shape bends,
// bevels and chamfers instead of square edges, tapering profiles, flat-lit facets (VOXEL_FACE_FLAT, voxel.glsl).
//
// Every tool and weapon kind has its own shape, laid over its picture where the voxel model lies (assets/item_parts.cpp),
// so the same transforms hold it, drop it and frame it: a sword's blade bevelled to its edges with a fuller down it, a
// guard, a wrapped grip and a pommel; an axe's wedge fanned out to a bright crescent edge; a pickaxe's arms curving and
// tapering to points; a shovel's dished blade; hafts as tapered six-sided shafts with a butt, a wrap and binding rings;
// a bow's limbs, grip, nocks and string; a fishing rod's cork grip, reel and line; a flail's chain.
// Planes are painted from the item's picture texel for texel (a per-mesh VoxelTexture: the resource pack's sprite when
// there is one, else ours), so materials and packs show as they do on the voxel model. A mixed tool ("pt:" keys,
// core/tool_parts.h) takes the same encoding as the voxel one: each head section in its material's colour along the head,
// the haft in its haft item's colour, a set gem standing out from both faces (the charged crystal glowing).
//
// The voxel look builds the voxel models exactly as before; buildItemModel (assets/item_models.cpp) asks this first only
// in the low-poly look.
#pragma once
#include "assets/item_models.h"

namespace dq {

struct TileSet;

constexpr size_t LOWPOLY_ITEM_TRI_BUDGET = 700;    // an ordinary tool or weapon (triangles as drawn: two a quad)
constexpr size_t LOWPOLY_ITEM_TRI_MAX = 1200;      // the busiest: a flail with its chain, a drawn bow with its arrow, a rod and its reel

// a key the low-poly look builds itself: a tool or weapon item, a drawn bow ("bow_pulling_N", "bow_pqN"), a fishing rod's
// other states, a mixed tool or a tool with a gem set in it ("pt:..."). Cheap (a lookup): itemModel asks it every draw.
bool lowPolyItemKey(const std::string& key);
// build it (any thread, no GL); false: not one of ours (or its picture is missing): use the voxel model
bool buildLowPolyItem(const std::string& key, const TileSet& ts, VoxelModel& out);

// the space kit's things (an item with "spaceModel": the ship's beacon, its parts, its scrap; assets/item_lowpoly_space.cpp):
// built from their shapes alone, in either look
bool spaceItemKey(const std::string& key);
bool buildSpaceItem(const std::string& key, const TileSet& ts, VoxelModel& out);
// the multitool ("mt:<seed>:<class>:<mk>", from its part pick), the upgrade modules ("tm:<tool|suit|ship>:<class>") and the
// plain items of both and the battery (assets/item_lowpoly_multitool.cpp), in either look
bool buildMultitoolItem(const std::string& key, const TileSet& ts, VoxelModel& out);
// a pack's nozzles (the cape slot's jetpack or thruster pack): where each one's mouth is, the way it blows and its mouth's
// radius, in the item model's own space (as m * model.matrix() places it); none for anything else. Their flames:
// render/pack_flames.cpp
struct PackNozzle { vec3 at{0}, dir{0, -1, 0}; float r = 0.05f; };
const std::vector<PackNozzle>& packNozzles(const std::string& key);
// the other worlds' materials (assets/item_lowpoly_materials.cpp): "spaceModel" ingot, gem, shard, lump, cell, flask...,
// built on the item's own picture and painted from it
bool materialShapeKind(const std::string& kind);
bool buildMaterialItem(const std::string& key, const std::string& kind, const TileSet& ts, VoxelModel& out);
// the foods, potions, spawn eggs, drinks and stews (assets/item_lowpoly_consumables.h): on their own pictures, in the low-poly look
bool lowPolyConsumableKey(const std::string& key); bool buildLowPolyConsumable(const std::string& key, const TileSet& ts, VoxelModel& out);
// the materials and goods (assets/item_lowpoly_goods*.cpp): an item with "lpGoods" (its shape family), fitted to its picture
bool goodsItemKey(const std::string& key); bool buildGoodsItem(const std::string& key, const TileSet& ts, VoxelModel& out);
// the look item models are built in now (charLook(), or the one a worker was asked to build in)
int itemModelLook();
void setItemModelLookOverride(int look);   // this thread only; -1 = charLook()

} // namespace dq
