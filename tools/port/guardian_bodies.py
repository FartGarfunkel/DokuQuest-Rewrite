#!/usr/bin/env python3
"""tools/port/guardian_bodies.py — the fragment guardians' own bodies (tools/port/fragments.py calls it): each guardian's
rig (data/models.json: its parts, pivots and boxes, the joints it moves by) and its materials (data/textures/entity/),
for the sculpted low-poly bodies the game builds on them (src/assets/creature_lowpoly_guardians*.cpp) and the poses laid
over their walks (src/sim/guardian_pose.cpp: jaws, petals, plates, lures, vents).

Each body is drawn at the pack's own density: its materials are the DokuQuest Base pack's block and creature pictures
(basalt, magma, sandstone, ice, calcite, amethyst, mushroom, iron...) turned to the guardian's world's palette along the
pack's own ramps, laid on the sculpted shapes a picture a block (Loft::tile). Pixels that glow (lava in a seam, a core's
light) are listed in data/creature_glow.json.

The guardians keep the sizes the fight was built for (data/mobs.json w and h, from the creature kit's bodies): each rig
is drawn to that height (its 'scale'), so every blow, reach and hit box of the fight is as it was.

Rigs are written in model pixels ('at', 'box'; pivot/min/max are those over 16), the model facing -z."""
from starting_system import recolour, mix, lum, clamp, ramp, at_ramp

# ------------------------------------------------------------------ rigs
class Rig:
    def __init__(self, rig, top_px, h_blocks, hipY, post='guardian', **extra):
        # (scale: its top drawn at 0.96 of its hit box's height, so the body fills the box the fight was built on)
        self.m = {'rig': rig, 'scale': round(h_blocks * 0.96 * 16 / top_px, 4), 'height': top_px, 'hipY': hipY, 'post': post, 'parts': []}
        self.m.update(extra)
        self.names = set()
    def add(self, name, parent, at, box, tex, **kw):
        assert name not in self.names, name
        assert parent is None or parent in self.names, (name, parent)
        self.names.add(name)
        p = {'name': name, 'parent': parent, 'at': [round(v, 4) for v in at], 'box': [round(v, 4) for v in box], 'tex': tex}
        p.update({k: v for k, v in kw.items() if v is not None})
        p['pivot'] = [round(v / 16, 6) for v in p['at']]
        p['min'] = [round(v / 16, 6) for v in p['box'][:3]]
        p['max'] = [round(v / 16, 6) for v in p['box'][3:]]
        self.m['parts'].append(p)
        return p
    def pair(self, name, parent, at, box, tex, rest=None, mirror_parent=True, **kw):
        """a part on the right (+x, name R) and its mirror on the left (name L): its x, its box and its turns about y and z
        mirrored; a parent named ...R takes its own ...L"""
        x0, y0, z0, x1, y1, z1 = box
        for s, nm in ((1, 'R'), (-1, 'L')):
            par = parent
            if parent and mirror_parent and parent.endswith('R') and s < 0: par = parent[:-1] + 'L'
            r = None if rest is None else [rest[0], rest[1] * s, rest[2] * s]
            b = box if s > 0 else [-x1, y0, z0, -x0, y1, z1]
            kk = dict(kw)
            for k in ('role', 'limb'):
                if isinstance(kk.get(k), str) and kk[k].endswith('R') and s < 0: kk[k] = kk[k][:-1] + 'L'
            self.add(name + nm, par, [at[0] * s, at[1], at[2]], b, tex, rest=r, side=s, **kk)
    def model(self): return self.m

def faces(all_, top=None, bottom=None, front=None, back=None):
    t = {'all': all_}
    if top: t['top'] = top
    if bottom: t['bottom'] = bottom
    if front: t['front'] = front
    if back: t['back'] = back
    return t

# ------------------------------------------------------------------ materials
def quantise(im, cols):
    """every visible pixel to the nearest of cols (a glowing material painted in a few exact colours, so the glow list names them)"""
    im = im.copy(); px = im.load(); W, H = im.size
    for y in range(H):
        for x in range(W):
            c = px[x, y]
            if c[3] == 0: continue
            best = min(cols, key=lambda q: (q[0] - c[0]) ** 2 + (q[1] - c[1]) ** 2 + (q[2] - c[2]) ** 2)
            px[x, y] = (best[0], best[1], best[2], c[3])
    return im

def hexes(cols): return ['%02x%02x%02x' % tuple(int(v) for v in c[:3]) for c in cols]

def lava_veins(P, rock_target, lava_lo, lava_hi, src='block/magma'):
    """the pack's magma: its dark stones turned to the guardian's rock, its glowing cracks to its lava in three exact
    colours (listed to glow): rock plates with lava between them"""
    im = P.pic(src).convert('RGBA'); px = im.load(); W, H = im.size
    hot = lambda x, y, c: c[0] > 150 and c[0] > c[2] + 60   # (the cracks: hot orange and yellow)
    rock = recolour(im, rock_target, lambda x, y, c: not hot(x, y, c))
    lava = [lava_lo, mix(lava_lo, lava_hi, 0.5), lava_hi]
    out = rock.copy(); op = out.load(); rp = im.load()
    for y in range(H):
        for x in range(W):
            c = rp[x, y]
            if c[3] and hot(x, y, c):
                k = max(0.0, min(1.0, (lum(c) - 110) / 110))
                op[x, y] = tuple(int(v) for v in lava[0 if k < 0.34 else 1 if k < 0.67 else 2]) + (255,)
    return out, lava

def tint(im, target, spread=0.55, outline=34):
    """the picture turned to target along the pack's ramp, keeping its own light and shade: each pixel placed on the ramp
    by how far it is from the picture's middle tone, at `spread` of the ramp's reach (a quiet picture stays quiet; the
    ramp stretched over a near-flat one would paint noise that isn't there)"""
    im = im.convert('RGBA').copy(); px = im.load(); W, H = im.size
    sel = [(x, y) for y in range(H) for x in range(W) if px[x, y][3] > 0]
    if not sel: return im
    ls = sorted(lum(px[x, y]) for x, y in sel)
    med, lo, hi = ls[len(ls) // 2], ls[int(len(ls) * 0.04)], ls[min(len(ls) - 1, int(len(ls) * 0.97))]
    span = max(48.0, hi - lo)   # (the ramp's reach: a picture spread over less than this keeps its quiet)
    r = ramp(target)
    for x, y in sel:
        c = px[x, y]; l = lum(c)
        k = max(0.0, min(1.0, 0.5 + (l - med) / span * spread * 2))
        out = mix(c, r[0], 0.6) if l < outline else at_ramp(r, k)
        px[x, y] = (clamp(out[0]), clamp(out[1]), clamp(out[2]), c[3])
    return im

class Mats:
    """a guardian's pictures: name -> image, and its glowing pixels (data/creature_glow.json)"""
    def __init__(self, key, P):
        self.key, self.P, self.pics, self.glow = key, P, {}, {}
    def name(self, n): return '%s_%s' % (self.key, n)
    def put(self, n, im, glow=None):
        self.pics[self.name(n)] = im
        if glow is not None: self.glow[self.name(n)] = glow
        return self.name(n)
    def turn(self, n, src, target, spread=0.55):
        return self.put(n, tint(self.P.pic(src), target, spread))

# ------------------------------------------------------------------ 3: the Forge Titan, a lava colossus
def forge_titan(P, pal, h):
    main, belly, accent, glow = pal
    M = Mats('g_titan', P)
    rock = M.turn('rock', 'block/smooth_basalt', mix(main, (88, 80, 74), 0.45), 0.5)
    crag = M.turn('crag', 'block/smooth_basalt', mix(main, (80, 72, 66), 0.4), 0.45)
    plate = M.turn('plate', 'block/blackstone', mix(main, (50, 44, 44), 0.3), 0.4)
    top = M.turn('top', 'block/basalt_top', mix(main, (82, 74, 68), 0.3))
    veins, lava = lava_veins(P, mix(main, (64, 56, 52), 0.3), accent, glow)
    seam = M.put('seam', veins, [[c, 255] for c in hexes(lava)])
    core = M.turn('core', 'block/shroomlight', glow)
    R = Rig('biped', 31.0, h, 12.0, bodyDepth=9, heavy=True, armsReach=False)
    # legs: short thick pillars on wide stone feet
    R.pair('leg', None, (3.9, 12.0, 1.0), (-2.4, -6.4, -2.5, 2.4, 0.8, 2.5), faces(crag, top=top), role='legR', limb='legR')
    R.pair('shin', 'legR', (0, -6.4, 0), (-2.7, -5.6, -4.2, 2.7, 0.5, 2.8), faces(crag, top=top, front=seam), role='shinR', limb='legR')
    # the trunk leans forward: a narrow waist under a great chest of lava-veined stone, a hump of back over it
    R.add('body', None, (0, 12.0, 1.0), (-7.0, -1.0, -4.4, 7.0, 12.4, 4.6), faces(rock, top=top, front=seam), role='body', rest=[-0.24, 0, 0])
    R.add('pelvis', 'body', (0, 0, 0.2), (-4.8, -3.2, -3.2, 4.8, 1.8, 3.2), faces(crag, front=seam))
    # the head juts out in front of the shoulders, looking up from under its brow
    R.add('head', 'body', (0, 11.0, -4.6), (-3.3, -1.8, -5.6, 3.3, 4.2, 1.4), faces(plate, top=crag, front=crag), role='head', limb='head', rest=[0.3, 0, 0])
    R.add('jaw', 'head', (0, -0.9, -0.9), (-3.0, -2.6, -4.6, 3.0, 0.4, 0.8), faces(crag, top=seam))
    # the arms: out from the shoulders, the elbows bent, forearms swelling to fists near the ground
    R.pair('arm', 'body', (8.0, 9.0, -0.4), (-2.3, -8.0, -2.4, 2.3, 1.7, 2.4), faces(crag, top=top), role='armR', limb='armR', rest=[0.3, 0, 0.16])
    R.pair('fore', 'armR', (0, -8.0, 0), (-3.4, -10.2, -3.6, 3.4, 0.6, 3.4), faces(crag, bottom=plate, front=seam), role='foreR', limb='armR', rest=[0.32, 0, -0.1])
    R.pair('pad', 'armR', (0.5, 0.2, 0), (-2.7, -2.0, -2.9, 2.9, 2.6, 2.9), faces(plate, top=plate))
    # the back's two vents, raked back, their lids lifting while it stands open (sim/guardian_pose.cpp)
    R.pair('vent', 'body', (2.6, 10.2, 3.4), (-1.5, -0.6, -1.5, 1.5, 3.8, 1.5), faces(rock, top=top), rest=[1.0, 0, -0.25])
    R.pair('lid', 'ventR', (0, 3.8, -1.5), (-1.7, 0, 0, 1.7, 1.0, 3.0), faces(plate))
    # the heart, and the two plates over it that swing open
    R.add('core', 'body', (0, 7.2, -3.9), (-2.6, -3.0, -1.2, 2.6, 3.0, 0.4), core, glow=True)
    R.pair('chest', 'body', (3.2, 7.2, -4.1), (-3.4, -3.6, -1.4, 0.2, 3.6, 0.3), faces(plate, front=plate))
    return R.model(), M

# ------------------------------------------------------------------ 1: the Dune Maw, a great worm of the dunes
MAW_SEGS = 10
def dune_maw(P, pal, h):
    main, belly, accent, glow = pal
    M = Mats('g_maw', P)
    plate = M.turn('plate', 'block/sandstone_top', mix(main, accent, 0.1), 0.5)
    rim = M.turn('rim', 'block/terracotta', mix(main, accent, 0.5), 0.5)
    under = M.turn('belly', 'block/cut_sandstone', belly, 0.5)
    flesh = M.turn('flesh', 'block/nether_wart_block', mix(main, (120, 34, 40), 0.6))
    throat = M.turn('throat', 'block/shroomlight', glow)
    R = Rig('maw', 14.0, h, 6.0)
    # the head: an armoured dome flaring past the body, four jaws round its mouth that close to a beak and open on a ring
    # of teeth round a glowing gullet
    R.add('head', None, (0, 0, 0), (-8.4, 0, -9.6, 8.4, 14.0, 3.0), faces(plate, top=plate, bottom=under, front=rim), role='mhead', limb='head')
    R.add('throat', 'head', (0, 7.0, -9.2), (-4.6, -4.6, -1.2, 4.6, 4.6, 0.2), throat, glow=True)
    # (each jaw: its outside the worm's darker plates, its inside the mouth's flesh: +x -x top bottom back front)
    R.add('jawT', 'head', (0, 11.6, -9.0), (-6.0, -1.8, -10.5, 6.0, 1.6, 0.4), [rim, rim, rim, flesh, rim, rim], rest=[-0.36, 0, 0])
    R.add('jawB', 'head', (0, 2.4, -9.0), (-6.0, -1.6, -10.5, 6.0, 1.8, 0.4), [rim, rim, flesh, rim, rim, rim], rest=[0.36, 0, 0])
    R.add('jawR', 'head', (6.0, 7.0, -9.0), (-1.8, -4.6, -10.5, 1.6, 4.6, 0.4), [rim, flesh, rim, rim, rim, rim], rest=[0, 0.38, 0], side=1)
    R.add('jawL', 'head', (-6.0, 7.0, -9.0), (-1.6, -4.6, -10.5, 1.8, 4.6, 0.4), [flesh, rim, rim, rim, rim, rim], rest=[0, -0.38, 0], side=-1)
    # the body: ringed segments, each a little smaller, down to a spiked tail
    par, z = 'head', 2.4
    for i in range(1, MAW_SEGS + 1):
        k = (i - 1) / (MAW_SEGS - 1)
        w, hh, ln = 6.6 - 3.9 * k ** 1.2, 12.0 - 7.2 * k ** 1.2, 7.4 - 1.6 * k
        R.add('seg%d' % i, par, (0, 0, z), (-w, 0, -0.6, w, hh, ln), faces(plate, top=plate, bottom=under, front=rim, back=rim), role='seg')
        par, z = 'seg%d' % i, ln - 0.6
    return R.model(), M

# ------------------------------------------------------------------ 2: the Hollow Mother, a brood-mother of the ice
def hollow_mother(P, pal, h):
    main, belly, accent, glow = pal
    M = Mats('g_mother', P)
    chitin = M.turn('chitin', 'block/deepslate', mix(main, accent, 0.55), 0.35)
    leg = M.turn('leg', 'block/smooth_basalt', mix(main, accent, 0.62), 0.4)
    shell = M.turn('shell', 'block/blue_ice', mix(belly, main, 0.35), 0.4)
    sac = M.turn('sac', 'block/shroomlight', glow)
    R = Rig('spider', 22.0, h, 9.0)
    R.add('thorax', None, (0, 9.0, 0), (-4.6, -3.4, -4.6, 4.6, 3.6, 4.6), faces(chitin, top=shell), role='sbody')
    R.add('abdomen', 'thorax', (0, 1.6, 3.8), (-8.0, -6.4, -1.2, 8.0, 7.6, 19.0), faces(shell, top=shell, bottom=chitin, front=chitin), role='abdomen', rest=[0.12, 0, 0])
    R.add('sac', 'abdomen', (0, -6.0, 8.0), (-4.2, -3.2, -4.6, 4.2, 1.2, 5.2), sac, glow=True)
    R.add('head', 'thorax', (0, 0.4, -4.4), (-4.0, -3.4, -6.4, 4.0, 3.8, 0.6), faces(chitin, top=shell, front=chitin), role='shead', limb='head')
    R.pair('fang', 'head', (1.7, -1.9, -5.6), (-1.2, -4.6, -1.4, 1.2, 0.6, 1.2), faces(chitin), rest=[0.25, 0, 0])
    R.pair('palp', 'head', (3.1, -1.4, -4.2), (-0.9, -0.9, -5.4, 0.9, 0.9, 0.4), faces(leg), rest=[0.5, 0.25, 0])
    spread = [0.75, 0.26, -0.26, -0.75]
    for i in range(4):
        zz = -2.9 + i * 1.95
        for s, nm in ((1, 'R'), (-1, 'L')):
            R.add('sleg%s%d' % (nm, i), 'thorax', (4.0 * s, 0, zz), (0, -1.4, -1.4, 11.0, 1.4, 1.4) if s > 0 else (-11.0, -1.4, -1.4, 0, 1.4, 1.4),
                  faces(leg, top=chitin), rest=[0, spread[i] * s, 0.55 * s], role='sleg', limb='sleg%s%d' % (nm, i), side=s, idx=i)
            R.add('sshin%s%d' % (nm, i), 'sleg%s%d' % (nm, i), (11.0 * s, 0, 0), (-1.3, -15.0, -1.3, 1.3, 0.4, 1.3),
                  faces(leg, top=chitin), rest=[0, 0, 0.35 * s], role='sshin', limb='sleg%s%d' % (nm, i), side=s, idx=i)
    return R.model(), M

BODIES = {'dune_maw': dune_maw, 'hollow_mother': hollow_mother, 'forge_titan': forge_titan}

def body(key, P, pal, h):
    """(model, Mats) for a guardian with a body of its own here; None for one still on its kit body"""
    f = BODIES.get(key)
    return f(P, pal, h) if f else None
