#!/usr/bin/env python3
# tools/port/items_lowpoly_consumables.py — which low-poly shape each food, potion, spawn egg, drink and stew is built as
# (assets/item_lowpoly_consumables.h): writes "consumableShape": {"family": ..., its numbers} into data/items.json.
# Idempotent: run alone on data/ (then ninja copies data to build/).
#   python3 tools/port/items_lowpoly_consumables.py data [--table]
#
# The family comes from what the item is (a potion, a spawn egg, a bowl of something), a hand table for the foods whose
# shape their name says, and for the rest from its picture (the DokuQuest Base pack's when it has one, else ours): how
# many blobs it is, how long it is to its width, how much of its outline it fills. The picture also says whether the body
# has a leaf or a stem to build apart ("cut"): a green or brown part on a body of another colour.
#   round    turned on its own axis           long     along its long axis (pca: the picture's own)
#   slab     a thick chamfered piece (t)      gem      a cut stone       cluster  balls where its blobs are
#   egg      a spawn egg                      bottle   glass, liquid, cork (liquid: its colour, empty)
#   bowl     a stew or soup (heap: piled)     bucket   a filled pail     mug      a tankard
import colorsys, json, math, pathlib, sys
from PIL import Image

PACK = 'resourcepacks/DokuQuest Base/assets/minecraft/textures/item/'

# foods by what they are: family and numbers (depth: half depth to half width; t: a slab's half thickness)
HAND = {
    # turned round on their own axis; a leaf, a stem, a sprout built apart
    'apple': ('round', {'cut': 'both'}), 'golden_apple': ('round', {'cut': 'leaf'}), 'black_apple': ('round', {'cut': 'both'}),
    'tomato': ('round', {'cut': 'leaf'}), 'onion': ('round', {}), 'cabbage': ('round', {'depth': 0.9}),
    'coconut': ('round', {'depth': 0.95}),
    'strawberry': ('round', {'cut': 'leaf', 'tip0': 0.3}), 'stuffed_pepper': ('round', {'cut': 'leaf'}),
    'chorus_fruit': ('round', {'cut': 'stem'}),
    # along their long axis
    'carrot': ('long', {'pca': True, 'cut': 'leaf', 'depth': 0.9, 'tip0': 0.2, 'tip1': 0.5}),
    'golden_carrot': ('long', {'pca': True, 'cutHue': [49, 62], 'cutPale': True, 'depth': 0.9, 'tip0': 0.2, 'tip1': 0.5}),   # (its sprigs pale gold)
    'beetroot': ('long', {'pca': True, 'cut': 'leaf', 'depth': 0.9, 'tip0': 0.15, 'tip1': 0.6, 'sides': 8}),
    'corn': ('long', {'pca': True, 'cut': 'leaf', 'depth': 0.9}), 'roasted_corn': ('long', {'pca': True, 'depth': 0.9}),
    'pepper': ('long', {'pca': True, 'cut': 'leaf', 'depth': 0.9, 'tip0': 0.4}),
    'banana': ('long', {'pca': True, 'depth': 0.75, 'sides': 6, 'tip0': 0.3, 'tip1': 0.3}),
    'potato': ('long', {'pca': True, 'depth': 0.8, 'tip0': 0.6, 'tip1': 0.6, 'sides': 8}),
    'baked_potato': ('long', {'pca': True, 'depth': 0.8, 'tip0': 0.6, 'tip1': 0.6, 'sides': 8}),
    'bread': ('long', {'pca': True, 'depth': 0.7, 'tip0': 0.65, 'tip1': 0.65, 'sides': 8}),
    'rye_bread': ('long', {'pca': True, 'depth': 0.7, 'tip0': 0.65, 'tip1': 0.65, 'sides': 8}),
    'barley_bread': ('long', {'pca': True, 'depth': 0.7, 'tip0': 0.65, 'tip1': 0.65, 'sides': 8}),
    'chicken': ('long', {'pca': True, 'depth': 0.85, 'tip0': 0.6, 'tip1': 0.6}),
    'cooked_chicken': ('long', {'pca': True, 'depth': 0.85, 'tip0': 0.6, 'tip1': 0.6}),
    'cod': ('long', {'pca': True, 'depth': 0.5, 'tip0': 0.3, 'tip1': 0.3, 'minPart': 3}),
    'cooked_cod': ('long', {'pca': True, 'depth': 0.5, 'tip0': 0.3, 'tip1': 0.3, 'minPart': 3}),
    'salmon': ('long', {'pca': True, 'depth': 0.5, 'tip0': 0.3, 'tip1': 0.3, 'minPart': 3}),
    'cooked_salmon': ('long', {'pca': True, 'depth': 0.5, 'tip0': 0.3, 'tip1': 0.3, 'minPart': 3}),
    'tropical_fish': ('long', {'pca': True, 'depth': 0.45, 'tip0': 0.4, 'tip1': 0.4, 'minPart': 3}),
    'dried_kelp': ('slab', {'t': 0.05}),
    # thick chamfered pieces of their outline
    'raw_meat': ('slab', {'t': 0.085}), 'cooked_meat': ('slab', {'t': 0.085}), 'beef': ('slab', {'t': 0.085}),
    'cooked_beef': ('slab', {'t': 0.085}), 'porkchop': ('slab', {'t': 0.08}), 'cooked_porkchop': ('slab', {'t': 0.08}),
    'mutton': ('slab', {'t': 0.08}), 'cooked_mutton': ('slab', {'t': 0.08}), 'venison': ('slab', {'t': 0.08}),
    'cooked_venison': ('slab', {'t': 0.08}), 'rabbit': ('slab', {'t': 0.075}), 'cooked_rabbit': ('slab', {'t': 0.075}),
    'rotten_flesh': ('slab', {'t': 0.06}), 'cookie': ('slab', {'t': 0.045, 'chamfer': 0.6}),
    'melon_slice': ('slab', {'t': 0.07}), 'pumpkin_pie': ('slab', {'t': 0.08}), 'pizza': ('slab', {'t': 0.04}),
    'strawberry_tart': ('slab', {'t': 0.075}), 'oatcake': ('slab', {'t': 0.05, 'chamfer': 0.6}), 'sushi': ('slab', {'t': 0.085}),
    'aechor_petal': ('slab', {'t': 0.03}),
    'ambrosium_shard': ('gem', {'t': 0.1}),
    # balls where the blobs are (our pictures draw these as two or three, or a scatter of berries)
    'berries': ('cluster', {'cut': 'both'}), 'glow_berries': ('cluster', {'cut': 'both'}), 'cherries': ('cluster', {'cut': 'both'}),
    'pufferfish': ('cluster', {'minPart': 3}), 'spider_eye': ('cluster', {}),   # (a ball, its spines or its stalk in pieces)
    'garlic': ('cluster', {}), 'soybean': ('cluster', {}), 'green_beans': ('cluster', {}), 'squash': ('cluster', {}),
    'lemon': ('cluster', {}), 'olive': ('cluster', {}), 'orange': ('cluster', {}), 'peach': ('cluster', {}), 'plum': ('cluster', {}),
    # drinks and stews
    'beetroot_soup': ('bowl', {}), 'mushroom_stew': ('bowl', {}), 'tomato_soup': ('bowl', {}), 'vegetable_stew': ('bowl', {}),
    'garden_salad': ('bowl', {'heap': True}), 'porridge': ('bowl', {}), 'cooked_rice': ('bowl', {'heap': True}),
    'milk_bucket': ('bucket', {'rim': 0.3, 'heap': True}), 'ice_cream': ('bucket', {'rim': 0.5, 'heap': True}),   # (their pictures' rims: the milk and cream overflow)
    'ale_mug': ('mug', {}),
    'honey_bottle': ('bottle', {'liquid': '#e8a020'}), 'mead': ('bottle', {'liquid': '#d89a3a'}),
}
BOTTLES = {'glass_bottle': {'empty': True}, 'experience_bottle': {'liquid': '#8adc3a'}}


def picture(d, items_tiles, packmap, tiles, icon):
    """the picture the game draws the item with: the Base pack's (item pictures) when it has one, else ours"""
    names = packmap.get(icon, [icon, [icon], [icon]])
    for n in (names[2] if icon in items_tiles else names[1]) or []:
        p = d / PACK / (n + '.png')
        if p.exists():
            return Image.open(p).convert('RGBA')
    if icon in tiles['names']:
        p = d / tiles['files'][tiles['names'][icon]]
        if p.exists():
            return Image.open(p).convert('RGBA')
    return None


def analyse(im):
    """blobs, length to width, how full its outline is, and whether a leaf or stem stands apart from its body"""
    w = im.width; im = im.crop((0, 0, w, w))
    px = im.load()
    on = [[px[i, j][3] >= 128 for i in range(w)] for j in range(w)]
    pts = [(i, j) for j in range(w) for i in range(w) if on[j][i]]
    if len(pts) < 3:
        return None
    # blobs (4-connected, of a few pixels or more)
    seen, blobs = set(), []
    for p in pts:
        if p in seen: continue
        st, n = [p], 0; seen.add(p)
        while st:
            i, j = st.pop(); n += 1
            for di, dj in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                q = (i + di, j + dj)
                if 0 <= q[0] < w and 0 <= q[1] < w and on[q[1]][q[0]] and q not in seen: seen.add(q); st.append(q)
        if n >= max(3, w * w // 300): blobs.append(n)
    mx = sum(i for i, _ in pts) / len(pts); my = sum(j for _, j in pts) / len(pts)
    xx = sum((i - mx) ** 2 for i, _ in pts); yy = sum((j - my) ** 2 for _, j in pts); xy = sum((i - mx) * (j - my) for i, j in pts)
    tr, det = xx + yy, xx * yy - xy * xy
    l1 = tr / 2 + math.sqrt(max(0, tr * tr / 4 - det)); l2 = max(1e-6, tr / 2 - math.sqrt(max(0, tr * tr / 4 - det)))
    # the hull's area (monotone chain over the pixel corners)
    P = sorted({(i + a, j + b) for i, j in pts for a in (0, 1) for b in (0, 1)})
    def cross(o, a, b): return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])
    lo, hi = [], []
    for p in P:
        while len(lo) >= 2 and cross(lo[-2], lo[-1], p) <= 0: lo.pop()
        lo.append(p)
    for p in reversed(P):
        while len(hi) >= 2 and cross(hi[-2], hi[-1], p) <= 0: hi.pop()
        hi.append(p)
    H = lo[:-1] + hi[:-1]
    area = abs(sum(H[k][0] * H[(k + 1) % len(H)][1] - H[(k + 1) % len(H)][0] * H[k][1] for k in range(len(H)))) / 2
    green = brown = body = 0
    for i, j in pts:
        r, g, b, _ = px[i, j]
        h, s, v = colorsys.rgb_to_hsv(r / 255, g / 255, b / 255)
        if 62 / 360 < h < 175 / 360 and s > 0.22 and v > 0.12: green += 1
        elif 10 / 360 < h < 48 / 360 and s > 0.28 and 0.14 < v < 0.62: brown += 1
        else: body += 1
    return {'blobs': len(blobs), 'elong': math.sqrt(l1 / l2), 'fill': len(pts) / max(1.0, area),
            'green': green / len(pts), 'brown': brown / len(pts), 'size': w}


def classify(key, it, info):
    """(family, numbers) for one of ours, or None"""
    if 'spaceModel' in it or it.get('block'):
        return None
    if 'spawnEgg' in it:
        return 'egg', {}
    if 'potion' in it:
        return 'bottle', {}
    if key in BOTTLES:
        return 'bottle', dict(BOTTLES[key])
    if key in HAND:
        f, n = HAND[key]
        return f, dict(n)
    if 'food' not in it:
        return None
    # a food the table doesn't know: by its picture
    if not info:
        return 'round', {}
    n = {}
    if info['green'] > 0.08 and info['green'] < 0.5: n['cut'] = 'leaf'
    if info['blobs'] >= 2: return 'cluster', n
    if info['elong'] > 1.8: n['pca'] = True; return 'long', n
    if info['fill'] < 0.72: n['pca'] = True; return 'slab', n
    return 'round', n


def main(d, table=False):
    d = pathlib.Path(d)
    items = json.loads((d / 'items.json').read_text())
    tiles = json.loads((d / 'tiles.json').read_text())
    packmap = {r[0]: r for r in json.loads((d / 'packmap.json').read_text())}
    items_tiles = set(json.loads((d / 'itemshapes.json').read_text()).get('itemTiles', []))
    counts, changed = {}, 0
    for key, it in items.items():
        info = None
        if 'food' in it and key not in HAND:
            im = picture(d, items_tiles, packmap, tiles, it.get('icon', key))
            info = analyse(im) if im else None
        got = classify(key, it, info)
        old = it.get('consumableShape')
        if got is None:
            if old is not None: del it['consumableShape']; changed += 1
            continue
        fam, nums = got
        new = {'family': fam}; new.update(nums)
        if old != new: it['consumableShape'] = new; changed += 1
        counts[fam] = counts.get(fam, 0) + 1
        if table: print('%-32s %-8s %s%s' % (key, fam, json.dumps(nums), '' if key in HAND or not info else '   (picture: %s)' % json.dumps({k: round(v, 2) for k, v in info.items()})))
    if changed:
        (d / 'items.json').write_text(json.dumps(items, separators=(',', ':'), ensure_ascii=False))
    print('items_lowpoly_consumables: %d items (%s), %d changed' % (sum(counts.values()), ', '.join('%s %d' % kv for kv in sorted(counts.items())), changed))


if __name__ == '__main__':
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    main(args[0] if args else 'data', '--table' in sys.argv)
