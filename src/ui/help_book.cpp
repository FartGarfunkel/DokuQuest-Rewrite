// ui/help_book.cpp — How to Play, written in the guidebook (ui/book.h): a bookmark per subject, the pages running on
// from one to the next. Opened from the title screen and the pause menu (makeHowToScreen).
#include "ui/ui.h"
#include "ui/book.h"
#include "client/app.h"
#include "core/tech_modules.h"
#include <string>
#include <imgui.h>

namespace dq {

namespace {
using namespace ui;

enum K { H, P, KEY, NUM, BUL, SUB };   // heading, paragraph, key row, numbered step, bullet, small heading
struct L { K k; const char* a; const char* b = ""; };
struct Section { const char* name; const char* icon; std::vector<L> lines; };

std::vector<Section> helpTextBase();
const std::vector<Section>& helpText() {
  static const std::vector<Section> S = [] {
    std::vector<Section> s = helpTextBase();
    static std::vector<std::string> keep;   // (the lines point at these)
    const auto& M = multitoolModes();
    keep.reserve(M.size() * 2);
    for (Section& sec : s) if (std::string(sec.name) == "Your ship, suit and multitool")
      for (const MtMode& m : M) { keep.push_back(m.name); keep.push_back(m.does); sec.lines.push_back({KEY, keep[keep.size() - 2].c_str(), keep.back().c_str()}); }
    return s;
  }();
  return S;
}
std::vector<Section> helpTextBase() {
  return {
  {"Welcome", "book", {
    {H, "Welcome to DokuQuest"},
    {P, "Every world here is one tall column: the Skylands float at the top, the Overworld is in the middle, the Nether lies under it and the End is at the very bottom. There are no loading screens between them \xE2\x80\x94 a portal is a window you walk straight through."},
    {SUB, "Your first days"},
    {NUM, "Punch a tree. Chop the base and the whole tree comes down."},
    {NUM, "Make a crafting table, then wooden and stone tools."},
    {NUM, "Smelt iron ore in a furnace (coal or wood burns as fuel) and make iron tools."},
    {NUM, "Build a shelter and light it before the first night: torches keep monsters from spawning."},
    {NUM, "Go deeper for diamonds, build an obsidian frame and light it to reach the Nether."},
    {NUM, "Fill a frame of glowstone with water to open the way up to the Skylands."},
    {NUM, "Find a stronghold, set twelve Eyes of Ender in its frames, and face the End."},
    {SUB, "Books you carry"},
    {P, "This guide is always in the pause menu. In the game, the menu tabs along the top (Q / E, or LB / RB) lead to your Journal, Skills, Spellbook, Stable and Achievements. Use a Travel Journal to see everything you've picked up so far and how each thing is made."},
  }},
  {"Keyboard & mouse", "compass", {
    {H, "Keyboard & mouse"},
    {KEY, "W A S D", "Move (double-tap W or hold Ctrl to sprint)"}, {KEY, "Space", "Jump \xC2\xB7 swim up \xC2\xB7 in Creative, double-tap to fly"},
    {KEY, "Shift", "Sneak: you won't walk off edges, and you chop one log at a time. Tap twice to crawl"},
    {KEY, "Left click", "Mine \xC2\xB7 attack. In Creative every click breaks a block"},
    {KEY, "Right click", "Place \xC2\xB7 use \xC2\xB7 eat \xC2\xB7 open"},
    {KEY, "Shift + right click", "Empty hand: pick up a chest, a furnace, a farm animal, a wolf, or your own tamed pet (a wild cat, fox or fish goes in a wicker basket). Look at a minecart or a boat and use to set a carried animal in it; sneak and use to lift it out. Holding something: set it down"},
    {KEY, "1\xE2\x80\x93" "9 \xC2\xB7 wheel", "Choose a hotbar slot"},
    {KEY, "Tab", "Bring the next row of your bag into the hotbar"},
    {KEY, "R", "Placing mode: vertical slabs, upside-down stairs and trapdoors"},
    {KEY, "F", "Swap main hand and off hand"}, {KEY, "E", "Inventory and crafting"},
    {KEY, "Q", "Drop the item (Ctrl + Q: the whole stack)"},
    {KEY, "M", "Look at your map"}, {KEY, "J \xC2\xB7 K", "Journal \xC2\xB7 skills and perks"},
    {KEY, "B \xC2\xB7 G", "Spellbook \xC2\xB7 change spell"}, {KEY, "Z \xC2\xB7 N", "Cast the right hand's spell \xC2\xB7 the left hand's"},
    {KEY, "H", "Your stable (Shift + H calls or sends home your favourite mount)"},
    {KEY, "T \xC2\xB7 /", "Chat \xC2\xB7 commands (/help lists them)"},
    {KEY, "F1 \xC2\xB7 F2", "Hide the HUD \xC2\xB7 take a screenshot"},
    {KEY, "F3", "Debug information"}, {KEY, "F5 \xC2\xB7 V \xC2\xB7 X", "Camera: first person, over the shoulder, behind, in front \xC2\xB7 swap shoulder"},
    {KEY, "Esc", "Pause"},
    {SUB, "In the books"},
    {KEY, "\xE2\x86\x90 \xE2\x86\x92 \xC2\xB7 wheel", "Turn the pages"}, {KEY, "Tab \xC2\xB7 bookmark", "Jump to the next subject"},
    {P, "Every key can be changed in Options \xE2\x86\x92 Controls."},
  }},
  {"Controller", "spyglass", {
    {H, "Controller"},
    {KEY, "Sticks", "Move \xC2\xB7 look (click the left stick to sprint)"}, {KEY, "RT \xC2\xB7 LT", "Mine \xC2\xB7 use"},
    {KEY, "A \xC2\xB7 B", "Jump \xC2\xB7 sneak (tap B twice to crawl)"}, {KEY, "Y \xC2\xB7 X", "Inventory \xC2\xB7 drop"},
    {KEY, "LB \xC2\xB7 RB", "Hotbar (in menus: the menu tabs)"}, {KEY, "D-pad down", "Swap hands"},
    {KEY, "Sneak + LB / RB", "Cast a spell"},
    {KEY, "Start", "Pause \xC2\xB7 on a second controller, join split screen"},
    {SUB, "In the books"},
    {KEY, "D-pad \xE2\x86\x90 \xE2\x86\x92", "Turn the pages"}, {KEY, "X", "Next bookmark"}, {KEY, "D-pad \xE2\x86\x91 \xE2\x86\x93 \xC2\xB7 A", "Choose a spell or a companion \xC2\xB7 use it"},
    {KEY, "B", "Close"},
    {SUB, "Touch"},
    {KEY, "Left thumb", "Move (push to the top edge to sprint)"}, {KEY, "Drag right side", "Look around"}, {KEY, "Tap", "Place \xC2\xB7 use"},
    {KEY, "Press and hold", "Mine (or hold the Mine button)"},
  }},
  {"Surviving", "golden_apple", {
    {H, "Surviving"},
    {P, "There is no hunger. Eating any food heals you on the spot \xE2\x80\x94 apples, berries and roast boar are your lifeline. You have ten hearts. Heart Crystals (from bosses) add one for good; charms in the charm slot add more while you wear them, or guard against fire, water and falls."},
    {P, "Under water, watch your air bubbles. Sprint while under water to swim. If you die, your body stays where you fell holding everything you carried, and you're given a compass that points to it: use your body (or walk into it) and each thing goes back to its own slot. Die again before you get there and the compass keeps pointing at the first body."},
    {SUB, "The night"},
    {P, "At night and in dark caves the monsters come out. Ghouls shamble at you, skeletons keep their distance and shoot, spiders climb walls and drop on you from cave roofs, and fuselings creep close, hiss and burst \xE2\x80\x94 back away when you hear one."},
    {P, "A good axe or sword can take a limb off: a ghoul without a leg crawls, a spider short of legs can't leap, a skeleton that loses its bow arm drops the bow."},
    {P, "Torches keep the dark away. Hold one in your off hand, or hang a torch or lantern on your belt hook and it lights everything around you as you walk."},
  }},
  {"Crafting & forging", "crafting_table", {
    {H, "Crafting"},
    {P, "Crafting works on the grid, the classic way: 2\xC3\x97" "2 in your inventory, 3\xC3\x97" "3 at a crafting table. Stuck? The recipe book beside the grid shows what you can make and can lay the ingredients out for you. A Travel Journal remembers everything you've carried and shows how each one is made."},
    {SUB, "The forge"},
    {P, "At the forge you make tool heads and blades from any metal or gem and fit them to handles, so one tool can mix materials. A tool or armour piece gains levels as you use it."},
    {SUB, "Metals and gems"},
    {BUL, "Copper, tin, iron, silver, gold, mithril and adamantite ores in the Overworld's rock; bronze and steel are alloys made from them."},
    {BUL, "Zanite (Skylands): the ore gives zanite gemstones \xE2\x80\x94 tools and armour a step past iron."},
    {BUL, "Gravitite (Skylands): smelt the ore into plates \xE2\x80\x94 as strong as diamond."},
    {BUL, "Thallasium (the End): smelt the ore into ingots \xE2\x80\x94 a little under iron, and light."},
    {BUL, "Ender ore gives ender shards, amber ore amber gems, and ambrosium ore ambrosium shards, which heal you."},
    {SUB, "The trommel"},
    {P, "Cobblestone round an iron mesh, over a row of logs. Fill its four slots with dirt, gravel, sand, clay, mud, soul sand, brimsand or sulphur, give it furnace fuel, and it sifts them one at a time: flint, clay, pebbles, olivine, quartz, crushed iron and gold, even ruby glass from brimsand. What it finds pops out of its left side, straight into a chest if you stand one there. Four pebbles make two cobblestone."},
    {SUB, "Workstations"},
    {P, "Anvils repair and join tools, the loom and smithing table dye and upgrade, the fletching table makes arrows, the stonecutter and sawmill cut blocks. A spyglass zooms; a compass and clock show their faces on screen when held."},
  }},
  {"The Nether", "netherrack", {
    {H, "The Nether"},
    {P, "Build a frame of obsidian (anything from 2\xC3\x97" "3 to 21\xC3\x97" "21) and light it with flint and steel, an Ember Igniter or fire. One step in the Nether is several in the Overworld."},
    {SUB, "Its seven lands"},
    {BUL, "Crags: ridges of netherrack and the odd tall spire."},
    {BUL, "Volcanic Islands: brimstone and brimsand islands with lava running between them."},
    {BUL, "Sulfur Pools: yellow brimstone round pools of acid. Acid eats at bare skin and wears your armour down \xE2\x80\x94 stay out."},
    {BUL, "Crystal Forest: great clear ruby-glass crystals growing out of the ground."},
    {BUL, "Crystal Plains: flat open ground between the crystals."},
    {BUL, "The Shelf: wide stepped terraces."},
    {BUL, "The Old World: grey ash dunes \xE2\x80\x94 what's left of a world that burned."},
    {SUB, "Who lives there"},
    {P, "Zombie pigmen walk in packs and leave you alone \xE2\x80\x94 until you hit one. Ghasts drift overhead; punch their fireballs back at them. Watch for magma and sulfur slimes, charred ghouls, scorched skeletons, crystal wisps among the crystals, ember fuselings on the volcanoes, and cinder wisps round the fortresses."},
    {SUB, "What to look for"},
    {P, "Fortresses, bastions, spires, ruined forges and bone pits stand out on the land. /locate finds the nearest one when commands are on."},
  }},
  {"The Skylands", "feather", {
    {H, "The Skylands"},
    {P, "A frame of glowstone filled with water from a bucket opens the way up. The Skylands are islands in the open sky \xE2\x80\x94 their waterfalls pour off the edges and vanish into the clouds far below."},
    {P, "Mine zanite for gemstones, gravitite for plates and ambrosium for its healing shards. Sky crystals make a Pocket Key to your own private dimension."},
    {P, "Don't fall: the Overworld is a long way down. Elytra let you glide down safely."},
  }},
  {"The End", "end_stone", {
    {H, "The End"},
    {P, "Strongholds hide deep in the Overworld. Their ring of twelve frames takes an Eye of Ender each; fill them all and the pool opens on the End."},
    {P, "The Ender Dragon circles the great pillars of the central island, healed by the crystals on top of them. Break the crystals first."},
    {P, "Beyond the central island lie the outer lands, with thallasium and ender ore, amber and strange forests. Elytra hang aboard the ships of the outer islands: wear them, jump from a height and glide."},
  }},
  {"Magic & skills", "apprentice_staff", {
    {H, "Skills"},
    {P, "Skills grow by doing: mining makes you a better miner, fighting a better fighter. Each level brings you closer to a perk. K shows them all."},
    {H, "Magic"},
    {P, "You start knowing Firebolt and Home Teleport. With a hand free (empty, or a staff in it) its spell casts with that hand's button: attack (left click, RT) the right hand's, use (right click, LT) the left's; hold it to keep casting, and press both together for both hands at once (the same spell twice: a dual cast, two spells: they fuse). Your quick spell, a heal say, casts whatever your hands hold: Z, or hold sneak and press RB (N, or sneak + LB, changes it). G changes the right hand's spell. Any spell casts with bare hands; a staff makes it much stronger and quickens your mana (the Apprentice Staff: two sticks and an emerald, amethyst or lapis)."},
    {P, "Magic grows by casting, by beating foes with spells, and by learning tomes. Each tome needs a Magic level: one that's still too deep teaches you a little the first time you study it. The simpler tomes can be crafted from a book, lapis and what the spell is made of (coal for Firebolt, a snowball for Frost, glowstone for Light...); the rest come from librarians, towers and dungeons. Your Spellbook (B) lists every spell by school: pick one for your right hand, and right-click (or X on a controller) another for your left. Spells cost mana, which comes back on its own; using a spell ranks it up."},
    {P, "The enchanting table and the brewing stand are magic too: enchant gear with experience, brew potions from what you find."},
  }},
  {"Quests & villages", "bell", {
    {H, "Quests and the board"},
    {P, "Every village has a quest board by its square. Each day it carries new notes: bounties (beat so many of a kind of monster near the village) and supply runs (bring the stores so much of something). Villagers have errands of their own too \xE2\x80\x94 talk to them and ask."},
    {NUM, "Use the board (right click, or LT on a controller) and take a note (click it, or pick it with the d-pad and press A)."},
    {NUM, "Your jobs show at the side of the screen as you go. A bounty counts the monsters you beat, or your party beats with you."},
    {NUM, "When it's done, go back to the board or the villager who asked: you're paid in gold coins, experience and standing."},
    {P, "A job left too long lapses. The Journal's What next page reminds you of the one under way."},
    {H, "Reputation"},
    {P, "Each village keeps its own opinion of you: Distrusted, Stranger, Visitor, Friend, Trusted, Honoured and, at the very top, Hero. Jobs done, fair trade and fighting off what attacks the village all raise it; hurting villagers or stealing lowers it, and a known thief pays more."},
    {BUL, "Friend, Trusted and Honoured each open more of every shop's goods (a locked line says who it's kept for)."},
    {BUL, "The Honoured get a tenth off, a Hero a fifth \xE2\x80\x94 and the village's elder has a house for its Hero."},
    {BUL, "Villagers greet you warmly, tell you more, and share news from further afield."},
  }},
  {"Your gear, your stats and your tech", "iron_chestplate", {
    {H, "Progression is your gear"},
    {P, "You have no levels of your own. What you can take and what you deal come from what you wear and hold: each piece, its level, the gems set in it, your clothes and your space suit. Better gear, worn in, set with gems, is how you grow."},
    {H, "Gear that grows with use"},
    {P, "Tools, weapons, armour and bows level up to 50 as you use them: a tool works faster, a weapon strikes harder, armour takes more off each blow and weighs on you less. A tooltip shows a piece's level and how far it is to the next."},
    {H, "Your stats (K)"},
    {P, "The tablet's Stats tab shows your health, energy, mana, protection, a blow, your resistances, speed, air and warmth, each with every source that adds to it: the pieces, their levels, their gems, your tech. Creatures size you up by your gear too."},
    {H, "Active tech"},
    {P, "Tech chips fit your suit in the tablet's Tech tab: three slots, each with its own button. The head's (the Scanner) on Y or the d-pad's right; the body's (the Dash, the Tumble, the Jet Boost) on the dodge button; the legs' (the Double Jump) on a jump in the air. They cost energy and cool down between uses. The ship's fabricator makes them; the waystation sells them."},
    {SUB, "Not sure what to do?"},
    {P, "The Journal (J, or LB / RB from any menu) has a What next page: a few goals picked from where you are, the most pressing first. On a controller, pick one with the d-pad and press A: a tech to fit opens your Tech tab, gear about to level your Stats."},
  }},
  {"Your ship, suit and multitool", "ship_beacon", {
    {H, "Waking aboard"},
    {P, "A new world can start you on your ship in orbit, its power out. Reboot the ship's mind at the wall terminal beside the teleporter pad: it brings the main power back, the lights and the screens, and tells you what to mend first. Use it again any time for the ship's state and what to do next."},
    {SUB, "The teleporter pad"},
    {P, "Stand on the pad, look down and use it: its menu beams you down to the world below (and, once the ship can reach them, to the other places it lists). The Ship's Beacon brings you back up from anywhere under open sky."},
    {SUB, "Landing and the ramp"},
    {P, "Landed, press the ramp button on the airlock's wall to let the ramp down; press it again to fold it up. It shuts by itself when you lift off."},
    {SUB, "Mending the ship"},
    {P, "The burnt panels round the ship each say what they need; the objective at the top right shows the next. Mended, they bring back the ship's thrusters, its cargo hold and in the end its jump coil to the other stars (the tablet's Galaxy tab)."},
    {H, "The space suit"},
    {P, "The kit locker aboard holds the suit: helmet, suit, boots and a jetpack for the cape slot. Aboard the ship the air is good and warm everywhere; outside it, the helmet's tank keeps you breathing and the suit keeps out the cold. Watch its air readout."},
    {SUB, "Floating"},
    {KEY, "Move", "Fly where you look"}, {KEY, "Space \xC2\xB7 Shift", "Up \xC2\xB7 down"}, {KEY, "Sprint", "Boost"},
    {KEY, "Shift twice \xC2\xB7 I", "Dampening off and on: off, you drift"},
    {H, "The multitool"},
    {P, "Its charge runs down as you use it; a battery puts it back (one in your bag goes in by itself). Too much work at once overheats it and it locks till it cools."},
    {KEY, "R", "Step through its modes (the one in use shows over its charge)"},
  }},
  {"Farming without the work", "wheat", {
    {H, "Farms that look after themselves"},
    {P, "Hoe the ground beside water and plant: crops grow on their own, quicker in the light, and a watering can brings them on. Bone meal ripens them at once. Rice wants water right beside its farmland."},
    {SUB, "Harvesting"},
    {P, "Set a Harvester beside your field and turn it with an axle from a windmill (high up, in open air) or a waterwheel (beside flowing water). It reaps every ripe crop and berry bush within four blocks, plants again, and puts the harvest in a chest or hopper beside it."},
    {SUB, "Moving it along"},
    {P, "Hoppers pull items from above and pass them on; conveyor belts carry them; a millstone turned by the same axle grinds wheat into flour (a quern, turned by hand, takes barley, oats and rye too). Lock a hopper with redstone to hold things back."},
    {SUB, "The animals"},
    {P, "Fill a Feeding Trough with what your animals eat \xE2\x80\x94 wheat, barley, oats or rye for cows, sheep, goats and horses, seeds or grain for chickens. Grown animals nearby come and eat by themselves and breed. A composter turns spare plants into bone meal."},
    {SUB, "Grains"},
    {P, "Three of rye or of barley bake a loaf, oats make porridge and oatcakes, and barley left sealed with water in a barrel turns into ale (honey into mead)."},
  }},
  {"Animals & companions", "saddle", {
    {H, "Farms and animals"},
    {P, "Cows, pigs, sheep and chickens roam the grasslands. Feed two of a kind (wheat, carrots or seeds) and they'll have a baby. Milk cows with a bucket, shear sheep, and carry an animal home with an empty hand while sneaking."},
    {P, "Bone meal ripens crops and saplings. Shovels make paths, hoes till soil, and scaffolding lets you climb and sneak back down."},
    {H, "Your stable"},
    {P, "Tame an animal, raise a drake from a dragon egg, or breed your pets, and they join your stable (H, or a whistle). Summon brings one to your side wherever it is; Dismiss sends it home. Mark your favourite mount with the star: Shift + H calls it or sends it home."},
  }},
  {"Players & skins", "leather_helmet", {
    {H, "Your character"},
    {P, "Players & Skins (on the title screen and in the pause menu) is where you choose who you are: wear a skin from your skins folder, build someone in the Character creator, paint a skin in the Skin editor, and pick a cape. Options \xE2\x86\x92 Player \xE2\x86\x92 Character Look sets how people are built from their skins: Low-Poly, a shaped body with hands, fingers and boots, or Voxel, the blocky body."},
    {P, "A skin is a 64 x 64 picture (an older 64 x 32 one is turned into one). Put your own .png files in the skins folder, or use Import PNG in the Skin editor. Saving a skin in the editor wears it."},
    {SUB, "Two layers"},
    {P, "Every part has an inner layer, the body itself, and an outer layer drawn half a pixel out from it. See-through pixels on the outer layer leave the inner one showing. Use the outer layer for hair, hats, sleeves, hoods, jackets and anything that should stand out from the body."},
    {SUB, "Arms"},
    {P, "Arms are Classic (4 pixels wide) or Slim (3 pixels). Players & Skins can work it out from the picture: a slim skin leaves the arm strips a slim arm doesn't use empty, and such a skin is always drawn slim. Choose it in the editor under Arms before you paint the arms."},
    {H, "How the body reads your skin"},
    {P, "On the Low-Poly body every pixel of your skin is painted onto the shape as it is. The game also reads a few things from the picture to shape the head: its skin colour, its eyes, and whether it wears hair, a hat or a beard. Paint them as below and they come out right."},
    {SUB, "Skin colour"},
    {P, "Your skin's colour is taken from your bare hands: the lowest two rows of the front of each arm. Leave those as skin (no gloves there, nothing on the outer layer over them) and the face is read in the same colour, even when hair or a fringe crosses it. Gloved hands are fine too: then the colour most common across the eye rows is used."},
    {SUB, "Eyes and blinking"},
    {P, "Everyone blinks, and the lid closes over your own eyes wherever you draw them. The face is 8 x 8 pixels; the eyes are found as a pair mirrored across its middle:"},
    {BUL, "Put the eyes in the inner columns, 2-3 and 6-7 counting from the left (the outermost columns are for hair and the sides of the face)."},
    {BUL, "They can be one to three rows tall, on any row below the hair: big eyes drawn low under a fringe work."},
    {BUL, "Make them stand out from the skin: whites, irises, pupils and lashes in any colours, on either layer. Lashes on the outer layer blink with them."},
    {BUL, "Paint brows in your hair's colour (the colour on top of the head) so they aren't taken for eyes."},
    {BUL, "Leave a row of skin just above each eye: the lid comes down in that colour. Without one it takes your skin colour."},
    {BUL, "A row of one colour all across the face (a fringe, a hat band) is never read as eyes."},
    {SUB, "Hair"},
    {P, "Paint the top of the head (on either layer) and the sides as far down as the hair reaches. Covering the top tells the game this head has hair: it becomes a solid cap with a bevel, each side as long as you painted it. Hair painted down the back to the bottom row hangs on past the jaw as locks. The top one or two rows of the front become a fringe standing out over the brow. Long hair below the head is painted on the back of the body."},
    {SUB, "Hats"},
    {P, "A hat is painted on the top of the head and on the top one to five rows of all four sides, all the way round, with the face left open below. The lowest row of that band becomes the brim, standing out all round the head, as long as the rows under it are in different colours (your face and hair). Hoods covering the whole head stay a hood."},
    {SUB, "Beards"},
    {P, "A beard is read from the chin: the bottom row of the face. Paint the bottom rows of the face in the beard's colours across at least five of the eight columns and it hangs from the jaw as a solid wedge; the same colours on the sides and back become sideburns and hair at the nape. A moustache painted just over the mouth stays painted on."},
    {SUB, "Tips"},
    {BUL, "Keep the face's middle rows clear of the hat and beard colours, so the face stays in sight."},
    {BUL, "If the head comes out wrong, check the hands are bare skin and the brows are in the hair's colour first."},
    {BUL, "The Character creator makes skins that follow all of this: start from one and paint over it."},
  }},
  {"Redstone & rails", "redstone", {
    {H, "Redstone"},
    {P, "Mine redstone ore and lay the dust on the ground to carry power from levers, buttons, pressure plates, tripwires and torches. Power fades one step per block of dust; a repeater sends it on at full strength. Redstone opens doors, lights lamps, fires dispensers and droppers, and moves pistons."},
    {P, "Hoppers pass items between chests and furnaces. A comparator reads how full a container is. Observers pulse when the block they watch changes."},
    {H, "Rails"},
    {P, "Rails join up, climb slopes and turn corners as you lay them. Set a minecart on the track and right-click to ride; W gives a push, sneak to get out. Powered rails speed carts up, detector rails send a signal as a cart passes, activator rails tip riders out. Feed a furnace cart coal and it pushes itself."},
  }},
  {"Worlds & commands", "command_block", {
    {H, "World settings"},
    {P, "Each world has its own settings (World settings in the pause menu, or More options when you make one): its name, game mode, how long days and nights last, and game rules such as keep inventory, mob griefing and fire spread."},
    {P, "When an update brings new land, World settings \xE2\x86\x92 Upgrade lets an older world grow it in the places you haven't built on."},
    {H, "Commands"},
    {P, "Where commands are on (always in Creative), press T or / to type one: /time set day, /gamemode creative, /tp, /give, /fill, /locate and more. Builders get the building tools: //wand gives the wand, then //set, //replace, //walls, //copy, //paste, //rotate, //stack, //sphere and //undo."},
    {H, "Your worlds are safe"},
    {P, "The game saves every few seconds. Worlds keep working through updates, and you can make a backup from the pause menu at any time."},
  }},
  };
}

class HelpBook : public Screen {
public:
  const char* id() const override { return "howto"; }
  bool pausesGame() const override { return true; }
  // (Esc / B close it: the app pops the top screen)
  void draw(App& a) override {
    if (a.topScreen() != this) return;
    const auto& S = helpText();
    std::vector<BookTab> tabs;
    for (auto& s : S) tabs.push_back({s.name, s.icon});
    book.begin(a, "##howto", tabs);
    if (book.pageW() != builtW) {   // laid out once for the page's width
      builtW = book.pageW(); rows.clear();
      for (auto& s : S) {
        BookRows r; int num = 0;
        for (auto& l : s.lines) {
          switch (l.k) {
            case H: book.heading(r, l.a); num = 0; break;
            case SUB: book.gap(r, 4 * Z()); book.sub(r, l.a); num = 0; break;
            case P: book.para(r, l.a); break;
            case KEY: book.keyRow(r, l.a, l.b); break;
            case BUL: book.bullet(r, l.a); break;
            case NUM: { std::string m = std::to_string(++num) + "."; book.bullet(r, l.a, ink::text, m.c_str()); break; }
          }
        }
        rows.push_back(std::move(r));
      }
    }
    book.draw(rows);
    if (a.input.usingPad()) padHint(14, -1, "Turn pages");
    book.hint(a.input.usingPad() ? "D-pad: turn the pages \xC2\xB7 X: next bookmark \xC2\xB7 B: close" : "\xE2\x86\x90 \xE2\x86\x92 or the wheel: turn the pages \xC2\xB7 Tab or a bookmark: next subject \xC2\xB7 Esc: close");
    book.end();
  }
private:
  Book book;
  float builtW = -1;
  std::vector<BookRows> rows;
};
} // namespace

std::unique_ptr<Screen> makeHowToScreen() { return std::make_unique<HelpBook>(); }

} // namespace dq
