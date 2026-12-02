// sim/ship_lift.cpp — see ship_lift.h.
#include "sim/ship_lift.h"
#include "sim/ship_fly.h"
#include "sim/content.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/ship_modules.h"
#include "sim/ship_builder.h"
#include "core/registry.h"
#include "gen/ship_realm.h"
#include "world/dims.h"
#include <map>

namespace dq {
namespace {

struct Ride { float t = 0; int dir = 0; float ground = 0; };   // t: 0 on the ground, 1 at the deck; dir +1 up, -1 down
std::map<u32, Ride> g_rides;
float g_at = -1.f;
constexpr float RIDE_S = 2.4f;   // (a ride's length, either way)

bool hatchOpen(World& w, ivec3 h) { return (w.getMeta(h.x, h.y, h.z) & 4) != 0; }
void setHatch(World& w, ivec3 h, bool open) {
  const BlockId b = w.getBlock(h.x, h.y, h.z);
  if (!b || !reg().block(b).has("trapdoor")) return;
  const u8 m = w.getMeta(h.x, h.y, h.z);
  const u8 want = open ? (u8)(m | 4) : (u8)(m & ~4);
  if (want != m) w.setBlock(h.x, h.y, h.z, b, want, SetFlags::Urgent);
}

// the hatch opened or shut for a ride: here, and a guest's on the host as well (sim/content.cpp)
void hatchFor(Level& lv, Player& p, World& w, ivec3 h, bool open) {
  setHatch(w, h, open);
  if (lv.isRemote()) contentAction(lv, p, "shipHatch", json{{"open", open}});
}

} // namespace

void shipLiftHatchAct(Level& lv, Player& p, bool open) {
  if (p.realm != REALM_SHIP) return;
  const ShipLift L = shipLiftOf(lv);
  if (!L.has || std::fabs(p.pos.x - L.centre.x) > 6 || std::fabs(p.pos.z - L.centre.z) > 6) return;
  setHatch(lv.world(REALM_SHIP), L.hatch, open);
}

ShipLift shipLiftOf(Level& lv) {
  ShipLift L;
  ShipAssembly a;
  if (!shipAssemblyOf(lv, a)) return L;
  for (const PlacedModule& m : a.mounts) {
    if (!m.def || m.def->kind != "lift" || m.on < 0 || m.on >= (int)a.spine.size()) continue;
    const int hz = a.spine[(size_t)m.on].z;
    const json at = m.params.value("at", json::array());
    const float x = at.size() >= 2 ? at[0].get<float>() : 0.f, z = (float)hz + (at.size() >= 2 ? at[1].get<float>() : 4.f);
    const int base = dimBase(DIM_OVERWORLD);
    L.has = true;
    L.centre = vec3(x + 0.5f, (float)(base + SHIP_DECK_Y), z);   // (hull x to the world's cells: +0.5)
    L.half = m.params.value("size", 2.4f) * 0.5f;
    L.hatch = ivec3((int)std::floor(x + 0.5f), base + SHIP_DECK_Y - 1, (int)std::floor(z));
    break;
  }
  return L;
}

bool shipLiftGround(Level& lv, const ShipLift& L, float& groundTop) {
  if (!L.has) return false;
  {   // landed in a world by free flight (sim/ship_fly.h): its ground is the legs' foot; flying: none in reach
    const ShipPose& s = shipPoseOf(lv);
    if (s.mode == FlyMode::Landed) { groundTop = (float)shipFootprint(lv).anchor.y; return true; }
    if (s.mode != FlyMode::Orbit) return false;
  }
  World& w = lv.world(REALM_SHIP);
  const int x = (int)std::floor(L.centre.x), z = (int)std::floor(L.centre.z);
  for (int y = L.hatch.y - 2; y >= L.hatch.y - 5; y--) {   // (the belly's well: the ground within a few blocks under the deck)
    const BlockId b = w.getBlock(x, y, z);
    if (b && reg().tSolid[b]) { groundTop = (float)(y + 1); return true; }
  }
  return false;
}

bool shipLiftRide(Level& lv, Player& p, const PlayerInput& in, float dt) {
  if (p.realm != REALM_SHIP) { g_rides.erase(p.id); return false; }
  auto it = g_rides.find(p.id);
  // (the lift looked up when it could matter: a ride under way, a jump or a crouch, or now and then for an opened hatch)
  static int every = 0;
  const bool look = it != g_rides.end() || in.jump || in.sneak || in.usePressed || (++every % 8) == 0;
  const ShipLift L = look ? shipLiftOf(lv) : ShipLift{};
  World& w = lv.world(REALM_SHIP);
  const float deck = L.centre.y;
  if (it == g_rides.end()) {
    if (!L.has) return false;
    float ground;
    if (!shipLiftGround(lv, L, ground)) return false;
    const bool over = std::fabs(p.pos.x - L.centre.x) <= L.half && std::fabs(p.pos.z - L.centre.z) <= L.half;
    if (!over) return false;   // (standing by height, not onGround: the ship realm's own footing)
    Ride r; r.ground = ground;
    if (in.jump && std::fabs(p.pos.y - ground) < 0.6f) { r.t = 0; r.dir = 1; }                        // (on the platform: up)
    else if ((in.sneak || in.usePressed || hatchOpen(w, L.hatch)) && std::fabs(p.pos.y - deck) < 0.6f && (int)std::floor(p.pos.x) == L.hatch.x && (int)std::floor(p.pos.z) == L.hatch.z) { r.t = 1; r.dir = -1; }   // (on the hatch, crouching or using it: down)
    else return false;
    it = g_rides.emplace(p.id, r).first;
    hatchFor(lv, p, w, L.hatch, true);
    if (lv.fx) lv.fx->sound("piston", p.pos, 16, 0.5f, 0.8f);
  }
  Ride& r = it->second;
  r.t = std::clamp(r.t + (float)r.dir * dt / RIDE_S, 0.f, 1.f);
  const float e = r.t * r.t * (3 - 2 * r.t);
  p.pos.x += (L.centre.x - p.pos.x) * std::min(1.f, dt * 4.f);   // (drawn to the platform's middle)
  p.pos.z += (L.centre.z - p.pos.z) * std::min(1.f, dt * 4.f);
  p.pos.y = r.ground + (deck - r.ground) * e;
  p.prevPos = p.pos; p.vel = vec3(0); p.fallDist = 0; p.hasFallStart = false; p.onGround = true;
  g_at = r.t;
  if ((r.dir > 0 && r.t >= 1.f) || (r.dir < 0 && r.t <= 0.f)) {   // (arrived: the hatch shuts behind them)
    p.pos.y = r.dir > 0 ? deck : r.ground;
    hatchFor(lv, p, w, L.hatch, false);
    g_rides.erase(it);
    if (g_rides.empty()) g_at = -1.f;
    return true;
  }
  return true;
}

float shipLiftAt() { return g_at; }

} // namespace dq
