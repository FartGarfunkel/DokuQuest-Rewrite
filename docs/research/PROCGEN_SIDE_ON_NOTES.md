# How the side-on space sandbox makes everything from a seed

Research notes asked for on 2026-12-01. The owner wants our planets, plants, creatures, structures, ships, upgrades and
everything else made on the fly from a seed, as the references do, in our own low-poly look. These notes take one
reference, **the side-on space sandbox** (a flat world that wraps sideways, a crew ship, tiles half our blocks), and go
down to the mechanisms: the data shapes, the rules, the tables and their numbers, where the randomness comes from and how
the same seed always gives the same thing. A sister file, `PROCGEN_VOXEL_SPACE_NOTES.md`, does the same for the voxel
space game; another agent covers the open-space reference.

Nothing was copied: no code, data, text or art. Names of the reference's species, places and items are left out; the
numbers are theirs, the words are ours.

They build on, and do not repeat:
- `SPACE_IDEAS.md` 2.1-2.2 (the universe grid, star kinds by slow noise, layers) and `PLANETS_FUEL_TRAVEL_NOTES.md` 3.1
  and 4.1 (planet kinds by tier, sizes, weather pools, the ore window, the hazard packs) — the "what"; here is the "how".
- `CREATURES_AND_BOSSES_NOTES.md` 1.1 (body plans, palettes, levels, drops) — here, the assembly and spawning machinery.

**What was read.** The unpacked content (about 3,000 config files and 800 scripts): `celestial.config`,
`terrestrial_worlds.config`, `asteroids_worlds.config`, `system_objects.config`, `systemworld.config`, the `terrain/`
selectors, `biomes/` (surface and underground biomes, the item distributions, the ore functions), `plants/` (stems,
foliage, bushes, grass), `monsters/generated/` (parts, part parameters, palettes, skills), `spawntypes/`, `spawning.config`,
`dungeons/` (236 definitions), `items/buildscripts/` and the weapon definitions, `treasure/`, `leveling/`, `ships/`,
`vehicles/modularmech/`, `names/`, `species/`, `worldstorage.config`. Where the data left a question, the engine's
decompiled code (DWARF names survived) was read for the mechanism: the celestial database (chunk and system production),
the flat-surface selector, the biome item distribution (how a plant spot is picked), the plant builder, the monster
database (part merge, skill choice, colour swap), the spawn type database (per-type seed mix), the world generator's
stages and the world layout.

**Contact sheets** (scratch, study only; not in the repo):
- `/tmp/claude-1000/-home-matt/690a6a81-201c-46e0-9360-6c2d74bb8dc1/scratchpad/procgen/voxel_sideon/sideon_creatures_by_parts.png`
  — four body plans, each body one part per slot, each in one palette swap of six biomes.
- `/tmp/claude-1000/-home-matt/690a6a81-201c-46e0-9360-6c2d74bb8dc1/scratchpad/procgen/voxel_sideon/sideon_trees_stem_x_foliage.png`
  — 14 trees from one biome's stem and foliage lists, hue-shifted as a planet would.
- `/tmp/claude-1000/-home-matt/690a6a81-201c-46e0-9360-6c2d74bb8dc1/scratchpad/procgen/voxel_sideon/sideon_guns_by_parts.png`
  — seven gun kinds, six rolls each: three part variants and a palette swap.
- The scripts that made them: `/tmp/claude-1000/-home-matt/690a6a81-201c-46e0-9360-6c2d74bb8dc1/scratchpad/procgen/voxel_sideon/tools/`.

**Units.** Their tile is half our block. Their player has 100 health (ours 20). Times in seconds.

---------------------------------------------------------------------------------------------------------------------

## Contents

0. The seed chain, in one picture
1. The galaxy, systems, planets and moons; things in space
2. Planet terrain: layers, regions, terrain selectors, caves, ores, liquids, streaming
3. Flora: where a plant goes, how a tree is assembled, variety per planet
4. Fauna: bodies from parts, palettes, skills, levels, spawning
5. Structures: dungeons from parts and connectors, their placement, small set pieces
6. Ships, the mech and the weapon builder
7. Upgrades, items and loot
8. Names, colours, determinism, what is stored
9. What ours needs (for each of 1-8)

---------------------------------------------------------------------------------------------------------------------

# 0. The seed chain, in one picture

Everything hangs from one universe seed and a coordinate. Each step makes the next step's seed; nothing in the chain is
saved except to save time, and what players change.

```
universe seed
  └─ celestial chunk (x, y) of 50 x 50 cells ─ hash("ChunkIndexMix", chunk index) ─ a random stream
       └─ each cell: 0.3 % a system; z picked; the star's kind from a slow noise at (x, y)
            └─ system stream ─ orbit 1..11: a body by the orbit region's odds; a 64-bit seed per body
                 └─ planet seed ─ kind (from a list), size, threat, gravity, day, sky, weather, hue shift
                      └─ world layout: 8 layers, each a row of regions (primary, secondary, sub)
                           └─ region: a terrain selector tree, cave selectors, ore selector, a biome
                                └─ biome (+ planet seed): blocks, hue, the placeables (each item list rolled
                                   to N variants once per planet), the spawn profile (pools rolled once per planet)
                                     └─ every tile: stateless hash(x, y, seed) decides "is a plant here, which one"
monster seed = mix(world seed, spawn type's own number)  → the same creature every time on that planet
item seed    = random when dropped, then stored on the item → its parts, colours, element, name, stats
```

Two kinds of randomness run through it, and keeping them apart is the trick:
- **Streams** (a seeded generator stepped in order) for things made once: a system's bodies, a planet's parameters, a
  biome's chosen tree, a dungeon's parts.
- **Stateless hashes** of position and seed for things scattered everywhere: whether this tile has a bush, which of the
  chosen variants it is. A hash never depends on what was generated before, so any tile can be made in any order, on
  any thread, and comes out the same.

---------------------------------------------------------------------------------------------------------------------

# 1. The galaxy, systems, planets and moons; things in space

## 1.1 Coordinates and chunks

| Setting | Value | What it does |
|---|---|---|
| x, y range | ±1,000,000,000 | the galaxy plane, integer cells |
| z range | ±100,000,000 | a third number per system, used only to tell systems apart |
| chunk size | 50 x 50 cells | the unit made and cached at once |
| system probability | 0.003 per cell | about 7.5 systems a chunk |
| orbits | 11 planet orbits, 3 moon orbits | slot numbers, not distances |
| radial slots | 12 | the planet's angle on its orbit, picked from 12 |

Making a chunk: the chunk's index is hashed with a fixed salt into a 64-bit seed; that seeds a stream; the stream walks
the 2,500 cells and, for each, draws a number: under 0.003 there is a system, and a second draw gives its z. Each system
then gets its own stream from its coordinate and is filled (1.3). The server keeps made chunks in a cache file, but it
could throw it away: the same seed rebuilds it.

**Constellations** are made per chunk from the same stream: about 1.5 a chunk, each 3 to 8 lines between bright stars
(magnitude 5 and up) 1 to 20 cells apart, none passing too close to another. Only the map uses them.

## 1.2 The kind of star: a slow noise, cut into bins

One octave of noise at frequency 0.01 over (x, y), read at the system's cell, picks the kind:

| Noise value | Star kind | Its planets' danger | Its threat in space |
|---|---|---|---|
| below -0.3 | white | tiers 1-2 | 3 |
| -0.3 to -0.12 | orange | tier 3 | 3 |
| -0.12 to 0 | yellow | tier 4 | 4 |
| 0 to 0.12 | blue | tier 5 | 5 |
| 0.12 to 0.3 | red | tier 6 | 6 |
| above 0.3 | none | an empty void | — |

Because the noise is slow (one cycle per about 100 cells), neighbours share a kind: danger comes in **regions you cross**,
with voids between. A star's look (three sizes: small, medium, large; magnitude 3, 5, 7) is one roll among its kind's
variations.

## 1.3 Orbits and bodies

Each star kind lists **orbit regions**; every orbit in a region rolls once against the region's body chance, then picks
a body type by weight. A yellow star, the middle kind:

| Region | Orbits | Chance of a body | Body types (weight) | Its moons' types |
|---|---|---|---|---|
| inner | 2-5 | 0.5 | tier-4 world 0.7, tier-3 0.15, tier-2 0.05, barren 0.05, asteroid field 0.05 | plain moon |
| middle | 6-7 | 0.25 | gas giant 0.9, barren 0.05, asteroid field 0.05 | tier-4 world 0.6, tier-3 0.2, tier-2 0.1, plain moon 0.1 |
| outer | 8-10 | 0.5 | as inner | plain moon |
| the gate | 11 | 1.0 | an ancient gate 0.2, tier-4 0.5, tier-3 0.1, barren 0.1, asteroid field 0.1 | none |

The other kinds shift the same table one tier (white: tier-2 0.7 and tier-1 0.2 in the inner orbits). Orbit 1 is never
used (the star's own space).

**Body types.** Each is a base parameter set plus one of a few "variation" sets picked by the stream:

| Type | Moons | Worlds it can be | Sizes (picked) |
|---|---|---|---|
| tier 1 | always 1 | garden | small, medium |
| tier 2 | 35 %, up to 2 | forest, desert | medium, large |
| tier 3 | 35 %, up to 2 | savanna, snow, ocean | medium, large |
| tier 4 | 35 %, up to 2 | toxic, alien, jungle | medium, large |
| tier 5 | 35 %, up to 2 | arctic, tundra, perpetual night | medium, large |
| tier 6 | 35 %, up to 2 | volcanic, burnt city, magma | medium, large |
| moon | none | moon | medium |
| barren | none | barren | small, medium, large |
| asteroid field | none | (its own world type) | 16,000 x 7,000, weightless |
| gas giant | 50 %, up to 3 | not visitable | three sizes |
| ancient gate | none | a hand-made floating place | — |

Moons are rolled the same way on the planet's 3 moon orbits, with the body's moon odds.

**Each body gets a 64-bit seed** from the system stream. From here on, its whole world is a function of that seed: the
world kind is picked from the type's list with it, and so is everything in 1.4.

## 1.4 A planet's parameters from its seed

Made the first time anyone asks (the map, the ship's scanner, a landing) and not stored (only when someone lands is a
world file made, which keeps its own copy):

| Parameter | How | Numbers |
|---|---|---|
| world kind | one of the type's list | e.g. tier 3: savanna, snow or ocean |
| size | from the variation picked | very small 1,000 x 2,000; small 3,000 x 2,000; medium 4,000 x 3,000; large 6,000 x 3,000 tiles (width wraps) |
| threat level | the kind's range | garden 1, forest 2, ocean 3, jungle 4, arctic 5, volcanic 6; moons and barren 1 |
| gravity | the size's range | 80 on every size (each size overrides the default 100); moons 20; asteroid fields 0 |
| day length | 700-1,000 s | one number |
| sky | one of the primary biome's sky sets (5 for a forest) | morning, day, evening and night colours, light colours |
| weather | the primary biome's weighted pool | clear, rain, storms... (PLANETS_FUEL_TRAVEL 3.1) |
| hue shift | one of the biome's options | forest: -30, -20, -15, -10, -5, 0, 5, 10, 15, 20, 30 degrees |
| layers and regions | the layout (2.1) | |
| dungeons | the kind's weighted list, a count by size | 2.6 and 5.2 |

The look from space is assembled the same way (planet graphics): the kind's base picture (one of 3), a "dynamics" cloud
picture (one of 30 to 50), a shadow (one of 9), a liquid picture if it has seas, all hue-shifted like its blocks; a gas
giant's base hue anywhere in 0-360 with its bands ±10 from it. The horizon seen from orbit stacks 3 masks out of 25.

## 1.5 Things in space

The system itself is a small "space world" with orbiting objects:

| What | How many | Lifetime |
|---|---|---|
| a trade station (one of 4 kinds) | 50 % of systems have one, permanent | forever |
| temporary visitors: pirate ship 0.25, research ship 0.1, two merchant kinds 0.08 each, two rare ships 0.02, anomaly 1.0 (weights) | a new one every 480-720 s, a full cycle about 1,800 s; at least 180 s each | a lifetime range each |
| the player's ship | | |

Planets orbit slowly (a star constant 10, a planet's constant 1 for its moons); orbit sizes come from the body's width
(1,000 tiles → 2 units ... 10,000 → 24), with padding between orbits (5 for planets, 2 for moons). Each visitor or station
is a **hand-made instance world** (a dungeon, 5), entered by warping; its threat comes from the system.

---------------------------------------------------------------------------------------------------------------------

# 2. Planet terrain

## 2.1 Layers and regions

A world is a strip that wraps left to right. Top to bottom it is cut into **eight layers**, each with a base height (the
"ground" line its terrain is measured from) and a layer level (where the layer starts):

| Layer | Small world: base / start | Medium and large: base / start |
|---|---|---|
| space | 1,850 / 1,700 | 2,500 / 2,000 |
| atmosphere | 1,400 / 1,100 | 1,700 / 1,400 |
| surface | 675 / 600 | 1,000 / 900 (an ocean world: 1,150 / 1,050) |
| subsurface | 550 / 500 | 850 / 800 |
| underground 1 | 450 / 400 | 700 / 600 |
| underground 2 | 350 / 300 | 500 / 400 |
| underground 3 | 250 / 200 | 300 / 200 |
| core | 50 / 0 | 50 / 0 |

Each layer is a row of **regions** across the width: one **primary** region (the planet kind's main biome), 1 to 2
**secondary** regions (0 on very small worlds), each 0.5 to 0.8 the size of a primary share, and inside regions
**sub-regions** 0.25 to 0.4 their size (the oasis in the desert, the mushroom patch in the forest). Which secondary
biomes a planet can have is the kind's list (a forest planet: garden and jungle; a volcanic one: night, desert, burnt city,
forest). A region bundles: a terrain selector, a foreground and a background cave selector, ore and sub-block
selectors, the liquid of its seas and caves, and a biome.

**Blending.** Where two regions meet, their terrain values are mixed across 80 tiles (30 on ocean worlds), the seam
wobbled by a 3-octave noise (frequency 0.23, amplitude 85) so borders are never straight. Block borders between biomes are
jittered again by three "block noises" (horizontal 5 octaves, amplitude 200; vertical 5 octaves, amplitude 80; fine 2
octaves, amplitude 8).

## 2.2 Terrain selectors: a tree of small nodes

The shape is a **density function**: for any (x, y) a number, solid where it is above zero. It is written as a tree of
node types, each a few numbers, and every planet region names a tree. The node types and how often they appear in the
shipped trees:

| Node | Count | What it does |
|---|---|---|
| flat surface | 44 | (base height + adjustment − y) × scale: a plain ground line, the leaf of almost every tree |
| displacement | 90 | reads its source at (x + noiseX, y + noiseY): each axis has its own noise (octaves, frequency, amplitude, bias, clamp with smoothing) and an "influence" from x and from y |
| perlin | 79 | a noise value (also the building block inside the others) |
| mix | 16 | a slow noise picks between source A and B, blending between |
| min, max, minmax | 13 | combine sources (caves: the union of several cave kinds) |
| karst cave | 8 | layered horizontal tunnels (2.3) |
| worm cave | 8 | worms crawling through sectors (2.3) |
| island surface | 7 | floating islands |
| rotate | 6 | turns its source by an angle |
| constant | 4 | solid or empty |

The commonest surface, "mild remixed", in words: a **mix** whose slow chooser (2 octaves, frequency 0.004, amplitude 10,
bias 2) blends between (A) a flat ground pushed up 50 with **mountain tops** (a 3-octave vertical displacement, frequency
0.009, amplitude 40, clamped −60 to +10 with 10 of smoothing) and (B) a flat ground with **low hills** (frequency 0.015,
amplitude 30) on top of **slower lower hills** (frequency 0.005, amplitude 20); the whole thing then shaken sideways by
a 3-octave jag (frequency 0.07, amplitude 15) so ledges and overhangs appear. There are 29 surface trees (hills, mesas,
spikes, canyons, islands, steps, pools, swampy, floating islands...).

This is the part to take: **terrain kinds are data**, a short tree of a handful of node types. A new world kind is a new
tree file, not new code.

## 2.3 Caves

Caves are subtracted by their own selectors (a foreground one, which you can walk in, and a background one, the wall
behind). The normal kind is the union of:
- **Karst caves**: the world cut into horizontal layers every 15 tiles (or 27 for big chambers); a layer is used at
  density 0.07 (0.04); along it a 2-octave noise decides where a cave runs (above zero), its height another noise (2
  octaves, frequency 0.032, amplitude 24, bias 10), its floor another (frequency 0.1, amplitude 4); the layer itself
  wanders up and down (frequency 0.009, amplitude 60); caves taper near their ends (0.08 of the decision value).
- **Worm caves**: the world cut into 64-tile sectors; each sector (looking 2 sectors out) holds 0.7 worms on average,
  each worm 5-8 tiles thick and 80-120 long, steered by noise; the result is displaced again (amplitude 2) to roughen it.

Surface regions use a gentler set (smaller karst heights); the core its own; moons their own; oceans none.

## 2.4 Ores and sub-blocks

Ores are placed by an ore selector (veins: ridged blobs) and picked from a table by the region's depth **and the planet's
threat level** (PLANETS_FUEL_TRAVEL 4.1 gives the table: every world has its own tier's metal and the last tier's).
"Sub-blocks" (a second rock in clumps) come from a large-clumps selector and the biome's sub-block list. Moons have only
the fuel crystal; asteroid fields three metals in big clumps.

## 2.5 Liquids

- **Seas**: a region with an ocean liquid fills everything open below its layer's base height plus an offset (an ocean
  floor region: +1,000, so the whole layer is under the sea; the core: lava 20 below its base).
- **Cave pools**: a liquid seeded in caves at a density of 1 to 1.5 (lava worlds 1 to 3; the core 4); "enclosed" worlds
  (volcanic) only pour lava where it is walled in.
- After placing, a levelling pass settles each pool flat ("determine liquid level" in the generator).

## 2.6 Streaming and editing

The world is stored in **sectors of 32 x 32 tiles**. A sector is made in stages as it is first needed: the terrain
(selectors, blending, block choice), then the small set pieces (microdungeons) that need to see the land, then cave
liquid, then biome blocks, grass and plants, then entities. A sector with nobody near unloads after 9-11 s. Once made,
**every sector is saved** in the world file: the land is generated once and then it is just data, so digging and building
are ordinary edits of saved tiles. (Dungeons are placed when the world is first created, before any sector is made, so
the sectors they touch are made with them in.)

---------------------------------------------------------------------------------------------------------------------

# 3. Flora

## 3.1 Where a plant goes: two distributions

Every biome has a list of **placeables**: grass, bushes, trees, objects (flowers, crops, capsules, pots, chests),
treasure boxes and small set pieces, each with a mode (floor, ceiling, background, ocean), a priority (higher placed first)
and a **distribution**. There are two kinds of distribution:

1. **Random**: a stateless hash of (x, y, seed) under a probability. Used for rare things: chests 0.0008 to 0.0025, rare
   items 0.001, fossils 0.0005, hazard spikes under ceilings 0.04 to 0.16 by depth, ore rocks 0.015, the biome's set
   pieces 0.3 (one per surface spot that passes), encounters 0.006.
2. **Periodic**: three noises. A **density noise** (octaves, a period) must be above zero; then the spot must fall on a
   **spacing grid**: (x + offset + a spacing noise) modulo the spacing is zero; the spacing noise wobbles by "modulus
   variance". Then, of the item's variants, the one whose own **type noise** (period "type period") is highest at that x
   wins, so variants come in patches. The shipped settings:

| Name | Spacing (± wobble) | Density period / offset | Type period | Used for |
|---|---|---|---|---|
| dense large | 8 ± 4 | 30 / +0.5 | 20 | trees |
| dense medium | 3 ± 1 | 30 / +0.4 | 20 | bushes |
| dense small | 1 ± 0 | 20 / +0.3 | 16 | grass and small flowers |
| scattered small | 5 ± 8 | 20 / +0.3 | 16 | underground flowers |
| scattered large | 9 ± 8 | 20 / +0.3 | 16 | sparse trees |
| moderate clumps | 6 ± 4 | 10 / −0.1 | 10 | |
| rare clumpy small / large | 4 ± 3 / 8 ± 4 | 10 / −0.3 / −0.4 | 10 | |
| surface crops | 8 ± 4 | 10 / −0.4 | 10 | wild crops |
| set-piece terrain features | 180 | 45 / +0.1 | 40 | big terrain shapes |

The density offset is the knob: +0.5 means "nearly everywhere along the grid", −0.4 "only in a few patches". The spacing
grid keeps trees from clumping into each other in a way plain random cannot.

## 3.2 How a tree is assembled

A tree is **a stem kit and a foliage kit**, picked from two lists per biome (a forest biome: 13 stems, 14 foliages; 124
stem kits and 102 foliage kits in all). A stem kit is pictures in five named sections:

| Section | Pieces | Rule |
|---|---|---|
| base | 3 | one, at the ground |
| middle (trunk) | 4 | a run of min to max pieces (a birch-like stem: 3-7), each one of the 4 |
| branch | 3 | on the trunk pieces, by chance, never closer than a set spacing (40 px), alternating sides; a kit may force them |
| crown | 3 | one on top |

Each piece carries an **attachment**: where it sits relative to the joint below (bx, by) and where the next piece joins
it (x, y). The foliage kit has the same section names (crown leaves, branch leaves, trunk and base leaves) and its pieces
sit on the stem piece of the same number; the two kits must share a "shape" family (a forest kind cannot take a pine
crown). Stems carry their wood drop, health and sounds; foliage its sapling drop and leaf particles; both are
hue-shifted by the planet: **stems ±15°, foliage ±180°**. So a world's forest is one tree design in one colour, and the
next world over the same biome may have pink pine-like crowns on twisted trunks.

**Variety per planet, sameness within it.** A placeable carries "variants": how many different results to roll for this
planet (1 almost everywhere). The biome's stream rolls them once: for a tree, a stem from the list, a foliage from the
list, and the two hue shifts. Every tree on that planet in that biome is then one of those few designs, sized by its own
seed (trunk length, which pieces). That is why a planet feels like a place.

## 3.3 Bushes and grass

- **Bushes** (78 kinds): a list of whole shapes (7 for the common one); 13 kinds add "mods" per shape (hanging berries
  or flowers, or none) drawn on top; the base and mod each hue-shift up to 180°.
- **Grass** (105 kinds): single sprites, picked per spot from the type noise; plus a "grass mod" painted on the ground
  tiles' tops at a density (forest: 0.9 on the surface, 0.5 under ceilings; underground: 0.2 and 0.3).
- **Ceiling plants** (vines, roots) use the same tree machinery hanging down (a stem kit with no foliage).

## 3.4 Everything else that is scattered

The same placeables list carries: capsules and pots (periodic, rare patches), wild crops (each a seed object planted at
a grown stage), treasure boxes (random), status pods, tech chests, and the **set pieces** (5.3). One mechanism places all
of it; only the distribution and the thing placed differ.

## 3.5 Level of detail

A side-on world has none in the 3D sense; distant scenery is the biome's **parallax** layers (pictures per biome, some of
them the planet's own tree kinds in silhouette: foliage kits carry a "parallax" picture), hue-shifted to match.

---------------------------------------------------------------------------------------------------------------------

# 4. Fauna

## 4.1 Bodies from parts

Generated creatures come in **nine body plans**, each a set of part slots. A part is a sprite sheet on the plan's frame
grid (every part of a plan is drawn on the same canvas size and centre, so parts line up without offsets) plus a few
parameters. The plans and their part counts:

| Plan | Slots (count of parts) | Frame | Combinations |
|---|---|---|---|
| large four-legged | legs 18, chest 19, tail 22, head 48 | 64 x 32, 9 x 3 frames | 361,000 |
| small four-legged | legs 18, chest 19, tail 22, head 48 | 64 x 32 | 361,000 |
| large two-legged | arms 5, chest 11, tail 16, head 34 | 42 x 42 | 30,000 |
| small two-legged | arms, chest, tail, head | 42 x 42 | |
| large flier | wings 8, body 10, head 20 | 64 x 64, 5 x 4 | 1,600 |
| small flier | wings, body, head | 32 x 32 | |
| bony bird; small and large fish | their own | | |

**Draw order** is the plan's: a four-legged body draws back legs, chest, tail, head, front legs (z 0-4); a flier back
wings, body, head, front wings. **Animation is shared by the plan**: one animation file (idle, walk 8 frames in 1 s, run
in 0.75 s, a charge wind-up, a fire, a jump, hurt) drives whatever parts were picked, because every part sheet has the
same frames in the same places. This is the rig-reuse lesson: **one skeleton and one set of moves per plan; parts are
skins on it.**

**Part parameters** merge by rule. The plan declares, per parameter, how parts combine:

| Parameter | Rule | Effect |
|---|---|---|
| weight, walk, run, jump multipliers | multiply | a stubby leg part gives walk × 0.8 |
| base skills, special skills | merge (union) | |
| projectile source point | override (last wins: the head) | where shots leave the mouth |
| melee attack | override | a bite for a toothy head |

The plan's base numbers (large four-legged, before level): 75 health, touch damage 15 with knockback 20, walk 6, run 14
tiles a second, mass 1.6, notices you at 30 tiles, keeps chasing to 50, gives up 2.5 s after losing sight; capturable
below half health.

## 4.2 Palettes

Every part is painted in the same **12 source colours** (four body tones, four belly tones, four accent tones). A colour
file holds about ten **swap sets**, each mapping the 12 to new colours. There are 18 files: one per biome kind (forest,
desert, jungle, snow, arctic, ice, ocean, toxic, alien, magma, volcanic, savanna, garden, the burnt city...) and a general
one. The biome's spawn profile names its file, so a toxic world's beasts are always in toxic greens and purples. One
picture gives 9 to 13 looks per biome, 218 swap sets in all.

## 4.3 Skills

A plan has **base skills** every member uses (four-legged: charge and pounce; fliers: swoop) and a **skill count** of
special skills (1) chosen from a list of about **40 ranged attacks** (acid spit, fireball, ice blast, beam burst, gas
belch, bone rain, gravity ball, rolling rock, seed spit, sonic wave, shard spray, ink spray...). An older table tied each
head to one attack; in this build that table is switched off and the special skill is drawn from the plan's list, so a
head no longer predicts the attack. Each skill is a small file of behaviour actions added to the creature's behaviour
tree (wind-up, fire, cool-down).

## 4.4 Levels

A creature's level is the world's threat level. Health and damage multiply (`CREATURES_AND_BOSSES_NOTES.md` 1.1 has the
table): health 0.45 at level 1 to 4.2 at 6 and 9.9 at 10; damage 1 to 12.25 to 30.25, growing as ((level + 1) / 2)².
Space creatures have their own gentler-then-steeper curves (health 1 to 12 over levels 1-7, damage 1 to 36).

## 4.5 Spawning: who lives here, and how many

**Who lives here** is fixed per planet by the biome's **spawn profile**: groups that each "select N from a pool". A forest:

| Group | Select | From |
|---|---|---|
| hand-made creatures | 1 | 8 kinds at equal weight |
| a bird critter set | 1 | 3 colourings |
| generated hunters by day | 1 | aggressive small four- or two-legged |
| night horrors | 3 | aggressive small flier, large two-legged, large four-legged, all night only |
| generated ground animals | 2 | passive small four- or two-legged, day |
| generated fliers | 2 | passive small fliers, day |
| critters | 4 | 9 kinds (birds, squirrels, snails, mice, owls, fireflies, fish...) |

Each selected entry is a **spawn type** (288 in all) with: a body plan (or a hand-made kind), "aggressive" or not, where
(surface, underground, air, liquid, ceiling; region: all, enclosed, exposed), when (day, night, all), a spawn chance per
cell (most 0.02; rare 0.001; dense flocks 0.08-0.3) and a group size for some. **Each spawn type has its own seed number**
(numbered in load order unless set). The creature's seed is the world seed mixed with that number, so a planet's "night
horror 1" is one particular body with one palette swap and one skill, every night, forever; the next planet's is another.

**How many.** The spawner cuts the area round each player into **8 x 8 tile cells**, classifies each (enough air: 40
tiles; exposed: 30; near the surface: 6 within 2 tiles; near a ceiling: 6; enough liquid: 20) and rolls each spawn type's
chance in matching cells. Cells live 30 s; only cells inside the player's window plus a 32-tile border are active; day
spawns need a light level of 0.2. No per-world cap appears in the data: density comes from the per-cell chances.

## 4.6 Drops

A generated land creature: 20 % nothing, 80 % one roll of the generated-creature pool (money, alien meat, rarely a treasure
roll) or leather; killed with a bow, the hunting pool instead (CREATURES 1.1).

---------------------------------------------------------------------------------------------------------------------

# 5. Structures

## 5.1 Dungeons: hand-made parts joined by connectors

All buildings, villages, ruins, ships in space and stations are **dungeons**: 236 definitions. A definition is:
- **metadata**: the anchor parts (one is picked to start: an entrance), gravity, **max parts** (100 for 101 of them, 1 for
  70 single-piece ones, 15 for 21, 4 to 65 for the rest), **max radius** (unlimited for 191, 2,000 for 35), free space to
  keep above the surface;
- a **tile key** mapping each colour of a part picture to brushes;
- **parts**: each a hand-made picture (1,157 image parts) or a tile map (3,122 map parts), with rules.

**Connectors** are marked in the part pictures by special colours at their edges (an entrance colour and three alternate
colours). Building is a breadth-first growth: place the anchor; for every open connector, shuffle the parts that have a
matching connector facing the other way, try each in turn against the rules and the world, place the first that fits,
queue its new connectors; stop at max parts or max radius.

**Rules** (counts over all definitions): max spawn count of a part (1,939), do not combine with these parts (1,742; one
entrance only), ignore the part maximum (1,525), allow overdrawing (720), do not connect to these parts (583), and the
**world-gen tests** "must contain air (foreground / background)" and "must contain solid background" (49 each: a ruin's
upper floors must stand in open air, its cellar in rock).

**Brushes** (what a pixel becomes): clear (7,213), wire (477), **surface** (413: the planet's own surface block, or its
sub-block 1 or 2), NPC (200), stagehand (66), random (26), **biome tree** and **biome items** (16 each: grow this
planet's own tree or scatter its own placeables here), player start (14), liquid, object. The surface and biome brushes
are why a ruin on a pink jungle world is built of pink jungle rock with that world's trees in its courtyard: **the
structure is hand-made, its materials are the planet's**.

## 5.2 Placement

- **Big dungeons**: the planet kind lists dungeons by weight (a forest world: 23 kinds, some weighted 4); the layer has a
  count range by size (very small and small 1, medium 1-2, large 2-3; a garden world always 2: a natural cave and a gate).
  They are spaced evenly round the wrap, each moved up to ±500 tiles, and placed at the surface (or in the layer they
  belong to) before any sector is made.
- **Small set pieces** ("microdungeons"): placeables in the biome lists (3.4), so they follow the same distributions:
  abstract terrain features (platforms, loops, spikes, rods: periodic, spacing 8, density period 200), each biome's own
  set (random 0.3 at a candidate spot), rare encounters (random 0.006 on the surface, 0.001 underground), underground
  challenge rooms (0.005).

## 5.3 Space encounters

The anomalies and ships in a system (1.5) are dungeons in **instance worlds** made when entered; the pool decides which
one appears, and the dungeon's random parts decide its layout.

---------------------------------------------------------------------------------------------------------------------

# 6. Ships, the mech and the weapon builder

## 6.1 The player's ship: hand-made tiers that grow in place

The ship is **not** procedural. Each player species has **9 hand-made tiers** (0, the wreck, to 8). A tier is a picture of
blocks (a colour key maps pixel colours to foreground and background blocks and to special spots: the locker, the
pilot's chair, the fuel hatch) plus a lit picture and a structure file listing its abilities:

| Tier | Abilities | Crew |
|---|---|---|
| 0, 1 | none | 2 |
| 2 | teleport, planet travel | 2 |
| 3 | + system travel | 2 |
| 4 to 8 | the same | 4, 6, 8, 10, 12 |

Upgrading swaps the block picture under the player's things (what they built is kept). From tier 3 up, the next tier
needs a licence item; crew size is the gate. All ships share 1,000 fuel, speed 15 and fuel efficiency 0 until upgrades
change them.

## 6.2 The mech: a kit of parts with stats

A small modular vehicle: slots **body, booster, legs, left arm, right arm, horn**. Each part is a hand-made entry with
pictures (front, back, glow layers) and stats (bars clamped 3-7 in the tooltip); arms set energy drain by a function.
Colour is two magic-colour sets (primary, secondary) swapped for the player's chosen palette. The variety is the
**cross product of slots**, not random rolls: a good model for a player-built vehicle.

## 6.3 The weapon builder

Generated weapons are the clearest "item from a seed" in the references. A weapon kind is a template with **ranges**, and a
build script turns (template, level, seed) into an item. Each kind has three templates by rarity: an assault rifle's
common one has no element and DPS 9-10 (price 900), the uncommon and rare ones DPS 9.5-10.5 and an element (990, 1,080).
In order:

1. **Seed**: given, or a random number on first build, then stored on the item.
2. **Profile**: pick one builder profile from the kind's list.
3. **Abilities**: the kind's primary attack; an alt ability picked from a list (an assault rifle: lance, explosive burst,
   grenade launcher).
4. **Element**: one of fire, ice, electric, poison (common weapons stay physical); its overrides merged in (projectile
   type, status on hit, fire sounds), and `<element>` patterns in every string replaced.
5. **Name**: from the kind's name generator (8.1): a brand, a noun and a role, each from a short list (about 8, 47 and
   22 for the rifles).
6. **Stats**: three random factors in 0-1 (fire time, base DPS, energy use), each lerped between the template's range
   (an assault rifle: fire time 0.11-0.18 s, DPS 9.5-10.5, energy 28.5-31.5); projectile count, burst count (2-4), burst
   time and fire type (auto or burst) rolled from their lists; knockback lerped with the fire-time factor.
7. **Level**: damage × the level multiplier (0.5 at level 0, then +0.5 a level: 1.0, 1.5 ... 5.5 at level 10); price
   × the same.
8. **Palette**: one swap set from the weapon colour file (5 sets mapping 6 source colours: three primary, three
   secondary).
9. **Parts**: guns are **butt, middle, barrel**, each one of 20 variants (8,000 shapes per gun kind), laid left to right
   by their picture widths (the muzzle at the end of the last); melee weapons a handle and a blade (broadsword: 35
   handles, 46 blades). Each part's picture is palette-swapped.
10. **Icon and tooltip** built from the same parts and numbers.

Every random choice uses **a stateless hash of (seed, a label)**: "fireTimeFactor", "elementalType", "animationPartbutt"...
So the build is order-independent and re-running it on the stored seed always rebuilds the same weapon. The contact sheet
shows six rolls of seven gun kinds.

---------------------------------------------------------------------------------------------------------------------

# 7. Upgrades, items and loot

## 7.1 Item levels

Loot is built **at the world's threat level** (with a small variance): a chest on a tier-4 world gives level-4 weapons.
The level tables (all straight lines between the points, clamped):

| Level | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 8 | 10 |
|---|---|---|---|---|---|---|---|---|---|
| weapon damage × | 0.5 | 1.0 | 1.5 | 2.0 | 2.5 | 3.0 | 3.5 | 4.5 | 5.5 |
| shield health × | 0.5 | 1.0 | 1.1 | 1.2 | 1.3 | 1.4 | 1.5 | 1.7 | 1.9 |
| armour protection (standard) | 0 | 25 | 45 | 60 | 70 | 75 | 80 | 84 | 86 |
| armour health and energy × (standard) | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 8 | 10 |
| price × | 0.5 | 1.0 | 1.5 | 2.0 | 2.5 | 3.0 | 3.5 | 4.5 | 5.5 |

Armour comes in four "sets" with different curves (one gives 2.5 times the energy, one 1.2 times the power, one twice the
health).

## 7.2 Treasure pools

A pool is a list of level thresholds, each with:
- **fill**: entries always given;
- **pool**: weighted entries, each an item (with a count) or another pool by name (pools nest);
- **pool rounds**: weighted counts of how many times to draw from the pool (a basic chest: 1 round 10 %, 2 40 %, 3 40 %,
  4 10 %);
- allow duplicates or not.

A basic chest fills one valuable roll and one "maybe a weapon" roll, then draws basic treasure 1-4 times; the valuable
pool changes at levels 1.9 and 2.9 (more upgrade modules, augments appear). Chests are placed by the biome (3.4); their
container is picked from a short list (pod, wooden, iron chest); a "minimum level" keeps tech chests off level-0 worlds.

## 7.3 The upgrade path

Not procedural: gear tiers by metal (the ore window), weapon upgrades at a bench paid in an essence that rises per level
(3,750 at level 1 to 15,000 at 10), upgrade modules found in loot, movement techs as fixed items, back-slot augments, the
hazard packs chain (PLANETS_FUEL_TRAVEL 4.1). The procedural part is only that the **loot rolls carry the world's level**,
so going to harder worlds is how better rolls come.

---------------------------------------------------------------------------------------------------------------------

# 8. Names, colours, determinism, what is stored

## 8.1 Names

A **patterned name generator** with three modes nested freely:
- **alternatives**: pick one of a list;
- **series**: join the results of each child in order;
- **chain**: a letter chain built from a source list of real names (prefix length 2, end length 2), so it makes new
  names in the source's sound; a profanity filter rejects bad results.

Uses: a weapon's name (brand + noun + role, each a short list), NPC names (per species, from their sources), pet names.
**Systems** are one of 587 weighted star-catalogue-like words (a few listed twice) plus, sometimes, one of 42
suffixes ("cluster", "rim", "expanse"...). **Planets** are the system's name plus a numeral by orbit (I to XII);
**moons** add "- a", "- b".

## 8.2 Colours

- **Blocks and plants**: one hue shift per biome per planet from the biome's options (±30° for a forest; up to ±180° for
  foliage and bushes).
- **Creatures and weapons**: palette swaps of fixed source colours (12 for creatures, 6 for guns), one set per seed.
- **Skies**: one of the biome's sky sets (each: morning, day, evening, night gradients and light colours).
- **From space**: the planet's pictures hue-shifted with its blocks; gas giants anywhere on the wheel.

The lesson: **colour variety is a lookup into hand-picked palettes, never free random RGB.** Every result stays inside
what an artist chose.

## 8.3 How the same seed gives the same thing

| Where | Mechanism |
|---|---|
| chunks | 64-bit hash of a salt string and the chunk index seeds a stream |
| systems, bodies | streams stepped in a fixed order |
| world parameters | the body's 64-bit seed |
| biomes | the world seed mixed with the region and biome |
| every scattered thing | stateless hash of (x, y, seed): order-free, thread-free |
| creatures | world seed mixed with the spawn type's own number |
| items | a seed stored on the item; every choice a hash of (seed, label) |

## 8.4 What is stored and what is regenerated

| Thing | Stored? |
|---|---|
| the universe, systems, planets' parameters | no: regenerated; a cache file only saves time |
| system objects (stations, visitors) | the system's state is saved (which visitors are where) |
| a visited world | yes: every generated sector, then edits |
| dungeons | made once at world creation, then part of the saved sectors |
| creatures | not saved (spawned per cell); the spawn type's seed rebuilds the same kinds |
| items | the item's seed and parameters, rebuilt by the builder on load |
| the player's ship | the tier and the player's blocks |

---------------------------------------------------------------------------------------------------------------------

# 9. What ours needs

DokuQuest is 3D, low-poly and block-built, so these are the side-on reference's lessons turned into our terms. The
voxel-space notes end with the same eight points from the other reference; the plans agree and should be built once.
"Have" lists what our engine already has (read: `src/sim/system_model.h`, `src/gen/space_systems.cpp`,
`src/gen/planet_gen.cpp`, `data/space/archetypes.json`, `tools/port/starting_system.py`, `tools/port/space_creatures.py`,
`src/assets/creature_lowpoly_kit.h`, `src/assets/item_lowpoly_kit.h`, `src/render/mesh_plants.cpp`, the universe design
`docs/superpowers/specs/2026-12-01-universe-design.md`).

## 9.1 Galaxy, systems, planets, moons, space places

**Need.** A seed chain like 0: region key → system stream → body seeds → planet card, made on demand and never stored
(the universe design already says so). From this reference take: (a) **star kind by a slow noise read at the system's
place**, cut into bins with one "void" bin, so danger comes in regions you cross; (b) **orbit regions** with a body chance
and weighted body types per region, moons rolled the same way with the parent's odds; (c) **a card from the seed** whose
every field is either a pick from a list or a lerp in a range (our archetypes already work this way); (d) **space visitors
on a timer** (a pool with weights, a spawn interval, a lifetime) next to permanent stations.

**Have.** `system_model.h` (one real model of a system, positions over time), `space_systems.cpp` (six hand-placed far stars,
cards from archetypes with `range`/`rangeInt`/`pick`, syllable names), the universe design (region addressing, star
colours gating drives).

**Build, in order.** (1) The system stream and body seeds keyed by region and index (design step 1). (2) Orbit regions
per star colour in data (a table like 1.3, ours). (3) Planet cards from archetype + seed, every field data. (4) Visitors
in space: a pool and a timer per system, each a hand-made place.

## 9.2 Planet terrain

**Need.** **Terrain kinds as data trees**: our own small node set (flat ground at a height; displacement by noise on each
axis with clamps; mix of two by a slow noise; min/max; ridged; islands; craters; canyons) so a new world kind is a file.
**Regions across the world**, each with its own tree and biome, blended across a seam wobbled by noise (their 80 tiles
is about 40 of our blocks). **Caves** as their own trees (layered tunnels plus worms). **Liquids** by region (a sea level,
cave pools seeded by density, "enclosed" lava). And their streaming lesson: **generate a chunk once, then it is saved
data**; dungeons placed before the chunks they touch.

**Have.** `planet_gen.cpp` already reads a card's `land` (base, amp, scale, detail, craters, canyons, caps, seas, layers,
patches, caves, ores, sky decks, islands, flora) and is deterministic per seed; chunks are generated on workers and saved
when edited; the main world's smooth-terrain generator.

**Build, in order.** (1) Turn `land` into a node tree (keep today's fields as node kinds: they become the first nodes).
(2) Regions: a world-wide region map (primary, secondaries, sub-regions) each with its own land tree and biome, blended at
seams. (3) Cave trees. (4) Liquids per region.

## 9.3 Flora

**Need.** A **placeables list per biome** (grass, bushes, trees, objects, set pieces, chests), each with a mode, a
priority and a **distribution**: a stateless hash under a chance for rare things, and the **spacing-grid + density-noise
+ type-noise** scheme for plants (the best idea here: no clumping, natural patches, variants in groves). Plants as
**kits**: a low-poly trunk kit (base, trunk pieces 3-7, branches with a minimum spacing, crown) and a foliage kit by
family, each piece with a join point; a planet rolls **one or two designs per biome** and a hue shift (trunk small, leaves
large) once, and every plant there is one of them, sized by its own position hash. Bushes: whole shapes plus decorations.

**Have.** `mesh_plants.cpp` (voxel-slab plants from pack pictures), the card's `flora` list (block, on, per, below,
cluster), low-poly item and creature kits to model on.

**Build, in order.** (1) The distribution types (random, periodic) as one module, used by flora first. (2) A low-poly
tree kit: 3 trunk families × 3-4 pieces each, 4 foliage families, join points, matched to the Base pack's bark and leaf
pictures. (3) Per-planet design roll + hue shift. (4) Bushes and ground cover the same way.

## 9.4 Fauna

**Need.** **Body plans with shared rigs and moves**, parts as interchangeable skins on them (four-legged, two-legged,
flier, swimmer, crawler; large and small). Part parameters with merge rules (multiply speeds, union skills, override the
mouth point). **Palette files per biome kind**: every part painted in a fixed set of source colours that a swap set
replaces (we paint in the Base pack's ramps, so a swap set is a ramp swap). Skills: a plan's base moves plus one special
from a list. **Who lives here** fixed per planet by a spawn profile ("select N from pool") and **a per-spawn-type seed
number** mixed with the world seed, so a planet's creatures are the same every visit. Spawning by cells round the player,
classified by air/surface/liquid/ceiling, with a chance per type per cell and a cell lifetime.

**Have.** `creature_lowpoly_kit` (body, head, legs, ears, decals in one style), rigs per species (`sim/creature_rig.h`),
`space_creatures.py` (kin of home creatures tinted per world), `sim/space_life.cpp` spawning from the card's `life`.

**Build, in order.** (1) A creature descriptor (plan + one part per slot + palette swap + skill), its seed from the world
seed and the spawn entry's number. (2) Four plans with shared moves, 6-10 parts per slot to start. (3) Biome palette
files (ramps). (4) Spawn profiles per biome with select-N pools; spawn cells.

## 9.5 Structures

**Need.** **Hand-made parts joined by connectors**, grown breadth-first under rules (max count per part, do-not-combine,
do-not-connect, must stand in air / must stand in rock, max parts, max radius). Above all: **brushes that take the
planet's own materials** (its surface block, its sub-blocks, its trees, its scatter), so one ruin design reads as native
on every world. Placement: a weighted list per planet kind, a count by size, spread round the world; small set pieces as
ordinary placeables.

**Have.** Our village and dungeon generators (`structures_jigsaw_village.cpp`, `proc_rooms.cpp`, `structures_*`), which
already join pieces; block structures are our native form (player-built and villages are blocks by the owner's rule).

**Build, in order.** (1) A "material slot" layer on our structure pieces (surface, sub-block 1, 2, the planet's log, its
plant) filled from the planet's biome. (2) The air/rock tests and per-part rules on our jigsaw. (3) Per-kind weighted
lists and counts on the planet card.

## 9.6 Ships and gear rolled per seed

**Need.** Two lessons. The player's ship grows **by hand-made tiers in place** with abilities and crew size as the gate
(our ship kit's modules are more flexible; keep that). And the **mech's slot kit** is the model for anything the player
assembles: a few slots, hand-made parts with stats, two-colour palettes. For rolled gear, the weapon builder: **template
with ranges + seed → parts, palette, element, name, stat lerps**, every choice a hash of (seed, label).

**Have.** The ship kit and modular corvette (`SHIP_KIT_NOTES.md`, `CORVETTE_PARTS_NOTES.md`, variants by seed), the low-poly
item kit (loft, plate, ball, box, gem).

**Build, in order.** (1) An item builder: a JSON template per gear kind with ranges and part lists, a stored seed, the
hash-per-label choices. (2) Low-poly part kits for the multitool and guns (three slots each, 4-6 pieces per slot first).
(3) Palettes from the Base pack's metal and paint ramps.

## 9.7 Upgrades, items, loot

**Need.** Loot **built at the place's level** (our planets' danger tier), level tables as data (piecewise lines), treasure
pools with fill + weighted nested pools + weighted round counts, chests placed by biome distributions.

**Have.** Chests and loot tables from the classic game; gear-based progression is the owner's rule.

**Build, in order.** (1) Pools in that shape (they can hold our classic loot tables). (2) Level from the planet card into
every roll. (3) Rolled upgrade modules (see the voxel notes 7, which has the better module design).

## 9.8 Names, colours, determinism, storage

**Need.** A name generator with alternatives, series and a letter chain over our own source lists, with a filter;
systems named, planets numbered by orbit, moons lettered. Colour only from hand-made palettes and hue options. The
determinism table of 8.3 as a rule for every system. Store only what players changed and the visited chunks; everything
else is rebuilt from keys.

**Have.** `syllableName` in `space_systems.cpp`; the sky kit's palettes; deterministic cards per seed.

**Build, in order.** (1) One shared seeded-hash helper (hash of seed + label + position) used by every generator.
(2) The name generator. (3) Palette and hue-option files per biome kind.
