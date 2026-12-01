# Direction notes: making the space expansion look and feel right

A design read of the owner's three target shots (cockpit, bridge, landed ship) against our current skin and prop shots,
with rules the builders can apply directly. It refines SHIPS_AND_STATIONS_NOTES 6a/6b/6d and OPEN_SPACE_NOTES 1.10/2.7;
where a number here differs from those, this one is the correction and the reason is given. 1 block = 1 m throughout.

The one-line verdict: **our pieces are the right kind of thing, but the picture is wrong.** The targets are small, warm,
crowded rooms wrapped round a huge window onto a loud sky. Ours are big, grey, evenly lit, empty rooms with a small window
onto nothing. Fix the picture (window, light, colour, density, room size) before modelling more pieces.

**The owner's own words outrank every note and design here.** Read against all their messages, the rules are:
this is its own game, not a block-game look-alike; blocks only for player building and villages; "I gave you the examples which are very clear
visually what I want"; never repurpose stone, wood, signs or chests as ship parts ("add blocks, do not just repurpose");
ships, stations and space like the open-space reference, **not** the cube look of the voxel space game; first person is
the real body, never floating arms; everything controller-first; particle fire, not picture cards; beds two blocks long;
and "everything fits as if it belongs, nothing useless", improved with no regression. The style to keep is the one they
approved on 29–30 November: **faceted shapes painted with the game's own pixel pictures** (the chicken, the dome
furnace, the grindstone, the character renders), not flat untextured polygons.

# A. Gap analysis, ranked by how much it matters to the feel

| # | Gap | In the targets | In our shots | Fix (detail in B/C) |
|---|---|---|---|---|
| 1 | **The window is not the hero** | Glass fills 35–50% of the screen from the helm; raked, faceted, struts converge; you look *up and out* | A 6 × 2 flat grid of 1-block panes in a flat wall, about 6% of the screen: an office window | Canopy as a faceted bay, 3–4 blocks tall, sill at 0.9, struts only at facet joins (B4) |
| 2 | **Nothing outside** | A ringed giant at 35–40°, a magenta spiral nebula, 15–20 faceted asteroids at three depths, a lit planet limb | Flat cloud and a tree line | Sky Kit first, even before more props (C1) |
| 3 | **One flat value, no light mood** | Warm amber lamps pooling on walls, cool glow from screens and strips, dark corners; orange and blue together | Everything `#3A4047`-ish; day and night shots are identical; white ceiling squares read as office tiles | Warm/cool coloured block light, dimmer base, baked crease shade (B5) |
| 4 | **Empty and oversized** | Rooms 5–7 wide, 3–4 high; something against every wall; about one prop per 1.5 m of wall | A hall about 14 wide and 5 high with four props in the middle | Cap room sizes, dress the walls, density rule (B6) |
| 5 | **No material variety** | Five materials at once: dark metal, light metal, wood (crates, bunk, chair), cloth, glass/glow | Grey props on grey panels on grey floor | A 5-material palette with fixed shares (B3) |
| 6 | **The panel grid still says "blocks"** | Big plates, mixed sizes, struts and beams breaking the rhythm | One bevelled square per block face, everywhere, same size on wall and ceiling: the cube grid drawn in relief | Merge panels across block faces, three bands, no 1 × 1 panels (B5) |
| 7 | **Accent is a stripe, not a light** | Thin glowing bars, in short segments, set into struts and floor runners, always in orange + blue pairs | One thick flat band at eye height that switches from blue to orange mid-wall | Segmented thin glow strips, paired colours, lower and higher than eye level (B5) |
| 8 | **Props are thin and small** | Chunky: wrap-round desks with three or four monitors, thick-railed built-in bunks, crates in stacks | A 1-block console, low lounger seats, a bunk of thin tubes (reads hospital/prison) | Minimum member thickness, bigger hero props, built-ins (B7) |
| 9 | **No screens worth reading** | Green-text CRT, cyan/violet holo cards tilted on the dash, a green wire orrery in the glass | Three tiny monitors | Screens are the cheapest "alive" cue: more, bigger, animated (B7) |
| 10 | **The floor is a tile grid** | Carbon deck with an orange and a blue runner side by side, light plates with rivets, a raised hatch | Plain square tiles | Deck plan in B5 |
| 5b | **Unpainted models** | Faceted shapes carrying pixel paint: riveted plates, wood grain, carbon weave, key caps | Flat single-colour polygons: reads as a different game from the approved low-poly animals, furnace and bodies | Paint every skin panel and prop from tiles (see "On texture") |

Items 1–5b are 80% of the gap and none of them needs a new model. Do them first.

What is already right and should be kept: the faceted shapes, the chamfer language, the hazard-yellow latches on
the crate and lockers, the crate's amber corner posts (the best-looking prop: it has two materials and one accent), the
bunk's two-block length.

**On texture (the owner's approved style decides this).** Their targets and their approved models are **painted**: a
faceted shape wearing pixel pictures at the game's 32-pixel-a-block density. Our skin and props are flat colour, which is
why they look unfinished beside the rest of the game. So: paint every panel, plate and prop with `tileP`/`pic` from
purpose-made ship tiles (dark riveted plate, light plate, carbon twill, louvre, hazard stripe, key grid, bunk cloth) and
the pack's own wood for crates, bunk rails and cabin infill ("still with our wood textures"). New tiles, never reused
stone or planks. The B3 colours are the tiles' average values. On top of the paint keep **bevel highlights** one step
lighter, **dark seams** 0.03 wide and **stencils**; a surface larger than 2 × 2 with only one tile and no break is unfinished.

# B. The example ship, translated into rules

## B1. What the landed ship in the target actually is

Read off the shot (player 1.8 tall as the ruler): about **22 long, 7 wide in the body, 6 tall on the ground**, pods out to
about 11 across. Its features, front to back:

1. **A greenhouse nose**: the front fifth is nearly all glass, four or five panes in a faceted barrel with thin dark
   frames, screens glowing inside it. Not a slit windscreen.
2. **A stepped, boxy body** built from visibly separate plates: big rectangles 2–3 long, each a slightly different grey,
   with dark gaps between. It is chunky, not sleek. Roof plates step up toward the stern.
3. **A huge side door**: an octagonal frame about 4 wide × 3.5 tall, 0.5 thick, with a lit warm rim, and the whole warm
   interior on show through it. This is the shot's focal point: the brightest, warmest thing in the frame.
4. **A short, wide ramp**: about 4 wide × 3.5 long, ridged, light grey with a dark border, lying nearly flat.
5. **Raised square vents** on the flank: a 2 × 2 louvred panel in a bronze/tan frame, standing 0.2 proud.
6. **Stacked engine pods**: two fat cylinders one above the other on each rear quarter, each with two azure glow bands
   and a cone of blue flame (particle fire, not a card); a large slab fin/cowl above them raked back about 30°.
7. **It sits low.** The belly is about 0.5 off the grass; no spindly legs are visible. The deck is about 1.5 above ground.

## B2. Shape language: ten rules for every hull

1. **Three masses, never one.** Nose (20% of length), body (50%), engine block (30%), each a separate loft with a
   visible step of 0.3–0.5 where they meet. A single smooth loft reads as a toy; stepped masses read as a ship.
2. **Chunky proportions.** Length : width : height near **3 : 1 : 0.8** for the body alone; with pods the plan is about
   2 : 1. Nothing tapers to a point; noses end in a flat face at least 1.5 wide.
3. **Section shape: the cut rectangle.** An 8-point section with 45° chines of 0.75 at the top corners and 1.0–1.25 at
   the bottom corners (bigger below, so the belly looks tucked and the ship looks heavy on top). Never a regular octagon
   for the body; keep round sections for pods and nozzles only (8 sides).
4. **Plates, not paint.** Lay **raised plates** over the loft: `Kit::plate` rectangles 2–3 long × 1.5–2.5 tall, 0.06–0.1
   proud, bevelled 0.05, with a **0.12 dark gap** between neighbours (the loft underneath painted seam colour shows
   through). Cover 60–70% of the flank; leave the rest as recessed loft. Vary plate length by a hash (2, 2, 3, 2, 3) so
   the row never looks like a block grid. This replaces "trim quads every 3 blocks" as the main panel-line device; keep
   the 3-block rib alignment only for the gaps.
5. **Three greys by height.** Roof and upper plates light, flank mid, belly and recesses dark. See B3.
6. **One big opening per side at most**, with a **thick frame** (0.4–0.5 wide, 0.25 proud, chamfered 0.5 at its four
   corners) in the light metal, and a glow rim inside it.
7. **Greebles in clusters, not sprinkled.** Three or four clusters a side, each 2 × 2 or smaller, at mass joins: a
   louvred vent in a bronze frame, a pipe pair (shafts r 0.08) with two clamps, a hatch with a hazard bar, an antenna
   mast (shaft 1.5 tall + a small dish), a grab rail by the door, a recessed light. Budget 60–120 triangles a cluster,
   **400–500 a hull**. Between clusters the hull stays calm.
8. **Pods are the jewellery.** Each pod: an 8-sided loft 2.2–2.5 across × 6–7 long with a **flared intake lip** (radius
   +0.15 over the first 0.4), **two glow bands** 0.2 wide at 55% and 75% of its length (azure, unlit), a **stepped
   nozzle** (radius 1.0 → 0.8 → 0.7 over the last 1.0) with a white-hot throat disc, and a pylon plate 0.6 thick. Stack
   two per side on the scout rather than one (the target does), offset 0.3 so the upper sits further aft.
9. **A fin or cowl over the engines**: one big bevelled slab per side, 4 long × 2.5 tall × 0.5 thick, raked 30°, in the
   light grey. It gives the silhouette its back-heavy "tail up" line and hides the pod pylons.
10. **Sit low.** Gear is short and thick: skids or stub legs holding the belly **0.5** off the ground (not 1), feet 1.5 ×
    1.0 pads with a chamfer. With a 2-block keel the deck is 2.5 up; the **ramp is 4 wide × 5 long** (27°), four tread
    ridges 0.05 high, dark border 0.25, hazard chevrons on the last 0.5. (This replaces 6.0's "6.5 × 3, belly 1 up": the
    target ship hugs the ground and its ramp is wider than it is long-looking.)

**Silhouette test** before any detail: render the hull in flat black against white from the side, front quarter and top.
You should be able to name nose, canopy, door, pods and fin from the black shape alone. If not, the masses are wrong;
plates will not save it.

## B3. Colour and value structure

**Correction to 6a:** the proposed hull (`#2B3036` panels on `#1E2226`) is too dark. Against a space sky it disappears,
and in the target the ship is a **mid-grey** object with light plates. Keep the dark values for seams, recesses and the
belly only.

| Role | Share of hull | Colour | Notes |
|---|---|---|---|
| Light plate (roof, fin, door frame, ramp) | 25% | `#A9B0B6`, bevel `#C9CED2` | the brightest non-glow value |
| Mid plate (flank) | 40% | `#6E757D`, bevel `#8C939A` | alternate with `#646B73` on one plate in three |
| Dark (belly, recesses, pod bodies) | 25% | `#3A4047`, deepest `#2B3036` | |
| Seam gap | lines | `#15181B` | |
| Warm trim (vent frames, door inner rim, one livery band) | 6% | bronze `#B07A3C`, light `#D9A25A` | the "tan frame" of the target; this is what stops it looking military |
| Glow | 3–4% | azure `#2FA8FF` / `#8FD6FF` / `#E0F4FF`; amber `#FFB45C` | engines azure; door rim, landing lights and cabin spill amber |

Rules: no more than **one hue of paint** besides grey per ship (the livery: bronze by default, player-dyed later);
**glow colours are fixed by meaning** (azure = engines and power, amber = habitation and doors, red/green = nav lights,
yellow-black = hazard). Value order top to bottom is always light → mid → dark. Apply a cheap vertical shade in the finish
step: multiply colour by 1.0 at the roof line down to 0.85 at the keel.

## B4. The canopy and window framing

- **Faceted, never flat.** The bridge glass is a bay of **5 facets in plan** (centre 3 wide, two quarters 2 wide turned
  30°, two sides turned 60°) and **2 in section** (a lower band raked 20° from vertical, an upper band raked 55° running
  back into the roof). That gives the target's converging triangles and lets you look up at a planet overhead.
- **Size.** Glass from **0.9 above the deck to the ceiling line and 1.5 into the roof**; at least 7 wide at the sill.
  From the captain's seat (eye 1.2 when sat, 2.5 back from the sill) glass must cover **at least 40% of the screen at 70°
  FOV**. Make this a screenshot test.
- **Struts.** Only at facet joins: 0.25 wide, 0.3 deep, dark (`#2B3036`) with a light bevel; each carries a **glow bar**
  0.05 wide × 0.8 long, azure on the side struts and amber on the two flanking the centre pane (the target's paired
  orange/blue). No per-block mullions anywhere on a ship.
- **The dash ledge.** A ledge 0.6 deep at 0.9 high follows the bay under the glass; consoles sit on or into it, so screens
  overlap the bottom of the view (CRT glow against space is the cockpit shot's whole charm).
- **Side windows.** Never a single 1 × 1 pane. Runs of 3+ as one strip with chamfered ends and a mullion every 2; or a
  1.5-diameter octagon porthole spanning two faces.
- **Glass.** 12–18% tint, a faint diagonal reflection streak (two pale quads at 6% alpha per pane); from outside, smoked
  enough to hide the far wall but let screens and lamps show as glowing dots.
- **Under the hood** the frame blocks remain a stepped stair of glass blocks; the skin fills each step with slanted panes
  (6b's diagonal-step rule). Collision stays on the grid; the eye reads the slope.

## B5. The interior skin: what changes

1. **Kill the per-block panel.** Merge waist panels into runs: between ribs (every 3) lay **one panel 3 wide**, or a 2 + 1
   split chosen by hash. Bands by height in a 4-high room: skirt 0–0.5 (dark, continuous), **lower panel 0.5–1.4**,
   glow strip 1.4–1.45, **upper panel 1.45–3.25** (taller than wide: 3 × 1.8 landscape lower, portrait pairs upper),
   chamfer 3.25–4. Ceiling panels 3 × 2, never 1 × 1.
2. **Ribs get heavier**: 0.4 wide, 0.25 proud, light grey (`#8C939A`) against dark panels, with a 0.15 lightening slot
   and a foot plate. The rib is the main rhythm in both interior targets; it should be the first thing you see.
3. **Lighting, warm against cool** (the engine has coloured block light; use it):
   - Drop the ambient inside ships to about 35% of today's. Rooms should be lit by their fittings.
   - **Warm practicals**: wall lamps (a caged lantern on every second rib at 2.6 high) and bunk/galley lights emit
     **amber `#FFB45C`, level 10–11**. They make pools about 4 across with dark between.
   - **Cool practicals**: screens, holo cards and azure strips emit **azure `#8FD6FF`, level 6–7**; green CRTs emit
     `#6BFF8A` level 4.
   - **Replace the ceiling squares.** One recessed trough down the long axis (6b), in segments 2 long with 1 gaps, warm
     white `#FFE2B8` level 9, only in corridors and holds. Bridges and cabins get lamps and screens, no ceiling light:
     a dark ceiling over a bright window is the cockpit mood.
   - Bridge rule: keep it the **dimmest** room (level 6–8 at the floor) so the view and the screens win.
   - **Crease shade** baked in the skin's vertex colours: 0.7 at fillet inner edges, behind ribs and under the dash,
     blended to 1.0 over 0.4. This is the cheapest depth cue available and is missing from our shots entirely.
4. **Accents: two colours, paired, thin.** Replace "one accent per room" with **a primary and a secondary per room**
   (bridge and cabins: azure primary, amber secondary; engine, cargo, galley: amber primary, azure secondary; med:
   green + white). Strips are **0.05–0.08 tall**, broken into dashes (1.2 on, 0.3 off), and never at eye height: one at
   1.4 (the waist), one at the ceiling chamfer's lower edge, plus floor runners. Total glow area stays under 3% of the
   wall. Never change colour mid-wall.
5. **Deck plan** (the bridge target): a centre aisle of carbon twill 2 wide (`#1E2226` / `#2B3036` at 0.25 pitch, as
   flat alternating quads or a 2-tone tile), **flanked by a pair of runners: amber on the left, azure on the right**,
   each 0.08 wide, dashed; outside them **light plates** (`#6E757D`) 2 × 2 with four corner rivets (0.05 studs) and a
   dark seam. A raised hatch frame (0.1 high, 2 × 2, azure corner ticks) over the keel access. Hazard edging at doors.
6. **Warm material inside.** One wall family per ship uses **wood-tone infill** in the upper panel (`#7A5630`, bevel
   `#9A7240`) for cabins and the galley: the cockpit target's walls and ceiling are dark timber-and-iron, and that warmth
   is why it looks lived in rather than like a lab. Bridges and engine rooms stay metal.

## B6. Room size and density

- **Room caps for built-in designs**: bridge 7 × 6 inside, cabin 5 × 5, corridor 2–3 wide, hold up to 6 × 14; ceilings
  **3 on the bridge and cabins** (the wedge under the canopy), 4 elsewhere. The test hall in our shots (about 14 wide) is
  a station concourse, not a ship room; do not judge the skin in it.
- **Wall-dressing rule**: at least **60% of wall length has something against it** up to 1.5 high (console, locker,
  crate stack, bunk, rack, bench). Floors keep a clear aisle of 2.
- **Stack and lean**: crates in piles of 2–3 with one turned 15°; a tool rack on the wall above a bench; something on
  every horizontal surface (a mug, a datapad, a helmet: 20–40 triangle "table-top" props, 8–10 kinds).

## B7. Fittings: corrections to the first six, and the next ones

- **Minimum thickness 0.12** for any rail, leg or frame; typical 0.15–0.2. Edges chamfered 0.03–0.05. The bunk's tubes
  (about 0.05) are the reason it looks flimsy.
- **Bunk**: rebuild as a **built-in alcove**: two box bays 2 long × 1 deep × 0.95 high stacked, 0.15 side posts, a 0.3
  front rail in wood tone, mattress 0.25 thick in off-white with a 0.1 dark blanket fold over the foot third, a pillow,
  a small amber reading lamp inside each bay (level 6), a 3-rung ladder of 0.12 bars. About 450 triangles.
- **Captain's seat**: upright, not a lounger. Seat at 0.5, back to 1.5 with a head wing, armrests 0.15 thick with a
  stick on the right, a pedestal 0.4 across on a floor ring; leather brown `#6B4A32` cushions on a light metal shell.
- **Helm console**: a **wrap-round desk 3 wide** with returns, top at 0.9 sloped 12°, **three or four monitors** at mixed
  heights and tilts on arms, a keyboard slab, two rows of chunky buttons (0.08 cubes: amber, azure, red, white), and one
  **tilted holo card** (0.9 × 0.6, 25° back, azure or violet outline, unlit, 70% alpha) standing off the desk on a
  projector puck. About 900 triangles; it is the hero prop, spend the budget here.
- **Screens are alive**: every screen picks one of five cheap animations (scrolling green text, a bar meter, a rotating
  wire shape, a sweep, a blinking status grid), offset by position hash. A room with four moving screens feels crewed.
- **Crate**: keep the current one; add a **wood variant** (planks 0.25 wide with gaps, cross-brace, iron corners) and a
  dyed cargo-container variant (teal `#2E7C86`, red `#A8402E`, ochre `#C79A2E`, with an X-brace face) for stacks. The
  bridge target's left wall is nothing but these, and it supplies most of the room's colour.

Interior material shares (aim, per room): dark metal 45%, light metal 20%, **wood/leather 15%**, cloth/coloured
containers 10%, glass and glow 10%.

## B8. The rest of the owner's list, in the same language

The roadmap (docs/PLAN_EXPANSION_ROADMAP.md) asks for more than ships. Each should obey B2–B3 so the whole game reads as one kit:

- **Suits and visors.** Today's suit is a plain grey box for a head, bare gaps at the arms and two red cans on the back
  (the owner's shots). The helmet becomes a faceted bowl (ball 4 × 8) with a **clear visor at 15–20% tint and the face
  visible inside**, one reflection streak, a light collar ring, a chest unit with three small glow lights (azure power,
  amber air, red warning: they double as the air gauge others can read), chunky shoulder/elbow/knee plates 0.04 proud.
  Tier shows in silhouette (pack size, collar height), not just colour. In first person, a faint visor rim and breath
  fog at low air sell the suit better than any HUD bar.
- **Jetpack and six-way thrusters.** Nozzle flames as particle fire in the engine azure, thruster puffs at the six ports,
  a dust ring under you near ground; numbers as OPEN_SPACE_NOTES 2.7. A small diamond marker back to the ship at all times.
- **Multitool.** One body with a visible **mode head that changes shape** (cut: twin prongs; build: square emitter; weld:
  needle; scan: dish; salvage: claw; paint: nozzle) and a glow colour per mode; upgrade modules show as clip-on blocks on
  its rails, so a Mk 4 tool looks busier than a Mk 1. The Tool Cradle holds it open, exploded 0.1 apart, while upgrading.
- **Computers.** One system per console, and each console **looks like its job** from across the room: helm = wrap desk
  + orrery holo; power = bar-meter wall; cargo = grid of crate icons; damage = ship outline with red cells; star map = a
  table with a 1.2-wide holo dome. Opening one zooms the camera onto its screen (no separate full-screen menu look).
- **Alien life, hostile plants, bosses.** Same faceted build, but they own the **saturated colours** ships avoid: each
  planet kind gets one creature hue complementary to its sky. Hostile plants telegraph with a glow part that brightens
  before striking. Bosses need a silhouette readable at 100 blocks and one glowing weak point in the rift's colour, so the
  fragment trail has a visual signature across the universe (the centre uses that colour for its whole sky).
- **Your real body at every station.** In the captain's and crew seats you see your own legs, arms and hands on the
  stick and throttle; at a console your hands reach the keys while the camera eases in, inventory still usable. No
  floating arms, no hand-only views. Seats and consoles are therefore sized to the body (seat 0.5 high, desk 0.9, stick
  0.35 forward of the armrest end).
- **Small ships too.** The owner asked for the walkable modular ship *and* smaller craft: one 2-seat runabout (9 × 5,
  canopy you climb into, same plates, pods and colours) reuses every hull rule at a third of the triangles.
- **Characters and clothing layers; portable characters.** Layers add thickness outward (cloth +0.02, armour +0.05, suit
  +0.08) with the same bevel rules; a visiting player's ship and livery arriving in a friend's sky is itself a life cue.

# C. Immersion: what sells a living universe cheaply

## C1. The sky (the single biggest win; do it before more hulls)

The target sky is not subtle: it has **four layers**, and we need all four on screen in orbit.

1. **A hero body.** In every orbit bubble one body is drawn **big: 30–40° across**, off-centre, partly cut by the frame.
   Raise 1.10's "3–12° for other bodies" for the nearest neighbour or parent: 3–12° is right for the *rest*. A ringed
   giant: rings tilted 20–30° to the view, 1.4–2.3 radii, three bands with a dark gap, and **the ring's shadow as a dark
   stripe across the globe** plus the globe's shadow cutting the ring behind it (two cheap tests in the shader; they make
   it read as a solid object). Bands by latitude, flat-shaded: build the globe as a **faceted sphere (16 × 24)** so even
   planets are in the game's style.
2. **A nebula with a shape.** Noise clouds alone read as fog. Give each system **one landmark**: a spiral (log spiral
   arms, 2–3 turns, dark core, magenta `#C8328C` → violet `#5A2A9A` → rim orange `#FF9A5C`), a ring, a twin lobe or a
   rift, 25–45° across, stamped into the nebula cube at a seeded direction. Players navigate by it ("the eye is behind
   us") and it makes each system memorable.
3. **Midground rocks.** 15–25 **faceted asteroids** (low-poly models: a ball of 3 rings × 6 segments with seeded vertex
   pushes, 40–60 triangles, three sizes 3/8/20 across) drifting at 60–600 away, slowly tumbling, lit hard from the sun
   with a dark side. Not blocks: block asteroids are the cube look the owner rejected. Keep mineable ones as smooth
   terrain or models with break stages.
4. **Stars and haze.** Sparse stars (fewer, with 1% bright ones bearing a 4-point glint), a navy sky (`#071A2A`), never
   pure black; a limb glow where a planet's atmosphere meets space.

**Real orbits drive the light** (the owner: day and night "are real via their orbit"): the sun direction, body phases
and which neighbour hangs in the sky all come from the system's orbits, with drawn sizes cheated as above.

From the ground: the same hero body at 25–40° above the horizon with **atmospheric tint** (blend 40% toward the sky colour
by day, full strength at night), the nebula landmark at night, moons with phases. The landed-ship target is exactly this.

## C2. Scale and life cues, cheapest first

- **Space dust**: 200 small streaks in a box round the camera that move against your velocity. Without them, flight in
  space has no sense of speed at all. Half a day's work; essential.
- **Lights**: seeded amber dots on settled planets' night sides; a station silhouette with a blinking beacon.
- **Traffic**: 2–5 far ships per settled system as a glow dot with a 2-segment trail on slow splines between the station
  and planets; one passes within 300 every few minutes. No AI needed; they are sky dressing until close.
- **Portals and waystones as windows on the universe**: a live portal window showing another planet's sky colour and
  hero body is the cheapest proof the galaxy is real; frame portals so the far sky is in view. A waystone carries a
  small spinning faceted globe of its own planet (its palette), so the travel list is a shelf of worlds.

## C3. Arrival moments (stage each one; they are the memories)

- **Jump exit**: 0.4 s white-azure flash, streak lines collapse to points, the ship arrives **nose-on to the hero body**
  so it fills the canopy; a two-note sting; the system's name and star colour in small type for 3 s.
- **Planet approach** (cruise's last 8 s): the globe grows to fill the view, a limb glow, then a **cloud punch-through**
  (2 s of white with shake 0.15 and a roar) that hides the swap from globe to real terrain. Do not attempt a seamless
  descent.
- **Landing**: below 40 up, spotlights (two warm cones) find the ground, dust or leaves ring out at 6 up, gear thump
  (shake 0.1, 0.5 s), engines spool down over 3 s, then silence and the planet's ambience fades in. **Ramp**: a hiss, 1.2 s
  drop, and amber cabin light spills onto the ground (a level-9 amber light at the sill). Step out onto smooth terrain and
  low-poly plants with the giant in the sky: this is the third target shot, and it should happen on the first landing.

## C4. Sound (as important as any model; almost free)

- **Ship room tone**: a low hum (60–90 Hz) plus an air hiss, always on aboard; pitch rises 15% with throttle. Each room
  adds a layer (bridge: soft beeps every 4–9 s; engine room: a thrum 6 dB louder; cabin: nearly silent).
- **Vacuum rule**: outside in a suit, low-pass everything at 400 Hz and bring up breath and suit servo sounds; sounds
  through your boots (ship contact) stay. Stepping back through the airlock, the world "opens" over 0.5 s.

## C5. HUD and flight feel

- **In the seat, the cockpit is the HUD.** Speed, fuel and heading live on the helm monitors and a holo card; the screen
  overlay shows only a small reticle, a target bracket with name and distance, and a thin speed bar. Hide the hotbar and
  hearts while seated (fade in on damage).
- **Body markers**: a small diamond with name and distance on each planet/station within 15° of the reticle; hold to set
  a course. Controller: left stick pitch/yaw, bumpers roll, right trigger throttle, left trigger brake, A boost, X land
  prompt, Y cruise.
- **Camera**: the view leads into turns by up to 4°, the cockpit frame lags by 0.1 s (struts shift against the stars),
  roll into yaw by 15° automatically, FOV +6 on boost, idle sway 0.3° at 0.2 Hz. A third-person chase view at 1.8 hull
  lengths with a 0.25 s spring shows off the hull.

## C6. Planets

Keep the main world's smooth terrain; per world vary only the sky/fog palette, the ground and plant palette, one
**signature low-poly plant silhouette** visible on the horizon (fan trees, spires, caps, coral arms), and gravity/weather.
A hero body in the sky does more for "another world" than any terrain change.

## C7. What to skip

Seamless space-to-ground flight; real-scale orbits or distances; volumetric nebulae or clouds; dynamic shadow maps
inside ships (use crease shade and light pools); PBR or reflections (one fake streak on glass); block-built asteroids and
block-built NPC ships; walking NPC crews (until stations); procedural hull generation (five hand-shaped hulls plus parts
is plenty); per-pixel sky noise each frame; flat unpainted models; confetti-sized multi-coloured stars.

# D. Ship building

**Recommendation: sculpted parts outside, free blocks inside.** Players choose the hull from chunky low-poly parts
(always good-looking, impossible to make a cube) and decorate the inside freely with frame blocks, skin and fittings
(the building they already know). Three layers, in the order players meet them:

## D1. Layer 1: refit a hull you own (available from the first ship)

At a **shipyard pad** (station hangar or a base-built pad) the landed ship shows its **slots**: nose/canopy, wings or
fins, engine pods, gear, door/ramp, plus **livery** (the one paint hue, a band pattern from 6, glow colour for cabin
lights). Each slot has 3–5 options that fit that hull. Swapping is instant with a 0.4 s plate-by-plate rebuild effect.
This is a paint shop plus bolt-ons: low risk, gives every player a ship that is theirs, and reuses the starter hulls'
parts. Build this first.

## D2. Layer 2: build from modules (the real builder)

- **Grid**: the cell of SHIP_KIT_NOTES 1.3 (8 × 6 × 8 outside, 6 × 4 × 6 inside), stamped as real blocks by the Ship
  Assembly Console as agreed; hand-built ships commissioned with the Ship Keel get the same shells by rule 5. A ship is
  **3–12 cells**; warn at 16.
- **Module kinds, each a sculpted outer shell + a frame-block room**: bridge (3 nose styles), cabin, corridor, hold
  (1–3 long), engine room, airlock with ramp, and "shoulder" cells that are hull only. Each module carries its shell for
  every exposed face: **side shell, roof shell, belly shell, end cap**, picked by neighbours exactly as the interior
  skin picks panels (rule 5). Exposed corners get chine pieces, so any arrangement comes out chamfered and plated.
- **Bolt-ons on hardpoints**: pods (single, stacked pair, big single), wings (stub, swept, fin slab), gear (skids, legs),
  greeble clusters (vent, dish, tank, rail), lights. Mirrored by default (toggle off for asymmetric ships).
- **Why not freeform hull blocks**: any per-block hull brings the cube look back and makes airtightness and collision
  costly. Freedom lives inside, and in the number of shell and bolt-on variants (aim for 3 shell styles × 7 module
  kinds + 20 bolt-ons at launch: about 40 models at 300–900 triangles each).

## D3. Layer 3: the inside

Inside any module the player builds as normal: move or remove inner frame walls (within the shell), place fittings,
choose the room's purpose (sets the accent pair and busy panels), pick the wall family (metal, wood-infill, clean). The
skin rebuilds live. Outer shell cells and the 1-block frame ring are locked, so the hull always fits.

## D4. The editor flow, controller-first

1. Stand at the pad's console → the camera lifts to an **orbit view** of the ship on the pad (right stick orbit,
   triggers zoom, click-stick toggles a top-down plan).
2. A **ghost cell cursor** snaps cell to cell with the left stick/d-pad (bumpers up/down a deck). Valid ports glow
   azure, blocked ones red.
3. **A opens a radial of module kinds** (8 wedges), left/right cycles styles, A places; X rotates 90°; Y removes; B
   backs out. Hardpoints are the same flow with the bolt-on radial. Never a free 3D cursor, never a parts list longer
   than one radial ring.
4. A **checklist strip** along the bottom, ticked live: bridge, engine, reactor, airlock, gear, all connected, exhaust
   clear. A stats card (mass, thrust, hold, power, cost) updates as you go.
5. **Walk mode** at any time (hold Select): drop into the ghost ship on foot to judge the inside before paying.
6. **Commission**: materials are taken, and the ship builds itself plate by plate over about 5 s with weld sparks and a
   rising hum. Make this a small show; it is the builder's arrival moment.

# E. Prioritised build list

Ordered by visual payoff per unit of work. Items 1–5 change every screenshot; do not start 9+ until they are in.

| # | Build | What it changes | Payoff |
|---|---|---|---|
| 1 | **Sky Kit, hero-body first**: faceted lit globes, one body at 30–40°, rings with both shadows, navy gradient, sparse stars | Every window and every planet sky stops being empty | Very high: the single largest step toward all three targets |
| 2 | **The faceted canopy bay** on the scout bridge (5 × 2 facets, sill 0.9, struts with glow bars, dash ledge) and the 40%-of-screen test | The bridge becomes a cockpit; item 1 becomes visible | Very high |
| 3 | **Interior lighting pass**: ambient to 35%, amber lamps, azure/green screen light, crease shade, ceiling squares replaced by a segmented trough | Mood, depth, warm/cool contrast; night differs from day | Very high, mostly tuning |
| 4 | **Skin v2, painted from new ship tiles** (props repainted too): merged 3-wide panels, heavy light ribs, two-band wall, thin dashed paired strips, the deck plan with twin runners, wood-infill family | The "block grid in relief" look goes | High |
| 5 | **Right-sized, dressed scout interior**: room caps, 60% wall-dressing rule, crate stacks, clutter set | Lived-in density; replaces the empty hall | High |
| 6 | **Hero helm console + upright captain's seat and crew seats + animated screens + holo card**; later one distinct console shape per ship system (B8) | The foreground of the cockpit shot | High |
| 7 | **Nebula landmark** (spiral/ring/rift stamp in the cube) and **faceted drifting asteroids** | Sky depth layers 2 and 3; each system memorable | High |
| 8 | **Scout hull v1 by the B2 rules**: three masses, raised plates, lifted mid-grey values, octagonal lit door, stacked pods with bands, fin slabs, low gear, wide ramp; silhouette test | The landed-ship target | High (needs landing or a spacewalk to be seen, hence after the inside) |
| 9 | **Ship sound set**: room tone, throttle pitch, vacuum low-pass, door/switch sounds, arrival sting | Presence; makes everything above feel real | High for small effort |
| 10 | **Flight and jetpack feel**: flames, puffs and dust ring on the jetpack and suit thrusters, space dust, camera lead/lag/roll, FOV, nozzle flames, cockpit-as-HUD with body markers | Speed and control read; flying is fun on a controller | Medium-high |
| 11 | **Arrival moments**: jump exit framing, cloud punch-through, landing sequence with spotlights, dust, thump, ramp light spill | The memories; the third target happens in play | Medium-high |
| 12 | **Bunk alcove rebuild, wall lantern, tool rack, crate variants, monitor cluster** (thickness rule applied to all six existing props) | Fittings match the targets' chunk and warmth | Medium |
| 13 | **Life cues**: portal windows framed on the far sky, waystone globes, night-side lights, far traffic dots, station beacon, planet-shadow dimming, ground-sky tint of bodies | "Someone else is out here" | Medium, cheap |
| 14 | **Suit helmet with a clear visor and face, chest lights; multitool with shape-changing mode heads** (B8) | What you and your friends look at most on foot | Medium-high |
| 15 | **Refit pad (D1)**, then the **module builder (D2–D4)**, the other four hulls and the station as shells from the same part set | Ownership, then long-term depth | High, but large; last |

Acceptance for the first milestone (items 1–6): retake the cockpit and bridge target shots from the same angles in our
build and put them side by side. Judge five things only: window share of the screen, a big body in it, warm and cool light
both present, every surface painted (no flat polygons), and no bare wall longer than 3 blocks.
