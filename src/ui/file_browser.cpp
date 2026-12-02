// ui/file_browser.cpp — the game's own file chooser (see file_browser.h).
#include "ui/file_browser.h"
#include "ui/ui.h"
#include "ui/theme.h"
#include "ui/char_preview.h"
#include "assets/char_creator.h"
#include "assets/skin.h"
#include "assets/tileset.h"
#include "render/gl.h"
#include "client/app.h"
#include <imgui.h>
#include <algorithm>

namespace dq {
using namespace ui;

namespace {
std::string lower(std::string s) { for (auto& c : s) c = (char)tolower((unsigned char)c); return s; }
bool isDir(const fs::path& p) { std::error_code ec; return !p.empty() && fs::is_directory(p, ec); }
fs::path homeDir() {
#ifdef _WIN32
  const char* h = getenv("USERPROFILE");
#else
  const char* h = getenv("HOME");
#endif
  return h && *h ? fs::path(h) : fs::path();
}

struct Place { std::string name; fs::path path; };
// where to start looking: your skins, home and its usual folders, drives plugged in, the whole computer
std::vector<Place> listPlaces() {
  std::vector<Place> v;
  auto add = [&](const std::string& n, const fs::path& p) { if (isDir(p)) v.push_back({n, p}); };
  const fs::path home = homeDir();
  add("Skins folder", skinsDir());
  if (!home.empty()) {
    add("Home", home);
    for (const char* d : {"Downloads", "Pictures", "Desktop", "Documents"}) add(d, home / d);
  }
#ifdef _WIN32
  for (char c = 'C'; c <= 'Z'; c++) { const std::string r = std::string(1, c) + ":\\"; add(std::string(1, c) + ":", r); }
#else
  if (const char* u = getenv("USER"); u && *u) {   // (drives plugged in)
    std::error_code ec;
    for (const fs::path base : {fs::path("/run/media") / u, fs::path("/media") / u})
      if (isDir(base)) for (auto& e : fs::directory_iterator(base, ec)) if (e.is_directory(ec)) add(e.path().filename().string(), e.path());
  }
  add("Computer", "/");
#endif
  return v;
}

void folderIcon(ImDrawList* dl, ImVec2 p, float s, ImU32 c) {
  dl->AddRectFilled(p + ImVec2(s * 0.04f, s * 0.16f), p + ImVec2(s * 0.46f, s * 0.34f), c, s * 0.06f);   // (its tab)
  dl->AddRectFilled(p + ImVec2(0, s * 0.27f), p + ImVec2(s, s * 0.86f), c, s * 0.08f);
  dl->AddLine(p + ImVec2(s * 0.06f, s * 0.38f), p + ImVec2(s * 0.94f, s * 0.38f), IM_COL32(255, 255, 255, 70), std::max(1.f, s * 0.05f));
}
void pictureIcon(ImDrawList* dl, ImVec2 p, float s, ImU32 c) {
  const float w = std::max(1.f, s * 0.08f);
  dl->AddRect(p + ImVec2(s * 0.08f, s * 0.14f), p + ImVec2(s * 0.92f, s * 0.86f), c, s * 0.06f, 0, w);
  dl->AddTriangleFilled(p + ImVec2(s * 0.16f, s * 0.8f), p + ImVec2(s * 0.42f, s * 0.42f), p + ImVec2(s * 0.62f, s * 0.8f), c);
  dl->AddTriangleFilled(p + ImVec2(s * 0.46f, s * 0.8f), p + ImVec2(s * 0.66f, s * 0.54f), p + ImVec2(s * 0.84f, s * 0.8f), withAlpha(c, 0.7f));
  dl->AddCircleFilled(p + ImVec2(s * 0.7f, s * 0.32f), s * 0.08f, c);
}

class FileBrowserScreen : public Screen {
public:
  FileBrowserScreen(const std::string& title, const std::string& ext, const std::string& start, FilePreview pv, std::function<void(const std::string&)> done)
      : title_(title), ext_(lower(ext)), start_(start), preview_(pv), done_(std::move(done)) {}
  ~FileBrowserScreen() override { clearTex(); finish(""); }
  const char* id() const override { return "filebrowser"; }
  bool wantsMouse() const override { return true; }
  void onOpen(App& a) override {
    places_ = listPlaces();
    fs::path d = start_;
    if (!isDir(d)) d = a.settings.extra.value("fileBrowserDir", std::string());   // (where you last chose from)
    if (!isDir(d)) for (const char* n : {"Downloads", "Pictures"}) if (isDir(homeDir() / n)) { d = homeDir() / n; break; }
    if (!isDir(d)) d = homeDir();
    if (!isDir(d)) d = skinsDir();
    go(d);
  }
  void onClose(App&) override { finish(""); }   // (B, Esc or Cancel: nothing chosen)
  // (playtests, shots: "dir:<folder>" opens that folder)
  bool showView(App&, const std::string& v, int) override {
    if (v.rfind("dir:", 0) != 0 || !isDir(v.substr(4))) return false;
    go(v.substr(4));
    return true;
  }

  void draw(App& a) override {
    if (a.topScreen() != this) return;
    const float z = Z();
    ImGuiIO& io = ImGui::GetIO();
    t_ += io.DeltaTime;
    if (!drag_) yaw_ += io.DeltaTime * 0.35f;
    yaw_ += (padAxis(ImGuiKey_GamepadRStickRight) - padAxis(ImGuiKey_GamepadRStickLeft)) * io.DeltaTime * 2.6f;
    // the pad's and keyboard's own keys: up a folder, the places one by one
    if (ImGui::IsKeyPressed(ImGuiKey_GamepadFaceUp, false) || (!io.WantTextInput && ImGui::IsKeyPressed(ImGuiKey_Backspace, false))) up();
    if (ImGui::IsKeyPressed(ImGuiKey_GamepadL1, false)) stepPlace(-1);
    if (ImGui::IsKeyPressed(ImGuiKey_GamepadR1, false)) stepPlace(1);
    if (a.input.usingPad()) { padHint(3, -1, "Up a folder"); padHint(4, 5, "Places"); }
    const bool glass = onGlass();
    const ImU32 txt = glass ? GLASS_TEXT : col::text, dim = glass ? GLASS_DIM : col::muted;

    Panel pn;
    pn.begin("##filebrowser", title_.c_str(), 1000, "Cancel", 640);
    const bool bk = pn.inBook();
    pn.splitPages();
    pn.beginBody();
    const float gx = bk ? 0 : 16 * z, top = ImGui::GetCursorScreenPos().y;
    // (the flat panel's body grows to what's in it, up to the panel's height: the list takes what's left of that)
    const float bodyH = std::min(640 * z, (float)a.height - 32 * z) - 56 * z - 16 * z;
    const float listW = bk ? pn.width - 4 * z : std::floor((pn.width - 48 * z) * 0.56f);
    ImGui::SetCursorPos(ImVec2(gx, ImGui::GetCursorPosY() + (bk ? 2 * z : 10 * z)));
    ImGui::BeginGroup();
    // ---- the places ----
    const float rowMax = ImGui::GetCursorScreenPos().x + listW;
    for (size_t i = 0; i < places_.size(); i++) {
      const std::string l = places_[i].name + "##place" + std::to_string(i);
      if (i) flowLine(buttonWidth(l.c_str(), true), rowMax);
      if (button(l.c_str(), placeAt() == (int)i ? BTN_PRIMARY : BTN_NORMAL, true)) next_ = places_[i].path;
    }
    // ---- where you are: up a folder, the folder's path ----
    const bool atRoot = !dir_.has_parent_path() || dir_.parent_path() == dir_;
    if (focusNow_ && entries_.empty() && navOn(a)) { ImGui::SetKeyboardFocusHere(); ImGui::SetNavCursorVisible(true); focusNow_ = false; }
    if (button("Up a folder##fbup", BTN_NORMAL, true, 0, atRoot)) up();
    ImGui::SameLine();
    ImGui::AlignTextToFramePadding();
    const float pathRoom = rowMax - ImGui::GetCursorScreenPos().x - 2 * z;
    label(F_MID, dim, ellipsizeFront(F_MID, dir_.string(), pathRoom).c_str());
    // ---- the folder: its folders, then its files of the kind wanted ----
    const float noteH = textSize(F_MID, "Ag").y + 6 * z;
    float listH = bk ? ImGui::GetContentRegionAvail().y - noteH - 4 * z : top + bodyH - ImGui::GetCursorScreenPos().y - noteH;
    listH = std::max(listH, 90 * z);
    const ImVec2 l0 = ImGui::GetCursorScreenPos();
    ImDrawList* odl = ImGui::GetWindowDrawList();
    if (glass) glassPanel(odl, l0, l0 + ImVec2(listW, listH), 6 * z);
    else { odl->AddRectFilled(l0, l0 + ImVec2(listW, listH), col::slot, 4 * z); odl->AddRect(l0, l0 + ImVec2(listW, listH), col::line, 4 * z, 0, 2 * z); }
    ImGui::BeginChild("##fblist", ImVec2(listW, listH), ImGuiChildFlags_NavFlattened, ImGuiWindowFlags_NoBackground);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float rowH = std::round(28 * z), pad = 6 * z, rowW = listW - 2 * pad - (ImGui::GetScrollMaxY() > 0 ? ImGui::GetStyle().ScrollbarSize : 0);
    ImGui::SetCursorPos(ImVec2(pad, pad));
    int hot = -1;
    for (size_t i = 0; i < entries_.size(); i++) {
      const Entry& e = entries_[i];
      ImGui::SetCursorPosX(pad);
      if (focusNow_ && (focusName_.empty() ? i == 0 : e.name == focusName_) && navOn(a)) { ImGui::SetKeyboardFocusHere(); ImGui::SetNavCursorVisible(true); focusNow_ = false; }
      const ImVec2 p = ImGui::GetCursorScreenPos(), sz(rowW, rowH);
      const bool hit = ImGui::InvisibleButton((e.name + "##fb" + std::to_string(i)).c_str(), sz, ImGuiButtonFlags_EnableNav);
      const bool hov = ImGui::IsItemHovered(), foc = ImGui::IsItemFocused() && navVisible();
      if (hov || foc) hot = (int)i;
      const bool lit = foc || (!navVisible() && e.path == picked_);
      if (glass) glassKey(dl, p, p + sz, lit, hov || foc, 4 * z);
      else { if (hov || foc) dl->AddRectFilled(p, p + sz, IM_COL32(255, 255, 255, 22)); if (lit) dl->AddRect(p, p + sz, IM_COL32(200, 200, 200, 255), 0, 0, std::max(1.f, z)); }
      const float is = rowH - 8 * z;
      if (e.dir) folderIcon(dl, p + ImVec2(6 * z, 4 * z), is, IM_COL32(255, 204, 96, 235));
      else pictureIcon(dl, p + ImVec2(6 * z, 4 * z), is, glass ? GLASS_CYAN : IM_COL32(150, 210, 255, 255));
      const float tx = 14 * z + is;
      text(dl, F_BODY, ImVec2(p.x + tx, std::round(p.y + (rowH - textSize(F_BODY, "Ag").y) * 0.5f)), e.dir ? txt : (lit ? txt : withAlpha(txt, 0.92f)),
           ellipsize(F_BODY, e.name + (e.dir ? "/" : ""), sz.x - tx - 6 * z).c_str());
      if (hit) { if (e.dir) next_ = e.path; else choose_ = e.path; }
    }
    if (entries_.empty()) { ImGui::SetCursorPosX(pad + 4 * z); label(F_MID, dim, err_.empty() ? ("No folders or ." + ext_ + " files here.").c_str() : err_.c_str(), rowW); }
    ImGui::Dummy(ImVec2(1, pad));
    ImGui::EndChild();
    {   // (what's left out)
      std::string note = hidden_ ? std::to_string(hidden_) + " other file" + (hidden_ == 1 ? "" : "s") + " here (only ." + ext_ + " files are shown)" : "Only ." + ext_ + " files are shown";
      if (more_) note = "The first " + std::to_string(entries_.size()) + " shown";
      label(F_MID, dim, ellipsize(F_MID, note, listW).c_str());
    }
    ImGui::EndGroup();
    // the file under the highlight (or the mouse) is the one shown; it stays shown while the highlight goes to Choose
    if (hot >= 0) { if (!entries_[hot].dir) { picked_ = entries_[hot].path; load(picked_); } else picked_.clear(); }

    // ---- the preview ----
    if (bk) pn.nextPage();
    else { ImGui::SameLine(0, 16 * z); }
    ImGui::BeginGroup();
    const float pw = bk ? pn.width - 4 * z : pn.width - listW - 48 * z;
    const float ph = bk ? std::max(140 * z, ImGui::GetContentRegionAvail().y - 120 * z) : std::max(160 * z, bodyH - 130 * z);
    const ImVec2 v0 = ImGui::GetCursorScreenPos(), v1 = v0 + ImVec2(pw, ph);
    ImDrawList* pdl = ImGui::GetWindowDrawList();
    if (glass) glassPanel(pdl, v0, v1, 6 * z);
    else { pdl->AddRectFilledMultiColor(v0, v1, col::rgb(0x0a0806), col::rgb(0x0a0806), col::rgb(0x2c241c), col::rgb(0x2c241c)); bevel(pdl, v0, v1, col::slLo, col::slHi, 2 * z); }
    const bool showing = !picked_.empty() && picked_ == shown_;
    if (showing && spec_) {   // a skin: worn by a character, turning (drag or the right stick to turn it)
      CharPreviewOpts o; o.yaw = yaw_; o.elev = 0.12f; o.dist = 62; o.time = t_; o.target = 15.5f;
      CharPose ps; ps.time = t_; o.pose = &ps;
      const GLuint tex = view_.render(*spec_, (int)(pw * io.DisplayFramebufferScale.x), (int)(ph * io.DisplayFramebufferScale.y), o);
      if (tex) pdl->AddImage((ImTextureID)(intptr_t)tex, v0, v1, ImVec2(0, 1), ImVec2(1, 0));
      ImGui::SetCursorScreenPos(v0);
      ImGui::InvisibleButton("##fbturn", ImVec2(pw, ph));
      if (ImGui::IsItemActivated()) { drag_ = true; dragX_ = io.MousePos.x; dragYaw_ = yaw_; }
      if (drag_ && ImGui::IsItemActive()) yaw_ = dragYaw_ + (io.MousePos.x - dragX_) * 0.012f / z;
      if (!ImGui::IsItemActive()) drag_ = false;
    } else if (showing && tex_) {   // a picture: as it is, as big as fits (its texels square)
      const float k = std::min((pw - 24 * z) / texW_, (ph - 24 * z) / texH_);
      const ImVec2 s(texW_ * k, texH_ * k), c = (v0 + v1) * 0.5f;
      pdl->AddRectFilled(c - s * 0.5f, c + s * 0.5f, IM_COL32(20, 20, 24, 200));
      pdl->AddImage((ImTextureID)(intptr_t)tex_, c - s * 0.5f, c + s * 0.5f);
      ImGui::Dummy(ImVec2(pw, ph));
    } else {
      const char* w = hot >= 0 && entries_[hot].dir ? "A folder: open it to see what's in it." : "Move the highlight onto a file to see it here.";
      textCentered(pdl, F_MID, (v0 + v1) * 0.5f, dim, w);
      ImGui::Dummy(ImVec2(pw, ph));
    }
    ImGui::SetCursorScreenPos(ImVec2(v0.x, v1.y + 8 * z));
    if (showing) {
      label(F_BODY, txt, ellipsize(F_BODY, picked_.filename().string(), pw).c_str());
      label(F_MID, okFile() ? dim : col::gold, info_.c_str(), pw);
    } else ImGui::Dummy(ImVec2(1, textSize(F_BODY, "Ag").y + textSize(F_MID, "Ag").y + 8 * z));
    if (!msg_.empty()) label(F_MID, col::gold, msg_.c_str(), pw);
    if (button("Choose##fbchoose", BTN_PRIMARY, false, std::min(pw, 220 * z), !(showing && okFile()))) choose_ = picked_;
    ImGui::EndGroup();
    pn.endBody();
    pn.end();

    if (!next_.empty()) { fs::path n = next_; next_.clear(); go(n); }
    if (!choose_.empty()) {
      fs::path c = choose_; choose_.clear();
      load(c);
      if (okFile()) {
        a.settings.extra["fileBrowserDir"] = c.parent_path().string();
        finish(c.string());
        a.popScreen();
        return;
      }
      msg_ = preview_ == FilePreview::Skin ? "That picture isn't a skin: a skin is 64\xC3\x97" "64 or 64\xC3\x97" "32 (or a multiple)." : "That file can't be read as a picture.";
    }
    if (pn.closed) a.popScreen();
  }

private:
  struct Entry { std::string name; fs::path path; bool dir = false; };
  std::string title_, ext_, start_;
  FilePreview preview_;
  std::function<void(const std::string&)> done_;
  bool finished_ = false;
  std::vector<Place> places_;
  fs::path dir_, next_, choose_, picked_, shown_;
  std::vector<Entry> entries_;
  int hidden_ = 0; bool more_ = false; std::string err_, msg_, focusName_;
  bool focusNow_ = false;
  // the preview
  std::shared_ptr<const CharacterSpec> spec_;
  CharPreview view_;
  GLuint tex_ = 0; int texW_ = 0, texH_ = 0;
  bool readable_ = false, skin_ = false; std::string info_;
  float yaw_ = PI + 0.45f, t_ = 0, dragX_ = 0, dragYaw_ = 0; bool drag_ = false;

  bool navOn(App& a) const { return navVisible() || a.input.usingPad(); }
  bool okFile() const { return readable_ && (preview_ != FilePreview::Skin || skin_); }
  void finish(const std::string& path) { if (finished_) return; finished_ = true; if (done_) done_(path); }
  void clearTex() { if (tex_ && glDeleteTextures) glDeleteTextures(1, &tex_); tex_ = 0; }
  int placeAt() const { for (size_t i = 0; i < places_.size(); i++) if (places_[i].path == dir_) return (int)i; return -1; }
  void stepPlace(int d) {
    if (places_.empty()) return;
    const int at = placeAt(), n = (int)places_.size();
    next_ = places_[at < 0 ? (d > 0 ? 0 : n - 1) : (at + d + n) % n].path;
  }
  void up() {
    if (!dir_.has_parent_path() || dir_.parent_path() == dir_) return;
    const std::string from = dir_.filename().string();
    go(dir_.parent_path());
    focusName_ = from;   // (the highlight on the folder you came out of)
  }
  void go(const fs::path& d) {
    std::error_code ec;
    fs::path c = fs::weakly_canonical(d, ec);
    if (ec || c.empty()) c = d;
    dir_ = c; entries_.clear(); hidden_ = 0; more_ = false; err_.clear(); msg_.clear(); picked_.clear();
    fs::directory_iterator it(dir_, fs::directory_options::skip_permission_denied, ec), end;
    if (ec) err_ = "This folder can't be read.";
    for (; !ec && it != end; it.increment(ec)) {
      const std::string n = it->path().filename().string();
      if (n.empty() || n[0] == '.') continue;   // (hidden files and folders)
      std::error_code e2;
      if (it->is_directory(e2)) entries_.push_back({n, it->path(), true});
      else if (lower(it->path().extension().string()) == "." + ext_) entries_.push_back({n, it->path(), false});
      else hidden_++;
      if (entries_.size() >= 4000) { more_ = true; break; }
    }
    std::sort(entries_.begin(), entries_.end(), [](const Entry& a, const Entry& b) { return a.dir != b.dir ? a.dir : lower(a.name) < lower(b.name); });
    focusName_.clear(); focusNow_ = true;
  }
  // what the file is: a picture (its size), a skin worn by a character
  void load(const fs::path& p) {
    if (p == shown_) return;
    shown_ = p; spec_.reset(); clearTex(); readable_ = skin_ = false; info_.clear(); msg_.clear();
    std::error_code ec;
    const auto bytes = fs::file_size(p, ec);
    int w = 0, h = 0; std::vector<u8> rgba;
    if (ec || bytes > (64u << 20) || !loadPng(p, w, h, rgba) || w <= 0 || h <= 0) { info_ = "This file can't be read as a picture."; return; }
    readable_ = true;
    const std::string dims = std::to_string(w) + "\xC3\x97" + std::to_string(h);
    if (preview_ == FilePreview::Skin) {
      SkinImage s; std::string err;
      if (normalizeSkin(rgba.data(), w, h, s, &err)) {
        skin_ = true;
        spec_ = resolveCharacter(fs::absolute(p, ec).string());
        info_ = "A " + dims + " skin" + (s.legacy ? " (an old one: its left arm and leg are copied from the right)" : "") + ", " + (s.slim ? "slim arms." : "classic arms.");
        return;
      }
      info_ = "A " + dims + " picture, not a skin: a skin is 64\xC3\x97" "64 or 64\xC3\x97" "32.";
    } else info_ = "A " + dims + " picture.";
    if ((long long)w * h <= 4096LL * 4096LL) { tex_ = makeTexture2D(w, h, rgba.data(), true, false, false); texW_ = w; texH_ = h; }
  }
};
} // namespace

std::unique_ptr<Screen> makeFileBrowserScreen(const std::string& title, const std::string& ext, const std::string& startDir, FilePreview preview,
                                              std::function<void(const std::string& path)> done) {
  return std::make_unique<FileBrowserScreen>(title, ext, startDir, preview, std::move(done));
}

} // namespace dq
