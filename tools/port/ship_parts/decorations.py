"""tools/port/ship_parts/decorations.py — the decoration family's modules (src/assets/ship_parts/decorations.cpp builds
them). Loaded by tools/port/ship_modules.py. "at": its place on the roof or a flank (src/assets/ship_parts/mounts.h). No
stats."""
MODULES = {
    'deco_antennae': {   # masts of different heights, a cross bar, a small dish
        'kind': 'decoration', 'name': 'Antenna Cluster',
        'params': {'at': [-2.7, 3.0], 'masts': [1.4, 0.9, 0.6], 'dish': 1},
        'variants': [{'id': 'v0'}, {'id': 'v1', 'masts': [1.1, 1.5]}, {'id': 'v2', 'masts': [1.6, 0.7, 1.0, 0.5], 'dish': 0}],
        'stats': {},
    },
    'deco_vents': {   # a low housing with a row of louvred bays
        'kind': 'decoration', 'name': 'Vent Bank',
        'params': {'at': [-2.7, 3.0], 'bays': 3, 'fill': 'louvre'},
        'variants': [{'id': 'v0'}, {'id': 'v1', 'bays': 2, 'fill': 'grille'}, {'id': 'v2', 'bays': 4}],
        'stats': {},
    },
    'deco_pipes': {   # a pipe run on clamps, elbows into the face, a junction box with a valve
        'kind': 'decoration', 'name': 'Pipe Run',
        'params': {'at': [-2.7, 3.0], 'len': 1.4, 'pipes': 2, 'radius': 0.07},
        'variants': [{'id': 'v0'}, {'id': 'v1', 'pipes': 3, 'radius': 0.06}, {'id': 'v2', 'len': 1.7, 'pipes': 1, 'radius': 0.1}],
        'stats': {},
    },
    'deco_greebles': {   # a cluster: hatches, a tank, a lit box, a vent, a whip
        'kind': 'decoration', 'name': 'Greeble Cluster',
        'params': {'at': [-2.7, 3.0], 'len': 1.0, 'seed': 1},
        'variants': [{'id': 'v0'}, {'id': 'v1', 'seed': 2}, {'id': 'v2', 'seed': 3, 'len': 1.2}],
        'stats': {},
    },
}
FITS = {'cockpit_glazed': {'top': ['decoration']},   # where decoration fits on the other families' modules
        'hab_portal': {'top': ['decoration'], 'port': ['decoration'], 'starboard': ['decoration']},
        'engine_cowled': {'top': ['decoration'], 'port': ['decoration'], 'starboard': ['decoration']}}
