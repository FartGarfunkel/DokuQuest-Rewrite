// sim/ship_build_hands.cpp — building your ship by hand at the build pad (see ship_build_hands.h).
#include "sim/ship_build_hands.h"
#include "sim/ship_workshop.h"
#include "sim/station_dock.h"
#include "sim/station_kind.h"
#include "sim/controller.h"
#include "sim/gameplay.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/physics.h"
#include "gen/ship_realm.h"
#include "core/registry.h"
#include "sim/ship_paint.h"

namespace dq {

namespace {

bool holding(const Player& p, std::string* module = nullptr, std::string* cut = nullptr) {
  std::string m, c;
  if (p.selected < 0 || p.selected >= (int)p.inv.size() || !shipPartOf(p.inv[(size_t)p.selected], m, c)) return false;
  if (module) *module = m;
  if (cut) *cut = c;
  return true;
}
bool wrench(const Player& p) { return p.selected >= 0 && p.selected < (int)p.inv.size() && p.inv[(size_t)p.selected].id == "ship_wrench"; }
u32 dyeHeld(const Player& p) { return p.selected >= 0 && p.selected < (int)p.inv.size() ? shipDyeColour(p.inv[(size_t)p.selected].id) : 0u; }

} // namespace

bool handBuildHere(Level& lv, const Player& p) {
  const std::string here = stationKeyOfRealm(p.realm);
  if (here.empty() || shipDockedStation(lv) != here) return false;
  ShipBuildSite site;
  if (!stationBuildSite(here, site)) return false;
  const vec3 c((float)site.padCentre.x + 0.5f, p.pos.y, (float)site.padCentre.z + 0.5f);
  return glm::distance(vec3(p.pos.x, p.pos.y, p.pos.z), c) < 34.f;
}

bool handHullToWorld(Level& lv, vec3 hull, vec3& world) {
  std::string st; DockPose pose;
  if (!shipStationPose(lv.info, st, pose)) return false;
  const mat4 R = glm::rotate(mat4(1), pose.yaw, vec3(0, 1, 0)) * glm::rotate(mat4(1), pose.pitch, vec3(1, 0, 0));
  // (the drawn hull's model space: hull space with its middle line on the cell's middle and its deck at the ship realm's)
  world = vec3(0, (float)dimBase(DIM_OVERWORLD), 0) + pose.origin + vec3(R * vec4(hull + vec3(0.5f, (float)SHIP_DECK_Y, 0), 1));
  return true;
}

vec3 shipFacePoint(const ShipAssembly& a, int on, const std::string& face) {
  if (on < 0 || on >= (int)a.spine.size()) return vec3(0);
  const PlacedModule& m = a.spine[(size_t)on];
  const float hw = (float)m.def->halfWidth, roof = (float)m.def->roof, z0 = (float)m.z, z1 = (float)(m.z + m.def->length), zm = (z0 + z1) * 0.5f;
  if (face == "port") return vec3(-hw - 1.5f, roof * 0.5f, zm);
  if (face == "starboard") return vec3(hw + 1.5f, roof * 0.5f, zm);
  if (face == "top") return vec3(0, roof + 1.6f, zm);
  if (face == "belly") return vec3(0, -1.6f, zm);
  if (face == "aft") return vec3(0, roof * 0.5f, z1 + 1.2f);
  if (face == "fore") return vec3(0, roof * 0.5f, z0 - 1.2f);
  return vec3(0, roof * 0.5f, zm);
}

vec3 shipSeamPoint(const ShipAssembly& a, int spineAt) {
  if (a.spine.empty()) return vec3(0);
  const int i = std::clamp(spineAt, 0, (int)a.spine.size() - 1);
  const PlacedModule& m = a.spine[(size_t)i];
  return vec3(0, (float)m.def->roof + 2.2f, (float)m.z);
}

std::vector<HandSnap> handSnaps(Level& lv, const Player& p) {
  std::vector<HandSnap> out;
  if (!handBuildHere(lv, p)) return out;
  ShipAssembly A;
  if (!shipAssemblyOf(lv, A)) return out;
  std::string mod;
  if (holding(p, &mod)) {
    const auto S = shipSnaps(A, mod);
    for (size_t i = 0; i < S.size(); i++) {
      HandSnap h; h.snap = (int)i; h.label = S[i].label;
      const vec3 hp = S[i].spineAt >= 0 ? shipSeamPoint(A, S[i].spineAt) : shipFacePoint(A, S[i].on, S[i].face);
      if (handHullToWorld(lv, hp, h.at)) out.push_back(h);
    }
  } else if (wrench(p) || dyeHeld(p)) {
    const u32 dye = wrench(p) ? 0u : dyeHeld(p);
    for (size_t i = dye ? 0 : 1; i + (dye ? 0 : 1) < A.spine.size(); i++) {   // (the wrench: the cockpit and the engine section stay)
      HandSnap h; h.fitted = !dye; h.paint = dye != 0; h.colour = dye; h.spine = true; h.index = (int)i; h.label = A.spine[i].def->name;
      const PlacedModule& m = A.spine[i];
      if (handHullToWorld(lv, vec3(0, (float)m.def->roof + 2.2f, (float)m.z + (float)m.def->length * 0.5f), h.at)) out.push_back(h);
    }
    for (size_t i = 0; i < A.mounts.size(); i++) {
      HandSnap h; h.fitted = !dye; h.paint = dye != 0; h.colour = dye; h.index = (int)i; h.label = A.mounts[i].def->name;
      if (handHullToWorld(lv, shipFacePoint(A, A.mounts[i].on, A.mounts[i].face), h.at)) out.push_back(h);
    }
  }
  return out;
}

int handSnapLooked(const std::vector<HandSnap>& S, vec3 eye, vec3 dir) {
  int best = -1; float bd = 1e9f;
  const vec3 d = glm::normalize(dir);
  for (size_t i = 0; i < S.size(); i++) {
    const vec3 v = S[i].at - eye;
    const float t = glm::dot(v, d);
    if (t < 0.5f || t > 28.f) continue;
    const float off = glm::length(v - d * t), reach = 1.5f + 0.03f * t;
    if (off > reach) continue;
    const float score = off / reach + t * 0.002f;
    if (score < bd) { bd = score; best = (int)i; }
  }
  return best;
}

bool handSnapPreview(Level& lv, const Player& p, const HandSnap& s, ShipAssembly& out) {
  if (s.paint) {   // (the part as it would look in the dye's colour)
    if (!shipAssemblyOf(lv, out)) return false;
    auto& L = s.spine ? out.spine : out.mounts;
    if (s.index < 0 || s.index >= (int)L.size()) return false;
    char h[8]; snprintf(h, sizeof h, "%06X", s.colour & 0xFFFFFFu);
    L[(size_t)s.index].params["paint"] = std::string(h);
    return true;
  }
  std::string mod, cut;
  if (s.fitted || !holding(p, &mod, &cut)) return false;
  ShipAssembly A;
  if (!shipAssemblyOf(lv, A)) return false;
  const auto S = shipSnaps(A, mod);
  if (s.snap < 0 || s.snap >= (int)S.size()) return false;
  return shipFitted(A, S[(size_t)s.snap], cut, out);
}

bool handBuildUse(Level& lv, Player& p, vec3 eye, vec3 dir, std::string* said) {
  const auto S = handSnaps(lv, p);
  const int k = handSnapLooked(S, eye, dir);
  if (k < 0) return false;
  std::string why, mod;
  bool ok = false;
  if (S[(size_t)k].paint) {
    ok = shipPaintPartOrSend(lv, p, S[(size_t)k].spine, S[(size_t)k].index, p.inv[(size_t)p.selected].id, &why);
    if (said) *said = why;
  } else if (S[(size_t)k].fitted) {
    ok = shipBuilderRemoveOrSend(lv, p, S[(size_t)k].spine, S[(size_t)k].index, &why);
    if (said) *said = ok ? "Took the " + S[(size_t)k].label + " off" : why;
  } else if (holding(p, &mod)) {
    ok = shipBuilderFitOrSend(lv, p, mod, S[(size_t)k].snap, p.selected, &why);
    if (said) *said = ok ? "Fitted on " + S[(size_t)k].label : why;
  }
  if (lv.fx && !lv.isRemote()) {
    if (ok) { lv.fx->sound(S[(size_t)k].paint ? "dye_use" : "anvil_use", S[(size_t)k].at, 12, 0.5f, 1.4f); lv.fx->particles("crit", S[(size_t)k].at, 10); }
    if (said && !said->empty()) lv.fx->message(p.id, *said, ok ? "good" : "");
  }
  return true;   // (looked at a lit place: the use is the builder's either way)
}

bool holoShelfUse(Level& lv, Player& p) {
  auto say = [&](const std::string& t) { if (lv.fx && !lv.isRemote()) lv.fx->message(p.id, t); };
  if (stationKeyOfRealm(p.realm).empty() || shipDockedStation(lv) != stationKeyOfRealm(p.realm)) { say("The shelf lights only while your ship is on this station's build pad"); return true; }
  if (p.sneaking) {   // the next blueprint known made into its part
    const auto known = blueprintsKnown(p);
    if (known.empty()) { say("You know no blueprints yet: the vendor on the left deck sells them"); return true; }
    const int n = (int)known.size(), at = (int)(p.data.value("holoShelfTurn", 0)) % n;
    p.data["holoShelfTurn"] = at + 1;
    std::string why;
    if (shipPartMakeOrSend(lv, p, known[(size_t)at], &why)) { const ShipModuleDef* d = shipModule(known[(size_t)at]); say("Made a " + (d ? d->name : known[(size_t)at]) + " from its blueprint"); }
    else say(why.empty() ? "Not enough materials" : why);
    return true;
  }
  // the next ship part in the bags, after the one in hand, into the hand (swapped with what's there)
  const int n = (int)p.inv.size();
  for (int k = 1; k <= n; k++) {
    const int i = (p.selected + k) % n;
    std::string m, c;
    if (i == p.selected || !shipPartOf(p.inv[(size_t)i], m, c)) continue;
    std::swap(p.inv[(size_t)i], p.inv[(size_t)p.selected]);
    p.equip = 0.4f;   // (the hand takes it up)
    const ShipModuleDef* d = shipModule(m);
    say("In hand: " + (d ? d->name : m) + ". Its places light up on the ship");
    return true;
  }
  say(blueprintsKnown(p).empty() ? "No ship parts in your bags" : "No ship parts in your bags: crouch and use the shelf to make one from a blueprint");
  return true;
}

bool paintRackUse(Level& lv, Player& p) {
  std::string said;
  if (stationKeyOfRealm(p.realm).empty() || shipDockedStation(lv) != stationKeyOfRealm(p.realm)) said = "The paint rack works on your ship while it's on this station's build pad";
  else shipPaintNextOrSend(lv, p, &said);
  if (lv.fx && !lv.isRemote() && !said.empty()) lv.fx->message(p.id, said);
  return true;
}

void registerHandBuilder() {
  static bool done = false;
  if (done) return;
  done = true;
  // a ship part or the wrench in hand at the build pad: fitted where you look, or taken off (before the item's own use)
  hooks().useItem.push_back([](PlayerController& pc, ItemStack& held, const ItemDef& def, bool repeat) {
    if (repeat || (def.key != "ship_part" && def.key != "ship_wrench" && !shipDyeColour(def.key)) || !handBuildHere(pc.lv, pc.p)) return false;
    const vec3 eye = vec3(pc.p.pos.x, pc.p.pos.y + pc.p.eye, pc.p.pos.z);
    if (!handBuildUse(pc.lv, pc.p, eye, lookVector(pc.p.yaw, pc.p.pitch))) return false;
    pc.swingArm();
    return true;
  });
  // the holo shelf by the pad
  hooks().useBlock.push_back([](PlayerController& pc, const RayHit& hit, ItemStack*, const ItemDef*) {
    if (reg().block(hit.id).has("paintRack")) { pc.swingArm(); paintRackUse(pc.lv, pc.p); return true; }
    if (!reg().block(hit.id).has("holoShelf")) return false;
    pc.swingArm();
    holoShelfUse(pc.lv, pc.p);
    return true;
  });
}

} // namespace dq
