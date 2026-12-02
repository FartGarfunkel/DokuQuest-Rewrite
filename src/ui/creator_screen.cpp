// ui/creator_screen.cpp — the character creator (docs/research/CHARACTER_CREATOR_NOTES.md 5.3): a base body that always
// wears underwear, then the face, the hair, the peoples' extras and the clothes it starts in, previewed on the low-poly
// body as it turns, in seven tabs: Start, Body, Face, Hair, Extras, Clothes, Done. Controller first: LB / RB the tabs
// (the highlight starts on each tab's first row), the D-pad up and down the rows and left and right through a row's
// choices, X a random pick for the row, Y the whole tab, LT / RT and the right stick turn and tilt the model, L3 shows the
// body in its underwear, R3 the camera back, View (Back) undoes; B steps back to the first tab, then leaves (Start, the
// pause button, leaves too). The mouse clicks a row's arrows or swatches, drags to turn and wheels to zoom; the
// keyboard's arrows walk the rows, [ and ] the tabs, R a random row, U the underwear. A colour of your own by the pad: A on a
// row of colours opens three bars under it (hue, strength, brightness): up / down pick a bar, left / right change it, A or B
// closes them (the mouse keeps its picker at the row's end). B on the unsaved-changes question is "Keep editing". The camera follows the tab (the
// whole body, or the head for Face and Hair, hats off so the hair shows).
// Saves a version 2 character file (userDir()/characters/<name>.json; assets/char_creator.h) you can wear
// (Settings::skin = "creator:<name>"), the clothes handed out as items the first time you play.
#include "ui/book.h"
#include "ui/char_screens.h"
#include "ui/char_preview.h"
#include "ui/file_pick.h"
#include "ui/layout_flow.h"
#include "assets/cape_tex.h"
#include "assets/garment_paint.h"
#include "assets/look_parts.h"
#include "core/registry.h"
#include "common/noise.h"
#include "client/app.h"
#include "client/session.h"
#include <imgui.h>
#include <imgui_stdlib.h>
#include <imgui_internal.h>

namespace dq {

void wearSkin(App& a, const std::string& ref) {
  a.settings.skin = ref;
  a.settings.save();
  invalidateCharacter(ref);
  if (a.session && a.session->player) { a.session->player->skin = ref; giveCreationClothes(*a.session->player); }
}

namespace {
ImVec4 hexCol(const std::string& h) {
  if (h.size() < 7) return ImVec4(0.5f, 0.5f, 0.5f, 1);
  unsigned v = (unsigned)std::strtoul(h.c_str() + 1, nullptr, 16);
  return ImVec4(((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f, 1);
}
ImU32 hexU32(const std::string& h) { return ImGui::ColorConvertFloat4ToU32(hexCol(h)); }
std::string colHex(const float* c) { return strFormat("#%02x%02x%02x", clampv((int)std::lround(c[0] * 255), 0, 255), clampv((int)std::lround(c[1] * 255), 0, 255), clampv((int)std::lround(c[2] * 255), 0, 255)); }
std::string labelOf(const CCList& l, const std::string& v) { for (auto& p : l) if (p.first == v) return p.second; return v; }

enum Tab { T_START, T_BODY, T_FACE, T_HAIR, T_EXTRAS, T_CLOTHES, T_DONE, T_COUNT };
const char* TAB_NAMES[T_COUNT] = {"Start", "Body", "Face", "Hair", "Extras", "Clothes", "Done"};

class CreatorScreen : public Screen {
public:
  explicit CreatorScreen(const std::string& character) : startChar(character) {}
  const char* id() const override { return "creator"; }
  bool wantsMouse() const override { return true; }

  void onOpen(App& a) override {
    std::string ref = a.settings.skin;
    std::string want = !startChar.empty() ? startChar : startsWith(ref, "creator:") ? ref.substr(8) : "";
    SkinImage s;
    if (!want.empty() && loadCharacter(want, look, s)) {
      name = want; status = "Editing " + want;
      if (look.version < 2) { ccClothesFromOutfit(look); status = "Editing " + want + ": its outfit is now clothes it wears (and can take off)"; }
    } else {
      look = ccNewLook(std::nullopt);
      name = a.settings.playerName.empty() ? "character" : sanitizeName(a.settings.playerName);
      status = "A new character: change anything, then Done";
    }
    own = resolveCharacter(startsWith(ref, "creator:") ? "" : ref)->skin;   // your own skin, for "wear it under"
    watchDroppedFiles();
    apply(false);
    dirty = false;
  }

  void update(App& a, double dt) override {
    std::string path;
    if (picker.take(path)) { if (!path.empty()) importOwn(path); else if (!picker.error().empty()) status = picker.error(); }
    if (takeDroppedFile(path, "png")) importOwn(path);
    wornCape.clear(); wornCapeName.clear();
    if (a.session && a.session->player && !gearHidden(*a.session->player, 5)) {
      std::string k = wornItem(*a.session->player, "cape");
      if (const ItemDef* d = k.empty() ? nullptr : reg().item(k)) { wornCape = d->str("cape").empty() ? k : d->str("cape"); wornCapeName = d->name; }
    }
    if (wornCape.empty()) { std::string pc = ::dq::wornCapeName(a.settings); if (!pc.empty()) { wornCape = customCapeKey(pc); wornCapeName = "painted " + pc; } }
    t += (float)dt;
    // the camera follows the tab: the whole body, or close on the head for the face and the hair (turning a little either
    // side of the face there, so the face is what's seen)
    const bool head = tab == T_FACE || tab == T_HAIR || (tab == T_EXTRAS && headRows);
    if (spin && !dragging) {
      if (head && tab != T_EXTRAS) { const float want = PI + 0.55f * std::sin(t * 0.5f); yaw += (want - (yaw - TAU * std::round((yaw - want) / TAU))) * std::min(1.f, (float)dt * 3); }
      else yaw += (float)dt * 0.45f;
    }
    const float wantDist = (head ? 46.f : 70.f) * zoom, wantTarget = head ? 27.f : 16.f;
    const float k = 1 - std::exp(-(float)dt * 7);
    camDist += (wantDist - camDist) * k; camTarget += (wantTarget - camTarget) * k;
  }

  bool onBack(App& a) override {
    (void)a;
    if (!padCol.empty()) { refocus = padCol; padCol.clear(); ui::playClick(); return true; }   // (the pad's colour bars: closed, the highlight back on their row)
    if (confirmLeave) { confirmLeave = false; closeAsk = true; return true; }   // (the question: keep editing)
    if (tab != T_START && !ImGui::GetIO().WantTextInput) { setTab(T_START); return true; }   // (B walks back to the first tab, then leaves)
    if (dirty) { confirmLeave = true; return true; }
    return false;
  }

  void draw(App& a) override {
    ImGuiIO& io = ImGui::GetIO();
    ImVec2 WS = flow::windowSize((float)a.width, (float)a.height, 1180, 760, 10);
    float W = WS.x, H = WS.y;
    ImVec2 bpos, bsz; float pageW = 0, gutter = 0;
    const bool bk = ui::bookSpreadWindow(bpos, bsz, pageW, gutter);
    bool inR = false;
    auto endWin = [&]() { if (inR) ImGui::EndChild(); inR = false; ImGui::End(); };
    if (bk) { W = bsz.x; H = bsz.y; }
    else {
      ImGui::SetNextWindowPos(ImVec2(a.width * 0.5f, a.height * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
      ImGui::SetNextWindowSize(ImVec2(W, H), ImGuiCond_Always);
    }
    if (bk) ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin("Character creator##cc", nullptr, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | (bk ? ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoBackground : 0));
    if (bk) ImGui::PopStyleVar();
    shortcuts(a);
    if (bk) ImGui::BeginChild("L##cc", ImVec2(pageW, H), ImGuiChildFlags_NavFlattened, ImGuiWindowFlags_NoBackground);
    tabBar(bk ? pageW : W);
    float left = bk ? pageW : W * 0.5f;
    ImGuiStyle& sty = ImGui::GetStyle();
    const float botH = ImGui::GetTextLineHeightWithSpacing() * 2 + (ImGui::GetFrameHeight() + sty.ItemSpacing.y) * (bk ? 2 : 1) + sty.WindowPadding.y;
    float bodyH = std::max(140.f, ImGui::GetContentRegionAvail().y - (bk ? ImGui::GetTextLineHeightWithSpacing() : botH));
    ImGui::BeginGroup();
    ImGui::BeginChild("opts##cc", ImVec2(left, bodyH), ImGuiChildFlags_Borders | ImGuiChildFlags_NavFlattened);
    rollTab = rollTabNext; rollTabNext = false;
    rows(a);
    if (rollTab) { status = std::string("A new ") + TAB_NAMES[tab] + " tab"; }
    rollTab = false;
    ImGui::EndChild();
    ImGui::TextDisabled("LB/RB tabs  X/Y random  L3 underwear");
    ImGui::EndGroup();
    if (bk) {
      ImGui::EndChild(); ImGui::SameLine(0, gutter);
      ImGui::BeginChild("R##cc", ImVec2(pageW, H), ImGuiChildFlags_NavFlattened, ImGuiWindowFlags_NoBackground); inR = true;
      bodyH = std::max(140.f, ImGui::GetContentRegionAvail().y - botH);
    } else { ImGui::SameLine(); bodyH += ImGui::GetTextLineHeightWithSpacing(); }
    // ---- the model ----
    ImGui::BeginChild("view##cc", ImVec2(0, bodyH), ImGuiChildFlags_Borders | ImGuiChildFlags_NavFlattened, ImGuiWindowFlags_NoScrollbar);
    ImVec2 avail = ImGui::GetContentRegionAvail();
    const float ph = std::max(40.f, avail.y - ImGui::GetTextLineHeightWithSpacing());
    CharPreviewOpts o; o.yaw = yaw; o.elev = elev; o.dist = camDist; o.time = t; o.target = camTarget;
    CharWear wear;
    if (tryOn == 1) { static const char* IR[4] = {"iron_helmet", "iron_chestplate", "iron_leggings", "iron_boots"}; for (int i = 0; i < 4; i++) wear.armor[i] = IR[i]; }
    if (tryOn == 2) { static const char* LE[4] = {"", "leather_chestplate", "leather_leggings", "leather_boots"}; for (int i = 0; i < 4; i++) wear.armor[i] = LE[i]; }
    if (tryOn == 3) { static const char* SU[4] = {"patchwork_helmet", "patchwork_chestplate", "patchwork_leggings", "patchwork_boots"}; for (int i = 0; i < 4; i++) wear.armor[i] = SU[i]; }
    wear.cape = look.cape != "none" ? look.cape : wornCape;
    CharPose ps; ps.time = t; ps.capeA = walk ? 0.6f : 0.12f; ps.capeSway = std::sin(t * 2.3f) * 0.03f;
    if (walk) { ps.walk = t * 4.3f * 1.6f * 1.4f; ps.walkAmt = 1; }
    o.wear = &wear; o.pose = &ps;
    ImVec2 at = ImGui::GetCursorScreenPos();
    const bool hatsOff = tab == T_FACE || tab == T_HAIR;   // (the face and the hair are seen without a hat over them)
    GLuint tex = preview.render(showUnder ? *baseSpec : hatsOff ? *bareSpec : *spec, (int)(avail.x * io.DisplayFramebufferScale.x), (int)(ph * io.DisplayFramebufferScale.y), o);
    previewImage(tex, avail.x, ph);
    ImGui::SetCursorScreenPos(at);
    ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);
    ImGui::InvisibleButton("turn##cc", ImVec2(avail.x, ph));
    ImGui::PopItemFlag();
    dragging = ImGui::IsItemActive();
    if (dragging) { yaw += io.MouseDelta.x * 0.012f; elev = clampv(elev + io.MouseDelta.y * 0.01f, -1.3f, 1.3f); }
    if (ImGui::IsItemHovered() && io.MouseWheel != 0) zoom = clampv(zoom * (io.MouseWheel < 0 ? 1.1f : 1 / 1.1f), 0.5f, 1.8f);
    ImGui::TextDisabled("%s%s", showUnder ? "In underwear (L3)  " : "", tryOn == 3 ? "Wearing the space suit" : tryOn ? "Trying on armour" : "Drag to turn, wheel to zoom");
    ImGui::EndChild();
    // ---- the foot: what happened, then save and leave ----
    ImGui::TextDisabled("%s", status.c_str());
    flow::Row bot;
    if (bot.button("Save & wear", 140)) save(a, true);
    if (bot.button("Save", 90)) save(a, false);
    ImGui::BeginDisabled(undo.empty());
    if (bot.button("Undo", 80)) doUndo();
    ImGui::EndDisabled(); ImGui::BeginDisabled(redo.empty());
    if (bot.button("Redo", 80)) doRedo();
    ImGui::EndDisabled();
    if (bot.button("Back", 90)) { if (dirty) confirmLeave = true; else { endWin(); a.popScreen(); return; } }
    if (leaveFor) { auto sc = std::move(leaveFor); leaveFor = nullptr; endWin(); a.pushScreen(std::move(sc)); return; }
    if (confirmLeave) ImGui::OpenPopup("Unsaved changes##cc");
    if (ImGui::BeginPopupModal("Unsaved changes##cc", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
      if (closeAsk) { closeAsk = false; ImGui::CloseCurrentPopup(); }   // (B: keep editing)
      ImGui::Text("Save this character before leaving?");
      bool close = false;
      if (ImGui::Button("Save & close")) { save(a, false); close = true; }
      ImGui::SameLine(); if (ImGui::Button("Discard")) close = true;
      ImGui::SameLine(); if (ImGui::Button("Keep editing")) { confirmLeave = false; ImGui::CloseCurrentPopup(); }
      if (close) { confirmLeave = false; ImGui::CloseCurrentPopup(); ImGui::EndPopup(); endWin(); a.popScreen(); return; }
      ImGui::EndPopup();
    }
    endWin();
  }

private:
  std::string startChar, name, status;
  CharLook look;
  SkinImage skin, base, own;
  std::shared_ptr<CharacterSpec> spec = std::make_shared<CharacterSpec>(), baseSpec = std::make_shared<CharacterSpec>(), bareSpec = std::make_shared<CharacterSpec>();
  std::vector<CharLook> undo, redo;
  CharPreview preview;
  float yaw = PI + 0.45f, elev = 0.12f, t = 0, zoom = 1, camDist = 70, camTarget = 16;
  bool spin = true, walk = false, dragging = false, dirty = false, confirmLeave = false, showUnder = false, headRows = false;
  int tab = T_START, tryOn = 0, startLook = 0, loadPick = 0;
  bool rollTab = false, rollTabNext = false;
  std::unique_ptr<Screen> leaveFor;
  FilePicker picker;
  std::string wornCape, wornCapeName;

  bool focusFirst = false;   // the next row drawn takes the pad's highlight (a new tab: its first row)
  bool closeAsk = false;     // B on the unsaved-changes question: close it (keep editing)
  std::string padCol; int padBar = 0; float padHSV[3] = {0, 0, 0.5f};   // the pad's colour bars: under which row, which bar, the colour
  std::string refocus;   // a row to take the pad's highlight back (ImGui's own B lets go of it)
  void setTab(int t) { if (t != tab) { focusFirst = true; padCol.clear(); } tab = t; }
  // ---- what changes do
  void push() { undo.push_back(look); if (undo.size() > 100) undo.erase(undo.begin()); redo.clear(); }
  void doUndo() { if (undo.empty()) return; redo.push_back(look); look = undo.back(); undo.pop_back(); apply(); }
  void doRedo() { if (redo.empty()) return; undo.push_back(look); look = redo.back(); redo.pop_back(); apply(); }
  void importOwn(const std::string& path) {
    SkinImage s; std::string err;
    if (!loadSkinFile(path, s, &err)) { status = err.empty() ? "That file is not a skin" : err; return; }
    push();
    own = s; look.model3d = true; look.own = true;
    apply();
    status = "Imported " + fs::path(path).filename().string() + ": your own skin is the body now";
  }
  void apply(bool mark = true) {
    look.version = 2;
    if (look.own && look.model3d) { CharLook K = look; K.accSet.clear(); ccPaintOverOwn(K, own, base); base.slim = own.slim; }
    else ccPaintBase(look, base);
    skin = base;
    dressSkin(skin, look.clothes);
    auto mk = [&](const SkinImage& s) {
      auto sp = std::make_shared<CharacterSpec>();
      sp->skin = s; sp->body = look.shape; sp->cape = look.cape == "none" ? "" : look.cape;
      sp->hash = s.hash() ^ (look.shape.hash() * 31) ^ std::hash<std::string>()(sp->cape);
      return sp;
    };
    spec = mk(skin); baseSpec = mk(base);
    SkinImage bare = base;
    auto noHat = look.clothes; noHat[CL_HEAD] = Garment(); noHat[CL_FACE] = Garment();
    dressSkin(bare, noHat);
    bareSpec = mk(bare);
    if (mark) dirty = true;
  }
  void save(App& a, bool wear) {
    name = sanitizeName(name);
    if (saveCharacter(name, look, skin, look.own ? &own : nullptr)) {
      dirty = false;
      status = "Saved " + name;
      if (wear) { wearSkin(a, "creator:" + name); status = "You are now " + name; }
    } else status = "Could not save";
  }
  void shortcuts(App& a) {
    (void)a;
    ImGuiIO& io = ImGui::GetIO();
    const bool typing = io.WantTextInput;
    auto pressed = [](ImGuiKey k) { return ImGui::IsKeyPressed(k, false); };
    if (pressed(ImGuiKey_GamepadL1) || (!typing && pressed(ImGuiKey_LeftBracket))) { setTab((tab + T_COUNT - 1) % T_COUNT); ui::playClick(); }
    if (pressed(ImGuiKey_GamepadR1) || (!typing && pressed(ImGuiKey_RightBracket))) { setTab((tab + 1) % T_COUNT); ui::playClick(); }
    if (pressed(ImGuiKey_GamepadFaceUp) || (!typing && pressed(ImGuiKey_Y) && io.KeyShift)) rollTabNext = true;
    if (pressed(ImGuiKey_GamepadL3) || (!typing && pressed(ImGuiKey_U))) { showUnder = !showUnder; ui::playClick(); }
    if (pressed(ImGuiKey_GamepadR3)) { yaw = PI + 0.45f; elev = 0.12f; zoom = 1; }
    if (pressed(ImGuiKey_GamepadBack) || (io.KeyCtrl && pressed(ImGuiKey_Z))) doUndo();
    if (io.KeyCtrl && pressed(ImGuiKey_Y)) doRedo();
    // the triggers turn the model, the right stick turns and tilts it
    const float dt = io.DeltaTime;
    const float turn = padAxis(ImGuiKey_GamepadR2) - padAxis(ImGuiKey_GamepadL2) + padAxis(ImGuiKey_GamepadRStickRight) - padAxis(ImGuiKey_GamepadRStickLeft);
    if (std::fabs(turn) > 0.05f) { yaw += turn * dt * 2.6f; spin = false; }
    elev = clampv(elev + (padAxis(ImGuiKey_GamepadRStickDown) - padAxis(ImGuiKey_GamepadRStickUp)) * dt * 1.8f, -1.3f, 1.3f);
  }
  void tabBar(float w) {
    (void)w;
    ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);   // (the pad changes tabs with LB / RB: down from here goes straight to the rows)
    ImGui::TextDisabled("LB"); ImGui::SameLine();
    for (int i = 0; i < T_COUNT; i++) {
      const bool on = i == tab;
      if (on) ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
      if (ImGui::Button(TAB_NAMES[i])) { setTab(i); ui::playClick(); }
      if (on) ImGui::PopStyleColor();
      ImGui::SameLine();
    }
    ImGui::TextDisabled("RB");
    ImGui::PopItemFlag();
    ImGui::Separator();
  }

  // ---- rows: one focusable line each; left / right (the pad, the arrow keys, or the arrows' clicks) change it
  struct RowAt { bool focused = false, hovered = false; int step = 0; ImVec2 a, b; bool clicked = false; ImGuiID id = 0; };
  RowAt rowFrame(const char* id, float lines = 1) {
    RowAt r;
    ImGui::PushID(id);
    const float h = ImGui::GetFrameHeight() * (lines > 1 ? lines : 1.1f);
    const float w = ImGui::GetContentRegionAvail().x;
    r.a = ImGui::GetCursorScreenPos(); r.b = ImVec2(r.a.x + w, r.a.y + h);
    if (focusFirst) { focusFirst = false; ImGui::SetKeyboardFocusHere(); ImGui::SetScrollHereY(0); }
    else if (!refocus.empty() && refocus == id) { refocus.clear(); ImGui::SetKeyboardFocusHere(); ImGui::SetNavCursorVisible(true); }
    r.clicked = ImGui::Selectable((std::string("##") + id).c_str(), false, ImGuiSelectableFlags_AllowOverlap, ImVec2(w, h));   // (its name: the pad's tests find it)
    r.focused = ImGui::IsItemFocused(); r.hovered = ImGui::IsItemHovered();
    const ImGuiID iid = ImGui::GetItemID();
    r.id = iid;
    ImGui::PopID();
    if (r.focused && ui::navVisible()) {
      for (ImGuiKey k : {ImGuiKey_GamepadDpadLeft, ImGuiKey_GamepadDpadRight, ImGuiKey_GamepadLStickLeft, ImGuiKey_GamepadLStickRight, ImGuiKey_LeftArrow, ImGuiKey_RightArrow, ImGuiKey_GamepadFaceLeft})
        ImGui::SetKeyOwner(k, iid);
      r.step = app().input.navStep().x;
    }
    return r;
  }
  bool rollRow(const RowAt& r) { return rollTab || (r.focused && (ImGui::IsKeyPressed(ImGuiKey_GamepadFaceLeft, false) || (ImGui::IsKeyPressed(ImGuiKey_R, false) && !ImGui::GetIO().WantTextInput))); }
  void label(const RowAt& r, const char* text) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float fh = ImGui::GetFontSize();
    dl->AddText(ImVec2(r.a.x + 6, r.a.y + (std::min(r.b.y - r.a.y, ImGui::GetFrameHeight() * 1.1f) - fh) * 0.5f), ImGui::GetColorU32(ImGuiCol_Text), text);
  }
  // "< value >" in the right part of the row; returns -1 / +1 for a click on an arrow
  int arrows(const RowAt& r, const std::string& value) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float x0 = r.a.x + (r.b.x - r.a.x) * 0.42f, x1 = r.b.x - 6, cy = (r.a.y + r.b.y) * 0.5f, fh = ImGui::GetFontSize();
    const ImU32 tc = ImGui::GetColorU32(ImGuiCol_Text), dim = ImGui::GetColorU32(r.focused || r.hovered ? ImGuiCol_Text : ImGuiCol_TextDisabled);
    dl->AddText(ImVec2(x0, cy - fh * 0.5f), dim, "<");
    dl->AddText(ImVec2(x1 - ImGui::CalcTextSize(">").x, cy - fh * 0.5f), dim, ">");
    const ImVec2 ts = ImGui::CalcTextSize(value.c_str());
    dl->AddText(ImVec2((x0 + x1) * 0.5f - ts.x * 0.5f, cy - fh * 0.5f), tc, value.c_str());
    if (r.hovered && ImGui::IsMouseClicked(0)) {
      const float mx = ImGui::GetIO().MousePos.x;
      if (mx >= x0 - 4 && mx < x0 + fh * 1.5f) return -1;
      if (mx > x1 - fh * 1.5f && mx <= x1 + 4) return 1;
    }
    return 0;
  }
  // a list's row: its choices in order, round and round
  void choice(const char* lab, const CCList& list, std::string& v, std::function<void()> after = nullptr) {
    if (list.empty()) return;
    RowAt r = rowFrame(lab);
    label(r, lab);
    int idx = 0; for (size_t i = 0; i < list.size(); i++) if (list[i].first == v) idx = (int)i;
    int d = r.step + arrows(r, labelOf(list, v) + strFormat("  %d/%d", idx + 1, (int)list.size()));
    if (rollRow(r)) { if (!rollTab) push(); v = list[(size_t)(hash32((int)(t * 1000), idx, (int)list.size(), 3) % list.size())].first; if (after) after(); apply(); return; }
    if (d) { push(); v = list[(size_t)floormod(idx + d, (int)list.size())].first; if (after) after(); apply(); }
  }
  // a row of colours: left / right step through them, a click picks one; the last one a colour of your own (the mouse)
  void swatches(const char* lab, const std::vector<std::string>& pal, std::string& v, const char* noneLabel = nullptr, std::function<void()> after = nullptr) {
    const float sz = std::round(16 * ui::Z());
    const float w = ImGui::GetContentRegionAvail().x * 0.58f - 30 * ui::Z();
    const int perLine = std::max(4, (int)(w / (sz + 3)));
    const int n = (int)pal.size() + (noneLabel ? 1 : 0);
    const int lines = (n + perLine - 1) / perLine;
    RowAt r = rowFrame(lab, std::max(1.1f, lines * (sz + 3) / ImGui::GetFrameHeight() + 0.3f));
    label(r, lab);
    std::vector<std::string> all;
    if (noneLabel) all.push_back("");
    all.insert(all.end(), pal.begin(), pal.end());
    int idx = -1; for (size_t i = 0; i < all.size(); i++) if (toLower(all[i]) == toLower(v)) idx = (int)i;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float x0 = r.a.x + (r.b.x - r.a.x) * 0.42f;
    int clicked = -1;
    for (int i = 0; i < n; i++) {
      const ImVec2 p0(x0 + (i % perLine) * (sz + 3), r.a.y + 3 + (i / perLine) * (sz + 3)), p1(p0.x + sz, p0.y + sz);
      if (all[(size_t)i].empty()) { dl->AddRect(p0, p1, ImGui::GetColorU32(ImGuiCol_TextDisabled)); dl->AddLine(p0, p1, ImGui::GetColorU32(ImGuiCol_TextDisabled)); }
      else dl->AddRectFilled(p0, p1, hexU32(all[(size_t)i]));
      if (i == idx) dl->AddRect(ImVec2(p0.x - 2, p0.y - 2), ImVec2(p1.x + 2, p1.y + 2), IM_COL32(255, 255, 255, 255), 0, 0, 2);
      if (r.hovered && ImGui::IsMouseClicked(0) && ImGui::IsMouseHoveringRect(p0, p1)) clicked = i;
    }
    if (idx < 0 && !v.empty()) {   // a colour of its own: shown at the end
      const ImVec2 p0(x0 + (n % perLine) * (sz + 3), r.a.y + 3 + (n / perLine) * (sz + 3));
      if (n % perLine || n / perLine < lines) dl->AddRectFilled(p0, ImVec2(p0.x + sz, p0.y + sz), hexU32(v));
    }
    // the mouse's own colour: a small picker at the row's end (not a stop for the pad)
    ImGui::SetCursorScreenPos(ImVec2(r.b.x - sz - 6, r.a.y + 3));
    ImGui::PushID(lab);
    ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);
    ImVec4 c = hexCol(v.empty() ? "#808080" : v); float f3[3] = {c.x, c.y, c.z};
    if (ImGui::ColorEdit3("##own", f3, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel)) {
      if (!colourEditing) { push(); colourEditing = true; }
      v = colHex(f3); if (after) after(); apply();
    }
    if (ImGui::IsItemDeactivatedAfterEdit()) colourEditing = false;
    ImGui::PopItemFlag();
    ImGui::PopID();
    ImGui::SetCursorScreenPos(ImVec2(r.a.x, r.b.y + ImGui::GetStyle().ItemSpacing.y));
    ImGui::Dummy(ImVec2(0, 0));
    if (noneLabel && idx == 0 && r.hovered) ui::setTooltip("%s", noneLabel);
    if (r.clicked && r.focused && app().input.usingPad()) {   // (A on the row: the pad's colour bars, or closed again)
      if (padCol == lab) padCol.clear();
      else {
        padCol = lab; padBar = 0;
        const ImVec4 c0 = hexCol(v.empty() ? "#808080" : v);
        ImGui::ColorConvertRGBtoHSV(c0.x, c0.y, c0.z, padHSV[0], padHSV[1], padHSV[2]);
        push();
      }
      ui::playClick();
    }
    if (padCol == lab && !r.focused && !ImGui::IsKeyDown(ImGuiKey_GamepadFaceRight) && !ImGui::IsKeyDown(ImGuiKey_Escape)) padCol.clear();   // (the highlight went elsewhere: closed; B's own letting go is the screen's to answer)
    if (padCol == lab) { padColourBars(r, v, after); return; }
    int pick = clicked;
    if (r.step) pick = floormod((idx < 0 ? 0 : idx) + r.step, n);
    if (rollRow(r)) { if (!rollTab) push(); v = all[(size_t)(hash32((int)(t * 1000), n, idx, 7) % (u32)n)]; if (after) after(); apply(); return; }
    if (pick >= 0 && pick != idx) { push(); v = all[(size_t)pick]; if (after) after(); apply(); }
  }
  bool colourEditing = false;
  // the pad's colour bars under a row of colours: hue, strength, brightness; up / down a bar (the keys kept from the
  // highlight so it stays on the row), left / right change it (the row's own step), held for a run
  void padColourBars(const RowAt& r, std::string& v, const std::function<void()>& after) {
    for (ImGuiKey k : {ImGuiKey_GamepadDpadUp, ImGuiKey_GamepadDpadDown, ImGuiKey_GamepadLStickUp, ImGuiKey_GamepadLStickDown, ImGuiKey_UpArrow, ImGuiKey_DownArrow})
      ImGui::SetKeyOwner(k, r.id);
    const int dy = app().input.navStep().y;
    if (dy) { padBar = clampv(padBar + (dy > 0 ? 1 : -1), 0, 2); ui::playClick(); }
    if (r.step) {
      float& c = padHSV[padBar];
      c = padBar == 0 ? std::fmod(c + r.step / 36.f + 1.f, 1.f) : clampv(c + r.step * 0.05f, 0.f, 1.f);
      float rgb[3]; ImGui::ColorConvertHSVtoRGB(padHSV[0], padHSV[1], padHSV[2], rgb[0], rgb[1], rgb[2]);
      v = colHex(rgb); if (after) after(); apply();
    }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float z = ui::Z(), bh = std::round(ImGui::GetFrameHeight() * 0.7f), gap = std::round(5 * z), fh = ImGui::GetFontSize();
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const float x0 = r.a.x + (r.b.x - r.a.x) * 0.42f, x1 = r.b.x - 6 * z;
    static const char* const NAMES[3] = {"Hue", "Strength", "Brightness"};
    const ImU32 txt = ImGui::GetColorU32(ImGuiCol_Text), dim = ImGui::GetColorU32(ImGuiCol_TextDisabled);
    for (int b = 0; b < 3; b++) {
      const float y0 = at.y + b * (bh + gap), y1 = y0 + bh;
      dl->AddText(ImVec2(r.a.x + 14 * z, (y0 + y1) * 0.5f - fh * 0.5f), b == padBar ? txt : dim, NAMES[b]);
      auto colAt = [&](float t) {
        float h = padHSV[0], s = padHSV[1], vv = padHSV[2];
        (b == 0 ? h : b == 1 ? s : vv) = t;
        if (b == 0) { s = std::max(s, 0.6f); vv = std::max(vv, 0.6f); }   // (the hue bar shown bright enough to read)
        float c[3]; ImGui::ColorConvertHSVtoRGB(h, s, vv, c[0], c[1], c[2]);
        return ImGui::ColorConvertFloat4ToU32(ImVec4(c[0], c[1], c[2], 1));
      };
      const int seg = b == 0 ? 12 : 4;
      for (int i = 0; i < seg; i++) {
        const float t0 = (float)i / seg, t1 = (float)(i + 1) / seg;
        const ImU32 c0 = colAt(t0), c1 = colAt(t1);
        dl->AddRectFilledMultiColor(ImVec2(x0 + (x1 - x0) * t0, y0), ImVec2(x0 + (x1 - x0) * t1, y1), c0, c1, c1, c0);
      }
      dl->AddRect(ImVec2(x0, y0), ImVec2(x1, y1), b == padBar ? IM_COL32(170, 238, 255, 255) : IM_COL32(90, 180, 240, 150), 2 * z, 0, b == padBar ? 2 * z : z);
      const float mx = x0 + (x1 - x0) * padHSV[b];
      dl->AddRectFilled(ImVec2(mx - 1.5f * z, y0 - 2 * z), ImVec2(mx + 1.5f * z, y1 + 2 * z), IM_COL32(255, 255, 255, 255));
      dl->AddRect(ImVec2(mx - 2.5f * z, y0 - 3 * z), ImVec2(mx + 2.5f * z, y1 + 3 * z), IM_COL32(0, 14, 34, 220), 0, 0, z);
    }
    const float hy = at.y + 3 * (bh + gap);
    dl->AddText(ImVec2(r.a.x + 14 * z, hy), dim, "Up / down: a bar \xC2\xB7 left / right: change it \xC2\xB7 A or B: done");
    ImGui::Dummy(ImVec2(0, 3 * (bh + gap) + fh + gap));
  }
  // a slider in steps: left / right a step, a click or a drag along the bar
  void slider(const char* lab, float& v, float lo, float hi, int steps = 10) {
    RowAt r = rowFrame(lab);
    label(r, lab);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float x0 = r.a.x + (r.b.x - r.a.x) * 0.42f, x1 = r.b.x - 50 * ui::Z(), cy = (r.a.y + r.b.y) * 0.5f;
    dl->AddRectFilled(ImVec2(x0, cy - 2), ImVec2(x1, cy + 2), ImGui::GetColorU32(ImGuiCol_FrameBg));
    const float u = (v - lo) / (hi - lo);
    dl->AddRectFilled(ImVec2(x0, cy - 2), ImVec2(x0 + (x1 - x0) * u, cy + 2), ImGui::GetColorU32(ImGuiCol_SliderGrabActive));
    for (int i = 0; i <= steps; i++) { const float x = x0 + (x1 - x0) * i / steps; dl->AddLine(ImVec2(x, cy + 4), ImVec2(x, cy + 6), ImGui::GetColorU32(ImGuiCol_TextDisabled)); }
    dl->AddCircleFilled(ImVec2(x0 + (x1 - x0) * u, cy), 6 * ui::Z(), ImGui::GetColorU32(r.focused || r.hovered ? ImGuiCol_Text : ImGuiCol_SliderGrab));
    const std::string txt = strFormat("%+d%%", (int)std::lround((v - 1) * 100));
    dl->AddText(ImVec2(x1 + 8, cy - ImGui::GetFontSize() * 0.5f), ImGui::GetColorU32(ImGuiCol_Text), txt.c_str());
    const float step = (hi - lo) / steps;
    float nv = v;
    if (r.step) nv = clampv(std::round((v - lo) / step + r.step) * step + lo, lo, hi);
    if (r.hovered && ImGui::IsMouseDown(0) && ImGui::GetIO().MousePos.x >= x0 - 6 && ImGui::GetIO().MousePos.x <= x1 + 6) {
      nv = clampv(lo + (ImGui::GetIO().MousePos.x - x0) / (x1 - x0) * (hi - lo), lo, hi);
      nv = std::round((nv - lo) / step) * step + lo;
    }
    if (rollRow(r)) { if (!rollTab) push(); v = lo + step * (float)(hash32((int)(t * 1000), steps, 1, 9) % (u32)(steps + 1)); apply(); return; }
    if (std::fabs(nv - v) > 1e-5f) { if (!(r.hovered && ImGui::IsMouseDown(0) && !ImGui::IsMouseClicked(0))) push(); v = nv; apply(); }
  }
  void toggle(const char* lab, bool& v, const char* on = "Yes", const char* off = "No", bool isLook = true) {
    RowAt r = rowFrame(lab);
    label(r, lab);
    const int d = r.step + arrows(r, v ? on : off);
    if (isLook && rollRow(r)) { if (!rollTab) push(); v = hash32((int)(t * 1000), 1, 2, 11) % 2; apply(); return; }
    if (d || (r.clicked && !ui::navVisible() && ImGui::GetIO().MousePos.x < r.a.x + (r.b.x - r.a.x) * 0.42f) || (r.clicked && ui::navVisible())) {
      if (isLook) push();
      v = !v;
      if (isLook) apply();
    }
  }
  // a button row: A (or a click) does it
  bool action(const char* lab, const char* what) {
    RowAt r = rowFrame(lab);
    label(r, lab);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 ts = ImGui::CalcTextSize(what);
    dl->AddText(ImVec2(r.b.x - ts.x - 8, (r.a.y + r.b.y) * 0.5f - ImGui::GetFontSize() * 0.5f), ImGui::GetColorU32(r.focused || r.hovered ? ImGuiCol_Text : ImGuiCol_TextDisabled), what);
    return r.clicked;
  }
  void heading(const char* t2) { ImGui::Spacing(); ImGui::SeparatorText(t2); }
  void note(const char* t2) { ImGui::PushTextWrapPos(0); ImGui::TextDisabled("%s", t2); ImGui::PopTextWrapPos(); }

  // a clothing slot: its cut (or none), then its colours
  void garment(int slot, bool second = true) {
    Garment& g = look.clothes[(size_t)slot];
    CCList cuts = {{"", "None"}};
    for (const GarmentCut* c : garmentCutsFor(slot)) cuts.push_back({c->key, c->name});
    std::string cur = g.cut;
    choice(clothSlotName(slot), cuts, cur, nullptr);
    if (cur != g.cut) {   // (choice changed it: keep the colours when the cut changes, new ones from none)
      Garment ng = makeGarment(cur);
      if (!g.empty() && !ng.empty()) ng.cols = g.cols;
      g = ng; look.kit.clear(); apply();
    }
    if (g.empty()) return;
    const std::string id = std::string(clothSlotName(slot));
    swatches((id + " colour").c_str(), homespunPalette(), g.cols[0], nullptr, [&] { look.kit.clear(); });
    if (second) swatches((id + " trim").c_str(), homespunPalette(), g.cols[1], nullptr, [&] { look.kit.clear(); });
  }

  void rows(App& a) {
    CharLook& L = look;
    headRows = false;
    switch (tab) {
      case T_START: {
        ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted("Name"); ImGui::SameLine();
        ImGui::SetNextItemWidth(-1); ImGui::InputText("##name", &name);
        heading("Start from");
        {   // twelve starting looks for each people (the same twelve each time), or one at random
          RowAt r = rowFrame("Starting look");
          label(r, "Starting look");
          int d = r.step + arrows(r, startLook ? strFormat("%d of 12", startLook) : std::string("Your own"));
          if (d) {
            push();
            startLook = floormod(startLook - 1 + d, 12) + 1;
            const std::string sp = L.species, sx = L.sex; const auto shape = L.shape;
            look = ccNewLook((u32)(startLook * 7919 + std::hash<std::string>()(sp) % 1000), sx);
            ccSetSpecies(look, sp); (void)shape;
            apply();
            status = "Starting look " + std::to_string(startLook) + ": change anything you like";
          }
        }
        if (action("A whole new character", "A: random")) { push(); const std::string sp = L.species; look = ccNewLook(std::nullopt); ccSetSpecies(look, sp); startLook = 0; apply(); status = "Someone new"; }
        peopleRow();
        sexRow();
        heading("Your own skin");
        toggle("Wear your own skin", L.own, "Yes: under the 3D look", "No: the made body");
        if (action("Import a skin picture...", picker.busy() ? "Choosing..." : "A: choose")) picker.open("Your own skin under the character (64x32 or 64x64 PNG)", "png", "", FilePreview::Skin);
        toggle("Model", L.model3d, "3D character", "Classic flat skin");
        {
          auto list = listCharacters();
          heading("Saved characters");
          if (list.empty()) note("No saved characters yet.");
          else {
            loadPick = clampv(loadPick, 0, (int)list.size() - 1);
            RowAt r = rowFrame("Load");
            label(r, "Open a saved one");
            const int d = r.step + arrows(r, list[(size_t)loadPick]);
            if (d) loadPick = floormod(loadPick + d, (int)list.size());
            if (r.clicked && (ui::navVisible() || ImGui::GetIO().MousePos.x < r.a.x + (r.b.x - r.a.x) * 0.42f)) {
              SkinImage s; push();
              if (loadCharacter(list[(size_t)loadPick], look, s)) { name = list[(size_t)loadPick]; if (look.version < 2) ccClothesFromOutfit(look); apply(false); status = "Opened " + name; }
            }
          }
        }
        note("A made character starts in underwear; it is dressed in the clothes you pick under Clothes, and they are real things you wear (and can take off) when you play.");
        break;
      }
      case T_BODY:
        heading("Body");
        peopleRow();
        sexRow();
        {
          bool slim = L.body == "slim";
          toggle("Frame", slim, "Slender (slim arms)", "Broad (classic arms)");
          if (slim != (L.body == "slim")) { L.body = slim ? "slim" : "broad"; apply(); }
        }
        slider("Height", L.shape.height, 0.8f, 1.2f, 8);
        slider("Build", L.shape.build, 0.8f, 1.2f, 8);
        slider("Shoulders", L.shape.shoulders, 0.85f, 1.15f, 6);
        slider("Chest", L.shape.chest, 0.85f, 1.15f, 6);
        slider("Waist", L.shape.waist, 0.85f, 1.15f, 6);
        slider("Hips", L.shape.hips, 0.85f, 1.15f, 6);
        slider("Arms", L.shape.arms, 0.85f, 1.15f, 6);
        slider("Legs", L.shape.thighs, 0.85f, 1.15f, 6);
        slider("Leg length", L.shape.legs, 0.85f, 1.15f, 6);
        slider("Head size", L.shape.head, 0.9f, 1.2f, 6);
        choice("Head shape", ccList("headShape"), L.shape.headShape);
        heading("Skin");
        if (const People* P = lookPeople(L.species); P && !P->skins.empty()) swatches((std::string(P->name) + " tones").c_str(), P->skins, L.skin);
        swatches("Skin tone", ccPalette("skin2"), L.skin);
        swatches("Other tones", ccPalette("skinFantasy"), L.skin);
        choice("Skin pattern", ccList2("pattern"), L.pattern);
        if (L.pattern != "none") swatches("Pattern colour", ccPalette("hair2"), L.patternCol);
        break;
      case T_FACE:
        heading("Eyes");
        choice("Eyes", ccList2("eyes2"), L.eyes);
        swatches("Eye colour", ccPalette("eye2"), L.eyeCol);
        swatches("Other eye", ccPalette("eye2"), L.eyeCol2, "The same as the first");
        heading("Face");
        choice("Brows", ccList2("brows2"), L.brows);
        swatches("Brow colour", ccPalette("hair2"), L.browCol, "The hair's");
        choice("Nose", ccList2("nose"), L.noseShape);
        choice("Mouth", ccList2("mouth2"), L.mouth);
        swatches("Lips", ccPalette("lips"), L.lipCol, "Natural");
        choice("Cheeks", ccList2("cheeks"), L.cheeks);
        choice("Age", ccList2("age"), L.age);
        choice("Ears", partList(lookEars()), L.ears);
        heading("Marks");
        choice("Face marks", ccList2("marks2"), L.marks);
        if (L.marks == "paint" || L.marks == "stripes" || L.marks == "dots" || L.marks == "tear") swatches("Mark colour", ccPalette("mark"), L.markCol);
        break;
      case T_HAIR:
        heading("Hair");
        hairLengthRow();
        choice("Style", partList(lookHairStyles()), L.hair);
        swatches("Colour", ccPalette("hair2"), L.hairCol, nullptr, [&] { if (look.beardCol.empty() || look.beardCol == look.hairCol) look.beardCol = look.hairCol; });
        swatches("Tips", ccPalette("hair2"), L.hairTips, "None");
        heading("Face hair");
        choice("Beard", partList(lookBeards()), L.beard);
        if (L.beard != "none") swatches("Beard colour", ccPalette("hair2"), L.beardCol, "The hair's");
        break;
      case T_EXTRAS: {
        heading("Horns, beaks, muzzles and tails");
        headRows = true;
        choice("Muzzle or beak", partList(lookMuzzles()), L.muzzle);
        choice("Horns", ccList("horns"), L.horns);
        choice("Tail", partList(lookTails()), L.tailKind);
        swatches("Horn, beak and fin colour", ccPalette("horn2"), L.hornCol);
        toggle("Tusks", L.tusks);
        toggle("Big nose", L.nose);
        heading("On the back");
        choice("Cape", ccList("cape"), L.cape);
        if (L.cape == "none" && !wornCapeName.empty()) note(("Showing the cape you wear: your " + wornCapeName).c_str());
        toggle("Cloak", L.cloak);
        break;
      }
      case T_CLOTHES: {
        heading("Starting clothes");
        {
          CCList kits = {{"", "Pick each piece"}};
          for (auto& k : startKits()) kits.push_back({k.key, k.name});
          std::string k = L.kit;
          choice("Starting kit", kits, k);
          if (k != L.kit) { if (k.empty()) L.kit.clear(); else ccApplyKit(L, k); apply(); }
        }
        heading("Underwear (always worn)");
        choice("Underwear", underwearCuts(), L.underwear);
        swatches("Underwear colour", underwearPalette(), L.underCol);
        heading("Clothes");
        garment(CL_SHIRT); garment(CL_COAT); garment(CL_LEGS); garment(CL_FEET, false); garment(CL_HEAD); garment(CL_NECK, false);
        garment(CL_HANDS, false); garment(CL_WAIST); garment(CL_FACE, false); garment(CL_SOCKS, false);
        note("You start in these, homespun. Better clothes are made in the world, and they all go under your armour and the space suit.");
        break;
      }
      default: {   // Done: try things on, then save
        heading("Try on");
        {
          static const char* TRY[4] = {"Nothing over the clothes", "Iron armour", "Leather armour", "The space suit"};
          RowAt r = rowFrame("Try on");
          label(r, "Try on");
          const int d = r.step + arrows(r, TRY[tryOn]);
          if (d) tryOn = floormod(tryOn + d, 4);
        }
        toggle("Underwear only", showUnder, "Yes (L3)", "No", false);
        toggle("Walk", walk, "Walking", "Standing", false);
        toggle("Turn by itself", spin, "Turning", "Still", false);
        heading("Done");
        ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted("Name"); ImGui::SameLine();
        ImGui::SetNextItemWidth(-1); ImGui::InputText("##name2", &name);
        if (action("Save and wear it", "A")) save(a, true);
        if (action("Save it", "A")) save(a, false);
        if (action("Export a skin picture", "A")) {
          fs::path p = skinsDir() / (sanitizeName(name) + ".png");
          status = saveSkinPng(p, skin) ? "Exported " + p.filename().string() + " to your skins folder" : "Could not export the skin";
        }
        if (action("Paint it by hand", "A: the skin editor")) { save(a, false); leaveFor = makeSkinEditorScreen(skin, sanitizeName(name), sanitizeName(name)); }
        if (action("Paint a cape", "A: the cape editor")) leaveFor = makeCapeEditorScreen();
        note("Save and wear: you are this character in every world. Its clothes are handed to you the first time you play.");
      }
    }
    (void)a;
  }
  // the people: their usual features come and go with them (horns, tusks, a snout...)
  // the people: its tones, its usual parts and proportions come with it (assets/look_parts.h lookPeoples)
  void peopleRow() {
    CCList list;
    for (auto& p : lookPeoples()) list.push_back({p.key, p.name});
    if (!lookPeople(look.species)) list.push_back({look.species, look.species + " (from before)"});   // (an older character's: kept)
    const std::string was = look.species;
    std::string sp = was;
    choice("People", list, sp);
    if (sp != was) { ccApplyPeople(look, sp); apply(); }
    if (const People* P = lookPeople(look.species)) note(P->about);
  }
  static CCList partList(const std::vector<PartChoice>& l) { CCList c; for (auto& p : l) c.push_back({p.key, p.name}); return c; }
  // the hair's styles by length (left and right on this row jump to the first style of the next length)
  void hairLengthRow() {
    static const char* LEN[4] = {"Short", "Medium", "Long", "Big and the peoples' own"};
    int cur = 0; for (auto& p : lookHairStyles()) if (look.hair == p.key) cur = p.length;
    RowAt r = rowFrame("Length");
    label(r, "Length");
    const int d = r.step + arrows(r, LEN[cur]);
    if (!d) return;
    const int want = floormod(cur + d, 4);
    for (auto& p : lookHairStyles()) if (p.length == want && std::string(p.key) != "bald") { push(); look.hair = p.key; apply(); break; }
  }
  void sexRow() {
    const bool was = look.sex == "f";
    bool fem = was;
    toggle("Body", fem, "Feminine", "Masculine");
    if (fem != was) { look.sex = fem ? "f" : "m"; look.body = fem ? "slim" : "broad"; if (fem) look.beard = "none"; apply(); }
  }
};
}

std::unique_ptr<Screen> makeCreatorScreen(const std::string& character) { return std::make_unique<CreatorScreen>(character); }
std::unique_ptr<Screen> makeCreatorScreen() { return std::make_unique<CreatorScreen>(""); }

} // namespace dq
