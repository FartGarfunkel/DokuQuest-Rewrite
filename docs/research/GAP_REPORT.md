# What DokuQuest lacks for the expansion: a gap report

Asked for on 2026-11-30 (docs/PLAN_TOWNS_DUNGEONS_SPACE.md): "analyse my game and the other decompiled games ... for what
other things we are missing in game ... other planet-style biomes, blocks and resources, mobs and anything really, in
preparation for the expansion update."

This report goes with docs/research/SPACE_IDEAS_2.md (the space design). Stage numbers ("stage 6") refer to its part h.

**How it was made.** DokuQuest's side was read from its data and generators: `data/blocks.json` (2,034 blocks),
`data/items.json` (3,370 items), `data/mobs.json` (185 creatures), `data/metals.json` and `data/tool_materials.json`, the
309 land biome files under `data/worldgen/biome`, the Ember Depths' lands (`gen/nether_lands.h`, `gen/nether_painted.h`),
the End's lands (`gen/dimgens.h`), the Underworld's cavern regions (`gen/underworld.cpp`) and the weather system
(`sim/weather.h`). The reference games were searched for biomes, planet kinds, ores, liquids, weather, creatures, tools,
vehicles and systems: a side-on space sandbox, a side-on dig-and-build game, a voxel space game, a planet-hopping survival
game and the rest of the folders. Everything below describes mechanisms in our own words and proposes our own content.
No names, numbers, art or text are taken from them.

**Value** (to the expansion): ★★★ needed for the space stages to work; ★★ makes the expansion feel full; ★ nice to have.
**Size:** *small* (a session or two), *medium* (several sessions), *large* (a branch of its own).

**House rules** for everything here: no hunger (food only heals); no phantoms and nothing that preys on sleepers;
creatures low-poly; tools, weapons, armour and suits procedural low-poly models; sounds from the synth; controller-first;
never name another game.

---------------------------------------------------------------------------------------------------------------------

## Contents

0. What DokuQuest already has (so nothing is added twice)
1. The ranked list
2. Planet biome types
3. Blocks and materials
4. Ores and resources
5. Creatures
6. Items, tools and weapons
7. Other systems
8. What it would take, all together

---------------------------------------------------------------------------------------------------------------------

# 0. What DokuQuest already has

The home world is already rich. The gaps are almost all **off-world**: other kinds of land, the materials and machines of
ships, and the systems that space needs (gravity, air, power).

| Area | What exists |
|---|---|
| Land | 309 imported land biome files (temperate, boreal, tropical, arid, alpine, wetland, coastal, ocean, rivers, caves), ten land variants (redlands, glacier, meadow, mossmire, thornscrub, highlands, tundra, seasonal, mushroom, dappled) |
| Deep | The Underworld's cavern regions: amethyst grottos, lush hollows, fungal halls, dripstone, frozen caverns, magma deeps, the sculk deep; old tombs; a lava sea at the bottom |
| The Ember Depths | Eight lands (crags, volcanic, sulphur, crystal, the old world, shelves, crystal plains, the old desert) and six painted lands (jungle, gravel desert, swamp, magma, soul plain, old warped) |
| The End | Sixteen lands, among them a chorus forest, blossoming spires, foggy mushroomland, glowing grasslands, crystal mountains, sulphur springs, an umbrella jungle, a shadow forest, an ice starfield, amber land, a megalake, lantern woods, painted mountains, a neon oasis, dragon graveyards |
| Alien-looking flora | Already in the End and the Depths: neon moss, crystal grass, umbrella moss, charnia in five colours, lamellarium, inflexia, glowing polypores, eye vines, jellyfish mushrooms. **A ready palette for alien worlds** |
| Metals | 13 metals and 6 alloys with melting points; tool tiers 0 to 6 (adamantite); 34 ore blocks |
| Liquids | Water, lava, acid |
| Weather | Rain, drizzle, snow, thunderstorms with lightning, sandstorms, blizzards, sea fog, ash in the Depths, wind, puddles, mist |
| Creatures | About 60 farm and wild animals, about 60 monsters (with fuselings per biome), seven dragon families, End creatures, many bosses |
| Weapons | Mixed-part tools and blades in every metal, bows, javelins, throwing knives and axes, a handcannon, a rocket launcher, magic tomes and staves, 159 potion items |
| Systems | Redstone (very complete), mechanical power on axles, moving structures, vehicles (boats, the sailing ship, carriages, minecarts), villages with quests, standing and day plans, magic and skills, prospecting, camping, the grappling hook, elytra, the real sky with orbits |

---------------------------------------------------------------------------------------------------------------------

# 1. The ranked list

| # | Gap | Value | Size | First needed |
|---|---|---|---|---|
| 1 | **Planet generators by kind** (the airless moon first) | ★★★ | large | stage 6 |
| 2 | **Gravity per realm** | ★★★ | medium | stage 6 |
| 3 | **The hazard model:** air, exposure, radiation, pressure | ★★★ | medium | stage 3 |
| 4 | **Sealed rooms and air** | ★★★ | medium | stage 3 |
| 5 | **Ship and station building blocks** | ★★★ | medium | stage 1 |
| 6 | **Electronics materials:** wire, circuit boards, cores, power cells | ★★★ | small | stage 2 |
| 7 | **Electric power** (generators, batteries, conduit, consumers) | ★★★ | medium | stage 7 |
| 8 | **Fuel liquids and the refinery** | ★★★ | medium | stage 4 |
| 9 | **New ores and the space metal ladder** | ★★★ | medium | stages 6, 9 |
| 10 | **The alien creature kit** (creatures from body plans) | ★★★ | large | stages 6, 9 |
| 11 | **Maps from orbit and the system map** | ★★★ | medium | stage 6 |
| 12 | **Weather per planet** | ★★ | medium | stage 6 |
| 13 | **Scanning, samples and a research codex** | ★★ | medium | stage 6 |
| 14 | **Powered tools:** mining laser, hull welder, scanner | ★★ | medium | stages 6, 7 |
| 15 | **Off-world places:** wrecks, probes, ruins, observatories | ★★ | medium | stages 6 to 10 |
| 16 | **Off-world farming:** alien crops, greenhouses | ★★ | small-medium | stage 6 |
| 17 | **Living-world re-skins** (alien palettes of the home biomes) | ★★ | medium | stage 10 |
| 18 | **More liquids:** methane, tar, biogel, healing springs | ★★ | medium | stage 9 |
| 19 | **A ground vehicle** (the rover) | ★★ | medium | stage 9 |
| 20 | **Helper drones** | ★★ | medium | stage 9 |
| 21 | **Space creatures** (void rays, rock mites, drift jellies) | ★★ | medium | stage 12 |
| 22 | **Modest energy weapons and turrets** | ★★ | medium | stage 12 |
| 23 | **Sounds and looks for vacuum and alien places** | ★★ | medium | stage 6 |
| 24 | **Blueprints** (copy and print builds) | ★ | medium | stage 7 |
| 25 | **Colonists** who move into rooms you build | ★ | medium | later |
| 26 | **Terraforming** a planet | ★ | large | later |
| 27 | **Hired crew and a ship pet** | ★ | small | later |

---------------------------------------------------------------------------------------------------------------------

# 2. Planet biome types

## 2.1 What the reference games do

- **Planet kinds as layered recipes.** The side-on space sandbox gives each planet kind a stack of layers (space, air,
  surface, under the surface, three underground layers, a core). Each layer has one main biome and a few secondary ones.
  About twenty surface kinds, from gentle gardens to magma, toxic seas, tentacled flesh and broken machine worlds, plus a
  set of small "detached" biomes dropped in anywhere: geodes, hives, giant flowers, bones, tar, steam springs, prisms,
  oases, swamps, bioluminescence. Each kind has a danger level.
- **One climate grid, re-skinned.** The voxel space game crosses six climates (arctic to tropical) with four reliefs
  (plains, hills, mountains, lakes), then dresses that grid in a planet theme: barren, crystal, earth-like, majestic,
  ocean, scorched, mushroom, slime, alien. A crystal planet's desert hills have the shape of an earth planet's desert
  hills, with other blocks, plants and creatures.
- **Small worlds with named surfaces** (the planet-hopping game): dunes and fissures on the dry world, glaciers and ice
  shards on the cold one, craters and flats on the moons. The hardest world's danger is mostly hostile plants.
- **Spreading land and special zones** (the side-on dig-and-build game): two kinds of blight that spread through blocks
  and a holy land that spreads against them; mushroom zones that glow; marble and granite caves; gem caves; a meteor
  crash zone; a sky layer where gravity thins.

## 2.2 What fits DokuQuest

- A planet realm is one 256-tall band. Each kind needs a generator. Most can be **an existing generator fed other
  numbers and palettes** (first report 3.d.2): the land biomes, surface rules, carvers, the painted Depths lands, the End
  lands, the floating-island code.
- The End's alien flora and the Depths' crystals are ready to dress new worlds.
- Each kind below lists its **blocks, plants, liquids, weather and hazards**, what it is built on, and a size.

## 2.3 The kinds

### Airless rock (the Moon, Pebble) ★★★

- **Crater fields.** Blocks: regolith (grey, soft, dug with a shovel), packed regolith, highland rock (pale), crater
  glass (black-green impact glass), ejecta boulders. Plants: none. Liquids: none. Weather: none; now and then a
  **micrometeor shower** that chips exposed blocks and stings (1 HP). Hazards: no air; +110 °C by day, −150 by night.
- **Dark plains.** Blocks: mare rock (dark, smooth), regolith over it, lava-tube mouths. Under them: **lava tubes**,
  long tunnels to explore, with glow mites.
- **Shadow craters** near the poles. Floors that never see the sun: −200 °C, frost fuel showing at the surface.
- **Built on:** a crater stamp over a low noise landscape; the carvers for lava tubes. **Size:** medium.

### Asteroid belt ★★

- Rocks of 4 to 40 blocks floating in zero gravity, in a bubble. Blocks: belt rock, iron-rich rock, ice-rich rock,
  carbon rock. Hazards: drifting rocks, rock mites, no air. **Built on:** the floating-island code, shrunk.
  **Size:** small-medium.

### Cold dust world (Rust) ★★★

- **Red dunes.** Blocks: red dust (falls like sand), oxide rock, oxide sandstone. Plants: rust lichen (an orange crust
  on rocks), dry stalk grass in sheltered hollows. Weather: **dust storms** (sight down to 16 blocks, a push from the
  wind, dust piling in hollows), **dust devils** (lift you and drop you). Hazards: thin air, −70 °C nights.
- **Canyons and dry riverbeds.** Blocks: layered red and ochre stone, **fossil blocks** (bones in stone), salt crust,
  salt flats. Liquids: **brine seeps** (salt water that stays liquid to −20 °C).
- **Polar caps.** Dirty ice, frost, and dry frost that fizzes away in sunlight.
- **Built on:** the Overworld's desert surface rules and badlands strata, red palette. **Size:** medium.

### Crystal world (Halo; crystal worlds elsewhere) ★★

- **Crystal forests.** Blocks: crystal soil, prism clusters, quartz spires, **crystal trees** (trunks of quartz, canopies
  of prism glass that throw coloured light). Plants: crystal grass (exists), chime flowers. Weather: **crystal hail**
  (shards that sting the unsuited), shimmering haze. Hazards: thin or no air, cold.
- **Great geodes.** The amethyst geode, scaled up into caverns you can walk into.
- **Built on:** the End's crystal mountains, the geode decorator. **Size:** medium.

### Ocean world ★★

- **Open sea.** Floating **kelp mats** you can walk on (they sag and drift), drift islands, coral. Weather: long storms,
  waterspouts, rolling fog. Hazards: deep water pressure (below 60 blocks), big swimmers.
- **Trenches.** Black water, glowing life, cold seeps with **methane ice**, abyssal pearls.
- **Built on:** the sea generator and the warm ocean biomes, deepened. **Size:** medium.

### Volcanic moon (Brimstone) ★★

- **Sulphur flats.** Blocks: sulphur crust (yellow), sulphur crystal (sulphur exists as a block and item), vents that
  puff **gas clouds**, lava lakes. Weather: **ash fall**, eruptions that throw burning lava bombs. Hazards: poison air,
  heat near lava (+250 °C).
- **Basalt towers.** Columnar basalt, obsidian fields, ember oil seeps.
- **Built on:** the painted Depths lands, re-coloured (first report 3.d.2). **Size:** small-medium.

### Ice shell world (Glass) ★★

- **Ice plains and ridges.** Blocks: clear ice, blue ice, pressure ridges, **crevasses** hidden under snow bridges that
  give way. **Geysers** that throw water up on a timer; it falls as snow. Hazards: −140 °C, no air.
- **The ocean under the ice,** 40 blocks down: dark water, glowing kelp, shell grazers, nebulite on the floor.
- **Built on:** a flat ice cap over the sea generator, the sculk deep's look below. **Size:** medium.

### Hot airless rock (Cinder) ★

- Scorched rock, **sunglass sand** (glassy, glittering), glass plains where the noon sun has melted the ground. The day
  side is +400 °C, the night side −170: you travel along the dusk line. **Built on:** the crater stamp, a hotter palette.
  **Size:** small.

### Toxic spore world ★★

- **Spore jungle.** Blocks: spore soil, **giant fungus trees** (stalks, caps, gills: a new wood), biogel pools, resin.
  Plants: puffballs that burst into poison clouds when stepped on, **lash vines** that grab, **spitter blooms** that spit
  acid, glowcaps. Weather: **spore fog** (poison, short sight). Hazards: poison air, heat and damp (+35 °C).
- **Hive caverns.** Wax and resin blocks, honey-like resin liquid, insect hives.
- **Built on:** the jungle biomes and the fungal halls with a new palette; the End's umbrella jungle flora.
  **Size:** medium.

### Hot cloud world (Veil) ★

- **Acid basins.** Black basalt, scorched stone, acid lakes (acid exists), sulphur crystal, cloudgold veins. Weather:
  **acid rain** (hurts anyone not sealed), constant lightning. Hazards: thick poison air, pressure 2, +300 °C.
- **Built on:** the Depths' sulphur springs land, hotter. **Size:** small-medium.

### Radiation world (other systems) ★

- **Glass plains.** Fused glass ground, glowing rock (radiation 1-3 near it), dead petrified trees, **rad pools** (a
  glowing liquid). Weather: flares, auroras by day. Hazards: radiation 3-4, no air. **Size:** small-medium.

### Dark rogue world (other systems) ★

- **Lightless forest.** No sun. Black soil and ice. All light comes from life: glowing moss, lantern trees, light-lure
  plants. Creatures hunt by your light. Hazards: −200 °C, darkness. **Built on:** the lantern woods and neon oasis
  flora, under a black sky. **Size:** small-medium.

### Shattered world (other systems) ★★

- **Fragments in the void.** Floating pieces of a broken planet, each with a sliver of some other kind's land on top,
  and **starheart** in the cores of the biggest. **Built on: the Skylands' floating-island generator**, which gets a
  second life here when the Skylands leave. **Size:** medium.

### Locked world (other systems) ★

- One side always day, one always night, a ring of twilight between. **Day side:** scorched glass. **Night side:** ice.
  **The twilight ring:** a living band of land biomes. A direct result of day and night coming from the orbit.
  **Size:** medium.

### Living alien worlds (other systems) ★★

- The home land biomes **re-skinned**: other grass and leaf tints, other trees (from the tree species data), other
  flowers, other creatures. Examples: violet woodlands (purple leaves, blue grass), red savanna, white-leaf taiga, a night
  jungle that glows. **Built on:** the land biomes and the colour maps; a palette per world. **Size:** medium.

### Small biomes dropped into any kind ★★

| Small biome | What it is |
|---|---|
| Geyser field | Vents that blow on a timer; standing on one when it blows throws you up |
| Tar pits | Black sticky pools that slow you and swallow items; fossils at the bottom |
| Bone field | Giant ribs and skulls of some huge old creature, half buried |
| Giant flowers | Flowers ten blocks tall; their pollen is a dye |
| Steam springs | Warm pools that heal slowly (1 HP every 3 s) and warm you |
| Salt flats | White crust, mirages, salt to mine |
| Meteor crater | A fresh crater with star iron and a short-lived glow |
| Wreck field | Pieces of old ships half buried, with salvage |
| Rust flats | The ruins of old metal works, oxidised red, with scrap |
| Fungal ring | A circle of giant mushrooms round a clearing |

## 2.4 What it would take

- One `WorldGen` type per kind ("body:moon", "body:dust", ...), each mostly configuration of existing generators (first
  report 3.d.2). The airless moon and the dust world first (stage 6), the rest in stage 9.
- About **80 new natural blocks** (4.3), each with a painted tile.
- A per-kind weather pool (7.5) and creature list (5).
- The far view working in body realms (first report 3.d.2).
- **Size:** large in total; each kind small to medium.

---------------------------------------------------------------------------------------------------------------------

# 3. Blocks and materials

## 3.1 What the reference games do

- **Ship and station kits:** hull plates in colours, light panels, grating, pipes, consoles, airlocks, lockers, cargo
  crates, fittings that come in a species' or faction's style. Broken versions of ship fittings that turn into working
  ones.
- **Liquids as resources and hazards:** fuel, tar, poison water, slime, a healing liquid, molten core rock, milk, jelly.
  Each has its own flow, colour and effect.
- **Voxels by planet kind:** each kind its own stones, soils, crystals and decorations.

## 3.2 Ship and station building blocks ★★★

What DokuQuest has that helps: concrete in 16 colours, iron bars, glass and panes, metal sheets, copper blocks that age,
lamps, redstone parts. What is missing:

| Family | Blocks |
|---|---|
| Hull | light hull plate, armoured hull plate, hull plate in the 16 dye colours (the paint system), hull corner and slope shapes, scorched hull plate (debris) |
| Glass | hull glass (as strong as hull plate), viewport frames |
| Floors and walls | grating, catwalk, deck plate, wall panel, panel with pipes |
| Doors | bulkhead door (sliding, powered), airlock door (seals), hatch (floor and ceiling), blast shutter |
| Light | strip light, emergency light (red, runs on its own cell), floodlight, status lamp (green, amber, red) |
| Fittings | cryo pod, bunk, locker, cargo crate, shelving, wall rack, galley stove, med bay bed, chair bolted to the deck |
| Screens and panels | status screen, breaker panel, room gauge, damage board, console, nav table, teleporter console, keypad |
| Ladders | ladder rungs that work in zero gravity, a grab rail |

## 3.3 Machines and ship parts ★★★

The parts listed in SPACE_IDEAS_2 f.3: keel, helm, thrusters (small and large), fuel tank, fuel hatch, generator,
battery, solar panel, life support, gravity plate, navigation core, landing gear, heat shield, teleporter pad (exists)
and console, jump drive, airlock cycler, sensors, turret, fuel scoop, power conduit. Plus the base machines: refinery,
fabricator, suit bench, charge point, air line post, beam pad.

## 3.4 Natural space blocks ★★★ / ★★

| Group | Blocks |
|---|---|
| Moons | regolith, packed regolith, highland rock, mare rock, crater glass, ejecta boulder |
| Dust worlds | red dust, oxide rock, oxide sandstone, salt crust, salt block, fossil block, dirty ice, dry frost |
| Ice worlds | clear ice, pressure ridge ice, snow bridge (gives way), frost fuel |
| Volcanic | sulphur crust, sulphur crystal, gas vent, gas shell, cinder rock |
| Crystal | crystal soil, prism cluster, prism glass, quartz spire, crystal log and canopy |
| Fungal | spore soil, fungus stalk, fungus cap, fungus gills, resin, wax, glowcap |
| Ocean | kelp mat, abyssal mud, methane ice, pearl clam |
| Hot and radiant | sunglass sand, fused glass, glowing rock, scorched rock |
| Dark | black soil, lantern tree log and glow leaves, lure bloom |
| Shared | fossil block, salt, star iron ore, belt rock, iron-rich rock |

## 3.5 Liquids ★★★ for fuel, ★★ the rest

DokuQuest has three liquids. Missing:

| Liquid | Flow | Effect | Use |
|---|---|---|---|
| **Deep crude** | very slow | burns if lit | fuel (SPACE_IDEAS_2 c.3) |
| **Ember oil** | slow | burns on contact, weaker than lava | fuel |
| Liquid methane | fast | freezes you (exposure ×3) | ice worlds' lakes |
| Tar | very slow | slows you to a crawl, swallows dropped items | tar pits, a road surface when set |
| Biogel | slow | heals 1 HP every 3 s while in it; the bucket makes med-gel | toxic worlds |
| Brine | normal | stays liquid to −20 °C | dust worlds; salt by evaporation |
| Rad water | normal | radiation 2 inside it | radiation worlds |
| Healing spring | normal, warm | heals slowly, warms you | steam springs |

## 3.6 Gases ★★

No gas simulation is needed. **Gas clouds** are short-lived volumes (a box with a colour and an effect: poison, burning,
blinding) that drift on the wind and fade. They come from vents, puffballs, broken gas shells and some creatures.

## 3.7 What it would take

- Every new block needs: a painted tile (the code-painted Doku tiles, and a mapping for the Base pack when it covers it),
  a sound material, hardness and tool tier, **a mass for ships** (SPACE_IDEAS_2 f.4), recipes and creative tabs.
- Hull plates in 16 colours come from the existing paint system, not 16 hand-made blocks.
- Liquids: one shared "slow liquid" path for crude, ember oil, tar and biogel (flow speed, colour, effect, burning);
  methane, brine and rad water as variants of water.
- **Size:** medium for 3.2 and 3.3 together (about 60 blocks); medium for 3.4 (about 80 blocks, mostly data and tiles);
  medium for liquids.

---------------------------------------------------------------------------------------------------------------------

# 4. Ores and resources

## 4.1 What the reference games do

- **A short ore list per planet kind,** by depth, with the rarest deepest (the voxel space game: six to eight per kind).
- **One signature metal per danger tier** (the side-on space sandbox), with a core-layer ore for the story.
- **Tech components** as a resource family everywhere: wires, circuit boards, batteries, chips. Every advanced machine
  needs some.
- **Biological resources** from creatures and plants: hides, chitin, gels, fibres, spores, used for armour, medicine
  and seals.
- **Salvage:** scrap and broken electronics from wrecks.

## 4.2 Metals and gems ★★★

From SPACE_IDEAS_2 c.4 and c.5:

| Material | Kind | Tier | Where | For |
|---|---|---|---|---|
| Star iron | metal | 4 (light) | home meteorites, ship debris | light armour, first hull plates |
| Moonsilver | metal | 6 (light) | the Moon | Mk2 suit, light hull, jump coil |
| Heliotite → **sunbrass** | ore → alloy with copper | 7 | Rust, Cinder | Mk3 suit, Mk2 engines, tools |
| Nebulite | metal | 8 | under Glass's ice | Mk4 suit, Mk2 jump drive, tools |
| Starheart | metal | 9 | shattered worlds | Mk5 suit, Mk3 jump drive, tools |
| Moon garnet | gem | — | the Moon | the +4% critical trinket (zanite's old job) |
| Fire opal | gem | 6 side | Brimstone | heat modules, fire weapons |
| Prism crystal | crystal | — | Halo, crystal worlds | lamps, lasers, sensors |
| Ring crystal | crystal | — | Halo | jump cells |
| Voidglass | crystal | 8 side | radiation worlds | radiation baffles, enchanting, weapons |
| Cloudgold | metal | 5 (soft) | Veil | computer cores, the Mk3 scanner |
| Sunglass | crystal sand | — | Cinder | solar panels Mk3 |
| Abyssal pearl | gem | — | ocean trenches | pressure braces |
| Umbral pearl | gem | — | rogue worlds | stealth gear, light-lure tools |

What it would take: entries in `data/metals.json` (melting points, tiers, the sunbrass alloy range),
`data/tool_materials.json` (tool heads, so the mixed-tool system makes every tool from them), ore blocks, the forge and
bloomery work as for any metal. **Size:** medium.

## 4.3 Electronics and components ★★★

**DokuQuest has redstone, but no electronics material.** Every ship system needs one. Our ladder, all made from home
materials at first:

| Component | Made from | Used in |
|---|---|---|
| Copper wire | 1 copper ingot → 4 wire, at a new **wire die** (a small hands-on station: pull the rod through) | everything electric |
| Circuit board | 2 copper wire, 2 redstone dust, 1 clay board (fired clay) | panels, screens, the fabricator |
| Logic core | 1 circuit board, 1 gold ingot, 2 quartz | navigation core, computers, the teleporter |
| Power cell | 2 copper, 1 zinc, 1 redstone, 1 acid bucket's worth (or ember oil) | batteries, suit energy, the emergency lights |
| Coil | 4 copper wire, 1 iron ingot | thrusters, drive coils, the jump coil (with moonsilver) |
| Lens | 1 glass, polished at the grindstone (exists) | the teleporter focus, lamps, lasers (prism lens later) |
| Seal | slimeball or resin, leather | suits, airlocks, hatches |
| Servo | 1 coil, 1 iron gear | landing gear, doors, suit servo legs |

Higher grades swap in space materials: a cloudgold logic core, a moonsilver coil, a prism lens. **Size:** small (data,
recipes, one station).

## 4.4 Fuels ★★★

See SPACE_IDEAS_2 c.3: deep crude, ember oil, frost fuel, gas pockets, methane ice, the cloud scoop, fuel cells, jump
cells. **Size:** medium (the liquids and the refinery).

## 4.5 Biological resources ★★

| Resource | From | For |
|---|---|---|
| Spores | puffballs, spore soil | spore filters, dyes, a poison |
| Biogel | biogel pools, gel creatures | med-gel, seals, repair foam |
| Chitin | beetles and crawlers | light armour plates, suit padding |
| Alien hide | alien grazers | leather for suits (tanned as today) |
| Resin | fungus trees, hives | seals, varnish, amber-like glass |
| Glow sap | glow mites, glowcaps | light paint, glowing dye, lamp fuel |
| Fungus wood | giant fungus trees | a new wood family (planks, doors, furniture) |
| Crystal wood | crystal trees | a glassy wood family |

## 4.6 Salvage and data ★★

- **Scrap** (from scorched hull plate, wrecks, broken machines): melts into iron at the bloomery; the hull welder uses it.
- **Salvaged electronics:** take apart at a work table for wire and boards.
- **Data shards:** found in wrecks and ruins. Read one at a console for lore, a planet's location, or a blueprint.

## 4.7 Samples for research ★★

Samples (a rock, a plant, a creature scan) taken with the sample kit or the scanner fill the codex (7.6) and give
**research points** that unlock blueprints at the fabricator. One sample of each new thing counts.

---------------------------------------------------------------------------------------------------------------------

# 5. Creatures

## 5.1 What the reference games do

- **Creatures from body plans** (the side-on space sandbox). A few body plans (small and large two-legged, small and
  large four-legged, small and large flyers, small and large swimmers), heads, bodies and tails as parts, a colour
  palette per planet kind, and attack kinds (fire, ice, electric, poison, plain; close or ranged). Every planet gets
  its own creatures for free.
- **Named creatures in tougher variants** (the voxel space game): each creature has three variants for harder worlds,
  often with an alien set numbered by planet.
- **Space has its own creatures:** fairy-like flyers, bat-like hunters, living rocks, spiny mines.
- **Friendly snails that give a boon** when befriended: light, air, power or protection (the planet-hopping game).
- **Dangerous plants** as a world's main hazard (the same).

## 5.2 The alien creature kit ★★★

A low-poly kit that builds creatures from parts, using the creature rig code (`sim/creature_rig.*`,
`assets/creature_lowpoly*`):

| Part | Choices |
|---|---|
| Body plan | small four-legged, large four-legged, two-legged, six-legged crawler, eight-legged crawler, serpent, flyer (wings), floater (a gas sac), burrower, swimmer |
| Head | horned, beaked, eyeless, many-eyed, jawed, trunk, crest |
| Back | plates, spines, shell, sail, crystals, fungus |
| Tail | none, club, whip, stinger, fan |
| Palette | per planet kind (rust reds; crystal blues; spore greens and purples; ash greys) |
| Attack | bite, charge, leap, spit (acid, fire, ice, poison), sting, burrow-ambush, glow lure |
| Brain | grazer, herd, pack hunter, ambusher, territorial, skittish, light-hunter, sound-hunter |

- **Tiers:** each kit creature comes in its base form and three tougher variants (more health, bigger, a brighter
  palette, a second attack) for H1 to H5 worlds.
- **Generated per planet** from the planet's seed: 3-5 peaceful kinds, 2-4 hostile kinds, 1 big creature.
- **Hand-made signature creatures** on top (5.3), so each kind of world has a face.
- **Size:** large (the kit, the brains, spawning per planet); then each signature creature small.

## 5.3 Signature creatures by planet kind ★★

| World | Peaceful | Neutral | Hostile | Big |
|---|---|---|---|---|
| Airless moon (H1) | regolith hoppers (leap high in low gravity; drop shell plates) | glow mites (lava tubes; swarm if disturbed) | dust crawlers (rise from the dust at footsteps; sneaking keeps them down) | the crater warden (armoured, guards moonsilver in great craters) |
| Cold dust world (H2) | dune skimmers (glide on storm winds) | rust beetles (eat loose iron; drop oxide, a red pigment) | sand lurkers (ambush from dunes) | the canyon wyrm (a burrower at the bottom of the great canyon) |
| Crystal world (H2) | prism moths (drawn to light; drop prism dust) | chime snails (befriend one: it glows and follows) | shard golems (crystal; arrows bounce; hammers and maces shatter them) | the geode heart (a crystal giant asleep in a great geode) |
| Ocean world (H2) | raft turtles (huge, slow; you can stand on their shells) | reef crabs | trench eels, lantern anglers (lure with light in the deep) | the deep leviathan (seen far off; fought in a trench) |
| Volcanic moon (H3) | sulphur crabs (eat sulphur; drop crystals) | ash hoppers | magma slugs (leave burning trails), vent spitters (spit fire from vents) | the forge titan (a lava-veined giant in the caldera) |
| Ice shell world (H3) | shell grazers (under the ice) | geyser sprites (harmless, ride the plumes) | ice eels, frost weevils (out of crevasses) | the hollow mother (under the shell) |
| Toxic spore world (H3) | puffball grazers, spore deer | swarm flies | stalker cats (camouflaged), lash vines and spitter blooms (plants) | the bloom queen (a hive's heart) |
| Hot cloud world (H4) | cloud floaters (ride the hot updrafts) | acid striders (walk on acid lakes) | slag hounds | — |
| Radiation world (H4) | — | crystal leeches | glow hounds (radiation 1 round them) | the pale colossus |
| Dark rogue world (H5) | glowmoss grazers | — | lantern stalkers (hunt by your light: turn your lamp off and they lose you), blind crawlers (hunt by sound: sneak) | — |
| Shattered world (H5) | — | void rays | fragment sentinels (old builders' machines) | the starheart guardian |

**Mounts:** one rideable creature per living world (a stilt strider on spore worlds, a dune skimmer on dust worlds), using
the riding code that horses use. **Boons:** befriended chime snails and similar small creatures give a boon nearby (light,
air, warmth), as small helpers rather than pets that need care.

## 5.4 Space creatures ★★

| Creature | What it does |
|---|---|
| Void rays | huge, slow, peaceful; they nudge ships; attack one and it rams |
| Rock mites | living rocks that latch onto hulls and chew blocks; knock them off on a spacewalk |
| Drift jellies | float in bubbles near gas giants; sting if touched; drop jelly (a light source) |
| Star moths | small lights that follow ships; harmless; a sign of a nearby station |

## 5.5 Machines ★★

- **Security drones** in derelicts (small flyers with a stun beam), **turret nodes**, the old builders' **sentinels**.
- **Helper drones** (6.6) are machines too, never creatures.

## 5.6 Rules

- No phantoms, nothing that hunts the sleepless, nothing that preys on sleepers.
- Spawning per planet by light, depth, biome and temperature, like home spawning.
- Low-poly bodies built by the kit; sounds from the synth with an "alien" profile per planet kind.

---------------------------------------------------------------------------------------------------------------------

# 6. Items, tools and weapons

## 6.1 What the reference games do

- **A mining tool that is a beam or drill,** upgraded with modules (range, damage, tier). A terrain tool that digs and
  fills in a smooth shape.
- **A scanner** that shows ores and creatures, in tiers.
- **Energy weapons and guns** in tiers, with modules for damage, rate and explosion.
- **Ground vehicles** (speeders, rovers, hoverbikes, mechs) bought or built.
- **Drones** that scan, light and mine.

## 6.2 Tools ★★

| Tool | What it does | Tiers |
|---|---|---|
| **Mining laser** | a beam that breaks blocks at range 4-8; uses suit energy; fast on soft rock, slow on hard; its tier caps what it mines | Mk1 (copper coil, iron), Mk2 (moonsilver), Mk3 (prism lens) |
| **Hull welder** | fills gaps in a hull with patch plate from scrap or metal | Mk1-2 |
| **Wrench** | fixes faulted ship systems; turns and picks up ship parts without breaking them | one |
| **Scanner** (handheld) | ping: ores and creatures in a radius show through walls for 6 s; aim it at a thing to scan it into the codex | Mk1 16 blocks, Mk2 32, Mk3 48 |
| **Sample kit** | takes a sample of a block, plant or creature for research | one |
| **Flare gun** | lights an area for 60 s; distracts light-hunters | one |
| **Tow cable** | ties a vehicle or a drifting thing to your ship or rover | one |
| **Gas tap** | taps a gas pocket safely | one |

The prospector's pick (it exists) stays the cheap, early way to find ores. All tools are procedural low-poly models
built from parts, as the mixed tools are today.

## 6.3 Weapons (kept modest) ★★

| Weapon | Notes |
|---|---|
| Energy pistol, energy rifle | use suit energy or a power cell; no ammunition to carry |
| Plasma cutter | a short melee blade of energy; also cuts hull plate |
| Stun baton | stuns machines and small creatures |
| Grenades | frag, sticky, and a pulse that stops drones |
| Deployable turret | a small tripod gun that guards a spot for 2 minutes |
| Ship turret | the seat and gun of SPACE_IDEAS_2 f.3 |

Built from parts (frame, emitter, cell, sight) like the mixed tools, so they are procedural and come in every space metal.

## 6.4 Consumables ★★

Air canister, med-gel, antirad tonic, thermal pack (warmth for 60 s), cooling pack, stim (sprint for 30 s), flares,
repair foam (seals a hull hole for 5 minutes), pack canister, ration pack (heals; there is no hunger).

## 6.5 Gear ★★★

The suit, its modules and the packs: SPACE_IDEAS_2 b.

## 6.6 Vehicles and drones ★★

- **The rover:** a six-wheeled ground vehicle with two seats and a 27-slot hold, a small battery charged from fuel cells,
  a lamp, and a winch (the tow cable). Built at a fabricator; carried in a ship's hold as an item (it unfolds). Built on
  the carriage and boat code (`sim/vehicles.h`). **Size:** medium.
- **Helper drones:** a lamp drone (follows you and lights the way), a scan drone (pings ores now and then), a mining drone
  (slowly mines a vein you mark and brings the ore back), a cargo drone (carries a chest's worth between your base and your
  ship in the same realm). **Size:** medium.
- **Later (★):** a hoverbike; a walker mech.

---------------------------------------------------------------------------------------------------------------------

# 7. Other systems

Each entry: what is missing, the mechanism behind it, and what it would take.

## 7.1 Gravity per realm ★★★

- Missing: `GRAVITY = 28` is one constant (`sim/player.h`). Low-gravity moons and zero gravity in space need a value
  per realm.
- Mechanism: one number per world; the side-on dig-and-build game also thins gravity near the top of the world.
- Take: `GRAVITY × world.gravity` for players, creatures, items, falling blocks and particles; fall damage from impact
  speed; zero gravity movement (floating, push-offs, the thruster pack). Hunt every use of the constant. **Medium.**

## 7.2 The hazard model ★★★

- Missing: body warmth, radiation, pressure, air outside water.
- Take: SPACE_IDEAS_2 b.7 (five numbers per place; exposure, dose, pressure, air). **Medium.**

## 7.3 Sealed rooms and air ★★★

- Missing: no test for an enclosed room.
- Mechanism: a capped flood fill decides whether a room is enclosed (the calendar survival game, first report 2.7).
- Take: the room test (first report 3.d.3), redone only for a changed room; air makers; airlocks; breaches.
  **Medium.**

## 7.4 Electric power ★★★

- Missing: power today is axles turning (`sim/machines.h`). Ships need electric power: sources, storage, wires and
  consumers with priorities.
- Mechanism: networks of sources and consumers; batteries buffer; solar by day; generators burn fuel (the planet-hopping
  game).
- Take: a power network like the axle components (join conduit, sum sources, share to consumers by priority), the
  breaker panel, batteries, generators, solar panels, charge points. **Medium.**

## 7.5 Weather per planet ★★

- Missing: weather kinds exist for home lands only.
- Mechanism: a weighted weather pool per biome or planet, each kind fading in and out (the side-on space sandbox: acid
  rain, ash, dust storms, crystal rain, hail, meteor showers, snowstorms, space dust, junk storms, wind).
- Take: a weather pool per planet kind in `planet_kinds.json`; new kinds: dust storm (exists as sandstorm: reuse),
  acid rain, ash fall (exists in the Depths: reuse), crystal hail, spore fog, methane snow, micrometeor shower, ion
  storm, geyser eruptions, solar flare. Their particles in `render/weather_fx`. **Medium.**

## 7.6 Scanning, samples and the codex ★★

- Missing: a record of what you have found off-world. The compendium (`data/compendium.json`) and a bestiary idea
  (RESEARCH_IDEAS B1.5) exist.
- Mechanism: scanning things adds them to a log and gives points that unlock plans (the planet-hopping game's research;
  the voxel space game's scanner).
- Take: codex entries per block, plant and creature; research points; blueprints unlocked at the fabricator.
  **Medium.**

## 7.7 Maps from orbit and the system map ★★★

- Missing: maps only cover the home land.
- Take: a planet map made from the generator's samples (coarse, fast), shown at the nav table and the teleporter
  console, with landing spots, beacons and found places; the system map at the nav table (bodies where the clock says
  they are); the star chart. Built on `sim/maps.h` and the far view's colours. **Medium.**

## 7.8 Places off-world ★★

- Missing: structures exist only at home.
- Take, with the dungeon piece kit (RESEARCH_IDEAS A3): crashed probes (loot, a data shard), wrecks (a small dungeon),
  the old builders' ruins (the Silent Observatory, engine rooms: first report 3.e.5), alien villages on living worlds
  (the A2 kit in new styles), mining outposts (a small station on the ground), derelict stations. **Medium**, then data.

## 7.9 Events ★★

- At home: meteor showers and falling stars (first report 3.c.7), the debris sites (SPACE_IDEAS_2 a.7).
- Off-world: distress signals (a beacon leads to a wreck with someone to rescue), solar flares, ion storms, the passing
  trader, a pirate skiff (modest), eruption days on volcanic moons.
- Take: a small scheduler per realm, like the weather's fronts. **Small to medium.**

## 7.10 Off-world farming ★★

- Missing: crops grow only in home conditions.
- Take: greenhouse rules (crops grow in sealed, lit, warm rooms anywhere); alien crops that need alien soil (spore
  melons on spore soil, frost tubers in cold, sun reeds in strong light); breathleaf (air plant). Food heals; no
  hunger. **Small to medium.**

## 7.11 Pipes and pumps ★

- Buckets are enough at first. Later a pump and pipe for moving fuel between a base's tanks and a ship. Built like
  conduits. **Medium.**

## 7.12 Blueprints ★

- Save a build as a plan; print it from materials; share plans as text. SPACE_IDEAS_2 f.7. **Medium.**

## 7.13 Logic additions ★

- Keypads (a code opens a door), sensors (air, fuel, contact, power), wireless links (the radio). All as redstone
  parts. **Small.**

## 7.14 Fast travel ★★

- Beam pads at home (SPACE_IDEAS_2 a.5), relay gates between stations (e.3), the ship's teleporter to what it orbits.
  Built on waystones (`sim/travel.h`). **Small** once the beam exists.

## 7.15 Death and recovery off-world ★★

- Graves exist (`makeGrave`). Add: the respawn chain (ship bunk, station med bay, bed), the grave marked on the
  compass in any realm, ships never lost. **Small.**

## 7.16 Colonists, terraforming, crew and pets ★

- **Colonists:** a beacon in a room you built draws townsfolk to live there; they give jobs and trade (the A1 day plan).
  **Medium.**
- **Terraforming:** a late machine that slowly turns a planet's land toward another kind (grows grass on regolith,
  thickens air). **Large.**
- **Hired crew and a ship pet** (SPACE_IDEAS_2 f.6). **Small.**

## 7.17 Sounds and looks ★★

- **Vacuum sound:** outside air, sounds are muffled to what you touch (the synth's filters); your breathing and suit
  hum come forward. Inside a sealed room, normal sound.
- **Alien ambience** per planet kind, made by the synth from new profiles.
- **Painted tiles** for every new block; **low-poly models** for every creature, tool, weapon, suit and pack, built
  procedurally.
- **Size:** medium, spread over every stage.

---------------------------------------------------------------------------------------------------------------------

# 8. What it would take, all together

| Group | Value | Size | Mostly |
|---|---|---|---|
| Planet generators (2) | ★★★ | large | configuration of existing generators, new palettes |
| Ship and station blocks, ship parts (3.2, 3.3) | ★★★ | medium | blocks, tiles, block entities, panels |
| Natural space blocks (3.4) | ★★★ / ★★ | medium | data and tiles |
| Liquids (3.5) | ★★★ / ★★ | medium | one slow-liquid path and variants |
| Metals, gems, electronics, biologicals (4) | ★★★ | medium | data, recipes, one wire die |
| Creature kit and signature creatures (5) | ★★★ | large | the kit, brains, spawning; then each creature small |
| Tools, weapons, consumables, vehicles, drones (6) | ★★ | medium each | procedural models from parts |
| Gravity, hazards, sealed rooms, power (7.1 to 7.4) | ★★★ | medium each | sim systems |
| Weather, codex, maps, places, events, farming (7.5 to 7.10) | ★★ / ★★★ | medium each | sim and data |
| Sounds and looks (7.17) | ★★ | medium | synth profiles, tiles, models |

**The order that follows the space stages:**
1. Stages 1 to 3: ship blocks and panels (3.2), electronics (4.3), the hazard model and sealed rooms (7.2, 7.3).
2. Stage 4: deep crude, ember oil and the refinery (3.5, 4.4).
3. Stage 6: gravity per realm (7.1), the airless moon (2.3), moon blocks and creatures, the maps (7.7), vacuum sound.
4. Stage 7: electric power (7.4), blueprints (7.12).
5. Stage 9: the other home-system kinds, the creature kit, the metal ladder, weather pools, the rover and drones.
6. Stages 10 to 12: living-world re-skins, the far kinds, space creatures, weapons.

**What reuses what:** the land biomes, surface rules and carvers make most planets; the End and the Depths give alien
flora; the floating-island code makes the shattered worlds and asteroids; the village and dungeon kits make stations,
wrecks and ruins; the mixed-tool parts make every new tool and weapon procedural; the creature rig makes the kit; the
paint system colours the hulls; redstone wires the ships. Very little has to start from nothing.
