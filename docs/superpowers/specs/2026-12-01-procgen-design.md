# Generating everything from a seed, in low-poly (design)

## Intent

The owner (2026-12-01): "we are gonna have to analyse [the open-space reference's] procedural planets and mobs and plants
and everything to see how on the fly generation works for the terrain, flora, fauna and structures, ships and upgrades
and everything, cause ours is gonna eventually have to do the same, meaning we will have to match and make all our
lowpoly versions and implement that for all our systems." The studies are done: docs/research/PROCGEN_OPEN_SPACE_NOTES.md,
PROCGEN_VOXEL_SPACE_NOTES.md, PROCGEN_SIDE_ON_NOTES.md (each ends with "What ours needs"). This design picks from them.
The open-space reference is the model ("like [it]"), with the other two filling gaps.

## The rules underneath (all three references agree)

- A place's address is its seed; nothing about an unvisited place is stored; only edits and states are saved.
- Every generated value is a pick from a hand-made list or a value inside a hand-made range; colours come from hand-made
  palettes, never free random colour.
- Models are trees of parts: slots, variants, child slots. Each slot picks from a hash of the seed and its own path, so
  changing one slot never reshuffles the others.
- Things are scattered by rules (densities, slopes, heights, noise patches, one-per-cell), never placed by hand.

## Decisions (settled by the owner's standing rules; no open questions)

- Other planets' plants, rocks and decor are low-poly props drawn instanced per chunk with LODs; the home world's trees
  stay as they are.
- Alien settlements are block-built (villages are blocks), grown from building sets (growth grammar / tile collapse);
  small places (outposts, wrecks, crashed ships, monuments) are low-poly props and templates.
- Creatures: part trees on shared animated rigs, with correlated pose sliders (body proportions that vary together, so a
  species looks related but not identical) and paint layers from the planet's palettes, by domain (ground, air, cave,
  water) and role; hand-made species are fixed entries in the same format.
- Upgrades, gear, multitools and ships are stored as kind + seed (an upgrade as "template#seed" rolled from its stat
  ranges and curve), rolled on the fly, as the open-space reference does. Wreck-salvaged ship parts roll a variant;
  bought ones are fixed (the owner, for ship parts).
- Rare parts: 1 in 10 unless the data says otherwise.

## The system (build order)

1. **Seeds and part trees** (src/common or src/gen): one seed tree (a child's seed = hash(parent, index, purpose); the
   purpose salts in one header), a seeded stream for made-once things and stateless position hashes for scattered
   things; one part-tree format in data (slots, variants with weights and "rare", child slots, ranges) and one picker,
   used by ships (data/space/ship_modules.json's variants), plants, rocks, creatures, structures and gear.
2. **The planet record**: rolled from data on the system model (src/sim/system_model.h, src/gen/space_systems.cpp,
   archetypes): kind (biome class and sub-type), terrain kind, sea class, flora and creature levels, weather, hazards,
   one pick per palette, resources by the study's rules (the starting system's table is the hand-made case); a
   difficulty field rising toward the galaxy's core; override files for named worlds (Home, the Moon, Rust, Thane,
   Brimstone).
3. **Palettes**: our own palettes made from the Base pack's colours (about 60 kinds × 8–64 swatches), one pick per kind
   per world, so a world's plants, creatures and rocks agree in colour.
4. **Terrain layers** in src/gen/planet_gen.cpp: the existing features as a layer list on the planet record (noise layers,
   scattered shapes, arches, terraces, craters, floating blobs, caves, ore blobs by depth with a dominant tier), our own
   ten terrain kinds scaled to the 256-tall band; the biome grid by temperature and height bands.
5. **Placement**: one module with the three styles (everywhere by density; noise patches with a "type noise" so
   variants come in patches; one cluster per grid cell for fuel crystals and rare finds), per object list: density on
   flat ground and slopes, slope and height limits, scale ranges, LOD distances.
6. **Flora and decor kits on part trees** (the planet-life agent's kits become entries in this format).
7. **Creatures on part trees** with rigs, pose sliders, paint layers, spawn tables by domain and role, caps, elites.
8. **Small places and settlements**: templates for small places; building sets grown for settlements; place regions kept
   virtual until near; material slots filled from the planet.
9. **Upgrades and gear by seed**: "template#seed" modules with stat ranges and curves; loot tables; multitools and ship
   parts by seed; names from word lists and syllables.

Each step is tested (determinism: the same seed gives the same thing; variety: different seeds differ; no unvisited
place stored) and shown with contact sheets in the owner's settings.

## As built (steps 1-5, branch procgen-core)

- **Seeds** `src/common/seeds.h`: `seeds::root(worldSeed)`, `seeds::child(parent, index or label, Purpose::X)` (every
  purpose's salt fixed in one enum), `SeedStream` for things made once, `seeds::at(seed, x, y, z, salt)` for scattered things.
- **Part trees** `src/common/part_tree.h`, data in `data/parts/<family>.json` (format note: `data/parts/_format.json`):
  slots, variants (weight, rare = 0.1, `when` filters, params, ranges, child slots, refs), counted slots; `pickParts(tree,
  seed, {tags, fixed})` picks each slot from hash(seed, its path); `ids()` is what a save keeps.
- **Planet record** `src/gen/planet_record.h`: `rollPlanet(address)` / `planetRecord(key, seed)` (kept in memory, never
  saved); tables in `data/space/planet_kinds.json` (eleven biome kinds with sub-types, weights by star colour, sea, levels,
  weather, hazards, palette rules, ground grids, rock, caves, resource rules); named worlds by override files
  `data/space/worlds/{home,moon,rust,thane,brimstone}.json` (their land stays the card's own, block for block). The six
  near stars' worlds now take their cards from their records (`gen/space_systems.cpp`). `address.force` forces rolls.
- **Palettes** `data/space/palettes.json` (`tools/port/procgen_palettes.py`): 55 kinds, 809 swatches, every ramp from a Base
  pack picture; `record.palette[kind]` (name, ramp, and for grass the colour map's bytes the ground is tinted by).
- **Terrain layers** `src/gen/terrain_layers.h` + `data/space/terrain_kinds.json` (ten kinds): noise layers (patches,
  terraces, ridges, erosion, warp), canyons and trenches, craters, and the 3D layers (shapes: sphere, hemisphere, cone,
  cube, star-shaped lumps, added or cut; arches; floating blobs); `gen/planet_gen.cpp` reads every card through them, with the
  ground by warmth and height bands, the grass tint and tunnels for rolled worlds.
- **Placement** `src/gen/scatter.h`: object lists with the three styles (everywhere, patches with variants in groves, one
  cluster a grid cell), slope, height and ground limits, scale, tilt, lean, LOD distances; `scatterChunk(list, seed, cx, cz,
  scatterGroundOf(generator, seaLevel), out, record.floraDensity)`; each thing has a stable id.
- Tests: `build/test_procgen [seeds parts terrain record placement]`; sheet data: `build/test_procgen sheets <dir>`.
