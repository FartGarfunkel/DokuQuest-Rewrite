// tools/test_song.cpp — the Music Studio's song core (headless): read a recording, write a piece from it, MIDI there
// and back. Run: build/test_song <recording.wav>
#include "audio/song.h"
#include "audio/dsp.h"
#include <cmath>
#include <cstdio>
#include <vector>

using namespace dq::snd;

// The cave's hall (audio.cpp: cave.init(2.5, 0.28)) fed one low note, the same on both sides. Its two sides are different
// lengths, so the low band could come out of one speaker upside down from the other: between speakers that cancels ahead
// and swells to the side, a low hum that changes as you turn. The low band must be heard alike on both sides.
static int reverbChecks() {
  int fails = 0;
  Reverb r; r.init(2.5f, 0.28f);
  const int n = SR * 3;
  std::vector<float> L(n), R(n);
  for (int i = 0; i < n; i++) {
    const float t = (float)i / SR;
    const float in = t < 0.5f ? 0.3f * std::sin(2.f * 3.14159265f * 70.f * t) : 0.f;
    r.process(in, in, L[i], R[i]);
  }
  float lpL = 0, lpR = 0; double sLL = 0, sRR = 0, sLR = 0;
  const float k = 1.f - std::exp(-2.f * 3.14159265f * 140.f / SR);
  for (int i = 0; i < n; i++) {
    lpL += k * (L[i] - lpL); lpR += k * (R[i] - lpR);
    if (i < SR / 2) continue;   // the tail, after the note
    sLL += lpL * lpL; sRR += lpR * lpR; sLR += lpL * lpR;
  }
  const double corr = sLR / std::sqrt(std::max(1e-30, sLL * sRR));
  std::printf("%s the cave's low tail is alike on both sides (correlation %.3f, want > -0.3)\n", corr > -0.3 ? "ok  " : "FAIL", corr);
  if (!(corr > -0.3)) fails++;
  // stopping the halls (pause, the title after a cave) silences their tail at once
  r.clear();
  float peak = 0;
  for (int i = 0; i < SR / 4; i++) { float a, b; r.process(0, 0, a, b); peak = std::max(peak, std::max(std::fabs(a), std::fabs(b))); }
  std::printf("%s a cleared hall is silent (peak %.2g)\n", peak < 1e-6f ? "ok  " : "FAIL", peak);
  if (!(peak < 1e-6f)) fails++;
  return fails;
}

int main(int argc, char** argv) {
  int fails = reverbChecks();
  if (argc > 1) {
    SongAnalysis a = analyseRecording(argv[1]);
    std::printf("analysis ok=%d bpm=%.1f key=%s chords:", a.ok, a.bpm, keyName(a.key, a.minor).c_str());
    for (size_t i = 0; i < a.chords.size() && i < 12; i++) std::printf(" %s", a.chords[i].c_str());
    std::printf("%s\n", a.err.c_str());
    Song s = songFromAnalysis(a, "folk", 7);
    std::printf("composed %zu notes, %.0f beats, %s\n", s.notes.size(), s.lengthBeats(), s.name.c_str());
    if (s.notes.size() < 100) fails++;
  }
  Song m = songFromMood("forest", 3);
  auto bytes = songToMidi(m);
  Song back; std::string err;
  bool ok = songFromMidi(bytes, back, err);
  std::printf("mood piece %zu notes -> MIDI %zu bytes -> %zu notes (%s) bpm %.1f\n", m.notes.size(), bytes.size(), back.notes.size(), ok ? "ok" : err.c_str(), back.bpm);
  if (!ok || back.notes.size() != m.notes.size()) fails++;
  Song j = songFromJson(songToJson(m));
  if (j.notes.size() != m.notes.size()) fails++;
  std::printf("%s (%d)\n", fails ? "FAIL" : "PASS", fails);
  return fails ? 1 : 0;
}
