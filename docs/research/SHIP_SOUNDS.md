# The ship's sounds, its warnings, the places off world and their music

All of it is made on the fly by the game's own synthesis (no audio file ships): the one-shots in `src/audio/ship_sfx.cpp`
(the live ops of `dsp.cpp`, with five held ones made for the machines: `pad`, `air`, `crackle`, `creak`, `clank`), the
places' live beds in `bed.cpp` (mixed like the wind and rain), the warnings' cadence and the places' one-shots in
`ship_director.cpp`, the warnings themselves in `sim/ship_alerts.cpp`, the music styles in `music.cpp`. The test is
`build/test_ship_sounds`; the playtest `tools/playtests/ship_sounds.json` (run it with `DQ_AUDIO_CAPTURE=mix.wav` to hear
and keep the whole mix without a sound card).

Since 2026-12-03 some of the one-shots are the sandbox reference's own recordings, resynthesised from profiles like the pack's
(`tools/port/sound_import.py sfx`, data/sounds_more.*: the airlock and hatch, the teleporter's charge, beam out and in, the
nav blips, deny, no fuel, the screens opening and closing, typing, the computer's chatter, the power-up, arriving, the
sliding door, the confirm, the jump and the drop out of it (cut to 6 s, faded) and the repair's fanfare (cut to 4 s)). Their
pack events win over the synth here, which stays as the fallback. The multitool's sounds come from the same table
(mt_*: the beam's spin-up, its hum looped seamlessly by AudioEngine::playLoop while it burns, client/tool_audio.cpp, and its
wind-down).

## How the references were studied

- **The side-on space sandbox** and **the voxel space game** keep their sounds as plain files: each ship sound was decoded
  and measured (length, level, attack and tail, where the energy sits, the strongest partials, the rate it pulses at, the
  pitch over time) and ours were built to the same numbers, then measured the same way.
- **The open-space reference** keeps its sounds in compressed banks we could not decode here (the decoder's build was not
  allowed in this session); its listings name every event and every layer under it, which gave the structure: how a
  warning is layered (a tone, the suit's voice, the rest ducked by the voice's own level), how the engine is a blend of
  layers by speed, how a jump is built (a countdown, a build-up, the jump's whoosh and deep layer, the drop out), what a
  landing does (gear, the impact's deep layer, the engines winding down, the vents).

## Ours against what each answers

| Ours | Answers | The reference (measured) | Ours (measured) |
|---|---|---|---|
| idle hum (bed) | the sandbox's ship engine loop; the voxel game's engine loops | one partial at 135 Hz, a 0.65 Hz swell; 105 + 70 Hz | partials over 67.5 Hz, 135 strongest, a 0.65 Hz swell, felt through the deck everywhere |
| cruising (bed) | the sandbox's thrusters; the open-space engine's speed layers | 105 / 152 / 258 Hz, rough | the drive 1.35x higher, a 20 Hz grain, its roar and a turbine whine |
| ship_engine_start | ignition / engines start; the sandbox's power-up | 76 / 111 / 246 Hz, 1 s rise, 4 s | starter whine 160 to 900 Hz over a hum swelling 40 to 68 Hz, two ignition thumps, 3.2 s, 96 % under 250 Hz |
| ship_arrive | the sandbox's thruster-off; the open-space pulse end | a dying rumble fluttering at 14.3 Hz, 1.9 s | the same flutter (14.3 Hz), the whine falling 620 to 110 Hz, a soft two-note "arrived" |
| ship_jump_charge | the open-space warp build-up and countdown; the voxel game's warp whine | a whine 210 to 515 Hz over seconds | a whine 200 to 900 Hz over a 45 Hz pulse at 20 Hz, four rising pips |
| ship_jump / ship_jump_out | the sandbox's hyperspace start and end; the voxel game's warp start and end | 47 Hz under everything, a 2.4 s swell; a 52 Hz boom | a 47 Hz body and a 62 Hz boom (98 % under 250 Hz), a whoosh tearing up and away; the reverse and a boom out |
| ship_thruster_puff | the open-space thrust one-shots | breaths of gas, creaks | a nozzle's breath at 500 to 900 Hz and its knock |
| ship_door_open / close | the sandbox's ship door; the voxel game's sci-fi door | 0.47 s; 182 and 773 Hz, a hiss at 2.5 to 8 kHz | 0.65 s; a knock at 182 / 773 Hz, a pneumatic hiss, the leaf sliding; shut: 330 / 117 / 1013 Hz |
| ship_airlock_open / close | the sandbox's airlock | 299 + 1441 Hz; shut: 47 Hz and 264 Hz | the seal breaking at 1.4 kHz, a 300 Hz clank, its chirp; shut: a 47 Hz knock, 263 Hz ring, the seal biting |
| ship_beam_charge | the sandbox's teleporting loop; the voxel game's travel point | 64.5 + 328 Hz, a 16.7 Hz flutter; 187 to 445 Hz with a 14 Hz flutter | 64.5 + 328 Hz with the 16.7 Hz flutter (measured identical), a tone climbing 180 to 460 Hz fluttering at 14 Hz |
| ship_beam_out / in | the sandbox's teleport up / down | 94 Hz thud, a shimmer rising 2 to 4.8 kHz; 123 Hz, pitch rising 117 to 937 | a 94 Hz thud, a tone and noise sweeping up; in: a bright zap, a tone rising 120 to 940 Hz, a 123 Hz thud |
| ship_power_up / down | the sandbox's ship power-up and energy-out | 76 Hz rise, 20 Hz roughness; a fall 234 to 70 Hz | the contactor, the generator spinning up on 76 / 111 / 246 Hz, the lights' starters, a boot chime; down: a bang, 234 falling to 40 Hz |
| ship_ui_blip / select | the sandbox's nav select; the voxel game's click | a 2039 Hz blip | a 2039 Hz blip (measured identical); a two-blip choice |
| ship_ui_confirm | the sandbox's ship confirm | 1002 Hz; 1336 Hz beeps | 1002 Hz then 1330 Hz |
| ship_ui_deny | the sandbox's ship error; the voxel game's decline | two buzzy bursts at 2.9 to 3.3 kHz | two buzzy bursts at 2.7 to 2.9 kHz |
| ship_no_fuel | the sandbox's insufficient fuel; the open-space "insufficient fuel" | two buzzes falling 1.75 to 1.38 kHz | two buzzes falling 1.66 to 1.46 kHz |
| ship_computer_chatter | the sandbox's ship AI chatter; the open-space random computer layer | 57 ms blips near 2 kHz | runs of 40 to 65 ms square blips, 0.9 to 2.4 kHz |
| ship_fabricator | the sandbox's tech crafting; the voxel game's processing | a buzzy 3 kHz over 129 Hz with a 20 Hz pulse | a stepper buzzing through its steps, a servo, the fuser's fizz, a done blip |
| ship_shield_hit / down | the voxel game's shield hit; the open-space ship hit and shield down | 35 / 70 / 240 Hz, 0.37 s | 64 / 223 / 340 Hz, 0.45 s; down: a falling sweep and crackle (no system raises them yet) |

## The warnings

Layered the way the references do it: a tone by severity, the ship's voice, and the text on the helm and the tablet; one
alarm sounds at a time (the most severe); everything else ducks about 6 dB under it (in 10 ms, out over half a second),
the music a little too.

- **Caution** (`ship_caution`): a soft bell struck twice, falling 880 to 660 Hz. The reserve power you wake on: every 15 s;
  fuel low: every 45 s. The voice once.
- **Warning** (`ship_warning`): three fast two-tone chirps, 1.04 then 3.12 kHz ("bi-bip, bi-bip, bi-bip"; the voxel game's
  danger beep measures 1.03 / 3.12 kHz). A drive fault, a fuel leak: every 4 s, the voice 1.4 s in and every 16 s.
- **Critical** (`ship_klaxon`): a brassy horn whooping up from about 190 to 345 Hz and hanging (the voxel game's base alarm:
  170 rising to 350). A power failure, a hull breach: four klaxons 1.6 s apart, the voice, then the warning pulse every 4 s.
- **Cleared**: a rising two-note chime (660, 990 Hz) and the voice's "systems online".
- **Proximity** (`ship_proximity`): a 1.76 kHz ping, quickening from 1.2 s apart to 0.25 s as a crewmate drifts toward the
  tractor beam's reach.
- **The suit's** (`suit_chime`, `suit_empty`): a single high bell for the tank at half and every 4 s under a quarter; empty,
  two low falling tones (the voxel game's low energy: 445 to 375, 398 to 351 Hz; ours 445 to 375, 395 to 335).
- **The ship's voice** (`ship_voice_*`): a buzzy formant voice on one held pitch (205 Hz), a little gravel as through a
  speaker, each syllable shaped by the vowels of the warning's words in their rhythm ("power failure": ao, r, ei, yr), the
  last syllable falling. It reads as an announcement in the ship's tone; no word can be made out.

Wired: the breaker's fault (power failure), the coil's (drive fault), the fuel line's (fuel leak), the reserve power, fuel
low, a room aboard losing its seal (hull breach: no air, under the hull's roof, away from the airlocks), drifting from the
ship, the suit's air. Not wired, waiting for systems that make them: shields down / hit and hull damage (the sounds exist).

## The places' beds (one live synth, crossfading by place; `bed.cpp`)

- **The ship**: the air handlers (low air and a fan's band), the mains' hum (55 / 110 / 165 Hz) and the lights' buzz, the
  drive at the stern (panned to where it is, quieter far from it but always in the deck); on the reserve only the air;
  under way the roar and grain; jumping, a 64 Hz drone and a 785 Hz whine fluttering at 16.7 Hz (the sandbox's hyperspace
  loop measures 64 + 785 Hz, 16.7 Hz). Its creaks, thruster puffs under way and computer chatter come and go.
- **Out on the hull / open space**: everything through the suit (low-passed to about 220 Hz, quieter), a deep slow drone
  at 36 Hz, the star's hum (stronger nearer the star), the radio's faint static and now and then a burst of chatter.
- **A station**: its air and machines, a crowd's murmur on the concourse (three bands of noise in a syllable rhythm), the
  hangar's big hum; announcements (a three-tone chime and a voice lost in the hall), ships landing and lifting off in the
  hangar, the structure creaking.
- **Worlds by kind** (`worldSoundKind`: from a world's storms, lava, air, warmth and archetype, so a new world gets its
  kind's): airless (the Moon: your breath in the helmet, radio static, the ground's faint hum, all through the suit);
  dusty (Rust: a thin gusting wind, the dust's hiss, the dunes' slow drone, gusts lifting the dust); stormy (Thane: a hard
  gusting wind and its rumble; the lightning's thunder is the storm's own; the rock islands groaning, gas venting); volcanic
  (Brimstone: the lava's rumble and crackle, vents, far eruptions); frozen (a high wind, ice crystals hissing, ice
  cracking); toxic (a low wind, an oppressive drone, bubbling); lush (a soft wind, a light drone).

## The music off the home world (composed by the game; `music.cpp`)

How the references score places: the sandbox keeps a pool of long, slow pieces per kind of world (several minutes each,
dark and mellow, almost nothing over 2.5 kHz): the temperate worlds share warm, hopeful pieces by day and spacier ones by
night; the hot and alien kinds draw darker, bass-heavy ones (most of their energy under 250 Hz, droning); the cold ones
mid-register bells and pads; its airless moon has no music at all, only its own quiet. The open-space reference composes
its soundscapes from layers per context: space (arpeggios, synth pads, low atmospheres, interference), planets (guitar,
cello, piano, strings, music box, voice), with stings for a first station, a first warp, a new system.

Ours, as new moods the composer writes from the world's seed:
- **space**: slow (44 to 60 bpm), lydian / whole-tone / aeolian, long pad chords with a ninth, a low drone, an arpeggio in
  eighths that echoes into a wide, deep hall, long slow lines on choir and flute, a sparkle of bells (a new ambient composer).
- **station**: calmer but busy (84 to 96 bpm), marimba and kalimba over a soft shaker pulse.
- **ship**: homely and warm (60 to 70 bpm), piano, guitar, harp over strings in a small room.
- **worlds**: lush (kalimba, flute, harp, a light pulse), frozen (celesta and music box, wide hall), airless (sparse piano and
  choir over a drone; now and then space's own), dusty (guitar and flute, frame drum), volcanic (cello and horn over a low
  drone, phrygian), toxic (clarinet and tremolo, unsettled), stormy (strings and horn, brooding).

A change of place fades the piece out over three seconds and the new place's music begins a few seconds later.

## Hooks for the other work

- **Landing gear, ramp, lift** (the ship-parts kit, when merged): `ship_gear_down`, `ship_gear_up`, `ship_ramp_down`,
  `ship_ramp_up`, `ship_lift_up`, `ship_lift_down`, `ship_touchdown`, `ship_liftoff`, `ship_vent` are ready; the hull
  layer's landing (its deploy from 0 to 1) should play them as it starts each move.
- **The doorway's air curtain**: `ship_air_curtain`, for when the player crosses a doorway cell.
- **Screens in the world**: `ship_ui_blip` (a touch), `ship_ui_select`, `ship_ui_confirm`, `ship_ui_deny`, `ship_ui_open`,
  `ship_ui_close`, `ship_ui_switch` (a page), `ship_ui_type` (a key).
- **The station's hangar and traffic**: the bed already plays its murmur, machines and ships; real traffic events can play
  `ship_touchdown` / `ship_liftoff` / `ship_thruster_puff` where the ships are.
