# Character creation, clothing layers and portable characters: the references, and DokuQuest's design

Research notes asked for on 2026-12-01 for stages 9 and 10 of `docs/PLAN_EXPANSION_ROADMAP.md`:

- **Stage 10, full character creation instead of skins:** a base body that always wears underwear, basic clothes chosen
  at creation, better clothes crafted in the game (from rough or rotten cloth upward), layered gear (clothes, then
  armour, then the space suit), and a detailed creator with many options like the references.
- **Stage 9, your character travels with you:** your own character (inventory, levels, your ship) comes with you into a
  friend's world.

These notes build on `docs/research/OPEN_SPACE_NOTES.md` **part 7** (how the open-space reference splits a save, and our
first sketch of the Traveller file) and **part 8** (its creator: 6 species, a 5-step body slider, three colour channels
per part, a 20-colour palette, 6 saved outfits). Those parts are not repeated here. Where this file goes further, it
says so.

Nothing was copied: no code, data, text or art. Every structure is described in our own words, with its counts. Every
name proposed for DokuQuest is our own working name, and the owner may change it.

**Reference games, by description only.** Letters A to E are the same as in OPEN_SPACE_NOTES. F to L are new to this
file. (SUIT_AIR_PACK_NOTES used its own letters, and they do not match these.)

| Letter | Called in these notes | What it gave these notes |
|---|---|---|
| A | the side-on space sandbox | seven peoples, palette-swap colours, armour and look slots, dyes made at a spinning wheel, and the ship that goes with you to a server |
| B | the planet-crafting game with a backpack | not studied for this topic |
| C | the voxel space game | painted outfits, a face made of four decals with expressions, functional suit slots |
| D | the side-on dig-and-build game | colour sliders, a very long hair list, look slots for armour and accessories, dye slots, a character file kept apart from worlds, personal banks that travel |
| E | the open-space reference | (OPEN_SPACE_NOTES parts 7 and 8) |
| **F** | **the block-world adventure with a detailed creator** | **the owner's main example:** about 740 parts in 20 slots, greyscale pictures recoloured through colour ramps, a body built from bones that each layer of clothing wraps, and hats that swap the hair underneath |
| G | the survival crafting game with cloth layers | 12 clothing slots under 3 armour slots, warmth in degrees, clothes that wear out, a fibre-to-twine-to-linen ladder, a tailoring trait |
| H | the cozy farming voxel game with three peoples | species with their own body types, palette images, hats that name the hair to show under them |
| I | the farm-life game with a sewing machine | cloth plus one "inspiration" item makes a garment, and any coloured item dyes it |
| J | the top-down survival game with portable characters | the world switch "allow outside characters", plus flags for cheats and creative play |
| K | the realistic voxel sandbox | a clothing table with nine stats (insulation, breathability...) and alpha masks under clothes |
| L | the primitive voxel survival game | gear that swaps limb meshes, and leaf-and-vine gear upgraded by recipes that use up the tier below |

### What was read

| Source in the study copies | Readable? | Used for |
|---|---|---|
| F: the creator's 27 part lists (JSON), its 13 colour-ramp families, the player body model (bones and boxes), about 300 cosmetic models (node names, layer stretch), the server's cosmetics module and skin record, armour items (which cosmetics each one hides), cloth and leather recipes, drop lists | **yes** | 1.1, 2, 3, 4 |
| F: about a dozen greyscale pictures and colour ramps, opened only to see how the colouring works (study copies saved outside the repo) | yes, looked at only | 1.1 |
| A: 11 species files, the creation window layout, the humanoid config (10 manners), the starting shirts and trousers, armour items, 12 dyes, the spinning-wheel recipes (two tiers), the player config, the engine's function list and connect packet | **yes** | 1.2, 2, 3, 4 |
| D: the creation screen, the hairstyle unlock helper, body variants, the Player class (equipment arrays, spawn memory, banks), the dye shader setup, the join checks | **yes** (C# source) | 1.3, 2, 4 |
| G: the player's skinnable parts, 6 character classes, the 15 dress slots, 16 clothing item families, warmth and wear code, 261 clothing recipes, fibre, twine, linen and cloth recipes, the armour protection table, the character selection dialog | **yes** | 1.4, 2, 3, 4 |
| H: species and body types, 241 accessories, palette groups | **yes** | 1.5, 2 |
| I: shirts (303), trousers (18), hats (122), hair data, 322 tailoring recipes, the creation menu, the tailoring menu | **yes** | 1.6, 3 |
| C: face, skin and accessory configs, gear configs | **yes** (configs). The creator UI text is in a packed string table that could not be read | 1.7 |
| J: the look record, equipment sets, the character packets, world settings | **yes** (Java) | 1.8, 4 |
| K: the type map (fields only; no method bodies) for the profile editor, the skin and clothes structs, the clothing table columns | partly | 1.8, 2 |
| L: gear meshes per limb and the gear recipe list | **yes** | 1.8, 3 |

---------------------------------------------------------------------------------------------------------------------

## Contents

0. DokuQuest today: what there is, and what falls short
1. The creators in the references
2. Clothing and gear layers: slots, what covers what, how layers are drawn, dyes
3. Crafting clothes: materials, stations, recipe shapes, stats
4. Portable characters: what travels, and what protects the host
5. The design for DokuQuest (the creator, the part kit, the Wardrobe, the clothing ladder, the Traveller file, the code)
6. The 20 steps to build it, in priority order

---------------------------------------------------------------------------------------------------------------------

# 0. DokuQuest today

## 0.1 The creator's data (`assets/char_creator.h`: `CharLook`, `BodyShape`)

The creator is a port of the original game's `creator.js`, grown into a voxel and low-poly creator. Its options:

| Group | Options (count) | Stored as |
|---|---|---|
| People | 9 in the creator (human, elf, dwarf, halfling, gnome, orc, goliath, tiefling, dragonborn). gear3d knows 15 | `species` |
| Body | sex (2), arms (slim or broad), and the sliders height 0.8–1.2, build 0.8–1.25, head 0.85–1.25 and legs 0.8–1.2, plus head shape (4) | `sex`, `body`, `shape` |
| Skin | 8 tones | hex string |
| Features | 6 combinations of tusks, snout, scales, tail and big nose | five bools |
| Face | eyes (5) plus colour (10) and an optional second eye colour, brows (4), mouth (4), markings (6), ears (3), horns (5) plus colour (6) | strings |
| Hair | 20 styles, 16 colours, beard (8) with its own colour | strings |
| Clothes | **25 whole outfits** (each one fixed cut, recoloured with 4 colours: main, trim, legs, boots from an 18-colour list), shoes (6), belt (8), gloves (6), neck (6), eyewear (5), hat (12), hood, cloak, and a cosmetic cape (13) | strings, plus `cols[4]` |
| Model | 3D character or classic skin. "Your own skin" puts the picked accessories over a skin you imported | bools |

**About 210 choices in all.** They are saved in `userDir()/characters/<name>.json` as the look, the body, and the
painted 64×64 skin (base64 PNG). The player wears one with `Settings::skin = "creator:<name>"`.

## 0.2 How a character is drawn

1. `ccPaintSkin` (`char_paint.cpp`) **paints everything into one 64×64 skin**: face, hair, the outfit, shoes, belt and
   gloves are all flat pixels on the body. The 3D look (hair volume, beard, ears, horns, hat, robe, cloak...) is written
   as 15 coded pixels into a spare corner of the skin at (56,16) by `gearWrite`. So the skin alone can rebuild the
   character on another computer.
2. `buildLowPolyBody` (`char_lowpoly.cpp`) cuts the skin's ten boxes into sculpted planes (neck and shoulders, a chest
   ridge, a waist, a hem, tapered sleeves, hands with fingers, booted feet). It paints them texel for texel and adds an
   outer layer 0.5 px proud of the body. It **guesses** the hair, hat and beard from the head's pixels, and it finds the
   hand and boot rows from colour changes in the skin. The budget is 4,200 triangles (9,000 at most).
3. `gear3d` adds solid shapes for the look: hair, beards, ears, horns, hats, skirts on robes, sleeves, tabards,
   collars and cloaks.
4. Worn armour comes from `lowPolyArmour`: shells round the body's parts, painted from an armour picture at 2 texels per
   skin pixel, with a budget of 1,600 triangles per slot. The space suit (`suit_armour.cpp`) goes over the armour.

**What this means for layers:** clothes today are only paint, and a whole outfit is a single choice. Nothing can be
taken off, crafted, dyed piece by piece, or worn under armour so that it shows at the edges. The face is 8×8 pixels.

## 0.3 Gear slots today (`sim/player.h`)

| Slot | Count | Notes |
|---|---|---|
| Armour | 4 | head, chest, legs, feet. Dye and trim tags |
| Suit | 3 | helmet, suit, boots. A second layer over the armour (`sim/suit.h`) |
| Cape | 1 | a cape, wings, or a jet or thruster pack |
| Back | 1 | a backpack (adds bag slots) |
| Quiver, charm, hook, shield, off hand | 1 each | |
| Ender storage | 27 | personal storage, but it sits in the world's save |
| Hidden gear | 7 flags | `data["hideGear"]`: helmet, chest, legs, boots, backpack, cape, quiver (hidden gear still protects) |

## 0.4 Saves and the network today

- The world keeps every character: `<world>/players/<name>.json` holds `Player::save()` (inventory, armour, suit, XP,
  level, the six RPG stats, heart crystals, stats, spawn, grave...).
- A guest who joins sends only their **name and skin** (`skinData`: PNG, slim flag, body shape, cape; under 400 kB).
  The host builds their body from its own `players/<name>.json`, or makes a new one at spawn. The guest keeps a copy in
  `cache/mp/<host>/players/`. **Nothing personal leaves the host's world.**
- **The ship belongs to the world:** `realm4/` plus `info.data["ship"]`. There is one ship per world, shared.

## 0.5 Cloth already in the game

`rotten_cloth` (zombies) → `string` (2), and 4 string → `cloth`. `jute_fibre` → `burlap` (4) and `rope`. `wool` → a
spindle (a clay whorl on a stick) → 4 `yarn` → `wool_cloth` (4 yarn). The `flaxen_fern` plant. `straw`. `pelt`
("works as leather"), and the hide chain in immersive worlds: raw hide, then soaked in a barrel, scraped with a knife,
tanned in a barrel, giving prepared hide → 2 `leather`. 16 dyes. A `loom` that recolours blocks in bulk. A leather
armour set. `unfinished_boots` padded with leather, wool cloth or burlap. No body-warmth system on the home world.
Suits have a warm range (`SuitStats::warmLo/warmHi`) for other worlds.

## 0.6 What falls short (this list is the work)

1. The outfit is a single choice, not pieces. Clothes cannot be items, taken off, crafted, dyed, mended or layered.
2. Paint and the 3D look are squeezed into a 64×64 skin. The face is tiny, and hair is guessed from pixels.
3. There are 2 body frames and 4 sliders. The references with sliders have more, and F has many more parts.
4. There is no underwear base: taking off "clothes" has no meaning.
5. Colours are fixed hex values from short lists. There are no shade ramps, no material families and no channel
   masks.
6. Armour and suit hide or show as whole slots. Nothing says what each one hides of the layers under it.
7. Your character, inventory, levels and ship belong to whichever world you are in, and nothing travels.

---------------------------------------------------------------------------------------------------------------------

# 1. The creators in the references

## 1.1 F, the block-world adventure with a detailed creator (the main example)

**No sliders at all. The detail comes from parts.** The creator offers 20 slots. Every choice is one part from a list,
plus a colour from that part's colour family, plus sometimes a variant.

| Slot | Parts | Notes |
|---|---|---|
| Body | 3 | an ordinary body, a muscular one, and a small fantasy-creature body. **All three are the same model with a different painted greyscale picture** (the muscles are painted on, not modelled). Coloured by the skin ramps |
| Underwear | 5 | cuts on a single model: a one-piece, a band top, boxers, a bra, a sports top. 15 pastel cotton colours. **Always worn** |
| Face | 24 | pictures painted on the head: neutral, freckles, sunken, tired, stubble, scar, aged (2), several make-up looks, lashes in 5 kinds, a creature face. Skin-coloured |
| Eyes | 13 | 4 eye models × pictures (round, large, shiny, plain, square, almond, reptile, cat, demonic, goat-like, glassy...). 16 offered eye colours (18 ramps) |
| Eyebrows | 18 | 3 small models × pictures. Hair-coloured, with their own colour |
| Mouth | 16 | one flat piece at the mouth point, with 16 pictures (thin, full lips, tiny, smiles, smirk, fangs, tusks, lip colour) |
| Ears | 8 | round, 4 pointed kinds, large, and 2 creature kinds. Skin-coloured |
| Haircut | **126** | 75 short, 26 medium, 25 long. 13 have variants (31 variants in all), for 138 hair models. 22 offered hair colours (34 ramps) |
| Facial hair | 31 | 14 models (full, goatees, moustaches, braids, a chin curtain...) |
| Under-top | 55 | 11 models (t-shirt, long sleeve, sleeveless, cropped...). 43 variants (prints, stripes, tucked or untucked) |
| Over-top | **119** | 67 models (jackets, hoodies, coats, dresses, robes, vests, ponchos...). 31 variants (zipped, buttoned) |
| Trousers | 67 | 36 models (straight, shorts, skirts, dungarees, leggings). 18 variants |
| Over-trousers | 18 | 5 models (socks, leg wraps, garters) |
| Shoes | 58 | 40 models |
| Gloves | 33 | 31 models |
| Head piece | 90 | each is marked **simple** (sits on the hair: bands, clips; 30), **half-covering** (caps and hats; 43) or **fully covering** (hoods and helmets; 14) |
| Face piece | 25 | glasses, masks, goggles, patches. 3 of them hide the eyebrows |
| Ear piece | 11 | 33 variants (both ears, left, right) |
| Cape | 22 | 40 variants (with or without a neck piece) |
| Skin feature | 0 | an empty slot kept for later |

**About 740 parts.** 132 of them are locked behind editions, events or purchases. Emotes come in three lists: 20 body
emotes, 13 face emotes and 18 in-game emotes.

**How a look is stored.** It is one short record of 20 strings: body, underwear, face, ears, mouth, eyes, facial hair,
haircut, eyebrows, trousers, over-trousers, under-top, over-top, shoes, head piece, face piece, ear piece, skin
feature, gloves, cape. Each string reads **"part . colour . variant"**. The skin tone rides on the body's string. The
face, ears and mouth take no colour of their own: they use the skin's. The hair colour rides on the haircut, and the
eyebrows and beard carry their own. Two body types (masculine and feminine) exist as a value, but they change nothing
in the model.

**How it is coloured: a greyscale picture plus a colour ramp.** Every part is painted in grey, with its folds, shading,
seams and hems. A colour is a **256-step ramp**: grey 0 maps to its darkest shade and grey 255 to its lightest. The
ramps shift hue along the way: the brown hair ramp runs from near-black red to golden tan, and the blue cotton ramp runs
from navy to ice blue. Pixels that are not grey (a badge, a navy waistband on the body) keep their own colour. Some
ramps are **two-tone**: in the "ornamented metal" family, the bottom of the ramp is a gem colour and the top is the
metal, so a single picture gets gold with red stones. There are 13 colour families:

| Family | Ramps | Used by |
|---|---|---|
| skin | 48 (about 25 natural, pale to deep brown, and about 23 fantasy: greens, blues, purples, pinks, a yellow, ash) | body, face, ears, mouth |
| hair | 34 | hair, brows, beards, a few furry clothes |
| eyes | 18 | eyes |
| coloured cotton / pastel cotton / fantasy cotton / dark fantasy cotton | 15 / 15 / 13 / 12 | most clothes |
| denim | 11 | jeans |
| faded leather | 17 | boots, belts, jackets |
| flashy synthetic | 15 | sporty clothes and socks |
| shiny fabric | 14 | satin |
| ornamented metal | 6 (two-tone) | jewellery, crowns |
| rotten fabric | 4 | ragged clothes |

About 1 in 6 parts (77 of the clothing parts) uses **fixed painted pictures** instead (1 to 4 colourways each).

**How the model is put together.** The body is one model of **17 boxes on bones**: pelvis, belly, chest, neck, head,
and for each side an upper arm, forearm, hand, thigh, calf and foot. It has named **attachment points**: 2 eyes, 2
brows, 4 eyelids, the mouth, 2 ears, the back, and both hands. The proportions are chunky: the head box (30×28×28) is
wider than the chest (28×22×20), and the hands (10×12×14) and feet (14×8×20) are big. **Every clothing model is a set
of nodes named after the body's bones**, so it moves with them, and each of its boxes is the body's own box **stretched
a little bigger**. Each layer stretches a little more than the one under it:

| Layer | Stretch over the body box |
|---|---|
| underwear | 0.99–1.01 (on the skin) |
| under-top | 1.01–1.04 |
| trousers | 1.02–1.05 |
| over-trousers (socks) | 1.03–1.04 |
| over-top | 1.05–1.08 |
| shoes | 1.05–1.07 |
| gloves | 1.05–1.10 |
| head pieces | 1.06–1.10 |

Hair, beards, face pieces and capes are extra boxes on the head, chest or ear points. Some models add bones of their
own, such as cape cloth that swings and hair buns.

**Hats and hair.** Every haircut is marked short, medium or long. 95 of the 126 haircuts can be swapped for a **plain
"under-hat" cut of the same length**. Under a **half-covering** hat, the haircut gives way to that plain cut in the same
colour, so nothing pokes through the brim. A **fully covering** hood or helmet keeps the haircut but hides the ears and
ear pieces. A few hats hide the hair, beard or face piece outright. A priority number settles which of two parts
draws on top.

**Random look.** Every slot gets a part with a random colour. A beard comes 50% of the time. A head piece, face piece
and ear piece each come 10% of the time.

**Validation.** The look is checked part by part against the server's own lists when a player logs in. An unknown
part, colour or variant refuses the login with an "invalid skin" message.

## 1.2 A, the side-on space sandbox

The creation window has: **people (7 playable)**, body type (2), a name, a **difficulty** (casual, survival, hardcore),
skin colour, hair style, **two people-specific options** ("alt" and "head"), shirt, shirt colour, trousers, trousers
colour, and a **manner** (10 idle stances, each with its own head offset). It also has randomise, a random name, and a
clothing toggle that shows the bare body.

| Per people | Range across the 7 |
|---|---|
| Skin colours | 10–18 |
| "Alt" colours (marks or under-colour) | 1–24 |
| Hair styles per body type | 20–64 |
| Hair colours | 1–31 |
| The people's head option | facial hair (10–20), a beak (10), brand marks (20), or hair colour |
| Starting shirts | 4–8, each in **12 colours** |
| Starting trousers | 4–7, each in 12 colours |

The flags in a people's file decide which option drives which colour: the alt option as the under-colour, the head
option as the hair colour or facial hair, the body colour as the mask's second colour, and so on. **All colours are
palette swaps:** a picture is painted in 3 or 4 fixed key colours (light to dark), and a colour choice maps each key to
a new tone. The chosen shirt and trousers are **real items**: they go in the starting kit and can be dyed or swapped
later.

## 1.3 D, the side-on dig-and-build game

There are 10 categories: character info (name, **4 difficulties** including a creative-style mode), clothing style
(**10 cuts**, 5 per body type), hair style, and **7 free colour pickers** for hair, eyes, skin, shirt, undershirt,
trousers and shoes. Each picker has hue, saturation and lightness sliders, copy and paste of a hex code, and a random
button for that one colour. There is a whole-look random button, and **copy and paste of the whole look as text** (a
template).

- **Hair:** 213 styles at creation. 15 more are offered later by a hairdresser character, after certain late bosses
  are beaten.
- The 10 clothing styles are whole body pictures: a plain starter, a casual tee, a street look, a long coat and a
  dress, each for 2 body types.
  Their parts take the free shirt, undershirt, trousers and shoe colours.

## 1.4 G, the survival crafting game with cloth layers

The creation dialog has **two tabs: "skin and voice" and "class"**.

| Skin part | Count | Kind |
|---|---|---|
| Base skin | 20 | picture |
| Eye colour | 24 | picture |
| Underwear | 3 (in a drop-down) | picture painted onto the skin |
| Voice type | 8 instruments | sound |
| Voice pitch | 4 | sound |
| Hair base | 29 | model |
| Hair extra (buns, tails, braids) | 44 | model, worn **with** a base, so the combinations multiply |
| Facial expression | 19 | model (resting face) |
| Moustache | 11 | model |
| Beard | 24 | model |
| Hair colour | 28 | picture applied to every hair piece |

There are **6 classes**. Each gives a **starting outfit of 5 to 9 real clothing items** (shirt, coat, trousers, boots,
gloves, and sometimes a mask, cape, sash, pendant or apron) plus traits. The tailor class's trait unlocks a third of the
clothing recipes. There are buttons to randomise and to bring back **the last selection** (saved on the player's own
computer).

## 1.5 H, the cozy farming voxel game with three peoples

- **3 playable peoples** (human, an elf-like people, a cat-like people with its own body type), each with 2 body types,
  so 4 body types in all, with 18 bones.
- 8 skin colours, plus 8 pastel ones for the elf-like people. 79 hair styles in 12 colours. 23 eye styles in 11
  colours.
- Clothes: 74 shirts, 16 trousers, 8 shoes, 24 hats and 21 accessories. **The creator offers only the starter set: 8
  shirts, 8 trousers and 4 shoes.** The rest are bought from a catalogue in the game.
- Colour is a **palette image**, a small strip of tones swapped in. There are 11 dye colours and 5 denim shades.
- **Hats name the hair to show under them:** a default hat-hair, one per hair type (bald...), and other ones for the
  cat-like people (whose ears change it).

## 1.6 I, the farm-life game with a sewing machine

The creator has: name, farm name, a favourite thing, a pet, body type, **24 skin tones**, about 75 hair styles, a hair
colour picker, an eye colour picker, **112 shirts** (of 303), 4 trousers and a trouser colour picker, and **30
accessories** (beards, glasses). In the game, a **hairdresser** changes hair, and a **wardrobe** in the house changes
clothes.

## 1.7 C, the voxel space game

- 2 bodies. **The face is 4 decal pictures** (brows, eyes, nose, mouth) with **expression swaps**: idle, angry, pain,
  dead.
- 41 hair models (21 + 20) and about 21 head pieces (glasses, caps, a lantern), all tied to the head joint.
- **Outfits are painted pictures** of the body and legs: about 20, including paid ones that also swap the **helmet
  model for each of the 7 suit levels**.
- What you wear is **functional**: suit, backpack, jetpack, battery, scanner, three drones, and mods. The suit gives
  the shield, light, energy, armour and sprint bonuses.

## 1.8 J, K and L in brief

- **J (top-down):** the look is hair, a facial feature, hair colour, skin, eye colour, eye shape, and free shirt and
  shoe colours. Equipment comes in **sets** you can switch: 3 armour, 3 look (cosmetic) and 4 trinket slots each.
- **K (realistic voxel):** gender, a skin picture, hairstyle, beard, **face and body tattoos**, and free colour pickers
  for skin, eyes and hair. Clothes have **5 slots**, each piece stored as id, variant, colour and flags. A piece can
  hide the underwear, hair or beard, and it carries an **alpha mask** that hides the body under it so nothing pokes
  through.
- **L (primitive voxel):** the body is a mesh per limb: head, torso, hips, upper and lower arms, legs, hands, feet and
  shoulders. **Gear replaces those meshes.** There are 9 hair meshes.

## 1.9 Side by side

| | F | A | D | G | H | I | DokuQuest now |
|---|---|---|---|---|---|---|---|
| Peoples | 1 (+1 creature body) | 7 | 1 | 1 | 3 | 1 | 9 |
| Body sliders | **0** | 0 | 0 | 0 | 0 | 0 | 4 + head shape |
| Skin tones | 48 ramps | 10–18 | free | 20 | 8+8 | 24 | 8 |
| Face parts | face 24, eyes 13, brows 18, mouth 16, ears 8 | 1–2 options per people | eye colour | expression 19 | eyes 23 | — | eyes 5, brows 4, mouth 4, marks 6, ears 3 |
| Hair styles | **126** | 20–64 | **213** | 29 × 44 | 79 | ~75 | 20 |
| Hair colours | 34 | 1–31 | free | 28 | 12 | free | 16 |
| Facial hair | 31 | (per people) | — | 11 + 24 | — | (in 30 accessories) | 8 |
| Clothes at creation | ~500 parts in 10 slots | 4–8 shirts, 4–7 trousers | 10 cuts | 6 class outfits | 8 + 8 + 4 | 112 + 4 | 25 outfits + 5 accessory rows |
| Colour method | grey + ramp | palette swap (4 keys) | free HSL | pictures | palette images | free / fixed | fixed hex |
| Saved looks | 1 | 1 | template text | last selection | — | — | named files |

**The lesson:** the references get their depth either from **many parts** (F, D) or from **peoples** (A, H). None of
them relies on sliders. DokuQuest already has sliders and peoples, so what it lacks is **parts, layers and colour
families**.

---------------------------------------------------------------------------------------------------------------------

# 2. Clothing and gear layers

## 2.1 Slot lists

| | Look and clothing slots | Armour slots | Other worn slots |
|---|---|---|---|
| F | underwear, under-top, over-top, trousers, over-trousers, shoes, gloves, head, face, ear, cape (from the creator, account-wide) | head, chest, hands, legs (4) | backpack, quiver |
| A | 4 **look slots** that show over the armour: head, chest, legs, back | head, chest, legs, back (4) | — |
| D | 3 **look armour** + 7 **look accessories** (social slots) | head, body, legs (3) + 7 accessories | 10 **dye slots** (one per armour or accessory column), 5 misc (pet, light pet, cart, mount, hook) + 5 misc dyes, **3 loadouts** to switch, a hide toggle per accessory |
| G | **12**: head, face, neck, shoulder (cloaks, ponchos, aprons), upper body, upper body over, arm, hand, waist, lower body, foot, emblem | head, body, legs (3) | backpacks and bags (4 bag slots) |
| H | shirt, trousers, shoes, hat, accessory, hair, eyes | — | — |
| I | hat, shirt, trousers, boots | — | 2 rings |
| C | (painted outfit) | suit | backpack, jetpack, battery, scanner, 3 drones, mods |
| J | 3 look slots per set | 3 per set | 4 trinkets per set, several sets |
| K | 5 clothing slots (outfit, top, trousers, shoes, headgear, plus armour and accessories as kinds) | (armour is a clothing kind) | — |
| DokuQuest | (painted outfit) | 4 | suit 3, cape, back, quiver, charm, hook, shield |

## 2.2 What covers what

| | Rule |
|---|---|
| F | Each armour piece **lists the look slots it hides**. Head armour (28 pieces) hides the haircut, ears, ear piece and head piece. Chest armour (28) hides the **over-top only**, so the under-top's sleeves and collar still show. Leg armour hides the trousers, over-trousers and shoes (19 pieces) or only the shoes (7). Hand armour hides the gloves. Effects (a status, a mount) can hide cosmetics the same way |
| A | A look slot **replaces** the armour's look in that slot. Armour always protects |
| D | Look armour replaces the armour's look. Look accessories show, functional accessories can be hidden. Dye slots tint each column |
| G | Clothes and armour are separate: armour sits over clothes. Each hat lists the **named hair groups it hides** (high or low ponytails, sides, fringe, the "uncovered" cap) and the ones it keeps (the "covered" cap, a tight hood), so a hair model has covered and uncovered versions of its parts |
| H | A hat picks the hat-hair to draw for each hair type and people |
| K | Flags on a piece: hide underwear, hide hair, hide beard. An **alpha mask** cuts the body away under the piece |

## 2.3 How layers are drawn

- **Shells that stretch a little more per layer (F):** each piece is the body's own box scaled 1–10% bigger and tied
  to the same bone, as in the table in 1.1.
- **Paint on the body (G's underwear, C's outfits, D, and DokuQuest today):** the layer is a picture drawn into the
  skin's own picture.
- **Mesh swaps (L, and C's helmets):** the piece replaces the limb's mesh.
- **Masks (K):** the body under a piece is cut away so it cannot poke through.
- **Hair under hats:** F uses an under-hat cut of the same length, G hides named hair groups, H uses a hat-hair per
  type.

## 2.4 Colour channels and dyes

| | Channels per piece | Dyes |
|---|---|---|
| F | 1 ramp per piece (some ramps two-tone), chosen in the creator only | none in the game: armour has fixed looks |
| A | 1 palette swap per piece (3–4 key tones), 12 colour options | **11 dyes + a dye remover**, used on any armour or clothes. Made at the spinning wheel: 5 primaries from 5 petals, coal or bone + a bottle; the upgraded wheel mixes 2 primaries into 2 secondaries |
| D | 1 tint shader per slot | **84 armour dyes**: 12 hues × 4 forms (plain, with black, bright, with silver trim) = 48, plus about 36 special ones (gradients, flames, reflective...). **12 hair dyes** that change with life, mana, speed or time of day |
| G | cloth colours are separate items (coloured cloth) | cloth is dyed in a barrel, so colour comes from the material |
| H | 1 palette per piece | 11 dye colours |
| I | 1 colour | **any coloured item dyes a garment** at the dye pots or the sewing machine. 55 of the 303 shirts and 11 of the 18 trousers can be dyed |
| DokuQuest | armour: 1 dye + 1 trim tag | 16 dyes. The loom recolours blocks |

---------------------------------------------------------------------------------------------------------------------

# 3. Crafting clothes

## 3.1 Materials ladders

| | Ladder (low to high) |
|---|---|
| F | **plant fibre** (5 from salvaging wood) for the first wood and copper gear. **Fabric scraps** dropped by humanoid enemies, sheep and pots, in 8 kinds (wool, linen, cotton, silk, and 4 rare magic cloths), woven at a **loom bench** into **bolts** (wool: 1 scrap makes 4 bolts at the furniture bench). **Hides** in 8 grades (soft, light, medium, heavy, dark, scaled, storm, prism) tanned at a **tanning station** in 20–60 s (heavier hides take longer) into leather. Cloth armour sets by level: **wool 10** (with copper bars), **linen 15** (iron), **cotton 25**, **silk 35** (adds mana), and a fire cloth at 45 (75% fire resistance). Leather sets: soft 10, light 15, medium 25, heavy 35. Every recipe also asks for 1–2 logs |
| A | **plant fibre** (4 → fabric, 2 → string), **cotton** (3 → cotton wool), then at the upgraded wheel: cotton wool (3 → canvas), **silk fibre** (4 → silk), **synthetic material** (5 coal + 5 poison liquid). Clothes: a chest piece is **20 fabric + 2 cotton wool**, a leg piece **10 fabric + 1 cotton wool**, and a few need leather or string. 61 + 2 clothes recipes, all for looks only |
| G | the **flax** plant → fibres → **4 fibres = twine** → **4 twine = linen** (a block) → linen + a stick = **plain cloth** → dyed in a barrel (12 colours). With a **sewing kit**, the tailoring trait turns linen into patterned linens. **Raw hides** and **pelts** (fur on) for early clothes, **leather** (barrel-tanned) later, **dried grass** and reed roots for hats and sandals, **rope**, gold nuggets for trims, bandages |
| I | **wool → cloth** (at a loom) is the single cloth. A garment is **cloth + one "inspiration" item**, and the item decides the garment: 322 recipes give 273 shirts, 33 hats and 14 trousers |
| L | **leaves + vines** (a leaf vest: 3 leaves + 2 vines) → **leaf vest + animal hide = hide vest** (the upgrade recipe uses up the lower tier) → wool shirt and breeches → linen tunic and arm wraps → leather pads → bronze. 23 gear recipes, with bamboo, coconut and pumpkin pieces for the earliest armour |

## 3.2 Stations

| | Stations |
|---|---|
| F | a loom bench (bolts), a tanning station (leather, timed), a furniture bench's textile page (wool blocks, dyeing with petals), an armour bench (armour by slot page) |
| A | a **spinning wheel** in 2 tiers: fibre, string, cotton wool and dyes, then canvas, silk, synthetics, dye mixing and all clothes |
| G | the 3×3 grid in hand (no clothing station); a barrel for dyeing and tanning; the sewing kit as a tool that comes back after each use |
| I | a loom, a **sewing machine** (two inputs: cloth on the left, inspiration on the right) and dye pots |

## 3.3 Recipe shapes

- **G** (261 clothing recipes): the grid shapes are mostly **3×2 (106)** and **3×3 (58)**, then 1×2 (44), 2×2 (20),
  3×1 (16) and a few others. The ingredients that come up most: pelts (92 recipes), sewing kit (84), flax twine (50),
  blue cloth (41), red (38), rope (27), plain cloth (24), white (22), raw hide (20), brown (19), leather (15). **83 of
  the 261 need the tailoring trait.**
- **A:** **one fixed bill per body slot** (chest 20 + 2, legs 10 + 1), the same for every look, so the choice is the
  look and not the cost.
- **F:** one bill per armour slot that grows with the piece (head 3 bolts, hands 2, legs 4, chest 6, plus logs and
  bars).
- **I:** **two inputs** (cloth + one item), and the item decides what comes out.
- **L:** the old piece goes into the recipe for the new one.

## 3.4 Stats

| | Stats on clothes |
|---|---|
| F | none on looks. Cloth armour gives health and some resistance, and silk adds mana |
| A | none (looks only). Armour gives protection, energy, health and power. **Back items include environment packs** (breath, cold, radiation) |
| G | **warmth in °C**: head up to 2, upper body up to 3.5, over-coat up to 4, lower body up to 4, hands up to 1.5, face 1, fur hats 2.5. **Condition**: warmth = the smaller of (the maximum) and (condition × 2 × the maximum), so a garment keeps full warmth down to half condition. Condition falls **1/1296 per in-game hour while you move** (54 in-game days of walking to wear out), and it is mended with a sewing kit. Armour gives no warmth. Armour has protection tiers: an improvised wooden piece 55% relative protection (tier 0), a leather jerkin 40% / 0.25 flat (tier 1), sewn leather 60% / 0.6 (tier 1), a **sewn linen gambeson 70% / 0.7 (tier 2)**, tailored linen 75% (tier 2), copper lamellar 75% / 0.5 (tier 1) |
| K | **nine columns** in the clothing table: protection, insulation (warmth), absorbency (wet), breathability, heat protection, radiation protection, camouflage, cooling, stamina. Armour is capped at 400 |
| C | suits: shield capacity, light distance and angle, energy, armour, sprint |

---------------------------------------------------------------------------------------------------------------------

# 4. Portable characters

(E's save split and its masks are in OPEN_SPACE_NOTES 7.1. The rest are below.)

| | Where the character lives | What travels into another's world | Protections |
|---|---|---|---|
| **A** | a player file on the player's computer, plus **their own ship world** | **everything personal**: inventory, look, quests, codex, blueprints, and **the ship itself**: on connect, the client sends its ship world **in chunks** with the ship's upgrades (as read from the connect message's fields); the server hosts it as that player's ship world and sends changes back as it goes | the server compares the **asset digest** and refuses mismatched clients unless allowed. Admin lists and bans. Otherwise the client is trusted |
| **D** | a character file apart from all worlds | everything: inventory, equipment, **4 personal storage banks** (40 slots each), and **bed spawn points remembered for up to 200 worlds** (by name and id) | name length and empty name. **A creative-style character joins only creative-style worlds, and the reverse.** Otherwise trusted |
| **F** | the **look lives on the account** and is sent with the signed login. Game state lives in the server's universe (`players/<id>` on the server) | **looks only** | **every part is checked** against the server's lists, and an unknown one refuses the login |
| **G** | inside each world's save | **nothing.** The look and class are picked at first join in each world. The client keeps "the last selection" to fill in again | changing the look or class later needs an admin's **one-time permission** (creative players can always) |
| **J** | a character file apart from worlds | **look, inventory, stats, story objectives, time played**, when the world allows it | **a world switch, "allow outside characters"** (on by default). If it is off, the server keeps the character, and a player can **download** their server-kept character. **A character that ever used cheats is marked**, and a world without cheats refuses it, unless the joiner is the owner, in which case joining turns the world's cheats on. **A creative character cannot join a survival world** (again, the owner's join flips the world). Names must be valid and unique |
| **K** | each server's database | the look (from the client's profile) | — |

**The lessons for DokuQuest:**
1. **Keep the character apart from worlds** (A, D, J), but **let each world decide** what it accepts (J's switch, E's
   masks).
2. **Mark characters that used creative or cheats**, and let a survival world refuse them (D, J). This is light
   anti-cheat, and it is enough for friends.
3. **The ship can travel as data** (A): the host simulates it while you are there and hands the changes back.
4. **Remember per-world things in the character** (D: spawn per world), so arriving again puts you back at your bed.
5. **Validate parts and items against the host's lists** (F), but be lenient: keep what is unknown instead of refusing
   the player.
6. **Offer the old way too** (J's switch, off): a world that keeps its own characters, like DokuQuest today.

---------------------------------------------------------------------------------------------------------------------

# 5. The design for DokuQuest

## 5.1 Principles

1. **Parts and layers, not one painted skin.** A character is a **Look** (body, face, hair, extras) plus **worn
   items** in layers. The 64×64 skin becomes an **export**, used for the voxel look, the classic path and old clients,
   instead of the source.
2. **Procedural art.** Every part and garment is a builder in code (like `char_paint`, `gear3d` and
   `creature_lowpoly_kit`), painted from our own shade ramps. No shipped pictures are needed, and packs can still
   override.
3. **Controller first.** Every screen works with the D-pad and face buttons. The mouse is a convenience.
4. **Layers as F does it, depth as A and H do it:** many parts, each with **three colour channels**, and peoples that
   add their own extras.
5. **Crafted clothes are real items**, with warmth, wear and dye channels, as in G and K. The creation clothes are the
   same items in a plain material.
6. **The character travels** (stage 9). The world chooses what it accepts. Lenient validation, light anti-cheat.

## 5.2 The Look (our data model, version 2)

One small JSON record (about 1–2 kB). It replaces `CharLook` for made characters, and `CharLook` converts into it.

```
look: {
  v: 2, people: "human", frame: "narrow" | "broad",
  body: { height, build, shoulders, chest, waist, hips, belly, arms, legsLen, legsThick, head },   // 5-step sliders, 1 = middle
  skin: { tone: "<ramp id>", marks: [ { kind, side, col } ] },
  face: { shape, jaw, eyes, eyeL, eyeR, brows, browCol, nose, mouth, lip, ears, cheeks, age },
  hair: { style, variant, col, tips, length },              // length is set by the style: short | medium | long
  facialHair: { style, col },
  extras: { horns, hornCol, tusks, snout, tail, pattern, patternCol },
  underwear: { cut, col },
  manner: { stance, voice, pitch },
  outfits: [ { name, worn: { <slot>: <item ref> } } ]        // 6 named outfits (OPEN_SPACE 8.2)
}
```

The IDs are ours, in the form `"part.variant"` with colours by ramp id. The look's colours are channels: skin, hair,
hair tips, brows, eyes ×2, horns, pattern, lips, underwear. **Garment colours live on the garment items**, not in the
look.

## 5.3 The creator: screens and options (controller first)

Tabs (LB and RB), rows (D-pad up and down), choices (D-pad left and right), **A** opens a grid (thumbnails or swatches),
**B** closes the grid or goes back, **X** randomises the row, **Y** randomises the tab (hold Y for everything), **LT/RT**
turn the model, the **right stick** orbits and zooms, **L3** shows the body without clothes (in underwear), **R3**
resets the camera, **Select** undoes (hold to redo), and **Start** goes to the last tab. Keyboard and mouse mirror
every one of these. **The camera follows the tab** (E's camera per group): the full body for People, Body, Clothes and
Manner; the head and shoulders for Face, Hair and Extras.

| Tab | Rows (choices at first release) |
|---|---|
| **1 Start** | 12 starting looks per people (a grid), random, load a saved character, name |
| **2 People and Body** | people (9 now, 15 when the gear3d peoples are finished), frame (2), **sliders in 5 steps**: height, build, shoulders, chest, waist, hips, belly, arm thickness, leg length, leg thickness, head size (11 sliders), skin tone (**24 natural tones + 8 to 12 per people**: greens for orcs, reds and purples for the horned folk, scale colours for the dragon folk, pale silvers for the elf folk) |
| **3 Face** | head shape (6), jaw (4), eyes (12 shapes), eye colour L and R (20, with "match" on), brows (12) and brow colour (follows hair by default), nose (8), mouth (10), lip tone (6), ears (8), cheeks (3), age lines (3), marks (14: freckles, scars on either side, war paint, tattoos, blush, moles) each with a colour and a side |
| **4 Hair** | style (**40**: 16 short, 12 medium, 12 long; 1–3 variants each, so about 70 in all), colour (24 natural + 12 bright), tips or streak colour (36 + none), facial hair (16) and its colour (follows hair by default) |
| **5 Extras** (only rows the people allows, plus "any people" when the world rule allows) | horns (8) and colour, tusks (3), snout (2), tail (5), skin pattern (scales, fur, spots, stripes, bark, crystal: 6) with a pattern colour |
| **6 Clothes** | underwear (5 cuts × 15 colours), shirt (8 cuts), legs (6 cuts), feet (5), optional cap or hood (4), scarf (2), belt (3), gloves (2). **Each piece has 3 channels from the homespun palette** (5.5). Plus **8 starting kits** that fill them all at once |
| **7 Manner** | stance (6 idle poses), walk (3), voice (6 synthesised timbres), pitch (5). Our sounds are made on the fly, so a voice is a set of synthesis settings |
| **8 Done** | a turning preview, a summary, the name, and save. Then: "travel with this character" or "start a new world with it" |

**At first release that is about 30 rows and about 450 choices**, about twice DokuQuest's 210 today, before colours.
More parts arrive as unlocks: found in ruins, bought at stations, or earned (5.10 step 20).

**Changing your look later:** a **Looking Glass** block (a standing mirror, made from glass and silver) opens the Face,
Hair and Extras tabs for free. The People and Body tabs are allowed by a world rule (on in creative, off in
"hardcore"). Clothes are changed by wearing other clothes.

## 5.4 The part kit on our low-poly body

**Keep the classic 64×64 layout as the body's coordinate system** (pack skins and old characters stay valid), but stop
squeezing everything into it:

- **The fine picture.** The compositor paints a **128×128 picture in the skin layout, 2 texels per skin pixel**, the
  same `k = 2` that armour pictures already use (`ARMOUR_K`). It holds the base layer (skin, face, underwear, tight
  clothes) and the outer layer (loose clothes). `buildLowPolyBody` takes it directly, through the same `PartBuild`
  path that armour shells use with `k = 2`. A 64×64 skin is still made by halving, for the voxel look and for export.
- **Body sliders in the profile keys.** Each slider scales the keys `buildLowPolyBody` already uses:

| Slider | Changes |
|---|---|
| shoulders | the torso's top keys (sx), and the arm pivots `ax` |
| chest | the chest ridge (rf) and the upper torso's sz |
| waist | the belt key's sx and sz |
| hips | the hem key, and the leg pivots spreading (`out_`) |
| belly | the lower front (rf at the waist) |
| arm thickness / leg thickness | the limb profiles' sx and sz |
| height, legs, head, build | as now (`BodyShape`) |

  Each step is about ±6% at the ends. The skin boxes keep their pixel grid, so a pattern stretches with the body.
- **Attachment points** on our 10-part rig: head (eye L and R, brow L and R, mouth, nose, ear L and R, crown, nape,
  chin), torso (neck, back, chest, waist, tail root), hands (grip), feet (sole). They are a small table in model
  pixels, moved by the same sliders.
- **Face parts are painted decals on the head's front plane**, at the fine picture's resolution, so the face is 16×16
  texels instead of 8×8: eyes 3×2 to 4×3 texels each, brows, a mouth, lips and marks. There are **small solids** for the
  nose (a wedge, 8 shapes), the ears (8 low-poly shapes on the ear points), the brow ridge, and tusks. The blink
  already exists (`CharFace` lids). **Expressions** (C's idea) are swapped decals: resting, hurt, angry, asleep,
  knocked out.
- **Hair from parts, not from pixels.** Each style is a list of bevelled pieces in head space: a cap, a fringe, sides,
  locks, tails, buns and braids (as `gear3d` builds them now, but data-driven). Each style is marked **short, medium or
  long**. **Hat classes** (F's idea, our rules):

| Hat class | Hair under it |
|---|---|
| band (a circlet, flowers, a band) | drawn whole |
| cap (caps, brimmed hats, a hood down) | swapped for the **under-hat cut of its length**, in the same colours (3 cuts, one per length), plus any locks that hang below the brim |
| full (a hood up, helmets, the suit helmet) | only the locks below the nape, and the ears are hidden |

  When the Look is known, pixel guessing (`planHead`) is skipped. It stays only for plain pack skins.
- **Extras:** horns, tusks, a snout and tails as `creature_lowpoly_kit` pieces on the attachment points. Skin patterns
  are painted.
- **Triangle budgets:** body 4,200 (as now), hair 700 or less, a hat 300 or less, the face solids 150 or less, garment
  shapes (skirts, hoods, coat tails, collars) 500 or less per slot. The whole dressed player stays at 9,000 or less with
  armour, and 11,000 or less with the suit.

## 5.5 Colour: shade ramps, families and palettes

Our own take on F's ramps and A's palette swaps:

- **A ramp is 6 shades** (deep shadow, shadow, base, light, highlight, shine), **hue-shifted**: shadows lean cooler, and
  for skin and warm cloth they lean warmer and redder. Ramps are generated from one base colour by a rule (hue shift
  ±8–14°, saturation curve), so a dye or a modder's colour gets a good ramp for free. A short table of hand-tuned ramps
  covers the skin tones.
- **A garment pattern stores, for each texel, a channel (0 fixed, 1 main, 2 second, 3 trim) and a shade (0–5).** The
  compositor looks up the channel's ramp. Fixed texels (buttons, buckles, stitching) keep their own colour.
- **Material families** decide the ramp's character and which colours a material can take before it is dyed:

| Family | Look | Undyed colours | Dyed |
|---|---|---|---|
| rags | low contrast, frayed edges, stains | 4 (grey-brown, mud, ash, sallow) | no |
| straw and leaf | warm, high noise | 3 | no |
| sackcloth | coarse weave noise | 3 (natural, dark, pale) | yes, muted |
| linen and homespun | soft weave | 5 natural + **the homespun palette** (16 muted plant-dye colours) | yes |
| wool and felt | fuzzy, low sheen | 6 natural (cream, grey, brown, black, oat, rust) | yes |
| leather | warm, a little sheen, seams | 6 (tan, brown, dark, black, red-brown, grey) | yes, darker |
| fur | strong noise, a lighter tip | per animal | no |
| silk | high contrast, a sheen band | 4 | yes, bright |
| synthweave | clean, saturated, panel lines | 8 | yes, all |
| metal trims | two-tone (F's idea: the stone low, the metal high) | gold, silver, brass, copper, steel × gem | (not dyed) |

- **Palettes for the look:** skin 24 natural + people extras; hair 24 natural + 12 bright; eyes 20; horns 10; lips 6.
  **Dyes:** our 16 dyes, each also in a **light** and a **deep** form at the Dye Vat (made with bone meal or ink), so 48
  dye colours, plus a **bleach** that takes dye out (bone meal + water).

## 5.6 The clothing layers: our slot list

| Layer | Slots | Maps onto what exists |
|---|---|---|
| 0 Body | skin, face, hair, extras (from the Look) | (was the painted skin) |
| 1 Underwear | 1 (always worn; changed at the Looking Glass or the Wardrobe) | new |
| 2 **Clothes** (new inventory, 10 slots) | **head** (hat, hood, cap), **face** (glasses, mask, veil), **neck** (scarf, collar; amulets stay in the charm slot), **shirt**, **coat** (jacket, robe, vest, poncho), **hands** (gloves, wraps), **waist** (belt, sash, apron), **legs** (trousers, skirt, kilt), **feet** (boots, shoes, sandals, wraps), **socks** (socks, leg wraps, garters, worn under the feet slot) | new `Player::clothes` (10). The creator's shoes, belt, gloves, neck, eyewear and hat rows become these items |
| 3 Armour | head, chest, legs, feet (4, as now) **plus 4 Look slots** (A's look slots: wear one piece's look over another's protection) | `Player::armor` (unchanged) + new `Player::armorLook` (4) |
| 4 Suit | helmet, suit, boots (3, as now) | `Player::suit` (unchanged) |
| Worn extras | cape (capes, wings, packs), back (backpack), quiver, charm, hook, shield, off hand | unchanged |

**What covers what (our rules):**

| Worn | Hides | Still shows |
|---|---|---|
| a coat | the shirt's body (both use the torso). A long coat's skirt is a shape over the legs | the shirt's collar if the coat is open; the shirt's sleeves if the coat has none (a vest) |
| a skirt or kilt (legs slot) | the socks above the knee | — |
| **helmet armour** | the hat, the hair (hat class "full"), the face piece if the helmet has a visor | hair locks below the nape; the face through an open helmet |
| **chest armour** | the coat's torso and arms, the shirt | **coat tails, robes and skirts that hang below the armour's hem** (shapes stay); a scarf over plate |
| **leg armour** | trousers and socks | a skirt or robe hanging over the leggings (shapes stay, F-style long robes) |
| **feet armour** | shoes and socks | — |
| **the suit** (whole) | every clothing and armour piece under it | **the face and the hair cap inside the visor** (hair swapped for the under-hat cut); a cape when the pack slot holds a cape |
| a Look slot piece | the real armour's look in that slot | (the real armour still protects) |
| a hidden slot (`hideGear`, now 7 + 10 clothing flags) | that slot's look | (it still protects and warms) |

**Drawing order:** (1) the compositor paints, in order: skin, face, underwear, socks, legs, shirt, hands, feet, waist,
coat (tight parts), then neck, then face piece, into the fine picture (tight items in the base layer, loose ones in the
outer layer); (2) `buildLowPolyBody` builds the body from it; (3) garment shapes (skirts, hoods, collars, coat tails,
belts with pouches, hat crowns and brims), hair and extras; (4) armour shells (`lowPolyArmour`, as now, about 1 px off
the body); (5) suit shells. Shell distances: tight 0, loose 0.35 px, coat 0.6 px, armour as now, suit as now. These
are our version of F's 1.01–1.10 stretches.

**Six outfits and the Wardrobe block:** a Wardrobe (a tall cupboard: planks, a mirror, a rod) stores 27 garments and
keeps **6 named outfit hooks**. Choosing an outfit swaps what you wear with garments stored in it. The Look's
`outfits` keeps the names and which pieces belong.

## 5.7 Starting underwear and the creation clothes

- **Underwear (5 cuts):** short smalls; long smalls (knee drawers); smalls and a chest band; a vest and smalls; a
  one-piece. They come in 15 undyed and plant-dyed tones. Underwear is part of the Look, not an item, so the body is
  never bare.
- **Creation clothes are real items** made of **homespun**: rough linen, linen stats, given at spawn at 80% condition.

| Slot | Cuts offered in the creator |
|---|---|
| shirt | tunic, work shirt, smock, laced shirt, long shirt, wrap top, vest, sleeveless (8) |
| legs | trousers, breeches, shorts, skirt, long skirt, kilt (6) |
| feet | boots, low shoes, sandals, foot wraps, barefoot (5) |
| optional | cap, hood, straw hat, headscarf (4); scarf (2); belt or sash (3); work gloves, wraps (2) |

  Each piece takes 3 channels from the 16-colour homespun palette. **8 starting kits** fill them all: Traveller,
  Farmhand, Miner, Scholar, Sailor, Ranger, Smith, Pilgrim. The 25 old outfits (`ccOutfits`) become **looks**: the ones
  that are plain clothes map onto homespun pieces, and the rich ones (wizard robe, merchant's coat, fine gown,
  surcoat...) become **craftable** garments later, or creative-only starting kits.
- **Classic skins still work:** a pack or user skin can be worn as the body (`Look.people = "skin:<ref>"`), and
  clothes are painted over it as `ccPaintOverOwn` does now.

## 5.8 The clothing crafting ladder (our items, our recipes)

**Stations** (all low-poly, all controller-friendly):

| Station | Made from | Does |
|---|---|---|
| (hand, 2×2) | — | tier 0 only |
| **Spindle** (exists) | clay whorl + stick | wool → yarn; **new:** flax fibre → linen thread, spider silk → silk thread |
| **Spinning Wheel** (new block) | planks, a stick, string, an iron nugget | as the spindle, twice as fast and with +1 out (A's wheel) |
| **Loom** (exists; gains a page) | — | **weaves bolts** from thread: 4 thread → 1 bolt (as `wool_cloth` from yarn now) |
| **Tailor's Table** (new) | planks, 2 shears, string, a pressing iron | cuts and sews every garment; **mends** a garment with thread of its material (+50% condition per thread); unpicks one back into half its cloth |
| **Dye Vat** (new; a barrel with a stirring stick) | barrel, stick | dyes **one chosen channel** of a garment; mixes dyes (1 + 1 → 2, A's way); makes light and deep dyes; **bleach**; turns wool into **felt** with water |
| **Tanning Rack** (new) | sticks, string | a faster, open-air leather path: raw hide → leather in 1 home day (the barrel chain stays for immersive worlds) |
| **Fabricator** (exists, ship) | — | synthetics and suit liners (tier 4) |

**Materials (new items in bold):**

| Tier | Material | From | Warmth | Cooling | Defence | Wear life* |
|---|---|---|---|---|---|---|
| 0 | `rotten_cloth` (rags) | zombies, ruins | +1 | 0 | 0 | 5 days |
| 0 | `straw` | tall grass | 0 | +2 (hats) | 0 | 4 days |
| 0 | leaves + `string` | trees | 0 | +1 | 0 | 2 days |
| 1 | `burlap` (sackcloth) | jute fibre (exists) | +1 | +1 | 0 | 10 days |
| 1 | **Flax Fibre → Linen Thread → Linen Bolt** | `flaxen_fern`, retted in a water barrel for 1 day | +1 | +2 | 0 | 15 days |
| 2 | `wool_cloth` (wool bolt) | yarn (exists) | +3 | 0 | 0 | 25 days |
| 2 | **Felt** | wool + water at the Dye Vat | +3 | 0 | 0.5 | 30 days |
| 2 | `leather` | hides (exists) | +2 | 0 | 1 | 30 days |
| 2 | **Fur Lining** | `pelt` + string at the Tailor's Table | +5 | −2 | 0.5 | 30 days |
| 3 | **Spider Silk → Silk Thread → Silk Bolt** | cobwebs and spider drops | +1 | +3 | 0 | 20 days |
| 3 | **Gold Thread / Silver Thread** | a nugget + silk thread | (trims: channel 3 metallic) | | | |
| 4 | **Polymer Fibre → Synthweave Bolt** | tar, slime or oil at the refinery, then the Fabricator | +2 | +2 | 0.5 | 60 days |
| 4 | **Aerogel → Thermal Liner** | a planet ingredient (stage 7) + synthweave | +6 | +6 | 0 | 60 days |
| 5 | **Starsilk** (an alien cocoon), **Glowthread** (glowing moss) | alien worlds | +2 | +4 | 0 | 90 days |

\*Days of wearing while moving, in home days (20 minutes). Our version of G's rule: **full warmth down to half
condition**, then falling. A garment at 0 condition is worn out: it gives nothing, and it can be mended or unpicked.

**Garments (all at the Tailor's Table unless marked "hand"). The bill follows the slot, as with A and F, plus a thread
or trim of the material:**

| Slot | Cloth bill | Thread / extra |
|---|---|---|
| head | 2 | 1 thread |
| face | 1 | 1 thread (glasses: 2 glass panes + a nugget) |
| neck | 1 | 1 thread |
| shirt | 4 | 2 thread |
| coat | 6 | 2 thread + 2 buttons (bone or metal nuggets) |
| hands | 2 | 1 thread |
| waist | 2 | 1 buckle (a nugget) or 1 thread |
| legs | 3 | 2 thread |
| feet | 2 leather or 3 cloth | 1 string (soles: leather or wood) |
| socks | 1 | 1 thread |

**Our garment items, by tier** (each name is a cut; the material is in the name; colours are in the stack's tag):

| Tier | Head | Shirt | Coat | Legs | Feet | Others |
|---|---|---|---|---|---|---|
| 0 (hand) | Rag Hood, Straw Hat, Leaf Crown | Rag Wrap | Leaf Cape | Rag Leggings, Leaf Kilt | Rag Foot Wraps, Straw Sandals | Rag Gloves |
| 1 | Sackcloth Hood, Linen Cap, Linen Headscarf | Sackcloth Smock, Linen Shirt, Linen Tunic, Linen Blouse | Linen Vest, Linen Robe | Sackcloth Trousers, Linen Trousers, Linen Skirt, Linen Kilt | Sackcloth Wraps | Linen Gloves, Linen Sash, Linen Socks |
| 2 | Wool Cap, Felt Hat, Fur Hat, Leather Cap | Wool Jumper | **Padded Coat** (linen or wool + a felt layer), Wool Coat, Leather Jerkin, Fur Coat, Wool Cloak (cape slot) | Wool Trousers, Leather Trousers, Wool Skirt | Leather Boots, Felt Boots, Fur Boots, Leather Shoes | Wool Scarf, Leather Gloves, Leather Belt, Wool Socks, Apron |
| 3 | Silk Turban, Embroidered Cap | Silk Shirt, Silk Blouse | Silk Robe, Embroidered Coat (gold trim), Gown | Silk Trousers, Long Silk Skirt | Fine Shoes | Silk Sash, Silk Gloves, Veil |
| 4 | Flight Cap | Synthweave Tee | **Undersuit** (shirt and legs in one; +range inside a suit), Flight Jacket, Work Overalls | Cargo Trousers | Deck Boots | Thermal Socks, Tool Belt (+2 hook slots) |
| 5 | Glowthread Circlet | Starsilk Shirt | Starsilk Coat (glowing trim) | Starsilk Trousers | Starsilk Slippers | Glowthread Sash |

**Upgrade recipes (L's idea):** a garment can be **lined** at the Tailor's Table. Wool Coat + Fur Lining → Fur-Lined
Coat (+3 warmth). Linen Shirt + Felt → **Padded Coat**. Undersuit + Thermal Liner → Thermal Undersuit. The garment
keeps its colours.

**Stats, kept small so armour stays the protection layer:**
- **Warmth and cooling** (°C) add up over the clothing slots. They **widen the comfort range** that `SuitStats`
  already has (`warmLo`/`warmHi`): clothes alone cover mild planets (stage 7), and under a suit they add a little.
- **On the home world:** a world rule, "Cold and heat: off (default) / gentle / harsh". Gentle: in snowy biomes at
  night without +3 warmth, health stops regenerating and breath fogs (no harm). Harsh: the planets' exposure rule
  applies at home too. (There is still no hunger.)
- **Defence** 0–1 per piece (leather, felt, fur), at most +3 from clothes.
- **The Padded Coat under chest armour gives +1 armour toughness** (our nod to G's gambeson: the padding makes the
  plate work).
- **Pockets:** a Tool Belt adds 2 hook slots; an Apron adds 1 quick slot.

## 5.9 The Traveller character file (stage 9)

This refines OPEN_SPACE_NOTES 7.2 with what A, D, F, G and J add.

**Where:** `userDir()/travellers/<id>/`:

| File | Holds |
|---|---|
| `traveller.json.gz` | the personal record (below) and a version |
| `ships/<n>/` | each owned ship: its design, keel Mk, systems, and its blocks as a palette + sections (the same format as `realm4/`) |
| `backups/` | the last 5 saves, rotating (A keeps a backup cycle too) |

**Personal (travels):** the Look and the 6 outfits; the name; bag, hotbar, armour, Look slots, clothes, suit and its
modules, cape, back, quiver, charm, hook, shield, off hand; **the ender storage** (27, as D's personal banks: it moves
out of the world's save); XP, level, the 6 RPG stats, the skill tree, heart crystals; known recipes and runes;
**personal** story flags (fragments found, bosses beaten); coins and station standing; owned ships (one active); tamed
pets (only under "everything"); **per-world memory** (D's spawn list): for each world id, the last position and realm,
bed spawn, grave, and last visit.

**The world's (stays):** terrain, buildings and chests; villages, towns and stations; the world's own story state; any
ship nobody owns; what visitors built there.

**World rule "Travellers" (J's switch and E's masks):**

| Setting | A visitor brings | Notes |
|---|---|---|
| **Kept here** | the look only | today's behaviour: the world keeps each character in `players/<name>.json` |
| **Looks only** | look and outfits | gear and levels start fresh in this world |
| **Gear and levels** (new worlds' default) | everything personal except ships and pets | |
| **Everything** | + their active ship + pets | |

Host options: **"Accept creative-touched travellers"** (off for survival worlds), **"Item tier cap"** (none, or
"match this world's progress": items above the host's own Mk or tier are **stowed** for the visit), and **"Visiting
ships"** (0–4).

**The creative-touched flag (D and J):** a Traveller is marked if it was ever in creative mode or used a cheat command.
A survival world refuses it unless the rule allows it or the joiner is the host. This is shown on the character card,
not hidden.

**Joining:**
1. The guest picks a Traveller on the join screen. It sends a summary (id, name, look, flags, sizes, content hash).
2. The host checks the rule and the flags (refusing with a clear message if needed), then asks for the record. The
   record is streamed compressed: 1 MB or less, plus up to 8 MB for an active ship.
3. **Validation (lenient, F's checking without F's refusals):** unknown item ids, look parts or enchantments are moved
   to a **stowed** list and handed back untouched on leaving. Stack counts are clamped to stack size. RPG stats ≤
   `STAT_CAP`, heart crystals ≤ 10, enchantment levels ≤ their caps. The look's parts fall back to the default of
   their slot.
4. The host spawns the guest at **their per-world memory for this world** (bed, else last position), or at spawn.
5. **While visiting, the host is in charge.** Every 60 s, and on leaving, it sends the updated record back (a
   `TRAVELLER` message). The guest writes it, rotating its backups. If the host crashes, the guest keeps its last copy
   (60 s lost at most). The host also keeps `visitors/<id>.json` with a save counter, so a guest whose own copy is older
   (it crashed) gets the newer one back on the next join.

**Ships that travel (A's way):** under "Everything", the guest's active ship streams its sections to the host, which
loads it as a **visitor ship realm** (a new range of realm ids, for example 40–47, beside `REALM_SHIP`). It is parked
in the host's orbit beside the host's ship, or docked at the waystation. The host simulates its systems (fuel, keel,
faults, life support) while you are there, and the changed sections go back with the Traveller. Others may board only
if the owner lists them as **crew**. Ship state moves from the world's single `info.data["ship"]` to a per-owner map
(`info.data["ships"][ownerId]`).

**Single player:** any world can be opened with a Traveller ("bring my character"), or with a character the world
keeps. A new world started with a Traveller keeps that Traveller's ship as its home ship. **Migration:** an old world's
`players/<name>.json` + `realm4/` can be **taken along** once ("Make this my Traveller"), which turns it into a
Traveller and leaves a visit record behind.

## 5.10 What code changes

| File | Change |
|---|---|
| `src/assets/char_creator.h/.cpp` | Add `Look` v2 (or a new `assets/look.h/.cpp`) with JSON and **conversion from `CharLook`**. The option tables move to `data/look/*.json` (parts, ramps, people extras), so mods can add parts. Character files become version 2 and keep reading version 1 |
| `src/assets/char_paint.cpp` | Becomes **the compositor**: Look + worn garments → the 128×128 fine picture (base and outer layers) through shade ramps, plus a 64×64 export by halving. `ccPaintSkin` stays for version 1 looks |
| `src/assets/char_lowpoly.cpp` | Accepts the fine picture (`k = 2`, like armour pictures). New body sliders in the profile keys. Attachment points. Face solids. Skips `planHead` when a Look gives the hair. Shell distances per layer |
| `src/assets/gear3d.cpp` | Hair styles as data-driven pieces with a length class. Hat classes. Garment shapes (skirts, coat tails, hoods, collars) driven by the worn items instead of the skin corner bytes. `gearRead` stays for old skins |
| new `src/assets/garment_paint.cpp` | One procedural pattern painter per cut (channel + shade per texel), as `char_paint` paints outfits now |
| `src/ui/creator_screen.cpp` | Rewritten as the 8 tabs of 5.3: a controller grid, swatch grids, a camera per tab, starting looks, undo |
| `src/sim/player.h/.cpp` | `clothes` (10) and `armorLook` (4) vectors, saved as `inv.clothes` and `inv.armorLook`. Underwear lives in the Look. Wear ticking. The `hideGear` array grows to cover the clothing slots |
| new `src/sim/clothing.h/.cpp` | Garment stats (warmth, cooling, defence, wear), mending, the cold and heat rule, the merge with `SuitStats` |
| `src/sim/stations.cpp` + `data/recipes.json` | Tailor's Table, Dye Vat, Spinning Wheel, Tanning Rack, a weaving page on the loom; tiers 0–5 recipes; garment items with a `garment` block in `data/items.json` (slot, cut, family, stats) |
| `src/render/char_layer.cpp` | Builds a player from Look + worn garments + armour + suit, cached by a hash of all of them. The hide rules of 5.6 |
| `src/net/protocol.*`, `server_host.cpp`, `client/netplay.cpp` | Send `lookData` (Look JSON) instead of the skin PNG for made characters (PNG stays for classic skins), and worn garment looks with the armour tags. Then the `TRAVELLER` and `SHIPSEC` messages and the join flow of 5.9 |
| new `src/sim/traveller.h/.cpp` | The Traveller record, splitting `Player::save()` into personal and per-world parts, validation, backups, migration |
| `src/sim/level.cpp/.h` | `rules.travellers`, `visitors/`, per-world visit records, visitor ship realms |
| `src/sim/ship.cpp`, `gen/ship_realm.cpp` | Ship state per owner; visitor ship realm ids; parking beside the host's ship |
| `src/ui/` (world select, join screen) | A Traveller picker; the world rule in world creation and in the host's options |

---------------------------------------------------------------------------------------------------------------------

# 6. The 20 steps, in priority order

Size: *small* is a session or two, *medium* is several sessions, *large* is a branch of its own. Each step ends with a
test and a smoke run.

| # | Step | Stage | Size |
|---|---|---|---|
| 1 | **Look v2 data model**: JSON, conversion from `CharLook` (every old character still loads), `data/look/*.json` part tables, tests | 10 | small |
| 2 | **Shade ramps and families**: the 6-shade hue-shifted ramp from a base colour, the skin, hair and eye palettes, the homespun palette, light and deep dyes | 10 | small |
| 3 | **The compositor**: Look → the 128×128 fine picture (skin, face decals, underwear) + the 64×64 export; `buildLowPolyBody` reads it at `k = 2` | 10 | medium |
| 4 | **Body sliders and attachment points** in the low-poly profiles (11 sliders in 5 steps), within the triangle budget | 10 | medium |
| 5 | **Hair from parts**: 40 styles with a length class, under-hat cuts, hat classes; `planHead` only for plain skins | 10 | medium |
| 6 | **Face parts**: eyes, brows, mouth, lips and marks as decals; nose and ear solids; expressions on hurt and sleep | 10 | medium |
| 7 | **Creator v2 screen**: the 8 tabs, the controller grid, swatch grids, the camera per tab, 12 starting looks per people, undo and redo, saving version 2 files | 10 | large |
| 8 | **Garment items and the Clothes inventory**: 10 slots in the inventory screen, save and load, `hideGear` grown, net tags for worn garments | 10 | medium |
| 9 | **Garment painters and shapes**: the 8 + 6 + 5 creation cuts first (3 channels each), skirts, hoods and coat tails, the drawing order and shell distances of 5.6 | 10 | large |
| 10 | **Armour and suit over clothes**: the hide table of 5.6, the 4 Look slots, the suit visor showing the face | 10 | medium |
| 11 | **Starting underwear and creation clothes** given as items at spawn (homespun, 80% condition); 8 starting kits; the old outfits mapped onto them | 10 | small |
| 12 | **Tiers 0–2 crafting**: the Tailor's Table, Dye Vat, Spinning Wheel, Tanning Rack, loom weaving; rags, straw, sackcloth, linen, wool, felt, leather and fur recipes | 10 | medium |
| 13 | **Clothing stats**: warmth, cooling, defence, wear and mending; the merge with `SuitStats`; the home world's cold and heat rule (off by default); the Padded Coat bonus | 10 | medium |
| 14 | **Network looks**: `lookData` instead of the PNG for made characters; worn garment looks to other players; cache by hash | 9 / 10 | small |
| 15 | **Traveller file**: the record, the personal and per-world split, backups, the picker, single player "bring my character", migration from world players | 9 | medium |
| 16 | **Travellers over the network**: the world rule, the creative-touched flag, lenient validation and the stowed list, the 60 s write-back, `visitors/` | 9 | large |
| 17 | **Ships that travel**: per-owner ship state, visitor ship realms, section streaming, parking beside the host's ship, crew permission | 9 | large |
| 18 | **Tiers 3–5**: silk and metal trims, synthweave, the Undersuit and Thermal Liner (via the Fabricator), alien fibres with the stage 7 planets | 10 | medium |
| 19 | **The Wardrobe block** (27 garments, 6 outfits) and **the Looking Glass** (restyle face, hair and extras in the game) | 10 | small |
| 20 | **More parts as unlocks**: parts found in ruins, bought at stations or earned, growing toward the references' counts (the next pass: 60 hair styles, 20 eye shapes, people extras for all 15 peoples, 40 garment cuts) | 10 | ongoing |

**What to do first:** steps 1–7 make the creator visibly richer on the body we already have, with no new items. Steps
8–13 bring in the clothes, which is what the owner asked for. Steps 14–17 are stage 9. They depend only on step 1,
because the Look must be inside the Traveller, so they can run in parallel with 8–13 on a second branch.

---------------------------------------------------------------------------------------------------------------------

## Sources (local study copies, read only)

- **F:** the creator's part lists (body, underwear, faces, eyes, eyebrows, mouths, ears, haircuts and their under-hat
  fallbacks, facial hair, under- and over-tops, trousers and over-trousers, shoes, gloves, head, face and ear pieces,
  capes, tags, emotes), the colour-ramp families and eye, hair and general colour lists; the player body model; about
  300 cosmetic models (node names and stretch only); the server's cosmetics module, skin record, part ids and checks;
  armour items (slot, stats, which cosmetics they hide); cloth and leather ingredients and recipes; drop lists. About a
  dozen pictures were opened to see how the colouring works (study copies outside the repo).
- **A:** species files, the creation window layout, the humanoid config (manners), starting shirts and trousers,
  armour items, dyes, spinning-wheel recipes (both tiers), the player config (bags, uniform slots), the server config,
  the engine's function list and connect packet (decompiled).
- **D:** the creation screen, the hairstyle unlock helper, the body variant ids, the Player class (equipment, dyes,
  spawn memory, banks), the dye shader setup, the join checks.
- **G:** the player entity's skinnable parts, character classes, the dress-slot list, the clothing item families with
  warmth, the body temperature and wear code, clothing, twine, linen and cloth recipes, the armour protection table,
  the character selection system and dialog.
- **H:** species, body types, accessories, palettes. **I:** shirts, trousers, hats, hair data, tailoring recipes, the
  creation and tailoring menus, the player's option ranges. **C:** face, skin, accessory and gear configs. **J:** the
  look, equipment sets, character packets, world settings. **K:** the profile editor's fields, the skin and clothes
  structs, the clothing table's columns. **L:** gear meshes and gear recipes.
- **DokuQuest:** `src/assets/char_creator.*`, `char_paint.cpp`, `char_lowpoly.*`, `gear3d.*`, `skin.h`,
  `src/ui/creator_screen.cpp`, `src/sim/player.*`, `src/sim/suit.h`, `src/sim/ship.h`, `src/sim/level.*`,
  `src/net/server_host.cpp`, `src/client/netplay.cpp`, `src/render/char_layer.h`, `data/items.json`,
  `data/recipes.json`.
