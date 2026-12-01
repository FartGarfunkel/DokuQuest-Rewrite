# Low-poly ships, interiors and fittings (design; replaces the block look of stage 1)

## Intent

The owner looked at the ship kit's shots and said they are "way too cubed" and "minecraft style": "blocks for structures
and player building sure, but low poly is more ideal for ships shapes and weapons and multi tools and everything else ...
my game already has a style, I'd like to stick to it". The target is their example shots and the faceted low-poly
references (a sculpted corvette-like ship on the grass with its ramp down; a bridge with big strutted windows, consoles,
holo panels and crates). The game's own low-poly style already exists: the low-poly bodies, creatures, tools, weapons,
armour and space items, built in code from faceted pieces and painted.

## The rule from now on

Blocks for what players build as structures, and for villages. Ships, their fittings and machines, multitools, weapons and
props are low-poly models in the game's own style. Inside ships and space stations the rooms are block structures
underneath, but what you see is the low-poly skin (the owner: "I do want the low poly skin inside the ships and stations if
we can make it look better than just plain cubes"). Space stations follow the open-space reference: a low-poly station
outside that you fly into, its inside a skinned structure. Planets keep the main world's smooth terrain, with low-poly
plants like its trees.

## Step 0: study how the reference builds its ships and stations

The earlier notes read only the open-space reference's data tables; its ship and station models were never opened. Its
scene files are readable now (about 27,000 converted files: the corvette, fighter, dropship, frigate and shared ship-part
folders, the space station, outposts). Before any hull or station is shaped, study them: how a ship is assembled from
parts, its proportions and silhouettes, how a station is laid out (hangar, rooms, docking), and how its rooms are panelled.
Write it up in docs/research/ (no names) and shape ours from it.

## Approach (the owner chose)

**A low-poly hull and low-poly interiors over invisible blocks.** The ship stays a walkable block world underneath, so
air, doors, repairs, keels, building aboard and multiplayer all keep working. What you see is all low-poly:

1. **Fittings as models.** Every fitting and machine stays a block for its work, its collision and its place on the grid.
   It's drawn as a low-poly model instead of its cube or box model. That covers seats (the captain's seat is the helm),
   bunks, lockers, crates, racks, the galley, consoles, monitors, holo projectors, the star table, lamps and beacons, and
   the machines: fabricator, refinery, life support, suit bench, med bay, fuel tank, breaker, nav table and pad.
   - They're built with the existing low-poly kit (lofts, bevelled plates, chamfered boxes, faceted parts), painted from
     the kit palette with glowing parts.
   - A new prop render layer draws them where their blocks stand.
   - Budget: 600 triangles for a fitting, 1,200 for a machine.
2. **Interior skin.** Ship rooms are walled with **frame blocks**: invisible, solid and airtight. A skin generator dresses
   every frame face that borders the ship's inside air with low-poly panelling:
   - bevelled inset panels, with a rib every few cells;
   - an accent strip at waist height and at the ceiling edge, in one colour per room;
   - chamfered fillets where walls meet the floor and ceiling, so rooms read as rounded corvette corridors, not boxes;
   - carbon floors with glowing runners, and strutted window frames round the glass.
   Because the skin is generated from the blocks, any interior a player builds or rearranges looks the same: fully
   customisable, still low-poly.
3. **Sculpted hulls.** Each starter design gets an outer hull model fitted round its interior: a sloped nose, a raked
   canopy with struts, wings, engine pods with glowing nozzles, landing legs and a ramp. It's drawn in the ship's realm
   (seen on a spacewalk now, and on the grass once landing comes). The scout comes first, as the corvette-style reference;
   the other four follow. Stage 3's modules will be low-poly hull pieces with frame-block interiors made the same way.

Rejected: low-poly fittings with visible block rooms and hull (still cubed outside), and a fully mesh ship with mesh
collision (a new physics engine, months of work, and custom interiors much harder).

## What stays from the first kit (tasks 1–6, committed)

- The wall, floor, glass, door and light blocks: for player-built bases, stations and structures.
- The behaviour: sitting in the captain's seat to open the nav, bunks as beds (spawn aboard), 27-slot lockers and crates,
  the live status and power screens, holo sheets, the star table's orrery, and the glow on strips and screens. These move
  onto the low-poly models.
- The tests and playtests, adapted.

## Constraints

- The game's low-poly look (faceted, flat-shaded, painted; glowing parts unlit) and the existing kit code
  (assets/item_lowpoly_kit.h).
- No other game named; our own models.
- Existing block keys keep working in saved worlds; a ship built before keeps its blocks until it's rebuilt or refitted.
- Controller-first.
- Performance: models cached per block type and turn; skin meshes cached per room and rebuilt only on edits.
- Commits local, owner plays before any push.

## Delivery, each step shown with screenshots

0. The ships-and-stations study (above).

1. The prop layer and the first six models: the captain's seat, a crew seat, the helm console, a cargo crate, a bunk and a
   locker.
2. The interior skin in a test room built of frame blocks.
3. The scout's low-poly hull, and the scout rebuilt inside, with frame-block rooms, skin and low-poly fittings.
4. The rest of the fittings and the machines as models.
5. The other four designs rebuilt, each with its own hull.
6. The waystation remade as a low-poly station you fly into, its inside skinned.

## Left to the builder

The exact shapes and proportions of each model, the panelling and rib spacing, the room colours, and the triangle counts
within budget.
