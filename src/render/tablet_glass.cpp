// render/tablet_glass.cpp — see tablet_glass.h
#include "render/tablet_glass.h"
#include "render/gl.h"
#include "assets/item_models.h"
#include "assets/tablet_model.h"
#include <memory>

namespace dq {

namespace {
struct Glass {
  std::unique_ptr<Shader> sh; bool tried = false;
  GLuint vao = 0, vbo = 0;
  GLuint fbo = 0, tex = 0; int w = 0, h = 0; bool have = false;
  vec4 view{0, 0, 1, 1};
};
Glass& G() { static Glass* g = new Glass(); return *g; }   // (kept past exit: GL objects)
bool init() {
  Glass& g = G();
  if (g.tried) return g.sh && g.sh->ok();
  g.tried = true;
  g.sh = std::make_unique<Shader>();
  if (!g.sh->load("tablet_glass.glsl", "tablet_glass.glsl")) { DQ_LOG("tablet: glass shader failed"); return false; }
  const float Q[] = {-0.5f, -0.5f, 0, 0, 1, 0.5f, -0.5f, 0, 1, 1, 0.5f, 0.5f, 0, 1, 0, -0.5f, -0.5f, 0, 0, 1, 0.5f, 0.5f, 0, 1, 0, -0.5f, 0.5f, 0, 0, 0};
  glGenVertexArrays(1, &g.vao); glGenBuffers(1, &g.vbo);
  glBindVertexArray(g.vao); glBindBuffer(GL_ARRAY_BUFFER, g.vbo);
  glBufferData(GL_ARRAY_BUFFER, sizeof(Q), Q, GL_STATIC_DRAW);
  glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 20, (void*)0);
  glEnableVertexAttribArray(1); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 20, (void*)12);
  glBindVertexArray(0);
  return true;
}
}  // namespace

void drawTabletCase(VoxelRenderer& VR, const mat4& frame, VoxelLight L) {
  const VoxelModel& m = itemModel(TABLET_MODEL);
  if (!m.ready()) return;
  VR.draw(m.gl, frame * m.matrix(), L);
}

mat4 tabletScreenMatrix(const mat4& frame) {
  return glm::scale(glm::translate(frame, vec3(0, 0, TABLET_SCREEN_Z)), vec3(TABLET_SCREEN_W, TABLET_SCREEN_H, 1));
}

void tabletGlassCaptureWorld() {
  Glass& g = G();
  GLint vp[4]; glGetIntegerv(GL_VIEWPORT, vp);
  GLint drawFb = 0, readFb = 0; glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFb); glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &readFb);
  const int w = std::max(1, (int)vp[2]), h = std::max(1, (int)vp[3]);
  if (!g.fbo) { glGenFramebuffers(1, &g.fbo); glGenTextures(1, &g.tex); }
  if (g.w != w || g.h != h) {
    glBindTexture(GL_TEXTURE_2D, g.tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, g.fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g.tex, 0);
    g.w = w; g.h = h;
  }
  // (the same size: a multisampled frame resolves into it)
  glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)drawFb); glBindFramebuffer(GL_DRAW_FRAMEBUFFER, g.fbo);
  glBlitFramebuffer(vp[0], vp[1], vp[0] + w, vp[1] + h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
  glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)readFb); glBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)drawFb);
  g.view = vec4((float)vp[0], (float)vp[1], (float)w, (float)h);
  g.have = true;
}

void drawTabletGlass(const FrameCtx& f, const mat4& viewProj, const mat4& screen, unsigned menuTex, vec4 uv, bool world, float lightK) {
  if (!init()) return;
  Glass& g = G();
  Shader& sh = *g.sh;
  sh.use();
  sh.set("uViewProj", viewProj); sh.set("uModel", screen); sh.set("uUV", uv);
  sh.set("uMenu", 0); sh.set("uScene", 1);
  sh.set("uHasMenu", menuTex ? 1.f : 0.f);
  const bool scene = world && g.have && g.tex;
  sh.set("uHasScene", scene ? 1.f : 0.f);
  sh.set("uView", g.view); sh.set("uTime", (float)std::fmod(f.time, 1000.0)); sh.set("uLightK", lightK);
  glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, scene ? g.tex : 0);
  glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, menuTex);
  glDisable(GL_CULL_FACE);
  glBindVertexArray(g.vao);
  glDrawArrays(GL_TRIANGLES, 0, 6);
  glBindVertexArray(0);
  glEnable(GL_CULL_FACE);
  glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, 0); glActiveTexture(GL_TEXTURE0);
}

} // namespace dq
