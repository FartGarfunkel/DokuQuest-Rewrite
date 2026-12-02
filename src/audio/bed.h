// audio/bed.h — the places' live background sound, synthesised in the mixer like the wind and the rain: the ship's hum
// and engines, the station's concourse, open space, and each kind of world. One synth of layers, each with a few controls
// the game thread sets (bedTargets: from the scene) and the audio thread eases toward, so a change of place crossfades.
//   the ship    air handlers (low air, a fan's band), the mains hum and the lights' buzz, the drive at the stern (its partials
//               over 67.5 Hz with a slow wobble and, under way, a rough 20 Hz grain and its roar), the jump's drone and whine
//   places      wind (a band with gusts), hiss (dust, sand), rumble (a storm's, lava's), drones (dunes, the deep of space,
//               a star), crackle (lava, radio static), breathing (in a helmet), murmur (a crowd), machinery hum
// Out on the hull or in open space (muffle) everything comes through the suit: low-passed and quieter.
#pragma once
#include "audio/audio.h"
#include "audio/dsp.h"
#include <atomic>

namespace dq::snd {

enum BedParam : int {
  B_AIR, B_FAN, B_HUM, B_BUZZ,                       // the ship's room tone (0..1 each)
  B_ENGINE, B_ENGINE_PITCH, B_ENGINE_L, B_ENGINE_R,  // the drive: level, pitch (x 67.5 Hz), its pan gains (from the stern)
  B_ROAR, B_HYPER,                                   // under way: the roar; the jump: drone and whine
  B_WIND, B_WIND_F, B_GUST,                          // wind: level, the band's centre (Hz), how hard it gusts (0..1)
  B_HISS, B_HISS_F,                                  // dust or sand hissing: level, its high-pass (Hz)
  B_RUMBLE, B_RUMBLE_F,                              // a deep rumble: level, its low-pass (Hz)
  B_DRONE, B_DRONE_F,                                // a slow beating drone: level, its root (Hz)
  B_CRACKLE, B_CRACKLE_RATE,                         // crackle: level, clicks a second
  B_BREATH, B_BREATH_RATE,                           // breathing in a helmet: level, breaths a minute
  B_MURMUR,                                          // a crowd's murmur
  B_MACHINE,                                         // big machinery's hum (a hangar)
  B_STAR,                                            // a star's hum, out in open space near it
  B_MUFFLE,                                          // 0 in the air; 1 through the suit (open space, out on the hull)
  B_COUNT
};

struct BedTargets { float v[B_COUNT] = {}; BedTargets() { v[B_ENGINE_PITCH] = 1; v[B_ENGINE_L] = v[B_ENGINE_R] = 1; v[B_WIND_F] = 400; v[B_HISS_F] = 4000; v[B_RUMBLE_F] = 200; v[B_DRONE_F] = 55; v[B_CRACKLE_RATE] = 20; v[B_BREATH_RATE] = 14; } };

// what should be heard where the listener is (game thread; pure: the sound test checks each place)
BedTargets bedTargets(const AudioScene& s);
// the kind of world a body is, for its sound and its music: "stormy", "volcanic", "airless", "frozen", "dusty", "toxic",
// "lush" (from its card: its storms, its lava, its air, its warmth, its archetype), so a new world gets its kind's
const char* worldSoundKind(const std::string& bodyKey);

class BedSynth {
public:
  void set(const BedTargets& t) { for (int i = 0; i < B_COUNT; i++) want[i].store(t.v[i], std::memory_order_relaxed); }
  void render(float* stereo, int n, float gain, float duck);   // audio thread: adds into the stereo block
  float level(int p) const { return cur[p]; }                   // (tests: where the smoothing has got to)
private:
  std::atomic<float> want[B_COUNT] = {};
  float cur[B_COUNT] = {};
  bool init = false;
  Rng r{4242};
  double ph[16] = {};
  float lpAir = 0, brownRoar = 0, brownRum = 0, lpRum = 0, muffL = 0, muffR = 0, crack = 0, gust = 0, gustT = 0, gustTarget = 0;
  float murm[3] = {}, murmT[3] = {};
  Biquad fan, wind, hiss, roarLp, murB[3];
  double t = 0;
  int ctr = 0;
};

} // namespace dq::snd
