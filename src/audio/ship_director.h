// audio/ship_director.h — the off-world places' sound on the game thread: the warnings' cadence (ShipAlertCadence), the
// live bed's targets (audio/bed.h) with the drive panned to where it is, and the one-shots that dress each place (the
// computers chattering aboard, the hull creaking, thrusters puffing under way; the station's announcements and its
// hangar's ships; each kind of world's vents, creaks, gusts and bubbles; the radio out in open space).
//
// The warnings, the way the references layer them: one alarm sounds at a time (the most severe), the rest are shown;
//   critical  the klaxon four times, 1.6 s apart, then the warning pulse every 4 s; the ship's voice after the klaxons,
//             again every 12 s
//   warning   the pulse every 4 s; the voice 1.4 s in, again every 16 s
//   caution   a chime (the reserve power's every 15 s, low fuel's every 45 s, others every 30 s), the voice once; drifting
//             from the ship: proximity pings quickening from 1.2 s apart to 0.25 s as you near the tractor beam's reach
//   cleared   (a warning or worse) the all-clear chime and the voice saying so
// Everything under an alarm ducks (the mixer: audio/audio.cpp). Every client works this out from the ship's record, so
// everyone aboard hears the same.
#pragma once
#include "audio/audio.h"
#include <map>
#include <string>
#include <vector>

namespace dq::snd {

struct ShipCue { std::string sound; bool voice = false; };

class ShipAlertCadence {
public:
  std::vector<ShipCue> step(double dt, const std::vector<ShipAudio::Alert>& alerts);
  void reset() { live.clear(); later.clear(); top.clear(); }
private:
  struct Live { int level = 1; double age = 0, nextTone = 0, nextVoice = 0; int tones = 0; bool voiced = false; };
  std::map<std::string, Live> live;
  std::vector<std::pair<double, ShipCue>> later;
  std::string top;
  double now = 0;
};

class ShipDirector {
public:
  explicit ShipDirector(struct AudioEngine::Impl& e) : e(e) {}
  void update(double dt, const AudioScene& s);
  // one of the place's own sounds (the computer's chatter, a creak, a station's call): on the World Sounds slider
  void oneShot(const AudioScene& s, const char* name, vec3 at, float range, float vol, float pitch = 1);
private:
  AudioEngine::Impl& e;
  ShipAlertCadence cad;
  double tChat = 6, tCreak = 10, tPuff = 3, tPlace = 8, tPlace2 = 20;
  void cue(const AudioScene& s, const ShipCue& c);
  float rnd();
};

} // namespace dq::snd
