# Corvette-style ship parts: the study, and our kit

What the open-space reference's modular ship builder is made of (its corvette part library and two complete saved ships,
studied in our local study copy: the part scenes, their placement rules, the saved ships' part lists), and what our
ship-parts kit takes from it (`src/assets/ship_parts.h`, the scout assembled in `src/assets/ship_hull.cpp`). Nothing of the
reference is copied: our parts are our own models in the game's low-poly, pixel-painted style. Its meshes were looked at,
measured and drawn as grey contact sheets; that's all.

The target the kit is built to is the owner's landed-ship shot (`image_c5683052.jpg`): a long, low, dark hull in three
sections, a glazed canopy, a big octagonal doorway opening straight into a warm room, a short wide ramp, a raked cowl over
the stern with three glowing thruster drums under it. Everything below serves that picture.

## 1. The part kinds and their sizes

All on a **3 m grid** (our blocks: one block a metre); a room cell is **6 × 3 × 6** ("1×1") or 6 × 3 × 12 ("1×2").

| Kind | What it is | Size (m) | Polycount |
|---|---|---|---|
| Room core (exterior) | the room's own shell: a plain box with a few panel lines and corner trims; the room's look is not in it | 6 × 3.3 × 6 / 12 | 4,400 / 7,700 |
| Structural hull piece | bolted onto a room's free faces: **raked wedges** with a lip (the commonest), stepped slabs, chamfered **corner wedges**, nose pieces; recessed panels, louvres, round ports, ribs and vents moulded in | 6 × 3 × 6 or 12 (corners 3 × 3 × 6) | 1,200–6,500 |
| Cockpit (bridge) | a 1×2 cell with a raked glass shell hanging forward, or a box with a long glazed nose; the pilot under the glass's back edge | 6–8.6 × 3.4–5.5 × 6–13 | 10,000–110,000 with its inside |
| Back thruster | one or two drums in a braced cage, a cone in each bell | 5 × 3 × 4 | 4,700–12,300 |
| Rear engine | a cowled housing filling a whole rear cell face: twin bells under a fairing, a big single ring, bells with intakes | 5.9 × 2.4–3 × 3.7–7.3 | 5,600–13,000 |
| Wing | a 1×2 strip either side: boxy pods with chamfered ends and panel insets, swept plates with fins, a long engine nacelle | 6–10 × 3–7 × 10–27 | 5,000–95,000 |
| Landing gear | squat: a deck plate with struts and a broad foot; the belly a metre or less off the ground | 5–8 × 2.3–6 × 6–7.5 | (heavy) |
| Airlock / doorway | a framed hatch with a hood over it and a ramp hinged at its sill | 6 × 3.4–7 × 6–7 | 3,500–27,000 |
| Landing ramp | a wide slatted plate, about **20°**, hinged under a framed doorway with a raked hood | 6 wide × 7 long | 7,900 |
| Decoration | dishes and masts, tanks, pipe racks, generator stacks, vent banks, domes | 2–12 m | 3,000–300,000 |
| Lights | small domes and pads | 0.2–0.5 | 600–8,000 |

Contact sheets (scratchpad, not in the repo): the part families, each part's six views, and the two saved ships
assembled from their placed modules.

## 2. How they stack into a ship

- **Cells on a grid.** A ship is room cells snapped face to face; each placed module carries a list of rules: *put part P at
  locator L when snap point S is (not) joined*. A room alone gets its walls; joined, a doorway between.
- **The outside is per face.** The room core is a plain box; the hull's character comes from structural pieces chosen for
  each free face (side, top, corners), from about two dozen hull styles. Wedges on the top edges give the ship its raked
  roof line; corner wedges round the ends.
- **The cockpit on the front cell**, its glass pushed out ahead of the cell; **engines fill the rear faces** (a housing per
  face, its bells sticking out behind); **wings and legs on the side and bottom faces** of a strip of cells.
- **The ramp** is the doorway's: the bay or hatch places it on its free face, hinged at the sill, a little below the deck.
- The saved ships show the shapes this makes: the small one a single 1×2 room with its cockpit ahead, two boxy wing pods,
  gear and a turret; the big one a sprawling grid of nineteen rooms, wings of long engine nacelles, thrusters filling the
  stern faces. Silhouette: **a long body, wider pods, the engines stacked at the back**, everything chamfered at 45°.

## 3. Their detail language

- **Panel breakup at a metre or so**: plates a metre across, dark grooves between, every few plates one proud or recessed.
- **Trims**: thin raised strips along the top edges, catching the light; rivet rows; louvre bands across vents.
- **Greebles in clusters** at the joins: vents in frames, pipe runs with clamps, small hatches, a mast, a dish.
- **Lights**: unlit glow strips at doors, nav lights at the extremities (red port, green starboard, white aft), a blue glow
  ring in every engine bell with a white-hot throat; landing lights under the nose.
- **Glass**: big clear panes in thin frames, the cockpit's screens glowing green and amber through it.

## 4. What our parts take, and how

Our ships are walkable block rooms (gen/ship_designs.cpp) with a frame ring round them; the hull is drawn outside it,
allowed to cut into the ring's corners but never into the rooms. Each part covers a whole section of cells:

| Our part | From the study | From the owner's shot |
|---|---|---|
| **flank** | the per-face hull piece; panel breakup a metre across | plate **columns a block wide**, dark grooves, louvred columns, a pair of light squares, rust-framed panels, small lit screens |
| **shoulder** | the raked wedge along a top edge | a 45° chamfer between flank and roof, chunky: raised light plates, raised vent boxes (a louvre in a rust frame), small blocks, a rust rail along its foot |
| **roofRun** | stepped slabs on top | the **segmented spine**: a row of raised blocky slabs nearly the roof's width, each its own height, plated over the top and down the sides, rust-trimmed, louvres on the tall ones' ends, a vent box on some |
| **belly**, **ringFace** | the room core's underside; the corner pieces closing the ends | dark underside plates; the step from the low canopy up to the body, plated where it's broad |
| **canopy** | the reference's cockpit c7 (head_03 on sides_01): a narrow glass head about half the module's width (2.7 m of 6.1), under its back flange (glass top 2.7 m of 3.5), running out about 5 m, flat panes along its sides and over its top, a raked glass nose tapering in plan, a slim flat lip under it, its back meeting a full-width plated flange | the scout's **glass tube**: 5 wide against the body's 10.7, its top at 4 against the body's 5 and its spine; glass walls from the deck through the roof's edge and a glass roof (the template's sk_frame_glass, clear panes), thin light frames on the cells' joints; the bay its raked glass nose the tube's whole width, its cheeks raked with it, glazed over its top, light struts; a slim plated underside; a collar of the body's section at its back whose front face is the plated bulkhead it comes out of |
| **doorway** | the framed hatch | the **big octagonal portal**, a thick bevelled frame nearly the side's height, the warm room straight behind it |
| **ramp** | the wide slatted ramp at ~20° hinged under the doorway | **short and wide**, raised side rails, slatted tread, amber corner markers |
| **cowl** | the rear housing's fairing | the **raked wedge** rising from the roof line over the stern, overhanging the engines, **one big light slab** in its side (its top along the raked top, its back along the raked back) |
| **thrusters** | drums in a cage, a glow ring and a hot throat in each bell | **three drums stacked** a side, bright blue rings, blue plumes behind while the drive burns |
| **stern** | the engine housing filling the rear face | a dark housing between the stacks, a grille and small bells |
| **leg** | the squat gear | short struts and wide pads: the belly half a block off the ground |
| **wing** | the swept plates and boxy pods on a side strip | a chunky swept wing a side, low under the drums (the owner asked the scout keep its wings): a root fairing, plates, a lit leading edge, a tip pod with its fin and nav lights |
| **vent, pipes, screen, mast, navLight** | the greeble clusters and lights | the rust-framed vent on the engine flank, pipes over it, a mast on the roof, nav lights on the cowl's tips |

**Paint** (`tools/port/ship_hull_paint.py`): a plate is painted the way the Base pack paints its metal blocks (the
netherite and iron blocks' bevel: an inked rim, a lit top band with a bright streak into the mitre, a step down on the
left, shadow down the right and along the foot), its face mottled like the pack's anvil, rivets like its trapdoor, frames
like its copper grate's: in the owner's values, a warm charcoal (`#4B4844` face, lit edge `#67635D`, highlight `#86817A`;
the target's plates sample `#393435`-`#47463F`), dark charcoal trim, near-black seams, light grey squares, rust-brown frames. Plates are laid **a picture a cell** (each cell of
a panel shows the whole picture, its bevel on the cell's edges, at the blocks' 32 pixels a block), fills by position.

**Budget**: about 8,000 triangles for the scout at full detail (a thousand or so a module: the flanks' plates are most
of it), about 900 for its far silhouette (masses only, beyond 96 blocks).

### The reference's cockpits, and our noses

Rendered with the parts their rules add (scratchpad sheets cockpit_compare_sheet2.png, cockpit_modules_sheet.png): **a**
a box core under a greebled glass dome; **b** a rounded pod with glass blisters; **c1-c3** a narrow ribbed, rounded glass
head (head_01) on three kinds of sides; **c4-c6** a faceted head with a pointed nose (head_02); **c7-c9** the flat-paned
head with the raked nose (head_03), the owner's example; **d** a wedge with big triangular side glass; **e** the wide flat
bridge for big ships (18 m). The sides pieces (sides_01-03) dress the head's back: tall slabs, raked wedges, a big pipe.
Each kind becomes one of our cockpit noses, its sides pieces its seed cuts; the glazed cockpit (c7) is the scout's.

## 5. Modules: how a ship is put together (and grows)

- **The registry** (`data/space/ship_modules.json`, written by `tools/port/ship_modules.py`, read by
  `src/sim/ship_modules.h`, no GL): module **kinds** (spine: cockpit, hab, corridor, cargo, engine; mounts: wing,
  thrusters, legs, scanner, shield, turret, each with the faces it may sit on) and **modules**: a kind, a name, its cells
  (a spine module's length in cells, half width, roof), its **snaps** (each face and the kinds it takes there: the attach
  rules), its **params** (the exterior's measures, relative to its own fore cell), its **variants** (other cuts of the
  same module; one picked per world by its seed, the same wherever the module is used, so pairs match) and its **stats**
  (cargo, fuel, speed, agility, jump, shield, scan).
- **Assemblies**: each design's starting ship: its spine (modules nose first, each at its fore cell's z) and its mounts
  (module, the spine module it's on, the face). `shipAssemblyProblem` checks the rules: spine modules abut, each face takes
  what's on it, a mount sits on a face its kind may use. The scout is `cockpit_glazed` + `hab_portal` + `engine_cowled`, swept
  wings and triple thruster stacks on the engine section, squat legs under each section.
- **Families** (`src/assets/ship_parts/<family>.cpp`, one file a family): each registers builders by name; a module's
  `build` (default its key) picks one. A builder reads its params, adds planes with the kit (`src/assets/ship_parts.h`:
  the builder, plates a cell at a time, flanks, shoulders, roofs, bellies, vents, pipes, screens, masts, nav lights and the
  bigger shared parts) and declares its **moving parts**: built landed, each says how it turns and moves back in for flight
  and when in the landing it moves (gear first, then the ramp), and a probe that finds the ground under it. The hull's
  render layer runs them (landed: ground under a probe; in space: stowed); landing itself comes with free flight.
- **Cells**: each spine module also carries its cells' template (`interior`, `gen/ship_shell.h`): its walled rows, wall, roof
  and deck blocks, closing walls where nothing joins, and ops (the canopy bay, bulkheads and their openings, side doorways
  of air curtains, glass, the drive's nozzles); a mount may lay cells (the lift's floor hatch). The scout's shell is laid by
  them (its fittings stay the design's own), so a ship with a module inserted gets its rooms from the same data: the test
  ship `test_long` (a second hab, the engines moved aft, a lift) seals and its outside covers it.
- **Building**: `assets/ship_hull.cpp` builds an assembly's outside module by module, closes the steps between spine
  sections with rings, and builds it twice: full detail and a far silhouette (masses only). `shipHull(design, seed)` keeps
  each design's starting ship per world; `buildHull(assembly)` builds any assembly (an upgraded ship, a test bench).
- **Tests**: `tools/test_ship_parts` builds every module on its own (a mount on a bench spine module that takes it), in
  every variant, and checks it: planes sound and painted, plates a cell each, a far silhouette, moving parts that move
  and stow, variants that stay the same module; every assembly holds together; the scout across world seeds.
  `tools/test_ship_hull` checks the scout against its cells (nothing of the rooms shows, the openings line up) and the
  owner's shot.
- **Adding a family** (its own files, so families are built side by side): its modules in
  `tools/port/ship_parts/<family>.py` (`MODULES`, and `PICTURES(P)` for pictures of its own painted with the hull's
  helpers), run `tools/port/ship_modules.py` (and for pictures `ship_kit.py` then `space_faces.py`) alone; its builders in
  `src/assets/ship_parts/<family>.cpp` with `register<Family>Parts()` (its own materials by `registerHullMaterial`, its
  moving parts by `PartCtx::mover`); one line each in `families.h` and `families.cpp`; `test_ship_parts` then checks its
  modules with no change.

**What we leave**: the reference's mid-poly detail from trim sheets (we model a block-scale step instead and let the
pictures carry the rest), its two dozen hull styles (one style now; a part's look can take a seed and a palette later),
and its dense greebles (ours stay chunky, a cluster per section).

## 6. The add-on mounts: what a ship carries on its faces

The study's add-on parts (its builder's generators, hoppers, lights, decoration, shield housings and guns), what they are,
and our families built from them (`src/assets/ship_parts/mounts.h` and a file each; data in `tools/port/ship_parts/`).

**What the study shows.** Each add-on fills a whole room cell's face or stands on one: a 6 × 3 × 6 generator block, a
1 × 2 hopper, a shield housing or a gun on a cell's top (2–4 m), decoration from a 2 m mast to a 12 m saucer. Their shapes:
- *Generators*: a reactor sphere and tanks in a barred box frame; a ring of coil drums round a core with tall plated
  housings at the corners; a long cell bank; dome-topped boxes. Most are a frame round a lit core.
- *Shield housings*: a column of stacked coils between two capacitor fins on an octagonal foot, a crown on top; a
  ring standing in a yoke on a plated base; a faceted dome on a stepped foot; a ball on a short neck; a low hood.
- *Guns*: always a fixed octagonal foot and a turning head: a chamfered housing with a mantlet and twin barrels; a wedge
  head with one long barrel; drum magazines either side of a barrel cluster; a low rotary dome.
- *Hoppers*: a long trough with rounded end rings on a deck; curved roll-up shutters over a drum.
- *Lights*: a flat dome on a ring for the hull, a deep cup for landing pads, a small lamp by every airlock.
- *Decoration*: masts with discs, a dish on a mast, pipe racks, banks of three louvred vents in a moulded housing,
  ribbed half-drum sheds, tanks.
Their detail language is the hull's: chamfered blocks, lit rims, rows of bolts, lit bands round drums, louvres in frames.

**Our families** (each module three cuts; a mount's place is its "at" on a roof, belly or flank face, and it is built in
that face's frame, so one part stands on a roof or juts from a flank; each is built at its own size and scaled about its
foot, plates still a cell a block):

| Family | Modules | Moving parts | Stats |
|---|---|---|---|
| scanners | dish on a yoke, a fanned sensor array, a faceted dome | | scan |
| shields | coil pylon with capacitor towers, blued dome (or ball on a neck), ring in a yoke | | shield |
| turrets | twin, cannon, rotary: each a fixed foot, a head and barrels | the head's traverse; the barrels' elevation with it | firepower |
| generators | caged reactor, coil generator, battery bank | | power |
| hoppers | trough with roll-up shutters, square funnel | the shutters: open landed, closed in flight | cargo |
| cargo pods | container, tank, crate rack, on clamps | | cargo |
| lights | nav light (dome, wedge, stalk; red to port, green to starboard), floodlight, light strip | the floodlight's lamp: out landed, folded flat in flight | |
| decoration | antenna cluster, vent bank, pipe run, greeble cluster | | |

A turret parks landed (its head turned aft, the barrels level) and readies in flight (the head to the bow, the barrels
raised). The barrels' two turns, elevation and then traverse, about axes through their trunnion on the traverse axis,
are one turn about one axis (a moving part has one), so they stay in the head at both ends.

**Where they fit.** Each mount family says which faces of the spine modules take its kind (`FITS`, added to the
modules' snaps); the showcases `showcase_addons` and `bench_<family>` (`tools/port/ship_parts/addons_showcase.py`) fit
them to the scout for the test pad (`tools/playtests/ship_addons_showcase.json`).

**What we leave**: the study's add-ons are sized to a whole cell; ours are sized to the scout's roof strips and flanks
(a block or two), and their dense pipework and trim-sheet detail stays out (a chunky cluster instead).

## 7. Engines, thrusters and wings (the drive and wing-set families)

What the builder's engine and wing parts are, measured (grey contact sheets in the scratchpad, ours beside them):

- **Rear engines** snap to a cell's side face (the same snap points as the back thrusters), almost always the stern: each
  a housing the width of a cell face (about 6 × 3 m, 4–7 m deep) with its nozzles out behind. The kinds: twin bells under
  a chamfered fairing (a cross groove across its top, petal flaps round each bell, a fin between them); one big ring
  engine (a wide drum, a dozen clamps round its rim like teeth, a converging exhaust with deep rings and a centre cone);
  two rounded pods joined by a lattice truss, a small nozzle each; smooth single pods with intakes.
- **Back thrusters**: one or two ribbed drums each in a braced square cage (X braces on the faces), a flared skirt at the
  bell and a long spike out of it; and a long flat "letterbox" thruster, a stadium-section housing with a slot nozzle.
- **Wings** are 1×2 strips either side, left and right versions: **boxy pods** (a slab 6 out, 3 tall, 11 long, flush on
  the hull: chamfered ends, a raised block down the middle, panel insets, a grille in the nose, a small nozzle aft);
  **swept plates** (broad curved sheets, tanks and pipes at the root); **deltas** with fins above and below; **nacelle
  wings** (a long fluted engine pod on a strut, fins round both ends); ducted-fan plates.
- Lights on all of them at the tips; the engines' blue glow rings and white-hot throats.

What ours take (`tools/port/ship_parts/drives.py`, `wingsets.py`; `src/assets/ship_parts/drives.cpp`, `wingsets.cpp`,
the shared nozzle, plume, petal, loft and cage pieces in `engine_bits.h`):

| Ours | From the study | How |
|---|---|---|
| **engine_stern** | the room whose stern takes an engine | a spine engine section on the scout's engine cells: taller flanks, a stepped roof, a raked brow over the hab's last row, its stern a plated bulkhead with a framed socket (three small ports glow there when no rear engine is fitted) |
| **drive_twin, drive_ring, drive_pods, drive_caged** | the rear engines and the caged back thruster | mounts of a new kind, `drive`, on an aft face, each on a plated mounting plate over the socket |
| **thrusters_slot, thrusters_cage** | the letterbox and caged back thrusters | side mounts (kind `thrusters`) pointing aft |
| **rcs_quad** | the lights-and-jets clusters at the extremities | small blocks with jets up, down, fore, aft and out |
| **wing_pod, wing_delta, wing_blade, wing_nacelle** | the boxy pods, deltas, swept plates and nacelle wings | side mounts (kind `wing`), mirrored by side, a lit edge (amber or azure), red/green tip lights and white aft |

- **Idle and full burn**: a nozzle's plume, its throat flare and a slot's sheet of flame are plume planes, burnt by the
  hull layer soft at idle (the drive mended) and bright under way, none while the drive is out; the glow rings always glow.
- **Landed states** where they fit, as moving parts: the pod's outrigger foot lets down with the gear; the delta's outer
  panel folds up about its hinge; the blade's flaps run out aft and lower. In flight they stow.
- **Showcases**: `showcase_drive_twin`, `_ring`, `_pods`, `_caged` dress the scout's cells in them (the rule
  `shipAssembly`; `tools/playtests/ship_drives_wings_showcase.json`), and `tools/test_ship_parts` checks every assembly
  covers and seals its cells.
- **Left**: the reference's dense greebles round the bells (ours: petals and a skirt), its curved plate wings (ours are
  flat facets), its smooth single-pod engines and the ducted-fan plate.

## 8. Measured modules: one mesh inside and out (from 2026-12-01)

The owner's ruling: a module is not built from blocks. Like the reference's modules, each is **one low-poly mesh inside
and out** (its room's walls, ceiling, frames and glass are the mesh's inner faces, at any angle; its outside the outer
faces), and blocks stay only as what the game needs underneath, never drawn: the **deck** you stand on and build on
(blocks, benches, work tables, storage, machines: a customised ship is a mobile base) and an invisible volume of cells for
**collision and air**. The same builder serves any module with a room: cockpits now, then habs, corridors, hangars, a
station's decks, a derelict's.

- **Measured, not impressed.** Each module is sliced across its length at a dozen stations (the study's section
  slices), each section fitted as five points a side (the keel's corner, the glass's sill, the waist, the glass's head,
  the roof's corner) for the outside and again for the room; per interval, which facets are glass; the details (spines,
  skids, pods, balls, bumpers, lamps) as boxes and caps with their measured places; the whole outside's side, top and
  front silhouettes binned a quarter metre. All of it numbers in `tools/port/ship_parts/<family>.py` (our measurements,
  never mesh copies).
- **One scale for every module: 7/6 blocks a metre.** The reference's 6 m room cell is then 7 blocks (modules join on
  whole blocks), its 2.8 m clear room 3.3 blocks over our one-block deck (three cells of air for a player 1.8 tall, a
  little headroom over them), its proportions kept.
- **The shape** (`src/gen/module_shape.h`, its "shape" param): the stations, the floor's height (our deck's top), where
  the flange is (where the next module joins), the bulkhead's depth and a round doorway through it. Between stations
  every point runs straight.
- **The mesh** (`src/assets/ship_parts/module_mesh.h`): the outer facets in plates a cell at a time, glass facets as
  panes seen through from both sides (a hull material of its own, drawn blended after the rest) in thin frames (along
  every edge where glass meets plate, across at chosen stations, mullions down the windscreen); inside, the room's
  facets in the rooms' own pictures (the carbon deck, plated walls under timber, the ceiling's panels), the wall's
  thickness round every window, a light run down the ceiling and cool light along the windows' sills, the bulkhead's
  face and the doorway's short tunnel with a lit ring. The hull layer lights the inner faces by the room's own light.
- **The cells** (the template op `shape`, `src/gen/ship_shell.h`): the room's air (a cell whose box, less a fifth of a
  block round its sides, is inside the room; a doorway's cells by their middles), round it the solid cells: under glass
  `sk_glass_cell` (the daylight let in), elsewhere `sk_hull_cell` (light-tight), both never drawn, unbreakable and fixed
  (the module is changed by changing modules), closing the room to the skin; the deck under the room; the bulkhead across
  the flange's outline but the doorway. Under sloped glass the cells are simply solid.
- **Proof** (`tools/test_ship_parts`): each measured module's side, top and front silhouettes within a quarter block of
  the reference's (each bin's extremes from the triangles' corners and edge crossings, both sides the same way); its air
  inside its room, a deck under every cell you stand in, sealed round, cells under its glass, its doorway walked
  through. Overlay sheets (ours over the reference's from the side, top, front and front quarter) are made in the study.
- **cockpit_d** (the owner's pick, the scout's nose): a low wedge of a bridge 6.1 m across its back, 3.0 m tall, a raked
  windscreen in three panes from 3.4 m to its nose's lip, a big triangle of glass each side from 1.85 m, a round doorway
  1.18 m in radius at its back; its bridge five cells wide and three high at its back, two under the windscreen; the
  captain's seat where the reference's pilot sits, the helm before it, the deck under the windscreen left clear.
- **The body** (2026-12-02): the reference's room cores measured the same way (`tools/port/ship_measure.py`: one section for
  both, its 1x2 and 1x1 cores' outsides with their side walls': 6.04 m across, the flank straight from 0.12 m to 2.78 m, a
  deep chamfer in to the roof at 3.04 m, a small one down to the keel at -0.1 m with two rails under it; the room an octagon
  over a floor at 0.13 m, 5 cells wide and 3 high at 7/6). `hab_core` (12 m, 14 blocks) and `engine_room` (6 m, 7 blocks)
  are each one mesh inside and out (`src/assets/ship_parts/habs.cpp`, `engines.cpp`), their outsides the reference's ring
  in the kit's language (`ringOutside` in `module_mesh.h`: the flanks' plate columns and the shoulders' plates where the
  shape leaves its flanks and chamfers open, raised frame rings at 0, 6 and 12 m, V grooves every 1.5 m across the roof
  and keel, hatch plates on the roof, the rails), timber ribs inside at the frames and beams at the grooves. The hab is
  open at both ends (its neighbours' bulkheads close its room); its big octagonal doorway near its back in the port flank
  (the owner's shots: just before the engines), a flat bay inside where the room's curved wall gives way to it, the ramp
  hinged under its sill. The engine room's bulkhead has the cockpit's round doorway; behind its closed stern the kit's
  housing. The cowl is a mount (`cowl_raked`, kind `cowl` on an engine section's top): the reference's raked structural
  piece's top profile (0.5 m rising to 3.0 m over 6 m), its rise drawn to the owner's shots at 0.55 of the piece's (the
  full piece would stand the stern twice the body's height), wide enough to overhang the stacks. Lamps in these rooms are
  invisible cells in the ceiling's row giving light (`tools/port/ship_lamp_cells.py`); the meshes draw the light runs.
  Proved like the nose: silhouettes within a quarter block, cells sealed with a deck under every standing cell.
- **cockpit_c9** (the alternative nose the owner may pick over d): the reference's cockpit c9 measured the same way (its
  head and its sides piece sliced at 16 stations, the cabin's sections where measured, the silhouettes binned a quarter
  metre): a narrow faceted head 3.2 m across with a ridge 3 m up, glass up the roof's chamfers and over the ridge from
  2 m and a glass bubble of a nose from 4.5 m, a keel pod under the cabin; the sides piece's blocks either side of the
  head's back with a round intake facing forward, stepping down to tails, pipes along the head's flanks, louvres, masts.
  Its cabin is the reference's single-pilot one, three cells wide and two high (the floor rising into the nose), so the
  design `scout_c9` (the same spine and mounts) keeps only the seat, the computer and its monitor, the status kiosk and
  the holo panel on the bridge, the crew seat and the locker in the cabin's fore end.

