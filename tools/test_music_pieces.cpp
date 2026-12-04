// tools/test_music_pieces.cpp — the recorded music pieces and the effects brought in by tools/port/sound_import.py
// (data/music.*, data/sounds_more.*): they load, a piece streams in stretches the same as it renders in one go, the title
// screen plays its piece through the music bus, and the sounds the game had none for are made now. build/test_music_pieces
#include "audio/audio.h"
#include "audio/engine.h"
#include "audio/music.h"
#include "audio/ship_director.h"
#include "core/init.h"
#include "common/fs.h"
#include <cmath>
#include <cstdio>
#include <functional>
#include <thread>

using namespace dq;
using namespace dq::snd;

static int passes = 0, fails = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }

// the loudness every 50 ms, in dB
static std::vector<double> env(const std::vector<float>& d) {
  const size_t B = SR / 20; std::vector<double> v;
  for (size_t a = 0; a + B <= d.size(); a += B) { double e = 0; for (size_t i = a; i < a + B; i++) e += (double)d[i] * d[i]; v.push_back(10 * std::log10(e / B + 1e-10)); }
  return v;
}

int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IOLBF, 0);
  std::string ud = "build/scratch/dq-test-music-pieces";
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) ud = argv[++i];
  std::error_code ec; fs::remove_all(ud, ec);
  CoreOptions co; co.server = true; co.userDirOverride = ud;
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  Settings st; st.volume = 1; st.music = 1; st.ambience = 0;
  AudioEngine eng;
  eng.initOffline(st);
  eng.preloadWait(20);
  SfxLibrary& lib = eng.impl->lib;
  const PackSounds& mus = lib.music();

  // ---- the pieces ---------------------------------------------------------------------------------------------------
  check(mus.pieces().size() >= 40, "the recorded pieces load (" + std::to_string(mus.pieces().size()) + ")");
  auto has = [&](const std::string& tag) { for (auto& [n, ts] : mus.pieces()) for (auto& t : ts) if (t == tag) return true; return false; };
  for (const char* tag : {"menu", "surface", "surface:night", "cave", "nether", "end", "space", "ship", "station", "world_frozen", "world_dusty", "world_volcanic", "battle"})
    check(has(tag), std::string("a piece for ") + tag);
  auto menu = mus.unpack("menu_theme");
  check(menu && menu->n > SR * 500, "the title's piece unpacks (" + std::to_string(menu ? menu->n / SR : 0) + " s)");

  // ---- a piece streamed in odd stretches sounds as it does rendered whole ----------------------------------------------
  auto prof = mus.unpack("boss_fury");
  check(prof != nullptr, "a short piece unpacks");
  if (prof) {
    std::vector<float> whole = mus.render(*prof, 5), streamed;
    ProfileStream ps(mus, prof, 9);
    while (!ps.done()) { auto d = ps.next(100003); if (d.empty()) break; streamed.insert(streamed.end(), d.begin(), d.end()); }
    check(streamed.size() == whole.size(), "the stream runs the whole length (" + std::to_string(streamed.size()) + " / " + std::to_string(whole.size()) + ")");
    auto a = env(whole), b = env(streamed);
    const size_t n = std::min(a.size(), b.size());
    double ma = 0, mb = 0, d = 0; for (size_t i = 0; i < n; i++) { ma += a[i]; mb += b[i]; d += std::fabs(a[i] - b[i]); }
    ma /= n; mb /= n; d /= n;
    double sab = 0, saa = 0, sbb = 0; for (size_t i = 0; i < n; i++) { sab += (a[i] - ma) * (b[i] - mb); saa += (a[i] - ma) * (a[i] - ma); sbb += (b[i] - mb) * (b[i] - mb); }
    const double r = sab / std::sqrt(saa * sbb + 1e-20);
    char buf[160]; snprintf(buf, sizeof buf, "streamed = rendered: loudness every 50 ms within %.2f dB on average, r %.3f, levels %.1f / %.1f dB", d, r, ma, mb);
    check(d < 1.0 && r > 0.97 && std::fabs(ma - mb) < 0.5, buf);
    bool fin = true; for (float x : streamed) fin &= std::isfinite(x) && std::fabs(x) <= 1.f;
    check(fin, "the stream stays finite and under full scale");
  }

  // ---- the effects ----------------------------------------------------------------------------------------------------
  for (const char* n : {"anvil_use", "bite", "break", "breeze_shoot", "click_on", "dig_stone", "fire_ignite", "page", "piston", "swing_light",
                        "ship_airlock_open", "ship_airlock_close", "ship_beam_out", "ship_beam_in", "ship_ui_deny", "ship_no_fuel", "jet_burn",
                        "ship_door_open", "ship_door_close", "ship_ui_confirm", "ship_jump", "ship_jump_out", "ship_repair_done",
                        "mt_mode", "mt_battery", "mt_empty", "mt_overheat", "mt_cooled", "mt_bolt", "mt_scan", "mt_beam_start", "mt_beam_loop", "mt_beam_stop",
                        "scan_pulse", "scan_found", "scan_none", "weld", "fab_start", "item_take", "item_lay", "module_remove", "jet_refuel",
                        "suit_air_refill", "hazard_recharge", "swing_heavy", "dye_use", "door_locked", "amethyst_chime",
                        "wool_place", "wood_place", "chain_place", "ghast_moan", "ghast_fireball"}) {
    SoundRef r = lib.resolve(n);
    float pv = 1, vol = 1;
    std::vector<float> d = r ? lib.render(r, 0, 1, &pv, &vol) : std::vector<float>{};
    float pk = 0; for (float x : d) pk = std::max(pk, std::fabs(x) * vol);   // (as played: the take's own volume)
    check(r.kind == SoundRef::Pack && d.size() > SR / 50 && pk > 0.05f, std::string(n) + ": made from its recording's profile (" + r.key + ", " +
          std::to_string(d.size()) + " samples, peak " + std::to_string(pk) + ")");
  }

  // ---- a held sound (the multitool's beam) loops seamlessly until stopped ------------------------------------------
  {
    AudioScene w; w.inWorld = true; eng.setScene(w);
    const int h = eng.playLoop("mt_beam_loop", 0.8f);
    auto run = [&](double secs) { double e2 = 0; int n = 0; for (int i = 0; i < (int)(secs * 60); i++) { eng.update(1.0 / 60);
      std::vector<float> mix(800 * 2); eng.mixOffline(mix.data(), 800); for (float x : mix) e2 += (double)x * x; n += 1600;
      std::this_thread::sleep_for(std::chrono::milliseconds(2)); } return 10 * std::log10(e2 / std::max(1, n) + 1e-12); };
    for (int q = 0; q < 40 && run(0.25) < -60; q++) {}   // (its take rendered: the worker may be busy)
    const double heldA = run(2.0), heldB = run(2.0);   // past the 3 s take: still going
    eng.stop(h); run(0.3);
    const double after = run(1.0);
    char buf[160]; snprintf(buf, sizeof buf, "the beam's hum loops (%.0f / %.0f dB over 4 s of a 3 s take) and stops (%.0f dB)", heldA, heldB, after);
    check(h != 0 && heldA > -50 && heldB > -50 && std::fabs(heldA - heldB) < 6 && after < -90, buf);
    eng.setScene(AudioScene());
  }

  // ---- the volume sliders (Options -> Audio, settings.json) scale every sound, live, and 0 is silence ----------------------
  {
    AudioScene w; w.inWorld = true; eng.setScene(w);
    const Settings st0 = st;
    st.music = 0;   // (no piece of the world's own under these)
    auto level = [&](double secs, const std::function<void()>& each = nullptr) { double e2 = 0; int n = 0;
      for (int i = 0; i < (int)(secs * 60); i++) { if (each) each(); eng.update(1.0 / 60);
        std::vector<float> mix(800 * 2); eng.mixOffline(mix.data(), 800); for (float x : mix) e2 += (double)x * x; n += 1600;
        std::this_thread::sleep_for(std::chrono::milliseconds(2)); }
      return 10 * std::log10(e2 / std::max(1, n) + 1e-12); };
    auto ab = [&](const Settings& A, const Settings& B, double secs, const std::function<void()>& each = nullptr) { double eA = 0, eB = 0;
      for (int i = 0; i < (int)(secs * 60); i++) { const bool isA = i % 2 == 0; eng.setVolumes(isA ? A : B); if (each) each(); eng.update(1.0 / 60);
        std::vector<float> mix(800 * 2); eng.mixOffline(mix.data(), 800); double e2 = 0; for (float x : mix) e2 += (double)x * x; (isA ? eA : eB) += e2;
        std::this_thread::sleep_for(std::chrono::milliseconds(2)); }
      eng.setVolumes(A); return 10 * std::log10((eB + 1e-30) / (eA + 1e-30)); };
    auto with = [&](float master, float sfx, float amb) { Settings v = st; v.volume = master; v.sfxVol = sfx; v.ambience = amb; return v; };
    auto set = [&](float master, float, float amb, float mobs) { Settings v = st; v.volume = master; v.ambience = amb; v.mobVol = mobs; eng.setVolumes(v); };
    // a held sound (the beam's hum) while the sliders move under it
    set(1, 1, 1, 1);
    const int h = eng.playLoop("mt_beam_loop", 0.8f);
    for (int q = 0; q < 40 && level(0.25) < -60; q++) {}
    const double l1 = level(1.0), l5 = ab(with(1, 1, 1), with(0.5f, 1, 1), 4); set(0, 1, 1, 1); level(0.1); const double l0 = level(1.0);
    eng.stop(h); set(1, 1, 1, 1); level(0.5);
    char buf[260]; snprintf(buf, sizeof buf, "Master scales a playing loop live: %.1f dB at 100%%, %.1f dB at 50%% (want -6), %.0f at 0", l1, l5, l0);
    check(std::fabs(l5 + 6.02) < 0.5 && l0 < -100, buf);
    // the ship's sounds, played again and again: a screen's blip and the power coming up (Sound Effects), the computer's
    // chatter from the ship director (World Sounds, with the hum)
    int k = 0;
    auto shipFx = [&] { if (k++ % 7 == 0) { eng.play("ship_ui_blip", 0.8f); eng.playAt("ship_power_up", vec3(0, 1, 2), 24, 0.8f); } };
    for (int q = 0; q < 40 && level(0.25, shipFx) < -60; q++) {}   // (their takes rendered)
    const double s1 = level(1.0, shipFx), sM = ab(with(1, 1, 1), with(0.5f, 1, 1), 6, shipFx), sS = ab(with(1, 1, 1), with(1, 0.5f, 1), 6, shipFx),
                 sW = ab(with(1, 1, 1), with(1, 1, 0), 6, shipFx);
    { Settings v = with(1, 0, 1); eng.setVolumes(v); } const double s0 = level(1.0, shipFx);
    { Settings v = with(0, 1, 1); eng.setVolumes(v); } const double sZ = level(1.0, shipFx);
    { Settings v = with(1, 1, 1); eng.setVolumes(v); } level(0.5);
    snprintf(buf, sizeof buf, "the ship's sounds: %.1f dB; Master 50%% %.1f, Sound Effects 50%% %.1f (want -6 each); World Sounds 0 %.1f (unchanged); Sound Effects 0 %.0f, Master 0 %.0f",
             s1, sM, sS, sW, s0, sZ);
    check(s1 > -60 && std::fabs(sM + 6.02) < 1.0 && std::fabs(sS + 6.02) < 1.0 && std::fabs(sW) < 1.0 && s0 < -100 && sZ < -100, buf);
    // a place's sounds (the ship's chatter, a creak, a station's call: CAT_PLACE) on World Sounds: a held one heard while the
    // sliders move, and the chatter itself gone at 0
    {
      { Settings v = st; v.ambience = 1; eng.setVolumes(v); }
      SoundRef r = lib.resolve("mt_beam_loop"); AudioCmd c; c.gL = c.gR = 0.8f; c.loop = true; c.cat = CAT_PLACE;
      const int hp = eng.impl->start(r, c, 1); for (int q = 0; q < 40 && level(0.25) < -60; q++) {}
      const double q1 = level(1.0), qW = ab(with(1, 1, 1), with(1, 1, 0.5f), 4), qM = ab(with(1, 1, 1), with(0.5f, 1, 1), 4), qS = ab(with(1, 1, 1), with(1, 0.5f, 1), 4);
      { Settings v = st; v.ambience = 0; eng.setVolumes(v); } level(0.1); const double q0 = level(1.0);
      eng.stop(hp); level(0.3);
      double ch = 0; k = 0;
      { Settings v = st; v.ambience = 0; eng.setVolumes(v); }
      ch = level(3.0, [&] { if (k++ % 31 == 0) eng.impl->shipDir->oneShot(w, "ship_computer_chatter", vec3(0, 1, 2), 14, 0.7f); });
      { Settings v = st; v.ambience = 1; eng.setVolumes(v); } k = 0;
      const double chOn = level(3.0, [&] { if (k++ % 31 == 0) eng.impl->shipDir->oneShot(w, "ship_computer_chatter", vec3(0, 1, 2), 14, 0.7f); });
      snprintf(buf, sizeof buf, "a place's sounds (%.1f dB): World Sounds 50%% %.1f, Master 50%% %.1f (want -6 each), Sound Effects 50%% %.1f (unchanged), World Sounds 0 %.0f; the ship's chatter %.0f dB, at World Sounds 0 %.0f",
               q1, qW, qM, qS, q0, chOn, ch);
      check(hp != 0 && std::fabs(qW + 6.02) < 0.5 && std::fabs(qM + 6.02) < 0.5 && std::fabs(qS) < 0.5 && q0 < -100 && chOn > -70 && ch < -100, buf);
    }
    // the beam's hum on the Sound Effects slider, live
    { Settings v = st; eng.setVolumes(v); }
    const int h2 = eng.playLoop("mt_beam_loop", 0.8f); for (int q = 0; q < 40 && level(0.25) < -60; q++) {}
    const double b5 = ab(with(1, 1, 1), with(1, 0.5f, 1), 4), bW = ab(with(1, 1, 1), with(1, 1, 0.5f), 4);
    { Settings v = st; v.sfxVol = 0; eng.setVolumes(v); } level(0.1); const double b0 = level(1.0);
    eng.stop(h2); { Settings v = st; eng.setVolumes(v); } level(0.3);
    snprintf(buf, sizeof buf, "Sound Effects scales the playing hum live: %.1f dB at 50%% (want -6), World Sounds 50%% %.1f (unchanged), %.0f at 0", b5, bW, b0);
    check(std::fabs(b5 + 6.02) < 0.5 && std::fabs(bW) < 0.5 && b0 < -100, buf);
    st = st0; eng.setVolumes(st);
    eng.setScene(AudioScene());
  }

  // ---- the title screen: its piece on the music bus -----------------------------------------------------------------
  AudioScene sc; sc.inWorld = false;
  eng.setScene(sc);
  double e = 0; int frames = 0;
  for (int i = 0; i < 60 * 14; i++) {   // (in real time: the worker renders the stretches meanwhile)
    eng.update(1.0 / 60); eng.pumpOffline(1.0 / 60);
    std::this_thread::sleep_for(std::chrono::milliseconds(4));
    if (i > 60 * 8) { std::vector<float> mix(800 * 2); eng.mixOffline(mix.data(), 800); for (float x : mix) e += (double)x * x; frames += 1600; }
  }
  check(eng.musicMood() == "menu", "the title screen plays its music (" + eng.musicMood() + ")");
  const double rmsDb = 10 * std::log10(e / std::max(1, frames) + 1e-12);
  check(rmsDb > -45, "...and it's heard: the mix at " + std::to_string((int)rmsDb) + " dB");
  {
    // the slider set one way and the other every 800 samples over the same stretch of the piece (its own swells cancel out)
    auto ratio = [&](float mA, float vA, float mB, float vB) { double eA = 0, eB = 0;
      for (int i = 0; i < 60 * 3; i++) {
        Settings v = st; const bool A = i % 2 == 0; v.volume = A ? mA : mB; v.music = A ? vA : vB; eng.setVolumes(v);
        eng.update(1.0 / 60); std::this_thread::sleep_for(std::chrono::milliseconds(4));
        std::vector<float> mix(800 * 2); eng.mixOffline(mix.data(), 800); double e2 = 0; for (float x : mix) e2 += (double)x * x; (A ? eA : eB) += e2; }
      return 10 * std::log10((eB + 1e-30) / (eA + 1e-30)); };
    const double rMus = ratio(1, 1, 1, 0.5), rMas = ratio(1, 1, 0.5, 1), rMus0 = ratio(1, 1, 1, 0), rMas0 = ratio(1, 1, 0, 1);
    { Settings v = st; eng.setVolumes(v); }
    char buf[220]; snprintf(buf, sizeof buf, "the sliders scale the playing piece live: Music 50%% %.1f dB, Master 50%% %.1f dB (want -6 each), Music 0 %.0f dB, Master 0 %.0f dB", rMus, rMas, rMus0, rMas0);
    check(std::fabs(rMus + 6.02) < 1.0 && std::fabs(rMas + 6.02) < 1.0 && rMus0 < -60 && rMas0 < -60, buf);
  }
  // going into a world, it fades out
  sc.inWorld = true; sc.dim = 2; eng.setScene(sc);
  for (int i = 0; i < 60 * 5; i++) { eng.update(1.0 / 60); eng.pumpOffline(1.0 / 60); }
  check(eng.musicMood().empty(), "into a world, the title's piece is let go (" + eng.musicMood() + ")");

  printf("\n%d passed, %d failed\n", passes, fails);
  eng.shutdown();
  return fails ? 1 : 0;
}
