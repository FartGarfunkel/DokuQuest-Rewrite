# Space for DokuQuest: a design-research report

Asked for on 2026-11-30 (docs/PLAN_TOWNS_DUNGEONS_SPACE.md): take the Skylands out of the game, make the Pocket Key from
something else, and then add space: "near infinite universes, solar systems that orbit their sun, and the day night cycles
are real via their orbit."

This report has four parts:
1. How DokuQuest is built today, and what a space system has to live with.
2. What the reference games do, described in our own words as mechanics. No game is named.
3. A concrete proposal for DokuQuest in stages. Each stage can be built on its own.
4. The first five steps.

Every number in part 3 is ours: worked out for this game and not taken from any other. Where part 2 talks about the
reference games, it describes how a thing works and leaves out their figures.

Sizes used below:
- **small**: a session or two of work, a few files.
- **medium**: several sessions; a new system or a big change to one.
- **large**: a branch of its own; many systems touched, or a whole new kind of place.

---------------------------------------------------------------------------------------------------------------------

## Contents

1. How DokuQuest is built today
   - 1.1 The stacked column
   - 1.2 Side realms
   - 1.3 Generators
   - 1.4 Saves
   - 1.5 The far view
   - 1.6 The clock, the sky and the seasons today
   - 1.7 Bodies, air and heat
   - 1.8 Things that move, machines and redstone
   - 1.9 Multiplayer
   - 1.10 What the Skylands are today, and what leans on them
   - 1.11 The constraints, in one list
2. What the reference games do
   - 2.1 Galaxies, universes and seeds
   - 2.2 Planets
   - 2.3 Orbits, days and the sky
   - 2.4 Travel
   - 2.5 Ships and bases
   - 2.6 Off-world resources and progression
   - 2.7 Survival off-world
   - 2.8 Creatures, aliens, stations, wrecks and events
   - 2.9 Multiplayer in space
   - 2.10 The ship computer you program yourself
3. The proposal for DokuQuest
   - 3.0 Principles for every stage
   - 3.a Taking the Skylands out
   - 3.b A new resource for the Pocket Key
   - 3.c The home system's sky
   - 3.d Leaving the planet
   - 3.e Other systems on demand
   - 3.f Ship computers you program (optional, late)
   - 3.g The stages at a glance
4. The first five steps

---------------------------------------------------------------------------------------------------------------------

# 1. How DokuQuest is built today

This part covers only what a space system touches. File names are given so a later session can find each piece.

## 1.1 The stacked column

- The main world is one seamless column of 256-tall bands (`src/world/dims.h`). Every band is one "dimension" with its
  own generator, sky, weather and creatures. There are no loading screens between them.
- **Layout 1** (every world made before the deep world) has four bands: the End (y 0-255), the Nether / Ember Depths
  (256-511), the Overworld (512-767) and the Skylands (768-1023).
- **Layout 2** (the deep world, `docs/WORLD_DEPTH.md`) stacks: the End, the Nether, one to four Underworld bands, the
  Overworld, **two bands of open sky** (`DIM_SKY1`, `DIM_SKY2`), then the Skylands at the top.
- `dimOfY`, `dimBase`, `landOf` and `skyLandOf` map a global y to its band, and say whose land and sky it is. The open
  sky bands count as the Overworld's sky and weather.
- x and z are unbounded integers. **The world is flat and endless sideways.** Nothing wraps round, and there is no
  latitude.
- `WORLD_H` is the column's height (1024 in layout 1, more in layout 2). Global y is never negative.

What this means for space: the home planet *is* the column. It is flat and endless, so its sky can be "real" without the
ground being a ball. The top of the column is the natural edge of space.

## 1.2 Side realms

- Other places are separate `World` objects called realms (`Level::world(realm)` in `src/sim/level.cpp`): the pocket
  dimension (`REALM_POCKET`), his realm (`REALM_HIS`) and the Drift (`REALM_DRIFT`).
- A realm is one 256-tall band, stored as if it were the Overworld band. It has its own generator set, made from the
  world seed plus `realm * 1013`, and picked by a world-type string ("pocket", "realm", "drift").
- Each realm saves into its own folder, `realm<N>/`.
- Every entity carries a `realm`. Portals (`src/sim/portals.cpp`) are seamless and show a live window into the other side
  (`src/render/portal_view.cpp`). The Drift's portal places its far end on "the nearest land eight times as far out".
- The sky of a side realm is a fixed set of colours, chosen by realm in `baseEnv()` (`src/render/sky.cpp`).

What this means for space: **every moon and planet can be a realm.** The machinery already exists: a realm id, a
generator picked by a type string, a save folder, a per-realm sky, entities tagged with their realm, and seamless travel
between realms.

## 1.3 Generators

- `DimGenerator` (`src/gen/generator.h`) fills a 16×256×16 chunk in band-local y. It answers `sample()` (a cheap column
  estimate for the far view) and `populate()` (decorations that need neighbours). Generators run on worker threads and
  must be thread-safe.
- `WorldGen::registerType(name, factory)` adds a world type. Mods can add types too.
- Generation is versioned: `genVersion` is 28 today and old saves keep theirs. The layout is chosen when a world is made.
- There is a lot to reuse: the Overworld's land biomes and surface rules, rock layers, carvers, the painted Nether lands,
  the End's lands, trees grown by species, and structures (`structures_far.cpp` places far structures by band).

What this means for space: a planet's generator can be an existing generator fed different numbers and block palettes.
It does not need to be written from nothing.

## 1.4 Saves

- Region files hold 32×32 chunks of one band each (`<world>/region/d<dim>/r.<rx>.<rz>.dqr`, `src/world/region.h`).
- **Only chunks the player changed are stored.** Untouched ones are made again from the seed.
- Each chunk stores block *keys* in a palette, so adding or removing blocks never breaks a save.
- `Chunk::placed` marks the cells a player placed. It is saved with the chunk.
- `LevelInfo::data` is a free JSON store for global state (portal links, maps, towns...). `LevelInfo::rules` holds the
  game rules.

What this means for space: a near-infinite universe costs nothing on disk until someone builds in it. Removing the
Skylands' blocks will not break old saves, because a missing key can be mapped to a replacement when the palette loads.

## 1.5 The far view

- `src/render/distant.*` draws land past the loaded chunks as coarser and coarser voxels, out to `farTerrain` (up to
  16,384 blocks). It is built on workers from `DimGenerator::sample()` and from summaries of saved chunks.
- There is **one quadtree per band of the main world**. From the Overworld you see the Skylands' islands overhead.
- The far view is only on in the main realm (`f.cam.realm == REALM_MAIN` in `distant.cpp`). Side realms get none.

What this means for space: a moon or planet will look small and foggy until the far view works in side realms. That is a
real piece of work in stage 3.d. Rising out of the column, the far view is also what shows the land falling away.

## 1.6 The clock, the sky and the seasons today

- `DAY_LEN` is 1200 seconds (`src/sim/level.h`). `LevelInfo::time` is the seconds into the day, and `LevelInfo::day`
  counts days.
- `Level::dayFraction()` is `time / DAY_LEN`. `isNight()` is "fraction between 0.5 and 0.95".
- `advanceDayTime()` (`src/sim/rules.cpp`) runs the clock at the speed set by the rules `dayMinutes` and
  `nightMinutes`. Sleeping skips to morning and `advanceSimClock` catches the world up (`src/sim/catchup.h`).
- `daylight()` is a smoothstep of `sin(fraction × 2π)`.
- In the sky (`baseEnv()` in `src/render/sky.cpp`, and `assets/shaders/sky.glsl`):
  - The sun goes round one fixed tilted circle every day. Its direction is `normalize(cos a, sin a, 0.25)`, the same on
    every day of the year.
  - **The moon is always drawn exactly opposite the sun.** So it is never up by day, and it can never pass in front of
    the sun.
  - The moon's phase is `day % 8`, so it jumps once a day.
  - The stars are a fixed hashed pattern in the shader. They fade with daylight and twinkle, but **never turn**.
  - The Nether, the Skylands, the End, the pocket, his realm and the Drift each have fixed sky colours. The Drift has its
    own sun.
- Seasons are an optional rule (`seasonPhase()` in `src/sim/weather.cpp`): 7 days per season, a 28-day year. They
  change weather and snow only. The sun's path does not change.
- Many systems read the clock: villagers' schedules, spawning, weather, the clock and rotary calendar items, Halloween
  (the harvest moon at phase 0), the End's turning sky, wind, and the server view.

What this means for space: the clock is one number for the whole world, which is good. The sun, moon and stars are
hand-placed rather than computed, so "real" day and night means replacing *how the sky is computed*, not the clock.

## 1.7 Bodies, air and heat

- Gravity is one constant: `GRAVITY = 28` blocks/s², with `JUMP_V = 8.6` (`src/sim/player.h`). A jump is about 1.3
  blocks high.
- Breath: `AIR_MAX = 15` seconds (ten bubbles), used underwater.
- Heat damage comes from hot blocks (`c.hot` in `src/sim/controller.cpp`). There is acid damage (`acidT`) and burning.
  Items carry a heat in °C (`src/sim/heat.h`). Creatures feel cold or heat in places. **There is no body temperature for
  the player**, and no air pressure.
- No hunger, ever: rest heals 1 HP every 4 s, and food heals.

## 1.8 Things that move, machines and redstone

- Vehicles (`src/sim/vehicles.h`): minecarts, rowboats, sailboats and **a sailing ship whose deck carries the people
  standing on it**. The vehicle is simulated on the host, and the rider's input reaches it.
- Moving structures (`src/sim/moving.h`): a hinge or slider lifts its glued piece of blocks out of the world into a
  moving body, including chest contents and signs. It moves the body smoothly and sets it back as blocks. Physics can
  stand on the body.
- Machines (`src/sim/machines.h`): windmills and waterwheels turn axles. Joined machines share the power.
- Redstone, hoppers and containers (`src/sim/redstone.*`).

What this means for space: a rocket is a vehicle, and a ship built from blocks is a moving body that does not set itself
back down. A ship computer can talk to the world through redstone.

## 1.9 Multiplayer

- The host simulates everything and players are guests (`src/net/`). Block changes travel tagged with their realm (`rl`).
- Each player streams the chunks round them in their own realm (`LevelNet::streamAnchors(realm)`).
- Time, day, weather and rules go out in one message (`server_sync.cpp`).
- The host already runs several realms at once when players are in different places, such as the main world and the
  pocket.

What this means for space: anything that is a pure function of seed + time costs no network traffic. That includes the
planets' positions, the sky, eclipses and seasons. Every body a player stands on is another realm for the host to run.

## 1.10 What the Skylands are today, and what leans on them

The Skylands reach into **66 source files**. The main pieces:

- **The band.** Its generator is `gen/skylands.cpp` and `gen/skylands_isles.cpp`. Its structures are
  `gen/structures_skylands.cpp`, plus far structures in `structures_far.cpp`: the Sky Temple, a Cloud Shrine, a
  Skyship, a Moa Nest and a Floating Sanctum.
- **How you get there.** There is a Sky portal (`PortalKind::Sky`). You can also fly up, and the cloud bank between the
  bands gives updrafts (`sim/seamless.cpp`). Elytra work there (`sim/elytra.cpp`).
- **Its look and sound.** A periwinkle sky and lavender fog (`render/sky.cpp`), clouds (`render/clouds*.cpp`), the far
  view showing the islands from below, and ambience and music.
- **Creatures.** Aerbunny, moa, phyg, flying cow, sheepuff, whirlwind, aerwhale, slider, sentry, zephyr, swets, the
  aechor plant, and the valkyries and their queen.
- **Materials and items (about 86).** Blocks: skystone, holystone, quicksoil, icestone, skyroot, clouds, amber, and the
  ores. Tools and armour in two tiers: `zanite` (tier 3, just past iron) and `gravitite` (tier 4, diamond level). Also
  ambrosium shards (food that heals), amber gems, the sky crystal (`skyland_crystal`, also a tier-3 material for mixed
  tools), cloudberries, the valkyrie lance, spawn eggs, a lore page, and a music disc.
- **Recipes that need sky crystal.** Only three: the **Pocket Key**, the **ender chest** and the **end crystal**.
  Zanite and gravitite each feed about 29 recipes.
- **Other uses.** Zanite gives "+4% critical chance" as a spell trinket (`sim/spell_items.cpp`). There is an
  achievement ("sky"), a first-visit message, help-book pages, and armour skins (`assets/armor3d.cpp`,
  `pack_armor.cpp`).

What it gives the player's progress today:
- A tier-3 gem toolset and a tier-4 plate toolset. These are side-steps beside iron and diamond, not steps that anything
  else needs.
- A healing snack.
- The crystal for the Pocket Key.
- A boss temple with an epic weapon.
- A place to go "up".

Nothing in the main tool ladder (iron 3, diamond 4, mithril 5, adamantite 6) depends on it. **That makes it safe to
remove.**

## 1.11 The constraints, in one list

1. **The home planet is the column.** It stays flat, endless and stacked. The space sky is drawn over it. It is not
   turned into a ball.
2. **Each band and each realm is 256 tall.** A moon or planet that is its own realm has 256 blocks of height to work
   with, like the Overworld band.
3. **Side realms are separate Worlds.** They have their own generator, save folder, sky and entities. A body is a realm.
4. **Saves are by chunk, and only edited chunks are stored.** Untouched planets cost nothing. Removing blocks is
   handled by remapping keys.
5. **The far view only works in the main realm today.** Bodies need it, or they will look poor.
6. **The clock is one number for the world.** All of space must come from it, so multiplayer stays in step for free.
   Sleeping skips that clock for everyone.
7. **No loading screens.** Every crossing must be seamless or disguised as part of the journey: the launch, the
   re-entry, a warp tunnel.
8. **Multiplayer:** every occupied body is another realm the host must simulate.
9. **House rules:** no hunger, no phantoms, low-poly creatures, procedural items, sounds made on the fly, and never
   name another game.

---------------------------------------------------------------------------------------------------------------------

# 2. What the reference games do

The folders hold sixteen games. Six had something to say about space or the sky:
- a voxel space game with ships;
- a planet-hopping survival game on small round planets;
- a side-on space sandbox with a near-endless galaxy;
- a survival game with a true calendar and sky;
- a side-on adventure game with sky events;
- a voxel adventure game with many worlds.

Several more gave one useful idea each. Below, each idea is described as a mechanic, in our own words, with none of
their numbers.

## 2.1 Galaxies, universes and seeds

**Made on demand from coordinates.** The side-on sandbox does it like this:
- Its universe is a huge integer grid. It is cut into square chunks of grid cells.
- When a chunk is first needed, a random generator seeded from the chunk's own index decides which cells hold a star.
  It places a few systems per chunk.
- Each system's bodies come from a further random stream seeded from that system's address.
- Each planet gets its own 64-bit seed, from which everything about it is derived.
- Nothing about a system is stored except what players changed. The server keeps a cache of made chunks only to save
  time.

**Regions decide difficulty, not single stars.** A slow, low-frequency noise over the galaxy map is cut into bands.
Each band sets one star kind, and the star kind sets which tier of planets orbit it. So danger comes in large regions
you travel through. One band of the noise means "nothing here", which gives empty voids between regions.

**A fixed, hand-baked galaxy.** The voxel space game ships its galaxy as a small table:
- a fixed list of stars grouped into clusters;
- each star has a seed, a position, a "lawlessness" value, a "corruption" value and a tech-level range;
- each has one to a handful of planets with orbit distances.

Clusters are ordered by tech level, which is that game's progression map. Jump routes between stars are worked out
from the table. The lesson: a seed-made galaxy still needs a **difficulty map laid over it**, or progress has no shape.

**Planet templates plus a seed.** The voxel space game has only a small number of planet *templates*. A template is a
generator setup: noise layers, a biome set, an ore table, temperature rules, an atmosphere kind, a meteor-shower rate
and a difficulty. Its far larger number of planets are each "one template + one seed". So a few hand-tuned templates go
a long way.

**A small, fixed home system** (the planet-hopping game). There is one sun and a handful of planets, two of them with a
moon. Each has its own fixed seed, and custom games may change the seed and the weight of each biome. Every body sits in
one shared play space, spaced out along a line, with the sun as a single far-off light.

**Names.** Planet and star names are joined from syllable lists (prefix, middle, suffix). Planets get numerals by their
place in the system, and moons get letters.

**The starting system is chosen, not lucky.** One game searches near the origin for a gentle, small, living planet
whose system also has two other easy kinds of world. So the first steps into space are always fair.

**Constellations made from the stars.** Lines are drawn between bright stars of each chunk, only for the map, so the
galaxy map has shapes to remember.

## 2.2 Planets

**Shape.** There are three answers.
- **A flat world that wraps sideways** (the side-on sandbox). Walk far enough east and you are back where you started.
  A force field closes the top. The world's width depends on the planet's size class.
- **A square map that wraps both ways and is drawn as a ball from space** (the voxel space game). Its noise is made
  tileable, so the edges meet. Temperature drops toward the "poles" of the map and rises at its "equator", so climate
  bands exist even on a wrapped square.
- **Small true spheres** (the planet-hopping game). The planets are small enough that you see the curve from the
  ground. The terrain is deformable voxels on a ball, and gravity points to the centre. This is the most beautiful
  answer and also the costliest. It would mean rewriting how DokuQuest stores land.
  - Each ball is a tree of voxel cells that grows finer near the viewer.
  - Each has a hollow cavity at its core that you can dig down to.
  - Its land is stacked in layers: surface biomes, then crust, mantle and core, with caves cut through.
  - Resources, hazards and places appear when a given level of detail is first made.
  - Tools for building on a ball: a digging attachment that follows the curve of the ground, and a block that snaps the
    ground flat to a grid.

**Layers and biomes per planet.** The side-on sandbox stacks layers from top to bottom: space, air, surface, under the
surface, several underground layers, and a core. Each layer has one main biome and a few secondary ones, and dungeons
are spaced evenly round the world. The voxel space game makes each planet *type* (barren, crystal, earth-like, majestic,
ocean, scorched, mushroom, slime, alien) a **re-skin of one shared climate grid**. That grid is arctic, taiga, temperate,
savanna, desert and tropical, crossed with plains, hills, mountains and lakes. So "a crystal planet's desert hills" is
the same land shape as "an earth planet's desert hills" with other blocks, plants and creatures.

**Ores per planet type.** In the voxel space game each planet type has its own short ore list, by depth band. No single
planet has everything, so you must visit several kinds. In the side-on sandbox each danger tier of planet has one
"signature" metal, and the next tier's tools need it.

**Air, gravity and hazards.**
- Every planet has a gravity value. Moons are light, and asteroid fields and space are weightless.
- Some worlds are airless.
- Each danger tier brings one hazard: radiation, cold, heat, or no air. Each hazard is answered by one piece of gear.
- The gear is a chain. Each new piece is made from the last and keeps all the old protections, so the hazards become a
  ladder.
- Weather is a weighted pool per biome: clear, rain, storm, dust storm, meteor shower. Each fades in and out.
- The voxel space game rolls meteor showers per planet and sets an "alien level" that controls how hostile the life is.

**A card for every planet** (the planet-hopping game). The map shows each world's card:
- how thick its air is;
- how strong its sunlight and its wind are, which decides which power works there;
- its main ores;
- the gases in its air, which a condenser can draw out as resources;
- a difficulty.

The hardest world has no ores at all, only rare gases, and treacherous land. Its hazards are mostly **plants**, not
animals: things that pop, spike, spit, lash, bounce and lob. Each planet has a few surface biomes with names that fit it:
dunes and fissures on the dry world, glaciers and ice shards on the cold one, craters and flats on the moons.

**A blight to clean.** The voxel space game scatters sources of a spreading blight over its planets. You find and
destroy them, or purify them with a special tool. A cleared planet counts toward progress and changes state. It gives a
planet a goal beyond mining.

## 2.3 Orbits, days and the sky

**Orbits from the clock, never stored.** In the side-on sandbox:
- each body's place on its orbit comes from the shared universe clock, a seeded starting angle and a seeded direction;
- the speed falls off with distance, so outer bodies are slower, as in real orbits;
- all clients agree without being sent anything.

**Day length per planet.** Each planet rolls its own day length from its seed. The time of day is the universe clock
modulo that length. The day is split into night, morning, day and evening, with long blends between the biome's sky
colours. The star field turns with the time of day.

**What a moon's sky shows.** From a moon, the parent planet hangs large in the sky, and sibling moons smaller. From orbit,
the planet below is drawn from its own biome textures.

**Spin without orbits** (the planet-hopping game).
- Its planets do **not** go round the sun. Each body only spins, and the sun's direction is worked out relative to the
  body you stand on. So each world has its own day length, and the moons have the longest days.
- The star backdrop turns on its own slow clock.
- What you see in the sky is not the real planet but a **stand-in**: a light, simple model with shells of cloud and air.
  A transform maps each real body to its stand-in. You click the stand-ins in orbit to choose where to go.
- Each planet has its own day and night sky colours, its own fog by day, by night and underground, and a halo round the
  sun in the fog.
- Custom games can set the time of day, stretch the day, and tilt the sun's path.

The lesson: real orbits are not needed for a good sky, but a per-body day and a stand-in model in the sky are.

**A real sun and moon** (the calendar game). This is the best model in the folders.
- **Latitude** comes from the north-south coordinate. A triangle wave runs between the poles, so walking far north
  really changes the climate and the day.
- **The sun** uses the textbook solar formula: axial tilt, then the declination for the day of the year, then the hour
  angle for the time of day. So summer days are long, winter days are short, and near the poles the sun stays low.
- **The moon** follows a simplified real lunar orbit with an inclined plane, sped up so a game year holds many lunar
  cycles. Its sky position goes through the same latitude maths as the sun.
- **The moon's phase** is simply the angle between the moon and the sun. Its brightness and apparent size follow the
  phase, and a slow noise now and then makes a big "supermoon".
- **Eclipses happen on their own**, because the sun and moon are both computed. When their directions come close,
  daylight dims in step with how close they are.
- **The stars** are a cube map turned by the sidereal angle: one extra turn a year compared with the sun, round an axis
  tilted by latitude. The night sky changes with the seasons.
- **Air temperature** adds a seasonal swing that grows with latitude, a daily swing that shrinks with rain, and noise.

**Cheap moving planets** (the voxel adventure game with many worlds). Its sky is layers of billboards. Each sky object
has:
- a starting height and compass bearing;
- an orbit plane tilted on three axes;
- a size and a colour;
- a "cycles per day" number.

It shows a sun, a big moon and a scatter of small moons that cross the sky at different speeds on different tilts. It is
not physics, but it reads as a sky full of worlds.

**Sky looks as data** (the many-worlds game). Each weather is a file of colour curves keyed by hour: sky top, sky
bottom, sunset, fog, sun, sun glow, moon and moon glow, plus the sun's and moon's sizes and a texture for each moon phase.
The number of moon phases is a setting, and a "phase changed" event lets spawners react.

**A physically based atmosphere** (the voxel space game). It uses a precomputed light-scattering sky with a ground
radius and a top-of-air radius. Seen from the ground it is a blue sky with red sunsets. Seen from space it is a thin
glowing shell round the planet.

## 2.4 Travel

**A ship you live in** (the side-on sandbox).
- The ship is a small world of its own that goes with the player between servers.
- Moving between planets of one system is free and quick on a system map.
- Jumping between systems costs a flat amount of fuel and passes a short wait in a tunnel.
- Fuel comes from an ore found on moons, or better, from refined radioactive rods.
- You "beam" down to the planet you orbit and back up. Some places only let you beam to the surface; stations and wrecks
  let you appear anywhere.
- The navigation console zooms from galaxy to system. It scans planets for danger, weather and hazards, and keeps named
  bookmarks.

**Three speeds** (the voxel space game). Ships have one speed for flying low over a planet, one for flying in space, and
a far higher cruise speed between planets. Warp between stars uses up one consumable charge per jump and follows a
route through neighbouring stars. The game switches between a "planet mode" and a "space mode", and short camera sequences cover each
switch. Landing beacons and quick-travel points let you come back to a base. You can summon your ship to you.

**Launching from the ground** (the planet-hopping game).
- **Shuttles come in sizes.** You build one and fit it with parts: a seat, an air maker and a thruster.
- **Fuel.** The first thrusters burn solid fuel and are good for a few launches. Later ones burn a liquid fuel you make
  in a chemistry station from gases, and can be refilled.
- **A trip has five steps:** landed, orbit, the crossing, orbit round the target, landed.
  - In orbit you pick the target from the stand-ins in the sky, then pick where to land.
  - Every planet has a few natural landing zones, and pads you build show from orbit and can be chosen.
- **The crossing is a short sequence,** so travel is a moment of calm, not a loading screen.
- **Orbit is a fragile in-between:** the game does not save there, and dying there loses the shuttle and its cargo.
- **Friends can ride together.**
- **Later additions:** cargo shuttles that fly themselves between stations (there and back, or called home), a
  launcher that throws building kits to any planet, and an **orbital platform** you build that can be moved to circle
  any chosen planet.

**Floating while the ground arrives** (the many-worlds game). A newly arrived player floats weightless for a few seconds
while the land streams in under them. It is a cheap trick worth copying as an idea: a landing that slows itself until the
ground is ready.

**Thinning air near the top** (the side-on adventure game). Gravity eases off smoothly as you climb to the top of the
world, down to a fraction. So the "space layer" feels light without any switch.

## 2.5 Ships and bases

**Ships made of parts** (the voxel space game).
- A ship has a size class, from a small fighter up to a capital ship.
- Its slots take parts: a hull (life and fitting room), an engine (low speed, space speed, acceleration, fuel use), a
  shield, a cargo hold (a grid of slots), a battery (the fuel for flying), guns and missiles, a scanner (range, recharge,
  tier), a magnet that pulls in loot, and charges for the warp drive.
- Each part comes in marks one to five.
- The hull is a voxel model, which the player can repaint and reshape in a ship editor.

**A ship that grows with the story** (the side-on sandbox). Fixed tiers each unlock abilities: teleport, travel within a
system, travel between systems. They also set the number of crew. The crew give perks: a pilot adds speed and an
engineer saves fuel. A ship's mind (an onboard helper) gives quests and hints, and there is a ship pet.

**Built ships and copy-paste** (the dwarf voxel game). Building plans are plain text: a name, a rotation, then a list of
"block at x y z of kind K" lines. In-game copy and paste reads and writes them, and object kinds carry a mass. Ship
blueprints could work the same way.

**Stations.** In the side-on sandbox, a transponder places your own station in a system's orbit. The station grows by
snapping modules onto open slots: cores, corridors, glass corridors, shafts, corners, crossings and a hangar. The voxel
space game has player stations and visiting stations as well.

**Bases on planets.** These include colony deeds that draw tenants, terraformers that add a biome or even change a
planet's kind, and outposts with perks such as faster processing, discounts or healing.

**Bases that grow from a shelter** (the planet-hopping game).
- A shelter flattens a pad of land round itself. It is a save point, and a small source of power and air.
- Platforms with slots of set sizes snap on round it.
- Walkways and cables carry **both power and air**, and rails carry little trains.
- Printers come in tiers, each able to make bigger things.
- **Research** turns samples you find into a currency, and the currency unlocks plans from a catalogue.
- An **anchor** block keeps the land round a base loaded and working while you are away.

## 2.6 Off-world resources and progression

**Tier by region, tier by gear.** In the side-on sandbox:
- the region of the galaxy sets the planet tier;
- the tier sets the signature ore and the hazard;
- the hazard needs the next suit piece;
- the suit piece needs the next crafting station;
- the station needs the last tier's ore.

That is a tight ladder that pulls you outward.

**Fuel is a resource of its own.** It is found on moons, and better fuel comes from rare ore. Fuel decides how far you
can range, so the first moon matters.

**Planets as the shopping list** (the planet-hopping game). A bigger battery needs a light metal found on only two
worlds, and a hard metal comes from two others. Refining runs smelter → chemistry station → gases from the air. So each
new tier of base sends you to a particular planet.

**Spread-out ores** (the voxel space game). Each planet type has a short ore list, so a full kit needs several planet
types. Tasks unlock planets: reach a place, craft a thing, land, purify a planet, reach a system, open a temple. The
progress list is a chain of small goals across the galaxy.

**Off-world but still at home.** Two games bring space to you before you leave:
- falling stars to pick up at night;
- now and then a meteorite that crashes near you after a milestone, leaving a crater of a rare metal that draws hostile
  things to it;
- a rare night when a meteorite lands on the farm as a rock to mine;
- once, a strange capsule dropped from a passing craft.

## 2.7 Survival off-world

**Air** (the planet-hopping game). A suit holds a little air. Away from a base you stay alive on a **tether line** of
posts that carry air and power out from the base. You lay it as you explore, and running out of line is the limit.
Oxygen and power are both networks.

**Power** (the planet-hopping game).
- Solar panels work only by day. Wind turbines work where there is weather.
- Batteries carry you through the night. They come in sizes that hold more and pass power faster.
- Generators burn plant matter or carbon, and a radioactive core gives a steady trickle forever.
- Each planet's card says how strong the sun and the wind are there, so every world wants a different power plan.
- Small planets with short days make that rhythm part of every base.

**Death off-world.** You wake at the nearest shelter or shuttle. Your pack stays where you fell, marked on the compass,
and custom games can limit how many times you may come back.

**Hazards and gear.** These are a chain of suit pieces that each add one protection (see 2.2). Heat hurts while you stand
on hot ground, cold slows you and drains you, radiation caps your health, and no air means you need breathing gear.

**Body temperature** (the calendar game). Your body has a temperature that drifts toward a target. The target is made from
the air temperature, your clothing's warmth, running, being wet, the wind and nearby fires. If you stay too cold for too
long you take frost damage.

**The room test** (the calendar game). A flood fill a few blocks wide decides whether you are in an enclosed room: no
openings, or more solid roof than skylights. Inside a room there is no wind and you warm up. This is almost exactly the
test a **sealed, air-filled room** needs.

**Breath.** Underwater breath drains, and comes back much faster than it drains. Every game here has some form of it.

## 2.8 Creatures, aliens, stations, wrecks and events

**Encounters in space** (the side-on sandbox).
- Each system gets one permanent trading station by chance.
- Every few minutes a passing object may appear and stay a while: an anomaly, a pirate ship, a research vessel, a
  merchant, a cult ship.
- Each one leads to a small weightless, airless world that holds one of several dozen hand-made encounters: a mining
  rock, a ruined base, a lab, a shelter, a refinery, a diner, a hotel, an ark...
- Space has its own monsters: living rocks, spiny mines, floating guns, drones and fairy-like flyers.

**The voxel space game's space** has asteroids, pirates, stations, passing ships, and a hidden controller that sets how
busy and hostile space is.

**An ancient engine in every world's heart** (the planet-hopping game). This is its whole main quest.
1. Find a chamber of an old builder race on each planet. The chambers also become a fast-travel network once found.
2. Dig to the planet's core and power the engine there.
3. Take one relic from each world.
4. Bring them all to a strange satellite that appears near the end, and go through its gate.

Along the way there are wrecked landers with loot in tiers, sealed caches to blast open, research puzzle boxes and old
probes. The only animals are slow snails that, once befriended, give a small boon: light, air, power or protection.
Storms in an expansion shut down power for a while and leave behind data for storm-proof upgrades.

**Sky events** (the side-on adventure game).
- A meteorite after a boss milestone.
- Nights of extra falling stars.
- A red-moon night of monsters.
- Solar eclipses that bring their own creatures, only after a later milestone.
- An alien probe that scans you in the top layer of the world. If it escapes, a saucer invasion follows.

**Storms of wrongness** (the calendar game). These are scheduled storms of rising strength. Each strength has its own
spawn pattern, and there are warnings beforehand. This is a template for **solar storms** in our space.

**A ghost that follows fuel.** In the side-on sandbox, carrying one kind of moon fuel draws a hunting spirit. It is a cheap
way to make a precious resource feel dangerous.

## 2.9 Multiplayer in space

- **One coordinator, many world threads** (the side-on sandbox). A universe server owns the celestial data and the
  universe clock, and sends the clock out often. Each active world runs on its own thread: each planet, each instance,
  and each player's ship. Each occupied star system has its own small simulation for ships and objects. A world's
  sections leave memory a few seconds after nobody is watching.
- **Each world its own thread** (the many-worlds game). A universe holds many worlds and each ticks on its own thread.
  Instanced worlds are made from templates with their own rules: generator, frozen time, PvP, mode, time limit and entry
  count.
- **One shared space for every planet** (the planet-hopping game). All its worlds live in one level for a small group of
  players. Each player simply knows which body they are on, and quiet worlds are probably throttled.
- **Party travel.** Everyone standing on a ship goes with it when it jumps. Teleporters list party members as places to
  go.
- **Saves.** Visited planets are kept forever as files. Temporary instances are deleted some minutes after they empty.
  The celestial cache can be thrown away and made again.

## 2.10 The ship computer you program yourself

This comes from what is publicly known of an unreleased space game from 2012-2013. Its published idea, in our words:

- Every ship carried **a small made-up 16-bit computer**. It had a handful of general registers, a stack, a small memory
  of 16-bit words, and a slow fixed clock speed, so programs had to be thrifty.
- **Devices plug into numbered ports.** These were a text screen with its own font and palette, a keyboard, a clock or
  timer, a disk drive, sensors and the ship's systems. The program asks how many devices there are and what each one is,
  sends them commands, and can be interrupted by them.
- **The ship flies without code, but code makes it better:** autopilots, docking, sensor screens, door and power
  management, even games on the cockpit screen.
- **Programs are shared.** The specification was published before the game, so players wrote assemblers, emulators and
  programs long before release. The community is part of the design.
- **It was meant to run for everyone in one shared universe,** so every computer had to be cheap and strictly limited
  on the server.
- The setting was a far-future universe with deep-sleep pods. Fly, mine asteroids, trade and fight, with the computer
  at the heart of the ship.

The lesson for us: a tiny, slow, deterministic machine is easy to run safely on a host for many ships. Players love
making it do things, and the game must not *need* it.

---------------------------------------------------------------------------------------------------------------------

# 3. The proposal for DokuQuest

## 3.0 Principles for every stage

1. **One universal clock.** Universal time is `U = day × 1200 + time` seconds, kept in double precision. Every orbit,
   spin, phase, season, eclipse and day length is a pure function of U and the seed. Nothing about the sky is stored.
   Nothing is sent over the network except the clock, which already is.
2. **The home planet keeps the column.** The stacked bands (the End, the Nether, the Underworld, the Overworld and the
   open sky) stay as they are. Its sky becomes real, its ground stays flat and endless, and the top of the column
   becomes the edge of space.
3. **Every other body is a realm.** It is one 256-tall band, made by a generator chosen by the body's kind and seeded by
   the body's own seed. It saves in its own `realm<N>/` folder, and only edited chunks are stored.
4. **Everything about a body comes from its record.** The record is data, made by the galaxy generator from coordinates
   (or written by hand for the home system). It holds the kind, size, gravity, air, temperatures, spin, tilt, orbit,
   palette, ores, creatures, structures and hazards.
5. **No loading screens.** Every crossing is a part of the journey that takes long enough to stream the far side:
   the climb to orbit, the burn between worlds, the fiery fall to the ground, and the warp tunnel between stars.
6. **House rules.** No hunger: air and warmth are the off-world needs, and food still only heals. No phantoms, and no
   night-flying monster that preys on the sleepless. Creatures are low-poly. Items are procedural voxel models. Sounds
   are made on the fly. Patch notes end with "Removed Herobrine."
7. **Gentle first.** Space must be optional, reachable in mid-to-late game, and each stage must be worth playing on its
   own.

## 3.a Taking the Skylands out (medium to large; mostly removal and migration)

### What changes for new worlds

- **A new layout 3.** It stacks the End, the Nether, the Underworld (as layout 2), the Overworld, then **the two open sky
  bands, with nothing above**. The Skylands band is gone. `WORLD_H` is 256 × bands as before.
- **The top of the column is the edge of space.** The second open-sky band's upper half is "high air":
  - Above 128 blocks under the top, the sky darkens toward black, stars show by day, and the air thins.
  - In the top 64 blocks breath runs down as if underwater, unless you wear a sealed helmet (stage 3.d).
  - Elytra lose lift above the high-air line.
  - Gravity does **not** fade. Our space starts in orbit, not at the ceiling, so a jump stays a jump.
- **`genVersion` 29 and layout 3 together** mark "no Skylands". Classic worlds (layout 1) made new after this change get
  the same treatment: their top band becomes empty high air (see "a new generator" below).

### What leaves the registry

Every Skylands block, item, creature, structure and portal kind gets a **legacy** flag in data:
- not generated;
- not spawned;
- not in loot, trades, the creative tabs or the recipe book;
- no recipes to make it;
- still loadable, so nothing an old save holds turns to nothing.

Code paths that test `DIM_SKYLANDS` go behind the world version. This covers the sky colours, updrafts, the cloud bank,
the elytra check, the far view's island layer, achievements, music and ambience.

`DIM_SKYLANDS` stays as an id, because ids are stable for saves and region folders `d3`. It is renamed in the UI to "High
Sky" for migrated classic worlds.

### Old worlds: what happens to their Skylands chunks

The owner asked for the Skylands to go altogether, so the recommended migration is:

1. **Ask once.** When an old world first opens in the new version, a dialog says the Skylands are leaving.
   - **Yes:** migrate now, and back up `region/d3` to `region/d3.skylands-backup` first.
   - **Not yet:** the world opens in a read-only Skylands mode. The band is still generated for this world only, but
     nothing there can be mined. You can fetch your belongings.
   - Saying no is allowed once, then the question comes back.
2. **Migration** walks every *stored* chunk of the band:
   - **Natural cells become air.** A cell is natural if `Chunk::placed` is false.
   - **Placed cells stay, as built,** so a player's sky castle survives as a floating build they can take down. Placed
     Skylands blocks go through a **key remap**:

     | Old block | New block |
     |---|---|
     | skystone | stone |
     | holystone | cobblestone |
     | skyroot planks and logs | oak |
     | quicksoil | sand |
     | icestone | packed ice |
     | aerclouds | white wool |
     | amber block | honeycomb-style amber glass |
     | ores | the stone they sit in |

   - Chests and other containers keep their contents.
   - The remap table is plain data (`data/legacy_remap.json`), so a mod can change it.
3. **Unstored chunks** are made by a new empty generator ("high air"), so the band becomes open sky.
4. **Items players own** (zanite and gravitite tools, the lance, crystals) stay as **working legacy items**. They can be
   used and repaired, and break as normal, but cannot be made. An anvil can salvage them into iron or diamond scrap
   (the planned salvage at the grindstone, B8.2 in the earlier report).
5. **Players standing in the Skylands** when the world opens are moved to their bed or the world spawn, with a message.
6. **Sky portals** go out. Their frames stay as plain blocks, and the portal blocks are removed when their chunk loads.
7. **Creatures from the Skylands** that were saved in chunks are removed when they load. Tamed ones (a moa you rode, for
   instance) leave a **lead and a name tag** where they stood, so the loss is felt, not hidden.

The lighter option, "keep the Skylands in old worlds as they are", is safer but goes against the owner's ask. It is worth
keeping as a world rule (`legacySkylands`) that defaults off.

### Where the Skylands' jobs go

| What the Skylands gave | Where it goes |
|---|---|
| Zanite tools and armour (tier 3) | Retired. Iron, olivine, frost and red crystal already fill tier 3. The +4% crit trinket moves to **moon garnet** (3.d). |
| Gravitite tools and armour (tier 4) | Becomes the first space metal, **star iron**, from fallen stars on the home planet (3.c.7). It keeps gravitite's job: a light tier-4 that is better for armour you move in. |
| Ambrosium (healing food) | A mountain-peak flower, **sunpetal**, high in the Overworld's open sky band (the peaks of the deep world). It is a healing snack. No hunger. |
| Sky crystal (Pocket Key, ender chest, end crystal) | The **hollow crystal** (3.b). |
| Amber gems (+10% stamina trinket) | Amber already has an Overworld meaning. Put amber ore in old forest soils and fossil beds of the Overworld. |
| The Sky Temple and its queen boss (the lance) | Moves to the Moon as the **Silent Observatory**: a dungeon with a guardian, whose reward is the **Star Chart** that lets the rocket fly beyond the Moon (3.d). The lance becomes the guardian's weapon drop under a new name. |
| Cloud blocks (bounce cloud and others) | A weather catch: a **cloud jar** filled by standing in a thunderstorm on a peak makes bounce cloud. Small. |
| "Somewhere to go up" | The climb to the edge of space, and the launch. |
| The "sky" achievement | "The Edge of Space" (reach high air), then "Orbit", then "Another World". |

**Size:** medium to large. Removal touches 66 files. The migration and the legacy flag are medium.

**Risks:**
- Saves. The migration must be tested on real old worlds, including deep-world (layout 2) worlds with the Skylands on
  top of the open sky. Keep the backup step.
- Old builds in the sky lose their islands under them. The dialog must say so plainly.
- The far view keeps old summaries of the band in `lod_far.bin`. They must be dropped for `d3`, or old islands would
  linger as ghosts in the distance.
- Mods that use Skylands keys need the remap to cover them.

## 3.b A new resource for the Pocket Key (small)

**The hollow crystal.** This is a new, rare crystal found in the **hollow heart of a geode**.

- Amethyst geodes already exist in `gen/decorate.cpp` ("a rare amethyst geode: calcite and smooth basalt shells round a
  hollow of amethyst").
- One geode in four (by the geode's position hash) gets a **heart**: a small cluster of 1-3 hollow crystals in the middle
  of its hollow.
- It glows faintly (light 4), and its sound is a soft low hum made by the synth.
- Mining it needs an iron-tier pickaxe or better. With silk touch you get the cluster block, which grows **one new
  crystal every 3 in-game days** if left in a dark enclosed space. This gives a slow, steady supply for players who find
  one.
- **Where:** today's geodes form in the deep rock of the Overworld band, in about one chunk in fourteen. Two checks are
  needed first:
  - that the newer land worlds (`genVersion` 14 and up) still get them, since the imported feature list leaves geodes
    to the old decorator;
  - whether the Underworld bands of the deep world get them. If not, add them there.

  Hearts are a little more common in the Underworld (one geode in three), which rewards going deep.
- **Fallbacks,** so nobody is stuck:
  - End city chests have a 15% chance of 1-2 crystals.
  - A wandering trader sells one, rarely, for a high price.

**Recipes.** Hollow crystal takes sky crystal's place, one for one:
- **Pocket Key:** the same shape as today, with the four corner crystals now hollow crystals, plus two gold ingots and
  one obsidian.
- **Ender chest:** obsidian round one hollow crystal.
- **End crystal:** glass and an ender eye round one hollow crystal.

**Why this one.** The other candidates and why they were passed over:

| Candidate | Why not |
|---|---|
| Amethyst shards | Too common. The key would come too early. |
| Ender shards or echo shards | They come too late. The Pocket Key is a mid-game comfort, as it was with the Skylands. |
| A crystal that only drops during an eclipse | Lovely, but it locks the key behind the calendar. Better kept as a curiosity (3.c.6). |
| A moon crystal | It puts a mid-game tool behind space. |

The hollow crystal fits the meaning, "a space folded inside a stone", and lands at the right point in progress.

**Data:** a block, an item, the geode decorator change behind `genVersion` 29, three recipe edits, a loot entry, a trade,
help-book text, and a compendium entry. Old worlds get hearts only in newly made chunks.

**Size:** small. **Risk:** very low. Old keys and ender chests keep working.

## 3.c The home system's sky (medium)

The goal is a sky where everything moves for a reason:
- the sun's path changes with the seasons;
- the moon rises later every day and shows its true phase;
- the stars turn and change through the year;
- the sibling planets wander among the stars;
- eclipses happen when the geometry says so.

All of it comes from one small module and one data file.

### 3.c.1 The home system (data: `data/space/home_system.json`)

All the numbers below are ours. A "unit" is the home planet's distance from the sun. Years follow from distance by the
real rule (period grows with distance to the power 1.5).

**The planets** (orbit in units; year and day in home days):

| Body | Kind | Orbit | Year | Solar day | Tilt | Gravity | Air |
|---|---|---|---|---|---|---|---|
| **The Sun** | yellow-white star | — | — | — | — | — | — |
| **Cinder** | small, hot, airless | 0.38 | 6.6 | 3 | 2° | 0.4 | none |
| **Veil** | cloud-wrapped, very hot | 0.72 | 17.1 | 2, backwards (the sun rises in the west) | 3° | 0.9 | thick, poisonous |
| **Home** (the Overworld) | living world | 1.0 | **28** | **1 (20 minutes)** | **20°** | 1.0 | breathable |
| **Rust** | cold red desert | 1.6 | 56.7 | 1.05 | 25° | 0.5 | thin, not breathable |
| **The Belt** | asteroid ring | 2.2-3.2 | — | — | — | ~0 | none |
| **The Giant** | gas giant with rings | 5.0 | 313 | 0.4 (cloud tops only) | 10° | — | — |
| **Frost** | ice giant | 9.0 | 756 | 0.7 | 60° | — | — |

**The moons** (orbit period in home days; a locked moon's day equals its orbit):

| Moon | Parent | Kind | Orbit period | Day | Gravity | Air |
|---|---|---|---|---|---|---|
| **The Moon** | Home | grey, cratered | 8 (as seen from home) | locked: 8 | 0.3 | none |
| **Pebble** | Rust | captured rock | 0.4 | locked | 0.05 | none |
| **Brimstone** | the Giant | volcanic | 1.5 | locked | 0.4 | none |
| **Glass** | the Giant | ice shell over an ocean | 3.5 | locked | 0.25 | none |
| **Halo** | the Giant | crystal shepherd moon in the rings | 0.8 | locked | 0.1 | none |
| **Hoar** | Frost | icy, with geysers | 5 | locked | 0.2 | none |

The planet and moon names are working names. The owner may rename any of them.

In play time, one home day is 20 minutes, a year is 28 days (9 hours 20 minutes), and the Giant's year is about 104
hours. The outer planets barely move against the stars over a session, which is how it should feel.

### 3.c.2 The home planet's spin, day and year

- The **solar day stays 1200 s**, so every system that reads the clock keeps working.
- The **sidereal day** (one spin against the stars) is shorter: `1200 × 28/29 ≈ 1158.6 s`. So the stars rise about 41 s
  earlier each day, and over the 28-day year the night sky turns a full circle. The stars of a winter night are not the
  stars of a summer night.
- `dayFraction()` stays as it is: it is the solar hour (0 = sunrise in the old clock). The sun's *position* now comes
  from the model instead of the fixed circle.
- The rules `dayMinutes` and `nightMinutes` still change how fast the clock runs while the sun is up or down. They change
  the speed, not the shape of the sky.

### 3.c.3 Seasons from the tilt

- **Latitude.** Each world has one, chosen at creation. The default is **40° north**, and the create-world screen offers
  "Equator 0°", "Temperate 40°", "Northern 60°" and "Southern 40°". The world is flat and endless, so the whole world
  shares one latitude. Latitude from z is possible later, but it would fight the flat, endless world and its biomes.
- **Declination.** The sun's declination is `20° × sin(2π × dayOfYear / 28)`, with the spring equinox on day 0. That
  lines up with today's seasons rule, whose 7-day seasons start at day 0.
- **The noon sun's height** is `90° − latitude + declination`. At 40° north that is **70° at midsummer and 30° at
  midwinter**.
- **How long the day is.** The half-day angle is `acos(−tan(latitude) × tan(declination))`. At 40° north:
  - midsummer: about 60% of the 20 minutes is daylight (12 minutes);
  - midwinter: about 40% (8 minutes);
  - the equinoxes: half and half.
- **Light follows the sun.** `daylight()` and `isNight()` move from "fraction of the day" to "sun height":
  - **night** is when the sun is more than 6° below the horizon;
  - **dusk and dawn** are the twilight from 0° to −6°.

  Light level, mob spawning and villagers' "go home at dark" follow the real sunset. Villagers' *schedules* stay on the
  clock hours.
- **The seasons rule.** When it is on, it keeps driving weather and snow, now in step with the tilt. When it is off,
  the sun still moves with the year (it is geometry), but weather ignores the season.
- **Southern-latitude worlds** have summer at day 14, so spring starts with the season names swapped.

### 3.c.4 The Moon

- **Its orbit.** The Moon goes round the home planet in about 6.2 days against the stars, which makes **8 days from new
  moon to new moon** as seen from home. That keeps the 8-phase rhythm players know.
- **It rises about 2.5 minutes later each day** (one eighth of a day). It is up by day for half the month, and a full
  moon rises at sunset.
- **Its phase** is computed from the angle between the Moon and the sun, and drawn as a true lit fraction with a curved
  edge. An integer `moonPhase` 0-7 is still offered for old users such as Halloween's harvest moon.
- **Its tilt.** The orbit is tilted **3°** to the home planet's orbit. The two crossing points (the nodes) drift once
  round in **84 days** (three years), so eclipse seasons wander through the calendar.
- **Its size.** It looks the **same size as the sun on average**. Its orbit is a little oval (eccentricity 0.06), so it
  looks 6% bigger when near and 6% smaller when far. That gives both total and ring-shaped eclipses.
- **Earthshine.** When the Moon is a thin crescent, its dark side glows faintly with light from the home planet.

### 3.c.5 Sibling planets in the sky

- Each planet's position comes from the clock: its own orbit seen from the home planet, turned into the local sky by the
  home planet's spin and the latitude.
- They are drawn as points of light whose brightness depends on distance and phase. Through the **spyglass** (it exists)
  they show as small discs with phases, and the Giant shows its rings and moons.
- The inner planets stay near the sun, as morning and evening stars. **Veil** is the brightest thing in the sky after the
  sun and the Moon.
- Outer planets loop backwards among the stars for a while each year (when the home planet overtakes them). That is a
  real thing players can notice and talk about.
- **Rust** is red, the Giant is creamy with a ring, and Frost is pale blue and faint.

### 3.c.6 Eclipses

- **Eclipses are never scheduled.** Whenever the computed sun and Moon overlap, there is an eclipse.
- **How often** (worked out from the tilt and sizes above):
  - a solar eclipse of some kind about **three times in four years** (about once every 12 hours of play);
  - a **total** one every few years;
  - a lunar eclipse (the Moon turning copper-red in the home planet's shadow) **more than once a year**.
- **What happens at a total solar eclipse.**
  - Daylight falls to night level for about **40 seconds** of play.
  - The stars and planets come out, the sun's corona shows as a pale ring, and birds and animals go quiet (their
    ambient sounds pause).
  - **Night creatures may spawn in the dark** as at night. This is not a special monster event, so it does not copy one.
- **The Eclipse Moth.** This is a small curiosity: a pale low-poly moth that appears only in the darkness of a total
  eclipse. It drops **eclipse dust**, which dyes things "eclipse black" and makes a rare banner pattern.
- **An almanac.** The clock already has an item. A new **almanac** book lists the next new and full moons, the
  equinoxes and solstices, and the next eclipse with its day and hour. Prediction is free because everything is a pure
  function of time.

### 3.c.7 Space reaching the ground: falling stars and meteorites

This is the first taste of space, before any rocket.

- **Falling stars.** On clear nights a few streaks cross the sky each night. Most burn out. One in about six lands
  within a few hundred blocks, as a small glowing **star shard** item, lit and humming, that fades out after one in-game
  day if nobody picks it up.
- **Meteorites.** A meteorite falls about once every **5 days** somewhere in the loaded area round a player, and never
  closer than 64 blocks to anyone.
  - First a bright streak and a delayed boom (made by the synth). Then a crater **7-15 blocks** across, with a core of
    **star iron ore** (2-6 blocks) under scorched rock.
  - Behind a milestone: they start once a player has been to the Ember Depths, about where the old Skylands opened.
    The rocket's fuel comes from there too.
  - Craters show as a "fresh crater" mark on the atlas for a few days.
- **Star iron** is the tier-4 light metal that replaces gravitite. Its tools are as hard as diamond, with less damage
  and **more speed**. Its armour is diamond-strong and weighs **nothing** (no movement penalty in immersive worlds).
  Most of all, it is the metal of the **rocket engine** in 3.d.
- **Meteor showers.** Twice a year, on fixed days (they belong to the home planet's orbit, as a real shower would), a
  night has ten times the falling stars.

### 3.c.8 How it is built

**`sim/celestial.h/.cpp` (new, in `dqcore`).** This holds pure functions of (system data, universal time, latitude):
- `sunDir(U)`;
- `moonDir(U)`, `moonPhase(U)` (lit fraction and waxing or waning), `moonSize(U)`;
- `planetDir(i, U)`, `planetBrightness(i, U)`;
- `siderealAngle(U)`, `declination(U)`, `daylightAt(U)`, `isNightAt(U)`;
- `eclipse(U)` (kind and how much of the sun is covered);
- `nextEvent(kind, U)` for the almanac.

Orbits are circles or small ovals solved by Kepler's equation (three Newton steps), in double precision. The module
runs on the server and the client alike, and nothing new goes over the network.

**The sky renderer.**
- `baseEnv()`'s Overworld case takes the sun and moon from the module.
- `sky.glsl` gets the moon's own direction, its lit direction (the sun's direction as seen from the moon), and the
  eclipse amount.
- The star hash is looked up in a frame turned by the sidereal angle about the celestial pole, which stands at
  `latitude` above the north horizon. Put a **bright pole star** there: a way to find north without a compass.
- Planets go in as an array of up to 8 (direction, colour, size, phase) uniforms.
- A faint **band of the galaxy** across the sky (stage 3.e will make it real).

**Light and spawning.** `daylight()` and `isNight()` read the module. Everything that calls them follows the real sun
for free.

**Rules and switches.**
- `realSky` is on for new worlds and offered to old ones.
- `latitude` is a number.
- Photo mode's hour setting keeps working.

**Tests.** `tools/test_celestial` checks:
- the year length;
- the summer and winter day lengths at 40°;
- the Moon's 8-day phase cycle;
- that an eclipse is found and lasts about the right time;
- that two runs give identical results.

**Size:** medium. The module is small, the sky shader is medium, and moving light and night onto the real sun is small
but touches many callers.

**Risks:**
- Gameplay that assumed "night is 0.5-0.95 of the day" will shift by up to two minutes at the solstices. Villagers'
  schedules stay on the clock, which keeps them sane.
- The Halloween harvest moon now falls on the real full moon. Good, but it needs a check.
- No save risk, no network risk, and no performance risk (a few dozen trig calls a frame).

## 3.d Leaving the planet (large; built in five sub-stages)

### 3.d.1 The rocket and the climb (medium)

**The Launch Pad** is a 5×5 of **launch plates** with a **gantry** block beside it. It needs open sky above. The pad
stores the rocket's fuel and shows a launch window panel.

**The Pod Rocket** is a vehicle like the sailing ship: a low-poly voxel model built procedurally from its parts. Its
parts:
- a capsule with 1-4 seats (friends can ride);
- an engine, made of **star iron**;
- fuel tanks;
- a 27-slot hold.

You craft the parts, set them on the pad, and the rocket stands up on it.

**Fuel** is ember fuel, made at a new **refinery** station. One canister is 1 fuel. Each canister takes 1 sulphur
(from the Ember Depths), 2 coal and 1 glowstone dust, plus heat. So the Nether is the first fuel source, which ties it
into the space road.

**The climb.**
- Launch costs **12 fuel from home**.
- The rocket climbs from the pad to the top of the column in about **25 seconds**, speeding up all the way.
- The land falls away in the far view, the clouds pass, the sky turns black, and the stars come out by day.
- A **curvature trick** in the far-view shader bends the land down by `d² / 2R` with R ≈ 40,000 blocks once you are
  high. The flat world looks like a planet from above. It is cheap and only for looks.
- At the top, the rocket leaves the column into **orbit** (3.d.4). The pad remembers it, and the rocket comes back to it
  when you return home.

**Coming home.** You choose "Home" on the system map. The descent is a **fiery re-entry** for about 20 seconds. That
hides the chunks streaming in round the pad (the far view already shows the land). If they are late, the rocket hovers
on its engine until they arrive. You can land on the pad you left from, or on any **landing beacon** you have placed.

**Size:** medium. It reuses the vehicle code. The new parts are the climb, the re-entry effect, the refinery and the pad.

### 3.d.2 Bodies as realms, and the first one: the Moon (large)

**Realm ids.** Space realms start at **64**. The table body-id → realm lives in `LevelInfo::data["space"]`. Folders are
`realm64/`, `realm65/`... Each body's World is one 256-tall band, the same as the other side realms.

**The body record** (data, made by hand for the home system, or by the galaxy generator in 3.e) holds:
- id, kind, seed, parent;
- size (circumference, see below), gravity, air (none, thin, breathable, poisonous or thick), surface temperature by
  day and by night;
- spin, tilt and orbit;
- a block palette (surface, under, stone, liquid);
- an ore list, creature list, structure list and hazards;
- sky colours by air kind;
- rings.

**One generator per kind, built from what we have.** Each is a `WorldGen` type "body:<kind>" whose numbers come from
the record:

| Kind | Look | Built from |
|---|---|---|
| **Airless rock** (the Moon, Cinder, Pebble) | Grey dust over darker rock. Craters by the hundred, from small pits to great walled basins 600 blocks wide, each with a rim, a floor and a central peak. Smooth dark lava plains. Ice in the floors of craters that never see the sun (the sun is always low at the "poles"). Lava tubes to explore. | A crater stamp over a low noise landscape |
| **Cold desert** (Rust) | Red dunes, deep canyons, dry riverbeds with fossils, ice caps, dust devils | The Overworld's desert surface rules with a red palette |
| **Volcanic moon** (Brimstone) | Sulphur flats, lava lakes, basalt towers | The painted Ember lands, re-coloured |
| **Ice shell** (Glass) | A crust of ice 40 blocks thick over a dark ocean with glowing life underneath | A flat ice cap, the sea generator and the deep-dark style below |
| **Hot cloud world** (Veil) | Thick yellow fog, acid lakes, black basalt, rare crystal | The Nether's sulphur springs land, made hotter |
| **Living world** (3.e) | The Overworld's land biomes **re-skinned**: other grass tints, other wood from the tree species data, other creatures | The Overworld generator with a palette swap per climate zone |

**Shape: flat and wrapping sideways.** A body's World wraps east-west. This is recommended for bodies, but not for home.
- The **circumference** depends on size:

  | Body | Circumference (blocks) |
  |---|---|
  | Pebble | 1,024 |
  | The Moon | 4,096 |
  | Rust | 16,384 |
  | Large living worlds (3.e) | up to 32,768 |

- Walk east long enough and you come back.
- North-south is bounded by **polar caps**: ice, then a never-ending blizzard or (on airless worlds) a field of
  jagged, unclimbable pressure ridges. They sit at `±circumference / 4`, as on a real ball.
- **How:** chunk storage is keyed by `cx mod (circumference/16)`, while positions stay unbounded. The renderer draws each
  section at the copy nearest the camera. Entities are moved to the nearest copy when they cross half a circumference.
  The generator samples its noise on a ring (a circle in the noise's extra dimension) so the seam has no edge.
- **The first build may skip wrapping** (an endless flat Moon). Wrapping can come as its own step, because the rest does
  not depend on it.

**Time of day depends on where you stand.** On a wrapping body, the local hour is
`(body's spin angle − sun's angle) / 2π + x / circumference`. So there are real time zones. On the Moon the sunrise line
crawls along at **0.43 blocks a second**: 4,096 blocks every 160 minutes. **You can walk to stay in the sunlight.** On
Rust it moves at about 13 blocks a second, faster than walking but slower than a rover.

**The Moon in numbers:**
- **Gravity 0.3.** A jump is about 4.4 blocks high and lasts about 2 seconds in the air.
- **Fall damage** comes from the speed you hit at, not the distance, so low gravity is kind to you.
- **No air**, so a helmet is needed (3.d.3).
- **The day** is 80 minutes of hard white sunlight under a black sky full of stars, then 80 minutes of night. The
  surface is **+110 °C by day and −150 °C by night**. In the shade or underground it is a steady −20 °C.
- **The home planet hangs still in the Moon's sky,** always in the same place (the Moon is locked). It shows phases
  opposite the Moon's: a "full home" lights the Moon's nights. Seen from the Moon, the home planet passes in front of the
  sun at every lunar eclipse.
- **What you find:**
  - **moon ice** in the polar crater floors (water and fuel, 3.d.3);
  - **moonsilver ore** (a tier-5 metal);
  - **moon garnet** (a gem, the +4% crit trinket);
  - **regolith**, which makes **moon glass** and **moon concrete** for building.
- **Creatures** (low-poly, few):
  - **Dust crawlers** live under the regolith and come up at footsteps. Sneaking keeps them down.
  - **Glow mites** live in the lava tubes.
  - No phantoms, nothing that preys on sleepers.
- **Places:**
  - the **Silent Observatory** (the Skylands' temple role: a dungeon and guardian, whose reward is the **Star Chart**);
  - crashed probes with loot and lore pages;
  - an old **lava-tube shelter** with an airlock to repair.

**The far view in side realms.** `distant.cpp` must be allowed to run in a body realm, with one quadtree for its one
band. This is needed for the Moon to look right: craters on the horizon, the curve.

### 3.d.3 Surviving off-world: air, warmth, power (medium to large)

**The suit.** It is an armour set of four pieces: helmet, chest, legs and boots, from moonsilver or star iron and
treated leather. The helmet takes an **air tank**:

| Tank | Air |
|---|---|
| Basic | 3 minutes |
| Large | 8 minutes |
| Twin | 15 minutes |

- **When the tank is empty,** you use the old 15-second breath, then lose **2 HP a second**.
- **Refilling** at an **air station** gives a minute of air every 2 seconds.

**Sealed rooms** (the "room test"):
- A flood fill of up to **2,000 air cells**, bounded by solid blocks and doors, decides whether a room is sealed. An
  **airlock** is two doors with a cycling block between them.
- A sealed room with an **air maker** in it is **pressurised**. Inside, no helmet is needed and tanks refill slowly.
- It is computed in the background. It is redone when a block changes inside the room's box, through
  `WorldSystem::onBlockChanged`.
- **A breach is a moment:** break a wall and the room empties over 1-3 seconds. Loose items and players are pulled toward
  the hole, frost puffs out, there is a roar from the synth, and then silence.
- **Air makers:**
  - an **air plant** (a new crop, **breathleaf**): each one keeps 40 cells fresh in a sealed greenhouse. Farming gets a
    job off-world, with no hunger.
  - the **air station**: it needs power and water, and splits ice into air and fuel.

**Warmth.** The player gets a **body warmth** meter, only off-world (or as an opt-in rule at home).
- The suit has a comfort window: **−40 to +60 °C** for the base suit.
- A **thermal liner** extends it down to **−180 °C**. A **reflective coat** extends it up to **+180 °C**.
- **Outside the window** you lose **1 HP every 2 seconds**, after a HUD warning.
- Shade, caves and rooms are the answer on airless bodies, so a base dug into a crater wall makes sense.

**Gravity per body.** `GRAVITY` becomes `GRAVITY × world.gravity`. This applies to the player, creatures, items,
falling blocks and particles. Fall damage moves to impact speed. Jump speed stays the same, so the jump height scales
with 1/g.

**Power.** At home, power is wind and water on axles. The Moon has neither.
- **Solar panels** charge only when their face sees the sun. That uses the same sun direction as the sky, so
  a panel on the Moon works for 80 minutes and then sleeps for 80. Orbital day length matters to the player.
- **Batteries** store charge.
- **Cables** join them into a network, the same way joined axles share power.
- **Sunlight falls off with distance from the sun**, so a panel's output is `1 / orbit²`:

  | Body | Panel output |
  |---|---|
  | Cinder | about 7 × home |
  | Veil | about 2 × home, under its clouds a fraction of that |
  | The Moon | 1 × home |
  | Rust | 0.4 × home |
  | The Giant's moons | 0.04 × home, so solar is useless |

  That is one more thing the orbit makes real: an outer-system base needs another power source.
- **Wind wheels** work on bodies with air. Rust's dust winds and Veil's heavy air turn them, and the Moon has none.
- A late **heat engine** burns ember fuel, and a **core generator** runs on rare Brimstone ore.
- Each body's map shows a **card**: air, sun strength, wind, the main ores and the dangers. The player can plan a base
  before landing.
- Machines that need power: the air station, the refinery, the ice splitter, lights, airlock pumps, and the **ice fuel**
  plant.

**Fuel off-world.** One moon-ice block, split with power, gives **2 fuel**. Fuel at the Moon is cheaper than fuel
carried up from home. That is the reason to build a **moon base** and fill your rocket there.

**Solar storms** (an optional rule, default on). About once every 10 home days the sun flares.
- The almanac and a **storm siren** block warn **60 seconds** ahead.
- On airless bodies and in orbit, you need **3 blocks of cover** or a shielded room, or you take **radiation**: a slow
  damage-over-time effect that a potion cures.
- At home, the flare only lights the sky with strong northern lights. The aurora already exists.

### 3.d.4 Orbit, the system map, travel and landing (medium)

**Orbit** is a small void realm per body: "the orbit of the Moon", "the orbit of Home".
- The body is drawn below as a huge ball. Its texture is made once from the generator's `sample()` over the whole
  circumference (for the home planet, a large area round spawn), coloured by the far view's colour table.
- It turns at the body's spin speed, with its lit half facing the sun.
- **A thin glowing shell of air** rings planets that have air.
- The same ball, made smaller, is the body's **stand-in in every other sky**: the Giant seen from Brimstone, the home
  planet seen from the Moon. One model, many uses.

**The system map** opens from the rocket's seat.
- It shows every body where the clock says it is now, with names and kinds.
- Choosing a destination shows the **fuel** and the **time**.

**Travel costs (fuel):**

| Trip | Fuel |
|---|---|
| Launch from home | 12 |
| Launch from the Moon | 3 |
| Launch from Rust | 6 |
| Landing on an airless body (powered) | gravity × 8 (the Moon: 2.4) |
| Landing through air (heat shield and chute) | 1 |
| Home orbit ↔ Moon orbit | 2 |
| Home orbit ↔ Cinder, Veil or Rust | 6 to 10, depending on the **launch window** |
| To the Giant | 20 |
| To Frost | 30 |

The window cost is `base × (1 + 0.6 × (1 − alignment))`, where alignment is 1 when the target is placed best. Windows
come round every synodic period: for Rust, about every 2 home years. The almanac lists them.

**Tanks:**

| Tank | Fuel |
|---|---|
| Pod rocket | 24 |
| Long-range tanks | 48 |
| A block-built ship (3.d.5) | as many tanks as you fit |

**Travel time:**

| Trip | Time |
|---|---|
| Moon | 30 s |
| Inner planets | 60 s |
| The Giant | 2 minutes |
| Frost | 3 minutes |

You sit in the capsule. You can open your bag, craft at a pocket table, and watch the system wheel past the window.
This time is also the time to make the target's chunks.

**Landing.**
1. Pick a spot on the body's map. The map is a coarse picture from `sample()`. Places you have landed and beacons are
   marked.
2. The rocket drops in from the top of the target band.
3. Bodies with air give a fiery entry. Airless ones give a powered descent with dust blowing out under the engine.
4. If the ground is not ready, the descent slows ("waiting for a clear landing").

**Stations.** In an orbit realm, a **station core** lets you build from blocks.
- Gravity is zero.
- You move with **suit thrusters**: a small push in the look direction, using suit fuel.
- **Magnet boots** let you walk on any block face.
- A station is a sealed-room build like any other. It is a place to park, store and refuel.

### 3.d.5 Ships built from blocks (large; optional after the pod rocket)

**A ship core block** marks a ship. Every block glued to it (the glue system exists for moving structures) is the ship.
- **Mass** is the sum of each block's mass, from a density table per material: wood light, stone heavy, metal heavier.
  The table is data.
- **Thrusters** give thrust, **fuel tanks** hold fuel, a **pilot seat** steers, and **gyros** turn it.
- It can take off only if **thrust > mass × local gravity**. The ship panel shows the ratio in green or red.

**Launch.** The whole glued piece lifts out of the world into a moving body. The sim already does this for doors and
lifts. The body becomes a **ship realm**, a small World of its own that keeps its blocks while it flies, so you can walk
round inside during the trip. On landing it is set back down as blocks.

**Limits.** Up to **4,096 blocks** for a first version. Bigger ships are allowed when the moving-body code shows it can
carry them.

**Blueprints.** A ship can be saved as a plan: a list of blocks with positions, rotation and a name. You can copy it,
and print it at a **shipwright's bench** from materials. That way a lost ship is not lost forever.

**Size:** large. **Risks:**
- Moving bodies must hold their contents safely through a save mid-flight. The current bodies "finish at once" on save.
  A ship can't do that, so the ship realm is the safe home for it.

### 3.d.6 Risks for the whole of 3.d

- **Saves.** Each visited body is a realm folder. An explored Moon base might be 5-50 MB. Show the space used per body in
  the world's details, and add "forget this body" for bodies with nothing built.
- **Performance.**
  - Each occupied realm is streamed and ticked. Realms with nobody in them are frozen and caught up on return (the
    catch-up code exists), so crops in a moon greenhouse still grow.
  - The far view in body realms adds worker load.
  - The planet ball in orbit is one texture made once per body.
- **Multiplayer.**
  - Players on different bodies mean several realms on the host. Set a **server cap on occupied bodies**: default 6,
    with the dedicated server able to raise it.
  - **Sleep:** the clock is shared, so a sleep skip moves every body's sky. Allow the skip only when **every player** is
    in bed, or in a realm with no day (orbit, the pocket). Otherwise, tell the sleepers "someone is still out in the
    sunlight on the Moon".
  - A rocket with passengers moves them together. The portal "others may follow" hook already exists.
- **Physics.** Per-world gravity touches every place `GRAVITY` is used. Hunt them all down, or a creature will fall at
  home speed on the Moon.
- **Death off-world.**
  - You wake at your bed if it is on that body, else at the rocket.
  - Your things go into the grave the game already makes (`makeGrave`), marked on the compass.
  - A rocket is **never lost**. If you die in orbit, it drifts in the orbit realm until you come for it. Losing a ship
    and its hold to one mistake is too harsh for this game.
- **Bases left alone.** An **anchor beacon** (one per body per player) keeps its own few chunks ticking while nobody is
  there, so the air plants and the refinery keep working. Without one, the catch-up on return does that job more
  cheaply.

## 3.e Other systems on demand (large)

### 3.e.1 The galaxy from the seed

**The galaxy** is a flat disc **32,768 light-units** across its radius, made from the world seed.
- Its density falls off from the core to the rim, and **four spiral arms** add stars where they curve.
- It is cut into **sectors 16 × 16 light-units**.
- When a sector is first needed, a random stream seeded from `hash(galaxySeed, sx, sz)` places its stars. On average
  there are **3** stars per sector in the arms, **0.5** at the rim and **8** near the core.
- That is about **thirty million stars** per galaxy. None of them exist until looked at.

**Near-infinite universes.**
- The **universe** is a list of galaxies, each seeded `hash(worldSeed, galaxyIndex)`, with a 32-bit index.
- An endgame **gate** (3.e.5) takes you to the next galaxy.
- So the count is billions of galaxies × millions of stars: near-infinite, as asked, and still all a function of the
  world seed.

**Star kinds** (our weights):

| Star | Share |
|---|---|
| Red dwarf | 50% |
| Orange | 22% |
| Yellow | 12% |
| White | 7% |
| Blue-white | 3% |
| Red giant | 3% |
| White dwarf | 2% |
| Pulsar | 0.5% |
| Black hole | 0.05% (core only) |

On top of that, **8% are pairs**, giving two suns in the sky, two shadows, and double sunsets.

**Planets per star:** 0 to 10, about 4 on average.
- Orbits widen by a factor of 1.4-2.0 each step outward.
- The **warm zone** sits at a distance proportional to √(the star's brightness).
- Gas giants sit beyond the **frost line**, with 0-6 moons. Belts are rare.

**Planet kind** comes from the temperature (from distance and brightness) and the size (random):

| Kind | Notes |
|---|---|
| Hot rock | |
| Desert | |
| Living world | warm zone only, 60% if it has water |
| Ocean | |
| Ice | |
| Volcanic | |
| Gas giant | |
| Dwarf | |

**Rare kinds:**
- **Locked worlds** keep one face to the sun forever. They have an endless day side and an endless night side, with
  life only in the ring of twilight between. This is a direct, playable result of "day and night from the orbit".
- **Rogue worlds** have no sun: dark forever, lit by aurora and glowing life.
- **Ringed worlds.**
- **Shattered worlds:** a broken planet, an asteroid realm with huge fragments.

**Living worlds** pick a biome **re-skin** (see 2.2: the same climate-and-relief grid with other blocks, plants and
creatures) and a creature family, by seed.

### 3.e.2 Ids, names and storage

**The body id** is 64 bits:

| Part | Bits |
|---|---|
| galaxy | 16 |
| sector x | 12 |
| sector z | 12 |
| star in sector | 6 |
| planet | 5 |
| moon | 4 |
| flags | 9 |

That is plenty for one galaxy's sectors. A wider galaxy can take bits from the flags.

**Names** come from syllable lists of our own. Planets get numerals and moons get letters. Players can **rename** a body
they were first to land on, and the name is saved in the world's space data.

**Saved:** only what changed.
- The realm folders of bodies someone built on.
- A small **space index** in `LevelInfo::data["space"]`: visited bodies, names, bookmarks, beacons, and which realm
  each body uses.

Everything else is made again from the seed.

### 3.e.3 The real stars in the home sky

- **The stars you see at night are the real neighbouring stars.** The brightest few hundred within 400 light-units are
  turned into sky directions. The rest of the field stays the hashed twinkle, for density.
- The galaxy's band across the sky comes from the disc's real direction.
- A **star chart** (the Moon's reward) names the bright ones. **Every star you can see is somewhere you can go**, and the
  map and the sky match.
- **Constellations:** the game joins bright neighbours into shapes and names them from our syllables. Players can redraw
  and rename them on the chart.

### 3.e.4 Warp

**The warp drive** is a ship part in three tiers:

| Tier | Range per jump |
|---|---|
| 1 | 12 light-units |
| 2 | 30 light-units |
| 3 | 80 light-units |

- **Each jump uses one warp charge.** Warp charges are made from **ring crystal** (Halo, in the home system's rings) and
  later from rarer crystals.
- **A jump takes about 15 seconds** in a **warp tunnel**: streaks of light and a rising drone from the synth. That hides
  the making of the new system, which is tiny anyway. You arrive at the edge of the target system and fly in on the system
  map as at home.
- **Danger rings.** Danger rises with distance from home:

  | Ring | Distance from home |
  |---|---|
  | 0 | the home system |
  | 1 | within 100 light-units |
  | 2 | within 400 |
  | 3 | within 1,500 |
  | 4 | within 6,000 |
  | 5 | further out |

  Each ring raises creature strength, adds rarer ores, and adds one hazard (heat, cold, poison air, radiation). This
  is the "difficulty laid over the seed" from 2.1, done as rings round *your* home so it always makes sense.

### 3.e.5 What gives other systems a reason

**Materials by ring.** Each ring has one signature material:

| Ring | Material | Tier |
|---|---|---|
| 1 | **fire opal** (volcanic worlds) | 6, a side-step to adamantite |
| 2 | **void glass** (pulsar systems' worlds) | |
| 3 | **starheart** (in the cores of shattered worlds) | **7**, above adamantite |
| 4 and 5 | rarer things for the magic and the enchanting | |

**Suits by ring.** Each ring's hazard needs a suit module. The modules stack and are each made from the previous ring's
material, as a ladder (2.2, 2.7).

**Places.**
- Derelict stations and wrecks in orbits.
- Ruins of the builders of the Silent Observatory on living worlds. The lore thread runs across systems.
- Alien villages on living worlds, with their own trades and the town system's day plans (part A1 of the earlier
  report).

**Encounters in a system's space.** These come now and then, about every 8-12 minutes of play while you are in orbit:
- a drifting **wreck** (a small zero-g realm, one of a set of hand-made layouts that we write);
- a **trader's barge**;
- a **pirate** skiff;
- an **anomaly** that leads to a puzzle room.

These reuse the dungeon piece kit from part A3 of the earlier report.

**The Builders' engines** are a story spine for the home system before the galaxy opens.
1. Every solid body of the home system hides an old engine room deep in its rock: under the Moon's maria, at the bottom
   of Rust's great canyon, under Glass's ice in the ocean, and in Brimstone's lava heart.
2. Power each one (it wants power from that body's own sources, so you learn each world's power), and it gives up one
   **engine key**.
3. With every key, the Silent Observatory's great lens wakes, and the **warp drive's plan** is yours.

This is the gate to 3.e. It also gives every home-system body a reason to be visited properly, not just mined. The
engine rooms are built from the dungeon piece kit (A3).

**The galaxy gate** sits at the galaxy's core. It needs starheart and a long trip, and it opens the next galaxy: a new
seed and a new disc. This is "near-infinite universes" as an endgame.

### 3.e.6 Risks

- **Saves.** A space index grows with visits; keep it lean. Realm folders only exist for bodies with builds.
- **Performance.** Making a system is microseconds. Making a body's chunks is the same cost as any land. The cost is the
  number of occupied realms (see the cap).
- **Multiplayer.**
  - Players in different systems are just more realms.
  - The galaxy is a pure function, so clients compute it themselves.
  - Body ids go over the network as 64-bit numbers.
- **Design.** Too many empty worlds feel the same. The re-skins, the rings' materials, and hand-made encounters and
  ruins carry the variety. Without them, "infinite" is just "big".

## 3.f Ship computers you program (optional, late; medium to large)

**The Ship Mind** is a block (or a ship part) that holds a tiny made-up computer of **our own design**. It is not a copy
of any published one. **Nothing in the game needs it.** It is a toy and a tool for players who like that sort of thing.

**The machine.**
- 16-bit words and **16 K words of memory**.
- **Six general registers**, plus a stack pointer and a program counter.
- A small instruction set of **about 30** operations: move, add, subtract, multiply, divide, and, or, xor, shifts,
  compare and branch, call and return, push and pop, and in and out to devices.
- **Interrupts** from devices.
- It runs **4,000 instructions per game tick** at most (120,000 a second at 30 ticks), on the host only.
- It is **deterministic**: given the same inputs it does the same thing, so it never needs syncing.

**Devices** on numbered ports. A program asks what is on each port:

| Device | What it does |
|---|---|
| **Screen** | 40 × 15 characters in 16 colours. A ship screen block shows it, and the client gets only the changed cells. |
| **Keyboard** | Keys typed while you sit at the screen. |
| **Clock** | Ticks, and the universal time. |
| **Navigation sensor** | Direction and distance to the bodies of the system and to beacons. |
| **Thruster bus** | Thrust per thruster group (block-built ships). |
| **Gyro** | Which way the ship faces. |
| **Docking clamp, doors and airlock** | Open, close and cycle. |
| **Life support** | Air and power levels. |
| **Redstone port** | **16 lines in and 16 out.** The bridge to everything DokuQuest already has: lamps, pistons, hoppers and machines. So the computer is also a **base computer** at home. |
| **Data disc** | A new item holding up to 4 K words of program or data. Discs can be copied, given and found. |

**Writing programs.**
- An in-game editor with a simple assembler.
- Programs live on data discs.
- **Library discs** turn up in wrecks and observatories: an autopilot, a docking helper, an airlock cycler, a star
  clock, a small game. Players learn from them.
- Mods can add a higher-level language that compiles to the same machine.

**Uses.**
- Autopilot to a beacon.
- A landing helper that holds the descent speed.
- Automatic airlocks.
- A mining drone's path (a later drone item).
- A puzzle kind for the dungeon kit (A3.10 of the earlier report): **a wreck whose door computer must be fixed** by
  editing a few lines on its screen.

**Safety and cost.**
- At most **64 running computers** per world. This is a setting.
- An instruction budget per tick, shared fairly.
- No access to files or the network.
- The program and memory are saved in the block's record, compressed.
- Players' code never runs on clients.

**Size:** the machine is small, the devices are medium, and the editor and screen UI are medium. **Risks:** low for saves
and the network, because it is deterministic, runs on the host, and only screen deltas are sent. It is a niche: build it
only after ships exist.

## 3.g The stages at a glance

| Stage | What the player gets | Size | Main risks |
|---|---|---|---|
| 3.b Hollow crystal | A Pocket Key without the Skylands | small | none |
| 3.a Skylands out | A simpler column, migration with a backup | medium-large | old saves, far-view ghosts |
| 3.c Home sky | A real sun, Moon, stars, planets, seasons and eclipses; falling stars and star iron | medium | light and night timing shifts |
| 3.d.1 Rocket and climb | Launch to orbit and back | medium | streaming on landing |
| 3.d.2 The Moon realm | The first other world, with real time zones | large | the far view in realms, wrapping |
| 3.d.3 Air, warmth, power | Suits, sealed rooms, solar, batteries, moon fuel | medium-large | gravity everywhere, room checks cost |
| 3.d.4 Orbit and the system map | The rest of the home system, stations | medium | occupied-realm count |
| 3.d.5 Block-built ships | Your own ship | large | moving bodies through saves |
| 3.e Galaxy | Other systems, warp, rings of danger, the gate | large | variety, save growth |
| 3.f Ship computers | Programmable ships and bases | medium | niche |

---------------------------------------------------------------------------------------------------------------------

# 4. The first five steps

1. **The celestial module and its test** (small).
   - Add `sim/celestial.*` and `data/space/home_system.json`, as in 3.c.1, 3.c.2 and 3.c.8.
   - It computes the sun with tilt and latitude, the Moon's orbit and phase, the planets' sky positions, the sidereal
     angle and eclipses, all from universal time.
   - `tools/test_celestial` checks the year, the day lengths at 40°, the 8-day Moon and that eclipses are found.
   - Nothing on screen changes yet.
2. **The real sky** (medium).
   - Move the sky renderer, `daylight()` and `isNight()` onto the module, behind the `realSky` rule (on for new worlds).
   - Turning stars round a pole star, a Moon that rises later each day with true phases, planets as moving lights,
     seasons in the sun's path, and eclipses that dim the light.
   - The almanac book.
   - Checked on screen at several days of the year.
3. **The hollow crystal and the Pocket Key** (small).
   - The geode heart, the item and block, and the three recipes moved off sky crystal (3.b), behind `genVersion` 29.
   - This can be done alongside step 1, because nothing depends on it.
4. **The Skylands out, with migration** (medium to large).
   - Layout 3 for new worlds, the legacy flag, and gating the 66 files' Skylands paths.
   - The migration dialog with the backup, the key remap, placed-only keeping, moving players out, and dropping the
     band's far-view summaries.
   - Tested on copies of real layout-1 and layout-2 worlds that have Skylands builds.
5. **Falling stars, meteorites and star iron** (small to medium).
   - Space reaches the ground (3.c.7): streaks, shards, craters with star iron, and showers on fixed days of the year.
   - Star iron takes gravitite's place in the tool ladder.
   - This gives players the new sky's first reward and the metal the rocket will need. It leads straight into stage
     3.d.1, the launch pad and the Pod Rocket.
