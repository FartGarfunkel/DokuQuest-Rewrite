# The open-space reference: space looks, flight, the loop, tools, planets, ships, travellers and the creator

Research notes asked for on 2026-12-01 for stage 0 of `docs/PLAN_EXPANSION_ROADMAP.md`. The owner wants the space
expansion to play and look like a blend of several references. This run studies **the open-space reference**: a 3D game
of seamless planets, a ship you fly from the ground to orbit and on to other stars, a suit and a hand tool you upgrade,
and a long road toward the centre of the galaxy. It is the reference most of the owner's wishes come from: space full of
colour, big planets in the sky, the jetpack kick, the ship that lands on grass, the modular ship builder, upgrade slots,
the traveller who takes their character into a friend's world, and the character creator.

These notes describe what the reference contains, in our own words and with its numbers, and propose **our own**
versions. Nothing was copied: no code, data, text or art. Every name proposed is a working name the owner may change.

They build on, and do not repeat:
- `docs/research/SHIP_KIT_NOTES.md`: ship modules and the cell grid (1.3), the 128-piece catalogue, our multitool
  (3.2) and tool cradle, the ship OS, planet content by kind (5.3), the art direction for interiors (6).
- `docs/research/SPACE_IDEAS_2.md`: the broken-ship start (a), suits (b), fuel (c), free flight and the ship-as-realm
  (d), stations (e), built ships (f), ship computers (g).
- `docs/research/PLANETS_FUEL_TRAVEL_NOTES.md` and `SUIT_AIR_PACK_NOTES.md`.

**Reference games, by description only** (letters as in the earlier notes, plus a new one):

| Letter | Called in these notes | What it gave these notes |
|---|---|---|
| A | the side-on space sandbox | (earlier notes) |
| B | the planet-crafting game with a backpack | (earlier notes) |
| C | the voxel space game | (earlier notes) |
| D | the side-on dig-and-build game | (earlier notes) |
| **E** | **the open-space reference** | everything below |

**Units.** The reference measures in metres (its player's head sits at 1.75 m), so **1 reference unit ≈ 1 DokuQuest
block** for anything on foot or on the ground. Space in the reference is far bigger than ours: a star system is up to
500,000 to 1,000,000 units across, planets sit tens of kilometres apart, and the in-system cruise moves at 30,000 units a
second. DokuQuest's orbit bubble is 4,096 blocks (SPACE_IDEAS_2 d.4), so **space distances are given as the reference has
them and then scaled** (usually ÷100 to ÷250) in the "ours" proposals. DokuQuest numbers used: gravity 28 blocks/s²,
jump 8.6 blocks/s, a home day 20 minutes, bands 256 tall.

### What was read, and what could not be

| Source in the study copy | Readable? | Used for |
|---|---|---|
| `assets/*.global.MXML` (about 40 global tables: sky, solar generation, galaxy, player, character, camera, ship, AI ships, creatures, terrain, gameplay, multiplayer, buildable ship, carrier base, UI) | **yes, converted text** | most numbers below |
| `assets/metadata/simulation/solarsystem/` (weather ×20, sky colour sets ×7, biome lists and 25 biome folders, colour palettes, gas-giant atmospheres, space points of interest) | **yes** | parts 1 and 5 |
| `assets/metadata/reality/tables/` (raw materials, technology, upgrade modules, products, refining recipes, inventories, trade classes, costs, building parts) | **yes** | parts 3, 4, 6 |
| `assets/metadata/gamestate/` (default save, save-context masks, standings, journey milestones, customisation palettes) | **yes** | parts 3, 7, 8 |
| `assets/metadata/ui/charactercustomisationuidata` | **yes** | part 8 |
| `assets/language/*english*` | yes (used only to understand what an id is; no text carried over) | — |
| `assets/textures/` (.dds) | **opened with Pillow** for colour and layout only: the 8 × 8 material palettes, the space palette, the gas-giant band lookup and its six gradient ramps, the nebula sprite sheet | parts 1.5, 1.6 |
| `assets/shaders/` | **no: compiled GPU binaries only** (no shader source). How the sky gradient, nebula noise and atmosphere are combined is inferred from the parameter names and ranges in the sky tables | — |
| `assets/models/` (.mbin geometry) | not opened (binary scene data); part counts come from the building-parts tables instead | — |
| Planet radius, gravity strength, jump impulse, cruise fuel per second | **not found in any readable table** (they live in program code; `lists/exe-names.txt` holds only class names) | marked "not in data" where it matters |

---------------------------------------------------------------------------------------------------------------------

## Contents

1. Space that looks full and colourful
2. Flight and movement feel
3. The gameplay loop and progression
4. The hand tool and the suit
5. Planets: generation, weather, resources, flora, creatures, points of interest
6. Ships: classes, slots, interiors, landing, the modular builder, the carrier ship
7. Multiplayer: what travels with a player
8. Character customisation
9. The 30 things DokuQuest should adopt, by roadmap stage

---------------------------------------------------------------------------------------------------------------------

# 1. Space that looks full and colourful

## 1.1 Why ours looks empty, in one table

| | DokuQuest today (`src/render/sky.cpp`, `data/space/home_system.json`) | The open-space reference |
|---|---|---|
| Space background | near black: zenith `#000003`, horizon `#02030b` | **never black**: a three-band coloured gradient (top, middle, bottom) per system, dark but tinted (teal, navy, wine, moss, violet) |
| Nebulae | none in space (the End has two textured layers) | procedural nebula clouds in three colours per system, with tendrils, wisps and a shadow colour |
| Haze | none | a thin space fog (strength 0.04, max 0.7) tinted per system, so distant things sit in coloured air |
| Other planets | four dots of 1.8 to 2.6 pixels-ish, a moon disc | every planet and moon is a **real lit sphere** with an atmosphere rim, clouds, often rings, close enough to fill a big part of the view |
| Sun | a disc | a tiny hot core (size 0.005) with a big surround glow; one, two (20%) or three (5%) suns |
| Things in space | the waystation | asteroid fields of five kinds, 30 to 65 scattered points of interest per planet, giant derelicts, trade traffic, carrier ships, other ships warping in with flashes |
| Colour per system | one look | the system's star colour picks the whole palette: sky, nebula, light tint, planet palettes, even which biomes appear |

The lesson: **colour comes from tinted gradients and glowing haze laid behind everything, and from big near objects**,
not from more stars.

## 1.2 How a system is made

**Star colours.** Five: yellow (common), red, green, blue, purple (rare and late). Galaxy-map tints, as the reference has
them (alpha is how strongly the map glow shows):

| Star | Map tint | Map glow alpha | Star size on the map (min–max) | Chance a planet is "extreme" | Chance of a rare-asteroid system | Abandoned system | Empty system | Pirate system |
|---|---|---|---|---|---|---|---|---|
| Yellow | `#ffcf10` | 0.2 | 0.8–2 | 0.20 | 0.01 | 0 | 0 | 0.25 |
| Green | `#3eef13` | 0.4 | 2.2–3.5 | 0.20 | 0.05 | 0.10 | 0.40 | 0.15 |
| Blue | `#4b85ff` | 0.4 | 3.1–5.1 | 0.60 | 0.10 | 0.10 | 0.40 | 0.15 |
| Red | `#f10b39` | 0.4 | 4.2–6 | 0.25 | 0.12 | 0 | 0.95 | 0.50 |
| Purple | `#903fff` | 0.55 | 1–5 | 0.33 | 0.50 | 0.35 | 0.20 | 0.05 |

("Empty" here is the chance the system has no settled people in it; "abandoned" that the settlers are gone.)

**Suns.** Two suns 20% of the time, three 5%. Sun size scales 0.8, 0.7 and 0.4 for the first, second and third sun.

**Planets.** Each next planet is placed by turning **60 to 80 degrees** round the system from the last one and tilting
**−30 to +30 degrees** in elevation, so planets are spread round the sky, never in a line. A third of systems (33%) get
an extra "prime" planet (a special, richer one). The save keeps room for 16 bodies per system. Relative sizes on the
system map: **giant 24, large 14, medium 10, small 6, moon 3**. Map orbits: first planet at 120–160, each next +50–70;
moons 15–20 out, each next +15–35; the whole map tilted 15°.

**Rings.** 30% of planets have rings. Ring look parameters: two broad band frequencies 2 and 3, a middle band frequency
41–73 with strength 0–0.8, a fine frequency 300, depth 800, alpha ×5; two ring colours from a 16-entry ring palette.

**System size.** Up to 500,000 units radius (1,000,000 for "massive" systems); a box 8,388,608 × 524,288 × 8,388,608 in
the solar-system coordinate frame (the flat height shows systems are thin discs).

## 1.3 The space sky recipe

From the sky tables. Each value has a minimum and a maximum; a system rolls a value in between:

| Parameter | Min | Max | What it does (from the name and range) |
|---|---|---|---|
| Star visibility | 0.82 | 0.82 | how bright the star field shows over the gradient |
| Sun strength / size | 0.6 / 0.005 | 0.6 / 0.005 | a small hard sun |
| Centre power | 2.5 | 2.5 | how sharply the gradient's middle band is pulled to the horizon |
| Atmosphere thickness (seen from space) | 0.28 | 0.28 | the planet's glowing rim |
| Planet fog strength (seen from space) | 10 | 2.5 | how much haze sits on a planet's face |
| Space fog strength / max / max on planets | 0.04 / 0.7 / 0.6 | same | the thin coloured haze over everything |
| Nebula frequency | 1.75 | 2.5 | size of nebula blobs (higher = smaller, more of them) |
| Nebula sparseness | 0.7 | 0.9 | how much empty sky between clouds |
| Nebula wispiness | 0.2 | 0.99 | soft blobs ↔ thin wisps |
| Nebula brightness | 1 | 3 | |
| Nebula tendril strength | 0 | 4.5 | long thin streamers |
| Nebula fog amount | 0 | 0.5 | a glow that fills the space round the clouds |
| Nebula cloud strengths | 0 / 0.55 | 1.1 / 0.55 | two cloud layers |
| Noise frequencies (nebula / cloud) | 0.5 / 0.25 | 0.7 / 0.5 | |
| Turbulence | 0.25 | 2 | swirl |
| Fractal strengths | 0.25 / 1 | 1 / 1 | octave weights |
| Distortion | 0.01 | 0.2 | domain warp |
| Nebula seed | 0 | 100 | |

Each **space colour set** holds: top, middle and bottom gradient colours; the same three for when you are near a
planet; a cloud colour; a **light colour** (the tint of sunlight on everything in the system); three nebula colours; a
fog colour; and the star colour it belongs to. There are **10 common sets** and **48 rare sets**.

The 10 common sets are cool and calm (teal, navy, slate). Six of them, as the reference has them:

| Set | Top | Middle | Bottom | Nebula 1 / 2 / 3 | Fog | Light |
|---|---|---|---|---|---|---|
| teal | `#076868` | `#07545c` | `#0474a3` | `#1bb1b8` `#4af4fb` `#3a8c90` | `#06b4ff` | `#dcfeff` |
| deep teal | `#037b61` | `#031430` | `#0b5f83` | `#1b9bb8` `#4adbfb` `#3a8090` | `#16b9ff` | `#97e3f9` |
| navy | `#244385` | `#0f081c` | `#142933` | `#1b63b8` `#4a9bfb` `#109bff` | `#08aaf6` | `#94d5fd` |
| sea green | `#029862` | `#018f86` | `#3c8690` | `#1bb89e` `#616161` `#6fac7a` | `#3c8690` | `#afeada` |
| slate | `#39484f` | `#466a8a` | `#264669` | `#1b86b8` `#4ac3fb` `#3a7490` | `#264669` | `#b1d8ff` |
| night | `#1a424a` | `#152a30` | `#0d1923` | `#1b95b8` `#4ad4fb` `#3a7d90` | `#0d1923` | `#cdfcff` |

The 48 rare sets are where the colour lives. A sample by star colour:

| Star | Top | Middle | Bottom | Nebula 1 / 2 / 3 | Fog | Light |
|---|---|---|---|---|---|---|
| red | `#510036` | `#794104` | `#321a00` | `#ad6c1a` `#ffad00` `#ffb011` | `#4356ff` | `#ffadd1` |
| red | `#bb5505` | `#c43a04` | `#b2390f` | `#e69a42` `#dc831d` `#b2803d` | `#b2ab00` | `#ffb98b` |
| red | `#ff24c6` | `#861251` | `#af0549` | `#b81b5d` `#fb4a94` `#903a5e` | `#af0549` | `#ffacc8` |
| red | `#3f0101` | `#670439` | `#380202` | `#b81b1b` `#fb4a4a` `#903a3a` | `#380202` | `#f99797` |
| green | `#69981b` | `#28361c` | `#729422` | `#b8b81b` `#fbfb4a` `#90903a` | `#9adb05` | `#ffff67` |
| green | `#75c43b` | `#0c712d` | `#90cb4b` | `#25b81b` `#55fb4a` `#3f903a` | `#8cff05` | `#e1ffbb` |
| green | `#5ebb8e` | `#388667` | `#0b9648` | `#59ffd1` `#4afbc9` `#3a9077` | `#0b9648` | `#b2ffc6` |
| green | `#f98200` | `#9f5b04` | `#a43e27` | `#aedb06` `#6ae044` `#6ada95` | `#a51f02` | `#ffd9b0` |
| blue | `#137dbd` | `#210454` | `#08aaf6` | `#1b63b8` `#4a9bfb` `#3a6190` | `#08aaf6` | `#94d5fd` |
| blue | `#8a8fff` | `#123360` | `#6392ff` | `#b89daf` `#fbbce7` `#b4b781` | `#6392ff` | `#ffddfb` |
| blue | `#ff5700` | `#672002` | `#0b0942` | `#1b63b8` `#4a9bfb` `#3a6190` | `#0b0942` | `#ffc6c1` |
| yellow | `#daa455` | `#bd7024` | `#ff795c` | `#c2b393` `#fbc24a` `#f5deae` | `#ff795c` | `#fff0b6` |
| yellow | `#b9dd7a` | `#807c4b` | `#a0b483` | `#b8ab1b` `#fbec4a` `#90893a` | `#a0b483` | `#e8ffc7` |
| purple | `#3a073e` | `#4e1c68` | `#430c73` | `#8020d8` `#fba73d` `#ffffff` | `#961aff` | `#cc93f9` |
| purple | `#8a05be` | `#64065f` | `#770348` | `#ea6b80` `#fb4aec` `#b831ad` | `#770348` | `#ffb0dc` |
| purple | `#da85ff` | `#5c396b` | `#c444aa` | `#b81b69` `#fb4aa3` `#903a65` | `#c444aa` | `#ffceee` |
| purple | `#373770` | `#252849` | `#181c40` | `#ff0303` `#6a4afb` `#8266ff` | `#6171ff` | `#bab1e3` |

Patterns worth copying as rules (not as numbers):
- **The middle band is the darkest** in about two thirds of the sets; the top and bottom are brighter. Seen from inside,
  that puts the darkest sky at the horizon of the system's plane and colour above and below.
- **Nebula 2 is always the brightest, most saturated** of the three; nebula 1 is the mid tone, nebula 3 the dusty one.
- **The near-planet variants are darker** (value roughly halved): approaching a world dims the space colours so the
  planet stands out.
- **The light colour is a pale tint of the theme** (`#ffadd1` for a rose system, `#e1ffbb` for a lime one): every ship,
  asteroid and station in the system is lit by it. This is what makes a whole scene feel coloured.
- **A complementary accent** appears in many rare sets (an orange system with blue fog; a violet nebula with a gold
  third colour).

## 1.4 The sky from a planet

**Day.** 40 general day sets plus sets per biome (swamp ×10, lava ×9, gas giant ×6, frozen ×1). Each set: sky, upper
sky, sky round the sun, horizon, sun, fog, height fog, sunlight, two cloud colours, cirrus density 0.3, and a selection
weight (most 0.9, the plain blue 1.0). A sample:

| Day set | Sky | Upper sky | Horizon | Sun | Fog |
|---|---|---|---|---|---|
| plain blue | `#93cffe` | `#68a7ea` | `#c5e3f3` | `#feffd4` | `#5d749a` |
| lemon | `#fbffa2` | `#f0e88a` | `#f7ffcf` | `#f1ebc3` | `#227280` |
| apricot | `#ffc679` | `#f7ad7b` | `#fff6ea` | `#feffd4` | `#917652` |
| lilac | `#f6bfff` | `#ceafe2` | `#d2c8ff` | `#feffd4` | `#a16e88` |
| peach over cyan | `#ffdcc0` | `#ec7171` | `#bcf3ff` | `#feffd4` | `#97e8f5` |
| mint | `#9affe3` | `#94d3ad` | `#ccf3fe` | `#feffd4` | `#2c487a` |
| lime over orange | `#b5ff68` | `#ffab39` | `#85fff5` | `#feffd4` | `#21698d` |
| emerald | `#32ff90` | `#3aff89` | `#cbfc9f` | `#feffd4` | `#1f3a86` |
| deep cyan | `#00c7ff` | `#0489fb` | `#fff7d9` | `#feffd4` | `#836338` |
| scarlet | `#db3a1c` | `#9e411a` | `#faf762` | `#feffd4` | `#836338` |
| tangerine | `#fa8034` | `#f25d00` | `#fffb92` | `#feffd4` | `#467f8f` |
| periwinkle | `#a5a9ff` | `#e680ff` | `#0297fc` | `#feffd4` | `#414d8a` |
| coral | `#fd7182` | `#ff5786` | `#eeff77` | `#feffd4` | `#2c82ca` |
| purple sun | `#b6daa2` | `#a3ffc8` | `#ffa7d7` | `#6951ad` | `#3d573a` |

Rules seen: **the horizon is the palest colour**; **the fog is darker and often the complement** of the sky (a peach
sky with a cyan fog, a lime sky with a navy fog), which gives depth; the sun is nearly always warm white `#feffd4`.

**Dusk** (one general set): sky `#ae9589`, upper `#9cc7f9`, horizon `#ffb9a0`, sun `#fe310a`, fog `#595231`.
**Night**: sky `#0f212d` at 10% alpha (the stars show through), upper `#226dc4`, horizon `#050625`, fog `#04101a`,
night light `#4689ff`. A darker "dark planet" night: upper `#09274b`. Night is **blue-lit, not black**.

**Blend points** (fractions of the sun's path): sunset fade 0.4–0.5, night fade 0.62–0.68, sunset fog/colour fade
0.65–0.7. Saturation 0.65, value 0.3–0.5; fog saturation 0.15–0.3, fog value 0.85–0.9. Day length **1,800 seconds**
(30 minutes). Sunlight colours: day `#ffffe7`, dusk `#f6eadc`, night `#1f73db`, space `#eadacd`.

**Storms** change colour with multipliers, not new colours: sky saturation ×0.4, value ×0.4 and −0.25; upper sky
value −0.5; horizon value −0.2 and ×0.7. Storm clouds blend top 0.3–0.75 and bottom 0.5–0.9 towards a near-black
`#0d0d0d`. Rainbows sit 1,300 away, 3,000 across, 0.4 wide, alpha 0.4 (0.2 in storms).

**Airless worlds** use their own fog numbers (strength 0.3, max 0.97, colour strength 12) so they still have a coloured
haze at the horizon.

## 1.5 Planet colours: palettes of 64

Every material has a **64-entry palette** (stored as an 8 × 8 texture): grass, plant, leaf, wood, rock, stone, crystal,
sand, dirt, metal, paint, plastic, fur, scale, feather, water, cloud, sky, space, underbelly, undercoat, snow, sky
horizon, sky fog, sky height fog, sky sunset, sky night, near water, warrior/scientist/trader liveries, rock saturated /
light / dark, planet ring, cave, alternative grass, living-ship body, sails, carrier hull and paint, pirate and station
colours, deep-water glow, slime, hulk, and the eight body-part palettes for the character.

A planet rolls **one index per palette** and reads 2 to 4 related colours from it (called primary, secondary and
alternatives). Each palette says how many distinct choices it really holds (1, 4, 8, 16 or all 64): rock and dirt 4,
leaf and plant 8, sand, water, fur, scale, sky 16, grass, crystal, cloud and snow all 64. So rock stays sober while
grass and crystal go wild. Samples of the reference's base palettes:

| Palette | Representative colours |
|---|---|
| Rock (dark, sober) | `#54514f` `#524640` `#4c403e` `#40424c` |
| Leaf / plant | `#622017` `#a64d00` `#5b562e` `#37606d` |
| Grass (wide) | `#ad9284` `#8f3c3c` `#4a264c` `#691e0e` `#37566d` `#284621` `#a15505` `#7a1b06` `#186f9b` `#245f71` |
| Sky | `#ffbfbf` `#bfddff` `#feffbf` `#ffd8bf` `#f6bfff` `#bfc8ff` `#d4ffbf` `#bff7ff` `#bfffcc` `#cdf2ff` |
| Water | `#3576ae` `#299bae` `#3a77b9` `#814753` `#20719f` `#2a8a62` `#ae7251` `#208c82` `#846d43` |
| Crystal (hot accents) | `#3dfc8a` `#ff7e4f` `#ff3c5a` `#d23bdb` `#7cfc3d` `#ffa339` `#ff4c32` `#95137b` `#ffc823` |
| Fur | `#c2c2c2` `#c27852` `#485f3b` `#5f2d2d` `#c2ae7a` `#b0c27c` `#5f402f` `#475a5f` |
| Space (map texture) | `#13555a` `#47465c` `#165a37` `#395d1b` `#5c441b` `#530c4d` `#55124f` `#5e4f16` |

Note how the **grass palette is not green**: reds, purples, rusts and teals are normal. This is the single biggest
reason the reference's worlds look alien and colourful.

## 1.6 A planet seen from space, and coming down

- **Atmosphere rim** thickness 0.28 seen from space (0.32 from the ground), horizon multiplier 1, dusk 1.2, night 1.555;
  space atmosphere thickness 0.4.
- **Clouds**: coverage 0.1–0.6, tendency to be cloudy 0.4, rate of change 0.05–1.25; three cloud layers with
  coverage 0.5–3, 1–6, 1–6. Cloud colour from the planet's cloud palette (near white with a 3–6% tint).
- **Gas giants** are drawn from a **greyscale latitude band texture** (bright and dark stripes by latitude, plus a flow
  map that swirls them) pushed through a **colour ramp 512 × 4**. Six ramps (blue, green, red, yellow, purple, orange).
  Measured along the ramp, dark to light: blue-green `#020810 → #234510 → #849645 → #a2874f`; navy-rose
  `#00000d → #14366f → #634b5d → #978065`; red `#050100 → #550510 → #a24329 → #ceae42`; lime-ochre
  `#020810 → #363312 → #b2621b → #bdd794`; violet `#080415 → #291021 → #521c31 → #995d47`; orange
  `#020000 → #330e08 → #99340a → #c2aa57`. Map dots for gas giants: `#3a58ff` `#35ff6d` `#ff3063` `#ffe328` `#b12dff`
  `#ffa339`.
- **Switches on the way down** (units): atmosphere boundary at **10,800** from the planet; planet-effects end at
  10,000; the planet flips from "far" to "near" drawing at 2,000; asteroids fade between heights 700 and 1,300; the sky
  blends from space to planet over 2,200–3,000 (60,000 for the outermost layer); the cruise drive stops 5,000 short
  of a planet and never closer than 2,000; the cruise approach aims at a point 6,000 above the surface at 5–10°.
- **No loading screen** anywhere in this: the planet is one object from 500 km to touchdown, swapping detail as it nears.

## 1.7 Asteroid fields

| Kind | Scale (× 0.25–1.6 variance) | Health | Spacing between clusters | Noise window (where they appear) | Fade range | Yields |
|---|---|---|---|---|---|---|
| Common | 0.28 | 1,000 | 3,225 | 0.78–0.92 | 9,000 | 3–5 of the common asteroid metal; 20% a second metal; 50% a fuel bonus ×5 |
| Fuel-rich | 0.28 | 1,000 | 4,515 | everywhere | 9,000 | the cruise fuel ×10 |
| Large | 2 | 400 | 9,000 | 0.30–0.60 | 9,000 | (landmarks) |
| Rare | 1.6 | 1,400 | 4,250 | 0.86–0.90 | 9,000 | 5–10 of the rare asteroid metal; 0.5% a map item |
| Ring (in planet rings) | 0.15 | 700 | 200 | everywhere in the ring | 3,000 | small |

- Asteroid colour **`#6d89ab`** (a cool blue-grey), lit by the system's light colour.
- No asteroids within **10,000 of a planet**, 5,000 of a station, a roaming hub or the arrival point.
- Two noise octaves, scale 50,000 to 120,000: fields come in big lumpy clouds, not a uniform sprinkle.
- Graphics settings multiply asteroid counts ×1 / ×2 / ×3.

## 1.8 Things in space

**Scattered markers per planet:** 30 to 65 points of interest within 40,000 of each planet; 5% are capital ships, 20%
pirates. **Space points of interest** (as types, with how big they are drawn):

| Kind | Scale | Notes |
|---|---|---|
| Derelict (×3 variants, one huge) | ×8 | a broken capital ship you can board; speed limit 40 (80 boosted) within 300–2,000 of it |
| Orbital platform, ice platform | ×1 | build sites in orbit |
| The system's sun | — | seen from 1,300,000; tinted by star colour |
| Asteroid belt, ice field | ×1 | |
| Hulk | ×1 | salvage, spawned 15,000 away |
| Outpost, slime outpost | ×1 | small stations; 75% chance one sits within 250,000 of a planet's air |
| Flavour objects | ×1 to ×1,000 | beacons (×10, ×200), a radio pillar, strange metal sculpture (×5), a neuron-like structure (×5), a ring gate, a giant gas "brain" (**×1,000**), a spinner, a gyroscope ball (×30), a giant stone head (×200), a horror (×300), a space jellyfish (×100), a relay beacon (×1,000), a crystal (×100), a cube station, line geometry (×30), a clock (×30), **giant bones (×600, spread over 3,000)**, an eye (×50), a prison (×50), silos (×50) |
| Abandoned carrier, living frigate, waste site, abandoned base | ×1 | 10,000–50,000 from the arrival point |

**Random encounters near them** (weights): passing traders 100, miners 100, a frigate fly-by 100, a trader hailing you
60, a relic 10. Encounter weights change with the system's conflict level (low, default, high, pirate) and wealth (poor,
average, wealthy, pirate).

**Traffic.** Up to **15 traders** active within 10,000; civilian ships pick classes by weight (shuttle 100, hauler
100, fighter 50–100, explorer 50–100, the rare ornate kind 1); pirates override a ship's class 10% of the time (85% in pirate
systems). Ships arriving **warp in with a flash**: range 10,000, flash at 0.98 s, fade-in 2 s (4–5 s for big ships).
Engine glow for carriers `#89c4ff`. Trails start at speed 200, damp 1.2, last above 45.

## 1.9 The galaxy map

- Map star tints in 1.2. **Ten inner-sector colours** give the galaxy's glow: `#dc4605` `#07af96` `#ad82e1` `#156cd7`
  `#a71f5c` `#a40206` `#d84607` `#77d9cf` `#287d4d` `#529857`.
- Economy filter colours: mining `#ff8934`, high tech `#00ffff`, trading `#65ff72`, manufacturing `#ffff00`, fusion
  `#a785ff`, scientific `#668bff`, power `#ff2e20`. Conflict: low `#6cff3e`, medium `#ffc01c`, high and pirate
  `#ff3434`.
- Planet colours are shown faded (alpha 0.4) until visited.

## 1.10 Ours: the Sky Kit (stage 4)

**Goal:** from any spot in space or on a world, the sky has colour, depth and big neighbours. One data file per system,
one per body kind, drawn by the existing sky pass (`src/render/sky.cpp`) plus a nebula cube and a body layer.

**A. The system sky** (`data/space/skies.json`, our own palettes). Each system rolls one set by its star colour (80%
from the common list, 20% rare). The shader draws:
1. A **three-band gradient** on the sky sphere by `d = dot(view, systemUp)`: top for `d = 1`, middle for `d = 0`,
   bottom for `d = −1`, with the middle band pulled tight to the plane (`pow(1 − |d|, 2.5)`). Values stay dark
   (HSV value 0.15–0.45) so stars read on top.
2. The **nebula cube**: a 6 × 256² cube map generated on a worker thread when a system loads (GL 3.3 friendly; no
   per-pixel noise every frame). Four-octave value noise with domain warp; frequency 1.75–2.5, sparseness 0.7–0.9,
   wispiness 0.2–0.99, tendrils 0–4.5, brightness 1–3 (the reference's ranges). Colour = mix of our three nebula
   colours by noise layer; a soft glow ("fog amount" 0–0.5) round the clouds.
3. **Stars** at visibility 0.82 in space (today's star field, kept), fading with the day on worlds as now.
4. A **space haze**: fog 0.04 per 1,000 blocks, max 0.7, tinted by the set's fog colour, applied to everything drawn in
   space (ships, asteroids, stations, bodies).
5. The set's **light colour** becomes the sun's light colour in space and on airless worlds (our lighting already takes
   a sun colour).
6. Near a body (within 3 radii) the gradient blends to the darker "near" variant (value × 0.5).

Our own palettes (proposals: the five main sets tuned by eye; the five rare ones are adaptations of the reference's
rare moods, shifted in hue and value rather than copied; retune all of them in game):

| Our star | Top | Middle | Bottom | Nebula 1 / 2 / 3 | Haze | Light | Sun |
|---|---|---|---|---|---|---|---|
| **Amber** (home, common) | `#103a52` | `#071a2a` | `#0f4458` | `#1f8aa6` `#5fd6f2` `#2d6c84` | `#18a2e0` | `#eaf8ff` | `#fff1c8` |
| Amber, rare "dusk gold" | `#d09a4e` | `#7a3e18` | `#e0784e` | `#c2a87a` `#ffc858` `#f2dcae` | `#e8785a` | `#fff0c0` | `#ffe0a0` |
| **Ember** (red) | `#4c1228` | `#1e0612` | `#5c2a0c` | `#b0461c` `#f28a3c` `#8a3a2a` | `#c25e1a` | `#ffd0b4` | `#ff9a6a` |
| Ember, rare "rose" | `#f02cb8` | `#7c1450` | `#a80a48` | `#b41e5c` `#fa5096` `#8c3c5c` | `#a80a48` | `#ffb4cc` | `#ff86b0` |
| **Verdant** (green) | `#0f4a32` | `#06200f` | `#2d5e12` | `#2cb04a` `#9ae060` `#4c9a6a` | `#6ad020` | `#e8ffd0` | `#c8ff8a` |
| Verdant, rare "acid" | `#6e9a1e` | `#2a381e` | `#78962a` | `#bcb820` `#fcf850` `#94903c` | `#a0dc0a` | `#ffff70` | `#f4ff8a` |
| **Azure** (blue) | `#1a3a80` | `#0a0a24` | `#12304a` | `#2468c0` `#5aa8ff` `#1a90e8` | `#0aa0f0` | `#cfe8ff` | `#a8d8ff` |
| Azure, rare "ice flame" | `#ff6010` | `#601e06` | `#0c0a44` | `#2064bc` `#50a0fc` `#3c6494` | `#0c0a44` | `#ffcac4` | `#bfe0ff` |
| **Violet** (purple) | `#3c0e48` | `#1a0626` | `#4a1468` | `#8a2ad8` `#f070e0` `#ffd060` | `#9a24ff` | `#f0c8ff` | `#e0a8ff` |
| Violet, rare "orchid" | `#d088ff` | `#5a3a6c` | `#c048a8` | `#b81e6c` `#fa50a8` `#943c68` | `#c048a8` | `#ffd0f0` | `#ffb0f8` |

**B. Bodies are spheres, not dots.** A body layer (a `RenderLayer`) draws every planet and moon of the current system as
a lit sphere: day side lit by the sun direction, a night side at 6% with the system light tint, an **atmosphere rim**
(fresnel, thickness 0.3, the body's horizon colour), a cloud shell for worlds with air, and **rings** (a flat annulus
with banded alpha from three band frequencies, like 1.2) on 30% of bodies, 1.4 to 2.4 radii out. Gas giants use our
own band lookup (a 1D brightness strip of 256 by latitude, generated from layered noise) times a colour ramp (B below).

Sizes in the sky (the reference cheats: planets are close, so they loom). Proposed angular diameters:

| Seen from | Body | Angular size |
|---|---|---|
| A world's surface | its own moon(s) | 6–14° (today's moon is 14 "sun units"; keep) |
| A world's surface | a giant neighbour (the cloud giant above Brimstone) | 25–40° (fills a quarter of the sky) |
| A world's surface | other planets of the system | 2–8° as lit discs with phases, not points |
| Orbit bubble | the body below | the real ground (today's far view plus the curvature trick) |
| Orbit bubble | other bodies | 3–12°, chosen so at least two are always in view |
| Between bodies on cruise | target body | grows from 4° to filling the view over the last 8 s |

The home system keeps its real orbits (`home_system.json`) but the drawn sizes come from a `skySize` per planet
(degrees at nearest), so Vesper and Thane read as worlds, not stars.

**C. Body palettes** (our own). Day sky, upper sky, horizon, fog and sun per body kind (SHIP_KIT_NOTES 5.3 kinds):

| Body kind | Sky | Upper | Horizon | Fog (darker, complementary) | Sun | Night upper |
|---|---|---|---|---|---|---|
| Airless rock (the Moon) | (space set) | (space set) | `#2a2e3a` dust glow | `#1a1c24` | `#fff4dc` | (space set) |
| Cold red dust (Rust) | `#e0a27a` | `#b06244` | `#f6dcc0` | `#3a5a78` | `#fff0d8` | `#2a3a6a` |
| Volcanic moon (Brimstone) | `#7a3426` | `#2e1210` | `#f07a3a` | `#4a2018` | `#ffd0a0` | `#3a1430` |
| Ice shell | `#bfe8ff` | `#6ab4f0` | `#eefaff` | `#5a6aa8` | `#fffaf0` | `#1a3a7a` |
| Crystal world | `#e6b8ff` | `#9a6ae0` | `#ffe0f4` | `#3a6a8a` | `#fff0ff` | `#2a1a6a` |
| Toxic spore world | `#c0e070` | `#6a9a2a` | `#f2f8b0` | `#3a2a6a` | `#f8ffd0` | `#14301a` |
| Ocean world | `#8ad8ff` | `#3a8ae0` | `#e0fbff` | `#2a6a6a` | `#fffee8` | `#103a6a` |
| Radiation world | `#e8f070` | `#9ab02a` | `#fffac0` | `#5a3a7a` | `#ffffd0` | `#203a10` |
| Dark rogue | `#14101e` | `#06060c` | `#2a1a40` | `#0a0814` | (none) | `#0a0a20` |
| Hot cloud giant (seen from its moons) | band ramp | — | — | — | — | — |

Gas-giant colour ramps (ours, 6 stops dark → light): **storm amber** `#120806 #3a1808 #7a3a10 #c27424 #e8b060 #f6e0b0`;
**sea-glass** `#04100e #0c3a30 #1a6a56 #3a9a7a #8ac8a8 #d8f0e0`; **wine** `#0a0208 #3a0a1a #701a2a #a83a3a #d87a5a #f2c09a`;
**cobalt** `#02040e #0a1a44 #1a3a7a #3a6aa8 #7aa8d0 #d0e6f6`; **orchid** `#0a0410 #2a0a30 #5a1a5a #8e3a7a #c07aa0 #f0c8d8`;
**ochre** `#0a0802 #302410 #6a4a18 #a07a2a #d0b064 #f4e6b0`.

**D. Ring palette** (ours, 8): `#d8c8a8` `#a89070` `#c0d0e0` `#8aa0b8` `#e0b8a0` `#9a7a8a` `#b8d8c8` `#706860`.

**E. Asteroid fields and space furniture** (stage 4, with the space realms of SPACE_IDEAS_2 d): asteroid clusters made
of real blocks in the orbit bubble (scaled: cluster spacing ÷50 → 60–90 blocks, a cluster 8–30 rocks of 2–9 blocks),
coloured cool blue-grey (ours `#6a84a4`) and lit by the system light; a **ring belt** of small rocks where a body has
rings; 4–8 **flavour objects** per system drawn as huge distant models (a stone head, bones, a gate, a lattice), each a
waypoint to fly to.

---------------------------------------------------------------------------------------------------------------------

# 2. Flight and movement feel

## 2.1 On foot

| | Reference | Notes |
|---|---|---|
| Walk / slow walk / run | 4.4 / 2 / 8 m/s | run is held; stick past 0.9 runs |
| Low-gravity walk / run | 1.6 / 3.5 | |
| Walk force / braking | 22 / 11.5 (5.5 while still moving) | snappy starts and stops |
| Uphill speed | ×0.7 above 30° | |
| Slopes | walkable to 45°; slides above 45° (brake 18.5, at least 0.3 s) | |
| Fall speed cap | 30 | |
| Air push factor | 0.4 | how much stick input moves you mid-air without the jetpack |
| Stamina | drains 0.1/s while running, recovers 0.1/s, usable again at 50% | |
| "Panic" fall camera | after 0.8 s falling (the camera changes after 0.2 s in air) | |
| Head height | 1.75 | |
| Interact range | 5 near you, 10 for buttons, 80 for scanning things, 40 for minerals | |

## 2.2 The jetpack

The jump button **is** the jetpack: tap to hop, hold to fly. The feel comes from an **ignition kick**, a strong climb
and weak sideways control, and free hops near the ground.

| Value | Reference | What it does |
|---|---|---|
| Ignition force / time | **60** for **0.4 s** (at least 0.2 s) | the kick when you press |
| Up force | 30 | holding |
| Max climb speed | 30 | |
| Forward (horizontal) force | 31 | |
| Max horizontal speed from the pack | 5 | the pack lifts, it does not race |
| Braking in the air | 2.2 | |
| Tank (base) | **2.75** (seconds of burn) | ×1.0–2.4 with modules |
| Minimum to light | 0.5 of tank-units | stops spam with an empty tank |
| Refill on ground / in air | **0.5 / 0.25 per second** | so 5.5 s from empty on foot |
| Refill in a station / a carrier | ×5 | |
| Sideways drain factor | ×2.5 | moving sideways costs more |
| **Free near the ground** | within **3 m** of terrain (5 on rich planets), on slopes up to 65° (45° rich) | short hops are free |
| Airless worlds | +10 up, +15 forward, **+45 ignition** | big bounding leaps on moons |
| Underwater | force 12, max 15 (escape 20 / 8), drains 0.4, refills 1 | |
| Camera bob while flying | 0.2 | |
| Turn speed in flight | 3 (aiming 11) vs 4 on foot, 10 running | the body turns lazily in the air |
| Shake while flying | tiny (0.002 at 7 Hz) | a hum, not a rattle |

**Upgrades of the movement kit** (suit technology, part 4): a stamina and tank booster (+25% tank, ×1.1 refill, ×1.4
stamina recovery); **double-tap rocket boost** (force 68, drains 6 a second, on/off 0.2 s; a drift costs 1 a second;
heavy shake when it fires); a **mid-air refill** engine (the tank refills while airborne); efficient water jets.
**Melee launch:** jump within 0.05–0.5 s after a melee hit for an impulse of 5 and air force 3 for up to 1.4 s (the
"melee boost" every player learns to fly far with).

## 2.3 Zero gravity

| Value | Reference |
|---|---|
| Space jetpack force / up / ignition | 40 / 30 / 15 |
| Space jetpack max speed | 10 |
| Space jetpack drain | ×0.3 |
| Spacewalk push / brake | 0.2 / 1 |
| Spacewalk max speed (free / near a tether point) | 50 / 20 |
| Near a derelict | capped at 20 |
| Roll speed | 60°/s, springs back over 0.5 s |
| Hit while floating | you spin for 5 s, at most 1 turn |
| Life support drain while floating | 0.2 a second (see 4.1) |
| Gravity from a body | full within 512 of a surface object, fading to none by 1,024 |

## 2.4 Ship flight

**Engines by situation** (standard handling; units per second):

| Situation | Thrust | Max speed | Min speed | Boost thrust | Boost max | Direction brake | Reverse brake | Turn | Roll |
|---|---|---|---|---|---|---|---|---|---|
| **Space** | 40 | **180** | 1 | 500 | **1,200** | 1.5 | 0.5 | 1.0 | 2 (force 1.25, auto-level 2 s) |
| **Over a planet** | 20 | **125** | **20** | 100 | **155** | 1.5 | 1.0 | 1.0 | 2 (auto-level 0.5 s) |
| Space combat | 40 | 115 | 50 | 500 | 1,200 | 2 | 0.5 | 1.3 | 2 |
| Combat in air | 40 | 80 | 10 | 100 | 155 | 2 | 0.5 | 1.3 | 2 |

**Handling classes** change the numbers: **light** ships thrust 80 (space) and 40 (planet), boost to 1,300, turn 1.1
to 1.65, roll 2.3; **heavy** ships turn 0.6 in space and 0.7 in air, roll 1.5, boost 1,100 in space and only 20 thrust
over planets (but max 185); **hover** ships (and the modular ship) may fly as slow as 1 over a planet. Boosting damps
turning to 10%. Overspeed brakes at 3 (up to 1,000 a second). Controller thrust smoothing 0.2 s.

**Over a planet** the ship **cannot stop** (min 20) unless it is a hover class: it keeps flying like a plane. Auto-level
pulls the nose between −10° and +45° pitch, never banks past 110°, rights itself over water within 90 of the surface.
Below 1,200 the ship plays a low-altitude flight animation (contrails fade); combat over a planet happens under 1,000.
Avoidance rays (12 rays, range 40+, force 400) steer you off terrain at low altitude.

**Take-off** is a hover: the lift thrusters push the ship to **90 m in about 2 s** (align 0.7 s), then you fly.
**Each take-off costs 50 of the lift thrusters' 200 charge** (25%; a module cuts that by 5–25%). A landing needs:
speed under 80, an angle under 45°, a clear spot (obstacles under 2 m allowed, at most 30% of the footprint low); the
ship hovers 3 m up (1 m over water, 12 m for the big modular ship) and settles. The modular ship rotates into landing
over 4 s with a nose lift of 0.3, and bobs 0.8 while hovering.

**The in-system cruise** (between planets, stations and markers): charge **2 s**, then **30,000 a second** reached in
0.1 s, up to 10 s, cooldown 2 s; costs cruise fuel while it runs (a fuel tick every 0.5 s; the amount per tick is in code, not data); stops **5,000**
from a planet (2,500 default, 3,500 long), exits at 1,000 (500 near a station). The HUD snaps its arrow to markers within 10°
of the nose (5° for stations, 2–2.5° for save beacons and other players' things). The modular ship cruises ×3 faster. Four
guide lines 3,000 apart, 800 up, flash at 0.9 when it fires; camera shake 2.

**The star jump**: from the galaxy map, a jump within range; the ship runs a tunnel sequence and arrives at the edge of
the new system, then slows for 3 s. Jump range 100 light-years base (part 3.5).

**Stations**: approach in cruise to a point 8,000 out at an angle, slow over 1,000–5,000; docking pulls the ship in
(approach 1,000, max force 400); landing pads in outposts approach at 80, boost 1,000.

## 2.5 Camera feel

| Effect | Value |
|---|---|
| Field of view after a jump | snaps to 60, eases back in 0.1 s |
| Aiming a ship's guns | FOV −30 over 0.1 s (2 s when automatic) |
| Running | FOV −2 |
| Ship third-person blend | 1.5 s in, 1.5 s out; first-person 1.4 s; entering 2 s |
| Ship follow camera | starts reacting from speed 10, over a range of 200 |
| **Boost shake** | 0.5 s, decays 0.5; shake 0.005 / 0.01 at 1.3 / 3 Hz; **FOV pulse 2 at 2 Hz** |
| Thrust shake | 3 s, decay 2; tiny (0.01) with an **FOV pulse 0.3 at 0.5 Hz** |
| Speed shake (atmosphere) | constant 0.004 at 3 Hz |
| Jump shake | strength 0.3 / 0.5 at 9.6 / 13 Hz ×100 (third person); first person a fine buzz 0.01 at 41–47 Hz |
| Landing | 0.5 s, 0.1 at 3.3 Hz |
| Boost boots firing | strong (1.5 / 1 at 13 / 6 Hz, ×500) |
| Docking | 0.5 s, small |
| Big landing (giant ship) | ×400 |
| Speed lines | drawn 6 m from the camera |
| The suit view | the helmet bobs 0.2 with the pack |

## 2.6 HUD for flight and movement

- **A compass strip** at the top (276 × 60), markers scale with distance (10 to 211 on foot, **5,000 to 105,000 in
  space**), min marker scale 0.6; 100 notches.
- **Three health pips** by default (up to 9) plus a shield bar; the ship has 6 pips and a shield. Low-health effect at
  1 pip or 40% shield.
- A **hazard panel** (temperature, toxicity, radiation readouts sampled every 0.5 s) with a protection bar; it opens
  the protection item automatically when 16% is left.
- Jetpack fuel as a small arc; life support as a bar.
- Ship HUD: speed, a cruise-drive charge, a target box, markers that snap ("attract") when within a few degrees.

## 2.7 Ours (stage 2): numbers for DokuQuest

Our gravity is 28 b/s² and the jump 8.6 b/s; the reference's own gravity and jump impulse are not in its data, so these
are tuned to keep the reference's *ratios* (kick ≈ 2× hold, climb ≫ glide, free hops near ground).

| Our jetpack (Mk 1) | Value | Why |
|---|---|---|
| Ignition kick | +56 b/s² for 0.4 s (min 0.2), on top of the hold | the "burn with a kick" |
| Hold (up) | 34 b/s² (net +6 against gravity) | slow honest climb |
| Climb cap | 12 b/s | streaming and fall damage stay sane in a 256-tall band |
| Air control | 14 b/s² to a cap of 6 b/s while burning; 4 b/s² unpowered | weak sideways like the reference |
| Tank | 2.75 s of burn (Mk 2 4 s, Mk 3 5.5 s, Mk 4 6.5 s) | |
| Refill | 0.5 tank-seconds a second on ground, 0.25 in air (×5 in a ship or station) | |
| Sideways burn | ×2.5 drain | |
| **Free hop** | burning within 3 blocks of solid ground costs nothing | hopping over hills is free |
| Airless or low-g worlds | kick ×1.75, hold ×1.3 | moon bounding |
| Sprint boost (module) | double-tap jump in air: +40 b/s² forward for 0.2 s bursts, drains 6/s | |
| Melee launch | jump within 0.5 s of a melee hit: +5 b/s forward impulse | a skill to learn |
| Camera | kick FOV +3 for 0.3 s; a 0.002 hum while burning; flames and dust ring on the ground under you | |
| HUD | a fuel arc round the crosshair (already planned), turning red under 0.5 s | |

**Space thrusters (in a suit, zero g):** 10 b/s² push in any of six directions relative to the look, cap 10 b/s
(20 near the ship, as the reference's tether), brake 1 b/s² when the dampener is on (toggle), drain ×0.3. Roll 60°/s.
A spin of up to one turn over 5 s when hit.

**Ship speeds (with SPACE_IDEAS_2 d.4/d.5, which this refines):**

| Situation | Min | Cruise max | Boost max | Notes |
|---|---|---|---|---|
| Low over land (band y < 200) | **0 for hover-capable hulls, 8 for others** | 30 | 45 | chunk streaming caps it |
| High air (y 200–250) | 8 | 45 | 60 | far view carries the look |
| Orbit bubble | 0 | 60 | **150** | ×2.5 boost like the reference's space boost ratio is too fast for us; 150 matches d.4 |
| In-system cruise drive | — | 1,500 (through the system bubble) | — | charge 2 s, stops 5 body radii out, 10 s max, cooldown 2 s, costs cruise fuel |
| Lift-off | hover to 24 blocks in 2 s | | | costs 25% of the lift thrusters' charge |

Camera: boost FOV +2 pulsing at 2 Hz for 0.5 s; thrust hum; landing thump 0.1 for 0.5 s; jump: FOV to 60 then back,
fine buzz.

---------------------------------------------------------------------------------------------------------------------

# 3. The gameplay loop and progression

## 3.1 The opening, step by step (the reference's tutorial order)

1. Wake on a planet beside a **crashed ship**. Suit systems warn; the scanner is damaged.
2. Mend the **hand tool and scanner** with basic minerals; mine with the beam (it runs on the common plant-fuel).
3. Find the crash site's supplies, follow a chart to a **sealing part**, make "advanced materials".
4. Build a **portable refiner**; process materials.
5. Fix the **lift thrusters** (pure iron ×100 + a jelly made from the blue lift crystal), fuel them; fix the **cruise
   drive** (a seal and plating).
6. Install the **survey binoculars**; scan fauna, flora, minerals.
7. **Leave the planet.** Fly to the system's station; learn trade and money.
8. Build the **star-jump drive** (the mixed star metal ×125 and 5 chips), learn to make **jump cells** (a rare
   energy component sealed in a housing).
9. Fuel the drive; **jump** to another system. The long road to the centre opens.

Our start (SPACE_IDEAS_2 a.4–a.6) already matches steps 1–7. What we should add from this: **separate repairs for
three engines** (lift, cruise, jump) so that leaving the planet, crossing the system and jumping between stars are three
gates; and the **jump cell** as a crafted consumable, not a block of fuel.

## 3.2 Raw materials by role and tier

The reference has about 60 raw materials. By role (our descriptions; values are base trade prices):

| Role | Tier 1 (common) | Tier 2 | Tier 3 | Where found |
|---|---|---|---|---|
| **Beam and life fuel** | red plant fuel (12), refines 2:1 to a dense form (24) | | | every plant, every tree |
| **Life air** | the breathable gas (34) | | | glowing red plants; makes life-support gel |
| **Hazard catalyst** | an orange salt (41) | its refined form (82) | | yellow pods; recharges hazard protection and ship shields |
| **Build metal** | grey iron dust (14) | pure (28) | magnetised (82) | every rock; plating, ammo, base parts |
| **Sand** | silicate powder (2) | | | sand; glass |
| **Star metals** (one per star colour) | yellow-star metal (41) | red-star (83), green-star (114), blue-star (132), purple-star (132) | "activated" variants on extreme planets (75–165) | deposits on planets of that star colour |
| **Mixed star metal** | made from any star metal: 2 yellow → 1, 2 red → 2, 2 green → 3, 2 blue or purple → 4 | | | the key crafting metal |
| **Biome elements** (one per biome kind) | lush (62), dust (62), toxic (62), radioactive (62), cold (62), hot (62), lava (62) | | sea world (72), gas giant (82): purple systems only | surface deposits |
| **Caves** | blue cave mineral (76) | ionised (162) | | cave walls |
| **Sea** | sea salt (101) | refined sea mineral (205); a sea plant compound (201) | | underwater |
| **Lift fuel** | a blue lift crystal (34); its heavy twin (34) | | | blue crystals on every planet |
| **Cruise fuel** | a white neutron-rich crystal (6) | | | **asteroids** |
| **Asteroid metals** | a pale asteroid metal (186) | a yellow asteroid metal (353) | a white asteroid metal (505) | asteroids (rare asteroids for tier 3) |
| **Gases** | a green gas (20) | a purple gas (20); an orange gas (20) | a blue gas (35, purple systems only) | gas extractors |
| **Creature** | dung (30) from fed animals; a creature-harvested element (40) | | | animals |
| **Crops** | one per biome (12–70), cave bulb (41), sea kelp (41) | | | gathered or farmed |
| **Junk** | five space-junk grades (20) | | | derelicts |
| **Currencies** | credits; tech scrap (salvage currency); a third premium currency | | | |

Rules worth taking: **every planet gives the four basics** (plant fuel, life air, catalyst salt, iron dust); **star
colour decides the star metal**; **biome kind decides the biome element**; **asteroids give cruise fuel and precious
metals**; **caves and seas** give their own.

## 3.3 Refining: the recipe shapes

361 refining recipes: **85 one-input, 182 two-input, 94 three-input**. Times 10 s to 3,600 s (most 60–90 s; big
yields 900–1,200 s). The shapes:

| Shape | Example (by role) | Ratio |
|---|---|---|
| **Refine up** | iron dust → pure iron; 2 pure → 1 magnetised | 1:1, 2:1 |
| **Refine down** (reversible) | 1 magnetised → 2 pure; dense fuel → 2 plant fuel | 1:2 |
| **Concentrate with air** | 2 plant fuel + 2 air → 5 dense fuel; 2 sea salt + 2 air → 5 refined sea mineral | +25% |
| **Concentrate with a catalyst** | 1 plant fuel + 1 catalyst salt → 1 refined catalyst | |
| **Star metal to mixed metal** | 2 → 1/2/3/4 by star colour | the colour ladder pays |
| **Star metal + iron** | 1 blue-star metal + 1 iron dust → 4 magnetised | |
| **Grow a crop** | biome element ×2 + air → 1 crop; crop ×2 + sea salt → biome element | |
| **Turn one biome element into another** | 2 lush + iron → 1 toxic, 2 dust + iron → 1 lush ... a six-step cycle | trade-free fallback |
| **Gas cycle** | 3 of gas A → 1 of gas B → … | |
| **Trade goods** | biome element ×30 + cave or iron ×60–120 + an asteroid metal → 1 alloy (worth 25,000) | high-value "sell" items |
| **Fuels** | dense fuel ×25 + catalyst salt ×10 + mixed metal ×250 → 1 jump cell (600 s) | the big refinery recipe |
| **Salvage** | rare drops → tech scrap ×15–230 | |

**Components (crafted, not refined)**: plating = iron dust ×50; fibre tubes = plant fuel ×50; a seal = dense fuel ×30;
a chip = mixed metal ×40 + tubes; pressure wiring = tubes ×2 + sea salt ×20 + lift crystal ×40; lift jelly = lift
crystal ×40; lift fuel = lift crystal ×40 + plating; air gel = jelly + plant fuel ×20; a battery = cave mineral ×10 +
iron ×5; a shield cell = cruise fuel ×50 + the yellow asteroid metal ×20; the jump cell's two halves = mixed metal ×25 + dense fuel ×20,
and a housing. **Shape: one or two inputs, round numbers (20, 25, 30, 40, 50), and every component used by 3+
recipes.**

## 3.4 How gear gates travel further

The core of the loop is a chain of gates, each needing the last:

| Gate | What blocks you | What opens it |
|---|---|---|
| Leave the planet | broken lift thrusters, no lift fuel | mend + refuel (plating, jelly) |
| Cross the system | broken cruise drive, no cruise fuel | mend; cruise fuel from **asteroids** (so space must be visited) |
| Survive a planet | the hazard drains protection | protection modules for heat, cold, toxic, radiation (part 4) |
| Jump to another star | no jump drive, no jump cells | jump drive (mixed metal + chips), jump cells (refinery) |
| **Reach red stars** | the drive cannot target red | the **red drive upgrade**: mixed metal ×250 + 3 wiring harnesses (a bought component) |
| **Reach green stars** | | the **green upgrade**: **red-star metal ×250** + 4 harnesses (you must have been to red stars) |
| **Reach blue stars** | | the **blue upgrade**: **green-star metal ×250** + 5 harnesses (from green stars) |
| **Reach purple stars** | | a late story reward |
| Jump further | jump range | range modules +50 to +265 light-years; ship class bonus up to +120% |
| The centre | distance | 1,000 jump fuel for a direct jump to the centre; black holes skip ahead (about 15 ± 2 galaxy cells toward it) |

**This ladder is the thing to copy:** each colour's upgrade costs the previous colour's metal, so the player *must*
visit each colour in order, and each colour has new biomes (green: odd and green worlds; blue: blue and frozen-odd;
red: red and lava; purple: sea worlds and moons of all kinds).

## 3.5 Technology slots and categories

Technology categories: suit (47 items), hand tool (72, including weapons), ship (27 + 37 for all but grown ships + 18
for all ships), grown organic ship (17), modular ship (5), carrier (19), vehicles (20 + walkers 22 + submarine 8), maintenance
(91, for base machines).

| Holder | General slots | Tech-only slots | Cargo | "Supercharged" slots |
|---|---|---|---|---|
| Suit | 24 | 12 | (separate cargo grid) | 3 |
| Hand tool small / medium / large | 9–18 / 13–20 / 17–30 (all tech) | | | 4 |
| Small fighter / medium / large | 24–28 / 24–32 / 30–38 | 14–19 / 14–24 / 19–30 | | 4 |
| Hauler small / medium / large | 30–36 / 36–40 / 40–48 | 12–18 / 18–24 / 20–30 | | 4 |
| Explorer small / medium / large | 24–29 / 24–32 / 30–38 | 14–19 / 19–24 / 24–30 | | 4 |
| Shuttle small / medium / large | 24–32 / 28–36 / 32–42 | 12–19 / 18–26 / 18–28 | | 4 |
| Ornate (rare) | 24–32 | 14–30 | | 4 |
| Grown organic ship | 36 | 30 | | 4 |
| Warden-built ship | 32–40 | 22–28 | | 4 |
| Sail ship | 24–36 | 13–30 | | 4 |
| **Modular ship** | **40–48** | **20–30** | + **160-slot hold** | 4 |
| Carrier small / medium / large | 15–19 / 24–34 / 35–48 | 8–12 / 12–20 / 18–30 | | 4 |
| Vehicles | 30–50 | 26–30 | | 3 |
| Storage chests | 50 each, 10 of them | | | |

Two placement rules make slots a puzzle: **supercharged slots** (up to 4 per grid, in the first 3 rows) add **+25%**
to a tech's bonus; and **adjacency**: technology of the same kind side by side gets a small bonus. So players lay out
their grids.

**Core technology** (always installed, cannot be removed, chargeable):

| Holder | Core tech | Charge | Recharged by |
|---|---|---|---|
| Suit | hazard protection | 80 | catalyst salt, refined catalyst, batteries |
| Suit | life support | 100 | life air, air gel, a cold element |
| Suit | jetpack | (tank 2.75) | refills itself |
| Ship | lift thrusters | 200 (−50 per take-off) | lift fuel, a radioactive element |
| Ship | cruise drive | 200 | cruise fuel, a dust element |
| Ship | star-jump drive | 120 (one jump per cell) | jump cells |
| Ship | ship shield | 200 (strength 0.65) | catalyst, shield cells |
| Hand tool | mining beam | 200 (×2 per item) | plant fuel, dense fuel, a hot element |
| Hand tool | terrain shaper | 600 (×3) | iron |

## 3.6 Upgrade modules and their classes

Two kinds of upgrade:
1. **Blueprint upgrades**: learnt recipes you build from materials (a fixed bonus, e.g. +20% protection, boost boots,
   the red-star drive).
2. **Rolled modules** bought or found in grades: **C (normal), B (rare), A (epic), S (legendary)**, plus an illegal
   grade with wider rolls (from outlaw traders) and a junk grade (sea salvage, tiny bonuses). A module rolls 1–2 stats
   (C), 2–3 (B), 3–4 (A), 4 (S) from its table; the best values are weighted rare. Up to three of the same kind may be
   fitted; their bonuses stack.

Stat ranges (multipliers; × 1.1 = +10%):

| Module | C | B | A | S |
|---|---|---|---|---|
| Jetpack: tank | ×1–1.5 | ×1–1.65 | ×1.5–2.2 | ×2–2.35 |
| Jetpack: drain | ×0.90–0.95 | ×0.85–0.90 | ×0.80–0.85 | ×0.75–0.85 |
| Jetpack: refill | ×1.01–1.05 | ×1.05–1.15 | ×1.1–1.3 | ×1.15–1.35 |
| Jetpack: ignition | — | ×1.01–1.05 | ×1.01–1.1 | ×1.05–1.15 |
| Jetpack: sprint stamina / recovery | +0.1–0.2 / ×1.01–1.1 | +0.1–0.3 / ×1.1–1.2 | +0.2–0.5 / ×1.2–1.3 | +0.4–0.5 / ×1.3–1.5 |
| Life support: size / regen | — | +5–20% / ×1.01–1.1 | +20–50% / ×1.01–1.25 | +50–100% / ×1.25–1.5 |
| Hazard (heat, cold, toxic, radiation): protection / damage taken | — | +200–300 / ×0.95–0.99 | +240–320 / ×0.85–0.95 | +280–360 / ×0.8–0.9 |
| Underwater air | — | +90–120 | +120–180 | +180–240 |
| Suit shield strength | +10–15% | +15–20% | +20–30% | +30–35% |
| Ship cruise: fuel use / boost / boost turning | ×0.90–0.95 / +1–10% / +1–7.5% | ×0.85–0.90 / +10–15% / +1–12% | ×0.80–0.85 / +10–20% / +5–16% | ×0.8 / +10–25% / +5–18% |
| Ship lift: take-off cost | ×0.90–0.95 | ×0.85–0.90 | ×0.80–0.85 | ×0.8 |
| Ship jump range | +50–100 ly | +115–165 | +165–220 (and the cell rule) | +220–265 |
| Ship shield | +5–10% | +5–10% | +10–20% | +20% |
| Ship guns damage | +8–16 | +12–20 | +16–24 | +20–28 |
| Mining beam: speed / heat time / drain | ×0.90–0.95 / ×1.05–1.15 / ×1.01–1.1 | ×0.85–0.95 / ×1.15–1.2 / ×1.1–1.15 | ×0.8–0.9 / ×1.2–1.4 / ×1.15–1.2 | ×0.8–0.85 / ×1.4–1.5 / ×1.2 |
| Scanner: radius / finds | ×1.05–1.1 / +10–20 | ×1.1–1.2 / +25–50 | ×1.2–1.3 / +50–100 | ×1.3–1.4 / +65–100 |

## 3.7 Ship and tool classes

A ship or tool comes in class **C, B, A or S**, which sets its base bonuses (percent) and its slot range:

| Ship kind | C | B | A | S |
|---|---|---|---|---|
| Fighter (damage / shield / agility) | 8–15 / 0 / 5–15 | 24–45 / 8–15 / 15–20 | 50–75 / 24–30 / 20–30 | 70–90 / 24–38 / 35–45 |
| Hauler and modular ship (shield / jump / damage / agility) | 18–30 / 5–10 / 0 / 0 | 40–55 / 8–15 / 3–8 / 0–5 | 60–75 / 23–37 / 8–15 / 5–10 | 95–125 / 45–58 / 15–30 / 10–15 |
| Explorer (jump / shield / agility) | 15–25 / 0 / 5–10 | 30–45 / 4–16 / 10–20 | 50–85 / 15–25 / 20–25 | **90–120** / 30–40 / 25–32 |
| Shuttle (all four) | 0 | 3–8 | 8–15 | 25–30 (agility 15–35) |
| Ornate, rare (damage / shield / jump / agility) | 35–50 / 55–60 / 50–65 / — | same | same | 50–75 / 70–90 / 75–95 / 40–50 |
| Sail ship (damage / shield / jump / agility) | 8–15 / 8–15 / 8–15 / 5–10 | 23–45 / 8–30 / 15–30 / 10–20 | 45–60 / 23–38 / 30–45 / 20–30 | 60–75 / 23–50 / 38–50 / 35–40 |
| Carrier (jump / fleet) | 7–15 / 1–10 | 10–19 / 10–20 | 40–60 / 20–40 | 60–80 / 40–60 |

| Hand tool kind | C (damage / mining / scan) | S |
|---|---|---|
| Pistol | 0 / 5–10 / 10–20 | 0 / 20–35 / 45–50 |
| Rifle | 0–5 / 0 / 0–5 | 15–20 / 0 / 15–20 |
| Experimental and royal | 0–5 / 5–10 / 40–50 | 15–25 / 25–30 / 100 |
| Alien | 10–15 / 0–5 / 20–25 | 25–35 / 15–20 / 50–60 |
| Robot-made | 10–20 / 0–5 / 20–25 | 32–50 / 10–15 / 45–55 |
| Ancient (three colours) | 5–10 / 0–15 / 20–25 | 10–20 / 35–50 / 40–50 |
| Staff | 10–20 / 0–5 / 20–25 | 25–50 / 10–15 / 40–50 |

Moving a ship or tool between save contexts costs 300,000 to 20,000,000 credits (ships) or 10,000 to 10,000,000 (tools),
or 1,000 to 2,800 tech scrap (tools 900 to 2,200); a crashed ship is 70% cheaper to buy, its broken slots 90% cheaper to mend.

## 3.8 Economy and trade

Seven economy kinds in **two loops**: each sells one category and wants another.

| Economy | Sells | Wants |
|---|---|---|
| Mining | minerals | energy |
| Power | energy | tech |
| High tech | tech | components |
| Manufacturing | components | minerals |
| Trading | commodities | exotics |
| Scientific | exotics | alloys |
| Fusion | alloys | commodities |

So the first four form a loop of four and the last three a loop of three. Prices: a system **sells** you its own
category at ×0.7–0.9 of base (cheap) and **buys** what it wants at ×1.4–1.8 (×1.8–2.8 in a surge). Selling 100 of a
crafted product moves its price 30%; 100 of a raw material, 3%. Systems also have a wealth level (poor, average,
wealthy) and a conflict level (low, medium, high, pirate) shown on the galaxy map.

## 3.9 Stations and services

Every inhabited system has one station (a hub with a landing hangar). The services below are the ones the cost and
interaction tables price (the station's layout itself is in binary scene files): the **trade terminal**; tech
merchants (blueprints for suit, tool and ship, each kind dispensed by one people); buying a landed ship or a tool;
buying a **suit slot**, a ship slot or a tool slot (one suit slot token per station); missions and guild envoys; an
appearance changer (part 8); repair and refuel; a refiner. Small outposts on planets give landing pads, trade terminals
and mission towers. A rare roaming hub joins players together (part 7). **Requirement:** some station services need
standing (30 with the people, 15 with the guild).

## 3.10 Factions and standing

Four peoples (three living species and a machine people), three guilds (traders, explorers, mercenaries) and outlaws.
Each has a standing number with **11 ranks
at −5, −2, 0, 3, 8, 14, 21, 30, 40, 60, 100** (outlaws: −5, −2, 0, 5, 12, 20, 32, 50, 75, 100, 150). Standing rises with
missions, learnt words and helping their ships; it falls by attacking them. High standing gives up to **50% off** tech.
Words of each people's language (four languages) are learnt one at a time from stones, terminals and people (ranks at 5, 10, 50, 100 …
650 words) and slowly translate what people say.

## 3.11 Missions

Mission tables by source: the core story, tutorial, procedural planet missions, space-outpost and space-point missions,
station missions, guild missions, outlaw missions, carrier fleet missions, settlement missions, recurring and seasonal,
multiplayer and community. Group missions recur every 600 s. A **journey** score rises in steps of 5 points to unlock
titles. Statistics have their own 11-step ladders (systems warped to: 5, 10, 15 … 75; credits 75,000 … 2,000,000).

## 3.12 The main path toward the centre

The story tables (read only for their order and objective kinds) send the player from the crash to stations, then
along signals and guide stations; the **galaxy's centre** is the long goal, and the save tracks which galaxy the
player is in (its universe address and a reality counter), so reaching the centre moves the player on. Black holes in
many systems jump the player toward the centre (about 15 galaxy cells closer, ± 2). A direct jump to the centre costs
1,000 jump fuel. Long journeys are measured in jumps (5 to 75 in the stat ladder).

## 3.13 Ours (stages 7 and 8)

- **Five star colours, one ladder.** Our home system is amber. Map them to DokuQuest's metal ladder
  (SPACE_IDEAS_2 c.5, SHIP_KIT_NOTES 5.2): **amber** systems have moonsilver; **ember** (red) systems sunbrass;
  **verdant** (green) nebulite; **azure** (blue) starheart; **violet** systems the last shards. The jump drive's
  **colour tuners**: the ember tuner costs moonsilver ×64 + 3 logic cores; the verdant tuner costs **sunbrass** ×64
  (only found at ember stars); the azure tuner costs **nebulite** ×64 (only verdant); the violet tuner is a story
  reward from the fourth fragment boss. This is the owner's "progress by upgrading to travel further" made literal.
- **Three engines, three gates**: lift thrusters (leave a world: 25% of a charge each), the cruise drive (cross a
  system: fuel from asteroids), the jump drive (one jump cell per jump). Each has its own repair step in the story
  (SPACE_IDEAS_2 a.6).
- **The four basics on every world** (a plant fuel, an air gas, a catalyst salt, an iron dust), one **biome element**
  per body kind, and the star metal of the system. Refining shapes from 3.3 for our machines (2:1 up, 1:2 down, +25%
  with air, biome-element cycle as a fallback).
- **Hazard ladder**: worlds are safe, warm, hot, extreme by star colour and kind; protection modules per hazard
  (SUIT_AIR_PACK_NOTES).
- **Economy loops**: each station (SPACE_IDEAS_2 e) gets one of seven economies; it sells its category cheap
  (×0.8) and pays ×1.6 for its want. Trade runs become a way to earn credits.
- **Standing**: the 11-rank ladder for our factions (station folk, villagers off-world, miners' guild, explorers'
  guild, raiders).
- **Story**: the rift's fragments (roadmap stage 8) sit one per star colour, each guarded by a boss; the last shard at
  the centre. Black-hole-like **rifts** skip toward the centre at a cost.

---------------------------------------------------------------------------------------------------------------------

# 4. The hand tool and the suit

## 4.1 The suit

| Part | Base | Notes |
|---|---|---|
| Slots | 24 general, 12 tech, 3 supercharged | more slots from wreck pods on planets (one token each) and one per station visit |
| Health | 3 pips (max 9); regenerates after 10 s without damage | |
| Shield | 100; recharges after 10–30 s without damage | absorbs hits first |
| **Life support** | 100 charge; drains at a low **0.02/s**, medium **0.25/s** or high **0.9/s** rate (when each rate applies is decided in code, not data), **0.2/s** floating in space, **3/s** in deep water | recharged by life air or gel |
| **Hazard protection** | 80 charge; drains while a hazard is present | recharged by the catalyst salt |
| Hazard damage | starts after protection is gone; at least 20 s between warnings | normal difficulty: time ×0.9, damage ×0.8; hard: time ×0.3 |
| Underground | protection recharges ×1.5 (×3.5 on hard) in caves | caves are shelter |
| In a vehicle | hazard ×1/3 | |
| Early game | hazards act ×10 slower at the start, ×1.6 slower for a while after | a soft start |
| Jetpack | tank 2.75 (part 2.2) | |

**Suit technology** (blueprints, our descriptions): a protection weave (+20% protection), a life-support booster, a
stamina booster, **boost boots** (double-tap boost), an **air-refill engine** (the jetpack refills in the air), four
hazard guards (heat ×1.2 and the like for cold, toxic, radiation), an underwater breather, a **pressure guard**, a
vehicle summoner, a **refiner worn on the suit** (two grades), a protective glove, three language translators, a cargo
rocket, a small fishing boat, an auto-feeder.

## 4.2 The hand tool

**Modes and attachments** (each is a technology in the tool's grid; the player swaps between the beam, the shaper and
a weapon):

| Mode | Base numbers | Notes |
|---|---|---|
| **Mining beam** | heats up in 8 s, damage 20, cool-down 0.6, drain 1.2; range 100; beam core 0.04 wide with a flicker | an advanced beam cuts ×0.85 time and opens harder deposits |
| **Scanner** | pulse; finds minerals, flora, fauna; scan radius ×1.05–1.4 with modules | |
| **Survey binoculars** | tag and catalogue at range (10,000 in space) | earns credits per discovery |
| **Terrain shaper** | add sizes 0.8–3.6 (8 steps of 0.4), dig sizes 0.8 / 1.6 / 3.2, flatten 2; range 40; charge use factor 0.4 per edit (×2 in survival), charged with iron | a red beam light `#ff3535` |
| Weapons | a basic energy rifle (damage 180, range 300, rate 7.5, clip 64), a shotgun, a rapid-fire gun, a charged beam, a heavy cannon, a grenade launcher, a terrain-blasting grenade, a stunning grenade | |
| Utility | a frontal shield, a cloak, a scope, a fishing line, a gravity grabber that carries objects | |

**Classes and kinds** in 3.7. **Modules** in 3.6. Slots 9–30 by size.

## 4.3 What our multitool adds from this (stage 5)

SHIP_KIT_NOTES 3.2 already defines our Multitool (modes Cut, Build, Weld, Scan, Salvage, Paint; marks 1–5; modules at
the cradle). From the open-space reference add:
- **Graded modules (C/B/A/S) with rolled stats** for the cradle's modules (Overdrive, Coolant loop, Survey lens …):
  a C module rolls 1–2 of its stats at the low end, an S module all of them high (ranges in the style of 3.6). Found
  in wrecks, sold by station tech dealers, crafted at the cradle up to B.
- **Tool classes**: a found or bought tool has a class C to S that adds +5% to +35% cut speed and +10% to +50% scan
  range, and a slot count 3 to 6 (our tools are smaller than the reference's). Marks still set what it can cut.
- **Supercharged sockets**: one socket per tool glows; a module there works +25%.
- **Shape mode** (a sixth mode or a module): add or dig a sphere of blocks in sizes 1, 2, 3 (the reference's 0.8–3.6
  m), flatten a 2-block disc, costing the block material; range 16 blocks.
- **The tool's own energy runs on a plant fuel** (our biome plant fuel), ×2 per item, so the four basics matter.

---------------------------------------------------------------------------------------------------------------------

# 5. Planets

## 5.1 Generation inputs

**Star colour → biome weights** (a body's biome is drawn from these):

| Star | Lush | Toxic | Hot | Radioactive | Frozen | Barren | Dead | Odd | Colour-special | Swamp | Lava | Sea world |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Yellow | 2 | 1 | 1 | 1 | 1 | 1 | 2 | 0 | 0 | 0 | 0 | 0 |
| Green | 1 | 1 | 1 | 1 | 1 | 1 | 2 | 1 | green 1 | 0 | 0 | 0 |
| Blue | 1 | 1 | 1 | 1 | 1 | 1 | 2 | 2 | blue 1 | 0 | 0 | 0 |
| Red | 1 | 1 | 1 | 1 | 1 | 1 | 2 | 3 | red 1 | 0 | 0 | 0 |
| Purple | 1 | 1 | 1 | 1 | 1 | 1 | 1 | 1 | red/green/blue 0.66 each | 0.2 | 0.2 | 0.66 |

"Prime" (richer) planets use another table with swamp and lava weights 1–2 and the colour-special biome at 3. A
starting planet is never lush or dead: it is toxic, hot, radioactive or frozen, so **the first world is hostile**.

**Biome sub-types** (each biome has 4 to 15): standard; high-quality; variants A–D (rocky, odd, spores, eggs,
tentacles, pillars, coral, hives, shield-trees, glowing, spike crystals); **huge props** (giant plants, rocks or
rings); **infested** (with burrowing worm hazards); **structure** (ruins everywhere); **bubble/ocean**; **islands**;
remixes; and a whole-world variant (jungle, swamp, floral, burnt, noxious, irradiated, desolate, subzero, lava).

**Terrain inputs per biome**: noise layers (base, hills, mountains, rock, underwater, elevation, continents), grid
layers (small, large, and resource veins by type), features (rivers, craters, arches, small arches, blobs), caves,
water frequency 0.9 (high water 0.5), rock and substance tile frequency 0.25 each. **Cloud settings** per biome (1.6).
**Screen colour filters** per world, weighted: the default 1.6, vintage 0.15, vibrant 0.15, stormy 0.1, and nine rare
odd filters at 0.01 each (retro, hue shifts): a cheap way to make a rare world look strange.

## 5.2 Weather, storms and hazards

Temperatures (normal / extreme planet), toxicity and radiation by weather kind:

| Weather | Day temp | Night temp | Storm temp | Toxicity (storm) | Radiation (storm) | Storms |
|---|---|---|---|---|---|---|
| Clear | 20 | −10 | 0 | 0–20 | 0–20 | none |
| Clear cold | −15 | −20 | −15 | 0–20 | 0–20 | none |
| Humid / swamp | 12 / 20 | 9 / 12 | 92 / 140 | 80 / 101 in storms | 0–20 | low 0.6–0.7 / high 0.2–0.3 |
| Rain | −20 / 30 | −40 / −92 | −60 / −92 | 0–20 | 0–20 | 0.7 / 0.3 |
| Dust | 10 / 50 | −50 / −80 | 92 / 120 | 0–20 | 0–20 | 0.7 / 0.3 |
| Hot (scorched, lava, fire) | 50 / 92 | 49 / 88 | **92 / 300** | 0 | 0 | 0.7 / 0.3 |
| Red-special | 72 / 135 | 52 / 92 | 135 / **410** | 0 | 6–20 | 0.7 / 0.3 |
| Snow | −50 / −92 | −52 / −92 | −92 / −120 | 0 | 0 | 0.7 / 0.3 |
| Blue-special | −72 / −135 | −92 / −165 | −210 / **−310** | 0 | 0 | 0.7 / 0.3 |
| Toxic | −20 / 30 | −30 / 10 | −20 / 20 | **50 / 92** (92 / 100) | 0–20 | 0.7 / 0.3 |
| Green-special | −20 / 30 | −30 / 10 | −20 / 20 | **72 / 135** (135 / 210) | 3–8 | 0.7 / 0.3 |
| Radioactive | −20 / 30 | −30 / 10 | −20 / 20 | 0–20 | **50 / 92** (92 / 300) | 0.7 / 0.3 |
| Gravity storms | 20 | 0 | −5 | 0 | 0 | 0.7 / 0.3 |
| Odd | 20 | −10 | 0 | 0–20 | 0–20 | always calm |

Space itself: temperature 0, radiation 5, toxicity 0. Stations 18–22°.

**Storm timing**: calm-storm planets wait **900–2,400 s** between storms of 120–180 s; stormy planets **120–620 s**
between storms of 150–320 s. Warning **25 s** before, 20 s transition. Storms add bonuses too: a heat storm boosts the
jetpack, a toxic storm boosts sprint, a cold storm cools the mining beam, a radiation storm raises mining yields.

**Hazard events** (each lives 10–150 s, more on extreme planets):

| Event | When | Life |
|---|---|---|
| Meteor shower: 4–6 meteors, radius 18–28 marked on the ground, 3.5 s warning, damage radius 3; 5% leave a rare rock | at night, not in storms | 14–15 s |
| Lightning strikes | in storms (gas giants: always) | 11 s |
| Tornadoes | in storms (gas giants: always) | 50–100 s |
| Firestorm patches | any time / in storms | 50–150 s |
| Dust devils | any time | 15–20 s |
| Gravity anomalies, electric anomalies | calm | 15–25 s |
| Radiation pockets, toxic clouds | calm (50% on extreme planets) | 20 s |
| Geothermal vents, lava vents | calm (50% on extreme) | 15 s |
| Spooky haunting | special worlds | 10 s |

Up to 16 hazard "gifts" (loot left by hazards) at once, within 100, for 60 s.

## 5.3 Resources per biome

| Biome | Biome element | Crop | Hazard |
|---|---|---|---|
| Lush | a pale lush element | a star-shaped bulb | mild |
| Dust (barren) | a golden dust element | cactus flesh | heat at day |
| Toxic | a pungent green element | a fungal mould | toxicity |
| Radioactive | a glowing yellow element | a glowing root | radiation |
| Frozen | a blue frost element | frost crystals | cold |
| Hot (scorched) | a red-hot element | a fire fruit | heat |
| Lava | a black lava-rock element | | heat |
| Sea world (purple systems) | a pale sea-world element | sea kelp | water |
| Gas giant (purple systems) | a crystallised gas element | | storms |
| Caves (all) | blue cave mineral | cave bulb | |
| Dead (airless) | rusted metal junk | | none or radiation |

## 5.4 Flora, including hostile plants

**Gatherable plants** on every world: a fuel plant, a commodity plant (sells), a tech plant, one crop plant per biome,
farmable versions of each, a creature-dung bush, a gravity-ball plant, a venom-sac plant, egg-white plants.
**Hostile and active plants**:

| Plant (our description) | What it does |
|---|---|
| Snapping trap plant | bites when you come close |
| Tentacle plant | lashes out of the ground |
| Spiky hazard plant | spikes that hurt on touch |
| **Proximity plant** | a bulb that bursts a toxic cloud when you walk near |
| Spore vent | puffs a damaging cloud |
| Egg clusters (small, medium, large) | crack open into biting worms when disturbed (toxic worlds) |
| Floating gas bags | drift in the air; burst for gas |
| Rolling plants | tumble across the ground |

Giant flora (huge-props biomes) multiplies plant scale for whole worlds of towering stalks or rings.

## 5.5 Creatures

**Body plans** (with the scale range a creature may roll; 1.0 ≈ a deer):

| Group | Body plans and scale ranges |
|---|---|
| Small ground | rodent 1.4–2.5, mole 0.4–3, beetle flyer 0.4–7, crab 0.75–2 |
| Grazers | antelope 0.4–3, two-legged antelope 0.4–3.6, cow 0.4–3, six-legged cow 0.4–3, **triceratops-like 0.4–12**, strider 0.4–12, glowing strider 4–5 |
| Hunters | cat 0.4–4, six-legged cat 0.4–4, plant-cat 0.4–4, bone-cat 0.4–4, **tyrannosaur-like 0.6–5**, grunt 0.6–12 |
| Odd | blob 0.2–12, spider 0.4–12, arthropod 0.4–12, **walking building 0.4–12**, floating spider 0.4–12, rollers, drillers, ploughs |
| Fliers | bird 0.8–2, small bird 0.5–0.9, flying lizard 1–4.5, flying snake 3.5–4, butterflies 0.25–3 |
| Water | fish 0.6–1.2 (flocks 0.1–0.4), shark 2–3, manta 1.7–3.4, seahorse 0.6–1.2, squid 0.5–4, sea snake 1–2, jellyfish 1, crab, prawn |
| Deep water | creatures scale ×1 at 200 depth up to **×6.5 at 800** |
| Giants | sand worm ×50 (spawn chance 1–20% every 300 s, despawn at 1,500) |
| Swarm and nest | biting bugs, a nest queen, small floating drones |

**Size classes**: medium from 1.2, large from 2.5, huge from 4.5 (max spawned 8, rideable from 2). **Health**: small
200, medium 1,400, large 2,800, huge 3,600; predators 400 / 1,400 / 3,000 / 3,500, and **×1.3 for player-hunting
predators**. **Temperaments**: prey, passive, predator (hunts other animals), player-predator (hunts you), bird, fish
prey, fish predator, butterfly, robot, pet. **Diets**: carnivore, omnivore, herbivore, robot. **50% of predators hunt
the player.** Flee distances: small 5, large 15, passive 10; predators notice at 40 (60 under water). Group sizes by
table: e.g. medium prey in groups of 1–3, passive 1–4. Creatures are active by day, by night or any time. Feeding an
animal makes it friendly, lets you ride it (size 2+), collect dung or milk, and adopt it as a pet with accessory slots.

## 5.6 Points of interest on planets

| Kind (building class) | What it gives |
|---|---|
| Distress signal (ship crash, people), a fallen warden machine | a crashed ship to claim, salvage |
| Observatory, radio tower, beacon, waypoint | maps to other sites, signals |
| Outpost (with pad), shop, trading post, depot, harvester, factory | trade, blueprints, a locked door to break in |
| Monolith, plaque, ruin, treasure ruin, dig site, grave in a cave | lore, language words, buried treasure |
| Shelter, abandoned building, abandoned robot camp | loot, refuge from storms |
| Crashed carrier, cargo drop, scrapyard, damaged machine | big salvage |
| Portal (needs glyphs), terminal, mission tower | story and fast travel |
| Drone hive | enemies and loot |
| Settlement (large building) | a village you can run |
| Wreck pods | a suit slot each |

Start: a shelter and the crash site are placed near the start, at fixed distance ranges.

## 5.7 Ours (stage 7)

- **Every body draws its biome from a weighted table by star colour** (5.1), never lush or calm for the first
  destination; sub-types (rocky, spore, egg, crystal-spike, islands, giant props, ruins) as variants of our body kinds.
- **Hazard numbers** per body kind and storms from 5.2 (scaled: temperature units as ours in `bodies.json`).
- **Storm events** with warnings (25 s), meteor showers that leave a rare-ore rock, lightning on gas worlds.
- **Hostile plants** in our low-poly style: snap-trap, lash-vine, spike-bush, burst-bulb (toxic cloud), spore vent,
  egg cluster that hatches biting worms, drift-bladders; each drops a crafting part.
- **Creatures**: build from our low-poly part kit with the scale ranges and size classes above; temperaments and
  player-predator 50%; deep-water scaling; one giant burrower per sand world.
- **Points of interest**: crash sites with a claimable ship, beacons that reveal sites, ruins with lore words, shelters
  for storms, wreck pods that give a suit slot, trading outposts with pads.

---------------------------------------------------------------------------------------------------------------------

# 6. Ships

## 6.1 Hull kinds

Fighter (combat), hauler (big grid, shields, jump), explorer (jump range), shuttle (all-round, cheap), ornate (rare,
strong at everything), a grown organic ship (evolves with costs 100–430), a warden-built ship, a sail ship, and the
**modular ship** (the corvette you build). Each in small, medium and large; classes C–S (3.7); slots in 3.5. Starter
ships come with **damaged slots** that must be repaired: 12 kinds of breakage (hull fracture, rusted circuits, damaged
gears, burnt-out compressor, melted fuel cell …), each a slot that costs materials to mend. That makes the first ship
grow as you fix it.

**Small ships have no walkable interior**: you climb into a cockpit. The big carrier and the **modular ship** have
real rooms.

## 6.2 The modular ship builder

- **A snap grid of 6 units.** The default layout is a plane of connectors every 6 units from −36 to +36 (13 × 13 =
  169 snap points) around a central core: the ship is built around a fixed core part.
- **About 1,050 parts** in families (counts from the parts table): structural hull pieces **648** (lettered shapes,
  each in two mirror hands and with top/bottom variants), wings **125**, connectors 33, decorations 30, roofs 17,
  **cockpits 13**, **airlocks 12**, thrusters 10, generators 9, **habitation rooms 8**, turrets 7, walls top / middle /
  bottom with windows 7 each, chevrons 6, **shields 5**, landing gear 4, sails 4, doors (top / middle / bottom), ramps 3,
  canopies 3, antennae 4, towers 3, triangular floors, magnet floors, cargo walls 10, wall hangings.
- **Part tags** (what a ship must or may have): cockpit, habitation, landing gear, gun, shield, hull, access, wing,
  engine, reactor, connector, decor, interior, tractor beam.
- **Effect limits**: at most 4 lit landing gears, 10 guns, 10 engines, 4 access ramps, 4 wings drawing effects.
- **Complexity**: a warning at **100 parts** (40 on handhelds).
- **Interior visibility** from outside: 25 / 45 / 80 / 150 m by quality.
- Inside: furniture parts allowed in limited numbers (most at 50, some at 1, 5, 8, 9 or 10), including storage
  containers, terminals, a teleporter, displays, decals, crew terminals.
- **The hold**: 160 cargo slots as well as the 40–48 / 20–30 grid.
- Cruise ×3 faster than a small ship.

## 6.3 Landing, boarding and the carrier

Landing and take-off in 2.4. You board a small ship by climbing into the cockpit (a short animation); the modular ship
lands with a ramp and you walk in. **The carrier ship** (bought or won in a battle) parks in space; you fly into its
hangar. It has a room grid built from parts: corridors (straight, bend, glass, stairs), storage rooms (10), plant
rooms, industrial rooms, a vehicle bay, a teleporter room, a tech room, a shop, a scanner room, a refiner room, crew
rooms for five kinds of specialist, a fleet command room, an extractor, an appearance room, a kitchen, a bio room, and
outside walkways and platforms. **Up to 24 crew** walk about (pilots 4, captains 4, three worker kinds 6 each, at least
2 rooms per crew member). It commands a **fleet of frigates** sent on timed expeditions (combat, exploration, mining,
trade, diplomacy) that come back with loot and stories.

## 6.4 Ours (stages 3, 6, 11)

SHIP_KIT_NOTES 1.3 already defines our cell grid and modules; from this reference:
- **Damaged starter slots**: our starter ship's systems (SPACE_IDEAS_2 a.6) shown as broken sockets on the ship
  computer's slot screen, each mended with materials; as each is mended the ship gains a slot.
- **Ship classes C–S** with base bonuses (3.7) for found and bought ships; slot grids 12–30 for our scale.
- **A part limit** for built ships (warn at 100 modules, like the reference), and effect limits (4 gear, 10 engines).
- **Tags a ship must have** to fly (cockpit, engine, reactor, landing gear) as the commissioning check (SPACE_IDEAS_2
  f.3 already lists required parts; the tag set is a good cross-check).
- **A hold of 160** for a big built ship.
- **A carrier** as a late, station-like ship: rooms from our modules, crew who work stations, a fleet of drones or
  small ships sent on 1–3 game-day expeditions.
- **Landing on worlds** (stage 11): the landing rules in 2.4 (speed < 80 → ours < 12 b/s, angle < 45°, clear footprint
  with 30% tolerance), hover 3 blocks up, settle to the grid (SPACE_IDEAS_2 d.3).

---------------------------------------------------------------------------------------------------------------------

# 7. Multiplayer: what travels with a player

## 7.1 How the reference splits a save

The save is one big **player state** plus a **spawn state** (where you, your ship and your carrier are). The player
state holds, among about 260 fields:

| Personal (travels with the player) | Placed in the universe (stays where it was built) |
|---|---|
| Suit inventories (general, tech, cargo), tool inventory, up to 6 tools (+18 archived) | terrain edits |
| Ships (up to 12 owned, 18 archived) with their layouts and inventories | bases and their building objects |
| The carrier and its inventories, fleet and crew | teleport endpoints |
| Vehicles (7) | settlements |
| Pets (30), eggs | the portal state |
| Health, shield, energy, credits, tech scrap, the third currency | visited systems, discovered wonders |
| Known technology, products, refiner recipes, words | |
| Mission progress, standing and stats | |
| Character look (26 fields) and **6 saved outfits** with names | |
| Banner (icon, colours, title) | |
| Hot keys, journey milestones, galaxy waypoints | |

**Save contexts and masks.** Some modes (expeditions, special events) start the player in a separate "context". A mask
decides what carries into it. The default mask carries **only looks**: seen stories, seen base parts, shop tier,
character customisation, banner, hot keys. A "start from your main save" mask carries ships, tools, vehicles, pets,
currencies, known tech, products, recipes, words, black-hole knowledge, character, banner and wonders, but **not** the
main inventory, chests, bases or terrain. Moving a ship or tool between contexts costs credits or tech scrap (3.7).

**In multiplayer** each player brings their own state into the host's universe: their own ship flies there, their
own inventory and suit, while the world (terrain edits, bases) belongs to wherever it was made. Bases are downloaded
(up to 100). Stats sync within 100 m on a planet and 5,000 in space; creatures and people replicate within 150–200;
updates slow beyond 75–150. A roaming hub station lets players meet and take group missions (recurring every 600 s,
1% chance of an epic one).

## 7.2 Ours (stage 9): the Traveller file

- **A Traveller** is a file in `userDir()/travellers/<name>.json(.gz)`, separate from any world: the character's look
  and outfits, bag, suit and its modules, armour layers, the multitool and modules, known recipes and words, credits,
  standing, levels (XP), story progress flags, and **owned ships** (each ship realm serialised as its block palette +
  sections, plus its systems and stores).
- **A world** keeps: terrain, buildings and chests, placed bases, villages and settlements, the world's stations'
  state.
- **Joining a friend's world**: the client sends its Traveller (validated by the host: item ids known, counts within
  stack sizes, a size cap); the host spawns that player with their gear; their ship appears docked at the host's
  station or parked near the spawn as a temporary realm id. On leaving, the host sends back the Traveller's updated
  state; the friend's world keeps nothing of theirs but what they built there.
- **Masks like the reference**: a world setting chooses what a visiting Traveller may bring: "looks only", "gear and
  ships" (default), "everything". Single-player worlds can also be entered with a Traveller ("travel to this world
  with my character").
- **Anti-cheat stays light**: a host may refuse Travellers with items not in its registry or above its own tier
  setting.

---------------------------------------------------------------------------------------------------------------------

# 8. Character customisation

## 8.1 How the reference builds a character

- **Six species** (one human-like, five alien), each with its own **head set** (the human-like has about 39 heads),
  head shape options, eyes and beak or face features, and **10 presets** (60 in all).
- **Shared body parts** chosen independently, any species:

| Group | Options | Notes |
|---|---|---|
| Body shape | a slider in 5 steps (0, 0.25, 0.5, 0.75, 1) | a bone-scale blend, thin to broad |
| Torso (under layer) | 10 | |
| Chest armour (over layer) | 16 | includes "none" and diving gear |
| Gloves | 11 | |
| Legs | 11 | |
| Boots | 12 | |
| Backpack | 12 | |
| Cape (instead of or with the pack) | 11 | |
| Banner | icon, main colour, background colour, a title | shown to others |

- **Each part has up to three colour channels** (primary, secondary, tertiary) and **texture options**: markings, cloth
  markings, wear and damage, rust, team or guild logos; the first option may hide a channel. The player palette is
  **20 colours**: eight bright (`#de6767` `#ff8500` `#f2d065` `#51bc7e` `#74c9ba` `#3c90de` `#ad86cf` `#e584c2`), white
  `#ffffff`, dark grey `#4c4c4c`, eight dark (`#803939` `#8a5e47` `#c09d70` `#3e7a57` `#3e6f70` `#3b4a67` `#5e4770`
  `#8f556c`), grey `#aaaaaa`, black `#000000`. (Ships, vehicles, pets and carriers each have their own 64-colour
  palettes.)
- **Unlocks**: many parts and palette colours are unlocked by items found or bought (a part "unlock product").
- **Camera per group**: the creator turns the camera to the part being edited (pitch −10° to 30°, yaw ±110°).
- **Six named outfits** can be saved and swapped at an appearance station or a mirror at home.
- **The head pose** is a bone scale too (10 steps), so species heads tilt differently.

## 8.2 Ours (stage 10)

The roadmap asks for a base body in underwear, basic clothes at creation, better clothes crafted, and layers (clothes,
armour, the space suit). From the reference:
- **Body**: a species or look (start with human-like and later two alien looks), **body shape slider in 5 steps**,
  height slider, head from a set of 16+, face parts (eyes, brows, nose, mouth, ears, hair, facial hair) each with
  colour.
- **Layers as separate groups**, each with its own options and **three colour channels** (primary, secondary, trim):
  underwear (always), **clothes** torso / legs / feet / hands (crafted from rough cloth up), **armour** chest, legs,
  boots, gloves (our tiers), **suit** (helmet visor, collar, chest unit, pack). The top visible layer per slot wins;
  the suit hides armour where it covers it.
- **Texture options per part**: wear, dirt, markings, a guild emblem.
- **Palette**: our own 24 colours (8 bright, 8 muted, 6 neutrals, black and white), plus unlockable metal finishes for
  armour.
- **Outfits**: 6 named outfit slots, swapped at a wardrobe block at home or a station's dresser.
- **Presets**: 10 starting looks to pick from, then edit.
- Stored in the Traveller (part 7), so the look travels.

---------------------------------------------------------------------------------------------------------------------

# 9. The 30 things DokuQuest should adopt

In priority order. Stage numbers are the rows of `docs/PLAN_EXPANSION_ROADMAP.md`. Size: *small* a session or two,
*medium* several, *large* a branch of its own.

| # | What | From | Stage | Size |
|---|---|---|---|---|
| 1 | **A three-band tinted space gradient per system** (top / middle / bottom), never black; our 5 star-colour sets (1.10 A) | 1.3 | 4 | small |
| 2 | **A nebula cube per system** (three colours, wisps and tendrils), generated on a worker when the system loads | 1.3 | 4 | medium |
| 3 | **The system light colour**: sunlight in space and on airless worlds takes the system's tint | 1.3 | 4 | small |
| 4 | **Bodies drawn as lit spheres** with atmosphere rims, phases, clouds, and real angular sizes (2–40°), not dots | 1.6, 1.10 B | 4 | medium |
| 5 | **Rings on 30% of bodies** (banded annulus) and **gas giants from a band lookup × colour ramp** | 1.2, 1.6 | 4 | medium |
| 6 | **Per-body sky sets** (sky, upper, horizon, complementary fog, sun) and blue night light, never black nights | 1.4, 1.10 C | 4 | small |
| 7 | **A thin coloured space haze** over everything in space | 1.3 | 4 | small |
| 8 | **Asteroid clusters and ring belts** in the orbit bubble, blue-grey, two noise octaves, kept clear of bodies | 1.7 | 4 | medium |
| 9 | **Flavour objects** (giant heads, bones, gates, lattices) 4–8 per system as landmarks to fly to | 1.8 | 4 | medium |
| 10 | **Traffic**: up to 15 ships coming and going, warping in with a flash, landing at stations | 1.8 | 4 | medium |
| 11 | **The jetpack feel**: ignition kick (0.4 s), weak glide, **free hops within 3 blocks of ground**, refill 0.5/s, sideways ×2.5 drain | 2.2, 2.7 | 2 | small |
| 12 | **Suit zero-g thrusters** with a dampener, roll, tether speed cap, spin when hit | 2.3 | 2 | medium |
| 13 | **Ship flight by situation** (surface, high air, orbit, cruise drive) with light / standard / heavy handling | 2.4, 2.7 | 2 | medium |
| 14 | **Camera kit**: boost FOV pulse, thrust hum, landing thump, jump FOV snap, third-person blends | 2.5 | 2 | small |
| 15 | **Three engines, three gates**: lift thrusters (25% per take-off), cruise drive (asteroid fuel), jump drive (jump cells) | 3.1, 3.4 | 8 | medium |
| 16 | **The star-colour drive ladder**: each colour's tuner costs the previous colour's metal | 3.4, 3.13 | 8 | small |
| 17 | **Four basics on every world** + one biome element per kind + the star metal of the system | 3.2 | 7 | medium |
| 18 | **Refining shapes** (2:1 up, 1:2 down, +25% with air, element cycle) for our refinery and portable refiner | 3.3 | 7 | small |
| 19 | **Slot grids with supercharged sockets (+25%) and adjacency bonuses** for suit, tool and ship | 3.5 | 5 / 6 | medium |
| 20 | **Graded modules C/B/A/S with rolled stats** for suit, multitool and ship | 3.6 | 5 | medium |
| 21 | **Ship and tool classes C–S** with base bonuses, for found and bought gear | 3.7 | 3 / 5 | small |
| 22 | **Damaged starter slots** mended one by one, each giving a slot | 6.1 | 1 / 3 | small |
| 23 | **Economy loops** (seven kinds, sell cheap ×0.8, buy dear ×1.6) at stations | 3.8 | 8 | medium |
| 24 | **Standing ladders of 11 ranks** for our factions and guilds, with tech discounts up to 50% | 3.10 | 8 | small |
| 25 | **Hazards and storms by weather kind** with warnings, events (meteors that leave rare rock, lightning, vents) and cave shelter | 5.2 | 7 | medium |
| 26 | **Hostile plants** (snap-trap, lash-vine, burst-bulb, spore vent, egg clusters) in low poly | 5.4 | 7 | medium |
| 27 | **Creatures by scale range, size class and temperament** (50% of predators hunt the player) | 5.5 | 7 | large |
| 28 | **Points of interest**: crash sites to claim, wreck pods for a suit slot, beacons, ruins with words, shelters | 5.6 | 7 | medium |
| 29 | **The Traveller file**: character, gear, ships and progress travel into a friend's world; masks for what may come | 7.2 | 9 | large |
| 30 | **The layered creator**: body shape slider, three colour channels per part, texture options, 6 saved outfits | 8.2 | 10 | large |

Also noted for later stages: the modular part limit and effect limits (stage 3), the carrier with crew and a fleet
(after 11), screen colour filters on rare worlds (stage 7), black-hole-like rifts toward the centre (stage 8), language
words learnt from ruins (stage 8).

---------------------------------------------------------------------------------------------------------------------

## Sources (local study copy, read only)

- Globals: sky, solar-system generation, galaxy, environment, graphics, terrain, player, character, camera, spaceship,
  AI spaceships, buildable ship, carrier base, fleet, creatures, gameplay, multiplayer, UI, building.
- `metadata/simulation/solarsystem/`: weather (20 kinds), sky colour sets (day, dusk, night, firestorm and gravity
  storm, space common and rare), biome lists per star, biome file lists and the lush biome in full, colour palettes,
  gas-giant atmospheres, space points of interest.
- `metadata/simulation/ecosystem/`: the creature data table and the ground spawn tables.
- `metadata/simulation/space/`: AI ship manager. `metadata/simulation/missions/tables/`: the tutorial table (order of
  steps only). `metadata/simulation/shipbases/`: the default modular layout.
- `metadata/reality/tables/`: raw materials, technology, upgrade modules, products (components only), refining
  recipes, inventories, trade classes, costs, building objects (part ids and limits only).
- `metadata/gamestate/`: the default save (field names), save-context masks, leveled stats, journey milestones,
  customisation colour palettes. `metadata/ui/`: the character customisation UI and HUD layouts.
- Textures viewed for colour and layout only (palettes, gas-giant ramps and band lookup, nebula sprites). Compiled
  shaders and model files were not readable.
