#!/usr/bin/env python3
"""tools/port/ship_skin_paint.py — the pictures the rooms' low-poly skin and the props are painted with
(docs/research/DIRECTION_NOTES.md B5, "On texture"): purpose-made ship pictures at the game's 32 pixels a block, in the kit's
palette (tools/port/ship_kit_paint.py). Never stone or planks: metal plates, carbon, cloth, leather and a ship's wood are
painted here from scratch.

How the skin lays them (render/skin_mesh.cpp):
  sk_skin_skirt            the wall's dark foot, 0..0.5 up: its rows 16..31 (tileable along the wall)
  sk_skin_lower_l/m/r      the lower panel, 0.5..1.4 up (rows 3..31), one plate three blocks long: its left end, middle,
                           right end
  sk_skin_upper_l/m/r      the upper band: two portrait plates over three blocks (the joint in the middle one); rows 0..7
                           its top edge, 8..23 a middle that repeats for a taller room, 24..31 its foot
  sk_skin_wood_l/m/r       the same in a cabin: wood infill in a dark frame
  sk_skin_ceil_[lmr][ab]   a ceiling plate three blocks by two: its six pieces
  sk_skin_plate_[tb][lr]   a deck's light plate two by two, a rivet in each corner
  sk_skin_rib              a heavy light rib's face, its lightening slot (tileable up it)
  sk_leather, sk_blanket   the seats' cushions; a berth's blanket
Used by tools/port/ship_kit.py (each picture its own seed, so painting one never changes another)."""
import importlib.util, pathlib, random
from PIL import Image

_sp = importlib.util.spec_from_file_location('ship_kit_paint', pathlib.Path(__file__).with_name('ship_kit_paint.py'))
P = importlib.util.module_from_spec(_sp); _sp.loader.exec_module(P)
S, PAL, hx, px, rect, shade = P.S, P.PAL, P.hx, P.px, P.rect, P.shade

DARK, DARK_HI, DARK_LO = hx('2B3036'), hx('4C535B'), hx('1E2226')     # dark metal: the plates
MID, MID_HI = hx('3A4047'), hx('565D66')                              # its lighter grade: the upper band
LIGHT, LIGHT_HI, LIGHT_LO = hx('8C939A'), hx('B4BAC0'), hx('646B73')  # light metal: ribs, deck plates
SEAM = PAL['seam']
WOOD, WOOD_HI, WOOD_LO, WOOD_GRAIN = hx('7A5630'), hx('9A7240'), hx('5C3F22'), hx('6A4A28')

def _seed(name): return random.Random(sum(ord(c) * (i + 7) for i, c in enumerate(name)))

def _brushed(rng, base, amount=4, vertical=False):
    im = Image.new('RGBA', (S, S))
    lines = [(rng.random() - 0.5) * amount for _ in range(S)]
    for y in range(S):
        for x in range(S):
            n = lines[x if vertical else y] + (rng.random() - 0.5) * amount
            im.putpixel((x, y), tuple(max(0, min(255, int(v + n))) for v in base) + (255,))
    return im

def _hline(im, x0, x1, y, c):
    for x in range(x0, x1 + 1): px(im, x, y, c)
def _vline(im, x, y0, y1, c):
    for y in range(y0, y1 + 1): px(im, x, y, c)
def _rivet(im, x, y, hi, lo):
    px(im, x, y, hi); px(im, x + 1, y, shade(hi, 0.85)); px(im, x, y + 1, shade(lo, 1.2)); px(im, x + 1, y + 1, lo)

def skirt():
    rng = _seed('skirt'); im = _brushed(rng, DARK_LO, 3)
    _hline(im, 0, S - 1, 16, DARK_HI); _hline(im, 0, S - 1, 17, DARK); _hline(im, 0, S - 1, 31, SEAM)
    for x in range(0, S, 8):   # kick-plate slots, scuffs low down
        rect(im, x + 2, 22, x + 5, 23, SEAM); px(im, x + 2, 22, shade(DARK_LO, 0.7))
    for _ in range(6):
        x, y = rng.randrange(S), rng.randrange(25, 30); px(im, x, y, shade(DARK_LO, 1.35)); px(im, x + 1, y, shade(DARK_LO, 1.2))
    return im

def lower(part):   # rows 3..31: 0.9 high; one plate over three blocks
    rng = _seed('lower' + part); im = _brushed(rng, DARK, 4)
    for y in range(0, 3): _hline(im, 0, S - 1, y, SEAM)
    _hline(im, 0, S - 1, 3, SEAM); _hline(im, 0, S - 1, 4, DARK_HI); _hline(im, 0, S - 1, 31, DARK_LO); _hline(im, 0, S - 1, 30, shade(DARK, 0.85))
    _hline(im, 0, S - 1, 17, SEAM); _hline(im, 0, S - 1, 18, shade(DARK_HI, 0.8))   # the recessed line across it
    if part == 'l':
        _vline(im, 0, 3, 31, SEAM); _vline(im, 1, 4, 30, DARK_HI)
        for y in (7, 27): _rivet(im, 4, y, DARK_HI, SEAM)
    if part == 'r':
        _vline(im, 31, 3, 31, SEAM); _vline(im, 30, 4, 30, DARK_LO)
        for y in (7, 27): _rivet(im, 26, y, DARK_HI, SEAM)
    if part == 'm':   # a louvred vent and a stencil plate in the middle
        rect(im, 6, 21, 25, 28, SEAM)
        for y in range(22, 28, 2): _hline(im, 7, 24, y, MID)
        rect(im, 10, 8, 21, 13, MID); _hline(im, 10, 21, 14, SEAM)
        for i, x in enumerate(range(11, 21)):
            if i % 3 != 2: px(im, x, 10, PAL['hazard'] if i < 3 else LIGHT_LO); px(im, x, 11 + (i % 2), LIGHT_LO)
    return im

def upper(part, wood=False):   # rows 0..7 top edge, 8..23 the middle (repeats), 24..31 foot; two plates over three blocks
    rng = _seed(('wood' if wood else 'upper') + part)
    base, hi, lo = (WOOD, WOOD_HI, WOOD_LO) if wood else (MID, MID_HI, DARK_LO)
    im = _brushed(rng, base, 6 if wood else 4, vertical=True)
    if wood:   # boards up it, 8 px wide, grain lines, the odd knot
        for x in range(S):
            for y in range(S):
                if x % 8 == 0: px(im, x, y, WOOD_LO)
                elif (x * 7 + y // 5) % 11 == 0: px(im, x, y, WOOD_GRAIN)
        kx, ky = rng.randrange(2, 7) + 8 * rng.randrange(4), rng.randrange(10, 20)
        px(im, kx, ky, WOOD_LO); px(im, kx + 1, ky, WOOD_GRAIN)
    frame, fhi = (DARK, DARK_HI)
    # the top edge and the foot: a frame bar in dark metal (wood sits in metal), bevelled
    for y in range(0, 3): _hline(im, 0, S - 1, y, frame if wood else hi if y == 2 else SEAM)
    _hline(im, 0, S - 1, 3, fhi if wood else hi); _hline(im, 0, S - 1, 4, shade(base, 1.1))
    for y in range(29, 32): _hline(im, 0, S - 1, y, frame if wood else SEAM)
    _hline(im, 0, S - 1, 28, shade(base, 0.7)); _hline(im, 0, S - 1, 27, shade(base, 0.85))
    def edge(x, left):
        for xx in ((x, x + 1, x + 2) if left else (x - 2, x - 1, x)): _vline(im, xx, 0, S - 1, frame if wood else SEAM)
        _vline(im, x + 3 if left else x - 3, 0, S - 1, fhi if left else shade(base, 0.75))
    if part == 'l': edge(0, True)
    if part == 'r': edge(S - 1, False)
    if part == 'm':   # the joint between the two plates
        for xx in (15, 16): _vline(im, xx, 0, S - 1, frame if wood else SEAM)
        _vline(im, 14, 0, S - 1, shade(base, 0.75)); _vline(im, 17, 0, S - 1, fhi)
    for (x, y) in ((5, 6), (26, 6), (5, 24), (26, 24)):   # rivets in the plate's corners (on the caps only)
        if (part == 'l' and x < 16) or (part == 'r' and x > 16) or (part == 'm'):
            _rivet(im, x if part != 'm' else (11 if x < 16 else 20), y, fhi, SEAM)
    return im

def ceiling(col, row):   # a plate three blocks (col l/m/r) by two (row a/b)
    rng = _seed('ceil' + col + row); im = _brushed(rng, DARK, 3)
    if row == 'a': _hline(im, 0, S - 1, 0, SEAM); _hline(im, 0, S - 1, 1, DARK_HI)
    else: _hline(im, 0, S - 1, 31, SEAM); _hline(im, 0, S - 1, 30, DARK_LO)
    if col == 'l': _vline(im, 0, 0, S - 1, SEAM); _vline(im, 1, 0, S - 1, DARK_HI)
    if col == 'r': _vline(im, 31, 0, S - 1, SEAM); _vline(im, 30, 0, S - 1, DARK_LO)
    if col == 'm':   # a square vent where the two rows meet
        y0 = 22 if row == 'a' else 0
        rect(im, 8, y0, 23, y0 + 9, SEAM)
        for x in range(9, 23, 2): _vline(im, x, y0 + 1 if row == 'b' else y0 + 1, y0 + 8, MID)
    for (x, y) in ((3, 3), (27, 3), (3, 27), (27, 27)):
        if ((col == 'l' and x < 16) or (col == 'r' and x > 16)) and ((row == 'a' and y < 16) or (row == 'b' and y > 16)): _rivet(im, x, y, DARK_HI, SEAM)
    return im

def deck_plate(tb, lr):   # a 2 x 2 light plate: this quarter's corner gets the rivet and the seam
    rng = _seed('plate' + tb + lr); im = _brushed(rng, hx('6E757D'), 5)
    for y in range(S):
        for x in range(S):
            if (x // 3 + y // 3) % 7 == 0 and rng.random() < 0.6: px(im, x, y, shade(hx('6E757D'), 1.07))   # a tread of diamond bumps
    if tb == 't': _hline(im, 0, S - 1, 0, SEAM); _hline(im, 0, S - 1, 1, LIGHT)
    else: _hline(im, 0, S - 1, 31, SEAM); _hline(im, 0, S - 1, 30, LIGHT_LO)
    if lr == 'l': _vline(im, 0, 0, S - 1, SEAM); _vline(im, 1, 0, S - 1, LIGHT)
    else: _vline(im, 31, 0, S - 1, SEAM); _vline(im, 30, 0, S - 1, LIGHT_LO)
    rx, ry = (4 if lr == 'l' else 26), (4 if tb == 't' else 26)
    _rivet(im, rx, ry, LIGHT_HI, SEAM)
    return im

def rib():
    rng = _seed('rib'); im = _brushed(rng, LIGHT, 5, vertical=True)
    _vline(im, 0, 0, S - 1, LIGHT_LO); _vline(im, 1, 0, S - 1, LIGHT_HI); _vline(im, 31, 0, S - 1, LIGHT_LO); _vline(im, 30, 0, S - 1, shade(LIGHT, 0.85))
    rect(im, 12, 4, 19, 27, SEAM); _vline(im, 11, 4, 27, LIGHT_LO); _vline(im, 20, 4, 27, LIGHT_HI)   # the lightening slot
    _hline(im, 12, 19, 3, LIGHT_LO); _hline(im, 12, 19, 28, LIGHT_HI)
    for y in (1, 30): _rivet(im, 5, y if y == 1 else 29, LIGHT_HI, LIGHT_LO); _rivet(im, 25, y if y == 1 else 29, LIGHT_HI, LIGHT_LO)
    return im

def leather():
    rng = _seed('leather'); base = hx('6B4A32'); im = _brushed(rng, base, 6, vertical=False)
    for y in range(S):
        for x in range(S):
            if y % 8 == 0 or (x % 16 == 0 and y % 8 != 0): px(im, x, y, shade(base, 0.62))   # stitched quilting
            elif y % 8 == 1: px(im, x, y, shade(base, 1.18))
    return im

def blanket():
    rng = _seed('blanket'); base = hx('34486A'); im = _brushed(rng, base, 5)
    for y in range(S):
        for x in range(S):
            if (x + y) % 6 == 0: px(im, x, y, shade(base, 0.8))
            if y in (5, 6): px(im, x, y, hx('B07A3C') if y == 5 else shade(hx('B07A3C'), 0.75))   # its bronze band
    return im

def all_pictures():
    out = {'sk_skin_skirt': skirt(), 'sk_skin_rib': rib(), 'sk_leather': leather(), 'sk_blanket': blanket()}
    for part in 'lmr':
        out['sk_skin_lower_' + part] = lower(part)
        out['sk_skin_upper_' + part] = upper(part)
        out['sk_skin_wood_' + part] = upper(part, wood=True)
        for row in 'ab': out['sk_skin_ceil_' + part + row] = ceiling(part, row)
    for tb in 'tb':
        for lr in 'lr': out['sk_skin_plate_' + tb + lr] = deck_plate(tb, lr)
    return out

if __name__ == '__main__':   # a look at them all, 4x, into the scratch file given
    import sys
    pics = all_pictures(); keys = sorted(pics)
    sheet = Image.new('RGBA', (8 * S * 4, ((len(keys) + 7) // 8) * S * 4), (20, 20, 20, 255))
    for i, k in enumerate(keys): sheet.paste(pics[k].resize((S * 4, S * 4), Image.NEAREST), ((i % 8) * S * 4, (i // 8) * S * 4))
    sheet.save(sys.argv[1] if len(sys.argv) > 1 else 'skin_pictures.png'); print(len(keys), 'pictures')
