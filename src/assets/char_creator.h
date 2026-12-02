// assets/char_creator.h — the voxel character creator's data (port of ui/creator.js: the look, its option
// tables, ccDefaultLook and the skin painter ccPaintSkin; plus gear3d.js's "3D character" look in the skin's
// spare pixels), character model files and skin references.
//
// A character is a CharLook (everything the creator picks) painted into a 64x64 skin; a 3D character also
// writes its gear look (hair, beards, ears, horns, hats, robes, cloaks ...) into the skin's spare corner
// (gearWrite), so the skin alone rebuilds the whole voxel character anywhere (other players, exports).
// The body shape sliders (height, build, head, legs, head shape) travel in the character file.
//
// Files: userDir()/characters/<name>.json = {"format":"dokuquest-character","version":1,"name",
//   "look":{...CharLook}, "body":{...BodyShape}, "skin":"<base64 png>"}; Settings::skin = "creator:<name>".
//
// Version 2 (the full creator, docs/research/CHARACTER_CREATOR_NOTES.md part 5): the look is a base body that always
// wears underwear, a detailed face, hair and extras, and the creation clothes are garments (sim/clothing.h) handed out as
// items at the first spawn and worn in Player::clothes; the skin painted from a version 2 look is that base (what the
// clothes go over: assets/garment_paint.h dressSkin), and the file's "skin" picture the dressed one (exports, other
// computers). A version 1 look (an older character) keeps the outfit painted in its skin, as it always had, until it is
// opened and saved in the creator, which turns its outfit into creation clothes (ccClothesFromOutfit).
#pragma once
#include "assets/skin.h"
#include "assets/gear3d.h"
#include "sim/clothing.h"
#include <set>

namespace dq {

struct CharLook {
  // creator.js ccDefaultLook fields
  std::string species = "human", sex = "m", body = "broad", skin = "#d0a07c";
  std::string hair = "short", hairCol = "#4a2c18", beardCol, beard = "none";
  std::string eyes = "round", eyeCol = "#3a5ab0", eyeCol2, mouth = "plain", marks = "none";
  std::string horns = "none", hornCol = "#2a2a30", ears = "round";
  bool tusks = false, snout = false, scales = false, tail = false, nose = false;
  std::string outfit = "traveller";
  std::array<std::string, 4> cols{"#7a6a4a", "#5a7a5a", "#4a4a3a", "#3a2414"};
  bool hood = false, cloak = false;
  std::string hat = "none", helm = "show";
  u32 seed = 1;
  std::string shoes = "boots", belt = "plain", gloves = "none", neck = "none", eyewear = "none";
  std::set<std::string> accSet;        // accessories picked by hand (worn over your own skin too)
  bool model3d = true, own = false;    // a 3D character (gear shapes) / your own skin under it
  // the voxel creator's additions
  std::string brows = "plain";         // plain | thick | thin | none (version 2: and arched, angry, worried, joined, bushy)
  std::string cape = "none";           // a cape worn when no cape item is (an item key: red_cape ...)
  BodyShape shape;
  // ---- version 2: the full creator
  int version = 1;                     // 1: the outfit is painted in (older characters); 2: clothes are garments
  std::string browCol;                 // "" = the hair's
  std::string noseShape = "straight";  // straight button broad long hooked flat snub none
  std::string lipCol;                  // "" = the skin's own mouth
  std::string cheeks = "none";         // none high round hollow freckled
  std::string age = "young";           // young adult weathered elder
  std::string markCol = "#c03030";     // war paint, markings and stripes
  std::string hairTips;                // "" none, else the colour of the ends / a streak
  std::string pattern = "none";        // spots stripes freckles scales bark crystal (the skin's own, all over)
  std::string patternCol = "#5a3a2a";
  std::string underwear = "smalls";    // sim/clothing.h underwearCuts
  std::string underCol = "#e8e0cc";
  std::string kit;                     // the starting kit the clothes came from ("" = picked one by one)
  // version 2's parts (assets/look_parts.h; hair, beard and ears take its lists' keys): a muzzle or beak, a tail; the
  // horns' colour is the beak's and fins' too
  std::string muzzle = "none", tailKind = "none";
  std::array<Garment, CL_COUNT> clothes;   // the creation clothes (handed out at the first spawn)

  json toJson() const;
  static CharLook fromJson(const json& j);
};

// option tables (key, label) — the original's lists, in its order
using CCList = std::vector<std::pair<std::string, std::string>>;
const CCList& ccList(const std::string& name);   // hair shoes belt gloves neck eyewear beard eyes mouth marks horns ears hat species brows headShape cape
struct CCOutfit { std::string key, name; std::array<std::string, 4> cols; };
const std::vector<CCOutfit>& ccOutfits();
const CCOutfit* ccOutfit(const std::string& key);
const std::vector<std::string>& ccPalette(const std::string& name);   // skin hair eye horn outfit
// CC_FEATS (Plain, Tusks, Snout & scales, Tail, Big nose, Scales)
int ccFeatCount();
const char* ccFeatName(int i);
int ccFeatIndex(const CharLook& L);
void ccSetFeat(CharLook& L, int i);
// a people's usual features (CC_SPECIES), applied when switching species
void ccSetSpecies(CharLook& L, const std::string& species);
// cycle a list option by d (the creator's arrows), with the original's side rules (sex, outfit colours ...)
void ccCycle(CharLook& L, const std::string& key, int d);

CharLook ccDefaultLook(std::optional<u32> seed, const std::string& sex = "");   // "" = either
// version 2: a fresh look for the full creator (a base body in underwear, a starting kit of clothes); seed for the same one
CharLook ccNewLook(std::optional<u32> seed, const std::string& sex = "");
// an older (version 1) look's outfit, shoes, belt, gloves, neck, eyewear and hat as creation clothes; the look becomes version 2
void ccClothesFromOutfit(CharLook& L);
// the creation clothes from a starting kit (sim/clothing.h startKits)
void ccApplyKit(CharLook& L, const std::string& kit);
// paint a version 2 look's base: the body, face, hair and extras in its underwear, no clothes (what clothes go over)
void ccPaintBase(const CharLook& L, SkinImage& out);
// a made character's parts as the record its skin carries (assets/look_parts.h)
struct LookParts;
LookParts ccLookParts(const CharLook& L);
// a people's own look (assets/look_parts.h lookPeoples): its tones, its usual parts and proportions
void ccApplyPeople(CharLook& L, const std::string& people);
// the option tables the full creator adds (key, label): eyes2 brows2 nose mouth2 marks2 cheeks age hair2 beard2 pattern lips
const CCList& ccList2(const std::string& name);
// paint the look into a skin (creator.js ccPaintSkin + gear3d.js's 3D look); acc (optional, 4096) marks accessory pixels
void ccPaintSkin(const CharLook& L, SkinImage& out, std::vector<u8>* acc = nullptr);
// the look over your own skin: only the accessories picked by hand and the 3D look's corner are written over it
void ccPaintOverOwn(const CharLook& L, const SkinImage& own, SkinImage& out);
GearLook ccGearLook(const CharLook& L);

// character files
fs::path charactersDir();
std::vector<std::string> listCharacters();
bool saveCharacter(const std::string& name, const CharLook& L, const SkinImage& skin, const SkinImage* own = nullptr);   // own: your own skin under a 3D look (version 2 keeps it for the base)
bool loadCharacter(const std::string& name, CharLook& L, SkinImage& skin);
std::string sanitizeName(const std::string& s);

// a skin reference resolved: the picture and the body shape the renderer builds from
struct CharacterSpec {
  std::string ref;
  SkinImage skin;
  BodyShape body;
  std::string cape;          // the creator's cosmetic cape ("" = none)
  u64 hash = 0;              // skin + body
  bool baseBody = false;     // a version 2 character: the skin is the body in its underwear, its clothes are worn items
  u32 gloved = 0;            // its hands already painted in a sealed suit's gloves (this colour; render/char_layer.cpp)
  std::array<Garment, CL_COUNT> creation;   // ... and the clothes it was made in (handed out at the first spawn)
};
std::string herobrineSkinRef();   // the player's own skin for him (skins/, their textures/, their chosen pack) as a skin reference; "" = the game's
std::shared_ptr<const CharacterSpec> resolveCharacter(const std::string& ref);   // cached; never null (falls back to the default skin)
// skins over the network (net/protocol.h netSkinHook): what another computer needs to draw a reference (the picture,
// arms, body shape and cape; null for none), and one received, registered under its net name for resolveCharacter
json skinPayload(const std::string& ref);
void registerNetSkin(const std::string& ref, const json& payload);
void invalidateCharacter(const std::string& ref = "");                          // "" = all (after saving a skin or character)

} // namespace dq
