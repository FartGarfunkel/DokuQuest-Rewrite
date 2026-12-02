#!/usr/bin/env python3
"""tools/port/ship_kit_paint.py — the ship block kit's palette and painters (docs/superpowers/specs/2026-12-01-ship-block-kit-design.md,
docs/research/SHIP_KIT_NOTES.md part 6). Our own pixel art, 32 x 32: dark panelled hull, lit strips with a dark recess,
carbon twill decks with runner lines, screens of 3 x 5 glyph rows. Each painter returns a PIL image; the pixels that glow
are listed by colour in data/space/ship_glow.json (tools/port/ship_kit.py), which assets/tileset.cpp turns into the tile
glow mask. Used by tools/port/ship_kit.py."""
import random
from PIL import Image

S = 32

def hx(h):
    h = h.lstrip('#'); return (int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16))

PAL = {
    'seam': hx('15181B'), 'deep': hx('1E2226'), 'panel': hx('2B3036'), 'panel_hi': hx('3A4047'), 'bevel': hx('4C535B'),
    'light_seam': hx('5E656C'), 'light_lo': hx('8C939A'), 'light': hx('A9B0B6'), 'light_hi': hx('C9CED2'),
    'carbon0': hx('16181B'), 'carbon1': hx('202327'), 'carbon2': hx('2A2E33'), 'sheen': hx('353A40'),
    'hazard': hx('F2C200'), 'hazard_black': hx('1B1B1B'),
    'livery': hx('B8332A'), 'livery_dark': hx('7A1F1A'),
    'term_bg': hx('06140B'), 'term': hx('39FF6A'), 'term_dim': hx('1E8A3A'), 'term_scan': hx('0B2414'),
    'holo_fill': hx('0B2A44'), 'holo': hx('4FC3FF'), 'holo_hi': hx('BFEAFF'),
    'ok': hx('3BE36B'), 'warn': hx('FFB31A'), 'bad': hx('FF3B30'),
}
ACCENT = {
    # (painted a step deeper than the spec's on-screen colours: glowing pixels run hot and the light whitens them, so a core
    # painted FF6A0A shows about as the spec's FF8A1F)
    'amber': {'off': hx('5A3410'), 'dim': hx('B85A0E'), 'core': hx('FF6A0A'), 'glow': hx('FF8A1F'), 'hot': hx('FFB45C')},
    'azure': {'off': hx('0F2C47'), 'dim': hx('1663A8'), 'core': hx('1A8CFF'), 'glow': hx('2FA8FF'), 'hot': hx('8FD6FF')},
}
# the colours that glow, by accent (ship_glow.json lists them per tile with a strength)
GLOW = {
    'amber': [('FF6A0A', 255), ('FF8A1F', 220), ('FFB45C', 255)],
    'azure': [('1A8CFF', 255), ('2FA8FF', 220), ('8FD6FF', 255)],
    'term': [('39FF6A', 255), ('1E8A3A', 120)],
    'leds': [('3BE36B', 255), ('FFB31A', 255), ('FF3B30', 255)],
    'white': [('FFF4E0', 255), ('FFE2B0', 230), ('E8DCC4', 170)],
    'red': [('FF3B30', 255), ('FF7A6E', 255), ('B0201A', 160)],
    'green': [('3BE36B', 255), ('9CF5B4', 255), ('1E9A44', 160)],
    'edge': [('2FA8FF', 170)],
    # a screen's whole face shines with its own light, its dark background too (so it reads in a dark room)
    'screen': [('06140B', 255), ('0B2414', 255), ('39FF6A', 255), ('1E8A3A', 255), ('2FA8FF', 255), ('1A8CFF', 255)],
    'amberscreen': [('1A0F00', 255), ('2A1800', 255), ('FFB000', 255), ('8A5A00', 255)],
    'holo': [('4FC3FF', 255), ('BFEAFF', 255), ('0B2A44', 140), ('1E5A80', 200)],
    'engine': [('FFF1D6', 255), ('FFB45C', 255), ('FF6A0A', 255)],
}

def px(im, x, y, c, a=255):
    if 0 <= x < S and 0 <= y < S: im.putpixel((x, y), tuple(c) + (a,))

def rect(im, x0, y0, x1, y1, c, a=255):   # inclusive
    for y in range(max(0, y0), min(S - 1, y1) + 1):
        for x in range(max(0, x0), min(S - 1, x1) + 1): im.putpixel((x, y), tuple(c) + (a,))

def shade(c, k):
    return tuple(max(0, min(255, int(round(v * k)))) for v in c)

def brushed(rng, base, amount=4, streak=True):
    """A flat face with faint brushed noise (+-amount in value), streaks running across."""
    im = Image.new('RGBA', (S, S))
    for y in range(S):
        row = (rng.random() - 0.5) * amount if streak else 0
        for x in range(S):
            n = row + (rng.random() - 0.5) * amount
            im.putpixel((x, y), tuple(max(0, min(255, int(v + n))) for v in base) + (255,))
    return im

def bevel_box(im, x0, y0, x1, y1, hi, lo, seam):
    """A panel from x0,y0 to x1,y1 (inclusive): a seam line on its top and left, a highlight inside them, a shadow on its
    bottom and right, as light from above lights a raised plate."""
    for x in range(x0, x1 + 1): px(im, x, y0, seam); px(im, x, y0 + 1, hi); px(im, x, y1, lo)
    for y in range(y0, y1 + 1): px(im, x0, y, seam); px(im, x0 + 1, y, hi); px(im, x1, y, lo)
    px(im, x0 + 1, y0, seam); px(im, x0, y0 + 1, seam)

def rivet(im, x, y, hi, lo):
    px(im, x, y, hi); px(im, x + 1, y + 1, lo)

def panel(rng, base=None, layout='quad', light=False):
    """The hull panel: 'quad' is 2 x 2 sub-panels of 16, 'big' one panel with a seam at row 10, 'plate' quad with a label
    plate, 'vent' big with a vent slot."""
    if light: base, hi, lo, seam = PAL['light'], PAL['light_hi'], PAL['light_lo'], PAL['light_seam']
    else: base, hi, lo, seam = (base or PAL['panel']), PAL['bevel'], PAL['deep'], PAL['seam']
    im = brushed(rng, base, 5 if light else 4)
    if layout in ('quad', 'plate'):
        for (x0, y0) in ((0, 0), (16, 0), (0, 16), (16, 16)):
            bevel_box(im, x0, y0, x0 + 15, y0 + 15, hi, lo, seam)
            for (rx, ry) in ((x0 + 3, y0 + 3), (x0 + 12, y0 + 3), (x0 + 3, y0 + 12), (x0 + 12, y0 + 12)): rivet(im, rx, ry, hi, seam)
        if layout == 'plate':   # a small label plate with stencilled marks on the lower right sub-panel
            rect(im, 19, 22, 28, 26, PAL['panel_hi'] if not light else PAL['light_hi'])
            for x in range(19, 29): px(im, x, 27, seam)
            for i, x in enumerate(range(20, 28)):
                if i % 3 != 2: px(im, x, 24, PAL['bevel'] if not light else PAL['light_lo']); px(im, x, 23 + (i % 2) * 2, PAL['bevel'] if not light else PAL['light_lo'])
    else:
        bevel_box(im, 0, 0, 31, 9, hi, lo, seam)
        bevel_box(im, 0, 10, 31, 31, hi, lo, seam)
        for (rx, ry) in ((3, 3), (28, 3), (3, 13), (28, 13), (3, 28), (28, 28)): rivet(im, rx, ry, hi, seam)
        if layout == 'vent':
            rect(im, 8, 18, 23, 26, seam)
            for y in range(19, 26, 2): rect(im, 9, y, 22, y, PAL['panel_hi'] if not light else PAL['light_lo'])
    return im

def strip(im, y0, accent):
    """A lit strip 4 px tall at rows y0..y0+3 (1 glow, 2 core, 1 glow) in a dark recess (y0-1 and y0+4), edge to edge so
    neighbours join."""
    A = ACCENT[accent]
    for x in range(S):
        px(im, x, y0 - 1, PAL['seam']); px(im, x, y0 + 4, PAL['seam'])
        px(im, x, y0, A['glow']); px(im, x, y0 + 1, A['core']); px(im, x, y0 + 2, A['core']); px(im, x, y0 + 3, A['glow'])
    for x in range(0, S, 16):   # the strip's housing clips, so it reads as a fitting
        px(im, x + 7, y0 - 1, PAL['bevel']); px(im, x + 7, y0 + 4, PAL['bevel'])

def carbon(rng):
    """Carbon twill: a 2 x 2 px diagonal weave in three greys, a soft sheen across, a seam at the tile's edge."""
    im = Image.new('RGBA', (S, S))
    shades = [PAL['carbon0'], PAL['carbon1'], PAL['carbon2'], PAL['carbon1']]
    for y in range(S):
        for x in range(S):
            c = shades[((x // 2) + (y // 2)) % 4]
            sheen = 1 + 0.10 * max(0.0, 1 - abs((x + y) - 30) / 14)
            n = (rng.random() - 0.5) * 3
            im.putpixel((x, y), tuple(max(0, min(255, int(v * sheen + n))) for v in c) + (255,))
    for i in range(S): px(im, i, 0, PAL['seam']); px(im, 0, i, PAL['seam'])
    return im

def runner(im, accent):
    """A runner line down the middle of a deck, along the picture's y (so on a deck turned along x or z it runs that
    way: tools/playtests/ship_kit_room.json): a 2 px core with 1 px glow either side, in a dark channel."""
    A = ACCENT[accent]
    for y in range(S):
        px(im, 13, y, PAL['seam']); px(im, 18, y, PAL['seam'])
        px(im, 14, y, A['glow']); px(im, 15, y, A['core']); px(im, 16, y, A['core']); px(im, 17, y, A['glow'])

def grating(rng):
    im = brushed(rng, PAL['deep'], 3)
    for y in range(S):
        for x in range(S):
            if (x % 4 == 0) or (y % 8 == 0): px(im, x, y, PAL['panel_hi'] if y % 8 else PAL['bevel'])
            elif (x % 4 == 2) and (y % 8 in (3, 4)): px(im, x, y, PAL['seam'])
    for i in range(S): px(im, i, 0, PAL['seam']); px(im, 0, i, PAL['seam'])
    return im

def hazard(im, y0, y1, step=4):
    for y in range(y0, y1 + 1):
        for x in range(S):
            px(im, x, y, PAL['hazard'] if ((x + y) // step) % 2 == 0 else PAL['hazard_black'])
    for x in range(S): px(im, x, y0 - 1, PAL['seam']); px(im, x, y1 + 1, PAL['seam'])

GLYPHS = {   # 3 x 5 glyphs: rows of 3 bits, top first
    'A': [7, 5, 7, 5, 5], 'B': [6, 5, 6, 5, 6], 'C': [7, 4, 4, 4, 7], 'D': [6, 5, 5, 5, 6], 'E': [7, 4, 6, 4, 7], 'F': [7, 4, 6, 4, 4],
    'G': [7, 4, 5, 5, 7], 'H': [5, 5, 7, 5, 5], 'I': [7, 2, 2, 2, 7], 'L': [4, 4, 4, 4, 7], 'M': [5, 7, 7, 5, 5], 'N': [6, 5, 5, 5, 5],
    'O': [7, 5, 5, 5, 7], 'P': [7, 5, 7, 4, 4], 'R': [6, 5, 6, 5, 5], 'S': [7, 4, 7, 1, 7], 'T': [7, 2, 2, 2, 2], 'U': [5, 5, 5, 5, 7],
    'V': [5, 5, 5, 5, 2], 'W': [5, 5, 7, 7, 5], 'X': [5, 5, 2, 5, 5], 'Y': [5, 5, 2, 2, 2], 'K': [5, 5, 6, 5, 5],
    '0': [7, 5, 5, 5, 7], '1': [2, 6, 2, 2, 7], '2': [7, 1, 7, 4, 7], '3': [7, 1, 3, 1, 7], '4': [5, 5, 7, 1, 1], '5': [7, 4, 7, 1, 7],
    '6': [7, 4, 7, 5, 7], '7': [7, 1, 1, 1, 1], '8': [7, 5, 7, 5, 7], '9': [7, 5, 7, 1, 7], '>': [4, 2, 1, 2, 4], '-': [0, 0, 7, 0, 0],
    ':': [0, 2, 0, 2, 0], '.': [0, 0, 0, 0, 2], '%': [5, 1, 2, 4, 5], '/': [1, 1, 2, 4, 4], ' ': [0, 0, 0, 0, 0], '_': [0, 0, 0, 0, 7],
}

def text(im, x, y, s, c):
    for ch in s.upper():
        g = GLYPHS.get(ch, GLYPHS[' '])
        for r, bits in enumerate(g):
            for k in range(3):
                if bits & (4 >> k): px(im, x + k, y + r, c)
        x += 4

def screen(im, x0, y0, x1, y1, lines, fg=None, bg=None, scan=None, dim=None):
    """A recessed screen from x0,y0 to x1,y1 (inclusive): a dark frame, a full-bright face, lines of 3 x 5 text 6 px apart,
    a dim scan line on every other row."""
    fg = fg or PAL['term']; bg = bg or PAL['term_bg']; scan = scan or PAL['term_scan']; dim = dim or PAL['term_dim']
    rect(im, x0 - 1, y0 - 1, x1 + 1, y1 + 1, PAL['seam'])
    rect(im, x0, y0, x1, y1, bg)
    for y in range(y0, y1 + 1, 2): rect(im, x0, y, x1, y, scan)
    y = y0 + 1
    for i, ln in enumerate(lines):
        if y + 5 > y1: break
        text(im, x0 + 1, y, ln, fg if i % 3 != 2 else dim)
        y += 6
    for x in range(x0 - 1, x1 + 2): px(im, x, y1 + 2, PAL['bevel'])   # the bezel's lit lower lip

def leds(im, cells, rng):
    """Small status lights: green mostly, an amber or a red now and then."""
    for (x, y) in cells:
        r = rng.random()
        px(im, x, y, PAL['ok'] if r < 0.7 else PAL['warn'] if r < 0.9 else PAL['bad'])


# ---- fittings (Task 2): glass, doors, hatches, lights ----

GLASS = (159, 211, 230, 72)
GLINT = (220, 240, 255, 120)

def glass(frame=2, edge=True):
    """A framed pane: a dark frame, a hairline of azure inside it, the faint blue pane with two glints."""
    im = Image.new('RGBA', (S, S), GLASS)
    for i in range(6, 12): im.putpixel((i, 17 - i), GLINT); im.putpixel((i + 3, 17 - i), GLINT)
    for y in range(S):
        for x in range(S):
            if x < frame or y < frame or x >= S - frame or y >= S - frame: px(im, x, y, PAL['panel'] if (x + y) % 7 else PAL['panel_hi'])
            elif edge and (x == frame or y == frame or x == S - frame - 1 or y == S - frame - 1): px(im, x, y, ACCENT['azure']['glow'])
    for i in range(S): px(im, i, 0, PAL['seam']); px(im, 0, i, PAL['seam'])
    return im

def clear_glass():
    """A window's pane: no frame of its own (the hull frames it outside, the room's skin inside), so a run of them reads as
    big clear panes: pale blue-grey glass you see through but see (the owner's example's cockpit), a soft sheen band
    falling across it corner to corner, a faint lit hairline along its top and left (the panes' joints)."""
    base, sheen = (176, 212, 230, 96), (206, 228, 240, 128)
    im = Image.new('RGBA', (S, S), base)
    for y in range(S):
        for x in range(S):
            d = (x + y) - S   # (the sheen: a band across the diagonal, fading out from its middle)
            if abs(d) < 9: im.putpixel((x, y), tuple(int(base[k] + (sheen[k] - base[k]) * (1 - abs(d) / 9.0)) for k in range(4)))
    for i in range(S): im.putpixel((i, 0), (214, 232, 242, 120)); im.putpixel((0, i), (214, 232, 242, 120))
    return im

def strut_bar(im, cells):
    """A dark strut over a pane: cells is {(x, y): part}, part 'bar', 'lit' (its azure edge) or 'shade'."""
    for (x, y), part in cells.items():
        px(im, x, y, PAL['panel'] if part == 'bar' else ACCENT['azure']['glow'] if part == 'lit' else PAL['seam'])

def vertical_strut():
    im = glass(); cells = {}
    for y in range(S):
        for x in range(12, 20): cells[(x, y)] = 'bar'
        cells[(12, y)] = 'shade'; cells[(19, y)] = 'lit'
    strut_bar(im, cells); return im

def diagonal_strut():
    im = glass(); cells = {}
    for y in range(S):
        for x in range(S):
            d = x - (S - 1 - y)
            if -3 <= d <= 3: cells[(x, y)] = 'bar'
            elif d == 4: cells[(x, y)] = 'lit'
            elif d == -4: cells[(x, y)] = 'shade'
    strut_bar(im, cells); return im

def porthole(rng):
    import math
    im = panel(rng, layout='big')
    for y in range(S):
        for x in range(S):
            r = ((x - 15.5) ** 2 + (y - 15.5) ** 2) ** 0.5
            if r < 9: im.putpixel((x, y), GLINT if 3 < (x - y + 40) % 13 < 5 else GLASS)
            elif r < 10: px(im, x, y, ACCENT['azure']['glow'])
            elif r < 12.5: px(im, x, y, PAL['bevel'] if y < 16 else PAL['panel_hi'])
            elif r < 13.2: px(im, x, y, PAL['seam'])
    for a in range(8): px(im, int(15.5 + 11.2 * math.cos(a * math.pi / 4)), int(15.5 + 11.2 * math.sin(a * math.pi / 4)), PAL['seam'])
    return im

def door_half(rng, upper, kind):
    """One half of a door: a light frame, dark plates split down the middle, hazard stripes at the foot (the airlock door:
    over its whole lower half), and up top a window, a lit strip and a lamp."""
    im = brushed(rng, PAL['panel'], 4)
    for y in range(S):
        for x in (0, 1, 30, 31): px(im, x, y, PAL['bevel'] if x in (1, 30) else PAL['seam'])
    for x in range(S):
        if upper: px(im, x, 0, PAL['seam']); px(im, x, 1, PAL['bevel'])
        else: px(im, x, 31, PAL['seam']); px(im, x, 30, PAL['bevel'])
    for y in range(2, 30): px(im, 15, y, PAL['seam']); px(im, 16, y, PAL['panel_hi'])
    if upper:
        if kind == 'airlock':
            for y in range(S):
                for x in range(S):
                    r = ((x - 15.5) ** 2 + (y - 12) ** 2) ** 0.5
                    if r < 6: px(im, x, y, hx('203040') if (x + y) % 9 else hx('6A8898'))
                    elif r < 7.5: px(im, x, y, PAL['bevel'])
            rect(im, 14, 2, 17, 3, PAL['bad'])
        else:
            rect(im, 8, 5, 23, 15, PAL['seam']); rect(im, 9, 6, 22, 14, hx('203040'))
            for i in range(4): px(im, 11 + i, 12 - i, hx('6A8898')); px(im, 14 + i, 12 - i, hx('6A8898'))
            rect(im, 14, 2, 17, 3, ACCENT['amber']['core'])
        for x in range(2, 30):
            px(im, x, 21, PAL['seam']); px(im, x, 22, ACCENT['azure']['glow']); px(im, x, 23, ACCENT['azure']['core']); px(im, x, 24, PAL['seam'])
    else:
        rect(im, 25, 4, 27, 11, PAL['light_lo']); rect(im, 26, 5, 26, 10, PAL['light_hi'])
        y0 = 14 if kind == 'airlock' else 24
        for y in range(y0, 30):
            for x in range(2, 30): px(im, x, y, PAL['hazard'] if ((x + y) // 4) % 2 == 0 else PAL['hazard_black'])
        for x in range(2, 30): px(im, x, y0 - 1, PAL['seam'])
    return im

def door_item(lower, upper):
    """The door in a slot: both halves, squeezed to half width."""
    full = Image.new('RGBA', (S, 2 * S)); full.paste(upper, (0, 0)); full.paste(lower, (0, S))
    im = Image.new('RGBA', (S, S), (0, 0, 0, 0)); im.paste(full.resize((S // 2, S), Image.NEAREST), (S // 4, 0))
    return im

def hatch(rng):
    im = brushed(rng, PAL['panel'], 4)
    for y in range(S):
        for x in range(S):
            if x < 4 or y < 4 or x > 27 or y > 27: px(im, x, y, PAL['hazard'] if ((x + y) // 3) % 2 == 0 else PAL['hazard_black'])
    bevel_box(im, 4, 4, 27, 27, PAL['bevel'], PAL['seam'], PAL['seam'])
    rect(im, 11, 14, 20, 17, PAL['seam']); rect(im, 12, 15, 19, 15, PAL['light_lo']); rect(im, 12, 16, 19, 16, PAL['light_hi'])
    for (rx, ry) in ((7, 7), (24, 7), (7, 24), (24, 24)): rivet(im, rx, ry, PAL['bevel'], PAL['seam'])
    return im

def ceiling_light(rng):
    im = brushed(rng, PAL['panel_hi'], 3)
    bevel_box(im, 0, 0, 31, 31, PAL['bevel'], PAL['deep'], PAL['seam'])
    rect(im, 4, 4, 27, 27, PAL['seam'])
    for y in range(5, 27):
        for x in range(5, 27): px(im, x, y, hx('E8DCC4') if (x - 5) % 7 == 6 or (y - 5) % 7 == 6 else hx('FFF4E0'))
    return im

def flat(rng, base, amount=4):
    """Plain metal for the models' parts."""
    im = brushed(rng, base, amount)
    for i in range(S): px(im, i, 0, shade(base, 0.7)); px(im, 0, i, shade(base, 0.7))
    return im

def glow_tile(core, rim, edge):
    im = Image.new('RGBA', (S, S))
    for y in range(S):
        for x in range(S):
            r = max(abs(x - 15.5), abs(y - 15.5))
            px(im, x, y, core if r < 9 else rim if r < 14 else edge)
    return im


# ---- seats (Task 3) ----

def seat_pad(rng):
    """Charcoal padding: quilted squares with a stitched seam and a little sheen."""
    im = brushed(rng, hx('24272B'), 3, streak=False)
    for y in range(S):
        for x in range(S):
            if x % 8 == 0 or y % 8 == 0: px(im, x, y, hx('17191C'))
            elif x % 8 == 1 or y % 8 == 1: px(im, x, y, hx('30343A'))
            elif (x % 8 in (3, 5)) and y % 8 == 4: px(im, x, y, hx('3A3F46'))
    return im

def solid(c):
    return Image.new('RGBA', (S, S), tuple(c) + (255,))


# ---- living and storage (Task 4) ----

def mattress(rng):
    im = brushed(rng, hx('8C939A'), 4, streak=False)
    for y in range(S):
        for x in range(S):
            if y % 10 == 0: px(im, x, y, hx('6E747B'))
            elif (x + y) % 10 == 0 and y % 10 == 5: px(im, x, y, hx('6E747B'))
    return im

def frost(rng):
    im = Image.new('RGBA', (S, S))
    for y in range(S):
        for x in range(S):
            n = rng.random()
            px(im, x, y, hx('BFE6F2') if n < 0.55 else hx('9FD3E6') if n < 0.9 else hx('E8F7FC'))
    return im

def locker_front(rng):
    im = brushed(rng, PAL['panel'], 4)
    bevel_box(im, 0, 0, 15, 31, PAL['bevel'], PAL['seam'], PAL['seam']); bevel_box(im, 16, 0, 31, 31, PAL['bevel'], PAL['seam'], PAL['seam'])
    for x0 in (0, 16):
        for y in range(4, 11, 2): rect(im, x0 + 4, y, x0 + 11, y, PAL['seam'])
        rect(im, x0 + 12, 15, x0 + 13, 20, PAL['light_lo'])
        rect(im, x0 + 4, 24, x0 + 9, 27, PAL['panel_hi']); text(im, x0 + 5, 24, str(x0 // 16 + 1), PAL['seam'])
    px(im, 15, 2, ACCENT['amber']['core']); px(im, 16, 2, ACCENT['amber']['core'])
    return im

def crate_side(rng, number='07'):
    im = brushed(rng, hx('3A4047'), 4)
    bevel_box(im, 0, 0, 31, 31, PAL['bevel'], PAL['seam'], PAL['seam'])
    for i in range(3, 29): px(im, i, i, PAL['panel']); px(im, i, 31 - i, PAL['panel'])   # the bracing
    rect(im, 9, 11, 22, 19, hx('2B3036')); text(im, 11, 13, number, hx('F2C200'))
    return im

def crate_cap(rng):
    im = brushed(rng, hx('D9661A'), 6)
    for i in range(S): px(im, i, 0, hx('8A3E0C')); px(im, 0, i, hx('8A3E0C'))
    return im

def bulk_side(rng):
    im = crate_side(rng, '42')
    for y in range(S):
        for x in range(S):
            if (x < 7 and y < 7 and x + y < 8) or (x > 24 and y > 24 and (31 - x) + (31 - y) < 8) or (x > 24 and y < 7 and (31 - x) + y < 8) or (x < 7 and y > 24 and x + (31 - y) < 8):
                px(im, x, y, PAL['hazard'] if ((x + y) // 2) % 2 == 0 else PAL['hazard_black'])
    return im

def galley_front(rng):
    im = brushed(rng, PAL['panel'], 4)
    bevel_box(im, 0, 0, 15, 31, PAL['bevel'], PAL['seam'], PAL['seam']); bevel_box(im, 16, 0, 31, 31, PAL['bevel'], PAL['seam'], PAL['seam'])
    rect(im, 11, 4, 13, 5, PAL['light_lo']); rect(im, 18, 4, 20, 5, PAL['light_lo'])
    return im

def sink(rng):
    im = brushed(rng, hx('5E656C'), 3)
    for y in range(S):
        for x in range(S):
            if ((x - 15.5) ** 2 + (y - 15.5) ** 2) < 9: px(im, x, y, PAL['seam'])
    return im

def pegboard(rng):
    im = brushed(rng, hx('30353B'), 3)
    for y in range(2, S, 4):
        for x in range(2, S, 4): px(im, x, y, PAL['seam'])
    return im


# ---- consoles and screens (Task 5) ----
import math

WORDS = ['NAV', 'SYS OK', 'HULL 98%', 'O2 21%', 'FUEL', 'DRIVE', 'COIL', 'SCAN', 'PWR 4.2', 'TEMP 19', 'GRID', 'LINK', 'VECTOR',
         'ORBIT', 'BURN 0', 'DOCK', 'RADAR', 'PING', 'AUX', 'CARGO', 'BAY 2', 'CREW 3', 'LOG 41', 'READY']

def screen_frames(rng, n, kind):
    """n frames of a screen filling the tile (a 1 px dark rim): 'text' scrolls green lines with a cursor, 'radar' sweeps
    a line round a ring with a blip, 'bars' moves amber bars, 'wave' runs a waveform under a header."""
    lines = [rng.choice(WORDS) for _ in range(n + 6)]
    out = []
    for f in range(n):
        im = Image.new('RGBA', (S, S))
        amber = kind == 'bars'
        bg, fg, dim, scan = (hx('1A0F00'), hx('FFB000'), hx('8A5A00'), hx('2A1800')) if amber else (PAL['term_bg'], PAL['term'], PAL['term_dim'], PAL['term_scan'])
        rect(im, 0, 0, S - 1, S - 1, bg)
        for y in range(0, S, 2): rect(im, 1, y, S - 2, y, scan)
        if kind == 'text':
            # (from column 6, five characters: a monitor's screen box shows the middle 20 columns of the picture)
            for i in range(5): text(im, 6, 2 + i * 6, lines[f + i][:5], fg if i % 3 != 2 else dim)
            if f % 2 == 0: rect(im, 6 + 4 * len(lines[f + 4][:5]), 26, 8 + 4 * len(lines[f + 4][:5]), 30, fg)
        elif kind == 'radar':
            cx = cy = 15.5
            for a in range(0, 360, 4):
                for r in (6, 13): px(im, int(cx + r * math.cos(math.radians(a))), int(cy + r * math.sin(math.radians(a))), dim)
            for k in range(-13, 14): px(im, int(cx + k), int(cy), scan); px(im, int(cx), int(cy + k), scan)
            ang = 2 * math.pi * f / n
            for r in range(14):
                for t in range(4): px(im, int(cx + r * math.cos(ang - t * 0.12)), int(cy + r * math.sin(ang - t * 0.12)), fg if t == 0 else dim)
            if f % 4 < 2: rect(im, 21, 9, 22, 10, hx('2FA8FF'))
        elif kind == 'bars':
            for i in range(6):
                h = 4 + int(18 * (0.5 + 0.5 * math.sin(f * 0.9 + i * 1.3)))
                rect(im, 3 + i * 5, 29 - h, 5 + i * 5, 29, fg if i % 2 == 0 else dim)
            text(im, 2, 1, 'PWR', fg)
        elif kind == 'wave':
            text(im, 2, 1, 'SIG', fg)
            for x in range(1, S - 1):
                y = int(18 + 7 * math.sin((x + f * 4) * 0.35) * math.cos((x - f * 2) * 0.11))
                px(im, x, y, fg); px(im, x, y + 1, dim)
        for i in range(S): px(im, i, 0, PAL['seam']); px(im, 0, i, PAL['seam']); px(im, i, S - 1, PAL['seam']); px(im, S - 1, i, PAL['seam'])
        out.append(im)
    return out

def terminal_front(rng, frames):
    """A wall terminal: a hull panel with a green screen set in its upper half, keys below; one picture per frame."""
    out = []
    for fr in frames:
        im = panel(rng, layout='big')
        rect(im, 3, 2, 28, 17, PAL['seam'])
        im.paste(fr.crop((1, 1, 25, 15)), (4, 3))
        for y in (21, 25):
            for x in range(5, 27, 4): rect(im, x, y, x + 2, y + 1, PAL['panel_hi'])
        px(im, 27, 28, PAL['ok'])
        out.append(im)
    return out

def framed_screen(rng, amber=False):
    """A live screen's face: a hull panel round a dark screen (the layer writes on it)."""
    im = panel(rng, layout='big')
    rect(im, 2, 3, 29, 26, PAL['seam'])
    bg, scan = (hx('1A0F00'), hx('2A1800')) if amber else (PAL['term_bg'], PAL['term_scan'])
    rect(im, 3, 4, 28, 25, bg)
    for y in range(4, 26, 2): rect(im, 3, y, 28, y, scan)
    for x in range(2, 30): px(im, x, 27, PAL['bevel'])
    return im

def buttons(rng):
    im = brushed(rng, PAL['panel'], 3)
    cols = [PAL['bad'], ACCENT['amber']['core'], PAL['ok'], ACCENT['azure']['core'], PAL['panel_hi']]
    for y in range(3, S, 7):
        for x in range(2, S, 5):
            c = rng.choice(cols)
            rect(im, x, y, x + 2, y + 2, c); px(im, x + 1, y + 3, PAL['seam'])
    return im

def keys(rng):
    im = brushed(rng, hx('3A4047'), 3)
    for y in range(2, S, 5):
        for x in range(2, S, 4):
            rect(im, x, y, x + 2, y + 3, hx('5E656C')); px(im, x, y, hx('8C939A'))
    return im

def monitor_case(rng):
    return brushed(rng, hx('5E6B52'), 5)


# ---- the ship's machines restyled, and the exterior (Task 6) ----

def machine_front(rng, kind):
    """A machine's face on a hull panel: 'fab' a print bay glowing amber under a small screen, 'breaker' two rows of
    switches with their lights, 'tank' a fuel tank's band and gauge, 'refinery' a port with the fire behind it and a pipe,
    'life' a fan grille and an O2 readout, 'suit' a suit's outline on a blue screen, 'med' a green cross over a scanner,
    'nav' a chart screen."""
    im = panel(rng, layout='big')
    if kind == 'fab':
        screen(im, 6, 3, 25, 8, ['FAB OK'])
        rect(im, 4, 13, 27, 28, PAL['seam']); rect(im, 5, 14, 26, 27, hx('1A0F00'))
        for y in range(22, 27): rect(im, 7, y, 24, y, ACCENT['amber']['core'] if y % 2 else ACCENT['amber']['glow'])
        rect(im, 12, 17, 19, 21, PAL['panel_hi'])
    elif kind == 'breaker':
        rect(im, 3, 3, 28, 28, PAL['seam']); rect(im, 4, 4, 27, 27, PAL['deep'])
        for r, y in enumerate((7, 18)):
            for x in range(6, 26, 5):
                rect(im, x, y, x + 2, y + 6, PAL['light_lo']); rect(im, x, y + (0 if (x + r) % 3 else 3), x + 2, y + 3 + (0 if (x + r) % 3 else 3), PAL['light_hi'])
                px(im, x + 1, y - 2, PAL['ok'] if (x + r) % 3 else PAL['warn'])
    elif kind == 'tank':
        im = brushed(rng, hx('2B3036'), 5)
        for x in range(S): px(im, x, 0, PAL['seam']); px(im, x, 31, PAL['seam'])
        for x in range(0, S, 8): rect(im, x, 0, x, 31, PAL['deep'])
        hazard(im, 4, 8)
        rect(im, 10, 15, 21, 26, PAL['seam']); rect(im, 11, 16, 20, 25, hx('1A0F00'))
        for y in range(19, 25): rect(im, 12, y, 19, y, ACCENT['amber']['core'])
        text(im, 12, 16, 'F', hx('FFB000'))
    elif kind == 'refinery':
        rect(im, 6, 12, 25, 27, PAL['seam'])
        for y in range(13, 27):
            for x in range(7, 25): px(im, x, y, ACCENT['amber']['core'] if (x * 7 + y * 3) % 5 else ACCENT['amber']['glow'])
        for x in range(7, 25, 3): rect(im, x, 13, x, 26, PAL['seam'])
        rect(im, 2, 3, 29, 6, PAL['panel_hi']); rect(im, 2, 4, 29, 4, PAL['bevel'])
    elif kind == 'life':
        for y in range(S):
            for x in range(S):
                r = ((x - 15.5) ** 2 + (y - 18) ** 2) ** 0.5
                if r < 10: px(im, x, y, PAL['seam'] if int(r) % 3 == 0 or (x + y) % 6 == 0 else PAL['deep'])
                elif r < 11.5: px(im, x, y, PAL['bevel'])
        screen(im, 8, 2, 23, 6, ['O2 21'])
    elif kind == 'suit':
        rect(im, 4, 3, 27, 28, PAL['seam']); rect(im, 5, 4, 26, 27, hx('0B2A44'))
        for (x0, y0, x1, y1) in ((13, 6, 18, 10), (11, 11, 20, 19), (11, 20, 14, 26), (17, 20, 20, 26), (8, 11, 10, 18), (21, 11, 23, 18)):
            for x in range(x0, x1 + 1): px(im, x, y0, hx('4FC3FF')); px(im, x, y1, hx('4FC3FF'))
            for y in range(y0, y1 + 1): px(im, x0, y, hx('4FC3FF')); px(im, x1, y, hx('4FC3FF'))
    elif kind == 'med':
        rect(im, 4, 3, 27, 20, PAL['seam']); rect(im, 5, 4, 26, 19, PAL['term_bg'])
        rect(im, 13, 6, 18, 17, PAL['ok']); rect(im, 9, 9, 22, 14, PAL['ok'])
        for x in range(5, 27): px(im, x, 24, ACCENT['azure']['glow']); px(im, x, 25, ACCENT['azure']['core'])
    elif kind == 'nav':
        screen(im, 3, 3, 28, 25, ['NAV', 'COURSE', '--'])
    return im

def chart_top(rng):
    im = Image.new('RGBA', (S, S), tuple(hx('0B2A44')) + (255,))
    for i in range(0, S, 6): rect(im, i, 0, i, S - 1, hx('1E5A80')); rect(im, 0, i, S - 1, i, hx('1E5A80'))
    for a in range(0, 360, 6):
        import math
        for r in (5, 10, 14): px(im, int(15.5 + r * math.cos(math.radians(a))), int(15.5 + r * math.sin(math.radians(a))), hx('4FC3FF'))
    rect(im, 15, 15, 16, 16, ACCENT['amber']['glow'])
    for (x, y) in ((20, 13), (8, 22), (27, 18)): rect(im, x, y, x + 1, y + 1, hx('BFEAFF'))
    for i in range(S): px(im, i, 0, PAL['panel']); px(im, 0, i, PAL['panel']); px(im, i, S - 1, PAL['panel']); px(im, S - 1, i, PAL['panel'])
    return im

def pad_top(rng):
    im = brushed(rng, PAL['panel'], 3)
    for y in range(S):
        for x in range(S):
            r = ((x - 15.5) ** 2 + (y - 15.5) ** 2) ** 0.5
            if 9 <= r < 11: px(im, x, y, ACCENT['azure']['core'])
            elif 11 <= r < 12: px(im, x, y, ACCENT['azure']['glow'])
            elif r < 7: px(im, x, y, PAL['deep'] if (x + y) % 4 else PAL['panel_hi'])
            elif x + y < 7 or (31 - x) + (31 - y) < 7 or (31 - x) + y < 7 or x + (31 - y) < 7: px(im, x, y, PAL['hazard'] if (x + y) // 2 % 2 else PAL['hazard_black'])
    return im

def lamp_lens(rng, core, rim):
    im = panel(rng, layout='big')
    for y in range(S):
        for x in range(S):
            r = ((x - 15.5) ** 2 + (y - 15.5) ** 2) ** 0.5
            if r < 7: px(im, x, y, core if r < 4.5 else rim)
            elif r < 8.5: px(im, x, y, PAL['seam'])
    return im

def greeble(rng, kind):
    im = panel(rng, layout='big', light=True)
    if kind == 'a':
        rect(im, 4, 13, 27, 26, PAL['light_seam'])
        for y in range(14, 26, 2): rect(im, 5, y, 26, y, PAL['light_lo'])
        for (x, y) in ((6, 4), (25, 4)): rect(im, x, y, x + 1, y + 1, PAL['light_seam'])
    else:
        rect(im, 0, 5, 31, 9, PAL['light_lo']); rect(im, 0, 6, 31, 6, PAL['light_hi']); rect(im, 0, 9, 31, 9, PAL['light_seam'])
        rect(im, 6, 16, 25, 27, PAL['light_seam']); hazard(im, 18, 25)
    return im

def engine_glow():
    im = Image.new('RGBA', (S, S))
    for y in range(S):
        for x in range(S):
            r = ((x - 15.5) ** 2 + (y - 15.5) ** 2) ** 0.5
            px(im, x, y, hx('FFF1D6') if r < 6 else hx('FFB45C') if r < 11 else hx('FF6A0A'))
    return im

def nozzle_side(rng):
    im = brushed(rng, hx('2B3036'), 5)
    for y in range(0, S, 5): rect(im, 0, y, S - 1, y, PAL['seam'])
    for y in range(2, S, 5): rect(im, 0, y, S - 1, y, PAL['panel_hi'])
    return im
