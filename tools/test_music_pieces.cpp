// tools/test_music_pieces.cpp — the recorded music pieces and the effects brought in by tools/port/sound_import.py
// (data/music.*, data/sounds_more.*): they load, a piece streams in stretches the same as it renders in one go, the title
// screen plays its piece through the music bus, and the sounds the game had none for are made now. build/test_music_pieces
#include "audio/audio.h"
#include "audio/engine.h"
#include "audio/music.h"
#include "core/init.h"
#include "common/fs.h"
#include <cmath>
#include <cstdio>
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
    run(1.0);   // (its take rendered)
    const double heldA = run(2.0), heldB = run(2.0);   // past the 3 s take: still going
    eng.stop(h); run(0.3);
    const double after = run(1.0);
    char buf[160]; snprintf(buf, sizeof buf, "the beam's hum loops (%.0f / %.0f dB over 4 s of a 3 s take) and stops (%.0f dB)", heldA, heldB, after);
    check(h != 0 && heldA > -50 && heldB > -50 && std::fabs(heldA - heldB) < 6 && after < -90, buf);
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
  // going into a world, it fades out
  sc.inWorld = true; sc.dim = 2; eng.setScene(sc);
  for (int i = 0; i < 60 * 5; i++) { eng.update(1.0 / 60); eng.pumpOffline(1.0 / 60); }
  check(eng.musicMood().empty(), "into a world, the title's piece is let go (" + eng.musicMood() + ")");

  printf("\n%d passed, %d failed\n", passes, fails);
  eng.shutdown();
  return fails ? 1 : 0;
}
