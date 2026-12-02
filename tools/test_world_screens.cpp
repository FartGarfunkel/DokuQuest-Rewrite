// tools/test_world_screens.cpp — screens used where they stand (ui/touch_screen.h, ui/screen_apps.h): where a line of
// sight meets a screen's face (its spot on the picture), the screens of the ship's props placed in their cells, which
// button is under a point, the pad's step between buttons, and the apps' own buttons pressed (the ship computer's tabs
// switch its app; the helm's destinations choose). Also the containers' moving parts (a crate's lid, a locker's doors:
// assets/prop_lowpoly.h). No GL.
#include "core/init.h"
#include "core/registry.h"
#include "assets/tileset.h"
#include "assets/item_models.h"
#include "assets/prop_lowpoly.h"
#include "ui/touch_screen.h"
#include "ui/screen_apps.h"
#include "sim/fabricator.h"
#include "sim/prop_store.h"
#include "sim/chest_work.h"
#include "sim/player.h"
#include "world/world.h"
#include "world/chunk.h"
#include <thread>
#include <chrono>
#include "sim/level.h"
#include "sim/rules.h"
#include "sim/events.h"
#include "common/threadpool.h"
#include "common/fs.h"
#include <cstdio>
#include <cmath>
#include <string>

using namespace dq;
static int passes = 0, fails = 0;
static void check(bool ok, const std::string& what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); (ok ? passes : fails)++; }
static bool near(float a, float b, float e = 1e-3f) { return std::fabs(a - b) <= e; }

int main(int argc, char** argv) {
  // ---- a line of sight onto a face ----
  {
    ScreenFace f; f.c = vec3(0, 1, -2); f.right = vec3(0.2f, 0, 0); f.up = vec3(0, 0.15f, 0);   // facing +z, toward the eye
    vec2 uv; float t = 0;
    check(screenRayHit(f, vec3(0, 1, 0), vec3(0, 0, -1), uv, t) && near(uv.x, 0.5f) && near(uv.y, 0.5f) && near(t, 2.f), "straight on: the middle of the picture, 2 away");
    const vec3 aim = glm::normalize(vec3(0.1f, 0.075f, -2.f));
    check(screenRayHit(f, vec3(0, 1, 0), aim, uv, t) && near(uv.x, 0.75f, 2e-3f) && near(uv.y, 0.25f, 2e-3f), "up and right of the middle: the picture's top right quarter (v from the top)");
    check(!screenRayHit(f, vec3(0, 1, -4), vec3(0, 0, 1), uv, t), "from behind: no touch");
    check(!screenRayHit(f, vec3(0, 1, 0), glm::normalize(vec3(0.5f, 0, -2)), uv, t), "past its edge: a miss");
    check(screenRayHit(f, vec3(0, 1, 0), glm::normalize(vec3(0.25f, 0, -2)), uv, t, 0.3f) && uv.x > 1.f && uv.x < 1.3f, "past its edge within the margin: hit, off the picture");
    check(!screenRayHit(f, vec3(0, 1, 0), vec3(0, 0, 1), uv, t), "looking away: a miss");
    const vec3 p = screenPoint(f, vec2(0.75f, 0.25f));
    check(near(p.x, 0.1f) && near(p.y, 1.075f) && near(p.z, -2.f), "the point at a spot on the picture");
  }
  // ---- buttons under a point ----
  {
    std::vector<TouchButton> B;
    B.push_back({1, vec2(10, 10), vec2(60, 30)});
    B.push_back({2, vec2(40, 20), vec2(90, 40)});   // over the first where they cross
    B.push_back({3, vec2(100, 10), vec2(140, 30), false});
    check(touchHit(B, vec2(20, 15)) == 1, "a point on the first button");
    check(touchHit(B, vec2(50, 25)) == 2, "where two cross: the one laid out last (on top)");
    check(touchHit(B, vec2(120, 20)) == -1, "a button that's off can't be pressed");
    check(touchHit(B, vec2(5, 5)) == -1, "between buttons: none");
    check(touchNearest(B, vec2(35, 20), vec2(1, 0)) == 2, "the pad steps right to the next button that way");
    check(touchNearest(B, vec2(65, 30), vec2(-1, 0)) == 1, "and back left");
    check(touchNearest(B, vec2(65, 30), vec2(0, -1)) == -1 || touchNearest(B, vec2(65, 30), vec2(0, -1)) == 1, "up: only a button above");
  }
  // ---- text always fits its screen (the owner, 2026-12-02: "some text still runs off screens") ----
  {
    TouchUi ui; ui.size = vec2(120, 60); ui.begin();
    ui.text(vec2(6, 6), "A VERY LONG LINE OF SHIP TEXT THAT WOULD RUN OFF", 0xffffff, 2);
    ui.text(vec2(6, 50), "BELOW THE FOOT", 0xffffff);
    bool ok = !ui.texts.empty(); for (const auto& t : ui.texts) ok = ok && t.lo.x >= 0 && t.hi.x <= ui.size.x - ui.edge + 0.01f && t.hi.y <= ui.size.y;
    check(ok && ui.texts.size() == 1, "a big line too wide shrinks and is cut inside the edge; one past the foot isn't drawn");
    const auto L = ui.wrapLines("NEEDS FOCUS LENS (FROM THE WRECK 398 BLOCKS SOUTH-EAST OF WHERE YOU FIRST CAME DOWN)", 100);
    bool fits = L.size() >= 4; for (const auto& l : L) fits = fits && ui.textWidth(l) <= 100;
    check(fits, "a long line wraps at its words into lines that each fit (" + std::to_string(L.size()) + " lines)");
    const auto W = ui.wrapLines("SUPERCALIFRAGILISTICEXPIALIDOCIOUS", 70);
    bool fitsW = W.size() >= 2; for (const auto& l : W) fitsW = fitsW && ui.textWidth(l) <= 70;
    check(fitsW, "a word longer than the line is broken");
  }
  // ---- the props' screens in their cells (the registry's blocks and the kit's models) ----
  CoreOptions co; co.server = true; co.userDirOverride = "build/scratch/dq-test-wscreens";
  for (int i = 1; i < argc; i++) if (std::string(argv[i]) == "--userdir" && i + 1 < argc) co.userDirOverride = argv[++i];
  if (!initCore(co)) { printf("FAIL initCore\n"); return 1; }
  {
    const auto& S = propScreens("crt_monitor");
    check(S.size() == 1, "the tube monitor has one screen");
    if (!S.empty()) {
      for (int meta = 0; meta < 4; meta++) {
        const mat4 cell = propCellMatrix(nullptr, 0, (u8)meta);
        const ScreenFace f = screenFaceOf(cell, S[0].c, S[0].right, S[0].up);
        static const vec3 FRONT[4] = {vec3(0, 0, 1), vec3(-1, 0, 0), vec3(0, 0, -1), vec3(1, 0, 0)};   // (its back toward -z, +x, +z, -x: you stand on the other side)
        const vec3 n = screenNormal(f);
        check(glm::dot(n, FRONT[meta]) > 0.95f, "the monitor's face turned with its block (meta " + std::to_string(meta) + ")");
        const vec3 eye = f.c + FRONT[meta] * 1.2f + vec3(0, 0.1f, 0);
        vec2 uv; float t;
        check(screenRayHit(f, eye, glm::normalize(f.c - eye), uv, t) && near(uv.x, 0.5f, 1e-2f) && near(uv.y, 0.5f, 1e-2f), "looked at from in front, its middle (meta " + std::to_string(meta) + ")");
        // the picture's left is the screen's left as you face it
        const vec3 leftPt = screenPoint(f, vec2(0.1f, 0.5f));
        const vec3 rightOfView = glm::normalize(glm::cross(-FRONT[meta], vec3(0, 1, 0)));
        check(glm::dot(leftPt - f.c, rightOfView) < 0, "the picture's left on your left (meta " + std::to_string(meta) + ")");
      }
    }
    check(propScreens("helm_console").size() == 3, "the helm console has three screens");
    check(propScreens("burnt_panel").size() == 1 && propScreens("burnt_panel")[0].kind == 9, "a burnt-out panel has its readout (kind 9: the repair it wants)");
    { vec3 lo, hi; propBounds("burnt_panel", lo, hi); const auto& b = propScreens("burnt_panel")[0]; check(b.c.x + glm::length(b.right) <= hi.x && b.c.y - glm::length(b.up) >= lo.y, "its readout within its cell"); }
  }
  // ---- the apps' buttons pressed ----
  {
    TouchUi ui; ui.size = vec2(312, 239);
    ScreenState st; st.kind = SiteKind::Computer;
    AppCtx c;   // (no world: the apps draw what they can)
    ui.begin();
    drawScreenApp(ui, st, c);
    int tabs = 0; TouchButton second{};
    for (const TouchButton& b : ui.buttons) if (b.id >= TAB_ID && b.id < TAB_ID + 16) { if (++tabs == 2) second = b; }
    check(tabs == (int)siteApps(SiteKind::Computer).size() && tabs >= 4, "the ship computer shows a tab for each of its apps (" + std::to_string(tabs) + ")");
    const int before = st.app;
    ui.begin(); ui.ptr = (second.lo + second.hi) * 0.5f; ui.tap = true;
    drawScreenApp(ui, st, c);
    check(st.app == 1 && before == 0, "a tap on the second tab switches the computer to its second app");
    check(ui.tapped == second.id, "the tap landed on that tab's button");
    check(ui.flashId == second.id, "the pressed button lights up");
    ui.begin(); ui.ptr = vec2(-1); ui.tap = true;
    drawScreenApp(ui, st, c);
    check(st.app == 1 && ui.tapped == -1, "a tap with the pointer off the screen presses nothing");
    // switching apps with the bumpers
    screenAppStep(st, 1); check(st.app == 2, "RB: the next app");
    screenAppStep(st, -1); screenAppStep(st, -1); screenAppStep(st, -1);
    check(st.app == (int)siteApps(SiteKind::Computer).size() - 1, "LB wraps round to the last app");
  }
  {
    // every kind of screen lays out without a world and names its apps
    for (int k = 0; k < (int)SiteKind::Count; k++) {
      TouchUi ui; ui.size = vec2(300, 200); ScreenState st; st.kind = (SiteKind)k; AppCtx c;
      ui.begin(); drawScreenApp(ui, st, c);
      check(!siteApps(st.kind).empty(), std::string("screen kind ") + siteKindName(st.kind) + " has apps");
    }
  }
  // ---- the containers' moving parts ----
  {
    TileSet ts;
    check(loadBuiltinTiles(ts), "the built-in tiles load");
    for (const char* n : {"cargo_crate", "wood_crate", "container_teal", "kit_locker"}) {
      const PropOpening* o = propOpening(n);
      check(o != nullptr, std::string(n) + ": opens");
      if (!o) continue;
      VoxelModel whole, base;
      check(buildProp(n, ts, whole) && buildProp(std::string(n) + "@base", ts, base) && !base.data.verts.empty(), std::string(n) + ": its open body builds");
      for (int i = 0; i < o->parts; i++) {
        VoxelModel part;
        check(buildProp(std::string(n) + "@part" + std::to_string(i), ts, part) && !part.data.verts.empty(), std::string(n) + ": its moving part " + std::to_string(i) + " builds");
      }
      check(propKey(std::string("prop:") + n + "@base"), std::string(n) + ": its part's model key is a prop's");
    }
  }
  // ---- the fabricator prints on real seconds (sim/fabricator.h): the day's own clock runs at a sixth of that in the day
  // and stops with the day-night cycle off, which left a print never done
  {
    ThreadPool pool(1); EventBus bus;
    LevelInfo li; li.name = "FabClock"; li.seedText = "fab";
    auto lvp = Level::create(userSub("saves"), li, &pool, &bus);
    Level& L = *lvp;
    L.info.time = DAY_LEN * 0.1;   // (the middle of a long day)
    const double c0 = fabClock(L);
    for (int i = 0; i < 90; i++) L.tick(TICK_DT);
    check(std::fabs(fabClock(L) - c0 - 3.0) < 0.05, "in the day, 3 s of ticks are 3 s on the fabricator's clock (" + std::to_string(fabClock(L) - c0) + ")");
    L.info.rules["daylightCycle"] = false;
    const double c1 = fabClock(L), t1 = L.info.time;
    for (int i = 0; i < 90; i++) L.tick(TICK_DT);
    check(L.info.time == t1 && std::fabs(fabClock(L) - c1 - 3.0) < 0.05, "with the day stopped the fabricator's clock still runs");
  }
  // ---- crates, containers and lockers open where they stand and are worked by hand (the owner: no menus in the world;
  // sim/prop_store.h, sim/chest_work.h): every kind found, its lid or doors cut from its model, its 27 lying inside it, each
  // reached by a look at it, one put in by hand and taken back out, its lid's opening kept in its meta beside its turn
  {
    struct NoFx : LevelFx {} fx;
    ThreadPool pool(1); EventBus bus;
    LevelInfo li; li.name = "Crates"; li.seedText = "crates";
    auto lvp = Level::create(userSub("saves"), li, &pool, &bus);
    Level& L = *lvp; L.fx = &fx;
    World& w = L.world(REALM_MAIN);
    const int Y = dimBase(DIM_OVERWORLD) + 240;   // (up in the open sky over the land)
    auto pl = std::make_unique<Player>(); pl->name = "Hands"; pl->pos = vec3(8.5f, Y + 1, 10.5f);
    Player& P = *static_cast<Player*>(L.spawn(std::move(pl)));
    for (double t0 = nowSeconds(); !w.chunk(DIM_OVERWORLD, 0, 0) && nowSeconds() - t0 < 90;) {   // (its chunk made)
      w.stream({{P.pos, 1, false}}, 20);
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    check(w.chunk(DIM_OVERWORLD, 0, 0) != nullptr, "the land there made");
    const Registry& R = reg();
    std::vector<std::string> kinds;   // (every block that holds things and is drawn as a prop)
    for (size_t i = 1; i < R.blocks.size(); i++) if (R.blocks[i].has("container") && !R.blocks[i].str("lowpoly").empty()) kinds.push_back(R.blocks[i].key);
    std::string names; for (auto& k : kinds) names += " " + k;
    check(kinds.size() >= 7, "the crates, containers and lockers drawn low-poly that hold things:" + names);
    check(R.block(R.blockId("sk_bulk_crate")).str("lowpoly") == "bulk_crate", "the bulk crate is a low-poly crate too (no cube that opens a screen)");
    const ivec3 at(8, Y, 8);
    for (const std::string& k : kinds) {
      const std::string prop = R.block(R.blockId(k)).str("lowpoly");
      check(propStore(prop) && propOpening(prop), k + ": opens where it stands (its lid or doors cut, where its things lie)");
      int good = 0;
      std::string why;
      for (int meta = 0; meta < 4; meta++) {
        w.setBlock(at.x, at.y, at.z, R.blockId(k), (u8)meta);
        const PropStore* ps = propStoreAt(w, at);
        ivec3 hs[2];
        if (!ps || chestHalves(w, at, hs) != 1 || chestSlotsPerHalf(w, at) != ps->rows * ps->cols || !chestHasLid(w, at)) { why += " not a store"; continue; }
        const mat4 a = propStoreMatrix(w, at), b = propCellMatrix(nullptr, 0, (u8)meta);   // (where the slots are is where it's drawn)
        bool same = true; for (int c = 0; c < 4; c++) for (int r = 0; r < 4; r++) same = same && std::fabs(a[c][r] - b[c][r]) < 1e-5f;
        const vec3 front = chestFront(w, at), right(front.z, 0, -front.x);
        int inside = 0, reach = 0;
        const int n = chestSlotsPerHalf(w, at);
        for (int i = 0; i < n; i++) {
          const vec3 c = chestSlotCenter(w, at, i), aim = chestSlotAim(w, at, i);
          if (c.x > at.x && c.x < at.x + 1 && c.z > at.z && c.z < at.z + 1 && c.y > at.y && c.y < at.y + 1) inside++;
          const vec3 eye = vec3(at) + vec3(0.5f, 0, 0.5f) + front * 1.6f + vec3(0, 1.62f, 0);   // (stood before it, looking at it)
          if (chestSlotAtRay(w, at, eye, glm::normalize(aim - eye)) == i) reach++;
        }
        const bool lr = glm::dot(chestSlotCenter(w, at, 8) - chestSlotCenter(w, at, 0), right) > 0;   // (left to right as you face it)
        const vec3 eye = vec3(at) + vec3(0.5f, 0, 0.5f) + front * 1.6f + vec3(0, 1.62f, 0);
        const bool missSide = chestSlotAtRay(w, at, eye + right * 3.f, glm::normalize(vec3(at) + vec3(0.5f, 0.3f, 0.5f) + right * 0.5f - (eye + right * 3.f))) < 0;   // (its side: no slot, so a use there shuts it)
        if (same && inside == n && reach == n && lr && missSide) good++;
        else why += " meta " + std::to_string(meta) + ": " + (same ? "" : "drawn elsewhere ") + std::to_string(inside) + " in, " + std::to_string(reach) + " reached" + (lr ? "" : ", right to left") + (missSide ? "" : ", its side reaches in");
      }
      check(good == 4, k + ": its slots lie in it, left to right, each reached by a look at it, turned all four ways" + why);
    }
    // worked by hand (the hands-on way: sim/controller.cpp): its lid up, one put in at a spot, taken back out into the bag
    w.setBlock(at.x, at.y, at.z, R.blockId("sk_cargo_crate"), 1);
    {   // its lid lifts on the edge away from whoever opens it (never up into your face), the same for everyone
      const vec3 fr = chestFront(w, at), mid = vec3(at) + vec3(0.5f, 1.6f, 0.5f);
      check(chestLidSideFrom(w, at, mid + fr * 1.5f) == 0 && chestLidSideFrom(w, at, mid - fr * 1.5f) == 2 && chestLidSideFrom(w, at, mid + vec3(fr.z, 0, -fr.x) * 1.5f) % 2 == 1,
            "a crate's lid lifts on the edge away from whoever opens it (from its front, its back, its side)");
      chestLidFaceAway(w, at, mid - fr * 1.5f);
      check(chestLidSide(w, at) == 2, "the edge it lifts on is kept in its record (the others see it the same)");
      w.setBlock(at.x + 1, at.y, at.z, R.blockId("sk_kit_locker"), 0);
      chestLidFaceAway(w, at + ivec3(1, 0, 0), mid - fr * 1.5f);
      check(chestLidSide(w, at + ivec3(1, 0, 0)) == 0, "a locker's doors stay on its front");
      w.setBlock(at.x + 1, at.y, at.z, AIR, 0);
    }
    setChestLidOpen(w, at, true);
    check(chestLidOpen(w, at) && (w.getMeta(at.x, at.y, at.z) & 3) == 1, "a crate's lid opened by hand, kept in its meta beside its turn");
    P.inv[0] = ItemStack("iron_ingot", 5); P.selected = 0;
    check(chestPut(L, P, w, at, 13, true) && P.held().n == 4 && chestItems(L, P, w, at)[13].id == "iron_ingot", "use at a spot puts one of what's in hand there");
    check(chestTake(L, P, w, at, 13, true, true) && chestItems(L, P, w, at)[13].empty(), "a strike there takes it back out into the bag");
    setChestLidOpen(w, at, false);
    check(!chestLidOpen(w, at) && (w.getMeta(at.x, at.y, at.z) & 3) == 1, "shut again, still turned the same");
    w.setBlock(at.x, at.y, at.z, R.blockId("sk_kit_locker"), 0);
    check(chestShelved(w, at) && !chestShelved(w, at + ivec3(1, 0, 0)), "a kit locker's doors open on shelves");
  }
  printf("passes=%d fails=%d\n", passes, fails);
  return fails ? 1 : 0;
}
