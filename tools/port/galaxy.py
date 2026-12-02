#!/usr/bin/env python3
"""tools/port/galaxy.py — the endless galaxy's numbers (gen/galaxy.h) and the jump coil's boosters. Writes
data/space/galaxy.json, the boosters in data/items.json, their fabricator recipes, the shipyards' sells and their pictures
(idempotent; run alone: python3 tools/port/galaxy.py [data]; then re-run items_lowpoly_goods.py and
items_lowpoly_consumables.py, and ninja copies data/ next to the game).

The galaxy: a disc 100,000 light-years across, thin at the rim and swelling round its core; its stars stand in cells
50 light-years on a side, every cell inside the disc holding one star kept a little in from its sides (so every star has
others within a base jump all round) and up to three more where the field is dense (the spiral arms, the core). Home sits out on
the rim, 45,000 light-years from the core; the six near stars every save already has stay where they are, in their
three rings 32, 64 and 96 light-years out. The way in is cut into nine bands of 5,000 light-years, and the Centre is a
star of its own at the core.

Where the numbers come from (docs/research/OPEN_SPACE_NOTES.md 1.2, 1.9, 3.4, 3.6; PROCGEN_OPEN_SPACE_NOTES.md 1.1-1.2):
  * star colours: five, the reference's map tints and map sizes per colour; its odds per colour of a system with no
    people, with its people gone, with pirates, of an extreme world; the share of each colour is our own (the
    reference sets it in code): amber the common one, violet rare
  * suns: two 20% of the time, three 5%; 30% of planets ringed; a third of systems with a rich extra world
  * the hyperdrive: 100 light-years at base; fixed-bonus boosters (the reference's blueprint upgrades) at the middle of
    its rolled upgrade classes' ranges (C +50-100, B +115-165, A +165-220 light-years); the guided path never asks a hop
    over 209 light-years
  * fuel and time by distance: the near stars' own costs kept (12, 14 and 16 cells, 55, 70 and 85 seconds for the three
    rings), gentler past a base jump so a long-range drive is worth having

The boosters: the jump coil's range upgrades, fitted by hand (use one on the jump coil's panel in the engine room, or
on the drive core). Their pictures are the tech chips' (tools/port/tech_chips.py paint: the pack's iron case, gold
contacts, a lens of the pack's gem in the class colour, a coil and the Mk's pips)."""
import json, pathlib, sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from tech_chips import paint as paint_chip

GALAXY = {
    '_about': 'gen/galaxy.h: the endless galaxy: its shape, its stars by cell, their colours and their odds, the bands '
              'toward the centre, jumps by distance, the hyperdrive range and the map (tools/port/galaxy.py)',
    'version': 1,
    'radiusLy': 50000,             # the disc's radius
    'homeCoreLy': 45000,           # home, out on the rim
    'sectorLy': 50,                # a cell's side
    'firstBox': [0.1, 0.9],        # a cell's first star stands away from its sides (this share of the side, each way)
    'thickness': {'rim': 250, 'bulge': 500, 'bulgeLy': 7000},   # half the disc's thickness: rim + bulge * exp(-(r/bulgeLy)^2)
    # a cell's further stars: each one's odds (one after another) from the field: base + arms * the spiral arms + core * the core
    # (the second and third only after the one before, at falloff times the odds); the arms: armCount of them, wound
    # armTwist turns per e-fold of radius, sharpened by armSharp; the core's swell within coreLy
    'extra': {'base': 0.18, 'arms': 0.42, 'core': 0.35, 'falloff': [0.55, 0.3], 'max': 3,
              'armCount': 2, 'armTwist': 1.7, 'armSharp': 3.0, 'coreLy': 9000},
    'keepClearLy': 6,              # no star of the field this near home or a near star
    'classes': {
        'amber':  {'weight': 0.50, 'tint': '#ffcf10', 'glow': 0.2,  'size': [0.8, 2.0], 'stars': ['a yellow star', 'an orange dwarf'],
                   'empty': 0.0,  'abandoned': 0.0,  'pirates': 0.25, 'extreme': 0.20, 'rareAsteroids': 0.01},
        'red':    {'weight': 0.18, 'tint': '#f10b39', 'glow': 0.4,  'size': [4.2, 6.0], 'stars': ['a red dwarf', 'a red giant'],
                   'empty': 0.95, 'abandoned': 0.0,  'pirates': 0.50, 'extreme': 0.25, 'rareAsteroids': 0.12},
        'green':  {'weight': 0.16, 'tint': '#3eef13', 'glow': 0.4,  'size': [2.2, 3.5], 'stars': ['a white star', 'a green star'],
                   'empty': 0.40, 'abandoned': 0.10, 'pirates': 0.15, 'extreme': 0.20, 'rareAsteroids': 0.05},
        'blue':   {'weight': 0.13, 'tint': '#4b85ff', 'glow': 0.4,  'size': [3.1, 5.1], 'stars': ['a blue giant', 'a blue-white star'],
                   'empty': 0.40, 'abandoned': 0.10, 'pirates': 0.15, 'extreme': 0.60, 'rareAsteroids': 0.10},
        'violet': {'weight': 0.03, 'tint': '#903fff', 'glow': 0.55, 'size': [1.0, 5.0], 'stars': ['a violet star'],
                   'empty': 0.20, 'abandoned': 0.35, 'pirates': 0.05, 'extreme': 0.33, 'rareAsteroids': 0.50},
    },
    # the skies of a star no near star shares its kind with (sim/system_model.cpp; the near stars' are sky_kit.json byStar)
    'skyByClass': {'amber': [['amber', 7], ['amber_dusk', 2], ['verdant', 1]], 'red': [['ember', 7], ['ember_rose', 3]],
                   'green': [['verdant', 5], ['verdant_acid', 2], ['azure', 1]], 'blue': [['azure', 6], ['azure_ice', 2], ['violet', 1]],
                   'violet': [['violet', 5], ['violet_orchid', 3]]},
    'suns': [[1, 0.75], [2, 0.20], [3, 0.05]],
    'worlds': [[2, 0.15], [3, 0.25], [4, 0.28], [5, 0.2], [6, 0.12]],   # an open star's worlds (the near stars keep their 2-4)
    'ringed': 0.30, 'prime': 0.33,
    'bands': {'width': 5000, 'count': 9},     # band k (1..9): from homeCoreLy - k*width out to homeCoreLy - (k-1)*width
    'centre': {'name': 'the Centre', 'star': 'the heart of the galaxy', 'class': 'violet', 'keepClearLy': 30},
    'near': {'ringLy': 32, 'spreadDeg': 70, 'tiltDeg': 8},   # the six near stars: ring k at k * ringLy, toward the core
    'jump': {
        'fuel':    [[0, 10], [32, 12], [64, 14], [96, 16], [200, 20], [500, 26], [1000, 32]],   # cells by light-years
        'seconds': [[0, 40], [32, 55], [64, 70], [96, 85], [300, 95], [1000, 110]],
        'pathMaxLy': 209,          # the guided way never asks a longer hop
    },
    'hyperdrive': {'baseLy': 100, 'perJumpPoint': 50, 'boosterMax': 1},   # the ship's "jump" points past the first: +50 each
    'map': {'minRadiusLy': 180, 'maxRadiusLy': 420, 'reachScale': 1.7, 'maxStars': 700, 'navJumps': 40},   # (navJumps: the nav list's nearest few)
}

# the boosters: key, name, the pack picture its lens is painted from, light-years, recipe, price at a shipyard (0: made
# only), rarity, description
COIL = [(13, 18), (14, 18), (15, 18), (16, 18), (12, 19), (17, 19), (12, 20), (17, 20), (13, 21), (14, 21), (15, 21), (16, 21),
        (11, 20), (18, 19)]
def pips(n):
    return [(20, 22 - 2 * i) for i in range(n)]
BOOSTERS = [
 ('coil_booster_1', 'Coil Booster Mk1', 'lapis_lazuli', COIL + pips(1), 75,
  {'shape': ['MCM', 'GLG', 'MCM'], 'key': {'M': 'moonsilver_ingot', 'C': 'copper_coil', 'G': 'cloudgold_ingot', 'L': 'logic_core'}}, 90, 'uncommon',
  'A jump coil booster: +75 light-years of jump range. Fit it by using it on the jump coil (its mended panel in the engine '
  'room) or on the drive core. One of each Mk; they add up.'),
 ('coil_booster_2', 'Coil Booster Mk2', 'emerald', COIL + pips(2), 140,
  {'shape': ['NSN', 'GLG', 'NSN'], 'key': {'N': 'nebulite_shard', 'S': 'sunbrass_ingot', 'G': 'storm_glass', 'L': 'logic_core'}}, 0, 'rare',
  'A nebulite-wound jump coil booster: +140 light-years of jump range. Fit it by using it on the jump coil (its mended panel '
  'in the engine room) or on the drive core. One of each Mk; they add up.'),
 ('coil_booster_3', 'Coil Booster Mk3', 'amethyst_shard', COIL + pips(3), 190,
  {'shape': ['OIO', 'NLN', 'OIO'], 'key': {'O': 'fire_opal', 'I': 'ignium_cell', 'N': 'nebulite_shard', 'L': 'star_lens'}}, 0, 'epic',
  'The finest jump coil booster: +190 light-years of jump range. Fit it by using it on the jump coil (its mended panel in '
  'the engine room) or on the drive core. One of each Mk; they add up.'),
]
JUMP_LEVEL = 8   # the jump coil's repair: the boosters are made once it's mended


def main(d):
    d = pathlib.Path(d)
    g = dict(GALAXY)
    g['hyperdrive'] = dict(g['hyperdrive'], boosters={k: ly for k, _, _, _, ly, *_ in BOOSTERS})
    (d / 'space' / 'galaxy.json').write_text(json.dumps(g, indent=1) + '\n')
    p = d / 'items.json'
    items = json.loads(p.read_text())
    for key, name, gem, mark, ly, rec, price, rarity, desc in BOOSTERS:
        paint_chip(d, key, gem, mark)
        was = items.get(key, {})
        it = {'key': key, 'name': name, 'maxStack': 1, 'icon': key, 'rarity': rarity, 'coilBooster': ly, 'desc': desc}
        if 'lpGoods' in was: it['lpGoods'] = was['lpGoods']   # (items_lowpoly_goods.py's shape, kept)
        items[key] = it
    p.write_text(json.dumps(items, separators=(',', ':'), ensure_ascii=False))
    rj = json.loads((d / 'recipes.json').read_text()); rs = rj['recipes']
    was = {r['out']: r['idx'] for r in rs if isinstance(r, dict) and r.get('coilBooster') and 'idx' in r}   # (their places kept)
    rs[:] = [r for r in rs if not (isinstance(r, dict) and r.get('coilBooster'))]
    idx = max([r.get('idx', 0) for r in rs if isinstance(r, dict)] + list(was.values())) + 1
    for key, _, _, _, _, rec, *_ in BOOSTERS:
        r = {'out': key, 'n': 1, 'h': 3, 'w': 3, 'idx': was.get(key, idx), 'coilBooster': True, 'fabricator': True, 'shipLevel': JUMP_LEVEL, 'group': 'armor'}
        if key not in was: idx += 1
        r.update(rec); rs.append(r)
    (d / 'recipes.json').write_text(json.dumps(rj, separators=(',', ':'), ensure_ascii=False))
    keys = {k for k, *_ in BOOSTERS}
    st = json.loads((d / 'space/station.json').read_text())
    sells = st['shipyard']['sells']
    sells[:] = [s for s in sells if s.get('item', '') not in keys]
    for key, _, _, _, _, _, price, *_ in BOOSTERS:
        if price: sells.append({'item': key, 'n': 1, 'price': price})
    (d / 'space/station.json').write_text(json.dumps(st, indent=1, ensure_ascii=False))
    # the pictures made known to the game (as tools/port/tech_chips.py does)
    tj = json.loads((d / 'tiles.json').read_text()); pm = json.loads((d / 'packmap.json').read_text())
    names, files = tj['names'], tj['files']
    tj['res'] += [32] * max(0, tj['count'] - len(tj['res']))
    entry = {e[0]: i for i, e in enumerate(pm)}
    for key in sorted(keys):
        rel = 'textures/item/%s.png' % key
        if key not in names: names[key] = tj['count']; files.append(rel); tj['res'].append(32); tj['count'] += 1
        e = [key, [key], [key]]
        if key in entry: pm[entry[key]] = e
        else: entry[key] = len(pm); pm.append(e)
    (d / 'tiles.json').write_text(json.dumps(tj, separators=(',', ':'), ensure_ascii=False))
    (d / 'packmap.json').write_text(json.dumps(pm, separators=(',', ':'), ensure_ascii=False))
    print('galaxy.json; %d coil boosters (items, recipes, shipyard, pictures)' % len(BOOSTERS))


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
