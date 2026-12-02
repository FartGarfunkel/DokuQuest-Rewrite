"""tools/port/ship_parts/cockpits.py — the cockpit family's modules (src/assets/ship_parts/cockpits.cpp builds them).
Loaded by tools/port/ship_modules.py, which gives it OUTLINES. z from the module's fore cell."""
import importlib.util, pathlib
_spec = importlib.util.spec_from_file_location('ship_measure', pathlib.Path(__file__).resolve().parent.parent / 'ship_measure.py')
SM = importlib.util.module_from_spec(_spec); _spec.loader.exec_module(SM)   # (the measured modules' helpers)
METRE = SM.METRE

# the glazed cockpit's cells: the tube 5 wide (walls x +-2) from row 1 (rows 1..2 under the nose's cheeks: the bay's glass
# cells, gen/canopy_bay.h), its glass walls rows 3..5 from the deck up through the roof's edge, its roof glass x -1..1 over
# rows 3..5 (rows 0..2 over the nose: the bay's glass); the collar at row 6 out to the body's walls (x +-3, +-4): the
# body's front bulkhead the tube comes out of
TUBE_SIDES = [[x, y, z] for z in (3, 4, 5) for y in (0, 1, 2, 3) for x in (-2, 2)]   # (rows 0..2: the nose's cheeks, glass cells under them)
TUBE_ROOF = [[x, 3, z] for z in (3, 4, 5) for x in (-1, 0, 1)]
COLLAR = [[x, y, 6] for x in (-4, -3, 3, 4) for y in (0, 1, 2, 3)]
COLLAR_DECK = [[x, -1, 6] for x in (-4, -3, 3, 4)]

# ---------------------------------------------------------------- the measured modules (src/gen/module_shape.h)
# cockpit_d (the reference's _BIGGS_COK_D, the owner's pick): a low wedge of a bridge. Its back a rounded box 6.1 m wide and
# 3.0 tall round a round doorway; a section six-sided forward of it (flat keel, the widest at the waist, raked sides in to
# a flat roof), tapering in plan to a blunt nose 3.9 m across; the roof falling gently and then, from 3.4 m, the windscreen
# raked at about 38 degrees down to the nose's lip; a big triangle of glass each side from 1.85 m to the nose (from its
# sill 0.2 m over the keel up to the roof's corner), the windscreen in three panes; a spine on the roof, two skid rails
# converging under the belly with teeth on their outer sides and two pairs of pods between them, a shallow cap each side
# by its back, a bumper bar ahead of the nose. Measured at 13 stations (tools: the study's section slices), each section
# 5 points a side: the keel's corner, the glass's sill, the waist (widest), the glass's head, the roof's corner; the
# room's sections measured at 0.6-1.85 m (its walls thick there), the outer moved in by the wall's thickness elsewhere.
COK_D_STATIONS = SM.measured([
    {'z': 0.00, 'out': [[2.55, -0.04], [3.06, 0.65], [3.06, 1.35], [3.06, 2.10], [2.50, 2.97]], 'glass': []},
    {'z': 0.60, 'out': [[2.45, -0.04], [3.07, 0.65], [3.07, 1.10], [3.06, 1.50], [2.58, 2.88]], 'glass': [],
     'in': [[2.45, 0.05], [2.60, 0.70], [2.72, 1.10], [2.67, 1.50], [2.32, 2.72]]},
    {'z': 1.20, 'out': [[2.40, -0.05], [2.97, 0.35], [2.97, 0.85], [2.96, 1.30], [2.25, 2.85]], 'glass': [],
     'in': [[2.34, 0.05], [2.57, 0.70], [2.70, 1.05], [2.60, 1.50], [2.19, 2.66]]},
    {'z': 1.85, 'out': [[2.30, -0.05], [2.76, 0.92], [2.79, 1.00], [2.77, 1.12], [2.00, 2.75]], 'glass': [2, 3],
     'in': [[2.35, 0.05], [2.62, 0.92], [2.66, 1.00], [2.64, 1.12], [1.93, 2.62]]},
    {'z': 2.40, 'out': [[2.30, -0.03], [2.40, 0.40], [2.66, 0.95], [2.21, 1.90], [1.55, 2.70]], 'glass': [2, 3], 'in': 'derive'},
    {'z': 2.90, 'out': [[2.20, -0.04], [2.23, 0.20], [2.55, 0.85], [1.67, 2.38], [1.42, 2.62]], 'glass': [2, 3], 'in': 'derive'},
    {'z': 3.40, 'out': [[2.05, -0.02], [2.12, 0.20], [2.42, 0.75], [1.70, 2.10], [1.35, 2.50]], 'glass': [2, 3, 5], 'in': 'derive'},
    {'z': 3.90, 'out': [[1.95, -0.01], [2.02, 0.20], [2.29, 0.65], [1.68, 1.98], [1.60, 2.08]], 'glass': [2, 3, 5], 'in': 'derive'},
    {'z': 4.40, 'out': [[1.80, -0.03], [1.95, 0.20], [2.17, 0.50], [1.80, 1.60], [1.72, 1.72]], 'glass': [2, 3, 5], 'in': 'derive'},
    {'z': 4.90, 'out': [[1.65, 0.00], [1.86, 0.20], [2.04, 0.45], [1.85, 1.22], [1.78, 1.32]], 'glass': [2, 3, 5], 'in': 'derive'},
    {'z': 5.30, 'out': [[1.55, 0.00], [1.85, 0.20], [2.05, 0.65], [1.90, 0.93], [1.80, 1.02]], 'glass': [2, 3, 5], 'in': 'derive'},
    {'z': 5.60, 'out': [[1.55, 0.05], [1.82, 0.20], [2.06, 0.50], [1.99, 0.65], [1.90, 0.77]], 'glass': [], 'in': 'derive'},
    {'z': 5.85, 'out': [[1.40, 0.12], [1.60, 0.25], [1.95, 0.47], [1.92, 0.55], [1.85, 0.62]], 'glass': []},
], 0.05)
# the reference's silhouettes (its whole outside, details and all), binned a quarter metre: side [z, lowest y, highest y],
# top [z, widest |x|], front [y, widest |x|]; tools/test_ship_parts.cpp holds ours within a quarter block of them
COK_D_SILHOUETTE = {
    'dz': 0.25, 'dy': 0.25,
    'side': [[0.0, -0.21, 3.04], [0.25, -0.21, 3.04], [0.5, -0.21, 3.04], [0.75, -0.33, 3.04], [1.0, -0.33, 3.04], [1.25, -0.21, 3.04],
             [1.5, -0.34, 3.04], [1.75, -0.34, 3.04], [2.0, -0.34, 3.04], [2.25, -0.34, 3.04], [2.5, -0.34, 3.04], [2.75, -0.33, 3.04],
             [3.0, -0.36, 3.04], [3.25, -0.36, 2.6], [3.5, -0.35, 2.5], [3.75, -0.35, 2.32], [4.0, -0.35, 2.12], [4.25, -0.35, 1.91],
             [4.5, -0.35, 1.72], [4.75, -0.34, 1.52], [5.0, -0.31, 1.33], [5.25, -0.31, 1.14], [5.5, -0.31, 0.95], [5.75, -0.29, 0.78],
             [6.0, -0.06, 0.62], [6.25, 0.37, 0.62]],
    'top': [[0.0, 3.07], [0.25, 3.08], [0.5, 3.11], [0.75, 3.26], [1.0, 3.28], [1.25, 3.26], [1.5, 3.09], [1.75, 2.93], [2.0, 2.78],
            [2.25, 2.73], [2.5, 2.68], [2.75, 2.61], [3.0, 2.55], [3.25, 2.49], [3.5, 2.43], [3.75, 2.36], [4.0, 2.3], [4.25, 2.24],
            [4.5, 2.17], [4.75, 2.11], [5.0, 2.05], [5.25, 2.07], [5.5, 2.08], [5.75, 2.07], [6.0, 1.28], [6.25, 0.85]],
    'front': [[-0.25, 2.2], [0.0, 2.75], [0.25, 3.1], [0.5, 3.26], [0.75, 3.28], [1.0, 3.26], [1.25, 3.11], [1.5, 3.07], [1.75, 3.07],
              [2.0, 3.07], [2.25, 3.04], [2.5, 2.98], [2.75, 2.79], [3.0, 2.56]],
}
# its details (metres, its frame): the roof's spine [z0, z1, the ridge's half width, the cap's half width back and front,
# the cap's foot and top]; the skid rails [their middles' x back (z 0) and front (z 5.3), their half width, their foot],
# their teeth (z), their prongs on to the nose [x0, x1, y0, y1, z0, z1]; the pods [x, z0, z1, half width]; the balls,
# shallow caps on the flanks [x, y, z, radius, how proud]; the bumper bar [half width, its height, z], its struts from
# under the nose's lip [y, z]; the nose lip's two lamps [x, y, z]
COK_D_DETAILS = {'spine': [0.0, 2.92, 0.37, 0.58, 0.20, 2.96, 3.04], 'skids': [1.80, 1.00, 0.28, -0.33], 'teeth': [0.75, 1.65, 2.55, 3.45, 4.35],
                 'prongs': [0.90, 1.17, -0.31, -0.04, 4.30, 5.84], 'pods': [[0.43, 1.40, 2.67, 0.22], [0.30, 3.69, 4.95, 0.22]],
                 'balls': [3.03, 0.75, 0.98, 0.42, 0.25], 'bumper': [0.99, 0.50, 6.12], 'struts': [-0.12, 5.78], 'lamps': [1.21, 0.46, 5.86]}

# cockpit_c9 (the reference's cockpit c9: its narrow faceted glass head on the sides piece with the round intakes, the
# alternative nose the owner may pick over d). Its head a long narrow pentagon-to-hexagon section 3.2 m across (the
# head 1.6 m a side from its back plate to 4 m, narrowing to a glass bubble of a nose from 4.5 m to its tip at 6.75 m),
# its roof a narrow ridge 3 m up falling to 2.65 m over the cabin, a keel pod under it from 2 m to 3.7 m; glass up its
# roof's chamfers and over its ridge from 2 m (its glass within 1.34 m of the middle), all round the nose but its keel.
# Behind, the back plate 6.1 m across (the hab's section); the sides piece either side of the head's back: a block 1.5 m
# wide from the plate to 1.2 m, stepping down and in to a tail at 2.7 m, a round intake 1.28 m across in each facing
# forward at 1.08 m up, pipes running on from the tails along the head's flanks to 4.2 m, louvres on the blocks' outer
# faces, two masts on the ridge and a short one on each block. Measured at 16 stations (the study's section slices
# through the head, the sides and the cabin; each section's extremes fitted as d's: the keel's corner, the flank's foot,
# its waist, its top, the ridge's corner), the cabin's sections where measured (a narrow room 2.9 m wide at its waist
# over a floor at 0.1 m), the room moved in from the head elsewhere, its floor rising into the nose's bubble.
COK_C9_STATIONS = SM.measured([
    {'z': 0.00, 'out': [[2.65, -0.03], [3.04, 0.18], [3.04, 1.50], [3.04, 2.82], [2.56, 3.04]], 'glass': []},
    {'z': 0.12, 'out': [[2.65, -0.03], [3.04, 0.18], [3.04, 1.50], [3.04, 2.82], [2.56, 3.04]], 'glass': []},
    {'z': 0.14, 'out': [[1.52, 0.05], [1.61, 0.45], [1.61, 0.92], [1.61, 1.39], [0.48, 3.00]], 'glass': []},
    {'z': 0.80, 'out': [[1.53, 0.03], [1.61, 0.45], [1.61, 0.92], [1.61, 1.39], [0.57, 2.95]], 'glass': [], 'in': 'derive'},
    {'z': 1.40, 'out': [[1.05, 0.01], [1.62, 0.43], [1.62, 1.31], [1.62, 2.18], [0.66, 2.96]], 'glass': [], 'in': 'derive'},
    {'z': 2.00, 'out': [[0.85, -0.09], [1.59, 0.58], [1.59, 1.33], [1.59, 2.07], [0.69, 2.98]], 'glass': [4, 5],
     'in': [[1.21, 0.10], [1.45, 0.84], [1.45, 1.25], [1.45, 1.67], [0.60, 2.63]]},
    {'z': 2.40, 'out': [[0.88, -0.26], [1.60, 0.50], [1.60, 1.22], [1.60, 1.94], [0.67, 2.83]], 'glass': [4, 5],
     'in': [[1.27, 0.10], [1.51, 0.78], [1.51, 1.18], [1.51, 1.57], [0.68, 2.61]]},
    {'z': 2.80, 'out': [[0.97, -0.25], [1.60, 0.50], [1.60, 1.17], [1.60, 1.85], [0.84, 2.71]], 'glass': [4, 5],
     'in': [[1.27, 0.10], [1.51, 0.71], [1.51, 1.10], [1.51, 1.48], [0.54, 2.62]]},
    {'z': 3.40, 'out': [[1.00, -0.24], [1.60, 0.50], [1.60, 1.11], [1.60, 1.73], [1.03, 2.67]], 'glass': [4, 5],
     'in': [[1.24, 0.10], [1.47, 0.61], [1.47, 0.98], [1.47, 1.34], [0.90, 2.58]]},
    {'z': 4.00, 'out': [[1.10, 0.05], [1.60, 0.50], [1.60, 1.05], [1.60, 1.60], [1.02, 2.65]], 'glass': [4, 5],
     'in': [[1.16, 0.10], [1.40, 0.51], [1.40, 0.85], [1.40, 1.20], [0.91, 2.55]]},
    {'z': 4.50, 'out': [[1.05, 0.05], [1.55, 0.50], [1.55, 0.96], [1.55, 1.42], [0.93, 2.66]], 'glass': [3, 4, 5],
     'in': [[1.08, 0.10], [1.34, 0.43], [1.34, 0.75], [1.34, 1.06], [0.82, 2.52]]},
    {'z': 5.00, 'out': [[0.87, -0.01], [1.07, 0.09], [1.07, 0.64], [1.07, 1.18], [0.90, 2.50]], 'glass': [1, 2, 3, 4, 5], 'in': 'derive'},
    {'z': 5.50, 'out': [[0.75, 0.19], [0.89, 0.34], [0.89, 0.93], [0.89, 1.51], [0.76, 2.36]], 'glass': [1, 2, 3, 4, 5], 'in': 'derive'},
    {'z': 6.00, 'out': [[0.53, 0.35], [0.75, 0.57], [0.75, 1.05], [0.75, 1.53], [0.63, 2.16]], 'glass': [1, 2, 3, 4, 5], 'in': 'derive'},
    {'z': 6.40, 'out': [[0.40, 0.47], [0.64, 0.78], [0.64, 0.99], [0.64, 1.20], [0.50, 2.00]], 'glass': [1, 2, 3, 4, 5]},
    {'z': 6.75, 'out': [[0.10, 1.40], [0.40, 1.60], [0.43, 1.72], [0.40, 1.84], [0.30, 1.88]], 'glass': []},
], 0.10, rise=True)
# the reference's silhouettes (head and sides, glass in), binned a quarter metre from its back
COK_C9_SILHOUETTE = {
    'dz': 0.25, 'dy': 0.25,
    'side': [[0.125, -0.03, 3.04], [0.375, 0.02, 3.03], [0.625, 0.03, 2.97], [0.875, 0.03, 3.0], [1.125, 0.01, 3.17],
             [1.375, 0.0, 2.96], [1.625, 0.0, 2.97], [1.875, -0.09, 2.98], [2.125, -0.24, 3.49],
             [2.375, -0.29, 3.0], [2.625, -0.3, 2.74], [2.875, -0.25, 2.72], [3.125, -0.25, 2.68],
             [3.375, -0.25, 2.67], [3.625, -0.24, 2.69], [3.875, 0.04, 2.67], [4.125, 0.05, 2.65],
             [4.375, 0.05, 2.66], [4.625, 0.05, 2.66], [4.875, -0.01, 2.57], [5.125, -0.01, 2.5],
             [5.375, 0.07, 2.43], [5.625, 0.19, 2.36], [5.875, 0.27, 2.26], [6.125, 0.35, 2.16],
             [6.375, 0.43, 2.06], [6.625, 0.64, 1.96]],
    'top': [[0.125, 3.04], [0.375, 2.97], [0.625, 2.94], [0.875, 2.94], [1.125, 2.93], [1.375, 2.85], [1.625, 2.71],
            [1.875, 2.31], [2.125, 2.18], [2.375, 2.2], [2.625, 2.17], [2.875, 1.92], [3.125, 1.83],
            [3.375, 1.83], [3.625, 1.83], [3.875, 1.83], [4.125, 1.83], [4.375, 1.58], [4.625, 1.55],
            [4.875, 1.48], [5.125, 1.07], [5.375, 0.98], [5.625, 0.89], [5.875, 0.82], [6.125, 0.75],
            [6.375, 0.69], [6.625, 0.57]],
    'front': [[-0.125, 2.56], [0.125, 3.04], [0.375, 3.04], [0.625, 3.04], [0.875, 3.04], [1.125, 3.04], [1.375, 3.04],
              [1.625, 3.04], [1.875, 3.04], [2.125, 3.04], [2.375, 3.04], [2.625, 3.04], [2.875, 3.04],
              [3.125, 2.68]],
}
# its details (metres, its frame): the sides piece's blocks either side, a section [z, inner x, outer x, foot, top] at each
# station back to front (the outer top edge chamfered); the intakes [x, y, radius, z0, z1] (open to the front); the pipes'
# runs [[x, y, z]...] (each side, mirrored); the louvres on the blocks' outer faces [z0, z1, y0, y1]; the masts [x, z,
# top] (x mirrored when not 0); the nose's lamps [x, y, z]
COK_C9_DETAILS = {'sides': [[0.12, 1.46, 2.97, 0.02, 2.92], [1.20, 1.46, 2.93, 0.04, 2.90], [1.60, 1.48, 2.72, 0.08, 2.40],
                            [1.85, 1.50, 2.30, 0.30, 2.40], [2.40, 1.55, 2.20, 0.45, 2.10], [2.75, 1.58, 1.90, 0.80, 1.70]],
                  'intake': [2.2, 1.08, 0.6, 1.0, 1.72],
                  'pipes': [[[1.75, 1.55, 2.6], [1.72, 1.3, 3.0], [1.70, 1.25, 3.9], [1.66, 0.85, 4.2]]],
                  'louvres': [0.3, 1.1, 0.5, 2.4], 'masts': [[0.27, 2.12, 3.49], [2.85, 1.12, 3.17]], 'lamps': [0.42, 1.55, 6.55]}

MODULES = {
    'cockpit_d': {   # the reference's cockpit d, measured (above): the scout's nose
        'kind': 'cockpit', 'name': 'Wedge Cockpit', 'length': 8, 'halfWidth': 3, 'roof': 3,
        'snaps': {'aft': ['hab', 'corridor', 'cargo'], 'belly': ['legs'], 'top': ['scanner']},
        # params: its outline at the flange (where the next section's step ring meets it; [keel half width, flank x, foot, top,
        # roof edge x, roof] in blocks over the deck) and keel (its bottom there: the gear hangs from it, up inside the skid
        # rails), its shape (the stations, the doorway, the bulkhead a block deep), its silhouettes and details (metres)
        'params': {'outline': [2.97, 3.57, 0.70, 2.39, 2.92, 3.41], 'keel': -0.1,
                   'shape': SM.shape(COK_D_STATIONS, 0.05, 8, bulkhead=1.0, door=[1.28, 1.18]),
                   'silhouette': COK_D_SILHOUETTE, 'details': COK_D_DETAILS},
        'variants': [{'id': 'wedge'}],
        'stats': {'scan': 1},
        # its cells (gen/ship_shell.h op "shape"): from its shape, the room's air, the deck under it, the light-tight cells
        # round it and the cells under its glass, the bulkhead across its flange round the doorway; its own mesh is all
        # that's drawn
        'interior': {'ops': [{'op': 'shape'}]},
    },
    'cockpit_c9': {   # the reference's cockpit c9, measured (above): the alternative nose
        'kind': 'cockpit', 'name': 'Bubble-nose Cockpit', 'length': 8, 'halfWidth': 3, 'roof': 3,
        'snaps': {'aft': ['hab', 'corridor', 'cargo'], 'belly': ['legs'], 'top': ['scanner']},
        # params: its outline at the flange (its back plate: blocks over the deck) and keel; its shape (the stations, the
        # round doorway through a bulkhead a block deep), its silhouettes and details (metres)
        'params': {'outline': [3.09, 3.55, 0.09, 3.17, 2.99, 3.43], 'keel': -0.15,
                   'shape': SM.shape(COK_C9_STATIONS, 0.10, 8, bulkhead=1.0, door=[1.2, 1.1]),
                   'silhouette': COK_C9_SILHOUETTE, 'details': COK_C9_DETAILS},
        'variants': [{'id': 'bubble'}],
        'stats': {'scan': 1},
        'interior': {'ops': [{'op': 'shape'}]},
    },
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
