#!/usr/bin/env python3
"""tools/port/ai_ships.py — the ships that go about a system, the open-space reference's way (sim/space_traffic.h,
sim/ai_ship.h), read from its own files: their combat definitions (a raider: its hull and a strong shield, its gun; a
trader's and the police's), the shield table (how much, how long before it comes back and how fast), the engines (speeds,
force, turning), the avoidance every ship flies with (its rays: how many, how far ahead by its speed, the push off them
and where it starts and ends), the trade routes (how many, their speed, where they start, how they slow to a station),
docking (the wait on a pad, the landing), warping in and out, the police and witnesses, and the pirates' rules (their
extra damage, their arrival). Lengths and speeds are in our blocks (the reference's metres x 7/6, as the hulls are built).

  python3 tools/port/ai_ships.py <reference assets folder | $DQ_REF_ASSETS> [data]"""
import json, pathlib, sys
sys.path.insert(0, str(pathlib.Path(__file__).parent))
import ref_tables as R

M2B = 7.0 / 6.0   # (a hull's 6 m cell is 7 of our blocks)


def main(argv):
    A, i = R.assets_dir(argv)
    data = pathlib.Path(argv[i] if len(argv) > i else 'data')
    att = R.text(A / 'metadata/simulation/space/aispaceshipattackdatatable.MXML')
    aig = R.text(A / 'gcaispaceshipglobals.global.MXML')
    ssg = R.text(A / 'gcspaceshipglobals.global.MXML')
    dmg = R.text(A / 'metadata/reality/tables/damagetable.MXML')

    combat = {}
    for k, rid in (('pirate', 'PIRATE'), ('pirateEasy', 'PIRATE_EASY'), ('trader', 'TRADER'), ('police', 'POLICE')):
        row = R.struct(att, rid)
        combat[k] = {'ref': rid, 'health': R.scalar(row, 'Health'), 'levelledExtra': R.scalar(row, 'LevelledExtraHealth'),
                     'shield': R.scalar(row, 'Shield'), 'gun': R.scalar(row, 'Gun'), 'engine': R.scalar(row, 'Engine'),
                     'reward': R.scalar(row, 'Reward')}
    shields = {}
    for sid in ('WEAK', 'STANDARD', 'STRONG', 'FAST', 'FAST_STRONG'):
        row = R.struct(R.struct(att, 'ShieldTable'), sid)
        shields[sid] = {'health': R.scalar(row, 'Health'), 'recharge': R.scalar(row, 'RechargeTime'), 'delay': R.scalar(row, 'RechargeDelayTime'),
                        'blocksHull': R.scalar(row, 'BlockHullDamageWhileActive')}
    guns = {}
    for gid in ('AISHIPGUN', 'POLICEGUN', 'SHIPLASER'):
        guns[gid] = {'damage': R.scalar(R.struct(dmg, gid), 'Damage')}
    engines = {}
    for eid in ('SPACE_EASY', 'SPACE_HARD'):
        row = R.struct(att, eid)
        engines[eid] = {'minSpeed': R.scalar(row, 'MinSpeed') * M2B, 'maxSpeed': R.scalar(row, 'MaxSpeed') * M2B, 'boostSpeed': R.scalar(row, 'BoostSpeed') * M2B,
                        'force': R.scalar(row, 'Force') * M2B, 'turnMin': R.scalar(row, 'TurnMin'), 'turnMax': R.scalar(row, 'TurnMax'),
                        'directionBrake': R.scalar(row, 'DirectionBrake'), 'roll': R.scalar(row, 'Roll')}
    av = R.struct(ssg, 'Avoidance')
    avoidance = {'rays': R.scalar(av, 'NumRays'), 'rayMin': R.scalar(av, 'RayMinRange') * M2B, 'raySpeedTime': R.scalar(av, 'RaySpeedTime'),
                 'force': R.scalar(av, 'Force') * M2B, 'startRadius': R.scalar(av, 'StartRadiusMultiplier'), 'endRadius': R.scalar(av, 'EndRadiusMultiplier'),
                 'power': R.scalar(ssg, 'AvoidancePower'), 'distancePower': R.scalar(ssg, 'AvoidanceDistancePower'),
                 'shipDistance': R.scalar(ssg, 'CollisionDistanceSpaceships') * M2B}
    g = lambda k: R.scalar(aig, k)
    out = {
        '_doc': 'The ships going about a system (sim/space_traffic.h, sim/ai_ship.h), written by tools/port/ai_ships.py from the '
                'reference\'s own tables. Lengths and speeds in our blocks (its metres x 7/6).',
        'combat': combat, 'shields': shields, 'guns': guns, 'engines': engines, 'avoidance': avoidance,
        'pirates': {'extraDamage': g('PirateExtraDamage'), 'arrive': g('PirateArriveTime'), 'startSpeed': g('PirateStartSpeed') * M2B,
                    'attackRange': g('PiratePlayerAttackRange') * M2B, 'spacing': g('PirateSpawnSpacing') * M2B,
                    'battleMax': g('PirateBattleMaxTime'), 'interest': g('PirateInterestTime'), 'tradersFight': g('TradersAttackPirates')},
        'traders': {'max': g('MaxNumActiveTraders'), 'routes': g('TradeRouteMaxNum'), 'routeSpeed': g('TradeRouteSpeed') * M2B,
                    'spawnDistance': g('TradeRouteSpawnDistance') * M2B, 'followOffset': g('TradeRouteFollowOffset') * M2B,
                    'stationRadius': g('TradeRouteStationRadius') * M2B, 'slowRange': g('TradeRouteSlowRange') * M2B, 'slowSpeed': g('TradeRouteSlowSpeed') * M2B,
                    'dockWait': [g('DockWaitMinTime'), g('DockWaitMaxTime')], 'landing': g('DockingLandingTime'), 'request': g('SpaceStationTraderRequestTime'),
                    'ignoreHits': g('TraderIgnoreHits'), 'aggroDamage': g('MinAggroDamage'), 'wantedTime': g('TraderWantedTime')},
        'warp': {'inDistance': g('WarpInDistance') * M2B, 'inTime': g('WarpInTime'), 'fadeIn': g('WarpFadeInTime'), 'postSpeed': g('WarpInPostSpeed') * M2B,
                 'outDistance': g('WarpOutDistance') * M2B, 'speed': g('WarpSpeed') * M2B, 'escapeBefore': g('ShipEscapeTimeBeforeWarpOut')},
        'police': {'max': g('MaxNumActivePolice'), 'arrive': g('PoliceArriveTime'), 'perTarget': g('PoliceNumPerTarget'), 'escape': g('PoliceEscapeTime'),
                   'abortRange': g('PoliceAbortRange') * M2B, 'witnessSight': g('WitnessSightRange') * M2B, 'witnessHearing': g('WitnessHearingRange') * M2B},
    }
    (data / 'space' / 'ai_ships.json').write_text(json.dumps(out, indent=1))
    p = combat['pirate']; s = shields[p['shield']]
    print('ai_ships.json: raider %d hull under a %s shield of %d (back in %.0f s after %.0f s), gun %s; avoidance %d rays'
          % (p['health'], p['shield'], s['health'], s['recharge'], s['delay'], p['gun'], avoidance['rays']))


if __name__ == '__main__':
    main(sys.argv)
