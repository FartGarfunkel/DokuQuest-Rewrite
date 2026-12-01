// assets/garment_paint.h — the clothes compositor (docs/research/CHARACTER_CREATOR_NOTES.md 5.6, 5.7): garments
// (sim/clothing.h) painted onto a character's skin in the layers' order, each cut its own pattern in its three colours with
// the game's cloth weave, seams, hems and cuffs, so the low-poly body (assets/char_lowpoly.h) wears them texel for texel;
// tight pieces (shirts, trousers, boots, gloves, socks, underwear) on the skin's own layer, loose ones (coats, mantles,
// hats) on its outer layer, a little proud of the body. Their solid shapes (a hood, a hat, a skirt, a robe, coat tails, a
// fur mantle, an apron) go into the 3D look the skin carries (assets/gear3d.h), unless something over them hides them.
#pragma once
#include "assets/skin.h"
#include "assets/gear3d.h"
#include "sim/clothing.h"

namespace dq {

// paint what's worn over a skin (its pixels painted over, its 3D look given the clothes' shapes when it carries one).
// worn: what else is on (armour, the suit) to hide shapes by; nullptr: nothing else
void dressSkin(SkinImage& skin, const std::array<Garment, CL_COUNT>& clothes, const WornSet* worn = nullptr);
// one garment alone on a clear picture (the skin's layout): an item's look (assets/item_lowpoly_armour)
SkinImage garmentPicture(const Garment& g, bool slim = false);
// the underwear every made body wears (the look's: a cut and a colour), painted over the bare skin
void paintUnderwear(SkinImage& skin, const std::string& cut, const std::string& col);
// the clothes' part of a 3D look: hat, hood, robe, apron, skirts, coat tails, the mantle, gloves, the belt, and the
// colours its shapes take
void garmentGearLook(GearLook& G, const std::array<Garment, CL_COUNT>& clothes, const WornSet* worn = nullptr);

} // namespace dq
