// render/room_light_layer.cpp — the light in rooms (render/room_light.h) kept round the camera: the blocks and their light
// copied on the main thread (each chunk looked up once per column), baked on a worker, and sent up as one 3D texture
// (128 x 64 x 64: the light engine's half and the pools' half) on its own unit, which FrameCtx::apply binds for every world
// shader. Made again when the camera has moved on, when the blocks round it change (a lamp put down or broken, a chunk
// loaded) and every couple of seconds. Settings: "roomLight": false turns it off (the light as it was).
#include "render/room_light.h"
#include "client/session.h"
#include "client/app.h"
#include "render/frame.h"
#include "sim/level.h"
#include "sim/player.h"
#include "world/world.h"
#include "world/light.h"
#include <atomic>
#include <mutex>

namespace dq {

namespace {
struct RoomState { std::mutex mu; RoomVolume vol; std::atomic<bool> busy{false}, ready{false}; };

class RoomLightLayer : public RenderLayer {
public:
  const char* name() const override { return "room-light"; }
  int order() const override { return 989; }
  ~RoomLightLayer() override { if (tex) glDeleteTextures(1, &tex); if (dummy) glDeleteTextures(1, &dummy); }

  void update(GameSession& s, double dt) override {
    FrameCtx& f = s.frame;
    if (!dummy) { glGenTextures(1, &dummy); glBindTexture(GL_TEXTURE_3D, dummy); const u8 z[4] = {0, 0, 0, 0}; glTexImage3D(GL_TEXTURE_3D, 0, GL_RGBA8, 1, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, z); }
    const bool want = s.player && s.level && gfx.maxTexUnits >= 20 &&
                      !(s.app.settings.extra.contains("roomLight") && s.app.settings.extra["roomLight"] == false) &&
                      f.cam.pos.y < WORLD_H - 40;   // (over the world's column: no rooms, nothing to light from; its cells read dark)
    // (high in the open air, over the loaded column: no chunk round the eye to bake, its cells would read as a dark room
    // and black out the player)
    const bool loadedHere = want && s.level->world(s.player->realm).chunk(dimOfY(std::clamp((int)std::floor(f.cam.pos.y), 0, WORLD_H - 1)), (int)std::floor(f.cam.pos.x) >> 4, (int)std::floor(f.cam.pos.z) >> 4) != nullptr;
    if (!want || !loadedHere) { f.roomVol = dummy; f.roomOn = false; return; }
    RoomState& S = *st;
    if (S.ready.load()) {
      std::lock_guard<std::mutex> lk(S.mu);
      if (!tex) {
        glGenTextures(1, &tex); glBindTexture(GL_TEXTURE_3D, tex);
        glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        for (GLenum w : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T, GL_TEXTURE_WRAP_R}) glTexParameteri(GL_TEXTURE_3D, w, GL_CLAMP_TO_EDGE);
        glTexImage3D(GL_TEXTURE_3D, 0, GL_RGBA8, 2 * ROOM_V, ROOM_V, ROOM_V, 0, GL_RGBA, GL_UNSIGNED_BYTE, S.vol.tex.data());
      } else {
        glBindTexture(GL_TEXTURE_3D, tex);
        glTexSubImage3D(GL_TEXTURE_3D, 0, 0, 0, 0, 2 * ROOM_V, ROOM_V, ROOM_V, GL_RGBA, GL_UNSIGNED_BYTE, S.vol.tex.data());
      }
      glBindTexture(GL_TEXTURE_3D, 0);
      have = S.vol.lo; realm = jobRealm; on = true;
      S.ready = false; S.busy = false;
    }
    f.roomVol = on && tex ? tex : dummy;
    f.roomOn = on && tex && realm == s.player->realm;
    f.roomMin = glm::dvec3(have);
    // a new bake: moved on, the blocks round it changed, or a while has passed
    t -= dt;
    const ivec3 cam = ivec3(glm::floor(f.cam.pos));
    const ivec3 centre = have + ivec3(ROOM_V / 2);
    World& w = s.world();
    const u64 sig = signature(w, cam);
    const bool moved = !started || realm != s.player->realm || std::abs(cam.x - centre.x) > 8 || std::abs(cam.z - centre.z) > 8 || std::abs(cam.y - centre.y) > 8;
    if (sig != lastSig) { lastSig = sig; again = 0.6; if (t > 0.05) t = 0.05; }   // (now, and once more when the light has spread)
    if (again > 0) { again -= dt; if (again <= 0 && t > 0) t = 0; }
    // a copy under way: a few chunk columns a frame (the whole copy at once was a 3 ms hitch), then the bake on a worker
    if (job) {
      if (jobRealm != s.player->realm) { job.reset(); S.busy = false; return; }
      if (!copyStep(w, *job, 6)) return;
      auto keep = st; auto J = job; job.reset();
      s.app.pool->submit([keep, J]() {
        RoomVolume v; roomBake(*J, v);
        std::lock_guard<std::mutex> lk(keep->mu);
        keep->vol = std::move(v); keep->ready = true;
      }, -1);
      return;
    }
    if (S.busy || (!moved && t > 0)) return;
    t = 10.0;   // (the light only changes with the blocks, which the signature sees: this is a safety net)
    started = true;
    job = std::make_shared<RoomJob>(beginCopy(cam - ivec3(ROOM_V / 2), cam));
    jobRealm = s.player->realm;
    S.busy = true;
  }

private:
  // the chunks round the camera, their edits and loads: a change means the light round here changed
  u64 signature(World& w, ivec3 cam) const {
    u64 h = 1469598103934665603ull;
    const int y0 = cam.y - ROOM_V / 2 - ROOM_M, y1 = cam.y + ROOM_V / 2 + ROOM_M;
    for (int cz = (cam.z - 44) >> 4; cz <= (cam.z + 44) >> 4; cz++) for (int cx = (cam.x - 44) >> 4; cx <= (cam.x + 44) >> 4; cx++)
      for (int b = std::max(0, y0) >> 8; b <= std::min(WORLD_H - 1, y1) >> 8; b++) {
        const Chunk* c = w.chunk(dimOfY(b << 8), cx, cz);
        const u64 v = c ? ((u64)c->edits << 32) ^ c->loadId ^ (c->lightReady ? 0x9E3779B9ull : 0) : 7;
        h = (h ^ v) * 1099511628211ull;
      }
    return h;
  }
  // what the bake needs, straight from the chunks' sections: the job and its columns to copy, then a few columns a call
  RoomJob beginCopy(ivec3 lo, ivec3 cam) {
    constexpr int N = ROOM_N, V = ROOM_V, M = ROOM_M;
    RoomJob J; J.lo = lo; J.cam = cam;
    J.solid.assign((size_t)N * N * N, 0); J.sky.assign(N, 0); J.rgb.assign((size_t)V * V * V, LightRgb{});
    const ivec3 c0 = lo - ivec3(M);
    for (int y = 0; y < N; y++) { const int gy = c0.y + y; if (inWorldY(gy)) J.sky[y] = skyTopLevel(dimOfY(gy)) ? (u8)(1 + (gy >> 8)) : 0; }
    cols.clear(); colAt = 0;
    for (int ccz = c0.z >> 4; ccz <= (c0.z + N - 1) >> 4; ccz++) for (int ccx = c0.x >> 4; ccx <= (c0.x + N - 1) >> 4; ccx++) cols.push_back(ivec2(ccx, ccz));
    return J;
  }
  bool copyStep(World& w, RoomJob& J, int maxCols) {
    const RoomBlockInfo& I = roomBlockInfo();
    const Registry& Rg = reg();
    constexpr int N = ROOM_N, V = ROOM_V, M = ROOM_M;
    const ivec3 c0 = J.lo - ivec3(M);
    for (int done = 0; done < maxCols && colAt < cols.size(); done++, colAt++) {
      const int ccx = cols[colAt].x, ccz = cols[colAt].y;
      const int xa = std::max(0, ccx * 16 - c0.x), xb = std::min(N, ccx * 16 + 16 - c0.x);
      const int za = std::max(0, ccz * 16 - c0.z), zb = std::min(N, ccz * 16 + 16 - c0.z);
      const Chunk* ch = nullptr; int chDim = -1;
      for (int y = 0; y < N; y++) {
        const int gy = c0.y + y;
        if (!inWorldY(gy)) continue;
        const int d = dimOfY(gy);
        if (d != chDim) { chDim = d; ch = w.chunk(d, ccx, ccz); }
        if (!ch) continue;
        const int ly = gy & 255;
        const Section* sec = ch->section(ly >> 4);
        const bool inV = y >= M && y < M + V;
        for (int z = za; z < zb; z++) {
          const int lz = (c0.z + z) & 15;
          for (int x = xa; x < xb; x++) {
            const int lx = (c0.x + x) & 15;
            const int si = secIdx(lx, ly & 15, lz);
            const BlockId b = sec ? sec->blocks[si] : AIR;
            if (b && b < I.solid.size()) {
              J.solid[((size_t)z * N + y) * N + x] = I.solid[b];
              if (I.level[b]) { const u8 l = Rg.metaLight(b, sec->meta[si]); if (l) J.lights.push_back({ivec3(x, y, z), l, I.col[b]}); }
            }
            if (inV && z >= M && z < M + V && x >= M && x < M + V)
              J.rgb[((size_t)(z - M) * V + (y - M)) * V + (x - M)] = sec ? sec->rgb[si] : ch->airRgb[ly >> 4];
          }
        }
      }
      // what hangs in a cell beside its block and gives light (a lantern on a wall's attachment)
      for (int b = std::max(0, c0.y) >> 8; b <= std::min(WORLD_H - 1, c0.y + N - 1) >> 8; b++) {
        const Chunk* c = w.chunk(dimOfY(b << 8), ccx, ccz);
        if (!c || c->attach.empty()) continue;
        for (const auto& [idx, parts] : c->attach) {
          const int x = ccx * 16 + (idx & 15) - c0.x, z = ccz * 16 + ((idx >> 4) & 15) - c0.z, y = dimBase(c->dim) + (idx >> 8) - c0.y;
          if (x < 0 || y < 0 || z < 0 || x >= N || y >= N || z >= N) continue;
          for (const Attachment& a : parts) if (a.id < I.level.size() && I.level[a.id]) { const u8 l = Rg.metaLight(a.id, a.meta); if (l) J.lights.push_back({ivec3(x, y, z), l, I.col[a.id]}); }
        }
      }
    }
    return colAt >= cols.size();
  }
  std::shared_ptr<RoomJob> job;   // (a copy under way)
  std::vector<ivec2> cols; size_t colAt = 0;
  GLuint tex = 0, dummy = 0;
  bool on = false, started = false;
  int realm = -1, jobRealm = -1;
  std::shared_ptr<RoomState> st = std::make_shared<RoomState>();
  ivec3 have{0};
  double t = 0, again = 0;
  u64 lastSig = 0;
};
}  // namespace

void registerRoomLightLayer() {
  static bool done = false;
  if (done) return;
  done = true;
  registerRenderLayer([](GameSession&) { return std::make_shared<RoomLightLayer>(); });
}

} // namespace dq
