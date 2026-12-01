# Villages and dungeons: build notes (second, deeper pass)

Written 2026-12-01 for the towns and dungeons work (docs/PLAN_TOWNS_DUNGEONS_SPACE.md, steps 6 and 7). It goes one level
below docs/RESEARCH_IDEAS.md parts A2 and A3: not *what* to build but *how* settlements, buildings, interiors and
dungeons are put together by systems that are known to work, and what that means for our code. Everything is written as
DokuQuest's own design, in our own words, with our own numbers.

**How each part is laid out**
- **Mechanism**: what the system does, in plain English.
- **Data shape**: the fields an author fills in, and what each means.
- **Numbers**: rough ranges for DokuQuest (our own choices, tuned to a 256-tall band with sea level at 64).
- **For DokuQuest**: where our code already does this, where it falls short, and the smallest change that closes each
  gap, ranked by what the player will notice most.

**Words used here**
- *piece*: a saved box of blocks (our `VPPiece`).
- *joint*: a connector on a piece's face where another piece may join (our `VPJoint`).
- *marker*: an invisible block or point carried inside a piece that means something to the builder or to the game.
- *plan*: the layout worked out from the region's seed before any block is written (DokuQuest's way already).
- *open list*: the joints still waiting for a neighbour while a layout is being grown.

---

## 1. Settlement layout

### 1.1 Mechanism: three proven ways to plan a settlement

**A. Scatter with quotas (small villages, ruins).** There is no street plan at all. A village *type* is a shopping list:
building categories, each with a weight, a minimum and a maximum. The generator rolls how many buildings this village
gets, then for each one tries random spots round the centre, starting close in and widening the circle a little after
every failed try. Required buildings (the categories with a minimum) are placed first. A spot is refused if the box
touches another building, if the ground under the corners and the middle varies by more than a couple of blocks, if
there is water at a corner, or if the piece's own test points fail (below). **The village is only written if it got at
least its rolled count and every minimum was met; otherwise nothing is placed** and the region is tried again later or
left empty. Village types form groups (village, town, city), and each group keeps a large minimum distance between its
own members, so towns and cities stay rare and spread out.

**B. A street graph grown from points (larger settlements).** The street network is planned first, as a graph, before
any building is chosen:
1. *Seed points.* A centre point, plus a lattice of points (triangular, so neighbours are evenly spaced) about one plot
   apart, each nudged by a fraction of the spacing so it doesn't look gridded.
2. *Filter and tag.* Points are kept or dropped by fields over the land (inside the clearing, not in a ravine), and
   tagged by which band of a field they fall in: *inner* near the middle, *outer* further out.
3. *Link.* The centre links to its nearest few inner points within a range. Then growth passes run, each several times:
   - *extend*: an inner point with exactly one link reaches for one unlinked point within range;
   - *branch*: an inner point with no links joins a point that already has two (usually, not always);
   - *trail*: outer points with one link chain on to other outer points, making paths out into the wild.
4. *Shape the paths.* Every edge is split into a few points, and the in-between points are nudged sideways by a few
   blocks, so lanes wander instead of running ruler-straight.
5. *Give each point a job by its number of links (its degree):*
   - one link (a dead end): a house, at the end of its lane;
   - three links (a junction): a landmark (a shrine, a well, a meeting hall);
   - no links (left over): a farm plot, a garden or a tree;
   - the centre: the village's great landmark.
6. *Carve it into the land.* The same graph shapes the terrain (see part 4) and drives where the building pieces go.

Every random choice is seeded from the point's own position, and every action only looks a bounded distance away, so
any patch of the world can be worked out on its own and get the same answer. That is exactly DokuQuest's
plan-first, chunk-by-chunk rule.

**C. Pads on a ring (camps, forts).** One large node at the centre, a ring of medium nodes on a coarse grid, small nodes
at the leaves. Each node carves its own level pad into the land (raised and flat in the middle, falling away smoothly at
the edge) and gets a building of its size class. Walls, gates, towers and spikes are ordinary pieces placed on the ring.

**D. Joints that grow streets from a centre piece (what we do now).** A centre piece's street joints sprout street
pieces, whose building joints sprout houses. It gives believable streets when the pieces are good, but the network can
only be as varied as the street pieces, and on hills many street pieces are refused.

### 1.2 Mechanism: choosing buildings for plots
- **Per type, per category:** weight (how often), minimum (must have), maximum (at most), and sometimes "not within N
  blocks of the world's start". Typical categories: tiny house, small house, medium house, civic, religious, military,
  farming, large farming, water works. Larger settlements raise the caps and add the big categories.
- **Village types** (village scale: plain, religious, farming, guild; town scale: plain, military, guild, farming;
  city scale: the same plus a required great church) differ only in their category lists and caps.
- **By graph role** (approach B): leaf, junction, centre and leftover each have their own piece list, with a skip chance
  so not every junction gets a landmark (about half) and not every leftover gets a farm.
- **Group spacing:** towns keep far from other towns, cities much further.

### 1.3 Mechanism: fitting sloped land
- **Pick the flattest spot, refuse the rest.** Small buildings are only accepted where corners and middle are within a
  couple of blocks of each other.
- **Foundations inside the piece.** Pieces are authored with a skirt of placeholder soil and stone a few blocks deep
  below the floor. When placed, the placeholders become the land's own layers for that column (grass on top, soil under
  it, then the local rock), so the skirt reads as natural ground on the low side. Where there is open air under a
  placeholder (an overhang), the soil above it is dropped instead of floating.
- **The door faces downhill.** For pieces with a marked entrance, the generator sums the ground height along each side
  (a couple of blocks out) and turns the piece so the entrance is on the lowest side. Houses on slopes then open onto
  the valley, not into the hill.
- **Test points.** Pieces carry two kinds of invisible check markers: "must be buried" (must be soil or stone in the
  world) and "must be open" (must be air). A cellar door that would be buried, or a terrace that would hang in the air,
  fails the test and the spot is refused.
- **Shape the land to the plan (approach B and C).** The pads and paths are part of the terrain function itself, so a
  building's plot is already flat when the land is generated. The building then finds its floor by scanning down a
  window of height (a few blocks above to a dozen below its point) for "air here, solid below".
- **Rigid and land-following sub-parts.** A piece may hold slots for child pieces; a child can stay rigid (a porch) or
  follow the land column by column (a fence, a path, a field row), each column shifted by the ground's height difference
  from the parent's origin.

### 1.4 Data shape
*Village type:* code; chance; group and the group's minimum spacing; building count roll (a mean and a spread, skewed
toward fewer); category list `{pieces folder, weight, min, max, min distance from world start}`; soil swap list; stone
swap group.

*Street graph (as a list of passes):*
- *seed* (lattice kind, spacing, jitter, field filters);
- *tag* (field, bands, tag names);
- *link* (from-selector by tag and degree, to-selector by tag and degree, range, cap per point);
- *repeat* a named pass N times;
- *split* (points per edge);
- *nudge* (max distance);
- *assign* (selector, then which building layer, pad shape and path shape).

### 1.5 Numbers (ours)
- Building count roll: hamlet 5 to 9, village 8 to 16, town 14 to 26, city 24 to 40.
- Scatter search: first ring 12 blocks out, widening a block every second failed try, to 28; at most 24 tries per building.
- Spacing between members of a group: towns at least 900 blocks apart, cities at least 2,400.
- Graph lattice: 20 to 28 blocks between points, jitter a fifth to a quarter of the spacing.
- Centre links: 3 or 4, within 1.6 × spacing. Extend and branch: within 1.25 × spacing, one link each, two or three passes.
  Branch fires about 4 times in 5.
- Edge split: 2 to 4 points per edge; nudge 1 to 3 blocks.
- Slope acceptance for a rigid building: corner spread up to 3 blocks with a skirt, up to 8 with posts and steps (see 1.6),
  more than that refused.

### 1.6 For DokuQuest
**Already matches**
- `gen/structures_jigsaw_village.cpp` is approach D, with real strengths: a centre, depth and radius limits per tier,
  turn-to-fit, no overlaps.
- Quarters by distance and angle from the centre (`quarterOf`, zones 0 to 3) do the job of approach B's tag bands.
- Trade caps (once in a village, twice in a town or city) are approach A's maximums.
- Our hall, windmill and mine are placed first at depth 1 or more (`oursLeft`), which is approach A's "required first".
- Rigid pieces have the land levelled under them by the plan (`jigsawTownFlatten`, blended), which is approach B's pad.
- Walled towns get gates where a street runs straight out.

**Falls short, ranked by what the player notices**
1. **Hills.** A street piece is refused if it climbs more than a block in four, and a rigid piece if its corners differ by
   more than 7 or a third of it sits more than 3 under the land. Villages on hills come out thin or fall back to the
   classic town; the ones that pass sit on dirt fill with no foundation. The owner has seen this ("paths are all wrong
   not using the new terrain right").
2. **Every village has the same character.** No village type: a fishing village and a market town draw from the same pool.
3. **Minimums are not guaranteed.** Apart from our three buildings, nothing makes sure a village has a chapel, an inn or a
   smithy; the only commit test is "at least 4 (or 6) pack houses".
4. **The street network is only as varied as the imported street pieces**, and lanes never reach the doors (see part 4).

**Smallest changes that close the gaps**
1. *Slopes (village_pieces.h, structures_jigsaw_village.cpp).* In the rigid-piece test of `jigsawTownPlan`, replace "any
   corner more than 7 off: refuse" with three bands, stored on the placed piece as a foundation kind:
   - up to 3 below the floor: a stone skirt in the style's base stone;
   - 4 to 8 below: timber posts every 3 blocks, plus a stair from the street joint to the door;
   - more: refuse;
   - and on the high side: cut into the slope up to 3, held by a dry-stone wall.
   Build the foundation in `jigsawTownBuild` before the piece's blocks. For street pieces, relax the "one in four" climb
   to "one in two": the street-level smoothing (`streetH`, never more than a block between neighbours) already turns
   the climb into steps.
2. *Village types (new data/villages/types.json; structures_jigsaw_village.cpp).* Roll a type from the land in
   `jigsawTownPlan`: fishing near water, mining by hills, and so on. Feed its category weights into `pickWeighted`'s
   keys, and its caps into the existing `J->trades` check.
3. *Required buildings and the commit rule (structures_jigsaw_village.cpp).*
   - Keep a `mustPlace` list (the type's minimums) and push it in front of the candidates at house joints of depth 1
     or more, exactly as `oursLeft` is handled.
   - After the loop, if a minimum is unmet, plan again with the next seed (at most 3 times) before falling back to the
     classic town.
4. *Later, not first: a graph-planned street layer* for the town styles whose street pieces are poor: approach B's
   passes producing `J->street` cells and building plots, with houses still taken from the style's pieces. Large; do it
   after 1 to 3 and part 4.

---

## 2. Building assembly

### 2.1 Mechanism: whole pieces picked from folders
For villages and most surface places, every building is one whole piece. A category names a folder; one file is picked
at random and turned at random (or turned so its door faces downhill). Each piece is turned four ways once, when
loaded, and the turned copies are kept, so placing one costs nothing extra.

### 2.2 Mechanism: pieces joined at connectors (dungeons)
- **Connector markers** are blocks on the piece's outer shell, one block outside its real walls. Each carries:
  - a facing (north, east, south, west, up, down);
  - a name;
  - a comma list of names it accepts, with wildcards.

  When the piece is loaded, the markers are read and the shell is trimmed off the box. Two neighbouring pieces then
  touch face to face, with no shared cells.
- **Match rule.** Two connectors join when they face each other *and* either one accepts the other's name. There is no
  separate size field: authors put the size in the name (for example a "door" family and an "arch" family that never
  accept each other).
- **Turns.** The turned copies carry their connectors turned too. A side connector tries the four turns starting from a
  random one. An up or down connector keeps the turn it was saved with, so stair pieces stack in line.
- **The grow loop.** The open list is taken oldest first (breadth first, so layouts come out bushy). For the open
  connector:
  1. pick a kind of piece by weight, among the kinds that are under their count cap, under their group's cap, and have
     at least one connector the open one can join;
  2. shuffle that kind's variants and try each variant's four turns until one connector fits;
  3. work out where the box sits so the two connectors meet;
  4. refuse it if the box overlaps a placed piece or another structure's box, or leaves the world;
  5. *lookahead*: for each of the new piece's connectors whose name is on a "must stay unblocked" list, the cell two
     blocks out in front of it must not be inside any box;
  6. place it, and count it toward its kind and its group.
  
  If no kind fits, the connector goes back on the list. The loop stops when the list is empty, the maximum count is
  reached, or after about ten tries per piece of the minimum.
- **Loops for free.** When a new piece is placed, each of its connectors is checked against the open list: if one already
  sits face to face with it and they match, *both* are closed. No corridor is needed; the layout simply joins up.
- **Dead ends.** After the loop, every connector still open gets an end-cap piece: try the caps starting from a random
  one, four turns each, and place the first that fits. Caps come in left, right and back variants so they suit the
  corridor they close.
- **Rooms as sub-layouts.** A kind in the kit can itself be a small layout, with its own pieces, its own minimum and
  maximum, and a list of connector names that must all be closed inside it.
  - Its door connectors are handed up to the parent instead of being grown inside.
  - It gets up to about twenty attempts to come out complete; only a complete room is copied into the parent.
  - This is how a 3×3 kitchen of small tiles becomes one "room" in the dungeon (part 3.2).
- **Authored skeleton (the other way).** Each node names a folder of piece variants and lists its children:
  - each child sits at a fixed offset with a fixed turn;
  - each child has a weighted list of node kinds, a chance, a repeat count and a cap on further depth;
  - a depth budget counts down along every branch;
  - there is no overlap test: the author lays out the grid so nothing can collide.

  This guarantees the main route (entrance, rooms, the quiet room, the boss) while variants and side branches still vary.

### 2.3 Mechanism: variety from few pieces
- **Variant folders:** five to fifteen versions of the same footprint and joints.
- **Random block sets:** a placeholder block holding a short weighted list of real blocks, with "nothing" allowed as an
  entry. The list is rolled when the piece is placed. A turn mode (keep the piece's turn, or a random one) suits plants,
  barrels and rubble.
- **Optional parts:** a slot marker inside a piece names a folder and weights. One child piece is chosen when placed, and
  it is either rigid or follows the land. Children may hold slots of their own, to a depth cap. A child's seed is made
  from its parent's seed and its offset, so each copy of a house can have a different porch.
- **Local materials:** soil placeholders become the land's own surface layers (by depth below the surface: top block,
  soil, then rock), and stone placeholders become the rock found under the piece's middle. A granite hill makes granite
  ruins.
- **Write rules:** each piece says what it may overwrite (for example only air and soft ground, so tree roots and
  branches in a piece don't cut through a neighbour). Blocks are also written with a priority, so a later pass (caves)
  cannot overwrite a higher one (a dungeon wall).

### 2.4 Data shape
*Piece:* size; blocks; connectors `{position, facing, name, accepts[], keeps its turn?}`; meta markers (*carve* = force
air, *door cluster* = an opening, *must be buried*, *must be open*); entrance facing (or none).

*Kit entry:* `{code, weight, min, max, group, variants folder}`, or `{code, weight, group, sub-kit}`.

*Kit:* min and max pieces; group caps; "must close", "must stay open" and "must stay unblocked" name lists; the end caps.

### 2.5 Numbers (ours)
- Connector shell: 1 block.
- Turns: 4. Mirroring: optional per piece; off for anything with stairs or text.
- Grow-loop tries: 12 × the minimum piece count.
- Sub-room attempts: 12.
- Whole-layout retries: 4 (next seed each time).
- Block sets: up to 8 options.
- Slot nesting: 3 deep at most.
- Lookahead distance: 2 cells.

### 2.6 For DokuQuest
**Already matches**
- `VPJoint` has name, target and pool, a facing (four sides, plus up and down as 4 and 5), and an `aligned` flag for
  vertical joints. That is the connector model.
- Turn-to-fit, overlap refusal, depth and reach limits and in-lot placement (`inParent`) work in both
  `jigsawTownPlan` and the 3D grower `expand()` in `gen/structures_poi.cpp`. The 3D one already does up and down joints
  and full box overlap.
- Pieces keep their turned metadata per quarter turn (`VPState::meta[4]`).

**Falls short, ranked**
1. **Same materials everywhere.** A plains village in a birch wood on a granite hill is still oak and cobblestone. (The
   Labyrinth swaps to the land's stone; village pieces don't.)
2. **No variety inside a piece.** Block swaps (`makePiece`'s `rules`) are decided once per piece at load, so every copy of
   a house is identical; there are no optional parts.
3. **No loops.** Two street joints that end face to face each become a dead end (and a terminator), instead of joining.
4. **No lookahead.** A house can be placed so it blocks a street joint that would have carried the street on.
5. **One-way matching** (`B.name == A.target`). That is right for the imported pieces, but our own kits will want the
   "either side accepts the other, with wildcards" rule.

**Smallest changes**
1. *Local palette (structures_jigsaw_village.cpp, village_pieces.cpp).* Once per plan, build a small `BlockId → BlockId`
   table from the land at the centre:
   - the wood of the biome's trees replaces the style's wood (planks, logs, stairs, slabs, fences, doors of that wood);
   - the local rock replaces cobble and stone bricks of the same family.

   Apply it in `jigsawTownBuild` where each block's id is read. The meta stays as it is.
2. *Runtime block sets (village_pieces.h, village_pieces.cpp, tools/port/village_builder.py).* A new state kind `VPK_SET`
   whose `items` holds the weighted options (the existing "a*3,b,,c" form). Resolve it in the build from
   `hash32(seed, x, y, z)`, so every chunk agrees.
3. *Loops (structures_jigsaw_village.cpp).* At a street joint, before trying candidates, look for another unused street
   joint facing it within one cell. If there is one, mark both used and lay the one or two cells between them as street.
4. *Lookahead (structures_jigsaw_village.cpp).* When placing a house, refuse it if the cell two out from any still-unused
   street joint falls inside its box.
5. *Two-way wildcard matching:* add it in the shared kit code (part 5) and leave the village matcher as it is.

---

## 3. Interiors and furnishing

### 3.1 Mechanism: baked interiors, varied by variants
For houses, the furniture is part of the piece. Variety comes from having many variants per category, from random
block sets (a barrel or a crate or nothing; one of four rugs) and from optional parts (a bed alcove or a bookcase
alcove).

### 3.2 Mechanism: big rooms tiled from small tiles
A large room is a sub-layout (part 2.2) made of small floor tiles, each a few blocks square:
- **Corner, side and middle tiles**, with roughly ten to fifteen variants of each.
- **Door tiles** on the sides where the room meets the rest (left, right and front variants, plus off-centre ones), and
  **plain wall tiles** where it doesn't.
- **Tiles join each other with connectors named by role,** so a corner only ever meets sides. All of these interior
  names must be closed for the room to count as finished.
- **The size is given in tiles** (2×2 for a store, 3×3 for a kitchen, up to about 6×6 for a great hall). Each room kind is
  capped per dungeon (one kitchen, up to a handful of bedrooms and stores).

Nine tiles with a dozen variants each give a huge number of looks from one small set of saves.

### 3.3 Mechanism: markers and points carried in pieces
- **Named points.** Each point has:
  - a position and a facing;
  - a name and free key-value tags (for example `use=sit`, `trade=baker`);
  - a "which piece copy" index.

  Points are saved with the piece and stamped into the world when it is placed. The world keeps them in a spatial index;
  a creature's sensor asks for "points with this tag within this range".
- **Spawn markers.** Each one holds a weighted creature list, a game time before which it won't fire, and these settings:
  - *manual*: asleep until something wakes it;
  - an exclusion radius;
  - how far a creature may drop to the ground;
  - a despawn distance;
  - a respawn time.
- **Volumes.** Boxes or spheres saved in the piece, with conditions and effects (part 5.5). They turn with the piece.
- **Patrol paths.** Ordered markers with a path name, a pause at each stop and a direction to look while paused. A guard
  takes the nearest path of its name *in the same placed copy*.
- **Kind-named waypoints.** A colour or marker in the piece is turned into a named spot for the residents' day:
  - "tavern entrance", "sitting spot", "square", "fields";
  - a spawner for the resident;
  - building-level markers for "the path starts here", "the front" and lamp-post spots.

### 3.4 Mechanism: use points declared on furniture, found by residents
- **On the block type, not in the piece.** A chair, bench or bed declares a list of *seat* or *sleep* points:
  - each point is an offset from the block's middle (a chair's sits a little forward) and a turn for the body;
  - a bench declares two or three;
  - the list turns with the block.

  Each point is held by at most one body. When someone sits, the free point nearest to where they came from is chosen.
- **A registry of points of interest.** Every block entity that is a point of interest (a trough, a nest, a bed, a
  station) registers itself in buckets by chunk column, with a type and a position. The registry offers:
  - *walk all within a radius*;
  - *nearest matching a filter*;
  - *nearest weighted* (some points count as nearer than they are);
  - per point: "is it suitable for this creature" and "who holds it".
- **Failure memory.** A creature remembers points it failed to reach. It skips a point for a minute or so after a
  failure, and for several minutes after repeated failures, so a blocked seat doesn't trap it in a loop.

### 3.5 Mechanism: keeping walkways and doors clear; checking a building is complete
- *Carve markers* force air (so a doorway is always open, even where the land rose into it).
- *Door clusters* (adjacent markers on one side) define the openings.
- *Placement patterns* check "solid below, air here, air above" before a prop goes in.
- *Write masks* stop a piece overwriting what it shouldn't.
- **A charter per building kind:**
  - a box round the building's sign;
  - for each tier, a list of furniture *categories* with counts (stools, tables, a bed, lights, a clock, doors, crates);
  - when the box holds them, the building counts as that kind at that tier, and unlocks its keeper, services and the
    next tier.

  The same check tells a player what a building still needs.

### 3.6 Numbers (ours)
- Tiles: 3×3 blocks of floor; 6 to 12 variants per role; room sizes 2×2 to 5×5 tiles.
- Seats: a chair 1 point, a bench 2 or 3, a pew 3 or 4.
- Failure memory: skip for 45 s after a miss, 3 minutes after three misses in a row.
- Registry bucket: one chunk column (16×16); queries up to 48 blocks.
- Lights: at least one per room, one per 25 floor cells.
- Walkway: one block wide from the door to every bed, table and work spot.

### 3.7 For DokuQuest
**Already matches**
- Furniture blocks carry their role in data (`"furniture": "table"`, `"seat"`). Villagers find tables and the seats
  drawn up to them (`tableSeatsIn` in `sim/villager_ai.cpp`), hold a seat for a few seconds (`mealSeatFor`), and
  remember a seat they couldn't reach (`badSeat`).
- Beds, job blocks, doors and the trade's round of stations come out of the pieces themselves (`jigsawTownPlan`'s plan
  for the villagers, `tradeRound`, `stationKind`), with a reachability flood fill so a station is only used from a side
  you can walk to.
- `furnishEmpty` in `gen/village_pieces.cpp` furnishes shells and checks the walkway: the cells reached from the doors
  before and after a table set goes in.
- `gen/proc_rooms.cpp` furnishes dungeon rooms by kind, with layouts, palettes, clutter levels and a walkway.

**Falls short, ranked**
1. **No use-point registry.**
   - Table seats are found by scanning every block of a building's box (cached for 90 s per key). That is slow on big
     buildings, and seats players add elsewhere are only found through a separate record.
   - A bench or pew is one point per block, and occupancy lasts 4 s.
   - Stations, beds and seats are three different mechanisms.
2. **Imported interiors are fixed.** Every copy of a house has the same furniture, whoever lives there; household size,
   trade and wealth change nothing (part A2.4 of the ideas).
3. **No furnishing markers and no tiled rooms.** The inn, the chapel and the hall can't vary inside, and new pieces can't
   say "a bed goes here".
4. **No completeness check.** Nothing reports a house with no light, a bed you can't reach, or a workshop missing its
   station.

**Smallest changes**
1. *Use points (data/blocks.json; new sim/use_points.cpp; sim/villager_ai.cpp).*
   - Add `"use": [{"kind": "sit", "off": [0, 0, 0.3], "yaw": 0}]` to chairs, stools, benches and pews; `sleep` to beds;
     `work` (with the trade) to stations; `eat` is made for any sit point beside a table.
   - Build a registry bucketed per chunk column, filled when a chunk loads and patched on block change, with
     claim/release and the failure memory above.
   - Replace `tableSeatsIn`'s box scan and the chapel's pew list with registry queries.
2. *Furnishing markers (village_pieces.h, village_pieces.cpp, structures_jigsaw_village.cpp, tools/port/village_builder.py).*
   - Add a marker kind `VPK_FURNISH` with a slot type (bed, table, wall, corner, window, hearth, rug, ceiling, chest,
     job), written by the builder tool.
   - In `jigsawTownBuild`, fill each one from a set chosen by the household (trade, size, wealth tier from the town's
     tier and the piece's size) and a seeded roll.
   - Reuse `furnishEmpty`'s walkway check after filling, and take out whatever blocks the way.
3. *Tiled big rooms (gen/proc_rooms.cpp, new data/rooms/\<kind\>.json).* A "tile room" filler: a grid of 3×3 tiles, with
   corner, side and middle variants turned to face the middle, and door tiles where the room has doors. Used by the inn
   hall, the chapel and dungeon rooms alike.
4. *Completeness check (tools/test_structures.cpp).* Build N seeded villages per style and report beds, tables and
   stations that can't be reached, and rooms with no light. The same flood fill is already in `jigsawTownPlan`.

---

## 4. Streets and paths

### 4.1 Mechanism
- **Paths as a distance field, not as pieces.** Once the street graph is known, every column knows its distance to the
  nearest edge. That one number drives both the ground and the surface:
  - *the ground* is pulled toward the path's level, strongly on the centre line, half as much a couple of blocks out,
    and not at all a few blocks beyond. The path is cut into the land on a smooth curve, and its banks blend back into
    the hillside;
  - *the surface* is set in bands by distance: the path block on the centre line, a worn mix (soil and gravel) in the
    next band, plain soil a little further, then whatever the land has.
- **Lanes wander** because edges were split and nudged (part 1.1), and **lanes end at doors** because buildings sit on the
  dead-end nodes. A building that is not on a node carries a "path starts here" marker by its front, and a short lane is
  routed from it to the nearest edge.
- **Pads** under buildings and camps use the same field idea: flat in the middle, easing away at the edge.
- **Height changes** are handled by the terrain pull itself: the path is smoothed into the slope instead of stepped. Where
  the slope is too steep to smooth, the field filters (or the link range) simply don't link those points, so no path is
  planned up a cliff.
- **Small finds along the way:** a path marker (a cairn, a signpost, a lantern) on some of the path nodes, placed only
  where the ground pattern fits (on the path, with space beside it).
- **No streets at all** for scattered hamlets: the soil swap blends each building's skirt into the ground, and that is
  enough.

### 4.2 Data shape
- *Path layer:* the graph; a terrain-pull curve (pull strength against distance); material bands
  `{from distance, to distance, block or block set}`.
- *Pad:* a radius and a curve.
- *Building:* a "path start" marker.

### 4.3 Numbers (ours)
- Terrain pull: full at 0 to 1.5 blocks from the centre line, 0.5 at 3, 0 at 6.
- Materials: path block 0 to 1 (a lane) or 0 to 2 (a street); a worn mix (about 40% path, 60% coarse soil) to 3; scattered
  wear (10%) to 4.
- Door lanes: 1 wide, at most 24 long, routed round building boxes.
- Lamp posts every 10 to 14 blocks along main streets, alternating sides; benches at junctions; a path marker on about
  one node in five on outer trails.

### 4.4 For DokuQuest
**Already matches**
- Streets follow the land.
- Each street column has a smoothed level of its own (`streetH`: averaged over 2, kept within a block of each neighbour,
  pinned to the square), and a climb becomes stairs.
- On Smooth land a path is treated as land.
- Water is bridged with planks.
- `jigsawTownFlatten` already blends the land toward plots and streets by nearness.
- Roads between villages exist (`gen/structures_roads.cpp`), with bridges and lamp posts.

**Falls short, ranked**
1. **Streets are pieces with hard edges.** The street is still a cube piece. On Smooth land the climbs are stair blocks
   and the edges are cut walls, which reads as blocky and wrong on the new terrain (the owner's complaint).
2. **No lanes to doors.** Doors open onto a levelled pad or onto grass. Villagers walk across gardens, and the player can't
   read where the way in is.
3. **No verge or wear.** The street is a strip of one block, with a 4% worn stone.
4. **Street furniture is thin** inside villages: lamps line the roads between villages, not the streets in them.

**Smallest changes**
1. *Street field (structures_jigsaw_village.cpp).*
   - After the street levels are worked out, run a breadth-first distance from every street cell (capped at 6) into
     `J->streetDist`.
   - In `jigsawTownFlatten`, use the pull curve above against that distance, with the target taken from the nearest
     street cell's `streetH`.
   - On Smooth land, in `jigsawTownBuild`, write the path material into the smooth surface by distance band, and stop
     placing stair blocks there. The smooth slope is the climb.
2. *Door lanes (structures_jigsaw_village.cpp).* For each rigid piece, take its door cell (already found: `door` in the
   plan), route a 1-wide lane to the nearest street cell (A* on the 2D grid, avoiding `J->boxes`, at most 24 steps), and
   add its cells to `J->street`. The smoothing and the field above then treat it like any street.
3. *Verge (structures_jigsaw_village.cpp).* Choose the surface block by the street distance band, with the style's path
   list as the "worn mix" (`st.path` already holds the worn stones).
4. *Street furniture (structures_jigsaw_village.cpp, structures_villages.cpp townLife).* Walk the street cells once:
   - a lamp every 10 to 14 cells on cells with a street neighbour on both sides, alternating sides;
   - a bench facing the street on a junction cell (three or more street neighbours), placed off the street.

---

## 5. Dungeons and underground structures

### 5.1 Mechanism: two ways, and the one to use
- **Kit and connector search** (part 2.2): the layout emerges from the pieces. It gives great variety and handles any
  piece shapes, but the route's order (prep room, then boss) is not guaranteed unless enforced.
- **Authored skeleton** (part 2.2): a hand-laid main route with random variants and side branches. The order is
  guaranteed, but less varied.
- **For DokuQuest, a hybrid:** a short authored spine (entrance → hall → … → prep → boss → shortcut) whose side
  connectors are grown with the kit loop. The spine makes the dungeon "lead somewhere" (A3.7); the kit makes every one
  different.

### 5.2 Mechanism: placing a dungeon in the world
- Per region, try a handful of candidate points. At each, pick a kind by weight, then refuse it if it is too near
  another dungeon or a story place, too near the world's start, in the ocean, or on the wrong land (for example the
  surface piece needs flat ground).
- The depth is rolled in the kit's band below sea level (or below the ground).
- The grow loop is run up to a few times with the same random stream; the first success is kept as the plan. The plan is
  then written chunk by chunk as chunks generate.
- **Difficulty by region:** each region tier has its own weighted list of dungeon kinds, so harder kinds appear further
  from the start.

### 5.3 Mechanism: the way in
- The start room's "surface" connector is set aside during the grow loop.
- **The stair is built later**, when the real ground height is known: stack shaft pieces (each with exactly one up and one
  down connector) until the next one would pass the surface, then put the surface piece on top. The stair's boxes are
  registered so trees and streams keep off them.
- **Themed entrances:** a ruined hut over a trapdoor, a well, a cave mouth, a library whose cellar stair leads down, an
  abandoned hamlet whose mine head opens into the dungeon. A deep dungeon may use a long drop or a long stair under a
  small surface ruin.

### 5.4 Mechanism: caps, secrets and side rooms
Open connectors at the end get caps, chosen by weight:
- a plain sealed wall;
- a collapsed dig with rubble (left, right and back variants);
- a **hidden treasure** cap (a cracked wall hiding a nook);
- a **secret end** (a short passage to a reward).

In the authored skeleton, side corridors pick from a long list of continuations, end caps and secret ends with equal
weights. Some branches end, some go on, a few hide something.

### 5.5 Mechanism: rooms, encounters and traps
- **Room kinds with caps per dungeon** (one kitchen, a few bedrooms and stores, one forge, one front hall), each a tiled
  sub-layout (part 3.2).
- **Dormant spawn markers plus a room trigger.**
  - Creatures are placed as *manual* spawn markers (asleep until woken).
  - A box covering the room fires "wake the markers of this kind" when a player enters, then switches itself off, so it
    happens once.
  - That alone gives ambushes, guard rooms and arenas.
- **Encounter director: a small state machine** per encounter.
  - *States*, each with its rules.
  - *Sensors*: a player within N blocks; a named timer has run out; a block is still (or no longer) present; how many of
    a group are within range; the boss slot's health is in a band; a message from a creature; tagged points nearby.
  - *Actions*:
    - spawn K creatures in a ring at a distance range, with a short stagger;
    - wake markers of a type within range (optionally filling a "boss" slot);
    - start or restart timers;
    - signal tagged volumes (open doors, light braziers);
    - change a creature's role (a boss phase);
    - show a boss bar, start music, change the weather, play effects;
    - switch to another state.
  - *Ready-made examples*: two timed waves; a boss whose second phase starts at half health; a defence where waves keep
    coming until a timer ends or the thing you guard is broken.
- **Alarm sentinel.** A creature that, once it sees you, raises the alarm: helpers arrive around it over several seconds,
  up to a cap, while you stay in range. Its hearing range is cut when you are quiet (halved when walking softly, more
  when sneaking), so creeping past is a real choice.
- **Trap emitters from tagged points.** Points tagged "arrow" (or "flame", "dart") fire on a beat while a player is
  within range: an arrow trap with no redstone.
- **Checkpoint volume (the quiet room).** When you enter, a statue lights, your respawn point moves here, other
  checkpoints switch off, and you heal for a few seconds. Signals can reset or disable it.

### 5.6 Mechanism: locked progress
- **Keys on a budget.** The kit says how many keys each lock code gets (for example "vault: 1"). Authors put key items in
  containers in many pieces. When pieces are placed, each key found takes the dungeon's id while the budget for its code
  lasts; keys over the budget vanish. Every dungeon then has exactly the keys it should, wherever they landed.
- **Locked doors** store a lock code and the dungeon's id; a key opens only a door with both the same. Keys can't be
  carried from one dungeon to another.
- **One-way barred doors.** The bar can only be lifted from the far side. A shortcut back to the entrance is safe from
  the outside until you have come through.

### 5.7 Mechanism: loot
- **Per slot:** a placeholder item in a chest slot holds up to about ten options with percentage chances, and the rest
  is "empty". It is rolled when the piece is placed.
- **Composable tables:**
  - *all of* (every entry);
  - *choose N* (rolls between a minimum and maximum, weighted, with an explicit "empty" weight so some rolls give
    nothing);
  - *one item* (with a quantity range);
  - *see table X*.

  Tables are named by area tier × faction × tier (tier 1 to 5), and dungeon chests point at the table for their depth
  band.
- **Loot statistics tool:** generate the dungeon many times and, for each item, report the average, median, spread,
  10th/25th/75th/90th/99th percentiles, how often it drops at all, and how many runs give none.

### 5.8 Mechanism: protection and keeping the world out
- **A claim per piece box:** breaking and placing blocks is refused, but using doors, chests and levers is allowed, with
  a message saying whose place this is. It can be lifted when the dungeon is cleared.
- **Other generators are told to keep out:** small streams, stalactites, ponds, trees and shrubs are skipped inside
  dungeon boxes (each kit lists which), and the boxes are registered as structures so other places avoid them.
- **Write priority:** dungeon walls are written at a higher priority than caves, so a later cave pass can't open a hole
  in them.

### 5.9 Mechanism: tools for kit makers
- A **stepped build**: place the next piece with each command, showing the open connectors.
- A **line-up**: every piece in every turn side by side.
- **Connector view**: show the connector markers in the world.
- **Loot statistics** (5.7).
- A **debug log** that says, for each open connector, why each kind was refused (wrong name, cap, overlap, blocked).

### 5.10 Data shape
*Kit:*
- code; chance; minimum spacing (to other dungeons, to villages and story places, from the world start); the land it
  needs at the surface; the depth band;
- the start piece; the surface piece; the stair stack pieces; the name of the surface connector;
- end caps; minimum and maximum pieces; group caps; key budget per lock code;
- "must close", "must stay open" and "must stay unblocked" name lists;
- protection (on or off, plus a message); generators to keep out; soil and rock swap.

*Kit entry:* code, weight, min, max, group, a variants folder or a sub-kit, and the depth band it may appear in.

*Encounter:* a start state; states made of rules; each rule is `{sensors, actions, once, continue}`.

### 5.11 Numbers (ours)
- Pieces per dungeon: 10 to 24 (small kits 6 to 12).
- Grow-loop tries: 12 × minimum. Whole retries: 4.
- Depth: 14 to 40 blocks below the ground (in our band, never below y 8).
- Spacing: small kits at least 500 blocks apart, big ones 900, at least 160 from any village.
- Candidates per region: 8.
- Stair pieces 4 to 8 high.
- Room trigger: fires once; wakes 2 to 5 creatures at 4 to 9 blocks, a quarter to half a second apart.
- Alarm: up to 5 helpers within 12 blocks over about 10 s; heard at 16 blocks, 8 when walking softly, 4 when sneaking.
- Trap emitters: every 2.5 to 4 s within 20 blocks.
- Checkpoint heal: 8 s.
- Despawn when every player is more than 96 blocks away.
- Loot: per-slot "empty" share 35 to 60%; chests in the deepest band roll one table tier higher.

### 5.12 For DokuQuest
**Already matches**
- Plans are pure functions of the region seed, built chunk by chunk (`dungeonPlace` / `dungeonBuild`).
- The boss sits at the deepest room by graph depth.
- About one pair of neighbouring rooms in five gets an extra link: loops, like the free-loop rule.
- The Labyrinth builds in the land's own stone and braids its maze.
- Furnished rooms by kind (`gen/proc_rooms.cpp`) with layouts, palettes and clutter.
- Keepers wake when someone enters the boss hall, and a dungeon is cleared for good (`sim/keepers.cpp`).
- Cages (`sim/spawners.cpp`).
- Moving structures for doors and lifts (`sim/moving.h`, `sim/lift.h`).
- A working 3D piece grower with up and down joints (`expand()` in `gen/structures_poi.cpp`).
- A "don't carve here" flag (`SF_NO_CARVE` in `gen/structures.h`, used for the deep halls).
- Dungeons keep 40 blocks from villages.

**Falls short, ranked**
1. **Every crypt is the same machine.** Rooms on a grid joined by straight passages, three themes, no hand-made pieces.
   Nothing like the bandit hideout, cistern or dwarf hall of A3.1 can be made without code.
2. **Fights don't unfold.** Cages run whenever a player is within 14 blocks; there are no room ambushes, waves, sleeping
   guards, alarms or boss phases beyond the keeper waking.
3. **No locked progress.** No keys, vault, quiet room before the boss, or shortcut out.
4. **Loot doesn't rise with depth, and dead ends hold nothing.** No reward caps or secret rooms.
5. **The world leaks in.** Caves, ravines and water can cut room walls; walls break like any stone.
6. **No kit tester.**

**Smallest changes (ranked)**
1. *A shared piece-kit grower (new gen/piece_kit.h and gen/piece_kit.cpp; gen/structures_poi.cpp; new data/dungeons/\<kit\>.json).*
   - Lift `expand()` out of `structures_poi.cpp` and add the kit rules:
     - per-piece min and max, group caps, depth bands;
     - required pieces, with whole-layout retries;
     - oldest-first (or newest-first) order as a kit setting;
     - the two-cell lookahead and free loops;
     - end caps, and the surface connector set aside;
     - the two-way wildcard match.
   - Register a "kit dungeon" type (in `gen/structures_dungeons.cpp`, or a new `gen/structures_kits.cpp`) using `place()`
     with the depth band, spacing and land check.
   - Pieces are ours, authored in-game or with `tools/port/village_builder.py`; the `VPPiece` format already holds joints.
   - The authored spine is just a kit whose spine pieces have one forward connector each, and a `spine` order.
2. *Dormant cages and room triggers (sim/spawners.cpp; kit markers).*
   - A spawner record flag `dormant` (it doesn't tick until woken) and a tag.
   - A `room_trigger` record: a box, once-only, which tags to wake, and an optional "lock the doors until clear" (the
     hinge doors exist).
   - That gives ambush and arena rooms straight away. Then the alarm creature (a mob trait that wakes tagged cages near
     it) and sleepers (A3.8).
3. *Keys, locks and the shortcut (new key item and locked door block data; gen/piece_kit.cpp; sim/moving.h hinges).*
   - A key item tagged `{dungeon, lock}`, and a locked door storing the same.
   - The key budget per lock code is applied while writing containers.
   - A barred door that opens only from its far side, for the way back.
   - A `prep` piece required next to the boss's entrance, with a campfire heal and a respawn point.
4. *Loot by depth band, and reward caps (gen/structures_common.h loot; gen/piece_kit.cpp).*
   - Loot markers carry a tier (minor, normal, major), and the kit's budget fills the major ones first (A3.11).
   - The band (graph depth 0 to 3, 4 to 7, 8 and deeper) raises the table tier.
   - Caps include a treasure nook and a secret end.
5. *Keep the world out, and a kit tester (gen/structures.h, gen/carvers.cpp, gen/overworld.cpp; tools/test_structures.cpp).*
   - Let a plan report 3D boxes with `SF_NO_CARVE`, and make the cave, ravine, ore blob and fluid-pool passes ask for
     them (today the flag is checked per column for the deep halls).
   - Add the warded-wall rule (A3.12) in the block-break path, keyed to the dungeon's cleared state from `keepers.cpp`.
   - The tester builds 200 seeds per kit and reports short layouts, missing required pieces, unreachable keys, open
     must-close joints, boss depth and loot statistics.

---

## 6. Villages that grow, decay and get repaired

### 6.1 Mechanism
Neither reference has villages that truly grow over time. The pieces that do exist, and that we can build on:
- **State variants of the same plot.** The same footprint and joints come as a working farm and an overgrown old farm, or
  a lived-in house and a ruin. A ruin can also be made from any piece by a "ruin" placement mode: its carve markers are
  skipped (walls fall), and soil overgrows the floor.
- **In-place swaps on events.** Volumes and world events can paste a piece, or replace one block type with another in a
  box, when a signal or stage fires. A building can change its look without moving.
- **Charters with tiers** (part 3.5). Meeting a tier's furniture list upgrades the building. There is also a list of the
  village's *critical* buildings, in order of importance (store, grocer, hall, tavern, square, landing), which tells the
  village what to build or fix next.
- **Staged events.** An attack on a place runs in stages that escalate (a breach, then waves, then a leader), each with its
  own spawns and rewards. That is a model for raids that damage a village.

### 6.2 Data shape
- *Piece variants:* `<base>`, `<base>@t2`, `<base>@t3`, `<base>@ruin`, all with the same size and joints.
- *Charter:* building kind, sign or box, and per tier the required categories and counts.
- *Critical list:* building kinds in order of importance.

### 6.3 Numbers (ours)
- A growth step every 7 to 10 days while conditions hold (A2.10).
- A house falls empty after 5 days unlived-in following a lost raid.
- A newcomer can move in after 3 more days.
- Upgrades need the village project (B5.3) finished, plus the charter's tier list met.

### 6.4 For DokuQuest
**Already matches**
- The house builder raises new houses over several days (`setHouseBuilder`, the `homeBuilt` records).
- Keepers record a place as cleared.
- The town mine's cut faces are made good again.

**Falls short:** there is no notion of a building's tier or state, so nothing can be upgraded, abandoned or repaired as a
piece.

**Smallest change (tools/port/village_builder.py; gen/village_pieces.cpp; sim/villager_life.cpp and the builders):**
- Teach the builder tool to save variants under the `@t2` / `@ruin` names.
- At load, group variants under their base piece.
- An "upgrade" or "repair" job for the builders pastes the variant into the same box, which is safe because the size and
  joints match. A neglect timer pastes `@ruin` on an empty house, and a newcomer's builders paste the base piece back.
- Charters live in data (`data/villages/charters.json`). The same file lists a style's critical buildings, which the
  growth step reads to choose what to build next.

---

## Ranked summary: the five most valuable changes

### Villages
1. **Paths that fit the new land.** A street distance field drives the land's pull and the path bands; no stair blocks on
   Smooth land; lanes run from every door to the street.
   Files: `src/gen/structures_jigsaw_village.cpp` (plan: `streetDist`, door lanes; `jigsawTownFlatten`;
   `jigsawTownBuild`).
2. **Hillside villages.** A three-band foundation rule (stone skirt, posts and steps, refuse), a cut-and-wall on the high
   side, and the street climb relaxed to one in two (the level smoothing makes the steps).
   Files: `src/gen/structures_jigsaw_village.cpp`, `src/gen/village_pieces.h`.
3. **Use points on furniture, and a registry.** Seats, beds, stations and eating spots declared in block data, found
   through a per-chunk-column registry with claims and failure memory, instead of box scans.
   Files: `data/blocks.json`, new `src/sim/use_points.cpp` (and `.h`), `src/sim/villager_ai.cpp`.
4. **Furnishing markers filled per household,** plus tiled big rooms for the inn, chapel and hall.
   Files: `src/gen/village_pieces.h`, `src/gen/village_pieces.cpp`, `src/gen/structures_jigsaw_village.cpp`,
   `src/gen/proc_rooms.cpp`, `tools/port/village_builder.py`, new `data/rooms/*.json`.
5. **Village types with guaranteed buildings,** plus a local stone and wood palette: types and quotas from data, required
   buildings placed first, a re-plan if a minimum is missed; materials swapped to the land's own.
   Files: new `data/villages/types.json`, `src/gen/structures_jigsaw_village.cpp`, `src/gen/structures_villages.cpp`
   (style and type choice), `src/gen/village_pieces.cpp`.

### Dungeons
1. **A shared piece-kit grower** (counts, groups, depth bands, required pieces and retries, lookahead, free loops, end caps,
   two-way wildcard joints, a surface stair stack), with dungeon kits in data and an authored spine for the main route.
   Files: new `src/gen/piece_kit.h` and `src/gen/piece_kit.cpp`, `src/gen/structures_poi.cpp` (`expand()` moves there),
   `src/gen/structures_dungeons.cpp` (or new `src/gen/structures_kits.cpp`), new `data/dungeons/*.json`.
2. **Encounters that unfold:** dormant cages woken by once-only room triggers (ambush, arena with locked doors), then the
   alarm creature and sleepers.
   Files: `src/sim/spawners.cpp`, `src/sim/keepers.cpp`, `src/sim/moving.h` (door locks), `src/gen/piece_kit.cpp` (markers).
3. **Locked progress:** budgeted keys tied to their dungeon, locked doors, a one-way shortcut door, and a required quiet
   room with a checkpoint before the boss.
   Files: `data/items.json`, `data/blocks.json`, `src/gen/piece_kit.cpp`, `src/sim/moving.h`, `src/sim/keepers.cpp`.
4. **Loot by depth band, with rewards for looking:** tiered loot markers, a budget, reward caps and secret ends.
   Files: `src/gen/structures_common.h` (loot tables), `src/gen/piece_kit.cpp`, `src/gen/proc_rooms.cpp`.
5. **Dungeons the world can't break into, and a kit tester:** 3D no-carve boxes honoured by caves, ravines, ores and fluid
   pools; walls warded until the keeper falls; a 200-seed kit report with loot statistics.
   Files: `src/gen/structures.h`, `src/gen/carvers.cpp`, `src/gen/overworld.cpp`, the block-break path in `src/sim/`,
   `tools/test_structures.cpp`.
