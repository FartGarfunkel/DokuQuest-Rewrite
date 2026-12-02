"""tools/port/ship_parts/lights.py — the light family's modules (src/assets/ship_parts/lights.cpp builds them). Loaded
by tools/port/ship_modules.py. "at": its place on any face (src/assets/ship_parts/mounts.h). The floodlight's lamp is a
moving part: turned out landed, folded flat in flight. No stats."""
MODULES = {
    'light_nav': {   # red to port, green to starboard, white on the middle line
        'kind': 'light', 'name': 'Navigation Light',
        'params': {'at': [2.0, 2.5], 'housing': 'dome', 'colour': 'auto'},
        'variants': [{'id': 'v0'}, {'id': 'v1', 'housing': 'wedge'}, {'id': 'v2', 'housing': 'stalk'}],
        'stats': {},
    },
    'light_flood': {   # a floodlight on a yoke
        'kind': 'light', 'name': 'Floodlight',
        'params': {'at': [2.0, 2.5], 'size': 0.17},
        'variants': [{'id': 'v0'}, {'id': 'v1', 'size': 0.14}, {'id': 'v2', 'size': 0.2}],
        'stats': {},
    },
    'light_strip': {   # a running light: lit segments in a dark channel
        'kind': 'light', 'name': 'Light Strip',
        'params': {'at': [2.0, 2.5], 'len': 1.5, 'colour': 'amber', 'segments': 5},
        'variants': [{'id': 'v0'}, {'id': 'v1', 'colour': 'azure', 'segments': 7}, {'id': 'v2', 'len': 1.2, 'segments': 3}],
        'stats': {},
    },
}
FITS = {m: {'top': ['light'], 'belly': ['light'], 'port': ['light'], 'starboard': ['light']} for m in ('cockpit_glazed', 'hab_portal', 'engine_cowled')}   # (lights go anywhere)
