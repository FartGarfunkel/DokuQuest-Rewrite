#!/usr/bin/env python3
"""tools/port/ship_damage.py — the ship's damage the open-space reference's way (sim/ship_damage.h), read from its own files:
its damage table (each source's damage, the chance it breaks a part, and the ONLY parts it may break), its gameplay globals
(the chance by how full the shields were: from 0.01 at full to 0.75 empty, never over 0.5 while they hold; a core part
picked one time in ten when an upgrade could be), its difficulty presets (the normal one breaks parts at 0.33 of that),
its player globals (a repair costs half the part's build bill), its ship globals (the shields back 60 s after the last hit,
6 a second; the collision's deflection and damping; the launch thrusters' own refill) and its technology table (each core
part's build bill and the shield's charge).

There are no whole-ship faults any more: nothing stalls the drive or a trip. A hit takes the shields, then the hull, and
may break one part from its source's list; a broken part stops only itself (the pulse drive: no pulse and no charted hops
but the crawl home; the jump coil: no jumps; the shields: none; the launch thrusters: no take-off; the cannon: no fire)
till it's repaired, anywhere, for half its bill from the bag.

Our bills: the reference's products one for one (its plating, seals, gel, chips, looms as ours), its raw and refined
substances at a tenth (as every port here does: a hundred of its ferrite is ten of our iron), rounded up.

Bumps follow the owner's rule over the table: a collision may break only the launch thrusters (the table's ship impact),
never a drive or the shields, whatever it hit; a rock's damage is still its size's.

  python3 tools/port/ship_damage.py <reference assets folder | $DQ_REF_ASSETS> [data]"""
import json, math, pathlib, sys
sys.path.insert(0, str(pathlib.Path(__file__).parent))
import ref_tables as R

# the reference's items → ours: (our item, how many of ours to one of its)
ITEMS = {
    'LAND2': ('iron_ingot', 0.1),         # its refined ferrite
    'LAND1': ('iron_dust', 0.1),
    'JELLY': ('bonding_gel', 1),          # its fuel jelly: our gel
    'CARBON_SEAL': ('seal_strip', 1),
    'CASING': ('metal_plating', 1),
    'STELLAR2': ('prism_alloy', 0.1),     # its star metals' alloy
    'MICROCHIP': ('micro_chip', 1),
    'CATALYST2': ('salt_charge', 0.1),    # its refined salt
    'TECH_COMP': ('wiring_loom', 1),
}
# our parts: the reference's core tech each one is, and the stats a damage source names to break it
TECHS = {
    'launcher':   {'ref': 'LAUNCHER',   'name': 'Launch Thrusters', 'stats': ['Ship_Launcher'], 'family': 'launch'},
    'pulse':      {'ref': 'SHIPJUMP1',  'name': 'Pulse Drive',      'stats': ['Ship_PulseDrive'], 'family': 'pulse'},
    'hyperdrive': {'ref': 'HYPERDRIVE', 'name': 'Jump Coil',        'stats': ['Ship_Hyperdrive'], 'family': 'jump'},
    'shield':     {'ref': 'SHIPSHIELD', 'name': 'Deflector Shield', 'stats': ['Ship_Armour_Shield']},
    'weapons':    {'ref': 'SHIPGUN1',   'name': 'Ship Cannon',
                   'stats': ['Ship_Weapons_Guns', 'Ship_Weapons_Lasers', 'Ship_Weapons_Shotgun', 'Ship_Weapons_MiniGun', 'Ship_Weapons_Plasma', 'Ship_Weapons_Rockets']},
}
SOURCES = {   # ours → the reference's damage row
    'bump': 'IMPACTSHIP', 'bumpHard': 'IMPACTINSTANCE',
    'rockSmall': 'SMALLASTEROID', 'rockMedium': 'MEDIUMASTEROID', 'rockLarge': 'LARGEASTEROID',
    'pirateGun': 'AISHIPGUN', 'policeGun': 'POLICEGUN', 'shipLaser': 'SHIPLASER', 'policeLaser': 'POLICELASER',
}


def ours(bill):
    out = {}
    for rid, n in bill:
        if rid not in ITEMS: raise SystemExit('no item of ours for the reference\'s ' + rid)
        k, per = ITEMS[rid]
        out[k] = out.get(k, 0) + max(1, math.ceil(n * per - 1e-9))
    return out


def main(argv):
    A, i = R.assets_dir(argv)
    data = pathlib.Path(argv[i] if len(argv) > i else 'data')
    dmg = R.text(A / 'metadata/reality/tables/damagetable.MXML')
    tech = R.text(R.find(A / 'metadata/reality/tables', '*_reality_gctechnologytable.MXML'))
    gg, pg, ssg = (R.text(A / f) for f in ('gcgameplayglobals.global.MXML', 'gcplayerglobals.global.MXML', 'gcspaceshipglobals.global.MXML'))
    diff = R.text(A / 'metadata/gamestate/difficultyconfig.MXML')
    items = json.loads((data / 'items.json').read_text())

    stat_to_tech = {s: k for k, t in TECHS.items() for s in t['stats']}
    techs = {}
    for k, t in TECHS.items():
        row = R.struct(tech, t['ref'])
        req = R.struct(row, 'Requirements')
        ids, amounts = R.values(req, 'ID'), R.values(req, 'Amount')
        bill = list(zip(ids, amounts))
        half = [(rid, math.ceil(n * R.scalar(pg, 'DamageRepairFactor') - 1e-9)) for rid, n in bill]
        techs[k] = {'name': t['name'], 'core': R.scalar(row, 'Core'), 'stats': t['stats'], 'bill': ours(bill), 'repair': ours(half),
                    'refBill': {rid: n for rid, n in bill}}
        if 'family' in t: techs[k]['family'] = t['family']
        for it in list(techs[k]['bill']) + list(techs[k]['repair']):
            if it not in items: raise SystemExit('no such item of ours: ' + it)
    shield_row = R.struct(tech, 'SHIPSHIELD')
    gun_row = R.struct(tech, 'SHIPGUN1')
    gun_damage = None
    for st, b in zip(R.values(R.struct(gun_row, 'StatBonuses'), 'StatsType'), R.values(R.struct(gun_row, 'StatBonuses'), 'Bonus')):
        if st == 'Ship_Weapons_Guns_Damage': gun_damage = b

    sources = {}
    for k, rid in SOURCES.items():
        row = R.struct(dmg, rid)
        breaks = []
        for s in R.values(R.struct(row, 'DamageTechWithStat'), 'StatsType'):
            if s in stat_to_tech and stat_to_tech[s] not in breaks: breaks.append(stat_to_tech[s])
        sources[k] = {'ref': rid, 'damage': R.scalar(row, 'Damage'), 'chance': R.scalar(row, 'TechDamageChance'), 'techs': breaks}
    # the owner's rule over the table: a bump, whatever it hit, may break only what a ship's impact may (the launch thrusters)
    for k in ('rockSmall', 'rockMedium', 'rockLarge', 'bumpHard'):
        sources[k]['techs'] = list(sources['bump']['techs']); sources[k]['chance'] = sources['bump']['chance']

    mult = R.struct(diff, 'BreakTechOnDamageMultipliers')
    preset = R.scalar(R.struct(diff, 'BreakTechOnDamage'), 'BreakTechOnDamageProbability')   # (the first preset: the normal one)
    out = {
        '_doc': 'The ship\'s damage (sim/ship_damage.h), written by tools/port/ship_damage.py from the reference\'s own tables. '
                'A hit: shields, then hull; it may break one part its source lists, at chance x difficulty x the shields\' factor. '
                'A broken part stops only itself till repaired anywhere for "repair" from the bag. No whole-ship faults; nothing stalls a trip.',
        'difficulty': R.scalar(mult, preset), 'difficultyPreset': preset,
        'chance': {'shieldFull': R.scalar(gg, 'TechDamageChanceShieldLevelMin'), 'shieldEmpty': R.scalar(gg, 'TechDamageChanceShieldLevelMax'),
                   'shieldedMax': R.scalar(gg, 'TechDamageChanceShieldedMax'), 'primary': R.scalar(gg, 'TechDamageChanceToSelectPrimary')},
        'wound': {'limit': R.scalar(pg, 'WoundDamageLimitShip'), 'time': R.scalar(ssg, 'DamageMinWoundTime'), 'decay': R.scalar(pg, 'WoundDamageDecayTime')},
        'repairFactor': R.scalar(pg, 'DamageRepairFactor'),
        # the shields: the core shield's charge, its strength; back after the last hit's wait, so many a second. The hull: the
        # reference's own isn't in its files (a value to confirm in its game): the shield's, for now
        'shield': {'max': R.scalar(shield_row, 'ChargeAmount'), 'wait': R.scalar(ssg, 'ShieldRechargeMinHitTime'), 'rate': R.scalar(ssg, 'ShieldRechargeRate')},
        'hull': {'max': R.scalar(shield_row, 'ChargeAmount'), 'dockRate': 5},
        'launchRegen': R.scalar(ssg, 'LaunchThrustersRegenTimePeriod'),
        'gunDamage': gun_damage,
        'techs': techs, 'sources': sources,
        'rockSize': [6, 14],   # (our rocks' radius: under 6 a small one, under 14 a medium, else a large)
        'collision': {'deflectTime': R.scalar(ssg, 'CollisionDeflectTime'), 'damping': R.scalar(ssg, 'CollisionDeflectDamping'),
                      'normalFactor': R.scalar(ssg, 'CollisionDeflectNormalFactor'), 'rockDamp': R.scalar(ssg, 'CollisionAsteroidDamp'),
                      'speedDamage': R.scalar(ssg, 'CollisionSpeedDamageAmount'), 'shipRadius': 7, 'aiRadius': 9},
    }
    (data / 'space' / 'ship_damage.json').write_text(json.dumps(out, indent=1))
    print('ship_damage.json: %d parts, %d sources, difficulty %s (%s)' % (len(techs), len(sources), out['difficulty'], preset))
    for k, t in techs.items(): print('  %-10s bill %s  repair %s' % (k, t['bill'], t['repair']))
    for k, s in sources.items(): print('  %-11s %5.1f dmg  %.3f  %s' % (k, s['damage'], s['chance'], s['techs']))


if __name__ == '__main__':
    main(sys.argv)
