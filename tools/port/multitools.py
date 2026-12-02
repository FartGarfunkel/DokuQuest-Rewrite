#!/usr/bin/env python3
"""tools/port/multitools.py — the multitool and the rolled tech upgrades (core/tech_modules.h, sim/multitool.h). Writes:
  data/space/tech_modules.json   the upgrade families (multitool, suit, ship) and their classes C/B/A/S: which stats each
                                 rolls, each stat's range and how often its top (or bottom) comes up, how many stats a
                                 module rolls; the multitool's classes (bonus ranges, module slots) and marks (Mk1-5: the
                                 beam's tier, speed, reach, heat, cool and charge); the class odds by how rich a system is
  data/parts/multitool.json      the multitool's part tree (its frame, barrel, stock, screen, clip, side kit, grip), picked
                                 from its seed; the finer frames and barrels only on the better classes
  data/items.json                the multitool, its battery, the three kinds of upgrade module, the upgrade bench's item
  data/blocks.json               the upgrade bench (a low-poly bench: assets/prop_lowpoly.cpp "tool_bench")
  data/recipes.json              the battery and the bench at a crafting table or the ship's fabricator; a multitool and a
                                 battery at the fabricator
  data/space/station.json        the tools stall sells batteries and a rolled multitool, the tech stall rolled modules
Idempotent; run it alone on data/ (then ninja copies data/ next to the game):  python3 tools/port/multitools.py [data]

Where the numbers come from: the open-space reference's upgrade tables (its laser, scanner, bolt, jetpack, life support,
hazard, shield, pulse and launch upgrades: four classes each, every stat a range and a weighting toward one end, a module
rolling a few of its stats), turned into this game's units: a time made shorter becomes a speed made higher, a protection
in seconds becomes degrees of warmth kept, a shield's share becomes armour points. A module is stored as "<template>#<seed>"
("beam_b#04821"): the template says what it can roll, the seed rolls it, so the same id always makes the same module."""
import json, pathlib, sys

CLASSES = ['C', 'B', 'A', 'S']

# stat key -> (shown name, how it adds: mul (x) or add (+), which way is better, unit)
STATS = {
    # the multitool
    'mine':      ('Mining speed', 'mul', 'high', '%'),
    'heat':      ('Heat capacity', 'mul', 'high', '%'),
    'drain':     ('Charge use', 'mul', 'low', '%'),
    'cool':      ('Cool-down', 'mul', 'low', '%'),
    'scan':      ('Scan radius', 'mul', 'high', '%'),
    'dmg':       ('Bolt damage', 'mul', 'high', '%'),
    'rate':      ('Fire rate', 'mul', 'high', '%'),
    'clip':      ('Bolts before it heats', 'add', 'high', ''),
    'shape':     ('Terrain radius', 'mul', 'high', '%'),
    'charge':    ('Charge capacity', 'mul', 'high', '%'),
    # the suit (and its pack)
    'tank':      ('Jetpack tank', 'mul', 'high', '%'),
    'burn':      ('Jetpack burn', 'mul', 'low', '%'),
    'refill':    ('Jetpack refill', 'mul', 'high', '%'),
    'launch':    ('Jetpack launch', 'mul', 'high', '%'),
    'energy':    ('Energy', 'add', 'high', '%'),
    'energyRegen': ('Energy recovery', 'add', 'high', '%'),
    'air':       ('Air tank', 'mul', 'high', '%'),
    'airUse':    ('Air drawn', 'mul', 'low', '%'),
    'warmHi':    ('Heat kept off', 'add', 'high', 'C'),
    'warmLo':    ('Cold kept off', 'add', 'low', 'C'),
    'rad':       ('Radiation shield', 'add', 'high', ''),
    'def':       ('Suit armour', 'add', 'high', ''),
    # the ship
    'cruise':    ('Cruise speed', 'mul', 'high', '%'),
    'tripFuel':  ('Fuel a trip takes', 'mul', 'low', '%'),
    'cells':     ('Fuel tank', 'add', 'high', ' cells'),
    'launchCost': ('Take-off cost', 'mul', 'low', '%'),
    'launchRegen': ('Launch recharge', 'mul', 'high', '%'),
    'shipGun':   ('Cannon damage', 'add', 'high', '%'),
    'gunRate':   ('Cannon fire rate', 'mul', 'high', '%'),
    'gunHeat':   ('Cannon heat time', 'mul', 'high', '%'),
    'shipShield': ('Shield strength', 'add', 'high', '%'),
    'shipScan':  ('Scanner reach', 'mul', 'high', '%'),
}

def R(lo, hi, curve='even', always=False, integer=False):
    r = {'min': lo, 'max': hi, 'curve': curve}
    if always: r['always'] = True
    if integer: r['int'] = True
    return r

# family: (what it fits: tool, suit or ship; its name; what it does; per class C, B, A, S: (n stats [lo, hi], how often
# more come up, {stat: range}))
FAMILIES = {
    # ---- the multitool ----
    'beam': ('tool', 'Beam Upgrade', 'The mining beam: it cuts faster, runs longer before it overheats, uses less charge and cools quicker.', [
        ([1, 2], 'max_rare', {'mine': R(1.05, 1.11, 'max_uncommon'), 'heat': R(1.05, 1.15, 'max_rare'), 'drain': R(0.91, 0.99, 'min_rare'), 'cool': R(0.9, 0.95, 'min_super_rare')}),
        ([2, 3], 'max_rare', {'mine': R(1.05, 1.18, 'max_uncommon'), 'heat': R(1.15, 1.2, 'max_uncommon'), 'drain': R(0.87, 0.91, 'min_rare'), 'cool': R(0.85, 0.9, 'min_rare')}),
        ([3, 4], 'max_rare', {'mine': R(1.11, 1.25, 'max_uncommon'), 'heat': R(1.2, 1.4, 'max_uncommon'), 'drain': R(0.83, 0.87, 'min_rare'), 'cool': R(0.85, 0.9, 'min_uncommon')}),
        ([4, 4], 'even', {'mine': R(1.18, 1.25, 'max_uncommon'), 'heat': R(1.4, 1.5, 'max_uncommon'), 'drain': R(0.83, 0.83), 'cool': R(0.8, 0.85, 'min_uncommon')}),
    ]),
    'lens': ('tool', 'Scanner Upgrade', "The scanner's pulse reaches further.", [
        ([1, 1], 'even', {'scan': R(1.05, 1.1, 'max_uncommon', True)}),
        ([1, 1], 'even', {'scan': R(1.1, 1.2, 'max_uncommon', True)}),
        ([1, 1], 'even', {'scan': R(1.2, 1.3, 'max_uncommon', True)}),
        ([1, 1], 'even', {'scan': R(1.3, 1.4, 'max_uncommon', True)}),
    ]),
    'bolt': ('tool', 'Bolt Upgrade', 'The bolt caster: harder bolts, faster, more of them before it heats, a quicker cool-down.', [
        ([1, 2], 'max_rare', {'dmg': R(1.03, 1.06, 'max_uncommon', True), 'rate': R(1.01, 1.1, 'max_rare'), 'clip': R(2, 2, integer=True), 'cool': R(0.9, 0.95, 'min_uncommon')}),
        ([2, 3], 'max_rare', {'dmg': R(1.05, 1.1, 'max_uncommon', True), 'rate': R(1.05, 1.1, 'max_uncommon'), 'clip': R(4, 4, integer=True), 'cool': R(0.85, 0.9, 'min_uncommon')}),
        ([3, 4], 'max_rare', {'dmg': R(1.1, 1.15, 'max_uncommon', True), 'rate': R(1.1, 1.15, 'max_super_rare'), 'clip': R(6, 6, integer=True), 'cool': R(0.8, 0.9, 'min_super_rare')}),
        ([4, 4], 'even', {'dmg': R(1.15, 1.2, 'max_uncommon', True), 'rate': R(1.1, 1.15, 'max_uncommon'), 'clip': R(8, 8, integer=True), 'cool': R(0.8, 0.9, 'min_uncommon')}),
    ]),
    'shaper': ('tool', 'Terrain Upgrade', 'The terrain tool cuts a bigger ball of the land for less charge.', [
        ([1, 1], 'even', {'shape': R(1.05, 1.1, 'max_uncommon', True), 'drain': R(0.91, 0.99, 'min_rare')}),
        ([1, 2], 'max_rare', {'shape': R(1.1, 1.2, 'max_uncommon', True), 'drain': R(0.87, 0.91, 'min_rare')}),
        ([2, 2], 'even', {'shape': R(1.2, 1.3, 'max_uncommon', True), 'drain': R(0.83, 0.87, 'min_rare')}),
        ([2, 2], 'even', {'shape': R(1.3, 1.4, 'max_uncommon', True), 'drain': R(0.83, 0.83)}),
    ]),
    'cell': ('tool', 'Power Cell Upgrade', 'A bigger store of charge, and a little less of it used.', [
        ([1, 1], 'even', {'charge': R(1.02, 1.05, 'max_uncommon', True), 'drain': R(0.95, 0.99, 'min_rare')}),
        ([1, 2], 'max_super_rare', {'charge': R(1.05, 1.2, 'max_uncommon', True), 'drain': R(0.91, 0.95, 'min_rare')}),
        ([2, 2], 'even', {'charge': R(1.2, 1.5, 'max_uncommon', True), 'drain': R(0.87, 0.91, 'min_rare')}),
        ([2, 2], 'even', {'charge': R(1.5, 2.0, 'max_uncommon', True), 'drain': R(0.83, 0.87, 'min_rare')}),
    ]),
    # ---- the suit ----
    'jet': ('suit', 'Jetpack Upgrade', "The jetpack: a bigger tank, a gentler burn, a quicker refill, a harder launch, and your energy back sooner.", [
        ([2, 3], 'max_rare', {'tank': R(1.0, 1.5, 'max_rare', True), 'burn': R(0.9, 0.95, 'min_uncommon'), 'refill': R(1.01, 1.05, 'max_rare'), 'energyRegen': R(0.01, 0.1, 'max_rare')}),
        ([2, 4], 'max_rare', {'tank': R(1.0, 1.65, 'max_uncommon', True), 'burn': R(0.85, 0.9, 'min_uncommon'), 'refill': R(1.05, 1.15, 'max_rare'), 'launch': R(1.01, 1.05, 'max_rare'), 'energyRegen': R(0.1, 0.2, 'max_rare')}),
        ([3, 4], 'max_uncommon', {'tank': R(1.5, 2.2, 'max_uncommon', True), 'burn': R(0.8, 0.85, 'min_super_rare'), 'refill': R(1.1, 1.3, 'max_uncommon'), 'launch': R(1.01, 1.1, 'max_uncommon'), 'energyRegen': R(0.2, 0.3, 'max_uncommon')}),
        ([4, 4], 'even', {'tank': R(2.0, 2.35, 'max_uncommon', True), 'burn': R(0.75, 0.85, 'min_uncommon'), 'refill': R(1.15, 1.35, 'max_uncommon'), 'launch': R(1.05, 1.15, 'max_uncommon', True), 'energyRegen': R(0.3, 0.5, 'max_uncommon')}),
    ]),
    'life': ('suit', 'Life Support Upgrade', "The helmet's air tank holds more.", [
        ([1, 1], 'even', {'air': R(1.02, 1.05, 'max_uncommon', True)}),
        ([1, 1], 'even', {'air': R(1.05, 1.2, 'max_uncommon', True)}),
        ([1, 1], 'even', {'air': R(1.2, 1.5, 'max_uncommon', True)}),
        ([1, 1], 'even', {'air': R(1.5, 2.0, 'max_uncommon', True)}),
    ]),
    'breather': ('suit', 'Rebreather Upgrade', 'The tank is drawn on more slowly.', [
        ([1, 1], 'even', {'airUse': R(0.95, 0.98, 'min_uncommon', True)}),
        ([1, 1], 'even', {'airUse': R(0.9, 0.95, 'min_uncommon', True)}),
        ([1, 1], 'even', {'airUse': R(0.85, 0.9, 'min_rare', True)}),
        ([1, 1], 'even', {'airUse': R(0.8, 0.85, 'min_uncommon', True)}),
    ]),
    'thermal': ('suit', 'Heat Shield Upgrade', 'Keeps off more of a hot world\'s heat (degrees more the suit bears).', [
        ([1, 1], 'even', {'warmHi': R(6, 10, 'max_rare', True)}),
        ([1, 1], 'even', {'warmHi': R(10, 15, 'max_super_rare', True)}),
        ([1, 1], 'even', {'warmHi': R(12, 16, 'max_rare', True)}),
        ([1, 1], 'even', {'warmHi': R(14, 18, 'max_uncommon', True)}),
    ]),
    'insulation': ('suit', 'Insulation Upgrade', 'Keeps off more of a cold world\'s cold (degrees lower the suit bears).', [
        ([1, 1], 'even', {'warmLo': R(-10, -6, 'min_rare', True)}),
        ([1, 1], 'even', {'warmLo': R(-15, -10, 'min_super_rare', True)}),
        ([1, 1], 'even', {'warmLo': R(-16, -12, 'min_rare', True)}),
        ([1, 1], 'even', {'warmLo': R(-18, -14, 'min_uncommon', True)}),
    ]),
    'hazard': ('suit', 'Radiation Shield Upgrade', 'More of the radiation turned aside.', [
        None,
        ([1, 1], 'even', {'rad': R(1, 1, always=True, integer=True)}),
        ([1, 1], 'even', {'rad': R(1, 2, 'max_rare', True, True)}),
        ([1, 1], 'even', {'rad': R(2, 2, always=True, integer=True)}),
    ]),
    'shield': ('suit', 'Shield Upgrade', 'The suit turns aside more of a blow.', [
        ([1, 1], 'even', {'def': R(1.0, 1.5, 'max_uncommon', True)}),
        ([1, 1], 'even', {'def': R(1.5, 2.0, 'max_uncommon', True)}),
        ([1, 1], 'even', {'def': R(2.0, 3.0, 'max_super_rare', True)}),
        ([1, 1], 'even', {'def': R(3.0, 3.5, 'max_uncommon', True)}),
    ]),
    'stride': ('suit', 'Stamina Upgrade', 'More energy for running, rolling and dashing, and it comes back sooner.', [
        ([1, 1], 'even', {'energy': R(0.03, 0.06, 'max_uncommon'), 'energyRegen': R(0.03, 0.06, 'max_uncommon')}),
        ([1, 2], 'max_rare', {'energy': R(0.05, 0.1, 'max_uncommon'), 'energyRegen': R(0.05, 0.15, 'max_rare')}),
        ([2, 2], 'even', {'energy': R(0.1, 0.2, 'max_uncommon'), 'energyRegen': R(0.15, 0.25, 'max_uncommon')}),
        ([2, 2], 'even', {'energy': R(0.2, 0.25, 'max_uncommon'), 'energyRegen': R(0.25, 0.35, 'max_uncommon')}),
    ]),
    # ---- the ship ----
    'pulse': ('ship', 'Cruise Upgrade', 'The ship cruises between worlds sooner and burns less fuel on the way.', [
        ([1, 2], 'max_rare', {'cruise': R(1.01, 1.1, 'max_uncommon', True), 'tripFuel': R(0.9, 0.95, 'min_uncommon')}),
        ([2, 2], 'even', {'cruise': R(1.1, 1.15, 'max_uncommon', True), 'tripFuel': R(0.85, 0.9, 'min_uncommon')}),
        ([2, 2], 'even', {'cruise': R(1.1, 1.2, 'max_uncommon', True), 'tripFuel': R(0.8, 0.85, 'min_uncommon')}),
        ([2, 2], 'even', {'cruise': R(1.1, 1.25, 'max_uncommon', True), 'tripFuel': R(0.8, 0.8)}),
    ]),
    # the launch thrusters (sim/ship_fly.h): a take-off costs less of their charge, which fills again sooner (the reference's
    # launch upgrade: its take-off cost always, its second stat's ranges for the recharge)
    'launch': ('ship', 'Launch Upgrade', 'A take-off costs the launch thrusters less of their charge, and it fills again sooner.', [
        ([1, 1], 'even', {'launchCost': R(0.9, 0.95, 'min_uncommon', True), 'launchRegen': R(1.01, 1.01, 'max_uncommon')}),
        ([1, 2], 'max_super_rare', {'launchCost': R(0.85, 0.9, 'min_uncommon', True), 'launchRegen': R(1.02, 1.05, 'max_uncommon')}),
        ([1, 2], 'max_uncommon', {'launchCost': R(0.8, 0.85, 'min_uncommon', True), 'launchRegen': R(1.05, 1.08, 'max_uncommon')}),
        ([2, 2], 'even', {'launchCost': R(0.8, 0.8, always=True), 'launchRegen': R(1.08, 1.1, 'max_uncommon')}),
    ]),
    # the ship's cannon (sim/ship_combat.h): the reference's cannon upgrade (damage a percentage more, the rate and the heat time)
    'cannon': ('ship', 'Cannon Upgrade', "The ship's cannon: each bolt hits harder, it fires faster and runs longer before it overheats.", [
        ([1, 2], 'max_rare', {'shipGun': R(0.08, 0.16, 'max_uncommon'), 'gunRate': R(1.001, 1.011, 'max_uncommon'), 'gunHeat': R(1.001, 1.01, 'max_uncommon')}),
        ([1, 2], 'max_uncommon', {'shipGun': R(0.12, 0.2, 'max_uncommon'), 'gunRate': R(1.006, 1.016, 'max_uncommon'), 'gunHeat': R(1.01, 1.02, 'max_uncommon')}),
        ([2, 3], 'max_uncommon', {'shipGun': R(0.16, 0.24, 'max_uncommon'), 'gunRate': R(1.016, 1.021, 'max_uncommon'), 'gunHeat': R(1.02, 1.03, 'max_uncommon')}),
        ([3, 3], 'even', {'shipGun': R(0.2, 0.28, 'max_uncommon'), 'gunRate': R(1.021, 1.021), 'gunHeat': R(1.03, 1.03, 'max_uncommon')}),
    ]),
    # the ship's shields (sim/ship_combat.h): the reference's shield upgrade (strength a percentage more)
    'deflector': ('ship', 'Shield Upgrade', "The ship's shields hold more before the hull takes the hits.", [
        ([1, 1], 'even', {'shipShield': R(0.05, 0.1, 'max_super_rare', True)}),
        ([1, 1], 'even', {'shipShield': R(0.05, 0.1, 'max_uncommon', True)}),
        ([1, 1], 'even', {'shipShield': R(0.1, 0.2, 'max_uncommon', True)}),
        ([1, 1], 'even', {'shipShield': R(0.2, 0.2, always=True)}),
    ]),
    # the ship's scanner: raiders picked out and locked on from further away (the reference's scanner upgrade's reach)
    'radar': ('ship', 'Ship Scanner Upgrade', "The ship's scanner reaches further: raiders are picked out and locked on from further away.", [
        ([1, 1], 'even', {'shipScan': R(1.05, 1.1, 'max_uncommon', True)}),
        ([1, 1], 'even', {'shipScan': R(1.1, 1.2, 'max_uncommon', True)}),
        ([1, 1], 'even', {'shipScan': R(1.2, 1.3, 'max_uncommon', True)}),
        ([1, 1], 'even', {'shipScan': R(1.3, 1.4, 'max_uncommon', True)}),
    ]),
    'hold': ('ship', 'Fuel Bay Upgrade', 'The ship\'s tank holds more cells.', [
        ([1, 1], 'even', {'cells': R(1, 1, always=True, integer=True)}),
        ([1, 1], 'even', {'cells': R(1, 2, 'max_rare', True, True)}),
        ([1, 1], 'even', {'cells': R(2, 3, 'max_rare', True, True)}),
        ([1, 1], 'even', {'cells': R(3, 4, 'max_uncommon', True, True)}),
    ]),
}

# the multitool: each class's bonus ranges (rolled from the seed once: damage, mining and scanning) and module slots
MT_CLASSES = {
    'C': {'bonus': [0.0, 0.05], 'slots': 2},
    'B': {'bonus': [0.05, 0.15], 'slots': 3},
    'A': {'bonus': [0.15, 0.3], 'slots': 4},
    'S': {'bonus': [0.3, 0.45], 'slots': 5},
}
# the marks: the beam's dig tier and speed (iron's, then a diamond's, then mithril's), its reach, seconds of beam before it
# overheats, seconds it takes to cool, its store of charge, the charge a second of beam uses, the bolt's damage, how many
# bolts before it heats, the scanner's reach and the terrain tool's radius
MT_MARKS = [
    {'mk': 1, 'tier': 3, 'speed': 6, 'reach': 6, 'heatTime': 6, 'coolTime': 3.0, 'charge': 100, 'drain': 2.5, 'boltDmg': 4, 'boltRate': 3, 'clip': 10, 'scan': 24, 'shape': 1.6},
    {'mk': 2, 'tier': 3, 'speed': 7, 'reach': 7, 'heatTime': 7, 'coolTime': 2.8, 'charge': 120, 'drain': 2.5, 'boltDmg': 5, 'boltRate': 3, 'clip': 12, 'scan': 28, 'shape': 1.8},
    {'mk': 3, 'tier': 4, 'speed': 8, 'reach': 8, 'heatTime': 8, 'coolTime': 2.5, 'charge': 140, 'drain': 2.5, 'boltDmg': 6, 'boltRate': 3.5, 'clip': 14, 'scan': 32, 'shape': 2.0},
    {'mk': 4, 'tier': 4, 'speed': 10, 'reach': 9, 'heatTime': 9, 'coolTime': 2.2, 'charge': 170, 'drain': 2.5, 'boltDmg': 7, 'boltRate': 3.5, 'clip': 16, 'scan': 36, 'shape': 2.2},
    {'mk': 5, 'tier': 5, 'speed': 11, 'reach': 10, 'heatTime': 10, 'coolTime': 2.0, 'charge': 200, 'drain': 2.5, 'boltDmg': 8, 'boltRate': 4, 'clip': 18, 'scan': 40, 'shape': 2.4},
]
# the modes, in the order the mode button steps through them
MT_MODES = [
    {'key': 'laser', 'name': 'Mining Beam', 'does': 'Hold attack: a beam that cuts what you aim at. It heats as it works and uses charge; let it overheat and it locks till it cools.'},
    {'key': 'scan', 'name': 'Scanner', 'does': 'Use: a pulse that finds the richest ores and fuels round you and reads the creatures near.'},
    {'key': 'terrain', 'name': 'Terrain Tool', 'does': "Use on the land: a ball of the world's own rock, soil and sand cut away into your bags (never what was built)."},
    {'key': 'bolt', 'name': 'Bolt Caster', 'does': 'Attack: bolts of light at what you aim at. Each heats it a little; too many too fast and it locks till it cools.'},
    {'key': 'weld', 'name': 'Welder', 'does': "Use on a block's face: a hull plate welded into the gap there from a piece of ship's scrap or an iron ingot."},
]
# a system's wealth (0 poor, 1 average, 2 rich) and the chance of each class (C, B, A, S) in its shops and finds
WEALTH_ODDS = [[60, 30, 10, 0], [40, 35, 20, 5], [20, 35, 30, 15]]
BATTERY_CHARGE = 100   # what a battery puts into the multitool
TOOL_SLOTS_SHIP = 4    # ship upgrades fitted at a bench aboard


# the multitool's part tree: our own pieces, laid out the way a seeded hand tool's are (a frame, a barrel with its own
# fittings, a stock, a screen, a clip, side kit), the finer pieces only on the better classes ("when": {"cls": [...]})
def V(id_, weight=1.0, when=None, slots=None, rare=False, params=None):
    v = {'id': id_, 'mesh': id_, 'weight': weight}
    if rare: v['rare'] = True
    if when: v['when'] = {'cls': when}
    if slots: v['slots'] = slots
    if params: v['params'] = params
    return v

TREE = {
    'kit': 'multitool', 'rig': 'handtool', 'version': 1,
    'ranges': {'scale': [0.96, 1.04], 'barrel': [0.92, 1.12], 'wear': [0.0, 1.0], 'accent': {'min': 0, 'max': 3, 'int': True}},
    'slots': [
        {'slot': 'frame', 'variants': [
            V('frame_standard', 1.0),
            V('frame_heavy', 0.6),
            V('frame_sleek', 0.35, ['B', 'A', 'S']),
            V('frame_royal', 0.25, ['A', 'S'], rare=True),
        ]},
        {'slot': 'barrel', 'variants': [
            V('barrel_emitter', 1.0, slots=[{'slot': 'fins', 'variants': [V('fins_none'), V('fins_side')]}]),
            V('barrel_rail', 0.8, slots=[{'slot': 'flaps', 'variants': [V('flaps_none'), V('flaps_two'), V('flaps_three', 0.5)]},
                                         {'slot': 'wheel', 'variants': [V('wheel_none'), V('wheel_coil'), V('wheel_ring', 0.6)]}]),
            V('barrel_block', 1.0, slots=[{'slot': 'cap', 'variants': [V('cap_flat'), V('cap_vent'), V('cap_prong', 0.6)]}]),
            V('barrel_tube', 0.7, ['B', 'A', 'S'], slots=[{'slot': 'coils', 'variants': [V('coils_two'), V('coils_three'), V('coils_wrap', 0.5)]}]),
            V('barrel_prongs', 0.5, ['A', 'S'], slots=[{'slot': 'core', 'variants': [V('core_ball'), V('core_spike', 0.6)]}]),
        ]},
        {'slot': 'stock', 'variants': [
            V('stock_stub', 1.0), V('stock_frame', 0.6), V('stock_block', 0.8), V('stock_angled', 0.6),
            V('stock_rail', 0.7), V('stock_hook', 0.4, ['B', 'A', 'S']),
        ]},
        {'slot': 'screen', 'variants': [V('screen_flat'), V('screen_angled'), V('screen_tall', 0.7)]},
        {'slot': 'clip', 'variants': [V('clip_under'), V('clip_long', 0.5), V('clip_cell', 0.8)]},
        {'slot': 'side', 'variants': [V('side_none', 1.2), V('side_canister'), V('side_coil'), V('side_vent'), V('side_aerial', 0.6), V('side_fin', 0.6)]},
        {'slot': 'grip', 'variants': [V('grip_plain'), V('grip_wrapped'), V('grip_guard', 0.6)]},
        {'slot': 'top', 'variants': [V('top_none', 1.2), V('top_scope', 0.8), V('top_sight', 0.8), V('top_fin', 0.5, ['A', 'S'])]},
    ],
    'paint': {
        # each class's colours from the DokuQuest Base pack's own pictures: the body, its trim, the lit parts
        'C': {'body': 'iron_block', 'trim': 'lapis_block', 'glow': [110, 200, 255]},
        'B': {'body': 'iron_block', 'trim': 'emerald_block', 'glow': [120, 240, 150]},
        'A': {'body': 'iron_block', 'trim': 'amethyst_block', 'glow': [210, 150, 255]},
        'S': {'body': 'iron_block', 'trim': 'gold_block', 'glow': [255, 200, 90]},
    },
}


# ---- the multitool's surfaces, painted in the DokuQuest Base pack's hand ----------------------------------------------
# Each material is a 32x32 swatch from the ramp of the pack's own picture of it (netherite and iron for the bodies, copper,
# the pack's leather for grips, lapis, emerald, amethyst and gold for each class's trim): the pack's top-left light, its
# speckle, its diagonal glints, plating seams with rivets, scratches and chips of wear. Each has an edge swatch too: the
# worn, lit bevel the pack gives its blocks' top and left rims (the shaded rims are the swatch darkened). The model maps
# them at the pack's own density (32 texels to a block: assets/item_lowpoly_multitool.cpp).
PACK = 'resourcepacks/DokuQuest Base/assets/minecraft/textures/'
SWATCHES = [   # key, the pack picture, what it is
    ('mt_dark', 'block/netherite_block', 'plate'), ('mt_light', 'item/iron_ingot', 'plate'),
    ('mt_copper', 'block/copper_block', 'coil'), ('mt_grip', 'item/leather', 'wrap'), ('mt_vent', 'block/netherite_block', 'vent'),
    ('mt_trim_c', 'block/lapis_block', 'trim'), ('mt_trim_b', 'block/emerald_block', 'trim'),
    ('mt_trim_a', 'block/amethyst_block', 'trim'), ('mt_trim_s', 'block/gold_block', 'trim'),
]
EDGES = ['mt_dark', 'mt_light', 'mt_copper', 'mt_trim_c', 'mt_trim_b', 'mt_trim_a', 'mt_trim_s']

def pack_ramp(d, rel, n=7):
    from PIL import Image
    im = Image.open(d / PACK / (rel + '.png')).convert('RGBA')
    cols = {}
    for c in (im.get_flattened_data() if hasattr(im, 'get_flattened_data') else im.getdata()):
        if c[3] > 200: cols[c[:3]] = cols.get(c[:3], 0) + 1
    lum = lambda c: c[0] * 0.299 + c[1] * 0.587 + c[2] * 0.114
    cs = sorted((c for c in cols if cols[c] >= 2), key=lum) or sorted(cols, key=lum)
    if len(cs) <= n: return cs
    return [cs[round(i * (len(cs) - 1) / (n - 1))] for i in range(n)]

def hsh(x, y, s):
    h = (x * 374761393 + y * 668265263 + s * 2147483647) & 0xFFFFFFFF
    h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((h ^ (h >> 16)) & 0xFFFF) / 65535.0

def paint_swatch(d, key, rel, kind):
    from PIL import Image
    R = pack_ramp(d, rel); n = len(R)
    W = 32; im = Image.new('RGBA', (W, W)); px = im.load()
    seed = sum(map(ord, key))
    def at(i): return R[max(0, min(n - 1, i))]
    if kind == 'plate':
        # two courses of plates (a seam across the middle, one down each, staggered), the seams a shade down with a lit lip
        # beside them, a rivet each side of a seam's ends; the pack's light from the top left and its fine speckle
        for y in range(W):
            for x in range(W):
                g = 0.62 - 0.26 * ((x + y) / 62.0)
                h = hsh(x, y, seed)
                i = int(round(g * (n - 1))) + (-1 if h < 0.1 else 1 if h > 0.95 else 0)   # (the pack's fine speckle: a shade now and then)
                px[x, y] = at(i) + (255,)
        for x in range(W): px[x, 15] = at(1) + (255,); px[x, 16] = at(n - 2) + (255,)
        for cx, (y0, y1) in ((20, (0, 14)), (9, (17, 31))):
            for y in range(y0, y1 + 1): px[cx, y] = at(1) + (255,); px[cx + 1, y] = at(n - 3) + (255,)
            for ry in (y0 + 2, y1 - 2):
                px[cx - 2, ry] = at(n - 1) + (255,); px[cx - 1, ry + 1] = at(2) + (255,)
        for k in range(4):   # a few scratches of wear, a shade lighter
            x, y = int(hsh(k, 3, seed) * 27) + 2, int(hsh(k, 7, seed) * 27) + 2
            for t in range(3): px[min(31, x + t), min(31, y + t // 2)] = at(n - 2) + (255,)
        for gx, gy in ((4, 3), (24, 20)):   # the pack's glints: a short diagonal streak
            for t in range(3): px[gx + t, gy + 2 - t] = at(n - 1) + (255,)
    elif kind == 'coil':
        for y in range(W):
            for x in range(W):
                band = y % 4
                i = n - 2 if band == 0 else n - 3 if band == 1 else 2 if band == 2 else 0
                if hsh(x, y, seed) > 0.9: i += 1
                px[x, y] = at(i - (1 if x > 24 else 0)) + (255,)
    elif kind == 'wrap':
        for y in range(W):
            for x in range(W):
                band = y % 6
                i = n - 2 if band == 0 else 0 if band == 5 else n // 2 + (1 if band == 1 else 0) - (1 if band == 4 else 0)
                if hsh(x, y, seed) > 0.86: i -= 1
                px[x, y] = at(i) + (255,)
            if y % 6 == 2:
                for x in range((y // 6) % 3, W, 3): px[x, y] = at(1) + (255,)   # (the stitching)
    elif kind == 'vent':
        for y in range(W):
            for x in range(W):
                band = y % 5
                i = 0 if band in (2, 3) else n - 3 if band == 0 else 2
                px[x, y] = at(i) + (255,)
    else:   # trim: the stone's own face, lit top-left, a bevel across its middle, two glints
        for y in range(W):
            for x in range(W):
                g = 0.68 - 0.32 * ((x + y) / 62.0) + (hsh(x, y, seed) - 0.5) * 0.08
                i = int(round(g * (n - 1)))
                if y == 15: i = 1
                elif y == 16: i = n - 2
                px[x, y] = at(i) + (255,)
        for gx, gy in ((4, 3), (20, 20)):
            for t in range(3): px[gx + t, gy + 2 - t] = at(n - 1) + (255,)
    out = d / 'textures/item' / (key + '.png'); out.parent.mkdir(parents=True, exist_ok=True); im.save(out)

def paint_edge(d, key, rel):
    """the lit, worn bevel: the material's light end, nicked and scratched"""
    from PIL import Image
    R = pack_ramp(d, rel); n = len(R)
    im = Image.new('RGBA', (32, 32)); px = im.load(); seed = sum(map(ord, key)) + 7
    for y in range(32):
        for x in range(32):
            h = hsh(x, y, seed)
            i = n - 2 if h > 0.88 else n - 3
            if hsh(x // 4, y // 2, seed + 1) > 0.95: i = n - 4   # (a nick)
            px[x, y] = R[max(0, i)] + (255,)
    out = d / 'textures/item' / (key + '_edge.png'); im.save(out)

def paint_surfaces(d):
    import json
    keys = []
    for key, rel, kind in SWATCHES: paint_swatch(d, key, rel, kind); keys.append(key)
    for key in EDGES:
        rel = next(r for k, r, _ in SWATCHES if k == key); paint_edge(d, key, rel); keys.append(key + '_edge')
    tj = json.loads((d / 'tiles.json').read_text()); pm = json.loads((d / 'packmap.json').read_text())
    names, files = tj['names'], tj['files']
    tj['res'] += [32] * max(0, tj['count'] - len(tj['res']))
    entry = {e[0]: i for i, e in enumerate(pm)}
    for key in keys:
        rel = 'textures/item/%s.png' % key
        if key not in names: names[key] = tj['count']; files.append(rel); tj['res'].append(32); tj['count'] += 1
        e = [key, [key], [key]]
        if key in entry: pm[entry[key]] = e
        else: entry[key] = len(pm); pm.append(e)
    (d / 'tiles.json').write_text(json.dumps(tj, separators=(',', ':'), ensure_ascii=False))
    (d / 'packmap.json').write_text(json.dumps(pm, separators=(',', ':'), ensure_ascii=False))


def main(d):
    d = pathlib.Path(d)
    # ---- the templates
    tmpls = {}
    for fam, (target, name, does, per) in FAMILIES.items():
        for ci, spec in enumerate(per):
            if spec is None: continue
            n, ncurve, stats = spec
            tmpls['%s_%s' % (fam, CLASSES[ci].lower())] = {'family': fam, 'target': target, 'class': CLASSES[ci], 'name': name,
                                                            'n': {'min': n[0], 'max': n[1], 'curve': ncurve, 'int': True}, 'stats': stats}
    out = {'_doc': 'core/tech_modules.h: the rolled upgrades for the multitool, the suit and the ship (tools/port/multitools.py)',
           'stats': {k: {'name': v[0], 'op': v[1], 'better': v[2], 'unit': v[3]} for k, v in STATS.items()},
           'families': {k: {'target': v[0], 'name': v[1], 'does': v[2]} for k, v in FAMILIES.items()},
           'templates': tmpls,
           'multitool': {'classes': MT_CLASSES, 'marks': MT_MARKS, 'modes': MT_MODES, 'battery': BATTERY_CHARGE},
           'wealthOdds': WEALTH_ODDS, 'shipSlots': TOOL_SLOTS_SHIP}
    (d / 'space' / 'tech_modules.json').write_text(json.dumps(out, indent=1) + '\n')
    (d / 'parts' / 'multitool.json').write_text(json.dumps({
        '_doc': "The multitool as a part tree (assets/item_lowpoly_multitool.cpp builds it; tools/port/multitools.py writes it): "
                "picked from the tool's seed, the finer frames and barrels only on the better classes (tag cls).",
        'trees': {'multitool': TREE}}, indent=1) + '\n')

    # ---- the items
    items = json.loads((d / 'items.json').read_text())
    items['multitool'] = {'key': 'multitool', 'name': 'Multitool', 'maxStack': 1, 'icon': 'multitool', 'rarity': 'rare',
                          'spaceModel': 'multitool', 'multitool': True,
                          'tool': {'type': 'beam', 'tier': 3, 'speed': 6, 'damage': 4, 'durability': 0},
                          'desc': 'A hand tool of many parts: a mining beam, a scanner, a terrain tool, a bolt caster and a welder '
                                  '(the mode button steps through them). It runs on charge from a battery and heats as it works. '
                                  'Fit upgrades to it at an upgrade bench.'}
    items['multitool_battery'] = {'key': 'multitool_battery', 'name': 'Multitool Battery', 'maxStack': 16, 'icon': 'multitool_battery',
                                  'spaceModel': 'battery', 'mtBattery': BATTERY_CHARGE,
                                  'desc': "Charge for a multitool. When its charge runs out one from your bag goes in by itself; "
                                          "used from your hand it tops the multitool in your other hand (or your bag's first) up."}
    for kind, name, what in (('tool_upgrade', 'Multitool Upgrade', 'the multitool'), ('suit_upgrade', 'Suit Upgrade', 'the suit'),
                             ('ship_upgrade', 'Ship Upgrade', 'the ship')):
        items[kind] = {'key': kind, 'name': name, 'maxStack': 1, 'icon': kind, 'spaceModel': 'techmod', 'techModule': kind.split('_')[0],
                       'desc': 'A rolled tech upgrade for %s (its class and what it rolled are on it). Fit it at an upgrade bench.' % what}
    items['tool_bench'] = {'key': 'tool_bench', 'name': 'Upgrade Bench', 'maxStack': 16, 'icon': 'block:tool_bench', 'block': 'tool_bench',
                           'desc': 'Lay a multitool or your suit on it, then fit upgrades to it by hand. Aboard your ship it fits ship upgrades too.'}
    (d / 'items.json').write_text(json.dumps(items, separators=(',', ':'), ensure_ascii=False))

    # ---- the bench
    sp = d / 'shapes.json'; sj = json.loads(sp.read_text())
    sj['shapes']['tool_bench_box'] = [{'b': [0, 0, 0, 16, 14, 16], 'side': 'iron_block', 'end': 'iron_block'}]
    sp.write_text(json.dumps(sj, indent=1))
    bj = json.loads((d / 'blocks.json').read_text())
    keys = {x['key']: x for x in bj['blocks'] if isinstance(x, dict)}
    b = {'render': 6, 'solid': True, 'opaque': False, 'replaceable': False, 'hardness': 3, 'tool': 'pickaxe', 'tier': 0,
         'drop': 'tool_bench', 'light': 3, 'lightAtt': 0, 'sound': 'metal', 'key': 'tool_bench', 'name': 'Upgrade Bench',
         'tex': 'iron_block', 'shape': 'tool_bench_box', 'facingModel': True, 'toolBench': True, 'lowpoly': 'tool_bench',
         'lightColor': [0.56, 0.84, 1.0]}
    if b['key'] in keys: b['id'] = keys[b['key']]['id']; bj['blocks'][b['id']] = b
    else:
        b['id'] = len(bj['blocks']); bj['blocks'].append(b)
        while len(bj['faces']) < b['id']: bj['faces'].append([0] * 6)
        bj['faces'].append([0] * 6)
    tj = json.loads((d / 'tiles.json').read_text())
    bj['faces'][b['id']] = [tj['names']['iron_block']] * 6
    (d / 'blocks.json').write_text(json.dumps(bj, separators=(',', ':'), ensure_ascii=False))

    # ---- recipes: the battery and the bench anywhere at a crafting table; at the ship's fabricator a multitool too
    rj = json.loads((d / 'recipes.json').read_text()); rs = rj['recipes']
    was = {(r['out'], bool(r.get('fabricator'))): r['idx'] for r in rs if isinstance(r, dict) and r.get('multitools') and 'idx' in r}
    rs[:] = [r for r in rs if not (isinstance(r, dict) and r.get('multitools'))]
    idx = max([r.get('idx', 0) for r in rs if isinstance(r, dict)] + list(was.values())) + 1
    RECIPES = [
        ('multitool_battery', 2, ['C', 'R', 'I'], {'C': 'copper_ingot', 'R': 'redstone', 'I': 'iron_ingot'}, False, 0),
        ('multitool_battery', 3, ['C', 'R', 'I'], {'C': 'copper_ingot', 'R': 'redstone', 'I': 'iron_ingot'}, True, 1),
        ('tool_bench', 1, ['ICI', 'IRI', 'I I'], {'I': 'iron_ingot', 'C': 'copper_ingot', 'R': 'redstone'}, False, 0),
        ('tool_bench', 1, ['ICI', 'IRI', 'I I'], {'I': 'iron_ingot', 'C': 'copper_ingot', 'R': 'redstone'}, True, 1),
        ('multitool', 1, ['IGI', 'CBC', ' I '], {'I': 'iron_ingot', 'G': 'glass_pane', 'C': 'copper_ingot', 'B': 'circuit_board'}, True, 2),
    ]
    for out_, n, shape, key, fab, lvl in RECIPES:
        k = (out_, fab)
        r = {'out': out_, 'n': n, 'h': len(shape), 'w': max(len(s) for s in shape), 'idx': was.get(k, idx), 'multitools': True,
             'group': 'tools', 'shape': shape, 'key': key}
        if k not in was: idx += 1
        if fab: r.update({'fabricator': True, 'shipLevel': lvl})
        rs.append(r)
    (d / 'recipes.json').write_text(json.dumps(rj, separators=(',', ':'), ensure_ascii=False))

    # ---- the station: batteries and a rolled multitool at the tools stall, rolled modules at the tech stall
    st = json.loads((d / 'space/station.json').read_text())
    mine = {'multitool', 'multitool_battery', 'tool_upgrade', 'suit_upgrade', 'ship_upgrade', 'tool_bench'}
    for stall in ('tools', 'tech', 'terminal'):
        st[stall]['sells'] = [s for s in st[stall]['sells'] if s.get('item', '') not in mine]
    st['tools']['sells'] += [{'item': 'multitool_battery', 'n': 2, 'price': 6},
                             {'item': 'multitool', 'n': 1, 'price': 90, 'roll': 'multitool'},
                             {'item': 'tool_bench', 'n': 1, 'price': 18}]
    st['tech']['sells'] += [{'item': 'tool_upgrade', 'n': 1, 'price': 40, 'roll': 'tool'},
                            {'item': 'suit_upgrade', 'n': 1, 'price': 45, 'roll': 'suit'},
                            {'item': 'ship_upgrade', 'n': 1, 'price': 60, 'roll': 'ship'}]
    (d / 'space/station.json').write_text(json.dumps(st, indent=1, ensure_ascii=False))
    paint_surfaces(d)
    print('multitools: %d templates, %d families, %d surfaces painted' % (len(tmpls), len(FAMILIES), len(SWATCHES) + len(EDGES)))


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
