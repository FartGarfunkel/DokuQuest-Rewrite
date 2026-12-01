#!/usr/bin/env python3
"""tools/port/space_hull.py — blocks to build ships and bases with (docs/research/GAP_REPORT.md 3.2): hull plate (light, and
armoured), hull plate in the sixteen dye colours, hull glass (as strong as the plate), deck plate, wall panels (plain, and
with pipes), strip lights and status lamps (green, amber, red). Made at a crafting table, so a ship can be built anywhere.
Their pictures are painted here into data/textures/block (our own, 32x32); tools/port/space_faces.py makes them tiles.
Idempotent; data_patches.py runs it.

  python3 tools/port/space_hull.py [data]"""
import json, pathlib, random, sys
from PIL import Image

S = 32
COLOURS = {'white': (236, 238, 240), 'orange': (232, 128, 40), 'magenta': (190, 70, 180), 'light_blue': (90, 170, 230), 'yellow': (240, 200, 50),
           'lime': (120, 200, 50), 'pink': (236, 140, 170), 'gray': (90, 96, 104), 'light_gray': (160, 164, 170), 'cyan': (40, 150, 160),
           'purple': (120, 60, 170), 'blue': (50, 70, 170), 'brown': (110, 76, 50), 'green': (70, 110, 40), 'red': (170, 44, 40), 'black': (30, 32, 36)}

def plate(base, rng, seams=True, rivets=True, shade=0.06):
    im = Image.new('RGBA', (S, S))
    for y in range(S):
        for x in range(S):
            n = 1 + (rng.random() - 0.5) * shade
            im.putpixel((x, y), tuple(max(0, min(255, int(c * n))) for c in base) + (255,))
    dark = tuple(int(c * 0.62) for c in base) + (255,); light = tuple(min(255, int(c * 1.18)) for c in base) + (255,)
    if seams:
        for i in range(S): im.putpixel((i, 0), light); im.putpixel((0, i), light); im.putpixel((i, S - 1), dark); im.putpixel((S - 1, i), dark)
        for i in range(1, S - 1): im.putpixel((i, 15), dark); im.putpixel((i, 16), light)
    if rivets:
        for (x, y) in [(3, 3), (28, 3), (3, 12), (28, 12), (3, 19), (28, 19), (3, 28), (28, 28)]:
            im.putpixel((x, y), light); im.putpixel((x + 1, y + 1), dark)
    return im

def paint(d):
    rng = random.Random(77)
    out = {}
    out['hull_plate'] = plate((178, 182, 188), rng)
    arm = plate((104, 108, 116), rng, shade=0.1)
    for y in range(4, 28, 8):
        for x in range(2, 30): arm.putpixel((x, y), (70, 72, 78, 255))
    out['armoured_hull_plate'] = arm
    for k, c in COLOURS.items(): out['hull_plate_' + k] = plate(c, rng)
    g = Image.new('RGBA', (S, S), (0, 0, 0, 0))   # hull glass: a heavy frame, a faint blue pane
    for y in range(S):
        for x in range(S):
            frame = x < 3 or y < 3 or x > 28 or y > 28
            g.putpixel((x, y), (120, 126, 136, 255) if frame else (170, 210, 240, 70) if (x + y) % 11 else (220, 240, 255, 120))
    out['hull_glass'] = g
    dp = plate((140, 144, 150), rng, rivets=False)   # deck plate: a raised diamond tread
    for y in range(1, S - 1):
        for x in range(1, S - 1):
            if (x + 2 * y) % 8 == 0 and (2 * x - y) % 8 in (0, 1): dp.putpixel((x, y), (196, 200, 206, 255))
    out['deck_plate'] = dp
    wp = plate((206, 208, 212), rng, rivets=True, shade=0.03)
    for y in range(6, 26): wp.putpixel((6, y), (150, 154, 160, 255)); wp.putpixel((25, y), (150, 154, 160, 255))
    out['wall_panel'] = wp
    pp = plate((196, 198, 204), rng, shade=0.03)   # with pipes: two copper runs and a valve
    for x in range(1, S - 1):
        for y in (8, 9, 10): pp.putpixel((x, y), (200, 120, 60, 255) if y != 10 else (140, 80, 40, 255))
        for y in (20, 21, 22): pp.putpixel((x, y), (150, 156, 168, 255) if y != 22 else (100, 104, 114, 255))
    for y in range(5, 14):
        for x in range(14, 18): pp.putpixel((x, y), (200, 40, 40, 255))
    out['pipe_panel'] = pp
    sl = plate((60, 64, 70), rng, rivets=False)   # strip light: a bright strip in a dark housing
    for y in range(12, 20):
        for x in range(2, 30): sl.putpixel((x, y), (250, 250, 240, 255) if 13 <= y <= 18 else (200, 200, 190, 255))
    out['strip_light'] = sl
    for name, col in (('green', (80, 240, 120)), ('amber', (250, 180, 40)), ('red', (240, 60, 50))):
        st = plate((70, 74, 80), rng, rivets=False)
        for y in range(8, 24):
            for x in range(8, 24):
                r = ((x - 15.5) ** 2 + (y - 15.5) ** 2) ** 0.5
                if r < 7: st.putpixel((x, y), tuple(min(255, int(c * (1.15 - r / 14))) for c in col) + (255,))
        out['status_lamp_' + name] = st
    p = d / 'textures' / 'block'; p.mkdir(parents=True, exist_ok=True)
    for k, im in out.items(): im.save(p / (k + '.png'))
    return list(out)

BLOCK_KEYS = None
def main(d):
    d = pathlib.Path(d)
    pics = paint(d)
    bj = json.loads((d / 'blocks.json').read_text()); items = json.loads((d / 'items.json').read_text())
    bkeys = {b['key']: b for b in bj['blocks'] if isinstance(b, dict)}
    def block(key, base_key, upd):
        b = dict(bkeys[base_key]); b.update(upd); b['key'] = key
        for k in ('family', 'base', 'f6', 'furnace', 'carry'): b.pop(k, None)
        if key in bkeys: b['id'] = bkeys[key]['id']; bj['blocks'][b['id']] = b
        else:
            b['id'] = len(bj['blocks']); bj['blocks'].append(b)
            while len(bj['faces']) < b['id']: bj['faces'].append([0] * 6)
            bj['faces'].append(list(bj['faces'][bkeys[base_key]['id']]))
        bkeys[key] = b
        items[key] = {'key': key, 'name': upd['name'], 'maxStack': 64, 'icon': 'block:' + key, 'block': key}
    metal = {'sound': 'metal', 'tool': 'pickaxe', 'tier': 1, 'hardness': 4, 'hull': True}
    block('hull_plate', 'iron_block', dict(metal, name='Hull Plate', tex='hull_plate', drop='hull_plate'))
    block('armoured_hull_plate', 'iron_block', dict(metal, name='Armoured Hull Plate', tex='armoured_hull_plate', drop='armoured_hull_plate', hardness=8, blastRes=30))
    for k in COLOURS: block('hull_plate_' + k, 'iron_block', dict(metal, name=k.replace('_', ' ').title() + ' Hull Plate', tex='hull_plate_' + k, drop='hull_plate_' + k))
    block('hull_glass', 'glass', {'name': 'Hull Glass', 'tex': 'hull_glass', 'drop': 'hull_glass', 'hardness': 4, 'tool': 'pickaxe', 'tier': 1, 'sound': 'glass', 'hull': True})
    block('deck_plate', 'iron_block', dict(metal, name='Deck Plate', tex='deck_plate', drop='deck_plate'))
    block('wall_panel', 'iron_block', dict(metal, name='Wall Panel', tex='wall_panel', drop='wall_panel', hardness=3))
    block('pipe_panel', 'iron_block', dict(metal, name='Wall Panel with Pipes', tex='pipe_panel', drop='pipe_panel', hardness=3))
    block('strip_light', 'sea_lantern', {'name': 'Strip Light', 'tex': 'strip_light', 'drop': 'strip_light', 'sound': 'glass', 'hardness': 1, 'light': 15})
    for name in ('green', 'amber', 'red'):
        block('status_lamp_' + name, 'sea_lantern', {'name': name.title() + ' Status Lamp', 'tex': 'status_lamp_' + name, 'drop': 'status_lamp_' + name, 'sound': 'glass', 'hardness': 1, 'light': 8})
    rj = json.loads((d / 'recipes.json').read_text()); rs = rj['recipes']
    rs[:] = [r for r in rs if not (isinstance(r, dict) and r.get('hullKit'))]
    idx = max(r.get('idx', 0) for r in rs if isinstance(r, dict)) + 1
    R = [{'out': 'hull_plate', 'n': 8, 'shape': ['ICI', 'C C', 'ICI'], 'key': {'I': 'iron_ingot', 'C': 'light_gray_concrete'}},
         {'out': 'armoured_hull_plate', 'n': 4, 'shape': ['HSH', 'S S', 'HSH'], 'key': {'H': 'hull_plate', 'S': 'steel_ingot'}},
         {'out': 'hull_glass', 'n': 4, 'shape': [' I ', 'IGI', ' I '], 'key': {'I': 'iron_ingot', 'G': 'glass'}},
         {'out': 'deck_plate', 'n': 4, 'shape': ['HH', 'HH'], 'key': {'H': 'hull_plate'}},
         {'out': 'wall_panel', 'n': 6, 'shape': ['HHH', 'WWW'], 'key': {'H': 'hull_plate', 'W': 'white_concrete'}},
         {'out': 'pipe_panel', 'n': 4, 'shape': ['PCP', 'PIP'], 'key': {'P': 'wall_panel', 'C': 'copper_ingot', 'I': 'iron_ingot'}},
         {'out': 'strip_light', 'n': 4, 'shape': ['III', 'GGG', 'IRI'], 'key': {'I': 'iron_ingot', 'G': 'glowstone_dust', 'R': 'redstone'}}]
    for name, dye in (('green', 'lime_dye'), ('amber', 'orange_dye'), ('red', 'red_dye')):
        R.append({'out': 'status_lamp_' + name, 'n': 2, 'shape': [' D ', 'ISI', ' I '], 'key': {'D': dye, 'I': 'iron_ingot', 'S': 'strip_light'}})
    for k in COLOURS:
        R.append({'out': 'hull_plate_' + k, 'n': 8, 'shape': ['HHH', 'HDH', 'HHH'], 'key': {'H': 'hull_plate', 'D': k + '_dye'}})
    for r in R:
        r.update({'h': len(r['shape']), 'w': max(len(x) for x in r['shape']), 'idx': idx, 'hullKit': True, 'group': 'building'}); idx += 1; rs.append(r)
    (d / 'blocks.json').write_text(json.dumps(bj, separators=(',', ':'), ensure_ascii=False))
    (d / 'recipes.json').write_text(json.dumps(rj, separators=(',', ':'), ensure_ascii=False))
    (d / 'items.json').write_text(json.dumps(items, separators=(',', ':'), ensure_ascii=False))
    print('space_hull: %d building blocks' % len(pics))

def keys():   # the blocks and their pictures (tools/port/space_faces.py)
    ks = ['hull_plate', 'armoured_hull_plate'] + ['hull_plate_' + k for k in COLOURS] + ['hull_glass', 'deck_plate', 'wall_panel', 'pipe_panel', 'strip_light',
                                                                                        'status_lamp_green', 'status_lamp_amber', 'status_lamp_red']
    return ks

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
