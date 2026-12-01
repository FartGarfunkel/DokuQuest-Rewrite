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
    # the ship computer: a dark case, rows of small lights, a slot; its sides ridged steel
    case = noise_fill(rng, (70, 74, 82), 0.06)
    for x in range(S): case.putpixel((x, 0), (50, 52, 58, 255)); case.putpixel((x, S - 1), (40, 42, 48, 255))
    for y in range(S): case.putpixel((0, y), (50, 52, 58, 255)); case.putpixel((S - 1, y), (40, 42, 48, 255))
    out['block/computer_side'] = case.copy()
    front = case.copy()
    for y in range(4, 14):
        for x in range(4, 28): front.putpixel((x, y), (22, 24, 28, 255))
    for row, y in enumerate((6, 9, 12)):
        for i, x in enumerate(range(6, 27, 3)):
            col = [(90, 255, 120), (255, 200, 60), (255, 80, 60), (100, 200, 255)][(row * 7 + i * 3) % 4] if rng.random() < 0.7 else (40, 44, 50)
            front.putpixel((x, y), col + (255,))
    for x in range(8, 24): front.putpixel((x, 20), (18, 18, 20, 255)); front.putpixel((x, 21), (30, 30, 34, 255))
    for x in range(6, 26, 4):
        for y in (26, 27): front.putpixel((x, y), (110, 116, 126, 255))
    out['block/computer_front'] = front
    # the monitor: a black screen in a grey bezel (the picture is drawn over it while it runs)
    mon = noise_fill(rng, (118, 122, 130), 0.05)
    for y in range(3, 29):
        for x in range(3, 29): mon.putpixel((x, y), (8, 10, 12, 255) if 4 <= x <= 27 and 4 <= y <= 27 else (60, 62, 68, 255))
    mon.putpixel((27, 29), (90, 255, 120, 255))
    out['block/monitor_front'] = mon
    out['block/monitor_side'] = noise_fill(rng, (118, 122, 130), 0.05)
    # the keyboard's top: rows of keys
    kb = noise_fill(rng, (96, 100, 108), 0.05)
    for row in range(5):
        y0 = 4 + row * 5
        for k in range(7):
            x0 = 2 + k * 4 + (row % 2)
            for y in range(y0, y0 + 3):
                for x in range(x0, x0 + 3):
                    if x < S - 1: kb.putpixel((x, y), (210, 214, 222, 255) if y == y0 else (176, 180, 190, 255))
    out['block/keyboard_top'] = kb
    # the waystation's services: the fuel depot (a pump and its read-out), the med bay (a white panel, a red cross), the
    # trade terminal (a screen of rows)
    panel = noise_fill(rng, (214, 216, 222), 0.04)
    for x in range(S): panel.putpixel((x, 0), (150, 154, 162, 255)); panel.putpixel((x, S - 1), (130, 134, 142, 255))
    for y in range(S): panel.putpixel((0, y), (150, 154, 162, 255)); panel.putpixel((S - 1, y), (130, 134, 142, 255))
    out['block/station_side'] = panel.copy()
    dep = panel.copy()
    for y in range(4, 12):
        for x in range(5, 27): dep.putpixel((x, y), (12, 20, 16, 255))
    for i, x in enumerate(range(7, 25, 3)): dep.putpixel((x, 8), (90, 255, 140, 255) if i % 2 == 0 else (240, 200, 60, 255))
    for y in range(14, 28):
        for x in range(12, 20): dep.putpixel((x, y), (236, 180, 40, 255) if x in (12, 19) or y in (14, 27) else (210, 150, 30, 255))
    for y in range(18, 26): dep.putpixel((22, y), (40, 40, 44, 255)); dep.putpixel((23, y), (40, 40, 44, 255))
    out['block/depot_front'] = dep
    med = panel.copy()
    for y in range(8, 24):
        for x in range(13, 19): med.putpixel((x, y), (220, 40, 40, 255))
    for y in range(13, 19):
        for x in range(8, 24): med.putpixel((x, y), (220, 40, 40, 255))
    out['block/medbay_front'] = med
    term = panel.copy()
    for y in range(4, 26):
        for x in range(4, 28): term.putpixel((x, y), (10, 14, 26, 255))
    for row in range(5):
        for x in range(6, 6 + rng.randint(10, 20)): term.putpixel((x, 7 + row * 4), (120, 200, 255, 255))
        for x in range(22, 26): term.putpixel((x, 7 + row * 4), (240, 200, 60, 255))
    out['block/terminal_front'] = term
    rsp = noise_fill(rng, (70, 74, 82), 0.05)   # the redstone port: a dark case, a red jack on each side, its top a red gem in a socket
    for y in range(11, 21):
        for x in range(11, 21): rsp.putpixel((x, y), (30, 30, 34, 255) if x in (11, 20) or y in (11, 20) else (190, 30, 30, 255) if (x + y) % 3 else (240, 70, 60, 255))
    for x in range(S): rsp.putpixel((x, 0), (110, 114, 122, 255)); rsp.putpixel((x, S - 1), (40, 42, 48, 255))
    out['block/rsport_side'] = rsp
    rst = rsp.copy()
    for y in range(8, 24):
        for x in range(8, 24):
            r = ((x - 15.5) ** 2 + (y - 15.5) ** 2) ** 0.5
            if r < 7: rst.putpixel((x, y), (255, 90, 70, 255) if r < 3 else (200, 30, 30, 255))
    out['block/rsport_top'] = rst
    yard = panel.copy()   # the shipyard: a ship's outline on a blue plan, a wrench over it
    for y in range(4, 26):
        for x in range(4, 28): yard.putpixel((x, y), (24, 52, 110, 255))
    for x in range(8, 24): yard.putpixel((x, 18), (220, 236, 255, 255))
    for x in range(10, 22): yard.putpixel((x, 12), (220, 236, 255, 255))
    for y in range(12, 19): yard.putpixel((10 - (y - 12) // 3, y), (220, 236, 255, 255)); yard.putpixel((21 + (y - 12) // 3, y), (220, 236, 255, 255))
    for y in range(8, 12): yard.putpixel((16, y), (220, 236, 255, 255))
    for i in range(7): yard.putpixel((20 + i // 2, 21 + i // 2), (240, 200, 60, 255))
    out['block/shipyard_front'] = yard
    board = panel.copy()   # the job board: notes pinned on a cork panel, a lit strip over it
    for y in range(3, 29):
        for x in range(3, 29): board.putpixel((x, y), (150, 110, 70, 255) if (x * 3 + y) % 7 else (130, 94, 58, 255))
    for x in range(3, 29): board.putpixel((x, 3), (120, 220, 255, 255)); board.putpixel((x, 4), (90, 180, 230, 255))
    for (nx, ny, w, h) in [(5, 7, 9, 8), (17, 6, 10, 9), (6, 18, 10, 8), (19, 18, 8, 8)]:
        for y in range(ny, ny + h):
            for x in range(nx, nx + w): board.putpixel((x, y), (236, 230, 214, 255))
        for k in range(2, h - 1, 2):
            for x in range(nx + 1, nx + w - 1): board.putpixel((x, ny + k), (120, 116, 108, 255))
        board.putpixel((nx + w // 2, ny), (220, 40, 40, 255))
    out['block/jobboard_front'] = board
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
    # the keel kits: a steel beam on a crate's slats, banded moonsilver (Mk 2) or sunbrass (Mk 3)
    for mk, band in (('mk2', (200, 214, 236)), ('mk3', (232, 176, 60))):
        im = Image.new('RGBA', (S, S), (0, 0, 0, 0))
        for y in range(18, 28):
            for x in range(3, 29): im.putpixel((x, y), (122, 90, 52, 255) if (y - 18) % 3 else (86, 62, 36, 255))
        for y in range(8, 18):
            for x in range(5, 27):
                edge = y in (8, 17) or x in (5, 26)
                im.putpixel((x, y), (70, 74, 82, 255) if edge else (132, 138, 148, 255))
        for x in (9, 16, 22):
            for y in range(7, 19): im.putpixel((x, y), band + (255,)); im.putpixel((x + 1, y), tuple(int(c * 0.75) for c in band) + (255,))
        for x in range(6, 26, 4): im.putpixel((x, 12), (60, 62, 70, 255))
        out['item/keel_kit_' + mk] = im
    # the suit modules: a small rounded cartridge with a coloured window and contacts, a mark for each
    MODS = {'air_reserve': (120, 200, 255), 'heater': (255, 120, 40), 'cooler': (120, 230, 255), 'rad_baffle': (190, 255, 90),
            'shock_pads': (230, 200, 120), 'signal_booster': (200, 140, 255), 'med_gel': (255, 90, 120), 'spore_filter': (150, 210, 120)}
    for k, col in MODS.items():
        im = Image.new('RGBA', (S, S), (0, 0, 0, 0))
        for y in range(7, 25):
            for x in range(7, 25):
                if (x in (7, 24)) and (y in (7, 24)): continue
                edge = x in (7, 24) or y in (7, 24)
                im.putpixel((x, y), (58, 62, 70, 255) if edge else (150, 156, 166, 255))
        for y in range(10, 18):
            for x in range(10, 22): im.putpixel((x, y), col + (255,) if (x + y) % 5 else tuple(min(255, c + 50) for c in col) + (255,))
        for x in range(9, 24, 3):
            for y in range(25, 28): im.putpixel((x, y), (214, 176, 70, 255))
        for x in range(11, 21): im.putpixel((x, 21), (80, 84, 92, 255))
        out['item/mod_' + k] = im
    bench = panel.copy()   # the suit bench: a suit's outline on a rack, tools hung beside it
    for y in range(5, 27):
        for x in range(9, 23):
            dx = abs(x - 16)
            inside = (y < 11 and dx <= 3) or (11 <= y < 20 and dx <= 6) or (y >= 20 and (3 <= dx <= 6))
            if inside: bench.putpixel((x, y), (236, 236, 240, 255) if y % 4 else (200, 120, 40, 255))
    for y in range(6, 10):
        for x in range(14, 19): bench.putpixel((x, y), (60, 140, 200, 255))
    for y in range(8, 24): bench.putpixel((4, y), (90, 94, 102, 255)); bench.putpixel((27, y), (90, 94, 102, 255))
    out['block/suitbench_front'] = bench
    life = panel.copy()   # the life support unit: a round fan grille, two green lights
    for y in range(4, 26):
        for x in range(6, 26):
            dx, dy = x - 15.5, y - 14.5
            r = (dx * dx + dy * dy) ** 0.5
            if r < 9.5: life.putpixel((x, y), (40, 44, 52, 255) if r > 8.5 or int(r) % 3 == 0 or abs(dx) < 1 or abs(dy) < 1 else (110, 116, 126, 255))
    for x in (9, 22):
        for y in range(27, 30): life.putpixel((x, y), (90, 255, 140, 255)); life.putpixel((x + 1, y), (60, 200, 110, 255))
    out['block/lifesupport_front'] = life
    bl = Image.new('RGBA', (S, S), (0, 0, 0, 0))   # breathleaf: broad pale leaves on a stem, their veins glowing faintly
    import math
    for leaf, (ang, ln) in enumerate([(-1.1, 13), (-0.5, 15), (0.0, 16), (0.55, 14), (1.15, 12)]):
        for k in range(ln):
            cx, cy = 16 + math.sin(ang) * k, 30 - math.cos(ang) * k * 1.1
            w = max(0, int(3.5 * math.sin(math.pi * k / ln)))
            for e in range(-w, w + 1):
                x, y = int(cx + e * math.cos(ang)), int(cy + e * math.sin(ang) * 0.5)
                if 0 <= x < S and 0 <= y < S: bl.putpixel((x, y), (150, 230, 200, 255) if e == 0 else (70, 170, 140, 255) if abs(e) < w else (40, 120, 100, 255))
    out['block/breathleaf'] = bl
    # nebulite: violet-blue shards with a white glint in dark rock; the shard, a cluster of three blades
    deep = noise_fill(rng, (46, 44, 58), 0.08)
    out['block/nebulite_ore'] = specks(rng, deep, [(120, 110, 255), (180, 110, 255), (230, 220, 255)], 7, (1, 3))
    sh = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    for (cx, top, w) in [(12, 8, 3), (17, 4, 4), (22, 10, 3)]:
        for y in range(top, 27):
            half = max(0, int(w * min(1.0, (y - top) / 6.0)))
            for x in range(cx - half, cx + half + 1):
                t = (x - (cx - half)) / max(1, 2 * half)
                sh.putpixel((x, y), (226, 220, 255, 255) if t < 0.3 else (140, 120, 250, 255) if t < 0.7 else (92, 70, 200, 255))
    out['item/nebulite_shard'] = sh
    # the ship's wrench: a steel shaft corner to corner, an open jaw at the top, a copper grip
    wr = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    for k in range(6, 24):
        for w in (-1, 0, 1):
            x, y = k + w, 31 - k
            col = (196, 120, 60, 255) if k < 13 else (150, 156, 168, 255) if w else (186, 192, 204, 255)
            if 0 <= x < S and 0 <= y < S: wr.putpixel((x, y), col)
    for (x, y) in [(22, 4), (23, 4), (24, 4), (25, 5), (26, 6), (26, 7), (26, 8), (21, 5), (20, 6), (22, 9), (23, 9), (24, 9), (25, 8), (19, 7), (19, 8), (20, 9)]:
        wr.putpixel((x, y), (150, 156, 168, 255))
    out['item/ship_wrench'] = wr
    # the air canister: a pale blue bottle with a valve
    ac = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    for y in range(9, 28):
        for x in range(10, 22):
            if (y in (9, 27)) and (x in (10, 21)): continue
            edge = x in (10, 21) or y in (9, 27)
            ac.putpixel((x, y), (70, 110, 150, 255) if edge else (150, 205, 245, 255) if x < 15 else (110, 170, 220, 255))
    for y in range(4, 9):
        for x in range(14, 18): ac.putpixel((x, y), (150, 156, 168, 255))
    for x in range(12, 20): ac.putpixel((x, 5), (120, 126, 138, 255))
    for x in range(11, 21): ac.putpixel((x, 18), (240, 240, 250, 255))
    out['item/air_canister'] = ac
    # the ore scanner: a handset with a green screen of blips and an aerial; the hull welder: a nozzle, a grip, a hot tip
    sc = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    for y in range(7, 29):
        for x in range(9, 23): sc.putpixel((x, y), (60, 64, 72, 255) if x in (9, 22) or y in (7, 28) else (120, 126, 136, 255))
    for y in range(10, 20):
        for x in range(11, 21): sc.putpixel((x, y), (20, 60, 30, 255))
    for (x, y) in [(13, 12), (17, 15), (15, 17), (19, 11)]: sc.putpixel((x, y), (120, 255, 140, 255))
    for x in range(11, 21): sc.putpixel((x, 14), (60, 140, 70, 255))
    for y in range(2, 8): sc.putpixel((20, y), (150, 156, 168, 255))
    sc.putpixel((20, 1), (240, 60, 50, 255))
    for x in (12, 15, 18):
        for y in (22, 25): sc.putpixel((x, y), (200, 200, 210, 255)); sc.putpixel((x + 1, y), (200, 200, 210, 255))
    out['item/ore_scanner'] = sc
    wd = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    for k in range(4, 22):
        for w in (-2, -1, 0, 1):
            x, y = k + w, 27 - k
            if 0 <= x < S and 0 <= y < S: wd.putpixel((x, y), (200, 120, 60, 255) if k < 10 else (150, 156, 168, 255) if w else (190, 196, 206, 255))
    for (x, y) in [(23, 5), (24, 4), (25, 3), (26, 2), (24, 5), (25, 4)]: wd.putpixel((x, y), (255, 200, 80, 255))
    wd.putpixel((27, 1), (255, 255, 220, 255))
    out['item/hull_welder'] = wd
    # the Ship Keel: a heavy steel beam with a glowing blue seam, bolted
    kt = noise_fill(rng, (92, 98, 110), 0.06)
    for x in range(S):
        for y in (14, 15, 16, 17): kt.putpixel((x, y), (90, 200, 255, 255) if y in (15, 16) else (50, 120, 180, 255))
    for (x, y) in [(4, 6), (27, 6), (4, 25), (27, 25), (15, 6), (15, 25)]: kt.putpixel((x, y), (190, 196, 206, 255)); kt.putpixel((x + 1, y + 1), (50, 54, 62, 255))
    out['block/keel_side'] = kt
    ktop = noise_fill(rng, (92, 98, 110), 0.06)
    for i in range(S): ktop.putpixel((i, i), (90, 200, 255, 255)); ktop.putpixel((S - 1 - i, i), (90, 200, 255, 255))
    for y in range(12, 20):
        for x in range(12, 20): ktop.putpixel((x, y), (140, 230, 255, 255))
    out['block/keel_top'] = ktop
    # electronics: copper wire on a spool; the circuit board (green, copper traces, gold pads); the logic core and the coil
    # have the space kit's models, and pictures for the book
    wire = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    for y in range(8, 25):
        for x in range(8, 24):
            r = ((x - 15.5) ** 2 + ((y - 16) * 1.3) ** 2) ** 0.5
            if 4 < r < 9: wire.putpixel((x, y), (214, 130, 70, 255) if (x + y) % 3 else (160, 90, 50, 255))
    for x in range(22, 29): wire.putpixel((x, 12 + (x - 22) // 2), (214, 130, 70, 255))
    out['item/copper_wire'] = wire
    pcb = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    for y in range(6, 26):
        for x in range(4, 28): pcb.putpixel((x, y), (30, 110, 60, 255) if x in (4, 27) or y in (6, 25) else (40, 140, 72, 255))
    for (x0, y0, x1, y1) in [(7, 10, 20, 10), (20, 10, 20, 20), (9, 15, 16, 15), (12, 20, 25, 20), (7, 22, 7, 13)]:
        for x in range(x0, x1 + 1):
            for y in range(y0, y1 + 1): pcb.putpixel((x, y), (200, 140, 70, 255))
    for (x, y) in [(7, 10), (20, 20), (16, 15), (25, 20), (7, 22)]:
        for dx in (0, 1):
            for dy in (0, 1): pcb.putpixel((x + dx - 1, y + dy - 1), (240, 200, 80, 255))
    out['item/circuit_board'] = pcb
    core = pcb.copy()
    for y in range(11, 21):
        for x in range(10, 22): core.putpixel((x, y), (30, 32, 38, 255))
    for x in range(11, 21, 2): core.putpixel((x, 10), (240, 200, 80, 255)); core.putpixel((x, 21), (240, 200, 80, 255))
    out['item/logic_core'] = core
    coil = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    for y in range(9, 24):
        for x in range(10, 22): coil.putpixel((x, y), (214, 130, 70, 255) if y % 2 else (160, 90, 50, 255))
    for x in range(7, 25): coil.putpixel((x, 8), (140, 146, 158, 255)); coil.putpixel((x, 24), (140, 146, 158, 255))
    out['item/copper_coil'] = coil
    # the star chart: a dark map of stars, a route traced across it, on a rolled edge
    im = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    r2 = random.Random(9)
    for y in range(5, 27):
        for x in range(4, 28): im.putpixel((x, y), (60, 48, 32, 255) if x in (4, 27) or y in (5, 26) else (18, 24, 54, 255))
    for _ in range(26): im.putpixel((r2.randrange(6, 26), r2.randrange(7, 25)), (230, 230, 255, 255))
    for a, b in [((8, 10), (14, 14)), ((14, 14), (20, 9)), ((20, 9), (24, 18))]:
        for t in range(12): im.putpixel((int(a[0] + (b[0] - a[0]) * t / 11), int(a[1] + (b[1] - a[1]) * t / 11)), (120, 200, 255, 255))
    out['item/star_chart'] = im
    for k, im in out.items():
        p = d / 'textures' / (k + '.png'); p.parent.mkdir(parents=True, exist_ok=True)
        im.save(p)
    print('space_tiles: %d pictures' % len(out))

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
