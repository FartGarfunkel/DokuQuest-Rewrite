"""tools/port/ship_parts/hoppers.py — the hopper family's modules (src/assets/ship_parts/hoppers.cpp builds them).
Loaded by tools/port/ship_modules.py. "at": its place on the roof or a flank (src/assets/ship_parts/mounts.h). The
trough's shutters are moving parts: open landed, closed in flight. stats: cargo."""
MODULES = {
    'hopper_trough': {   # a long trough along the ship, two curved shutters over it
        'kind': 'hopper', 'name': 'Trough Hopper',
        'params': {'at': [-2.6, 3.0], 'len': 1.3, 'radius': 0.5},
        'variants': [{'id': 'v0'}, {'id': 'v1', 'len': 1.0, 'radius': 0.45}, {'id': 'v2', 'len': 1.5, 'radius': 0.55}],
        'stats': {'cargo': 3},
    },
    'hopper_funnel': {   # a square funnel on a pedestal, barred mouth, grate in its throat
        'kind': 'hopper', 'name': 'Funnel Hopper',
        'params': {'at': [-2.6, 3.0], 'mouth': 0.62, 'depth': 0.55},
        'variants': [{'id': 'v0'}, {'id': 'v1', 'mouth': 0.52, 'depth': 0.45}, {'id': 'v2', 'mouth': 0.72, 'depth': 0.62}],
        'stats': {'cargo': 2},
    },
}
FITS = {'hab_portal': {'top': ['hopper'], 'port': ['hopper'], 'starboard': ['hopper']}}   # where a hopper fits on the other families' modules
