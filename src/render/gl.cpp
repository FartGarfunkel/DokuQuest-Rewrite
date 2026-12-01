#include <map>
#include "render/gl.h"
#include <SDL.h>
#include <cstdio>
#include <cstring>
#include <regex>
#include <set>
#include <algorithm>

namespace dq {

GfxCaps gfx;
static std::string g_shaderPack;
static std::set<Shader*>& liveShaders() { static std::set<Shader*>* s = new std::set<Shader*>(); return *s; }   // kept past exit
static bool g_noPack = false;   // compiling a pack's shader failed: this one falls back to the game's own

// Shader packs: a folder userDir()/shaderpacks/<name>/ whose files replace the game's
// shaders of the same name (chunk.glsl, sky.glsl, clouds.glsl, common.glsl, ...); everything else stays.
// A pack file that doesn't compile falls back to the built-in one (the log says which).
void setShaderPack(const std::string& name) {
  g_shaderPack = name;
  if (name.empty()) { DQ_LOG("shader pack: none"); return; }
  fs::path dir = userDir() / "shaderpacks" / name;
  std::error_code ec;
  if (fs::exists(dir, ec) && !fs::is_directory(dir, ec)) { DQ_LOG("shader pack '%s': a full shader pack (its post passes run: render/post_layer.cpp)", name.c_str()); return; }
  if (!fs::is_directory(dir, ec)) { DQ_WARN("shader pack '%s' not found in %s", name.c_str(), (userDir() / "shaderpacks").string().c_str()); return; }
  if (fs::is_directory(dir / "shaders", ec)) DQ_LOG("shader pack '%s': a full shader pack (its post passes run: render/post_layer.cpp)", name.c_str());
  std::string files;
  for (auto& e : fs::directory_iterator(dir, ec)) if (e.path().extension() == ".glsl") files += (files.empty() ? "" : ", ") + e.path().filename().string();
  DQ_LOG("shader pack '%s': replaces %s", name.c_str(), files.empty() ? "nothing (no .glsl files)" : files.c_str());
}
const std::string& shaderPack() { return g_shaderPack; }
bool shaderPackLacks(const std::string& file, const std::string& needle) {
  if (g_shaderPack.empty()) return false;
  const auto src = readFile(userDir() / "shaderpacks" / g_shaderPack / file);
  return src && src->find(needle) == std::string::npos;
}
std::vector<std::string> listShaderPacks() {
  std::vector<std::string> out;
  std::error_code ec;
  fs::path dir = userDir() / "shaderpacks";
  if (fs::is_directory(dir, ec)) for (auto& e : fs::directory_iterator(dir, ec)) {
    // folders (our own packs, or a full shader pack unpacked), and full shader packs as they come, zipped
    if (e.is_directory(ec)) out.push_back(e.path().filename().string());
    else if (toLower(e.path().extension().string()) == ".zip") out.push_back(e.path().filename().string());
  }
  std::sort(out.begin(), out.end());
  return out;
}
// every shader again (a shader pack was switched): the game's renderers keep their Shader objects
int reloadAllShaders() {
  int ok = 0;
  for (Shader* s : std::vector<Shader*>(liveShaders().begin(), liveShaders().end())) {
    if (s->reload()) { ok++; continue; }
    if (g_shaderPack.empty()) continue;
    g_noPack = true; if (s->reload()) ok++; g_noPack = false;   // the pack's version doesn't build: the game's own
  }
  DQ_LOG("shaders reloaded: %d of %zu", ok, liveShaders().size());
  return ok;
}

static void GLAD_API_PTR glDebugCb(GLenum, GLenum type, GLuint, GLenum severity, GLsizei, const GLchar* msg, const void*) {
  static int n = 0;   // (a driver can say the same each frame: the first 120)
  if ((severity == GL_DEBUG_SEVERITY_HIGH || severity == GL_DEBUG_SEVERITY_MEDIUM || type == GL_DEBUG_TYPE_ERROR) && n < 120) { n++; DQ_WARN("GL: %s", msg); }
}

// ---- OpenGL ES 3 (Android phones without Vulkan 1.3): the Legacy renderer on the phone's GLES driver.
// glad's loader is the desktop one. Told "OpenGL ES 3.2" it loads the functions up to 3.2 only, and the Legacy path
// uses 3.3's too (the instancing divisor, sampler objects), which ES 3.0 has under the same names: so while it loads,
// glGetString(GL_VERSION) says 3.3. The few desktop calls ES lacks get ES versions (esFixups), and shaders get the ES
// version line (forDriver).
static const GLubyte* (GLAD_API_PTR* g_esRealGetString)(GLenum) = nullptr;
static bool g_esLoading = false;
static const GLubyte* GLAD_API_PTR esGetString(GLenum name) {
  if (g_esLoading && name == GL_VERSION) return (const GLubyte*)"3.3";
  return g_esRealGetString ? g_esRealGetString(name) : nullptr;
}
static GLADapiproc esLoad(const char* name) {
  void* p = SDL_GL_GetProcAddress(name);
  if (std::strcmp(name, "glGetString") == 0) { g_esRealGetString = (const GLubyte* (GLAD_API_PTR*)(GLenum))p; return (GLADapiproc)esGetString; }
  return (GLADapiproc)p;
}
static void GLAD_API_PTR esClearDepth(GLdouble d) {
  static auto f = (void (GLAD_API_PTR*)(GLfloat))SDL_GL_GetProcAddress("glClearDepthf");
  if (f) f((GLfloat)d);
}
static void GLAD_API_PTR esPolygonMode(GLenum, GLenum) {}   // (ES draws filled only)
static void GLAD_API_PTR esDrawBuffer(GLenum b) { glDrawBuffers(1, &b); }
// glGetTexImage (the item icon atlas reads itself back): the bound 2D texture's level, read through a framebuffer
static void GLAD_API_PTR esGetTexImage(GLenum target, GLint level, GLenum format, GLenum type, void* pixels) {
  if (target != GL_TEXTURE_2D || !glad_glGetTexLevelParameteriv) return;
  GLint tex = 0, w = 0, h = 0, fb = 0;
  glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex);
  glGetTexLevelParameteriv(GL_TEXTURE_2D, level, GL_TEXTURE_WIDTH, &w);
  glGetTexLevelParameteriv(GL_TEXTURE_2D, level, GL_TEXTURE_HEIGHT, &h);
  if (!tex || w <= 0 || h <= 0) return;
  glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &fb);
  GLuint tmp = 0; glGenFramebuffers(1, &tmp);
  glBindFramebuffer(GL_READ_FRAMEBUFFER, tmp);
  glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, (GLuint)tex, level);
  glReadPixels(0, 0, w, h, format, type, pixels);
  glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)fb);
  glDeleteFramebuffers(1, &tmp);
}
static bool esHasExtension(const char* name) {
  GLint n = 0; glGetIntegerv(GL_NUM_EXTENSIONS, &n);
  for (GLint i = 0; i < n; i++) if (const char* e = (const char*)glGetStringi(GL_EXTENSIONS, (GLuint)i)) if (std::strcmp(e, name) == 0) return true;
  return false;
}
// Copying the picture into a texture (glCopyTexSubImage2D: the water's view of the scene, the colour filter, the post
// passes): ES allows it only between matching formats, and a phone's window has no alpha (RGB into the RGBA8 texture:
// GL_INVALID_OPERATION, nothing copied, and the colour filter drew its empty texture over the whole world, grey on an
// Adreno 640). Each source / texture pair is tried the plain way once; one the driver refuses is blitted instead
// (glBlitFramebuffer converts between fixed-point formats).
static PFNGLCOPYTEXSUBIMAGE2DPROC g_esRealCopyTexSub = nullptr;
static void GLAD_API_PTR esCopyTexSubImage2D(GLenum target, GLint level, GLint xoff, GLint yoff, GLint x, GLint y, GLsizei w, GLsizei h) {
  if (target != GL_TEXTURE_2D) { g_esRealCopyTexSub(target, level, xoff, yoff, x, y, w, h); return; }
  GLint readFb = 0, tex = 0; glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &readFb); glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex);
  static std::map<std::pair<GLint, GLint>, int> way;   // 1: the plain copy works, 2: blitted
  int& w0 = way[{readFb, tex}];
  if (w0 != 2) {
    if (w0 == 0) while (glGetError() != GL_NO_ERROR) {}
    g_esRealCopyTexSub(target, level, xoff, yoff, x, y, w, h);
    if (w0 == 1) return;
    if (glGetError() == GL_NO_ERROR) { w0 = 1; return; }
    w0 = 2;
    static int told = 0;
    if (told++ < 8) DQ_LOG("gles: picture %d into texture %d: formats differ, blitted instead", (int)readFb, (int)tex);
  }
  static GLuint fbo = 0;
  if (!fbo) glGenFramebuffers(1, &fbo);
  GLint drawFb = 0; glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFb);
  const GLboolean sc = glIsEnabled(GL_SCISSOR_TEST);
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo);
  glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, (GLuint)tex, level);
  if (sc) glDisable(GL_SCISSOR_TEST);
  glBlitFramebuffer(x, y, x + w, y + h, xoff, yoff, xoff + w, yoff + h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
  if (sc) glEnable(GL_SCISSOR_TEST);
  glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, 0, 0);
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)drawFb);
}

static void esFixups(int glesVersion) {
  g_esRealCopyTexSub = glad_glCopyTexSubImage2D;
  glad_glCopyTexSubImage2D = esCopyTexSubImage2D;
  glad_glClearDepth = esClearDepth;
  glad_glPolygonMode = esPolygonMode;
  glad_glDrawBuffer = esDrawBuffer;
  glad_glGetTexImage = esGetTexImage;
  // The chunks draw with a base vertex: core in ES 3.2, an extension before it. Below 3.2 the pointer the loader
  // hands out for the core name is not to be trusted (an ES 3.0 driver gave one that drew the world in pieces):
  // only the extension's own function, else world_renderer.cpp points the vertex inputs at each section instead.
  gfx.baseVertex = glesVersion >= 32;
  if (!gfx.baseVertex) {
    glad_glDrawElementsBaseVertex = nullptr;
    for (const char* ext : {"GL_OES_draw_elements_base_vertex", "GL_EXT_draw_elements_base_vertex"}) {
      if (!esHasExtension(ext)) continue;
      const std::string fn = std::string("glDrawElementsBaseVertex") + (ext[3] == 'O' ? "OES" : "EXT");
      glad_glDrawElementsBaseVertex = (PFNGLDRAWELEMENTSBASEVERTEXPROC)SDL_GL_GetProcAddress(fn.c_str());
      if (glad_glDrawElementsBaseVertex) { gfx.baseVertex = true; break; }
    }
  }
  DQ_LOG("OpenGL ES %d.%d: base-vertex draws %s", glesVersion / 10, glesVersion % 10, gfx.baseVertex ? "by the driver" : "by moving the vertex inputs");
}
// the header an ES shader starts with: its version, and the precision desktop GLSL doesn't ask for
static std::string glesHead() {
  const int v = gfx.glesVersion >= 32 ? 320 : gfx.glesVersion >= 31 ? 310 : 300;
  return "#version " + std::to_string(v) + " es\n#define DQ_GLES 1\n"
         "precision highp float;\nprecision highp int;\nprecision highp sampler2D;\nprecision highp sampler3D;\n"
         "precision highp samplerCube;\nprecision highp sampler2DArray;\nprecision highp sampler2DShadow;\n"
         "precision highp sampler2DArrayShadow;\nprecision highp usampler2D;\nprecision highp isampler2D;\n"
         "precision highp usampler2DArray;\nprecision highp usampler3D;\n";
}
// a shader's text for the driver in use: on GLES its desktop version line becomes the ES header, and
// noperspective (not in GLSL ES) goes, those varyings then interpolating with perspective
static std::string forDriver(const std::string& src) {
  if (!gfx.gles) return src;
  std::string s = src;
  size_t v = s.find("#version");
  if (v != std::string::npos) { size_t e = s.find('\n', v); s.replace(v, e == std::string::npos ? std::string::npos : e - v + 1, glesHead()); }
  else s = glesHead() + s;
  for (size_t p; (p = s.find("noperspective ")) != std::string::npos;) s.erase(p, 14);
  return s;
}

bool gfxInit(RendererKind kind) {
  int profile = 0;
  SDL_GL_GetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, &profile);
  const bool es = profile == SDL_GL_CONTEXT_PROFILE_ES;
  int ver;
  if (es) { g_esLoading = true; ver = gladLoadGL(esLoad); g_esLoading = false; }
  else ver = gladLoadGL((GLADloadfunc)SDL_GL_GetProcAddress);
  if (!ver) { DQ_ERR("could not load OpenGL"); return false; }
  gfx.major = GLAD_VERSION_MAJOR(ver); gfx.minor = GLAD_VERSION_MINOR(ver);
  gfx.vendor = (const char*)glGetString(GL_VENDOR);
  gfx.renderer = (const char*)glGetString(GL_RENDERER);
  gfx.version = (const char*)glGetString(GL_VERSION);
  gfx.gles = es;
  gfx.baseVertex = true;
  if (es) { int a = 3, b = 0; std::sscanf(gfx.version.c_str(), "OpenGL ES %d.%d", &a, &b); gfx.glesVersion = a * 10 + b; esFixups(gfx.glesVersion); }
  int v = gfx.major * 10 + gfx.minor;
  gfx.vulkan = false;
  gfx.modern = kind == RendererKind::Modern && v >= 43;
  gfx.mdi = gfx.modern && (v >= 43 || GLAD_GL_ARB_multi_draw_indirect);
  gfx.bufferStorage = gfx.modern && (v >= 44 || GLAD_GL_ARB_buffer_storage);
  gfx.anisotropic = v >= 46 || GLAD_GL_EXT_texture_filter_anisotropic || GLAD_GL_ARB_texture_filter_anisotropic;
  if (gfx.anisotropic) glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY, &gfx.maxAniso);
  glGetIntegerv(GL_MAX_ARRAY_TEXTURE_LAYERS, &gfx.maxArrayLayers);
  glGetIntegerv(GL_MAX_TEXTURE_IMAGE_UNITS, &gfx.maxTexUnits);
  // GLES (phones): the fragment limit is often 16, but the chunk shader samples at most 15 textures there, the tiles'
  // third page among them; that page only needs units 16..18 to exist, and the combined limit says they do (32 at
  // least on ES 3.0). Kept at 16, a phone had two pages and the blocks past 4096 tiles came out wrong.
  if (es) { GLint comb = 0; glGetIntegerv(GL_MAX_COMBINED_TEXTURE_IMAGE_UNITS, &comb); if (comb >= 19) gfx.maxTexUnits = std::max(gfx.maxTexUnits, 19); }
  if (v >= 43 || GLAD_GL_KHR_debug) {
    GLint flags = 0; glGetIntegerv(GL_CONTEXT_FLAGS, &flags);
    // (DQ_GL_DEBUG=1: a phone's driver says what it refuses, call by call; slow, so only when asked)
    if ((flags & GL_CONTEXT_FLAG_DEBUG_BIT) || (es && std::getenv("DQ_GL_DEBUG"))) { glEnable(GL_DEBUG_OUTPUT); glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS); glDebugMessageCallback(glDebugCb, nullptr); DQ_LOG("gl: driver debug messages on"); }
  }
  if (es) DQ_LOG("%s (legacy path on OpenGL ES) — %s / %s", gfx.version.c_str(), gfx.vendor.c_str(), gfx.renderer.c_str());
  else DQ_LOG("OpenGL %d.%d (%s path) — %s / %s", gfx.major, gfx.minor, gfx.modern ? "modern" : "legacy", gfx.vendor.c_str(), gfx.renderer.c_str());
  return true;
}

void glCheck(const char* where) {
  GLenum e = glGetError();
  if (e != GL_NO_ERROR) DQ_WARN("GL error 0x%x at %s", e, where);
}

std::string shaderSource(const std::string& file) {
  std::optional<std::string> src;
  // "builtin:name.glsl" is always the game's own file (a pack's file can include the one it replaces)
  bool builtin = file.rfind("builtin:", 0) == 0;
  std::string name = builtin ? file.substr(8) : file;
  if (!builtin && !g_shaderPack.empty() && !g_noPack) src = readFile(userDir() / "shaderpacks" / g_shaderPack / name);
  if (!src) src = readFile(assetsDir() / "shaders" / name);
  if (!src) { DQ_ERR("missing shader %s", file.c_str()); return ""; }
  // #include "file"
  std::string out; size_t pos = 0;
  while (true) {
    size_t i = src->find("#include \"", pos);
    if (i == std::string::npos) { out += src->substr(pos); break; }
    out += src->substr(pos, i - pos);
    size_t e = src->find('"', i + 10);
    out += shaderSource(src->substr(i + 10, e - i - 10));
    pos = src->find('\n', e); if (pos == std::string::npos) break;
  }
  return out;
}

static GLuint compile(GLenum type, const std::string& text, const std::string& name) {
  GLuint s = glCreateShader(type);
  const std::string src = forDriver(text);
  const char* p = src.c_str();
  glShaderSource(s, 1, &p, nullptr);
  glCompileShader(s);
  GLint ok = 0; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
  if (!ok) {
    char log[4096]; glGetShaderInfoLog(s, sizeof log, nullptr, log);
    DQ_ERR("shader %s failed:\n%s", name.c_str(), log);
    glDeleteShader(s); return 0;
  }
  return s;
}

GLuint buildProgram(const std::string& vs, const std::string& fsrc, const std::string& name, std::string* err) {
  auto comp = [&](GLenum type, const std::string& text) -> GLuint {
    const std::string src = forDriver(text);
    GLuint s = glCreateShader(type); const char* p = src.c_str();
    glShaderSource(s, 1, &p, nullptr); glCompileShader(s);
    GLint ok = 0; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) { char log[4096]; glGetShaderInfoLog(s, sizeof log, nullptr, log); if (err) *err = log; DQ_WARN("shader %s (%s) failed:\n%s", name.c_str(), type == GL_VERTEX_SHADER ? "vertex" : "fragment", log); glDeleteShader(s); return 0; }
    return s;
  };
  GLuint v = comp(GL_VERTEX_SHADER, vs), f = v ? comp(GL_FRAGMENT_SHADER, fsrc) : 0;
  if (!v || !f) { if (v) glDeleteShader(v); return 0; }
  GLuint p = glCreateProgram(); glAttachShader(p, v); glAttachShader(p, f); glLinkProgram(p);
  glDeleteShader(v); glDeleteShader(f);
  GLint ok = 0; glGetProgramiv(p, GL_LINK_STATUS, &ok);
  if (!ok) { char log[4096]; glGetProgramInfoLog(p, sizeof log, nullptr, log); if (err) *err = log; DQ_WARN("shader %s didn't link:\n%s", name.c_str(), log); glDeleteProgram(p); return 0; }
  return p;
}

Shader::~Shader() { liveShaders().erase(this); if (prog && !gfx.gone) glDeleteProgram(prog); }
bool Shader::load(const std::string& vs, const std::string& fs, const std::vector<std::string>& defines) {
  vsf = vs; fsf = fs; defs = defines;
  liveShaders().insert(this);
  if (reload()) return true;
  if (g_shaderPack.empty()) return false;
  // the pack's version doesn't build: the game's own instead
  DQ_WARN("shader pack '%s': %s did not compile, using the built-in shader", g_shaderPack.c_str(), vs.c_str());
  g_noPack = true; bool ok = reload(); g_noPack = false;
  return ok;
}
bool Shader::reload() {
  std::string head = gfx.modern ? "#version 450 core\n#define DQ_MODERN 1\n" : "#version 330 core\n";
  for (auto& d : defs) head += "#define " + d + "\n";
  GLuint v = compile(GL_VERTEX_SHADER, head + "#define VERTEX 1\n" + shaderSource(vsf), vsf);
  GLuint f = compile(GL_FRAGMENT_SHADER, head + "#define FRAGMENT 1\n" + shaderSource(fsf), fsf);
  if (!v || !f) { if (v) glDeleteShader(v); if (f) glDeleteShader(f); return false; }
  GLuint p = glCreateProgram();
  glAttachShader(p, v); glAttachShader(p, f);
  glLinkProgram(p);
  glDeleteShader(v); glDeleteShader(f);
  GLint ok = 0; glGetProgramiv(p, GL_LINK_STATUS, &ok);
  if (!ok) { char log[4096]; glGetProgramInfoLog(p, sizeof log, nullptr, log); DQ_ERR("link %s+%s failed:\n%s", vsf.c_str(), fsf.c_str(), log); glDeleteProgram(p); return false; }
  if (prog) glDeleteProgram(prog);
  prog = p; locs.clear();
  return true;
}
GLint Shader::loc(const char* name) {
  auto it = locs.find(name);
  if (it != locs.end()) return it->second;
  GLint l = glGetUniformLocation(prog, name);
  locs[name] = l;
  return l;
}

GLuint quadIndexBuffer(size_t quads) {
  static GLuint ibo = 0; static size_t have = 0;
  if (quads <= have && ibo) return ibo;
  size_t n = std::max<size_t>(quads, have * 2); n = std::max<size_t>(n, 16384);
  std::vector<u32> idx(n * 6);
  for (size_t q = 0; q < n; q++) { u32 b = (u32)q * 4; u32* o = &idx[q * 6]; o[0] = b; o[1] = b + 1; o[2] = b + 2; o[3] = b; o[4] = b + 2; o[5] = b + 3; }
  if (!ibo) glGenBuffers(1, &ibo);
  // bind through a temporary VAO-less binding is fine for ELEMENT_ARRAY in core if a VAO is bound; use COPY_WRITE
  glBindBuffer(GL_COPY_WRITE_BUFFER, ibo);
  glBufferData(GL_COPY_WRITE_BUFFER, idx.size() * 4, idx.data(), GL_STATIC_DRAW);
  glBindBuffer(GL_COPY_WRITE_BUFFER, 0);
  have = n;
  return ibo;
}

Mesh::~Mesh() { release(); }
void Mesh::release() {
  if (!gfx.gone) {   // (after quit the context took them with it)
    if (vao) glDeleteVertexArrays(1, &vao);
    if (vbo) glDeleteBuffers(1, &vbo);
    if (ibo && !sharedIbo) glDeleteBuffers(1, &ibo);
  }
  vao = vbo = ibo = 0; count = 0;
}
void Mesh::setup(GLsizei stride, const std::vector<VertexAttrib>& attribs) { stride_ = stride; attrs = attribs; }
static void applyAttribs(GLsizei stride, const std::vector<VertexAttrib>& attrs) {
  for (auto& a : attrs) {
    glEnableVertexAttribArray(a.index);
    if (a.integer) glVertexAttribIPointer(a.index, a.size, a.type, stride, (void*)(uintptr_t)a.offset);
    else glVertexAttribPointer(a.index, a.size, a.type, a.normalized, stride, (void*)(uintptr_t)a.offset);
  }
}
void Mesh::upload(const void* verts, size_t vbytes, const u32* idx, size_t icount, GLenum usage) {
  if (!vao) { glGenVertexArrays(1, &vao); glGenBuffers(1, &vbo); }
  glBindVertexArray(vao);
  glBindBuffer(GL_ARRAY_BUFFER, vbo);
  glBufferData(GL_ARRAY_BUFFER, vbytes, verts, usage);
  if (sharedIbo || !ibo) { glGenBuffers(1, &ibo); sharedIbo = false; }
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo);
  glBufferData(GL_ELEMENT_ARRAY_BUFFER, icount * 4, idx, usage);
  applyAttribs(stride_, attrs);
  glBindVertexArray(0);
  count = icount;
}
void Mesh::uploadQuads(const void* verts, size_t vbytes, size_t quads, GLenum usage) {
  GLuint shared = quadIndexBuffer(quads);
  if (!vao) { glGenVertexArrays(1, &vao); glGenBuffers(1, &vbo); }
  glBindVertexArray(vao);
  glBindBuffer(GL_ARRAY_BUFFER, vbo);
  glBufferData(GL_ARRAY_BUFFER, vbytes, verts, usage);
  if (ibo && !sharedIbo) glDeleteBuffers(1, &ibo);
  ibo = shared; sharedIbo = true;
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo);
  applyAttribs(stride_, attrs);
  glBindVertexArray(0);
  count = quads * 6;
}
void Mesh::draw(GLenum mode) const { if (!count) return; glBindVertexArray(vao); glDrawElements(mode, (GLsizei)count, GL_UNSIGNED_INT, nullptr); }
void Mesh::drawRange(size_t first, size_t n, GLenum mode) const { if (!n) return; glBindVertexArray(vao); glDrawElements(mode, (GLsizei)n, GL_UNSIGNED_INT, (void*)(first * 4)); }

GLuint makeTexture2D(int w, int h, const void* rgba, bool nearest, bool mips, bool repeat) {
  GLuint t; glGenTextures(1, &t);
  glBindTexture(GL_TEXTURE_2D, t);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
  if (mips) glGenerateMipmap(GL_TEXTURE_2D);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, nearest ? GL_NEAREST : GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, mips ? (nearest ? GL_NEAREST_MIPMAP_LINEAR : GL_LINEAR_MIPMAP_LINEAR) : (nearest ? GL_NEAREST : GL_LINEAR));
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE);
  return t;
}
GLuint makeTextureArray(int w, int h, int layers, const void* rgba, bool mips, bool linear) {
  GLuint t; glGenTextures(1, &t);
  glBindTexture(GL_TEXTURE_2D_ARRAY, t);
  glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_RGBA8, w, h, layers, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
  if (mips) glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
  glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, linear ? GL_LINEAR : GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, mips ? GL_NEAREST_MIPMAP_LINEAR : linear ? GL_LINEAR : GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_REPEAT);
  glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_REPEAT);
  if (mips) glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAX_LEVEL, 4);
  return t;
}

} // namespace dq
