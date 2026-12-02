"""tools/port/ship_parts/engines.py — the engine family's modules (src/assets/ship_parts/engines.cpp builds them).
Loaded by tools/port/ship_modules.py, which gives it OUTLINES. z from the module's fore cell."""
def PICTURES(P):   # the cowl's big light slab: a light fill laid a picture a block (registered by engines.cpp)
    return {'sk_hull_slab': P.fill(P.PALE, 43, 0.55)}

MODULES = {
    'engine_cowled': {   # the owner's example's engine section: a raked cowl over the stern, the big rust-framed vents
        'kind': 'engine', 'name': 'Cowled Engine Section', 'length': 6, 'halfWidth': 4, 'roof': 4,   # (its last cell row: the drive's nozzles)
        'snaps': {'fore': ['hab', 'cargo', 'corridor'], 'port': ['thrusters', 'wing'], 'starboard': ['thrusters', 'wing'], 'belly': ['legs'], 'top': ['scanner']},
        'params': {'outline': OUTLINES['body'], 'flankTop': 4.0, 'wall': 5.0,
                   'cowl': [-1.0, 3.9, 6.1, 7.6, 7.9, 6.3, 4.1], 'vent': [0.1, 2.45, 0.15, 3.05], 'stern': [4.5, 6.15], 'flankSeed': 11},
        'variants': [{'id': 'raked'}, {'id': 'short', 'cowl': [-1.0, 3.9, 6.2, 7.3, 7.6, 6.1, 4.1], 'flankSeed': 21},
                     {'id': 'tall', 'cowl': [-1.0, 3.9, 6.0, 7.8, 8.2, 6.4, 4.1], 'vent': [0.2, 2.2, 0.4, 2.8], 'flankSeed': 31}],
        'stats': {'speed': 1.0, 'fuel': 20, 'jump': 1},
        # its cells (gen/ship_shell.h): the engine room a block taller, in metal frames (rows 0..4, its back wall at row
        # 4), its fore bulkhead with a doorway 3 wide and 3 high, the drive's three nozzles out behind (row 5)
        'interior': {
            'shell': [0, 4], 'wall': 'sk_frame', 'roofBlock': 'sk_frame', 'closeAft': True,
            'ops': [{'op': 'wall', 'z': 0, 'block': 'sk_frame', 'open': [1, 3]},
                    {'op': 'cells', 'block': 'sk_drive_nozzle', 'meta': 2, 'at': [[x, y, 5] for x in (-2, 0, 2) for y in (0, 1)]}],
        },
    },
}
