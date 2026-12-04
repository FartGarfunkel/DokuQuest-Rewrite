// sim/ship_cross.cpp — walking between the landed ship and the world it stands in (sim/ship_fly.h shipCrossing). The ship's
// rooms stay in their own realm; landed, its pose places them in the world. Aboard, the ramp let down from the big doorway
// is a floor sloping from the sill to the ground; walk down it and on (or off its side, or under the belly) and you're in
// the world at the same spot, facing the same way, like stepping through a portal. From the world, walking up onto the
// ramp's foot brings you aboard; the rest of the hull is solid (you're eased back out of its body). The controller runs
// it after each move, on whichever game moves that player (a guest's own too: the host takes their new realm).
#include "sim/ship_fly.h"
#include "sim/ship_builder.h"
#include "sim/ship_lift.h"
#include "sim/level.h"
#include "sim/player.h"
#include "gen/ship_realm.h"
#include "core/registry.h"
#include "world/world.h"
#include "world/dims.h"
#include "world/land.h"
#include <algorithm>

namespace dq {

using glm::dvec3;

namespace {

// the ramp in the ship realm (global): the doorway's outer face (x), its span along the hull (z), the sill (deck) and how
// far out and down it goes; side: which flank (-1 port)
struct Ramp { bool has = false; int side = -1; double xOut = 0, z0 = 0, z1 = 0, sill = 0, reach = 3.5, drop = 1.95;
              bool aft = false; double zOut = 0, x0 = 0, x1 = 0;   // aft: out along +z over x0..x1
              bool belly = false; double zHinge = 0; };   // belly: down through a hatch in the deck, forward (-z) from zHinge

Ramp rampOf(const ShipLayout& L, const ShipFootprint& fp, bool landed, const ShipGroundAt& groundAt) {
  Ramp r;
  if (L.doorways.empty()) return r;
  const int base = dimBase(DIM_OVERWORLD);
  int xmin = 1 << 30, xmax = -(1 << 30), zmin = 1 << 30, zmax = -(1 << 30);
  for (const ivec3& c : L.doorways) { xmin = std::min(xmin, c.x); xmax = std::max(xmax, c.x); zmin = std::min(zmin, c.z); zmax = std::max(zmax, c.z); }
  r.has = true;
  int ymax = -(1 << 30); for (const ivec3& c : L.doorways) ymax = std::max(ymax, c.y);
  r.belly = ymax < SHIP_DECK_Y;   // (the airlock's hatch: its cells the deck's row; the layout's cells are the design's own heights)
  r.aft = !r.belly && (zmax - zmin) < (xmax - xmin);   // (a doorway across the hull, thin along it: the stern's, its ramp out aft)
  r.zHinge = zmax + 1.0;
  r.side = (xmin + xmax + 1) * 0.5 < fp.anchor.x ? -1 : 1;
  r.xOut = r.side < 0 ? xmin : xmax + 1.0;
  r.z0 = zmin; r.z1 = zmax + 1.0;
  r.zOut = zmax + 1.0; r.x0 = xmin; r.x1 = xmax + 1.0;
  r.sill = base + SHIP_DECK_Y;
  r.drop = std::max(0.5, r.sill - fp.anchor.y);
  r.reach = std::sqrt(std::max(1.0, 16.0 - r.drop * r.drop));   // (a 4-block ramp from the sill down to the legs' foot)
  if (r.belly) r.reach = std::sqrt(std::max(1.0, 42.25 - r.drop * r.drop));   // (the airlock's: 6.5 blocks down through its hatch, the reference's
  // LANDINGRAMP_ foot about 3 m down and 4.7 m on from its hinge)
  // landed on uneven land, its foot let down (or up) to the land under it, as it's drawn (render/hull_layer.cpp)
  double oy = 0, gy = 0;
  const dvec3 footAt = r.belly ? dvec3((r.x0 + r.x1) * 0.5, fp.anchor.y, r.zHinge - r.reach)
                     : r.aft ? dvec3((r.x0 + r.x1) * 0.5, fp.anchor.y, r.zOut + r.reach) : dvec3(r.xOut + r.side * r.reach, fp.anchor.y, (r.z0 + r.z1) * 0.5);
  if (landed && groundAt && groundAt(footAt, oy, gy))
    r.drop = std::clamp(r.drop - std::clamp(gy - oy, -2.5, r.belly ? 0.0 : 2.0), 0.4, 4.5);   // (a hatch's ramp only down to lower
  // land: raised it would be too shallow to pass under the deck past the hatch; on higher land you step off sooner)
  if (r.belly) r.reach = std::sqrt(std::max(1.0, 42.25 - r.drop * r.drop));   // (the same 6.5-block ramp, steeper to lower land)
  return r;
}

// how far out along the ramp a point is (0 the sill .. reach the foot), and whether it's over the ramp at all
bool overRamp(const Ramp& r, dvec3 q, double& u, double margin) {
  if (r.belly) { u = r.zHinge - q.z; return r.has && u > 0.0 && u < r.reach + margin && q.x > r.x0 - 0.2 && q.x < r.x1 + 0.2; }
  if (r.aft) { u = q.z - r.zOut; return r.has && u > -0.4 && u < r.reach + margin && q.x > r.x0 - 0.2 && q.x < r.x1 + 0.2; }
  u = (q.x - r.xOut) * r.side;
  return r.has && u > -0.4 && u < r.reach + margin && q.z > r.z0 - 0.2 && q.z < r.z1 + 0.2;
}

// standing room in the world there: lifted out of the land if the spot is in it (the ramp's foot on a rise)
void standClear(World& w, Player& p) {
  const Registry& R = reg();
  const int x = (int)std::floor(p.pos.x), z = (int)std::floor(p.pos.z);
  for (int k = 0; k < 4; k++) {
    const int y = (int)std::floor(p.pos.y + 0.05f);
    const BlockId b = w.getBlock(x, y, z);
    if (!(R.tSolid[b] || landInside(w.getDens(x, y, z)))) break;
    p.pos.y = (float)(y + 1); p.prevPos.y = p.pos.y;
  }
}

// the airlock's floor hatch (the reference's airlock: in flight its ramp is folded up into the floor and the ship sealed;
// landed the ramp is let down and a force field covers the opening): its cells an air curtain while landed with the ramp
// let down at its button (the record's "ramp"; taken up again at lift-off), the hull's solid cells otherwise (the folded
// ramp drawn as the floor over them: assets/ship_parts/engines.cpp airlockStern). Only the host's ship: a guest gets the
// blocks from it.
void hatchSeal(Level& lv) {
  if (lv.isRemote()) return;
  const ShipLayout& L = shipLayoutOf(lv);
  if (L.doorways.empty()) return;
  static BlockId curtain = 0, shut = 0;
  if (!curtain) { curtain = reg().blockId("sk_air_curtain"); shut = reg().blockId("sk_hull_cell"); }
  if (!curtain || !shut) return;
  const bool landed = shipPoseOf(lv).mode == FlyMode::Landed;
  json& rec = lv.info.data["ship"];
  if (!rec.is_object()) rec = json::object();
  if (!landed && rec.value("ramp", false)) rec["ramp"] = false;   // (off the ground: folded up, shut till it's let down again)
  const BlockId want = landed && rec.value("ramp", false) ? curtain : shut;
  World& w = lv.world(REALM_SHIP);
  const int base = dimBase(DIM_OVERWORLD);
  for (const ivec3& c : L.doorways) {
    if (c.y >= SHIP_DECK_Y) continue;   // (a doorway in a wall: open always)
    const int y = base + c.y;
    if (w.isLoaded(c.x, y, c.z) && w.getBlock(c.x, y, c.z) != want) w.setBlock(c.x, y, c.z, want, 0, SetFlags::Urgent);
  }
}

// the hatch's first cell below the deck (false: the design's way out is no hatch)
bool hatchCell(const ShipLayout& L, ivec3& out) {
  for (const ivec3& c : L.doorways) if (c.y < SHIP_DECK_Y) { out = c; return true; }
  return false;
}

}  // namespace

bool shipRampHatch(Level& lv) { ivec3 c; return hatchCell(shipLayoutOf(lv), c); }
bool shipRampOpen(Level& lv) {
  ivec3 c;
  if (!hatchCell(shipLayoutOf(lv), c)) return true;   // (a doorway in a wall: open whenever it's landed)
  static BlockId curtain = 0;
  if (!curtain) curtain = reg().blockId("sk_air_curtain");
  const World& w = lv.world(REALM_SHIP);
  const int y = dimBase(DIM_OVERWORLD) + c.y;
  return w.isLoaded(c.x, y, c.z) && w.getBlock(c.x, y, c.z) == curtain;
}
void shipRampButton(Level& lv, Player& p) {
  if (lv.isRemote() || !lv.fx) return;
  const vec3 at = p.pos + vec3(0, 1.2f, 0);
  FxRealmScope fr(lv, REALM_SHIP);
  if (shipPoseOf(lv).mode != FlyMode::Landed) {
    lv.fx->message(p.id, "The ramp only lets down on the ground: land first (or beam down from the teleporter pad)");
    lv.fx->sound("ship_ui_deny", at, 8, 0.8f);
    return;
  }
  json& rec = lv.info.data["ship"];
  if (!rec.is_object()) rec = json::object();
  const bool open = !rec.value("ramp", false);
  rec["ramp"] = open;
  hatchSeal(lv);
  lv.fx->message(p.id, open ? "The ramp lets down" : "The ramp folds up: the airlock's sealed");
  lv.fx->sound("ship_ui_confirm", at, 8, 0.8f);
  lv.fx->sound(open ? "ship_ramp_down" : "ship_ramp_up", at, 30, 0.8f);
}

void shipCrossing(Level& lv, Player& p, float dt) {
  (void)dt;
  hatchSeal(lv);
  if (p.dead || p.riding || p.sleeping) return;
  if (p.realm != REALM_SHIP) {
    const ShipPose& s0 = shipPoseOf(lv);
    if (s0.realm != p.realm || (s0.mode != FlyMode::Landed && s0.mode != FlyMode::Air)) return;
  }
  shipCrossingOf(lv, p, REALM_SHIP, shipPoseOf(lv), shipLayoutOf(lv), shipFootprint(lv),
                 [&lv](dvec3 q, double& oy, double& gy) { return shipOuterGroundAt(lv, q, oy, gy); }, shipRampOpen(lv));
}

void shipCrossingOf(Level& lv, Player& p, int shipRealm, const ShipPose& s, const ShipLayout& L, const ShipFootprint& fp, const ShipGroundAt& groundAt, bool rampOpen) {
  if (p.dead || p.riding || p.sleeping) return;
  if (s.realm < 0 || (s.mode != FlyMode::Landed && s.mode != FlyMode::Air)) return;
  if (p.realm != shipRealm && p.realm != s.realm) return;
  ShipXform X;
  X.on = true; X.realm = s.realm; X.p = s.p; X.R = s.turn(); X.anchor = fp.anchor;
  const bool landed = s.mode == FlyMode::Landed;
  Ramp ramp = rampOf(L, fp, landed, groundAt);
  if (!rampOpen) ramp.has = false;   // (its hatch shut: no way aboard or off by it; the hull solid all round)
  const double body = ramp.has && !ramp.aft && !ramp.belly ? std::fabs(ramp.xOut - fp.anchor.x) : std::max(std::fabs(fp.lo.x), std::fabs(fp.hi.x));
  if (p.realm == shipRealm) {
    if (!landed) return;   // (in flight the rooms are shut: a spacewalk keeps to the old rules round the hull)
    const dvec3 q = dvec3(p.pos);
    double u = 0;
    const bool onRamp = overRamp(ramp, q, u, 0.2) && u >= 0;
    if (onRamp) {   // the ramp's floor: from the sill down to the legs' foot
      const double floorY = ramp.sill - std::clamp(u / ramp.reach, 0.0, 1.0) * ramp.drop;
      if (q.y < floorY + (ramp.belly ? 1.2 : 0.02) && q.y > floorY - 0.9 && p.vel.y <= 0.01f) {   // (the airlock's steep ramp held underfoot going down, as
        // stairs are, in any gravity: a light world's slow fall would carry your head into the deck past the hatch)
        p.pos.y = (float)floorY; p.vel.y = 0; p.onGround = true; p.fallDist = 0; p.hasFallStart = false;
      }
    }
    const dvec3 l = dvec3(p.pos) - fp.anchor;
    const bool past = (!onRamp && std::fabs(l.x) > body + 0.35) || (onRamp && u > ramp.reach + 0.15) ||
                      l.z < fp.lo.z - 0.3 || (l.z > fp.hi.z + 0.3 && !(ramp.aft && onRamp)) || std::fabs(l.x) > std::max(std::fabs(fp.lo.x), std::fabs(fp.hi.x)) + 0.5 || l.y < -0.35 ||
                      (ramp.belly && !onRamp && l.y < (ramp.sill - fp.anchor.y) - 0.5);   // (off the hatch's ramp below the deck, under the belly: out on
                      // the ground; the deck's own height, not the ramp's drop, which stretches to uneven land)
    if (!past) return;
    // out into the world, at the same spot, facing the same way
    const dvec3 to = X.toOuter(dvec3(p.pos));
    p.realm = X.realm;
    p.pos = vec3(to); p.prevPos = p.pos;
    p.vel = vec3(X.dirToOuter(dvec3(p.vel)));
    p.yaw += s.yaw; p.bodyYaw += s.yaw; p.prevYaw = p.yaw;
    p.hasFallStart = false; p.fallDist = 0;
    standClear(lv.world(X.realm), p);
    return;
  }
  // in the world beside it
  const dvec3 q = X.toShip(dvec3(p.pos));
  const dvec3 l = q - fp.anchor;
  double u = 0;
  const bool overAft = landed && ramp.aft && overRamp(ramp, q, u, 0.6);   // (a stern ramp lies out past the hull's back)
  if (!overAft && (l.z < fp.lo.z - 0.5 || l.z > fp.hi.z + 0.5 || l.y < -1.0 || l.y > fp.hi.y + 0.5)) return;
  if (landed && overRamp(ramp, q, u, 0.6) && u > 0.2 && l.y > -0.8 && l.y < 2.8) {   // onto the ramp's foot: aboard
    p.realm = shipRealm;
    p.pos = vec3(q); p.prevPos = p.pos;
    p.vel = vec3(X.dirToShip(dvec3(p.vel)));
    p.yaw -= s.yaw; p.bodyYaw -= s.yaw; p.prevYaw = p.yaw;
    p.hasFallStart = false; p.fallDist = 0;
    const double floorY = ramp.sill - std::clamp(u / ramp.reach, 0.0, 1.0) * ramp.drop;
    if (p.pos.y < floorY) p.pos.y = p.prevPos.y = (float)floorY;
    return;
  }
  // the hull's body is solid from outside: eased back out the nearest way. A ship standing tall on its gear has room
  // under its belly (the head clear of its lowest cells) to walk to the ramp's foot; a lift's well under its hatch is
  // open to step into, onto the platform (sim/ship_lift.h: jump or use it to ride up)
  if (l.y + 1.85 < fp.lo.y) return;
  if (landed && shipRealm == REALM_SHIP) {
    const ShipLift lift = shipLiftOf(lv);
    if (lift.has && std::fabs((float)q.x - lift.centre.x) <= lift.half && std::fabs((float)q.z - lift.centre.z) <= lift.half) return;
  }
  if (std::fabs(l.x) >= body || l.z <= fp.lo.z || l.z >= fp.hi.z || l.y < -0.6) return;
  const double outX = body - std::fabs(l.x), outF = l.z - fp.lo.z, outB = fp.hi.z - l.z;
  dvec3 n = q;
  if (outX <= outF && outX <= outB) n.x = fp.anchor.x + (l.x < 0 ? -1 : 1) * (body + 0.31);
  else if (outF < outB) n.z = fp.anchor.z + fp.lo.z - 0.31;
  else n.z = fp.anchor.z + fp.hi.z + 0.31;
  const dvec3 w = X.toOuter(n);
  p.pos.x = (float)w.x; p.pos.z = (float)w.z;
}

bool shipRampTop(Level& lv, vec3& at, float& yaw) {
  const ShipFootprint fp = shipFootprint(lv);
  const Ramp r = rampOf(shipLayoutOf(lv), fp, shipPoseOf(lv).mode == FlyMode::Landed, [&lv](dvec3 q, double& oy, double& gy) { return shipOuterGroundAt(lv, q, oy, gy); });
  if (!r.has) return false;
  if (r.belly) { at = vec3((float)((r.x0 + r.x1) * 0.5), (float)r.sill, (float)(r.zHinge + 0.6)); yaw = 0; return true; }   // (on the deck behind the hatch, facing down the ramp: forward)
  if (r.aft) { at = vec3((float)((r.x0 + r.x1) * 0.5), (float)r.sill, (float)(r.zOut - 0.6)); yaw = PI; return true; }   // (facing out aft)
  at = vec3((float)(r.xOut - r.side * 0.6), (float)r.sill, (float)((r.z0 + r.z1) * 0.5));
  yaw = r.side < 0 ? PI * 0.5f : -PI * 0.5f;   // (+yaw turns toward -x: the port flank)
  return true;
}

} // namespace dq
