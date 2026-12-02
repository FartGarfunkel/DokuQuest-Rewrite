# Generating everything from a seed: how the open-space reference does it, and what ours needs

Research notes asked for on 2026-12-01. The owner wants to know how **the open-space reference** (the 3D game of seamless
planets, a ship you fly from the ground to other stars, a suit and a hand tool you upgrade) makes everything on the fly:
terrain, plants, creatures, buildings, ships, upgrades, names and colours, so that DokuQuest can build its own low-poly
versions for every system. Another helper covers the voxel space game and the side-on sandbox.

These notes go **deeper on the mechanisms** than the earlier notes, which they do not repeat:
- `docs/research/OPEN_SPACE_NOTES.md`: star colours and the system roll (1.2), sky and colour sets (1.3–1.5), asteroid
  fields (1.7), space places (1.8), materials, tech slots, module stat ranges and classes (3.2–3.7), biome weights by star
  colour (5.1), weather and hazards (5.2), creature body plans and numbers (5.5), planet places (5.6).
- `docs/research/SHIPS_AND_STATIONS_NOTES.md` 1.1–1.4: the small-ship descriptors and the modular builder.
- `docs/research/CREATURES_AND_BOSSES_NOTES.md` 5.1: our alien kit (body plans, slots, size classes, palettes).

Nothing was copied: no code, data, text or art. Numbers are the reference's, read from its converted data tables; the
pictures were rendered from its part files only for study, in the session scratchpad, never in the repo. Every name
proposed is a working name.

**Units.** The reference measures in metres; **1 m = 1 DokuQuest block** for anything on the ground.

### What was read

| Source in the study copy | Used for |
|---|---|
| The terrain generator settings (31 terrain kinds, each a Min and a Max set of about 400 numbers) and the terrain globals | part 2 |
| The biome files (16 biome kinds, about 120 sub-type files), their object lists, the placement-style list, the biome file table with its weights and optional lists | parts 1, 3 |
| Colour palettes (base and per biome), tile-type sets, terrain texture sets, water colours | parts 2, 3, 8 |
| The creature generation tables: per-biome archetypes, the archetype table, 37 role tables (ground, air, cave, water), the creature data table (86 entries), the creature globals | part 4 |
| **Part descriptors** (about 1,240 under the planet models): parsed into slot trees and **rendered through the descriptor**, one seeded pick per slot; creature entity files (pose sliders), creature texture recipes, diet filters | parts 3, 4 |
| The building table (63 building kinds × 9 peoples), cluster layouts, the grammar-built building rules, the tile-collapse building sets | part 5 |
| Ship and hand-tool descriptors, the inventory table (class odds), the solar-generation globals | part 6 |
| The procedural technology table (254 templates), the reward table (5,581 entries), the procedural product table (28 kinds) | part 7 |
| The default and test saves (what is stored), the debug options (the list of everything a planet rolls), name word lists | parts 1, 8 |

Program code is not readable (no symbols); where a rule lives only in code it is marked **(in code)**.

### The contact sheets (scratchpad only)

All in `/tmp/claude-1000/-home-matt/690a6a81-201c-46e0-9360-6c2d74bb8dc1/scratchpad/procgen/open_space/`:

| Sheet | What it shows |
|---|---|
| `creatures_ground_a.png`, `creatures_ground_b.png`, `creatures_air_water.png` | 26 creature rigs, 6 seeds each, side view, every part coloured by the slot it came from, with the rig's number of combinations |
| `tree_creature_cat.png`, `_cow`, `_triceratops`, `_arthropod`, `_fish` | **part trees**: one row per slot, one column per variant, the varied part in orange on a grey body |
| `flora_trees.png`, `flora_plants.png`, `flora_rocks.png`, `flora_interactive.png` | 46 plant, tree, rock and gatherable-plant descriptors, 6 seeds each |
| `tree_plant_largeplant.png`, `tree_plant_largetree.png`, `tree_plant_hqtree.png`, `tree_rock_large.png`, `tree_rock_medium.png`, `tree_rock_procshape.png` | part trees of plants and rocks |
| `gear_tools_ships.png`, `tree_gear_handtool.png` | the hand tool and five small-ship classes by seed; the hand tool's part tree |
| `part_trees.txt`, `voxtable.txt`, `creaturedata.txt` | the slot trees as text, the ten terrain kinds' layer table, the creature table |

The study tools that made them sit beside them in `tools/` (a descriptor parser, a seeded picker, a renderer).

---------------------------------------------------------------------------------------------------------------------

## Contents

0. The idea underneath
1. Galaxy, systems, planets and moons, space places
2. Planet terrain
3. Flora: plants, trees, grass, rocks and decor
4. Fauna
5. Structures
6. Ships, hand tools and gear rolls
7. Upgrades, loot and generated items
8. Names, colours, determinism, and what is stored
9. What ours needs (1–8), and the order to build it

---------------------------------------------------------------------------------------------------------------------

# 0. The idea underneath

Everything in the reference is made by the same four moves, at every level from the galaxy down to a creature's ear:

1. **An address is a seed.** A place is named by numbers (which galaxy, which cell of the galaxy, which system in the
   cell, which planet), and every number that place needs is derived from that address. Nothing about an unvisited place
   is stored, ever.
2. **Data gives ranges, the seed picks inside them.** Almost every table holds a **Min** and a **Max** (or a weighted
   list), and the seed picks a value between or an entry from. The designers tune ranges and weights; the seed does the
   rest. A planet's terrain is "about 400 numbers, each between this and that".
3. **Things are built from part trees.** A model is a tree of **slots**; each slot lists **variants**; a variant may open
   **child slots** of its own. One seeded pick per slot gives one object. The main creature rigs have thousands to
   hundreds of thousands of combinations; the hand tool 78 million.
4. **Things are scattered by rules, not placed.** A planet gets a stack of object lists; each entry says how dense, in
   what kind of patch, on what slope, at what height, how big, how far it is drawn. Positions come from hashing the
   region's cell; nothing is placed by hand.

Variety then multiplies: a planet's palette picks recolour every part, the part tree reshapes it, pose sliders stretch
it, and scale ranges size it. Only **what the player changed** is saved.

---------------------------------------------------------------------------------------------------------------------

# 1. Galaxy, systems, planets and moons, space places

## 1.1 The address

A place's address is five numbers: **which galaxy** (a counter that goes up each time the player reaches a centre),
the galaxy **cell** as three whole numbers (x, y, z; the galaxy is a flat-ish block of cells), the **system's index** in
its cell, and the **planet's index** in its system. The save keeps the player's address and the previous one; bases,
terrain edits and portals are filed under an address. Every seed below is derived from it **(in code)**.

What the galaxy map shows hints at how systems are spread through a cell: stars appear where a turbulent noise field
(scale 0.15, lacunarity 1.25, gain 0.9) passes a threshold (0.68 for a star, 0.55 for the coloured clouds), 15% of the
map's regions curl into spiral arms, and 20% of suns are "rare". The real system list per cell is made in code.

## 1.2 What a system rolls

| Roll | How (numbers in OPEN_SPACE_NOTES 1.2 unless new) |
|---|---|
| Star colour | five colours, weighted (yellow common) |
| Suns | 1, 2 (20%) or 3 (5%) |
| Planet count and sizes | **(in code)**: up to 16 bodies kept; map sizes giant / large / medium / small / moon |
| An extra rich ("prime") planet | 33% |
| Planet placement | each next planet 60–80° further round the system and −30 to +30° up or down |
| Rings | 30% of planets |
| Settled, abandoned or empty | per star colour; **one people per system** ("single people per system" is a switch) |
| Pirate system | 5–50% by star colour |
| Rare asteroids | 1–50% by star colour; two further odds (0.2 and 0.9) set how thick they are |
| Wealth, conflict, economy | (in code) used by ship class odds (part 6) and trade |
| Space places | each kind rolls **how many**: none 0%, one 65%, two 30%, three 5%; 30–65 scattered markers within 40,000 of each planet (5% big ships, 20% pirates) |
| Traffic | eight weight tables of civilian ship classes (hauler / fighter / explorer / shuttle at 50 or 100 each, the ornate class at 1; the first three each favour one class), indexed by a system property the data does not name; four spawn-rate multipliers ×0.5, ×2, ×5, ×2 |

## 1.3 What a planet rolls (the full list)

The reference's debug switches name every planet-level roll, because each can be forced for testing. Read together
with the biome and terrain tables, a planet is this record:

| # | Roll | Choices and odds |
|---|---|---|
| 1 | Biome kind | 16 kinds, weighted by star colour (OPEN_SPACE 5.1); a first planet only from 4 hostile kinds |
| 2 | **Biome sub-type** (which biome file) | 2 to 15 per kind, weighted, with **separate weights in the rare purple systems** (table below) |
| 3 | **Terrain kind** | one of **10 terrain kinds**, each also in a "prime" and a "purple" version (part 2) |
| 4 | Sea level class | none, standard (120), high (450), whole water world (1,500); moons 10, giants 35 |
| 5 | Has water at all | 90% of a biome's worlds ("water active frequency" 0.9), high water 50% of those (purple: at most 20%) |
| 6 | Flora level | dead / low / mid / full: chooses **one of four object lists** for the biome (part 3) |
| 7 | Creature level | dead / low / mid / full: a density multiplier 0 / 0.4 / 0.7 / 1.2 (part 4) |
| 8 | Weather kind | weighted per biome **per star colour** (a lush world under a yellow star: humid only; under a green star humid with 0.3 swamp) |
| 9 | Storm frequency, extreme weather | (OPEN_SPACE 5.2) |
| 10 | Sky colour set, water colour (19 sets), grass colour | one index each into their palettes |
| 11 | **One index into each of about 60 palettes** | part 8 |
| 12 | Screen colour filter | default 1.6, faded 0.15, vivid 0.15, stormy 0.1, nine odd ones 0.01 each |
| 13 | Building people | the system's people; others 30% of the time, a rare fourth people 3% |
| 14 | Guardian level, corrupted guardians, scrap world, relic world | flags that switch optional object lists and buildings |
| 15 | Clouds | coverage 0.1–0.6, rate of change 0.05–1.25, cloudiness tendency 0.4 |
| 16 | Life on the ground: archetypes per domain | part 4 |
| 17 | Mining substances | three per biome by category and rarity; one star metal per star colour, a richer one on extreme worlds |

**Biome sub-types and their weights** (normal / purple-system weight), our descriptions:

| Biome | Sub-types (weight) |
|---|---|
| Lush | standard (1 / 0.5), high-detail (1 / 1), two mushroom variants (0.35 each), rocky (0.4), rocky-odd (0.2), giant tentacles (0.2), bubbles (0.15 / 0.25), infested (0.15 / 0.05), giant plants (0.2), swamp (0.8 / 0.05), **jungle "world" (1.33 / 2)**, flowers (0.35 / 0.7), rock gardens (0.25 / 0.8), ruins (0.1 / 0.7) |
| Toxic | standard (1 / 0.5), spores, eggs (0.35 each), rocky (0.25), tentacles (0.15 / 0.5), infested (0.15), giant props (0.2), noxious world (1.33 / 2), ruins (0.05 / 0.8), ocean (0 / 1.1), remix (0 / 1.33), islands (0 / 0.3) |
| Hot | standard, shield trees (0.3), coral (0.3), giant props (0.3), infested (0.12), lava (0.5 / 0), burnt world (1.33 / 2), ruins, ocean (0 / 1), remix (0 / 1.33) |
| Radioactive | standard, glowing (0.4 / 1), spike crystals (0.7), infested, giant rocks (0.2), irradiated world (1.33 / 1), ruins, remix, islands |
| Frozen | standard, high-detail (1), pillars (0.4), rocky (0.5), rocky-odd (0.2), giant rocks, infested, subzero world (1.33 / 2), ruins, remix, islands |
| Barren | standard, high-detail, hives (0.5), rocky (0.65), rocky-odd, coral (0.35), infested, giant rocks, desolate world (1.33 / 2), peacock gardens (0.3 / 0.8), ruins, ocean |
| Dead | standard (1), frozen (0.6), frozen-odd (0.2), giant rocks (0.2) |
| Odd (exotic) | 11 equal shapes: beams, hexagons, fractal cubes, bubbles, shards, contours, shells, bone spires, wire cells, hydro gardens, structures |
| Three colour-special biomes | 6 equal "huge" sub-types each: giant plants, giant lush, huge rings, huge rocks, huge hot spires, huge toxic |
| Water world | six equal: rocky, coral, crystals, frozen-dead, hot, frozen world |

The lesson: a planet is **a biome kind, then a sub-type file**; the sub-type file names its own object lists, palettes
and tile set, so "the same biome" can look very different. Rare sub-types appear far more in the rare system colour.

## 1.4 Space places

Space places (OPEN_SPACE 1.8) are a table of kinds, each with: where it spawns (not far from the player's arrival,
relative to the player, at a planet, in orbit round the sun), the spawn-count weights above, whether it may appear in
empty or abandoned systems, a speed limit near it, and whether it stays hidden until revealed (by a scan or a map item).
Asteroids are noise fields (OPEN_SPACE 1.7), generated in place with a per-frame budget of 5,000–10,000 rocks.

---------------------------------------------------------------------------------------------------------------------

# 2. Planet terrain

## 2.1 What it is made of

The ground is a **3D density field** (voxels), not a heightmap: arches, overhangs, floating islands and caves are all the
same field. It is generated in **regions** (cubes of the planet) and turned into triangles there ("polygonised"), with
four region classes by distance: near, mid, far and very far. The generator is given a **budget of 8 region
generations, 8 polygonise passes and 8 post passes** (per frame, by the look of it). How many regions out each detail level reaches, by
quality setting: 3 / 7 / 13 / 9 / 7 / 10 on low, 5 / 10 / 16 / 12 / 10 / 10 from medium up (in regions). Imposters (flat
pictures from 8 directions) stand in for far plants. The very far planet seen from space is a separate sphere (its
texture scale 2,048); the planet "flips" from far to near drawing at 2,000 m.

Every solid voxel carries a **voxel type**: base, rock, mountain, cave, three "substance" (resource) types, and random
rock. The voxel type decides the ground material (2.6) and what resource it gives; a coarser **tile type** (base,
mountain, cave, under water) decides which object lists grow there (3.1).

Maximum height above sea: 500 m. Terrain fades in over 2 s, creatures 1.5 s, plants 0.6–2.25 s.

## 2.2 The layered recipe

A terrain kind is a stack of **eight noise layers**, **two grid layers** of scattered shapes, **six features**, and
**two cave layers**, plus **seven resource grid layers**. Each element can be switched off, and each has a voxel type.

**Noise layers** (each is a fractal noise with its own controls):

| Field | What it does (from the name and range) |
|---|---|
| Height | how high the layer lifts the ground (m) |
| Width | its wavelength (m): how far apart its hills are |
| Octaves | 1–12 |
| Lacunarity / gain | 2 / 0.5 throughout |
| Region ratio / region scale | the layer is **only active in patches**: ratio is how much of the planet the patches cover, scale their size; so mountains come in ranges, not everywhere |
| Sharp-to-round, amplify, perturb | ridged ↔ rounded, exaggerate, domain-warp |
| Ridge, slope, altitude erosion | fake erosion: carve ridges, smooth slopes, flatten tops (0–1) |
| Remap from / to | stretch the noise's useful band (e.g. 0.1–0.9 to 0–1) |
| Plateau strata, sharpness, region | terraces: number of steps, how hard, in patches of 100 m |
| Water fade, offset, seed offset, tile blend | blend under water; which ground the layer starts from; its own seed; how wide its material blends (16–32 m) |

The eight layers by role: **base** (the ground's swell), **hill**, **mountain** (writes the mountain voxel type),
**rock** (small knobbly detail, writes rock), **underwater** (the sea floor), **elevation** (the continents' height, the
biggest), **continent** (100 km wide: land and sea), **texture** (usually off).

**Grid layers** scatter whole shapes on a jittered grid: spheres, hemispheres, cones, cubes and "superformula" shapes
(a single formula with four numbers that makes stars, flowers and lumps), each with a min and max width and height, a
height offset, a turbulence noise to roughen it, random yaw, pitch and roll, and an "add or subtract" switch. This is
how pillars, mesas, cones, boulder fields and hollow craters are made.

**Features** are tube or blob shapes laid by noise: **rivers** (tubes, cut as trenches), **craters**, **arches** and
**small arches** (tubes bent over the ground), **blobs** and **small blobs** (floating or buried lumps), and a
**substance** blob layer (resource deposits). Each has width, height, octaves, region size, a height variance (amplitude
and frequency) and a height offset.

**Caves**: a **mouth** layer (blobs 15 wide, 50 tall, every 50 m, smoothed 10 m) and a **tunnel** layer (tubes 25 wide,
12.5 tall, cells of 125 m, wandering ±64 m in height over 500 m), cut from the field. A cave never comes closer than
**6 m** under the surface, its roof is smoothed over 6 m, and under sea level no deeper than 8 m below it.

## 2.3 The ten terrain kinds (normal versions)

Measured from the settings (H = height m, W = width m, oct = octaves; "patches" = region ratio):

| Terrain kind | Base | Hills | Mountains | Elevation | Grid shapes | Features | Sea |
|---|---|---|---|---|---|---|---|
| **Floating islands** | H 32 W 600 | H 64 W 500 | H 128 W 350, ridged, 20% patches | H 400 W 1,600 | rock spheres 30–40 | **blobs 75 × 100 floating 110 up**, every 1,000 m | 30–120 |
| **Canyons** | H 32 W 500, ridged | H 64 W 500, 7 oct | H 128 W 500, **2 terrace steps** | H 400 W 1,600, **5 terrace steps** | — | — | none |
| **Mountain ravines** | H 32 W 500, 7 oct, ridged | H 64 W 350 | H 128 W 500, slope-eroded, 20% patches | H 400 W 2,000, 6 oct | rock spheres 15 | — | 30–120 |
| **Huge arches** | H 32 W 500 | H 64 W 350 | (off) | H 400 W 2,500 | rock spheres 15 | **arches 96 × 48 every 1,200–1,400 m**, blobs 75 × 50 | 30–120 |
| **Odd shapes** | H 32 W 800 | H 8 W 100 | (off) | H 400 W 2,500 | **superformula shapes 256 m** (two kinds) | blobs 256 × 256 | none |
| **Craters** | H 16 W 500 | H 64 W 350 | (off) | H 400 W 2,000, slope- and altitude-eroded | **mountain spheres 256 m sunk 205; hollow spheres 256 m subtracted** | crater blobs 50 × 100 subtracted, every 800 m | none |
| **Caverns** | **H 128 W 1,200** | H 64 W 350 | H 128 W 500, 10 oct | H 300 W 4,000, 2 oct | rock spheres 15 | **rivers as tubes 100 × 40, subtracted, every 2,000 m** | none |
| **Alpine** | H 32 W 800, rounded | H 64 W 350 | **H 128 W 1,000, 90% patches**, ridged, altitude-eroded | H 400 W 2,500 | — | — | none |
| **Flat pads** | H 32–96 W 800 | H 8 W 100 | H 128 W 350 | H 400 W 2,500–3,500, 2 oct | **cubes 128 m** | — | none |
| **Desert** | H 32 W 500, rounded, altitude-eroded | H 64 W 500 | H 128 W 350 | **H 400 W 8,000** | hemispheres and **cones 64–96 wide, 128 tall** | **rivers 128 × 64 cut as trenches every 4,000 m**, rock blobs 24 × 256 | none |

Shared by all: the rock layer (H 8–10 W 50), the underwater layer (H 100 W 250, 7 oct, terraced), the continent layer
(H 200 W 100,000), the cave layers, a substance blob layer (10 × 50 every 300 m), and seven **resource grid layers**
(buried spheres 10–30 m wide, 10 tall, 8 m under the surface, region ratio 0.001–0.002, each writing one of the three
substance voxel types).

**The "rich" versions** keep every number but raise the **elevation layer from 400 to 1,600 m**: four times taller land.
**The rare-system versions** turn most fixed numbers into wide ranges (alpine: base height 16–108, width 256–512,
octaves 3–8; elevation width 8,192–16,384 with 3–12 octaves; caves twice as big), so worlds there are wilder.

**Min/Max.** Each terrain kind is stored twice, a Min and a Max; a planet picks each number between them with its seed.
For the normal kinds the two are mostly equal (only the sea level, 30–120, and a few widths vary): **the variety comes
from which kind, which biome scaling, and the noise seed, not from wide ranges**.

**Biome scaling.** A biome file has a 0–1 multiplier for every layer, grid, feature and cave (all 1 in the lush file), so
a biome can flatten mountains or remove caves without a new terrain kind. It also sets the water chance (0.9, high water
0.5) and how often rock (25%) and resource tiles (25%) show.

## 2.4 Water

Sea levels by class: moon 10, gas giant 35, standard 120, high 450, water world 1,500 (above the planet's base radius).
High water sits at 150–200 m (with ratios of 0.3–0.5 and 0.7 whose exact meaning is in code). In the rare-colour systems
high water comes at most 20% of the time. Under water: a murk that thickens from 1 to 8 m depth, **deep water from 200 m (creatures ×1 to ×6.5 by 800 m, part
4)** and its own object lists.

## 2.5 Building on the ground

Generated buildings **flatten the terrain round them** (smoothing radius 150 m, height 200 m) by a flatten option per
building kind, so a building sits on a level pad that blends back into the land.

## 2.6 Ground materials

Each biome file names a **terrain texture set** (one atlas of tiles with a normal map, each tile with brightness,
contrast and specular) and a **tile-type set**: twelve colour slots, each read from a planet palette and column (rock
dark, grass, rock light, alternative grass, rock saturated ×3, rock dark alternative, cave ×2, sand ×2). The voxel type
and depth choose the tile; tiles blend at three noise scales (0.001, 0.01, 0.6) with a height blend of 0.5. So **the same
tile atlas looks different on every planet**, because the colours come from the palette picks (part 8).

## 2.7 Resources in the ground and hot spots

- **Buried deposits** come from the resource grid layers and the substance blobs above: they are part of the density
  field (a resource is a voxel type), so mining is digging.
- **Hot spots** (places to build an extractor) sit on a grid of "poles" every **900 m**, 1.9–3.8 per pole, each 190–250 m
  across. A hot spot rolls a class **C / B / A / S with weights 10 / 6 / 2 / 1** (power) or **6 / 4 / 2 / 1** (minerals,
  gases), yielding ×1, ×1.5, ×2, ×2.5 (minerals) or 150 / 220 / 250 / 300 (power).

## 2.8 Edits: the only thing stored

Terrain edits are kept in **256 edit buffers**, each tied to one planet address and an anchor point, with a size, an age
and a "protected" flag (near a base), holding **up to 30,000 edits in all**, each packed as a position and a small data
word. Old unprotected buffers are forgotten first, so a far-off hole eventually heals; a base's ground never does.
Resource deposits a player has drained are stored as a list. Everything else is regenerated.

Edit sizes: add 0.8 to 3.6 m (eight steps of 0.4), dig 0.8 / 1.6 / 3.2, flatten 2, base edits 1.4 and 6.3; edit range
40 m; edits cost ×0.4 (×2 in the hard mode).

---------------------------------------------------------------------------------------------------------------------

# 3. Flora: plants, trees, grass, rocks and decor

## 3.1 A planet's object lists, stacked

A planet's plants and rocks are **not one list**. The biome file names several lists, and the planet adds common and
optional ones:

| Layer | Which | Rule |
|---|---|---|
| **Main** (the biome's look) | **one of four** files: dead, low, mid, full | chosen by the planet's flora level |
| Gatherable plants | one file (fuel, commodity and tech plants) | always |
| Ground clutter | one file (debris, word stones, crates, buried props) | always |
| Crystals | per biome (fuel crystals on mountains, others in caves and under water) | always |
| Hostile plants | one to two of four files (tentacle, spore vent, trap, spiky) | not on start worlds, dead worlds or gas giants |
| Building dressing | rocks and props round buildings | always |
| **Common, by ground type** | caves (one of 3 files), under water (one of 11), mountains (one of 2) | by the voxel type under them |
| **Optional, by planet flags** | deep water, valuables (40%), scrap, weather props per biome, guardian drones (extreme guardian worlds), rare props, storm crystals (extreme weather), infestation, bugs (5% of worlds), crops, wild plants by colour biome… | each has flags (only on X / never on Y), a chance to be active, and picks 1–2 files |

So **the same biome file can produce a sparse dead world or a thick forest**, and rare props layer on top by flags.

## 3.2 One entry of a list

Each entry is a resource (a part-tree model, 3.4) with its own colour override (3.6) and these numbers:

| Field | Typical values | What it does |
|---|---|---|
| Category | landmark, object, detail, distant | how far it is kept and how it is culled |
| Placement style | one of 47 named styles (3.3) | what kind of patch it comes in |
| Coverage | 0.05–1 (patch styles); 1–10 (grid styles) | share of a patch that is filled, or items per grid cell |
| Flat density / slope density | 0.0002–0.7 per m² | how thick on flat ground and on slopes |
| Slope multiplier | 1–4 | how strongly slope thins it |
| Scale min–max, height scale min–max | e.g. trees 1.6–3.4, grass 0.75–1.3, height ×1–1.7 | size variety |
| Max tilt / max turn | 5° / 180° | trees stand nearly upright, turned any way |
| Angle min–max | 0–40° to 0–65° (180 for boulders) | the steepest ground it grows on |
| Height min–max | −1 to 128 above sea level | not under water, not on peaks |
| Align to normal | on or off | rocks lean with the ground; trees do not |
| Five LOD distances | landmarks 0/20/40/60/500; detail 0/15/35/45/500; grass 0/8/15/25/500 | when each simpler model takes over |
| Region radius, imposter radius | 3–10 regions; 10 to "always" | how far out (in regions) it is made at all, and how far its flat picture is kept |
| Flags | collides, destroyed by vehicles/ship/terrain edits, creatures can eat it, scan to reveal, wind shear, is a floating island | gameplay |

## 3.3 Placement styles

Three kinds of style, each a named patch size and region scale:

| Kind | How it works | Examples (patch size m, region scale) |
|---|---|---|
| **Everywhere** | uniform cover | grass (100, 5) |
| **Smooth patch** | a noise field makes soft-edged patches; coverage is the share filled | forest (64, 6), sparse clumps (30, 5), rock clumps (25, 5), grass clumps (20, 5), small clumps (8, 2), plant clumps (5, 5), blanket clumps (3, 2), tiny patches (2, 40), cave grass (4, 5) |
| **Grid patch** | one cell of a grid every N metres holds a few items, jittered | fuel crystals (140, 20), gatherable fuel plants (101, 0.2), commodity plants (65, 0.3), tech plants (100, 0.3), big crops (585, 0.1), rare finds (590–650, 0.1), word stones (200, 1), crates (110, 1), debris (125, 1), buried props (150, 1), bone piles (365, 0.072) |

This is the whole trick of the reference's believable ground: **trees come in woods, flowers in drifts, crystals one
cluster every 140 m, rare things one every 600 m**, all from hashing the cell.

## 3.4 How a plant is assembled: the part descriptor

A plant (or rock, creature, ship, tool, building piece) is one model file holding **every variant of every part**, plus a
**descriptor**: a tree of slots. Rendered for this study:

- **Slots and variants.** A slot (trunk, branch, leaf, accessory) lists variants; a variant may open child slots. The
  common large plant: 10 trunks, each with 5–8 branch choices, each branch with its leaf: **69 plants**. The common large
  tree: 4 trunks → accessories ×5 and branches ×6, or leaves ×3–4: **54**. The lush tree: **75 references to separate tree
  files, each with its own descriptor of 40–48**: about **3,300 trees** from one entry.
- **References.** A variant may name other model files to place (the tree refs above, a ship's cockpit and neck): part
  trees nest.
- **LOD copies are variants too.** A slot lists `…LOD0`, `…LOD1`, `…LOD2`, `…LOD3` copies of each variant; the pick is
  made on the part, and the copies are swapped by distance. So a far tree is the same tree, simplified.
- **Odds.** Every variant's chance in the data is 0, which means **even odds**; the engine reads the name: a variant
  named **"…RARE"** is rare and **"…NEVER"** is never picked **(the rare odds are in code)**. An empty "NULL" variant makes
  a part optional.
- **Names link the descriptor to the model.** Each variant's name is a node in the model; the pick switches off every
  node not chosen. A model may keep old parts the descriptor no longer lists; they stay hidden.

| Descriptor | Slots at the top | Combinations |
|---|---|---|
| Common large plant | trunk | 69 |
| Common medium tree | trunk | 384 |
| Lush tree (refs) | 75 tree files | ≈ 3,300 |
| Fungal tree (toxic) | stem, cap, tendrils | 480 |
| Cactus | body, arms, flowers | 114 |
| Lattice tree (odd worlds) | | 96 |
| Common large rock | 30 rock shapes, some with spikes or an accessory | 32 |
| Blob-built rock | one base, 11 blob sets | 26 |
| Common medium rock | 6 rocks × 4 caps | 24 |
| A spruce, a dragon-tree | (fixed model, no slots) | 1 |

**Most flora variety is not the part tree**: a 30-shape rock list becomes thousands of rocks by **scale (×1–1.8),
height scale, tilt, turn and the palette**. Plants with few combinations (5–20) are normal; the planet's palette makes
every planet's set look new.

## 3.5 How big, which way, how many

The per-entry scale range (3.2) is the main size lever; the "huge props" sub-types simply use huge models. Trees 1.6–3.8
×, bushes 1–1.7 ×, grass 0.5–1.3 ×, blanket flowers 1.1–1.5 ×. Objects tilt at most 5° and turn freely; rocks align to the
ground; nothing grows over 40–65° of slope or below sea level unless it is an underwater list.

## 3.6 Colour

Every model's material is a **procedural texture recipe**: a stack of named layers (base, overlay, colour), each layer
picking **one of several greyscale textures** (bark kinds, leaf kinds, markings) and tinting it from a **planet palette
and column** (rock primary, wood primary, plant primary, leaf primary, grass…). An object-list entry can override a
layer's palette or fix a colour, swap primary for secondary, or **match the ground colour** under it. So a tree's bark
is the planet's wood colour, its leaves the planet's leaf colour, and its moss the planet's rock colour: **the whole
world's plants agree in colour without anyone choosing**.

## 3.7 Gatherable and hostile plants

Gatherable plants are their own small descriptors (fuel, health, shield, tech, commodity plants: 1–5 shapes each)
scattered by grid styles (one clump per 65–101 m cell, coverage 5). Hostile plants (traps, tentacles, burst bulbs, spore
vents, egg clusters, rolling and floating plants) come from the hostile-plant lists, never on start worlds. See
`flora_interactive.png`.

---------------------------------------------------------------------------------------------------------------------

# 4. Fauna

## 4.1 The chain from planet to animal

```
planet biome + sub-type ─► one archetype per domain (ground, air, cave, water), weighted
   archetype ─► 1–5 role tables (each with a density)
      role table ─► 1–5 roles: (role, size class range, group size, density, active time, chance enabled, required tag)
         role ─► a creature entry from the creature table that fits (type, size, tags, rarity, predator/herbivore odds)
            creature entry ─► its rig's part descriptor (seeded pick, filtered by diet)
                           ─► pose sliders (seeded, correlated with size)
                           ─► texture layers tinted by the planet's creature palettes
                           ─► a scale inside the entry's range
```

Each species on a planet is fixed by the planet's seed and the role it fills; each **individual** then varies a little
(scale, colour seed, pose) by its own seeds. The saved data of a pet shows the seeds an animal has: **creature seed,
secondary seed, species seed, genus seed, colour seed, body-shape seed**, plus its creature id, biome and the list of
descriptor parts chosen.

## 4.2 How many animals

| Number | Value |
|---|---|
| Groups per km by density: ground | sparse 25, normal 50, dense 100, very dense 200 |
| air / water / cave | 10–40 / 30–100 / 50–300 |
| Density multipliers | sparse 0.5, normal 1, dense 2, very dense 4 |
| Creature level multipliers | dead 0, low 0.4, mid 0.7, full 1.2 |
| Herd penalty | ×0.5 |
| Rarity weights of creature entries | common 10, uncommon 3, rare 1.2, super-rare 0.9 |
| Role-fit multipliers of an entry | never 0, low 0.2, normal 1, high 5 |
| Most animals alive near the player | 40 (20 on low settings), +10 while a "find them all" task runs |
| Giant burrowing worm on the planet | lush 10%, toxic, hot, radioactive, barren, lava 25%, dead 30%, swamp 40%, colour-special biomes 50%, frozen 5% |
| A species limited to one hemisphere | 50% of "alien", "paradise", "giant" and "busy" archetypes; 70% of "sparse" |

## 4.3 Archetypes (what kind of ecosystem)

**Ground** archetypes (weights when the biome does not override): default 0, butterflies 1, **alien 1.5**, dangerous 1,
herd 1, hunted herd 1, **paradise 1.5**, empty 1, giant 1, sparse 1, busy 1. **Air**: empty 0.1, **default 11**,
flying snakes 2, snakes only 1, flying lizards 2, lizards only 1, busy 4. **Cave**: default. **Water**: empty 1, default
1, crabs 0.05. The odd and colour-special biomes override all domains with their own (floaters, rollers, crystal
creatures, bone herds, glowing striders); purple systems add special archetypes 35% of the time; empty systems get
robots 10% of the time.

| Ground archetype | Its role tables (density) |
|---|---|
| Default | small herbivores, medium herbivores |
| Dangerous | player-hunters medium and large, medium herbivores |
| Herd | herds, large herbivores, large hunters |
| Hunted herd | herds (dense), medium hunters (dense), large hunters |
| Paradise | herds, large herbivores, butterflies |
| Giant | medium hunters, small herbivores, giant herbivores ×2 |
| Sparse | small, medium, large herbivores, maybe butterflies (all sparse) |
| Busy | medium hunters, small herbivores ×2 (dense), herds, giants |
| Alien | the alien table ×2 |

## 4.4 Role tables

| Table | Roles (size range, group, density, time, chance) |
|---|---|
| Small herbivores | passive small (3–5, dense); prey small (1–3, very dense, mostly day) |
| Medium herbivores | prey medium (1–3); passive medium (1–4) |
| Large herbivores | passive large (1) ×2 |
| Giant herbivores | passive huge (1) |
| Herds | prey medium–large in groups of **4–8**; prey medium **6–10** (tagged herd) |
| Medium / large hunters | predator medium–large (1–2, sparse) / (1, sparse) |
| Player-hunters | player-predator medium (1) / medium–large (1, sparse) |
| Cave | passive small (1–3, dense, 25%), predator small (1, 75%), passive small (1–3, 50%) |
| Air, common | bird small (1–3, day only) ×2 (the second 25%) |
| Air, busy | birds small–medium (1–2, day), large–huge (1–2), flying lizards (2–4, 30%) |
| Water, common | shark (1, sparse, 50%), fish ×2, crabs (2–4, 30%), fish (1–3, 50%) |
| Water, deep | deep fish (night only, 33%), huge deep fish (33%) |

Time of activity: any time, mostly day, only day, mostly night, only night.

## 4.5 The creature table

86 entries; 36 are ordinary ecosystem animals (the rest are forced-only: pets, bosses, robots, swarms). Each entry: a
type (or "none" = any ground type), a move area (ground, air, water), a scale range, a fur chance (0.3), a rarity, a
predator and a herbivore fit (never / low / normal / high), tags with rarities, an egg type, movement data per gait
(walk, trot, run: speed range ×0.3–1.3, ×1.8 when hunting) and flock data for swarms (count 3–7, cohesion 0.5,
alignment 0.1, separation 0.5, spacing 2). Fit examples: the cat-like body fits predators "high" and herbivores "low";
the two-legged hunter never herbivore; the grunt, blob and mole never predator. Scale ranges are in OPEN_SPACE 5.5.

## 4.6 The body: part tree, diet filter, pose sliders, one rig

**Part trees** (rendered in `creatures_*.png` and `tree_creature_*.png`):

| Rig | Top slots | Combinations |
|---|---|---|
| Cat-like (hunter) | body, shape (normal or rare one-piece) → head ×5 (each with its own ear, horn, nose, crest slots), tail ×4, body mesh ×3 (each with 14–17 back pieces) | 396,502 |
| Cow-like (grazer) | tail ×4, kind (normal, rare floating, rare hind-legged), body ×2 → body type ×2 → back accessories ×7 (all rare) …, head ×7 → horns ×6, ears ×7 | 543,510 |
| Horned grazer | | 50,736 |
| Antelope / two-legged antelope | | 38,964 / 32,060 |
| Two-legged hunter | | 60,547 |
| Six-legged cat / cow | | 99,000 / 3,800 |
| Arthropod | | 561,000 |
| Shark | | 595,420 |
| Rodent, strider, grunt, spider | | 13,176 / 6,510 / 11,760 / 5,778 |
| Bird, flying lizard, flying snake, fish | | 392 / 144 / 3,035 / 3,016 |
| Blob, beetle, manta, odd ground rig | | 77 / 6 / 6 / 5 |

The pattern: **one body, a handful of heads, each head carrying its own accessory slots, tails, and a long list of back
pieces with an empty choice**. Rare variants change the whole silhouette (a one-piece predator, a floating cow).

**Diet filters.** A small filter file per rig removes parts by role: on the cat-like rig a herbivore can never have the
cat head or the rare predator shape, a predator never the boar head. So a grazer never looks like a hunter.

**Pose sliders.** Each rig has 8–10 named sliders, each a short stretch of a pose animation: scale, adult, extra scale,
head pose, head size, ear size, ear pose, front legs, back legs, tail, leg spread. A creature's slider values come from
its body-shape seed, either **one of 20 hand-made example vectors** or random, then **correlated**: head size against body
size −0.95 (big animals have small heads, like real ones), tail −0.5, leg spread −0.42, legs +0.3. A baby pushes head size
+0.2, front legs −1, tail +1. **This is why two animals of one species look related but not identical.**

**One rig, one set of animations.** All variants of a rig share its skeleton and its animations (the cat-like rig: 31:
idle, slow walk, walk, fast walk, trot, run, turn, pounce, eat, three pains, four attacks, roar, sleep start / loop / end,
happy, sad, four performs, death, sniff, bark, ear flick), with sounds tied to animation frames; foot IK settles feet on
the ground. A part is just a mesh skinned to the same bones. A rig also lists pet accessory mount points.

## 4.7 Colour

The body's texture recipe is a stack: **skin** (one texture, rock palette) → **markings** (one of **11** masks: patches,
scales, bands, stripes, half, gradient, shells, half-shells, belts, marine, aquatic; scale palette) → **underlayer** (one
of 6 masks, underbelly palette) → **belly** (underbelly palette) → **base** (fur, fur palette). Each picks its texture and
its colour from the planet's palettes (fur and scale 16 choices each, underbelly 16, feather 64): a planet's animals share
a colour family; each species picks its own markings.

---------------------------------------------------------------------------------------------------------------------

# 5. Structures

## 5.1 Three ways to make a building

The building table gives, for **each of 63 building kinds** and each people, a model made in one of three ways:

| Way | What it is | Used for |
|---|---|---|
| **Fixed scene** (a template, often with its own part descriptor) | one placed model with variant slots and prop layouts | terminals, trading posts, beacons, plaques, monoliths, portals, crash sites, depots, landing pads, mission towers, crashed big ships, drone hives, dig sites, scrap yards, cargo drops, ruins, graves, buried treasure ruins |
| **Grammar rules** (a growth grammar) | start from one module; each module has **locators by kind** (roof, wall, door, floor…); a rule for each locator kind picks a weighted next module; **global limits** ("at least one landing pad, no more than one"; "a lab if it can") steer the whole | shelters, abandoned buildings, shops, radio towers, observatories, factories, harvesters, underwater ruins |
| **Tile collapse** (wave-function collapse) | a 3D grid of cells filled by module prototypes whose faces must match | every settlement building (hub, bar, tower, market, small and large houses, industrial, sheriff's office, farms, factory, fish pond, landing zone) |

**Grammar rules, in detail.** A rule set has global restrictions (a named model with "at least N", "no more than N",
"at least if I can") and rules: a module, and for each locator kind on it (roof, wall, …) a list of next modules with
weights (100 = always) and their own restrictions; a merge option balances weights when two rules meet. The shop grows
from a ground floor: its roof locators take the shop roof (always), its wall locators walls, a tech-shop wall (exactly
one), an exterior door (at least one), a landing pad (exactly one) and a terminal (exactly one).

**Tile collapse, in detail.** A module set (the stone one: **215 prototypes**) has a **cell size of 5.33 × 4.17 × 5.33 m**.
Each prototype has six faces, each face a **connector number** (about 30 side kinds and 20 up/down kinds in the stone set), a
symmetric flag, a flip, per-rotation **excluded neighbours**, and walkable and entrance flags; plus a weight (0.0001 to
32: sloped roof sides 32, plain flat roof 0.1, glass roof 0.003), a group (wall, half, roof, chevron, farm, bar, alley,
ladders, bay window…), "not on the ground", "not on top", "indoors", "one per level", and the scene(s) it places. A
building file then names: the module set, a decoration set, which groups are enabled (a hut: small building, roof
adapters, walls, half cells, low roofs, hotel dressing), a chance to start unlocked (0.8), the people inside, and
**weighted layouts** (a hut: the plain footprint 1, a 1×2 footprint 0.25, two tall ones 0.25 each). The layout is a
volume template (which cells are solid, empty or half) that the collapse fills. And **120 fallback seeds**: if the
building's own seed leads the collapse into a dead end, it retries with known-good seeds, so a settlement never fails.

## 5.2 Where buildings go

Each building kind has a **density per flora level** (dead / low / mid / full / odd / half-odd / water world / gas giant):
shelters 0 / 9 / 9 / 9 / 0 / 4 / 4 / 0, beacons 7, terminals and waypoints 5, plaques 5 (3 on dead worlds), observatories
and radio towers 3 (1 on dead), crashed ships 1, settlements **0.05**, crash debris of the swarm 10. Plus: how many model
variants are generated (1, 3 or 10), whether it **gives shelter** from storms, a height window, water placement (on water,
underwater only), flattening, restrictions (needs water, scrap world, relic world, corrupted guardians) and a **cluster
layout**: buildings come in small groups:

| Cluster | Members |
|---|---|
| Single waypoint | a waypoint |
| Shelter and waypoint | a waypoint, a shelter |
| Landing, shelter, waypoint | a waypoint, a landing pad, a shelter |
| Landing, waypoint | a waypoint, a landing pad |
| **Settlement** (3 layouts, 3–8 turning steps, 5–10° jitter) | **an ordered list from the centre out**: the sheriff's office (facing the centre), clumps, 4–5 small houses (facing), a tower, a fish pond, medium and large houses, a bar, a market (facing), 2–4 landing zones, 1–3 farms, double houses, a second market (80%), more farms (80%, 50%), a factory (50%), 6–7 small industrial buildings, 14–15 more small houses; 10–13 buildings to start, more as it grows |

## 5.3 Peoples

Nine "peoples" columns (three living peoples, a machine people, a central faction, two rarer, none, builders); one people
per system; another people's building 30% of the time; a rare fourth people 3%. Abandoned systems switch every building
to its abandoned version.

---------------------------------------------------------------------------------------------------------------------

# 6. Ships, hand tools and gear rolls

## 6.1 A ship is a file and a seed

A saved ship is **its class's model file, a 64-bit seed, a name and its inventory**; a hand tool is **its model file and a
seed**. Everything else (the parts, the colours, the class) is regenerated from the seed. The small-ship descriptors
(SHIPS_AND_STATIONS 1.1) give the shapes; `gear_tools_ships.png` shows them by seed.

| Descriptor | Combinations at its top level (nested refs multiply further) |
|---|---|
| Fighter | 459 |
| Hauler | 7,488 |
| Shuttle | 53,876 |
| Explorer | 6,427 |
| Sail ship | 540 |
| **Hand tool** | **78,271,587** (a normal frame: magazine 2, stock 6, grip, screen 3, side pieces 6, gun mode 2, barrel 5, each with child slots; a rare alternative frame) |

## 6.2 Class and slots

A found or sold ship or tool rolls its **class from the system's wealth**:

| System | C | B | A | S |
|---|---|---|---|---|
| Poor | 60 | 30 | 10 | 0 |
| Average | 49 | 35 | 15 | 1 |
| Wealthy | 30 | 40 | 28 | 2 |
| Pirate | 5 | 5 | 5 | 5 |

Then its slot counts inside the class's range per size (OPEN_SPACE 3.5) and its base bonuses inside the class's ranges
(OPEN_SPACE 3.7), class multipliers for stats 0 / 40 / 60 / 100% (another table 0 / 30 / 60 / 80%). A starter ship gets
damaged slots to mend.

---------------------------------------------------------------------------------------------------------------------

# 7. Upgrades, loot and generated items

## 7.1 Upgrade modules: templates and a seed

**254 module templates.** Each: an id, a group (the kind of upgrade), a quality (normal 43, rare 57, epic 64, legendary
53, illegal 22, sea junk 12, a few machine and guardian ones), a category (protection 99, combat 95, scanning 42, mining
18), **a number of stats to roll (min 1–4, max 1–4)**, an overall weighting curve, and a list of **stat levels**: the
stat, a min and a max value, its own **weighting curve**, and "always choose".

Weighting curves (how often the top of a range comes up): none (even, 215 stats), **max is uncommon** (390), max is
rare (145), max is super-rare (38), and the reversed "min is uncommon / rare / super-rare" (130) for stats where low is
good (fuel use). So a legendary module is likely good and rarely perfect.

A module in an inventory is stored as **its template id and a 5-digit seed** (`TEMPLATE#12345`); its stats, name and
colour are regenerated from them. Two modules from one template differ only by that seed.

## 7.2 Loot tables

5,581 reward entries. Each is a list of items, each with a **percentage chance** and a reward kind (a product, a
substance, money, a module from a group, a recipe, a ship, a weapon, a word, a mission, a scan…), and a choice mode:
**give all** (2,484), **select always** (one is always given, 204), select (maybe none), try each, select from
success. A module reward rolls its grade **normal 55 / rare 25 / epic 15 / legendary 5**. Amounts are min–max (ammunition
100–600).

## 7.3 Generated items

28 kinds of **generated product** (treasure, documents, bio samples, fossils, plant samples, tools, crops, sea loot,
salvage, bones, space finds, big-ship logs and tech, dismantled parts, messages in bottles…). Each kind: a name pattern
with replace-keys filled from word lists (an adjective list of about 50, a noun list of about 45, a container list of
about 25; plant parts about 180, machine nouns about 165), a common / uncommon / rare tier with **drop weights 4 / 4 / 2**,
a value range per tier (treasure 100,000–200,000 / 400,000–700,000 / 800,000–2,000,000), an age range per tier (200–500 /
600–1,100 / 1,400–3,000 years), a description per tier, and **drop weights per biome** (a kind may only drop on some
biomes). A "legacy rolls" count keeps old saves' items naming the same after the lists grew.

---------------------------------------------------------------------------------------------------------------------

# 8. Names, colours, determinism, and what is stored

## 8.1 Names

- **Places and creatures**: generated syllable names **(in code)**. Galaxy regions get a generated root plus one of
  **9 region words** (our kind: "Reach", "Drift"); a few places get an adornment word (our kind: "Major", "Lesser"). The
  player may rename anything they discover; the new name is stored and shared.
- **Items**: patterns with slots filled from word lists (7.3); weapon names from 8 patterns.
- **Ships**: a generated name, stored with the ship.

## 8.2 Colours

- About **60 palettes of 64 colours** (8 × 8): grass, plant, leaf, wood, rock (and dark, light, saturated), stone,
  crystal, sand, dirt, metal, paint, plastic, fur, scale, feather, underbelly, undercoat, snow, water, cloud, sky and five
  sky companions, space and its companions, cave, the peoples' liveries, ship and station colours, slime, deep-water glow.
- Each palette says how many of its 64 colours are really choices: **1, 4, 8, 16 or all** (rock 4, leaf and plant 8,
  water, fur, scale and sky 16, grass, crystal, cloud, metal all 64).
- **Biome files override palettes** (the lush file overrides wood 16, stone 4, scale 16, sky 16…; the toxic file grass,
  plant, leaf and rock 16): a biome narrows or widens its colour choices.
- A planet picks **one index per palette**; a material reads **primary, secondary or an alternative** from near that index.
- 19 water colour sets (each with weights for how the water glows: not at all, pulsing, at night, always); 6 gas-giant
  colour ramps.

## 8.3 How the same seed always gives the same thing

What the data shows of their discipline:
- **Each level derives its own seed** from its parent and an index; sub-seeds per purpose (a creature has six).
- **Seeds are wide** (64-bit) and stored as numbers in saves.
- **Data has a version.** Space places carry a generation version; generated items keep "legacy rolls"; terrain kinds
  are indexed by fixed numbers (rich kinds from 10, rare-system kinds from 21). New content goes in **without changing old
  results**.
- **A fallback for failures**: the tile-collapse buildings' 120 known-good seeds.
- **Picks by name, not by list position**: a pet stores the chosen part names, so a later descriptor edit does not change
  it.

## 8.4 What is stored and what is regenerated

| Stored (the player made or changed it) | Regenerated from the address and seeds |
|---|---|
| terrain edits (256 buffers, 30,000 edits, aged out unless protected) | the galaxy, systems, planets, sky, weather |
| drained resource deposits | terrain, water, caves, resources in the ground |
| bases and every placed building part | plants, rocks, crystals, gatherable plants |
| discoveries and the names the player gave | creatures (species and individuals) |
| ships: class file, seed, name, inventory | the ship's look, class, slots |
| hand tools: file and seed | the tool's look |
| modules: template id and seed | the module's stats and name |
| pets: id, chosen parts, six seeds | |
| visited systems, found space places, missions, standing | generated buildings, their contents and people (re-rolled; settlements keep their state) |

---------------------------------------------------------------------------------------------------------------------

# 9. What ours needs

DokuQuest already has the seeds of this. What exists today:

- **A seeded galaxy**: `src/gen/space_systems.cpp` (six far stars, two to four worlds each, every world a card made from
  an archetype of `data/space/archetypes.json` whose `range` / `rangeInt` / `pick` templates are exactly the reference's
  Min/Max idea; names from syllables; every roll from `hash32(seed, star, world, salt)`), and the real orbits of
  `src/sim/system_model.h`.
- **Block planets from cards**: `src/gen/planet_gen.cpp` (a height noise with detail, craters, canyons, polar caps, a
  sea, surface and rock layers, caves, ore veins, sky islands for a giant, flora as blocks per chunk), in 256-tall bands
  with **smooth land** and far LOD (the smooth-world work).
- **Low-poly builders**: creatures shaped per species on our rigs (`src/assets/creature_lowpoly*.cpp`, one animation set
  per rig), items from lofts, plates, balls, boxes and gems (`src/assets/item_lowpoly_kit.*`), props (`prop_lowpoly`),
  ship hulls whose modules' variants are picked by the world's seed (`src/assets/ship_hull.h`).
- **Structures**: jigsaw villages, furnished room kits, grown trees (`gen/structures_jigsaw_village.cpp`,
  `gen/proc_rooms.h`, `gen/dyntree_gen.cpp`).
- **Designs** waiting: the alien kit (CREATURES_AND_BOSSES 5.1), the starting system's resources
  (`tools/port/starting_system.py`), module grades (OPEN_SPACE 3.6).

What is missing is **one shared way to describe a part tree, one shared way to scatter, and one shared seed tree**, used
by every system. Point by point:

## 9.1 Galaxy, systems, planets (point 1)

**Needs.** A **planet record** rolled once from the address and kept in memory (never saved): biome kind → sub-type →
terrain kind → sea class → water → flora level → creature level → weather → palette indices → building people → flags
(rich, odd, extreme weather, guardians, scrap, relic). Each a weighted table in data, with separate weights for a rare
system colour. Space places as kinds with spawn-count weights (0 / 65 / 30 / 5) and where they go.

**Seeds.** One rule everywhere: `seed(child) = hash(seed(parent), index, purpose)`. Addresses: world seed → star index →
body index (moons as children) → purpose (`LAND`, `LIFE`, `FLORA`, `SKY`, `NAME`, `PLACES`…). We already do this
(`hash32(seed, i, j, salt)`); write the salts down in one header so no two systems share a stream.

**Have.** The six-star galaxy, archetype cards, real orbits, sky kit. **Build.** Split the archetype into the record's
rolls (biome kind and sub-type files as data), add the weights by star colour (OPEN_SPACE 5.1), keep the home system
hand-made.

## 9.2 Terrain (point 2)

**Needs.** The layered recipe in our cards, in blocks: a list of **noise layers** (height, width, octaves, patch ratio and
size, ridge or round, terraces, which block family it writes), **grid shapes** (spheres, cones, cubes, a superformula
lump; add or subtract; size ranges; one per cell of N blocks), **features** (rivers as cut trenches, craters, arches,
floating blobs, ore blobs), **caves** (mouth and tunnel, never within 6 blocks of the surface), **resource blobs** as
block types. Ten terrain kinds of our own scaled to a 256-tall band (their 400 m elevation → ours 60–90; widths ÷3 to
÷5); a "rich" version with taller land; a biome multiplier per layer. Hot spots for machines on a grid (one pole every
~200 blocks, 2–4 per pole, class C/B/A/S 10/6/2/1).

**Representation.** Ours stays blocks with smooth land drawn over them (the owner's world); arches, overhangs and
floating blobs work because our land is a 3D density already (smooth-world). **Streaming**: by chunk, pure functions of
(seed, chunk), as now; far LOD reads the same functions at lower detail. **Edits**: we already save changed chunks; add
the reference's ageing only if save sizes grow (it is optional for us).

**Have.** `planet_gen.cpp`'s card recipe (height, detail, craters, canyons, caps, sea, caves, ores, islands). **Build.**
Generalise its fixed features into the layer list (each existing feature becomes one layer kind), then add arches, grid
shapes and terraces; then the ten kinds as data.

## 9.3 Flora (point 3)

**Needs.**
- **A low-poly plant kit** in the item kit's style (lofts and plates): trunks, branches, leaf clusters, fronds, caps,
  bulbs, spikes, crystals, rock bodies, each a few hundred triangles, painted from the DokuQuest Base pack's pictures
  of the matching material (bark, leaves, stone) and tinted by the world's palette.
- **The descriptor format** (shared with creatures, ships, tools, buildings; see 9.9).
- **Object lists per sub-type**, in data: four "main" lists by flora level plus gatherables, clutter, crystals, hostile
  plants; common lists by ground (caves, under water, mountains); optional lists by flags.
- **Entry fields**: category (landmark, object, detail, grass), placement style, coverage, density per square block on
  flat and slope, slope limit, height window over the sea, scale and height-scale ranges, tilt, align to ground, LOD
  distances, how far out it is made.
- **Placement styles**: everywhere, smooth patch (patch size, noise scale), grid patch (cell size, items a cell).

**Scatter and streaming.** Per chunk, from `hash(seed, chunk, list, entry)`: candidate points on a jittered grid, kept
where the patch noise and density allow, on ground that passes the slope and height tests. Instances, not blocks: the
plants become **low-poly props drawn instanced**, with 3 LODs and a flat imposter past ~128 blocks. A plant broken by the
player is stored as a removed instance id in the chunk (one small list), not as blocks.

**Have.** Block flora per chunk in `planet_gen.cpp`, grown block trees and 3D foliage on the home world, the prop
pipeline. **Decision for the owner**: planet plants as low-poly instanced props (the rule says plants are low-poly) and
the home world's block trees left as they are; this note assumes so.

## 9.4 Fauna (point 4)

**Needs.**
- **The alien kit as descriptors**: each body plan of CREATURES_AND_BOSSES 5.1 a rig with a part tree (bodies, heads
  with their own accessory slots, tails, backs with an empty choice, rare one-piece shapes), sharing the rig's animations.
- **Diet filters** in the descriptor: parts a grazer or a hunter may not take.
- **Pose sliders** on our rigs: head size, leg length, tail, neck, leg spread, body length, each a 0–1 that blends bone
  scales; values from the body seed, **correlated with size** (head −0.95, tail −0.5) and a baby offset.
- **Texture layers**: skin, one of ~8 marking masks, an underlayer, a belly, tinted by the world's creature palettes.
- **Spawn tables**: per sub-type an archetype per domain (ground, air, water, cave); archetype → role tables; role →
  (role, size class, group size, density, active time, chance). Numbers to start from: groups per km scaled to our view
  (their normal 50 ground groups per km, if per square km, is about 3 groups per 256 × 256 blocks; ours wants 4–8 for a
  smaller view), at most 24 animals near the player, hemisphere limits.

**Spawning and streaming.** A species list per world is rolled once (from `LIFE`); spawning is per chunk round the player,
group by group, from the role's density and time; individuals vary by their own seed (scale inside the size class,
pose, colour shift). Nothing about wild animals is saved; tamed ones store their species key, part names and seeds.

**Have.** Low-poly creatures per species on rigs; the alien kit's design. **Build.** Descriptor + picker first, then two
body plans end to end (a strider, a crawler), then the spawn tables.

## 9.5 Structures (point 5)

**Needs.** Three ways, as theirs: **fixed templates with variant slots** for small places (beacons, crash sites, drop pods,
shelters, monoliths), **a growth grammar** (locators by kind, weighted next pieces, global "at least / at most") for
outposts and ruins, and **tile collapse** (connector-numbered faces on a 3D grid, weighted, groups, layouts, fallback
seeds) for settlements. Placement: a density per flora level per building kind, cluster layouts (waypoint + shelter +
pad), flattening the ground under them, the settlement as an ordered list from the centre out.

**Have.** Jigsaw villages (already a growth grammar of joints), furnished room kits. **Decision for the owner**: the rule
"blocks only for player-built structures and villages" makes alien settlements block-built (tile collapse on our block
grid, 5 × 4 × 5 block cells) and small places low-poly props; confirm before building.

## 9.6 Ships, tools and gear (point 6)

**Needs.** A found or sold ship or tool is **(kind, seed, name)**; its look from its descriptor; its class from the
system's wealth (60/30/10/0 … 30/40/28/2); its slots and bonuses inside the class's ranges. The multitool's part tree
(frame, barrel, stock, grip, screen, side pieces, magazine), each a low-poly piece from the item kit.

**Have.** Ship hull modules with seeded variants; the item kit. **Build.** Put the multitool and NPC small ships on the
shared descriptor; the class roll is a small table.

## 9.7 Upgrades and items (point 7)

**Needs.** Module templates (id, group, grade, number of stats min–max, per stat min–max and a weighting curve), stored in
the inventory as **template + seed** (`overdrive_b#4821`) and re-rolled when read; loot tables with chances and choice
modes; generated products (finds, samples, salvage) with tiers 4/4/2, value and age ranges and our own word lists.

**Have.** Items and recipes; OPEN_SPACE 3.6's grades. **Build.** The module template table and the `#seed` item form
first (it changes the save format: plan it with the Traveller file of stage 9).

## 9.8 Names, colours, determinism (point 8)

**Needs.** Our own 8×8 palettes per material (made from the Base pack's ramps), "how many choices" per palette, biome
overrides; one index per palette per world; names from our syllables with region words and adornments of our own;
**version numbers** on every generator so later content never changes an old world; pick parts **by name**; a known-good
fallback seed list for anything that can fail.

**Have.** `syllableName`, the sky kit's palettes, terrain versions on the home world. **Build.** A `procgen_version` on
each far world's record; the palette set.

## 9.9 The shared descriptor format (for 3, 4, 5, 6)

One JSON shape for every part tree, read by one picker:

```json
{ "kit": "strider", "rig": "quad",
  "slots": [
    { "slot": "head", "variants": [
      { "id": "snout", "mesh": "head_snout", "weight": 1, "diet": ["grazer", "hunter"],
        "slots": [ { "slot": "crest", "variants": [ { "id": "none" }, { "id": "two_horns", "mesh": "horn_pair" } ] } ] },
      { "id": "hammer", "mesh": "head_hammer", "weight": 1, "rare": true, "diet": ["hunter"] } ] },
    { "slot": "back", "variants": [ { "id": "none", "weight": 3 }, { "id": "plates", "mesh": "back_plates" } ] } ],
  "sliders": { "head": [0.8, 1.25], "legs": [0.85, 1.2], "tail": [0.7, 1.4], "corr": { "size:head": -0.95, "size:tail": -0.5 } },
  "paint": [ { "layer": "skin", "palette": "creature_main" },
             { "layer": "markings", "pick": ["patches", "bands", "stripes", "spots"], "palette": "creature_accent" },
             { "layer": "belly", "palette": "creature_belly" } ] }
```

Rules: weights explicit (no guessing "rare" from a name; `rare` sets a weight of 0.1 unless given); each slot picks from
`hash(seed, slot path)` so changing one slot never reshuffles the others; LODs belong to the mesh, not the tree; the
picker returns the chosen ids, which are what a save stores. The same picker builds a plant, a creature, a ship part
set, a multitool and a building's variant pieces. A unit test: the same seed gives the same ids, and every combination
loads.

## 9.10 The order to build it in

| # | Step | Feeds | Size |
|---|---|---|---|
| 1 | **The seed tree and salts header; the descriptor format, picker and its test** | everything | small |
| 2 | **The planet record** (biome kind, sub-type, terrain kind, sea, levels, weather, palettes, flags) from data, on top of the six-star galaxy | 1, 2, 3, 4 | medium |
| 3 | **The terrain layer list** in `planet_gen` (existing features as layers), then grid shapes, arches, terraces, the ten kinds | 2 | medium |
| 4 | **Palettes** (our 8×8 sets from the Base pack) and per-world picks | 3, 4, 8 | small |
| 5 | **The low-poly plant kit and object lists**, instanced and streamed per chunk with LODs | 3 | large |
| 6 | **Two alien body plans on descriptors** with sliders and paint layers; then the spawn tables | 4 | large |
| 7 | **Small places** (crash sites, beacons, pods) as templates; outposts by growth grammar | 5 | medium |
| 8 | **Module templates and `#seed` items**, loot tables (with the Traveller file) | 7 | medium |
| 9 | **Ships and multitools by seed** (NPC ships, found ships, sold tools) | 6 | medium |
| 10 | **Settlements by tile collapse** (after the owner confirms the block rule for them) | 5 | large |

Steps 1–4 are the foundation and are small; 5 and 6 are where the planets come alive; the rest follow the roadmap's
stages 5–9.

---------------------------------------------------------------------------------------------------------------------

## Sources (local study copy, read only)

- Terrain: the voxel generator settings (31 terrain kinds), terrain globals, environment globals (LOD radii, fades).
- `metadata/simulation/solarsystem/`: biome files and their object lists, the biome file table, the placement styles,
  colour palettes (base and per biome), tile-type sets, terrain texture sets, water colours, space places, the
  tile-collapse building sets.
- `metadata/simulation/ecosystem/`: creature generation data, archetypes, role tables, the creature data table;
  creature globals.
- `metadata/simulation/environment/`: the building table and cluster layouts; `metadata/simulation/scanning/`: hot spots.
- `models/planets/`: about 1,240 part descriptors with their scene files (geometry decoded for study renders), creature
  entity files (pose sliders), diet filters, building grammar rules; `textures/planets/creatures/`: texture recipes.
- `models/common/`: ship and hand-tool descriptors.
- `metadata/reality/tables/`: procedural technology, rewards, procedural products, inventories (class odds).
- `metadata/gamestate/`: default and test saves (addresses, seeds, edit buffers, pets, ships, items).
- Global tables: solar generation, galaxy, debug options (the list of planet rolls).
