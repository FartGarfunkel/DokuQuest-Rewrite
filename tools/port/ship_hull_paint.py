#!/usr/bin/env python3
"""tools/port/ship_hull_paint.py — the pictures a ship's outside is painted with (src/assets/ship_parts.cpp, the ship-parts
kit; docs/research/CORVETTE_PARTS_NOTES.md), in the hand of the DokuQuest Base pack's metal: a plate is drawn the way the
pack draws its metal blocks (netherite and iron: an inked rim, a bevel lit along the top with a bright streak running into
the corner mitre, shadowed down the right and along the foot, the face mottled like the anvil's iron), at the blocks' 32
pixels a block. The values are the owner's landed ship: gunmetal mid-grey plates, charcoal trim, near-black seams, a lighter
bevelled top edge on every plate, rust-brown frames round the windows and the vents, light grey squares among the dark.

A plate picture covers one cell of a panel (the kit lays one per cell, its edges on the cell's: the bevel always meets the
groove); a fill picture wraps on all four sides (laid by position, a picture a block, across any face).

  plates   sk_hull_plate (plain), _b (a seam across, four rivets), _c (louvred slots), _d (an inset well), _e (a hatch with a
           grab handle), sk_hull_light (the light grey squares), sk_hull_stencil (pale marks), sk_hull_frame (a rust-brown frame
           round a dark well: windows, vents, screens)
  fills    sk_hull_mid (gunmetal), sk_hull_mid_b (a grade darker), sk_hull_dark (charcoal trim), sk_hull_seam (the near-black
           under the plates), sk_hull_bronze (rust-brown), sk_hull_drum (a thruster's ribbed drum), sk_hull_louvre (slats down
           a vent), sk_hull_vent (a grille), sk_hull_tread (a ramp's slats), sk_hull_hazard (amber and black)
  rims     sk_hull_rim_light / _mid / _dark: a bevel strip, read along an edge (its lit lip in the top rows)

Used by tools/port/ship_kit.py (its pictures). A look at them beside the pack's: python3 tools/port/ship_hull_paint.py out.png"""
import importlib.util, pathlib, random
from PIL import Image

_sp = importlib.util.spec_from_file_location('ship_skin_paint', pathlib.Path(__file__).with_name('ship_skin_paint.py'))
SKP = importlib.util.module_from_spec(_sp); _sp.loader.exec_module(SKP)
S, hx, shade, mix = SKP.S, SKP.hx, SKP.shade, SKP.mix

def _new(): return Image.new('RGBA', (S, S))
def _px(im, x, y, c): im.putpixel((x % S, y % S), tuple(int(max(0, min(255, v))) for v in c[:3]) + (255,))   # (wrapping: seamless)
def _get(im, x, y): return im.getpixel((x % S, y % S))[:3]

# the ramps (ink, shadow, dark, base, lit, highlight): the pack's metal steps, set to the owner's ship's values
GUN = [hx('22211F'), hx('393734'), hx('4E4C48'), hx('64625C'), hx('828079'), hx('A29F97')]     # gunmetal mid-grey: the plates (the owner's lit plates #606057-#66645E)
CHAR = [hx('121110'), hx('201F1D'), hx('2E2C2A'), hx('3D3B38'), hx('53504C'), hx('6C6964')]    # dark charcoal: trim, recesses, the seams' dark
PALE = [hx('222324'), hx('4A4B4A'), hx('6A6B68'), hx('84857F'), hx('A2A39C'), hx('BDBEB6')]    # the light grey squares
RUST = [hx('1A110A'), hx('3A2716'), hx('553A22'), hx('6E4C2E'), hx('8E663F'), hx('B08452')]     # rust-brown frames
DRUM = [hx('0E1116'), hx('1C222B'), hx('29313C'), hx('384250'), hx('4E5B6C'), hx('6C7B8E')]    # a thruster's blued steel

def _noise(seed, cells=4):
    """Smooth value noise that wraps every 32 pixels: the anvil's slow mottle."""
    rng = random.Random(seed); g = [[rng.random() for _ in range(cells)] for _ in range(cells)]
    def f(x, y):
        fx, fy = (x % S) / S * cells, (y % S) / S * cells
        x0, y0 = int(fx) % cells, int(fy) % cells; x1, y1 = (x0 + 1) % cells, (y0 + 1) % cells
        tx, ty = fx - int(fx), fy - int(fy); tx = tx * tx * (3 - 2 * tx); ty = ty * ty * (3 - 2 * ty)
        a = g[y0][x0] + (g[y0][x1] - g[y0][x0]) * tx; b = g[y1][x0] + (g[y1][x1] - g[y1][x0]) * tx
        return a + (b - a) * ty
    return f

def mottle(im, R, seed, x0=0, y0=0, x1=S - 1, y1=S - 1, amp=1.0, streak=True):
    """The face as the pack's anvil and netherite paint it: the base tone, a slow low mottle toward the dark and the lit
    steps, a pixel of grain here and there, and (streak) a faint lighter band down it the way the netherite block's face
    carries one."""
    rng = random.Random(seed); n = _noise(seed, 4); n2 = _noise(seed + 5, 8)
    sx = rng.randrange(x0 + 3, max(x0 + 4, x1 - 6)) if streak else -99
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            v = (n(x, y) * 0.65 + n2(x, y) * 0.35 - 0.5) * amp
            c = mix(R[3], R[4], v * 0.55) if v > 0 else mix(R[3], R[2], -v * 0.6)
            if sx <= x <= sx + 1: c = mix(c, R[4], 0.28)
            r = rng.random()
            if r < 0.05: c = mix(c, R[2], 0.5)
            elif r < 0.08: c = mix(c, R[4], 0.45)
            _px(im, x, y, c)

def bevel(im, R, x0, y0, x1, y1, w=3, ink=True, open=''):
    """A plate's bevel round the box (x0, y0)-(x1, y1), the pack's way: an inked rim, the top band lit with its highlight
    streak, the left band a step down, the right and the foot in shadow, the corners mitred on the diagonal. `open`: the
    sides ('t', 'b', 'l', 'r') left without one, where the plate runs on into the next picture (a tall plate's pieces, as
    the pack paints a door in halves)."""
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            dt, db, dl, dr = y - y0, y1 - y, x - x0, x1 - x
            if 't' in open: dt = 999
            if 'b' in open: db = 999
            if 'l' in open: dl = 999
            if 'r' in open: dr = 999
            d = min(dt, db, dl, dr)
            if d >= w + (1 if ink else 0): continue
            if ink and d == 0:
                c = R[0] if (dt == 0 or db == 0) and (dl == 0 or dr == 0) else R[2] if dt == 0 else R[1]
                _px(im, x, y, c); continue
            k = d - (1 if ink else 0)
            if dt == d and dt <= min(dl, dr):      # the top band: lit, the highlight on its upper rows
                c = R[5] if k == 0 and dl > w + 1 and dr > w + 1 else R[4] if k <= 1 else mix(R[4], R[3], 0.5)
                if (dl == dt or dr == dt): c = mix(R[4], R[5], 0.5)   # (the mitre: a lit diagonal into the corner)
            elif db == d and db <= min(dl, dr):    # the foot: shadow
                c = R[1] if k <= 1 else R[2]
                if dl == db: c = R[2]
            elif dl == d:                           # the left: a step under the face
                c = mix(R[3], R[2], 0.6) if k == 0 else mix(R[3], R[2], 0.3)
            else:                                   # the right: shadow
                c = R[1] if k == 0 else R[2]
            _px(im, x, y, c)

def rivet(im, x, y, R):
    """A rivet head the pack's trapdoor way: lit top left, shadowed bottom right, inked round."""
    for dx, dy, c in ((0, 0, R[5]), (1, 0, R[4]), (0, 1, R[4]), (1, 1, R[2])): _px(im, x + dx, y + dy, c)
    for dx, dy in ((2, 0), (2, 1), (0, 2), (1, 2), (2, 2)): _px(im, x + dx, y + dy, mix(_get(im, x + dx, y + dy), R[0], 0.55))

def scratches(im, R, seed, n=2):
    rng = random.Random(seed)
    for _ in range(n):   # a short stroke, lit over its shadow (the pack's scratch)
        x, y, L = rng.randrange(6, S - 10), rng.randrange(7, S - 8), rng.randrange(3, 6)
        for i in range(L):
            _px(im, x + i, y + i // 3, mix(_get(im, x + i, y + i // 3), R[5], 0.55))
            _px(im, x + i, y + i // 3 + 1, mix(_get(im, x + i, y + i // 3 + 1), R[1], 0.5))

def plate(R, seed, w=4):
    im = _new(); mottle(im, R, seed); bevel(im, R, 0, 0, S - 1, S - 1, w); scratches(im, R, seed + 1, 1 + seed % 2); return im

def tall(R, seed, part, w=4):
    """A piece of a plate two or more blocks tall: 't' its top (no foot), 'm' a middle (sides only), 'f' its foot (no top).
    The face's mottle wraps, so the pieces run on into each other; a rivet pair at the top piece's corners, a small stencil
    tick on the foot's."""
    im = _new(); mottle(im, R, seed)
    bevel(im, R, 0, 0, S - 1, S - 1, w, open={'t': 'b', 'm': 'tb', 'f': 't'}[part])
    if part == 't':
        for x in (7, 23): rivet(im, x, 7, R)
    elif part == 'f':
        for x in range(10, 22): _px(im, x, 24, mix(_get(im, x, 24), R[1], 0.6)); _px(im, x, 25, mix(_get(im, x, 25), R[4], 0.4))
    else: scratches(im, R, seed + 3, 1)
    return im

def plate_b(R, seed):
    """Two half plates, a groove across the middle, a rivet in each corner."""
    im = plate(R, seed)
    for x in range(1, S - 1): _px(im, x, 15, R[0]); _px(im, x, 16, R[4] if 3 < x < S - 4 else R[3]); _px(im, x, 14, mix(R[3], R[1], 0.6))
    for (x, y) in ((5, 5), (25, 5), (5, 25), (25, 25)): rivet(im, x, y, R)
    return im

def plate_c(R, seed):
    """Louvred: three slots down the plate, each a dark well with its lit lip under the shadowed top."""
    im = plate(R, seed)
    for x0 in (7, 14, 21):
        for y in range(7, 25):
            for x in range(x0, x0 + 4):
                c = R[0] if y in (7,) else R[1] if x == x0 else R[2] if x < x0 + 3 else R[4]
                if y == 24: c = R[4]
                _px(im, x, y, c)
    return im

def plate_d(R, seed):
    """An inset well (the pack's heavy core): a dark recess with its lit far edge, a plate's rim round it."""
    im = plate(R, seed)
    for y in range(8, 24):
        for x in range(8, 24):
            c = R[1] if (y == 8 or x == 8) else R[4] if (y == 23 or x == 23) else mix(R[2], R[1], 0.4 if (x + y) % 7 else 0.7)
            _px(im, x, y, c)
    _px(im, 8, 8, R[0]); _px(im, 23, 23, R[5])
    return im

def plate_e(R, seed):
    """A hatch: a smaller bevelled plate set in, a grab handle across it, two rivets."""
    im = plate(R, seed)
    bevel(im, R, 6, 6, 25, 25, 2)
    for x in range(11, 21): _px(im, x, 18, R[5] if x in (11, 20) else R[4]); _px(im, x, 19, R[1])
    for x in (11, 20): _px(im, x, 17, R[4])
    for (x, y) in ((9, 9), (21, 9)): rivet(im, x, y, R)
    return im

def stencil(R, seed):
    """A plate with the ship's marks in pale worn paint: a block code and a row of arrows (no fleet's letters)."""
    im = plate(R, seed); pale = hx('C9C6B8'); rng = random.Random(seed)
    glyphs = (['111', '101', '111'], ['110', '010', '111'], ['111', '011', '111'])
    x0 = 6
    for g in glyphs:
        for j, row in enumerate(g):
            for i, ch in enumerate(row):
                if ch == '1' and rng.random() > 0.15: _px(im, x0 + i * 2, 8 + j * 2, pale); _px(im, x0 + i * 2 + 1, 8 + j * 2, pale); _px(im, x0 + i * 2, 9 + j * 2, pale); _px(im, x0 + i * 2 + 1, 9 + j * 2, shade(pale, 0.8))
        x0 += 7
    for i in range(3):
        for k in range(3): _px(im, 8 + i * 6 + k, 20 + k, pale); _px(im, 8 + i * 6 + k, 24 - k, pale)
    return im

def frame(F, D, seed):
    """A rust-brown frame round a dark well (the owner's windows and vents): the brown band bevelled like the pack's copper
    grate's frame, a tan lip inside it, the well inked; rivets at the corners."""
    im = _new(); mottle(im, D, seed, amp=0.7, streak=False)
    mottle(im, F, seed + 3, 0, 0, S - 1, 7, amp=0.8, streak=False); mottle(im, F, seed + 4, 0, 24, S - 1, S - 1, amp=0.8, streak=False)
    mottle(im, F, seed + 5, 0, 8, 7, 23, amp=0.8, streak=False); mottle(im, F, seed + 6, 24, 8, S - 1, 23, amp=0.8, streak=False)
    bevel(im, F, 0, 0, S - 1, S - 1, 2)
    bevel(im, [F[0], F[4], F[4], F[3], F[1], F[2]], 6, 6, 25, 25, 2)   # (the inner lip: lit at its foot, shadowed under the top: a step down)
    for (x, y) in ((2, 2), (28, 2), (2, 28), (28, 28)): rivet(im, x, y, F)
    return im

def fill(R, seed, amp=1.0, streak=False, wear=1):
    im = _new(); mottle(im, R, seed, amp=amp, streak=streak); scratches(im, R, seed + 2, wear); return im

def seam(R, seed):
    im = fill(R, seed, 0.6)
    for y in range(0, S, 8):   # the frame's ribs under the plates, inked, a lit line over each
        for x in range(S): _px(im, x, y, R[0]); _px(im, x, y + 1, R[3])
    return im

def rim(R, seed):
    """A bevel strip read along an edge: rows 0..1 the lit lip and its highlight, then the band falling to shadow and an inked
    foot; under row 8 the strip's own fill (rows it seldom reads). Rivets every half block."""
    im = fill(R, seed, 0.6)
    for x in range(S):
        _px(im, x, 0, R[5]); _px(im, x, 1, R[4])
        for y in range(2, 6): _px(im, x, y, mix(R[4], R[3], (y - 1) / 5))
        _px(im, x, 6, R[2]); _px(im, x, 7, R[0])
    for x0 in (7, 23): rivet(im, x0, 3, R)
    return im

def louvre(R):
    """Slats across, four a block: each a lit lip, its face and its shadow, inked."""
    im = _new()
    for y in range(S):
        r = y % 8
        for x in range(S):
            c = R[0] if r == 0 else R[5] if r == 1 else R[4] if r == 2 else R[3] if r < 5 else R[2] if r < 7 else R[1]
            if r in (3, 4) and (x * 5 + y) % 17 == 0: c = shade(c, 0.9)
            _px(im, x, y, c)
    return im

def grille(R, F):
    """A vent grille: dark slats behind a thin frame line every block, a rivet where they cross (the target's rear vent)."""
    im = _new()
    for y in range(S):
        r = y % 6
        for x in range(S):
            c = R[0] if r == 0 else R[3] if r == 1 else R[2] if r < 4 else R[1]
            _px(im, x, y, c)
    for (x, y) in ((2, 2), (28, 2), (2, 26), (28, 26)): rivet(im, x, y, PALE)
    return im

def tread(R):
    """A ramp's slats: a raised bar across every quarter block (lit on top, shadow under), dark gaps between, worn bright
    where the feet go."""
    im = fill(R, 77, 0.6, wear=2)
    for y in range(S):
        r = y % 8
        for x in range(S):
            if r == 0: _px(im, x, y, R[5] if 6 < x < 26 else R[4])
            elif r == 1: _px(im, x, y, R[4])
            elif r in (2, 3): _px(im, x, y, R[3])
            elif r == 4: _px(im, x, y, R[1])
            elif r in (5, 6): _px(im, x, y, R[0] if (x // 4) % 2 == 0 else R[1])
            else: _px(im, x, y, R[2])
    return im

def drum(R):
    """A thruster's blued drum: bands round it (they run across the picture), a lit lip on each, a seam every half block."""
    im = fill(R, 61, 0.7, wear=1)
    for y in range(S):
        r = y % 16
        for x in range(S):
            if r == 0: _px(im, x, y, R[0])
            elif r == 1: _px(im, x, y, R[5])
            elif r == 2: _px(im, x, y, R[4])
            elif r == 15: _px(im, x, y, R[1])
    for x in range(0, S, 8):   # bolt heads round the band
        rivet(im, x + 3, 5, R); rivet(im, x + 3, 21, R)
    return im

def hazard():
    im = _new(); rng = random.Random(5)
    Y = [hx('E09A1E'), hx('C47E12'), hx('F4BC4E')]; K = [(24, 22, 20), (36, 33, 30)]
    for y in range(S):
        for x in range(S):
            d = (x + y) % 16
            c = (Y[2] if d == 0 else Y[1] if d == 7 else Y[0]) if d < 8 else (K[1] if d == 8 else K[0])
            _px(im, x, y, c)
    for _ in range(8): _px(im, rng.randrange(S), rng.randrange(S), (80, 72, 58))
    return im

def all_pictures():
    pics = {
        'sk_hull_plate': plate(GUN, 11), 'sk_hull_plate_b': plate_b(GUN, 12), 'sk_hull_plate_c': plate_c(GUN, 13),
        'sk_hull_plate_d': plate_d(GUN, 14), 'sk_hull_plate_e': plate_e(GUN, 15), 'sk_hull_light': plate(PALE, 16),
        'sk_hull_tall_t': tall(GUN, 19, 't'), 'sk_hull_tall_m': tall(GUN, 19, 'm'), 'sk_hull_tall_f': tall(GUN, 19, 'f'),
        'sk_hull_light_t': tall(PALE, 20, 't'), 'sk_hull_light_f': tall(PALE, 20, 'f'),
        'sk_hull_stencil': stencil(GUN, 17), 'sk_hull_frame': frame(RUST, CHAR, 18),
        'sk_hull_mid': fill(GUN, 21, streak=True), 'sk_hull_mid_b': fill([shade(c, 0.86) for c in GUN], 22), 'sk_hull_dark': fill(CHAR, 23, 0.8),
        'sk_hull_seam': seam(CHAR, 24), 'sk_hull_bronze': fill(RUST, 25, 0.9), 'sk_hull_drum': drum(DRUM),
        'sk_hull_louvre': louvre(CHAR), 'sk_hull_vent': grille(CHAR, RUST), 'sk_hull_tread': tread(GUN), 'sk_hull_hazard': hazard(),
        'sk_hull_rim_light': rim(PALE, 31), 'sk_hull_rim_mid': rim(GUN, 32), 'sk_hull_rim_dark': rim(CHAR, 33),
    }
    # the part families' own pictures (tools/port/ship_parts/<family>.py PICTURES())
    _sm = importlib.util.spec_from_file_location('ship_modules', pathlib.Path(__file__).with_name('ship_modules.py'))
    SM = importlib.util.module_from_spec(_sm); _sm.loader.exec_module(SM)
    import types
    for k, im in SM.pictures(types.SimpleNamespace(**globals())).items():   # (each family paints with these helpers: plate, tall, fill, frame, GUN, RUST...)
        if k in pics: raise SystemExit('ship_hull_paint: %s painted twice' % k)
        pics[k] = im
    return pics

if __name__ == '__main__':   # a look at them tiled 2 x 2 (seams show if any) beside the pack's metal, 3x
    import sys
    pics = all_pictures(); keys = list(pics)
    pack = [(n, SKP._pack(n)) for n in ('netherite_block', 'iron_block', 'anvil', 'iron_trapdoor', 'heavy_core', 'bronze_block', 'copper_grate')]
    allp = [(n, p) for n, p in pack if p] + [(k, pics[k]) for k in keys]
    T = S * 2 * 3
    cols = 7
    sheet = Image.new('RGBA', (cols * (T + 6), ((len(allp) + cols - 1) // cols) * (T + 6)), (200, 200, 200, 255))
    for i, (n, im) in enumerate(allp):
        t = Image.new('RGBA', (S * 2, S * 2))
        for a in range(2):
            for b in range(2): t.paste(im.convert('RGBA').crop((0, 0, S, S)), (a * S, b * S))
        sheet.paste(t.resize((T, T), Image.NEAREST), ((i % cols) * (T + 6), (i // cols) * (T + 6)))
    sheet.save(sys.argv[1] if len(sys.argv) > 1 else 'hull_pictures.png'); print(len(keys), 'pictures:', ' '.join(keys))
    for k in keys:
        px = [pics[k].getpixel((x, y))[:3] for y in range(S) for x in range(S)]
        print(k, '#%02X%02X%02X' % tuple(sum(c[i] for c in px) // len(px) for i in range(3)))
