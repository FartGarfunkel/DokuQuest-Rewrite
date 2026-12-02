"""tools/port/ship_parts/drives.py — the drive family's modules (src/assets/ship_parts/drives.cpp builds them): the engine
section with a bulkhead aft that takes a rear engine, the rear engines that fill it, back thrusters for a section's sides,
and small manoeuvring thrusters. Every nozzle has its glow ring and white-hot throat, and a plume and a throat flare that
burn soft at idle (the drive mended) and bright under way (render/hull_layer.cpp). Loaded by tools/port/ship_modules.py.
z from the module's fore cell (a mount's from its host's); a side mount's x from its host's flank, mirrored to its side;
a rear engine sits on its host's aft face. Stats: what each adds to the ship (speed, agility, fuel, jump, cargo)."""
ENGINE = [4.45, 5.35, -0.6, 4.6, 4.25, 5.6]   # the body's width, its roof a step over the engine room's ceiling (deck + 4)

MODULES = {
    # ---- the host: an engine section whose stern is a plated bulkhead with a framed socket for a rear engine
    'engine_stern': {
        'kind': 'engine', 'name': 'Stern Engine Section', 'length': 6, 'halfWidth': 4, 'roof': 4,   # (the scout's engine room, z 6..10, the nozzles' row behind)
        'snaps': {'fore': ['hab', 'cargo', 'corridor'], 'aft': ['drive'], 'port': ['thrusters', 'wing'], 'starboard': ['thrusters', 'wing'],
                  'belly': ['legs'], 'top': ['scanner']},
        'params': {'outline': ENGINE, 'wall': 6.0, 'roofSteps': [0.35, 0.6, 0.45], 'segW': 5.6, 'vent': [0.6, 2.4, 0.3, 2.9],
                   'socket': [3.4, -0.4, 3.5], 'flankSeed': 41},
        'variants': [{'id': 'v0'}, {'id': 'v1', 'roofSteps': [0.5, 0.35, 0.65], 'flankSeed': 51}, {'id': 'v2', 'roofSteps': [0.3, 0.45, 0.6], 'segW': 5.0, 'vent': [0.4, 2.6, 0.5, 3.1], 'flankSeed': 61}],
        'stats': {'fuel': 16, 'jump': 1},
        # its cells (gen/ship_shell.h): the engine room a block taller, in metal frames (rows 0..4, its back wall at row 4),
        # its fore bulkhead with a doorway 3 wide and 3 high, the drive's three nozzles in the row behind (row 5, under the
        # bulkhead's socket)
        'interior': {
            'shell': [0, 4], 'wall': 'sk_frame', 'roofBlock': 'sk_frame', 'closeAft': True,
            'ops': [{'op': 'wall', 'z': 0, 'block': 'sk_frame', 'open': [1, 3]},
                    {'op': 'cells', 'block': 'sk_drive_nozzle', 'meta': 2, 'at': [[x, y, 5] for x in (-2, 0, 2) for y in (0, 1)]}],
        },
    },
    # ---- rear engines (on an aft face): each a housing that fills the stern with its nozzles out behind
    'drive_twin': {   # twin bells under a fairing: a chamfered housing, a hood over the bells, a fin between them
        'kind': 'drive', 'name': 'Twin-Bell Drive',
        'params': {'y': 1.55, 'hw': 3.6, 'hh': 1.6, 'len': 2.4, 'ch': 0.55, 'bells': [1.85, 1.02, 1.7], 'hood': 1.1, 'plume': 4.6},
        'variants': [{'id': 'v0'}, {'id': 'v1', 'hh': 1.45, 'bells': [1.9, 0.92, 1.6], 'hood': 0.8}, {'id': 'v2', 'hw': 3.4, 'len': 2.7, 'bells': [1.75, 1.05, 1.35], 'hood': 1.3}],
        'stats': {'speed': 1.2, 'agility': 0.2},
    },
    'drive_ring': {   # one big ring engine: a wide drum on a flange, clamps round its rim, a big bell
        'kind': 'drive', 'name': 'Ring Drive',
        'params': {'y': 2.0, 'r': 2.3, 'len': 2.1, 'bell': [1.9, 0.92], 'clamps': 12, 'plume': 6.2},
        'variants': [{'id': 'v0'}, {'id': 'v1', 'r': 2.2, 'clamps': 10, 'bell': [2.0, 0.85]}, {'id': 'v2', 'r': 2.4, 'len': 1.8, 'clamps': 8, 'bell': [1.6, 0.9]}],
        'stats': {'speed': 1.6, 'jump': 1},
    },
    'drive_pods': {   # nacelle pods: two rounded pods joined by a braced truss, a nozzle each
        'kind': 'drive', 'name': 'Twin-Pod Drive',
        'params': {'x': 2.6, 'y': 1.4, 'r': 1.15, 'len': 4.2, 'nozzle': [0.66, 0.9], 'plume': 4.2},
        'variants': [{'id': 'v0'}, {'id': 'v1', 'x': 2.75, 'r': 1.05, 'len': 4.6}, {'id': 'v2', 'y': 1.6, 'r': 1.25, 'len': 3.8, 'nozzle': [0.72, 0.8]}],
        'stats': {'speed': 1.1, 'agility': 0.4},
    },
    'drive_caged': {   # caged twin drums: a drum in each braced cage, a spike in each bell
        'kind': 'drive', 'name': 'Caged Twin Drive',
        'params': {'x': 2.25, 'y': 1.45, 'cage': [1.3, 1.3, 1.65], 'r': 0.95, 'spike': 2.0, 'bar': 0.16, 'plume': 4.0},
        'variants': [{'id': 'v0'}, {'id': 'v1', 'cage': [1.25, 1.35, 1.9], 'r': 0.9}, {'id': 'v2', 'x': 2.4, 'cage': [1.4, 1.25, 1.5], 'r': 1.0, 'spike': 1.1}],
        'stats': {'speed': 1.3, 'fuel': 4},
    },
    # ---- back thrusters (on a side, pointing aft)
    'thrusters_slot': {   # a flat housing down the side with a tall slot nozzle: a sheet of flame
        'kind': 'thrusters', 'name': 'Slot Thruster',
        'params': {'y0': -0.3, 'y1': 3.5, 'z0': 1.4, 'z1': 5.7, 'out': 1.0, 'plume': 3.6},
        'variants': [{'id': 'v0'}, {'id': 'v1', 'y0': 0.1, 'y1': 3.3, 'z0': 1.8}, {'id': 'v2', 'y0': -0.4, 'y1': 3.7, 'out': 1.15}],
        'stats': {'speed': 0.5, 'agility': 0.2},
    },
    'thrusters_cage': {   # drums in braced cages stacked up the side, a spike in each bell
        'kind': 'thrusters', 'name': 'Caged Thruster Stack',
        'params': {'y0': 0.35, 'pitch': 2.15, 'n': 2, 'half': 1.0, 'z0': 1.6, 'z1': 5.6, 'r': 0.74, 'spike': 1.1, 'bar': 0.13, 'plume': 3.6},
        'variants': [{'id': 'v0'}, {'id': 'v1', 'half': 0.95, 'pitch': 2.05, 'z0': 1.9}, {'id': 'v2', 'half': 1.05, 'r': 0.8, 'z1': 5.4}],
        'stats': {'speed': 0.6},
    },
    # ---- manoeuvring thrusters: small blocks of nozzles (up, down, fore, aft, out) on a side
    'rcs_quad': {
        'kind': 'thrusters', 'name': 'Manoeuvring Thrusters',
        'params': {'at': [[4.0, 0.7], [-0.25, 0.7]], 'size': 0.34, 'plume': 0.55},
        'variants': [{'id': 'v0'}, {'id': 'v1', 'size': 0.3}, {'id': 'v2', 'at': [[4.0, 0.9], [-0.25, 0.9]], 'size': 0.38}],
        'stats': {'agility': 0.6},
    },
}
