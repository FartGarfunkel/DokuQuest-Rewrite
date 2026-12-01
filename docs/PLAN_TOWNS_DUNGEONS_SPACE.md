# Plan: towns, dungeons, the Skylands' end, and space (asked 2026-11-30)

The owner's words, so later sessions keep the aim straight:
- "which village and dungeons ideas first, all of them" (docs/RESEARCH_IDEAS.md parts A1, A2, A3).
- "All villages get an overhaul ... some dont use propper furnature yet ... paths are all wrong not using the new terrain
  right. So make sure all get overhauled."
- "I want to look at removing the aether all together and making our pocket dimention use a diffrent resource to make it."
- "Then adding space ... near infinate universes, solarsystems that orbit their sun, and the day night cycles are real via
  their orbit. It would be a large task."
- Ideas from every folder in ~/Documents/Decompiled (look only: never copy code, data, art or geometry; never name another
  game, studio, mod or author in code, comments, data or docs), and from what is publicly known of an unreleased space
  game with programmable ship computers (described in our own words only).

The game's "Aether" is the Skylands: the top band of the world column (y 768-1023, DIM_SKYLANDS), its islands, its creatures
(aerbunny, moa, phyg, flying cow, sheepuff, whirlwind, aerwhale, slider, sentry, zephyr, swets, aechor plant...), its
dungeons (gen/structures_skylands.cpp) and its materials (skystone, skyroot, ambrosium, zanite, gravitite, skyland crystal:
about 86 items). The Pocket Key is made from skyland crystal.

## The owner's picture of the space expansion (2026-11-30, second message; to build after towns and dungeons)

In our own words (the owner's message named the games it draws on; the docs never do):
- **The start.** Players begin aboard a broken-down ship in orbit. They beam down to the starting world and stay there a
  good while, until they have advanced enough to repair the ship. The starting world has the familiar basics, plus
  everything the repair needs.
- **Then free travel.** Fly the repaired ship freely between planets and on to other systems.
- **Fuel** comes from deep in the planets: you mine far down to get it.
- **Planets differ.** Each has its own ores and resources, and some are more hostile than others. Hunting the rarer
  resources for better gear is part of the balance.
- **Space suits.** You need one outside the ship in space. The suit is a second layer of gear worn over the clothing and
  armour. Suit packs (a jetpack, thrusters) take the back slot, the one wings use.
- **Space stations** are where you dock in a system: pick up quests, trade, modify the ship, and upgrade the suit.
- **Ships you build.** Players build their own ships and are free to build inside them. A ship is a mobile base you walk
  around in. In co-op the crew help keep the ship's computers and systems running.
- **Hands-on and controller-first.** Systems link together and are run with buttons, levers and panels in the world, never
  only menus.
- **Ship computers you can program.** On PC with the keyboard. The game's on-screen keyboard makes it work on a controller.
- **The wider gap check.** Beyond space, compare DokuQuest with the reference games for what it still lacks: other
  planets' biomes, blocks, resources, creatures and anything else, ready for the expansion update (its name to be
  chosen; "Expanse" or "Exploration" were floated).
- **Research to redo against this picture.** Analyse every folder in ~/Documents/Decompiled again. Research what is
  publicly known of the unreleased programmable-ship game. docs/research/SPACE_IDEAS.md (written before this message)
  proposed a rocket from the home world. Revise it for the broken ship in orbit, beaming down, stations, the suit layer,
  fuel from deep mining, and per-planet resources. Add a gap report: biomes, blocks, resources and creatures to add.

## Order of work

(The owner: towns and dungeons first, "all of them"; then the space expansion, as pictured above. So steps 6 and 7 come
before steps 3 to 5. Step 4, the Skylands removal, can go any time.)

1. Done or under way (2026-11-30): village smithies (racks, armour stands), streets ramping on Smooth land, seats at tables;
   low-poly bodies for the remaining monsters (branch lp-monsters, one helper; Skylands creatures skipped).
2. Research, space: a second pass over the decompiles (the new space ones especially) for space, orbits, planets, ships,
   travel, survival off-world, base building in space, and a replacement for the Skylands' role in progression. Output:
   docs/research/SPACE_IDEAS.md (our own words). One helper, after the monster helper.
3. Design, space (written here before building): how planets and systems are stored (each body a realm/World of its own?
   the column kept for the home planet), how the sky draws a system (the sun, the planets, moons, their phases), how day and
   night follow the planet's own spin and its orbit (no fixed day length), how you leave (a rocket or a ship from the
   Overworld's sky), what a seed makes of a galaxy (near-infinite: systems made on demand from their coordinates).
4. The Skylands removed: new worlds make no Skylands band; its blocks, items, creatures and dungeons leave the registry
   behind a world-version gate (old worlds' Skylands chunks: kept readable or replaced with air; decide in the design);
   progression that went through it (zanite and gravitite tiers, the Skylands temple's rewards) moves to space or the
   other lands; the Pocket Key made from a new resource.
5. Space, in stages: the sky of the home system (real sun and planets moving, day and night from the orbit); a ship or
   rocket; orbit and a second planet; then systems on demand.
6. Towns (all of A1 and A2), in this order: use points on furniture and stations (A1.2); the day plan as data (A1.1); meals,
   carrying, work at every trade, gatherings and talk, households, weather and night, townsfolk and you, shopping, leisure
   (A1.3 to A1.12), with the poses they need (A1.13); then buildings: a full kit per style, village types, houses from parts,
   furnishing markers, workshops per trade, tiled rooms, variety, following the land, streets, growth, piece tools (A2.1 to
   A2.11).
7. Dungeons (all of A3): the piece kit and build loop, caps, tiled rooms, the way in, room types, progress, encounters,
   traps, puzzles, loot, protection, the kit tester.

Each stage: built, tested (tools/test_*), checked on screen, committed locally, the test build refreshed; nothing pushed until
the owner has played it.
