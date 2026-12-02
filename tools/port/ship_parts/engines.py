"""tools/port/ship_parts/engines.py — the engine family's modules (src/assets/ship_parts/engines.cpp builds them).
Loaded by tools/port/ship_modules.py, which gives it OUTLINES. z from the module's fore cell."""
MODULES = {
    'engine_cowled': {   # the owner's example's engine section: a raked cowl over the stern, the big rust-framed vents
        'kind': 'engine', 'name': 'Cowled Engine Section', 'length': 6, 'halfWidth': 4, 'roof': 4,   # (its last cell row: the drive's nozzles)
        'snaps': {'fore': ['hab', 'cargo', 'corridor'], 'port': ['thrusters', 'wing'], 'starboard': ['thrusters', 'wing'], 'belly': ['legs'], 'top': ['scanner']},
        'params': {'outline': OUTLINES['body'], 'flankTop': 4.0, 'wall': 5.0,
                   'cowl': [-1.0, 3.9, 5.05, 7.6, 6.9, 6.3, 4.1], 'vent': [0.1, 2.45, 0.15, 3.05], 'stern': [4.5, 6.15], 'flankSeed': 11},
        'variants': [{}, {'cowl': [-1.0, 3.9, 5.2, 7.3, 6.6, 6.1, 4.1], 'flankSeed': 21},
                     {'cowl': [-1.0, 3.9, 4.95, 7.8, 7.2, 6.4, 4.1], 'vent': [0.2, 2.2, 0.4, 2.8], 'flankSeed': 31}],
        'stats': {'speed': 1.0, 'fuel': 20, 'jump': 1},
    },
}
