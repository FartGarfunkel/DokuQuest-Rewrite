// assets/char_creator.cpp — the creator's option tables and starting looks (ui/creator.js), character files and
// skin references.
#include "assets/char_creator.h"
#include "common/noise.h"
#include "assets/pack_fs.h"
#include "assets/garment_paint.h"
#include "assets/look_parts.h"
#include <mutex>
#include <map>

namespace dq {

// ------------------------------------------------------------------ tables (creator.js CC_*)
const CCList& ccList(const std::string& name) {
  static const std::map<std::string, CCList> T = {
    {"hair", {{"bald", "Bald"}, {"short", "Short"}, {"crop", "Cropped"}, {"long", "Long"}, {"tail", "Ponytail"}, {"braids", "Braids"}, {"mohawk", "Crest"}, {"bun", "Topknot"},
              {"curly", "Curly"}, {"sides", "Shaved sides"}, {"wild", "Wild mane"}, {"bob", "Bob"}, {"pixie", "Pixie cut"}, {"afro", "Big curls"}, {"dreads", "Locs"},
              {"undercut", "Undercut"}, {"pigtails", "Pigtails"}, {"spiky", "Spiky"}, {"slicked", "Slicked back"}, {"twinbuns", "Twin buns"}}},
    {"shoes", {{"boots", "Boots"}, {"tall", "Tall boots"}, {"shoes", "Buckled shoes"}, {"sandals", "Sandals"}, {"fur", "Fur boots"}, {"barefoot", "Barefoot"}}},
    {"belt", {{"plain", "Leather belt"}, {"studded", "Studded belt"}, {"sash", "Sash"}, {"rope", "Rope"}, {"gold", "Gilded belt"}, {"pouch", "Belt & pouch"}, {"bandolier", "Bandolier"}, {"none", "None"}}},
    {"gloves", {{"none", "Bare hands"}, {"leather", "Leather gloves"}, {"gauntlets", "Gauntlets"}, {"fingerless", "Fingerless"}, {"bracers", "Bracers"}, {"silk", "Silk gloves"}}},
    {"neck", {{"none", "None"}, {"scarf", "Scarf"}, {"collar", "Fur mantle"}, {"amulet", "Ruby amulet"}, {"pendant", "Sapphire pendant"}, {"torc", "Gold torc"}}},
    {"eyewear", {{"none", "None"}, {"glasses", "Spectacles"}, {"monocle", "Monocle"}, {"eyepatch", "Eyepatch"}, {"mask", "Face scarf"}}},
    {"beard", {{"none", "None"}, {"stubble", "Stubble"}, {"short", "Short"}, {"long", "Long"}, {"wizard", "Wizard (long)"}, {"forked", "Forked"}, {"braided", "Braided"}, {"moustache", "Moustache"}}},
    {"eyes", {{"round", "Round"}, {"narrow", "Narrow"}, {"wide", "Wide"}, {"slit", "Slit"}, {"glow", "Glowing"}}},
    {"mouth", {{"plain", "Plain"}, {"smile", "Smile"}, {"stern", "Stern"}, {"grin", "Grin"}}},
    {"marks", {{"none", "None"}, {"freckles", "Freckles"}, {"scar", "Scar"}, {"paint", "War paint"}, {"tattoo", "Markings"}, {"blush", "Rosy cheeks"}}},
    {"horns", {{"none", "None"}, {"curled", "Curled"}, {"ram", "Ram"}, {"straight", "Straight"}, {"small", "Nubs"}}},
    {"ears", {{"round", "Round"}, {"pointed", "Pointed"}, {"long", "Long pointed"}}},
    {"hat", {{"none", "None"}, {"hood", "Hood"}, {"wizard", "Wizard hat"}, {"feather", "Feathered cap"}, {"circlet", "Circlet"}, {"crown", "Crown"}, {"straw", "Straw hat"},
             {"cap", "Cap"}, {"bucket", "Bucket hat"}, {"chef", "Chef's hat"}, {"bandana", "Bandana"}, {"flowers", "Flower crown"}}},
    {"species", {{"human", "Human"}, {"elf", "Elf"}, {"dwarf", "Dwarf"}, {"halfling", "Halfling"}, {"gnome", "Gnome"}, {"orc", "Orc"}, {"goliath", "Goliath"},
                 {"tiefling", "Tiefling"}, {"dragonborn", "Dragonborn"}}},
    // the voxel creator's additions
    {"brows", {{"plain", "Plain"}, {"thick", "Thick"}, {"thin", "Thin"}, {"none", "None"}}},
    {"headShape", {{"square", "Square"}, {"round", "Rounded"}, {"long", "Long"}, {"wide", "Wide"}}},
    {"cape", {{"none", "None"}, {"red_cape", "Red"}, {"blue_cape", "Blue"}, {"green_cape", "Green"}, {"black_cape", "Black"}, {"white_cape", "White"}, {"purple_cape", "Purple"},
              {"yellow_cape", "Yellow"}, {"orange_cape", "Orange"}, {"cyan_cape", "Cyan"}, {"brown_cape", "Brown"}, {"ember_cape", "Ember"}, {"frost_cape", "Frost"}}},
  };
  static const CCList empty;
  auto it = T.find(name);
  return it == T.end() ? empty : it->second;
}

const std::vector<CCOutfit>& ccOutfits() {
  static const std::vector<CCOutfit> O = {
    {"gambeson", "Gambeson & tabard", {"#8a6a4a", "#3a5a9a", "#4a3a2a", "#3a2414"}}, {"furs", "Furs & leathers", {"#8a6a42", "#5a4030", "#4a3424", "#2a1a10"}},
    {"doublet", "Doublet & sash", {"#9a3a6a", "#e8c040", "#3a2a4a", "#3a2414"}}, {"vestments", "Vestments", {"#e8e0c8", "#c8a040", "#7a6a50", "#4a3424"}},
    {"leafrobe", "Leaf robe", {"#4a7a2a", "#8a6a3a", "#3a4a22", "#4a3424"}}, {"wraps", "Monk wraps", {"#c87a2a", "#6a2a1a", "#8a5a2a", "#3a2414"}},
    {"surcoat", "Surcoat over mail", {"#e8e8f0", "#c8a040", "#7a7a84", "#4a4a54"}}, {"ranger", "Hooded ranger", {"#3a5a2a", "#6a4a2a", "#4a3a2a", "#3a2414"}},
    {"shadow", "Shadow leathers", {"#2a2a32", "#6a2a2a", "#1e1e24", "#141418"}}, {"silks", "Silken robe", {"#a02a3a", "#e8c040", "#5a1a2a", "#2a1a10"}},
    {"pact", "Pact robe", {"#2a1a3a", "#8a3ac0", "#1e1428", "#141018"}}, {"archrobe", "Wizard robe", {"#2a3a8a", "#e8d070", "#1e2a5a", "#2a1a10"}},
    {"traveller", "Traveller", {"#7a6a4a", "#5a7a5a", "#4a4a3a", "#3a2414"}}, {"noble", "Fine clothes", {"#4a2a6a", "#e8c040", "#2a2a3a", "#1a1a1a"}},
    {"peasant", "Plain clothes", {"#9a8a6a", "#6a5a3a", "#5a4a3a", "#3a2a1a"}}, {"dress", "Dress", {"#7a3a8a", "#e8d8a0", "#5a2a6a", "#3a2414"}},
    {"gown", "Fine gown", {"#2a5a8a", "#e8c040", "#1e3a5a", "#2a1a10"}}, {"tunic", "Tunic", {"#6a7a3a", "#c8a060", "#5a4a3a", "#3a2414"}},
    {"smith", "Smith's apron", {"#8a7a6a", "#5a3a20", "#3a3a3a", "#2a1a10"}}, {"sailor", "Sailor stripes", {"#e8e8f0", "#2a3a8a", "#2a3a8a", "#2a1a10"}},
    {"pirate", "Pirate shirt & sash", {"#e8e0c8", "#8a2a2a", "#2a2a32", "#1a1a1a"}}, {"hunter", "Hunter's vest", {"#c8b890", "#5a4030", "#4a3a2a", "#3a2414"}},
    {"tabard", "Knight's tabard", {"#9a9aa4", "#8a2a2a", "#7a7a84", "#4a4a54"}}, {"merchant", "Merchant's coat", {"#6a3a2a", "#c8a040", "#3a2a20", "#2a1a10"}},
    {"jester", "Jester motley", {"#c04a2a", "#e8c040", "#c04a2a", "#2a2a32"}},
  };
  return O;
}
const CCOutfit* ccOutfit(const std::string& key) { for (auto& o : ccOutfits()) if (o.key == key) return &o; return nullptr; }

const std::vector<std::string>& ccPalette(const std::string& name) {
  static const std::map<std::string, std::vector<std::string>> T = {
    {"skin", {"#f2d3b8", "#e8bf9a", "#dcae88", "#c99670", "#b07a52", "#8e5a38", "#6e4228", "#52301c"}},   // villagers.js NPC_SKIN_TONES
    {"hair", {"#141414", "#2a1a10", "#4a2c18", "#6a4020", "#8a5a2a", "#b07a3a", "#d8b060", "#f0e0a0", "#e8e8e8", "#9a9a9a", "#8a2a14", "#c84a1a", "#3a5ab0", "#2a8a6a", "#8a3ac0", "#e86aa0"}},
    {"eye", {"#3a5ab0", "#3a7a4a", "#6a4a2a", "#2a2a2a", "#5a8ab0", "#7a6a3a", "#c8a020", "#e04040", "#a060e0", "#e8e8f0"}},
    {"horn", {"#2a2a30", "#5a4a3a", "#8a7a6a", "#d8c8a8", "#6a2a2a", "#3a2a4a"}},
    {"outfit", {"#2a2a32", "#5a4030", "#8a6a42", "#c8a060", "#e8e0c8", "#e8e8f0", "#9a9aa4", "#4a4a54", "#8a2a2a", "#c04a2a", "#e8c040", "#4a7a2a", "#2a5a3a", "#2a3a8a", "#4a6ae0", "#6a2a8a", "#a02a6a", "#3a2414"}},
    // the full creator's: 24 natural skin tones (pale to deep, warm and cool), and the fantasy ones the peoples have
    {"skin2", {"#fbe3d0", "#f6d6c0", "#f2cfae", "#efc6a0", "#e8bf9a", "#e2b48c", "#dcae88", "#d4a07a", "#cf9a6e", "#c99670", "#c08660", "#b67a52",
               "#b07a52", "#a46c46", "#9a6440", "#8e5a38", "#845232", "#7a4a2c", "#6e4228", "#643c24", "#5a3420", "#52301c", "#462818", "#3a2214"}},
    {"skinFantasy", {"#8aa66a", "#6a8a4a", "#4e6e3a", "#9ab8c8", "#6a8ab8", "#4a5a8a", "#c86a5a", "#a04a4a", "#8a5ab0", "#b89ad0", "#b8b8c0", "#7a7a84",
                     "#d8c070", "#5a8a8a"}},
    {"hair2", {"#141414", "#241a14", "#2a1a10", "#3a2414", "#4a2c18", "#5a3820", "#6a4020", "#7a4e28", "#8a5a2a", "#9a6a34", "#b07a3a", "#c08a48",
               "#d0a060", "#d8b060", "#e8c880", "#f0e0a0", "#f4ecd0", "#e8e8e8", "#bcbcbc", "#9a9a9a", "#6a6a6a", "#8a2a14", "#a83818", "#c84a1a",
               "#3a5ab0", "#2a8a6a", "#5aa03a", "#8a3ac0", "#e86aa0", "#e84a4a", "#40c0d0", "#f0a030", "#ffffff", "#2a2a4a", "#4a2a3a", "#a0e0f0"}},
    {"eye2", {"#3a5ab0", "#5a8ab0", "#7ab0d8", "#3a7a4a", "#5a9a5a", "#8ab060", "#6a4a2a", "#4a3020", "#8a6a3a", "#2a2a2a", "#7a6a3a", "#c8a020",
              "#e8c040", "#e04040", "#a060e0", "#e8e8f0", "#9a9aa4", "#40c0c0", "#e07a20", "#d060a0"}},
    {"lips", {"#b86a64", "#c87a7a", "#a04a4a", "#8a3a4a", "#d89a8a", "#6a3a3a", "#4a2a3a", "#7a5aa0"}},
    {"mark", {"#c03030", "#e8e8f0", "#202024", "#3a6ac0", "#3a9a4a", "#e8c040", "#8a3ac0", "#c87a20"}},
    {"horn2", {"#2a2a30", "#5a4a3a", "#8a7a6a", "#d8c8a8", "#f0e8d8", "#6a2a2a", "#3a2a4a", "#b08a3a", "#5a6a7a", "#1a1a1a"}},
  };
  static const std::vector<std::string> empty;
  auto it = T.find(name);
  return it == T.end() ? empty : it->second;
}

const CCList& ccList2(const std::string& name) {
  static const std::map<std::string, CCList> T = {
    {"eyes2", {{"round", "Round"}, {"almond", "Almond"}, {"narrow", "Narrow"}, {"wide", "Wide"}, {"large", "Large"}, {"small", "Small"}, {"sleepy", "Heavy-lidded"},
               {"bright", "Bright"}, {"cat", "Cat"}, {"slit", "Slit"}, {"glow", "Glowing"}, {"hooded", "Hooded"}, {"sharp", "Sharp"}, {"soft", "Soft"}}},
    {"brows2", {{"plain", "Plain"}, {"thick", "Thick"}, {"thin", "Thin"}, {"arched", "Arched"}, {"angry", "Low and fierce"}, {"worried", "Raised"},
                {"bushy", "Bushy"}, {"joined", "Joined"}, {"straight", "Long and straight"}, {"flicked", "Flicked up"}, {"soft", "Soft"}, {"none", "None"}}},
    {"nose", {{"straight", "Straight"}, {"button", "Button"}, {"broad", "Broad"}, {"long", "Long"}, {"hooked", "Hooked"}, {"flat", "Flat"}, {"snub", "Snub"},
              {"pointed", "Pointed"}, {"round", "Round"}, {"none", "Faint"}}},
    {"mouth2", {{"plain", "Plain"}, {"smile", "Smile"}, {"grin", "Grin"}, {"smirk", "Smirk"}, {"stern", "Stern"}, {"frown", "Frown"}, {"pout", "Full lips"},
                {"wide", "Wide"}, {"open", "Open"}, {"pursed", "Pursed"}, {"toothy", "Toothy"}}},
    {"marks2", {{"none", "None"}, {"freckles", "Freckles"}, {"blush", "Rosy cheeks"}, {"moles", "Beauty mark"}, {"scar", "Scar (right)"}, {"scarL", "Scar (left)"},
                {"kohl", "Dark-rimmed eyes"}, {"paint", "War paint"}, {"stripes", "Paint stripes"}, {"dots", "Paint dots"}, {"tear", "Tear mark"}, {"tattoo", "Markings"}}},
    {"cheeks", {{"none", "Plain"}, {"high", "High"}, {"round", "Round"}, {"hollow", "Hollow"}}},
    {"age", {{"young", "Young"}, {"adult", "Grown"}, {"weathered", "Weathered"}, {"elder", "Elder"}}},
    {"hair2", {{"bald", "Bald"}, {"buzz", "Buzzed"}, {"crop", "Cropped"}, {"short", "Short"}, {"sidepart", "Side part"}, {"slicked", "Slicked back"}, {"pompadour", "Swept up"},
               {"spiky", "Spiky"}, {"undercut", "Undercut"}, {"sides", "Shaved sides"}, {"mohawk", "Crest"}, {"pixie", "Pixie cut"}, {"fringe", "Straight fringe"},
               {"bob", "Bob"}, {"shortcurls", "Short curls"}, {"curly", "Curly"}, {"afro", "Big curls"}, {"mullet", "Long at the back"}, {"shag", "Shaggy"},
               {"wild", "Wild mane"}, {"long", "Long"}, {"waves", "Long waves"}, {"halfup", "Half up"}, {"tail", "Ponytail"}, {"bun", "Topknot"},
               {"manbun", "Low bun"}, {"twinbuns", "Twin buns"}, {"pigtails", "Pigtails"}, {"braids", "Braids"}, {"sidebraid", "Side braid"}, {"crown", "Braided crown"},
               {"dreads", "Locs"}}},
    {"beard2", {{"none", "None"}, {"stubble", "Stubble"}, {"moustache", "Moustache"}, {"handlebar", "Handlebar"}, {"goatee", "Goatee"}, {"chinstrap", "Chin strap"},
                {"mutton", "Side whiskers"}, {"short", "Short"}, {"long", "Long"}, {"braided", "Braided"}, {"forked", "Forked"}, {"wizard", "Wizard (long)"}}},
    {"pattern", {{"none", "None"}, {"freckles", "Freckled"}, {"spots", "Spots"}, {"stripes", "Stripes"}, {"scales", "Scales"}, {"bark", "Bark"}, {"crystal", "Crystal"}}},
    {"underwear", {{"smalls", "Smalls"}, {"drawers", "Knee drawers"}, {"band", "Smalls and a chest band"}, {"vest", "Vest and smalls"}, {"onepiece", "One-piece"}}},
  };
  static const CCList empty;
  auto it = T.find(name);
  return it == T.end() ? empty : it->second;
}

namespace {
struct Feat { const char* name; bool tusks, snout, scales, tail, nose; };
const Feat FEATS[] = {{"Plain", 0, 0, 0, 0, 0}, {"Tusks", 1, 0, 0, 0, 0}, {"Snout & scales", 0, 1, 1, 0, 0}, {"Tail", 0, 0, 0, 1, 0}, {"Big nose", 0, 0, 0, 0, 1}, {"Scales", 0, 0, 1, 0, 0}};
}
int ccFeatCount() { return 6; }
const char* ccFeatName(int i) { return FEATS[clampv(i, 0, 5)].name; }
int ccFeatIndex(const CharLook& L) {
  for (int i = 0; i < 6; i++) { const Feat& f = FEATS[i]; if (f.tusks == L.tusks && f.snout == L.snout && f.scales == L.scales && f.tail == L.tail && f.nose == L.nose) return i; }
  return 0;
}
void ccSetFeat(CharLook& L, int i) { const Feat& f = FEATS[floormod(i, 6)]; L.tusks = f.tusks; L.snout = f.snout; L.scales = f.scales; L.tail = f.tail; L.nose = f.nose; }

void ccSetSpecies(CharLook& L, const std::string& sp) {
  // undo the old people's usual features, then put on the new one's (CC_SPECIES)
  auto feats = [](const std::string& s, CharLook& T, bool on) {
    if (s == "elf" || s == "gnome") T.ears = on ? "pointed" : "round";
    if (s == "orc") T.tusks = on;
    if (s == "tiefling") { T.horns = on ? "curled" : "none"; T.tail = on; }
    if (s == "dragonborn") { T.snout = on; T.scales = on; T.tail = on; }
  };
  feats(L.species, L, false);
  L.species = sp;
  feats(sp, L, true);
}

void ccCycle(CharLook& L, const std::string& k, int d) {
  auto cyc = [&](const CCList& list, const std::string& v) {
    int i = 0; for (size_t j = 0; j < list.size(); j++) if (list[j].first == v) i = (int)j;
    return list[floormod(i + d, (int)list.size())].first;
  };
  if (k == "sex") {
    L.sex = L.sex == "f" ? "m" : "f";
    if (L.sex == "f") { L.body = "slim"; L.beard = "none"; if (L.hair == "bald" || L.hair == "crop" || L.hair == "short" || L.hair == "sides") L.hair = "long"; }
    else L.body = "broad";
  } else if (k == "body") L.body = L.body == "slim" ? "broad" : "slim";
  else if (k == "feat") ccSetFeat(L, ccFeatIndex(L) + d);
  else if (k == "outfit") {
    auto& O = ccOutfits(); int i = 0;
    for (size_t j = 0; j < O.size(); j++) if (O[j].key == L.outfit) i = (int)j;
    const CCOutfit& o = O[floormod(i + d, (int)O.size())];
    L.outfit = o.key; L.cols = o.cols;
  } else if (k == "hat") { L.hat = cyc(ccList("hat"), L.hat); L.hood = false; }
  else if (k == "cloak") L.cloak = !L.cloak;
  else if (k == "model") L.model3d = !L.model3d;
  else if (k == "own") L.own = !L.own;
  else if (k == "species") ccSetSpecies(L, cyc(ccList("species"), L.species));
  else if (k == "nose") L.nose = !L.nose;
  else if (k == "helm") L.helm = L.helm == "hide" ? "show" : "hide";
  else {
    std::string* f = k == "eyes" ? &L.eyes : k == "mouth" ? &L.mouth : k == "marks" ? &L.marks : k == "ears" ? &L.ears : k == "horns" ? &L.horns : k == "hair" ? &L.hair
                   : k == "beard" ? &L.beard : k == "shoes" ? &L.shoes : k == "belt" ? &L.belt : k == "gloves" ? &L.gloves : k == "neck" ? &L.neck
                   : k == "eyewear" ? &L.eyewear : k == "brows" ? &L.brows : k == "cape" ? &L.cape : k == "headShape" ? &L.shape.headShape : nullptr;
    if (!f) return;
    *f = cyc(ccList(k), *f);
    if (k == "shoes" || k == "belt" || k == "gloves" || k == "neck" || k == "eyewear") L.accSet.insert(k);
  }
}

CharLook ccDefaultLook(std::optional<u32> seed, const std::string& sexIn) {
  u32 s0 = seed ? *seed : (u32)(unixMillis() * 2654435761ull >> 7);
  Mulberry32 R(s0 ? s0 : 1);
  auto pick = [&](const std::vector<std::string>& a) { return a[(size_t)std::floor(R() * a.size())]; };
  bool f = (sexIn.empty() ? (R() < 0.5 ? "f" : "m") : sexIn) == std::string("f");
  CharLook L;
  std::string o = pick({"traveller", "peasant", "gambeson", "ranger", "doublet", "noble", "furs", f ? "dress" : "surcoat"});
  L.species = "human"; L.sex = f ? "f" : "m"; L.body = f ? "slim" : R() < 0.75 ? "broad" : "slim"; L.skin = pick(ccPalette("skin"));
  L.hair = f ? pick({"long", "tail", "braids", "bun", "curly", "bob", "wild"}) : pick({"short", "crop", "long", "tail", "curly", "sides", "bun", "wild", "bald"});
  std::vector<std::string> hc(ccPalette("hair").begin(), ccPalette("hair").begin() + 12);
  L.hairCol = pick(hc); L.beard = !f && R() < 0.4 ? pick({"stubble", "short", "long", "moustache"}) : "none";
  std::vector<std::string> ec(ccPalette("eye").begin(), ccPalette("eye").begin() + 6);
  L.eyes = pick({"round", "narrow", "wide"}); L.eyeCol = pick(ec); L.mouth = pick({"plain", "smile", "stern"});
  L.marks = R() < 0.25 ? pick({"freckles", "scar", "blush"}) : "none"; L.horns = "none"; L.hornCol = pick(ccPalette("horn")); L.ears = "round";
  L.outfit = o; L.cols = ccOutfit(o)->cols; L.cloak = R() < 0.3; L.hat = "none"; L.helm = "show";
  L.seed = (u32)(R() * 1e6); L.shoes = "boots"; L.belt = "plain"; L.gloves = "none"; L.neck = "none"; L.eyewear = "none";
  if (!seed) {   // a fresh random look also tries the newer clothes
    if (R() < 0.35) { L.outfit = pick({"tunic", "smith", "sailor", "pirate", "hunter", "tabard", "merchant"}); L.cols = ccOutfit(L.outfit)->cols; }
    if (R() < 0.3) L.hair = f ? pick({"pixie", "afro", "dreads", "pigtails", "twinbuns", "undercut"}) : pick({"afro", "dreads", "undercut", "spiky", "slicked"});
    L.shoes = R() < 0.6 ? "boots" : pick({"tall", "shoes", "sandals", "fur"});
    L.belt = R() < 0.5 ? "plain" : pick({"studded", "sash", "rope", "gold", "pouch", "bandolier"});
    if (R() < 0.3) L.gloves = pick({"leather", "gauntlets", "fingerless", "bracers", "silk"});
    if (R() < 0.3) L.neck = pick({"scarf", "collar", "amulet", "pendant", "torc"});
    if (R() < 0.1) L.eyewear = pick({"glasses", "monocle", "eyepatch"});
    // the voxel creator: a little variety in build too
    L.shape.height = 0.94f + (float)R() * 0.12f; L.shape.build = f ? 0.92f + (float)R() * 0.08f : 0.98f + (float)R() * 0.1f;
  }
  return L;
}

// ------------------------------------------------------------------ JSON
json CharLook::toJson() const {
  json j = {{"species", species}, {"sex", sex}, {"body", body}, {"skin", skin}, {"hair", hair}, {"hairCol", hairCol}, {"beard", beard}, {"eyes", eyes}, {"eyeCol", eyeCol},
            {"mouth", mouth}, {"marks", marks}, {"horns", horns}, {"hornCol", hornCol}, {"ears", ears}, {"tusks", tusks}, {"snout", snout}, {"scales", scales}, {"tail", tail},
            {"nose", nose}, {"outfit", outfit}, {"cols", json(std::vector<std::string>(cols.begin(), cols.end()))}, {"hood", hood}, {"cloak", cloak}, {"hat", hat}, {"helm", helm},
            {"seed", seed}, {"shoes", shoes}, {"belt", belt}, {"gloves", gloves}, {"neck", neck}, {"eyewear", eyewear}, {"model3d", model3d}, {"own", own},
            {"brows", brows}, {"cape", cape}, {"shape", shape.toJson()}};
  if (!beardCol.empty()) j["beardCol"] = beardCol;
  if (!eyeCol2.empty()) j["eyeCol2"] = eyeCol2;
  if (version >= 2) {   // the full creator's look
    j["v"] = version;
    j["noseShape"] = noseShape; j["cheeks"] = cheeks; j["age"] = age; j["markCol"] = markCol; j["pattern"] = pattern; j["patternCol"] = patternCol;
    j["underwear"] = underwear; j["underCol"] = underCol;
    if (!browCol.empty()) j["browCol"] = browCol;
    if (!lipCol.empty()) j["lipCol"] = lipCol;
    if (!hairTips.empty()) j["hairTips"] = hairTips;
    if (!kit.empty()) j["kit"] = kit;
    j["muzzle"] = muzzle; j["tailKind"] = tailKind;
    json c = json::object();
    for (int i = 0; i < CL_COUNT; i++) if (!clothes[i].empty()) c[clothSlotKey(i)] = clothes[i].toJson();
    j["clothes"] = c;
  }
  if (!accSet.empty()) { json a = json::object(); for (auto& k : accSet) a[k] = 1; j["accSet"] = a; }
  return j;
}

CharLook CharLook::fromJson(const json& j) {
  CharLook L = ccDefaultLook(7u, j.is_object() ? j.value("sex", std::string("m")) : "m");
  if (!j.is_object()) return L;
  auto S = [&](const char* k, std::string& v) { if (j.contains(k) && j[k].is_string()) v = j[k].get<std::string>(); };
  auto B = [&](const char* k, bool& v) { if (j.contains(k) && j[k].is_boolean()) v = j[k].get<bool>(); };
  S("species", L.species); S("sex", L.sex); S("body", L.body); S("skin", L.skin); S("hair", L.hair); S("hairCol", L.hairCol); S("beardCol", L.beardCol); S("beard", L.beard);
  S("eyes", L.eyes); S("eyeCol", L.eyeCol); S("eyeCol2", L.eyeCol2); S("mouth", L.mouth); S("marks", L.marks); S("horns", L.horns); S("hornCol", L.hornCol); S("ears", L.ears);
  B("tusks", L.tusks); B("snout", L.snout); B("scales", L.scales); B("tail", L.tail); B("nose", L.nose); S("outfit", L.outfit); B("hood", L.hood); B("cloak", L.cloak);
  S("hat", L.hat); S("helm", L.helm); S("shoes", L.shoes); S("belt", L.belt); S("gloves", L.gloves); S("neck", L.neck); S("eyewear", L.eyewear);
  B("model3d", L.model3d); B("own", L.own); S("brows", L.brows); S("cape", L.cape);
  if (j.contains("seed") && j["seed"].is_number()) L.seed = j["seed"].get<u32>();
  if (j.contains("cols") && j["cols"].is_array()) {
    for (size_t i = 0; i < 4 && i < j["cols"].size(); i++) if (j["cols"][i].is_string()) L.cols[i] = j["cols"][i];
  } else if (auto* o = ccOutfit(L.outfit)) L.cols = o->cols;
  if (j.contains("accSet") && j["accSet"].is_object()) for (auto& [k, v] : j["accSet"].items()) if (v.is_number() ? v.get<int>() != 0 : v == true) L.accSet.insert(k);
  if (j.contains("shape")) L.shape = BodyShape::fromJson(j["shape"]);
  if (!ccOutfit(L.outfit)) L.outfit = "traveller";
  L.version = j.contains("v") && j["v"].is_number_integer() ? std::max(1, j["v"].get<int>()) : 1;
  if (L.version >= 2) {
    S("browCol", L.browCol); S("noseShape", L.noseShape); S("lipCol", L.lipCol); S("cheeks", L.cheeks); S("age", L.age); S("markCol", L.markCol);
    S("hairTips", L.hairTips); S("pattern", L.pattern); S("patternCol", L.patternCol); S("underwear", L.underwear); S("underCol", L.underCol); S("kit", L.kit);
    S("muzzle", L.muzzle); S("tailKind", L.tailKind);
    bool okU = false;
    for (auto& u : underwearCuts()) okU |= u.first == L.underwear;
    if (!okU) L.underwear = "smalls";
    L.clothes = {};
    if (j.contains("clothes") && j["clothes"].is_object())
      for (auto& [k, v] : j["clothes"].items()) {
        const int sl = clothSlotOf(k);
        Garment g = Garment::fromJson(v);
        if (sl >= 0 && !g.empty() && g.slot() == sl) L.clothes[sl] = g;
      }
  }
  return L;
}

// ------------------------------------------------------------------ version 2
void ccApplyKit(CharLook& L, const std::string& kit) {
  const StartKit* K = startKit(kit);
  if (!K) return;
  L.clothes = {};
  for (const Garment& g : K->pieces) if (g.slot() >= 0) L.clothes[g.slot()] = g;
  L.kit = kit;
}

// an older look's hair, beard, ears and people in the version 2 lists (the parts system's keys)
static void ccPartsFromOld(CharLook& L) {
  static const std::map<std::string, std::string> HAIR = {{"wild", "shag"}, {"dreads", "locs"}, {"pompadour", "quiff"}, {"manbun", "lowbun"}};
  if (auto it = HAIR.find(L.hair); it != HAIR.end()) L.hair = it->second;
  if (L.ears == "round") L.ears = "none";
  const std::string sp = L.species;
  if (sp == "orc" || sp == "tiefling" || sp == "dragonborn") {   // (no longer offered: the human body, their features kept as parts)
    L.species = "human";
    if (sp == "dragonborn") { L.muzzle = "snout"; L.tailKind = "thick"; L.pattern = "scales"; }
    if (sp == "tiefling" && L.tail) L.tailKind = "thin";
  } else {
    if (L.snout) L.muzzle = "snout";
    if (L.tail) L.tailKind = "thin";
  }
  L.snout = false; L.tail = false;
}

void ccClothesFromOutfit(CharLook& L) {
  if (L.version >= 2) return;
  ccPartsFromOld(L);
  std::array<std::string, 4> cs = L.cols;
  if (cs[0].empty()) if (auto* o = ccOutfit(L.outfit)) cs = o->cols;
  const std::string &main = cs[0], &trim = cs[1], &legs = cs[2], &boots = cs[3];
  auto G = [](const char* cut, const std::string& a, const std::string& b = "", const std::string& c = "") {
    Garment g = makeGarment(cut);
    if (a.size() == 7) g.cols[0] = a;
    if (b.size() == 7) g.cols[1] = b;
    if (c.size() == 7) g.cols[2] = c;
    return g;
  };
  std::array<Garment, CL_COUNT> c{};
  const std::string& o = L.outfit;
  const bool robe = o == "vestments" || o == "leafrobe" || o == "silks" || o == "pact" || o == "archrobe" || o == "gown";
  if (robe) { c[CL_COAT] = G("robe", main, trim); c[CL_SHIRT] = G("longshirt", "#e8e0c8", trim); }
  else if (o == "dress") { c[CL_SHIRT] = G("longsleeve", main, trim); c[CL_LEGS] = G("longskirt", main, trim, trim); }
  else {
    const char* shirt = o == "furs" || o == "smith" ? "sleeveless" : o == "doublet" || o == "shadow" || o == "noble" || o == "hunter" ? "longsleeve"
                      : o == "ranger" || o == "pirate" ? "laced" : o == "wraps" ? "wrap" : o == "peasant" || o == "merchant" ? "workshirt"
                      : o == "sailor" || o == "jester" ? "striped" : "tunic";
    c[CL_SHIRT] = o == "tabard" ? G(shirt, trim, main) : G(shirt, main, trim, trim);
    if (o == "gambeson" || o == "doublet" || o == "shadow") c[CL_COAT] = G("jacket", main, trim);
    else if (o == "noble" || o == "hunter") c[CL_COAT] = G("waistcoat", trim, main);
    else if (o == "merchant") c[CL_COAT] = G("longcoat", main, trim);
    c[CL_LEGS] = G(o == "ranger" || o == "shadow" || o == "jester" ? "leggings" : o == "doublet" ? "breeches" : "trousers", legs, legs);
    if (o == "furs") c[CL_NECK] = G("mantle", main);
    if (o == "smith") c[CL_WAIST] = G("apron", trim);
    if (o == "pirate") c[CL_WAIST] = G("sash", trim);
  }
  const std::string& sh = L.shoes;
  if (sh != "barefoot" && sh != "-") c[CL_FEET] = G(sh == "tall" ? "tallboots" : sh == "shoes" ? "shoes" : sh == "sandals" ? "sandals" : "boots", sh == "fur" ? std::string("#c8b890") : boots);
  if (c[CL_WAIST].empty()) {
    const std::string& b = L.belt;
    if (b == "sash") c[CL_WAIST] = G("sash", trim);
    else if (b == "rope") c[CL_WAIST] = G("ropebelt", "#c8a870");
    else if (b == "pouch") c[CL_WAIST] = G("pouchbelt", "#3a2a1a");
    else if (b != "none" && b != "-") c[CL_WAIST] = G("belt", "#3a2a1a", b == "gold" ? "#e0b838" : "#c8a040");
  }
  const std::string& gl = L.gloves;
  if (gl == "leather" || gl == "gauntlets" || gl == "silk") c[CL_HANDS] = G("gloves", gl == "silk" ? "#ecece6" : gl == "gauntlets" ? "#a0a0aa" : "#5a3a20");
  else if (gl == "fingerless") c[CL_HANDS] = G("fingerless", "#3a2a1a", trim);
  else if (gl == "bracers") c[CL_HANDS] = G("handwraps", "#6a4a2a");
  if (L.neck == "scarf") c[CL_NECK] = G("scarf", trim);
  else if (L.neck == "collar" && c[CL_NECK].empty()) c[CL_NECK] = G("mantle", "#d8ccb0");
  if (L.eyewear == "glasses" || L.eyewear == "monocle") c[CL_FACE] = G("spectacles", "#3c342c");
  else if (L.eyewear == "eyepatch") c[CL_FACE] = G("eyepatch", "#1a1614");
  else if (L.eyewear == "mask") c[CL_FACE] = G("facescarf", trim);
  if (L.hood || L.hat == "hood") c[CL_HEAD] = G("hood", main, trim);
  else if (L.hat == "straw") c[CL_HEAD] = G("straw", "#d8c070", "#8a2a2a");
  else if (L.hat == "cap" || L.hat == "feather") c[CL_HEAD] = G("cap", L.hat == "feather" ? trim : main);
  else if (L.hat == "bucket" || L.hat == "wizard") c[CL_HEAD] = G("widehat", L.hat == "wizard" ? main : trim, trim);
  else if (L.hat == "bandana") c[CL_HEAD] = G("bandana", trim);
  L.clothes = c;
  L.underwear = L.sex == "f" ? "band" : "smalls";
  L.hat = "none"; L.hood = false; L.eyewear = "none";
  L.version = 2;
}

LookParts ccLookParts(const CharLook& L) {
  LookParts P;
  auto rgb = [](const std::string& h, vec3 d) {
    if (h.size() < 7 || h[0] != '#') return d;
    const unsigned v = (unsigned)std::strtoul(h.c_str() + 1, nullptr, 16);
    return vec3((v >> 16) & 255, (v >> 8) & 255, v & 255);
  };
  P.people = (u8)std::max(0, [&] { int i = 0; for (auto& p : lookPeoples()) { if (L.species == p.key) return i; i++; } return 0; }());
  P.hair = (u8)partIndex(lookHairStyles(), L.hair);
  P.beard = (u8)partIndex(lookBeards(), L.beard);
  P.ears = (u8)partIndex(lookEars(), L.ears);
  P.muzzle = (u8)partIndex(lookMuzzles(), L.muzzle);
  P.tail = (u8)partIndex(lookTails(), L.tailKind);
  P.hairCol = rgb(L.hairCol, P.hairCol);
  P.tips = !L.hairTips.empty(); P.tipCol = rgb(L.hairTips, P.tipCol);
  P.beardCol = rgb(L.beardCol.empty() ? L.hairCol : L.beardCol, P.hairCol);
  P.skin = rgb(L.skin, P.skin);
  P.extraCol = rgb(L.hornCol, P.extraCol);
  P.boots = 0;   // (bare feet: shoes are clothes, assets/garment_paint.h)
  return P;
}

void ccApplyPeople(CharLook& L, const std::string& key) {
  const People* P = lookPeople(key);
  if (!P) return;
  L.species = P->key;
  if (!P->skins.empty()) L.skin = P->skins[0];
  else if (std::find(ccPalette("skin2").begin(), ccPalette("skin2").end(), L.skin) == ccPalette("skin2").end()) L.skin = ccPalette("skin2")[8];   // (from another people's tones back to a natural one)
  L.hair = P->hair; L.ears = P->ears; L.muzzle = P->muzzle; L.tailKind = P->tail; L.eyes = P->eyes;
  L.shape.height = P->height; L.shape.build = P->build;
  L.tusks = L.snout = L.tail = L.nose = false; L.horns = "none";
  if (key == "dwarf" && L.sex != "f") L.beard = "full";
  else if (key == "plumed" || key == "leafkin" || key == "finfolk" || key == "frogkin" || key == "automaton") L.beard = "none";
  if (key == "plumed") L.hornCol = "#d8a030";
  if (key == "finfolk") { L.hornCol = "#4a8aa0"; L.pattern = "scales"; L.patternCol = "#2a5a6a"; }
  if (key == "leafkin") { L.hairCol = "#5e7a3a"; L.pattern = "bark"; L.patternCol = "#4a3a2a"; }
  if (key == "vulpin") L.hairCol = L.skin;
  if (key == "simian") { L.hairCol = "#3a2a20"; L.brows = "bushy"; }
  if (key == "automaton") { L.eyeCol = "#40c0d0"; L.pattern = "none"; }
  if (key == "frogkin") { L.mouth = "wide"; L.eyes = "large"; }
  if (key == "gnome") L.nose = true;
}

CharLook ccNewLook(std::optional<u32> seed, const std::string& sex) {
  CharLook L = ccDefaultLook(seed, sex);
  Mulberry32 R(seed ? *seed * 7919u + 13u : (u32)(unixMillis() * 2246822519ull >> 9) | 1u);
  auto pick = [&](const CCList& l) { return l[(size_t)std::floor(R() * l.size())].first; };
  auto pickS = [&](const std::vector<std::string>& a) { return a[(size_t)std::floor(R() * a.size())]; };
  const bool f = L.sex == "f";
  ccClothesFromOutfit(L);   // (its outfit to clothes: then a kit over it)
  L.version = 2;
  L.shape.headShape = "round";   // (the made head is rounded, as the suit's helmet is)
  if (L.ears == "none" && R() < 0.3) L.ears = "round";
  L.skin = pickS(ccPalette("skin2"));
  L.noseShape = pick(ccList2("nose"));
  if (L.noseShape == "none") L.noseShape = "straight";
  L.cheeks = R() < 0.6 ? "none" : pick(ccList2("cheeks"));
  L.age = R() < 0.7 ? "young" : "adult";
  L.underwear = f ? (R() < 0.5 ? "band" : "vest") : (R() < 0.7 ? "smalls" : "drawers");
  L.underCol = pickS(underwearPalette());
  L.brows = R() < 0.6 ? "plain" : pick(ccList2("brows2"));
  if (L.brows == "none") L.brows = "plain";
  if (R() < 0.15) L.hairTips = pickS(ccPalette("hair2"));
  const auto& K = startKits();
  ccApplyKit(L, K[(size_t)std::floor(R() * K.size())].key);
  return L;
}

// ------------------------------------------------------------------ files
fs::path charactersDir() { return userSub("characters"); }

std::string sanitizeName(const std::string& s) {
  std::string o;
  for (char c : s) o += (std::isalnum((unsigned char)c) || c == '-' || c == '_' || c == ' ') ? c : '_';
  while (!o.empty() && o.back() == ' ') o.pop_back();
  while (!o.empty() && o.front() == ' ') o.erase(o.begin());
  if (o.size() > 48) o.resize(48);
  return o.empty() ? "character" : o;
}

std::vector<std::string> listCharacters() {
  std::vector<std::string> out;
  std::error_code ec;
  for (auto& e : fs::directory_iterator(charactersDir(), ec)) {
    if (!e.is_regular_file() || e.path().extension() != ".json") continue;
    out.push_back(e.path().stem().string());
  }
  std::sort(out.begin(), out.end());
  return out;
}

bool saveCharacter(const std::string& nameIn, const CharLook& L, const SkinImage& skin, const SkinImage* own) {
  std::string name = sanitizeName(nameIn);
  auto png = encodeSkinPng(skin);
  json j = {{"format", "dokuquest-character"}, {"version", L.version >= 2 ? 2 : 1}, {"name", name}, {"look", L.toJson()}, {"body", L.shape.toJson()},
            {"slim", skin.slim}, {"skin", base64Encode(png.data(), png.size())}};
  if (L.version >= 2 && L.own && own && own->valid()) { auto op = encodeSkinPng(*own); j["own"] = base64Encode(op.data(), op.size()); j["ownSlim"] = own->slim; }   // (your own skin, for the base)
  bool ok = writeJson(charactersDir() / (name + ".json"), j);
  invalidateCharacter("creator:" + name);
  return ok;
}

bool loadCharacter(const std::string& name, CharLook& L, SkinImage& skin) {
  auto j = readJson(charactersDir() / (sanitizeName(name) + ".json"));
  if (!j || !j->is_object()) return false;
  L = CharLook::fromJson(j->value("look", json::object()));
  if (j->contains("body")) L.shape = BodyShape::fromJson((*j)["body"]);
  bool have = false;
  if (j->contains("skin") && (*j)["skin"].is_string()) {
    auto png = base64Decode((*j)["skin"].get<std::string>());
    have = !png.empty() && loadSkinPngData(png.data(), png.size(), skin);
    if (have && j->contains("slim")) skin.slim = j->value("slim", skin.slim);
  }
  if (!have) ccPaintSkin(L, skin);
  return true;
}

// a version 2 character's base: its body in underwear (or your own skin under its 3D look), no clothes
static bool characterBase(const std::string& name, const CharLook& L, SkinImage& out) {
  if (L.version < 2) return false;
  if (L.own) {
    auto j = readJson(charactersDir() / (sanitizeName(name) + ".json"));
    if (!j || !j->contains("own") || !(*j)["own"].is_string()) return false;
    auto png = base64Decode((*j)["own"].get<std::string>());
    SkinImage own;
    if (png.empty() || !loadSkinPngData(png.data(), png.size(), own)) return false;
    own.slim = j->value("ownSlim", own.slim);
    CharLook K = L;
    K.accSet.clear();
    ccPaintOverOwn(K, own, out);
    out.slim = own.slim;
    return true;
  }
  ccPaintBase(L, out);
  return true;
}

// ------------------------------------------------------------------ references
namespace {
std::mutex g_mu;
std::map<std::string, std::shared_ptr<const CharacterSpec>>& cache() { static auto* m = new std::map<std::string, std::shared_ptr<const CharacterSpec>>(); return *m; }
}

// The skin he wears in place of the game's own (data/textures/entity/herobrine/herobrine.png, named by mobs.json), as a
// resolveCharacter reference; "" = none, the game's. In order: the player's own skin for him wherever under
// userDir()/skins they put it (skins/herobrine.png first, then any .png named for him there or in a folder of his), the
// Texture Studio's own picture of him (userDir()/textures/entity/herobrine/herobrine.png), then the resource pack the
// player chose — never the game's own DokuQuest Base, which must not cover the game's data/textures art. Looked for
// again every 10 s, so a skin dropped in while playing is picked up.
std::string herobrineSkinRef() {
  static std::mutex mu; std::lock_guard<std::mutex> lk(mu);
  static std::string found; static double at = -1e9;
  const double now = nowSeconds();
  if (now - at < 10) return found;
  at = now;
  const std::string was = found;
  found.clear();
  auto lower = [](std::string s) { for (auto& c : s) c = (char)std::tolower((unsigned char)c); return s; };
  std::error_code ec;
  const fs::path sd = skinsDir();
  if (fs::exists(sd / "herobrine.png", ec)) found = "user:" + (sd / "herobrine.png").string();
  else if (fs::is_directory(sd, ec)) for (auto it = fs::recursive_directory_iterator(sd, ec); it != fs::recursive_directory_iterator(); it.increment(ec)) {
    if (ec) break;
    const fs::path& p = it->path();
    if (lower(p.extension().string()) != ".png") continue;
    if (lower(fs::relative(p, sd, ec).string()).find("herobrine") != std::string::npos) { found = "user:" + p.string(); break; }
  }
  if (found.empty()) {
    const fs::path mine = userDir() / "textures" / "entity" / "herobrine" / "herobrine.png";
    if (fs::exists(mine, ec)) found = "user:" + mine.string();
  }
  if (found.empty()) if (PackFS* P = activePack(); P && P->hasTextures()) {
    // (the game's own pack is opened from dataDir(); a player's pack from userDir()/resourcepacks)
    const std::string pp = P->path().lexically_normal().string(), dd = dataDir().lexically_normal().string();
    if (pp.rfind(dd, 0) != 0) {
      const std::string ref = "pack:" + P->name() + ":herobrine";
      if (registeredSkin(ref)) found = ref;
      else if (auto b = P->read(P->texRoot + "entity/herobrine/herobrine.png")) {
        SkinImage s; std::string err;
        if (loadSkinPngData(b->data(), b->size(), s, &err)) { registerSkin(ref, s); found = ref; }
        else DQ_WARN("his skin in resource pack '%s': %s", P->name().c_str(), err.c_str());
      }
    }
  }
  if (found != was) DQ_LOG("his skin: %s", found.empty() ? "the game's own (data/textures/entity/herobrine/herobrine.png)" : found.c_str());
  return found;
}

std::shared_ptr<const CharacterSpec> resolveCharacter(const std::string& ref) {
  // his: the player's own skin for him wins over the game's (the cache is keyed by the file it came from)
  if (ref.find("herobrine") != std::string::npos && ref.rfind("user:", 0) != 0 && ref.rfind("pack:", 0) != 0) {
    const std::string u = herobrineSkinRef();
    if (!u.empty()) return resolveCharacter(u);
  }
  {
    std::lock_guard<std::mutex> l(g_mu);
    auto it = cache().find(ref);
    if (it != cache().end()) return it->second;
  }
  auto spec = std::make_shared<CharacterSpec>();
  spec->ref = ref;
  bool ok = false;
  if (startsWith(ref, "creator:")) {
    CharLook L;
    if (loadCharacter(ref.substr(8), L, spec->skin)) {
      spec->body = L.shape; spec->cape = L.cape == "none" ? "" : L.cape; ok = true;
      SkinImage base;
      if (characterBase(ref.substr(8), L, base)) { spec->skin = base; spec->baseBody = true; spec->creation = L.clothes; }   // (version 2: clothes are worn items)
    }
  } else if (auto r = registeredSkin(ref)) { spec->skin = *r; ok = true; }
  else if (!ref.empty()) {
    auto [file, arms] = skinArms(ref.rfind("user:", 0) == 0 ? ref.substr(5) : ref);
    std::string err;
    fs::path p = fs::path(file).is_absolute() ? fs::path(file) : skinsDir() / file;
    // ship assets: a bare ".png" skin not found in userDir()/skins falls back to data/<file>
    // (herobrine.png ships with the game alongside tiles.png, so mobs.json can name it directly).
    if (!fs::path(file).is_absolute() && !fs::exists(p)) p = dataDir() / file;   // (read with readBinary: the archive too)
    if (loadSkinFile(p, spec->skin, &err)) {
      DQ_LOG("skin '%s': loaded from %s", ref.c_str(), p.string().c_str());
      // the arms asked for, but never classic arms on a skin seen to be slim (the strips a slim arm leaves are empty or one
      // flat colour): drawn as classic, those strips were black stripes down each arm (Kait's, saved with Classic chosen)
      if (!arms.empty() && !spec->skin.legacy && !(arms == "classic" && spec->skin.slim)) spec->skin.slim = arms == "slim";
      ok = true;
    } else DQ_WARN("skin '%s': %s", ref.c_str(), err.c_str());
  }
  if (!ok) spec->skin = paintDefaultSkin();
  spec->hash = spec->skin.hash() ^ (spec->body.hash() * 31) ^ std::hash<std::string>()(spec->cape);
  std::lock_guard<std::mutex> l(g_mu);
  cache()[ref] = spec;
  return spec;
}

json skinPayload(const std::string& ref) {
  if (ref.empty()) return json();
  auto spec = resolveCharacter(ref);
  if (!spec || !spec->skin.valid()) return json();
  SkinImage shown = spec->skin;
  if (spec->baseBody) dressSkin(shown, spec->creation);   // (a made body: in the clothes it was made in)
  std::vector<u8> png = encodeSkinPng(shown);
  if (png.empty()) return json();
  json j = {{"png", base64Encode(png.data(), png.size())}, {"slim", spec->skin.slim}};
  if (!spec->body.plain()) j["body"] = spec->body.toJson();
  if (!spec->cape.empty()) j["cape"] = spec->cape;
  return j;
}

void registerNetSkin(const std::string& ref, const json& payload) {
  if (!payload.is_object() || !payload.contains("png") || !payload["png"].is_string()) return;
  auto spec = std::make_shared<CharacterSpec>();
  spec->ref = ref;
  auto png = base64Decode(payload["png"].get<std::string>());
  std::string err;
  if (png.empty() || !loadSkinPngData(png.data(), png.size(), spec->skin, &err)) { DQ_WARN("net skin %s: %s", ref.c_str(), err.c_str()); return; }
  spec->skin.slim = payload.value("slim", spec->skin.slim);
  if (payload.contains("body") && payload["body"].is_object()) spec->body = BodyShape::fromJson(payload["body"]);
  spec->cape = payload.value("cape", std::string());
  spec->hash = spec->skin.hash() ^ (spec->body.hash() * 31) ^ std::hash<std::string>()(spec->cape);
  std::lock_guard<std::mutex> l(g_mu);
  cache()[ref] = spec;
}

void invalidateCharacter(const std::string& ref) {
  std::lock_guard<std::mutex> l(g_mu);
  if (ref.empty()) cache().clear(); else cache().erase(ref);
}

} // namespace dq
