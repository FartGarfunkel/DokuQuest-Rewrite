# Smooth SDF land — design

Date: 2026-11-26. Status: proposal. Nothing here is approved until Matt says so. No gameplay code until then.

Partner asked for DokuQuest’s continents, biomes, mountains, overhangs, rivers, and oceans drawn as true signed-distance land (the model in the voxel-tools smooth-terrain docs and the other links in `docs/HANDOFF_SMOOTH_TERRAIN_REWRITE.md`), with cube buildings still in the same world, TUG-style 1×1 field brushes so a shaft is walkable, a land/cube place toggle on every input scheme, and a repair that restamps generated ground.

This document is the analysis and the rules. File-level plans come after approval, under `docs/superpowers/plans/`. A phase that cannot name its exit test does not start.

## Intent

Natural ground is one continuous volume. Hills roll. Cliffs and cave mouths are the same field. Biomes still decide grass, sand, snow, and what grows. Rivers join lakes to the sea. Oceans sit in the beds. You mine with a player-sized cube bite that the mesher keeps smooth, so flattening a pad means working around it, and a 1×1 hole straight down is a shaft you can enter. Dirt, stone, and cobble can melt back into that field, or sit as cubes for building, chosen with a toggle. Stairs, barrels, chests, paths, and furniture stay cubes.

Success is a new Overworld you can walk, mine, and patch tonight that no longer reads as a staircase of cells. Failure is meshing occupancy and calling it smooth, a second world grid beside the block grid, or stealing the existing slab/stair place bind.

## Why now

The live tree already has an i8 field, marching cubes (`emitMarching` / `emitFieldMesh`), and `smoothGround`. `stampField` copies the same 4×8×4 occupancy lattice `fillV14` uses to decide stone vs air. Near the surface that occupancy crosses zero in about one cell (`dq-gentool profile hello 8 8`: surface ~y 35–36). Marching cubes on that field is a slightly rounded cell world. When neighbours are missing, the mesher draws ordinary cubes. `emitSurfaceNet` still skins binary solid/air when smooth is off. `Act::PlaceMode` (R / D-pad up) already flips slabs and stairs; it must keep doing that.

`OverworldGen::landHeight(x, z)` already returns a continuous blend of the land-without-caves height on the 4-block lattice. That is the height the field should be built from. `riverFlow` exists and is unused on v14 worlds (`rawColumn` returns before the river carve).

## Hard rules

- Work in `/home/matt/Documents/DokuQuest-Rewrite-main` on `moving-structures`. Do not edit `/home/matt/Documents/DokuQuest-Smooth`. Do not use `build-grok/`. Do not commit unless asked.
- Do not name other games in `src/`, `data/`, UI strings, or patch notes. Study trees stay local and unread by the game.
- `GEN_LAND` stays 26. Do not make the upgrade button force this onto old saves. Gate on `smoothGround` (already on for new worlds). Old saves that never wrote the key already default on; a world that wrote `smoothGround: false` stays cubes.
- Do not bump the chunk format (`DQC1`). Density is the `'G'` trailer of 65536 i8 samples (see Saves). Old readers ignore it.
- One sim unit stays one cell. Do not introduce a second grid. Block ids remain for items, ores, trees, fluids, redstone, and cube objects. The field is what land looks like and what you walk on.
- Do not call `emitSurfaceNet` when `smoothGround` is on. Do not add `g_own` / `structureSolid` / `seal` special cases to “fix” holes.
- Do not steal `Act::PlaceMode` (R, D-pad up, slab/stair flip). Land vs cube is a separate action.
- Known pre-existing test failures (six `white_bed` carve checks) stay. Do not weaken them.

## Goals

- Natural Overworld ground is a signed distance field: negative inside, positive outside, zero the surface, gradient about 1 cell per cell of distance (voxel-tools 8-bit SDF, clamped near the surface).
- Continents, climate, biomes, mountain layout, and sea level come from the existing v14 router (`landHeight`, surface rules, biome features). They are not a new noise world.
- Overhangs and caves are 3D terms in the same field.
- Rivers exist on new land: a channel in the field toward the sea, water in the channel. Oceans fill where the field is air and `y` is at or below `seaLine()`.
- Mesh is marching cubes (Transvoxel later, not this pass) with triplanar land texturing and biome/slope/depth weights. No per-cell `fract` UV on grass-block faces for natural ground.
- Collision for the player and creatures against natural ground uses the field (walkable ramps, shaft walls). Cube objects keep cube boxes.
- Mine/place on natural ground uses a 1×1×1 cube brush on the field. The isosurface stays smooth. A 1×1 vertical shaft is passable (player width 0.6, height 1.8). Flattening a terrace takes neighbouring bites.
- Dirt, stone, cobble (and other `fieldTerrainBlock` materials) in **land mode** add to the field and become ground. In **cube mode** they plant a cube and push the field off its faces (`FIELD_OBJECT`).
- A remappable toggle switches land vs cube on keyboard, mouse, and every controller, including split-screen (each local player has their own mode). HUD shows the mode.
- Repair restamps the generated field (and natural block ids) in a brush, and leaves player-placed cubes and structures.
- Structures, stairs, barrels, chests, path blocks, ice, logs, leaves, and player-placed cubes stay cubes.

## Non-goals

- Nether, End, and non-v14 Overworld stay cubes this pass.
- Transvoxel LOD seams, far-land SDF, and a new shader language.
- Sphere/rounded-cube brushes as extra tools (the 1×1 cube brush is the pick and the place).
- Changing `GEN_LAND`, cell size, or player metrics.
- Replacing biome generation, trees, villages, or loot.
- Triangle-perfect rigid body physics. Field sampling / height from `fieldBlockFloor` plus shaft walls is enough.
- Fixing the six `white_bed` carve tests.

## Anti-goals

- Occupancy (solid/air) stored in the field and meshed. That is the current `stampField` and it looks like cells.
- `emitSurfaceNet` as the land mesh.
- Drawing cubes for a section because eight neighbours are not ready. Wait, then mesh.
- Terrain-place stealing R / D-pad up from slab orientation.

## Approaches

1. **Mesh v14 occupancy.** Stamp `final_density` as today, add brushes and the toggle. Rejected. The zero set is still a cell staircase. Partner has been looking at that all day.

2. **New SDF world.** Replace generation with a height-noise field and paint biomes on it. Rejected. Partner asked to keep this world’s continents, rivers, oceans, mountains, and biomes.

3. **This world’s shape, as a real SDF. Chosen.** Build the field from `landHeight` plus cave/overhang/river terms. Keep block ids for gameplay. Mesh and collide the field. Cube brush edits. Land/cube toggle. Repair restamps.

## Field

Sign convention stays: generator helpers may be positive-inside; stored i8 is **negative inside, positive outside**, same as `quantizeField` today.

### Land term

For each sample `(x, y, z)` in a chunk (and the neighbour apron the mesher already gathers):

```
h = landHeight(x, z)          // already: bilinear 4-block blend of v14Surface corners
d_land = h - y
```

Builder call: sample **float** zero-crossings of `sloped_cheese` (or the existing surface node) at the 4-block lattice, then interpolate those floats, instead of rounding `v14Surface` to an int first. Integer corners make 4-block ramps; float corners keep mountain shoulders. Tune in the first mesh tests. Do not sample occupancy at every cell and call it distance.

### Overhangs

Add a 3D wrinkle with amplitude of a few cells, from existing jaggedness / 3D density, **low-pass** so it folds a slope into a lip and does not recreate one-cell stairs:

```
d = d_land + overhang(x, y, z)
```

Keep the crust shut (voxel-tools and the abandoned `landform.cpp` both do this): within ~8 cells of `h`, overhang cannot punch holes through the surface.

### Caves

`final_density` includes caves; `v14Surface` / `sloped_cheese` is the land without them. Below the crust, where the occupancy says the cheese was eaten, subtract a cave term as distance, not as a 0/1 fill:

```
if y < h - crust:
  d = min(d, caveSdf(x, y, z))
```

`caveSdf` is the builder’s conversion of the existing cave nodes (cheese / spaghetti / entrances) into a field whose gradient is usable. Distance-transform of binary cave air is allowed if the node values are too steep. Tunnels must be walkable (player 0.6 × 1.8).

### Rivers and oceans

On v14, `rawColumn` currently skips the river carve. New land:

- A river field (reuse `riverNoise` / `riverFlow` where it already points downhill) lowers `h` toward `seaLine()` in a channel a few cells wide, with bank falloff.
- After the field exists, **water is still water blocks** in cells that are outside the land (`d > 0`) and at or below the local water surface (sea, or the river surface). Swimming, buckets, and ice stay the fluid system.
- Springs that flood the map stay a separate bug (`HANDOFF_GROK_2026-11-22_TERRAIN_ANOMALIES.md`). Do not re-enable the old 2D river carve on occupancy.

### Quantization

`quantizeField` today is `round(-d * 64)` and saturates occupancy. For a true SDF, store with a scale that keeps about ±10 cells of distance in i8 (voxel-tools style), e.g. `round(clamp(-d * 12, -127, 127))` with the same sign flip. Exact scale is a builder call; the test is that a 3-cell slope has several distinct i8 steps, not ±127 on either side of one face.

Edits still use `FIELD_AIR`, `FIELD_SOLID`, `FIELD_OBJECT` as clamps on the eight corners of a cell.

### Block ids

`fillV14` still writes stone/dirt/grass/ores/caves as cells so loot, spawning, and trees work. The mesh and the feet ignore those cells when the field is ready. After a land-brush edit, update both: the field, and the ids inside the brush (air on dig, the placed material on fill). Player-placed cubes and structures set `placed` / stay out of `fieldTerrainBlock` as today.

### Stamp timing

`DimGenerator::stampField` still runs after generate. Rewrite `OverworldGen::stampField` to the SDF above. `carveFieldChunk` still pushes structure/object corners out once neighbours exist. Do not stamp occupancy “and also” the SDF.

When `smoothGround` is on and the eight neighbours are missing, **do not mesh cubes**. The section waits (`fieldReady` false means no land mesh yet, not a cube fallback). `WorldRenderer::submit` must honour that. Remesh when the last neighbour arrives (already dirtied in `world.cpp`).

## Mesh

- `emitFieldMesh` is the only land pass when `fieldReady`.
- Triplanar world-space UVs, scale like a material sheet, not `fract(p.x)` per cell. Grass/dirt/stone/sand weights from biome, slope (`normal.y`), and depth below `h`. Vertex colours or packed weights on `ChunkVertex` if the shader needs them; builder chooses the smallest change to `chunk.glsl` that stops the painted-cell look.
- Hide natural `fieldTerrainBlock` cubes (`g_own` as a one-line “this cell is land”). Do not use it to guess faces.
- Water, lava, plants, and cube objects use the existing cube/shape passes.

## Collision

`fieldBlockFloor` already returns a 4-corner height for a cell. Extend so:

- Walking uses the field surface (ramps).
- A 1×1 shaft (all eight corners of the cell pushed to `FIELD_AIR`) has walls and is enterable; the player AABB (0.6 × 1.8) fits.
- Steep walls (`mx - mn` already bails out of the floor helper) stay walls.
- Cube objects keep `gatherBoxes` cubes.

Do not leave the player standing on id-grid cubes under a smoother mesh.

## Dig and place

Brush: axis-aligned **1×1×1 cube** on the field, centred on the targeted cell (the block the pick currently hits). That is the voxel-study default cube brush, not a sphere. Marching cubes rounds the visual lip; the air volume is a cell, so a vertical mine is a shaft.

- Survival mine of `fieldTerrainBlock` in land: `FieldEdit::Dig` on that cell, drop the item as today, set the cell to air.
- Land-mode place of dirt / stone / cobble / other land materials: `FieldEdit::Fill` (or solid pull on corners) plus set ids to that material. The hill closes.
- Cube-mode place of those same items: existing place, `FieldEdit::Object`, `placed` bit.
- Non-land items (planks, barrels, stairs, …) always cube-place.
- Creative break/place follows the same brush vs cube split.

Flattening a pad is many neighbouring cell brushes. One click never levels a 5×5.

## Land vs cube toggle

New action `Act::Land`, id `"land"`, label **"Land / cube place"**.

- Keyboard default: `KeyL` (Sit stays G, Map stays M, PlaceMode stays R).
- Pad: every face and D-pad button is already bound. Default mapping is **Sneak + PlaceMode** (Shift / B, then R / D-pad up) so every controller works on day one without stealing slab flip. The action is still in Controls and can be rebound to a single pad button.
- Each local player (split screen) has their own `landMode` bit on `PlayerController`, saved in the player extra the same way other toggles live for the session. Not a world setting.
- HUD: a small “Land” / “Cube” next to the hotbar, and a toast on toggle (`Placing: land` / `Placing: cubes`), same pattern as the slab-mode toast.
- `Act::PlaceMode` unchanged: vertical slabs and upside-down stairs/trapdoors.

## Repair

A dedicated use (builder: sneak+use with empty hand on land, or a later “restore land” tool — pick the empty-hand chord so it works on pad without a new item). Restamp generated SDF and natural ids in a 3×3×3 (builder may widen) around the target. Skip cells in `placed` and structure cubes. This is how a scarred hill is made whole.

## Saves and versions

Live codec (`src/world/chunk.cpp`): `'G'` is “the field the mesh uses.” `'F'` was the first occupancy cut that carved slopes back into stairs; `decodeChunk` skips `'F'` and loads `'G'`. Tests already assert that `'F'` does not load.

Builder call (locked here): **keep `'G'`**. New `stampField` writes SDF bytes into `'G'`. Do not add `'H'`. Do not start loading `'F'` again. Do not migrate occupancy `'G'` in place.

- New chunks: SDF in `'G'`.
- A chunk that already has occupancy in `'G'` (today’s `smoothGround` worlds) stays occupancy until repair restamps that chunk or the land is generated fresh. Player field edits in that occupancy survive; they also stay occupancy until repair.
- Do not bump `GEN_LAND`. An “upgrade terrain” click must not rewrite this onto an old map.

## Tests

Keep `./build/test_world` and `./build/test_mesher`. Add cases (new file, e.g. `tools/test/mesher_sdf_land_test.cpp`):

1. Isolated SDF bump: `emitMarching` produces a closed surface, no holes.
2. 1×1 dig: eight corners of the cell are outside; a 0.6×1.8 AABB centred in the cell does not intersect the field.
3. Adjacent land-place of dirt closes a 1-cell pit (zero crossing moves).
4. Cube-place cobble next to land: cube faces visible; field corners at `FIELD_OBJECT` or outside.
5. Chunk-edge field: shared face closed; no missing triangles on either side.
6. Structure cube in land: shared faces visible.
7. `landHeight` field on a known seed column matches a ramp, not a one-cell step, across a 4-block lattice step of 1.

Do not weaken the six `white_bed` checks.

## What is left to the builder

- Exact SDF scale, overhang amplitude, cave conversion, river width, triplanar packing, and the repair chord vs a later item.
- Whether `ChunkVertex` gains material weights or the shader infers from climate + normal.
- Default pad chord vs a dedicated bind if a free button is found in Controls.
- Locked: density trailer stays `'G'`; `'F'` stays skipped.

Do not change the chosen approach, the 1×1 cube brush, the separate Land action, or `GEN_LAND`.

## References (technique only)

- https://voxel-tools.readthedocs.io/en/latest/smooth_terrain/
- https://users.csc.calpoly.edu/~zwood/teaching/csc572/final17/tcdahl/index.html
- https://github.com/Zylann/godot_voxel
- https://github.com/JorisAR/GDVoxelTerrain
- https://github.com/Javier-Garzo/Marching-cubes-on-Unity-3D
- https://github.com/DXGatech/Smooth-Infinite-Voxel-Terrain
- Local study: `landHeight` / `stampField` in `src/gen/overworld.cpp`, field mesher in `src/world/terrain_field.cpp` and `src/render/terrain_mesh.cpp`. Do not copy `tug-decompiled/src/voxel_mesh.cpp` (that path emits 1 m cubes).
