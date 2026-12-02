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
}  // namespace

std::string folkSkinRef(const json& F) {
  static std::unordered_set<std::string> made;
  const u32 seed = F.value("s", 0u);
  const std::string kind = F.value("k", std::string("traveller"));
  const auto& P = lookPeoples();
  const int pi = P.empty() ? 0 : (int)((u32)F.value("pi", 0) % P.size());
  const std::string ref = "folk:" + std::to_string(seed) + ":" + std::to_string(pi) + ":" + kind;
  if (made.count(ref)) return ref;
  CharLook L = ccNewLook(seed);
  if (!P.empty()) ccApplyPeople(L, P[pi].key);
  L.clothes = outfit(kind, seed);
  SkinImage img;
  ccPaintSkin(L, img);
  dressSkin(img, L.clothes);
  registerSkin(ref, img);
  made.insert(ref);
  return ref;
}

} // namespace dq
