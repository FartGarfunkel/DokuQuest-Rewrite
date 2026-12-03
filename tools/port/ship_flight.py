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

M2B = 7.0 / 6.0   # blocks a metre: the ship parts are built at 7 blocks to a 6 m cell, so speeds keep "hull lengths a second"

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
    # the reference's ship engines (its corvette control set: our scout is a corvette), and how it steers: filled in by
    # engines() below (read from the reference's own globals when DQ_REFERENCE names its assets folder, else the same
    # numbers as copied here), metres turned to blocks at M2B
    'engines': {},
    'steer': {},
    # the reference's pulse drive (blocks: x M2B from metres): 2 s to charge, 30,000 m/s reached in 0.1 s (the corvette's
    # x3 [INFER: the reference's CorvettePulseBoost; confirm in the game]), dropping out 5,000 m short of a planet's face
    # (2,500 m short of anything else), never pulsing within 2,000 m of a station, out at 1,000 m/s (500 at a station) over
    # 0.5 s, 2 s to cool; a body within 10 degrees of the nose draws the course in. Ours runs on fuel cells (one per 20 s).
    'pulse': {
        'charge': 2.0, 'spool': 0.1, 'speed': round(30000 * M2B, 1), 'corvetteBoost': 3.0,
        'marginPlanet': round(5000 * M2B, 1), 'marginDefault': round(2500 * M2B, 1), 'minPlanet': round(2000 * M2B, 1),
        'noPulseStation': round(2000 * M2B, 1), 'exitSpeed': round(1000 * M2B, 1), 'exitStation': round(500 * M2B, 1),
        'cooldown': 2.0, 'cellSeconds': 20.0, 'alignDeg': 10.0, 'alignRate': 0.6,
        'speedMin': 600.0, 'speedMax': 30000.0, 'speedPerBlock': 0.5, 'stopRadii': 0.5, 'stopMin': 400.0,
    },
    # the reference's take-off: up 90 m on the hover jets in 2 s (here 105 blocks, kept under the edge of space)
    'takeoff': {'height': round(90 * M2B, 2), 'time': 2.0},
    # the launch thrusters' own charge (the reference's: 200, a take-off 50 of it, refilling by itself in 1,440 s; its launch
    # fuel fills 400): ours is filled the same way, a fuel cell used on the drive core standing for the launch fuel
    'launch': {'charge': 200.0, 'cost': 50.0, 'regenSeconds': 1440.0, 'cellCharge': 400.0},
    # the reference's landing: from 100 m up at most, under 80 m/s, angles under 45 degrees, slopes up to 22; the corvette
    # hovers 12 m over the spot and settles: its manoeuvre (1.2 s x 2) and its 4 s landing turn (blocks: x M2B)
    'landing': {
        # (maxSlope: the reference's LandSlopeMax 22; its too-many-low-points 30% under 2 m is our lowFrac / obstacle)
        'reach': round(100 * M2B, 2), 'maxSpeed': round(80 * M2B, 2), 'maxAngle': 45.0, 'maxSlope': 22.0, 'hover': round(12 * M2B, 2), 'time': 6.4,
        'press': 0.5, 'lowFrac': 0.3, 'obstacle': 2.0, 'sink': 1.5, 'helperTurn': 0.4, 'helperRoll': 1.5,   # (LandingHelperTurnTime / RollTime)
       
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
    # (exitAlt / entryAlt: blocks over the world's sea, the same height as exitY / entryY in the land, sea level 64: the
    # hand-over between space and the air has no jump; airTop: the reference's SkyAtmosphereHeight 6,000 m at 7/6)
    'edge': {'exitY': 250, 'exitAlt': 186.0, 'entryAlt': 172.0, 'entryY': 236, 'park': 1.16, 'poleDeg': 85.0, 'airTop': 7000.0},
}



# the reference's corvette control set (its space and planet engines) as its globals have them: speeds m/s, forces m/s/s
CORVETTE = {
    'SpaceEngine': {'ThrustForce': 40, 'MaxSpeed': 180, 'MinSpeed': 1, 'Falloff': 0.7, 'MinSpeedForce': 5, 'BoostThrustForce': 500,
                    'BoostMaxSpeed': 1100, 'BoostFalloff': 0.7, 'BoostingTurnDamp': 0.1, 'DirectionBrakeMin': 1, 'DirectionBrake': 1.5,
                    'ReverseBrake': 0.5, 'OverspeedBrake': 3, 'LowSpeedTurnDamper': 1, 'TurnBrakeMin': 1, 'TurnBrakeMax': 3,
                    'TurnStrength': 0.6, 'RollAmount': 1.5, 'RollForce': 1, 'RollAutoTime': 2, 'BalanceTimeMin': 0.4, 'BalanceTimeMax': 4,
                    'FollowProportionalGain': 0.1, 'FollowDerivativeGain': 0.05, 'FollowIntegralGain': 0.15, 'FollowProportionalLimit': 60,
                    'FollowDerivativeLimit': 10, 'FollowIntegralLimit': 1.2, 'FollowIntegralDecay': 0.99},
    'PlanetEngine': {'ThrustForce': 20, 'MaxSpeed': 130, 'MinSpeed': 1, 'Falloff': 0.5, 'MinSpeedForce': 31, 'BoostThrustForce': 20,
                     'BoostMaxSpeed': 185, 'BoostFalloff': 0.7, 'BoostingTurnDamp': 0.15, 'DirectionBrakeMin': 0.35, 'DirectionBrake': 0.8,
                     'ReverseBrake': 1, 'OverspeedBrake': 3, 'LowSpeedTurnDamper': 0.4, 'TurnBrakeMin': 1, 'TurnBrakeMax': 2,
                     'TurnStrength': 0.7, 'RollAmount': 1.25, 'RollForce': 1, 'RollAutoTime': 0.5, 'BalanceTimeMin': 0.65, 'BalanceTimeMax': 1.75,
                     'FollowProportionalGain': 0.1, 'FollowDerivativeGain': 0.05, 'FollowIntegralGain': 0.15, 'FollowProportionalLimit': 60,
                     'FollowDerivativeLimit': 10, 'FollowIntegralLimit': 1.2, 'FollowIntegralDecay': 0.99},
}
SPEEDS = {'ThrustForce', 'MaxSpeed', 'MinSpeed', 'MinSpeedForce', 'BoostThrustForce', 'BoostMaxSpeed'}   # (metres: turned to blocks)


def read_reference():
    """The corvette's engines from the reference's spaceship globals, if DQ_REFERENCE names its assets folder."""
    import os, re
    root = os.environ.get('DQ_REFERENCE')
    f = Path(root) / 'gcspaceshipglobals.global.MXML' if root else None
    if not f or not f.exists():
        return CORVETTE
    text = f.read_text(errors='ignore')
    at = text.find('name="ControlCorvette"')
    if at < 0:
        return CORVETTE
    out = {}
    for eng in ('SpaceEngine', 'PlanetEngine'):
        k = text.find('name="%s"' % eng, at)
        end = text.find('</Property>\n\t\t</Property>', k)
        block = text[k:end if end > 0 else k + 6000]
        vals = dict(CORVETTE[eng])
        seen = set()
        for name, val in re.findall(r'<Property name="(\w+)" value="([-\d.]+)" />', block):
            if name in vals and name not in seen:   # (the first of each: the engine's own, not the next one's)
                vals[name] = float(val); seen.add(name)
        out[eng] = vals
    return out


def engines():
    ref = read_reference()
    key = {'ThrustForce': 'thrustForce', 'MaxSpeed': 'maxSpeed', 'MinSpeed': 'minSpeed', 'Falloff': 'falloff', 'MinSpeedForce': 'minSpeedForce',
           'BoostThrustForce': 'boostThrustForce', 'BoostMaxSpeed': 'boostMaxSpeed', 'BoostFalloff': 'boostFalloff',
           'BoostingTurnDamp': 'boostingTurnDamp', 'DirectionBrakeMin': 'directionBrakeMin', 'DirectionBrake': 'directionBrake',
           'ReverseBrake': 'reverseBrake', 'OverspeedBrake': 'overspeedBrake', 'LowSpeedTurnDamper': 'lowSpeedTurnDamper',
           'TurnBrakeMin': 'turnBrakeMin', 'TurnBrakeMax': 'turnBrakeMax', 'TurnStrength': 'turnStrength', 'RollAmount': 'rollAmount',
           'RollForce': 'rollForce', 'RollAutoTime': 'rollAutoTime', 'BalanceTimeMin': 'balanceTimeMin', 'BalanceTimeMax': 'balanceTimeMax',
           'FollowProportionalGain': 'followP', 'FollowDerivativeGain': 'followD', 'FollowIntegralGain': 'followI',
           'FollowProportionalLimit': 'followPLimit', 'FollowDerivativeLimit': 'followDLimit', 'FollowIntegralLimit': 'followILimit',
           'FollowIntegralDecay': 'followIDecay'}
    conv = lambda eng: {key[k]: round(v * M2B, 4) if k in SPEEDS else v for k, v in ref[eng].items() if k in key}
    return {'_about': 'the reference corvette set; speeds and forces x %.4f blocks a metre' % M2B,
            'space': conv('SpaceEngine'), 'planet': conv('PlanetEngine')}


STEER = {
    # the mouse moves a reticle that works as a stick: 30 px dead, full at 450, an ease-out-expo curve between (the
    # reference's mouse flight); a pad's left stick the same past its 0.2 dead zone. The turn at full stick: kTurn x the
    # engine's turnStrength (pitch), x turnRudder for the yaw; kTurn is [INFER] (the reference's comes out of its rigid body:
    # measure the starter ship's pitch loop in the game). A bank into a yaw (at most 45 down, 30 up), levelling itself when
    # its roll is 5..110 degrees and its pitch -10..45 over rollAutoTime. Free look on LAlt (the right stick on a pad):
    # 80 / 50 degrees, back in 0.8 s.
    'kTurn': 2.0, 'turnRudder': 0.4, 'mouseDeadPx': 30, 'mouseMaxPx': 450, 'mouseRadPerPx': 0.0022, 'padDead': 0.2,
    'bankDown': 45, 'bankUp': 30, 'rudderToRollSpace': 0.15, 'levelRollMin': 5, 'levelRollMax': 110, 'levelPitchMin': -10, 'levelPitchMax': 45,
    'freeLookYaw': 80, 'freeLookPitch': 50, 'freeLookReturn': 0.8, 'thrustSmooth': 0.2, 'thrustDecay': 20, 'linearDamping': 0.01,
    # near the land: a soft layer 20 m deep pushing up (35 m/s/s, ease-out-sine), a hard floor at 5 m; the nose held above
    # 25 degrees down near the land, 50 at most (blocks)
    'groundSoft': round(20 * M2B, 3), 'groundSoftForce': round(35 * M2B, 3), 'groundHard': round(5 * M2B, 3),
    'pitchSoftDown': 25, 'pitchMaxDown': 50, 'pitchSoftHeight': round(10 * M2B, 3),
    'landingMaxSpeed': round(80 * M2B, 3), 'm2b': M2B,
    '_open': 'to measure in the game: kTurn (the starter ship deg/s), the corvette pulse boost, whether a released throttle in '
             'space settles to a cruise or to the floor, the pad triggers for thrust and brake',
}


def main(d):
    FLIGHT['engines'] = engines()
    FLIGHT['steer'] = STEER
    (d / 'space' / 'ship_flight.json').write_text(json.dumps(FLIGHT, indent=1) + '\n')
    print('ship_flight.json: air, space, the pulse drive, take-off, landing and the edge')


if __name__ == '__main__':
    main(Path(sys.argv[1] if len(sys.argv) > 1 else 'data'))
