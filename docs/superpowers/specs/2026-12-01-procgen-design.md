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
