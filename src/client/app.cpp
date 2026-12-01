#include "assets/char_lowpoly.h"
#include "assets/pack_models.h"
#include "assets/local_models.h"
#include "client/app.h"
#include "world/shapes.h"
#include "client/bench.h"
#include "assets/font_files.h"
#include "render/ore_overlay.h"
#include "ui/book_ui.h"
#include "render/gpu_select.h"
#include "render/weather_sprites.h"
#include <algorithm>
#include <cfloat>
#include <thread>
#include <cstdlib>
#include <cstring>
#include "render/particles.h"
#include "common/ui_scale.h"
#include "ui/profiles.h"
#include "client/test_script.h"
#include "render/portal_view.h"
#include "render/vk_backend.h"
#include "client/netplay.h"
#include "render/tile_anim.h"
#include "client/session.h"
#include "core/init.h"
#include "render/env_layers.h"
#include "ui/screen.h"
#include "ui/ui.h"
#include "ui/osk.h"
#include "ui/theme.h"
#include "audio/audio.h"
#include "client/client_fx.h"
#include "mod/modloader.h"
#include "assets/icons.h"
#include <imgui.h>
#include <imgui_impl_sdl2.h>
#include <imgui_impl_opengl3.h>
#include <ctime>

namespace dq { void applyGrassSetting(const Settings& s); }   // render/world_renderer.cpp

namespace dq {

static App* g_app = nullptr;
App& app() { return *g_app; }
App* appIfAny() { return g_app; }
static double g_runStart = 0;   // (when App::run began: the first frame's log line)
static bool g_testNoVulkan = false;   // --renderer vulkan-missing (initWindow)

#ifdef __ANDROID__
// A phone whose Vulkan driver takes the game down as it starts would do it on every start, before Options could be
// reached. So a mark is left while Vulkan starts and taken away once it has drawn for a while (or the game was left or
// closed normally); a mark found at the next start means that start died, and the game draws with OpenGL ES from then
// on (Options → Video → Renderer switches back).
static fs::path vulkanMark() { return userDir() / "vulkan_starting"; }
static void clearVulkanMark() { std::error_code ec; fs::remove(vulkanMark(), ec); }
static bool g_vulkanFellBack = false;

// one frame with the game's name while the rest of the start-up runs (drawn the way frameLoop draws a frame)
static void androidLoadingFrame(App& a) {
  if (gfx.vulkan) gfxVulkanNewFrame();
  ImGui_ImplOpenGL3_NewFrame(); ImGui_ImplSDL2_NewFrame(); ImGui::NewFrame();
  int dw = 0, dh = 0; SDL_GL_GetDrawableSize(a.window, &dw, &dh);
  glViewport(0, 0, dw, dh);
  glClearColor(0.05f, 0.04f, 0.035f, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
  ImDrawList* dl = ImGui::GetForegroundDrawList();
  const ImVec2 size = ImGui::GetIO().DisplaySize;
  auto centred = [&](ImFont* f, const char* text, float y, ImU32 col) {
    if (!f) f = ImGui::GetFont();
    const ImVec2 ts = f->CalcTextSizeA(f->FontSize, FLT_MAX, 0, text);
    dl->AddText(f, f->FontSize, ImVec2((size.x - ts.x) * 0.5f, y), col, text);
  };
  centred(a.fontTitle, "DokuQuest", size.y * 0.38f, IM_COL32(236, 226, 205, 255));
  centred(a.fontUi, "Loading\xE2\x80\xA6", size.y * 0.56f, IM_COL32(170, 160, 140, 255));
  ImGui::Render();
  ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
  if (gfx.vulkan) gfxVulkanPresent(a.window);
  else SDL_GL_SwapWindow(a.window);
}
#endif
App::App() = default;
App::~App() = default;

void App::parseArgs(int argc, char** argv) {
  for (int i = 1; i < argc; i++) {
    std::string a = argv[i];
    auto next = [&]() -> std::string { return i + 1 < argc ? argv[++i] : ""; };
    if (a == "--renderer") {
      std::string r = next(); args.rendererSet = true;
      // (tests: "vulkan-missing" is a device without Vulkan 1.3 — the window made for Vulkan, then the way to OpenGL ES)
      if (r == "vulkan-missing") { g_testNoVulkan = true; r = "vulkan"; }
      args.renderer = r == "legacy" ? RendererKind::Legacy : r == "vulkan" ? RendererKind::Vulkan : RendererKind::Modern;
    }
    else if (a == "--world") args.world = next();
    else if (a == "--create") args.createWorld = next();
    else if (a == "--seed") args.seed = next();
    else if (a == "--world-type") args.worldType = next();
    else if (a == "--rule") {
      const std::string kv = next(); const size_t eq = kv.find('=');
      if (eq != std::string::npos && eq > 0) {
        const std::string k = kv.substr(0, eq), v = kv.substr(eq + 1);
        if (v == "true" || v == "false") args.rules[k] = v == "true";
        else { char* end = nullptr; const double d = std::strtod(v.c_str(), &end); if (end && *end == 0 && !v.empty()) args.rules[k] = d; else args.rules[k] = v; }
      }
    }
    else if (a == "--userdir") args.userDir = next();
    else if (a == "--connect") args.server = next();
    else if (a == "--smoke-frames") args.smokeFrames = std::stoi(next());
    else if (a == "--smoke-shot") args.smokeShot = next();
    else if (a == "--smoke-script") { auto j = readJson(next()); if (j) args.smokeScript = *j; }
    else if (a == "--launcher") args.fromLauncher = true;
    else if (a == "--screen") args.screen = next();
    else if (a == "--bridge") { args.bridge = 25590; if (i + 1 < argc && std::isdigit((unsigned char)argv[i + 1][0])) args.bridge = std::atoi(argv[++i]); }
  }
}

// The game's window. On Android the app's surface can be away for a while as the game starts (the screen turning to
// landscape; the app left and opened again while it loads): SDL can't make the window then ("Could not fetch native
// window"), and the game used to stop. It waits for the surface instead (up to ten minutes), pumping SDL's events.
static SDL_Window* openWindow(const Settings& s, Uint32 flags) {
  SDL_Window* w = SDL_CreateWindow(("DokuQuest " DQ_VERSION), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, s.windowW, s.windowH, flags);
#ifdef __ANDROID__
  for (int i = 0; !w && i < 3000; i++) {
    if (i == 0) DQ_WARN("window: %s; waiting for the app's surface", SDL_GetError());
    SDL_PumpEvents(); SDL_Delay(200);
    w = SDL_CreateWindow(("DokuQuest " DQ_VERSION), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, s.windowW, s.windowH, flags);
    if (w) DQ_LOG("window: made after waiting %.1f s for the app's surface", (i + 1) * 0.2);
  }
#endif
  return w;
}

bool App::initWindow() {
#ifdef SDL_HINT_WINDOWS_DPI_AWARENESS
  SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");   // physical pixels, so we scale the UI ourselves
#endif
  // Controllers keep reading while the window is not in front. SDL's default drops every press then, and losing the
  // focus is exactly when the pause screen opens by itself: the controller was dead on it. What a pad may do in the
  // background is decided in the frame loop (Input::background).
  SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
  if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_EVENTS) != 0) { DQ_ERR("SDL: %s", SDL_GetError()); return false; }
  SDL_SetHint(SDL_HINT_MOUSE_RELATIVE_MODE_WARP, settings.rawMouse ? "0" : "1");   // raw look, unless Settings asks for warping
  if (auto db = readFile(assetsDir() / "gamecontrollerdb.txt")) SDL_GameControllerAddMappingsFromRW(SDL_RWFromConstMem(db->data(), (int)db->size()), 1);
  // a 1280×720 window is tiny on a 2K/3K/4K monitor; grow the untouched default so Auto has room
  {
    SDL_Rect bounds{0, 0, 1920, 1080}, usable{0, 0, 1280, 720};
    if (SDL_GetDisplayBounds(0, &bounds) != 0 || bounds.w < 320 || bounds.h < 240) bounds = {0, 0, 1920, 1080};
    if (SDL_GetDisplayUsableBounds(0, &usable) != 0 || usable.w < 320 || usable.h < 240) usable = bounds;
    int edge = std::min(bounds.w, bounds.h);
    float z = uiZoomFromSetting(settings.guiScale, uiTierForEdge(edge).zoom);
    int w = settings.windowW, h = settings.windowH;
    gameWindowForZoom(z, usable.w, usable.h, settings.windowW, settings.windowH, w, h);
    settings.windowW = w; settings.windowH = h;
  }
  RendererKind want = args.rendererSet ? args.renderer : settings.renderer;
#ifdef __ANDROID__
  if (want != RendererKind::Legacy) want = RendererKind::Vulkan;   // (Legacy here = OpenGL ES, below)
  const bool fullscreen = true;   // (the whole screen, the system bars hidden)
#else
  const bool fullscreen = settings.fullscreen;
#endif
  if (want == RendererKind::Vulkan) {
    Uint32 flags = SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI | (fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
    window = openWindow(settings, flags);
    if (!window) { DQ_ERR("window: %s", SDL_GetError()); return false; }
    gfxVulkanSetVsync(settings.vsync != 0);   // before the swapchain is made (it was only applied on a later Options change, so Vulkan stayed at the screen's refresh rate)
#ifdef __ANDROID__
    writeFileAtomic(vulkanMark(), std::string("1"));   // (taken away after a while of drawing: see vulkanMark)
#endif
    if (!g_testNoVulkan && gfxInitVulkan(window)) {
      SDL_GetWindowSize(window, &width, &height);
      if (auto icon = readBinary(assetsDir() / "icon.png")) {
        int w, h; std::vector<u8> px;
        if (loadPngMem(icon->data(), icon->size(), w, h, px)) {
          SDL_Surface* s = SDL_CreateRGBSurfaceWithFormatFrom(px.data(), w, h, 32, w * 4, SDL_PIXELFORMAT_RGBA32);
          SDL_SetWindowIcon(window, s); SDL_FreeSurface(s);
        }
      }
      return true;
    }
#ifdef __ANDROID__
    // no Vulkan 1.3 on this phone (Android 12 and older): OpenGL ES 3 draws the game instead, the Legacy renderer on
    // the phone's GLES driver (render/gl.cpp), in a window made for it
    DQ_WARN("vulkan: not on this device, drawing with OpenGL ES");
    clearVulkanMark();   // (no Vulkan 1.3 is not a crash)
    SDL_DestroyWindow(window); window = nullptr;
    want = RendererKind::Legacy;
#else
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "DokuQuest", "Vulkan couldn't be started on this graphics driver.\nPick Modern or Legacy OpenGL in the launcher.", window);
    return false;
#endif
  }
  Uint32 flags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI | (fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
  struct Try { int maj, min; RendererKind k; };
  std::vector<Try> tries;
#ifdef __ANDROID__
  const bool gles = true;
#else
  const bool gles = std::getenv("DQ_GLES") != nullptr;   // DQ_GLES=1: Android's OpenGL ES path, tried on a PC (Mesa has GLES)
#endif
  const int profile = gles ? SDL_GL_CONTEXT_PROFILE_ES : SDL_GL_CONTEXT_PROFILE_CORE;
  if (gles) tries = {{3, 2, RendererKind::Legacy}, {3, 1, RendererKind::Legacy}, {3, 0, RendererKind::Legacy}};
  else if (want == RendererKind::Modern) tries = {{4, 6, RendererKind::Modern}, {4, 5, RendererKind::Modern}, {4, 3, RendererKind::Modern}, {3, 3, RendererKind::Legacy}};
  else tries = {{3, 3, RendererKind::Legacy}};
  for (auto& t : tries) {
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, profile);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, t.maj);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, t.min);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
#if !defined(NDEBUG) && !defined(__ANDROID__)
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_DEBUG_FLAG);
#endif
    if (!window) window = openWindow(settings, flags);
    if (!window) { DQ_ERR("window: %s", SDL_GetError()); return false; }
    glctx = SDL_GL_CreateContext(window);
    if (glctx) { if (gfxInit(t.k)) break; SDL_GL_DeleteContext(glctx); glctx = nullptr; }
  }
  if (!glctx) {
#ifdef __ANDROID__
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "DokuQuest", "DokuQuest needs Vulkan 1.3 or OpenGL ES 3, and this device's graphics driver offers neither.", window);
#else
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "DokuQuest", "Your graphics driver doesn't support OpenGL 3.3, which DokuQuest needs.\nUpdating the graphics driver usually fixes this.", window);
#endif
    return false;
  }
  SDL_GL_SetSwapInterval(settings.vsync ? 1 : 0);
  SDL_GetWindowSize(window, &width, &height);
  if (auto icon = readBinary(assetsDir() / "icon.png")) {
    int w, h; std::vector<u8> px;
    if (loadPngMem(icon->data(), icon->size(), w, h, px)) {
      SDL_Surface* s = SDL_CreateRGBSurfaceWithFormatFrom(px.data(), w, h, 32, w * 4, SDL_PIXELFORMAT_RGBA32);
      SDL_SetWindowIcon(window, s); SDL_FreeSurface(s);
    }
  }
  return true;
}

void App::initImGui() {
  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  io.IniFilename = nullptr;
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
  if (gfx.vulkan) ImGui_ImplSDL2_InitForVulkan(window);
  else ImGui_ImplSDL2_InitForOpenGL(window, glctx);
  ImGui_ImplOpenGL3_Init(gfx.gles ? "#version 300 es" : gfx.vulkan || gfx.modern ? "#version 450 core" : "#version 330 core");
  float dpi = 1; int dw, dh; SDL_GL_GetDrawableSize(window, &dw, &dh); if (width > 0) dpi = (float)dw / width;
  uiScale = clampv(height / 720.f, 0.75f, 2.5f);
  ImFontConfig cfg; cfg.OversampleH = 1; cfg.OversampleV = 1; cfg.PixelSnapH = true;
  std::string ui = fontPath(settings.extra.value("fontUi", std::string(DEFAULT_UI_FONT)), DEFAULT_UI_FONT).string(), title = fontPath(settings.extra.value("fontTitle", std::string(DEFAULT_TITLE_FONT)), DEFAULT_TITLE_FONT).string();
  static const ImWchar ranges[] = {0x0020, 0x00FF, 0x2010, 0x2027, 0x2190, 0x21FF, 0x2600, 0x26FF, 0};
  auto load = [&](const std::string& f, float px) { return fs::exists(f) ? io.Fonts->AddFontFromFileTTF(f.c_str(), px * uiScale * dpi * fontEmRatio(f) / (f == title ? 1.f : 1.2f), &cfg, ranges) : io.Fonts->AddFontDefault(); };
  fontUi = load(ui, 18); fontSmall = load(ui, 14); fontUiBig = load(ui, 24); fontTitle = load(title, 56);
  io.FontGlobalScale = 1.f / dpi;
}

void App::reloadTiles() {
  tiles = TileSet();
  loadBuiltinTiles(tiles);
  addBuiltinTileAnims(tiles);   // render/tile_anim.h (before a pack replaces tiles)
  tiles.packName = applyResourcePack(tiles, settings.resourcePack);
  applyUserTiles(tiles);   // the Texture Studio's pictures, over any pack
  paintChestTiles(tiles);  // painted chests and the party chest from the chest's own pictures (assets/pack_models.h)
  buildFurnaceModels(tiles);   // furnaces, smokers, blast furnaces with their openings hollowed (assets/pack_models.h)
  loadStationModels(tiles);    // stations drawn from imported models, local only (assets/local_models.h)
  holidayTiles(tiles);     // December's wrapped chests
  loadLocalTiles(tiles);   // imported magic's particles (local only: the spell effects import)
  buildWeatherSprites(tiles);   // render/weather_sprites.h: rain and snow from the pack, or drawn
  // ice you can see through (about 60 % cover), whichever pack painted it
  for (const char* k : {"ice", "frosted_ice"}) {
    auto it = tiles.index.find(k);
    if (it == tiles.index.end() || it->second < 0 || it->second >= tiles.count) continue;
    u8* px = tiles.rgba.data() + (size_t)it->second * tiles.size * tiles.size * 4;
    for (int i = 0; i < tiles.size * tiles.size; i++) if (px[i * 4 + 3] > 8 && px[i * 4 + 3] != 253) px[i * 4 + 3] = (u8)std::min(155, px[i * 4 + 3] * 3 / 4);
  }
  { // where each picture is opaque: plants are picked by what they show (world/shapes.h setTileOpaqueBounds)
    std::vector<std::array<float, 4>> ob((size_t)tiles.count, {0, 0, 0, 0});
    const int S = tiles.size;
    for (int t = 0; t < tiles.count; t++) {
      const u8* px = tiles.tile(t);
      int x0 = S, y0 = S, x1 = -1, y1 = -1;
      for (int y = 0; y < S; y++) for (int x = 0; x < S; x++) if (px[(y * S + x) * 4 + 3] > 24) { x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); }
      if (x1 >= 0) ob[t] = {x0 * 16.f / S, y0 * 16.f / S, (x1 + 1) * 16.f / S, (y1 + 1) * 16.f / S};
    }
    setTileOpaqueBounds(std::move(ob));
  }
  // the rubyglass, whichever pack painted it: the crystal is see-through (80 % cover, a
  // little more open here so it reads as glass in the Nether's glow), and the whole family shines from within the way
  // its emissive layers make it: the brightest half of each picture glows fully, the rest a little
  for (const char* k : {"rubyglass_crystal", "rubyglass_column", "rubyglass_node", "rubyglass_growth", "rubyglass_block", "rubyglass_bricks", "red_crystal", "red_crystal_cluster"}) {
    auto it = tiles.index.find(k);
    if (it == tiles.index.end() || it->second < 0 || it->second >= tiles.count) continue;
    const int S = tiles.size; u8* px = tiles.rgba.data() + (size_t)it->second * S * S * 4;
    const bool glass = std::string(k) == "rubyglass_crystal" || std::string(k) == "red_crystal";
    const bool giant = std::string(k) == "rubyglass_column" || std::string(k) == "rubyglass_node";   // the big crystals: see-through too
    std::vector<int> lums;
    for (int i = 0; i < S * S; i++) if (px[i * 4 + 3] > 8) lums.push_back(px[i * 4] * 3 + px[i * 4 + 1] * 6 + px[i * 4 + 2]);
    if (lums.empty()) continue;
    std::nth_element(lums.begin(), lums.begin() + lums.size() / 2, lums.end());
    const int mid = lums[lums.size() / 2];
    if (tiles.emissive.size() < (size_t)tiles.count * S * S) tiles.emissive.resize((size_t)tiles.count * S * S, 0);
    u8* e = tiles.emissive.data() + (size_t)it->second * S * S;
    for (int i = 0; i < S * S; i++) {
      if (px[i * 4 + 3] <= 8) { e[i] = 0; continue; }
      // the crystal: clear red glass (about 45 % cover, its edges a little more) with only a soft glow, so what's behind
      // it shows; the opaque rubyglass (column, node, bricks) glows the way the emissive layers do
      if (glass && px[i * 4 + 3] != 253) px[i * 4 + 3] = (u8)std::min<int>(px[i * 4 + 3], 115);
      if (giant && px[i * 4 + 3] != 253) px[i * 4 + 3] = (u8)std::min<int>(px[i * 4 + 3], 150);
      const bool bright = px[i * 4] * 3 + px[i * 4 + 1] * 6 + px[i * 4 + 2] >= mid;
      e[i] = glass ? (bright ? 120 : 25) : giant ? (bright ? 210 : 45) : (bright ? 225 : 70);
    }
  }
  buildOreOverlays(tiles);   // every ore in the colour of its rock (render/ore_overlay.h)
  bakeTileRelief(tiles);   // once per tile set: whole-voxel geometry + smooth normal maps (assets/tile_relief.cpp)
  for (int p = 0; p < 3; p++) {
    for (GLuint* t : {&tileTex.color[p], &tileTex.height[p], &tileTex.normal[p]}) { if (*t) glDeleteTextures(1, t); *t = 0; }
  }
  int page = std::min(2048, gfx.maxArrayLayers);
  const int pages = gfx.maxTexUnits >= 19 ? 3 : 2;   // (the third page's samplers: TileTextures::bind)
  // too few units for a third page (many phones): bigger pages instead, where the GPU takes that many layers
  if (tiles.count > page * pages) page = std::max(page, std::min(gfx.maxArrayLayers, (tiles.count + pages - 1) / pages));
  if (tiles.count > page * pages) DQ_WARN("tiles: %d tiles but this GPU holds %d; some blocks will look wrong", tiles.count, page * pages);
  tileTex.page = page;
  size_t tsz = (size_t)tiles.size * tiles.size;
  std::vector<u8> h4((size_t)tiles.count * tsz * 4);
  // r = geometry (whole micro-voxel steps, scaled to 0..255), g = glow; the smooth normals/crevices are their own array
  for (size_t i = 0; i < tiles.relief.size(); i++) { h4[i * 4] = (u8)((tiles.relief[i] * 255 + TileSet::RELIEF_STEPS / 2) / TileSet::RELIEF_STEPS); h4[i * 4 + 1] = tiles.emissive.empty() ? 0 : tiles.emissive[i]; h4[i * 4 + 3] = 255; }
  // The clear texels of a cutout (leaves, glass, flowers) carry the colour of their nearest painted neighbour (the alpha stays
  // clear). Mipmaps average a tile down, and clear black texels there gave every far leaf and pane a dark rim.
  std::vector<u8> bled(tiles.rgba);
  {
    const int S = tiles.size; std::vector<int> q; std::vector<u8> seen((size_t)S * S);
    for (int t = 0; t < tiles.count; t++) {
      u8* px = bled.data() + (size_t)t * tsz * 4;
      q.clear(); std::fill(seen.begin(), seen.end(), 0);
      for (int i = 0; i < S * S; i++) if (px[i * 4 + 3]) { seen[i] = 1; q.push_back(i); }
      if (q.empty() || (int)q.size() == S * S) continue;
      for (size_t h = 0; h < q.size(); h++) {   // outward from the painted texels, a ring at a time
        const int i = q[h], x = i % S, y = i / S;
        const int nb[4] = {x > 0 ? i - 1 : -1, x < S - 1 ? i + 1 : -1, y > 0 ? i - S : -1, y < S - 1 ? i + S : -1};
        for (int j : nb) if (j >= 0 && !seen[j]) { seen[j] = 1; std::memcpy(px + j * 4, px + i * 4, 3); q.push_back(j); }
      }
    }
  }
  for (int p = 0; p < pages; p++) {
    int first = p * page, n = std::min(page, tiles.count - first);
    if (n <= 0) { if (p == 2) break; n = 1; first = 0; }   // keep a valid (unused) second page; a third only when needed
    tileTex.color[p] = makeTextureArray(tiles.size, tiles.size, n, bled.data() + first * tsz * 4, true);
    tileTex.height[p] = makeTextureArray(tiles.size, tiles.size, n, h4.data() + first * tsz * 4, false);
    tileTex.normal[p] = makeTextureArray(tiles.size, tiles.size, n, tiles.normal.data() + first * tsz * 4, false, true);
  }
  applyTextureFiltering();
  setCharLook(settings.charLook);   // (the icons draw tools and weapons in the look you play in)
  itemIcons().build(tiles);
  DQ_LOG("tiles: %d micro-voxel tiles (%s)", tiles.count, tiles.packName.empty() ? "built-in Doku" : tiles.packName.c_str());
}

// anisotropic filtering on the block pictures: ground and walls seen at a slant stay sharp into the distance (the
// mipmaps alone blur them; 4x costs next to nothing, even on a laptop's own graphics)
void App::applyTextureFiltering() {
  if (!gfx.anisotropic) return;
  const int want = std::clamp(settings.extra.value("anisotropic", 4), 1, 16);
  const int a = std::max(1, std::min(want, (int)gfx.maxAniso));
  for (int p = 0; p < 3; p++) if (tileTex.color[p]) {
    glBindTexture(GL_TEXTURE_2D_ARRAY, tileTex.color[p]);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAX_ANISOTROPY, a);
  }
  glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
}

void App::pushScreen(std::unique_ptr<Screen> s) {
  if (!screens.empty()) uiScreenCovered(*this, screens.back().get());   // (its pad highlight, put back when it is on top again)
  Screen* raw = s.get(); raw->openedFrame = frame; screens.push_back(std::move(s)); raw->onOpen(*this);
}
void App::popScreen() { if (screens.empty()) return; screens.back()->onClose(*this); screens.pop_back(); if (!screens.empty()) uiScreenUncovered(*this, screens.back().get()); }
void App::setScreen(std::unique_ptr<Screen> s) { while (!screens.empty()) popScreen(); if (s) pushScreen(std::move(s)); }

bool App::openWorld(const fs::path& folder) {
  leaveWorld(false);
  auto lv = Level::open(folder, pool.get(), &events);
  if (!lv) { toast("That world couldn't be opened", "bad"); return false; }
  session = std::make_unique<GameSession>(*this, std::move(lv));
  setScreen(nullptr);
  return true;
}
bool App::createWorld(LevelInfo info) {
  leaveWorld(false);
  auto lv = Level::create(savesDir(), info, pool.get(), &events);
  if (!lv) return false;
  session = std::make_unique<GameSession>(*this, std::move(lv));
  setScreen(nullptr);
  return true;
}
bool App::joinServer(const std::string& address) { return netJoin(*this, address); }   // client/netplay.cpp
void App::leaveWorld(bool toTitle) {
  netBeforeLeave(*this);   // goodbye to the host / stop serving (client/netplay.cpp)
  // the open menus close first, while the world is still here (an open inventory hands its crafting grid back to the
  // player as it closes; closed after the world went, it wrote into a player that no longer existed and crashed)
  if (session) { setScreen(nullptr); session->save(); session.reset(); }
  if (toTitle) setScreen(makeTitleScreen());
}

void App::toast(const std::string& text, const std::string& kind) {
  events.emit("toast", json::array({text, kind}));
  DQ_LOG("toast: %s", text.c_str());
}

void App::takeScreenshot(const fs::path& path) {
  screenshotPending = true;
  if (!path.empty()) screenshotPath = path;
  else {
    char buf[64]; std::time_t t = std::time(nullptr); std::strftime(buf, sizeof buf, "%Y-%m-%d_%H.%M.%S", std::localtime(&t));
    screenshotPath = userSub("screenshots") / (std::string(buf) + ".png");
  }
}

void App::applySettings() {
  settings.save();
  SDL_SetHint(SDL_HINT_MOUSE_RELATIVE_MODE_WARP, settings.rawMouse ? "0" : "1");
  if (input.captured()) { input.setCapture(window, false); input.setCapture(window, true); }   // the hint is read when capture turns on
  if (gfx.vulkan) gfxVulkanSetVsync(settings.vsync != 0);
  else SDL_GL_SetSwapInterval(settings.vsync ? 1 : 0);
  if (audio) audio->setVolumes(settings);
  if (session) { session->worldRenderer.mopt.fancyLeaves = settings.fancyLeaves; session->worldRenderer.mopt.wavingPlants = settings.wavingPlants; session->worldRenderer.mopt.foliage = foliageLevelOf(settings.foliageDetail);
    if (session->worldRenderer.microVoxels != settings.microVoxels) { session->worldRenderer.microVoxels = settings.microVoxels; session->worldRenderer.reloadShaders(); }
    applyGrassSetting(settings);   // render/world_renderer.cpp: 3D grass on or off
    session->worldRenderer.remeshAll(); }
}

int App::run(int argc, char** argv) {
  g_app = this;
  g_runStart = nowSeconds();
  parseArgs(argc, argv);
  CoreOptions co; co.userDirOverride = args.userDir;
  if (!initCore(co)) {
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "DokuQuest", "The game's data folder is missing or damaged. Reinstall DokuQuest from the launcher.", nullptr);
    return 1;
  }
  registerPortalView();   // render/portal_view.cpp
  settings = Settings::load();
#ifdef __ANDROID__
  // Android has no launcher to suggest the first settings: a phone starts on Low (Options → Video raises it). The
  // renderers there: Vulkan, and Legacy, which is the phone's OpenGL ES (also what a phone without Vulkan 1.3 gets).
  // Modern (desktop OpenGL 4) doesn't exist on phones.
  if (settings.preset == "auto") { settings.applyPreset("low"); settings.autoJump = true; settings.save(); }   // (and auto-jump: walking up steps with the on-screen stick)
  if (settings.renderer == RendererKind::Modern) settings.renderer = RendererKind::Vulkan;
  { std::error_code ec;
    // given up on Vulkan in an older version: tried again once with this one (a start cut short was taken for a crash, and a
    // phone with good Vulkan drew with OpenGL ES ever after)
    if (settings.renderer == RendererKind::Legacy && !args.rendererSet && settings.extra.contains("vkFellBack") && settings.extra.value("vkFellBack", std::string()) != DQ_VERSION) {
      DQ_LOG("android: trying Vulkan again with this version (an older one had given up on it)");
      settings.renderer = RendererKind::Vulkan; settings.extra.erase("vkFellBack"); settings.save();
      fs::remove(vulkanMark(), ec);
    }
    if (settings.renderer == RendererKind::Vulkan && !args.rendererSet && fs::exists(vulkanMark(), ec)) {
      DQ_WARN("android: the last start on Vulkan didn't get through; drawing with OpenGL ES from now on");
      settings.renderer = RendererKind::Legacy; settings.extra["vkFellBack"] = DQ_VERSION; settings.save(); g_vulkanFellBack = true;
    }
    clearVulkanMark(); }
#endif
  profileLook(settings, 0);   // ui/profiles.cpp: undo a profile edit the last run left half done
  if (!settings.shaderPack.empty()) setShaderPack(settings.shaderPack);
  mods = std::make_unique<ModLoader>();
  mods->scan();
  mods->loadData();
  pool = std::make_unique<ThreadPool>(settings.workerThreads);
  applyGpuChoice(settings.gpu);   // render/gpu_select.cpp: before the GL context, so the driver uses that card
  registerTerrainLayers();     // render/terrain_fx.cpp: outline, cracks, tile animation, underwater fog
  if (!initWindow()) return 2;
  initImGui();
#ifdef __ANDROID__
  androidLoadingFrame(*this);   // (the tiles, icons and sounds take a while on a phone: not a black screen meanwhile)
#endif
  input.init(&settings);
  audio = std::make_unique<AudioEngine>();
  audio->init(settings);
  registerAudioLayers();
  setCharLook(settings.charLook);   // (before the icons are drawn: some items are drawn in the look)
  reloadTiles();
  registerEnvironmentLayers();   // distant terrain, clouds, weather, particles (render/env_layers.cpp)
  registerUi(*this);
  // start: straight into a world (launcher "Play world", smoke tests) or the title screen
  if (!args.world.empty()) { if (!openWorld(savesDir() / args.world)) setScreen(makeTitleScreen()); }
  else if (!args.server.empty()) { if (!joinServer(args.server)) setScreen(makeTitleScreen()); }
  else if (!args.createWorld.empty()) { LevelInfo li; li.name = args.createWorld; li.seedText = args.seed; if (!args.worldType.empty()) li.worldType = args.worldType; if (!args.rules.empty()) li.rules = args.rules; createWorld(li); }
  else setScreen(makeTitleScreen());
#ifdef __ANDROID__
  if (g_vulkanFellBack) toast("Vulkan stopped DokuQuest last time, so it draws with OpenGL ES now (Options \xE2\x86\x92 Video \xE2\x86\x92 Renderer)", "warn");
#endif
  frameLoop();
#ifdef __ANDROID__
  clearVulkanMark();   // (closed normally)
#endif
  leaveWorld(false);
  settings.save();
  pool.reset();
  audio.reset();
  screens.clear();   // screens own GL objects (shaders, textures): free them while the GL context still exists
  particles().releaseGl();   // the particle engine is a static, destroyed after main returns
  ImGui_ImplOpenGL3_Shutdown(); ImGui_ImplSDL2_Shutdown(); ImGui::DestroyContext();
  gfx.gone = true;   // (render/gl.h: statics destroyed after this don't call into the driver; the rope models were one)
  if (gfx.vulkan) gfxShutdownVulkan();
  else SDL_GL_DeleteContext(glctx);
  SDL_DestroyWindow(window); SDL_Quit();
  return 0;
}

void engineBridgeFrame(App& app, int port);   // client/engine_bridge.cpp

void App::frameLoop() {
  double last = nowSeconds();
  double focusAt = last;   // losing focus waits 250 ms, and the first moments of a run do not count
  while (!quit) {
    bench::frameBegin();
    double now = nowSeconds();
    dt = std::min(0.1, now - last); last = now;
    // a scripted playtest that asks for it ("fixedStep": true) gets 1/60 s of game time a frame, so its frame counts mean
    // the same on a fast machine as on a slow software-drawn one (a 120-frame dig was 0.4 s here and 12 s on the CI)
    if (args.smokeScript.is_object() && args.smokeScript.value("fixedStep", false)) dt = 1.0 / 60;
    time += dt;
    input.dt = dt;
    input.beginFrame();
    setCharLook(settings.charLook);   // the body characters are built in (assets/char_lowpoly.h)
    if (itemIcons().builtLook() >= 0 && itemIcons().builtLook() != charLook()) itemIcons().switchLook(tiles);   // (tools, weapons and armour are drawn in it too: only those drawn again)
    itemIcons().update();   // (a look's icons drawn again a few a frame)
    testScriptFrame(*this);   // --smoke-script: scripted keys/pad/commands (client/test_script.cpp)
    if (args.bridge || settings.extra.value("engineBridge", false)) engineBridgeFrame(*this, args.bridge ? args.bridge : 25590);   // the launcher's Engine page, Strata
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
#ifdef __ANDROID__
      // the Back button / back gesture is Escape (SDL keeps it from closing the app: client/android_boot.cpp)
      if ((e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) && (e.key.keysym.sym == SDLK_AC_BACK || e.key.keysym.scancode == SDL_SCANCODE_AC_BACK)) {
        e.key.keysym.sym = SDLK_ESCAPE; e.key.keysym.scancode = SDL_SCANCODE_ESCAPE;
      }
      // Android may close a game it sent to the background without asking: the world is saved on the way out. The
      // sound stops too (its thread keeps running while the game waits; each frame back sets the mute again).
      if (e.type == SDL_APP_DIDENTERBACKGROUND) { if (session) session->save(); if (audio) audio->setMuted(true); if (gfx.vulkan) gfxVulkanSaveCache(); clearVulkanMark(); }
      // coming back, the window has a new surface: Vulkan draws to that one
      if (e.type == SDL_APP_DIDENTERFOREGROUND && gfx.vulkan) gfxVulkanSurfaceChanged();
      if (e.type == SDL_APP_TERMINATING) quit = true;
#endif
      if (!input.touchOwns(e)) ImGui_ImplSDL2_ProcessEvent(&e);   // (a finger playing with the on-screen controls isn't the menus' pointer)
      input.handle(e);
      if (e.type == SDL_QUIT) quit = true;
      if (e.type == SDL_WINDOWEVENT && (e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED)) {
        SDL_GetWindowSize(window, &width, &height);
        Uint32 fl = SDL_GetWindowFlags(window);
        if (!settings.fullscreen && (fl & (SDL_WINDOW_FULLSCREEN | SDL_WINDOW_FULLSCREEN_DESKTOP)) == 0) { settings.windowW = width; settings.windowH = height; }
      }
    }
    // In the background (another window in front) a controller only works the pause menu (which losing the focus
    // opens), never the world. Its first press there asks for the window back and does nothing else, so a pad used in
    // some other program doesn't click through our menu; the presses after it work the menu, whether or not the
    // system gave the focus back.
    {
      const bool fg = window && (SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS) != 0;
      bool paused = false;
      for (auto& s : screens) if (s->id() == std::string("pause")) paused = true;
      if (fg || !paused) bgPadAwake = false;
      input.background = !fg;
      input.backgroundPads = paused && bgPadAwake;
      input.endFrame();
      if (!fg && paused && input.backgroundPress && !bgPadAwake) { bgPadAwake = true; SDL_RaiseWindow(window); DQ_LOG("controller used in the background: asking for the window back"); }
    }
    // mouse capture: in-world with no menu open
    bool wantCapture = session && (!topScreen() || !topScreen()->wantsMouse());
    if (session && session->split()) {   // the mouse belongs to the first person: their own menu frees it, or a shared one
      auto& mine = session->locals[0].screens;
      wantCapture = !(topScreen() && topScreen()->wantsMouse()) && !(!mine.empty() && mine.back()->wantsMouse());
    }
    if (wantCapture != input.captured()) input.setCapture(window, wantCapture);
    bench::mark(bench::Input); bench::inputSampled();

    if (gfx.vulkan) { gfxVulkanNewFrame(); bench::mark(bench::Wait); }
    ImGui_ImplOpenGL3_NewFrame(); ImGui_ImplSDL2_NewFrame(); uiBeginFrame(*this); ImGui::NewFrame();
    ImGui::PushFont(fontUi);
    if (Screen* s = topScreen()) { s->update(*this, dt); }
    if (session) session->update(dt);
    netAfterFrame(*this);   // a joined world whose host went away is left (client/netplay.cpp)
    int dw, dh; SDL_GL_GetDrawableSize(window, &dw, &dh);
    glViewport(0, 0, dw, dh);
    bench::mark(bench::Update);
    glClearColor(0.05f, 0.04f, 0.035f, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    if (session && (!topScreen() || topScreen()->showsWorld())) { session->showReplicas(true); session->render(); if (session->split()) session->splitUi(); else if (!bookUiOn(*this)) session->drawHud(); session->showReplicas(false); }
    bench::mark(bench::Render);   // (the journal up before you: the HUD put away; guests drawn where they smoothly are)
    if (session && !session->split() && !topScreen() && input.touch.visible() && input.captured()) input.touch.draw(ImGui::GetForegroundDrawList(), (float)width, (float)height);   // a phone's on-screen controls (input/touch.h)
    // screens draw back to front (an overlay may sit over another menu)
    // (in the book too the system pointer is the one pointer: ui/book_ui.cpp carries it onto the pages)
    if (session && !session->split() && !bookUiOn(*this)) session->uiWantsText = false;   // (only the journal's pages set it: off with them)
    if (bookUiOn(*this)) { bookUiRender(*this); bookUiDrawScreenTip(); }   // first person: the menus on the pages of the journal in your hands (ui/book_ui.h)
    else {
      for (size_t i = 0; i < screens.size(); i++) if (i + 1 == screens.size() || screens[i + 1]->showsWorld()) screens[i]->draw(*this);
      uiAfterScreens(*this);   // the menu tab strip (ui/ui_main.cpp)
      if (bookUiStationOn(*this)) { bookUiRender(*this, true); bookUiDrawScreenTip(); bookUiDebugQuad(ImGui::GetForegroundDrawList()); }   // at a station: your bag in the journal in your off hand
    }
    ui::oskGame(*this);      // the on-screen keyboard while a controller player edits a text box (ui/osk.cpp)
    ui::drawPadHints(*this);   // the controller's button hints along the bottom of a menu (ui/theme.cpp)
    if (session && session->split()) {
      // split screen: a shared menu (pause...) answers to everybody; otherwise each person's Back / Pause closes their own menu, or pauses
      if (session->joinedFrame + 1 < frame) {   // (the joiner's own Start press is still an edge in their new input frame the frame after they joined)
        if (Screen* s = topScreen()) {
          if (input.pressed(Act::Pause) || input.pressed(Act::MenuBack)) { if (!s->onBack(*this) && s->id() != std::string("title")) popScreen(); }
        } else {
          bool pause = false;
          for (int i = 0; i < (int)session->locals.size() && !pause; i++) {
            session->enterLocal(i);
            if (Screen* s = topScreen()) { if (input.pressed(Act::Pause) || input.pressed(Act::MenuBack)) { if (!s->onBack(*this)) popScreen(); } }
            else if (input.pressed(Act::Pause)) pause = true;
            session->leaveLocal();
          }
          if (pause) pushScreen(makePauseScreen());
        }
      }
    } else if (input.pressed(Act::Pause) || input.pressed(Act::MenuBack)) {
      if (Screen* s = topScreen()) { if (!s->onBack(*this) && s->id() != std::string("title")) popScreen(); }
      else if (session && input.pressed(Act::Pause)) pushScreen(makePauseScreen());
    }
    // pause and mute when the window is not in front, written for this engine.
    // After the Escape handler, so the menu this opens is not closed on the same press.
    // A shared world still runs (GameSession only pauses a world that is not on the network).
    bool focused = window && (SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS) != 0;
    if (focused) focusAt = now;
    else if (args.smokeFrames == 0 && (args.smokeScript.is_null() || args.scriptFocusPause) && settings.pauseOnLostFocus && session && !topScreen() && now > focusAt + 0.25)
      pushScreen(makePauseScreen());
    if (audio) audio->setMuted(settings.muteOnLostFocus && !focused);
    ImGui::PopFont();
    ImGui::Render();
#ifdef __ANDROID__
    // a text field is being typed in: the on-screen keyboard (desktop SDL always takes text, Android only on request)
    // (any typing counts: the menus' fields, chat, the journal's pages and a villager's talk, which draw in their own
    //  interface, and a book being written in; a keyboard sent away with Back while still typing comes back at the
    //  next tap on the screen)
    {
      static bool kb = false;
      const bool want = ImGui::GetIO().WantTextInput || input.textActive || (session && session->uiWantsText);
      const bool tapped = ImGui::GetIO().MouseClicked[0];
      if (want != kb || (want && tapped && !SDL_IsScreenKeyboardShown(window))) {
        kb = want;
        if (want) { SDL_StartTextInput(); DQ_LOG("android: keyboard up"); } else { SDL_StopTextInput(); DQ_LOG("android: keyboard down"); }
      }
    }
#endif
    if (!gfx.vulkan) {
      // the menus and HUD always reach the screen: whatever the world's passes left bound (an off-screen picture, a cut-down
      // viewport, scissor) is put back first. A phone's OpenGL ES driver had a joined world draw black, its menus too: what was
      // left is written to latest.log (the first 20 times) so the step that failed can be found.
      GLint fb = 0; glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fb);
      const GLenum err = glGetError();
      static int told = 0;
      if ((fb != 0 || err != GL_NO_ERROR) && told < 20) { told++; DQ_WARN("gl: after the world: picture %d still bound, error 0x%x (put right before the menus)", (int)fb, (unsigned)err); }
      glBindFramebuffer(GL_FRAMEBUFFER, 0);
      glViewport(0, 0, dw, dh); glDisable(GL_SCISSOR_TEST);
      glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    }
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    if (screenshotPending) {
      std::vector<u8> px((size_t)dw * dh * 4);
      glReadPixels(0, 0, dw, dh, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
      std::vector<u8> flip(px.size());
      for (int y = 0; y < dh; y++) std::memcpy(&flip[(size_t)y * dw * 4], &px[(size_t)(dh - 1 - y) * dw * 4], (size_t)dw * 4);
      for (size_t i = 3; i < flip.size(); i += 4) flip[i] = 255;
      if (savePng(screenshotPath, dw, dh, flip.data())) DQ_LOG("screenshot saved: %s", screenshotPath.string().c_str());
      screenshotPending = false;
    }
    bench::mark(bench::Ui);
    if (gfx.vulkan) { gfxVulkanPresent(window); bench::mark(bench::Swap); gfxVulkanWaitFrame(); bench::mark(bench::Sync); }   // (the wait for the GPU before the next input is read)
    else {
      SDL_GL_SwapWindow(window);
      bench::mark(bench::Swap);
      // Frames waiting on the GPU: the newest (lowLatency, the default) or two, waited for here, before the next frame
      // reads the input. Where the driver throttles at the swap this is already done; where it doesn't (an offscreen
      // surface, vsync off) the CPU ran ahead until the driver's queue filled and then a frame stood still for ~450 ms
      // (HD 520). It was three: built-in graphics then drew in bursts (frames of 1, 8, 1 and 16 ms in turn, the fps
      // number jumping about) and the picture was ~3 frames behind the mouse.
      // DQ_FRAMES_AHEAD=1..3 overrides it (benchmarks: tools/bench).
      static const int envAhead = std::getenv("DQ_FRAMES_AHEAD") ? std::clamp(std::atoi(std::getenv("DQ_FRAMES_AHEAD")), 1, 3) : 0;
      const int ahead = envAhead ? envAhead : settings.extra.value("lowLatency", true) ? 1 : 2;
      static GLsync fence[4] = {nullptr, nullptr, nullptr, nullptr}; static u64 fn = 0;
      if (fence[fn % 4]) glDeleteSync(fence[fn % 4]);   // (left by a deeper queue before the setting changed)
      fence[fn % 4] = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0); glFlush();
      if (fn >= (u64)ahead) {
        GLsync& old = fence[(fn - ahead) % 4];
        if (old) { glClientWaitSync(old, GL_SYNC_FLUSH_COMMANDS_BIT, 100000000ull); glDeleteSync(old); old = nullptr; }
      }
      fn++;
      bench::mark(bench::Sync);
    }
    frame++;
    if (frame == 1) DQ_LOG("first frame drawn, %.1f s after the game started", nowSeconds() - g_runStart);
#ifdef __ANDROID__
    if (frame == 90) clearVulkanMark();   // (Vulkan has drawn: this start got through. It was 1800 frames, over a minute on a phone
                                          //  after its long load, and closing the game or updating it in that time left the mark:
                                          //  the next start wrongly gave up on Vulkan for good)
#endif
    // DQ_FRAME_STATS=1: average and worst frame time every 120 frames, to compare renderers
    static const bool frameStats = std::getenv("DQ_FRAME_STATS") != nullptr;
    if (frameStats) {
      static double winStart = nowSeconds(), worst = 0, prev = nowSeconds();
      const double t = nowSeconds(); worst = std::max(worst, t - prev); prev = t;
      if (frame % 120 == 0) {
        const double avg = (t - winStart) / 120.0;
        DQ_LOG("frame stats: %.2f ms avg (%.0f fps), worst %.2f ms", avg * 1000, 1.0 / avg, worst * 1000);
        winStart = t; worst = 0;
      }
    }
    if (audio) audio->update(dt);
    // smoke test: run N frames, screenshot, quit
    if (args.smokeFrames > 0) {
      if ((int)frame == args.smokeFrames - 1 && !args.smokeShot.empty()) takeScreenshot(args.smokeShot);
      if ((int)frame >= args.smokeFrames) quit = true;
    }
    // the frame limiter: frames start on an even beat (each deadline one frame after the last, not after this frame's
    // end), waited out here, before the next frame reads the input. SDL_Delay alone rounds down to whole milliseconds
    // (144 fps ran at ~160 with frames of 6 and 7 ms mixed), so the last stretch is a short spin.
    if (settings.fpsLimit > 0 && !settings.vsync) {
      const double target = 1.0 / settings.fpsLimit;
      static double deadline = 0;
      deadline = (deadline <= 0 || now - deadline > target) ? now + target : deadline + target;   // (fell behind: a new beat)
      for (double left = deadline - nowSeconds(); left > 0; left = deadline - nowSeconds()) {
        if (left > 0.002) SDL_Delay((Uint32)((left - 0.0015) * 1000));
        else std::this_thread::yield();
      }
    }
    bench::mark(bench::Sleep);
    bench::frameEnd(!gfx.vulkan);
  }
}

} // namespace dq
