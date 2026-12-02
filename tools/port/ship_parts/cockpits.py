"""tools/port/ship_parts/cockpits.py — the cockpit family's modules (src/assets/ship_parts/cockpits.cpp builds them).
Loaded by tools/port/ship_modules.py, which gives it OUTLINES. z from the module's fore cell."""
# the glazed cockpit's cells: the tube 5 wide (walls x +-2) from row 1 (rows 1..2 under the nose's cheeks: the bay's glass
# cells, gen/canopy_bay.h), its glass walls rows 3..5 from the deck up through the roof's edge, its roof glass x -1..1 over
# rows 3..5 (rows 0..2 over the nose: the bay's glass); the collar at row 6 out to the body's walls (x +-3, +-4): the
# body's front bulkhead the tube comes out of
TUBE_SIDES = [[x, y, z] for z in (3, 4, 5) for y in (0, 1, 2, 3) for x in (-2, 2)]   # (rows 0..2: the nose's cheeks, glass cells under them)
TUBE_ROOF = [[x, 3, z] for z in (3, 4, 5) for x in (-1, 0, 1)]
COLLAR = [[x, y, 6] for x in (-4, -3, 3, 4) for y in (0, 1, 2, 3)]
COLLAR_DECK = [[x, -1, 6] for x in (-4, -3, 3, 4)]

MODULES = {
    'cockpit_glazed': {   # the owner's example: the reference's corvette cockpit c7 (head_03 on sides_01), a glass tube ahead of the body
        'kind': 'cockpit', 'name': 'Glazed Cockpit', 'length': 7, 'halfWidth': 2, 'roof': 3,
        'snaps': {'aft': ['hab', 'corridor', 'cargo'], 'belly': ['legs'], 'top': ['scanner']},
        # params: the body's outline (the collar's, and the spine's step), the tube's section and keel, the collar's length,
        # the bay's anchor and the tube's fore edge, its side glass [z0, z1, y1] and roof panes [half width, z0, z1], the
        # frames' spacing (posts up the sides, ribs over the roof, in blocks), the roof's spine bars (0: none), the nose
        # glazed over its top, light frames, the underside's light
        'params': {'outline': OUTLINES['body'], 'tube': OUTLINES['tube'], 'tubeKeel': -1.1, 'collar': 1.0, 'bayZ': 0.5, 'front': 3.0,
                   'sideGlass': [3, 6, 4], 'roofPanes': [1.5, 3, 6], 'ribs': 1.0, 'spines': 0.0, 'glassNose': True, 'frames': 'light',
                   'chinLight': 'amber'},
        'variants': [{'id': 'paned'}, {'id': 'wide_panes', 'ribs': 2.0, 'spines': 0.5}, {'id': 'azure_sill', 'chinLight': 'azure'}],
        'stats': {'scan': 1},
        # its cells (gen/ship_shell.h): the bay at its nose, the tube behind it (its walls glass, its roof glass behind the
        # nose's), the collar round its back (the bridge open to the cabin through it)
        'interior': {
            'shell': [1, 6], 'wall': 'sk_frame_wood', 'roofBlock': 'sk_frame_wood', 'closeFore': False,
            'ops': [{'op': 'bay', 'z': 0},
                    {'op': 'cells', 'block': 'sk_frame_wood', 'at': COLLAR},
                    {'op': 'cells', 'block': 'sk_frame', 'at': COLLAR_DECK},
                    {'op': 'cells', 'block': 'sk_frame_glass', 'at': TUBE_SIDES},
                    {'op': 'cells', 'block': 'sk_frame_glass', 'at': TUBE_ROOF}],
        },
    },
}
