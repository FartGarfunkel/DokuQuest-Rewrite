"""tools/port/ship_parts/cargo_pods.py — the cargo pod family's modules (src/assets/ship_parts/cargo_pods.cpp builds
them). Loaded by tools/port/ship_modules.py. "at": its place on a flank or the roof (src/assets/ship_parts/mounts.h; on a
flank [z, y]). stats: cargo."""
MODULES = {
    'cargo_pod_box': {   # a plated container on clamps, hazard bands round its ends
        'kind': 'cargo_pod', 'name': 'Container Pod',
        'params': {'at': [2.5, 1.2], 'len': 1.3, 'size': 0.5},
        'variants': [{'id': 'v0'}, {'id': 'v1', 'len': 1.0, 'size': 0.45}, {'id': 'v2', 'len': 1.5, 'size': 0.55}],
        'stats': {'cargo': 6},
    },
    'cargo_pod_tank': {   # a banded capsule tank, a valve at its fore end
        'kind': 'cargo_pod', 'name': 'Tank Pod',
        'params': {'at': [2.5, 1.2], 'len': 1.2, 'radius': 0.45},
        'variants': [{'id': 'v0'}, {'id': 'v1', 'len': 0.95, 'radius': 0.4}, {'id': 'v2', 'len': 1.4, 'radius': 0.5}],
        'stats': {'cargo': 4},
    },
    'cargo_rack': {   # an open rack of rails holding strapped crates
        'kind': 'cargo_pod', 'name': 'Crate Rack',
        'params': {'at': [2.5, 1.2], 'len': 1.3, 'crates': 3},
        'variants': [{'id': 'v0'}, {'id': 'v1', 'crates': 2, 'len': 1.1}, {'id': 'v2', 'crates': 4, 'len': 1.5}],
        'stats': {'cargo': 3},
    },
}
FITS = {'hab_portal': {'top': ['cargo_pod'], 'port': ['cargo_pod'], 'starboard': ['cargo_pod']},   # where a pod fits on the other families' modules
        'engine_cowled': {'port': ['cargo_pod'], 'starboard': ['cargo_pod']}}
