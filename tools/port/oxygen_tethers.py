#!/usr/bin/env python3
"""tools/port/oxygen_tethers.py — air off the home world (sim/air_lines.h; the owner, 2026-12-01: worlds that aren't green
like home need the suit's air, which grows with bigger tanks and tech; by your ship you're tethered; a base's oxygenator and a
line of tether posts carry air out across the land). Adds:

  blocks  tether_post      a cheap post with a light on top: posts link to each other and to an air source up to 16 blocks
                           apart and carry its air down the line; within 8 blocks of a linked post you're on the line
          oxygenator       a base machine, dark until it has redstone power (a lamp's pairing: "rs": "lamp", "lampOn"),
          oxygenator_on    running: an air source for the posts, and it keeps a sealed room's air good ("lifeSupport")
  items   the two blocks; three oxygen tanks for the suit's sockets (more seconds of air in the helmet's tank), and two
          head tech chips (sim/tech.h): the Rebreather (the tank's air lasts longer) and Emergency Air (a reserve)
  recipes at the ship's fabricator, from each world's materials along the repairs' path (home: the post, the first tank;
          the Moon: the oxygenator, the large tank, the Rebreather; Rust: the pressure tank, Emergency Air)

The pictures are painted here in the DokuQuest Base pack's hand: each tank's steel from the pack's (or the game's own) ingot
of its metal, its ramp, outline and glints; the chips' cases as the tech chips' (tools/port/tech_chips.py), from the pack's
iron and gold, a lens of the pack's gem. The posts and the oxygenator are low-poly props (assets/prop_air.cpp) painted from
the pack's blocks. Idempotent: run it alone on data/ (then ninja copies data/ next to the game).

  python3 tools/port/oxygen_tethers.py [data]"""
import json, pathlib, sys
from PIL import Image

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from tech_chips import ramp as pack_ramp


def ramp(path, n):
    """the pack picture's own colours, darkest to lightest, n of them (a picture with fewer: its own spread over n)"""
    cs = pack_ramp(path, n)
    return [cs[round(i * (len(cs) - 1) / (n - 1))] for i in range(n)] if len(cs) < n else cs

PACK = 'resourcepacks/DokuQuest Base/assets/minecraft/textures'
W = 32

# key, name, seconds, the metal its body is painted from (pack or the game's own picture), its bands', recipe, ship level
TANKS = [
 ('mod_o2_tank', 'Oxygen Tank', 60, 'item/iron_ingot', 'item/copper_ingot',
  {'shape': ['ICI', 'IBI', 'ICI'], 'key': {'I': 'iron_ingot', 'C': 'copper_ingot', 'B': 'glass_bottle'}}, 3),
 ('mod_o2_tank_large', 'Large Oxygen Tank', 120, 'item/moonsilver_ingot', 'item/iron_ingot',
  {'shape': ['MIM', 'MTM', 'MIM'], 'key': {'M': 'moonsilver_ingot', 'I': 'iron_ingot', 'T': 'mod_o2_tank'}}, 4),
 ('mod_o2_tank_hp', 'Pressure Oxygen Tank', 180, 'item/sunbrass_ingot', 'item/ferrospar_ingot',
  {'shape': ['SFS', 'FTF', 'SFS'], 'key': {'S': 'sunbrass_ingot', 'F': 'ferrospar_ingot', 'T': 'mod_o2_tank_large'}}, 5),
]
# key, name, the gem its lens is from, its mark, recipe, ship level, what it does
CHIPS = [
 ('tech_rebreather', 'Rebreather Tech', 'item/diamond', 'bubbles',
  {'shape': ['GCG', 'BLB', 'GCG'], 'key': {'G': 'moon_garnet', 'C': 'copper_ingot', 'B': 'glass_bottle', 'L': 'circuit_board'}}, 4,
  "Head tech: the suit breathes your air again, so the helmet's tank lasts nearly half as long again (30% less used)."),
 ('tech_emergency_air', 'Emergency Air Tech', 'item/emerald', 'plus',
  {'shape': ['FAF', 'ALA', 'FAF'], 'key': {'F': 'ferrospar_ingot', 'A': 'air_canister', 'L': 'logic_core'}}, 5,
  "Head tech: a 45-second reserve of air. It opens by itself when the tank runs dry, or with the tech's button; good air "
  "or the air line fills it again."),
]


def pic(d, rel):
    for p in (d / PACK / (rel + '.png'), d / 'textures' / (rel + '.png')):
        if p.exists(): return p
    raise SystemExit('oxygen_tethers: no picture ' + rel)


def paint_tank(d, key, body, band, big):
    """an upright oxygen bottle: a round-shouldered steel body lit from the left (the metal's own ramp across it), two bands
    of the second metal, a valve and its hand wheel on top, a small gauge with a white face, the pack's dark outline"""
    B = ramp(pic(d, body), 6); C = ramp(pic(d, band), 5); I = ramp(pic(d, 'item/iron_ingot'), 6)
    im = Image.new('RGBA', (W, W), (0, 0, 0, 0)); px = im.load()
    def put(x, y, c):
        if 0 <= x < W and 0 <= y < W: px[x, y] = (c[0], c[1], c[2], 255)
    x0, x1 = (9, 22) if big else (10, 21)
    top, bot = 8, 28
    def inside(x, y):
        if x < x0 or x > x1 or y < top or y > bot: return False
        # round shoulders and foot: the corners cut away
        for cy, sh in ((top, 3), (bot, 2)):
            dy = abs(y - cy)
            if dy < sh:
                cut = sh - dy
                if x < x0 + cut or x > x1 - cut: return False
        return True
    for y in range(W):
        for x in range(W):
            if not inside(x, y): continue
            edge = not (inside(x - 1, y) and inside(x + 1, y) and inside(x, y - 1) and inside(x, y + 1))
            if edge: put(x, y, B[0]); continue
            t = (x - x0) / (x1 - x0)   # across the round body: lit from the left, the shade on the right
            put(x, y, B[5] if t < 0.18 else B[4] if t < 0.4 else B[3] if t < 0.68 else B[2] if t < 0.86 else B[1])
    # the bands
    for by in ((13, 14), (23, 24)):
        for y in by:
            for x in range(x0, x1 + 1):
                if inside(x, y) and inside(x - 1, y) and inside(x + 1, y):
                    t = (x - x0) / (x1 - x0)
                    put(x, y, C[4] if t < 0.3 else C[3] if t < 0.65 else C[1])
    # glints down the lit side
    for y in range(top + 3, bot - 3, 4): put(x0 + 2, y, B[5])
    # the valve: a neck, the body of the valve, its wheel across
    cx = (x0 + x1) // 2
    for y in range(4, top):
        for x in (cx, cx + 1): put(x, y, I[3] if x == cx else I[2])
    for x in range(cx - 3, cx + 5): put(x, 5, I[4] if x < cx + 1 else I[2])
    put(cx - 4, 5, I[0]); put(cx + 5, 5, I[0])
    for x in range(cx - 3, cx + 5): put(x, 4, I[0]); put(x, 6, I[1])
    # the gauge: a white face in a dark ring, its needle
    gx, gy = cx - 1, 18
    for y in range(gy - 2, gy + 3):
        for x in range(gx - 2, gx + 3):
            r = abs(x - gx) + abs(y - gy)
            if r <= 3: put(x, y, I[0] if r >= 3 or (abs(x - gx) == 2 and abs(y - gy) == 2) else (236, 238, 242))
    put(gx, gy, B[0]); put(gx + 1, gy - 1, (200, 60, 50))
    out = d / 'textures/item' / (key + '.png'); out.parent.mkdir(parents=True, exist_ok=True); im.save(out)


def paint_chip(d, key, gem, mark):
    """a head tech chip, as tools/port/tech_chips.py paints them: a bevelled steel case from the pack's iron ingot, gold
    contacts from its gold ingot, a lens of the pack's gem; a mark of what it does under it"""
    iron = ramp(pic(d, 'item/iron_ingot'), 6); gold = ramp(pic(d, 'item/gold_ingot'), 5); gemr = ramp(pic(d, gem), 5)
    im = Image.new('RGBA', (W, W), (0, 0, 0, 0)); px = im.load()
    def put(x, y, c):
        if 0 <= x < W and 0 <= y < W: px[x, y] = (c[0], c[1], c[2], 255)
    x0, y0, x1, y1 = 6, 4, 25, 24
    def inside(x, y):
        if x < x0 or x > x1 or y < y0 or y > y1: return False
        for cx, cy in ((x0, y0), (x1, y0), (x0, y1), (x1, y1)):
            if abs(x - cx) + abs(y - cy) < 3: return False
        return True
    for y in range(W):
        for x in range(W):
            if not inside(x, y): continue
            edge = not (inside(x - 1, y) and inside(x + 1, y) and inside(x, y - 1) and inside(x, y + 1))
            if edge: put(x, y, iron[0]); continue
            rim = not (inside(x - 2, y) and inside(x + 2, y) and inside(x, y - 2) and inside(x, y + 2))
            t = (x - x0) / (x1 - x0) * 0.45 + (y - y0) / (y1 - y0) * 0.55
            if rim: put(x, y, iron[5] if ((not inside(x - 2, y)) or (not inside(x, y - 2))) else iron[1])
            else: put(x, y, iron[4] if t < 0.3 else iron[3] if t < 0.72 else iron[2])
    for x in range(x0 + 3, x0 + 8): put(x, y0 + 2, iron[5])
    put(x1 - 3, y1 - 2, iron[1]); put(x1 - 4, y1 - 2, iron[1])
    for i in range(5):
        x = x0 + 4 + i * 3
        for y in (y1 + 1, y1 + 2):
            put(x, y, gold[3] if y == y1 + 1 else gold[1]); put(x + 1, y, gold[2] if y == y1 + 1 else gold[0])
        put(x, y1 + 3, iron[0]); put(x + 1, y1 + 3, iron[0])
    cx, cy, r = 15.5, 10.5, 4.7
    for y in range(W):
        for x in range(W):
            dx, dy = x - cx, y - cy
            dd = (dx * dx + dy * dy) ** 0.5
            if r - 0.2 < dd <= r + 0.9: put(x, y, iron[0])
            elif dd <= r - 0.2:
                s = (dx * -0.6 + dy * -0.8) / r
                put(x, y, gemr[4] if s > 0.55 else gemr[3] if s > 0.05 else gemr[2] if s > -0.5 else gemr[1])
    put(13, 8, (255, 255, 255)); put(14, 8, gemr[4]); put(13, 9, gemr[4])
    ink = gemr[0]
    M = {'bubbles': [(12, 21), (13, 20), (13, 22), (14, 21), (16, 19), (17, 18), (17, 20), (18, 19), (19, 21), (20, 20), (20, 22), (21, 21)],
         'plus': [(15, 18), (16, 18), (15, 19), (16, 19), (13, 20), (14, 20), (15, 20), (16, 20), (17, 20), (18, 20), (15, 21), (16, 21), (15, 22), (16, 22)]}
    for x, y in M[mark]: put(x, y, ink)
    out = d / 'textures/item' / (key + '.png'); out.parent.mkdir(parents=True, exist_ok=True); im.save(out)


def add_block(bj, base_key, b):
    keys = {x['key']: x for x in bj['blocks'] if isinstance(x, dict)}
    if b['key'] in keys: b['id'] = keys[b['key']]['id']; bj['blocks'][b['id']] = b
    else:
        b['id'] = len(bj['blocks']); bj['blocks'].append(b)
        while len(bj['faces']) < b['id']: bj['faces'].append([0] * 6)
        bj['faces'].append([0] * 6)
    return b['id']


def main(d):
    d = pathlib.Path(d)
    for key, _, _, body, band, _, _ in TANKS: paint_tank(d, key, body, band, key != 'mod_o2_tank')
    for key, _, gem, mark, _, _, _ in CHIPS: paint_chip(d, key, gem, mark)
    tj = json.loads((d / 'tiles.json').read_text()); pm = json.loads((d / 'packmap.json').read_text())
    names, files = tj['names'], tj['files']
    tj['res'] += [32] * max(0, tj['count'] - len(tj['res']))
    entry = {e[0]: i for i, e in enumerate(pm)}
    for key in [t[0] for t in TANKS] + [c[0] for c in CHIPS]:
        rel = 'textures/item/%s.png' % key
        if key not in names: names[key] = tj['count']; files.append(rel); tj['res'].append(32); tj['count'] += 1
        e = [key, [key], [key]]
        if key in entry: pm[entry[key]] = e
        else: entry[key] = len(pm); pm.append(e)
    (d / 'tiles.json').write_text(json.dumps(tj, separators=(',', ':'), ensure_ascii=False))
    (d / 'packmap.json').write_text(json.dumps(pm, separators=(',', ':'), ensure_ascii=False))
    T = lambda k: names[k]

    # ---- the blocks (their boxes only for standing on, bumping into and picking: the props draw them)
    sp = d / 'shapes.json'; sj = json.loads(sp.read_text())
    sj['shapes']['air_post_box'] = [{'b': [6, 0, 6, 10, 15, 10], 'side': 'iron_block', 'end': 'iron_block'}]
    sj['shapes']['air_oxygenator_box'] = [{'b': [1, 0, 1, 15, 15.5, 15], 'side': 'iron_block', 'end': 'iron_block'}]
    sp.write_text(json.dumps(sj, indent=1))
    bj = json.loads((d / 'blocks.json').read_text())
    post = {'render': 6, 'solid': False, 'opaque': False, 'replaceable': False, 'hardness': 0.5, 'tool': None, 'tier': 0,
            'drop': 'tether_post', 'light': 7, 'lightAtt': 0, 'sound': 'metal', 'key': 'tether_post', 'name': 'Tether Post',
            'tex': 'iron_block', 'shape': 'air_post_box', 'airPost': True, 'lowpoly': 'tether_post',
            'lightColor': [0.56, 0.84, 1.0]}
    i = add_block(bj, 'lantern', post); bj['faces'][i] = [T('iron_block')] * 6
    for on in (False, True):
        b = {'render': 6, 'solid': True, 'opaque': False, 'replaceable': False, 'hardness': 3, 'tool': 'pickaxe', 'tier': 0,
             'drop': 'oxygenator', 'light': 8 if on else 0, 'lightAtt': 0, 'sound': 'metal', 'key': 'oxygenator_on' if on else 'oxygenator',
             'name': 'Oxygenator', 'tex': 'iron_block', 'shape': 'air_oxygenator_box', 'facingModel': True, 'rs': 'lamp', 'oxygenator': True,
             'lowpoly': 'oxygenator_on' if on else 'oxygenator'}
        if on: b.update({'airSource': True, 'lifeSupport': True, 'lightColor': [0.56, 0.84, 1.0]})
        else: b['lampOn'] = 'oxygenator_on'
        i = add_block(bj, 'life_support', b); bj['faces'][i] = [T('iron_block')] * 6
    (d / 'blocks.json').write_text(json.dumps(bj, separators=(',', ':'), ensure_ascii=False))

    # ---- the items
    items = json.loads((d / 'items.json').read_text())
    items['tether_post'] = {'key': 'tether_post', 'name': 'Tether Post', 'maxStack': 64, 'icon': 'block:tether_post', 'block': 'tether_post',
                            'desc': "Carries air across another world's land. Set one within 16 blocks of your ship's beam-down point, an "
                                    "oxygenator or another linked post: within 8 blocks of a linked post your tank holds and fills. Break one and "
                                    "the line past it is cut."}
    items['oxygenator'] = {'key': 'oxygenator', 'name': 'Oxygenator', 'maxStack': 16, 'icon': 'block:oxygenator', 'block': 'oxygenator',
                           'desc': "A base's air. Give it redstone power and it runs: tether posts within 16 blocks carry its air out, and "
                                   "a sealed room it stands in keeps good air. Use it to see how it's doing."}
    for key, name, secs, _, _, _, _ in TANKS:
        items[key] = {'key': key, 'name': name, 'maxStack': 16, 'icon': key, 'rarity': 'uncommon' if secs < 180 else 'rare',
                      'suitModule': {'tank': secs},
                      'desc': '%d seconds more air in the helmet\'s tank. Use it to fit it to the suit you wear.' % secs}
    for key, name, _, _, _, _, desc in CHIPS:
        items[key] = {'key': key, 'name': name, 'maxStack': 1, 'icon': key, 'rarity': 'rare', 'tech': {'slot': 'head', 'key': key[5:]}, 'desc': desc}
    (d / 'items.json').write_text(json.dumps(items, separators=(',', ':'), ensure_ascii=False))

    # ---- the recipes, at the ship's fabricator
    rj = json.loads((d / 'recipes.json').read_text()); rs = rj['recipes']
    rs[:] = [r for r in rs if not (isinstance(r, dict) and r.get('airLine'))]
    idx = max(r.get('idx', 0) for r in rs if isinstance(r, dict)) + 1
    def add(out, n, rec, level):
        nonlocal idx
        shape = rec['shape']
        r = {'out': out, 'n': n, 'h': len(shape), 'w': max(len(s) for s in shape), 'idx': idx, 'airLine': True, 'fabricator': True,
             'shipLevel': level, 'group': 'armor'}
        r.update(rec); rs.append(r); idx += 1
    add('tether_post', 4, {'shape': ['R', 'C', 'S'], 'key': {'R': 'redstone', 'C': 'copper_ingot', 'S': 'string'}}, 3)
    add('oxygenator', 1, {'shape': ['IGI', 'MRM', 'ICI'], 'key': {'I': 'iron_ingot', 'G': 'glass', 'M': 'moonsilver_ingot', 'R': 'rime_shard', 'C': 'copper_ingot'}}, 4)
    for key, _, _, _, _, rec, level in TANKS: add(key, 1, rec, level)
    for key, _, _, _, rec, level, _ in CHIPS: add(key, 1, rec, level)
    (d / 'recipes.json').write_text(json.dumps(rj, separators=(',', ':'), ensure_ascii=False))
    print('oxygen_tethers: the tether post, the oxygenator, %d oxygen tanks and %d tech chips' % (len(TANKS), len(CHIPS)))


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
