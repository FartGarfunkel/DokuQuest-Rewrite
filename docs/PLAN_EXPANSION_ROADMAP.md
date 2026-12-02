# The space expansion, second round: the roadmap (2026-12-01)

The owner played the first round (the ship, suits, the waystation, jumps, keels...) and set the bar higher. This file
records what they asked for, the order agreed, and where each part stands, so no session loses it. Keep it current:
tick a stage when it is done, add what was learned. (No other game is named in this repo: the references are "the
references", described by what they do. The owner's decompiled study copies are in ~/Documents/Decompiled/; we study
them closely and make our own code, models, pictures and sounds to match: the game is released publicly.)

## What the owner wants (their words, condensed)

- **The game loop of a blend of the references:** a broken-ship start, then once the ship is mended an open space
  experience: travel to different planets and systems for resources, progress by collecting and upgrading gear and the
  ship to travel further, with DokuQuest's own core game still underneath.
- **Space that is full and colourful:** other planets visible in the sky, not an empty black; colour like the
  references (nebulae, ringed giants, asteroid fields, coloured skies).
- **Ships that look like spaceships:** purpose-made blocks (dark metal panelling with orange and blue light strips,
  carbon floors with glowing runners, framed cockpit glass), modelled furniture (captain's seat and crew seats,
  consoles, monitors with green text, holo panels, bunks, crates, lockers, tool racks), never reused stone, wood and
  chests. The owner's example shots are the target look.
- **Modular ships** that snap together like a corvette, with fully customisable interiors. Agreed: modules stamped as
  real blocks by a Ship Assembly Console on a cell grid (docs/research/SHIP_KIT_NOTES.md 1.3); building by hand still
  works and is commissioned with the Ship Keel.
- **Landing the ship on worlds** (walk up its ramp on the grass): agreed as a later stage of its own.
- **Suits remodelled:** clear see-through visors with the face inside, a collar ring, a chest unit with lights, shaped
  shoulder/elbow/knee pieces, backpacks and jetpacks as models per tier. Done so far: gloves and full sleeves.
- **Immersive jetpack and space flight:** a burn with a kick, momentum, a sprint boost, flames and rumble, a fuel arc by
  the crosshair; in space full six-way thrusters relative to the look, inertia with a dampener, thruster puffs, speed and
  a marker back to the ship; controller-first.
- **Multitools** with modes (cut, build, weld, scan, salvage, paint), marks and modules, and an upgrade bench (the Tool
  Cradle).
- **Better computers:** one ship system behind every console (helm, power, cargo, damage, star map...), holo screens.
- **Everything missing for the new planets:** ores, blocks, plants and crops, liquids and gases, alien life, hostile
  plant life, and many bosses (the references have lots), all in our low-poly style.
- **The story:** the Herobrine rift's fragments and their bosses spread across the universe; the last shard at the
  centre of the universe.
- **Your character travels with you:** a character of your own (inventory, levels, your ship and what's aboard) that
  comes with you into a friend's world.
- **Full character creation** instead of skins: a base body starting in underwear, basic clothes chosen at creation,
  better clothes crafted in game (from rough cloth and up), layered gear: clothes, armour and the space suit, and a
  detailed creator with many options.
- **Study every decompile**, not only when reminded: ship systems, planets, tech, computers, items, creatures, the
  character creator, space looks. Some decompiles are being completed by another tool: watch
  ~/Documents/Decompiled/ for finished ones.
- **Progression by gear, not character levels** (the owner, 2026-12-01: "skill trees don't really work in my mind"): as the
  references do it, power comes from better gear tiers, gear levelling (kept), tech upgrades and gem setting. The skill
  trees, the 1–99 skills and their perks, the paths and the six stats go; magic stays as spells and mana with its strength
  from staffs, robes and gems, not schools levelled by casting. Saved characters keep their gear.
- **Working ship computers** (the owner, 2026-12-01: "the helm of the cockpit and computers need actual working
  information like [the open-space reference's] ship computers"): every console shows the ship's real, live state; the
  helm's screens first (with the interior work), then a ship computer with an app per system (stage 6).
- **The inventory reworked** (the owner, 2026-12-01): inspired by the side-on space sandbox: a stats panel (from gear, with
  the gear-only progression), pet stats, active tech slots; the owner chose a held glass tablet (a PDA, both hands, see-through)
  over the book, in the same layout: docs/superpowers/specs/2026-12-01-tablet-inventory-design.md. Done together with the progression change, after the creator merges.
- **Save notes, plan and handoff as we go** so a usage limit never loses progress.

## The order (agreed 2026-12-01; each stage gets a short design, then a plan, then the build)

| # | Stage | Status |
|---|---|---|
| 0 | Research every reference, written up in docs/research/ (no names) | ship kit done (SHIP_KIT_NOTES.md); the open-space reference done (OPEN_SPACE_NOTES.md: sky, flight, loop, planets, portable saves, creator); the creator, clothing layers and portable characters done (CHARACTER_CREATOR_NOTES.md); bosses, alien life, hostile plants, guardians and the fragment trail done (CREATURES_AND_BOSSES_NOTES.md). Stage 0 done; keep checking ~/Documents/Decompiled/ for newly completed folders |
| 1 | Ships, fittings and machines in the game's low-poly style (the owner's rule 2026-12-01: blocks only for player building; ships, fittings, multitools, weapons, props low-poly) | redesigned: docs/superpowers/specs/2026-12-01-lowpoly-ships-design.md (low-poly hulls and fittings over invisible frame blocks, a generated low-poly interior skin), approved; building (plan docs/superpowers/plans/2026-12-01-lowpoly-props-and-skin.md, ledger .superpowers/sdd/2026-12-01-lowpoly-props-and-skin/progress.md): the prop pipeline and six low-poly fittings done (captain's seat, crew seat, helm console, cargo crate, bunk, locker), and the interior skin (frame blocks panelled inside with bevels, ribs, fillets, strips, runners, ceiling lights, window frames; commit c604f2f3); the plan's final review waits for the study (one helper at a time); next, from the study: the hulls, the five ships rebuilt in frame blocks with low-poly fittings, the remaining fittings and machines as props, the station; a study of the open-space reference's ship and station models is running and will feed the hulls and the station (docs/research/SHIPS_AND_STATIONS_NOTES.md). Done before the redesign and kept: the kit's building blocks and the systems behind the fittings (tasks 1–6 of the first plan, last commit 60ccc971); task 7 (dressing the five block ships) stopped |
| 2 | Suits remodelled; immersive jetpack and space flight | gloves done |
| 3 | Modular ships: the cell grid, modules, the Ship Assembly Console, the captain's seat as the helm | design agreed |
| 4 | Space that is full: visible planets and moons, nebulae, ringed giants, asteroid fields, coloured skies | |
| 5 | The multitool and the Tool Cradle | |
| 6 | The ship's system on every console; holo screens | |
| 7 | Planet content: the metal ladder, natural blocks, plants and crops, liquids and gases, alien life and hostile plants, planet bosses | |
| 8 | Progression and the story across the universe (fragments, bosses, the centre) | |
| 9 | Portable characters (your character, its gear and ship, into a friend's world) | |
| 10 | Full character creation and clothing layers | |
| 11 | Landing the ship on worlds | later, agreed |

## Status, 2026-12-01 evening (keep current)

Merged on smooth-world (local commits, not pushed; the owner's test build refreshed at cc31518f):
- The ship kit's building blocks; low-poly props (seats, helm console, crates, lockers, the two-berth bunk bed); the
  rooms' low-poly skin over frame blocks (painted in the Base pack's hand); the scout rebuilt inside (canopy bay, lighting,
  dressed rooms); the helm's live screens (status, power, the real system map); the review's fixes.
- The real system model and the Sky Kit: every body a lit globe where it is, atmospheric skies (universe design).
- Everyone anywhere at once: 32-bit realm ids over the network, each player's realm live and kept apart.
- The character creator (body, face, hair, extras, clothes, kits), clothing layers, the starting suit's new look.
- The starting system: the Sun, Home and its Moon, Rust, the giant Thane (floating islands over a stormy cloud deck) with
  Brimstone; each world's resources, plants and creatures from the references' model; the repairs along the path.
- The creator's rules from the owner's first try (in progress): no detection from the skin — the base body stays plain and
  only parts chosen in the creator are added; hair hangs right; more options; no dragonborn, tiefling or orc (races
  modelled on the references' peoples); bare feet in underwear; real belts; a rounded head that fits the suit's helmet.
Merged since: the creator's fixes; the warm interior (timber, lantern pools, props); the glass tablet with progression by
gear, active tech, stats and pets, and clothes over the network.
Merged since: the tablet's polish; the scout reshaped and rebuilt from corvette-style modules; the generation studies and
design; ship sounds, warnings, ambience and music; screens used where they stand and crates opening; engines, wings and
add-on part families; every item low-poly (goods, consumables); planet life on the four worlds (decor, plants, creatures,
materials and tools as part-tree kits); the space stations (variants, inside, folk, bank, trade terminal, workshop pad,
traffic); ship variants on the part-tree picker (bought fixed, salvaged rolled).
Ruled 2026-12-01 late: ship, station and derelict modules are low-poly meshes inside and out, measured from the
reference's corvette parts (cockpit_d the scout's default); blocks only as the placeable deck and an invisible collision and
air volume, so ships work as mobile bases.
Running: the parts' look by measurement (cockpit_d first); the systems (lift ride, station ship builder); oxygen and
tethers; broken creatures fixed and home flora low-poly; the generation core's merge (re-baselined on planet life); the
dig-and-build reference's world generation study.
Next: planet life on the core's planet record (stage 6); spawn tables; small places and settlements; upgrades and gear
by seed; free flight and landing; asteroids; derelict freighters; AI ships across systems; the galaxy map.

## Where to look

- docs/research/SHIP_KIT_NOTES.md: modules, the catalogue of 128 pieces, multitools, the ship OS, planet content, art
  direction (palette, panel rules), the top 25.
- docs/research/OPEN_SPACE_NOTES.md: how space looks full (system palettes, nebulae, planets, rings, asteroid fields: our Sky Kit in 1.10), jetpack and flight numbers converted to ours (2.7), the progression loop and the star-colour drive ladder, suit and tool, planets and creatures, the Traveller file for portable characters, the creator, the top 30.
- docs/research/CHARACTER_CREATOR_NOTES.md: every reference's creator and clothing layers, crafting clothes, portable characters; our proposal (Look v2, 8 tabs, ~450 choices, 10 clothing slots + 4 look-only slots, tiers 0–5 of cloth with the Tailor's Table, Dye Vat, Spinning Wheel, Tanning Rack, the Traveller file) and 20 steps.
- docs/research/CREATURES_AND_BOSSES_NOTES.md: how the references build creatures and bosses (42 boss types by mechanics), hostile plants, guardian machines with alert levels; our alien kit (13 body plans, 9 part slots, tiers H1–H6), 28 species, 18 hostile plants, the Custodians, 16 bosses, the fragment trail to the Centre (realm 23), and 20 steps. Two gaps it found: the nav table should gate far stars by the fitted jump drive's Mk, and ring 1's ice worlds need nebulite.
- docs/research/SHIPS_AND_STATIONS_NOTES.md: how the open-space reference assembles ships (slot trees; the modular builder's 6 × 3 × 6 m cells that dress themselves by rules), its chamfered-octagon interiors (measured), its stations (two families, the hangar you fly into, side decks, the concourse), and our five hulls, skin rules, waystation remake and ~40 fittings, boiled down to 15 rules.
- docs/research/DIRECTION_NOTES.md: the design consultant's direction from the owner's own words and shots: the gaps to the targets ranked, the owner's rules first, hull/canopy/interior/lighting rules (paint every surface from purpose-made ship pictures; window 35–50% of the view; warm lamps against cool screens), immersion, ship building, and the 15-item build list with the side-by-side acceptance test. Build in that order.
- docs/research/SPACE_IDEAS_2.md, GAP_REPORT.md: the first round's design and gap list.
- docs/HANDOFF_NEXT_SESSION.md: the state of the code.
- Building the kit: only run tools/port/ship_kit.py and space_faces.py on data/ (the whole data_patches.py chain rewrites
  many unrelated generated files). On 2026-12-01 a full run left such changes uncommitted in the smooth-world worktree
  (10 data files, ~1,340 textures, spawn-egg and mob pictures): they are not part of any commit; the owner decides
  whether to keep or discard them.
