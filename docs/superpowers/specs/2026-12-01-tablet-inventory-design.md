# The tablet: inventory, gear and progression (design)

## Intent

The owner (2026-12-01): rework the inventory with inspiration from the side-on space sandbox for "the stats and pet stats
and active tech and stuff"; drop the skill trees for progression by gear ("better gear, and the gear levelling stays, and
tech upgrades and gem setting and stuff like that, but skill trees don't really work in my mind"); and replace the held
book with "a more glass tablet ... held by both hands and a little different, still our style and low poly ... tablet /
PDA over a book, and transparent", pointing at a reference (https://i.redd.it/pjmh3to93y5h1.jpg: a held handheld with a
chunky frame and a see-through blue glass screen; tabs along the top; the inventory as rounded tiles on the left; the
equipped gear as circles round a figure of the wearer on the right; the quick bar along the bottom; the world seen through
the glass).

## The tablet

- A low-poly tablet in the game's style (faceted, painted), held in both hands in front of you the way the book is held
  now (the same hands, the same opening and closing, the same controller flow), your real body holding it.
- Its screen is glass: the menus drawn on it see-through, the world behind visible and softly blurred and tinted, a faint
  glow and scan line; the frame chunky, with a light and a status lamp.
- The same layout as the book's pages (left and right halves), on glass instead of paper; tabs across the top for each of
  the book's sections plus the new ones.
- Where it's used: everywhere the book is used now (all its menus); the book itself stays an item for the story and lore.

## What's on it

- **Inventory and equipped:** items in rounded tiles on the left; on the right a figure of you (the low-poly body in what
  you wear) with circle slots round it for the clothes, armour, suit, back and the active tech.
- **Stats (gear-only progression):** health, energy, protection, damage, resistances, speed, air and warmth, each shown with
  where it comes from (each piece of gear, its level, its gems and its tech). No character levels: the skill trees, the
  1–99 skills and their perks, the paths and the six attributes go. Magic stays as spells and mana, its strength from staffs,
  robes and gems.
- **Active tech:** slots for the suit's movement and utility tech (a dash, a double jump, a roll, the jetpack's boost,
  a scanner...) found and made over time like the ship's parts, each with its own button on a controller.
- **Pets:** your companions' stats, gear and status.
- The other tabs carry over from the book: crafting, the map, the journal and quests, the recipe book, and so on.

## Existing worlds

Saved characters keep their gear and its levels; skill points and tree choices are simply set aside (nothing is lost that
the new system uses). The book's menus keep working until the tablet replaces them.

## Order

After the character creator merges (it adds the clothing slots the figure shows): the tablet model and its glass drawing,
the menus moved onto it, the equipped figure, the stats panel with the progression change, active tech, pets.

## As built (2026-12-01, branch tablet-inventory)

- **The tablet**: `prop:menu_tablet` (assets/prop_tablet.cpp, assets/tablet_model.h), a light steel case with a dark lip,
  thick grips, a cyan camera eye and an amber lamp, painted from the ship's skin pictures. Held in both hands at a menu
  (render/item_layers.cpp), at the left hip otherwise and in others' hands (render/char_layer.cpp), in the off hand at a
  station. Its glass (render/tablet_glass.h, assets/shaders/tablet_glass.glsl) shows the frame drawn so far behind it,
  blurred and tinted, a scan line, a sheen and a lit edge, with the menus over it. Options > User Interface > Menus on the
  Tablet (on by default) — off brings back the book.
- **The pages as glass** (ui/book.cpp, ui/theme.cpp): light writing on blue, slots as rounded glass tiles, the menu tabs
  as keys along the top of the glass (ui/ui_main.cpp glassTabs), a screen's sections as keys inside its right edge.
- **Inventory** (ui/inventory.cpp): the bag, backpack and the 2x2 crafting on the left; on the right the figure of you in
  what you wear with circles round it (armour, off hand, shield, quiver, suit, back, cape, charm, hook), the clothes row
  and the three tech slots.
- **Stats** (ui/tablet_screens.cpp, K): every number from sim/gear_stats.h with each source; **Tech**: fit and take off
  chips; **Pets** (the stable): each companion's attack, armour, speed, gear and what it's doing.
- **Progression by gear** (sim/gear_stats.h, sim/gear_level.h): the skills, perks, trees, paths, schools and the six
  attributes are gone; their shares moved onto the gear's own levels (a blow +40% at level 50, a tool's work +50%, each
  armour piece 5% more off a blow, burden halved by worn-in armour); creatures measure you by your gear (gearScore).
  Older characters keep their gear and its levels; their old levels are set aside under stats "setAside".
- **Active tech** (sim/tech.h, tools/port/tech_chips.py): Scanner (head, Y / d-pad right), Dash, Tumble, Jet Boost (body,
  the dodge button), Double Jump (legs, jump in the air); made at the ship's fabricator, sold at the waystation.
- **Clothes over the network**: playerInvJson "cl" and "te", the snapshot's "cl" (sent when they change).
