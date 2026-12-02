# How the voxel space game makes everything from a seed

Research notes asked for on 2026-12-01. The owner wants our planets, plants, creatures, structures, ships, upgrades and
everything else made on the fly from a seed, as the references do, in our own low-poly look. These notes take one
reference, **the voxel space game** (a 3D world of cubes, planets you land on, a darkness to cleanse, ships built from
voxels), and go down to the mechanisms: the data shapes, the rules, the tables and their numbers, where the randomness
comes from and how the same seed always gives the same thing. The sister file `PROCGEN_SIDE_ON_NOTES.md` does the same
for the side-on space sandbox; another agent covers the open-space reference.

Nothing was copied: no code, data, text or art. The reference's own names for its stars, creatures, places and items are
left out; the numbers are theirs, the words are ours.

They build on, and do not repeat:
- `SPACE_IDEAS.md` 2.1-2.2 (a baked galaxy table, a few planet templates, the climate grid re-dressed per theme) and
  `PLANETS_FUEL_TRAVEL_NOTES.md` 3.3 and 4.2 (the world record, the nine themes, the ore groups by height): the "what".
- `CREATURES_AND_BOSSES_NOTES.md` 1.2 (the bone-chain body generator, size variants, health from size, brains): here the
  descriptor itself, the spawn rules and numbers.

**What was read.** The game's content is text: `data/configs/` (worlds, worldbiomes, biomes, voxeldistributions, voxels,
scatter, saplings, animals, critters, aitemplates, ships, blueprints, components, gear, items, proxies, randomsets,
house_structures, house_combis, house_walls, house_binvox), `data/locations/` (voxel templates of places), `data/trees/`
(630 tree templates), `data/models/structures/` (building templates), and the galaxy, a small database in `data/db/`
(read with a copy, in scratch). Its engine has no symbols, so the decompiled code was searched by its strings and its
config field names: the world config's fields and serialiser, the **planet-from-seed function** (the one the planet editor's
"Planet Seed" box and "Randomize" button call), the **height-map randomiser** it calls, the world-biome set fields, and the
gameplay constants (creature caps, elite odds, station limits) from their constructors. Where a number below comes from
that code rather than the data, it says so; those readings are of optimised code and may be a step off in places.

**Contact sheets** (scratch, study only; not in the repo):
- `/tmp/claude-1000/-home-matt/690a6a81-201c-46e0-9360-6c2d74bb8dc1/scratchpad/procgen/voxel_sideon/voxel_galaxy_table.png`
  — the baked galaxy, top view: content level and corruption rising toward the core; the progression order.
- `/tmp/claude-1000/-home-matt/690a6a81-201c-46e0-9360-6c2d74bb8dc1/scratchpad/procgen/voxel_sideon/voxel_trees_templates_by_theme.png`
  — tree templates by theme, all six growth stages, in their role colours (trunk brown, leaf green, fruit other).
- `/tmp/claude-1000/-home-matt/690a6a81-201c-46e0-9360-6c2d74bb8dc1/scratchpad/procgen/voxel_sideon/voxel_poi_templates_by_theme.png`
  — the smallest point-of-interest buildings of each theme, rendered from their voxel templates (colours keyed by voxel
  type only).
- `/tmp/claude-1000/-home-matt/690a6a81-201c-46e0-9360-6c2d74bb8dc1/scratchpad/procgen/voxel_sideon/voxel_creature_descriptor_tree.png`
  (and `.txt`) — the creature body descriptor as a part tree, every field with its range over all 391 descriptors.
- The scripts: `/tmp/claude-1000/-home-matt/690a6a81-201c-46e0-9360-6c2d74bb8dc1/scratchpad/procgen/voxel_sideon/tools/`
  (an isometric voxel renderer, a reader for its run-length voxel templates, the descriptor walker).

**Units.** One voxel is about one of our blocks. Their player has 100 health (ours 20). Temperatures in °C.

---------------------------------------------------------------------------------------------------------------------

## Contents

0. The seed chain, in one picture
1. The galaxy, systems, planets; things in space
2. Planet terrain: the planet roll, the height map, caves, climate and biomes, rock and ore, water, streaming
3. Flora: tree templates, the forest noise, scatter by surface block, grass
4. Fauna: the body descriptor, size variants, where creatures live, how many, brains
5. Structures: voxel templates, theme building sets, the house generator, per-planet places, regions
6. Ships: voxel hulls, blueprints and slots, components, stations
7. Upgrades and items: attribute operations, mods, pre-rolled gear, loot sets
8. Names, colours, determinism, what is stored
9. What ours needs (for each of 1-8)

---------------------------------------------------------------------------------------------------------------------

# 0. The seed chain, in one picture

This reference mixes **baked tables** with **seeded rolls**, and that mix is its lesson.

```
the galaxy table (shipped, fixed): 512 stars in 64 clusters, 1,477 planets
  per star: place, colour, cluster, progression order, seed, corruption, lawlessness, tech range, content range
  per planet: orbit slot, seed, has the system's temple, tech level, lawlessness, corruption, corruptors, cores
     └─ planet seed (32-bit) ─ a small generator (multiply-add state, shift-xor output)
          ├─ theme: one of 9 biome sets (earth, crystal, majestic, ocean, barren, scorched, fungal, slime, alien)
          ├─ atmosphere: one of 18 looks
          └─ the land recipe: 16 height-map waves, the caves, the ore noise, the climate, the forest noise,
             the water level and colours, the palette shift  (and the theme's "form": wet, dry or alien)
     a hand-made world file replaces the roll for 18 named worlds (the start, the story)
          └─ every voxel column: height from the waves; the biome from temperature x height band;
             surface and under-surface voxels from the biome; rock and ore by height band from the theme
               └─ the surface voxel names its scatter set; the forest noise and temperature pick trees
creatures: a fixed list of 499 kinds; who appears is a match of each kind's four climate axes to the spot
places:    voxel templates (ruins, outposts, temples) dropped into a fixed number of regions per planet
gear:      a fixed list of pre-rolled variants (a base item + 2-3 upgrade mods), handed out by loot sets
```

---------------------------------------------------------------------------------------------------------------------

# 1. The galaxy, systems, planets; things in space

## 1.1 A baked galaxy

The galaxy ships as a two-table database: **512 stars** and **1,477 planets**. Nothing about where stars are is rolled at
run time.

| Star column | Range | Notes |
|---|---|---|
| position | a cube about ±4.8 × 10⁸ units each way | the map's unit is 1.5 × 10⁸; nearest neighbour 0.07-0.97 units, 0.52 on average |
| colour | 7 kinds (counts 36, 54, 130, 127, 92, 37, 36) | a bell: the middle kinds are common |
| cluster | 64 clusters of exactly 8 stars | a cluster is 1.5-2.4 units across |
| order | 0-511 | the progression order, cluster by cluster |
| seed | consecutive numbers (star *n* has base + *n*) | |
| corruption | 0-1 | **rises toward the core**: 0.33 at the rim, 0.8 near the middle |
| lawlessness | 0-1 | about 0.5 everywhere (pirate presence) |
| tech level | a start and an end, 0-7 | 128 stars are 0-0; a few reach 7 |
| content level | a start and an end, 1-100 | **rises toward the core**: about 40 at the rim, 90 at the centre |

| Planet column | Range | Notes |
|---|---|---|
| parent star, slot | 1-5 planets a star (112, 111, 101, 100, 88 stars with 1..5) | orbit distance = 0.028 × slot |
| seed | from the star's: each slot's seed a fixed step below the last | |
| temple | exactly one planet of every system has the system's temple | 512 of 1,477 |
| tech level | 0-7 (622 at 0, 8 at 7) | the gear needed |
| lawlessness, corruption | 0-1; corruption in sixteenths | |
| corruptors | 0-6 | darkness sources to destroy |
| cores | 0-10 | darkness cores to collect |

The contact sheet shows it: **difficulty is laid over the map as a gradient toward the core**, not scattered. Game
constants say the galaxy builder placed **29 big temples and 29 portals to a hub world**, and two more (a tech-level range
of 4 and a content-level range of 5) bound what is generated round the player's own level.

## 1.2 A planet from its seed

The game makes a planet's world record from the planet's seed with one function (read from the code; the planet
editor's "Planet Seed" box calls the same one). It runs a small 32-bit generator (state × 747,796,405 +
2,891,336,453; the output shifted and multiplied before use): two draws from the planet's number make a 64-bit world
seed (a zero seed gets a random one), and from that it draws, in order:

1. **Theme**: one of the 9 biome sets, uniformly (unless a hand-made world names one).
2. **The land recipe** (2.2), given the theme's **form**:

| Form | Themes | Water | Forest cut-off (higher = fewer trees) |
|---|---|---|---|
| wet (0) | earth, crystal, majestic, ocean, fungal | as rolled, clamped to 4..76 (a "no sea" roll becomes a puddle level) | 0.3-0.7 |
| dry (1) | barren, scorched | none | 0.5-0.8 |
| alien (2) | slime, alien | as rolled (38 % of worlds none) | 0-0.7 |

3. **Atmosphere**: one of 18 looks (a nineteenth, "corrupted", is set by the story, not rolled). The looks are named by
   gas: earth-like, methane, ammonia, water vapour, alkali, silicate, oil, and a run of catalogue-coded exotic skies.
4. **A three-step trait**, very likely how alien its life is: 0 on every planet whose number divides by 10 (10 %), else
   1 for 30 % and 2 for 70 % of the rest (27 % and 63 % overall).
5. **The older world record** (the noise-module path of 2.2) is rolled in the same pass: ore abundance 0.17-0.27, sea level
   (90 % of worlds −30 to −11, 10 % 0 to 29), the side 4,096, a height offset of 55, a biome blend of 9, 3-7 relief
   kinds, and every noise module's type, frequency and octaves.

The theme also brings a count of **point-of-interest regions** (2.7, 5.4): fungal and ocean 200, earth, barren and scorched
150, crystal and majestic 120, alien 100, slime 40.

**18 hand-made worlds** (the start, the story's worlds; plus a test world) are full world files that replace the
roll. Read side by side, they show what the generator produces (they were clearly rolled and then tuned): ore abundance
0.17-0.25, difficulty 1-5 (a real number), equator temperature −25 to +30 °C, the pole drop, sea level, a list of world
entities (5.4).

## 1.3 Things in space

- **Stations and bases** in space are voxel templates (5.1): stations of several sizes, a pirate hideout, a pirate
  mothership, a space city.
- **Asteroids** are small voxel bodies round planets; a small one holds ore 30 % of the time (a constant).
- **Player stations**: a 128 × 128 × 128 voxel volume each, at most 3 per player and 8 per system (200 child objects),
  at least 300 from another station, 2,000 from a planet, 3,500 from enemies, within 250,000 of the star. These are the
  only space places players make.

---------------------------------------------------------------------------------------------------------------------

# 2. Planet terrain

## 2.1 Shape and size

A planet's land is **one 4,096 × 4,096 voxel map that tiles**: every height-map wave has whole-number repeat counts across
the map (2.2), so the east edge meets the west and the north the south. The column is **256 voxels tall** (the rock
tables run 0-256; a mountain biome tops out at 150). Sea level is a voxel height (76 at most).

## 2.2 The height map: 16 waves

The newer terrain (the one the planet roll fills) is a **sum of 16 noise waves**, each:

| Field | Meaning | Rolled as (from the code) |
|---|---|---|
| function | Perlin, value, billow, ridged-multi, ridged-value, cellular or simplex | one of 7 |
| weight | how much it adds | 1-7 for the main waves, **divided by its place in its group** (1, 1/2, 1/3...); ¼ chance negative; 0.25-2 for the four "detail" waves |
| scale, offset | a remap of the wave's output | 255 and 0, or mirrored |
| octaves | | 1-8 |
| repeat (x, y) | how many times it tiles across the map | the main waves step up with their index, so later ones are finer; a few repeats each way |

The waves come in **four groups** (4, 3, 3 and 3 main waves, each group followed by one detail wave): a group is a
coarse-to-fine stack whose weights fall off, so each group is one "landform" and the four mix. The sum is then mapped to
a height by an **offset and a scale** (shipped rolled worlds: offset about 60-90, scale about 130-190; two hand-made
worlds go outside) and one of two **mix formulas**. A fixed "height noise" triple (about 1,362, 2,309 and 0.016 in the
roll; tuned per hand-made world) adds one more slow layer.

The older terrain path (still in every world file) is a classic noise-module graph: plains, mountains, a second plains
(billow) and a second mountains (ridged), each a typed noise module (type, frequency, lacunarity, persistence, octaves,
seed, scale, bias), chosen between by three **select** modules with bounds and fall-offs (the master select between
plains and mountains, two set selects inside), plus a river noise (dig where it passes 0.99, 10 deep, only below 75), a
height factor, snow above 40. The world files roll the **type of each module** too (perlin, billow, ridged, cellular,
voronoi), which is why their counts differ world to world.

The lesson: **terrain variety from a fixed recipe of rolled layers**, not from different code per world. Sixteen waves
with seven functions and four groups give a wide range of worlds from one generator.

## 2.3 Caves

A 3D noise with its own recipe:

| Field | Rolled as | Shipped worlds |
|---|---|---|
| function | one of 7; each adjusts the threshold its own way | 0-5 seen |
| scale, offset | 255/0 (128/128 for two functions) | |
| octaves | 2-4 | 2-4 |
| repeats (x, y, z) | 128-1,024 across, 16-64 up | 128-955, 5-63 |
| top | a random 0-24 plus the sea (or 48 if lower) | 0-150 |
| threshold | 0-1, reshaped by the function (e.g. ×0.3 + 0.45) | 0-0.71 |

Caves run under a ceiling ("top") a little above sea level, so the surface is rarely holed except where a cave meets a
slope. Underwater caves are a separate switch in the editor.

## 2.4 Climate and biomes

Temperature at a column:

> start temperature + equator rise × (closeness to the equator line of the map) + pole drop × (closeness to the poles) +
> a random rise + altitude drop × (height above the biome start)

| Field | Rolled as (code) | Shipped worlds |
|---|---|---|
| biome start (the height where cooling begins) | 64 | 5-65 |
| equator rise | +15 to +25 | +15 to +46 |
| pole drop | −120 to −40 | −118 to +20 |
| random rise | 16 | 0-150 |
| altitude drop | −110 | −180 to −10 |

The **biome** is a lookup in the theme's table by **temperature band × height band**. Every theme uses the same grid:

| Height band | −50..−10 °C | −10..0 | 0..10 | 10..20 | 20..30 | 30..40 | 40+ |
|---|---|---|---|---|---|---|---|
| mountains (70-150) | arctic | tundra | taiga | temperate | tropical | savanna | desert |
| hills (30-70) | arctic | tundra | taiga | temperate | tropical | savanna | desert |
| plains (0-30) | arctic | tundra | taiga | temperate | tropical | savanna | desert |
| lake (below 0) | arctic | tundra | taiga | temperate | tropical | savanna | desert |

That is 28 biomes for a wet theme; the dry themes (barren, scorched) drop the lakes (their plains reach all the way down)
and merge the two coldest bands (18); slime merges the two coldest bands only (24). A biome is thin data: **a surface voxel and an under-surface voxel** (each a weighted
list), a height scale and bias (a hill biome: ×0.25, +3), a map colour. All the life of a biome comes from elsewhere
(the surface voxel's scatter, the trees' temperature ranges, the creatures' axes), which is why one climate grid can be
re-dressed nine ways: **the theme swaps the voxels, the climate stays.** Biome edges blend over 9 voxels.

## 2.5 Rock and ore

Below the biome's surface, the **theme's rock table** by height band (PLANETS_FUEL_TRAVEL 4.2 has the earth table: eight
bands, each a weighted rock mix and a weighted ore list with a vein size). The ore placement noise is rolled per planet:
frequency (1,000-3,000, 25-150, 2,000-4,000 per axis), jitter 0.02-0.1, cut-off 2-8 (shipped: 0.6-8), and the world's
ore abundance (0.17-0.27). Two constants shape a planet's ore: the **dominant ore tier** is multiplied by 4 and the
**suppressed tiers divided by 3**, so each planet is rich in one tier. A tool mines at most one tier above its own, at a
time penalty (constants of 4.8, and 8 for the creature-tier penalty).

## 2.6 Water and colour

- **Sea level**: 38 % of rolled worlds have no sea; of the rest, 62 % a sea at 66-76, the others a puddle level of 4
  (then the form adjusts, 1.2).
- **Water colour**: a shallow and a deep colour, each a base (shallow 0.15, 0.45, 0.5; deep 0.11, 0.21, 0.32) with every
  channel multiplied by 0.25-2, then sorted so **red is never the strongest channel** (water stays blue-green; hand-made
  worlds override it for lava seas). Underwater fog 0.02-0.05, ripple strength 0.4-0.7.
- **Palette**: a hue step (0-10), a span (1-3), a saturation step (1-3) and a palette seed recolour the voxel textures
  of the whole planet, within a fixed set of ramps.

## 2.7 Streaming and editing

The planet is cut into fixed cubic volumes (the code's masks point at 64- and 128-voxel blocks) generated, meshed and
lit on demand round the player. **Only edited volumes are saved**, as a dictionary from volume index to that volume's
data, with a saved height summary per volume; edits travel to other players as volume deltas. Points of interest and
creatures are "virtual" entries on a grid and in a quad-tree until a player comes near, then made real (5.4, 4.4).

---------------------------------------------------------------------------------------------------------------------

# 3. Flora

## 3.1 Trees: hand-made templates, grown in six stages

There is **no tree algorithm**. Each tree kind (a "sapling", 110 of them) lists **six voxel templates** (630 small voxel
point lists, made in a voxel editor), one per growth stage, picked with weights 6, 5, 4, 3, 2, 1 (young trees commonest).
A template is coloured in **role colours** (trunk, leaves, fruit) that the sapling maps to the theme's voxels:

| Theme | Kinds | Temperature ranges (examples) |
|---|---|---|
| earth | 17 (acacia-, apple-, birch-, fir-, maple-, oak-, palm-like...) | fir −40..−8, oak 8..12, birch 12..18, maple 18..26, acacia 30..35, cactus 38..43 |
| majestic | 17 | the earth set's templates again, other voxels and shifted ranges |
| crystal | 12 | crystal spires, cubes, pyramids, needles |
| fungal | 15 | mushroom trees, candy shapes |
| slime | 18 | flower colonies, balls, chalices |
| alien | 18 | eldritch shapes, snakes, spikes |
| ocean | 13 | corals and water trees, by **depth** instead of temperature (−500..−100 deepest) |

A tree grows where **the forest noise** is past the planet's cut-off (forest function one of 7, 1-2 octaves, frequency
16-143, cut-off 0.17-0.86 in shipped worlds; the form shifts it, 1.2) **and** the column's temperature is inside a
sapling's range. The contact sheet shows the templates: two themes share shapes and differ only in voxels. Saplings are
items too: a player plants one and it climbs the six stages.

## 3.2 Scatter: small props chosen by the surface voxel

Every surface voxel type may name a **scatter set** (12 sets: earth grass, sand, tundra, arctic, coral; fungal grass,
sand, tundra, arctic, coral; barren sand; crystal). A set is a folder of small models, each with a kind and a
distribution weight:

| Set | Kinds (counts) | Weights |
|---|---|---|
| earth grass | flowers 46, mushrooms 22, rocks 10, grass 5 | mostly 1, some 0.5-3 |
| earth tundra | grass 5, flowers 5, mushrooms 5, rocks 10 | 0.1-3 |
| earth coral | corals 10, shells 7, stars 6, snails 4 | 1-3 |
| barren sand | rocks 26, fossils 15 | rocks 10, fossils 0.1-7 |
| crystal | rocks 8 | 1 |

So **flora follows the ground**: whatever biome or theme put a grass voxel on top, that grass brings its own
flowers. Grass blades themselves are a model set per theme (a fall-back to the earth set). A voxel type can also
"grow" or "wither" into another (grass spreading on dirt).

## 3.3 Level of detail

Props and trees are models with a distance split into render levels; voxel terrain has its own distant levels. Small
props are scattered round the player on the fly (they are not saved); trees are voxels in the world.

---------------------------------------------------------------------------------------------------------------------

# 4. Fauna

## 4.1 The body descriptor

Every creature body is a **descriptor** of numbers (391 of them; 499 creature entries use them). The tree (full ranges in
the contact sheet's text file):

```
creature body
├─ bones
│  ├─ structure: four-legged 212, insect 66, bird 58, two-legged 35, fish 20
│  ├─ hip height 0-1.4; has arms (30), has wings (169)
│  ├─ spine        segments 1-18, length, angle, curve, ratio, S-bend
│  ├─ second spine (an upright torso, a long body) segments 0-18
│  ├─ tail         segments 0-16, count 1-16 (a fan of tails), width, fan angle, S-bend, independent
│  ├─ neck         segments 1-12, count 1-4 (several heads), width, fan
│  ├─ head         length, angle, jaw offset, jaw length
│  ├─ trunk        segments 0-12 (a long nose)
│  ├─ back legs, front legs: joint layout (two segments 448 / three bent forward 292 / three bent back 42),
│  │                         place on the spine, angles, three segment ratios, foot and toe length, flip
│  ├─ arms         length, shoulder angles, elbow angle
│  ├─ wings, second wings: segments 0-3, three ratios, length (up to 11.6), resting angle
│  └─ fins
├─ flesh (one per chain): a size along the chain (start, middle, end: across and up, and a shape curve),
│  spikes (rows 0-5; chains carrying them: plates 128, short spikes 50, long spikes 28), tail fins, a box (a shell),
│  head: size, eyes (side 204 / front 184 / top 3; size, place), horns (102: place, size, ratio, bend, twist,
│        0-12 segments), ears (126), jaws top and bottom (1-16 segments), legs and arms (thickness, toes)
└─ skin: 11 base colours, two pattern layers (spots or none), a texture (fur short or long, 7 reptile scales, snake,
         fish, hard skin, none), an eye pattern (10 kinds) and colour, bare feet
```

A body is built procedurally from this: every chain becomes a run of segments along a curve; flesh is swept along each
chain by its size curve; spikes, horns, ears and fins are generated along it; the skin is painted from the base
colours and the pattern/texture layers. **One animator per structure** drives every body of that structure (walk cycles
from the leg layout, wing beats, a stiff or bending spine), so 391 bodies need five rigs' worth of motion.

Two things the descriptor does that a parts kit cannot: **counts** (a fan of 16 tails, four necks, 18 spine segments)
and **continuous shape** (every length and bend a number), so variety is smooth rather than combinatorial.

## 4.2 Kinds and size variants

A creature entry ties a body to its game numbers: a display name, a brain (4.4), a loot set, scale, mass, life, walk
and run speed, turning speed, flags (grounded, flying, under water, burrows, swarm, charges, jumps to attack), kill
experience, and its **climate axes** (4.3). Most kinds come as **a base and three smaller variants**: the same descriptor
with small shape changes and a recolour, the scale stepping down (e.g. 1.76 → 1.38 → ... ) and life with it (46 → 41 →
...), each named with a size prefix ("small", "smaller", "tiny" in their naming). Scale ranges 0.23 to 29.

**Elites**: 10 % of spawns are elite: twice the life, twice the damage, drawn twice as big (with a minimum-scale setting
of 5).

## 4.3 Where they live: four climate axes

Each kind lists one or more "valid biome" entries, each four values from LOW, MED, HIGH or their unions:

| Axis | What it measures | Top of the scale (a constant) | Kinds by setting |
|---|---|---|---|
| temperature | the column's temperature | 40 °C | med-and-high 140, med 120, all 83, high 60, low 32 |
| ridge | how rough the ground is | 20 | low-and-med 202, all 132, low 52 |
| forest | how dense the structures/trees are | 20 | all 207, low 142, low-and-med 61 |
| alien-ness | the planet's alien level | — | low 140, med 112, high 91, low-and-med 91 |

Under-water kinds use two depth tiers (16 and 8 voxels). So the same rolling plain holds deer-like animals on a low-alien
world and many-legged things on a high one, with no per-planet list: **who lives here is a query of the place's numbers
against every kind's axes.**

## 4.4 How many, and the brains

| Constant | Value |
|---|---|
| live creatures at most | 50 |
| of which spawned at random | 32 |
| creatures generated per spawn patch | 1 |
| spawn safety distance | 200 (round protected spots) |
| elite chance | 10 % |
| creature from a meteor impact | 40 % |
| darkness entities per planet | at most 4 at a time |

Spawn spots are a **quad-tree of spawn locations** made as areas load; some are kept in the save ("persistent" spawn
locations) so a nest or a guarded place comes back.

Brains are **templates of a handful of numbers** (57 files): reaction time, decision rate, how long a scare lasts, the
distance it notices and forgets you, patrol speed, whether it fights back, evasion. By use: fleeing 164, melee 122,
fleeing birds 32, plain 23, insects 20, uncaring 19, fleeing swimmers 15, bears 12, swimming melee 11, alien fliers 16,
horned chargers 8, dragons 6, darkness mini-bosses 5, area spitters 5, snipers 5, bats, mosquitoes, felines, plants, rock
creatures, night creatures. On top, 57 kinds carry **custom logic** pieces (bat flight, burrowing, splitting, rolling,
exploding, mimic, electrocute, tentacle, mining, night only, spreading darkness).

## 4.5 Drops

A creature's loot set (7.4's shape). By how many creature kinds use each: fangs 144, a general set 129, feathers 49,
carapace 44, then horns, tusks, scales; each with an elite version; darkness creatures their own small, medium and big
sets.

---------------------------------------------------------------------------------------------------------------------

# 5. Structures

## 5.1 Voxel templates

Every hand-made place is a **voxel template**: a cube of voxels in a run-length format (read for the contact sheet): a
header with the size (a ruin 30³, a castle 178³), then records of five bytes — a **shape byte** (the voxel's sub-shape or
rotation: slopes and corners), a **voxel type** (16 bits), a **colour index** and a **run length**. A template has a side
file listing its **child entities** (chests with a loot set, shrines, NPCs, furniture to generate, quest objects), each
with a position, flags (decor, generate furniture, keep mining off, spawn for online players) and parameters, and its
**surface bounds** (the footprint used to sit it on the ground).

## 5.2 Theme building sets

Each theme has a **building set** naming templates by role, so a theme's villages and ruins have their own look:

| Role | An earth set |
|---|---|
| ruins | 7 (5 full, 2 small) |
| generic (quest) buildings | 3 |
| weapons trader, materials trader | 1 each |
| bank | 1 |
| oblique, stair building, sphere, pyramid, under-water sphere, round tower, centre, ancient columns, quest hub, decor | empty in this set, filled in others |

Plus separate sets for pirates, futuristic landmarks and a generic set; a set may be limited to a temperature range.

## 5.3 The house generator

Towns and outposts are built by a **modular house generator**: a **structure** (layers stacked: each layer a maximum
footprint, a height in voxels, a number of base modules, how far it may grow up, whether it may be a balcony, whether it
gets pillars), a **combination** (which structure, and which **wall set** per level: default, floor, ceiling, north,
south, east, west) and **wall sets** (a default voxel and colour, plus **anchors**: voxels placed at aligned spots of a
wall — bottom, top, left, right — over a span, e.g. a trim line of one metal in one colour along the floor edge). Sixteen
combinations (basic, trade centre, comm centre, storage, labs, town hall, ship dock, tower, housing, offices, platform,
speeder platform, post, stone...). The "housing" combination: a 3-level stack of cube houses (footprints 6, 7, 8, 10, 12;
5 high each, the top 2), glass walls on the top level, basic walls below.

## 5.4 What goes on a planet

**Hand-made worlds** list their places as entities with a type and a position:

| Type | Seen in the 18 worlds |
|---|---|
| outpost (a settlement; or corrupted) | the commonest; size 22-40 |
| a map location (a voxel template: a pirate outpost, a farm, a mansion...) | |
| pirate base (or corrupted) | |
| temple (big or small), ancient ruins, a portal to the hub world | one big temple per system |
| corruption sites, corruption temples, domes, pits, a calamity | the darkness |
| crashed vehicle, broken gun | wrecks |
| ore deposit, ore clump, a tree, a creature, an NPC, an object | |

**Rolled worlds** get theirs from the planet's numbers: the galaxy table gives the temple, the corruptors and cores, the
lawlessness (pirate bases); the theme gives the number of **point-of-interest regions** (40-200: the map is cut into
that many cells, each a candidate for one place from the theme's sets); a dynamic content manager keeps them as
**virtual entries on a grid** and makes them real as a player nears. A constant of 0.4 for "outpost corruption" suggests
outposts are made corrupted past that much darkness.

---------------------------------------------------------------------------------------------------------------------

# 6. Ships

## 6.1 Voxel hulls in classes

73 ship entries, each a **voxel template** (5.1) plus a **class**, a faction and AI tuning (damage, heat, speed,
acceleration and turn scales):

| Class | Count | Factions |
|---|---|---|
| drone | 1 | pirates |
| corvette (small) | 22 | |
| frigate | 20 | |
| dreadnought | 15 | |
| galleon (largest) | 15 | |
| by faction | | pirates 35 (five marks each of corvette, frigate, dreadnought, galleon), generic 26, police 6, ancients 6 |

Pirate ships come in **marks 1-5** per class: the same family in five sizes and strengths (by their numbers, meant to
follow the place's level).

## 6.2 Blueprints, slots and components

A ship the player flies is a **blueprint**: a class, a starting weapon, a number of weapon mounts, and **slots**:

| Slot | Example fitted |
|---|---|
| engine | a mark-2 space engine |
| laser | a mark-2 laser |
| cargo | a mark-3 hold |
| shield | a mark-2 shield |
| warp fuel | (empty) |
| missiles | (empty) |
| chassis | a mark-2 chassis |
| scanner | |
| magnet | (pulls loot in) |

**Components** (126 items) come in marks (batteries 1-6, engines, lasers, shields, chassis...). 54 blueprints cover the
classes from a tiny recon craft to large flagships; the player can capture a blueprint from a ship and build hulls in a
yard by voxels. The starting ship and speeder are named constants; a reward ship and speeder at the end.

**Speeders** (25) are the same idea for the ground.

## 6.3 What is rolled

Nothing about a hull's shape is rolled: hulls are templates. The variety is the **marks** (a fixed ladder per family),
the **components** fitted to slots, and the player's own voxel building.

---------------------------------------------------------------------------------------------------------------------

# 7. Upgrades and items

## 7.1 Gear as attribute operations

Every wearable is a list of **attribute operations**: an attribute, SET or ADD, a value. A mid suit: shield +40, shield
delay 8 s, recharge 20 s, light 26 at 75°, energy 300, armour 0.3, sprint +0.2. A backpack sets cargo rows and columns.
A jetpack sets its power and fuel use. This one shape covers suits, backpacks, jetpacks, scanners, batteries and drones.

## 7.2 Mods: the upgrade modules

Mods are gear too: a slot kind (weapon mod, gear mod) and **one** attribute ADD, in tiers:

| Mod | Adds | Tier 1 → 5 |
|---|---|---|
| weapon damage | damage | +0.1, 0.2, 0.3, 0.4, 0.5 |
| fire rate | rate | +5 ... +25 |
| bullet speed | speed | +5 ... +25 |
| explosion range | range | +0.2 ... +1.0 |
| mining damage | mining | +0.1 ... +0.5 |
| mining yield | yield | +0.1 ... +0.5 |
| tool range | range | +1 ... +5 |
| tool tier | tier | +1, 2, 3 |
| stone damage | | +0.1 ... +0.5 |
| suit shield | shield | +2, 3, 4, 5 |
| suit light | distance | 15, 20, 25, 30 |
| light angle | angle | +2.5 ... +10 |
| jetpack time | | +0.25 ... +1.0 |
| jetpack fuel | | +0.05 ... +0.2 |
| suit armour | armour | +0.01 |
| light damage | against the darkness | +1 |

## 7.3 Pre-rolled variants

The "rolled" gear is **a fixed list of 1,466 variants**, each a base item plus **2 (913) or 3 (553) mods**: backpack tier 1
has 125 variants, tier 4 106; jetpacks 94 down to 57; suits 89 down to 53; each laser pistol 59; rifles and launchers 27.
Loot and traders hand out a variant. So the player sees "a jetpack with fuel +0.1 and time +0.5", and the game never rolls
a number: **the rolling was done once, offline, into a table.** It keeps balance under control and saves nothing per item
but the variant's number.

## 7.4 Loot sets

A loot set: a count range (e.g. 1-4) and entries, each an item with a weight and its own count range. 67 sets: room
kinds in bunkers (bedroom, computer room, dining, farm, gear, money, resources), creature parts (fangs, feathers,
carapace, horns, tusks, scales, each with an elite set), mines by depth (above, depths 1-5), ore tiers 1-3, meteors (8
ores at 20-25 each and 4 gems at 1), pirates by tier 1-7, darkness sources, quests, access cards a-f. The seven pirate
tiers match the seven tech levels, so the place's level presumably picks the tier: **the place, not the dice, sets how
good the loot is.**

---------------------------------------------------------------------------------------------------------------------

# 8. Names, colours, determinism, what is stored

## 8.1 Names

- **Stars** carry hand-picked names in the table; planets are the star's name and slot.
- **Creatures** have made-up scientific names, built from word parts (a base name and size prefixes for the variants).
- **NPCs** may get a random name ("random name" flag): short runs of letters.
- Settlements in hand-made worlds have names in the same letter-run style.

## 8.2 Colours

- **Per planet**: a palette hue step (11 choices), span (1-3), saturation step (1-3) and seed recolour its voxels; water
  shallow and deep colours from a base by channel factors, never red-led; an atmosphere look of 18.
- **Per structure**: voxel colour indices from a short named list (white, light grey, dark grey, orange, vermilion,
  green...) so buildings can be repainted.
- **Per creature**: its skin's base colours; the variants recolour.
- **Per tree**: role colours (trunk, leaves, fruit) mapped to the theme's voxels.

## 8.3 Determinism

| Where | Mechanism |
|---|---|
| the galaxy | a shipped table (positions, levels, seeds) |
| a planet | its seed → one small generator, stepped in a fixed order (theme, recipe, atmosphere) |
| hand-made worlds | a file per world replaces the roll |
| land | noise functions of (x, y, z) and the recipe |
| places | regions of the map by count, from the planet's numbers; virtual until near |
| creatures | the spot's climate numbers queried against each kind's axes |
| gear | a table of pre-rolled variants |

## 8.4 What is stored

| Thing | Stored? |
|---|---|
| galaxy | shipped |
| a planet's recipe | regenerated from its seed (or a world file) |
| terrain | only **edited volumes** (volume index → data, plus a height summary) |
| places | their state (cleansed, looted, owned) and the virtual grid entries realised |
| creatures | not; important spawn spots are saved |
| the planet's darkness state | saved per planet (purified or not) |
| items | the variant's number |
| ships | the blueprint and the voxels |

---------------------------------------------------------------------------------------------------------------------

# 9. What ours needs

DokuQuest is 3D, smooth-terrained, low-poly for everything but player building and villages, and its sky is the real
system. These are this reference's lessons, folded together with the side-on sandbox's (`PROCGEN_SIDE_ON_NOTES.md` 9).
"Have" is what our engine already has (read: `src/sim/system_model.h`, `src/gen/space_systems.cpp`,
`src/gen/planet_gen.cpp`, `data/space/archetypes.json`, `tools/port/starting_system.py`, `tools/port/space_creatures.py`,
`src/assets/creature_lowpoly_kit.h`, `src/assets/item_lowpoly_kit.h`, `src/render/mesh_plants.cpp`, and the universe design
`docs/superpowers/specs/2026-12-01-universe-design.md`).

One rule over everything: **one seeded-hash helper** (seed, label, position → number) and **one small generator**
(seeded stream) in `src/common`, used by every generator below, so host and guests agree without sending anything but
keys. Every field of every generated thing is either a pick from a hand-made list or a lerp inside a hand-made range.

## 9.1 Galaxy, systems, planets, moons, space places

**Need.** Our endless galaxy (the universe design) plus this reference's **difficulty field laid over it**: content
level, corruption (our darkness/rift equivalent), lawlessness and tech level as smooth functions of position (rising
toward the core), read wherever a system is made. Per system: one special place guaranteed (their temple per system: our
fragment trail and shrines). Per planet: a **theme** (from our archetypes), a **form** (wet, dry, strange) that sets
water and plant density, an atmosphere look from a list, and a **count of place regions**. Hand-made overrides for named
worlds (the home system, the six far stars, the shard worlds): a file replaces the roll, exactly as theirs.

**Have.** `system_model.h`, `space_systems.cpp` (cards from archetypes by `range`/`pick`, six hand-placed far stars,
syllable names), the universe design (region keys, star colours gating drives, the fragment trail), `starting_system.py`
(hand-made home system cards).

**Build, in order.** (1) The shared hash and stream (`src/common`). (2) The difficulty field (content level, darkness,
lawlessness by distance to the core) as a function of a system's key. (3) Planet cards from archetype × seed × field,
with form and place-region count. (4) Override files for named worlds (keep today's cards as overrides).

## 9.2 Planet terrain

**Need.** A **terrain recipe rolled per planet** inside our smooth-terrain generator: a few groups of noise layers
(function from a short list, weight falling with each finer layer, octaves, a period that tiles where it must), an offset
and scale to heights, a mix formula; a **cave recipe** (function, octaves, periods, a ceiling just above sea level, a
threshold); an **ore recipe** (frequency, jitter, cut-off) with **one dominant ore tier per planet** (×4) and the others
thinned (÷3); a **climate** (equator rise, pole drop, altitude drop) and a **theme biome grid** (temperature band × height
band → surface and under-surface blocks), so one grid re-dressed per theme gives every world kind; the water level by
form, water colours from a base by channel factors; a palette shift within ramps. Streaming: chunks generated on demand,
**only edited chunks saved** (ours already), places and creatures virtual until near.

**Have.** `planet_gen.cpp` (a card's `land`: noise height with detail, craters, canyons, caps, seas, layers by depth,
patches, caves, ores in veins, sky decks and islands, flora), worker-thread generation, saved edits, the main world's
smooth terrain.

**Build, in order.** (1) A rolled height recipe on the card (layers in groups; our current base/amp/scale/detail become
the first group). (2) The climate fields and the theme biome grid (7 temperature × 4 height bands, data per theme).
(3) Rolled cave and ore recipes with a dominant tier. (4) Water by form; palette shift. (5) Node trees from the side-on
notes (9.2) for the special landforms (craters, canyons, islands) as extra layers.

## 9.3 Flora

**Need.** Two layers, as here: **trees** as hand-made **low-poly templates in growth stages** (6 stages, weights 6..1) in
role colours (trunk, leaf, fruit) mapped to the theme's blocks and paint, each with a temperature range (or depth for sea
plants), placed where a **forest noise** is past the planet's cut-off; and **scatter** chosen **by the surface block**
(grass brings flowers and mushrooms, sand brings shells and fossils, rock brings pebbles), each set a list of small
low-poly props with weights. From the side-on notes: the spacing-grid placement for trees and the per-planet roll of one
or two tree designs per biome with a hue shift. Saplings as items that grow through the stages.

**Have.** `mesh_plants.cpp` (voxel-slab and 3D flowers from the pack), the card's `flora`, low-poly kits for creatures and
items to copy the style from.

**Build, in order.** (1) A low-poly tree kit (trunk families, foliage families) and six growth stages per kind, painted
in the Base pack's bark and leaf ramps. (2) Forest noise + temperature ranges on the theme. (3) Scatter sets keyed by
surface block. (4) Planting and growth.

## 9.4 Fauna

**Need.** Take **both** references: this one's **continuous body descriptor** (bone chains with segment counts, lengths,
bends; flesh sizes along each chain; spikes, horns, ears, fins; skin layers) and **one animator per body structure**;
the side-on one's **part kits** and **palette swaps**. For low-poly, a descriptor whose chains we sweep into faceted
tubes (a few sides, a few rings per segment) with horns and spikes as cones gives endless smooth variety in our style;
a part kit is the fallback for heads and special pieces. Kinds as data with **four climate axes** (temperature,
roughness, cover, strangeness) queried against the spot, size variants (base and three smaller), elites (10 %, ×2),
brains as small number templates plus custom logic pieces. Caps: about 50 live, 32 random.

**Have.** `creature_lowpoly_kit` (bodies, heads, legs, ears, decals in our style), rigs and animation per species
(`sim/creature_rig.h`), `space_creatures.py` (tinted kin), `sim/space_life.cpp` (spawning from the card's `life`), the
creatures notes' 28 species and alien kit.

**Build, in order.** (1) A creature descriptor format (structure, chains, flesh curves, extras, skin from Base-pack ramps)
and a low-poly sweeper for it. (2) Five shared rigs/animators (four-legged, two-legged, bird, insect, fish). (3) Climate
axes on every kind and the spot query; spawn caps; elites. (4) Hand-made species stay as fixed descriptors; generated
kinds are the descriptor rolled inside each structure's ranges per planet.

## 9.5 Structures

**Need.** **Templates by role per theme** (ruins, traders, quest buildings, banks, temples...), each with child entities
(chests with loot sets, shrines, NPCs, furniture) and a footprint; a **modular house generator** (layers, footprints,
heights, wall sets with trim anchors) for settlements; the planet's **place regions** (a count per theme; each region
one place) kept virtual until near; the darkness's places from the difficulty field. From the side-on notes: connector
parts with rules and **material slots filled from the planet**. Blocks are right here: settlements and ruins are block
structures by the owner's rule.

**Have.** Our village and dungeon generators (jigsaw villages, procedural rooms, the classic structures), structure
placement per chunk.

**Build, in order.** (1) Place regions per planet and a virtual place list. (2) A theme building set (role → our
templates) with material slots. (3) The house generator for settlements (our block style, Base pack). (4) Darkness places.

## 9.6 Ships and gear rolled per seed

**Need.** Ships: **hull families in marks** (one design, several sizes and strengths) for NPC ships, **blueprints with
slots** (engine, weapon, cargo, shield, fuel, missiles, chassis, scanner, magnet) holding **components in marks** — our
ship kit's modules fit this exactly; capture a blueprint from a ship. Gear: the side-on weapon builder's template-with-ranges
for shapes and the voxel game's attribute operations for stats (below).

**Have.** The ship kit and modular corvette with variants by seed (`SHIP_KIT_NOTES.md`, `CORVETTE_PARTS_NOTES.md`,
`data/space/ship_modules.json`, `keels.json`), the low-poly item kit.

**Build, in order.** (1) Ship slots and component marks in data. (2) NPC hull families × marks from our modules.
(3) The item builder for tools and weapons (side-on 6.3) on our low-poly item kit.

## 9.7 Upgrades, items, loot

**Need.** **Gear as attribute operations** (SET/ADD per attribute: one format for suits, packs, tools, ship parts), **mods
as one ADD in tiers** (the table in 7.2 is a ready shape: damage, rate, range, mining yield, shield, light, jet time...),
and **pre-rolled variants** (a base + 2-3 mods) generated offline by a script into a table, so balance is reviewable and
an item saves only its variant number. **Loot sets** (count range; entries with weight and count range) picked by the
place's level (tier sets 1-7).

**Have.** Gear-based progression (the owner's rule), the suit and air-pack notes, classic loot tables.

**Build, in order.** (1) The attribute-operation format for our gear. (2) Mod items in tiers. (3) A tool script that
rolls the variant table (idempotent, under `tools/port/`). (4) Loot sets by level.

## 9.8 Names, colours, determinism, storage

**Need.** Names: hand-picked lists for stars near home, generated names elsewhere (the side-on letter chain); creature
names from our own word parts with size prefixes; numbered planets, lettered moons. Colours: palette shifts within ramps
per planet, water colours that stay plausible, a short named colour list for structures, role colours for plants. Storage:
only edits, place states, the darkness state per planet, important spawn spots; everything else rebuilt from keys.

**Have.** Syllable names, the sky kit's palettes, the Base pack's ramps, saved chunk edits.

**Build, in order.** (1) The shared hash/stream (9.1 step 1, once for all). (2) Name generators. (3) Palette and ramp
files per theme. (4) A place-state and planet-state record in the save.

## 9.9 The order across all eight

1. Shared hash and stream; the difficulty field; planet cards with theme and form; override files (9.1).
2. The rolled terrain recipe and the theme biome grid (9.2) — everything else stands on biomes.
3. Distributions (side-on 3.1) and the tree kit with growth stages; scatter by surface block (9.3).
4. The creature descriptor, its low-poly sweeper and five rigs; climate axes and spawning (9.4).
5. Place regions and theme building sets with material slots; the house generator (9.5).
6. Attribute operations, mods, the variant table, loot sets (9.7); the item builder (9.6).
7. Ship slots and component marks; NPC hull families (9.6).
8. Names and palettes throughout (9.8).
