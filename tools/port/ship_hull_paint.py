#!/usr/bin/env python3
"""tools/port/ship_hull_paint.py — the pictures a ship's low-poly hull is painted with (src/assets/ship_hull.cpp;
docs/research/DIRECTION_NOTES.md B2-B3), in the hand of the game's own art: the tone ramps come from the DokuQuest Base
pack's iron and bronze (tools/port/ship_skin_paint.py samples them), inked and glossed the way the pack paints metal. The
hull lays them at the game's 32 pixels a block and repeats them across a plate (render/hull_layer.cpp samples them with the
block pictures), so every fill here joins itself seamlessly on all four sides: its wear, scratches and grain wrap round.
The plates' edges, bevels and dark gaps are the hull's own geometry, not painted.

  sk_hull_light     the light plates (roof, fins, door frame, gear): B3's light #A9B0B6
  sk_hull_mid       the flank's plates: B3's mid #6E757D
  sk_hull_mid_b     every third flank plate, a shade darker: #646B73
  sk_hull_dark      the belly, the recesses and the engine pods' bodies: #3A4047
  sk_hull_seam      the gaps between plates and the hull under them: #1E2226 inked toward #15181B
  sk_hull_rim_*     a plate's rim (light, mid, dark): its lit edge, rivets every half block, an inked inset line
  sk_hull_louvre    a vent's slats (they repeat down it)
  sk_hull_bronze    the livery's warm trim: vent frames, the door's inner rim, one band (the pack's bronze)
  sk_hull_tread     the ramp's ridged light plate
  sk_hull_hazard    yellow and black chevrons (the ramp's foot, the gear's feet)
  sk_hull_vent      a louvred vent in a bronze frame (one block across: a greeble's face)
  sk_hull_stencil   a plate with the hull's stencilled marks (pale paint, worn)

Used by tools/port/ship_kit.py (its pictures); a look at them beside the pack's: python3 tools/port/ship_hull_paint.py out.png"""
import importlib.util, pathlib, random
from PIL import Image

_sp = importlib.util.spec_from_file_location('ship_skin_paint', pathlib.Path(__file__).with_name('ship_skin_paint.py'))
SKP = importlib.util.module_from_spec(_sp); _sp.loader.exec_module(SKP)
S, INK, hx, shade, mix = SKP.S, SKP.INK, SKP.hx, SKP.shade, SKP.mix

def _new(): return Image.new('RGBA', (S, S))
def _px(im, x, y, c): im.putpixel((x % S, y % S), tuple(int(max(0, min(255, v))) for v in c[:3]) + (255,))   # (wrapping: seamless)
def _lum(c): return 0.3 * c[0] + 0.59 * c[1] + 0.11 * c[2]

def _ramp_to(ramp, target):
    """The pack's ramp moved so its base tone is the B3 colour (hue from the target, the ramp's own steps of light)."""
    t = hx(target); k = _lum(t) / max(1.0, _lum(ramp[2]))
    out = []
    for c in ramp:
        s = shade(c, k)
        # carry the target's tint: each step keeps its brightness, takes the target's colour balance
        l = max(1.0, _lum(s)); tl = max(1.0, _lum(t))
        out.append(tuple(min(255, t[i] * l / tl * 0.6 + s[i] * 0.4) for i in range(3)))
    return out

def _periodic_noise(seed, cells=4):
    """Smooth value noise that wraps every 32 pixels (cells x cells lattice): a fill's slow mottling."""
    rng = random.Random(seed); g = [[rng.random() for _ in range(cells)] for _ in range(cells)]
    def f(x, y):
        fx, fy = x / S * cells, y / S * cells
        x0, y0 = int(fx) % cells, int(fy) % cells; x1, y1 = (x0 + 1) % cells, (y0 + 1) % cells
        tx, ty = fx - int(fx), fy - int(fy); tx = tx * tx * (3 - 2 * tx); ty = ty * ty * (3 - 2 * ty)
        a = g[y0][x0] + (g[y0][x1] - g[y0][x0]) * tx; b = g[y1][x0] + (g[y1][x1] - g[y1][x0]) * tx
        return a + (b - a) * ty
    return f

def fill(ramp, seed, wear=1.0, streaks=True):
    """A seamless metal fill: the base tone with a slow, faint gloss toward its light (never a cloud of noise: the pack
    glosses flat metal), a brushed grain along it, a few scratches (a highlight pixel over a shadow one, as the pack draws
    them) and worn specks; all wrapping."""
    im = _new(); rng = random.Random(seed); n = _periodic_noise(seed, 2); n2 = _periodic_noise(seed + 7, 4)
    for y in range(S):
        for x in range(S):
            v = n(x, y) * 0.75 + n2(x, y) * 0.25 - 0.5
            c = mix(ramp[2], ramp[3], v * 0.5) if v > 0 else mix(ramp[2], ramp[1], -v * 0.32)
            if streaks and (y * 7 + (x // 11) * 3) % 13 == 0: c = shade(c, 1.03)   # (the brushed grain)
            _px(im, x, y, c)
    for _ in range(int(1.5 * wear + 0.5)):   # a scratch or two: a short stroke, lit over shadow, soft
        x, y, L = rng.randrange(S), rng.randrange(S), rng.randrange(3, 6)
        for i in range(L):
            _px(im, x + i, y + i // 3, mix(im.getpixel(((x + i) % S, (y + i // 3) % S))[:3], ramp[3], 0.7))
            _px(im, x + i, y + i // 3 + 1, mix(im.getpixel(((x + i) % S, (y + i // 3 + 1) % S))[:3], ramp[1], 0.6))
    for _ in range(int(3 * wear)):   # a few worn specks, half toned
        x, y = rng.randrange(S), rng.randrange(S)
        _px(im, x, y, mix(im.getpixel((x, y))[:3], ramp[1] if rng.random() < 0.6 else ramp[4], 0.55))
    return im

def rim(ramp, fillim):
    """A plate's rim, read along each edge (src/assets/ship_hull.cpp lays it a quarter block wide round a plate's face):
    rows 0..7 the rim as the pack draws a panel's frame (its lit edge, the face with a rivet every half block, its shadow,
    an inked inset line), repeating along the edge; under it the plate's own fill (the rows it never reads)."""
    im = fillim.copy()
    for x in range(S):
        _px(im, x, 0, ramp[4]); _px(im, x, 1, ramp[3])
        for y in range(2, 6): _px(im, x, y, mix(ramp[2], ramp[3], 0.25) if y == 2 else ramp[2])
        _px(im, x, 6, ramp[1]); _px(im, x, 7, INK)
    for x0 in (6, 22):   # rivets, as the pack's: lit top left, shadowed bottom right, inked round
        for dx, dy, c in ((0, 0, ramp[4]), (1, 0, ramp[3]), (0, 1, ramp[3]), (1, 1, ramp[1])): _px(im, x0 + dx, 3 + dy, c)
        for dx, dy in ((-1, 3), (2, 3), (0, 5), (1, 5), (-1, 4), (2, 4)): _px(im, x0 + dx, dy, mix(ramp[2], INK, 0.55))
    return im

def to_mean(im, target):
    """The picture's mean brought to the B3 colour (its own variation kept): the hull's values are B3's, measured."""
    t = hx(target); px = [im.getpixel((x, y))[:3] for y in range(S) for x in range(S)]
    m = [sum(c[i] for c in px) / len(px) for i in range(3)]
    for y in range(S):
        for x in range(S):
            c = im.getpixel((x, y)); im.putpixel((x, y), tuple(int(max(0, min(255, c[i] * t[i] / max(1, m[i])))) for i in range(3)) + (255,))
    return im

def seam(ramp):
    im = fill([shade(c, 0.9) for c in ramp], 91, wear=0.4, streaks=False)
    for y in range(0, S, 8):   # the frame's ribs under the plates, inked
        for x in range(S): _px(im, x, y, INK)
    return im

def louvre(ramp):
    """Slats across, four a block (they repeat down a vent of any height): each a lit lip, its face and its shadow, inked."""
    im = _new()
    for y in range(S):
        r = y % 8
        for x in range(S):
            c = INK if r == 0 else ramp[4] if r == 1 else ramp[3] if r == 2 else ramp[2] if r < 5 else ramp[1] if r < 7 else ramp[0]
            if r in (3, 4) and (x * 5 + y) % 17 == 0: c = shade(c, 0.9)
            _px(im, x, y, c)
    return im

def tread(ramp):
    """The ramp's plate: raised ridges across it every quarter block (lit on top, shadowed under), a worn middle."""
    im = fill(ramp, 77, wear=1.6)
    for y in range(S):
        r = y % 8
        for x in range(S):
            if r == 0: _px(im, x, y, ramp[4])
            elif r == 1: _px(im, x, y, ramp[3])
            elif r == 2: _px(im, x, y, ramp[1])
            elif r == 3: _px(im, x, y, INK if (x // 4) % 2 == 0 else ramp[0])
    return im

def hazard():
    """Chevrons that wrap (a stripe pair every half block along the diagonal), worn at a few spots."""
    im = _new(); rng = random.Random(5)
    Y = [hx('F2C200'), hx('D4A800'), hx('FFE070')]; K = [(28, 26, 22), (40, 38, 32)]
    for y in range(S):
        for x in range(S):
            d = (x + y) % 16
            c = (Y[2] if d == 0 else Y[1] if d == 7 else Y[0]) if d < 8 else (K[1] if d == 8 else K[0])
            _px(im, x, y, c)
    for _ in range(8): _px(im, rng.randrange(S), rng.randrange(S), (92, 86, 70))
    return im

def vent(frame, ramp):
    """A louvred vent in a bronze frame (the target's raised square vent), the slats in shadow under the lip."""
    im = _new()
    for y in range(S):
        for x in range(S): _px(im, x, y, frame[2])
    SKP._bar(im, 0, 0, 31, 4, frame); SKP._bar(im, 0, 27, 31, 31, frame)
    SKP._bar(im, 0, 0, 4, 31, frame, horizontal=False); SKP._bar(im, 27, 0, 31, 31, frame, horizontal=False)
    for y in range(5, 27):
        r = (y - 5) % 4
        for x in range(5, 27):
            im.putpixel((x, y), tuple(int(v) for v in (INK if r == 0 else ramp[3] if r == 1 else ramp[1] if r == 2 else ramp[0])) + (255,))
    for (x, y) in ((2, 2), (28, 2), (2, 28), (28, 28)): SKP._rivet(im, x, y, frame)
    return im

def stencil(ramp):
    """A plate with the hull's marks in pale worn paint: a registry code and a row of arrows (no letters of a real fleet)."""
    im = fill(ramp, 33, wear=0.8)
    pale = hx('E4E0D2'); rng = random.Random(9)
    glyphs = ['111', '101', '111'], ['110', '010', '111'], ['111', '011', '111'], ['101', '111', '001']
    x0 = 3
    for g in glyphs:   # small blocky marks, three by three, a column apart
        for j, row in enumerate(g):
            for i, ch in enumerate(row):
                if ch == '1' and rng.random() > 0.12: _px(im, x0 + i * 2, 6 + j * 2, pale); _px(im, x0 + i * 2 + 1, 6 + j * 2, pale); _px(im, x0 + i * 2, 7 + j * 2, pale); _px(im, x0 + i * 2 + 1, 7 + j * 2, shade(pale, 0.85))
        x0 += 7
    for i in range(4):   # chevron arrows along the foot
        for k in range(4): _px(im, 4 + i * 7 + k, 22 + k, pale); _px(im, 4 + i * 7 + k, 28 - k, pale)
    return im

def all_pictures():
    light = _ramp_to(SKP.STEEL, 'A9B0B6'); mid = _ramp_to(SKP.STEEL, '6E757D'); mid_b = _ramp_to(SKP.STEEL, '646B73')
    dark = _ramp_to(SKP.STEEL, '3A4047'); seamr = _ramp_to(SKP.STEEL, '1E2226')
    bronze = _ramp_to(SKP._ramp('bronze_block', ['3A2410', '6E4A20', 'B07A3C', 'D9A25A', 'F2C88A']), 'B07A3C')
    f_light, f_mid, f_dark = to_mean(fill(light, 11, wear=0.8), 'A9B0B6'), to_mean(fill(mid, 12), '6E757D'), to_mean(fill(dark, 14, wear=1.2), '3A4047')
    return {'sk_hull_light': f_light, 'sk_hull_mid': f_mid, 'sk_hull_dark': f_dark,
            'sk_hull_rim_light': rim(light, f_light), 'sk_hull_rim_mid': rim(mid, f_mid), 'sk_hull_rim_dark': rim(dark, f_dark),
            'sk_hull_mid_b': to_mean(fill(mid_b, 13, wear=1.3), '646B73'),
            'sk_hull_seam': to_mean(seam(seamr), '1A1D21'), 'sk_hull_louvre': louvre(dark),
            'sk_hull_bronze': to_mean(fill(bronze, 15, wear=0.7), 'B07A3C'), 'sk_hull_tread': to_mean(tread(light), 'A2A9AF'), 'sk_hull_hazard': hazard(),
            'sk_hull_vent': vent(bronze, dark), 'sk_hull_stencil': stencil(mid)}

if __name__ == '__main__':   # a look at them tiled 2 x 2 (seams show if any) beside the pack's iron and bronze, 4x
    import sys
    pics = all_pictures(); keys = sorted(pics)
    pack = [SKP._pack(n) for n in ('iron_block', 'bronze_block', 'steel_block')]
    allp = [p for p in pack if p] + [pics[k] for k in keys]
    T = S * 2 * 3
    sheet = Image.new('RGBA', (6 * (T + 6), ((len(allp) + 5) // 6) * (T + 6)), (240, 240, 240, 255))
    for i, im in enumerate(allp):
        t = Image.new('RGBA', (S * 2, S * 2))
        for a in range(2):
            for b in range(2): t.paste(im.crop((0, 0, S, S)), (a * S, b * S))
        sheet.paste(t.resize((T, T), Image.NEAREST), ((i % 6) * (T + 6), (i // 6) * (T + 6)))
    sheet.save(sys.argv[1] if len(sys.argv) > 1 else 'hull_pictures.png'); print(len(keys), 'pictures:', ' '.join(keys))
    for k in keys:
        px = [pics[k].getpixel((x, y))[:3] for y in range(S) for x in range(S)]
        print(k, '#%02X%02X%02X' % tuple(sum(c[i] for c in px) // len(px) for i in range(3)))
