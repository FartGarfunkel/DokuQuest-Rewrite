"""tools/port/settlements_props.py — the settlements' furniture and props as low-poly models (used by
tools/port/settlements.py): chunky, warm pieces for block-built rooms — tables, chairs, stools, benches, beds, barrels,
kegs, crates, sacks, shelves of bottles and jars, bookcases, a bar counter, candle chandeliers, wall lanterns, hearths,
rugs and banners in their colours, potted plants, the smith's anvil, forge, bench and tool rack, the alchemist's cauldron,
table and shelves of glowing bottles and hung herbs, the mage's crystal ball, rune circle and lectern, the shrine's altar
and statue, the crypt's coffins, urns, bones and cobwebs, the market's stalls, the plaza's well, lamp posts, hanging
trade signs, a firewood stack, a notice board and ivy. Each a list of the low-poly kit's shapes in
data/space/props_settle.json (assets/prop_data.h builds them), painted from the DokuQuest Base pack's own pictures (its
planks, logs, barrels, wools, stone, candles, books, chain); only flames, embers, brews and crystals glow, glass is glass.
Model space as every prop's: one block across, the foot at y -0.5, the back toward -z, its user at +z; a wall piece hangs
on the wall behind it (its back at -z)."""
import json, math
from items_space_props import box, pbox, shaft, ball, ring, r3, rot

# the kit's paints (a key per role): the Base pack's pictures
PAINTS = {
    'wood': {'tile': 'planks', 'k': 1.08}, 'dark': {'tile': 'spruce_planks', 'k': 1.04}, 'pale': {'tile': 'birch_planks'},
    'log': {'tile': 'log_side'}, 'bark': {'tile': 'spruce_log_side'}, 'strip': {'tile': 'stripped_spruce_log_side'},
    'iron': {'tile': 'anvil'}, 'ironlt': {'tile': 'iron_block'}, 'chain': {'tile': 'chain'}, 'gold': {'tile': 'gold_block'},
    'copper': {'tile': 'copper_block'}, 'stone': {'tile': 'stone_bricks'}, 'cobble': {'tile': 'cobblestone'},
    'smooth': {'tile': 'smooth_stone'}, 'dstone': {'tile': 'polished_basalt'}, 'calcite': {'tile': 'calcite'},
    'barrel': {'tile': 'barrel_side', 'k': 1.1}, 'barreltop': {'tile': 'barrel_top', 'k': 1.08}, 'books': {'tile': 'bookshelf'},
    'book': {'tile': 'book'}, 'paper': {'tile': 'paper'}, 'map': {'tile': 'filled_map'}, 'candle': {'tile': 'candle'},
    'wool': {'tile': 'wool'}, 'straw': {'tile': 'thatch'}, 'sack': {'tile': 'brown_wool', 'k': 1.15},
    'red': {'tile': 'red_wool'}, 'blue': {'tile': 'blue_wool'}, 'green': {'tile': 'green_wool'}, 'yellow': {'tile': 'yellow_wool'},
    'cyan': {'tile': 'cyan_wool'}, 'orange': {'tile': 'orange_wool'}, 'purple': {'tile': 'purple_wool'}, 'black': {'tile': 'black_wool'},
    'leaf': {'tile': 'azalea_leaves'}, 'fern': {'tile': 'fern'}, 'vine': {'tile': 'vine'}, 'web': {'tile': 'cobweb'},
    'pot': {'tile': 'terracotta'}, 'clay': {'tile': 'orange_terracotta'}, 'soil': {'tile': 'dirt'}, 'bone': {'tile': 'bone_block_side'},
    'bread': {'tile': 'bread'}, 'cauldron': {'tile': 'cauldron_side'}, 'coal': {'tile': 'campfire_log'},
    'lectern': {'tile': 'lectern_top'}, 'obsid': {'tile': 'crying_obsidian'}, 'amethyst': {'tile': 'amethyst_block'},
    'flame': {'glow': [255, 176, 72]}, 'lampglass': {'glow': [214, 138, 56]}, 'ember': {'glow': [255, 110, 40]}, 'candleglow': {'glow': [255, 214, 140]},
    'brew': {'glow': [96, 230, 120]}, 'arcane': {'glow': [120, 170, 255]}, 'violet': {'glow': [200, 120, 255]},
    'rose': {'glow': [255, 96, 140]}, 'amber': {'glow': [255, 190, 80]},
    'glass': {'glass': [190, 220, 230]}, 'gglass': {'glass': [140, 210, 150]}, 'bglass': {'glass': [140, 170, 230]},
    'rglass': {'glass': [220, 130, 130]}, 'wine': {'glass': [130, 40, 60]},
}
COLOURS = ['red', 'blue', 'green', 'yellow', 'cyan', 'orange', 'purple']
LIGHT_WARM = [1.0, 0.72, 0.4]


def quad(a, b, c, d, p): return {'quad': [r3(a), r3(b), r3(c), r3(d)], 'p': p}


def legs4(x, z, y0, y1, w=0.045, p='dark'):
    return [box((sx * x, (y0 + y1) / 2, sz * z), (w, (y1 - y0) / 2, w), p, 0.01) for sx in (-1, 1) for sz in (-1, 1)]


def candle(x, y, z, h=0.12, r=0.03):   # a candle standing at (x, y, z): its wax, its wick's flame
    return [shaft((x, y, z), (x, y + h, z), r, r * 0.92, 'candle', 6), ball((x, y + h + 0.03, z), (0.018, 0.035, 0.018), 'candleglow', 3, 5)]


def mug(x, y, z):
    return [shaft((x, y, z), (x, y + 0.09, z), 0.035, 0.038, 'barrel', 6), box((x + 0.045, y + 0.05, z), (0.008, 0.03, 0.008), 'iron', 0.003)]


def bottle(x, y, z, p='wine', h=0.14):
    return [shaft((x, y, z), (x, y + h * 0.65, z), 0.032, 0.032, p, 6), shaft((x, y + h * 0.65, z), (x, y + h, z), 0.032, 0.012, p, 6),
            shaft((x, y + h, z), (x, y + h + 0.02, z), 0.014, 0.014, 'wood', 4)]


# ------------------------------------------------------------------ seating and tables
def table():
    return legs4(0.4, 0.4, -0.5, 0.05) + [pbox((0, 0.08, 0), (0.49, 0.035, 0.49), 'dark', 'wood'),
            box((0, -0.32, 0.4), (0.36, 0.022, 0.022), 'dark'), box((0, -0.32, -0.4), (0.36, 0.022, 0.022), 'dark'),
            pbox((0, 0.035, 0), (0.44, 0.012, 0.44), 'dark', 'dark')]


def table_feast():   # a table laid: plates, tankards, a loaf, a candle
    ops = table()
    for x, z in ((-0.25, -0.22), (0.25, 0.22), (0.22, -0.25)):
        ops.append(shaft((x, 0.115, z), (x, 0.125, z), 0.1, 0.11, 'ironlt', 8))
    ops += mug(-0.28, 0.115, 0.22) + mug(0.05, 0.115, -0.3)
    ops += [ball((0.02, 0.17, 0.08), (0.12, 0.06, 0.07), 'bread', 3, 7, ), ball((-0.05, 0.16, 0.12), (0.05, 0.04, 0.05), 'red', 3, 5)]
    ops += candle(0.3, 0.115, -0.02, 0.1)
    return ops


def table_work():   # a work table: papers, a map, an inkwell and a candle
    ops = table()
    ops += [box((-0.1, 0.12, 0.05), (0.22, 0.004, 0.16), 'map', 0.001, yaw=8), box((0.25, 0.122, -0.15), (0.1, 0.004, 0.13), 'paper', 0.001, yaw=-15),
            shaft((0.28, 0.115, 0.22), (0.28, 0.16, 0.22), 0.03, 0.025, 'black', 6), shaft((0.28, 0.16, 0.22), (0.33, 0.27, 0.25), 0.004, 0.012, 'wool', 3),
            pbox((-0.3, 0.16, -0.25), (0.1, 0.045, 0.07), 'book', None, None, yaw=20)]
    ops += candle(-0.32, 0.115, 0.28, 0.08)
    return ops


def chair():
    return legs4(0.2, 0.2, -0.5, -0.1, 0.035) + [
        pbox((0, -0.08, 0.01), (0.25, 0.03, 0.24), 'dark', 'wood'),
        box((-0.2, 0.2, -0.21), (0.035, 0.29, 0.035), 'dark', 0.01), box((0.2, 0.2, -0.21), (0.035, 0.29, 0.035), 'dark', 0.01),
        pbox((0, 0.42, -0.21), (0.23, 0.05, 0.03), 'wood', 'dark'), pbox((0, 0.18, -0.215), (0.17, 0.035, 0.02), 'wood', 'dark'),
        box((0, -0.3, 0.2), (0.17, 0.02, 0.02), 'dark'), box((0, -0.3, -0.2), (0.17, 0.02, 0.02), 'dark')]


def stool():
    ops = [shaft((0, -0.12, 0), (0, -0.07, 0), 0.22, 0.23, 'wood', 10), shaft((0, -0.07, 0), (0, -0.05, 0), 0.23, 0.21, 'dark', 10)]
    for k in range(3):
        a = k * 2 * math.pi / 3
        ops.append(shaft((0.12 * math.cos(a), -0.12, 0.12 * math.sin(a)), (0.2 * math.cos(a), -0.5, 0.2 * math.sin(a)), 0.03, 0.025, 'dark', 5))
    return ops


def bench():
    return [pbox((0, -0.12, 0), (0.49, 0.035, 0.17), 'dark', 'wood'), pbox((-0.36, -0.32, 0), (0.035, 0.18, 0.14), 'dark', 'dark'),
            pbox((0.36, -0.32, 0), (0.035, 0.18, 0.14), 'dark', 'dark'), box((0, -0.36, 0), (0.33, 0.02, 0.02), 'dark')]


def bed_halves():
    """foot and head halves (each its own cell; the head toward -z of the foot), and the whole bed for the item"""
    foot = [pbox((0, -0.36, 0), (0.46, 0.08, 0.5), 'wood', 'wood'), pbox((0, -0.22, 0), (0.42, 0.07, 0.49), 'straw', 'straw'),
            pbox((0, -0.14, 0.05), (0.44, 0.03, 0.44), 'red', 'red'), pbox((0, -0.25, 0.47), (0.48, 0.2, 0.035), 'dark', 'dark'),
            box((-0.44, -0.44, 0.44), (0.04, 0.06, 0.04), 'dark'), box((0.44, -0.44, 0.44), (0.04, 0.06, 0.04), 'dark')]
    head = [pbox((0, -0.36, 0), (0.46, 0.08, 0.5), 'wood', 'wood'), pbox((0, -0.22, 0), (0.42, 0.07, 0.49), 'straw', 'straw'),
            pbox((0, -0.14, 0.2), (0.44, 0.03, 0.3), 'red', 'red'), box((0, -0.11, -0.28), (0.3, 0.06, 0.14), 'wool', 0.05),
            pbox((0, 0.0, -0.47), (0.48, 0.42, 0.035), 'dark', 'dark'), pbox((0, 0.36, -0.47), (0.5, 0.04, 0.05), 'wood', 'wood'),
            box((-0.44, -0.44, -0.44), (0.04, 0.06, 0.04), 'dark'), box((0.44, -0.44, -0.44), (0.04, 0.06, 0.04), 'dark')]
    def moved(ops, dz):
        out = []
        for o in ops:
            o = json.loads(json.dumps(o))
            for k in ('box', 'pbox', 'shaft', 'to', 'ball', 'ring'):
                if k in o: o[k] = r3([o[k][0] * 0.5, -0.5 + (o[k][1] + 0.5) * 0.5, (o[k][2] + dz) * 0.5])
            for k in ('h', 'r'):
                if k in o and isinstance(o[k], list) and len(o[k]) == 3: o[k] = r3([x * 0.5 for x in o[k]])
            if 'shaft' in o: o['r'] = [x * 0.5 for x in o['r']]
            if 'ch' in o: o['ch'] *= 0.5
            out.append(o)
        return out
    return foot, head, moved(head, -0.5) + moved(foot, 0.5)


def counter():   # a bar counter's section: its customers at +z, the barman behind at -z
    return [pbox((0, -0.08, 0.02), (0.5, 0.42, 0.36), 'dark', 'wood', 'wood'), pbox((0, 0.37, 0.06), (0.5, 0.035, 0.44), 'dark', 'wood'),
            box((0, -0.46, 0.36), (0.5, 0.04, 0.03), 'dark', 0.008), box((0, 0.1, 0.39), (0.5, 0.02, 0.02), 'iron', 0.006)] + mug(0.22, 0.405, 0.2)


# ------------------------------------------------------------------ stores and clutter
def barrel(h=0.46):
    return [shaft((0, -0.5, 0), (0, -0.05, 0), 0.33, 0.38, 'barrel', 12), shaft((0, -0.05, 0), (0, h - 0.04, 0), 0.38, 0.33, 'barrel', 12),
            shaft((0, h - 0.04, 0), (0, h, 0), 0.31, 0.3, 'barreltop', 12),
            ring((0, -0.4, 0), (0, 1, 0), 0.35, 0.02, 'iron', 14, 4), ring((0, h - 0.12, 0), (0, 1, 0), 0.35, 0.02, 'iron', 14, 4),
            ring((0, -0.05, 0), (0, 1, 0), 0.385, 0.018, 'iron', 14, 4)]


def barrel_table():   # a barrel stood for a table, a candle and a tankard on it
    return barrel(0.3) + candle(0.12, 0.3, -0.05, 0.1) + mug(-0.12, 0.3, 0.08)


def keg():   # a barrel on its side in a cradle, its tap toward +z
    return [shaft((0, -0.12, -0.42), (0, -0.12, 0.0), 0.3, 0.34, 'barrel', 12), shaft((0, -0.12, 0.0), (0, -0.12, 0.38), 0.34, 0.3, 'barrel', 12),
            shaft((0, -0.12, 0.38), (0, -0.12, 0.41), 0.28, 0.28, 'barreltop', 12),
            ring((0, -0.12, -0.3), (0, 0, 1), 0.33, 0.02, 'iron', 14, 4), ring((0, -0.12, 0.27), (0, 0, 1), 0.33, 0.02, 'iron', 14, 4),
            box((-0.26, -0.42, -0.2), (0.04, 0.08, 0.05), 'dark'), box((0.26, -0.42, -0.2), (0.04, 0.08, 0.05), 'dark'),
            box((-0.26, -0.42, 0.2), (0.04, 0.08, 0.05), 'dark'), box((0.26, -0.42, 0.2), (0.04, 0.08, 0.05), 'dark'),
            box((0, -0.47, 0), (0.3, 0.03, 0.3), 'dark', 0.008),
            shaft((0, -0.2, 0.41), (0, -0.2, 0.47), 0.025, 0.02, 'copper', 6), shaft((0, -0.2, 0.47), (0, -0.27, 0.47), 0.018, 0.015, 'copper', 6)]


def crate(s=0.42, y0=-0.5, x=0.0, z=0.0, yaw=0):
    c = (x, y0 + s, z)
    ops = [pbox(c, (s, s, s), 'wood', 'wood', yaw=yaw)]
    for dy in (-1, 1):   # its frame: planks round its edges (plain boxes: a crate is many)
        for dz in (-1, 1): ops.append(pbox((c[0], c[1] + dy * (s - 0.03), c[2] + dz * (s - 0.03)), (s + 0.01, 0.035, 0.035), 'dark', 'dark', yaw=yaw))
        for dx in (-1, 1): ops.append(pbox((c[0] + dx * (s - 0.03), c[1] + dy * (s - 0.03), c[2]), (0.035, 0.035, s + 0.01), 'dark', 'dark', yaw=yaw))
    ops.append(pbox((c[0], c[1], c[2] + s + 0.004), (s * 0.95, 0.035, 0.006), 'dark', 'dark', 'dark', yaw=yaw))
    return ops


def crates():   # two crates and one on them
    return crate(0.24, -0.5, -0.2, 0.1) + crate(0.22, -0.5, 0.22, -0.15, 12) + crate(0.2, -0.02, -0.1, 0.05, -8)


def sacks():
    return [ball((-0.18, -0.3, 0.05), (0.22, 0.2, 0.18), 'sack', 4, 8), shaft((-0.18, -0.12, 0.05), (-0.18, -0.02, 0.05), 0.07, 0.04, 'sack', 6),
            ball((0.2, -0.32, -0.12), (0.2, 0.18, 0.17), 'sack', 4, 8), shaft((0.2, -0.16, -0.12), (0.2, -0.07, -0.12), 0.06, 0.035, 'sack', 6),
            ball((0.05, -0.05, 0.0), (0.18, 0.15, 0.16), 'sack', 4, 8, ), ball((0.22, -0.4, 0.25), (0.15, 0.1, 0.12), 'sack', 3, 7)]


def firewood():   # logs stacked along x
    ops = []
    for row, (y, n, off) in enumerate(((-0.4, 4, 0.0), (-0.21, 3, 0.11), (-0.02, 2, 0.0))):
        for i in range(n):
            z = -0.33 + off + i * 0.22
            ops.append(shaft((-0.46, y, z), (0.46, y, z), 0.1, 0.1, 'bark', 7))
    return ops


def shelf():   # wall shelves: bottles, jars, a book or two
    ops = [box((-0.44, 0, -0.33), (0.03, 0.44, 0.14), 'dark', 0.008), box((0.44, 0, -0.33), (0.03, 0.44, 0.14), 'dark', 0.008)]
    for y in (-0.32, 0.04, 0.38): ops.append(pbox((0, y, -0.33), (0.45, 0.022, 0.15), 'dark', 'wood'))
    ops += bottle(-0.3, -0.3, -0.32, 'wine') + bottle(-0.17, -0.3, -0.34, 'gglass', 0.12) + bottle(0.25, -0.3, -0.3, 'rglass')
    ops += [shaft((0.05, -0.3, -0.33), (0.05, -0.18, -0.33), 0.06, 0.06, 'clay', 8), shaft((0.05, -0.18, -0.33), (0.05, -0.16, -0.33), 0.045, 0.045, 'wood', 8)]
    ops += [pbox((-0.25, 0.14, -0.33), (0.04, 0.1, 0.1), 'book'), pbox((-0.16, 0.13, -0.33), (0.035, 0.09, 0.1), 'red'), pbox((-0.08, 0.15, -0.33), (0.04, 0.11, 0.1), 'blue')]
    ops += bottle(0.2, 0.06, -0.33, 'bglass', 0.11) + [ball((0.3, 0.11, -0.32), (0.06, 0.05, 0.06), 'pot', 3, 6)]
    ops += [shaft((-0.2, 0.4, -0.33), (-0.2, 0.52, -0.33), 0.07, 0.06, 'pot', 8), shaft((0.15, 0.4, -0.33), (0.15, 0.48, -0.33), 0.08, 0.08, 'barrel', 8)]
    return ops


def bookcase():   # a tall case of books, its front the pack's bookshelf
    return [pbox((0, 0.0, -0.08), (0.48, 0.5, 0.36), 'dark', 'dark', 'books'), pbox((0, 0.5, -0.08), (0.5, 0.03, 0.38), 'dark', 'wood'),
            pbox((0, -0.48, -0.08), (0.5, 0.03, 0.38), 'dark', 'wood'), pbox((0.3, 0.56, -0.15), (0.05, 0.06, 0.12), 'book', yaw=10)]


def trunk():
    return [pbox((0, -0.27, 0), (0.44, 0.23, 0.3), 'wood', 'dark', 'wood'), pbox((0, 0.0, 0), (0.45, 0.06, 0.31), 'dark', 'dark'),
            box((-0.3, -0.25, 0.305), (0.035, 0.22, 0.006), 'iron', 0.002), box((0.3, -0.25, 0.305), (0.035, 0.22, 0.006), 'iron', 0.002),
            box((0, -0.08, 0.31), (0.05, 0.05, 0.012), 'gold', 0.004)]


# ------------------------------------------------------------------ light
def chandelier():   # a wooden ring of candles hung on chains (its cell's top is the beam it hangs from)
    ops = [shaft((0, 0.5, 0), (0, 0.18, 0), 0.015, 0.015, 'chain', 4), ring((0, 0.05, 0), (0, 1, 0), 0.3, 0.035, 'dark', 16, 5),
           shaft((0, 0.18, 0), (0, 0.02, 0), 0.04, 0.03, 'iron', 6)]
    for k in range(3):
        a = k * 2 * math.pi / 3
        ops.append(shaft((0, 0.18, 0), (0.3 * math.cos(a), 0.06, 0.3 * math.sin(a)), 0.008, 0.008, 'chain', 3))
    for k in range(6):
        a = k * math.pi / 3 + 0.3
        ops += candle(0.3 * math.cos(a), 0.085, 0.3 * math.sin(a), 0.1, 0.025)
    return ops


def wall_lantern():
    ops = [box((0, 0.08, -0.46), (0.06, 0.1, 0.03), 'iron', 0.01), shaft((0, 0.14, -0.44), (0, 0.14, -0.22), 0.015, 0.015, 'iron', 4),
           shaft((0, 0.14, -0.22), (0, 0.06, -0.22), 0.01, 0.01, 'chain', 3),
           box((0, -0.06, -0.22), (0.07, 0.095, 0.07), 'lampglass', 0.004), ball((0, -0.06, -0.22), (0.035, 0.055, 0.035), 'flame', 3, 6),
           box((0, 0.05, -0.22), (0.095, 0.015, 0.095), 'iron', 0.01), box((0, -0.17, -0.22), (0.09, 0.015, 0.09), 'iron', 0.01),
           shaft((0, 0.065, -0.22), (0, 0.11, -0.22), 0.07, 0.02, 'iron', 6)]
    for sx in (-1, 1):
        for sz in (-1, 1): ops.append(box((sx * 0.075, -0.06, -0.22 + sz * 0.075), (0.012, 0.11, 0.012), 'iron', 0.003))
    return ops


def candles():   # a cluster of candles on an iron dish
    return [shaft((0, -0.5, 0), (0, -0.46, 0), 0.18, 0.2, 'iron', 10)] + candle(-0.07, -0.46, 0.02, 0.2, 0.04) + candle(0.08, -0.46, -0.05, 0.14, 0.035) + candle(0.03, -0.46, 0.1, 0.09, 0.03)


def lamp_post():   # a street lamp: a post a block and a half high, its lantern hung from an arm
    return [pbox((0, -0.44, 0), (0.12, 0.06, 0.12), 'stone', 'stone'), shaft((0, -0.4, 0), (0, 1.35, 0), 0.06, 0.05, 'dark', 6),
            box((0, 1.3, 0.12), (0.03, 0.03, 0.17), 'dark', 0.008), shaft((0, 1.28, 0.25), (0, 1.2, 0.25), 0.008, 0.008, 'chain', 3),
            box((0, 1.08, 0.25), (0.075, 0.095, 0.075), 'lampglass', 0.004), ball((0, 1.08, 0.25), (0.04, 0.06, 0.04), 'flame', 3, 6),
            box((0, 1.19, 0.25), (0.1, 0.015, 0.1), 'iron', 0.01), box((0, 0.97, 0.25), (0.09, 0.015, 0.09), 'iron', 0.01)]


def hearth():   # a stone fireplace against the wall: its fire, its mantel, its hood up to the cell's top
    ops = [pbox((0, -0.46, -0.05), (0.5, 0.04, 0.45), 'cobble', 'cobble'), pbox((-0.4, -0.15, -0.1), (0.1, 0.3, 0.38), 'stone', 'stone'),
           pbox((0.4, -0.15, -0.1), (0.1, 0.3, 0.38), 'stone', 'stone'), pbox((0, -0.15, -0.44), (0.32, 0.3, 0.06), 'cobble', 'cobble'),
           pbox((0, 0.2, -0.08), (0.5, 0.05, 0.42), 'dark', 'dark'), pbox((0, 0.38, -0.2), (0.4, 0.13, 0.3), 'stone', 'stone'),
           shaft((-0.18, -0.38, -0.05), (0.18, -0.38, -0.12), 0.05, 0.05, 'bark', 6), shaft((-0.15, -0.38, -0.18), (0.16, -0.38, 0.02), 0.045, 0.045, 'bark', 6),
           ball((0, -0.3, -0.08), (0.17, 0.1, 0.12), 'ember', 3, 7), ball((-0.05, -0.18, -0.1), (0.07, 0.12, 0.05), 'flame', 3, 6),
           ball((0.07, -0.2, -0.06), (0.05, 0.09, 0.04), 'flame', 3, 5)]
    ops += mug(0.25, 0.25, 0.05) + candle(-0.3, 0.25, 0.0, 0.1)
    return ops


# ------------------------------------------------------------------ cloth and green
def rug(col):
    return [pbox((0, -0.497, 0), (0.48, 0.003, 0.46), 'yellow', 'yellow'), pbox((0, -0.493, 0), (0.44, 0.003, 0.42), col, col)]


def banner(col):   # a banner hung from a pole on the wall
    return [shaft((-0.42, 0.42, -0.42), (0.42, 0.42, -0.42), 0.02, 0.02, 'dark', 5), ball((-0.44, 0.42, -0.42), (0.03, 0.03, 0.03), 'gold', 2, 4),
            ball((0.44, 0.42, -0.42), (0.03, 0.03, 0.03), 'gold', 2, 4),
            pbox((0, 0.0, -0.44), (0.3, 0.42, 0.006), col, col, col), box((0, -0.43, -0.44), (0.3, 0.02, 0.008), 'gold', 0.002),
            box((0, 0.1, -0.432), (0.06, 0.26, 0.004), 'gold', 0.001), box((0, 0.05, -0.43), (0.18, 0.04, 0.004), 'gold', 0.001),
            quad((-0.3, -0.42, -0.437), (0.0, -0.55, -0.437), (0.0, -0.42, -0.437), (-0.3, -0.42, -0.437), col),
            quad((0.0, -0.42, -0.437), (0.0, -0.55, -0.437), (0.3, -0.42, -0.437), (0.3, -0.42, -0.437), col)]


def plant():
    return [shaft((0, -0.5, 0), (0, -0.25, 0), 0.15, 0.19, 'pot', 8), shaft((0, -0.25, 0), (0, -0.22, 0), 0.2, 0.2, 'clay', 8),
            shaft((0, -0.235, 0), (0, -0.225, 0), 0.17, 0.17, 'soil', 8),
            ball((0, -0.02, 0), (0.22, 0.2, 0.22), 'leaf', 4, 8), ball((-0.12, 0.12, 0.06), (0.14, 0.14, 0.12), 'leaf', 3, 7),
            ball((0.13, 0.08, -0.06), (0.13, 0.12, 0.13), 'leaf', 3, 7), ball((0.02, 0.24, 0.0), (0.1, 0.1, 0.1), 'leaf', 3, 6)]


def ivy():   # ivy hanging over the wall
    return [quad((-0.48, -0.3, -0.47), (0.48, -0.1, -0.47), (0.48, 0.5, -0.47), (-0.48, 0.5, -0.47), 'vine'),
            quad((-0.3, -0.5, -0.46), (0.1, -0.5, -0.46), (0.1, 0.1, -0.46), (-0.3, 0.1, -0.46), 'vine')]


def cobweb():   # a web across the corner of the wall and the ceiling
    return [quad((-0.48, 0.0, -0.47), (0.48, 0.0, -0.47), (0.48, 0.5, -0.47), (-0.48, 0.5, -0.47), 'web'),
            quad((-0.48, 0.49, -0.47), (0.48, 0.49, -0.47), (0.48, 0.49, 0.2), (-0.48, 0.49, 0.2), 'web')]


def herbs():   # bundles of herbs hung from a pole on the wall
    ops = [shaft((-0.44, 0.35, -0.38), (0.44, 0.35, -0.38), 0.018, 0.018, 'dark', 5)]
    for i, x in enumerate((-0.3, -0.1, 0.1, 0.3)):
        ops += [shaft((x, 0.35, -0.38), (x, 0.22, -0.38), 0.008, 0.008, 'straw', 3),
                ball((x, 0.1, -0.38), (0.07, 0.13, 0.06), 'leaf' if i % 2 == 0 else 'fern', 3, 6)]
    return ops


# ------------------------------------------------------------------ the smith
def anvil():
    return [shaft((0, -0.5, 0), (0, -0.18, 0), 0.22, 0.2, 'bark', 9), shaft((0, -0.19, 0), (0, -0.17, 0), 0.2, 0.2, 'strip', 9),
            box((0, -0.12, 0), (0.12, 0.05, 0.1), 'iron', 0.01), box((0, -0.05, 0), (0.08, 0.04, 0.07), 'iron', 0.01),
            box((0.02, 0.04, 0), (0.24, 0.06, 0.11), 'iron', 0.015), box((0.32, 0.06, 0), (0.08, 0.04, 0.06), 'iron', 0.02, roll=-15),
            box((0.0, 0.11, 0.0), (0.14, 0.008, 0.06), 'ember', 0.004),
            shaft((-0.12, 0.11, 0.18), (0.08, 0.11, 0.18), 0.015, 0.015, 'dark', 5), box((-0.15, 0.11, 0.18), (0.04, 0.035, 0.035), 'iron', 0.008)]


def forge():   # a stone forge: its bed of coals glowing, a hood over it, bellows at its side
    return [pbox((0, -0.2, -0.05), (0.46, 0.3, 0.42), 'cobble', 'cobble'), pbox((0, 0.11, -0.05), (0.42, 0.02, 0.36), 'coal', 'coal'),
            ball((0, 0.13, -0.05), (0.3, 0.05, 0.25), 'ember', 3, 8), ball((0.05, 0.18, -0.02), (0.08, 0.08, 0.06), 'flame', 3, 6),
            pbox((0, 0.42, -0.25), (0.36, 0.08, 0.2), 'stone', 'stone'), pbox((0, 0.48, -0.36), (0.14, 0.06, 0.12), 'stone', 'stone'),
            box((-0.48, -0.12, 0.2), (0.05, 0.08, 0.14), 'wood', 0.02, roll=10), box((-0.48, -0.12, 0.2), (0.055, 0.04, 0.12), 'sack', 0.02)]


def workbench():
    return legs4(0.42, 0.36, -0.5, 0.0, 0.05) + [pbox((0, 0.04, 0), (0.5, 0.05, 0.44), 'dark', 'wood'), pbox((0, -0.3, 0), (0.44, 0.02, 0.38), 'dark', 'dark'),
            box((0.36, 0.13, 0.25), (0.07, 0.05, 0.08), 'iron', 0.01), shaft((0.36, 0.13, 0.36), (0.36, 0.13, 0.42), 0.012, 0.012, 'iron', 4),
            shaft((-0.2, 0.1, 0.1), (0.05, 0.1, 0.2), 0.015, 0.015, 'dark', 5), box((0.07, 0.1, 0.21), (0.035, 0.03, 0.06), 'iron', 0.008),
            shaft((-0.3, 0.09, -0.2), (-0.3, 0.2, -0.2), 0.06, 0.05, 'barrel', 8), box((0.1, 0.095, -0.2), (0.16, 0.006, 0.1), 'paper', 0.002, yaw=10),
            crate(0.12, -0.3, 0.25, -0.2)[0]]


def tool_rack():   # a board on the wall, tools hung on its pegs
    ops = [pbox((0, 0.05, -0.45), (0.46, 0.3, 0.025), 'dark', 'dark', 'wood')]
    for x, hl, head in ((-0.32, 0.32, 'iron'), (-0.12, 0.36, 'iron'), (0.1, 0.3, 'dark'), (0.3, 0.34, 'iron')):
        ops += [box((x, 0.28, -0.42), (0.02, 0.02, 0.03), 'dark', 0.005), shaft((x, 0.28, -0.4), (x, 0.28 - hl, -0.4), 0.018, 0.018, 'strip', 5)]
        ops.append(box((x, 0.28 - hl - 0.02, -0.4), (0.07, 0.035, 0.02), head, 0.008))
    return ops


# ------------------------------------------------------------------ the alchemist and the mage
def cauldron():
    ops = [shaft((0, -0.38, 0), (0, -0.2, 0), 0.26, 0.38, 'cauldron', 10), shaft((0, -0.2, 0), (0, 0.12, 0), 0.38, 0.34, 'cauldron', 10),
           shaft((0, 0.12, 0), (0, 0.15, 0), 0.36, 0.36, 'iron', 10), shaft((0, 0.06, 0), (0, 0.08, 0), 0.32, 0.32, 'brew', 10),
           ball((0.1, 0.1, -0.05), (0.06, 0.03, 0.06), 'brew', 2, 5), ball((-0.12, 0.09, 0.08), (0.045, 0.025, 0.045), 'brew', 2, 5)]
    for k in range(3):
        a = k * 2 * math.pi / 3
        ops.append(shaft((0.28 * math.cos(a), -0.3, 0.28 * math.sin(a)), (0.32 * math.cos(a), -0.5, 0.32 * math.sin(a)), 0.035, 0.03, 'iron', 5))
    ops += [shaft((0.22, 0.05, 0.0), (0.35, 0.4, 0.05), 0.016, 0.016, 'wood', 4), box((-0.2, -0.5, 0.25), (0.14, 0.012, 0.1), 'ember', 0.004)]
    return ops


def alch_table():   # a table of glassware: flasks bubbling, a distiller, a mortar
    ops = table()
    ops += [ball((-0.25, 0.22, -0.15), (0.11, 0.11, 0.11), 'gglass', 4, 8), shaft((-0.25, 0.32, -0.15), (-0.25, 0.42, -0.15), 0.025, 0.02, 'gglass', 6),
            shaft((-0.25, 0.42, -0.15), (0.05, 0.35, -0.2), 0.012, 0.012, 'glass', 4), ball((0.08, 0.2, -0.2), (0.07, 0.08, 0.07), 'bglass', 3, 7),
            ball((-0.25, 0.2, -0.15), (0.07, 0.05, 0.07), 'brew', 3, 6), ball((0.08, 0.17, -0.2), (0.045, 0.035, 0.045), 'arcane', 3, 6),
            shaft((-0.25, 0.115, -0.15), (-0.25, 0.13, -0.15), 0.05, 0.05, 'iron', 6), ball((-0.25, 0.13, -0.15), (0.03, 0.02, 0.03), 'ember', 2, 5),
            shaft((0.28, 0.115, 0.15), (0.28, 0.2, 0.15), 0.07, 0.06, 'stone', 8), shaft((0.25, 0.18, 0.12), (0.35, 0.3, 0.2), 0.015, 0.02, 'calcite', 4)]
    ops += bottle(0.0, 0.115, 0.22, 'rglass', 0.12) + bottle(0.12, 0.115, 0.25, 'gglass', 0.1)
    return ops


def potion_shelf():   # shelves of bottles that glow their colours
    ops = [box((-0.44, 0, -0.35), (0.03, 0.44, 0.12), 'dark', 0.008), box((0.44, 0, -0.35), (0.03, 0.44, 0.12), 'dark', 0.008)]
    for y in (-0.3, 0.06, 0.4): ops.append(box((0, y, -0.35), (0.45, 0.02, 0.13), 'wood', 0.006))
    G = ['brew', 'arcane', 'rose', 'amber', 'violet']
    for row, y in enumerate((-0.28, 0.08)):
        for i, x in enumerate((-0.32, -0.16, 0.0, 0.16, 0.32)):
            g = G[(i + row * 2) % len(G)]
            h = 0.11 + 0.03 * ((i + row) % 3)
            ops += [shaft((x, y, -0.35), (x, y + h * 0.6, -0.35), 0.04, 0.04, 'glass', 6), ball((x, y + h * 0.3, -0.35), (0.032, h * 0.28, 0.032), g, 3, 5),
                    shaft((x, y + h * 0.6, -0.35), (x, y + h, -0.35), 0.035, 0.012, 'glass', 6), shaft((x, y + h, -0.35), (x, y + h + 0.02, -0.35), 0.013, 0.013, 'wood', 4)]
    return ops


def crystal_ball():
    return [shaft((0, -0.5, 0), (0, -0.44, 0), 0.24, 0.22, 'dstone', 8), shaft((0, -0.44, 0), (0, 0.0, 0), 0.08, 0.1, 'dstone', 8),
            shaft((0, 0.0, 0), (0, 0.06, 0), 0.16, 0.12, 'gold', 8), ball((0, 0.2, 0), (0.16, 0.16, 0.16), 'arcane', 5, 10),
            ring((0, 0.2, 0), (0.3, 1, 0.2), 0.24, 0.012, 'gold', 16, 4), ring((0, 0.06, 0), (0, 1, 0), 0.14, 0.015, 'gold', 12, 4)]


def rune_circle():   # a circle of runes laid in the floor, lit
    ops = [ring((0, -0.49, 0), (0, 1, 0), 0.44, 0.012, 'arcane', 24, 3), ring((0, -0.49, 0), (0, 1, 0), 0.3, 0.01, 'violet', 20, 3)]
    for k in range(6):
        a = k * math.pi / 3
        ops.append(box((0.37 * math.cos(a), -0.492, 0.37 * math.sin(a)), (0.03, 0.004, 0.05), 'arcane', 0.001, yaw=-math.degrees(a)))
    ops.append(box((0, -0.493, 0), (0.18, 0.004, 0.012), 'violet', 0.001, yaw=30))
    ops.append(box((0, -0.493, 0), (0.18, 0.004, 0.012), 'violet', 0.001, yaw=-30))
    return ops


def lectern():
    return [box((0, -0.46, 0), (0.25, 0.04, 0.2), 'dark', 0.01), box((0, -0.15, -0.02), (0.07, 0.3, 0.07), 'wood', 0.012),
            box((0, 0.2, 0.0), (0.26, 0.04, 0.2), 'dark', 0.012, tilt=22), box((0, 0.25, 0.02), (0.22, 0.012, 0.16), 'paper', 0.003, tilt=22),
            box((0, 0.258, 0.02), (0.005, 0.005, 0.16), 'book', 0.001, tilt=22)]


# ------------------------------------------------------------------ the shrine and the crypt
def altar():
    return [pbox((0, -0.2, -0.05), (0.48, 0.3, 0.34), 'stone', 'stone'), pbox((0, 0.12, -0.05), (0.5, 0.03, 0.36), 'smooth', 'smooth'),
            pbox((0, 0.155, -0.05), (0.14, 0.006, 0.37), 'red', 'red'), pbox((0, -0.05, 0.31), (0.14, 0.2, 0.006), 'red', 'red', 'red'),
            box((0, 0.2, -0.18), (0.08, 0.05, 0.06), 'gold', 0.01), ball((0, 0.3, -0.18), (0.05, 0.06, 0.05), 'amber', 3, 6)] + candle(-0.35, 0.15, -0.1, 0.16) + candle(0.35, 0.15, -0.1, 0.12) + candle(0.25, 0.15, 0.1, 0.07)


def statue():   # a hooded figure on a plinth, its hands together
    return [pbox((0, -0.4, 0), (0.3, 0.1, 0.3), 'stone', 'smooth'), shaft((0, -0.3, 0), (0, 0.15, 0), 0.22, 0.15, 'smooth', 8),
            ball((0, 0.28, 0.01), (0.12, 0.14, 0.12), 'smooth', 4, 8), ball((0, 0.33, -0.02), (0.14, 0.13, 0.14), 'calcite', 4, 8),
            ball((0, 0.05, 0.12), (0.09, 0.06, 0.06), 'smooth', 3, 6), shaft((0, -0.3, 0), (0, 0.1, 0), 0.24, 0.17, 'calcite', 8)]


def coffin():   # a stone sarcophagus, its lid carved
    return [pbox((0, -0.3, 0), (0.36, 0.2, 0.48), 'dstone', 'dstone'), pbox((0, -0.06, 0), (0.39, 0.04, 0.5), 'stone', 'stone'),
            pbox((0, 0.0, 0), (0.28, 0.03, 0.4), 'stone', 'smooth'), ball((0, 0.04, -0.3), (0.12, 0.05, 0.08), 'stone', 3, 6),
            box((0, 0.02, 0.1), (0.06, 0.02, 0.2), 'smooth', 0.01)]


def urn():
    return [shaft((0, -0.5, 0), (0, -0.4, 0), 0.12, 0.2, 'clay', 9), shaft((0, -0.4, 0), (0, -0.1, 0), 0.2, 0.18, 'clay', 9),
            shaft((0, -0.1, 0), (0, 0.0, 0), 0.18, 0.1, 'clay', 9), shaft((0, 0.0, 0), (0, 0.06, 0), 0.11, 0.13, 'pot', 9),
            ring((0, -0.25, 0), (0, 1, 0), 0.2, 0.012, 'gold', 12, 3)]


def bones():
    return [ball((0.05, -0.4, 0.0), (0.1, 0.09, 0.11), 'bone', 4, 7), box((0.05, -0.42, 0.09), (0.06, 0.03, 0.02), 'black', 0.005),
            shaft((-0.3, -0.47, -0.1), (0.1, -0.47, -0.25), 0.025, 0.025, 'bone', 5), shaft((-0.2, -0.47, 0.25), (0.25, -0.47, 0.2), 0.022, 0.022, 'bone', 5),
            shaft((-0.25, -0.47, 0.0), (-0.1, -0.47, 0.18), 0.02, 0.02, 'bone', 5), ball((-0.3, -0.47, -0.1), (0.035, 0.03, 0.035), 'bone', 2, 5)]


# ------------------------------------------------------------------ the street
def stall(col):   # a market stall: its counter at +z, posts, a sloped cloth awning over it, goods on it
    ops = [pbox((0, -0.18, 0.12), (0.48, 0.32, 0.26), 'wood', 'dark', 'wood'), pbox((0, 0.16, 0.14), (0.5, 0.03, 0.32), 'dark', 'wood')]
    for x in (-0.46, 0.46):
        ops += [shaft((x, -0.5, 0.42), (x, 1.15, 0.42), 0.03, 0.03, 'dark', 5), shaft((x, -0.5, -0.4), (x, 1.4, -0.4), 0.03, 0.03, 'dark', 5)]
    ops += [quad((-0.55, 1.14, 0.5), (0.55, 1.14, 0.5), (0.55, 1.44, -0.48), (-0.55, 1.44, -0.48), col), quad((-0.55, 1.44, -0.48), (0.55, 1.44, -0.48), (0.55, 1.14, 0.5), (-0.55, 1.14, 0.5), col),
            pbox((0, 1.05, 0.49), (0.54, 0.08, 0.006), col, col, col)]
    for i, x in enumerate((-0.33, -0.11, 0.11, 0.33)):
        ops.append(box((x, 1.12, 0.495), (0.1, 0.06, 0.004), 'wool' if i % 2 else col, 0.001))
    ops += [ball((-0.25, 0.25, 0.15), (0.09, 0.07, 0.09), 'red', 3, 6), ball((-0.12, 0.24, 0.2), (0.08, 0.06, 0.08), 'yellow', 3, 6),
            shaft((0.15, 0.19, 0.12), (0.15, 0.3, 0.12), 0.08, 0.07, 'barrel', 8), box((0.33, 0.24, 0.15), (0.09, 0.05, 0.12), 'sack', 0.03)]
    return ops


def well():   # the plaza's well: a ring of stone, a little roof on posts, its bucket on a rope
    ops = [shaft((0, -0.5, 0), (0, -0.05, 0), 0.47, 0.47, 'cobble', 12), shaft((0, -0.06, 0), (0, -0.0, 0), 0.49, 0.49, 'stone', 12),
           shaft((0, -0.06, 0), (0, -0.04, 0), 0.36, 0.36, 'bglass', 12)]
    for x in (-0.42, 0.42): ops.append(shaft((x, -0.05, 0), (x, 1.0, 0), 0.04, 0.04, 'dark', 5))
    ops += [shaft((-0.45, 0.7, 0), (0.45, 0.7, 0), 0.035, 0.035, 'bark', 6), shaft((0.05, 0.7, 0), (0.05, 0.3, 0), 0.006, 0.006, 'straw', 3),
            shaft((0.05, 0.18, 0), (0.05, 0.3, 0), 0.07, 0.08, 'barrel', 8),
            quad((-0.58, 0.97, -0.52), (0.58, 0.97, -0.52), (0.58, 1.28, 0.0), (-0.58, 1.28, 0.0), 'dark'), quad((-0.58, 1.28, 0.0), (0.58, 1.28, 0.0), (0.58, 0.97, -0.52), (-0.58, 0.97, -0.52), 'dark'),
            quad((0.58, 0.97, 0.52), (-0.58, 0.97, 0.52), (-0.58, 1.28, 0.0), (0.58, 1.28, 0.0), 'dark'), quad((0.58, 1.28, 0.0), (-0.58, 1.28, 0.0), (-0.58, 0.97, 0.52), (0.58, 0.97, 0.52), 'dark'),
            box((0, 1.27, 0), (0.56, 0.03, 0.04), 'wood', 0.01)]
    return ops


def sign(pic):   # a trade's sign hung from a bracket off the wall, the trade's picture on both faces
    return [box((0, 0.38, -0.2), (0.025, 0.025, 0.28), 'iron', 0.006), box((0, 0.3, -0.45), (0.04, 0.12, 0.03), 'iron', 0.008),
            shaft((0, 0.38, 0.0), (0, 0.32, 0.0), 0.006, 0.006, 'chain', 3), shaft((0, 0.38, -0.3), (0, 0.32, -0.3), 0.006, 0.006, 'chain', 3),
            pbox((0, 0.12, -0.15), (0.02, 0.2, 0.2), 'dark', 'dark'),
            quad((0.025, -0.05, 0.02), (0.025, -0.05, -0.32), (0.025, 0.29, -0.32), (0.025, 0.29, 0.02), pic),
            quad((-0.025, -0.05, -0.32), (-0.025, -0.05, 0.02), (-0.025, 0.29, 0.02), (-0.025, 0.29, -0.32), pic)]


def notice_board():
    ops = [shaft((-0.42, -0.5, 0), (-0.42, 0.95, 0), 0.04, 0.04, 'dark', 5), shaft((0.42, -0.5, 0), (0.42, 0.95, 0), 0.04, 0.04, 'dark', 5),
           pbox((0, 0.5, 0), (0.46, 0.36, 0.03), 'dark', 'dark', 'wood'), pbox((0, 0.95, 0.02), (0.52, 0.04, 0.12), 'dark', 'dark')]
    for x, y, yw in ((-0.24, 0.62, 6), (0.08, 0.66, -4), (0.28, 0.42, 9), (-0.12, 0.36, -7), (0.2, 0.75, 3)):
        ops.append(quad((x - 0.11, y - 0.13, 0.036), (x + 0.11, y - 0.13, 0.036), (x + 0.11, y + 0.13, 0.036), (x - 0.11, y + 0.13, 0.036), 'paper'))
        ops.append(box((x, y + 0.11, 0.04), (0.012, 0.012, 0.004), 'red', 0.002))
    return ops


# ------------------------------------------------------------------ the small things that fill a room
def pots():   # clay pots and jars on the floor, one with a plant in it
    return [shaft((-0.18, -0.5, -0.12), (-0.18, -0.2, -0.12), 0.13, 0.15, 'pot', 9), shaft((-0.18, -0.2, -0.12), (-0.18, -0.13, -0.12), 0.1, 0.11, 'clay', 9),
            shaft((0.2, -0.5, 0.05), (0.2, -0.32, 0.05), 0.12, 0.13, 'clay', 9), shaft((0.2, -0.32, 0.05), (0.2, -0.28, 0.05), 0.08, 0.09, 'pot', 9),
            shaft((-0.05, -0.5, 0.25), (-0.05, -0.38, 0.25), 0.08, 0.1, 'pot', 8), ball((-0.18, -0.06, -0.12), (0.12, 0.1, 0.12), 'leaf', 3, 7),
            ring((0.2, -0.4, 0.05), (0, 1, 0), 0.13, 0.01, 'black', 12, 3)]


def books():   # a pile of books on the floor, a candle on it
    ops = []
    for i, (c, yaw) in enumerate((('red', 4), ('blue', -8), ('green', 12), ('book', -3), ('purple', 20))):
        y = -0.5 + 0.04 + i * 0.075
        ops.append(pbox((0.02 * (i % 2), y, 0), (0.17, 0.036, 0.13), c, 'paper', yaw=yaw))
    ops += [pbox((0.3, -0.46, 0.2), (0.15, 0.04, 0.11), 'book', 'paper', yaw=30)] + candle(0.0, -0.5 + 0.04 + 5 * 0.075, 0.0, 0.08)
    return ops


def basket():   # a wicker basket full of the fields' things
    return [shaft((0, -0.5, 0), (0, -0.22, 0), 0.24, 0.3, 'straw', 10), ring((0, -0.22, 0), (0, 1, 0), 0.3, 0.025, 'strip', 14, 4),
            ball((-0.1, -0.18, -0.05), (0.1, 0.08, 0.1), 'red', 3, 6), ball((0.1, -0.17, 0.05), (0.09, 0.08, 0.09), 'yellow', 3, 6),
            ball((0.0, -0.15, 0.12), (0.08, 0.07, 0.08), 'green', 3, 6), ball((0.08, -0.16, -0.12), (0.08, 0.07, 0.08), 'orange', 3, 6),
            ring((0, -0.1, 0), (1, 0, 0), 0.26, 0.015, 'strip', 12, 3)]


def bottles():   # bottles stood on the floor, a crate of them
    ops = crate(0.2, -0.5, 0.18, 0.1)
    ops += bottle(-0.22, -0.5, -0.15, 'wine', 0.24) + bottle(-0.05, -0.5, -0.22, 'gglass', 0.2) + bottle(-0.28, -0.5, 0.12, 'rglass', 0.18)
    ops += bottle(0.12, -0.1, 0.05, 'wine', 0.16) + bottle(0.25, -0.1, 0.16, 'wine', 0.16)
    return ops


def floor_lantern():   # a lantern stood on the floor
    ops = [shaft((0, -0.5, 0), (0, -0.46, 0), 0.12, 0.12, 'iron', 8), box((0, -0.3, 0), (0.08, 0.14, 0.08), 'lampglass', 0.004),
           ball((0, -0.3, 0), (0.04, 0.07, 0.04), 'flame', 3, 6), box((0, -0.15, 0), (0.1, 0.015, 0.1), 'iron', 0.01),
           shaft((0, -0.14, 0), (0, -0.06, 0), 0.07, 0.02, 'iron', 6), ring((0, 0.0, 0), (1, 0, 0), 0.06, 0.008, 'iron', 10, 3)]
    for sx in (-1, 1):
        for sz in (-1, 1): ops.append(box((sx * 0.085, -0.3, sz * 0.085), (0.012, 0.16, 0.012), 'iron', 0.003))
    return ops


def weapon_rack():   # a stand of arms: swords up in it, a shield leant on it
    ops = [pbox((0, -0.46, -0.1), (0.42, 0.04, 0.14), 'dark', 'wood'), box((-0.38, -0.05, -0.18), (0.03, 0.42, 0.03), 'dark'), box((0.38, -0.05, -0.18), (0.03, 0.42, 0.03), 'dark'),
           pbox((0, 0.18, -0.18), (0.4, 0.03, 0.05), 'dark', 'wood')]
    for x in (-0.22, -0.05, 0.12):
        ops += [box((x, -0.02, -0.12), (0.025, 0.36, 0.006), 'ironlt', 0.002), box((x, 0.36, -0.12), (0.07, 0.015, 0.02), 'iron', 0.004), box((x, 0.44, -0.12), (0.015, 0.06, 0.015), 'strip', 0.004)]
    ops += [shaft((0.3, -0.2, 0.08), (0.27, -0.2, 0.14), 0.2, 0.2, 'red', 10), ball((0.27, -0.2, 0.15), (0.06, 0.06, 0.03), 'ironlt', 3, 6)]
    return ops


def hay():   # a bale of straw
    return [pbox((0, -0.24, 0), (0.46, 0.26, 0.36), 'straw', 'straw'), box((-0.2, -0.24, 0), (0.012, 0.265, 0.365), 'strip', 0.002), box((0.2, -0.24, 0), (0.012, 0.265, 0.365), 'strip', 0.002)]


SIGNS = {'tavern': 'barreltop', 'smith': 'iron', 'alchemy': 'brew', 'mage': 'books', 'store': 'barrel', 'hall': 'gold', 'shrine': 'candle'}

# ------------------------------------------------------------------ the kit: name -> (builder, budget, flags)
#   flags: wall (hangs on the wall), solid False (walk through it: rugs, webs, circles), light n, furniture role
def kit():
    K = {
        'sv_table': (table, 900, {'table': True}), 'sv_table_feast': (table_feast, 1300, {'table': True}), 'sv_table_work': (table_work, 1200, {'table': True}),
        'sv_chair': (chair, 800, {'furniture': 'chair', 'seat': 7}), 'sv_stool': (stool, 700, {'furniture': 'stool', 'seat': 8}),
        'sv_bench': (bench, 600, {'furniture': 'bench', 'seat': 7}),
        'sv_counter': (counter, 700, {'table': True}), 'sv_barrel': (lambda: barrel(), 900, {}), 'sv_barrel_table': (barrel_table, 1100, {'table': True}),
        'sv_keg': (keg, 1100, {}), 'sv_crate': (lambda: crate(), 700, {}), 'sv_crates': (crates, 1400, {}), 'sv_sacks': (sacks, 900, {}),
        'sv_firewood': (firewood, 900, {}), 'sv_shelf': (shelf, 1400, {'wall': True}), 'sv_bookcase': (bookcase, 600, {}), 'sv_trunk': (trunk, 600, {}),
        'sv_chandelier': (chandelier, 1400, {'wall': True, 'light': 14, 'solid': False, 'ceiling': True}), 'sv_wall_lantern': (wall_lantern, 850, {'wall': True, 'light': 13}),
        'sv_candles': (candles, 700, {'light': 10, 'solid': False}), 'sv_lamp_post': (lamp_post, 800, {'light': 14}),
        'sv_hearth': (hearth, 1400, {'light': 15}), 'sv_plant': (plant, 900, {}), 'sv_ivy': (ivy, 200, {'wall': True, 'solid': False}),
        'sv_cobweb': (cobweb, 200, {'wall': True, 'solid': False}), 'sv_herbs': (herbs, 900, {'wall': True}),
        'sv_anvil': (anvil, 900, {}), 'sv_forge': (forge, 1000, {'light': 13}), 'sv_workbench': (workbench, 1100, {'table': True}), 'sv_tool_rack': (tool_rack, 800, {'wall': True}),
        'sv_cauldron': (cauldron, 1200, {'light': 8}), 'sv_alch_table': (alch_table, 1400, {'table': True, 'light': 6}), 'sv_potion_shelf': (potion_shelf, 1800, {'wall': True, 'light': 6}),
        'sv_crystal_ball': (crystal_ball, 1200, {'light': 11}), 'sv_rune_circle': (rune_circle, 1000, {'light': 7, 'solid': False}), 'sv_lectern': (lectern, 500, {}),
        'sv_altar': (altar, 1200, {'light': 10}), 'sv_statue': (statue, 900, {}), 'sv_coffin': (coffin, 600, {}), 'sv_urn': (urn, 700, {}), 'sv_bones': (bones, 600, {'solid': False}),
        'sv_well': (well, 1400, {}), 'sv_notice_board': (notice_board, 800, {}),
        'sv_pots': (pots, 1000, {}), 'sv_books': (books, 800, {'light': 7}), 'sv_basket': (basket, 900, {}), 'sv_bottles': (bottles, 1300, {}),
        'sv_lantern_floor': (floor_lantern, 700, {'light': 12}), 'sv_weapon_rack': (weapon_rack, 1100, {}), 'sv_hay': (hay, 300, {}),
    }
    for c in COLOURS:
        K['sv_rug_' + c] = ((lambda c=c: rug(c)), 300, {'solid': False})
        K['sv_banner_' + c] = ((lambda c=c: banner(c)), 500, {'wall': True})
        K['sv_stall_' + c] = ((lambda c=c: stall(c)), 1400, {'table': True})
    for t, pic in SIGNS.items():
        K['sv_sign_' + t] = ((lambda pic=pic: sign(pic)), 400, {'wall': True})
    return K


NAMES = {
    'sv_table': 'Plank Table', 'sv_table_feast': 'Laid Table', 'sv_table_work': 'Writing Table', 'sv_chair': 'Wooden Chair', 'sv_stool': 'Three-Legged Stool',
    'sv_bench': 'Wooden Bench', 'sv_counter': 'Bar Counter', 'sv_barrel': 'Standing Barrel', 'sv_barrel_table': 'Barrel Table', 'sv_keg': 'Ale Keg',
    'sv_crate': 'Wooden Crate', 'sv_crates': 'Stacked Crates', 'sv_sacks': 'Grain Sacks', 'sv_firewood': 'Firewood Stack', 'sv_shelf': 'Wall Shelves',
    'sv_bookcase': 'Bookcase', 'sv_trunk': 'Iron-Bound Trunk', 'sv_chandelier': 'Candle Chandelier', 'sv_wall_lantern': 'Wall Lantern', 'sv_candles': 'Candle Cluster',
    'sv_lamp_post': 'Lamp Post', 'sv_hearth': 'Stone Hearth', 'sv_plant': 'Potted Plant', 'sv_ivy': 'Hanging Ivy', 'sv_cobweb': 'Old Cobweb', 'sv_herbs': 'Drying Herbs',
    'sv_anvil': 'Smith\'s Anvil', 'sv_forge': 'Forge', 'sv_workbench': 'Workbench', 'sv_tool_rack': 'Tool Rack', 'sv_cauldron': 'Brewing Cauldron',
    'sv_alch_table': 'Alchemy Table', 'sv_potion_shelf': 'Potion Shelves', 'sv_crystal_ball': 'Crystal Ball', 'sv_rune_circle': 'Rune Circle', 'sv_lectern': 'Reading Stand',
    'sv_altar': 'Shrine Altar', 'sv_statue': 'Hooded Statue', 'sv_coffin': 'Stone Coffin', 'sv_urn': 'Burial Urn', 'sv_bones': 'Old Bones', 'sv_well': 'Village Well',
    'sv_notice_board': 'Notice Board', 'sv_pots': 'Clay Pots', 'sv_books': 'Pile of Books', 'sv_basket': 'Basket of Produce', 'sv_bottles': 'Bottles',
    'sv_lantern_floor': 'Floor Lantern', 'sv_weapon_rack': 'Weapon Rack', 'sv_hay': 'Straw Bale',
}
CNAME = {'red': 'Red', 'blue': 'Blue', 'green': 'Green', 'yellow': 'Yellow', 'cyan': 'Teal', 'orange': 'Orange', 'purple': 'Purple'}
for _c in COLOURS:
    NAMES['sv_rug_' + _c] = CNAME[_c] + ' Rug'; NAMES['sv_banner_' + _c] = CNAME[_c] + ' Banner'; NAMES['sv_stall_' + _c] = CNAME[_c] + ' Market Stall'
for _t in SIGNS: NAMES['sv_sign_' + _t] = {'tavern': 'Tavern Sign', 'smith': 'Smithy Sign', 'alchemy': 'Apothecary Sign', 'mage': 'Scholar\'s Sign', 'store': 'Storehouse Sign', 'hall': 'Hall Sign', 'shrine': 'Shrine Sign'}[_t]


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
        elif 'shaft' in o:
            a, b = o['shaft'], o['to']; dv = [b[i] - a[i] for i in range(3)]; L = math.sqrt(sum(x * x for x in dv)) or 1
            for end, r in ((a, o['r'][0]), (b, o['r'][1])): grow(end, [r * math.sqrt(max(0.0, 1 - (dv[i] / L) ** 2)) for i in range(3)])
        elif 'ball' in o: grow(o['ball'], o['r'])
        elif 'ring' in o:
            ax = o['axis']; L = math.sqrt(sum(x * x for x in ax)) or 1
            grow(o['ring'], [(o['R'] + o['r']) * math.sqrt(max(0.0, 1 - (ax[i] / L) ** 2)) + o['r'] for i in range(3)])
        elif 'quad' in o:
            for q in o['quad']: pt(q)
    return lo, hi


def build():
    """every prop: {ops, budget, lo, hi, box, flags}; the bed's three halves"""
    out = {}
    for name, (fn, budget, flags) in kit().items():
        ops = fn()
        lo, hi = bounds(ops)
        p = {'ops': ops, 'budget': budget, 'lo': r3([min(-0.5, lo[0]), min(-0.5, lo[1]), min(-0.5, lo[2])]), 'hi': r3([max(0.5, hi[0]), max(0.5, hi[1]), max(0.5, hi[2])]),
             'box': [r3(lo), r3(hi)], 'flags': dict(flags)}
        if flags.get('wall'): p['wall'] = True
        out[name] = p
    foot, head, whole = bed_halves()
    for suffix, ops, b in (('_foot', foot, 900), ('_head', head, 1000), ('_item', whole, 1800)):
        lo, hi = bounds(ops)
        out['sv_bed' + suffix] = {'ops': ops, 'budget': b, 'lo': [-0.5, -0.5, -0.5], 'hi': r3([0.5, max(0.5, hi[1]), 0.5]), 'box': [r3(lo), r3(hi)], 'flags': {}}
    return out


def used_tiles():
    return sorted({v['tile'] for v in PAINTS.values() if 'tile' in v})
