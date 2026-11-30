// assets/item_lowpoly_armour.h — armour, shields and mount armour as items in the low-poly look (charLook() == 1), in the
// same planes as the low-poly bodies wear them.
//
//  * a helmet, chestplate, leggings or boots is the very piece the low-poly body wears (assets/char_lowpoly.h
//    lowPolyArmour: shells round the body's own parts, bevelled, painted from the armour picture made from the voxel
//    pieces), standing on its own: hollow, its inside the same planes facing in and darker, its hems the thickness of
//    its edges; a chestplate with its shoulder guards but no sleeves, a neck opening at its top. So every material, dye,
//    trim and mixed piece looks as it does when worn;
//  * the shield is the voxel shield's shape (assets/shield3d.h: the same face, the same straps where the forearm goes,
//    so it sits on the arm as before) built in planes: four planks bowed out, bevelled so the seams read, an iron rim
//    bevelled round the cut corners, rivets, a boss, two leather straps behind;
//  * horse and wolf armour are bevelled plates in their material's colour.
// The voxel look keeps the voxel models: nothing changes there.
//
// Keys: "lpa:<key>" is the low-poly model of an item key ("lpa:iron_helmet", "lpa:pa:helmet:iron;gold;...", "lpa:shield"),
// "lpa:<worn look>#<dye|trim>" with its dye and its trim (char_model.h armourWornDye). itemModel() turns a plain key into
// its "lpa:" key in the low-poly look (lowPolyArmourItemKey), so every place an item is drawn gets these.
#pragma once
#include "assets/item_models.h"

namespace dq {

struct ItemStack;
struct TileSet;

constexpr size_t LOWPOLY_ARMOUR_ITEM_TRI_BUDGET = 2400;   // one piece standing on its own, inside and out (a chestplate is the most)
constexpr size_t LOWPOLY_SHIELD_TRI_BUDGET = 900;
constexpr size_t LOWPOLY_MOUNT_ARMOUR_TRI_BUDGET = 600;

// does this item key get a low-poly model of its own (an armour piece, a mixed piece "pa:...", a shield, mount armour)?
bool lowPolyArmourItem(const std::string& key);
// the key an item is drawn with in the current look: "lpa:<key>" for one of them in the low-poly look, else the key
std::string lowPolyArmourItemKey(const std::string& key);
// ... for a stack, its dye and its trim riding along: "lpa:<worn look>#<dye|trim>". "" when there's nothing more to it than
// its key (no dye, no trim), or in the voxel look
std::string lowPolyArmourStackKey(const ItemStack& s);
// build an "lpa:" key's model (any thread, no GL); false: not an "lpa:" key, or nothing came of it
bool buildLowPolyArmourItem(const std::string& key, const TileSet& ts, VoxelModel& out);

} // namespace dq
