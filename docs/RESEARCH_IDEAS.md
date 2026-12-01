# Ideas for DokuQuest: a research report

*30 November 2026. A list of things DokuQuest could add or change, area by area.*

These ideas come from a study of how about a dozen other sandbox, farming, settlement and role-playing games handle
the same areas. Each idea was then checked against what DokuQuest already has. Everything is written as our own
feature, in our own words, with our own numbers. Nothing was copied: no code, data, text, art or geometry.

## How to read it

- Each area opens with **what we have now**, then the ideas, **best first**.
- Each idea says:
  - **You see:** what the player sees and does.
  - **How it works:** the rules and rough numbers, in enough detail to build.
  - **Ties in:** the systems we already have that it builds on.
  - **Size:** small (a day or two), medium (about a week), large (several weeks).
- All numbers are starting points, to be tuned in play.
- House rules hold throughout:
  - **No hunger.** Food heals and gives buffs. Nothing bad happens if you never eat.
  - **No phantoms.**
  - **Full controller support** on every new screen.
  - **New models in the low-poly style.**

The owner asked for extra depth on three subjects. They come first, as Part A, and carry the most detail. Part B
covers every other area. Part C is the top 15 across everything.

## Contents

- **Part A: the three deep dives**
  - A1. Townsfolk who live in their world
  - A2. Village buildings: assembled, furnished, varied
  - A3. Dungeons and puzzle-piece structures
- **Part B: every other area**
  - B1 RPG · B2 Farming · B3 Husbandry · B4 Bees · B5 Villagers and you · B6 Shops and money
  - B7 Reputation and factions · B8 Crafting and smithing · B9 Cooking · B10 Building and homes
  - B11 Exploration and collections · B12 Fishing · B13 Boats, ships and vehicles · B14 World events
  - B15 UI and quality of life · B16 Multiplayer
- **Part C: the top 15**

---

# Part A: the three deep dives

## A1. Townsfolk who live in their world

**What we have now.** Villagers find their own way round the village and open and shut doors behind them. They
sleep in their own beds and work their trade in the morning, doing real chores that fill the village stores. Each
trade's work shows round its workplace: the fisher's barrel, the cartographer's map, the librarian's book. They sit
on benches in the afternoon and gather in the square. They talk in groups, with speech bubbles, conversation threads,
feelings toward each other, and clans. They court, marry and raise children, who have lessons and then play. Once a
week they go to chapel. They wave and greet, and guards watch the gates and patrol. Their poses are sleep, sit, wave,
talk, work (hammer), read, folded arms, hoe and bow.

**What is missing.**
- A day that changes with the weather, the weekday and the season.
- Tables and meals.
- Using furniture as furniture: chairs, stools, the bar, the workbench, the loom, each with the right pose.
- Carrying things you can see, and handing them to each other.
- Music with an audience, and villagers who go shopping.
- Leisure that varies.
- Reacting to the player in more ways than a wave.

### A1.1 A day plan written as data (large; the foundation)

**You see:** each villager follows a believable day that changes with their trade, the weekday, the weather and the
season. The smith takes lunch at the inn. The farmer stays in and spins wool on a rainy day. When a storm rolls in,
everyone heads indoors. The rest day is for the square and the inn.

**How it works:**
- **Files.** Each trade has a day-plan file, for example `data/villager_days/smith.json`. A shared `common` plan
  covers what everyone does: sleep, meals, sheltering from weather, raids. Each trade's plan builds on it.
- **Activities.** A plan is a list of activities. Each one has:
  - a name;
  - a priority (higher wins);
  - a slot: 0 for the body, 1 for the hands, so a villager can hold a mug while sitting;
  - conditions;
  - a list of steps.
- **Conditions** (all must hold, unless the activity says "any"):
  - **Time window:** hours on the village clock; may wrap past midnight.
  - **Weekday:** a seven-day week, with five work days, one market day and one rest day.
  - **Weather:** clear, rain, storm or snow.
  - **Season and temperature:** temperature band from the biome and the season (when seasons are on).
  - **Festival today** (see B5.2).
  - **Place:** within N blocks of a named spot (home, workplace, inn, square, field).
  - **Body state:** holding a given item; sitting or not sitting.
  - **Sequence:** after a given activity finished.
  - **Chance:** a random roll.
  - **The player:** standing or friendship with the nearest player (for variants unlocked by hearts).
  - **Mood flag:** scared, angry or celebrating.
- **Steps:**
  - **go to:** a named spot, a use point of a kind (A1.2), or a random point in an area. Doors open and shut on the
    way, as now.
  - **use:** sit on, lie in, or work at a use point.
  - **pose:** play a pose for N seconds, or loop it.
  - **hold:** an item in the right hand, the left hand, or both arms.
  - **say:** a line of a kind (greet, idle, complain, goodbye, laugh).
  - **look at, turn, wait.**
  - **repeat:** jump back K steps, N to M times.
  - **pick one of:** a weighted list of activities.
  - **invite:** start an activity on one to six nearby villagers ("come and listen", "come and eat").
  - **dress:** swap a clothing piece (apron, coat, hood).
- **Choosing.** Every half second, a villager checks for activities with a higher priority than the one running in
  that slot. The highest one whose conditions hold takes over. A finished activity frees its slot.
- **Fallback order.** When several activities fit at the same priority: festival, then special date, then weather
  variant, then weekday variant, then season variant, then default. A plan only needs to write what differs, for
  example "smith, rainy day: stays in the forge".
- **Interruptions:**
  - **Hurt:** defend (guards) or flee (everyone else).
  - **Raid bell:** go home and bar the door (raids already exist).
  - **The player uses them:** they pause, face you and talk, then resume where they were.
- **When a village loads.** Villagers are not saved, and that stays: they appear when you come near. The plan is a
  pure function of the clock and the village's state. So each villager is placed at the step they would be at now,
  instead of walking out from home ("where would they be now").

**Ties in:** `sim/villager_ai.cpp` `brainInner` becomes the plan runner. The chores (`villager_chores`) and the job
work (`villager_jobs`) become activities. Because the plans are data, the owner can change a day without new code.

### A1.2 Use points: seats, beds, tables and stations (medium)

**You see:** villagers sit properly on chairs, stools and bar stools, two or three to a bench. They stand at a
workbench facing it. Nobody takes a seat someone else is in. When they get up, they step back before walking off.

**How it works:**
- **Use points.** Furniture blocks get use points in their data (`blocks.json` `"use": [...]`). Each point has an
  offset inside the block, a facing (relative to the block's turn), a kind (seat, bed, stand-at, kneel-at, lean) and
  a pose.

  | Furniture | Use points |
  |---|---|
  | Bench, two blocks | 2 seats |
  | Long bench, three blocks | 3 seats |
  | Chair | 1 seat |
  | Stool | 1 perch (no back) |
  | Bar stool | 1 high seat (feet on the rung) |
  | Table | up to 4 eat-at points, one per side; a side counts only where a seat stands next to it |
  | Bed | 1 lie |
  | Lectern | 1 stand-at |
  | Anvil | 1 stand-at, on the horn side |
  | Loom, spinning wheel | 1 seat |
  | Fence, wall | lean (anywhere along it) |

- **Turning.** Points turn with the block. Placed things already turn this way: `world/placement.h`
  `placeRecMatrix`.
- **Reserving.** A villager reserves a point when it picks it. The reservation holds for 20 s of walking and while
  the point is in use. Others pick another point. Points within 1.5 blocks of a door are never used, so nobody sits
  in a doorway.
- **Getting on and off.** Walk to the point's approach spot (one block in front of its facing), turn to the facing,
  then sit or lie with a 0.4 s blend. To leave: stand with a 0.4 s blend, then step back to the approach spot.
- **The player.** The player can already sit on furniture. If you sit in a reserved seat, the villager picks
  another and says one line ("Oh, that's my seat. Never mind.").

**Ties in:** furniture sitting, placed-thing records (`sim/chest_work`), and seated talk in `villager_social` (seated
villagers already talk with neighbours within 3.6 blocks).

### A1.3 Meals at tables (medium)

**You see:** at breakfast and supper, families sit down together at home. At midday the workers drift over to the
inn. A bowl or a plate appears in front of each person. They eat and talk, and leave the plates for whoever clears up.

**How it works:**
- **Three meals in the common plan:**
  - **Breakfast:** 07:00 to 08:00, at home.
  - **Lunch:** 12:30 to 13:30. At home for trades that work at home. For anyone working within 60 blocks of the inn,
    a 40% chance they go to the inn instead.
  - **Supper:** 18:30 to 19:30, at home.
  - **Rest day:** lunch at the inn, or a picnic on a blanket in the square.
- **A meal:**
  1. Reserve an eat-at point at a table that has a seat beside it, and sit.
  2. A place setting appears on the table in front of them: a bowl of stew, bread and cheese, a plate of fish, a
     mug. It comes from the village stores: bread if the baker baked today, fish if the fisher caught any. The stock
     goes down by one.
  3. Eat for 30 to 60 s, pausing to look at the person opposite. If others are at the table, they take turns
     talking (reuse the seated talk in `villager_social`).
  4. The dish turns into an empty plate left on the table. They stand and leave.
- **Clearing up.** At the inn the innkeeper clears, and at home the parent. They pick up empty plates within 10
  blocks, carry the stack (A1.4) to a barrel or sink, and the plates vanish there.
- **Empty stores.** They still sit and drink, and grumble ("Bread's gone again. The mill's been idle."). That is a
  hint at what the village needs, and it ties to trade requests and village projects (B5.3).
- **Not hunger.** Nobody suffers from missing a meal. Meals are village life on show, and they use up village stores.

**Ties in:** the village stores (`villageRec` "stock"), the hall and inn, food items, and things drawn lying on
tables (the work table and pile drawing).

### A1.4 Carrying things you can see, and handing them over (medium)

**You see:** the farmer walks to the mill with a sheaf on her shoulder. The miller carries a flour sack, the fisher a
basket of fish. The baker hands a loaf to the innkeeper. A child carries a bucket with both hands.

**How it works:**
- **Carry kinds, chosen by an item tag:**

  | Kind | Pose | Used for | Walk speed |
  |---|---|---|---|
  | Hand | one item held | tools, bottles | 100% |
  | Armful | both forearms forward, a small stack of up to 8 shown | logs, sheaves, bricks | 85% |
  | Shoulder | over the right shoulder, the left arm swings | sacks, single logs | 100% |
  | Bucket | arm straight down, leaning slightly away | buckets, pails | 100% |
  | Basket | basket on the hip, contents drawn inside | fish, eggs, berries | 100% |
  | Box | a crate held in front | crates | 80% |

  Children carry only hand and bucket loads.
- **Handing over:**
  1. Both walk to within 1.2 blocks and face each other.
  2. The giver holds out their arms (0.5 s). The item moves across (0.3 s).
  3. The receiver takes it, and their carry kind changes.
  4. Lines: "Here you are." / "Thanks." One hand-over in three turns into a short chat.
- **Chores.** When two people meet at the same place, chores that move stock between them use a hand-over instead
  of the item vanishing into the stores: farmer to miller, miller to baker, fisher to innkeeper, lumberjack to
  builder.

**Ties in:** `villager_chores` (`M.carry`, `heldItem`), held-item drawing, and the hands of the low-poly body.

### A1.5 Work at stations, for every trade (medium; mostly data)

**You see:** each trade works with its own tools at its own stations. Through the morning they move between two or
three stations, so a workshop looks alive.

**How it works:** a work cycle is a weighted list of stations. At each one the villager loops a pose for 20 to 60 s,
then picks another station (a different one, 70% of the time).

| Trade | Stations and poses | What shows |
|---|---|---|
| Smith | Forge: pumps the bellows (both arms push down, one-second cycle). Anvil: hammer up 0.35 s, down 0.15 s, tongs in the left hand, 3 to 6 blows, then turns the piece. Quench trough: bends and dips. Grindstone: turns the crank, holds the blade. Tool rack: hangs up a finished tool. | Glow, sparks on each blow, a puff of steam, tools appear on the rack |
| Farmer | Rows: hoes (exists), sows (a sweep of the arm), weeds (kneels and pulls), waters (can pours). Seed bin: scoops. Cart: loads an armful. | Crops tended, the cart filling |
| Baker | Kneading table: both hands push, 0.8 s cycle. Oven: slides the peel in and out. Shelf: sets out loaves. | Flour puffs, loaves appear as stock rises |
| Miller | Millstone hopper: pours in a sack. Sack pile: ties sacks. | Sacks pile up |
| Fisher | Jetty: casts and waits with the real float. Net rack: mends nets. Drying rack: hangs fish. | Fish appear on the rack |
| Shepherd | Pen: shears (exists). Hay rack: forks hay. Gate: opens and shuts it. | Wool in the stores, hay in the rack |
| Butcher | Block: chops with a cleaver. Smokehouse: hangs meat. | Meat on hooks |
| Weaver, tailor | Loom: seated, sends the shuttle across (one second). Spinning wheel: seated, foot on the treadle, hands drawing yarn. Mannequin: adjusts the clothes. | Cloth on the loom grows |
| Librarian | Desk: writes (the quill moves). Shelf: takes or returns a book. Lectern: reads (exists). | Books change places |
| Cleric | Brewing stand (exists). Altar: lights candles. Herb bench: grinds with mortar and pestle. | Candles lit |
| Carpenter, builder | Sawhorse: saws forward and back, 0.6 s. Plank pile: carries planks. Workbench: planes wood. | Shavings |
| Innkeeper | Bar: wipes the counter in circles; pours from the keg (mug held under the tap for 1.5 s). Tables: clears plates. Hearth: adds a log. | Mugs on the bar |
| Guard | Post: hands on the sword's pommel. Training dummy: a sequence of blows. Weapon rack: takes or returns a spear. | |
| Miner | Rock face: swings the pick (exists). Ore cart: pushes it. | |
| Jeweller | Bench: loupe to the eye, tiny taps. | |
| Lamplighter (new, towns) | Lamps: a pole up to each lamp at dusk and dawn (A1.9). | Lamps lit |
| Child | Lessons: sits cross-legged, raises a hand. Play: see A1.8. | |

**Ties in:** `villager_jobs` already shows each trade's work round its workplace, and the station blocks. New
stations come from A2.5.

### A1.6 Gathering spots and conversations (medium)

**You see:** villagers meet at the well, the fountain, the noticeboard, the inn's bar and under the big tree. Two or
three chat, nod and laugh. Someone passing joins them. Then they drift apart.

**How it works:**
- **Spots.** The village plan marks gathering spots: well, fountain, noticeboard, market cross, inn bar, bench
  rings, the village tree. Each has two to six standing points round it, facing the middle.
- **Joining.** A villager in free time who picks "socialise" goes to the spot with the most people already there.
  A spot with one to three people beats one that is empty or full. They take a point and join the talk there (our
  existing conversation threads), or start one when a second person arrives.
- **Body language while talking:**
  - The speaker gestures: one hand open, small arm movements every 2 to 3 s.
  - Listeners nod every 4 to 6 s.
  - They laugh at "joke" threads, cross their arms during "argue", and lean in (head forward about 10°) for
    "gossip".
- **Leaving.** After one to three threads, or when their plan needs them, they say goodbye and wave.
- **News.** Gossip at a spot can carry news from the world: a raid nearby, a named foe seen, the player's deeds
  (word travels, B7.1), a caravan on its way.

**Ties in:** `villager_social` (threads and feelings). This idea adds the places and the body language.

### A1.7 Music, gatherings and an audience (small to medium)

**You see:** in the evening a fiddler plays at the inn or in the square. People come over, sit or stand round, sway
or clap along, and applaud at the end. On festival days the whole square dances.

**How it works:**
- **The musician.** A new trade for towns. In villages, a member of the innkeeper's family plays. They play in the
  square from 16:00 to 17:30 on market and rest days, and at the inn from 19:00 to 21:30.
- **The audience.** When the musician starts, they invite up to six villagers within 24 blocks who are in free time.
  Listeners take standing points in a ring 3 to 5 blocks out, or nearby seats.
- **Listening poses:** sway (weight shifts every 2 s), tap a foot, clap on the beat, and applaud for 2 s when a tune
  ends. Our synth can report the beat.
- **The tune.** A short folk tune made by the synth in the village's style, played from the musician's spot.
- **The player.** You can tip the musician a coin (+1 friendship, B5.1). When you play one of our instruments,
  villagers within 16 blocks gather the same way.

**Ties in:** the instruments (`render/instruments`), the audio synth, and festivals (B5.2).

### A1.8 Households and families together (medium)

**You see:** a family walks to chapel together, the small child holding a parent's hand. Children play tag and
hide-and-seek between the houses. Grandparents sit on the porch. In the evening a couple shares their bench.

**How it works:**
- **Walking together.** Family members heading to the same place form a group. The leader finds the path and the
  others follow 1.2 blocks behind or to the side. A small child holds a parent's hand: a hand-to-hand attach point,
  the child's arm raised about 40°.
- **Play.** Children in free time pick a game:
  - **Tag:** one chases and the others run inside a 12-block area, arms out. A tag swaps the roles.
  - **Hide-and-seek:** the seeker faces a wall with hands over eyes for 10 s. Hiders go behind houses and barrels.
    The seeker walks to the hiding places.
  - **Hopscotch:** hops along a 4-block line.
  - **Feeding the birds:** scatters grain for the chickens or ducks.
  - At dusk a parent calls them home ("Supper!").
- **Couples** (from `villager_family`). In the evening they sit together on a bench or the porch. When their
  feeling for each other is above 90, the seated pose has one head resting on the other's shoulder.
- **Elders** sit on porch chairs, feed the birds, or whittle (a knife on a stick).
- **Chores at home, together.** One stirs the pot at the hearth, another sets the table, a child fetches water from
  the well (bucket carry).

**Ties in:** `villager_family` (couples, children, growing up), seats (A1.2), carrying (A1.4).

### A1.9 Weather, season and night (small to medium)

**You see:** rain clears the streets. People hurry home with an arm over their heads, or pull up their hoods. The
smith keeps working under the forge roof. In winter they wear coats and hats. At dusk the lamplighter lights the
street lamps. At night the guards carry torches and the shutters close.

**How it works:**
- **Rain and storms.** Every outdoor activity gets a shelter variant: hurry (walk speed 1.3 times, an arm over the
  head) to the nearest roofed place (home, workshop, inn, market roof). Work under a roof carries on. In snow they
  walk as normal, in winter clothes.
- **Clothes.** Each villager's look gets a temperature layer. Below 8 °C (from biome and season) they wear a coat,
  cloak or hat; in hot lands, a sun hat. Coats are painted onto the skin, or drawn as low-poly shells over the body.
  They change at home in the morning (a dress step).
- **Lamps.** In towns the lamplighter, in villages a guard, walks the street-lamp route at dusk. Lamp blocks get an
  unlit state, and each lamp lights as the pole touches it (a one-second pose). At dawn they put them out.
- **Night:**
  - Guards on watch hold a torch (a torch-hold pose), with real light from the torch, as the player's already gives.
  - Doors are shut and barred. A barred door opens only for its household and the guards, or for you once you are
    Trusted.
- **Shutters.** A new shutter block with open and closed states. Villagers close their own at night and in storms.

**Ties in:** `sim/weather.h` (rain, storms, snow, temperature by biome and season), held-torch light (exists for
the player), the villager look.

### A1.10 Townsfolk and you (medium)

**You see:** villagers notice you. They look at you as you pass and greet you by name once they know you. On a
narrow path they step aside. They back away if you wave a sword about, ask you to leave their house at night, cheer
when you come back from beating a great foe, and ask you small favours.

**How it works:**
- **Noticing.** Within 10 blocks, inside their view (a 120° cone, with a clear line of sight), their head turns to
  follow you. Limits: 70° side to side, 30° up and down, eased over 0.3 s. Our faces already blink, and the eyes
  follow too. They stop after 6 s, unless you are talking to them or within 3 blocks.
- **Greeting.** At most once per villager every 15 game minutes, when you are within 6 blocks and they are facing
  you: a wave and a line that fits their standing, their friendship with you and the time of day.
  - Stranger: a nod.
  - Friend: "Morning, <name>!"
  - Hero: "<your title>! Good to see you."
- **Making way.** If you stand in their path for 1.5 s, they step to a free cell beside you and say "Pardon." After
  three times in a minute: "You're in the way, you know."
- **Reactions:**

  | What you do | What they do | Effect |
  |---|---|---|
  | Draw a weapon or aim a bow within 6 blocks | Hands up, back away 3 blocks: "Put that away!" | none, unless you hit someone |
  | Walk into a home that isn't yours, and you aren't Trusted | By day: "Can I help you?" At night: "Out! Now!" | at night, −1 standing after 20 s |
  | Sleep in a villager's bed | They wake you when they come home: "That's my bed!" | −2 standing |
  | Break a village block | theft rules (exist) | as now |
  | Come back after beating a boss or a named foe | The first to see you calls it out, and everyone within 16 blocks cheers (both arms up for 1 s) | none |
  | Carry a big catch, a rare animal on a lead, a dragon egg | A comment: "Look at the size of that fish!" | none |
  | Stand hurt below 30% health near a Friend or better | They offer a bandage, once a day | heal 4 |
  | Stand in the rain with no hood | "You'll catch your death out here." | none |
  | Hit a villager by accident | the warning and the sword (exist) | as now |

- **Favours** (Friend standing, or 4 hearts, B5.1). Ask a villager to:
  - water your crops for a day (farmer);
  - feed your animals (rancher);
  - repair a tool (smith; costs coins, ready next morning);
  - cook you a dish (innkeeper or baker);
  - guard your house tonight (a guard stands at your door);
  - take a message to another village.

  Each villager does one favour every three days. A favour costs no standing, but a tip is expected, and tipping
  adds friendship.

**Ties in:** the talk screen (`villager_quests`), standing, friendship (B5.1), theft (`village_theft`), deeds.

### A1.11 Villagers who go shopping (small to medium)

**You see:** villagers browse the stalls and shops. They look over the wares, pick something up and turn it over,
and sometimes buy it at the counter.

**How it works:**
- **When.** On market and rest days, and in 15% of free time on other days.
- **Browsing.** They visit one to four display spots (stall counters, shelves, mannequins) in a shop or the market.
  At each one:
  - they look for 6 to 20 s, with small turns of the head;
  - half the time they pick the item up and hold it for 2 s, then put it back or keep it;
  - after the n-th spot there is a 1 in (5 − n) chance they stop browsing.
- **Paying.** If they kept anything, they walk to the counter or cash box, pay (a coin pose) and leave. The item
  comes out of the stall's stock, so the village stores move.
- **Your stall.** When the stall is yours (B6.3), what they buy is your sale.

**Ties in:** shop stock, market days, your own stall (B6.3).

### A1.12 Leisure that varies (small)

**You see:** in their free time villagers do different things. They read on a bench, fish off the jetty, lie on the
grass watching the clouds, throw pebbles into the pond, play a board game at the inn, spar at the training post,
tend flowers, or sit by the water.

**How it works:**
- **Five kinds of leisure:**
  - **Company:** chat, the inn, games.
  - **Rest:** a bench, cloud watching, a nap in the shade.
  - **Activity:** a jog, a swim in summer, sparring.
  - **Beauty:** a stroll in the garden, flowers, sitting by the water, looking at statues (yours too, once you are a
    Hero).
  - **Fun:** music, games, a kite on windy days.
- **Favourites.** Each villager has one or two favourite kinds, from their seed.
- **Freshness.** Each kind has a freshness from 0 to 1. Doing it takes 0.3 off; it comes back at 0.1 an hour.
- **Choosing.** Weight = base × (2 if a favourite, else 1) × freshness.
- **No penalty.** A stale kind only steers choice toward variety. Nothing bad happens.
- **Places.** The spots come from the village plan: pond, garden, jetty, training post, the inn's games table.

**Ties in:** the "pick one of" step in day plans (A1.1), village plan markers (A2.11).

### A1.13 The poses and animations needed (reference for A1.2 to A1.12)

The body is shared by players and villagers (`render/char_anim`). A pose is a set of joint angles over time, with
optional props attached to the right hand, left hand, both hands, the hip or the shoulder. Blend 0.25 to 0.4 s
between poses. Seated poses lower the body's root to the use point's seat height.

**Already there:** sleep, sit, wave, talk, work (hammer), read, folded arms, hoe, bow.

| Group | New poses (duration or loop) | Props |
|---|---|---|
| Sitting | Chair: upright, hands on thighs (still). Perch on a stool: leaning forward, forearms on knees. High stool: feet on the rung. Cross-legged on the ground. Lying back, hands behind the head (cloud watching). Head on a partner's shoulder (couples). | |
| Eating, drinking | Eat seated: spoon from dish to mouth, 1.6 s cycle, pauses of 1 to 3 s. Drink seated and standing: mug to mouth 0.8 s, hold 0.6 s, lower 0.6 s. | spoon, bowl, mug |
| Talking | Gesture: one hand open, small arcs every 2 to 3 s. Nod. Shake the head. Shrug. Laugh: shoulders bounce for 0.8 s. Point. Hands on hips. Scratch the head. Yawn and stretch. Lean in (gossip). | |
| Audience | Clap, about 2 claps a second, standing and seated. Cheer: both arms up for 1 s. Sway: weight shifts every 2 s. Tap a foot. | |
| Fear, weather | Hands raised. Cower: crouch, arms over the head. Arm over the head while hurrying through rain. | |
| Carrying (walk variants) | Armful, shoulder, bucket, basket on the hip, box. Give and take: arms out for 0.5 s. Holding hands: the child's arm raised to the parent's hand. | the carried item |
| Kitchen and home | Knead: both hands push, 0.8 s. Stir a pot: forearm circles. Chop with a cleaver. Wipe a counter: circles. Sweep: broom arcs. Clear plates: stack in the arms. | spoon, cleaver, cloth, broom |
| Workshop | Saw: forward and back, 0.6 s. Plane wood. Pound with mortar and pestle. Sew. Spinning wheel: foot and hand. Loom: shuttle across, 1 s. Write with a quill. Pump bellows. Quench dip. Grind at the wheel. Hammer with tongs in the other hand. | saw, plane, pestle, needle, quill, tongs |
| Outdoors | Scatter seed. Weed: kneel and pull. Pour a watering can. Fork hay. Cast and reel a rod. Mend a net. Hang an item on a rack. Pour a sack. Tie a sack. Light a lamp with a pole. Hold a torch. Lean on a wall or fence. Kneel (garden, prayer). | can, fork, rod, pole, torch |
| Music | Fiddle, lute, drum. | instrument |
| Play | Tag run with arms out. Count at a wall, hands over the eyes. Hop. Throw a pebble. Hold a kite string. | pebble, kite |

### A1.14 Keeping it light enough to run (small)

- **Detail by distance.** Within 48 blocks of a player, villagers run in full. From 48 blocks out to the edge where
  a village unloads (village radius + 110 blocks), they run coarsely: they jump between the ends of their
  activities, with no path walking and no talk lines.
- **Path budget.** At most six path searches per tick per village; the rest wait their turn.
- **Placing on load.** Villagers appear at their current step when a village loads (A1.1).
- **Doorways.** Use points within 1.5 blocks of a door are never used. An idle villager standing in a doorway for
  3 s steps out of it.

---

## A2. Village buildings: assembled, furnished, varied

**What we have now.** Villages are put together jigsaw-fashion from pieces. A town centre comes first, streets grow
from its street joints, and houses go on the building joints. Each piece is turned to fit and must not overlap,
within a depth and a distance from the centre. Streets follow the land. Other pieces stand level, with the ground
levelled under them. There are 34 style folders, from plains, desert and snowy to Tudor, Swiss, Scandinavian,
Japanese, Polish and Iberian. Our own hall (with the elder, the inn and the quest board's keepers) and windmill join the
streets like any house. Cities get walls, town styles a market round the square, and there is a mill lift. **Each
house piece's interior is fixed inside the piece.** Code that furnishes rooms already exists for crypts, mines,
fortresses and strongholds.

### A2.1 A full kit for every style (small to medium; mostly data)

**You see:** every style of village has the same range of places. There is always somewhere to eat, work, trade,
worship, gather and keep animals, so the townsfolk (A1) always find the spots their day needs.

**How it works:**
- **The list.** Every style must cover these kinds of piece:
  - houses: small (1 bed), medium (2 or 3 beds) and large (4 or more);
  - a workshop for each trade (A2.5);
  - an inn or hall, and a chapel or shrine;
  - a market with stalls;
  - a well, and gathering spots (a bench ring, a fountain, or a big tree);
  - lamp posts, and a guard post or tower;
  - pens and a barn, fields, gardens;
  - a jetty (by water) and a bridge (by a river);
  - a noticeboard, and street ends.
- **Gaps.** A style missing a kind borrows a neutral piece, redone in its own materials (A2.7).
- **The check.** A tool lists what each style still lacks.

### A2.2 Village types and quotas (small)

**You see:** villages differ in character. A farming village is all fields and barns. A fishing village has jetties
and drying racks. A mining village sits by a hill with a mine head. There are market towns, a village round a great
chapel, and garrison towns full of towers.

**How it works:**
- **The type.** Each village rolls a type from its seed, weighted by the land: fishing near water, mining near
  mountains.
- **Quotas.** The type sets the weights of the pieces and a minimum and maximum count for each kind:

  | Type | Quotas |
  |---|---|
  | Farming | farms 3 to 5, barns 1 or 2, houses 4 to 8, no tower |
  | Fishing | jetties 2 or 3, drying racks 2, a boat shed |
  | Mining | a mine head (always), an ore yard, smithies 1 or 2 |
  | Market | market stalls 6 to 10, an inn, a merchant's house |
  | Chapel | a large chapel (always), a cloister garden |
  | Garrison | towers 2 to 4, a barracks, walls |

- **Trades and trade.** The village's mix of trades follows its type. So do its shop stock and its trade wants
  (regional prices, B6.1).

**Ties in:** the jigsaw village (`gen/structures_jigsaw_village.cpp`), the trades in `data/villagers.json`.

### A2.3 Houses put together from parts (large)

**You see:** no two houses are alike. One style gives houses of different shapes, sizes, roofs, porches and
chimneys.

**How it works:**
- **The floor plan.** A house is a plan of one to four room cells, each 5×5 or 7×5 blocks. Shapes: one cell, two in a
  line, an L, a T, or a square of four. It has one or two storeys (towns more often two or three), and sometimes a
  cellar.
- **The part sets.** Each style supplies:
  - wall segments: plain, window, door, half-timbered, and so on;
  - corners, floors and stairs;
  - roof parts for each roof shape it uses: gable, hip, lean-to, flat with a parapet (desert), thatch, steep (snow);
  - roof trims and a chimney;
  - a porch, a balcony, an outside stair, dormers, shutters, window boxes, and a sign bracket for shops.
- **Putting it together:**
  1. Pick a plan.
  2. Put walls round each cell, with a doorway in each inner wall between cells.
  3. Put the front door on the side facing the street joint.
  4. Fit one roof over the whole footprint: the ridge runs along the long side, and an L-plan makes a valley.
  5. Roll the extras: a porch (40%), a chimney when the plan has a hearth, a balcony on two storeys (25%).
- **Rules:**
  - every room has at least one window;
  - no door opens into a wall;
  - stairs have 3 blocks of headroom;
  - a roof never covers the windows of the storey above;
  - every bed can be reached from the front door (check with the pathfinder, as the hero's-house site check does).
- **The pool.** Imported and hand-made pieces stay. Houses built from parts join the pool, half and half to start.

**Ties in:** the piece format and joints (`gen/village_pieces.h`). The builders who raise new houses over several
days can use the same part sets, so a village's new houses match its old ones.

### A2.4 Furnishing markers (medium)

**You see:** houses are furnished differently each time, and to suit who lives there. A big family has bunk beds and
a long table. The elder has bookshelves. The fisher's house has nets on the wall.

**How it works:**
- **Markers instead of furniture.** Pieces, and rooms built from parts, carry furnishing markers: invisible blocks,
  like the existing joint and villager markers. Each marker has a kind:
  - bed spot;
  - table spot, with 2 to 4 seat spots;
  - hearth spot;
  - wall spot: a shelf, a painting, a map, a banner, a tool rack, nets;
  - corner spot: a barrel, a crate, a plant pot, a broom;
  - window spot: a flower pot or a candle;
  - rug, job, chest and ceiling spots (a lantern, hanging herbs).
- **Filling them.** When the village is made, each marker picks from a set chosen by:
  - the household: trade, family size, and a wealth tier from 1 to 3 (from the village's tier and the house size);
  - the style's materials;
  - a seeded roll.
- **The sets:**

  | Set | Furniture |
  |---|---|
  | Poor | straw bed, stool, crate |
  | Plain | bed, table, two chairs, a chest |
  | Comfortable | bed with a chest at its foot, table with four chairs, a cupboard, a rug, paintings |
  | Rich | the comfortable set, plus a bookshelf, an armour stand, a carpet, a chandelier |

- **Rules:**
  - keep a clear walkway one block wide from the door to every bed, table and job spot (check after placing, and
    take out whatever blocks it);
  - nothing in front of a window or within one block of a door;
  - at least one light in every room, and at most one for every 25 floor cells.
- **A lived-in look:**
  - 30% of tables are set, with plates and a jug;
  - shelves hold things: jars, books;
  - workshops have work in progress: a sword on the anvil, dough on the table, half-woven cloth on the loom.

**Ties in:** the furnished-room rules in `gen/proc_rooms.cpp` (furniture against walls, a walkway kept clear), and
the village record of beds and job blocks that the living village reads.

### A2.5 Workshops furnished for each trade (medium; data)

**You see:** you can tell whose workshop it is from the doorway.

**How it works:** each trade has stations it must have, props it may have, and a yard. Every station has a work use
point (A1.2), so the trade's work cycle (A1.5) uses it.

| Trade | Must have | May have | Yard |
|---|---|---|---|
| Smith | forge with bellows, anvil, quench trough, grindstone | tool rack with tools, weapon rack, armour stand with a piece on it, ingot pile, charcoal pile, tongs hanging, an apron on a peg | woodpile, a cart of ore |
| Farmer, rancher | feed troughs with feed in them, hay bales and a hay rack, seed sacks | baskets of crops, hoe and scythe on the wall, a milk churn, nest boxes | pens with a gate, a scarecrow, a compost heap, a cart |
| Fisher | drying racks with fish, net rack, barrels of fish | rod rack, bait bucket, smokehouse | a boat at the jetty |
| Baker | oven, kneading table with dough | flour sacks, bread shelves (filled from stock) | firewood stack |
| Miller | millstone (exists) | sack piles | a hand cart |
| Innkeeper | bar with kegs and mugs, 4 to 6 tables with chairs, hearth with a spit | noticeboard, rentable rooms upstairs (B5.8), a cellar of barrels | a hitching rail and trough for horses |
| Librarian, cartographer | shelves, desk with quill, lectern | map table, globe | |
| Cleric | pews (exist), altar with candles, banners (exist) | font | a small graveyard |
| Weaver, tailor | loom (exists), spinning wheel (new) | mannequins in clothes, bolts of cloth, dye vats | |
| Leatherworker | sealed barrels (exist), hide frames with hides | a scraping beam | |
| Butcher | chopping block with cleaver, meat hooks | smoker | |
| Herbalist | herbs drying from the ceiling, mortar | brewing stand, jars | herb garden |
| Carpenter, builder | sawhorse, workbench | plank piles, lumber rack | timber stack |
| Guard post | weapon rack, training dummy | armour stands, bunks | |
| Jeweller | bench with loupe | display case, a small safe | |

**Ties in:** the station blocks, the weapon rack (`sim/weapon_rack`), troughs (`sim/trough.h`), piles
(`sim/piles.h`), sealed barrels (`sim/barrel.h`), the loom.

### A2.6 Rooms tiled from small pieces (medium)

**You see:** two inns of the same style still feel different inside.

**How it works:**
- **A grid of tiles.** Large rooms (the inn hall, the chapel, a market hall, and dungeon rooms in A3) are a grid of
  floor tiles, for example 3×3 tiles of 3×3 blocks each.
- **Variants by place.** Each tile has variants for where it sits: corner, side or middle, with 6 to 12 of each. A
  corner might be a fireplace, a stair, a cupboard or a stack of barrels. A middle might be a table group, a pillar,
  or a rug with a chair.
- **Fitting.** Each tile is picked and turned to face the middle of the room. Door tiles go on the sides where the
  room joins others.
- **Rules.** At most one hearth per room, and at least one light tile for every nine tiles.

**Ties in:** dungeon rooms use the same approach (A3.4).

### A2.7 Variety without new pieces (small)

**You see:** villages of the same style still look like different places.

**How it works:**
- **Local stone and wood.** A piece's stone and wood swap for the land's own: andesite or granite in a mountain
  village, birch planks in a birch forest. The Labyrinth already builds in the stone of the land.
- **Paint.** Doors, shutters and window boxes take one of four style colours per house (painted planks exist).
- **Mirroring.** Pieces may be mirrored left to right as well as turned. Check doors and stairs still face the right
  way.
- **Age and wealth.** A weathering pass turns 5 to 15% of stone mossy or cracked. On poor houses, 10% of planks are
  darker and older. Abandoned houses get broken panes.
- **Yards.** A seeded pass round each house adds a flower bed, a bench by the door, a woodpile, a water butt (a
  barrel), a washing line between two posts, a cat on the step, or a cart.
- **Village colour.** Each village has a banner colour, used on its hall, its gates and its market awnings.

### A2.8 Following the land (medium)

**You see:** villages hug the hills. Houses stand on stone footings, or on stilts on their low side, with steps up
to the door. Gardens are terraced with low walls. A bridge carries the street over a stream, and steps take it up
where it gets steep.

**How it works:**
- **Rigid and flexible pieces.** Houses are rigid: their floor stays level. Streets, fields and gardens are flexible
  and follow the land, as now.
- **Under a rigid piece:**
  - ground up to 3 blocks below the floor on the low side: a skirt of the style's stone down to the ground;
  - 4 to 8 blocks below: timber posts every 3 blocks with diagonal braces, and a stair from the street to the door;
  - more than 8: reject the spot and try another piece, or leave the joint empty.
- **On the high side.** Cut into the slope by up to 3 blocks, held back by a dry-stone wall. If it would need more,
  reject the spot.
- **Split levels.** A two-storey house on a slope may put its door on the upper floor, facing the upper street.
- **Steep streets.** A dirt road climbs at most 1 block for every 3 along. Steeper sections become steps. A street 3
  wide keeps a slope beside its steps for carts. Hairpin turns are allowed where the slope goes on.
- **Water.** A street crossing a stream 2 or more wide gets a bridge piece: planks on posts in villages, a stone
  arch in towns. A village by a lake puts jetties at the ends of its shore streets.
- **Smooth land.** All of this works on Smooth land. Villages stay blocks, and their ground is already part of the
  land; the land's slope meets the foundations.

### A2.9 Streets and the spaces between houses (small)

**You see:** the streets have an order to them, and the furniture of a real place.

**How it works:**
- **A hierarchy of ways.** Main streets are 3 to 5 wide (paved in towns, worn ground in villages). Lanes are 2 wide,
  and footpaths 1 wide, out to back doors and gardens.
- **Street furniture:**
  - a lamp post every 10 to 14 blocks along main streets, on alternating sides;
  - benches at junctions, facing the street;
  - a noticeboard in the square;
  - in villages without running water, a well for every 40 blocks of street;
  - a water trough for horses at the town gate;
  - signposts at the village's edge, naming the next village and how far it is (ties to the roads between
    villages).
- **Plots.** Houses stand back 1 to 3 blocks behind a front garden and a fence in the style. Gardens share the back
  yards.

### A2.10 Villages that grow and improve (medium)

**You see:** a village you look after gets bigger and better. Grown-up children get houses of their own. Once the
market hall is built, thatch gives way to tiles. The palisade becomes a stone wall.

**How it works:**
- **Growth.** Every 7 to 10 days, while the conditions hold, something grows. A grown child with no house (from
  `villager_family`) gets a new house from parts (A2.3), raised by the builders on the next free street joint.
- **Upgrades.** Village projects (B5.3) unlock them: thatch roofs swap for tiles, the hall gets another storey, the
  wall is rebuilt in stone.
- **Neglect.** After lost raids or no trade, a house may fall empty and decay (broken windows, cobwebs) until a
  newcomer moves in (B5.4).

**Ties in:** the house builder (`setHouseBuilder`), the `homeBuilt` records, the hero's house.

### A2.11 Tools for making pieces (small to medium)

- **Marker blocks** (creative only):
  - connector (name, what it accepts, facing);
  - furnishing marker (kind);
  - use point (kind, facing);
  - gathering spot;
  - villager and animal spawn (exist);
  - loot spot (A3.11), trap spot, encounter spot.
- **Saving pieces.** A command saves a selected box as a piece file, markers and all: the existing village-builder
  tool, but in the game.
- **The check.** Build 100 seeded villages of a style without a window and report:
  - overlapping pieces;
  - doors and beds that can't be reached;
  - use points that are blocked;
  - rooms with no light;
  - parts left floating;
  - piece counts that break the quotas.

  The structure tests (`tools/test_structures.cpp`) can run it.

---

## A3. Dungeons and puzzle-piece structures

**What we have now.**
- **Dungeons** under ruined shrines: crypts, spider nests and hollows. Rooms and corridors sit on a 4×4 grid, with
  cages, libraries, chests (some with teeth) and a keeper's hall. You go down a stair in the shrine's well.
- **The Labyrinth:** a true maze two or three levels deep, with stairs, a drop, themed rooms, something in every dead
  end, and the Minotaur's great hall. It is built in the stone of the land.
- **Others:** mineshafts with an older second level, the Nether fortress keep, strongholds, ancient cities, a buried
  wayvault (three rooms, a lever, an iron door).
- **Systems:** code that furnishes rooms, keepers that wake and are then cleared for good, spike traps, motion
  sensors, redstone, and moving structures (hinges, sliders, lifts).

**What is missing.**
- A general, data-driven way to build new dungeons from hand-made pieces. The village jigsaw does this for villages,
  not for dungeons.
- Rooms that vary inside.
- Keys and locks.
- Encounters that unfold.
- Traps and puzzles designed into the route.
- Loot that rises with depth, by design.
- A route that leads somewhere: a quiet room before the boss, and a shortcut back out.

### A3.1 The piece kit (large; the foundation)

**You see:** many kinds of dungeon (bandit hideouts, flooded cisterns, dwarf halls, rift laboratories, sunken
temples), each built from a kit of hand-made pieces. The owner can add a dungeon by building pieces instead of
writing code.

**How it works:** a dungeon kit file (`data/dungeons/<kit>.json`) lists:
- **Pieces.** Each is a saved box of blocks with:
  - a code and a weight (its chance);
  - a minimum and a maximum count;
  - a group with a cap: at most 1 kitchen, at most 4 barracks;
  - which turns it allows (four quarter turns; mirroring optional);
  - a depth band: allowed only from graph depth N onward (A3.7);
  - tags: room, corridor, stair, end, entrance, boss, prep.
- **Connectors** inside each piece. Each is a marker at a doorway cell with:
  - a facing: north, east, south, west, up or down;
  - a size: a 1×2 door, a 3×3 arch, a 2×3 passage;
  - a name, such as "corridor", "hall", "stair-down" or "water";
  - a list of names it accepts, with wildcards: "corridor*", "*".

  Two connectors join only when they face each other, have the same size, and each accepts the other's name (or one
  of them takes anything).
- **Rules for the whole dungeon:**
  - a minimum and maximum number of pieces (for example, 12 to 30);
  - required pieces: one entrance, one prep room, one boss room;
  - a depth range below the surface;
  - the land it needs: flat, hillside, underwater, the Nether;
  - a stone palette (A3.5);
  - connectors that must end closed (no "hall" doorway left open);
  - connectors that must not be blocked.

**Ties in:** the same marker and piece tools as A2.11. The village jigsaw's code for joining and turning pieces can
be shared.

### A3.2 How it is put together: the build loop (part of A3.1)

The whole plan comes from the region's seed, so the same seed gives the same dungeon.

1. **Start.** Place the entrance (a surface piece or a start room) at the chosen spot, with a random turn. Its
   connectors go on the open list.
2. **Take a connector.** Take the first open connector. Taking them in order of arrival (breadth first) gives bushy
   dungeons; taking the newest (depth first) gives long ones. That is a kit setting.
3. **Shortlist.** List the pieces that have a connector able to join it, that are still under their count and group
   caps, and that are allowed at this depth. Pick one by weight.
4. **Fit it.** Try its turns, starting from a random one, until one of its connectors fits. Work out where its box
   would sit so the two connectors meet face to face.
5. **Check it.** Reject the placement if the box overlaps a placed piece or another structure (a one-block gap can be
   required), leaves the world's band, or would block a connector that must stay open (look two cells beyond each of
   the new piece's connectors). Then try the next turn, and then the next candidate.
6. **Place it.** Add its other connectors to the open list and count it. If nothing fits, set the connector aside
   to be capped (A3.3).
7. **Stop** when the open list is empty, the maximum count is reached, or after 12 × (minimum count) tries.
8. **Retry if short.** If fewer than the minimum pieces were placed, or a required piece (boss, prep) is missing,
   start again with the next seed, up to four times. Then give up on this spot.
9. **Finish.** Cap every connector still open (A3.3). Then run the dressing passes: furnishing (A2.4), loot
   (A3.11), traps (A3.9) and encounters (A3.8).

**Plan first, build after.** The plan is a pure function of the seed and the region, as the Labyrinth's is, so
chunks can be drawn from it in any order. This is DokuQuest's way already.

### A3.3 Dead ends and caps (small)

**You see:** a dungeon's loose ends look like part of the place, not cut-off holes.

**How it works:**
- **Caps.** Every connector left open gets an end cap that fits its size and name:
  - a wall with a sealed doorway (plain);
  - a rubble fall you can dig through (it rewards digging);
  - a small closet: a reward cap, with a 30% chance of a chest or urn;
  - a collapsed tunnel with ore showing where the diggers stopped (mines);
  - a flooded passage (water connectors);
  - a barred grate looking into darkness (just atmosphere).
- **Loot.** Reward caps count toward the loot budget (A3.11).
- **Loops.** When two open connectors face each other within 4 cells, join them with a short corridor instead of
  capping both. That makes loops and fewer dead ends, like the Labyrinth's braiding, but for pieces.

### A3.4 Rooms built from tiles (medium)

**You see:** the same kind of room never looks quite the same twice.

**How it works:**
- **A room that builds itself.** A big room piece can be a small generator of its own: a grid of 3×3-block tiles,
  with corner, side and middle variants (as in A2.6), and door tiles where it joins the rest. Nine tiles with ten
  variants each give thousands of looks for one kind of room.
- **Themes by kit:**

  | Room | Corners | Sides | Middles |
  |---|---|---|---|
  | Kitchen | hearth | pantry | table |
  | Barracks | weapon racks | bunks | |
  | Library | | shelves | reading tables |
  | Crypt | | niches | sarcophagi |

  Workshops, storerooms and shrines get themes of their own.

### A3.5 The way in, and fitting the world (medium)

**You see:** a dungeon looks as if it belongs where it is: built of the local stone, entered from a ruin, a well or a
cave mouth, and free of stray caves and pools cutting through it.

**How it works:**
- **Entrances.** A surface piece (a ruin, a well, a cave mouth, a trapdoor in a ruined hut), then a shaft or stair
  down: a stack of shaft pieces, each 4 to 6 high, until the dungeon's depth, then the start room.
- **Depth and land.** Each kit has a depth band (for example, 12 to 30 blocks below the surface) and a land check:
  flat ground for a ruined fort on top, a cliff for an entrance in the cliff face.
- **Local stone.** The kit's stone and brick swap for the land's, as the Labyrinth's do, and its soil for the land's
  soil.
- **Keeping the world out.** Natural caves, ravines, ore blobs, water and lava pools, and cave decorations don't
  form inside a dungeon's boxes: the plan gives those generators a mask. Dungeon walls also stop caves being carved
  through them.
- **Spacing.** Kits keep a minimum distance from each other and from villages, for example 600 blocks for big ones.

### A3.6 Room types (reference for kit makers)

| Room | What it is for | Typical contents | Connectors |
|---|---|---|---|
| Entrance hall | the first room; later, the respawn point and the shortcut's end | a dungeon marker, torches, a warning sign | 2 to 3 |
| Corridor | joins rooms: straight, turn, T, crossing, stairs up and down, a bridge over a chasm | lights, rubble, a trap now and then | 2 to 4 |
| Guard room | the first fight | a table with cards, a weapon rack, 2 or 3 guards | 2 |
| Barracks | a big fight, or sleeping foes to creep past (A3.8) | bunks, chests | 1 to 2 |
| Storeroom | minor loot | crates, barrels, sacks, breakables | 1 |
| Kitchen | atmosphere, a minor reward | hearth, food, pots | 1 to 2 |
| Library | lore and puzzle hints | shelves, desk, lore pages | 1 to 2 |
| Shrine | a buff or a choice | altar, candles, a blessing for 10 minutes for an offering | 1 |
| Crypt | the restless dead | niches, sarcophagi | 2 |
| Cistern | water travel, a water-level puzzle | pools, valves | 2 to 3 |
| Workshop, forge | themed loot | anvil, tools, ingots | 1 to 2 |
| Prison | a rescue | cells, a captive villager (a quest tie-in) | 1 |
| Treasure vault | the locked reward | chests, gold piles | 1, locked |
| Trap corridor | skill and timing | one trap set (A3.9) | 2 |
| Puzzle room | opens a door or a reward | a puzzle set (A3.10) | 2 |
| Arena | a set fight; the doors lock | open floor, pillars, an encounter director | 2 |
| Prep room | a quiet rest before the boss | campfire, lectern with a hint, no spawns | 2 |
| Boss hall | the keeper | an arena, the boss's chest | 2 (one opens after the fight) |
| Shortcut out | back to the entrance | a lift or a one-way door | 1 |
| Secret room | a reward for looking | a chest, lore | 1, hidden |

### A3.7 Progress through a dungeon (medium)

**You see:** the dungeon gets harder and richer the further in you go. Just before the boss there is a quiet room to
catch your breath. After the boss, a way straight back out. There is a locked vault, and its key is somewhere you
have already been.

**How it works:**
- **Graph depth.** Each piece's distance from the entrance, counted in pieces while the dungeon is built.
- **Bands:**
  - depth 0 to 3: easy (foes one level below the player's area), plain loot;
  - 4 to 7: medium;
  - 8 and deeper: hard, with elites more likely and better loot.

  A kit can limit pieces to certain bands (A3.1).
- **The boss room** goes at the deepest reachable branch. It is allowed only at a depth of at least 70% of the
  deepest reached. If it hasn't been placed by the end, it replaces the deepest end cap where it fits; otherwise the
  dungeon is retried with the next seed.
- **The prep room** is required right before the boss room's entrance. It has no spawns, a campfire to sit at and
  heal, and a lectern with a hint about the boss. With the graves rule on, dying here costs little.
- **The shortcut.** The boss room has an exit to a shaft with a lift (moving structures) or a one-way door back to
  the entrance hall. It opens when the boss falls.
- **Keys and locks.**
  - The kit names its locked doors (an iron door with a keyhole) and their keys.
  - The build puts each key in a container in a piece of lower depth, on a different branch from the door, so it
    can always be reached without the key.
  - A key belongs to its own dungeon (an id in its tag), so keys can't be carried from one dungeon to another.
  - One vault per kit, and it is optional.
- **Secret rooms.** One or two per dungeon, behind a cracked wall (break it), a bookshelf (pull a book and a hinge
  door swings open: moving structures), or a lever hidden in a fireplace. A secret room always holds a reward.
- **Coming back.** Once a dungeon is cleared, its entrance gets a dungeon marker you can travel to, like a
  waystone.

**Ties in:** keepers (`sim/keepers.cpp`), the lift and hinges (`sim/lift.h`, `sim/moving.h`), campfires, the graves
rule.

### A3.8 Encounters that unfold (medium)

**You see:** rooms spring to life. The doors slam as you step into the arena and two waves come at you. A sleeping
guard wakes when you knock over a pot. Skeletons climb out of the crypt niches as you pass.

**How it works:** pieces carry encounter markers. There are spawn points, each with a creature table and a tier, and
a room director running a short script.
- **Triggers:**
  - a player within N blocks;
  - a player enters a box;
  - a block is broken or used;
  - a signal from another room;
  - a timer.
- **Actions:**
  - spawn K creatures from M spawn points;
  - start a timer;
  - lock or unlock doors (hinges, sliders);
  - light or put out the lights;
  - play a sound or a musical sting;
  - send a signal to another room;
  - drop a reward.
- **Ready-made recipes:**
  - **Ambush:** when you enter, 3 to 5 foes spawn behind you, at spawn points near the way in.
  - **Arena:** when you enter, the doors lock. Wave 1 has 4 foes. When one is left, wave 2 comes: 5 and an elite.
    When the room is clear, the doors open and a chest appears.
  - **Rising dead:** each crypt niche lets out one skeleton as you pass within 3 blocks, once per niche.
  - **Patrol:** two guards walk a marked route. If they see you, they ring a bell, and 4 more come out of the
    barracks.
  - **Sleepers:** foes placed asleep, lying down. Noise wakes them: sprinting, breaking blocks, or fighting within
    12 blocks. Creeping past rewards sneak attacks (the Rogue tree).
  - **Boss phases:** at 66% and 33% health, the boss signals side rooms to let out helpers, or changes the arena:
    lava rises a block, pillars fall.

**Ties in:** keepers waking, cages (`sim/spawners.cpp`), motion sensors, mob levels and elites, the hinges and
sliders that move doors.

### A3.9 Traps (medium)

**You see:** traps you can learn to read. Every trap gives a warning (a sound, falling dust, a plate you can see, a
hole) and has an answer: jump, sneak, disarm, or raise a shield.

| Trap | The warning | The harm | The answer |
|---|---|---|---|
| Darts from a pressure plate | a plate slightly raised in the floor; darts fly from wall slots 0.4 s after you step on it | 3 damage, poison for 3 s | wedge it (a Rogue technique), or put a block on the plate |
| Falling stones | dust drifts from the ceiling 1.5 s before stones fall across a 3×3 | 6 damage | step out; a helmet halves it |
| Swinging blade | a pendulum across a corridor, on a 2 s cycle (a moving-structures hinge) | 5 damage, knockback | time your run |
| Flame jets | scorch marks on the floor show the reach; the vents fire for 2 s every 5 s | burning | time your run |
| Collapsing floor | cracked tiles fall 0.8 s after you step on them | you drop to the room below | a one-way route down |
| Spike pit | a false floor that looks like floor (a Mining or Rogue perk reveals it) | our spike trap at the bottom | look first |
| Rolling boulder | set off by taking the treasure | it chases you down a sloped corridor | outrun it to a niche at the side |
| Arrow emitters | fire on a beat while you are within 20 blocks (dispensers and motion sensors can do this) | arrows | shield, cover |
| Gas vents | a visible green cloud for 6 s (the lingering-potion cloud exists) | poison | wait, or hold your breath and run |
| Rune wards | glyphs on the floor that cast a spell when trodden on (frost slows, fire burns) | the spell | step round, or dispel (the Mage tree) |

**Rogue tie-in.** A "Trapfinder" technique shows traps within 8 blocks, and lets you disarm one for a part or a
coin's worth of scrap.

### A3.10 Puzzles (medium; each one small once the parts exist)

**You see:** puzzles that open the way on, or a reward room. Each one has a fair hint somewhere in the world, and a
plainer hint in the journal when you ask for it ("Read closer", as for the story).

**The puzzles:**
- **Lever code.** Four levers. The right up-and-down pattern is painted on a mural in another room, seeded for each
  dungeon. A wrong try brings down a short fall of stones (A3.9) and the levers reset.
- **Weights on plates.** Plates need a weight (a block, a stack of items, or a creature): place the three matching
  stone blocks found nearby.
- **Mirror beams.** A beam of light from a sun shaft or a crystal, and mirrors that turn a quarter at a time when
  used. The beam must reach the eye on the door. Draw the beam as particles, and turn the mirrors with our rotate
  code.
- **Push blocks.** A floor of blocks that slide one cell per shove. Push them onto the marked tiles.
- **Bells in order.** Four bells or note blocks. The order is sung by a ghost or written in a book. Our note blocks
  and instruments fit.
- **Turning statues.** Turn three statues to face the altar. Arrows carved on the altar show which way.
- **Water levels.** Valves fill or drain a cistern a step at a time. At the right level a floating platform reaches
  the exit. Too high, and the lower door seals.
- **Lighting in order.** Light four braziers in the order of the constellations painted on the ceiling.
- **The odd book.** One book on the library shelf has a different-coloured spine. Pull it.
- **A broken circuit.** A redstone line with a gap: place the missing wire or repeater (from a nearby crate) to
  power the door.

**Rules:**
- Puzzles are built from markers in pieces: puzzle kits of parts, with the solution generated from the seed.
- The hint and the answer are made together, so every puzzle can be solved.
- A puzzle room is protected (A3.12), so you can't simply dig round it. Or digging is allowed but slow, and the
  reward sits only behind the puzzle's door.

**Ties in:** redstone, levers, note blocks, the rotate code (`sim/rotate.h`), moving structures, the journal's
hints.

### A3.11 Where the loot goes (small to medium)

**You see:** loot that grows richer the deeper you go, small finds in pots and urns, and a reward for looking
behind things.

**How it works:**
- **Loot spots** are markers in pieces: a chest, an urn, a weapon rack, a bookshelf, or a fallen adventurer
  (`sim/fallen.cpp`). Each spot has a tier: minor, normal or major.
- **A budget.** Each dungeon has a loot budget, set by its kit and size: for example, 6 + 0.5 × pieces, in points.
  Minor costs 1, normal 2, major 4.
  1. Fill the major spots first (boss, vault, secret rooms).
  2. Then the normal spots, deepest first.
  3. Then minor spots, until the budget is spent.
  4. Leftover spots get decor (empty, or junk), so not every pot holds something.
- **Quality by depth band** (A3.7). Band 1 uses the normal loot tables, band 2 one tier up, band 3 two tiers up.
- **Always there:**
  - the key (A3.7);
  - a lore page (the story, or the dungeon's own tale);
  - in the boss chest, a clue to the next place: a treasure map or a lead for the quest board.
- **Breakables.** Low-poly pots and urns that break for 0 to 3 coins, arrows or a potion. Small rewards for looking
  around.
- **Per-player rolls.** In multiplayer, each player who opens a chest for the first time gets their own roll (kept
  with the chest).
- **Hidden caches.** Loose floor or wall blocks in a slightly different shade. The prospector's pick or a Rogue perk
  finds them.

### A3.12 Protection and refilling (small)

**You see:** a dungeon's walls hold until you've beaten it, and a cleared dungeon doesn't stay empty forever.

**How it works:**
- **Warded stone.** A kit's walls are warded until the boss falls: ten times the break time, and no drops. That keeps
  the puzzles and the route meaningful. A world setting, "Warded dungeons", turns it off.
- **Refilling.** When a dungeon is cleared (`sim/keepers.cpp` marks it), it fills again after 10 to 14 days with
  fresh foes. There's no boss this time, or a weaker new tenant (bandits move into the cleared crypt). Minor loot
  spots refill; major ones don't. The quest board can then offer "clear it again".

### A3.13 Tools for testing kits (small)

- **A headless check** builds 200 seeds of each kit and reports:
  - seeds that fall short of the minimum pieces, or miss a required piece;
  - overlaps;
  - connectors left open that must be closed;
  - keys that can't be reached;
  - how deep the boss room lands;
  - loot totals (least, average and most per dungeon);
  - whether each puzzle can be solved (each generated solution is checked by a simple solver).
- **A debug view** (creative): connectors shown as coloured arrows, piece boxes as outlines, and each piece labelled
  with its code and depth.

---

# Part B: every other area

## B1. RPG: skills, stats, levelling, paths and combat feel

**What we have now.** Fourteen skills run to level 99 on a long curve, with perks at 15, 30, 45, 60 and 90. A talent
point comes at every tenth level of each skill. There are four path trees of forty nodes (Knight, Ranger, Rogue,
Mage), plus deeds, six stats and gear levels. One ladder covers tools, weapons, armour and staffs (iron asks for
level 10). Armour has weight. Combat has stamina, dodge, block and parry, posture, mob levels, elites, a second
chance and a boss damage cap. There are set bonuses, gem sockets, weapon quality, and melee attacks as moves with
chains, lunges and air attacks.

### B1.1 Origins: a background chosen at character creation (small to medium)

**You see:** on the create-character screen you pick an origin: Farmhand, Hunter, Sailor, Apprentice Smith, Hedge
Mage, Drifter, Noble's Child, or None. Each gives two small strengths, one small weakness, and a starting kit.
Villagers remark on it ("A farmhand! You'll know your way round a hoe, then.").

**How it works:** an origin is a short list of changes, read wherever the existing bonuses are read
(`skillBonus`, `treeAttrPct`, `sim/gear_model`). Our numbers:

| Origin | Strengths | Weakness |
|---|---|---|
| Farmhand | +15% farming experience; 10% chance of an extra seed at harvest | −10% melee damage |
| Hunter | +10% bow damage; +1 hide from animals 15% of the time | −1 heart |
| Sailor | +20% swimming speed; faster rope climbing; boats 10% faster | −10% mining speed |
| Apprentice Smith | Smithing starts at level 5; the anvil's target window is ±4 instead of ±3 | −10 max mana |
| Hedge Mage | starts knowing Witchlight; +10 max mana | armour weighs 15% more |
| Drifter | +8% walking speed; quieter sneaking | shops charge 5% more until you're a Friend |
| Noble's Child | starts with 40 coins and a fine cloak; villagers start one standing tier higher | −10% skill experience in the first 10 levels |

**Rules:** each weakness ends when its skill reaches 25, so it never holds back a long game. Saved in stats
`"origin"`; older saves read as None.

### B1.2 Weapon arts (medium; open since the 12 November combat list)

**You see:** a ring on the hotbar slot fills as you land hits. When it's full, press the art key (on a pad, both
bumpers together) for your weapon's special move.

**How it works:**
- **Charging.** +8% per hit landed, +20% per parry. After 10 s out of combat it drains at 5% a second.
- **The arts:**

  | Weapon | Art |
  |---|---|
  | Sword | Rising Cut: a launcher, then a 2 s stagger |
  | Greatsword | Earthsplitter: a shockwave along a 6-block line, double posture damage |
  | Spear | Skewer Dash: an 8-block dash through foes |
  | Mace | Bell Toll: a 3-block stun ring that breaks guard |
  | Dagger | Shadow Step: blink behind the target; a guaranteed sneak hit |
  | Bow | Volley: five arrows in a fan |
  | Staff | Overchannel: the next spell is free and 50% stronger |

**Ties in:** movesets (`sim/attack_moves.h`), posture and stagger (`sim/combat_rpg.h`). Melee and Archery perks can
speed up the charge.

### B1.3 Rested: a bonus for a good night's sleep (small)

**You see:** sleep in your own bed in a cosy room, or at an inn, and you wake Rested: skills level faster for a
while.

**How it works:**
- **The bonus.** +20% skill experience, for a set time or until 6,000 experience has been earned.
- **How long,** by the room's comfort (B10.1): a plain bed 10 minutes of play, a cosy room 20, a fine room 30.
- **Where.** A sleeping bag gives none. An inn room (B5.8) counts as cosy.

**Ties in:** sleeping, comfort (B10.1), the experience hooks (`skillGain`).

### B1.4 Mastery past 99 (small)

**You see:** a skill at 99 keeps earning. Every so often you get a mastery star for it, shown next to its name, and
at 5 and 10 stars a title.

**How it works:**
- **Stars.** Each 150,000 experience past 99 gives one star, up to 10 per skill.
- **What a star gives.** A tiny lasting bonus for that skill only: +1% of its main effect (mining speed, chance of
  extra crops, faster bites, and so on).
- **Titles** at 5 and 10 stars: "Stonebreaker", "Grand Smith".
- **Why.** It keeps long games rewarding without any sudden jump in power.

**Ties in:** the curve in `sim/progression.h`, toasts, the sheet.

### B1.5 Bestiary mastery (small)

**You see:** each creature's Compendium page fills in as you beat more of them. At 100 you earn a trophy for your
wall.

**How it works:**

| Beaten | Unlocks |
|---|---|
| 10 | its drops are listed |
| 25 | its weaknesses (from `data/mob_traits.json`) |
| 50 | Hunter's Know-how: +5% damage and +5% defence against that kind |
| 100 | a trophy: a mounted head or a carved figure |

**Ties in:** the kill counts are already kept (`stats.dex[type].k`).

### B1.6 Hirelings and wandering adventurers (large)

**You see:** adventurers walk the roads and camp at night, and some sit in inns. Talk to one. If they like you, hire
them for coins a day, or invite them along for one dungeon. They fight, carry loot and banter, and they remember what
you did together ("Remember the Labyrinth? You fell in the cistern.").

**How it works:**
- **Who they are.** An adventurer is a villager-like person with:
  - a path (Knight, Ranger, Mage or Rogue);
  - a level within 3 of yours;
  - gear;
  - a personality: brave, greedy or cautious;
  - an opinion of you, from 0 to 100.
- **Hiring.** It costs 2 × their level in coins a day. Greedy ones want 10 to 20% of the loot.
- **Opinion** rises with shared wins, gifts and good pay, and falls with lost companions, unpaid days and theft. At
  80 they join free, as a companion in your stable book.
- **Memory.** They keep a short list of memories (the place, what happened, the day) for their talk.
- **Limit.** Two at a time.

**Ties in:** the villager body and pathfinding (`npc_path`), creature combat AI (`mobai`), the stable
(`sim/stable.h`), theft.

### B1.7 Gear for each path you can set down (medium)

**You see:** a Ranger sets snares. A Knight plants a war banner. A Mage drops a warding totem.

**How it works:**
- **Knight's banner.** Allies within 8 blocks get +10% damage and faster posture recovery for 30 s. Cooldown 90 s.
- **Ranger's snare.** Roots the first creature that steps in it for 4 s. Set it in grass and it's hard to see.
- **Mage's ward totem.** Heals allies within 5 blocks by 1 health every 2 s for 20 s. Costs 20 mana.
- **Learning them.** Each is a technique node on its tree's side branch.

**Ties in:** the tree techniques (`data/skilltree.json`), effects (`sim/effects.h`), the spike trap.

### B1.8 Choosing perks at 30 and 60 (medium; optional, since it changes a settled design)

**You see:** at levels 30 and 60 of a skill, you choose one of two perks instead of always getting the same one. The
Shrine of Renewal lets you change your choice.

**How it works:**
- **The choice.** The existing perk stays as option A, and a new option B is added. Examples:
  - **Fishing 30:** A, a longer bite window; or B, treasure chance +5%.
  - **Melee 30:** A, as now; or B, Momentum: each hit in a chain does +5% damage, up to three hits.
- **Saving.** Kept in stats `"perkPick"` as `{skill: {30: "a"}}`.

**Ties in:** the perks (`MagicData::perks`), the Shrine of Renewal.

### B1.9 A sparring post that counts your damage (small)

**You see:** at a village's training post, the guard spars with you (nobody dies) and calls out tips on your
timing. A training dummy shows your damage per second over the last 10 s (from the combat list, still open).

**How it works:** sparring earns Melee experience at half the normal rate. The guard parries now and then, so you
can practise your parry timing.

---

## B2. Farming

**What we have now.** Tilled farmland and many crops: grains, vegetables, berries, and rice that wants water. A
watering can (each pour adds 40% to the chance of growing). A scythe that harvests 3×3. Wild seeds from grass. The
quern, the windmill and millstone, the composter. Farming skill and perks (Seed Saver, Farmer's Lunch, extra drops).
Optional seasons (four seasons of seven days; winter slows crops). Growth carries on while nobody is near (the
catch-up clock). Village farmers working their fields.

### B2.1 Soil richness and crop rotation (medium)

**You see:** look at farmland and it tells you how rich it is: "Rich soil", "Tired soil". Growing the same crop over
and over wears it out. Rotating crops and adding manure or compost keeps it rich. Rich soil grows faster and gives
better crops.

**How it works:**
- **Richness** from 0 to 100 on each farmland. It starts at 60 on plain dirt, 80 on dark soil, podzol and mud, and 40
  on sandy ground.
- **Crop families:** grain, root, leaf, fruit (vines) and pod (beans, peas, soy).
- **Each harvest takes richness:** grain 15, root 12, leaf 8, fruit 18. Pods give 10 back.
- **Rotation.** Growing the same family twice in a row takes 1.5 times as much.
- **Rest.** Bare tilled soil gets 3 back a day. Untilled fallow gets 5 a day, up to its natural cap.
- **Growth.** Each growth tick's chance × (0.6 + 0.6 × richness / 100). That is 0.6 times as fast at 0, and 1.2
  times at 100.
- **Fertilisers:**
  - manure (B3.7): +25 over 3 days, and can push richness to 100;
  - rich compost (the composter, filled with mixed kinds of plant): +15;
  - bone meal: an instant grow, as now.
- **Weeds.** Tilled soil left empty for 4 days or more may sprout a weed. A weed takes 2 richness a day until pulled,
  and gives straw.

**Ties in:** `sim/farming.cpp`, the catch-up clock (apply it per day), the look caption, village farmers rotating
their own fields.

### B2.2 Crop grades (medium)

**You see:** crops come up plain, fine (a silver mark) or prize (a gold mark). Fine and prize crops sell for more,
score better at the fair and in village orders, and make better dishes.

**How it works:**
- **Fine chance** at harvest = richness / 250 + farming level / 400, plus 0.15 with fine compost.
- **Prize chance** = the fine chance / 4, and only when richness is 70 or more.
- **Storage.** The grade is a tag on the item (`"q": 1` or `2`), and each grade stacks separately.
- **Price.** Fine sells for 1.25 times, prize for 1.6 times.
- **Dishes.** The average grade of the ingredients sets the dish's grade (B9.2).

**Ties in:** the shops' sell prices, cooking.

### B2.3 Sprinklers (small to medium)

**You see:** a sprinkler waters the crops round it every morning.

**How it works:**
- **Reach:** copper waters the 4 blocks beside it; iron the ring of 8 round it; gold a 5×5 (24 blocks).
- **Dawn watering.** At dawn, and in catch-up for each dawn missed, every sprinkler marks the farmland in reach as
  watered. That gives the same boost as the watering can until the next dawn, and the soil shows dark.
- **Making them.** At the smithing table, from metal and a bucket.

**Ties in:** watering in `sim/farming.cpp`, the catch-up clock.

### B2.4 Fruit you pick from the tree, and grafting (medium)

**You see:** orange, peach, plum, olive, lemon, apple and cherry trees grown from saplings blossom, then hang fruit
you can see and pick by hand, again and again, without felling. Graft a cutting from another fruit tree onto a grown
one, and that branch bears the other fruit.

**How it works:**
- **The cycle.** Each leaf cluster goes bare, then blossom (2 days), then green fruit (2 days), then ripe. Ripe fruit
  stays 3 days, then drops.
- **With seasons on:** blossom in spring, ripe in summer and autumn, bare in winter. With seasons off, a seven-day
  cycle.
- **Yield.** Each cluster gives 1 or 2 fruit. Near a working hive (B4.5), 90% of blossoms set fruit instead of 50%.
- **Grafting:**
  1. Use a knife on a fruit tree to take a cutting.
  2. Use the cutting on a branch of another tree.
  3. That branch's clusters now follow the cutting's fruit.

**Ties in:** the tree species (`data/tree_species.json` already has orange, peach, plum and olive), growing trees
(`sim/dyntree`), fruit drawn on the low-poly leaf sprays.

### B2.5 Greenhouses (medium)

**You see:** a closed room with a glass roof is a greenhouse. Crops inside grow at full speed all year, even in
winter, and 10% faster the rest of the time.

**How it works:**
- **What counts.** An enclosed space of up to 1,000 cells, with more than half its roof made of glass and its doors
  shut. The room finder (B10.1) checks it.
- **The effect.** Crops inside ignore the winter slowdown and grow 1.1 times as fast.
- **Showing it.** The look caption says "Greenhouse".

**Ties in:** seasons (`sim/weather.h`), the room finder.

### B2.6 Giant crops (small)

**You see:** a 3×3 patch of ripe pumpkins, melons, cabbages or squash may merge overnight into one giant crop.
Breaking it gives 12 to 18 of the crop, and a chance of seeds.

**How it works:**
- **The chance.** At each dawn, every fully ripe 3×3 patch of one of those crops has a 3% chance to merge.
- **The block.** The giant crop is a block of its own, 3×3×3, drawn low-poly.
- **The fair.** At the produce show (B5.2), a giant crop wins "most impressive".

**Ties in:** the catch-up clock's dawn hook.

### B2.7 Climbing crops that regrow (small to medium)

**You see:** grapes, hops and runner beans climb a trellis. They grow two blocks tall, and once grown they give a
crop every three days without replanting.

**How it works:**
- **Regrowing.** After a harvest, the plant goes back two stages instead of being removed.
- **The trellis.** A stick frame placed on farmland.
- **Uses.** Grapes make juice, and wine in the sealed barrel. Hops make ale (the ale mug exists).

**Ties in:** the sealed barrel (`sim/barrel.h`), brewing.

### B2.8 Seed saving and new varieties (medium)

**You see:** a seed press turns one crop into 1 to 3 of its seeds. Plant two different crops of the same family on
either side of an empty tilled block, and now and then a cross sprouts there: a new variety.

**How it works:**
- **The cross.** Each day, an empty farmland with two different crops of the same family ripe on opposite sides has a
  5% chance to sprout a hybrid.
- **Hybrids** (examples): potato × carrot = sunroot; strawberry × raspberry = sunberry; wheat × barley = goldrye.
  They are faster or richer, sell for more, and a few unlock dishes.
- **The seed catalogue.** A collection that fills as you grow each crop (B11.4).

**Ties in:** farming data, collections.

### B2.9 Mushroom logs (small)

**You see:** drill a log in the shade and plug it with mushrooms. Every three days, mushrooms sprout on it.

**How it works:** a mushroom log needs light level 9 or less. Every 3 in-game days it grows 1 to 3 edible mushrooms.
After 8 crops it rots away.

**Ties in:** the light rule for mushrooms in `sim/world_life.h`, the catch-up clock.

### B2.10 Crows and scarecrows (small; behind a world rule)

**You see:** crows land on ripe crops in fields with no scarecrow and peck one now and then. A scarecrow keeps them
off a 17×17 area. You can dress your scarecrow in a hat.

**How it works:**
- **Crows.** At dawn, each 16×16 area with 9 or more ripe crops and no scarecrow within 8 blocks has a 30% chance
  that one ripe crop is pecked back to an early stage. Crows land to show it.
- **The scarecrow** is made from a pumpkin, hay and sticks.
- **The rule.** A world rule, "Crows", lets players turn this off.

---

## B3. Husbandry: animal care, breeding and products

**What we have now.** In immersive worlds, farm animals are male or female and grow familiar with you when fed once a
day; they forget if missed, and only familiar pairs breed. There are feeding troughs, leads and wicker baskets. The
stable book summons and dismisses companions. Saddles, horse armour, saddle bags and chests on pack animals.
Carriages. Mount stats (speed, jump, toughness) that foals inherit. Village ranchers, shepherds and butchers working
the pens. The leather chain through the sealed barrel, and the spindle for yarn.

### B3.1 Contentment and grades of produce (medium)

**You see:** each farm animal has a mood: Miserable, Uneasy, Content, Happy or Thriving, shown when you look at it.
Happy animals give more, and better, milk, eggs and wool.

**How it works:**
- **Contentment** from 0 to 100, worked out at dawn:
  - +15 if fed that day (trough or by hand);
  - +10 if brushed (a new brush item, once a day, with particles);
  - +10 if it slept under a roof (a solid block within 6 above it at midnight);
  - +5 if it walked on grass that day;
  - −15 if it was out in rain or snow at night;
  - −10 if crowded: more than one animal per 6 blocks of pen floor (counted in the 8×8 round it).
- **Two different things.** Familiarity is the animal's bond with you; contentment is its daily care.
- **Produce.** An animal gives produce only at contentment 30 or more.
- **Grade roll:**
  - fine chance = contentment / 140 + familiarity / 400;
  - prize only at contentment 80+ and familiarity 90%+: 1 in 8.
- **Prize produce:** a large egg, rich milk, a fine fleece (shearing gives one extra).

**Ties in:** the daily hook in `sim/husbandry.cpp`, troughs, and village ranchers, who keep their animals Content.

### B3.2 Coops and barns that look after themselves a little (medium)

**You see:** build a hen house: a roofed shed with nest boxes and a little door. Hens wander out by day, go in at
dusk, and lay in the nest boxes, where you collect the eggs. In a barn, a hay rack feeds your cows from hay through
the winter.

**How it works:**
- **Nest box.** Holds up to 6 eggs. Chickens and ducks within 12 blocks lay there instead of on the ground, while it
  has room.
- **Roost bar.** Chickens make for it at dusk. It counts as sleeping under a roof.
- **Hay rack.** Holds 16 hay bales' worth. It counts as feeding for up to 8 animals within 8 blocks, using one bale
  for every two animals a day.

**Ties in:** the trough code (`sim/trough.h`), dusk behaviour in the farm animals' AI, contentment.

### B3.3 Bred lines: generations (small to medium)

**You see:** animals born on your farm are calmer with each generation. Looking at one shows "third generation".

**How it works:**
- **Counting.** A young animal's generation is its parents' highest + 1. Wild animals are generation 0.
- **What it gives:**
  - familiarity fades half as fast per generation (down to 25% of the normal rate);
  - from generation 2, it never panics if you hit it by accident;
  - from generation 3, +10% chance of fine produce.

**Ties in:** breeding in `sim/husbandry.cpp`; the creature data gets `"gen"`.

### B3.4 Traits that pass down, for every farm animal (medium)

**You see:** like horses with their speed, jump and toughness, each farm animal has Yield, Size and Temper. Breed
from the best for a better herd. Looking at one shows, for example, "Hen · Yield ★★★☆".

**How it works:**
- **Values.** Each trait runs from 0.7 to 1.3.
- **Inheritance.** A young animal gets the average of its parents ± up to 0.08, with a 2% chance of a ±0.2 jump.
- **Effects:**
  - Yield scales how much produce it gives, and how often;
  - Size scales its meat, and how big it's drawn (±10%);
  - Temper scales how fast familiarity grows.

**Ties in:** foal stats in `sim/travel.h`, which already does this for mounts.

### B3.5 Milk after birth (small; immersive worlds only)

**You see:** a cow or goat gives milk once a day for 20 days after she has a calf or kid. A wild-born one may kick
you instead.

**How it works:**
- **Milk.** Once a day, for 20 days after giving birth.
- **Kicking.** If her familiarity is under 50%, she kicks (2 damage, no milk).
- **Classic worlds** keep milking as now.

### B3.6 An incubator and rare breeds (small to medium)

**You see:** an incubator hatches eggs in two days. Some hatch rare breeds: a speckled hen, a golden hen that lays a
golden egg once a week, a black sheep whose wool is black without dye.

**How it works:**
- **The chance.** A prize-grade egg hatches a rare variant 1 time in 40.
- **Variants** use the creatures' existing variant field (it already does colours).
- **The golden egg** sells for 30 coins.

### B3.7 Manure and the muck heap (small)

**You see:** pens with animals in them soil their straw. Shovel it onto a muck heap, and three days later it's manure
for your fields.

**How it works:**
- **Soiling.** Each pen soils one straw bedding block per two animals a day.
- **Neglect.** Straw left soiled for more than 3 days takes 5 off contentment.
- **The heap.** A muck heap turns 8 soiled straw into 4 manure over 3 days.
- **Use.** Manure feeds soil richness (B2.1).

**Ties in:** straw (`sim/straw.h`), the composter.

### B3.8 Pets that help (small)

**You see:** a tamed dog fetches sticks, and at dusk, if you have a pen, herds stray sheep back into it. A cat brings
you a small gift (a feather, a string) some mornings. A parrot repeats villagers' words.

**How it works:**
- **Herding.** At dusk, farm animals outside a fence within 32 blocks of the dog walk to the nearest pen gate.
- **The cat's gift.** If the cat slept within 16 blocks of you, a 20% chance each morning of a small item by your bed.

**Ties in:** the stable, creature AI (`mobai`).

### B3.9 Fine fleece and fine cloth (small)

**You see:** prize fleece spins into fine yarn, which weaves into fine cloth. Robes made from it give +5% mana
recovery.

**How it works:** the spindle and the loom carry the grade through, from fleece to yarn to cloth. Mage robes made
from fine cloth get the bonus.

**Ties in:** the spindle (`sim/spinning.h`), mage robes.

---

## B4. Bees and apiaries

**What we have now.** Wild bee nests and the crafted beehive. Bees fly out by day to flowers and come home with
pollen to make honey. A full hive gives honeycomb. Honey bottles cure poison. Mead from honey in the sealed barrel.
Candles.

### B4.1 The hive box and the colony's strength (medium)

**You see:** build a wooden hive box, or weave a straw skep early on. Put a colony in it (caught from a wild nest,
B4.3). Look at it and it tells you, for example: "Strong colony, 23 flowers nearby, honey in about a day."

**How it works:**
- **Counting flowers.** Every in-game hour, and in catch-up, count the flowers within 6 blocks across and 3 up and
  down: flower blocks, flowering crops, flowering fruit trees and bushes, meadow plants.
- **Competition.** Take off 8 for each other hive within 6 blocks.
- **Strength:**

  | Flowers counted | Strength | Honeycomb |
  |---|---|---|
  | fewer than 4 | none | none |
  | 4 to 11 | weak | none; it just survives |
  | 12 to 23 | steady | one every 2 in-game days |
  | 24 or more | strong | one every day |

- **Storage.** A box holds up to 4 combs, a skep 2.
- **Pauses.** Bees stay home at night, in rain, and in winter (with seasons on). Making honey pauses; nothing is
  lost.
- **Bees in flight.** Bees fly between the box and the flowers it counted (the existing bee AI can visit them).

**Ties in:** the bee AI in `sim/creature_beasts.cpp`, the catch-up clock, the hive's honey level kept as now.

### B4.2 The smoker, and stings (small)

**You see:** open a hive without a smoker and the bees come out angry. Puff the smoker first and you can take the
combs calmly. A beekeeper's veil and gloves stop stings.

**How it works:**
- **Without smoke.** Harvesting a hive that hasn't been smoked in the last 20 s sends out 3 to 6 angry bees for 15 s.
  A sting poisons for 4 s (honey cures it).
- **The smoker.** A metal can with bellows. It burns straw: one straw for 8 puffs.
- **The veil and gloves** are light cloth armour pieces. With both on, no stings.

**Ties in:** the bees' anger (`angryT`), effects, straw.

### B4.3 Catching swarms (medium)

**You see:** to start beekeeping, set an empty skep or box near a wild nest. Every few days a strong wild nest sends
out a swarm, which may move in. Your own strong hives swarm too, filling your empty boxes, so an apiary grows.

**How it works:**
- **Swarming.** A nest or hive that has been strong for 4 days, with an empty box within 20 blocks, has a 25% chance
  each day to swarm. A cloud of about 30 bees flies over to the box. The parent drops to steady for 3 days.
- **No empty box?** The swarm settles in a nearby tree as a new wild nest, at most one per 32×32.
- **Catching one by hand.** Sneak and use an empty skep on a swarm cloud.

**Ties in:** bee nest blocks, nests from the world generator.

### B4.4 Frames, wax and comb (small)

**You see:** a hive box takes up to three frames, and each frame raises its honey. Combs go through a honey press
for honey bottles and beeswax.

**How it works:**
- **Frames.** Honey rate × (1 + 0.33 × frames). A frame wears out after 6 harvests, leaving a worn frame you can mend
  with a plank and some wax.
- **The press.** One comb, plus a glass bottle, gives one honey bottle and one beeswax.
- **Beeswax uses:**
  - candles (exist);
  - waxing copper blocks so they stop going green (copper already ages, through `"oxidizes"`);
  - a wax seal on a barrel, which makes its sealed recipes 25% faster;
  - wax models for casting metal (B4.8).

**Ties in:** the sealed barrel, the quern, metalwork, copper ageing.

### B4.5 Pollination (small)

**You see:** crops and fruit trees near a working hive grow a little faster and bear better.

**How it works:**
- **Crops** within 12 blocks of a hive grow 1.25 times as fast (strong hive) or 1.1 times (steady).
- **Fruit trees** set 90% of their blossoms instead of 50% (B2.4).
- **Berry bushes** have a 25% chance of one extra berry.
- **Showing it.** The look caption says "Pollinated".

**Ties in:** the crops' growth chance, the catch-up clock.

### B4.6 Honey of the land (small to medium)

**You see:** honey tastes of the flowers your bees visit. Each honey has its own small effect when eaten, or baked
into food.

**How it works:**
- **Naming.** If one kind of flower makes up at least 40% of those counted, the honey is named for it. Otherwise it is
  wildflower honey.
- **Effects** (ours):

  | Honey | Effect |
  |---|---|
  | Wildflower | cures poison (as now) |
  | Clover | heals 2 more |
  | Heather | regeneration for 10 s |
  | Cherry blossom | +5% speed for 60 s |
  | Sunflower | one extra heart of absorption for 60 s |
  | Blue orchid | clarity for 30 s |
  | Glowcap (Nether fungi) | fire resistance for 30 s |
  | Skyland | slow falling for 30 s |

- **Price** goes by rarity.
- **Mead** takes on its honey's effect, at twice the length.

**Ties in:** effects (`sim/effects.h`), mead, a `"flavour"` tag on the honey bottle.

### B4.7 Strains of bee, and gentle breeding (medium to large)

**You see:** wild bees differ by land:
- meadow bees are busy;
- forest bees are hardy and work in light rain;
- jungle bees are fast but quick to sting;
- desert bees work in the heat;
- Skylands bees float, and make honey that slows your fall;
- Nether ember bees need heat.

Put queens of two strains in a breeding box and, now and then, a new strain hatches.

**How it works:**
- **Traits.** Each colony has a strain with three traits from 1 to 5: Work (honey rate), Temper (stings and anger)
  and Hardiness (works in rain and cold, and on shorter days).
- **Queen cells.** A strong hive with a spare slot makes a queen cell every 5 days.
- **Breeding.** A breeding box with two queen cells of different strains makes a new queen cell after 2 days. For
  each trait it takes one parent's value, with a 10% chance of +1.
- **Named crosses.** Some pairs make named strains: meadow × forest = orchard bees; Skylands × meadow = cloud bees.

**Ties in:** collections (bee strains, B11.4), honey effects.

### B4.8 Lost-wax casting (small to medium)

**You see:** carve a wax model of a ring, an amulet or a fine part. Coat it in clay, fire it, and pour in metal: a
detailed piece that sand molds can't make.

**How it works:**
1. Carve the wax on a 5×5 grid (reuse the knapping screen with a wax material).
2. Coat it in clay and fire the shell in the pit kiln.
3. Pour molten metal into it (`sim/metalwork.h`).

The pieces are jewellery blanks for gem sockets and trinkets (B8.3).

### B4.9 The beekeeper (small)

**You see:** villages near meadows have a beekeeper with hive boxes. They sell honey, frames and smokers, and ask for
flowers and glass bottles.

**How it works:** a new trade in `data/villagers.json` and `villager_jobs`.

---

## B5. Villagers and you: friendship, festivals, projects, homes

**What we have now.** Village standing in seven tiers per player, with lessons, a house, a statue and free travel.
Errands and the quest board: fetch, hunt, dungeon, scout, word, elite, rescue, patrol, escort. Trade requests from
each trade. Raids, the missing villager, gates and the watch, theft and fines. Halloween, Christmas and New Year
from the real calendar. (How the villagers live their day is in A1.)

### B5.1 Friendship with each villager (large)

**You see:** besides the village's standing, each villager has their own friendship with you: up to ten hearts on
their talk screen. Talk to them each day, bring gifts they like, help them, and they open up: new talk, a recipe in
the post, a discount, a favour, a small scene.

**How it works:**
- **Points** from 0 to 1,000, 100 a heart.
- **Talking.** The first talk each day: +15.
- **Gifts.** Two per villager per in-game week (seven days). Each villager has 3 loved, 5 liked, 3 disliked and 2
  hated items, drawn from their trade, their personality and a seeded pool.

  | Gift | Points |
  |---|---|
  | Loved | +70 |
  | Liked | +35 |
  | Neutral | +10 |
  | Disliked | −20 |
  | Hated | −40 |

  On their birthday (on the village calendar, B5.2), gifts count five times over. Fine and prize grades count 1.25
  and 1.5 times.
- **Fading.** Past 2 hearts, 10 days without seeing them costs 2 points a day, but never below the last pair of
  hearts reached.
- **What opens up:**

  | Hearts | What they do |
  |---|---|
  | 2 | share a rumour: a place, buried treasure, a rare fish |
  | 4 | send you a recipe or a technique by letter |
  | 6 | 10% off at their stall; will hold an item for you |
  | 8 | a small scene (they show you their favourite spot) and a keepsake |
  | 10 | they come to help: fight at your side in a raid, help with the harvest |

- **Standing.** Each heart earned adds 1 to your standing with their village.
- **Their friends.** A gift to someone's rival upsets them (it ties to how villagers feel about each other).

**Ties in:** the talk screen (`villager_quests`), `villager_social`, standing.

### B5.2 The village calendar and its festivals (large; each festival medium)

**You see:** villages keep a calendar. A few days a month there is a festival. The square is decorated, stalls go up,
villagers dress up, and there's something to do: a contest, a dance, a feast. Folk from neighbouring villages come
to visit.

**How it works:**
- **The year** has 28 days, in four weeks. With seasons on, the four weeks are the four seasons.
- **The festivals** (ours):
  - **Sowing Day** (week 1, day 3). A stall of rare seeds. A planting race: plant 30 seeds fastest and win a packet
    of rare seeds.
  - **Midsummer Fair** (week 2, day 5):
    - a produce show and an animal show, judged on grade, variety and contentment (points for each grade, plus
      presentation for a varied display box);
    - prizes are fair tokens, spent at the fair stall on unique decor, a golden scythe and rare saplings;
    - a strength test (a hammer and a bell), and a shooting gallery that gives Archery experience.
  - **Harvest Supper** (week 3, day 4). Everyone puts one food into the great pot. The soup's quality is the average
    of what went in, and the worst item drags it down. A good soup gives +5 standing to everyone who gave, and a feast
    buff for a day.
  - **Lantern Vigil** (week 4, day 6). At dusk villagers float sky lanterns for those lost in raids. Give a lantern
    (paper and a candle) for standing. That night no monsters spawn inside the village, and you have +1 luck until
    dawn.
  - **Founders' Day** (each village its own day). The elder makes a speech and tells the village's history, with
    names from its seed. Races, and a drinking contest at the inn.
  - **Fishing Derby** (lake and coast villages). Whoever lands the biggest fish in ten minutes wins.
- **The real-calendar holidays** stay as they are.
- **The festival's look.** The square gets a set of festival decorations from the village's style templates. They
  are placed for the day and removed after; the moving-structures code already lifts blocks out and sets them back.
- **The villagers** switch to festival day plans (A1.1).
- **A reminder.** A toast the day before: "Tomorrow is the Midsummer Fair in Elmsford."

**Ties in:** day plans (A1.1), village templates, the calendar item, toasts.

### B5.3 Village projects (medium to large)

**You see:** the elder has a book of projects: a bridge over the river, a market hall, a stone wall, a harbour, an
inn, a watchtower, a bigger smithy. Donate what each one needs (the villagers' own stores help too). When it's done,
the village's builders build it, and it opens something new.

**How it works:**
- **The projects.** Each village draws 3 to 5 from a table, by its land and size. Each lists 3 to 6 bundles of
  items. For example, the bridge: 64 logs, 32 stone bricks, 16 iron ingots, 8 rope.
- **Giving.** The village stores pay in 25% of each bundle over time. You, and other players, give the rest. Each
  bundle you give is +10 standing.
- **Building.** When it's complete, the builders raise it piece by piece over 2 to 3 days, from a template.
- **What each one opens:**

  | Project | Opens |
  |---|---|
  | Market hall | a weekly market day; travelling traders come (B6.2) |
  | Harbour | boats for sale, and a ferry (B13.6) |
  | Inn | rooms to rent (Rested, B1.3) and rumours |
  | Watchtower | raids seen coming earlier; 2 more guards |
  | Smithy | the smith takes commissions (B6.4) |
  | Apiary | a beekeeper moves in (B4.9) |

**Ties in:** `village_life`, the builders (`setHouseBuilder`), village templates.

### B5.4 Newcomers: houses that draw new villagers (large)

**You see:** build a house in or near a village (or out in the wild) and hang a house charter on its door. Furnish
it, and a newcomer moves in. Their trade follows what's inside: a forge and an anvil bring a smith, a loom a weaver,
a lectern a scribe, a barrel of fish a fisher. A hamlet of your own can grow this way.

**How it works:**
- **The charter's check:**
  - an enclosed room at least 4×4×3 (the room finder, B10.1);
  - a door, a bed, a light, a table and a chair;
  - a job station.
- **Arrival.** If the house passes and nobody lives there, each dawn has a 40% chance that a newcomer arrives,
  walking in from the nearest road.
- **A hamlet.** Five such houses within 48 blocks of each other, with a well or a waystone, become a hamlet. It gets
  a name and a quest board, and counts as a village for standing.
- **Staying.** Newcomers' happiness sets their prices and whether they stay. It comes from:
  - room comfort;
  - having neighbours;
  - safety (raids lost);
  - food in the hamlet's store.

**Ties in:** adding villages (`addVillage`), homes, standing.

### B5.5 New kinds of errand (medium)

**You see:** more varied jobs from villagers:
- "Lend me your best pickaxe for three days." They give it back with a gift.
- "Take this gift to Mara. Don't tell her it's from me."
- "Bring me something for my house: a chair, a painting, a flower pot."
- "My shop needs supplies. Bring them and I'll stock something new."
- "Build my children a tree house."
- "Find out who's been taking our chickens."

**How it works:** new kinds for the quest framework (`villager_quests` `boardQuests`):

| Kind | How it works |
|---|---|
| Borrow | the item gets a tag with the lender and a return day |
| Deliver | to a named villager: friendship up, and the receiver's feeling for the sender rises too |
| Furnish | place a block of a given kind inside their house (the house is known) |
| Restock | when done, an item joins that villager's shop for good (the village record `"shopAdds"`) |
| Themed build | an area check for N blocks of a style |
| Investigate | follow footprint particles to a fox den |

### B5.6 Letters and a mailbox (small to medium)

**You see:** put up a mailbox by your home. Villagers write to you: thanks for a job, a recipe at 4 hearts, a
birthday invitation, news of a raid nearby, a parcel from your spouse.

**How it works:**
- **The mailbox** is a block holding a list of letters.
- **Senders:**
  - villagers (friendship);
  - the quest board (jobs about to lapse);
  - festivals (an invitation the day before);
  - other players, in multiplayer (B16.5).
- **The postman.** In towns, a postman villager walks the letters round, for flavour.

**Ties in:** first-time hints (`sim/guidance.h`), the journal.

### B5.7 Courtship and marriage (large; after B5.1)

**You see:** at 8 hearts with an unattached grown villager, give them a love token: a pendant from the jeweller. At
10 hearts, propose with a ring. A wedding follows in their village square, three days later or on the next Founders'
Day. Your spouse moves into your house and does a little each morning, depending on their trade.

**How it works:**
- **The record.** It reuses the villager couples from `villager_family`, with a couple record for a player and a
  villager.
- **The spouse's morning chore,** within 32 blocks of the bed, one of:
  - water up to 40 farmland;
  - fill the troughs;
  - leave a cooked dish in a chest;
  - sell from your stall (B6.3).
- **Parting.** A divorce costs coins at the Shrine of Renewal.
- **No children with players,** unless the owner wants them (adoption could come later).

**Ties in:** `villager_family`, `villager_ai`, day plans.

### B5.8 The inn (small to medium)

**You see:** rent a room at the inn for a night (2 coins) and wake Rested (B1.3). Sit at the bar for one rumour a day.
Play dice with the regulars for small stakes.

**How it works:**
- **Rumours** point to a place not yet found (`placesNear`), a named foe, buried treasure (`treasure_maps`) or where
  a caravan is heading. Each one marks your map.
- **Dice.** A simple screen: three dice against the house, with full controller support.

**Ties in:** the innkeeper, places, maps.

---

## B6. Shops, money and trade

**What we have now.** Each trade's shop has standing tiers, up to 12 of each item a day, restocks at dawn, and
discounts at Honoured and Hero. Gold coins are the money (emeralds are taken at 4 coins). Trade requests pay coins.
There are fines, and paid respecs.

### B6.1 Regional prices and specialities (medium)

**You see:** each village is known for a few things it makes, cheap there, and wants a few things it lacks, paying
well for them. A desert village pays double for fish; a fishing village sells salt fish cheap. Carrying goods
between them makes a profit.

**How it works:**
- **Specialities and wants.** When a village is made, pick 3 specialities from its trades and land (bought at 0.7
  times the price) and 3 wants its land can't produce (sold to it at 1.5 times).
- **Selling** the same item over and over drops its price 3% a sale, down to half. It recovers 10% a day.
- **Buying** the same item raises its price 2% a purchase, up to 1.5 times. It recovers 10% a day.
- **The shop screen** shows arrows for prices that are high or low.

**Ties in:** `shopLines` and `shopTrade`, carriage and ship cargo (B13.4).

### B6.2 Travelling merchants and caravans (medium)

**You see:** now and then a caravan of two wagons and a few guards travels the road between villages. Stop it to
trade: it carries goods from far away (exotic fruit, rare dyes, a saddle, a treasure map, seeds of other lands) and
buys anything. On market day it stays two days in a village square.

**How it works:**
- **The caravan.** A carriage pulled by a mule, a merchant and two guards, setting out from a village every 5 to 8
  days along the roads to a neighbour.
- **Stock.** 8 slots of goods from lands at least 600 blocks away. Goods from further away cost more: price ×
  (1.3 − 0.3 × a factor for how near their home is).
- **Escorts.** Escort jobs (the escort kind exists) to protect it. Now and then bandits ambush it.

**Ties in:** carriages, `npc_path`, the shop screen.

### B6.3 Your own market stall (medium)

**You see:** build a market stall at home, or rent one on market day. Lay out goods and set prices. Villagers and
travellers browse (A1.11). Good prices sell fast, greedy ones slowly. Coins collect in the stall's cash box.

**How it works:**
- **The stall** has 6 slots, each with a price.
- **Sales.** Every in-game hour of daylight (and in catch-up), each slot has a chance to sell:
  0.25 × (fair value / price)² × footfall, capped at 0.9.
- **Footfall:** 1.0 in a village square on market day, 0.4 elsewhere in a village, 0.15 at a homestead in the wild.
- **Fair value** is the shops' base price for the item × its grade.
- **Helpers.** A spouse can mind the stall (B5.7).

**Ties in:** things laid on surfaces (`chest_work`), shop data.

### B6.4 Commissions (small to medium)

**You see:** order a piece from a villager smith, tailor, carpenter or jeweller. Choose it, bring the materials and
the coins, and collect it in 1 to 3 days. A master's work comes out fine or great.

**How it works:**
- **The order** is kept on the villager: the item, the day it's due, its quality.
- **Ranks.** Villagers rank up with days of work: novice, journeyman, master. A master makes great work 25% of the
  time.
- **Quality** uses the existing roll (`sim/weapon_quality.h`).

### B6.5 A purse, and a bank (small)

**You see:** coins go into a purse instead of filling bag slots. In towns, the moneylender keeps your savings. Money
in the bank isn't lost when you die, and any town's bank can pay it out.

**How it works:**
- **The purse** is a number in your stats. Picking up coins adds to it, and shops take from it. The coin item stays
  valid for chests and trades.
- **The bank** is one account shared by every town.

### B6.6 The carter's crate (small)

**You see:** a crate by your home. Whatever you put in it, the village carter collects at dawn, and pays you the
village's price less 15%.

**How it works:**
- **Needs** a village within 300 blocks, joined by a road.
- **At dawn** (and in catch-up), the items become coins, in the crate or the bank.
- **Prices.** It counts as selling in that village, so prices drop as in B6.1.

### B6.7 Appraising finds (small)

**You see:** some finds from dungeons and digs come unknown: a tarnished ring, a dull gem, an old coin. The jeweller
appraises them for a coin, and they turn out to be worth far more, or to be magic.

**How it works:**
- **Unknown variants** roll when loot is made.
- **Appraising** reveals one of: plain (sells for 5 to 20), valuable (50 to 200), or a trinket with a gem socket.

### B6.8 Haggling (small)

**You see:** on the shop screen you can offer less.

**How it works:**
- **Offers.** Up to 20% below the price.
- **Success chance:** 0.5 + 0.05 × standing tier + 0.03 × hearts (B5.1) − 0.025 × each percent asked off.
- **Failure.** That item costs 2% more for a day.
- **Once** per item per day.

---

## B7. Reputation and factions

**What we have now.** Standing with each village, per player, in seven tiers. It rises with errands, trade (capped
daily) and defence, and falls with theft. It opens lessons, a house, a statue and free waystone travel.

### B7.1 Word travels between villages (small)

**You see:** what you do in one village is heard in its neighbours. Save a village from a raid and the next village
over greets you warmly. Get caught stealing and the whole valley hears.

**How it works:**
- **Spreading.** Each change in a village's standing spreads 30% of itself to villages within 800 blocks, and 20% to
  those within 1,600, after 1 to 2 days.
- **Theft** spreads at 50%.
- **A toast** says "Word of your deeds has reached Holloway."

**Ties in:** `npcRep`, the village list.

### B7.2 Guilds (medium to large)

**You see:** towns have guild halls: the Miners' Guild, the Hunters' Lodge, the Mages' Circle, the Merchants' League,
the Sailors' Brotherhood. Join one or several, and rise through the ranks by doing their kind of work. Each rank opens
guild wares, a title and a guild perk.

**How it works:**
- **Earning guild points:**
  - Miners: ore delivered to the guild, deep dungeon floors;
  - Hunters: elites, bounties, pelts;
  - Mages: spells learnt, tomes delivered, rifts sealed;
  - Merchants: coins earned trading, caravans escorted;
  - Sailors: distance sailed, wrecks found.
- **Ranks** at 50, 150, 400 and 1,000 points: Initiate, Member, Journeyman, Master.
- **Rank 2 perks:**

  | Guild | Perk |
  |---|---|
  | Miners | 10% less tool wear |
  | Hunters | elites' tracks shown on the map |
  | Mages | 5% less mana for one school |
  | Merchants | shop prices 5% lower |
  | Sailors | free ferries |

- **Weekly contracts.** Each guild posts harder, better-paid jobs on its board.

**Ties in:** the quest board framework, town templates (a guild hall piece), titles (B7.6).

### B7.3 Creature factions you can make peace with (medium to large)

**You see:** some folk of the wild are not plain monsters: the pig-folk of the Ember Depths, the witches' coven, the
Skylands' winged folk, the drowned's sea-kin, the rift's cultists. Each has its own standing with you. Trade with
them and do their tasks, and they stop attacking. Harm them and they hunt you. Siding with one may anger its rivals.

**How it works:**
- **Standing** from −100 to 100 per player, per faction. Creature types get a faction tag in `data/mobs.json`.
- **Behaviour:**
  - below −20: hostile on sight;
  - −20 to 20: neutral (they attack only if attacked);
  - above 20: friendly (you may enter their camps and trade).
- **Changes:**
  - killing one: −5 with that faction, +2 with its rivals (a table of rivals);
  - a gift of something they like: +3, once a day per camp.
- **Camps.** Each faction has a camp structure with a trader and someone who gives tasks.
- **Rivals.** For example, the pig-folk and the ghouls. Witches and villagers dislike each other: each witch task you
  take costs 1 village standing.

**Ties in:** target choice in the creature AI (`mobai`), structures, the quest framework, mob levels.

### B7.4 Rival villages and disputes (medium)

**You see:** two neighbouring villages may quarrel over a field, a stream or a stolen ram. You can settle it: side
with one (its standing up, the other's down), or find a fair answer that pleases both a little. A settled feud stays
settled. One left alone grows: the rivals stop trading with each other, and their prices rise.

**How it works:**
- **A dispute** starts between two villages within 1,000 blocks about every 20 days, as a two-step chain of errands.
- **The outcome** moves both standings, and a relation value between the two villages. That value nudges regional
  prices (B6.1) and decides whether they help each other in raids.

**Ties in:** `villager_social` (they already have threads about each other), word quests.

### B7.5 The outlaw's road (medium)

**You see:** once you're Wanted in villages, outlaws warm to you. A hidden bandit camp sells stolen goods cheap, buys
what you've taken, and offers shady jobs: steal a ledger, free a prisoner. A bounty hunter may come after you.

**How it works:**
- **Bandit standing** comes from being Wanted, and from theft.
- **The camp's fence.** Items tagged stolen (`village_theft`) can only be sold here, or given back.
- **Bounty hunters.** Wanted in two or more villages, a named hunter (an elite) appears near you every few days.

**Ties in:** `village_theft`, elites, factions (B7.3). It gives players a darker road to walk if they want one.

### B7.6 Titles and heraldry (small)

**You see:** standing, guild ranks, mastery and deeds give you titles: "Friend of Ashford", "Master Miner",
"Peacemaker of the Vale", "Dragonbane". Pick one to show under your name. At Hero standing, a village grants you the
right to fly your own banner over your house, and villagers salute it.

**How it works:**
- **Titles** are a list in your stats; the one you pick shows on your name tag and in chat.
- **Your arms** are a banner pattern registered to you (banner patterns exist). Villagers' greetings mention it.

**Ties in:** achievements, deeds, mastery (B1.4).

---

## B8. Crafting and smithing

**What we have now.** Hands-on stations everywhere. Anvil smithing toward a target with eight moves. The forge
(charcoal, bellows, temperatures). The bloomery. Casting in molds from fired vessels. Knapping. The pit kiln,
charcoal pits, the quern, spinning, sealed barrels, the leather chain. Heat that tools carry. Weapon quality rolls.
Repairs at the anvil. The crafting guide.

### B8.1 Maker's marks and masterworks (small to medium)

**You see:** things you make carry your name. A smith at high level who lands the anvil's target exactly may make a
masterwork: +10% to its stats, and a name ("Ashford Steel, by <your name>"). Villagers pay more for masterworks, and at high
standing they recognise your mark.

**How it works:**
- **The mark.** An item tag `"maker"`.
- **Masterwork chance** on an exact anvil finish = Smithing level / 400 (25% at 99).
- **Sale value** ×1.5.

**Ties in:** `sim/anvil.h`, `sim/weapon_quality.h`.

### B8.2 Salvage at the grindstone (small; open from the combat list)

**You see:** break old gear back into some of its materials.

**How it works:** returns 50 to 75% of the materials, by Smithing level. Enchanted gear also gives a little
experience.

### B8.3 A jeweller's bench, and trinket slots (medium)

**You see:** rings, amulets and charms, made at a jeweller's bench and worn in their own slots: two rings, one amulet.
Our charms move into those slots.

**How it works:**
- **Making them.** From lost-wax blanks (B4.8) or cast metal, with a gem set in a socket (gems exist).
- **What they give.** Small bonuses: +1 heart, +5% mana, +3% move speed and so on.

**Ties in:** the gem sockets in `sim/spell_items.h`, the charm slot, metalwork. (Trinket slots were also on the
combat list.)

### B8.4 Station add-ons (small)

**You see:** set extras beside a station to improve it.

**How it works:**

| Add-on | Placed by | Effect |
|---|---|---|
| A vice | the anvil | the target window is ±1 wider |
| A tool rack | any station | tools wear 10% less there |
| A lamp over the bench | any station | 10% faster work |
| A quench trough | the forge | the existing quench bonus with no bucket needed |

### B8.5 Workshop rooms (small; after the room finder)

**You see:** a room with three or more stations of one craft becomes a workshop.

**How it works:** in a workshop, that craft gives +10% experience and +5% on quality rolls. The room's name shows
when you enter.

**Ties in:** the room finder (B10.1).

### B8.6 Learning by handling (small)

**You see:** picking up a new material for the first time shows a toast, "You could make: …", and marks those
recipes as new in the guide.

**How it works:** uses the guide's data (`ui/guide_screen.cpp`) and the first-time hints.

### B8.7 Mending in the field (small)

**You see:** a whetstone puts edge back on a blade, and a sewing kit mends cloth and leather, anywhere.

**How it works:** each restores 15% durability, up to a cap of 80% of the item's full durability. They don't replace
the anvil.

---

## B9. Cooking

**What we have now.** The campfire, the cooking grill, the smoker grid. 87 foods, many dishes with effects
(regeneration, strength, speed, curing poison). Cooking as a skill. Mead in the barrel.

### B9.1 The cooking pot (medium)

**You see:** hang a pot over a fire, put in whatever you have, and you get a dish named for what went in: "Venison and
Carrot Stew", "Berry Porridge". The better the mix, the better it heals and the stronger its buff.

**How it works:**
- **Recipes by roles.** A recipe names roles, each with a minimum and maximum count:
  - stew: 1 or 2 of any meat, 1 to 3 of any vegetable, 1 water;
  - porridge: 2 grain, 1 milk or water, 0 to 2 fruit;
  - soup: 1 to 4 vegetables, 1 water;
  - pie: 1 flour, 1 to 3 fruit or meat.
- **The name** comes from the main ingredients.
- **Healing** = the sum of the ingredients' own healing × 1.2.
- **The buff** comes from the strongest-tagged ingredient (honey → its honey effect; pepper → a warming buff; fish →
  water breathing for 30 s).
- **Unknown mixes** that fit no recipe make "Mystery Mush": heals 2.
- **Cooking time** 30 s on a hot firepit.

**Ties in:** the firepit (`sim/firepit.h`), the cauldron, the Cooking skill.

### B9.2 Dish grades (small)

**You see:** dishes come plain, fine or prize, like crops (B2.2).

**How it works:**
- **The grade** comes from the average grade of the ingredients, + Cooking level / 200.
- **Effect.** Fine heals 25% more and its buff lasts 25% longer. Prize: 50% more and 50% longer.

### B9.3 A hearty meal: one meal buff at a time (small to medium)

**You see:** a proper meal leaves you "Hearty" for a while. Snacks just heal. Nothing bad ever happens if you don't
eat.

**How it works:**
- **One at a time.** Meals have a Hearty buff that lasts 10 to 20 minutes. A new meal replaces the old buff.
- **Buffs by dish** (ours):

  | Dish | Hearty buff |
  |---|---|
  | Miner's Pie | +10% mining speed |
  | Fisher's Chowder | bites come 15% sooner |
  | Smith's Breakfast | +10% Smithing experience |
  | Ranger's Trail Mix | +10% bow damage |
  | Scholar's Tea | +10% mana recovery |
  | Harvest Bread | +1 extra crop 10% of the time |

**Ties in:** effects, food data.

### B9.4 Learning recipes (small)

**You see:** you learn recipes from villagers' letters (B5.1), from cookbooks found in dungeons, and by experimenting:
a new mix that fits a recipe teaches it.

**How it works:** a known-recipes list in your stats. The guide shows known dishes, and "?" for unknown ones in the
recipes you've seen.

### B9.5 A kitchen worked by hand (medium)

**You see:** an oven, a counter and a stove you work in the world, the way the furnace grid works: lay out the
ingredients on the counter, knead, slide the dish into the oven, take it out.

**How it works:** it follows the furnace grid (`sim/furnace_grid.h`) and the station-work code.

### B9.6 Cheese, and a cellar for ageing (medium)

**You see:** milk becomes butter in a churn and cheese in a press. Cheese wheels and wine casks set down in a cool
cellar get better as they age.

**How it works:**
- **Butter.** One milk bucket gives 2 butter.
- **Cheese.** One milk bucket gives a cheese wheel.
- **Ageing.** A cellar is an enclosed room, at least half below ground (the room finder). In a cellar, cheese ages
  from young to mature (6 days) to vintage (12 days); wine ages the same way. Each step heals more and sells for more.
- **No spoiling.** Food never goes bad.

### B9.7 Feasts to share (small)

**You see:** big dishes set on a table (a roast, a pie, a cake) that anyone can take a slice from. Each slice gives
the feast's buff.

**How it works:** a feast has 8 slices, and its buff applies to whoever eats a slice. It's good for multiplayer and
for festivals.

### B9.8 Salt and spices (small)

**You see:** salt pans by the sea, and herbs and spices from the garden and from caravans, seasoning your dishes for
an extra effect.

**How it works:** salt adds +1 healing to any dish. Each spice adds a small buff (pepper: cold resistance; herbs:
+10% regeneration). Salt comes from evaporation pans: a seawater block in the sun gives salt every in-game day.

---

## B10. Building and homes

**What we have now.** Smooth land you can dig and rebuild as land or cubes. Placing things exactly where you aim, at
any angle. A chisel that cuts blocks into eighths. Painted planks. Moving structures (hinges, sliders, lifts).
Furniture with seats. The Hero's house. Sorting and storage blocks.

### B10.1 The room finder and comfort (medium; many other ideas build on it)

**You see:** a home that's comfortable earns a comfort level when you look round it: Bare, Plain, Cosy or Fine. A
comfortable room gives a longer Rested buff (B1.3), happier newcomers (B5.4), greenhouses (B2.5), cellars (B9.6) and
workshops (B8.5).

**How it works:**
- **Finding a room.** A flood fill from a point, up to 1,500 cells, stopping at solid blocks, doors and glass. It
  counts as a room if it is closed (no gap to the sky or outside). Rooms are cached and checked again when a block
  inside or on the edge changes.
- **Comfort points:**
  - +2 a bed;
  - +2 a lit hearth;
  - +1 for each different kind of furniture, up to 8;
  - +1 a rug;
  - +1 a painting or banner;
  - +1 for each plant pot or flower, up to 3;
  - +1 a window.
- **Comfort levels:** fewer than 4 points is Bare; 4 to 7 Plain; 8 to 12 Cosy; 13 or more Fine.

**Ties in:** the hearth check in `sim/camping.h` (it already finds a hearth and its chimney).

### B10.2 Blueprints (large)

**You see:** at a drafting table, copy a building you've made into a blueprint. Place the blueprint anywhere and a
see-through ghost of the building appears. Fill it in from your bag, or hand it to a village builder, who builds it
from a chest of materials you leave.

**How it works:**
- **Copying.** Mark a box of up to 32×32×32 blocks. The blueprint item stores its blocks, which way they face, and
  what they're made of (the same format as moving structures' bodies).
- **The ghost.** Drawn as translucent blocks, showing which blocks still need material.
- **Building it yourself.** Fill it block by block, or "fill this layer" from your bag.
- **A builder.** For hire through a commission (B6.4): 5 blocks a minute, taken from the chest.
- **Sharing.** Blueprints can be shared between players.

**Ties in:** moving structures (`sim/moving.h` keeps a body's blocks and records), the builders.

### B10.3 Finer carving (medium to large)

**You see:** a fine chisel carves a block into a 4×4×4 grid, not just eighths: steps, mouldings, window frames.

**How it works:**
- **Storage.** 64 bits per carved block, an extension of the eighths mask the chisel already keeps.
- **Collision** uses the union of the boxes that are left.
- **Drawing.** Fine for the mesher, since blocks are already 32 micro-voxels across.

**Ties in:** the chisel, `world/shapes`, rotation (`sim/rotate.h` already turns carved corners).

### B10.4 Scaffolding (small)

**You see:** scaffolding you climb fast and knock down in a second. It stands up to 8 blocks out from a support, and
breaking the bottom brings the whole lot down.

### B10.5 Furniture with a style (small)

**You see:** furniture comes in style families (rustic, noble, mage, nautical, desert). A room furnished in one style
reads as that style.

**How it works:** each piece of furniture has a style tag. A room with four or more pieces of one style gets +2
comfort. Themed-build errands (B5.5) ask for a style.

### B10.6 A plot, or a house, in a town (small to medium)

**You see:** at Friend standing, the elder sells you a plot (60 coins) or an empty house (200 coins) in their town.
You don't have to wait for Honoured to get the gift of a house.

**How it works:** it uses the existing records of houses and homes.

### B10.7 Showing off your finds (small)

**You see:** display cases, armour stands and mannequins for showing your finds, so collections (B11.4) can be shown
at home.

---

## B11. Exploration and collections

**What we have now.** Places found as you walk near them, with experience and map marks. Treasure maps with a buried
chest. Filled maps and a minimap. Waystones. The journal of places. The story as journal chapters. The Compendium of
creatures. Exploring as a skill.

### B11.1 Digging up the past, and a museum (medium)

**You see:** dig sites near ruins, barrows and old camps have patches of disturbed soil. Brush them carefully and you
find artefacts: pottery shards, old coins, tools, fossils. Clean them at the curator's table and give them to the
village museum. Rewards come at milestones.

**How it works:**
- **Dig sites** are a new small structure: 3 to 8 disturbed blocks.
- **Brushing.** A brush, held on a block for 2 to 4 s, takes away a layer at a time. Too hard (no pause) and the find
  may crack.
- **Finds** come from a table by land and site, with about 40 kinds of artefact and 20 fossils.
- **The museum.** In libraries, or as a village project (B5.3). The curator gives:
  - a reward at 10, 25 and 50 donations: decor, a rare sapling, a unique trinket;
  - Exploring experience for each first donation.
- **Fossils** can be assembled into skeleton displays.

**Ties in:** structures, collections, the brush (the paintbrush shows how the tool fits).

### B11.2 Challenges for each land (small to medium)

**You see:** the journal lists four to six challenges for each land: "Ride a minecart through a desert temple", "Catch
a fish in an oasis at night", "Climb the tallest spruce in the boreal forest". Finish a land's set for a keepsake and
a talent point.

**How it works:** like achievements, but grouped by land, with the reward through deeds (`sim/deeds.h`).

### B11.3 Vistas (small)

**You see:** high places with a view are marked by an old stone cairn. Reach one and the map fills in round it for 128
blocks, with Exploring experience.

**How it works:** about one cairn per 1,000×1,000 blocks, on peaks. It uses the map explorer to draw the area.

### B11.4 Collections (small to medium)

**You see:** a collections book with pages for fish, insects (butterflies, fireflies, beetles), fossils, artefacts,
crops and seeds, bee strains, and paintings. Each page rewards you when complete.

**How it works:** a "seen or owned" set in your stats. Each page gives a keepsake, a title (B7.6) and a deed point.
Jars already catch fireflies, and butterflies fit the same way.

### B11.5 Lore pages (small)

**You see:** torn pages in ruins and dungeons tell the world's history and the people who lived there, gathered into
books in the journal.

**How it works:** sets of 5 to 10 pages. A finished book gives a clue to the story or a hidden place.

**Ties in:** the journal, the story chapters.

### B11.6 Points of interest along the way (small to medium)

**You see:** small set-pieces between the big places: a broken cart with a lost letter, a hermit's hut, a ring of
standing stones that hum at night, a hunter's camp, a forgotten grave with flowers.

**How it works:** small structures, about one per 400×400 blocks. Each has a little story or a short job attached,
found as a place.

**Ties in:** `gen/structures_poi.cpp` already places points of interest; this adds stories to them.

---

## B12. Fishing

**What we have now.** A relaxed kind of fishing: cast, a float that bobs, bubbles as a fish comes, strike in time.
Catches by water and temperature, fish sizes, junk and treasure. Village fishers. Jars for fireflies and
butterflies.

### B12.1 Fish ponds (medium)

**You see:** dig a pond, put in one fish you've caught, and it breeds. A full pond gives roe and fish now and then. To
grow past certain sizes, the pond asks for something: a bucket of mud, a particular plant.

**How it works:**
- **Breeding.** A pond starts with one fish and gains one every 2 to 4 days (fish kinds differ).
- **Requests.** At 3, 6 and 9 fish, the pond asks for an item before it will grow again. The request shows when you
  look at the pond.
- **What it gives.** Roe at 3 fish, a fish now and then from 5, a rare item at 10.
- **Ageing roe** in the cellar (B9.6) turns it into a delicacy.

**Ties in:** the catch-up clock, fish items.

### B12.2 Bait and tackle (small)

**You see:** worms from digging dirt, insects and dough as bait. Lures and floats you can change.

**How it works:**
- **Bait** makes bites come 20 to 40% sooner, and favours some fish (worms for river fish, shrimp for sea fish).
- **Lures** last 50 casts and raise the chance of the biggest sizes.

**Ties in:** `sim/fishing.h`.

### B12.3 Traps for crabs and lobsters (small)

**You see:** a baited trap set in water gives a crab, a lobster or shellfish each dawn.

**How it works:** one catch per dawn while it has bait (one bait lasts 3 catches). Lobsters exist as creatures; this
adds their catch.

### B12.4 Legendary fish (small to medium)

**You see:** each land has one legendary fish that bites only under the right conditions: rain, night, deep water, a
season.

**How it works:** six to eight legends. Each has a hard bite (a short strike window) and a unique trophy. Rumours at
the inn hint at them (B5.8).

### B12.5 Fishing crates (small)

**You see:** sometimes the catch is a crate, filled with things from that land.

**How it works:** a 5% chance instead of a fish. The crate's loot table follows the land. A Fishing perk can raise the
chance.

### B12.6 Record boards and trophies (small)

**You see:** the inn keeps a board of the biggest fish caught in the village. Mount your best catch on your wall.

**How it works:** fish sizes already exist; the board keeps the top 5 per kind.

### B12.7 Drying and smoking fish (small)

**You see:** a drying rack, and the smokehouse, turn fresh fish into dried and smoked fish that heal more.

**How it works:** the drying rack is a block with four slots and takes one in-game day; the smoker grid already
exists.

---

## B13. Boats, ships and vehicles

**What we have now.** Minecarts, rowboats, sailboats and a sailing ship that uses the wind. A carriage pulled by a
horse. The elytra. Moving structures (hinges, sliders, lifts). Riding with saddles and gear.

### B13.1 Building a ship on a slipway (medium to large)

**You see:** build a ship in stages on a slipway: lay the keel, raise the frames, plank the hull, step the mast, rig
it. Each stage needs materials. Then knock away the chocks and launch it.

**How it works:**
- **The slipway** holds a construction record: 5 stages, each with its list of materials and how long it takes.
- **Ships:**
  - a sloop: fast, small hold, crew of 1;
  - a cog: slow, big hold;
  - a carrack: fast enough, a big hold, room for 2 cannons.
- **Each ship's numbers:** speed, how close to the wind it can sail, the size of its hold, and its hit points.

**Ties in:** the ship in `sim/vehicles.h`, the wind.

### B13.2 Ships you build yourself, with a ship's wheel (large)

**You see:** build any ship you like out of blocks, place a ship's wheel, and use it. Your build becomes a ship that
sails: sails catch the wind, and the hull floats if it's light enough.

**How it works:**
- **What moves.** Everything joined to the wheel by glue (up to 512 blocks, the moving-structures limit) becomes one
  body.
- **Floating.** Each block has a weight and a buoyancy (planks float, iron sinks). It floats if the total is less than
  the water the hull holds out.
- **Speed** comes from the area of sail blocks × the wind's strength × the angle between the wind and the sails.
- **Setting it back.** When anchored and stopped, it is set back into the world as blocks, the same way the moving
  bodies are.

**Ties in:** `sim/moving.h`, `sim/moving_piece.h` (512 blocks), the wind, the ship's existing physics.

### B13.3 Airships over the Skylands (large; after B13.2)

**You see:** the same, in the sky: a gasbag or a lift crystal raises your craft, propellers or sails drive it. It's
the natural way to travel between the Skylands' islands.

**How it works:** lift blocks give lift points. It rises when lift is more than weight. Steer with the wheel; go up
and down with jump and sneak.

### B13.4 Cargo and trade runs (medium; after B6.1)

**You see:** load crates of goods on your boat or carriage and sell them in a far village for more.

**How it works:** loading carried things already works (`loadVehicle`). Each crate holds 27 stacks. With regional
prices (B6.1), runs between villages that want what the other makes pay well.

### B13.5 A crew (medium)

**You see:** hire villagers as crew. A helmsman steers to a mark on the map. A lookout spots wrecks and treasure. A
cook gives the whole crew a buff on long voyages. A gunner mans a cannon.

**How it works:**
- **Crew stand** at marked stations on the ship.
- **What each gives:**

  | Crew | Gives |
  |---|---|
  | Helmsman | sails to a map pin on their own |
  | Lookout | wrecks within 64 blocks shown on the map |
  | Cook | a Hearty buff (B9.3) after 5 minutes at sea |
  | Gunner | fires at hostile ships and sea creatures |

- **Wages:** coins a day.

### B13.6 Harbours and ferries (small to medium)

**You see:** port villages have a harbour master who sells and repairs boats. A ferry runs between ports for a few
coins: you sit and watch the coast go by, or skip ahead.

**How it works:** the ferry is a ship sailed by a villager along a fixed route. You can skip the voyage like waystone
travel, with a fade.

### B13.7 Rafts (small)

**You see:** early in the game, lash four logs with rope into a slow raft for crossing rivers.

**How it works:** speed 60% of a rowboat's. It can't go out on open sea in storms.

### B13.8 Climbing the rigging (small)

**You see:** you climb a ship's ratlines like a ladder. It costs stamina, and climbing is quicker with a Sailor origin
(B1.1).

---

## B14. World events

**What we have now.** Raids on villages (scaled to the rift), weather fronts, local weather, lightning, optional
seasons, Halloween and Christmas creatures, New Year fireworks, the watcher.

All events below are announced (a sky change, a sound, a toast), have a timer, and are listed on a calendar screen
(B15.11).

### B14.1 The Red Moon (medium)

**You see:** about every 12 nights the moon rises red. Twice as many monsters spawn, and a few are stronger. Villages
ring their alarm bells and shut their gates. Red Moon foes drop crimson shards, for special gear.

**How it works:**
- **Spawning.** The spawn cap × 2. 20% of foes are elites.
- **Shards** drop at 15%.
- **Safety.** You can still sleep, as long as no foe is within 16 blocks. No flying foes are added.
- **The rule.** A world rule, "Red Moon", turns it off.

### B14.2 Starfall nights (small)

**You see:** on clear nights, now and then, shooting stars fall and land as glowing star fragments you can collect: a
magic ingredient.

**How it works:** 20% of clear nights. 5 to 10 fragments fall within 200 blocks of each player and stay until dawn.

### B14.3 A meteor strike (medium)

**You see:** a flash and a boom far away. A meteor has made a crater with a new ore in it: sky iron, for light, strong
gear.

**How it works:**
- **When.** About every 20 days.
- **Where.** 300 to 800 blocks from a player, on new land or far from builds (never within 64 blocks of a placed
  block).
- **The crater.** A 9 to 15 block crater with 20 to 40 sky iron ore and a glow. Marked on the map.

### B14.4 Guarded caches in the wild (small)

**You see:** "A bandit stash has been seen nearby." A small camp with a chest appears 32 to 64 blocks from you, with
guards. Clear it within 30 minutes, or it moves on.

**How it works:** a temporary structure placed on free ground and removed afterwards, leaving the land as it was.

### B14.5 A rift breach near a village (medium)

**You see:** a breach opens near a village in three stages. Rift creatures pour out in waves, and the village calls
for help. Seal the breach to win standing and rift fragments.

**How it works:**
- **The stages:**
  1. Small spawns for 3 minutes.
  2. Bigger waves for 3 minutes.
  3. A rift elite. Beating it seals the breach.
- **When.** Only after the story has reached the rift. It is the story's danger reaching the villages.

**Ties in:** the rift, raids.

### B14.6 Migrations (small)

**You see:** for a day, a herd of deer, bison or moose crosses the region on a set path. Hunters do well, and the
Hunters' Lodge (B7.2) pays a bonus.

**How it works:** 8 to 20 animals spawn on one side of the area, about every 10 days, and walk to the far side.

### B14.7 The harvest moon (small)

**You see:** on the full moon nearest the autumn harvest (or every 28 days with seasons off), crops grow twice as fast
that night, and fireflies swarm.

### B14.8 A ghost ship (small to medium)

**You see:** on foggy nights at sea, a ghost ship sails by. Board it to fight its spectral crew and take its captain's
chest.

**How it works:** a ship body that drifts on a path and fades at dawn. It's a sea-going counterpart to the Labyrinth.

### B14.9 A wandering champion (small)

**You see:** a named foe roams the land, attacking travellers. Bounties for it appear on every board in the region.

**How it works:** it reuses the named foes from the quest board, roaming the roads instead of one haunt.

---

## B15. UI and quality of life

**What we have now.** Sorting (the middle mouse button, or the pad stick click). Quick-stacking into one chest (sneak
and use). The crafting guide with "lay it out". A minimap and a map screen. The journal's "What next" page and
first-time hints. Split screen. Full controller support.

### B15.1 Quick stack to nearby chests (small)

**You see:** one button puts everything you carry that's already in a nearby chest into that chest, for every chest
within 8 blocks. Items fly to their chests.

**How it works:**
- **Reach.** Chests and barrels within 8 blocks that you can open and see.
- **Skipped.** Hotbar items and locked slots (B15.6) are never moved.
- **Particles** show each item's path.
- **Village chests** count as theft (`village_theft`).

### B15.2 Craft from nearby storage (small to medium)

**You see:** at a crafting station, recipes can use materials in chests within 8 blocks, as if they were in your bag.

**How it works:** the crafting screen's ingredient count includes nearby containers. Crafting takes from your bag
first, then from the nearest containers.

### B15.3 Search your storage (small)

**You see:** type or pick an item, and every chest within 32 blocks that holds it glows for 10 seconds.

**How it works:** containers are already block entities, so it's a scan of loaded ones nearby.

### B15.4 Pin a recipe (small)

**You see:** pin a recipe in the guide, and the HUD shows what you still need, ticking off as you gather it.

### B15.5 Refill the hotbar (small)

**You see:** when a stack in your hotbar runs out (torches, blocks, arrows), the same item moves in from your bag.

### B15.6 Locked slots (small)

**You see:** lock a slot. A locked slot is never sorted, quick-stacked or thrown.

### B15.7 Chest labels (small)

**You see:** write a label on a chest, or set an item on its front as a sign, shown over the lid.

### B15.8 Item look-up (small)

**You see:** on any item, see "Made from", "Used in" and "Dropped by" (the Compendium knows the drops once you've
unlocked them, B1.5).

### B15.9 Job markers on the compass and the HUD (small)

**You see:** jobs you've taken show a marker on the compass, and their distance at the edge of the screen.

### B15.10 Gear loadouts (small)

**You see:** save two or three sets of armour and hotbar, and swap between them with one key: mining, fighting,
farming.

### B15.11 A calendar screen (small)

**You see:** a calendar in the journal showing festivals, birthdays, market days, the next Red Moon, and seasons.

### B15.12 A message log (small)

**You see:** a scrollable list of recent toasts and events, so nothing you missed is lost.

---

## B16. Multiplayer

**What we have now.** LAN and a dedicated server. Split screen for up to four. Shared jobs and party kills. Each
player's own standing and progress. Graves.

### B16.1 Land claims (medium)

**You see:** set a claim banner to protect an area: others can't break, build or open chests there unless you let
them. Claims show on the map.

**How it works:**
- **Size.** A claim is a 32×32 column at first. More claims come with level or coins.
- **Permissions:** owner, friends (build and use), guests (doors only).
- **Server limits** on how many claims each player can have.

### B16.2 Parties (small to medium)

**You see:** form a party. Party members' health shows on your HUD, their marks show on your map, and kills share
experience.

**How it works:**
- **Shared experience.** For a kill within 48 blocks, each member gets 60% of the full experience (so a party earns
  more in all, but each less).
- **Jobs** taken are shared, as now.

### B16.3 A trading window (small)

**You see:** trade with another player in a window. Both put in items and coins, and both confirm.

**How it works:** the trade goes through the host, and it is cancelled if anything changes after a confirm.

### B16.4 PvP choice and teams (small)

**You see:** a world rule turns PvP off, on, or on by choice (each player toggles it in their sheet). Teams are
colours: teammates can't hurt each other.

### B16.5 Mail and parcels between players (small)

**You see:** send a letter or a parcel to another player's mailbox (B5.6), even when they're offline.

### B16.6 Loot for each player (small)

**You see:** each player gets their own roll of a dungeon chest (A3.11).

### B16.7 Fellowships (medium)

**You see:** players form a fellowship with a name and a banner. It has a shared chest at a hall you build, and a
fellowship title.

### B16.8 Events scaled to the players (small)

**You see:** raids, breaches and bosses grow with the number of players nearby. A fight is fair alone, and still a
challenge for four.

**How it works:** foes' health × (1 + 0.5 × (players within 64 blocks − 1)), and waves +1 foe per extra player.

---

# Part C: the top 15 across everything

In priority order. The first four are the owner's three focus areas, because they are the foundations other ideas
build on.

1. **Day plans as data, with use points** (A1.1, A1.2). Every townsfolk behaviour after this is data, not code: the
   weather, meals, music, shopping, festivals.
2. **Dungeon piece kits and the build loop** (A3.1 to A3.3). New dungeons from hand-made pieces, with caps on dead
   ends and loops.
3. **Furnishing markers and workshops for each trade** (A2.4, A2.5). Interiors that fit who lives there and vary
   every time. The townsfolk's work cycles need these stations.
4. **Progress through a dungeon, and encounters** (A3.7, A3.8). Depth bands, a prep room, a shortcut out, keys
   before their locks, rooms that spring to life.
5. **Meals at tables, and carrying and handing over** (A1.3, A1.4). The most visible "they live here" moments.
6. **Townsfolk notice and react to you** (A1.10). Head tracking, greetings by name, making way, reactions, favours.
7. **Quick stack to nearby chests, and crafting from nearby storage** (B15.1, B15.2). Small, and felt every session.
8. **Friendship with each villager, with gifts** (B5.1). A personal bond on top of village standing; marriage, mail
   and favours build on it.
9. **The village calendar and festivals** (B5.2). Something to look forward to. Uses day plans, grades and the shows.
10. **The hive box: strength, smoker, swarms, pollination** (B4.1 to B4.5). Turns our bees into a real craft that
    feeds farming.
11. **Animal contentment and produce grades, with coops and barns** (B3.1, B3.2). Care that pays off.
12. **Soil richness, rotation and crop grades** (B2.1, B2.2). Gives farming decisions; grades flow into cooking,
    shops and the fair.
13. **Houses from parts, and following the land** (A2.3, A2.8). Endless house shapes; villages that hug the hills
    on Smooth land.
14. **Traps and puzzles** (A3.9, A3.10). Dungeons you think through, not just fight through. Built from redstone and
    moving structures we already have.
15. **Regional prices and caravans** (B6.1, B6.2). Gives coins, roads, carriages and ships a reason to be used.

**Close behind:** the cooking pot and the Hearty meal buff (B9.1, B9.3), village projects (B5.3), the room finder and
comfort (B10.1), origins (B1.1), the Red Moon and the meteor strike (B14.1, B14.3), digging up the past and the
museum (B11.1), land claims (B16.1).

**How the pieces join up.** Grades (crops, produce, dishes) link farming, husbandry, bees, cooking, shops and
festivals. The room finder links building, greenhouses, cellars, rested sleep and newcomers. Day plans and use points
link everything the townsfolk do. Building one of these first makes the rest cheaper.
