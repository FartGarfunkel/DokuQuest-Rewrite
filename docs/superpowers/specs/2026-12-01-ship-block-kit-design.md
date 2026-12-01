# Stage 1: the ship block kit (design)

Roadmap: docs/PLAN_EXPANSION_ROADMAP.md stage 1. Research: docs/research/SHIP_KIT_NOTES.md (catalogue part 2, art
direction part 6, top 25 in part 7) and docs/research/OPEN_SPACE_NOTES.md.

## Intent

The owner played the first ships and said they look awful and not like spaceships: they are built from stone bricks,
concrete, emerald blocks, barrels, wooden chairs and signs, and the few space blocks are pale grey painted cubes. Their
example shots are the target: dark grey metal panel walls with orange and blue light strips, dark carbon floors with
glowing runner lines, big angled cockpit windows with struts, crates, green-text monitors, blue holo panels, a proper
captain's seat and crew seats. This stage makes that kit and rebuilds the five starter ships with it, so the first ship
anyone sees is a spaceship. It is also the material the modular ships (stage 3) are stamped from.

## Goals

- A family of purpose-made ship blocks with our own painted 32 px tiles, following the research palette and panel rules,
  with real glow (the tile emissive mask) on strips, runners, screens and lamps.
- Modelled fittings (box models of 6 to 20 boxes, low-poly), not painted cubes: seats, consoles, monitors, bunks, crates,
  lockers, racks, pods, machines.
- Screens that read as screens: animated sheets on decorative ones, live text on the ship's working ones, and holo sheets.
- The captain's seat as the helm: sit in it and set the course (the nav screen); crew seats you can sit in.
- The five starter designs rebuilt from the kit with their silhouettes, rooms and systems kept.
- Everything craftable (hull and decor at a crafting table, fittings and machines at the fabricator) and placeable
  anywhere, so players furnish freely.

## Non-goals (later stages)

The Ship Assembly Console and modules (stage 3), the multitool and its cradle (5), the full ship system behind every
console (6: here the consoles show live status and the helm opens the nav), sliding animated doors and landing gear that
moves (later), landing (11), hull slopes beyond what existing shapes give.

## Anti-goals

- Anything vanilla aboard the starter ships (stone, wood, concrete, chests, barrels, beds, signs, glass panes).
- The pale grey "toy" look; both accents mixed in every room (one accent per room: amber for engineering and the hold,
  azure for the bridge and cabins).
- Copying any reference's art or naming any reference.

## Constraints

- Our own art and code, closely modelled on the references' looks and functions (the game is released publicly).
- The existing pipelines: data patches in tools/port/*.py (blocks, items, recipes, pictures; tiles registered by
  space_faces.py), box shapes in data/shapes.json with facingModel blocks, seats via the block "seat" height, the tile
  emissive mask (assets/tileset.cpp, already read by the terrain shader), tile animation (render/tile_anim.cpp), the
  monitor render layer (render/monitor_layer.cpp) for live screens.
- Low-poly direction; controller-first; performance: fittings are ordinary blocks with small models.
- test_ship's layout checks (pads, panels, airlocks, reach) must keep passing on all five designs.

## Approaches

1. **Painted cubes only** (more tiles, no models): quick, but this is what looked flat and toy-like. Rejected.
2. **Painted tiles with glow masks + box-model fittings + animated and live screens + holo sheets (chosen).** Uses what
   the engine already does (shapes, seats, emissive, tile animation, monitor layer) to get the shots' look in our style.
3. **Imported meshes**: not ours to ship. Rejected.

(The owner chose, for stage 3, modules stamped as real blocks by an assembly console; this kit is what they stamp.)

## The kit (first pass, about 60 pieces)

Names are ours. Sizes in blocks; "model" = a box model; "glow" = emissive pixels.

**Walls and hull (tiles):** dark hull panel (3 variants picked by position), busy panels (vent grille, pipe run, cable
tray, console wall, server wall: one in four walls), lit panel amber and lit panel azure (a 4 px strip at rows 22..25,
glow, full width so neighbours join), ceiling strip panels (strip at rows 2..5), exterior light hull and livery band
panel, hazard edge panel, rib (a frame column model at doorways and every 2..3 blocks), the existing hull plates repainted
dark (the 16 colours stay as paint).

**Floors:** carbon deck (twill weave), runner deck (centre glow line, arrow variant), dark grating, hazard edge deck.

**Glass:** framed hull glass (dark frame, joins), raked canopy glass (on slab and stair shapes where they exist) with
strut blocks (dark frame with a hairline azure edge), porthole.

**Doors and hatches:** bulkhead door (2 tall, framed, hazard trim, opens like a door; seals when shut), airlock door with a
red/green status lamp, floor hatch (a trapdoor that seals).

**Lights:** ceiling light panel (glow, light 14), caged wall lamp, red emergency beacon, floor runner light, nav light
(exterior red/green), the existing status lamps restyled.

**Seats (models, sit-able):** the captain's seat (high back, headrest, armrests with a stick and a throttle; use while
seated opens the nav: it becomes the helm), crew seat, jump seat (folds against a wall), bridge stool.

**Living (models):** bunk pair (2 tall, two berths, sleep), cryo pod (glass lid, the start room's), kit locker (27 slots),
galley counter.

**Storage (models):** cargo crate (orange corner caps, stencilled number, 27 slots), bulk crate (2x2x2: a master and
fillers), pallet rack, tool rack (holds tools on hooks, decor first).

**Consoles and screens (models + glow):** helm console (a raked desk of three screens and buttons), wall terminal (green
text), desk monitor (the shots' green-text CRT with a keyboard), status screen (live: power, air, fuel, orbit), power board
(live bars), holo panel (a wall-mounted translucent blue sheet with corner brackets, a moving scan band), star table (a
low table with a turning holo globe of the system), and the existing computer, monitor and keyboard restyled.

**Machines restyled (models):** fabricator, fuel tank, breaker panel, teleporter pad (ring of light), refinery, life
support unit, suit bench, med pod, nav table (folded into the star table: the old block keeps working).

**Exterior (models):** drive nozzle (a glow throat), trim jet, sensor mast and antenna, hull greebles; a landing leg as
decoration until stage 11.

## How it looks (from the research, part 6)

- Palette: hull dark `#15181B` / `#1E2226` / `#2B3036` / `#3A4047` / `#4C535B`; carbon `#16181B` / `#202327` /
  `#2A2E33`; amber `#B85A0E` / `#FF8A1F` / `#FFB45C`; azure `#1663A8` / `#2FA8FF` / `#8FD6FF`; terminal green
  `#06140B` on `#39FF6A`; holo `#0B2A44` 40% with `#4FC3FF` lines; hazard `#F2C200` / `#1B1B1B`. 80% hull greys, 15%
  fittings and glass, 5% accents.
- Panel rules: 2x2 sub-panels of 16 px or one seam at row 10, 1 px seams with a top-left highlight, rivets 3 px in,
  faint brushed noise; strips 4 px (2 px core, 1 px glow each side, dark recess); screens a recessed full-bright face with
  3x5 px glyph rows and scan lines.
- Glow: each lit tile gets its emissive mask from its painted glow pixels (a list of ship tiles in the painter marks which
  pixels glow), so strips light up in the dark and bloom when bloom is on.
- Decorative screens: 4 to 8 frame sheets (marching arrows, filling ring, bar graphs, waveform, radar sweep, scrolling
  text) through tile animation. Live screens drawn by the monitor layer.
- Holo sheets: a render layer drawing a translucent quad 2/16 block off the wall, with brackets, a faint grid and the
  moving scan band.

## The starter ships

All five designs (scout, hauler, disc, needle, clipper) rebuilt in gen/ship_designs.cpp from the kit: dark panel
interiors with one accent per room, carbon and runner decks, framed glass and a raked canopy on the bridge, the
captain's seat at a helm console with two crew seats, bunks, lockers and crates in place of beds and chests, the
machines restyled, and exterior nozzles and masts. Silhouettes, rooms, pads, breakers, burnt-out panels and airlocks stay
where test_ship expects them. The clipper's wood becomes a warm brown panel (my call: its charm without real wood).

## Testing

- test_content: no dead-end items; test_ship: every design's layout, reach and air.
- A playtest per design with screenshots of the bridge, a cabin, the hold and engineering, and a shot from outside,
  compared against the owner's example shots before handing over.
- The owner reviews screenshots after the tiles and first models (an early look), then the rebuilt ships.

## Delivery (sub-batches, each committed and shown)

1. Palette, wall and floor tiles with glow masks (dark panels, lit panels, busy panels, carbon and runner decks).
2. Glass, struts, doors, hatches, lights.
3. Seats (the captain's seat as the helm), bunks, cryo pod, lockers, crates, racks.
4. Consoles, monitors, live screens, holo panels, the star table.
5. Machines restyled and the exterior pieces.
6. The five starter ships rebuilt.

## Left to the builder

The exact pixel art and box models, which decorative screens animate which sheet, the strip colour per room in each
design, recipe costs (balanced against the existing ladder), and whether a piece needs fillers for its size.
