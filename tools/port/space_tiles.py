#!/usr/bin/env python3
"""tools/port/space_tiles.py — the pictures of the space kit's new blocks and materials, painted here (32 x 32, our own
art) into data/textures (the game's own pictures, under the DokuQuest Base pack: what it has wins):

  blocks: regolith, crude shale, moonsilver ore, frost fuel, heliotite ore, frozen crude, fire opal ore, gas pocket,
          refinery (front, side, top), fuel tank
  items:  crude lump, frost chunk, gas cell, fuel cell, raw moonsilver, moonsilver ingot, heliotite shard,
          sunbrass ingot, fire opal

Ores are painted as specks on stone: the game moves the specks onto whatever rock the ore sits in (render/ore_overlay).
Idempotent (the same pictures each run: seeded).

  python3 tools/port/space_tiles.py [data]"""
import pathlib, random, sys
from PIL import Image

S = 32

def load(p):
    return Image.open(p).convert('RGBA').resize((S, S), Image.NEAREST)

def clamp(v): return max(0, min(255, int(v)))

def shade(c, k): return (clamp(c[0] * k), clamp(c[1] * k), clamp(c[2] * k), c[3] if len(c) > 3 else 255)

def noise_fill(rng, base, spread, im=None):
    im = im or Image.new('RGBA', (S, S))
    for y in range(S):
        for x in range(S):
            k = 1 + (rng.random() - 0.5) * spread
            im.putpixel((x, y), shade(base, k))
    return im

def specks(rng, im, cols, n, size=(1, 3)):
    """clusters of ore: a few blobs, each a lit centre with darker edges"""
    for _ in range(n):
        cx, cy = rng.randrange(3, S - 3), rng.randrange(3, S - 3)
        r = rng.randint(*size)
        for y in range(cy - r, cy + r + 1):
            for x in range(cx - r, cx + r + 1):
                d = abs(x - cx) + abs(y - cy)
                if d > r or not (0 <= x < S and 0 <= y < S) or rng.random() < 0.2: continue
                c = cols[0] if d == 0 else cols[1] if d < r else cols[2]
                im.putpixel((x, y), c + (255,) if len(c) == 3 else c)
    return im

def strata(rng, im, cols):
    """horizontal bands, wavering"""
    y0 = 0
    while y0 < S:
        h = rng.randint(2, 5); col = rng.choice(cols)
        for x in range(S):
            off = int(1.2 * ((x * 7 + y0 * 13) % 5 - 2) / 2)
            for y in range(y0 + off, y0 + off + h):
                if 0 <= y < S: im.putpixel((x, y), shade(col, 1 + (rng.random() - 0.5) * 0.12))
        y0 += h
    return im

def item_blob(rng, cols, shape='lump'):
    im = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    if shape == 'lump':
        pts = [(16 + rng.randint(-2, 2), 16 + rng.randint(-2, 2))]
        for y in range(S):
            for x in range(S):
                d = ((x - 16) ** 2 / 90.0 + (y - 17) ** 2 / 64.0) + 0.15 * ((x * 13 + y * 7) % 5) / 5
                if d < 1:
                    lit = 1.25 - 0.5 * ((x - 10) ** 2 + (y - 10) ** 2) ** 0.5 / 16
                    c = cols[0] if d < 0.55 else cols[1]
                    im.putpixel((x, y), shade(c, lit * (1 + (rng.random() - 0.5) * 0.15)))
                elif d < 1.12: im.putpixel((x, y), shade(cols[2], 1))
    elif shape == 'ingot':
        for y in range(11, 22):
            inset = max(0, 14 - y) if y < 14 else 0
            for x in range(5 + inset + (21 - y) // 4, 27 - inset - (21 - y) // 4):
                top = y < 14
                c = cols[0] if top else cols[1]
                if x in (5 + inset + (21 - y) // 4, 26 - inset - (21 - y) // 4) or y == 21: c = cols[2]
                im.putpixel((x, y), shade(c, 1.1 if top else 1))
    elif shape == 'gem':
        for y in range(6, 27):
            w = 10 - abs(y - 13) if y < 13 else max(0, 10 - (y - 13) * 10 // 13)
            for x in range(16 - w, 16 + w + 1):
                k = 1.3 if (x - 16) < -(y - 13) // 2 else 0.85 if x > 17 else 1
                c = cols[0] if abs(x - 16) < w - 1 else cols[2]
                im.putpixel((x, y), shade(c, k))
        im.putpixel((13, 9), (255, 255, 255, 255)); im.putpixel((12, 10), (255, 255, 255, 230))
    elif shape == 'cell':   # a capsule cell, a band and a cap
        for y in range(5, 28):
            for x in range(10, 23):
                edge = x in (10, 22) or y in (5, 27)
                c = cols[2] if edge else cols[0] if 9 < y < 23 else cols[1]
                if 14 <= y <= 16 and not edge: c = cols[1]
                im.putpixel((x, y), shade(c, 1.2 if x < 14 else 0.9 if x > 19 else 1))
        for x in range(13, 20): im.putpixel((x, 4), cols[2]); im.putpixel((x, 3), cols[2])
    return im

def main(d):
    d = pathlib.Path(d)
    blk, itm = d / 'textures' / 'block', d / 'textures' / 'item'
    stone, tuff, ice, basalt = load(blk / 'stone.png'), load(blk / 'tuff.png'), load(blk / 'packed_ice.png'), load(blk / 'basalt.png')
    rng = random.Random(4041)
    out = {}
    # regolith: fine grey dust, a few darker grains and glassy flecks
    im = noise_fill(rng, (150, 148, 144), 0.22)
    for _ in range(40): im.putpixel((rng.randrange(S), rng.randrange(S)), shade((95, 93, 90), 1))
    for _ in range(10): im.putpixel((rng.randrange(S), rng.randrange(S)), (210, 214, 222, 255))
    out['block/regolith'] = im
    # crude shale: dark layered rock with glossy black lumps
    im = strata(rng, Image.new('RGBA', (S, S)), [(52, 48, 44), (66, 60, 54), (44, 41, 38), (74, 68, 60)])
    out['block/crude_shale'] = specks(rng, im, [(20, 18, 16), (12, 11, 10), (36, 33, 30)], 7, (1, 2))
    # moonsilver ore: pale blue-white crystals on stone
    out['block/moonsilver_ore'] = specks(rng, stone.copy(), [(236, 244, 255), (188, 206, 232), (120, 138, 170)], 6, (1, 2))
    # frost fuel: bright cyan ice crystals in stone, glowing faintly
    out['block/frost_fuel'] = specks(rng, stone.copy(), [(220, 255, 255), (120, 232, 250), (60, 150, 190)], 7, (1, 3))
    # heliotite: orange-gold glints
    out['block/heliotite_ore'] = specks(rng, stone.copy(), [(255, 214, 120), (234, 150, 50), (150, 82, 30)], 6, (1, 2))
    # frozen crude: black lumps caught in packed ice
    out['block/frozen_crude'] = specks(rng, ice.copy(), [(16, 16, 20), (30, 30, 36), (70, 78, 96)], 6, (1, 3))
    # fire opal: red and orange stones with teal fire
    im = specks(rng, stone.copy(), [(255, 120, 60), (210, 50, 40), (110, 30, 30)], 5, (1, 2))
    out['block/fire_opal_ore'] = specks(rng, im, [(110, 255, 220), (40, 190, 170), (30, 110, 100)], 3, (0, 1))
    # gas pocket: cracked yellow rock with green-grey seams
    im = noise_fill(rng, (196, 176, 78), 0.18)
    for _ in range(5):
        x, y = rng.randrange(S), rng.randrange(S)
        for _k in range(12):
            if 0 <= x < S and 0 <= y < S: im.putpixel((x, y), (96, 112, 70, 255))
            x += rng.choice((-1, 0, 1)); y += rng.choice((0, 1))
    out['block/gas_pocket'] = im
    # the refinery: a steel casing, a gauge and a valve on its front, a funnel on top
    side = noise_fill(rng, (128, 132, 138), 0.08)
    for x in range(S): side.putpixel((x, 0), (80, 84, 90, 255)); side.putpixel((x, S - 1), (70, 74, 80, 255))
    for y in range(S): side.putpixel((0, y), (80, 84, 90, 255)); side.putpixel((S - 1, y), (70, 74, 80, 255))
    for y in (8, 23):
        for x in range(2, S - 2): side.putpixel((x, y), (96, 100, 106, 255))
    out['block/refinery_side'] = side
    front = side.copy()
    for y in range(6, 14):
        for x in range(6, 14): front.putpixel((x, y), (230, 230, 210, 255) if (x - 10) ** 2 + (y - 10) ** 2 < 14 else front.getpixel((x, y)))
    for i in range(4): front.putpixel((10 + i // 2, 10 - i), (200, 40, 30, 255))
    for y in range(16, 28):
        for x in range(16, 28):
            dd = (x - 22) ** 2 + (y - 22) ** 2
            if 16 < dd < 30: front.putpixel((x, y), (190, 40, 36, 255))
            elif dd < 4: front.putpixel((x, y), (150, 30, 28, 255))
    for i in range(16, 28): front.putpixel((i, 22), (190, 40, 36, 255)); front.putpixel((22, i), (190, 40, 36, 255))
    out['block/refinery_front'] = front
    top = side.copy()
    for y in range(S):
        for x in range(S):
            dd = (x - 16) ** 2 + (y - 16) ** 2
            if dd < 64: top.putpixel((x, y), shade((40, 42, 46), 1 + dd / 200))
            elif dd < 90: top.putpixel((x, y), (90, 94, 100, 255))
    out['block/refinery_top'] = top
    # the fuel tank: a riveted drum seen from the side, a gauge window
    tank = noise_fill(rng, (176, 70, 48), 0.08)
    for y in (3, 28):
        for x in range(S): tank.putpixel((x, y), (120, 46, 32, 255))
    for x in range(2, S, 6):
        for y in (3, 28): tank.putpixel((x, y), (220, 200, 180, 255))
    for y in range(8, 24):
        for x in range(13, 19): tank.putpixel((x, y), (30, 30, 34, 255) if y < 15 else (90, 230, 250, 255))
    out['block/fuel_tank'] = tank
    # items
    out['item/crude_lump'] = item_blob(rng, [(46, 40, 34), (24, 21, 18), (10, 9, 8)])
    out['item/frost_chunk'] = item_blob(rng, [(200, 250, 255), (110, 220, 245), (50, 120, 160)], 'gem')
    out['item/gas_cell'] = item_blob(rng, [(210, 200, 90), (120, 140, 80), (60, 66, 50)], 'cell')
    out['item/fuel_cell'] = item_blob(rng, [(90, 220, 250), (240, 200, 60), (40, 60, 80)], 'cell')
    out['item/raw_moonsilver'] = item_blob(rng, [(210, 222, 240), (150, 166, 196), (80, 90, 110)])
    out['item/moonsilver_ingot'] = item_blob(rng, [(236, 244, 255), (186, 204, 230), (110, 126, 156)], 'ingot')
    out['item/heliotite_shard'] = item_blob(rng, [(255, 200, 100), (230, 140, 50), (130, 70, 26)], 'gem')
    out['item/sunbrass_ingot'] = item_blob(rng, [(255, 226, 130), (224, 168, 60), (140, 96, 30)], 'ingot')
    out['item/fire_opal'] = item_blob(rng, [(255, 110, 60), (90, 230, 200), (110, 30, 24)], 'gem')
    for k, im in out.items():
        p = d / 'textures' / (k + '.png'); p.parent.mkdir(parents=True, exist_ok=True)
        im.save(p)
    print('space_tiles: %d pictures' % len(out))

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
