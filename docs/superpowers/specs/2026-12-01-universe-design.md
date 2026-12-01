# The universe: an endless galaxy of star systems and planets (design)

Roadmap stages 4 (space that is full) and 8 (the trip to the centre). Research: docs/research/OPEN_SPACE_NOTES.md part 1
(how the open-space reference makes systems, skies, planets and its galaxy map; our Sky Kit proposal in 1.10),
CREATURES_AND_BOSSES_NOTES.md (the fragment trail), and the voxel space game's worlds (a handful of hand-tuned planets in
a few named systems; cube-shaped worlds, which we don't want).

## Intent

The owner: add "a universe and star systems and other planets like" the open-space reference and the voxel space game;
space today "looks empty", with "less color", and "I do not see other planets". They chose an **endless** galaxy like the
open-space reference. Planets keep the main world's smooth terrain with low-poly plants. The story runs to the centre of
the universe, where the last shard waits.

## What exists

The home system (data/space/bodies.json), six far stars in three rings with two to four worlds each
(gen/space_systems.cpp), each world a realm of its own with a fixed id (REALM_FAR0 + star × 8 + world), worlds generated
by gen/planet_gen.cpp from archetype cards, the nav table's system map (ui/nav_screen.cpp), the jump coil. Space draws a
star field and the one body under the ship. Realms are a std::map<int, World> saved in realm<N> folders, but multiplayer
packs a realm into 4 bits of a chunk key (net/client.cpp), so realms past 15 collide (a far world's chunks land on the
main world's) — fixed first.

## The galaxy

- **Addressing.** A disc 100,000 light-years across and 2,000 thick, cut into 100-light-year regions; each region holds 0
  to 4 systems by a density that rises toward the core and along four spiral arms. That's tens of millions of systems,
  effectively endless. A system's key is its region and index ("g<x>.<y>.<z>.<i>"); everything about it comes from that key
  and the world seed, made the moment it's looked at, never stored. A planet's key adds its index, a moon's its moon.
- **Realms on demand.** The first time anyone sets foot on a body (or docks at a station), it gets the next free realm id
  from 1000 up, kept in the world's save as a key → realm table and sent to guests. Only visited places are saved.
- **Home and the old far stars.** The home system sits out on the rim; the six far systems keep their keys and realms
  (saved worlds keep them) and become the stars nearest home, hand-made and tied to the first story steps.
- **Drives.** Jump range in light-years: the jump coil 100, then Mk 2 250, Mk 3 600, Mk 4 1,500. Star colours gate them
  as in the reference: amber anywhere, red needs Mk 2, green Mk 3, blue Mk 4, violet only through special drives; colours
  shift rarer toward the core. Black holes (one region in a few hundred) throw you about 2,000 light-years toward the
  core, with a fault on arrival. With the best drive and the holes, the centre is about 40 to 70 jumps from home.
- **The fragment trail.** The seven shard systems lie at fixed distances from the core along a seeded spiral path; each
  shows on the galaxy map as a signal once the shard before it is taken (their bosses and places from the creatures notes).
  The centre is its own place at the core.

## A system

- A star (its colour from the region and the odds), 2 to 6 planets placed round it 60 to 80 degrees apart and tilted up to
  30 degrees, so they're spread round the sky; 0 to 2 moons each; rings on 30%; an asteroid belt in half of them; a station
  in settled ones (most amber and red, fewer further in).
- Planet kinds from expanded archetypes, each a variation of the main world's smooth terrain with its own low-poly plants,
  colours, weather and life: lush, arid, frozen, ocean, volcanic, toxic, crystal, fungal, barren and dead, plus rare
  exotics. The star's colour and the planet's distance pick the odds and the danger tier.

## The sky is real (the owner, 2026-12-01)

"The sky is real, not just a fake planet ... none of it's faked: if there's a planet in the sky we see, that is a real planet
we can fly to and land on in our solar system." And skies "done like" the open-space reference's: atmospheric.

- One shared system model: the sun and every body's position over time in one frame, used by the sky from any world, the
  view from space, the nav map and the ship's travel. Nothing is drawn that isn't a body of the system, where it really is;
  drawn sizes follow the game-scaled distances and radii (nearer bodies loom; nothing cheats).
- Atmospheric skies on worlds with air (the day gradient by the sun's height, sunsets, horizon haze, bodies seen through
  the air by day and crisp at night); crisp skies in space and on airless worlds; atmosphere rims from space.
- Every body you can see is a place you can go: today by the ship's travel; free flight to it and landing on it are part of
  this design (they were deferred before; the real sky makes them the point).

## Space that is full (the Sky Kit, OPEN_SPACE_NOTES 1.10)

- Each system's own sky: a three-band gradient, a nebula cube generated on a worker when you arrive, its sun's colour as
  the light, a faint haze; ten palette sets by star colour (common and rare moods).
- Every planet and moon of the current system drawn as a lit globe: day and night sides, an atmosphere rim, clouds on worlds
  with air, rings, banded gas giants. Seen from space at 3 to 12 degrees so two or three are always in view, and from a
  planet's surface as discs with phases (a giant neighbour can fill a quarter of the sky).
- Asteroid fields of real blocks round the ship in orbit, and a ring belt where a body has rings.

## Everyone anywhere, at once (the owner, 2026-12-01)

"Each player [can] be anywhere in the universe and any / different planets, and our waystones and connected portals with
live windows will have to connect to different planets in real time too."

- **Many places live together.** The host keeps every place with a player in it loaded and running: one friend on a frozen
  moon three jumps out, another in the home system, a third aboard their ship. Each player is sent only their own place's
  chunks and what's around them. A place with nobody in it and no window looking into it sleeps and unloads after a while.
- **Wide realm ids everywhere.** Realm ids go to 32 bits in every message and cache: chunk keys, entity and block updates,
  portal links, waystone records, the guest's caches (today's 4-bit chunk key is the first fix).
- **Portals across planets.** A linked pair of portals may stand on different planets, or in different systems. The live
  window shows the far side in real time: the client holds a small area round the far portal (a few chunks, streamed like
  any other), drawn through the window, and walking through moves you there seamlessly as it does between worlds today.
  Portal links already carry each end's realm; they gain the far place's key so a far end that isn't loaded yet is loaded
  when a window or a traveller needs it.
- **Waystones across the universe.** An attuned waystone on any planet, moon or station joins the network; you travel to
  any you've attuned, wherever it is (the far place loaded as you arrive). How costly a long hop is is left to tuning.
- **Budgets.** Each window keeps its far area small (a few chunks round its far end) and pauses when no one is looking
  through it; a host shows how many places are live, and a server setting caps them.

## Getting around

- A galaxy map: the stars near you by colour, zooming out to regions and the core; where you've been, your route, the drive's
  reach, the fragment signals. Controller-first.
- The nav table and the helm's system map show the current system's bodies and station; you set a jump on the galaxy map.

## Non-goals here

The low-poly hulls and stations (their own plan), new creatures and bosses (stage 7). (Free flight within a system and
landing on what you see are now in scope: "The sky is real" above; they get their own step and plan.)

## Constraints

- Our own data and code; no names. Deterministic from the world seed and keys (host and guests agree with nothing sent but
  the realm table). Saved worlds keep the home system, the six far systems and their realms.
- Performance: systems generated on demand and cached; nebula cubes on a worker; bodies drawn as cheap spheres.

## Delivery, each step shown

1. Wide realm ids in multiplayer, many places live at once, galaxy addressing, systems made from keys, realms on demand;
   tests (two players on two planets of different systems at once, with chunks and entities kept apart).
2. The Sky Kit: each system's sky and nebula, every planet and moon as a lit globe with rings, from space and the ground.
3. The galaxy map and jumps by range and star colour; black holes.
4. Planet variety: the expanded kinds; asteroid fields and ring belts.
5. Portals and waystones across planets and systems, live windows included.
6. The fragment trail toward the centre.
