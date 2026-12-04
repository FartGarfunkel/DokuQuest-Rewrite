// tools/test_ship_sounds.cpp — the ship's sound and the off-world places' (audio/ship_sfx.cpp, bed.cpp, ship_director.cpp;
// sim/ship_alerts.cpp; the ship's wiring in sim/ship.cpp), headless:
//   every sound made: a sane length, a level that's heard and never clips, no clicks at its ends; the warnings marked so
//     the rest ducks under them;
//   each measured against the character of the reference sound it answers (docs/research/SHIP_SOUNDS.md): where its
//     energy sits, how its pitch moves, how it pulses;
//   the warnings' cadence (the klaxon four times, then the pulse; the voice after; the all-clear) and the ducking;
//   the beds by place (the ship idle, cold, under way, jumping, out on the hull; a station; each world by its kind);
//   the ship's alerts from its record, and its real events (the breaker, faults, a trip, the beam) raising their sounds
//   in the ship's realm.
#include "audio/audio.h"
#include "audio/engine.h"
#include "audio/bed.h"
#include "audio/ship_sfx.h"
#include "audio/ship_director.h"
#include "audio/music.h"
#include "core/init.h"
#include "common/fs.h"
#include "common/threadpool.h"
#include "sim/events.h"
#include "sim/level.h"
#include "sim/player.h"
#include "sim/ship.h"
#include "sim/ship_alerts.h"
#include "world/dims.h"
#include <cmath>
#include <cstdio>
#include <map>
#include <set>

using namespace dq;
using namespace dq::snd;

static int passes = 0, fails = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }

// ---- measuring ------------------------------------------------------------------------------------------------------
static float peakOf(const std::vector<float>& d) { float m = 0; for (float x : d) m = std::max(m, std::fabs(x)); return m; }
static float rmsDb(const std::vector<float>& d, size_t a = 0, size_t b = 0) {
  if (b == 0 || b > d.size()) b = d.size();
  double e = 0; for (size_t i = a; i < b; i++) e += (double)d[i] * d[i];
  return (float)(10 * std::log10(e / std::max<size_t>(1, b - a) + 1e-12));
}
// the power spectrum of a stretch (Hann, zero-padded to a power of two)
static std::vector<double> spectrum(const std::vector<float>& d, size_t a, size_t len, size_t& N) {
  N = 1; while (N < len) N <<= 1; N = std::max<size_t>(N, 4096);
  std::vector<float> re(N, 0.f), im(N, 0.f);
  for (size_t i = 0; i < len && a + i < d.size(); i++) re[i] = d[a + i] * (float)(0.5 - 0.5 * std::cos(6.283185307 * i / len));
  fft(re, im, false);
  std::vector<double> P(N / 2);
  for (size_t i = 0; i < N / 2; i++) P[i] = (double)re[i] * re[i] + (double)im[i] * im[i];
  return P;
}
static double bandShare(const std::vector<float>& d, double lo, double hi) {
  size_t N; auto P = spectrum(d, 0, std::min<size_t>(d.size(), 1 << 18), N);
  double in = 0, all = 0;
  for (size_t i = 1; i < P.size(); i++) { const double f = (double)i * SR / N; all += P[i]; if (f >= lo && f < hi) in += P[i]; }
  return in / (all + 1e-20);
}
static double peakHz(const std::vector<float>& d, double t0, double t1, double lo = 40, double hi = 20000) {
  const size_t a = (size_t)(t0 * SR), b = std::min(d.size(), (size_t)(t1 * SR));
  if (b <= a + 64) return 0;
  size_t N; auto P = spectrum(d, a, b - a, N);
  double best = 0, bf = 0;
  for (size_t i = 1; i < P.size(); i++) { const double f = (double)i * SR / N; if (f >= lo && f <= hi && P[i] > best) { best = P[i]; bf = f; } }
  return bf;
}
// how many separate bursts (the loudness rising over a threshold, 10 ms frames)
static int bursts(const std::vector<float>& d, float rel = 0.3f) {
  const size_t hop = 480; std::vector<float> e;
  for (size_t i = 0; i + hop <= d.size(); i += hop) { double s = 0; for (size_t k = 0; k < hop; k++) s += (double)d[i + k] * d[i + k]; e.push_back((float)std::sqrt(s / hop)); }
  float m = 0; for (float x : e) m = std::max(m, x);
  int n = 0; bool on = false;
  for (float x : e) { if (!on && x > m * rel) { n++; on = true; } else if (on && x < m * rel * 0.5f) on = false; }
  return n;
}

// ---- recording what the simulation raises ------------------------------------------------------------------------------
struct RecFx : LevelFx {
  Level* lv = nullptr;
  std::vector<std::pair<std::string, int>> sounds;   // name, the realm it was raised in
  void sound(const std::string& n, vec3, float, float, float) override { sounds.push_back({n, lv ? lv->fxRealmNow() : -1}); }
  bool raised(const std::string& n, int realm = -2) const { for (auto& [s, r] : sounds) if (s == n && (realm == -2 || r == realm)) return true; return false; }
};

int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IOLBF, 0);
  std::string ud = "build/scratch/dq-test-ship-sounds";
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) ud = argv[++i];
  std::error_code ec; fs::remove_all(ud, ec);
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  Settings st; st.volume = 1; st.music = 0; st.ambience = 1;
  AudioEngine eng;
  eng.initOffline(st);
  eng.preloadWait(20);
  SfxLibrary& lib = eng.impl->lib;

  // ---- every sound: made, its length, its level, its ends -------------------------------------------------------------
  std::map<std::string, std::vector<float>> R;
  for (const std::string& n : shipSoundNames()) {
    const SoundRef r = lib.resolve(n);
    if (!r) { check(false, n + ": the library makes it"); continue; }
    bool ok = true; std::string why;
    for (int take = 0; take < r.takes; take++) {
      std::vector<float> d = lib.render(r, take, 1);
      if (take == 0) R[n] = d;
      const float len = d.size() / (float)SR, pk = peakOf(d), db = rmsDb(d);
      bool nan = false; for (float x : d) nan |= !std::isfinite(x);
      // (a click: a start off zero, or an end cut off; an onset's knock is no click)
      float ends = std::max(std::fabs(d[0]), std::fabs(d[1])); for (size_t i = 0; i < std::min<size_t>(96, d.size()); i++) ends = std::max(ends, std::fabs(d[d.size() - 1 - i]));
      if (nan) { ok = false; why += " NaN"; }
      if (len < 0.04f || len > 6.5f) { ok = false; why += " length " + std::to_string(len); }
      if (pk > 0.95f || pk < 0.05f) { ok = false; why += " peak " + std::to_string(pk); }
      if (db < -45) { ok = false; why += " rms " + std::to_string(db); }
      if (ends > 0.05f) { ok = false; why += " ends " + std::to_string(ends); }
    }
    check(ok, n + ": " + std::to_string(r.takes) + " take(s), length, level, no clipping, no clicks at its ends" + why);
  }
  for (const char* n : {"ship_caution", "ship_warning", "ship_klaxon", "ship_all_clear", "ship_proximity", "ship_voice_power", "ship_voice_clear", "suit_chime", "suit_empty"})
    check(lib.resolve(n).alert, std::string(n) + ": a warning (the rest ducks under it)");
  for (const char* n : {"ship_engine_start", "ship_door_open", "ship_hull_creak", "ship_ui_blip"}) check(!lib.resolve(n).alert, std::string(n) + ": not a warning");
  // every sound the ship's events play is one the game makes (the names its wiring uses)
  for (const char* n : {"ship_repair_done", "ship_fuel_pour", "ship_breaker", "ship_power_up", "ship_power_down", "ship_sparks", "ship_leak_hiss", "ship_engine_stall",
                        "ship_valve", "ship_engine_start", "ship_jump_charge", "ship_cruise_start", "ship_jump", "ship_arrive", "ship_jump_out", "ship_beam_charge",
                        "ship_beam_cancel", "ship_beam_out", "ship_beam_in", "ship_ui_select", "ship_tractor", "ship_door_open", "ship_door_close",
                        "ship_airlock_open", "ship_airlock_close", "ship_hatch_open", "ship_hatch_close", "ship_liftoff", "ship_ui_open", "ship_ui_close",
                        "ship_ui_blip", "ship_ui_confirm", "ship_ui_deny", "ship_no_fuel", "ship_ui_type", "eruption", "acid_bubble"})
    check((bool)lib.resolve(n), std::string("the event's sound is made: ") + n);

  // ---- each against the reference it answers (the numbers measured from them: docs/research/SHIP_SOUNDS.md) ----------------
  auto& S = R;
  // the drive's idle hum and its start: low (the references' ship engine sits at 80-250 Hz, its power-up's at 76/111/246 Hz)
  check(bandShare(S["ship_power_up"], 0, 260) > 0.6, "power up: most of it under 260 Hz (the generator, 76 Hz and its partials)");
  check(bandShare(S["ship_engine_start"], 0, 260) > 0.5 && S["ship_engine_start"].size() > 3 * SR, "engine start: low and long (a 3 s spool-up)");
  // the jump: a deep boom and a long whoosh (the references' jump: 46-70 Hz under, seconds long)
  check(bandShare(S["ship_jump"], 0, 250) > 0.3 && S["ship_jump"].size() > 3 * SR, "the jump: a deep boom (a third of it under 250 Hz), over 3 s");
  check(peakHz(S["ship_jump_charge"], 0.1, 0.45, 150, 1100) < peakHz(S["ship_jump_charge"], 2.0, 2.45, 150, 1100), "the jump coil's whine climbs as it charges (between the countdown's pips)");
  // the screens: confirm a short bright beep; a blip at 2 kHz; no fuel: two buzzes falling from 1.75 kHz
  {   // (the reference's own confirm now, resynthesised: data/sounds_more.*, tools/port/sound_import.py)
    const double f = peakHz(S["ship_ui_confirm"], 0, 0.14);
    check(S["ship_ui_confirm"].size() < 0.7 * SR && f > 600 && f < 5000, "confirm: a short bright beep (" + std::to_string((int)f) + " Hz)");
  }
  check(std::fabs(peakHz(S["ship_ui_blip"], 0, 0.08) - 2040) < 60, "a touch's blip at 2 kHz");
  { const double a = peakHz(S["ship_no_fuel"], 0, 0.2, 1000, 2500), b = peakHz(S["ship_no_fuel"], 0.3, 0.48, 1000, 2500);
    check(a > 1450 && a < 1850 && b < a && bursts(S["ship_no_fuel"]) == 2, "no fuel: two buzzes falling (" + std::to_string((int)a) + " then " + std::to_string((int)b) + " Hz)"); }
  check(bursts(S["ship_ui_deny"]) == 2 && bandShare(S["ship_ui_deny"], 2000, 24000) > 0.5, "deny: two buzzy bursts, high");
  // the warnings: the klaxon's horn whoops up from ~170 Hz to ~350 Hz; the warning three chirps; the caution two notes falling
  { const double a = peakHz(S["ship_klaxon"], 0.0, 0.15, 120, 600), b = peakHz(S["ship_klaxon"], 0.6, 1.1, 120, 600);
    check(a > 140 && a < 240 && b > 300 && b < 400, "the klaxon whoops up (" + std::to_string((int)a) + " -> " + std::to_string((int)b) + " Hz)"); }
  check(bursts(S["ship_warning"], 0.25f) >= 3 && bandShare(S["ship_warning"], 800, 8000) > 0.7, "the warning pulse: three chirps between 1 and 3 kHz");
  check(peakHz(S["ship_caution"], 0, 0.3, 300, 2000) > peakHz(S["ship_caution"], 0.4, 1.0, 300, 2000), "the caution chime: two notes falling");
  // the teleporter: its charge climbs; the beam out sweeps up; the beam in starts with a bright zap
  check(peakHz(S["ship_beam_charge"], 0.2, 0.8, 120, 1000) < peakHz(S["ship_beam_charge"], 2.2, 2.9, 120, 1000), "the beam's charge climbs");
  check(bandShare(std::vector<float>(S["ship_beam_in"].begin(), S["ship_beam_in"].begin() + SR / 10), 2500, 24000) > 0.3, "the beam in: a bright zap first");
  // doors: short, a hiss up high and a knock down low (the references' ship doors: under half a second, 180 Hz and 2.5-8 kHz)
  check(S["ship_door_open"].size() < 0.75 * SR && bandShare(S["ship_door_open"], 2500, 24000) > 0.05 && bandShare(S["ship_door_open"], 80, 800) > 0.1, "a ship's door: short, a hiss and a knock");
  check(bandShare(S["ship_airlock_close"], 0, 300) > 0.2, "an airlock shutting: a deep clank home");
  // the voice: buzzy formants in the speech band, the syllables apart
  check(bandShare(S["ship_voice_power"], 300, 3500) > 0.6 && bursts(S["ship_voice_power"], 0.4f) >= 3, "the ship's voice: a buzz in the speech band, syllable by syllable");

  // ---- the warnings' cadence ------------------------------------------------------------------------------------------
  auto run = [](ShipAlertCadence& c, std::vector<ShipAudio::Alert> a, double secs, std::vector<std::pair<double, std::string>>& out, double& t) {
    for (double end = t + secs; t < end - 1e-9; t += 0.05) for (auto& q : c.step(0.05, a)) out.push_back({t, q.sound});
  };
  {
    ShipAlertCadence c; std::vector<std::pair<double, std::string>> got; double t = 0;
    run(c, {{"power", SHIP_CRITICAL, true, 0}}, 13, got, t);
    std::vector<double> klax, warn, voice;
    for (auto& [at, n] : got) { if (n == "ship_klaxon") klax.push_back(at); if (n == "ship_warning") warn.push_back(at); if (n == "ship_voice_power") voice.push_back(at); }
    check(klax.size() == 4 && std::fabs(klax[0]) < 0.06 && std::fabs(klax[3] - 4.8) < 0.11, "critical: the klaxon four times, 1.6 s apart");
    check(voice.size() == 1 && std::fabs(voice[0] - 6.4) < 0.11, "critical: the voice after the klaxons");
    check(warn.size() == 2 && std::fabs(warn[0] - 8.0) < 0.11 && std::fabs(warn[1] - 12.0) < 0.11, "critical: then the warning pulse every 4 s");
    got.clear(); run(c, {}, 2, got, t);
    bool clear = false, said = false; for (auto& [at, n] : got) { clear |= n == "ship_all_clear"; said |= n == "ship_voice_clear"; }
    check(clear && said, "cleared: the all-clear and the voice saying so");
  }
  {
    ShipAlertCadence c; std::vector<std::pair<double, std::string>> got; double t = 0;
    run(c, {{"leak", SHIP_WARNING, true, 0}, {"fuel", SHIP_CAUTION, true, 0}}, 9, got, t);
    int warn = 0, chime = 0, voice = 0; for (auto& [at, n] : got) { warn += n == "ship_warning"; chime += n == "ship_caution"; voice += n == "ship_voice_leak"; }
    check(warn == 3 && voice == 1 && chime == 0, "warning: the pulse every 4 s, the voice once in 9 s; a lesser alert waits its turn");
  }
  {
    ShipAlertCadence c; std::vector<std::pair<double, std::string>> got; double t = 0;
    run(c, {{"emergency", SHIP_CAUTION, true, 0}}, 31, got, t);
    int chime = 0, voice = 0; for (auto& [at, n] : got) { chime += n == "ship_caution"; voice += n == "ship_voice_emergency"; }
    check(chime == 3 && voice == 1, "caution (the reserve power): a chime every 15 s, the voice once");
  }
  {
    ShipAlertCadence a, b; std::vector<std::pair<double, std::string>> ga, gb; double ta = 0, tb = 0;
    run(a, {{"range", SHIP_CAUTION, true, 0.f}}, 6, ga, ta); run(b, {{"range", SHIP_CAUTION, true, 1.f}}, 6, gb, tb);
    int na = 0, nb = 0; for (auto& p : ga) na += p.second == "ship_proximity"; for (auto& p : gb) nb += p.second == "ship_proximity";
    check(nb > na * 3 && na >= 4, "drifting: the proximity pings quicken as you near the tractor's reach (" + std::to_string(na) + " -> " + std::to_string(nb) + " in 6 s)");
  }
  {
    ShipAlertCadence c; std::vector<std::pair<double, std::string>> got; double t = 0;
    run(c, {{"air", SHIP_WARNING, false, 0}}, 6, got, t);
    int tones = 0, voice = 0; for (auto& [at, n] : got) { tones += n == "ship_warning"; voice += n == "ship_voice_air"; }
    check(tones == 0 && voice == 1, "the suit's air: its own chimes (no ship tones), the voice once");
  }

  // ---- the beds by place ------------------------------------------------------------------------------------------------
  auto aboard = [](int drive, bool power, bool inside = true) {
    AudioScene s; s.inWorld = true; s.offWorld = s.aboard = true; s.skyAtHead = inside ? 0 : 15;
    s.ship.on = true; s.ship.power = power; s.ship.drive = drive; s.ship.inside = inside; s.ship.engine = vec3(0, 0, 10); s.head = vec3(0, 0, 0);
    return s;
  };
  {
    const BedTargets idle = bedTargets(aboard(ShipAudio::IDLE, true)), cold = bedTargets(aboard(ShipAudio::COLD, false)), cruise = bedTargets(aboard(ShipAudio::CRUISING, true)),
                     jump = bedTargets(aboard(ShipAudio::JUMPING, true)), out = bedTargets(aboard(ShipAudio::IDLE, true, false)), dead = bedTargets(aboard(ShipAudio::CRUISING, false));
    check(idle.v[B_AIR] > 0.9f && idle.v[B_HUM] > 0.9f && idle.v[B_ENGINE] > 0.2f && idle.v[B_ROAR] == 0, "aboard, idle: the air handlers, the mains' hum, the drive idling");
    check(cold.v[B_AIR] > 0.3f && cold.v[B_HUM] == 0 && cold.v[B_ENGINE] == 0, "on the reserve: the air handlers alone");
    check(cruise.v[B_ENGINE] > idle.v[B_ENGINE] && cruise.v[B_ENGINE_PITCH] > 1.2f && cruise.v[B_ROAR] > 0.3f, "under way: the drive louder and higher, its roar");
    check(jump.v[B_HYPER] > 0.9f, "jumping: the jump's drone and whine");
    check(dead.v[B_ENGINE] == 0, "no power: no drive");
    check(out.v[B_MUFFLE] > 0.9f && out.v[B_AIR] == 0 && out.v[B_DRONE] > 0 && out.v[B_CRACKLE] > 0, "out on the hull: through the suit, the deep of space, the radio's static");
    AudioScene far = aboard(ShipAudio::IDLE, true); far.head = vec3(0, 0, -30);
    check(bedTargets(far).v[B_ENGINE] < idle.v[B_ENGINE] && bedTargets(far).v[B_ENGINE] > 0.1f, "the drive quieter far from the stern, still felt through the deck");
  }
  {
    AudioScene s; s.inWorld = true; s.offWorld = s.aboard = s.station = true; s.skyAtHead = 0;
    const BedTargets t = bedTargets(s);
    check(t.v[B_MURMUR] > 0.9f && t.v[B_MACHINE] > 0.3f && t.v[B_AIR] > 0.5f, "a station: the concourse's murmur, its machines and air");
  }
  check(std::string(worldSoundKind("moon")) == "airless" && std::string(worldSoundKind("rust")) == "dusty" && std::string(worldSoundKind("thane")) == "stormy" &&
        std::string(worldSoundKind("brimstone")) == "volcanic", "the home system's worlds by kind: the Moon airless, Rust dusty, Thane stormy, Brimstone volcanic");
  {
    auto on = [](const char* body, bool vacuum, bool visor) { AudioScene s; s.inWorld = true; s.offWorld = true; s.body = body; s.vacuum = vacuum; s.visor = visor; s.skyAtHead = 15; return bedTargets(s); };
    const BedTargets moon = on("moon", true, true), rust = on("rust", false, true), thane = on("thane", false, true), brim = on("brimstone", true, true);
    check(moon.v[B_WIND] == 0 && moon.v[B_BREATH] > 0.9f && moon.v[B_MUFFLE] > 0.9f && moon.v[B_CRACKLE] > 0, "the Moon: no wind, your breath in the helmet, the radio's static, all through the suit");
    check(rust.v[B_WIND] > 0.4f && rust.v[B_HISS] > 0.3f && rust.v[B_DRONE] > 0.2f, "Rust: a thin wind, the dust's hiss, the dunes' drone");
    check(thane.v[B_WIND] > 0.8f && thane.v[B_GUST] > 0.8f && thane.v[B_RUMBLE] > 0.4f, "Thane: the storm's wind in gusts, its rumble");
    check(brim.v[B_RUMBLE] > 0.8f && brim.v[B_CRACKLE] > 0.4f, "Brimstone: the lava's rumble and crackle");
    AudioScene home; home.inWorld = true; const BedTargets h = bedTargets(home);
    float sum = 0; for (float x : h.v) sum += x;
    check(h.v[B_WIND] == 0 && h.v[B_ENGINE] == 0 && h.v[B_MURMUR] == 0, "the home world: no bed (its own ambience)");
    (void)sum;
  }

  // ---- the music off the home world: a style per place, composed by the game ------------------------------------------------
  {
    check(placeMusicMood("space", 0.1f) == "space" && placeMusicMood("space", 0.9f) == "space2" && placeMusicMood("station", 0.5f) == "station" &&
          placeMusicMood("ship", 0.1f) == "ship" && placeMusicMood("world:volcanic", 0.5f) == "world_volcanic" && placeMusicMood("world:airless", 0.9f) == "world_airless" &&
          placeMusicMood("world:somethingnew", 0.5f) == "world_lush" && placeMusicMood("", 0.5f).empty(), "each place its music: space, the station, the ship, each world by its kind");
    auto stats = [](const std::vector<MusicNote>& n, double& dur, double& rate, std::set<int>& ins) {
      dur = n.empty() ? 0 : n.back().t; rate = n.size() / std::max(1.0, dur); for (auto& x : n) ins.insert(x.ins);
    };
    double dS, rS, dSt, rSt, dSh, rSh; std::set<int> iS, iSt, iSh;
    const auto sp = composeMusic("space", 7), st2 = composeMusic("station", 7), sh = composeMusic("ship", 7);
    stats(sp, dS, rS, iS); stats(st2, dSt, rSt, iSt); stats(sh, dSh, rSh, iSh);
    int echoes = 0;
    for (size_t i = 0; i < sp.size(); i++) for (size_t j = i + 1; j < sp.size() && sp[j].t < sp[i].t + 1.5; j++)
      if (sp[j].ins == sp[i].ins && sp[j].m == sp[i].m && sp[j].v < sp[i].v * 0.5f && sp[j].t > sp[i].t + 0.3) { echoes++; break; }
    check(dS > 90 && iS.count(MI_PAD) && iS.count(MI_DRONE) && echoes > 40, "space: a long slow piece, pads over a drone, its arpeggio echoing into the hall (" + std::to_string((int)dS) + " s, " + std::to_string(echoes) + " echoes)");
    check(rSt > rS && iSt.count(MI_SHAKER) && iSt.count(MI_MARIMBA), "the station: busier than space, a light pulse (a shaker), marimba");
    check(iSh.count(MI_PIANO) && iSh.count(MI_STRINGS) && !iSh.count(MI_SHAKER), "the ship: homely (piano, guitar, harp over strings), no beat");
    std::set<std::string> leads;
    for (const char* k : {"world_lush", "world_frozen", "world_airless", "world_dusty", "world_volcanic", "world_toxic", "world_stormy", "space2"}) {
      const auto n = composeMusic(k, 3);
      std::set<int> ins; double d, r; stats(n, d, r, ins);
      std::string key; for (int i : ins) key += std::to_string(i) + ",";
      leads.insert(key);
      check(n.size() > 40 && d > 40, std::string(k) + ": composed (" + std::to_string(n.size()) + " notes, " + std::to_string((int)d) + " s)");
    }
    check(leads.size() == 8, "every world kind its own instruments");
  }

  // ---- the mix: the bed's level aboard, louder under way, ducked under an alarm, never clipping --------------------------
  {
    auto mixFor = [&](const AudioScene& sc, double secs, const char* alarm) {
      eng.setScene(sc);
      std::vector<float> out; std::vector<float> buf(2 * 480);
      for (int k = 0; k < (int)(secs * 100); k++) {
        if (alarm && k == (int)(secs * 100) - 100) { eng.play(alarm); eng.preloadWait(5); }   // (its take made before the clock runs on)
        eng.update(0.01); eng.mixOffline(buf.data(), 480); out.insert(out.end(), buf.begin(), buf.end());
      }
      return out;
    };
    AudioScene idle = aboard(ShipAudio::IDLE, true), cruise = aboard(ShipAudio::CRUISING, true);
    idle.paused = cruise.paused = false;
    const auto a = mixFor(idle, 6, nullptr);
    const float dbIdle = rmsDb(a, a.size() - 2 * SR * 2, a.size());
    const auto b = mixFor(cruise, 6, nullptr);
    const float dbCruise = rmsDb(b, b.size() - 2 * SR * 2, b.size());
    check(dbIdle > -60 && dbIdle < -30, "aboard, idle: the room tone low, felt more than heard (" + std::to_string(dbIdle) + " dB)");
    check(dbCruise > dbIdle + 3, "under way: the drive louder (" + std::to_string(dbCruise) + " dB)");
    eng.heard(true);
    const auto c = mixFor(cruise, 3, "ship_klaxon");
    bool klax = false; for (auto& n : eng.heard()) klax |= n == "ship_klaxon";
    check(klax && eng.impl->duck < 0.8f, "under a klaxon the rest ducks (to " + std::to_string(eng.impl->duck) + ")");
    check(peakOf(c) < 1.0f, "the mix under the klaxon never clips (peak " + std::to_string(peakOf(c)) + ")");
    AudioScene off; eng.setScene(off);
    for (int k = 0; k < 300; k++) eng.update(0.01);
  }

  // ---- the ship's alerts from its record, and its real events raising their sounds in its realm -----------------------------
  {
    ThreadPool pool(1); EventBus bus;
    LevelInfo info; info.name = "ShipSounds"; info.seedText = "shipsounds"; info.mode = "survival"; info.rules = json{{"shipStart", true}, {"shipFaults", 0}};
    auto lv = Level::create(userSub("saves"), info, &pool, &bus);
    RecFx fx; fx.lv = lv.get(); lv->fx = &fx;
    auto pp = std::make_unique<Player>(); pp->name = "Crew"; pp->mode = "survival"; pp->noGravity = true;
    Player& p = *static_cast<Player*>(lv->spawn(std::move(pp)));
    lv->tick(TICK_DT);
    auto keys = [&](const Player* who) { std::string s; for (auto& a : shipAlerts(*lv, who)) s += a.key + " "; return s; };
    check(keys(nullptr) == "emergency ", "waking aboard: the reserve power's caution (" + keys(nullptr) + ")");
    json& rec = lv->info.data["ship"];
    rec["power"] = true; rec["level"] = 7; rec["fuel"] = 30;
    check(keys(nullptr).empty(), "power on, the tank full: no alerts");
    rec["fuel"] = 5;
    check(keys(nullptr) == "fuel ", "the tank under a quarter: fuel low");
    fx.sounds.clear();
    shipStartFault(*lv, "breaker");
    check(shipAlerts(*lv, nullptr)[0].key == "power" && shipAlerts(*lv, nullptr)[0].level == SHIP_CRITICAL, "the breaker trips: power failure, critical, first");
    check(fx.raised("ship_power_down", REALM_SHIP) && fx.raised("ship_engine_stall", REALM_SHIP), "the breaker's bang and the power spinning down, in the ship's realm; the drive stalls");
    check(!fx.raised("alarm"), "no old alarm: each crewmate's warnings are their own (from the record)");
    rec.erase("fault"); fx.sounds.clear();
    shipStartFault(*lv, "coil");
    check(keys(nullptr).rfind("drive", 0) == 0 && fx.raised("ship_sparks", REALM_SHIP), "a coil shorts: a drive fault, its sparks");
    rec.erase("fault"); fx.sounds.clear();
    shipStartFault(*lv, "leak");
    check(keys(nullptr).rfind("leak", 0) == 0 && fx.raised("ship_leak_hiss", REALM_SHIP), "the fuel line leaks: a fuel leak, its hiss");
    rec.erase("fault"); rec["fuel"] = 30; fx.sounds.clear();
    p.realm = REALM_SHIP;
    const bool went = shipTravel(*lv, p, "moon");
    check(went && fx.raised("ship_engine_start", REALM_SHIP), "setting off: the drive spools up, in the ship's realm");
    for (int k = 0; k < 4 * 30; k++) lv->tick(TICK_DT);
    check(fx.raised("ship_cruise_start", REALM_SHIP), "under way: the cruise's surge");
    lv->info.data["ship"]["travel"]["t"] = 3 + lv->info.data["ship"]["travel"].value("cruise", 0.0);
    lv->tick(TICK_DT);
    check(fx.raised("ship_arrive", REALM_SHIP), "arriving: the drive spooling down");
  }

  printf("\n%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
