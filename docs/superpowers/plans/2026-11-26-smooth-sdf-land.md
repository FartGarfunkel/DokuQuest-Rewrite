# Smooth SDF Land Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** New Overworld land is a true signed-distance field from this world’s `landHeight`, caves, and rivers, meshed and walked as smooth ground, with a 1×1 cube brush and a land/cube place toggle.

**Architecture:** Keep the block grid for ids, ores, trees, fluids, and cube objects. Replace occupancy `stampField` with `landSdf` (`landHeight - y` plus cave/overhang/river). Marching cubes and `fieldBlockFloor` already exist. Dig/place already push eight corners via `editFieldForBlock`; land mode Fills, cube mode Objects. Do not call `emitSurfaceNet` when `smoothGround` is on.

**Tech Stack:** C++20, existing `dqclient` tests (`test_mesher`, `test_cell_ground`, `test_world`), Ninja build in `build/`.

**Spec:** `docs/superpowers/specs/2026-11-26-smooth-sdf-land-design.md`

## Global Constraints

- Work in `/home/matt/Documents/DokuQuest-Rewrite-main` on `moving-structures`. Do not edit `/home/matt/Documents/DokuQuest-Smooth`. Do not use `build-grok/`.
- Do not commit unless asked. Skip every commit step.
- Do not name other games in `src/`, `data/`, UI strings, or patch notes.
- `GEN_LAND` stays 26. Gate on `smoothGround`. Density trailer stays `'G'`; skip `'F'` as today.
- Do not steal `Act::PlaceMode` (R / D-pad up).
- Do not weaken the six `white_bed` carve checks.
- `ninja -C build dokuquest` after a code change before asking anyone to look in game.

## File map

- `src/world/terrain_field.h` / `.cpp` — `quantizeField` scale 12; keep `editFieldCell` 1×1 cube brush.
- `src/gen/overworld.h` / `.cpp` — `landSdf`, rewrite `stampField`, river channel in the field.
- `src/render/mesher.cpp` — no cube fallback when `fieldOn`; `emitSurfaceNet` only when smooth is off.
- `src/render/terrain_mesh.cpp` + `assets/shaders/chunk.glsl` — triplanar land UVs.
- `src/sim/physics.cpp` / `ground_surface.cpp` — walk and shaft from the field.
- `src/sim/controller.cpp` / `.h`, `src/sim/player.h`, `src/client/play.cpp`, `src/input/input.h` / `.cpp` — `Act::Land`, `landMode`.
- `src/sim/build.cpp` — land Fill vs cube Object.
- `tools/test/mesher_sdf_land_test.cpp` — new cases, called from `smoothJoinTests()`.

## Review Focus

- A 4-block lattice step of 1 cell must mesh as a ramp, not ±127 occupancy.
- A 1×1 vertical dig must fit the 0.6×1.8 player AABB.
- Missing neighbours must not draw stone cubes for land.
- Cube-mode cobble next to land keeps visible cube faces.
- Occupancy already in `'G'` on disk is left until repair or new generation.

---

### Task 1: SDF stamp from landHeight

**Files:**
- Modify: `src/world/terrain_field.h`, `src/world/terrain_field.cpp` (`quantizeField`)
- Modify: `src/gen/overworld.h`, `src/gen/overworld.cpp` (`landSdf`, `stampField`)
- Test: `tools/test/mesher_sdf_land_test.cpp` (create), `tools/test/mesher_smooth_join_test.cpp` (call it)

**Interfaces:**
- Consumes: `OverworldGen::landHeight(double x, double z) const`, `dens(vFinal/vSloped, …)`, existing `Chunk::setDensity`
- Produces: `double OverworldGen::landSdf(double x, double y, double z) const` — generator-positive-inside metres; `quantizeField` uses scale **12** (`round(clamp(-d * 12, -127, 127))`); `stampField` writes `quantizeField(landSdf(bx+x, y, bz+z))` at every local corner

- [ ] **Step 1: Write the failing tests** in `tools/test/mesher_sdf_land_test.cpp`

`int sdfLandTests();` with:

1. `quantizeField(0)` is 0; `quantizeField(1.0)` is about -12; `quantizeField(-1.0)` is about +12; `|quantizeField(20)| == 127`.
2. Build `OverworldGen` seed `"hello"` gen 26 default. At (8, 8), let `h = landHeight(8.0, 8.0)`. For y from `h-3` to `h+3`, `landSdf(8, y, 8)` decreases by about 1 per +y (within 0.35). Values at `h-3` and `h+3` are not both saturated at occupancy scale (not both `|q|==127` after quantize).
3. Two lattice corners 4 blocks apart whose `landHeight` differs by 1: samples along the blend have at least 3 distinct quantized values (a ramp).
4. `stampField` on a generated chunk: a surface cell has a zero crossing in the field (some corner ≤0 and a neighbour corner >0 within 2 cells of `landHeight`).

- [ ] **Step 2: Run `ninja -C build test_mesher && ./build/test_mesher`**

Expected: FAIL on the new tests (`landSdf` missing or occupancy stamp still saturates).

- [ ] **Step 3: Implement**

`double OverworldGen::landSdf(double x, double y, double z) const`:
- `d = landHeight(x, z) - y`
- crust 8: if `y < h - 8` and `vFinal >= 0`, `fin = dens(vFinal, x, y, z)`; if `fin <= 0`, `d = min(d, fin / max(|∂fin/∂y|, 0.08))` with a 1-cell y difference for the derivative
- optional overhang: add `jaggedness` 3D at amplitude ≤ 2.5, and zero that term when `h - y < 8`

`stampField`: same loop as today, `setDensity(x,y,z, quantizeField(landSdf(bx+x, y, bz+z)))`. Still skip structure levelling.

Change `quantizeField` scale 64 → 12.

- [ ] **Step 4: Re-run `./build/test_mesher`**

Expected: new tests PASS. Existing `testHillNotCubes` still PASS (it uses `quantizeField(h-y)`). Six `white_bed` failures unchanged.

Do not commit.

---

### Task 2: Mesh waits; no land cubes

**Files:**
- Modify: `src/render/mesher.cpp` (`gatherMeshInput` fieldReady, `buildSectionMesh` cube fallback)
- Modify: `src/render/terrain_mesh.cpp` (`axisUv` for land: world-space scale 0.25, no per-cell wrap that paints stairs)
- Test: extend `sdfLandTests` / existing `testHillNotCubes`

**Interfaces:**
- Consumes: Task 1 field
- Produces: `fieldReady` true only when `smoothGround` and the centre chunk `hasField()`; when `fieldOn && !fieldReady`, emit **no** land cubes and **no** `emitSurfaceNet`; `emitSurfaceNet` only if `!fieldOn`

- [ ] **Step 1: Test** — gather a smooth section whose chunk has no field: `fieldReady` false; `buildSectionMesh` opaque land cube count for stone cells is 0. With a field, `fieldQuads > 0` and stone cube quads 0 (already in `testHillNotCubes`).

- [ ] **Step 2: Run `./build/test_mesher`** — FAIL if cube fallback still draws.

- [ ] **Step 3: Implement** the gate in `buildSectionMesh` (~1768). Land UVs: `axisUv` uses `p.x * 0.25` etc. (still fract of that), `Mat::NoRelief` stays.

- [ ] **Step 4: `./build/test_mesher` PASS.** Do not commit.

---

### Task 3: Walk and 1×1 shaft

**Files:**
- Modify: `src/sim/physics.cpp` `gatherBoxes` — land cells use `fieldBlockFloor` / `sheetFloor`; a fully dug cell (all corners ≥ `FIELD_AIR`) contributes **no** solid cube
- Test: `tools/test/mesher_sdf_land_test.cpp` plus `tools/test_cell_ground.cpp` if a world is cheaper there

**Interfaces:**
- Consumes: `fieldBlockFloor`, `editFieldCell(..., Dig)`
- Produces: player AABB 0.6×1.8 fits a cell whose eight corners are `FIELD_AIR`

- [ ] **Step 1: Test** — fill ground field, `editFieldCell` Dig at (8,6,8) through (8,8,8); assert a box 0.3×1.8×0.3 centred in (8.5, 6.1, 8.5) does not hit `gatherBoxes` solids. Adjacent undug land still returns a floor.

- [ ] **Step 2: Run until FAIL.**

- [ ] **Step 3: Implement** — if `smoothGround` and the cell’s field corners are all outside, skip the 1×1×1 box even when the id is still stone (then ids should be air after a real dig; the test may set ids air). Shaft walls from neighbouring inside corners stay.

- [ ] **Step 4: PASS.** Do not commit.

---

### Task 4: Land vs cube place + toggle

**Files:**
- Modify: `src/input/input.h` (`Act::Land` before `Count`), `src/input/input.cpp` (`actionTable`: id `"land"`, label `"Land / cube place"`, keys `KeyL`, pad empty — chord handled in controller)
- Modify: `src/sim/player.h` `PlayerInput::land = false`
- Modify: `src/client/play.cpp` — map `Act::Land` **or** (sneak && `Act::PlaceMode`) to `pi.land`
- Modify: `src/sim/controller.h` `bool landMode = true;` (default land)
- Modify: `src/sim/controller.cpp` — on `in.land` toggle `landMode`, toast `"Placing: land"` / `"Placing: cubes"`; **do not** toggle `placeMode` when the press was the sneak+place chord
- Modify: `src/sim/build.cpp` — if `landMode` and `fieldTerrainBlock(id)`, place as Fill (no `placed` bit); else existing cube + `placed`
- Test: controller/build unit path in `mesher_sdf_land_test` or a small function `placeLandVsCube` on a World

**Interfaces:**
- Consumes: `editFieldForBlock`, `World::placedAt`
- Produces: `PlayerController::landMode`; land-place dirt does not set `placed`; cube-place cobble does

- [ ] **Step 1: Tests** — land-place dirt in a pit: field corners pull inside, `placed` false. Cube-place cobble: `FIELD_OBJECT` corners, `placed` true, cube quads > 0.

- [ ] **Step 2: FAIL then implement, then PASS.** HUD: one line near hotbar `"Land"` / `"Cube"` using existing toast/hotbar font. Do not commit.

Chord rule: if sneak is down and PlaceMode fires, set `pi.land` and **do not** set `pi.place`. Keyboard L sets `pi.land` only.

---

### Task 5: Rivers in the field + water ids

**Files:**
- Modify: `src/gen/overworld.cpp` `landSdf` / `stampField` / fill water after field
- Test: `sdfLandTests` with seed `"hello"` — a column `riverFlow` reports true has `landHeight` closer to `seaLine()` than a neighbour 8 cells off-channel (channel lower), and water ids exist in the channel air

- [ ] **Step 1: Test** FAIL (v14 currently skips rivers).
- [ ] **Step 2: In `landSdf`/`landHeight`, when `riverFlow` is true, lower `h` toward `seaLine()` with bank falloff ~3 cells. After stamp, `fillV14` water: cells with field outside and `y <= seaLine()` (or river surface) get water if air.
- [ ] **Step 3: PASS.** Do not re-enable the old occupancy river carve. Do not commit.

---

### Task 6: Repair restamp

**Files:**
- Modify: `src/world/terrain_field.h` / `.cpp` — `void restampFieldCell(World& w, int x, int y, int z);`
- Modify: `src/sim/controller.cpp` — empty hand, sneak+use on land, 3×3×3 restamp; skip `placed` and non-`fieldTerrainBlock`
- Test: dig a cell, restamp, field matches `quantizeField(landSdf)` again; a `placed` cobble cell is unchanged

- [ ] **Step 1: Test FAIL.**
- [ ] **Step 2: Implement `restampFieldCell` from `OverworldGen::landSdf` via `w.gen`. Chord: sneak+use, empty hands, `target.hit` land.
- [ ] **Step 3: `ninja -C build test_mesher test_world test_cell_ground` and `./build/test_mesher` `./build/test_world` `./build/test_cell_ground`.** Expected: new tests PASS; `white_bed` still the only known mesher fails. Do not commit.

---

## Coverage

| Spec | Task |
|---|---|
| landHeight SDF, caves, quantize 12, stamp | 1 |
| no occupancy mesh, no cube fallback, triplanar-ish UVs | 2 |
| collision / 1×1 shaft | 3 |
| cube brush (already `editFieldCell`) + land/cube toggle | 4 |
| rivers + ocean water | 5 |
| repair, `'G'` trailer unchanged | 6 |
| `GEN_LAND` 26, PlaceMode kept, no other-game names | Global |
