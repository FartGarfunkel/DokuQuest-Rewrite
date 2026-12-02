#!/usr/bin/env python3
"""Space places (stream 10): asteroid fields and their mining, the derelict freighters to board, the ships going about a
system and the pirates: data/space/space_places.json (gen/asteroids.h, gen/derelict_realm.h, sim/space_places.h,
sim/space_traffic.h).

The numbers are the open-space reference's own (its solar-generation globals' asteroid settings, its freighter-dungeon
table, its abandoned-freighter reward tables, its AI-ship globals and traffic weights, its pirate timers), mapped onto our
things and our scale (a block a metre; one system unit 50,000 blocks, as the ship's free flight has it). What a reward
line gives is one of ours: an item, a made trade good of a kind (data/space/market.json), ship parts by module kind, a
storage slot for the ship's hold, a rolled tech module; lines with nothing of ours yet keep their weight and give nothing,
so the odds stay the reference's. Coins: one scale for the reference's money everywhere (tools/port/money.py: 2,500 of its
units or ten of its nanites to one gold coin, by our stations' prices).

Run alone on data/: python3 tools/port/space_places_kit.py data
"""
import json, pathlib, sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from ship_salvage import FUNCTIONAL, COSMETIC   # (the corvette parts by kind, as the wreck tables weigh them)
import money   # (one scale for the reference's money: tools/port/money.py)

UNIT_COINS = money.UNITS_PER_COIN      # the reference's units to one gold coin (our stations' prices)
NANITE_COINS = money.NANITES_PER_COIN  # its nanites to one gold coin

def coins(lo, hi): return {'give': 'item', 'item': 'gold_coin', 'min': money.coins_of_units(lo), 'max': money.coins_of_units(hi)}
def nanites(lo, hi): return {'give': 'item', 'item': 'gold_coin', 'min': money.coins_of_nanites(lo), 'max': money.coins_of_nanites(hi)}
def item(k, lo=1, hi=None): return {'give': 'item', 'item': k, 'min': lo, 'max': hi or lo}
def goods(cat, lo=1, hi=None): return {'give': 'goods', 'cat': cat, 'min': lo, 'max': hi or lo}
def parts(kinds, lo, hi): return {'give': 'parts', 'kinds': kinds, 'min': lo, 'max': hi, 'cockpits': True}
def slot(lo=1, hi=None): return {'give': 'holdSlot', 'min': lo, 'max': hi or lo}
def tech(target, cls='C'): return {'give': 'tech', 'target': target, 'class': cls, 'min': 1, 'max': 1}
NONE = {'give': 'none'}
def line(chance, what, ref): d = dict(what); d['chance'] = chance; d['ref'] = ref; return d

# ---------------------------------------------------------------- asteroid fields
# Each kind's numbers: its size (the reference's scale over its rock mesh's radius, 53 blocks; the landmarks' mesh 45), how
# its sizes spread (a factor from lo to hi, the curve leaning to the small end), its health, the spacing of its clusters,
# the window of the field noise it appears in (none: everywhere), the noise's scale, and how far off it fades.
ASTEROIDS = {
    'blocksPerUnit': 50000,
    'baseRadius': 53, 'largeBaseRadius': 45,
    'kinds': {
        'common': {'scale': 0.28, 'variance': [0.25, 1.6], 'health': 1000, 'spacing': 3225, 'noise': [0.78, 0.92], 'noiseScale': 50000, 'fade': 9000, 'mine': True},
        'fuel':   {'scale': 0.28, 'variance': [0.25, 1.6], 'health': 1000, 'spacing': 4515, 'noise': None, 'noiseScale': 50000, 'fade': 9000, 'mine': True},
        'large':  {'scale': 2.0,  'variance': [0.25, 1.6], 'health': 400,  'spacing': 9000, 'noise': [0.30, 0.60], 'noiseScale': 120000, 'fade': 9000, 'mine': False},
        'rare':   {'scale': 1.6,  'variance': [0.25, 1.6], 'health': 1400, 'spacing': 4250, 'noise': [0.86, 0.90], 'noiseScale': 50000, 'fade': 9000, 'mine': True},
    },
    'noiseOctaves': 2,
    # (the reference's: no rocks within 10,000 of a world, 5,000 of a station or where ships arrive)
    'worldClear': 10000, 'stationClear': 5000,
    # where a field lies from its world (blocks from the world's middle, within the reference's 40,000 for things in space)
    'fieldFrom': 15000, 'fieldTo': 32000,
    # a cluster: how many rocks, how far they spread (of the spacing); the parking spot's clear bubble and its nearest rocks
    'clusterSpread': 0.13, 'parkClear': 24, 'parkNear': [34, 420], 'parkRocks': 46,
    'fieldRadius': 12000, 'drawMost': 4000,
    # a system with rare rocks, by its star's colour (yellow, green, blue, red, purple: ours amber, green, blue, red, violet)
    'rareSystem': {'amber': 0.01, 'green': 0.05, 'blue': 0.10, 'red': 0.12, 'violet': 0.50},
    'someRares': 0.2, 'lotsOfRares': 0.9,
    # a fuel-rich field among a system's (the reference's fuel rocks are everywhere; a field of ours leans one way)
    'fuelRichField': 0.25,
    # the beam: seconds on a rock = its health / (the tool's speed x this): a common rock about five seconds of a Mk1's beam
    'beamPerSpeed': 33,
    'regrowSeconds': 1800,
    # what a rock gives (the reference's: a common rock 3-5 of its main metal, the pale one, 20% as many of its second, the
    # yellow, 50% its fuel x5, 20% a geode; a rare one 5-10 of its white rare metal, 20% its geode, 0.5% a locator; a
    # fuel-rich rock its fuel x10): the space era's own asteroid metals and cruise ice where the items stream has made them
    # (tools/port/items_space.py), else our nearest (crushed silver, gold, crude, the far stars' crystal); fuel counted in
    # fuel cells' worth (a cell is about ten of the reference's fuel)
    'yields': 'YIELDS',
    # their looks: the Base pack's stone and ore pictures, a picture a facet (body: the rock; vein: the facets showing ore)
    'looks': {
        'common': {'body': ['cobbled_gabbro', 'basalt', 'cobbled_slate', 'cobbled_gabbro'], 'vein': ['gold_ore', 'silver_ore'], 'veins': 0.18, 'col': '6d89ab'},
        'fuel':   {'body': ['crude_shale', 'cobbled_basalt'], 'vein': ['frozen_crude', 'basalt_coal_ore'], 'veins': 0.3, 'col': '3c3a40'},
        'large':  {'body': ['andesite', 'tuff', 'cobbled_gabbro'], 'vein': [], 'veins': 0, 'col': '7a7e86'},
        'rare':   {'body': ['gloomstone', 'cobbled_basalt'], 'vein': ['nebulite_ore', 'amethyst_block'], 'veins': 0.35, 'col': '5a5c8a'},
    },
}

# ---------------------------------------------------------------- derelict freighters
# The reference's freighter dungeons: a grid of cells 13 x 4 x 13 (each 8 x 4 x 8 blocks: its corridor and room pieces' own
# size), the way in at (6, 3, 0), seven rooms along the main way, rooms branching off it by each kind's odds, a hangar
# first and the captain's room last (at the seventh or later), a crew log on the way and the captain's after it. Layouts by
# the ship's purpose (medical or cargo) and what went wrong aboard (turrets, floaters, bugs, slime; the maze is a short one).
DERELICT = {
    'cell': [8, 4, 8], 'grid': [13, 4, 13], 'entrance': [6, 3, 0], 'straight': 1.25,
    'layouts': {
        'medi_turrets':  {'rooms': 7, 'main': {'barracks': 0.75, 'barracks_s': 0.33, 'medical': 0.8, 'medical_s': 0.33}, 'need': {'barracks': 1, 'barracks_s': 1, 'medical': 2}, 'hazard': 'turrets'},
        'medi_floaters': {'rooms': 7, 'main': {'barracks': 0.75, 'barracks_s': 0.33, 'medical': 0.8, 'medical_s': 0.33}, 'need': {'barracks': 1, 'barracks_s': 1}, 'hazard': 'floaters'},
        'medi_bugs':     {'rooms': 7, 'main': {'barracks': 0.75, 'barracks_s': 0.33, 'medical': 0.8, 'medical_s': 0.33}, 'need': {'barracks': 1, 'barracks_s': 1, 'medical_s': 1}, 'hazard': 'bugs'},
        'medi_slime':    {'rooms': 7, 'main': {'barracks': 0.75, 'barracks_s': 0.33, 'medical': 0.8, 'medical_s': 0.33}, 'need': {'barracks': 1, 'barracks_s': 1}, 'hazard': 'slime'},
        'cargo_turrets': {'rooms': 7, 'main': {'barracks': 0.75, 'barracks_s': 0.33, 'cargo': 0.8, 'cargo_s': 0.33}, 'need': {'barracks': 1, 'barracks_s': 1}, 'hazard': 'turrets'},
        'cargo_floaters': {'rooms': 7, 'main': {'barracks': 0.75, 'barracks_s': 0.33, 'cargo': 0.8, 'cargo_s': 0.33}, 'need': {'barracks': 1, 'barracks_s': 1}, 'hazard': 'floaters'},
        'cargo_bugs':    {'rooms': 7, 'main': {'barracks': 0.75, 'barracks_s': 0.33, 'cargo': 0.8, 'cargo_s': 0.33}, 'need': {'barracks': 1, 'cargo_s': 1}, 'hazard': 'bugs'},
        'cargo_slime':   {'rooms': 7, 'main': {'barracks': 0.75, 'barracks_s': 0.33, 'cargo': 0.8, 'cargo_s': 0.33}, 'need': {'barracks': 1, 'barracks_s': 1}, 'hazard': 'slime'},
    },
    # each room kind: its cells (x by z), its height in cells, the stores in it and the tables they hold
    'rooms': {
        'hangar':     {'cells': [3, 3], 'tall': 3, 'stores': []},
        'corridor':   {'cells': [1, 1], 'tall': 1, 'stores': []},
        'barracks':   {'cells': [2, 2], 'tall': 1, 'stores': [['locker', 'aband_locker'], ['locker', 'aband_locker'], ['case', 'aband_case']]},
        'barracks_s': {'cells': [1, 2], 'tall': 1, 'stores': [['locker', 'aband_locker'], ['case', 'aband_case']]},
        'medical':    {'cells': [2, 2], 'tall': 1, 'stores': [['caps', 'aband_caps'], ['caps', 'aband_caps'], ['crate', 'aband_crate']]},
        'medical_s':  {'cells': [1, 2], 'tall': 1, 'stores': [['caps', 'aband_caps'], ['case', 'aband_nanites']]},
        'cargo':      {'cells': [2, 2], 'tall': 1, 'stores': [['crate', 'aband_crate'], ['crate', 'aband_crate'], ['crate', 'aband_crate'], ['case', 'aband_case']]},
        'cargo_s':    {'cells': [1, 2], 'tall': 1, 'stores': [['crate', 'aband_crate'], ['crate', 'aband_crate']]},
        'supply':     {'cells': [1, 1], 'tall': 1, 'stores': [['crate', 'aband_supply']]},
        'end':        {'cells': [3, 2], 'tall': 2, 'stores': [['crate', 'aband_end_parts'], ['case', 'aband_end_nanites'], ['locker', 'aband_slot']]},
    },
    # a derelict at a star (the reference finds one by a signal; ours lie in some systems' space): by how the system is
    # peopled; the home system always has the one the ship first finds
    'odds': {'settled': 0.5, 'abandoned': 0.9, 'empty': 0.6},
    'fromWorld': [18000, 30000],
    'cold': -60, 'gravity': 1,
    # its hazards (the reference's spawners: bugs, drones, floaters; its slime layers; its turrets)
    'hazards': {
        'bugs': {'creature': 'rust_crawler', 'perRoom': [1, 3]},
        'floaters': {'perRoom': [1, 3], 'radius': 2.6, 'damage': 8, 'drift': 0.6, 'health': 6},
        'turrets': {'perRoom': [1, 1], 'range': 14, 'damage': 2, 'rate': 1.2, 'health': 10},
        'slime': {'perRoom': [2, 5], 'radius': 1.6, 'damage': 1.5},
    },
}

# the reward tables of an abandoned freighter's stores (the reference's R_ABAND_*: "one" a single pick by weight, "all"
# every line on its own); salvaged by sim/ship_salvage.h's rolls, merged with the wrecks'
TABLES = {
    'aband_crate': {'mode': 'one', 'lines': [
        line(8, NONE, 'a furniture blueprint (none of ours yet)'),
        line(65, item('multitool_battery', 1, 2), 'the hand tool\'s ammunition'),
        line(3, tech('ship', 'B'), 'a rolled hyperdrive module'), line(3, tech('ship', 'B'), 'a rolled pulse-engine module'),
        line(3, tech('ship', 'B'), 'a rolled ship-shield module'), line(3, tech('ship', 'B'), 'a rolled ship-gun module'),
        line(2, goods('exotics'), 'old bones'), line(2, goods('exotics'), 'salvage curios'),
        line(2, goods('exotics'), 'a bio-sample'), line(2, goods('exotics'), 'a deep-sea relic'),
        line(5, NONE, 'a frigate token (none of ours)'),
        line(10, goods('exotics', 1, 3), 'storm crystals'), line(10, goods('exotics', 1, 3), 'a fiend\'s core'),
        line(10, goods('exotics', 1, 3), 'a fish core'), line(10, goods('exotics', 1, 3), 'eyeballs'),
        line(40, goods('any', 1, 3), 'the top tier of the system\'s trade goods'),
        line(20, item('ship_scrap', 2, 6), 'rusted metal')]},
    'aband_case': {'mode': 'one', 'lines': [
        line(1, goods('exotics'), 'a crew document'),
        line(10, coins(20000, 100000), 'units, the larger'),
        line(40, nanites(20, 50), 'nanites'),
        line(40, coins(5000, 10000), 'units'),
        line(10, nanites(50, 200), 'nanites, the more'),
        line(40, item('ship_scrap', 2, 6), 'rusted metal')]},
    'aband_caps': {'mode': 'one', 'lines': [
        line(20, item('air_canister', 1, 2), 'oxygen'),
        line(20, item('thermal_pack'), 'sodium for the hazard shield: our thermal pack')]},
    'aband_locker': {'mode': 'one', 'lines': [
        line(10, NONE, 'grenade fuel (none of ours)'),
        line(1, tech('tool'), 'a rolled bolt-caster module'), line(1, tech('tool'), 'a rolled grenade module'),
        line(1, tech('tool'), 'a rolled grenade module'), line(1, tech('tool'), 'a rolled rail module'),
        line(1, tech('tool'), 'a rolled scatter module'), line(1, tech('tool'), 'a rolled pulse module'),
        line(1, tech('suit'), 'a rolled cold-shield module'), line(1, tech('suit'), 'a rolled shield module'),
        line(1, tech('suit'), 'a rolled jetpack module'), line(1, tech('suit'), 'a rolled life-support module'),
        line(20, item('multitool_battery', 1, 2), 'the hand tool\'s ammunition'),
        line(20, coins(5000, 10000), 'units'), line(20, nanites(20, 50), 'nanites'),
        line(10, goods('commodities'), 'buds'),
        line(10, goods('exotics'), 'a war curio'), line(10, goods('exotics'), 'a war curio'),
        line(10, goods('exotics'), 'an explorer\'s curio'), line(10, goods('exotics'), 'an explorer\'s curio'),
        line(10, goods('exotics'), 'a trader\'s curio'), line(10, goods('exotics'), 'a trader\'s curio'),
        line(70, goods('any', 1, 3), 'the first tier of the system\'s trade goods'),
        line(20, item('ship_scrap', 2, 5), 'rusted metal')]},
    'aband_nanites': {'mode': 'one', 'lines': [
        line(40, goods('exotics'), 'a found product'),
        line(60, nanites(15, 30), 'nanites')]},
    'aband_supply': {'mode': 'all', 'lines': [
        line(100, NONE, 'three repair kits (none of ours)'),
        line(100, item('fuel_cell', 2, 3), 'launch fuel'),
        line(100, item('crude_lump', 2, 3), 'the pulse engine\'s fuel'),
        line(100, item('thermal_pack', 1, 2), 'sodium: our thermal packs')]},
    'aband_gift': {'mode': 'all', 'lines': [
        line(100, item('multitool_battery', 3), 'the hand tool\'s ammunition'),
        line(100, item('fuel_cell', 3), 'starship launch fuel'),
        line(100, item('air_canister', 3), 'power cells')]},
    'aband_end_parts': {'mode': 'all', 'lines': [
        line(60, parts(FUNCTIONAL, 1, 1), 'a working corvette part'),
        line(100, parts(COSMETIC, 2, 3), 'two or three cosmetic corvette parts')]},
    'aband_end_nanites': {'mode': 'all', 'lines': [line(100, nanites(400, 600), 'nanites for reaching the captain')]},
    'aband_slot': {'mode': 'all', 'lines': [line(100, slot(1), 'a freighter storage token: the hold gains a slot')]},
    # a pirate's wreck when one is shot down (the reference's pirate loot: a pick from its salvage)
    'pirate_loot': {'mode': 'one', 'lines': [
        line(40, item('ship_scrap', 3, 6), 'salvage'),
        line(25, coins(10000, 50000), 'units'),
        line(20, goods('any', 1, 2), 'stolen goods'),
        line(10, tech('ship', 'C'), 'a rolled ship module'),
        line(5, parts(FUNCTIONAL, 1, 1), 'a corvette part')]},
}

# ---------------------------------------------------------------- the ships about a system
TRAFFIC = {
    # the reference: at most 15 traders within 10,000; they warp in (a flash at 0.98 s, faded in over 2 s), arrive at 300
    # and leave the same way
    'most': 15, 'near': 10000, 'arriveSpeed': 300, 'cruise': [90, 220], 'warpIn': 0.5, 'fadeIn': 2.0,
    'spawnFrom': [2500, 9000], 'roundSeconds': [70, 160], 'gapSeconds': [10, 60],
    # the classes' weights by the system's economy (the reference's eight weightings; ours read by economy index)
    'classes': ['shuttle', 'hauler', 'fighter', 'explorer', 'exotic'],
    'weights': [
        {'hauler': 100, 'fighter': 50, 'explorer': 50, 'shuttle': 100, 'exotic': 1},
        {'hauler': 50, 'fighter': 100, 'explorer': 50, 'shuttle': 100, 'exotic': 1},
        {'hauler': 50, 'fighter': 50, 'explorer': 100, 'shuttle': 100, 'exotic': 1},
        {'hauler': 100, 'fighter': 100, 'explorer': 100, 'shuttle': 100, 'exotic': 1},
        {'hauler': 100, 'fighter': 100, 'explorer': 100, 'shuttle': 100, 'exotic': 1},
        {'hauler': 100, 'fighter': 100, 'explorer': 100, 'shuttle': 100, 'exotic': 1},
        {'hauler': 100, 'fighter': 100, 'explorer': 100, 'shuttle': 100, 'exotic': 1},
        {'hauler': 100, 'fighter': 100, 'explorer': 100, 'shuttle': 100, 'exotic': 1}],
    # how busy, by the system's conflict (the reference's spawn frequency multipliers: low, default, high, pirate)
    'busy': [0.5, 2.0, 5.0, 2.0], 'slotsAt': [4, 9, 15, 9],
    'pirateClass': 0.10, 'pirateClassPirateSystem': 0.85,
    'speeds': {'shuttle': [80, 140], 'hauler': [60, 110], 'fighter': [140, 240], 'explorer': [100, 180], 'exotic': [120, 200]},
    # each class as our corvette parts (the measured cockpits, rooms, wings, boosters and engines on the smooth-world tree)
    'looks': {
        'shuttle':  {'cockpits': ['cockpit_a', 'cockpit_b'], 'rooms': [['hab_core_1x1']], 'side': ['wing_swept', 'wing_e', 'booster_n'], 'aft': ['engine_a', 'engine_b', 'engine_c']},
        'hauler':   {'cockpits': ['cockpit_b', 'cockpit_d'], 'rooms': [['hab_core', 'hab_core_1x1'], ['hab_core', 'hab_core']], 'side': ['booster_r', 'booster_n', 'booster_x'], 'aft': ['engine_d', 'engine_e', 'engine_f']},
        'fighter':  {'cockpits': ['cockpit_c1', 'cockpit_c4', 'cockpit_c9'], 'rooms': [[]], 'side': ['wing_i', 'wing_delta', 'wing_blade', 'wing_k'], 'aft': ['engine_g', 'engine_h', 'engine_c']},
        'explorer': {'cockpits': ['cockpit_e', 'cockpit_c4'], 'rooms': [['hab_core_1x1']], 'side': ['wing_g', 'wing_j', 'booster_x'], 'aft': ['engine_i', 'engine_j', 'engine_e']},
        'exotic':   {'cockpits': ['cockpit_c9', 'cockpit_e'], 'rooms': [[]], 'side': ['wing_i', 'wing_o_1', 'wing_m'], 'aft': ['engine_j', 'engine_a']},
    },
}

PIRATES = {
    # the reference's space-pirate timers: 300-500 s (a low chance, 30%, of the slower 400-600 s); interest within 8,000;
    # the levels of cargo worth that draw more of them (in our coins); first the warning (the hold scanned: its early-spawn
    # time, 15 s, time to get away), then the red warp and 3 s in; the easy pirate's numbers; its battle at most 20 s before
    # it reconsiders, its interest 30 s; how often each fires at you and how many land (a raider's hull, shield and gun are
    # the reference's own: data/space/ai_ships.json; what a hit does, data/space/ship_damage.json)
    'timer': [300, 500], 'lowTimer': [400, 600], 'lowChance': 0.30,
    'chance': {'calm': 0.0, 'uneasy': 0.25, 'unsafe': 0.5, 'lawless': 0.85}, 'homeChance': 0.0,
    'interest': [4, 20, 100], 'count': [1, 2, 3, 3],
    'warn': 15.0, 'arrive': 3.0, 'spawnFrom': [1500, 2600], 'follow': 120, 'battle': 20, 'interestTime': 30,
    'shotEvery': 1.6, 'hitOdds': 0.6, 'takeShare': 0.1,
    'scan': "Your hold is being scanned: pirates. Set a course now and they won't catch you.",
    'hail': 'Pirates! Fight them off from outside, or set a course to get away.',
    'loot': 'pirate_loot',
}

def yields(items):
    has = lambda k: k in items
    main = 'drift_silver' if has('drift_silver') else 'crushed_silver'
    second = 'drift_gold' if has('drift_gold') else 'gold_nugget'
    fuel, unit = ('void_ice', 7) if has('void_ice') else ('crude_lump', 10)   # (void ice: three refine into two cells)
    rare = 'drift_platinum' if has('drift_platinum') else 'nebulite_shard'
    return {
        'common': {'count': [3, 5], 'main': main, 'second': second, 'secondOdds': 0.2,
                   'fuel': fuel, 'fuelOdds': 0.5, 'fuelMul': 5, 'fuelUnit': unit, 'geodeOdds': 0.2, 'geode': 'minerals'},
        'fuel':   {'count': [3, 5], 'fuel': fuel, 'fuelOdds': 1.0, 'fuelMul': 10, 'fuelUnit': unit},
        'rare':   {'count': [5, 10], 'main': rare, 'geodeOdds': 0.2, 'geode': 'exotics', 'locatorOdds': 0.005},
    }

def check(d):
    items = json.loads((d / 'items.json').read_text())
    ASTEROIDS['yields'] = yields(items)
    bad = []
    def walk(x):
        if isinstance(x, dict):
            if x.get('give') == 'item' and x.get('item') not in items: bad.append(x.get('item'))
            for v in x.values(): walk(v)
        elif isinstance(x, list):
            for v in x: walk(v)
    walk(TABLES)
    for y in ASTEROIDS['yields'].values():
        for k in ('main', 'second', 'fuel'):
            if k in y and y[k] not in items: bad.append(y[k])
    if bad: raise SystemExit('space_places: no such items: %s' % sorted(set(bad)))
    blocks = json.loads((d / 'blocks.json').read_text())['blocks']
    tiles = set()
    for b in blocks:
        tx = b.get('tex')
        if isinstance(tx, str): tiles.add(tx)
        elif isinstance(tx, dict): tiles.update(v for v in tx.values() if isinstance(v, str))
    pics = [p for L in ASTEROIDS['looks'].values() for p in L['body'] + L['vein']]
    missing = sorted(set(p for p in pics if p not in tiles))
    if missing: raise SystemExit('space_places: no such tiles: %s' % missing)

def main(d):
    d = pathlib.Path(d)
    check(d)
    out = {'_doc': "Space places (tools/port/space_places_kit.py; gen/asteroids.h, gen/derelict_realm.h, sim/space_places.h, "
                   "sim/space_traffic.h): asteroid fields and what their rocks give, the derelict freighters' layouts, rooms, "
                   "hazards and stores (their tables merged with data/space/salvage.json's), the ships about a system and the "
                   "pirates; the open-space reference's numbers on our scale (a block a metre, a system unit 50,000 blocks).",
           'asteroids': ASTEROIDS, 'derelict': DERELICT, 'tables': TABLES, 'traffic': TRAFFIC, 'pirates': PIRATES, 'money': money.MONEY}
    (d / 'space' / 'space_places.json').write_text(json.dumps(out, indent=1) + '\n')
    print('space_places: %d rock kinds, %d derelict layouts, %d tables, %d ship classes' %
          (len(ASTEROIDS['kinds']), len(DERELICT['layouts']), len(TABLES), len(TRAFFIC['classes'])))

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
