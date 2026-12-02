// tools/test_ship_kit.cpp — the ship block kit (data/space/ship_kit.json, made by tools/port/ship_kit.py): every piece a
// block and an item with a recipe, its faces the kit's own pictures (never stone or wood), its glow really glowing (the
// tile emissive mask), its model a real shape, the hull panel varied by where it stands, and the old ship blocks still
// loading so worlds made before keep theirs. No GL: the registry and the tiles as loaded.
#include "core/init.h"
#include "core/registry.h"
#include "assets/tileset.h"
#include "assets/pack_models.h"
#include "sim/rooms.h"
#include <cstdio>
#include <set>
#include <string>

using namespace dq;
static int passes = 0, fails = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }

int main(int argc, char** argv) {
  CoreOptions co; co.server = true; co.userDirOverride = "build/scratch/dq-test-ship-kit";
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) co.userDirOverride = argv[++i];
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  const Registry& R = reg();

  // worlds made before the kit keep their ship blocks
  for (const char* k : {"hull_plate", "armoured_hull_plate", "hull_glass", "deck_plate", "wall_panel", "pipe_panel", "strip_light",
                        "status_lamp_green", "status_lamp_amber", "status_lamp_red", "hull_plate_red", "ship_computer", "computer_monitor",
                        "computer_keyboard", "refinery", "fuel_tank", "med_bay", "life_support", "suit_bench", "ship_keel"})
    check(R.blockIds.count(k) > 0, std::string("the old ship block still loads: ") + k);

  auto mj = readJson(dataDir() / "space" / "ship_kit.json");
  check(mj.has_value() && mj->contains("pieces"), "data/space/ship_kit.json lists the kit");
  if (!mj || !mj->contains("pieces")) { printf("%d passed, %d failed\n", passes, fails); return 1; }
  const json& P = (*mj)["pieces"];
  check(P.size() >= 57, "the kit lists at least 57 pieces (" + std::to_string(P.size()) + ")");

  std::unordered_map<int, std::string> tileName;
  for (auto& [n, t] : R.tileIndex) tileName[t] = n;
  std::set<std::string> made;
  for (auto& r : R.recipes) made.insert(r.out);
  auto shapes = readJson(dataDir() / "shapes.json");

  TileSet ts;
  const bool tilesOk = loadBuiltinTiles(ts);
  check(tilesOk, "the built-in tiles load");
  auto glowPixels = [&](int t) {
    if (!tilesOk || t < 0 || t >= ts.count || ts.emissive.size() < (size_t)(t + 1) * ts.size * ts.size) return 0;
    int n = 0; const u8* e = ts.emissive.data() + (size_t)t * ts.size * ts.size;
    for (int i = 0; i < ts.size * ts.size; i++) n += e[i] > 0;
    return n;
  };

  for (const json& p : P) {
    const std::string k = p.value("key", std::string());
    const BlockId id = R.blockId(k);
    check(id != 0 && R.block(id).key == k, k + ": a block");
    check(R.item(k) != nullptr, k + ": an item");
    check(made.count(k) > 0, k + ": has a recipe");
    if (!id) continue;
    const BlockDef& B = R.block(id);
    bool kitFaces = true; std::string bad;
    for (int f = 0; f < 6 && f < (int)B.faces.size(); f++) {
      auto it = tileName.find(B.faces[f]);
      const std::string n = it == tileName.end() ? "?" : it->second;
      if (n.rfind("sk_", 0) != 0) { kitFaces = false; bad = n; }
    }
    if (p.value("model", json()).is_null()) check(kitFaces, k + ": every face is a kit picture" + (kitFaces ? "" : " (" + bad + ")"));
    if (p.value("glow", false)) {
      int most = 0;
      for (int f = 0; f < 6 && f < (int)B.faces.size(); f++) most = std::max(most, glowPixels(B.faces[f]));
      check(most >= 16, k + ": its strip or screen glows in the dark (" + std::to_string(most) + " glowing pixels)");
    }
    if (p.contains("model") && p["model"].is_string()) {
      const std::string m = p["model"];
      check(shapes && (*shapes)["shapes"].contains(m) && B.str("shape") == m, k + ": drawn from its model " + m);
    }
    if (p.value("container", 0) > 0) check(B.num("container") == p.value("container", 0), k + ": holds " + std::to_string(p.value("container", 0)));
    if (p.value("seat", 0) > 0) check(B.num("seat") > 0, k + ": can be sat in");
  }

  // what seals: the kit's glass and walls, its doors and hatches shut; open, they let the air out (sim/rooms.h)
  auto seals = [&](const char* k, u8 meta, u8 lowerMeta) { const BlockId b = R.blockId(k); return b != 0 && blockSealsAir(b, meta, lowerMeta); };
  for (const char* k : {"sk_framed_glass", "sk_strut", "sk_strut_diag", "sk_porthole", "sk_hull_panel", "sk_carbon_deck"})
    check(seals(k, 0, 0), std::string(k) + ": seals a room");
  for (const char* k : {"sk_bulkhead_door", "sk_airlock_door"}) {
    check(seals(k, 0, 0), std::string(k) + ": seals the room shut");
    check(R.blockId(k) != 0 && !blockSealsAir(R.blockId(k), 0, 4), std::string(k) + ": lets the air out open");
    const BlockId d = R.blockId(k);
    const int up = d ? (int)R.block(d).num("upperTile", -1) : -1;
    auto it = tileName.find(up);
    check(d && it != tileName.end() && it->second.rfind("sk_", 0) == 0, std::string(k) + ": its upper half is a kit picture");
    const ItemDef* item = R.item(k);
    check(item && item->icon.rfind("sk_", 0) == 0 && R.tile(item->icon) >= 0, std::string(k) + ": its own item picture");
  }
  check(seals("sk_floor_hatch", 0, 0) && !seals("sk_floor_hatch", 4, 0), "sk_floor_hatch: seals shut, open lets the air by");
  for (const char* k : {"sk_ceiling_light", "sk_wall_lamp", "sk_emergency_beacon", "sk_nav_light_red", "sk_nav_light_green"}) {
    const BlockId b = R.blockId(k);
    check(b && R.block(b).num("light") > 0, std::string(k) + ": gives light");
  }

  // seats: the captain's seat is the helm; crew seats, jump seats and stools seat you (sim/build.cpp FURN_SEAT)
  for (const char* k : {"sk_captain_seat", "sk_crew_seat", "sk_jump_seat", "sk_stool"}) {
    const BlockId b = R.blockId(k);
    const std::string f = b ? R.block(b).str("furniture") : "";
    check(b && (f == "chair" || f == "stool" || f == "bench"), std::string(k) + ": a seat you sit in");
  }
  check(R.blockId("sk_captain_seat") && R.block(R.blockId("sk_captain_seat")).has("helm"), "the captain's seat is the helm");
  check(R.blockId("sk_crew_seat") && !R.block(R.blockId("sk_crew_seat")).has("helm"), "a crew seat is not the helm");

  // living and storage: lockers and crates hold 27, the bunk is a one-block bed, the galley counter is a crafting table
  for (const char* k : {"sk_kit_locker", "sk_cargo_crate", "sk_bulk_crate"}) {
    const BlockId b = R.blockId(k);
    check(b && R.block(b).num("container") == 27, std::string(k) + ": holds 27");
  }
  {   // a bunk bed: two blocks long like a bed, and a second berth over it (placed with it, broken with it)
    const BlockId b = R.blockId("sk_bunk"), t = R.blockId(R.blockId("sk_bunk") ? R.block(R.blockId("sk_bunk")).str("bunkTop") : std::string("-"));
    check(b && R.block(b).has("bed") && R.tShape[b] == ShapeKind::Bed, "sk_bunk: a bed two blocks long");
    check(t && R.block(t).has("bed") && R.tShape[t] == ShapeKind::Bed && R.block(t).str("bunkBase") == "sk_bunk", "sk_bunk: its upper berth is a bed too");
  }
  { const BlockId b = R.blockId("sk_galley_counter"); check(b && R.block(b).has("table"), "sk_galley_counter: works as a crafting table"); }

  // screens: the decorative ones animate (data/tile_anims.json, 4 frames or more), the live ones show the ship's state
  // (render/ship_screens_layer.cpp), holo panels and the star table draw their holograms (render/holo_layer.cpp)
  {
    auto anims = readJson(dataDir() / "tile_anims.json");
    std::unordered_map<std::string, int> frames;
    if (anims && anims->contains("anims")) for (auto& a : (*anims)["anims"]) frames[a.value("tile", std::string())] = a.value("frames", 0);
    int animated = 0;
    for (const json& p : P) if (p.contains("anim") && p["anim"].is_string()) {
      animated++;
      const std::string t = p["anim"];
      check(frames.count(t) && frames[t] >= 4, p.value("key", std::string()) + ": its screen " + t + " animates (" + std::to_string(frames.count(t) ? frames[t] : 0) + " frames)");
    }
    check(animated >= 3, "at least three kit screens animate (" + std::to_string(animated) + ")");
  }
  for (const char* k : {"sk_status_screen", "sk_power_board"}) {
    const BlockId b = R.blockId(k);
    check(b && !R.block(b).str("shipScreen").empty(), std::string(k) + ": a live screen of the ship's state");
  }
  for (const char* k : {"sk_holo_panel", "sk_star_table"}) {
    const BlockId b = R.blockId(k);
    check(b && !R.block(b).str("holo").empty(), std::string(k) + ": draws a hologram");
  }

  // the ship's machines wear the kit's pictures (none of the borrowed crafter, observer, cartography table or sea lantern
  // looks), and keep what they do
  const std::pair<const char*, const char*> MACHINES[] = {{"fabricator", "fabricator"}, {"breaker_panel", "rs"}, {"fuel_tank", "fuelTank"},
    {"teleporter_pad", "teleporter"}, {"refinery", "refiner"}, {"life_support", "lifeSupport"}, {"suit_bench", "suitBench"}, {"med_bay", "medBay"},
    {"nav_table", "navTable"}, {"status_lamp_green", nullptr}, {"status_lamp_amber", nullptr}, {"status_lamp_red", nullptr}};
  for (auto& [k, flag] : MACHINES) {
    const BlockId b = R.blockId(k);
    if (!b) { check(false, std::string(k) + ": a block"); continue; }
    const BlockDef& B = R.block(b);
    std::string bad;
    for (int f = 0; f < 6; f++) { auto it = tileName.find(B.faces[f]); const std::string n = it == tileName.end() ? "?" : it->second; if (n.rfind("sk_", 0) != 0) bad = n; }
    if (B.props.contains("f6") && B.props["f6"].is_object())
      for (auto& [fk, fv] : B.props["f6"].items()) if (fv.is_number()) { auto it = tileName.find(fv.get<int>()); const std::string n = it == tileName.end() ? "?" : it->second; if (n.rfind("sk_", 0) != 0) bad = n + " (" + fk + ")"; }
    check(bad.empty(), std::string(k) + ": wears the kit's pictures" + (bad.empty() ? "" : " (not " + bad + ")"));
    if (flag) check(B.has(flag), std::string(k) + ": still " + flag);
  }
  {   // the refinery is worked by hand now (sim/refiner.h): three hoppers and a tray, no furnace screen, drawn as its low-poly unit
    const BlockId b = R.blockId("refinery");
    const BlockDef* B = b ? &R.block(b) : nullptr;
    const bool three = B && B->props.contains("refiner") && B->props["refiner"].is_number_integer() && B->props["refiner"].get<int>() == 3;
    check(three && !B->has("furnace") && B->str("lowpoly") == "refinery_unit", "refinery: a hands-on refiner with three hoppers, never a furnace's screen, its low-poly unit");
  }

  // the hull panel is not one picture repeated: it picks among its looks by where it stands (assets/pack_models.h)
  const int hp = R.tile("sk_hull_panel");
  const TileVariants* tv = hp >= 0 ? tileVariants(hp) : nullptr;
  check(tv && tv->tiles.size() >= 3, "the hull panel has at least three looks picked by position");
  // the lit strips are dark-recessed on a dark panel: most of the picture is the hull's greys, not the accent (80/15/5)
  if (tilesOk) for (const char* k : {"sk_lit_amber", "sk_lit_azure"}) {
    const int t = R.tile(k);
    if (t < 0) { check(false, std::string(k) + ": a picture"); continue; }
    int lit = glowPixels(t);
    check(lit >= 32 && lit <= 32 * 8, std::string(k) + ": a strip, not a lit block (" + std::to_string(lit) + " of 1024 pixels glow)");
  }

  printf("%d passed, %d failed\n", passes, fails);
  return fails ? 1 : 0;
}
