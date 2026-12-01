# Planets, fuel and travel: what the reference games do, and what DokuQuest should do

Research notes for the next space stages: fuel and resources, the first planets and moons, and travel between them
(stations after). They check parts **c**, **d** and **e** of `SPACE_IDEAS_2.md` against how the reference games actually
work, with their real numbers and data shapes, then turn that into cards, chains and screens DokuQuest can build with the
generators, blocks and creatures it already has. Mechanics and numbers only: no code, data, text or art was copied.

Reference games are named by letter only (the same letters as `SUIT_AIR_PACK_NOTES.md`):

| Letter | What kind of game | What it gave these notes |
|---|---|---|
| A | side-on 2D space sandbox with a crew ship | fuel tank and jump cost, the three-level star map, planet kinds by danger tier, the ore window, hazard packs, ship tiers, stations |
| B | 3D planet-hopping game with a backpack | the planet card, the resource chain between worlds, launch thrusters, landing zones |
| C | voxel space game | ores by planet theme and depth in a 256-tall column, batteries and warp cells, three flight speeds, station contents |
| D | side-on dig-and-build game | pick-power gates, one-of-two metals per world, ore seeded by events, meteorites |

Units: DokuQuest blocks (1 block ≈ 1 m, gravity 28 b/s², jump 8.6 b/s, a home day 20 minutes).

---------------------------------------------------------------------------------------------------------------------

## 1. Fuel

### 1.1 What the references do

**A: one tank, a flat cost per jump, free travel inside a system.**
- The ship's tank holds **1,000** fuel units. A jump to another star costs a flat **100** (ten jumps a tank), whatever the
  distance in this build. Travel between the planets of one system costs **nothing**, so nobody is ever stranded.
- A crew mechanic cuts the jump cost by **10%** each (`cost × (1 − efficiency)`); a crew engineer adds ship speed.
- Fuel goes into a **fuel hatch**: a 6-slot container aboard that turns items into units. Values per item: the fuel
  liquid **1**, a fuel crystal **2**, a radioactive ore **10**, a refined fuel rod **25**. No refining is needed for
  the basic fuels; the richer fuels are mid-game ores.
- **Where:** fuel exists only on the airless moon kind. Its caves are seeded with fuel-liquid pools (cave liquid at a
  seed density of 3.5), and fuel crystals are the moon's only ore, in every layer from the surface down (weight 0.9). The
  moon's core layer has no ore at all. Moons have gravity 20 against 80-100 on planets, threat 1, no air.
- **Carrying fuel is dangerous there.** Holding raw fuel on a fuel moon summons a pursuing spirit. Its reach grows with
  the square root of the amount carried (full at 5,000 units): the haze reaches 25 to 50 tiles, and it does up to 80
  damage a second within 15 tiles. You mine, then hurry home.
- **The confirm dialog** names the cost: "this jump uses N fuel", or the shortfall in red with the jump button refused.

**B: launches, not distance.**
- A shuttle needs a thruster. The cheap one is **consumable: 4 launches**, then it is spent. The durable one never wears
  out but burns a **refined liquid fuel** made in a chemistry station from a mined mineral plus a gas collected from the
  air (each planet has its own gases).
- The shuttle carries **power and oxygen** for the crossing.

**C: a battery for flying, a cell for each jump.**
- Ordinary flight (over a planet, in space, cruising) draws the ship's **battery**. Battery capacity by mark:
  **300, 600, 1,200, 2,400, 2,700, 3,200, 4,800** (doubling to Mk4, then small steps). Every engine burns 0.15 per unit.
- A battery is crafted from four parts: an energy capsule, a connector (gold, silicon, tin), **one ingot of a deep
  radioactive metal**, and **two cold-plasma cells** (each cell is two water, and water comes from melting ice or snow).
  The Mk2 battery takes four of each better part. So fuel = deep ore + ice.
- A **jump spends one warp cell**. The cell is dear on purpose: 16 cold-plasma cells, 8 energy capsules, 8 gem plates
  (each plate one of four gems) and 16 radioactive ingots. Price **1,008** against **5 to 80** for batteries.
- Engines set a **warp range**: 1.0 / 1.1 / 1.2 / 1.3 / 1.5 by Mk. Jumps follow a route through neighbouring stars.
- **Smelting time by tier:** 8 s (tier 1 ores), 12 s (tier 2), 16 s (tier 3), 20 s (tier 4); 2 or 3 furnace fuel each.
  Ice or snow to water, and sand to glass, take 2 s.

### 1.2 Patterns

- **Fuel lives where the player must go anyway**, underground or in the cold: the first airless moon (A), deep ore and
  ice (C). **Richer fuels come later** and are worth more per item (A: 1, 2, 10, 25).
- **Two levels of cost.** Local travel is free or cheap (A free, C battery); leaving the system takes a big, separate
  consumable (A 100 units, C one warp cell). The cost is always shown before you commit, the shortfall in red.
- **Never stranded.** A: in-system travel is free. C: batteries are cheap. B: the consumable thruster is printable
  anywhere you have the materials.

---------------------------------------------------------------------------------------------------------------------

## 2. Travel UX

### 2.1 What the references do

**A: the navigation console, three zoom levels.**
- **Universe → system → planet.** The universe view is fixed in scale; the system view zooms 0.3 to 1.0; the planet view
  5 to 13. The universe is drawn 1,000 times smaller than a system.
- **Universe:** hovering a star shows its name, its kind and *visited* or *unexplored*. You zoom into a system only if it
  has been mapped. Choosing another star asks for the jump (cost dialog). Constellation lines join stars.
- **System:** orbits drawn as rings, your ship as an icon on its orbit, the target's orbit in green. Pick a planet to
  see its card; travel there costs nothing and takes a few seconds (ship speed 30 map units a second, 3 s to depart).
- **Planet card:** a threat word (none, low, moderate, dangerous, extreme, colour-coded), icons for the ores present, the
  weather kinds, the hazards (no air, cold, heat, radiation, toxic) and one of three flavour lines for that kind.
- **Extras:** bookmarks with icons, a coordinates box, "show my ship", "show my quest target".
- **During a jump:** speed-up 2.4 s, flight 4 s, slow-down 2 s, sound lead-ins of about 2 s; a "travelling" label
  pulses on the map. You arrive at the edge of the new system (120-140 map units from the star) and fly in.
- **The ship never lands.** You beam down: 1 s out, 1 s in. You can beam back up **anywhere**; mission places either warn
  first (most of them) or forbid it.

**B: launch, orbit, landing zone.**
- Pick a planet on a system view, launch, cross in a short flight, then **"select landing zone"** on the planet below.
  A slope check refuses steep spots ("landing zone too steep"). Landing pads you have built are listed as targets too.
- Respawning while in orbit destroys the shuttle and everything in it (the game warns first).

**C: three speeds and a charge.**
- Speeds for the small Mk1 ship: **52** low over a planet, **614** in space, **38,400** cruising (about 1 : 12 : 740).
  Each Mk adds about 12%. Cruise needs a **charge**: 6 s for small ships, 4 s at Mk5, 10-14 s for the biggest hulls.
- A galaxy map, a system map and a planet map, with fog of war on planets and landing beacons as return points.

### 2.2 Patterns

- **Zoom is the structure of the screen** (galaxy, system, body), and **every body has a card** before you go.
- **The trip is short.** A's hops take seconds, its jumps about 10 s; C's charge 4-14 s; B makes the crossing a quiet
  cinematic. None ask the player to wait minutes.
- **Arrival is orbit; landing is a second choice** of where (B's zones, A's beam). Coming back is easy: beam up anywhere
  (A), pads and beacons (B, C).

---------------------------------------------------------------------------------------------------------------------

## 3. Planets

### 3.1 A: kinds by danger tier

| Tier | Kinds (3 per tier) | Hazard |
|---|---|---|
| 1 | gentle garden; airless moon; barren rock; asteroid field | moon and asteroids airless |
| 2 | forest; desert | — |
| 3 | savanna; snow; ocean | — |
| 4 | jungle; toxic; alien | **radiation** |
| 5 | arctic; tundra; perpetual night | **cold** |
| 6 | volcanic; magma sea; burnt city | **heat** |

- **Hazard effects:** cold slows you to 60% and drains energy (2.5 a tick), then 5 damage a tick once energy is gone;
  heat does 5 damage every 0.5 s, ignoring armour; radiation caps your health at 15% of max; airless drains breath.
- **Sizes** (width × height in tiles; the width wraps): tiny 1,000 × 2,000, small 3,000 × 2,000, medium 4,000 × 3,000,
  large 6,000 × 3,000. **Gravity** 80 for tiny and small, 100 otherwise, **20 for moons, 0 for asteroid fields**.
- **Day length** 700 to 1,000 s, picked per world.
- **Layers** of every world: space, air, surface, subsurface, three underground layers, core. Each layer has a primary
  region, one secondary region (0.5-0.8 its size) and sub-regions. Small worlds get one surface dungeon.
- **Weather pools** per kind, weighted: the moon 70 clear / 7 glowing rain / 3 meteor showers; desert 98 clear /
  2 sandstorm; volcanic 85 clear / 12 ember / 3 ash; toxic 40 clear / 60 acid rain; arctic 20 clear / 50 snow / 30 storm.
- **Stars:** a slow noise over the galaxy picks each star's colour, so neighbours share a danger. Five colours, each a
  tier mix where the top tier is 70% and the one or two below share the rest: tiers 1-2, 2-3, 2-4, 3-5, 4-6.
- **Orbits:** inner orbits 2-5 (50% filled), middle 6-7 (25%; gas giants, whose moons are living worlds), outer 8-10,
  and an eleventh orbit for a special place. Up to 3 moons each. Gas giants cannot be visited.
- **Names:** star name + a Roman numeral per planet; moons add a letter (a, b, c...).
- **Identity per world from its seed:** one of nine hue shifts (45° steps) of the kind's palettes, one of about five sky
  colour sets, three horizon masks out of 25, the size, the day length.
- **The starting system is chosen, not random:** a tier-1 gentle small world within 500 units of the origin, in a system
  that also holds a tier-2 forest and a tier-2 desert. The first steps all sit in the first system.

### 3.2 B: a hand-made system and its cards

Seven bodies: a gentle home world, its airless moon, a dry world, a forested exotic world and its thick-air moon, an icy
world, and a choked toxic world. Each body's card has exactly five lines:

| Line | Values |
|---|---|
| Notable resources | two minerals (primary, secondary); the hardest world has **none**, only gases |
| Gases | 0 to 4 kinds, for the chemistry station (the airless moon has none) |
| Description | air (none, thin, average, thick, choked) + two words of land ("bare rock, pockmarked") |
| Hazards | easy, medium, hard, very hard |
| Power | sun and wind, low to very high (what energy you can make there) |

**The resource chain:** each world's secondary mineral is another world's primary. The six minerals form two loops of
three (inner worlds, outer worlds). You can find a little of everything nearby, but plenty only where it is primary.

### 3.3 C: one climate grid, nine themes, a 256-tall column

A world record holds: a seed; side length (4,096 for all); sea level (−100 means no sea); ore abundance 0.17 to 0.25;
temperature at the equator (−25 to +30 °C), the drop toward the poles, a drop of 10 with altitude; difficulty 1 to 5;
how alien the life is (earthly, mild, full); meteor showers (frequency 15 to 38); an air look; a **theme** (barren,
crystal, earth, majestic, ocean, scorched, mushroom, slime, alien); and 3 to 5 reliefs (desert, plains, mountains, hills,
lake). The theme re-dresses the same climate and relief shapes with other blocks, plants and creatures.

---------------------------------------------------------------------------------------------------------------------

## 4. The resource ladder

### 4.1 A: the ore window

Each world's threat picks a row. Weights by depth (subsurface / middle / deep; the core layer is like deep):

| Threat | This tier's metal | Last tier's metal | Always |
|---|---|---|---|
| 1 | tier-1 iron 0.75 / 0.9 / 1.0 (0.6 on the surface) | — | coal 0.9-1.0; copper 0.6-0.9 (not deep); silver 0.6-0.9; gold 0.6-0.9 (middle down); diamond 0.1-0.2 (deep, core); **core fragments 1.0 (core only)** |
| 2 | tier-2 metal 0.75 / 0.9 / 1.0 | iron 0.5 / 0.65 / 0.8 | as above |
| 3-4 | tier-3, then tier-4 metal, same weights | the tier before, same weights | as above |
| 5 | **three** tier-5 metals, one per kind of world | tier-4 | as above |
| 6 | the star metal | the three tier-5 metals | as above |

So every world holds exactly **two signature metals**: its own, rich and deeper, and the last tier's, thinner. Older
metals vanish. Moons carry only fuel; asteroid fields carry copper, silver and gold in big clumps.

**Hazard protection is a chain.** Four back-slot packs; each recipe *contains the one before*:

| Pack | Made from | Bench |
|---|---|---|
| Breath | 6 tier-2 bars, 10 glass, 1 creature part (from hunting) | tier-1 bench |
| Radiation | the breath pack, 6 tier-3 bars, 4 copper bars, 1 creature part | tier-2 bench |
| Cold | the radiation pack, 6 tier-4 bars, 1 battery, 1 creature part | tier-3 bench |
| Heat | the cold pack, 2 of each tier-5 refined metal, 1 battery, 1 creature part | tier-3 bench |

The benches themselves **upgrade in place twice**: stage 2 for 6 tier-2 bars + 10 glass + 5 silver; stage 3 for 6
tier-4 bars + 1 battery + 5 circuit boards + 10 wire. The tier's metal is spent on the bench before the gear.

### 4.2 C: ore groups of four, by theme and depth

Ores come in five groups of four: **G1** common (coal, iron, aluminium, copper), **G2** precious and conductive (silver,
gold, oil, silicon), **G3** hard metals and minerals (a light hard metal, an iron mineral, quartz, sulphur), **G4** radioactive and rare
(four metals), **G5** four gems. The column is **256 tall, like a DokuQuest band**. The earth theme, by height:

| Band (y) | 200-256 | 155-200 | 135-155 | 105-135 | 45-105 | 30-45 | 15-30 | 0-15 |
|---|---|---|---|---|---|---|---|---|
| Weights | all 4, gems 10 | all 4, gems 10 | **G3 12, G4 16** | G3 16, G2 8 | **G1 32, G2 32** | G3 12 | **G4 32**, G3 16 | gems 16 |

A wide common band in the middle, two thin **rich bands** (one high, one deep) where the rare groups peak, gems at the
bottom. Which groups each theme carries:

| Theme | Groups | Theme | Groups |
|---|---|---|---|
| earth, majestic | all five | barren | G3 + G4 |
| crystal | G1 + gems | scorched | G2 + G4 |
| ocean | G1 + G3 | slime | G2 + G3 |
| mushroom | G1 + G2 | alien | G4 + gems |

**Most worlds carry two of the five groups**, so a full kit needs at least three kinds of world. Suits have seven marks
(shield 20 → 100, armour 0.2 → 0.5, energy 0 → 900) and no hazard stat: C gates by tool tier and scanner tier instead.

### 4.3 D: the dig-and-build ladder

- **Pick power gates:** meteorite 50; the blight-land ores and obsidian 55; the underworld's ore 65; then 100, 110, 150
  for the three late metals; 200 for the jungle's late ore; 210 for the temple's bricks. One tool unlocks one more ring.
- **One of two per tier:** each new world picks one of a pair for every metal tier (50/50), so worlds differ.
- **Ore seeded by an event:** after the mid-game turn, each altar you break spreads the next late metal through the
  world. Veins ≈ (world width ÷ 4,200) × (310 − 85 × tier) × 0.85, divided by the number of rounds so far, so the first
  breaks pay best (a small world: about 263, 191 and 119 veins for the three tiers).
- **Meteorites** fall from the sky after you break a heart of the blight lands, and give an early off-tier metal (the source of the
  first report's star iron).

---------------------------------------------------------------------------------------------------------------------

## 5. Stations and outposts

- **A, per system:** 50% of systems hold one permanent station, of one trade (electronics, food, medicine, weapons, 25%
  each). **Passing objects** arrive every 480-720 s and stay 1,500-2,100 s (25-35 minutes): pirate ships (weight 25),
  research ships (10), two kinds of merchant ship (8 each), rare oddities (2 each), and **anomalies** (100): small airless
  places to explore. Players can build a station of their own from expansion slots.
- **A, the hub outpost:** general store, furniture, signs, weapons, a movement-upgrade scientist, a terraforming shop,
  two bars, a mech bay, a bounty board, a trophy shop, and the **shipyard** that sells hull upgrades. Fuel is never sold
  there; you dig it.
- **C, a station's contents** (counted from its station plans): 85 benches and seats, **18 refineries**, 12 recyclers,
  **11 landing beacons** (berths), 7 trade terminals, 7 ship-editor terminals, 6 each of crafting, armour and habitat
  stations, 3 ship-crafting stations, 3 modding benches, repair benches, beds, doors. **Outpost perks:** health regen,
  faster processing, a 2% trade discount.
- **B:** no stations; each world gets a logistics depot, and players build an orbital platform in stages.

---------------------------------------------------------------------------------------------------------------------

## 6. How the starting ship grows

- **A: nine hull templates, T0 to T8.** T0 is the wreck (no capabilities). Booting the computer gives T1. The first
  story step adds the teleporter. **T2:** teleport + travel between planets. **T3:** + travel between stars (after the
  first mission). **T4-T8** only grow the hull and the crew cap: 4, 6, 8, 10, 12.
- **Two keys per upgrade:** a qualifier (your crew reaches 2, 4, 6, 8, 10) and a cost (**2, 4, 6, 8, 10 upgrade
  modules**, 30 in all) handed to the shipyard captain. Modules come from loot: 1% of common chests, 7-15% of quest
  rewards and fossil digs, space encounters. A second questline reaches the same tiers for the same modules without the
  qualifier. Each upgrade plays a short scene; the hull grows round what you placed.
- **C: part slots.** Four hull classes, small to huge. Chassis fitting slots 3 / 4 / 7 / 12; hull life +12.5% per Mk
  (2,560 → 3,840 for the small Mk1 to Mk5); cargo from 5 × 5 to 9 × 5 × 8 tabs. The hull's shape is cosmetic.

---------------------------------------------------------------------------------------------------------------------

# 7. What DokuQuest should do

## 7.1 The first destinations

Three bodies, one per hostility tier, so each world asks for the suit the previous world pays for (A's ladder, B's
chain). They reuse three existing generators. Numbers marked *start* are for play-testing.

| Body | Data key | Tier | Suit to stay out | Signature | Built on |
|---|---|---|---|---|---|
| **The Moon** | `moon` (in the sky already) | H1 | Mk1 + one module | **moonsilver**, frost fuel | Overworld land density, flattened, + a crater pass |
| **Rust** (the red world) | `cinder` in `home_system.json` | H2 | Mk2 | **heliotite** → sunbrass | Overworld with the redlands variant only, winter pass on the caps |
| **Brimstone** (a moon of the giant) | new moon of `thane` | H3 | Mk3 (Mk2 below ground) | **fire opal**, rich cinderite | Ember Depths generator in its open-sky mode |

**Naming clash to settle first:** the sky data (`data/space/home_system.json`) names the red planet at 1.55 `cinder`
and the cloud world `vesper`, the giant `thane`, the outer world `umber`. The docs call these Rust, Veil, the Giant and
Frost, and use "Cinder" for a hot airless rock that is not in the sky data. `cinderite` is also a home metal. Pick one
set of names before cards go into data. These notes say "Rust" and "the giant" for readability.

Next after these (not in the first set): **the Belt** (H1, zero gravity, iron and frost fuel in icy rocks; the
Skylands' floating-island code as rocks, the way A's asteroid fields are threat 1 with rich common metals), then Glass
and the cloud world.

## 7.2 Card: the Moon

| Field | Value |
|---|---|
| Kind, tier | airless rock, H1 |
| Gravity | **0.25** (the suit notes' choice; A's moons are a quarter). A jump rises about 5 blocks, so fall harm must come from impact speed (as the suit notes say) |
| Day | locked to its orbit: one Moon day = the synodic month, 8.3 home days (about 2 h 45 min). The home world hangs fixed in the sky |
| Air | none (helmet tank) |
| Warmth | sunlit surface **+70 °C**, night surface **−60**, shade and anything 12+ blocks down **−20** *start*. Mk1 (−30 to +50): 50 s in sun, 33 s at night before exposure hurts; with a cooler or heater module both are in range. Underground is always safe in Mk1 |
| Radiation, pressure | 0, 0 (flares later) |
| Light | black sky, stars by day, earthshine at night |
| Weather | clear 88%, glowing dust 8%, **meteor shower 4%** (star iron falls: D's meteorites, A's moon pool) |
| Size | circumference 4,096 (first report) |
| Band (band-local y) | floor 0-4; deep 5-40; mantle 41-110; crust 111-140; surface 140-160; crater floors down to 120 |
| Surface blocks | **regolith** (new: a grey falling dust, 2-4 deep), moon rock = `tuff`, highlands `calcite`, dark plains `smooth_basalt`, ejecta `gravel`, impact glass `tinted_glass` / `obsidian`, ice `packed_ice` / `blue_ice` in crater floors that never see the sun |
| Deep blocks | `basalt`, `tuff`, `dacite`; lava tubes (wide, flat-floored carver tunnels) |
| Ores | crust: `iron_ore` (common), `mithril_ore` pockets (shortcut, rare); mantle: **moonsilver** (new), iron; deep: moonsilver (rich), **frost fuel** (new, rich), amethyst geodes (existing blocks); crater floors: frost fuel traces |
| Creatures | surface: none (A's moons spawn nothing; B's moon has no life). Caves: regolith mites (`stone_mite`, grey low-poly), `crystal_wisp` in geodes |
| Places | lava-tube caverns, an old lander, the Silent Observatory (SPACE_IDEAS_2 c.6) |
| Fuel | frost fuel: veins of 4-8 at about 3 per chunk in the deep band; 1-2 blocks per shadowed crater |
| Danger hook | A's carried-fuel spirit, made ours: carrying more than 32 raw frost fuel on the Moon wakes the mites in a 24-block ring (they come to the cold). Optional |

## 7.3 Card: Rust (data key `cinder`)

| Field | Value |
|---|---|
| Kind, tier | cold red dust world, H2 |
| Gravity | **0.5** (jump about 2.6 blocks) |
| Day | 1.05 home days (21 min) |
| Air | **thin**: the tank lasts 4× (Mk1 120 s → 480 s; Mk2 300 s → 1,200 s) |
| Warmth | equator day **+20**, night **−70**, polar caps **−90**, dust storm −10 more, 20+ blocks down **−30** *start*. Mk1 at night: 4 a second, 25 s. Mk2 (−80): fine except the caps at night |
| Radiation | **1** on the surface (thin air, no shield), 0 under 6 blocks of cover. Mk1 takes 1 dose a second (a heart off your maximum every 30 s); Mk2 blocks it |
| Weather | clear 70%, **dust storm 20%** (the sandstorm, tinted red, sight 24 blocks), dust devils 10% (`whirlwind` mob) |
| Size | circumference 16,384; polar caps at ±circumference/4 |
| Band | surface 130-190, canyons down to 90; deep 8-48 |
| Surface blocks | `red_sand`, the `red_sandstone` family, banded `terracotta` (the redlands variant), rusty `granite`, `gravel`, salt flats `calcite`, caps of `packed_ice` and `snow_block` |
| Deep blocks | `andesite`, `rhyolite`, `dacite`, `basalt` (the rock-layer code) |
| Ores | surface and crust: `copper_ore` (rich: A's "always" copper made the signature of a whole world), `iron_ore`; crust and mantle 60-130: **heliotite** (new, the signature); deep: amethyst geodes, `gold_ore`; caps: **frozen crude** (new, in cap ice) |
| Creatures | dust devil (`whirlwind`: pushes, no harm), rust crawler (`scorpion` reshaped, rust-tinted, hunts at night, drops chitin), salt hopper (passive, `armadillo` reshaped), `dune_fuseling` tinted for caves |
| Places | dry riverbeds with fossils, an abandoned survey camp (village kit tents), canyon cliff dwellings later |
| Fuel | frozen crude in the caps (2 crude lumps per block); crude shale deep, as at home |

## 7.4 Card: Brimstone (a moon of the giant)

| Field | Value |
|---|---|
| Kind, tier | volcanic moon, H3 |
| Gravity | **0.4** (jump about 3.3 blocks) |
| Day | locked: 1.5 home days; the giant fills a quarter of the sky |
| Air | none (a sulphur haze). **Poison clouds** only round vents, as local clouds (the suit notes' first version) |
| Warmth | surface day **+60**, night **+20**, underground **+40**, within 4 blocks of lava **+250** (and hot ground hurts through the boots). Mk2 (+80) copes away from lava; nothing copes beside it |
| Radiation | **2** on the surface (the giant's belts), 0 under 8 blocks of cover. Mk2 leaks 1 a second; Mk3 holds |
| Weather | clear 80%, ash fall 15% (the Depths' ash), ember rain 5% |
| Band | lava sea at 20-30 (as the Depths), caverns up to 120, open surface 120-170 |
| Blocks | `basalt`, `blackstone`, `smooth_basalt`, `sulphur_block`, `sulphuric_rock`, `sulfuric_boulder`, `magma_block`, `pumice`, `molten_pumice`, `obsidian`, lava lakes |
| Ores | `cinderite_ore` (rich, a shortcut to home tier 5), `basalt_coal_ore`, sulphur; deep beside lava: **fire opal** (new); **gas pockets** (new) |
| Creatures | all existing: `magma_slime`, `sulfur_slime`, `cinder_wisp`, `ember_fuseling`; `cinder_golem` (rare, guards fire opal) |
| Fuel | gas pockets (tap for gas cells); ember oil later |
| Built on | `DepthsGen` in its open mode (the classic Nether in the open land) with the volcanic, sulphur and magma lands; roof off, black sky with the giant |

## 7.5 The fuel chain

**One refined fuel, the fuel cell, from several raw fuels** (SPACE_IDEAS_2 c.3, trimmed). **Solid first, liquids
later:** a new liquid is real work, and A shows solid fuel (its crystals) carries the job alone.

| Raw (new block) | Where | Drop | At the refinery |
|---|---|---|---|
| **crude shale** | home: the lowest 48 rows of the Underworld bands, the Ember Depths' basalt lands; Rust's deep band. Veins 3-6, about 2 per chunk column | 1 crude lump | 1 lump → **1 cell**, 8 s |
| **frozen crude** | Rust's polar caps, inside the ice | 2 crude lumps | as above |
| **frost fuel** | the Moon: deep veins, shadowed crater floors | 1 frost chunk (melts in sunlight 30 s after it is dropped) | 1 chunk → **2 cells**, 12 s |
| **gas pocket** | Brimstone: sealed hollows in deep rock. Tap with a **gas tap** for a gas cell; break it and a poison cloud bursts out (5 s) | 1 gas cell | 1 gas cell → **3 cells**, 8 s |
| deep crude, ember oil (liquids) | later: pools, as A's moons have | bucket | 4 and 3 cells (SPACE_IDEAS_2) |

- **Refinery:** a two-block hands-on station (funnel, heat chamber, valve wheel, rack). Heat from a furnace or forge beside
  it, or it burns 1 cell per 8 made. Times grow with richness, as C's smelting does (8 / 12 s). Hoppers feed it.
- **Fuel cell:** stacks to 16. A **tank block holds 20 cells**; the crew ship has two after repair 6 (**40 cells**).
  Pour by hand at the fuel hatch (hold to pour the stack).
- **Effort check:** a Moon round trip (9 cells, below) is about 9 crude lumps: two or three deep veins at home. Once on the
  Moon, one frost vein (4-8 blocks) is 8-16 cells. The Moon becomes the fuel stop, as A's moons are.

## 7.6 Trip costs

The ship stays in orbit and you beam down (A's model, which the ship realm already follows), so the costs are orbit to
orbit. Fuel follows **distance**, not time:

| Part | Cells |
|---|---|
| Leave orbit | ⌈gravity of the body you leave × mass ÷ 100 t⌉: the crew ship (110 t) from home 2, from the Moon, Rust or Brimstone 1 |
| Cruise | the Moon 2, the inner planets 3, the giant's moons 6, the outer world 10 |
| Brake into orbit | 1 |
| Jump (later) | 1 jump cell (4 fuel cells + 1 ring crystal, SPACE_IDEAS_2) |

| Trip | Out | Back | Round trip | Starter tank (40) covers |
|---|---|---|---|---|
| Home ↔ the Moon | 5 | 4 | **9** | 4 round trips |
| Home ↔ Rust | 6 | 5 | **11** | 3 |
| Home ↔ Brimstone | 9 | 8 | **17** | 2 |

When the ship can land (later), add SPACE_IDEAS_2 d.5's take-off and landing burns on top.

**Times:** SPACE_IDEAS_2 gives 25 s + 15 s per unit, up to 150 s. The references keep trips short (A: seconds in a
system, about 10 s per jump; C: a 4-14 s charge). **Halve it:** the Moon **20 s**, Rust **40 s**, the giant **60 s**,
the outer world 90 s, after a 3 s spool. Long enough to walk to the fabricator; short enough not to be a chore.

## 7.7 With no fuel

- **The nav screen shows the cost there and back**, and the tank after each (A's dialog, with B's two-way thinking).
  A trip that leaves less than the cost home is refused unless you hold the button ("one way: you will need fuel there").
- **A reserve of 3 cells** that only "return to home orbit" or "to the nearest station" can use.
- **Never stranded** (A's free local travel, SPACE_IDEAS_2's "ships are never lost"): with the tank empty, the ship can
  **crawl on its generator** to home orbit at a tenth of cruise speed (the Moon: about 3 minutes). The crew can walk,
  craft and refine on the way, so mining fuel on the spot is usually quicker.
- The waystation sells cells for coins (7.10) once it is reached.

## 7.8 The nav and travel flow (controller first)

At the **nav table** on the bridge (the hands-on rule: the screen opens from the table, and the trip starts at a lever).

| Level | What it shows | When |
|---|---|---|
| **Star map** | stars, visited or not, danger by colour, routes | after repair 8 |
| **System** (opens here) | the sun, orbit rings, bodies, the ship's place, stations, passing objects | after repair 7 |
| **Body** | the surface map from the generator's samples (the far view's colours), fog where unvisited, known sites: beacons, pads, the last beam spot, debris, villages | after repair 7 |

| Input | Does |
|---|---|
| Left stick / D-pad | hop between bodies in order: left/right inward and outward along the orbits, up/down through a planet's moons. **Snaps**, never a free cursor. On the body map, moves a reticle that snaps to 16-block cells |
| LB / RB | zoom out a level / in a level (A's three levels) |
| A | select: show the card; on the body map, set the beam site (B's slope check: "too steep") |
| Hold A (1 s) | plot the course; the table's lamp turns green |
| X | the card's details (hazard table, ores by depth once scanned) |
| Y | bookmarks (name with the on-screen keyboard, pick an icon) |
| B | back |
| The **engage lever** beside the table | go. A press of A at the lever, in the world |

**The card** (A's panel and B's five lines, in our own form): name and kind; danger tier word and colour; the five
hazard numbers by day and night with a **tick or cross against the suit you are wearing**; gravity; day length; notable
resources (unknown until scanned or visited: "?"); weather; light (sun strength, for solar panels later); then the trip:
time, fuel out, fuel back, the tank after.

**The trip:** spool 3 s (a rising tone, the lights dim), cruise 20-90 s with streaks past the windows; the ship stays
walkable. **Arrival:** the ship drops into orbit over the chosen site in 2 s; the body fills the window.

**Beaming down:** the teleporter console lists the sites on this body: the chosen landing zone the first time, then the
last spot, every pad and beacon placed there (B's pads, C's beacons). 1 s out, 1 s in (A).

**Coming back:** the `ship_beacon` beams you up from anywhere on the surface (A). More than 32 blocks down it needs the
signal booster module (SPACE_IDEAS_2 b.6). Dungeons warn first; boss rooms forbid it (A's three rules).

## 7.9 The suit ladder: Mk2 and Mk3

A's rule, kept: **each Mk is made from the Mk before plus the new world's metal and one thing from that world.** The
world you could reach in the old Mk pays for the next one. Upgrades are made at the fabricator (the suit workshop at
the waystation does them for a fee and half the metal).

| Piece | Mk2 *Voidwalker* (Moon) | Mk3 *Pathfinder* (Rust) |
|---|---|---|
| Helmet | Mk1 helmet + 3 moonsilver ingots + 2 steel ingots + 2 tinted glass | Mk2 helmet + 3 sunbrass ingots + 1 geode crystal + 2 tinted glass |
| Suit | Mk1 suit + 5 moonsilver + 3 steel + 1 moon garnet | Mk2 suit + 6 sunbrass + 2 rust crawler chitin + 2 steel |
| Boots | Mk1 boots + 2 moonsilver + 2 steel | Mk2 boots + 3 sunbrass + 1 heliotite ingot |
| All three | 10 moonsilver, 7 steel | 12 sunbrass, 2 steel, 1 heliotite |

- **Sunbrass** is an alloy in the existing range system: copper 80-90% with heliotite 10-20% (copper is Rust's rich ore
  too). This replaces part b's biogel in Mk3, which comes from a world beyond the first set.
- **Moon garnet:** a rare deep gem on the Moon. If a new gem is too much, an amethyst geode crystal stands in.
- **New metals in `data/metals.json`:** moonsilver (melts 1,250 °C, tier 6 light: good durability, low weight), heliotite
  (melts 1,450 °C, tier 5, brittle alone).
- **Modules for the step:** the heater and cooler Mk1 from home materials (copper, redstone, a furnace part), so the Moon
  is reachable in Mk1 the first time.

**The whole ladder** (the first set):

| Step | World | Suit to go | New material | Makes |
|---|---|---|---|---|
| 0 | home | none | the home metals, crude shale | repairs 1-7, Mk1, the refinery, fuel cells |
| 1 | the Moon | Mk1 + module | moonsilver, frost fuel, moon garnet, star iron (meteors) | **Mk2**, the jump coil (repair 8), light hull plates |
| 2 | Rust | Mk2 | heliotite → sunbrass, frozen crude, geode crystal, chitin | **Mk3**, Mk2 engines, refinery Mk2 |
| 3 | Brimstone | Mk3 | fire opal, rich cinderite, gas cells | heat modules, Mk4's second part (with Glass's nebulite) |

Shortcuts pay mid-game: mithril on the Moon, cinderite on Brimstone (SPACE_IDEAS_2 c.5). Each world also carries the
last world's signature thinly (A's window): a little moonsilver on Rust, a little heliotite on Brimstone.

## 7.10 The waystation, first version

One hand-built station in home orbit (SPACE_IDEAS_2 e.4), reached after repair 7, using the village systems:

| Service | First version |
|---|---|
| Docking | 2 berths; the ship clamps on; a gangway crossing |
| **Fuel depot** | buy fuel cells, sell crude lumps and frost chunks (set prices from the village shop tables) |
| Refinery bay | 2 station refineries at twice speed (C's stations are full of them; C's "faster processing" perk) |
| **Suit workshop** | Mk upgrades for a fee; modules for sale |
| Shipyard | the hull stages of 7.11 |
| Quest board | three job kinds: deliver fuel, survey a Moon crater (scan), salvage a wreck |
| Med bay | respawn in the home system; clears radiation dose |
| Trader | one trade specialty (A's stations each have one) |

Passing objects come later, on A's clock: a new one every 8-12 minutes, staying 25-35, mostly small derelicts.

## 7.11 The ship grows

A's shape (fixed templates and a qualifier plus a cost), on our five hull designs:

| Stage | Adds (stamped round the existing hull) | Qualifier | Cost |
|---|---|---|---|
| 0 | the starter, as built | — | — |
| 1 | a cargo and fuel bay: +1 tank (60 cells), 2 crates | repair 8 done | 2 hull frame kits |
| 2 | a crew deck: 4 bunks, suit lockers, a second airlock | waystation standing Friend | 4 kits |
| 3 | a workshop deck: a bigger fabricator, a refinery bay, a hangar door | standing Trusted | 6 kits |

- **Hull frame kits** come like A's modules: salvage at debris sites and wrecks, station jobs, rare chests (12 in all).
- **Stamping never deletes what the player built:** where the template meets a player block, the player's block stays.
  The new rooms are sealed and joined by a doorway.
- Later, keels and free building (SPACE_IDEAS_2 f) replace the stages for ships players make.

## 7.12 A planet's identity from its seed (other systems, later)

The home system is hand-made data, as B's is. Systems made on demand follow A and C:

- **Name:** a star name from a syllable list + a Roman numeral; moons add a letter.
- **Kind** from the star's danger (A's colour mix), then from the seed: size class → circumference (4,096 to 32,768) and
  gravity (0.3 to 1.6); one of eight hue shifts of the kind's palettes; one of four sky colour sets; the day length (0.5
  to 2 home days, or locked for moons); ore abundance 0.8 to 1.2 × the kind's table (C's 0.17-0.25 is ±20%); warmth
  from the kind's base ± 15 °C; the weather pool from the kind; the creature palette.
- **Ores:** the kind's two groups (C's two-of-five), each world's signature plus the last tier's thinly (A's window).

## 7.13 Data shape

`data/space/bodies.json`, one record per body, home system first. Fields: `key`, `name`, `parent`, `kind`, `tier`;
`gravity`, `dayLocked` or `dayLength`, `circumference`, `generator`; `air`; `warmth` {day, night, shade, deep,
deepBelow}; `radiation` {surface, coverBlocks}; `light`; `weather` (weighted pairs, as A's pools); `band` {surface range,
floor}; `palette` {top, rock, highland, plain...}; `ores` (rows of `{block, chance, size, minY, maxY}`); `creatures`
(`{mob, where, weight}`); `card` {resources, danger word}; `travel` {cruiseCells, cruiseSeconds}.

The ore rows use the existing `gen/underground.cpp` pattern (`{block, chance, size, minY, maxY}`), as SPACE_IDEAS_2 c.7
proposes. The card text is built from these fields; nothing is written twice.

## 7.14 What can be reused

| Need | Reuse | New |
|---|---|---|
| Moon terrain | `gen/land_density.cpp` with low amplitude, `gen/carvers.cpp` (lava tubes), `gen/underground.cpp` ores | a crater stamp pass; the `regolith` block |
| Rust terrain | `OverworldGen` with the redlands variant, `gen/world_types.cpp`'s winter pass for the caps, `gen/rock_layers.cpp` | polar caps by latitude; red-tinted sandstorm |
| Brimstone terrain | `DepthsGen` open mode, the volcanic, sulphur and magma lands, the Depths' ash weather | a black sky with the giant |
| Creatures | `stone_mite`, `crystal_wisp`, `whirlwind`, `scorpion`, `armadillo`, `dune_fuseling`, `magma_slime`, `sulfur_slime`, `cinder_wisp`, `cinder_golem`, `ember_fuseling` | tints and reshapes only |
| Hazards | `sim/suit.*` (air, gravity per place), the exposure and dose model of part b | warmth and radiation read from the body's card |
| Fuel | ore generation, the furnace's heat (`sim/heat.h`), hoppers | crude shale, frozen crude, frost fuel, gas pocket, refinery, fuel cell, gas tap |
| Metals | `data/metals.json` and its alloy ranges | moonsilver, heliotite, sunbrass |
| Travel | the ship realm, the teleporter and `ship_beacon`, `sim/celestial.*` for where bodies are | the nav table screen, the engage lever, the trip state |

**Build order:** (1) the body card data and the nav table screen with the system level; (2) the Moon's generator and
realm; the beam to it; (3) crude shale, the refinery and fuel cells; trip costs; (4) moonsilver and Mk2; (5) Rust;
heliotite, sunbrass, Mk3; (6) Brimstone; (7) the waystation; (8) hull stages.

## 7.15 Changes from SPACE_IDEAS_2

1. **Solid fuels first** (crude shale, frozen crude, frost fuel, gas pockets); the two liquids later.
2. **Trip costs are orbit to orbit** while the ship beams rather than lands: Moon 9 cells round trip, Rust 11,
   Brimstone 17. Take-off and landing burns join when landing does.
3. **Cruise times halved** (20 / 40 / 60 / 90 s).
4. **A generator crawl home** with an empty tank, and a 3-cell reserve.
5. **The Moon's warmth softened** (+70 / −60, not +110 / −150), so Mk1 with one module works there. Part b's Mk1 range
   could never stand a +110 day.
6. **Brimstone's air is none plus local poison clouds**, and radiation 2 is what asks for Mk3.
7. **Mk3 uses Rust materials** (sunbrass, geode crystal, chitin), not biogel from a later world.
8. **Ship growth by stamped stages** with frame kits and standing, until keels arrive.

## 7.16 Questions for the owner

- The names (7.1): the sky data's `cinder`, `vesper`, `thane`, `umber` against the docs' Rust, Veil, the Giant, Frost.
- The Moon's gravity: 0.25 makes 5-block jumps. 0.35 would keep jumps under 4 blocks.
- The Moon's day: real (about 2 h 45 min, so a session sees one long day or night) or shortened.
- Should the crew ship land on the Moon in the first version, or beam only (as here)?
