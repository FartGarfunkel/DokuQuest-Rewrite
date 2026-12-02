// render/space_backdrop.cpp — see space_backdrop.h. The picture is painted on the card by space_bake.glsl, a band of rows
// a frame (the whole sky in a dozen frames), into a 4096 x 2048 picture (2048 x 1024 on the Legacy renderer), and kept for
// the last few systems seen. Nothing about it is drawn each frame here: sky.glsl samples it.
#include "render/space_backdrop.h"
#include "sim/system_model.h"
#include <map>
#include <cstdlib>
#include <vector>
#include <stb_image_write.h>

namespace dq {
namespace {

constexpr int STRIPS = 12;

struct Backdrop {
  GLuint tex = 0;
  int w = 0, h = 0, done = 0;        // strips painted so far
  u64 used = 0;                      // the frame it was last asked for
};
std::map<std::string, Backdrop> g_pics;
Shader g_bake;
bool g_failed = false;
GLuint g_vao = 0, g_fbo = 0;
u64 g_ask = 0;

std::string keyOf(const SystemModel& S, const SkyPalette& pal) {
  char b[160];
  std::snprintf(b, sizeof b, "%s#%u#%.3f,%.3f,%.3f#%.3f,%.3f,%.3f", S.key.c_str(), S.space.seed, pal.top.x, pal.top.y, pal.top.z, pal.nebula[1].x, pal.nebula[1].y, pal.nebula[1].z);
  return b;
}

// paint the next strip of rows
void paintStrip(Backdrop& B, const SystemModel& S, const SkyPalette& pal) {
  const SpaceLook& L = S.space;
  GLint prevFbo = 0, vp[4]; glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFbo); glGetIntegerv(GL_VIEWPORT, vp);
  const GLboolean depth = glIsEnabled(GL_DEPTH_TEST), blend = glIsEnabled(GL_BLEND), cull = glIsEnabled(GL_CULL_FACE), scis = glIsEnabled(GL_SCISSOR_TEST);
  GLboolean mask; glGetBooleanv(GL_DEPTH_WRITEMASK, &mask);
  glBindFramebuffer(GL_FRAMEBUFFER, g_fbo);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, B.tex, 0);
  glDisable(GL_DEPTH_TEST); glDepthMask(GL_FALSE); glDisable(GL_BLEND); glDisable(GL_CULL_FACE);
  glEnable(GL_SCISSOR_TEST);
  const int y0 = B.h * B.done / STRIPS, y1 = B.h * (B.done + 1) / STRIPS;
  glViewport(0, 0, B.w, B.h); glScissor(0, y0, B.w, y1 - y0);
  g_bake.use();
  g_bake.set("uSize", vec2((float)B.w, (float)B.h));
  g_bake.set("uTop", pal.top); g_bake.set("uMid", pal.mid); g_bake.set("uBottom", pal.bottom); g_bake.set("uCentre", L.centre);
  g_bake.set("uNeb0", pal.nebula[0]); g_bake.set("uNeb1", pal.nebula[1]); g_bake.set("uNeb2", pal.nebula[2]);
  g_bake.set("uFreq", L.freq); g_bake.set("uSparse", L.sparse); g_bake.set("uWisp", L.wisp); g_bake.set("uTendril", L.tendril);
  g_bake.set("uBright", L.bright); g_bake.set("uFog", L.fog); g_bake.set("uTurb", L.turb); g_bake.set("uDistort", L.distort);
  g_bake.set("uSeed", (int)(L.seed & 0x7FFFFFFF));
  g_bake.set("uBandN", L.bandN); g_bake.set("uBandCol", L.bandCol); g_bake.set("uBand", L.band);
  static const char* BN[4] = {"uBlobs[0]", "uBlobs[1]", "uBlobs[2]", "uBlobs[3]"};
  static const char* BR[4] = {"uBlobR[0]", "uBlobR[1]", "uBlobR[2]", "uBlobR[3]"};
  for (int i = 0; i < 4; i++) { g_bake.set(BN[i], L.hearts[i]); g_bake.set(BR[i], L.heartR[i]); }
  glUniformMatrix3fv(g_bake.loc("uSysToGal"), 1, GL_FALSE, &L.sysToGal[0][0]); g_bake.set("uCoreDir", L.coreDir);
  glBindVertexArray(g_vao);
  glDrawArrays(GL_TRIANGLES, 0, 3);
  B.done++;
  glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)prevFbo);
  glViewport(vp[0], vp[1], vp[2], vp[3]);
  if (!scis) glDisable(GL_SCISSOR_TEST);
  if (depth) glEnable(GL_DEPTH_TEST);
  if (blend) glEnable(GL_BLEND);
  if (cull) glEnable(GL_CULL_FACE);
  glDepthMask(mask);
}

// ---- the tiling noise ----
inline u32 nh(int x, int y, u32 s) { u32 h = s ^ (u32)x * 0x8da6b343u ^ (u32)y * 0xd8163841u; h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15; return h; }
float lattice(int x, int y, int period, u32 s) { x = ((x % period) + period) % period; y = ((y % period) + period) % period; return (nh(x, y, s) & 0xFFFF) / 65535.f; }
float pnoise(float x, float y, int period, u32 s) {
  const int ix = (int)std::floor(x), iy = (int)std::floor(y); float fx = x - ix, fy = y - iy;
  fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
  const float a = lattice(ix, iy, period, s), b = lattice(ix + 1, iy, period, s), c = lattice(ix, iy + 1, period, s), d = lattice(ix + 1, iy + 1, period, s);
  return (a + (b - a) * fx) + ((c + (d - c) * fx) - (a + (b - a) * fx)) * fy;
}
// octaves over the tile (u, v 0..1), the first base cells across, each octave twice as fine (so it still tiles)
float tileFbm(float u, float v, int base, int oct, u32 s, bool ridge) {
  float sum = 0, amp = 0.5f, n = 0; int per = base;
  for (int k = 0; k < oct; k++) {
    float q = pnoise(u * per, v * per, per, s + k * 977);
    if (ridge) { q = 1.f - std::fabs(q * 2.f - 1.f); q *= q; }
    sum += q * amp; n += amp; amp *= 0.5f; per *= 2;
  }
  return sum / n;
}
GLuint g_noise = 0;

}  // namespace

GLuint spaceNoiseTexture() {
  if (g_noise) return g_noise;
  constexpr int N = 256;
  std::vector<float> ch[4];
  for (auto& c : ch) c.resize(N * N);
  for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
    const float u = (x + 0.5f) / N, v = (y + 0.5f) / N;
    ch[0][y * N + x] = tileFbm(u, v, 4, 6, 101, false);
    ch[1][y * N + x] = tileFbm(u, v, 8, 5, 202, false);
    ch[2][y * N + x] = tileFbm(u, v, 8, 5, 303, true);
    ch[3][y * N + x] = tileFbm(u, v, 32, 3, 404, false);
  }
  std::vector<u8> px(N * N * 4);
  for (int c = 0; c < 4; c++) {   // (each stretched to the full range)
    float lo = 1e9f, hi = -1e9f; for (float f : ch[c]) { lo = std::min(lo, f); hi = std::max(hi, f); }
    for (int i = 0; i < N * N; i++) px[i * 4 + c] = (u8)std::clamp((ch[c][i] - lo) / std::max(1e-4f, hi - lo) * 255.f, 0.f, 255.f);
  }
  glGenTextures(1, &g_noise);
  glBindTexture(GL_TEXTURE_2D, g_noise);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, N, N, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
  glGenerateMipmap(GL_TEXTURE_2D);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
  glBindTexture(GL_TEXTURE_2D, 0);
  return g_noise;
}

GLuint spaceBackdrop(const SystemModel& S, const SkyPalette& pal) {
  if (g_failed) return 0;
  if (!g_bake.ok()) {
    if (!g_bake.load("space_bake.glsl", "space_bake.glsl")) { g_failed = true; DQ_WARN("space: the backdrop's painter would not build (plain bands)"); return 0; }
    glGenVertexArrays(1, &g_vao); glGenFramebuffers(1, &g_fbo);
  }
  g_ask++;
  const std::string key = keyOf(S, pal);
  auto it = g_pics.find(key);
  if (it == g_pics.end()) {
    // (keep the last three: an old one goes)
    while (g_pics.size() >= 3) {
      auto old = g_pics.begin();
      for (auto i = g_pics.begin(); i != g_pics.end(); ++i) if (i->second.used < old->second.used) old = i;
      if (old->second.tex) glDeleteTextures(1, &old->second.tex);
      g_pics.erase(old);
    }
    Backdrop B;
    B.w = gfx.modern ? 4096 : 2048; B.h = B.w / 2;
    glGenTextures(1, &B.tex);
    glBindTexture(GL_TEXTURE_2D, B.tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, B.w, B.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
    it = g_pics.emplace(key, B).first;
  }
  Backdrop& B = it->second;
  B.used = g_ask;
  if (B.done < STRIPS) {
    paintStrip(B, S, pal);
    if (B.done < STRIPS) return 0;
    if (const char* dump = std::getenv("DQ_DUMP_BACKDROP")) {   // (dev: the whole sky as a picture, to judge it flat)
      std::vector<u8> px((size_t)B.w * B.h * 4);
      glBindTexture(GL_TEXTURE_2D, B.tex); glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data()); glBindTexture(GL_TEXTURE_2D, 0);
      for (size_t i = 3; i < px.size(); i += 4) px[i] = 255;
      const std::string path = std::string(dump) + "/backdrop_" + S.key + ".png";
      stbi_flip_vertically_on_write(1);
      stbi_write_png(path.c_str(), B.w, B.h, 4, px.data(), B.w * 4);
      stbi_flip_vertically_on_write(0);
      DQ_LOG("space: backdrop of %s written to %s", S.key.c_str(), path.c_str());
    }
  }
  return B.tex;
}

} // namespace dq
