// render/item_layers.cpp — the first-person hand with the held item, and dropped items (voxel models).
#include "render/ship_view.h"
#include "sim/attack_moves.h"
#include "sim/maps.h"
#include "sim/treasure_maps.h"
#include "sim/land_physics.h"
#include "render/char_anim.h"
#include "ui/book_ui.h"
#include "render/content_draw.h"
#include "ui/cinematic.h"
#include "assets/item_build.h"
#include "render/book_model.h"
#include "render/journal_model.h"
#include "render/tablet_glass.h"
#include "assets/tablet_model.h"
#include "ui/book.h"
#include "ui/held_book.h"
#include "render/content_draw.h"
#include "core/tool_parts.h"
#include "render/item_layers.h"
#include "assets/ship_hull.h"
#include "assets/station_hull.h"
#include "world/land.h"
#include "render/place_pop.h"
#include "sim/piles.h"
#include "render/pack_geom.h"
#include "render/char_layer.h"
#include "render/char_blend.h"
#include "render/chest_layer.h"
#include "client/app.h"
#include "assets/tileset.h"
#include "assets/voxel_paint.h"
#include "assets/gui_textures.h"
#include "assets/item_lowpoly_armour.h"
#include "core/registry.h"
#include "core/item_glint.h"
#include "render/rod_tip.h"
#include "render/instruments.h"
#include "sim/fishing.h"
#include <cstdlib>
#include <cstdio>

namespace dq {
void registerVisitorHullLayer();
void registerSpacePlacesLayer();   // render/space_places_layer.cpp
// a book's cover colour (0: not a book drawn as one): the plain book, the old books, written, being written, enchanted
u32 bookCoverOf(const std::string& id) {
  if (id == "book") return 0x7A4A24;
  if (id == "written_book") return 0x3A2E6A;
  if (id == "writable_book") return 0x6A4A2A;
  if (id == "enchanted_book") return 0x5A2A8A;
  if (id.rfind("lore_", 0) == 0) return 0x5A3418;
  return 0;
}
// (declared out here: MSVC gives a function declared inside a block the global namespace, so these never linked on Windows)
void registerPaintingLayer();
void registerSwingLayer();
void registerMovingLayer();   // render/moving_layer.cpp
void registerFelledLayer();   // render/felled_layer.cpp
void registerSignLayer();
void registerMonitorLayer();
void registerShipScreensLayer();
void registerWorldScreensLayer();   // render/world_screens_layer.cpp
void registerPropLayer();
void registerSkinLayer();
void registerHoloLayer();
void registerTrailLayer();
void registerStandLayer();
void registerHeldLightFx();
void registerWinterVillageLayer();
void registerColourFilterLayer();
void registerNetherGradeLayer();
void registerPostLayer();   // render/post_layer.cpp
void registerDreamlightLayer();
void registerStatueLayer();
void registerHeadLayer();   // render/head_layer.cpp
void registerNetherFxLayer();   // render/nether_fx_layer.cpp
void registerPlanetFxLayer();   // render/planet_fx_layer.cpp
void registerWeaponTrailLayer();   // render/weapon_trail_layer.cpp
void registerMultitoolBeamLayer();   // render/multitool_beam_layer.cpp
void registerFurnaceLayer();   // render/furnace_layer.cpp
void registerHandsFurnaces();   // render/hands_furnaces.cpp
void registerBurningFx();       // render/fire_fx.cpp
void registerHandsChests();     // render/hands_chests.cpp
void registerSkyBodiesLayer();  // render/sky_bodies.cpp
void registerRoundGlobeLayer();  // render/round_globe_layer.cpp
void registerTravelFxLayer();   // render/travel_fx_layer.cpp
void registerPackFlames();      // render/pack_flames.cpp

void registerItemLayers() {
  static bool done = false;
  if (done) return;
  done = true;
  registerRenderLayer([](GameSession&) { return std::make_shared<HeldItemLayer>(); });
  registerRenderLayer([](GameSession&) { return std::make_shared<DroppedItemLayer>(); });
  registerPileLayer();   // piles and placed backpacks (render/pile_layer.cpp)
  registerPlacePopLayer();   // a placed block pops (render/place_pop.cpp)
  registerPaintingLayer();   // render/painting_layer.cpp
  registerSwingLayer();
  registerMovingLayer();
  registerFelledLayer();
  registerSignLayer();           // render/sign_layer.cpp
  registerMonitorLayer();        // render/monitor_layer.cpp: the ship computers' screens
  registerPropLayer();           // render/prop_layer.cpp: the low-poly props where their blocks stand
  registerSkinLayer();           // render/skin_layer.cpp: the low-poly skin of rooms walled with frame blocks
  registerHullLayer();           // render/hull_layer.cpp: the ship's sculpted hull round its rooms (assets/ship_hull.h)
  registerVisitorHullLayer();    // render/visitor_hull_layer.cpp: travellers' own ships in this world (sim/visitor_ships.h)
  registerShipOutsideLayer();    // render/ship_outside_layer.cpp: the world outside the flying ship, the ship's rooms from outside
  registerShipCombatLayer();     // render/ship_combat_layer.cpp: the ship's fight: raiders and bolts
  registerShipThrustFx();       // render/ship_thrust_fx.cpp: the ship's small jets
  registerPackFlames();          // render/pack_flames.cpp: the flames out of a worn jetpack's or thruster pack's nozzles
  registerStationLayer();        // render/station_layer.cpp: a station's outside, round its rooms or in the sky (assets/station_hull.h)
  registerShipSnapsLayer();      // render/ship_snaps_layer.cpp: the hands-on builder's lit places on your ship at the build pad
  registerSpacePlacesLayer();    // render/space_places_layer.cpp: asteroid fields, derelicts, ships and pirates in a system's space
  registerShipScreensLayer();    // render/ship_screens_layer.cpp: the ship kit's live status screens and power boards
  registerWorldScreensLayer();   // render/world_screens_layer.cpp: the screens used where they stand (ui/world_screens.h)
  registerHoloLayer();           // render/holo_layer.cpp: the ship kit's holo panels and the star table's orrery
  registerTrailLayer();          // render/trail_layer.cpp: the arenas' pillars of light, the Rift Compass panel's needle, the rift's sky
  registerRoundGlobeLayer();     // render/round_globe_layer.cpp: a round planet seen from space, from its own land
  registerSkyBodiesLayer();      // render/sky_bodies.cpp: the star system's planets and moons in the sky (the Sky Kit)
  registerTravelFxLayer();       // render/travel_fx_layer.cpp: the trip and the jump seen and felt from aboard
  registerStandLayer();         // render/stand_layer.cpp         // render/swing_layer.cpp
  registerHeldLightFx();       // render/held_light_fx.cpp
  registerWinterVillageLayer();   // render/winter_village_layer.cpp (December)
  registerPostLayer();           // the built-in shader levels and full shader packs' post passes
  registerColourFilterLayer();   // render/colour_filter_layer.cpp
  registerNetherGradeLayer();    // render/nether_grade_layer.cpp
  registerDreamlightLayer();     // render/dreamlight_layer.cpp
  registerStatueLayer();   // render/statue_layer.cpp
  registerLecternLayer();   // books on lecterns (render/lectern_layer.cpp)
  registerChestLayer();     // chest lids that open with the chest's screen (render/chest_layer.cpp)
  registerFpBow();          // the bow drawn in first person (render/fp_bow.cpp)
  registerWeaponTrailLayer();   // a swing's trail while it is live (render/weapon_trail_layer.cpp)
  registerMultitoolBeamLayer();   // the multitool's beam and bolts (render/multitool_beam_layer.cpp)
  registerFurnaceLayer();   // fuel and fire inside furnaces (render/furnace_layer.cpp)
  registerFallenLayer();    // the fallen adventurers as real skeletons (render/fallen_layer.cpp)
  registerStrungLayer();    // chains and ropes strung between blocks (render/strung_layer.cpp)
  registerAirLineLayer();   // the air line's cords, its posts' lamps, the ship's beam (render/air_line_layer.cpp)
  registerSpawnerLayer();   // the spinning monster inside a monster cage (render/spawner_layer.cpp)
  registerStationWorkLayer();
  registerStationCards(); registerCinematicHands(); // your arms at the crafting table scene (render/cinematic_hands.cpp)
  registerActivityLayer();  // what the others are up to: typing, in a menu, dozing (render/activity_layer.cpp)
  registerTroughLayer();    // the food lying in a feeding trough (render/trough_layer.cpp)
  registerHandsFurnaces();   // the hands-on stations' furnace, smoker and blast furnace (render/hands_furnaces.cpp)
  registerBurningFx();       // creatures, players and arrows on fire (render/fire_fx.cpp)
  registerHandsChests();     // the hands-on stations' chest: its lid, buttons, tray and heap (render/hands_chests.cpp)
  registerWaystoneLayer();  // the waystones' runes lit for the ones you know, motes, their names (render/waystone_layer.cpp)
  registerHeadLayer();      // placed mob heads (render/head_layer.cpp)
  registerNetherFxLayer();  // the Nether lands' eruptions, embers, fumes and glints (render/nether_fx_layer.cpp)
  registerPlanetFxLayer();  // the other worlds' vents breathing (render/planet_fx_layer.cpp)
}

// ------------------------------------------------------------------ the arm
const VoxelModel& firstPersonArm() {
  if (const VoxelModel* skinArm = localPlayerArm()) return *skinArm;   // the skin's own arm and sleeve (render/char_layer)
  static VoxelModel& arm = *new VoxelModel();   // kept past exit (no GL calls after the context is gone)
  static std::string builtFor;
  const TileSet& ts = app().tiles;
  std::string stamp = ts.packName + "#" + std::to_string(ts.count);
  if (builtFor == stamp && arm.ready()) return arm;
  builtFor = stamp;
  // a hand 8 x 11 x 8 voxels under a sleeve 8 x 13 x 8 (the original's boxes: hand -0.33..0, sleeve 0..0.42)
  VoxelGrid g(ivec3(8, 24, 8));
  auto tileOf = [&](const char* n) { auto it = ts.index.find(n); return it == ts.index.end() ? -1 : it->second; };
  int skin = tileOf("skin"), sleeve = tileOf("sleeve");
  for (int z = 0; z < 8; z++) for (int y = 0; y < 24; y++) for (int x = 0; x < 8; x++) {
    bool hand = y < 11; int y0 = hand ? 0 : 11, h = hand ? 11 : 13, t = hand ? skin : sleeve;
    // the whole tile on each face of the part (models.js addBox); a voxel takes the face it lies on
    vec3 n((x + 0.5f) / 8, (y - y0 + 0.5f) / h, (z + 0.5f) / 8);
    float d[6] = {1 - n.x, n.x, 1 - n.y, n.y, 1 - n.z, n.z};
    int f = 4; for (int i : {5, 0, 1, 2, 3}) if (d[i] < d[f] - 1e-4f) f = i;
    float s = f == 0 ? 1 - n.z : f == 1 ? n.z : f == 2 ? n.x : f == 3 ? 1 - n.x : f == 4 ? n.x : 1 - n.x;
    float tt = f == 2 || f == 3 ? n.z : 1 - n.y;
    u32 c = t >= 0 ? tileVoxel(ts, t, (int)(s * ts.size), (int)(tt * ts.size)) : 0;
    if (!c) c = hand ? voxRGBA(214, 168, 128) : voxRGBA(70, 110, 160);
    g.set(x, y, z, c | 0xFF000000u);
  }
  VoxelMeshData md; buildVoxelMesh(g, md);
  arm.gl.upload(md);
  arm.frame.voxel = 1.f / 32; arm.frame.origin = vec3(-0.125f, -0.34375f, -0.125f);
  arm.size = g.size; arm.kind = VoxelModel::Block; arm.built = true; arm.key = "player_arm";
  return arm;
}

// ------------------------------------------------------------------ held item (local.js hand())
namespace {
const vec3 FP_HAND(0.56f, -0.5f, -0.72f);   // where the first-person arms sit (x right, y up, -z ahead)
inline float wrapA(float a) { return std::fmod(std::fmod(a + PI * 3, TAU) + TAU, TAU) - PI; }
// the classic first-person swing, turned about the fist: the item chops forward and down and eases back
// (an empty hand punches instead)
mat4 armSwing(const mat4& am, float side, float sp, bool empty, bool mining = false, bool pick = false, float look = 0, float pumpK = 0) {
  float r = std::sqrt(sp), f = std::sin(sp * sp * PI), f1 = std::sin(r * PI), D = PI / 180;
  float k = empty ? -0.3f : 0.35f;
  vec3 pv = vec3(am[1]) * k + vec3(am[3]);   // turn about the shoulder end
  mat4 S(1);
  const float pk = pumpK > 0 ? pumpK : (mining && pick ? 1.f : 0.f);   // a dig or a place keeps the pump for the whole swing
  if (empty) S = glm::translate(S, vec3(side * -0.3f * f1, 0.1f * std::sin(r * TAU) + 0.05f * f1, -0.38f * std::sin(sp * PI)));
  else if (pk > 0) {
    // the elbow pumps. The shoulder tips with the look (up raises the pick, down lowers it).
    const float aim = std::clamp(look, -1.1f, 1.1f) * 0.38f;
    const vec3 along = vec3(am[1]), origin = vec3(am[3]);
    const vec3 shoulder = origin + along * 0.36f, elbow0 = origin + along * 0.12f;
    const vec3 elbow = shoulder + vec3(glm::rotate(mat4(1), aim, vec3(1, 0, 0)) * vec4(elbow0 - shoulder, 0));
    const float pump = (std::sin(sp * PI) * -62.f * D + f1 * -8.f * D) * pk;
    S = glm::translate(mat4(1), elbow);
    S = glm::rotate(S, pump, vec3(1, 0, 0));
    S = glm::translate(S, -elbow);
    S = glm::translate(S, shoulder);
    S = glm::rotate(S, aim, vec3(1, 0, 0));
    S = glm::translate(S, -shoulder);
  } else {
    S = glm::translate(S, vec3(side * -0.4f * f1, 0.2f * std::sin(r * TAU), -0.2f * std::sin(sp * PI)));
    S = glm::translate(S, pv);
    const float sideK = mining ? 0.45f : 1.f;   // mining: a straighter chop down into the block
    S = glm::rotate(S, side * f * -20 * D * sideK, vec3(0, 1, 0));
    S = glm::rotate(S, side * f1 * -20 * D * sideK, vec3(0, 0, 1));
    S = glm::rotate(S, f1 * (mining ? -68.f : -58.f) * D, vec3(1, 0, 0));
    S = glm::translate(S, -pv);
  }
  return S * am;
}
}

void HeldItemLayer::update(GameSession& s, double dt) {
  time += dt;
  Player* p = s.player;
  if (!p) return;
  // development aid: DQ_DEV_ITEMS="held,offhand,drop1,drop2..." puts items in the hands and drops the rest
  // in front of you (to look at the voxel models in a smoke test)
  static bool devDone = false;
  static int devBlockFrames = 0;
  if (++devBlockFrames == 60) {
    if (const char* db = std::getenv("DQ_DEV_BLOCKS")) {   // "dx,dy,dz,key;..." set blocks about your feet once the land is in (screenshots)
      for (auto& one : splitStr(db, ';')) {
        auto f = splitStr(one, ',');
        if (f.size() < 4) continue;
        const BlockId id = reg().blockId(f[3]);
        if (!id && f[3] != "air") continue;
        s.world().setBlock(ifloor(p->pos.x) + std::atoi(f[0].c_str()), ifloor(p->pos.y) + std::atoi(f[1].c_str()), ifloor(p->pos.z) + std::atoi(f[2].c_str()), id, 0, SetFlags::Urgent);
      }
    }
    if (const char* dp = std::getenv("DQ_DEV_PILES")) {   // "dx,dy,dz,item,n;..." an ingot or log pile of n about your feet
      for (auto& one : splitStr(dp, ';')) {
        auto f = splitStr(one, ',');
        if (f.size() < 5) continue;
        const int x = ifloor(p->pos.x) + std::atoi(f[0].c_str()), y = ifloor(p->pos.y) + std::atoi(f[1].c_str()), z = ifloor(p->pos.z) + std::atoi(f[2].c_str());
        ItemStack st(f[3], std::atoi(f[4].c_str()));
        if (pilePlace(s.world(), x, y, z, st)) while (!st.empty() && pileAdd(s.world(), x, y, z, st)) {}
      }
    }
  }
  if (!devDone) {
    devDone = true;
    if (const char* dm = std::getenv("DQ_DEV_MIX")) {   // "kind;material": a part tool of that makeup in hand ("pickaxe;@copper=0.60,zinc=0.40")
      const std::string v = dm; const size_t sc = v.find(';');
      ItemStack t;
      if (sc != std::string::npos && makePartTool(v.substr(0, sc), std::vector<std::string>(partToolSections(v.substr(0, sc)), v.substr(sc + 1)), "stick", t)) p->held() = t;
    }
    if (const char* dv = std::getenv("DQ_DEV_ITEMS")) {
      for (const char* g : {"widget/button", "hud/hotbar", "hud/heart/full", "container/inventory"}) { GuiSprite gs = guiSprite(g); DQ_LOG("dev: gui sprite %s: %s %dx%d", g, gs.valid() ? "pack" : "none", gs.w, gs.h); }
      auto keys = splitStr(dv, ',');
      for (size_t i = 0; i < keys.size(); i++) {
        if (!reg().item(keys[i])) continue;
        if (i == 0) p->held() = ItemStack(keys[i], 1);
        else if (i == 1) { if (!p->offhand.empty()) p->offhand[0] = ItemStack(keys[i], 1); }
        else {
          auto e = std::make_unique<Entity>();
          e->type = "item"; e->realm = p->realm; e->noGravity = true;
          float a = p->yaw + (float)(i - 2) * 0.45f - 0.9f;
          e->pos = p->pos + vec3(-std::sin(a) * 2.2f, 0.4f, -std::cos(a) * 2.2f);
          e->data["stack"] = ItemStack(keys[i], (int)i * 9).toJson();
          s.level->spawn(std::move(e));
        }
      }
    }
  }
  float fdt = (float)std::min(dt, 0.1);
  bool menu = s.app.topScreen() != nullptr;
  // the step bob (player.js): its amount follows how fast you walk on the ground
  float hs = p->riding ? 0.f : std::hypot(p->vel.x, p->vel.z);   // the vehicle's speed is not a walk: the hands were thrashing in a moving boat
  bobAmt += ((p->onGround && !p->flying ? std::min(1.f, hs / 4.3f) : 0.f) - bobAmt) * std::min(1.f, fdt * 8);
  bob += hs * fdt * 1.6f;
  // what's in hand: a new thing comes up from below
  std::string key = p->carrying.is_object() ? std::string("carry") : p->held().empty() ? std::string() : p->held().id;   // picking something up: the arms rise
  if (key != lastHeld) {
    if (lastHeld != "\x01" && key != "carry" && lastHeld != "carry") {   // the swap: the old thing goes down, then the new one comes up
      if (swapT >= 1) { swapOld = lastStack; swapT = 0; }
      else if (swapT >= 0.4f) { swapOld = lastStack; swapT = 0.4f * std::sqrt(std::max(0.f, fpSwapLower(swapT))); }   // swapped again as it came up: down from where it is
      // (still going down: the old one keeps going; the newest comes up after it)
      equip = 1;
    } else equip = 0;
    lastHeld = key;
  }
  lastStack = p->held();
  if (swapT < 1) swapT = std::min(1.f, swapT + fdt / FP_SWAP_TIME);
  // an attack move in seamless first person: your own body's arm does the cut with the weapon in it (render/char_layer.cpp),
  // so the hand view goes down out of the way quickly, and comes back up once the move is over
  // (at once: the hand view's weapon and the body's would be two); the other hand's (a shield, a torch) stays
  u8 dm; float dt0;
  if (s.app.settings.fpBody && s.viewMode == 0 && ((p->atkMove && p->atkT < attackMove(p->atkMove).len) || devAttackPose(dm, dt0))) atkDown = 1;
  else if (atkDown > 0) atkDown = std::max(0.f, atkDown - fdt * 5);
  if (equip < 1) equip = std::min(1.f, equip + fdt * 5);
  {   // the hand's place by what you're doing (sprinting, landing, a ladder, swimming, drinking), eased
    auto ease = [&](float& v, float want, float k) { v += (want - v) * std::min(1.f, fdt * k); };
    ease(fps.sprint, p->sprinting && p->onGround && hs > 2 ? 1.f : 0.f, 6);
    ease(fps.climb, p->contacts.ladder && !p->onGround && !p->flying ? 1.f : 0.f, 8);
    ease(fps.swim, p->swimming || (p->inWater && !p->onGround) ? 1.f : 0.f, 5);
    ease(fps.drink, eatAnim > 0 && isDrinkItem(p->held().id) ? 1.f : 0.f, 10);
    ease(fps.read, s.app.topScreen() && std::string(s.app.topScreen()->id()) == "lectern_scene" ? 1.f : 0.f, 6);
    if (p->onGround && !wasGround && lastVy < -4) fps.land = clampv(-lastVy / 14, 0.3f, 1.f);
    fps.land = std::max(0.f, fps.land - fdt * 4);
    wasGround = p->onGround; lastVy = p->vel.y;
  }
  eatAnim = p->eatAnim;   // (the sim's bite: sim/controller.cpp eatFood)
  static const std::string devPose = [] { const char* v = std::getenv("DQ_DEV_POSE"); return std::string(v ? v : ""); }();
  if (devPose == "drink" || devPose == "eat") eatAnim = 0.3f;   // (screenshots: the hand held mid-drink / mid-bite)
  if (devPose == "run") p->sprinting = true;
  // the arm's swing is the player's own (Player::startSwing; sim/controller.cpp runs it at the held thing's pace). The hand
  // plays that one clock and what started it (Player::armJob), as the body does (render/char_layer.cpp): a tap at a
  // block is one dig, a block set down one place pump, a blow the classic swing, and nothing here starts a second one.
  {   // setting a thing down or taking it at a station (the cinematic scene's tap) is a use the scene makes, not the sim
    static double lastTap = -1; const double t = cinematicTapTime();
    if (t != lastTap) { if (lastTap >= 0 || t > 0) p->startSwing(2); lastTap = t; }
  }
  if (!menu && s.app.input.pressed(Act::Use) && p->held().id == "fishing_rod") p->startSwing(0);   // cast / reel in
  swing = p->swing; swingJob = p->armJob;
  // a light for the hand: where your eyes are, and what you carry
  World& w = s.world();
  smoothWorld = w.smooth;   // (held ground is a lump in a Smooth world: holdIn below, and the body: char_layer.cpp)
  u8 l = w.getLight(ifloor(p->pos.x), ifloor(p->pos.y + 1.62f), ifloor(p->pos.z));
  int carried = 0;
  for (const ItemStack* st : {&p->held(), p->offhand.empty() ? nullptr : &p->offhand[0]}) {
    if (!st || st->empty()) continue;
    const ItemDef* d = st->def();
    if (d && !d->block.empty()) carried = std::max<int>(carried, reg().block(reg().blockId(d->block)).light);
  }
  light = vec2((l >> 4) / 15.f, std::max<int>(l & 15, carried) / 15.f);
}

// the open book's corners (view space, in order round it) onto the window, for the light passes (HeldItemLayer::bookOn)
static void bookOnWindow(const mat4& proj, const vec3 c[4], float W, float H) {
  vec2 q[4];
  for (int k = 0; k < 4; k++) {
    const vec4 p = proj * vec4(c[k], 1);
    if (p.w <= 1e-4f) return;
    q[k] = vec2((p.x / p.w * 0.5f + 0.5f) * W, (1 - (p.y / p.w * 0.5f + 0.5f)) * H);
  }
  for (int k = 0; k < 4; k++) HeldItemLayer::bookQuad[k] = q[k];
  HeldItemLayer::bookOn = true;
}

void HeldItemLayer::drawOverlay(GameSession& s, const FrameCtx& f) {
  bookOn = false;   // (set again below while a book is open in the hands)
  armsDrawn = 0;   // (set again below for the hands this view draws)
  // leaning over a station: the hands are the scene's. Sat by the campfire in seamless (immersive) first person: your own
  // body's arms, as the others see them (render/char_layer.cpp), so no hand view; it stays when the body isn't drawn
  // (fpBody off) or your bag is open there
  if (cinematicActive() && cinematicLeaning()) return;
  Player* p = s.player;
  handsTaken = 0;
  if (vec3 hw[2]; cinematicActive() && cinematicKind() == 13 && s.app.settings.fpBody && cinematicHandsWorld(hw) && !bookUiStationOn(s.app)) return;
  if (!p || p->dead || s.viewMode != 0 || s.hudHidden || p->scoping) return;   // (the spyglass at your eye: just the glass)
  { vec3 be; float by, br; if (s.app.settings.fpBody && bedEyeWorld(be, by, br)) return; }   // (getting into bed: your own body's arms, render/char_layer.cpp)
  const Settings& st = s.app.settings;
  // what you hold lags a little behind when you turn, and swings back
  float sx0 = 0, sy0 = 0;
  if (st.heldSway) {
    if (!haveLook) { hy = p->yaw; hp = p->pitch; haveLook = true; }
    float dyaw = wrapA(p->yaw - hy), dpit = p->pitch - hp;
    hy = p->yaw; hp = p->pitch;
    hsx = (hsx + clampv(dyaw, -0.2f, 0.2f) * 0.5f) * 0.85f; hsy = (hsy - clampv(dpit, -0.2f, 0.2f) * 0.5f) * 0.85f;
    sx0 = clampv(hsx, -0.08f, 0.08f); sy0 = clampv(hsy, -0.06f, 0.06f);
  }
  // a vessel's liquid (a potion) sloshes: its surface leans away from how you turn and speed up, springs back and settles
  vec2 slosh(0);
  {
    static vec2 sl(0), slv(0); static float ly = 0, lp = 0; static vec3 lv(0); static double lt = -1;
    const double now = f.time; const float dt = lt < 0 ? 0.f : (float)clampv(now - lt, 0.0, 0.05); lt = now;
    if (dt > 0) {
      const float yawRate = wrapA(p->yaw - ly) / dt, pitchRate = (p->pitch - lp) / dt;
      const vec3 acc = (p->vel - lv) / dt;
      const vec3 fwd(-std::sin(p->yaw), 0, -std::cos(p->yaw)), right(std::cos(p->yaw), 0, -std::sin(p->yaw));
      const vec2 want = vec2(clampv(-glm::dot(acc, right) * 0.012f + yawRate * 0.05f, -0.35f, 0.35f),
                             clampv(glm::dot(acc, fwd) * 0.012f - pitchRate * 0.03f, -0.35f, 0.35f));
      slv += ((want - sl) * 70.f - slv * 6.f) * dt;   // a spring, a little underdamped
      sl += slv * dt;
      sl = glm::clamp(sl, vec2(-0.35f), vec2(0.35f));
    }
    ly = p->yaw; lp = p->pitch; lv = p->vel;
    slosh = sl;
  }
  float bobK = st.viewBob ? bobAmt : 0;
  float hsn = std::sin(bob * 1.4f), bx = hsn * 0.025f * bobK + sx0, by = -hsn * hsn * 0.03f * bobK + sy0;
  const float swapLow = fpSwapLower(swapT);
  float eq = 1 - equip, eqMain = eq + swapLow * 1.1f + atkDown * atkDown * 2.5f;
  const FpOffset fo = fpStateOffset(fps, (float)time);
  float eat = eatAnim > 0 ? std::sin(std::min(1.f, eatAnim / EAT_ANIM) * PI) : 0;
  if (fps.drink > 0) eat *= 1 - 0.6f * fps.drink;   // a drink is tipped up (fo.pitch), not brought in and out
  else if (eat > 0) eat += std::max(0.f, std::sin((float)time * 22)) * 0.06f;   // a bite now and then

  // The depth clear stays when the game draws the arm: its projection is not the world's.
  // A pack with gbuffers_hand records the pose and draws it itself, into its own depth
  // image, before the tonemap. Clearing the window depth here would not feed that pass.
  float aspect = f.height > 0 ? (float)f.width / f.height : 1.f;
  mat4 proj = glm::perspective(70 * PI / 180, aspect, 0.01f, 10.f);
  struct HandCap {
    bool on;
    explicit HandCap(const mat4& p) : on(packHandSuppress()) { if (on) packHandBegin(p); }
    ~HandCap() { if (on) packHandEnd(); }
  } cap(proj);
  if (!cap.on) glClear(GL_DEPTH_BUFFER_BIT);
  glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_TRUE);
  glEnable(GL_CULL_FACE); glCullFace(GL_BACK); glDisable(GL_BLEND);
  int taken = handsHook ? handsHook(*this, s, f, proj) : 0;
  handsTaken = taken;
  // seamless first person (settings.fpBody): your hands are your body's own, as the others see them (render/char_layer.cpp),
  // not a hand view; this view keeps only what you hold up to read (a book, your journal, a map, your bag at a station),
  // what you carry in both arms, and a station's own scene
  const bool bodyHands = s.app.settings.fpBody && !p->sleeping;   // (swimming and crawling too: the body's own arms, as the others see them)
  int drew = taken & 3;
  struct ArmsOut { int& d; ~ArmsOut() { HeldItemLayer::armsDrawn = d; } } armsOut{drew};
  std::vector<std::pair<ItemStack, mat4>> over;
  VoxelRenderer& VR = voxelRenderer();
  VR.begin(f, proj, false);
  VoxelLight L{light.x, light.y};
  const VoxelModel& arm = firstPersonArm();
  // the arm, and the sleeve of a worn chestplate over it (the rest of your armour shows on the first-person body)
  auto drawArm = [&](const mat4& m) { VR.draw(arm.gl, m * arm.matrix(), L); drawFirstPersonSleeve(m, L); };
  // hands holding a book by its sides, as a person holds one open to read: each at the side a little under the middle, the
  // forearm in from below and outside, the hand a quarter turn round it so the grip runs up the book's edge: the thumb in
  // over the page toward you, the fingers behind the book (as a fist's frame it faced you, fingers round the front)
  // The hand closes round a grip that runs across its knuckles, the forearm pointing into it: so the forearm comes at the
  // book from in front (from you, a little below and outside), the knuckles outward, the finger row up the book's edge.
  // Then the fingers curl round behind the book and the thumb lies on the page. (From below, in the page's own plane, the
  // fingers curled over its front whichever way the hand turned.) The arm's frame puts its grip at `at`.
  static constexpr float GRIP_OUT = 0.96f, GRIP_DOWN = 0.3f;   // (just in from the edge, the thumb on the page; how far under the middle, of the half height)
  auto sideGrip = [](vec3 at, int sd) {
    const vec3 y = glm::normalize(vec3(sd * 0.2f, -0.45f, 0.85f));   // toward the shoulder
    const vec3 x = glm::normalize(vec3(1, 0, 0) - y * y.x);            // the knuckles' side (outward once mirrored for the left)
    const vec3 z = glm::cross(x, y);                                   // the finger row, down the edge (the thumb's end up)
    mat4 m(1); m[0] = vec4(x, 0); m[1] = vec4(y, 0); m[2] = vec4(z, 0); m[3] = vec4(at, 1);
    m = glm::translate(m, vec3(0, 0.30f, 0));
    if (sd < 0) m = glm::scale(m, vec3(-1, 1, 1));
    return m;
  };

  auto holdIn = [&](float side, const ItemStack& stack, float lift, const std::string& modelOver = std::string()) {
    // a fishing rod with its float out has no line hanging from the tip (fishing.js: fishing_rod_cast)
    bool rod = stack.id == "fishing_rod";
    float wind = rod ? castWindOf(*p) : 0.f;
    std::string pk = lowPolyArmourStackKey(stack);   // (the low-poly look: an armour piece with its dye and trim)
    if (pk.empty()) pk = partToolModelKey(stack);
    const std::string lump = modelOver.empty() && pk.empty() && !rod ? landHeldModel(smoothWorld, p->landCubes, stack.id) : "";   // (a Smooth world's ground going into the land: a lump)
    const std::string imKey = !modelOver.empty() ? modelOver : rod ? std::string("fishing_rod_cast") : !pk.empty() ? pk : !lump.empty() ? lump : stack.id;   // (the hanging float is drawn live from the tip)
    const VoxelModel& im0 = itemModel(imKey);
    const VoxelModel& imF = im0.torch3d ? itemModel(torchFlameKey(imKey, im0, nowSeconds())) : im0;   // (a torch: its flame's frame now)
    const VoxelModel& im = imF.ready() ? imF : im0;
    // (every hammer held as your stone hammer is, upright out of the fist and full size: the smith's is a sword-type tool,
    // and the tool grip made it small)
    bool tool = im.kind != VoxelModel::Block && isHandheld(stack.id) && model3dKind(stack.id, stack.def()) != "hammer";
    const bool bowItem = im.kind != VoxelModel::Block && (stack.id == "bow" || stack.id == "crossbow");   // at rest the size it is drawn (render/fp_bow.cpp)
    float e = side > 0 ? eat : 0, pitch = 1.62f + e * 0.35f, yaw = side * 0.32f, roll = 0.f;
    mat4 am = glm::translate(mat4(1), vec3(side * (FP_HAND.x + (side > 0 ? bx - e * 0.32f : -bx * 0.6f)),
      FP_HAND.y + by - (side > 0 ? eqMain * 0.55f : eq * 0.3f) + lift + (side > 0 ? e * 0.13f : std::sin((float)time * 1.3f) * 0.006f), FP_HAND.z + e * 0.12f));
    if (side > 0) {
      am = glm::translate(am, vec3(0, fo.dy, fo.dz));
      if (fo.pitch) am = glm::rotate(am, fo.pitch, vec3(1, 0, 0));
      if (fo.roll) am = glm::rotate(am, fo.roll, vec3(0, 0, 1));
    } else am = glm::translate(am, vec3(0, fo.dy * 0.8f, 0));
    am = glm::rotate(am, yaw, vec3(0, 1, 0));
    am = glm::rotate(am, pitch, vec3(1, 0, 0));
    if (isCarriedLantern(stack.id)) {   // the arm low in the corner, the cage hung under the fist
      pitch = 1.05f;
      yaw = side * 0.18f;
      roll = side * 0.22f;
      am = glm::translate(mat4(1), vec3(side * 0.50f, -0.46f, -0.60f));
      am = glm::rotate(am, roll, vec3(0, 0, 1));
      am = glm::rotate(am, yaw, vec3(0, 1, 0));
      am = glm::rotate(am, pitch, vec3(1, 0, 0));
    }
    if (const ItemDef* sd = stack.def(); stack.id == "shield" || (sd && sd->has("shield"))) {
      // a shield (sim/combat_rpg.h) strapped on the forearm: carried with the forearm level, raised while you block (the
      // hand it's in, the main hand's first); a parry knocks it back
      const bool mainSh = p->held().id == "shield" || (p->held().def() && p->held().def()->has("shield"));
      const ItemDef* heldDef = p->held().def();
      const bool twoHand = heldDef && heldDef->num("hands") >= 2.0;   // a two-handed block does not raise this shield
      const bool up = p->blockT > 0 && !twoHand && (side > 0 || !mainSh);
      static float raise[2] = {0, 0}; static double rt[2] = {-1, -1};
      const int h = side > 0 ? 0 : 1;
      const float sdt = rt[h] < 0 ? 0.f : (float)std::clamp(f.time - rt[h], 0.0, 0.05); rt[h] = f.time;
      raise[h] += ((up ? 1.f : 0.f) - raise[h]) * std::min(1.f, sdt * (up ? 22.f : 9.f));
      const float r = raise[h] * raise[h] * (3 - 2 * raise[h]);
      const float knock = up ? std::clamp(p->parryFlash / 0.35f, 0.f, 1.f) : 0.f;
      // the third-person body's own forearm, seen from the eye (render/char_layer.cpp fpGuardFrames): the shield strapped
      // on it and the arm through its straps. Raising it is the arm coming up (the pose eased by r); nothing turns it
      // round, and first person matches third person
      FpGuard G;
      if (!fpGuardFrames(*p, side < 0, std::string(), G, r)) return;
      // carried, the eye sits right over that arm, so the view holds it a little out and turned so you see its back, the
      // forearm through the straps (eased away as it rises)
      static float FI[4] = {0.7f, -0.14f, 0.05f, 0.8f}; static bool fil = false;   // tuning aid: DQ_DEV_FPSHIELD="dx,dy,dz,yaw" (added)
      if (!fil) { fil = true; if (const char* v = std::getenv("DQ_DEV_FPSHIELD")) { std::sscanf(v, "%f,%f,%f,%f", &FI[0], &FI[1], &FI[2], &FI[3]); } }
      const float lo = 1 - r;
      mat4 m = glm::translate(mat4(1), vec3((side > 0 ? bx : -bx * 0.6f) + side * FI[0] * lo, by - (side > 0 ? eqMain : eq) * 0.35f + FI[1] * lo +
                                             (side < 0 ? std::sin((float)time * 1.3f) * 0.004f : 0.f), knock * 0.06f + FI[2] * lo));
      if (FI[3] != 0) m = glm::rotate(m, side * FI[3] * lo, vec3(0, 1, 0));
      if (knock > 0) m = glm::rotate(m, knock * 0.12f, vec3(1, 0, 0));   // (a parry knocks it back)
      drawFpLimb(*p, G.upperPart, m * G.upper, L);   // your own arm, whole from the shoulder (as third person has it)
      drawFpLimb(*p, G.forePart, m * G.fore, L);     // and the forearm through the straps
      m = m * G.shield;
      if (im.ready()) VR.draw(im.gl, m * im.matrix(), L, vec4(0), itemGlints(stack) ? 1.f : 0.f);
      if (itemHook && im.ready()) over.push_back({stack, m});
      return;
    }
    bool pickMine = false;
    if (s.breaking) if (const ItemDef* pd = stack.def()) pickMine = pd->hasTool && pd->tool.type == "pickaxe";
    const bool weaponUp = p->blockT > 0.02f && [&] {
      const ItemDef* d = stack.def(); if (!d || stack.id == "shield" || d->has("shield")) return false;
      const std::string t = d->hasTool ? d->tool.type : "";
      const std::string ms = d->str("moveset");
      return t == "sword" || t == "axe" || t == "mace" || ms == "greatsword" || ms == "spear" || ms == "mace" || stack.id.find("dagger") != std::string::npos;
    }();
    if (weaponUp) {
      const bool pair = !p->offhand.empty() && !p->offhand[0].empty() && !p->held().empty();
      // one blade lies across the view, lower, the way a greatsword does. Two tilt in and cross.
      am = glm::translate(mat4(1), vec3(side * (pair ? 0.02f : 0.06f), -0.06f, -0.48f));
      am = glm::rotate(am, side * (pair ? 0.85f : 0.35f), vec3(0, 0, 1));
      am = glm::rotate(am, pair ? 0.7f : 0.85f, vec3(1, 0, 0));
      am = glm::rotate(am, side * (pair ? -0.45f : -0.15f), vec3(0, 1, 0));
    } else if (side > 0 && swing > 0) am = armSwing(am, 1, swing, false, s.breaking, pickMine, p->pitch, swingJob == 1 ? 1.f : swingJob == 2 ? 0.55f : 0.f);
    if (side > 0 && wind > 0) { am = glm::translate(am, vec3(0, 0.1f * wind, 0.05f * wind)); am = glm::rotate(am, -0.75f * std::sin(wind * PI / 2), vec3(1, 0, 0)); }   // the rod comes back over the shoulder before the cast
    drawArm(am);
    // the fist, turned back to face the way you look
    mat4 m = glm::translate(am, vec3(0, 0.3f - 0.6f, -0.02f));
    m = glm::rotate(m, -pitch, vec3(1, 0, 0)); m = glm::rotate(m, -yaw, vec3(0, 1, 0));
    if (roll != 0.f) m = glm::rotate(m, -roll, vec3(0, 0, 1));   // a carried lantern stays upright; the arm's roll does not tip it
    if (im.torch3d) {   // held upright in the fist like the ones on the wall, leaning a little away
      m = glm::translate(m, vec3(-side * 0.02f, 0.05f, -0.05f));
      m = glm::rotate(m, -0.3f, vec3(1, 0, 0)); m = glm::rotate(m, side * 0.2f, vec3(0, 0, 1)); m = glm::rotate(m, side * 0.6f, vec3(0, 1, 0));
      m = glm::scale(m, vec3(0.46f)); m = glm::translate(m, vec3(0, 0.6f, 0));
      {   // the flame's place, for the held-light particles: view space back to the world
        const vec4 tv = m * vec4(0, 0.16f, 0, 1);
        const vec4 rs = glm::inverse(f.cam.view) * vec4(vec3(tv), 1);
        const int h = side > 0 ? 0 : 1;
        torchTip[h] = f.cam.origin + glm::dvec3(vec3(rs)); torchTipOn[h] = true;
      }
    } else if (isCarriedLantern(stack.id)) {
      const float sway = std::sin((float)time * 1.7f) * 0.07f;
      const float lean = std::sin((float)time * 1.1f) * 0.03f;
      m = glm::rotate(m, sway, vec3(1, 0, 0));
      m = glm::rotate(m, lean, vec3(0, 0, 1));
      m = glm::scale(m, vec3(0.50f));
      const vec3 hook = vec3(im.matrix() * vec4(16.f, 22.f, 16.f, 1.f));
      m = glm::translate(m, -hook);
    } else if (im.kind == VoxelModel::Block) {
      m = glm::translate(m, vec3(-side * 0.03f, 0.1f, -0.06f));
      m = glm::rotate(m, side * 0.78f, vec3(0, 1, 0)); m = glm::scale(m, vec3(0.4f));
    } else if (isInstrument(stack.id)) {
      // a compass (or the death compass, or a clock) lies face-up in the palm, tipped toward your eyes: you can read
      // where its needle points (render/instruments.cpp draws the live dial on it). Held like a tool it was edge-on.
      m = glm::translate(m, vec3(-side * 0.07f, 0.17f, 0.f));
      m = glm::rotate(m, -0.5f, vec3(1, 0, 0));
      m = glm::rotate(m, side * 0.14f, vec3(0, 1, 0));
      m = glm::scale(m, vec3(0.62f));
    } else {
      // tuning aid: DQ_DEV_FPHELD="dx,dy,dz,scale,yaw,roll" (the fist frame's offsets) for screenshots
      static float T[6] = {0, 0, 0, 0, 0, 0}; static bool tl = false;
      if (!tl) { tl = true; if (const char* v = std::getenv("DQ_DEV_FPHELD")) std::sscanf(v, "%f,%f,%f,%f,%f,%f", &T[0], &T[1], &T[2], &T[3], &T[4], &T[5]); }
      m = glm::translate(m, vec3(side * T[0], T[1], T[2]));
      m = glm::rotate(m, side * (-1.5f + 0.35f + T[4] + (tool || bowItem ? 0.22f : 0.f)), vec3(0, 1, 0));   // tools turn a little more face-on
      m = glm::rotate(m, side * (0.42f + T[5]), vec3(0, 0, 1));
      m = glm::scale(m, vec3(bowItem ? 1.1f + T[3] : 0.68f + T[3] + (tool ? 0.26f : 0.f)));   // (a bow as big as it's drawn: render/fp_bow.cpp)   // swords and tools are drawn big in first person
      if (rod) {   // a rod points out ahead with its tip (and the float hanging from it) in view, not up out of the picture
        static float RT[4] = {0.35f, -0.6f, 0.f, -0.08f}; static bool rl = false;
        if (!rl) { rl = true; if (const char* v = std::getenv("DQ_DEV_ROD")) std::sscanf(v, "%f,%f,%f,%f", &RT[0], &RT[1], &RT[2], &RT[3]); }
        m = glm::rotate(m, side * RT[2], vec3(0, 1, 0)); m = glm::rotate(m, side * RT[0], vec3(0, 0, 1)); m = glm::rotate(m, RT[1], vec3(1, 0, 0));
        m = glm::scale(m, vec3(1 + RT[3]));
      }
      // the grip goes in the fist: the handle end of a tool, the bottom of anything else
      // (a potion is held by its foot, its belly of liquid above the fist where you see it slosh)
      m = glm::translate(m, bowItem ? vec3(0.2f * side, -0.15f, 0) : tool ? vec3(0.3f * side, 0.28f, 0) : im.ready() && im.gl.liquidY.y > im.gl.liquidY.x && im.gl.glass ? vec3(0, 0.5f, 0) : vec3(0, 0.3f, 0));
      if (side < 0) m = glm::scale(m, vec3(-1, 1, 1));
    }
    bool glint = itemGlints(stack);
    if (const u32 cover = bookCoverOf(stack.id)) {   // a book: a real one, shut, held upright in the fist (render/book_model.h)
      static float BT[5] = {0, 0, 0, 0, 0}; static bool bl = false;
      if (!bl) { bl = true; if (const char* v = std::getenv("DQ_DEV_FPBOOK")) std::sscanf(v, "%f,%f,%f,%f,%f", &BT[0], &BT[1], &BT[2], &BT[3], &BT[4]); }
      // in view space: the spine in the palm, the book's length up, its width across toward the middle, its cover to you
      // (book_model.h's frame: the spine along local z, the halves along +y shut, the pages' thickness along x)
      const vec3 pos(side * (0.47f + BT[0]) + (side > 0 ? bx : -bx * 0.6f), -0.33f + BT[1] + by - (side > 0 ? eqMain * 0.55f : eq * 0.3f), -0.70f + BT[2]);
      mat4 b(1); b[0] = vec4(0, 0, -1, 0); b[1] = vec4(-side, 0, 0, 0); b[2] = vec4(0, 1, 0, 0); b[3] = vec4(pos, 1);
      if (side < 0) b[0] = vec4(0, 0, 1, 0);   // (still right-handed, mirrored)
      b = glm::rotate(mat4(1), side * (0.5f + BT[3]), vec3(0, 1, 0)) * glm::translate(mat4(1), -pos) * b;   // turned in toward you about the hand
      b = glm::translate(mat4(1), pos) * b;
      if (side > 0 && swing > 0) b = armSwing(glm::translate(mat4(1), vec3(0)), 1, swing, false, s.breaking) * b;
      drawBook(VR, b, L, 0.f, -1.f, 1, 0.38f + BT[4], cover);
      if (glint) {}   // (an enchanted book: its cover's colour says it)
      return;
    }
    VR.slosh = slosh;
    static const char fpMaceKey = 0;   // (your own mace in the hand view: its chain swung in the world's, about your eye)
    const glm::mat3 toWorld = glm::transpose(glm::mat3(f.cam.view));
    const glm::dvec3 eyeAt = f.cam.pos;
    if (im.ready() && !drawSwingingMace(im, m, L, vec4(0), glint ? 1.f : 0.f, &fpMaceKey, &toWorld, &eyeAt)) VR.draw(im.gl, m * im.matrix(), L, vec4(0), glint ? 1.f : 0.f);
    VR.slosh = vec2(0);
    if (itemHook && im.ready()) over.push_back({stack, m});
    if (rod && im.ready() && side > 0) {   // the line leaves the tip of the rod: view space -> world
      vec3 v = vec3(m * vec4(0.47f, 0.47f, 0, 1));
      vec3 R = f.cam.right(), Fw = f.cam.forward(), Up = glm::cross(R, Fw);
      setRodTip(p->id, f.cam.pos + glm::dvec3(R * v.x + Up * v.y - Fw * v.z), f.time);
    }
  };

  if ((p->hang || p->climb) && !bodyHands) {
    drew = 3;
    // local.js handState: hanging from a ledge (or hauling yourself up): both hands up on the edge just above your
    // eyes, coming up from the lower corners; hand over hand while you shimmy along it
    float k = p->climb ? std::min(1.f, p->climb->t / 0.55f) : 0.f;
    float sh = p->hang && p->hang->shimT > 0 ? 1.f : 0.f, ss = std::sin(p->hang ? p->hang->shimPh : 0.f), sc = std::cos(p->hang ? p->hang->shimPh : 0.f);
    for (float side : {-1.f, 1.f}) {
      float reach = sh * (side * ss * 0.06f + std::max(0.f, side * sc) * 0.05f);
      mat4 a = glm::translate(mat4(1), vec3(side * 0.42f, -0.2f - k * 0.35f + std::sin((float)f.time * 2 + side) * 0.008f + reach, -0.38f));
      a = glm::rotate(a, -side * (0.35f - k * 0.2f), vec3(0, 0, 1)); a = glm::rotate(a, PI - 0.15f - k * 0.9f, vec3(1, 0, 0));
      drawArm(a);
    }
    VR.end();
    return;
  }
  if (p->carrying.is_object()) {   // carried in the arms (local.js handState): whatever you hold sits in both arms in front of you
    drew = 3;
    drawCarriedThing(p->carrying, glm::translate(mat4(1), vec3(bx, -0.62f + by - eq * 0.5f, -0.95f)), true, L, vec4(0));
    for (float side : {-1.f, 1.f}) {
      mat4 a = glm::translate(mat4(1), vec3(side * 0.5f + bx, -0.5f + by - eq * 0.5f, -0.62f));
      a = glm::rotate(a, side * 0.28f, vec3(0, 1, 0)); a = glm::rotate(a, 1.72f, vec3(1, 0, 0));
      drawArm(a);
    }
    VR.end();
    return;
  }
  const bool old = swapT < 0.4f;
  const ItemStack& held = old ? swapOld : p->held();
  // eating: the food you are eating is in your hand, bitten down as the bite goes on (even the last one)
  const bool biting = eatAnim > 0 && !p->eatId.empty() && !isDrinkItem(p->eatId) && reg().item(p->eatId);
  {   // a book you read (or write in): held open in both hands before you, its pages turning (ui/held_book.h)
    JournalPic hc, hp; float hleaf = -1; int hdir = 1;
    if (heldBookView(hc, hp, hleaf, hdir)) {
      drew = 3;
      const float D = 0.5f, tanH = 1.f / std::max(0.1f, proj[1][1]);
      const float jh = 2 * D * tanH * 0.5f, jw = jh * 1.6f, bend = 0.3f;
      const vec3 c(0, -0.08f, -D);
      const mat4 F = glm::translate(mat4(1), c - vec3(0, 0, jh * 0.045f));
      drawJournalBody(VR, F, jw, jh, bend, L, false);
      for (int sd : {1, -1})   // your two hands holding its sides
        drawArm(sideGrip(c + vec3(sd * (jw * 0.5f), -jh * 0.5f * GRIP_DOWN, 0.f), sd));   // (right at the edge: held closer, the hands are bigger on it)
      VR.end();
      {
        const vec3 o = vec3(F[3]), hx(jw * 0.5f, 0, 0), hy(0, jh * 0.5f, 0);
        const vec3 corners[4] = {o - hx - hy, o + hx - hy, o + hx + hy, o - hx + hy};
        bookOnWindow(proj, corners, (float)s.app.width, (float)s.app.height);
      }
      ContentDraw& cd = contentDraw();
      if (cd.begin(f, proj, false)) {
        drawJournalPages(cd, F, jw, jh, bend, hc, f.time, vec2(L.sky, L.block) * 0.5f + vec2(0.5f, 0.5f), false, hleaf >= 0 ? &hp : nullptr, hdir);
        if (hleaf >= 0) drawJournalLeaf(cd, F, jw, jh, bend, hp, hc, hleaf, hdir, vec2(1, 1), false);
        cd.end();
      }
      return;
    }
  }
  // at a menu: your journal off the belt, open in both hands before you (others see the same: render/char_layer.cpp)
  // Taken out the way a hand does it, not popped up: the left hand brings it up off the belt at your left, closed (a);
  // carries it before you as the right hand comes up to the cover (b); the cover opened in both hands (c); the menus on
  // its pages once it's open. Put away: the same backwards, quicker.
  static float open = 0;
  static double bookT = -1;
  const bool atMenu = (p->activity & Player::ACT_SCREEN) != 0;
  { const float dtb = bookT < 0 ? 0.f : (float)std::clamp(f.time - bookT, 0.0, 0.1); bookT = f.time;
    open = atMenu ? std::min(1.f, open + dtb / 0.9f) : std::max(0.f, open - dtb / 0.35f); }
  if (!atMenu && open <= 0) {}
  else {
    drew = 3;
    static double flipAt = -10; static u8 lastFlip = 0;
    auto ph = [&](float a0, float a1) { const float u = std::clamp((open - a0) / (a1 - a0), 0.f, 1.f); return u * u * (3 - 2 * u); };
    const float pa = ph(0.f, 0.36f), pb = ph(0.33f, 0.62f), pc = ph(0.6f, 1.f);
    static JournalPic turnFrom; static bool hasTurn = false;
    if (p->bookFlip != lastFlip) { lastFlip = p->bookFlip; flipAt = f.time; hasTurn = open >= 1 && bookUiSnapshot(turnFrom); }   // (the pages as they were: the page turned over carries them)
    setBookPagesDark(bookUiDark(s.app));
    if (ui::tabletMenus()) {   // the tablet (render/tablet_glass.h): off your left hip, up before you in both hands
      const bool ui = bookUiOn(s.app);
      vec4 crop(0, 0, 1, 1);
      const bool pic = ui && open >= 1 && bookUiTexture() && bookUiCrop(crop);
      static float aspect = 292.f / 180.f;   // (the glass's shape: the menus' spread, kept while it's put away)
      if (pic) { const vec2 ts = bookUiSize(); aspect = (crop.z - crop.x) * ts.x / std::max(1.f, (crop.w - crop.y) * ts.y); }
      const float D = 0.5f, tanH = 1.f / std::max(0.1f, proj[1][1]);
      // (the glass: most of the view at arm's length, the world and both hands round it: never wider than two thirds of it)
      const float viewW = 2 * D * tanH * proj[1][1] / std::max(0.1f, proj[0][0]);
      const float fit = std::min(1.f, viewW * 0.66f / std::max(1e-4f, 2 * D * tanH * 0.71f * aspect));
      const float gh = 2 * D * tanH * 0.71f * fit, gw = gh * aspect;
      const vec3 sc(gw / TABLET_SCREEN_W, gh / TABLET_SCREEN_H, gh / TABLET_SCREEN_H);
      const vec3 home(0, -0.06f * D, -D - TABLET_SCREEN_Z * sc.z);
      const vec3 belt = vec3(-0.34f, -0.55f, -0.62f), low = vec3(-0.2f, -0.26f, -0.7f);
      const float kz = glm::mix(0.38f, 1.f, ph(0.45f, 0.9f));
      const vec3 c = glm::mix(glm::mix(belt, low, pa), home, ph(0.33f, 0.9f));
      const float roll = (1 - pb) * 0.55f + (1 - pa) * 1.5708f, tip = (1 - pc) * 0.45f;   // (off the hook upright, long side down; one-handed it leans; it tips up level as it comes)
      const mat4 R = glm::rotate(glm::rotate(mat4(1), roll, vec3(0, 0, 1)), -tip, vec3(1, 0, 0));
      const mat4 F = glm::translate(mat4(1), c) * R * glm::scale(mat4(1), sc * kz);
      // the world behind it, copied before it goes in (the glass shows it through)
      if (open > 0.02f) tabletGlassCaptureWorld();
      drawTabletCase(VR, F, L);
      const float halfW = sc.x * kz * TABLET_CASE_W * 0.5f, halfH = sc.y * kz * TABLET_CASE_H * 0.5f;
      for (int sd : {1, -1}) {   // your own two hands round its grips (the right comes up later)
        const vec3 side = c + vec3(R * vec4(sd * halfW * 0.93f, -halfH * 0.25f, 0.f, 0));
        if (sd > 0 && pb <= 0.02f) continue;
        drawArm(sideGrip(sd > 0 ? glm::mix(home + vec3(0.5f, -0.8f, 0.12f), side, pb) : side, sd));
      }
      VR.end();
      const mat4 S = tabletScreenMatrix(F);
      const float lightK = std::clamp(std::max(L.sky * f.daylight, L.block) * 0.9f + 0.1f, 0.25f, 1.f);
      // the screen lights as it comes level; the menus on it once it's up
      drawTabletGlass(f, proj, S, pic ? bookUiTexture() : 0, pic ? vec4(crop.x, 1 - crop.y, crop.z, 1 - crop.w) : vec4(0, 0, 1, 1), open > 0.02f, lightK);
      if (pic) {   // where the glass is on the window (the mouse goes through it: ui/book_ui.h)
        const vec3 corners[4] = {vec3(S * vec4(-0.5f, -0.5f, 0, 1)), vec3(S * vec4(0.5f, -0.5f, 0, 1)), vec3(S * vec4(0.5f, 0.5f, 0, 1)), vec3(S * vec4(-0.5f, 0.5f, 0, 1))};
        bookOnWindow(proj, corners, (float)s.app.width, (float)s.app.height);
        vec2 lo(1e9f), hi(-1e9f);
        for (const vec3& k : corners) {
          const vec4 q = proj * vec4(k, 1);
          const vec2 n = vec2(q) / q.w;
          const vec2 px((n.x * 0.5f + 0.5f) * s.app.width, (1 - (n.y * 0.5f + 0.5f)) * s.app.height);
          lo = glm::min(lo, px); hi = glm::max(hi, px);
        }
        const vec2 cs(crop.z - crop.x, crop.w - crop.y), sz = hi - lo;
        bookUiSetRect(lo - sz * vec2(crop.x, crop.y) / cs, lo + sz * (vec2(1) - vec2(crop.x, crop.y)) / cs);
      }
      return;
    }
    // held up to read, close: the pages square to your view and as tall as most of it, the menus on them (ui/book_ui.h)
    const bool ui = bookUiOn(s.app);
    const float D = 0.5f, tanH = 1.f / std::max(0.1f, proj[1][1]);
    const float scale = (2 * D * tanH * 0.86f) / (10 / 16.f);   // (the page length 86 % of the view's height)
    float hw, hl, top; bookPageArea(scale, hw, hl, top);
    const vec3 home(0, -0.02f * D, -D);
    // where the book is: up from below the view at your left (the belt), to low on the left, to before you
    // (held lower and further off while it comes up, closed: a book at arm's length, not over your eyes; at reading size once
    // it's before you and opening)
    const vec3 belt = vec3(-0.34f, -0.52f, -0.62f), low = vec3(-0.2f, -0.24f, -0.7f);
    const float kz = glm::mix(0.42f, 1.f, ph(0.45f, 0.9f));   // (its size: the far book looks small)
    const vec3 c = glm::mix(glm::mix(belt, low, pa), home, ph(0.33f, 0.9f));
    const float roll = (1 - pb) * 0.55f;   // (one-handed it leans, its spine in the left hand)
    vec4 crop(0, 0, 1, 1);
    const bool drawn = ui && open >= 1 && bookUiTexture() && bookUiCrop(crop);   // a menu with its drawn book: that book IS the journal
    float SX = 1.3f;
    if (drawn) { const vec2 ts = bookUiSize(); SX = (crop.z - crop.x) * ts.x / std::max(1.f, (crop.w - crop.y) * ts.y) * hl / std::max(1e-4f, hw); }
    hw *= SX;
    mat4 F(1); F[0] = vec4(SX, 0, 0, 0); F[1] = vec4(0, 0, 1, 0); F[2] = vec4(0, 1, 0, 0); F[3] = vec4(0, 0, -top, 1);
    const mat4 Rl = glm::rotate(mat4(1), roll, vec3(0, 0, 1)) * glm::scale(mat4(1), vec3(kz));
    F = glm::translate(mat4(1), c) * Rl * F;
    for (int sd : {1, -1}) {   // your own two hands holding its sides (the right comes later)
      const vec3 side = c + vec3(Rl * vec4(sd * (hw * GRIP_OUT), -hl * GRIP_DOWN, 0.f, 0));
      if (sd > 0 && pb <= 0.02f) continue;   // (the right hand not up yet)
      drawArm(sideGrip(sd > 0 ? glm::mix(home + vec3(0.5f, -0.8f, 0.12f), side, pb) : side, sd));
    }
    const float leaf = f.time - flipAt < 0.6 ? (float)((f.time - flipAt) / 0.6) : -1.f;
    // the drawn book as a real one: its spread on the pages, the boards, page block and spine under them, the ribbons cloth
    JournalPic jp;
    const bool jr = drawn && bookUiJournal(jp);
    vec3 jc(0); float jw = 0, jh = 0;
    if (jr) {
      const vec4 sp = jp.spread;
      jw = (sp.z - sp.x) * hw * 2; jh = (sp.w - sp.y) * hl * 2;
      jc = c + vec3(((sp.x + sp.z) * 0.5f - 0.5f) * hw * 2, (0.5f - (sp.y + sp.w) * 0.5f) * hl * 2, -jh * 0.045f);
    }
    const float JB = 0.1f;   // (held up to read: nearly flat, so where you point is where it is)
    if (jr) drawJournalBody(VR, glm::translate(mat4(1), jc), jw, jh, JB, L, bookUiDark(s.app));
    if (!drawn) drawBook(VR, F, L, ui && open >= 1 ? 2.f : pc, leaf, p->bookDir, scale, 0x5A3418);   // (closed until both hands open it; F carries its size)
    VR.end();
    if (ui && open >= 1 && bookUiTexture()) {
      // the menus on the pages, and where they are on the window (for the mouse)
      ContentDraw& cd = contentDraw();
      float qw = hw, qh = hl;
      if (!drawn) { qw *= 0.94f; qh *= 0.93f; }   // (the cover's rim round the pages)
      if (cd.begin(f, proj, false)) {
        mat4 Q = glm::translate(mat4(1), c + vec3(0, 0, 0.002f));
        Q = glm::scale(Q, vec3(qw * 2, qh * 2, 1));
        const bool turning = jr && hasTurn && leaf >= 0;
        if (jr) drawJournalPages(cd, glm::translate(mat4(1), jc), jw, jh, JB, jp, f.time, vec2(1, 1), false, turning ? &turnFrom : nullptr, p->bookDir);
        if (turning) drawJournalLeaf(cd, glm::translate(mat4(1), jc), jw, jh, JB, turnFrom, jp, leaf, p->bookDir, vec2(1, 1), false);
        else cd.picture(bookUiTexture(), Q, vec4(crop.x, 1 - crop.y, crop.z, 1 - crop.w), vec4(1), vec2(1, 1), false);
        if (drawn && !jr && leaf >= 0) {   // a page turning over the spine, the way the menus went
          const float u = leaf * leaf * (3 - 2 * leaf), ang = (p->bookDir >= 0 ? 1 : -1) * u * 3.14159f;
          const int side = p->bookDir >= 0 ? 1 : -1;
          mat4 T = glm::translate(mat4(1), c + vec3(0, 0, 0.004f));
          T = glm::rotate(T, -ang, vec3(0, 1, 0));
          T = glm::translate(T, vec3(side * qw * 0.43f, 0, 0));
          T = glm::scale(T, vec3(qw * 0.86f, qh * 1.85f, 1));
          const bool dk = bookUiDark(s.app);
          cd.picture(0, T, vec4(0, 0, 1, 1), dk ? vec4(0.16f, 0.13f, 0.11f, 1) : vec4(0.95f, 0.92f, 0.83f, 1), vec2(1, 1), true);
        }
        cd.end();
      }
      {
        const vec3 corners[4] = {c + vec3(-qw, -qh, 0), c + vec3(qw, -qh, 0), c + vec3(qw, qh, 0), c + vec3(-qw, qh, 0)};
        bookOnWindow(proj, corners, (float)s.app.width, (float)s.app.height);
      }
      vec2 lo(1e9f), hi(-1e9f);
      for (vec3 k : {c + vec3(-qw, qh, 0), c + vec3(qw, -qh, 0)}) {
        const vec4 q = proj * vec4(k, 1);
        const vec2 n = vec2(q) / q.w;
        const vec2 px((n.x * 0.5f + 0.5f) * s.app.width, (1 - (n.y * 0.5f + 0.5f)) * s.app.height);
        lo = glm::min(lo, px); hi = glm::max(hi, px);
      }
      // (the whole picture's place, of which the book shown is the crop: the mouse maps through it)
      const vec2 cs(crop.z - crop.x, crop.w - crop.y), sz = hi - lo;
      bookUiSetRect(lo - sz * vec2(crop.x, crop.y) / cs, lo + sz * (vec2(1) - vec2(crop.x, crop.y)) / cs);
    }
    return;
  }
  // at a station (seamless first person): your journal in your off hand, open at your bag, held out to the left and
  // turned in toward you — the other hand free to work the station (ui/station_bag.cpp draws its pages)
  JournalPic offJ; mat4 offJM(1); float offW = 0, offH = 0; bool offBook = false;
  if (bookUiStationOn(s.app) && bookUiJournal(offJ)) {
    vec4 crop; bookUiCrop(crop);
    const vec2 ts = bookUiSize();
    const vec4 sp = offJ.spread;
    const float cw = (crop.z - crop.x) * ts.x, ch = (crop.w - crop.y) * ts.y;
    // lifted up and nearer the middle while you use it (the pad in the bag, the pointer on its pages), lowered again
    // after: eased, and held up a moment after the pointer leaves so it doesn't bob as you go between book and station
    static float lift = 0; static double lastUse = -1e9, lastT = -1;
    if (bookUiStationInUse()) lastUse = f.time;
    const float dt = lastT < 0 ? 0.f : (float)std::clamp(f.time - lastT, 0.0, 0.1); lastT = f.time;
    const float goal = f.time - lastUse < 0.7 ? 1.f : 0.f;
    lift += (goal - lift) * std::min(1.f, dt * 7);
    const float e = lift * lift * (3 - 2 * lift);
    offW = glm::mix(0.52f, 0.64f, e); offH = offW * ((sp.w - sp.y) * ch) / std::max(1e-3f, (sp.z - sp.x) * cw);
    offJM = glm::translate(mat4(1), glm::mix(vec3(-0.31f, -0.14f, -0.68f), vec3(-0.17f, -0.05f, -0.64f), e));   // (held steady: the page under the pointer mustn't swim)
    offJM = glm::rotate(offJM, glm::mix(0.55f, 0.30f, e), vec3(0, 1, 0));    // (turned in toward you)
    offJM = glm::rotate(offJM, glm::mix(-0.42f, -0.22f, e), vec3(1, 0, 0));   // (its top tipped away, as a book held low; raised to read, more upright)
    offJM = glm::rotate(offJM, 0.06f, vec3(0, 0, 1));
    // (on the tablet: its case in your off hand, its glass the bag's page; render/tablet_glass.h)
    const float tabS = offW / TABLET_SCREEN_W;
    const mat4 offT = glm::scale(offJM, vec3(offW / TABLET_SCREEN_W, offH / TABLET_SCREEN_H, tabS));
    if (ui::tabletMenus()) { tabletGlassCaptureWorld(); drawTabletCase(VR, offT, L); }
    else drawJournalBody(VR, offJM, offW, offH, 0.35f, L, bookUiDark(s.app));
    // the off hand holding its outer side
    drawArm(sideGrip(vec3(offJM * vec4(-offW * 0.5f * GRIP_OUT, -offH * 0.5f * GRIP_DOWN, 0.f, 1)), -1));
    offBook = true;
    drew |= 2;
  }
  const bool mapHeld = isReadableMapStack(held);   // (a map is held up to read in the hand view)
  if (taken & 1) {}
  else if ((cinematicForgeT() >= 0 || [] { PairView pv; return cinematicPairView(pv) && (pv.kind == 8 || pv.kind == 15) && pv.t >= 0 && pv.t < pairBeats(pv.kind).letGo; }()) && !cinematicLeaning() && !bodyHands) {   // (the smithing table and the Tool Forge too, while the blows land; with your body drawn, its own hand has the hammer: render/char_layer.cpp)
    drew |= 1; holdIn(1, ItemStack(!held.empty() && model3dKind(held.id, reg().item(held.id)) == "hammer" ? held.id : std::string("smith_hammer"), 1), 0);   // (your own hammer if you hold one)
  }   // forging at the anvil: the hammer in your own hand, a swing on each blow
  else if (bodyHands && !mapHeld) {}   // (your body's own right hand: render/char_layer.cpp)
  else if (biting) { drew |= 1; holdIn(1, ItemStack(p->eatId, 1), 0, eatModelKey(p->eatId, 1 - eatAnim / EAT_ANIM)); }
  else if (!held.empty() && held.def()) { drew |= 1; holdIn(1, held, 0); }
  else {
    drew |= 1;
    // empty hand: the forearm reaches in from the lower right, like the classic game
    mat4 m = glm::translate(mat4(1), vec3(0.5f + bx, -0.39f + by - eqMain * 0.55f - eat * 0.1f + fo.dy, -0.5f));
    m = glm::rotate(m, 0.33f, vec3(0, 1, 0));
    m = glm::rotate(m, 1.9f, vec3(1, 0, 0));
    if (swing > 0) m = swingJob == 2 ? armSwing(m, 1, swing, false, false, false, p->pitch, 0.55f) : armSwing(m, 1, swing, true);   // (a use: the place pump; a blow or a dig: the punch)
    drawArm(m);
  }
  // the off hand, mirrored on the left
  if (!(taken & 2) && !offBook && !p->offhand.empty() && !p->offhand[0].empty() && p->offhand[0].def() && (!bodyHands || isReadableMapStack(p->offhand[0]))) { drew |= 2; holdIn(-1, p->offhand[0], -0.02f); }
  VR.end();
  if (offBook) {   // its pages, and where they are on the window (the mouse goes through them: ui/book_ui.h)
    ContentDraw& cd = contentDraw();
    const bool tabOff = ui::tabletMenus();
    if (tabOff) {   // the glass: the bag's page on it, the world through it
      const vec4 sp = offJ.spread, tr = offJ.texRect;
      const vec4 uv(tr.x + sp.x * (tr.z - tr.x), tr.y + sp.y * (tr.w - tr.y), tr.x + sp.z * (tr.z - tr.x), tr.y + sp.w * (tr.w - tr.y));
      drawTabletGlass(f, proj, tabletScreenMatrix(glm::scale(offJM, vec3(offW / TABLET_SCREEN_W, offH / TABLET_SCREEN_H, offW / TABLET_SCREEN_W))), offJ.tex, uv, true, 1.f);
    } else if (cd.begin(f, proj, false)) { drawJournalPages(cd, offJM, offW, offH, 0.35f, offJ, f.time, vec2(1, 1), false); cd.end(); }
    const vec4 sp = offJ.spread;
    const float top = tabOff ? TABLET_SCREEN_Z * offW / TABLET_SCREEN_W : offH * 0.045f;
    vec2 q[4];
    const vec2 uvs[4] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    for (int k = 0; k < 4; k++) {
      const float X = (uvs[k].x - (sp.x + sp.z) * 0.5f) / (sp.z - sp.x) * offW, Y = ((sp.y + sp.w) * 0.5f - uvs[k].y) / (sp.w - sp.y) * offH;
      const vec4 c = proj * (offJM * vec4(X, Y, top, 1));
      const vec2 n = vec2(c) / std::max(1e-4f, c.w);
      q[k] = vec2((n.x * 0.5f + 0.5f) * s.app.width, (1 - (n.y * 0.5f + 0.5f)) * s.app.height);
    }
    bookUiSetQuad(q);
    for (int k = 0; k < 4; k++) bookQuad[k] = q[k];
    bookOn = true;
    bookUiSetBook(proj, offJM, offW, offH, top, tabOff ? 0.f : 0.35f * 0.16f);   // (the mouse cast onto the pages exactly: render/journal_model.cpp geo's tilt)
  }
  for (auto& [st2, m2] : over) itemHook(s, f, proj, st2, m2, itemModel(st2.id));
}

// the old hand view's grips (holdIn above), for the body's own fist in seamless first person: in the fist's frame with x to
// your right, y up and z toward you; side 1 the right hand, -1 the left
mat4 fpGripMatrix(const std::string& id, float side, const VoxelModel& im) {
  static float T[4] = {0, 0, 0, 0}; static bool tl = false;   // tuning aid: DQ_DEV_FPGRIP="dx,dy,dz,scale" (added)
  if (!tl) { tl = true; if (const char* v = std::getenv("DQ_DEV_FPGRIP")) std::sscanf(v, "%f,%f,%f,%f", &T[0], &T[1], &T[2], &T[3]); }
  mat4 m = glm::translate(mat4(1), vec3(side * T[0], T[1], T[2]));
  const bool tool = im.kind != VoxelModel::Block && isHandheld(id) && model3dKind(id, reg().item(id)) != "hammer";   // (hammers: as the stone hammer)
  if (im.torch3d) {   // upright in the fist, leaning a little away
    m = glm::translate(m, vec3(-side * 0.02f, 0.05f, -0.05f));
    m = glm::rotate(m, -0.3f, vec3(1, 0, 0)); m = glm::rotate(m, side * 0.2f, vec3(0, 0, 1)); m = glm::rotate(m, side * 0.6f, vec3(0, 1, 0));
    m = glm::scale(m, vec3(0.46f + T[3])); m = glm::translate(m, vec3(0, 0.6f, 0));
  } else if (im.kind == VoxelModel::Block) {
    m = glm::translate(m, vec3(-side * 0.03f, 0.1f, -0.06f));
    m = glm::rotate(m, side * 0.78f, vec3(0, 1, 0)); m = glm::scale(m, vec3(0.4f + T[3]));
  } else if (isInstrument(id)) {   // face-up in the palm, tipped toward your eyes
    m = glm::translate(m, vec3(-side * 0.07f, 0.17f, 0.f));
    m = glm::rotate(m, -0.5f, vec3(1, 0, 0)); m = glm::rotate(m, side * 0.14f, vec3(0, 1, 0)); m = glm::scale(m, vec3(0.62f + T[3]));
  } else {
    m = glm::rotate(m, side * (-1.5f + 0.35f + (tool ? 0.22f : 0.f)), vec3(0, 1, 0));
    m = glm::rotate(m, side * 0.42f, vec3(0, 0, 1));
    m = glm::scale(m, vec3(0.68f + T[3] + (tool ? 0.26f : 0.f)));
    m = glm::translate(m, tool ? vec3(0.3f * side, 0.28f, 0) : im.ready() && im.gl.liquidY.y > im.gl.liquidY.x && im.gl.glass ? vec3(0, 0.5f, 0) : vec3(0, 0.3f, 0));
    if (side < 0) m = glm::scale(m, vec3(-1, 1, 1));
  }
  return m;
}

// ------------------------------------------------------------------ dropped items (entities.js ItemEntity.draws)
void DroppedItemLayer::drawOpaque(GameSession& s, const FrameCtx& f) {
  if (!s.player) return;
  World& w = s.world();
  VoxelRenderer& VR = voxelRenderer();
  bool begun = false;
  for (auto& e : s.level->entities()) {
    if (!e || e->removed || e->type != "item" || e->realm != s.player->realm) continue;
    const json& sj = e->data.contains("stack") ? e->data["stack"] : json();
    ItemStack st = ItemStack::fromJson(sj);
    if (st.empty()) continue;
    vec3 rel = f.cam.rel(glm::dvec3(e->pos));
    if (glm::dot(rel, rel) > 96.f * 96.f || !f.cam.frustum.sphere(rel + vec3(0, 0.25f, 0), 0.8f)) continue;
    std::string pk = lowPolyArmourStackKey(st); if (pk.empty()) pk = partToolModelKey(st);   // (the low-poly look: an armour piece with its dye and trim)
    const VoxelModel& im = itemModel(pk.empty() ? st.id : pk);
    if (!im.ready()) continue;
    if (!begun) { VR.begin(f, f.cam.viewProj); begun = true; }
    const ivec3 lc = lightCellOf(w, e->pos + vec3(0, 0.2f, 0)); u8 l = w.getLight(lc.x, lc.y, lc.z);   // (on Smooth land: the open cell over it)
    VoxelLight L{(l >> 4) / 15.f, (l & 15) / 15.f};
    float age = e->age, spin = (float)((e->id * 2654435761u) % 6283) / 1000.f;
    bool floating = e->inWater || e->data.value("floating", false);
    // items hover and bob a little above whatever they rest on, turning slowly
    mat4 m = glm::translate(mat4(1), rel + vec3(0, (floating ? 0.05f : 0.22f) + std::sin(age * 2.5f) * 0.07f, 0));
    m = glm::rotate(m, spin + age * 1.8f, vec3(0, 1, 0));
    // the original's sizes: a quarter-block cube, a half-block picture
    float sc = im.kind == VoxelModel::Block ? 0.25f : 0.5f;
    m = glm::scale(m, vec3(sc));
    float gl = itemGlints(st) ? 1.f : 0.f;   // enchanted things shimmer on the ground too
    VR.draw(im.gl, m * im.matrix(), L, vec4(0), gl);
    // bigger stacks show more copies (2, 3, 4 or 5), a little scattered
    int n = st.n, copies = n > 48 ? 5 : n > 32 ? 4 : n > 16 ? 3 : n > 1 ? 2 : 1;
    for (int c = 1; c < copies; c++) {
      mat4 m2 = im.kind == VoxelModel::Block ? glm::translate(m, vec3(std::sin(c * 2.4f) * 0.45f, c * 0.35f, std::cos(c * 2.4f) * 0.45f))
                                             : glm::translate(m, vec3(std::sin(c * 2.4f) * 0.12f, std::cos(c * 1.7f) * 0.1f, -c * 0.12f));
      VR.draw(im.gl, m2 * im.matrix(), L, vec4(0), gl);
    }
  }
  if (begun) VR.end();
}

} // namespace dq
