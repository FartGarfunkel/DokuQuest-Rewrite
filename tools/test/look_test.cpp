// tools/test/look_test.cpp — headless checks for the character's look record and its clothes (assets/char_creator.h
// version 2, sim/clothing.h, assets/garment_paint.h): a new look's defaults, the record saved and read back unchanged (the
// body's sculpt, the face, the hair, the extras, the underwear and the creation clothes), an older character's outfit
// turned into creation clothes, a character file's made body (in underwear) and what others see (dressed), the clothing
// items, the layers' order and what hides what, and the compositor painting the clothes and their shapes.
// No GL. Run: ./build/test_look [--userdir dir] (exit code = failures)
#include "assets/char_creator.h"
#include "assets/garment_paint.h"
#include "sim/clothing.h"
#include "sim/inv_ops.h"
#include "sim/player.h"
#include "core/registry.h"
#include "assets/suit_model.h"
#include "assets/look_parts.h"
#include "render/char_layer.h"
#include "assets/char_lowpoly.h"
#include "assets/tileset.h"
#include "assets/pack_armor.h"
#include "core/init.h"
#include "ui/visor_hud.h"
#include <cstdio>
#include <cmath>

using namespace dq;
static int fails = 0, passes = 0;
#define CHECK(c, ...) do { if (c) { printf("  ok   " __VA_ARGS__); passes++; } else { printf("  FAIL " __VA_ARGS__); fails++; } printf("\n"); } while (0)

static int diff(const u8* a, const u8* b) { return std::abs(a[0] - b[0]) + std::abs(a[1] - b[1]) + std::abs(a[2] - b[2]); }
static vec3 hexv(const std::string& h) { unsigned v = (unsigned)std::strtoul(h.c_str() + 1, nullptr, 16); return vec3((v >> 16) & 255, (v >> 8) & 255, v & 255); }
// a texel of a strongly coloured cloth (shaded, folded and grained as the pack's are): which channel leads
static int lead(const u8* p) { return p[0] > p[1] + 25 && p[0] > p[2] + 25 ? 0 : p[1] > p[0] + 25 && p[1] > p[2] + 25 ? 1 : p[2] > p[0] + 25 && p[2] > p[1] + 25 ? 2 : -1; }
static bool near(const u8* p, const std::string& hex, float tol = 40) { vec3 c = hexv(hex); return std::fabs(p[0] - c.x) + std::fabs(p[1] - c.y) + std::fabs(p[2] - c.z) < tol; }

static void checkDefaults() {
  printf("defaults\n");
  CharLook old;
  CHECK(old.version == 1, "a look made the old way is version 1 (its outfit painted in)");
  CharLook L = ccNewLook(42u);
  CHECK(L.version == 2, "a new look is version 2");
  bool any = false; for (auto& g : L.clothes) any |= !g.empty();
  CHECK(any && !L.kit.empty(), "it comes dressed in a starting kit (%s)", L.kit.c_str());
  CHECK(!L.underwear.empty() && L.underCol.size() == 7, "it wears underwear (%s, %s)", L.underwear.c_str(), L.underCol.c_str());
  CHECK(L.hat == "none" && !L.hood && L.eyewear == "none", "its hat, hood and eyewear are clothes, not paint");
  CharLook L2 = ccNewLook(42u);
  CHECK(L2.toJson() == L.toJson(), "the same seed gives the same look");
  int kits = (int)startKits().size(), cuts = (int)garmentCuts().size();
  CHECK(kits >= 8 && cuts >= 45, "%d starting kits, %d cuts", kits, cuts);
  for (int s = 0; s < CL_COUNT; s++) CHECK(!garmentCutsFor(s).empty(), "the %s slot has cuts to pick at creation", clothSlotKey(s));
  for (auto& k : startKits()) for (auto& g : k.pieces) if (g.slot() < 0) CHECK(false, "kit %s: %s is a cut", k.key, g.cut.c_str());
  CHECK(ccList2("hair2").size() >= 30 && ccList2("eyes2").size() >= 10 && ccList2("brows2").size() >= 8 && ccList2("nose").size() >= 7 && ccList2("mouth2").size() >= 8,
        "the face and hair lists are long (%zu hair, %zu eyes)", ccList2("hair2").size(), ccList2("eyes2").size());
  CHECK(ccPalette("skin2").size() >= 24 && ccPalette("hair2").size() >= 36 && ccPalette("eye2").size() >= 20, "24 skin tones, 36 hair colours, 20 eye colours");
}

static void checkRoundTrip() {
  printf("the look record saved and read back\n");
  CharLook L = ccNewLook(7u, "f");
  L.noseShape = "hooked"; L.cheeks = "high"; L.age = "weathered"; L.hairTips = "#40c0d0"; L.pattern = "spots"; L.patternCol = "#123456";
  L.underwear = "onepiece"; L.underCol = "#5a7a9a"; L.browCol = "#202020"; L.lipCol = "#a04a4a"; L.markCol = "#3a6ac0"; L.marks = "stripes";
  L.eyes = "almond"; L.brows = "arched"; L.mouth = "smirk"; L.hair = "halfup"; L.beard = "none";
  L.shape.shoulders = 1.1f; L.shape.waist = 0.9f; L.shape.hips = 1.15f; L.shape.chest = 1.05f; L.shape.arms = 0.95f; L.shape.thighs = 1.2f; L.shape.height = 1.07f;
  Garment coat = makeGarment("longcoat"); coat.cols = {"#112233", "#445566", "#778899"};
  L.clothes[CL_COAT] = coat;
  L.clothes[CL_FACE] = makeGarment("goggles");
  const json j = L.toJson();
  CharLook R = CharLook::fromJson(j);
  CHECK(R.version == 2, "the version");
  CHECK(R.noseShape == "hooked" && R.cheeks == "high" && R.age == "weathered" && R.browCol == "#202020" && R.lipCol == "#a04a4a" && R.markCol == "#3a6ac0",
        "the face: nose, cheeks, age, brow, lip and mark colours");
  CHECK(R.eyes == "almond" && R.brows == "arched" && R.mouth == "smirk" && R.marks == "stripes", "eyes, brows, mouth, marks");
  CHECK(R.hair == "halfup" && R.hairTips == "#40c0d0", "the hair and its tips");
  CHECK(R.pattern == "spots" && R.patternCol == "#123456", "the skin's pattern");
  CHECK(R.underwear == "onepiece" && R.underCol == "#5a7a9a", "the underwear");
  bool same = true; for (int i = 0; i < CL_COUNT; i++) same &= R.clothes[i] == L.clothes[i];
  CHECK(same, "every creation garment, cut and colours");
  CHECK(R.clothes[CL_COAT].cols[2] == "#778899", "a garment's own colours");
  CHECK(std::fabs(R.shape.shoulders - 1.1f) < 1e-4f && std::fabs(R.shape.waist - 0.9f) < 1e-4f && std::fabs(R.shape.hips - 1.15f) < 1e-4f &&
        std::fabs(R.shape.thighs - 1.2f) < 1e-4f && std::fabs(R.shape.height - 1.07f) < 1e-4f, "the body's sculpt");
  CHECK(R.toJson() == j, "read and written again, the record is the same");
  // a body shape with no sculpt keeps the older record (older games read it)
  CHECK(!BodyShape().toJson().contains("waist"), "an unsculpted body writes only the older keys");
  // a broken record: unknown cuts and slots are dropped, not kept
  json bad = j; bad["clothes"]["shirt"] = {{"cut", "no_such_cut"}}; bad["clothes"]["nowhere"] = makeGarment("tunic").toJson(); bad["clothes"]["legs"] = makeGarment("tunic").toJson();
  CharLook B = CharLook::fromJson(bad);
  CHECK(B.clothes[CL_SHIRT].empty() && B.clothes[CL_LEGS].empty(), "an unknown cut, or a cut in the wrong slot, is dropped");
  bad["underwear"] = "nothing"; CHECK(CharLook::fromJson(bad).underwear == "smalls", "an unknown underwear becomes smalls (never bare)");
}

static void checkOldMapping() {
  printf("an older character's outfit as creation clothes\n");
  json v1 = {{"species", "human"}, {"sex", "m"}, {"outfit", "traveller"}, {"cols", {"#7a6a4a", "#5a7a5a", "#4a4a3a", "#3a2414"}}, {"shoes", "tall"},
             {"belt", "plain"}, {"hat", "straw"}, {"gloves", "leather"}, {"eyewear", "glasses"}, {"neck", "scarf"}, {"hair", "short"}};
  CharLook L = CharLook::fromJson(v1);
  CHECK(L.version == 1 && L.outfit == "traveller", "read as it was: version 1, its outfit painted in");
  SkinImage before; ccPaintSkin(L, before);
  ccClothesFromOutfit(L);
  CHECK(L.version == 2, "turned into version 2");
  CHECK(L.clothes[CL_SHIRT].cut == "tunic" && L.clothes[CL_SHIRT].cols[0] == "#7a6a4a", "the traveller's tunic, in the outfit's main colour");
  CHECK(L.clothes[CL_LEGS].cut == "trousers" && L.clothes[CL_LEGS].cols[0] == "#4a4a3a", "trousers in the outfit's legs colour");
  CHECK(L.clothes[CL_FEET].cut == "tallboots" && L.clothes[CL_FEET].cols[0] == "#3a2414", "tall boots in its boots colour");
  CHECK(L.clothes[CL_WAIST].cut == "belt" && L.clothes[CL_HEAD].cut == "straw" && L.clothes[CL_HANDS].cut == "gloves", "the belt, the straw hat, the gloves");
  CHECK(L.clothes[CL_FACE].cut == "spectacles" && L.clothes[CL_NECK].cut == "scarf", "the spectacles, the scarf");
  CHECK(L.hat == "none" && L.eyewear == "none", "no hat or eyewear left painted on");
  CHECK(L.hair == "short" && L.species == "human", "the face and hair are kept");
  json dress = {{"outfit", "dress"}, {"sex", "f"}}; CharLook D = CharLook::fromJson(dress); ccClothesFromOutfit(D);
  CHECK(D.clothes[CL_LEGS].cut == "longskirt" && D.underwear == "band", "a dress: a long skirt, and a chest band under it");
  json robe = {{"outfit", "archrobe"}}; CharLook Rb = CharLook::fromJson(robe); ccClothesFromOutfit(Rb);
  CHECK(Rb.clothes[CL_COAT].cut == "robe", "a wizard's robe: a robe");
  for (auto& o : ccOutfits()) { CharLook X = CharLook::fromJson(json{{"outfit", o.key}}); ccClothesFromOutfit(X); bool any = !X.clothes[CL_SHIRT].empty() || !X.clothes[CL_COAT].empty(); if (!any) CHECK(false, "outfit %s maps to something worn", o.key.c_str()); }
  CHECK(true, "every one of the %zu old outfits maps to clothes", ccOutfits().size());
  // dressed in its new clothes it still looks like itself: the torso's front in the tunic's colour as the old paint had it
  SkinImage after; ccPaintSkin(L, after);
  const u8* a = before.at(22, 24); const u8* b = after.at(22, 24);
  CHECK(diff(a, b) < 60, "the torso reads the same colour before and after (%d)", diff(a, b));
}

static void checkFiles() {
  printf("character files\n");
  CharLook L = ccNewLook(99u);
  ccApplyKit(L, "miner");
  SkinImage dressed; ccPaintSkin(L, dressed);
  CHECK(saveCharacter("LookTest", L, dressed), "saved");
  invalidateCharacter();
  auto spec = resolveCharacter("creator:LookTest");
  CHECK(spec->baseBody, "a version 2 character is drawn from its made body");
  bool same = true; for (int i = 0; i < CL_COUNT; i++) same &= spec->creation[(size_t)i] == L.clothes[(size_t)i];
  CHECK(same, "with the clothes it was made in to hand out");
  SkinImage base; ccPaintBase(L, base);
  CHECK(spec->skin.px == base.px, "its skin is the body in underwear");
  CHECK(diff(base.at(22, 24), dressed.at(22, 24)) > 30, "the body under the shirt differs from the shirt");
  json pay = skinPayload("creator:LookTest");
  SkinImage net; auto png = base64Decode(pay.value("png", std::string()));
  CHECK(loadSkinPngData(png.data(), png.size(), net) && diff(net.at(22, 24), dressed.at(22, 24)) < 8, "others see it dressed in its creation clothes");
  // an older file (version 1) keeps its painted skin and hands out nothing
  CharLook O = CharLook::fromJson(json{{"outfit", "noble"}});
  SkinImage os; ccPaintSkin(O, os);
  saveCharacter("LookOld", O, os); invalidateCharacter();
  auto so = resolveCharacter("creator:LookOld");
  CHECK(!so->baseBody && so->skin.px == os.px, "an older character keeps its painted outfit as it was");
}

static void checkItems() {
  printf("clothing items\n");
  int missing = 0;
  for (auto& c : garmentCuts()) {
    const ItemDef* d = reg().item(garmentItemKey(c.key));
    if (!d || garmentItemSlot(d) != c.slot || d->maxStack != 1) { missing++; printf("    no item for %s\n", c.key); }
  }
  CHECK(missing == 0, "every cut is an item worn in its slot (homespun_<cut>, one to a stack)");
  Garment g = makeGarment("tunic");
  ItemStack s = garmentStack(g);
  CHECK(s.id == "homespun_tunic" && s.tag.is_null(), "a garment in its own colours: the plain item");
  g.cols[0] = "#ff0000";
  s = garmentStack(g);
  CHECK(s.tag.is_object() && garmentOfStack(s) == g, "a recoloured one carries its colours on its tag and reads back the same");
  CHECK(garmentOfStack(ItemStack("stone", 1)).empty() && garmentOfStack(ItemStack()).empty(), "anything else is no garment");
  std::vector<ItemStack> worn(CL_COUNT);
  worn[CL_SHIRT] = garmentStack(g); worn[CL_LEGS] = garmentStack(makeGarment("tunic"));   // (a shirt in the legs slot isn't worn there)
  auto ga = garmentsOf(worn);
  CHECK(ga[CL_SHIRT] == g && ga[CL_LEGS].empty(), "what's worn: each slot only its own kind");
}

static void checkLayers() {
  printf("the layers: their order, what hides what\n");
  WornSet w;
  w.clothes[CL_SHIRT] = makeGarment("tunic"); w.clothes[CL_COAT] = makeGarment("longcoat"); w.clothes[CL_LEGS] = makeGarment("trousers");
  w.clothes[CL_FEET] = makeGarment("boots"); w.clothes[CL_HEAD] = makeGarment("hood"); w.clothes[CL_SOCKS] = makeGarment("socks");
  w.clothes[CL_NECK] = makeGarment("scarf"); w.clothes[CL_HANDS] = makeGarment("gloves"); w.clothes[CL_FACE] = makeGarment("spectacles");
  auto L = wornLayers(w);
  std::string order;
  for (auto& l : L) order += (order.empty() ? "" : " ") + (l.kind == LayerKind::Cloth ? std::string(clothSlotKey(l.slot)) : l.what);
  CHECK(order == "body underwear socks legs shirt hands feet waist coat neck face head helmet chestplate leggings boots suit helmet suit suit boots",
        "drawn from the skin out: %s", order.c_str());
  auto at = [&](const std::vector<WornLayer>& v, LayerKind k, int slot) { for (auto& l : v) if (l.kind == k && l.slot == slot) return l; return WornLayer{k, slot, "", false, "?", false}; };
  CHECK(at(L, LayerKind::Cloth, CL_SHIRT).shown && at(L, LayerKind::Cloth, CL_COAT).shown && at(L, LayerKind::Cloth, CL_HEAD).shown, "nothing over them: all shown");
  CHECK(!at(L, LayerKind::Cloth, CL_WAIST).shown, "an empty slot shows nothing");
  // armour over the clothes
  WornSet a = w; a.armour = {true, true, true, true};
  auto A = wornLayers(a);
  auto sh = at(A, LayerKind::Cloth, CL_SHIRT), co = at(A, LayerKind::Cloth, CL_COAT), hd = at(A, LayerKind::Cloth, CL_HEAD), ft = at(A, LayerKind::Cloth, CL_FEET);
  CHECK(!sh.shown && sh.hiddenBy == "chestplate", "the chestplate hides the shirt");
  CHECK(!co.shown && co.hiddenBy == "chestplate" && co.shapeShown, "... and the long coat, but its tails still hang below the plate");
  CHECK(!at(A, LayerKind::Cloth, CL_LEGS).shown && at(A, LayerKind::Cloth, CL_LEGS).hiddenBy == "leggings", "leggings hide the trousers");
  CHECK(!hd.shown && !hd.shapeShown && hd.hiddenBy == "helmet", "a helmet hides the hood, its shape too");
  CHECK(!at(A, LayerKind::Cloth, CL_FACE).shown, "a helmet hides the spectacles");
  CHECK(!ft.shown && ft.hiddenBy == "boots", "boots armour hides the boots");
  CHECK(at(A, LayerKind::Cloth, CL_NECK).shown && at(A, LayerKind::Cloth, CL_HANDS).shown, "a scarf over the plate and the gloves still show");
  CHECK(at(A, LayerKind::Underwear, -1).shown, "the underwear shows at the armour's edges");
  // the suit over everything
  WornSet s = a; s.suit = {true, true, true};
  auto S = wornLayers(s);
  bool allHidden = true;
  for (int i = 0; i < CL_COUNT; i++) { auto l = at(S, LayerKind::Cloth, i); if (!w.clothes[i].empty() && (l.shown || l.shapeShown)) allHidden = false; }
  CHECK(allHidden, "the suit hides every piece of clothing and its shapes");
  CHECK(!at(S, LayerKind::Armour, 1).shown && at(S, LayerKind::Armour, 1).hiddenBy == "suit", "the suit hides the chestplate");
  CHECK(!at(S, LayerKind::Armour, 0).shown && at(S, LayerKind::Armour, 0).hiddenBy == "suit helmet", "its helmet hides the helmet");
  CHECK(!at(S, LayerKind::Armour, 3).shown && at(S, LayerKind::Armour, 3).hiddenBy == "suit boots", "its boots hide the boots");
  CHECK(!at(S, LayerKind::Underwear, -1).shown && at(S, LayerKind::Suit, 1).shown, "the suit hides the underwear and shows itself");
  // the suit without its helmet: a hood still shows, its shape too
  WornSet s2 = w; s2.suit = {false, true, false};
  CHECK(clothLayer(s2, CL_HEAD).shown && clothLayer(s2, CL_HEAD).shapeShown && !clothLayer(s2, CL_SHIRT).shown, "the suit alone: the hood shows, the shirt doesn't");
  // clothes over clothes
  WornSet r; r.clothes[CL_SOCKS] = makeGarment("socks"); r.clothes[CL_LEGS] = makeGarment("longskirt");
  CHECK(!clothLayer(r, CL_SOCKS).shown, "a long skirt hides the socks");
}

static void checkCompositor() {
  printf("the compositor\n");
  CharLook L = ccNewLook(5u);
  L.clothes = {}; L.underCol = "#3a4a6a"; L.underwear = "smalls";
  SkinImage base; ccPaintBase(L, base);
  SkinImage d = base;
  std::array<Garment, CL_COUNT> none{};
  dressSkin(d, none);
  CHECK(d.px == base.px, "nothing worn: the skin as it was");
  std::array<Garment, CL_COUNT> c{};
  c[CL_SHIRT] = makeGarment("tunic"); c[CL_SHIRT].cols[0] = "#20c020";
  c[CL_LEGS] = makeGarment("trousers"); c[CL_LEGS].cols[0] = "#2020c0";
  c[CL_FEET] = makeGarment("boots"); c[CL_FEET].cols[0] = "#c02020";
  c[CL_HEAD] = makeGarment("hood"); c[CL_HEAD].cols[0] = "#c0c020";
  c[CL_COAT] = makeGarment("jacket"); c[CL_COAT].cols[0] = "#20c0c0";
  d = base; dressSkin(d, c);
  CHECK(lead(d.at(21, 24)) == 1, "the shirt on the torso's front (skin layer)");
  CHECK(lead(d.at(4, 26)) == 2 && lead(d.at(5, 22)) == 2, "trousers down the leg");
  CHECK(lead(d.at(2, 29)) == 0 && lead(d.at(2, 30)) == 0, "boots at the foot");
  CHECK(d.at(17, 38)[3] == 255 && d.at(17, 38)[2] > d.at(17, 38)[0] + 40 && d.at(17, 38)[1] > d.at(17, 38)[0] + 40, "the jacket on the outer layer");
  CHECK(d.at(23, 38)[3] == 0 || !near(d.at(23, 38), "#20c0c0", 30), "open down the front: the shirt shows through");
  auto G = gearRead(d.px.data());
  CHECK(G && G->hood && G->outfit.empty(), "the hood's shape goes into the 3D look");
  WornSet s; s.suit = {true, true, true};
  SkinImage ds = base; dressSkin(ds, c, &s);
  auto GS = gearRead(ds.px.data());
  CHECK(GS && !GS->hood, "under the suit's helmet the hood's shape is left out");
  c[CL_LEGS] = makeGarment("longskirt"); c[CL_COAT] = makeGarment("robe");
  SkinImage dr = base; dressSkin(dr, c);
  auto GR = gearRead(dr.px.data());
  CHECK(GR && GR->robe && GR->skirt == 2, "a robe and a long skirt hang as shapes");
  // the 3D look survives a write and a read with the clothes' shapes in it
  GearLook g; g.skirt = 1; g.coatTails = true; g.mantle = true; g.hat = "wide";
  SkinImage t = base; gearWrite(t.px.data(), g);
  auto gr = gearRead(t.px.data());
  CHECK(gr && gr->skirt == 1 && gr->coatTails && gr->mantle && gr->hat == "wide", "skirts, coat tails, a mantle and the wide hat are carried in the skin");
  // the underwear: always on the made body
  CHECK(near(base.at(22, 31), "#3a4a6a", 50) && !near(base.at(22, 22), "#3a4a6a", 50), "the underwear covers the hips, the chest is bare");
  // a garment alone: a picture clear where it doesn't cover
  SkinImage pic = garmentPicture(makeGarment("boots"));
  CHECK(pic.at(4, 31)[3] == 255 && pic.at(22, 24)[3] == 0, "a garment's own picture: the boots, nothing else");
}

static void checkSuit() {
  printf("the space suit's pieces\n");
  TileSet ts;   // (no pictures: the pieces fall back to their colours)
  int looks = 0;
  for (auto& it : reg().items) {
    if (!it.props.contains("suit") || !it.props["suit"].is_object()) continue;
    const std::string look = it.props["suit"].value("look", std::string());
    if (look.empty()) continue;
    if (!suitModelLook(look)) CHECK(false, "suit %s has a model look (%s)", it.key.c_str(), look.c_str());
    looks++;
  }
  CHECK(looks >= 15, "every suit piece's look has its model (%d pieces)", looks);
  for (const char* look : {"patchwork", "voidwalker", "pathfinder", "deepfarer", "starborn"}) {
    size_t tris = 0; bool all = true;
    for (const char* pc : {"helmet", "collar", "chest", "pack", "belt", "shoulder", "elbow", "cuff", "knee", "bootcuff"}) {
      VoxelModel m;
      const bool ok = buildSuitPiece(look, pc, 4, ts, m) && !m.data.verts.empty();
      all &= ok; tris += m.data.verts.size() / 2;
      if (std::string(look) == "patchwork") printf("    %s: %zu triangles\n", pc, m.data.verts.size() / 2);
    }
    CHECK(all && tris < 3000, "%s: every piece builds (%zu triangles, each drawn once or twice)", look, tris);
  }
  VoxelModel h;
  buildSuitPiece("patchwork", "helmet", 4, ts, h);
  int glass = 0, glassFront = 0, glow = 0;
  for (auto& v : h.data.verts) {
    if ((v.nao & 7) == 6) continue;
    const u8 a = (u8)(v.rgba >> 24);
    const vec3 p = h.frame.toModel(vec3(v.x, v.y, v.z));
    if (a == VOXEL_GLASS) { glass++; if (p.z < -3.5f && p.y > -0.5f && p.y < 9.f) glassFront++; }
    if (a == VOXEL_GLOW) glow++;
  }
  CHECK(glass > 0 && glassFront == glass, "the helmet's visor is clear glass, all of it across the front of the face (%d)", glass);
  CHECK(glow > 0, "a lamp and a light glow on the helmet");
  vec3 lo(1e9f), hi(-1e9f);
  for (auto& v : h.data.verts) { const vec3 p = h.frame.toModel(vec3(v.x, v.y, v.z)); lo = glm::min(lo, p); hi = glm::max(hi, p); }
  CHECK(lo.x < -5.6f && hi.x > 5.6f && lo.z < -5.6f && hi.y > 10.f && lo.y < 0.f, "the helmet's bowl stands round the whole head (%.1f..%.1f across, up to %.1f)", lo.x, hi.x, hi.y);
  VoxelModel c;
  buildSuitPiece("patchwork", "chest", 4, ts, c);
  int lights = 0; for (auto& v : c.data.verts) if ((v.nao & 7) != 6 && (u8)(v.rgba >> 24) == VOXEL_GLOW) lights++;
  CHECK(lights >= 3 * 4, "the chest unit's three lights glow");
  CHECK(!buildSuitPiece("nosuch", "helmet", 4, ts, c) && !buildSuitPiece("patchwork", "nosuch", 4, ts, c), "unknown looks and pieces build nothing");
  CHECK(suitGloveColour("patchwork") != 0, "a sealed suit's hands are gloved");
}

static void checkWearing() {
  printf("putting clothes and the suit on and taking them off (the inventory)\n");
  Player p;
  CHECK(p.clothes.size() == CL_COUNT && p.suit.size() == 3, "a player has ten clothing slots and the suit's three");
  InvSession S(p, nullptr, InvOpen(), false);
  Garment shirt = makeGarment("laced"); shirt.cols[0] = "#123456";
  p.inv[0] = garmentStack(shirt); p.inv[1] = ItemStack("patchwork_suit", 1); p.inv[2] = ItemStack("patchwork_helmet", 1); p.inv[3] = garmentStack(makeGarment("boots"));
  S.refresh();
  CHECK(S.accepts(Grp::Clothes, CL_SHIRT, p.inv[0]) && !S.accepts(Grp::Clothes, CL_LEGS, p.inv[0]) && !S.accepts(Grp::Clothes, CL_SHIRT, p.inv[1]),
        "a shirt fits the shirt slot only; a suit isn't clothes");
  CHECK(S.accepts(Grp::Suit, 1, p.inv[1]) && !S.accepts(Grp::Suit, 0, p.inv[1]) && S.accepts(Grp::Suit, 0, p.inv[2]), "the suit and its helmet fit their own slots");
  for (int i = 0; i < 4; i++) S.slotClick(Grp::Main, i, false, true);   // shift: put on
  CHECK(garmentOfStack(p.clothes[CL_SHIRT]) == shirt && p.inv[0].empty(), "shift puts the shirt on, its colours kept");
  CHECK(p.clothes[CL_FEET].id == "homespun_boots", "... the boots in the feet slot");
  CHECK(p.suit[1].id == "patchwork_suit" && p.suit[0].id == "patchwork_helmet", "... the suit and its helmet on");
  S.slotClick(Grp::Suit, 1, false, true); S.slotClick(Grp::Suit, 0, false, true); S.slotClick(Grp::Clothes, CL_SHIRT, false, true);
  bool back = false, suitBack = false;
  for (auto& st : p.inv) { if (garmentOfStack(st) == shirt) back = true; if (st.id == "patchwork_suit") suitBack = true; }
  CHECK(p.suit[1].empty() && p.suit[0].empty() && suitBack, "the suit taken off, back in the bag");
  CHECK(p.clothes[CL_SHIRT].empty() && back, "the shirt taken off, back in the bag with its colours");
  // saved and loaded, the clothes stay on
  json j = p.save();
  Player q; q.load(j);
  CHECK(q.clothes[CL_FEET].id == "homespun_boots" && q.clothes.size() == CL_COUNT, "worn clothes are saved with the player");
  p.clothesSet = true; Player r; r.load(p.save());
  CHECK(r.clothesSet && !Player().clothesSet, "and whether the starting clothes were handed out");
}

// the owner's rules for a made character: the base body stays plain (nothing found in its pixels), only what was chosen
// is added, once; hair keeps its length and lies outside the back; everything on the head fits inside the suit's helmet
static float bowlR(float y) {   // the suit helmet's bowl (assets/suit_model.cpp), its panels' middles
  const float R[][2] = {{-1.2f, 4.8f}, {0.1f, 5.45f}, {2.4f, 5.85f}, {5.8f, 5.85f}, {8.3f, 5.2f}, {9.8f, 3.6f}, {10.5f, 1.3f}};
  if (y <= R[0][0]) return R[0][1] * 0.966f;
  for (int i = 1; i < 7; i++) if (y <= R[i][0]) return (R[i - 1][1] + (R[i][1] - R[i - 1][1]) * (y - R[i - 1][0]) / (R[i][0] - R[i - 1][0])) * 0.966f;
  return 0;
}
static void checkParts() {
  printf("a made character's parts\n");
  // the peoples: the three gone, the references' kinds in
  for (const char* gone : {"orc", "tiefling", "dragonborn"}) CHECK(!lookPeople(gone), "%s is no longer offered", gone);
  CHECK(lookPeoples().size() >= 13 && lookPeople("plumed") && lookPeople("leafkin") && lookPeople("finfolk") && lookPeople("vulpin") && lookPeople("automaton"),
        "%zu peoples, bird, plant, sea, fox and made folk among them", lookPeoples().size());
  CHECK(lookHairStyles().size() >= 45 && lookBeards().size() >= 15 && lookEars().size() >= 10 && lookMuzzles().size() >= 7, "%zu hair styles, %zu beards, %zu ears, %zu muzzles",
        lookHairStyles().size(), lookBeards().size(), lookEars().size(), lookMuzzles().size());
  // an older character of a people no longer offered: the human body, its features kept as parts
  CharLook O = CharLook::fromJson(json{{"species", "dragonborn"}, {"snout", true}, {"tail", true}, {"scales", true}});
  ccClothesFromOutfit(O);
  CHECK(O.species == "human" && O.muzzle == "snout" && O.tailKind == "thick", "an older dragon-folk character keeps its snout and tail as parts");
  // the record in the skin, written and read back
  CharLook L = ccNewLook(11u); ccApplyPeople(L, "vulpin"); L.beard = "goatee"; L.hair = "long";
  LookParts P = ccLookParts(L);
  SkinImage s; lookPartsWrite(s.px.data(), P);
  auto R = lookPartsRead(s.px.data());
  CHECK(R && *R == P, "the parts record goes into the skin and comes back the same");
  CHECK(lookHairStyles()[P.hair].key == std::string("long") && lookEars()[P.ears].key == std::string("fox") && lookMuzzles()[P.muzzle].key == std::string("fox"),
        "the fox folk's ears and muzzle, the long hair chosen");
  CHECK(!lookPartsRead(paintDefaultSkin().px.data()), "a plain skin carries none");
  // the base body: nothing found in it, the feet bare
  CharLook B = ccNewLook(12u); B.hair = "long"; B.beard = "full"; B.clothes = {};
  SkinImage base; ccPaintBase(B, base);
  LowPolyBody LB; buildLowPolyBody(base, B.shape, LB);
  CHECK(!LB.hair && !LB.beard && LB.hatBrim < 0, "a made head is never read for hair, a beard or a hat (its pixels make no pieces)");
  CHECK(LB.bootRows[0] == 0 && LB.bootRows[1] == 0, "in underwear the feet are bare (no boot found)");
  auto G = gearRead(base.px.data());
  CHECK(G && G->hair == "bald" && G->beard == "none" && G->ears == "round" && !G->snout && !G->tail, "its 3D look adds no hair, beard, ears or muzzle (no doubles)");
  SkinImage booted = base; std::array<Garment, CL_COUNT> c{}; c[CL_FEET] = makeGarment("boots"); c[CL_WAIST] = makeGarment("belt");
  dressSkin(booted, c);
  LowPolyBody LB2; buildLowPolyBody(booted, B.shape, LB2);
  auto RB = lookPartsRead(booted.px.data());
  CHECK(LB2.bootRows[0] == 4 && RB && RB->belt == 1, "boots put on are boots; a belt put on is a belt piece");
  WornSet suit; suit.suit = {true, true, true};
  SkinImage suited = base; dressSkin(suited, c, &suit);
  CHECK(lookPartsRead(suited.px.data())->belt == 0, "under the suit the belt is left off");
  // every hair, beard, ear and muzzle: painted, the hair's length kept, inside the helmet when it's on
  int outside = 0, badLen = 0, intoBack = 0, untex = 0, underHat = 0;
  std::string worst;
  for (size_t h = 0; h < lookHairStyles().size(); h++) {
    LookParts Q; Q.hair = (u8)h; Q.beard = (u8)(h % lookBeards().size()); Q.ears = (u8)(h % lookEars().size()); Q.muzzle = (u8)(h % lookMuzzles().size());
    const auto free = lookPartGeometry(Q, 4, PF_FREE), hat = lookPartGeometry(Q, 4, PF_HAT), helm = lookPartGeometry(Q, 4, PF_SUIT);
    if (!free.textured || !helm.textured) untex++;
    const int len = lookHairStyles()[h].length;
    Q.beard = 0; Q.ears = 0; Q.muzzle = 0;
    const auto hairOnly = lookPartGeometry(Q, 4, PF_FREE);
    if (len == 0 && hairOnly.points.count("head")) for (auto& p : hairOnly.points.at("head")) if (p.y < 2.0f && std::string(lookHairStyles()[h].key) != "antenna") { badLen++; worst = lookHairStyles()[h].key; break; }
    if (len == 0 && hairOnly.points.count("body")) { badLen++; worst = lookHairStyles()[h].key; }
    if (hairOnly.points.count("body")) for (auto& p : hairOnly.points.at("body")) if (p.z < 3.0f || p.y < 5.5f) { intoBack++; worst = lookHairStyles()[h].key; break; }
    if (helm.points.count("body")) outside++;
    if (helm.points.count("head")) for (auto& p : helm.points.at("head")) if (p.y < -1.25f || std::hypot(p.x, p.z) > bowlR(p.y) - 0.05f) { outside++; worst = std::string(lookHairStyles()[h].key) + "/" + lookBeards()[h % lookBeards().size()].key + "/" + lookEars()[h % lookEars().size()].key + "/" + lookMuzzles()[h % lookMuzzles().size()].key + strFormat(" at %.1f,%.1f,%.1f", p.x, p.y, p.z); break; }
    if (hat.points.count("head")) for (auto& p : hat.points.at("head")) if (p.y > 9.3f) { underHat++; break; }
  }
  CHECK(untex == 0, "every piece painted from its pictures (no flat planes but lights)");
  CHECK(badLen == 0, "short styles stay short: nothing below the ears, nothing down the back (%s)", worst.c_str());
  CHECK(intoBack == 0, "long hair lies outside the back and stops at the shoulder blades (%s)", worst.c_str());
  CHECK(outside == 0, "in the suit's helmet everything on the head fits inside its bowl (%s)", worst.c_str());
  CHECK(underHat == 0, "under a hat nothing stands up through it");
}

// the owner's two suit fixes: through the visor the helmet's inside shows behind the head (not the world through its
// back); and every view of the hands (the hand view, the tablet, the stations) shows the suit's gloves
static void checkSuitFixes() {
  printf("the suit: its helmet's inside, its gloves in every hand view\n");
  TileSet ts;
  VoxelModel h;
  buildSuitPiece("patchwork", "helmet", 4, ts, h);
  // from the middle of the head, look out every way but through the visor: the first surface met must face back in (drawn
  // with its back culled, a shell whose only faces look out leaves the world showing through it from inside)
  std::vector<std::array<vec3, 4>> Q;
  vec3 lo(1e9f), hi(-1e9f);
  for (size_t q = 0; q + 3 < h.data.verts.size(); q += 4) {
    std::array<vec3, 4> v;
    for (int k = 0; k < 4; k++) { v[k] = h.frame.toModel(vec3(h.data.verts[q + k].x, h.data.verts[q + k].y, h.data.verts[q + k].z)); lo = glm::min(lo, v[k]); hi = glm::max(hi, v[k]); }
    Q.push_back(v);
  }
  auto firstHit = [&](vec3 o, vec3 d, float& facing) {   // the nearest quad along the ray: how it faces the ray (< 0: toward it)
    float best = 1e9f; bool any = false;
    for (const auto& v : Q) for (int tri = 0; tri < 2; tri++) {
      const vec3 a = v[0], b = v[tri ? 2 : 1], c = v[tri ? 3 : 2];
      const vec3 e1 = b - a, e2 = c - a, pv = glm::cross(d, e2);
      const float det = glm::dot(e1, pv);
      if (std::fabs(det) < 1e-9f) continue;
      const vec3 tv = o - a; const float u = glm::dot(tv, pv) / det;
      if (u < 0 || u > 1) continue;
      const vec3 qv = glm::cross(tv, e1); const float w = glm::dot(d, qv) / det;
      if (w < 0 || u + w > 1) continue;
      const float t = glm::dot(e2, qv) / det;
      if (t > 1e-4f && t < best) { const vec3 n = glm::cross(v[1] - v[0], v[2] - v[0]) + glm::cross(v[2] - v[0], v[3] - v[0]); best = t; facing = glm::dot(n, d); any = true; }
    }
    return any;
  };
  const vec3 mid((lo.x + hi.x) * 0.5f, 4.5f, (lo.z + hi.z) * 0.5f);
  int rays = 0, seen = 0;
  for (int ai = 0; ai < 24; ai++) for (int ei = 0; ei < 6; ei++) {
    const float a = glm::radians(-30.f + ai * 10.f), e = glm::radians(-5.f + ei * 11.f);   // (all round but the visor's -135..-45)
    const vec3 d(std::cos(a) * std::cos(e), std::sin(e), std::sin(a) * std::cos(e));
    float f = 0; rays++;
    if (firstHit(mid, d, f) && f < 0) seen++;
  }
  CHECK(seen >= rays * 95 / 100, "from inside the helmet its inside faces you all round behind the visor (%d of %d looks)", seen, rays);
  {   // the O2 light bar on its back (sim/visor.h): a strip on the bowl's back facet, its five cells proud of it, side by side
    VoxelModel bar; bool ok = buildSuitPiece("patchwork", "o2bar", 4, ts, bar);
    float minZ = 1e9f, cellX[5]; bool cells = true; u32 colours[4] = {0, 0, 0, 0};
    for (int k = 0; k < 5 && cells; k++) for (int c = 0; c < 4 && cells; c++) {
      VoxelModel m; cells = buildSuitPiece("patchwork", std::string("o2cell") + char('0' + k) + "ogar"[c], 4, ts, m) && !m.data.verts.empty();
      if (!cells) break;
      vec3 lo(1e9f), hi(-1e9f);
      for (const auto& v : m.data.verts) { const vec3 q = m.frame.toModel(vec3(v.x, v.y, v.z)); lo = glm::min(lo, q); hi = glm::max(hi, q); }
      minZ = std::min(minZ, lo.z); if (c == 0) cellX[k] = (lo.x + hi.x) * 0.5f;
      if (k == 0) colours[c] = m.data.verts[0].rgba;
    }
    const bool spread = cells && cellX[0] < cellX[1] && cellX[1] < cellX[2] && cellX[2] < cellX[3] && cellX[3] < cellX[4] && cellX[4] - cellX[0] > 2.f && cellX[4] < 1.6f && cellX[0] > -1.6f;
    CHECK(ok && cells && minZ > 5.66f && spread && colours[0] != colours[1] && colours[1] != colours[2] && colours[2] != colours[3],
          "the O2 light bar on the helmet's back: its five cells out from its back facet (z %.2f), side by side across it, dark, green, amber, red", minZ);
  }
  // the hands: whatever draws them (the hand view's arm, a limb on guard, the body) takes the same worn look
  Player p;
  p.suit[0] = ItemStack("patchwork_helmet", 1); p.suit[1] = ItemStack("patchwork_suit", 1); p.suit[2] = ItemStack("patchwork_boots", 1);
  const u32 g = suitGloveColour("patchwork");
  auto spec = playerSpec(p);
  const u8* hand = spec->skin.at(44, 31);   // the right arm's front, its lowest row: the hand
  const u8* end = spec->skin.at(45, 17);    // its end (the fingertips)
  auto isGlove = [&](const u8* q) { return q[0] == (g & 255) && q[1] == ((g >> 8) & 255) && q[2] == ((g >> 16) & 255); };
  CHECK(isGlove(hand) && isGlove(end), "suited, the player's own look has gloved hands (the hand view, the tablet and the stations draw from it)");
  // the first-person arm (the hand view, the tablet's grips, the stations, the bow, the map) is built from that look
  auto gloveTexels = [&](const SkinImage& sk) {
    VoxelMeshData md; VoxelFrame fr;
    lowPolyArm(sk, md, fr);
    int n = 0;
    if (md.tex) for (int y = 0; y < md.tex->h; y++) for (int x = 0; x < md.tex->w; x++) {
      const u8* q = md.tex->at(x, y);
      if (q[3] >= 128 && std::abs(q[0] - (int)(g & 255)) + std::abs(q[1] - (int)((g >> 8) & 255)) + std::abs(q[2] - (int)((g >> 16) & 255)) < 24) n++;
    }
    return n;
  };
  Player bare;
  const int gArm = gloveTexels(spec->skin), bArm = gloveTexels(playerSpec(bare)->skin);
  CHECK(gArm > 20 && gArm > bArm + 20, "the first-person arm built from it is gloved (%d glove texels, %d bare)", gArm, bArm);
  CHECK(!isGlove(playerSpec(bare)->skin.at(44, 31)), "unsuited the hands are bare");
  Player gl;
  if (gl.clothes.size() < CL_COUNT) gl.clothes.resize(CL_COUNT);
  gl.clothes[CL_HANDS] = garmentStack(makeGarment("gloves"));
  gl.clothesSet = true;
  CHECK(diff(playerSpec(gl)->skin.at(44, 31), playerSpec(bare)->skin.at(44, 31)) > 30, "clothes' gloves show on the hands too");
}

// the visor's lining walks each row of texels round the clear middle (ui/visor_hud.cpp): the skip over the middle must
// always move on, onto the first texel past it. A skip that landed back on a texel still inside the middle froze the game
// the moment a helmet went on at some window sizes (1280x720 and 3440x1380 among them)
static void checkVisorWalk() {
  int stuck = 0, short_ = 0, cases = 0; char eg[160] = "";
  for (int H = 480; H <= 2160; H += 4) {
    const float px = std::max(4.f, std::round(H / 150.f));
    for (int W = 640; W <= 5120; W += 7) {
      const float reach = std::max(H * 0.16f, H * 0.24f) + std::max(W * 0.018f, H - H * (1 - 0.045f)) + px;
      // the first column inside the middle, as the walk meets it
      int gx = 0; while ((gx + 0.5f) * px <= reach) gx++;
      if ((gx + 0.5f) * px >= W - reach) continue;
      cases++;
      const int to = visorSkipTo((float)W, reach, px, gx), next = to + 1;
      if (to < gx) { if (!stuck++) std::snprintf(eg, sizeof eg, "%dx%d: from %d back to %d", W, H, gx, to); }
      else if ((next + 0.5f) * px < W - reach) { if (!short_++ && !*eg) std::snprintf(eg, sizeof eg, "%dx%d: next %d still inside", W, H, next); }
    }
  }
  CHECK(stuck == 0 && short_ == 0 && cases > 1000, "the visor lining's walk always moves on past the clear middle (%d window sizes; %d sent back, %d short %s)", cases, stuck, short_, eg);
}

int main(int argc, char** argv) {
  std::string ud = "build/test-look-userdir";
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) ud = argv[++i];
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  checkDefaults();
  checkRoundTrip();
  checkOldMapping();
  checkFiles();
  checkItems();
  checkLayers();
  checkCompositor();
  checkSuit();
  checkWearing();
  checkParts();
  checkSuitFixes();
  checkVisorWalk();
  printf("look: %d passed, %d failed\n", passes, fails);
  return fails;
}
