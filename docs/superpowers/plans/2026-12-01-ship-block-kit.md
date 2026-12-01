# The Ship Block Kit Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Purpose-made ship blocks and modelled fittings in our own art (dark panels, glowing strips and runners, framed
glass, seats with a helm, bunks, crates, consoles, live and holo screens, restyled machines), and the five starter ships
rebuilt from them.

**Architecture:** Data patches in `tools/port/` paint 32 px tiles (Pillow) and add blocks, items, recipes and box shapes;
a kit manifest `data/space/ship_kit.json` lists every piece and what it must have, and `tools/test_ship_kit.cpp` checks
the manifest against the registry, the pictures and the shapes. Glow comes from the tile emissive mask
(`assets/tileset.cpp`), animated screens from `data/tile_anims.*`, live and holo screens from two render layers.
`gen/ship_designs.cpp` rebuilds the designs from the kit.

**Tech Stack:** C++20 (dqcore/dqclient), Python 3 + Pillow data patches, the smoke-script playtests.

**Spec:** docs/superpowers/specs/2026-12-01-ship-block-kit-design.md (research: docs/research/SHIP_KIT_NOTES.md parts 2,
6, 7).

## Global Constraints

- Our own art and code; never name another game in code, comments, data or docs.
- Palette (spec): hull `#15181B` `#1E2226` `#2B3036` `#3A4047` `#4C535B`; carbon `#16181B` `#202327` `#2A2E33`; amber
  `#B85A0E` `#FF8A1F` `#FFB45C`; azure `#1663A8` `#2FA8FF` `#8FD6FF`; terminal `#06140B` / `#39FF6A`; holo `#0B2A44`
  40% / `#4FC3FF`; hazard `#F2C200` / `#1B1B1B`. One accent per room.
- Tiles 32 × 32; panel seams 1 px with a top-left highlight; strips 4 px (2 core, 1 glow each side) at rows 22..25 (wall)
  or 2..5 (ceiling); screens 3 × 5 px glyph rows with scan lines.
- Box models 6 to 20 boxes, in 1/16 block, low-poly; controller-first (every use is the use button / A).
- Keep every existing block key (saved worlds keep working); new keys are prefixed `sk_`.
- Data patches are idempotent, appended to `tools/port/data_patches.py` before the `space_faces` line; run `ninja -C
  build` after any patch before a playtest (the build copies `data/`).
- Commits local only, "[claude] " prefix, ending "Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>".
- test_ship must keep passing on all five designs; playtests run with `timeout -k 20`.

## Review Focus

- A world made before this keeps its old ship blocks: nothing removed, the old keys still load (Task 1 test: every key
  in the old space patches still resolves).
- Strips and screens glow in a dark room with no lamps lit (Task 1 test: emissive pixels present; Task 8 shot at night).
- A room walled, floored and roofed in kit blocks with a bulkhead door shut holds air; opened, it doesn't (Task 2 test).
- On a controller: sit in the captain's seat with A, press A again to set a course, sneak (B) to stand (Task 3 playtest).
- A guest sitting at the helm gets the nav table too (Task 3: the helm opens the screen through the same path as the nav
  table, which guests already use).

---

### Task 1: The kit's paint, its wall and floor tiles, glow, and the kit test

**Files:**
- Create: `tools/port/ship_kit_paint.py` (palette and painters), `tools/port/ship_kit.py` (blocks, items, recipes,
  manifest), `tools/test_ship_kit.cpp`, `data/space/ship_kit.json` (written by the patch), `data/space/ship_glow.json`
- Modify: `tools/port/data_patches.py` (run ship_kit before space_faces), `tools/port/space_faces.py` (register the kit's
  tiles from the manifest), `src/assets/tileset.cpp` (mark glow from ship_glow.json), `CMakeLists.txt` (test_ship_kit)

**Interfaces:**
- Produces: `ship_kit_paint.py`: `PAL` (dict of the palette), `panel(rng, base) -> Image`, `strip(im, rows, accent)`,
  `carbon(rng) -> Image`, `runner(im, accent, arrow=False)`, `screen(im, box, colours, lines)`, `save(d, name, im,
  glow=False)`; `ship_kit.py`: `main(d)`, `kit_block(key, base, upd, manifest_entry)`.
- Manifest entries: `{"key", "group", "glow": bool, "model": shape name or null, "container": 0|27, "seat": 0|n,
  "helm": bool, "seals": bool}`; `ship_glow.json`: `{"tiles": {"<tile>": [glow rgb hexes]}}`.
- `tileset.cpp`: `static void markShipGlow(TileSet& ts)` marks emissive 255 on pixels within 24 of a listed colour.

- [ ] **Step 1: Write test_ship_kit.cpp** reading `data/space/ship_kit.json`; checks: `"the kit lists at least 20
  pieces"`, `"every kit piece is a block and an item"`, `"every piece's six faces are kit tiles (not stone)"`, `"every
  glow piece's picture has accent pixels"` (load the PNG, count pixels within 24 of `#FF8A1F` / `#2FA8FF` /
  `#39FF6A` / `#4FC3FF`: at least 16), `"every model piece's shape exists in data/shapes.json"`, `"every piece has a
  recipe"`, `"the old space blocks still load"` (keys from space_ship/space_computer/space_hull patches resolve).
- [ ] **Step 2: Build and run it** — `ninja -C build test_ship_kit && ./build/test_ship_kit` — FAIL (no manifest).
- [ ] **Step 3: Paint and add the Task 1 pieces**: `sk_hull_panel` (3 variants by position via `altTile`/hash if
  available, else one), `sk_panel_vent`, `sk_panel_pipes`, `sk_panel_cables`, `sk_console_wall`, `sk_server_wall`,
  `sk_lit_amber`, `sk_lit_azure`, `sk_ceiling_amber`, `sk_ceiling_azure`, `sk_light_hull`, `sk_livery_band`,
  `sk_hazard_panel`, `sk_carbon_deck`, `sk_runner_amber`, `sk_runner_azure`, `sk_grating`, `sk_hazard_deck`; repaint
  the existing `hull_plate`, `deck_plate`, `wall_panel` dark (the 16 colour plates stay). Recipes at a crafting table
  from hull plate + glowstone dust (lit), copper (pipes), iron (grating), carbon (coal + hull plate).
- [ ] **Step 4: Glow** — `markShipGlow` in `assets/tileset.cpp`, called where `markRealmGlow` is; ship_glow.json lists
  each lit tile with its accent colours.
- [ ] **Step 5: Run the patches, build, run test_ship_kit and test_content** — both PASS.
- [ ] **Step 6: Screenshot** a 9 × 4 × 9 test room built from these (playtest `tools/playtests/ship_kit_room.json`, day
  and night) and check it against the owner's shots; show it to the owner.
- [ ] **Step 7: Commit.**

### Task 2: Glass, struts, doors, hatches and lights

**Files:** Modify `tools/port/ship_kit.py`, `tools/port/ship_kit_paint.py`, `tools/port/ship_kit_models.py` (create:
box shapes, see Task 3's interface), `tools/test_ship_kit.cpp`.

**Interfaces:** Produces `sk_framed_glass` (render as glass, seals), `sk_canopy_glass` on slab and stairs shape kinds
where the engine has them (`shapeKind` of `glass` slabs/stairs if present, else plain), `sk_strut` (model, dark frame,
hairline azure edge), `sk_porthole`, `sk_bulkhead_door` (a `door` block like `iron_door`, our upper/lower tiles, hazard
trim), `sk_airlock_door` (door with a red/green lamp pixel), `sk_floor_hatch` (a `trapdoor`), `sk_ceiling_light` (light
14, glow), `sk_wall_lamp` (model, light 12), `sk_emergency_beacon` (red, light 8), `sk_nav_light_red`/`_green`, `sk_rib` (a frame column model for doorways and every 2..3 blocks along a
corridor; solid, does not seal).

- [ ] **Step 1: Add to the test**: `"a kit room holds air with its door shut and loses it open"` — build a 7 × 5 × 7
  room in a test World from `sk_hull_panel`/`sk_carbon_deck` with `sk_bulkhead_door` in a wall; `roomAround` from inside
  is sealed; set the door open (meta bit 4); not sealed.
- [ ] **Step 2: Run** — FAIL.
- [ ] **Step 3: Add the pieces** (manifest entries with `seals` true for glass and doors).
- [ ] **Step 4: Run test_ship_kit, test_content** — PASS. Screenshot the room with the door, a porthole and lights.
- [ ] **Step 5: Commit.**

### Task 3: The model pipeline, seats, and the captain's seat as the helm

**Files:** Create `tools/port/ship_kit_models.py`; modify `tools/port/ship_kit.py`, `src/sim/ship.cpp` (or the use
chain in `src/sim/content.cpp`), `src/client/test_script.cpp` (an expect on the open screen), `tools/test_ship_kit.cpp`.

**Interfaces:**
- Produces: `ship_kit_models.py`: `box(x0,y0,z0,x1,y1,z1, side, end=None)` returning `{"b": [...], "side", "end"}` and
  `add_shape(d, name, boxes)` writing into `data/shapes.json` "shapes" (idempotent); blocks use `render` 6,
  `"shape": name`, `"facingModel": true`.
- `sk_captain_seat` (`seat` 7, `furniture` "chair", `helm` true), `sk_crew_seat` (seat 7), `sk_jump_seat`, `sk_stool`.
- Helm: using the captain's seat while sitting in it (the player's `riding` seat entity's block has `helm`) calls
  `openScreen(lv, p, "nav", json::object())` (as the nav table does in sim/ship.cpp); sneak stands up as for any seat. Test-script expect `"screen": "<id>"` passes when the
  app's top screen has that id.

- [ ] **Step 1: Playtest** `tools/playtests/ship_kit_helm.json`: place `sk_captain_seat`, `useBlock` it (sits:
  expect riding), use again → `expect {"screen": "nav"}`, key sneak → expect not riding.
- [ ] **Step 2: Run** — FAIL.
- [ ] **Step 3: Implement** the models (captain's seat: base pedestal, seat pan, high back, headrest, two armrests, a
  stick on the right arm and a throttle on the left, 12–16 boxes; crew seat 8–10; jump seat folded 6), the blocks, and
  the helm's use.
- [ ] **Step 4: Run the playtest, test_ship_kit, test_content** — PASS; screenshot the seats.
- [ ] **Step 5: Commit.**

### Task 4: Bunks, cryo pod, lockers, crates and racks

**Files:** Modify `tools/port/ship_kit.py`, `tools/port/ship_kit_models.py`, `tools/test_ship_kit.cpp`.

**Interfaces:** `sk_bunk` (one berth with posts; two stacked read as a bunk pair; sleeps as a bed does — if the bed
code needs a second half, add a single-block bed path in the sleep code and note it in the handoff), `sk_cryo_pod`
(model, glass lid; decorative), `sk_kit_locker` (container 27, model), `sk_cargo_crate` (container 27, orange corner
caps, stencilled number), `sk_bulk_crate` (one block drawn larger than a crate with hazard corners, container 54; a 2×2×2 master/filler
version is left for later), `sk_galley_counter` (model, a worktop with a sink and a heating plate; works as a crafting
table), `sk_pallet_rack`, `sk_tool_rack` (decor).

- [ ] **Step 1: Add to the test**: `"lockers and crates hold 27"` (manifest container 27 and the block's `container`
  is 27); playtest `ship_kit_bunk.json`: sleep in a `sk_bunk` at night → expect the night skipped (day time) as a bed.
- [ ] **Step 2: Run** — FAIL.
- [ ] **Step 3: Implement.**
- [ ] **Step 4: Run** — PASS; screenshot a cabin (two bunks, lockers, a crate).
- [ ] **Step 5: Commit.**

### Task 5: Consoles, monitors, live screens, holo panels and the star table

**Files:** Modify `tools/port/ship_kit.py`, `tools/port/ship_kit_models.py`, `tools/port/ship_kit_paint.py` (screen
sheets appended to `data/tile_anims.png` / `.json`); create `src/render/ship_screens_layer.cpp` (live screens) and
`src/render/holo_layer.cpp` (holo sheets and the star table globe), registered in `render/item_layers.cpp` as the monitor
layer is; modify `tools/test_ship_kit.cpp`.

**Interfaces:** `sk_helm_console` (raked desk, three screens, buttons; glow), `sk_desk_monitor` (green CRT on a stand)
and `sk_desk_keyboard`, `sk_wall_terminal` (green text), `sk_status_screen` (live: power, air, fuel, orbit from the
ship record, drawn by ship_screens_layer within 24 blocks), `sk_power_board` (live bars), `sk_holo_panel` (holo_layer:
a 40% translucent quad 2/16 off the wall, `#4FC3FF` lines, corner brackets, a faint grid, a scan band moving down every
2 s; light 4), `sk_star_table` (a low table; holo_layer draws a turning globe of the current system above it).
Decorative screens animate 4–8 frame sheets (marching arrows, filling ring, bars, waveform, radar sweep, scrolling text).
The existing computer, monitor and keyboard get kit looks (keys unchanged).

- [ ] **Step 1: Add to the test**: `"every animated kit screen has frames in tile_anims"` (each manifest piece with
  `anim` names a tile in `data/tile_anims.json` with frames ≥ 4).
- [ ] **Step 2: Run** — FAIL.
- [ ] **Step 3: Implement** the pieces and the two layers.
- [ ] **Step 4: Run** — PASS; screenshot a bridge corner with the helm console, monitors, a holo panel and the star
  table at night.
- [ ] **Step 5: Commit.**

### Task 6: Machines restyled and the exterior

**Files:** Modify `tools/port/ship_kit.py` (restyle by setting `shape`/`tex` on the existing machine keys),
`tools/port/ship_kit_models.py`, `tools/test_ship_kit.cpp`.

**Interfaces:** restyled models for `fabricator`, `fuel_tank`, `breaker_panel`, `teleporter_pad` (a ring of azure
light), `refinery`, `life_support`, `suit_bench`, `med_bay` (a med pod look), and the ship's status lamps (red/amber/green kit faces, glow); new `sk_drive_nozzle` (glow throat),
`sk_trim_jet`, `sk_sensor_mast`, `sk_greeble_a`/`_b`, `sk_landing_leg` (decor).

- [ ] **Step 1: Add to the test**: `"the ship's machines have kit models"` (those keys have a `shape` in shapes.json).
- [ ] **Step 2: Run** — FAIL. **Step 3: Implement.** **Step 4: Run** — PASS; screenshot engineering.
- [ ] **Step 5: Commit.**

### Task 7: The five starter ships rebuilt from the kit

**Files:** Modify `src/gen/ship_designs.cpp` (the `Kit` palette and each design), `tools/test_ship.cpp`.

**Interfaces:** Consumes every `sk_` key above. Each design keeps its `ShipLayout` positions (pad, breaker, status,
faults, airlocks, fabricator, computer, lo/hi) unless test_ship is updated with it.

- [ ] **Step 1: Add to test_ship**: `"<design>: nothing aboard but ship blocks"` — no cell of `shipBuilt(design)` is
  one of: any key containing `stone`, `brick`, `planks`, `log`, `concrete`, `wool`, `chest`, `barrel`, `_bed`, `sign`,
  `glass_pane`, `emerald`, `quartz`, `prismarine`, `copper_block` (except the existing ship machines), and the bridge
  has an `sk_captain_seat`.
- [ ] **Step 2: Run test_ship** — FAIL on all five.
- [ ] **Step 3: Rebuild each design**: dark panels with one accent per room, carbon and runner decks, framed glass and a
  raked canopy over the bridge, the captain's seat at the helm console with two crew seats, bunks/lockers/crates for
  beds and chests, the restyled machines, nozzles and a mast outside. The clipper keeps its silhouette in a warm brown
  panel.
- [ ] **Step 4: Run test_ship, test_ship_kit, and the playtests ship_start, ship_repair_any (all five designs),
  ship_keel, ship_faults, ship_commission** — PASS.
- [ ] **Step 5: Screenshot** each design's bridge, cabin, hold and engineering, and from outside; compare with the
  owner's shots.
- [ ] **Step 6: Commit.**

### Task 8: Showing it, and the notes

**Files:** Modify `docs/CHANGELOG.md`, `docs/HANDOFF_NEXT_SESSION.md`, `docs/PLAN_EXPANSION_ROADMAP.md`.

- [ ] **Step 1:** Refresh the test build (`tools/dev/refresh_testbuild.sh`) and run all suites
  (`JOBS=4 tools/dev/run_suites.sh kit $(ls build | grep -E "^test_|^dq-test")`); the known failures only.
- [ ] **Step 2:** Update the changelog draft, the handoff and the roadmap (stage 1 done); commit; send the owner the
  screenshots.
