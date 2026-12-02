"""tools/port/interiors.py — the rooms' small things and how a room is dressed with them (gen/settlements.cpp dressRoom; the
owner's reference rooms: every shelf and table full, things in the corners, growth on old walls, webs in the stores and
crypts, warm lamps and coloured glows). Run it alone on data/ AFTER tools/port/settlements.py (it adds to the settlements'
kit), then items_lowpoly_goods.py and items_lowpoly_consumables.py. Writes:
  data/space/props_interior.json  the clutter kit as low-poly props (assets/prop_data.h builds them), each a list of the
                                  low-poly kit's shapes painted from the DokuQuest Base pack's own pictures (its planks,
                                  terracotta, books, paper, candles, moss, vines, webs, mushrooms, amethyst...); only flames,
                                  brews, glowing caps and crystals glow, glass is glass
  data/space/interiors.json       how each kind of room is dressed (its tables' things, its wall shelves, its corners, what
                                  hangs from its beams, how much grows on its walls, its webs) and each people's leaning
  blocks iv_* (each a prop over its own small box; the table things rest on what's under them), their hidden items, shapes
Model space as every prop's: one block across, the foot at y -0.5, the back toward -z (a wall piece hangs on the wall
behind it), its user at +z."""
import copy, json, math, pathlib, sys
sys.path.insert(0, str(pathlib.Path(__file__).parent))
import settlements_props as KIT
from items_space_props import box, pbox, shaft, ball, ring, r3

OWN = 'interiors'   # (the key on everything this script owns)
candle, mug, bottle, crate, barrel, quad = KIT.candle, KIT.mug, KIT.bottle, KIT.crate, KIT.barrel, KIT.quad

PAINTS = dict(KIT.PAINTS)
PAINTS.update({
    'moss': {'tile': 'moss_block'}, 'mossy': {'tile': 'mossy_cobblestone'}, 'mstem': {'tile': 'mushroom_stem'}, 'mred': {'tile': 'red_mushroom_block'},
    'mbrown': {'tile': 'brown_mushroom_block'}, 'gcap': {'glow': [110, 236, 128]}, 'bcap': {'glow': [96, 168, 255]}, 'vcap': {'glow': [190, 120, 255]},
    'rope': {'tile': 'rope'}, 'cheese': {'tile': 'honey_block_top', 'k': 1.05}, 'meat': {'tile': 'terracotta', 'k': 0.9}, 'leather': {'tile': 'brown_wool', 'k': 0.85},
    'hay': {'tile': 'hay_top'}, 'jar': {'glass': [200, 214, 200]}, 'honeyg': {'glass': [230, 170, 60]}, 'stem': {'tile': 'vine'}, 'weeping': {'tile': 'weeping_vines_plant'},
    'quartz': {'tile': 'quartz_block'}, 'copperlt': {'tile': 'copper_block', 'k': 1.1}, 'ash': {'tile': 'gravel'}, 'wax': {'tile': 'wool', 'k': 1.0},
    'deep': {'tile': 'dark_oak_planks'}, 'apple': {'tile': 'red_wool', 'k': 0.95}, 'carrot': {'tile': 'orange_wool'}, 'potato': {'tile': 'packed_mud', 'k': 1.2},
    'cabbage': {'tile': 'lime_wool'}, 'fish': {'tile': 'light_gray_wool'},
})
GLOWS = {'green': ('gcap', [0.45, 1.0, 0.52]), 'blue': ('bcap', [0.42, 0.68, 1.0]), 'violet': ('vcap', [0.76, 0.5, 1.0])}
LIGHT_WARM = KIT.LIGHT_WARM


# ------------------------------------------------------------------ little things
def plate(x, y, z, r=0.1): return [shaft((x, y, z), (x, y + 0.012, z), r * 0.75, r, 'ironlt', 8)]
def bowl(x, y, z, fill='bread'):
    return [shaft((x, y, z), (x, y + 0.05, z), 0.05, 0.08, 'wood', 8), shaft((x, y + 0.04, z), (x, y + 0.045, z), 0.07, 0.07, fill, 8)]
def jug(x, y, z, p='clay'):
    return [shaft((x, y, z), (x, y + 0.1, z), 0.05, 0.065, p, 8), shaft((x, y + 0.1, z), (x, y + 0.16, z), 0.065, 0.035, p, 8),
            ring((x + 0.06, y + 0.09, z), (0, 0, 1), 0.035, 0.008, p, 8, 3)]
def jar(x, y, z, h=0.14, r=0.055, fill=None, lid='wood'):
    ops = [shaft((x, y, z), (x, y + h, z), r, r, 'jar' if fill else 'clay', 8), shaft((x, y + h, z), (x, y + h + 0.025, z), r * 0.8, r * 0.8, lid, 8)]
    if fill: ops.insert(0, shaft((x, y + 0.005, z), (x, y + h * 0.7, z), r * 0.85, r * 0.85, fill, 6))
    return ops
def book_lying(x, y, z, c='red', yaw=0, w=0.11, d=0.08, t=0.025):
    return [pbox((x, y + t, z), (w, t, d), c, 'paper', yaw=yaw)]
def book_open(x, y, z, yaw=0):
    return [box((x, y + 0.012, z), (0.15, 0.01, 0.1), 'leather', 0.004, yaw=yaw),
            box((x - 0.07 * math.cos(math.radians(yaw)), y + 0.03, z + 0.07 * math.sin(math.radians(yaw))), (0.07, 0.008, 0.09), 'paper', 0.002, yaw=yaw, roll=8),
            box((x + 0.07 * math.cos(math.radians(yaw)), y + 0.03, z - 0.07 * math.sin(math.radians(yaw))), (0.07, 0.008, 0.09), 'paper', 0.002, yaw=yaw, roll=-8)]
def book_standing(x, y, z, c, h=0.13, w=0.025, lean=0):
    return [box((x, y + h / 2, z), (w, h / 2, 0.08), c, 0.004, roll=lean)]
def scroll(x, y, z, L=0.18, yaw=0, r=0.025):
    a = math.radians(yaw); dx, dz = math.cos(a) * L / 2, -math.sin(a) * L / 2
    return [shaft((x - dx, y + r, z - dz), (x + dx, y + r, z + dz), r, r, 'paper', 6), shaft((x - dx * 1.15, y + r, z - dz * 1.15), (x - dx, y + r, z - dz), 0.012, 0.012, 'dark', 4),
            shaft((x + dx, y + r, z + dz), (x + dx * 1.15, y + r, z + dz * 1.15), 0.012, 0.012, 'dark', 4)]
def inkwell(x, y, z):
    return [shaft((x, y, z), (x, y + 0.05, z), 0.03, 0.025, 'black', 6), shaft((x, y + 0.04, z), (x + 0.04, y + 0.16, z + 0.02), 0.004, 0.012, 'wax', 3)]
def skull(x, y, z, s=1.0, yaw=0):
    return [ball((x, y + 0.07 * s, z), (0.07 * s, 0.065 * s, 0.075 * s), 'bone', 4, 7), box((x, y + 0.02 * s, z + 0.04 * s), (0.045 * s, 0.02 * s, 0.035 * s), 'bone', 0.006, yaw=yaw),
            box((x - 0.025 * s, y + 0.07 * s, z + 0.068 * s), (0.015 * s, 0.016 * s, 0.004), 'black', 0.002), box((x + 0.025 * s, y + 0.07 * s, z + 0.068 * s), (0.015 * s, 0.016 * s, 0.004), 'black', 0.002)]
def crystal(x, y, z, h, r, p, lean=(0.0, 0.0)):
    tip = (x + lean[0], y + h, z + lean[1])
    return [shaft((x, y, z), (x + lean[0] * 0.7, y + h * 0.72, z + lean[1] * 0.7), r, r * 0.95, p, 6),
            shaft((x + lean[0] * 0.7, y + h * 0.72, z + lean[1] * 0.7), tip, r * 0.95, 0.004, p, 6)]
def mushroom(x, y, z, h, r, cap, stem='mstem'):
    return [shaft((x, y, z), (x, y + h, z), r * 0.32, r * 0.26, stem, 6), ball((x, y + h, z), (r, r * 0.45, r), cap, 3, 7)]
def flask(x, y, z, g='brew', r=0.055):
    return [ball((x, y + r, z), (r, r, r), 'gglass', 3, 7), ball((x, y + r * 0.8, z), (r * 0.75, r * 0.6, r * 0.75), g, 3, 6),
            shaft((x, y + r * 1.8, z), (x, y + r * 3.1, z), r * 0.3, r * 0.26, 'gglass', 6), shaft((x, y + r * 3.1, z), (x, y + r * 3.4, z), r * 0.3, r * 0.3, 'wood', 4)]
def vial(x, y, z, g='rose', h=0.12):
    return [shaft((x, y, z), (x, y + h, z), 0.022, 0.022, 'glass', 6), shaft((x, y + 0.005, z), (x, y + h * 0.65, z), 0.018, 0.018, g, 5), shaft((x, y + h, z), (x, y + h + 0.02, z), 0.014, 0.014, 'wood', 4)]
def ingot(x, y, z, p='ironlt', yaw=0): return [box((x, y + 0.025, z), (0.07, 0.025, 0.035), p, 0.012, yaw=yaw)]
def coins(x, y, z, n=3):
    return [shaft((x, y + i * 0.012, z + 0.003 * i), (x, y + i * 0.012 + 0.01, z + 0.003 * i), 0.03, 0.03, 'gold', 8) for i in range(n)]
def apple(x, y, z, p='apple', r=0.04): return [ball((x, y + r, z), (r, r * 0.92, r), p, 3, 6)]
def loaf(x, y, z, yaw=0): return [ball((x, y + 0.045, z), (0.11, 0.05, 0.065), 'bread', 3, 7)]
def cheese(x, y, z, r=0.09): return [shaft((x, y, z), (x, y + 0.06, z), r, r, 'cheese', 9), shaft((x, y + 0.06, z), (x, y + 0.065, z), r * 0.92, r * 0.92, 'cheese', 9)]
def sack_small(x, y, z, s=1.0):
    return [ball((x, y + 0.1 * s, z), (0.11 * s, 0.1 * s, 0.09 * s), 'sack', 3, 7), shaft((x, y + 0.18 * s, z), (x, y + 0.25 * s, z), 0.04 * s, 0.025 * s, 'sack', 5),
            ring((x, y + 0.2 * s, z), (0, 1, 0), 0.035 * s, 0.006, 'rope', 8, 3)]
def hammer(x, y, z, yaw=0):
    a = math.radians(yaw); c, s = math.cos(a), -math.sin(a)
    return [shaft((x - c * 0.14, y + 0.018, z - s * 0.14), (x + c * 0.1, y + 0.018, z + s * 0.1), 0.016, 0.016, 'strip', 5),
            box((x + c * 0.12, y + 0.03, z + s * 0.12), (0.03, 0.03, 0.06), 'iron', 0.008, yaw=yaw)]
def tongs(x, y, z, yaw=0):
    a = math.radians(yaw); c, s = math.cos(a), -math.sin(a)
    return [shaft((x - c * 0.15, y + 0.01, z - s * 0.15 - 0.02), (x + c * 0.12, y + 0.01, z + s * 0.12), 0.008, 0.008, 'iron', 4),
            shaft((x - c * 0.15, y + 0.01, z - s * 0.15 + 0.02), (x + c * 0.12, y + 0.01, z + s * 0.12), 0.008, 0.008, 'iron', 4)]


# ------------------------------------------------------------------ on a table (they rest on what's under them)
def tt_drinks():
    ops = mug(-0.25, -0.5, 0.18) + mug(0.2, -0.5, -0.2) + mug(0.05, -0.5, 0.25) + jug(-0.18, -0.5, -0.2)
    ops += plate(0.22, -0.5, 0.12) + loaf(0.22, -0.488, 0.12) + bottle(0.0, -0.5, -0.05, 'wine', 0.16) + candle(-0.32, -0.5, -0.02, 0.07)
    return ops
def tt_meal():
    ops = plate(-0.2, -0.5, 0.12) + plate(0.2, -0.5, -0.12) + bowl(-0.2, -0.488, 0.12, 'bread') + cheese(0.2, -0.488, -0.12, 0.07)
    ops += apple(0.0, -0.5, 0.05) + apple(0.07, -0.5, 0.1, 'yellow') + apple(-0.02, -0.5, 0.15, 'green') + loaf(0.25, -0.5, 0.2) + jug(-0.25, -0.5, -0.22)
    ops += mug(0.05, -0.5, -0.28) + candle(0.32, -0.5, -0.3, 0.09)
    return ops
def tt_kitchen():
    ops = [box((0.0, -0.49, 0.05), (0.2, 0.01, 0.13), 'pale', 0.004, yaw=10), box((0.05, -0.475, 0.04), (0.09, 0.004, 0.015), 'ironlt', 0.002, yaw=10),
           shaft((-0.07, -0.475, 0.04), (0.0, -0.475, 0.05), 0.012, 0.012, 'dark', 4)]
    for i, (x, z) in enumerate(((-0.12, 0.1), (-0.05, 0.13), (0.08, 0.12))):
        ops.append(shaft((x, -0.47, z), (x + 0.1, -0.47, z - 0.03), 0.018, 0.004, 'carrot', 5))
    ops += apple(-0.25, -0.5, -0.15, 'potato', 0.045) + apple(-0.18, -0.5, -0.22, 'potato', 0.04) + apple(-0.3, -0.5, -0.25, 'potato', 0.038)
    ops += [ball((0.25, -0.43, -0.18), (0.08, 0.07, 0.08), 'cabbage', 3, 7)] + jug(0.3, -0.5, 0.25, 'pot') + bowl(-0.22, -0.5, 0.22, 'carrot')
    return ops
def tt_books():
    ops = book_open(-0.05, -0.5, 0.06, 12) + book_lying(0.27, -0.5, -0.12, 'red', -10) + book_lying(0.26, -0.45, -0.13, 'blue', 6) + book_lying(0.27, -0.4, -0.11, 'book', -4, 0.1, 0.075)
    ops += scroll(-0.25, -0.5, -0.22, 0.2, 20) + inkwell(0.18, -0.5, 0.2) + candle(-0.3, -0.5, 0.18, 0.11) + [box((0.0, -0.494, -0.25), (0.08, 0.004, 0.1), 'paper', 0.001, yaw=-20)]
    return ops
def tt_alchemy():
    ops = flask(-0.2, -0.5, -0.15, 'brew') + flask(0.15, -0.5, -0.2, 'arcane', 0.045) + vial(0.3, -0.5, 0.05, 'rose') + vial(0.25, -0.5, 0.16, 'amber', 0.1)
    ops += [shaft((-0.05, -0.5, 0.2), (-0.05, -0.43, 0.2), 0.06, 0.05, 'stone', 8), shaft((-0.07, -0.45, 0.19), (0.0, -0.36, 0.24), 0.012, 0.016, 'calcite', 4)]
    ops += jar(-0.3, -0.5, 0.18, 0.12, 0.05, 'leaf') + crystal(0.05, -0.5, -0.02, 0.12, 0.025, 'violet', (0.02, 0.0)) + candle(0.32, -0.5, -0.28, 0.08)
    return ops
def tt_mage():
    ops = book_open(0.05, -0.5, 0.1, -8) + skull(-0.25, -0.5, -0.15, 0.9) + candle(-0.27, -0.36, -0.15, 0.06)
    ops += crystal(0.25, -0.5, -0.2, 0.18, 0.035, 'arcane', (0.02, 0.01)) + crystal(0.3, -0.5, -0.12, 0.11, 0.025, 'arcane', (0.04, 0.02)) + crystal(0.18, -0.5, -0.25, 0.09, 0.02, 'violet', (-0.03, 0.0))
    ops += scroll(-0.15, -0.5, 0.25, 0.22, -25) + book_lying(0.3, -0.5, 0.22, 'purple', 15) + vial(-0.05, -0.5, -0.25, 'violet', 0.1)
    return ops
def tt_smith():
    ops = hammer(-0.1, -0.5, 0.1, 15) + tongs(0.1, -0.5, -0.1, -20) + ingot(0.25, -0.5, 0.15) + ingot(0.27, -0.45, 0.16, 'ironlt', 8) + ingot(-0.25, -0.5, -0.2, 'gold', -12)
    ops += [ring((-0.25, -0.488, 0.22), (0, 1, 0), 0.05, 0.012, 'iron', 10, 4), shaft((0.0, -0.5, -0.25), (0.0, -0.42, -0.25), 0.05, 0.05, 'barrel', 8)] + mug(-0.3, -0.5, 0.0)
    return ops
def tt_store():
    ops = book_open(-0.1, -0.5, 0.05, 5) + coins(0.18, -0.5, 0.15) + coins(0.25, -0.5, 0.1, 2) + sack_small(0.22, -0.5, -0.18, 0.7) + inkwell(-0.3, -0.5, 0.2)
    ops += [box((-0.25, -0.47, -0.2), (0.08, 0.03, 0.06), 'wood', 0.008), box((-0.25, -0.437, -0.2), (0.075, 0.004, 0.055), 'paper', 0.001)] + candle(0.0, -0.5, -0.25, 0.08)
    return ops
def tt_crypt():
    ops = skull(0.1, -0.5, 0.0) + candle(-0.2, -0.5, 0.1, 0.05, 0.035) + candle(-0.12, -0.5, 0.2, 0.03, 0.03) + candle(0.28, -0.5, -0.2, 0.07)
    ops += book_lying(-0.2, -0.5, -0.18, 'black', 14, 0.12, 0.09) + [shaft((0.2, -0.485, 0.2), (0.35, -0.485, 0.1), 0.014, 0.014, 'bone', 4)]
    ops += [box((0.0, -0.497, -0.05), (0.18, 0.003, 0.15), 'web', 0.0, yaw=15)]
    return ops
# smaller sets for a barrel's or a crate's top
def ts_candle(): return candle(0.05, -0.5, 0.02, 0.12) + jar(-0.12, -0.5, -0.06, 0.1, 0.045) + book_lying(0.1, -0.5, -0.12, 'red', 20, 0.09, 0.07)
def ts_bottles(): return bottle(-0.1, -0.5, -0.05, 'wine', 0.16) + bottle(0.08, -0.5, -0.1, 'gglass', 0.13) + mug(0.05, -0.5, 0.12)
def ts_lantern():
    ops = [box((0, -0.49, 0), (0.07, 0.01, 0.07), 'iron', 0.004), box((0, -0.38, 0), (0.06, 0.09, 0.06), 'lampglass', 0.004), ball((0, -0.38, 0), (0.03, 0.05, 0.03), 'flame', 3, 6),
           box((0, -0.28, 0), (0.075, 0.012, 0.075), 'iron', 0.006), ring((0, -0.24, 0), (1, 0, 0), 0.035, 0.006, 'iron', 8, 3)]
    for sx in (-1, 1):
        for sz in (-1, 1): ops.append(box((sx * 0.06, -0.38, sz * 0.06), (0.009, 0.1, 0.009), 'iron', 0.002))
    return ops + mug(0.18, -0.5, 0.1)


# ------------------------------------------------------------------ on the wall (a shelf, a rack, a sconce)
def shelf_board(y, w=0.46, d=0.13):
    return [pbox((0, y, -0.5 + d), (w, 0.02, d), 'dark', 'wood'), box((-w + 0.08, y - 0.07, -0.45), (0.02, 0.06, 0.04), 'dark', 0.004, tilt=40),
            box((w - 0.08, y - 0.07, -0.45), (0.02, 0.06, 0.04), 'dark', 0.004, tilt=40)]
def sh_jars():
    ops = shelf_board(-0.12) + shelf_board(0.26)
    ops += jar(-0.32, -0.1, -0.38, 0.14, 0.055) + jar(-0.18, -0.1, -0.38, 0.1, 0.05, 'honeyg') + jar(0.0, -0.1, -0.38, 0.13, 0.05, 'leaf') + bottle(0.15, -0.1, -0.37, 'wine', 0.15)
    ops += bottle(0.28, -0.1, -0.39, 'gglass', 0.12) + sack_small(-0.25, 0.28, -0.38, 0.6) + jar(0.05, 0.28, -0.38, 0.12, 0.06) + jar(0.22, 0.28, -0.38, 0.09, 0.045, 'red')
    ops += [ball((0.35, 0.33, -0.38), (0.05, 0.05, 0.05), 'pot', 3, 6)]
    return ops
def sh_books():
    ops = shelf_board(-0.12) + shelf_board(0.26)
    cols = ['red', 'blue', 'book', 'green', 'purple', 'black', 'book', 'red', 'yellow']
    x = -0.38
    for i, c in enumerate(cols[:7]):
        ops += book_standing(x, -0.1, -0.4, c, 0.12 + 0.03 * (i % 3), 0.024, 6 if i == 6 else 0); x += 0.055
    ops += book_lying(0.2, -0.1, -0.4, 'blue', 5) + book_lying(0.2, -0.05, -0.4, 'red', -6) + candle(0.36, -0.1, -0.4, 0.08)
    x = -0.1
    for i, c in enumerate(cols[3:8]):
        ops += book_standing(x, 0.28, -0.4, c, 0.11 + 0.025 * (i % 2), 0.024); x += 0.055
    ops += skull(-0.3, 0.28, -0.4, 0.8) + scroll(0.3, 0.28, -0.4, 0.14, 0)
    return ops
def sh_potions():
    ops = shelf_board(-0.12) + shelf_board(0.26)
    G = ['brew', 'arcane', 'rose', 'amber', 'violet', 'brew']
    for i, x in enumerate((-0.35, -0.22, -0.08, 0.06, 0.2, 0.34)):
        ops += vial(x, -0.1, -0.4, G[i], 0.1 + 0.03 * (i % 3)) if i % 2 else flask(x, -0.1, -0.4, G[i], 0.04)
    for i, x in enumerate((-0.3, -0.12, 0.1, 0.3)):
        ops += vial(x, 0.28, -0.4, G[(i + 2) % 6], 0.12) if i % 2 == 0 else jar(x, 0.28, -0.4, 0.1, 0.045, 'leaf')
    return ops
def sh_food():
    ops = shelf_board(-0.12) + shelf_board(0.26)
    ops += cheese(-0.28, -0.1, -0.38, 0.08) + cheese(-0.27, -0.035, -0.38, 0.07) + loaf(-0.05, -0.1, -0.38) + jar(0.15, -0.1, -0.38, 0.12, 0.05, 'honeyg') + apple(0.3, -0.1, -0.38) + apple(0.36, -0.1, -0.34, 'yellow')
    ops += jar(-0.25, 0.28, -0.38, 0.1, 0.05) + jug(-0.05, 0.28, -0.38) + sack_small(0.25, 0.28, -0.38, 0.6)
    for i, x in enumerate((-0.2, 0.0, 0.2)):   # sausages hung under the bottom shelf
        ops += [shaft((x, -0.14, -0.4), (x, -0.2, -0.4), 0.004, 0.004, 'rope', 3), shaft((x, -0.2, -0.4), (x + 0.01, -0.36, -0.4), 0.022, 0.018, 'meat', 6)]
    return ops
def sh_plates():
    ops = shelf_board(-0.12) + shelf_board(0.26)
    for x in (-0.3, -0.15, 0.0):
        ops.append(shaft((x, 0.02, -0.44), (x, 0.03, -0.38), 0.1, 0.1, 'ironlt', 10))
    ops += mug(0.15, -0.1, -0.38) + mug(0.25, -0.1, -0.38) + mug(0.35, -0.1, -0.38) + jug(-0.25, 0.28, -0.38) + bottle(-0.05, 0.28, -0.38, 'wine', 0.16) + bottle(0.08, 0.28, -0.38, 'wine', 0.16)
    ops += bowl(0.28, 0.28, -0.38, 'apple')
    return ops
def sh_tools():
    ops = [pbox((0, 0.0, -0.475), (0.46, 0.34, 0.025), 'dark', 'dark', 'wood')]
    ops += [box((-0.3, 0.25, -0.44), (0.012, 0.012, 0.03), 'dark', 0.003), shaft((-0.3, 0.24, -0.42), (-0.3, -0.1, -0.42), 0.014, 0.014, 'strip', 5), box((-0.3, -0.13, -0.42), (0.03, 0.045, 0.06), 'iron', 0.008)]
    ops += [box((-0.08, 0.22, -0.44), (0.16, 0.05, 0.006), 'ironlt', 0.003), box((-0.25 + 0.1, 0.22, -0.44), (0.04, 0.035, 0.012), 'wood', 0.006)]   # a saw
    ops += [ring((0.18, 0.05, -0.43), (0, 0, 1), 0.1, 0.022, 'rope', 12, 4), box((0.18, 0.17, -0.44), (0.012, 0.012, 0.03), 'dark', 0.003)]   # a coil of rope
    ops += [shaft((0.36, 0.25, -0.43), (0.36, -0.15, -0.43), 0.01, 0.01, 'iron', 4), shaft((0.39, 0.25, -0.43), (0.39, -0.15, -0.43), 0.01, 0.01, 'iron', 4)]   # tongs
    ops += [shaft((-0.05, 0.08, -0.42), (-0.05, -0.2, -0.42), 0.014, 0.014, 'strip', 5), box((-0.05, -0.22, -0.42), (0.06, 0.02, 0.012), 'iron', 0.005)]
    return ops
def sh_crystals():
    ops = shelf_board(-0.12) + shelf_board(0.26)
    ops += crystal(-0.3, -0.1, -0.4, 0.14, 0.03, 'violet', (0.02, 0.0)) + crystal(-0.24, -0.1, -0.36, 0.09, 0.022, 'violet', (0.03, 0.02)) + [ball((-0.05, -0.06, -0.4), (0.06, 0.05, 0.06), 'amethyst', 3, 6)]
    ops += crystal(0.15, -0.1, -0.4, 0.12, 0.03, 'arcane') + book_lying(0.32, -0.1, -0.38, 'purple', 8) + skull(-0.25, 0.28, -0.4, 0.75) + crystal(0.05, 0.28, -0.4, 0.15, 0.035, 'arcane', (-0.02, 0.0))
    ops += crystal(0.12, 0.28, -0.38, 0.09, 0.024, 'violet', (0.03, 0.02)) + vial(0.32, 0.28, -0.4, 'violet', 0.12)
    return ops
def wg_sconce():   # two candles on an iron sconce
    ops = [box((0, 0.0, -0.47), (0.05, 0.1, 0.025), 'iron', 0.008), shaft((0, -0.05, -0.45), (0, -0.05, -0.3), 0.012, 0.012, 'iron', 4),
           shaft((-0.12, -0.05, -0.3), (0.12, -0.05, -0.3), 0.012, 0.012, 'iron', 4)]
    for x in (-0.12, 0.12):
        ops += [shaft((x, -0.06, -0.3), (x, -0.04, -0.3), 0.04, 0.035, 'iron', 6)] + candle(x, -0.04, -0.3, 0.13 if x < 0 else 0.09, 0.028)
        ops.append(shaft((x, -0.04, -0.3), (x + 0.005, -0.09, -0.3 + 0.01), 0.012, 0.004, 'wax', 4))   # (a drip of wax)
    return ops


# ------------------------------------------------------------------ on the floor (along the walls, in the corners)
def fl_jars():
    return [shaft((-0.2, -0.5, -0.18), (-0.2, -0.36, -0.18), 0.1, 0.17, 'clay', 9), shaft((-0.2, -0.36, -0.18), (-0.2, -0.12, -0.18), 0.17, 0.08, 'clay', 9),
            shaft((-0.2, -0.12, -0.18), (-0.2, -0.06, -0.18), 0.06, 0.08, 'pot', 9), ring((-0.2, -0.3, -0.18), (0, 1, 0), 0.17, 0.01, 'black', 12, 3),
            shaft((0.15, -0.5, -0.1), (0.15, -0.3, -0.1), 0.13, 0.13, 'pot', 9), shaft((0.15, -0.3, -0.1), (0.15, -0.26, -0.1), 0.1, 0.1, 'wood', 9)] + \
           jar(0.2, -0.5, 0.18, 0.16, 0.07) + jar(-0.05, -0.5, 0.2, 0.1, 0.05, 'honeyg') + [ball((0.0, -0.46, 0.0), (0.06, 0.04, 0.06), 'pot', 3, 6)]
def fl_baskets():
    ops = [shaft((-0.15, -0.5, -0.1), (-0.15, -0.3, -0.1), 0.18, 0.22, 'straw', 10), ring((-0.15, -0.3, -0.1), (0, 1, 0), 0.22, 0.02, 'strip', 12, 4)]
    for (x, z, p) in ((-0.22, -0.14, 'apple'), (-0.08, -0.05, 'apple'), (-0.15, -0.18, 'yellow'), (-0.1, -0.16, 'apple')):
        ops += apple(x, -0.34, z, p, 0.06)
    ops += [shaft((0.22, -0.5, 0.15), (0.22, -0.36, 0.15), 0.14, 0.17, 'straw', 10), ring((0.22, -0.36, 0.15), (0, 1, 0), 0.17, 0.018, 'strip', 12, 4)]
    for (x, z) in ((0.18, 0.12), (0.27, 0.18), (0.22, 0.2), (0.25, 0.1)):
        ops += apple(x, -0.4, z, 'potato', 0.05)
    ops += sack_small(0.25, -0.5, -0.22, 1.1)
    return ops
def fl_books():
    ops = []
    for i, (c, yw) in enumerate((('red', 6), ('book', -10), ('blue', 14), ('black', -4))):
        ops += book_lying(-0.15 + 0.015 * (i % 2), -0.5 + i * 0.052, -0.12, c, yw, 0.16, 0.12, 0.026)
    ops += book_lying(0.2, -0.5, 0.15, 'green', 35, 0.14, 0.1) + scroll(0.15, -0.5, -0.25, 0.26, 15) + scroll(0.25, -0.5, -0.15, 0.22, 60) + candle(-0.15, -0.292, -0.12, 0.09)
    ops += book_open(-0.15, -0.5, 0.25, -20)
    return ops
def fl_barrel_open():   # an open barrel, full (apples or fish), a scoop on its rim
    ops = barrel(0.2)[:3] + barrel(0.2)[3:]
    ops = [o for o in ops if not ('shaft' in o and o.get('p') == 'barreltop')]
    for (x, z) in ((-0.12, -0.05), (0.1, 0.08), (0.0, -0.15), (0.15, -0.1), (-0.1, 0.15), (0.0, 0.05)):
        ops += apple(x, 0.12, z, 'apple', 0.07)
    ops += [shaft((0.2, 0.2, 0.2), (0.38, 0.28, 0.3), 0.015, 0.015, 'wood', 4)]
    return ops
def fl_skulls():
    return skull(-0.15, -0.5, -0.1, 1.3, 10) + skull(0.15, -0.5, -0.15, 1.2, -15) + skull(0.0, -0.36, -0.12, 1.1) + skull(0.2, -0.5, 0.18, 1.0, 30) + \
           [shaft((-0.3, -0.47, 0.2), (0.0, -0.47, 0.3), 0.024, 0.024, 'bone', 5), shaft((-0.25, -0.47, 0.05), (-0.1, -0.47, 0.3), 0.02, 0.02, 'bone', 5)] + candle(-0.3, -0.5, 0.25, 0.06)
def fl_mush(glow):
    cap = GLOWS[glow][0]
    return mushroom(-0.15, -0.5, -0.12, 0.26, 0.13, cap) + mushroom(0.05, -0.5, -0.2, 0.17, 0.1, cap) + mushroom(0.18, -0.5, 0.02, 0.12, 0.08, cap) + \
           mushroom(-0.05, -0.5, 0.12, 0.08, 0.06, cap) + mushroom(-0.28, -0.5, 0.1, 0.1, 0.07, cap) + [ball((0, -0.475, 0), (0.32, 0.025, 0.28), 'moss', 3, 8)]
def fl_crystals(glow):
    p = {'violet': 'violet', 'blue': 'arcane', 'green': 'brew'}[glow]
    return crystal(-0.05, -0.5, -0.1, 0.42, 0.07, p, (0.03, -0.02)) + crystal(0.15, -0.5, -0.05, 0.28, 0.055, p, (0.1, 0.02)) + crystal(-0.2, -0.5, 0.05, 0.24, 0.05, p, (-0.09, 0.04)) + \
           crystal(0.05, -0.5, 0.15, 0.16, 0.04, p, (0.03, 0.08)) + crystal(-0.15, -0.5, -0.25, 0.18, 0.04, p, (-0.04, -0.07)) + [ball((0, -0.45, 0), (0.3, 0.05, 0.28), 'dstone', 3, 8)]
def fl_moss():   # moss over the floor, a few sprouts in it (walk through it)
    return [ball((-0.1, -0.477, -0.05), (0.38, 0.023, 0.3), 'moss', 3, 9), ball((0.2, -0.48, 0.2), (0.2, 0.02, 0.18), 'moss', 3, 7),
            shaft((0.05, -0.5, 0.0), (0.08, -0.38, 0.03), 0.012, 0.004, 'fern', 3), shaft((-0.2, -0.5, 0.1), (-0.24, -0.4, 0.12), 0.012, 0.004, 'fern', 3)]


# ------------------------------------------------------------------ old walls: what grows over them, what hangs
def wg_vines():   # strands of ivy hanging down the wall from its top, past the cell under it: stems with leaves along them
    ops = []
    strands = ((-0.36, 1.0, 0.0), (-0.17, 0.62, 1.0), (0.02, 1.3, 2.0), (0.2, 0.8, 3.0), (0.38, 1.12, 4.0))
    for i, (x, L, ph) in enumerate(strands):
        z = -0.455 + 0.012 * (i % 3)
        pts = [(x + 0.035 * math.sin(ph + k * 1.7), 0.5 - L * k / 5.0, z + 0.01 * (k % 2)) for k in range(6)]
        for k in range(5):
            ops.append(shaft(pts[k], pts[k + 1], 0.011, 0.009, 'stem', 4))
        for k in range(1, 6):   # (a leaf clump at each joint, smaller toward the end)
            r = 0.055 - 0.006 * k
            ops.append(ball((pts[k][0] + 0.02 * ((k + i) % 2 * 2 - 1), pts[k][1], pts[k][2] + 0.012), (r, r * 0.8, r * 0.45), 'leaf' if (k + i) % 3 else 'fern', 2, 5))
    for x in (-0.4, -0.2, 0.0, 0.2, 0.4):   # (the clump along the wall's top they grow from)
        ops.append(ball((x, 0.47, -0.44), (0.12, 0.05, 0.05), 'leaf', 2, 6))
    return ops
def wg_moss():   # moss grown over the wall's foot and in its joints
    return [quad((-0.48, -0.5, -0.47), (0.48, -0.5, -0.47), (0.36, -0.08, -0.47), (-0.3, 0.05, -0.47), 'moss'),
            quad((0.1, 0.1, -0.466), (0.46, 0.0, -0.466), (0.46, 0.35, -0.466), (0.2, 0.42, -0.466), 'moss'),
            ball((-0.3, -0.5, -0.42), (0.2, 0.06, 0.08), 'moss', 3, 7), ball((0.25, -0.5, -0.42), (0.15, 0.05, 0.07), 'moss', 3, 6),
            quad((-0.48, -0.5, -0.46), (-0.48, -0.5, 0.0), (-0.48, -0.42, -0.1), (-0.48, -0.3, -0.46), 'moss')]
def wg_fungus(glow):   # shelf fungus on the wall, glowing
    cap = GLOWS[glow][0]
    ops = []
    for (x, y, r) in ((-0.2, -0.1, 0.11), (0.05, 0.1, 0.09), (0.2, -0.25, 0.12), (-0.05, -0.32, 0.07), (0.28, 0.2, 0.06)):
        ops += [ball((x, y, -0.45), (r, r * 0.25, r * 0.85), cap, 3, 7), ball((x, y - 0.015, -0.46), (r * 0.9, r * 0.2, r * 0.75), 'mbrown', 3, 6)]
    return ops + [quad((-0.4, -0.5, -0.468), (0.4, -0.5, -0.468), (0.3, -0.2, -0.468), (-0.35, -0.3, -0.468), 'moss')]
def wg_web_hang():   # old webs hanging from the beams in the corner, a strand or two down
    return [quad((-0.48, 0.5, -0.47), (0.48, 0.5, -0.47), (0.48, -0.1, -0.47), (-0.48, 0.25, -0.47), 'web'),
            quad((-0.48, 0.49, -0.47), (0.48, 0.49, -0.47), (0.48, 0.49, 0.35), (-0.48, 0.49, 0.1), 'web'),
            quad((0.1, 0.49, 0.0), (0.35, 0.49, 0.0), (0.3, -0.3, 0.05), (0.15, -0.3, 0.05), 'web')]


# ------------------------------------------------------------------ hung from the beams (the cell under the room's top)
def cl_lantern():
    ops = [shaft((0, 0.5, 0), (0, 0.05, 0), 0.01, 0.01, 'chain', 3), box((0, -0.06, 0), (0.08, 0.1, 0.08), 'lampglass', 0.004), ball((0, -0.06, 0), (0.04, 0.06, 0.04), 'flame', 3, 6),
           box((0, 0.05, 0), (0.1, 0.015, 0.1), 'iron', 0.01), box((0, -0.17, 0), (0.095, 0.015, 0.095), 'iron', 0.01), shaft((0, 0.065, 0), (0, 0.11, 0), 0.07, 0.02, 'iron', 6)]
    for sx in (-1, 1):
        for sz in (-1, 1): ops.append(box((sx * 0.082, -0.06, sz * 0.082), (0.012, 0.11, 0.012), 'iron', 0.003))
    return ops
def cl_herbs():   # herbs and garlic hung from a pole under the beam
    ops = [shaft((-0.45, 0.42, 0), (0.45, 0.42, 0), 0.02, 0.02, 'dark', 5), shaft((-0.4, 0.5, 0), (-0.4, 0.42, 0), 0.006, 0.006, 'rope', 3), shaft((0.4, 0.5, 0), (0.4, 0.42, 0), 0.006, 0.006, 'rope', 3)]
    for i, x in enumerate((-0.32, -0.16, 0.0, 0.16, 0.32)):
        L = 0.12 + 0.05 * (i % 3)
        ops += [shaft((x, 0.42, 0), (x, 0.42 - L, 0), 0.005, 0.005, 'straw', 3)]
        if i % 2 == 0: ops.append(ball((x, 0.42 - L - 0.08, 0), (0.06, 0.11, 0.05), 'leaf' if i != 2 else 'fern', 3, 6))
        else: ops += [ball((x, 0.42 - L - 0.03, 0), (0.035, 0.035, 0.035), 'wax', 3, 5), ball((x + 0.03, 0.42 - L - 0.07, 0.01), (0.035, 0.035, 0.035), 'wax', 3, 5)]
    return ops
def cl_sausages():
    ops = [shaft((-0.45, 0.4, 0), (0.45, 0.4, 0), 0.02, 0.02, 'dark', 5), shaft((-0.4, 0.5, 0), (-0.4, 0.4, 0), 0.006, 0.006, 'rope', 3), shaft((0.4, 0.5, 0), (0.4, 0.4, 0), 0.006, 0.006, 'rope', 3)]
    for i, x in enumerate((-0.3, -0.18, -0.06, 0.08, 0.22, 0.34)):
        ops += [shaft((x, 0.4, 0), (x, 0.32, 0), 0.004, 0.004, 'rope', 3), shaft((x, 0.32, 0), (x + 0.01, 0.12 - 0.04 * (i % 2), 0.01), 0.028, 0.022, 'meat', 6)]
    ops += [shaft((0.0, 0.4, 0.15), (0.0, 0.3, 0.15), 0.004, 0.004, 'rope', 3), ball((0.0, 0.15, 0.15), (0.09, 0.15, 0.08), 'meat', 3, 7)]   # (a ham)
    return ops
def cl_pots():   # pots and pans hung from a rack
    ops = [box((0, 0.42, 0), (0.42, 0.02, 0.2), 'iron', 0.006)]
    for x in (-0.38, 0.38):
        for z in (-0.18, 0.18): ops.append(shaft((x, 0.5, z), (x, 0.42, z), 0.005, 0.005, 'chain', 3))
    for i, (x, z, r) in enumerate(((-0.25, -0.08, 0.11), (0.0, 0.08, 0.09), (0.25, -0.05, 0.12))):
        ops += [shaft((x, 0.42, z), (x, 0.3, z), 0.006, 0.006, 'iron', 3), shaft((x, 0.3, z), (x, 0.1, z), r, r * 0.9, 'copperlt' if i != 1 else 'iron', 9),
                shaft((x, 0.1, z), (x, 0.08, z), r * 0.9, r * 0.8, 'iron', 9)]
    ops += [shaft((0.38, 0.35, 0.1), (0.38, 0.15, 0.1), 0.01, 0.01, 'dark', 4), shaft((0.38, 0.15, 0.1), (0.38, 0.12, 0.1), 0.05, 0.05, 'iron', 8)]
    return ops
def cl_chandelier_iron():   # a great iron ring of candles for a hall
    ops = [shaft((0, 0.5, 0), (0, 0.2, 0), 0.016, 0.016, 'chain', 4), ring((0, 0.0, 0), (0, 1, 0), 0.4, 0.03, 'iron', 18, 5), ring((0, 0.0, 0), (0, 1, 0), 0.22, 0.02, 'iron', 14, 4),
           shaft((0, 0.2, 0), (0, -0.05, 0), 0.035, 0.03, 'iron', 6), ball((0, -0.08, 0), (0.05, 0.05, 0.05), 'iron', 3, 6)]
    for k in range(4):
        a = k * math.pi / 2
        ops.append(shaft((0, 0.2, 0), (0.4 * math.cos(a), 0.01, 0.4 * math.sin(a)), 0.008, 0.008, 'chain', 3))
    for k in range(8):
        a = k * math.pi / 4 + 0.2
        ops += candle(0.4 * math.cos(a), 0.03, 0.4 * math.sin(a), 0.08 + 0.03 * (k % 3), 0.024)
    return ops


# ------------------------------------------------------------------ a gallery's edge (its front, +z, over the hall below)
def rail():   # a wooden balustrade along the deck's edge: a top rail, a foot rail, turned balusters, a post at each end
    ops = [pbox((0, 0.38, 0.44), (0.5, 0.035, 0.05), 'dark', 'wood'), box((0, -0.45, 0.44), (0.5, 0.03, 0.035), 'dark', 0.008)]
    for x in (-0.47, 0.47): ops.append(pbox((x, -0.04, 0.44), (0.04, 0.44, 0.045), 'dark', 'dark'))
    for x in (-0.3, -0.1, 0.1, 0.3):
        ops += [shaft((x, -0.42, 0.44), (x, -0.25, 0.44), 0.028, 0.035, 'wood', 6), shaft((x, -0.25, 0.44), (x, 0.1, 0.44), 0.035, 0.022, 'wood', 6),
                shaft((x, 0.1, 0.44), (x, 0.35, 0.44), 0.022, 0.03, 'wood', 6)]
    return ops
def rail_banner(col):   # the rail with the people's banner hung from it over the hall
    return rail() + [shaft((-0.32, 0.3, 0.5), (0.32, 0.3, 0.5), 0.016, 0.016, 'dark', 5), pbox((0, -0.45, 0.505), (0.28, 0.72, 0.006), col, col, col),
                     box((0, -1.15, 0.505), (0.28, 0.02, 0.008), 'gold', 0.002), box((0, -0.35, 0.512), (0.06, 0.5, 0.004), 'gold', 0.001),
                     quad((-0.28, -1.17, 0.512), (0.0, -1.32, 0.512), (0.0, -1.17, 0.512), (-0.28, -1.17, 0.512), col),
                     quad((0.0, -1.17, 0.512), (0.0, -1.32, 0.512), (0.28, -1.17, 0.512), (0.28, -1.17, 0.512), col)]


# ------------------------------------------------------------------ the kit: name -> (builder, budget, flags)
#   flags: rests (on what's under it: a table's things), wall (hangs on the wall behind it), solid, light n, glow colour
def kit():
    K = {
        'iv_tt_drinks': (tt_drinks, 1500, {'rests': True, 'solid': False}), 'iv_tt_meal': (tt_meal, 1500, {'rests': True, 'solid': False}),
        'iv_tt_kitchen': (tt_kitchen, 1400, {'rests': True, 'solid': False}), 'iv_tt_books': (tt_books, 1400, {'rests': True, 'solid': False}),
        'iv_tt_alchemy': (tt_alchemy, 1600, {'rests': True, 'solid': False, 'light': 5, 'glow': 'green'}), 'iv_tt_mage': (tt_mage, 1500, {'rests': True, 'solid': False, 'light': 6, 'glow': 'blue'}),
        'iv_tt_smith': (tt_smith, 1200, {'rests': True, 'solid': False}), 'iv_tt_store': (tt_store, 1300, {'rests': True, 'solid': False}),
        'iv_tt_crypt': (tt_crypt, 1300, {'rests': True, 'solid': False}),
        'iv_ts_candle': (ts_candle, 800, {'rests': True, 'solid': False}), 'iv_ts_bottles': (ts_bottles, 900, {'rests': True, 'solid': False}),
        'iv_ts_lantern': (ts_lantern, 900, {'rests': True, 'solid': False, 'light': 10}),
        'iv_sh_jars': (sh_jars, 1600, {'wall': True}), 'iv_sh_books': (sh_books, 1900, {'wall': True}), 'iv_sh_potions': (sh_potions, 1900, {'wall': True, 'light': 5, 'glow': 'green'}),
        'iv_sh_food': (sh_food, 1700, {'wall': True}), 'iv_sh_plates': (sh_plates, 1700, {'wall': True}), 'iv_sh_tools': (sh_tools, 900, {'wall': True}),
        'iv_sh_crystals': (sh_crystals, 1400, {'wall': True, 'light': 7, 'glow': 'violet'}), 'iv_wg_sconce': (wg_sconce, 700, {'wall': True, 'light': 10, 'solid': False}),
        'iv_fl_jars': (fl_jars, 1300, {}), 'iv_fl_baskets': (fl_baskets, 1500, {}), 'iv_fl_books': (fl_books, 1300, {'light': 8}),
        'iv_fl_barrel_open': (fl_barrel_open, 1300, {}), 'iv_fl_skulls': (fl_skulls, 1450, {'light': 6}), 'iv_fl_moss': (fl_moss, 300, {'solid': False}),
        'iv_wg_vines': (wg_vines, 1300, {'wall': True, 'solid': False}), 'iv_wg_moss': (wg_moss, 300, {'wall': True, 'solid': False}),
        'iv_wg_web_hang': (wg_web_hang, 100, {'wall': True, 'solid': False}),
        'iv_cl_lantern': (cl_lantern, 700, {'solid': False, 'light': 13, 'ceiling': True}), 'iv_cl_herbs': (cl_herbs, 700, {'solid': False, 'ceiling': True}),
        'iv_cl_sausages': (cl_sausages, 900, {'solid': False, 'ceiling': True}), 'iv_cl_pots': (cl_pots, 1100, {'solid': False, 'ceiling': True}),
        'iv_cl_chandelier': (cl_chandelier_iron, 1600, {'solid': False, 'light': 15, 'ceiling': True}),
    }
    K['iv_rail'] = (rail, 900, {'rail': True})
    for c in KIT.COLOURS: K['iv_rail_banner_' + c] = ((lambda c=c: rail_banner(c)), 1100, {'rail': True})
    for g in GLOWS:
        K['iv_fl_mush_' + g] = ((lambda g=g: fl_mush(g)), 900, {'light': 10, 'glow': g, 'solid': False})
        K['iv_fl_crystals_' + g] = ((lambda g=g: fl_crystals(g)), 700, {'light': 12, 'glow': g})
        K['iv_wg_fungus_' + g] = ((lambda g=g: wg_fungus(g)), 600, {'wall': True, 'light': 8, 'glow': g, 'solid': False})
    return K


NAMES = {
    'iv_tt_drinks': 'Tankards and a Loaf', 'iv_tt_meal': 'A Laid Meal', 'iv_tt_kitchen': 'Chopped Vegetables', 'iv_tt_books': 'Open Book and Papers',
    'iv_tt_alchemy': 'Flasks and a Mortar', 'iv_tt_mage': 'Tome, Skull and Crystals', 'iv_tt_smith': 'Hammer, Tongs and Ingots', 'iv_tt_store': 'Ledger and Coins',
    'iv_tt_crypt': 'Candle Stubs and a Skull', 'iv_ts_candle': 'Candle and Jar', 'iv_ts_bottles': 'Bottles and a Cup', 'iv_ts_lantern': 'Table Lantern',
    'iv_sh_jars': 'Shelf of Jars', 'iv_sh_books': 'Shelf of Books', 'iv_sh_potions': 'Shelf of Potions', 'iv_sh_food': 'Larder Shelf', 'iv_sh_plates': 'Shelf of Plates',
    'iv_sh_tools': 'Tool Board', 'iv_sh_crystals': 'Shelf of Crystals', 'iv_wg_sconce': 'Candle Sconce', 'iv_fl_jars': 'Clay Jars', 'iv_fl_baskets': 'Baskets of Produce',
    'iv_fl_books': 'Stacked Books', 'iv_fl_barrel_open': 'Barrel of Apples', 'iv_fl_skulls': 'Pile of Skulls', 'iv_fl_moss': 'Floor Moss', 'iv_wg_vines': 'Hanging Vines',
    'iv_wg_moss': 'Wall Moss', 'iv_wg_web_hang': 'Hanging Webs', 'iv_cl_lantern': 'Hanging Lantern', 'iv_cl_herbs': 'Hanging Herbs', 'iv_cl_sausages': 'Hanging Sausages',
    'iv_cl_pots': 'Pot Rack', 'iv_cl_chandelier': 'Iron Chandelier',
}
NAMES['iv_rail'] = 'Gallery Rail'
for _c in KIT.COLOURS: NAMES['iv_rail_banner_' + _c] = KIT.CNAME[_c] + ' Rail Banner'
for _g, _n in (('green', 'Green'), ('blue', 'Blue'), ('violet', 'Violet')):
    NAMES['iv_fl_mush_' + _g] = _n + ' Glowcaps'; NAMES['iv_fl_crystals_' + _g] = _n + ' Crystals'; NAMES['iv_wg_fungus_' + _g] = _n + ' Shelf Fungus'

# ------------------------------------------------------------------ how a room is dressed (gen/settlements.cpp dressRoom)
#   table: what goes on its tables (plain tables, barrel tables, the counter); top: on a barrel's or a crate's top;
#   shelf: shelves on the wall over the floor's cells (a block up); floor: along the walls and in the corners (never in the
#   way: every seat, bed and work place still reached from the door); hang: from the beams; growth: how much of its walls
#   moss and vines have taken; webs: how many corners; *P: the chance each place gets one; dark: how many of its wall lamps
#   and its chandelier a dim room goes without (a crypt or a store lit by a few lamps' pools, as the owner's references are;
#   never fewer than two lights); floorMoss: how much of its floor is grown over
DRESS = {
    'tavern': {'table': ['iv_tt_drinks', 'iv_tt_meal', 'iv_tt_drinks', 'iv_tt_kitchen'], 'top': ['iv_ts_bottles', 'iv_ts_lantern', 'iv_ts_candle'],
               'shelf': ['iv_sh_plates', 'iv_sh_jars', 'iv_sh_food'], 'floor': ['iv_fl_jars', 'iv_fl_baskets', 'iv_fl_barrel_open'],
               'hang': ['iv_cl_herbs', 'iv_cl_sausages', 'iv_cl_pots', 'iv_cl_lantern'], 'sconce': 0.3, 'tableP': 0.95, 'topP': 0.7, 'shelfP': 0.7, 'floorP': 0.6, 'hangP': 0.15, 'growth': 0.08, 'webs': 0.15},
    'hall': {'table': ['iv_tt_meal', 'iv_tt_books', 'iv_tt_drinks'], 'top': ['iv_ts_candle', 'iv_ts_lantern'], 'shelf': ['iv_sh_books', 'iv_sh_plates', 'iv_sh_jars'],
             'floor': ['iv_fl_jars', 'iv_fl_books'], 'hang': ['iv_cl_lantern', 'iv_cl_chandelier'], 'sconce': 0.3, 'tableP': 0.95, 'topP': 0.7, 'shelfP': 0.65, 'floorP': 0.5, 'hangP': 0.1, 'growth': 0.05, 'webs': 0.1},
    'workshop': {'table': ['iv_tt_smith'], 'top': ['iv_ts_bottles', 'iv_ts_candle'], 'shelf': ['iv_sh_tools', 'iv_sh_jars', 'iv_sh_tools'], 'floor': ['iv_fl_jars', 'iv_fl_baskets'],
                 'hang': ['iv_cl_lantern', 'iv_cl_pots'], 'sconce': 0.1, 'tableP': 0.95, 'topP': 0.6, 'shelfP': 0.7, 'floorP': 0.6, 'hangP': 0.12, 'growth': 0.1, 'webs': 0.5, 'dark': 0.25},
    'storehouse': {'table': ['iv_tt_store'], 'top': ['iv_ts_candle', 'iv_ts_bottles'], 'shelf': ['iv_sh_jars', 'iv_sh_food', 'iv_sh_jars'], 'floor': ['iv_fl_jars', 'iv_fl_baskets', 'iv_fl_barrel_open'],
                   'hang': ['iv_cl_sausages', 'iv_cl_herbs', 'iv_cl_lantern'], 'sconce': 0.1, 'tableP': 0.95, 'topP': 0.7, 'shelfP': 0.8, 'floorP': 0.7, 'hangP': 0.15, 'growth': 0.25, 'webs': 0.8, 'dark': 0.45},
    'shrine': {'table': ['iv_tt_books'], 'top': ['iv_ts_candle'], 'shelf': ['iv_sh_books'], 'floor': ['iv_fl_books', 'iv_fl_jars'], 'hang': ['iv_cl_lantern'],
               'sconce': 0.5, 'tableP': 0.95, 'topP': 0.7, 'shelfP': 0.5, 'floorP': 0.5, 'hangP': 0.05, 'growth': 0.2, 'webs': 0.3, 'dark': 0.2},
    'crypt': {'table': ['iv_tt_crypt'], 'top': ['iv_ts_candle'], 'shelf': ['iv_sh_books', 'iv_sh_jars'], 'floor': ['iv_fl_skulls', 'iv_fl_jars', 'glow_mush', 'iv_fl_moss'],
              'hang': ['iv_cl_lantern'], 'sconce': 0.4, 'tableP': 0.95, 'topP': 0.8, 'shelfP': 0.5, 'floorP': 0.7, 'hangP': 0.04, 'growth': 0.85, 'webs': 1.0, 'fungus': 0.35, 'dark': 0.55, 'floorMoss': 0.3},
    'alchemy': {'table': ['iv_tt_alchemy', 'iv_tt_books'], 'top': ['iv_ts_bottles', 'iv_ts_candle'], 'shelf': ['iv_sh_potions', 'iv_sh_jars', 'iv_sh_potions'],
                'floor': ['iv_fl_jars', 'glow_mush', 'iv_fl_baskets'], 'hang': ['iv_cl_herbs', 'iv_cl_herbs', 'iv_cl_lantern'], 'sconce': 0.2, 'tableP': 0.95, 'topP': 0.7, 'shelfP': 0.8,
                'floorP': 0.65, 'hangP': 0.25, 'growth': 0.35, 'webs': 0.4, 'fungus': 0.2, 'dark': 0.2},
    'mage': {'table': ['iv_tt_mage', 'iv_tt_books'], 'top': ['iv_ts_candle', 'iv_ts_lantern'], 'shelf': ['iv_sh_books', 'iv_sh_crystals', 'iv_sh_potions', 'iv_sh_books'],
             'floor': ['iv_fl_books', 'glow_crystals', 'iv_fl_jars'], 'hang': ['iv_cl_lantern'], 'sconce': 0.3, 'tableP': 0.95, 'topP': 0.7, 'shelfP': 0.8, 'floorP': 0.65,
             'hangP': 0.05, 'growth': 0.25, 'webs': 0.4, 'fungus': 0.15, 'dark': 0.35},
    'house': {'table': ['iv_tt_meal', 'iv_tt_kitchen', 'iv_tt_drinks'], 'top': ['iv_ts_candle', 'iv_ts_bottles'], 'shelf': ['iv_sh_jars', 'iv_sh_plates', 'iv_sh_food', 'iv_sh_books'],
              'floor': ['iv_fl_baskets', 'iv_fl_jars', 'iv_fl_books'], 'hang': ['iv_cl_herbs', 'iv_cl_sausages', 'iv_cl_pots'], 'sconce': 0.15, 'tableP': 0.95, 'topP': 0.6, 'shelfP': 0.65,
              'floorP': 0.55, 'hangP': 0.15, 'growth': 0.06, 'webs': 0.1},
}
DRESS['tavern_small'] = DRESS['tavern']; DRESS['hall_small'] = DRESS['hall']; DRESS['house_l'] = DRESS['house']
# each people's leaning: how green their old walls go, the colour their glowcaps and crystals glow, things they keep more of
PEOPLES = {
    'human': {'green': 1.0, 'glow': 'green'}, 'elf': {'green': 1.4, 'glow': 'blue', 'more': {'shelf': ['iv_sh_books', 'iv_sh_crystals']}},
    'dwarf': {'green': 0.6, 'glow': 'blue', 'more': {'table': ['iv_tt_smith', 'iv_tt_drinks'], 'floor': ['glow_crystals']}},
    'halfling': {'green': 1.2, 'glow': 'green', 'more': {'table': ['iv_tt_meal', 'iv_tt_kitchen'], 'shelf': ['iv_sh_food', 'iv_sh_jars'], 'hang': ['iv_cl_sausages', 'iv_cl_herbs']}},
    'gnome': {'green': 0.9, 'glow': 'violet', 'more': {'shelf': ['iv_sh_crystals', 'iv_sh_tools'], 'floor': ['glow_crystals']}},
    'goliath': {'green': 0.6, 'glow': 'blue', 'more': {'table': ['iv_tt_drinks'], 'floor': ['iv_fl_skulls']}},
    'plumed': {'green': 0.8, 'glow': 'violet', 'more': {'floor': ['iv_fl_baskets']}},
    'leafkin': {'green': 2.4, 'glow': 'green', 'more': {'floor': ['glow_mush', 'iv_fl_moss'], 'hang': ['iv_cl_herbs']}},
    'vulpin': {'green': 1.0, 'glow': 'violet', 'more': {'shelf': ['iv_sh_books']}},
    'simian': {'green': 1.3, 'glow': 'green', 'more': {'floor': ['iv_fl_baskets', 'iv_fl_barrel_open']}},
    'frogkin': {'green': 2.6, 'glow': 'green', 'more': {'floor': ['glow_mush', 'iv_fl_moss'], 'shelf': ['iv_sh_potions']}},
    'finfolk': {'green': 1.6, 'glow': 'blue', 'more': {'floor': ['glow_crystals']}},
    'automaton': {'green': 0.3, 'glow': 'blue', 'more': {'shelf': ['iv_sh_tools'], 'table': ['iv_tt_smith']}},
}


# galleries: a deck along the back wall a floor up (its rows deep), the walls raised to h, a stair along a side wall (three steps
# up from the hall to the deck, in the cells in front of it: only where those cells hold nothing, or only the small things
# listed in clear); on the deck against the back wall the pieces of upper (a letter a cell, as the floor's; '.' left open);
# its edge railed (a rail with the people's banner every few cells)
GALLERIES = {
    'tavern': {'rows': 2, 'h': 6, 'minW': 9, 'minD': 7, 'clear': 'qpjRXQYeagwlfK', 'upper': 'RKXT.QRT.KXRTY', 'banner': 3},
    'tavern_small': {'rows': 2, 'h': 6, 'minW': 9, 'minD': 7, 'clear': 'qpjRXQYeagwlfK', 'upper': 'RXT.KQ.TR', 'banner': 3},
    'hall': {'rows': 2, 'h': 6, 'minW': 9, 'minD': 7, 'clear': 'qpjRXQYeagwlfkK', 'upper': 'D.TpRDT.D', 'banner': 2},
}


# the walls' blocks as they age (some of an old room's lower courses, by how grown over it is)
AGE = {'stone_bricks': ['mossy_stone_bricks', 'cracked_stone_bricks', 'mossy_stone_bricks'], 'cobblestone': ['mossy_cobblestone']}


# ------------------------------------------------------------------ writing it
def put_block(bj, bkeys, key, base, upd, names):
    if key in bkeys and not bkeys[key].get(OWN): raise SystemExit("interiors.py: %s is someone else's block already" % key)
    b = copy.deepcopy(bkeys[base])
    for k in ('id', 'settle', 'settleProp', 'restsOn', 'lightColor', 'light', 'furniture', 'seat', 'table', 'lowpolyHead', 'lowpolyItem', 'shapeKind', 'container'):
        b.pop(k, None)
    for k, v in upd.items():
        if v is None: b.pop(k, None)
        else: b[k] = v
    b['key'] = key; b[OWN] = True
    b.setdefault('light', 0); b.setdefault('lightAtt', 0); b.setdefault('tier', 0)
    if key in bkeys: b['id'] = bkeys[key]['id']; bj['blocks'][b['id']] = b
    else: b['id'] = len(bj['blocks']); bj['blocks'].append(b)
    bkeys[key] = b
    faces = bj['faces']
    while len(faces) <= b['id']: faces.append([0] * 6)
    if b.get('tex') not in names: raise SystemExit('interiors.py: %s: no tile %s' % (key, b.get('tex')))
    faces[b['id']] = [names[b['tex']]] * 6


def build():
    out = {}
    for name, (fn, budget, flags) in kit().items():
        if flags.get('wall') or flags.get('ceiling') or flags.get('rail'): flags['hangs'] = True   # (hung: not standing on the floor)
        ops = fn()
        lo, hi = KIT.bounds(ops)
        out[name] = {'ops': ops, 'budget': budget, 'lo': r3([min(-0.5, lo[0]), min(-0.5, lo[1]), min(-0.5, lo[2])]), 'hi': r3([max(0.5, hi[0]), max(0.5, hi[1]), max(0.5, hi[2])]),
                     'box': [r3(lo), r3(hi)], 'flags': dict(flags)}
        if flags.get('hangs'): out[name]['wall'] = True
    return out


def main(d):
    d = pathlib.Path(d)
    names = json.loads((d / 'tiles.json').read_text())['names']
    for k, v in PAINTS.items():
        if 'tile' in v and v['tile'] not in names: raise SystemExit('interiors.py: the paint %s wants the tile %s' % (k, v['tile']))
    bj = json.loads((d / 'blocks.json').read_text()); items = json.loads((d / 'items.json').read_text())
    bkeys = {b['key']: b for b in bj['blocks'] if isinstance(b, dict)}
    if 'sv_table' not in bkeys: raise SystemExit('interiors.py: run tools/port/settlements.py first (the settlements\' kit)')
    props = build()
    sj = json.loads((d / 'shapes.json').read_text())
    made = []
    for name, p in props.items():
        f = p['flags']
        upd = {'name': NAMES.get(name, name), 'render': 6, 'solid': f.get('solid', True), 'opaque': False, 'facingModel': True, 'tex': 'spruce_planks', 'drop': None,
               'hardness': 0.8, 'tool': 'axe', 'sound': 'wood', 'lowpoly': name, 'shape': name + '_box', 'settleProp': True, 'interiorClutter': True}
        if f.get('light'):
            upd['light'] = f['light']; upd['lightColor'] = GLOWS[f['glow']][1] if f.get('glow') else LIGHT_WARM
        if f.get('rests'): upd['restsOn'] = True
        if f.get('hangs'): upd['hungPiece'] = True   # (on a wall or from a beam: the way under or beside it stays open)
        put_block(bj, bkeys, name, 'sv_table', upd, names)
        sj['shapes'][name + '_box'] = KIT_shape(p)
        made.append(name)
    for k in made:
        it = items.get(k, {})
        if it and not it.get(OWN): raise SystemExit("interiors.py: %s is someone else's item already" % k)
        items[k] = {'key': k, 'name': bkeys[k]['name'], 'maxStack': 64, 'icon': 'block:' + k, 'block': k, 'hidden': True, OWN: True}
    for a, L in AGE.items():
        for k in [a] + L:
            if k not in bkeys: raise SystemExit('interiors.py: the walls age to %s, which is no block' % k)
    for kind, D in DRESS.items():
        for role in ('table', 'top', 'shelf', 'floor', 'hang'):
            for k in D[role]:
                if k not in props and k not in ('glow_mush', 'glow_crystals'): raise SystemExit('interiors.py: %s dresses with %s, which is no piece' % (kind, k))
    (d / 'space' / 'interiors.json').write_text(json.dumps({
        '_doc': "How the settlements' rooms are dressed with the small things (tools/port/interiors.py; gen/settlements.cpp dressRoom): by kind of room its "
                "tables' things, its wall shelves, its corners, what hangs from its beams, how much its walls have grown over and its webs; each people's "
                "leaning (how green, what colour their glowcaps and crystals glow, what they keep more of). glow_mush / glow_crystals: the people's colour.",
        'version': 1, 'kinds': DRESS, 'peoples': PEOPLES, 'glows': {g: v[1] for g, v in GLOWS.items()}, 'age': AGE, 'galleries': GALLERIES}, indent=1) + '\n')
    pj = {name: {k: v for k, v in p.items() if k not in ('box', 'flags')} for name, p in props.items()}
    for v in pj.values():   # (each its own paints only: a prop's picture holds so many patches)
        used = {o[k] for o in v['ops'] for k in ('p', 't', 'f', 'e') if isinstance(o.get(k), str)}
        miss = used - set(PAINTS)
        if miss: raise SystemExit('interiors.py: no paint %s' % sorted(miss))
        v['paints'] = {k: PAINTS[k] for k in sorted(used)}
    (d / 'space' / 'props_interior.json').write_text(json.dumps({
        '_doc': "The rooms' small things as low-poly props (assets/prop_data.h; tools/port/interiors.py): each a list of the low-poly kit's shapes painted "
                "from the DokuQuest Base pack's pictures.", 'props': pj}, indent=0, ensure_ascii=False) + '\n')
    (d / 'shapes.json').write_text(json.dumps(sj, indent=1))
    (d / 'blocks.json').write_text(json.dumps(bj, separators=(',', ':'), ensure_ascii=False))
    (d / 'items.json').write_text(json.dumps(items, separators=(',', ':'), ensure_ascii=False))
    print('interiors: %d props (%d blocks), %d kinds of room, %d peoples' % (len(props), len(made), len(DRESS), len(PEOPLES)))


def KIT_shape(p):   # its box for standing on and picking (the settlements' rule)
    import settlements as S
    return S.shape_box(p)


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
