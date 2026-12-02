// sim/clothing.cpp — the clothing slots, cuts, garments, kits and the layer rules (see clothing.h).
#include "sim/clothing.h"
#include "core/registry.h"

namespace dq {

namespace {
const char* SLOT_KEYS[CL_COUNT] = {"head", "face", "neck", "shirt", "coat", "hands", "waist", "legs", "feet", "socks"};
const char* SLOT_NAMES[CL_COUNT] = {"Head", "Face", "Neck", "Shirt", "Coat", "Hands", "Waist", "Legs", "Feet", "Socks"};
// the homespun palette's names, for reading the table below
constexpr const char* NAT = "#d8ccb0";   // undyed
constexpr const char* OAT = "#c4ae86";
constexpr const char* ASH = "#8a8780";
constexpr const char* COAL = "#4a4744";
constexpr const char* WAL = "#6a4a32";   // walnut
constexpr const char* WALD = "#4a3424";
constexpr const char* RUST = "#9a4a2a";
constexpr const char* MAD = "#8e3a34";   // madder red
constexpr const char* OCH = "#b8902e";   // ochre
constexpr const char* WELD = "#c8b450";  // weld yellow
constexpr const char* SAGE = "#7a8a5e";
constexpr const char* MOSS = "#4e6a3a";
constexpr const char* WOAD = "#4a6a8a";
constexpr const char* IND = "#2e3e62";   // indigo
constexpr const char* HEA = "#6a4a6a";   // heather
constexpr const char* ROSE = "#b87a7a";
}

const char* clothSlotKey(int s) { return s >= 0 && s < CL_COUNT ? SLOT_KEYS[s] : ""; }
const char* clothSlotName(int s) { return s >= 0 && s < CL_COUNT ? SLOT_NAMES[s] : ""; }
int clothSlotOf(const std::string& k) { for (int i = 0; i < CL_COUNT; i++) if (k == SLOT_KEYS[i]) return i; return -1; }
const std::array<int, CL_COUNT>& clothPaintOrder() {
  static const std::array<int, CL_COUNT> O = {CL_SOCKS, CL_LEGS, CL_SHIRT, CL_HANDS, CL_FEET, CL_WAIST, CL_COAT, CL_NECK, CL_FACE, CL_HEAD};
  return O;
}

const std::vector<GarmentCut>& garmentCuts() {
  static const std::vector<GarmentCut> C = {
    // shirts
    {"tunic", "Tunic", CL_SHIRT, true, {SAGE, OAT, WAL}}, {"workshirt", "Work shirt", CL_SHIRT, true, {NAT, OAT, WAL}},
    {"smock", "Smock", CL_SHIRT, true, {OAT, NAT, RUST}}, {"laced", "Laced shirt", CL_SHIRT, true, {NAT, WAL, WALD}},
    {"longshirt", "Long shirt", CL_SHIRT, true, {WOAD, NAT, IND}}, {"wrap", "Wrap top", CL_SHIRT, true, {ROSE, NAT, MAD}},
    {"tee", "Short sleeves", CL_SHIRT, true, {NAT, ASH, COAL}}, {"longsleeve", "Long sleeves", CL_SHIRT, true, {ASH, NAT, COAL}},
    {"striped", "Striped shirt", CL_SHIRT, true, {NAT, IND, IND}}, {"sleeveless", "Sleeveless", CL_SHIRT, true, {NAT, OAT, WAL}},
    {"sweater", "Knit sweater", CL_SHIRT, true, {MAD, OAT, MAD}}, {"turtleneck", "Roll neck", CL_SHIRT, true, {COAL, ASH, COAL}},
    // coats
    {"waistcoat", "Waistcoat", CL_COAT, true, {WAL, OCH, WALD}}, {"jacket", "Short jacket", CL_COAT, true, {WOAD, NAT, IND}},
    {"longcoat", "Long coat", CL_COAT, true, {WALD, OCH, COAL}}, {"poncho", "Poncho", CL_COAT, true, {RUST, OCH, WALD}},
    {"robe", "Robe", CL_COAT, true, {IND, WELD, COAL}}, {"hoodie", "Hooded top", CL_COAT, true, {ASH, NAT, COAL}},
    // legs
    {"trousers", "Trousers", CL_LEGS, true, {WAL, WALD, WALD}}, {"breeches", "Breeches", CL_LEGS, true, {OAT, WAL, WALD}},
    {"shorts", "Shorts", CL_LEGS, true, {SAGE, WAL, WALD}}, {"skirt", "Knee skirt", CL_LEGS, true, {MAD, OAT, WALD}},
    {"longskirt", "Long skirt", CL_LEGS, true, {HEA, OAT, WALD}}, {"kilt", "Kilt", CL_LEGS, true, {MOSS, MAD, WALD}},
    {"leggings", "Leggings", CL_LEGS, true, {COAL, ASH, COAL}}, {"overalls", "Overalls", CL_LEGS, true, {WOAD, OCH, IND}},
    // feet
    {"boots", "Boots", CL_FEET, true, {WAL, WALD, OAT}}, {"shoes", "Low shoes", CL_FEET, true, {WALD, COAL, OCH}},
    {"sandals", "Sandals", CL_FEET, true, {OCH, WAL, WALD}}, {"wraps", "Foot wraps", CL_FEET, true, {NAT, OAT, WAL}},
    {"tallboots", "Tall boots", CL_FEET, true, {WALD, COAL, OCH}}, {"furboots", "Fur boots", CL_FEET, true, {WAL, NAT, WALD}},
    {"moccasins", "Moccasins", CL_FEET, true, {OCH, WAL, MAD}},
    // head
    {"cap", "Cap", CL_HEAD, true, {WOAD, NAT, IND}}, {"hood", "Hood", CL_HEAD, true, {MOSS, OAT, WALD}},
    {"straw", "Straw hat", CL_HEAD, true, {WELD, MAD, OCH}}, {"headscarf", "Headscarf", CL_HEAD, true, {ROSE, NAT, MAD}},
    {"bandana", "Bandana", CL_HEAD, true, {MAD, NAT, MAD}}, {"widehat", "Wide hat", CL_HEAD, true, {RUST, WALD, OCH}},
    {"beanie", "Knit cap", CL_HEAD, true, {ASH, NAT, COAL}}, {"headband", "Headband", CL_HEAD, true, {MAD, OCH, MAD}},
    // face
    {"spectacles", "Spectacles", CL_FACE, true, {WALD, NAT, OCH}}, {"eyepatch", "Eyepatch", CL_FACE, true, {COAL, WALD, COAL}},
    {"facescarf", "Face scarf", CL_FACE, true, {WAL, OAT, WALD}}, {"goggles", "Goggles", CL_FACE, true, {WAL, "#8ab8c8", OCH}},
    {"monocle", "Monocle", CL_FACE, true, {OCH, "#8ab8c8", OCH}},
    // neck
    {"scarf", "Scarf", CL_NECK, true, {MAD, OAT, MAD}}, {"neckerchief", "Neckerchief", CL_NECK, true, {WOAD, NAT, IND}},
    {"mantle", "Fur mantle", CL_NECK, true, {OAT, NAT, WAL}}, {"shawl", "Shawl", CL_NECK, true, {HEA, OAT, HEA}},
    // hands
    {"gloves", "Work gloves", CL_HANDS, true, {WAL, WALD, OAT}}, {"handwraps", "Hand wraps", CL_HANDS, true, {NAT, OAT, WAL}},
    {"fingerless", "Fingerless gloves", CL_HANDS, true, {COAL, ASH, COAL}},
    // waist
    {"belt", "Belt", CL_WAIST, true, {WALD, OCH, WALD}}, {"sash", "Sash", CL_WAIST, true, {MAD, OCH, MAD}},
    {"ropebelt", "Rope belt", CL_WAIST, true, {OAT, NAT, WAL}}, {"apron", "Apron", CL_WAIST, true, {OAT, WAL, WALD}},
    {"pouchbelt", "Belt and pouch", CL_WAIST, true, {WAL, OCH, WALD}},
    // socks
    {"socks", "Socks", CL_SOCKS, true, {NAT, ASH, NAT}}, {"legwraps", "Leg wraps", CL_SOCKS, true, {OAT, WAL, WALD}},
  };
  return C;
}
const GarmentCut* garmentCut(const std::string& k) { for (auto& c : garmentCuts()) if (k == c.key) return &c; return nullptr; }
std::vector<const GarmentCut*> garmentCutsFor(int slot, bool creationOnly) {
  std::vector<const GarmentCut*> out;
  for (auto& c : garmentCuts()) if (c.slot == slot && (!creationOnly || c.creation)) out.push_back(&c);
  return out;
}

int Garment::slot() const { const GarmentCut* c = garmentCut(cut); return c ? c->slot : -1; }
json Garment::toJson() const {
  if (cut.empty()) return json();
  return json{{"cut", cut}, {"cols", json::array({cols[0], cols[1], cols[2]})}};
}
Garment Garment::fromJson(const json& j) {
  Garment g;
  if (!j.is_object() || !j.contains("cut") || !j["cut"].is_string()) return g;
  const GarmentCut* c = garmentCut(j["cut"].get<std::string>());
  if (!c) return g;
  g = makeGarment(c->key);
  if (j.contains("cols") && j["cols"].is_array())
    for (size_t i = 0; i < 3 && i < j["cols"].size(); i++) if (j["cols"][i].is_string() && j["cols"][i].get<std::string>().size() == 7) g.cols[i] = j["cols"][i];
  return g;
}
Garment makeGarment(const std::string& cut) {
  Garment g;
  const GarmentCut* c = garmentCut(cut);
  if (!c) return g;
  g.cut = c->key;
  for (int i = 0; i < 3; i++) g.cols[i] = c->cols[i];
  return g;
}

std::string garmentItemKey(const std::string& cut) { return "homespun_" + cut; }
int garmentItemSlot(const ItemDef* d) {
  if (!d || !d->has("garment") || !d->props["garment"].is_object()) return -1;
  return clothSlotOf(d->props["garment"].value("slot", std::string()));
}
bool isGarmentItem(const ItemDef* d) { return garmentItemSlot(d) >= 0; }
Garment garmentOfStack(const ItemStack& s) {
  if (s.empty()) return Garment();
  const ItemDef* d = s.def();
  if (!isGarmentItem(d)) return Garment();
  Garment g = makeGarment(d->props["garment"].value("cut", std::string()));
  if (g.empty()) return g;
  if (s.tag.is_object() && s.tag.contains("cols") && s.tag["cols"].is_array())
    for (size_t i = 0; i < 3 && i < s.tag["cols"].size(); i++) if (s.tag["cols"][i].is_string() && s.tag["cols"][i].get<std::string>().size() == 7) g.cols[i] = s.tag["cols"][i];
  return g;
}
ItemStack garmentStack(const Garment& g) {
  if (g.empty()) return ItemStack();
  ItemStack s(garmentItemKey(g.cut), 1);
  const Garment plain = makeGarment(g.cut);
  if (g.cols != plain.cols) s.tag = json{{"cols", json::array({g.cols[0], g.cols[1], g.cols[2]})}};
  return s;
}

const std::vector<std::string>& homespunPalette() {
  static const std::vector<std::string> P = {NAT, OAT, ASH, COAL, WAL, WALD, RUST, MAD, OCH, WELD, SAGE, MOSS, WOAD, IND, HEA, ROSE};
  return P;
}
const std::vector<std::string>& underwearPalette() {
  static const std::vector<std::string> P = {"#e8e0cc", "#f2f0ea", "#c8b89a", "#9a8a70", "#5a5048", "#2e2a28", "#7a3030", "#3a4a6a", "#5a7a9a",
                                             "#5e7a4a", "#a07ab0", "#d89aa0", "#c8a050", "#7a5a3a", "#4a6a6a"};
  return P;
}
const ClothList& underwearCuts() {
  static const ClothList U = {{"smalls", "Smalls"}, {"drawers", "Knee drawers"}, {"band", "Smalls and a chest band"}, {"vest", "Vest and smalls"}, {"onepiece", "One-piece"}};
  return U;
}

// ------------------------------------------------------------------ layers
bool garmentHangs(const std::string& cut) { return cut == "longcoat" || cut == "robe" || cut == "longskirt" || cut == "skirt" || cut == "kilt" || cut == "poncho" || cut == "apron"; }

WornLayer clothLayer(const WornSet& w, int slot) {
  WornLayer L{LayerKind::Cloth, slot, w.clothes[slot].cut, true, "", true};
  auto hide = [&](const char* by, bool shapeStays = false) { if (!L.shown) return; L.shown = false; L.hiddenBy = by; L.shapeShown = shapeStays; };
  const bool hangs = garmentHangs(w.clothes[slot].cut);
  // the suit first: it covers everything under it (its helmet and boots their own parts)
  if (w.suit[1] && slot != CL_HEAD && slot != CL_FACE) hide("suit");
  if (w.suit[0] && (slot == CL_HEAD || slot == CL_FACE || slot == CL_NECK)) hide("suit helmet");
  if (w.suit[2] && (slot == CL_FEET || slot == CL_SOCKS)) hide("suit boots");
  // then the armour
  if (w.armour[0] && (slot == CL_HEAD || slot == CL_FACE)) hide("helmet");
  if (w.armour[1] && (slot == CL_SHIRT || slot == CL_COAT)) hide("chestplate", hangs);
  if (w.armour[2] && (slot == CL_LEGS || slot == CL_SOCKS)) hide("leggings", hangs);
  if (w.armour[3] && (slot == CL_FEET || slot == CL_SOCKS)) hide("boots");
  // then the clothes over it: a long skirt or a robe over the socks
  if (slot == CL_SOCKS && garmentHangs(w.clothes[CL_LEGS].cut) && w.clothes[CL_LEGS].cut == "longskirt") hide("long skirt");
  if (slot == CL_SOCKS && (w.clothes[CL_COAT].cut == "robe") ) hide("robe");
  if (slot == CL_SOCKS && (w.clothes[CL_FEET].cut == "tallboots")) hide("tall boots");
  if (L.what.empty()) { L.shown = false; L.shapeShown = false; if (L.hiddenBy.empty()) L.hiddenBy = "nothing worn"; }
  return L;
}

std::vector<WornLayer> wornLayers(const WornSet& w) {
  std::vector<WornLayer> out;
  out.push_back({LayerKind::Body, -1, "body", true, "", true});
  // the underwear: only the suit covers all of it (chest and leg armour leave the edges, and it's under everything else)
  WornLayer U{LayerKind::Underwear, -1, "underwear", true, "", true};
  if (w.suit[1]) { U.shown = false; U.hiddenBy = "suit"; }
  out.push_back(U);
  for (int s : clothPaintOrder()) out.push_back(clothLayer(w, s));
  static const char* AN[4] = {"helmet", "chestplate", "leggings", "boots"};
  for (int i = 0; i < 4; i++) {
    WornLayer A{LayerKind::Armour, i, AN[i], w.armour[i], w.armour[i] ? "" : "nothing worn", w.armour[i]};
    const bool under = (i == 0 && w.suit[0]) || ((i == 1 || i == 2) && w.suit[1]) || (i == 3 && w.suit[2]);
    if (w.armour[i] && under) { A.shown = false; A.shapeShown = false; A.hiddenBy = i == 0 ? "suit helmet" : i == 3 ? "suit boots" : "suit"; }
    out.push_back(A);
  }
  static const char* SN[3] = {"suit helmet", "suit", "suit boots"};
  for (int i = 0; i < 3; i++) out.push_back({LayerKind::Suit, i, SN[i], w.suit[i], w.suit[i] ? "" : "nothing worn", w.suit[i]});
  return out;
}

// ------------------------------------------------------------------ kits
const std::vector<StartKit>& startKits() {
  auto G = [](const char* cut, const char* a = nullptr, const char* b = nullptr, const char* c = nullptr) {
    Garment g = makeGarment(cut);
    const char* in[3] = {a, b, c};
    for (int i = 0; i < 3; i++) if (in[i]) g.cols[i] = in[i];
    return g;
  };
  static const std::vector<StartKit> K = {
    {"traveller", "Traveller", {G("tunic", SAGE, OAT, WAL), G("trousers", WAL), G("boots"), G("belt"), G("socks")}},
    {"farmhand", "Farmhand", {G("workshirt", NAT), G("breeches", WOAD, IND, WALD), G("boots"), G("straw"), G("ropebelt"), G("neckerchief", MAD, NAT, MAD)}},
    {"miner", "Miner", {G("longsleeve", ASH), G("trousers", COAL, ASH, COAL), G("tallboots"), G("gloves"), G("beanie", OCH, NAT, WALD), G("belt")}},
    {"scholar", "Scholar", {G("longshirt", NAT, OAT, WAL), G("robe", IND, WELD, COAL), G("shoes"), G("sash", MAD), G("spectacles")}},
    {"sailor", "Sailor", {G("striped", NAT, IND, IND), G("breeches", IND, NAT, WALD), G("sandals"), G("bandana", MAD), G("neckerchief", WOAD)}},
    {"ranger", "Ranger", {G("laced", MOSS, WAL, WALD), G("hood", MOSS, OAT, WALD), G("leggings", WALD, WAL, COAL), G("boots"), G("pouchbelt"), G("fingerless", WAL, WALD, WAL)}},
    {"smith", "Smith", {G("sleeveless", NAT), G("trousers", COAL, ASH, COAL), G("boots", WALD), G("apron", WAL, WALD, OCH), G("gloves", WALD)}},
    {"pilgrim", "Pilgrim", {G("wrap", OAT, NAT, WAL), G("longskirt", WAL, OAT, WALD), G("sandals"), G("headscarf", NAT, OAT, WAL), G("ropebelt"), G("poncho", RUST, OCH, WALD)}},
  };
  return K;
}
const StartKit* startKit(const std::string& k) { for (auto& s : startKits()) if (k == s.key) return &s; return nullptr; }

std::array<Garment, CL_COUNT> garmentsOf(const std::vector<ItemStack>& clothes) {
  std::array<Garment, CL_COUNT> g;
  for (int i = 0; i < CL_COUNT && i < (int)clothes.size(); i++) {
    Garment x = garmentOfStack(clothes[i]);
    if (!x.empty() && x.slot() == i) g[i] = x;
  }
  return g;
}
u64 garmentsHash(const std::array<Garment, CL_COUNT>& g) {
  u64 h = 1469598103934665603ull;
  auto mix = [&](const std::string& s) { for (char c : s) { h ^= (u8)c; h *= 1099511628211ull; } h ^= 0xff; h *= 1099511628211ull; };
  for (auto& x : g) { mix(x.cut); for (auto& c : x.cols) mix(c); }
  return h;
}

std::string garmentNetString(const Garment& g) {
  if (g.empty()) return std::string();
  const Garment plain = makeGarment(g.cut);
  if (g.cols == plain.cols) return g.cut;
  std::string s = g.cut;
  for (auto& c : g.cols) { s += '#'; s += c.size() == 7 && c[0] == '#' ? c.substr(1) : std::string("000000"); }
  return s;
}
Garment garmentFromNetString(const std::string& s) {
  const size_t h = s.find('#');
  Garment g = makeGarment(s.substr(0, h));
  if (g.empty() || h == std::string::npos) return g;
  for (int i = 0; i < 3; i++) {
    const size_t at = h + 1 + (size_t)i * 7;
    if (at + 6 > s.size()) break;
    const std::string hex = s.substr(at, 6);
    if (hex.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos) break;
    g.cols[(size_t)i] = "#" + hex;
  }
  return g;
}
json clothesNetJson(const std::vector<ItemStack>& clothes) {
  const auto g = garmentsOf(clothes);
  json a = json::array();
  for (auto& x : g) a.push_back(garmentNetString(x));
  return a;
}
bool clothesFromNet(const json& j, std::vector<ItemStack>& clothes) {
  if (!j.is_array()) return false;
  if (clothes.size() < CL_COUNT) clothes.resize(CL_COUNT);
  bool changed = false;
  for (int i = 0; i < CL_COUNT; i++) {
    Garment g = i < (int)j.size() && j[(size_t)i].is_string() ? garmentFromNetString(j[(size_t)i].get<std::string>()) : Garment();
    if (!g.empty() && g.slot() != i) g = Garment();
    if (garmentOfStack(clothes[(size_t)i]) == g && (g.empty() == clothes[(size_t)i].empty())) continue;
    clothes[(size_t)i] = garmentStack(g);
    changed = true;
  }
  return changed;
}

} // namespace dq
