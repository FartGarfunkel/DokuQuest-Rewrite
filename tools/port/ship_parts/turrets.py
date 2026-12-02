"""tools/port/ship_parts/turrets.py — the turret family's modules (src/assets/ship_parts/turrets.cpp builds them).
Loaded by tools/port/ship_modules.py. "at": its place on the roof or under the belly (src/assets/ship_parts/mounts.h);
park and aim in degrees from the bow (landed it's parked, in flight readied: the head's traverse and the barrels'
elevation are moving parts). stats: firepower."""
MODULES = {
    'turret_twin': {   # a chamfered head, twin barrels with muzzle brakes
        'kind': 'turret', 'name': 'Twin Turret',
        'params': {'at': [-2.5, 3.5], 'park': 180, 'aim': 0, 'elev': 12, 'len': 1.2, 'glow': 'azure'},
        'variants': [{'id': 'v0'}, {'id': 'v1', 'len': 1.0, 'glow': 'amber', 'elev': 18}, {'id': 'v2', 'len': 1.35, 'park': 150, 'aim': -20}],
        'stats': {'firepower': 2},
    },
    'turret_cannon': {   # a wedge-fronted head, one long shrouded barrel
        'kind': 'turret', 'name': 'Cannon Turret',
        'params': {'at': [-2.5, 3.5], 'park': 180, 'aim': 0, 'elev': 10, 'len': 1.5, 'glow': 'azure'},
        'variants': [{'id': 'v0'}, {'id': 'v1', 'len': 1.3, 'glow': 'red'}, {'id': 'v2', 'len': 1.7, 'elev': 6}],
        'stats': {'firepower': 3},
    },
    'turret_rotary': {   # a round head between drum magazines, six barrels in clamp rings
        'kind': 'turret', 'name': 'Rotary Turret',
        'params': {'at': [-2.5, 3.5], 'park': 180, 'aim': 0, 'elev': 14, 'len': 1.0, 'glow': 'amber'},
        'variants': [{'id': 'v0'}, {'id': 'v1', 'len': 0.85, 'glow': 'azure'}, {'id': 'v2', 'len': 1.15, 'park': 200, 'aim': 15}],
        'stats': {'firepower': 2.5},
    },
}
