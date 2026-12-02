// audio/bed.cpp — see bed.h.
#include "audio/bed.h"
#include "gen/space_bodies.h"
#include <algorithm>
#include <cmath>

namespace dq::snd {

namespace {
constexpr double TAU2 = 6.283185307179586;
bool has(const std::string& s, const char* w) { return s.find(w) != std::string::npos; }
}

const char* worldSoundKind(const std::string& key) {
  const BodyCard* b = bodyCard(key);
  if (!b) return "lush";
  const std::string& k = b->kind;
  const std::string& a = b->archetype;
  if (b->storms == "lightning" || has(k, "gas giant") || has(k, "storm")) return "stormy";
  if (a == "ember" || has(k, "volcanic") || has(k, "lava") || has(k, "molten")) return "volcanic";
  if (a == "frost" || has(k, "frozen") || has(k, "ice") || has(k, "glacier")) return "frozen";
  if (b->air == "none") return "airless";
  if (a == "dust" || has(k, "dust") || has(k, "desert")) return "dusty";
  if (a == "spore" || b->air == "poison") return "toxic";
  return "lush";
}

BedTargets bedTargets(const AudioScene& s) {
  BedTargets t;
  if (!s.inWorld || s.paused || s.dead) return t;
  float* v = t.v;
  const float open = std::clamp(s.skyAtHead / 15.f, 0.f, 1.f), outdoors = 0.25f + 0.75f * open;
  if (s.visor) { v[B_BREATH] = 1; v[B_BREATH_RATE] = s.airLow ? 24.f : 14.f; }   // in a sealed helmet: your own breath
  if (s.ship.on) {   // ---- aboard the ship (in its hull, or out on it)
    const ShipAudio& sh = s.ship;
    v[B_AIR] = sh.power ? 1.f : 0.45f;                   // (the air handlers run on the reserve too)
    v[B_FAN] = v[B_HUM] = v[B_BUZZ] = sh.power ? 1.f : 0.f;
    float eng = 0, pitch = 1, roar = 0, hyper = 0;
    switch (sh.power ? sh.drive : (int)ShipAudio::COLD) {
      case ShipAudio::IDLE: eng = 0.35f; break;
      case ShipAudio::SPOOLING: eng = 0.35f + 0.45f * sh.spool; pitch = 1 + 0.35f * sh.spool; roar = 0.5f * sh.spool; break;
      case ShipAudio::CRUISING: eng = 0.8f; pitch = 1.35f; roar = 0.6f; break;
      case ShipAudio::JUMPING: eng = 0.6f; pitch = 1.5f; roar = 0.4f; hyper = 1; break;
      case ShipAudio::CRAWLING: eng = 0.5f; pitch = 0.8f; roar = 0.3f; break;
      default: break;   // cold, stalled
    }
    if (sh.power && sh.flying) {   // flown from the helm: the drive's voice follows its burn, as the flames do
      const float th = std::clamp(sh.thr, 0.f, 1.f), bo = std::clamp((sh.thr - 1.f) / 0.4f, 0.f, 1.f);
      eng = 0.3f + 0.5f * th + 0.2f * bo + 0.15f * sh.hover;                       // (idle under a coast; up with the throttle)
      pitch = 0.85f + 0.45f * std::clamp(sh.speed01, 0.f, 1.f) + 0.3f * bo;        // (her speed lifts the note; boost kicks it)
      roar = 0.1f + 0.45f * th + 0.45f * bo + 0.35f * sh.retro + 0.3f * sh.hover;  // (the burn's roar; retros and hover jets add theirs)
      hyper = std::clamp(sh.pulse, 0.f, 1.f);                                      // (the pulse drive: its whine charging, its drone running)
    }
    // the drive is felt through the deck everywhere aboard, and heard more the nearer the stern
    const float d = glm::distance(s.head, sh.engine);
    const float near = 0.45f + 0.55f * std::clamp(1.f - d / 40.f, 0.f, 1.f);
    v[B_ENGINE] = eng * near; v[B_ENGINE_PITCH] = pitch; v[B_ROAR] = roar * near; v[B_HYPER] = hyper;
    if (!sh.inside) {   // out on the hull: open space round you, the ship only through your boots
      v[B_AIR] = v[B_FAN] = v[B_BUZZ] = 0; v[B_HUM] *= 0.5f;
      v[B_MUFFLE] = 1; v[B_DRONE] = 0.5f; v[B_DRONE_F] = 36; v[B_STAR] = s.starNear; v[B_CRACKLE] = 0.12f; v[B_CRACKLE_RATE] = 5;
    }
    return t;
  }
  if (s.station) {   // ---- a station: the concourse's murmur, its air and machines, the hangar's big hum
    v[B_AIR] = 0.8f; v[B_FAN] = 0.6f; v[B_HUM] = 0.5f; v[B_BUZZ] = 0.4f; v[B_MURMUR] = 1; v[B_MACHINE] = 0.5f;
    if (s.vacuum) { v[B_MURMUR] = 0; v[B_AIR] = v[B_FAN] = v[B_BUZZ] = 0; v[B_MUFFLE] = 1; v[B_DRONE] = 0.5f; v[B_DRONE_F] = 36; v[B_STAR] = s.starNear; }
    return t;
  }
  if (!s.body.empty()) {   // ---- another world, by its kind (a new world gets its kind's)
    const std::string kind = worldSoundKind(s.body);
    if (kind == "airless") { v[B_CRACKLE] = 0.12f; v[B_CRACKLE_RATE] = 4; v[B_DRONE] = 0.15f; v[B_DRONE_F] = 41; }   // (the radio's faint static; the ground's hum)
    else if (kind == "dusty") { v[B_WIND] = 0.6f * outdoors; v[B_WIND_F] = 700; v[B_GUST] = 0.6f; v[B_HISS] = 0.5f * outdoors; v[B_HISS_F] = 5000; v[B_DRONE] = 0.3f; v[B_DRONE_F] = 49; }
    else if (kind == "stormy") { v[B_WIND] = 1.f * outdoors; v[B_WIND_F] = 300; v[B_GUST] = 1; v[B_RUMBLE] = 0.6f * outdoors; v[B_RUMBLE_F] = 140; v[B_DRONE] = 0.15f; v[B_DRONE_F] = 44; }
    else if (kind == "volcanic") { v[B_RUMBLE] = 1; v[B_RUMBLE_F] = 90; v[B_CRACKLE] = 0.6f * outdoors; v[B_CRACKLE_RATE] = 25; v[B_DRONE] = 0.2f; v[B_DRONE_F] = 41; }
    else if (kind == "frozen") { v[B_WIND] = 0.7f * outdoors; v[B_WIND_F] = 900; v[B_GUST] = 0.8f; v[B_HISS] = 0.3f * outdoors; v[B_HISS_F] = 6000; v[B_DRONE] = 0.15f; v[B_DRONE_F] = 62; }
    else if (kind == "toxic") { v[B_WIND] = 0.3f * outdoors; v[B_WIND_F] = 350; v[B_GUST] = 0.4f; v[B_HISS] = 0.15f; v[B_HISS_F] = 3000; v[B_DRONE] = 0.3f; v[B_DRONE_F] = 52; }
    else { v[B_WIND] = 0.35f * outdoors; v[B_WIND_F] = 500; v[B_GUST] = 0.5f; v[B_DRONE] = 0.1f; v[B_DRONE_F] = 58; }
    if (s.vacuum) v[B_MUFFLE] = 1;   // (no air: what there is comes through the ground and the suit)
  }
  return t;
}

void BedSynth::render(float* out, int n, float gain, float duck) {
  float w[B_COUNT];
  for (int i = 0; i < B_COUNT; i++) w[i] = want[i].load(std::memory_order_relaxed);
  if (!init) { for (int i = 0; i < B_COUNT; i++) cur[i] = (i == B_ENGINE_PITCH || i == B_ENGINE_L || i == B_ENGINE_R || i == B_WIND_F || i == B_HISS_F || i == B_RUMBLE_F || i == B_DRONE_F || i == B_CRACKLE_RATE || i == B_BREATH_RATE) ? w[i] : 0.f; init = true; }
  // nothing to make and nothing fading out: done
  bool any = false;
  for (int i : {B_AIR, B_FAN, B_HUM, B_BUZZ, B_ENGINE, B_ROAR, B_HYPER, B_WIND, B_HISS, B_RUMBLE, B_DRONE, B_CRACKLE, B_BREATH, B_MURMUR, B_MACHINE, B_STAR})
    any |= cur[i] > 1e-4f || w[i] > 1e-4f;
  if (!any || gain <= 0) return;
  const float dt = (float)n / SR;
  auto ease = [&](int i, float tau) { cur[i] += (w[i] - cur[i]) * std::min(1.f, dt / tau); };
  for (int i : {B_AIR, B_FAN, B_HUM, B_BUZZ, B_ENGINE, B_ROAR, B_HYPER, B_WIND, B_HISS, B_RUMBLE, B_DRONE, B_CRACKLE, B_BREATH, B_MURMUR, B_MACHINE, B_STAR, B_GUST}) ease(i, 2.0f);   // (a crossfade)
  for (int i : {B_WIND_F, B_HISS_F, B_RUMBLE_F, B_DRONE_F, B_CRACKLE_RATE, B_BREATH_RATE}) ease(i, 3.0f);
  ease(B_ENGINE_PITCH, 1.2f); ease(B_ENGINE_L, 0.1f); ease(B_ENGINE_R, 0.1f); ease(B_MUFFLE, 0.3f);
  if (ctr++ % 4 == 0 || !fan.b0) {
    fan.setWA("bandpass", 1100, 1.4); wind.setWA("bandpass", cur[B_WIND_F], 0.8); hiss.setWA("highpass", cur[B_HISS_F], 0.7); roarLp.setWA("lowpass", 250, 0.7);
    static const float MF[3] = {520, 1150, 2450};
    for (int k = 0; k < 3; k++) murB[k].setWA("bandpass", MF[k], 3);
  }
  const float kRum = 1 - std::exp(-(float)TAU2 * cur[B_RUMBLE_F] / SR);
  const float muffleF = 12000.f * std::pow(220.f / 12000.f, cur[B_MUFFLE]), kMuf = 1 - std::exp(-(float)TAU2 * muffleF / SR);
  const float muffleG = 1 - 0.45f * cur[B_MUFFLE];
  const double f0 = 67.5 * cur[B_ENGINE_PITCH], fd = cur[B_DRONE_F];
  const float breathHz = cur[B_BREATH_RATE] / 60.f;
  for (int i = 0; i < n; i++) {
    const double tt = t; t += 1.0 / SR;
    const float wn = r.pm();
    float c = 0, eng = 0;   // centred, and the drive's (panned)
    // the ship's room: low air, a fan's band, the mains' hum, the lights' buzz
    if (cur[B_AIR] > 1e-4f) { lpAir += 0.05f * (wn - lpAir); c += lpAir * 0.10f * cur[B_AIR]; }
    if (cur[B_FAN] > 1e-4f) c += fan.run(r.pm()) * 0.012f * cur[B_FAN];
    if (cur[B_HUM] > 1e-4f) c += (float)(std::sin(TAU2 * 55 * tt) + 0.5 * std::sin(TAU2 * 110 * tt) + 0.25 * std::sin(TAU2 * 165 * tt)) * 0.0035f * cur[B_HUM];
    if (cur[B_BUZZ] > 1e-4f) c += (float)((std::sin(TAU2 * 120 * tt) + 0.6 * std::sin(TAU2 * 240 * tt)) * (0.6 + 0.4 * std::sin(TAU2 * 10 * tt))) * 0.0010f * cur[B_BUZZ];
    // the drive: its partials over 67.5 Hz (135 strongest) with a slow wobble; under way a 20 Hz grain, a turbine's whine, the roar
    if (cur[B_ENGINE] > 1e-4f) {
      ph[0] += f0 / SR; if (ph[0] > 1e6) ph[0] -= 1e6;
      const double p = TAU2 * ph[0];
      const double wob = 1 + 0.12 * std::sin(TAU2 * 0.65 * tt), grain = 1 - 0.35 * cur[B_ROAR] * (0.5 + 0.5 * std::sin(TAU2 * 20 * tt));
      eng += (float)((0.55 * std::sin(p) + std::sin(2 * p) + 0.35 * std::sin(3 * p) + 0.05 * cur[B_ROAR] * std::sin(12 * p)) * wob * grain) * 0.012f * cur[B_ENGINE];
    }
    if (cur[B_ROAR] > 1e-4f) { brownRoar = (brownRoar + r.pm() * 0.08f) * 0.995f; eng += roarLp.run(brownRoar * 6) * 0.03f * cur[B_ROAR]; }
    if (cur[B_HYPER] > 1e-4f) c += (float)((std::sin(TAU2 * 64 * tt) + 0.25 * std::sin(TAU2 * 785 * tt)) * (0.6 + 0.4 * std::sin(TAU2 * 16.7 * tt))) * 0.02f * cur[B_HYPER];
    // the places: wind with gusts, hiss, a rumble, a drone, crackle, a crowd, machines, a star
    if (cur[B_WIND] > 1e-4f) {
      if ((gustT -= 1.f / SR) <= 0) { gustT = 0.8f + r() * 2.5f; gustTarget = 1 - cur[B_GUST] * r(); }
      gust += (gustTarget - gust) * 0.00004f;
      c += wind.run(r.pm()) * 0.08f * cur[B_WIND] * (0.35f + 0.65f * gust);
    }
    if (cur[B_HISS] > 1e-4f) c += hiss.run(r.pm()) * 0.012f * cur[B_HISS] * (float)(0.75 + 0.25 * std::sin(TAU2 * 0.13 * tt));
    if (cur[B_RUMBLE] > 1e-4f) { brownRum = (brownRum + r.pm() * 0.08f) * 0.995f; lpRum += kRum * (brownRum * 6 - lpRum); c += lpRum * 0.06f * cur[B_RUMBLE] * (float)(0.7 + 0.3 * std::sin(TAU2 * 0.08 * tt)); }
    if (cur[B_DRONE] > 1e-4f) c += (float)((std::sin(TAU2 * fd * tt) + 0.8 * std::sin(TAU2 * fd * 1.007 * tt) + 0.3 * std::sin(TAU2 * fd * 1.5 * tt) + 0.15 * std::sin(TAU2 * fd * 2.003 * tt)) * (0.6 + 0.4 * std::sin(TAU2 * 0.11 * tt))) * 0.006f * cur[B_DRONE];
    if (cur[B_CRACKLE] > 1e-4f) { if (r() < cur[B_CRACKLE_RATE] / SR) crack = 0.4f + 0.6f * r(); c += crack * r.pm() * 0.05f * cur[B_CRACKLE]; crack *= 0.992f; }
    if (cur[B_MURMUR] > 1e-4f) {
      for (int k = 0; k < 3; k++) {
        if ((murmT[k] -= 1.f / SR) <= 0) { murmT[k] = 0.12f + r() * 0.22f; }
        const float target = murmT[k] > 0.1f ? 1.f : 0.2f; murm[k] += (target - murm[k]) * 0.0015f;
        c += murB[k].run(r.pm()) * murm[k] * (k == 0 ? 0.02f : k == 1 ? 0.014f : 0.006f) * cur[B_MURMUR];
      }
    }
    if (cur[B_MACHINE] > 1e-4f) c += (float)(std::sin(TAU2 * 48 * tt) + 0.6 * std::sin(TAU2 * 96 * tt) + 0.3 * std::sin(TAU2 * 144 * tt)) * 0.004f * cur[B_MACHINE];
    if (cur[B_STAR] > 1e-4f) c += (float)((std::sin(TAU2 * 33 * tt) + 0.4 * std::sin(TAU2 * 99.2 * tt)) * (0.7 + 0.3 * std::sin(TAU2 * 0.05 * tt))) * 0.008f * cur[B_STAR];
    float L = c + eng * cur[B_ENGINE_L], R = c + eng * cur[B_ENGINE_R];
    // through the suit: low-passed and quieter
    if (cur[B_MUFFLE] > 1e-3f) { muffL += kMuf * (L - muffL); muffR += kMuf * (R - muffR); L = muffL * muffleG; R = muffR * muffleG; }
    // your own breath, in the helmet (never muffled): in through a higher band, out through a lower one
    if (cur[B_BREATH] > 1e-4f) {
      const double cyc = std::fmod(tt * breathHz, 1.0);
      const float e = cyc < 0.4 ? (float)std::pow(std::sin(TAU2 * 0.5 * cyc / 0.4), 2) : cyc < 0.45 ? 0.f : (float)std::pow(std::sin(TAU2 * 0.5 * (cyc - 0.45) / 0.55), 2) * 0.7f;
      const float b = wn * e * 0.006f * cur[B_BREATH];
      L += b; R += b;
    }
    out[2 * i] += L * gain * duck; out[2 * i + 1] += R * gain * duck;
  }
  if (t > 1e6) t -= 1e6;
}

} // namespace dq::snd
