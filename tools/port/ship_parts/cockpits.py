"""tools/port/ship_parts/cockpits.py — the cockpit family's modules (src/assets/ship_parts/cockpits.cpp builds them).
Loaded by tools/port/ship_modules.py, which gives it OUTLINES. z from the module's fore cell."""
MODULES = {
    'cockpit_glazed': {   # the owner's example: one glass cockpit round the faceted bay
        'kind': 'cockpit', 'name': 'Glazed Cockpit', 'length': 7, 'halfWidth': 4, 'roof': 3,
        'snaps': {'aft': ['hab', 'corridor', 'cargo'], 'belly': ['legs'], 'top': ['scanner']},
        'params': {'outline': OUTLINES['cockpit'], 'bayZ': 0.5, 'front': 2.0,
                   'panes': [[2, 6, 1, 2], [2, 5, 2, 3]], 'roofPanes': [1.5, 4, 6], 'ribs': 1.0, 'spines': 1.6, 'chinLight': 'amber'},
        'variants': [{}, {'ribs': 2.0, 'spines': 0.0}, {'chinLight': 'azure', 'spines': 2.2}],
        'stats': {'scan': 1},
    },
}
