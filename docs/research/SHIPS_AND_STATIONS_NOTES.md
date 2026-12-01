# Ships and stations: how the open-space reference builds them, and our low-poly versions

Research notes for step 0 of `docs/superpowers/specs/2026-12-01-lowpoly-ships-design.md`: before any hull, skin or station
is shaped, study how **the open-space reference** assembles its ships, panels their insides and lays out its stations.
The earlier notes read only its data tables; this run opened its **models**: the converted scene graphs (node trees with
transforms, sockets, attachments, lights and per-mesh bounds and triangle counts), the part descriptors that choose
variants, the modular builder's placement rules, the building-parts table, and a few geometry streams decoded far enough to
take **cross-sections** of rooms. Textures were opened only to read colours and panel layout.

Nothing was copied: no geometry, data, text or art. Numbers are measurements; every name proposed is a working name.

They build on, and do not repeat:
- `docs/research/OPEN_SPACE_NOTES.md` part 6 (hull kinds, the builder's part counts and limits, landing, the carrier) and
  3.9 (station services and standing);
- `docs/research/SHIP_KIT_NOTES.md` part 6 (our palette, panel and strip pixel rules, what reads as "spaceship") and 1.3
  (our module cells).

**Units.** The reference measures in metres with its player's eye at about 1.75 m; **1 m = 1 block** throughout. Its axes
in the ship files: +z forward (the cockpit), y up, the ground at y = 0 under the landing feet.

### What was read

| Source in the study copy | How | Used for |
|---|---|---|
| Small-ship part descriptors (five classes, the solar-sail ship) | descriptor trees parsed: slots, variants, nested slots | 1.1–1.3 |
| Small-ship scene graphs | every part followed through its references; world-space bounds and level-0 triangles summed | 1.3, 2.1 |
| The modular builder's modules, snap points, placement entities and parts (about 880 scenes) | snap points and socket tags read; placement rules listed; part sizes measured | 1.4, 3.1 |
| The building-parts table | part id → style → model | 1.4, 3.1 |
| Builder room pieces (four styles), carrier corridor and room pieces | geometry streams decoded (half-float positions, 16-bit indices) and **sliced** into sections, rendered face-on and side-on | 3.1, 3.2 |
| Materials and procedural texture recipes; hull, trim, light and interior textures | flags and texture lists read; textures opened with Pillow for colour and layout | 2.2, 2.3 |
| Station descriptors and scene graphs (classic and newer kinds), dock, hangar, side rooms, props | bounds, locators, every service placement | part 4 |
| Space points of interest, asteroids, debris, the derelict-carrier layout table | bounds and rules | part 5 |

Study images (sections and renders) were written only to the session scratchpad, not the repo.

---------------------------------------------------------------------------------------------------------------------

## Contents

1. How a ship is assembled (slots, sockets, descriptors, the builder's grid and rules, proportions per class)
2. Exterior detailing (geometry density, liveries, trim sheets, decals, lights, engine glow)
3. Interiors (builder rooms and their profile, carrier corridors and rooms, station rooms)
4. The space station (exterior kinds and sizes, the tube, the hangar and pads, what stands where)
5. Smaller space places (platforms, derelicts, debris, asteroids)
6. Ours: (a) five sculpted hulls, (b) the interior skin's panel rules, (c) the waystation you fly into, (d) fittings
7. The 15 rules to keep

---------------------------------------------------------------------------------------------------------------------

# 1. How a ship is assembled

The reference has two ship makers. **Small ships** (no walkable inside: you climb into the cockpit) are assembled from a
part descriptor: a tree of slots, one variant picked per slot by the ship's seed. **The builder's ship** (walkable, built by
the player) is a grid of cells joined by typed sockets, and every cell dresses itself by rules that look at its neighbours.
Both ideas carry straight into ours.

## 1.1 The descriptor: slots, variants, nested slots

- A descriptor is a list of **slots** (cockpit, hull, wings, engines, thrusters, sub-wings, nose, accessory...). Each slot
  lists its **variants**; each variant names one or more part files (a left and a right half are two files) and may carry
  **child slots** that exist only under it. So the wing chosen decides which thruster pods may follow, and the thruster pod
  decides which small fins may follow. A variant may be **empty** (a "none" choice), which is how optional bits are made.
- The ship's scene holds **every variant already at its place**, as reference nodes named after the descriptor's variant
  ids; the descriptor switches all but the chosen ones off. Most parts are **modelled in place round one shared origin**
  (their transform is zero) so they fit without sockets; the exceptions are parts that move a whole sub-tree (a cockpit
  **neck** that pushes the cockpit 1.5 to 3.5 m forward and up, a wing set at its mount, small fins scaled 1.2 to 1.3).
- Every small ship scene also carries **slot locators** for gameplay (core, cockpit, left and right wing, engines), an
  engine flare locator behind the stern (scaled about ×21 so it reads from far off), maintenance points (where the repair
  sockets of OPEN_SPACE 6.1 sit) and a crash-effect point.

| Class | Slots (variants) | Notes |
|---|---|---|
| **Hauler** | cockpit 9 (2 cockpit bodies, each bare or on one of 3 necks, + 1 rare); hull 1 (carries front and rear landing gear); wings 8 (three of them opening 3–4 thruster-pod pairs, each pod opening 9 fin pairs or none); engines 4 (two of them opening 2 fin choices) | hundreds of silhouettes from one hull |
| **Fighter** | cockpit 5 (one of them opening 5 noses); engine 3; wings 10 (8 of them opening an optional dorsal fin) | the cockpit is the body |
| **Shuttle** | a **chain of hull segments**, up to six (box or cylinder, single or double width, an end cap); per segment optional wing pairs (up to 11 kinds), accessories (11 kinds) and a gear leg; cockpit single or double | length grows by segments |
| **Explorer** | cockpit 2 (with a gear pod and headlamps); back piece; wing joints; left wings 12 / right wings 16 (symmetric or not); small fins | asymmetry allowed |
| **Rare class** | two layouts: body + engine 3 + wings 3 + top fin 3 + gear | tall fins |
| **Solar-sail ship** | body 6, wings 6, sail sets 3, tips 5 | |

## 1.2 Where the pieces go (slot locators, measured)

| Class | Core | Cockpit | Wings (each side) | Engines |
|---|---|---|---|---|
| Hauler | (0, 3.9, −0.2) | (0, 2.9, 6.3) | (±4.4, 3.8, −0.2) | (0, 4.2, −4.5) |
| Fighter | (0, 2.0, −0.2) | (0, 1.2, 3.8) | (±2.5, 1.2, −0.2) | (0, 1.6, −2.8) |
| Shuttle | (0, 3.2, −5.0) | (0, 5.4, −0.7) | (±4.6, 3.5, −6.4) | hull end (0, 4.0, −10.6) |
| Explorer | (0, 2.6, −3.0) | (0, 2.8, 0.5) | (±3.7, 2.0, −0.2) | — |

The pattern: **cockpit forward and high, wings at the middle a little behind the centre, engines on the centre line at the
stern**, everything on one axis so a left part is always mirrored by a right one.

## 1.3 Proportions and silhouettes (measured from part bounds)

| Class | Length | Span | Height (ground to top) | Cockpit | Engines | Gear |
|---|---|---|---|---|---|---|
| **Fighter** | 9–16 m | 5–14 m | 2.5–5 m | body 2.2–2.7 wide, 2.5–3.8 tall, 4–9 long with its nose (noses add 2–11 m); pilot's eye 2.3 m up | one block 1.9–2.2 wide, 2.5–3.9 tall, 4–5 long straight behind | three short pads (front, left, right), 0.4–0.7 m |
| **Hauler** | 14–21 m | 9–10 m (one big wing 20 m) | 5–6.5 m | 3–3.6 wide, 4.2 tall, 5.7 long, ahead of the hull (a neck adds 3–4 m) | a central block 2.4–3.8 wide, 3–6.3 tall, 5–10 long, plus **two side pods** 1.6–2.6 wide, 2–4 tall, 5–7 long at ±2–5 m | front and rear gear on the hull |
| **Shuttle** | 12–23 m | 9–16 m | about 5 m | single 4.7 × 4.5 × 7.9, double 5.5 × 4.7 × 8 | at the end cap | a short leg and foot under each segment |
| **Explorer** | 7–10 m | 5–20 m | 4.5–6.5 m | a tall body 3–3.2 wide, 3.6–6.5 tall, 5–7 long | in the back piece | a belly gear pod 3.1 × 1.8 × 6.5 |
| **Rare class** | 12–40 m (one layout is a 40 m nose section) | 7–23 m | up to 22 (fins) | | 2–10 wide, up to 16 long | 5–6 m wide |
| **Builder ship** | multiples of 6 m (a small build: 2–4 cells, 12–24 m) | 6 m a cell, wings 4–6 m a side | 3 m a storey, the bridge 5.5 | the bridge module (1.4) | 6 × 3 faces at the stern | legs under cells |

Key parts, measured: the hauler's **hull block is 4.0 × 4.2 × 6.8 m**; its side wing plate 4.3–7 m across; a fighter's
wings 1.8–4.9 m tall with the body; shuttle **hull segments 2.5–2.6 m long** (box 2.5 or 5.3 wide, 2.1 tall; cylinder 2.6
across). Silhouette families: the fighter is **long nose + small body + flat wings**; the hauler **a blocky body with pods
slung either side and the cockpit pushed out front**; the shuttle **a stack of boxes or tubes with fins per segment**; the
explorer **tall and narrow with wings mounted high**.

## 1.4 The modular builder: the grid, sockets and part kinds

**The cell.** A room module is **6 × 3 × 6 m** ("1×1"; a "1×2" is 6 × 3 × 12). Its walkable inside: floor at 0.1, ceiling
at 2.9, so **2.8 m clear**; its collision is the plain 6 × 3 × 6 box. The landing bay is bigger: **10 wide, 6 tall (two
storeys), 20 long**. Cockpits occupy a 1×2 cell with the bridge shell hanging 6.7 m off its front.

**Snap points and sockets.** Every module has a snap point at the middle of each face (north, east, south, west at y 1.5;
top at 3; bottom at 0), and under each snap point a set of **socket tags**, each an *In* or an *Out*: two modules join where
one's *Out* tag meets the other's *In* tag of the same kind. Kinds seen: **room** (rooms join rooms), **block**
(structural hull pieces may attach), **magnet floor**, **interior wall** in four kinds (A–D, so only matching interior walls
snap), **stairs** (a stair cell above or below). The exterior hull pieces have their own locators at every face, edge and
corner (north, north-east, …, and "upper" copies turned 180° about the length for pieces mounted on top).

**The placement rules (the key find).** Each module carries a short list of rules: *place part P at locator L if snap point
S is (not) snapped / if socket T is (not) snapped*. The plain room's list:

| Part | Where | When |
|---|---|---|
| the room's **core** (its frame: corner posts, ceiling edges, corner cabinets) | origin | always |
| **floor** | floor locator | unless a stair hatch uses it |
| **ceiling** | ceiling locator | unless a stair comes down from above |
| **plain wall** (the room's style) | each face's wall locator | when **no room** is joined on that face |
| **doorway** | the same locator | when a room **is** joined on that face |

A themed room (the player picks its use) swaps the plain wall for a **furnished wall** of the same size: bunk, cargo (10
kinds), kitchen, medical, tech (2), window (3–4), planter, toilet; each exists for both wall directions in each of **four
interior styles** (A–D; style table in 3.1). **The inside of a ship is generated from its cell graph, wall by wall.**
That is exactly the job of our skin generator (6b), done per 6 m face instead of per block face.

**The outside is generated the same way.** About **165 structural hull pieces** wrap the rooms: a side piece (one cell
face, 6 × 3 × 6), an outer-corner wedge (3 × 3 × 6), corners bevelled top and bottom, L pieces, and mirrored "upper"
versions; each shape in **about 25 styles** (the player's hull style). Which piece goes where follows from which
neighbours exist, like marching squares round the rooms. Then wings (4–6 m out, 12–20 m long, each a 1×2 strip; about 27
shapes, about 64 parts with left, right, top and bottom versions), rear engines (**5.9 × 3 × 4 to 10.8 m**, filling a
cell face), back thrusters (5.1 × 3 × 3.9), landing legs (footprint 5.6–8.3, 2.8–6 m tall, folding), turrets (3.4 × 2.1
× 4.2), shield units (3.1 × 3.8 × 3.1), power units (3.3 × 3.6 × 8.3), airlocks (one per face, four styles), magnet
floors, hoppers, decorations (23).

**The bridge module.** Shell 6 × 5.5 × 6.7 m in front of its cell; **raked glass 3.9 wide × 2.8 tall × 2.5 deep**; the
pilot's seat under the glass's back edge, the glass sweeping **2.5 m ahead** of it, the seat's base 0.25 m above the
deck; a dashboard at 1.7 m with five small screens across 1.2 m; an orange fill light (1, 0.47, 0) beside the seat and a
dim green one (0.46, 1, 0.5) on the dash. Five bridge families (one of them in 12 versions: three hull heights × four
side shapes).

**The ramp.** The landing bay places its **ramp on its open end** when nothing is joined there, and a plain wall on any
other free face. The ramp is a hinged plate about **6 m wide** that folds down from the end wall; the stairs inside
(between storeys) are 2.4 × 3 × 2.4 with a hatch piece in the floor above.

---------------------------------------------------------------------------------------------------------------------

# 2. Exterior detailing

## 2.1 Geometry density (not low-poly)

| Part | Triangles at full detail |
|---|---|
| fighter cockpit (with its inside) | 64,000–100,000 |
| fighter wings | 21,000–84,000 |
| hauler hull block (4 × 4 × 7 m) | 8,100 (its main shell 1,050 → 980 → 430 → 260 over four detail levels) |
| shuttle segment | 730–27,000 |
| builder hull piece (one 6 m cell face) | 1,200–2,500 |
| builder wall piece (6 m) | 3,800–21,000 |
| builder floor tile (6 × 6 m) | 1,100–3,200 |
| station side deck (47 × 86 m) | 94,000 |
| the "giant" asteroid (470 × 620 m) | **2,924** |
| simple props (server stack, small console, small canister, plant pot, wall fan) | 150–700 |

The reference is mid-poly with **detail from trim sheets** (2.2), not from geometry; its far asteroids and station shells
are already low-poly. Our hulls at a few thousand triangles are in line with its simplest parts.

## 2.2 Liveries, trim sheets and decals

- **Three paint channels plus trims.** A hull's surfaces are split into primary, secondary and tertiary materials, a trim
  material and an under-metal. Each channel picks a **base pattern** by chance (plain coating 15%, **panels 40%**,
  painted 40%; weathered and special versions exist) and **tints** it from a named palette (paint or undercoat) using one
  colour slot (primary, or an alternative). Trims are tinted from the undercoat. So one hull model gets many liveries.
- **Trim sheets.** Bevels, strips and inset bands are mapped onto a shared **greeble sheet**: oval hatches, a bolted
  angled access plate with a grid of round holes, round ports, a row of slot vents, a rectangular hatch, rounded pill
  hatches, double rows of rivets, ribbed bands. Strips of the hull are laid on the sheet's bands, so a plain mesh reads as
  panelled machinery.
- **Decals** are thin boxes placed with their own transforms: big side lettering (on the hauler, 3.8 × 1.9 m, tilted 28°
  along the flank), small signs (0.57 m) low on either flank, painted marks on the roof.
- The builder's interior texture sheet (style A) shows the inside palette: **light grey truss panels with diagonal bracing**,
  an **ochre painted band**, **dark louvred panels**, tan padded insulation with straps, orange and yellow hazard strips,
  hex nut heads, dark and light worn metal. Its dominant colours: `#252423`, `#1C1C1D`, `#7C7C7D`, `#94938F`, ochre
  `#DAB576`, rust `#805A2D`.

## 2.3 Lights and engine glow

- **Glowing parts are just unlit materials**: strip lights, nav lights, screens and the engine glow mesh are drawn full
  bright (the same idea as our glow paint). The light sprites run from a **white-hot core** (`#FFFFE2`) through **amber**
  (`#FFCF56`) to an **orange rim** (`#FF9900`); status discs are green (`#70FDAE` core, `#10FF6E` ring).
- **Real lights** on a small ship (counted across four classes): landing spotlights pointing down (white, cone about 40°,
  strong), **blue engine lights** (0, 0.6, 1), orange and amber cockpit fills, hover lights under the belly, a light on
  each landing foot ("standing" lights). A fighter cockpit carries up to 12; a builder wing about 8.
- **Engine glow** is an unlit, double-sided mesh in the nozzle with an engine sprite, a blue light, and the far flare
  locator behind. Station entrances use a glowing **runway** strip whose colour runs **cyan `#00C3E1` → blue → violet
  `#3F0761`** along its length.

---------------------------------------------------------------------------------------------------------------------

# 3. Interiors

## 3.1 The builder's rooms: profile, bands, ribs, doors

**Profile.** A slice across a style-A room (6 m cell, the side walls fitted) is an **elongated octagon with a recessed waist
band** (measured from the section, metres from the centre line and the floor):

```
          ceiling, flat, 2.5 m wide, light trough 1.25 m wide hanging 0.3 m
       ____________[======]____________                y 2.75
      /                                \               upper chamfer: (±1.25, 2.75) → (±2.2, 1.9), about 45°
     /                                  \
    |  waist recess, back to ±2.86 m     |             y 0.9 – 1.8  (the panel band: pipes, labels, valves)
     \                                  /
      \________________________________/               lower chamfer: (±2.2, 0.7) → (±1.9, 0.1)
              floor, flat, 3.8 m wide                  y 0.1
```

So the floor is **63% of the cell's width**, the ceiling **42%**, and the widest point is at chest height. The other three
styles, sliced the same way:

| Style | Section | Reads as |
|---|---|---|
| A | octagon with a recessed waist band; ribbed ceiling (a ridge every 0.35 m); one light trough | industrial, warm |
| B | nearly a box, **small round fillets** (about 0.3 m) at all four edges; **two** ceiling light panels | clean, sleek |
| C | rounded walls with **machinery bulging** at the lower and upper corners; beams across the ceiling | rugged |
| D | trapezoid: walls **lean in toward the floor** (about 4 m at the floor, 5.6 at chest height) then in again to the ceiling beams | wedge |

**The wall, face on (style A, 6 m wide, 2.9 tall)**: three horizontal bands. A **sloped skirt** (0–0.9 m) with **diagonal
truss ribs** in an N pattern; a **vertical panel band** (0.9–1.9 m) with recessed panels, labels, a valve wheel, cables
draped across; a **sloped upper band** (1.9–2.6 m) with truss ribs again; and a **vertical strut in the middle** of the
wall. Seen in plan, the side walls have **notched pilasters every 2 m**; the corners hold **machinery cabinets** about 1 ×
0.6 m.

**Doorways** are short tunnels, not holes: **3 m wide, 2.9 m tall, 2.5 m deep**, with chamfered top corners (the bay's side
doors are octagonal, about 2.2 × 3 m). A plain wall and a doorway occupy the same locator, so a room's look changes only
by which faces are joined.

**Lights inside**: the ceiling trough (strip), small red glow lights in the core, a scrolling-light strip material on wall
edges, and a few real lights per room (one in a 1×1, three in a 1×2).

## 3.2 The carrier's corridors and rooms

- **An 8 m grid.** Corridor pieces: straight, L, T, X, cap; each **8 × 8 m** in plan, its shell 8 m tall. Wall panels
  **5.5 m wide × 3.7 m tall**; doorway 5.3 × 3.7; windowed wall the same size.
- **Profile** (sliced): again an octagon. Floor about **3.2 m** wide with a 2.5 m channel under its middle (a grated
  walkway), a low **kerb** each side (0.5 m), a lower chamfer from (±1.6, 0.9) out to (±2.6, 1.8), a vertical band to 2.5 m,
  an upper chamfer in to (±1.7, 3.4), and a **flat ceiling about 2.5 m wide at 3.5 m**, its middle raised 0.2 for the light.
- **Rooms** are 8 × 8 m cells built from a floor, a wall (here with **storage built into it**: crates in racks), an
  **inner-corner** piece, an **outer-corner** piece, a doorway wall, a window wall and an internal wall, chosen per cell
  edge; a **terminal** (3.9 × 2 × 3.9) in the middle of the room. Room kinds: storage, refiner, plant, shop, ladder, tech,
  teleporter, vehicle, scanner, fleet, kitchen, bio, dressing (appearance), five crew rooms.

## 3.3 The station's side rooms (used again in part 4)

**12.2 × 12.2 m** floor, ceiling about **3.5 m** above it; walls are 9.8 m panels 2.4 m thick, **four lights each**;
reached by a **12 m corridor 10.4 wide × 5.7 tall** through a **round door 5.7 × 6.6 m**; a big window on the far wall
(4.2 × 5.7). Furniture always follows one layout: a **feature in the middle** (round table with four chairs, a monitor
desk, and a **screen hanging from the ceiling** 1.3 × 2.8 m over it), **rows of four chairs along three corner
diagonals** (set on the 45° line), the **shop terminal in the fourth corner**, **plant pots in pairs either side of the
wall midpoints**, standing lamps, and four standing spots for people.

## 3.4 What their interiors share

1. **Chamfered profiles everywhere**: no room or corridor is a box; floor-to-wall and wall-to-ceiling are always cut.
2. **A flat, narrow ceiling with one light run down the middle.**
3. **Three wall bands**: skirt, panel band at chest height, upper band.
4. **Rhythm**: ribs, struts or pilasters every 2–3 m (rooms), supports every 21 m (station halls).
5. **Furnished walls**: storage, bunks, galley and consoles are built into wall-sized pieces, not dropped in the room.
6. **Corners are pieces of their own** (inner, outer, cabinet).
7. **Doorways are frames with depth**, with chamfered top corners.

---------------------------------------------------------------------------------------------------------------------

# 4. The space station

## 4.1 Outside: two families

**The classic station** is a **polyhedron of big flat faces**: a cube (square faces), an octahedron, an icosahedron or a
tetrahedron (triangle faces), or a sphere; every face **1,737.5 m** across. Overall **1.7 km (tetrahedron) to 4.9 km
(sphere)**. The **front face** is a special triangle holding the entrance (18 lights round it), with **blue light strips**
on the shell. Accessories by shape: wedge or slope tops, a pod tower, half-side blocks, a large dome, face-mounted
triangles, and under the octahedron a wheel, a wheel on a 2.2 km tower, or a 1.2 km antenna.

**The newer station** is assembled like a ship: a **core** (tetrahedral or octahedral, about **3.2 km**), an optional
**ring** (full 2.8–3.0 km or partial 2.3–2.6 km), a **top feature** and a **bottom feature** each picked from sphere, prism,
storage block or tower (**1.3–2.3 km**), and end pieces (clasps or feet); also a disc layout and a cross layout with arms.
Variety comes from core × ring × top × bottom, as a ship's comes from its slots.

## 4.2 The approach and the tube

- An **approach point 956 m in front** of the mouth; ships line up there and fly in.
- **The mouth: 154 × 105 m**, a 13 m deep glowing frame, with the runway glow (2.3) leading in.
- **The tube**: two tunnel sections **174 m wide × 108 m tall**, 425 m long each, with **gate frames** (436 × 173 m rings,
  50 m deep) at 420–470 m and 858–908 m in; the **dock point 477 m in**. Shorter bodies use a **short tube** of 490–520 m.
- At the end, the **hangar block**: 436 × 179 × 372 m, entered through an inner throat 87 m wide × 74 tall.

## 4.3 The hangar and its pads

**Classic hangar.** **Eight landing pads, each 10.7 × 12.3 m**, set flush in the floor in a **staggered grid**: four columns
at x = ±7.1 and ±21.4 m, each column holding two pads 41 m apart, neighbouring columns offset by half (20.5 m). Ships are
bigger than their pads and overhang them. Per pad:
- **a stack of three warm spotlights 10.5 m above** it, pointing down (90° cone, colour 1.0 / 0.83 / 0.57);
- a **dock point** 0.47 m above the pad (where the ship settles) and an **exit point** 8.4 m to the side and 6.9 m back,
  where the pilot steps out;
- open and close effects (steam burst, loop) and a volume-light shaft.

Landing **slots** sit in a row **21.25 m apart** (±10.62, ±31.88), each with its own approach, landing and dock locators.

**The side decks**: along both long walls, **7 m above the pad floor**, each **47 m wide × 86 m long**, with walkways 10 m
wide, floor tiles, ceiling light runs, supports every 21 m, and two tunnel openings (7.7 × 5.9 m) under them. **Stairs** at
the back corners climb the 7.5 m in about 12 m (32°).

**Newer hangar.** Pads on a **30 m grid** (x = 0, ±30; rows 27.5 m apart) plus two at the front (±15): eight again. Down
the tube, every **120 m**, a platform for **big built ships**, each with a terminal 49 m before it, a storage box and a
teleporter.

## 4.4 What stands where

**Classic station**, measured placements (hangar centre line x = 0, decks at y = 7):

| Where | What |
|---|---|
| left deck, front end | **appearance changer** (52.2, 129.6), **ship salvage terminal** with a hologram (46.1, 129.6) |
| left deck, outer wall, every **7.8 m** | suit merchant (with a cryo chamber, desk, wall monitor, a rack of suit parts turning on display), vehicle merchant, **ship merchant** (crates, pallets, wall fans, a drone), weapon merchant (weapon crate, server stack, upgrade terminal) |
| left deck, facing the pads | scrap dealer (8.6 × 19.5 × 7 m kiosk) |
| right deck, outer wall, every 7.8 m | **map merchant** (a turning globe), guild envoy (server stacks, console), **mission agent** (corner table, plant pots, two hanging monitors) |
| right deck | **teleporter** (−49.2, 139.6) with a portal glow on the floor |
| far ends of both decks | **round doors** (3.8 × 4.6 m, in pairs) into the side halls and the 12 m side rooms (3.3): one a tech merchant's room, one a trader's room |
| back of the hangar, floor level | a **terminal facing the core**: a 105 × 56 × 82 m glowing **orb** in a pit behind, with coolant vents |

The trade terminals of OPEN_SPACE 3.9 did not appear as named placements in these scenes (they are probably set onto the
decks at run time).

**Newer station**: a **concourse across the back** of the hangar on a **5 m pillar grid**, three levels (0, +5, +10 m):
- ground level: **two central platforms** (one the **teleporter**, one the **trade kiosk**), the **mission** area (left)
  and the **map** area (right), each behind a 6.8 m half-counter; a scrap dealer and a fossil trader on the right side;
- +5 m: a **suit and weapon** area (left) and a **ship and vehicle** area (right), and a **terminal platform** (19 × 31 m)
  running back to the core terminal;
- the very back: the **ship-builder pad**, its terminal, flanked by the **appearance changer** (right) and the **salvage
  terminal** (left), 12.8 m either side;
- **stairs 5 m wide, 5 m rise, 9.7 m run** (27°) at ±25 and ±40; railings in 1.25, 2.5 and 5 m pieces; the orb 30 m up
  behind.

## 4.5 What makes the station work

1. **One long axis**: approach → mouth → tube → pads → concourse → core. You always know which way is "in".
2. **Ships land on the floor, people walk on decks above it**, looking down on the ships.
3. **Services line the deck walls at a steady spacing** (7.8 m), each a small stall dressed with its own props.
4. **A centrepiece at the end of the axis** (the glowing core) that you see from the pads.
5. **Rooms off the decks are small and furnished** to one layout (3.3).

---------------------------------------------------------------------------------------------------------------------

# 5. Smaller space places (briefly)

| Place | Size | What it is |
|---|---|---|
| **Rock platforms** | 166 × 127 × 175 m | a flat-topped rock in space to build on (also ice and asteroid versions) |
| **Floating rock clusters** | up to 1.8 × 1.4 × 1.5 km | scenery round a platform |
| **Derelict carrier** | a **13 × 4 × 13 room grid** | a random walk of rooms from an entrance: sideways moves always allowed, up or down half as likely, straight runs ×1.25; rules: exactly 1 hangar (the entrance), 2 or more of the main room kind (medical or cargo), 1 barracks and 1 small barracks, exactly 1 end room at index 6 or later; 10 layouts = 2 room kinds × 5 hazards (turrets, slime, maze, floaters, bugs) |
| **Debris field** | 386 × 629 × 427 m | wreckage with 155 lights |
| **Asteroids** | small 170–245 m; large 500 × 1,350 × 530 m; "giant" 470 × 620 m (2,924 triangles) | |
| **A small locked structure** | 20 × 18 × 18 m | a cell floating free |
| **Drones** | 2.5 × 2.1 × 1.4 m | small guards round wrecks |
| **Odd objects** | a cube, a gyroscope, an egg, a clock, a skull, a spinner | single landmarks to scan |

Planet outposts with pads were covered in OPEN_SPACE 5.6.

---------------------------------------------------------------------------------------------------------------------

# 6. Ours

## 6.0 Scale and the rules underneath

- **1 block = 1 m.** Our ships are walkable, so they sit at the **builder ship's** scale (20–30 blocks), not the small
  ships' (9–20 m). That is right: the owner's target shot is a corvette-style ship with a ramp.
- **The frame ring is the sculptor's margin.** Ship rooms are walled with frame blocks (invisible, solid, airtight). The
  skin is drawn on the frame faces that border the inside air; the hull is drawn outside. So the hull may **cut corners
  and bevel edges anywhere inside the 1-block frame ring, and bulge outside it**, as long as it never comes inside the skin's
  faces. Every hull below is a loft of chamfered sections (`Kit::loft`, octagonal or cut-rectangle sections) that follows
  the plan's width at each z, offset **0.25 block outside** the frame ring's outer faces, with 45° chines that eat up to
  0.75 of the ring at its corners.
- **Shared exterior parts**: chined body loft, canopy (raked glass with struts), engine pods or nozzles (lofts with a glow
  ring and white throat), stub wings and fins (bevelled plates, `Kit::plate`), landing legs (shaft + foot, 3 per light hull,
  4 per heavy), ramp (a plate hinged at the airlock's outer sill), nav lights (red port, green starboard, white stern, an
  amber belly beacon), two landing spotlights under the nose, panel lines (trim quads 0.05 proud) every 3 blocks to match
  the inside ribs, one livery band.
- **Budget**: **3,000–4,500 triangles a hull** at full detail; a **600-triangle silhouette** beyond 96 blocks (the
  reference keeps about a quarter of the triangles at its far level). Glow parts unlit.
- **Gear and ramp heights**: the legs hold the belly **1 block** off the ground, so the deck (2 blocks above the keel's
  underside) is **3 blocks up**; the ramp is **6.5 long × 3 wide** (27°, the reference's stair slope), with 4 tread ridges
  and hazard-striped edges, hinged at the outer airlock door's sill. In flight it is the door's outer plate, flush.

The five plans as they stand (`src/gen/ship_designs.cpp`; x across, z along with −z the bow, D the deck):

| Ship | Inside (x × z) | Hull height (keel to roof) | Clear inside | Thrusters | Airlock |
|---|---|---|---|---|---|
| scout | 9 × 21, nose tapers to 1 at z −10 | 7 | 4 | z 11, x −2/0/2 | port, z −6 |
| hauler | 11 × 26 | 7–8 | 4 (bow), 5 | z 15, x ±3, ±4 | port, z −1 |
| disc | round, ⌀17 | 6 (rim) – 9 (dome) | 3 / 4 / 6 | z 9, x −2/0/2 | port, z 0 |
| needle | 7 × 27, nose 3 → 1 | 6 (fin 8) | 3 | z 13, x ±2 | port, z −1 |
| clipper | 9 × 22, nose 3 → 1 | 7 (ridge 8) | 4 (ridge 5) | z 12, x −2/0/2 | port, z 1 |

## 6a. The five starter ships as sculpted low-poly hulls

Colours from SHIP_KIT 6.2 (hull dark `#15181B` seam, `#1E2226` deep, `#2B3036` panel, `#3A4047` light, `#4C535B` bevel;
hull light `#8C939A`, `#A9B0B6`, `#C9CED2`; azure `#2FA8FF` core, `#8FD6FF` glow, `#E0F4FF` hot; amber `#FF8A1F`, `#FFB45C`,
`#FFE2B8`; hazard `#F2C200` / `#1B1B1B`; glass `#9FD3E6` 35%, smoked `#2A3A44` 60%).

### Scout: the corvette of the owner's shot (first)

- **Silhouette**: a low wedge. A **sloped nose** rising from the keel line at z −12 to the roof at z −7; the **raked canopy**
  set into it; a body that reaches its full width at z −7 and stays broad to the stern; a shallow **dorsal spine**
  (1 block high, 3 wide) from the canopy's top back to z 8; **two engine pods** on short stub wings at the rear quarters.
- **Envelope**: body 10 wide × 7.5 tall (8.5 over the spine) × 24 long (z −12.5 to 11.5); pods out to **±8.25** (span
  16.5); **9.5 tall** on its gear.
- **Canopy**: raked about **35°** over z −10 to −7, 7 wide at its foot narrowing to 3 at the top, **three struts** (centre
  and two quarter lines, 0.2 wide, dark, with a hairline azure edge) and two side panes wrapping to the cockpit's walls
  (the glass blocks already there). The floor window under it stays.
- **Engines**: pods are 8-sided lofts **2.5 across, 7 long** (z 3 to 10), centres at x ±7, y D+1, on stub wings (bevelled
  plates 1 thick, swept 20°); each ends in a **nozzle with an azure glow ring** (`#2FA8FF`) and a white throat
  (`#E0F4FF`). The three stern thrusters become **one exhaust plate** across z 11 with three glowing slots.
- **Gear**: 3 legs (nose under z −8, mains under the pods), feet 1.2 across with a white "standing" light each.
- **Ramp**: from the port airlock (z −6), down to the grass, 6 long.
- **Colours**: **dark panelled hull** (`#2B3036` panels, `#1E2226` lower hull, seams `#15181B`, bevels `#4C535B`), light
  grey (`#A9B0B6`) canopy frame, gear and pod intakes, one amber livery band along the flank at the window line, amber
  strip under the canopy, azure engines. This is the owner's target: dark grey panelled hull, sloped glass cockpit, side
  pods glowing blue.
- **Budget**: hull 2,600, pods 2 × 400, gear 3 × 150, ramp 150: about **4,000**.

### Hauler: the box with outriggers

- **Silhouette**: a **blunt brick** with all long edges chamfered 1 block, a **wrap-around window band** across the bow (the
  existing glass row), a **raised cargo spine** (3 wide, 1.5 high) over the cargo bay with four ribs, and **four engine
  pods in a 2 × 2 cluster** at the stern on a cross-frame, like the reference hauler's side pods.
- **Envelope**: 12 wide × 8.5 tall (10 over the cargo spine) × 31 long (z −11.5 to 19), the pods within the body's width;
  11 tall on its gear.
- **Canopy**: none raked: the bow is a near-vertical **window band 9 wide × 2 tall** under a 1-block brow, with
  2 mullions; a small roof hatch.
- **Engines**: four short pods 2.5 across, 4 long, at x ±3.5, y D+1 and D+3.5, amber glow rings (`#FF8A1F`), white-hot
  throats.
- **Gear**: 4 heavy legs (two pairs), wide feet. **Ramp**: the **cargo ramp on the starboard side** of the cargo bay
  (z 7–9), 3 wide, folding down from the wall; the port airlock keeps a small 1-wide step ladder.
- **Colours**: **light hull** (`#A9B0B6` / `#C9CED2`), **hazard yellow and black chevrons** on the rear quarters and round
  the cargo door, dark under-hull, stencilled hull number. Amber running lights.
- **Budget**: about **4,000**.

### Disc: the saucer

- **Silhouette**: a **16-sided disc** with a bevelled rim (thickest at the rim's inner edge, thinning to a 0.5 lip), the
  **glass dome** in the middle (the dome blocks), a **cockpit blister** at the bow (a half-dome 7 wide over z −8 to −5),
  and a **rear fairing** carrying the three nozzles.
- **Envelope**: ⌀19 × 9.5 tall (dome) × 20 long with the fairing; with gear 11.
- **Engines**: three nozzles in the fairing at z 9–10; plus an **azure glow ring** under the rim (a thin unlit loop, the
  saucer's signature).
- **Gear**: 3 legs at 120°. **Ramp**: from the port airlock, curving with the rim.
- **Colours**: **light hull** (the old white stone → `#C9CED2`, `#A9B0B6`), an **azure band** round the rim at the
  porthole line (the old sea-green trim), portholes as octagonal frames, dome glass `#9FD3E6`.
- **Budget**: about **3,500** (a 16-gon disc is cheap).

### Needle: the dart

- **Silhouette**: **long, low and narrow**: a sharp nose (a 4-sided point at z −16), a **smoked canopy** far forward
  (z −13 to −9, raked 25°, one centre strut), a flat body, **swept wings** at the deck line (root z 1–6, tip at x ±8),
  a **tail fin** (z 9–13, rising 3 above the roof), and **twin nozzles**.
- **Envelope**: 7.5 wide body × 6.5 tall (fin 8.5) × 30 long; span 17; 7.5 tall on its gear (fin 9.5).
- **Engines**: two nozzles 2 across at x ±2, z 13–14, **amber** glow with a long unlit flame plume in flight.
- **Gear**: 3 thin legs. **Ramp**: from the port airlock, just ahead of the wing root.
- **Colours**: **darkest hull** (`#15181B`, `#1E2226`, panels `#2B3036`), smoked canopy, **amber** strip along each wing's
  leading edge, red tail light. The old ochre lamps → amber.
- **Budget**: about **3,000**.

### Clipper: the ribbed one

- **Silhouette**: a **ship-like hull**: a raised **ridge** down the roof (the existing ridge), a **glass bow** that sweeps
  up like a prow, a **bowsprit** spar (1 thick, 4 long) ahead of it, and the **copper ribs** standing **0.25 proud** of the
  hull every 3 blocks (z −6, −3, 0, 3, 6, 9), carried over the roof and down to the keel. Two short **vane fins** on the
  ridge (folded sails).
- **Envelope**: 10 wide × 7.5 tall (8.5 at the ridge) × 28.5 long with the spar; 9.5 tall on its gear.
- **Engines**: three **bell nozzles** (copper, flared) at z 12–13, **amber-orange** glow (`#FFB45C`, white throat).
- **Gear**: 3 legs. **Ramp**: from the port airlock.
- **Colours**: SHIP_KIT 6.7 left the wood to the owner: proposed **warm dark panels** (new swatches: `#2E241D`, `#3A2E25`,
  `#4F3D2E`, seam `#1E1813`) with **copper ribs** (`#B87333`, `#8C5A2B`, highlight `#D9955A`); the bow glass clear.
- **Budget**: about **3,800**.

| Ship | Hull envelope (w × h × l, landed h) | Canopy | Engines | Glow | Gear | Ramp |
|---|---|---|---|---|---|---|
| scout | 16.5 × 8.5 × 24 (9.5) | raked 35°, 3 struts | 2 side pods + exhaust plate | azure | 3 | port, 6 long |
| hauler | 12 × 10 × 31 (11) | bow window band | 4 pods, 2 × 2 | amber | 4 | starboard cargo ramp |
| disc | ⌀19 × 9.5 × 20 (11) | bow blister + dome | 3 nozzles + rim ring | azure | 3 | port |
| needle | 17 × 6.5 (fin 8.5) × 30 (7.5) | smoked, raked 25° | twin nozzles | amber | 3 | port |
| clipper | 10 × 8.5 × 28.5 (9.5) | glass prow | 3 copper bells | amber-orange | 3 | port |

## 6b. The interior skin: panel rules

The reference dresses each 6 m face by rules over its neighbours (1.4). Ours does the same **per block face**, grouping
faces into runs so the result reads as big panels, not tiles.

**Classifying.** For every frame-block face that borders inside air, the generator knows: which way it faces (wall, floor,
ceiling), its height in the room (from the deck), its neighbours along the wall (wall, door, window, corner) and the room
it belongs to (with its purpose and accent colour, from `sim/rooms.h`).

**The profile (4-block-high rooms; the scout, hauler, disc and clipper cabins).** In blocks from the wall face and the deck:

```
   ceiling: flat panels; light trough 1 wide, 0.1 deep, down the room's long middle (where the lamps were)   y 4.0
   upper chamfer: (0, 3.25) → (0.75, 4.0), 45°; ceiling-edge strip in the accent colour at its lower edge
   waist band: vertical, y 1.1 → 3.25; one bevelled inset panel per block face (inset 0.06, bevel 0.08)
   accent strip: y 1.0 → 1.1 (waist height, lights the floor)
   skirt: y 0.5 → 1.0, leaning out 0.1 as it rises
   foot fillet: (0, 0.5) → (0.5, 0), 45°, along every wall-floor edge                                       y 0
```

For **3-high rooms** (the needle, the disc's rim): foot fillet 0.35, no skirt, waist band to 2.4, upper chamfer 0.6 × 0.6.
For **5-high and taller** (the hauler's hold, the disc's dome, station halls): the waist band grows; above 4 the wall
gets a second panel row and the upper chamfer stays 0.75.

**Ribs.** A frame every **3 blocks** along the room's long axis (z ≡ 0 mod 3 in ship coordinates, so ribs line up with
the hull's panel lines outside): 0.3 wide, standing 0.15 proud, following the profile up the wall, across the ceiling and
down the other side, landing on a small foot plate. Ribs skip door and window openings and stop at bulkheads. Rooms shorter
than 3 get a rib only at their middle.

**Panels and "busy" faces.** Waist-band faces between ribs get bevelled inset panels; **one face in four** (by a hash of
its position, never two side by side) becomes a **busy panel** picked by room purpose, as the reference furnishes whole
walls: cabin → bunk alcove edge, locker grille, label plate; engine room → pipe run, valve wheel, gauge, vent; cargo →
rack uprights, hazard stencil; bridge → small screen, switch bank. The skirt and upper chamfer run as **continuous strips**
between ribs (no per-block seams).

**Corners.**
- **Inner vertical corner** (two walls meet at 90° on the inside): a **45° corner fillet 0.5 wide**, full height, with a
  narrow cabinet front in the waist band (the reference's corner cabinets). Foot fillets and chamfers mitre into it.
- **Outer corner** (a wall turns away, e.g. a bulkhead's end): a 0.25 bevel down the edge, strips wrap round it.
- **Diagonal steps** (the nose taper's staircase of walls): fill each step with one slanted panel so the wall reads as a
  single angled plane; the foot fillet follows it.

**Doors** (a 1–3 wide, 2 high gap in a wall). The reference's doorways are short tunnels with cut top corners; ours:
**jambs 0.3 deep standing 0.2 proud**, a header with **0.5 × 0.5 chamfers** in its top corners (an octagonal opening),
the **frame carried through the 1-block wall** as a short tunnel, a **hazard-striped sill plate**, a **status lamp** over
it (green open, red sealed), and the door leaf drawn as the door block's low-poly sliding panels. Airlock doors get yellow
and black frames on both faces.

**Windows.**
- **Side windows** (a glass block in the waist band): an **octagonal porthole frame** 0.15 deep; a run of 2 or more becomes
  one strip window with a **mullion every 2 blocks**.
- **Canopy glass** (the bridge): the frame meets the hull's struts (6a); inside, the struts come down to a **dash ledge**
  0.9 above the deck in front of the helm.
- **Floor windows**: a raised 0.1 rim.

**Floors.** Carbon deck panels (the twill of SHIP_KIT 6.6), a seam every 2 blocks across the room; a **glowing runner**
down the middle of corridors and cabins (cells farthest from both side walls), with an arrow every 4 blocks toward the
airlock; **grating** over the keel line in engine rooms and holds (the carrier's walkway trench, as a 3-wide grated strip
0.1 down); hazard edging round hatches and pads.

**Ceilings.** Flat panels between ribs; the light trough down the middle; in engine rooms a **corrugated** ceiling (a ridge
every 0.33 block, as the reference's style A) and a pipe run along one side.

**Styles.** Four interior families after the reference's four, one per hull family; the profile rules stay, their
proportions change:

| Family | Profile | Ceiling light | Ships |
|---|---|---|---|
| **Octa** | the profile above | one trough | scout, hauler |
| **Clean** | foot and upper as 0.3 round fillets (3 facets), no skirt | two panels | disc, waystation halls |
| **Rugged** | upper and lower corners bulged with machinery boxes | beams + lamps | engine rooms of every ship, clipper |
| **Wedge** | walls lean in 0.3 toward the floor, upper chamfer 1 × 0.75 | one trough | needle |

**Colour.** 80 / 15 / 5 (SHIP_KIT 6.2): panels and floors dark, fittings and frames light grey, accents only on strips,
lamps and screens. **One accent per room** (azure: bridge and cabins; amber: engine room, cargo, galley; green: med).

**Cost and caching.** About 18 triangles a waist panel, 8 a strip segment, 12 a fillet run per block, 24 a rib segment:
the scout's whole inside (about 600 faces) comes to roughly **10,000 triangles**. Built per room, cached, rebuilt only when a
block in or next to the room changes (the spec's rule).

## 6c. The waystation: a station you fly into

Today's waystation (`src/gen/station_realm.cpp`) is a domed concourse with four arms (docking with the arrival pad and the
shipyard console; fuel depot with its counter, two refineries and tanks; med bay; workshop with a fabricator, crafting table,
suit bench and the trade terminal), a job board by the docking arm. Remade after part 4, keeping every service
(`src/sim/station.cpp`, `data/space/station.json`):

### Outside (in the space realm)

- A **faceted octahedron about 200 blocks** across (eight 140-block triangle faces, the edges chamfered): the reference's
  polyhedral station is already our low-poly look. The **front face** holds the mouth.
- **The mouth: 48 wide × 26 tall**, a frame 4 deep lined with azure light blocks, a **runway glow** strip from the mouth out
  over the approach (cyan → violet, unlit).
- Seeded features like the newer station's slots: **top** (dome, tower or none), **bottom** (wheel, antenna or none),
  **ring** (a partial or full ring 260 across, or none). One station per system, so a seed per system.
- Budget about **8,000 triangles**; far silhouette 1,200.

### Flying in

1. **Approach point 150 blocks** in front of the mouth (the reference: about six mouth-widths). Inside that bubble the
   station hails and the HUD marks a free pad.
2. Fly through the mouth at under 12 b/s (OPEN_SPACE 6.4's landing speed); crossing the mouth's plane moves the ship
   into the **station realm**'s tube with the same speed and heading.
3. The ship (drawn as its hull model) runs the **tube** and settles on its pad (hover 3, then down). The ship's own realm
   stays as it is; the station realm only shows its hull, parked.
4. Leaving: from the pad, lift off, out the tube, and the station realm hands the ship back to space at the mouth.
5. The **arrival teleporter** stays (the beam pads keep working), now at the concourse.

### Inside (in the station realm), in blocks

```
                         +------------------ concourse 48 x 24 (two levels) --------------+
     [med bay 12x12]==6==|  core window   [teleporter]   trade kiosk ring   job board     |==6==[workshop 12x12]
                         +--+-----------------------------------------------------------+--+
                         |d |                                                         | d|
                         |e |    [pad 3]            aisle 10           [pad 4]        | e|
                         |c |    22 x 30                               22 x 30        | c|
                         |k |                                                         | k|
                         |  |    [pad 1]                               [pad 2]        |  |
                         |8 |    22 x 30                               22 x 30        | 8|
                         +--+------------------ hangar 72 x 80 x 24 -------------------+--+
                                     \___ tube 40 long, 44 wide, 24 tall, two gate rings ___/
                                                   mouth 48 x 26 (front face)
```

- **Tube**: 40 long, 44 wide, 24 tall; **gate rings** of azure light at 12 and 28; runway lights on the floor.
- **Hangar**: **72 wide × 80 long × 24 tall**, the "Clean" skin family, supports every 12 (the reference's 21 m rhythm
  scaled). **Four pads, 22 × 30**, in a 2 × 2 grid centred at x ±16 and z 22 and 58 in from the hangar's mouth (aisle 10);
  our biggest hull (the hauler, 12 × 31) just fits, the others with room to spare. Per pad: a hazard border, a ring of
  floor lights, **three warm floodlights 10 above** (colour `#FFD491`), and a **pad post** at the pad's back-left corner
  where the ramp lands (the reference's exit point). A 2-pad hangar (72 × 44) is the cheap fallback.
- **Side decks**: **8 wide, 5 above the pad floor**, both long walls, full length, railings; **stairs at the back corners**
  (4 wide, 5 rise, 10 run: 27°).
- **Left deck**: the **fuel depot** (its counter, two refineries, the tanks: the depot stall), placed over pads 1 and 3 so
  its fuel lines run down to them; further back the door to the **med bay**.
- **Right deck**: the **shipyard** (its console, a turning holo of a hull, crates and pallets, a cargo drone parked: the
  shipyard stall); further back the door to the **workshop**.
- **Concourse**: **48 wide × 24 deep**, ground at the pad floor and a mezzanine at deck level (5), **pillars on a 6 grid**.
  Ground: the **trade terminal** as a kiosk ring in the middle (the terminal stall), the **job board** beside it, the
  **arrival teleporter** at the back centre, benches. Mezzanine: an overlook over the pads, standing displays of suits
  and packs. **Back wall**: a window 12 wide × 10 tall onto the **core well**: a glowing reactor sphere ⌀16 in a pit, the
  centrepiece seen from the pads.
- **Side rooms**, after the reference's 12 m rooms: **12 × 12 × 5**, reached from the decks by a corridor 6 long, 4 wide,
  4 tall through an **octagonal door 3 × 3**:
  - **Med bay**: the med console in the middle (the round-table spot), **beds on the four corner diagonals**, plant pots at
    the wall midpoints, a hanging screen over the console (green), standing lamps.
  - **Workshop**: the **fabricator** in the middle, crafting table and **suit bench** on corner diagonals, a tool rack
    wall, a hanging screen (amber).
- **Signs** at each deck door and the concourse, as today; **standing** (sim/station.cpp) unchanged.
- **Footprint**: about 108 wide × 160 long with the core well (7 × 10 chunks). Every room is a frame-block structure
  with the skin; the station's air stays the ship's kind.

## 6d. Low-poly fittings in the reference's spirit

Sizes in blocks (w × h × d), each sitting on its block (the prop layer: `src/assets/prop_lowpoly.*`). Budgets: 600 a
fitting, 1,200 a machine. **Done** = already in the prop layer.

| Fitting | Size | Built from | Glow | Budget | Reference cue |
|---|---|---|---|---|---|
| captain's seat (the helm) | 1 × 1.3 × 1 | done | arm switches | 600 | bridge seat under the glass's back edge |
| crew seat | 1 × 1.1 × 1 | done | | 600 | |
| helm console | 1 × 1.2 × 1 | done | screens | 1,200 | 5 screens across 1.2 m at 1.7 m |
| cargo crate | 1 × 1 × 1 | done | stencil | 600 | large crate 1.1 × 1.1 × 1.2 |
| bunk | 1 × 1 × 2 | done | reading lamp | 600 | |
| kit locker | 1 × 2 × 1 | done | status lamp | 600 | |
| bench (crew, 3 seats) | 3 × 1 × 1 | slats on chamfered legs | | 600 | benches on corner diagonals |
| side console (wall) | 1 × 1.2 × 0.5 | angled desk + 2 screens | green text | 600 | small console 0.8 × 0.7 × 0.3 |
| wall monitor | 1.5 × 0.8 × 0.25 | framed screen | screen | 400 | 1.5 × 0.8 × 0.5 |
| hanging monitor | 1.3 × 1 (drops 2.4) | ceiling stalk + 4-sided screen box | screens | 600 | 1.3 × 2.8 × 1.4 |
| desk monitor | 1 × 1.8 × 1 | desk + tall screen | screen | 600 | 0.9 × 1.8 × 0.8 |
| holo projector | 1 × 0.5 × 1 | disc base + unlit cone + sheet | holo blue | 600 | |
| star table | 2 × 1 × 2 (master + fillers) | round table + turning globe | holo | 1,200 | the map merchant's globe |
| crate, large (hazard) | 2 × 1.2 × 1 | box + corner caps + hazard bands | | 600 | 2.3 × 1.2 × 1.2 |
| crate stack | 2 × 1 × 1 | two small boxes | | 600 | 1.8 × 0.9 × 1.1 |
| pallet with crates | 1.5 × 1.2 × 1.5 | slab + crates | | 600 | pallet 1.6 × 0.1 × 1.5 |
| storage box (small) | 0.7 × 0.6 × 0.8 | chamfered box | latch lamp | 300 | 0.7 × 0.6 × 0.8 |
| server stack | 0.6 × 1 × 0.8 | box + blinking rows | status rows | 300 | 0.6 × 1.0 × 0.8 |
| wall fan vent | 1 × 1 × 0.25 | ring + 5 blades | | 300 | 0.3 × 1 × 1 |
| pipe run (wall) | 1 × 0.3 × 0.3 per block | shafts + clamps | | 150 a block | |
| cable tray (ceiling) | 1 × 0.15 × 0.5 per block | U channel + cables | | 150 a block | |
| galley counter | 2 × 1 × 1 | counter + hob + kettle | hob | 1,200 | the kitchen wall |
| med pod | 1 × 2.4 × 1 (master + filler) | capsule + glass + scan ring | green ring | 1,200 | cryo chamber 1.7 × 3.2 × 1.7 |
| suit bench | 2 × 2 × 1 | frame + hanging suit + arms | | 1,200 | |
| fabricator | 1 × 1.5 × 1 | press + bed + nozzle | work light | 1,200 | |
| refinery | 1 × 2 × 1 | drum + hopper + pipes | gauge | 1,200 | |
| life support | 1 × 2 × 1 | tank pair + fan | status | 1,200 | |
| fuel tank | 1 × 2 × 1 | capsule + bands + valve | level strip | 600 | |
| breaker panel | 1 × 1 × 0.25 | box + lever | lamp | 300 | |
| nav table | 1 × 1 × 1 | angled table + screen | holo | 600 | |
| teleporter pad | 1 × 0.2 × 1 (3 × 3 look) | disc + ring | ring | 600 | |
| lamps: wall, standing, beacon | 0.3–1 | shaft + shade | yes | 150–300 | standing lamps in every room |
| plant pot | 0.6 × 0.9 × 0.6 | pot + low-poly leaves | | 300 | 0.5 × 0.9 × 0.6, at wall midpoints |
| round table + chairs | 2 × 1 × 2 | top + pedestal + 4 chairs | | 1,200 | the side rooms' centrepiece |
| shop counter | 3 × 1 × 1.5 | counter + top | edge strip | 600 | half-counter 6.8 × 0.9 × 4.2 |
| kiosk terminal | 1 × 2 × 0.7 | pillar + angled screen | screen | 600 | shop terminal 2 × 2 × 0.7 |
| railing | 1 × 1.1 per block | posts + 2 rails | | 100 a block | rails in 1.25 / 2.5 / 5 m pieces |
| landing pad (station) | 22 × 0.2 × 30 | plate + hazard border + light ring | lights | 1,200 | 10.7 × 12.3 pad, lights 10.5 up |
| pad post | 1 × 1.5 × 1 | pillar + screen + light | yes | 600 | the pad's exit point |
| floodlight | 1 × 1 × 1 | housing + lens | warm | 300 | three per pad |
| Outside the hull: gear leg, nozzle, nav light, landing light, antenna | per ship | lofts, shafts | yes | in the hull's budget | |

---------------------------------------------------------------------------------------------------------------------

# 7. The 15 rules to keep

1. **Build from slots** (cockpit, body, wings, engines, fins, gear): parts on one axis, mirrored pairs, optional "none"
   choices. Our five hulls are five slot fillings; built ships later choose the same way.
2. **Model parts in place round one origin**, and keep slot locators for gameplay (core, cockpit, wings, engines,
   repair points).
3. **Cockpit forward and high, wings mid-body a little aft, engines on the centre line at the stern.**
4. **Generate the inside from the room graph**: walls where nothing is joined, doorways where something is, themed walls
   by room purpose. Our skin does this per block face.
5. **Generate the outside the same way** (sides, outer corners, bevels from neighbours); the frame ring is the margin.
6. **No box rooms**: chamfer floor-to-wall and wall-to-ceiling; flat narrow ceiling with one light run.
7. **Three wall bands**: skirt, panel band, upper band; an accent strip at waist height.
8. **Ribs every 3 blocks**, matching panel lines outside.
9. **Corners and doorways are pieces with depth**: corner fillets, octagonal door frames carried through the wall.
10. **One furnished face in four**, by room purpose.
11. **Glow is unlit paint**: white-hot core, coloured rim; engines with a glow ring and a far flare.
12. **Liveries from channels**: hull, secondary, trim, under-metal, one band; panels and stencils, not texture noise.
13. **The station is one axis**: approach, mouth, tube, pads, concourse, core; ships on the floor, people on decks above.
14. **Services line the decks at a steady spacing**, each a small dressed stall; small rooms follow one furniture layout
    (centre feature, corner diagonals, wall midpoints).
15. **Far things are cheap**: a polyhedral station and a faceted asteroid look right at a few thousand triangles.

---------------------------------------------------------------------------------------------------------------------

## Sources (local study copy, read only)

- `models/common/spacecraft/`: the small-ship class folders (part descriptors and scenes for the hauler, fighter,
  shuttle, explorer, rare and solar-sail classes; cockpit, hull, wing, engine, thruster, fin, gear and accessory parts;
  their materials), the shared folder, the modular builder's folder (modules, snap points, placement entities, about 360
  part scenes including structural pieces, rooms, walls, floors, ceilings, doorways, bridges, landing bay and ramp,
  engines, legs, wings), the carrier's procedural scenes.
- `models/planets/biomes/common/buildings/parts/buildableparts/` (the carrier's corridor and room pieces) and the side-room
  layouts under `models/planets/biomes/common/buildings/parts/`.
- `models/space/`: the station folder (both station families, their descriptors, dock and hangar pieces, locators, shops,
  decor), points of interest, asteroids, wrecks, props; `models/effects/` (station and ship effect names only).
- `metadata/reality/tables/`: the building-parts table (part id → style → model), the derelict-carrier layout table.
- Textures opened for colour and layout only: ship hull patterns and trim sheet, light sprites, the builder's interior
  texture sheet and trim, the station runway and entrance glow; the procedural texture recipes (pattern chances and
  palette slots).
- DokuQuest: `docs/superpowers/specs/2026-12-01-lowpoly-ships-design.md`, `docs/research/OPEN_SPACE_NOTES.md`,
  `docs/research/SHIP_KIT_NOTES.md`, `src/gen/ship_designs.cpp`, `src/gen/station_realm.cpp`, `src/sim/station.cpp`,
  `data/space/station.json`, `src/assets/item_lowpoly_kit.h`, `src/assets/prop_lowpoly.h`.
