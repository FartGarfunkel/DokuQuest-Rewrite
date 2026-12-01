# Smooth worlds, grown trees, 3D foliage and free placement — Implementation Plan

Execution: native (one session, task by task), one whole-branch review on the most capable model at the end.

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A "Smooth land" world type whose natural ground in every band is a smooth, textured surface joined seamlessly to cube structures, plus grown trees, 3D foliage and free placement in all worlds.

**Architecture:** One block grid. Natural cells carry an i8 signed distance (`dens`); a surface net over cell-centre samples draws the land, snapping to the corners of cube cells so land and cubes form one watertight mesh. Physics, targeting and placement query the same surface. Trees are branch/leaf cells drawn by an organic renderer; foliage and placed objects get per-instance transforms.

**Tech Stack:** C++20, OpenGL 3.3 core / 4.6 / GLSL ES 3.00 (Android), the existing ThreadPool mesher, nlohmann json, the project's own test executables (`tools/test*`).

**Spec:** `docs/superpowers/specs/2026-11-28-smooth-world-design.md` (read it first; this plan argues from it).

## Global Constraints

- Repository `/home/matt/Documents/DokuQuest-Rewrite-main`, branch `moving-structures` (tip `0920f5da` or later). Local commits only, prefix `[claude] `, ending with `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. Never push, tag or release.
- Same block scale; one block is one cell. Classic worlds keep their terrain; a world never changes type.
- Never name other games, mods or their authors in code, comments, data or docs. The reference games' decompiled code/assets are for technique only: copy nothing.
- No hunger, no phantoms; patch notes end with "Removed Herobrine." (only if a task writes notes).
- `combat.cpp` must not include `creature.h`; including `creature.h` next to `sim/gameplay.h` makes `dropItem` ambiguous — use the `creature.h` signature or keep them apart.
- Global registration never relies on static constructors in other .cpp files: expose `registerXxx()` and call it from `initCore()` or the client init.
- Files under ~1500 lines; new systems in their own files. CMake globs `src/<dir>/*.cpp`; new test executables need an `add_executable` + `add_test` in `CMakeLists.txt`.
- Shaders: one file per shader with `#ifdef VERTEX` / `#ifdef FRAGMENT`, GLSL 330 subset that also compiles as GLSL ES 3.00; ≤ 15 fragment samplers; integer attributes as `int`/`uvec`.
- Build with all 12 threads (`ninja -C build`); run test suites at most 4 at a time, each with its own `--userdir`.
- Known pre-existing failures: `test_mesher` six `white_bed` carve checks. Do not weaken any test.
- Every task ends with the full affected suites green and a local commit. Visual tasks end with headless screenshots checked by the implementer (`SDL_VIDEODRIVER=offscreen ./build/dokuquest --userdir <dir> --create T1 --seed hello --smoke-script <json>`; scripts may use `/tp`, `/time set noon`, `"do":"shot"`).

## Review Focus

1. **Land at a chunk/section corner after an edit** — digging the cell at the corner of four sections must remesh all of them (diagonals too); a reviewer expects no flicker or hole. Pinned in Task 7 (`test_land` "corner edit dirties all eight").
2. **Structures on steep land** — a village house on a 1-in-2 slope: land must meet the foundation without gaps or land poking into rooms. Pinned in Task 6 ("cube on slope watertight") and Task 7's playtest of a village.
3. **Water against smooth banks** — rivers, lakes and the sea must not show holes, dips or z-fighting where water cells meet sloped land. Pinned in Task 7 (`test_land` "the sea reaches the shore") and the beach screenshot in Task 8.
4. **Existing Classic saves** — opening an alpha.41 world must not change a block, must load and save identically (no `'D'` trailer written). Pinned in Task 3 ("classic chunk writes no D").
5. **Guests and the Android build** — a guest joining a Smooth world sees the same land and the same edits. Pinned in Task 3 (hash/variant tests) and Task 21 (ES shader compile + phone run).

---

## Part A — Land data and generation

### Task 1: The "Smooth land" world option

**Files:**
- Modify: `src/gen/generator.h` (WorldGenOptions), `src/sim/level.cpp` (Level::Level copies the rule), `src/world/world.h` (flag), `src/ui/worlds.cpp` (RuleRow, WorldForm, WorldSettingsScreen read-only), `src/render/distant.cpp` (lod tag)
- Test: `tools/test_world.cpp`

**Interfaces:**
- Produces: `WorldGenOptions::smooth` (bool), `World::smooth` (bool, set for every realm of a Level whose `info.rules["smoothTerrain"]` is true), helper `bool smoothWorld(const Level&)` in `sim/rules.h`.

- [ ] Step 1: In `test_world.cpp` add `[smooth option]`: create a Level with `rules.smoothTerrain = true`; `check(lv->world().smooth && lv->gen->options().smooth, "a Smooth world's generator and worlds know it")`; one without the rule: `check(!lv->world().smooth, "a Classic world is not smooth")`.
- [ ] Step 2: Build and run `./build/test_world --userdir /tmp/tw`; expect the new checks to fail (fields missing → compile error counts as red; add the fields as `false` first so it compiles and fails).
- [ ] Step 3: Implement: `bool smooth = false;` on `WorldGenOptions` and `World`; `Level::Level` sets both from `info.rules.value("smoothTerrain", false)` the way it copies `immersive` → `looseGround`; `smoothWorld(lv)`.
- [ ] Step 4: UI: a row "Terrain" with values "Classic blocks" / "Smooth land" in the create-world form (controller-navigable like the World Type row), writing `rules["smoothTerrain"]`; World Settings shows it read-only. Add `smooth` to the `lod_far.bin` tag so far land regenerates per type.
- [ ] Step 5: Run `test_world` (all pass) and a playtest that opens the create screen (`tools/playtests/menu_keys.json` still passes); screenshot the form.
- [ ] Step 6: Commit "Smooth land: the world option".

### Task 2: Land cell data

**Files:**
- Create: `src/world/land.h`, `src/world/land.cpp`
- Modify: `src/world/chunk.h`, `src/world/chunk.cpp` (storage, compaction), `src/world/world.h`, `src/world/world.cpp` (get/set, dirtying), `src/core/registry.h/.cpp` (`tTerrain`), `data/blocks.json` (`"terrain": true`)
- Test: `tools/test_world.cpp`

**Interfaces:**
- Produces (world/land.h):
  - `constexpr i8 LAND_CUBE = -128; constexpr i8 LAND_OPEN = 127; constexpr float LAND_SCALE = 16.f;` (i8 units per block)
  - `i8 landEncode(float signedDistBlocks)` — negative inside, clamps to [-127,127], never returns 0 (±1 instead); `float landDecode(i8)`
  - `bool landBlock(BlockId)` — `reg().tTerrain[id]`: can be land
  - `bool landCubeBlock(BlockId id, u8 carve)` — counts as `LAND_CUBE`: every solid block that is not land-capable, including partial shapes (slabs, stairs, fences, walls, panes, doors, trapdoors, carved cells); NOT cubes: air, liquids, plants and other non-solid blocks, torches, snow layers, carpets, tree parts (branch blocks, leaves) and `freePlace` models (Task 13/14) — those count as open and sit on the land (Task 16)
- Produces (Chunk): `i8 dens(int x, int y, int z) const` (band-local; `LAND_OPEN` when the section has no array), `void setDens(int x, int y, int z, i8)`, `bool hasDens(int sy) const`, `void dropDens(int sy)`; storage `std::unique_ptr<i8[]> densS[16]` (4096 each).
- Produces (World): `World::setBlock` keeps the invariant in Smooth worlds for every caller (explosions, falling sand, fluids making stone, endermen, growth): new id open-kind → dens becomes `landEncode(+0.5f)` if it was ≤ 0; new id `landCubeBlock` → `LAND_CUBE`; new id land-capable → `landEncode(-0.5f)` if it was > 0 or `LAND_CUBE`, else unchanged. Callers that want a terrain cube set `LAND_CUBE` after (Task 11).
- Produces (World): `i8 getDens(int x, int y, int z) const` (global y; `LAND_OPEN` outside loaded land), `void setDens(int x, int y, int z, i8 v, u32 flags = SetFlags::None)` — marks dirty every section whose land mesh reads that cell (the cell's section and all neighbours, diagonals included, that share a dual cell with it).

- [ ] Step 1: Tests `[land data]`: `landEncode(-0.5f) == -8`, `landEncode(0.f)` is `1` or `-1` (never 0), `landEncode(-100.f) == -127`, `landDecode(landEncode(0.75f))` within 1/16 of 0.75; a chunk without arrays returns `LAND_OPEN`; `setDens` then `dens` round-trips; `compact()` keeps a section whose `dens` has any value other than `LAND_OPEN` even when all blocks are air; `landBlock(stone)`, `landBlock(grass)`, `!landBlock(oak_planks)`, `landCubeBlock(stone_bricks)`, `landCubeBlock(oak_slab)`, `landCubeBlock(oak_fence)`, `!landCubeBlock(torch)`, `!landCubeBlock(poppy)`, `!landCubeBlock(oak_leaves)`, `!landCubeBlock(<an oak branch block>)`; in a Smooth world `setBlock(stone→air)` leaves dens > 0, `setBlock(air→planks)` gives `LAND_CUBE`, `setBlock(air→dirt)` gives land (< 0, ≠ `LAND_CUBE`); `World::setDens` at a section corner marks the 8 sections round that corner dirty.
- [ ] Step 2: Run; expect failures.
- [ ] Step 3: Implement storage and helpers. `terrain: true` in `data/blocks.json` for: stone and its natural variants (granite, diorite, andesite, tuff, calcite, deepslate, the rock-layer stones of `gen/rock_layers.cpp`), dirt, grass, coarse/rooted dirt, podzol, mycelium, moss block, sand, red sand, gravel, clay, terracotta and its colours, every ore and deepslate ore, netherrack, soul sand, soul soil, basalt, blackstone, the Nether lands' ground blocks (`gen/nether_painted.cpp` palettes), end stone and the End lands' ground blocks, snow block, ice-free natural sandstone/red sandstone. Registry builds `tTerrain` like `tSolid`.
- [ ] Step 4: Run `test_world`, `test_light`, `test_shapes`; all pass.
- [ ] Step 5: Commit "Smooth land: the cell's distance to the land".

### Task 3: Saving and syncing land

**Files:**
- Modify: `src/world/chunk.cpp` (encode/decode trailer `'D'`), `src/net/protocol.cpp` (`chunkHash`, `replaceChunk`), `src/net/server_sync.cpp`, `src/net/client.cpp` (BLK variant), `src/world/world.cpp` (NetWatch notification on setDens)
- Test: `tools/test_world.cpp`, `tools/test_net.cpp`

**Interfaces:**
- Produces: trailer `'D'` after `'C'`: for each section with `hasDens`: section index byte + RLE of 4096 i8; terminated by `0xFF`. Classic chunks (no arrays) write no `'D'`. BLK variant `[x, y, z, "d", densValue]` sent when a cell's density changes without an id change; a block change in a Smooth world carries the density as a 6th element `[x,y,z,id,meta,dens]` (old guests ignore extra elements).

- [ ] Step 1: Tests: encode→decode a chunk with dens arrays round-trips every value; a chunk with no arrays encodes byte-identical to today's encoder ("classic chunk writes no D"); decode of a buffer with an unknown trailing letter after `'D'` still succeeds; `chunkHash` differs when one dens value differs (Smooth) and is unchanged for Classic chunks; `test_net`: host sets a density in a Smooth world, a guest's world reads the same value after sync; a host block change carries the density.
- [ ] Step 2: Run; expect failures.
- [ ] Step 3: Implement codec, hash (only when any section has dens), `replaceChunk` copies dens arrays, the BLK variants both ways, NetWatch sees `setDens`.
- [ ] Step 4: Run `test_world`, `test_net` (alone); pass.
- [ ] Step 5: Commit "Smooth land: saved and sent".

### Task 4: Generating land — framework, structures, reconcile

**Files:**
- Create: `src/gen/land_density.h`, `src/gen/land_density.cpp`
- Modify: `src/gen/gendefs.h` (GenBuf), `src/gen/gendefs.cpp` (store copies dens), `src/gen/structures.cpp` (`ChunkWriter::put`), `src/gen/structures_villages.cpp:616` (the direct write), every generator's `generate()` (`overworld.cpp`, `underworld.cpp`, `skylands*.cpp`, `nether_exact.cpp`/nether generators, `theend.cpp`): call `landFill` last when smooth
- Test: `tools/test_world.cpp`

**Interfaces:**
- Produces (GenBuf): `i8 dens[DIM_H * 256]; u8 landFixed[DIM_H * 256]; bool landOn = false;` cleared by `clear()`; `store()` copies dens into the chunk's sections that need it (any value ≠ `LAND_OPEN`, plus all-air sections touching land).
- Produces (land_density.h): `using LandField = std::function<float(int lx, int y, int lz)>;` (band-local, signed distance in blocks, negative inside) and `void landFill(GenBuf& b, const LandField* field);`:
  1. cells with `landFixed` keep their value;
  2. solid cells whose block is `landCubeBlock` → `LAND_CUBE`;
  3. land-capable solid cells → `landEncode(field ? field(...) : fallback)`, forced negative if the field says outside (reconcile: the block wins);
  4. open cells → positive distance (field or fallback), forced positive if the field says inside;
  - fallback: signed distance from solidity with a 5×5×5 kernel (distance to the nearest cell of the other kind, capped at 7.5 blocks).
- `ChunkWriter::put` (and the direct village write): when `landOn`, a solid write sets `dens = LAND_CUBE`, an air write sets `dens = LAND_OPEN`, and both set `landFixed = 1`. Dungeons and other direct `GenBuf` writes are handled by rule 2 (their walls are not land blocks) — check each direct writer and mark the ones that write land blocks as structure (e.g. a stone foundation) through the same flag.

- [ ] Step 1: Tests `[smooth generation]` for each band (generate a Smooth Overworld chunk with a village nearby, an Underworld chunk, a Skylands isle chunk, a Nether chunk, an End chunk): for every cell, `solid && landBlock && !fixed ⇒ dens < 0 && dens != LAND_CUBE`; `!solid ⇒ dens > 0`; `landCubeBlock ⇒ dens == LAND_CUBE`; every cell a structure wrote is `LAND_CUBE` or `> 0`; generating the same chunk twice gives identical dens (determinism); a Classic chunk gets no dens arrays.
- [ ] Step 2: Run; expect failures.
- [ ] Step 3: Implement the framework with the fallback only (no continuous fields yet), wire `landOn = opts.smooth` in each generator and call `landFill(b, nullptr)` at the end of `generate()`.
- [ ] Step 4: Run `test_world`, `test_deep`, `test_endstory --twin-vault`, `test_villagers` (≤4 at once); pass.
- [ ] Step 5: Commit "Smooth land: generated with every band, structures stay cubes".

### Task 5: Continuous land fields per band

**Files:**
- Modify: `src/gen/overworld.cpp` (`fillV14`: expose the trilinear final density as a LandField), `src/gen/underworld.cpp`, `src/gen/skylands_isles.cpp` (`islesAt`), `src/gen/theend.cpp` + `src/gen/endlands/endlands_terrain.h` (`chunkDensity`, island top/bottom), `src/gen/nether_exact.cpp` (`OpenShape` floor/roof → distance), classic Nether density map
- Test: `tools/test_world.cpp`

**Interfaces:**
- Consumes: `landFill(b, &field)` from Task 4.
- Produces: each generator passes a field returning signed distance in blocks: density-lattice generators divide the raw density by its local gradient magnitude (finite differences on the lattice) to get distance; heightfield generators return `min(y - floor, roof - y)` (negative inside the rock between them) or `y - top` / `bottom - y` for islands.

- [ ] Step 1: Tests: on a seed/column with a gentle slope (find one with `dq-gentool profile` or scan for a 10-block run rising one block), the land surface height reconstructed from dens along that run increases monotonically by steps ≤ 0.25 block ("a gentle slope is a ramp, not a step"); in each band the reconstructed surface lies within 0.5 block of the block-solid boundary everywhere (no land where the blocks say air beyond half a block).
- [ ] Step 2: Run; expect the ramp test to fail with the fallback field.
- [ ] Step 3: Implement the fields.
- [ ] Step 4: Run `test_world`, `test_deep`; pass.
- [ ] Step 5: Commit "Smooth land: each band's own shape, not its cells".

## Part B — Drawing the land

### Task 6: The land net (pure)

**Files:**
- Create: `src/render/land_mesh.h`, `src/render/land_mesh.cpp`, `tools/test/land_test.cpp`; `CMakeLists.txt`: `add_executable(test_land tools/test/land_test.cpp)` linking `dqclient`, `add_test(NAME land COMMAND test_land)`
- Test: `tools/test/land_test.cpp`

**Interfaces:**
- Consumes: `MeshInput` (with the dens apron added in Task 7; for this task the test fills a `LandInput` directly).
- Produces:
  - `struct LandInput { static constexpr int N = 18; i8 dens[N*N*N]; BlockId ids[N*N*N]; u8 light[N*N*N]; u8 climate[N*N*2]; static int idx(int x,int y,int z); };` — cells −1..16 on all three axes around a 16³ section.
  - `#pragma pack(push,1) struct LandVertex { float px, py, pz; i8 nx, ny, nz; u8 corner; u16 mat[3]; u8 tint[3]; u8 sky, block, pad; };` (32 bytes; `corner` 0/1/2 = this vertex's weight slot; `mat` the triangle's three material ids)
  - `struct LandMesh { std::vector<LandVertex> tris; };` — 3 vertices per triangle, section-relative positions.
  - In `world/land.h` (dqcore, so physics uses the same maths): `template <class D> vec3 landDualVertex(const D& dens, ivec3 dual, bool* snapped)` where `dens(x,y,z)` returns the cell's i8 — the vertex of the dual cell whose min corner cell is `dual` (average of edge crossings; snapped to the dual cell's centre = block corner when any of its 8 cells is `LAND_CUBE`).
  - `void buildLandMesh(const LandInput& in, LandMesh& out);` — a quad (2 triangles) for every edge between a land cell (`dens<0 && !=LAND_CUBE`) and an open cell (`dens>0`) whose four surrounding dual cells all have vertices; on an edge between a land cell and a `LAND_CUBE` cell, a quad only when that cube's shape does not cover the shared face (a slab's open half, a fence, a stair's step: the same test the block mesher uses to cull a face) — its four vertices are all snapped, so it is the exact flat cell face, in the land cell's material; no quad between a `LAND_CUBE` cell and an open cell (the block mesher draws that); normals from the density gradient; material of each corner = the land cell's block; tint from climate; light from the open cells round the dual cell.

- [ ] Step 1: Tests: (a) "a land bump is closed": a sphere of land cells inside open space → every mesh edge is shared by exactly two triangles; (b) "seams agree": build two adjacent sections from one larger field → the vertices on their shared border are identical (bit-equal) on x, y and z faces and at a corner; (c) "cube in land is watertight": a `LAND_CUBE` cell embedded in a land slope, and a 3×3×2 block of cubes standing on a 1-in-2 slope → the union of land triangles plus the cubes' exposed faces (the faces whose neighbour is open) is closed; (c2) "a slab on land leaves no hole": a bottom slab on a land cell and beside one → the land face under/beside the slab's open half is drawn and the whole is closed; (d) "no land face on a cube": no triangle's edge lies on a face between a cube cell and an open cell; (e) "no land in a room": a 3×3×3 open room walled by cube cells inside land → no triangle inside the room; (f) "a gentle ramp has no steps": a field rising 1 block over 10 → triangle normals' y > 0.98 everywhere on it.
- [ ] Step 2: Run `./build/test_land`; expect failures.
- [ ] Step 3: Implement.
- [ ] Step 4: Run `test_land`; pass.
- [ ] Step 5: Commit "Smooth land: the land's surface net".

### Task 7: Meshing and drawing it in the world

**Files:**
- Modify: `src/render/mesher.h/.cpp` (MeshInput gains `i8 dens[N*N*NY]` and `bool smooth`; `gatherMeshInput` copies dens; `buildSectionMesh` calls `buildLandMesh` when smooth and skips land cells in the block paths; `MeshOutput` gains `std::vector<LandVertex> land`), `src/render/world_renderer.cpp/.h` (land VBO per section, draw pass after opaque sections), `src/world/world.cpp` (smooth sections wait for neighbours' dens before meshing)
- Test: `tools/test/land_test.cpp`, playtest

**Interfaces:**
- Consumes: Task 6's `buildLandMesh`, Task 2's `World::setDens` dirtying.
- Produces: `MeshOutput::land`; the world renderer draws it with the land shader (Task 8 provides `land.glsl`; until then a flat-shaded fallback using the same attributes).

- [ ] Step 1: Tests: "corner edit dirties all eight" (set a density at a section corner in a Smooth world → the renderer's dirty set holds the 8 sections); "a land cell is not drawn as a cube" (`buildSectionMesh` on a Smooth input emits no cube faces for land cells and some land triangles); "the sea reaches the shore" (a top water cell beside a land cell whose land surface is below the water's top: the water's top face is also emitted over that land cell at the same height, so the shoreline is where the land rises out of the water plane under the depth test; a land cell whose surface is above the water's top gets none); "a section waits for its neighbours" (a Smooth section with a missing neighbour is not submitted).
- [ ] Step 2: Run; expect failures.
- [ ] Step 3: Implement.
- [ ] Step 4: Run `test_land`, `test_mesher` (6 known), `test_world`; then a playtest: create a Smooth world (seed hello), `/tp` to a hill, a village and a beach, `/time set noon`, shots; check: no cube steps in land, no holes at the village walls, water edges clean.
- [ ] Step 5: Commit "Smooth land: drawn in the world".

### Task 8: The land shader

**Files:**
- Create: `assets/shaders/land.glsl`, `src/render/land_materials.h/.cpp` (material table)
- Modify: `src/render/world_renderer.cpp` (bind tile arrays + material table), `src/render/gl.cpp` if a helper is needed
- Test: playtest screenshots; `glslangValidator` ES compile check (the build has `glslang`)

**Interfaces:**
- Produces: `struct LandMaterial { u16 top, side, steep; u8 tint; };` (tile layer indices; `steep` = what shows on slopes steeper than ~45°: grass → dirt, dirt → dirt's own side, sand → sandstone side if any else sand); a `GL_RGBA16UI` 2D texture `uLandMats` (material id → LandMaterial) built when tiles change; shader inputs `uTiles*` (existing arrays), `uLandMats`, light/fog uniforms as `chunk.glsl`.
- Shader: triplanar in world space (scale 1 block), sharpened blend `max(abs(n) - 0.45, 0)` normalised, per-corner material blend by `corner` weights, biome tint for tint-marked pixels (as `chunk.glsl`), sky/block light, fog and the shader level's grade inputs identical to `chunk.glsl`.

- [ ] Step 1: Write a playtest script `tools/playtests/smooth_look.json` (create Smooth world; shots: grassy hill at noon, a cliff, a beach, a cave with a torch, the Nether (`/tp` into the band), the End, a Skylands isle) — record the shots before (flat-shaded fallback).
- [ ] Step 2: Implement the shader and table; `glslangValidator -S vert/frag` on the file with `#version 300 es` + `#define VERTEX`/`FRAGMENT` must compile without errors (add this check as a CTest `land_shader_es`).
- [ ] Step 3: Run the playtest; check each shot: textures at even scale, grass on flats, dirt/stone on steep, biome tint matches neighbouring grass blocks, lit like nearby cubes, no seams between sections.
- [ ] Step 4: Commit "Smooth land: textured from the pack".

## Part C — Walking on it, aiming at it, changing it

### Task 9: Standing and moving on land

**Files:**
- Create: `src/sim/land_physics.h`, `src/sim/land_physics.cpp`
- Modify: `src/sim/physics.cpp` (`gatherBoxes` skips land cells in Smooth worlds; `moveEntity` calls `landResolve`), `src/sim/creature.cpp` (`moveBox` path), `src/sim/player.cpp` (ledge/step use the land query)
- Test: `tools/test/land_test.cpp` (sim part), `tools/test_gameplay.cpp`

**Interfaces:**
- Consumes: `landDualVertex` from `world/land.h` (Task 6).
- Produces:
  - `float landSurfaceBelow(const World&, float x, float y, float z)` — the height of the land surface directly below (or at) `y` at (x, z), from the land triangles of that column's dual cells; `-INFINITY` if none within 3 blocks.
  - `float landSurfaceAbove(const World&, float x, float y, float z)` — the next land ceiling above `y`, `+INFINITY` if none within 3.
  - `BlockId groundUnder(const World&, vec3 feet, ivec3* cell = nullptr)` — the block an entity stands on: in Smooth worlds the land cell owning the surface under the feet (the surface can be up to half a block above or below the cell boundary), else the cell at `floor(feet.y - 0.05)`. Every gameplay read of "the block under the feet" goes through it (17 files today: `grep -rln 'pos.y - 0\.[0-9]' src/sim`; e.g. `physics.cpp:299` effects, soul sand, ice, magma, farmland, footsteps, campfires, creature grazing).
  - `void landResolve(const World&, Entity& e, double dt, MoveInfo& mi)` — after the box sweep: support (feet onto the surface when it is within the step height above or the entity is falling onto it), walls (horizontal motion that would put the feet below a surface more than the step height higher, or into land steeper than 50°, is cancelled on that axis), ceilings.

- [ ] Step 1: Tests (Smooth test world built from a field): "walks up a 1-in-3 slope without jumping" (W for 3 s gains ≥ 0.8 block of height, never airborne for > 0.1 s); "stands on the drawn surface" (feet within 0.05 of `landSurfaceBelow` on flat, slope and bump); "no snag on a gentle bump" (walking across a 0.3-high bump keeps ≥ 90% of walking speed); "a 1×1 shaft is enterable" (dig a 4-deep shaft; the player falls to its bottom); "a wall stops you" (a 70° face stops horizontal motion); "a creature walks the slope too" (a cow pushed up the slope); "the ground under you is the land's" (standing on soul-sand land whose surface is 0.4 above its cell's top, `groundUnder` returns soul sand and you are slowed).
- [ ] Step 2: Run; expect failures.
- [ ] Step 3: Implement.
- [ ] Step 4: Run `test_land`, `dq-test-gameplay`, `test_mobs`, `test_immersive`; pass.
- [ ] Step 5: Commit "Smooth land: walked on as drawn".

### Task 10: Aiming at land; townsfolk on it

**Files:**
- Modify: `src/sim/physics.cpp` (`raycastBlocks` tests land triangles in land cells), `src/sim/npc_path.cpp` / `npcStandAt`
- Test: `tools/test/land_test.cpp`, `tools/test_npc_paths.cpp` (smoke), `tools/test_villagers.cpp`

**Interfaces:**
- Produces: `RayHit` for land: `block` = the land cell owning the hit triangle, `point` = the hit on the triangle, `normal` = the nearest axis of the triangle normal, plus new field `vec3 surfNormal` (the triangle normal; zero for cube hits).

- [ ] Step 1: Tests: a ray at a slope hits the triangle point (within 0.01) and reports the cell under that point; a ray passing above the slope's surface but through the cell box misses that cell; `npcStandAt` on a slope returns the surface height.
- [ ] Step 2–4: Run red, implement, run green (`test_land`, `test_villagers`).
- [ ] Step 5: Commit "Smooth land: aimed at as drawn; townsfolk stand on it".

### Task 11: Digging, placing, and the Land / Cube toggle

**Files:**
- Modify: `src/sim/controller.cpp` (break), `src/sim/build.cpp` (place), `src/input/input.h/.cpp` (`Act::LandMode`), `src/common/settings.h` (default binds), `src/sim/player.h` (`bool landMode = true`, saved), `src/render/item_layers.cpp` + `src/render/char_layer.cpp` (held terrain block drawn as a lump in Land mode), `src/ui/hud.cpp` (small indicator in Smooth worlds), controls screen
- Test: `tools/test_gameplay.cpp`, `tools/test/land_test.cpp`

**Interfaces:**
- Produces: `void landDig(World&, ivec3 cell)` (id → air, dens → `landEncode(+0.5f)`), `void landPlace(World&, ivec3 cell, BlockId, bool asLand)` (`asLand`: id + `landEncode(-0.5f)`; else id + `LAND_CUBE`); the lump model: `VoxelModel landLumpModel(BlockId)` (a rounded blob from the block's top/side tiles, cached).
- Defaults: keyboard `L`; pad: Sneak + PlaceMode chord; remappable; per local player; toast "Placing: land" / "Placing: cubes".

- [ ] Step 1: Tests: digging a land cell leaves `dens > 0` there and the surface height at its centre drops by ≥ 0.6; digging straight down 4 cells makes a shaft the player can enter (reuse Task 9's check); Land-mode dirt placed in a pit raises the surface at the pit's centre to within 0.2 of its neighbours ("it melts in"); Cube-mode dirt is `LAND_CUBE` with an exact cube; the toggle flips `landMode`, persists through save/load, and is per player in split screen; a non-terrain block (planks) always places as a cube.
- [ ] Step 2–4: Run red, implement, run green (`dq-test-gameplay`, `test_land`); playtest: dig a hole, refill in both modes, screenshots of the lump and the cube in hand.
- [ ] Step 5: Commit "Smooth land: dig it, put it back as land or as a cube".

## Part D — Free placement (all worlds)

### Task 12: Placement records

**Files:**
- Create: `src/world/placement.h`, `src/world/placement.cpp`
- Modify: `src/world/chunk.h/.cpp` (store + codec header key `"pr"` with `"prv":1`), `src/net/*` (BLK variant `"p"`), `src/world/shapes.cpp` (boxes apply the record), `src/render/mesher.cpp` + model renderers (apply transform)
- Test: `tools/test_world.cpp`, `tools/test_shapes.cpp`, `tools/test_net.cpp`

**Interfaces:**
- Produces: `struct PlaceRec { i8 dx = 0, dz = 0; i8 dy = 0; u8 yaw = 0; i8 tiltX = 0, tiltZ = 0; };` — dx/dz/dy in 1/16 block, yaw in 1/16 turns (22.5°), tilt in degrees; `const PlaceRec* World::placeRec(int x,int y,int z) const`, `void World::setPlaceRec(int x,int y,int z, const PlaceRec&)`, `void World::clearPlaceRec(...)` (cleared when the block changes). Stored in `Chunk::placeRecs` (`std::unordered_map<u16 colIdx... per section>` — builder's choice).

- [ ] Step 1: Tests: set/get round-trip; cleared when the block is replaced; encode/decode round-trip; a guest sees it; a shaped block's boxes move by (dx,dz) and stay inside its cell (any record that would push a box outside is clamped at set time).
- [ ] Step 2–4: red → implement → green (`test_world`, `test_shapes`, `test_net`).
- [ ] Step 5: Commit "Free placement: where a thing sits in its cell".

### Task 13: Placing where you aim, turned to your look

**Files:**
- Modify: `src/sim/build.cpp` (`placeBlock` computes the record from `hit.point`, look yaw, block kind), `src/data` (a block flag `freePlace: true` on the kinds the spec lists: torches, lanterns, candles, furniture, anvils, pots, plants, saplings, signs, item frames, heads; Task 14 adds the containers and stations)
- Test: `tools/test_gameplay.cpp`, playtest

**Interfaces:**
- Produces: `PlaceRec placeRecFor(const BlockDef&, vec3 hitPoint, ivec3 cell, int hitFace, float lookYaw)` — offset from the hit point snapped to 1/16 and clamped by the block's footprint; yaw from look in 1/16 turns for furniture/containers, free (nearest 1/16) for small things; floor placement only (walls keep today's wall meta in Classic worlds).

- [ ] Step 1: Tests: aiming at the cell's −x quarter puts a candle's dx ≤ −4; a bench placed looking 30° gets yaw 1 or 2 (22.5° steps); a footprint near the edge is clamped inside; a torch on a wall in a Classic world keeps meta 1..4 and dx/dz 0.
- [ ] Step 2–4: red → implement → green; playtest shots of a candle row and a turned bench.
- [ ] Step 5: Commit "Free placement: set down where you aim".

### Task 14: Containers and stations as models

**Files:**
- Modify: `data/blocks.json` (render MODEL + boxes for: every chest kind, barrel kinds, furnace, blast furnace, smoker, crafting table, smithing/cartography/fletching tables, loom, trommel, other hands-on full-cube stations; `freePlace: true`), `src/assets/*` (models built from their pack tiles, a little smaller than a block: 14/16 footprint, 15/16 tall unless the station's look needs full height), `src/sim/build.cpp` (`chestPartner`: two chests side by side, same yaw, snap and join), `src/sim/*hands*.cpp` (hands-on hit areas follow the model + record), hopper/redstone adjacency stays per cell, `src/render/chest_layer.cpp`, `src/render/furnace_layer.cpp`
- Test: `tools/test_gameplay.cpp`, `tools/test_redstone.cpp`, playtests `containers`, `furnace`, `stations`, `sieve`

**Interfaces:**
- Consumes: Tasks 12–13.
- Produces: the listed blocks are no longer `landCubeBlock` (they are models: land runs on under them in Smooth worlds) and no longer opaque to light/face culling.

- [ ] Step 1: Tests: two chests placed side by side facing the same way form a double chest; a hopper above a free-placed barrel fills it; a furnace's hands-on fuel/ore spots work after a turn of 45°; the trommel's hopper and firebox work; light passes beside a chest (the cell above-beside is lit as before ±1).
- [ ] Step 2–4: red → implement → green; playtest screenshots of each remade model in a Classic world.
- [ ] Step 5: Commit "Free placement: chests, barrels, furnaces and stations are models".

### Task 15: Set down on the ground and against walls

**Files:**
- Modify: the existing "set it down" path (sneak-place of loose items; `sim/build.cpp` / ground storage code), its renderer
- Test: `tools/test_gameplay.cpp`, playtest

**Interfaces:**
- Produces: ground layouts in a cell: `enum class GroundLayout { One, Two, Four, Stack };` chosen by the item kind and what is already there; `lean`: an item set down against a wall (the hit face is vertical, the cell beside is solid) is drawn leaning on it at 20–30°.

- [ ] Step 1: Tests: two tools set down in one cell sit side by side; four small items sit in quarters; ingots/planks stack; a sword set down against a wall records `lean`.
- [ ] Step 2–4: red → implement → green; playtest shots.
- [ ] Step 5: Commit "Free placement: things set down in layouts, leaning on walls".

### Task 16: Sitting on smooth land

**Files:**
- Modify: `src/sim/build.cpp` (in Smooth worlds `dy` from `landSurfaceBelow` at the footprint; small items' tilt from the surface normal; wall-mounted things attach to land at the hit with the surface normal), `src/render/mesh_plants.cpp` + carpets/snow layers/leaf litter paths (render at the land surface height in Smooth worlds), `src/gen/*` (generated covers and plants record their dy)
- Test: `tools/test/land_test.cpp`, playtest

- [ ] Step 1: Tests: a chest placed on a slope rests with its base on the surface (dy within 1/16 of the surface under its centre, no tilt); a torch on a slope tilts toward the surface normal (≤ 30°); a generated flower's base is on the surface (within 1/16); a snow layer follows the land.
- [ ] Step 2–4: red → implement → green; playtest shots of a camp on a slope (bench, chest, torch, flowers).
- [ ] Step 5: Commit "Smooth land: things sit on it".

## Part E — Grown trees (all new worlds)

### Task 17: The grower and its species

**Files:**
- Create: `src/gen/tree_grow.h`, `src/gen/tree_grow.cpp`, `data/tree_species.json`, `tools/test_trees.cpp` (+ CMake `test_trees` linking dqcore)
- Modify: `data/blocks.json` (branch blocks for every wood lacking one: gum, willow, rubeus, thorn, the fruit trees, sunwood, skyroot, golden oak, and the End's tree woods), `src/core/registry.cpp` if branch registration needs it

**Interfaces:**
- Produces: `struct TreeSpecies { std::string key, wood, branch, leaves; float trunkMin, trunkMax, girthMin, girthMax, taper, curve, limbAngle, limbMin, limbMax, twigDensity, leafDensity; std::string crown; /* round|cone|spread|weep|column|umbrella|helix|... */ };`, `const TreeSpecies* treeSpecies(const std::string& key)`, `struct TreeCell { ivec3 at; bool leaf; u8 radius; };`, `void growTree(const TreeSpecies&, u32 seed, int size /*0..2*/, std::vector<TreeCell>& out)` — cells relative to the trunk's base (0,0,0) at the soil.
- Species: every non-mushroom tree the game has (the Overworld's 18 kinds plus gum, willow, rubeus, thorn, fruit trees; the Skylands' sunwood, skyroot, golden oak; the End's pythadendron, dragon tree, lucernia, umbrella tree, tenanea, helix tree, lacugrove and the other woody growths). Mushrooms and fungi are not species here.

- [ ] Step 1: Tests per species × 20 seeds × sizes: every branch cell is face/edge/corner-connected to the trunk base ("nothing floats"); every leaf cell is within 3 of a branch cell; the reach stays within `TREE_REACH` (new constant, the quick reject's limit, ≥ the largest species); trunk radius non-increasing upward along the main stem; crown leaf count ≥ 1.5× today's tree of the same kind (fuller); deterministic for a seed.
- [ ] Step 2–4: red → implement → green.
- [ ] Step 5: Commit "Trees: a grower for every kind".

### Task 18: Planting them

**Files:**
- Modify: `src/gen/trees.cpp` (`treesForChunk`/`writeTree` use `growTree` for terrain version 27+, quick reject at `TREE_REACH`, `placeTrees` looks far enough), `src/gen/skylands.cpp`, `src/gen/theend_lands.cpp` (their trees through the grower), `src/gen/generator.h` (`genVersion` 27 note; `GEN_LAND` → 27), `src/sim/dyntree.cpp` (sapling growth follows the species' shape), `src/sim/controller.cpp` (`scanTreeAt` reach for big trees; falling tree uses the parts)
- Test: `tools/test_world.cpp`, `tools/test_trees.cpp`

- [ ] Step 1: Tests: a terrain-27 forest chunk's trees are all whole (no cut-off part at chunk borders: generate a 3×3 block of chunks and check every tree's cells are present); terrain-26 chunks are unchanged byte-for-byte (existing worlds keep their trees); felling a grown oak takes all its wood (reuse the 2026-11-28 tests); a sapling grows into the species' shape over 400 signals; in a Smooth world every generated tree's trunk base cell is the open cell right above a land cell (no tree on a cube, none in the air).
- [ ] Step 2–4: red → implement → green (`test_world`, `test_trees`, `test_life`).
- [ ] Step 5: Commit "Trees: new worlds grow the new trees".

### Task 19: Drawing trees as wood and leaves

**Files:**
- Create: `src/render/tree_mesh.h`, `src/render/tree_mesh.cpp`
- Modify: `src/render/mesher.cpp` (branch cells and leaf blocks go to the tree mesher instead of cubes/rods), `src/render/creature_layer.cpp` (falling trees), `assets/shaders/chunk.glsl` only if a new sway mode is needed
- Test: `tools/test/land_test.cpp` (tree mesh part) or `test_mesher`, playtest

**Interfaces:**
- Produces: `void emitBranch(MeshCtx&, const MeshInput&, ivec3 cell)` — a tapered segment from the cell centre toward each connected branch neighbour, radius from meta, gentle curvature from a position hash, bark from the wood's log side tile (end grain from the top tile); `void emitLeafCluster(MeshCtx&, const MeshInput&, ivec3 cell)` — 3–5 crossed leafy cards from the leaf tile, each extending up to 0.35 beyond the cell, random turn from a position hash, Sway::Leaves, cutout; in Smooth worlds the trunk's lowest segment reaches down to the land surface. Defines the setting `std::string foliageDetail = "high";` (`low` | `medium` | `high`) in `common/settings.h`, defaulted per graphics preset (Android and potato presets `low`), on the video options screen; Low draws today's cube leaves.

- [ ] Step 1: Tests: a branch cell connected up and east emits geometry reaching both neighbour faces; a lone leaf block emits ≥ 3 cards; with detail Low, leaves are cubes; a Smooth trunk base's lowest vertex is within 1/16 of the land surface.
- [ ] Step 2–4: red → implement → green; playtest shots of each biome's forest in a new Classic and a new Smooth world, a felled tree falling.
- [ ] Step 5: Commit "Trees: drawn as grown wood and leafy crowns".

## Part F — Foliage, far land, finish

### Task 20: 3D foliage and the Foliage detail setting

**Files:**
- Create: `src/render/foliage3d.h`, `src/render/foliage3d.cpp`
- Modify: `src/render/mesh_plants.cpp` (Cross plants → 3D models from their sprites: extruded voxel tufts/flowers/ferns/bushes, per-instance turn/size/lean from a position hash; Smooth worlds: base at the land surface, lean with its normal), uses Task 19's `foliageDetail` setting
- Test: `test_mesher` additions, playtest, bench

- [ ] Step 1: Tests: a grass block's tuft emits more than a cross's 2 quads at "high" and exactly today's cross at "low"; in a Smooth input a flower's lowest vertex is within 1/16 of the land surface.
- [ ] Step 2–4: red → implement → green; playtest shots meadow/forest floor, Classic and Smooth.
- [ ] Step 5: Commit "Foliage: 3D plants, and a setting for slow machines".

### Task 21: Smooth far land; Android shaders; performance

**Files:**
- Modify: `src/render/distant_build.cpp` (Smooth worlds: tiles meshed as a smooth heightfield from `DimGenerator::sample()` heights at the LOD spacing, same material/tint rules; Classic unchanged), the `android` branch is not touched in this plan — but every new shader passes the ES check (CTest `land_shader_es` and an equivalent for any other new shader)
- Test: playtest screenshot of the horizon; `tools/bench/run.sh` before/after

- [ ] Step 1: Record a bench baseline (`SDL_VIDEODRIVER=offscreen tools/bench/run.sh build/dokuquest <settings> /tmp/bench_before`) on a Classic world at the commit before Task 6.
- [ ] Step 2: Implement smooth far tiles; screenshot the horizon from a Smooth hilltop: near and far land join without a visible change of style.
- [ ] Step 3: Bench a Smooth world and a Classic world now; targets: Classic within ~10% of the baseline frame time; Smooth section mesh time ≤ 1.5× Classic's; record numbers in the commit message.
- [ ] Step 4: Commit "Smooth land: the far land too; measured".

### Task 22: Whole-feature verification and handoff

**Files:**
- Modify: `docs/CHANGELOG.md` (an Unreleased section drafted for the owner, ending "Removed Herobrine."), `docs/HANDOFF_NEXT.md` or a new handoff note
- Test: every suite, every playtest, smoke as CI

- [ ] Step 1: Build all; run every test suite (≤4 at a time; `test_net` alone; `test_npc_paths` with a 60-minute limit) — all green except the six known mesher checks.
- [ ] Step 2: Run all playtests on this build and on the pre-plan build; any newly failing playtest is fixed or explained.
- [ ] Step 3: CI smoke (create world, reopen/tree/menu_keys, launcher tabs, server) — exit 0, no `[error]`, no crash.
- [ ] Step 4: Screenshot tour of a Smooth world (all four bands, village, dungeon entrance, cave, beach, forest, night) and a new Classic world (trees, foliage, placement) — review each for the anti-goals.
- [ ] Step 5: Write the owner's "check by hand" list and the draft changelog; commit "Smooth worlds: ready for the owner to play".
