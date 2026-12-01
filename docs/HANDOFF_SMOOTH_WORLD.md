# Smooth worlds, grown trees, 3D foliage and free placement — handoff (November 2026)

Branch `smooth-world` (worktree `.claude/worktrees/smooth-world`). Design: `docs/superpowers/specs/2026-11-28-smooth-world-design.md`.
Plan (22 tasks, all done): `docs/superpowers/plans/2026-11-28-smooth-world.md`. **Not pushed, not released**: the owner plays it
first. A release also merges into `android` (and Foliage should land on Low there: check the Android default preset).

## Trying it
- Create a world → World Settings → Terrain: **Smooth land**. (Headless: `--create S --seed hello --rule smoothTerrain=true`.)
- New worlds of either kind are terrain version 27: grown trees. Worlds made before keep their land and trees byte for byte.
- Video options → **Foliage**: Low (leaf blocks, flat plants), Medium (the default), High (fullest crowns; the Ultra preset).

## Check by hand (the owner)
Smooth land
1. Each band in a Smooth world: Overworld hills and shores, Skylands islands, the Nether, the End's islands. No holes, no
   floating slivers, no seams between chunks; caves open into the land; villages, dungeons, fortresses and End cities stay blocks.
2. Walk up and down hills, into water and out; a steep cliff stops you; jump on slopes; ride a horse and a boat to a shore.
3. Dig a 1×1 shaft and a tunnel; put dirt back (it reforms as land); press the placing-mode key while holding dirt (Cube),
   place it, switch back (Land). The held block shows a lump or a cube.
4. Aim at land: the outline and the dig target match what is drawn, on slopes too. Townsfolk walk the land.
5. Multiplayer: a friend joins a Smooth world; dig and build on both sides; reopen the world.
6. The far land from a hilltop: near and far meet without a change of style.
Placement
7. Set down a lantern, a pot, a candle, a flower, a furnace, an anvil where you aim, turned as you face; a chest turns but
   stays centred, and two chests still join. Lean a sword, a pick and a stick against a wall.
8. On Smooth land: things sit on the slope; small things (candle, lantern, pot, plants) lean with it.
Trees and plants
9. A new world's woods in several lands (oak, birch, spruce, jungle, acacia, dark oak, cherry, mangrove, palm, poplars in the
   Dappled Forest, gums in the Redlands), the Skylands' skyroots and golden oaks, the End's trees. Trunks taper, branches
   reach out, crowns fit their kind; no floating wood or leaves; nothing cut off at chunk borders.
10. Plant a sapling and bone-meal it (or wait): it grows into its kind's shape.
11. Fell a big tree with an axe: all its wood and leaves come down, including a willow's hanging strands; it falls showing
    its branches' thickness. A villager lumberjack fells one too.
12. Foliage Low/Medium/High: the frame rate and the look on your PC, and on the phone (it should start on Low there).
Also from before this branch (fixed earlier in the session): the War Horn, the roads, the guard's lookout, quitting
without a crash, and the carriage on ropes.

## Measured (tools/bench/run.sh, seed bench, same settings; frame ms average)
Before the land (e9fe445): Classic 4.99. Now: Classic 5.40–5.44 (+8.3%; Foliage Low 5.18, High 5.72); Smooth 5.75–5.76; Smooth's
mesh upload 1.35× Classic's.

## Known issues and follow-ups
- **test_net is flaky on this branch:** in 2 of 7 runs one check failed (once two pose-timing checks with a ~2 s spike on the
  lossy links, once the wild-cat basket); the pre-plan build passed 3 of 3. No cause found: no chunk mismatches, client steps
  timed clean in 3 instrumented runs. Worth watching before a multiplayer release.
- A clean build fails on the dev PC: SDL2's PipeWire audio no longer compiles against the system's newer PipeWire headers
  (incompatible pointer type, an error with GCC 14). Existing build folders still link their old object. Configure with
  `-DSDL_PIPEWIRE=OFF` (or update SDL) before the next clean or CI build.
- test_npc_paths waits its full 900 s per village (its "loaded" check is a square of chunks; the world streams a circle,
  so the corners never load). It still reports and exits 0. Not from this branch.
- A thin white line streaks across many screenshots (sky and ground), in every world, before and after the tree work.
- Still blocks or not done: barrels, crafting table, loom, fletching table and trommel have no models, so they don't set
  down freely; no sun shadows on the land; a snow layer on land collides at its cell's floor; some ground checks
  (campfire, item uses, slime, vehicles) still read blocks, not the land; the Underworld and Nether land use the estimate,
  not their own shape; far forests stay a stepped canopy; a falling tree's limbs fall as upright posts.
- test_mesher's 6 white_bed checks fail (pre-existing).
- Playtests (all 76, headless offscreen, 4 at a time): 18 fail on this branch and fail the same way, same counts, on the
  pre-plan build (bta_leftovers, bta_more, clip, containers, furnace, guns, hardcore, heads, lamps, lead, pad_death_nav,
  persist, rodlead, sensor, shulker, sieve, stations, tread; mostly screens that don't open headless). puddle dries on
  random ticks (0 to 2 cells left over in repeated runs on either build). None is new.
- Verification on this branch: every test suite green but the 6 white_bed checks; CI smoke (new world, reopen, tree,
  menu keys, launcher tabs, server) exits 0 with no [error]; test_npc_paths 95.4% of errands reached on foot.

## After the owner's first playtest (night of 28–29 November 2026)
Fixed from the owner's screenshots, each with a test that failed first (test_smooth, test_land, test_trees):
- Falling through the land when landing (landResolve searched from the step's end).
- Stray cubes of natural ground (mossy cobblestone, packed mud and some 30 more marked terrain).
- Plants, litter, snow, loose stones, bamboo, sea pickles and candles sit on the land's top, a stack by its foot; the land
  runs into their cells (`landSeated`, world/land.h; `placeAfter`, render/mesher.cpp). A fallen adventurer lies on it.
- Village ground: a structure's soil (`landSoil`) is land, not fixed; dirt paths and farmland are terrain; streets on Smooth
  land are path the land slopes, not stairs of path.
- Shore foam by depth (`smoothShoreFoam`): full at the waterline, none 0.3 under.
- Loose stones drawn in stone (their tile was dark soil with pebbles).
- Square trees: from terrain 28 no grown wood is thicker than its cell; shrubs grow by species. Terrain 27 is unchanged
  (test_structures' fingerprints of ten version-27 places check that), and side-by-side whole-block wood stays a cube.
- The audits in test_smooth now make chunks with `generateChunk` (with their land), not `generate` (without).

Merged the same night: `structures-overhaul` (terrain 28: Labyrinth, Nether fortress, mineshafts, dungeons; design in
docs/superpowers/specs/2026-11-29-structures-overhaul-design.md) and `rpg-overhaul` (re-paced skills and talents, 40-node
trees, one gear ladder, armour weight, PROTO 5; design in docs/superpowers/specs/2026-11-29-rpg-overhaul-design.md).

Still open: the owner's own test world (terrain 27, made before these fixes) keeps its saved chunks as they were, so a new
world shows the fixes; small models are dark under sun shadows (shaderLevel 4: seen on loose stones, fine with shadows off);
the tree page's stat list runs off the bottom of its page below Luck; a snow layer patch reads as a flat white sheet on a
slope; the seated things' collision boxes stay in their cells (bamboo, candles, sea pickles drawn up to half a block off
their box; physics lifts only snow, carpets and petals); a structure's soil laid off the planned height takes the land's
shape (raised beds sink a little, soil floors in dug rooms bulge a little); a stack taller than 12 seen from a section
whose foot is out of reach isn't seated (a seam up to half a block, tall kelp only); a half-grown sapling in a terrain 27
world takes the round template. From the structures work: gear quality in chests is rolled outside the seed
(core/tool_parts.cpp stampGearQuality), and a classic monster room under a mineshaft can keep its spawner data without
its cage (both older than this branch).

## After the owner's second playtest (29 November 2026)
Done (each seen in game; tests named in the commits):
- Smooth land is the default; tossed items are kept (`data["kept"]`); spiders crawl land walls and ceilings (`surf 3`);
  every creature resolves against the drawn land (`landResolve(..., drawn=true)`).
- The band-edge lid (a chunk meshed when the band over or under wasn't loaded) is gone: `gatherMeshInput` stands in for
  a missing band, `World::insertChunk` re-marks the bands over and under. Overworld and Underworld are drawn together
  within 200 blocks of the border.
- Memory: plant detail out to the view edge took 2.4–3 GB; now `terrainMemoryMB` (default 2048) and plant detail at 2.5× the
  Near radius. This is the likely cause of the owner's minute-long freezes (not reproduced since).
- Water banks the land next to it; held lights light the holder; ash and thin snow are painted on the land
  (`landPaintCover`); crystals grow on block faces; End portal stays blocks; dragon healing beams.
- Round cactus, pumpkins and melons (`emitOrganic`, render/mesh_organic.cpp; blocks.json `organic`).
- Village streets, lanes, doorsteps and roads are worn ground on Smooth land (`smoothPaths`, gen/structures_common.h).
- Kilns and the desk: data/local_models/hands/models/furnace.json and blast_furnace.json from tools/models/kiln.py; the
  crafting table's shape from tools/models/desk_shape.py.
- Fireplace and cooking grill (tools/models/fireplace.py writes shapes, item models, block, item, recipe). One flag says
  "a fire to cook on": blocks.json `campfireKind` → `Registry::tCampfire`.
- A torch on a block's side takes a `PlaceRec` where aimed; torch, candle and fire particles follow any `PlaceRec`.
- Player model third pass merged (player-model-3: textured planes, sculpted hat/hair/beard, jointed hands).

Looked into, not changed:
- Audio "cutting out": the mixer's worst block is 0.6 ms of 10.7; music and rain have their own buses (no voice can take
  them); the music plays on through a 5 s main-thread stall (`dq-sfx stall`). The silences between pieces are the
  original's (20–50 s at Music Frequency "often"); rain follows the weather and is muffled under cover.
- Underwater freeze: a dive into a 24×24 lake runs at a 5.3 ms median, no stall; the view under water is right.
- Townsfolk hopping on slopes: walking up land steps instead of jumping (villager_ai.cpp) made it worse in
  `test_npc_paths --smooth` (1766 hop-ticks against 596, 5 stuck against 1), so it was dropped.

Still open: water doesn't flow down the land's slopes like a fluid (it spreads by cells as before); invisible bumps in
dungeons (a survey of the dungeon by the village found 0 land cells and 0 rises); the owner's images 25/26 ("weird
bug", not identified); a deep cave showing sky (fixed by the band-edge work as far as headless shots can tell); the
player model still short of the renders (hair as flat slabs, plain hat crown, single-wedge beard, straight fingers);
other mobs (skeletons and the rest) still the old look.

## Deferred by the owner (next projects)
- Mechanical parts (lift, gears and the rest) studied and improved.
- The character model with our skins and new animations (sitting cross-legged).
