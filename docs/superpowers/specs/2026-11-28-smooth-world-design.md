# Smooth worlds, grown trees, 3D foliage and free placement — design

Date: 2026-11-28. Status: for the owner's approval. Supersedes `docs/HANDOFF_SMOOTH_TERRAIN_REWRITE.md`,
`docs/HANDOFF_TERRAIN_FIX.md` and `docs/superpowers/specs/2026-11-26-smooth-sdf-land-design.md` (none of their code survived;
the tree is alpha.41 plus the 2026-11-28 fixes). Per the repo rules, no other game is named here: "the reference look" means
the owner's screenshots and local study notes, kept outside the repo.

## Intent

The owner wants worlds that read as natural, organic land instead of a grid of cubes: rolling hills, cliffs, beaches,
ravines, caves and overhangs as smooth shapes, the resource pack's textures laid over them and blended between biomes;
trees that look grown (tapered, curving trunks and limbs, full leafy crowns); 3D foliage; and torches, benches and the rest
set down where you aim on that land rather than snapped to a cube grid. Buildings, dungeons, villages and anything a player
builds stay crisp cubes. It is the game they have (same scale, items, combat, RPG, structures, multiplayer, Android), with
organic land. Earlier attempts failed by skinning the surface only, by keeping a second grid that disagreed with the first
(holes at house walls, floating trees, objects not sitting on the ground), and by never making caves and the other
dimensions smooth.

Success: in a new Smooth world, you walk up a gentle hill without jumping, see no cube steps anywhere in natural ground in
any of the four bands (Skylands, Overworld, Nether, End), never see a hole where land meets a structure or a placed block,
dig a 1×1 shaft you can climb down, put dirt back and watch it melt into the hill (or set it as a cube), see trees and
plants grow out of the ground and not float, and play it with a friend on PC or Android.

## Goals

1. A **Smooth Terrain** choice on the create-world screen. Classic worlds are untouched; an existing world never changes type.
2. In Smooth worlds, every band's natural ground (surface, caves, ravines, overhangs, sea floors, floating isles, the
   Nether's floors and roofs, the End's islands) is a smooth surface. Same block scale as now; one block is one cell.
3. Structures (villages, dungeons, temples, mineshafts, towers, everything the structure writer places) and player-placed
   blocks stay exact cubes and models; land meets them with no gap.
4. Pack textures on the land, projected so their scale is even in world space, blended between materials and biomes, with
   slope rules (flats show their top, steep sides show their side / the stone beneath).
5. Mining takes about a block of land and leaves a smooth hollow; a straight 1×1 shaft down is enterable. A placed natural
   material in **Land** mode melts into the ground; in **Cube** mode it is an exact cube. A toggle switches the two on
   keyboard, mouse and every controller; the held block shows a rounded lump or a cube to say which.
6. Collision, targeting and placement follow the same surface that is drawn.
7. New trees on all new land (Classic and Smooth): grown from a branching generator per species and biome, drawn as tapered
   curving wood with full 3D leaf clusters; they still chop, fall, grow, save and sync as today.
8. 3D foliage (grass, flowers, ferns, bushes) on all new land, sitting on the ground and leaning with it in Smooth worlds.
9. Free placement in all worlds: torches, furniture, stations, plants and similar models sit where you aim within the cell,
   turned by your look, on the surface height (and, for small things on Smooth land, tilted to the slope).
10. Far terrain ("see forever") is smooth in Smooth worlds, so near and far agree.
11. Multiplayer and Android: same protocol and same results on both; GLES 3.0 shaders.

## Non-goals

- Changing the block size, player size, or item scale. (The owner rejected a shrunken world on 2026-11-25.)
- Converting existing worlds, or switching a world between Classic and Smooth after creation.
- Round sphere-brush digging (the owner picked block-sized digging that stays smooth).
- A second, finer density grid beside the block grid (rejected approach, below).
- Copying code, models or textures from the reference games (copyrighted; the game is public). Techniques only.
- Rewriting combat, RPG, structures' layouts, mobs, redstone, or the Classic world's terrain.

## Anti-goals (it fails even if it "works")

- Any visible gap or missing face where land meets a cube, a structure, a placed block or a chunk edge.
- Trees, plants, torches or objects floating above or sunk into the drawn ground.
- Having to jump on slopes that look walkable; snagging on invisible box corners.
- Collision, targeting or lighting that disagree with what is drawn.
- Structures deformed, buried or perched by the land.
- Natural ground in a Smooth world that still reads as cubes (including the Nether and the End).
- Breaking Classic worlds, saves, crossplay or the Android build.

## Constraints (how the engine is today)

From the 2026-11-28 code map (file references are the builder's starting points):

- **Storage** (`world/chunk.h`): `Section` has per-cell `blocks`, `meta`, `carve`, `coat`, `light`, `rgb`; chunks keep
  `blockEntities`, `attach`, `climate`, `placed` (host-only, set by the `blockPlace` event). `Chunk::set` resets carve and coat;
  `Chunk::compact` frees all-air sections. New per-cell data needs its own array and must survive compaction where it matters.
- **Codec** (`world/chunk.cpp` `encodeChunk`/`decodeChunk`): "DQC1", JSON header with optional versioned keys, RLE blocks,
  then letter trailers ('C' climate). Unknown trailing bytes are ignored, so a new trailer letter is the compatible way in.
- **World options**: `LevelInfo` (`sim/level.h`) `rules` json reaches the generators through `WorldGenOptions`
  (`Level::Level` copies `rules.immersive` → `looseGround`, the pattern to follow) and reaches guests in WELCOME.
  Create-world UI: `ui/worlds.cpp` (`RuleRow` table, `WorldForm::draw`).
- **Generators**: Overworld `fillV14` (`gen/overworld.cpp`) evaluates a continuous final density on a 4×8×4 lattice and
  blends it trilinearly — usable at cell centres; but the written blocks don't always follow its sign (structure levelling,
  forced fill under raised land, the "whole" top rows, v17 lone-column cuts, v23 scrap removal). Underworld (`gen/underworld.cpp`)
  uses the same lattice. Skylands isles (`gen/skylands_isles.cpp`) have a continuous `islesAt` density. The Nether's open shape
  (`gen/nether_exact.cpp`, `OpenShape::fill`) is a floor/roof heightfield from doubles (`NetherShape::columnWeighted`); classic
  v7 has a density map. The End's outer lands have per-block densities (`gen/endlands/endlands_terrain.h`), the inner island
  a column top/bottom. Structures are written through `ChunkWriter::put` (`gen/structures.cpp`) except one direct write
  (`gen/structures_villages.cpp:616`); dungeons, fallen logs and trees write `GenBuf` directly.
- **Meshing** (`render/mesher.cpp`): `gatherMeshInput` copies a section plus an apron (x,z −1..16, y −12..16) for a worker;
  `buildSectionMesh` emits quads in a 20-byte `ChunkVertex` whose normal is only an axis index; draws are indexed quads;
  textures are tile layers in 2D texture arrays (`TileTextures::bind`), relief is a shader ray-march on axis faces. Shader
  packs may override `chunk.glsl`. Android: GLSL ES 3.00, at most 15 fragment samplers, integer attributes as `int`/`uvec`.
- **Physics** (`sim/physics.cpp`): axis-aligned boxes only (`gatherBoxes`, `clipAxis` per axis, step-up ladder up to 0.6),
  `raycastBlocks` is a voxel DDA returning an axis normal. Pathfinding uses block boxes (`sim/npc_path.cpp`).
- **Lighting** (`world/light.cpp`): opaque cells hold no light; carved cells take light in (`carvedSink`). Faces sample the
  cell in front; `aroundAirRgb` takes the brightest open neighbour.
- **Water** (`sim/worldsys.cpp`): flows into non-solid cells; liquid meshing is cell-based (`emitLiquid`).
- **Far LOD** (`render/distant*.cpp`): summaries of 2×2-column runs, or `DimGenerator::sample()` heights; `lod_far.bin` is
  tagged by version/genVersion/seed.
- **Networking**: unmodified chunks are regenerated by guests from the seed; modified ones are sent encoded; `chunkHash`
  covers ids and meta only; live edits are BLK messages (unknown variants ignored). PC and Android must ship together.
- **Placement** (`sim/build.cpp` `placement`, `placeBlock`; `world/shapes.cpp` `faceSeat`, `seatShiftOf`): an object can
  already sit off-centre in quarter-block steps via the carve byte's seat mark, and torches step back onto slabs and posts.
- **Trees**: generated by `gen/trees.cpp` (quick reject assumes ≤6 blocks reach) and, on terrain 13+, as dynamic-tree branch
  blocks with a radius in meta (`sim/dyntree.*`, `gen/dyntree_gen.cpp`); felled by `scanTreeAt`/`fellTree`; growth by
  `growDynTree`; branches drawn as `ShapeKind::Branch`, leaves as cutout cubes.

## Approaches considered

**Land.**
1. *Smooth skin on the one block grid — chosen by the owner.* Each cell keeps its block id (gameplay truth). Natural cells
   also carry a signed density at the cell centre. The land is meshed as a surface net over those samples (one vertex per
   dual cell, from the edge crossings), so it is smooth; any vertex touching a structure or placed cube snaps to the cube's
   corner, so cubes and land are one watertight mesh. Lighting, water, saves, mining, structures keep their one grid.
   Trade-off: shapes finer than a cell can't exist; one-cell-thin features round off.
2. *A finer separate density grid (half-block) meshed with marching cubes.* More detail, but two sources of truth to keep in
   agreement everywhere (walls, water, trees, light, physics), 8× the memory, slower meshing. This is the road that failed.
3. *Round brushes.* As 1, but digging and placing dent and bulge the land with a sphere. Rejected: a 1×1 shaft and a flat pad
   are hard to make.

**Trees.**
1. *Grown branches, modelled — chosen by the owner.* A branching generator per species grows trunk, limbs and twigs into
   branch cells (radius in meta, as dynamic trees already store) and leaf cells; the renderer draws the branch graph as tapered,
   curving wood and leaves as 3D clusters. Still blocks underneath, so chop/fall/grow/save/sync keep working.
2. *Blobby voxel trees* from the same smooth skin as the land. Simpler, chunkier, less detail. Rejected.

## Decided by the owner (2026-11-28)

- Look: smooth like the reference screenshots — smooth polygon land with pack textures, not micro-voxel steps.
- Scale: unchanged. Option at world creation; existing worlds keep their terrain.
- All four bands smooth, caves included. Structures and player blocks stay cubes.
- Digging: about a block, stays smooth; 1×1 shafts work. Land/Cube toggle for placing natural materials, every input scheme,
  shown in the hand.
- Trees: new style on all new land (both world types). Our own models from pack textures.
- Everything (land, trees, foliage, placement) built in one push.
- Free placement covers containers and stations too: chests, furnaces, barrels, the crafting-type tables, the trommel and
  the like become models a little smaller than a block so they slide and turn (in every world).
- Every tree everywhere gets the branching grower — except mushrooms and fungi, which keep their shapes.
- Later, separate projects (not in this design): mechanical parts (lifts, gears, power) made more detailed after studying
  the reference's mechanics; the character model with our skins and new animations (e.g. sitting cross-legged). They wait
  until this ships and the owner has tested it.

## Design

### 1. The world option

`rules.smoothTerrain` (bool), set on the create-world screen as a row "Terrain: Classic blocks / Smooth land" (controller
navigable like the other rows), shown read-only in World Settings. It reaches generators as `WorldGenOptions` (new field,
copied in `Level::Level` like `looseGround`), the client renderer (via `LevelInfo`), and guests (WELCOME already carries
rules). The far-LOD tag in `lod_far.bin` includes it. Classic worlds never take any of the Smooth code paths below except the
all-worlds features (trees, foliage, placement).

### 2. Cell data (Smooth worlds only)

A new per-section array `dens` (i8 per cell, 4096 bytes), allocated only for sections that need it:

- `-127..-1`: natural land, inside (solid); `1..127`: open, outside; magnitude = distance to the surface, scaled so the
  surface's position within a cell is kept to about 1/16 of a block (exact scale: builder's call; the test is that a gentle
  slope rising one block over ten produces an even ramp, not a step).
- `-128` (**cube**): a solid cell that is not land — any structure block or player-placed block, any non-terrain block. These
  are drawn by the existing block mesher, never by the land mesh, and pull neighbouring land vertices onto their corners.
- `0` is never stored (pick ±1).

Which blocks can be land: a new `terrain: true` flag in `data/blocks.json` on natural ground materials (stone and its
variants, dirt, grass, coarse/rooted dirt, podzol, mycelium, sand/red sand, gravel, clay, terracotta, the ores, deepslate,
netherrack and the Nether's ground blocks, end stone, snow block, sandstone where natural). Everything else is never land.

Invariants the code must keep (asserted in tests):
- A cell with a non-terrain solid block has `dens == -128`. A terrain block placed in Cube mode, or written by a structure,
  is `-128` too.
- A terrain block that is land has `dens < 0`; an air or non-solid cell has `dens > 0` (or no array: +127).
- Sections with land surface in or next to them keep their `dens` array even when all-air (compaction must not drop it; an
  all-air section next to land needs its small positive distances).

The `placed` set stays as it is; `-128` is what the mesher and physics read.

### 3. Generation

After a generator fills a chunk's blocks, a Smooth world fills `dens`:

- **Continuous sources** where the generator has one: Overworld and Underworld from the trilinear final-density lattice;
  Skylands isles from `islesAt`; End outer lands from `chunkDensity`, the inner island and Nether open shape from their
  top/bottom heightfields as signed distances (`min(y - floor, roof - y)` style); classic Nether v7 from its density map.
- **Fallback for anything else** (and to repair the forced cases): signed distance estimated from block solidity with a small
  smoothing kernel.
- **Reconcile with the blocks**: wherever the written block and the density's sign disagree (levelling, forced fills, the top
  rows, lone-column cuts, scrap removal, carvers), the block wins: the cell's density is set to a small value of the right
  sign. So ids and land never disagree.
- **Structures**: every cell written by `ChunkWriter::put` (and the one direct village write, dungeons, and anything else a
  structure places) is `-128` if solid, and its air cells are made open (positive) so land never fills a room. The existing
  levelling/foundation logic still shapes the ground; the snapping (§4) makes the join.
- **Determinism**: densities are a pure function of the seed and chunk, so guests regenerate unmodified chunks identically.

### 4. Meshing the land

A new emitter (e.g. `emitLandNet`) runs in `buildSectionMesh` for Smooth worlds, alongside the existing block paths:

- **Surface nets on cell-centre samples.** For each dual cell (the 2×2×2 cells around a block corner) whose samples change
  sign, one vertex at the average of its edge crossings; a quad (two triangles) for each sign-changing edge between a land
  cell and an open cell. `MeshInput` gains the `dens` apron (one cell on every side, which means one more row above than today).
- **Cubes join land exactly.** A dual vertex with any `-128` cell among its eight snaps to the dual-cell centre (the block
  corner). Edges from a `-128` cell are never land quads (the block mesher draws that face as today); edges between a `-128`
  cell and a land cell make no face. So land rises or falls to a cube's edges and the cube's face against land is hidden
  because land covers that plane: watertight by construction, no ownership heuristics.
- **Other blocks** are drawn by their existing paths. Partial shapes that stand on the ground (slabs, stairs, fences, walls,
  doors, carved cells) are cubes to the land (`-128`): land snaps to their cell corners, and the land cell's face beside a
  shape that doesn't cover it is drawn flat, so there is no hole. Plants, torches, snow layers, carpets, tree parts, water and
  the free-placed models count as open: the land runs on under them and they sit on its surface (§7, §9). Water against land: liquid cells keep their cell meshing; the land below and beside is drawn by the
  net; the culling test for a liquid face against land uses the land's real surface (builder: smallest correct rule).
- **Seams**: every section meshes its own dual cells from the apron copy, so neighbouring sections compute identical
  vertices on their shared border. A section is meshed only when its neighbours' `dens` are present (no cube fallback while
  waiting); the existing remesh-on-neighbour-arrival covers it. Edits dirty every section whose dual cells read the edited
  cell (including diagonal neighbours at section corners).
- **Vertex format.** A separate land vertex/shader (`land.glsl`, both stages in one file like the others): position, a real
  normal (from the density gradient), up to three material ids with blend weights per triangle corner, biome tint, sky/block
  light (per vertex, from the brightest open cell around it). Triangles, not quads. Shader packs that override `chunk.glsl`
  do not affect it; a pack may provide `land.glsl`.
- **Texturing.** Triplanar in world space: the Y projection samples each material's top tile, X/Z its side tile (grass's
  "side" for slopes is dirt; snow-covered and sand behave the same way), sharpened blend, tile scale one block. Material ids
  map to tile layers already in the tile arrays (no new textures). Biome tint from climate per vertex. Slope rule: above a
  steepness the top material yields to the cell's under-material (grass → dirt → stone) so cliffs read as rock. Fits GLES 3.0
  and the 15-sampler limit (reuse the tile array units).
- **Lighting** per vertex from the open cells around the dual cell; land cells themselves stay opaque to light as today.

### 5. Collision, targeting and paths

- **Collide with what is drawn.** Land cells contribute collision from the same surface: the builder implements a ground
  query (the height of the land surface under a point, from the land triangles of the cells around it) used for standing,
  stepping and slopes, and treats land steeper than ~50° as wall. Cube cells keep their boxes. Walking up any slope up to
  ~45° needs no jump; a 1×1 shaft (player 0.6×1.8) is enterable; ceilings and overhangs stop you where they are drawn.
  Exact method (per-cell height planes vs triangle sweeps) is the builder's call, constrained by the anti-goals; creatures use
  the same queries.
- **Targeting**: the crosshair hits the drawn land surface (ray against the land triangles of the cells the DDA visits),
  returns the cell that surface belongs to, the hit point and the surface normal.
- **Paths**: villagers and mobs stand on land at the ground query's height; `npcStandAt` and the path costs use it.

### 6. Digging and placing

- **Dig** a land cell: its block becomes air and its density open (the item drops as today: dirt, cobblestone…); the net
  leaves a smooth hollow about a block across. Repeated digs straight down make a walkable shaft.
- **Place a terrain material** (dirt, stone, cobble, sand, gravel… the `terrain` blocks and their items):
  - **Land mode**: the target cell gets the material and an inside density; the surface swells over it and merges.
  - **Cube mode**: placed as a cube (`-128`).
- **Toggle**: a new action "Land / Cube" (`Act::LandMode`), default keyboard L, default pad Sneak + PlaceMode, remappable,
  per local player (split screen), saved per player. Toast on change. The held terrain block is drawn as a rounded lump in
  Land mode and a cube in Cube mode (hand view and body). The toggle and the lump appear only in Smooth worlds.
- All other blocks place as today (cubes/models), with free placement (§7).
- Chisel, slabs, stairs on land: a carved or shaped block is never land (`-128`).

### 7. Free placement (all worlds)

Models and small shapes — torches, lanterns, candles, furniture, anvils, pots, plants and saplings, signs, item frames,
heads — and the containers and stations remade as models (below) are placed where you aim within the cell instead of its
centre:

- **Offset** within the cell from the hit point (x/z, about 1/16 steps), clamped so the object's footprint stays in its cell
  (and the shape's boxes stay inside the cell).
- **Turn**: from your look, in 22.5° steps (furniture), free for small objects (a cup, a candle).
- **Height**: on Smooth land, the object stands on the land's surface height at its footprint; small items also tilt to the
  surface normal (a torch on a slope leans; a bench stays level). In Classic worlds, height follows the block below as now.
- **Walls**: on Smooth land, wall-mounted things (torches, signs, lanterns on hooks) attach to the land surface where aimed,
  oriented by its normal.
- Stored per cell (a compact placement record: offset, yaw, tilt), saved, sent to guests with block changes, read by the
  renderers, the shape/collision boxes and targeting. The existing seat/sink mechanisms remain for Classic content and are
  expressed through the same record where practical.
- **Containers and stations remade as models** (all worlds): every chest (painted, ender, party, trapped), barrel (all
  woods), furnace, blast furnace, smoker, crafting table, smithing/cartography/fletching tables, loom, the trommel, and the
  other hands-on stations that are full cubes today become models a little smaller than a block, made from our pack's
  textures, with collision boxes to match, so they slide and turn like the rest. Consequences the builder handles:
  they no longer hide neighbouring faces or stop light the way an opaque cube does; two chests set side by side facing the
  same way still join into a double chest (snapping together); hoppers feed them by cell whatever their offset; their
  hands-on use (lids, fireboxes, the trommel's hopper and firebox) follows the model. In Smooth worlds they are open to the
  land (it runs on under them) and sit on its surface. Redstone mechanisms that are built into walls (dispenser, dropper,
  crafter, observer, pistons) stay cubes (builder's call, to be confirmed in the playtest).
- **Things set down on the ground and against walls**: the existing "set it down" for loose items gains layouts (one in the
  middle, two side by side, four in quarters, a stack) and leaning: an item set down against a wall leans on it (tools,
  weapons, planks, poles). Studied from the reference's way of doing it, built as our own.

### 8. Trees (all new land)

- **Generator**: a branching grower per species, for every tree everywhere: the Overworld's kinds (oak, birch, spruce,
  jungle, acacia, dark oak, cherry, mangrove, poplar, gum, willow, rubeus, thorn, the fruit trees and the biome-specific
  ones), the Skylands' (sunwood, skyroot, golden oak) and the End's trees (pythadendron, dragon tree, lucernia, umbrella
  tree, tenanea, helix tree, lacugrove and the rest), each remade as grower settings that keep its character. **Mushrooms
  and fungi keep their present shapes** (huge mushrooms, the Nether's crimson and warped fungi, glowshrooms, jellyshrooms,
  amaranitas). Every wood without a branch block gets one. Parameters in data (trunk height/girth range, taper, curvature,
  limb count and angles, twig density, crown shape, leaf density). It walks branches in continuous space and writes branch cells (with
  radius) and leaf cells through `GenBuf` (respecting the trees' reach rules — the 6-block quick reject in `gen/trees.cpp`
  must grow to the new reach). Fuller crowns than today's.
- **Wood types and leaves** from our blocks and pack textures; biome decides species and size; Smooth worlds root trees into
  the land (roots/flare into the surface, no gap).
- **Drawing**: branch cells are drawn as connected, tapered, gently curving cylinders following the branch graph (neighbour
  connectivity + radius), bark from the log tile; every leaf block (by block type, wherever it is: trees, hedges, player
  builds — no per-cell marker) is drawn as a 3D leaf cluster (several leafy cards or voxel tufts from the
  leaf tile, overlapping neighbours so the crown reads full), cutout, swaying. Felled trees (`FallingTree`) draw the same way.
- **Gameplay unchanged**: chopping, felling (with the 2026-11-28 loose-branch rules), growth from saplings (dynamic trees grow
  in the same shapes), leaf drops, saving, sync. Old trees in existing land keep their blocks; new rendering applies to them
  too where their blocks are branch/leaf cells.

### 9. Foliage (all new land)

Grass, tall grass, ferns, flowers, bushes and similar plants are drawn as 3D models built from their pack sprites (extruded
or multi-plane), with per-instance random turn, size and lean, swaying; denser, varied tufts. On Smooth land each sits on
the surface height at its spot and leans with the slope. Leaf litter follows the land. Performance: instanced per chunk
section, distance fade as today's tufts.

### 10. Far terrain

In Smooth worlds the distant tiles are meshed smooth from the generator's density/heights at the LOD's coarser spacing (a
heightfield surface net per tile is enough far away), with the same material/tint rules, so the horizon matches the near land.

### 11. Saves and network

- New chunk trailer `'D'`: the `dens` arrays (RLE), plus per-cell placement records in the JSON header (versioned key).
  Classic worlds write neither. Old readers ignore both.
- `chunkHash` includes `dens` in Smooth worlds, so a mismatch is resent.
- Live edits: a new BLK variant carries the cell's density and placement record with the id (unknown variants are ignored,
  as the attachment variant is).
- PC and Android from the same commit; the Android branch gets the shaders in GLSL ES 3.00 form.

### 12. Performance budget

Land meshing on the worker threads must not slow chunk streaming noticeably (target: within 1.5× today's section mesh time);
`dens` memory only for surface sections; collision queries per entity per tick bounded; foliage instancing keeps draw calls
per section constant. Measured with `tools/bench/run.sh` before/after on the dev PC and checked on the Note10+.

Frame-rate floors (builder's proposal, owner may adjust): at default settings the dev PC stays within ~10% of today's
frame time in a forest at noon; the Note10+ holds at least 30 fps at its default preset there; the Legacy (GL 3.3) path
runs it. A **Foliage detail** setting (Low: today's cube leaves and flat cross plants; Medium; High), defaulted per
graphics preset (potato/Android lower), keeps slow machines playable.

## Tests (the builder plans them in detail)

- Land net: closed surface for a bump; identical border vertices across section seams (all three axes, corners); a cube in
  land is watertight (no missing face); a structure footprint on a slope joins without gaps; no land quads inside rooms.
- Invariants: ids vs `dens` agree after generation in each band; structures are all `-128`.
- Gameplay: walk up a 1-in-3 slope without jumping; climb down a dug 1×1 shaft; dig leaves a hollow; Land-mode dirt merges
  (the surface moves), Cube-mode dirt is a cube; the toggle works on keyboard and pad; targeting hits the drawn surface.
- Trees: every species grows within reach rules, is fellable whole, leaves nothing floating; growth from a sapling.
- Placement: an object's offset/yaw round-trips through save and network; its boxes stay inside its cell.
- Visual playtests with screenshots in all four bands, a village, a dungeon entrance, a cave, a beach, at night and day; the
  same in a Classic world (unchanged except trees/foliage/placement).
- Performance bench before/after; Android build and a run on the phone.

## What is left to the builder

Exact density scale and smoothing kernel; the collision method's internals (within the anti-goals); the triangle/material
packing of the land vertex; per-species tree parameters and the leaf-cluster model; the foliage model format; the placement
record's encoding; LOD details; the order of internal milestones (all ship together, playtested as one).

## Build notes

- Repository `/home/matt/Documents/DokuQuest-Rewrite-main` (a git checkout), branch `moving-structures`, tip `80484392`
  (alpha.41 plus the 2026-11-28 fixes). Not `/home/matt/Documents/DokuQuest-Rewrite-backup-2026-11-24` (an old copy).
- One worktree off `moving-structures`; local commits per milestone; nothing pushed or released until the owner has played it.
- The reference games' decompiled code and assets are for studying technique only; nothing of theirs is copied in.
- Classic worlds must look and play as before (except the all-worlds features), verified by the existing suites and playtests.
- Keep files under ~1500 lines; new systems in their own files (`world/land.*`, `render/land_mesh.*`, `sim/land_physics.*`,
  `gen/land_density.*`, `gen/tree_grow.*`, `render/tree_mesh.*`, `render/foliage3d.*`, `sim/placement.*`).
