# Suits, air and packs: what the reference games do, and what DokuQuest should do

Research notes for space stage 3 (suits as a second gear layer). They check part **b** of `SPACE_IDEAS_2.md` against
how the reference games actually work, with their real numbers, and say what to change. Mechanics and numbers only:
no code, data or art was copied.

Reference games are named by letter only:

| Letter | What kind of game | What it gave these notes |
|---|---|---|
| A | side-on 2D space sandbox with a crew ship | breath, airless and zero-gravity places, hazard effects, zero-g flight, world-edge push-back |
| B | 3D planet-hopping game with a backpack | air tethers and posts, jetpack thrust and fuel, low-air warnings |
| C | voxel space game | suit, battery, jetpack and module tiers, jetpack sounds |
| D | side-on dig-and-build game | breath numbers, gravity that thins near the top of the world |
| E | voxel adventure game (server rules) | breath stat, how a helmet adds air, damage when it runs out |
| F | calendar survival voxel game | the room flood fill, body warmth drift |
| G | early voxel building alpha | nothing usable here (no ships, air or gravity in the builds studied) |

Units: DokuQuest blocks (1 block ≈ 1 m, the player 1.8 tall, walk 4.3 b/s, gravity 28 b/s², jump 8.6 b/s). Where a
reference uses another scale, it is converted by body height and the original is given too.

---------------------------------------------------------------------------------------------------------------------

## 1. Air (breath and the helmet tank)

### 1.1 What the references do

| | Air | Drain | Refill | When it runs out | Notes |
|---|---|---|---|---|---|
| A | 100 points | 4 a second (**25 s**) | 10 a second (2.5× the drain, full in 10 s) | lose **5% of max health a second** (dead in 20 s from full, whatever your health) | A choking sound repeats every 0.5 + 0.5 × (health fraction) s, so it speeds up as you weaken. Protection is a gear stat: with it, breath never drains. |
| D | 200 points | 1 every 7 ticks (**23 s**); a diving helmet makes it 6× slower (**140 s**) | 3 a tick (full in about 1 s) | 2 HP every 7 ticks (about 17 HP a second) and no regeneration | The sound plays once, at the moment breath hits zero. |
| E | 100 points | 3 every 0.5 s (**17 s**) | 25 every 0.5 s (8× the drain, full in 2 s) | 10 a second in a liquid, 20 a second stuck in a block (health 100: dead in 10 s or 5 s) | A helmet raises the **maximum** by +500 (**100 s**). The refill rate stays the same, so a big tank still refills fast. |
| B | backpack tank, plus items | not recovered (set in the engine's code) | instant at the base, steady on a tether line | short grace, then death | Warnings at **50%** and **25%**. A breathing loop while low. A separate "suffocating" state with its own sound and controller light colour. A world option scales air use, or turns it off. |

Patterns all four share:

- **Refilling is far faster than draining** (2.5× to 180×). Players never wait long to top up.
- **A grace period after empty.** Nobody dies the moment air hits zero. The time to death is 5 to 20 seconds.
- **The time to death is fixed, not tied to armour.** A takes a share of max health, so a strong character dies as fast as a new one. Air damage ignores armour everywhere.
- **Sound before HUD.** A choking loop that speeds up as health falls (A), a breathing loop and two threshold chimes (B).

### 1.2 What DokuQuest has now

`sim/controller.cpp` (the breath block, around lines 373-388): with the eyes under water `air` drains 1 a second (the
breath charm slows it), refills at 6 a second, and at zero `drownT` costs **2 HP a second**, ignoring armour. `AIR_MAX` is
15 s; `Player::maxAir` already exists. The HUD draws ten bubbles (`ui/hud.cpp`, about line 608).

### 1.3 What to do

| Topic | Part b says | Recommend | Why |
|---|---|---|---|
| Helmet tank | Mk1 120 s ... Mk5 1,200 s | **Keep.** Model it like E: the helmet raises the maximum, and breathing draws on the tank first, then the old 15 s breath. | E's "a helmet adds to the maximum" is simple and stacks with the breath charm. |
| Refill speed | sealed room 30 s of air a second | **Full in 4 s whatever the size of the tank** (25% of the maximum a second) | With a flat 30 s/s rate the Mk5 tank takes 40 s. A share of the maximum keeps refills quick for every tier, as all four references do. |
| Breathable world through the filter | refills | full in 20 s; thin air in 40 s | slower than a room, so rooms stay worth building |
| After empty | old 15 s breath, then 2 HP a second | 15 s breath, then **10% of max HP a second**, ignoring armour | The same 2 HP/s at 20 HP, but it stays fair once max HP grows (`Entity::maxHp`). About 25 s from an empty tank to death. |
| Thin air | the tank lasts 4×; no helmet: 60 s | keep | |
| Seal | no sealed suit: the tank leaks at 2× | keep | |
| Warnings | gauge pulses with a synth tone | **50%: one soft chime. 25%: a chime every 4 s and the gauge pulses. Empty: a breathing loop.** With the old breath used up, a choking sound every 0.5 + 0.5 × (HP fraction) s, as in A. | B's two thresholds and A's speeding-up choke are the clearest signals the references have. |
| Controller | | optional: a short rumble at 25% and at empty | SDL can do it; the input code has no rumble yet. |
| World rule | | `airUse` 0 / 0.5 / 1 / 2 (0 = air never runs out) | B's world option. It helps younger players and testing. |

**State machine** (one per player, server side, 4 Hz to the client):

```
BREATHING    place has air (room, breathable world, air line) -> tank refills; visor up after 0.5 s steady
SUIT_AIR     place has no air, tank > 0 -> tank drains (×0.25 thin, ×2 unsealed suit); visor down at once
HELD_BREATH  tank empty -> the old breath (AIR_MAX 15 s, breath charm counts)
CHOKING      breath empty -> 10% max HP a second, ignoring armour; choke sound speeds up
```

- **Visor hysteresis:** close at once when the air goes bad, but open only after the place has had air for 0.5 s. That
  stops it flickering at a doorway. A keeps a hazard effect on for its 1 to 3 s duration and refreshes it while you stay,
  which gives the same smoothing for free.
- **Liquid beats everything:** eyes in water or lava stops normal breathing, as now (A does the same: a liquid at the
  mouth means no air, even in a room). The helmet tank works under water too, which makes a free diving helmet. Fine.

Touches: `sim/player.h` (`suitAir`, `suitAirMax`, `visorDown`), `sim/controller.cpp` (the breath block becomes "where can
you breathe" + this state machine), `ui/hud.cpp` (bubbles stay for held breath; the tank gets its own gauge).

---------------------------------------------------------------------------------------------------------------------

## 2. Where is there air? (sealed rooms and air zones)

### 2.1 What the references do

**A: tagged zones, no flood fill.** Every world has an "airless" flag. Every generated structure ("zone") can carry its
own *breathable* and *gravity* values, which override the world's. Each tile remembers which zone placed it. The game can
change a zone's values while it runs, and it sends the change to clients. A ship or station in airless space is
"breathable, gravity 80" inside its zone (a station uses 40: half weight). On a station, everything the player builds
joins the station's zone, so new rooms get air for free. The only per-tile check: a liquid at the mouth, or being inside a
solid block, means no air.
- Good: cheap, predictable, no edge cases.
- Bad: a player can never make an airtight base on an airless world. Breaking a wall lets no air out.

**F: a bounded flood fill (the "room test").** Its numbers:
- It starts at the block and searches breadth-first through cells. It never goes more than **14 cells** from the start on
  any axis (a 29 × 29 × 29 window), and a room may be at most **14 cells** long on any axis.
- **Faces, not blocks.** Each block says, face by face, whether it holds heat in. Slabs and stairs seal only their full
  faces, a closed door seals and an open one does not. A face that holds counts as a wall; any other face lets the search
  through.
- **Exits.** A step that would push the room past 14 on an axis (or out of the window) counts as an exit instead of being
  searched. **A room is enclosed when it has no exits.** Unloaded chunks are noted too.
- It also counts walls by kind (warming or cooling), cells under open sky against covered ones, and keeps a bitset of
  the cells in the room.
- **Small rooms:** up to 7 × 7 × 7, or up to 150 cells inside 9 × 7 × 7, count as cellars.
- **Cache:** rooms are stored by chunk. When a chunk changes, every room whose box touches that chunk is thrown away and
  found again when next asked for.

### 2.2 What to do in DokuQuest

Use **one rule everywhere**, F's flood fill. Make the ship obey the same rule instead of tagging it as A does.

| Setting | Recommend | Part b / first report |
|---|---|---|
| Size limit | **4,096 air cells**, at most **40 blocks** on any axis | first report: 2,000 cells. The ship (15 × 9 × 31, two decks) has more air than that once its bulkhead doors stand open, so 2,000 would call the open ship "unsealed". |
| What seals | A face seals when the block's collision shape covers the whole face (`world/shapes`): full blocks, glass, closed doors and trapdoors, the flat side of a slab, the full sides of stairs. Open doors, fences, panes edge-on, signs, leaves and liquids do not seal. | not specified |
| Exits | A face that opens onto an unsealed cell past the limit, open space or an unloaded chunk counts as a leak. **Sealed = no leaks.** | |
| Pressurised | Sealed, and its air makers' cover ≥ the room's volume. A breathleaf covers 40 cells, the air station 2,000, the ship's life support 4,096. | as part b, with numbers for the station and the ship |
| Cache | Rooms by section (16³). Recompute on `WorldSystem::onBlockChanged` when the change is inside a known room's box + 1. Recompute lazily: only for a player in an airless place who stands in an unknown cell, at most one flood fill per player per tick. | as the first report |
| Cost | 4,096 cells × 6 faces is about 25,000 lookups, well under a millisecond, so it runs on the main thread (workers never touch `World` maps). | |
| Breach | A room that loses its seal empties over 1 to 3 s (by volume: 1 s per 1,000 cells, at most 3). Players and loose items are pulled toward the leak at up to 6 b/s, frost puffs out, the synth roars, then silence. | as part b |
| HUD hint | Facing the life support in an unsealed room: "Leak: 2 faces" and a frost puff at each leaking face for 2 s | new. F's debug view colours rooms by exits; this makes that a gameplay hint. |

**The ship uses the same rule.** Its life support is a real block (an air station that covers 4,096 cells once repaired).
The rear third's breach is a real hole in the hull, so the flood fill finds the leak by itself. Repair 3 (hull patch and
life support) places hull plates in the holes. No zone code and no special cases. If players later knock a window out of
their own ship, it vents like any other room.

Touches: a new `sim/rooms.{h,cpp}` (the flood fill and cache, behind a `WorldSystem`), `sim/worldsys.h`
(`onBlockChanged`), `gen/ship_designs.cpp` (place the life support block and the breach holes),
`data/space/repairs.json` (repair 3 fills the holes).

---------------------------------------------------------------------------------------------------------------------

## 3. Hazards: cold, heat, radiation, pressure, poison air

### 3.1 What the references do

**A** gives every hazard as an effect from the place (biome or world), refreshed while you stay. A back item blocks
each one completely. Four back items form a ladder, each blocking one more: air → radiation → cold → heat.

| Hazard in A | Unprotected effect |
|---|---|
| Cold | Every 1/3 s it takes 2.5 energy (7.5 a second: an empty bar in about 13 s), and energy stops regenerating. With no energy left, it takes 5 health every 1/3 s (15% of max a second). Walking speed and jump drop to 60%. The body takes a blue tint and snow particles. |
| Heat | 5 health every 0.5 s (10% of max a second), **only while standing on the ground**. Flames at the feet. |
| Radiation | Health is **capped at 15%** of max while you stay. It never kills you directly, but any hit then does. Green tint and glow. |
| Airless | Only a one-time warning from the ship's voice (5 s after arriving). Breath (1.1) does the rest. |

Each hazard triggers the ship's voice **once**, on the first exposure.

**F** keeps a body temperature (37 °C normal, limits 31 to 45). It drifts toward the outside temperature + clothing +
a sprint bonus − wetness, at most ±6 °C per in-game hour. An enclosed room adds +1, and a heat source nearby adds more.
Damage begins only after the body has been more than 4 °C below normal for 3 in-game hours: 0.2 HP every 10 s. A frost
effect fades in below 35 °C and is full at 31 °C. It is slow by design: it is about the seasons, not seconds.

**C** has planet temperatures (each world sets a base temperature, a drop toward the poles of up to −80 °C, a rise at the
equator of up to +20 °C and a drop with height of −10 °C). It uses them for the look of the world, not for damage. Its suits
have no warmth stat at all.

No reference has **pressure** as a hazard. B's **poison** comes from plants: gas bags that burst into a cloud when you go
near. No reference has whole-planet poison air.

### 3.2 What to do

Part b's **exposure meter** sits between A (deadly within seconds, all or nothing) and F (hours). That is the right
place for short trips off-world. Keep it, with these changes:

| Topic | Part b | Recommend |
|---|---|---|
| Exposure rise | (degrees outside the range) ÷ 10 a second, 0 to 100 | keep |
| At 100 | 1 HP every 2 s | **5% of max HP a second** (1 HP a second at 20 HP), so a red planet is about 30 to 40 s from first step to danger, as b.11 wants. 1 HP every 2 s gave 40 s more on top of that. |
| Cold slow | −20% | −20% at 50 exposure, and no sprint at 100 (A's −40% walk and jump feels like a trap) |
| Heat | the same meter | the same meter, plus A's idea: **hot ground** on sun-side worlds hurts only through your boots (1 HP every 2 s while standing on it). A jetpack hover or a mat of blocks is the answer, which makes packs useful there. |
| Radiation | dose; every 30 takes a heart off the maximum, at most 5 hearts | keep (like A: it narrows your margin and never kills directly). Add: never below 3 hearts. |
| Pressure | 0-3, 1 HP a second above your rating | **leave it out of the first version.** No reference has it and it only matters in deep ocean trenches. Add it with the ocean worlds. |
| Poison air | spore filter makes it count as thin air | **start with local clouds** (B): vents and fungus that puff a green cloud of 6 to 10 blocks for 8 to 20 s. Planet-wide poison air comes later. |
| Energy first | heater, cooler and shield draw energy, then the hazard reaches health | keep. Also stop energy from regenerating while a hazard is drawing on it (A does this; it stops "stand still and wait it out"). |
| Linger | | each hazard stays on for 2 s after you leave the place (A's refreshed effects), so short gaps don't flicker the gauges |
| First warning | synth tone | the ship's voice speaks **once per hazard per trip**, 3 s after it starts ("Exterior temperature minus 140. Your suit holds to minus 30."). This is A's one-time warning. |
| Look | colour shift | a blue tint and breath frost on the body for cold, a heat shimmer for heat, a faint green edge-glow for radiation: all on the body, so they show in third person and in mirrors (the immersive rule). In first person, only the real visor glass frosts or fogs. |

Exposure counts only off the home world unless `harshHome` is set (as part b). F's slow drift could be that rule's
home-world version later; it is not needed for space.

Touches: `sim/controller.cpp` (hot blocks and acid are already there; add exposure, dose and the hot-ground check),
`sim/heat.h` (`AIR_TEMP`; a new `placeTemp(realm, pos)` from the planet card, depth, shade and time of day),
`sim/weather.*`.

---------------------------------------------------------------------------------------------------------------------

## 4. Gravity per place

### 4.1 What the references do

- **A:** gravity is a number per world (normal 80, moons 20, which is a quarter; asteroid fields and open space 0). Zones
  override it: ships 80, stations **40**. A station's console has a slider. **Fall damage scales with gravity:** damage ×
  (1 + (gravity − 80) / 30), so on a moon falls hurt far less, beyond the drop in speed.
- **D:** gravity thins as you climb into the top of the world, in a straight line down to **25%** at the very top. There is
  no switch: you just feel lighter.
- **A, space edges:** in open space a band 15 tiles deep at the top and bottom of the world pushes you back toward the
  middle (toward 40 b/s with a strong force). It is a soft wall.

### 4.2 What to do

| Place | Gravity × 28 b/s² |
|---|---|
| Home world, ship inside its hull (gravity plates) | 1.0 |
| Stations | 0.5 |
| Moons | 0.25 (A's and D's quarter, and the first report's 0.3 is close) |
| Planets | from the planet card, 0.3 to 1.6 |
| Open space round the ship, asteroid fields | 0 |

- `GRAVITY` becomes `GRAVITY × gravityAt(realm, pos)`. The ship realm answers 1.0 inside the hull's box (`ShipLayout::lo/hi`)
  while the plates have power, and 0 outside it.
- Fall damage moves to impact speed (as the first report says), which makes A's gravity scaling automatic.
- **Lost in space:** keep the ship's catch beam, but start it later, now that EVA exists. Beyond 40 blocks from the
  hull's box, a soft push of 2 b/s² draws you back toward it (at most 3 b/s), as A's edge bands do. Beyond 64 blocks, or after
  60 s adrift, the beam catches you as today. Today's catch at 24 blocks below the deck (`sim/ship.cpp` tick) goes.

Touches: `sim/player.h` (`GRAVITY`), `sim/player.cpp` (the three `vel.y -= GRAVITY * dt`), creatures, items, falling
blocks and particles, `sim/ship.cpp` (the catch).

---------------------------------------------------------------------------------------------------------------------

## 5. Zero-gravity movement and EVA

### 5.1 What the references do

- **A, on foot:** in zero gravity the player switches to a "fly" set of movement values: a target speed of only **1.5
  tiles a second** (the body is 3.7 tiles tall, so 0.4 body heights a second; in DokuQuest that is about **0.7 b/s**), a weak steering force
  (0.75), **no air friction** (you drift until you hit something), and walls **bounce you back at 30%** of your speed.
  It feels floaty and slow. Players get round with dashes and vehicles.
- **A, the space vehicle:** no gravity, no friction, bounce 0.1. Each direction held **pushes the speed on that axis
  toward a set top speed** (per axis, so diagonals are a little faster). **Jump means "brake":** with jump held the
  speed is pushed toward zero with the same force. Thrust and braking both use energy.
- **D, E, F, G:** no zero gravity.
- **Mag boots:** no reference has them. They are new ground.

### 5.2 What to do

Zero gravity is a third movement mode beside walking and swimming in `Player::step` (`sim/player.cpp`). DokuQuest's
swimming already moves you **along where you look** (`lookVector`): reuse that feel, so stick-forward goes where the
camera points, pitch included. "Up" stays the realm's up (no roll), which keeps the camera and the controls as they are.

| Thing | Recommend |
|---|---|
| Drift | No friction. You keep your speed until you hit something. Bounce off walls at 30% (A). Hitting something faster than 8 b/s hurts like a fall at that speed. |
| Suit puffs (any suit, no fuel) | Steering toward 1.2 b/s at 0.6 b/s². Slow like A (a little faster than its 0.7), but you can always reach a wall. Without a suit there are no puffs. |
| Push-off | Jump while touching a block: 4 b/s along your look. The quickest free way to move. |
| Grab | Hold sneak while touching a block: you slow to a stop within 0.2 s and hang there, as on a ladder (the ladder code is the model). Releasing lets you drift. |
| Thruster pack | Stick = along the look, jump = up, sneak = down. **4 b/s²** toward a top speed of **8 b/s** (part b: 10, which crosses the 31-block ship in 3 s); sprint doubles the thrust and the top speed for double burn. |
| Braking | Let go and the pack brakes you at **6 b/s²** (faster than it speeds you up, so stops feel sure). Braking uses half burn. A "drift" toggle on the suit wheel turns it off for experts. This is A's vehicle brake, done for you. |
| Inside the ship with the plates off | the same rules: float, grab, push off |

**Mag boots** (new design):
- In zero gravity, boots with mag-lock standing on a **metal face** pull you down onto it. Metal means hull plate, grating,
  iron and steel blocks and the ship's floor blocks. The pull starts within 0.5 blocks of the floor, at normal gravity (28
  b/s²), so walking, steps and slabs work as at home.
- Walk at 60% speed (2.6 b/s), no sprint. A heavy clank on each step (the synth).
- **Jump lets go:** a 4 b/s push-off along your look. Walk off the edge of the metal and you drift on at your walking speed.
- First version: floors only (faces pointing up in the realm). Walls and ceilings would need the camera to roll; leave
  them for later, if ever.
- No energy cost. The boots are the cheap, safe way to work on the hull; the thruster pack is the fast one.

**First EVA.** The ship's first EVA job (the hull patch) should be possible in a Mk1 suit and Mk1 boots alone: hull walking
plus a tether to the airlock (6.2). The thruster pack comes after.

Touches: `sim/player.cpp` (the movement step: a new zero-g branch beside swimming and the ladder; `flying` stays for
creative), `sim/physics.cpp` (bounce, impact speed), `sim/player.h` (`magLock`, `grabbing`).

---------------------------------------------------------------------------------------------------------------------

## 6. Refills: rooms, air lines, canisters

### 6.1 What the references do

- **B, tethers:** a cheap post. Posts **link to each other up to 25 m apart**, and the player **attaches within 20 m** of
  a post. (B's body is 3 m tall in its own units, so those are about 8 and 7 body heights: in DokuQuest about **15** and
  **12 blocks**.) A chain of posts carries air from any air source on the network: the base, a shelter, a vehicle. A
  visible cable runs from the nearest post to you. Breaking a post cuts the line beyond it. Vehicles carry air while
  tethered. Some shelters give air only to whoever is inside them.
- **B, tank items:** a small extra tank adds capacity (2 units). A bundle of filters carries 4 units, which reads as 4
  carried refills.
- **A, C:** no air items. A's protection is a gear stat. C has an underwater timer (60 s by default) and no space air at all.

### 6.2 What to do

| Refill | Part b | Recommend |
|---|---|---|
| Sealed, pressurised room (and the ship) | 30 s of air a second | full in **4 s** (1.3) |
| Air line | posts every 12 blocks; within 3 blocks your tank refills slowly | **Posts link up to 16 blocks apart; you are on the line within 8 blocks of any linked post.** On the line the tank does not drain and refills at **10 s of air a second.** A thin cord is drawn from the nearest post to your belt. Breaking a post cuts the line beyond it; the cord snaps with a twang. |
| Air canister | 60 s each, used with the visor down | keep, but drunk over **1 s** (an animation and a hiss), and only when the tank is below full. Also a 1 s gap between canisters. On the suit wheel and, with a keyboard, on its own key. |
| Breathable world | refill through a filter | full in 20 s (thin air 40 s) |
| Air plants | each keeps 40 cells fresh | keep (2.2) |
| Airlock | cycles in 4 s | keep. While it cycles, its two doors count as sealed. Once the outer door opens, the airlock is just an unsealed room. |

Why the bigger tether numbers: at 3 blocks you have to hug the line, and the whole appeal of B's tethers is the freedom
to wander a short way and come back. A line post should be cheap (copper and string).

Touches: a new post block and a small `sim/air_lines.cpp` (linking the posts, like `sim/leads.*` or `sim/strung.*`),
`render/` for the cord (the strung rope renderer can draw it).

---------------------------------------------------------------------------------------------------------------------

## 7. Packs in the cape slot

### 7.1 What the references do

**B, jetpack** (in its own units, 1 g taken as about 980):

| | Lift, one pack worn | Lift when several are worn (each) | Forward thrust | Speed cap | Fuel |
|---|---|---|---|---|---|
| Fuel-canister pack | **1.12 g** | 0.84 g | 1.5 × lift, but forward acceleration capped at 85% | | 0.0075 of a canister a second (about **130 s** a canister, if the rate is per second) |
| Single-use pack | **1.68 g** | 1.26 g | 1.75 × lift, capped at 60% | ×1.9 | its own tank, about **57 s**, used in portions of about 1.2 s |

- It starts **about 0.4 s into a held jump**, so an ordinary jump never fires it.
- The nozzles swing toward where you steer (180° a second), so the flame shows your direction.
- A low-fuel light blinks (every 0.5 s) below **5 to 6%** of fuel.

**C, jetpack and battery**, by tier:

| Tier | Jetpack burst stat | Lift bonus | Energy a second | Battery (separate slot) |
|---|---|---|---|---|
| 1 | 1.0 | 0 | 11 | 300 |
| 2 | 1.5 | +0.10 | 23 | 600 |
| 4 | 2.0 | +0.25 | 30 | 2,400 |
| 7 | 3.5 | +0.5 | 37 | 4,800 |

- The jetpack runs on the **shared suit battery**: Mk1 pack + Mk1 battery is about 27 s of burn, top tiers about 130 s.
- A separate burst stat (modules add +0.25 to +1) seems to limit one burn, with an "overheated" sound when it runs out.
  Two limits on one pack (burst and energy) are hard to read.
- Sounds: start, loop, loop ending (fuel low), stop, overheated, and a dry click when starting with no energy.

### 7.2 What to do

Part b's table is close. These changes keep it readable on a controller:

| Thing | Recommend |
|---|---|
| Starting the pack | **Press jump again in the air.** This is the elytra's gesture already ("jump while falling and they spread"); packs and wings share the cape slot, so one gesture means "use what's on my back". Holding jump for 0.35 s after take-off does it too (B's way), for players who hold the button. |
| Jetpack lift | Mk1 **1.6 g** (45 b/s²: against 28 down that is a net +17 b/s² up, so 6 b/s in under 0.4 s), Mk2 1.8 g, Mk3 2.0 g. Climb caps at 6 / 7 / 8 b/s. Inside B's range of 1.1 to 1.7 g. |
| Hover | Wheel toggle "hover": with jump released in the air, thrust matches gravity exactly (not part b's "half burn", which sinks). Hovering uses 0.6× burn. |
| Steering in the air | 8 b/s² toward sprint speed (5.7 b/s) while burning (normal air control is 3 b/s²) |
| Burn | Mk1/2/3: 20 / 40 / 70 s (keep). Low fuel: a blinking gauge and a sputter sound below **6%**. Empty: a dry click on start (C). |
| Fuel | **Keep pack fuel separate from suit energy** (part b's pack canisters). C's shared pool means a cold planet can drain your way home. Separate fuel keeps the pack safe. |
| Fall damage | Burning resets the fall start (`hasFallStart`), so only the drop after the burn ends counts. |
| Thruster pack | gravity: lift 0.8 g (part b); zero gravity: section 5.2 |
| Combo pack (Mk3+) | one tank; jetpack in gravity, thruster in zero g, switched by `gravityAt` |
| Glider wings | unchanged; in zero g or without air, "no lift" (part b) |
| Sounds | start, a loop whose pitch rises with thrust, a low-fuel sputter, stop, a dry click when empty (C's set, made by the synth) |

Touches: `sim/elytra.{h,cpp}` (generalise `elytraJump` into a cape-slot "back item jump" that hands off to the wings or
the pack; `contentHooks().capeSlot` is already the way to find what is worn), a new `sim/packs.{h,cpp}`, and
`data/space/packs.json` as in part b.

---------------------------------------------------------------------------------------------------------------------

## 8. Tiers, modules and upgrades

### 8.1 What the references do

**C, suits by tier** (7 tiers, plus side lines):

| Tier | Shield | Shield wait / refill | Energy | Lamp reach / cone | Armour | Sprint |
|---|---|---|---|---|---|---|
| 1 | 20 | 10 s / 10 s | 0 | 20 m / 65° | 20% | +10% |
| 3 | 40 | 8 s / 20 s | 300 | 26 m / 75° | 30% | +20% |
| 5 | 70 | 7 s / 25 s | 600 | 35 m / 85° | 40% | +30% |
| 7 | 100 | 7 s / 25 s | 900 | 35 m / 85° | 50% | +40% |

- Every stat climbs in **even small steps**. The base piece carries most of the power.
- **Modules** come in 4 or 5 tiers, each a small add-on: lamp reach +15 / +20 / +25 / +30, cone +2.5 to +10°, shield +2
  to +5, jetpack burst +0.25 to +1, jetpack lift +5 to +20%, armour +1%. They are bought, found or made.
- Backpacks: 5 × 2 cargo at tier 1 up to 5 × 10 at the top, plus a little energy.

**A, the back-item ladder:** each step adds one immunity and keeps the rest; there are no meters. Once you have the top
item, hazards stop mattering entirely.

### 8.2 What to do

- **Keep part b's Mk 1-5 with ranges, not immunities.** A's on/off ladder ends the tension once you are geared; ranges
  let every new planet push back a little.
- **Module sizes:** Mk1 / Mk2 / Mk3 = 1× / 1.5× / 2× of the Mk1 effect in b.6. So a Mk3 heater gives +80 °C and a Mk3 air
  reserve +100%. Like C, one module should never be worth more than a whole Mk step of the suit.
- **The shield emitter:** C's wait-then-refill shape. Absorbs 4 at Mk1 (6, 8), comes back 10 s after the last hit
  (8 s, 7 s), and refills over 5 s while drawing energy.
- **Lamp:** b.4's level-12 cone is fine. C's tiers widen the cone as well as lengthen it; do the same with the lamp booster
  (+5° and +3 blocks a Mk).
- Upgrades one Mk at a time at the suit workshop, keeping the modules (part b): keep.

---------------------------------------------------------------------------------------------------------------------

## 9. Showing it to the player

| Signal | Reference | DokuQuest |
|---|---|---|
| Gauges only when they matter | A shows the breath bar only while it drains | part b's arc of gauges: keep. Air also shows **seconds left** in numbers under 30 s. |
| Threshold chimes | B: 50% and 25% | air at 50% and 25%; fuel below 6%; exposure at 50 and 100 |
| A loop while in danger | A: a choke that speeds up; B: breathing | breathing when the tank is empty; choking once the held breath is gone |
| One spoken line per hazard | A: the ship's voice, once | the ship's voice, once per hazard per trip |
| Body colour | A: cold tints the body blue, radiation green | on the body and the visor glass only (the immersive rule) |
| Controller light | B: the light bar turns a colour for "on a tether" and for "suffocating" | optional later: rumble at 25% air and at empty; a light colour if the pad has one |
| Pack sounds | C: start, loop, low, stop, empty click | as 7.2 |

The planet card's green / amber / red per hazard (b.10, b.11) has no counterpart in the references and is a good addition:
A's ladder made players guess what they needed.

---------------------------------------------------------------------------------------------------------------------

## 10. Network and saves

- New player state: `suitAir`, `exposure`, `dose`, `suitEnergy`, `packFuel`, `visorDown`, `magLock`, `hazardSeen` (the
  hazards already announced on this trip). Five gauges, a byte each, at 4 Hz to the owner. Others see only `visorDown`, the
  pack's flame and the body tints.
- Saves: the suit pieces are already in the player record (`suit`, three slots: `sim/player.cpp`, `sim/inv_ops.cpp`
  `Grp::Suit`). `player.h` points at a `sim/suit.h` that does not exist yet; it is the place for the gauge state and the
  Mk tables loaded from `data/space/suits.json`.
- Rooms are not saved; they are found again on load.

---------------------------------------------------------------------------------------------------------------------

## 11. Summary of changes to part b

1. Refills fill a **share of the tank** (full in 4 s in a room), not a flat amount, so big tanks stay quick.
2. Out of air: **10% of max HP a second** after the held breath, not a flat 2 HP.
3. Exposure at 100: **5% of max HP a second**, not 1 HP every 2 s. Heat also hurts **through your boots on hot ground**.
4. **Leave pressure out** of the first version. Poison air starts as **local clouds**.
5. Sealed rooms: **4,096 cells / 40 a side**, faces seal by their shape, and the ship obeys the same rule (a real life
   support block and real holes in the hull), not zones.
6. Air lines: posts **16 apart**, on the line **within 8 blocks**, refill 10 s a second, a drawn cord.
7. Packs start with **a second jump in the air**, the elytra's gesture. Hover matches gravity exactly. Pack fuel stays
   separate from suit energy.
8. Thruster pack top speed **8 b/s** (12 with sprint), brakes at 6 b/s² by itself; a drift toggle on the wheel.
9. Zero g without a pack: drift, **push off at 4 b/s**, **grab with sneak**, slow suit puffs (1.2 b/s). Mag boots stick
   you to metal floors at 60% walking speed; jump lets go.
10. Gravity per place, including stations at 0.5 and moons at 0.25. The space catch beam moves out to 40 / 64 blocks.

## 12. What to avoid (lessons from the references)

- **All-or-nothing protection** (A): once you have the gear, hazards stop mattering.
- **Capping health as a hazard** (A's radiation): it feels arbitrary and gives no warning. A dose that shrinks your hearts
  says the same thing more clearly.
- **Two limits on one pack** (C's burst plus energy): players can't tell which one stopped them.
- **Very slow drift with weak steering and nothing else** (A on foot): always give a free way to move (push-off and grab).
- **Body warmth measured in game hours** (F): fine for seasons, far too slow for a 5-minute moon trip.
- **Several jetpacks stacking** (B): it needs a table of reduced values. One cape slot avoids it.
- **Breath that refills slowly:** none of the references do it, and DokuQuest shouldn't.
