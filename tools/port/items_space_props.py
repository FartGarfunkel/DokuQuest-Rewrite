"""tools/port/items_space_props.py — the space furniture themes and the refiners as low-poly props (used by
tools/port/items_space.py): each piece a list of the low-poly kit's shapes in data/space/props_space.json
(assets/prop_data.h builds them), painted from the game's own pictures — the ship kit's and the DokuQuest Base pack's,
and a few of them recoloured here along the pack's ramps; only lights glow and glass is glass. Four themes (the
references' station, outpost, alien and wreck sets, in our own shapes), twenty pieces each, all used by hand where they
stand: sit in the seats, sleep in the beds (a bed anywhere sets your spawn), open the lockers, crates and trunks, the
lights light, things rest on the tables. Model space as every prop's: one block across, the foot at y -0.5, the back
toward -z, its user at +z."""
import json, math

# ------------------------------------------------------------------ the themes: their paints (a key per role) and their make
THEMES = {
    'st': {'name': 'Station', 'tex': 'st_panel', 'paints': {
        'body': {'tile': 'st_panel'}, 'trim': {'tile': 'sk_skin_dark'}, 'soft': {'tile': 'st_cushion'}, 'top': {'tile': 'sk_skin_light'},
        'accent': {'tile': 'sk_trim_azure'}, 'metal': {'tile': 'sk_metal_light'}, 'screen': {'tile': 'sk_screen_text'}, 'leaf': {'tile': 'moss_block'},
        'pot': {'tile': 'sk_skin_dark'}, 'glow': {'glow': [143, 214, 255]}, 'lamp': {'glow': [236, 240, 244]}, 'glass': {'glass': [170, 220, 240]},
        'crate': {'tile': 'sk_container_teal'}, 'front': {'tile': 'sk_locker_front'}}, 'light': [0.56, 0.84, 1.0]},
    'op': {'name': 'Outpost', 'tex': 'op_olive', 'paints': {
        'body': {'tile': 'op_olive'}, 'trim': {'tile': 'sk_skin_twill'}, 'soft': {'tile': 'op_canvas'}, 'top': {'tile': 'sk_ship_wood'},
        'accent': {'tile': 'sk_hazard_panel'}, 'metal': {'tile': 'sk_metal_dark'}, 'screen': {'tile': 'sk_screen_bars'}, 'leaf': {'tile': 'moss_block'},
        'pot': {'tile': 'sk_container_ochre', 'rect': [2, 2, 6, 14]}, 'glow': {'glow': [255, 180, 92]}, 'lamp': {'glow': [255, 212, 145]},
        'glass': {'glass': [220, 200, 150]}, 'crate': {'tile': 'sk_container_ochre'}, 'front': {'tile': 'op_olive'}}, 'light': [1.0, 0.71, 0.36]},
    'al': {'name': 'Alien', 'tex': 'amethyst_block', 'paints': {
        'body': {'tile': 'amethyst_block'}, 'trim': {'tile': 'al_shell_dark'}, 'soft': {'tile': 'al_moss'}, 'top': {'tile': 'calcite'},
        'accent': {'tile': 'al_teal'}, 'metal': {'tile': 'al_teal'}, 'screen': {'tile': 'crying_obsidian'}, 'leaf': {'tile': 'warped_wart_block'},
        'pot': {'tile': 'obsidian'}, 'glow': {'glow': [186, 120, 255]}, 'lamp': {'glow': [110, 255, 222]}, 'glass': {'glass': [190, 150, 255]},
        'crate': {'tile': 'al_shell_dark'}, 'front': {'tile': 'al_teal'}}, 'light': [0.72, 0.47, 1.0]},
    'dr': {'name': 'Derelict', 'tex': 'dr_rust', 'paints': {
        'body': {'tile': 'dr_rust'}, 'trim': {'tile': 'dr_rust_dark'}, 'soft': {'tile': 'dr_torn'}, 'top': {'tile': 'exposed_copper'},
        'accent': {'tile': 'dr_hazard'}, 'metal': {'tile': 'iron_block'}, 'screen': {'tile': 'sk_burnt_panel'}, 'leaf': {'tile': 'dr_dead'},
        'pot': {'tile': 'dr_rust_dark'}, 'glow': {'glow': [255, 70, 56]}, 'lamp': {'glow': [255, 170, 90]}, 'glass': {'glass': [150, 160, 150]},
        'crate': {'tile': 'dr_rust'}, 'front': {'tile': 'dr_rust_dark'}}, 'light': [1.0, 0.45, 0.3]},
}
# the theme pictures painted here: (name, from (ours or the pack's), colour) along the pack's ramps
PAINTED = [
    ('st_panel', 'ship:sk_skin_light', (226, 230, 236)), ('st_cushion', 'ship:sk_blanket', (46, 140, 150)),
    ('op_olive', 'ship:sk_skin_light', (112, 118, 78)), ('op_canvas', 'ship:sk_mattress', (196, 178, 132)),
    ('al_moss', 'pack:block/moss_block', (60, 170, 150)), ('al_shell_dark', 'pack:block/amethyst_block', (84, 58, 120)), ('al_teal', 'pack:block/amethyst_block', (70, 172, 160)),
    ('dr_rust', 'pack:block/iron_block', (132, 74, 46)), ('dr_rust_dark', 'pack:block/iron_block', (78, 50, 38)), ('dr_torn', 'ship:sk_blanket', (104, 98, 76)),
    ('dr_hazard', 'ship:sk_hazard_panel', (150, 120, 60)), ('dr_dead', 'pack:block/moss_block', (110, 96, 70)),
]


def pictures(d, P):
    from PIL import Image
    import starting_system as SS
    out = {}
    for name, src, col in PAINTED:
        kind, rel = src.split(':')
        im = Image.open(d / 'textures' / 'block' / (rel + '.png')).convert('RGBA') if kind == 'ship' else P.pic(rel)
        if im.size != (32, 32): im = im.resize((32, 32), Image.NEAREST)
        out['block/' + name] = SS.recolour(im, col)
    return out


# ------------------------------------------------------------------ the shapes
def r3(v): return [round(float(x), 4) for x in v]
def box(c, h, p, ch=0.015, e=None, yaw=0, tilt=0, roll=0):
    o = {'box': r3(c), 'h': r3(h), 'ch': ch, 'p': p}
    if e: o['e'] = e
    if yaw: o['yaw'] = yaw
    if tilt: o['tilt'] = tilt
    if roll: o['roll'] = roll
    return o
def pbox(c, h, p, t=None, f=None, yaw=0):
    o = {'pbox': r3(c), 'h': r3(h), 'p': p}
    if t: o['t'] = t
    if f: o['f'] = f
    if yaw: o['yaw'] = yaw
    return o
def shaft(a, b, r0, r1, p, n=6): return {'shaft': r3(a), 'to': r3(b), 'r': [r0, r1], 'p': p, 'n': n}
def ball(c, r, p, rings=4, segs=6): return {'ball': r3(c), 'r': r3(r), 'p': p, 'rings': rings, 'segs': segs}
def ring(c, axis, R, r, p, n=12, sides=5): return {'ring': r3(c), 'axis': r3(axis), 'R': R, 'r': r, 'p': p, 'n': n, 'sides': sides}


def rot(v, yaw=0, tilt=0, roll=0):   # as assets/prop_data.cpp frame(): about z, then x, then y (degrees)
    x, y, z = v
    r = math.radians(roll); x, y = x * math.cos(r) - y * math.sin(r), x * math.sin(r) + y * math.cos(r)
    t = math.radians(tilt); y, z = y * math.cos(t) - z * math.sin(t), y * math.sin(t) + z * math.cos(t)
    a = math.radians(yaw); x, z = x * math.cos(a) + z * math.sin(a), -x * math.sin(a) + z * math.cos(a)
    return (x, y, z)


def bounds(ops):
    lo, hi = [9.0] * 3, [-9.0] * 3
    def pt(q):
        for i in range(3): lo[i] = min(lo[i], q[i]); hi[i] = max(hi[i], q[i])
    def grow(c, h):
        pt([c[i] - h[i] for i in range(3)]); pt([c[i] + h[i] for i in range(3)])
    for o in ops:
        if 'box' in o or 'pbox' in o:
            c = o.get('box', o.get('pbox')); h = o['h']
            for sx in (-1, 1):
                for sy in (-1, 1):
                    for sz in (-1, 1):
                        q = rot((sx * h[0], sy * h[1], sz * h[2]), o.get('yaw', 0), o.get('tilt', 0), o.get('roll', 0))
                        pt([c[i] + q[i] for i in range(3)])
        elif 'shaft' in o:   # (round its axis: out across it by its radius at each end)
            a, b = o['shaft'], o['to']; dv = [b[i] - a[i] for i in range(3)]; L = math.sqrt(sum(x * x for x in dv)) or 1
            for end, r in ((a, o['r'][0]), (b, o['r'][1])): grow(end, [r * math.sqrt(max(0.0, 1 - (dv[i] / L) ** 2)) for i in range(3)])
        elif 'ball' in o: grow(o['ball'], o['r'])
        elif 'ring' in o:
            ax = o['axis']; L = math.sqrt(sum(x * x for x in ax)) or 1
            grow(o['ring'], [(o['R'] + o['r']) * math.sqrt(max(0.0, 1 - (ax[i] / L) ** 2)) + o['r'] for i in range(3)])
    return lo, hi


# ------------------------------------------------------------------ the pieces, by family (t: the theme's key)
def legs4(t, x, z, y0, y1, w=0.03, p='metal'):
    return [box((sx * x, (y0 + y1) / 2, sz * z), (w, (y1 - y0) / 2, w), p, 0.008) for sx in (-1, 1) for sz in (-1, 1)]


def chair(t):
    if t == 'st':
        return [shaft((0, -0.5, 0), (0, -0.46, 0), 0.22, 0.2, 'trim', 8), shaft((0, -0.46, 0), (0, -0.17, 0), 0.05, 0.05, 'metal', 6),
                box((0, -0.18, 0.02), (0.31, 0.02, 0.29), 'body', 0.01), box((0, -0.12, 0.02), (0.29, 0.045, 0.27), 'soft', 0.035),
                box((0, 0.2, -0.29), (0.29, 0.31, 0.025), 'body', 0.012, tilt=-8), box((0, 0.2, -0.25), (0.26, 0.28, 0.03), 'soft', 0.03, tilt=-8),
                box((-0.31, -0.02, 0.0), (0.025, 0.02, 0.2), 'trim'), box((0.31, -0.02, 0.0), (0.025, 0.02, 0.2), 'trim'),
                box((0, 0.47, -0.33), (0.2, 0.008, 0.012), 'glow', 0.003, tilt=-8)]
    if t == 'op':
        return legs4(t, 0.24, 0.22, -0.5, -0.16) + [
                box((0, -0.15, 0), (0.29, 0.025, 0.27), 'top', 0.01), box((0, -0.11, 0.01), (0.25, 0.015, 0.23), 'soft', 0.01),
                box((-0.24, 0.12, -0.24), (0.03, 0.25, 0.03), 'metal', 0.008), box((0.24, 0.12, -0.24), (0.03, 0.25, 0.03), 'metal', 0.008),
                box((0, 0.2, -0.245), (0.21, 0.15, 0.012), 'soft', 0.004), box((0, 0.36, -0.24), (0.27, 0.025, 0.03), 'top', 0.008),
                box((0, -0.32, 0), (0.24, 0.015, 0.015), 'metal', 0.004)]
    if t == 'al':
        return [ball((0, -0.45, 0), (0.22, 0.06, 0.22), 'trim', 3, 8), shaft((0, -0.42, 0), (0, -0.16, 0.02), 0.07, 0.04, 'body', 6),
                ball((0, -0.11, 0.02), (0.3, 0.07, 0.28), 'soft', 3, 8), box((0, 0.18, -0.24), (0.24, 0.3, 0.04), 'body', 0.06, tilt=-12),
                box((0, 0.18, -0.195), (0.02, 0.25, 0.006), 'glow', 0.002, tilt=-12),
                box((-0.27, 0.05, -0.12), (0.03, 0.18, 0.08), 'accent', 0.02, roll=14), box((0.27, 0.05, -0.12), (0.03, 0.18, 0.08), 'accent', 0.02, roll=-14)]
    return [shaft((0, -0.5, 0), (0, -0.46, 0), 0.22, 0.2, 'trim', 8), shaft((0, -0.46, 0), (0, -0.18, 0), 0.05, 0.05, 'metal', 6),
            box((0, -0.17, 0.02), (0.31, 0.02, 0.29), 'body', 0.01, roll=6), box((0.03, -0.11, 0.04), (0.24, 0.04, 0.22), 'soft', 0.03, roll=6),
            box((0.05, 0.08, -0.3), (0.29, 0.2, 0.025), 'body', 0.012, tilt=-24, roll=9), box((-0.31, -0.06, 0.0), (0.025, 0.02, 0.2), 'trim', roll=-20)]


def stool(t):
    pad = {'st': 'soft', 'op': 'soft', 'al': 'soft', 'dr': 'soft'}[t]
    if t == 'op':
        return legs4(t, 0.17, 0.17, -0.5, 0.06, 0.025) + [box((0, 0.09, 0), (0.22, 0.035, 0.22), 'top', 0.012), box((0, -0.25, 0), (0.17, 0.015, 0.17), 'metal', 0.005)]
    if t == 'al':
        return [ball((0, -0.44, 0), (0.18, 0.06, 0.18), 'trim', 3, 8), shaft((0, -0.42, 0), (0, 0.05, 0), 0.05, 0.08, 'body', 6), ball((0, 0.09, 0), (0.22, 0.05, 0.22), pad, 3, 8),
                ring((0, -0.1, 0), (0, 1, 0), 0.08, 0.012, 'glow', 10, 4)]
    tilt = 7 if t == 'dr' else 0
    return [shaft((0, -0.5, 0), (0, -0.46, 0), 0.18, 0.17, 'trim', 8), shaft((0, -0.46, 0), (0, 0.04, 0), 0.04, 0.04, 'metal', 6),
            shaft((0, -0.25, 0), (0, -0.23, 0), 0.13, 0.13, 'metal', 8), box((0, 0.08, 0), (0.21, 0.045, 0.21), pad, 0.04, roll=tilt)]


def sofa(t):
    if t == 'op':
        return [box((0, -0.34, 0.02), (0.48, 0.16, 0.3), 'top', 0.012), box((0, -0.16, 0.04), (0.44, 0.04, 0.26), 'soft', 0.03),
                box((0, 0.05, -0.27), (0.48, 0.2, 0.05), 'top', 0.012), box((0, 0.06, -0.22), (0.42, 0.16, 0.025), 'soft', 0.02),
                box((-0.46, -0.1, 0.02), (0.035, 0.1, 0.28), 'metal'), box((0.46, -0.1, 0.02), (0.035, 0.1, 0.28), 'metal')]
    if t == 'al':
        return [box((0, -0.36, 0.02), (0.46, 0.14, 0.3), 'body', 0.08), ball((0, -0.17, 0.04), (0.44, 0.06, 0.27), 'soft', 3, 8),
                box((0, 0.05, -0.26), (0.46, 0.24, 0.06), 'body', 0.08, tilt=-10), box((0, 0.05, -0.2), (0.4, 0.004, 0.006), 'glow', 0.001),
                ball((-0.42, -0.08, 0.02), (0.07, 0.1, 0.26), 'accent', 3, 6), ball((0.42, -0.08, 0.02), (0.07, 0.1, 0.26), 'accent', 3, 6)]
    rr = 8 if t == 'dr' else 0
    return [box((0, -0.43, 0.02), (0.46, 0.07, 0.3), 'trim', 0.012), box((0, -0.3, 0.02), (0.48, 0.07, 0.31), 'body', 0.015),
            box((-0.06 if rr else 0, -0.18, 0.04), (0.42 if not rr else 0.3, 0.05, 0.26), 'soft', 0.04, roll=-rr / 2),
            box((0, 0.04, -0.27), (0.48, 0.22, 0.04), 'body', 0.015, tilt=-6), box((0, 0.05, -0.22), (0.43, 0.18, 0.03), 'soft', 0.03, tilt=-6 - rr),
            box((-0.46, -0.13, 0.02), (0.04, 0.1, 0.28), 'body'), box((0.46, -0.13, 0.02), (0.04, 0.1, 0.28), 'body')] + \
           ([] if rr else [box((0, 0.27, -0.3), (0.42, 0.008, 0.01), 'glow', 0.002)])


def table(t):
    if t == 'op':
        return legs4(t, 0.4, 0.4, -0.5, 0.06, 0.035, 'metal') + [box((0, 0.1, 0), (0.5, 0.035, 0.5), 'top', 0.01),
                box((0, -0.3, 0.4), (0.38, 0.015, 0.015), 'metal'), box((0, -0.3, -0.4), (0.38, 0.015, 0.015), 'metal')]
    if t == 'al':
        return [ball((0, -0.45, 0), (0.24, 0.06, 0.24), 'trim', 3, 8), shaft((0, -0.42, 0), (0, 0.05, 0), 0.1, 0.06, 'body', 8),
                ball((0, 0.11, 0), (0.48, 0.04, 0.48), 'top', 3, 10), ring((0, 0.11, 0), (0, 1, 0), 0.44, 0.015, 'glow', 16, 4)]
    if t == 'dr':
        return [shaft((-0.36, -0.5, -0.36), (-0.36, 0.06, -0.36), 0.035, 0.035, 'trim'), shaft((0.36, -0.5, -0.36), (0.36, 0.06, -0.36), 0.035, 0.035, 'trim'),
                shaft((-0.36, -0.5, 0.36), (-0.36, 0.06, 0.36), 0.035, 0.035, 'trim'), box((0.33, -0.36, 0.33), (0.12, 0.14, 0.12), 'body', 0.01),
                box((0, 0.1, 0), (0.48, 0.03, 0.48), 'top', 0.008, roll=3), box((0.1, 0.14, -0.1), (0.18, 0.006, 0.12), 'trim', 0.002, yaw=20)]
    return [shaft((0, -0.5, 0), (0, -0.46, 0), 0.3, 0.28, 'trim', 8), shaft((0, -0.46, 0), (0, 0.06, 0), 0.07, 0.07, 'metal', 8),
            box((0, 0.1, 0), (0.49, 0.035, 0.49), 'top', 0.012), box((0, 0.06, 0), (0.46, 0.01, 0.46), 'body', 0.004),
            box((0, 0.072, 0.49), (0.4, 0.006, 0.004), 'glow', 0.001)]


def desk(t):
    lean = {'st': 0, 'op': 0, 'al': 0, 'dr': 4}[t]
    ops = [pbox((-0.3, -0.18, -0.05), (0.18, 0.32, 0.38), 'body', 'top', 'front'), box((0.0, 0.17, -0.05), (0.5, 0.03, 0.42), 'top', 0.01, roll=lean)]
    if t == 'al': ops = [ball((-0.3, -0.2, -0.05), (0.18, 0.3, 0.34), 'body', 4, 8), box((0.0, 0.17, -0.05), (0.5, 0.04, 0.42), 'top', 0.04),
                         box((0.38, -0.17, -0.05), (0.06, 0.3, 0.3), 'accent', 0.04), box((0.0, 0.215, 0.33), (0.4, 0.004, 0.006), 'glow', 0.001)]
    elif t == 'op': ops += [box((0.42, -0.17, 0.2), (0.03, 0.31, 0.03), 'metal'), box((0.42, -0.17, -0.3), (0.03, 0.31, 0.03), 'metal'),
                            box((-0.3, -0.05, 0.335), (0.12, 0.012, 0.01), 'accent')]
    else: ops += [box((0.42, -0.17, -0.05), (0.04, 0.31, 0.36), 'trim', 0.01, roll=lean), box((-0.3, 0.0, 0.335), (0.08, 0.008, 0.006), 'glow', 0.002)]
    return ops


def bed_halves(t):
    """foot and head halves (each its own cell; the head toward -z of the foot) and the whole as one (for the item)"""
    soft, body, trim = 'soft', 'body', 'trim'
    if t == 'al':
        foot = [box((0, -0.38, 0.0), (0.44, 0.12, 0.5), body, 0.06), box((0, -0.2, 0.0), (0.4, 0.05, 0.5), soft, 0.04), ball((0, -0.32, 0.44), (0.46, 0.18, 0.06), 'accent', 3, 8),
                box((0, -0.36, 0.0), (0.45, 0.006, 0.4), 'glow', 0.001)]
        head = [box((0, -0.38, 0.0), (0.44, 0.12, 0.5), body, 0.06), box((0, -0.2, 0.06), (0.4, 0.05, 0.44), soft, 0.04), ball((0, -0.12, -0.2), (0.24, 0.05, 0.1), 'top', 3, 6),
                box((0, 0.0, -0.45), (0.46, 0.42, 0.05), 'accent', 0.08), box((0, 0.1, -0.395), (0.3, 0.006, 0.006), 'glow', 0.001)]
    elif t == 'op':
        foot = [box((0, -0.32, 0.0), (0.45, 0.06, 0.5), 'top', 0.01), box((0, -0.22, 0.0), (0.42, 0.045, 0.5), soft, 0.03),
                box((-0.44, -0.42, 0.44), (0.035, 0.08, 0.035), 'metal'), box((0.44, -0.42, 0.44), (0.035, 0.08, 0.035), 'metal'),
                box((0, -0.16, 0.25), (0.43, 0.025, 0.18), 'accent', 0.01), box((0, -0.2, 0.47), (0.46, 0.1, 0.025), 'top', 0.008)]
        head = [box((0, -0.32, 0.0), (0.45, 0.06, 0.5), 'top', 0.01), box((0, -0.22, 0.0), (0.42, 0.045, 0.5), soft, 0.03),
                box((-0.44, -0.42, -0.44), (0.035, 0.08, 0.035), 'metal'), box((0.44, -0.42, -0.44), (0.035, 0.08, 0.035), 'metal'),
                box((0, -0.14, -0.3), (0.26, 0.04, 0.12), 'top', 0.03), box((0, -0.05, -0.47), (0.46, 0.25, 0.025), 'top', 0.008)]
    else:
        dr = t == 'dr'
        foot = [box((0, -0.38, 0.0), (0.46, 0.12, 0.5), body, 0.015), box((0, -0.22, 0.0), (0.42, 0.05, 0.5), soft, 0.035, roll=3 if dr else 0),
                box((0, -0.16, 0.24), (0.43, 0.03, 0.2), 'trim' if dr else 'accent', 0.02), box((0, -0.27, 0.48), (0.47, 0.17, 0.02), body, 0.01)]
        head = [box((0, -0.38, 0.0), (0.46, 0.12, 0.5), body, 0.015), box((0, -0.22, 0.04), (0.42, 0.05, 0.46), soft, 0.035, roll=3 if dr else 0),
                box((0, -0.13, -0.3), (0.26, 0.04, 0.12), 'top', 0.03), box((0, 0.0, -0.42 if dr else -0.47), (0.47, 0.42, 0.03), body, 0.012, tilt=-8 if dr else 0)]
        if not dr: head.append(box((0, 0.3, -0.435), (0.12, 0.03, 0.006), 'lamp', 0.002))
    def moved(ops, dz):   # the half moved into the whole bed's frame (z: head at -0.5, foot at +0.5) and halved
        out = []
        for o in ops:
            o = json.loads(json.dumps(o))
            for k in ('box', 'pbox', 'shaft', 'to', 'ball', 'ring'):
                if k in o: o[k] = r3([o[k][0] * 0.5, -0.5 + (o[k][1] + 0.5) * 0.5, (o[k][2] + dz) * 0.5])
            for k in ('h', 'r'):
                if k in o and isinstance(o[k], list) and len(o[k]) == 3: o[k] = r3([x * 0.5 for x in o[k]])
            if 'shaft' in o: o['r'] = [x * 0.5 for x in o['r']]
            if 'ring' in o: o['R'] *= 0.5; o['r'] *= 0.5
            if 'ch' in o: o['ch'] *= 0.5
            out.append(o)
        return out
    return foot, head, moved(head, -0.5) + moved(foot, 0.5)


def locker(t):
    """a store with two doors (as the kit locker: its body x +-0.46, its back z -0.46, its doors at z 0.34, its top at 0.44)"""
    front = 'front'
    ops = [pbox((0, -0.03, -0.06), (0.46, 0.47, 0.4), 'body', 'trim', front), box((0, 0.47, -0.06), (0.47, 0.03, 0.41), 'trim', 0.01),
           box((-0.06, -0.03, 0.35), (0.012, 0.12, 0.012), 'metal', 0.004), box((0.06, -0.03, 0.35), (0.012, 0.12, 0.012), 'metal', 0.004)]
    if t == 'st': ops.append(box((0, 0.38, 0.345), (0.3, 0.008, 0.004), 'glow', 0.001))
    if t == 'op': ops += [box((0, -0.45, 0.345), (0.44, 0.03, 0.004), 'accent', 0.001), box((0, 0.3, 0.345), (0.2, 0.06, 0.004), 'accent', 0.001)]
    if t == 'al': ops += [box((0, 0.2, 0.345), (0.04, 0.2, 0.004), 'glow', 0.001), ball((0, 0.47, -0.06), (0.3, 0.05, 0.3), 'accent', 3, 8)]
    if t == 'dr': ops += [box((0.25, -0.38, 0.35), (0.12, 0.06, 0.006), 'top', 0.002, roll=-12)]
    return ops


def crate(t):
    """a store with a lid (its tray under the seam at 0.22, as the cargo crate's)"""
    if t == 'al':
        return [pbox((0, -0.16, 0), (0.44, 0.34, 0.44), 'crate', 'accent', 'crate'), ball((0, 0.22, 0), (0.42, 0.08, 0.42), 'body', 3, 8),
                box((0, -0.16, 0.445), (0.03, 0.28, 0.004), 'glow', 0.001), box((0, 0.31, 0), (0.06, 0.02, 0.06), 'glow', 0.004)]
    ops = [pbox((0, -0.15, 0), (0.44, 0.35, 0.44), 'crate', 'trim', 'crate'), box((0, 0.26, 0), (0.45, 0.04, 0.45), 'trim', 0.012)]
    for sx in (-1, 1):
        for sz in (-1, 1): ops.append(box((sx * 0.42, -0.15, sz * 0.42), (0.04, 0.36, 0.04), 'metal', 0.008))
    if t == 'st': ops.append(box((0, 0.0, 0.445), (0.12, 0.012, 0.004), 'glow', 0.001))
    if t == 'op': ops.append(box((0, -0.15, 0.448), (0.3, 0.05, 0.004), 'accent', 0.001))
    if t == 'dr': ops.append(box((0.3, 0.31, 0.2), (0.12, 0.02, 0.1), 'body', 0.005, yaw=30))
    return ops


def trunk(t):
    """a long low store with a lid (its tray under the seam at 0.0)"""
    if t == 'al':
        return [ball((0, -0.28, 0), (0.46, 0.22, 0.34), 'body', 4, 10), box((0, 0.04, 0), (0.42, 0.08, 0.3), 'accent', 0.06),
                box((0, -0.15, 0.335), (0.25, 0.006, 0.004), 'glow', 0.001)]
    ops = [pbox((0, -0.27, 0), (0.46, 0.23, 0.32), 'crate', 'trim', 'crate'), box((0, 0.03, 0), (0.47, 0.06, 0.33), 'trim', 0.02),
           box((-0.3, -0.27, 0.325), (0.04, 0.2, 0.006), 'metal', 0.002), box((0.3, -0.27, 0.325), (0.04, 0.2, 0.006), 'metal', 0.002),
           box((0, -0.06, 0.33), (0.05, 0.04, 0.01), 'metal', 0.004)]
    if t == 'dr': ops.append(box((-0.2, 0.1, -0.1), (0.15, 0.015, 0.12), 'body', 0.004, yaw=-25))
    return ops


def shelf(t):
    """open shelves on the wall, their things on them"""
    ops = [pbox((0, 0.0, -0.43), (0.46, 0.46, 0.04), 'trim', 'trim'), box((-0.44, 0.0, -0.3), (0.025, 0.46, 0.16), 'body', 0.006),
           box((0.44, 0.0, -0.3), (0.025, 0.46, 0.16), 'body', 0.006)]
    for y in (-0.3, 0.05, 0.4): ops.append(box((0, y, -0.3), (0.43, 0.018, 0.16), 'top', 0.005))
    ops += [pbox((-0.22, -0.2, -0.32), (0.1, 0.08, 0.1), 'crate'), pbox((0.18, -0.21, -0.3), (0.14, 0.07, 0.11), 'body'),
            shaft((0.0, 0.07, -0.3), (0.0, 0.2, -0.3), 0.05, 0.05, 'metal', 6), pbox((-0.25, 0.14, -0.3), (0.08, 0.07, 0.08), 'accent')]
    if t == 'dr': ops[3] = box((0, 0.02, -0.3), (0.43, 0.018, 0.16), 'top', 0.005, roll=-9)
    if t == 'al': ops.append(ball((0.25, 0.48, -0.3), (0.07, 0.06, 0.07), 'glow', 3, 6))
    return ops


def ceiling_light(t):
    if t == 'al':
        return [shaft((0, 0.5, 0), (0, 0.25, 0), 0.02, 0.02, 'trim', 5), ball((0, 0.12, 0), (0.16, 0.14, 0.16), 'lamp', 4, 8),
                ring((0, 0.12, 0), (0, 1, 0), 0.19, 0.02, 'accent', 12, 4), ring((0, 0.12, 0), (1, 0, 0), 0.2, 0.015, 'body', 12, 4)]
    if t == 'op':
        return [shaft((0, 0.5, 0), (0, 0.28, 0), 0.015, 0.015, 'metal', 4), shaft((0, 0.28, 0), (0, 0.16, 0), 0.06, 0.24, 'body', 8),
                ball((0, 0.15, 0), (0.12, 0.06, 0.12), 'lamp', 3, 8), box((0, 0.3, 0), (0.05, 0.02, 0.05), 'metal')]
    if t == 'dr':
        return [shaft((0.0, 0.5, 0), (0.08, 0.12, 0.05), 0.012, 0.012, 'trim', 4), box((0.1, 0.06, 0.06), (0.24, 0.025, 0.08), 'body', 0.008, roll=22),
                box((0.1, 0.035, 0.06), (0.2, 0.006, 0.05), 'lamp', 0.002, roll=22)]
    return [box((0, 0.47, 0), (0.3, 0.03, 0.3), 'trim', 0.01), box((0, 0.42, 0), (0.26, 0.02, 0.26), 'body', 0.01),
            box((0, 0.395, 0), (0.22, 0.006, 0.22), 'lamp', 0.002)]


def wall_lamp(t):
    if t == 'al':
        return [ball((0, 0.05, -0.44), (0.12, 0.2, 0.06), 'body', 3, 8), ball((0, 0.08, -0.38), (0.06, 0.1, 0.05), 'lamp', 3, 6),
                ring((0, 0.06, -0.4), (0, 0, 1), 0.13, 0.012, 'accent', 12, 4)]
    if t == 'op':
        return [box((0, 0.0, -0.45), (0.09, 0.14, 0.04), 'metal', 0.01), shaft((0, 0.05, -0.41), (0, 0.05, -0.25), 0.03, 0.09, 'body', 8),
                ball((0, 0.05, -0.27), (0.07, 0.07, 0.03), 'lamp', 3, 8), shaft((0, -0.06, -0.41), (0, 0.02, -0.3), 0.012, 0.012, 'metal', 4)]
    if t == 'dr':
        return [box((0, 0.0, -0.45), (0.12, 0.08, 0.04), 'body', 0.01), box((0.0, -0.04, -0.4), (0.1, 0.03, 0.03), 'trim', 0.008, roll=18),
                box((0.0, -0.06, -0.37), (0.06, 0.012, 0.006), 'glow', 0.002, roll=18)]
    return [box((0, 0.0, -0.45), (0.16, 0.12, 0.04), 'body', 0.015), box((0, 0.0, -0.405), (0.12, 0.08, 0.008), 'lamp', 0.003),
            box((0, -0.13, -0.43), (0.14, 0.01, 0.06), 'trim', 0.004)]


def floor_lamp(t):
    if t == 'al':
        return [ball((0, -0.46, 0), (0.18, 0.05, 0.18), 'trim', 3, 8), shaft((0, -0.44, 0), (0.05, 0.25, 0), 0.04, 0.025, 'body', 6),
                shaft((0.05, 0.25, 0), (-0.05, 0.45, 0), 0.025, 0.02, 'body', 6), ball((-0.05, 0.47, 0), (0.1, 0.09, 0.1), 'lamp', 4, 8)]
    if t == 'op':
        return [box((0, -0.47, 0), (0.18, 0.03, 0.18), 'metal', 0.01)] + [shaft((0, -0.45, 0), (sx * 0.18, -0.5, sz * 0.18), 0.015, 0.015, 'metal', 4) for sx, sz in ((1, 1), (-1, 1), (1, -1), (-1, -1))] + \
               [shaft((0, -0.45, 0), (0, 0.3, 0), 0.025, 0.025, 'metal', 6), shaft((0, 0.3, 0), (0, 0.48, 0), 0.08, 0.16, 'body', 8), ball((0, 0.33, 0), (0.07, 0.05, 0.07), 'lamp', 3, 6)]
    tilt = 14 if t == 'dr' else 0
    return [shaft((0, -0.5, 0), (0, -0.46, 0), 0.16, 0.15, 'trim', 8), box((0, 0.0, 0), (0.025, 0.46, 0.025), 'metal', 0.008, roll=tilt),
            box((0.1 if tilt else 0, 0.4, 0), (0.12, 0.08, 0.12), 'body', 0.03, roll=tilt), box((0.1 if tilt else 0, 0.31, 0), (0.09, 0.006, 0.09), 'lamp', 0.002, roll=tilt)]


def console(t):
    if t == 'al':
        return [ball((0, -0.3, -0.05), (0.32, 0.2, 0.3), 'body', 4, 8), box((0, 0.02, 0.05), (0.32, 0.03, 0.22), 'top', 0.03, tilt=20),
                box((0, 0.045, 0.06), (0.26, 0.004, 0.16), 'screen', 0.001, tilt=20), ball((0, 0.3, -0.25), (0.22, 0.16, 0.04), 'glass', 3, 8),
                box((0, 0.3, -0.22), (0.15, 0.08, 0.004), 'glow', 0.001)]
    ops = [pbox((0, -0.22, -0.1), (0.44, 0.28, 0.32), 'body', 'top', 'front'), box((0, 0.1, 0.05), (0.44, 0.03, 0.24), 'trim', 0.01, tilt=18),
           box((0, 0.125, 0.06), (0.36, 0.004, 0.16), 'screen', 0.001, tilt=18), box((0, 0.3, -0.33), (0.4, 0.2, 0.03), 'trim', 0.01),
           box((0, 0.3, -0.295), (0.36, 0.16, 0.004), 'screen', 0.001)]
    if t == 'st': ops += [box((0, 0.13, 0.29), (0.3, 0.004, 0.006), 'glow', 0.001)]
    if t == 'op': ops += [box((0, -0.22, 0.225), (0.4, 0.03, 0.004), 'accent', 0.001), box((0.3, 0.14, 0.1), (0.03, 0.03, 0.03), 'glow', 0.008)]
    if t == 'dr': ops[3] = box((0.05, 0.25, -0.3), (0.4, 0.2, 0.03), 'trim', 0.01, tilt=-30, roll=8); ops[4] = box((0.12, 0.13, 0.25), (0.06, 0.01, 0.006), 'glow', 0.002)
    return ops


def wall_screen(t):
    if t == 'al':
        return [ball((0, 0.05, -0.46), (0.38, 0.3, 0.04), 'trim', 3, 10), ball((0, 0.05, -0.42), (0.3, 0.22, 0.02), 'screen', 3, 10), ring((0, 0.05, -0.43), (0, 0, 1), 0.33, 0.015, 'glow', 16, 4)]
    ops = [pbox((0, 0.05, -0.45), (0.44, 0.3, 0.04), 'trim', 'trim'), box((0, 0.05, -0.408), (0.38, 0.24, 0.004), 'screen', 0.001)]
    if t == 'st': ops.append(box((0, -0.27, -0.42), (0.3, 0.006, 0.01), 'glow', 0.002))
    if t == 'op': ops.append(box((0, 0.37, -0.43), (0.42, 0.025, 0.02), 'accent', 0.004))
    if t == 'dr': ops[1] = box((0.06, 0.02, -0.408), (0.3, 0.2, 0.004), 'screen', 0.001, roll=4); ops.append(box((-0.3, -0.2, -0.4), (0.05, 0.01, 0.006), 'glow', 0.002))
    return ops


def plant(t):
    if t == 'al':
        return [ball((0, -0.4, 0), (0.24, 0.1, 0.24), 'pot', 3, 8)] + [shaft((0, -0.32, 0), (math.cos(a) * 0.2, 0.15 + 0.1 * (i % 2), math.sin(a) * 0.2), 0.04, 0.012, 'leaf', 5)
                for i, a in enumerate([0.3 + k * 2.1 for k in range(3)])] + [ball((0, 0.05, 0), (0.08, 0.1, 0.08), 'lamp', 3, 6)]
    if t == 'dr':
        return [shaft((0, -0.5, 0), (0, -0.2, 0), 0.18, 0.21, 'pot', 8), shaft((0, -0.22, 0), (0, -0.2, 0), 0.19, 0.19, 'trim', 8),
                shaft((0, -0.2, 0), (0.08, 0.2, 0.03), 0.02, 0.008, 'leaf', 4), shaft((0, -0.2, 0), (-0.1, 0.1, -0.05), 0.02, 0.008, 'leaf', 4)]
    pot = shaft((0, -0.5, 0), (0, -0.18, 0), 0.17, 0.22, 'pot', 8)
    ops = [pot, shaft((0, -0.2, 0), (0, -0.18, 0), 0.2, 0.2, 'trim', 8)]
    for i in range(5):
        a = i * 1.257
        ops.append(ball((math.cos(a) * 0.12, -0.02 + 0.06 * (i % 2), math.sin(a) * 0.12), (0.13, 0.11, 0.13), 'leaf', 3, 6))
    ops.append(ball((0, 0.14, 0), (0.12, 0.12, 0.12), 'leaf', 3, 6))
    if t == 'op': ops[0] = pbox((0, -0.35, 0), (0.2, 0.15, 0.2), 'pot', 'trim')
    return ops


def rug(t):
    if t == 'al':
        return [ball((0, -0.49, 0), (0.48, 0.012, 0.48), 'soft', 2, 12), ring((0, -0.48, 0), (0, 1, 0), 0.38, 0.01, 'glow', 16, 4)]
    ops = [box((0, -0.49, 0), (0.48, 0.01, 0.48), 'soft', 0.004), box((0, -0.478, 0), (0.4, 0.004, 0.4), 'trim' if t != 'op' else 'accent', 0.001)]
    if t == 'dr': ops[1] = box((0.1, -0.478, 0.05), (0.2, 0.004, 0.3), 'trim', 0.001, yaw=20)
    return ops


def sign(t):
    if t == 'al':
        return [box((0, 0.1, -0.46), (0.36, 0.26, 0.035), 'body', 0.05)] + [box((-0.2 + 0.13 * i, 0.1 + 0.08 * ((i * 7) % 3 - 1), -0.42), (0.04, 0.09, 0.004), 'glow', 0.001, roll=20 * (i % 2)) for i in range(4)]
    ops = [pbox((0, 0.1, -0.46), (0.44, 0.18, 0.035), 'trim', 'trim'), box((0, 0.1, -0.42), (0.38, 0.12, 0.004), 'accent' if t == 'op' else 'body', 0.001)]
    for i in range(4): ops.append(box((-0.24 + 0.16 * i, 0.1, -0.414), (0.05, 0.06, 0.003), 'glow', 0.001))
    if t == 'dr': ops = [box((0.03, 0.05, -0.45), (0.42, 0.17, 0.03), 'trim', 0.01, roll=-11), box((-0.1, 0.07, -0.415), (0.05, 0.06, 0.003), 'glow', 0.001, roll=-11)]
    return ops


def special_a(t):
    """the theme's machine: a vending machine, a generator, an obelisk, a broken reactor"""
    if t == 'st':
        return [pbox((0, -0.02, -0.08), (0.44, 0.48, 0.38), 'body', 'trim'), box((-0.08, 0.05, 0.305), (0.3, 0.38, 0.006), 'glass', 0.002),
                box((-0.08, 0.05, 0.3), (0.28, 0.36, 0.004), 'screen', 0.001), box((0.33, 0.15, 0.305), (0.07, 0.1, 0.006), 'glow', 0.002),
                box((0.33, -0.3, 0.31), (0.06, 0.05, 0.01), 'trim', 0.004), box((0, -0.43, 0.31), (0.38, 0.04, 0.01), 'trim', 0.004)]
    if t == 'op':
        return [box((0, -0.45, 0), (0.46, 0.05, 0.36), 'metal', 0.01), pbox((0, -0.15, 0), (0.38, 0.25, 0.3), 'body', 'trim'),
                shaft((-0.42, -0.15, -0.1), (0.42, -0.15, -0.1), 0.13, 0.13, 'crate', 10), shaft((0.2, 0.1, -0.1), (0.2, 0.4, -0.1), 0.04, 0.04, 'metal', 6),
                box((-0.15, -0.05, 0.305), (0.08, 0.05, 0.006), 'glow', 0.002), box((0.1, -0.15, 0.305), (0.2, 0.06, 0.006), 'accent', 0.002)]
    if t == 'al':
        return [box((0, -0.44, 0), (0.3, 0.06, 0.3), 'trim', 0.03), box((0, 0.02, 0), (0.16, 0.42, 0.16), 'body', 0.06, yaw=45),
                box((0, 0.02, 0), (0.17, 0.006, 0.17), 'glow', 0.001, yaw=45), box((0, 0.25, 0), (0.12, 0.006, 0.12), 'glow', 0.001, yaw=45),
                ball((0, 0.47, 0), (0.07, 0.03, 0.07), 'lamp', 3, 6), ring((0, -0.2, 0), (0, 1, 0), 0.25, 0.015, 'accent', 14, 4)]
    return [box((0, -0.44, 0), (0.44, 0.06, 0.44), 'trim', 0.01), shaft((0, -0.38, 0), (0, 0.3, 0), 0.32, 0.3, 'body', 10),
            shaft((0, 0.3, 0), (0, 0.42, 0), 0.22, 0.12, 'trim', 10), box((0.0, -0.05, 0.31), (0.1, 0.18, 0.01), 'glow', 0.002),
            box((0.25, 0.35, 0.2), (0.2, 0.03, 0.05), 'metal', 0.01, yaw=35, roll=25), box((-0.3, -0.2, 0.3), (0.12, 0.08, 0.012), 'top', 0.004, roll=30)]


def special_b(t):
    """the theme's second piece: a holo pedestal, a water tank, an orb brazier, a sparking panel"""
    if t == 'st':
        return [shaft((0, -0.5, 0), (0, -0.3, 0), 0.24, 0.2, 'body', 10), shaft((0, -0.3, 0), (0, -0.28, 0), 0.18, 0.18, 'glow', 10),
                ball((0, 0.05, 0), (0.18, 0.18, 0.18), 'glass', 4, 8), ring((0, 0.05, 0), (0, 1, 0), 0.22, 0.01, 'glow', 14, 4),
                ring((0, 0.05, 0), (1, 0, 0.4), 0.2, 0.008, 'glow', 14, 4)]
    if t == 'op':
        return [shaft((0, -0.5, 0), (0, 0.3, 0), 0.34, 0.34, 'body', 12), shaft((0, 0.3, 0), (0, 0.4, 0), 0.34, 0.2, 'trim', 12),
                shaft((0, -0.2, 0.3), (0, -0.2, 0.42), 0.04, 0.04, 'metal', 6), box((0, -0.2, 0.44), (0.07, 0.01, 0.01), 'accent', 0.003),
                shaft((0, -0.05, 0), (0, 0.05, 0), 0.345, 0.345, 'accent', 12)]
    if t == 'al':
        return [shaft((0, -0.5, 0), (0, -0.4, 0), 0.24, 0.2, 'trim', 8)] + [shaft((0, -0.4, 0), (math.cos(a) * 0.2, 0.05, math.sin(a) * 0.2), 0.04, 0.025, 'body', 5) for a in (0.0, 2.094, 4.189)] + \
               [ball((0, 0.12, 0), (0.15, 0.15, 0.15), 'lamp', 4, 8), ring((0, 0.12, 0), (0, 1, 0), 0.22, 0.02, 'accent', 14, 4)]
    return [pbox((0, -0.08, -0.38), (0.42, 0.42, 0.1), 'trim', 'trim'), box((0.04, -0.06, -0.265), (0.32, 0.32, 0.012), 'body', 0.004, roll=6),
            box((-0.12, -0.12, -0.25), (0.1, 0.1, 0.004), 'screen', 0.001), shaft((0.1, -0.1, -0.26), (0.28, -0.42, 0.1), 0.012, 0.012, 'metal', 4),
            shaft((0.0, -0.15, -0.26), (-0.18, -0.46, 0.05), 0.012, 0.012, 'accent', 4), ball((0.28, -0.42, 0.1), (0.025, 0.025, 0.025), 'glow', 2, 6)]


# the families: name (per theme), the builder, what the block does, budget, on the wall, its recipe (beyond the theme's own)
def names(t):
    return {
        'st': {'chair': 'Station Chair', 'stool': 'Station Stool', 'sofa': 'Lounge Sofa', 'table': 'Station Table', 'desk': 'Station Desk', 'bed': 'Station Berth',
               'locker': 'Station Locker', 'crate': 'Station Crate', 'trunk': 'Station Footlocker', 'shelf': 'Station Shelves', 'ceiling': 'Station Ceiling Light',
               'walllamp': 'Station Wall Light', 'floorlamp': 'Station Floor Lamp', 'console': 'Station Console', 'screen': 'Station Wall Screen', 'plant': 'Station Planter',
               'rug': 'Station Floor Mat', 'sign': 'Station Sign', 'a': 'Vending Machine', 'b': 'Holo Pedestal'},
        'op': {'chair': 'Outpost Chair', 'stool': 'Outpost Stool', 'sofa': 'Outpost Bench Seat', 'table': 'Outpost Table', 'desk': 'Outpost Workdesk', 'bed': 'Outpost Cot',
               'locker': 'Outpost Locker', 'crate': 'Outpost Supply Crate', 'trunk': 'Outpost Trunk', 'shelf': 'Outpost Shelves', 'ceiling': 'Outpost Ceiling Lamp',
               'walllamp': 'Outpost Wall Lamp', 'floorlamp': 'Outpost Work Lamp', 'console': 'Outpost Radio Console', 'screen': 'Outpost Wall Screen', 'plant': 'Outpost Planter',
               'rug': 'Outpost Floor Mat', 'sign': 'Outpost Sign', 'a': 'Outpost Generator', 'b': 'Water Tank'},
        'al': {'chair': 'Alien Seat', 'stool': 'Alien Stool', 'sofa': 'Alien Couch', 'table': 'Alien Table', 'desk': 'Alien Desk', 'bed': 'Alien Sleeping Pod',
               'locker': 'Alien Cabinet', 'crate': 'Alien Coffer', 'trunk': 'Alien Chest', 'shelf': 'Alien Shelves', 'ceiling': 'Alien Hanging Orb',
               'walllamp': 'Alien Wall Glow', 'floorlamp': 'Alien Lamp Stalk', 'console': 'Alien Console', 'screen': 'Alien Wall Glass', 'plant': 'Alien Planter',
               'rug': 'Alien Floor Mat', 'sign': 'Alien Glyph Tablet', 'a': 'Alien Obelisk', 'b': 'Alien Orb Brazier'},
        'dr': {'chair': 'Wrecked Chair', 'stool': 'Wrecked Stool', 'sofa': 'Wrecked Sofa', 'table': 'Wrecked Table', 'desk': 'Wrecked Desk', 'bed': 'Wrecked Bunk',
               'locker': 'Wrecked Locker', 'crate': 'Wrecked Crate', 'trunk': 'Wrecked Footlocker', 'shelf': 'Wrecked Shelves', 'ceiling': 'Wrecked Ceiling Light',
               'walllamp': 'Wrecked Wall Light', 'floorlamp': 'Wrecked Floor Lamp', 'console': 'Wrecked Console', 'screen': 'Wrecked Wall Screen', 'plant': 'Withered Planter',
               'rug': 'Scorched Floor Mat', 'sign': 'Wrecked Sign', 'a': 'Burnt-Out Reactor', 'b': 'Sparking Panel'},
    }[t]


FAMILIES = [   # family, builder, block props, budget, wall, recipe (its own ingredients)
    ('chair', chair, {'furniture': 'chair', 'seat': 7}, 1000, False, ['metal_plating', 'carbon_weave']),
    ('stool', stool, {'furniture': 'stool', 'seat': 10}, 700, False, ['metal_plating', 'biomass']),
    ('sofa', sofa, {'furniture': 'chair', 'seat': 5}, 1000, False, ['metal_plating', 'metal_plating', 'carbon_weave', 'carbon_weave']),
    ('table', table, {'table': True}, 900, False, ['metal_plating', 'metal_plating']),
    ('desk', desk, {'table': True}, 900, False, ['metal_plating', 'metal_plating', 'seal_strip']),
    ('bed', None, {}, 1000, False, ['metal_plating', 'metal_plating', 'carbon_weave', 'carbon_weave', 'seal_strip']),
    ('locker', locker, {'container': 27}, 700, False, ['metal_plating', 'metal_plating', 'metal_plating', 'seal_strip']),
    ('crate', crate, {'container': 27}, 700, False, ['metal_plating', 'metal_plating', 'metal_plating']),
    ('trunk', trunk, {'container': 27}, 700, False, ['metal_plating', 'metal_plating', 'seal_strip']),
    ('shelf', shelf, {}, 700, True, ['metal_plating', 'metal_plating']),
    ('ceiling', ceiling_light, {'light': 14, 'solid': False}, 700, True, ['metal_plating', 'wiring_loom']),
    ('walllamp', wall_lamp, {'light': 12}, 600, True, ['metal_plating', 'wiring_loom']),
    ('floorlamp', floor_lamp, {'light': 13}, 700, False, ['metal_plating', 'wiring_loom', 'biomass']),
    ('console', console, {'light': 5}, 900, False, ['metal_plating', 'micro_chip', 'wiring_loom']),
    ('screen', wall_screen, {'light': 4}, 600, True, ['metal_plating', 'micro_chip', 'wiring_loom']),
    ('plant', plant, {}, 700, False, ['metal_plating', 'biomass', 'biomass']),
    ('rug', rug, {'solid': False}, 500, False, ['carbon_weave', 'carbon_weave']),
    ('sign', sign, {'light': 6}, 600, True, ['metal_plating', 'wiring_loom']),
    ('a', special_a, {'light': 6}, 1000, False, ['metal_plating', 'metal_plating', 'micro_chip', 'wiring_loom']),
    ('b', special_b, {'light': 8}, 1000, False, ['metal_plating', 'metal_plating', 'wiring_loom', 'bonding_gel']),
]
KEY = {'chair': 'chair', 'stool': 'stool', 'sofa': 'sofa', 'table': 'table', 'desk': 'desk', 'bed': 'bed', 'locker': 'locker', 'crate': 'crate', 'trunk': 'trunk',
       'shelf': 'shelves', 'ceiling': 'ceiling_light', 'walllamp': 'wall_light', 'floorlamp': 'floor_lamp', 'console': 'console', 'screen': 'wall_screen',
       'plant': 'planter', 'rug': 'floor_mat', 'sign': 'sign', 'a': None, 'b': None}
SPECIAL_KEY = {('st', 'a'): 'vending_machine', ('st', 'b'): 'holo_pedestal', ('op', 'a'): 'generator', ('op', 'b'): 'water_tank',
               ('al', 'a'): 'obelisk', ('al', 'b'): 'orb_brazier', ('dr', 'a'): 'burnt_reactor', ('dr', 'b'): 'sparking_panel'}
THEME_MAT = {'st': ['metal_plating'], 'op': ['iron_ingot'], 'al': ['prism_alloy'], 'dr': ['ship_scrap']}   # (each theme's own material in every piece)
STORE = {'locker': {'locker': [-0.4, 0.4, -0.4, 0.33, 0.13, -0.17, -0.47, 0.44]}, 'crate': {'crate': [0.37, 0.22]}, 'trunk': {'crate': [0.28, 0.0]}}
STORE_AL = {'crate': {'crate': [0.36, 0.18]}, 'trunk': {'crate': [0.28, -0.05]}}
OPEN = {'locker': {'doors': [0.44, 0.46, 0.34]}, 'crate': {'lid': [0.22, 0.3, -0.45]}, 'trunk': {'lid': [0.0, 0.09, -0.33]}}
OPEN_AL = {'crate': {'lid': [0.18, 0.3, -0.42]}, 'trunk': {'lid': [-0.05, 0.12, -0.3]}}


def block_key(t, fam):
    return t + '_' + (KEY[fam] or SPECIAL_KEY[(t, fam)])


_props = {}
_blocks = []   # (key, name, fam, theme, props)


def build():
    if _props: return
    for t in THEMES:
        nm = names(t)
        for fam, fn, bprops, budget, wall, rec in FAMILIES:
            key = block_key(t, fam)
            if fam == 'bed':
                foot, head, whole = bed_halves(t)
                for suffix, ops, b in (('_foot', foot, budget), ('_head', head, budget), ('_item', whole, budget * 2)):
                    _props[key + suffix] = {'ops': ops, 'budget': b}
                _blocks.append((key, nm[fam], fam, t, {}))
                continue
            ops = fn(t)
            p = {'ops': ops, 'budget': budget}
            if wall: p['wall'] = True
            if fam in STORE: al = t == 'al' and fam in OPEN_AL; p['store'] = (STORE_AL if al else STORE)[fam]; p['open'] = (OPEN_AL if al else OPEN)[fam]
            _props[key] = p
            _blocks.append((key, nm[fam], fam, t, dict(bprops)))
    # the refiners
    _props['field_refiner'] = {'budget': 1200, 'ops': field_refiner_ops(), 'spots': {'in': [[0, 0.36, -0.08]], 'out': [0, -0.1, 0.3]}}
    _props['refinery_unit'] = {'budget': 2000, 'ops': refinery_ops(), 'spots': {'in': [[-0.27, 0.42, -0.12], [0, 0.42, -0.12], [0.27, 0.42, -0.12]], 'out': [0, -0.12, 0.33]}}
    for name, p in _props.items():
        lo, hi = bounds(p['ops'])
        p['lo'] = r3([-0.5, min(-0.5, lo[1]), -0.5]); p['hi'] = r3([0.5, max(0.5, hi[1]), 0.5])
        p['box'] = [r3(lo), r3(hi)]   # (its own extent, for its collision box)


def field_refiner_ops():
    return [box((0, -0.45, 0), (0.4, 0.05, 0.38), 'trim', 0.012), pbox((0, -0.22, -0.12), (0.3, 0.18, 0.24), 'body', 'top', 'front'),
            shaft((0, -0.04, -0.12), (0, 0.2, -0.12), 0.2, 0.2, 'body', 10), box((0, 0.08, 0.075), (0.1, 0.07, 0.008), 'glow', 0.002),
            shaft((0, 0.2, -0.08), (0, 0.32, -0.08), 0.1, 0.22, 'metal', 8), shaft((0, 0.2, -0.12), (0, 0.22, -0.12), 0.21, 0.21, 'accent', 10),
            box((0, -0.17, 0.27), (0.22, 0.015, 0.14), 'metal', 0.005), box((0, -0.13, 0.4), (0.22, 0.04, 0.012), 'metal', 0.004),
            shaft((0.22, -0.1, -0.12), (0.36, 0.1, -0.12), 0.03, 0.03, 'trim', 6), box((-0.22, 0.0, 0.05), (0.04, 0.04, 0.01), 'glow', 0.004)]


def refinery_ops():
    ops = [box((0, -0.45, 0), (0.48, 0.05, 0.46), 'trim', 0.012), pbox((0, -0.18, -0.1), (0.46, 0.24, 0.34), 'body', 'top', 'front'),
           box((0, 0.13, -0.12), (0.46, 0.07, 0.3), 'body', 0.02), box((0, -0.18, 0.245), (0.3, 0.07, 0.006), 'glow', 0.002),
           box((0, -0.2, 0.33), (0.36, 0.015, 0.12), 'metal', 0.005), box((0, -0.16, 0.45), (0.36, 0.04, 0.012), 'metal', 0.004)]
    for x in (-0.27, 0.0, 0.27):
        ops += [shaft((x, 0.2, -0.12), (x, 0.4, -0.12), 0.06, 0.16, 'metal', 8), shaft((x, 0.2, -0.12), (x, 0.22, -0.12), 0.17, 0.17, 'accent', 8),
                box((x, 0.13, 0.185), (0.05, 0.03, 0.006), 'glow', 0.002)]
    ops += [shaft((0.47, -0.3, -0.3), (0.47, 0.3, -0.3), 0.035, 0.035, 'trim', 6), shaft((-0.47, -0.3, -0.3), (-0.47, 0.3, -0.3), 0.035, 0.035, 'trim', 6)]
    return ops


REFINER_PAINTS = {'body': {'tile': 'sk_skin_light'}, 'trim': {'tile': 'sk_skin_dark'}, 'top': {'tile': 'sk_machine_top'}, 'front': {'tile': 'sk_refinery_front'},
                  'metal': {'tile': 'sk_metal_dark'}, 'accent': {'tile': 'sk_hazard_panel'}, 'glow': {'glow': [255, 180, 92]}}


def count(): build(); return len(_props)


def shape_of(key, p):
    lo, hi = p['box']
    c = lambda v: max(0.0, min(16.0, round((v + 0.5) * 16, 2)))
    x0, x1, y0, y1, z0, z1 = c(lo[0]), c(hi[0]), c(lo[1]), c(hi[1]), c(lo[2]), c(hi[2])
    if y1 - y0 < 1: y1 = min(16.0, y0 + 1)
    return [{'b': [x0, y0, z0, x1, y1, z1], 'side': 'sk_metal_dark', 'end': 'sk_metal_dark'}]


def refiner_blocks(bj, bkeys, items, names_, set_block, block_item):
    build()
    PROP = dict(render=6, solid=True, opaque=False, facingModel=True, lightAtt=0, light=4, lightColor=[1.0, 0.71, 0.36])
    set_block(bj, bkeys, 'refinery', 'refinery', dict(PROP, name='Refinery', shape='refinery_box', lowpoly='refinery_unit', refiner=3, furnace=None, carry=None,
              hardness=4, sound='metal'), names_)
    set_block(bj, bkeys, 'field_refiner', 'tool_bench', dict(PROP, name='Field Refiner', tex='sk_skin_light', shape='field_refiner_box', lowpoly='field_refiner',
              refiner=1, toolBench=None, drop='field_refiner', light=3), names_)
    block_item('field_refiner', 'Field Refiner')
    items['refinery'] = {'key': 'refinery', 'name': 'Refinery', 'maxStack': 64, 'icon': 'block:refinery', 'block': 'refinery'}


def furniture_blocks(bj, bkeys, items, names_, set_block, block_item):
    build()
    base_drop = ('seat', 'furniture', 'helm', 'shipHold', 'container', 'table', 'restsOn', 'lightColor', 'light', 'bunkTop', 'bunkBase', 'lowpolyHead', 'lowpolyItem', 'color', 'itemIcon')
    for key, nm, fam, t, bprops in _blocks:
        T = THEMES[t]
        if fam == 'bed':
            upd = {k: None for k in base_drop}
            upd.update(name=nm, tex=T['paints']['soft']['tile'], drop=key, lowpoly=key + '_foot', lowpolyHead=key + '_head', lowpolyItem=key + '_item', sound='metal' if t != 'al' else 'stone')
            set_block(bj, bkeys, key, 'sk_bunk', upd, names_)
        else:
            upd = {k: None for k in base_drop}
            upd.update(name=nm, tex=T['tex'], drop=key, shape=key + '_box', lowpoly=key, hull=True, sound='stone' if t == 'al' else 'metal', hardness=2.5)
            upd.update(bprops)
            if bprops.get('light'): upd['lightColor'] = T['light']
            set_block(bj, bkeys, key, 'sk_crew_seat', upd, names_)
        block_item(key, nm)
        items[key]['theme'] = T['name']


def furniture_recipes():
    build()
    out = []
    rec = {fam: r for fam, fn, bp, bud, wall, r in FAMILIES}
    for key, nm, fam, t, bprops in _blocks:
        ins = list(rec[fam]) + THEME_MAT[t]
        if t == 'al' and fam == 'b': ins.append('flux_core')
        if (t, fam) in (('st', 'b'), ('al', 'a'), ('al', 'console')): ins.append('logic_lattice')   # (the best machines' minds)
        out.append((key, 1, ins, 'furniture'))
    return out


def write(d):
    build()
    js = {}
    for name, p in _props.items():
        theme = name[:2]
        paints = REFINER_PAINTS if name in ('field_refiner', 'refinery_unit') else THEMES[theme]['paints']
        q = {k: v for k, v in p.items() if k != 'box'}; q['paints'] = paints
        js[name] = q
    (d / 'space' / 'props_space.json').write_text(json.dumps({
        '_doc': "The space furniture themes and the refiners as low-poly props (assets/prop_data.h; tools/port/items_space_props.py): each a list of the low-poly kit's shapes "
                "painted from the game's pictures. store: where a store's things lie (sim/prop_store.h); open: its lid or doors; spots: a refiner's hoppers and tray.",
        'props': js}, indent=0, ensure_ascii=False) + '\n')
    p = d / 'shapes.json'; sj = json.loads(p.read_text())
    for key, nm, fam, t, bprops in _blocks:
        if fam == 'bed': continue
        sj['shapes'][key + '_box'] = shape_of(key, _props[key])
    sj['shapes']['field_refiner_box'] = shape_of('field_refiner', _props['field_refiner'])
    sj['shapes']['refinery_box'] = [{'b': [0, 0, 0, 16, 15, 16], 'side': 'sk_metal_dark', 'end': 'sk_metal_dark'}]
    p.write_text(json.dumps(sj, indent=1))
