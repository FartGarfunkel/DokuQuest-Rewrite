// ui/sheet.cpp — item tooltips (invui.js itemInfoHTML with the dyeing.js and sheet.js additions: what a tool
// or armour piece does in your hands and against what you have now) and what your gear makes of you beside the doll
// (a blow, protection, energy, mana: sim/gear_stats.h), the 3D doll (sheet.js drawDoll: the real voxel
// character, turned by dragging or the right stick) and the show/hide buttons for what you wear (charparts.js).
#include "core/tool_parts.h"
#include "sim/villagers.h"
#include "sim/gear_stats.h"
#include "sim/gear_level.h"
#include "ui/ui.h"
#include "ui/theme.h"
#include "ui/book.h"
#include "sim/crafting.h"
#include "sim/weapon_quality.h"
#include "ui/char_preview.h"
#include "render/char_layer.h"
#include <imgui.h>

namespace dq {
using namespace ui;

// ---- what your gear does (sim/gear_stats.h: the same numbers the game plays by) ------------------------------------
namespace {
// a weapon's blow in your hands (hearts): its damage, sharpened, times its level and make
double blowOf(const ItemStack& s) {
  const ItemDef* d = s.empty() ? nullptr : s.def();
  const bool tool = d && d->hasTool;
  double dmg = tool ? toolOf(s).damage : 1;
  const int sh = s.tag.is_object() && s.tag.contains("en") && s.tag["en"].is_object() ? s.tag["en"].value("sharp", 0) : 0;
  if (tool && sh) dmg += 0.5 * sh + 0.5;
  return dmg * (tool ? blowLevelFactor(s) : 1.0) / 2;
}
std::string fmt1(double v) { double r = std::round(v * 10) / 10; char b[32]; snprintf(b, sizeof b, "%g", r); return b; }
std::string num(double v) { char b[32]; snprintf(b, sizeof b, "%g", v); return b; }
u32 hexCol(const char* h) { return (u32)std::strtoul(h + 1, nullptr, 16); }
// harvest tool.tier is not the metal: copper is 2, which used to print "stone". Name the id prefix; fall back to harvest tier.
std::string harvestMetalName(const ItemStack& s, int tier) {
  if (isPartTool(s) && s.tag.contains("pt") && s.tag["pt"].contains("m") && s.tag["pt"]["m"].is_array()
      && !s.tag["pt"]["m"].empty() && s.tag["pt"]["m"][0].is_string())
    return s.tag["pt"]["m"][0].get<std::string>();
  const std::string& id = s.id;
  static const char* METALS[] = {"adamantite", "mithril", "diamond", "bronze", "copper", "silver", "steel", "stone", "iron", "gold", "wood"};
  static const char* TIER[] = {"", "wood", "stone", "copper", "steel", "mithril", "adamantite"};
  size_t at = 0;
  const size_t h = id.find("_hafted_");
  if (h != std::string::npos) at = h + 8;
  for (const char* m : METALS) {
    const size_t n = std::char_traits<char>::length(m);
    if (id.size() > at + n && id.compare(at, n, m) == 0 && id[at + n] == '_') return m;
  }
  if (tier > 0 && tier < 7 && TIER[tier][0]) return TIER[tier];
  return {};
}
}

// itemInfoHTML: lines of (text, colour); returns the first line (the name)
std::string itemInfoText(const ItemStack& s, const Player* p, std::vector<std::pair<std::string, u32>>* out) {
  std::vector<std::pair<std::string, u32>> L;
  const u32 TN = 0xfff6e0, TS = 0x9fd0ff, TD = 0xb8a98f;
  const ItemDef* d = s.def();
  if (!d) { L.push_back({s.id, TN}); if (out) *out = L; return s.id; }
  std::string rar = d->str("rarity");
  std::string title = stackName(s);
  if (s.tag.is_object() && s.tag.contains("qual") && s.tag["qual"].is_string()) {
    const std::string q = s.tag["qual"].get<std::string>();
    const char* label = q == "poor" ? "Poor " : q == "normal" ? "Normal " : q == "fine" ? "Fine " : q == "great" ? "Great " : q == "legendary" ? "Legendary " : "";
    if (*label) title = label + title;
  }
  L.push_back({title + (s.n > 1 ? " \xC3\x97" + std::to_string(s.n) : ""), rar == "rare" ? 0x8fe3ff : rar == "epic" ? 0xc88cff : (isPartTool(s) || isPartArmor(s)) ? 0xffd27a : TN});
  { std::vector<std::pair<std::string, u32>> en; if (tooltipEnchantLines(s, en)) { L[0].second = 0x8fe8ff; L.insert(L.end(), en.begin(), en.end()); } }   // .tn.enchanted
  tooltipEffectLines(s, L);
  if (d->has("food") && d->props["food"].is_object()) { double h = d->props["food"].value("heal", 0.0); L.push_back({"Heals " + num(h / 2) + (h == 2 ? " heart" : " hearts") + " instantly", TS}); }
  if (d->hasTool) {
    const float qf = gearQualityFactor(s);
    ToolInfo t = toolOf(s);
    t.speed *= qf; t.damage *= qf;
    static const std::map<std::string, std::string> EL = {{"fire", "Fire"}, {"frost", "Frost"}, {"physical", "Physical"}};
    std::string el = d->props.contains("tool") && d->props["tool"].is_object() ? d->props["tool"].value("element", std::string()) : "";
    if (isPartTool(s) && s.tag["pt"].contains("el")) el = s.tag["pt"].value("el", std::string());
    auto e = EL.find(el);
    // only what it does: a digging tool its speed and its blow, a sword or staff its blow, the rest (bows, rods,
    // strikers, shears...) neither (a staff used to read "mining speed")
    const bool digs = t.type == "pickaxe" || t.type == "axe" || t.type == "shovel" || t.type == "hoe" || t.type == "hammer";
    const bool melee = digs || t.type == "sword" || t.type == "mace" || t.type == "staff";
    if (melee) L.push_back({(digs ? "Mining speed " + num(t.speed) + "\xC3\x97 \xC2\xB7 attack" : std::string("Attack")) + " " + num(t.damage / 2) + " \xE2\x99\xA5" + (e != EL.end() ? " \xC2\xB7 " + e->second + " element" : ""), TS});
    const int durShown = toolMaxDurability(s);
    L.push_back({"Durability " + std::to_string(durShown - s.d) + " / " + std::to_string(durShown), TD});
    if (d->has("staff") && d->props["staff"].is_object()) {   // what a staff does: casts your chosen spell, stronger
      const json& st = d->props["staff"];
      L.push_back({"Casts your chosen spell (sneak + use to change it)", 0xc88cff});
      std::string k;
      const double pw = st.value("power", 1.0);
      if (pw != 1) k += "Spell power \xC3\x97" + num(pw);
      for (auto [key, nm] : {std::pair<const char*, const char*>{"fire", "Fire"}, {"frost", "Frost"}, {"storm", "Storm"}}) { const double v = st.value(key, 1.0); if (v != 1) k += (k.empty() ? "" : " \xC2\xB7 ") + std::string(nm) + " spells \xC3\x97" + num(v); }
      if (!k.empty()) L.push_back({k, 0xc88cff});
      if (const double rg = st.value("regen", 0.0); rg > 0) L.push_back({"+" + num(rg) + " mana a second while held", 0xc88cff});
    }
    if (isPartTool(s)) {   // what it's made of (core/tool_parts.h). A weapon is not a harvesting tool.
      std::string mk; const json& m = s.tag["pt"]["m"];
      for (size_t i = 0; i < m.size(); i++) { const ToolMaterial* tm = toolMaterial(m[i].get<std::string>()); mk += (i ? " \xC2\xB7 " : "") + (tm ? tm->name : m[i].get<std::string>()); }
      const std::string kind = s.tag["pt"].value("t", "");
      const bool harvest = digs && kind != "sword" && kind != "greatsword" && kind != "spear" && kind != "mace" && kind != "dagger" && kind != "knife";
      L.push_back({(harvest ? "Head: " + mk + " \xC2\xB7 harvest tier " + std::to_string(t.tier) : (kind == "mace" ? "Head: " : "Blade: ") + mk), TS});
    }
    if (s.tag.is_object() && s.tag.contains("gem") && s.tag["gem"].is_string()) if (const char* ge = gemEffect(s.tag["gem"].get<std::string>())) {
      const ItemDef* gd = reg().item(s.tag["gem"].get<std::string>());
      L.push_back({"Set with " + (gd ? gd->name : std::string("a gem")) + ": " + ge, 0xc88cff});
    }
  }
  if (d->has("armor")) {
    const json& a = d->props["armor"];
    (void)a;
    const float aq = gearQualityFactor(s);
    L.push_back({"Armor +" + num(armorPointsOf(s) * aq) + (armorFireResistOf(s) ? " \xC2\xB7 fire resist" : ""), TS});
    int dur = toolMaxDurability(s); L.push_back({"Durability " + std::to_string(dur - s.d) + " / " + std::to_string(dur), TD});
    if (isPartArmor(s)) {
      std::string mk; const json& m = s.tag["pa"]["m"]; std::vector<std::string> seen;
      for (auto& x : m) { const ToolMaterial* tm = toolMaterial(x.get<std::string>()); std::string n = tm ? tm->name : x.get<std::string>(); if (std::find(seen.begin(), seen.end(), n) == seen.end()) { seen.push_back(n); mk += (mk.empty() ? "" : " \xC2\xB7 ") + n; } }
      L.push_back({"Made of " + mk, TS});
    }
  }
  if (d->has("backpack")) L.push_back({num(d->num("backpack")) + " extra slots when worn", TS});
  int light = d->props.contains("light") && d->props["light"].is_number() ? d->props["light"].get<int>() : 0;
  if (!d->props.contains("light") && !d->block.empty()) { auto bi = reg().blockIds.find(d->block); if (bi != reg().blockIds.end()) light = reg().block(bi->second).light; }
  if (light) L.push_back({std::string("Gives light when carried") + (d->has("hook") ? " \xC2\xB7 hangs on your belt hook" : ""), TS});
  if (s.tag.is_object() && s.tag.contains("c") && s.tag["c"].is_array()) { int n = 0; for (auto& x : s.tag["c"]) if (!x.is_null()) n++; L.push_back({"Holds " + std::to_string(n) + " stack" + (n == 1 ? "" : "s"), TS}); }
  if (int f = fuelValue(s.id)) L.push_back({"Fuel: smelts " + std::to_string(f) + " item" + (f == 1 ? "" : "s"), TD});
  { auto it = reg().smelting.find(s.id); if (it != reg().smelting.end()) { const ItemDef* od = reg().item(it->second); L.push_back({"Smelts into " + (od ? od->name : it->second), TD}); } }
  if (d->has("desc")) L.push_back({d->str("desc"), TD});
  if (s.tag.is_object() && s.tag.contains("col") && s.tag["col"].is_string()) L.push_back({"\x01" + s.tag["col"].get<std::string>() + " Dyed", TS});
  // sheet.js: what it does in your hands, and against what you have now
  if (p) {
    auto cmp = [](double a, double b, const char* unit) -> std::string { double dv = std::round((a - b) * 10) / 10; if (!dv) return ""; return dv > 0 ? " \xE2\x96\xB2 +" + fmt1(dv) + unit : " \xE2\x96\xBC " + fmt1(dv) + unit; };
    if (d->hasTool && d->tool.type != "bow" && d->tool.type != "igniter" && d->tool.type != "shears") {
      const ItemStack& held = p->inv[clampv(p->selected, 0, 8)];
      double mine = blowOf(s);
      std::string line = "In your hands: " + fmt1(mine) + " \xE2\x99\xA5 a blow";
      if (!held.empty() && &held != &s) line += cmp(mine, blowOf(held), "");
      L.push_back({line, TS});
      int tier = d->tool.tier;
      const std::string& ty = d->tool.type;
      if ((ty == "pickaxe" || ty == "axe" || ty == "shovel" || ty == "hoe" || ty == "hammer") && tier) {
        const std::string named = harvestMetalName(s, tier);
        L.push_back({"Tier " + std::to_string(tier) + (named.empty() ? "" : " (" + named + ")") + " \xC2\xB7 digs " + fmt1(d->tool.speed * workLevelFactor(s)) + "\xC3\x97 as fast as a bare hand", TD});
      }
    }
    if (d->has("armor")) {
      int slot = d->props["armor"].value("slot", 0);
      if (slot >= 0 && slot < (int)p->armor.size() && &p->armor[slot] != &s) {
        const ItemStack& worn = p->armor[slot]; const ItemDef* wd = worn.empty() ? nullptr : worn.def();
        double wp = wd && wd->has("armor") ? wd->props["armor"].value("points", 0.0) : 0;
        L.push_back({"Instead of " + (wd ? wd->name : std::string("nothing")) + ":" + cmp(d->props["armor"].value("points", 0.0), wp, " armour"), TD});
      }
    }
  }
  tooltipGearLines(s, L);   // skills.js: Level N and its progress bar
  if (out) *out = L;
  return L[0].first;
}

// what your gear makes of you, in a line or two beside the doll (the classic inventory; the tablet has its Stats tab):
// a blow, protection, energy and mana (sim/gear_stats.h). Returns its height
float drawSheet(ImDrawList* dl, ImVec2 p, float w, float is, const Player& pl, bool paper) {
  const ImU32 DIM = paper ? ink::muted : col::dim, BRIGHT = paper ? ink::text : col::rgb(0xfff3d8);
  const float fs = is * 0.24f / Z() / fontPx(F_BODY), lh = textSize(F_BODY, "Ag", 0, fs).y;
  float y = p.y;
  for (const StatLine& L : {statHealth(pl), statProtection(pl), statDamage(pl), statEnergy(pl), statMana(pl)}) {
    text(dl, F_BODY, ImVec2(p.x, y), DIM, L.name.c_str(), 0, fs);
    const std::string v = statValueText(L); const ImVec2 vs = textSize(F_BODY, v.c_str(), 0, fs);
    text(dl, F_BODY, ImVec2(p.x + w - vs.x, y), BRIGHT, v.c_str(), 0, fs);
    y += lh + is * 0.04f;
  }
  return y - p.y;
}

// ---- the doll (sheet.js): you, in 3D — your skin, your armour, what's in your hands and on your back, standing
// there breathing. It turns slowly this way and that; drag it (or push the right stick) to turn it round.
namespace {
struct DollState { CharPreview* view = nullptr; float spin = 0.35f, base = 0.35f; bool drag = false; float dragX = 0, dragS = 0; };
DollState& doll() { static DollState d; if (!d.view) d.view = new CharPreview(); return d; }   // kept past exit (GL objects)
}
void drawDoll(ImDrawList* dl, ImVec2 a, ImVec2 b, const Player& pl, double t) {
  // canvas: radial-gradient(ellipse at 50% 80%, #2c241c, #0a0806) with a sunk border
  if (!glassUi()) {   // (on the tablet's glass you stand on the glass itself)
    dl->AddRectFilledMultiColor(a, b, col::rgb(0x0a0806), col::rgb(0x0a0806), col::rgb(0x2c241c), col::rgb(0x2c241c));
    bevel(dl, a, b, col::slLo, col::slHi, 2 * Z());
  }
  DollState& D = doll();
  ImGuiIO& io = ImGui::GetIO();
  // dragging turns it; let go and it carries on turning a little this way and that from there
  bool over = io.MousePos.x >= a.x && io.MousePos.y >= a.y && io.MousePos.x < b.x && io.MousePos.y < b.y;
  if (over && ImGui::IsMouseClicked(0) && pl.cursor.empty()) { D.drag = true; D.dragX = io.MousePos.x; D.dragS = D.spin; }
  if (D.drag && !ImGui::IsMouseDown(0)) { D.drag = false; D.base = D.spin - std::sin((float)t / 2.6f) * 0.45f; }
  float stick = padAxis(ImGuiKey_GamepadRStickRight) - padAxis(ImGuiKey_GamepadRStickLeft);
  if (std::fabs(stick) > 0.15f) D.base += stick * io.DeltaTime * 2.6f;
  if (D.drag) D.spin = D.dragS + (io.MousePos.x - D.dragX) * 0.02f / Z();
  else D.spin = D.base + std::sin((float)t / 2.6f) * 0.45f;
  if (over) ui::setTooltip("Drag to turn");
  // you as the doll: standing still, facing out, what you wear and hold
  auto spec = playerSpec(pl);
  CharWear wear = charWearOf(pl, *spec, true);
  CharPose ps;
  ps.time = (float)t; ps.headPitch = std::sin((float)t / 2.6f) * 0.08f;
  ps.held = !wear.held.empty(); ps.off = !wear.off.empty(); ps.capeA = 0.1f; ps.capeSway = std::sin((float)t * 3.1f) * 0.02f;
  CharPreviewOpts o;
  o.wear = &wear; o.pose = &ps; o.yaw = PI + D.spin; o.elev = 0.035f; o.dist = 66; o.target = 15.5f; o.time = (float)t;
  float fb = io.DisplayFramebufferScale.x;
  ImVec2 in(2 * Z(), 2 * Z());
  ImVec2 sz = (b - in) - (a + in);
  GLuint tex = D.view->render(*spec, (int)(sz.x * fb), (int)(sz.y * fb), o);
  if (tex) dl->AddImage((ImTextureID)(intptr_t)tex, a + in, b - in, ImVec2(0, 1), ImVec2(1, 0));
}

// charparts.js GEAR_VIS: show or hide each thing you wear (hidden gear still protects you and still works)
static const char* GEAR_VIS[8][2] = {{"Helmet", "iron_helmet"}, {"Chestplate", "iron_chestplate"}, {"Leggings", "iron_leggings"}, {"Boots", "iron_boots"}, {"Backpack", "leather_backpack"}, {"Cape", "ember_cape"}, {"Quiver", "quiver"},
                                     {"Space suit", "patchwork_suit"}};   // (the suit: helmet, suit and boots together, sim/suit.h)
void toggleGearVis(Player& p, int k) {
  if (k < 0 || k >= 8) return;
  json h = p.data.contains("hideGear") && p.data["hideGear"].is_array() ? p.data["hideGear"] : json::array();
  while (h.size() < 8) h.push_back(0);
  h[k] = (h[k].is_number() && h[k].get<int>() != 0) ? 0 : 1;
  p.data["hideGear"] = h;
  playClick();
}
void drawGearVis(ImDrawList* dl, ImVec2 a, ImVec2 b, const Player& p, int k, bool focus, bool hover) {
  if (k < 0 || k >= 8) return;
  bool off = gearHidden(p, k);
  float z = Z(), w = b.x - a.x, h = b.y - a.y;
  // .eqvis: rgba(0,0,0,.35) with a --sl-lo border; .off: the icon greyed, a red stroke across
  dl->AddRectFilled(a, b, IM_COL32(0, 0, 0, hover || focus ? 150 : 90));
  dl->AddRect(a, b, focus ? col::gold : col::slLo, 0, 0, (focus ? 2.f : 1.f) * z);
  float ic = std::min(w, h) * 0.8f;
  drawIcon(dl, GEAR_VIS[k][1], ImVec2(a.x + (w - ic) * 0.5f, a.y + (h - ic) * 0.5f), ic, off ? 0.3f : 1.f);
  if (off) {
    ImVec2 c((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f); float r = w * 0.38f, dx = std::cos(0.61f) * r, dy = std::sin(0.61f) * r;
    dl->AddLine(ImVec2(c.x - dx, c.y + dy), ImVec2(c.x + dx, c.y - dy), col::rgb(0xe0584a), 2 * z);
  }
  if (hover) ui::setTooltip("%s %s", off ? "Show" : "Hide", toLower(GEAR_VIS[k][0]).c_str());
}

} // namespace dq
