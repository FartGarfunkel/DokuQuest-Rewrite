// sim/carriage.cpp — a carriage pulled by a tamed horse, donkey or mule (sim/vehicles.h: carriageHitch and the rest).
// The horse stands in the shafts with two ropes from its collar to the carriage's front. The ropes pull when they are taut
// (HITCH_ROPE) and the shafts push when the horse backs (HITCH_SHAFT); in between the carriage rolls nowhere. It turns about
// its back axle, a wagon's way, so it comes round behind the horse. The driver on the front bench drives the horse
// (Creature::hitchIn); with no horse the bench drives nothing, and someone walking into it only shoves it a little.
#include "sim/vehicles.h"
#include "sim/creature.h"
#include "sim/player.h"
#include "sim/level.h"
#include "core/registry.h"
#include <cmath>
#include <random>

namespace dq {

namespace {
constexpr float FRONT = 1.25f;    // the carriage's front (where the ropes are made fast), local -z from its middle
constexpr float BACK_AXLE = 0.54f;
constexpr float COLLAR = 0.55f;   // the horse's collar, ahead of its middle
constexpr float SNAP = 6.f;       // further than this from the carriage, the ropes have come off

bool pulls(const std::string& type) { return type == "horse" || type == "donkey" || type == "mule"; }
vec2 fwdOf(float yaw) { return vec2(-std::sin(yaw), -std::cos(yaw)); }
vec2 xz(vec3 v) { return vec2(v.x, v.z); }
vec2 frontOf(const Boat& c) { return xz(c.pos) + fwdOf(c.yaw) * FRONT; }
vec2 collarOf(const Entity& h) { return xz(h.pos) + fwdOf(h.yaw) * COLLAR; }
std::string newUid() { static thread_local std::mt19937 g{std::random_device{}()}; return "h" + std::to_string(g() % 100000000u); }
}  // namespace

Entity* carriageHorse(Level& lv, const Boat& cart) {
  if (!cart.data.is_object() || !cart.data.contains("hitch")) return nullptr;
  Entity* e = lv.entity(cart.data.value("hitchId", 0u));
  if (!e || e->removed || !e->data.is_object() || e->data.value("uid", std::string()) != cart.data.value("hitch", std::string())) return nullptr;
  return e;
}

float carriageHitchGap(Level& lv, const Boat& cart) {
  const Entity* h = carriageHorse(lv, cart);
  return h ? glm::distance(collarOf(*h), frontOf(cart)) : 0.f;
}

void carriageUnhitch(Level& lv, Boat& cart) {
  if (auto* h = dynamic_cast<Creature*>(carriageHorse(lv, cart))) { h->data.erase("hitchTo"); h->hitchIn = Creature::HitchDrive(); }
  cart.data.erase("hitch"); cart.data.erase("hitchId");
}

bool carriageHitch(Level& lv, Boat& cart, Entity& horse) {
  auto* c = dynamic_cast<Creature*>(&horse);
  if (cart.kind != "carriage" || !c || c->removed || !c->alive() || c->ghost || !c->tamed || c->riddenBy || !pulls(c->type)) return false;
  if (!c->data.is_object()) c->data = json::object();
  if (c->data.contains("hitchTo")) return false;   // (already pulling one)
  if (cart.data.contains("hitch")) carriageUnhitch(lv, cart);
  if (c->data.value("uid", std::string()).empty()) c->data["uid"] = newUid();
  cart.ensureUid();
  cart.data["hitch"] = c->data["uid"]; cart.data["hitchId"] = c->id;
  c->data["hitchTo"] = cart.uid;
  c->stay = false; c->sitting = c->sleeping = false;
  // into the shafts: facing the way the carriage faces, its collar between the ropes' reach and the shafts'
  const vec2 f = fwdOf(cart.yaw), at = frontOf(cart) + f * ((HITCH_ROPE + HITCH_SHAFT) * 0.5f - COLLAR);
  c->yaw = c->bodyYaw = cart.yaw;
  c->pos = vec3(at.x, cart.pos.y + 0.05f, at.y); c->vel = vec3(0);
  return true;
}

namespace {
// the carriage a horse is hitched to (its id kept in the horse's data as a hint; found again by the carriage's own id)
Boat* cartOf(Level& lv, Creature& h) {
  const std::string uid = h.data.value("hitchTo", std::string());
  if (uid.empty()) return nullptr;
  if (auto* c = dynamic_cast<Boat*>(lv.entity(h.data.value("hitchCart", 0u)))) if (!c->removed && c->uid == uid) return c;
  for (auto& e : lv.entities())
    if (auto* c = dynamic_cast<Boat*>(e.get()); c && !c->removed && c->uid == uid) { h.data["hitchCart"] = c->id; return c; }
  return nullptr;
}
}  // namespace

// The carriage's own tick: the driver's word to the horse, and a carriage with no horse (it drives nothing; a shove rolls it
// a little). Where a hitched one goes is the horse's doing: carriageFollow, straight after the horse's step.
void carriageStep(Level& lv, Boat& cart, float dt) {
  if (dt <= 0) return;
  Entity* he = carriageHorse(lv, cart);
  // a hitch that's lost its horse (after loading: find it again by its own id; gone for good: the ropes come off)
  if (!he && cart.data.is_object() && cart.data.contains("hitch")) {
    const std::string uid = cart.data.value("hitch", std::string());
    for (auto& e : lv.entities())
      if (!e->removed && e->realm == cart.realm && e->data.is_object() && e->data.value("uid", std::string()) == uid) { cart.data["hitchId"] = e->id; he = e.get(); break; }
  }
  auto* h = dynamic_cast<Creature*>(he);
  if (h && (!h->alive() || h->realm != cart.realm || glm::distance(collarOf(*h), frontOf(cart)) > SNAP)) { carriageUnhitch(lv, cart); h = nullptr; }
  if (!h) {
    const vec2 f = fwdOf(cart.yaw);
    cart.vel.x = cart.push.x; cart.vel.z = cart.push.y;
    cart.push *= std::max(0.f, 1 - dt * 3);
    cart.speed = glm::dot(cart.push, f);
    return;
  }
  cart.vel.x = cart.vel.z = 0;
  // the driver on the front bench drives the horse
  if (cart.riders[0]) {
    h->hitchIn.fwd = cart.inp.mz < -0.3f ? 1.f : cart.inp.mz > 0.3f ? -1.f : 0.f;
    h->hitchIn.turn = -cart.inp.mx;
    h->hitchIn.sprint = cart.inp.sprint;
    h->hitchIn.until = h->age + 0.3f;
  }
}

// Straight after the horse's step: the ropes taut, or the shafts against it. The front goes to their reach and the back
// axle follows it in (it comes round behind the horse); what's in the carriage's way holds the horse back in turn.
void carriageFollow(Level& lv, Creature& h, float dt) {
  if (dt <= 0) return;
  Boat* cp = cartOf(lv, h);
  if (!cp || carriageHorse(lv, *cp) != &h) { h.data.erase("hitchTo"); h.data.erase("hitchCart"); return; }   // (the carriage gone, or another horse in it)
  Boat& cart = *cp;
  const vec2 f = fwdOf(cart.yaw), front = frontOf(cart), collar = collarOf(h), d = collar - front;
  const float gap = glm::length(d);
  const float want = std::clamp(gap, HITCH_SHAFT, HITCH_ROPE);
  if (gap > 1e-4f && std::fabs(want - gap) > 1e-4f) {
    const vec2 front2 = collar - d / gap * want;
    const vec2 back = xz(cart.pos) - f * BACK_AXLE;
    vec2 nf = front2 - back; const float len = glm::length(nf);
    nf = len > 1e-4f ? nf / len : f;
    const vec2 mid2 = front2 - nf * FRONT, mv = mid2 - xz(cart.pos);
    const float vy = cart.vel.y;
    cart.vel = vec3(mv.x / dt, 0, mv.y / dt);
    cart.yaw = std::atan2(-nf.x, -nf.y);
    bool hit = false;
    moveVehicle(lv, cart, dt, &hit);
    cart.vel = vec3(0, vy, 0);
    cart.speed = glm::dot(mv, nf) / dt;
    cart.wheel += cart.speed * dt / 0.38f;
  } else cart.speed = 0;
  // held back (or off) by the carriage where it couldn't follow
  const vec2 d2 = collarOf(h) - frontOf(cart);
  const float g2 = glm::length(d2);
  if (g2 > 1e-4f) {
    const float w2 = std::clamp(g2, HITCH_SHAFT, HITCH_ROPE);
    if (std::fabs(w2 - g2) > 0.01f) { const vec2 sh = d2 / g2 * (w2 - g2); h.pos.x += sh.x; h.pos.z += sh.y; }
  }
}

// A lead used on a carriage: its horse comes out of the shafts onto your lead, or your horse on a lead goes into them
bool carriageLeadUse(Level& lv, Boat& cart, Player& p, ItemStack* held) {
  if (cart.kind != "carriage" || !held || held->id != "lead") return false;
  if (auto* h = dynamic_cast<Creature*>(carriageHorse(lv, cart))) {
    carriageUnhitch(lv, cart);
    h->data["leash"] = p.name;
    if (!p.creative() && --held->n <= 0) *held = ItemStack();
    vehToast(lv, p, "Out of the shafts, on your lead", "good");
    return true;
  }
  Creature* best = nullptr; float bd = 12;
  for (auto& e : lv.entities()) {
    auto* c = dynamic_cast<Creature*>(e.get());
    if (!c || c->removed || c->realm != cart.realm || !pulls(c->type) || !c->data.is_object() || c->data.value("leash", json()) != json(p.name)) continue;
    const float d = glm::distance(c->pos, cart.pos);
    if (d < bd) { bd = d; best = c; }
  }
  if (!best) { vehToast(lv, p, "Lead your tamed horse, donkey or mule here to put it in the shafts"); return true; }
  best->data.erase("leash");
  if (!carriageHitch(lv, cart, *best)) { best->data["leash"] = p.name; vehToast(lv, p, "Only a tamed horse, donkey or mule of yours pulls a carriage"); return true; }
  dropItem(lv, best->realm, ItemStack("lead", 1), best->pos + vec3(0, best->h * 0.6f, 0), true);   // (its lead, off it)
  vehToast(lv, p, "In the shafts: sit on the front bench and drive", "good");
  return true;
}

// a carriage set down beside your tamed horse (donkey, mule): it hitches itself
bool carriageAutoHitch(Level& lv, Boat& cart, Player& p) {
  Creature* best = nullptr; float bd = 6;
  for (auto& e : lv.entities()) {
    auto* c = dynamic_cast<Creature*>(e.get());
    if (!c || c->removed || c->realm != cart.realm || !pulls(c->type) || !c->tamed || c->owner != p.name || c->riddenBy) continue;
    if (c->data.is_object() && c->data.contains("hitchTo")) continue;
    const float d = glm::distance(c->pos, cart.pos);
    if (d < bd) { bd = d; best = c; }
  }
  if (!best || !carriageHitch(lv, cart, *best)) return false;
  if (best->data.is_object() && best->data.contains("leash")) { best->data.erase("leash"); dropItem(lv, best->realm, ItemStack("lead", 1), best->pos + vec3(0, best->h * 0.6f, 0), true); }
  vehToast(lv, p, "Hitched: sit on the front bench and drive", "good");
  return true;
}

} // namespace dq
