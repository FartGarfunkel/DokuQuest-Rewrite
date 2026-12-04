// sim/player.cpp — port of game/player.js (Player.move, climbStep, health, XP, save) and
// game/movement.js (ledge shimmy, coyote time, jump buffering).
#include "sim/player.h"
#include "sim/jetpack.h"
#include "sim/gear_stats.h"
#include "sim/tech.h"
#include "sim/land_physics.h"
#include "sim/rope_swing.h"
#include "world/land.h"
#include "sim/balance.h"
#include "sim/attack_moves.h"
#include "sim/inventory.h"
#include "sim/blockinfo.h"
#include "world/shapes.h"


namespace dq {

Player::Player() {
  type = "player"; w = PLAYER_W; h = PLAYER_H; hp = maxHp = 20;
  inv.resize(INV_MAIN); armor.resize(INV_ARMOR); offhand.resize(INV_OFFHAND);
  back.resize(1); shield.resize(1); hook.resize(1); charm.resize(1); cape.resize(1); quiver.resize(1); ender.resize(INV_ENDER); suit.resize(3); clothes.resize(10); tech.resize(6);   // (tech: three active slots, three pack sockets: sim/jetpack.h)
  stats = {{"blocksMined", 0}, {"mobsKilled", 0}, {"bossesKilled", 0}, {"deaths", 0}};
}

float armSwingRate(const std::string& id, bool digging) {
  auto has = [&](const char* w) { return id.find(w) != std::string::npos; };
  float r = 3.6f;
  if ((has("_axe") && !has("pickaxe")) || has("battleaxe") || has("mace") || has("hammer") || has("halberd") || has("trident")) r = 2.9f;
  else if (has("dagger") || has("knife")) r = 4.4f;
  return digging ? std::max(r, 3.6f) : r;
}

float Player::heal(float n) { float before = hp; hp = std::min(maxHp, hp + n); return hp - before; }
void Player::recalcMax() {
  float m = maxHealthOf(*this);   // (ten hearts, the crystals, the charm, gems: sim/gear_stats.h)
  m = std::max(4.f, m - 2.f * std::min(5, (int)(dose / 30)));   // (radiation taken in: a heart off for every 30, five at most: sim/suit.h)
  if (m != maxHp) { maxHp = m; if (hp > m) hp = m; }
}
int Player::addXP(int n) {
  xp += n;
  int ups = 0;
  while (xp >= xpForLevel(level)) { xp -= xpForLevel(level); level++; ups++; }
  return ups;
}

// ---- ledges -----------------------------------------------------------------------------------
// The top of the ledge in cell (x, cy, z): the top of that block's own collision boxes.
static float blockTopAt(const World& w, int x, int y, int z, BlockId id) {
  if (!hasShapeBoxes(id)) return 1;
  static thread_local std::vector<PixBox> bs;
  if (!worldBoxes(w, x, y, z, id, SHAPE_COLLIDE, bs)) return 1;
  float m = 0; for (auto& b : bs) m = std::max(m, b.y1 / 16.f);
  return m;
}
// (a Smooth world's land has no boxes: sim/land_physics.h. Room for the body is asked of the blocks and of the land)
static bool noRoomToStand(const World& w, const Player& p) {
  return collides(w, p.pos.x - p.w, p.pos.y, p.pos.z - p.w, p.pos.x + p.w, p.pos.y + PLAYER_H, p.pos.z + p.w) || !landHeadroom(w, p.pos.x, p.pos.y, p.pos.z, PLAYER_H);
}
bool ledgeSurface(const World& w, int x, int cy, int z, float& surf) {
  if (w.smooth && landInside(w.getDens(x, cy, z))) {
    // a land cell: its ledge is the land's own top over its middle (none if the land goes on up over it)
    const float t = landSurfaceBelow(w, x + 0.5f, cy + 1.5f, z + 0.5f, 1.5f);
    if (!(t > cy + 0.25f)) return false;
    surf = t;
    return true;
  }
  BlockId id = w.getBlockPhys(x, cy, z);
  if (!reg().tSolid[id] || bhas(id, BF::Scaffold)) return false;
  // (a ship's invisible hull and glass cells: the hull drawn over them has no ledge to pull up on. Cut back to it
  //  (sim/ship_collide.h), a wall's cell keeps a sliver of a top, and pulled up over it you came out through the glass)
  static const BlockId hullCell = reg().blockId("sk_hull_cell"), glassCell = reg().blockId("sk_glass_cell"), canopyCell = reg().blockId("sk_canopy");
  if (id && (id == hullCell || id == glassCell || id == canopyCell)) return false;
  float h = blockTopAt(w, x, cy, z, id);
  if (h < 0.75f) return false;
  float s = cy + h;
  if (h <= 1 + 1e-6f) {
    BlockId up = w.getBlockPhys(x, cy + 1, z);
    if (reg().tSolid[up] && !bhas(up, BF::Scaffold)) { float hu = blockTopAt(w, x, cy + 1, z, up); if (hu > 0 && hu <= 0.5f) s = cy + 1 + hu; }
  }
  surf = s;
  return true;
}
bool ledgeRoom(const World& w, int bx, int bz, float s, float halfW) {
  double r = halfW - 0.01;
  return !collides(w, bx + 0.5 - r, s + 0.02, bz + 0.5 - r, bx + 0.5 + r, s + PLAYER_H, bz + 0.5 + r) && !landBodyHit(w, bx + 0.5, s + 0.02, bz + 0.5, r, PLAYER_H, 0.35);
}

// ---- movement -----------------------------------------------------------------------------------
MoveInfo Player::climbStep(const World& wd, float dt) {
  LedgeClimb& C = *climb;
  const float D = 0.55f;
  C.t += dt;
  float k = std::min(1.f, C.t / D), up = std::min(1.f, k / 0.6f), over = std::max(0.f, (k - 0.55f) / 0.45f);
  auto e = [](float v) { return v * v * (3 - 2 * v); };
  pos.y = C.from.y + (C.up - C.from.y) * e(up);
  pos.x = C.from.x + (C.to.x - C.from.x) * e(over);
  pos.z = C.from.z + (C.to.z - C.from.z) * e(over);
  vel = vec3(0); hasFallStart = false; onGround = false;
  h = PLAYER_H; eye = EYE;
  if (k >= 1) {
    float ty = C.to.y;
    climb.reset(); pos.y = ty; onGround = true;
    if (noRoomToStand(wd, *this)) { crawling = true; h = SWIM_H; eye = SWIM_EYE; }
  }
  return {0, k >= 1};
}

// Hanging on a free rope (sim/rope_swing.h): a pendulum under where it hangs. Gravity and the movement keys (pushing
// along your look: you pump the swing) move you; walls and ceilings stop you as ever; the rope never lets your hands get
// further from where it hangs than its length down to them (what would take them out is turned along it). Jump held
// climbs it, sneak held slides down it (past its end you drop off), standing on the ground you let go.
MoveInfo Player::ropeStep(const World& wd, const PlayerInput& inp, float dt) {
  RopeHold& R = *ropeHold;
  R.t += dt;
  sneaking = false; crawling = false; swimming = false; h = PLAYER_H; eye = EYE;
  hasFallStart = false; fallDist = 0;
  if (inp.jump) R.len = std::max(0.9f, R.len - 2.4f * dt);
  if (inp.sneak) {
    R.len += 3.2f * dt;
    if (R.len > R.maxLen) { ropeHold.reset(); data.erase("rope"); ropeAgain = 0.6f; return {0, false}; }   // (off its end)
  }
  vel.y -= GRAVITY * dt;
  const float s0 = std::sin(yaw), c0 = std::cos(yaw);
  const float dx = c0 * inp.mx + s0 * inp.mz, dz = -s0 * inp.mx + c0 * inp.mz;
  // (pumping: the push counts while you're swinging its way, hardly against it: held, a swing grows each time round, as a
  //  body on a rope throws its weight with the swing. A steady push only held you leaning out a little)
  const float with = dx * vel.x + dz * vel.z >= 0 ? 1.f : 0.2f;
  vel.x += dx * 14.f * with * dt; vel.z += dz * 14.f * with * dt;
  vel *= std::pow(0.85f, dt);   // (the air takes a little of it, so a swing dies down unless you pump it)
  // where the move would take the hands: past the rope's length, back onto it, so the body swings round where it hangs
  const vec3 hand = pos + vec3(0, ROPE_HANDS, 0), next = hand + vel * dt, d = next - R.top;
  const float L = glm::length(d);
  if (L > R.len && L > 1e-4f) vel = (R.top + d / L * R.len - hand) / dt;
  if (const float sp = glm::length(vel); sp > 24.f) vel *= 24.f / sp;
  const bool wasGround = onGround;
  const MoveOut mo = moveEntity(wd, *this, dt, {0.f, 0.f, false});
  hitWall = mo.hitWall; hitCeiling = mo.hitCeiling;
  if (onGround && !inp.jump) { ropeHold.reset(); data.erase("rope"); ropeAgain = 0.4f; }   // (on your feet: you let go)
  bobAmt *= 0.9f;
  return {std::hypot(vel.x, vel.z), !wasGround && onGround};
}

MoveInfo Player::baseMove(const World& wd, const PlayerInput& inp, float dt, const MoveOpts& opts) {
  const Registry& R = reg();
  sneaking = inp.sneak;
  const Contacts& c = contacts;
  bool inWater = c.water, inLava = c.lava;
  // ---- body actions: hang from a ledge, pull yourself up ----
  bool jumpEdge = inp.jump && !jumpHeld; jumpHeld = inp.jump;
  if (inp.crawl) crawlWant = !crawlWant;
  if (crawlWant && (inWater || flying)) crawlWant = false;
  if (climb) return climbStep(wd, dt);
  if (ropeHold) return ropeStep(wd, inp, dt);
  if (hang) {
    LedgeHang& H = *hang;
    H.t += dt;
    float S = 0; bool okS = ledgeSurface(wd, H.bx, H.cy, H.bz, S);
    if (okS && std::fabs(S - H.surf) <= 0.13f && ledgeRoom(wd, H.bx, H.bz, S, w)) H.surf = S;
    if (flying || (inWater && !H.water) || !okS || H.surf != S) hang.reset();
    else if (inp.sneak || inp.mz > 0.4f) { hang.reset(); vel.y = -1; fallStart = pos.y; hasFallStart = true; }   // let go
    else if (jumpEdge || (inp.jump && H.t > 0.3f) || (inp.mz < -0.4f && H.t > 0.6f)) {
      // pull up and over onto the ledge
      float tx = H.dx ? H.bx + 0.5f - H.dx * 0.15f : pos.x, tz = H.dz ? H.bz + 0.5f - H.dz * 0.15f : pos.z;
      climb = LedgeClimb{0, pos, vec3(tx, H.surf, tz), H.surf + 0.02f};
      hang.reset();
      return climbStep(wd, 0);
    } else {
      vel = vec3(0); pos.y = H.surf - 1.75f; pos.x = H.x; pos.z = H.z;
      hasFallStart = false; onGround = false; crawling = false; h = PLAYER_H; eye = EYE;
      bobAmt *= 0.9f;
      return {0, false};
    }
  }
  // modern swimming: sprint forward with your head under water and you swim like a fish
  if (inWater && !flying && !sneaking && inp.sprint && inp.mz < -0.3f && (c.eyeWater || swimming)) swimming = true;
  else if (swimming && (!inWater || inp.mz > -0.2f || flying)) {
    swimming = false;
    if (noRoomToStand(wd, *this)) crawling = true;   // no room to stand up
  }
  // crawl when you ask to, or sneak into a gap one block high
  if (crawlWant && onGround && !inWater && !flying) crawling = true;
  if ((sneaking || inp.crawlHeld) && onGround && !inWater && !flying && !crawling && (std::fabs(inp.mx) + std::fabs(inp.mz)) > 0.3f) {
    float s0 = std::sin(yaw), c0 = std::cos(yaw);
    float dx = c0 * inp.mx + s0 * inp.mz, dz = -s0 * inp.mx + c0 * inp.mz, dl = std::hypot(dx, dz); if (dl == 0) dl = 1;
    int ax = ifloor(pos.x + dx / dl * (w + 0.35f)), az = ifloor(pos.z + dz / dl * (w + 0.35f)), fy = ifloor(pos.y + 0.05f);
    if (wd.smooth) {
      // a Smooth world: a gap in the land too low to stand in and high enough to crawl; a block over the way as ever, but
      // not leaves (you push through those standing)
      const double hx = pos.x + dx / dl * (w + 0.35f), hz = pos.z + dz / dl * (w + 0.35f);
      const BlockId over = wd.getBlockPhys(ax, fy + 1, az);
      const bool gap = (!R.tSolid[wd.getBlockPhys(ax, fy, az)] || landInside(wd.getDens(ax, fy, az))) && R.tSolid[over] && !bhas(over, BF::IsLeaves) && !landInside(wd.getDens(ax, fy + 1, az));
      if (gap || (!landHeadroom(wd, hx, pos.y, hz, PLAYER_H) && landHeadroom(wd, hx, pos.y, hz, SWIM_H) && !landInsideAt(wd, (float)hx, pos.y + 0.3f, (float)hz))) { crawling = true; crawlHold = 0.5f; }
    } else
    if (!R.tSolid[wd.getBlockPhys(ax, fy, az)] && R.tSolid[wd.getBlockPhys(ax, fy + 1, az)]) { crawling = true; crawlHold = 0.5f; }
  }
  if (crawlHold > 0) crawlHold -= dt;
  if (crawling && !swimming && !crawlWant && !(crawlHold > 0) && !noRoomToStand(wd, *this)) crawling = false;
  h = swimming || crawling ? SWIM_H : PLAYER_H;
  float speed = flying ? (inp.sprint ? 18.f : 10.f) : sneaking ? SNEAK : (inp.sprint && inp.mz < -0.3f && !opts.noSprint ? SPRINT : WALK);
  if (flying) sneaking = false;
  sprinting = speed == SPRINT && !swimming;
  if (crawling) speed = SNEAK * 1.1f;
  if (swimming) speed = SWIM;
  else if (inWater) speed *= 0.46f;
  if (inLava) speed *= 0.4f;
  if (c.web) speed *= 0.2f;
  if (c.leaves) speed *= 0.5f;   // immersive: pushing through leaves
  if (data.is_object() && data.contains("goo")) {   // sim/slime_goo.cpp: a slime's puddle sticks to your feet
    float g = data.value("goo", 0.f) - dt;
    if (g <= 0) data.erase("goo"); else data["goo"] = g;
    if (!flying) speed *= 0.35f;
  }
  if (slow > 0) speed *= 0.55f;
  if (!flying && data.is_object() && data.value("hurtLeg", 0) != 0 && data.value("hurtLimbT", 0.f) > 0) speed *= 0.78f;
  if (atkMove && atkT < attackMove(atkMove).recovery) speed *= 0.35f;
  if (!flying) speed *= moveFactor(*this);   // Agility, speed talents, load (sim/balance.h)
  if (!flying && (bowPull > 0 || blockT > 0)) speed *= useMoveFactor(*this);   // (the trees: on the move with a bow drawn or a shield up)
  speed *= opts.slow;
  BlockId under = groundUnder(wd, pos, nullptr, 0.1f);
  if (onGround && !flying) speed *= binfo(under).slow;   // soul sand and honey drag at your feet
  // desired horizontal velocity in world space
  float s = std::sin(yaw), co = std::cos(yaw);
  float fx = -s, fz = -co, rx = co, rz = -s;
  float tx = (rx * inp.mx - fx * inp.mz) * speed, tz = (rz * inp.mx - fz * inp.mz) * speed;
  bool slippery = onGround && bhas(under, BF::Slippery);
  // ice skates: on ice you glide fast and still steer
  const bool skating = slippery && armor.size() > 3 && !armor[3].empty() && armor[3].id == "ice_skates";
  if (skating) { tx *= 1.75f; tz *= 1.75f; }
  float accel = flying ? 8.f : onGround ? (slippery ? (skating ? 5.f : 2.f) : 14.f) : (inWater || inLava ? 6.f : 3.f);
  float k = std::min(1.f, accel * dt);
  if (dodgeT > 0 && !flying) {   // the roll: carry the heading set when it started, don't steer back to a walk
    const float ds = std::sin(dodgeYaw), dc = std::cos(dodgeYaw);
    vel.x = -ds * 9.f; vel.z = -dc * 9.f;
    if (onGround && dodgeT > 0.28f) vel.y = std::max(vel.y, 2.2f);
  } else if (techDashT > 0 && !flying) {   // the Dash (sim/tech.h): a burst the way it was set, height held
    const float ds = std::sin(techDashYaw), dc = std::cos(techDashYaw);
    vel.x = -ds * tech::DASH_SPEED; vel.z = -dc * tech::DASH_SPEED;
    vel.y = std::max(vel.y, 0.f);
  } else if (leapT > 0 && !flying) {   // the Leap Jets' leap: the pack carries you, the air doesn't slow you to a walk (sim/jetpack.cpp)
  } else {
    vel.x += (tx - vel.x) * k; vel.z += (tz - vel.z) * k;
  }
  // vertical
  if (swimming) {
    vec3 L = lookVector(yaw, pitch);
    float want = inp.mz < -0.3f ? -inp.mz : 0;
    float kk = std::min(1.f, 5 * dt);
    vel.x += (L.x * SWIM * want - vel.x) * kk;
    vel.z += (L.z * SWIM * want - vel.z) * kk;
    float up = !c.eyeWater && L.y > 0 && !inp.jump ? std::min(L.y, 0.05f) : L.y;   // skim along the surface
    vel.y += (up * SWIM * want + (inp.jump ? 2.f : 0.f) - vel.y) * kk;
  } else if (inWater && inp.jump && !c.eyeWater && !hitWallLast && !sneaking) {
    // treading water: with your head out, jump keeps you afloat at the waterline, bobbing gently,
    // instead of popping out and splashing back
    const int bx = ifloor(pos.x), bz = ifloor(pos.z);
    int sy = ifloor(pos.y);
    while (sy < ifloor(pos.y) + 3 && R.tLiquid[wd.getBlock(bx, sy, bz)] == 1) sy++;
    const float target = clampv(((float)sy - 1.3f - pos.y) * 5.f, -2.f, 2.5f) + std::sin(swimPh * 1.6f) * 0.3f;
    vel.y += (target - vel.y) * std::min(1.f, 8 * dt);
  } else if (inWater || inLava) {
    // the classic game's water: sink slowly, kick up with jump, dive with sneak, drag on every move
    float drag = std::pow(inLava ? 0.5f : 0.8f, 20 * dt);
    vel.y -= (inLava ? 8.f : 2.f) * dt;
    if (inp.jump) vel.y += 16 * dt;
    else if (sneaking) vel.y -= 16 * dt;
    vel.y *= drag;
    if (inp.jump && hitWallLast) vel.y = std::max(vel.y, 5.5f);   // hop out at the edge of a pool
  } else if (c.ladder) {
    {   // a ship's holo-tube (tools/port/ship_decks.py): its light draws you to its middle as you ride it up or down
      static const BlockId tube = R.blockId("sk_holo_tube");
      const int bx = ifloor(pos.x), by = ifloor(pos.y + 0.5f), bz = ifloor(pos.z);
      if (tube && wd.getBlock(bx, by, bz) == tube && std::fabs(inp.mx) < 0.3f && std::fabs(inp.mz) < 0.3f) {
        const float kk = std::min(1.f, 6.f * dt);
        vel.x += (((float)bx + 0.5f - pos.x) * 4.f - vel.x) * kk; vel.z += (((float)bz + 0.5f - pos.z) * 4.f - vel.z) * kk;
      }
    }
    vel.y -= GRAVITY * dt;
    vel.y = std::max(vel.y, -2.4f);
    if (inp.jump || (inp.mz < -0.3f && hitWallLast) || (inp.mz < -0.3f && !onGround)) vel.y = 2.6f;
    if (sneaking && vel.y < 0) vel.y = c.scaffold ? -2.2f : 0.f;
    hasFallStart = false;
  } else {
    vel.y -= GRAVITY * opts.gravity * dt;
    // a jetpack (sim/space_move.cpp): jump held in the air, either a fresh press up there or held a moment from the ground,
    // lifts you (with sneak held too, it holds you where you are at half the burn)
    const bool freshJump = inp.jump && !packWasJump;
    packWasJump = inp.jump;
    // the Double Jump (sim/tech.h): a fresh press in the air, unless a jetpack that can lift you takes it
    if (freshJump && !onGround && airT > 0.08f && !(opts.pack && opts.packLift > opts.gravity && packFuel >= jetModel().minLight) && techAirJump(*this)) {}
    jetpackStep(*this, wd, inp, opts, dt, freshJump);   // (sim/jetpack.h: the pack lit, or the Leap Jets' leap)
    if (vel.y < -60) vel.y = -60;
    if (c.web) vel.y = std::max(vel.y, -1.f);
    if (c.leaves) { vel.y = std::max(vel.y, -5.f); hasFallStart = false; }   // the branches break your fall
    if (inp.jump && onGround) { vel.y = JUMP_V * jumpFactor(*this) * (bhas(under, BF::Sticky) ? 0.55f : 1.f); if (sprinting) { vel.x *= 1.15f; vel.z *= 1.15f; } }
  }
  if (mode == "spectator") flying = true;   // a spectator always flies, through anything
  if (flying) { vel.y = (inp.jump ? 7.5f : 0.f) - (inp.sneak ? 7.5f : 0.f); hasFallStart = false; }
  // auto-jump (touch): a full step in front of you. Snow, carpets and other low shapes are
  // already walked up by the step (0.6). Jumping at every one of them hops across a field.
  if (opts.autoJump && onGround && !flying && !inWater && (std::fabs(tx) + std::fabs(tz)) > 0.5f && speed > 0) {
    float ahead = 0.45f, nx = pos.x + (tx / speed) * ahead, nz = pos.z + (tz / speed) * ahead;
    int fy = ifloor(pos.y + 0.05f), bx = ifloor(nx), bz = ifloor(nz);
    BlockId stepId = wd.getBlockPhys(bx, fy, bz);
    if (R.tSolid[stepId] && !R.tSolid[wd.getBlockPhys(bx, fy + 1, bz)] && !R.tSolid[wd.getBlockPhys(bx, fy + 2, bz)]
        && !R.tSolid[wd.getBlockPhys(ifloor(pos.x), fy + 2, ifloor(pos.z))]) {
      bool tall = true;
      if (wd.getBlock(bx, fy, bz) == stepId) {
        std::vector<BoxF> boxes;
        if (blockShapeBoxes(wd, bx, fy, bz, SHAPE_COLLIDE, boxes)) {
          float top = (float)fy;
          for (const BoxF& b : boxes) top = std::max(top, b.hi.y);
          tall = top - pos.y > 0.6f + stepBonus(*this) + 0.05f;
        }
      }
      if (tall) vel.y = JUMP_V;
    }
  }
  if (spikeOverlap(wd, *this)) { if (sneaking) vel.y = 0; else vel = vec3(0); }
  float ox = pos.x, oy = pos.y, oz = pos.z, vyBefore = vel.y;
  bool wasGround = onGround;
  // a moment after stepping off a little lip you can still step over the next one
  airStep = !onGround && !flying && !inWater && !inLava && !c.ladder && vel.y <= 0.5f && airT < 0.25f ? 0.26f : 0.f;
  MoveOut mo;
  if (mode == "spectator") { pos += vel * dt; onGround = false; }
  else mo = moveEntity(wd, *this, dt, {0.6f + stepBonus(*this), airStep, sneaking});   // (step-height talents)
  hitWall = mo.hitWall; hitCeiling = mo.hitCeiling;
  // slime blocks throw you back up (sneak to land softly)
  if (!wasGround && onGround && vyBefore < -2.5f && !sneaking) {
    BlockId ub = groundUnder(wd, pos, nullptr, 0.1f);
    if (bhas(ub, BF::Bouncy)) { vel.y = -vyBefore * 0.82f; onGround = false; hasFallStart = false; bounced = true; }
  }
  // a blue bounce cloud throws you up whenever you stand on it (sneak to stay)
  if (onGround && !sneaking && !flying) {
    static const BlockId bounceCloud = reg().blockId("bounce_cloud");
    if (bounceCloud && groundUnder(wd, pos, nullptr, 0.1f) == bounceCloud) { vel.y = 15; onGround = false; hasFallStart = false; bounced = true; }
  }
  if (flying && onGround && !inp.jump) flying = false;
  hitWallLast = hitWall;
  // catch a ledge on the way down, once the jump has stopped rising. Grabbing while still going up
  // stuck you on the side of a wall you had only jumped into.
  if ((!onGround || inWater) && !flying && !inLava && !c.ladder && !crawling && !swimming && hitWall && inp.mz < -0.3f && vel.y <= 0.2f && !sneaking && !opts.noLedge) {
    vec3 L = lookVector(yaw, pitch);
    int dx = 0, dz = 0;
    if (std::fabs(L.x) > std::fabs(L.z)) dx = L.x > 0 ? 1 : L.x < 0 ? -1 : 0; else dz = L.z > 0 ? 1 : L.z < 0 ? -1 : 0;
    int bx = ifloor(pos.x + dx * (w + 0.2f)), bz = ifloor(pos.z + dz * (w + 0.2f));
    // (a wall in front of the legs: what you'd climb. Open there, what you hit was overhead — a lintel or a roof beam over
    //  a stairwell you were stepping down into, still dropping off the last step — and you drop on under it: caught on it,
    //  you were hung from the beam and pulled up out of the stairwell onto the roof)
    const double ww0 = w - 0.01, ax = pos.x + dx * 0.3, az = pos.z + dz * 0.3;
    const bool legsBlocked = collides(wd, ax - ww0, pos.y + 0.05, az - ww0, ax + ww0, pos.y + 0.95, az + ww0) || landBodyHit(wd, ax, pos.y + 0.05, az, ww0, 0.9f, 0.05);
    for (int cy = ifloor(pos.y); cy <= ifloor(pos.y + 2.7f) && legsBlocked; cy++) {
      float S;
      if (!ledgeSurface(wd, bx, cy, bz, S)) continue;
      float reach = S - pos.y;
      if (reach < 1.0f || reach > 2.7f) continue;
      if (!ledgeRoom(wd, bx, bz, S, w)) continue;
      float hy = S - 1.75f; double ww = w - 0.01;
      if (collides(wd, pos.x - ww, std::min(pos.y, hy) + 0.001, pos.z - ww, pos.x + ww, S + PLAYER_H, pos.z + ww)) continue;
      if (landBodyHit(wd, pos.x, hy, pos.z, ww, PLAYER_H, 0.05)) continue;   // (a Smooth world: hung on a slope the body would be in the land)
      LedgeHang H; H.bx = bx; H.bz = bz; H.cy = cy; H.surf = S; H.dx = dx; H.dz = dz; H.x = pos.x; H.z = pos.z; H.water = inWater;
      hang = H;
      vel = vec3(0); pos.y = hy; hasFallStart = false; justGrabbed = true;
      break;
    }
  }
  // sneaking keeps you from walking off edges
  if (sneaking && wasGround && vel.y <= 0) {
    // (a Smooth world's land has no boxes: there it is the land's top under your middle, no more than a step down. Without
    // it every sneaking step on the land was taken back: you could not move)
    // (the land under any of its corners holds it, as a block's box under any of it does: you lean out over the land's
    //  edge to build beyond it. Held only by the land under its middle, you stopped half a body short of the edge. Land
    //  steeper than about 45 degrees there is the edge's lip, not ground: on it you crept on down the lip, off the top)
    const float landFrom = std::max(pos.y, oy) + 0.3f, landIn = (float)w - 0.05f;   // (from a little over your feet: you stand on the land as drawn, a hair under its top here and there)
    auto landHeld = [&](float x, float z, float* best) {
      bool any = false;
      for (int k = 0; k < 5; k++) {
        const float cx = x + (k == 4 ? 0.f : (k & 1) ? landIn : -landIn), cz = z + (k == 4 ? 0.f : (k & 2) ? landIn : -landIn);
        const float t = landSurfaceBelow(wd, cx, landFrom, cz, 0.95f);
        if (!(t > -INFINITY) || landNormalAt(wd, vec3(cx, t, cz)).y < 0.7f) continue;
        any = true;
        if (best) *best = std::max(*best, t);
      }
      return any;
    };
    auto supported = [&](float x, float z) {
      if (collides(wd, x - w + 0.05, pos.y - 0.6, z - w + 0.05, x + w - 0.05, pos.y - 0.01, z + w - 0.05)) return true;
      return wd.smooth && landHeld(x, z, nullptr);
    };
    // the half-reverted spot is checked against walls too (it was never swept): never end up inside a block
    auto clear = [&](float x, float z) { return !collides(wd, x - w, pos.y + 0.01, z - w, x + w, pos.y + h, z + w); };
    if (!supported(pos.x, pos.z)) {
      if (supported(ox, pos.z) && clear(ox, pos.z)) pos.x = ox;
      else if (supported(pos.x, oz) && clear(pos.x, oz)) pos.z = oz;
      else { pos.x = ox; pos.z = oz; }
      onGround = true; vel.y = 0;
      // (back on the land's top there: the step off it had begun to fall, and held at the edge you sank a little every tick;
      //  taken back whole, where you stood before)
      if (wd.smooth) { const float g = landSurfaceBelow(wd, pos.x, std::max(pos.y, oy) + 0.05f, pos.z, 0.7f); if (g > pos.y) pos.y = g; }
      if (wd.smooth && pos.x == ox && pos.z == oz) pos.y = std::max(pos.y, oy);
    }
    // A Smooth world: leaning out over the land's edge you stay on its top, held there by the corners still over it (as a
    // block's top holds you at its edge); stood on the land under your middle you went on down the lip. Not on a slope
    // you're sneaking along: only where your middle's land has dropped away under the top your corners are on
    if (wd.smooth && onGround) {
      float best = -INFINITY;
      const float mid = landSurfaceBelow(wd, pos.x, landFrom, pos.z, 0.95f);
      const bool dropped = !(mid > -INFINITY) || landNormalAt(wd, vec3(pos.x, mid, pos.z)).y < 0.7f;   // (your middle over the lip)
      if (dropped && landHeld(pos.x, pos.z, &best) && best > pos.y + 0.01f && best - pos.y < 0.6f && !collides(wd, pos.x - w, best + 0.01, pos.z - w, pos.x + w, best + h, pos.z + w)) {
        pos.y = best; vel.y = 0; onGround = true;
      }
    }
  }
  eye = swimming || crawling ? SWIM_EYE : sneaking ? EYE_SNEAK : EYE;
  if (onGround && !contacts.lava && R.tSolid[groundUnder(wd, pos, nullptr, 0.1f)]) { lastSafe = pos; hasLastSafe = true; }
  // view bob and the stroke of arms and legs in the water
  float hs = std::hypot(vel.x, vel.z);
  bobAmt += ((onGround ? std::min(1.f, hs / WALK) : 0.f) - bobAmt) * std::min(1.f, dt * 8);
  bob += hs * dt * 1.6f;
  swimPh = std::fmod(swimPh + dt * (contacts.water ? 2.4f + hs * 0.5f : 1.2f), 628.3f);
  return {hs, !wasGround && onGround};
}

MoveInfo Player::move(const World& wd, const PlayerInput& inp, float dt, const MoveOpts& opts) {
  packFiring = false; adrift = false; packPush = packFix = vec3(0); packBoost = false; packFlame = 0; leapStarted = false; packDry = false;
  // (in a ship's holo-tube or on a ladder you climb as you would anywhere: the tube's own pull holds you to it, even adrift)
  if (opts.zeroG && !flying && mode != "spectator" && !ropeHold && !contacts.ladder) {
    // magnetic boots on the hull: walk held to it, a little slower (jump lets go); else adrift
    if (opts.magBoots && !inp.jump && magFooting(wd)) {
      magStuck = true;
      MoveOpts g = opts; g.zeroG = false; g.gravity = 1; g.slow *= 0.6f; g.pack = 0;
      return baseMove(wd, inp, dt, g);
    }
    if (magStuck && inp.jump) vel.y = std::max(vel.y, 3.f);   // (pushing off the hull)
    magStuck = false;
    return spaceStep(wd, inp, dt, opts);
  }
  magStuck = false;
  // ---- along the ledge, hand over hand (movement.js) ----
  if (hang && !flying && std::fabs(inp.mx) > 0.3f && !inp.jump && !inp.sneak && !(inp.mz > 0.4f) && !(inp.mz < -0.4f && hang->t > 0.6f)) {
    LedgeHang& H = *hang;
    float side = inp.mx > 0 ? 1.f : -1.f, rx = (float)-H.dz, rz = (float)H.dx, step = side * 1.7f * dt;
    float nx = H.x + rx * step, nz = H.z + rz * step, surf = H.surf;
    int lx = H.dx ? H.bx : ifloor(nx + rx * side * (w + 0.05f)), lz = H.dz ? H.bz : ifloor(nz + rz * side * (w + 0.05f));
    float S = 0; bool okS = ledgeSurface(wd, lx, H.cy, lz, S);
    float y = okS ? S - 1.75f : 0;
    bool ok = okS && std::fabs(S - surf) <= 0.13f && ledgeRoom(wd, lx, lz, S, w) && !collides(wd, nx - w, y, nz - w, nx + w, y + PLAYER_H, nz + w);
    if (ok) {
      H.x = nx; H.z = nz;
      if (H.dx) H.bz = ifloor(nz); else H.bx = ifloor(nx);
      if (H.bx == lx && H.bz == lz) H.surf = S;
      H.shimPh += std::fabs(step) * 3.4f;
      H.shimT = 0.15f;
      if ((H.scrapeT -= dt) <= 0) { H.scrapeT = 0.45f; shimSound = true; }   // a scrape of stone now and then
    }
  }
  if (hang && hang->shimT > 0) hang->shimT -= dt;
  // ---- a jump just too late (walked off the edge) or just too early (not landed yet) ----
  bool jumpEdge = inp.jump && !mvJumpHeld; mvJumpHeld = inp.jump;
  if (jumpEdge) jumpBuf = 0.14f;
  else if (jumpBuf > 0) jumpBuf -= dt;
  const Contacts& c = contacts;
  bool free = !flying && !c.water && !c.lava && !c.ladder && !hang && !climb && !swimming;
  if (free && !onGround && jumpEdge && airT < 0.13f && !jumped && vel.y <= 0.5f) { vel.y = JUMP_V * jumpFactor(*this); jumped = true; jumpBuf = 0; }
  bool wasGround = onGround;
  MoveInfo r = baseMove(wd, inp, dt, opts);
  if (onGround) {
    airT = 0; jumped = false;
    if (!wasGround && free && jumpBuf > 0 && !inp.jump && !sneaking) { vel.y = JUMP_V * jumpFactor(*this); onGround = false; jumped = true; jumpBuf = 0; }
  } else {
    airT += dt;
    if (vel.y > 1 && wasGround) jumped = true;
  }
  return r;
}

// ---- save record: the original's Player.toJSON keys (+ engine fields) ----------------------------
json Player::save() const {
  json j = Entity::save();
  j["name"] = name; j["skin"] = skin; j["mode"] = mode; j["flying"] = flying; if (landCubes) j["landCubes"] = true;
  j["x"] = pos.x; j["y"] = pos.y; j["z"] = pos.z; j["dim"] = jsFromDim(dimOfY(ifloor(pos.y)));
  j["health"] = hp; j["maxHealth"] = maxHp; j["xp"] = xp; j["level"] = level; j["hv"] = 2;  j["heartCrystals"] = heartCrystals; j["air"] = air; j["suitTank"] = suitTank; j["suitReserve"] = suitReserve; j["packFuel"] = packFuel; j["exposure"] = exposure; j["dose"] = dose;
  j["stamina"] = stamina; j["secondChance"] = secondChanceCd;
  j["inv"] = {{"main", slotsToJson(inv)}, {"armor", slotsToJson(armor)}, {"back", slotsToJson(back)}, {"off", slotsToJson(offhand)},
              {"hook", slotsToJson(hook)}, {"shield", slotsToJson(shield)}, {"charm", slotsToJson(charm)}, {"cape", slotsToJson(cape)}, {"quiver", slotsToJson(quiver)}, {"ender", slotsToJson(ender)}, {"suit", slotsToJson(suit)}, {"clothes", slotsToJson(clothes)}, {"tech", slotsToJson(tech)}, {"selected", selected}};
  if (clothesSet) j["clothesSet"] = true;
  if (dampOff) j["drift"] = true;   // (the pack's dampening switched off: sim/space_move.cpp)
  j["fuel"] = fuel;
  j["spawn"] = spawnPoint.y < 0 ? json() : json::array({spawnPoint.x, spawnPoint.y, spawnPoint.z});
  j["spawnDim"] = spawnPoint.y < 0 ? 0 : jsFromDim(dimOfY(ifloor(spawnPoint.y)));
  j["spawnRealm"] = spawnRealm;
  j["pocketReturn"] = pocketReturn; j["stats"] = stats; j["carrying"] = carrying; j["grave"] = grave;
  j["dead"] = dead;
  return j;
}
void Player::load(const json& j) {
  if (!j.is_object()) return;
  Entity::load(j);
  type = "player";
  auto num = [&](const char* k, float& v) { if (j.contains(k) && j[k].is_number()) v = j[k].get<float>(); };
  name = j.value("name", name); skin = j.value("skin", skin); mode = j.value("mode", mode); flying = j.value("flying", false); landCubes = j.value("landCubes", false);
  num("x", pos.x); num("y", pos.y); num("z", pos.z); num("yaw", yaw); num("pitch", pitch);
  num("health", hp); num("maxHealth", maxHp); num("fuel", fuel);
  suitTank = j.value("suitTank", -1.f); suitReserve = j.value("suitReserve", -1.f); packFuel = j.value("packFuel", 0.f); exposure = j.value("exposure", 0.f); dose = j.value("dose", 0.f);
  xp = j.value("xp", 0); level = j.value("level", 0);
  clothesSet = j.value("clothesSet", false);
  dampOff = j.value("drift", false);
  if (j.contains("inv") && j["inv"].is_object()) {
    const json& o = j["inv"];
    slotsFromJson(o.value("main", json()), inv); slotsFromJson(o.value("armor", json()), armor); slotsFromJson(o.value("back", json()), back);
    slotsFromJson(o.value("off", json()), offhand); slotsFromJson(o.value("hook", json()), hook); slotsFromJson(o.value("shield", json()), shield); if (shield.empty()) shield.resize(1); slotsFromJson(o.value("charm", json()), charm);
    slotsFromJson(o.value("cape", json()), cape); slotsFromJson(o.value("quiver", json()), quiver); slotsFromJson(o.value("ender", json()), ender);
    slotsFromJson(o.value("suit", json()), suit); if (suit.size() < 3) suit.resize(3);
    slotsFromJson(o.value("clothes", json()), clothes); if (clothes.size() < 10) clothes.resize(10);
    if (tech.size() < TECH_ALL) tech.resize(TECH_ALL); slotsFromJson(o.value("tech", json()), tech);   // (the suit's tech: sim/tech.h)
    selected = clampv(o.value("selected", 0), 0, 8);
  } else {   // the engine foundation's first format
    if (j.contains("inv")) slotsFromJson(j["inv"], inv);
    if (j.contains("armor")) slotsFromJson(j["armor"], armor);
    if (j.contains("offhand")) slotsFromJson(j["offhand"], offhand);
    selected = clampv(j.value("selected", 0), 0, 8);
  }
  spawnPoint = vec3(0, -1, 0);
  if (j.contains("spawn") && j["spawn"].is_array() && j["spawn"].size() >= 3) spawnPoint = {j["spawn"][0], j["spawn"][1], j["spawn"][2]};
  else if (j.contains("spawnPoint") && j["spawnPoint"].is_array()) spawnPoint = {j["spawnPoint"][0], j["spawnPoint"][1], j["spawnPoint"][2]};
  spawnRealm = j.value("spawnRealm", 0);
  pocketReturn = j.value("pocketReturn", json());
  if (j.contains("stats") && j["stats"].is_object()) {
    for (auto& [k, v] : j["stats"].items()) stats[k] = v;
  }
  carrying = j.value("carrying", json());
  grave = j.value("grave", json());
  if (!grave.is_object() && stats.contains("grave") && stats["grave"].is_object()) grave = stats["grave"];   // (sim/corpse.cpp keeps the two the same)
  heartCrystals = clampv(j.value("heartCrystals", 0), 0, 10);
  if (j.contains("stamina") && j["stamina"].is_number()) stamina = j["stamina"].get<float>();
  if (j.contains("secondChance") && j["secondChance"].is_number()) secondChanceCd = j["secondChance"].get<float>();
  // an older character's levels (skills, schools, a talent tree, a path, attribute points): set aside, read no more; its
  // gear and the gear's levels are untouched (progression is by gear: sim/gear_stats.h)
  if (j.contains("rpg") && j["rpg"].is_object()) { if (!stats.is_object()) stats = json::object(); stats["setAside"]["rpg"] = j["rpg"]; }
  setAsideCharacterLevels(*this);
  air = j.contains("air") && j["air"].is_number() ? clampv(j["air"].get<float>(), 0.f, AIR_MAX) : AIR_MAX;
  // before 0.7, levels raised max health: those hearts come back as Heart Crystals
  if (j.value("hv", 0) != 2 && j.contains("health") && maxHp > 20) stats["refundHearts"] = (int)std::round((std::min(40.f, maxHp) - 20) / 2);
  maxHp = 0; recalcMax();
  hp = clampv(hp, 0.f, maxHp);
  if (hp <= 0) hp = maxHp;
  dead = false;
}

} // namespace dq
