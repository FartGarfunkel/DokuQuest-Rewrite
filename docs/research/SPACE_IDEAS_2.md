# Space for DokuQuest, second pass: the stranded crew

Asked for on 2026-11-30 (docs/PLAN_TOWNS_DUNGEONS_SPACE.md, "The owner's picture of the space expansion"). This report
revises docs/research/SPACE_IDEAS.md for that picture: a broken ship in orbit at the start, beaming down, a long stay on
the home world while you repair it, then free flight with no loading screens, suits as a second gear layer, fuel mined
deep in the planets, stations, ships you build and walk around in, and computers you can program.

**What still stands from the first report** (read it there, it is not repeated here):
- Part 1, how DokuQuest is built. All of it is still right.
- 3.a taking the Skylands out (layout 3, the legacy flag, the migration with a backup).
- 3.b the hollow crystal for the Pocket Key.
- 3.c the home system's real sky: the celestial module, seasons from the tilt, the Moon, eclipses, falling stars, star
  iron from meteorites.
- 3.d.2 bodies as realms: the body record, one generator per kind, wrapping worlds, real time zones, the Moon in numbers.
- From 3.d.3: the sealed-room test, solar power that falls off with distance, gravity per body.
- 3.e the galaxy on demand, ids and names, warp tiers, danger rings, the Builders' engines.

**What this report replaces:**

| First report | Replaced by |
|---|---|
| 3.d.1 the Pod Rocket from a launch pad | The crew ship that starts in orbit (a), beaming (a), and the repaired ship flying down and up on its own (d) |
| 3.d.3 the suit as a four-piece armour set | A second gear layer over clothing and armour (b) |
| 3.d.4 orbit as a realm you are moved into, with a menu map | Seamless flight, orbit bubbles and cruise (d) |
| 3.d.5 block-built ships as an optional extra | Ships at the heart of the game: you live in one from the first minute (a, f) |
| 3.f the ship computer | A new machine of our own, an editor for keyboard and controller, discs (g) |
| 3.g and part 4, the stages | Part h |

**How each topic is laid out:** what the reference games do (the mechanism, in our own words), what fits DokuQuest, a
concrete proposal with numbers we invent, the data it needs, the code it builds on, and the risks.

**Sizes:** *small* (a session or two), *medium* (several sessions), *large* (a branch of its own). Part h adds a rough
count of sessions.

**House rules that shape every section:** no hunger (air, warmth, radiation and pressure are the off-world needs; food
only heals). No phantoms, and nothing that preys on sleepers. Creatures are low-poly; tools, weapons, armour and suits are
procedural low-poly models. Sounds come from the synth. Every screen and panel works on a controller. First person is the
real body seen from its own eyes, with no first-person-only tricks. No loading screens anywhere. No other game is named.

---------------------------------------------------------------------------------------------------------------------

## Contents

0. The shape of it
a. The start: the broken ship, the beam and the repairs
b. Suits: the second gear layer
c. Fuel and resources
d. Free flight
e. Space stations
f. Ships you build
g. Ship computers
h. The order to build it in

---------------------------------------------------------------------------------------------------------------------

# 0. The shape of it

## 0.1 The player's road

1. You wake aboard a broken crew ship in a still orbit over the home world. You restore power by hand.
2. You beam down. The home world plays as it does today: villages, the Underworld, the Ember Depths, the End. The ship's
   repair list gives all of it a direction. Pieces of the ship lie scattered over the land.
3. You beam up to store things, craft at the fabricator, sleep in your bunk and fit each repaired part by hand.
4. You mine deep for fuel. You fix the engines and the navigation core. You fly the ship down to the home world, land it
   anywhere, and climb back to orbit, with no loading screen.
5. You cruise to the Moon and the home waystation. You suit up and dig deep for frost fuel and moonsilver.
6. You build bigger ships and visit the rest of the home system. Each world asks for a better suit and gives the metal
   for it.
7. You fit the jump coil and leave for other systems: more stations, factions, and danger that rises with distance.
8. All the way through, the ship is a home you walk around in. You run it with panels, levers and screens. Computers are
   there for those who like them.

## 0.2 Three technical decisions that carry everything

1. **A ship is a realm of its own, drawn in the world around it with a moving transform.** Players inside are in the
   ship's realm. The hull's doorway works like one of our portals whose far side moves. So everything that works in a
   world works aboard: chests, beds, redstone, machines, crops, hoppers, signs.
2. **Space is bubbles, not a grid.** A system's space realm keeps voxels only in small local frames: round each orbit,
   station, belt and wreck. Between bubbles the ship cruises along a path kept in double precision, with nothing to
   collide with. This keeps float precision safe and keeps saves small.
3. **Planets stay realms,** as in the first report: one 256-tall band each, and the home world keeps its column. The top
   of a planet's band meets the space bubble above it through a short crossing masked by the climb out of the air or the
   fire of entry.

## 0.3 What the reference games add to the first report

The first report read the folders for space in general. This pass read them again for the owner's picture. The new
mechanisms, each used in the topics below:

- **A starting ship with levels.** One side-on space sandbox starts you in a small ship stuck in orbit. The ship has a
  level. Each level swaps broken fittings for working ones, grows the hull, raises the crew it can hold and unlocks one
  capability: beaming down, travel inside the system, then travel between systems.
- **The first big repair needs a rare ore from deep in the world below.** The same game sends you to the core layer of
  the planet you orbit for fragments to wake an old gate. A later repair needs a station's mechanic. Fuel is a liquid in
  pools under airless worlds.
- **Hazard protection as a ladder.** Each protective item worn on the back includes all the protections of the one
  before: air, then radiation, then cold, then heat. Hazards drain the energy bar first and health after.
- **Suits made of many small slots.** A voxel space game gives the suit a battery, a jetpack that draws on that battery,
  a backpack, a scanner, a drone and several sockets for small modules that each add a number.
- **A long chain of tiny tasks as the tutorial.** The same game teaches by steps: open the bag, reach a ruin, get a mining
  tool, place a bench, smelt, scan, find a village, use a trade terminal, open a portal.
- **Planet mode and space mode** with a short camera move to cover the switch, three flying speeds (low over land, in
  space, cruising), landing beacons, a teleporter aboard the ship, and a ship editor that reshapes a voxel hull.
- **Stations with one trade each,** placed by chance per system. Objects that come and go on a timer: pirates,
  merchants, research ships, oddities.
- **Ore lists per planet kind and per depth.** Each kind carries six to eight resources. One rare signature ore per
  danger tier.
- **Creatures generated from body plans,** palettes per planet kind and a few attack kinds. Each named creature also
  comes in three tougher variants for harder worlds.
- **A tiny computer in every ship,** from what is publicly known of an unreleased programmable-ship game (see g).

---------------------------------------------------------------------------------------------------------------------

# a. The start: the broken ship, the beam and the repairs

## a.1 What the reference games do

- **The stranded ship.** In the side-on space sandbox you begin in a small ship in orbit over a starter planet. Its drive
  is dead and it has no fuel. The ship's level starts at zero. Broken fittings (a fuel hatch, a door, a locker, a
  teleporter) are visibly broken objects, swapped for working ones as the level rises. Each level also grows the hull
  from a template and lets more crew come aboard.
- **The repair chain.** Level one comes from waking the ship's onboard mind. Beaming down is already possible. The next
  capability needs ore fragments mined from the deepest layer of the planet below, fed into an old gate. Travel inside the
  system follows. The drive between stars is fixed by a mechanic at a station, and then fuel is needed: a liquid found in
  pools under airless worlds.
- **The teleporter.** You beam to the surface of whatever you orbit. Some places let you appear anywhere. You keep
  bookmarks, and party members show as places to go.
- **A crash-landing start** in the voxel space game, taught by a long chain of very small tasks.
- **Landing beacons** you place, and quick-travel points to return to a base.

## a.2 What fits DokuQuest

- DokuQuest already has a full home progression: tools to tier 6, the Underworld, the Ember Depths, the End, villages,
  dragons, bosses and magic. The ship must not replace any of that. It **frames** it: the repairs pace the home
  progression and give it a goal.
- The game is immersive and hands-on. Repairs are fitted by hand at the broken spot. Panels are worked with the hands.
- Town life is a big part of the game, so the first beam lands near a village.
- The game already has a "What next" page (sim/guidance.h) and found places (sim/places.h). The repair list plugs into
  both.

## a.3 The ship: the *Wayfarer*

(Working name. The owner may rename it.)

**Already in this branch (seen 2026-12-01).** Space stage 1, the real home sky, is built (`sim/celestial.*`,
`data/space/home_system.json`). The start aboard is under way: `gen/ship_realm.cpp` builds a small one-deck scout ship
(9 wide, 21 long, its deck at band y 128) in a side realm, `REALM_SHIP`, with a glass canopy over the cockpit, the
teleporter pad in the cabin's deck, a bunk, a locker with a few things, a workbench and stove, an engine room with the
drive cold and two lights out. `sim/ship.cpp` (what is broken, and the beam down) is planned there. The block
`teleporter_pad` and the item `ship_beacon` ("beam back up to its teleporter pad") exist in data.

**How this design fits on it.** The scout ship is the right first version. Stages 1 to 3 (part h) need only a few
additions to it: the breaker panel on the engine room's wall, the fabricator in place of the workbench, one cryo pod
beside the bunk, and a small aft compartment behind the engine room that starts vented (the cracked window and frost of
repair 3). The two-deck layout below is the *target*: the shape the crew ship grows into once keels and build zones exist
(f), or the layout of a bigger prefab ship sold at the waystation. `REALM_SHIP` stays the crew ship's realm; ships built
later take realm ids from the space index (d.3).

The target layout: a compact two-deck hull, **15 wide, 9 tall and 31 long**, in a box 16 × 12 × 32 (the Mk1 keel's
build zone, see f). It is stored as a plan in data, built from new space blocks (hull plate, hull glass, grating, bulkhead doors) and ordinary
blocks (beds, chests, lamps, a table).

**Upper deck, front to back:**
- **Bridge:** the helm seat and stick, the throttle lever, the navigation table, two screens (status and repair list), a
  wide window. The home planet fills the lower half of the window.
- **Crew quarters:** four bunks, four lockers, a porthole.
- **Galley:** a table and a stove. Food heals as it does on the ground. There is no hunger.

**Lower deck, front to back:**
- **Teleporter room:** a 3 × 3 pad and its console.
- **Engineering:** the generator, the breaker panel, the fuel hatch with its gauge, the drive coils.
- **Fabricator bay:** the fabricator (the ship's own crafting station for ship parts) and a work table.
- **Cryo bay:** four sleep pods. You wake in one.
- **Cargo hold:** four shelving crates (27 slots each).
- **Life support:** an air plant trough and the air unit.
- **Rear airlock** and the drive housing behind it.

**What is broken at the start:**

| System | State | Seen as |
|---|---|---|
| Power | On emergency cells | Red emergency lights, dead screens, sparks at the breaker panel |
| Lights and fabricator | No power | Dark lamps; the fabricator's face is blank |
| Teleporter | Works on emergency power, short range | The pad glows dimly; the console offers one place: the beam site |
| Rear third of the hull | Breached and airless | A cracked window, frost on the walls, a sealed emergency door |
| Life support | Off | The air plant trough is dry |
| Drive coils | Burnt out | Black scorch, a blown housing, smoke now and then |
| Fuel tank | Holed and empty | The gauge at zero, a dented tank, a leak stain |
| Navigation core | Wiped | The nav table shows static |
| Gravity plates | Working | (A small mercy: nobody wants zero-g on day one) |

**The ship's place.** It sits in a still orbit right over the **beam site**. So the ship's sky matches the beam site's
time of day: when it is noon below, the planet under the window is bright. The planet in the window is a ball painted once
from the far view's colours of the land round the beam site (the first report's "stand-in", 3.d.4). Stars, the sun and
the Moon come from the celestial module, which already exists.

## a.4 The first minutes

Each step is the story's next goal on the "What next" page and one line on the bridge's status screen.

1. **Wake (0:00).** The cryo pod's lid swings up (a hinge from the moving-structures system). Red light, a low alarm made
   by the synth, breath fogging in the cold air. One goal: *Restore power*.
2. **The breaker panel (about 1 minute).** In engineering. Six switches, one marked MAIN. Look at it and press use: on a
   controller the panel takes the d-pad (see f.5), with a mouse you click the switch. The front rooms come up in dim white
   light. The screens wake.
3. **The damage report.** The bridge screen lists the repairs (a.6) with icons and a progress bar. This is the
   progression list, and it stays on that screen for the whole game.
4. **The locker.** Your things: the world's usual starting kit, plus three ship items: the **ship manual** (a book: the
   panels, the repairs, the beam), the **ship's beacon** (beams you back up to the pad; the item already exists in
   data), and the **ship key** (opens the ship's doors; copies can be made for friends).
5. **The teleporter.** Step on the pad, look at the console, press *Beam down*. The pad charges for **4 seconds** while
   the land round the beam site streams in. The beam fires. You arrive standing in a column of light.
6. **On the ground.** It is morning (a new world already starts in the morning). A village is within 300 blocks. Three
   columns of smoke rise from pieces of the ship that came down: the first debris sites (a.7).
7. **Beaming up.** Hold the ship's beacon (use, 4 seconds) under open sky, or stand on a beam pad once you have them.

Nothing after step 2 is forced. A player who knows the game can beam down at once and go their own way.

## a.5 The beam

**The charge is the loading time.** The moment a target is chosen, the host starts streaming chunks round it (a radius
of 4 chunks). The beam fires when they are ready, but never sooner than 4 seconds and never later than 12. Past 4
seconds the console says *Signal weak, holding lock*. While it charges, the pad's light rises and your body starts to
glow and come apart in particles. At the swap there is half a second of bright blue-white. At the far end your body forms
out of particles over one second, in land that is already built. That half second is an effect, not a screen.

**The console's live view.** The teleporter console shows the target spot live, using the portal window renderer
(render/portal_view.cpp). You see where you will land before you go.

**Where you can beam down to:**

| When | Targets |
|---|---|
| From the start | The beam site only |
| After repair 2 (the teleporter focus) | The beam site; any beam pad you built; the last place you beamed up from; a crew member standing under open sky or on a pad; any spot on the map under open sky (30-second cooldown) |
| After the Moon is reached | The same on any body you orbit (the teleporter's range is "what you orbit") |

**Where you can beam up from:** a beam pad, or anywhere under open sky with the ship's beacon. Not in water, not in the
Ember Depths or the End ("too deep: the beam can't reach"), not with a hostile creature within 8 blocks. A **deep relay**
pad (a later craft) lets you beam from underground.

**What can be beamed:**
- you, your bags and what you carry in your arms (the carry system: a block or a small creature);
- after repair 4, the **cargo pad**: the contents of one chest set on it, and tamed animals standing on it (your horse can
  come along);
- never vehicles, never a whole build.

## a.6 The repairs

The ship's level is the number of repairs done, 0 to 8. Each repair needs home materials, often one **salvage part** from a
debris site, and a part made at the fabricator. You fit the part by hand: hold it, look at the broken spot (it sparks)
and press use. The broken block swaps for the working one with a burst of light and a sound.

| # | Repair | Home materials | Salvage part | Unlocks | Target play time |
|---|---|---|---|---|---|
| 0 | Main breaker | none | none | Emergency power: dim light, screens, the beam site | minute 1 |
| 1 | Power couplings | 6 copper ingots, 4 charcoal, 2 clay | coupling housing (site 1) | Full lights; the fabricator; the galley stove; bunks become spawn points | hour 1 |
| 2 | Teleporter focus | 4 iron ingots, 8 redstone dust, 2 glass, 1 ender pearl | focus lens (site 2) | Beam anywhere under open sky; beam pads; beaming to crew mates | hours 2-3 |
| 3 | Hull patch and life support | 8 iron sheets, 4 glass panes, 4 slimeballs, 2 breathleaf seeds | pressure seal (site 3) | The rear rooms sealed and full of air; life support; the Mk1 suit recipe; air canisters | hours 3-5 |
| 4 | Cargo beam | 4 gold ingots, 4 quartz, 1 diamond | cargo coil (site 4) | The cargo pad: chests' contents and tamed animals | hours 5-7 |
| 5 | Drive coils | 8 steel ingots, 4 mithril ingots, 2 cinderite | drive core (site 5, deep) | The thrusters work (flight still needs 6 and 7) | hours 10-14 |
| 6 | Fuel tank and first fuel | 6 steel sheets, 2 obsidian; 10 fuel cells loaded | tank valve (site 6, in the Ember Depths) | The fuel gauge; the ship can burn | hours 12-15 |
| 7 | Navigation core | a compass, a filled map, 4 lapis, 2 diamonds, 1 hollow crystal | none | Flight over the home world, the climb to orbit, cruise in the home system, docking at the waystation | hours 14-16 |
| 8 | Jump coil | 6 moonsilver ingots, 4 sunbrass ingots, 2 shulker shells, 1 ring crystal | a job from the waystation | Jumps to other systems | hours 25-35 |

Notes:
- The target times are for a player who knows the basics. They fit the owner's "we would not leave the starting world for
  a while". The first time off the home world comes around hour 15; other systems around hour 30.
- Repair 7 uses the **hollow crystal**, the Pocket Key's new resource (first report, 3.b): "a space folded in a stone"
  folds the star chart too.
- Repair 8 needs materials from two other bodies of the home system (the Moon and Rust) and one from the End. So you
  cannot leave the system without having seen it.
- **No dead ends.** If a salvage part is lost or destroyed, the fabricator makes a replacement for three times the
  materials.

## a.7 Debris sites

When a world is made, **six debris sites** are placed round the beam site, in rings: two within 600 blocks, two at 1-2 km,
two at 2-4 km. Site 5 lies deep (a ravine floor or an Underworld cavern) and site 6 fell through into the Ember Depths.

Each site:
- a crater 9-15 blocks across, scorched ground, small fires for the first in-game day;
- hull fragments: **scorched hull plate** blocks that drop **scrap** (a craft material) and now and then **star iron**
  (the first report's gravitite replacement now comes early, from the ship itself);
- a **salvage crate** holding the part, scrap and a log page (lore: what happened to the ship);
- one twist per site: spiders nesting in it, a site half sunk in a lake, a site a village has claimed (talk to them or
  trade for the part), a site watched by raiders.

**Finding them.** After each repair, the bridge's debris scanner screen shows the bearing and rough distance of the next
site, and it goes on your maps and compass as a place to find (sim/places.h). Smoke rises from unfound sites for the
first three in-game days; after that they glow faintly at night.

## a.8 Multiplayer

- **One crew ship per world** by default. Everyone is crew. The repairs and the ship's level are shared.
- A player who joins later **wakes in a free cryo pod**. The ship has four; more pods can be made at the fabricator.
- The pad takes up to four people, who beam together.
- A rule, `crew`, offers `shared` (the default) or `own`. With `own`, each player gets their own broken ship in their own
  realm, for public servers where strangers should not share progress.
- **Death.** Before repair 1 you wake in the cryo bay. After it, at your bunk or your bed on the ground, whichever you set
  last. Graves work as today.
- **Sleep.** A bunk aboard counts as a bed for the shared sleep check.

## a.9 Old worlds and the classic start

- **A world-creation choice:** *Start aboard the ship* (the default for new worlds) or *Start on the ground* (the classic
  start).
- **On the ground, and in old worlds,** the ship is found instead. A small debris site falls near the player's spawn
  (announced by a streak in the night sky). Its crate holds a **teleporter key**. Using it beams the player up to the same
  ship, now a derelict, with the same repair list from repair 0.

## a.10 Data

- `data/space/ship_wayfarer.json`: the ship's plan (blocks, block entities, which blocks are "broken" and what they become).
- `data/space/repairs.json`: the repair list (materials, salvage part, fabricator recipe, unlocks).
- `data/space/debris.json`: the site pieces (crater shapes, the crate's loot, the twists), using the dungeon piece kit.
- New blocks: hull plate, hull glass, grating, bulkhead door, cryo pod, teleporter console, breaker panel, fabricator,
  screens, scorched hull plate, salvage crate (the teleporter pad exists). New items: ship manual, ship key, beam pad,
  scrap, the eight parts (the ship's beacon exists).
- `gen/ship_realm.cpp` already holds the scout ship's plan in code; move it to the data file when the plan grows.
- Rules: `startAboard` (bool), `crew` (`shared` or `own`).

## a.11 What it builds on

- `Level::world(realm)` and the side-realm machinery: the ship is a realm (decision 0.2.1). `gen/ship_realm.cpp` and
  `REALM_SHIP` already make the crew ship's realm and plan.
- `sim/portals.cpp`: moving a player between realms, "others may follow"; `render/portal_view.cpp`: the console's live view.
- `sim/places.h`: debris sites as places to find; `sim/guidance.h`: the repair steps as "What next" goals.
- `sim/moving.h`: the cryo pod lid, the bulkhead doors.
- `sim/redstone.*`: the breaker panel's switches are levers wired to the ship's lamps, so players can rewire the ship.
- `sim/hands.h`: fitting parts and working panels by hand.
- The structures code and the dungeon piece kit (RESEARCH_IDEAS A3): the debris sites.
- `sim/world_spawn.*`: the beam site (nearest good land within 300 blocks of a village).
- `sim/catchup.h`: the ship realm frozen while empty and caught up later (the air plants still grow).

## a.12 Risks

- **The ship realm must never unload with someone in it,** and must save cleanly in the middle of anything.
- **The first minutes must not nag.** Only the breaker is asked for; everything else is a goal, never a lock.
- **The planet in the window must look right,** or the first impression is poor. A painted ball from far-view colours is
  enough at first.
- **Beam streaming on slow PCs and on Android** may take the full 12 seconds. The pad charging is the honest answer.
- **Old worlds:** the derelict path must not break saves made before the update.

---------------------------------------------------------------------------------------------------------------------

# b. Suits: the second gear layer

## b.1 What the reference games do

- **A protective item on the back, as a ladder.** In the side-on space sandbox, four back items each add one protection
  and keep all the ones before: air first, then radiation, then cold, then heat. Hazards drain the energy bar first, then
  health. Armour has a separate cosmetic layer worn over it.
- **Abilities in slots.** The same game has three ability slots (head, body, legs) for a dash, a double jump, or rolling
  up into a ball. They are unlocked at a station aboard the ship.
- **Many small suit slots.** In the voxel space game the suit has a battery (one energy pool), a jetpack that draws on
  that battery, a backpack for bag space, a scanner, a drone, and sockets for small modules. Each module adds a little:
  more jetpack time, more light, a wider beam, a shield. Every slot comes in tiers.
- **Air on a leash.** In the planet-hopping game (first report, 2.7) the suit holds very little air, and tether posts
  carry air out from a base.
- **Body warmth that drifts** toward a target set by the air, clothing, wet, wind and fires (the calendar survival game,
  first report 2.7).

## b.2 What fits DokuQuest

- The player has armour (4 slots), a back slot (the backpack), a cape slot (where elytra are worn), a charm, a belt hook, a
  quiver and a shield slot. Clothing comes from the character creator. The owner wants the suit as **a second layer over
  clothing and armour**, and suit packs **in the back slot the wings use**: that is the cape slot.
- There is underwater breath (`AIR_MAX`, `maxAir`), hot-block damage, acid damage, item heat, but no body warmth and no
  pressure (first report, 1.7).
- No hunger. Air, warmth, radiation and pressure become the needs off-world.
- Low-poly direction: suits are procedural low-poly models built from their Mk and colours.

## b.3 Slots

| Slot | Where | What it holds |
|---|---|---|
| **Helmet** | new suit slot | air tank, lamp, readouts |
| **Suit** | new suit slot | seal, warmth range, radiation shield, pressure, energy cell, module sockets |
| **Boots** | new suit slot | grip, magnetic lock, fall damper |
| **Pack** | the cape slot (where wings go) | jetpack, thruster pack, glider wings (elytra), or combined packs |

- **Armour stays on under the suit.** Its defence counts as before. The suit adds a little defence of its own.
- **How it looks.** The suit is drawn over the body and hides the armour under it. Its model is built a little larger
  than the biggest armour, so nothing pokes through. A *hide suit* toggle works like hidden gear today.
- **The helmet's visor slides up by itself in breathable air** and drops when the air goes bad. A short hiss from the
  synth tells you. In first person you see nothing drawn on the view except the faint tint of the real visor glass when
  it is down (the immersive rule: no first-person-only overlays).

## b.4 What each part does

| Stat | Lives in | Meaning |
|---|---|---|
| Air | helmet | seconds of breathing in no air, thin air or poison air |
| Lamp | helmet | a light cone of level 12 where you look; uses energy |
| Readouts | helmet | without a helmet the HUD shows no air, warmth or radiation gauges |
| Seal | suit | without a sealed suit the helmet's air leaks out at double speed |
| Warmth range | suit | the outside temperature you are comfortable in, in °C |
| Radiation shield | suit | 0 to 4, taken off the place's radiation |
| Pressure | suit | 0 to 3: deep trenches and thick air need it |
| Energy | suit | one pool for the lamp, heater, cooler, shield and boost |
| Sockets | suit | 1 to 5 module sockets |
| Grip | boots | no slipping on ice, slower slides on dust |
| Mag-lock | boots | stand on metal blocks and hulls in zero gravity |
| Fall damper | boots | less fall damage, which matters in low gravity |

## b.5 Tiers

| Mk | Name | Made from | Air | Warmth range | Rad | Pressure | Energy | Sockets |
|---|---|---|---|---|---|---|---|---|
| 1 | Patchwork | leather, copper, glass, iron + the pressure seal (repair 3) | 120 s | −30 to +50 °C | 0 | 0 | 100 | 1 |
| 2 | Voidwalker | steel, moonsilver | 300 s | −80 to +80 | 1 | 1 | 200 | 2 |
| 3 | Pathfinder | sunbrass, biogel | 480 s | −140 to +140 | 2 | 1 | 300 | 3 |
| 4 | Deepfarer | nebulite, voidglass | 720 s | −200 to +200 | 3 | 2 | 400 | 4 |
| 5 | Starborn | starheart | 1,200 s | −260 to +260 | 4 | 3 | 600 | 5 |

The three pieces need not match: the helmet sets air, the suit sets the rest, the boots their own features. Each piece
can be upgraded one Mk at a time at a suit workshop (e), keeping its sockets' modules.

## b.6 Modules

Small items set in the suit's sockets. Each comes in Mk 1 to 3. Made at the suit bench, bought at stations, or found.

| Module | Mk1 effect | Cost to run |
|---|---|---|
| Air reserve | +50% air | none |
| Heater | +40 °C on the cold side | 1 energy a second while it works |
| Cooler | +40 °C on the hot side | 1 energy a second while it works |
| Radiation baffle | +1 shield | none |
| Pressure brace | +1 pressure | none |
| Lamp booster | light 15, a wider cone | +0.1 energy a second |
| Scanner | ores and creatures within 24 blocks ping on the compass every 4 s | 0.2 a second |
| Spore filter | poison air counts as thin air | none |
| Shock pads | fall damage −50% | none |
| Servo legs | +10% walking speed | 0.1 a second while moving |
| Signal booster | the ship's beacon works up to 32 blocks underground | none |
| Shield emitter | absorbs 4 damage, back after 10 s | 20 energy per recharge |
| Med-gel | heals 1 HP every 8 s while a hazard is hurting you | uses one gel charge (10 per refill) |

Modules are the suit's version of the abilities in slots: small, readable, swappable, and good for station shops.

## b.7 Hazards

Every place has five numbers: **air** (breathable, thin, none, poison, thick poison), **temperature** (°C), **radiation**
(0-5), **pressure** (0-3) and **light**. They come from the planet's card (c), the time of day, the depth, shade, weather
and rooms.

- **Air.** In no air or poison air you breathe the helmet's tank. When it is empty you use the old 15-second breath
  (`AIR_MAX`), then lose 2 HP a second. Thin air: the tank lasts four times as long, and without a helmet you get 60
  seconds before it hurts.
- **Exposure** (warmth). Outside your suit's warmth range, an exposure meter (0 to 100) rises by *degrees outside the
  range ÷ 10* each second. At 100 you lose 1 HP every 2 seconds, and cold also slows you by 20%. Back inside the range
  it falls by 20 a second. Example: −100 °C in a Mk1 suit (lower limit −30) is 70 degrees out, so 7 a second: 14 seconds
  until it hurts. With a heater module the limit is −70, so 3 a second: 33 seconds. Short dashes into the cold are fine;
  long walks need the gear.
- **Radiation.** Whatever the shield does not stop adds to your **dose**: the place's radiation minus your shield, per
  second. Every 30 dose takes one heart off your maximum, down to at most five hearts lost. Dose falls by 1 a minute on
  its own, by 5 a second in a med bay, and by 60 with an antirad tonic. It never kills you outright; it shortens your
  margin.
- **Pressure.** In trenches deeper than 60 blocks of water on ocean worlds, and in thick-air worlds, the place's pressure
  above your suit's rating costs 1 HP a second, with a creaking sound and the view's edges darkening (a sound and a
  colour shift, not a drawn frame).
- **Light.** Dark worlds and night sides make the lamp matter, and some creatures hunt by light (see the gap report).
- **Energy first, health second.** Heater, cooler and shield draw energy while they hold a hazard off. When energy runs
  out, the hazard reaches your health. Energy refills in sealed rooms, at charge points, and from batteries aboard.

**Exposure only counts off the home world,** unless a world rule (`harshHome`) turns it on at home too. The home world
plays as it does today.

## b.8 Air and refills

- **Sealed rooms** (the room test from the first report, 3.d.3): a pressurised room refills the helmet at 30 seconds of
  air per second. The visor slides up.
- **Air canisters:** an item, 60 seconds each, used while the helmet is down. Made at the life support unit from power and
  water or ice.
- **Breathable worlds** refill the tank from the outside air through a filter; thin air at half speed.
- **Air lines:** a cheap post you set every 12 blocks from a base's life support. Within 3 blocks of the line your tank
  refills slowly. Running out of line is your limit, as in the reference game. Good for moon bases.
- **Air plants** (breathleaf) keep a sealed greenhouse fresh without power.
- **The ship's airlock** cycles in 4 seconds: two doors and a cycle button.

## b.9 Packs in the cape slot

| Pack | In gravity | In zero gravity | Fuel |
|---|---|---|---|
| **Jetpack** Mk1/2/3 | lift 1.6 × home gravity: hold jump to climb up to 6 blocks a second; hold to hover at half burn | a weak push upward | 20 / 40 / 70 seconds of burn |
| **Thruster pack** | lift 0.8 × home gravity: no lift at home, good on moons | six-way flight: 4 blocks/s², top speed 10 blocks a second, brakes itself to a stop when you let go | 120 seconds of burn |
| **Glider wings** (the elytra) | as today | no lift without air | none |
| **Combo pack** (Mk3 and up) | jetpack | thruster pack | shared tank |

- **Pack fuel** comes in **pack canisters** (one fuel cell makes 4). A pack refuels itself from canisters in your bag when
  it runs dry, the way a bow takes arrows. It also refills at any fuel hatch, charge point or station.
- **Controls.** Jump climbs; sneak descends (zero gravity); sprint boosts (double burn). On a controller that is the same
  buttons as walking, so there is nothing new to learn.
- On low-gravity bodies the jetpack's push stays the same, so it lifts you much better. On the Moon (gravity 0.3) a Mk1
  jetpack climbs like a rocket.

## b.10 Controller-friendly UI

- **The suit page** in the inventory: a figure with the three suit slots, the pack slot and a ring of module sockets
  round the suit. The d-pad moves between them, A takes or places, Y swaps the pack with the next one in your bag.
- **The suit wheel:** hold d-pad down for 0.4 s. A radial with eight choices: lamp, visor, hover, scanner ping, drink an
  air canister, shield on or off, pack mode, and a "status" readout. Release over a choice to pick it. With a keyboard,
  the same wheel is on a key, and each choice can also be bound.
- **The HUD:** a small arc of gauges beside the hotbar, each shown **only when it matters**: air (when the visor is
  down), exposure (when you are outside your range), dose (when it is above zero), energy (when something uses it), pack
  fuel (while flying). Warnings come with a synth tone and the gauge pulsing. No gauge shows at home in fair weather.
- **The planet card** (c) colours each hazard green, amber or red against the suit you are wearing, so you see before
  landing what you need.

## b.11 How hostile planets push you to upgrade

- Every planet card shows its five hazards and the Mk each one needs.
- The nav table colours planets green, amber or red for your current gear.
- A first visit to a red planet without the gear is survivable for 30 to 60 seconds. That is time to feel it, beam back
  and go and make the next suit.
- The next suit always needs that tier's signature resource (c.4), and the next signature resource always lies on a
  world that needs the suit you can now make. That is the ladder.

## b.12 Data

- `data/space/suits.json`: pieces by Mk (stats, materials, the model's colours and shape parts).
- `data/space/modules.json`: modules by Mk (effects, costs, recipes).
- `data/space/packs.json`: packs (lift, zero-g thrust, burn, tank).
- Hazard numbers per planet kind live in `data/space/planet_kinds.json` (c).

## b.13 What it builds on

- `sim/player.h`: a new `suit` slot vector of 3 beside `armor`; the cape slot for packs; `air`, `maxAir`, `AIR_MAX`; the
  hurt timers (`hotT`, `acidT`, `burn`).
- `sim/elytra.h`: the wings keep working from the cape slot; packs sit beside them there.
- `sim/inv_ops.h`: slot keys ("suit0".."suit2") for moving, saving and the network.
- `sim/heat.h` (temperatures in °C), `sim/weather.*` (weather changes the place's temperature and air).
- `sim/controller.cpp` (hot blocks, acid) as the place to add exposure, dose and pressure.
- `assets/gear3d.*` and the low-poly armour models: the suit's model. `render/char_layer.cpp`: drawing it over armour.
- The HUD (`ui/hud.cpp`) and the inventory screen (`ui/inventory.cpp`) for the gauges, the suit page and the wheel.

## b.14 Risks

- **Three more slots** in a busy inventory. The suit page keeps them on their own page, out of the main grid.
- **Drawing the suit over every armour shape.** Hide the armour under the suit rather than fit round it.
- **Balance** of exposure and air: the numbers above are a start; play-test each planet.
- **The network** must carry the suit pieces, the toggles and the five gauges (small).
- **Packs and the elytra share a slot.** Players who loved the elytra at home keep them; the jetpack is a choice, not a
  replacement.

---------------------------------------------------------------------------------------------------------------------

# c. Fuel and resources

## c.1 What the reference games do

- **Fuel as a liquid deep under airless worlds.** In the side-on space sandbox, the first fuel is a liquid found in
  pools underground on airless worlds. It is loaded at the ship's fuel hatch. The ship has a fuel tank size and an
  efficiency that upgrades raise. Travel inside a system is free; a jump between stars costs fuel by distance.
- **One consumable charge per jump,** and a battery as the fuel for ordinary flight (the voxel space game).
- **Ores by planet kind and by depth.** In the voxel space game each planet kind carries a short ore list (six to eight
  kinds), each in depth layers, with the rarest deepest. No planet has everything, so a full kit needs several kinds of
  world. In the side-on sandbox each danger tier has one signature metal, and the next tier's gear needs it.
- **The core layer holds the story ore.** The first big repair's ore lies only in a planet's deepest layer.
- **The ladder** (first report 2.6): region sets tier, tier sets signature ore and hazard, hazard needs the next suit,
  the suit needs the next station, the station needs the last tier's ore.

## c.2 What fits DokuQuest

- The owner: "we mine down far enough in the planets to collect fuel". The home column is deep: under the Overworld lie
  one to four Underworld bands, then the Ember Depths, then the End. "Far down" already exists at home.
- A planet realm is one 256-tall band. With the surface near band y 140-170, a fuel layer at y 8-48 is 100 or more blocks
  down. That is far enough to feel.
- DokuQuest already has metals with melting points and tiers (`data/metals.json`), alloys made from ranges of metals
  (bronze, brass...), the bloomery, the forge, the heat system and the prospector's pick. Space metals and alloys slot
  straight into those.
- The home tool ladder: wood 0, stone 1, copper 2, iron/bronze/silver 3, steel/diamond 4, mithril/cinderite 5, adamantite 6.
  Space adds side-grades and tiers 7 to 9.

## c.3 Fuel

**One refined fuel for everything: the fuel cell.** Many raw fuels, each found deep, each refined into cells.

| Raw fuel | Where | Form | Cells |
|---|---|---|---|
| **Deep crude** | Home, deep world: pools in the deep caverns of Underworld 2 to 4. Home, classic layout: the Ember Depths' basalt lands | A slow black liquid. It flows one block every 2 seconds. It burns if lit, so a careless torch sets a pool alight | 4 per bucket |
| **Ember oil** | The Ember Depths: seeps in the volcanic and sulphur lands | A glowing orange liquid. It burns on contact (lava-like but weaker) | 3 per bucket |
| **Frost fuel** | Airless moons and ice worlds: veins in the bottom 40 blocks of the band; small traces in shadowed crater floors | A pale blue ice block. Dropped in sunlight it fizzes away in 30 seconds | 2 per block |
| **Gas pockets** | Volcanic and hot worlds: sealed hollows in deep rock | A shell block round a hollow. Break it and a cloud bursts out (poison, sometimes explosive). Tap it with a **gas tap** first and fill **gas cells** | 3 per gas cell |
| **Methane ice** | Ocean worlds' trench floors and gas giants' moons | White crystal, under deep water (needs pressure gear) | 3 per block |
| **Cloud scoop** | Gas giants (not landable) | Fly the ship low through the cloud tops with a **fuel scoop** fitted | 1 cell per 5 s of scooping |

**The refinery** is a two-block hands-on station: a funnel to pour raw fuel in, a heat chamber, a valve wheel, and a rack
where cells appear. It needs heat (a furnace or forge beside it, or 1 fuel cell burnt per 8 made) and makes **one cell
every 8 seconds**. A Mk2 refinery (from a station) is twice as fast. Hoppers can feed it.

**Fuel cells** stack to 16. They go into the ship's **fuel hatch** by hand (hands-on: hold a stack, look at the hatch,
press use; a long hold pours the whole stack). Each fuel tank block holds 20 cells.

**Jump cells** (for the jump drive, d.7) are refined from 4 fuel cells and 1 **ring crystal**, mined on Halo, the crystal
moon in the Giant's rings. Rarer crystals in other systems make better jump cells (d.7).

**Why the Moon matters:** taking off from the Moon costs a third of taking off from home (d.5), and frost fuel is right
there under your feet. A moon base with a refinery is the first good reason to build off-world.

## c.4 Planets: hostility tiers, ores and resources

**Hostility tiers** (our own scale):

| Tier | Feel | Typical hazards | Suit needed |
|---|---|---|---|
| H0 | Home | none | none |
| H1 | Gentle | no air, big day/night swings | Mk1 |
| H2 | Harsh | thin air, cold to −80 °C or heat to +80, dust storms | Mk2 |
| H3 | Hostile | −140 or +140 °C, poison air, radiation 1-2, pressure 1 | Mk3 |
| H4 | Deadly | ±200 °C, radiation 3, thick poison air, pressure 2 | Mk4 |
| H5 | Extreme | ±260 °C, radiation 4, darkness, the void | Mk5 |

**The planet kinds,** with the home system's examples (names from the first report, 3.c.1):

| Kind | Tier | Air / temperature | Surface | Crust ores | Deep and fuel | Signature |
|---|---|---|---|---|---|---|
| Airless moon (the Moon, Pebble) | H1 | none; +110 day, −150 night, −20 underground | regolith, moon rock, crater glass | iron, star iron, moonsilver | frost fuel, moon garnet | **moonsilver** |
| Asteroid belt (the Belt) | H1 | none, zero gravity | loose rock | rich iron, nickel iron, star iron | frost fuel in icy rocks | rich iron (cheap hull) |
| Cold dust world (Rust) | H2 | thin; −70 to +20 | red dust, oxide rock, salt flats, ice caps | rich copper, **heliotite** | frozen crude, geodes, fossils | **sunbrass** (heliotite + copper) |
| Crystal moon (Halo) | H2 | none; −100 | crystal fields, prism clusters | quartz, amethyst, prism crystal | **ring crystal** | ring crystal (jump cells) |
| Ocean world | H2 | breathable but heavy; +15 to +30 | open sea, kelp mats, drift islands | pearls, salt, nodule metal | methane ice in trenches (pressure) | **abyssal pearl** (pressure gear) |
| Volcanic moon (Brimstone) | H3 | poison; +60, +250 near lava | sulphur flats, basalt towers, lava lakes | rich cinderite, obsidian, sulphur | gas pockets, ember oil, **fire opal** | fire opal (heat gear, weapons) |
| Ice shell world (Glass) | H3 | none; −140 | ice plains, ridges, geysers | frost fuel near the surface | under the ice: a dark ocean, **nebulite** on its floor | **nebulite** |
| Hot airless rock (Cinder) | H3 | none; +400 day, −170 night | scorched rock, glass plains | heliotite (richest), sunglass sand | deep: cool rock with star iron | **sunglass** (solar panels Mk3) |
| Toxic spore world | H3 | poison spores; +35 humid | spore jungle, giant fungi, biogel pools | alien woods, chitin | biogel, resin | **biogel** (med-gel, seals) |
| Hot cloud world (Veil) | H4 | thick poison, pressure 2; +300 | acid basins, black basalt | sulphur crystal, **cloudgold** | gas pockets | cloudgold (computer cores, sensors) |
| Radiation world (other systems) | H4 | none; radiation 3-4 | fused glass plains, glowing rocks | rad crystal | **voidglass** | voidglass |
| Dark rogue world (other systems) | H5 | none; −200, no sun | lightless forest of glowing life | umbral rock | **umbral pearl** | umbral pearl (lamps, stealth) |
| Shattered world (other systems) | H5 | none; void | fragments in the void | everything, a little | **starheart** in fragment cores | **starheart** |

Living worlds in other systems (H1 to H3) are the home world's land biomes re-skinned (first report, 2.2 and 3.e.1). They
carry the home ores at other ratios, plus one signature resource of their skin.

## c.5 The ladder

| Tool tier | Material | Where | What it opens |
|---|---|---|---|
| 1-6 | the home metals, as today | home | the repairs, the engines (mithril, cinderite) |
| 4 (light) | star iron | home meteorites and the ship's debris | light armour; the first hull plates |
| 6 (light) | **moonsilver** | the Moon | the Mk2 suit, light hull plates, the jump coil |
| 7 | **sunbrass** | Rust (heliotite) + home copper, as an alloy | the Mk3 suit, Mk2 engines, tier 7 tools |
| 8 | **nebulite** | under Glass's ice | the Mk4 suit, Mk2 jump drive, tier 8 tools |
| 8 (crystal) | **voidglass** | radiation worlds | radiation baffles Mk3, enchanting, weapons |
| 9 | **starheart** | shattered worlds | the Mk5 suit, Mk3 jump drive, tier 9 tools |

Side resources and their jobs: fire opal (heat modules, fire weapons), abyssal pearl (pressure braces), biogel (med-gel,
ship repair foam, seals), prism crystal (lamps, lasers, sensors), cloudgold (computer cores, the scanner Mk3), sunglass
(solar panels), umbral pearl (stealth, light-luring tools), ring crystal (jump cells).

**Planets are also shortcuts.** The Moon has mithril-rich pockets at shallow depth; Brimstone is thick with cinderite. A
player who reaches them early finds the home tiers faster. Travel pays off even mid-game.

**First report differences:** star iron stays at tier 4 (it now also comes from the ship's debris). Moonsilver moves
from tier 5 to a tier 6 side-grade. Starheart moves from tier 7 to tier 9, with sunbrass and nebulite in between.

## c.6 What replaces the Skylands materials' role

The first report's table (3.a, "Where the Skylands' jobs go") stands: zanite retired; gravitite → star iron; ambrosium →
sunpetal; sky crystal → hollow crystal; the Sky Temple → the Moon's Silent Observatory. Two changes in this picture:
- **"A place to go up" is now the ship.** You start up there. Every player looks down on the world from minute one.
- **Star iron comes early,** from scorched hull plates at the debris sites, not only from meteorites after the Ember
  Depths.
- **The Skylands' floating-island generator gets a second life** as the shattered world's generator (fragments in the
  void), so that work is not lost.

## c.7 Data

- `data/space/planet_kinds.json`: per kind, the tier, the five hazard numbers by day and night, gravity range, palettes,
  the ore table by layer (`{block, chance, size, minY, maxY}` as in gen/underground.cpp), fuel, creatures, structures,
  weather pool.
- `data/metals.json`: moonsilver, heliotite, nebulite, starheart, cloudgold as metals (melting points, tiers); sunbrass as
  an alloy (copper with 10-20% heliotite).
- `data/tool_materials.json`: the new tool heads.
- New blocks: deep crude (liquid), ember oil (liquid), frost fuel, gas shell, methane ice, the ores above, refinery.
  New items: fuel cell, jump cell, gas cell, gas tap, pack canister, the ingots and gems.

## c.8 What it builds on

- `gen/underworld.cpp` (deep caverns by region: add crude seeps to the magma deeps and dripstone regions),
  `gen/depths.cpp` (Ember Depths veins: ember oil), `gen/underground.cpp` (the ore table pattern).
- `data/metals.json`, the alloy ranges, the bloomery, forge and furnaces, `sim/heat.h` (the refinery's heat).
- The liquids (water, lava, acid): a new liquid kind for deep crude and ember oil.
- `sim/prospect.h`: the prospector's pick names the most plentiful ore within 12 blocks; let it name fuel too.
- `sim/redstone` containers: hoppers feed the refinery.

## c.9 Risks

- **A new liquid is real work** (flow, drawing, buckets, fire). Deep crude and ember oil can share one slow-liquid path.
- **Tuning the fuel economy:** too cheap and fuel is no goal, too dear and travel feels like a chore. Start generous.
- **Distinct planets** need distinct look, sound and creatures, not only distinct ores (see the gap report).
- **Old saves** are safe: new block keys, nothing removed.

---------------------------------------------------------------------------------------------------------------------

# d. Free flight

## d.1 What the reference games do

- **Planet mode and space mode** (the voxel space game). Ships fly at three speeds: low over a planet, faster in space,
  and a much faster cruise between planets. Leaving and reaching a planet switches modes behind a short camera move. Warp
  between stars spends one charge per jump and follows a route through neighbouring stars. Landing beacons and summoning
  the ship bring you back to it.
- **The ship never lands** (the side-on space sandbox). You beam down instead. Moving between planets of one system takes
  a few seconds on a map; a jump between systems costs fuel and passes through a short tunnel, arriving at the edge of
  the new system.
- **Shuttles from pads** (the planet-hopping game, first report 2.4): orbit as a fragile in-between, landing spots chosen
  from orbit, the crossing as a quiet moment.
- **Thinning towards the top** (the side-on dig-and-build game): gravity eases as you climb into the top layer of the
  world, down to a quarter, so the "space" layer feels light with no switch at all.

## d.2 What fits DokuQuest

- **No loading screens is a hard rule.** Every crossing must be seamless or disguised as part of the trip.
- The game already draws another realm live through a portal (`render/portal_view.cpp`), draws moving bodies of blocks
  with a transform (`render/moving_layer.cpp`), lets physics stand on them, and simulates vehicles on the host with the
  rider's input (`sim/vehicles.h`).
- The far view draws land to 16,384 blocks, but only in the main realm today (first report, 1.5).
- Streaming chunks limits how fast you can fly low over land.

## d.3 The ship is a realm drawn with a transform

- Each ship has **its own realm**: a World, 256 tall, whose build zone is a box set by its keel (f.2), centred at a fixed
  spot. A margin of **6 blocks** round the hull belongs to the ship too. The crew ship is `REALM_SHIP` (already there);
  every later ship gets a realm id handed out by the space index, from the same counter as bodies and system space.
- The ship has a **pose** in an outer realm: which realm (a planet or a system's space), position (double precision),
  yaw, pitch and roll, and velocity.
- **Inside,** players are in the ship's realm. The gravity plates keep "down" at the ship's floor, so turning and
  climbing never throw anyone about. Hard turns shake the camera a little. With the gravity plates off in space, the
  inside is weightless: float, use the thruster pack or mag boots.
- **Drawing from inside:** the camera is in the ship's realm. The outer realm (sky, land, far view, stations) is drawn
  through the inverse of the ship's pose, like a portal view, before the ship's own chunks. Windows show it.
- **Drawing from outside:** the outer realm draws the ship's chunks as a render layer with the ship's pose, as moving
  bodies are drawn today.
- **Going out:** walk out of the hull's doorway and past the margin and you change realm at the matching spot, like
  walking through a portal. Both sides are drawn, so there is no hitch. A player doing a spacewalk on the hull stays in
  the ship's realm (inside the margin) and moves with the ship.
- **Landed ships line up with the grid.** In the last two seconds of a landing the ship turns to the nearest quarter turn
  and settles on whole blocks. Its blocks then line up with the world, players can build bridges to it, and the outer
  world collides with its solid blocks as axis-aligned boxes (as moving bodies do).
- **In flight,** nobody outside collides with the ship: anyone close is inside its margin. In air faster than 10 blocks a
  second, someone standing on the outside of the hull is blown off (and falls, or glides).

## d.4 Take-off, the edge and orbit

1. **Start-up at the helm,** by hand, on the helm's panel: fuel pump on, ignition, release clamps. Three presses, each
   with a light and a sound. The helm screen shows the thrust-to-weight ratio for this world in green or red.
2. **Lift-off.** The ship rises. Low over land (below band y 200) it flies at up to **30 blocks a second**, which is what
   chunk streaming can keep up with. Higher up it may fly at **60**, because there the far view carries the look.
3. **High air.** Past band y 230 the sky darkens toward black and stars show by day.
4. **The edge (band y 250).** A 2-3 second exit: air glow on the hull, the last clouds falling away, the land below
   already bent into a curve by the far view's curvature trick (first report, 3.d.1). The outer realm switches to the
   system's space bubble above that planet. The planet is now its stand-in ball, placed so the ground under the ship and
   the horizon match where they were. For the home world, the edge is the top of the column.
5. **Orbit.** The ship is in the planet's orbit bubble, a local frame 4,096 blocks across. Speeds up to **150 blocks a
   second**. Stations, wrecks and other ships near this planet are here. The planet below turns at its own spin, lit by
   the sun from the celestial module.

## d.5 Cruise, landing and the numbers

**Cruise** (travel inside a system). At the nav table, pick a target: a planet, a moon, a station, a beacon. The nav
computer shows the fuel and the time. *Engage* (a lever beside the table). The ship speeds up over 3 seconds; the view
fills with streaks; the system wheels slowly past the windows. The ship's place moves along a curve in double precision,
outside any bubble, colliding with nothing. You can walk about, craft and fix things on the way. On arrival the ship
drops into the target's bubble.

**Landing** (seamless). Fly at the planet ball. At entry height a 2-4 second glow of re-entry fire covers the switch into
the planet's realm at the top of its band, over the spot you aimed at. The far view is built from the generator's samples
(fast), so the land is there. Fly down, lower the landing gear, settle. On airless worlds there is no fire: a powered
descent with dust blowing out under the engines covers the switch instead. If the chunks are slow, the ship holds its
descent ("waiting for a clear landing") until they come.

| What | Number |
|---|---|
| Low flight over land | up to 30 blocks/s (below band y 200); 60 above |
| Flight in a bubble | up to 150 blocks/s; acceleration = thrust ÷ mass |
| Cruise time | 25 s + 15 s per unit of distance (the first report's units), at most 150 s. Home ↔ the Moon about 30 s; inner planets 60 s; the Giant 120 s |
| Take-off fuel | 2 × gravity × (mass ÷ 100 t) cells, rounded up. The *Wayfarer* (110 t) at home: 3 cells; from the Moon: 1 |
| Cruise fuel | 1 cell per 20 s of cruise |
| Landing through air | 1 cell (the air does the braking) |
| Landing on an airless world | 2 × gravity × (mass ÷ 100 t) cells |
| Starter tank | 2 tanks: 40 cells |
| Jump | 1 jump cell per jump; range by drive Mk (d.7) |
| Jump tunnel | 12 s |

## d.6 What the ship needs to fly

| Part | Needed for |
|---|---|
| Helm | everything (one per ship) |
| Thrusters (lift) | take-off: lift thrust ≥ 1.2 × mass × that world's gravity |
| Fuel tank and fuel | everything |
| Generator (power) | the systems; thrusters need power to fire as well as fuel |
| Navigation core | cruise and jumps |
| Landing gear | landing without damage (no gear: the lowest blocks break on touchdown) |
| Heat shield | entering air without damage (no shield: underside blocks take damage during entry fire) |
| Jump drive | jumps between systems |

## d.7 Between systems

The first report's 3.e holds: the galaxy made on demand, danger rings round home, warp drive tiers. In this picture:
- The **jump coil** (repair 8) is the Mk1 **jump drive**: 12 light-units a jump. Mk2 (nebulite): 30. Mk3 (starheart): 80.
- Each jump spends **one jump cell**. The tunnel lasts 12 seconds (streaks, a rising drone from the synth). That time
  makes the new system, which is tiny work, and its first bubble.
- You arrive at the edge of the target system and cruise in.
- Better jump cells from rarer crystals (voidglass, starheart) add +50% range for that jump.

## d.8 Space hazards and combat (kept modest)

**Hazards:**
- **Asteroid fields** in belts and some bubbles: rocks of 4-40 blocks drift slowly. Hitting one breaks hull blocks.
  Fly carefully, or fit a point-defence turret.
- **Solar flares** (first report, 3.d.3): a 60-second warning, then radiation outside shielded rooms. Inside a ship's
  sealed rooms you are fine; spacewalks are not.
- **Ion storms:** for 1-2 minutes, screens fill with noise, computers stutter, and breakers may trip. Somebody resets
  them.
- **Cold soak:** an unpowered ship in space slowly cools. After 10 minutes without power, its rooms count as −40 °C.

**Combat:**
- **Pirates:** one or two small skiffs, now and then while you are in a bubble (about once per 20 minutes in danger ring 2
  and up; never in the home system before repair 8). They shoot at the hull. Answer with a **turret** (sit in its seat
  and aim with the stick), or cruise away.
- **Space creatures** (see the gap report): **void rays** (huge, peaceful, they nudge ships; attack one and it rams),
  **rock mites** (living rocks that latch onto hulls and chew blocks: go out and knock them off), drone swarms round
  derelicts.
- **No boarding** in the first version. Later, in danger ring 4 and up, a grapple pod may cut through a hull and send a
  few raiders aboard.
- **Ships are never lost.** A ship without power drifts where it stopped. If the crew dies, they wake at the nearest
  station's med bay (or the ship's bunks if those still have power) and can come back for it.

## d.9 What it builds on

- `sim/vehicles.h`: a vehicle simulated on the host, the helm's rider steering through `vehicleInput`, seats.
- `sim/moving.h`, `render/moving_layer.cpp`: drawing a set of blocks with a transform; boxes physics can stand on.
- `sim/portals.cpp`, `render/portal_view.cpp`: crossing between realms; drawing another realm live.
- `sim/seamless.h`: crossing notices, `dimensionChange` events, preparing the next band in the background.
- `render/distant.*`: the far view in a planet realm (needed), the curvature trick.
- `render/sky.cpp` and the celestial module (first report, 3.c.8): the sun, the planet balls, the system sky.
- `LevelNet::streamAnchors(realm)`: streaming round the ship's landing spot and round each crew member.
- The first report's body records and orbit stand-ins (3.d.2, 3.d.4).

## d.10 Risks

This is the biggest technical risk in the expansion.
- **Drawing two realms every frame** (the ship and the world outside). The portal view already does it at reduced
  settings. Inside the ship, draw the outside with a shorter chunk distance and lean on the far view. On Android (the
  GLES path, an Adreno 640) the outside must be cheap.
- **Streaming at 30-60 blocks a second** over new land. Keep the low-flight limit honest.
- **The hull crossing** (realm switch at a moving doorway) has many edge cases: a player half through, a mob following,
  a ship turning while someone steps out.
- **Network:** the ship's pose at 20 updates a second, smoothed; crew input from the helm only.
- **Saving mid-flight:** save the pose, the bubble and the cruise path; on load, put the ship back exactly.
- **Precision:** keep every collision inside a bubble (float positions under 4,096 from its centre).

---------------------------------------------------------------------------------------------------------------------

# e. Space stations

## e.1 What the reference games do

- **One trading station per system, by chance, each with one trade:** electronics, food, medicine or weapons (the
  side-on space sandbox). Objects come and go on a timer: pirate ships, merchants, research vessels, strange
  wanderers. Each leads to a small airless place to explore.
- **An outpost as the hub:** quests, a shipyard captain who sells hull upgrades, a mechanic who fixes the drive, a hall
  of vendors, a gate to other places.
- **Stations you grow from modules** snapped onto open sockets: cores, corridors, glass corridors, shafts, corners,
  crossings, a hangar.
- **Stations as a travel network** (the voxel space game): portals link the stations you have found; trade terminals;
  a bank terminal; outposts with perks (healing, faster processing, cheaper trade).

## e.2 What fits DokuQuest

- Villages already have quest boards (`boardQuests`), shops with prices in gold coins, standing with a village (from
  Distrusted to Hero), townsfolk with day plans (RESEARCH_IDEAS A1), building kits and village types (A2), and the
  dungeon piece kit (A3). Waystones are a travel network (`sim/travel.h`).
- So **a station is a village in space**: the same people, the same standing, the same boards and shops, built from a
  piece kit in a sealed, airless setting.

## e.3 What is there

| Deck | What you find |
|---|---|
| **Docking ring** | 2 to 6 berths. Fly in seamlessly; a clamp takes your ship; a gangway joins your door to the station (a realm crossing). Docking is free. Refuelling costs coins |
| **Concourse** | Vendors (by station kind), the **quest board** (station jobs), a **cantina** (rumours: points of interest on nearby planets; crew to hire, later), a big system map on the wall |
| **Shipyard** | Ship parts and hull kits (prefab ships from blueprints), keel upgrades, a **refit bay** (dock in it to build on your ship with the shipyard's materials at a discount), repaint, full repair for a fee |
| **Suit workshop** | Suit pieces Mk2 and up (you bring the signature metal, the workshop does the rest), upgrades one Mk at a time, modules, socket fitting |
| **Storage** | A **station locker**: 54 slots shared by every station of the same faction. Rent a **cabin**: a bed that becomes a spawn point |
| **Med bay** | Your respawn point when you die anywhere in that system; clears radiation dose |
| **Fuel depot** | Buy fuel cells and jump cells; sell raw fuel |
| **Relay gate** | Fast travel to any other station of a faction that counts you as a Friend or better: costs coins or experience, like waystones |

## e.4 Station kinds and how they are generated

| Kind | Pieces | Berths | Services |
|---|---|---|---|
| Outpost | 6-10 | 2 | fuel, a small shop, a board, a med bay |
| Trade station | 12-20 | 4 | all of e.3 except the relay gate; one trade specialty (ships, suits, ores, food and medicine, computers and electronics) |
| Hub | 25-40 | 6 | everything, including the relay gate and two specialties |
| Derelict | 6-15 | 0-2 | none: a dungeon (A3) with drones, traps, a door computer to fix (g), loot and lore |

- **Built from a station piece kit:** a hub piece, ring modules, corridors, glass corridors, shafts and hangars, joined by
  the jigsaw piece system. Pieces are flagged *sealed*, so a station counts as pressurised without running the room test
  over the whole thing; only rooms a player breaks into are tested.
- **Crew:** townsfolk with station jobs (dockhand, quartermaster, shipwright, suit-smith, medic, cook, barkeep, guard)
  running the A1 day plan. They sleep in station quarters. A station keeps its own 20-minute day of lights dimming and
  brightening.
- **Placement:** each system: 60% have one station, 15% two; more near the galaxy's core; none in danger ring 5 (only
  derelicts). The **home system has one small waystation in home orbit**, visible from the *Wayfarer*'s window from the
  first minute as a moving light. It is reachable only after repair 7, and it gives the job that leads to repair 8.
- **The first version** places one hand-built waystation (data). The generator comes with stage 8 (h).

## e.5 Factions and the villages

Four factions, each with standing exactly like a village's (the same ladder: Stranger, Visitor, Friend, Trusted,
Honoured, Hero):

| Faction | Trade and character | Special |
|---|---|---|
| **Traders' League** | commerce, fuel, the relay gates | cheaper fuel, the gate network |
| **Miners' Union** | ores, refits, tools | keel upgrades, mining lasers |
| **Lantern Order** | scholars, maps, computers, lore | star charts, library discs (g), scanner modules |
| **Free Crews** | the frontier, combat jobs | turrets, pirate bounties, the far rings |

- Station jobs raise standing with that station's faction. Prices, the relay gate and the best parts follow standing.
- **Villages and stations are one people.** Station folk use the same looks, names and talk as townsfolk. A village's
  trader may tell you about the waystation; a station's cook may come from a village you know. Living worlds in other
  systems have villages built from the A2 kit in their own styles.
- **Currency:** gold coins, as in the villages, so the economy does not split.

## e.6 Data

- `data/space/stations.json`: kinds, decks, services, vendor tables, berth counts.
- `data/space/factions.json`: factions, specialties, standing perks.
- `data/space/jobs.json`: station job templates (deliver, salvage, hunt, survey a planet, scan a creature, escort,
  bounty).
- The station piece kit: in the village pieces' format (`data/villages/`).

## e.7 What it builds on

- `sim/villagers.h` and friends: quest boards, shops, standing (`vrep`), townsfolk.
- The A1 day plans, the A2 building kit, the A3 piece kit and build loop (RESEARCH_IDEAS).
- `gen/structures_jigsaw_village.cpp`: joining pieces.
- `sim/travel.h`: waystones → relay gates.
- `sim/places.h`: stations as places you find.
- Docking: the ship's realm crossing (d.3).

## e.8 Risks

- **Content volume:** vendors, jobs and pieces are a lot of data. Start with one waystation and three job types.
- **Townsfolk pathing** in narrow stations with doors and shafts.
- **Air:** treat station pieces as sealed; never flood-fill a whole station.
- **Economy:** coin prices must fit the village economy. Read the village shop tables before setting station prices.

---------------------------------------------------------------------------------------------------------------------

# f. Ships you build

## f.1 What the reference games do

- **Ships from part slots** (the voxel space game). Six size classes, from a one-seat drone to a capital ship. Each class
  has slots for parts: a chassis (health and room), an engine (low speed, space speed, acceleration, power use), a shield,
  a cargo hold, a battery, guns and missiles, a scanner, a loot magnet and warp charges. Each part comes in marks 1 to 5.
  The hull is a voxel model the player reshapes and repaints in a ship editor; its shape is for looks, the parts give the
  numbers.
- **A ship that is a little world** (the side-on space sandbox). Inside, you place anything: furniture, crafting stations,
  farms. The hull itself grows only by fixed templates as the ship's level rises. Hired crew give perks (a pilot adds
  speed, an engineer saves fuel), and there is a ship pet.
- **Building plans as plain lists** of "this block at this place, turned so" (first report, 2.5), so builds can be copied
  and printed.

## f.2 Keel, zone and commissioning

**The keel** is the ship's core block. Place one and an outline shows its **build zone**:

| Keel | Zone (wide × tall × long) | Most blocks | Made from / where |
|---|---|---|---|
| Mk1 | 16 × 12 × 32 | 3,000 | steel and the drive core's twin (the *Wayfarer* has one) |
| Mk2 | 24 × 16 × 48 | 6,000 | moonsilver; a shipyard |
| Mk3 | 32 × 20 × 64 | 12,000 | sunbrass; a shipyard |
| Mk4 | 48 × 24 × 96 | 24,000 | nebulite; a hub's shipyard |

**Two ways to build:**
1. **Build in the open, then commission.** Build the hull round the keel in the world, on the ground (a slipway: any flat
   spot) or at a station's refit berth. When it is ready, sit at the helm and choose *Commission*. Every block inside the
   zone joined to the keel lifts into a new ship realm, with its block entities (chests and their contents, signs, beds,
   machines). This is the moving-structures lift (`sim/moving.h`), but into a realm instead of a body.
2. **Build aboard.** Inside a ship you build as anywhere else. Placing a block outside the zone is refused with a
   message ("outside the hull zone: a bigger keel would allow it").

The *Wayfarer* is a Mk1 keel ship. Players may tear down its walls, rebuild it and grow it to its zone's edges, or swap
its keel for a bigger one at a shipyard.

**Decommission** sets a landed ship back into the world as blocks (and frees its realm).

## f.3 Required and optional parts

The helm's screen lists these with a tick or a cross, so nobody has to guess why a ship will not fly.

| Part | Rule | Notes |
|---|---|---|
| **Helm** | exactly one; more helms are co-pilot seats | seat, stick, throttle lever, two screens |
| **Thrusters** | lift thrust ≥ 1.2 × mass × gravity to take off from that world | small (40 t of thrust) and large (150 t); facing down lifts, facing back pushes |
| **Fuel tank** | at least one | 20 cells each |
| **Generator** | supply ≥ demand | burns fuel cells: 1 cell gives 600 power-seconds |
| **Batteries** | optional | store 2,000 power-seconds each |
| **Solar panels** | optional | outside the hull; output falls with distance from the sun (first report, 3.d.3) |
| **Life support** | needed for air in sealed rooms | Mk1 keeps 600 sealed cells fresh; Mk2 1,500 |
| **Gravity plate** | optional | covers a 9 × 9 floor area up to 6 blocks above; unpowered means weightless there |
| **Navigation core** | needed for cruise and jumps | one per ship |
| **Landing gear** | needed to land without damage | at least 3 legs |
| **Heat shield** | needed to enter air without damage | plates under the hull |
| **Teleporter** | optional | pad and console; one per ship |
| **Jump drive** | needed for jumps | fed with jump cells |
| **Airlock** | optional, sensible | two doors and a cycle button |
| **Sensors** | optional | a radar screen of nearby contacts |
| **Turret** | optional | a seat and a gun; manned or run by a computer (g) |
| **Fuel scoop** | optional | for skimming gas giants |

## f.4 Mass and flight

Every block has a mass, in tonnes, from a table by material:

| Material | Mass per block |
|---|---|
| cloth, wool, carpet | 0.05 t |
| wood, glass, hull glass | 0.1 t |
| light hull plate, moonsilver plate | 0.2 t, 0.12 t |
| armoured hull plate | 0.4 t |
| stone, brick, concrete | 0.6 t |
| metal blocks | 1.0 t |
| machines and ship parts | 0.5 to 2 t each (in data) |
| a full chest | +0.2 t (items are not weighed one by one) |

- **Acceleration** = thrust ÷ mass. **Turn rate** = (the helm's built-in gyro + any gyro blocks) ÷ mass.
- The helm screen shows mass, thrust-to-weight here, top speed, turn rate and range on the fuel aboard.
- The *Wayfarer*: about 600 blocks, **110 t**; four small thrusters, 160 t of thrust; thrust-to-weight 1.45 at home, 4.8
  on the Moon.
- Bigger ships are slower and thirstier, and have more room. Heavy stone castles in the sky are possible, but they need
  a lot of engines.
- Mass is kept as a running total: each block placed or broken aboard adds or takes its mass. No full recount.

## f.5 Running the ship by hand: panels, levers and screens

**Every panel is a use point.** Look at it and press use: your body steps up to it, hands on it (the real body, as at the
hands-on stations). On a **controller** the d-pad moves a highlight across the panel's buttons, A presses, B steps away.
With a **mouse** you click the buttons directly. Panel state lives in block entities on the host, so the whole crew sees
the same thing.

| System | Panels and parts | What you do |
|---|---|---|
| **Power** | generator (a hatch for cells, a start lever), batteries (glowing bars), the **breaker panel** (8 breakers: engines, life support, gravity, lights, teleporter, navigation, turrets and shields, computers) | Load cells; start the generator. When demand passes supply, the lowest-priority breakers trip: lights flicker, an alarm sounds. Shed load, then reset the breakers by hand |
| **Air** | life support unit (status lights), vents, **room gauges** (a small wall block: green, amber, red), airlock cycle buttons | Keep life support powered; watch gauges; cycle airlocks |
| **Engines** | throttle lever at the helm, thrust bars in engineering | Fly. Run engines above 90% for more than 60 s and they overheat: someone opens the vent valve |
| **Fuel** | fuel hatch, tank gauges, a valve on the fuel line | Load cells; close the valve to stop a leak after damage |
| **Damage** | the **damage board** (a screen showing the ship from above, broken cells in red), sparking system blocks | Patch hull holes with the **hull welder** (hold use on a gap: it fills with a patch plate, using scrap or metal from your bag). Fix a faulted system: hold use with a **wrench** for 3 s, or for big faults, a short timing press |
| **Doors and lights** | ordinary redstone: buttons, levers, lamps, doors | Wire them as you like; the breaker for lights cuts the power that lamps on the ship's circuit need |
| **Teleporter** | console with the live view | Pick a target, beam |
| **Navigation** | the nav table (the system drawn as a little round model above it), the cruise lever | Pick, engage |

**Faults are gentle.** About one fault per 10 minutes of flight, fewer while docked or landed; more after damage, and more
when systems run overloaded. A solo player can handle them. Each fault is one clear task: a tripped breaker, a sparking
coil, a stuck valve, a leak. No fault kills quickly; each one only stops its system until someone fixes it.

## f.6 Crew

- Everyone aboard is in the ship's realm and can walk anywhere. Up to **8 crew** aboard at once (a server setting).
- **Seats:** the helm (the pilot), co-pilot (sensors and navigation), engineer's seat (a view of power and faults),
  gunner (a turret). Nobody has to sit anywhere; jobs split themselves naturally in co-op.
- **Who may do what:** a ship has an owner and a crew list. Crew may fly, build and use everything. Visitors may walk
  about and use beds and chairs. The crew ship (the *Wayfarer*) belongs to everyone.
- **Hired crew** (later): from a station's cantina. A pilot (+10% speed), an engineer (fixes small faults alone), a medic
  (heals the crew slowly), a cook (meals that heal more). They are townsfolk with a ship's day plan.
- **Each player may own up to 3 ships**, and a world holds up to 16 (server settings).

## f.7 Blueprints

- At a shipyard, or at a **blueprint table** aboard, a ship can be saved as a plan: every block with its place and turn,
  a name, and the keel's Mk. Contents of chests are not saved.
- A shipyard prints a plan into a hull kit for its materials. A lost ship is not lost for good.
- Plans are plain text, so players can share them, and the station shipyards' prefab ships are plans in data.

## f.8 Data

- `data/space/ship_parts.json`: each part's mass, thrust, power use, capacity and Mk.
- `data/space/block_mass.json`: mass by material (from each block's sound or family).
- `data/space/keels.json`: keel tiers and zones.
- `data/space/blueprints/*.json`: prefab ships.

## f.9 What it builds on

- `sim/glue.h`, `sim/moving_piece.*`, `sim/moving.h`: collecting connected blocks and lifting them with their block
  entities (today at most 512 blocks into a body; here many thousands into a realm).
- `sim/machines.h`: power as a network of components sharing what their sources give (axles today; electric conduit here).
- `sim/redstone.*`: doors, lights, buttons, panel outputs.
- `sim/hands.h`: panel buttons as hit zones on the block.
- The use points of RESEARCH_IDEAS A1.2: stepping up to a panel.
- `sim/guns.cpp` and the projectile code: turrets.
- `sim/explosion.*`: hull damage.
- The sealed-room test (first report, 3.d.3): air aboard, recomputed only for the room that changed.

## f.10 Risks

- **Zone limits** against players' ambitions: start generous (Mk1 already 16 × 12 × 32).
- **The room test** after every edit: only redo the room the change touched, and cap it.
- **Griefing** on servers: the crew list and visitor rules.
- **Big ships drawn with a transform** cost more: a Mk4 ship can be 24,000 blocks. Mesh it like any chunks; they are
  chunks.
- **Saving many ship realms:** only ships with players near them tick; the rest are frozen and caught up.

---------------------------------------------------------------------------------------------------------------------

# g. Ship computers

## g.1 What is publicly known of the unreleased programmable-ship game

From its published design and its published computer specification, in our own words:
- Every ship was to carry **a small, invented 16-bit computer**. It had eight general registers, a program counter, a
  stack pointer kept in memory, a register for carries and overflow, and a register holding the address of an
  interrupt handler. Memory was 65,536 words of 16 bits.
- Its instruction set was compact, about three dozen operations: arithmetic (signed and unsigned), bit operations,
  shifts, **tests that skip the next instruction** when they fail (they could be chained), subroutine calls, interrupts
  and hardware queries.
- It ran at a slow, fixed speed (on the order of a hundred thousand instructions a second), so programs had to be thrifty.
- **Hardware plugged in on numbered slots.** A program asked how many devices were attached, then asked each one what it
  was (a 32-bit identity, a version and a maker), and talked to it by raising an interrupt with values in registers.
  Devices could interrupt the program in turn. A queue kept bursts of interrupts from being lost.
- The published devices included a **colour text monitor** (32 × 12 cells, each one word for a glyph and its colours,
  read straight out of main memory, with a font and palette the program could change), a **keyboard** (key events and
  interrupts), a **clock** (ticks at a rate the program set) and a **disk drive** (sectors of 512 words). A vector
  display, sensors and thrusters were planned.
- **The ship flew without code;** code made it better: autopilots, docking, sensor screens, door and power management,
  games on the cockpit screen.
- The specification was **published long before the game**. Players wrote assemblers, emulators, compilers and programs
  for it. The game itself was never finished.

**The lessons:** a tiny, slow, deterministic machine is cheap to run for many ships on one host. Players love making it
do things. The game must never *need* it. A published, simple specification builds a community.

## g.2 What fits DokuQuest

- The host already runs all redstone and nothing on guests (`sim/redstone.h`). A deterministic machine run only on the
  host fits that model exactly.
- **The on-screen keyboard already types into any ImGui text box** (`ui/osk.h`: letters, symbols, shift, cursor moves,
  done). So an editor built as an ImGui text box works on a controller with no extra work. What a controller still needs
  is a faster way to enter code than letter by letter.
- The game's 16 dye colours make a natural 16-colour palette; the UI font gives the glyphs.

## g.3 The Cog: our own machine

(Working name. Deliberately unlike the published machine: no general registers, two stacks, port registers, an event
queue with a sleep instruction, and our own encoding.)

**Shape:**
- 16-bit words.
- Memory: **4,096 words** (Cog Mk1), 8,192 (Mk2), 16,384 (Mk3, with a memory card).
- Two stacks inside the processor, not in memory: a **data stack** of 32 words and a **call stack** of 32 return addresses.
- No flags: comparisons push 1 or 0.
- Speed: Mk1 runs **1,000 instructions per game tick** (30,000 a second), Mk2 2,000, Mk3 4,000.

**Encoding:** every instruction is one word: a **4-bit group** and a **12-bit operand**.

| Group | Name | Operand | What it does |
|---|---|---|---|
| 0 | `LIT n` | 0 to 4,095 | push n |
| 1 | `OP k` | which operation | one of the operations below, which take nothing from the operand |
| 2 | `JMP a` | address | go to a |
| 3 | `JZ a` | address | pop; go to a if it was 0 |
| 4 | `JNZ a` | address | pop; go to a if it was not 0 |
| 5 | `CALL a` | address | push the return address on the call stack; go to a |
| 6 | `LD a` | address | push the word at a |
| 7 | `ST a` | address | pop into the word at a |
| 8 | `LDI n` | offset | pop an address; push the word at that address + n |
| 9 | `STI n` | offset | pop an address, then a value; store the value at address + n |
| 10 | `ADDI n` | −2,048 to 2,047 | add n to the top of the stack |
| 11 | `PICK n` | 0 to 31 | copy the item n down to the top |
| 12 | `IN pr` | port × 16 + register | push a device register |
| 13 | `OUT pr` | port × 16 + register | pop into a device register |
| 14 | `WAIT n` | ticks | sleep for n ticks; `WAIT 0` sleeps until an event arrives |
| 15 | (free) | | left for mods |

**The operations** (group 1): `NOP`, `ADD`, `SUB`, `MUL`, `DIV`, `MOD`, `SDIV`, `SMOD`, `NEG`, `AND`, `OR`, `XOR`, `NOT`,
`SHL`, `SHR`, `SAR`, `EQ`, `NE`, `LT`, `GT`, `ULT`, `UGT`, `DUP`, `DROP`, `SWAP`, `OVER`, `ROT`, `DEPTH`, `RET`, `JMPS`
(jump to the address on the stack), `CALLS`, `LIT16` (push the next word whole), `EVENT` (push the oldest event's port
and value; port 65,535 if there is none), `RND` (a number from the world seed and the tick: deterministic), `TICK` (the
tick count's low word), `HALT`, `BREAK` (stop for the debugger). 37 in all.

**Faults** halt the machine with a plain message on its screen and a blinking red light: stack too full or empty,
division by zero, an address past memory, an unknown operation.

**Events instead of interrupts.** Devices post events (port and value) into a queue of 16. A program sleeps with
`WAIT 0` and reads them with `EVENT`. One loop, no hidden jumps, easy to follow.

## g.4 Devices

Devices sit on **ports 1 to 15**. They join the computer by touching it or along a **data cable** block. Port 0 is the
processor itself. Every device answers register 0 with its kind and register 1 with its Mk.

| Device | Registers (from 2 up) |
|---|---|
| **Processor** (port 0) | instructions left this tick; memory size; tick low; tick high |
| **Screen** | cursor (0-639); write a character (the cursor moves on); colour (text + background × 16); clear; map (0 = off, else the screen shows 640 words of memory from that address: character, text colour, background colour); scroll by n lines. **40 × 16 cells**, the game's 16 dye colours, the UI font plus 32 ship glyphs |
| **Keyboard** | next key (0 = none); keys waiting. An event per key. Letters as their character codes; arrows 1-4; erase 8; enter 10; escape 27. **On a controller, seated at the console while it runs: the d-pad sends arrows, A enter, B escape, X space.** So a game written for the screen is playable on a pad |
| **Clock** | event period in ticks (0 = off); universal time in minutes; time of day × 1,000; day of the year |
| **Ship bus** | fuel %; power %; air % (worst room); hull %; speed; mass; breakers (a bit each, read and write); lights; door by tag (open or shut); alarm; throttle (only while nobody holds the lever); faults (a bit per system) |
| **Navigation** | heading; pitch; choose target n; its bearing; its distance; its kind; how many targets; docked; height above ground |
| **Sensors** | how many contacts; choose contact n; its bearing; distance; kind (rock, ship, creature, station, wreck); size |
| **Redstone port** | signal in, one register per face (0-15); signal out, one register per face. **The bridge to everything DokuQuest already has**: lamps, pistons, doors, hoppers, machines. So the Cog is also a base computer at home |
| **Disc drive** | block (0-3); read a block into memory at an address; write a block from memory; disc present |
| **Speaker** | pitch (0-24, as note blocks); instrument (the note block instruments); play (volume) |
| **Radio** | channel (0-255); send a word; next word received; words waiting. An event per word. Range 256 blocks in a realm; a ship's antenna reaches its whole bubble |
| **Printer** | write a character; new line; finish the page: it is written into a book and quill in the printer's slot |

## g.5 The editor, on a keyboard and on a controller

- **Sit at the console** (a use point). Its screen shows the running program.
- **Open the editor** (a key, or the View button on a pad): an overlay styled like the game's screens with:
  - a code box (an ImGui text box);
  - a message line for errors ("line 12: no label called *loop*");
  - the stack and a memory view;
  - buttons: *Assemble and run*, *Stop*, *Step*, *Save to disc*, *Load from disc*.
- **On a PC** you type.
- **On a controller,** the on-screen keyboard comes up by itself in the code box, as for every text box. On top of that:
  - **The word palette.** Hold LT for a grid of every operation, every label in the program and every register of the
    attached devices by name (`screen.char`, `kb.key`, `ship.fuel`). Move with the stick, A inserts the word. This is
    several times faster than spelling words out.
  - LB and RB move the cursor a word at a time.
  - **Snippets:** a page of ready-made pieces (a main loop, print a text, read a key, wait for an event, a counter).
- **The assembler:** labels end with a colon; comments start with `;`; numbers in decimal or hex (`0x1F`); `.word`, `.text
  "..."` (one character per word), `.const NAME value`; device register names come from the attached devices.

**An example** (our own):

```
; write a greeting on the screen
start:  LIT 0
        OUT screen.clear      ; any write clears the screen
        LIT msg               ; the address of the text
next:   DUP
        LDI 0                 ; the character at that address
        DUP
        JZ done               ; a 0 ends the text
        OUT screen.char       ; write it; the cursor moves on
        ADDI 1                ; the next address
        JMP next
done:   DROP
        DROP
        HALT
msg:    .text "HELLO, CREW"
        .word 0
```

**Later, a word language.** A tiny language of words (define a word, use it; `if`, `else`, `then`; `begin`, `until`)
that compiles to the same machine. Mods can add other languages that compile to the Cog.

## g.6 Programs as items: discs

- **Data discs** hold 1,024 words (4 blocks of 256) and up to 4 KB of source text, so shared programs stay readable.
  Written at a console; copied at a **disc writer**; labelled at an anvil like any item.
- The console itself keeps its source (up to 16 KB) and its memory and processor state in its block entity, compressed.
- **Library discs** turn up in derelicts and observatories, and the Lantern Order sells them: an autopilot to a beacon,
  a landing helper that holds the descent speed, an airlock cycler, a star clock, a fuel monitor, a small game.
- **Derelict door computers** are a puzzle kind for the dungeon kit (A3.10): the door's program has two wrong lines; read
  it, fix it, and the door opens.

## g.7 Multiplayer

- **The host runs every Cog.** Guests never run player code.
- **Screens** send only their changed cells, at most 10 times a second, to players within 32 blocks or seated at the
  console.
- **Keys** a guest presses at a console go to the host as actions.
- **Editing:** one editor at a time per console (others see "being edited by ..."). The source goes to the host when
  *Assemble and run* is pressed; the host assembles and runs it and sends back the errors.
- **Determinism:** no real clock; random numbers come from the seed and the tick. The same inputs give the same run.

## g.8 Safety limits

- Each Cog gets its Mk's instructions per tick. A **world budget of 60,000 instructions per tick** is shared fairly: when
  computers want more, each gets its share and runs slower, never the game.
- At most **64 running computers** per world (a server setting).
- No files, no network, no system access. Memory is capped by Mk.
- **Output limits:** a redstone output changes at most once per redstone tick; ship controls the Cog writes are ignored
  while a player holds them; a door can be cycled at most once a second.
- Computers stop when the ship's *computers* breaker is off, and have a power button of their own.
- A server rule `computers`: `on`, `off` or `creative only`.

## g.9 Data and code

- `data/space/cog.json`: the operation table and names (so the assembler, debugger and mods share one list), the
  device kinds and their register names, the glyph table.
- `sim/cog.*` (new, in dqcore): the machine and its devices. `ui/cog_editor.cpp` (new): the editor and word palette.
- Builds on `ui/osk.*`, the redstone system, the ship bus (f), block entities, the signs' text drawing for the screen.

## g.10 Risks

- **Niche.** Build it after ships exist (h). Keep it small.
- **Screen drawing** per console: render the 40 × 16 cells into a small texture only when cells change.
- **Abuse on servers:** the budgets, the computer cap and the server rule.

---------------------------------------------------------------------------------------------------------------------

# h. The order to build it in

## h.1 Before space, and what is done

- **The real home sky** (first report 3.c): **done** in this branch (`sim/celestial.*`). Stage 6 builds on it.
- **The start aboard** (stage 1 below): **under way** (`gen/ship_realm.cpp`, `REALM_SHIP`, the pad and the beacon).
- **The hollow crystal** (first report 3.b, small): needed by repair 7 (stage 5).
- **The Skylands out** (3.a, medium to large): can go any time; the shattered-world generator inherits the island code.
- The owner's order: towns and dungeons first. Stations (stage 8) and debris sites (stage 2) reuse their piece kits, so
  doing towns and dungeons first helps space.

## h.2 The stages

Each stage is playable and shippable on its own. Sessions are rough.

| Stage | What the player gets | Size | Sessions | Needs |
|---|---|---|---|---|
| **1. The stranded start** (under way) | Wake aboard the crew ship (the scout ship in `REALM_SHIP`, in a still orbit, the planet in the window); the breaker panel; the damage report screen; the teleporter with charge-and-stream beaming; the ship's beacon; the beam site near a village; the start-aboard world option; the derelict for old worlds | large | 4-5 | side realms, portal crossing |
| **2. Repairs on the home world** | Six debris sites with salvage crates and scrap; the fabricator; repairs 1, 2 and 4 (lights and spawn, beam pads and free beaming, the cargo pad) | medium | 3 | stage 1, the piece kit |
| **3. Suits, air and sealed rooms** | The three suit slots and the pack in the cape slot; the Mk1 suit and modules; the five hazards; exposure, dose, air; the room test; life support, airlocks, air canisters; the HUD gauges, suit page and wheel; the Mk1 jetpack; repair 3 (the vented rear rooms). At home: the helmet's air underwater, the Ember Depths' heat | medium-large | 4 | stage 1 |
| **4. Fuel from the deep** | Deep crude and ember oil; the refinery; fuel cells; the fuel hatch; repairs 5 and 6 | small-medium | 2 | stage 2 |
| **5. Flight over the home world** | The ship drawn with a transform; the helm, start-up and throttle; take-off, low flight, landing anywhere, grid snap; walking out through the hull; the edge of space and back; repair 7 | large | 6-8 | stages 1, 4; the hollow crystal |
| **6. Orbit, cruise, the Moon and the waystation** | The system's space bubbles; the edge crossing to orbit; planet balls; cruise; the Moon realm (first report 3.d.2) with low gravity, frost fuel, moonsilver; the Mk2 suit; a hand-built waystation | large | 8-10 | stage 5; the real sky (done) |
| **7. Ships you build** | The keel and zone; commissioning; mass and thrust; the parts check; the power network and breakers; faults and repairs; the damage board; blueprints | large | 6 | stage 5 |
| **8. Stations and factions** | The station piece kit and generator; vendors, shipyard, suit workshop, lockers, med bay, relay gates; four factions with standing; station jobs | large | 6 | stage 6; towns and dungeons |
| **9. The rest of the home system** | Rust, Halo, Brimstone, Glass, Cinder, Veil, the Belt; the resource ladder to tier 8; suits Mk3-4; the creature kits; repair 8, the jump coil | large (mostly data) | 8+ | stages 6, 7 |
| **10. Other systems** | The galaxy on demand (first report 3.e), jumps, danger rings, the H4-H5 worlds, voidglass and starheart, Mk5 | large | 6 | stage 9 |
| **11. Ship computers** | The Cog, its devices, the console, the editor and word palette, discs, library discs, derelict door puzzles | medium | 4 | stage 7 |
| **12. Space hazards and combat** | Asteroid fields, flares, ion storms, pirates, turrets, void rays and rock mites | medium | 3 | stage 6 |

## h.3 The first three, in one line each

1. **The stranded start:** the player wakes aboard a broken ship in orbit, restores power by hand, and beams down to the
   home world and back up, with the beam's charge hiding the streaming.
2. **Repairs on the home world:** debris sites scattered over the land hold the ship's lost parts, and the first repairs
   (lights and spawn, free beaming and beam pads, the cargo pad) give the existing game a goal.
3. **Suits, air and sealed rooms:** the second gear layer with its five hazards, the jetpack in the cape slot, and the
   room test that makes the ship's vented rear rooms the first place a suit is needed.

## h.4 Risks across the whole plan

- **Stage 5 is the hinge.** If drawing a ship realm inside another realm proves too slow or too fiddly, fall back to
  "the ship flies, but only between bubbles, and you land by beaming", the side-on sandbox's way. Stages 1 to 4 and 6 to
  12 still work. Prototype the two-realm drawing early, alongside stage 1.
- **Scope.** Each stage must stay playable alone, so the project can pause after any of them.
- **Saves:** every new thing is a new key or a new realm; nothing existing is removed except the Skylands (first report,
  3.a, with its migration).
- **Android:** every stage is checked on the GLES path; the outside view from inside a ship is the costly part.
