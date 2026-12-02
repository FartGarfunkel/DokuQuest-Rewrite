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
        # its cells (gen/ship_shell.h): the bay at its nose, the bridge's walls and timber behind (rows 2..6), its aft
        # bulkhead open 5 wide (the bridge seen from the cabin), one glass cockpit with the bay: side panes from the sill
        # up (rows 2..5 at +1, 2..4 at +2) and roof panes over the bridge's middle
        'interior': {
            'shell': [2, 6], 'wall': 'sk_frame_wood', 'roofBlock': 'sk_frame_wood', 'closeFore': False,
            'ops': [{'op': 'bay', 'z': 0},
                    {'op': 'wall', 'z': 6, 'block': 'sk_frame_wood', 'open': [2, 3]},
                    {'op': 'cells', 'block': 'sk_frame_glass', 'at': [[x, 2, z] for z in (2, 3, 4) for x in (-4, 4)]},
                    {'op': 'cells', 'block': 'sk_frame_glass', 'at': [[x, 1, z] for z in (2, 3, 4, 5) for x in (-4, 4)]},
                    {'op': 'cells', 'block': 'sk_frame_glass', 'at': [[x, 3, z] for z in (4, 5) for x in (-1, 0, 1)]}],
        },
    },
}
