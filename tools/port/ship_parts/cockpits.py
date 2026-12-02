"""tools/port/ship_parts/cockpits.py — the cockpit family's modules (src/assets/ship_parts/cockpits.cpp builds them).
Loaded by tools/port/ship_modules.py, which gives it OUTLINES. z from the module's fore cell."""
SIDE_GLASS = [[x, y, z] for z in (2, 3, 4, 5, 6) for y in (0, 1, 2, 3) for x in (-4, 4) if not (y == 2 and z == 5)]
ROOF_GLASS = [[x, 3, z] for z in (4, 5, 6) for x in (-3, -2, -1, 0, 1, 2, 3)]

MODULES = {
    'cockpit_glazed': {   # the owner's example: a glass box running out ahead of the body, round the faceted bay
        'kind': 'cockpit', 'name': 'Glazed Cockpit', 'length': 7, 'halfWidth': 4, 'roof': 3,
        'snaps': {'aft': ['hab', 'corridor', 'cargo'], 'belly': ['legs'], 'top': ['scanner']},
        # params: the side glass (rows z0..z1 from the deck to y1, its top row the roof's edge; the cells left solid in it,
        # [z, y]: the wall lamps'), the roof's glass (half width, rows z0..z1), the frames' spacing (the posts up the sides and
        # the ribs across the roof, in blocks) and the roof's spine bars, the underside's light
        'params': {'outline': OUTLINES['cockpit'], 'keel': -1.1, 'bayZ': 0.5, 'front': 2.0,
                   'sideGlass': [2, 7, 4], 'solid': [[5, 2]], 'roofPanes': [3.5, 4, 7], 'ribs': 2.0, 'spines': 1.5, 'chinLight': 'amber'},
        'variants': [{}, {'ribs': 1.0, 'spines': 0.0}, {'chinLight': 'azure', 'spines': 2.5}],
        'stats': {'scan': 1},
        # its cells (gen/ship_shell.h): the bay at its nose, the bridge behind (rows 2..6), its aft bulkhead open 5 wide (the
        # bridge seen from the cabin); one glass box with the bay: the side walls glass from the deck up through the roof's
        # edge (rows 2..6, the wall lamps' cells at +2 row 5 keep their wall) and the roof in panes over the bridge (x -3..3,
        # rows 4..6)
        'interior': {
            'shell': [2, 6], 'wall': 'sk_frame_wood', 'roofBlock': 'sk_frame_wood', 'closeFore': False,
            'ops': [{'op': 'bay', 'z': 0},
                    {'op': 'wall', 'z': 6, 'block': 'sk_frame_wood', 'open': [2, 3]},
                    {'op': 'cells', 'block': 'sk_frame_glass', 'at': SIDE_GLASS},
                    {'op': 'cells', 'block': 'sk_frame_glass', 'at': ROOF_GLASS}],
        },
    },
}
