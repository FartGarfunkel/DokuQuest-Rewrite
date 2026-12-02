#!/usr/bin/env python3
"""tools/port/life_kit.py — the other worlds' creatures made from a kit (docs/research/CREATURES_AND_BOSSES_NOTES.md 5.1):
a body plan (a body the game already animates: a strider, a hunter, a six-legged crawler, a serpent, a runner, a moth, a
blob, a rooted plant...) with parts swapped onto it (plates, crystals, spines or fungus on its back; horns, a frill or
feelers on its head; a club on its tail), its size and its colours picked from its seed within the plan's bounds and its
world kind's palettes, its ways from its role (grazer, hunter, stalker, ambusher, drifter, curler, rooted), its health and
bite from its size and its world's danger, its drops from its parts. Every species here is one genome (a seed and a few
choices), so the same kit can make a world's life from the world's own seed later.

Used by tools/port/planet_life.py (stage 4); writes nothing itself. The kit's tables also go to data/space/life_kit.json,
for the game to make creatures from in time.

Pictures are the DokuQuest Base pack's own creature skins, a piece of the right surface (fur from a fur skin, chitin from
a spider's, scales, shell, a smooth hide, a wing's membrane, a wet skin, a lava skin) at the pack's own texel size, turned
to the palette's colours along the pack's own ramps, patterned (stripes, spots, a saddle, mottle) and given eyes the way the
pack paints them (render/creature_models.cpp cuts each part's six faces from them)."""
import copy, random
from starting_system import recolour, patch, eyes, mouth, mix, clamp, S

# ---- palettes per world kind: main, belly, accent, glow (the notes' own picks, two sets a kind) ----
PALETTES = {
    'airless':   [((125, 122, 118), (184, 178, 168), (74, 71, 68), (159, 208, 255)), ((163, 155, 139), (216, 208, 191), (85, 82, 78), (127, 255, 212))],
    'dust':      [((168, 73, 43), (227, 199, 155), (63, 42, 34), (89, 214, 194)), ((196, 138, 60), (241, 230, 207), (122, 48, 32), (255, 211, 107))],
    'frost':     [((232, 238, 244), (159, 195, 220), (44, 62, 87), (127, 243, 255)), ((111, 140, 163), (247, 251, 255), (31, 45, 68), (179, 255, 242))],
    'volcanic':  [((43, 37, 34), (138, 122, 112), (255, 122, 26), (255, 211, 77)), ((58, 54, 51), (125, 74, 47), (230, 210, 58), (255, 155, 58))],
    'crystal':   [((185, 166, 230), (244, 241, 255), (106, 79, 179), (255, 102, 217)), ((168, 224, 234), (255, 255, 255), (59, 79, 168), (157, 252, 255))],
    'toxic':     [((107, 63, 134), (217, 163, 201), (47, 74, 31), (182, 255, 59)), ((85, 107, 47), (232, 220, 174), (74, 35, 80), (255, 123, 232))],
    'radiation': [((154, 166, 58), (216, 220, 165), (45, 47, 36), (198, 255, 46)), ((108, 111, 90), (227, 227, 207), (21, 21, 16), (232, 255, 90))],
    'gas':       [((150, 120, 200), (230, 214, 236), (74, 60, 110), (200, 180, 255)), ((210, 170, 110), (244, 232, 210), (110, 80, 50), (255, 236, 160))],
    'living':    [((70, 150, 130), (220, 236, 200), (40, 70, 60), (255, 230, 120)), ((150, 90, 170), (236, 220, 240), (70, 40, 90), (140, 255, 200))],
}

# ---- the pack's surfaces (a creature skin and where on it): patch() finds the richest whole piece in that box ----
SURFACES = {
    'fur': ('wolf/wolf', (0, 0, 128, 64)), 'chitin': ('spider/spider', (0, 0, 128, 64)), 'scale': ('silverfish', (0, 10, 80, 70)),
    'shell': ('turtle', (10, 70, 120, 128)), 'hide': ('frog_temperate', (0, 0, 96, 96)), 'wing': ('phantom', (40, 36, 110, 70)),
    'wet': ('squid/squid', (68, 22, 100, 64)), 'lava': ('magmacube', (60, 100, 130, 150)),
}

# ---- the body plans: a body we animate (its model), the ways it starts from (its creature), where its parts go, its
# surface, how big it may be (times its model), how its pictures' names map to the palette ----
PLANS = {
    'strider': {'base': 'gazelle', 'mob': 'gazelle', 'back': 'body', 'head': 'head', 'tail': 'tail', 'surface': 'hide', 'size': (0.8, 1.5), 'drop': ('saddle', 'girth', 'antL', 'antL2', 'antL3', 'antR', 'antR2', 'antR3')},
    'hunter':  {'base': 'wolf', 'mob': 'wolf', 'back': 'body', 'head': 'head', 'tail': 'tail', 'surface': 'fur', 'size': (0.9, 1.4), 'drop': ('mane',)},
    'stalker': {'base': 'panther', 'mob': 'panther', 'back': 'body', 'head': 'head', 'tail': 'tail', 'surface': 'fur', 'size': (0.9, 1.3), 'drop': ('saddle', 'girth')},
    'bulk':    {'base': 'bison', 'mob': 'bison', 'back': 'body', 'head': 'head', 'tail': 'tail', 'surface': 'hide', 'size': (0.9, 1.3), 'drop': ('udder', 'beard')},
    'runner':  {'base': 'moa', 'mob': 'moa', 'back': 'body', 'head': 'head', 'tail': 'tailM', 'surface': 'hide', 'size': (0.8, 1.3), 'drop': ('saddle', 'girth')},
    'sixer':   {'base': 'scorpion', 'mob': 'scorpion', 'back': 'thorax', 'head': 'head', 'surface': 'chitin', 'size': (0.9, 1.5),
                'drop': ('tail1', 'tail2', 'tail3', 'tail4', 'tail5', 'sting', 'slegR3', 'slegL3', 'sshinR3', 'sshinL3')},
    'serpent': {'base': 'green_snake', 'mob': 'green_snake', 'back': 'seg3', 'head': 'head', 'surface': 'scale', 'size': (1.2, 2.2), 'drop': ()},
    'mite':    {'base': 'stone_mite', 'mob': 'stone_mite', 'back': 'seg2', 'head': 'head', 'surface': 'scale', 'size': (1.0, 1.4), 'drop': ()},
    'curler':  {'base': 'armadillo', 'mob': 'armadillo', 'back': 'body', 'head': 'head', 'tail': 'tail', 'surface': 'shell', 'size': (1.0, 1.5), 'drop': ()},
    'shell':   {'base': 'turtle', 'mob': 'turtle', 'back': 'body', 'head': 'head', 'surface': 'shell', 'size': (1.2, 2.2), 'drop': ()},
    'moth':    {'base': 'silk_moth', 'mob': 'silk_moth', 'back': 'body', 'head': 'head', 'surface': 'wing', 'size': (1.0, 1.8), 'drop': ()},
    'wisp':    {'base': 'cinder_wisp', 'mob': 'cinder_wisp', 'back': 'core', 'head': 'core', 'surface': 'lava', 'size': (1.0, 1.0), 'drop': ()},
    'blob':    {'base': 'slime', 'mob': 'slime', 'back': 'cube', 'head': 'cube', 'surface': 'wet', 'size': (1.0, 1.0), 'drop': ()},
    'rooted':  {'base': 'aechor_plant', 'mob': 'aechor_plant', 'back': 'head', 'head': 'head', 'surface': 'leaf', 'size': (0.9, 1.3), 'drop': ()},
    'hopper':  {'base': 'frog', 'mob': 'frog', 'back': 'body', 'head': 'head', 'surface': 'lava', 'size': (1.2, 2.0), 'drop': ('tongue', 'eyeL', 'eyeR')},
    'floater': {'base': 'hydrogen_jellyfish', 'mob': 'hydrogen_jellyfish', 'back': 'body', 'head': 'body', 'surface': 'wet', 'size': (0.8, 1.3), 'drop': ()},
    'gust':    {'base': 'whirlwind', 'mob': 'dust_devil', 'back': 'core', 'head': 'core', 'surface': 'wet', 'size': (1.0, 1.2), 'drop': ()},
    # the great ones (a world's guardian, its colossus): a golem's frame, bigger, with more parts on it (its shoulders too)
    'brute':   {'base': 'iron_golem', 'mob': 'cinder_golem', 'back': 'body', 'head': 'head', 'shoulders': ('armR', 'armL'), 'surface': 'scale', 'size': (1.2, 1.5), 'drop': ('nose',)},
}
# a picture name's role by what it's called (the base models' own names)
def role_of(name):
    n = name.lower()
    if 'face' in n or n.endswith('_eye') or 'mouth' in n: return 'face'
    if 'wing' in n or 'fin' in n or 'petal' in n: return 'wing'
    if 'core' in n or 'rod' in n or 'bulb' in n: return 'glow'
    if any(w in n for w in ('white', 'belly', 'skin', 'leaf')): return 'belly'
    if any(w in n for w in ('horn', 'antler', 'beak', 'hoof', 'sting', 'claw', 'snout', 'tongue', 'leather', 'leg', 'stem', 'back')): return 'accent'
    return 'main'

# ---- the roles: how it behaves (the game's own creature ways: data/mobs.json flags) ----
ROLES = {
    'grazer':   {'hostile': False, 'ai': 'passive', 'grazer': True, 'herd': True, 'skittish': 12, 'damage': None},
    'hunter':   {'hostile': True, 'ai': 'predator', 'pack': True},
    'stalker':  {'hostile': True, 'ai': 'predator', 'stalker': True, 'angersWhenHurt': True},
    'ambusher': {'hostile': True, 'retaliates': True},
    'neutral':  {'hostile': None, 'ai': 'passive', 'retaliates': True},
    'drifter':  {'hostile': None, 'ai': 'flyer', 'ambient': True},
    'curler':   {'hostile': None, 'ai': 'passive', 'curls': True},
    'blob':     {'hostile': True},
    'rooted':   {'hostile': True, 'speed': 0, 'noPush': True, 'knockResist': 1},
}
# size classes (the notes' table: health and bite at the first danger tier) and the danger tiers' multipliers
SIZES = [(0.5, 'tiny', 4, 1, 1), (1.0, 'small', 10, 2, 3), (1.8, 'medium', 22, 3, 6), (3.0, 'large', 45, 5, 12), (99, 'huge', 90, 7, 25)]
TIER_HP = {1: 1, 2: 1.5, 3: 2.2, 4: 3.2, 5: 4.5, 6: 6}
TIER_DMG = {1: 1, 2: 1.25, 3: 1.5, 4: 1.8, 5: 2.1, 6: 2.5}

# what each part drops (one roll a part), on top of every creature's meat and hide
PART_DROPS = {'plates': ['shell_plate', 1, 2, 0.8], 'spines': ['alien_quill', 1, 3, 0.7], 'crystals': ['@crystal', 1, 2, 0.6], 'fungus': ['fungal_mould', 1, 2, 0.8],
              'horns': ['alien_horn', 1, 2, 0.6], 'frill': ['alien_hide', 0, 1, 0.5], 'feelers': ['alien_hide', 0, 1, 0.3], 'club': ['alien_horn', 0, 1, 0.5],
              'glow': ['glow_organ', 1, 1, 0.7], 'sail': ['alien_hide', 1, 1, 0.6]}

# ---- painting ----
def pattern(im, kind, col, rnd):
    """a pattern in `col` over a hide picture: stripes, spots, a saddle (darker top), mottle; the pack's own outlines kept"""
    im = im.copy(); px = im.load(); W, H = im.size
    c = tuple(int(v) for v in col)
    def put(x, y, k):
        if 0 <= x < W and 0 <= y < H and px[x, y][3] > 0:
            o = px[x, y]; px[x, y] = tuple(clamp(o[i] + (c[i] - o[i]) * k) for i in range(3)) + (o[3],)
    if kind == 'stripes':
        n = rnd.randint(3, 5); w = max(2, W // (n * 3))
        for i in range(n):
            x0 = int((i + 0.5) * W / n)
            for y in range(H):
                wob = int(1.5 * ((y * 7 + i * 13) % 5 - 2) / 2)
                for x in range(x0 - w // 2 + wob, x0 + w // 2 + wob): put(x, y, 0.7)
    elif kind == 'spots':
        for _ in range(rnd.randint(4, 7)):
            cx, cy, r = rnd.randrange(W), rnd.randrange(H), rnd.randint(2, 4)
            for y in range(cy - r, cy + r + 1):
                for x in range(cx - r, cx + r + 1):
                    if (x - cx) ** 2 + (y - cy) ** 2 <= r * r: put(x, y, 0.75)
    elif kind == 'saddle':
        for y in range(H // 2):
            for x in range(W): put(x, y, 0.45 * (1 - y / (H / 2)))
    elif kind == 'mottle':
        for y in range(H):
            for x in range(W):
                if ((x * 31 + y * 17 + (x * y) % 7) % 11) < 3: put(x, y, 0.35)
    return im

class Painter:
    def __init__(self, P):
        self.P = P; self.cache = {}
    def surface(self, name):
        if name not in self.cache:
            # (a plant's flesh is the pack's broad leaf; every other surface a piece of a pack creature's skin)
            self.cache[name] = self.P.pic('block/big_dripleaf_top') if name == 'leaf' else patch(self.P, *SURFACES[name])
        return self.cache[name]
    def pictures(self, key, plan, base_texes, pal, g):
        """the species' own pictures, one for each of its base model's picture names: {base name: (picture name, image)}"""
        main, belly, accent, glow = pal
        rnd = random.Random(g['seed'])
        surf = self.surface(g.get('surface', plan['surface']))
        hide = recolour(surf, main, soft=True)
        if g.get('pattern', 'plain') != 'plain': hide = pattern(hide, g['pattern'], accent, rnd)
        out = {}
        for t in sorted(base_texes):
            r = role_of(t)
            if r == 'main': im = hide
            elif r == 'belly': im = recolour(surf, belly, soft=True)
            elif r == 'accent': im = recolour(self.surface('shell' if plan['surface'] != 'shell' else 'scale'), accent, soft=True)
            elif r == 'wing': im = recolour(self.surface('wing'), mix(main, belly, 0.35), soft=True)
            elif r == 'glow': im = recolour(self.surface('wet'), glow, soft=True)
            else:   # the face: the hide with its eyes and mouth, the way the pack paints them
                n = g.get('eyes', 2)
                if n == 0: im = hide   # (a plant: no face, its maw is its shape)
                else:
                    spots = [(16, 12)] if n == 1 else [(10, 13), (21, 13)] if n == 2 else [(9, 11), (22, 11), (12, 17), (19, 17)]
                    im = mouth(eyes(hide, spots, glow if g.get('glowEyes') else mix(glow, (255, 255, 255), 0.2)), 12, 19, 22)
            out[t] = ('%s_%s' % (key, r if r != 'face' else 'face'), im)
        # (two names of one role share one picture)
        return out
    def part_picture(self, key, kind, pal):
        main, belly, accent, glow = pal
        if kind == 'crystals': return '%s_crystal' % key, recolour(self.P.pic('block/amethyst_block'), glow, soft=True)
        if kind == 'fungus': return '%s_fungus' % key, recolour(self.P.pic('block/red_mushroom_block'), accent, soft=True)
        if kind in ('plates', 'club'): return '%s_plate' % key, recolour(self.surface('shell'), accent, soft=True)
        if kind == 'glow': return '%s_glow' % key, recolour(self.surface('wet'), glow, soft=True)
        return '%s_horn' % key, recolour(self.surface('scale'), mix(accent, belly, 0.4), soft=True)

# ---- the model: the plan's body scaled, its pictures its own, the parts added at its sockets ----
def texes_of(t):
    if isinstance(t, str): return {t}
    s = set()
    for v in t.values(): s |= texes_of(v)
    return s

def retex(t, m):
    if isinstance(t, str): return m[t]
    return {f: retex(v, m) for f, v in t.items()}

# ---- pose sliders: proportions that vary together (a lanky one has long legs, a slim body and a small head; a stocky one
# the other way; a reaching one a long neck and tail), picked from the seed unless the genome sets them ("build", "reach",
# each -1..1); the legs' length lifts the body so the feet stay on the ground ----
SLIDER_PLANS = ('strider', 'hunter', 'stalker', 'bulk', 'runner', 'brute', 'curler')
def feet_low(parts):
    """the lowest point of its legs at rest (each root leg and all under it: its pivots and boxes), model pixels"""
    kids = {}
    for p in parts: kids.setdefault(p.get('parent'), []).append(p)
    low = None
    def walk(p, y):
        nonlocal low
        y = y + p['at'][1]
        b = y + p['box'][1]
        low = b if low is None else min(low, b)
        for c in kids.get(p['name'], []): walk(c, y)
    for p in parts:
        if p.get('parent') is None and p['name'].startswith('leg'): walk(p, 0.0)
    return low

def pose_sliders(m, parts, g, rnd):
    build = g.get('build', rnd.uniform(-1, 1)); reach = g.get('reach', rnd.uniform(-1, 1))
    L, G, H = 1 + 0.25 * build, 1 - 0.14 * build, 1 - 0.1 * build + 0.08 * reach
    N, T, Z = 1 + 0.35 * reach, 1 + 0.4 * reach, 1 + 0.12 * reach
    byName = {p['name']: p for p in parts}
    kids = {}
    for p in parts: kids.setdefault(p.get('parent'), []).append(p)
    def box(p, sx, sy, sz): b = p['box']; p['box'] = [round(b[0] * sx, 3), round(b[1] * sy, 3), round(b[2] * sz, 3), round(b[3] * sx, 3), round(b[4] * sy, 3), round(b[5] * sz, 3)]
    def kidsAt(p, sx, sy, sz):
        for c in kids.get(p['name'], []): c['at'] = [round(c['at'][0] * sx, 3), round(c['at'][1] * sy, 3), round(c['at'][2] * sz, 3)]
    low0 = feet_low(parts)
    for p in parts:   # the legs: each root leg and the shin under it, longer or shorter, under a narrower or wider body
        if p.get('parent') is None and p['name'].startswith('leg'):
            chain, q = [p], p
            while True:
                nxt = [c for c in kids.get(q['name'], []) if c['name'].startswith('shin')]
                if not nxt: break
                q = nxt[0]; chain.append(q)
            for c in chain: box(c, 1, L, 1); kidsAt(c, 1, L, 1)
            p['at'] = [round(p['at'][0] * G, 3), p['at'][1], round(p['at'][2] * Z, 3)]
    body = byName.get('body')
    if body:   # slimmer or stouter about its middle, its underside kept where it was: on the tops of its legs
        y0 = body['box'][1]
        box(body, G, G, Z); kidsAt(body, G, G, Z)
        sink = 0.6 if abs(G - 1) > 0.01 else 0.0   # (its rounded underside, reshaped: set a little down over its legs, so they meet it full, not at an edge)
        body['at'] = [body['at'][0], round(body['at'][1] + y0 * (1 - G) - sink, 3), body['at'][2]]
    if 'head' in byName: box(byName['head'], H, H, H); kidsAt(byName['head'], H, H, H)
    if 'neck' in byName: box(byName['neck'], 1, N, 1); kidsAt(byName['neck'], 1, N, 1)
    for p in parts:
        if p['name'].startswith('tail'):
            b = p['box']; ext = [abs(b[3] - b[0]), abs(b[4] - b[1]), abs(b[5] - b[2])]
            ax = ext.index(max(ext)); s = [1, 1, 1]; s[ax] = T; box(p, *s)
    # set down on the ground again, whatever the sliders did: its feet as low as its body's own were
    low1 = feet_low(parts)
    delta = (low0 - low1) if low0 is not None and low1 is not None else 0.0
    for p in parts:
        if p.get('parent') is None: p['at'] = [p['at'][0], round(p['at'][1] + delta, 3), p['at'][2]]
    for f in ('hipY', 'height', 'bodyY'):
        if f in m: m[f] = round(m[f] + delta, 3)
    if 'legH' in m: m['legH'] = round(m['legH'] * L, 3)
    if low0 is not None and abs(feet_low(parts) - low0) > 0.01: raise SystemExit('life_kit.py: %s: its feet left the ground' % g['key'])   # (for any seed)
    return {'build': round(build, 2), 'reach': round(reach, 2)}

def build_model(models, key, plan, g, pics, part_pics):
    m = copy.deepcopy(models[plan['base']])
    for k in ('packBase', 'packTex', 'packTint'): m.pop(k, None)
    m['lowPolyAs'] = plan['base']
    k = g['size']
    parts = []
    for p in m['parts']:
        if p['name'] in plan['drop']: continue
        if 'tex' in p:
            if g.get('parts', {}).get('glow') and any(role_of(t) == 'glow' for t in texes_of(p['tex'])): p['glow'] = True   # (its glow organs lit)
            p['tex'] = retex(p['tex'], {t: pics[t][0] for t in pics})
        parts.append(p)
    if g['plan'] in SLIDER_PLANS: g['sliders'] = pose_sliders(m, parts, g, random.Random(g['seed'] * 13 + 5))
    byName = {p['name']: p for p in parts}
    # (the parts' own sizes go with the body they sit on: a golem's crystals are a golem's size)
    big = max(1.0, (byName[plan['back']]['box'][3] - byName[plan['back']]['box'][0]) / 7) if plan['back'] in byName else 1.0
    def add(name, parent, at, box, tex, sized=False, **kw):   # (sized: its box already taken from the body's: not scaled again)
        q = {'name': name, 'parent': parent, 'at': at, 'box': [round(v * (1 if sized else big), 3) for v in box], 'tex': tex}; q.update(kw); parts.append(q)
    rnd = random.Random(g['seed'] * 7 + 3)
    back = byName.get(plan['back']); head = byName.get(plan['head'])
    for slot, kind in g.get('parts', {}).items():
        if kind is None or slot == 'glow': continue
        tex = part_pics[kind]
        if slot == 'back' and back:
            x0, y0, z0, x1, y1, z1 = back['box']
            n = 3 if kind != 'sail' else 1
            for i in range(n):
                z = z0 + (z1 - z0) * (i + 0.5) / n
                w = (x1 - x0) * (0.35 if kind != 'plates' else 0.55)
                if kind == 'plates': add('v_plate%d' % i, back['name'], [0, y1 - 0.2, round(z, 3)], [-w / 2, 0, -1.2, w / 2, 0.9, 1.2], tex, rest=[-0.35, 0, 0], sized=True)
                elif kind == 'spines': add('v_spine%d' % i, back['name'], [round((i - 1) * 0.6, 3), y1 - 0.2, round(z, 3)], [-0.35, 0, -0.35, 0.35, 2.6 - 0.4 * i, 0.35], tex, rest=[-0.4, 0, 0])
                elif kind == 'crystals': add('v_crystal%d' % i, back['name'], [round((i - 1) * 0.9, 3), y1 - 0.2, round(z, 3)], [-0.8, 0, -0.8, 0.8, 2.6 - 0.5 * i, 0.8], tex, glow=True, rest=[(i - 1) * 0.25, 0, (i - 1) * 0.2])
                elif kind == 'fungus': add('v_fungus%d' % i, back['name'], [round((i - 1) * (x1 - x0) * 0.22, 3), y1 - 0.1, round(z, 3)], [-(x1 - x0) * (0.26 - 0.04 * i), 0, -(x1 - x0) * (0.26 - 0.04 * i), (x1 - x0) * (0.26 - 0.04 * i), (x1 - x0) * 0.16, (x1 - x0) * (0.26 - 0.04 * i)], tex, sized=True)
                elif kind == 'sail': add('v_sail', back['name'], [0, y1 - 0.2, round((z0 + z1) / 2, 3)], [-0.25, 0, -(z1 - z0) * 0.35, 0.25, 3.2, (z1 - z0) * 0.35], tex, sized=True)
        elif slot == 'crest' and head:
            x0, y0, z0, x1, y1, z1 = head['box']
            if kind == 'horns':
                for s, nm in ((1, 'R'), (-1, 'L')): add('v_horn' + nm, head['name'], [round(s * (x1 - x0) * 0.3, 3), y1 - 0.3, round(z0 * 0.4, 3)], [-0.45, 0, -0.45, 0.45, 2.6, 0.45], tex, rest=[0.5, 0, -s * 0.35])
            elif kind == 'frill': add('v_frill', head['name'], [0, (y0 + y1) / 2, z1 - 0.2], [-(x1 - x0) * 0.9, -(y1 - y0) * 0.6, 0, (x1 - x0) * 0.9, (y1 - y0) * 0.9, 0.3], tex, rest=[-0.25, 0, 0], sized=True)
            elif kind == 'feelers':
                for s, nm in ((1, 'R'), (-1, 'L')): add('v_feeler' + nm, head['name'], [round(s * (x1 - x0) * 0.25, 3), y1 - 0.2, z0 + 0.4], [-0.2, 0, -0.2, 0.2, 3.4, 0.2], tex, rest=[-0.6, 0, -s * 0.3])
        elif slot == 'core' and back:   # a glowing heart set in its chest, a crystal standing out of it
            x0, y0, z0, x1, y1, z1 = back['box']
            add('v_crystal_core', back['name'], [0, round(y0 + (y1 - y0) * 0.62, 3), round(z0 + 0.2, 3)], [-0.7, -0.7, -1.6, 0.7, 0.7, 0], tex, glow=True)
        elif slot == 'shoulders' and plan.get('shoulders'):
            for s, nm in zip((1, -1), plan['shoulders']):
                a = byName.get(nm)
                if not a: continue
                x0, y0, z0, x1, y1, z1 = a['box']
                for i in range(2 if kind == 'crystals' else 1):
                    if kind == 'crystals': add('v_sh%s%d' % (nm, i), nm, [round((x0 + x1) / 2 + s * 0.6 * i, 3), y1 - 0.3, round(-0.8 + 1.6 * i, 3)], [-0.9, 0, -0.9, 0.9, 3.4 - 1.0 * i, 0.9], tex, glow=True, rest=[0.15 * (i * 2 - 1), 0, s * 0.35])
                    else: add('v_sh%s' % nm, nm, [round((x0 + x1) / 2, 3), y1 - 0.4, 0], [-(x1 - x0) * 0.7, 0, -(z1 - z0) * 0.7, (x1 - x0) * 0.7, 1.6, (z1 - z0) * 0.7], tex, rest=[0, 0, s * 0.3])
        elif slot == 'tail' and kind == 'club' and plan.get('tail') in byName:
            t = byName[plan['tail']]; x0, y0, z0, x1, y1, z1 = t['box']
            add('v_club', t['name'], [0, y0, (z0 + z1) / 2], [-1.3, -1.3, -1.3, 1.3, 1.3, 1.3], tex)
    # scaled as a whole (its hit box goes with it: the creature's w and h)
    m['scale'] = round(m.get('scale', 1) * k, 3)
    m['parts'] = parts
    for p in parts:
        p['pivot'] = [round(v / 16, 5) for v in p['at']]; p['min'] = [round(v / 16, 5) for v in p['box'][:3]]; p['max'] = [round(v / 16, 5) for v in p['box'][3:]]
    if g.get('parts', {}).get('back'): m['post'] = ''   # (no sitting pose with things on its back)
    models[key] = m
    return m

def size_class(h):
    for top, name, hp, dmg, xp in SIZES:
        if h < top: return name, hp, dmg, xp
    return SIZES[-1][1:]

def build_mob(mobs, key, plan, g, model):
    base = mobs[plan['mob']]
    m = copy.deepcopy(base)
    for k in ('variantDefs', 'tame', 'farm', 'food', 'name', 'paintedNether', 'endLands', 'roosts', 'frogTongue', 'swims', 'amphibious', 'swimSpeed', 'lands',
              'special', 'spawnIn', 'prey', 'ride', 'mount', 'pecker', 'snake', 'deathBlast', 'tint', 'water', 'flyer'):
        m.pop(k, None)
    if m.get('carry') == 'pet':   # (carried as a pet is for a creature you can tame; the kit's aren't tamed: a hound, a shell grazer stay wild)
        m.pop('carry', None); m.pop('carryScale', None)
    for k, v in ROLES[g['role']].items():
        if v is None: m.pop(k, None)
        else: m[k] = v
    role = ROLES[g['role']]
    body = mobs.get(plan['base'], base)   # (its size from the body it's built on: a golem's frame, a moth's)
    h = body.get('h', 1) * g['size']
    cls, hp, dmg, xp = size_class(h)
    tier = g.get('tier', 1)
    hp = hp * TIER_HP[tier] * (1.2 if g['role'] in ('hunter', 'stalker') else 1)
    m.update({'model': key, 'label': g['label'], 'hp': round(hp), 'w': round(body.get('w', 0.5) * g['size'], 3), 'h': round(h, 3),
              'xp': max(1, round(xp * (1 + 0.25 * (tier - 1)))), 'spaceLife': True, 'planetLife': True, 'lifeKit': {'plan': g['plan'], 'seed': g['seed'], 'size': cls}})
    if role.get('hostile') or g['role'] in ('neutral', 'curler', 'ambusher', 'rooted'):
        m['damage'] = round(dmg * TIER_DMG[tier], 1) if g['role'] != 'curler' else round(dmg * 0.5, 1)
    else: m.pop('damage', None)
    for k, v in g.get('mob', {}).items():
        if v is None: m.pop(k, None)
        else: m[k] = v
    # its drops: meat and hide by size, then a roll for each part, then the world's danger's extra roll
    hides = {'tiny': 0, 'small': 1, 'medium': 2, 'large': 3, 'huge': 4}[cls]
    drops = [] if g['role'] in ('rooted', 'blob') or g['plan'] in ('wisp', 'blob', 'moth') else [['alien_meat', 0, max(1, hides), 0.8], ['alien_hide', 0, max(1, hides), 0.6]]
    for slot, kind in g.get('parts', {}).items():
        kind = 'glow' if slot == 'glow' else kind
        if kind in PART_DROPS:
            d = list(PART_DROPS[kind])
            if d[0] == '@crystal': d[0] = g.get('crystal', 'storm_glass')
            drops.append(d)
    drops += g.get('drops', [])
    m['drops'] = drops
    mobs[key] = m
    return m
