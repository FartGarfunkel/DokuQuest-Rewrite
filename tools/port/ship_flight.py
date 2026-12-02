#!/usr/bin/env python3
"""The ship's free flight: take-off, flying in the air, leaving for space, the pulse drive, coming in and landing
(sim/ship_flight.h). Writes data/space/ship_flight.json and nothing else. Idempotent: run it alone on data/.

Numbers from the open-space reference's flight tables (study notes: docs/research/OPEN_SPACE_NOTES.md 2.4 and our scale in
2.7, SPACE_IDEAS_2.md d.4-d.5), in blocks and seconds:
  * over a planet the reference's ship flies 125 a second (boost 155) and a hover-capable hull may stop; ours is held to
    what chunk streaming keeps up with: 30 low over the land (boost 45), 45 (60) above band y 200
  * in space it cruises at 180 (boost 1,200): ours the same
  * the pulse drive charges 2 s, reaches its speed in 0.1 s, drops out short of a body and cools 2 s; ours runs on fuel
    cells (one per 20 s), quick near a body and quicker in the open (its speed grows with the clear space ahead, up to
    250,000 between the worlds)
  * take-off is a hover to 90 m in about 2 s; ours to 24 blocks. It costs 50 of the launch thrusters' 200 charge, which
    fills again by itself over 1,440 s, or at once from launch fuel (400): ours from a fuel cell used on the drive core
  * landing wants speed under 80 (of 125) and an angle under 45 degrees, hovers 3 up and settles; ours under 20 b/s, a
    slope under 25 degrees under the legs
  * one system unit (the home world's orbit) is the stations' scale, 1/6.5e-7 = 1,538,462 blocks: the home world's radius
    (0.02) is 30,769 blocks, the ship's orbit 4,900 blocks up, a station 400 blocks across at its true size everywhere
"""
import json
import sys
from pathlib import Path

FLIGHT = {
    '_about': 'sim/ship_flight.h: the ship flown from its helm. Speeds in blocks a second, pushes in blocks a second each '
              'second, turns in radians a second, angles in degrees (tools/port/ship_flight.py)',
    'blocksPerUnit': 1538461.5384615385,
    'air': {
        'thrust': 16.0, 'top': 30.0, 'topHigh': 45.0, 'highFrom': 200,
        'boostThrust': 34.0, 'boostTop': 45.0, 'boostTopHigh': 60.0,
        'coast': 4.0, 'brake': 15.0, 'reverseTop': 6.0,
        'lift': 10.0, 'liftAccel': 16.0,
        'yawRate': 1.0, 'pitchRate': 1.0, 'rollRate': 2.0, 'rollAuto': 0.5,
        'bankTurn': 0.9, 'bankMax': 50.0, 'pitchMin': -50.0, 'pitchMax': 45.0,
        'aimMax': 0.6, 'clearance': 3.0, 'ceilingY': 252,
    },
    'space': {
        'thrust': 40.0, 'top': 180.0, 'boostThrust': 500.0, 'boostTop': 1200.0,
        'brake': 120.0, 'coast': 40.0,
        'yawRate': 0.8, 'pitchRate': 0.8, 'rollRate': 2.0, 'aimMax': 0.6,
    },
    'pulse': {
        'charge': 2.0, 'spool': 0.1, 'speedMin': 2000.0, 'speedMax': 250000.0, 'speedPerBlock': 0.5,
        'stopRadii': 0.15, 'stopMin': 1500.0, 'exitSpeed': 180.0, 'cooldown': 2.0, 'cellSeconds': 20.0,
        'alignDeg': 10.0, 'alignRate': 0.6,
    },
    'takeoff': {'height': 24.0, 'time': 2.0},
    # the launch thrusters' own charge (the reference's: 200, a take-off 50 of it, refilling by itself in 1,440 s; its launch
    # fuel fills 400): ours is filled the same way, a fuel cell used on the drive core standing for the launch fuel
    'launch': {'charge': 200.0, 'cost': 50.0, 'regenSeconds': 1440.0, 'cellCharge': 400.0},
    'landing': {
        'reach': 40.0, 'maxSpeed': 20.0, 'maxAngle': 45.0, 'maxSlope': 25.0, 'hover': 3.0, 'time': 2.2,
        'press': 0.5, 'lowFrac': 0.3, 'obstacle': 2.0, 'sink': 1.5,
    },
    # the ship's own fight (sim/ship_combat.h): the reference's photon cannon (7.5 a second, 320 a hit, 3,200 fast, 1,500
    # out; held 7.5 s it overheats), its shield (200, back after 3 s clear), its pirate (5,200 health under a 5,600 shield
    # back over 5 s after 6 s; a gun of 15 a bolt at 3,000; flying 90, boosting to 1,200, turning 1.6), the lock-on's 10
    # degrees for a pad (the reference's auto-aim) and a mouse's 3; a bounty of gold coins a raider
    'combat': {
        'gunDamage': 320.0, 'gunRate': 7.5, 'gunHeatTime': 7.5, 'gunCoolTime': 1.5, 'gunRange': 1500.0, 'gunSpeed': 3200.0,
        'gunPerModule': 0.25, 'assistPad': 10.0, 'assistMouse': 3.0, 'lockCone': 30.0, 'lockRange': 2600.0,
        'shieldBase': 200.0, 'shieldPerModule': 0.5, 'shieldRegen': 20.0, 'shieldDelay': 3.0,
        'hullBase': 400.0, 'faultEvery': 0.25, 'hullRegen': 2.0, 'hullRegenAfter': 30.0,
        'aiHealth': 5200.0, 'aiShield': 5600.0, 'aiShieldTime': 5.0, 'aiShieldDelay': 6.0,
        'aiGunDamage': 15.0, 'aiGunSpeed': 3000.0, 'aiGunRate': 6.0, 'aiBurst': 1.2, 'aiBurstGap': 2.0, 'aiRange': 900.0, 'aiAim': 15.0,
        'aiCruise': 90.0, 'aiBoost': 1200.0, 'aiTurn': 1.6, 'aiFlee': 0.25, 'aiFleeTime': 6.0, 'aiRadius': 12.0, 'aiSpawn': 2000.0,
        'bountyCoins': 4,
    },
    'edge': {'exitY': 250, 'exitAlt': 0.12, 'entryAlt': 0.08, 'entryY': 236, 'park': 1.16, 'poleDeg': 85.0},
}


def main(d):
    (d / 'space' / 'ship_flight.json').write_text(json.dumps(FLIGHT, indent=1) + '\n')
    print('ship_flight.json: air, space, the pulse drive, take-off, landing and the edge')


if __name__ == '__main__':
    main(Path(sys.argv[1] if len(sys.argv) > 1 else 'data'))
