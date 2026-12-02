"""tools/port/ship_parts/shields.py — the shield family's modules (src/assets/ship_parts/shields.cpp builds them).
Loaded by tools/port/ship_modules.py. "at": its place on the roof (src/assets/ship_parts/mounts.h). stats: shield."""
MODULES = {
    'shield_pylon': {   # stacked coils between capacitor towers, a crown round a hot emitter
        'kind': 'shield', 'name': 'Shield Pylon',
        'params': {'at': [2.6, 3.5], 'coils': 3, 'towers': 1, 'crown': 0.32},
        'variants': [{'id': 'v0'}, {'id': 'v1', 'coils': 4, 'crown': 0.26}, {'id': 'v2', 'coils': 2, 'crown': 0.4}],
        'stats': {'shield': 20},
    },
    'shield_dome': {   # a faceted dome of blued plates, glowing seams; or a ball on a neck
        'kind': 'shield', 'name': 'Shield Dome',
        'params': {'at': [2.6, 3.5], 'radius': 0.6, 'neck': 0.0},
        'variants': [{'id': 'v0'}, {'id': 'v1', 'radius': 0.45, 'neck': 0.55}, {'id': 'v2', 'radius': 0.68}],
        'stats': {'shield': 15},
    },
    'shield_ring': {   # an upright ring in a yoke, a glowing field across it
        'kind': 'shield', 'name': 'Shield Ring',
        'params': {'at': [2.6, 3.5], 'radius': 0.62, 'across': 0},
        'variants': [{'id': 'v0'}, {'id': 'v1', 'across': 1}, {'id': 'v2', 'radius': 0.72, 'height': 1.0}],
        'stats': {'shield': 25},
    },
}
