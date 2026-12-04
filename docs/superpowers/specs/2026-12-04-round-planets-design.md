# Round, real planets — design (2026-12-04, for the owner's approval)

The owner: every world (the home world too) is a real, round planet in its solar system; you fly straight down to the
spot you're looking at, walk all the way round, and dig down through its layers. Each planet's size is random from its
seed (moons small, big worlds big), on average between the layered reference's small worlds and the open-space
reference's large ones. The layers are the home world's three: Overworld, Nether, End (no Skylands).
Research notes: ~/Documents/DokuQuest-Smooth/handoff-2026-12-04-round-planets.md.

## How the world is wrapped into a ball: options

**A. A cube wrapped onto a sphere (recommended).** The planet is six square faces of a cube, puffed out to a sphere.
Each face is a grid of our ordinary chunk columns, and a column's "up" is straight out from the planet's centre, so
inside a face everything works as it does now: blocks, building, the 6 m ship grid, structures, villages, caves, the
mesher, saves. The height in a column is the distance from the centre, so the stacked bands become shells: the
Overworld crust on the outside, the Nether below it, the End at the core. The new work is at the twelve seams where two
faces meet (chunks there turn 90 degrees to their neighbour: walking, meshing and generation cross it) and the eight
corners where three meet. With smooth land the seams can be hidden; the cells there are a little stretched (equal-angle
projection keeps it under about 1.3x).

**B. A flat world bent to look round.** The world stays flat and wraps round at its edges, a shader bends it so the
horizon curves, and from space a sphere is drawn. Cheap, but not real: the poles don't exist, flying round a pole
breaks, and from orbit the land under you doesn't match the land you land on. Rejected: the owner asked for real.

**C. A free 3D voxel ball (the layered reference's own way).** No columns: the land is a density field in plain 3D
space and gravity points to the centre. Natural for terrain, but block building can't follow the ground: on the
planet's side every block would stand tilted. Rejected for a block-building game.

## Recommended design (A)
- **Size:** radius from the seed, about 1.5–4 km (home world ~2.5 km: 16 km round). The three layers keep their 256
  blocks each, so the core is never small enough for the faces to pinch.
- **Gravity:** toward the centre; on a face that's straight down a column, so physics, creatures, items and vehicles
  keep working; near seams "down" bends smoothly.
- **Coordinates:** (face, x, z, height) for blocks; positions in space in double precision with a floating origin (the
  open-space reference's planet/space frame switch at 2,000 m; orbit at 1,000 m over the ground; atmosphere effects
  from 500 to 3,000 m).
- **Seeing it from space and flying in:** the planet drawn as a sphere of far-land tiles at levels of detail by
  distance (the references' region LOD radii), finer as you come down, until chunks take over; the land under you from
  orbit is the land you land on.
- **Terrain:** our smooth-land generator per face, its recipe per planet from the open-space reference's 31 terrain
  types (sea level, noise layers, features, caves), its layers' caverns and ore tables per layer (the layered reference:
  surface, crust, mantle, core): ores better and rarer the deeper you go.
- **Saves:** existing flat worlds keep working as they are; round planets are a new world type (new worlds).
- **Multiplayer:** host and guests build the same planet from the seed (no protocol change beyond the face index).

## Milestones
1. One test planet: the cube-sphere chunk layout, seams, gravity to the centre, walk all the way round, dig to the core.
2. From space: the planet drawn round at a distance and flown down onto, seamlessly.
3. Its land from the per-planet recipes; layers with their caverns and ores.
4. Every planet and moon round with its own size; the home world round for new worlds.
5. Ships landing, structures and villages, creatures, multiplayer, Android checked.
