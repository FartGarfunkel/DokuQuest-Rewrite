#!/usr/bin/env python3
"""The wreck salvage tables (sim/ship_salvage.h) and the ship hold's sizes (sim/ship_hold.h): data/space/salvage.json.

The numbers are the open-space reference's own (its reward tables, its inventory table): each table's chances, how many,
and whether one pick is made from it ("one": weighted by the chances) or every line is rolled on its own ("all"). What each
line gives is mapped onto our things: ship parts by module kind (weighted by how many of the reference's parts of that kind
the list holds), our goods, our gold coins, rolled tech modules, and the hold's slots (an inventory slot token gives the ship's hold one more
slot). Lines with nothing of ours to give yet keep their weight and give nothing ("none"), so the odds stay the reference's.

Wrecks: a lander's or a probe's wreckage is a little wreck; a crashed hull is a ship's wreck (the corvette wreck's table,
no cockpits on the ground), its class rolled by its system's wealth, the class's own table for its slot token. A crashed
container (small or medium) is ready for the places that will hold one.

Run alone on data/: python3 tools/port/ship_salvage.py data
"""
import json, pathlib, sys
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import money   # (one scale for the reference's money: tools/port/money.py)

COIN_UNITS = money.UNITS_PER_COIN   # the reference's units to one of our gold coins (its small container's 25k-75k: 10-30 coins)

# the corvette wreck's functional parts by kind (its list of 36: cockpits 2, habs 5, wings 6, thrusters 7, generators 3,
# turrets 3, decor 1, landing gear 2, airlocks 2, shields 4, the tractor beam 1), as our module kinds
# (its wings our wings, side boosters and fin thrusters; its thrusters our rear engines and thruster stacks; its airlocks
# ours and the belly lift; its tractor beam ours)
FUNCTIONAL = {'cockpit': 2, 'hab': 5, 'wing': 2, 'booster': 2, 'fin_thruster': 2, 'drive': 4, 'thrusters': 3, 'generator': 3, 'turret': 3,
              'decoration': 1, 'legs': 2, 'airlock': 1, 'lift': 1, 'shield': 4, 'tractor': 1}
# its cosmetic parts (78: wings 9, structural styles 37, decor 13, connectors 19): our wings, our hull styles, our decor
# and our connectors (and now and then a light or a strapped-on cargo pod, our own)
COSMETIC = {'wing': 9, 'structure': 37, 'decoration': 13, 'connector': 19, 'light': 3, 'cargo_pod': 3}

def coins(lo, hi): return {'give': 'item', 'item': 'gold_coin', 'min': money.coins_of_units(lo), 'max': money.coins_of_units(hi)}
def nanites(lo, hi): return {'give': 'item', 'item': 'gold_coin', 'min': money.coins_of_nanites(lo), 'max': money.coins_of_nanites(hi)}
def item(k, lo=1, hi=None): return {'give': 'item', 'item': k, 'min': lo, 'max': hi or lo}
def goods(cat, n): return {'give': 'goods', 'cat': cat, 'min': n, 'max': n}   # a made good of the market's (data/space/market.json)
def parts(kinds, lo, hi, cockpits=True): return {'give': 'parts', 'kinds': kinds, 'min': lo, 'max': hi, 'cockpits': cockpits}
def slot(lo=1, hi=None): return {'give': 'holdSlot', 'min': lo, 'max': hi or lo}
NONE = {'give': 'none'}

def line(chance, what, ref): d = dict(what); d['chance'] = chance; d['ref'] = ref; return d
def tech(cls): return {'give': 'tech', 'target': 'ship', 'class': cls, 'min': 1, 'max': 1}
def techs(cls, mid):   # the class table's six tech lines: the main gun 80, four other weapons `mid` each, the shield 80
    return [line(80, tech(cls), 'a tech module (its main gun\'s)')] + [line(mid, tech(cls), 'a tech module (a weapon\'s)') for _ in range(4)] + \
           [line(80, tech(cls), 'a tech module (its shield\'s)')]

TABLES = {
    # a corvette's wreck (every line rolled on its own): a salvage product 10%, one or two working parts 40%, one or two
    # cosmetic parts always
    'corvette_wreck': {'mode': 'all', 'lines': [
        line(10, item('ship_scrap', 4, 6), 'a salvage product'),
        line(40, parts(FUNCTIONAL, 1, 2), 'one or two of its working parts'),
        line(100, parts(COSMETIC, 1, 2), 'one or two of its cosmetic parts')]},
    # a little wreck on the ground (one pick): a tech piece to break down, scrap goods, scrap tech, a locator half as often
    'little_wreck': {'mode': 'one', 'lines': [
        line(100, item('logic_core'), 'a piece of tech to break down'),
        line(100, item('ship_scrap', 2, 2), 'scrap goods'),
        line(100, item('circuit_board'), 'scrap tech'),
        line(50, NONE, 'a locator to the next site (none of ours yet)')]},
    # a crashed freighter's small container (one pick)
    'crash_container_s': {'mode': 'one', 'lines': [
        line(100, nanites(20, 20), 'twenty of the tech currency (nanites)'),
        line(8, NONE, 'a frigate token (none of ours)'),
        line(8, NONE, 'a weapon slot token (the multitools\')'),
        line(15, item('fuel_cell', 2), 'antimatter'),
        line(15, item('copper_coil', 2), 'an antimatter housing'),
        line(15, item('fuel_cell', 3), 'a warp cell'),
        line(35, item('fuel_cell'), 'launch fuel'),
        line(25, coins(25000, 75000), 'units')]},
    # its medium one (one pick)
    'crash_container_m': {'mode': 'one', 'lines': [
        line(10, NONE, 'a frigate token (none of ours)'),
        line(8, NONE, 'a weapon slot token (the multitools\')'),
        line(5, slot(), 'a storage slot token: the hold gains a slot'),
        line(8, goods('exotics', 1), 'contraband'),
        line(10, item('fuel_cell', 6), 'a warp cell, the bigger'),
        line(25, item('circuit_board', 1, 3), 'salvaged data'),
        line(20, goods('any', 5), 'five of the local trade goods'),
        line(15, goods('commodities', 1), 'farm goods'), line(9, goods('commodities', 1), 'farm goods'),
        line(5, goods('commodities', 1), 'farm goods'), line(5, goods('commodities', 1), 'farm goods'),
        line(1, goods('commodities', 1), 'farm goods'),
        line(5, coins(150000, 250000), 'units'),
        line(1, goods('exotics', 1), 'a compound'), line(1, goods('exotics', 1), 'a compound'),
        line(1, goods('exotics', 1), 'a compound'), line(3, goods('alloys', 1), 'a compound'),
        line(7, parts(FUNCTIONAL, 1, 1), 'a corvette part'),
        line(15, parts(COSMETIC, 1, 1), 'a corvette part, cosmetic')]},
    # a crashed ship scrapped, by its class (every line on its own): its storage slot token, and the six tech modules it
    # may carry (the reference's five weapons and its shield, 80 / 30-50 x4 / 80) as rolled ship tech modules of our own
    # (core/tech_modules.h), each of the ship's class
    'ship_class_c': {'mode': 'all', 'lines': [line(20, slot(1, 1), 'a storage slot token')] + techs('C', 30)},
    'ship_class_b': {'mode': 'all', 'lines': [line(35, slot(1, 1), 'a storage slot token')] + techs('B', 40)},
    'ship_class_a': {'mode': 'all', 'lines': [line(65, slot(1, 2), 'one or two storage slot tokens')] + techs('A', 45)},
    'ship_class_s': {'mode': 'all', 'lines': [line(100, slot(1, 3), 'one to three storage slot tokens')] + techs('S', 50)},
}

# the class a found ship rolls, by its system's wealth (the reference's C/B/A/S per hundred); ours: the home system is
# poor, the near ring average, the middle and far rings wealthy
CLASS_ODDS = {'poor': [60, 30, 10, 0], 'average': [49, 35, 15, 1], 'wealthy': [30, 40, 28, 2]}
WEALTH = {'home': 'poor', 'ring1': 'average', 'ring2': 'wealthy', 'ring3': 'wealthy'}

# the wreck blocks (tools/port/planet_life.py "salvage": its kind here)
WRECKS = {'little_wreck': {'tables': ['little_wreck']},
          'ship_wreck': {'tables': ['corvette_wreck'], 'cockpits': False, 'classed': True}}

# the ship's hold (the reference's corvette: 40-48 general slots, raised to 60/80/100/120 by class C/B/A/S; a 160-slot
# store over its ten cargo racks; the side-on reference's broken locker holds 6): ours 40 on the scout, one more for each
# cargo point above the scout's, a storage slot token one more, up to the class's cap (class C, 60: no classes of ours
# yet); 16 for each cargo rack fitted, up to 10 (160); 6 in the broken scout's locker till its cargo repair
HOLD = {'base': 40, 'least': 20, 'classCap': {'C': 60, 'B': 80, 'A': 100, 'S': 120}, 'shipClass': 'C',
        'perRack': 16, 'rackModule': 'cargo_rack', 'racksMost': 10, 'broken': 6}

def main(d):
    d = pathlib.Path(d)
    out = {'_doc': "Wreck salvage and the ship's hold (tools/port/ship_salvage.py; sim/ship_salvage.h, sim/ship_hold.h): the "
                   "open-space reference's own numbers mapped onto our things. A table's mode: one (a single pick weighted by "
                   "the chances) or all (each line on its own).",
           'tables': TABLES, 'wrecks': WRECKS, 'classOdds': CLASS_ODDS, 'wealth': WEALTH, 'hold': HOLD, 'money': money.MONEY}
    (d / 'space' / 'salvage.json').write_text(json.dumps(out, indent=1) + '\n')
    print('ship_salvage: %d tables, %d wreck kinds' % (len(TABLES), len(WRECKS)))

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
