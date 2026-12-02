// render/folk_look.cpp — see folk_look.h
#include "render/folk_look.h"
#include "assets/char_creator.h"
#include "assets/garment_paint.h"
#include "assets/look_parts.h"
#include "assets/skin.h"
#include "sim/clothing.h"
#include "common/noise.h"
#include <unordered_set>

namespace dq {

namespace {
// the station's cloth: greys and teals like its hulls, a hazard orange, a medic's white
constexpr const char* GREY = "#4c5056";
constexpr const char* DARK = "#2e3136";
constexpr const char* LIGHTG = "#8c9096";
constexpr const char* TEAL = "#2e6a6a";
constexpr const char* AZ = "#3a5a7a";
constexpr const char* ORANGE = "#c0622a";
constexpr const char* WHITE = "#d8dcd8";
constexpr const char* RUSTC = "#8a4a2c";
constexpr const char* OLIVE = "#4e5a3e";
Garment G(const char* cut, const char* a, const char* b = nullptr, const char* c = nullptr) {
  Garment g = makeGarment(cut);
  if (a) g.cols[0] = a;
  if (b) g.cols[1] = b;
  if (c) g.cols[2] = c;
  return g;
}
// what they wear, by what they do (a pick among a few for each, by their seed)
std::array<Garment, CL_COUNT> outfit(const std::string& kind, u32 seed) {
  std::array<Garment, CL_COUNT> C{};
  auto put = [&](const Garment& g) { if (g.slot() >= 0) C[g.slot()] = g; };
  const u32 h = hash32((i32)seed, 3, 5, 7);
  const char* accent = (h % 3) == 0 ? TEAL : (h % 3) == 1 ? AZ : RUSTC;
  if (kind == "depot" || kind == "workshop" || kind == "tools" || kind == "shipyard") {   // hands at the machines: coveralls
    put(G("turtleneck", DARK)); put(G("overalls", h & 1 ? ORANGE : GREY, DARK, accent)); put(G("tallboots", DARK));
    put(G("gloves", DARK)); put(G("pouchbelt", DARK, ORANGE));
    if (h & 4) put(G("goggles", DARK));
  } else if (kind == "med") {
    put(G("longsleeve", WHITE)); put(G("trousers", TEAL)); put(G("shoes", DARK)); put(G("longcoat", WHITE, TEAL, TEAL));
  } else if (kind == "traveller") {   // flight jackets and roll necks
    put(G(h & 1 ? "turtleneck" : "longsleeve", h & 2 ? LIGHTG : DARK)); put(G("jacket", h & 8 ? OLIVE : accent, DARK, ORANGE));
    put(G(h & 16 ? "leggings" : "trousers", GREY, DARK)); put(G("tallboots", DARK)); put(G("belt", DARK, LIGHTG));
    if ((h >> 6) % 4 == 0) put(G("beanie", accent));
    if ((h >> 8) % 5 == 0) put(G("scarf", ORANGE, DARK));
  } else {   // the stalls' keepers: station coats over work shirts
    put(G(h & 1 ? "workshirt" : "turtleneck", h & 2 ? LIGHTG : WHITE)); put(G(h & 4 ? "longcoat" : "jacket", accent, DARK, LIGHTG));
    put(G("trousers", DARK, GREY)); put(G("shoes", DARK)); put(G("belt", DARK, LIGHTG));
    if (kind == "tech" || kind == "terminal") put(G("spectacles", DARK));
  }
  return C;
}
// a settlement's folk (sim/settlements.h): their people's cloth colours (data/space/settlements.json "cloth"), cut by
// what they do: the leader in a long robe, the innkeeper and the alchemist aproned, the smith in a leather apron and
// gloves, the trader in a laced shirt and a wide hat, the storekeeper in a smock and cap, the shrine's keeper robed and
// hooded, the scholar robed, the guards in tunics (their iron over them), the rest in tunics, shirts and skirts
std::array<Garment, CL_COUNT> settleOutfit(const std::string& role, u32 seed, const json& cloth) {
  std::array<Garment, CL_COUNT> C{};
  auto put = [&](const Garment& g) { if (g.slot() >= 0) C[g.slot()] = g; };
  static std::vector<std::string> keep;   // (the colours' strings live as long as the looks)
  auto col = [&](int i) -> const char* {
    const std::string c = cloth.is_array() && !cloth.empty() ? cloth[(size_t)i % cloth.size()].get<std::string>() : std::string("#7a5a3a");
    for (const std::string& k : keep) if (k == c) return k.c_str();
    keep.push_back(c); return keep.back().c_str();
  };
  const u32 h = hash32((i32)seed, 11, 13, 17);
  const char* a = col((int)(h % 4)); const char* b = col((int)((h >> 3) % 4)); const char* lt = col((int)((h >> 6) % 4));
  constexpr const char* LEATHER = "#5a3a22"; constexpr const char* LINEN = "#d8ccb0"; constexpr const char* DARKB = "#2e2a26";
  if (role == "leader") { put(G("tunic", LINEN)); put(G("robe", a, b, "#c8a040")); put(G("shoes", DARKB)); put(G("belt", LEATHER, "#c8a040")); }
  else if (role == "innkeeper") { put(G("workshirt", LINEN, a)); put(G("trousers", b)); put(G("apron", "#e8e0cc", LEATHER)); put(G("shoes", DARKB)); }
  else if (role == "smith") { put(G("tunic", DARKB)); put(G("trousers", LEATHER)); put(G("apron", LEATHER, DARKB)); put(G("gloves", LEATHER)); put(G("tallboots", DARKB)); }
  else if (role == "trader") { put(G("laced", LINEN, a)); put(G("trousers", b)); put(G("tallboots", LEATHER)); put(G("belt", LEATHER, "#c8a040")); if (h & 8) put(G("widehat", a)); }
  else if (role == "keeper") { put(G("smock", a)); put(G("breeches", LEATHER)); put(G("shoes", DARKB)); put(G("cap", b)); }
  else if (role == "priest") { put(G("robe", LINEN, a, a)); put(G("hood", LINEN)); put(G("shoes", DARKB)); }
  else if (role == "alchemist") { put(G("longshirt", lt)); put(G("trousers", DARKB)); put(G("apron", "#4e6a3a", LEATHER)); put(G("shoes", DARKB)); put(G("spectacles", DARKB)); }
  else if (role == "mage") { put(G("longshirt", LINEN)); put(G("robe", "#3a3a7a", a, "#c8a040")); put(G("shoes", DARKB)); if (h & 4) put(G("hood", "#3a3a7a")); }
  else if (role == "guard") { put(G("tunic", a)); put(G("trousers", DARKB)); put(G("tallboots", LEATHER)); put(G("belt", LEATHER, "#a0a0a0")); }
  else {
    put(G((h & 1) ? "tunic" : (h & 2) ? "longshirt" : "smock", a, b));
    if ((h >> 4) % 3 == 0) put(G("longskirt", b)); else put(G((h & 32) ? "trousers" : "breeches", b, DARKB));
    put(G("shoes", DARKB));
    if ((h >> 7) % 4 == 0) put(G("straw", "#c8a860"));
    if ((h >> 9) % 5 == 0) put(G("scarf", lt));
  }
  return C;
}
}  // namespace

std::string folkSkinRef(const json& F) {
  static std::unordered_set<std::string> made;
  const u32 seed = F.value("s", 0u);
  const std::string kind = F.value("k", std::string("traveller"));
  const auto& P = lookPeoples();
  int pi = P.empty() ? 0 : (int)((u32)F.value("pi", 0) % P.size());
  const std::string pk = F.value("pk", std::string());   // (a settlement's folk name their people)
  if (!pk.empty()) for (size_t i = 0; i < P.size(); i++) if (pk == P[i].key) pi = (int)i;
  const std::string ref = "folk:" + std::to_string(seed) + ":" + std::to_string(pi) + ":" + kind;
  if (made.count(ref)) return ref;
  CharLook L = ccNewLook(seed);
  if (!P.empty()) ccApplyPeople(L, P[pi].key);
  L.clothes = kind.rfind("settle_", 0) == 0 ? settleOutfit(kind.substr(7), seed, F.value("cl", json())) : outfit(kind, seed);
  SkinImage img;
  ccPaintSkin(L, img);
  dressSkin(img, L.clothes);
  registerSkin(ref, img);
  made.insert(ref);
  return ref;
}

} // namespace dq
