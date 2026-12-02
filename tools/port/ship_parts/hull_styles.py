"""tools/port/ship_parts/hull_styles.py — the hull styles: the corvette builder's structural pieces, each style's fairing, corner
cap and rim measured from the open-space reference (our numbers in tools/port/ship_parts/measured/structural.json) and
built by src/assets/ship_parts/measured_mounts.cpp measured_mount. Loaded by tools/port/ship_modules.py; KINDS there knows
structure.

How the reference places them (its placement scenes and its saved ships, read on its 3 m grid): each piece fills the cell
next to a room, its tall end (the room's full height) against the room and tapering away from it: N, E, S and W are the
same piece turned a quarter at a time round its cell (so beside a room it stands out from the room's side), the Y cuts the
same turned upside down (under a room), NE and NW a corner cap and its mirror (tapering away and across), NETB and NWTB a
rim. On our grid a piece is a mount on a room's face:

  side     the piece turned to stand out from the room's side, its tall end against the flank, tapering outward (port; the
           starboard side's its mirror: the NW of an NE)
  top      on the roof, its tall end aft and tapering toward the bow (as the raked wedge over the engines)
  belly    the top's turned upside down (the reference's Y cut)
  aft      behind the engine room's stern, tapering aft (a tail fairing)

Each style is up to three modules: hull_<style> (its fairing), hull_<style>_cap (its corner cap), hull_<style>_rim (its
rim). Their names are ours."""
import json, pathlib
MEAS = json.loads((pathlib.Path(__file__).resolve().parent / 'measured' / 'structural.json').read_text())

# each style's words: what its fairing, its cap and its rim are (in our words, after the reference's own descriptions)
WORDS = {
    'a': ('Raked Cowling', 'Raked Aerofoil'), 'b': ('Long Cowling', 'Long Aerofoil'), 'c': ('Framed Cowling', 'Raked Winglet'),
    'd': ('Turbine Cowling', 'Turbine Aerofoil'), 'e': ('Fuel Cover', 'Framed Diffuser'), 'f': ('Shore Cowling', 'Swept Diffuser'),
    'g': ('Hydraulic Cowling', 'Fuel Pod Cover'), 'h': ('Engine Cowling', 'Engine Cover'), 'i': ('Radiator Casing', 'Dome Section'),
    'j': ('Streamlined Diffuser', 'Nacelle'), 'k': ('Sidepod', 'Blade'), 'l': ('Cargo Tank', 'Stabiliser'),
    'm': ('Swept Cowling', 'Swept Aerofoil'), 'n': ('Thermal Grille', 'Thermal Grille Cap'), 'o': ('Heavy Fairing', 'Sidepod Cap'),
    'p': ('Swept Casing', 'Swept Casing Cap'), 'q': ('Domed Casing', 'Domed Casing Cap'), 'r': ('Streamlined Fairing', 'Streamlined Winglet'),
    's': ('Streamlined Cowling', 'Streamlined Aerofoil'), 't': ('Fuel Pod Cover', 'Winglet'), 'u': ('Engine Cover', ''),
    'v': ('Diffuser', ''), 'w': ('Swept Diffuser', ''), 'x': ('Dome', ''), 'y': ('Nacelle', ''), 'z': ('Stabiliser', ''),
    'aa': ('Slim Winglet', 'Slim Winglet'), 'ab': ('Ribbed Cowling', 'Ribbed Aerofoil'), 'ac': ('Plated Casing', 'Plated Aerofoil'),
    'ad': ('Hooded Cowling', 'Hooded Cap'), 'ae': ('Fluted Diffuser', 'Fluted Aerofoil'), 'af': ('Thorned Casing', 'Thorned Cover'),
    'ag': ('Clawed Cowling', 'Clawed Diffuser'), 'ah': ('Plated Rim', ''), 'ai': ('Hooded Rim', ''), 'aj': ('Fluted Rim', ''),
    'ak': ('Thorned Rim', ''), 'am': ('', 'Marrow Cap'), 'an': ('', 'Spur Cap'), 'ao': ('Plated Cowling', ''), 'ap': ('Webbed Casing', ''),
}
FACE_Y = -1.45   # (a room cell's foot under its face's middle height: the reference's room 3 m from its keel, its middle 1.45 m up)

def _cut(d, turn=0, off=(0, 0, 0)):
    return {'pieces': d['pieces'], 'nozzles': [], 'silhouette': d['silhouette'], 'silTol': d['silTol'],
            'turn': turn, 'offset': [round(off[0], 3), round(off[1], 3), round(off[2], 3)]}

def _cuts(d, faces):
    """its cuts on each face: turned and set so its tall end meets the room (bounds: the piece's own, metres)"""
    (xl, yl, zl), (xh, yh, zh) = d['bounds']
    L = -zl   # (its length from its tall end)
    out = {}
    if 'side' in faces: out['side'] = _cut(d, -90, (0, FACE_Y, -(xl + xh) / 2))   # (tall end at the flank, along the ship its middle on the face's)
    if 'top' in faces: out['top'] = _cut(d, 180, ((xl + xh) / 2, 0, -L / 2))       # (tall end aft, its tip toward the bow, its middle over the room's)
    if 'aft' in faces: out['aft'] = _cut(d, 0, (-(xl + xh) / 2, FACE_Y, 0))         # (tall end on the stern, tapering aft)
    return out

MODULES = {}
for style, (fair, cap) in WORDS.items():
    up = style.upper()
    if fair and style + '_n' in MEAS:
        MODULES['hull_' + style] = {'kind': 'structure', 'name': '%s %s' % (fair, up), 'build': 'measured_mount',
                                    'params': _cuts(MEAS[style + '_n'], ('side', 'top', 'aft')), 'variants': [{'id': 'measured'}], 'stats': {'agility': 0.05}}
    if cap and style + '_ne' in MEAS:
        MODULES['hull_%s_cap' % style] = {'kind': 'structure', 'name': '%s %s' % (cap, up), 'build': 'measured_mount',
                                          'params': _cuts(MEAS[style + '_ne'], ('side', 'top')), 'variants': [{'id': 'measured'}], 'stats': {'agility': 0.05}}
    if style + '_netb' in MEAS:
        MODULES['hull_%s_rim' % style] = {'kind': 'structure', 'name': '%s %s' % (fair if fair.endswith('Rim') else fair + ' Rim', up), 'build': 'measured_mount',
                                          'params': _cuts(MEAS[style + '_netb'], ('side', 'top')), 'variants': [{'id': 'measured'}], 'stats': {}}

# where they fit: every room core's sides (not a doorway's), roof and belly; the engine room's stern
_CORES = ('hab_1x1', 'hab_1x2', 'hab_2x2', 'engine_room')
FITS = {k: {'port': ['structure'], 'starboard': ['structure'], 'top': ['structure'], 'belly': ['structure']} for k in _CORES}
for k in ('hab_core', 'hab_core_1x1', 'bay_b'): FITS[k] = {'starboard': ['structure'], 'top': ['structure'], 'belly': ['structure']}
FITS['engine_room']['aft'] = ['structure']

# on the test pad (the rule shipAssembly picks one: tools/playtests/ship_mount_shots.json): styles dressing cockpit d, the
# ring hab and the engine room: a fairing on the room's starboard side, one on its roof, a cap each side of the engine room, a
# tail fairing (the ring hab's doorway on its port side)
def _bench(room_side, roof, engine_side, tail):
    spine = [{'module': 'cockpit_d', 'z': -16}, {'module': 'hab_core', 'z': -8}, {'module': 'engine_room', 'z': 6}]   # (the ring hab: its doorway to port)
    m = [{'module': room_side, 'on': 1, 'face': 'starboard'}, {'module': roof, 'on': 1, 'face': 'top'}]
    m += [{'module': engine_side, 'on': 2, 'face': f} for f in ('port', 'starboard')] + [{'module': tail, 'on': 2, 'face': 'aft'}]
    m += [{'module': 'legs_squat', 'on': i, 'face': 'belly', 'params': {'at': [[2.2, a]], 'ground': -1.1}} for i, a in ((0, 3.5), (1, 3.0), (2, 3.5))]
    return {'spine': spine, 'mounts': m}
SHOWCASES = {
    'showcase_hull_1': _bench('hull_k', 'hull_a', 'hull_e_cap', 'hull_h'),
    'showcase_hull_2': _bench('hull_l', 'hull_s', 'hull_ad_cap', 'hull_j'),
    'showcase_hull_3': _bench('hull_t_rim', 'hull_ab', 'hull_m_cap', 'hull_ap'),
}
