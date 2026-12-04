// audio/audio.h — sound output (miniaudio) and the procedural sound engine. Every sound is
// generated on the fly: resynthesised from the analysed profiles of the resource-pack sounds
// (data/sounds.json, made by tools/port/sound_analyze.py) and from the original game's
// synthesised sounds (game/sfxlib.js, sounds2.js, sound3.js, voices3.js, music.js...).
#pragma once
#include "common/settings.h"

namespace dq {

class World;

// The ship round the listener (the session's audio layer fills it in from the ship's record and the player; client/
// ship_audio.cpp): its hum and engines (audio/ship_bed.h) and its warnings (audio/ship_director.h).
struct ShipAudio {
  enum Drive : int { COLD = 0, IDLE = 1, SPOOLING = 2, CRUISING = 3, JUMPING = 4, STALLED = 5, CRAWLING = 6 };
  bool on = false;          // aboard: in the ship's realm (inside its hull or out on it)
  bool power = false;       // the main power (else the reserve: the air handlers alone, the lamps dark)
  int drive = COLD;
  float spool = 0;          // 0..1 through the spool-up (SPOOLING)
  bool inside = true;       // under the hull's roof (else out on it in open space: heard through the suit, muffled)
  vec3 engine{0}, panel{0}, computer{0};   // the drive at the stern; the alarm panel (the status board); the bridge's computer
  vec3 lo{0}, hi{0};        // the hull's bounds (global): where its thrusters puff and its plates creak
  struct Alert { std::string key; int level = 1; bool tones = true; float urgency = 0; };
  std::vector<Alert> alerts;   // the warnings now, most severe first (sim/ship_alerts.h)
  // flown from the helm (sim/ship_fly.h): the drive's sound follows the thrust as the flames do
  bool flying = false;      // in the air or in space under her own power
  float thr = 0;            // the drive's burn: 0 coasting, 1 full throttle, ~1.4 boosting
  float retro = 0, hover = 0;   // the retro jets (braking), the hover jets (take-off, landing)
  float speed01 = 0;        // her speed against the engine's top (air or space)
  float pulse = 0;          // the pulse drive: 0..1 charging, 1 running, easing out as she drops out
};

// What the game shows the sound engine each frame (the session's audio layer fills it in; game thread).
struct AudioScene {
  bool inWorld = false, paused = false, dead = false, creative = false, eyeWater = false;
  const World* world = nullptr;   // sound3.js: the air around the listener, walls between, the ring of caves
  vec3 player{0}, head{0};
  int dim = 2;                    // DIM_OVERWORLD (world/dims.h)
  float day = 1;                  // env.day: 0.2 (night) .. 1 (day)
  int skyAtHead = 15;             // sky light at the head, 0..15
  double time = 0;                // world clock in seconds (the wind's slow wobble)
  float gust = 0;                 // weather: how hard the wind gusts, 0..1
  float rain = 0;                 // weather: the rain hiss level (WeatherSystem::rainLevel)
  float roof = 0;                 // weather: rain heard on the roof over you (0 in the open): the hiss is muffled, not lost
  float snowK = 0, sandK = 0;     // weather: how hard it snows / blows sand round you (the weather ambience)
  bool above = false;             // weather: you're high above it (its sounds come up from below, lower and softer)
  int netherLand = -1;            // Nether land (gen/nether_lands.h NetherBiome), -1 elsewhere
  std::string place;              // the music of the place: plains forest jungle desert savanna frost peaks swamp ocean village
  bool jukebox = false;           // a jukebox is playing nearby: the music keeps quiet
  std::string jukeboxDisc;        // ...its disc ("sun", "tide"...) and how loud it is here (0..1, by distance)
  float jukeboxGain = 0;
  u32 worldSeed = 0;              // every world its own soundtrack: its pieces are composed from its seed
  int realm = 0;                  // REALM_MAIN, or a side realm (the pocket, his realm)
  bool vacuum = false;            // no air where your head is (open space, an airless world): everything muffled, no wind
  bool offWorld = false;          // aboard the ship or the waystation, or on another world: no birds, no crickets
  bool aboard = false;            // aboard the ship or the waystation: the low hum of its machinery
  ShipAudio ship;                 // the ship round you, when you're aboard it
  bool station = false;           // aboard a station (the waystation, a far star's): its concourse and hangar
  std::string body;               // the world you're on, if not the home world ("moon", "rust", a far world's key): its sound by kind
  bool visor = false, airLow = false;   // your helmet's visor down (your breath in it), its tank running low (faster)
  float starNear = 0;             // out in open space: how near the star is (0..1, its hum)
  std::string music;              // the place's music when off the home world ("space", "station", "ship", "world:<kind>"; "" the land's)
  // the nearest boss within 40 blocks that has turned on the player (music2.js battle music)
  bool boss = false, bossDragon = false, bossEerie = false; float bossHp = 1; u32 bossId = 0;
};

class AudioEngine {
public:
  AudioEngine();
  ~AudioEngine();
  bool init(const Settings& s);
  bool initOffline(const Settings& s);       // no device: pull the mix with mixOffline (tests, tools)
  void shutdown();
  void setListener(vec3 pos, vec3 forward, vec3 up);
  void setVolumes(const Settings& s);
  void setMuted(bool on);   // silence the mix until cleared; the volume sliders are left alone
  // The same calls the original game makes on its `sfx` object (game/audio.js), so ported code keeps
  // its sound names: sfx.play('click') -> play("click"), sfx.playAt('chest', x, y, z) -> playAt("chest", pos),
  // sfx.material('stone', 'dig') -> material("stone", "dig"), sfx.note(...) -> note(...).
  int play(const std::string& name, float volume = 1, float pitch = 1);
  int playAt(const std::string& name, vec3 pos, float range = 28, float volume = 1, float pitch = 1);
  void material(const std::string& mat, const std::string& kind);               // kind: dig, place, step, break, hit, fall, land
  void materialAt(const std::string& mat, const std::string& kind, vec3 pos, float range = 16, float volume = 0.5f);
  void note(const std::string& instrument, int pitch, vec3 pos);                 // note blocks: instrument = the block below's sound
  void voice(const std::string& creature, const std::string& kind, vec3 pos, float pitch = 1);   // say | hurt | death | angry | step
  void stop(int handle);
  // a held sound (a tool's beam): the take made seamless and played round and round until stop(handle); every one stops
  // by itself out of the world
  int playLoop(const std::string& name, float volume = 1);
  void setCategoryVolume(const std::string& cat, float v);   // master | sfx | mobs | music | ambience
  void setScene(const AudioScene& s);
  // the Music Studio (launcher): notes straight onto the music bus, timed on the audio clock
  double audioClock() const;
  void musicNote(int ins, float midi, float dur, float vel, double at);
  void musicClear();
  // the Sound Studio (launcher): play samples of its own (mono, 48 kHz) at a pitch; returns a handle for stop()
  int playSamples(const std::vector<float>& mono48k, float volume = 1, float pitch = 1);
  void update(double dt);           // ambience, music, fades, sounds waiting to be rendered
  bool ok() const;
  // tests and tools
  void mixOffline(float* stereoOut, int frames);              // after initOffline
  std::vector<float> renderSound(const std::string& name, int take = 0, u32 seed = 0);   // one take, mono 48 kHz, no mixer
  std::vector<std::string> soundNames() const;
  void preloadWait(double seconds);                          // let the worker render (tests)
  std::vector<std::string> heard(bool clear = false);         // the sounds made on the fly started lately, by name (tests)
  std::string musicMood() const;                              // the mood of the piece the music is playing ("" none; tests)
  // playtests without a sound card (DQ_AUDIO_OFFLINE / DQ_AUDIO_CAPTURE=file.wav, client/app.cpp): after initOffline, the
  // mix pulled each frame as the device would (the clocks run on), and kept to write as a WAV on shutdown
  void captureTo(const std::string& wavPath);
  void pumpOffline(double dt);
  float bedLevel(int param) const;                           // the live bed's eased level of one of its layers (audio/bed.h; tests)
  struct Impl; std::unique_ptr<Impl> impl;
};

} // namespace dq
