// sim/guardian_fight.cpp — the fragment guardians' fights (sim/trail.h wakes them; data/mobs.json "guardianFight", written
// by tools/port/fragments.py), on top of each one's boss style (sim/boss_brains.cpp; the Rift-Crowned's own, sim/rift.cpp):
//   its coming: up out of the ground (emerge, rise) or down out of the sky (descend), three seconds that it can't be hurt,
//     the ground shaking, the music turning (client/client_fx.cpp: a boss near) and the sky going violet round it
//     (p.data "riftSky": render/trail_layer.cpp);
//   three phases, at two thirds and one third of its health: each change a roar it can't be hurt through (1.6 s), and its
//     arena's device called up: ward crystals that shield it (four fifths of every blow lost till they're broken: a beam
//     of light from each to it tells it), or its brood (its blows halved while two live), or the pillars to hide behind;
//   its great move, every 13 s (10 in the second phase, 7 in the third), each with a tell before its blow:
//     erupt: it sinks into the ground, a ring of dust follows you, then it bursts up there (step off the ring);
//     pools: the marked ground round you burns, freezes, poisons or eats (a ring of motes first, then 7 s of harm);
//     pulse: it gathers the rift's light for 2.2 s, then lets it go across the arena: a rift pillar between you and it
//       is the only shelter;
//   and after each great move it stands open (3 s): every blow on it counts twice, sparks on it say so.
// It runs on the host; a guest's game sees what it does.
#include "sim/trail.h"
#include "sim/creature.h"
#include "sim/creature_rig.h"
#include "sim/player.h"
#include "sim/mob_combat.h"
#include "sim/physics.h"
#include "sim/events.h"
#include "core/registry.h"
#include "world/world.h"
#include "world/dims.h"
#include "common/noise.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace dq {

void registerGuardianFights();

namespace {

// parts: where a blow lands on its body (mobs.json "guardianFight"."parts": {part: share}; "name*" every part whose name
// starts so): a weak point (its throat, its heart, its vents: x2 and more, bared when its weak window opens) or an armour
// plate (its shell, its shutters: a quarter); a part not listed takes the blow as it is
struct GKit { std::string intro, move, device, pool, late; std::vector<std::pair<std::string, float>> parts; };
const GKit* kitOf(const std::string& type) {
  static std::map<std::string, GKit> K;
  static bool made = false;
  if (!made) {
    made = true;
    if (reg().mobs.is_object()) for (auto& [k, m] : reg().mobs.items()) {
      if (!m.is_object() || !m.contains("guardianFight") || !m["guardianFight"].is_object()) continue;
      const json& g = m["guardianFight"];
      K[k] = GKit{g.value("intro", std::string("rise")), g.value("move", std::string()), g.value("device", std::string()), g.value("pool", std::string()), g.value("late", std::string()), {}};
      const json parts = g.value("parts", json::object());
      if (parts.is_object()) for (auto& [pn, v] : parts.items()) if (v.is_number()) K[k].parts.push_back({pn, v.get<float>()});
    }
  }
  auto it = K.find(type);
  return it == K.end() ? nullptr : &it->second;
}

float num(const json& j, const char* k, float d = 0) { return j.is_object() && j.contains(k) && j[k].is_number() ? j[k].get<float>() : d; }
std::string nameOf(const Creature& m) { std::string n = m.T && !m.T->label.empty() ? m.T->label : m.type; if (!n.empty()) n[0] = (char)std::toupper((unsigned char)n[0]); return n; }
void tellNear(Level& lv, const Creature& m, float r, const std::string& msg, const char* tone = "warn") {
  if (!lv.fx) return;
  for (Entity* q : pawnsOf(lv, m.realm)) if (q->isPlayer() && glm::distance(q->pos, m.pos) < r) lv.fx->message(q->id, msg, tone);
}
void shakeNear(Level& lv, const Creature& m, float s) { if (lv.fx) for (Entity* q : pawnsOf(lv, m.realm)) if (q->isPlayer() && glm::distance(q->pos, m.pos) < 48) lv.fx->shake(q->id, s); }
// a ring of motes on the ground round `at` (a tell where something will come)
void ring(Level& lv, vec3 at, float r, const char* kind, int n = 12) {
  if (!lv.fx) return;
  for (int i = 0; i < n; i++) { const float a = TAU * i / n; lv.fx->particles(kind, at + vec3(std::cos(a) * r, 0.15f, std::sin(a) * r), 1); }
}
vec2 arenaOf(const Creature& m, float& r) { r = num(m.data, "gR", 22); return vec2(num(m.data, "gX", m.pos.x), num(m.data, "gZ", m.pos.z)); }
vec2 inArena(const Creature& m, vec2 p) {
  float r; const vec2 c = arenaOf(m, r);
  const vec2 d = p - c; const float l = glm::length(d);
  return l > r - 3 ? c + d / std::max(l, 1e-3f) * (r - 3) : p;
}
int wardsStanding(Level& lv, const Creature& m) {
  if (!m.data.contains("gWards") || !m.data["gWards"].is_array()) return 0;
  const World& w = lv.world(m.realm);
  const BlockId ward = reg().blockId("rift_ward");
  int n = 0;
  for (const json& p : m.data["gWards"]) if (p.is_array() && p.size() == 3 && ward && w.getBlock(p[0].get<int>(), p[1].get<int>(), p[2].get<int>()) == ward) n++;
  return n;
}
int brood(Level& lv, const Creature& m) {
  int n = 0;
  for (auto& u : lv.entities()) if (u && !u->removed && u->hp > 0 && u->data.value("bossOf", 0u) == m.id) n++;
  return n;
}

// the pools left on the ground (they outlive their maker)
struct Pool { int realm; vec3 at; float r; double from, until; std::string kind; u32 owner; float dmg; };
std::vector<Pool>& pools() { static std::vector<Pool> P; return P; }
double& clockOf() { static double t = 0; return t; }

// its arena's device, called up at a phase's change
void callDevice(Level& lv, Creature& m, const GKit& K, int phase) {
  float r; const vec2 c = arenaOf(m, r);
  const int floorY = (int)num(m.data, "gFloor", m.pos.y);
  if (K.device == "wards") {
    World& w = lv.world(m.realm);
    const BlockId ward = reg().blockId("rift_ward");
    if (!ward) return;
    json W = json::array();
    const int n = phase >= 3 ? 4 : 3;
    for (int i = 0; i < n; i++) {
      const float a = TAU * i / n + phase * 0.6f;
      const int x = ifloor(c.x + std::cos(a) * r * 0.55f), z = ifloor(c.y + std::sin(a) * r * 0.55f);
      int y = floorY;
      for (int k = 0; k < 6 && w.getBlock(x, y, z) != AIR; k++) y++;   // (on the floor, over anything in the way)
      w.setBlock(x, y, z, ward, 0);
      W.push_back({x, y, z});
      if (lv.fx) lv.fx->particles("portal", vec3(x + 0.5f, (float)y + 0.5f, z + 0.5f), 24);
    }
    m.data["gWards"] = W;
    tellNear(lv, m, r + 40, "Ward crystals rise round " + nameOf(m) + ": while they stand it shrugs off your blows. Break them!");
  } else if (K.device == "swarm") {
    const std::string minion = reg().mobs.contains(m.type) ? reg().mobs[m.type].value("bossKit", json::object()).value("minion", std::string()) : std::string();
    if (minion.empty() || !creatureType(minion)) return;
    for (int i = 0; i < 3 + phase; i++) {
      const float a = TAU * i / (3 + phase);
      if (Creature* s = spawnCreature(lv, m.realm, minion, m.pos + vec3(std::cos(a) * 3, 0.5f, std::sin(a) * 3))) { s->data["bossOf"] = m.id; s->data["noDrops"] = true; s->huntT = 60; }
    }
    tellNear(lv, m, r + 40, nameOf(m) + " calls its brood round it: while they live, they take its blows.");
  } else if (K.device == "cover" && phase == 2) tellNear(lv, m, r + 40, "Keep a rift pillar close: " + nameOf(m) + "'s rage carries across its circle.");
}

// the great moves
void startMove(Level& lv, Creature& m, const std::string& kind, Entity* p) {
  json G = {{"k", kind}, {"t", 0.0}};
  if (kind == "erupt") { lv.fx->sound("rift_open", m.pos, 40, 0.8f, 0.6f); tellNear(lv, m, 48, nameOf(m) + " sinks into the ground. Keep moving!"); }
  if (kind == "pulse") { lv.fx->sound("beacon.activate", m.pos, 60, 1, 0.6f); tellNear(lv, m, 48, nameOf(m) + " gathers the rift's light: get a pillar between you!"); }
  if (kind == "pools") {
    json at = json::array();
    for (Entity* q : pawnsOf(lv, m.realm)) if (q->isPlayer() && glm::distance(q->pos, m.pos) < 40 && at.size() < 4) {
      const vec2 s = inArena(m, vec2(q->pos.x, q->pos.z));
      at.push_back({s.x, s.y});
    }
    if (at.empty() && p) at.push_back({p->pos.x, p->pos.z});
    G["at"] = at;
    m.swingT = 0.4f;
    lv.fx->sound("fizz", m.pos, 40);
  }
  m.data["gMove"] = G;
}
float floorOf(const Creature& m) { return num(m.data, "gFloor", m.pos.y); }

// one step of the move under way; true while it holds the creature (the style's brain sits it out)
bool moveStep(Level& lv, Creature& m, const GKit& K, Entity* p, float dt, OptMove& out) {
  json& G = m.data["gMove"];
  const std::string k = G.value("k", std::string());
  const float t = (float)(G.value("t", 0.0) + dt);
  G["t"] = t;
  const float fl = floorOf(m);
  auto done = [&](float exposed) {
    m.data.erase("gMove"); m.data["inBlock"] = false;
    if (exposed > 0) { m.data["gExposed"] = exposed; tellNear(lv, m, 48, nameOf(m) + " stands open: strike now!", "good"); }
  };
  if (k == "erupt") {
    const float SINK = 0.8f, TELL = 1.6f, BURST = 0.45f;
    m.data["inBlock"] = true; m.vel = vec3(0);
    if (t < SINK) { m.pos.y = fl - (m.h + 1.5f) * (t / SINK); if (lv.fx && std::fmod(t, 0.2f) < dt) lv.fx->particles("dust", vec3(m.pos.x, fl + 0.3f, m.pos.z), 10); }
    else if (t < SINK + TELL) {   // under the ground, following its prey; the ring of dust over where it will come up
      m.pos.y = fl - m.h - 1.5f;
      if (p && t < SINK + TELL - 0.5f) { const vec2 s = inArena(m, vec2(p->pos.x, p->pos.z)); G["x"] = s.x; G["z"] = s.y; }
      const vec3 at(G.value("x", m.pos.x), fl, G.value("z", m.pos.z));
      if (std::fmod(t, 0.2f) < dt) { ring(lv, at, 2.8f, "dust", 10); if (lv.fx) lv.fx->sound("gravel.step", at, 20, 0.8f, 0.6f); }
    } else if (t < SINK + TELL + BURST) {
      const vec3 at(G.value("x", m.pos.x), fl, G.value("z", m.pos.z));
      m.pos.x = at.x; m.pos.z = at.z;
      m.pos.y = fl - m.h - 1.5f + (m.h + 1.5f) * ((t - SINK - TELL) / BURST);
      if (!G.value("hit", false)) {
        G["hit"] = true;
        if (lv.fx) { lv.fx->particles("explosion", at + vec3(0, 0.5f, 0), 6); lv.fx->sound("generic.explode", at, 40, 0.8f, 0.7f); }
        shakeNear(lv, m, 0.8f);
        for (Entity* q : pawnsOf(lv, m.realm)) {
          const float d = glm::distance(vec2(q->pos.x, q->pos.z), vec2(at.x, at.z));
          if (d > 3.2f || std::fabs(q->pos.y - fl) > 4) continue;
          DamageSrc s; s.knock = 9; damageEntity(lv, *q, (m.T ? m.T->damage : 8.f) * 1.4f, &m, "mob", s);
          q->vel.y = std::max(q->vel.y, 9.f);
        }
      }
    } else { m.pos.y = fl + 0.05f; m.prevPos = m.pos; done(3.f); }
    out = Move{0, m.yaw};
    return true;
  }
  if (k == "pulse") {
    const float CHARGE = 2.2f;
    m.vel.x = m.vel.z = 0;
    if (t < CHARGE) {
      if (lv.fx && std::fmod(t, 0.15f) < dt) { lv.fx->particles("portal", m.pos + vec3(0, m.h * 0.6f, 0), 14); ring(lv, vec3(m.pos.x, fl, m.pos.z), 2 + 8 * (1 - t / CHARGE), "portal", 14); }
      out = Move{0, m.yaw};
      return true;
    }
    const vec3 eye = m.pos + vec3(0, m.h * 0.6f, 0);
    if (lv.fx) { lv.fx->sound("rift_boom", eye, 80); lv.fx->particles("end_mote", eye, 60); }
    shakeNear(lv, m, 0.6f);
    const World& w = lv.world(m.realm);
    for (Entity* q : pawnsOf(lv, m.realm)) {
      if (!q->isPlayer() || glm::distance(q->pos, m.pos) > 42) continue;
      const vec3 to = q->pos + vec3(0, 1.5f, 0) - eye;
      const float d = glm::length(to);
      const bool hidden = d > 1 && raycastBlocks(w, glm::dvec3(eye), to / d, d - 0.6f).hit;
      if (hidden) continue;   // (behind a pillar: safe)
      DamageSrc s; s.knock = 7; damageEntity(lv, *q, (m.T ? m.T->damage : 8.f) * 1.6f, &m, "mob", s);
    }
    done(3.f);
    out = Move{0, m.yaw};
    return true;
  }
  if (k == "pools") {
    const float TELL = 1.1f;
    if (t < TELL) {
      const char* mote = K.pool == "fire" ? "flame" : K.pool == "chill" ? "white" : K.pool == "spores" ? "spark" : "portal";
      if (std::fmod(t, 0.2f) < dt) for (const json& a : G.value("at", json::array())) ring(lv, vec3(a[0].get<float>(), fl, a[1].get<float>()), 2.6f, mote, 10);
      out = Move{0, m.yaw};
      return true;
    }
    for (const json& a : G.value("at", json::array()))
      pools().push_back({m.realm, vec3(a[0].get<float>(), fl, a[1].get<float>()), 2.6f, clockOf(), clockOf() + 7, K.pool.empty() ? "fire" : K.pool, m.id, (m.T ? m.T->damage : 8.f) * 0.35f});
    done(1.5f);
    return false;   // (it fights on while they burn)
  }
  done(0);
  return false;
}

// the brain over the style's own
OptMove guardianBrain(const std::function<OptMove(Level&, Creature&, Entity*, float, float, float, float)>& inner,
                      Level& lv, Creature& m, Entity* p, float dist, float dyp, float toPlayer, float dt) {
  const GKit* K = kitOf(m.type);
  if (!K || lv.isRemote()) return inner ? inner(lv, m, p, dist, dyp, toPlayer, dt) : std::nullopt;
  m.persistent = true;
  // the sky goes the rift's colour round it while it lives
  for (Entity* q : pawnsOf(lv, m.realm)) if (q->isPlayer() && glm::distance(q->pos, m.pos) < 60) q->data["riftSky"] = 1.0f;
  // its coming
  if (float in = num(m.data, "gIntro"); in > 0) {
    in = std::max(0.f, in - dt); m.data["gIntro"] = in;
    const float fl = floorOf(m), k = in / 3.f;
    m.data["inBlock"] = in > 0; m.vel = vec3(0);
    if (K->intro == "descend") m.pos.y = fl + 22 * k * k;
    else m.pos.y = fl - (m.h + 0.5f) * k;
    if (lv.fx && std::fmod(in, 0.25f) < dt) { lv.fx->particles(K->intro == "descend" ? "portal" : "dust", vec3(m.pos.x, fl + 0.3f, m.pos.z), 16); ring(lv, vec3(m.pos.x, fl, m.pos.z), m.w + 1.5f, "portal", 10); }
    if (std::fmod(in, 0.5f) < dt) shakeNear(lv, m, K->intro == "descend" ? 0.2f : 0.4f);
    if (in <= 0) {
      m.pos.y = fl + 0.05f; m.prevPos = m.pos;
      if (lv.fx) { lv.fx->sound("rift_boom", m.pos, 90); lv.fx->particles("explosion", m.pos + vec3(0, 0.5f, 0), 4); }
      shakeNear(lv, m, 1.f);
      m.data["gMoveT"] = 7.0;
    }
    return Move{0, toPlayer};
  }
  // its phases
  const float frac = m.maxHp > 0 ? m.hp / m.maxHp : 1;
  const int phase = frac > 0.66f ? 1 : frac > 0.33f ? 2 : 3;
  const int was = (int)num(m.data, "gPhase", 1);
  if (phase > was) {
    m.data["gPhase"] = phase; m.data["gPhaseT"] = 1.6f;
    m.data.erase("gMove"); m.data["inBlock"] = false;
    if (lv.fx) { lv.fx->sound("rift_boom", m.pos, 90); lv.fx->particles("portal", m.pos + vec3(0, m.h * 0.5f, 0), 60); }
    shakeNear(lv, m, 0.9f);
    tellNear(lv, m, 60, nameOf(m) + (phase == 2 ? " roars, and the rift answers it." : " rages: its last stand."), "boss");
    callDevice(lv, m, *K, phase);
  }
  if (float pt = num(m.data, "gPhaseT"); pt > 0) { m.data["gPhaseT"] = std::max(0.f, pt - dt); m.vel.x = m.vel.z = 0; m.swingT = 0.3f; return Move{0, toPlayer}; }
  // its wards' light to it, its open spells, its device's tells
  if (lv.fx && std::fmod((float)m.age, 0.3f) < dt) {
    if (m.data.contains("gWards") && m.data["gWards"].is_array()) for (const json& wpos : m.data["gWards"]) if (wpos.is_array() && wpos.size() == 3) {
      const vec3 a(wpos[0].get<float>() + 0.5f, wpos[1].get<float>() + 0.8f, wpos[2].get<float>() + 0.5f), b = m.pos + vec3(0, m.h * 0.5f, 0);
      if (wardsStanding(lv, m) > 0) for (int i = 1; i < 4; i++) lv.fx->particles("portal", a + (b - a) * (i / 4.f), 1);
    }
    if (num(m.data, "gExposed") > 0) lv.fx->particles("crit", m.pos + vec3(0, m.h * 0.6f, 0), 6);
  }
  if (float ex = num(m.data, "gExposed"); ex > 0) m.data["gExposed"] = std::max(0.f, ex - dt);
  // its great move
  OptMove held;
  if (m.data.contains("gMove") && m.data["gMove"].is_object()) { if (moveStep(lv, m, *K, p, dt, held)) return held; }
  else if (!K->move.empty()) {
    float mt = num(m.data, "gMoveT", 8.f) - dt;
    if (mt <= 0 && p && dist < 34 && num(m.data, "gExposed") <= 0) {
      const std::string kind = phase >= 3 && !K->late.empty() && ((int)num(m.data, "gMoves") % 2 == 1) ? K->late : K->move;
      m.data["gMoves"] = (int)num(m.data, "gMoves") + 1;
      startMove(lv, m, kind, p);
      mt = phase == 1 ? 13.f : phase == 2 ? 10.f : 7.f;
    }
    m.data["gMoveT"] = mt;
  }
  return inner ? inner(lv, m, p, dist, dyp, toPlayer, dt) : Move{m.T ? m.T->speed : 2.f, toPlayer};
}

// the share of a blow its part takes (1: none listed, or no telling where it landed); `part` the part's name
float guardianPartShare(Creature& m, const DamageSrc& src, std::string* part = nullptr) {
  const GKit* K = kitOf(m.type);
  if (!K || K->parts.empty()) return 1.f;
  const RigModel* RM = rigModel(m.modelKey());
  if (!RM || RM->parts.empty()) return 1.f;
  int pi = src.hitPart >= 0 && src.hitPart < (int)RM->parts.size() ? src.hitPart : -1;
  if (pi < 0 && src.hasRay && glm::length(src.rayD) > 1e-4f) pi = rigHitPartAny(m, *RM, src.rayO, glm::normalize(src.rayD));
  if (pi < 0) return 1.f;
  const std::string& nm = RM->parts[(size_t)pi].name;
  if (part) *part = nm;
  for (auto& [k, v] : K->parts) {
    const bool pre = !k.empty() && k.back() == '*';
    if (pre ? nm.rfind(k.substr(0, k.size() - 1), 0) == 0 : nm == k) return v;
  }
  return 1.f;
}

bool guardianBeforeHurt(const std::function<bool(Level&, Creature&, float&, const DamageSrc&)>& inner, Level& lv, Creature& m, float& amount, const DamageSrc& src) {
  if (inner && !inner(lv, m, amount, src)) return false;
  const GKit* K = kitOf(m.type);
  if (!K) return true;
  if (num(m.data, "gIntro") > 0 || num(m.data, "gPhaseT") > 0) return false;   // (coming, or roaring: untouchable)
  if (m.data.contains("gMove") && m.data["gMove"].value("k", std::string()) == "erupt") return false;   // (under the ground)
  if (K->device == "wards" && wardsStanding(lv, m) > 0) amount *= 0.2f;
  if (K->device == "swarm" && brood(lv, m) >= 2) amount *= 0.5f;
  if (num(m.data, "gExposed") > 0) amount *= 2.f;
  // where it landed: its weak point or its armour (the player sees which)
  if (const float k = guardianPartShare(m, src); k != 1.f) {
    amount *= k;
    if (Entity* a = src.attacker ? lv.entity(src.attacker) : nullptr; a && a->isPlayer() && lv.fx)
      floatText(lv, a->id, m.pos + vec3(0, m.h * 0.85f, 0), k > 1 ? "Weak spot!" : "Armour", k > 1 ? "#ffe07a" : "#9aa4ae");
  }
  return true;
}

// the pools on the ground, and the sky fading back
struct GuardianSystem : LevelSystem {
  const char* name() const override { return "guardianFight"; }
  double acc = 0;
  void tick(Level& lv, double dt) override {
    if (lv.isRemote()) return;
    clockOf() += dt;
    const double now = clockOf();
    auto& P = pools();
    if ((acc += dt) >= 0.5) {
      acc = 0;
      for (const Pool& q : P) {
        if (now < q.from) continue;
        const char* mote = q.kind == "fire" ? "flame" : q.kind == "chill" ? "white" : q.kind == "spores" ? "spark" : "portal";
        if (lv.fx) for (int i = 0; i < 5; i++) { const float a = (float)(hashFloat((i32)(now * 10), i, 0x9001, 1) * TAU), r = q.r * (float)hashFloat((i32)(now * 10), i, 0x9001, 2); lv.fx->particles(mote, q.at + vec3(std::cos(a) * r, 0.2f, std::sin(a) * r), 1); }
        Entity* owner = lv.entity(q.owner);
        for (Entity* e : pawnsOf(lv, q.realm)) {
          if (!e->isPlayer() || glm::distance(vec2(e->pos.x, e->pos.z), vec2(q.at.x, q.at.z)) > q.r || std::fabs(e->pos.y - q.at.y) > 3) continue;
          DamageSrc s; s.knock = 0; s.type = q.kind == "fire" ? "burn" : q.kind == "spores" || q.kind == "acid" ? "poison" : "magic";
          if (q.kind == "fire") s.element = "fire"; else if (q.kind == "chill") s.element = "frost";
          damageEntity(lv, *e, q.dmg * 0.5f, owner, s.type, s);
        }
      }
      P.erase(std::remove_if(P.begin(), P.end(), [&](const Pool& q) { return now > q.until; }), P.end());
      for (auto& e : lv.entities()) if (e && e->isPlayer() && e->data.contains("riftSky")) {   // (the sky back to its own when no guardian is near)
        const float v = num(e->data, "riftSky") - 0.17f;
        if (v <= 0) e->data.erase("riftSky"); else e->data["riftSky"] = v;
      }
    }
  }
};

}  // namespace

void registerGuardianPoses();   // sim/guardian_pose.cpp (their bodies show what the fight does)
void registerGuardianFights() {
  registerGuardianPoses();
  registerLevelSystem([](Level&) -> std::shared_ptr<LevelSystem> { return std::make_shared<GuardianSystem>(); });
  if (!reg().mobs.is_object()) return;
  for (auto& [type, m] : reg().mobs.items()) {
    if (!m.is_object() || !m.contains("guardianFight") || !creatureType(type)) continue;
    CreatureHooks h;
    if (const CreatureHooks* old = creatureHooks(type)) h = *old;
    auto brain = h.brain;
    h.brain = [brain](Level& lv, Creature& c, Entity* p, float dist, float dyp, float toPlayer, float dt) -> OptMove { return guardianBrain(brain, lv, c, p, dist, dyp, toPlayer, dt); };
    auto before = h.beforeHurt;
    h.beforeHurt = [before](Level& lv, Creature& c, float& amount, const DamageSrc& src) { return guardianBeforeHurt(before, lv, c, amount, src); };
    setCreatureHooks(type, std::move(h));
  }
}

} // namespace dq
