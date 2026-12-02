"""tools/port/ship_parts/wingsets.py — the wing-set family's modules (src/assets/ship_parts/wingsets.cpp builds them): boxy
pods, a delta, a long swept blade and a nacelle wing, each with a lit edge and a nav light at its tip (red to port, green to
starboard, white aft), built for either side (mirrored by the face it's on, a matched pair from one variant), and a landed
state where it fits: the pod's outrigger foot lets down, the delta's outer panel folds up, the blade's flaps lower (moving
parts: gear first, then the rest). Loaded by tools/port/ship_modules.py. z from the host's fore cell; x from the host's
flank, out to the mount's side. edge: the lit edge's light ('amber' or 'azure')."""
MODULES = {
    'wing_pod': {   # a boxy pod on a short pylon: chamfered ends, plates and a raised spine on top, a grille in its nose,
                    # a small nozzle aft, a lit edge down its outer shoulder; an outrigger foot lets down when landed
        'kind': 'wing', 'name': 'Pod Wing',
        'params': {'y': -0.55, 'gap': 0.45, 'w': 2.8, 'h': 1.5, 'z0': -1.4, 'z1': 6.0, 'pylon': [0.0, 4.8, 0.8], 'nozzle': [0.5, 0.6],
                   'foot': 2.6, 'plume': 2.4, 'edge': 'azure'},
        'variants': [{'id': 'v0'}, {'id': 'v1', 'w': 2.5, 'h': 1.4, 'z0': -1.0, 'edge': 'amber'}, {'id': 'v2', 'gap': 0.6, 'w': 3.0, 'h': 1.6, 'z1': 6.3, 'nozzle': [0.55, 0.55]}],
        'stats': {'cargo': 2, 'agility': 0.2},
    },
    'wing_delta': {   # a broad delta from a long root, thick at the hull and thin at its tip, a dorsal fin; its outer panel
                      # folds up when landed
        'kind': 'wing', 'name': 'Delta Wing',
        'params': {'y': -1.05, 'z0': -2.8, 'z1': 5.6, 'span': 4.8, 'tz0': 4.4, 'tz1': 5.7, 'droop': 0.15, 'thick': 0.6, 'tipThick': 0.18,
                   'fold': 0.52, 'foldAngle': 1.25, 'fin': 0.85, 'edge': 'amber'},
        'variants': [{'id': 'v0'}, {'id': 'v1', 'span': 4.5, 'tz0': 4.0, 'fold': 0.5, 'edge': 'azure'}, {'id': 'v2', 'span': 5.1, 'z0': -2.4, 'tz0': 4.7, 'fin': 1.0, 'foldAngle': 1.4}],
        'stats': {'agility': 0.7},
    },
    'wing_blade': {   # a long thin swept blade from a root housing with tanks on it; its flaps lower when landed
        'kind': 'wing', 'name': 'Swept Blade',
        'params': {'y': 1.0, 'z0': 0.2, 'z1': 4.6, 'out': 0.8, 'hh': 0.65, 'tanks': 3, 'span': 5.4, 'bz0': 0.7, 'bz1': 4.3,
                   'tz0': 6.6, 'tz1': 7.5, 'droop': 0.35, 'thick': 0.34, 'tipThick': 0.1, 'flap': [0.12, 0.72, 0.32, 0.32], 'edge': 'azure'},
        'variants': [{'id': 'v0'}, {'id': 'v1', 'span': 5.0, 'tz0': 6.2, 'tz1': 7.2, 'tanks': 2, 'edge': 'amber'}, {'id': 'v2', 'span': 5.8, 'droop': 0.5, 'flap': [0.1, 0.66, 0.3, 0.38]}],
        'stats': {'agility': 0.6, 'speed': 0.1},
    },
    'wing_nacelle': {   # a swept pylon carrying a long engine nacelle: an intake ring, a ribbed body, fins round its bell
        'kind': 'wing', 'name': 'Nacelle Wing',
        'params': {'y': -0.4, 'z0': 0.6, 'z1': 4.4, 'span': 3.3, 'rise': 0.5, 'tz0': 2.6, 'tz1': 4.6, 'thick': 0.42, 'tipThick': 0.26,
                   'nacelle': [0.82, -0.4, 6.4], 'plume': 4.0, 'edge': 'amber'},
        'variants': [{'id': 'v0'}, {'id': 'v1', 'span': 3.0, 'nacelle': [0.78, -0.8, 6.2], 'edge': 'azure'}, {'id': 'v2', 'span': 3.5, 'rise': 0.8, 'nacelle': [0.88, -0.2, 6.6]}],
        'stats': {'speed': 0.4, 'agility': 0.3},
    },
}
