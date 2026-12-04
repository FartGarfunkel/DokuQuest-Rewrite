// audio/resynth.h — the resource-pack sounds, resynthesised from their analysed profiles
// (data/sounds.json + data/sounds.bin, made by tools/port/sound_analyze.py; no recordings are shipped).
// A profile holds the loudness every 128 samples below and above ~1 kHz, the noise in 26 ERB bands per
// hop, and the tonal partials (frequency + level per hop). render() builds random-phase noise from the
// bands (overlap-add), adds the partials as oscillators and matches each half to its loudness track —
// the same steps as the tool's Python reference, so the quality numbers measured there hold here.
#pragma once
#include "audio/dsp.h"
#include <filesystem>
#include <map>
#include <memory>
#include <unordered_map>

namespace dq::snd {

struct Profile {
  u32 n = 0; int hop = 480, nfr = 0;
  std::vector<u8> fineLo, fineHi, bands;      // dB codes (0 = silence, v -> -100 + v/2 dB); bands band-major [NB][nfr]
  struct Track { int s; std::vector<float> f, a; };   // start frame; Hz and linear amplitude per frame
  std::vector<Track> tracks;
};

class PackSounds {
public:
  struct Variant { std::string file; float pitch = 1, vol = 1; };
  bool load(const std::filesystem::path& jsonPath, const std::filesystem::path& binPath);
  bool ok() const { return !profiles.empty(); }
  const Profile* profile(const std::string& file) const { auto it = profiles.find(file); return it == profiles.end() ? nullptr : &it->second; }
  // the files (with the pack's per-entry pitch and volume) standing in for one of our sounds: "stone.step", "fx.chest", "mob.moo_hurt"...
  const std::vector<Variant>* event(const std::string& key) const { auto it = events.find(key); return it == events.end() ? nullptr : &it->second; }
  std::vector<float> render(const Profile& p, u32 seed) const;
  size_t count() const { return profiles.size(); }
  const std::unordered_map<std::string, std::vector<Variant>>& allEvents() const { return events; }
  // Pieces kept packed until they play (the recorded music: data/music.json + .bin, each piece its own zlib stream,
  // made by tools/port/sound_import.py). unpack() decodes one (any thread); pieces() lists them with the moments each
  // plays in ("menu", "surface", "cave", "space", "world_frozen", "battle"...: audio/music.cpp).
  bool loadPacked(const std::filesystem::path& jsonPath, const std::filesystem::path& binPath);
  std::shared_ptr<const Profile> unpack(const std::string& name) const;
  const std::map<std::string, std::vector<std::string>>& pieces() const { return pieceTags; }
private:
  friend class ProfileStream;
  bool setFormat(const json& j);
  static bool parse(const u8* p, size_t len, int fine, int nb, Profile& pr);
  struct Packed { size_t off = 0, len = 0, raw = 0; };
  std::vector<u8> packedBin;
  std::unordered_map<std::string, Packed> packed;
  std::map<std::string, std::vector<std::string>> pieceTags;
  std::unordered_map<std::string, Profile> profiles;
  std::unordered_map<std::string, std::vector<Variant>> events;
  int nb = 26, nfft = 2048, fine = 128; float db0 = -100;
  std::vector<float> centE;      // band centres on the ERB scale
  float xo = 1000;               // the split between the two loudness tracks
};

// A profile rendered a little at a time (a long piece: the music), the same sound render() makes in one go: each call
// carries on where the last stopped (the noise frames' overlap, every partial's phase, the loudness blocks' neighbours),
// so a ten-minute piece streams in a few seconds ahead of the ear without ever being held whole.
class ProfileStream {
public:
  ProfileStream(const PackSounds& lib, std::shared_ptr<const Profile> p, u32 seed);
  std::vector<float> next(u32 n);              // the next n samples (fewer at the end, none once done)
  bool done() const { return out >= p->n; }
  u32 length() const { return p->n; }
  float rms() const;                           // the piece's overall loudness (from its loudness tracks)
private:
  void ensure(u32 R);                          // every raw sample below R complete (noise frames, partials, block energies)
  std::shared_ptr<const Profile> p;
  int nb, N, hs, half, B; float xo;
  std::vector<float> centE, ws; std::vector<int> kb; std::vector<float> kw; std::vector<u8> klow; double mscale = 0;
  Rng r;
  std::vector<float> lo, hi; u32 base = 0;     // raw halves from sample `base` on
  int nextFrame = 0, nframes = 0;
  u32 partDone = 0, out = 0;
  struct T { u32 a, b; bool low; double ph; };
  std::vector<T> tr;
  std::vector<double> eLo, eHi; u32 eDone = 0; // block energies (mean square), computed as each block completes
  std::vector<float> re, im, lv;
};

} // namespace dq::snd
