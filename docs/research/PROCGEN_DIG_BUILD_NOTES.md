# How the side-on dig-and-build reference makes its world from a seed

Research notes asked for on 2026-12-01. The owner: "we follow that procedurally generated formula from [the side-on
space sandbox, the side-on dig-and-build game, the open-space reference and the voxel space game]". Three of the four
are studied (`PROCGEN_OPEN_SPACE_NOTES.md`, `PROCGEN_VOXEL_SPACE_NOTES.md`, `PROCGEN_SIDE_ON_NOTES.md`; the design that picks
from them: `docs/superpowers/specs/2026-12-01-procgen-design.md`). This file is the fourth: **the side-on dig-and-build
reference**, a single fixed-size world seen from the side, dug and built tile by tile.

This reference has no galaxy, no planets and no procedural creatures, ships or gear trees: its whole generator is one
world, made in one go by an ordered list of 106 passes. That is exactly what the other three did not give us,
so these notes go deep on it: **the pass pipeline and how passes talk to each other; the one "worm" brush that makes
caves, veins, pockets and biomes; ores by depth and world size; how surface and underground biomes are placed; the
underground layers; structure placement and chest loot; liquids; trees, plants and herbs; how difficulty and loot scale;
how the seed makes it all the same every time, and what is saved.**

Nothing was copied: no code, data, text or art. The reference's names for its biomes, bosses, items and places are left
out or replaced by plain words ("the evil biome", "the jungle temple", "the late tiers"); the numbers are theirs, the
words are ours.

**What was read.** The decompiled game code (about 1,560 files): the world generator (one 88,500-line file: the pass list,
every pass body and their helpers: the worm brush, the tunnel digger, the chasm runners, oceans, lakes, living trees,
floating islands, the temple, buried chests and their loot, herbs, trees, liquids, the hard-mode transform, the altar
ores), the world-building framework (the pass runner, the configuration file and its ranges, the reservation map, the
shape/modifier/action vocabulary, the generation manifest and snapshots), the biome classes (terrain, jungle, desert and
its hive, granite, marble, cave houses and their builders, campsites, shrines, hives), the dungeon generator (crawler,
halls, rooms, the feature passes), the random number classes, the world file (what is saved), the scene metrics (how a
biome is recognised at play time), the difficulty curves and the item modifier roll.

**Contact sheets** (scratch, study only; not in the repo):
- `/tmp/claude-1000/-home-matt/690a6a81-201c-46e0-9360-6c2d74bb8dc1/scratchpad/procgen/dig_build/digbuild_stages_seed7.png`
  — the smallest world size re-run from these mechanisms in four stages: (1) the surface walk and the strata blobs,
  (2) caves from the worm brush with liquids by the water and lava lines, (3) the snow column, the jungle column, the
  desert hive, the evil stripes, mushroom caves and ores by band, (4) underworld, oceans, floating islands, cabins fitted
  into caves, a crude liquid fall. The layer lines are drawn and named.
- `.../dig_build/digbuild_middle_seed7.png` — the middle 40 % of the finished world at one pixel a tile.
- They are illustrations of the mechanisms, simplified: the hive skips its cluster-merging step, liquids only fall (no
  spreading), the dungeon is a marker and cabins are boxes; nothing else is placed.
- The scripts (our own code, statistical re-runs, not the reference's random stream):
  `.../dig_build/tools/digbuild_sheet.py`, `digbuild_layers.py` (layer depths over 30 seeds a size), `digbuild_veins.py`
  (the brush's blob sizes).

**Units.** A tile is about 0.7 of our block (their player is 2.6 tiles tall, ours 1.8 blocks). World sizes are in tiles:
small 4200 × 1200, medium 6400 × 1800, large 8400 × 2400. "Area" below means width × height; "per area" counts are a
coefficient × area (small 5.04 M, medium 11.52 M, large 20.16 M tiles). Y grows downward in the reference; here "deeper"
always means further from the sky.

---------------------------------------------------------------------------------------------------------------------

## Contents

0. In one picture
1. The world's plan, rolled before any block
2. The pass pipeline: order, shared state, how passes read and change the world
3. Terrain: the surface walk, the rock line, strata, beaches and oceans
4. Caves and tunnels: the worm brush and its passes
5. Ores, gems and soil pockets by depth and world size
6. Biomes: surface and underground, how each is placed and shaped
7. The underground layers
8. Structures: reservations, placement patterns, the dungeon, temple, cabins, chests and loot
9. Liquids
10. Trees, plants and herbs
11. How difficulty and loot scale
12. Determinism: the seed, the passes' randomness, what is saved
13. What this reference does not cover (and where the other notes do)
14. What ours needs

---------------------------------------------------------------------------------------------------------------------

# 0. In one picture

```
seed text ── a number, else a 32-bit checksum of the text ──> world seed (int)
  + world size (3), mode (4), evil kind (random / A / B), special-world flags (bits + named tokens)

Reset: one random stream from the seed rolls THE PLAN: dungeon side, jungle and snow origins, beach widths, which of two
       ores fills each of four tiers, the evil kind, tree-look zones, cave-wall zones, moss colours, hut material, the
       order of the deepest chests' prizes, the dungeon's brick colour ... (section 1)

then 106 passes, in a fixed order, each:
   random stream := new stream(world seed)          <- every pass restarts from the same seed
   read: the shared blackboard (layer lines, origins, lists of candidates), the reservation map, the tiles themselves
   write: tiles, walls, liquids; the blackboard; the reservation map
   assert: no liquid left moving
   record: {name, ms, the next random number, (debug) a hash of every tile}  -> the generation manifest

   terrain ─ landmarks ─ strata ─ caves ─ biomes ─ special caves ─ islands ─ ores ─ underworld ─ evil ─ lakes ─
   dungeon ─ beaches/oceans ─ gems ─ lakes of the fourth liquid ─ pyramids ─ living trees ─ altars ─ temple ─ hives ─
   shrines ─ SETTLE LIQUIDS ─ smoothing ─ waterfalls ─ crystals ─ statues ─ cabins & chests ─ cave decor ─ pots ─
   traps ─ spawn ─ trees ─ herbs ─ flowers ─ vines ─ micro-places ─ SETTLE AGAIN ─ cleanup

saved: EVERY tile, every chest's contents, the plan's picks and the manifest. Nothing is regenerated on load.
after generation: world changes from play (hard mode stripes, new ores) use the live clock-seeded random: not by seed.
```

Three kinds of randomness, in three places:
- **One stream per pass**, restarted from the world seed at the top of every pass. A change to one pass never shifts the
  numbers another pass draws (only the tiles it leaves behind).
- **Sub-seeds** for built pieces: each dungeon room and hall gets `seed = stream.next()` and its own stream, so a piece's
  shape is a function of its seed.
- **Stateless per-tile hashes** where a texture must not depend on order (the desert hive's sand mix: a 48-bit
  generator keyed by the world seed and mixed with the tile's x and y).

The world is **finite and made whole**: every pass sees every tile. That is the big difference from us (we stream an
endless world chunk by chunk, saving only edits). Section 14 turns each whole-world pass into something a chunk can do.

---------------------------------------------------------------------------------------------------------------------

# 1. The world's plan, rolled before any block

Before the first pass, one stream rolls the decisions everything else leans on. These are the reference's equivalent of
our planet record: picks from short lists, ranges, and positions.

| Pick | How | Numbers |
|---|---|---|
| World size | the player's choice (3) | 4200×1200, 6400×1800, 8400×2400 |
| Dungeon side | coin flip | left or right; the dungeon sits between the beach and 20 % in from that edge |
| Jungle origin | the far side from the dungeon | 15–30 % in from the far edge (25–35 % in a celebration world) |
| Snow origin | the dungeon's side | centre at 25–40 % (dungeon left) or 60–75 %; half-width 50–89 + 2 × (20–39) × size each side: about 90–170 a side on the small world |
| Beaches | each edge | sand reaches 300–339 tiles in, +40 on the jungle's side, +20 on the dungeon's; oceans 220–259 tiles of water from the edge (275 forced on the jungle's side) |
| Ore twins | four coin flips | each of the first four metal tiers is one of two metals for the whole world (and its bar, and the loot that names it) |
| Evil kind | coin flip, or the player's choice | one of two evil biomes for the whole world (a "both" world splits them left and right) |
| Tree looks | zones across the width | 2, 3 or 4 zones (by size) split at random points; each zone one of 6 tree looks, no two the same |
| Cave walls / backgrounds | the same zone idea | 3–4 zones of underground backdrop styles; one style each for ice, jungle, underworld |
| Moss colours | three distinct picks of five | which moss colours this world grows; plus one of four rare glowing mosses |
| Jungle hut material | one of five blocks | every jungle shrine in the world is made of it |
| Underworld prizes | a shuffled list of 5 | the deepest chests take their main item from it in order, wrapping round (a "bag") |
| Dungeon bricks | one of three colours | blocks, walls and cracked blocks to match |
| Weather, moon look, a sky-event timer | ranges | world clock state saved with the world |
| Extra statue cap | 2 (+1 medium, +2 large) | how many of one rare statue may appear |

**Special worlds are flags, not new generators.** Named variant worlds (several "joke" and celebration seeds, an
upside-down world, a world of sky islands only, and secret word tokens typed into the seed) switch branches inside the same passes
(a different sand depth, more islands, swapped biome sides) and can disable whole passes by name before the run. The seed
string carries them: `size.mode.evil.flagbits.text` with `word|` tokens in front of the text.

---------------------------------------------------------------------------------------------------------------------

# 2. The pass pipeline

## 2.1 The runner

- A pass is **a name, a time weight and a body**. The runner appends them in order, then runs each enabled pass:
  reset the random stream to the world seed; look up the pass's settings by name in the configuration; run; check that
  no liquid is left in motion; record a result.
- **The configuration** (an embedded JSON file) holds per-pass numbers as **ranges with a scaling mode**:
  a minimum, a maximum and "scale with area", "scale with width" or "don't scale" (for example cabins: 35 to 40, by
  area). Scaled value = min/max × (area / 5.04 M) or × (width / 4200), then a uniform roll in [min, max]. Chances are
  plain numbers (a pyramid chance of 0.8). Section 8.3 has the whole table.
- **Passes can be disabled by name** (a special world turns off the snow, desert and jungle passes and lays its own), and
  a debug controller can pause after any pass, snapshot the world, re-run from a snapshot, and compare each pass's result
  with the last run's (section 12.3).

## 2.2 The order

109 passes are written; a normal world runs 106 of them (the other three exist only for special worlds, and one more,
a wavy-cave pass, does nothing outside one special world). Grouped by what they do, in order; the numbers are the pass's
position in a normal world:

| # | Phase | What it does |
|---|---|---|
| 1 | Terrain | the surface walk and rock line; fills every column with dirt then stone; sets the layer lines (3) |
| 2–3 | Landmarks | dune fields with pyramid candidates (positions only, built in pass 41); ocean-edge sand |
| 4–7 | Surface shape | sand patches in the dirt layer; dirt ridges on the surface; mountains (a dirt mound, its cave mouth kept for pass 34); the dirt walls behind the surface |
| 8–10 | Strata | stone blobs in the dirt, dirt blobs in the stone, clay |
| 11–15 | Caves | small holes, dirt-layer caves, rock-layer caves, surface shafts and deep tunnel systems (4); the special-world wavy caves |
| 16–18 | Climate biomes | the snow column; grass seeds on surface dirt; the jungle column (6.2–6.3) |
| 19–21 | More biomes | jungle mud caves to jungle grass; the desert and its hive (6.4); glowing-mushroom caves |
| 22–23 | Special caves | marble caves, granite caves (4.5) |
| 24 | Sky | floating islands and sky lakes (positions kept for their houses, pass 70) |
| 25–27 | Deep soils, ores | mud and silt in the caverns; **ores and shinies** (5) |
| 28 | Webs | cobweb blobs in caves |
| 29 | Underworld | the ash band, lava sea, ash islands, the underworld ore; ruined towers (6.8) |
| 30 | Evil | the evil biome(s): surface recolour, chasms, orbs, altars (6.5) |
| 31 | Lakes | surface lakes, where the ground passes a flatness test (9) |
| 32 | Snow cleanup | stone to ice, silt and mud to slush inside the snow column |
| 33 | Dungeon | the crawler (8.4) |
| 34 | Mountain caves | the cave mouths reserved in pass 6 |
| 35 | Beaches and oceans | the ocean floor curve, water, shell piles' starts (3.4) |
| 36–38 | Gems; loose sand; sea caves | gem blobs; sand that would fall is dropped to rest; a cave in the sea floor, 1 in 3 per side |
| 39 | Fourth liquid | one lake of a transforming liquid on the jungle's side, deep (reserved 200 × 200) |
| 40–42 | Walls; pyramids; wall runners | clean dirt walls; build the pyramids reserved in pass 2; vary walls |
| 43–44 | Living trees | giant hollow trees and their wall cores (10.1) |
| 45 | Altars | the evil altars (8.3) |
| 46 | Jungle water | water poured on jungle surface grass |
| 47 | Temple | the jungle temple (8.5) |
| 48–49 | Hives; shrines | bee hives with honey patches; jungle shrines (small huts of the plan's block) |
| 50 | **Settle liquids** | run the liquid simulation in quick mode until still (9) |
| 51–53 | Water cleanup; oasis; piles | no water over sand; oases in the desert; shell piles, marble piles, spike pits |
| 54 | Smoothing | bevel exposed edges with slopes and half blocks |
| 55–57 | Waterfalls; thin ice; wall variety | half-block emitters by pools; thin ice over cold water; underground wall kinds by depth |
| 58–59 | Life crystals; statues | (8.3) |
| 60–63 | **Cabins and chests** | cave cabins, buried chests, underworld chests, desert cabins; surface chests; shrine chests; underwater chests (8.6–8.7) |
| 64–66 | Cave decor | spider caves, gem caves, moss caves — each chosen by **measuring a cave's size** (4.4) |
| 67–71 | Temple part 2; enclosed walls; jungle trees; island houses; quick cleanup | |
| 72–74 | Pots; underworld forges; spreading grass | pots (with graveyards and boulder piles), forges in underworld houses, grass spread over exposed dirt; evil spread on the surface; lava cleanup |
| 75–78 | Surface ore; logs; traps; piles | ore and stone peeking out; fallen logs and ponds; traps; small piles |
| 79–82 | Spawn; grass walls; starting townsperson; sunflowers | |
| 83–97 | Plants | trees, herbs, dye plants, webs and honey, weeds and pumpkins, mushroom-cave plants, jungle plants, vines, flowers, mushrooms, exposed gems, long moss, jungle walls, bee larvae |
| 98 | Micro-places | trapped chests, thin ice, sword shrine, campsites, explosive trap rooms, underground giant trees, evil pits, minecart tracks, lava traps (8.8) |
| 99 | **Settle liquids again** | |
| 100–106 | Finish | cactus, palms, coral; tile cleanup; the temple altar; lily pads, cattails, bamboo, seaweed; speleothems and gem trees; broken-trap cleanup; final cleanup |

## 2.3 How passes talk to each other

Passes never call each other. They communicate four ways, and each is a pattern worth keeping:

1. **The blackboard.** A static bag of "gen vars": the layer lines (surface low/high, rock low/high, water line, lava
   line), the plan's origins, and lists that one pass fills and a later pass reads: pyramid candidates (pass 2 → 41),
   mountain-cave mouths (6 → 34), tunnel and lake x-positions (used to keep lakes and living trees apart from them), the
   desert's rectangle and hive rectangle, the snow column's left and right edge **for every row**, island positions
   (24 → 70), shrine positions (49 → 62), oasis positions, the fourth-liquid lake's position, chest counters.
2. **The reservation map** (8.1): rectangles that placed things register; protected ones forbid any later overlap.
3. **The tiles themselves.** Most rules read what is already there: a lake needs flat dirt; a cabin's style comes from
   the blocks around it; a herb's kind from the block it stands on; the desert refuses a spot with jungle mud or snow;
   biome caves avoid each other by scanning for the other's blocks; spider caves need an open cave of a measured size.
   So **the order is the dependency graph**: a pass may read only what earlier passes made.
4. **Temporary rules switched around a pass.** A pass may flip a block's solidity for its own run (so liquids or
   placement treat it differently) and flip it back after.

"Reserve early, build late" appears again and again: a place's *position* is decided when the world is open enough to
choose well (dunes, islands, mountains), and the place is *built* after the passes that would have damaged it (caves,
ores, the dungeon). Built pieces are protected by the reservation map from everything after.

---------------------------------------------------------------------------------------------------------------------

# 3. Terrain

## 3.1 The surface walk

The surface is not noise. It is **one walk across the width**, column by column, in runs of a "feature kind":

| Kind | Run length | Height step per column (normal world) |
|---|---|---|
| plateau | 5–39 columns × 1–5 | while 1-in-7: ±1 (almost flat) |
| hill | 5–39 | rise while 1-in-4; fall while 1-in-10 |
| dale | 5–39 | fall while 1-in-4; rise while 1-in-10 |
| mountain | 5–39 | rise while 1-in-2; fall while 1-in-6 (steep: about 1 a column) |
| valley | 5–39 | fall while 1-in-2; rise while 1-in-5 |

("while 1-in-n: +1" means keep adding while a 1-in-n roll succeeds: a geometric step with mean 1/(n-1).) A new kind is
rolled when a run ends or when the height hits a clamp. Rules on top:
- **Clamps:** the surface stays between 17 % and 26 % of the world's height from the top (19 % on the small world); beach
  columns between 17 % and 23 %. Hitting a clamp ends the run. Over 30 re-runs the walk reaches both clamps on nearly
  every world: the relief is about **7–9 % of the height** (84 tiles on the small world, about 60 of our blocks).
- **A safe middle:** the middle 10 % of the width rolls no mountains or valleys; the middle 4 % is always plateau. The
  spawn is there; many later passes also keep out of the middle (section 8.2).
- **The rock line** walks beside it: each column, while 1-in-3, move by −2..+2; then pushed to stay between 6 % and 35 %
  of the height below the surface. Each column is filled: air above the surface, dirt to the rock line, stone below.

Layer lines from the walk (our re-run, 30 seeds a size; shares of the world's height, mean and range):

| Line | Rule | Small | Medium | Large |
|---|---|---|---|---|
| surface (highest / lowest) | the walk's min / max | 0.19 / 0.26 | 0.17 / 0.25 | 0.17 / 0.25 |
| "world surface" | deepest surface + 25 | 0.28 | 0.27 | 0.26 |
| rock (highest / lowest) | the rock walk's min / max | 0.31 / 0.38 | 0.31 / 0.38 | 0.31 / 0.37 |
| "rock layer" | world surface + the rock depth rounded down to 6 | 0.38 (0.34–0.45) | 0.38 | 0.37 |
| water line | midway rock layer → bottom, then −100..+19 | 0.66 (0.60–0.71) | 0.66 | 0.67 |
| lava line | water line + 50..79 | 0.71 (0.66–0.76) | 0.70 | 0.70 |
| underworld | height − 200 | 0.83 | 0.89 | 0.92 |
| sky | above 0.35 × world surface | < 0.10 | < 0.09 | < 0.09 |

## 3.2 Landforms added on top

- **Mountains:** 0.001 × width (4 / 6 / 8 by size), 25–75 % across, not near the middle, 100+ apart, never within 50 of sand: a dirt
  mound 80–120 wide and 40–55 tall laid by a rising brush. Its mouth is kept on the blackboard; after the
  dungeon a recursive cave is dug into it down to 50 below the rock layer (40–49 steps).
- **Dirt ridges:** 0.0015 × width (6 / 9 / 12): ten points 5–10 apart along the surface, each throwing a dirt brush
  left and right just above the ground.
- **Dunes:** 1–2 dune fields scaled by width, far from the jungle (600 × size), the middle (300) and the snow (300); each
  has an 80 % chance of a pyramid candidate within 200.

## 3.3 Strata: blobs of one soil in another

All laid by the worm brush (section 4.1) as tiny blobs, by layer, per area:

| Blob | Where | Per area | Small / medium / large | Size (strength, steps) |
|---|---|---|---|---|
| stone in hills | above the highest surface | 1.5e-4 | 756 / 1728 / 3024 | 4–14, 5–39 |
| stone near the surface | surface band | 2e-4 | 1008 / 2304 / 4032 | 4–9, 5–29 |
| stone in the dirt layer | deepest surface → deepest rock | 4.5e-3 | 22.7 k / 51.8 k / 90.7 k | 2–6, 2–22 |
| dirt in the stone | highest rock → bottom | 5e-3 | 25.2 k / 57.6 k / 100.8 k | 2–5, 2–39 |
| clay | hills / surface band / dirt layer | 2e-5 / 5e-5 / 2e-5 | | 4–13 / 8–13 / 8–14 |
| sand patches | world surface → rock layer | 0.013 × width | 54 / 83 / 109 | 15–69, 20–129 (about 2,000 tiles each) |
| mud in the caverns | rock → bottom | 1e-3 | 5 k / 11.5 k / 20 k | 2–5, 2–39 |
| silt | caverns | 1e-4 + 5e-4 | | 5–11 / 2–4 |
| underworld ore | the bottom 140 rows | 8e-4 | 4 k / 9.2 k / 16 k | 2–6, 3–6 |

The result is the reference's look: the dirt layer is speckled with stone, the stone is speckled with dirt, so the
boundary between them is a gradient, not a line. Clay near the top is turned back to dirt in the first 5 tiles under the
surface (so grass can grow).

## 3.4 Beaches and oceans

After the dungeon, each edge becomes an ocean. From the shore outward, the floor drops by a **step that shrinks with
distance** (a tuned curve, not noise):

| Columns from shore | Drop per column |
|---|---|
| 0–2 | 2.0–3.8 |
| 3–5 | 1.5–2.9 |
| 6–8 | 1.0–1.9 |
| 9–14 | 0.7–1.3 |
| 15–49 | 0.5–1.0 |
| 50–74 | 0.4–0.8 |
| 75–99 | 0.3–0.6 |
| 100–149 | 0.2–0.4 → 0.1–0.2 |
| 150–199 | 0.05–0.1 → 0.01–0.02 (a shelf) |
| 200–229 | 0.1–0.2 |
| 230–244 | 0.5–1.9 (the shelf's edge: a second, steep drop) |
| beyond | 0.1–0.2 |
| the last 30 columns | 1 a column (the world's edge) |

So an ocean is a steep beach, a long shallow shelf, then a drop. Water fills to three quarters of the floor depth; the
floor is 15–19 tiles of sand. One world in four takes a second, "flats" curve on one side that starts almost level
(0.001–0.002 a column) and steepens slowly instead. A sea cave is dug into the floor at 55–94 from an edge, 1 in 3 per side.

---------------------------------------------------------------------------------------------------------------------

# 4. Caves and tunnels

## 4.1 The worm brush: one tool for nearly everything

The reference's workhorse is a single routine: **a blob that wanders and shrinks**. Called with a start, a strength, a
step count and a block (or "air", or "air and liquid"):

```
pos = start; vel = (random −1..1, random −1..1)   (or a given velocity)
for step = steps .. 1:
    s = strength × step / steps                      (tapers linearly to nothing)
    for each tile in the square of side s around pos:
        if |dx| + |dy| < strength / 2 × (1 ± 0.15 jitter per tile):   (a diamond, ragged)
            AIR:          clear it
            AIR+LIQUID:   clear it; fill with water above the water line, lava below the lava line, nothing between
            a block:      replace solid tiles (or also add into air, if asked); never over protected kinds
    pos += vel   (twice, three times ... up to eleven times when s > 50, 100 ... 900: big brushes travel faster)
    vel += (±0.05, ±0.05) per step, clamped to −1..1   (or y kept fixed for a level brush)
```

The same routine, with different numbers, lays: caves, cave pockets, sand and clay patches, stone and dirt strata, every
ore vein, gems, the jungle (a brush 600–900 tiles wide climbing to the surface), mud caves, ash islands in the
underworld, the underworld ore, mountains' cores. Our measured blob sizes for the reference's rolls:

| Roll | Strength, steps | Tiles (mean, 10–90 %) |
|---|---|---|
| ore vein, near the surface | 3–5, 2–5 | 9 (3–16) |
| ore vein, dirt layer | 3–6, 3–6 | 13 (4–24) |
| ore vein, caverns | 4–8, 4–7 | 25 (10–41) |
| gem | 2–5, 3–6 | 9 (2–17) |
| small hole (a / b) | 2–4, 2–19 / 8–14, 7–29 | 10 / 119 |
| dirt-layer cave | 5–14, 30–199 | 446 (143–799) |
| rock-layer cave | 6–19, 50–299 | 942 (411–1682) |
| sand patch | 15–69, 20–129 | 2070 (630–3842) |

## 4.2 The cave passes

| Pass | Where | Count | Brush | Liquid |
|---|---|---|---|---|
| small holes | deepest surface → bottom | 0.0015 × area, two brushes each: 15 k / 35 k / 60 k | 2–4, 2–19 and 8–14, 7–29 | 1 in 5 |
| dirt-layer caves | highest surface → deepest rock | 3e-5 × area: 151 / 345 / 604 | 5–14, 30–199 | 1 in 6 |
| rock-layer caves | deepest rock → bottom | 1.3e-4 × area: 655 / 1497 / 2620 | 6–19, 50–299 | 1 in 10 |
| surface shafts, thin | from a surface column | 0.002 × width: 8 / 12 / 16 | 3–5, 5–49, falling 1 a step | no |
| surface shafts, wide | from the surface | 0.0007 × width: 2 / 4 / 5 | 10–14, 50–129, falling 2 | no |
| surface chasms, deep | from the surface, three brushes | 0.0003 × width: 1 / 1 / 2 | 12–24, 150–499, falling 4 (+ two more) | no |
| surface tunnels, level | from the surface | 0.0004 × width: 1 / 2 / 3 | 7–11, 150–249, level | no |
| deep tunnel systems | rock layer → 400 above bottom | 5 × size: 5 / 7 / 10 | the tunnel digger (4.3) | half wet |

Placement rules for all of them: not within ~340 of an edge above the surface (the beaches), and **not in the middle**
(45–55 % across, down to 150 under the surface) so the start area is solid and safe. A celebration world moves these.

## 4.3 The tunnel digger

A second routine, for long passages: walk `steps` times in a direction with a little wobble, clearing a diamond of a
size that random-walks between 0.6× and 2× its start; return where it ended. Two shapes of deep tunnel system, a coin
flip each:
- **branching:** 7–8 legs of 6–19 steps (size 4–8), the direction re-rolled ±2 a leg (clamped ±1.5); off each leg's end a
  long side tunnel of 30–49 steps (size 3–5) ending in a round chamber (a brush of 10–19);
- **flooded:** 15–29 legs of 5–14 steps (size 2–5), every tile it clears filled with water.

## 4.4 Caves chosen by measuring them

Some decoration needs a cave of the right size, so the pass **measures** before it builds: from a random point it
flood-fills the open space (up to a cap) and counts the tiles and what borders them.
- **Spider caves:** 0.005 × width (21 / 32 / 42); a cave of 500–3500 open tiles, below the midpoint of the dirt and rock
  layers; up to width/2 tries; then webs and wall paint spread through it.
- **Gem caves:** 0.003 × width (12 / 19 / 25); a cave of 50–299 tiles, below the rock layer, bordered by plain stone, no
  lava and no ice; up to 1000 tries.
- **Moss caves:** width/2100 (2 / 3 / 4), between the rock layer + 40 and the lava line − 40, out of the middle 24 %,
  no other biome's blocks within 50; moss of the world's picked colours.

## 4.5 Special caves: two other ways to make a shape

- **Marble caves** (4–8 by area): a coarse grid of 3 × 3 "slabs", 26–49 × 13–19 slabs (80–150 × 40–60 tiles); each slab
  is empty, solid, half, or one of four diagonal halves, chosen from its neighbours, so the cave has clean sloped walls;
  a lens-shaped opening, columns and floor pieces.
- **Granite caves** (4–8 by width): **a small simulation**. A 200 × 200 grid of "magma" cells, open space resisting 1,
  rock 4; a source of pressure 25 at the centre for the first 2 of 300 steps; each active cell takes the mean pressure of
  its 8 neighbours, flows into inactive neighbours when it has pressure, and wears its resistance down as it flows. The
  cells the flow reached become granite, with open space where pressure beat a band (a sine of the row gives layered
  ledges); lava inside if deep enough.
- Both are placed by **stratified sampling**: the width is cut into N equal strips (N = the count) and one site is tried
  per strip, in the caverns, 100 tries each, so they spread evenly instead of clumping.

---------------------------------------------------------------------------------------------------------------------

# 5. Ores, gems and soil pockets by depth and world size

## 5.1 The four metal tiers

Every vein is one brush (4.1); counts are per area, so a bigger world has proportionally more. Bands: S = the surface band
(highest to lowest surface), D = the dirt layer (lowest surface to deepest rock), C = the caverns (highest rock to the
bottom), H = above the highest surface (only lands where there is ground: hills, mountains, floating islands).

| Tier (one of two metals) | Band | Per area | Small / medium / large | Brush |
|---|---|---|---|---|
| 1 | S | 6e-5 | 302 / 691 / 1210 | 3–5, 2–5 |
| 1 | D | 8e-5 | 403 / 922 / 1613 | 3–6, 3–6 |
| 1 | C | 2e-4 | 1008 / 2304 / 4032 | 4–8, 4–7 |
| 2 | S | 3e-5 | 151 / 346 / 605 | 3–6, 2–4 |
| 2 | D | 8e-5 | 403 / 922 / 1613 | 3–5, 3–5 |
| 2 | C | 2e-4 | 1008 / 2304 / 4032 | 4–8, 4–7 |
| 3 | D | 2.6e-5 | 131 / 300 / 524 | 3–5, 3–5 |
| 3 | C | 1.5e-4 | 756 / 1728 / 3024 | 4–8, 4–7 |
| 3 | H | 1.7e-4 | 857 / 1958 / 3427 | 4–8, 4–7 |
| 4 | C | 1.2e-4 | 605 / 1382 / 2419 | 4–7, 4–7 |
| 4 | H | 1.2e-4 | 605 / 1382 / 2419 | 4–7, 4–7 |
| evil ore | rock layer → bottom | 2.25e-5 | 113 / 259 / 454 | 3–5, 4–7 |

What it adds up to (small world, our band heights from 3.1 and blob sizes from 4.1): **about one vein per N tiles of its
band, and its share of the ground**:

| Tier | Surface band | Dirt layer | Caverns |
|---|---|---|---|
| 1 | 1 per 1,170 (0.8 %) | 1 per 1,530 (0.9 %) | 1 per 3,460 (0.7 %) |
| 2 | 1 per 2,340 (0.4 %) | 1 per 1,530 (0.9 %) | 1 per 3,460 (0.7 %) |
| 3 | — | 1 per 4,700 (0.3 %) | 1 per 4,600 (0.5 %) |
| 4 | — | — | 1 per 5,760 (0.4 %) |
| evil | — | — | 1 per 27,700 (0.1 %) |

So: **veins get fewer but bigger with depth**, which keeps the share of ore in the ground roughly flat for the low tiers;
**each higher tier starts deeper and is rarer**; the two top tiers also sit high up in hills and floating islands, a
reward for climbing as well as digging. Ores are laid **after** the caves, so they never float in a cave, and they replace
whatever solid is there (dirt, stone, clay, mud), not only stone.

## 5.2 Gems

Six gems, each a tiny brush (2–5, 3–6) set **only into plain stone** below the world surface (three tries to land on
stone, else skipped). Counts are per width, so they set the gems' rarity order:

| Gem rank | × width | Small / medium / large |
|---|---|---|
| commonest | 0.10 | 420 / 640 / 840 |
| 2 | 0.09 | 378 / 576 / 756 |
| 3 | 0.06 | 252 / 384 / 504 |
| 4 | 0.05 | 210 / 320 / 420 |
| 5 | 0.02 | 84 / 128 / 168 |
| rarest | 0.01 | 42 / 64 / 84 |

The jungle seeds its own two gems (6 × size blobs at each of its three anchor points), the desert its own, and gem caves
(4.4) and gem trees in the caverns add more.

## 5.3 Ores that appear later: progression rounds

The late metals are **not in the generated world at all**. When the world enters its second half (the hard mode), every
time a player breaks one of the evil altars (16 / 38 / 66 of them, 8.3), new veins are added through the whole world,
cycling three late tiers:

| Altar # (mod 3) | Late tier | Veins on the small world, round 1 | Depth |
|---|---|---|---|
| 0 | late 1 (one of two, rolled the first time) | ≈ 277 (≈ 249 for its twin) | world surface → 150 above bottom |
| 1 | late 2 | ≈ 191 (≈ 172) | rock layer → … |
| 2 | late 3 | ≈ 119 (≈ 107) | ⅔ of the way from rock layer to bottom → … |

Count = (width / 4200) × (310 − 85 × tier) × 0.85 / round, where round = 1 for the first three altars, 2 for the next
three, and so on: **each round adds less**. These use the live random, not the seed (12.4).

---------------------------------------------------------------------------------------------------------------------

# 6. Biomes: surface and underground

## 6.1 The list

Every biome is **a body of blocks**, made by one of a handful of shape methods, at a position the plan or a search
picks. There is no biome map; a place's biome at play time is read back from the blocks around it (6.10).

| Biome | Shape method | Where | How many | Avoids |
|---|---|---|---|---|
| forest (the default) | the surface walk + grass | everywhere else | — | — |
| snow | a column with walking edges, converting blocks | the dungeon's side, 25–40 % or 60–75 % | 1 | — |
| jungle | three wandering mud brushes + one giant brush climbing to the surface | the far side, 15–30 % in | 1 | — |
| desert | a box from a description; sand mound; a hive by a metaball field | near the middle, on the jungle's side | 1 (+ 1–2 dune fields) | jungle mud, snow |
| evil | a stripe recoloured down to a walking depth + chasms | anywhere but the middle | 2 / 3 / 4 | dungeon, middle, desert, snow, jungle |
| glowing mushrooms | a deep blob of mud and caves | caverns, 20–80 % across | 6 / 10 / 12, 500 apart | snow, jungle, desert, other biomes |
| marble, granite | slab grid; pressure simulation | caverns, one per strip | 4–8 each (by area / width) | the middle |
| hives | a ring and honey | midway surface/rock layer → 300 above bottom | 6–8 / 8–12 / 11–16 | reserved areas |
| underworld | a band at the bottom | the bottom 200 | 1 | — |
| sky | floating islands, sky lakes | at least 50 above the highest surface | 3+1 / 5+2 / 6+3 | the middle, each other |
| ocean | the depth curve | both edges | 2 | — |
| fourth-liquid lake | a shaped pool | deep, the jungle's side | 1 | protected 200 × 200 |

## 6.2 Snow: a column with walking edges

From the surface down to 140 above the lava line, each row has a left and right edge (stored per row on the blackboard):
left moves −4..+3, right −3..+4 each row, then each is **averaged with the row above** (a smoothing that keeps the
walls ragged but continuous), and 1 row in 4 both shift one step toward the dungeon's side (the column leans). In the
row band, blocks are converted by a table: dirt, grass, clay, sand → snow; stone → ice. Below lava line − (160–199) the
conversion becomes a ragged fringe: a depth that random-walks 0–50 hangs under each column. Later (pass 32) stone still
inside becomes ice and silt or mud becomes slush. **A biome is a conversion table applied inside a shape**, not a separate
generator.

## 6.3 Jungle: one giant brush

Scale s = width / 4200 × 1.5. From (jungle origin, midway between rock layer and bottom): three times, move by up to
(100, 100), (250, 150), (400, 150) × s and lay a mud brush 250–499 × s strong (50–149 steps, pushed sideways: the
first toward the middle, the last away), each seeding the jungle's two gems around it. Then from the three points' average, **one brush 400–599 × s
wide, 10,000 steps, moving straight up 20 tiles a step** (it stops at the sky): a mud column from deep in the caverns to
the surface, 600–900 tiles wide on the small world. Then a winding tunnel from the centre to the surface (with side
pockets), holes in the mud walls (width/4 of them), 20 × s more mud brushes around the first anchor, 10 × s clusters of
8 × s caves (1 in 7 wet), and 300 × s stone patches with jungle-gem blobs (1 in 4). Mud that touches air becomes jungle
grass; the surface grass gets water poured on it (pass 46); a jungle hut material and a temple are added later.

## 6.4 Desert: a description, then a field

The desert is built from **a description object** made first and validated:
- width = 4 × 80 × size tiles (320 on the small world); block grid 80 × size columns × (255–340) × size rows, each block
  4 × 2 tiles; the hive is 2 × rows tall (510–680 tiles: it reaches deep into the caverns);
- top = midway between the average and the lowest surface over the span, + 40–59;
- invalid if the row at the surface's bottom holds jungle mud, jungle grass, snow or ice. The pass retries with a wider
  offset, then flips to the other side of the middle, then gives up checking.

Then a sand mound over the top, a 1-in-2 chance (configuration) of one of four entrance shapes (chambers, an ant-hill
shaft, a larva hole, a pit), and **the hive**:
1. Inside an ellipse on the block grid, each block is on with 1 in 2.
2. From on-blocks (1 in 2 of them) a flood of depth 2 gathers clusters; clusters of 3+ are kept.
3. Each cluster's blocks try to claim their neighbours; a claimed cluster dissolves into the claimer or vanishes (1 in 2).
4. Clusters smaller than 4 are dropped; each block is jittered by ±0.25.
5. For every tile: **field = Σ 1/distance² to the blocks of the nearest cluster + the same for the second-nearest**.
   field > 3.5: open tunnel (with the hive wall behind); > 1.8: hardened wall rock (and lava below the surface); > 0.7
   (or outside the ellipse's rim): sand, 1 in 3 hardened (a stateless per-tile hash); > 0.25: sand with a chance rising
   from 0 at 0.25 to 1 at 0.7.

That is a **metaball** pattern: blobby linked tunnels with rounded walls and a soft rim. Then oases on the surface, and
two extra cabins (by area) are placed inside the hive (8.6).

## 6.5 The evil biome

Count 0.00045 × width (2 / 3 / 4). For each: a centre 500 in from the edges; span = centre ± (100–299). Rejected and
re-rolled if it overlaps: the dungeon ± 100, the middle ± 200 (spawn), the desert, the snow's or jungle's measured x-range
**(and each failure shrinks that tolerance by one tile from each side, so a crowded world still finds room)**. Then:
- the stripe's columns are recoloured from the surface down to a depth that walks ±2 per column, by a table (grass →
  evil grass, stone → evil stone, sand → evil sand, ice → evil ice, the two sandstones → evil sandstones, jungle grass →
  evil jungle grass); a feathered edge (the first and last 5 columns convert with 1 in 2);
- kind A: a central blob with branches; kind B: **chasms**, a vertical runner every so often (1 in 35 columns, 50–99
  steps) and one long one (150–299 steps), each ending in a small chamber holding an orb (a breakable prize: breaking
  them summons a boss and drops loot);
- 10–14 altars set on its own ground (the search box widens a tile per 100 failures), on top of the ones scattered
  through the caverns (8.3); the evil ore (5.1) belongs to it too.

## 6.6 Mushrooms, hives, marble, granite

- **Glowing mushrooms:** width / 700 (6 / 10 / 12), each at least 500 from the others, between rock layer + 50 and 300
  above the bottom, rejected if a ±100 box (sampled every 3 tiles) holds snow, ice, jungle, marble or granite, or the
  desert; a mud blob with caves, mushroom grass, giant mushrooms (by the plant passes).
- **Hives:** 1 + (5–7) × size; random points from midway between the surface and the rock layer down to 300 above the
  bottom, 20 in from the sides; each hive places 0–4 honey patches
  30–90 away at random angles (10,000 tries each budget).
- Marble and granite: 4.5.

## 6.7 Floating islands

Count 0.0008 × width (3 / 5 / 6) + sky lakes (1 / 2 / 3): x in 10–90 %, not within 150 of the middle, at least 180
apart; y = anywhere from row 90 down to 100 tiles above the ground under it, and never lower than the highest
surface − 50. The first ones are islands
(cloud, dirt, grass, a house later), the last ones lakes (a cloud bowl of water). Ores of tiers 3 and 4 seeded "above
the surface" land in them.

## 6.8 The underworld

- Ceiling: a line random-walking ±3 per column between 190 and 160 above the bottom; 20 rows above it become ash;
  everything below is cleared.
- Lava floor: from a line that walks ±10 between 120 and 60 above the bottom, every open tile down to 10 above the bottom
  fills with lava; rows 145 and 144 above the bottom are lava across the whole width (a lava sea level).
- Ash pillars and islands: per column 1 in 13, an ash brush 5–29 wide and 1000 steps that sinks 1 a step (hanging
  columns that join floor and ceiling), plus left and right brushes and carved pockets (liquid); 1 in 50 columns another
  sinking brush from deeper down.
- The underworld ore (3.3) in the bottom 140 rows; ash grass and ash trees only in the outer 17 % at each side; ruined
  towers (8.7) with forges and the deepest chests.

## 6.9 Late changes to biomes

When the world enters hard mode, two **diagonal stripes** are driven through the whole world from 30–40 % across (one
holy, one evil, opposite ways), converting every block they pass by the same conversion tables; and evil and holy blocks
spread slowly at play time (a random tile tick converts neighbours). These use the live random.

## 6.10 How a biome is recognised at play time

Nothing stores "this is the jungle". Every so often the game **counts the tiles of each biome's blocks in a box a little
bigger than the screen** around the player and compares the counts with thresholds:

| Biome | Tiles needed in view |
|---|---|
| graveyard (tombstones) | 28 |
| meteor | 75 |
| glowing mushrooms | 100 |
| holy | 125 |
| jungle | 140 |
| dungeon (bricks) | 250 |
| each evil, the fourth liquid | 300 |
| snow, desert | 1500 |

Plus the layer by depth (section 7). Music, backgrounds, creature spawns, fishing and weather all key off that result,
so a player who builds 140 jungle blocks makes a jungle. The world's look and its rules are one thing: the blocks.

---------------------------------------------------------------------------------------------------------------------

# 7. The underground layers

| Layer | From → to | Share of height (small world) | What it holds |
|---|---|---|---|
| space | top → 0.35 × world surface | 0–10 % | floating islands, sky lakes; thin air (gravity and spawns change) |
| surface | → world surface | 10–28 % | the walk, grass, trees, lakes, oceans, surface chests (wooden), tiers 1–2 near the top, the evil stripes, dunes, the snow and jungle tops |
| underground (dirt layer) | → rock layer | 28–38 % | dirt with stone blobs, clay, sand patches, dirt-layer caves (1 in 6 wet), tiers 1–3, cabins start here (+20), the dungeon's start (midway surface → rock), hives |
| caverns | → underworld | 38–83 % | stone with dirt blobs, mud, silt, rock-layer caves (1 in 10 wet: water above the water line ~66 %, dry between, lava under the lava line ~71 %), all four tiers + the evil ore, gems, marble, granite, mushroom caves, spider / gem / moss caves, the temple (rock layer → 600 above bottom), life crystals (⅓ of the way down the dirt layer → 300 above bottom), altars, gold chests, the deepest snow fringe |
| underworld | height − 200 → bottom | 83–100 % | ash ceiling, open air, ash islands, a lava sea at 145 above bottom, lava floor, underworld ore, ruined towers, the deepest chests (a shuffled prize list) |

The layer lines are **outputs of the terrain walk**, not constants: the rock layer is wherever the deepest rock ended up,
the liquid lines are re-rolled ±60 around the midpoint of what remains. Most counts and depths after the first pass are
written relative to these lines, so everything scales with the world's height and moves with its terrain.

---------------------------------------------------------------------------------------------------------------------

# 8. Structures

## 8.1 The reservation map

A list of rectangles, and a second list of **protected** rectangles. `CanPlace(rect, padding, allowed blocks)` refuses
if the padded rectangle is out of the world, overlaps any protected rectangle, or contains any block not in the allowed
set (a whitelist per caller: "general placement" blocks are the ordinary ground; cabins forbid dungeon bricks, temple
blocks, evil blocks, chests). `AddStructure` records a placed thing with padding (desert: the whole column above it +10;
granite: its reach + 8); `AddProtectedStructure` also forbids anything later overlapping it (the shrines, the fourth-
liquid lake, the temple, the dungeon's bounds). The map is saved with the debugging snapshots.

## 8.2 Placement patterns (each is a reusable rule)

1. **Rejection with a budget.** Roll a point in a window; test it (blocks, reservations, distances to the same kind);
   on failure try again; after N failures (1,000, 10,000, width × 10) **count it as placed and move on** so a crowded
   world never hangs.
2. **Relaxation.** When failures pile up, widen the window: the temple's x-window grows by 0.05 every million failures up
   to 0.35, ten times, then falls back to a fixed spot (the mirror of the dungeon at rock layer + 100); the evil biome
   shrinks its avoidance by a tile per failure; the desert flips sides.
3. **Stratified sampling.** Cut the width into N strips and place one per strip (marble, granite): even spread, no
   clumps, still random within each strip.
4. **Minimum spacing to its own kind** (mushroom biomes 500, islands 180, lakes 150, pyramids 220, mountains 100).
5. **Keep the start safe.** The middle of the world is out of bounds for most of it: tunnels ±10 %, caves and lakes ±5 %,
   evil ± 200 tiles, living trees ± 200, islands ± 150, moss ± 12 %, mountains ± 90.
6. **Reserve early, build late** (2.3).
7. **Fit to the space.** A cabin measures the cave it is in (8.6); a lake needs flat ground at a measured width (9.2);
   spider and gem caves need a cave of a measured size (4.4).
8. **Take your look from the neighbours.** A cabin, a campsite and a chest choose their materials by counting the blocks
   around them (8.6, 8.7).

## 8.3 Counts at a glance

| Thing | Count (small / medium / large) | Where |
|---|---|---|
| dungeon | 1 | its side, beach → 20 %; starts midway surface → rock ±200 |
| jungle temple | 1; 10–15 / 15–23 / 20–31 rooms | jungle, rock layer → 600 above bottom |
| cave cabins | 35–40 / 80–91 / 140–160 (area) | surface + 20 → 230 above bottom |
| loose buried chests | 35–40 / 80–91 / 140–160 (area) | midway surface/rock → 230 above bottom |
| underworld chests | 10–15 / 15–22 / 20–30 (width) | the underworld |
| desert cabins | 2 / 4 / 8 | inside the hive |
| surface chests | 21 / 32 / 42 (0.005 × width) | the surface band, behind dirt walls or in living trees |
| jungle shrines | 7–11 / 10–16 / 14–22 | jungle, deep, on the jungle's half |
| hives | 6–8 / 8–12 / 11–16 | midway down |
| living trees | 0–2 / 0–3 / 0–4 + groves | surface dirt |
| floating islands (+ lakes) | 3 + 1 / 5 + 2 / 6 + 3 | the sky |
| pyramids | 0–2 / 0–3 / 0–4 (0.8 a dune field) | dunes |
| evil altars | 16 / 38 / 66 (3.3e-6 × area) | between ⅓ of the dirt layer and ⅔ of the way to the bottom |
| life crystals | 100 / 230 / 403 (2e-5 × area) | ⅓ of the dirt layer → 300 above bottom |
| pots | 2016 / 4608 / 8064 (4e-4 × area) | cave floors |
| traps | 210 / 320 / 420 (0.05 × width) | underground |
| statues | 2 × the statue list × size | underground |
| trapped chests | 10–20 / 15–30 / 20–40 | converted from existing chests |
| thin-ice patches | 3–5 / 4–7 / 6–10 | under the snow |
| sword shrine | 1–2 / 1–3 / 2–4 attempts, 50 % each; 1 in 3 with an entrance | outer 30 %, 50–99 under the surface |
| campsites | 6–11 / 13–25 / 24–44 | underground |
| explosive trap rooms | 14–29 / 32–66 / 56–116 | caverns |
| underground giant jungle trees | 6–11 / 9–16 / 12–22 | jungle caverns |
| evil pits | 1–2 / 2–4 / 4–8 | |
| minecart tracks | 4–7 / 9–16 / 16–28 (150–300 / 228–457 / 300–600 long) + 1–2 / 1–3 / 2–4 long (400–1000 / …) | underground |
| teleporter pairs (one special world) | 10 × size, 40,000 × size tries | |

## 8.4 The dungeon: a crawler with feature passes

- Position from the plan; depth = midway between surface and rock layer ± 200, then nudged until there is ground under it
  and up to 60 of rock over it.
- Style: one of three brick colours (blocks, walls, cracked blocks).
- **Layout by a crawler.** Steps = width / 60 + 0..width / 180 (70–92 on the small world, × the style's step scale). Each step digs a **hall** (a
  moving brush 4–5 wide for 35–79 steps: level, sloped or, 1 in 5, a straight drop) from the crawler's position; a 5-step
  "room delay" counts down, after which each step has 1 in 3 to make a **room** (a ragged blob 15–29 strong, 10–19 steps)
  — half the time on a short branch (one or two halls, a room, then the crawler returns to where it was). A room at the
  start and the end.
- Every hall and room gets **its own seed** (`stream.next()`) and is built from its own stream.
- An entrance hall climbs from the crawler's highest room to the surface (up to 100 legs, with side rooms while still
  more than 100 under the surface), then **an entrance building** (one of a few kinds: the old-style gatehouse, a dome,
  a tower).
- Then the doorways and ledges are computed for every room and hall, and **feature passes run over the whole dungeon in
  order**: spikes, doors, wall variants, platforms, **biome chests** (5, or 6, locked prize chests, one per biome kind,
  each with a fixed prize), bookshelves, **one chest per room** (up to 1,000 tries a room), then (bounds +25) lights,
  traps, ground furniture, paintings, banners. A feature scalar grows with the room count so big dungeons get more.

## 8.5 The jungle temple

Rooms: 10–15 × size, each 25–49 × 20–34 (never taller than wide), laid in a **zig-zag**: 1–2 rooms sideways, then one a
room's height down and the direction reversed; a room that overlaps an earlier one is re-rolled until clear. The
last room (or the one that would reach the underworld) is the big one: 55–64 × 45–49, × 1.6 wide and × 1.35 tall, with
the altar. Bricks, corridors between rooms, traps and a locked door are added in two parts (passes 47 and 67); the altar
in pass 102. Placement: x = (0.5 + (0.1 to 0.35, widening to 0.45) × −dungeon side) × width, y in rock layer → 600 above bottom, on jungle
grass or mud, no living wood or dungeon bricks within 10 (relaxation in 8.2).

## 8.6 Cabins fitted to caves, styled by their neighbours

1. From the point, search **down** up to 200 to the first solid tile.
2. Find a room there: search **left and right** up to 25 for a wall (width clamped 15–30, anchored to the nearer wall),
   **up** up to 10 for a ceiling (height clamped 8–12). Try a room above and a room below the same way; each is kept only
   if a random number beats (its solid share + 0.2) (a room already full of rock is rarely kept).
3. All rooms must be in the world, above 220 from the bottom, clear of protected areas and of forbidden blocks (padding 5).
4. **Style by counting** the blocks in a 10-tile margin round the rooms: wood = dirt + stone; jungle = mud + 10 × jungle
   grass; mushroom = mud + 10 × mushroom grass; ice = snow + ice; desert = the sands and sandstones; granite; marble. The
   biggest score wins. Each style has a builder (its own blocks, walls, platforms, furniture) and a chest chance (all 1.0
   in the configuration).

## 8.7 Chests and loot

**The chest's kind comes from where it is** (checked in order): in the desert hive → sandstone chest (desert prize
list, a shallow list and a deep list split at 4/7 of the hive's depth); standing on snow or ice below the surface →
frozen chest (one of 7 cold prizes, uniform; 1 in 20 a rare machine instead); a jungle shrine → jungle chest (its own
list); in living trees → living-wood chest; in the dungeon → locked bricks' chest; below 205 above the bottom → the underworld chest
(the plan's shuffled prize list, in turn); in the sky → the island chest; under water → the water chest; deeper than
the world surface + 25 → gold chest; else wooden.

**The loot is one main item plus independent lines**, filled by depth band:

| Band | Main item | Example lines (chance → item, stack) |
|---|---|---|
| surface (above world surface + 25) | 1 of 11 starter tools and accessories, uniform | 1 in 6 glow sticks (40–75) · 1 in 6 throwing knives (150–300) · 1 in 6 a herb bag (1, +0–1 1 in 5, +0–2 1 in 10) · 1 in 6 bait (the same) · 1 in 3 grenades (3–5) · **1 in 2 bars of tier 1 or 2 (3–10)** · 1 in 2 rope (50–100) · 2 in 3 arrows or throwing stars (25–50) · 1 in 2 healing (3–5) · 2 in 3 recall (3–5) · 2 in 3 a buff potion of 6 (1–2) · 1 in 2 torches or bottles (10–20) · 1 in 2 silver coins (10–29) · 1 in 2 wood (50–99) |
| underground (→ rock layer) | from the underground list | **1 in 2 bars of tier 2 or 3 (5–14)** · 1 in 2 arrows or ammo (25–49) · 1 in 2 healing (3–5) · a buff potion of 9 (1–2) · 1 in 2 silver coins (50–89) · … |
| caverns (→ 250 above bottom) | from the cavern list | **1 in 2 bars of tier 3 or 4 (3–10)** · 1 in 4 more ammo (25–50) · better potions … |
| underworld | the next of the 5 shuffled prizes | the deepest tier of everything |

Rules round it:
- **The main item gets a random modifier** (11.2): 1 in 4 none, otherwise a roll from the item class's list.
- **Guaranteed once, then rarer:** two special items are given by the first chest of their band that qualifies (always),
  then only 1 in 3 or 1 in 8 after (a flag on the blackboard). Every world has at least one.
- **A bag for the deepest prizes:** the five underworld prizes are shuffled once (the plan) and handed out in turn, so
  every one appears before any repeats.
- **Prize chests locked behind progression:** the dungeon's biome chests have fixed prizes and open only with keys that
  drop late in the game.
- **Late conversion:** after all chests exist, 10–20 × width of them are chosen from the ones that qualify and turned into
  trapped chests (pressure plates and explosives wired round them).
- **Pots** (2,000+ on the small world) and **life crystals**, **orbs** and **altars** are loot sources by layer too; pots
  drop by depth when broken (at play time).

## 8.8 Small places ("micro-biomes")

Each is a class with `Place(origin, reservations)` that tests and builds, configured from the configuration file, placed
by rejection with a budget (8.2): campsites (a ring of dirt or the local block — sand in the desert, snow in the cold,
mud in the jungle, marble or granite where those are — a fire, logs, a backpack), explosive trap rooms, a sword shrine
(a small cave with a sword in stone; 1 in 3 with a tunnel up), thin ice over a pit, trapped chests, giant underground
jungle trees, evil pits, minecart tracks (a track generator that follows tunnels, 150–1000 long), lava traps (0.02 ×
width, 10,150 tries each, below the lava line − 100). The pattern: **a small place is code with a test, a build and a
reservation, plus three numbers in data (a count range, a scaling mode, a chance)**.

---------------------------------------------------------------------------------------------------------------------

# 9. Liquids

## 9.1 Five ways in

1. **Carving with liquid.** A brush with the "air and liquid" flag fills what it clears: **water above the water line,
   nothing between the lines, lava below the lava line** (a dry band about 50–79 tiles tall, about 5 % of the height).
   Which carvings are wet: small holes 1 in 5, dirt-layer caves 1 in 6, rock-layer caves 1 in 10, jungle caves 1 in 7, the
   flooded tunnel system 1 in 2.
2. **Oceans** (3.4) and **sky lakes** (6.7).
3. **Lakes:** 3–5 / 4–8 / 6–11; x away from the beaches and the middle, 150 from other lakes, 100 from mountain caves and
   ridges; the column must hit dirt (not sand) before the world surface, with no evil blocks within 50; then the ground
   must be **flat**: solid at ±20 within 10 rows, the row 20 above clear for ±60, and the box ±60 × 120 below at least
   80 % solid. A lake-maker digs and fills.
4. **Pours:** water on jungle surface grass (2 tiles deep), the underworld's lava, the fourth-liquid lake, honey in hives.
5. **Removals:** no water over desert sand on the surface (between 400 from each edge); ocean water is never lava.

## 9.2 Settling: the real simulation, at generation time

Twice in the pipeline (after the shrines, and after the micro-places) the generator **runs the game's own liquid
simulation** in a quick mode: first a bottom-up sweep that drops each liquid cell to the lowest place it can reach, then
up to 10 rounds of the full update, each round limited to 5 × the number of moving cells, until nothing moves. Every pass
must also end with no liquid in motion (the runner checks). So the saved world is already at rest: no flood on load.
Waterfalls are made on purpose afterwards: a solid tile with liquid on one side and air on the other becomes a half
block so the liquid spills (a waterfall that runs forever).

---------------------------------------------------------------------------------------------------------------------

# 10. Trees, plants and herbs

## 10.1 Trees

- **Look zones:** the plan splits the width into 2 / 3 / 4 zones; each zone grows one of 6 tree looks (no two zones the
  same; one look is swapped for another 2 times in 3). Biome trees (snow, jungle, evil, holy, mushroom, ash) have their
  own looks.
- **Groves of tall trees:** 0.003 × width groves (12 / 19 / 25), each 50–99 columns wide, where every grass column tries a
  tall tree (20–29 tall).
- **Every surface column** from 20 rows down to the world surface tries a tree (5–16 tall, 2 wide at the base, branches
  1 in 10 per side, roots); the try fails on its own if there is no room or a neighbour is too close; after each column
  1 in 3 skip one, 1 in 4 skip another. On grass, 1 in 20 is a vanity tree (two flowering kinds). Palms on the outer 380
  columns of beach sand with a chance per column of 0.10–0.44 (rolled per side per world).
- **Living trees** (a hollow giant): count 0–2 × size (if 0, 1 in 2 becomes 1), on surface dirt, 200 out of the middle,
  no dungeon bricks or temple blocks within 50, not by a mountain cave; when one grows, 0–3 more grow on **each side**,
  13–30 apart: groves. Each: a trunk 4–7 wide with roots, a leafy crown, a hollow passage down through the trunk into the
  ground to a root room with a chest (living wood), and branches.
- **Underground:** giant mushrooms on mushroom grass; underground jungle trees; gem trees and stalactites in the caverns.

## 10.2 Herbs: a cap on neighbours, a kind by the ground

1.7 × width tries (7,140 / 10,880 / 14,280). Each try: a random column; a start depth (39 in 40: from the world surface
down, 1 in 10 of those from the top; 1 in 40: the deep half of the caverns); fall to the first solid; skip if the tile
above is not empty or wet; **skip if 5 or more herbs already stand within ±15 × size**; else plant **the herb its ground
calls for**: grass → herb 1; jungle grass → herb 2; dirt or mud (underground) → herb 3; evil grasses and stones → herb
4; sand (not on the beaches) → herb 5; ash → herb 6; snow and ice → herb 7. Herbs grow, bloom and re-seed at play time.

## 10.3 Everything else that grows

| Plant | How | Count |
|---|---|---|
| grass and weeds | every exposed dirt (spread), then a plant on 1 in N grass tops | — |
| flowers | patches 30–60 wide | 0.004 × width (16 / 25 / 33) |
| sunflowers | patches 14–34 wide on grass | 0.002 × width |
| mushrooms (surface) | patches | 0.002 × width (8 / 12 / 16) |
| vines | hanging from the undersides of grass, random length | every column scanned |
| dye plants | one try per column of width, anywhere | width |
| cattails, lily pads | 1 in 5 water-surface cells: 1 in 2 a lily pad, else a cattail grown 0–13 times | — |
| cactus, palms, coral | desert sand, beaches, sea floor; oases get their own ring | — |
| long moss | on moss of the world's colours | — |
| pumpkins, evil plants | on their grasses | — |

At play time a random tile tick keeps all of this going: grass spreads, trees grow from saplings, herbs grow and bloom,
vines lengthen, the evil spreads.

---------------------------------------------------------------------------------------------------------------------

# 11. How difficulty and loot scale

## 11.1 Within a world: depth and progress

- **Depth is the difficulty dial.** The layers (7) change creature tables, chest kinds and loot bands (8.7), ore tiers
  (5.1), and the danger of the ground itself (traps, lava, the underworld). Distance from spawn matters only because the
  middle is kept safe.
- **Progress changes the world.** Beating the underworld's boss turns the world into its second half: the holy and evil
  stripes (6.9), stronger creatures everywhere, and late ores that appear only when altars are broken, each round smaller
  (5.3). Locked prize chests open with late keys (8.7). Prizes are **gated by what you have beaten, not where you are**.

## 11.2 Item modifiers (the procedural part of gear)

A rolled modifier is a **fixed bundle of multipliers** (damage, use speed, size, knockback, projectile speed, mana cost,
critical chance) from a list per item class (melee, ranged, magic, summoning, accessories), not a value in a range.
- Natural roll: 1 in 4 none; else one of the class's list; a few marked "reduced natural chance" are rejected 2 times in 3
  (so they are rarer).
- **One number rates it:** the "goodness" product of the bundle. Rarity tier +2 if goodness ≥ 1.20, +1 if ≥ 1.05, −1 if
  ≤ 0.95, −2 if ≤ 0.80; **price × goodness²**. So a modifier moves an item's rarity and value consistently.
- At generation the roll uses the pass stream (by seed); at play time the live random.

## 11.3 Between worlds: the mode as one number through curves

A world's mode is one number: 0.5, 1, 2, 3, 4 (an easy mode, then three steps up, and a top step reachable only by a
special world); the easy mode allows a slider. Every scaling is **a piecewise-linear curve** sampled at that
number:

| Curve | 0.5 | 1 | 2 | 3 | 4 |
|---|---|---|---|---|---|
| creature health | 0.5 | 1 | 2 | 3 | 4 |
| creature damage | 0.5 | 1 | 2 | 3 | 5.33 |
| enemy projectile damage | 0.5 | 1 | 2 | 3 | 3 |
| knockback dealt to enemies | 1 | 1 | 0.9 | 0.8 | 0.8 |
| money dropped | 1 | 1 | 2.5 | 2.5 | 3.5 |
| debuff time on the player | 1 | 1 | 2 | 2.5 | 2.5 |
| townsfolk damage | 2 | 1 | 1.5 | 1.75 | 2 |

The harder modes also switch on extra drops (a boss bag per player) and extra behaviours by flag. The generator itself
is almost blind to the mode: the world's layout is the same at every difficulty.

---------------------------------------------------------------------------------------------------------------------

# 12. Determinism, and what is saved

## 12.1 From text to seed

The seed field holds `size.mode.evil.flagbits.text` (so a copied seed recreates the same settings). The text, if a
number, is the seed; otherwise a 32-bit checksum of the text. Named tokens before the text switch special worlds on.

## 12.2 The passes' randomness

- The generator is a classic subtractive generator (55-word state), seeded by the world seed.
- **Each pass restarts it from the world seed.** Pass B's numbers do not depend on how many numbers pass A drew, so
  editing one pass leaves the others' rolls as they were (their *tiles* still depend on A's output). The cost: every pass
  starts with the same sequence, so two passes that make the same kind of first roll get the same value (their first
  "random column" is the same column). Our salted purposes avoid that.
- **Sub-seeds** for built pieces (dungeon rooms and halls, entrance hall legs): `seed = stream.next()`, its own stream.
- **Stateless hashes** for per-tile texture (the desert hive).
- **World-size scaling** happens on the configuration ranges before the roll, so a medium world is not just a bigger
  small world: counts and lengths are re-rolled in their scaled range.
- **Time and the live random** are used only after generation (hard mode, altar ores, spreading, modifiers on new drops),
  so those are not reproducible from the seed; they are saved as the tiles they change.

## 12.3 The manifest: checking that the same seed still makes the same world

For each pass the runner records `{name, duration, the next random number after the pass}` (the number tells how many
draws the pass made) and, when debugging, **a hash of every tile** (per column, then folded). These go into a manifest
saved in the world file with the generator's version. Regenerating a world compares pass by pass: the first pass whose
result differs **names itself** ("X's output changed since last generation"), the controller pauses, and the previous
output can be loaded from a per-pass snapshot for a side-by-side diff. A pass can be re-run alone from the snapshot
before it. That is how a hundred-pass generator stays repeatable while being edited.

## 12.4 What is saved

The world file holds, in order: a format header; **the world header** (name, seed text, generator version, ids, size,
mode, special-world flags, creation time, the plan's picks: tree-look zones and styles, cave-backdrop zones and styles,
the backgrounds, the moon, spawn point, world surface and rock layer, the dungeon's position, the evil kind, every
progress flag (bosses beaten, events won, townsfolk rescued), altar count, the ore twins of all seven tiers, clock,
weather, events in progress); **every tile** (run-length packed: block, wall, liquid, paint, slopes, wires); every
chest's contents; signs; townsfolk; block entities; pressure plates; housing; the bestiary; the easy-mode settings; the
generation manifest. **Nothing is regenerated on load.** The seed is kept only to show and copy it and to regenerate on
purpose.

---------------------------------------------------------------------------------------------------------------------

# 13. What this reference does not cover

- **Galaxy, systems, planets, space places, ships, procedural gear trees, creature part trees:** none. One hand-made world
  kind, hand-made creatures spawned at play time from tables keyed by the layer and the block counts (6.10). The other
  three notes cover these (open-space: everything; side-on sandbox: planets, monster parts, dungeon parts, gun builder;
  voxel space game: planets, creature descriptors, mods).
- **Names:** world names come from word lists (an adjective, a place word); nothing else is named by generation.
- **Colours:** no palettes; variety comes from **picking among hand-drawn looks** per world (tree zones, backdrops,
  moss colours, brick colour, ore twins) — the same "one pick per kind per world" rule our palettes follow.

---------------------------------------------------------------------------------------------------------------------

# 14. What ours needs

DokuQuest streams an endless world in 16 × 256 × 16 chunks on worker threads with no access to neighbours, and saves only
what players change (CLAUDE.md; `docs/superpowers/specs/2026-12-01-procgen-design.md`). The reference makes a finite
world whole and saves every tile. So the lesson is not the passes themselves but **what each pass does, recast as one of
three things a chunk can do**:

- **(A) a pure function of position** (a column's layers, a strata blob, a vein, a cave worm seeded from a nearby cell,
  a scatter point) — computed in any order, on any thread;
- **(B) a region plan** — rolled once per region cell from its seed (`seeds::child(world, cell, Purpose::Places)`), kept in
  memory, never saved, read by every chunk in or near the region: where the big bodies, built places and reservations
  are, which chest gets which bag item;
- **(C) a bounded settle on first generation** — a deterministic finishing step on a newly made chunk with its
  neighbours' pure data (liquids at rest, grass on exposed dirt, decor needing a measured cave), run once and then saved
  like an edit only if it changed something the pure functions don't reproduce.

"Have" below is from `src/common/seeds.h`, `src/common/part_tree.h`, `src/gen/planet_record.h`, `src/gen/terrain_layers.h`,
`src/gen/scatter.h` (branch `procgen-core`), `src/gen/planet_gen.cpp` (caves by 3D noise, tunnels by two noises, ore
veins per chunk, flora by `on`), `src/gen/carvers.h` + `underground.cpp` (worm caves and veins seeded per source chunk
within 8 chunks: already the streaming trick the brush needs), `src/gen/structures.h` (structure plans per region,
`StructureIndex`).

## 14.1 The plan (brief point 1: the world's own record)

**Need.** The reference's "plan" is our planet record, and two of its picks are new to us: **the layer lines as record
fields** (surface band, rock line, water line, dry band, lava line, deep band), and **zoned looks** (a world split into a
few zones along a slow coordinate, each with its own pick of tree look and cave backdrop, no two the same). The ore
**twins** (each tier one of two metals per world) match our "the kind's two groups"; the shuffled **prize bag** is new.

**Have.** `PlanetRecord` (kind, terrain, sea, levels, palettes, resources by depth, a dominant tier, difficulty 0..1),
`Purpose::Record/Biome/Palette/Resources/Climate`.

**Build.** Add `bands` (the depths below the local surface for: rock, water line, lava line, deep) and `zones` (2–4 zone
picks per look kind) to the record, each with its own `Purpose` salt at the end of the record group. For our 256-tall
band with the land near y 150, the reference's proportions give (depth below the surface, as a share of the ~150 blocks
down to bedrock): rock layer 14 % (~21 blocks), water line 52 % (~78), lava line 60 % (~90), deep band from 77 % (~115);
sizes of things scale by the body ratio (~0.7 block a tile), depths by the band ratio, counts per block of ground.

## 14.2 Terrain and strata (brief point 2)

**Need.** (a) **Strata as speckle, not lines:** stone blobs in the dirt, dirt blobs in the stone, clay near the top, sand
patches, mud deep — by band, with counts per area (3.3). (b) The reference's surface walk is a 2D trick; our 2D noise
layers already do landforms better in 3D, but two of its rules transfer: **clamps that end a landform** (a world's land
stays inside a band and a new kind starts when it hits it) and **a safe flat middle round the landing ground** (our `rise`
layer already does this). (c) Oceans with **a tuned drop-off curve** from the shore (3.4) rather than noise alone.

**Have.** `TerrainLayers` (noise, canyons, craters, shapes, arches, blobs, rise), `planet_gen.cpp` surface and rock by
depth, patches.

**Build.** A `strata` layer kind in `terrain_layers.h`: a list of `{block, in: [band], per: blobs per 1000 blocks³,
strength, steps}` laid by the brush (14.3) in mode (A); a `shore` layer: the drop-off table as data.

## 14.3 The brush: one routine for caves, pockets, veins and bodies (brief point 2)

**Need.** The reference's single tapered wandering blob (4.1), driven by tables, lays most of its underground. Ours should
have **one data-driven brush** used by caves, pockets, strata, ore veins and small biome bodies: `{block | air |
air+liquid, strength range, steps range, start window by band, count per volume, speed, level (no vertical drift),
replace set}`, plus the **tunnel digger** (4.3: legs with a re-rolled direction, a size that wanders 0.6–2×, a side
tunnel ending in a chamber; one flooded variant).

**Have.** `carvers.cpp` worm caves seeded per source chunk within 8 chunks (the streaming solution), `underground.cpp`
veins written from the 3 × 3 neighbourhood, `planet_gen.cpp` noise caves and tunnels.

**Build.** Generalise the carver into `gen/brush.h`: each source cell (a chunk, or a 4 × 4-chunk cell for long worms) rolls
its brushes from `seeds::at(seed, cell, ...)` salted with `Purpose::Caves`, `::Ores` or `::Shapes`; a chunk runs every brush whose reach can touch
it and stamps only inside itself (A). The world kind's card lists brush tables like 4.2 and 5.1. Keep the noise caves as
another layer; the reference's look (round blobs, linked by walks) comes from the brush.

## 14.4 Ores by depth and world (brief point 2)

**Need.** The reference's pattern (5.1): **each ore in up to three bands, veins fewer but bigger with depth, each higher
tier starting deeper and rarer, the top two also high up in hills and floating land; ores laid after caves; gems only in
plain stone with a fixed rarity ladder** (10 : 9 : 6 : 5 : 2 : 1). And a choice for the owner: the reference adds the late
tiers **only after a milestone** (5.3); with gear-based progression we can instead gate by **planet difficulty** (late
tiers only on harder worlds, deeper bands) — already what `resources` and `dominantTier` lean toward.

**Have.** `PlanetResource {block, from, to, per, size, tier}`, a dominant tier.

**Build.** Replace `from/to/per/size` with a band list per resource (`[{band, per, strength, steps}]`) read by the brush;
twin pick per tier from the record; a gem ladder entry; tests: vein share per band within the table's ±20 %.

## 14.5 Biomes as bodies (brief point 2)

**Need.** (a) **A biome is a conversion table applied inside a shape** (snow: dirt → snow, stone → ice): so a body can
lie on any terrain. (b) The shape methods: **a column with walking, smoothed edges** that leans one way (snow); **one giant
brush climbing from deep to the surface** (jungle); **a metaball field** of clustered points with thresholds for hollow /
wall / sand / soft rim (desert hive, 6.4) — a beautiful 3D cave system we can make statelessly per chunk once the
region plan has the cluster points; **a stripe with a walking depth and chasms** (evil); **a deep blob with spacing**
(mushroom caves); **a slab grid** for clean sloped caves (marble); **a pressure simulation** (granite) — the one method
that needs a whole area, so it would run inside a region plan on a coarse grid and be read back per chunk. (c) **Placement
with avoidance and relaxation** (6.5). (d) **Recognise biomes by counting blocks** near the player for music, sky,
spawns (6.10): then a player's build or a strip mine changes what's around them, honestly.

**Have.** `planet_gen.cpp`'s ground by warmth and height bands, patches, polar caps; record biome kinds and sub-types.

**Build.** A `bodies` list in the region plan (B): each `{method, conversion table, size ranges, band, avoid, spacing}`;
per chunk, a body answers "inside me?" for a block (A). Start with three: column (snow/ice worlds' glaciers), metaball
hive (desert and alien hive worlds), deep blob (glowing caves). A block-count scene probe for the client (counts per
biome block family in a box round the player) feeding music, sky tint and spawn tables.

## 14.6 The underground layers (brief point 2)

**Need.** Named bands with a purpose each (7): a surface band, a dirt band (soft, shallow caves, first-tier ores, cabins),
a cavern band (big caves, all tiers, gems, built places), a dry band between water and lava, and a deep band (open,
hot, its own ground and ore, the hardest places). Most counts and depths elsewhere refer to **these lines**, not to fixed
heights, so a world's whole underground moves with its land.

**Build.** From 14.1's record bands; every table in 14.2–14.8 names a band instead of a y.

## 14.7 Liquids (brief point 2)

**Need.** (a) **Liquid by line:** carving fills water above the water line, nothing in the dry band, lava below — one rule
that makes the deep dangerous and gives a safe band between. (b) Lakes **only where the ground passes a flatness test**.
(c) Oceans by the shore curve. (d) **Liquids at rest when made**: the reference runs its own simulation at generation; we
can't run a global settle, so: fill only carvings whose reach is enclosed (the brush knows its reach), or settle a new
chunk with its neighbours' pure data in (C); and keep "springs" (on-purpose spills) as decor.

**Have.** Sea level fill, lava under a level in caves, the world's `fluid`.

**Build.** The brush's `air+liquid` mode reading the record's lines; a lake test from the height layers (pure); the choice
between "enclosed only" and "settle on first generation" is **for the owner** (the second matches the reference better
but costs a liquid pass per new chunk).

## 14.8 Structures and loot (brief points 5 and 7)

**Need.**
- **A reservation map** per region: rectangles (boxes) with padding, protected ones, and a whitelist of what a place may
  overwrite (8.1). Our `StructureIndex` plans are the start.
- **The placement patterns** as one helper (8.2): rejection with a budget that counts a failure as done; relaxation that
  widens the window; stratified strips (one per strip of a region); spacing to its own kind; a kept-clear landing ground;
  reserve early, build late.
- **Fit to the space:** a small place measures the hollow it is in (down to the floor, out to the walls, up to the
  ceiling) — for us by **probing the pure density and brush functions** (A) without generating neighbours.
- **Style from the neighbours:** count the blocks in a margin, weighted, and take the biggest score's set (8.6) — the
  rule our design step 8 needs for "material slots filled from the planet".
- **Built places by crawler + feature passes** (8.4): a walker that digs halls and, after a delay, rooms, each piece with
  its own sub-seed; then doors, ledges, chests (one per room), lights, traps, furniture, banners as passes over the
  finished rooms. A zig-zag room chain for temples (8.5). Built rooms are blocks (villages and built places are blocks);
  the fittings (doors, lights, furniture, chests) would be our low-poly props — **for the owner to confirm** for
  underground ruins and cabins.
- **Chest kind by place, loot by band** (8.7): a loot table format `{main: [list], lines: [{chance, item, stack: [a, b]}],
  tierBars: {band: [t, t+1], stack}}`; **guaranteed-once then rarer** and **a shuffled bag** — which in a streamed world
  must be **per region**, not per world (the region plan shuffles its bag; its chests take items in plan order), since we
  never know every chest; **prize chests locked by progress**; a later pass that turns a few chests into trapped ones.
- **Small places as code + a count range + a scaling mode + a chance** in data (8.8).

**Have.** `structures.h` plans per region and many hand-written structures; `Purpose::Places/Settlement/Structure/Loot`;
the design's step 8 (small places as templates, settlements grown) and step 9 (loot tables).

**Build.** (1) `gen/place_rules.h`: the placement patterns and a region reservation map. (2) The probe API (is this block
open? what block?) over the pure layers. (3) Loot table JSON + region bags + chest kind by place; a chest's contents rolled
from `seeds::at(seed, pos, Loot)` when it is first opened, then saved like any edit. (4) Cabins fitted to hollows with
styles by count. (5) The crawler and the zig-zag chain for big built places.

## 14.9 Trees, plants and herbs (brief point 3)

**Need.** (a) **Look zones**: a world's flora looks change across a few zones, no two alike (10.1); (b) **groves** where a
tall kind fills every spot, inside a wide normal cover; (c) **a cap on neighbours** (≤ 4 of a kind within a radius) for
herbs and rare plants — in stateless terms, at most one per grid cell of that radius, which `scatter.h`'s grid style can
give; (d) **the kind chosen by the ground** (a table from ground block to plant), so one list feeds every biome; (e) **cave
decor chosen by a measured cave** (spider caves for 500–3500 open blocks, gem caves for 50–300) — needs a bounded flood
fill, so it belongs in (C); (f) **giant hollow trees with a passage to a root room**, in groves of 1 + 0–3 per side, as
a place (low-poly trunk shell over a block interior?) — **for the owner** given the low-poly rule.

**Have.** `scatter.h` (everywhere, patches with type noise, grid clusters; slope, height and ground limits), the design's
step 6 (flora kits on part trees).

**Build.** Add to `ScatterEntry`: `zones` (which zone picks it belongs to), `cap: {n, radius}`, and `byGround: {block:
variant}`; a grove style (patches with coverage 1 inside, scaled height); cave-decor rules in the settle step.

## 14.10 Difficulty and loot scaling (brief point 7)

**Need.** (a) **One number through data curves**: the world's difficulty (our 0..1 toward the galaxy's core, plus the
depth band) sampled through piecewise-linear curves for creature health, damage, money, debuff time, loot tier — one file
of curves, no scattered multipliers; (b) **depth bands set loot tiers** (bars of tier t / t+1 by band); (c) **modifier
bundles rated by one "goodness" number** that also sets the item's rarity step and price (× goodness²); 1 in 4 none;
rarer ones rejected 2 in 3 — this fits our `template#seed` upgrades: a template's stat bundle and its goodness, rolled
by seed. (d) Progress-gated prizes (locked chests, late keys) match gear-based progression.

**Have.** `PlanetRecord.difficulty`, `tier`; the design's step 9 (upgrades by seed, loot tables).

**Build.** `data/space/difficulty_curves.json` + a sampler in `planet_record`; goodness, rarity and price rules in the
upgrade roller.

## 14.11 Determinism and saving (brief point 8)

**Need.** (a) Keep our salted purposes (better than restarting one stream per pass: no correlated first draws); add a
purpose per new layer at the end of its group. (b) **Sub-seeds for built pieces** (`stream.next()` per room or hall),
already the part-tree rule. (c) **A generation manifest test**: for a fixed list of seeds and chunk coordinates, hash
the output **after each layer** (land, strata, brushes, ores, bodies, liquids, places, scatter) and keep the hashes in a
checked-in file; a change that moves generation fails the test **naming the first layer that changed** — the reference's
best tooling idea and cheap for us. (d) Save only edits; anything a whole-world pass would have decided must be
recomputable from the region plan; anything decided at play time (an event, a spread, a milestone's new ore) is either
stored as edits or derived from the seed plus a saved counter.

**Have.** `seeds.h` (salts, streams, stateless `at`), `part_tree.h` ids, saves of edited chunks only.

**Build.** `test_procgen manifest` with `tests/data/procgen_manifest.json`.

## 14.12 The order to build it in

Each step is small, tested (determinism, the table's numbers within tolerance, no unvisited place stored) and shown on a
contact sheet in the owner's settings.

| # | Step | Where | Depends on |
|---|---|---|---|
| 1 | Record bands and zones | `planet_record.h`, `planet_kinds.json` | — |
| 2 | The brush (+ tunnel digger), streamed by source cells | `gen/brush.h` from `carvers.cpp` | 1 |
| 3 | Strata and the ore band tables (+ gem ladder) | `terrain_layers.h`, `planet_gen.cpp` | 2 |
| 4 | Caves from brush tables; liquid by line; enclosed-or-settle (owner's choice) | `planet_gen.cpp` | 2, 1 |
| 5 | Generation manifest test | `test_procgen` | 2–4 |
| 6 | Region plans: reservations, placement patterns, probes | `gen/place_rules.h` | 1 |
| 7 | Biome bodies: column, metaball hive, deep blob; conversion tables | region plan + `terrain_layers.h` | 6 |
| 8 | Chests by place, loot tables, region bags; cabins fitted and styled by count | `gen/`, `data/loot/` | 6 |
| 9 | Flora: zones, neighbour caps, kind by ground, groves; cave decor in the settle step | `scatter.h` | 1, 4 |
| 10 | Built places: crawler with feature passes, zig-zag chain | `gen/` | 6, 8 |
| 11 | Difficulty curves; modifier goodness/rarity/price | `planet_record`, upgrades | design step 9 |
| 12 | Scene probe: biome by block counts for music, sky and spawns | client | 7 |

Decisions for the owner, noted rather than guessed: liquids **enclosed-only or settled on first generation** (14.7); late
ore tiers **by planet difficulty or by a milestone** (14.4); underground ruins' and cabins' **block rooms with low-poly
fittings** (14.8); **giant hollow trees** as a place and how low-poly they are (14.9).
