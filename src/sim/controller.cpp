// sim/controller.cpp — port of game/local.js (LocalPlayer.update/interact/use/mining/breaking/tree
// felling/breath/fire/falls/drop/pick block), fairplay.js (food over time), itemfix.js (eating for
// effect, the off hand), blocks2.js (bow and arrows) and blockfx.js (cracks that mend).
#include "sim/sphere_carry.h"
#include "sim/gear_stats.h"
#include "sim/tech.h"
#include "sim/scanner.h"
#include "sim/suit.h"
#include "sim/flight_model.h"
#include "sim/jetpack.h"
#include "world/dims.h"
#include "sim/air_lines.h"
#include "sim/crafting.h"
#include "sim/fabricator.h"
#include "sim/space_places.h"
#include "sim/derelict.h"
#include "sim/space_traffic.h"
#include "core/tech_modules.h"
#include "sim/multitool.h"
#include "sim/attach_play.h"
#include "sim/item_uses.h"
#include "sim/deeds.h"
#include "sim/land_physics.h"
#include "sim/rope_swing.h"
#include "world/land.h"
#include "sim/felled.h"
#include "sim/dyntree.h"
#include "sim/weather.h"
#include "sim/controller.h"
#include "sim/ship_hold.h"
#include "world/dirs.h"
#include "sim/balance.h"
#include "sim/talent_fx.h"
#include "sim/gear_level.h"
#include "sim/weapon_quality.h"
#include "sim/station_work.h"
#include "sim/hands.h"
#include "sim/ench_work.h"
#include <climits>
#include "sim/anvil_work.h"
#include "sim/magic.h"
#include "sim/chest_work.h"
#include "sim/combat_rpg.h"
#include "sim/attack_moves.h"
#include "sim/creature_rig.h"
#include "sim/vehicles.h"
#include "sim/effects.h"
#include "sim/rules.h"
#include "sim/blockfx.h"
#include "sim/worldsys.h"
#include "sim/gamecommands.h"
#include <random>
#include <unordered_set>
#include "sim/quiver.h"
#include "sim/piles.h"
#include "sim/immersive.h"
#include "sim/worktable.h"
#include "sim/trough.h"
#include "sim/fallen.h"
#include "sim/knapping.h"
#include "sim/firestarter.h"
#include "sim/straw.h"
#include "sim/pit_kiln.h"
#include "core/metals.h"
#include "sim/metalwork.h"
#include "sim/forge.h"
#include "sim/heat.h"
#include "sim/anvil.h"
#include "sim/bloomery.h"
#include "sim/prospect.h"
#include "sim/quern.h"
#include "sim/barrel.h"
#include "sim/panning.h"
#include "sim/cavein.h"
#include "sim/spinning.h"
#include "world/rug.h"
#include "sim/mob_carry.h"
#include "sim/ship_lift.h"
#include "sim/ship_fly.h"
#include "sim/ship_flight.h"
#include "sim/visitor_ships.h"

namespace dq {
bool isCampfire(BlockId id);   // sim/camping.h (its header clashes with sim/gameplay.h here)
// (declared out here: MSVC gives a function declared inside a block the global namespace, so these never linked on Windows)
// the paths' talents (sim/villager_quests.cpp) and a poisoned arrow (sim/mob_combat.cpp)
void poisonCreature(Entity& e, float secs);
}

namespace dq {

static double rnd() { static thread_local std::mt19937 g{std::random_device{}()}; return std::uniform_real_distribution<double>(0, 1)(g); }
constexpr float REACH = 5;
constexpr float CARRY_SLOW = 0.75f;
constexpr float FOOD_CD = 2.2f;

PlayerController::PlayerController(Level& l, Player& pl) : lv(l), p(pl) {}

bool useOnHost(PlayerController& pc, const std::string& kind, const RayHit* hit, u32 ent) {
  if (!pc.lv.isRemote() || !pc.lv.net) return false;
  json a = {{"k", kind}, {"sel", pc.p.selected}, {"sn", pc.p.sneaking ? 1 : 0}, {"yaw", pc.p.yaw}, {"pitch", pc.p.pitch}};
  if (hit && hit->hit) { a["b"] = {hit->block.x, hit->block.y, hit->block.z}; a["n"] = {hit->normal.x, hit->normal.y, hit->normal.z}; a["pt"] = {hit->point.x, hit->point.y, hit->point.z}; }
  if (ent) a["id"] = ent;
  pc.lv.net->action(pc.p, "use", a);
  pc.swingArm();
  return true;
}
void runGuestUse(Level& lv, Player& p, const json& a) {
  if (!a.is_object() || p.dead) return;
  PlayerController pc(lv, p);
  p.selected = clampv(a.value("sel", p.selected), 0, 8);
  const bool was = p.sneaking; p.sneaking = a.value("sn", 0) != 0;
  p.yaw = a.value("yaw", p.yaw); p.pitch = a.value("pitch", p.pitch);
  ItemStack& held = p.held();
  const ItemDef* def = held.empty() ? nullptr : reg().item(held.id);
  const std::string k = a.value("k", std::string());
  if (k == "ent") {
    Entity* e = lv.entity(a.value("id", 0u));
    if (e && !e->removed && e->realm == p.realm && glm::distance(e->pos, p.pos) < 8) {
      pc.targetEnt = e->id;
      bool used = false;
      for (auto& h : hooks().useEntity) if (h(pc, *e, held.empty() ? nullptr : &held, def)) { used = true; break; }
      if (!used) liftInArms(pc, *e);   // (sneak + use, empty hand: into their arms, sim/mob_carry.h)
    }
  } else if (k == "block" && a.contains("b") && a["b"].is_array() && a["b"].size() == 3) {
    RayHit hit; hit.hit = true; hit.block = ivec3(a["b"][0].get<int>(), a["b"][1].get<int>(), a["b"][2].get<int>());
    if (a.contains("n") && a["n"].is_array() && a["n"].size() == 3) hit.normal = ivec3(a["n"][0].get<int>(), a["n"][1].get<int>(), a["n"][2].get<int>());
    hit.id = lv.world(p.realm).getBlock(hit.block.x, hit.block.y, hit.block.z); hit.point = vec3(hit.block) + vec3(0.5f);
    if (a.contains("pt") && a["pt"].is_array() && a["pt"].size() == 3 && a["pt"][0].is_number() && a["pt"][1].is_number() && a["pt"][2].is_number()) {   // where on the block they aimed (kept to it)
      const vec3 pt(a["pt"][0].get<float>(), a["pt"][1].get<float>(), a["pt"][2].get<float>());
      // (up to half a block over it: a bench's top and an open lid stand up out of their cells)
      if (glm::all(glm::greaterThanEqual(pt, vec3(hit.block) - 0.01f)) && glm::all(glm::lessThanEqual(pt, vec3(hit.block) + vec3(1.01f, 1.51f, 1.01f)))) hit.point = pt;
    }
    if (glm::distance(vec3(hit.block) + vec3(0.5f), p.pos) < 8) {
      pc.target = hit;
      for (auto& h : hooks().useBlock) if (h(pc, hit, held.empty() ? nullptr : &held, def)) break;
    }
  } else if (k == "item" && def) {
    for (auto& h : hooks().useItem) if (h(pc, held, *def, false)) break;
  }
  p.sneaking = was;
}

void PlayerController::swingArm() { p.startSwing(2); }      // a use: the place pump
void PlayerController::swingAttack() { p.startSwing(0); }   // a blow at the air, a cast: the classic swing
void PlayerController::swingPlace() {
  swingArm(); if (p.swing < 0.6f) p.armJob = 2;
  // a block going down is the arm only. A cut already playing would turn the whole body once this swing ended.
  if (p.atkMove) { p.atkMove = MV_NONE; p.atkT = 0; p.atkHit.clear(); }
  p.data.erase("atkQueue"); p.data.erase("atkQueueOff");
}
void PlayerController::swingThrow(bool off) { p.swing = 0.0001f; p.armJob = 0; p.throwArm = off ? 2 : 1; p.throwArmFor = 0.55f; }
void PlayerController::heldBecomes(ItemStack s) { p.inv[p.selected] = std::move(s); }
void PlayerController::consumeHeld(int n) {
  if (p.creative()) return;
  ItemStack& h = p.held();
  h.n -= n; if (h.n <= 0) h.clear();
}

bool itemHasUse(const ItemDef& d) {   // (also sim/combat_rpg.cpp: a shield waits for a main hand that has a use)
  for (const char* k : {"cape", "block", "heartCrystal", "cart", "boat", "food", "backpack", "bucket", "igniter", "pocketKey", "summon", "armor", "bow", "spyglass", "bonemeal", "plants", "disc", "bottle", "drink", "summonWand", "paintbrush", "pottery", "warHorn"})
    if (d.has(k)) return true;
  if (d.str("moveset") == "throw" || d.key.find("throwing_knife") != std::string::npos || d.key.find("throwing_axe") != std::string::npos) return true;
  return false;
}

// ---- the per-frame update (LocalPlayer.update) ----------------------------------------------------
bool interactable(BlockId id);   // (below: a block for using, not a swing's)
void PlayerController::update(float dt, const PlayerInput& in) {
  t += dt;
  World& w = world();
  if (p.dead) { mining.active = false; return; }
  combatRpgInput(lv, p, in, dt);
  if (in.techHead) techHeadPress(lv, p);   // the head tech (sim/tech.h)
  scanVisor(lv, p, in.visor, dt);           // the analysis visor while the scanner's button is held (sim/scanner.h)
  if (!(p.riding && (shipHelmSteers(lv, p) || visitorHelmSteers(lv, p)))) { p.yaw -= in.lookX; p.pitch = clampv(p.pitch - in.lookY, -1.55f, 1.55f); helmLookOn = false; }
  else {   // at the helm in flight the camera is the hull's (the look moves the reticle: sim/ship_fly.h); held free (LAlt, a pad's
    // right stick) it looks round the cockpit, 80 degrees either way and 50 up or down, and comes back in 0.8 s let go
    const auto& T = shipFlightNums().steer;
    if (!helmLookOn) { helmLookOn = true; helmYaw0 = 0.f; helmPitch0 = -0.06f; helmOffY = helmOffP = 0; }   // (straight out of the windscreen along the nose, -z in the ship's frame, as the reference seats you; not wherever you were looking)
    if (in.freeLook) {
      helmOffY = clampv(helmOffY - in.lookX, -T.freeLookYaw * 0.0174533f, T.freeLookYaw * 0.0174533f);
      helmOffP = clampv(helmOffP - in.lookY, -T.freeLookPitch * 0.0174533f, T.freeLookPitch * 0.0174533f);
    } else {
      const float k = std::min(1.f, dt * 3.f / std::max(0.1f, T.freeLookReturn));
      helmOffY -= helmOffY * k; helmOffP -= helmOffP * k;
    }
    p.yaw = helmYaw0 + helmOffY; p.pitch = clampv(helmPitch0 + helmOffP, -1.55f, 1.55f);
  }
  if (in.place && holdingMultitool(p)) multitoolCycleMode(lv, p);   // the multitool in hand: the mode button steps its modes (sim/multitool.h)
  else if (in.place) {
    // a Smooth world, ground in hand: the key puts it into the land, or down as cubes (world/land.h); else slabs and stairs
    const ItemDef* hd = p.held().empty() ? nullptr : reg().item(p.held().id);
    const BlockId hb = hd && !hd->block.empty() ? reg().blockId(hd->block) : AIR;
    if (w.smooth && hb && landBlock(hb)) {
      p.landCubes = !p.landCubes;
      toastMsg(p.landCubes ? "Placing ground: as cubes" : "Placing ground: into the land");
    } else {
      placeMode ^= 1;
      toastMsg(placeMode ? "Placing: vertical slabs \xC2\xB7 upside-down stairs and trapdoors" : "Placing: normal");
    }
    sfxUi(lv, p, "tick");
  }
  if (in.pick && target.hit && p.carrying.is_null()) pickBlock(target);
  if (p.sleeping) {
    if (in.jump || in.sneak || in.attackPressed) { const bool pad = p.data.value("padWake", false); jumpFromBed = in.jump; riseFromBed(p); p.sleeping = false; p.data.erase("padWake"); if (pad) p.pitch = 0; toastMsg(pad ? "You get up off the teleporter pad" : "You got out of bed"); }
    else { p.vel.x = p.vel.z = 0; updateTarget(); return; }
  }
  // creative: double-tap jump to fly
  auto flyToggle = [&] {
    if (p.creative() && in.jump && !jumpWas) { if (t - lastJump < 0.3) { p.flying = !p.flying; lastJump = -10; } else lastJump = t; }
    jumpWas = in.jump;
    if (!p.creative()) p.flying = false;
  };
  auto hotbar = [&] {
    if (p.carrying.is_null()) {
      if (in.slot >= 0 && in.slot < 9) p.selected = in.slot;
      if (in.wheel) p.selected = floormod(p.selected + in.wheel, 9);
      if (in.swap) { std::swap(p.inv[p.selected], p.offhand[0]); sfxUi(lv, p, "swap"); p.equip = 0.4f; }
      if (in.hotRow && p.inv.size() >= 36) {   // hotbar <- first bag row <- second <- third <- hotbar
        std::vector<ItemStack> hot(p.inv.begin(), p.inv.begin() + 9);
        for (int r = 0; r < 3; r++) for (int i = 0; i < 9; i++) p.inv[r * 9 + i] = p.inv[(r + 1) * 9 + i];
        for (int i = 0; i < 9; i++) p.inv[27 + i] = hot[i];
        sfxUi(lv, p, "swap"); p.equip = 0.4f;
      }
    } else if ((in.wheel || in.slot >= 0) && !(t - carryHint < 4)) { carryHint = t; toastMsg("Your hands are full: put down what you're carrying to use the hotbar"); }
  };
  if (p.riding) {
    // the captain's seat: the ship flown from it (sim/ship_fly.h); in the air sneak is the ship's (down, and held, land)
    bool helmSneak = false;
    const bool helm = isVisitorRealm(p.realm) ? visitorHelmInput(lv, p, in, (float)dt, &helmSneak) : shipHelmInput(lv, p, in, (float)dt, &helmSneak);   // (a traveller's own ship: sim/visitor_ships.h)
    if (in.sneak && !sneakWas && helmSneak && !helmTip) { helmTip = true; toastMsg("Hold sneak to set her down; you can get up once she's landed"); }
    if (in.sneak && !sneakWas && !helmSneak) { dismount(); sneakWas = true; return; }
    sneakWas = in.sneak;
    if (helm) {   // (flying: the hands on the controls, nothing else)
      p.contacts = sampleContacts(w, p, p.eye);
      if (p.invuln > 0) p.invuln -= dt;
      if (p.hurtFlash > 0) p.hurtFlash = std::max(0.f, p.hurtFlash - dt * 2.5f);
      p.swing = 0; p.swinging = false; p.armJob = 0; p.bobAmt *= 0.9f;
      mining.active = false;
      return;
    }
    flyToggle(); hotbar();
    p.contacts = sampleContacts(w, p, p.eye);
    if (p.invuln > 0) p.invuln -= dt;
    if (p.hurtFlash > 0) p.hurtFlash = std::max(0.f, p.hurtFlash - dt * 2.5f);
    if (p.swinging || p.swing > 0) { p.swing += dt * armSwingRate(p.held().id, p.armJob == 1); if (p.swing >= 1) { p.swing = 0; p.armJob = 0; } }
    else p.armJob = 0;
    if (p.throwArmFor > 0.f && (p.throwArmFor -= dt) <= 0.f) p.throwArm = 0;
    p.swinging = false; p.bobAmt *= 0.9f;
    if (p.eatAnim > 0) p.eatAnim -= dt;   // (a bite in the saddle ends like one on foot)
    p.eatT = p.eatAnim > 0 ? std::min(1.f, p.eatAnim / EAT_ANIM) : 0.f;
    updateTarget(); interact(dt, in); multitoolTick(lv, p, (float)dt, mtBeamNow, mtAtNow); updateHeldTools(dt, in);
    return;
  }
  sneakWas = in.sneak;
  flyToggle(); hotbar();
  p.contacts = sampleContacts(w, p, p.eye);
  bool wasHang = (bool)p.hang, wasClimb = (bool)p.climb;
  MoveOpts mo; mo.slow = (p.carrying.is_null() ? 1.f : CARRY_SLOW) * (p.scoping ? 0.25f : 1.f);   // (a spyglass to your eye: you edge along) mo.noLedge = !p.carrying.is_null(); mo.noSprint = !rule(lv, "allowSprinting");
  mo.slow *= gearMoveFactor(lv, p);   // a dragon set's footing (sim/item_uses.h)
  {   // space (sim/space_move.cpp): the place's gravity, the pack in the cape slot, the suit's boots and puffs
    const float g = placeGravity(lv, p);
    mo.gravity = g; mo.zeroG = g <= 0.001f;
    const SuitStats S = suitOf(p);
    mo.magBoots = S.mag; mo.suitPuffs = S.mk > 0;
    packOpts(mo);   // the pack on your back and its tech (sim/jetpack.h, sim/flight_model.h)
  }
  ropeTick(lv, p, (float)dt);   // (jumped into a free rope: holding it; held to where it hangs: sim/rope_swing.h)
  const bool wasRope = (bool)p.ropeHold;
  PlayerInput mi = floatInput(mo, in);   // (floating: sneak tapped twice or the Dampers key switch the pack's dampening)
  if (jumpFromBed) { if (in.jump) mi.jump = false; else jumpFromBed = false; }   // (getting up isn't a leap)
  MoveInfo mv = shipLiftRide(lv, p, mi, (float)dt) ? MoveInfo{} : p.move(w, mi, dt, mo);   // (riding the ship's lift: sim/ship_lift.h)
  sphereCarry(w, p);   // (a round planet: walked past a face's edge, onto the next: sim/sphere_carry.h)
  visitorCrossing(lv, p, (float)dt);   // (a traveller's own ship landed in this world: sim/visitor_ships.h)
  shipCrossing(lv, p, (float)dt);   // (the ship landed: its ramp underfoot, its hull solid from outside, walking between it and the world: sim/ship_fly.h)
  packAfterMove(mo, (float)dt);   // (the pack's tank filling, its sounds and burn: sim/jetpack.h)
  if (p.ropeHold && !ropeTip) { ropeTip = true; toastMsg("On the rope \xE2\x80\x94 move to swing, hold jump to climb, sneak to slide down, use to let go"); }
  if (p.ropeHold && !wasRope) sfxAt(lv, "rope_place", p.pos + vec3(0, ROPE_HANDS, 0), 12);
  if (mi.crawl) toastMsg(p.crawlWant ? "Crawling" : "Standing up");
  if (p.hang && !wasHang) { sfxMaterial(lv, "stone", "step", p.pos); if (!ledgeTip) { ledgeTip = true; toastMsg("Hanging on \xE2\x80\x94 move left or right along the ledge, jump to climb up, sneak to drop"); } }
  if (p.climb && !wasClimb) sfxMaterial(lv, "stone", "step", p.pos);
  if (p.shimSound) { p.shimSound = false; sfxMaterial(lv, "stone", "step", p.pos); }
  p.contacts = sampleContacts(w, p, p.eye);
  tickSurvival(dt, mv);
  if (p.dead) return;
  if (p.equip < 1) p.equip = std::min(1.f, p.equip + dt * 5);
  if (p.eatAnim > 0) p.eatAnim -= dt;
  if (p.swinging || p.swing > 0) { p.swing += dt * armSwingRate(p.held().id, p.armJob == 1); if (p.swing >= 1) { p.swing = 0; p.armJob = 0; } }
  else p.armJob = 0;
  if (p.throwArmFor > 0.f && (p.throwArmFor -= dt) <= 0.f) p.throwArm = 0;
  p.swinging = false;
  updateTarget();
  interact(dt, in);
  multitoolTick(lv, p, (float)dt, mtBeamNow, mtAtNow);   // (its heat, its charge, its lock: sim/multitool.h)
  updateHeldTools(dt, in);
  if (in.drop && p.carrying.is_null()) dropHeld(false);
  if (in.dropAll && p.carrying.is_null()) dropHeld(true);
  // arm timers for the third-person body (characters): swing 0..1, eating 0..1, bow draw
  p.swingT = p.swing; p.eatT = p.eatAnim > 0 ? std::min(1.f, p.eatAnim / EAT_ANIM) : 0.f; p.bowPull = bowPull;
  // fairplay.js: food heals half at once and the rest over a few seconds
  if (p.foodCd > 0) p.foodCd -= dt;
  if (p.foodPool > 0) {
    if (p.dead || p.hp >= p.maxHp) p.foodPool = 0;
    else { float k = std::min(p.foodPool, dt * std::max(1.6f, p.foodPool / 2)); p.foodPool -= k; p.heal(k); }
  }
}

// the pack and its tech (sim/jetpack.h): a short boost from a small tank where there's gravity, filling itself on the
// ground; in no gravity it flies you and never runs out (sim/flight_model.h); an airless world kicks harder, aboard it
// fills faster
void PlayerController::packOpts(MoveOpts& mo) {
  packNow = packStats(p);
  mo.packStats = &packNow;
  if (packNow.worn()) if (const ItemDef* d = reg().item(packNow.item)) {
    const json& k = d->props["pack"];
    mo.pack = packNow.kind == "jet" ? 1 : packNow.kind == "thruster" ? 2 : 0;
    mo.packLift = k.value("lift", 0.f); mo.packClimb = k.value("climb", 4.f);
    if (mo.pack) mo.flight = &flightModel(packNow.flight);
  }
  mo.airless = !mo.zeroG && placeAir(lv, p) == PlaceAir::None;
  mo.aboard = p.realm == REALM_SHIP || isStationRealm(p.realm);
}

// floating in no gravity (sim/space_move.cpp): sneak tapped twice (the crawl's gesture: there's nothing to crawl on) or the
// Dampers key switches the pack's dampening; the input the move gets (no crawl out there)
PlayerInput PlayerController::floatInput(const MoveOpts& mo, const PlayerInput& in) {
  PlayerInput mi = in;
  if (!mo.zeroG || p.flying || p.mode == "spectator" || p.ropeHold || p.magStuck) return mi;
  if (in.crawl || in.dampers) {
    if (mo.flight) {
      p.dampOff = !p.dampOff;
      toastMsg(p.dampOff ? "Dampening off: drifting \xE2\x80\x94 you keep your way until you push against it" : "Dampening on: the pack stops you when you let go");
      sfxUi(lv, p, p.dampOff ? "click_off" : "click");
    } else toastMsg("No pack on your back to fly with: a jetpack or thruster pack goes in the cape slot");
  }
  mi.crawl = false;
  (void)adriftTip;   // (floating's keys are in How to Play now, not a pop-up: the owner, 2026-12-03)
  return mi;
}

// after the move: the tank's refill, a dry click, the Leap Jets' roar, the burn seen and heard
void PlayerController::packAfterMove(const MoveOpts& mo, float dt) {
  jetpackRefill(p, mo, dt);
  if (p.packDry) sfxAt(lv, "click_off", p.pos + vec3(0, 1, 0), 8);   // (too little in the tank to light it)
  if (p.leapStarted) { sfxAt(lv, "jet_burn", p.pos + vec3(0, 1, 0), 18); lv.fx->sound("ship_thruster_puff", p.pos + vec3(0, 1, 0), 18, 0.7f, 0.8f); }
  if (p.packFiring) packFx(dt);
}

// the pack's burn, seen and heard. At home: a jet's flame and smoke, a thruster's puffs of cold gas. Floating
// (sim/space_move.cpp): its jets blow out of the pack against the way you push, and as the dampers correct, little puffs
// from the nozzles at your shoulders blow against the correction (stopping you, ahead of you where you see them)
void PlayerController::packFx(float dt) {
  const vec3 back(std::sin(p.yaw) * 0.32f, 0.75f, std::cos(p.yaw) * 0.32f);
  const ItemDef* pd = !p.cape.empty() && !p.cape[0].empty() ? reg().item(p.cape[0].id) : nullptr;
  const bool jet = pd && pd->props.contains("pack") && pd->props["pack"].value("kind", std::string()) == "jet";
  if (!p.adrift) {   // (the flames themselves: render/pack_flames.cpp, from the pack's nozzles; here its roar and a wisp of exhaust)
    packHissT -= dt;
    if ((packFxT -= dt) <= 0) { packFxT = 0.12f; if (jet) lv.fx->particles("smoke", p.pos + back - vec3(0, 0.55f, 0), 1); }
    // the jet wash: low over the ground the flames blow the dust out from under you, a lick of fire where they strike
    // (what you see of the burn from your own eyes, looking down past the suit)
    if (p.packFlame > 0.3f && (packWashT -= dt) <= 0) {
      packWashT = 0.07f;
      const float h = packHeightOver(world(), p.pos, 6.f);
      if (h <= 6.f) {
        const float k = 1 - h / 6.f;
        const vec3 g(p.pos.x + back.x * 0.5f, p.pos.y - h + 0.45f, p.pos.z + back.z * 0.5f);   // (in the air over the land, lit as it is)
        for (int i = 0; i < 3; i++) {
          packWashA += 2.1f;
          lv.fx->particles("gas_puff", g, 1, {{"dx", std::cos(packWashA)}, {"dy", 0.12f}, {"dz", std::sin(packWashA)}, {"speed", 3.f + 5.f * k}, {"size", 0.14f + 0.14f * k}, {"alpha", 0.85f}});
        }
        if (jet && h < 2.5f) lv.fx->particles("flame", g, 1, {{"size", 0.1f + 0.1f * k}, {"life", 0.22f}, {"spread", 0.25f}, {"vel", json::array({0, 0.6f, 0})}, {"grav", 0}});
      }
    }
    if (packHissT <= 0) { packHissT = 0.13f; lv.fx->sound(jet ? "jet_burn" : "thruster_puff", p.pos + back, 16, 0.3f + 0.25f * std::min(1.5f, p.packFlame), 0.85f + 0.15f * std::min(1.5f, p.packFlame)); }
    return;
  }
  packFxT -= dt; packHissT -= dt; packPuffT -= dt;
  const float pk = glm::length(p.packPush), fk = glm::length(p.packFix);
  const vec3 Rt(std::cos(p.yaw), 0, -std::sin(p.yaw));
  auto gas = [&](vec3 at, vec3 d, int n, float speed, float size) {
    lv.fx->particles("gas_puff", at, n, {{"dx", d.x}, {"dy", d.y}, {"dz", d.z}, {"speed", speed}, {"size", size}});
  };
  if (pk > 1e-5f && packFxT <= 0) {   // the push: out of the pack's nozzles, the way opposite
    packFxT = 0.07f;
    const vec3 d = -p.packPush / pk;
    gas(p.pos + back + d * 0.12f, d, p.packBoost ? 3 : 2, p.packBoost ? 3.2f : 2.2f, p.packBoost ? 0.07f : 0.05f);
    if (jet && p.packBoost) lv.fx->particles("flame", p.pos + back + d * 0.1f, 1, {{"size", 0.05f}, {"life", 0.18f}, {"vel", json::array({d.x * 2.5f, d.y * 2.5f, d.z * 2.5f})}, {"grav", 0}});
  }
  if (pk > 1e-5f && packHissT <= 0) {   // its hiss, quicker and rougher on boost
    packHissT = p.packBoost ? 0.1f : 0.14f;
    lv.fx->sound(jet ? "jet_burn" : "thruster_puff", p.pos + back, 14, p.packBoost ? 0.55f : 0.35f, p.packBoost ? 0.9f : 1.15f);
  }
  if (fk > 1e-5f && packPuffT <= 0) {   // the dampers: a short puff a side at a time, as hard as they pull
    const float pull = clampv(fk / std::max(1e-3f, dt) / 12.f, 0.2f, 1.f);
    packPuffT = 0.11f + 0.12f * (1 - pull);
    const vec3 d = -p.packFix / fk;
    puffSide = -puffSide;
    gas(p.pos + vec3(0, 1.05f, 0) + Rt * (0.36f * (float)puffSide) + d * 0.22f, d, 1 + (pull > 0.6f), 1.2f + 1.4f * pull, 0.035f + 0.02f * pull);
    lv.fx->sound("ship_thruster_puff", p.pos + vec3(0, 1.0f, 0), 12, 0.12f + 0.2f * pull, 1.55f + 0.2f * (float)(puffSide > 0));
  }
}

void PlayerController::tickSurvival(float dt, const MoveInfo& mv) {
  World& w = world();
  const Registry& R = reg();
  const Contacts& c = p.contacts;
  // footsteps and a little dust: one as each foot comes down, on the stride the legs swing (render/char_layer.cpp) and the
  // view dips (client/play.cpp) to: phase p.bob * 1.4, a foot down at each pi/2 + k*pi (every 1.4 blocks)
  if (p.onGround && mv.horizSpeed > 1) {
    const float foot = std::floor((p.bob * 1.4f - (float)PI / 2) / (float)PI);
    if (foot != p.stepAcc) {
      p.stepAcc = foot; BlockId id = groundUnder(w, p.pos, nullptr, 0.2f);
      if (id) {
        const BlockDef& sb = R.block(id);
        sfxMaterial(lv, sb.sound, "step", p.pos);
        // snow, sand and gravel give under each step
        if (sb.sound == "snow" || sb.sound == "sand" || sb.sound == "gravel") lv.fx->particles("crumbs", p.pos + vec3(0, 0.05f, 0), 3, {{"block", sb.key}, {"speed", 0.35f}, {"grav", 12}});
      }
    }
    if (!c.water && (p.dustAcc += dt) > (p.sprinting ? 0.06f : 0.22f)) {   // bits of what you're running on kicked up behind you
      p.dustAcc = 0;
      BlockId under = groundUnder(w, p.pos, nullptr, 0.2f);
      if (p.sprinting && under && R.tSolid[under]) lv.fx->particles("crumbs", p.pos + vec3(0, 0.1f, 0), 1, {{"block", R.block(under).key}, {"speed", 0.5f}, {"grav", 12}});
      else lv.fx->particles("dust", p.pos, 2, {{"speed", mv.horizSpeed}});
    }
  }
  // your breath fogs in the cold (where snow falls)
  if (!c.water && !p.dead && (breathAcc += dt) > 2.6f) {
    breathAcc = (float)rnd() * 0.6f;
    WeatherSystem* ws = weatherOf(lv);
    if (ws && ws->precipAt(w, p.pos.x, p.pos.y + p.eye, p.pos.z) == 2) {
      vec3 L = lookVector(p.yaw, 0);
      lv.fx->particles("breath", p.pos + vec3(L.x * 0.32f, p.eye - 0.12f, L.z * 0.32f), 3, {{"dx", L.x}, {"dz", L.z}});
    }
  }
  // falling (another system zeroing Entity::fallDist — a seamless crossing, an updraft — cancels the fall)
  if (p.hasFallStart && p.fallDist < fallDistSeen - 1e-4f) p.fallStart = p.pos.y;
  if (!p.onGround && !c.water && !c.lava) { if (!p.hasFallStart || p.pos.y > p.fallStart) { p.fallStart = p.hasFallStart ? std::max(p.fallStart, p.pos.y) : p.pos.y; p.hasFallStart = true; } }
  if (c.water || c.lava) p.hasFallStart = false;
  p.fallDist = fallDistSeen = p.hasFallStart ? std::max(0.f, p.fallStart - p.pos.y) : 0.f;
  if (landT > 0) landT -= dt;
  if (p.onGround && p.hasFallStart) {
    float fall = p.fallStart - p.pos.y;
    p.hasFallStart = false;
    if (fall > 1.2f) landT = 0.2f;
    BlockId landId = groundUnder(w, p.pos, nullptr, 0.2f);
    if (fall > 2.5f && landId && R.tSolid[landId] && !c.water)   // a hard landing throws up a ring of what you land on
      lv.fx->particles("crumbs", p.pos + vec3(0, 0.1f, 0), std::min(28, (int)(fall * 3)), {{"block", R.block(landId).key}, {"speed", std::min(3.f, 0.8f + fall * 0.12f)}, {"grav", 14}});
    // beds, hay, slime and honey break a fall (and the jellyfish mushroom, landed in)
    float soft = (bhas(landId, BF::Bed) || bhas(landId, BF::Bouncy) || bhas(landId, BF::Sticky) || R.block(landId).has("cloud") ||
                  R.block(w.getBlock(ifloor(p.pos.x), ifloor(p.pos.y + 0.1f), ifloor(p.pos.z))).has("softLanding") ? 0.f : startsWith(R.block(landId).key, "hay") ? 0.2f : 1.f) * (1 - charmBonus(p, "fall"));
    if (R.block(landId).has("sunCloud")) giveEffect(lv, p, "slowfall", 10);   // a golden cloud: float down from it
    if (fall > 1.1f && landId == KB().farmland && landId && !lv.isRemote()) trampleFarmland(lv, w, ifloor(p.pos.x), ifloor(p.pos.y - 0.2f), ifloor(p.pos.z));   // jumped on: back to dirt
    soft *= 1 - suitOf(p).fall;   // (the suit's boots, and shock pads)
    int dmg = (int)std::floor((fall - 3) * soft);
    if (fall > 3.4f && !p.creative() && dmg > 0) { DamageSource s; s.type = "fall"; s.bypassArmor = true; hurt((float)dmg, s); sfxUi(lv, p, "thud"); }
  }
  // hitting the water
  if (c.water && !p.wasWater && p.vel.y < -2.5f) { sfxUi(lv, p, "splash"); lv.fx->particles("splash", vec3(p.pos.x, std::floor(p.pos.y + 0.5f) + 0.9f, p.pos.z), 12, {{"big", p.vel.y < -9}}); }
  p.wasWater = c.water;
  breathe(dt);
  bool lavaBoat = false;   // aboard a lava boat the lava never reaches you
  if (p.riding) if (auto* b = dynamic_cast<Boat*>(lv.entity(p.riding))) lavaBoat = b->kind == "lava_rowboat";
  if (lavaBoat) p.burn = 0;
  else if (c.lava) { DamageSource s; s.type = "lava"; hurt(4, s); p.burn = 7; }
  if (p.burn > 0) {
    p.burn -= dt;
    if (c.water) { p.burn = 0; sfxUi(lv, p, "fizz"); }
    if ((p.burnT += dt) > 1) { p.burnT = 0; DamageSource s; s.type = "burn"; hurt(1, s); }
  }
  if (c.cactus) { DamageSource s; s.type = "cactus"; hurt(1, s); }
  if (spikeOverlap(w, p)) {
    float st = p.data.value("spikeT", 0.f) + dt;
    float need = p.sneaking ? 1.f : 0.5f;
    if (st >= need) {
      st = 0;
      DamageSource s; s.type = "cactus"; s.bypass = true;
      hurt(p.sneaking ? 1.f : 2.f, s);
    }
    p.data["spikeT"] = st;
  } else if (p.data.contains("spikeT")) p.data["spikeT"] = 0;
  if (c.fire && !c.water) p.burn = std::max(p.burn, 3.f);
  if (c.hot && !p.sneaking) { if ((p.hotT += dt) > 1) { p.hotT = 0; DamageSource s; s.type = "burn"; hurt(1, s); } }
  // the classic Nether: an ember (buried under the Old World's ash) goes off when it is stepped on: a blast with fire that
  // flings you up; the rubyglass crust over the crystal seas cracks under you, a stage every quarter second, and shatters
  {
    static const BlockId ember = reg().blockId("ember"), ruby = reg().blockId("rubyglass_crystal");
    const int fx = ifloor(p.pos.x), fy = ifloor(p.pos.y - 0.05f), fz = ifloor(p.pos.z);
    const BlockId below = (ember || ruby) && p.onGround ? w.getBlock(fx, fy, fz) : AIR;
    if (ember && below == ember && p.mode != "spectator") {
      w.setBlock(fx, fy, fz, AIR, 0);
      explode(lv, p.realm, vec3(fx + 0.5f, fy + 0.5f, fz + 0.5f), 3.0f);
      p.burn = std::max(p.burn, 5.f);
      p.vel.y = std::max(p.vel.y, 13.f);
    }
    if (ruby && below == ruby && p.mode != "spectator") {
      float t = p.data.value("rubyT", 0.f) + dt;
      if (t >= 0.25f) {
        t = 0;
        const u8 m = w.getMeta(fx, fy, fz);
        const vec3 at(fx + 0.5f, fy + 0.9f, fz + 0.5f);
        if (m >= 3) {
          w.setBlock(fx, fy, fz, AIR, 0);
          lv.fx->sound("glass_break", at, 20);
          lv.fx->particles("crumbs", at, 16, {{"block", "rubyglass_crystal"}, {"speed", 1.4f}, {"grav", 12}});
        } else {
          w.setBlock(fx, fy, fz, ruby, (u8)(m + 1));
          lv.fx->particles("crumbs", at, 3, {{"block", "rubyglass_crystal"}, {"speed", 0.5f}, {"grav", 12}});
        }
      }
      p.data["rubyT"] = t;
    } else if (p.data.contains("rubyT")) p.data.erase("rubyT");
  }
  if (c.acid && !p.creative()) {   // the Sulfur Pools' acid: it eats at bare skin (one hurt a second per piece of armour not worn), and at the armour
    if ((p.acidT += dt) > 1) {
      p.acidT = 0;
      int bare = 0; for (auto& a : p.armor) if (a.empty()) bare++;
      if (bare) { DamageSource s; s.type = "acid"; s.bypassArmor = true; hurt((float)bare, s); }
      wearArmor(p);
      if (bare && !p.data.value("toldAcid", false)) { p.data["toldAcid"] = true; toast(lv, p, "The acid burns! Armour keeps it off your skin.", "bad"); }
    }
  } else p.acidT = 0;
  float voidY = p.realm == REALM_MAIN ? -32.f : dimBase(DIM_OVERWORLD) - 32.f;
  if (p.pos.y < voidY) { DamageSource s; s.type = "void"; s.bypassArmor = s.bypass = true; hurt(4, s); }
  if (p.invuln > 0) p.invuln -= dt;
  if (p.hurtFlash > 0) p.hurtFlash = std::max(0.f, p.hurtFlash - dt * 2.5f);
  if (p.slow > 0) p.slow -= dt;
  if (!p.brokeSomething.empty()) { toastMsg("Your " + p.brokeSomething + " broke", "warn"); sfxUi(lv, p, "hit"); p.brokeSomething.clear(); }
}

// Breath runs out with your head under water; then you drown, a heart a second. Rest heals.
void PlayerController::breathe(float dt) {
  p.recalcMax();
  if (p.stats.contains("refundHearts")) {
    int n = p.stats.value("refundHearts", 0); p.stats.erase("refundHearts");
    if (n > 0) { giveItem(lv, p, ItemStack("heart_crystal", n)); toastMsg("Hearts no longer come from levels \xE2\x80\x94 your " + std::to_string(n) + " extra became Heart Crystals. Eat one for a heart that stays.", "rare"); }
  }
  const Contacts& c = p.contacts;
  // the cold, the heat and the radiation of other worlds against your suit (sim/suit.h): harm while the meter is full
  if (const float harm = suitHazards(lv, p, dt); harm > 0) {
    if ((p.hazardHurt += harm) >= 1) { DamageSource s; s.type = placeClimate(lv, p).temp < 0 ? "freeze" : "burn"; s.bypassArmor = true; hurt(std::floor(p.hazardHurt), s); p.hazardHurt -= std::floor(p.hazardHurt); }
  }
  // under water, or where there's no air (open space: sim/suit.h): the helmet's tank first, then your own breath
  const bool ownBreath = suitBreathe(lv, p, dt, c.eyeWater);
  if (ownBreath && !p.creative() && !p.dead) {
    p.air -= dt / (1 + charmBonus(p, "breath"));
    if (c.eyeWater && rnd() < dt * (p.air <= 0 ? 6 : 1.2)) { vec3 L = lookVector(p.yaw, p.pitch); lv.fx->particles("bubbles", p.pos + vec3(L.x * 0.3f, p.eye - 0.1f, L.z * 0.3f), 1); }
    if (p.air <= 0) {
      p.air = 0;
      if (!c.eyeWater) {   // choking: the others are told (sim/air_lines.h); the gasp quickens as you weaken
        p.airFlags |= AIR_CHOKE;
        if ((p.chokeT -= dt) <= 0) { p.chokeT = 0.5f + 0.5f * std::clamp(p.hp / std::max(1.f, (float)p.maxHp), 0.f, 1.f); sfxUi(lv, p, "choke"); }
      }
      if ((p.drownT += dt) >= 1) {
        p.drownT = 0; DamageSource s; s.bypassArmor = true;
        if (c.eyeWater) { s.type = "drown"; hurt(2, s); }
        else { s.type = "vacuum"; hurt(std::max(1.f, p.maxHp * 0.1f), s); }   // (no air at all: a tenth of your health a second, armour or not)
      }
    }
  } else { p.air = std::min(AIR_MAX, p.air + dt * 6); p.drownT = 0; }
  // slow healing, half a heart every four seconds once you've been safe for a while
  if (rule(lv, "naturalRegen") && !p.dead && p.hp < p.maxHp && gameClock(lv) - p.lastHurtT > 8) {
    if ((p.regenTimer += dt) > 4 / regenFactor(p)) { p.regenTimer = 0; p.heal(1); }   // (1 HP / 4 s; the trees' regen talents shorten the wait)
  }
}

// ---- the crosshair ----------------------------------------------------------------------------
void PlayerController::updateTarget() {
  World& w = world();
  vec3 d = lookVector(p.yaw, p.pitch);
  glm::dvec3 o(p.pos.x, p.pos.y + p.eye, p.pos.z);
  if (aimOverride) {   // over the shoulder: aim at whatever is under the crosshair, as seen from the camera
    RayHit ch = raycastBlocks(w, aimOrigin, aimDir, 10);
    double tt = ch.hit ? ch.dist : 10;
    glm::dvec3 P = aimOrigin + glm::dvec3(aimDir) * tt - o;
    double l = glm::length(P);
    if (l > 0.3) d = vec3(P / l);
  }
  const float reach = multitoolReach(p, REACH);   // (the multitool's beam reaches further: sim/multitool.h)
  RayHit hit = raycastBlocks(w, o, d, reach);
  // A Smooth world: sneaking at the land's edge to build out over it (bridging), aimed at its rounded lip: the block goes
  // beside it, out over the drop, not on top. The lip curves away under you, so the land's side as a block's side was
  // all but never in the aim; aimed at a lip leaning out a little, its side is taken
  if (w.smooth && p.sneaking && hit.hit && hit.normal.y == 1 && landInside(w.getDens(hit.block.x, hit.block.y, hit.block.z))) {
    const vec2 hn(hit.surfNormal.x, hit.surfNormal.z);
    if (glm::length(hn) >= 0.3f) {
      const ivec3 side = std::fabs(hn.x) >= std::fabs(hn.y) ? ivec3(hn.x > 0 ? 1 : -1, 0, 0) : ivec3(0, 0, hn.y > 0 ? 1 : -1);
      const ivec3 c = hit.block + side;
      const BlockId b = w.getBlock(c.x, c.y, c.z);
      if (!landInside(w.getDens(c.x, c.y, c.z)) && (b == AIR || reg().tReplaceable[b])) hit.normal = side;
    }
  }
  // a bench's top drawn over its cell (sim/worktable.h): aimed at where it's drawn, so a drawn square is the square aimed at
  worktopAim(w, o, d, reach, hit);
  // an open hands-on chest's lid and buttons stand up out of its block: aimed at, they're the chest
  if (handsStations) {
    const double lim = hit.hit ? hit.dist : reach;
    ivec3 last(INT_MIN);
    for (double s = 0; s < lim; s += 0.1) {
      const ivec3 c = ivec3(glm::floor(o + glm::dvec3(d) * s));
      if (c == last) continue;
      last = c;
      for (int dy = 0; dy <= 1; dy++) {
        const ivec3 q = c - ivec3(0, dy, 0);
        const float t = handsExtraRay(w, q, vec3(o), d);
        if (t >= 0 && t < (float)lim && (!hit.hit || hit.block != q)) {
          hit.hit = true; hit.block = q; hit.id = w.getBlock(q.x, q.y, q.z); hit.dist = t; hit.normal = ivec3(0, 1, 0);
          hit.point = vec3(o) + d * t;
          s = lim;
          break;
        }
      }
    }
  }
  double ed = hit.hit ? hit.dist : reach;
  u32 ent = 0;
  for (auto& e : lv.entities()) {
    if (e->removed || e->realm != p.realm || e.get() == &p || e->id == p.riding) continue;
    bool vehicle = startsWith(e->type, "boat") || startsWith(e->type, "minecart") || e->data.value("vehicle", false);
    if (!vehicle && !(isMob(*e) && e->hp > 0) && e->type != "corpse") continue;   // (a player's body: use it to take your things back)
    double tt = -1;
    bool rigged = false;
    if (!vehicle) if (auto* c = dynamic_cast<Creature*>(e.get())) {
      const RigModel* M = rigModel(c->modelKey());
      if (M && !M->rig.empty() && !M->parts.empty()) {
        rigged = true;
        float span = std::max(c->w, c->h) * 4.f + 4.f;
        if (glm::distance(vec3(o), c->pos + vec3(0, c->h * 0.5f, 0)) < (double)reach + span) {
          float partT = -1.f;   // (either body: what any look shows: sim/creature_rig.h rigHitPartAny)
          if (rigHitPartAny(*c, *M, vec3(o), d, &partT) >= 0) tt = partT;
        }
      }
    }
    // a rigged mob is only the parts you can see. vehicles and unrigged mobs keep one box
    if (tt < 0 && !rigged) {
      double pad = startsWith(e->type, "boat") ? 0.45 : 0.1, hh = startsWith(e->type, "boat") ? 0.9 : e->h;
      tt = rayAABB(o, glm::dvec3(d), glm::dvec3(e->pos.x - e->w - pad, e->pos.y, e->pos.z - e->w - pad), glm::dvec3(e->pos.x + e->w + pad, e->pos.y + hh, e->pos.z + e->w + pad));
    }
    if (tt >= 0 && tt < ed && tt < (vehicle ? 4.5 : std::max(3.8, (double)reach - 1.2))) { ed = tt; ent = e->id; }
  }
  target = hit; targetEnt = ent;
  targetPoint = hit.hit ? vec3(o + glm::dvec3(d) * (double)hit.dist) : vec3(0);
}
int PlayerController::targetQuarter() const {
  if (!target.hit) return -1;
  float fx = targetPoint.x - target.block.x, fz = targetPoint.z - target.block.z;
  return (fx >= 0.5f ? 1 : 0) + (fz >= 0.5f ? 2 : 0);
}
vec3 PlayerController::hitFrac(const RayHit& hit) const {
  vec3 d = lookVector(p.yaw, p.pitch);
  vec3 h = vec3(p.pos.x, p.pos.y + p.eye, p.pos.z) + d * hit.dist;
  return h - vec3(hit.block);
}
ivec3 PlayerController::placeTarget(const RayHit& hit) const {
  const Registry& R = reg();
  if (R.tReplaceable[hit.id] && !R.tLiquid[hit.id]) return hit.block;
  return hit.block + hit.normal;
}
// (a Smooth world: a body stands on the land as drawn, which lies up to a third of a block under its cells' tops here
//  and there; its feet that far into a cell's top don't keep a block out of it: put there, the block takes the body up
//  onto its top (liftBodiesOnto). Bridging out from the land's edge, your feet a hair into the row beside you, the block
//  you aimed was refused)
static float landDip(const World& w) { return w.smooth ? 0.35f : 0.f; }
bool PlayerController::blockedByBody(int x, int y, int z) {
  const float dip = landDip(world());
  for (auto& e : lv.entities()) {
    if (e->removed || e->realm != p.realm) continue;
    float ew, eh;
    if (e->isPlayer()) { if (static_cast<Player*>(e.get())->dead) continue; ew = PLAYER_W; eh = PLAYER_H; }
    else if (isMob(*e) && e->hp > 0) { ew = e->w; eh = e->h; }
    else continue;
    if (x + 1 > e->pos.x - ew && x < e->pos.x + ew && y + 1 - dip > e->pos.y && y < e->pos.y + eh && z + 1 > e->pos.z - ew && z < e->pos.z + ew) return true;
  }
  return false;
}
void PlayerController::liftBodiesOnto(int x, int y, int z) {
  const float dip = landDip(world());
  if (dip <= 0) return;
  for (auto& e : lv.entities()) {
    if (e->removed || e->realm != p.realm) continue;
    float ew;
    if (e->isPlayer()) ew = PLAYER_W; else if (isMob(*e) && e->hp > 0) ew = e->w; else continue;
    if (x + 1 > e->pos.x - ew && x < e->pos.x + ew && z + 1 > e->pos.z - ew && z < e->pos.z + ew && e->pos.y < y + 1 && e->pos.y >= y + 1 - dip - 1e-4f) {
      e->pos.y = (float)(y + 1); e->vel.y = std::max(e->vel.y, 0.f); e->onGround = true;
    }
  }
}

bool deflectFireball(Level& lv, Entity& by, vec3 eye, vec3 look, float reach);   // sim/creature_entities.cpp
void grappleTake(Level& lv, Player& p, ivec3 anchor, bool give);                     // sim/camping.cpp (its header clashes here)

// ---- mining / attacking / using --------------------------------------------------------------
// a blow on a station's work (the hands-on stations' forge hammer, your own arm's swing): three with a hammer (five without) on the
// smithing table and the Tool Forge, three strokes on the grindstone, one on the loom, fletching and cartography tables
bool PlayerController::handsStrike(const RayHit& hit) {
  World& w = world();
  const ivec3 at = hit.block;
  const std::string st = pairStationAt(w, at);
  if (st.empty() || st == "cartography") return false;   // (the desk is worked at its quill and compass: sim/hands.h)
  const std::vector<ItemStack> v = pairWorkItems(w, at);
  if (v[0].empty() && v[1].empty()) return false;
  // the smithing table (the hands-on smithing table): struck with a hammer only, a blow at most every half second, three to
  // forge it; the result stays on the table
  if (st == "smithing") {
    if (!isStrikingHammer(p.held())) { toastMsg("Strike it with a hammer", "info"); return true; }
    swingArm();
    if (t - strikeT < 0.5 && strikeAt == at) return true;
    const StationResult r = pairWorkResult(lv, w, at);
    const vec3 c = vec3(at) + vec3(0.5f, 0.8125f, 0.5f);
    if (!r.ok) { sfxAt(lv, "anvil_land", c); toastMsg(!r.note.empty() ? r.note : "Nothing comes of those", "info"); strikes = 0; return true; }
    if (strikeAt != at || t - strikeT > 2.5) strikes = 0;
    strikeAt = at; strikeT = t;
    sfxAt(lv, "anvil", c); burst(lv, c, "iron_block", 5, 0.4f);
    if (++strikes >= 3) { strikes = 0; if (smithWorkForge(lv, p, w, at)) burst(lv, c, "iron_block", 18, 0.6f); }
    wearHeld(lv, p, 1);
    return true;
  }
  swingArm();
  const StationResult r = pairWorkResult(lv, w, at);
  if (!r.ok) { pairWorkDo(lv, p, w, at); return true; }   // (it says why not)
  const bool hammer = isStrikingHammer(p.held());
  const int need = st == "smithing" || st == "forge" ? (hammer ? 3 : 5) : st == "grindstone" ? 3 : 1;
  if (strikeAt != at || t - strikeT > 2.5) strikes = 0;
  strikeAt = at; strikeT = t;
  const vec3 c = vec3(at) + vec3(0.5f, 1.f, 0.5f);
  if (++strikes < need) {   // a blow: its ring, its sparks
    if (st == "smithing" || st == "forge") { sfxAt(lv, "anvil", c); burst(lv, c, "iron_block", 3, 0.5f); }
    else if (st == "grindstone") { sfxAt(lv, "grind", c); burst(lv, c, "stone", 3, 0.5f); }
    else sfxMaterial(lv, "wood", "hit", c);
    return true;
  }
  strikes = 0;
  pairWorkDo(lv, p, w, at);
  return true;
}

void PlayerController::interact(float dt, const PlayerInput& in0) {
  if (grindPose && t - grind.last > 0.4) { grindPose = false; if (p.stationKind == 6) p.stationKind = -1; }   // (let go of the wheel)
  PlayerInput inM = in0; const PlayerInput& in = inM;   // (a hand's cast takes its button: see below)
  if (breakCd > 0) breakCd -= dt;
  if (p.attackCd > 0) p.attackCd -= dt;
  if (p.mode == "spectator") { mining.active = false; return; }   // watching only: no breaking, placing, using or fighting
  if (!p.carrying.is_null()) { mining.active = false; if (in.usePressed) placeCarried(); return; }
  const ItemStack& h = p.held();
  if (!h.empty() && h.id == "we_wand") { if (in.attackPressed) weClick(1); if (in.usePressed) weClick(2); mining.active = false; return; }
  Entity* te = targetEnt ? lv.entity(targetEnt) : nullptr;
  // another traveller's ship (sim/visitor_ships.h): walk it and sit in it, but what's aboard and its blocks are its owner's
  if (target.hit && !te && !visitorMayChange(lv, p, p.realm)) {
    const BlockDef& tb = reg().block(target.id);
    const bool holds = world().blockEntity(target.block.x, target.block.y, target.block.z) != nullptr || tb.has("shipHold") || tb.has("helm");
    if (in.attackPressed || (in.usePressed && holds)) toastMsg("This ship is " + visitorOwnerOf(lv, p.realm) + "'s: only they can open, take or change what's aboard");
    mining.active = false;
    inM.attack = inM.attackPressed = false;
    if (holds) inM.use = inM.usePressed = false;
  }
  // a ghast's fireball can be punched back: it flies for you then, and finishes off a ghast it hits
  if (in.attackPressed && deflectFireball(lv, p, vec3(p.pos.x, p.pos.y + p.eye, p.pos.z), lookVector(p.yaw, p.pitch), 4.5f)) { swingAttack(); mining.active = false; fightHold = true; return; }
  handCasting(dt, inM, te);
  // a combat blade swings on a creature, in the air, or at a block (a pick still digs). Creative swords never break blocks.
  const auto meleeBlade = [&] {
    const ItemStack& h = p.held();
    if (h.empty()) return false;
    switch (movesetOf(h.def())) {
      case Moveset::Sword: case Moveset::Greatsword: case Moveset::Spear:
      case Moveset::Mace: case Moveset::Dagger: return true;
      default: return false;
    }
  }();
  // the multitool (sim/multitool.h): its beam cuts and burns from where you stand, its bolts fly; neither swings a blow
  const bool mtHeld = holdingMultitool(p);
  const std::string mtMode = mtHeld ? multitoolModeKey(p) : std::string();
  const bool mtGun = mtHeld && (mtMode == "laser" || mtMode == "bolt");
  mtBeamNow = false;
  const bool allowSwing = (te || !target.hit || meleeBlade) && !mtGun;
  // the off hand swings from the attack button only when the main hand is empty. Two weapons share that button; use blocks.
  const bool offUse = in.usePressed && offHandSwings(p, false, true) && !(target.hit && interactable(target.id));
  // a pick, a shovel or an axe on a block is a dig. A blade cut already going would play on after the button
  // lifts, and that cut turns the whole body. Drop it before it can start.
  const bool digHit = target.hit && !te && !meleeBlade;
  if (digHit) {
    fightHold = false;
    p.data.erase("atkQueue"); p.data.erase("atkQueueOff");
    if (p.atkMove) {
      p.atkMove = MV_NONE; p.atkT = 0; p.atkHit.clear();
      if (p.swing > 0 && p.armJob != 2) p.armJob = 1;
    }
  }
  tickMelee(lv, p, dt, in, allowSwing || offUse, offUse);
  if (digHit) {
    if (p.atkMove) {
      p.atkMove = MV_NONE; p.atkT = 0; p.atkHit.clear();
      if (p.swing > 0 && p.armJob != 2) p.armJob = 1;
    }
    p.data.erase("atkQueue"); p.data.erase("atkQueueOff");
  } else if (p.atkMove) { mining.active = false; fightHold = true; if (in.attackPressed) return; }
  if (!in.attack) fightHold = false;
  if (in.attackPressed && (!target.hit || meleeBlade) && !mtGun) swingAttack();
  // a held swing that hit a creature never digs into the ground behind it; in creative a sword never breaks blocks
  bool noDig = fightHold || (p.creative() && meleeBlade) || p.mode == "adventure";   // adventure: the world stays as it is
  if (mtHeld) {
    if (mtMode == "laser") {
      if (in.attack && !p.atkMove && multitoolBeamReady(lv, p)) {
        const vec3 eye(p.pos.x, p.pos.y + p.eye, p.pos.z);
        mtBeamNow = true;
        mtAtNow = te ? te->pos + vec3(0, te->h * 0.5f, 0) : target.hit ? targetPoint : eye + lookVector(p.yaw, p.pitch) * multitoolReach(p, REACH);
        if (te) multitoolBurn(lv, p, te->id, (float)dt);
        // out among an asteroid field's rocks (sim/space_places.h): the beam held on one breaks it
        int rock = -1; vec3 rockAt;
        if (!te && p.realm == REALM_SHIP && fieldRayRock(lv, eye, lookVector(p.yaw, p.pitch), multitoolReach(p, REACH), rock, rockAt)
            && (!target.hit || glm::distance(eye, rockAt) < glm::distance(eye, targetPoint))) {
          mtAtNow = rockAt; noDig = true;
          spaceRockBeam(lv, p, rock, (float)dt);
        }
        // aboard a derelict (sim/derelict.h): the beam on a floater sets it off, held on a turret breaks it
        u32 hz = 0; vec3 hzAt;
        if (!te && isDerelictRealm(p.realm) && derelictRayHazard(lv, p.realm, eye, lookVector(p.yaw, p.pitch), multitoolReach(p, REACH) + 8.f, hz, hzAt)
            && (!target.hit || glm::distance(eye, hzAt) < glm::distance(eye, targetPoint))) {
          mtAtNow = hzAt; noDig = true;
          derelictHazardHit(lv, p, hz, (float)dt);
        }
      } else if (in.attack) noDig = true;   // (locked while it cools, or out of charge: it doesn't cut)
    } else {
      noDig = true;   // (the other modes never dig: the bolt caster shoots, the rest are used)
      if (mtMode == "bolt" && in.attack && multitoolBolt(lv, p) && p.realm == REALM_SHIP) {   // (out on a spacewalk: a raiding pirate in its way, sim/space_traffic.h)
        int pi = -1; vec3 at;
        const vec3 eye(p.pos.x, p.pos.y + p.eye, p.pos.z);
        if (pirateRay(lv, eye, lookVector(p.yaw, p.pitch), 80.f, pi, at)) pirateHit(lv, p, pi, multitoolStats(multitoolSpec(p.held())).boltDmg);
      }
    }
  }
  // Hands-on Stations: an open barrel's tray (a strike takes one; sneaking, the stack)
  if (handsStations && target.hit && !te && handsBarrel(world(), target.block) && chestLidOpen(world(), target.block)
      && handsBarrelAim(world(), target.block, vec3(p.pos.x, p.pos.y + p.eye, p.pos.z), lookVector(p.yaw, p.pitch)).what >= HandsChestAim::Tray) {   // (its tray or buttons: else it breaks as ever)
    noDig = true;
    if (in.attackPressed && !p.atkMove && handsBarrelTake(lv, p, world(), target.block, vec3(p.pos.x, p.pos.y + p.eye, p.pos.z), lookVector(p.yaw, p.pitch), p.sneaking)) swingArm();
  }
  // Hands-on Stations: an open large chest or cabinet is reached into too (a strike takes one; sneaking, the stack)
  else if (handsStations && target.hit && !te && bhas(target.id, BF::Container) && !handsChest(world(), target.block) && chestLidOpen(world(), target.block)) {
    const ivec3 store = coffinFoot(world(), target.block);
    const int slot = chestSlotAtRay(world(), store, vec3(p.pos.x, p.pos.y + p.eye, p.pos.z), lookVector(p.yaw, p.pitch));
    if (slot >= 0) noDig = true;   // (reached into; anywhere else it breaks as ever)
    if (in.attackPressed && !p.atkMove && slot >= 0 && chestTake(lv, p, world(), store, slot, !p.sneaking, true)) swingArm();
  }
  // Hands-on Stations: an open chest's tray is reached into, not dug (a strike takes one; sneaking, the stack)
  if (handsStations && target.hit && !te && handsChest(world(), target.block) && chestLidOpen(world(), target.block)
      && handsChestAim(world(), target.block, vec3(p.pos.x, p.pos.y + p.eye, p.pos.z), lookVector(p.yaw, p.pitch)).what >= HandsChestAim::Tray) {
    noDig = true;
    if (in.attackPressed && !p.atkMove && handsChestTake(lv, p, world(), target.block, vec3(p.pos.x, p.pos.y + p.eye, p.pos.z), lookVector(p.yaw, p.pitch), p.sneaking)) swingArm();
  }
  // Hands-on Stations: an anvil with work on it is struck with a hammer, not dug
  if (handsStations && target.hit && !te && reg().block(target.id).str("station") == "anvil" && !anvilWorkItems(world(), target.block)[0].empty()) {
    noDig = true;
    if (in.attackPressed && !p.atkMove) {
      if (isStrikingHammer(p.held())) { swingArm(); handsAnvilStrike(lv, p, world(), target.block, t); }
      else toastMsg("Strike it with a hammer", "info");
    }
  }
  // Hands-on Stations: a station with work on it is struck, not dug (take what's on it off first to break it)
  if (handsStations && target.hit && !te && !pairStationAt(world(), target.block).empty()) {
    const std::vector<ItemStack> v = pairWorkItems(world(), target.block);
    if (!v[0].empty() || !v[1].empty()) {
      noDig = true;
      if (in.attackPressed && !p.atkMove) handsStrike(target);
    }
  }
  // creative: every fresh click breaks the block it's on at once, however short the click and however soon after the
  // last one; holding repeats every quarter second
  if (p.creative() && in.attackPressed && target.hit && !te && !noDig) {
    const RayHit& tg = target;
    if (mining.active) rememberDamage(lv, mining);
    p.swinging = true; if (p.swing == 0) p.swing = 0.0001f;
    if (!meleeBlade) { if (p.atkMove) { p.atkMove = MV_NONE; p.atkT = 0; p.atkHit.clear(); } p.data.erase("atkQueue"); p.data.erase("atkQueueOff"); p.armJob = 1; }
    breakBlock(tg.block.x, tg.block.y, tg.block.z); forgetDamage(lv, tg.block.x, tg.block.y, tg.block.z);
    mining.active = false; breakCd = 0.25f;
  } else if (in.attack && target.hit && !te && !noDig) {
    const RayHit& tg = target;
    if (!mining.active || mining.x != tg.block.x || mining.y != tg.block.y || mining.z != tg.block.z || mining.id != tg.id) {
      if (mining.active) rememberDamage(lv, mining);   // a block you gave up on keeps its cracks for a while
      mining = Mining{true, tg.block.x, tg.block.y, tg.block.z, tg.id, damageFor(lv, tg.block.x, tg.block.y, tg.block.z, tg.id), breakTime(tg.id, &tg), 0};
    }
    if (!mtBeamNow) { p.swinging = true; if (p.swing == 0) p.swing = 0.0001f; }   // (a beam is held steady, not swung)
    if (!meleeBlade) { if (p.atkMove) { p.atkMove = MV_NONE; p.atkT = 0; p.atkHit.clear(); } p.data.erase("atkQueue"); p.data.erase("atkQueueOff"); p.armJob = 1; }
    if (breakCd <= 0 && std::isfinite(mining.time)) {
      mining.progress += mining.time <= 0 ? 1 : dt / mining.time;
      mining.pt += dt;
      const BlockDef& b = reg().block(tg.id);
      if (mining.pt > 0.22f) { mining.pt = 0; sfxMaterial(lv, b.sound, "dig", vec3(tg.block) + vec3(0.5f)); burst(lv, vec3(tg.block) + vec3(0.5f) + vec3(tg.normal) * 0.52f, b.key, 2, 0.6f); }
      if (mining.progress >= 1) { breakBlock(tg.block.x, tg.block.y, tg.block.z); forgetDamage(lv, tg.block.x, tg.block.y, tg.block.z); mining.active = false; breakCd = 0.18f; }
    }
  } else { if (mining.active) rememberDamage(lv, mining); mining.active = false; }
  // what the others see you dig (net/ sends it: the cracks on their screens too)
  p.mineP = mining.active ? std::clamp(mining.progress, 0.f, 1.f) : 0.f;
  if (mining.active) p.mineAt = ivec3(mining.x, mining.y, mining.z);
  // holding use repeats only after a fresh press in the game
  if (!in.use || t - interactAt > 0.15) useArmed = false;
  interactAt = t;
  if (in.usePressed && !offUse) { useArmed = true; useRepeat = 0.28f; use(false, in); }
  else if (in.use && useArmed) { useRepeat -= dt; if (useRepeat <= 0) { useRepeat = 0.22f; use(true, in); } }
}

// the spell hands (sim/magic_hands.cpp): a spell readied in a free hand casts with that hand's button: attack the right
// (at a creature or thin air; with a staff, anywhere), use the left (unless what you look at is for using). Both within
// a moment of each other: both hands at once (the dual cast, or two spells fused). Held, an attack spell keeps coming.
// The press is the spell's: no punch, dig or use comes of it.
void PlayerController::handCasting(float dt, PlayerInput& in, Entity* te) {
  if (p.dead || p.riding) { castWaitR = castWaitL = -1; castHoldR = castHoldL = false; return; }
  const bool rOk = handCasts(p, 0), lOk = handCasts(p, 1);
  const ItemStack& held = p.held();
  const bool staffR = heldStaff(p) != nullptr;
  bool forUse = false;
  if (target.hit && !te) { const BlockDef& b = reg().block(target.id); forUse = interactable(target.id) || b.has("harvest") || b.key == "sluice" || b.key == "sealed_barrel" || b.key == "bloomery"; }
  const bool rPress = rOk && in.attackPressed && (te || !target.hit || (staffR && !forUse));   // (a staff casts anywhere, but not at something for using: your grave, a chest's tray, a lever)
  if (te && !isFoe(*te)) forUse = true;   // (a villager, a horse, a pet: used as ever)
  const bool lPress = lOk && in.usePressed && !forUse && !p.sneaking && (held.empty() || staffR);
  if (!in.attack) castHoldR = false;
  if (!in.use) castHoldL = false;
  if (rPress) { if (castWaitR < 0) castWaitR = lOk ? 0.09f : 0.f; castHoldR = true; }
  if (lPress) { if (castWaitL < 0) castWaitL = rOk ? 0.09f : 0.f; castHoldL = true; }
  if (castHoldR || castWaitR >= 0) { in.attackPressed = false; in.attack = false; }
  if (castHoldL || castWaitL >= 0) { in.usePressed = false; in.use = false; }
  if (castWaitR >= 0 && castWaitL >= 0) { castWaitR = castWaitL = -1; castHand(lv, p, 2); swingAttack(); return; }
  bool cast = false;
  if (castWaitR >= 0 && (castWaitR -= dt) < 0) { castWaitR = -1; castHand(lv, p, 0); cast = true; }
  if (castWaitL >= 0 && (castWaitL -= dt) < 0) { castWaitL = -1; castHand(lv, p, 1); cast = true; }
  if (cast || castWaitR >= 0 || castWaitL >= 0) return;
  // held: the attack spells keep coming as fast as the hand can cast them
  MagicState& m = magicState(lv, p);
  auto repeats = [](const std::string& k) { const SpellDef* S = magicData().spell(k); return !k.empty() && spellRepeats(k) && S && S->castTime <= 0; };
  const bool hr = castHoldR && rOk && repeats(activeSpell(p)), hl = castHoldL && lOk && repeats(offSpell(p));
  if (hr && hl) { if (m.castCd <= 0 && m.castCdL <= 0) castHand(lv, p, 2); }
  else if (hr) { if (m.castCd <= 0) castHand(lv, p, 0); }
  else if (hl) { if (m.castCdL <= 0) castHand(lv, p, 1); }
}

float PlayerController::breakTime(BlockId id, const RayHit* hit) {
  if (hit) if (const BlockId rug = rugBlockOf(world().getCoat(hit->block.x, hit->block.y, hit->block.z))) id = rug;   // (a rug on it: that comes up first, as quick as carpet)
  const BlockDef& b = reg().block(id);
  if (p.creative()) return 0.05f;   // creative breaks anything, bedrock and command blocks too
  if (b.hardness < 0) return INFINITY;
  if (b.hardness == 0) return 0;
  const ToolInfo* tool = heldTool(p);
  if (needsAxe(lv, id) && !(tool && (tool->type == "axe" || tool->type == "beam"))) {   // immersive: no punching trees (a multitool's beam cuts them)
    static double hintAt = -10;
    if (nowSeconds() - hintAt > 4) { hintAt = nowSeconds(); toastMsg("You need an axe"); }
    return INFINITY;
  }
  bool right = tool && !b.tool.empty() && (tool->type == b.tool || tool->type == "beam");   // (the beam cuts whatever a pick, axe or shovel would)
  bool harvest = !b.tier || (right && tool->tier >= b.tier);
  if (b.has("needTier") && (!harvest || (p.realm == REALM_MAIN && dimOfY(ifloor(p.pos.y)) == DIM_END))) return INFINITY;
  float t2 = b.hardness * (harvest ? 1.5f : 5.f) / (right ? tool->speed : 1.f);
  if (tool && tool->type == "sword" && bhas(id, BF::IsLeaves)) t2 /= 3;
  if (fellTrunk(id) && !p.sneaking && hit) {
    std::vector<std::array<int, 4>> logs, leaves; bool ok;
    scanTree(hit->block.x, hit->block.y, hit->block.z, logs, leaves, ok);
    if (ok) t2 *= std::min(3.f, 1 + 0.1f * (logs.size() - 1));
  }
  if (p.contacts.eyeWater) t2 *= 3;
  t2 /= gearBreakDivisor(p, b, p.inv[p.selected]);   // a well-used tool, haste (sim/gear_level.h)
  for (auto& h : hooks().breakTime) t2 = h(*this, id, t2);
  return std::max(0.05f, t2);
}
bool PlayerController::canHarvest(BlockId id) {
  const BlockDef& b = reg().block(id);
  if (!b.tier) return true;
  const ToolInfo* tool = heldTool(p);
  return tool && (tool->type == b.tool || (tool->type == "beam" && !b.tool.empty())) && tool->tier >= b.tier;
}

void PlayerController::breakBlock(int x, int y, int z) {
  World& w = world();
  BlockId id = w.getBlock(x, y, z);
  if (!id) return;
  if (target.hit && target.part >= 0 && target.block == ivec3(x, y, z)) {   // an attachment aimed at: only that part (sim/attach_play.h)
    const auto* parts = w.attachments(x, y, z);
    if (parts && target.part < (int)parts->size() && (*parts)[target.part].id == target.id) {
      const bool harvest = canHarvest(target.id);
      breakAttachment(lv, &p, w, x, y, z, target.part, harvest && !p.creative(), heldTool(p));
      wearHeld(lv, p, reg().block(target.id).hardness > 0 ? 1 : 0);
      p.stats["blocksMined"] = p.stats.value("blocksMined", 0) + 1;
      return;
    }
  }
  const BlockDef& b = reg().block(id);
  if (lv.events && !lv.events->emit("blockBreak", json::array({p.name, x, y, z, b.key}))) return;   // a mod said no
  if (const BlockId rug = rugBlockOf(w.getCoat(x, y, z))) {   // a rug on it comes up first (world/rug.h); the floor stays
    w.setCoat(x, y, z, 0, SetFlags::Urgent);
    const BlockDef& rd = reg().block(rug);
    const vec3 at = vec3(x, y, z) + vec3(0.5f, 1.1f, 0.5f);
    if (!p.creative()) dropItem(lv, p.realm, ItemStack(rd.drop.empty() ? rd.key : rd.drop, 1), at, true, (const vec3*)nullptr);
    sfxMaterial(lv, rd.sound, "break", at); burst(lv, at, rd.key, 8, 0.8f);
    return;
  }
  if (fellTrunk(id) && !p.sneaking && rule(lv, "treeFelling")) {
    std::vector<std::array<int, 4>> logs, leaves; bool ok;
    scanTree(x, y, z, logs, leaves, ok);
    if (ok) { fellTree(x, y, z, logs, leaves); return; }
  }
  bool harvest = canHarvest(id);
  u8 meta = w.getMeta(x, y, z);
  const bool placed = blockTakePlaced(lv, p.realm, x, y, z);   // (put there by a player: the tool doesn't level on it)
  if (json* ent = w.blockEntity(x, y, z)) { json copy = *ent; spillEntity(lv, w, copy, x, y, z); }
  w.setBlock(x, y, z, AIR, 0, SetFlags::Urgent);
  afterBreak(x, y, z, id, meta);
  vec3 c = vec3(x, y, z) + vec3(0.5f);
  sfxMaterial(lv, b.sound, "break", c);
  burst(lv, c, b.key, 14, 1.2f);
  const std::string oreMetal = immersive(lv) ? metalOfOreBlock(b.key) : std::string();
  // (cut with the multitool's beam: what it gives goes straight into your bags, as the beam draws it in: sim/multitool.h)
  auto take = [&](const ItemStack& s) { const int left = giveItem(lv, p, s); if (left > 0) { ItemStack r = s; r.n = left; dropItem(lv, p.realm, r, c, true, (const vec3*)nullptr); } };
  if (harvest && !p.creative() && !oreMetal.empty()) {
    const ItemStack piece(oreMetal + "_ore_piece", 1 + (rnd() < 0.5 ? 1 : 0));
    if (mtBeamNow) take(piece); else dropItem(lv, p.realm, piece, c, true, (const vec3*)nullptr);   // immersive: ore pieces (core/metals.h)
  } else if (harvest && !p.creative() && mtBeamNow) { for (const ItemStack& s : blockDrops(lv, w, x, y, z, id, meta, heldTool(p), false)) take(s); }
  else if (harvest && !p.creative()) dropBlockItems(lv, w, x, y, z, id, false, meta, heldTool(p));
  if (!p.creative()) if (const std::string fr = b.str("fruit"); !fr.empty() && rnd() < 0.15) dropItem(lv, p.realm, ItemStack(fr, 1), c, true, (const vec3*)nullptr);   // fruit from leaves (cherries)
  strawOnBreak(lv, *this, p, x, y, z, id);   // sim/straw.h: straw from grass cut with a knife or scythe
  if (!p.creative() && immersive(lv) && isRock(id)) caveIn(lv, w, x, y, z, (float)rnd());   // sim/cavein.h: now and then a little rubble from an unsupported roof
  if (!p.creative() && bhas(id, BF::IsLeaves) && immersive(lv) && rnd() < LEAF_STICK_CHANCE) dropItem(lv, p.realm, ItemStack("stick", 1), c, true, (const vec3*)nullptr);   // immersive: sticks from leaves
  if (harvest && b.num("xp") > 0) { vec3 at(x + 0.5f, y + 0.8f, z + 0.5f); grantXP(lv, p, (int)b.num("xp"), &at); }
  if (!p.creative()) onBlockBroken(lv, p, x, y, z, b, meta, harvest, placed);   // the gathering skills, their luck and perks (sim/skills.h)
  wearHeld(lv, p, b.hardness > 0 ? 1 : 0);
  p.stats["blocksMined"] = p.stats.value("blocksMined", 0) + 1;
}

// ---- tree felling (Tree Capitator) ----
// a tree's wood: its logs and branches, a big mushroom's stem; its crown: leaves, a big mushroom's cap, a fungus's wart
bool fellTrunk(BlockId id) {
  if (bhas(id, BF::IsLog)) return true;
  static const BlockId a = reg().blockId("mushroom_stem"), b = reg().blockId("glowshroom_stem");
  return id && (id == a || id == b);
}
bool fellCrown(BlockId id) {
  if (bhas(id, BF::IsLeaves)) return true;
  static const std::vector<BlockId> caps = [] {
    std::vector<BlockId> v;
    for (const char* k : {"red_mushroom_block", "brown_mushroom_block", "nether_wart_block", "warped_wart_block", "shroomlight",
                          "glowshroom_cap", "mossy_glowshroom_cap", "amaranita_cap", "umbrella_cap", "blossom_cap"})
      if (const BlockId id = reg().blockId(k)) v.push_back(id);
    return v;
  }();
  return id && std::find(caps.begin(), caps.end(), id) != caps.end();
}
// The whole tree a log belongs to (its wood above the cut, then its crown); false = not a tree that falls (a player's
// own log, a house's beam). Every tree comes down whole: a growing tree's thick trunk (several blocks across, roots
// round its foot) by the whole of its trunk at the cut, an old tree's wood up and out from it, its crown out to the
// leaves another tree's wood holds (sim/gameplay.h)
bool scanTreeAt(const World& w, int realm, int x, int y, int z, std::vector<std::array<int, 4>>& logs, std::vector<std::array<int, 4>>& leaves) {
  (void)realm;
  logs.clear(); leaves.clear();
  auto key = [](int a, int b, int c) { return ((u64)(u32)a * 73856093ull) ^ ((u64)(u32)b << 40) ^ ((u64)(u32)c * 19349663ull) ^ ((u64)(u32)c << 20); };
  const BlockId start = w.getBlock(x, y, z);
  if (!fellTrunk(start) || w.placedAt(x, y, z)) return false;   // (a log a player put there: just that one)
  std::unordered_set<u64> wood;
  auto addLog = [&](int a, int b, int c, BlockId id) { if (wood.insert(key(a, b, c)).second) logs.push_back({a, b, c, (int)id}); };
  const bool grown = (w.getMeta(x, y, z) & DYN_BRANCH) && reg().block(start).has("dynTree");
  if (grown) {
    // a growing tree: the whole of its trunk at the cut (each block of it there joined to the cut one, its own wood, a
    // thick trunk's two or three across), then all its wood that leaves with nothing under it. Only that tree's own
    // branches, never a log wall it touches
    std::vector<ivec3> cut{ivec3(x, y, z)};
    for (size_t i = 0; i < cut.size(); i++) for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) {
      const ivec3 n = cut[i] + ivec3(dx, 0, dz);
      if (std::abs(n.x - x) > 2 || std::abs(n.z - z) > 2 || std::find(cut.begin(), cut.end(), n) != cut.end()) continue;
      if (w.getBlock(n.x, n.y, n.z) == start && (w.getMeta(n.x, n.y, n.z) & DYN_BRANCH) && !w.placedAt(n.x, n.y, n.z)) cut.push_back(n);
    }
    std::vector<ivec3> above;
    looseBranches(w, cut, above, 8192);
    for (const ivec3& c : cut) addLog(c.x, c.y, c.z, start);
    for (const ivec3& c : above) addLog(c.x, c.y, c.z, w.getBlock(c.x, c.y, c.z));
  } else {
    // an old tree: its wood up and out from the cut (a thick trunk's other blocks beside it too), none under the cut
    std::vector<std::array<int, 3>> q = {{x, y, z}};
    std::unordered_set<u64> seen;
    while (!q.empty() && logs.size() < 1500) {
      auto [a, b, c] = q.back(); q.pop_back();
      if (!seen.insert(key(a, b, c)).second) continue;
      const BlockId id = w.getBlock(a, b, c);
      if (!fellTrunk(id) || w.placedAt(a, b, c)) continue;
      addLog(a, b, c, id);
      for (int dy = -1; dy <= 1; dy++) for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) {
        if (!dx && !dy && !dz) continue;
        const int nx = a + dx, ny = b + dy, nz = c + dz;
        if (ny < y || std::abs(nx - x) > 14 || std::abs(nz - z) > 14) continue;
        q.push_back({nx, ny, nz});
      }
    }
  }
  if (logs.empty() || (!grown && logs.size() < 2)) return false;
  // its crown: the leaves (a cap) joined to its wood, out through each other up to seven blocks, but not those another
  // tree's wood holds (within three of it: that tree's, they stay)
  ivec3 lo(INT_MAX), hi(INT_MIN);
  for (auto& l : logs) { lo = glm::min(lo, ivec3(l[0], l[1], l[2])); hi = glm::max(hi, ivec3(l[0], l[1], l[2])); }
  constexpr int REACH = 7, HOLD = 3;
  const ivec3 o = lo - ivec3(REACH + HOLD), n = hi - lo + ivec3(2 * (REACH + HOLD) + 1);
  const size_t N = (size_t)n.x * n.y * n.z;
  if (N > 6000000) return false;
  auto at = [&](ivec3 p) { const ivec3 d = p - o; return ((size_t)d.y * n.z + d.z) * n.x + d.x; };
  auto inBox = [&](ivec3 p) { const ivec3 d = p - o; return d.x >= 0 && d.y >= 0 && d.z >= 0 && d.x < n.x && d.y < n.y && d.z < n.z; };
  std::vector<u8> held(N, 0);   // another tree's wood, then (spread) where it holds leaves
  for (int b = o.y; b < o.y + n.y; b++) for (int c = o.z; c < o.z + n.z; c++) for (int a = o.x; a < o.x + n.x; a++)
    if (fellTrunk(w.getBlock(a, b, c)) && !wood.count(key(a, b, c))) held[at(ivec3(a, b, c))] = 1;
  for (int ax = 0; ax < 3; ax++) {   // (spread three each way, an axis at a time)
    std::vector<u8> nx(held);
    for (int b = 0; b < n.y; b++) for (int c = 0; c < n.z; c++) for (int a = 0; a < n.x; a++) {
      const ivec3 p = o + ivec3(a, b, c);
      if (!held[at(p)]) continue;
      for (int d = -HOLD; d <= HOLD; d++) { ivec3 q = p; q[ax] += d; if (inBox(q)) nx[at(q)] = 1; }
    }
    held.swap(nx);
  }
  std::vector<u8> got(N, 0);
  std::vector<std::pair<ivec3, int>> fq;
  for (auto& l : logs) for (int dy = -1; dy <= 1; dy++) for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) {
    const ivec3 p(l[0] + dx, l[1] + dy, l[2] + dz);
    if (!inBox(p) || got[at(p)]) continue;
    const BlockId id = w.getBlock(p.x, p.y, p.z);
    if (!fellCrown(id) || w.placedAt(p.x, p.y, p.z)) continue;
    got[at(p)] = 1; fq.push_back({p, 1});   // (touching its wood: its own, whatever else is near)
  }
  for (size_t i = 0; i < fq.size() && fq.size() < 6000; i++) {
    const auto [p, d] = fq[i];
    leaves.push_back({p.x, p.y, p.z, (int)w.getBlock(p.x, p.y, p.z)});
    if (d >= REACH) continue;
    for (int ey = -1; ey <= 1; ey++) for (int ez = -1; ez <= 1; ez++) for (int ex = -1; ex <= 1; ex++) {   // (any side or corner: a step a block out)
      const ivec3 q = p + ivec3(ex, ey, ez);
      if (!inBox(q) || got[at(q)] || held[at(q)]) continue;
      if (!fellCrown(w.getBlock(q.x, q.y, q.z)) || w.placedAt(q.x, q.y, q.z)) continue;
      got[at(q)] = 1; fq.push_back({q, d + 1});
    }
  }
  if (grown || leaves.size() >= 4) return true;
  // leafless trees still fall as trees: a single straight trunk on the land (a dead tree, a charred one, a bare one)
  bool one = logs.size() >= 3; int minY = logs[0][1];
  for (auto& l : logs) { if (l[0] != logs[0][0] || l[2] != logs[0][2]) one = false; minY = std::min(minY, l[1]); }
  const BlockId g = w.getBlock(logs[0][0], minY - 1, logs[0][2]);
  return one && g && reg().block(g).has("natural") && !fellTrunk(g);
}
void PlayerController::scanTree(int x, int y, int z, std::vector<std::array<int, 4>>& logs, std::vector<std::array<int, 4>>& leaves, bool& ok) {
  ok = scanTreeAt(world(), p.realm, x, y, z, logs, leaves);
}
void PlayerController::fellTree(int x, int y, int z, const std::vector<std::array<int, 4>>& logs, const std::vector<std::array<int, 4>>& leaves) {
  World& w = world();
  const Registry& R = reg();
  std::map<std::string, int> counts, extras;
  const std::vector<FelledBlock> fallen = felledBlocks(w, logs, leaves);   // (as they stand: each branch its thickness)
  std::vector<std::pair<BlockId, u8>> grown;   // a growing tree's branches: their wood by volume (sim/dyntree.h)
  for (auto& l : logs) {
    const u8 m = w.getMeta(l[0], l[1], l[2]);
    if ((m & DYN_BRANCH) && R.block((BlockId)l[3]).has("dynTree")) grown.push_back({(BlockId)l[3], m});
    else {   // (what the block gives: a big mushroom's stem nothing)
      const BlockDef& d = R.block((BlockId)l[3]);
      const std::string k = d.drop.empty() ? d.key : d.drop;
      if (R.item(k)) counts[k]++;
    }
  }
  if (!grown.empty()) { int sticks = 0; dynTreeYield(grown, counts, sticks); if (sticks) extras["stick"] += sticks; }
  for (auto& l : leaves) {
    if (!bhas((BlockId)l[3], BF::IsLeaves)) {   // a cap, a wart: what it gives as broken (a mushroom's cap now and then a mushroom)
      const BlockDef& d = R.block((BlockId)l[3]);
      const std::string k = d.drop.empty() ? d.key : d.drop;
      if (R.item(k) && rnd() < d.num("dropChance", 1.0)) extras[k]++;
      continue;
    }
    // (the falling tree takes up to 360 of its blocks: felledBlocks)
    // the sapling of the tree it came from, so every kind can be grown back
    if (rnd() < 0.05) extras[R.block((BlockId)l[3]).str("sapling", "sapling")]++;
    if (l[3] == KB().leaves && rnd() < 0.02) extras["apple"]++;
    if (const std::string fr = R.block((BlockId)l[3]).str("fruit"); !fr.empty() && rnd() < 0.12) extras[fr]++;   // flowering cherry leaves: cherries
    { static const BlockId palmLeaves = R.blockId("palm_leaves"); if (palmLeaves && l[3] == palmLeaves && rnd() < 0.06) extras["coconut"]++; }   // a felled palm drops its coconuts
    if (rnd() < 0.015) extras["stick"]++;
  }
  if (!p.creative()) {   // Lumberjack's fifth more logs, Forester's sapling (the leaves' kind, else the trunk's: sim/skills.h)
    std::string sap = leaves.empty() ? std::string() : R.block((BlockId)leaves[0][3]).str("sapling", "sapling");
    if (sap.empty() || !R.item(sap)) {
      const std::string lk = R.block((BlockId)logs[0][3]).key;
      sap = lk == "log" ? "sapling" : endsWith(lk, "_log") ? lk.substr(0, lk.size() - 4) + "_sapling" : "";
    }
  }
  if (!p.creative()) {   // the axe levels: each log of the felled tree (none for logs a player put there)
    int grown = 0;
    for (auto& l : logs) if (!blockTakePlaced(lv, p.realm, l[0], l[1], l[2])) grown++;
    if (grown > 0) gearGain(lv, p, p.inv[p.selected], (double)grown);
  }
  for (auto& l : logs) w.setBlock(l[0], l[1], l[2], AIR, 0, SetFlags::Urgent);
  for (auto& l : leaves) w.setBlock(l[0], l[1], l[2], AIR, 0, SetFlags::Urgent);
  std::vector<ItemStack> drops;
  for (auto& [k, n] : counts) { int left = n; while (left > 0) { int s = std::min(64, left); drops.push_back(ItemStack(k, s)); left -= s; } }
  for (auto& [k, n] : extras) if (R.item(k)) drops.push_back(ItemStack(k, n));
  float dirYaw = std::atan2(-(x + 0.5f - p.pos.x), -(z + 0.5f - p.pos.z));   // fall away from the chopper
  spawnFallingTree(lv, p.realm, fallen, ivec3(x, y, z), dirYaw, drops);
  {   // anything of a growing tree the fall did not take (past its size cap): it comes down too, nothing left hanging
    std::vector<ivec3> cut;
    for (auto& l : logs) cut.push_back(ivec3(l[0], l[1], l[2]));
    dropLooseBranches(lv, w, cut, !p.creative());
  }
  sfxMaterial(lv, "wood", "break", vec3(x, y, z));
  wearHeld(lv, p, (int)std::ceil(logs.size() / 2.0));
  p.stats["blocksMined"] = p.stats.value("blocksMined", 0) + (int)logs.size();
  int got = 0; for (auto& [k, n] : counts) got += n;
  toastMsg("Timber! " + std::to_string(got) + " logs", "good");
}

// ---- using --------------------------------------------------------------------------------------
void PlayerController::useOffhand(bool repeat, const PlayerInput& in) {
  std::swap(p.inv[p.selected], p.offhand[0]);
  use(repeat, in, true);
  std::swap(p.inv[p.selected], p.offhand[0]);
}

bool interactable(BlockId id) {
  const BlockDef& b = reg().block(id);
  static const char* keys[] = {"anvil", "enchant", "brewing", "grindstone", "loom", "smithing", "cartography", "fletching", "composter", "cauldron", "lectern", "barrel", "chest", "furnace", "smoker", "crafting", "table", "bench", "bed", "door", "gate", "trapdoor", "bell", "note", "jukebox", "shelf", "bookcase", "campfire", "cooking", "altar", "forge", "press", "mill", "rack", "stand"};
  for (const char* k : {"container", "table", "furnace", "lectern", "station", "enderChest", "partyChest", "machine", "stonecutter", "jukebox", "bed", "door", "trapdoor", "noteBlock", "bellBlock", "cauldron", "pile", "placedBackpack", "frame", "sign", "pot"}) if (b.has(k)) return true;
  if (b.has("grave") || b.has("rs") || b.has("carry")) return true;   // (your grave, levers and buttons, things you pick up)
  if (reg().tShape[id] == ShapeKind::Gate) return true;
  for (const char* k : keys) if (b.key.find(k) != std::string::npos) return true;
  return false;
}

void PlayerController::use(bool repeat, const PlayerInput& in, bool fromOff) {
  useFromOff = fromOff;
  // the use held down after it was spent on a creature or a cart: nothing more till it's let go (held, a chain used on a
  // cart went on trying to hang the chain on the rail under it: "There's no room for it there")
  if (!repeat) usedOnEntity = false;
  else if (usedOnEntity) return;
  // a free rope (sim/rope_swing.h): use lets go of the one you hang on, flying on as you swung; with an empty hand by
  // one, you take hold of it
  if (p.ropeHold) { if (!repeat) ropeLetGo(p); return; }
  static const BlockId hookBlock = reg().blockId("grapple_anchor");
  if (!repeat && !fromOff && p.held().empty() && p.carrying.is_null() && !(target.hit && target.id == hookBlock))   // (aimed at the hook: it's taken back)
    if (RopeLine* r = ropeNear(lv, p.realm, p.pos + vec3(0, ROPE_HANDS - 0.3f, 0), 1.1f)) {
      // sneak and use it: a sharp tug frees the hook, and it drops to you, rope and all (the hook is often far out of reach
      // up a wall or a cave's roof); else you take hold of it
      if (in.sneak && r->data.contains("anchor") && r->data["anchor"].is_array() && r->data["anchor"].size() == 3) {
        const ivec3 a(r->data["anchor"][0].get<int>(), r->data["anchor"][1].get<int>(), r->data["anchor"][2].get<int>());
        grappleTake(lv, p, a, true);
        toastMsg("You tug the hook free and coil the rope");
        swingArm();
        return;
      }
      ropeGrab(lv, p, *r); return;
    }
  // a held sneak key/button always counts when using: flying (creative) and gliding clear p.sneaking (there sneak
  // means "down"), so a block in hand would open the chest instead of going against it (furnish.js)
  struct SneakScope { bool& r; bool old; ~SneakScope() { r = old; } } sneakScope{p.sneaking, p.sneaking};
  if (in.sneak && !p.riding) p.sneaking = true;
  World& w = world();
  const Registry& R = reg();
  const RayHit* hit = target.hit ? &target : nullptr;
  ItemStack& held = p.held();
  const ItemDef* def = held.empty() ? nullptr : R.item(held.id);
  Entity* te = targetEnt ? lv.entity(targetEnt) : nullptr;
  // an empty hand on what a crafting table makes, hovering over it (sim/worktable.h): taken, whatever's behind it
  if (!fromOff && !repeat && held.empty() && !te && !p.sneaking) {
    const vec3 eye(p.pos.x, p.pos.y + p.eye, p.pos.z), dir = lookVector(p.yaw, p.pitch);
    const float maxT = hit ? glm::distance(eye, hit->point) + 0.05f : 5.f;
    ivec3 tab;
    if (worktableResultAlong(w, eye, dir, maxT, p.yaw, tab) && worktableCraft(lv, p, w, tab)) { swingArm(); return; }
    // an offer floating over a hands-on enchanting table, aimed at: enchanted with it (sim/ench_work.h; no screen)
    int card = -1;
    if (handsStations && enchCardAlong(w, eye, dir, maxT, tab, card)) {
      const std::string why = enchWorkApply(lv, p, w, tab, card);
      if (!why.empty()) toastMsg(why); else swingArm();
      return;
    }
  }
  // an attachment aimed at (a lever beside a ladder, a trapdoor behind a chest): it's the part that's used (sim/attach_play.h)
  if (!fromOff && !repeat && hit && hit->part >= 0 && !te && !(p.sneaking && def && !def->block.empty()) && useAttachment(lv, p, w, *hit, held.empty() ? nullptr : &held)) { swingArm(); return; }
  // EventBus "itemUse" [player, item ("" = empty hand), x, y, z, face] for every use, before any default block or
  // item interaction (portals, redstone levers and buttons, minecarts, tables hook it); false = used up
  if (lv.events && (!repeat || (def && !def->block.empty()))) {
    int face = -1;
    if (hit) { ivec3 n = hit->normal; face = n.x > 0 ? 0 : n.x < 0 ? 1 : n.y > 0 ? 2 : n.y < 0 ? 3 : n.z > 0 ? 4 : n.z < 0 ? 5 : -1; }
    json a = json::array({p.name, held.empty() ? std::string() : held.id, hit ? hit->block.x : 0, hit ? hit->block.y : 0, hit ? hit->block.z : 0, face});
    if (!lv.events->emit("itemUse", a)) { swingArm(); return; }
    def = held.empty() ? nullptr : R.item(held.id);   // a handler may have changed the stack
  }
  // Hands-on Stations: a chest worked as the hands-on chest (sim/hands.h); sneak + use on a shut one opens its screen
  if (!fromOff && hit && !te && handsStations && handsChest(w, hit->block) && !(p.sneaking && !chestLidOpen(w, hit->block))) {
    if (!repeat) handsHoldAt = t;
    const vec3 eye(p.pos.x, p.pos.y + p.eye, p.pos.z);
    if (!repeat || handsChestAim(w, hit->block, eye, lookVector(p.yaw, p.pitch)).what == HandsChestAim::Tray)
      if (handsChestUse(lv, p, w, hit->block, eye, lookVector(p.yaw, p.pitch), held, repeat && t - handsHoldAt > 0.5, p.sneaking) && !repeat) swingArm();
    return;
  }
  // Hands-on Stations: a barrel worked as the chest is (sim/hands.h: its tray of nine, its layers and rim buttons)
  if (!fromOff && hit && !te && handsStations && handsBarrel(w, hit->block) && !(p.sneaking && !chestLidOpen(w, hit->block))) {
    if (!repeat) handsHoldAt = t;
    const vec3 eye(p.pos.x, p.pos.y + p.eye, p.pos.z);
    if (!repeat || (handsBarrelAim(w, hit->block, eye, lookVector(p.yaw, p.pitch)).what == HandsChestAim::Tray && !held.empty()))
      if (handsBarrelUse(lv, p, w, hit->block, eye, lookVector(p.yaw, p.pitch), held, repeat && t - handsHoldAt > 0.5, p.sneaking) && !repeat) swingArm();
    return;
  }
  // Hands-on Stations: every other store worked the same way by hand (barrels, large chests, cabinets): use opens it (the top
  // off, the doors out); open, use at a spot inside puts one of what's held there (held, the stack), strike takes; use off
  // the spots shuts it; sneak + use its screen
  if (!fromOff && hit && !te && handsStations && bhas(hit->id, BF::Container) && chestHasLid(w, hit->block) && !handsChest(w, hit->block) && !p.sneaking) {
    const ivec3 store = coffinFoot(w, hit->block);   // a coffin's head opens the foot, where its things are
    const vec3 eye(p.pos.x, p.pos.y + p.eye, p.pos.z), c = vec3(store) + vec3(0.5f);
    if (!repeat) handsHoldAt = t;
    if (!chestLidOpen(w, store)) {
      if (!repeat) { containerEntity(w, store.x, store.y, store.z); chestProgressLoot(w, p, store); if (shipHoldAt(lv, reg().block(w.getBlock(store.x, store.y, store.z)), p.realm)) shipHoldOpened(lv, p, store); chestLidFaceAway(w, store, vec3(p.pos)); setChestLidOpen(w, store, true); swingArm(); sfxAt(lv, chestShelved(w, store) ? "door_open" : "chest", c); }   // (a cabinet's or a locker's doors)
      return;
    }
    if (!repeat && handsCabinetButtonRay(w, store, eye, lookVector(p.yaw, p.pitch)) >= 0) { handsCabinetSort(lv, p, w, store); swingArm(); return; }   // (its sort button, on the door)
    const int slot = chestSlotAtRay(w, store, eye, lookVector(p.yaw, p.pitch));
    if (slot < 0) {
      if (!repeat) { setChestLidOpen(w, store, false); swingArm(); sfxAt(lv, chestShelved(w, store) ? "door_close" : "chest", c); }
      return;
    }
    if (held.empty()) { if (!repeat && chestTake(lv, p, w, store, slot, false, true)) swingArm(); return; }   // (an empty hand takes what lies there)
    if (!held.empty() && (!repeat || t - handsHoldAt > 0.5)) {
      bool put = chestPut(lv, p, w, store, slot, !repeat);
      // (the spot holds something else, or is full: the same kind's spot, else the first free one)
      for (int pass = 0; pass < 2 && !put && !held.empty(); pass++) {
        const std::vector<ItemStack> v = chestItems(lv, p, w, store);
        for (int k = 0; k < (int)v.size() && !put; k++) if (pass == 0 ? (!v[k].empty() && v[k].id == held.id && v[k].n < v[k].maxStack()) : v[k].empty()) put = chestPut(lv, p, w, store, k, !repeat);
      }
      if (put && !repeat) swingArm();
    }
    return;
  }
  // Hands-on Stations: a furnace, smoker or blast furnace worked where you look (sim/hands.h): fuel low, what cooks high,
  // an empty hand takes back; held, one more each moment, and after a second the whole stack. Never its screen (sneak)
  if (!fromOff && hit && !te && !p.sneaking && binfo(hit->id).furnace == "trommel") {
    if (!repeat && handsTrommelUse(lv, p, w, *hit, held)) swingArm();
    return;   // the hopper and the firebox, where it stands. No screen.
  }
  if (!fromOff && hit && !te && handsStations && !p.sneaking && bhas(hit->id, BF::Furnace) && binfo(hit->id).furnace != "trommel") {
    if (!repeat) handsHoldAt = t;
    if (handsFurnaceUse(lv, p, w, *hit, held, repeat && t - handsHoldAt > 1.0) && !repeat) swingArm();
    return;
  }
  // Hands-on Stations: the brewing stand as the hands-on still (sim/hands.h); held, the powder goes in by the stack
  if (!fromOff && hit && !te && handsStations && !p.sneaking && R.block(hit->id).key == "brewing_stand") {
    if (!repeat) handsHoldAt = t;
    if (!repeat || t - handsHoldAt > 1.0) if (handsBrewUse(lv, p, w, *hit, held, repeat) && !repeat) swingArm();
    return;
  }
  // Hands-on Stations: the jukebox (sim/hands.h): the record on its platter, its needle arm to play
  if (!fromOff && !repeat && hit && !te && handsStations && !p.sneaking && R.block(hit->id).has("jukebox")) {
    if (handsJukeboxUse(lv, p, w, *hit, held)) swingArm();
    return;
  }
  // Hands-on Stations: the enchanting table: the item over it, lapis on it; an empty hand takes the item back, then the
  // lapis (its offers float over it while something's there: render/station_cards.cpp)
  if (!fromOff && !repeat && hit && !te && handsStations && !p.sneaking && R.block(hit->id).key == "enchanting_table") {
    if (!held.empty()) { if (enchWorkPut(lv, p, w, hit->block, held)) swingArm(); return; }
    // an empty hand on the table: what's over it back, then the lapis (the offers float over it: aimed at, above)
    if (enchWorkTake(lv, p, w, hit->block, enchWorkItems(w, hit->block)[0].empty() ? 1 : 0)) swingArm();
    return;
  }
  // Hands-on Stations: the grindstone (sim/hands.h): what's held is held to the wheel while use is held
  if (!fromOff && hit && !te && handsStations && !p.sneaking && R.block(hit->id).str("station") == "grindstone") {
    if (handsGrind(lv, p, w, hit->block, held, t, grind)) {
      // your arms hold the piece to the wheel (render/char_layer.cpp: the station reach, seen from your eyes too)
      const vec3 eye(p.pos.x, p.pos.y + p.eye, p.pos.z), top = vec3(hit->block) + vec3(0.5f, 0.86f, 0.5f);
      vec3 toMe = eye - top; toMe.y = 0; toMe = glm::length(toMe) > 1e-3f ? glm::normalize(toMe) : vec3(0, 0, 1);
      p.stationKind = 6; p.workAt = top + toMe * 0.22f; grindPose = true;
    }
    return;
  }
  // Hands-on Stations: the anvil worked where it stands (sim/hands.h): what's held laid on it, a hammer strikes it (an empty
  // anvil and a hammer: the immersive smithing's own anvil work, below)
  if (!fromOff && !repeat && hit && !te && handsStations && !p.sneaking && R.block(hit->id).str("station") == "anvil") {
    if (isStrikingHammer(held)) { if (handsAnvilStrike(lv, p, w, hit->block, t)) { swingArm(); return; } }
    else { if (handsAnvilUse(lv, p, w, *hit, held)) swingArm(); return; }
  }
  // Hands-on Stations: the station takes the use before what's held does (armour laid on the smithing table, not worn)
  if (!fromOff && !repeat && hit && !te && handsStations && !p.sneaking && R.block(hit->id).has("station") && pairWorkType(R.block(hit->id).str("station"))) {
    if (R.block(hit->id).str("station") == "cartography") { if (handsCartographyUse(lv, p, w, *hit, held)) swingArm(); return; }   // (the hands-on desk: sim/hands.h)
    useBlockAt(*hit, held.empty() ? nullptr : &held, def);
    return;
  }
  // quenching (sim/heat.h): something hot used on water (a source, a cauldron) or held in it is cooled at once
  if (!fromOff && !repeat && !held.empty() && itemHeat(held) > 100) {
    bool water = p.inWater || p.contacts.water;
    if (hit) { const ivec3 n = hit->block + hit->normal; water = water || reg().tLiquid[w.getBlock(n.x, n.y, n.z)] == 1 || reg().tLiquid[hit->id] == 1 || (reg().block(hit->id).has("cauldron") && (w.getMeta(hit->block.x, hit->block.y, hit->block.z) & 3) && !(w.getMeta(hit->block.x, hit->block.y, hit->block.z) & 4)); }
    if (water && quench(held)) {
      const vec3 at = hit ? vec3(hit->block) + vec3(0.5f, 1, 0.5f) : p.pos + vec3(0, 1, 0);
      lv.fx->sound("fizz", at, 16); lv.fx->particles("campfire_smoke", at, 10, {{"spread", 0.3}, {"vel", {0, 1.4, 0}}, {"life", 1.2}, {"size", 0.14}, {"rise", true}});
      swingArm(); return;
    }
  }
  // scraping a soaked hide (in the other hand) with a knife (sim/barrel.h)
  if (!fromOff && !repeat && def && def->has("knife") && p.offhand[0].id == "soaked_hide" && scrapeHide(p.offhand[0], held)) { swingArm(); return; }
  // the prospector's pick (sim/prospect.h): tapped on rock, what ore is near
  if (!fromOff && !repeat && hit && def && def->has("propick")) { toastMsg(prospect(w, hit->block.x, hit->block.y, hit->block.z)); wearHeld(lv, p, 1); swingArm(); return; }
  // smithing (sim/anvil.h): use an anvil with a hammer in hand (the hot piece in the other) opens the anvil's work; a hammer
  // used on the top of raw stone makes a stone anvil there
  if (!fromOff && !repeat && hit && def && def->has("hammer") && immersive(lv)) {   // (immersive worlds: a classic anvil repairs as ever)
    const ivec3 b = hit->block;
    const int tier = anvilTierOfBlock(reg().block(hit->id).key);
    if (tier >= 0) { openScreen(lv, p, "anvil_smith", {{"pos", {b.x, b.y, b.z}}, {"tier", tier}}); swingArm(); return; }
    static const std::unordered_set<std::string> RAW = {"stone", "granite", "diorite", "andesite", "basalt", "deepslate", "limestone", "marble", "tuff", "blackstone"};
    if (hit->normal.y == 1 && RAW.count(reg().block(hit->id).key) && reg().blockId("stone_anvil")) {
      w.setBlock(b.x, b.y, b.z, reg().blockId("stone_anvil")); wearHeld(lv, p, 1); swingArm(); sfxMaterial(lv, "stone", "hit", vec3(b) + vec3(0.5f));
      toastMsg("A stone anvil: use it with your hammer, hot metal in your other hand");
      return;
    }
  }
  // the forge (sim/forge.h): sneak + use charcoal into a stone-ringed pit makes one; on it charcoal feeds it, metal and
  // vessels go in to heat, an empty hand takes the last one out
  // what a station hands back goes in the bag, or at your feet when the bag is full (never lost)
  auto takeOut = [&](ItemStack s) { if (int left = giveItem(lv, p, s); left > 0) { s.n = left; dropItem(lv, p.realm, s, p.pos + vec3(0, 1, 0), true, (const vec3*)nullptr); } };
  if (!fromOff && !repeat && hit) {
    const ivec3 b = hit->block;
    if (reg().block(hit->id).key == "sluice" && held.empty()) { ItemStack f = sluiceTake(w, b.x, b.y, b.z); if (!f.empty()) { takeOut(f); swingArm(); } return; }   // sim/panning.h
    if (reg().block(hit->id).key == "sealed_barrel") {   // sim/barrel.h: water by the bucket, things in, sneak seals
      if (p.sneaking) { if (!barrelSeal(lv, w, b.x, b.y, b.z, true)) barrelSeal(lv, w, b.x, b.y, b.z, false); swingArm(); toastMsg(barrelLiquid(w, b.x, b.y, b.z).empty() ? "Empty" : "Holding " + barrelLiquid(w, b.x, b.y, b.z)); return; }
      if (!held.empty() && (held.id == "water_bucket" || held.id == "bucket")) { if (barrelPour(w, b.x, b.y, b.z, held)) swingArm(); return; }
      if (!held.empty()) { if (barrelPut(w, b.x, b.y, b.z, held)) swingArm(); else toastMsg("It's sealed, or full"); return; }
      ItemStack s = barrelTake(w, b.x, b.y, b.z); if (!s.empty()) { takeOut(s); swingArm(); }
      return;
    }
    if (reg().block(hit->id).key == "bloomery") {   // sim/bloomery.h: iron ore and charcoal in; an empty hand takes a bloom
      std::string why;
      if (!held.empty()) { if (bloomeryLoad(w, b.x, b.y, b.z, held, &why)) swingArm(); else if (!why.empty()) toastMsg(why); return; }
      ItemStack bl = bloomeryTake(w, b.x, b.y, b.z);
      if (!bl.empty()) { takeOut(bl); swingArm(); } else toastMsg("Iron ore and as much charcoal; light it with a firestarter");
      return;
    }
    if (reg().block(hit->id).key == "bellows" && held.empty() && bellowsPump(w, b.x, b.y, b.z)) {   // pumped by hand
      swingArm(); sfxMaterial(lv, "wool", "step", vec3(b) + vec3(0.5f));
      return;
    }
    if (reg().block(hit->id).key == "forge") {
      if (!held.empty() && held.id == "charcoal") { if (!forgeAddFuel(w, b.x, b.y, b.z, held)) toastMsg("The forge is full of charcoal"); else swingArm(); return; }
      if (!held.empty() && heatable(held.id)) { if (!forgePut(w, b.x, b.y, b.z, held)) toastMsg("There's no more room in the forge"); else swingArm(); return; }
      if (held.empty()) { ItemStack s = forgeTake(w, b.x, b.y, b.z); if (!s.empty()) { takeOut(s); swingArm(); } return; }
    }
    if (immersive(lv) && p.sneaking && hit->normal.y == 1 && !held.empty() && held.id == "charcoal" && forgeBuild(w, b.x, b.y + 1, b.z, held)) { swingArm(); sfxMaterial(lv, "stone", "place", vec3(b) + vec3(0.5f, 1.1f, 0.5f)); return; }
  }
  // the pit kiln (sim/pit_kiln.h): sneak + use with unfired pottery on the ground sets it down; on a kiln straw, then logs,
  // go on; an empty hand takes a piece back
  if (!fromOff && !repeat && hit) {
    const ivec3 b = hit->block;
    if (hit->id && reg().block(hit->id).has("kiln")) {
      std::string why;
      if (!held.empty() && isUnfired(held.id) && p.sneaking) { if (kilnPlace(w, b.x, b.y, b.z, std::max(0, targetQuarter()), held)) swingArm(); return; }
      if (!held.empty() && (held.id == "straw" || reg().itemMatches(held.id, "#log"))) {
        if (kilnAdd(w, b.x, b.y, b.z, held, &why)) { swingArm(); sfxMaterial(lv, held.id == "straw" ? "grass" : "wood", "place", vec3(b) + vec3(0.5f)); }
        else if (!why.empty()) toastMsg(why);
        return;
      }
      if (held.empty()) { ItemStack s = kilnTake(w, b.x, b.y, b.z, targetQuarter()); if (!s.empty()) { takeOut(s); swingArm(); } return; }
    }
    if (p.sneaking && hit->normal.y == 1 && !held.empty() && isUnfired(held.id)) {
      if (kilnPlace(w, b.x, b.y + 1, b.z, std::max(0, targetQuarter()), held)) { swingArm(); sfxMaterial(lv, "gravel", "place", vec3(b) + vec3(0.5f, 1.1f, 0.5f)); }
      return;
    }
  }
  // ingot and log piles (sim/piles.h): sneak + use with an ingot or a log on the ground sets one down, on a pile adds one;
  // use on a pile takes one back
  if (!fromOff && !repeat && hit) {
    const PileKind pk = pileKindOfBlock(hit->id);
    const ivec3 b = hit->block;
    std::string why;
    if (pk != PileKind::None) {
      const char* mat = pk == PileKind::Ingots ? "metal" : "wood";
      if (p.sneaking && !held.empty() && pileKindOfItem(held.id) == pk) {
        if (pileAdd(w, b.x, b.y, b.z, held, &why)) { swingArm(); sfxMaterial(lv, mat, "place", vec3(b) + vec3(0.5f)); }
        else if (!why.empty()) toastMsg(why);
        return;
      }
      ItemStack one = pileTake(w, b.x, b.y, b.z);
      if (!one.empty() && giveItem(lv, p, one) > 0) {   // no room: back on the pile
        if (w.getBlock(b.x, b.y, b.z) == AIR) pilePlace(w, b.x, b.y, b.z, one); else pileAdd(w, b.x, b.y, b.z, one);
        toastMsg("No room to pick that up", "warn");
      }
      swingArm();
      return;
    }
    // ingot piles in every world; log piles in an immersive one (a classic world places a log as ever)
    if (p.sneaking && hit->normal.y == 1 && !held.empty() && (pileKindOfItem(held.id) == PileKind::Ingots || (immersive(lv) && pileKindOfItem(held.id) != PileKind::None))) {
      const bool ingots = pileKindOfItem(held.id) == PileKind::Ingots;
      if (pilePlace(w, b.x, b.y + 1, b.z, held, &why)) { swingArm(); sfxMaterial(lv, ingots ? "metal" : "wood", "place", vec3(b) + vec3(0.5f, 1.1f, 0.5f)); return; }
      if (ingots) { if (!why.empty()) toastMsg(why); return; }   // (a log that can't make a pile is placed as a block below)
    }
  }
  // furnish.js: crouched, a block in hand goes against a chest, door, table... instead of opening it
  if (!fromOff && !repeat && p.sneaking && hit && def && !def->block.empty() && R.blockId(def->block) && !def->has("backpack") && !te) {
    if (interactable(hit->id) && !R.block(hit->id).has("pile")) { placeBlock(*hit, *def, held); return; }
  }
  // crouched, any item that isn't a block is set down on top of what you look at: the ground, a furnace, a table, a chest
  // -- before the item's own use or the block's. Items whose crouched use is aimed at the block keep it.
  // (aimed at a side, it's set down on the floor in front of that side, when there's floor there)
  RayHit downHit = hit ? *hit : RayHit();
  if (hit && hit->normal.y == 0) {
    const ivec3 c = hit->block + hit->normal, under = c - ivec3(0, 1, 0);
    const BlockId cc = w.getBlock(c.x, c.y, c.z), ub = w.getBlock(under.x, under.y, under.z);
    if ((cc == AIR || (R.tReplaceable[cc] && !R.tLiquid[cc])) && R.tSolid[ub]) { downHit.block = under; downHit.id = ub; downHit.normal = ivec3(0, 1, 0); }
  }
  // sneak + use with a long thing on a wall's side: it leans there
  if (!fromOff && !repeat && p.sneaking && hit && hit->normal.y == 0 && def && def->block.empty() && !te && leanDown(*hit, held)) return;
  if (!fromOff && !repeat && p.sneaking && hit && downHit.normal.y == 1 && def && def->block.empty() && !te && !R.block(downHit.id).has("pile")
      && !isCampfire(downHit.id) && !R.block(downHit.id).has("table") && !R.block(downHit.id).has("trough")) {   // (food on a campfire cooks; a crafting table's top is its grid)
    // tools (tilling, stripping, carving...) and items whose crouched use is their own keep it; a tool with nothing to act on is
    // still set down further on, as ever
    bool aimed = false;
    if (def->hasTool) for (const char* t : {"hoe", "axe", "shovel", "shears", "igniter"}) if (def->tool.type == t) aimed = true;   // (tilling, stripping, paths; a chisel is set down like any other item)
    if (def->has("hammer") && immersive(lv)) aimed = true;   // (a stone anvil, smithing)
    for (const char* k : {"bucket", "igniter", "plants", "bonemeal", "summon", "summonWand", "paintbrush", "cart", "boat", "disc", "backpack", "bottle", "quiver", "lead", "enderEye"}) if (def->has(k)) aimed = true;
    if (held.id == "glass_bottle" || held.id == "ender_eye" || held.id == "lead" || held.id == "quiver" || held.id == "golden_quiver") aimed = true;
    if (!aimed && held.id != "firestarter" && putDown(downHit, held)) return;
  }
  if (!fromOff && !repeat && te) for (auto& h : hooks().useEntity) if (h(*this, *te, held.empty() ? nullptr : &held, def)) { usedOnEntity = true; return; }
  // Carrying: sneak + use with an empty hand picks up containers, stations and animals
  if (!fromOff && !repeat && p.sneaking && held.empty()) {
    if (te && te->hp > 0 && liftInArms(*this, *te)) return;   // a creature (sim/mob_carry.h)
    if (hit && bhas(hit->id, BF::Carry)) { pickUpBlock(hit->block.x, hit->block.y, hit->block.z); return; }
  }
  // (a shield in the main hand is carried, not used on things: the hand is free for them, taking, crafting, opening)
  const bool shieldHand = !held.empty() && def && (held.id == "shield" || def->has("shield"));
  ItemStack* const heldIn = held.empty() || shieldHand ? nullptr : &held;
  const ItemDef* const defIn = shieldHand ? nullptr : def;
  if (hit && repeat && !fromOff && R.block(hit->id).has("sieve") && useBlockAt(*hit, heldIn, defIn)) return;   // hold use to keep sifting
  if (hit && !repeat && !fromOff) {
    const BlockDef& b = R.block(hit->id);
    if (b.has("pile") && !fromOff && !repeat && metalworkPourOnGround(lv, p, w, hit->block.x, hit->block.y, hit->block.z)) { swingArm(); return; }   // a molten vessel into molds set down there (sim/metalwork.h)
    if (b.has("pile")) { usePile(*hit, heldIn); return; }
    if (b.has("placedBackpack")) {
      if (p.sneaking && held.empty()) {
        json* e = w.blockEntity(hit->block.x, hit->block.y, hit->block.z);
        ItemStack st = e && e->contains("stack") ? ItemStack::fromJson((*e)["stack"]) : ItemStack("leather_backpack", 1);
        if (p.held().empty()) p.held() = st; else if (p.give(st) > 0) { toastMsg("No room for the backpack", "warn"); return; }
        w.setBlock(hit->block.x, hit->block.y, hit->block.z, AIR);
        sfxMaterial(lv, "wool", "break", vec3(hit->block)); swingArm();
        return;
      }
      openScreen(lv, p, "container", {{"pos", {hit->block.x, hit->block.y, hit->block.z}}}); return;
    }
    bool sneakPlace = p.sneaking && def && (!def->block.empty() || def->has("backpack"));
    if (!sneakPlace) {
      bool uba = useBlockAt(*hit, heldIn, defIn);
      if (uba) return;
      json pos = {hit->block.x, hit->block.y, hit->block.z};
      if (bhas(hit->id, BF::Container) && chestLids && chestHasLid(w, hit->block)) {   // lids left open (sim/chest_work.h): the lid first
        const ivec3 store = coffinFoot(w, hit->block);
        if (!chestLidOpen(w, store)) {
          containerEntity(w, store.x, store.y, store.z); chestProgressLoot(w, p, store);
          chestLidFaceAway(w, store, vec3(p.pos)); setChestLidOpen(w, store, true); swingArm(); sfxAt(lv, "chest", vec3(store) + vec3(0.5f));
          return;
        }
        if (chestLidClicked(w, store, hit->normal, hit->point)) { setChestLidOpen(w, store, false); swingArm(); sfxAt(lv, "chest", vec3(store) + vec3(0.5f)); return; }
      }
      if (bhas(hit->id, BF::Container)) {
        const ivec3 boxAt = coffinFoot(w, hit->block);   // a coffin's head opens the foot
        if (b.key == "oak_coffin") setChestLidOpen(w, boxAt, true);   // the lid lifts with the screen; fallen remains stay a screen only
        pos = {boxAt.x, boxAt.y, boxAt.z};
        swingArm(); sfxAt(lv, b.has("remains") ? "bone" : "chest", vec3(boxAt) + vec3(0.5f)); containerEntity(w, boxAt.x, boxAt.y, boxAt.z); chestProgressLoot(w, p, boxAt);
        if (shipHoldAt(lv, b, p.realm)) shipHoldOpened(lv, p, boxAt);   // (the ship's hold: its page given; the screen is the whole hold, ui/ui_main.cpp)
        if (b.has("remains")) fallenOpened(lv, p, w, boxAt.x, boxAt.y, boxAt.z);   // (sim/fallen.h: now and then a trap)
        openScreen(lv, p, "container", {{"pos", pos}}); return;
      }
      if (b.has("table") && !b.has("fabricator") && worktableUse(lv, p, w, *hit, held)) { swingArm(); return; }   // sim/worktable.h: the top worked in the world
      if (b.has("trough") && troughUse(lv, p, w, *hit, held)) { swingArm(); return; }   // sim/trough.h: food in, or back out
      if (b.has("fabricator")) {   // the ship's fabricator (sim/ship.cpp): dark till the power couplings are mended
        if (p.realm == REALM_SHIP && w.shipLevel < 1) { toastMsg("The fabricator's screen is blank: it needs full power (mend the power couplings)"); return; }
        if (fabState(lv, w, hit->block).ready) { swingArm(); fabTakeOrSend(lv, p, hit->block); return; }   // the part printed, taken off its bed by hand (sim/fabricator.h)
        swingArm(); openScreen(lv, p, "fabricator", {{"pos", pos}}); return;   // its holo taken where it stands (ui/world_screens.h); the old table screen with the screens off
      }
      if (b.has("table")) { swingArm(); openScreen(lv, p, "table", {{"pos", pos}}); return; }   // (where: the crafting table scene leans over it, ui/cinematic_table.cpp)
      if (bhas(hit->id, BF::Furnace)) {
        if (binfo(hit->id).furnace != "trommel") { swingArm(); containerEntity(w, hit->block.x, hit->block.y, hit->block.z); openScreen(lv, p, "furnace", {{"pos", pos}, {"kind", binfo(hit->id).furnace}}); }
        return;   // the trommel is worked at its hopper and its firebox
      }
      if (b.has("harvest")) {
        swingArm(); sfxMaterial(lv, "grass", "dig", vec3(hit->block));
        dropItem(lv, p.realm, ItemStack(b.str("harvest"), 2 + (rnd() < 0.5 ? 1 : 0)), vec3(hit->block) + vec3(0.5f, 0.6f, 0.5f), true, 0.f);
        w.setBlock(hit->block.x, hit->block.y, hit->block.z, KB().berry_bush_empty);
        return;
      }
    }
  }
  // a block in hand with nothing to put it on: drink or eat what's in the other hand (itemfix.js)
  const ItemDef* offDef = p.offhand[0].empty() ? nullptr : R.item(p.offhand[0].id);
  auto consumable = [](const ItemDef* d) { return d && (d->has("food") || d->has("drink") || d->has("potion")) && d->block.empty(); };
  if (!repeat && !fromOff && def && !def->block.empty() && !hit && !te && consumable(offDef)) { useOffhand(repeat, in); return; }
  // nothing useful in the main hand: the off hand acts (a torch while holding a pickaxe)
  if ((held.empty() || (def && !itemHasUse(*def))) && !p.offhand[0].empty() && !fromOff) { useOffhand(repeat, in); return; }
  if (held.empty() || !def) return;
  if (!fromOff && held.id == "firestarter" && firestarterUse(lv, p, hit, repeat)) { if (!repeat) swingArm(); return; }   // hold use: sim/firestarter.h
  if (!fromOff && hit && quernUse(lv, p, *hit, repeat)) { swingArm(); return; }   // hold use: sim/quern.h
  if (!fromOff && hit && panUse(lv, p, *hit, repeat)) { if (!repeat) swingArm(); return; }   // hold use: sim/panning.h
  if (!fromOff && spindleUse(lv, p, repeat)) return;   // hold use: sim/spinning.h
  if (!fromOff && !repeat && metalworkUse(lv, p)) { swingArm(); return; }   // sim/metalwork.h: vessels and molds (on a fire the camping code sets them on it first)
  if (repeat && def->block.empty()) return;
  // knapping (sim/knapping.h), immersive worlds: use in the air with stones, flint (2 or more) or clay (5) in hand; sneak + use
  // keeps the old ways (a pebble thrown)
  if (!repeat && !fromOff && !hit && !te && !p.sneaking && immersive(lv)) if (const std::string km = knapMaterialOf(held.id); !km.empty()) {   // (classic: a pebble is thrown as ever)
    int have = 0; for (auto& s : p.inv) if (s.id == held.id) have += s.n;
    if (have >= knapNeeds(km)) { openScreen(lv, p, "knapping", {{"material", km}, {"item", held.id}}); return; }
  }
  for (auto& h : hooks().useItem) if (h(*this, held, *def, repeat)) return;
  // sneak + use with an item that isn't a block sets it down on the ground
  if (!repeat && p.sneaking && hit && hit->normal.y == 1 && def->block.empty()) {
    if (def->has("backpack")) {
      int x = hit->block.x, y = hit->block.y + 1, z = hit->block.z;
      if (!R.tReplaceable[w.getBlock(x, y, z)] || !KB().backpack_block) return;
      w.setBlock(x, y, z, KB().backpack_block);
      w.setBlockEntity(x, y, z, {{"type", "backpack"}, {"stack", held.toJson()}, {"yaw", p.yaw}});
      held.clear(); swingArm(); sfxMaterial(lv, "wool", "place", vec3(x, y, z));
      return;
    }
    if (putDown(*hit, held)) return;
  }
  // "drink: milk" was the original's hook for many usable items (fireworks, pearls, potions, snowballs...): their own
  // systems take them through "itemUse" first; only real milk refreshes you and leaves the bucket
  if (def->str("drink") == "milk" && held.id.find("milk") != std::string::npos) { p.burn = 0; p.slow = 0; p.eatId = held.id; heldBecomes(ItemStack("bucket", 1)); p.eatAnim = EAT_ANIM; sfxUi(lv, p, "eat"); toastMsg("Refreshing", "good"); return; }
  if (def->has("heartCrystal")) {
    if (repeat) return;
    if (p.heartCrystals >= 10) { toastMsg("You can't hold any more hearts"); return; }
    p.heartCrystals++; p.recalcMax(); p.heal(2);
    if (--held.n <= 0) held.clear();
    sfxUi(lv, p, "levelup"); toastMsg("One more heart \xE2\x80\x94 " + std::to_string((int)(p.maxHp / 2)) + " in all", "epic"); swingArm();
    return;
  }
  if (def->has("plants") && hit && plantItem(*def, *hit, held)) return;
  if (def->has("food")) { if (eatFood(held, *def, repeat)) return; if (def->block.empty()) return; }
  if (def->has("backpack")) { openScreen(lv, p, "container", {{"held", true}}); return; }
  // an old book, a written book, a book and quill: held open in both hands to read (and write in) — ui/held_book.cpp
  if (def->has("lore") || held.id == "written_book" || held.id == "writable_book") { if (repeat) return; openScreen(lv, p, "book", {{"slot", p.selected}}); return; }
  if (def->has("bucket")) { if (!bucketWaterlog(*def, held)) useBucket(*def, held); return; }
  if (def->str("igniter") == "flint") { useFlint(hit, held); return; }
  if (def->has("bonemeal") && hit) { useBonemeal(*hit, held); return; }
  if (def->has("igniter")) {
    if (hit && hooks().ignitePortal && hooks().ignitePortal(w, hit->block.x, hit->block.y, hit->block.z, "ember")) { sfxUi(lv, p, "portal"); toastMsg("The portal roars open", "boss"); swingArm(); }
    else if (!repeat) toastMsg("Use the igniter on the inside of an obsidian frame (at least 2 wide, 3 tall)");
    return;
  }
  if (def->has("cape")) { std::swap(p.cape[0], held); sfxUi(lv, p, "equip"); toastMsg("Wearing " + def->name, "good"); return; }
  if (def->props.contains("armor") && def->props["armor"].is_object()) {
    int slot = clampv(def->props["armor"].value("slot", 0), 0, 3);
    std::swap(p.armor[slot], held); sfxUi(lv, p, "equip"); toastMsg("Equipped " + def->name, "good");
    return;
  }
  if (!def->block.empty() && hit) placeBlock(*hit, *def, held);
}

// Eating: half the healing at once and the rest over a few seconds, a moment between bites
// (fairplay.js); food with an effect can be eaten at full health (itemfix.js). Returns true if handled.
bool PlayerController::eatFood(ItemStack& held, const ItemDef& def, bool repeat) {
  const json& food = def.props["food"];
  bool effectFood = def.block.empty() && (food.contains("effect") || food.contains("cure"));
  if (p.hp >= p.maxHp) {
    if (!def.block.empty()) return false;   // a block you could eat: place it instead
    if (!repeat && effectFood && p.foodCd <= 0) {
      p.eatId = held.id;
      if (--held.n <= 0) held.clear();
      p.eatAnim = EAT_ANIM; sfxUi(lv, p, held.id.find("bottle") != std::string::npos || held.id.find("stew") != std::string::npos || held.id.find("soup") != std::string::npos ? "drink" : "eat");
      p.data.erase("hurtLimbT"); p.data.erase("hurtLeg"); p.data.erase("hurtArm");
      p.foodCd = FOOD_CD;
      if (lv.events) lv.events->emit("foodEffect", json::array({p.name, def.key, food.value("effect", json()), food.value("cure", json())}));
      if (def.has("bowl") || def.has("returns")) { ItemStack bw(def.str("returns", "bowl"), 1); if (held.empty()) held = bw; else giveItem(lv, p, bw); }
      return true;
    }
    const ItemStack& off = p.offhand[0];
    const ItemDef* od = off.empty() ? nullptr : reg().item(off.id);
    if (!repeat && od && itemHasUse(*od)) { PlayerInput none; useOffhand(false, none); return true; }
    if (!repeat) toastMsg("You are already at full health");
    return true;
  }
  if (p.foodCd > 0) { if (!repeat && !chewTip) { chewTip = true; toastMsg("Still chewing \xE2\x80\x94 food heals over a few seconds"); } return true; }
  float heal = food.value("heal", 0.0f), now = heal > 1 ? heal / 2 : heal;
  if (heal > 1) p.foodPool += heal - now;
  float healed = p.heal(now);
  p.data.erase("hurtLimbT"); p.data.erase("hurtLeg"); p.data.erase("hurtArm");   // eating sets a hurt limb right
  std::string icon = def.icon;
  p.eatId = held.id;
  if (--held.n <= 0) held.clear();
  p.eatAnim = EAT_ANIM; sfxUi(lv, p, "eat"); sfxUi(lv, p, "heal");
  p.foodCd = FOOD_CD;
  vec3 L = lookVector(p.yaw, p.pitch);
  burst(lv, p.pos + vec3(L.x * 0.4f, p.eye - 0.25f, L.z * 0.4f), icon, 8, 0.6f);
  char buf[32]; snprintf(buf, sizeof buf, "+%g \xE2\x99\xA5", healed / 2);
  floatText(lv, p, p.pos + vec3(L.x * 1.2f, p.eye + 0.1f, L.z * 1.2f), buf, "#ff8a8a");
  if (food.contains("effect") || food.contains("cure")) if (lv.events) lv.events->emit("foodEffect", json::array({p.name, def.key, food.value("effect", json()), food.value("cure", json())}));
  if (def.has("bowl") || def.has("returns")) { ItemStack bw(def.str("returns", "bowl"), 1); if (p.held().empty()) p.held() = bw; else giveItem(lv, p, bw); }
  return true;
}

// Middle click: find this block in the bag and put it in hand (creative: take a stack).
void PlayerController::pickBlock(const RayHit& hit) {
  const Registry& R = reg();
  const BlockDef& b = R.block(hit.id);
  std::string key = R.item(b.key) ? b.key : (!b.drop.empty() && R.item(b.drop) ? b.drop : "");
  if (b.has("unlit")) key = b.str("unlit");
  if (b.key == "lit_furnace") key = "furnace";
  if (key.empty()) return;
  for (int i = 0; i < 9; i++) if (!p.inv[i].empty() && p.inv[i].id == key) { p.selected = i; return; }
  for (int i = 0; i < INV_MAIN; i++) if (!p.inv[i].empty() && p.inv[i].id == key) { std::swap(p.inv[p.selected], p.inv[i]); sfxUi(lv, p, "click"); return; }
  if (p.creative()) {
    for (int i = 0; i < 9; i++) if (p.inv[i].empty()) { p.selected = i; break; }
    p.held() = ItemStack(key, maxStackOf(key));
  }
}

void PlayerController::dropHeld(bool all) {
  ItemStack& s = p.held();
  if (s.empty()) return;
  int n = all ? s.n : 1;
  ItemStack out = s; out.n = n;
  s.n -= n; if (s.n <= 0) s.clear();
  throwStack(out);
}
void PlayerController::throwStack(ItemStack s) {
  vec3 L = lookVector(p.yaw, p.pitch);
  vec3 vel = L * 6.f + vec3(0, 1.5f, 0);
  // (what you toss down stays where it lands: kept, not gone after five minutes as mined drops are)
  if (Entity* e = dropItem(lv, p.realm, s, p.pos + vec3(L.x * 0.4f, p.eye - 0.3f + L.y * 0.4f, L.z * 0.4f), false, 0, &vel, 1.5f)) e->data["kept"] = true;
  swingArm();
}

void PlayerController::respawn() { respawnPlayer(lv, p); mining.active = false; }

// (enchanting.h and mob_combat.h redeclare things gameplay.h has; these are all the bow needs)
float enchArrowDamageFactor(const ItemStack& bow);
int enchArrowPunch(const ItemStack& bow);
bool enchArrowFlame(const ItemStack& bow);
bool enchInfinity(const ItemStack& bow);
void igniteEntity(Entity& e, float t);
void primeTNT(Level& lv, World& w, int x, int y, int z, float fuse);   // sim/blockfx.cpp

// ---- bow and arrows (blocks2.js) ----------------------------------------------------------------
class ArrowEntity : public Entity {
public:
  ArrowEntity() { type = "arrow"; w = 0.05f; h = 0.05f; noGravity = true; }
  void aim() { float s = std::hypot(vel.x, vel.z); if (s > 0.01f || std::fabs(vel.y) > 0.01f) { yaw = std::atan2(-vel.x, -vel.z); pitch = std::atan2(vel.y, s); } }
  void tick(Level& lv, double dtd) override {
    float dt = (float)dtd;
    World& w = lv.world(realm);
    bool stuck = data.value("stuck", false);
    if (stuck) {
      if (age > 60) { removed = true; return; }
      if (!reg().tSolid[w.getBlock(data.value("bx", 0), data.value("by", 0), data.value("bz", 0))]) { data["stuck"] = false; vel = vec3(0); return; }
      if (data.value("pickup", false)) for (Player* pl : playersIn(lv, realm)) {
        if (!pl->dead && std::fabs(pl->pos.x - pos.x) < 1.6f && std::fabs(pl->pos.z - pos.z) < 1.6f && pos.y > pl->pos.y - 1.2f && pos.y < pl->pos.y + 2.8f) {   // the player box grown by 1
          const std::string kind = data.value("item", std::string("arrow"));   // the arrow you shot comes back (golden, flaming...)
          if (pl->give(ItemStack(kind, 1)) <= 0) { removed = true; sfxUi(lv, *pl, "pop"); if (lv.events) lv.events->emit("pickup", json::array({pl->name, kind, 1})); return; }
        }
      }
      return;
    }
    if (age > 30) { removed = true; return; }
    u32 owner = data.value("owner", 0u);
    const float grav = data.value("grav", 1.0f);   // the golden arrow barely drops
    // (the flaming arrow's fire: render/fire_fx.cpp)
    for (int s = 0; s < 4; s++) {
      float h2 = dt / 4;
      vel.y -= 20 * grav * h2;
      float drag = std::max(0.f, 1 - h2 * 0.25f);
      vel *= drag;
      vec3 n = pos + vel * h2;
      if (arrowStrikeShield(lv, *this, pos, n)) return;
      const bool glanced = data.value("glanced", false);
      for (auto& e : lv.entities()) {
        if (glanced) break;   // turned aside by a Wither's hardened bones: it only falls now
        if (e->removed || e->realm != realm || e->id == owner || e->hp <= 0) continue;
        bool mob = isMob(*e), player = e->isPlayer();
        if (!mob && !(player && !(owner && lv.entity(owner) && lv.entity(owner)->isPlayer()))) continue;
        if (player && static_cast<Player*>(e.get())->dead) continue;
        if (n.x > e->pos.x - e->w - 0.1f && n.x < e->pos.x + e->w + 0.1f && n.z > e->pos.z - e->w - 0.1f && n.z < e->pos.z + e->w + 0.1f && n.y > e->pos.y && n.y < e->pos.y + e->h) {
          float speed = glm::length(vel);
          DamageSource src; src.attacker = owner; src.knock = 3 * (1 + 1.2f * data.value("punch", 0)); src.tool = "arrow"; src.type = "arrow";   // Punch (enchanting.js)
          src.knock *= data.value("knockMul", 1.f); src.pierce = data.value("pierce", 0.f);   // (the archer's talents)
          src.ench = data.value("ench", 0);
          Entity* o = owner ? lv.entity(owner) : nullptr;
          // (the bow's own level is in the arrow's speed: its damage follows it; gems: far shot, first strike, backstab)
          float pk = 1.f;
          if (o && o->isPlayer()) pk *= arrowTechniqueFactor(*static_cast<Player*>(o), *e, glm::distance(o->pos, e->pos));
          const float hp0 = e->hp;
          float dealt = damageEntity(lv, *e, std::max(1.f, std::round(data.value("damage", 3.0f) * pk * speed / 30)), src);
          if (dealt <= 0 && (e->type == "wither" || e->type == "wither_storm") && e->hp > 0) {
            // below half its strength the Wither's bones harden: the arrow glances off (it doesn't vanish into it)
            vel = vec3(-vel.x * 0.25f, 2.5f + std::fabs(vel.y) * 0.2f, -vel.z * 0.25f);
            data["glanced"] = true;
            lv.fx->particles("crit", n, 8);
            lv.fx->material("metal", "place", n);
            if (o && o->isPlayer() && !e->data.value("toldArmor", false)) {
              e->data["toldArmor"] = true;
              toast(lv, *static_cast<Player*>(o), "Its bones have hardened: arrows glance off. Strike it, or hit its skulls back!", "info");
            }
            return;
          }
          if (dealt > 0 && o && o->isPlayer() && !e->isPlayer() && !e->ghost) onPlayerHitMob(lv, *static_cast<Player*>(o), *e, "archery", dealt, hp0);   // (Archery grows with the arrows that land)
          if (dealt > 0 && o && o->isPlayer() && !e->isPlayer() && !e->ghost) talentOnHit(lv, *static_cast<Player*>(o), *e, dealt);   // (the trees: sim/talent_fx.h)
          if ((data.value("flame", false) || data.value("fire", false)) && !e->isPlayer()) igniteEntity(*e, data.value("fire", false) ? 8 : 5);
          if (dealt > 0 && o && o->isPlayer()) { char buf[16]; snprintf(buf, sizeof buf, "%g", std::round(dealt * 10) / 10); floatText(lv, *static_cast<Player*>(o), e->pos + vec3(0, e->h + 0.2f, 0), buf, "#ffffff"); }
          sfxAt(lv, "hit", e->pos);
          removed = true; return;
        }
      }
      int bx = ifloor(n.x), by = ifloor(n.y), bz = ifloor(n.z);
      BlockId id = w.getBlock(bx, by, bz);
      if (reg().tSolid[id]) {
        bool hitIt = true;
        static thread_local std::vector<PixBox> bs;
        if (hasShapeBoxes(id) && worldBoxes(w, bx, by, bz, id, SHAPE_COLLIDE, bs)) {
          hitIt = false;
          for (auto& b : bs) if (n.x >= bx + b.x0 / 16 && n.x <= bx + b.x1 / 16 && n.y >= by + b.y0 / 16 && n.y <= by + b.y1 / 16 && n.z >= bz + b.z0 / 16 && n.z <= bz + b.z1 / 16) hitIt = true;
        }
        if (hitIt) {
          if (data.value("golden", false)) { removed = true; lv.fx->particles("burst", pos, 6, {{"tile", "gold_block"}, {"speed", 1.2f}}); return; }   // a golden quiver's arrow breaks where it lands
          if (data.value("breaks", false)) { removed = true; lv.fx->particles("burst", pos, 4, {{"tile", "amethyst_block"}, {"speed", 1.f}}); sfxAt(lv, "glass_break", n); return; }   // the purple arrow shatters
          if (data.value("fire", false) || data.value("flame", false)) {   // a flaming arrow (its own, or a Flame bow's) lights what it strikes: TNT, a brazier, a candle, a campfire, else a fire where it sticks
            Entity* sh = lv.entity(data.value("owner", 0u));
            igniteAt(lv, realm, n, vel, sh && sh->isPlayer() ? static_cast<Player*>(sh) : nullptr);
          }
          aim(); data["stuck"] = true; data["bx"] = bx; data["by"] = by; data["bz"] = bz; age = 0; vel = vec3(0);
          sfxAt(lv, "arrow_hit", n);
          return;
        }
      }
      pos = n;
    }
    aim();
  }
};

void PlayerController::updateHeldTools(float dt, const PlayerInput& in) {
  const ItemStack& held = p.held();
  const ItemDef* def = held.empty() ? nullptr : reg().item(held.id);
  bool playing = !p.dead && p.carrying.is_null();
  // the spyglass: up to your eye while use is held (client/play.cpp narrows the view to a tenth, ui/hud.cpp the round glass)
  const bool scope = playing && def && def->has("spyglass") && in.use;
  if (scope && !p.scoping) sfxUi(lv, p, "click");
  p.scoping = scope;
  if (playing && def && def->has("bow")) {
    const bool golden = goldenQuiver(p);
    // the arrows: the off hand's first, then the quiver's (the worn one, then one in the bag: whatever kind it holds),
    // then the first arrows in the bag (the golden, flaming and purple arrows too)
    auto isArrow = [](const ItemStack& s) { return isArrowItem(s); };
    auto bagArrow = [&]() -> ItemStack* { for (auto& s : p.inv) if (isArrow(s)) return &s; return nullptr; };
    bool hasArrow = isArrow(p.offhand[0]) || bagArrow() || quiverArrows(p) > 0 || golden;
    if (in.use) {
      if (!hasArrow && !p.creative()) { if (in.usePressed) toastMsg("You need arrows"); bowPull = 0; }
      else { if (bowPull <= 0) sfxUi(lv, p, "bow_draw"); bowPull = std::min(1.25f, bowPull + dt * drawSpeedFactor(p)); }   // (Agility, draw-speed talents)   // a creak as you draw (bows.js)
    } else if (bowPull > 0) {
      if (bowPull > 0.12f) {
        float power = std::min(1.f, bowPull);
        bool goldShot = false;
        std::string kind = "arrow";
        const bool kept = false;
        bool fromStack = false;
        if (isArrow(p.offhand[0])) { kind = p.offhand[0].id; fromStack = true; if (!p.creative() && !kept && --p.offhand[0].n <= 0) p.offhand[0].clear(); }
        else if (std::string q = p.creative() ? std::string() : quiverTake(p); !q.empty()) {
          kind = q; fromStack = true;
          if (kept) { ItemStack back(q, 1); if (const int left = quiverStow(p, back); left > 0) { back.n = left; giveItem(lv, p, back); } }   // (back where it came from)
        }
        else if (ItemStack* b = bagArrow()) { kind = b->id; fromStack = true; if (!p.creative() && !kept && --b->n <= 0) b->clear(); }
        else goldShot = golden && !p.creative();
        const ItemDef* ad = reg().item(kind);
        const json arrowProps = ad && ad->props.contains("arrow") && ad->props["arrow"].is_object() ? ad->props["arrow"] : json::object();
        vec3 L = lookVector(p.yaw, p.pitch); float sp = (8 + power * 30) * arrowProps.value("speed", 1.0f) * arrowSpeedFactor(p) * (1 + gearBonus(p.inv[p.selected], 0.2f));   // (the bow's own level: sim/gear_level.h)
        // the trees' arrow_return: now and then the arrow taken is given back at once (not with Retrieval's, which never took it),
        // so the one loosed can't be picked up as well
        const bool tKept = !kept && !p.creative() && !goldShot && !enchInfinity(held) && rnd() < talent(p, "arrow_return");
        auto a = std::make_unique<ArrowEntity>();
        a->realm = p.realm; a->pos = p.pos + vec3(L.x * 0.4f, p.eye - 0.1f + L.y * 0.4f, L.z * 0.4f); a->vel = L * sp;
        a->data = {{"owner", p.id}, {"damage", (3 + power * 6) * enchArrowDamageFactor(held) * (goldShot ? 0.8f : 1.f) * arrowProps.value("damage", 4.0f) / 4.f * arrowDamageFactor(p)},
                   {"pickup", !tKept && !p.creative() && !enchInfinity(held) && !goldShot && !(kept && fromStack) && !arrowProps.value("breaks", false)}, {"item", kind}};
        if (arrowProps.value("gravity", 1.0f) != 1.0f) a->data["grav"] = arrowProps.value("gravity", 1.0f);
        if (arrowProps.value("fire", false)) a->data["fire"] = true;
        if (arrowProps.value("breaks", false)) a->data["breaks"] = true;
        if (goldShot) a->data["golden"] = true;
        if (const float pc = armorPierce(p); pc > 0) a->data["pierce"] = pc;          // (talents: sim/balance.h)
        if (const float kb = knockbackFactor(p); kb != 1) a->data["knockMul"] = kb;
        if (int pu = enchArrowPunch(held)) a->data["punch"] = pu;
        if (enchArrowFlame(held)) a->data["flame"] = true;
        {   // the bow's enchantment levels, all told (a Wither Storm feels only an enchanted bow's arrows)
          int lv_ = 0;
          for (const char* k : {"en", "ench"}) if (auto it = held.tag.find(k); it != held.tag.end() && it->is_object()) for (auto& [n, v] : it->items()) lv_ += v.is_number() ? v.get<int>() : 1;
          if (lv_) a->data["ench"] = lv_;
        }
        a->aim();
        if (rnd() < talent(p, "multishot")) {   // the trees' multishot: a second arrow alongside, a little off the line (it can't be picked up)
          auto b = std::make_unique<ArrowEntity>();
          b->realm = a->realm; b->data = a->data; b->data["pickup"] = false;
          const float off = (rnd() < 0.5 ? -1.f : 1.f) * bal::MULTISHOT_SPREAD, cs = std::cos(off), sn = std::sin(off);
          b->vel = vec3(a->vel.x * cs - a->vel.z * sn, a->vel.y, a->vel.x * sn + a->vel.z * cs);
          b->pos = a->pos; b->aim();
          lv.spawn(std::move(b));
        }
        lv.spawn(std::move(a));
        if (tKept) p.give(ItemStack(kind, 1));
        else if (enchInfinity(held) && !p.creative()) p.give(ItemStack(kind, 1));   // Infinity: the arrow isn't used up
        sfxUi(lv, p, "bow");
        wearHeld(lv, p, 1);
      }
      bowPull = 0;
    }
  } else bowPull = 0;
}

// ---- cracks that mend --------------------------------------------------------------------------
struct DamageMark { int x, y, z; BlockId id; float p; double t; };
struct DamageMap { std::map<std::tuple<int, int, int>, DamageMark> m; double prevT = -1; };
static DamageMap& dmgOf(Level& lv) { return levelSlot<DamageMap>(lv, "cracks"); }
void rememberDamage(Level& lv, const Mining& m) {
  if (!(m.progress > 0) || m.progress >= 1 || !std::isfinite(m.time)) return;
  dmgOf(lv).m[{m.x, m.y, m.z}] = {m.x, m.y, m.z, m.id, m.progress, gameClock(lv)};
}
float damageFor(Level& lv, int x, int y, int z, BlockId id) {
  auto& mp = dmgOf(lv).m;
  auto it = mp.find({x, y, z});
  if (it == mp.end() || it->second.id != id) return 0;
  float pr = it->second.p; mp.erase(it); return pr;
}
void forgetDamage(Level& lv, int x, int y, int z) { dmgOf(lv).m.erase({x, y, z}); }
std::vector<Crack> damageCracks(Level& lv, World& w, vec3 cam, const Mining* cur) {
  DamageMap& D = dmgOf(lv);
  auto& mp = D.m;
  double now = gameClock(lv), dt = D.prevT < 0 ? 0 : now - D.prevT; D.prevT = now;
  std::vector<Crack> out;
  for (auto it = mp.begin(); it != mp.end();) {
    DamageMark& d = it->second;
    if (w.getBlock(d.x, d.y, d.z) != d.id) { it = mp.erase(it); continue; }
    if (now - d.t > 2.5) d.p -= (float)(dt * 0.12);
    if (d.p <= 0) { it = mp.erase(it); continue; }
    if (std::fabs(d.x - cam.x) <= 48 && std::fabs(d.z - cam.z) <= 48) out.push_back({d.x, d.y, d.z, std::min(9, (int)std::floor(d.p * 10))});
    ++it;
  }
  if (cur && cur->active && cur->progress > 0) out.push_back({cur->x, cur->y, cur->z, std::min(9, (int)std::floor(cur->progress * 10))});
  // the others digging (their game's progress, sent: net/): their cracks too
  for (auto& e : lv.entities()) {
    if (e->removed || !e->ghost || !e->isPlayer() || e->realm != w.realm) continue;
    const Player& o = *static_cast<const Player*>(e.get());
    if (o.mineP <= 0 || o.dead) continue;
    const ivec3 b = o.mineAt;
    if (std::fabs(b.x - cam.x) > 48 || std::fabs(b.z - cam.z) > 48 || w.getBlock(b.x, b.y, b.z) == AIR) continue;
    const int stage = std::min(9, (int)std::floor(o.mineP * 10));
    bool dup = false;
    for (auto& c : out) if (c.x == b.x && c.y == b.y && c.z == b.z) { c.stage = std::max(c.stage, stage); dup = true; }
    if (!dup) out.push_back({b.x, b.y, b.z, stage});
  }
  return out;
}

void PlayerController::weClick(int which) {
  if (!target.hit) return;
  weSetCorner(lv, p, which, target.block);
  toast(lv, p, "Corner " + std::to_string(which) + ": " + std::to_string(target.block.x) + " " + std::to_string(target.block.y) + " " + std::to_string(target.block.z) + weSizeText(lv, p), "ok");
  swingArm(); sfxUi(lv, p, "click");
}

void registerArrowEntity() { registerEntityFactory("arrow", [](const std::string&) { return std::unique_ptr<Entity>(new ArrowEntity()); }); }

} // namespace dq
