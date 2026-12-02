#!/usr/bin/env python3
"""tools/port/ship_skin_paint.py — the pictures the rooms' low-poly skin and the props are painted with
(docs/research/DIRECTION_NOTES.md B5, "On texture"), in the hand of the game's own art (the DokuQuest Base pack,
data/resourcepacks/DokuQuest Base): its tone ramps are sampled from the pack's iron, copper and spruce, and it is painted
the way the pack paints: near-black outlines, chunky bevelled frame bars lit from the top left, rivets with a glint, a soft
gloss across flat metal rather than noise, wood in streaky boards of several tones (taken from the pack's own spruce
boards, laid into ship pieces). Purpose-made ship pieces at the game's 32 pixels a block, never a block's picture reused.

How the skin lays them (render/skin_mesh.cpp):
  sk_skin_skirt            the wall's dark foot, 0..0.5 up: its rows 16..31 (tileable along the wall)
  sk_skin_lower_l/m/r      the lower panel, 0.5..1.4 up (rows 3..31), one plate three blocks long: its ends and middle
  sk_skin_upper_l/m/r      the upper band: two portrait plates over three blocks (the joint in the middle one); rows 0..7
                           its top edge, 8..23 a middle that repeats for a taller room, 24..31 its foot
  sk_skin_wood_l/m/r       the same in a cabin or a bridge: the ship's timber (the pack's dark oak boards, run upright) in a
                           dark steel frame, timber and iron; sk_skin_wlow_l/m/r its lower panel, the boards along the wall
  sk_ship_wood             the timber overhead (the pack's dark oak boards, lifted to a warm mid brown); sk_ship_beam the
                           beams across it, darker, iron-strapped; sk_ship_post a timber post up a wood-framed wall
  sk_skin_ceil_[lmr][ab]   a ceiling plate three blocks by two: its six pieces
  sk_skin_plate_[tb][lr]   a deck's light plate two by two, a rivet in each corner
  sk_skin_rib              a heavy light rib's face, its lightening slot (tileable up it)
  sk_skin_dark/light/twill/hazard   trim in dark and light steel, the aisle's twill, hazard edging
  sk_leather, sk_blanket, sk_ship_wood, sk_wood_crate, sk_container_*, sk_lantern_glow, sk_crt_casing   the props' materials
Used by tools/port/ship_kit.py."""
import colorsys, pathlib, random
from PIL import Image

S = 32
PACK = pathlib.Path(__file__).resolve().parents[2] / 'data' / 'resourcepacks' / 'DokuQuest Base' / 'assets' / 'minecraft' / 'textures' / 'block'

def hx(h):
    h = h.lstrip('#'); return (int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16))
def px(im, x, y, c):
    if 0 <= x < S and 0 <= y < S: im.putpixel((x, y), tuple(int(v) for v in c[:3]) + (255,))
def rect(im, x0, y0, x1, y1, c):
    for y in range(max(0, y0), min(S - 1, y1) + 1):
        for x in range(max(0, x0), min(S - 1, x1) + 1): px(im, x, y, c)
def mix(a, b, t): return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))
def shade(c, k): return tuple(max(0, min(255, v * k)) for v in c)

def _pack(name):
    p = PACK / (name + '.png')
    return Image.open(p).convert('RGBA') if p.exists() else None

def _ramp(name, fallback, n=5, tint=None, k=1.0):
    """The pack picture's tones, dark to light (luminance quantiles), optionally tinted toward a hue and scaled."""
    im = _pack(name)
    if im is None: return [hx(c) for c in fallback]
    cols = [im.getpixel((x, y))[:3] for y in range(im.size[1]) for x in range(im.size[0]) if im.getpixel((x, y))[3] > 200]
    cols.sort(key=lambda c: 0.3 * c[0] + 0.59 * c[1] + 0.11 * c[2])
    out = [cols[min(len(cols) - 1, int(q * (len(cols) - 1)))] for q in (0.03, 0.2, 0.5, 0.78, 0.97)][:n]
    if tint:
        th, _, ts = colorsys.rgb_to_hls(*[v / 255 for v in hx(tint)])
        out = [tuple(int(v * 255) for v in colorsys.hls_to_rgb(th, colorsys.rgb_to_hls(*[v / 255 for v in c])[1], ts)) for c in out]
    return [shade(c, k) for c in out]

# the tone ramps (outline, shadow, base, light, highlight), from the pack's own pictures
STEEL = _ramp('iron_block', ['1B1F24', '3D454E', '6E7A86', '9AA5B0', 'D0D7DD'], tint='5A6A7A')
DARK = [shade(c, k) for c, k in zip(STEEL, (0.8, 0.62, 0.56, 0.6, 0.62))]       # the ship's dark steel: walls and plates
MIDS = [shade(c, k) for c, k in zip(STEEL, (0.8, 0.7, 0.68, 0.72, 0.75))]       # its lighter grade: the upper band
LIGHT = STEEL                                                                  # light steel: ribs, deck plates, trim
COPPER = _ramp('copper_block', ['3A1A08', '7A3A14', 'B8642A', 'E08A44', 'FFC48A'])
SPRUCE = _pack('spruce_planks')
DOAK = _pack('dark_oak_planks')   # the ship's timber: the pack's dark oak boards (warm against the screens' cool)
TIMBER = _ramp('dark_oak_planks', ['1E120A', '3A2414', '5A3A22', '7A5232', '9A6E44'])
INK = (14, 16, 19)

def _gloss(im, ramp, x0=0, y0=0, x1=S - 1, y1=S - 1, lo=0.35, hi=0.62):
    """A flat face's soft gloss: base tone, lighter toward the top left, a faint diagonal sheen, a little grain."""
    rng = random.Random(x0 * 131 + y0 * 17 + x1)
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            t = ((x - x0) + (y - y0)) / max(1, (x1 - x0) + (y1 - y0))
            c = mix(ramp[3], ramp[2], min(1, t * 1.25)) if t < hi else mix(ramp[2], ramp[1], (t - hi) / (1 - hi) * lo)
            sheen = max(0.0, 1 - abs((x - x0) - (y - y0) * 0.6 - (x1 - x0) * 0.35) / 3.5) * 0.12
            c = mix(c, ramp[4], sheen)
            if rng.random() < 0.06: c = shade(c, 1.04 if rng.random() < 0.5 else 0.96)
            px(im, x, y, c)

def _bar(im, x0, y0, x1, y1, ramp, horizontal=True):
    """A chunky frame bar: outline, highlight, base, shadow (lit from the top left)."""
    rect(im, x0, y0, x1, y1, ramp[2])
    if horizontal:
        for x in range(x0, x1 + 1): px(im, x, y0, INK); px(im, x, y0 + 1, ramp[4]); px(im, x, y1 - 1, ramp[1]); px(im, x, y1, INK)
    else:
        for y in range(y0, y1 + 1): px(im, x0, y, INK); px(im, x0 + 1, y, ramp[4]); px(im, x1 - 1, y, ramp[1]); px(im, x1, y, INK)

def _rivet(im, x, y, ramp):
    for dx, dy, c in ((0, 0, ramp[3]), (1, 0, ramp[2]), (0, 1, ramp[2]), (1, 1, ramp[1]), (-1, 0, INK), (2, 0, INK), (0, -1, INK), (0, 2, INK), (-1, 1, INK), (2, 1, INK), (1, -1, INK), (1, 2, INK)):
        px(im, x + dx, y + dy, c)
    px(im, x, y, ramp[4])

def _new(): return Image.new('RGBA', (S, S))

def _wood_boards(im, x0, y0, x1, y1, vertical=True, k=1.0, src=None):
    """The pack's boards (spruce, or src) laid into a ship piece: its rows (turned to run up it when vertical), a dark joint
    between."""
    src = src or SPRUCE
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            if src is None: c = shade(hx('7A5630'), k)
            else:
                sx, sy = ((y - y0) % S, (x - x0) % S) if vertical else ((x - x0) % S, (y - y0) % S)
                c = shade(src.getpixel((sx, sy))[:3], k)
            px(im, x, y, c)

# ---- the skin

def skirt():
    im = _new(); _gloss(im, DARK, 0, 16, 31, 31); rect(im, 0, 0, 31, 15, DARK[1])
    for x in range(S): px(im, x, 16, INK); px(im, x, 17, DARK[4]); px(im, x, 18, DARK[3]); px(im, x, 31, INK); px(im, x, 30, DARK[0])
    for x in range(2, S, 8): rect(im, x, 23, x + 3, 25, INK); px(im, x, 26, DARK[3]); px(im, x + 1, 26, DARK[3])   # kick-plate slots
    return im

def lower(part):   # rows 3..31: 0.9 high; one plate over three blocks
    im = _new(); rect(im, 0, 0, 31, 2, DARK[0])
    _gloss(im, DARK, 0 if part == 'l' else -1, 3, 31, 31)
    _bar(im, 0, 3, 31, 6, DARK); _bar(im, 0, 28, 31, 31, DARK)
    for x in range(S): px(im, x, 17, INK); px(im, x, 18, DARK[3])   # the plate's middle seam
    if part == 'l': _bar(im, 0, 3, 3, 31, DARK, horizontal=False); _rivet(im, 6, 9, DARK); _rivet(im, 6, 23, DARK)
    if part == 'r': _bar(im, 28, 3, 31, 31, DARK, horizontal=False); _rivet(im, 24, 9, DARK); _rivet(im, 24, 23, DARK)
    if part == 'm':   # a louvred vent in a copper surround, a stencil plate
        _bar(im, 5, 19, 26, 27, COPPER)
        for y in range(21, 26, 2):
            for x in range(8, 24): px(im, x, y, INK); px(im, x, y + 1, DARK[2])
        rect(im, 9, 8, 22, 14, LIGHT[1]); rect(im, 10, 9, 21, 13, LIGHT[3])
        for i, x in enumerate(range(11, 21)):
            if i % 3 != 2: px(im, x, 11, INK if i > 2 else hx('F2C200'))
    return im

def lower_wood(part):   # the lower panel in a wood frame: the ship's timber laid along the wall in a dark iron frame
    im = _new(); rect(im, 0, 0, 31, 2, DARK[0])
    _wood_boards(im, 0, 3, 31, 31, vertical=False, k=1.4, src=DOAK)
    _bar(im, 0, 3, 31, 6, DARK); _bar(im, 0, 28, 31, 31, DARK)
    if part == 'l': _bar(im, 0, 3, 3, 31, DARK, horizontal=False); _rivet(im, 6, 9, DARK); _rivet(im, 6, 23, DARK)
    if part == 'r': _bar(im, 28, 3, 31, 31, DARK, horizontal=False); _rivet(im, 24, 9, DARK); _rivet(im, 24, 23, DARK)
    if part == 'm':   # an iron strap across the boards' middle, a brass plate on it
        _bar(im, 0, 16, 31, 19, DARK)
        _bar(im, 11, 14, 20, 21, COPPER)
        for x in range(13, 19, 2): px(im, x, 17, INK)
    return im

def upper(part, wood=False):   # rows 0..7 top edge, 8..23 the middle (repeats), 24..31 foot; two plates over three blocks
    im = _new()
    if wood: _wood_boards(im, 0, 0, 31, 31, vertical=True, k=1.5, src=DOAK)
    else: _gloss(im, MIDS, 0, 0, 31, 31, hi=0.7)
    fr = DARK if wood else MIDS
    _bar(im, 0, 0, 31, 4, fr); _bar(im, 0, 27, 31, 31, fr)
    if part == 'l': _bar(im, 0, 0, 4, 31, fr, horizontal=False)
    if part == 'r': _bar(im, 27, 0, 31, 31, fr, horizontal=False)
    if part == 'm': _bar(im, 13, 0, 18, 31, fr, horizontal=False)
    rv = DARK if wood else MIDS
    for (x, y) in {'l': ((7, 7), (7, 22)), 'r': ((23, 7), (23, 22)), 'm': ((9, 7), (21, 7), (9, 22), (21, 22))}[part]: _rivet(im, x, y, rv)
    return im

def ceiling(col, row):   # a plate three blocks (col l/m/r) by two (row a/b)
    im = _new(); _gloss(im, DARK, 0, 0, 31, 31, lo=0.5)
    if row == 'a': _bar(im, 0, 0, 31, 3, DARK)
    else: _bar(im, 0, 28, 31, 31, DARK)
    if col == 'l': _bar(im, 0, 0, 3, 31, DARK, horizontal=False)
    if col == 'r': _bar(im, 28, 0, 31, 31, DARK, horizontal=False)
    if col == 'm':   # a square vent where the two rows meet
        y0 = 21 if row == 'a' else 0
        _bar(im, 7, y0, 24, y0 + 10, DARK)
        for x in range(10, 22, 2):
            for y in range(y0 + 2, y0 + 9): px(im, x, y, INK)
    for (x, y) in ((6, 6), (25, 6), (6, 25), (25, 25)):
        if ((col == 'l' and x < 16) or (col == 'r' and x > 16)) and ((row == 'a' and y < 16) or (row == 'b' and y > 16)): _rivet(im, x, y, DARK)
    return im

DECK = [mix(a, b, 0.5) for a, b in zip(MIDS, LIGHT)]   # the deck's plates: between the mid grade and light steel

def deck_plate(tb, lr):   # a 2 x 2 deck plate (a deck is never the brightest thing in a room, nor the darkest): this
    # quarter's corner gets the rivet; a raised tread pattern
    im = _new(); _gloss(im, DECK, 0, 0, 31, 31, lo=0.5)
    for y in range(1, S, 6):
        for x in range((y // 6) % 2 * 3 + 1, S, 6): px(im, x, y, DECK[4]); px(im, x + 1, y + 1, DECK[1])
    if tb == 't': _bar(im, 0, 0, 31, 2, DECK)
    else: _bar(im, 0, 29, 31, 31, DECK)
    if lr == 'l': _bar(im, 0, 0, 2, 31, DECK, horizontal=False)
    else: _bar(im, 29, 0, 31, 31, DECK, horizontal=False)
    _rivet(im, 6 if lr == 'l' else 24, 6 if tb == 't' else 24, DECK)
    return im

def rib():
    im = _new(); _gloss(im, LIGHT, 0, 0, 31, 31, hi=0.75)
    _bar(im, 0, 0, 4, 31, LIGHT, horizontal=False); _bar(im, 27, 0, 31, 31, LIGHT, horizontal=False)
    rect(im, 12, 5, 19, 26, INK); rect(im, 13, 6, 18, 25, DARK[0])   # the lightening slot
    for y in range(5, 27): px(im, 11, y, LIGHT[1]); px(im, 20, y, LIGHT[4])
    _rivet(im, 15, 1, LIGHT); _rivet(im, 15, 29, LIGHT)
    return im

def trim(ramp):
    im = _new(); _gloss(im, ramp, 0, 0, 31, 31)
    for x in range(S): px(im, x, 0, INK); px(im, x, 1, ramp[4]); px(im, x, 31, INK)
    return im

def twill():   # the aisle's carbon twill, inked like the pack's weaves
    im = _new(); tones = [DARK[0], DARK[1], DARK[2], DARK[1]]
    for y in range(S):
        for x in range(S):
            c = tones[((x // 2) + (y // 2)) % 4]
            if ((x // 2) + (y // 2)) % 4 == 2 and (x + y) % 2 == 0: c = DARK[3]
            px(im, x, y, c)
    return im

def hazard():
    im = _new()
    for y in range(S):
        for x in range(S): px(im, x, y, hx('F2C200') if ((x + y) // 6) % 2 == 0 else (28, 26, 22))
    for x in range(S): px(im, x, 0, INK); px(im, x, 1, hx('FFE070')); px(im, x, 31, INK)
    return im

# ---- the props' materials

def leather():
    base = hx('6B4A32'); im = _new(); ramp = [shade(base, k) for k in (0.35, 0.65, 1.0, 1.25, 1.5)]
    _gloss(im, ramp, 0, 0, 31, 31)
    for y in range(S):
        for x in range(S):
            if y % 8 == 0 or (x % 16 == 0 and y % 8 != 0): px(im, x, y, ramp[0])   # tucked and buttoned
            elif y % 8 == 1: px(im, x, y, ramp[3])
    for y in range(4, S, 8):
        for x in range(8, S, 16): px(im, x, y, ramp[0]); px(im, x - 1, y - 1, ramp[4])
    return im

def blanket():
    base = hx('34486A'); im = _new(); ramp = [shade(base, k) for k in (0.4, 0.7, 1.0, 1.25, 1.5)]
    _gloss(im, ramp, 0, 0, 31, 31)
    for y in range(S):
        for x in range(S):
            if (x + y) % 6 == 0: px(im, x, y, ramp[1])
            if y in (5, 6, 7): px(im, x, y, COPPER[3] if y == 5 else COPPER[2] if y == 6 else COPPER[1])
    return im

def ship_wood():   # a ship's timber: the pack's dark oak boards, lifted to a warm mid brown (the ceilings, the bunks)
    im = _new(); _wood_boards(im, 0, 0, 31, 31, vertical=False, k=1.3, src=DOAK); return im

def ship_beam():   # a beam across the timber: one heavy dark board along it, inked, lit along its top edge, iron straps
    im = _new(); _wood_boards(im, 0, 0, 31, 31, vertical=False, k=0.95, src=DOAK)
    for x in range(S):
        px(im, x, 0, INK); px(im, x, 1, TIMBER[4]); px(im, x, 2, TIMBER[3]); px(im, x, 29, TIMBER[1]); px(im, x, 30, TIMBER[0]); px(im, x, 31, INK)
    for x0 in (3, 25):   # the straps: dark steel bands round it, a rivet in each
        _bar(im, x0, 0, x0 + 4, 31, DARK, horizontal=False); _rivet(im, x0 + 1, 7, DARK); _rivet(im, x0 + 1, 23, DARK)
    return im

def ship_post():   # a timber post up a wood-framed wall (the rib's place): one heavy dark board running up it, inked,
    # lit down its left edge, two iron bands across with a rivet each
    im = _new(); _wood_boards(im, 0, 0, 31, 31, vertical=True, k=1.25, src=DOAK)
    for y in range(S):
        px(im, 0, y, INK); px(im, 1, y, TIMBER[4]); px(im, 2, y, TIMBER[3]); px(im, 29, y, TIMBER[1]); px(im, 30, y, TIMBER[0]); px(im, 31, y, INK)
    for y0 in (4, 24):
        _bar(im, 0, y0, 31, y0 + 3, DARK); _rivet(im, 15, y0 + 1, DARK)
    return im

def crt_casing():   # a monitor's tube casing: olive moulded plastic with a soft gloss, a bevelled rim (the pack's metal, tinted)
    ramp = _ramp('iron_block', ['20241A', '4A5236', '6E7850', '8E9A6A', 'C2CCA0'], tint='6E7A40', k=0.8)
    im = _new(); _gloss(im, ramp, 0, 0, 31, 31, hi=0.7)
    for x in range(S): px(im, x, 0, INK); px(im, x, 1, ramp[4]); px(im, x, 30, ramp[1]); px(im, x, 31, INK)
    for y in range(S): px(im, 0, y, INK); px(im, 1, y, ramp[4]); px(im, 30, y, ramp[1]); px(im, 31, y, INK)
    return im

def wood_crate():   # a crate: the pack's spruce boards in a frame, a cross brace, iron corners
    im = _new(); _wood_boards(im, 0, 0, 31, 31, vertical=False)
    _bar(im, 0, 0, 31, 3, [shade(c, 0.85) for c in _ramp('spruce_planks', ['2A1A0E', '4E3218', '6E4A26', '8E6436', 'B08454'])])
    _bar(im, 0, 28, 31, 31, [shade(c, 0.85) for c in _ramp('spruce_planks', ['2A1A0E', '4E3218', '6E4A26', '8E6436', 'B08454'])])
    W = _ramp('spruce_planks', ['2A1A0E', '4E3218', '6E4A26', '8E6436', 'B08454'])
    for i in range(4, 28):
        px(im, i - 1, i, INK); px(im, i, i, W[4]); px(im, i + 1, i, W[2]); px(im, i + 2, i, W[1]); px(im, i + 3, i, INK)
    for (x0, y0) in ((0, 0), (26, 0), (0, 26), (26, 26)):
        rect(im, x0, y0, x0 + 5, y0 + 5, INK); rect(im, x0 + 1, y0 + 1, x0 + 4, y0 + 4, STEEL[2]); px(im, x0 + 1, y0 + 1, STEEL[4]); _rivet(im, x0 + 2, y0 + 2, STEEL)
    return im

def container(col):   # a dyed cargo container: ribs up it, an X brace, a stencil band, inked like the pack's metal
    base = hx(col); ramp = [shade(base, k) for k in (0.3, 0.6, 1.0, 1.25, 1.55)]
    im = _new(); _gloss(im, ramp, 0, 0, 31, 31)
    for x in range(2, S, 6):
        for y in range(S): px(im, x, y, ramp[1]); px(im, x + 1, y, ramp[3])
    for i in range(3, 29):
        for d, c in ((0, INK), (1, ramp[4]), (2, ramp[2])): px(im, i + d, i, c); px(im, 31 - i - d, i, c)
    _bar(im, 0, 0, 31, 3, ramp); _bar(im, 0, 28, 31, 31, ramp)
    rect(im, 9, 13, 22, 18, ramp[0])
    for i, x in enumerate(range(10, 22)):
        if i % 3 != 2: px(im, x, 15, hx('EDE6D2')); px(im, x, 14 + (i % 2) * 2, hx('EDE6D2'))
    return im

def lantern_glow():   # a caged lantern's light: a warm core
    im = _new()
    for y in range(S):
        for x in range(S):
            d = ((x - 15.5) ** 2 + (y - 15.5) ** 2) ** 0.5 / 22
            px(im, x, y, mix(hx('FFF0C8'), hx('FF9A3C'), min(1, d)))
    return im

def all_pictures():
    out = {'sk_skin_skirt': skirt(), 'sk_skin_rib': rib(), 'sk_skin_dark': trim(DARK), 'sk_skin_light': trim(LIGHT), 'sk_skin_twill': twill(),
           'sk_skin_hazard': hazard(), 'sk_leather': leather(), 'sk_blanket': blanket(), 'sk_ship_wood': ship_wood(), 'sk_wood_crate': wood_crate(),
           'sk_lantern_glow': lantern_glow(), 'sk_container_teal': container('2E7C86'), 'sk_container_red': container('A8402E'),
           'sk_container_ochre': container('C79A2E'), 'sk_ship_beam': ship_beam(), 'sk_ship_post': ship_post(), 'sk_crt_casing': crt_casing()}
    for part in 'lmr':
        out['sk_skin_lower_' + part] = lower(part)
        out['sk_skin_upper_' + part] = upper(part)
        out['sk_skin_wood_' + part] = upper(part, wood=True)
        out['sk_skin_wlow_' + part] = lower_wood(part)
        for row in 'ab': out['sk_skin_ceil_' + part + row] = ceiling(part, row)
    for tb in 'tb':
        for lr in 'lr': out['sk_skin_plate_' + tb + lr] = deck_plate(tb, lr)
    return out

if __name__ == '__main__':   # a look at them beside the pack's own (4x), into the scratch file given
    import sys
    pics = all_pictures(); keys = sorted(pics)
    pack = [_pack(n) for n in ('iron_block', 'copper_grate', 'spruce_planks', 'dark_oak_planks', 'oak_trapdoor', 'lantern', 'white_wool')]
    allp = [p for p in pack if p] + [pics[k] for k in keys]
    sheet = Image.new('RGBA', (8 * (S * 4 + 4), ((len(allp) + 7) // 8) * (S * 4 + 4)), (20, 20, 20, 255))
    for i, im in enumerate(allp): sheet.paste(im.crop((0, 0, S, S)).resize((S * 4, S * 4), Image.NEAREST), ((i % 8) * (S * 4 + 4), (i // 8) * (S * 4 + 4)))
    sheet.save(sys.argv[1] if len(sys.argv) > 1 else 'skin_pictures.png'); print(len(keys), 'pictures')
