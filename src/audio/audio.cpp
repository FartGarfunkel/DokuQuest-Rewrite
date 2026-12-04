// audio/audio.cpp — miniaudio output, the mixer and the sfx API (game/audio.js, sfxlib.js's sample(),
// sound3.js's placeNode). See engine.h for who runs where.
#define MINIAUDIO_IMPLEMENTATION
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#include <miniaudio.h>
#include "audio/engine.h"
#include <deque>
#include "audio/music.h"
#include "audio/ambience.h"
#include "audio/ship_director.h"
#include "common/fs.h"
#include "world/world.h"
#include "core/registry.h"
#include <chrono>

namespace dq {

using namespace snd;
static double steadyNow() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

AudioEngine::AudioEngine() : impl(std::make_unique<Impl>()) {}
AudioEngine::~AudioEngine() { shutdown(); }

// ---- the mixer (audio thread) ---------------------------------------------------------------------------------
void AudioEngine::Impl::startVoice(const AudioCmd& c) {
  if (!c.buf || c.buf->d.size() < 2) return;
  int slot = -1; float quiet = 1e9f;
  for (int i = 0; i < MAXV; i++) if (!voices[i].on) { slot = i; break; }
  if (slot < 0) {   // all busy: take over the quietest, least-remaining one
    for (int i = 0; i < MAXV; i++) {
      const Voice& v = voices[i];
      float rem = 1.f - (float)(v.pos / v.b->d.size()), score = (v.gL + v.gR) * v.fade * rem * (v.cat == CAT_AMB ? 0.5f : 1.f);
      if (score < quiet) { quiet = score; slot = i; }
    }
  }
  Voice& v = voices[slot];
  v = Voice();
  v.on = true; v.handle = c.handle; v.b = c.buf; v.pos = 0; v.rate = std::clamp(c.rate, 0.25f, 4.f); v.loop = c.loop;
  v.gL = c.gL; v.gR = c.gR; v.cat = c.cat; v.wait = (int)(c.delay * SR);
  if (c.lp > 0 && c.lp < 16000) { v.lpOn = true; v.lpL.setWA("lowpass", c.lp, 0.5); }
}

void AudioEngine::Impl::mix(float* out, int n) {
  AudioCmd c;
  while (q.pop(c)) {
    switch (c.t) {
      case AudioCmd::Play: startVoice(c); break;
      case AudioCmd::Stop: for (auto& v : voices) if (v.on && v.handle == c.handle) v.fadeStep = 1.f / (0.01f * SR); break;
      case AudioCmd::Wind: wind.target = c.a; wind.ft = c.b; break;
      case AudioCmd::Rain: rain.target = c.a; rain.ft = 1400 - 800 * std::clamp(c.b, 0.f, 1.f); break;
      case AudioCmd::Drone: drone.target = c.a; break;
      case AudioCmd::Verb:   // b < 0: under water; a < 0: stop now (pause, the title)
        if (c.a < 0) { roomT = caveT = 0; under = false; verbStop = true; }
        else { roomT = c.a; under = c.b < 0; caveT = std::max(0.f, c.b); }
        break;
      default: if (music) music->command(c); break;
    }
  }
  // ambience's level is used the original's way (how often things sound, how loud the wind), not again here
  float mute = muted.load(std::memory_order_relaxed) ? 0.f : 1.f;
  float master = vMaster.load(std::memory_order_relaxed) * mute, sfxG = master * vSfx.load(std::memory_order_relaxed);
  float catG[5] = {sfxG, master * vMobs.load(std::memory_order_relaxed), master, sfxG, master * vAmb.load(std::memory_order_relaxed)};
  static thread_local std::vector<float> dry, bus, alert; dry.assign((size_t)n * 2, 0.f); bus.assign((size_t)n * 2, 0.f); alert.assign((size_t)n * 2, 0.f);
  // buffers
  for (auto& v : voices) {
    if (!v.on) continue;
    const float* d = v.b->d.data(); const size_t L = v.b->d.size();
    const float cg = catG[std::min<int>(v.cat, 4)], gl = v.gL * cg, gr = v.gR * cg;   // (read every block: a slider moved is heard at once)
    std::vector<float>& to = v.cat == CAT_ALERT ? alert : bus;   // (the alerts on their own: everything else ducks under them)
    for (int i = 0; i < n; i++) {
      if (v.wait > 0) { v.wait--; continue; }
      size_t k = (size_t)v.pos;
      if (k + 1 >= L) { if (v.loop && L > 2) { v.pos -= (double)(L - 1); k = (size_t)v.pos; } else { v.on = false; break; } }
      float fr = (float)(v.pos - k), s = d[k] + (d[k + 1] - d[k]) * fr;
      if (v.lpOn) s = v.lpL.run(s);
      if (v.fadeStep > 0) { v.fade -= v.fadeStep; if (v.fade <= 0) { v.on = false; break; } }
      s *= v.fade;
      to[2 * i] += s * gl; to[2 * i + 1] += s * gr;
      v.pos += v.rate;
    }
  }
  // the wind: a looping band of noise (ambience.js)
  if (wind.g > 1e-5f || wind.target > 1e-5f) {
    for (int i = 0; i < n; i++) {
      if ((i & 63) == 0) { wind.f += (wind.ft - wind.f) * 0.02f; wind.bp.setWA("bandpass", wind.f, 0.6); }
      wind.g += (wind.target - wind.g) * 0.002f;
      float s = wind.bp.run(wind.r.pm()) * wind.g * master;
      bus[2 * i] += s; bus[2 * i + 1] += s;
    }
  }
  // the rain: low-passed noise with a little high patter on top (weather.js rain loop; louder in the open)
  if (rain.g > 1e-5f || rain.target > 1e-5f) {
    if (!rain.init) { rain.lp.setWA("lowpass", 1400, 0.5); rain.hp.setWA("highpass", 5200, 0.6); rain.init = true; }
    for (int i = 0; i < n; i++) {
      if ((i & 63) == 0 && std::abs(rain.ft - rain.f) > 1) { rain.f += (rain.ft - rain.f) * 0.05f; rain.lp.setWA("lowpass", rain.f, 0.5); }
      rain.g += (rain.target - rain.g) * 0.0004f;
      float nz = rain.r.pm(), s = (rain.lp.run(nz) * 0.9f + rain.hp.run(rain.r.pm()) * 0.25f) * rain.g * master;
      bus[2 * i] += s; bus[2 * i + 1] += s * 0.97f;
    }
  }
  // the End: two low tones a breath apart (they beat slowly), a fifth and an octave faintly over them, swelling and
  // fading over nine seconds, and a hollow wind breathing through a narrow band
  if (drone.g > 1e-5f || drone.target > 1e-5f) {
    if (!drone.init) { drone.bp.setWA("bandpass", 190, 3.0); drone.init = true; }
    const double TAU2 = 6.283185307179586;
    for (int i = 0; i < n; i++) {
      drone.g += (drone.target - drone.g) * 0.00015f;
      const double t = drone.t; drone.t += 1.0 / SR;
      const float sw = 0.6f + 0.4f * (float)std::sin(TAU2 * t / 9.3), sw2 = 0.5f + 0.5f * (float)std::sin(TAU2 * t / 13.7 + 1);
      const float a = (float)(std::sin(TAU2 * 55 * t) + 0.8 * std::sin(TAU2 * 55.45 * t) + 0.35 * std::sin(TAU2 * 82.5 * t + 0.4) + 0.18 * std::sin(TAU2 * 110.3 * t));
      const float h = drone.bp.run(drone.r.pm()) * 1.6f * sw2;
      const float s = (a * 0.11f * sw + h * 0.5f) * drone.g * master;
      bus[2 * i] += s; bus[2 * i + 1] += s * 0.95f + a * 0.004f * drone.g * master;
    }
    if (drone.t > 1e6) drone.t -= 1e6;
  }
  // an alarm sounding: everything else ducks under it (the way the references sink the rest under a warning and the
  // suit's voice), about 6 dB at full, in quickly, out over half a second; the duck eased sample by sample
  float duckBlock = 0;
  {
    const float atk = 1 - std::exp(-1.f / (0.01f * SR)), relK = 1 - std::exp(-1.f / (0.45f * SR));
    for (int i = 0; i < n; i++) {
      const float a = std::max(std::abs(alert[2 * i]), std::abs(alert[2 * i + 1]));
      duckEnv += (a > duckEnv ? atk : relK) * (a - duckEnv);
      duck = 1 - 0.5f * std::min(1.f, duckEnv / 0.05f);
      bus[2 * i] *= duck; bus[2 * i + 1] *= duck;
      duckBlock += duck;
    }
    duckBlock /= std::max(1, n);
  }
  // sound3.js: everything through one bus, with a small room and a cave on sends
  float rs = 1.f / (0.6f * SR);
  if (verbStop) {
    // pause, or the title after a world: drop the tail now. Letting it ring (the cave is 2.5 s) under the music on its
    // own is a warped sound. Walking out into the open still lets the ring fade the usual way.
    room.clear(); cave.clear(); roomG = caveG = 0; verbStop = false;
  }
  bool verb = roomG > 1e-4f || caveG > 1e-4f || roomT > 1e-4f || caveT > 1e-4f;
  const float uwK = 0.085f;   // a one-pole low-pass near 700 Hz: the world heard through water
  for (int i = 0; i < n; i++) {
    float L = bus[2 * i], R = bus[2 * i + 1];
    if (verb) {
      roomG += (roomT - roomG) * rs; caveG += (caveT - caveG) * rs;
      float a, b, x, y;
      room.process(L * roomG, R * roomG, a, b); cave.process(L * caveG, R * caveG, x, y);
      L += a + x; R += b + y;
    }
    uwG += ((under ? 1.f : 0.f) - uwG) * rs * 2;
    if (uwG > 1e-3f) { uwL += uwK * (L - uwL); uwR += uwK * (R - uwR); L += (uwL * 1.15f - L) * uwG; R += (uwR * 1.15f - R) * uwG; }
    dry[2 * i] = L; dry[2 * i + 1] = R;
  }
  // the places' live background (audio/bed.h: the ship's hum and engines, a world's wind...), on the ambience slider, ducked
  bed.render(dry.data(), n, master * vAmb.load(std::memory_order_relaxed), duckBlock);
  // the music bus (its own volume, straight out like music.js), under an alarm a little quieter too
  if (music) music->render(dry.data(), n, frames.load(std::memory_order_relaxed) / (double)SR, vMusic.load(std::memory_order_relaxed) * master * (0.4f + 0.6f * duckBlock));   // (Master over Music too: it was the Music slider alone)
  for (int i = 0; i < 2 * n; i++) dry[i] += alert[i];   // the alarms, over it all
  for (int i = 0; i < 2 * n; i++) {   // a soft knee above 0.8 instead of hard clipping
    float x = dry[i], a = std::abs(x);
    out[i] = a < 0.8f ? x : std::copysign(0.8f + 0.2f * std::tanh((a - 0.8f) / 0.2f), x);
  }
  frames.fetch_add((u64)n, std::memory_order_relaxed);
}

static void dataCb(ma_device* dev, void* out, const void*, ma_uint32 frames) {
  static_cast<AudioEngine::Impl*>(dev->pUserData)->mix((float*)out, (int)frames);
}

// ---- worker ------------------------------------------------------------------------------------------------------
void AudioEngine::Impl::post(std::function<void()> f) {
  { std::lock_guard<std::mutex> l(jmx); jobs.push_back(std::move(f)); }
  jcv.notify_one();
}
// ahead of the sounds waiting (the music's next stretch: a queue of effects to render had let a piece fall behind and go quiet)
void AudioEngine::Impl::postFront(std::function<void()> f) {
  { std::lock_guard<std::mutex> l(jmx); jobs.push_front(std::move(f)); }
  jcv.notify_one();
}
std::shared_ptr<AudioBuffer> AudioEngine::Impl::cached(const std::string& key) {
  std::lock_guard<std::mutex> l(cmx);
  auto it = cache.find(key);
  return it == cache.end() ? nullptr : it->second;
}
void AudioEngine::Impl::requestRender(const std::string& key, const SoundRef& r, int take, u32 seed, bool loop) {
  {
    std::lock_guard<std::mutex> l(cmx);
    if (cache.count(key) || rendering.count(key)) return;
    rendering[key] = true;
  }
  post([this, key, r, take, seed, loop] {
    auto b = std::make_shared<AudioBuffer>();
    float p = 1, v = 1;
    b->d = lib.render(r, take, seed, &p, &v);
    if (loop && b->d.size() > 64) {   // seamless: its tail folded over its head (equal power), then cut there
      std::vector<float>& d = b->d; const size_t F = std::min(d.size() / 4, (size_t)(0.08 * SR)), L = d.size() - F;
      for (size_t i = 0; i < F; i++) { const double u = (double)i / F; d[i] = (float)(d[i] * std::sin(u * 1.5707963) + d[L + i] * std::cos(u * 1.5707963)); }
      d.resize(L);
    }
    if (b->d.empty()) b->d.assign(2, 0.f);
    nRenders++;
    std::lock_guard<std::mutex> l(cmx);
    cacheBytes += b->d.size() * 4;
    cache[key] = b; rendering.erase(key);
  });
}

static std::string cacheKey(const SoundRef& r, int take) { return std::to_string((int)r.kind) + ":" + r.key + "#" + std::to_string(take); }

bool AudioEngine::init(const Settings& s) {
  auto* dev = new ma_device();
  ma_device_config cfg = ma_device_config_init(ma_device_type_playback);
  cfg.playback.format = ma_format_f32; cfg.playback.channels = 2; cfg.sampleRate = SR;
  cfg.periodSizeInFrames = 512;
  cfg.dataCallback = dataCb; cfg.pUserData = impl.get();
  // named, so the system mixer lists "DokuQuest" and keeps its own volume and mute for it. Unnamed, PulseAudio /
  // PipeWire file the stream under miniaudio's default name, shared with every other miniaudio program: one mute of
  // any of them (remembered by the session's stream-restore) silenced the game for good
  static ma_context ctx; static bool ctxOk = false;
  if (!ctxOk) {
    ma_context_config cc = ma_context_config_init();
    cc.pulse.pApplicationName = "DokuQuest";
    ctxOk = ma_context_init(nullptr, 0, &cc, &ctx) == MA_SUCCESS;
  }
  cfg.pulse.pStreamNamePlayback = "DokuQuest";
  if (ma_device_init(ctxOk ? &ctx : nullptr, &cfg, dev) != MA_SUCCESS) { delete dev; DQ_WARN("audio: no output device; continuing without sound"); return false; }
  DQ_LOG("audio: playing through %s (%s)", dev->playback.name, ma_get_backend_name(dev->pContext->backend));
  impl->device = dev;
  if (!initOffline(s)) return false;
  impl->offline = false;
  if (ma_device_start(dev) != MA_SUCCESS) { DQ_WARN("audio: the output device would not start; continuing without sound"); shutdown(); return false; }
  return true;
}

bool AudioEngine::initOffline(const Settings& s) {
  Impl& m = *impl;
  m.offline = true; m.ok = true; m.now = 0;
  m.room.init(0.7f, 0.5f); m.cave.init(2.5f, 0.28f);
  m.music = std::make_unique<MusicSynth>();
  m.director = std::make_unique<MusicDirector>(m);
  m.ambience = std::make_unique<Ambience>(m);
  m.shipDir = std::make_unique<ShipDirector>(m);
  setVolumes(s);
  m.worker = std::thread([&m] {
    m.libReady = m.lib.load(dataDir());
    // the footsteps and the clicks are ready before anyone needs them (sfxlib.js renders everything once sound is on)
    if (m.libReady) for (const char* mat : {"stone", "grass", "dirt", "wood", "sand", "gravel", "log", "leaves"}) {
      SoundRef r = m.lib.material(mat, "step", false);
      for (int t = 0; t < r.takes; t++) m.requestRender(cacheKey(r, t), r, t, (u32)t);
    }
    if (m.libReady) { SoundRef r = m.lib.resolve("click"); for (int t = 0; t < r.takes; t++) m.requestRender(cacheKey(r, t), r, t, (u32)t); }
    for (;;) {
      std::function<void()> job;
      { std::unique_lock<std::mutex> l(m.jmx); m.jcv.wait(l, [&] { return m.quit || !m.jobs.empty(); }); if (m.quit) return; job = std::move(m.jobs.front()); m.jobs.pop_front(); }
      try { job(); } catch (const std::exception& e) { DQ_WARN("audio: %s", e.what()); }
    }
  });
  return true;
}

void AudioEngine::captureTo(const std::string& p) { impl->capturePath = p; }
void AudioEngine::pumpOffline(double dt) {
  Impl& m = *impl;
  if (!m.ok || !m.offline) return;
  m.pumpCarry += dt * SR;
  const int n = std::min(SR, (int)m.pumpCarry); m.pumpCarry -= n;
  if (n <= 0) return;
  std::vector<float> buf((size_t)n * 2);
  m.mix(buf.data(), n);
  if (!m.capturePath.empty() && m.captured.size() < (size_t)SR * 2 * 900) for (float x : buf) m.captured.push_back((i16)std::lround(std::clamp(x, -1.f, 1.f) * 32767));
}
static void writeCapture(const std::string& path, const std::vector<i16>& d) {
  FILE* f = fopen(path.c_str(), "wb");
  if (!f) return;
  const u32 n = (u32)d.size() * 2, sr = SR, br = SR * 4, sz = 36 + n, fs16 = 16; const u16 fmt = 1, ch = 2, ba = 4, bits = 16;
  fwrite("RIFF", 1, 4, f); fwrite(&sz, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); fwrite(&fs16, 4, 1, f); fwrite(&fmt, 2, 1, f); fwrite(&ch, 2, 1, f);
  fwrite(&sr, 4, 1, f); fwrite(&br, 4, 1, f); fwrite(&ba, 2, 1, f); fwrite(&bits, 2, 1, f); fwrite("data", 1, 4, f); fwrite(&n, 4, 1, f);
  fwrite(d.data(), 2, d.size(), f); fclose(f);
}

void AudioEngine::shutdown() {
  if (!impl) return;
  Impl& m = *impl;
  if (!m.capturePath.empty() && !m.captured.empty()) { writeCapture(m.capturePath, m.captured); DQ_LOG("audio: the mix written to %s (%.1f s)", m.capturePath.c_str(), m.captured.size() / 2.0 / SR); m.captured.clear(); }
  if (m.device) { ma_device_uninit((ma_device*)m.device); delete (ma_device*)m.device; m.device = nullptr; }
  if (m.worker.joinable()) { { std::lock_guard<std::mutex> l(m.jmx); m.quit = true; } m.jcv.notify_all(); m.worker.join(); }
  if (m.ok && !m.offline) DQ_LOG("audio: %d sounds played, %d takes rendered (%.1f MB cached)", m.nPlays, m.nRenders.load(), m.cacheBytes / 1048576.0);
  m.ok = false;
}

void AudioEngine::setListener(vec3 pos, vec3 forward, vec3) { impl->lpos = pos; impl->lfwd = forward; }
void AudioEngine::setVolumes(const Settings& s) {
  impl->vMaster = s.volume; impl->vSfx = s.sfxVol; impl->vMobs = s.mobVol; impl->vMusic = s.music; impl->vAmb = s.ambience; impl->musicFreq = s.musicFreq;
}
void AudioEngine::setMuted(bool on) { if (impl) impl->muted.store(on, std::memory_order_relaxed); }
void AudioEngine::setCategoryVolume(const std::string& cat, float v) {
  if (cat == "master") impl->vMaster = v; else if (cat == "sfx") impl->vSfx = v; else if (cat == "mobs") impl->vMobs = v;
  else if (cat == "music") impl->vMusic = v; else if (cat == "ambience") impl->vAmb = v;
}
bool AudioEngine::ok() const { return impl && impl->ok; }
void AudioEngine::setScene(const AudioScene& s) { impl->scene = s; }

// ---- playing ---------------------------------------------------------------------------------------------------------
bool AudioEngine::Impl::gapOk(const std::string& key, float gap) {
  auto it = last.find(key);
  if (it != last.end() && now - it->second < gap) return false;
  last[key] = now; return true;
}

int AudioEngine::Impl::start(const SoundRef& r, AudioCmd c, float pitchMul) {
  if (!r || !ok || !libReady) return 0;
  if (vMaster.load() <= 0 && !c.loop) return 0;   // (a held sound still starts: turned up, it's heard)
  int take = r.takes > 1 ? (int)(rnd() * r.takes) % r.takes : 0;
  // Sfx.sample: a take, a touch higher or lower each time, a touch louder or softer
  float pv = r.pv;
  c.t = AudioCmd::Play;
  c.handle = c.handle ? c.handle : nextHandle++;
  c.rate = pitchMul * (1 + (rnd() * 2 - 1) * pv);
  float g = r.gain * (r.jitter ? 0.9f + rnd() * 0.15f : 1.f);
  if (r.kind == SoundRef::Pack) {   // the pack's own per-entry pitch and volume
    if (auto v = lib.packs().event(r.key)) { auto& var = (*v)[take % v->size()]; c.rate *= var.pitch; g *= var.vol; }
  }
  c.gL *= g; c.gR *= g;
  c.cat = r.mob ? CAT_MOBS : r.alert ? CAT_ALERT : c.cat;
  std::string key = cacheKey(r, take) + (c.loop ? "#loop" : "");
  if (c.loop) loops[c.handle] = key;
  nPlays++;
  if (r.kind == SoundRef::Live) { heard.push_back(r.key); if (heard.size() > 512) heard.erase(heard.begin(), heard.begin() + 256); }
  if (auto b = cached(key)) { b->lastStart = now; c.buf = b.get(); send(c); return c.handle; }
  requestRender(key, r, take, (u32)take, c.loop);
  pending.push_back({key, r, take, c, now});
  return c.handle;
}

// sound3.js placeNode: how far it travels, what's in the way, where it comes from
bool AudioEngine::Impl::place(vec3 p, float range, float vol, AudioCmd& c) {
  vec3 L = lpos;
  // a sound made in a solid block (the one being mined, the one just placed) comes from its face toward you,
  // not from inside the stone (else the block itself counted as a wall: mining was a faint muffled thud)
  if (scene.world) {
    BlockId id = scene.world->getBlock((int)std::floor(p.x), (int)std::floor(p.y), (int)std::floor(p.z));
    vec3 dv = L - p; float n = glm::length(dv);
    if (id && reg().tSolid[id] && n > 1.f) p += dv / n * 0.9f;
  }
  float best = glm::distance(L, p);
  if (best > range + 2) return false;
  float d = best, wall = 0;
  if (ambience && scene.inWorld && scene.world) ambience->reach(L, p, d, wall);
  if (d > range) return false;
  float gain = std::clamp(1 - (d - 3) / (range - 3), 0.f, 1.f) * vol;
  if (wall > 0) gain *= std::pow(0.42f, std::min(wall, 6.f));
  if (gain < 0.015f) return false;
  c.lp = wall > 0 ? std::max(220.f, 1400.f / wall) : 0;
  // direction: right/left from the listener's facing; behind sounds a little duller (the HRTF panner's cue)
  float gl = 1, gr = 1;
  if (best > 0.6f) {
    vec3 f = lfwd; f.y = 0; if (glm::length(f) < 1e-4f) f = vec3(0, 0, -1); f = glm::normalize(f);
    vec3 right(-f.z, 0, f.x);
    vec3 dv = p - L; float px = glm::dot(dv, right), pf = glm::dot(dv, f), n = std::sqrt(px * px + dv.y * dv.y * 0.36f + pf * pf);
    if (n < 1e-4f) n = 1;
    float pan = std::clamp(px / n, -1.f, 1.f) * 0.8f, th = (pan + 1) * 0.25f * PI;   // the far ear still hears some (as through the HRTF)
    gl = std::min(1.f, 1.41421f * std::cos(th)); gr = std::min(1.f, 1.41421f * std::sin(th));
    if (pf < 0) { float behind = -pf / n; float cut = 16000 - 10000 * behind; c.lp = c.lp > 0 ? std::min(c.lp, cut) : cut; }
  }
  c.gL = gain * gl; c.gR = gain * gr;
  return true;
}

int AudioEngine::play(const std::string& name, float volume, float pitch) {
  Impl& m = *impl;
  if (!m.ok || !m.libReady) return 0;
  SoundRef r = m.lib.resolve(name);
  if (!r) return 0;
  if (r.mob && m.vMobs.load() <= 0) return 0;
  if (!m.gapOk(name, r.gap)) return 0;
  AudioCmd c; c.gL = c.gR = volume;
  return m.start(r, c, pitch);
}

int AudioEngine::playAt(const std::string& name, vec3 pos, float range, float volume, float pitch) {
  Impl& m = *impl;
  if (!m.ok || !m.libReady) return 0;
  SoundRef r = m.lib.resolve(name);
  if (!r) return 0;
  if (r.mob && m.vMobs.load() <= 0) return 0;
  AudioCmd c;
  if (!m.place(pos, range, volume, c)) return 0;
  if (!m.gapOk(name, r.gap)) return 0;
  return m.start(r, c, pitch);
}

void AudioEngine::material(const std::string& mat, const std::string& kind) {
  Impl& m = *impl;
  if (!m.ok || !m.libReady) return;
  SoundRef r = m.lib.material(mat, kind, false);
  if (!r || !m.gapOk(kind + mat, r.gap)) return;
  AudioCmd c; m.start(r, c, 1);
}

void AudioEngine::materialAt(const std::string& mat, const std::string& kind, vec3 pos, float range, float volume) {
  Impl& m = *impl;
  if (!m.ok || !m.libReady) return;
  SoundRef r = m.lib.material(mat, kind, true);
  if (!r) return;
  AudioCmd c;
  if (!m.place(pos, range, volume, c)) return;
  m.start(r, c, 1);
}

void AudioEngine::note(const std::string& instrument, int pitch, vec3 pos) {
  Impl& m = *impl;
  if (!m.ok || !m.libReady) return;
  SoundRef r = m.lib.note(pitch, instrument);
  if (!m.gapOk("note" + std::to_string(pitch), r.gap)) return;
  AudioCmd c;
  if (!m.place(pos, 48, 1, c)) return;
  m.start(r, c, 1);
}

// A creature's call. The resource pack's recording (resynthesised) wins, else the original's synthesis. Where
// neither has that call, it borrows one so every creature is heard: hurt = its own call pitched up, death =
// its hurt (or call) pitched down, angry/howl/purr = its call; a step it has no sound for = the block underfoot.
void AudioEngine::voice(const std::string& creature, const std::string& kind, vec3 pos, float pitch) {
  Impl& m = *impl;
  if (!m.ok || !m.libReady || creature.empty()) return;
  auto has = [&](const std::string& n) { return (bool)m.lib.resolve(n); };
  if (kind == "step") {
    if (has("mstep_" + creature)) { playAt("mstep_" + creature, pos, 16.f, 1, pitch); return; }
    if (m.scene.world) {
      BlockId id = m.scene.world->getBlock((int)std::floor(pos.x), (int)std::floor(pos.y - 0.2f), (int)std::floor(pos.z));
      if (id) materialAt(reg().block(id).sound, "step", pos, 14, 0.35f);
    }
    return;
  }
  if (creature == "golem") {   // an iron golem: no voice, a clang of iron when struck
    if (kind == "hurt" || kind == "death") playAt("anvil_land", pos, 28.f, kind == "death" ? 0.9f : 0.6f, pitch * (kind == "death" ? 0.7f : 1.3f));
    return;
  }
  std::string n = kind.empty() || kind == "say" ? creature : creature + "_" + kind;
  float pm = 1;
  if (kind == "death" && !has(n) && has(creature + "_die")) n = creature + "_die";   // (the imported calls name it so)
  if (!has(n)) {
    if (kind == "hurt") { n = creature; pm = 1.2f; }
    else if (kind == "death") { if (has(creature + "_hurt")) { n = creature + "_hurt"; pm = 0.8f; } else { n = creature; pm = 0.72f; } }
    else n = creature;
  }
  // a creature with no plain call of its own: its idle sounds by another name, else its hurt, softer and lower (silent before)
  if (!has(n)) {
    for (const char* alt : {"_idle", "_call", "_loop", "_ambient", "_say", "_hurt"})
      if (has(creature + alt)) { n = creature + alt; if (std::string(alt) == "_hurt" && kind != "hurt") pm = 0.85f; break; }
  }
  playAt(n, pos, 28.f, 1, pitch * pm);
}

double AudioEngine::audioClock() const { return impl ? impl->audioNow() : 0; }
void AudioEngine::musicNote(int ins, float midi, float dur, float vel, double at) {
  if (!impl) return;
  AudioCmd c; c.t = AudioCmd::Note; c.at = at; c.ins = (u8)ins; c.a = midi; c.b = dur; c.c = vel; c.bus = 0; impl->send(c);
  AudioCmd v; v.t = AudioCmd::Bus; v.bus = 0; v.a = 1; v.b = 0; impl->send(v);
}
int AudioEngine::playSamples(const std::vector<float>& mono48k, float volume, float pitch) {
  if (!impl || !impl->ok || mono48k.size() < 2) return 0;
  static std::deque<std::unique_ptr<AudioBuffer>> kept;   // a few studio buffers stay alive while they may be playing
  kept.push_back(std::make_unique<AudioBuffer>()); kept.back()->d = mono48k;
  while (kept.size() > 6) kept.pop_front();
  AudioCmd c; c.t = AudioCmd::Play; c.buf = kept.back().get(); c.gL = c.gR = volume; c.rate = pitch; c.cat = CAT_SFX; c.handle = impl->nextHandle++;
  impl->send(c);
  return c.handle;
}
void AudioEngine::musicClear() { if (!impl) return; AudioCmd c; c.t = AudioCmd::MusicClear; c.bus = 0; impl->send(c); }
void AudioEngine::stop(int handle) {
  impl->loops.erase(handle);
  for (auto& p : impl->pending) if (p.cmd.handle == handle) p.t = -1e9;   // (not started yet: never)
  AudioCmd c; c.t = AudioCmd::Stop; c.handle = handle; impl->send(c);
}
int AudioEngine::playLoop(const std::string& name, float volume) {
  Impl& m = *impl;
  if (!m.ok || !m.libReady) return 0;
  SoundRef r = m.lib.resolve(name);
  if (!r) return 0;
  r.pv = 0;   // (a held sound keeps its pitch)
  AudioCmd c; c.gL = c.gR = volume; c.loop = true;
  return m.start(r, c, 1);
}

void AudioEngine::update(double dt) {
  Impl& m = *impl;
  if (!m.ok) return;
  m.now += dt;
  // the held sounds: out of the world they all stop; while they play their buffers stay in the cache
  if (!m.loops.empty()) {
    if (!m.scene.inWorld) { std::vector<int> hs; for (auto& [h, k] : m.loops) hs.push_back(h); for (int h : hs) stop(h); }
    else for (auto& [h, k] : m.loops) if (auto b = m.cached(k)) b->lastStart = m.now;
  }
  // sounds that were waiting for their take to be rendered
  for (size_t i = 0; i < m.pending.size();) {
    auto& p = m.pending[i];
    if (p.t < -1e8) { m.pending.erase(m.pending.begin() + i); continue; }   // (stopped before it started)
    if (auto b = m.cached(p.key)) { b->lastStart = m.now; p.cmd.buf = b.get(); m.send(p.cmd); m.pending.erase(m.pending.begin() + i); continue; }
    if (m.now - p.t > 0.3 && !p.cmd.loop) { m.pending.erase(m.pending.begin() + i); continue; }   // (a held sound waits for its take: it's still wanted)
    i++;
  }
  if (!m.libReady) return;
  if (m.ambience) m.ambience->update(dt, m.scene);
  if (m.shipDir) m.shipDir->update(dt, m.scene);
  if (m.director) m.director->update(dt, m.scene);
  // keep the cache small: buffers not started for a while (longer than any of them lasts) go
  static double sweep = 0;
  if ((sweep += dt) > 10) {
    sweep = 0;
    std::lock_guard<std::mutex> l(m.cmx);
    if (m.cacheBytes > (48u << 20))
      for (auto it = m.cache.begin(); it != m.cache.end();) {
        double len = it->second->d.size() / (double)SR;
        if (m.now - it->second->lastStart > 30 + len) { m.cacheBytes -= it->second->d.size() * 4; it = m.cache.erase(it); } else ++it;
      }
  }
}

// ---- tools ----------------------------------------------------------------------------------------------------------
void AudioEngine::mixOffline(float* out, int frames) { if (impl->ok) impl->mix(out, frames); }
std::vector<float> AudioEngine::renderSound(const std::string& name, int take, u32 seed) {
  Impl& m = *impl;
  preloadWait(5);
  if (name.rfind("orig:", 0) == 0) {   // the original's own synthesis, even where the pack has the sound
    bool u = m.lib.usePack; m.lib.usePack = false;
    auto d = renderSound(name.substr(5), take, seed);
    m.lib.usePack = u; return d;
  }
  if (name.rfind("recipe:", 0) == 0) { SoundRef r; r.kind = SoundRef::Recipe; r.key = name.substr(7); return m.lib.render(r, take, seed); }
  SoundRef r;
  auto dot = name.find('.');
  if (name.rfind("pack:", 0) == 0) { const Profile* p = m.lib.packs().profile(name.substr(5)); return p ? m.lib.packs().render(*p, seed) : std::vector<float>{}; }
  if (name.rfind("note:", 0) == 0) r = m.lib.note(std::atoi(name.c_str() + 5), "wood");
  else if (dot != std::string::npos && name.find('.', dot + 1) == std::string::npos && name.rfind("fx.", 0) != 0 && name.rfind("vx.", 0) != 0 && name.rfind("mob.", 0) != 0)
    r = m.lib.material(name.substr(0, dot), name.substr(dot + 1), false);
  else r = m.lib.resolve(name);
  if (!r) return {};
  return m.lib.render(r, take, seed);
}
std::vector<std::string> AudioEngine::soundNames() const { return impl->lib.names(); }
std::string AudioEngine::musicMood() const { return impl->director ? musicMoodOf(*impl->director) : std::string(); }
std::vector<std::string> AudioEngine::heard(bool clear) { std::vector<std::string> h = impl->heard; if (clear) impl->heard.clear(); return h; }
float AudioEngine::bedLevel(int param) const { return impl->bed.level(param); }
void AudioEngine::preloadWait(double seconds) {
  double t0 = steadyNow();
  while (!impl->libReady && steadyNow() - t0 < seconds) std::this_thread::sleep_for(std::chrono::milliseconds(5));
  for (;;) {
    bool idle; { std::lock_guard<std::mutex> l(impl->jmx); idle = impl->jobs.empty(); }
    if (idle) { std::lock_guard<std::mutex> l(impl->cmx); idle = impl->rendering.empty(); }
    if (idle || steadyNow() - t0 > seconds) break;
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
}

} // namespace dq
