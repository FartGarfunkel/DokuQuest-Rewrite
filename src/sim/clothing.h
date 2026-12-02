// sim/clothing.h — clothes as things you wear (docs/research/CHARACTER_CREATOR_NOTES.md 5.6 and 5.7): ten clothing slots
// under the armour and the space suit, the cuts each slot takes, a garment (a cut and its three colours), the items they
// are (homespun_<cut>: "garment" in data/items.json, its colours on the stack's tag "cols"), the underwear every body
// always wears, the starting kits the creator offers, and the layer rules: the order everything worn is drawn in, from the
// skin out, and what each layer hides of the ones under it.
//
// Layers, from the skin out:   body, underwear, socks, legs, shirt, hands, feet, waist, coat, neck, face, head,
//                              armour (helmet, chestplate, leggings, boots), the space suit (helmet, suit, boots)
// What hides what (a hidden piece still keeps you warm and is still worn; nobody sees it):
//   helmet armour  the head piece (hat, hood) and the face piece
//   chestplate     the shirt and the coat (a coat's or robe's skirt that hangs below the plate still shows)
//   leggings       the legs and the socks (a long coat's or robe's skirt still shows over them)
//   boots armour   the feet and the socks
//   the suit       every piece of clothing and armour under it: the face stays seen through its visor
//   suit helmet    the head piece, the face piece, the neck piece and the helmet armour
//   suit boots     the feet, the socks and the boots armour
// No GL, no client: the sim (save and load, the inventory) and the client (the compositor, the creator) share it.
#pragma once
#include "core/itemstack.h"
#include <array>

namespace dq {

enum ClothSlot : int { CL_HEAD, CL_FACE, CL_NECK, CL_SHIRT, CL_COAT, CL_HANDS, CL_WAIST, CL_LEGS, CL_FEET, CL_SOCKS, CL_COUNT };
const char* clothSlotKey(int slot);       // head face neck shirt coat hands waist legs feet socks
const char* clothSlotName(int slot);      // Head, Face, Neck ...
int clothSlotOf(const std::string& key);  // -1: none
// the order the ten are painted in, from the skin out (socks first, the head last)
const std::array<int, CL_COUNT>& clothPaintOrder();

struct GarmentCut {
  const char* key;       // "tunic"
  const char* name;      // "Tunic"
  int slot;              // ClothSlot
  bool creation;         // offered in the creator (the rest come later: crafted)
  const char* cols[3];   // its colours as made (main, second, trim)
};
const std::vector<GarmentCut>& garmentCuts();
const GarmentCut* garmentCut(const std::string& key);
std::vector<const GarmentCut*> garmentCutsFor(int slot, bool creationOnly = true);

// a garment: a cut and its three colour channels (main, second, trim; "#rrggbb")
struct Garment {
  std::string cut;
  std::array<std::string, 3> cols;
  bool empty() const { return cut.empty(); }
  int slot() const;                        // -1 for none
  json toJson() const;
  static Garment fromJson(const json& j);
  bool operator==(const Garment& o) const { return cut == o.cut && cols == o.cols; }
  bool operator!=(const Garment& o) const { return !(*this == o); }
};
Garment makeGarment(const std::string& cut);   // in its own colours

// the items: "homespun_<cut>", each with "garment": {"slot", "cut"} in its definition; the stack's tag "cols" its colours
std::string garmentItemKey(const std::string& cut);
bool isGarmentItem(const ItemDef* d);
int garmentItemSlot(const ItemDef* d);         // -1 if it isn't one
Garment garmentOfStack(const ItemStack& s);    // empty if it isn't one
ItemStack garmentStack(const Garment& g);      // the item, its colours on its tag (empty for none)

// colours the creator offers for clothes (16 plant-dyed homespun) and for underwear (15)
const std::vector<std::string>& homespunPalette();
const std::vector<std::string>& underwearPalette();
// underwear: always worn, part of the look (never an item)
using ClothList = std::vector<std::pair<std::string, std::string>>;   // key, name
const ClothList& underwearCuts();   // smalls, drawers, band, vest, onepiece

// ---- the layers
enum class LayerKind : u8 { Body, Underwear, Cloth, Armour, Suit };
struct WornLayer {
  LayerKind kind;
  int slot;                  // ClothSlot, armour slot 0..3, suit slot 0..2 (-1: the body, the underwear)
  std::string what;          // the cut, "armour", "suit"
  bool shown = true;         // false: something over it covers it all
  std::string hiddenBy;      // what covers it ("chestplate", "suit" ...)
  bool shapeShown = true;    // its shapes (a skirt, a hood, a scarf): a skirt still hangs below a chestplate
};
struct WornSet {
  std::array<Garment, CL_COUNT> clothes;
  std::array<bool, 4> armour{};   // a piece in each armour slot (shown: hidden gear isn't drawn)
  std::array<bool, 3> suit{};     // the space suit's helmet, suit, boots
};
// everything worn in the order it is drawn, from the skin out, each marked shown or hidden and by what
std::vector<WornLayer> wornLayers(const WornSet& w);
// one cloth slot's verdict from the same rules
WornLayer clothLayer(const WornSet& w, int slot);
// skirts and robes that hang below the waist (they stay seen under a chestplate and leggings)
bool garmentHangs(const std::string& cut);

// ---- starting kits: the creator's one-press outfits
struct StartKit { const char* key; const char* name; std::vector<Garment> pieces; };
const std::vector<StartKit>& startKits();
const StartKit* startKit(const std::string& key);

// ---- the player's clothes (Player::clothes, 10 slots, saved as inv.clothes)
// the garments in a list of ten stacks (empty where nothing is worn or it isn't a garment)
std::array<Garment, CL_COUNT> garmentsOf(const std::vector<ItemStack>& clothes);
// a hash of what's worn (to cache what is drawn from it)
u64 garmentsHash(const std::array<Garment, CL_COUNT>& g);

// ---- the clothes over the network (the others see what you wear): each slot a short string, "" for nothing, else the cut
// and, when they aren't its own, its three colours ("tunic" or "tunic#7a6a4a#5a7a5a#4a4a3a"); a list of CL_COUNT of them
std::string garmentNetString(const Garment& g);
Garment garmentFromNetString(const std::string& s);
json clothesNetJson(const std::vector<ItemStack>& clothes);
// the list back onto a player's ten clothing slots (only garments that fit their slot); true if anything changed
bool clothesFromNet(const json& j, std::vector<ItemStack>& clothes);

} // namespace dq
