// ui/ui_main.cpp — start-up of the UI: theme, the HUD render layer, EventBus listeners, menu tabs,
// the --screen test hook, and small shared helpers.
#include "sim/ship_hold.h"
#include "sim/chest_work.h"
#include "ui/book_ui.h"
#include "ui/cinematic.h"
#include "sim/station_work.h"
#include "ui/screen.h"
#include <imgui_internal.h>
#include "ui/ui.h"
#include "ui/file_browser.h"
#include "ui/tablet_screens.h"
#include "core/registry.h"
#include "ui/book.h"
#include "ui/theme.h"
#include "client/app.h"
#include "client/session.h"
#include "ui/magic_screens.h"
#include "ui/content_screens.h"
#include "ui/world_screens.h"
#include "core/tool_parts.h"
#include "ui/station_apps.h"
#include "ui/wallet_ui.h"
namespace dq { std::unique_ptr<Screen> makeFolkScreen(u32 id); }   // ui/folk_screen.cpp
#include <imgui.h>
#include <cmath>
#include <cstdlib>

namespace dq {
// (declared out here: MSVC gives a function declared inside a block the global namespace, so these never linked on Windows)
std::unique_ptr<Screen> makeAchievementsScreen();

void registerHudLayer();            // ui/hud.cpp
void hudInitEvents(App& a);         // ui/hud.cpp
void registerInventoryTab();        // ui/inventory.cpp

static bool g_startupDone = false;
static std::vector<std::function<void(App&)>> g_deferred;
void uiDefer(std::function<void(App&)> f) { g_deferred.push_back(std::move(f)); }

// The simulation asks for a screen with EventBus "screenOpen" [player, kind, opts] (sim/gameplay openScreen):
// chests, barrels, shulker boxes, hoppers, the ender chest, backpacks -> container; crafting table -> table;
// furnaces; anvil / grindstone / smithing table / loom / fletching table -> station {kind}; the stonecutter;
// millstone / sawmill / crusher -> machine; signs. (Cart and boat chests, opts.entity, are the vehicles' own.)
std::unique_ptr<Screen> makeGuideScreen(const std::string& item);   // ui/guide_screen.cpp
std::unique_ptr<Screen> makeKnappingScreen(const std::string& material, const std::string& item);   // ui/knapping_screen.cpp
std::unique_ptr<Screen> makeAnvilScreen(ivec3 at, int tier);
std::unique_ptr<Screen> makeHeldBookScreen(int slot);          // ui/held_book.cpp
std::unique_ptr<Screen> makeNavScreen();                       // ui/nav_screen.cpp
std::unique_ptr<Screen> makeTeleportScreen(const json& o);        // ui/teleport_screen.cpp
std::unique_ptr<Screen> makeShipBuilderScreen();               // ui/ship_builder_screen.cpp
std::unique_ptr<Screen> makeComputerScreen(ivec3 pos);         // ui/computer_screen.cpp
std::unique_ptr<Screen> makeKeysScreen(ivec3 pos);
static void onScreenOpen(App& a, const json& args) {
  if (!args.is_array() || args.size() < 2 || !args[1].is_string() || !a.session || !a.session->player) return;
  if (args[0].is_string() && args[0].get<std::string>() != a.session->player->name) return;
  std::string kind = args[1];
  json o = args.size() > 2 && args[2].is_object() ? args[2] : json::object();
  InvOpen io;
  if (o.contains("pos") && o["pos"].is_array() && o["pos"].size() == 3) { io.hasPos = true; io.pos = ivec3(o["pos"][0].get<int>(), o["pos"][1].get<int>(), o["pos"][2].get<int>()); }
  std::function<std::unique_ptr<Screen>()> make;
  // the ship's computer and its keyboard, the helm's charts, the waystation's stalls and board: used on their own screens
  // where they stand (ui/world_screens.h); the old menus when there's no screen there (or Options says so)
  if (kind == "computer" || kind == "keys" || kind == "nav" || kind == "trade" || kind == "jobs" || kind == "fabricator") {
    const std::string stall = kind == "trade" ? o.value("stall", std::string("terminal")) : std::string();
    if (worldScreenOpen(a, kind, io.hasPos ? &io.pos : nullptr, stall)) return;
  }
  if (kind == "container") {
    io.mode = "container"; io.ender = o.value("ender", false); io.heldPack = o.value("held", false);
    if (jflag(o, "party")) {   // the party chest: one 27-slot store in the world's data, the same from every party chest
      Level* lv = a.session->level.get();
      io.entItems = [lv]() -> json* {
        json& d = lv->info.data["partyChest"];
        if (!d.is_array() || d.size() != 27) { json n = json::array(); for (int i = 0; i < 27; i++) n.push_back(i < (int)(d.is_array() ? d.size() : 0) ? d[i] : json()); d = n; }
        return &d;
      };
      io.entTitle = "Party Chest";   // (its pos kept: the lid lifts)
    }
    const bool holdHere = io.hasPos && a.session->player->realm == REALM_SHIP && shipHoldAt(*a.session->level, reg().block(a.session->world().getBlock(io.pos.x, io.pos.y, io.pos.z)), REALM_SHIP);
    if (jflag(o, "shipHold") || holdHere) {   // the ship's hold (sim/ship_hold.h): a kit locker aboard's page is the whole hold
      Level* lv = a.session->level.get(); Player* pl = a.session->player;
      auto seen = std::make_shared<json>();   // (the hold as it stood before a change: a guest's go to the host slot by slot)
      io.entItems = [lv, seen]() -> json* { json& h = shipHoldItems(*lv); *seen = h; return &h; };
      io.entSaved = [lv, pl, seen](const json& now) { shipHoldChanged(*lv, *pl, *seen, now); *seen = now; };
      io.entTitle = "Ship's Hold";   // (its pos kept: the locker's doors swing open)
    }
  }
  else if (kind == "fabricator") { io.mode = "table"; }   // (the screens off: the fabricator's making as the old table screen)
  else if (kind == "table") {
    io.mode = "table";
    if (io.hasPos && a.settings.extra.value("cinematicStations", true) && !o.value("classic", false)) { ivec3 p = io.pos; make = [p] { return makeCinematicTableScreen(p); }; }   // ui/cinematic_table.cpp
  }
  else if (kind == "furnace") io.mode = "furnace";
  else if (kind == "station") {
    io.mode = "station"; io.kind = o.value("kind", "");
    // the enchanting table and the brewing stand have their own panels (ui/magic_screens)
    if (io.kind == "enchant" && io.hasPos) { ivec3 p = io.pos; make = [p] { return makeEnchantScreen(p); }; }
    else if (io.kind == "brew" && io.hasPos) { ivec3 p = io.pos; make = [p] { return makeBrewScreen(p); }; }
    else if (io.kind == "inscribe" && io.hasPos) {   // its board worked by hand (ui/cinematic_inscribe.cpp); the classic page
      ivec3 p = io.pos;
      if (a.settings.extra.value("cinematicStations", true) && !o.value("classic", false)) make = [p] { return makeCinematicInscribeScreen(p); };
      else make = [p] { return makeInscriptionScreen(p); };
    }
  }
  else if (kind == "stonecutter") { io.mode = "stonecutter"; io.kind = o.value("kind", ""); }   // kind "forge": the Tool Forge
  else if (kind == "machine") { io.mode = "machine"; if (!io.hasPos) return; }
  else if (kind == "sign") { if (!io.hasPos) return; ivec3 p = io.pos; const int slot = o.value("slot", -1); make = [p, slot] { return makeSignScreen(p, slot); }; }
  else if (kind == "anvil_smith") { if (!io.hasPos) return; ivec3 p = io.pos; const int tier = o.value("tier", 0); make = [p, tier] { return makeAnvilScreen(p, tier); }; }
  else if (kind == "knapping") { std::string m = o.value("material", ""), it = o.value("item", ""); if (m.empty() || it.empty()) return; make = [m, it] { return makeKnappingScreen(m, it); }; }
  else if (kind == "lectern") { if (!io.hasPos) return; ivec3 p = io.pos; make = [p] { return makeLecternScreen(p); }; }
  else if (kind == "book") { const int slot = o.value("slot", 0); make = [slot] { return makeHeldBookScreen(slot); }; }   // ui/held_book.cpp
  else if (kind == "nav") make = [] { return makeNavScreen(); };
  else if (kind == "teleporter") make = [o] { return makeTeleportScreen(o); };   // the ship's teleporter pad: where to beam down   // the ship's navigation table (ui/nav_screen.cpp)
  else if (kind == "ship_builder") make = [] { return makeShipBuilderScreen(); };   // the station workshop's ship builder (ui/ship_builder_screen.cpp)
  else if (kind == "computer" && io.hasPos) { ivec3 p = io.pos; make = [p] { return makeComputerScreen(p); }; }   // a ship computer's program (ui/computer_screen.cpp)
  else if (kind == "keys" && io.hasPos) { ivec3 p = io.pos; make = [p] { return makeKeysScreen(p); }; }           // typing to it
  else if (kind == "settleTalk") {   // a settlement's folk: their sheet beside them (ui/settle_talk.cpp)
    const u32 id = o.value("id", 0u);
    if (worldScreenTalk(a, id)) return;
    hudToast("Turn the screens in the world on (Options) to talk with the settlements' folk", "warn"); return;
  }
  else if (kind == "folk") { const u32 id = o.value("id", 0u); make = [id] { return makeFolkScreen(id); }; }   // talking to a station's people (ui/folk_screen.cpp)
  else if (kind == "jobs" || kind == "trade" || kind == "terminal" || kind == "bank") {   // a station's screen apps (ui/station_apps.h)
    std::vector<StationAppState> apps;
    auto add = [&](const std::string& app, const std::string& stall) { StationAppState s; s.app = app; s.stall = stall; apps.push_back(s); };
    if (kind == "jobs") add("jobs", "");
    else if (kind == "trade") { const std::string st = o.value("stall", std::string("terminal")); if (st == "terminal") add("market", st); add("trade", st); }
    else if (kind == "terminal" && o.contains("apps") && o["apps"].is_array())
      for (const json& x : o["apps"]) if (x.is_object()) add(x.value("app", std::string("bank")), x.value("stall", std::string()));
    if (kind != "bank" || apps.empty()) { bool bank = false; for (auto& s : apps) bank |= s.app == "bank"; if (!bank) add("bank", ""); }
    const std::string nm = o.value("name", std::string(kind == "jobs" ? "Job Board" : "Terminal"));
    const int start = o.value("start", 0);
    make = [nm, apps, start] { return makeTerminalScreen(nm, apps, start); };
  }
  else if (kind == "jukebox") {   // its scene (ui/cinematic_work.cpp); the classic use: a record in, or out
    if (!io.hasPos) return;
    const ivec3 p = io.pos;
    if (!a.settings.extra.value("cinematicStations", true) || o.value("classic", false)) {
      GameSession* s = a.session.get();
      if (s->level) jukeboxUse(*s->level, *s->player, s->world(), p);
      return;
    }
    make = [p] { return makeCinematicJukeboxScreen(p); };
  }
  else { hudToast("That screen isn't in this build yet", "warn"); return; }
  // a chest (not a barrel, not the ender chest, not a pack): worked by hand in the world (ui/cinematic.h)
  // (chests, painted chests, barrels, the ender chest — yours — and the party chest)
  if (io.mode == "container" && io.hasPos && !io.heldPack && a.session && a.settings.extra.value("cinematicStations", true) && !o.value("classic", false)) {
    ivec3 hs[2];
    const int nh = chestHalves(a.session->world(), io.pos, hs);
    if (nh) { const ivec3 at = io.pos; make = [at] { return makeCinematicChestScreen(at); }; }
  }
  if (io.mode == "container" && !io.hasPos && !io.ender && !io.heldPack && !io.entItems) { if (!o.contains("entity")) hudToast("That screen isn't in this build yet", "warn"); return; }
  if (!make) make = [io] { return makeInventoryScreen(io); };
  // the millstone, sawmill and crusher: worked by hand too, its mouth and its chute (ui/cinematic_slots.cpp)
  if (kind == "machine" && io.hasPos && a.settings.extra.value("cinematicStations", true) && !o.value("classic", false)) { const ivec3 at = io.pos; make = [at] { return makeCinematicSlotsScreen(at); }; }
  {   // the stations as scenes (ui/cinematic.h): the lean in with the station's own pose, then its screen, the glide back
    const int ck = kind == "furnace" ? 4 : kind == "station" && io.kind == "enchant" ? 2 : kind == "station" && io.kind == "brew" ? 3
                 : kind == "anvil_smith" || (kind == "station" && io.kind == "anvil") ? 1 : kind == "station" && pairSceneKind(io.kind) ? pairSceneKind(io.kind)
                 : kind == "stonecutter" && io.kind != "forge" ? 7 : kind == "table" && jflag(o, "cartography") ? 11 : 0;
    if (ck && io.hasPos && a.settings.extra.value("cinematicStations", true) && !o.value("classic", false)) {
      auto inner = make; const ivec3 at = io.pos;
      if (kind == "station" && io.kind == "anvil") make = [at] { return makeCinematicAnvilScreen(at); };   // worked on its face
      else if (kind == "station" && io.kind == "enchant") make = [at] { return makeCinematicEnchantScreen(at); };   // the offers over it
      else if (kind == "table" && ck == 11) make = [at] { return makeCinematicPairScreen(at, "cartography"); };   // the map on the table
      else if (kind == "station" && pairSceneKind(io.kind)) { const std::string st = io.kind; make = [at, st] { return makeCinematicPairScreen(at, st); }; }   // what's worked lying on top
      else if (ck == 7) make = [at] { return makeCinematicCutScreen(at); };     // the stone by the saw, the shapes on a dial
      else if (kind == "furnace" && o.value("kind", std::string()) != "trommel") make = [at] { return makeCinematicFurnaceScreen(at); };   // loaded by hand
      else if (kind == "furnace") make = [at] { return makeCinematicSlotsScreen(at); };   // the trommel: its hopper and firebox by hand
      else make = [at, ck, inner] { return makeCinematicStationScreen(at, ck, inner); };
    }
  }
  uiDefer([make](App& a2) {
    if (!a2.session || !a2.session->player) return;
    while (a2.topScreen() && a2.topScreen()->id() == std::string("inventory")) a2.popScreen();
    a2.pushScreen(make());
  });
}

// menutabs.js MENU_TABS: Inventory, Map (greyed out without a map), Journal, Skills, Spellbook, Stable
static void registerMenuTabs() {
  registerInventoryTab();
  registerMenuTab({"map", "Map", [](App& a) { a.pushScreen(makeMapScreen(-1)); }, [](App& a) { return canOpenMapScreen(a); }});
  registerMenuTab({"journal", "Journal", [](App& a) { a.pushScreen(makeJournalScreen()); }, nullptr});
  registerMenuTab({"guide", "Guide", [](App& a) { a.pushScreen(makeGuideScreen("")); }, nullptr});   // the crafting guide (ui/guide_screen.cpp)
  { registerMenuTab({"achievements", "Achievements", [](App& a) { a.pushScreen(makeAchievementsScreen()); }, nullptr}); }
  registerMenuTab({"stats", "Stats", [](App& a) { a.pushScreen(makeStatsScreen()); }, nullptr});   // your gear's numbers (ui/tablet_screens.cpp)
  registerMenuTab({"tech", "Tech", [](App& a) { a.pushScreen(makeTechScreen()); }, nullptr});      // the suit's active tech
  registerMenuTab({"galaxy", "Galaxy", [](App& a) { a.pushScreen(makeGalaxyScreen()); }, nullptr});   // the galaxy map (ui/galaxy_screen.cpp)
  registerMenuTab({"spells", "Spellbook", [](App& a) { a.pushScreen(makeSpellbookScreen()); }, nullptr});
  registerMenuTab({"stable", "Pets", [](App& a) { a.pushScreen(makeStableScreen()); }, nullptr});   // your companions (ui/content_screens.cpp)
}

void registerUi(App& a) {
  ui::init(a);
  registerHudLayer();
  hudInitEvents(a);
  registerMenuTabs();
  a.events.on("screenOpen", [&a](const json& args) { onScreenOpen(a, args); return true; });
  // choosing a file (a skin, a cape): the game's own chooser, which the pad drives, not the system's window
  setInGameFilePicker([](const std::string& title, const std::string& ext, const std::string& start, FilePreview pv, std::function<void(const std::string&)> done) {
    app().pushScreen(makeFileBrowserScreen(title, ext, start, pv, std::move(done)));
  });
}

std::unique_ptr<Screen> makeScreenByName(App& a, const std::string& n) {
  if (n == "worlds") return makeWorldsScreen();
  if (n == "newworld") return makeNewWorldSettingsScreen();
  if (n == "options" || n == "settings") return makeOptionsScreen();
  if (n == "controls") return makeControlsScreen();
  if (n == "padsetup") return makePadSetupScreen();
  if (n == "howto") return makeHowToScreen();
  if (n == "news") return makeNewsScreen();
  if (n == "players") return makePlayersScreen();
  if (n == "multiplayer") return makeMultiplayerScreen();
  if (n == "lanhost") return makeLanHostScreen();
  if (n == "wsettings") return makeWorldSettingsScreen({});
  if (n == "pause") return makePauseScreen();
  if (n == "chat") return makeChatScreen("/");
  if (n == "death") return makeDeathScreen("You fell from a high place", 3);
  if (n == "comingsoon") return makeComingSoonScreen("Skin editor", "Making your own skin comes with the character update.");
  InvOpen o;
  if (n == "inventory" || n == "creative") return makeInventoryScreen(o);
  if (n == "table") { o.mode = "table"; return makeInventoryScreen(o); }
  if (n == "stonecutter") { o.mode = "stonecutter"; return makeInventoryScreen(o); }
  if (n == "anvil" || n == "loom" || n == "smithing" || n == "grindstone" || n == "fletching") { o.mode = "station"; o.kind = n; return makeInventoryScreen(o); }
  return nullptr;
}

// test hook: --screen <name> opens a menu once the title (or the world) is up; in-world screens get a few
// sample items so screenshots show something
static void startupScreen(App& a) {
  if (g_startupDone || a.args.screen.empty() || a.frame < 3) return;
  g_startupDone = true;
  const std::string& n = a.args.screen;
  if (a.session && a.session->player) {
    Player& p = *a.session->player;
    if (n == "creative") { p.mode = "creative"; a.session->level->info.mode = "creative"; }
    static const std::pair<const char*, int> sample[] = {{"oak_log", 12}, {"planks", 40}, {"cobblestone", 64}, {"torch", 16}, {"iron_pickaxe", 1}, {"apple", 5},
      {"coal", 9}, {"iron_ore", 6}, {"stick", 7}, {"iron_helmet", 1}, {"bread", 3}, {"red_dye", 2}, {"wool", 4}};
    int i = 0;
    for (auto& [k, c] : sample) if (reg().item(k)) { ItemStack s = proceduralOf(k, c); if (s.id.rfind("mixed_", 0) == 0 && k == std::string("iron_pickaxe")) s.d = 90; p.inv[i < 9 ? i : i + 3] = s; i++; }
    if (n == "furnace" || n == "chest") {
      // put the block in front of the player and open it
      ivec3 bp = ivec3(glm::floor(p.pos)) + ivec3(0, 0, -2);
      World& w = a.session->world();
      w.setBlock(bp.x, bp.y, bp.z, reg().blockId(n == "furnace" ? "furnace" : "chest"), 0);
      InvOpen o; o.mode = n == "furnace" ? "furnace" : "container"; o.hasPos = true; o.pos = bp;
      if (n == "furnace") { json* e = w.blockEntity(bp.x, bp.y, bp.z, true); *e = {{"type", "furnace"}, {"items", {ItemStack("iron_ore", 5).toJson(), ItemStack("coal", 3).toJson(), ItemStack("iron_ingot", 2).toJson()}}, {"burn", 20}, {"burnMax", 40}, {"cook", 2.5}}; }
      a.pushScreen(makeInventoryScreen(o));
      return;
    }
  }
  if (auto s = makeScreenByName(a, n)) a.pushScreen(std::move(s));
}

// Every pad the game understands (SDL game controllers and pads mapped in the setup wizard, in the standard
// layout with the Nintendo swap applied) drives ImGui's menu navigation: d-pad / left stick move the highlight,
// A presses, B backs out. The keys themselves are fed by ui::feedNav alone (theme.cpp: two feeders that disagreed
// made ImGui's input queue grow); this only makes sure a menu window has the focus when a pad is used.
static void feedPadsToImGui(App& a) {
  ImGuiIO& io = ImGui::GetIO();
  for (auto& p : a.input.pads()) p.oskMute = false;   // the on-screen keyboard asks again each frame (ui/osk.cpp)
  if (!(io.ConfigFlags & ImGuiConfigFlags_NavEnableGamepad) || a.input.setupActive) return;
  bool b[17] = {}; float lx = 0, ly = 0; bool any = false;
  for (auto& p : a.input.pads()) {
    any = true;
    for (int k = 0; k < 17; k++) b[k] = b[k] || p.b[k];
    if (std::fabs(p.lstick.x) > std::fabs(lx)) lx = p.lstick.x;
    if (std::fabs(p.lstick.y) > std::fabs(ly)) ly = p.lstick.y;
  }
  if (!any) { static int n = 0; if (std::getenv("DQ_NAV_DEBUG") && n++ % 120 == 0) DQ_LOG("nav: no pads"); return; }
  // a pad used while a menu is up but no menu window has the focus (the mouse was used last, or the pad was
  // picked up after the screen opened): give the focus to the topmost menu window so the d-pad has a highlight
  bool active = lx * lx + ly * ly > 0.12f;
  for (bool v : b) active = active || v;
  static const bool dbg = std::getenv("DQ_NAV_DEBUG") != nullptr;
  Screen* top = a.topScreen();
  ImGuiContext& g = *GImGui;
  if (active && top && top->wantsMouse() && !g.NavWindow) {
    for (int i = g.Windows.Size - 1; i >= 0; i--) {
      ImGuiWindow* w = g.Windows[i];
      if (!w->WasActive || w->Hidden || (w->Flags & (ImGuiWindowFlags_ChildWindow | ImGuiWindowFlags_Tooltip | ImGuiWindowFlags_NoNavFocus | ImGuiWindowFlags_NoNavInputs | ImGuiWindowFlags_NoInputs))) continue;
      ImGui::FocusWindow(w); ImGui::SetNavCursorVisible(true);
      break;
    }
  }
  if (dbg && active) DQ_LOG("nav: pads %zu, window %s, id %08x, cursor %d, top %s", a.input.pads().size(), g.NavWindow ? g.NavWindow->Name : "-", g.NavId, (int)g.NavCursorVisible, top ? top->id() : "-");
}

void uiBeginFrame(App& a) {
  feedPadsToImGui(a);
  ui::beginFrame(a);
  auto run = std::move(g_deferred); g_deferred.clear();
  for (auto& f : run) f(a);
  startupScreen(a);
}

bool backConsumedByText() { return ImGui::GetIO().WantTextInput; }

json ruleDefaults(bool creative) {
  return {{"dayMinutes", 60}, {"nightMinutes", 10}, {"daylightCycle", true}, {"keepInventory", false}, {"graves", true}, {"mobSpawning", true},
    {"mobGriefing", true}, {"tntExplodes", true}, {"fireSpread", true}, {"blockDrops", true}, {"fallDamage", true}, {"drowning", true},
    {"fireDamage", true}, {"naturalRegen", false}, {"grassSpread", true}, {"saplingsPlant", true}, {"showCoords", false}, {"commands", creative},
    {"downed", true}, {"treeFelling", true}, {"allowSprinting", true}, {"allowSleeping", true}, {"nightmares", true}, {"weatherCycle", true},
    {"hostileSpawns", true}, {"passiveSpawns", true}, {"smoothTerrain", true}, {"shipStart", true}, {"shipDesign", "corvette"}, {"_v", 1}};   // (shipStart: a new world begins aboard your ship, sim/ship.cpp)   // (Smooth land is the default for new worlds; a save keeps its own)
}

void throwStackFromPlayer(App& a, const ItemStack& s) {
  if (s.empty() || !a.session || !a.session->player) return;
  Player& p = *a.session->player;
  vec3 dir(-std::sin(p.yaw) * std::cos(p.pitch), std::sin(p.pitch), -std::cos(p.yaw) * std::cos(p.pitch));
  vec3 at = p.pos + vec3(0, 1.3f, 0), vel = dir * 4.f + vec3(0, 1.5f, 0);
  // the gameplay side drops it (and returns false to say it did); otherwise a plain "item" entity carries it
  if (!a.events.emit("throwStack", json::array({p.name, s.toJson(), at.x, at.y, at.z, vel.x, vel.y, vel.z}))) return;
  auto e = createEntity("item");
  e->type = "item"; e->realm = p.realm; e->pos = at; e->vel = vel; e->w = 0.125f; e->h = 0.25f;
  e->data["stack"] = s.toJson(); e->data["pickupDelay"] = 1.5; e->data["kept"] = true;   // (tossed down: it stays)
  a.session->level->spawn(std::move(e));
}

// ---- menu tabs (game/menutabs.js) ---------------------------------------------------------------------------
static std::vector<MenuTab>& tabs() { static std::vector<MenuTab> t; return t; }
void registerMenuTab(MenuTab t) {
  // (your gear's stats and tech beside the inventory: the tablet's first tabs)
  static const char* order[] = {"inventory", "stats", "tech", "stable", "guide", "map", "journal", "spells", "achievements"};
  auto rank = [](const std::string& k) { for (int i = 0; i < 9; i++) if (k == order[i]) return i; return 9; };
  auto& v = tabs();
  for (auto& o : v) if (o.key == t.key) { o = std::move(t); return; }
  auto it = std::find_if(v.begin(), v.end(), [&](const MenuTab& o) { return rank(o.key) > rank(t.key); });
  v.insert(it, std::move(t));
}
const std::vector<MenuTab>& menuTabs() { return tabs(); }

bool inventoryClosePressed(App& a, bool tabScreen) {
  Input& in = a.input;
  if (!in.pressed(Act::Inventory)) return false;
  if (!tabScreen || !in.keyOnlyPressed(Act::Inventory)) return true;
  return in.sharesKey(Act::Inventory, Act::MenuTabRight) || in.sharesKey(Act::Inventory, Act::MenuTabLeft) ? in.padButtonPressed(3) : true;
}

static int g_tabClick = -1;
static u64 g_tabSwitchFrame = 0;   // the frame of the last switch: the screen it opens must not take the same press again
static void tabGo(App& a, int cur, int to, int dir) {
  // (the switch happens between frames, outside any screen's draw)
  if (!a.session || !a.session->player || a.session->player->dead) return;
  g_tabSwitchFrame = a.frame;
  auto& v = tabs(); int n = (int)v.size();
  a.popScreen();
  for (int k = 0; k < n; k++, to = ((to + dir) % n + n) % n) {
    if (to == cur || (v[to].can && !v[to].can(a))) continue;
    size_t before = a.screens.size();
    v[to].open(a);
    if (a.screens.size() > before) { ui::playClick(); return; }
  }
  v[cur].open(a);   // nothing else opened: stay
}
// a click on the strip or LB / RB: where to go (menutabs.js update)
static int g_tabStep = 0;
void menuTabStep(int dir) { g_tabStep = dir; }
static bool tabsWant(App& a, const std::string& current, int& cur, int& to, int& dir) {
  auto& v = tabs(); int n = (int)v.size(); cur = -1;
  for (int i = 0; i < n; i++) if (v[i].key == current) cur = i;
  if (cur < 0 || n < 2 || (a.session && a.session->player && a.session->player->dead)) { g_tabClick = -1; return false; }
  if (g_tabClick >= 0 && g_tabClick != cur) { to = g_tabClick; g_tabClick = -1; dir = 1; return true; }
  g_tabClick = -1;
  if (g_tabStep) { dir = g_tabStep > 0 ? 1 : -1; g_tabStep = 0; to = ((cur + dir) % n + n) % n; return true; }
  if (a.input.textActive) return false;
  bool lb = a.input.pressed(Act::MenuTabLeft), rb = a.input.pressed(Act::MenuTabRight);
  if (lb || rb) { dir = rb ? 1 : -1; to = ((cur + dir) % n + n) % n; return true; }
  return false;
}
bool menuTabsUpdate(App& a, const std::string& current) {
  int cur, to, dir;
  if (!tabsWant(a, current, cur, to, dir)) return false;
  tabGo(a, cur, to, dir);
  return true;
}
// The other tabbed screens (map, journal, skills, spellbook, stable) get the strip and LB / RB from here,
// after the screens have drawn (the inventory does its own: its LB / RB also drive the recipe book).
static const char* tabKeyOfScreen(const std::string& id) {
  if (id == "map") return "map";
  if (id == "journal") return "journal";
  if (id == "guide") return "guide";
  if (id == "stats") return "stats";
  if (id == "tech") return "tech";
  if (id == "galaxy") return "galaxy";   // (the galaxy map had none: its tablet showed no row of tabs)
  if (id == "spellbook") return "spells";
  if (id == "stable") return "stable";
  if (id == "achievements") return "achievements";
  return nullptr;
}
// ---- the pad's highlight across screens -----------------------------------------------------------------------
// A screen covered by another keeps the item its highlight was on; when it is on top again the highlight goes back
// there (B out of Options lands on "Options...", not the first button: A then did something else). A screen opened
// with the pad that gives itself no highlight gets its first item highlighted, so there is always something to move.
void uiScreenCovered(App& a, Screen* below) {
  (void)a;
  ImGuiContext* c = ImGui::GetCurrentContext();
  Screen::NavKeep& k = below->navKeep;
  k = Screen::NavKeep();
  if (!c || !c->NavWindow || !c->NavId) return;
  const ImRect r = c->NavWindow->NavRectRel[c->NavLayer];
  k.item = c->NavId; k.window = c->NavWindow->ID; k.ctx = c; k.layer = (int)c->NavLayer;
  k.rect[0] = r.Min.x; k.rect[1] = r.Min.y; k.rect[2] = r.Max.x; k.rect[3] = r.Max.y;
}
void uiScreenUncovered(App& a, Screen* top) { (void)a; if (top->navKeep.item) { top->navKeep.back = true; top->navKeep.tries = 0; } }
static void padNavAfterScreens(App& a) {
  Screen* s = a.topScreen();
  ImGuiContext* c = ImGui::GetCurrentContext();
  if (!s || !c) return;
  ImGuiContext& g = *c;
  // B where there's nothing to back out of (the death screen, the title) hid ImGui's highlight, and the next A only
  // brought it back: with the controller in hand it stays shown
  if (a.input.usingPad() && g.NavId != 0 && !g.NavCursorVisible && g.ActiveId == 0 && g.NavWindow && !(g.NavWindow->Flags & ImGuiWindowFlags_NoFocusOnAppearing))
    ImGui::SetNavCursorVisible(true);
  Screen::NavKeep& k = s->navKeep;
  if (k.back) {
    // (the frame it is drawn again: a screen closed in its own draw (a panel's Done, a chooser's choice) took itself off
    // after the one under it had been passed over that frame, so its window comes back a frame later)
    ImGuiWindow* w = k.ctx == c ? ImGui::FindWindowByID(k.window) : nullptr;
    if (!(w && w->Active) && ++k.tries < 3) return;
    k.back = false; k.tries = 0;
    if (w && w->Active) {
      ImGui::FocusWindow(w);
      ImGui::SetNavID(k.item, (ImGuiNavLayer)k.layer, 0, ImRect(k.rect[0], k.rect[1], k.rect[2], k.rect[3]));
      g.NavInitRequest = false; g.NavInitResult.ID = 0;   // (the window coming back asked for its first item: not that)
      if (a.input.usingPad()) { g.NavCursorVisible = true; g.NavHighlightItemUnderNav = true; }
    }
    return;
  }
  // (from its third frame, a screen that focuses something itself has done so by then; for its first three seconds:
  // some show their buttons a moment late, the death screen's Respawn)
  if (a.frame < s->openedFrame + 2 || a.frame > s->openedFrame + 180 || !a.input.usingPad() || g.ActiveId != 0) return;
  if (g.NavId != 0) {   // ImGui put its highlight on the first item but isn't showing it: show it
    if (a.frame == s->openedFrame + 2 && !g.NavCursorVisible && g.NavWindow && !(g.NavWindow->Flags & ImGuiWindowFlags_NoFocusOnAppearing)) ImGui::SetNavCursorVisible(true);
    return;
  }
  if (g.NavMoveSubmitted || g.NavMoveScoringItems || g.NavInitRequest) return;
  auto hasItems = [&](ImGuiWindow* root) {   // it (or a child in it) laid out something the pad can reach
    for (ImGuiWindow* w : g.Windows) if (w->Active && w->RootWindow == root && w->DC.NavLayersActiveMask) return true;
    return false;
  };
  for (int i = g.Windows.Size - 1; i >= 0; i--) {   // the topmost menu window that the pad can move in
    ImGuiWindow* w = g.Windows[i];
    if (!w->Active || w->Hidden || (w->Flags & (ImGuiWindowFlags_ChildWindow | ImGuiWindowFlags_Tooltip | ImGuiWindowFlags_NoNavFocus | ImGuiWindowFlags_NoNavInputs | ImGuiWindowFlags_NoInputs))) continue;
    if (!hasItems(w) || (w->Flags & ImGuiWindowFlags_NoFocusOnAppearing)) continue;   // (a side window, e.g. a search over a screen that moves its own cursor)
    ImGui::FocusWindow(w);
    ImGui::NavInitWindow(w, true);
    ImGui::SetNavCursorVisible(true);
    break;
  }
}

void uiAfterScreens(App& a) {
  padNavAfterScreens(a);
  Screen* s = a.topScreen();
  if (!s || !a.session || !a.session->player) return;
  const char* key = tabKeyOfScreen(s->id());
  if (!key) return;
  menuTabsDraw(a, key);
  // one LB/RB press = one tab: the screen a switch opens must not see the same press again
  // (a switch made from the inventory's own update counts too: it used to skip a tab, Q from the inventory landing two over)
  if (a.frame <= g_tabSwitchFrame + 2) return;
  int cur, to, dir;
  if (tabsWant(a, key, cur, to, dir)) {
    g_tabSwitchFrame = a.frame;
    if (a.session && a.session->player) a.session->player->bookDir = (i8)(dir < 0 ? -1 : 1);   // (the journal's page turns that way)
    uiDefer([s, cur, to, dir](App& a2) { if (a2.topScreen() == s) tabGo(a2, cur, to, dir); });
  }
}
// each tab's picture on the tablet's strip (an item's icon)
static std::string tabIcon(const std::string& key) {
  struct E { const char* key; const char* icons[3]; };
  static const E M[] = {
    {"inventory", {"chest", nullptr, nullptr}}, {"stats", {"iron_chestplate", nullptr, nullptr}}, {"tech", {"tech_dash", "redstone", nullptr}},
    {"stable", {"lead", nullptr, nullptr}}, {"guide", {"crafting_table", nullptr, nullptr}}, {"map", {"filled_map", "map", "compass"}},
    {"journal", {"writable_book", "book", nullptr}}, {"spells", {"enchanted_book", "book", nullptr}}, {"achievements", {"gold_ingot", "emerald", nullptr}}};
  for (const E& e : M) if (key == e.key) for (const char* i : e.icons) if (i && reg().item(i)) return i;
  return "book";
}
// on the tablet: the tabs along the top of its glass, each its picture on a slanted key, the open one lit; LB and RB at
// the ends (a click on one opens it)
static void glassTabs(App& a, const std::string& current, ImVec2 o, ImVec2 b) {
  using namespace ui;
  auto& v = tabs();
  const float bw = b.x - o.x, k = bw / 292.f, z = Z();
  ImDrawList* dl = bookUiDrawing() ? ImGui::GetForegroundDrawList() : ImGui::GetForegroundDrawList();
  const float h = 12 * k, w = 22 * k, gap = 2.2f * k, skew = 2.5f * k;
  const float total = v.size() * w + (v.size() - 1) * gap;
  const float mid = (o.x + b.x) * 0.5f - (a.session && a.session->player ? walletChipWidth(h) * 0.5f + 4 * k : 0.f);   // (room for the bank's readout at the right: ui/wallet_ui.h)
  float x = std::round(mid - total * 0.5f);
  const float y = std::round(o.y + 4 * k);
  const ImVec2 m = ImGui::GetIO().MousePos;
  std::string curName;
  for (size_t i = 0; i < v.size(); i++) {
    const bool on = v[i].key == current, off = v[i].can && !v[i].can(a);
    const ImVec2 p[4] = {ImVec2(x + skew, y), ImVec2(x + w + skew, y), ImVec2(x + w - skew, y + h), ImVec2(x - skew, y + h)};
    const bool hot = m.x >= x && m.x < x + w && m.y >= y && m.y < y + h;
    // each key glows: the open one bright, lit through; the others a cyan line with a soft glow round it
    const ImU32 glow = on ? IM_COL32(90, 200, 255, 70) : IM_COL32(90, 190, 255, off ? 10 : hot ? 46 : 26);
    dl->AddPolyline(p, 4, glow, ImDrawFlags_Closed, std::max(2.f, (on ? 3.2f : 2.2f) * k));
    dl->AddPolyline(p, 4, (glow & ~IM_COL32_A_MASK) | ((ImU32)((glow >> IM_COL32_A_SHIFT) * 2) << IM_COL32_A_SHIFT), ImDrawFlags_Closed, std::max(1.5f, (on ? 1.8f : 1.2f) * k));
    dl->AddConvexPolyFilled(p, 4, on ? IM_COL32(40, 150, 240, 235) : hot ? IM_COL32(110, 200, 255, 90) : IM_COL32(90, 170, 240, 46));
    if (on) { const ImVec2 hi[4] = {p[0], p[1], ImVec2((p[1].x + p[2].x) * 0.5f, (p[1].y + p[2].y) * 0.5f), ImVec2((p[0].x + p[3].x) * 0.5f, (p[0].y + p[3].y) * 0.5f)}; dl->AddConvexPolyFilled(hi, 4, IM_COL32(170, 230, 255, 60)); }
    dl->AddPolyline(p, 4, on ? IM_COL32(230, 250, 255, 255) : IM_COL32(150, 220, 255, off ? 70 : 190), ImDrawFlags_Closed, std::max(1.f, (on ? 1.0f : 0.7f) * k));
    const float is = h * 0.8f;
    drawIcon(dl, tabIcon(v[i].key), ImVec2(std::round(x + (w - is) * 0.5f), std::round(y + (h - is) * 0.5f)), is, off ? 0.35f : on || hot ? 1.f : 0.8f);
    if (on) { curName = v[i].name; dl->AddRectFilled(ImVec2(x + w * 0.3f, y + h + 1.2f * k), ImVec2(x + w * 0.7f, y + h + 1.9f * k), IM_COL32(255, 206, 110, 230)); }
    if (hot && ImGui::IsMouseClicked(0)) g_tabClick = (int)i;
    if (hot && !bookUiScreenTip(v[i].name)) glassTip(v[i].name.c_str(), ImVec2(x - skew, y), ImVec2(x + w + skew, y + h + 2.f * k));   // (under the row of tabs, never over it)
    bookUiNoteRect("tab", (int)i, ImVec2(x, y), ImVec2(x + w, y + h));
    x += w + gap;
  }
  // LB / RB (Q / E) at the ends
  const bool kb = !a.input.usingPad();
  const bool eShuts = current == "inventory" && a.input.sharesKey(Act::Inventory, Act::MenuTabRight);
  const char* lbT = kb ? "Q" : "LB"; const char* rbT = kb ? (eShuts ? "" : "E") : "RB";
  const float sc = h * 0.55f / z / fontPx(F_SMALL);
  const ImVec2 ls = textSize(F_SMALL, lbT, 0, sc);
  text(dl, F_SMALL, ImVec2(std::round(mid - total * 0.5f - ls.x - 4 * k), std::round(y + (h - ls.y) * 0.5f)), IM_COL32(150, 215, 255, 200), lbT, 0, sc);
  if (*rbT) text(dl, F_SMALL, ImVec2(std::round(mid + total * 0.5f + 4 * k), std::round(y + (h - ls.y) * 0.5f)), IM_COL32(150, 215, 255, 200), rbT, 0, sc);
  (void)curName;
  if (a.session && a.session->player) drawWalletChip(dl, std::round(b.x - 8 * k), y, h, *a.session->player);   // your bank account (ui/wallet_ui.h)
}

void menuTabsDraw(App& a, const std::string& current) {
  ui::padHint(4, 5, "Tabs");   // (the controller hints bar: LB / RB switch these tabs)
  auto& v = tabs(); if (v.size() < 2) return;
  {   // on the tablet: along the top of its glass (held or over the world)
    ImVec2 o, b;
    if (ui::tabletMenus() && ui::lastSpreadRect(o, b)) { glassTabs(a, current, o, b); return; }
  }
  if (bookUiDrawing()) return;   // (in the journal the menus are its pages: Q / E, LB / RB turn them; no strip of tabs)
  using namespace ui;
  float z = Z();
  ImDrawList* dl = ImGui::GetForegroundDrawList();
  // .menu-tabs: top centre, LB · tabs · RB, 600 13px
  std::vector<float> w; float total = 0, gap = 4 * z;
  auto pill = [&](const char* t, float padX) { return textSize(F_MID, t).x + padX * 2; };
  // Q / E on a keyboard (the inventory's E shuts it instead, so only Q shows there), LB / RB on a pad
  bool kb = !a.input.usingPad();
  bool eShuts = current == "inventory" && a.input.sharesKey(Act::Inventory, Act::MenuTabRight);
  const char* lbT = kb ? "Q" : "LB"; const char* rbT = kb ? (eShuts ? "" : "E") : "RB";
  float lbw = pill(lbT, 7 * z), rbw = *rbT ? pill(rbT, 7 * z) : 0;
  for (auto& t : v) { w.push_back(pill(t.name.c_str(), 10 * z)); total += w.back() + gap; }
  total += lbw + rbw + gap * (*rbT ? 1 : 0);
  float x = std::round(a.width * 0.5f - total * 0.5f), y = 6 * z, h = textSize(F_MID, "Ag").y + 10 * z;
  auto drawPill = [&](const char* t, float wpx, ImU32 bg, ImU32 border, ImU32 fg, float hh, float r) {
    ImVec2 p0(x, y + (h - hh) * 0.5f), p1(x + wpx, y + (h + hh) * 0.5f);
    dl->AddRectFilled(p0, p1, bg, r); if (border) dl->AddRect(p0, p1, border, r);
    ImVec2 ts = textSize(F_MID, t); text(dl, F_MID, ImVec2(p0.x + (wpx - ts.x) * 0.5f, p0.y + (p1.y - p0.y - ts.y) * 0.5f), fg, t);
    // (not IsMouseHoveringRect: after the screens' windows have ended, the current window is ImGui's little "Debug"
    // window and that call clips to it, so a click on the strip never counted on the map / journal / skills / ... tabs)
    ImVec2 m = ImGui::GetIO().MousePos;
    bool hit = ImGui::IsMouseClicked(0) && m.x >= p0.x && m.x < p1.x && m.y >= p0.y && m.y < p1.y;
    x += wpx + gap; return hit;
  };
  drawPill(lbT, lbw, col::rgb(0x333333), 0, col::white, h - 4 * z, 5 * z);
  for (size_t i = 0; i < v.size(); i++) {
    bool on = v[i].key == current, off = v[i].can && !v[i].can(a);
    ImU32 bg = on ? col::rgb(0xc9a24a) : col::rgb(0x140e08, 217), br = on ? col::rgb(0xf0d58a) : col::rgb(0x6b5a3a), fg = on ? col::rgb(0x1a1208) : col::rgb(0xd8c9a8);
    if (off) { bg = withAlpha(bg, 0.45f); br = withAlpha(br, 0.45f); fg = withAlpha(fg, 0.45f); }
    if (drawPill(v[i].name.c_str(), w[i], bg, br, fg, h, 6 * z)) g_tabClick = (int)i;
  }
  if (*rbT) drawPill(rbT, rbw, col::rgb(0x333333), 0, col::white, h - 4 * z, 5 * z);
}

} // namespace dq
