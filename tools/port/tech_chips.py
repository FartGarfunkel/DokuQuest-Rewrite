#!/usr/bin/env python3
"""tools/port/tech_chips.py — the suit's active tech as items (sim/tech.h): six tech chips, fitted in the tablet's Tech tab
(head, body or legs), made at the ship's fabricator once the hull is mended and sold at the waystation's terminal. Their
pictures are painted here in the DokuQuest Base pack's hand: the chip's steel case from the pack's iron ingot (its own
ramp, outline and glints), gold contacts from its gold ingot, and a lens of the pack's gem in the tech's colour with a
small mark of what it does. Idempotent; run it alone on data/ (then ninja copies data/ next to the game).

  python3 tools/port/tech_chips.py [data]"""
import json, pathlib, sys
from PIL import Image

# key, name, slot, the pack picture its lens is painted from, the mark, recipe, price, what it does
CHIPS = [
 ('tech_scanner', 'Scanner Tech', 'head', 'diamond', 'rings',
  {'shape': ['CRC', 'GLG', 'CRC'], 'key': {'C': 'copper_ingot', 'R': 'redstone', 'G': 'gold_ingot', 'L': 'circuit_board'}}, 30,
  'Head tech. Its button sends out a pulse: the richest ore within 20 blocks, and how many creatures are near.'),
 ('tech_dash', 'Dash Tech', 'body', 'lapis_lazuli', 'arrow',
  {'shape': ['IRI', 'FLF', 'IRI'], 'key': {'I': 'iron_ingot', 'R': 'redstone', 'F': 'feather', 'L': 'circuit_board'}}, 36,
  'Body tech, on the dodge button: a burst of speed the way you are moving, on the ground or in the air.'),
 ('tech_tumble', 'Tumble Tech', 'body', 'emerald', 'swirl',
  {'shape': ['LIL', 'SCS', 'LIL'], 'key': {'L': 'leather', 'I': 'iron_ingot', 'S': 'slime_ball', 'C': 'circuit_board'}}, 28,
  'Body tech, on the dodge button: your roll made better (40% cheaper, half as long again untouchable).'),
 ('tech_jet_boost', 'Jet Boost Tech', 'body', 'blaze_powder', 'flame',
  {'shape': ['IBI', 'BCB', 'IGI'], 'key': {'I': 'iron_ingot', 'B': 'magma_cream', 'C': 'logic_core', 'G': 'gold_ingot'}}, 52,
  'Body tech, on the dodge button: with a jetpack on, a hard burst up and ahead from its fuel.'),
 ('tech_double_jump', 'Double Jump Tech', 'legs', 'amethyst_shard', 'chevrons',
  {'shape': ['ISI', 'FCF', 'ISI'], 'key': {'I': 'iron_ingot', 'S': 'slime_ball', 'F': 'feather', 'C': 'circuit_board'}}, 44,
  'Legs tech: one more jump in the air (the jump button again while you are airborne).'),
 ('tech_leap_jets', 'Leap Jets Tech', 'legs', 'echo_shard', 'leap',
  {'shape': ['IFI', 'MCM', 'IFI'], 'key': {'I': 'iron_ingot', 'F': 'feather', 'M': 'magma_cream', 'C': 'logic_core'}}, 48,
  'Legs tech: with a jetpack on, jump again just after you leave the ground and its jets throw you into a long, low leap ahead.'),
]

BASE = 'resourcepacks/DokuQuest Base/assets/minecraft/textures/item'

def ramp(path, n=6):
    """the pack picture's own colours, darkest to lightest (n of them, spread across what it uses)"""
    im = Image.open(path).convert('RGBA')
    cols = {}
    for c in (im.get_flattened_data() if hasattr(im, "get_flattened_data") else im.getdata()):
        if c[3] > 200: cols[c[:3]] = cols.get(c[:3], 0) + 1
    lum = lambda c: c[0] * 0.299 + c[1] * 0.587 + c[2] * 0.114
    cs = sorted(cols, key=lum)
    if len(cs) <= n: return cs
    return [cs[round(i * (len(cs) - 1) / (n - 1))] for i in range(n)]

def paint(d, key, gem, mark):
    iron = ramp(d / BASE / 'iron_ingot.png', 6)
    gold = ramp(d / BASE / 'gold_ingot.png', 5)
    gemr = ramp(d / BASE / (gem + '.png'), 5)
    W = 32
    im = Image.new('RGBA', (W, W), (0, 0, 0, 0))
    px = im.load()
    def put(x, y, c, a=255):
        if 0 <= x < W and 0 <= y < W: px[x, y] = (c[0], c[1], c[2], a)
    # the case: a rounded slab from (6,4) to (25,25), lit from the top left, a dark outline all round (the pack's)
    x0, y0, x1, y1 = 6, 4, 25, 24
    def inside(x, y):
        if x < x0 or x > x1 or y < y0 or y > y1: return False
        for cx, cy in ((x0, y0), (x1, y0), (x0, y1), (x1, y1)):   # the corners cut round
            if abs(x - cx) + abs(y - cy) < 3: return False
        return True
    for y in range(W):
        for x in range(W):
            if not inside(x, y): continue
            edge = not (inside(x - 1, y) and inside(x + 1, y) and inside(x, y - 1) and inside(x, y + 1))
            if edge: put(x, y, iron[0]); continue
            # a bevel: the rim one in lit or shaded by where it faces; the face a gentle ramp top-left to bottom-right
            rim = not (inside(x - 2, y) and inside(x + 2, y) and inside(x, y - 2) and inside(x, y + 2))
            t = (x - x0) / (x1 - x0) * 0.45 + (y - y0) / (y1 - y0) * 0.55
            if rim:
                lit = (not inside(x - 2, y)) or (not inside(x, y - 2))
                put(x, y, iron[5] if lit else iron[1])
            else:
                put(x, y, iron[4] if t < 0.3 else iron[3] if t < 0.72 else iron[2])
    # the pack's glints: a few lighter texels on the top edge, a dark seam under the lens
    for x in range(x0 + 3, x0 + 8): put(x, y0 + 2, iron[5])
    put(x1 - 3, y1 - 2, iron[1]); put(x1 - 4, y1 - 2, iron[1])
    # the contacts at the bottom: gold teeth out of the case
    for i in range(5):
        x = x0 + 4 + i * 3
        for y in (y1 + 1, y1 + 2):
            put(x, y, gold[3] if y == y1 + 1 else gold[1]); put(x + 1, y, gold[2] if y == y1 + 1 else gold[0])
        put(x, y1 + 3, iron[0]); put(x + 1, y1 + 3, iron[0])
    # the lens: a cut stone of the gem in a dark bezel, its glint top-left
    cx, cy, r = 15.5, 10.5, 4.7
    for y in range(W):
        for x in range(W):
            dx, dy = x - cx, y - cy
            dd = (dx * dx + dy * dy) ** 0.5
            if dd <= r + 0.9 and dd > r - 0.2: put(x, y, iron[0])
            elif dd <= r - 0.2:
                s = (dx * -0.6 + dy * -0.8) / r   # toward the light
                put(x, y, gemr[4] if s > 0.55 else gemr[3] if s > 0.05 else gemr[2] if s > -0.5 else gemr[1])
    put(13, 8, (255, 255, 255)); put(14, 8, gemr[4]); put(13, 9, gemr[4])
    # the mark, in the case's dark ink below the lens (what the tech does)
    ink = gemr[0]
    M = {
        'rings':    [(12, 20), (13, 21), (14, 21), (15, 21), (16, 21), (17, 21), (18, 20), (14, 19), (15, 19), (16, 19)],
        'arrow':    [(11, 20), (12, 20), (13, 20), (14, 20), (15, 20), (16, 20), (17, 20), (16, 19), (16, 21), (15, 18), (15, 22), (19, 20), (18, 19), (18, 21)],
        'swirl':    [(13, 19), (14, 18), (15, 18), (16, 18), (17, 19), (18, 20), (17, 21), (16, 22), (15, 22), (14, 21), (14, 20), (15, 20)],
        'flame':    [(15, 18), (14, 19), (16, 19), (14, 20), (16, 20), (13, 21), (17, 21), (14, 22), (15, 22), (16, 22), (15, 20)],
        'chevrons': [(12, 20), (13, 19), (14, 18), (15, 19), (16, 20), (12, 22), (13, 21), (14, 20), (15, 21), (16, 22)],
        'leap':     [(11, 22), (11, 21), (12, 20), (13, 19), (14, 18), (15, 18), (16, 18), (17, 19), (18, 20), (19, 21), (19, 22), (18, 22), (20, 21)],
    }
    # (a mark of its own: a list of texels, as tools/port/space_flight.py's pack tech give)
    for x, y in (M[mark] if isinstance(mark, str) else mark): put(x + 1 if mark in ("rings", "chevrons") else x, y + 1, ink)
    out = d / 'textures/item' / (key + '.png')
    out.parent.mkdir(parents=True, exist_ok=True)
    im.save(out)

def main(d):
    d = pathlib.Path(d)
    items = json.loads((d / 'items.json').read_text())
    for key, name, slot, gem, mark, rec, price, desc in CHIPS:
        paint(d, key, gem, mark)
        items[key] = {'key': key, 'name': name, 'maxStack': 1, 'icon': key, 'rarity': 'rare', 'tech': {'slot': slot, 'key': key[5:]}, 'desc': desc}
    (d / 'items.json').write_text(json.dumps(items, separators=(',', ':'), ensure_ascii=False))
    rj = json.loads((d / 'recipes.json').read_text()); rs = rj['recipes']
    rs[:] = [r for r in rs if not (isinstance(r, dict) and r.get('techChip'))]
    idx = max(r.get('idx', 0) for r in rs if isinstance(r, dict)) + 1
    for key, _, _, _, _, rec, _, _ in CHIPS:
        r = {'out': key, 'n': 1, 'h': 3, 'w': 3, 'idx': idx, 'techChip': True, 'fabricator': True, 'shipLevel': 3, 'group': 'armor'}; r.update(rec); idx += 1; rs.append(r)
    (d / 'recipes.json').write_text(json.dumps(rj, separators=(',', ':'), ensure_ascii=False))
    st = json.loads((d / 'space/station.json').read_text())
    sells = st['terminal']['sells']
    sells[:] = [s for s in sells if not s.get('item', '').startswith('tech_')]
    for key, _, _, _, _, _, price, _ in CHIPS: sells.append({'item': key, 'n': 1, 'price': price})
    (d / 'space/station.json').write_text(json.dumps(st, indent=1, ensure_ascii=False))
    # the pictures made known to the game (as tools/port/space_faces.py does)
    tj = json.loads((d / 'tiles.json').read_text()); pm = json.loads((d / 'packmap.json').read_text())
    names, files = tj['names'], tj['files']
    tj['res'] += [32] * max(0, tj['count'] - len(tj['res']))
    entry = {e[0]: i for i, e in enumerate(pm)}
    for key, *_ in CHIPS:
        rel = 'textures/item/%s.png' % key
        if key not in names: names[key] = tj['count']; files.append(rel); tj['res'].append(32); tj['count'] += 1
        e = [key, [key], [key]]
        if key in entry: pm[entry[key]] = e
        else: entry[key] = len(pm); pm.append(e)
    (d / 'tiles.json').write_text(json.dumps(tj, separators=(',', ':'), ensure_ascii=False))
    (d / 'packmap.json').write_text(json.dumps(pm, separators=(',', ':'), ensure_ascii=False))
    print('tech_chips: %d chips' % len(CHIPS))

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
