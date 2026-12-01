# The ship kit: modular ships, interiors, consoles, multitools and new planet content

Research notes asked for on 2026-12-01. The owner wants the space expansion's ships to look and play like proper
spaceships: snap-together modules (a corvette's cockpit, habitation, cargo, engines, wings, landing gear and ramp),
interiors you can furnish fully, purpose-made ship blocks instead of reused stone and wood, a captain's seat and crew
seats, real consoles, computers and holo screens that run the ship, crafting benches, a multitool with an upgrade
station, and new ores, blocks, plants and items for the new planets.

These notes look at what the reference games contain, in our own words and with their numbers, and propose **our own**
versions. Nothing was copied: no code, data, text or art. Every name proposed here is a working name the owner may
change.

They build on, and do not repeat:
- `docs/research/SPACE_IDEAS_2.md`: part a (the crew ship and its repairs), f (keel, zone, commissioning, required
  parts, mass, panels, crew, blueprints), g (the ship computer).
- `docs/research/GAP_REPORT.md`: parts 3 (blocks and materials), 4 (ores and resources), 5 (creatures), 7 (systems).
- `docs/research/SUIT_AIR_PACK_NOTES.md`: suits, air and packs.

**Reference games, by letter only** (the same letters as the suit notes):

| Letter | What kind of game | What it gave these notes |
|---|---|---|
| A | side-on 2D space sandbox with a crew ship | fixed ship tiers you furnish freely, the ship's fixed fittings (pilot chair, AI console, teleporter, locker, fuel hatch), crew that unlock ship sizes, a modular station built from snap-together rooms, the hand tool and its upgrade tree, a large catalogue of space furniture with sizes, the ore-per-danger-tier ladder |
| B | 3D planet-crafting game with a backpack | slot sizes (small, medium, large, extra large) on vehicles, shuttles and platforms; the terrain tool's modes and its three augment slots; natural, refined and composite resources; printers by size; research by samples |
| C | voxel space game | ships as sculpted voxel hulls with part slots (chassis, engine, shield, cargo, gun, scanner, magnet, warp fuel) in marks 1 to 5 and five size classes; purpose-made ship voxels (hull, wall, floor, engine and glowing plates) made 64 at a time; a beam tool in eight tiers that takes mods at a mod bench; ores in groups of four per tier, two groups per planet kind; screen and holo art |
| D | side-on dig-and-build game | ores in pairs (two alternatives per tier), bars from ore |

**Units.** DokuQuest blocks: 1 block ≈ 1 m, the player 1.8 blocks tall. A's tiles are converted by body height (A's
body is 3.7 tiles tall), so **A tiles × 0.5 ≈ our blocks**; both are given. C's sizes are in its ground cubes, which are
close to ours; its ship voxels are a quarter of a ground cube. DokuQuest's block faces are **32 × 32** pixels
(`data/textures/block/`), and static models are boxes in **1/16-block pixels** (`data/shapes.json`, as the chairs and
tables already are). Sizes in the catalogue are **W × H × D** in blocks (width across, height, depth from the wall).

**House rules that shape everything below:** no other game is named; no hunger (food only heals); creatures low-poly;
tools, weapons and suits are procedural low-poly models; sounds come from the synth; every screen and panel works on a
controller; first person is the real body from its own eyes (sitting in a seat shows your real hands on the stick); no
loading screens.

---------------------------------------------------------------------------------------------------------------------

## Contents

0. What DokuQuest has, and what it lacks for this
1. Ship construction: how the references build ships, and our modular frames
2. The catalogue: 100+ ship and station pieces
3. Multitools: the references' hand tools, and ours with its upgrade cradle
4. Computers and ship-system screens
5. Planet content: ores, bars, gems, natural blocks, plants, liquids, gases, creatures
6. Art direction: palettes, panels, light strips, screens, what reads as "spaceship"
7. The 25 things that would most change how our ships look and play

---------------------------------------------------------------------------------------------------------------------

# 0. What DokuQuest has, and what it lacks for this

Checked in `data/blocks.json`, `data/items.json`, `data/space/*.json` and `src/gen/ship_designs.cpp` on 2026-12-01.

| Area | Already in DokuQuest | Lacking |
|---|---|---|
| Starter ship | Its own realm in orbit (`REALM_SHIP`), five fixed designs: scout (pale grey plating, glass canopy), hauler (steel and hazard yellow), disc (white stone, sea-green trim), needle (dark slate, smoked canopy), clipper (dark wood on copper ribs). A custom design from a commissioned build. Keel Mk 1 to 3 (`data/space/keels.json`: Mk 2 grows a lower deck, Mk 3 side rooms). | Modules that snap on; designs still use **stone, wood and chests** in places; no wings, gear or ramp as parts |
| Hull blocks | `hull_plate`, `armoured_hull_plate`, `hull_plate_<16 colours>`, `hull_glass`, `deck_plate`, `wall_panel`, `pipe_panel` | Slopes, corners and wedges; dark panels; lit panels with orange and blue strips; carbon and runner floors; gratings and catwalks; framed and angled cockpit glass; struts; vents; hazard edging |
| Lights | `strip_light`, `status_lamp_green/amber/red` | Ceiling panels, floor runners, emergency beacons, exterior nav lights, coloured strips |
| Machines and screens | `fabricator`, `fuel_tank`, `nav_table`, `breaker_panel`, `ship_fault`, `ship_computer`, `computer_monitor`, `computer_keyboard`, `teleporter_pad`, `ship_keel`, `shipyard`, `trade_terminal`, `fuel_depot`, `suit_bench` | Helm seat, crew seats, helm console, holo panels and star table, damage board, power board, comms, cargo terminal, airlock cycler, medical pod, research bench, multitool cradle, thrusters, reactor, batteries, life support, gravity plate, landing gear |
| Fittings | Wooden chairs, benches, tables, shelves and cabinets in 14 woods; beds; chests | Purpose-made metal: bunks, cryo pods, lockers, crates, racks, galley, mess table |
| Items | `hull_welder`, `ore_scanner`, `ship_wrench`, `jetpack`, `thruster_pack`, five suit sets, `copper_wire`, `circuit_board`, `logic_core`, `copper_coil`, `focus_lens`, `pressure_seal`, `cargo_coil`, `drive_core`, `ship_scrap`, `fuel_cell`, `gas_cell`, `air_canister`, `star_chart`, `ship_beacon`, `ship_manual`, `mod_air_reserve` and the other suit mods | A **multitool** that mines, builds, welds, scans and paints, its modules, and a bench to fit them |
| Space ores | `regolith`, `moonsilver_ore`, `frost_fuel`, `heliotite_ore`, `fire_opal_ore`, `nebulite_ore`; items `raw_moonsilver`, `moonsilver_ingot`, `heliotite_shard`, `sunbrass_ingot`, `fire_opal`, `nebulite_shard` | Most of the natural blocks of GAP_REPORT 3.4, the rest of the metal ladder (starheart, gems), electronics past the logic core, alien plants and crops, liquids past water, lava and acid |

**The look today.** The ship tiles are 32 × 32 and mostly **pale grey** (hull plate, wall panel and deck plate are
light grey with rivets; the strip light is a cream bar; the fuel tank is red). The owner's references are the opposite:
**dark grey** walls, **orange and blue** light strips, **dark carbon** floors with glowing runner lines. Part 6 gives
the palette; item 1 of part 7 is to repaint and extend this family.

---------------------------------------------------------------------------------------------------------------------

# 1. Ship construction

## 1.1 How the references build ships

### C (voxel space game): a sculpted hull with part slots

- **The hull is a voxel sculpture.** Each ship is a model of small voxels (from where its seat and hatches sit, each
  voxel is about a quarter of a ground cube) in a cube grid: the player's ships **50 to 154 voxels a side** (most 60 to
  100), the biggest non-player ships 160 to 194. That makes the player's ships roughly **12 to 38 ground cubes long**.
  Its fittings, counted in the model files: **one pilot seat**, **1 to 10 hatches**, **0 to 19 small lights**, and
  nothing else. The interior is a cockpit, not a home. A ship terminal lets you reshape and repaint the sculpture; the
  shape is for looks only.
- **Numbers come from part slots.** Every ship has a class and a slot list: chassis, engine, shield, cargo, laser,
  scanner, loot magnet, and on some classes warp fuel and missiles. Each part comes in **marks 1 to 5**.
- **Five size classes:** a one-seat drone, then four ship classes (light, medium, heavy, freighter), each with its own
  parts.

| Part | Stats | Light class Mk 1 → Mk 5 | Heavy class Mk 1 → Mk 5 |
|---|---|---|---|
| Chassis | hull life, fitting capacity, energy | life 2,560 → 3,840 (+50%), **3 fittings** | life 8,640 → 12,960, **7 fittings** (freighter: 12) |
| Engine | planet speed, space speed, cruise speed, acceleration, braking, turn rate, warp range, cruise charge time, fuel use | planet 52 → 78, space 614 → 922, cruise 38,400 → 57,600, turn 76 → 114, warp range 1 → 1.5, cruise charge 6 s → 4 s | planet 31 → 47, space 317 → 475, turn 32 → 48, cruise charge 14 s → 10 s |
| Shield | capacity, delay before it recharges, recharge time, armour | 400 → 600, delay 18 s → 12 s, armour 0.24 → 0.36 | 2,400 → 3,600, delay 8 s → 6 s, armour 0.45 → 0.85 |
| Cargo | rows × columns × pages | 5 × 5 × 1 → 9 × 5 × 3 | 8 × 5 × 1 → 9 × 5 × 4 (freighter up to 8 pages) |
| Laser | damage, rate, overheat time, cool-down | 115 → 173 damage, 437 → 655 a minute | 378 → 568 damage, 162 → 244 a minute |
| Scanner, magnet | range, cool-down; pull range and force | one size for all | |
| Ship battery (fuel) | 7 grades | 300, 600, 1,200, 2,400, 2,700, 3,200, 4,800 | |

  Pattern worth keeping: **every mark is +12.5% of Mk 1** on speed and +12.5% on life; bigger classes trade speed and
  turn rate (about a third to a half of the light class's) for life (×3.4), shield (×6) and cargo.
- **Fitting capacity limits furniture.** Storage boxes, refineries, the mod bench, the repair bench, the charge station
  and passenger seats placed aboard each **use one fitting** of the chassis (light 3, medium 4, heavy 7, freighter 12).
  Lights, doors and decoration are free.
- **Ship blocks are their own family:** 8 hull plates (two are console faces with screens and buttons, one has a cyan
  strip, one a glowing tube), 2 wall plates, 2 floor plates, 2 engine plates (one with red glowing sides, one a circuit
  pattern with green LEDs), a plain glowing block and a glowing engine block. All are **tintable**. Each recipe makes
  **64 blocks from 2 ingots** (iron and titanium, copper and titanium, and so on) at a ship bench.
- **Ship machines:** a ship bench (parts and ship blocks), a ship terminal (reshape the hull), a landing beacon (a pad
  you can call the ship down to), a station docking platform, hatches in two sizes.

### A (side-on space sandbox): a fixed hull you furnish, grown by crew

- **Nine fixed tiers.** Tier 0 is the wreck you start in; each later tier is a bigger template of the same hull. Size in
  tiles: tiers 1 to 3 **90 × 48** (≈ 45 × 24 blocks), tier 4 118 × 48, tier 5 165 × 56, tiers 6 and 7 165 × 66 and
  165 × 70, tier 8 **211 × 70** (≈ 105 × 35). Rooms are added in the same style: dark machinery-filled background walls,
  red trim, lit blue fins outside.
- **What each tier can do:** tiers 0 and 1 nothing (broken); tier 2 teleport and travel inside the system; tier 3 also
  jumps between systems. **Crew limit by tier:** 2, 2, 2, 2, 4, 6, 8, 10, 12.
- **How it grows:** hire crew until you reach the next limit, which unlocks a licence; pay **2, 4, 6, 8, 10 upgrade
  modules** at a shipyard; the hull swaps to the next template and keeps your furniture.
- **Fuel:** a tank of **1,000**; a jump between systems costs **100**; travel inside a system is free. Fuel items give
  1 (liquid fuel, per unit), 2 (a solid crystal), 10 (a radioactive ore) or 25 (a fuel rod). A crew engineer gives
  **+10% fuel efficiency**, a crew pilot **+3.75 ship speed** (on a base of 15); a medic heals.
- **Fixed fittings** (placed by the template, unbreakable): pilot chair (3 × 3 tiles ≈ 1.5 × 1.5 blocks; sitting opens
  the star map), ship AI console (3 × 3; missions, crew, uniforms), teleporter (8 × 10 ≈ 4 × 5 blocks), ship locker
  (4 × 3, **64 slots**), fuel hatch (2 × 3), ship doors and hatches (5 × 5), ceiling lights, exterior booster flames
  (lit objects 4 × 4 to 5 × 15). Tier 0 has **broken** versions of the locker, fuel hatch, door, teleporter and lights,
  each repaired by a story step.
- **Everything else is free.** Any furniture, crafting station, farm or light can be placed inside. Background walls:
  a sleek panel, a riveted panel, a support girder, a hazard stripe; 9 paint colours.
- **The modular station** (the closest thing to "snap-together modules" in any reference):
  - A grid of **cells 31 × 31 tiles** (≈ 15 × 15 blocks) with a **2-tile border** between them.
  - 20 room kinds, each covering 1, 3 or 9 cells: core (1 cell, 4 slots), large core (3 × 3 cells, 4 slots), cross
    room, two rooms of two unconnected crossing tunnels, corridor and shaft (1 cell, 2 slots), long glass corridor and
    long glass shaft (3 cells, with a rail through), 4 corners, 4 T-junctions, a workshop room, 2 docking bays (1 slot).
  - **Anchors:** each room lists its open sides; at most one opening per side. An **expansion slot object** (2 × 7
    tiles, or 7 × 2 laid flat) sits at every open end; use it, pick a room from a list with its cost, and the room is
    built there if its cells are free.
  - **Costs** are plain bills of four or five materials: a core costs 25 of the titanium bar, 35 gold, 60 silver and
    100 wire; the large core 225, 300, 80, 300; a corridor 20, 25, 30, 50; a glass corridor adds 60 glass.
  - A station console toggles **gravity** and **hides the expansion slots**.

### B (planet-crafting game with a backpack): everything has a slot size

- Items come in **small, medium, large and extra-large** sizes. The backpack, platforms, vehicles and shuttles have
  slots of given sizes; you build a machine by plugging parts into slots.
- **Shuttles:** small (one seat, needs a thruster plugged in), medium (2 medium slots), large (2 large slots); all give
  power and air and need a thruster item and fuel. A scout plane has 2 small and 2 medium slots.
- **Rovers:** small (2 small slots, battery, air), medium (2 medium and 1 large), large (2 large and 1 extra large).
- **Bases:** platforms in sizes A, B and C with slot rings, power from solar, wind, generators and batteries; air from
  tethers and oxygenators; small, medium and large printers; a research chamber that turns samples into research
  points; a smelter, a chemistry lab, an atmospheric condenser, a landing pad.

### D (side-on dig-and-build game)

No ships. Only its ore ladder is useful (part 5).

## 1.2 What fits DokuQuest

Each reference does one thing well, and none does what the owner asked for on its own:

| | Shape | Interior | Upgrade | Numbers |
|---|---|---|---|---|
| C | free sculpture | almost none | swap part marks | from slots |
| A | fixed per tier | free furniture | crew, licence, modules | fuel, crew |
| A's station | snap-together rooms | free furniture | add rooms at open ends | costs per room |
| B | slot sizes | — | plug-in parts | slots per frame |
| **DokuQuest** | **snap-together hull frames, then any block** | **free, with purpose-made fittings** | **add frames, swap fittings, a bigger keel** | **from real functional blocks** (SPACE_IDEAS_2 f.3, f.4) |

So our design is **A's station system, in 3D, for ships**, on top of the keel and commissioning already planned
(SPACE_IDEAS_2 f.2). Modules are **stamps of real blocks**: the Ship Assembly Console prints a module's hull, floor,
lights and fittings as ordinary ship blocks, and from then on the crew can change anything inside. The module is a fast
lane to a good-looking ship, not a sealed box. Players who prefer to build by hand still can, and commission it.

## 1.3 Our modular frames

### The cell

- **One cell is 8 blocks wide, 6 tall and 8 long** (outer size). Its shell is one block thick: the floor (deck) at the
  bottom, the ceiling on top, walls on the sides. **Inside: 6 wide, 4 tall, 6 long.** A 4-block ceiling feels like a
  ship (A's interiors are 3 to 4 body heights; ours 2.2), and 6 wide fits a 2-block aisle between two 2-deep rows of
  fittings.
- Modules cover **1 to 3 cells** in length, 1 or 2 in width, 1 or 2 in height. A long module has no inner walls (a
  2-cell hold is 6 × 4 × 14 inside).
- Where two modules meet, each keeps its own end wall (a **two-block bulkhead**), except at a doorway.

### Ports

Every module face is one of:

| Port | Where | What it is |
|---|---|---|
| **Doorway** | the middle of an end or side face | a 3 wide × 3 tall opening (deck level up), framed. Two doorways that meet become a passage with a bulkhead door. A doorway that meets nothing is sealed with a blank bulkhead (and can be reopened later) |
| **Hardpoint** | side faces and the underside | where wings, landing gear, the ramp, turrets and side thrusters attach. Shown as a hazard-striped square plate |
| **Exhaust** | the rear face of an engine module | must be clear for 3 cells behind |
| **Blank** | anywhere else | plain hull |

### The rules

1. **One bridge** (the cockpit module). It sits at the front; its forward face is glass, never a port.
2. **Everything connects to the bridge** through doorways. No islands.
3. **Engines face aft**; their exhaust must be clear of modules for 3 cells (24 blocks).
4. **Wings** attach to the side hardpoints of a 1-cell-tall module; at most one pair for every two cells of length.
   The console mirrors them automatically.
5. **Landing gear:** at least **3 legs** under the hull, spread so the ship's centre of mass lies inside their triangle
   (the helm screen draws the triangle). Each leg folds up into its hardpoint in flight.
6. **The ramp** goes under the floor of a module on the bottom layer (a hold or an airlock), and lowers aft or down.
7. **Cells per keel:** Mk 1 up to **6 cells**, Mk 2 **12**, Mk 3 **20**, Mk 4 **32**. (This replaces the margins in
   `data/space/keels.json` with a cell count when modules exist; a hand-built hull still uses the zone.)
8. **Mass** is the sum of the blocks (SPACE_IDEAS_2 f.4): adding a module adds its blocks' mass, so a heavy ship needs
   more thrust.
9. **Removal:** the console can take back an end module (one with a single connection) and refund 75% of its bill;
   fittings inside drop as items first.

### The module list

Cells are W × H × L. Bills use our materials (`steel` and the space metals of SPACE_IDEAS_2 c.4); "elec" means the
electronics of GAP_REPORT 4.3. Stats are what the module's **stamped fittings** give; they change if the crew changes
the fittings.

| Module | Cells | Printed with | What it brings | Bill (Mk 1) |
|---|---|---|---|---|
| **Bridge** | 1 × 1 × 1 | a raked canopy of framed glass with 2 struts, helm seat and helm console, 2 crew seats with side consoles, a holo star table, status screen | the helm (required), 3 seats, a nav core | 24 steel, 16 hull glass, 4 logic cores, 8 circuit boards |
| **Bridge, wide** | 2 × 1 × 1 | a 14-wide wraparound canopy, helm in the middle, 4 crew stations, star table | as above, 5 seats | 40 steel, 30 glass, 6 cores |
| **Bunk room** | 1 × 1 × 1 | 2 bunk pairs (4 berths), 4 lockers, a porthole each side, ceiling light panel | **4 berths** (crew limit), 4 × 27 slots | 16 steel, 8 cloth, 4 seals |
| **Captain's cabin** | 1 × 1 × 1 | a bed with a privacy shutter, a desk with a wall terminal, a locker, a window | 1 berth, a personal log terminal | 18 steel, 8 cloth |
| **Galley and mess** | 1 × 1 × 1 | a counter with a food printer and a stove, a bolted table with 4 stools | food that heals more aboard (no hunger) | 16 steel, 4 circuit boards |
| **Hold** | 1 × 1 × 1 to 1 × 1 × 3 | pallet racks on both walls, 4 bulk crates, a cargo terminal, floor tie-down rings | cargo: 6 crates × 27 slots per cell | 20 steel per cell |
| **Hold with ramp** | 1 × 1 × 2 | as the hold, plus the boarding ramp in its floor and a red-lit ramp button | cargo and an entrance on the ground | 48 steel, 4 servos, 2 seals |
| **Airlock** | 1 × 1 × 1 | two airlock doors 4 blocks apart, a cycle panel each side, a suit rack, a charge dock | safe entry in vacuum | 18 steel, 4 seals, 2 circuit boards |
| **Engineering** | 1 × 1 × 1 | the reactor column, a battery bank, the breaker panel, the power board screen, fuel tank and fuel intake, a tool rack | power and fuel (required, or a reactor elsewhere) | 30 steel, 6 coils, 4 cores, 1 drive core |
| **Engine block** | 1 × 1 × 1 | 2 large drive nozzles on the rear face, 4 trim jets, a heat-sink grille, service catwalk inside | thrust **2 × 150 t** aft, the exhaust glow | 40 steel, 8 coils, 4 seals |
| **Lift pod** | hardpoint | one large down-facing nozzle in a short housing under any cell | **150 t** lift | 16 steel, 4 coils |
| **Wing pair** | hardpoints, 4 blocks out each side | a swept wing with a nav light at the tip, a fuel tank inside each, optional solar skin | +20 fuel cells, steadier in air (turn rate in air ×1.2) | 24 steel, 2 tanks |
| **Landing gear set** | 3 or 4 hardpoints | legs 3 blocks long with pads; a nose leg and two mains | landing without damage (required to land) | 12 steel, 3 servos |
| **Workshop** | 1 × 1 × 1 | the fabricator, the multitool cradle, a workbench, a tool rack, a scrap press | crafting aboard | 20 steel, 4 cores |
| **Lab** | 1 × 1 × 1 | an assay bench (samples into research), a specimen shelf, a holo panel | research points | 18 steel, 6 lenses, 2 cores |
| **Med bay** | 1 × 1 × 1 | a med pod, a medicine cabinet, a wall scanner screen | healing, cures | 18 steel, 4 biogel |
| **Life support** | 1 × 1 × 1 | the air plant trough, the air unit, scrubber vents, room gauge | air for **600 sealed cells** (Mk 1) | 20 steel, 4 seals, 2 cores |
| **Teleporter room** | 1 × 1 × 1 | a 3 × 3 pad and its console | beaming (exists as a block today) | 16 steel, 2 lenses, 1 core |
| **Spine corridor** | 1 × 1 × 1 | a straight corridor with doorways at both ends and on both sides | joins modules | 10 steel |
| **Ladder well** | 1 × 2 × 1 | a ladder and a floor hatch between two decks | a second deck | 18 steel |
| **Turret pod** | hardpoint (top or bottom) | a gunner seat inside a glass blister, the turret outside | a gunner station | 20 steel, 4 coils |

### A worked example: the corvette

```
side view (aft on the left, 1 character ≈ 2 blocks)

     ┌───────┬───────┬───────────────┬───────┬───────╮
 ◄═══│engine │engin- │  hold + ramp  │ bunks │ bridge ╲   glass canopy on the bridge's raked front
 ◄═══│block  │eering │               │       │         ╲
     └───┬───┴───────┴──┬──────┬─────┴───────┴──────┬───┘
         ▼ lift          ▼ main  ▼ lift / ramp         ▼ nose leg

top view (wings on the bunk room and the hold)

                    ┌──── wing ─────┐
     ┌───────┬───────┬───────────────┬───────┬───────╮
     │       │       │               │       │        ╲
     └───────┴───────┴───────────────┴───────┴───────╯
                    └──── wing ─────┘
```

- Five modules in a spine, six cells long: **engine block, engineering, hold with ramp (2 cells), bunk room, bridge**.
  That is a full Mk 1 keel.
- A wing pair spanning the hold and the bunk room; a 3-leg gear set (the nose leg under the bridge, two mains under the
  hold); three lift pods (under the engine block, the hold and the bunk room).
- **Size:** 48 long × 16 wide with wings × 9 tall with gear down. About 1,700 blocks, **about 320 t** (light hull plate
  0.2 t a block, fittings and machines on top).
- **Thrust:** 300 t aft from the engine block; **450 t of lift** from the three pods, so lift-to-weight is **1.4 at
  home** (1.2 needed) and about 8 on the Moon. (Numbers are targets for the balance pass, not settled.)
- **Crew:** 4 berths, 3 bridge seats, 1 gunner if a turret pod is added.

## 1.4 Ship stats and systems

Our ship screen shows these (they extend SPACE_IDEAS_2 f.3 and f.4 with what C and A add):

| Stat | From | Rule (proposed) |
|---|---|---|
| **Mass** | every block | sum, kept as a running total |
| **Thrust (aft, lift, side)** | nozzles and jets, by facing | small 40 t, large 150 t, trim jet 8 t |
| **Thrust-to-weight** | thrust ÷ (mass × gravity here) | lift ≥ 1.2 to take off from a world |
| **Turn rate** | helm gyro + gyro blocks, ÷ mass | wings add 20% in air |
| **Power supply / demand** | reactor, batteries, solar / every consumer | demand > supply trips the lowest-priority breaker |
| **Fuel** | tanks and wing tanks | 20 fuel cells a tank; a jump costs a set amount, as A's 100 of 1,000 |
| **Jump range** | the jump coil's mark | C's warp range rises only 1 → 1.5 over five marks: ours +1 system ring per mark |
| **Cruise charge** | the nav core's mark | C: 6 s at Mk 1 down to 4 s at Mk 5; ours the same idea |
| **Shield** | shield emitters | capacity, the delay before it recharges, recharge time (C's model: big ships have more capacity and shorter delays) |
| **Hull life** | hull blocks | each block has its own life; the screen shows the % of the hull intact |
| **Cargo** | containers aboard | total slots (C counts cargo as rows × columns × pages; ours is just the containers) |
| **Berths** | bunks, beds, cryo pods | **crew limit** (A's crew limit grows 2 → 12 with the hull; ours grows with the berths you build) |
| **Seats** | helm, crew seats, jump seats | how many can sit; standing crew stumble on a hard jump (no damage) |
| **Fittings** | machines aboard | C's "fitting capacity" is a good soft limit for later: each keel Mk allows a number of powered machines (Mk 1: 8, Mk 2: 16, Mk 3: 28, Mk 4: 48) |
| **Air** | life support | sealed cells kept fresh |

### What a ship must contain to fly

The helm screen ticks each line (SPACE_IDEAS_2 f.3 lists all the parts; these are the must-haves):

1. A **helm seat** at a **helm console** (exactly one helm; more are co-pilot seats).
2. **Lift thrust ≥ 1.2 × weight** here, and at least one aft nozzle.
3. A **fuel tank** with fuel in it.
4. A **power source** (reactor or batteries) covering demand.
5. A **nav core** (built into the bridge module) for cruise and jumps; a **jump coil** for jumps.
6. **Landing gear** to land without damage (it can take off without).
7. Not required but warned: an unsealed hull (crew need suits), no life support, no seats for everyone aboard.

---------------------------------------------------------------------------------------------------------------------

# 2. The catalogue

What to make, grouped. **F** = functional, **D** = decorative, **F/D** = works but mostly looks. "Exists" marks what
DokuQuest has today (often in the wrong colours). "Seen in" says which reference had the idea (never the look).
Colours refer to the palette in part 6 (dark panel `#2B3036`, orange strip `#FF8A1F`, blue strip `#2FA8FF`, carbon
`#202327`, screen green `#39FF6A`, holo blue `#4FC3FF`).

Model notes: a single block is a 32 × 32 textured cube or a box model in 1/16 pixels; a multi-block piece is a master
block with filler blocks (as beds and doors already work), drawn by one box model.

## 2.1 Hull and wall panel families

| # | Piece | What it is / does | Size | Look | F/D | Seen in |
|---|---|---|---|---|---|---|
| 1 | Hull plate (exists, recolour) | outer skin | 1 × 1 × 1 | **dark** grey 2 × 2 sub-panels, 1-px seams, rivets in the corners; 16 paint colours (exists) | F | A, C |
| 2 | Armoured hull plate (exists) | heavy skin, 2× life | 1 × 1 × 1 | thicker bevels, a recessed centre plate, bolts | F | C |
| 3 | Hull slope | 45° wedge | 1 × 1 × 1 | the plate's pattern sheared on the slope, a 2-px bright edge line | F | A (sloped hull panel tiles) |
| 4 | Hull slope, shallow | 2:1 wedge for noses and wings | 2 × 1 × 1 (two blocks) | as above | F | A |
| 5 | Hull corner, outer / inner | slope corners | 1 × 1 × 1 | as above | F | |
| 6 | Livery plate | hull plate with a paintable stripe band | 1 × 1 × 1 | a 6-px band at 2/3 height, in any of the 16 colours; bands meet across blocks | D | A (red trim lines), C (tinting) |
| 7 | Dark wall panel | the interior wall | 1 × 1 × 1 | `#2B3036` panel, one horizontal seam at 1/3, 2 small screw heads, faint brushed noise | D | owner's references |
| 8 | **Lit panel, amber** | wall panel with an orange light strip | 1 × 1 × 1 | the dark panel with a 4-px strip at rows 22 to 25: 2-px core `#FF8A1F`, 1-px glow `#FFB45C` either side; strips **join** with neighbours, end caps only at an edge | F/D (light 7) | C (cyan strip plate), owner |
| 9 | **Lit panel, azure** | as 8, blue | 1 × 1 × 1 | core `#2FA8FF`, glow `#8FD6FF` | F/D (light 7) | owner |
| 10 | Lit panel, vertical | upright strip for door frames and corners | 1 × 1 × 1 | a 3-px vertical strip down the middle | F/D | |
| 11 | Vent panel | wall with a grille; makes air flow sound | 1 × 1 × 1 | 7 dark slats in a frame, a slow fan shadow behind | D | A (ceiling vent 3 × 2 tiles), C (ceiling vent) |
| 12 | Pipe panel (exists) | wall with pipes | 1 × 1 × 1 | recolour: two pipes, one with a valve wheel | D | A (heavy pipe tiles that join) |
| 13 | Pipe run | connecting pipe (straight, bend, tee, cross) | 1 × 1 × 1, 4/16 thick | grey pipe with a coloured band (red fuel, blue coolant, green air) | D | A (pipes that join in 16 shapes) |
| 14 | Cable tray | ceiling or wall run of cables | 1 × 1 × 1, 3/16 deep | a perforated tray with 3 cables (black, orange, blue) | D | |
| 15 | Hazard edge | yellow/black diagonal stripe plate | 1 × 1 × 1 | 4-px stripes at 45°, worn edges | D | A |
| 16 | Hull rib | a structural frame across walls and ceiling every 2 to 3 blocks | 1 × 1 × 1, 4/16 deep | a darker girder with lightening holes and bolts | D | A (support girders) |
| 17 | Console wall | decorative wall of small screens and buttons | 1 × 1 × 1 | a small amber screen, a row of 6 lit buttons, a dial | D | C (console-face hull plates) |
| 18 | Server wall | a wall of server faces | 1 × 1 × 1 | 4 slots of drive fronts, green and amber pinpoint LEDs that blink (animated) | D | A (server rack 3 × 6 tiles), C |
| 19 | Greeble plate | exterior detail: vents, ducts, sensors | 1 × 1 × 1 | 4 variants: duct, sensor dome, exhaust grille, access hatch | D | A (ship greebles) |

## 2.2 Floors and gratings

| # | Piece | What / does | Size | Look | F/D | Seen in |
|---|---|---|---|---|---|---|
| 20 | Deck plate (exists, recolour) | plain floor | 1 × 1 × 1 | dark tread plate (raised diamond pattern) | F | C (floor plates) |
| 21 | **Carbon deck** | dark floor | 1 × 1 × 1 | a 2 × 2-px twill weave in `#16181B` / `#202327` / `#2A2E33` with a faint sheen | F | owner |
| 22 | **Runner deck, amber / azure** | carbon floor with a glowing line | 1 × 1 × 1 | the carbon deck with a 2-px emissive line down the middle (and a 1-px glow); lines join into runs and turn at corners; a placed arrow variant points to exits | F/D (light 4) | owner |
| 23 | Grating | see-through floor | 1 × 1 × 1 | 1/16-px bars every 3 px, a frame; you see pipes below | F | A, C (floor plate with grille) |
| 24 | Catwalk | half-height grating walkway with rails | 1 × 0.5 × 1 | grating plus two thin handrails on the open sides | F | A (rails), B |
| 25 | Loading stripe deck | edge-of-bay floor | 1 × 1 × 1 | tread plate with a yellow border line | D | A |
| 26 | Tie-down deck | hold floor | 1 × 1 × 1 | tread plate with a recessed ring in the middle | D | |
| 27 | Deck light | inset floor light | 1 × 1 × 1 | a frosted 6 × 6-px square, warm white | F (light 10) | |

## 2.3 Glass, cockpit and windows

| # | Piece | What / does | Size | Look | F/D | Seen in |
|---|---|---|---|---|---|---|
| 28 | Hull glass (exists) | clear, as strong as hull | 1 × 1 × 1 | `#9FD3E6` at 35% alpha, faint diagonal glints | F | A (dark tinted glass), C (glass) |
| 29 | **Framed viewport** | glass with a dark frame that joins | 1 × 1 × 1 | 3-px frame `#2B3036` on outer edges only (connected texture), clear centre | F | |
| 30 | **Canopy glass, raked** | glass slope for cockpits | 1 × 1 × 1 (45°) and 2 × 1 × 1 (shallow) | as 29 on a slope; a 1-px bright top edge | F | A (sloped glass), owner |
| 31 | Canopy glass corner | the corners of a canopy | 1 × 1 × 1 | | F | |
| 32 | **Canopy strut** | the bars across a cockpit window | thin: 3/16 × 1 × 3/16, straight or diagonal | dark metal with a hairline blue edge light | D | owner |
| 33 | Porthole | round window in a plate | 1 × 1 × 1 | a 20-px ring of bolts round round glass | F | A (retro-styled sets) |
| 34 | Smoked glass | darker glass for cabins | 1 × 1 × 1 | `#2A3A44` at 60% | F | A |
| 35 | Blast shutter | a shutter that slides over a window when wired | 1 × 1 × 1 per block | steel slats with hazard edges | F | |

## 2.4 Doors, hatches, airlocks, ramps

| # | Piece | What / does | Size | Look | F/D | Seen in |
|---|---|---|---|---|---|---|
| 36 | **Bulkhead door** | sliding door, opens on approach or button; wired | 2 × 3 × 1 (frame 3 × 3) | two leaves meeting in a zigzag, a thick frame with amber corner lights, a status lamp above (green open, red locked) | F | A (ship doors 5 × 5 tiles ≈ 2.5 × 2.5; tall doors 5 × 7), C (two hatch sizes) |
| 37 | Bulkhead door, narrow | for cabins | 1 × 2 × 1 (frame 2 × 3) | one leaf slides up | F | |
| 38 | **Airlock door** | seals; only one of a pair opens at a time | 2 × 3 × 1 | heavier: round window, wheel, yellow-black frame, red/green lamp | F | A (its space doors seal air in) |
| 39 | Airlock cycle panel | button panel beside an airlock; runs the cycle (seal, pump 4 s, open) | 1 × 1 wall panel, 4/16 deep | a small screen showing the pressure bar, 2 buttons | F | |
| 40 | **Floor hatch** | horizontal door between decks | 2 × 1 × 2 | an iris of 6 blades, or 2 sliding halves; a ladder under it | F | A (a floor hatch 7 × 2 tiles), C |
| 41 | **Boarding ramp** | folds out of a hull floor to the ground | 3 wide × 4 long, stows to 3 × 1 × 4 | tread plate with yellow edges and 2 hydraulic struts; lights along both edges | F | |
| 42 | Cargo shutter | roll-up door | 4 × 3 × 1 | horizontal slats, hazard stripes at the bottom | F | |
| 43 | Ladder rungs | ship ladder that works in zero-g | 1 × 1 × 3/16 | metal rungs on two rails | F | |
| 44 | Grab rail | handhold for zero-g corridors | 1 × 1 × 3/16 | a bent bar with a yellow grip band | F | |
| 45 | Docking field | an energy curtain that holds air across an open bay | 1 × N | a faint green sheet with scrolling lines | F | A (an energy curtain 1 × 12 tiles that holds air and gravity in an open bay) |

## 2.5 Lights

| # | Piece | What / does | Size | Look | Light | Seen in |
|---|---|---|---|---|---|---|
| 46 | Strip light (exists, recolour) | ceiling strip | 1 × 3/16 × 1 | a frosted bar; make warm white, amber and azure variants | 12 | A (long tube lights, 5 × 1 and 1 × 5 tiles) |
| 47 | Ceiling light panel | flat square ceiling light | 1 × 2/16 × 1 | a 24-px frosted square in a dark frame | 13 | A |
| 48 | Wall sconce, amber | small angled wall light | 1 × 1 × 4/16 | an orange-glowing slot under a hood | 9 | A (an orange-glowing wall light 2 × 1 tiles) |
| 49 | Emergency beacon | red rotating light, on when power fails or alarms | 1 × 0.5 × 1 | a red dome with a turning bright bar | 6, flashing | A (alarm) |
| 50 | Status lamp (exists) | green, amber, red | 1 × 1 × 1 | keep | 4 | |
| 51 | Floodlight | exterior and hold light, aimed | 1 × 1 × 1 | a rectangle lamp on a yoke | 15 | B (worklight, floodlight) |
| 52 | Nav lights | exterior blinkers: red to port, green to starboard, white aft | 4/16 cube | a lens on a stub | 4, blinking 1 s | |
| 53 | Edge light | thin glowing trim for slope corners and steps | 1 × 2/16 × 2/16 | a 2-px line, amber or azure | 5 | owner |
| 54 | Small LED | pinpoint light on consoles and walls | 2/16 cube | coloured | 2 | C (two kinds of small LED in every ship, 2 to 19 each) |

## 2.6 Seats

| # | Piece | What / does | Size | Look | F/D | Seen in |
|---|---|---|---|---|---|---|
| 55 | **Helm seat** (captain's seat) | sit to fly; the stick and throttle come up to your real hands | 1 × 2 × 1 | a high-backed bucket seat, padded `#3A4047` shell, orange piping, armrests with small lit button pads, a headrest with a blue strip | F | A (pilot chair 3 × 3 tiles; sitting opens the star map), C (one driving seat per ship) |
| 56 | Crew station seat | sit to use the console in front (sensors, engineering, comms) | 1 × 2 × 1 | lower back, swivel base | F | C (passenger seat; needs a fitting) |
| 57 | Jump seat | fold-down wall seat for crew during take-off | 1 × 2 × 4/16 folded, 1 × 1 × 1 down | a thin pad on a wall frame with two belts | F | |
| 58 | Bench seat | 2-seat bench bolted to the deck | 2 × 1 × 1 | metal frame, dark pad | F | A (a metal bench 6 × 3 tiles) |
| 59 | Gunner seat | in a turret blister; aims the turret | 1 × 2 × 1 | a seat on a ring mount with two hand grips | F | |
| 60 | Stool | galley seat | 1 × 1 × 1 | a post and a round pad | F/D | |

## 2.7 Living: berths, galley, medical

| # | Piece | What / does | Size | Look | F/D | Seen in |
|---|---|---|---|---|---|---|
| 61 | **Bunk pair** | two berths, stacked; sets respawn | 1 × 3 × 2 | a steel frame with two dark mattresses, a reading light (amber) in each, a curtain you can draw | F | A (a metal-framed bed 6 × 3 tiles ≈ 3 × 1.5) |
| 62 | Cabin bed | captain's bed with a privacy shutter and a shelf | 2 × 1 × 3 | a wider bed in a recess, lit underside | F | A (an upright pod bed 4 × 8 tiles) |
| 63 | **Cryo pod** | an upright sleep pod; a berth; you wake in one at the start | 1 × 3 × 1 | a capsule with a frosted window, blue inner glow, frost when cold | F | SPACE_IDEAS_2 a.3 |
| 64 | Galley counter | cooking station aboard | 2 × 1 × 1 | a steel counter with a hob and a food printer hatch (amber light) | F | A (kitchen counter) |
| 65 | Mess table | bolted table | 2 × 1 × 2 | a pedestal table, dark top with a bright edge | D | A (a metal table 4 × 2 tiles) |
| 66 | **Med pod** | lie in it to heal 2 HP a second and cure poisons | 1 × 1 × 3 | a padded couch under a clear half-shell with a blue scan ring that sweeps | F | A (a scanning bed 7 × 4 tiles) |
| 67 | Medicine cabinet | stores healing items, opens with a red cross | 1 × 1 × 4/16 | white box with a red cross, glass door | F | |
| 68 | Charge dock | refills suit energy and air at 10 a second | 1 × 2 × 1 | an upright frame with a cable arm, a green ring that fills | F | C (charge stands that refill health and stamina) |
| 69 | Wash basin | decoration (no hygiene stat) | 1 × 1 × 4/16 | | D | |

## 2.8 Storage

| # | Piece | What / does | Size | Slots | Look | Seen in |
|---|---|---|---|---|---|---|
| 70 | **Kit locker** | personal locker | 1 × 2 × 1 | 27 | a tall dark box, vented door, a name plate, a small lock light (red/green) | A (ship locker 4 × 3 tiles, 64 slots; wall locker 48) |
| 71 | **Cargo crate** | small crate | 1 × 1 × 1 | 27 | dark grey with orange corner caps and a stencilled number | A (crates 5 × 4 and 6 × 4 tiles, 32 and 48 slots), C |
| 72 | **Bulk crate** | big crate, stackable two high | 2 × 1 × 2 | 54 | ribbed panels, hazard corners, a handle each end, a little status screen | A, C (storage that upgrades in place: 30, 40, 50 slots) |
| 73 | Pallet rack | shelving for crates | 2 × 3 × 1 | 0 (holds placed crates) | orange uprights, dark beams | |
| 74 | **Tool rack** | wall rack that **shows** the tools on it | 2 × 1 × 4/16 | 6 (tools only) | a pegboard, tools drawn as their real models | |
| 75 | Suit rack | stands a suit set and its helmet | 1 × 2 × 1 | the 5 suit slots | a frame like a mannequin | A (mannequin) |
| 76 | Canister rack | holds fuel, gas and air canisters | 1 × 2 × 1 | 9 (canisters only) | round slots, coloured caps show contents | B (canister storage) |
| 77 | Wall cabinet | overhead locker | 1 × 1 × 4/16 | 9 | a flat door with a latch | A (cabinets 24 slots) |
| 78 | Specimen shelf | displays samples and plants in jars | 2 × 1 × 4/16 | 6 | glass jars with lit bases | |

## 2.9 Consoles, terminals, computers, screens

What each **shows** is in part 4. Screens are emissive (they light the face of whoever stands at them).

| # | Piece | What / does | Size | Look | F/D | Seen in |
|---|---|---|---|---|---|---|
| 79 | **Helm console** | the flight desk; with the helm seat it is the helm | 2 × 1 × 1 | an angled desk, a wide amber main screen, two small side screens, a throttle lever and a stick at the seat | F | A, C |
| 80 | **Star table** (replaces the nav table look) | holo map of the system and the stars | 2 × 1 × 2 | a round dark plinth with a blue ring; a holo sphere of the system turns 2 blocks above it | F | A (a planet hologram 4 × 4 tiles), C (a star-map hologram object) |
| 81 | Status screen | ship summary on a wall | 2 × 1 × 2/16 | green text on near-black, scrolling lines | F | A (wall display, blue text) |
| 82 | **Damage board** | the ship from above, broken cells red | 3 × 2 × 2/16 | a top-down wireframe in cyan, red blinking cells | F | C (the ship terminal's wireframe screen) |
| 83 | Power board | engineering screen: supply, demand, breakers, batteries | 2 × 2 × 2/16 | bars and numbers, amber | F | |
| 84 | Comms console | hails, station traffic, the crew list | 2 × 1 × 1 | a desk with a round speaker grille and a waveform screen | F | A (radar display) |
| 85 | Sensor console | contacts on a radar disc | 2 × 1 × 1 | a round green radar sweep | F | A (a small display that shows a radar) |
| 86 | **Holo sheet** | a floating blue panel that shows any one screen; placeable on any wall or desk | 2 × 1 × 2/16 (floats 2/16 off) | a translucent blue rectangle with corner brackets, scan lines, icons | F | C (holo sign and holo tablet, made from 1 wire and 1 glass sheet in the hand) |
| 87 | Wall terminal | small screen + keypad; logs, door codes, messages | 1 × 1 × 3/16 | green text screen, 12-key pad | F | A (keypad) |
| 88 | Ship computer (exists) | the 16-bit computer of SPACE_IDEAS_2 g | 1 × 1 × 1 + monitor and keyboard (exist) | restyle the case dark with an amber power LED | F | |
| 89 | Server rack | a computer's memory bank; decoration or extra memory | 1 × 2 × 1 | rows of drive bays, blinking LEDs | F/D | A (server 3 × 6 tiles) |
| 90 | Breaker panel (exists) | 8 breakers | 1 × 1 × 3/16 | a grey box, 8 levers with coloured caps | F | |
| 91 | Room gauge | air in this room: green, amber, red | 1 × 1 × 2/16 | a round dial with a three-colour arc | F | |
| 92 | Cargo terminal | lists every container aboard; search and send to the hold | 1 × 2 × 1 | an upright terminal, amber screen | F | |
| 93 | Ship assembly console | adds and removes modules (part 1.3) | 2 × 2 × 1 | a desk with a large blue holo of the ship above it | F | A (station console and expansion slots), C (ship terminal) |
| 94 | Teleporter console | pick a beam target | 1 × 1 × 1 | a lectern with a cyan screen | F | A (teleporter's dialog) |
| 95 | Big wall screen | decorative or mirrors any screen | 4 × 2 × 2/16 | a large screen with a slideshow of the system's worlds | F/D | A (a wall screen 8 × 4 tiles that cycles space pictures) |

## 2.10 Crafting, workshop and research

| # | Piece | What / does | Size | Look | F/D | Seen in |
|---|---|---|---|---|---|---|
| 96 | Fabricator (exists) | ship parts and electronics | 2 × 2 × 1 (restyle) | a cabinet with a lit print bay (orange) and a nozzle that moves while it works | F | C (ship bench), B (printers) |
| 97 | **Tool cradle** | the multitool upgrade station (part 3) | 2 × 1 × 1 | a bench with a clamp that holds the tool, 4 module sockets that light, a blue scan arm | F | C (a mod bench), A (upgrade screen) |
| 98 | Parts printer | large fabricator for modules, thrusters, landing gear | 3 × 3 × 2 | an open bay with a gantry that moves over the part as it prints | F | B (large printer) |
| 99 | Assay bench | turns samples into research points and codex entries | 2 × 1 × 1 | a desk with a sample drawer, a microscope arm, a green holo of a molecule | F | B (research chamber), A (a research bench 4 × 4 tiles) |
| 100 | Electronics bench | wire die, boards, cores (GAP_REPORT 4.3) | 2 × 1 × 1 | a bench with a magnifier lamp, a soldering arm, rolls of wire | F | A (a wiring bench) |
| 101 | Scrap press | breaks ship scrap and broken machines into metal and parts | 1 × 2 × 1 | a press with hazard stripes, a slot at the top | F | C (a recycler) |
| 102 | Repair bench | mends tools, suits and parts without the anvil | 2 × 1 × 1 | a bench with clamps and a welder arm | F | C (repair bench) |
| 103 | Suit bench (exists) | suits and suit mods | restyle | | F | |
| 104 | Refinery (exists) | fuel from crude | restyle | | F | C (refineries that upgrade in place, 6 tiers) |
| 105 | Workbench, ship | the ordinary crafting grid aboard, in metal | 1 × 1 × 1 | a steel bench with a vice | F | A (stations that upgrade in place) |

## 2.11 Teleport

| # | Piece | What / does | Size | Look | F/D | Seen in |
|---|---|---|---|---|---|---|
| 106 | Teleporter pad (exists) | beaming | 3 × 1 × 3 | restyle: a dark ring with a blue inner glow and 6 emitter posts | F | A (8 × 10 tiles ≈ 4 × 5) |
| 107 | Beam pad, portable (exists as an item) | a pad for a base | 1 × 1 × 1 | | F | |

## 2.12 Engines, reactor, fuel, power, life support

| # | Piece | What / does | Size | Look | F/D | Seen in |
|---|---|---|---|---|---|---|
| 108 | **Small drive nozzle** | thrust 40 t in its facing | 1 × 1 × 2 | a bell nozzle with a dark throat; the throat glows orange-white, a flame and heat shimmer grow with the throttle | F | A (booster flames as lit objects), C (engine plates, glowing engine block) |
| 109 | **Large drive nozzle** | thrust 150 t | 2 × 2 × 3 | a big bell with cooling fins and a blue inner ring | F | |
| 110 | Trim jet | 8 t, for turning and fine moves | 1 × 1 × 6/16 | a small square port that puffs white | F | |
| 111 | Engine housing | the block around nozzles | 1 × 1 × 1 | dark plates with **red glowing side slits** (C's engine plate idea) | D | C |
| 112 | **Reactor column** | power 400 units from fuel cells | 2 × 3 × 2 | a glass column with a turning blue core, two clamps, warning stripes at the base, a hatch for cells | F | A (a tall rotating machine pylon, 4 × 11 tiles) |
| 113 | Battery bank | stores 2,000 power-seconds | 1 × 2 × 1 | a cabinet of 4 cells with charge bars (green) | F | C (seven ship battery grades: 300 to 4,800) |
| 114 | Fuel tank (exists) | 20 fuel cells | 1 × 2 × 1 (restyle) | a dark cylinder with an amber gauge strip | F | |
| 115 | Fuel intake | the hatch you load fuel into; shows the level | 1 × 2 × 4/16 | a hatch with a dial; broken version for the start | F | A (fuel hatch 2 × 3 tiles; a broken one at the start) |
| 116 | Power conduit | carries power (as wire) | 1 × 1 × 1, 4/16 thick | a dark tube with an amber line that pulses when loaded | F | |
| 117 | Air unit | life support | 1 × 2 × 1 | a cabinet with a fan, a green status bar | F | B (oxygenator) |
| 118 | Air plant trough | living air source (slow, no power) | 2 × 1 × 1 | a trough with leafy plants under a grow light (pink-white) | F | |
| 119 | Gravity plate | gravity over a 9 × 9 floor | 1 × 1 × 1, under the deck | a plate with a faint blue grid | F | A (station gravity toggle) |
| 120 | Jump coil | jumps between systems | 2 × 2 × 2 | a ring of copper coils around a dark core that hums and arcs | F | |
| 121 | Shield emitter | ship shield | 1 × 1 × 1 | a dome emitter with a blue lens | F | C (shield parts), A (shield generator) |
| 122 | Solar skin | power from the sun on the hull | 1 × 2/16 × 1 | dark blue cells with silver lines | F | A, B |

## 2.13 Landing gear and exterior

| # | Piece | What / does | Size | Look | F/D | Seen in |
|---|---|---|---|---|---|---|
| 123 | **Landing leg** | folds down 3 blocks; a pad at its foot | 1 × 3 × 1 extended, 1 × 1 × 1 stowed | a strut with a piston and a hazard-striped knee, a round pad | F | |
| 124 | Landing skid | fixed skid for small craft | 1 × 1 × 3 | a curved rail | F | |
| 125 | Docking collar | joins two ships or a ship to a station; air passes through | 3 × 3 × 1 | a ring with clamps, green lights when sealed | F | A (docking bays on the station) |
| 126 | Sensor mast | antenna on the hull; doubles sensor range | 1 × 3 × 1 | a thin mast, a dish, a red tip light | F | B (sensor frames) |
| 127 | Turret | ship gun, manned or run by the computer | 2 × 1 × 2 | twin barrels on a dome mount | F | A (a turret 4 × 4 tiles), C (turret on every ship) |
| 128 | Landing pad, ground | a 7 × 7 pad you can call the ship to | 7 × 1 × 7 | dark concrete with a yellow ring and blinking corner lights | F | C (a beacon that marks a landing pad), B (landing pad) |

---------------------------------------------------------------------------------------------------------------------

# 3. Multitools

## 3.1 What the references do

### C (voxel space game): a beam in eight tiers, three mod slots, a mod bench

- One hand tool, a mining beam, in **8 tiers**. It also has separate cousins: a paint gun (3 tiers), a farming gun and a
  water gun; the scanner is worn gear, not a tool mode.
- **Per tier** (tier 0 → tier 7):

| | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|---|
| Beam length (cubes) | 5 | 7 | 9 | 10 | 11 | 12 | 13 | 15 |
| Damage to blocks | 0.45 | 0.74 | 0.97 | 1.37 | 1.95 | 2.97 | 3.88 | 5.60 |
| Hardest tier it cuts | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 7 |
| Energy per tick | 1 | 1.7 | 2.6 | 4.0 | 5.8 | 8.1 | 11.2 | 15.2 |

  Damage grows about ×1.4 a tier (×12 overall); energy grows a little faster than damage, so higher tiers cost more to
  run. Each tier has its own **beam colour** (cyan, green, blue, violet, orange, gold, pale blue, bright cyan), which is a
  good cheap way to show the tier.
- **Recipes chain:** each tier is made from the one before plus electronics of its tier (wiring and lenses at first;
  boards, capacitors, processors later; exotic-matter cells at the top). The lens count doubles each tier (1, 2, 4, 8,
  16, 32, 64).
- **Mods:** mods are items fitted at a **mod bench**; tools found in the world come with **2 or 3** already fitted:

| Mod | Grades | Effect |
|---|---|---|
| Range | 1 to 5 | +1 to +5 beam length |
| Yield | 1 to 5 | +10% to +50% drops |
| Mining speed | 1 to 5 | +10% to +50% damage to blocks |
| Stone speed | 1 to 5 | +10% to +50% on stone only |
| Tier | 1 to 3 | cuts 1 to 3 tiers harder |

  Gear mods work the same way: jetpack fuel (+5% to +20%), jetpack time, suit light distance and angle, suit shield.
- The **scanner** (8 grades) finds ore: range 500 → 1,200, energy per scan 20 → 5.

### A (side-on space sandbox): one tool, several modes, an upgrade tree

- One tool does **dig** (a 2 × 2 tile area; alt-fire 1 × 1), **place** blocks and objects, and **scan** (inspect).
  Base: block damage 1.2 per hit, a hit every 0.25 s, **range 10 tiles** (≈ 5 blocks).
- **Upgrades** are bought with **upgrade modules** (an item found in chests and missions), in a tree:

| Branch | Steps (cost in modules) | Effect |
|---|---|---|
| Power | 8, 16, 32 | block damage 2.4, 3.6, 4.8 (+100%, +200%, +300%) |
| Size | 12, 24, 48 | area 3 × 3, 4 × 4, 5 × 5 |
| Range | 6, 12, 24 | +2, +4, +6 tiles |
| Utility | 3, then 3, then 3 | liquid collection, then **paint mode**, then **wire mode** |

  The whole tree costs **191 modules**. Paint and wire modes turn the one tool into the building tool as well.

### B (planet-crafting game with a backpack): modes and three augment slots

- The tool runs on the backpack's power. **Modes:** dig (collect soil and resources), add, flatten; paint (in creative).
- **Three augment slots on the tool.** Augments, all found or researched:
  - wide brush, narrow brush (bigger or finer);
  - speed boost;
  - drill strength 1, 2, 3 (to dig the three grades of hard ground);
  - an inhibitor (collect resources without changing the ground);
  - alignment (shape the ground along the planet's curve);
  - an analyser that picks out a ground colour;
  - a levelling block, placed in the world, that sets the height flatten uses.

## 3.2 Our multitool

**Working name: the Multitool.** One held tool that does the space jobs. It does **not** replace picks, axes and
swords (DokuQuest's mixed-part tools stay the main tools on the home world); it is the off-world kit: it runs on energy,
works in a suit's gloves, and adds modes the old tools do not have.

### Modes (cycled with one key, or a radial on the controller)

| Mode | What it does | Notes |
|---|---|---|
| **Cut** | a beam that mines blocks at a distance | speed and hardest tier by the tool's mark; hold to cut; overheats if held for long (vents with a puff) |
| **Build** | place blocks from the bag, at range, in lines and flat squares (drag from first to last) | the "snap guide" module adds walls and hull planes; respects the ship's zone |
| **Weld** | the hull welder's job: fill gaps with patch plate, mend damaged hull blocks | today's `hull_welder` becomes this mode |
| **Scan** | point at a block, creature or plant for its codex entry and a sample; a pulse shows ores near you | today's `ore_scanner` becomes this mode |
| **Salvage** | pick up a placed ship fitting **with its contents and settings** (a locker keeps its items, a screen its program) | the way to refit interiors without losing things |
| **Paint** | recolour hull plates, livery bands and lit panels (16 colours) | unlocked by a module |

A modest **stun pulse** can be added as a module, but weapons stay weapons (house rule: combat kept modest).

### Marks

Marks follow DokuQuest's tool tiers and the space metals (SPACE_IDEAS_2 c.4). Numbers are proposals for balance.

| Mark | Made from | Range | Cut speed (× a steel pick) | Hardest tier | Energy cell | Drain while cutting | Module slots | Beam colour |
|---|---|---|---|---|---|---|---|---|
| 1 | steel, copper wire, a lens, a circuit board | 5 | 0.8 | 4 (steel) | 200 | 4 a second | **2** | amber `#FF8A1F` |
| 2 | moonsilver, logic core, 2 lenses | 6 | 1.2 | 6 (adamantite) | 350 | 5 | **2** | pale blue `#8FD6FF` |
| 3 | sunbrass, 2 logic cores, coil, 4 lenses | 7 | 1.7 | 7 (sunbrass ores) | 500 | 6 | **3** | gold `#FFD24A` |
| 4 | nebulite, a nebulite core, 8 lenses | 8 | 2.4 | 8 | 750 | 7 | **3** | violet `#B07CFF` |
| 5 | starheart, 2 nebulite cores, 16 lenses | 10 | 3.2 | 9 | 1,000 | 8 | **4** | white-cyan `#AFFFF6` |

- **Energy:** the tool's own cell; it draws from the suit's energy when empty; recharges at a charge dock or slowly
  from the suit. Cutting drains as listed; build, weld and scan cost 1 per use; paint is free.
- **Each mark is the last one plus parts**, as C's chain (no loss of modules when you upgrade: they move across).
- **The model** is procedural low-poly: a grip and trigger, a body whose plating takes the mark's metal colour, an
  emitter whose ring glows the mode's colour, and a small screen on the top that shows the mode icon and the charge.
  It is held in the real hands in first person.

### Modules (fitted at the tool cradle)

| Module | Grades | Effect | Made from |
|---|---|---|---|
| **Focus lens** | I, II, III | +1, +2, +3 range | lenses, moonsilver |
| **Wide emitter** | I, II | cut 1 × 3, then 3 × 3 (a plane facing you) | coils |
| **Hard-rock driver** | I, II | cut 1 or 2 tiers harder than the mark | sunbrass, nebulite |
| **Overdrive** | I, II, III | +20%, +40%, +60% cut speed, +25% drain | coils, cores |
| **Yield sieve** | I, II | +15%, +30% chance of an extra ore drop | lenses |
| **Clean cut** | — | the cut block drops itself (an ore block, a crystal) instead of what it would drop | a logic core |
| **Coolant loop** | I, II | holds the beam 50% / 100% longer before it overheats | frost fuel, seals |
| **Cell extender** | I, II | +50% / +100% energy | power cells |
| **Snap guide** | — | Build mode places whole walls, floors and hull planes to the ship's grid | a logic core |
| **Survey lens** | I, II | Scan pulse 16 → 32 → 48 blocks, and shows ore kind | lenses, fire opal |
| **Paint nozzle** | — | unlocks Paint | dyes, a circuit board |
| **Salvage grip** | — | unlocks Salvage | servo, seals |
| **Stun pulse** | — | a short-range knock-back and slow (no damage) | coil, power cell |

Rules: one of each module kind per tool; grades of a kind replace each other. Slots are the limit, so players choose a
"miner", "builder" or "explorer" fit. A module can be taken out at the cradle without loss.

### The tool cradle (catalogue #97)

- A 2-wide bench. Use it: your real hands set the tool into the clamp; a panel shows the tool on the left, its slots in
  the middle (2 to 4, each a socket that lights when filled), and the modules in your bag on the right.
- **Controller:** d-pad between slots and the module list, A fits, B removes, Y upgrades the mark (shows the bill).
- It also **upgrades the mark** (the parts above) and **repairs** the tool.
- One aboard the starter ship once the workshop is powered (a repair step of the story), and in every station's
  workshop.

---------------------------------------------------------------------------------------------------------------------

# 4. Computers and ship-system screens

## 4.1 What the references' screens do

| Reference | Screen | What it lets you do |
|---|---|---|
| A | **Pilot chair** | sitting opens the **star map**: zoom from the galaxy to a system to a planet; each planet shows its danger tier, weather, air and a short blurb; bookmarks you can name; a jump dialog that states the fuel cost and asks you to confirm; buttons to centre the map on the ship or on the current quest |
| A | **Ship AI console** | a home page, a missions list (replay finished missions), the **crew roster** (each crew member's job and perk, dismiss, change uniform) |
| A | **Teleporter** | a list of places: the ship, bookmarked teleporters, the planet below, party members' ships |
| A | **Station console** | the station's systems: gravity on/off, hide the expansion slots |
| A | Logic and displays | wired AND, OR, NOT, XOR, latch, delay, timers, counters, switches, buttons, keypads (a number code), sensors (light, liquid, proximity), alarms; many "screens" are just lights on a wire (a display lights up when its input is on) |
| C | **Ship terminal** | reshape and repaint the voxel hull |
| C | **Ship bench** | a holo of the ship with its part slots (engine, shield, cargo, laser...), each with its mark and stats; craft parts and ship blocks; a **fitting counter** |
| C | **Galaxy hologram** | the star map as an object |
| C | Holo sign and holo tablet | cheap floating panels to put text on |
| C | TV, computer desk | animated emissive screens (see part 6) |
| B | Sensors and repeaters | button, count, delay, proximity repeaters; battery, power and storage sensors; a power switch |

## 4.2 Our ship OS: one system, many screens

Every console runs **the same ship OS**; a console shows the app it was built for, and the **holo sheet** (catalogue
#86) and the **big wall screen** (#95) can mirror any app. All of them are use points (SPACE_IDEAS_2 f.5): look and
press use, your body steps up, your hands go to the panel; the d-pad moves a highlight, A presses, B steps back; a
mouse clicks directly. Screen state lives on the host, so the whole crew sees the same thing.

| App | On | Shows | Lets you |
|---|---|---|---|
| **Helm** | helm console | speed, altitude, thrust-to-weight here, fuel, power, heat; the landing-gear triangle; a horizon ladder | fly (seat), set cruise, lower gear and ramp, toggle exterior lights |
| **Pre-flight** | helm console (page 2) | the must-have list of 1.4, each with a tick or a cross and why | — |
| **Star map** | star table, helm | the system as a turning model; planets with kind, danger, air, temperature, gravity, a blurb, the codex % found; jump range rings | pick a target, bookmark, plot a jump (shows the fuel cost and asks to confirm) |
| **Sensors** | sensor console | a radar disc: ships, stations, debris, creatures; range by masts fitted | mark a contact, hail it |
| **Comms** | comms console | hails, station traffic, docking permission, the crew's messages | answer, request docking |
| **Power** | power board, breaker panel | supply vs demand bars, each consumer's draw, battery charge, the 8 breakers and their priority | reset breakers, set priorities, start the reactor |
| **Damage** | damage board | the ship from above (and per deck), broken hull cells red, faulted systems blinking with what is wrong | mark a fault for a crew member |
| **Air** | room gauge, life support | each sealed room green, amber or red; air left; leaks | seal or vent a room, cycle an airlock |
| **Cargo** | cargo terminal | every container aboard with its contents; free slots | search, pull an item to this terminal's tray |
| **Crew** | wall terminal, captain's cabin | crew list, berths, who is aboard, permissions (owner, crew, visitor) | change permissions, assign berths |
| **Assembly** | ship assembly console | the ship as cells (top and side views), open ports blinking, mass and thrust totals | add, remove or move a module (part 1.3) |
| **Teleporter** | teleporter console | places in range (the beam site, bookmarked pads, the station) | beam, bookmark |
| **Codex** | assay bench, any wall terminal | scanned creatures, plants, ores, worlds | read, sort |
| **Logs** | wall terminal | the ship's story log, repair list, data shards read | read |
| **Program** | ship computer | the 16-bit computer of SPACE_IDEAS_2 g; its devices can read every app's numbers and press its buttons | write and run programs |

**Systems management in short.** Three layers, each optional for a crew that wants less: (1) automatic: power is
shared out by breaker priority, life support runs by itself, faults are rare (about one per 10 minutes of flight);
(2) hands-on: panels, levers and breakers for players who like to run the ship by hand (SPACE_IDEAS_2 f.5); (3)
programmed: the ship computer can watch and act on any app (auto-shed load, auto-cycle airlocks, an autopilot to a
bookmark).

---------------------------------------------------------------------------------------------------------------------

# 5. Planet content

## 5.1 How the references lay out ores and materials

| Reference | Shape of the ladder |
|---|---|
| C | Ores come in **groups of four per tier**: tier 1 coal, iron, aluminium, copper; tier 2 silver, gold, tin, silicon; tier 3 titanium, magnetite, quartz, sulphur; tier 4 four radioactive metals; tier 5 four gems (diamond, ruby, emerald, sapphire); tier 6 four kinds of exotic matter; tier 7 a **glowing** variant of every ore. **Each planet kind carries two groups** (a crystal world: tier 1 and the gems; a scorched world: tiers 2 and 4; a barren world: tiers 3 and 4; an ocean world: tiers 1 and 3; a living alien world: tier 4 and a few gems), the rarer ones deeper; the home-like world has all. Ores smelt one to one in 8 to 20 s. Electronics climb in steps, each step from **one of every metal of a tier** (a wire from iron, aluminium and copper; a connector from gold, silicon and tin; a capacitor from the four tier-3 metals; a transistor from the four tier-4 metals; a gem plate from the four gems) |
| A | **One signature metal per danger tier** (tier 1 iron, 2 tungsten, 3 titanium, 4 a hardened steel, 5 **three alternatives, one per kind of tier-5 world**, 6 a solar metal); a **core layer** at the bottom of every world with a story ore; moons carry **only the jump fuel** crystal; asteroid fields copper, silver and gold. World kinds by danger: 1 lush garden, 2 forest and desert, 3 ocean, savannah and snow, 4 jungle, toxic and alien, 5 arctic, tundra and midnight, 6 volcanic, magma, the ruined city; barren worlds and moons are danger 1 |
| B | **Natural** resources (dug) → **refined** (smelted) → **composite** (a lab combines natural, refined and a gas). Gases come from a condenser on worlds with that gas in the air. Each world has one or two exotic natural resources. Crops come from seeds found on each world |
| D | Ores in **pairs** of equal alternatives per tier (a world gets one of each pair); bars take 3 to 5 ores |

What to take: C's **"each world kind has its own short list"** and its **electronics steps**; A's **one headline metal
per danger ring** and **moons as fuel worlds**; B's **gases as a third resource kind** and **one exotic per world**;
D's **alternatives** so not every world needs every ore.

## 5.2 What DokuQuest has, and the ladder we propose

DokuQuest's home ladder (`data/metals.json`): tin, zinc, bismuth, gold (tier 1); copper, pig iron, thallasium (2);
silver, iron (3); steel (4); mithril, cinderite (5); adamantite (6); alloys bronze, brass, bismuth bronze, black bronze,
rose gold, sterling silver. In blocks: 38 ore blocks, including the space ones already added (`moonsilver_ore`,
`heliotite_ore`, `fire_opal_ore`, `nebulite_ore`, `frost_fuel`).

**Space ladder** (SPACE_IDEAS_2 c.4 and GAP_REPORT 4.2 names kept; new ones marked **new**):

| Tier | Metal or gem | Ore block | Where | Bars / use | In DokuQuest |
|---|---|---|---|---|---|
| 4 (light) | star iron | `star_iron_ore` in meteorite craters | home meteorites, ship debris | first hull plates, light armour | planned |
| 6 (light) | moonsilver | `moonsilver_ore` | airless moons | Mk 2 multitool, light hull, jump coil | **exists** |
| 6 side | moon garnet | `moon_garnet_ore` | moons, in crater walls | lens upgrade (Survey lens II) | planned |
| 7 | heliotite → sunbrass (alloy with copper) | `heliotite_ore` | cold dust worlds, hot airless rock | Mk 3 multitool, Mk 2 engines | **exists** |
| 7 side | fire opal | `fire_opal_ore` | volcanic moons | heat modules, Survey lens II | **exists** |
| 7 side | **ferrospar** (new) | `ferrospar_ore`: rust-red rock with dark metallic flecks | cold dust worlds, deep | **hull-grade structural metal**: armoured hull plate Mk 2, landing gear, ribs | new |
| 7 side | **cold quartz** (new) | `cold_quartz_cluster`: pale blue-white crystals in ice | ice shell worlds | coolant loops, screens (the glass of holo sheets), lenses | new |
| 8 | nebulite | `nebulite_ore` | under ice shells; far-ring worlds | Mk 4 multitool, jump drive Mk 2 | **exists** |
| 8 side | voidglass | `voidglass_vein` | radiation worlds | radiation baffles | planned |
| 8 side | **sporesilk** (new, biological) | harvested from giant fungus | toxic spore worlds | seals and suit linings that do not crack in cold | new |
| 9 | starheart | `starheart_ore` | shattered worlds, deep | Mk 5 multitool, jump drive Mk 3 | planned |
| — | ring crystal, prism crystal | crystal clusters | crystal worlds | jump cells, lasers, lamps | planned |
| — | cloudgold | scooped | hot cloud worlds | computer cores | planned |
| — | abyssal pearl, umbral pearl | — | ocean trenches, rogue worlds | pressure braces, stealth | planned |

**Alternatives (D's idea).** At tier 7 a system has heliotite **or** ferrospar as its common metal (both make tier-7
gear; sunbrass favours engines and tools, ferrospar favours hull and gear). At tier 8, nebulite **or** voidglass. So two
players' saves differ and trading at stations matters.

**Electronics ladder** (C's step idea, our parts; GAP_REPORT 4.3 has the first steps):

| Step | Part | Made from | Used in | In DokuQuest |
|---|---|---|---|---|
| 1 | copper wire | copper | everything electric | **exists** |
| 2 | circuit board | wire, redstone, fired clay board | panels, screens, the fabricator | **exists** |
| 3 | logic core | board, gold, quartz | nav core, computers, Mk 2 multitool | **exists** |
| 3 | copper coil | wire, iron | thrusters, coils | **exists** |
| 3 | focus lens | glass, polished | lenses, teleporter | **exists** |
| 3 | pressure seal | resin or slime, leather | doors, suits | **exists** |
| 4 | **power cell** | copper, zinc, redstone, acid | batteries, the multitool | planned (GAP_REPORT) |
| 4 | **servo** | coil, iron gear | doors, ramp, landing gear | planned |
| 5 | **lattice chip** (new) | logic core, moonsilver, cold quartz | holo sheets, assembly console, Survey lens | new |
| 6 | **sun core** (new) | lattice chip, sunbrass, fire opal | reactor column, jump coil Mk 2, Mk 3 multitool | new |
| 7 | **weave core** (new) | sun core, nebulite, ring crystal | jump drive Mk 2, Mk 4 multitool | new |
| 8 | **heart core** (new) | weave core, starheart | Mk 5 parts | new |

## 5.3 By planet kind

The kinds are GAP_REPORT 2.3's. For each: what to add. "Has" lists what DokuQuest already has for it.

### Airless rock (moons)
- **Ores:** moonsilver, moon garnet, frost fuel in shadowed crater floors (A: moons are fuel worlds), star iron in fresh
  craters. *Has:* regolith, moonsilver ore, frost fuel.
- **Natural blocks:** packed regolith, highland rock (pale), mare rock (dark), crater glass (black glassy), ejecta
  boulder, **dust drift** (a regolith layer that slides like sand).
- **Plants:** none. **Liquids/gases:** none. **Creatures:** rock mites (small, in caves), a silent crawler.

### Cold dust world
- **Ores:** heliotite or ferrospar, iron-rich rock, salt. **Gems:** none common.
- **Natural blocks:** red dust, oxide rock, oxide sandstone, salt crust, salt block, fossil block, dirty ice, dry frost,
  **wind-carved rock** (striped).
- **Plants:** lichen crust (a creeping ground cover), **rust reed** (a dry stalk crop that grows in brine), dust bulb
  (a hardy tuber crop).
- **Liquids/gases:** brine (stays liquid to −20 °C); a thin carbon-dioxide air (gas canister source).
- **Creatures:** burrowing grazers, a dust skate (gliding), a sand-swimming ambusher.

### Ice shell world
- **Ores:** nebulite under the ice, cold quartz in it. **Natural blocks:** clear ice, pressure-ridge ice, snow bridge
  (gives way), frost fuel, **slush** (slow to walk through), **blue ice** (slippery).
- **Plants:** frost moss, **ice berry** (a crop that ripens only below 0 °C), a glowing under-ice kelp.
- **Liquids/gases:** liquid methane lakes (freezing), deep warm water under the shell.
- **Creatures:** ice crawlers, under-ice swimmers, a big shelled grazer.

### Volcanic moon
- **Ores:** fire opal, sulphur crystal, a **heat-forged glass** found as nodules. **Natural blocks:** sulphur crust,
  cinder rock, gas vent, gas shell (bursts), ash block, cooled lava crust.
- **Plants:** ember cap (a fungus that glows near lava), **char root** (a crop grown in warm ash).
- **Liquids/gases:** lava, ember oil (fuel); sulphur gas from vents (a poison cloud).
- **Creatures:** lava-swimmers, a stone-backed beetle, fire-mites.

### Crystal world
- **Ores and gems:** prism crystal, ring crystal, cold quartz; gem clusters. **Natural blocks:** crystal soil, prism
  cluster, prism glass, quartz spire, crystal log and crystal canopy.
- **Plants:** **chime flower** (rings in the wind), glass grass, crystal fruit tree. *Has:* crystal grass, charnia and
  neon moss in the End can be re-coloured here.
- **Creatures:** crystal-backed grazers, a flying shard swarm.

### Toxic spore world
- **Ores:** sporesilk (harvested), a soft green copper-like ore. **Natural blocks:** spore soil, fungus stalk, fungus
  cap, fungus gills, resin, wax, glowcap.
- **Plants:** giant puffball (bursts into a poison cloud), **spore wheat** (a crop that needs spore soil), bladder pod.
- **Liquids/gases:** biogel pools (heal slowly), spore clouds.
- **Creatures:** gel creatures, spore beetles, a big slow fungus grazer.

### Ocean world
- **Ores:** abyssal pearl, salt, a dark manganese-like nodule on the sea floor (new: **deep nodule**).
- **Natural blocks:** kelp mat, abyssal mud, methane ice, pearl clam, **reef stone** (porous, coloured).
- **Plants:** sea lettuce (a crop on rafts), tall kelp, glow coral.
- **Creatures:** drifting jellies, a reef grazer, a long eel, a deep giant.

### Hot airless rock
- **Ores:** heliotite, sunglass sand. **Natural blocks:** sunglass sand, fused glass, glowing rock, scorched rock.
- **Plants:** none. **Creatures:** heat-mites.

### Hot cloud world (gas)
- **Resources:** cloudgold from a fuel scoop; gas cells. No surface. Floating platforms only.

### Radiation, dark rogue, shattered, locked and living alien worlds
- **Radiation:** voidglass, rad water, glowing rock, mutated plants (a glowing crop with a radiation cost).
- **Dark rogue:** umbral pearl, black soil, lantern tree log and glow leaves, lure bloom.
- **Shattered:** starheart deep in floating chunks; belt rock.
- **Living alien worlds:** re-coloured home biomes (GAP_REPORT 2.3) with new crops (two per world, from seeds found
  there, as B does).

## 5.4 Crops and plants to add (summary)

Ten crops is enough for the first space pass, each tied to a world kind and needing its soil or climate:

| Crop | World | Needs | Gives |
|---|---|---|---|
| Rust reed | cold dust | brine nearby | fibre (rope, suit padding) |
| Dust bulb | cold dust | red dust | food that heals 3 |
| Ice berry | ice shell | below 0 °C | food, a cold-resist drink |
| Char root | volcanic | warm ash | food, ember oil when pressed |
| Chime flower | crystal | crystal soil | dye, lens polish |
| Spore wheat | toxic | spore soil | flour, spores |
| Bladder pod | toxic | wet spore soil | biogel |
| Sea lettuce | ocean | water raft | food |
| Glow melon | radiation or living alien | light | glowing dye, food |
| Hydro greens | any ship or base | a hydroponic tray (new block, 2 × 1 × 1, pink-white grow light) | food aboard; also feeds the air plant |

## 5.5 Liquids and gases

DokuQuest has water, lava and acid. GAP_REPORT 3.5 lists deep crude, ember oil, liquid methane, tar, biogel, brine,
rad water and a healing spring; A's set is very close (fuel, healing, poison, slime, swamp water, tar, milk) and B
treats **gases** as their own resource (hydrogen, nitrogen and others from a condenser). Add to that list:

- **Gases as canister resources** (no gas simulation): a condenser block placed on a world fills gas cells with what
  that world's air holds (a thin dust world: carbon dioxide; an ice world: methane; a volcanic moon: sulphur; a cloud
  world: hydrogen). Gases feed the chemistry steps (seals, composites) and fuel.
- **Coolant** (a made liquid): a pale blue liquid from frost fuel and water, used by coolant loops and the reactor.

## 5.6 Creatures by planet kind

Kinds only (the alien creature kit of GAP_REPORT 5.2 builds them from body plans; no phantoms, nothing that preys on
sleepers):

| World | Grazers | Hunters | Small life | Big one |
|---|---|---|---|---|
| Airless rock | — | — | rock mites | a silent crawler |
| Cold dust | burrowing grazer | sand-swimming ambusher | dust skates | a dune beast |
| Ice shell | shelled grazer | under-ice swimmer | ice crawlers | a deep swimmer |
| Volcanic | stone-backed beetle | lava swimmer | fire-mites | a magma wyrm |
| Crystal | crystal-backed grazer | shard swarm | chime flies | a crystal walker |
| Toxic spore | fungus grazer | spore beetle | gel blobs | a puffball giant |
| Ocean | reef grazer | eel | drift jellies | a deep giant |
| Radiation | glowing grazer | mutant stalker | glow mites | — |
| Space | — | void rays | drift jellies | a hull leech (small; damages hull) |

---------------------------------------------------------------------------------------------------------------------

# 6. Art direction

## 6.1 What the references' interiors are made of

- **A** draws ships as dark machinery: background walls in near-black greys (`#1C1C1C`, `#25282A`, `#333333`,
  `#505050`, `#737373`, `#9B9B9B`), outlined by a **red trim** (`#331117`, `#581E29`, `#733231`, `#9E4D4A`, `#C96B61`),
  with **lit blue** fins outside (`#0042C9`, `#1371FF`, `#4BB5FF`) and **green** pinpoint lights (`#64FD4D`,
  `#02AC28`). Its space furniture uses three looks:
  - white-and-orange pieces: light greys `#E6E6E6`, `#B6B6B6`, `#7B7B7B`, dark `#151515`, `#373737`, with
    orange bands `#AF4E00`, `#EA9931`, `#FDD14D` and amber screens;
  - blue-grey pieces: `#657988`, `#434D5E`, `#313247`, `#303030`, with a red warning light `#932625` and
    yellow-khaki stencils `#D8C784`, `#BB9F57`;
  - sleek dark pieces: near-black screens `#151515` with blue text `#008CD9`, `#60B8EA`.
  Every lit part is a separate light layer drawn full-bright over the sprite.
- **C** paints ship voxels as **light greys meant to be tinted** (`#AEACAA`, `#97A4A5`, `#62686D`), with console faces
  that carry an orange screen and a blue strip; its engine plate is near-black (`#13171C`, `#090C0E`) with **deep red
  glowing slits** (`#4A181D`). Its screens and holos are colour-coded: **cyan** for ship and tech (`#00B4BE`,
  `#0386A2`), **bright green** for life and medicine (`#00FF18`), **amber** for resources (`#A08831`, `#C1D630`), **red**
  for danger (`#8E1905`). Holo panels are deep navy (`#08172F`, `#0D284F`) with cyan line art (`#2A8DA2`) and **corner
  brackets**, a **hex-grid** background and orange item icons. Animated screen sheets hold: arrows marching, rings
  filling, bar graphs, a scrolling waveform, a radar grid with a blip, equaliser bars.

## 6.2 Our palette

Proposed, our own. Hex values for the code-painted tiles and for models.

| Role | Colours |
|---|---|
| **Hull, dark** (interior walls, ship furniture) | seam `#15181B`, deep `#1E2226`, panel `#2B3036`, panel light `#3A4047`, bevel highlight `#4C535B` |
| **Hull, light** (exterior option, the scout's look) | `#8C939A`, `#A9B0B6`, `#C9CED2`, seam `#5E656C` |
| **Carbon floor** | `#16181B`, `#202327`, `#2A2E33`, sheen `#353A40` |
| **Amber accent** (light strips, buttons, warnings) | off `#5A3410`, dim `#B85A0E`, core `#FF8A1F`, glow `#FFB45C`, hot centre `#FFE2B8` |
| **Azure accent** (light strips, holo, engines) | off `#0F2C47`, dim `#1663A8`, core `#2FA8FF`, glow `#8FD6FF`, hot centre `#E0F4FF` |
| **Screen, terminal** | background `#06140B`, text `#39FF6A`, dim text `#1E8A3A`, scan line `#0B2414` |
| **Screen, amber** | background `#1A0F00`, text `#FFB000`, dim `#8A5A00` |
| **Holo** | fill `#0B2A44` at 40% alpha, lines `#4FC3FF`, bright `#BFEAFF`, corner brackets `#8FD6FF` |
| **Status** | green `#3BE36B`, amber `#FFB31A`, red `#FF3B30` |
| **Hazard** | yellow `#F2C200`, black `#1B1B1B`, worn `#8A7A2A` |
| **Glass** | `#9FD3E6` at 35% alpha, smoked `#2A3A44` at 60%, frame `#2B3036` |
| **Engine glow** | throat `#FFF1D6`, flame `#FF9A3C` → `#FF5A1F`, blue ring `#2FA8FF` |

**Colour discipline: 80 / 15 / 5.** About 80% of what you see aboard is the dark hull greys and carbon, 15% the light
greys of fittings and the glass, 5% the accents. One accent per room reads as intended (amber in engineering and the
hold, azure on the bridge and in the cabins); mixing both everywhere reads as a toy.

## 6.3 Panels and trim (32 × 32 tiles)

- **Panel grid.** A 32-px face is 2 × 2 sub-panels of 16 px, or one big panel with one seam at row 10. Seams are 1 px of
  `#15181B` with a 1-px highlight `#4C535B` on the top and left of each panel (light comes from above). Rivets or screw
  heads 1 px, 3 px in from the panel corners. A faint 1-px brushed noise (±4 in value) keeps big walls from looking
  flat.
- **Variation.** Make 3 random variants per panel (a vent slot, a small label plate, a dent) and pick by position so
  walls do not repeat in an obvious grid.
- **Ribs** every 2 to 3 blocks along a corridor (catalogue #16) do more for the "ship" look than any texture.
- **Livery bands** on the outside: a 6-px band at two-thirds height that meets across blocks, in the hull's paint
  colour; red and orange bands read well against both hull greys.

## 6.4 How light strips are drawn

- **Separate emissive mask.** Every lit tile has an emissive layer drawn full-bright, so strips glow in the dark and
  bloom if bloom is on. The block's light value gives the room light (catalogue gives values).
- **A strip** is 4 px tall: a 2-px core in the accent's core colour, a 1-px glow line on each side in the glow colour,
  and a 1-px dark recess `#15181B` above and below. Put it at rows 22 to 25 on wall panels (a little above waist height
  when standing; it lights the floor), or rows 2 to 5 for a ceiling-edge strip.
- **Connected strips.** A strip runs edge to edge; it draws an **end cap** (the core rounds off 2 px before the edge)
  only where the neighbour is not a lit panel of the same colour. Corners turn the strip.
- **Floor runners** (catalogue #22): a 2-px line in the middle of the carbon deck, 1-px glow either side; runs join and
  turn; an arrow variant every 4 blocks pointing toward the exits, as aircraft aisle lights do.
- **Flicker** only for broken lights (the start), and a slow 2-s breathing pulse for standby lights. Steady otherwise.

## 6.5 How screens are drawn

- A screen is a **recess** (1-px dark frame) holding a full-bright face. Text is drawn as **3 × 5 pixel glyph rows** on a
  32-px face (5 rows of up to 7 characters), green or amber, with a 1-px scan line every other row at 70% brightness.
- **Live screens** (helm, power, damage) are drawn at run time into a small texture (64 × 32 for a 2 × 1 screen) and
  shown on the face: bars, numbers, a wireframe. Decorative screens use an **animated sheet** of 4 to 8 frames: marching
  arrows, a filling ring, bar graphs, a scrolling waveform, a radar sweep with a blip, scrolling text.
- **Holo sheets** are a translucent quad (40% alpha), lines in holo blue, **corner brackets** 4 px long, a faint hex or
  square grid, a 1-px scan band that moves down every 2 s, and a slight shimmer. They float 2/16 block off the wall
  and cast a weak blue light (light 4).
- **Colour code** (as C does, our colours): azure for the ship and navigation, green for life support and medical, amber
  for power, cargo and resources, red for damage and alarms.

## 6.6 Floors, cockpit, crates, monitors (the owner's references)

| Reference | How we draw it |
|---|---|
| Dark grey metal panel walls | catalogue #7 in `#2B3036` with the panel grid of 6.3, ribs every 2 to 3 blocks |
| Orange and blue accent light strips | #8 and #9 with the strip of 6.4, one colour per room |
| Dark carbon-pattern floors with glowing runner lines | #21 twill (2 × 2-px diagonal weave in three greys) and #22 runner lines |
| Big angled cockpit windows with struts | #29 to #32: raked framed glass over the whole bridge front, 2 to 3 dark struts with a hairline azure edge, the helm seat low so the planet fills the window |
| Crates | #71 and #72: dark grey boxes with orange corner caps, stencilled numbers (3 × 5-px digits), hazard corners on the big ones, stacked two high in pallet racks |
| Green-text monitors | #81, #87, #88: near-black screens with green 3 × 5 text and scan lines |
| Blue holo panels | #86 and #80: translucent blue sheets with corner brackets and a hex grid; the star table's turning holo globe |

## 6.7 What makes an interior read as "spaceship"

1. **Low ceilings** (4 blocks inside), **thick doorways** with framed bulkheads, and doors that slide.
2. **Repetition**: ribs, ceiling light panels and floor runners at a steady spacing, so corridors have rhythm.
3. **Glass at the front only**: the bridge's big raked window; elsewhere small portholes. The view outside (the planet
   filling the window, stars) is the payoff.
4. **Machinery in the walls**: pipe runs, cable trays, vent panels, console walls and server walls between plain panels
   (A fills every background with machinery; one in four of our wall blocks should be a "busy" panel).
5. **Hazard stripes at edges**: the ramp, the cargo bay floor edge, airlock frames, the reactor base.
6. **Labels**: stencilled deck numbers and room names on walls (a sign variant in stencil type), arrows to exits.
7. **Working lights**: a lamp on every door, status lamps on machines, a red emergency beacon per room.
8. **Sound**: a low hum in engineering, vent hiss in corridors, the door slide; all from the synth (house rule).
9. **Nothing wooden or stone** aboard unless the crew chooses it; the five starter designs should swap their stone and
   wood for ship blocks (the disc's white stone → light hull; the clipper's wood → a dark "wood-look" panel or keep it
   as its charm, the owner's call).

## 6.8 Sizes and models

- Block faces **32 × 32** (as today); blocks are drawn as 32³ micro-voxels coloured from the tiles, so a panel's
  seams and rivets become real relief. Glows in a separate emissive mask.
- Box models in **1/16-block pixels** (`data/shapes.json`) for seats, consoles, crates, lockers, racks, pods. Keep pieces
  to **6 to 20 boxes** each (low-poly, matching the creatures and tools).
- Multi-block pieces (bunk pair, bulk crate, reactor, large nozzle, ramp, landing leg) as a master block with fillers,
  one model.
- Animated parts (doors, ramp, gear, the star table's globe, the reactor's core, fans, the scan ring of the med pod) as
  moving boxes driven by block-entity state, as moving structures and doors already are.

---------------------------------------------------------------------------------------------------------------------

# 7. The 25 things that would most change how our ships look and play

In order. "Size": *small* a session or two, *medium* several sessions, *large* a branch of its own.

| # | What | Why it matters | Size |
|---|---|---|---|
| 1 | **Repaint the ship blocks dark** (hull, wall panel, deck) and add the **lit panels** (amber, azure) and **carbon and runner decks** with connected strips | the single biggest change to the look; matches every owner reference | small |
| 2 | **Hull slopes, corners and shallow wedges** | ships stop being boxes | medium |
| 3 | **Framed and raked canopy glass, struts** | the cockpit window the owner described | small |
| 4 | **Helm seat and helm console** with the stick and throttle in the real hands | flying feels like flying a ship | medium |
| 5 | **Bulkhead doors, airlock doors and the cycle panel** | rooms and vacuum safety | medium |
| 6 | **Replace stone, wood and chests in the five starter designs** with ship blocks and fittings | the first ship you see is a spaceship | small |
| 7 | **Kit lockers, cargo crates, bulk crates, pallet racks** | storage that looks right; the hold reads as a hold | small |
| 8 | **Bunk pairs, cryo pods, crew and jump seats** | crew berths and seats (crew limit) | small |
| 9 | **The Ship Assembly Console and the first modules** (bridge, bunk room, hold, engineering, engine block, spine corridor) | the modular ships the owner asked for | large |
| 10 | **Drive nozzles with throttle-driven glow and flame**, trim jets | engines you can see working | medium |
| 11 | **Landing gear legs and the boarding ramp** (as modules and as blocks) | landing and walking aboard on a world | medium |
| 12 | **Wing pair module** | the corvette silhouette | small |
| 13 | **The Multitool** with Cut, Build, Weld and Scan modes (folding in the hull welder and ore scanner) | one tool for space work | medium |
| 14 | **The tool cradle and the first 6 modules** | the upgrade station the owner asked for | medium |
| 15 | **Holo sheets and the star table's holo globe** | the blue holo panels of the references | medium |
| 16 | **Live screens: helm, power board, damage board, status** (drawn at run time) | consoles that really manage the ship | medium |
| 17 | **Reactor column, battery bank, power conduit, breakers** wired to the screens | power you can see and manage | medium |
| 18 | **Ceiling light panels, floor runners, emergency beacons, nav lights** | lighting is half the mood | small |
| 19 | **Ribs, pipe runs, cable trays, vent and console walls** | "machinery in the walls" | small |
| 20 | **Workshop fittings:** restyled fabricator, electronics bench, scrap press, repair bench | crafting aboard that looks the part | small |
| 21 | **Med pod and charge dock** | healing and refills aboard | small |
| 22 | **Electronics steps 4 to 6** (power cell, servo, lattice chip, sun core) and the **ferrospar / cold quartz** ores | the materials the new parts need | medium |
| 23 | **Natural blocks for the moon and the cold dust world** (packed regolith, highland and mare rock, crater glass, red dust, oxide rock, salt crust) | the first two destinations look different | medium |
| 24 | **Four space crops** (rust reed, dust bulb, ice berry, hydro greens) and the **hydroponic tray** | farming aboard and off-world | small |
| 25 | **Exterior greebles, livery bands and the sensor mast** | the outside reads as a ship from the beam site | small |

---------------------------------------------------------------------------------------------------------------------

## Sources (local study copies, read only)

- The voxel space game: `configs/ships/`, `configs/blueprints/`, `configs/components/`, `configs/voxels/`,
  `configs/items/`, `configs/recipes/`, `configs/gear/`, `configs/rangedweapons/`, `configs/deployables/`,
  `configs/furnace/`, `configs/voxeldistributions/`, ship model sidecar files, and textures viewed for colour only.
- The side-on space sandbox: `ships/` (tiers, block keys, licence steps), `objects/ship`, `objects/space`,
  `objects/crafting`, `objects/playerstation`, `objects/wired`, `objects/teleporter`, `objects/themed`,
  `dungeons/space/playerstation/parts.config`, `interface/cockpit`, `interface/ai`, `interface/scripted/mmupgrade`,
  `items/tools/miningtools`, `player.config`, `biomes/oredistributions.configfunctions`, `terrestrial_worlds.config`,
  `liquids/`, `npcs/crew/`, `quests/outpost/shipupgrade/`, and sprites viewed for colour and size only.
- The planet-crafting game with a backpack: the file list and the English text table (item and augment descriptions).
- The side-on dig-and-build game: its item id list (ores and bars).
- DokuQuest: `data/blocks.json`, `data/items.json`, `data/metals.json`, `data/shapes.json`, `data/space/*.json`,
  `src/gen/ship_designs.cpp`, `data/textures/block/`, `docs/research/SPACE_IDEAS_2.md`, `docs/research/GAP_REPORT.md`.
