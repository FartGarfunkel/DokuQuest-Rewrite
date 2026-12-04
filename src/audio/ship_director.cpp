// audio/ship_director.cpp — see ship_director.h.
#include "audio/ship_director.h"
#include "audio/engine.h"
#include "audio/bed.h"
#include "sim/ship_alerts.h"
#include <algorithm>
#include <cmath>

namespace dq::snd {

// ---- the warnings' cadence ------------------------------------------------------------------------------------------
std::vector<ShipCue> ShipAlertCadence::step(double dt, const std::vector<ShipAudio::Alert>& alerts) {
  std::vector<ShipCue> out;
  now += dt;
  // cleared: a warning or worse ends with the all-clear and the voice saying so
  for (auto it = live.begin(); it != live.end();) {
    bool still = false; for (auto& a : alerts) still |= a.key == it->first;
    if (still) { ++it; continue; }
    if (it->second.level >= SHIP_WARNING) { out.push_back({"ship_all_clear", false}); later.push_back({now + 1.0, {"ship_voice_clear", true}}); }
    it = live.erase(it);
  }
  for (auto& a : alerts) {
    auto [it, fresh] = live.try_emplace(a.key);
    Live& L = it->second;
    if (fresh || a.level > L.level) {   // new, or grown worse: its cadence from the start
      L.level = a.level; L.age = 0; L.nextTone = 0; L.tones = 0;
      L.nextVoice = a.level >= SHIP_CRITICAL ? 6.4 : a.level == SHIP_WARNING ? 1.4 : 1.6;
    }
    L.level = a.level;
    L.age += dt;
  }
  if (!alerts.empty()) {
    const ShipAudio::Alert& a = alerts[0];
    Live& L = live[a.key];
    if (top != a.key) {   // the most severe changed: this one's cadence from the start (it may have waited quietly)
      top = a.key; L.age = 0; L.nextTone = 0; L.tones = 0;
      L.nextVoice = a.level >= SHIP_CRITICAL ? 6.4 : a.level == SHIP_WARNING ? 1.4 : 1.6;
    }
    if (a.tones && L.age >= L.nextTone) {
      const char* s = "ship_caution"; double gap = 30;
      if (a.level >= SHIP_CRITICAL) { if (L.tones < 4) { s = "ship_klaxon"; gap = L.tones == 3 ? 3.2 : 1.6; } else { s = "ship_warning"; gap = 4; } }   // (room after the last klaxon: the voice)
      else if (a.level == SHIP_WARNING) { s = "ship_warning"; gap = 4; }
      else if (a.key == "range") { s = "ship_proximity"; gap = 1.2 - 0.95 * std::clamp((double)a.urgency, 0.0, 1.0); }
      else if (a.key == "emergency") gap = 15;
      else if (a.key == "fuel") gap = 45;
      out.push_back({s, false});
      L.tones++; L.nextTone = std::max(L.nextTone + gap, L.age + gap * 0.5);
    }
    const char* v = shipAlertVoice(a.key);
    if (*v && L.age >= L.nextVoice && !(a.level <= SHIP_CAUTION && L.voiced)) {
      out.push_back({v, true});
      L.voiced = true;
      L.nextVoice += a.level >= SHIP_CRITICAL ? 12 : 16;
    }
  } else top.clear();
  for (auto it = later.begin(); it != later.end();) {
    if (it->first <= now) { out.push_back(it->second); it = later.erase(it); } else ++it;
  }
  return out;
}

// ---- the director ---------------------------------------------------------------------------------------------------
float ShipDirector::rnd() { return e.rnd(); }

void ShipDirector::oneShot(const AudioScene& s, const char* name, vec3 at, float range, float vol, float pitch) {
  (void)s;
  SoundRef r = e.lib.resolve(name);
  if (!r) return;
  AudioCmd c;
  if (!e.place(at, range, vol, c)) return;
  if (!e.gapOk(name, r.gap)) return;
  c.cat = CAT_PLACE;
  e.start(r, c, pitch);
}

void ShipDirector::cue(const AudioScene& s, const ShipCue& q) {
  SoundRef r = e.lib.resolve(q.sound);
  if (!r) return;
  auto flat = [&](float vol) { AudioCmd c; c.gL = c.gR = vol; c.cat = CAT_SFX; e.start(r, c, 1); };
  if (q.voice) { flat(0.8f); return; }   // the ship's voice over the comm
  if (s.ship.on && s.ship.inside) {      // an alarm from its panel; far from it, the tablet relays it too
    AudioCmd c;
    const bool heard = e.place(s.ship.panel, 64, 1, c);
    if (heard) e.start(r, c, 1);
    if (!heard || glm::distance(s.head, s.ship.panel) > 16) flat(0.4f);
    return;
  }
  flat(0.7f);   // out on the hull, on a world: the suit relays it
}

void ShipDirector::update(double dtIn, const AudioScene& s) {
  const float dt = (float)std::min(dtIn, 0.1);
  // the bed: what should be heard here, the drive panned to the stern from where you face
  BedTargets b = bedTargets(s);
  if (s.ship.on && b.v[B_ENGINE] > 0) {
    vec3 f = e.lfwd; f.y = 0; if (glm::length(f) < 1e-4f) f = vec3(0, 0, -1); f = glm::normalize(f);
    const vec3 right(-f.z, 0, f.x), dv = s.ship.engine - e.lpos;
    const float n = glm::length(dv);
    if (n > 1.5f) {
      const float pan = std::clamp(glm::dot(dv, right) / n, -1.f, 1.f) * 0.7f, th = (pan + 1) * 0.25f * PI;
      b.v[B_ENGINE_L] = std::min(1.f, 1.41421f * std::cos(th)); b.v[B_ENGINE_R] = std::min(1.f, 1.41421f * std::sin(th));
    }
  }
  e.bed.set(b);
  if (!s.inWorld || s.paused || s.dead) { cad.reset(); return; }
  for (const ShipCue& q : cad.step(dt, s.ship.alerts)) cue(s, q);
  // the one-shots that dress each place
  const vec3 L = s.head;
  auto around = [&](float r0, float r1, float dy) { const float a = rnd() * TAU, d = r0 + rnd() * (r1 - r0); return L + vec3(std::cos(a) * d, dy, std::sin(a) * d); };
  tChat -= dt; tCreak -= dt; tPuff -= dt; tPlace -= dt; tPlace2 -= dt;
  if (s.ship.on) {
    const ShipAudio& sh = s.ship;
    if (!sh.inside) {   // out on the hull: the radio's chatter in your helmet now and then
      if (tPlace <= 0) { tPlace = 25 + rnd() * 25; SoundRef r = e.lib.resolve("space_radio"); if (r) { AudioCmd c; c.gL = c.gR = 0.35f; c.cat = CAT_PLACE; e.start(r, c, 1); } }
      return;
    }
    if (sh.power && tChat <= 0) { tChat = 8 + rnd() * 10; oneShot(s, "ship_computer_chatter", sh.computer + vec3(0.5f, 1.2f, 0.5f), 14, 0.7f, 0.9f + rnd() * 0.2f); }
    const bool moving = sh.drive == ShipAudio::CRUISING || sh.drive == ShipAudio::JUMPING;
    if (tCreak <= 0) {
      tCreak = moving ? 5 + rnd() * 7 : 14 + rnd() * 16;
      const vec3 p(sh.lo.x + rnd() * (sh.hi.x - sh.lo.x), sh.lo.y + rnd() * (sh.hi.y - sh.lo.y), sh.lo.z + rnd() * (sh.hi.z - sh.lo.z));
      oneShot(s, "ship_hull_creak", p, 30, 0.6f, 0.85f + rnd() * 0.3f);
    }
    if (moving && tPuff <= 0) {
      tPuff = 3 + rnd() * 5;
      const vec3 p(rnd() < 0.5f ? sh.lo.x : sh.hi.x, sh.lo.y + (sh.hi.y - sh.lo.y) * 0.4f, sh.lo.z + rnd() * (sh.hi.z - sh.lo.z));
      oneShot(s, "ship_thruster_puff", p, 40, 0.5f, 0.9f + rnd() * 0.2f);
    }
    return;
  }
  if (s.station) {
    if (tPlace <= 0) { tPlace = 45 + rnd() * 35; oneShot(s, "station_announce", L + vec3(0, 4, 0), 30, 0.7f); }
    if (tPlace2 <= 0) { tPlace2 = 30 + rnd() * 30; oneShot(s, rnd() < 0.5f ? "ship_touchdown" : "ship_liftoff", around(20, 34, -2), 60, 0.45f, 0.8f + rnd() * 0.2f); }
    if (tCreak <= 0) { tCreak = 8 + rnd() * 8; oneShot(s, "ship_hull_creak", around(6, 16, 1), 24, 0.35f, 0.7f); }
    return;
  }
  if (s.body.empty()) return;
  const std::string kind = worldSoundKind(s.body);
  const float open = std::clamp(s.skyAtHead / 15.f, 0.f, 1.f);
  if (kind == "airless") { if (tPlace <= 0) { tPlace = 30 + rnd() * 30; SoundRef r = e.lib.resolve("space_radio"); if (r) { AudioCmd c; c.gL = c.gR = 0.3f; c.cat = CAT_PLACE; e.start(r, c, 1); } } return; }
  if (open < 0.3f) return;   // (indoors: the place's own sounds stay out)
  if (kind == "stormy") {
    if (tPlace <= 0) { tPlace = 10 + rnd() * 15; oneShot(s, "world_creak", around(8, 24, -2), 36, 0.7f, 0.8f + rnd() * 0.3f); }
    if (tPlace2 <= 0) { tPlace2 = 15 + rnd() * 15; oneShot(s, "world_vent", around(10, 28, -3), 40, 0.6f, 0.7f + rnd() * 0.2f); }
  } else if (kind == "volcanic") {
    if (tPlace <= 0) { tPlace = 8 + rnd() * 8; oneShot(s, "world_vent", around(6, 20, -1), 30, 0.6f, 0.8f + rnd() * 0.3f); }
    if (tPlace2 <= 0) { tPlace2 = 30 + rnd() * 30; oneShot(s, "eruption", around(30, 50, -4), 70, 0.6f, 0.9f); }
  } else if (kind == "toxic") {
    if (tPlace <= 0) { tPlace = 2 + rnd() * 4; oneShot(s, "acid_bubble", around(3, 9, -1), 12, 0.6f); }
  } else if (kind == "dusty") {
    if (tPlace <= 0) { tPlace = 12 + rnd() * 13; oneShot(s, "world_gust", around(4, 12, 1), 24, 0.6f, 0.9f + rnd() * 0.2f); }
  } else if (kind == "frozen") {
    if (tPlace <= 0) { tPlace = 15 + rnd() * 15; oneShot(s, "world_ice", around(6, 20, -1), 30, 0.6f, 0.9f + rnd() * 0.2f); }
  }
}

} // namespace dq::snd
