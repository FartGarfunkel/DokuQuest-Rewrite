#!/usr/bin/env python3
"""tools/port/settlements.py — settlements and small inhabited places on the rolled worlds (gen/settlements.h,
sim/settlements.h): the creator's thirteen peoples each with its own way of building, its rooms, its trades, its quests.

What it writes:
  - data/space/settlements.json: the numbers (how often a world is lived on, by its life level; the grid of further
    settlements; hamlet, village and town: their buildings, their radius), each people's culture (its blocks from the
    DokuQuest Base pack: walls below and above, corner posts, floor, foundation, plaza and street; its roof's picture and
    pitch; its lamps, banner and rug colour; a shrine or a crypt; an alchemist's or a mage's room; its cloth colours for
    the folk; its names), which peoples live on which kind of world, the rooms as baked plans (a few of each: the
    tavern, the leader's hall, the workshop, the storehouse, the shrine, the crypt, the alchemist's and the mage's rooms,
    the houses: floor, wall-hung and ceiling layers, each letter a piece of the furniture kit), the roles (leader,
    innkeeper, smith, trader, keeper, priest, alchemist, mage, guard, folk) with their wares (trade lines priced from the
    economy's trade-good tiers: data/space/market.json bases), the quest vocabulary (fetch, hunt, deliver, defend, find)
    and its pay, the standing ladder, and what they say;
  - data/space/props_settle.json: the furniture kit (tools/port/settlements_props.py), low-poly props painted from the pack;
  - blocks: every piece of the kit (its collision from its own extent: data/shapes.json), the bed, the roofs (one per
    roof picture: low-poly roof cells, render/mesh_settle.cpp);
  - items: the sealed parcel a delivery carries; the creature "settler" (data/mobs.json).
Numbers: the references' (hamlet 5-9 buildings, village 8-16, town 14-26, scaled to our blocks; a settlement to a cell
of 900 blocks; the reference's per-role quest pools; the side-on sandbox's housing rule: a bed, a seat at a table and a
light for every one who lives there).

Idempotent: run it alone on data/ (after items_space.py: the market's bases), then items_lowpoly_goods.py and
items_lowpoly_consumables.py (then ninja copies data/ to build/).

  python3 tools/port/settlements.py [data]"""
import copy, json, pathlib, sys
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import settlements_props as KIT

OWN = 'settle'   # (the key on everything this script owns)

# ------------------------------------------------------------------ the numbers
NUMBERS = {
    'cell': 900, 'margin': 150,
    'inhabited': [0.0, 0.55, 0.8, 0.92],   # a world lived on at all, by its life level (dead, low, mid, full)
    'chance': [0.0, 0.3, 0.45, 0.6],       # a further cell's settlement, by life level
    'first': {'dist': [230, 420]},         # the first: a few minutes' walk from where you come down
    'padClear': 150,                       # no settlement nearer the landing ground than this
    'flatness': 14,                        # the most the land may rise or fall under a settlement's ground
    'skirt': 16,                           # the land eased to its ground over this (a terrace on rolling land)
    'mixChance': 0.25, 'mixShare': 0.3,    # a mixed settlement, and how many of its folk are of other peoples
    'sizes': {
        'hamlet': {'w': 5, 'r': 30, 'plaza': 5, 'houses': [3, 4], 'kinds': ['tavern_small', 'hall_small', 'holy'], 'folk': [2, 3], 'guards': 1, 'stalls': 1},
        'village': {'w': 4, 'r': 40, 'plaza': 6, 'houses': [4, 6], 'kinds': ['tavern', 'hall', 'workshop', 'storehouse', 'holy', 'lore'], 'folk': [3, 5], 'guards': 2, 'stalls': 2},
        'town': {'w': 1, 'r': 50, 'plaza': 7, 'houses': [7, 9], 'kinds': ['tavern', 'hall', 'workshop', 'storehouse', 'holy', 'lore'], 'folk': [6, 8], 'guards': 3, 'stalls': 4},
    },
    'street': {'half': 1, 'setback': 1, 'gap': 2, 'lampEvery': 9},
}

# ------------------------------------------------------------------ the peoples' ways of building
# wall: the lower courses; upper: the courses above (half-timber over stone, or all one); post: the corners and the door's
# frame; beam: the tie beams and the top course; floor; found: under it; plaza, street: the ground between; roof: its
# picture (a roof block of each); pitch: 1 a block up a block across, 2 half that; lamp: the wall lamp (the kit's or a
# theme's); post lamp; banner, rug: the kit's colours; holy: shrine or crypt; lore: alchemy or mage; cloth: the folk's
# colours; wood: the furniture's pieces from the themes where the kit has none of its own
CULTURES = {
    'human': dict(name='Human', wall='stone_bricks', upper='spruce_planks', post='spruce_log', beam='stripped_spruce_log', floor='spruce_planks',
                  found='cobblestone', plaza='cobblestone', street='dirt_path', window='glass_pane', roof='red', pitch=1, lamp='sv_wall_lantern',
                  banner='red', rug='red', holy='shrine', lore='alchemy', cloth=['#7a3b2a', '#c8a060', '#3b4a6a', '#5a4030'],
                  syl=[['Ash', 'Bram', 'Thorn', 'Elder', 'Mill', 'Oak', 'Stone', 'Fern', 'Hollow', 'Wick'], ['ford', 'stead', 'wick', 'by', 'holm', 'mere', 'dale', 'ton']]),
    'elf': dict(name='Elf', wall='marble_bricks', upper='birch_planks', post='birch_log', beam='birch_log', floor='birch_planks',
                found='polished_diorite', plaza='polished_diorite', street='gravel', window='glass_pane', roof='moss', pitch=1, lamp='sv_wall_lantern',
                banner='green', rug='green', holy='shrine', lore='mage', cloth=['#4e7a4a', '#d8d0a8', '#6a8aa0', '#3a5a3a'],
                syl=[['Ael', 'Sel', 'Ithe', 'Lun', 'Mir', 'Ora', 'Vae', 'Nym', 'Tal', 'Eri'], ['wen', 'thel', 'lin', 'riel', 'dor', 'las', 'nor', 'sae']]),
    'dwarf': dict(name='Dwarf', wall='slate_bricks', upper='slate_bricks', post='polished_basalt', beam='dark_oak_log', floor='polished_andesite',
                  found='cobblestone', plaza='stone_bricks', street='gravel', window='iron_bars', roof='dark', pitch=2, lamp='sv_wall_lantern',
                  banner='orange', rug='orange', holy='crypt', lore='mage', cloth=['#6a4a2a', '#8a6a3a', '#4a4a52', '#7a2a1a'],
                  syl=[['Khaz', 'Dur', 'Bar', 'Grim', 'Thor', 'Brun', 'Kar', 'Mor', 'Dun', 'Hel'], ['hold', 'deep', 'forge', 'gate', 'helm', 'hammer', 'stone', 'vault']]),
    'halfling': dict(name='Halfling', wall='packed_mud', upper='planks', post='log', beam='log', floor='planks',
                     found='cobblestone', plaza='cobblestone', street='dirt_path', window='glass_pane', roof='thatch', pitch=1, lamp='sv_wall_lantern',
                     banner='yellow', rug='yellow', holy='shrine', lore='alchemy', cloth=['#8a6a30', '#4e6a3a', '#a04a2a', '#c8b080'],
                     syl=[['Bramble', 'Honey', 'Clover', 'Apple', 'Butter', 'Moss', 'Barley', 'Hazel', 'Nettle', 'Tansy'], ['bottom', 'burrow', 'hill', 'brook', 'field', 'nook', 'combe', 'green']]),
    'gnome': dict(name='Gnome', wall='bricks', upper='cherry_planks', post='dark_oak_log', beam='dark_oak_log', floor='cherry_planks',
                  found='smooth_stone', plaza='smooth_stone', street='gravel', window='glass_pane', roof='copper', pitch=1, lamp='sv_wall_lantern',
                  banner='blue', rug='blue', holy='shrine', lore='mage', cloth=['#3a5a8a', '#c86a3a', '#6a8a3a', '#d8c070'],
                  syl=[['Tink', 'Fizz', 'Cog', 'Wim', 'Pip', 'Nim', 'Gim', 'Bix', 'Zib', 'Quill'], ['wick', 'spring', 'sprocket', 'ble', 'top', 'whistle', 'gate', 'bell']]),
    'goliath': dict(name='Goliath', wall='tuff_bricks', upper='polished_tuff', post='polished_basalt', beam='dark_oak_log', floor='polished_tuff',
                    found='tuff', plaza='tuff_bricks', street='gravel', window='iron_bars', roof='slate', pitch=2, lamp='sv_wall_lantern',
                    banner='cyan', rug='cyan', holy='crypt', lore='mage', cloth=['#5a5a62', '#8a7a5a', '#3a4a5a', '#a05a3a'],
                    syl=[['Kor', 'Vath', 'Ul', 'Gar', 'Tor', 'Mak', 'Rok', 'Thun', 'Bal', 'Ard'], ['ahn', 'rak', 'tor', 'gul', 'dun', 'mar', 'kesh', 'ruk']]),
    'plumed': dict(name='Plumed', wall='white_terracotta', upper='acacia_planks', post='acacia_log', beam='acacia_log', floor='acacia_planks',
                   found='smooth_sandstone', plaza='smooth_sandstone', street='sand', window='glass_pane', roof='clay', pitch=1, lamp='sv_wall_lantern',
                   banner='orange', rug='orange', holy='shrine', lore='mage', cloth=['#c86a3a', '#e8d8b0', '#3a6a8a', '#8a3a3a'],
                   syl=[['Kee', 'Ari', 'Pell', 'Cira', 'Tiri', 'Sky', 'Quel', 'Aya', 'Fen', 'Rhee'], ['perch', 'nest', 'wind', 'roost', 'crest', 'spire', 'aerie', 'call']]),
    'leafkin': dict(name='Leafkin', wall='mangrove_planks', upper='jungle_planks', post='jungle_log', beam='jungle_log', floor='jungle_planks',
                    found='rooted_dirt', plaza='moss_block', street='coarse_dirt', window='glass_pane', roof='moss', pitch=1, lamp='al_wall_light',
                    banner='green', rug='green', holy='shrine', lore='alchemy', cloth=['#4a7a3a', '#8a6a3a', '#a0b060', '#5a3a2a'],
                    syl=[['Root', 'Bloom', 'Sap', 'Briar', 'Fern', 'Moss', 'Thicket', 'Bud', 'Willow', 'Glade'], ['heart', 'hollow', 'ring', 'grove', 'bower', 'shade', 'spring', 'reach']]),
    'finfolk': dict(name='Finfolk', wall='prismarine_bricks', upper='dark_prismarine', post='dark_prismarine', beam='stripped_spruce_log', floor='smooth_stone',
                    found='prismarine', plaza='prismarine', street='sand', window='glass_pane', roof='sea', pitch=1, lamp='al_wall_light',
                    banner='cyan', rug='cyan', holy='shrine', lore='alchemy', cloth=['#3a7a8a', '#a0c8c0', '#2a4a6a', '#c8b070'],
                    syl=[['Mar', 'Coral', 'Shoal', 'Tide', 'Pearl', 'Kelp', 'Sal', 'Ondi', 'Nere', 'Brine'], ['reach', 'deep', 'shelf', 'pool', 'sound', 'haven', 'drift', 'cove']]),
    'vulpin': dict(name='Vulpin', wall='polished_granite', upper='spruce_planks', post='dark_oak_log', beam='dark_oak_log', floor='dark_oak_planks',
                   found='cobblestone', plaza='cobblestone', street='dirt_path', window='glass_pane', roof='dark', pitch=1, lamp='sv_wall_lantern',
                   banner='orange', rug='red', holy='shrine', lore='alchemy', cloth=['#a04a2a', '#e0c890', '#3a3a3a', '#6a8a6a'],
                   syl=[['Russet', 'Ember', 'Vix', 'Tod', 'Rufa', 'Brush', 'Kit', 'Sable', 'Fallow', 'Copper'], ['den', 'hollow', 'run', 'earth', 'brake', 'cross', 'lea', 'ridge']]),
    'simian': dict(name='Simian', wall='desert_stone_bricks', upper='bamboo_planks', post='jungle_log', beam='jungle_log', floor='bamboo_planks',
                   found='sandstone', plaza='smooth_sandstone', street='coarse_dirt', window='glass_pane', roof='thatch', pitch=1, lamp='sv_wall_lantern',
                   banner='yellow', rug='orange', holy='crypt', lore='alchemy', cloth=['#8a6a3a', '#c8a050', '#5a3a2a', '#3a6a5a'],
                   syl=[['Mog', 'Banda', 'Oru', 'Kesa', 'Tamu', 'Rafi', 'Juma', 'Ako', 'Zuri', 'Nala'], ['tree', 'rock', 'falls', 'crown', 'canopy', 'stair', 'top', 'ledge']]),
    'frogkin': dict(name='Frogkin', wall='mud_bricks', upper='mangrove_planks', post='mangrove_log', beam='mangrove_log', floor='mangrove_planks',
                    found='packed_mud', plaza='packed_mud', street='coarse_dirt', window='glass_pane', roof='thatch', pitch=1, lamp='sv_wall_lantern',
                    banner='green', rug='yellow', holy='shrine', lore='alchemy', cloth=['#5a7a3a', '#a08a4a', '#3a5a4a', '#c8a050'],
                    syl=[['Bog', 'Reed', 'Croak', 'Lily', 'Mire', 'Pod', 'Glub', 'Fen', 'Puddle', 'Rush'], ['bank', 'pool', 'mire', 'marsh', 'hollow', 'wade', 'mere', 'bottom']]),
    'automaton': dict(name='Automaton', wall='polished_andesite', upper='smooth_stone', post='polished_basalt', beam='polished_basalt', floor='smooth_stone',
                      found='smooth_stone', plaza='smooth_stone', street='gravel', window='glass_pane', roof='copper', pitch=2, lamp='st_wall_light',
                      banner='cyan', rug='cyan', holy='crypt', lore='mage', cloth=['#5a6a7a', '#c0a060', '#3a4a5a', '#8a9aa0'],
                      syl=[['Unit', 'Axle', 'Cog', 'Gear', 'Core', 'Relay', 'Volt', 'Ferro', 'Plex', 'Node'], [' Seven', ' Nine', ' Prime', 'works', ' Array', 'line', ' Hub', ' Station']]),
}
# the roofs: its picture on top, the boards under it (and its gable), the barge boards
ROOFS = {
    'red': ('roof_tiles', 'spruce_planks', 'dark_oak_planks'), 'dark': ('dark_roof_tiles', 'dark_oak_planks', 'dark_oak_planks'),
    'thatch': ('thatch', 'planks', 'spruce_planks'), 'moss': ('moss_block', 'birch_planks', 'jungle_planks'),
    'copper': ('exposed_cut_copper', 'dark_oak_planks', 'cut_copper'), 'slate': ('slate_bricks', 'dark_oak_planks', 'polished_basalt'),
    'clay': ('orange_terracotta', 'acacia_planks', 'acacia_planks'), 'sea': ('dark_prismarine', 'spruce_planks', 'prismarine_bricks'),
}
# which peoples live on which kind of world (weights)
BIOME_PEOPLES = {
    'lush': {'human': 4, 'elf': 3, 'halfling': 3, 'leafkin': 2, 'vulpin': 2, 'gnome': 1, 'plumed': 1},
    'arid': {'simian': 3, 'plumed': 3, 'human': 2, 'goliath': 2, 'vulpin': 1, 'dwarf': 1},
    'frozen': {'dwarf': 3, 'goliath': 3, 'human': 2, 'vulpin': 2, 'automaton': 1},
    'ocean': {'finfolk': 5, 'human': 2, 'plumed': 2, 'frogkin': 1},
    'volcanic': {'dwarf': 4, 'goliath': 3, 'automaton': 2, 'gnome': 1},
    'toxic': {'automaton': 4, 'frogkin': 3, 'leafkin': 1, 'gnome': 1},
    'crystal': {'gnome': 3, 'elf': 2, 'automaton': 2, 'dwarf': 2, 'plumed': 1},
    'fungal': {'frogkin': 3, 'leafkin': 3, 'halfling': 2, 'gnome': 2},
    'barren': {'goliath': 3, 'automaton': 3, 'dwarf': 2, 'simian': 1},
    'dead': {},
    'exotic': {'plumed': 2, 'leafkin': 2, 'finfolk': 2, 'elf': 2, 'vulpin': 2, 'simian': 2, 'frogkin': 1, 'automaton': 1},
}

# ------------------------------------------------------------------ the rooms
# Baked plans, seen from the doorway looking in: row 0 the back wall's row, the last row the door's (the door in the front
# wall at the middle column); each letter a piece in its cell. Floor letters:
#   T table  F laid table  W writing table  c chair  s stool  b bench (a seat faces the table beside it, else the room's
#   focus)  C bar counter  R barrel  r barrel table  K keg  X crate  Y stacked crates  Q sacks  w firewood  D bookcase
#   k trunk  H hearth  p plant  l candles  z bed's head (against the wall)  Z its foot  u rug (the people's colour)
#   N anvil  G forge  J workbench  V cauldron  A alchemy table  O crystal ball  o rune circle  E reading stand  L altar
#   U statue  P coffin  v urn  n bones  q pots  g books  j basket  e bottles  f floor lantern  y weapon rack  a straw bale
# Wall layer (the cell over the floor's, hung on the wall behind it): S shelves  P potion shelves  k tool rack  h herbs
#   m the people's wall lamp  B the people's banner  i ivy
# Ceiling layer (the cell under the room's top, a tie beam over it): * chandelier  x cobweb
FLOOR = {'T': 'sv_table', 'F': 'sv_table_feast', 'W': 'sv_table_work', 'c': 'sv_chair', 's': 'sv_stool', 'b': 'sv_bench', 'C': 'sv_counter',
         'R': 'sv_barrel', 'r': 'sv_barrel_table', 'K': 'sv_keg', 'X': 'sv_crate', 'Y': 'sv_crates', 'Q': 'sv_sacks', 'w': 'sv_firewood',
         'D': 'sv_bookcase', 'k': 'sv_trunk', 'H': 'sv_hearth', 'p': 'sv_plant', 'l': 'sv_candles', 'z': 'sv_bed', 'Z': 'sv_bed', 'u': 'rug',
         'N': 'sv_anvil', 'G': 'sv_forge', 'J': 'sv_workbench', 'V': 'sv_cauldron', 'A': 'sv_alch_table', 'O': 'sv_crystal_ball', 'o': 'sv_rune_circle',
         'E': 'sv_lectern', 'L': 'sv_altar', 'U': 'sv_statue', 'P': 'sv_coffin', 'v': 'sv_urn', 'n': 'sv_bones',
         'q': 'sv_pots', 'g': 'sv_books', 'j': 'sv_basket', 'e': 'sv_bottles', 'f': 'sv_lantern_floor', 'y': 'sv_weapon_rack', 'a': 'sv_hay'}
WALL = {'S': 'sv_shelf', 'P': 'sv_potion_shelf', 'k': 'sv_tool_rack', 'h': 'sv_herbs', 'm': 'lamp', 'B': 'banner', 'i': 'sv_ivy'}
CEIL = {'*': 'sv_chandelier', 'x': 'sv_cobweb'}

ROOMS = {
    'tavern': [
        {'h': 5, 'worker': 'innkeeper', 'key': 'C', 'focus': [5, 4], 'inn': True,
         'floor': ['KRKeK.pHlzz',
                   '.........ZZ',
                   'CCCCC.s.c.j',
                   'sss..cFc.FR',
                   'q....cFc.c.',
                   'r..b..u...q',
                   'p.uTb.uuc.r',
                   'X..b...uF.l',
                   'YQ.......pR'],
         'wall':  ['S.B.S..B.S.',
                   'm.........m',
                   'h.........h',
                   '...........',
                   'B.........B',
                   'S.........S',
                   'm.........m',
                   '...........',
                   '..m.....m..'],
         'ceil':  ['...........',
                   '...........',
                   '...........',
                   '...........',
                   '..*....*...',
                   '...........',
                   '.....*.....',
                   '...........',
                   '...........']},
        {'h': 5, 'worker': 'innkeeper', 'key': 'C', 'focus': [5, 4], 'inn': True,
         'floor': ['zzlpH.KRKeK',
                   'ZZ.........',
                   'j...s.CCCCC',
                   'RF.c..s.sss',
                   '.Fc.c.....q',
                   'qc..T.r..pr',
                   'r..bTb..u..',
                   'l..b..uu.Fc',
                   'pY.......FQ'],
         'wall':  ['.S.B..S.B.S',
                   'm.........m',
                   'h.........h',
                   '...........',
                   'B.........B',
                   'S.........S',
                   'm.........m',
                   '...........',
                   '..m.....m..'],
         'ceil':  ['...........',
                   '...........',
                   '...........',
                   '...........',
                   '...*....*..',
                   '...........',
                   '.....*.....',
                   '...........',
                   '...........']},
    ],
    'tavern_small': [
        {'h': 4, 'worker': 'innkeeper', 'key': 'C', 'focus': [4, 3], 'inn': True,
         'floor': ['KRKpHelzz',
                   '.......ZZ',
                   'CCCC....j',
                   'sss..cFc.',
                   'q....cFc.',
                   'r..u....R',
                   'pY.....Qp'],
         'wall':  ['S.B.....B',
                   'm.......m',
                   'h.......h',
                   '.........',
                   'B.......B',
                   '.........',
                   '.m.....m.'],
         'ceil':  ['.........', '.........', '.........', '....*....', '.........', '.........', '.........']},
    ],
    'hall': [
        {'h': 5, 'worker': 'leader', 'key': 'W', 'focus': [4, 1], 'bed': 1,
         'floor': ['Dlg.c.qlz',
                   'D...W...Z',
                   'y.cFFFc.k',
                   'H.cFFFc.j',
                   '.........',
                   'p.uuuuu.p',
                   'R.f...f.R'],
         'wall':  ['S.B...B.S',
                   'S.......m',
                   '.........',
                   '.........',
                   'm.......m',
                   'B.......B',
                   '.B.....B.'],
         'ceil':  ['.........', '.........', '....*....', '.........', '.........', '.........', '.........']},
    ],
    'hall_small': [
        {'h': 4, 'worker': 'leader', 'key': 'W', 'focus': [3, 1], 'bed': 1,
         'floor': ['Dgc.pzk',
                   '..W..Z.',
                   'H.....R',
                   '.cFc..j',
                   'p.u...p'],
         'wall':  ['S.B...S',
                   'm.....m',
                   '.......',
                   'B.....B',
                   '.m...m.'],
         'ceil':  ['.......', '.......', '...*...', '.......', '.......']},
    ],
    'workshop': [
        {'h': 4, 'worker': 'smith', 'key': 'N',
         'floor': ['G.RyYXQ',
                   '.......',
                   'N..JJ.R',
                   '......X',
                   'w.....k',
                   'R.....q',
                   'XQ...wY'],
         'wall':  ['.k..S.k',
                   'm.....m',
                   'k.....k',
                   '.......',
                   'k.....S',
                   'm.....m',
                   '.......'],
         'ceil':  ['.......', '.......', '.......', '...*...', '.......', '.......', 'x.....x']},
        {'h': 4, 'worker': 'smith', 'key': 'N',
         'floor': ['QXYyR.G',
                   '.......',
                   'R.JJ..N',
                   'X......',
                   'k.....w',
                   'q.....R',
                   'Yw...QX'],
         'wall':  ['k.S..k.',
                   'm.....m',
                   'k.....k',
                   '.......',
                   'S.....k',
                   'm.....m',
                   '.......'],
         'ceil':  ['.......', '.......', '.......', '...*...', '.......', '.......', 'x.....x']},
    ],
    'storehouse': [
        {'h': 4, 'worker': 'keeper', 'key': 'W',
         'floor': ['YQYXaQY',
                   '.......',
                   'Y.RR..Q',
                   'a.....X',
                   'Q.R.R.Y',
                   'w..Wc.j',
                   'wRe..XQ'],
         'wall':  ['S.S.S.S',
                   'S.....S',
                   '.......',
                   'm.....m',
                   '.......',
                   'S.....S',
                   '.......'],
         'ceil':  ['x.....x', '.......', '.......', '...*...', '.......', '.......', 'x.....x']},
    ],
    'shrine': [
        {'h': 5, 'worker': 'priest', 'key': 'L', 'focus': [3, 1],
         'floor': ['lp.U.pl',
                   'v..L..v',
                   'l..u..l',
                   '...u...',
                   'bb.u.bb',
                   '...u...',
                   'bb.u.bb',
                   'p..u..p',
                   'l.....l'],
         'wall':  ['.B...B.',
                   '.......',
                   'm.....m',
                   '.......',
                   'B.....B',
                   '.......',
                   'm.....m',
                   '.......',
                   '.......'],
         'ceil':  ['.......', '.......', '...*...', '.......', '.......', '.......', '...*...', '.......', '.......']},
    ],
    'crypt': [
        {'h': 4, 'worker': 'priest', 'key': 'L', 'focus': [3, 1],
         'floor': ['vl.U.lv',
                   'n..L..q',
                   'P.....P',
                   'n.....v',
                   'P.....P',
                   'v.....n',
                   'P.....P',
                   'v.....v',
                   'l.....l'],
         'wall':  ['.i...i.',
                   '.......',
                   'm.....m',
                   'i.....i',
                   '.......',
                   'i.....i',
                   'm.....m',
                   '.......',
                   '.......'],
         'ceil':  ['x.....x', '.......', '.......', '...*...', 'x.....x', '.......', '.......', '.......', 'x.....x']},
    ],
    'alchemy': [
        {'h': 4, 'worker': 'alchemist', 'key': 'V',
         'floor': ['DqXVXeD',
                   '.......',
                   'A.....R',
                   'As.u..l',
                   '...u..Q',
                   'p.....k',
                   'Yj...gp'],
         'wall':  ['.P.P.P.',
                   'h.....h',
                   'P.....P',
                   '.......',
                   'm.....m',
                   'h.....h',
                   'h.....h'],
         'ceil':  ['.......', '.......', '.......', '...*...', '.......', '.......', 'x.....x']},
    ],
    'mage': [
        {'h': 4, 'worker': 'mage', 'key': 'O',
         'floor': ['DDgO.DD',
                   '.......',
                   'E..o..k',
                   'f......',
                   'Wc...lu',
                   '......p',
                   'D.g.q.D'],
         'wall':  ['..B.B..',
                   'm.....m',
                   'S.....S',
                   'S.....S',
                   '.......',
                   'm.....m',
                   '.......'],
         'ceil':  ['x......', '.......', '...*...', '.......', '.......', '.......', 'x.....x']},
    ],
    'house': [
        {'h': 4, 'bed': 1, 'floor': ['zk.qD', 'Z..c.', '...T.', 'j...p', 'R...w'], 'wall': ['..S.S', 'm...m', '....h', '.....', '.....'], 'ceil': ['.....', '.....', '..*..', '.....', '.....']},
        {'h': 4, 'bed': 1, 'floor': ['Dq.kz', '.c..Z', '.T..g', 'p...j', 'w...R'], 'wall': ['S.S..', 'm...m', 'h....', '.....', '.....'], 'ceil': ['.....', '.....', '..*..', '.....', '.....']},
        {'h': 4, 'bed': 1, 'floor': ['zl.Hp', 'Z...q', '..u..', 'cT..X', 'j...R'], 'wall': ['.S..S', 'm...m', '.....', '....h', '.....'], 'ceil': ['.....', '.....', '..*..', '.....', '.....']},
    ],
    'house_l': [
        {'h': 4, 'bed': 2, 'floor': ['zk.q.kz', 'Z.....Z', 'j.cTc..', '.......', 'p..u..H', 'R.....w'], 'wall': ['.S.S.S.', 'm.....m', 'h.....h', '.......', '.......', '.......'], 'ceil': ['.......', '.......', '...*...', '.......', '.......', '.......']},
        {'h': 4, 'bed': 2, 'floor': ['zzqD.pH', 'ZZ.....', 'j..cTc.', 'u......', 'k....gX', 'R.....Q'], 'wall': ['..S.S..', 'm.....m', '.......', 'h.....h', '.......', '.......'], 'ceil': ['.......', '.......', '...*...', '.......', '.......', '.......']},
    ],
}
BUILDINGS = {   # kind: its sign, whether it's a home (its beds the folk's), its name
    'tavern': {'sign': 'sv_sign_tavern', 'name': 'the tavern'}, 'tavern_small': {'sign': 'sv_sign_tavern', 'name': 'the tavern'},
    'hall': {'sign': 'sv_sign_hall', 'name': "the leader's hall"}, 'hall_small': {'sign': 'sv_sign_hall', 'name': "the leader's hall"},
    'workshop': {'sign': 'sv_sign_smith', 'name': 'the smithy'}, 'storehouse': {'sign': 'sv_sign_store', 'name': 'the storehouse'},
    'shrine': {'sign': 'sv_sign_shrine', 'name': 'the shrine'}, 'crypt': {'sign': 'sv_sign_shrine', 'name': 'the crypt'},
    'alchemy': {'sign': 'sv_sign_alchemy', 'name': "the apothecary's"}, 'mage': {'sign': 'sv_sign_mage', 'name': "the scholar's house"},
    'house': {'name': 'a house'}, 'house_l': {'name': 'a house'},
}

# ------------------------------------------------------------------ the roles: what they do, where, what they trade
# (lines: [item, how many, which way]; a price from the market's base (data/space/market.json) or "price" for an item the
# market doesn't list; sells: they sell it to you at base * 1.3, buys: they pay base * 0.75; your standing takes 5% a step
# off what you pay and adds 5% a step to what you're paid)
ROLES = {
    'leader': {'title': 'Elder', 'work': 'hall', 'quests': ['defend', 'hunt', 'find'], 'questChance': 1.0,
               'lines': [['tech:suit', 1, 'sells', {'price': 70, 'standing': 3}], ['tech:tool', 1, 'sells', {'price': 60, 'standing': 3}], ['tech:ship', 1, 'sells', {'price': 80, 'standing': 4}]]},
    'innkeeper': {'title': 'Innkeeper', 'work': 'tavern', 'quests': ['fetch', 'deliver'], 'questChance': 0.6,
                  'lines': [['bread', 3, 'sells', {'price': 3}], ['mead', 1, 'sells', {'price': 4}], ['ale_mug', 1, 'sells', {'price': 3}], ['cooked_beef', 2, 'sells', {'price': 5}],
                            ['mushroom_stew', 1, 'sells', {'price': 4}], ['pumpkin_pie', 1, 'sells', {'price': 5}], ['room', 1, 'sells', {'price': 3}],
                            ['wheat', 8, 'buys', {}], ['sugar', 6, 'buys', {}], ['spice_tin', 1, 'buys', {}], ['vintage_cask', 1, 'buys', {}]]},
    'smith': {'title': 'Smith', 'work': 'workshop', 'quests': ['fetch', 'hunt'], 'questChance': 0.6,
              'lines': [['iron_sword', 1, 'sells', {'price': 14}], ['iron_pickaxe', 1, 'sells', {'price': 14}], ['iron_axe', 1, 'sells', {'price': 12}], ['shield', 1, 'sells', {'price': 10}],
                        ['iron_helmet', 1, 'sells', {'price': 12}], ['iron_chestplate', 1, 'sells', {'price': 20}], ['iron_leggings', 1, 'sells', {'price': 17}], ['iron_boots', 1, 'sells', {'price': 10}],
                        ['steel_sword', 1, 'sells', {'price': 28, 'standing': 2}], ['steel_pickaxe', 1, 'sells', {'price': 28, 'standing': 2}],
                        ['iron_ingot', 4, 'buys', {}], ['copper_ingot', 4, 'buys', {}], ['steel_ingot', 2, 'buys', {}], ['iron_dust', 16, 'buys', {}], ['coal', 8, 'buys', {}], ['metal_plating', 4, 'buys', {}]]},
    'trader': {'title': 'Trader', 'work': 'stall', 'quests': ['deliver', 'fetch', 'find'], 'questChance': 0.7,
               'lines': [['spice_tin', 1, 'sells', {}], ['moonsilk_bolt', 1, 'sells', {}], ['vintage_cask', 1, 'sells', {}], ['dream_amber', 1, 'sells', {'standing': 2}],
                         ['heirloom_tapestry', 1, 'sells', {'standing': 3}], ['leather', 4, 'sells', {}], ['wool', 4, 'sells', {}], ['paper', 8, 'sells', {}],
                         ['ration_crate', 2, 'buys', {}], ['spice_tin', 1, 'buys', {}], ['seed_vault', 1, 'buys', {}], ['builder_idol', 1, 'buys', {}], ['star_pearl', 1, 'buys', {}],
                         ['void_bloom', 1, 'buys', {}], ['cut_geode', 2, 'buys', {}], ['prism_geode', 1, 'buys', {}], ['neural_cache', 1, 'buys', {}], ['mind_crystal', 1, 'buys', {}],
                         ['heart_alloy', 1, 'buys', {}], ['starforged_plate', 1, 'buys', {}], ['plasma_flask', 1, 'buys', {}]]},
    'keeper': {'title': 'Storekeeper', 'work': 'storehouse', 'quests': ['fetch'], 'questChance': 0.8,
               'lines': [['torch', 8, 'sells', {'price': 2}], ['rope', 2, 'sells', {'price': 3}], ['fuel_cell', 1, 'sells', {}], ['pack_canister', 2, 'sells', {}],
                         ['biomass', 16, 'buys', {}], ['aerium', 8, 'buys', {}], ['salt_crystal', 8, 'buys', {}], ['iron_dust', 16, 'buys', {}], ['packed_biomass', 4, 'buys', {}],
                         ['breathleaf', 4, 'buys', {}], ['sea_salt', 4, 'buys', {}]]},
    'priest': {'title': 'Keeper of the Shrine', 'work': 'holy', 'quests': ['find', 'deliver'], 'questChance': 0.5, 'lines': [['candle', 2, 'sells', {'price': 2}], ['book', 1, 'sells', {'price': 4}]]},
    'alchemist': {'title': 'Apothecary', 'work': 'lore', 'quests': ['fetch', 'hunt'], 'questChance': 0.6,
                  'lines': [['med_patch', 2, 'sells', {}], ['med_pack', 1, 'sells', {}], ['thermal_pack', 1, 'sells', {}], ['rad_flush', 1, 'sells', {}], ['toxin_filter', 1, 'sells', {}],
                            ['honey_bottle', 1, 'sells', {'price': 5}], ['trauma_kit', 1, 'sells', {'standing': 2}],
                            ['breathleaf', 4, 'buys', {}], ['biomass', 8, 'buys', {}], ['aerium', 4, 'buys', {}], ['sea_frond', 4, 'buys', {}], ['glass_bottle', 4, 'buys', {'price': 1}]]},
    'mage': {'title': 'Scholar', 'work': 'lore', 'quests': ['find', 'fetch'], 'questChance': 0.6,
             'lines': [['data_shard', 2, 'sells', {}], ['nav_matrix', 1, 'sells', {}], ['far_locator', 1, 'sells', {'price': 9}], ['tech:tool', 1, 'sells', {'price': 55, 'standing': 2}],
                       ['amethyst_shard', 4, 'buys', {}], ['quartz', 4, 'buys', {}], ['emerald', 1, 'buys', {}], ['diamond', 1, 'buys', {}], ['fire_opal', 1, 'buys', {}],
                       ['neural_cache', 1, 'buys', {}], ['mind_crystal', 1, 'buys', {}]]},
    'guard': {'title': 'Guard', 'work': 'patrol', 'quests': ['hunt', 'defend'], 'questChance': 0.7, 'lines': [['arrow', 16, 'sells', {'price': 3}], ['bow', 1, 'sells', {'price': 8}]]},
    'folk': {'title': '', 'work': 'chores', 'quests': ['fetch', 'deliver', 'find'], 'questChance': 0.45, 'lines': []},
}
JOBS = {'tavern': 'innkeeper', 'tavern_small': 'innkeeper', 'hall': 'leader', 'hall_small': 'leader', 'workshop': 'smith', 'storehouse': 'keeper',
        'shrine': 'priest', 'crypt': 'priest', 'alchemy': 'alchemist', 'mage': 'mage'}

# ------------------------------------------------------------------ quests (the reference's per-role pools, our five kinds)
QUESTS = {
    'fetch': {'need': [6, 16], 'pay': [6, 14], 'rep': 3, 'xp': 6,
              'items': ['biomass', 'aerium', 'salt_crystal', 'iron_dust', 'breathleaf', 'leather', 'wool', 'quartz', 'coal', 'iron_ingot', 'copper_ingot'],
              'text': ["We're short of {item}. Bring me {n} and I'll pay you well.", "Could you find {n} {item}? The stores are near empty.",
                       "{n} {item}, that's all I ask. I'd go myself but there's work here."]},
    'hunt': {'pay': [14, 26], 'rep': 5, 'xp': 14, 'dist': [70, 140],
             'text': ["A {beast} has been taking our stock. It was seen {dir} of here, {d} blocks out. Bring it down.",
                      "There's a {beast} prowling {dir} of the walls, maybe {d} blocks. It's grown bold. Hunt it.",
                      "Nobody goes {dir} any more: a great {beast} lairs out there, {d} blocks off. Deal with it and you'll have our thanks."]},
    'deliver': {'pay': [8, 18], 'rep': 4, 'xp': 8,
                'text': ["Take this parcel to {to} at {place}. Mind it's not opened.", "{to} at {place} is waiting on this. Will you carry it?",
                         "A sealed parcel for {to}, in {place}. They'll pay you when it's in their hands."]},
    'defend': {'pay': [22, 38], 'rep': 8, 'xp': 20, 'raiders': [3, 6], 'delay': [25, 50],
               'text': ["Marauders have been camped near us for days. When they come, stand with us.", "They'll be at the edge of town before long: raiders, after our stores. Help us hold.",
                        "We've had word of a raid. Our guards are few. Will you fight beside them?"]},
    'find': {'pay': [8, 16], 'rep': 4, 'xp': 10, 'dist': [80, 700],
             'text': ["Our scouts saw {site} {dir} of here. Find it and tell me what's there.", "There's {site} out {dir}, {d} blocks or so. Go and look, and come back to me.",
                      "Something's out {dir} of here: {site}, they say. See it with your own eyes for me."]},
}
PAY = {   # what a quest gives beside its coins: by the standing it was taken at (gear, tech modules)
    'gear': ['iron_sword', 'iron_pickaxe', 'shield', 'iron_helmet', 'iron_boots', 'bow', 'steel_sword', 'med_pack', 'battery_dense', 'trauma_kit'],
    'techChance': [0.0, 0.1, 0.2, 0.35, 0.5, 0.6],   # by standing step
    'gearChance': 0.35,
}
STANDING = {'names': ['Stranger', 'Visitor', 'Friend', 'Trusted', 'Honoured', 'Hero'], 'at': [0, 10, 30, 60, 100, 160], 'discount': 0.05}

# ------------------------------------------------------------------ what they say
TALK = {
    'greet': ["Welcome to {place}, traveller.", "A new face! Welcome to {place}.", "Well met. You're far from home, I'd say.", "Mind your step: the streets of {place} are old.",
              "Ah, the sky-walker. We saw your ship come down.", "Peace on you. {place} is a quiet place, mostly."],
    'role': {
        'leader': ["I keep {place} together, for my sins.", "If you'd help us, I've work worth paying for.", "Our people have lived here {age} years. We mean to stay."],
        'innkeeper': ["Sit, eat, drink. A bed's three coins a night.", "Ale's fresh. The stew's... honest.", "Travellers bring news. What's out there?"],
        'smith': ["Iron and steel, made by these hands.", "Bring me ingots and I'll pay. Need a blade? I've a few.", "Mind the forge, it bites."],
        'trader': ["Goods from every road. Have a look.", "I'll buy what's rare and sell what's dear.", "Trade's slow. Show me something worth the walk."],
        'keeper': ["Every sack and barrel counted. I buy what the land gives.", "Biomass, aerium, salt: the stores always want more.", "Mind the crates, they're stacked high."],
        'priest': ["Sit a while. The shrine is open to all.", "The old ones watch over {place}.", "Light a candle, if you've a mind to."],
        'alchemist': ["Salves, packs, tinctures. What ails you?", "Bring me herbs and I'll make you something worth having.", "Don't touch the green one."],
        'mage': ["The stars have more to say than people think.", "I study what the old builders left. You've seen their stones?", "Knowledge has a price. So do my wares."],
        'guard': ["Keep your weapon sheathed in town.", "Quiet watch tonight, I hope.", "If you hear a horn, it's raiders. Stand with us."],
        'folk': ["Lovely day for it.", "Have you been to the tavern? Best ale for a hundred blocks.", "I've lived in {place} all my life.", "Strange beasts out past the fields lately."]},
    'night': ["It's late, friend. Come back in the morning.", "Mm? Sleeping...", "The tavern's open late, if you need a bed."],
    'world': ["This world gives little, but we make do.", "The {biome} land here is kinder than it looks.", "Storms come off the hills some days. Stay inside when they do."],
    'thanks': ["Thank you. You've done {place} a good turn.", "You're a friend of {people} now.", "Well done. Here's what I promised."],
    'notYet': ["Not yet, I see. Come back when it's done.", "You've not finished, have you?"],
    'busy': ["I've nothing for you today. Ask the others.", "Nothing needs doing that I can't do myself. Today, anyway."],
    'room': ["The beds upstairs are yours for the night. Sleep well.", "Pick any bed in the corner. Don't snore."],
    'parcel': ["For me? At last. Here, for your trouble.", "From {from}? Good. You've earned this."],
}

# ------------------------------------------------------------------ writing it
def tile_names(d): return json.loads((d / 'tiles.json').read_text())['names']


def put_block(bj, bkeys, key, base, upd, names):
    if key in bkeys and not bkeys[key].get(OWN): raise SystemExit("settlements.py: %s is someone else's block already" % key)
    b = copy.deepcopy(bkeys[base])
    for k in ('id', 'family', 'base', 'aliases', 'itemsSpace', 'farLife', 'theme', 'f6', 'shipHold', 'helm', 'restsOn', 'container', 'lightColor', 'light',
              'furniture', 'seat', 'table', 'bunkTop', 'bunkBase', 'hull', 'shipScreen', 'organicShape', 'organic', 'lowpolyHead', 'lowpolyItem', 'shapeKind'):
        b.pop(k, None)
    for k, v in upd.items():
        if v is None: b.pop(k, None)
        else: b[k] = v
    b['key'] = key; b[OWN] = True
    b.setdefault('light', 0); b.setdefault('lightAtt', 0); b.setdefault('tier', 0)
    if key in bkeys: b['id'] = bkeys[key]['id']; bj['blocks'][b['id']] = b
    else: b['id'] = len(bj['blocks']); bj['blocks'].append(b)
    bkeys[key] = b
    faces = bj['faces']
    while len(faces) <= b['id']: faces.append([0] * 6)
    t = b.get('tex', key)
    def tid(n):
        if n not in names: raise SystemExit('settlements.py: %s: no tile %s' % (key, n))
        return names[n]
    if isinstance(t, str): faces[b['id']] = [tid(t)] * 6
    else:
        side = tid(t.get('side', t.get('top'))); top = tid(t.get('top', t.get('side'))); bottom = tid(t.get('bottom', t.get('top', t.get('side'))))
        faces[b['id']] = [side, side, top, bottom, side, side]


def shape_box(p):
    lo, hi = p['box']
    c = lambda v: max(0.0, min(16.0, round((v + 0.5) * 16, 2)))
    x0, x1, y0, y1, z0, z1 = c(lo[0]), c(hi[0]), c(lo[1]), c(hi[1]), c(lo[2]), c(hi[2])
    if y1 - y0 < 1: y1 = min(16.0, y0 + 1)
    if x1 - x0 < 1: x1 = min(16.0, x0 + 1)
    if z1 - z0 < 1: z1 = min(16.0, z0 + 1)
    return [{'b': [x0, y0, z0, x1, y1, z1], 'side': 'spruce_planks', 'end': 'spruce_planks'}]


def main(d):
    d = pathlib.Path(d)
    names = tile_names(d)
    for t in KIT.used_tiles():
        if t not in names: raise SystemExit('settlements.py: the kit wants the tile %s' % t)
    for r in ROOFS.values():
        for t in r:
            if t not in names: raise SystemExit('settlements.py: a roof wants the tile %s' % t)
    bj = json.loads((d / 'blocks.json').read_text()); items = json.loads((d / 'items.json').read_text())
    mobs = json.loads((d / 'mobs.json').read_text()); market = json.loads((d / 'space' / 'market.json').read_text())
    bkeys = {b['key']: b for b in bj['blocks'] if isinstance(b, dict)}
    for c, C in CULTURES.items():
        for k in ('wall', 'upper', 'post', 'beam', 'floor', 'found', 'plaza', 'street', 'window'):
            if C[k] not in bkeys: raise SystemExit('settlements.py: %s wants the block %s' % (c, C[k]))
    props = KIT.build()
    sj = json.loads((d / 'shapes.json').read_text())
    made = []
    # ---- the kit's blocks: each a low-poly prop over its own box
    for name, p in props.items():
        if name.startswith('sv_bed_'): continue
        f = p['flags']
        tex = 'spruce_planks'
        upd = {'name': KIT.NAMES.get(name, name), 'render': 6, 'solid': f.get('solid', True), 'opaque': False, 'facingModel': True, 'tex': tex, 'drop': None,
               'hardness': 1.5, 'tool': 'axe', 'sound': 'wood', 'lowpoly': name, 'shape': name + '_box', 'settleProp': True}
        if f.get('light'): upd['light'] = f['light']; upd['lightColor'] = KIT.LIGHT_WARM
        for k in ('table', 'furniture', 'seat'):
            if k in f: upd[k] = f[k]
        put_block(bj, bkeys, name, 'op_table', upd, names)
        sj['shapes'][name + '_box'] = shape_box(p)
        made.append(name)
    put_block(bj, bkeys, 'sv_bed', 'op_bed', {'name': 'Straw Bed', 'tex': 'spruce_planks', 'drop': None, 'lowpoly': 'sv_bed_foot', 'lowpolyHead': 'sv_bed_head',
              'lowpolyItem': 'sv_bed_item', 'sound': 'wood', 'shapeKind': bkeys['op_bed'].get('shapeKind', 11), 'settleProp': True, 'bed': True, 'render': bkeys['op_bed']['render']}, names)
    made.append('sv_bed')
    # ---- the roofs: a roof cell's slope, ridge and gable drawn low-poly (render/mesh_settle.cpp); solid, keeping the sky out
    for r, (top, under, trim) in ROOFS.items():
        put_block(bj, bkeys, 'settle_roof_' + r, 'far_shell', {'name': 'Roof', 'render': 3, 'solid': True, 'opaque': True, 'organic': True, 'organicShape': 'settle_roof',
                  'tex': {'top': top, 'side': under, 'bottom': trim}, 'hardness': 1.5, 'tool': 'axe', 'sound': 'wood', 'drop': None, 'natural': False, 'settleRoof': True,
                  'farShell': None}, names)
        made.append('settle_roof_' + r)
    for k in made:
        it = items.get(k, {})
        if it and not it.get(OWN): raise SystemExit("settlements.py: %s is someone else's item already" % k)
        items[k] = {'key': k, 'name': bkeys[k]['name'], 'maxStack': 64, 'icon': 'block:' + k, 'block': k, 'hidden': True, OWN: True}
    # ---- the parcel a delivery carries
    if items.get('settle_parcel') and not items['settle_parcel'].get(OWN): raise SystemExit("settlements.py: settle_parcel is someone else's item already")
    items['settle_parcel'] = dict(items.get('settle_parcel', {}), **{'key': 'settle_parcel', 'name': 'Sealed Parcel', 'maxStack': 1, 'icon': 'paper', 'spaceModel': 'bundle',
                                  'desc': "A parcel wrapped in oilcloth and sealed with a settlement's mark. Hand it to the one it's for.", OWN: True})
    # ---- the townsfolk
    if mobs.get('settler') and not mobs['settler'].get(OWN): raise SystemExit("settlements.py: settler is someone else's creature already")
    mobs['settler'] = {'model': 'raider', 'label': 'a settler', 'hp': 24, 'w': 0.3, 'h': 1.8, 'speed': 2.4, 'npc': True, 'voice': 'villager', 'noDismember': True, 'noPush': True, OWN: True}
    # ---- the trade lines: each priced from the market's base when it has one
    base = {g['item']: g['base'] for g in market['goods']}
    roles = copy.deepcopy(ROLES)
    for rk, R in roles.items():
        out = []
        for item, n, way, more in R['lines']:
            if not item.startswith('tech:') and item != 'room' and item not in items: raise SystemExit('settlements.py: %s trades %s, which is no item' % (rk, item))
            price = more.get('price')
            if price is None:
                if item not in base: raise SystemExit('settlements.py: %s has no price and the market lists no base for it' % item)
                b = base[item] * n
                price = max(1, round(b * (1.3 if way == 'sells' else 0.75)))
            line = {'item': item, 'n': n, 'sells': way == 'sells', 'price': price}
            if more.get('standing'): line['standing'] = more['standing']
            out.append(line)
        R['lines'] = out
    for q in QUESTS['fetch']['items']:
        if q not in items: raise SystemExit('settlements.py: a fetch wants %s, which is no item' % q)
    for g in PAY['gear']:
        if g not in items: raise SystemExit('settlements.py: the pay gives %s, which is no item' % g)
    # ---- the rooms: each plan's rows the same width, its letters known
    for kind, plans in ROOMS.items():
        for p in plans:
            w = len(p['floor'][0]); h = len(p['floor'])
            for layer, legend in (('floor', FLOOR), ('wall', WALL), ('ceil', CEIL)):
                rows = p.get(layer, [])
                if len(rows) != h or any(len(r) != w for r in rows): raise SystemExit('settlements.py: %s %s rows are not %dx%d' % (kind, layer, w, h))
                for r in rows:
                    for ch in r:
                        if ch != '.' and ch not in legend: raise SystemExit('settlements.py: %s %s: no piece %r' % (kind, layer, ch))
            if w % 2 == 0: raise SystemExit('settlements.py: %s is %d wide: a door wants a middle column' % (kind, w))
            door = p['floor'][-1][w // 2]
            if door != '.': raise SystemExit('settlements.py: %s: something stands in its doorway' % kind)
    js = {
        '_doc': "Settlements on the rolled worlds (tools/port/settlements.py writes it; gen/settlements.cpp lays them out, sim/settlements.cpp lives in "
                "them): the numbers, each people's way of building, which peoples on which worlds, the rooms (baked plans: floor, wall and ceiling layers), "
                "the buildings, the roles and their trade lines (prices in coins: sells at the market's base x 1.3, buys at x 0.75), the quests, the pay, "
                "the standing ladder, and what the folk say.",
        'version': 1, 'numbers': NUMBERS, 'cultures': CULTURES, 'roofs': {k: {'block': 'settle_roof_' + k, 'top': v[0], 'under': v[1], 'trim': v[2]} for k, v in ROOFS.items()},
        'biomePeoples': BIOME_PEOPLES, 'floor': FLOOR, 'wall': WALL, 'ceil': CEIL, 'rooms': ROOMS, 'buildings': BUILDINGS, 'roles': roles, 'jobs': JOBS,
        'quests': QUESTS, 'pay': PAY, 'standing': STANDING, 'talk': TALK, 'colours': KIT.COLOURS,
    }
    (d / 'space' / 'settlements.json').write_text(json.dumps(js, indent=1, ensure_ascii=False) + '\n')
    pj = {name: {k: v for k, v in p.items() if k not in ('box', 'flags')} for name, p in props.items()}
    for v in pj.values(): v['paints'] = KIT.PAINTS
    (d / 'space' / 'props_settle.json').write_text(json.dumps({
        '_doc': "The settlements' furniture kit as low-poly props (assets/prop_data.h; tools/port/settlements_props.py): each a list of the low-poly kit's "
                "shapes painted from the DokuQuest Base pack's pictures.", 'props': pj}, indent=0, ensure_ascii=False) + '\n')
    (d / 'shapes.json').write_text(json.dumps(sj, indent=1))
    (d / 'blocks.json').write_text(json.dumps(bj, separators=(',', ':'), ensure_ascii=False))
    (d / 'items.json').write_text(json.dumps(items, separators=(',', ':'), ensure_ascii=False))
    (d / 'mobs.json').write_text(json.dumps(mobs, separators=(',', ':'), ensure_ascii=False))
    print('settlements: %d props, %d blocks, %d cultures, %d room plans' % (len(props), len(made), len(CULTURES), sum(len(v) for v in ROOMS.values())))


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
