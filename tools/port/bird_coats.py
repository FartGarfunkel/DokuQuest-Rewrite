#!/usr/bin/env python3
"""tools/port/bird_coats.py — the birds made from the crow (tools/port/new_mobs.py) given pictures of their own, painted
here in our own code-painted style (idempotent; data_patches.py runs it after new_mobs.py). new_mobs.py recolours its
template's pictures, and the crow's are so dark that nothing of them was recoloured: the seagull, the roadrunner and the
bald eagle came out black in both looks. Here: a white gull with grey wings (black tips, white spots), a yellow bill; a
roadrunner streaked dark brown on cream, a slate bill and legs, a bare patch behind the eye; a dark brown eagle with a
yellow bill; and eyes on the faces of all four (the crow too: a glint in its black eye).

  python3 tools/port/bird_coats.py [data]"""
import json, pathlib, sys
from PIL import Image


def h(x, y, k=0):   # a fixed noise: the same picture every run
    n = (x * 374761393 + y * 668265263 + k * 2147483647) & 0xFFFFFFFF
    n = (n ^ (n >> 13)) * 1274126177 & 0xFFFFFFFF
    return ((n ^ (n >> 16)) & 0xFFFF) / 65535.0


def clamp(v): return max(0, min(255, int(v)))
def shade(c, k): return tuple(clamp(v * k) for v in c)


def coat(size, base, spread=0.08, k=0):
    im = Image.new('RGBA', (size, size))
    for y in range(size):
        for x in range(size):
            im.putpixel((x, y), shade(base, 1 - spread + 2 * spread * h(x, y, k)) + (255,))
    return im


def feather_rows(im, base, every=4, k=0):   # soft feather edges: a lighter row now and then, broken
    s = im.size[0]
    for y in range(every - 1, s, every):
        for x in range(s):
            if h(x, y, k + 7) < 0.7: im.putpixel((x, y), shade(base, 1.08 + 0.04 * h(x, y, k)) + (255,))
    return im


def eyes(im, iris=None, glint=(250, 250, 250), dark=(18, 16, 16)):   # an eye each side of the face, as our other faces have them
    s = im.size[0]; k = s // 32 or 1
    for ex in (4 * s // 32, 26 * s // 32):
        for dy in range(2 * k):
            for dx in range(2 * k):
                im.putpixel((ex + dx, 9 * s // 32 + dy), dark + (255,))
        if iris:
            for dy in range(-1, 2 * k + 1):
                for dx in (-1, 2 * k):
                    im.putpixel((ex + dx, 9 * s // 32 + dy), iris + (255,))
        im.putpixel((ex + (0 if ex < s // 2 else 2 * k - 1), 9 * s // 32), glint + (255,))
    return im


def seagull():
    white, grey, black = (238, 238, 234), (166, 174, 186), (34, 34, 40)
    body = feather_rows(coat(32, white, 0.04, 1), white, 5, 1)
    wing = feather_rows(coat(32, grey, 0.05, 2), grey, 4, 2)
    for y in range(24, 32):   # the black tips, a white spot in each
        for x in range(32):
            wing.putpixel((x, y), shade(black, 0.9 + 0.2 * h(x, y, 3)) + (255,))
    for (sx, sy) in ((5, 27), (15, 28), (25, 27)):
        for dy in range(2):
            for dx in range(2): wing.putpixel((sx + dx, sy + dy), (236, 236, 232, 255))
    for x in range(32): wing.putpixel((x, 23), (220, 224, 228, 255))   # (a pale band above them)
    bill = coat(16, (244, 204, 46), 0.05, 4)
    face = eyes(feather_rows(coat(32, white, 0.04, 1), white, 5, 1), iris=(226, 206, 120))
    return {'seagull_feather': body, 'seagull_beak': bill}, {'seagull_wing': wing, 'seagull_face': face}


def roadrunner():
    cream, brown, dark = (216, 194, 152), (130, 94, 58), (66, 48, 32)
    body = coat(32, cream, 0.05, 5)
    for i in range(46):   # streaks: short dark dashes down the feathers, fewer toward the pale breast (the bottom)
        x, y = int(h(i, 1, 6) * 32), int(h(i, 2, 6) * 30)
        if y > 22 and h(i, 3, 6) < 0.6: continue
        c = dark if h(i, 4, 6) < 0.45 else brown
        for d in range(2 + int(h(i, 5, 6) * 3)):
            if y + d < 32: body.putpixel((x, y + d), shade(c, 0.9 + 0.2 * h(x, y + d, 7)) + (255,))
            if d < 2 and x + 1 < 32 and h(i, 8, 6) < 0.5: body.putpixel((x + 1, y + d), shade(brown, 1.05) + (255,))
    bill = coat(32, (72, 74, 84), 0.07, 8)
    face = eyes(body.copy(), iris=(214, 120, 60))
    for (ex, ey) in ((7, 9), (24, 9)):   # the bare patch behind the eye: blue, then orange
        for dy in range(2):
            face.putpixel((ex + (1 if ex < 16 else -1), ey + dy), (70, 120, 200, 255))
            face.putpixel((ex + (2 if ex < 16 else -2), ey + dy), (226, 120, 50, 255))
    return {'roadrunner_feather': body, 'roadrunner_beak': bill}, {'roadrunner_face': face}


def bald_eagle():
    brown = (90, 62, 40)
    body = feather_rows(coat(32, brown, 0.08, 9), brown, 4, 9)
    bill = coat(16, (244, 198, 42), 0.05, 10)
    face = eyes(coat(32, (240, 240, 236), 0.03, 11), iris=(232, 214, 110))
    return {'bald_eagle_feather': body, 'bald_eagle_beak': bill}, {'bald_eagle_face': face}


def crow(d):
    try: base = Image.open(d / 'textures' / 'entity' / 'crow_feather.png').convert('RGBA')
    except Exception: base = coat(32, (24, 24, 30), 0.1, 12)
    return {}, {'crow_face': eyes(base.copy(), iris=(52, 50, 58), glint=(236, 236, 240), dark=(6, 6, 8))}


# heads with a face of their own; the gull's wings grey (models.json part textures)
TEX = {'crow': {'head': {'all': 'crow_feather', 'front': 'crow_face'}},
       'roadrunner': {'head': {'all': 'roadrunner_feather', 'front': 'roadrunner_face'}},
       'seagull': {'head': {'all': 'seagull_feather', 'front': 'seagull_face'}, 'wingR': 'seagull_wing', 'wingL': 'seagull_wing'},
       'bald_eagle': {'head': {'all': 'bald_eagle_white', 'front': 'bald_eagle_face'}}}


def main(d):
    d = pathlib.Path(d)
    tj = json.loads((d / 'tiles.json').read_text())
    files, names = tj['files'], tj['names']
    made = 0
    for tiles, pics in (seagull(), roadrunner(), bald_eagle(), crow(d)):
        for name, im in tiles.items():   # (repainted where the tile already is)
            if name in names and names[name] < len(files): im.save(d / files[names[name]]); made += 1
        for name, im in pics.items():    # (a picture of the game's own, by name: data/textures/entity/<name>.png)
            im.save(d / 'textures' / 'entity' / (name + '.png')); made += 1
    mp = d / 'models.json'
    models = json.loads(mp.read_text(encoding='utf-8'))
    for key, parts in TEX.items():
        m = models.get(key)
        if not m: continue
        for p in m.get('parts', []):
            if p.get('name') in parts: p['tex'] = parts[p['name']]
    mp.write_text(json.dumps(models, separators=(',', ':'), ensure_ascii=False), encoding='utf-8')
    print('bird_coats: %d pictures' % made)


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
