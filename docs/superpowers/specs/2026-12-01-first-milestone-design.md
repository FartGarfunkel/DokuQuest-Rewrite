# The first milestone: the opening of the game (design)

The owner (2026-12-01): "Get me a solid starting ship made as my example shows, proper character creator like I
described and starting space suit in my ship I can equip, and let's make the starting solar system that logically makes
sense: sun, moon, our main starting planet and one or two other planets, with the resources split like I said on
different planets, so the player will have to fix their ship, travel to the other planets and that to be able to get to
the point they could jump to the next system, and a space station that we can go to and check out. Like [the open-space
reference], ship parts are found or made over time. AI ships like [it] would come and go."

Their earlier words this rests on: start aboard a broken-down ship in orbit, beam down, stay on the starting world until
advanced enough to repair the ship; each planet its own ores and resources, some more hostile, rare resources drive better
gear; fuel mined deep inside planets; the sky is real (every body you see is one you can fly to and land on);
everything low-poly in the game's style except player-built structures; character creation with a base body in
underwear, basic clothes at creation, layered clothes + armour + the space suit. Direction: docs/research/DIRECTION_NOTES.md.

## 1. The starting ship (the scout, as the example shots)

Inside: the interior work running now (the faceted canopy bay, warm/cool lighting, the painted skin, a right-sized
dressed interior, the hero console and seats). Outside: the scout's sculpted low-poly hull by the direction notes' hull
rules (three stepped masses, mid-grey with light plates and bronze trim, stacked engine pods glowing azure, a thick lit
octagonal door, low gear and a wide ramp), seen on a spacewalk and from the beam-down view; landing comes with free
flight. A suit stand in the airlock holds the starting suit.

## 2. The character creator

From docs/research/CHARACTER_CREATOR_NOTES.md part 5: a detailed, controller-first creator (body, face, hair and colours
in tabs, previewed on the low-poly body), the base body in underwear, basic clothes chosen at creation, and clothing
layers under armour and the suit (the slots and what hides what). Crafting better clothes (from rags up) is the next step
after this milestone, not in it.

**Built (2026-12-01, branch creator-suit):** the look record is version 2 (`assets/char_creator.h`): the body's sculpt
(shoulders, chest, waist, hips, arm and leg thickness besides height, build, legs and head), 24 natural and 14 other skin
tones, skin patterns, 11 eye shapes, 9 brows, 8 noses, 9 mouths, lip, brow and mark colours, cheeks, age, 12 face marks,
32 hair styles with tips, 12 beards, horns, tusks, snout, scales, tail, the underwear (5 cuts, 15 colours) and the
creation clothes. Clothes are items (51 homespun cuts, `homespun_<cut>`, `tools/port/clothes_items.py`) in ten slots
(`sim/clothing.h`: head, face, neck, shirt, coat, hands, waist, legs, feet, socks), painted in layers on the low-poly body
with their shapes (hood, hats, robe, skirts, coat tails, mantle) by `assets/garment_paint.h`; the layer rules (what hides
what) are `wornLayers`. The creator (`ui/creator_screen.cpp`) is the seven tabs, controller first, with 8 starting kits.
Older characters keep their painted outfit until opened in the creator, which turns it into clothes. Left for later:
crafting better clothes, the clothes' slots over the network (`net/`: guests see their creation clothes), dyes, warmth.

**After the owner's first try (2026-12-01, branch creator-fix):** a made character is never read from its pixels (no
hair, hats, beards or boots found in its skin): its rounded head and bare body stay plain and only the chosen parts are
added (`assets/look_parts.h`: 50 hair styles in four lengths, 16 beards, 11 ears, 8 muzzles and beaks, 6 tails, belts
with buckle and loops), each fitted to sit inside the suit's helmet. Orc, tiefling and dragon folk are gone (older
characters keep their features as parts); 13 peoples, the new ones modelled on the references' bird, plant, sea, fox,
ape, marsh and made folk. Bare feet in underwear; 60 clothing cuts.

## 3. The starting space suit, equipped in the ship

A suit on its stand aboard; use it to put it on (and take it off back onto the stand). Remodelled as the direction notes
say: a clear see-through visor with your face inside, a collar ring, chest lights, shaped shoulders, elbows and knees,
a pack on the back; its hands and arms whole. It shows over your clothes and armour.

**Built (2026-12-01, branch creator-suit):** `assets/suit_model.h`: a faceted helmet bowl with a clear glass visor (the
face inside, a reflection streak, a lamp and an aerial), a collar ring, a chest unit with azure, amber and red lights,
the life-support pack with two tanks and a hose, shoulder, elbow and knee plates, glove cuffs, a belt and boot cuffs,
painted from the hull plates' pictures in each Mk's colours, over the suit's cloth (repainted with seams and quilting);
the arms covered to the cuff and the hands gloved; the helmet item is the worn helmet. The suit stand aboard comes with
the scout's hull.

## 4. The starting solar system, laid out so progress makes sense

Every body is real (it's where the sky draws it, and you can go there): the sky-only planets go. The owner chose
(2026-12-01): the Sun, Home and its Moon, Rust, and the gas giant Thane with Brimstone as its moon; Vesper and Umber are
removed.

**The resources follow the references' own model, studied from the decompiles** (the owner: "no man sky and cubic odyssey
do the same resources on different planets, so it's all there; that's why I keep saying use the decompiles"): which
materials every world has, which only some kinds of world have (by climate and biome), which depend on the star's colour,
which lie deep underground, which plants and creatures give which, and how scarcer, more hostile worlds hold the rarer
ones. Sources: the open-space reference's raw-material, substance and biome tables (docs/research/OPEN_SPACE_NOTES.md 3.2,
3.3, 5.3, and its tables in the decompile for anything the notes don't settle) and the voxel space game's per-world and
per-biome ore distributions (its data/configs/voxeldistributions, worldbiomes and worlds). Our materials map onto those
roles under our own names. The table below is the shape it takes; the study fills in each world's list.

| Body | What it is | What it holds | Why you go |
|---|---|---|---|
| The Sun | the system's star | — | its light and colour |
| Home | the main world (the game's own) | everything the first repairs need; fuel deep underground | the start: power, the beam focus, the hull, the cargo bay |
| The Moon | Home's airless moon, close | mithril, moonsilver, frost fuel, the old observatory | the drive repair; better suits |
| Rust | a cold red-dust planet with thin air | heliotite (sunbrass), crude shale (refined fuel), copper, gold | the fuel tank and the nav core |
| Thane | a ringed gas giant (the huge one in the sky over Brimstone), a stormy deep-atmosphere world you fly into | its gases (from the study) | fuel and the jump coil's gases |
| Brimstone | Thane's hot volcanic moon, hostile, the giant filling its sky | cinderite, fire opal, gas pockets | the jump coil's heart |
| The waystation | in orbit of Home | trade, jobs, the shipyard, the med bay, ship parts | trading and parts, from the moment the ship flies |

The repairs reorder to follow it: home materials first (power, focus, hull, cargo: the ship can cruise in the system),
then the Moon (drive), Rust (tank, nav), Thane and Brimstone (the jump coil) — and the jump takes you to the next system. Each world is
harder than the last (air, cold or heat, hostile life), so the suit's upgrades come along the same path.

### What the study gave (built: tools/port/starting_system.py; checked: tools/test_starting_system.cpp)

The model, from the decompiles: the open-space reference's substance table (every world's basics, a star metal per star
colour, an element per biome kind, cave minerals, gases), its gas-per-biome table (hot, barren and lava worlds one gas;
frozen and radioactive another; lush and toxic a third; sea worlds a fourth) and its gas-giant biome and weather (floating
sky rocks over the surface, resource crystals of crystallised gas, gas vents and steamers, cloud grass, crashed ships;
hot, lightning and tornadoes always); the voxel space game's voxeldistributions, worldbiomes and worlds (each kind of world
two groups of ores, the rarer deeper; the harder worlds the rarer groups: a scorched world's precious metals and fuel with
its radioactives); the side-on space sandbox's ore distributions and celestial config (one signature metal per danger
tier, moons as fuel worlds, a core layer, gas giants with moons); the side-on dig-and-build game's ore pairs.

| Body | Ores and deep fuel | Plants | Creatures (drops) | Its suit |
|---|---|---|---|---|
| Home | the game's own; crude shale deep | the game's own | the game's own | (the patchwork suit is made here) |
| The Moon | iron, moonsilver, mithril deep, frost fuel deep and in crater ice, moon garnet in the near rock | frost blooms on crater ice and in caves (rime shards) | regolith hoppers (shell plates, meat), regolith mites, crystal wisps | patchwork + a heater |
| Rust | iron, copper, heliotite (the amber star's metal), gold deep, ferrospar deep, crude shale, frozen crude in the caps | rust reeds in the canyons (fibre), dust bulbs (food) | rust beetles (oxide, iron), dune skimmers (membrane), salt hoppers, rust crawlers, dust devils | voidwalker (the Moon's moonsilver) |
| Thane | skyrock islands over a cloud deck: iron, cloudgold in their cores, storm vents (storm gas), storm glass on the rock | cloud grass (down), drift bladders under the islands (gas sacs) | storm rays (hide), gasbag drifters (gas), spark wisps | pathfinder (Rust's sunbrass) |
| Brimstone | cinderite, fire opal, gas pockets, basalt coal, sulphur; ignium deepest (radioactive) | ember caps by the lava (spores), char roots in the ash (food) | sulphur crabs (sulphur, shell plates), magma slugs (ember oil), the slimes, cinder wisps, ember fuselings, the cinder golem | pathfinder; deepfarer from its fire opal |

Refining: every world's fuel into fuel cells at the refinery (crude 1, frost 2, gas 3, storm gas 3, ember oil 2, a bladder
sac 1), raw ignium into an ignium cell; frost and rime into coolant; heliotite and a moon garnet into a star lens.

The repairs: couplings, focus, hull, cargo (home: the ship cruises to the Moon and the waystation on its reserve bay of 12
cells); the drive (the Moon: moonsilver and coolant; Rust opens); the tank and the navigation core (Rust: ferrospar,
sunbrass, reed fibre; a star lens; 40 cells; Thane and Brimstone open, a short hop apart); the jump coil (Thane's
cloudgold and storm glass, Brimstone's ignium cells and fire opal, the Moon's star chart).

## 5. Ship parts, found or made over time

Ship technology as parts in the ship's own slots (the drive, fuel use, the cargo hold, scanners, shields, the jump range),
found in wrecks and crashed ships on planets, bought at the waystation, and made at the fabricator from blueprints you
find. Repairs mend the ship; parts improve it.

## 6. The waystation, like the open-space reference's stations

The waystation remade as a low-poly station in orbit of Home (docs/research/SHIPS_AND_STATIONS_NOTES.md's remake: a
faceted body with a lit mouth, a hangar with pads, side decks, a concourse with its services, the inside skinned). You
reach it by the ship's travel now; flying in through the mouth comes with free flight.

## 7. AI ships come and go

Other ships, low-poly from the same hull kit with their own shapes and colours, arrive in the system, fly in and out of
the waystation's hangar and set down on its pads, cross the sky over the worlds and pass in space — real ships on real
paths in the system model, seen from the bridge window, the station's decks and the ground.

## Order (agents in parallel where the work doesn't overlap)

- **Now:** the character creator with clothing layers and the starting suit's new look (one agent: they share the body and
  its rendering). Running already: the sky (the real system model, atmospheric skies), multiplayer for many places, the
  interior.
- **Next, once the sky and the interior are in:** the scout's hull and its suit stand; the starting solar system (bodies,
  resources, the repairs' order); the waystation's look.
- **Then:** ship parts in slots; AI ships coming and going (they need the hull kit and the system model).

Each step is shown with screenshots before the next.
