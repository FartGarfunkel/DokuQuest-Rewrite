// render/item_sheet.cpp — see item_sheet.h
#include "render/item_sheet.h"
#include "render/frame.h"
#include "render/gl.h"
#include "assets/item_models.h"
#include "assets/item_lowpoly.h"
#include "assets/item_lowpoly_armour.h"
#include "assets/voxel.h"
#include "assets/tileset.h"
#include "client/session.h"

namespace dq {

bool renderItemSheet(GameSession& s, const json& spec, const std::string& path) {
  const json& rows = spec.value("rows", json::array());
  if (!rows.is_array() || rows.empty()) return false;
  const json cell = spec.value("cell", json::array({256, 256}));
  const int cw = cell[0].get<int>(), ch = cell[1].get<int>();
  int cols = 0; for (auto& r : rows) cols = std::max(cols, (int)r.size());
  const int W = cols * cw, H = (int)rows.size() * ch;
  GLuint fbo = 0, tex = 0, depth = 0;
  glGenFramebuffers(1, &fbo); glGenTextures(1, &tex); glGenRenderbuffers(1, &depth);
  glBindTexture(GL_TEXTURE_2D, tex);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, W, H, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
  glBindRenderbuffer(GL_RENDERBUFFER, depth); glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, W, H);
  GLint prevFbo = 0, vp[4]; glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFbo); glGetIntegerv(GL_VIEWPORT, vp);
  glBindFramebuffer(GL_FRAMEBUFFER, fbo);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth);
  bool ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
  const GLboolean scissor = glIsEnabled(GL_SCISSOR_TEST), blend = glIsEnabled(GL_BLEND);
  if (ok) {
    glDisable(GL_SCISSOR_TEST); glDisable(GL_BLEND);
    glViewport(0, 0, W, H); glClearColor(0.62f, 0.69f, 0.74f, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_TRUE);
    glEnable(GL_CULL_FACE); glCullFace(GL_BACK); glFrontFace(GL_CCW);
    FrameCtx f = s.frame;   // noon, no fog, nothing glowing about
    f.lightVolOn = false; f.roomOn = false; f.dyn.clear(); f.fogStart = 1e5f; f.fogEnd = 2e5f; f.nearFog = vec3(0); f.heightFog = vec4(0);
    f.underwater = false; f.eyeFluid = 0; f.mist = 0; f.rain = 0; f.flash = 0; f.daylight = 1; f.sunDir = glm::normalize(vec3(0.35f, 0.85f, 0.4f)); f.portalDepth = 0;
    for (size_t r = 0; r < rows.size(); r++) for (size_t c = 0; c < rows[r].size(); c++) {
      const json& e = rows[r][c];
      if (!e.is_object() || !e.contains("key")) continue;
      glViewport((int)c * cw, H - (int)(r + 1) * ch, cw, ch);
      glClear(GL_DEPTH_BUFFER_BIT);
      VoxelModel m;
      setItemModelLookOverride(e.value("look", itemModelLook()));
      const std::string key = lowPolyArmourItemKey(e["key"].get<std::string>());   // (armour, shields and mount armour: "lpa:" in the low-poly look)
      const bool built = buildItemModel(key, m);
      setItemModelLookOverride(-1);
      if (!built || m.data.verts.empty()) { DQ_WARN("item sheet: %s built nothing", key.c_str()); continue; }
      VoxelMeshGL gm; gm.upload(m.data);
      const vec3 lo = m.frame.origin, hi = m.frame.origin + vec3(m.size) * m.frame.voxel, ctr = (lo + hi) * 0.5f;
      const float ext = std::max({hi.x - lo.x, hi.y - lo.y, hi.z - lo.z}) / std::max(0.2f, e.value("zoom", 1.f));
      const float yaw = e.value("yaw", -25.f) * PI / 180.f, pitch = e.value("pitch", 15.f) * PI / 180.f, fov = 0.5f;
      const vec3 dir(std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch));
      const float dist = ext * 0.62f / std::tan(fov * 0.5f);
      const vec3 eye = ctr + dir * dist;
      f.cam.pos = glm::dvec3(eye); f.cam.origin = glm::dvec3(0);
      f.cam.viewProj = glm::perspective(fov, (float)cw / ch, 0.01f, dist * 4) * glm::lookAt(eye, ctr, vec3(0, 1, 0));
      VoxelRenderer& VR = voxelRenderer();
      if (e.value("icon", spec.value("icon", false))) VR.beginNeutral(f.cam.viewProj);   // (lit as the icons are)
      else VR.begin(f, f.cam.viewProj, false);
      VR.draw(gm, m.matrix(), VoxelLight{1, 0}, vec4(0), e.value("glint", false) ? 1.f : 0.f);
      for (size_t i = 0; i < m.loose.size(); i++) (void)i;   // (the whole model holds its chain at rest)
      VR.end();
      gm.release();
    }
    std::vector<u8> px((size_t)W * H * 4), flip(px.size());
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    for (int y = 0; y < H; y++) std::copy(px.begin() + (size_t)y * W * 4, px.begin() + (size_t)(y + 1) * W * 4, flip.begin() + (size_t)(H - 1 - y) * W * 4);
    for (size_t i = 3; i < flip.size(); i += 4) flip[i] = 255;
    ok = savePng(path, W, H, flip.data());
  }
  glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)prevFbo);
  glViewport(vp[0], vp[1], vp[2], vp[3]);
  if (scissor) glEnable(GL_SCISSOR_TEST);
  if (blend) glEnable(GL_BLEND);
  glDeleteFramebuffers(1, &fbo); glDeleteTextures(1, &tex); glDeleteRenderbuffers(1, &depth);
  DQ_LOG("item sheet: %s (%d x %d)%s", path.c_str(), W, H, ok ? "" : " FAILED");
  return ok;
}

} // namespace dq
