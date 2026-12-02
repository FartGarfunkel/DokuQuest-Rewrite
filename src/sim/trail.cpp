// sim/trail.cpp — see trail.h. The guardians wake in their arenas like the Moon's warden in its observatory (someone steps
// into the circle), fight with the boss kits (sim/boss_brains.cpp; the Rift-Crowned with his own, sim/rift.cpp), go back to
// sleep when everyone has left, and once beaten stay beaten.
#include "sim/trail.h"
#include "sim/ship.h"
#include "sim/player.h"
#include "sim/creature.h"
#include "sim/mob_combat.h"
#include "sim/endstory.h"
#include "sim/events.h"
#include "sim/commands.h"
#include "sim/content.h"
#include "gen/space_bodies.h"
#include "gen/generator.h"
#include "core/registry.h"
#include "core/tech_modules.h"
#include "world/world.h"
#include "world/land.h"
#include "world/dims.h"
#include "common/noise.h"
#include <algorithm>
#include <cstdlib>
#include <cmath>
#include <map>

namespace dq {

namespace {

const char* const ORDINAL[11] = {"", "first", "second", "third", "fourth", "fifth", "sixth", "seventh", "eighth", "ninth", "tenth"};
const char* const GUARD_NAME[11] = {"", "the Dune Maw", "the Hollow Mother", "the Forge Titan", "the Swarm Mother", "the Bloom Queen",
                                    "the Geode Choir", "the Pale Colossus", "the Lantern Stalker", "the Starheart Engine", "the Rift-Crowned"};
// the suit's answer to the next band's danger, each guardian's (the tech tables' families; core/tech_modules.h)
const char* const SUIT_FAMILY[11] = {"", "insulation", "thermal", "hazard", "shield", "breather", "hazard", "insulation", "thermal", "shield", "life"};

json& ship(Level& lv) { json& d = lv.info.data["ship"]; if (!d.is_object()) d = json::object(); return d; }
bool flag(const json& o, const char* k) { auto it = o.find(k); return it != o.end() && !it->is_null() && *it != false && *it != 0 && *it != ""; }
int jnum(const json& o, const char* k, int d = 0) { return o.is_object() && o.contains(k) && o[k].is_number() ? o[k].get<int>() : d; }
json& sub(json& o, const char* k) { json& s = o[k]; if (!s.is_object()) s = json::object(); return s; }
void riftChangedEv(Level& lv) { if (lv.events) lv.events->emit("riftChanged", json::array({riftRec(lv)})); }
void tell(Level& lv, u32 id, const std::string& m, const char* tone = "info") { if (lv.fx) lv.fx->message(id, m, tone); }
void tellAll(Level& lv, const std::string& m, const char* tone = "info") {
  if (!lv.fx) return;
  for (auto& e : lv.entities()) if (e && !e->removed && e->isPlayer()) lv.fx->message(e->id, m, tone);
}
void drop(Level& lv, int realm, const ItemStack& s, vec3 at) { if (!s.empty() && reg().item(s.id)) dropItem(lv, realm, s, at, true); }
bool carries(const Player& p, const std::string& id) {
  for (auto* v : {&p.inv, &p.offhand, &p.back}) for (const auto& s : *v) if (s.id == id && s.n > 0) return true;
  return false;
}
// the colours' words
std::string colourWord(const std::string& c) { return c == "red" ? "red" : c == "green" ? "green" : c == "blue" ? "blue" : c == "violet" ? "violet" : "amber"; }

}  // namespace

json& trailRec(Level& lv) { json& t = lv.info.data["trail"]; if (!t.is_object()) t = json::object(); return t; }
const TrailPlan& trailPlanOf(Level& lv) {
  const json& t = trailRec(lv);
  if (t.contains("plan") && !trailPlanPinned((i32)lv.info.seed)) setTrailPlan(t["plan"]);   // (read once: it never changes after)
  return trailPlan((i32)lv.info.seed);
}
void trailEnsure(Level& lv) {
  if (lv.isRemote()) { trailPlanOf(lv); return; }
  json& T = trailRec(lv);
  if (!T.contains("plan") || TrailPlan::fromJson(T["plan"]).seed != (i32)lv.info.seed) {
    const TrailPlan P = trailPlanMake((i32)lv.info.seed);
    if (P.ok()) T["plan"] = P.toJson();
  }
  setTrailPlan(T.value("plan", json()));
  if (!T.contains("pre")) {   // (once: an older save's fragments, given at home, stay given)
    const json& R = riftRec(lv);
    const bool sealed = flag(R, "sealed");
    T["pre"] = sealed ? TRAIL_SYSTEMS : std::clamp(jnum(R, "frags"), 0, TRAIL_SYSTEMS);
    if (sealed) T["sealed"] = true;
    T["v"] = 1;
  }
}
int trailPre(Level& lv) { return std::clamp(jnum(trailRec(lv), "pre"), 0, TRAIL_SYSTEMS); }
bool trailFallen(Level& lv, int k) { const json& T = trailRec(lv); return T.contains("down") && T["down"].is_object() && T["down"].contains(std::to_string(k)); }
int trailNext(Level& lv) { for (int k = 1; k <= TRAIL_CENTRE; k++) if (!trailFallen(lv, k)) return k; return TRAIL_CENTRE + 1; }
bool trailGivesFragment(Level& lv, int k) {
  const json& T = trailRec(lv);
  if (flag(T, "sealed") || flag(riftRec(lv), "sealed")) return false;
  if (k == TRAIL_CENTRE) return true;
  return k > trailPre(lv);
}
std::vector<std::string> trailPlansKnown(Level& lv) {
  std::vector<std::string> out;
  const json& T = trailRec(lv);
  if (T.contains("plans") && T["plans"].is_array()) for (const json& p : T["plans"]) if (p.is_string()) out.push_back(p.get<std::string>());
  return out;
}
bool trailPlanKnown(Level& lv, const std::string& d) { const auto k = trailPlansKnown(lv); return std::find(k.begin(), k.end(), d) != k.end(); }
bool trailWellOpen(Level& lv, int k) { const json& T = trailRec(lv); return k >= 1 && k < TRAIL_SYSTEMS && T.contains("wells") && T["wells"].is_object() && T["wells"].contains(std::to_string(k)); }
std::string trailStepName(int k) { return std::string("the ") + ORDINAL[std::clamp(k, 0, 10)] + " fragment"; }
std::string trailGuardianName(int k) { return GUARD_NAME[std::clamp(k, 0, 10)]; }

void trailGuardianFell(Level& lv, int k, int realm, vec3 at) {
  if (lv.isRemote() || k < 1 || k > TRAIL_CENTRE) return;
  json& T = trailRec(lv);
  const TrailPlan& P = trailPlanOf(lv);
  const TrailStep* S = P.step(k);
  const std::string ks = std::to_string(k);
  const bool first = !trailFallen(lv, k);
  sub(T, "down")[ks] = lv.info.day;
  const vec3 up = at + vec3(0, 1, 0);
  // the fragment (once a world), or what stands in for one given long ago
  if (first && trailGivesFragment(lv, k) && !sub(T, "dropped").contains(ks)) {
    sub(T, "dropped")[ks] = 1;
    drop(lv, realm, ItemStack("realm_fragment", 1), up);
    tellAll(lv, "A Realm Fragment falls from " + trailGuardianName(k) + ": " + trailStepName(k) + ". Set it in the Rift Compass, or hold it up to the rift in the square.", "epic");
  } else {
    const bool sealedNow = flag(T, "sealed") || flag(riftRec(lv), "sealed");   // (the next turning: shardglass where a fragment would be)
    drop(lv, realm, sealedNow ? ItemStack("shardglass", k == TRAIL_CENTRE ? 12 : 4) : ItemStack("rift_crystal", k == TRAIL_CENTRE ? 8 : 3), up);
    if (first) tellAll(lv, flag(T, "sealed") || flag(riftRec(lv), "sealed")
                             ? trailGuardianName(k) + " is beaten. Where its fragment would have been, only shardglass: the rift is sealed, and this is another turning."
                             : trailGuardianName(k) + " is beaten. Its fragment was given long ago, at home: it leaves rift crystals.", "rare");
  }
  if (!first) return;
  drop(lv, realm, ItemStack("heart_crystal", 1), up);
  {   // a suit upgrade for the next band's danger (blueprint-class tech: the tech tables' own)
    const char* cls = k <= 2 ? "b" : k <= 6 ? "a" : "s";
    const std::string tmpl = std::string(SUIT_FAMILY[k]) + "_" + cls;
    if (techTemplate(tmpl)) drop(lv, realm, techModuleStack(techModuleId(tmpl, hash32((i32)lv.info.seed, k, 0x5017, 1))), up);
  }
  // its drive's pattern: every fabricator of the world's knows it now
  if (S && !S->opens.empty() && !trailPlanKnown(lv, S->opens)) {
    json& pl = T["plans"]; if (!pl.is_array()) pl = json::array();
    pl.push_back(S->opens);
    const std::string what = S->opens == "heart" ? "It reaches the Centre from anywhere in the last band." :
                             "It opens the " + colourWord(S->opens == "ember" ? "red" : S->opens == "verdant" ? "green" : S->opens == "azure" ? "blue" : "violet") + " stars to the jump coil.";
    tellAll(lv, "Its fall leaves a pattern in the ship's fabricator: " + trailDriveName(S->opens) + ". " + what + " Fit it on the drive core.", "epic");
  }
  // its well
  if (k < TRAIL_SYSTEMS) {
    sub(T, "wells")[ks] = lv.info.day;
    tellAll(lv, "The fragment's going tunes a rift well in this system: the ship's charts show it, a way to the next band in toward the core.", "rare");
  }
  if (k == TRAIL_CENTRE)
    tellAll(lv, "The Rift-Crowned reels. The tenth fragment falls from his crown and he tears his way back into his realm. Set it, and follow.", "epic");
  // an echo in the record of everyone who stood in the arena
  std::vector<Player*> near;   // (gathered first: what follows may add to the entities)
  for (auto& e : lv.entities()) if (e && !e->removed && e->isPlayer() && e->realm == realm && glm::distance(e->pos, at) <= 64) near.push_back(static_cast<Player*>(e.get()));
  for (Player* pp : near) {
    Player& p = *pp;
    json& tr = p.stats["trail"]; if (!tr.is_object()) tr = json::object();
    json& ec = tr["echo"]; if (!ec.is_object()) ec = json::object();
    if (!ec.contains(ks)) ec[ks] = lv.info.day;
    grantXP(lv, p, 120 + 40 * k, at);
    // a corvette part's blueprint from the great ones (the workshop builds it now: sim/ship_workshop.cpp), each player's own
    static const std::map<int, const char*> PART = {{3, "turret_cannon"}, {5, "shield_dome"}, {7, "generator_reactor"}, {9, "scanner_radome"}};
    if (auto pt = PART.find(k); pt != PART.end()) {
      json& B = p.data["blueprints"]; if (!B.is_array()) B = json::array();
      bool has = false; for (const json& b : B) has |= b == pt->second;
      if (!has) { B.push_back(pt->second); tell(lv, p.id, "Among what it leaves, a ship part's blueprint: the station workshops can build it for you now.", "rare"); }
    }
  }
  if (lv.events) lv.events->emit("trailChanged", json::array({k}));
}

// ---- the ship -------------------------------------------------------------------------------------------------------
std::vector<std::string> shipDrivesFitted(Level& lv) {
  std::vector<std::string> out;
  const json& s = ship(lv);
  if (s.contains("drives") && s["drives"].is_array()) for (const json& d : s["drives"]) if (d.is_string()) out.push_back(d.get<std::string>());
  return out;
}
bool shipDriveFitted(Level& lv, const std::string& d) { const auto f = shipDrivesFitted(lv); return std::find(f.begin(), f.end(), d) != f.end(); }
bool trailIsDrive(const std::string& id) { const ItemDef* d = reg().item(id); return d && !d->str("starDrive").empty(); }
bool trailFitDrive(Level& lv, Player& p) {
  const ItemDef* d = !p.held().empty() ? reg().item(p.held().id) : nullptr;
  const std::string drive = d ? d->str("starDrive") : "";
  if (drive.empty()) return false;
  if (p.realm != REALM_SHIP) { tell(lv, p.id, "It fits only your own ship's drive core"); return false; }
  if (shipRepairsDone(lv) < shipRepairNo("jump")) { tell(lv, p.id, "The jump coil must be mended before a drive can go on it"); return false; }
  if (shipDriveFitted(lv, drive)) { tell(lv, p.id, "The drive core carries " + trailDriveName(drive) + " already"); return false; }
  json& D = ship(lv)["drives"]; if (!D.is_array()) D = json::array();
  D.push_back(drive);
  if (!p.creative()) { p.held().n--; if (p.held().n <= 0) p.held().clear(); }
  std::string what = drive == "heart" ? "the Centre is open to the jump coil from the last band" : "the " + colourWord(drive == "ember" ? "red" : drive == "verdant" ? "green" : drive == "azure" ? "blue" : "violet") + " stars are open to the jump coil";
  tell(lv, p.id, trailDriveName(drive).substr(4) + " is fitted to the drive core: " + what, "rare");
  if (lv.fx) lv.fx->sound("ship_repair_done", p.pos, 24);
  return true;
}
bool trailJumpOpen(Level& lv, const GalaxyStar& g, std::string& why) {
  if (g.home || g.nearStar) return true;   // (the Silent Observatory's charts cover home's neighbours, whatever their colour)
  if (g.centre) {
    if (shipDriveFitted(lv, "heart")) return true;
    why = "The Centre: nothing but the Heart Drive can reach it";
    return false;
  }
  const json grec = lv.info.data.is_object() ? lv.info.data.value("galaxy", json::object()) : json::object();
  if (galaxyVisited(grec, g.key)) return true;   // (been there: the coil remembers the way)
  const std::string d = trailDriveOf(g.cls);
  if (d.empty() || shipDriveFitted(lv, d)) return true;
  why = "A " + colourWord(g.cls) + " star: the jump coil needs " + trailDriveName(d) + " for it";
  return false;
}

namespace {
// a jump of the trail's own (a well's, or the Heart Drive's): to `star`, past the drive's reach
bool specialJump(Level& lv, const std::string& star, const std::string& kind, int fuel, float seconds, NavDest& d) {
  const i32 seed = (i32)lv.info.seed;
  GalaxyStar hs, g;
  if (!galaxyStar(seed, shipStarKey(lv), hs) || !galaxyStar(seed, star, g)) return false;
  const StarSystem* S = starSystem(g.key);
  if (!S || S->worlds.empty()) return false;
  d = NavDest();
  d.key = S->worlds[0]; d.starKey = g.key; d.cls = g.cls; d.coreLy = g.coreLy(); d.ly = glm::distance(g.pos, hs.pos);
  const json grec = lv.info.data.is_object() ? lv.info.data.value("galaxy", json::object()) : json::object();
  d.visited = galaxyVisited(grec, g.key);
  if (const BodyCard* b = bodyCard(d.key)) { d.name = b->name; d.notes = b->notes; d.tier = b->tier; d.gravity = b->gravity; d.air = b->air; d.tempDay = b->tempDay; d.tempNight = b->tempNight; d.rad = b->rad; }
  d.star = S->name + ", " + S->star;
  d.kind = kind + ", " + std::to_string((int)std::lround(d.ly)) + " light-years: " + std::to_string(S->worlds.size()) + " worlds" + (S->station ? " and a station" : "");
  d.jump = true; d.cost = fuel; d.costBack = 0; d.seconds = seconds;
  const int have = shipFuel(lv);
  if (shipInTransit(lv)) d.why = "Under way (or call the trip off)";
  else if (shipRepairsDone(lv) < shipRepairNo("jump")) d.why = "The jump coil must be mended";
  else {
    std::string below;
    for (auto& e : lv.entities()) if (e && !e->removed && e->isPlayer() && e->realm != REALM_SHIP && !static_cast<Player*>(e.get())->dead) { below = static_cast<Player*>(e.get())->name; break; }
    if (!below.empty()) d.why = below + " is still down on the world below";
    else if (have < d.cost) d.why = "Not enough fuel: " + std::to_string(d.cost) + " cells needed, the tank holds " + std::to_string(have);
    else d.can = true;
  }
  return true;
}
void put(std::vector<NavDest>& out, const NavDest& d) {
  for (NavDest& o : out) if (o.key == d.key) { o = d; return; }
  out.push_back(d);
}
}  // namespace

void trailNavDests(Level& lv, std::vector<NavDest>& out) {
  const TrailPlan& P = trailPlanOf(lv);
  if (!P.ok()) return;
  const std::string here = shipStarKey(lv);
  for (int k = 1; k < TRAIL_SYSTEMS; k++) {
    if (!trailWellOpen(lv, k)) continue;
    const TrailStep& S = *P.step(k);
    NavDest d;
    if (here == S.star && specialJump(lv, S.arrival, "the rift well, in toward the core", 0, 30, d)) put(out, d);
    else if (here == S.arrival && specialJump(lv, S.star, "the rift well, back out to " + trailStepName(k) + "'s star", 0, 30, d)) put(out, d);
  }
  if (shipDriveFitted(lv, "heart")) {
    GalaxyStar hs;
    if (galaxyStar((i32)lv.info.seed, here, hs) && !hs.centre && galaxyBand(hs.coreLy()) >= TRAIL_SYSTEMS) {
      NavDest d;
      if (specialJump(lv, P.step(TRAIL_CENTRE)->star, "the Heart Drive's jump to the Centre", galaxyJumpFuel(500), 60, d)) put(out, d);
    }
  }
}

std::string trailNextHop(Level& lv) {
  const TrailPlan& P = trailPlanOf(lv);
  const int k = trailNext(lv);
  if (!P.ok() || k > TRAIL_CENTRE) return "";
  const std::string here = shipStarKey(lv);
  const TrailStep& S = *P.step(k);
  for (size_t i = 0; i + 1 < S.route.size(); i++) if (S.route[i] == here) return S.route[i + 1];
  if (k > 1 && here == P.step(k - 1)->star) return k == TRAIL_CENTRE ? S.star : P.step(k - 1)->arrival;
  return "";
}

bool trailWayBack(Level& lv, std::string& star, double& ly) {
  const TrailPlan& P = trailPlanOf(lv);
  const int k = trailNext(lv);
  if (!P.ok() || k > TRAIL_SYSTEMS) return false;   // (the Centre: the Heart Drive's jump, from anywhere in the last band)
  const TrailStep& S = *P.step(k);
  const std::string here = shipStarKey(lv);
  if (here == S.star || std::find(S.route.begin(), S.route.end(), here) != S.route.end()) return false;
  if (k > 1 && here == P.step(k - 1)->star) return false;   // (its well leads on)
  const i32 seed = (i32)lv.info.seed;
  GalaxyStar hs, ts;
  if (!galaxyStar(seed, here, hs) || !galaxyStar(seed, S.star, ts)) return false;
  const double reach = shipJumpRange(lv);
  if (reach > 0 && glm::distance(hs.pos, ts.pos) <= reach) return false;   // (it can jump straight there)
  int best = -1; double bestD = 1e18; int nearI = -1; double nearD = 1e18;
  for (size_t i = 0; i < S.route.size(); i++) {
    GalaxyStar g;
    if (!galaxyStar(seed, S.route[i], g)) continue;
    const double d = glm::distance(hs.pos, g.pos);
    if (d < nearD) { nearD = d; nearI = (int)i; }
    if (reach > 0 && d <= reach && (int)i > best) { best = (int)i; bestD = d; }
  }
  if (best < 0) { best = nearI; bestD = nearD; }
  if (best < 0) return false;
  star = S.route[(size_t)best]; ly = bestD;
  return true;
}
std::string trailStarName(const std::string& key) {
  if (key == "home") return "the home sun";
  const StarSystem* SS = starSystem(key);
  return SS && !SS->name.empty() ? SS->name : std::string("a star");
}

bool trailBeamSpot(Level& lv, int realm, vec3& at) {
  const BodyCard* b = bodyOfRealm(realm);
  if (!b || !b->places.is_array()) return false;
  for (const json& pl : b->places) {
    if (pl.value("kind", std::string()) != "arena") continue;
    const int r = pl.value("r", 22);
    // a little outside its circle, on the side toward the world's middle
    const vec2 c((float)pl.value("x", 0), (float)pl.value("z", 0));
    const vec2 dir = glm::length(c) > 1 ? -glm::normalize(c) : vec2(0, 1);
    const vec2 p = c + dir * (float)(r + 10);
    World& w = lv.world(realm);
    const DimGenerator* g = w.gen ? w.gen->forDim(DIM_OVERWORLD) : nullptr;
    at = vec3(p.x + 0.5f, (float)(dimBase(DIM_OVERWORLD) + (g ? g->spawnHeight(ifloor(p.x), ifloor(p.y)) : 160) + 1), p.y + 0.5f);
    return true;
  }
  return false;
}

// ---- the Rift Compass ---------------------------------------------------------------------------------------------
bool trailSetFragment(Level& lv, Player& p, bool atPanel) {
  if (lv.isRemote()) return false;
  if (!atPanel && !carries(p, "rift_compass")) return false;
  ItemStack* frag = nullptr;
  if (!p.held().empty() && p.held().id == "realm_fragment") frag = &p.held();
  else for (auto& s : p.inv) if (s.id == "realm_fragment" && s.n > 0) { frag = &s; break; }
  if (!frag) return false;
  json& R = riftRec(lv);
  if (flag(R, "sealed")) { tell(lv, p.id, "The compass's socket stays dark: the rift is sealed"); return true; }
  if (--frag->n <= 0) frag->clear();
  const int frags = jnum(R, "frags") + 1;
  R["frags"] = frags;
  riftChangedEv(lv);
  if (lv.fx) {
    lv.fx->sound("rift_whisper", p.pos + vec3(0, 1.4f, 0), 16);
    if (R.contains("at") && R["at"].is_array() && R["at"].size() == 3)   // (the tear at home answers it: a violet pulse)
      lv.fx->sound("rift_whisper", vec3(R["at"][0].get<float>(), R["at"][1].get<float>() + 1.5f, R["at"][2].get<float>()), 40);
  }
  if (frags >= RIFT_NEED && jnum(R, "stage") < 3) { riftOpenGate(lv); return true; }
  tell(lv, p.id, "The fragment sinks into the compass's socket. Far away the rift drinks it, and the tear opens a little wider. (" +
                 std::to_string(std::min(frags, RIFT_NEED)) + " of " + std::to_string(RIFT_NEED) + ")", "warn");
  return true;
}

TrailBearing trailBearing(Level& lv, const Player& p) {
  TrailBearing b;
  const TrailPlan& P = trailPlanOf(lv);
  b.brightness = std::min(RIFT_NEED, jnum(riftRec(lv), "frags"));
  if (!P.ok()) return b;
  const int k = trailNext(lv);
  if (k > TRAIL_CENTRE) { b.text = "The compass rests: every fragment's guardian is beaten"; return b; }
  const TrailStep& S = *P.step(k);
  b.ok = true; b.step = k;
  const i32 seed = (i32)lv.info.seed;
  // on its world: the arena
  if (const BodyCard* bc = bodyOfRealm(p.realm); bc && bc->system == S.star && bc->places.is_array())
    for (const json& pl : bc->places) if (pl.value("kind", std::string()) == "arena") {
      const vec3 to((float)pl.value("x", 0) + 0.5f - p.pos.x, 0, (float)pl.value("z", 0) + 0.5f - p.pos.z);
      b.onWorld = true; b.blocks = glm::length(to);
      b.dir = b.blocks > 0.5f ? to / b.blocks : vec3(0, 0, -1);
      b.text = trailGuardianName(k) + "'s arena: " + std::to_string((int)std::lround(b.blocks)) + " blocks";
      b.text[0] = (char)std::toupper((unsigned char)b.text[0]);
      return b;
    }
  GalaxyStar hs, ts;
  if (!galaxyStar(seed, shipStarKey(lv), hs) || !galaxyStar(seed, S.star, ts)) return b;
  if (hs.key == ts.key) {
    b.inSystem = true;
    const StarSystem* SS = starSystem(S.star);
    TrailArena a;
    std::string where = "one of this star's worlds";
    if (SS && trailArenaOf(seed, S.star, trailPlanetsOf(*SS), a)) if (const BodyCard* c = bodyCard(SS->worlds[(size_t)a.world])) where = c->name;
    b.text = "It's here: " + trailStepName(k) + " lies on " + where;
    return b;
  }
  const glm::dvec3 d = ts.pos - hs.pos;
  b.ly = glm::length(d);
  const glm::dvec3 flat(d.x, 0, d.z);
  if (glm::length(flat) > 1e-6) { const glm::dvec3 n = glm::normalize(flat); b.dir = vec3((float)n.x, 0, (float)n.z); }
  const double reach = shipJumpRange(lv);
  std::string way;
  if (k == TRAIL_CENTRE) way = shipDriveFitted(lv, "heart") ? "the Heart Drive will take you" : "only the Heart Drive reaches it";
  else if (reach > 0 && b.ly <= reach) way = "in the drive's reach";
  else {
    // along its route: the next star on the way from here
    int i = -1; for (size_t j = 0; j < S.route.size(); j++) if (S.route[j] == hs.key) i = (int)j;
    way = i >= 0 && i + 1 < (int)S.route.size() ? std::to_string((int)S.route.size() - 1 - i) + " jumps along the guide stars"
        : k > 1 && trailWellOpen(lv, k - 1) && hs.key == P.step(k - 1)->star ? "the rift well here leads on" : std::to_string((int)std::lround(b.ly - reach)) + " light-years beyond your drive";
  }
  b.text = trailStepName(k) + ": " + std::to_string((int)std::lround(b.ly)) + " light-years, " + way;
  // off the guide stars with it out of reach: the needle swings to the way back (the nearest guide star the drive reaches)
  std::string back; double bl = 0;
  if (trailWayBack(lv, back, bl)) {
    GalaxyStar bs;
    if (galaxyStar(seed, back, bs)) {
      const glm::dvec3 d2 = bs.pos - hs.pos, f2(d2.x, 0, d2.z);
      if (glm::length(f2) > 1e-6) { const glm::dvec3 n = glm::normalize(f2); b.dir = vec3((float)n.x, 0, (float)n.z); }
      b.offRoute = true; b.backStar = back; b.backLy = bl;
      b.text = "Off the guide stars: back to " + trailStarName(back) + ", " + std::to_string((int)std::lround(bl)) + " light-years, then on to " + trailStepName(k);
    }
  }
  b.text[0] = (char)std::toupper((unsigned char)b.text[0]);
  return b;
}

// ---- the home world's great foes --------------------------------------------------------------------------------------
void trailGreatFoeReward(Level& lv, int realm, vec3 at, bool firstEver) {
  if (lv.isRemote()) return;
  const vec3 up = at + vec3(0, 1, 0);
  if (firstEver) {
    drop(lv, realm, ItemStack("star_chart", 1), up);
    tellAll(lv, "A star chart falls from it, its margins thick with notes: the fragments the rift wants lie out among the stars, the first a few jumps in toward the core.", "epic");
  }
  drop(lv, realm, ItemStack("rift_crystal", 3), up);
  // a rolled tech module of class A: any of the three (a multitool's, the suit's or the ship's)
  const json& T = trailRec(lv);
  const u64 n = (u64)jnum(T, "foes");
  trailRec(lv)["foes"] = (int)n + 1;
  static const char* TARGETS[3] = {"tool", "suit", "ship"};
  const u64 seed = ((u64)(u32)lv.info.seed << 20) ^ (n * 0x9E3779B97F4A7C15ull) ^ 0xF0E5ull;
  std::string id;
  for (int tries = 0; tries < 6 && id.empty(); tries++) {
    const auto list = techTemplates(TARGETS[(n + tries) % 3]);
    std::vector<const TechTemplate*> a; for (const TechTemplate* t : list) if (t->cls == CLS_A) a.push_back(t);
    if (!a.empty()) id = techModuleId(a[(size_t)((seed >> 8) % a.size())]->key, (u32)(seed ^ (seed >> 32)));
  }
  if (!id.empty()) drop(lv, realm, techModuleStack(id), up);
}

// ---- the system: the guardians in their arenas ----------------------------------------------------------------------
namespace {

struct ArenaHere { int step = 0; vec2 c{0}; int r = 22; std::string guardian; };
bool arenaOn(const BodyCard& b, ArenaHere& a) {
  if (!b.places.is_array()) return false;
  for (const json& pl : b.places) if (pl.value("kind", std::string()) == "arena") {
    a.step = pl.value("step", 0); a.c = vec2((float)pl.value("x", 0) + 0.5f, (float)pl.value("z", 0) + 0.5f); a.r = pl.value("r", 22);
    a.guardian = pl.value("guardian", std::string());
    return a.step > 0 && !a.guardian.empty();
  }
  return false;
}
void clearWards(Level& lv, Entity& g) {   // (its ward crystals go with it: sim/guardian_fight.cpp)
  if (!g.data.contains("gWards") || !g.data["gWards"].is_array()) return;
  World& w = lv.world(g.realm);
  const BlockId ward = reg().blockId("rift_ward");
  for (const json& p : g.data["gWards"]) if (p.is_array() && p.size() == 3 && ward && w.getBlock(p[0].get<int>(), p[1].get<int>(), p[2].get<int>()) == ward) w.setBlock(p[0].get<int>(), p[1].get<int>(), p[2].get<int>(), AIR, 0);
}
int floorAt(World& w, int x, int z) {
  const int base = dimBase(DIM_OVERWORLD);
  if (!w.isLoaded(x, base + 64, z)) return -1;
  const Registry& R = reg();
  for (int y = base + 250; y > base + 2; y--) if (R.tSolid[w.getBlock(x, y, z)] || landInside(w.getDens(x, y, z))) return y + 1;
  return -1;
}

struct TrailSystem : LevelSystem {
  const char* name() const override { return "trail"; }
  double acc = 0;
  std::map<int, u32> awake;        // step -> its guardian's entity
  std::map<int, double> away;      // step -> seconds nobody has been near its awake guardian
  int hDeath = -1;
  Level* L = nullptr;
  explicit TrailSystem(Level& lv) : L(&lv) {
    if (!lv.isRemote()) trailEnsure(lv); else trailPlanOf(lv);
    if (lv.events) hDeath = lv.events->on("mobDeath", [this](const json& a) {
      if (!L || L->isRemote() || !a.is_array() || a.empty() || !a[0].is_object()) return true;
      Entity* e = L->entity(a[0].value("id", 0u));
      if (!e || !e->data.is_object() || !e->data.contains("trailStep")) return true;
      const int k = e->data.value("trailStep", 0);
      clearWards(*L, *e);
      trailGuardianFell(*L, k, e->realm, e->pos);
      awake.erase(k);
      if (k == TRAIL_CENTRE) {   // (he doesn't fall: he tears his way back into his realm, and is gone)
        if (L->fx) { L->fx->sound("rift_open", e->pos + vec3(0, 1, 0), 60); L->fx->sound("rift_boom", e->pos + vec3(0, 1, 0), 90); }
        e->removed = true;
      }
      return true;
    });
  }
  ~TrailSystem() override { if (L && L->events && hDeath >= 0) L->events->off(hDeath); }
  void tick(Level& lv, double dt) override {
    if (lv.isRemote() || (acc += dt) < 1.0) return;
    const double step = acc; acc = 0;
    std::map<int, std::vector<Player*>> byRealm;
    for (auto& e : lv.entities()) if (e && !e->removed && e->isPlayer() && !static_cast<Player*>(e.get())->dead && e->realm >= REALM_FAR0) byRealm[e->realm].push_back(static_cast<Player*>(e.get()));
    std::map<int, bool> seen;
    for (auto& [realm, ps] : byRealm) {
      const BodyCard* b = bodyOfRealm(realm);
      ArenaHere A;
      if (!b || !arenaOn(*b, A)) continue;
      seen[A.step] = true;
      guard(lv, realm, A, ps, step);
    }
    // a guardian whose world nobody is on: back to sleep
    for (auto it = awake.begin(); it != awake.end();) {
      if (seen.count(it->first)) { ++it; continue; }
      if (Entity* e = lv.entity(it->second)) e->removed = true;
      it = awake.erase(it);
    }
  }
  void guard(Level& lv, int realm, const ArenaHere& A, const std::vector<Player*>& ps, double step) {
    World& w = lv.world(realm);
    auto inside = [&](float r) { int n = 0; for (Player* p : ps) if (glm::distance(vec2(p->pos.x, p->pos.z), A.c) < r) n++; return n; };
    // the Centre's floor, for the gateway's foot there (sim/rift.cpp)
    if (A.step == TRAIL_CENTRE && inside((float)A.r + 8) > 0) {
      json& T = trailRec(lv);
      if (!T.contains("centreAt")) {
        const int y = floorAt(w, ifloor(A.c.x), ifloor(A.c.y));
        if (y > 0) { T["centreAt"] = {{"realm", realm}, {"x", A.c.x}, {"y", y}, {"z", A.c.y}}; riftChangedEv(lv); }
      }
    }
    if (trailFallen(lv, A.step)) return;
    Creature* g = nullptr;
    if (auto it = awake.find(A.step); it != awake.end()) {
      Entity* e = lv.entity(it->second);
      if (!e || e->removed || e->realm != realm) awake.erase(it);
      else g = dynamic_cast<Creature*>(e);
    }
    if (!g) {
      const int n = inside((float)A.r);
      if (!n || !creatureType(A.guardian)) return;
      const int y = floorAt(w, ifloor(A.c.x), ifloor(A.c.y));
      if (y < 0) return;
      g = spawnCreature(lv, realm, A.guardian, vec3(A.c.x, (float)y, A.c.y));
      if (!g) return;
      g->data["trailStep"] = A.step;
      g->data["gIntro"] = 3.0f; g->data["gFloor"] = (float)y; g->data["gX"] = A.c.x; g->data["gZ"] = A.c.y; g->data["gR"] = (float)A.r;   // (its coming and its circle: sim/guardian_fight.cpp)
      g->data["inBlock"] = true; g->pos.y = (float)y - g->h - 0.5f; g->prevPos = g->pos;
      g->persistent = true;
      g->maxHp *= 1.f + 0.6f * (float)(n - 1);   // (more of you in its circle: more of it)
      g->hp = g->maxHp;
      awake[A.step] = g->id; away[A.step] = 0;
      std::string nm = trailGuardianName(A.step); nm[0] = (char)std::toupper((unsigned char)nm[0]);
      for (Player* p : ps) if (glm::distance(vec2(p->pos.x, p->pos.z), A.c) < A.r + 24)
        tell(lv, p->id, nm + " wakes in its circle. It keeps " + trailStepName(A.step) + ".", "boss");
      if (lv.fx) lv.fx->sound("rift_open", g->pos + vec3(0, 1, 0), 60);
      return;
    }
    // its leash: never past its circle's edge and a little; left alone half a minute, back to sleep (whole again)
    const vec2 gp(g->pos.x, g->pos.z);
    if (glm::distance(gp, A.c) > A.r + 10 && !g->data.value("inBlock", false)) {
      const int y = floorAt(w, ifloor(A.c.x), ifloor(A.c.y));
      if (y > 0) { g->pos = vec3(A.c.x, (float)y, A.c.y); g->prevPos = g->pos; g->vel = vec3(0); }
    }
    if (inside((float)A.r + 16) > 0) away[A.step] = 0;
    else if ((away[A.step] += step) > 30) { clearWards(lv, *g); g->removed = true; awake.erase(A.step); }
  }
};

}  // namespace

void registerTrail() {
  registerLevelSystem([](Level& lv) -> std::shared_ptr<LevelSystem> { return std::make_shared<TrailSystem>(lv); });
  registerChatCommand("trail", "The fragment trail: status, next (one hop on), arena (down by the arena), enter (into it), slay, collect, give [n], skip <k>, reset", [](CommandSource& src, const std::vector<std::string>& a) -> std::string {
    if (!src.level) return "";
    Level& lv = *src.level; Player* p = src.player;
    const bool commands = lv.info.rules.is_object() ? lv.info.rules.value("commands", true) : true;
    if (!commands && !(p && p->creative())) return "Commands are off in this world";
    const TrailPlan& P = trailPlanOf(lv);
    if (!P.ok()) return "No trail in this galaxy";
    const std::string op = a.empty() ? "status" : a[0];
    const int k = trailNext(lv);
    if (op == "status") {
      std::string s = "Next: " + (k <= TRAIL_CENTRE ? trailStepName(k) + " at " + P.step(k)->star + " (" + P.step(k)->cls + ", band " + std::to_string(P.step(k)->band) + ", " + trailGuardianName(k) + ")" : std::string("none")) +
                      "; fragments given " + std::to_string(jnum(riftRec(lv), "frags")) + ", pre " + std::to_string(trailPre(lv)) + "; drives";
      for (const auto& d : shipDrivesFitted(lv)) s += " " + d;
      if (p) s += "\n" + trailBearing(lv, *p).text;
      return s;
    }
    if (op == "next") {   // the next star on the way (or the well, or the Centre), as the ship's own jump; arriving at once
      if (!p || k > TRAIL_CENTRE) return "Nothing further";
      const std::string here = shipStarKey(lv);
      const TrailStep& S = *P.step(k);
      const std::string to = trailNextHop(lv);
      if (to.empty()) return "The ship isn't on " + trailStepName(k) + "'s way (at " + here + ")";
      const StarSystem* SS = starSystem(to);
      if (!SS || SS->worlds.empty()) return "No such star";
      for (const NavDest& d : navDestinations(lv)) if (d.key == SS->worlds[0] && !d.can) return "Shut: " + d.why;
      NavDest j; if (shipJumpDest(lv, to, j) && !j.can) { bool special = false; for (const NavDest& d : navDestinations(lv)) special |= d.key == SS->worlds[0] && d.can; if (!special) return "Shut: " + j.why; }
      shipDebugFuel(lv, 99);
      if (p->realm != REALM_SHIP) shipDebugBoard(lv, *p);
      if (!shipTravel(lv, *p, SS->worlds[0])) return "The ship didn't set off";
      shipDebugArriveNow(lv);
      return "At " + to + (to == S.star ? ": " + trailStepName(k) + "'s star" : "");
    }
    if (op == "arena") {   // down by the arena of the star the ship is at
      if (!p) return "";
      const StarSystem* SS = starSystem(shipStarKey(lv));
      TrailArena ar;
      if (!SS || !trailArenaOf((i32)lv.info.seed, SS->key, trailPlanetsOf(*SS), ar)) return "No arena at this star";
      const std::string world = SS->worlds[(size_t)ar.world];
      if (shipOrbitKey(lv) != world) {
        if (p->realm != REALM_SHIP) shipDebugBoard(lv, *p);
        shipDebugFuel(lv, 99);
        if (!shipTravel(lv, *p, world)) return "The ship can't get over " + world;
        shipDebugArriveNow(lv);
      }
      shipDebugBeamDown(lv, *p);
      return "Down on " + world + " by the arena (" + std::to_string(ar.x) + ", " + std::to_string(ar.z) + ")";
    }
    if (op == "enter") {   // into the arena on the world you're on: a few steps in from its rim, on its floor
      if (!p) return "";
      const BodyCard* b = bodyOfRealm(p->realm);
      ArenaHere A;
      if (!b || !arenaOn(*b, A)) return "No arena on this world";
      World& w = lv.world(p->realm);
      const vec2 at = A.c + vec2(0, (float)A.r * 0.55f);
      int y = floorAt(w, ifloor(at.x), ifloor(at.y));
      if (y < 0) {   // (its land not made yet: stand where the arena's floor will be, a little over it, and let it come)
        const DimGenerator* g = w.gen ? w.gen->forDim(DIM_OVERWORLD) : nullptr;
        if (!g) return "The arena's land isn't here yet";
        y = dimBase(DIM_OVERWORLD) + g->spawnHeight(ifloor(A.c.x), ifloor(A.c.y)) + 2;
        for (int dz = -1; dz <= 1; dz++) for (int dx = -1; dx <= 1; dx++) w.requestChunk(DIM_OVERWORLD, (ifloor(at.x) >> 4) + dx, (ifloor(at.y) >> 4) + dz, 1000);
      }
      p->pos = vec3(at.x, (float)y + 0.1f, at.y); p->prevPos = p->pos; p->vel = vec3(0); p->yaw = 0;   // (facing its middle, -z)
      return "In " + trailGuardianName(A.step) + "'s circle";
    }
    if (op == "face") {   // turned toward the arena on this world (and stepped back from it a way: "face <blocks>")
      if (!p) return "";
      const BodyCard* b = bodyOfRealm(p->realm);
      ArenaHere A;
      if (!b || !arenaOn(*b, A)) return "No arena on this world";
      if (a.size() > 1) {
        const float back = (float)std::atof(a[1].c_str());
        vec2 d = vec2(p->pos.x, p->pos.z) - A.c; d = glm::length(d) > 0.1f ? glm::normalize(d) : vec2(0, 1);
        const vec2 at = A.c + d * back;
        World& w = lv.world(p->realm);
        const DimGenerator* g = w.gen ? w.gen->forDim(DIM_OVERWORLD) : nullptr;
        int y = floorAt(w, ifloor(at.x), ifloor(at.y));
        if (y < 0 && g) y = dimBase(DIM_OVERWORLD) + g->spawnHeight(ifloor(at.x), ifloor(at.y)) + 1;
        const float up = a.size() > 2 ? (float)std::atof(a[2].c_str()) : 0.f;   // (over it, flying: a look down onto it)
        p->pos = vec3(at.x, (float)y + 0.2f + up, at.y); p->prevPos = p->pos; p->vel = vec3(0);
        if (up > 0 && p->creative()) p->flying = true;
      }
      p->yaw = std::atan2(-(A.c.x - p->pos.x), -(A.c.y - p->pos.z));
      p->pitch = -std::atan2(std::max(0.f, p->pos.y - (float)floorAt(lv.world(p->realm), ifloor(A.c.x), ifloor(A.c.y))) + 2.f, glm::distance(vec2(p->pos.x, p->pos.z), A.c));
      return "Facing " + trailGuardianName(A.step) + "'s arena";
    }
    if (op == "collect") {   // what lies near you picked up (the fragment into your hand)
      if (!p) return "";
      int n = 0;
      std::vector<Entity*> lying;   // (gathered first: a full pack drops what won't fit, adding to the entities)
      for (auto& e : lv.entities()) if (e && !e->removed && e->type == "item" && e->realm == p->realm && glm::distance(e->pos, p->pos) <= 48 && e->data.contains("stack")) lying.push_back(e.get());
      for (Entity* e : lying) {
        const ItemStack st = ItemStack::fromJson(e->data["stack"]);
        e->removed = true; n++;
        if (st.id == "realm_fragment" && p->held().empty()) p->held() = st;
        else giveOrDrop(lv, *p, st);
      }
      return "Picked up " + std::to_string(n);
    }
    if (op == "skip") {   // the steps before k as if walked (each guardian beaten, its fragment set, its drive fitted), the ship at k's way in
      const int to = std::clamp(a.size() > 1 ? std::atoi(a[1].c_str()) : k + 1, 1, TRAIL_CENTRE);
      json& R = riftRec(lv);
      for (int s = 1; s < to; s++) {
        if (trailFallen(lv, s)) continue;
        if (trailGivesFragment(lv, s)) { sub(trailRec(lv), "dropped")[std::to_string(s)] = 1; R["frags"] = jnum(R, "frags") + 1; }
        sub(trailRec(lv), "down")[std::to_string(s)] = lv.info.day;
        if (s < TRAIL_SYSTEMS) sub(trailRec(lv), "wells")[std::to_string(s)] = lv.info.day;
        if (const std::string d = trailOpensOf(s); !d.empty()) {
          if (!trailPlanKnown(lv, d)) { json& pl = trailRec(lv)["plans"]; if (!pl.is_array()) pl = json::array(); pl.push_back(d); }
          if (!shipDriveFitted(lv, d)) { json& D = ship(lv)["drives"]; if (!D.is_array()) D = json::array(); D.push_back(d); }
        }
      }
      riftChangedEv(lv);
      const std::string star = P.step(to)->entry;
      const StarSystem* SS = starSystem(star);
      if (star != "home" && SS && !SS->worlds.empty()) {
        if (p && p->realm != REALM_SHIP) shipDebugBoard(lv, *p);
        json& g = lv.info.data["galaxy"]; galaxyAllocate(g, star); galaxyMarkVisited(g, star, lv.info.day); setGalaxyRealms(g);
        ship(lv)["orbit"] = SS->worlds[0]; ship(lv).erase("travel");
      }
      return "Skipped to " + trailStepName(to) + "'s way in (" + star + "); fragments " + std::to_string(jnum(R, "frags"));
    }
    if (op == "slay") {   // the awake guardian dealt its last blow by you, where it stands (its death as a fight's: drops, the fall)
      if (!p) return "";
      Creature* c = nullptr;   // (found first: its death spawns its drops, and the entity list may grow under a loop over it)
      for (auto& e : lv.entities()) if (e && !e->removed && e->data.is_object() && e->data.contains("trailStep") && e->realm == p->realm) { c = dynamic_cast<Creature*>(e.get()); if (c) break; }
      if (!c) return "No guardian awake here";
      const int s = c->data.value("trailStep", 0);
      for (const char* k : {"gIntro", "gPhaseT", "gExposed"}) c->data[k] = 0.f;   // (out of its coming, its roar, the ground)
      c->data.erase("gMove"); c->data["inBlock"] = false;
      c->data["gPhase"] = 3;
      if (const float fl = c->data.value("gFloor", c->pos.y); c->pos.y < fl) { c->pos.y = fl + 0.05f; c->prevPos = c->pos; }
      c->hp = 1;
      DamageSrc ds; ds.knock = 0; damageEntity(lv, *c, 50.f, p, "mob", ds);
      return trailGuardianName(s) + (trailFallen(lv, s) ? " is beaten" : " still stands");
    }
    if (op == "give") {
      if (!p) return "";
      const int n = a.size() > 1 ? std::max(1, std::atoi(a[1].c_str())) : 1;
      for (int i = 0; i < n; i++) giveOrDrop(lv, *p, ItemStack("realm_fragment", 1));
      return std::to_string(n) + " Realm Fragment(s), not yet set";
    }
    if (op == "reset") { lv.info.data.erase("trail"); ship(lv).erase("drives"); trailEnsure(lv); return "The trail starts over"; }
    return "Usage: /trail status | next | arena | enter | slay | collect | give [n] | skip <k> | reset";
  }, false, "status | next | arena | enter | slay | collect | give [n] | skip <k> | reset");
}

} // namespace dq
