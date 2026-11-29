# The built places made over — terrain version 28

Date: 2026-11-29. Branch: `structures-overhaul` (from `smooth-world`). Written and carried out overnight
with the owner asleep; every decision marked **(call)** was made on the owner's behalf and can be undone.

The owner's request: "massive overhauls on my procedural dungeons and mineshafts, and other procedural
structures, make them top notch polished and some mega ones like the labyrinths, nether fortresses."

## 1. What is there today (the survey)

Every structure is a `StructureType` (gen/structures.h) registered in gen/structures_register.cpp: one candidate
per region, a `plan()` that decides if and how it goes there, a `build()` that writes the part of the plan that
falls in the chunk being generated. Sizes below are footprints in blocks.

| Place | Where | Size | How it is laid out | Loot, creatures | How it meets the land | Weak spots |
|---|---|---|---|---|---|---|
| Labyrinth (structures_places.cpp) | Overworld, buried | ~55 x 60 | A random walk of 5x5 trap rooms and corridors, up to 72 blocks out; sometimes a second walk 30 lower | `maze`, `maze_heart`; skeleton, ghoul, stray cages; the Minotaur | No way in from the surface | Not a maze: no dead ends to speak of, no levels, no centre, found only by digging |
| Nether fortress (structures_fortress.cpp) | Nether, y 96-126 | ~100 x 140 | A grid graph of bridges and corridors, 22 apart; cage platform, wart court, small rooms | `nether_fortress`; cinder wisp and wither skeleton cages | Pillars down to the rock; high over the land | No keep, no towers, nothing to climb, one storey, a web of the same bridge |
| Mineshaft (structures_places.cpp) | Overworld underground; a deep world's lie under the band | ~70 x 115 | 22-45 corridors branching on one level, supports every 4, rails, pillar halls, side rooms, an atrium, a cage, a ladder shaft to the surface | `mineshaft`; cave spider cage; carts | A fenced collar and ladder at the surface | One level; nothing collapsed; nothing being mined; the same timber everywhere but for cold |
| Dungeon (structures_dungeons.cpp) | Overworld, under a ruined shrine | 55-105 square | 12-24 rooms on a grid, 2-4 floors 8 apart, 3-wide passages, furnished by gen/proc_rooms | `common`, `rare`, `boss`; themed cages; a keeper | A shrine over a 1x1 ladder shaft | 1x1 ladders in and between floors; bare passages; the same chests on every floor |
| Classic monster room (dungeons_classic.cpp) | Overworld caves | 7 x 7 in one chunk | A cobble room where a cave passes, a cage, 1-2 chests | Classic table | Opens onto the cave | Fine as it is; its cage can be built over by a mineshaft (see 6) |
| Ruin, mage tower, desert temple, sunken temple, shipwreck (structures_places.cpp) | Overworld | 8-23 | One building each, block for block the original's | Their own tables | Foundations to the ground; the desert temple levels its land | Small, single pieces; faithful ports |
| Jungle temple, trail ruins, woodland mansion (structures_overworld_more.cpp) | Overworld | varies | Our own takes | Their own | Seated on the land | Not looked at tonight |
| Villages, towns, roads (structures_villages, jigsaw_village, townbld, roads) | Overworld | 140+ | Jigsaw pieces by style, streets, walls, markets | Village tables; villagers | Levelled land, roads routed | Another session's area (land meeting villages): left alone |
| Stronghold, ancient city, deep halls, twin vault, pirate cove (structures_deep.cpp) | Overworld deep | 30-60 | Halls and corridors by plan | Their own; wardens, pirates | Buried or in a cove | Not changed tonight |
| Wayvault, places of note (structures_vault.cpp, structures_poi.cpp) | Overworld | 13 x 25; varies | Imported or small set pieces | Their own | Blended ground | Not changed |
| Sky temple, cloud shrine, skyship, moa nest, floating sanctum; bronze, silver, gold dungeons | Skylands | 9-78 | Set pieces on islands | Their own | On islands or their own islet | Not changed |
| Ember bastion, obsidian spire, ruined forge, bone pit | Nether | 9-70 | Set pieces | Their own | On the ground | Not changed |
| End city | End | ~70 | A hall, a staged tower, bridges, side towers, a ship | `end_city` | On an outer island | Not changed |
| Dragon lair | Every band | 29 | A nest in a ring of boulders | `rare`; a dragon | On the land, sea floor, cavern or island | Not changed |

Screenshots of the old fortress, and of where the old labyrinth and mineshaft lie hidden, are in
`build/scratch/shots/before_*.png` (not kept in git).

One finding that was there before tonight: the quality stamped on a tool or a piece of armour in a chest is rolled
afresh each time a chest is filled (core/tool_parts.cpp `stampGearQuality`), so two generations of the same chunk
can differ in that one word. It is not changed here (it is loot, not layout); the tests compare around it.

## 2. What "top notch polished" means here

For every place the same bar:

1. **It reads as a built place.** Stairs, not 1x1 ladder holes. Supports, arches, piers and roofs where a builder
   would put them. Light where someone would have hung a lamp.
2. **It can be walked.** From its way in to its furthest room on foot; the tests walk it.
3. **It is whole.** A plan is a pure function of the seed and the region; a chunk is drawn from the plan alone, so a
   piece crossing a chunk border comes out the same from both sides, and a host and a guest make the same blocks.
4. **It is seated.** Buried places are roofed under the land with one made way in; standing places go down to
   the rock.
5. **Danger pays.** Dead ends hold something; deeper and higher chests hold more *of their own table* (never a
   new kind of find: the game's rule is that a chest's riches follow the player's progress when it is first opened,
   sim/balance.h, and that rule stands).
6. **Old worlds keep what they have.** Everything below is gated on terrain version 28; a world made before
   generates its places block for block as it did (fingerprints taken from the game before the change).

## 3. The Labyrinth (gen/structures_labyrinth.cpp, new)

A true maze, mega: 21, 23, 25 or 27 cells a side (85 to 109 blocks), two or three levels.

- **Grid.** A cell every 4 blocks: 3 open, 1 wall. A level every 6: floor, 4 clear, ceiling.
- **Maze.** Each level is carved by a depth-first walk over every cell that is not a room, so there is exactly one
  way between any two cells; then 36% of the dead ends are opened into a neighbour (loops, so it is not a tree to
  be solved by hugging a wall). **(call)** 36%: enough loops to get lost in, most dead ends left.
- **Dead ends reward.** Every dead end left holds one of: a chest between urns, a barrel cache, a guarded hoard
  (a cage in front of a chest), a trapped chest (plate over a dispenser of arrows), a shrine with a lore book, a
  grave, a cave-in with a barrel under the rubble. About four in five have something to take.
- **Set pieces**, placed before the maze is walked, each with a ring of maze round it and one to three doors:
  - **the Gate** — a weathered gatehouse on the surface (four arches, battlements, corner piers) over a square
    well 7 across; a stair winds down its walls (five steps a side, a landing on each corner) to level 1, water at
    the bottom. It is put near the rim, on the driest and most level ground of sixteen tries. Trees keep off it.
    **(call)** the old labyrinth had no way in; a mega place deserves one.
  - **stairs** — two or three between each pair of levels: a flight, a landing, a flight back, a rail between.
  - **the Drop** — a hole in the floor of level 1 over a pool on level 2: a one-way short cut.
  - **rooms** — gallery of pillars, cistern (stepping stones to a chest on an island, lamps under the water), fire
    hall (lava across the middle, one bridge), garden the green has taken, ring of spikes round a plinth, and
    furnished rooms (library, ossuary and barracks with cages, armoury, shrine, store).
  - **the Heart** — the middle of the lowest level: 19 square and 10 high (through the level above, whose
    passages look down into it through barred windows). Four great pillars, lamps on chains, two shouldered
    arches in; against one wall a dais with the hoard (three `maze_heart` chests, the golden quiver in the middle
    one), fires and banners. The Minotaur stands in the middle (plan data `boss`, as before).
- **Materials by the land.** Mossy stone brick; sandstone under the desert; permafrost brick under the cold lands.
  The lowest level of a three-level stone labyrinth is cut in slate.
- **Light.** A torch in about one cell in eight, a lantern over about half the crossings, fires in the halls: dark
  enough to be a labyrinth, never pitch for a whole passage.
- **Loot scales with danger.** Chests hold one more roll of the maze's table per level down; guarded, trapped
  and island chests one more again.
- **Depth.** The top level's roof is five under the lowest land over the footprint; three levels where there is
  rock for them, else two; no labyrinth where neither fits or there is no dry ground for the Gate.

## 4. The Nether fortress (gen/structures_citadel.cpp, new)

Grand, multi-wing, mega: a web on a 28-block grid, up to three nodes out each way (up to 187 across).

- **The Keep** in the middle, 21 square: a great hall 7 high with two rows of columns, lava glowing behind bars
  along the walls, a throne dais with two richer chests, fires and banners; a stair up one corner to the upper
  floor (armoury, archive, barracks, treasury round a railed well over the hall; two wither skeleton cages) and
  on to the roof walk with battlements, a beacon fire and four corner turrets.
- **Wings** (the castle side): roofed galleries with fence windows, banners, lamps and the odd chest lead to
  **halls** of two floors under a low pyramid roof (barracks, forge, kitchen, cells below with a cage; archive,
  treasury, dormitory above, up a corner stair) and to the **wart garden** (walled, a covered walk on posts inside
  the walls, beds either side of a cross path).
- **Bridges** (the other side): open spans 5 wide on arched piers, a pier under the middle and every 8 from it,
  each going down through air and lava to the rock; parapets with lamp posts.
- **Towers**, 11 square, three floors and a battlemented top walk 18 over the deck, a stair winding up one
  corner; a chest on each floor, richer the higher; on top a cage of cinder wisps or a beacon fire.
- **Crossings**, the wisps' **cage platform**, **lookouts** at bridge ends.
- A few extra links between neighbours make it a web, not a tree. At least two towers, two halls, a wart garden
  and a cage platform, or no fortress.
- **Seating.** The deck sits about 7 over the land round the middle (9 over the lava sea where there is one), so
  bridges span the dips and lava and the way is cut through where the rock rises. **(call)** the old one hung high
  over the land; lower reads as a fortress on its ground and makes the bridges matter.
- **(call)** The Depths now answer `TerrainQuery::placesVersion()` with the world's terrain version (their
  `genVersion()` was always 0 and stays 0, so nothing older changes there).

## 5. Mineshafts (gen/structures_mine28.cpp, new; gen/mineshaft.h; the level builder stays in structures_places.cpp)

- **The lower workings**: a second level 10 to 12 under the first, older and darker (dark oak on stone-brick
  posts), its own corridors grown by the same walk, reached by a **winze**: a stair winding down a shaft beside
  the first corridor. Where no clear spot is found for the winze, or the rock is too thin, one level as before.
- **Cave-ins**: about three corridors in ten of 14 or longer have a stretch where the roof came down: heaps of
  rubble across the corridor, one low lane left to scramble over, the beam gone, a timber lying on the heap, no
  rails. **(call)** never a full block: a mine you cannot walk reads as a bug, not a place.
- **Working faces**: at true dead ends, the last bite out of the rock, a vein beyond it (coal, copper, tin near
  the top; iron and a little gold on the lower level; gold, redstone and a rare diamond in a deep world's deep
  mines), scaffolding, a barrel of what was won, a lamp left hanging.
- **Timber by the land**: acacia under the dry lands (spruce under the cold as before).
- Chests of the lower workings hold one more roll.
- The corridor walk became one function (`mineGrow`) used for every level; the first level's is random for random
  what it was (the fingerprints hold).

## 6. Dungeons (gen/structures_dungeons.cpp)

- **The way in** is a stair winding down a three-wide well from the shrine; a doorway is cut in the shrine where
  the top step comes out.
- **Between floors**, where both rooms are seven across or more, a stair winds up their corner instead of a
  ladder. **(call)** smaller rooms keep the ladder: a 3x3 stair in a 5x5 room blocks its doors.
- **Passages** get a rib of pillars with arch shoulders every four blocks, a light between every other pair, a
  little rubble, urns, and webs in the nests.
- **Chests** hold one more roll of their own table for every floor down.

Seen while testing, and there before: a classic monster room can lie where a mineshaft is later built, leaving its
cage's data without its block. Left for a later pass.

## 7. Shared pieces

- `gen/build_kit.h`: a turned local frame, a weighted block mix on a well-mixed hash, `newelStair` (a walkable
  stair round a newel in a 3x3 well: four up per turn, three clear over every tread), `richer` (more rolls of a
  chest's own table).
- `gen/labyrinth.h`, `gen/citadel.h`, `gen/mineshaft.h`: plain views of a plan for tests and tools.

## 8. Terrain version

28, noted in `src/gen/generator.h` and `src/sim/level.h`. Every change above is behind it. New worlds are 28.

## 9. Tests (tools/test_structures.cpp, `build/test_structures`)

- **Older worlds**: fingerprints (blocks, metas, block entities) of ten places at terrain 27 in both column
  layouts, taken from the game as built before this work, still match.
- **Each new place**: the same seed plans and builds the same thing whatever is generated first; a walker (a step
  up, a step along, a drop of up to three, ladders, water) gets from the way in to the furthest part; every
  passage has its floor, headroom and roof across every chunk it crosses; no water or lava let in; buried places
  are under the land and standing ones go down to the rock; every chest has 27 slots of real items; every cage
  holds a real creature and stands where the plan lists it; a Smooth world builds the same maze.
- The existing suites that touch generation (test_world, test_content, test_deep, test_smooth, test_villagers,
  test_village_life) still pass.

## 10. Not done tonight

- The other places in the table (ruins, towers, temples, wrecks, the mansion, the stronghold, the deep places,
  the Skylands' and Ember Depths' set pieces, End cities, lairs) are unchanged. They are surveyed above; the
  natural next steps are multi-room ruins, a taller mage tower with a cellar, and End cities grown piece by piece.
- Villages and the way land meets structures belong to another session and were not touched.
- No new blocks, items or creatures: everything is built from what the game has.
- Gear quality in chests is still rolled outside the seed (section 1).
