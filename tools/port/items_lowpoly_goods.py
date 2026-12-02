#!/usr/bin/env python3
"""tools/port/items_lowpoly_goods.py — the materials and goods in the low-poly look: gives every item that isn't a block, a
tool, a weapon, armour, the space kit's or a food, potion, egg or drink its shape family and parameters
(data/items.json "lpGoods"), which assets/item_lowpoly_goods*.cpp builds, fitted to the item's own picture and painted from
it (assets/item_lowpoly_goods.h has the families).

Each item is classed by, in order: the hand table (the odd ones), its name, then its picture (the pack's sprite when the
DokuQuest Base pack has one, else ours): how many pieces it falls in, how long and thin it is, how much of its box it
fills. The families:
  relief  p: slab | pillow | tent | thin | dome   (curl / wave / folds for sheets, hides and capes, tk thicker or thinner)
  lathe   upright (turned round the picture's up line: a gem seen from the side, a canister) or along: true (a stick, a
          bone, a horn); sides, dk (depth / width), tips (pointed ends)
  ingot, gem, book, disc, dial, pouch, bucket (fill: a tile), pottery, ball, box, heap, arrow, vehicle
  (fill: "keep" keeps a picture's dark body, "kit" takes its dark texels for outline as the tools do; holes: a hole of
  this many texels stays one; tol / maxPts: how closely its outline is followed)

Idempotent: run it alone on data/ (then ninja copies data/ to build/). The items another agent looks after are left
alone (the planet-life items, the foods, potions, eggs and drinks).

  python3 tools/port/items_lowpoly_goods.py [data] [--report]"""
import json, pathlib, re, sys
from PIL import Image

# ------------------------------------------------------------------ whose items these are not
# (the planet-life items: fixed on their own branch, as the space kit's shapes)
THEIRS = {'mithril_ingot', 'cinderite_shard', 'sulphur', 'nebulite_shard', 'gust_puff'}
# (eaten, though no food is set on it: the foods')
EATEN = {'chorus_fruit'}
# (the foods, potions, eggs and drinks: a drink that isn't a food or a potion is only an old flag on a firework, a pearl, a
# snowball: those are goods)
CONSUMABLE_PROPS = ('food', 'potion', 'splash', 'spawnEgg')
CONSUMABLE_RX = re.compile(r'_bottle$|_stew$|_soup$|^tipped_arrow|^glass_bottle$|^hex_flask$')
# already low-poly in look 1: armour, shields, mount armour, the suits, the clothes worn as shells (assets/item_lowpoly_armour.h)
ARMOUR_PROPS = ('armor', 'shield', 'horseArmor', 'wolfArmor', 'suit')
SHELL_SLOTS = ('shirt', 'coat', 'legs', 'feet', 'head')
# the tools' and weapons' kinds (assets/item_lowpoly_tools.cpp: by their models' kinds); the two tools that aren't one
TOOL_KEYS = {'bow', 'fishing_rod', 'we_wand', 'summoning_wand', 'paintbrush', 'handcannon', 'ember_crown', 'ice_skates', 'rocket_launcher', 'spyglass',
             'flint_and_steel', 'shears', 'grappling_hook'}
TOOLS_OURS = {'firestarter', 'steel_fire_striker'}
HEAD_KINDS = ('pickaxe', 'axe', 'shovel', 'hoe', 'sword')


# ------------------------------------------------------------------ the hand table: the odd ones
HAND = {
    # gems seen from the side (a crown over a point): turned, faceted
    'diamond': {'f': 'lathe', 'sides': 8, 'dk': 0.9}, 'sapphire': {'f': 'lathe', 'sides': 8, 'dk': 0.9},
    'zanite_gemstone': {'f': 'lathe', 'sides': 8, 'dk': 0.9}, 'amber_gem': {'f': 'lathe', 'sides': 8, 'dk': 0.9},
    'skyland_crystal': {'f': 'lathe', 'sides': 8, 'dk': 0.9}, 'ender_shard': {'f': 'lathe', 'sides': 8, 'dk': 0.9},
    # gems face on
    'emerald': {'f': 'gem', 'facets': 8}, 'olivine': {'f': 'gem', 'facets': 8}, 'ruby': {'f': 'gem', 'facets': 12},
    'lapis_lazuli': {'f': 'gem', 'facets': 10},
    # crystals: ridged to their middle lines
    'amethyst_shard': {'f': 'relief', 'p': 'tent'}, 'mese_crystal': {'f': 'relief', 'p': 'tent'}, 'heart_crystal': {'f': 'relief', 'p': 'tent'},
    'echo_shard': {'f': 'relief', 'p': 'tent'}, 'quartz': {'f': 'relief', 'p': 'tent'}, 'nether_star': {'f': 'relief', 'p': 'tent', 'tk': 1.3},
    'realm_fragment': {'f': 'relief', 'p': 'tent'}, 'prismarine_shard': {'f': 'relief', 'p': 'tent'}, 'prismarine_crystals': {'f': 'relief', 'p': 'pillow'},
    'frost_shard': {'f': 'lathe', 'along': True, 'sides': 6, 'tips': True, 'dk': 0.8},
    'end_crystal': {'f': 'box', 'dk': 0.85},
    # the dials (their live faces drawn on them)
    'compass': {'f': 'dial'}, 'clock': {'f': 'dial'}, 'death_compass': {'f': 'dial'}, 'recovery_compass': {'f': 'dial'}, 'rift_compass': {'f': 'dial'},
    # sticks, bones, rods, horns
    'stick': {'f': 'lathe', 'along': True, 'sides': 6}, 'bone': {'f': 'lathe', 'along': True, 'sides': 6, 'stations': 12},
    'cinder_rod': {'f': 'lathe', 'along': True, 'sides': 6}, 'blaze_rod': {'f': 'lathe', 'along': True, 'sides': 6},
    'breeze_rod': {'f': 'lathe', 'along': True, 'sides': 6}, 'spindle': {'f': 'lathe', 'along': True, 'sides': 6},
    # (curved: rounded along their own outlines)
    'goat_horn': {'f': 'relief', 'p': 'pillow', 'tk': 0.9}, 'war_horn': {'f': 'relief', 'p': 'pillow', 'tk': 0.9},
    'minotaur_horn': {'f': 'relief', 'p': 'pillow', 'tk': 0.9}, 'rocket': {'f': 'lathe', 'along': True, 'sides': 8},
    'shark_tooth': {'f': 'relief', 'p': 'dome'}, 'lumber': {'f': 'relief', 'p': 'slab', 'tk': 0.8},
    'hollow_crystal': {'f': 'relief', 'p': 'tent'},
    # books drawn three-quarters on: their own outline, thick
    'book': {'f': 'relief', 'p': 'slab', 't': 0.1, 'e': 0.07, 'b': 0.03}, 'enchanted_book': {'f': 'relief', 'p': 'slab', 't': 0.1, 'e': 0.07, 'b': 0.03},
    'writable_book': {'f': 'relief', 'p': 'slab', 't': 0.1, 'e': 0.07, 'b': 0.03},
    # turned upright
    'air_canister': {'f': 'lathe', 'sides': 10}, 'glass_jar': {'f': 'lathe', 'sides': 10},
    # round things
    'slime_ball': {'f': 'ball', 'dk': 0.85}, 'swet_ball': {'f': 'ball', 'dk': 0.85}, 'cannonball': {'f': 'ball', 'dk': 1.0, 'rings': 5, 'segs': 10},
    'cinder_core': {'f': 'ball', 'dk': 0.95}, 'egg': {'f': 'ball', 'dk': 0.8, 'rings': 5, 'segs': 8}, 'yarn': {'f': 'relief', 'p': 'pillow'},
    'snowball': {'f': 'ball', 'dk': 0.95}, 'ender_pearl': {'f': 'ball', 'dk': 0.9}, 'ender_eye': {'f': 'ball', 'dk': 0.95},
    'firestarter': {'f': 'pottery'}, 'handstone': {'f': 'relief', 'p': 'pillow', 'tk': 0.8},
    'magma_cream': {'f': 'relief', 'p': 'pillow'}, 'clay_ball': {'f': 'relief', 'p': 'pillow'}, 'fire_clay': {'f': 'relief', 'p': 'pillow'},
    # sheets
    'paper': {'f': 'relief', 'p': 'thin', 'curl': 0.05}, 'empty_map': {'f': 'relief', 'p': 'thin', 'curl': 0.06},
    'filled_map': {'f': 'relief', 'p': 'thin', 'curl': 0.06}, 'treasure_map': {'f': 'relief', 'p': 'thin', 'curl': 0.06},
    'star_chart': {'f': 'relief', 'p': 'thin', 'curl': 0.06}, 'spell_scroll': {'f': 'relief', 'p': 'slab', 'tk': 0.7},
    'label': {'f': 'relief', 'p': 'thin', 'curl': 0.02},
    'feather': {'f': 'relief', 'p': 'thin', 'curl': 0.06}, 'golden_feather': {'f': 'relief', 'p': 'thin', 'curl': 0.06},
    # arrows: a round shaft through the flat head and fletching
    'arrow': {'f': 'arrow'}, 'golden_arrow': {'f': 'arrow'}, 'flaming_arrow': {'f': 'arrow'}, 'purple_arrow': {'f': 'arrow'},
    'spectral_arrow': {'f': 'arrow'},
    # the ships and the carriage: the boxes they ride the world as
    'sailing_ship': {'f': 'vehicle'}, 'galleon': {'f': 'vehicle'}, 'carriage': {'f': 'vehicle'},
    # gadgets and the like
    'end_portal_frame': {'f': 'box'},
    'gold_coin': {'f': 'relief', 'p': 'dome', 'tk': 0.45},
    'ember_effigy': {'f': 'lathe', 'sides': 8, 'fill': 'keep'}, 'ember_igniter': {'f': 'lathe', 'sides': 8, 'fill': 'keep'},
    'whistle': {'f': 'relief', 'p': 'pillow', 'tk': 0.9}, 'wicker_basket': {'f': 'lathe', 'sides': 9}, 'glue': {'f': 'lathe', 'sides': 10},
    'explosive_charge': {'f': 'ball', 'dk': 0.9, 'rings': 5, 'segs': 10},
    'tongs': {'f': 'lathe', 'along': True, 'sides': 5, 'pieces': 2},
    'bowl': {'f': 'lathe', 'sides': 12, 'open': True, 'wall': 0.035, 'floor': 0.35},
    'lead': {'f': 'relief', 'p': 'pillow'}, 'copper_wire': {'f': 'relief', 'p': 'pillow'}, 'chainlink': {'f': 'relief', 'p': 'pillow'},
    'hand_sieve': {'f': 'relief', 'p': 'slab', 'tk': 0.5}, 'elytra': {'f': 'relief', 'p': 'thin', 'curl': 0.05},
    'watering_can': {'f': 'relief', 'p': 'dome', 'tk': 1.3}, 'ore_scanner': {'f': 'relief', 'p': 'slab', 'tk': 1.3},
    'circuit_board': {'f': 'relief', 'p': 'slab', 'tk': 0.45},
}
# a backpack: a thick pack, its front the picture (worn on the back as it is in the hand)
BACKPACK = {'f': 'relief', 'p': 'dome', 't': 0.15, 'e': 0.06, 'b': 0.06}

# ------------------------------------------------------------------ by name
NAME = [
    (r'^music_disc_', {'f': 'disc'}),
    (r'_dye$', {'f': 'pouch'}),
    (r'^(book|enchanted_book|writable_book|written_book|ship_manual|travel_journal)$|^tome_|^lore_|spellbook$', {'f': 'book'}),
    (r'^water_bucket$|_fish_bucket$|^(axolotl|tadpole|cod|salmon|pufferfish|tropical_fish)_bucket$', {'f': 'bucket', 'fill': 'water'}),
    (r'^lava_bucket$', {'f': 'bucket', 'fill': 'lava'}),
    (r'^powder_snow_bucket$', {'f': 'bucket', 'fill': 'snow'}),
    (r'bucket$', {'f': 'bucket'}),
    (r'^(ceramic|unfired)_|^crucible$', {'f': 'pottery'}),
    (r'^(brick|nether_brick)$', {'f': 'ingot', 'taper': 0.94, 'slope': 0.03, 'hk': 0.28, 'wk': 0.44}),
    (r'^(metal_sheet|metal_double_sheet|gravitite_plate)$', {'f': 'ingot', 'taper': 0.96, 'slope': 0.03, 'hk': 0.09, 'wk': 0.46}),
    (r'_ingot$|^(crude_steel|pig_iron|high_carbon_steel|metal_double_ingot)$', {'f': 'ingot'}),
    (r'_smithing_template$', {'f': 'relief', 'p': 'slab', 'tk': 0.85}),
    (r'^key_|_key$', {'f': 'relief', 'p': 'slab', 'tk': 0.55, 'holes': 1, 'tol': 0.35, 'maxPts': 64}),
    (r'charm$', {'f': 'relief', 'p': 'dome'}),
    (r'_dragon_scale$|^dragon_scale$|^croc_scale$|^turtle_scute$', {'f': 'relief', 'p': 'dome', 'tk': 0.6}),
    (r'_powder$|dust$|^(sugar|flour|bone_meal|gunpowder|cinder_powder|steel_blend|redstone)$', {'f': 'heap'}),
    (r'_nugget$|_ore_piece$|_ore_sample$|^crushed_|^(raw_bloom|refined_bloom|coal|charcoal|ember_coal|flint|lime)$', {'f': 'relief', 'p': 'pillow'}),
    (r'seeds$|^(cocoa_beans|nether_wart_item)$', {'f': 'relief', 'p': 'pillow', 'tk': 0.9}),
    (r'^(leather|pelt|raw_hide|scraped_hide|soaked_hide|prepared_hide|rabbit_hide|cloth|burlap|wool_cloth|rotten_cloth|phantom_membrane)$', {'f': 'relief', 'p': 'thin', 'wave': 0.022}),
    (r'_cape$|^cape$', {'f': 'relief', 'p': 'thin', 'folds': 0.045}),
    (r'^(wheat|barley|oat|rye|rice|straw|jute_fibre|dried_kelp)$', {'f': 'relief', 'p': 'dome', 'tk': 0.55}),
    (r'_sac$|^(fermented_spider_eye|rabbit_foot|ectoplasm|honeycomb|ghast_tear|glistering_melon_slice|popped_chorus_fruit)$', {'f': 'relief', 'p': 'pillow'}),
    (r'^homespun_', {'f': 'relief', 'p': 'thin', 'wave': 0.015}),
    (r'^black_firework_rocket$', {'f': 'lathe', 'sides': 8, 'fill': 'keep'}),
    (r'firework_rocket$', {'f': 'lathe', 'sides': 8}),
    (r'^mod_', {'f': 'relief', 'p': 'slab', 'tk': 0.9}),
    (r'_(knife|javelin|saw|scythe|sword)_head$', {'f': 'relief', 'p': 'tent', 'tk': 0.6}),
    (r'_head$', {'f': 'relief', 'p': 'slab', 'tk': 0.8}),
]


def ours(v):
    k = v['key']
    if v.get('block') or k in THEIRS or v.get('planetLife') or 'spaceModel' in v or v.get('shipModule'): return False   # (a ship part draws its own module)
    if any(p in v for p in CONSUMABLE_PROPS) or CONSUMABLE_RX.search(k) or k in EATEN: return False
    if re.match(r'^unfinished_(helmet|chestplate|leggings|boots)$', k): return False   # (armour pieces: drawn as worn)
    if 'mobHead' in v: return False   # (the creature's own head: test_lowpoly_goods lists it)
    if any(p in v for p in ARMOUR_PROPS): return False
    if isinstance(v.get('garment'), dict) and v['garment'].get('slot') in SHELL_SLOTS: return False
    if k in TOOL_KEYS or ('tool' in v and k not in TOOLS_OURS): return False
    if k.endswith('_head'):
        base = k[:-5]
        kind = base.rsplit('_', 1)[-1]
        if kind in HEAD_KINDS: return False
    return True


# ------------------------------------------------------------------ the pictures
class Pictures:
    def __init__(self, d):
        self.d = d
        self.pm = {e[0]: e for e in json.loads((d / 'packmap.json').read_text())}
        self.tj = json.loads((d / 'tiles.json').read_text())
        self.pack = d / 'resourcepacks' / 'DokuQuest Base' / 'assets' / 'minecraft' / 'textures'

    def path(self, icon):
        e = self.pm.get(icon)
        for n in (e[2] if e else []) + [icon]:
            for sub in ('item', 'block'):
                p = self.pack / sub / (n + '.png')
                if p.exists(): return p
        if icon in self.tj['names']:
            p = self.d / self.tj['files'][self.tj['names'][icon]]
            if p.exists(): return p
        return None

    def mask(self, icon):
        p = self.path(icon)
        if not p: return None
        im = Image.open(p).convert('RGBA')
        w = im.width
        im = im.crop((0, 0, w, w))
        px = im.load()
        return w, [[px[i, j][3] >= 128 for i in range(w)] for j in range(w)]


def analyse(m):
    """pieces (8-connected, sizes), the biggest's elongation and how much of its box it fills"""
    R, g = m
    seen = [[False] * R for _ in range(R)]
    pieces = []
    for j in range(R):
        for i in range(R):
            if not g[j][i] or seen[j][i]: continue
            q = [(i, j)]; seen[j][i] = True; k = 0
            while k < len(q):
                x, y = q[k]; k += 1
                for dy in (-1, 0, 1):
                    for dx in (-1, 0, 1):
                        nx, ny = x + dx, y + dy
                        if 0 <= nx < R and 0 <= ny < R and g[ny][nx] and not seen[ny][nx]:
                            seen[ny][nx] = True; q.append((nx, ny))
            pieces.append(q)
    pieces.sort(key=len, reverse=True)
    if not pieces: return None
    big = pieces[0]
    n = len(big)
    mx = sum(p[0] for p in big) / n; my = sum(p[1] for p in big) / n
    cxx = sum((p[0] - mx) ** 2 for p in big) / n; cyy = sum((p[1] - my) ** 2 for p in big) / n; cxy = sum((p[0] - mx) * (p[1] - my) for p in big) / n
    import math
    tr = cxx + cyy; det = cxx * cyy - cxy * cxy
    l1 = tr / 2 + math.sqrt(max(0, tr * tr / 4 - det)); l2 = tr / 2 - math.sqrt(max(0, tr * tr / 4 - det))
    elong = math.sqrt(l1 / max(l2, 1e-3))
    xs = [p[0] for p in big]; ys = [p[1] for p in big]
    fill = n / ((max(xs) - min(xs) + 1) * (max(ys) - min(ys) + 1))
    sizable = [p for p in pieces if len(p) >= max(2, n * 0.15)]
    return {'R': R, 'pieces': len(sizable), 'elong': elong, 'fill': fill, 'n': n}


def classify(v, pics):
    k = v['key']
    if k in HAND: return dict(HAND[k]), 'hand'
    if 'pottery' in v or 'mold' in v: return {'f': 'pottery'}, 'name'
    if 'boat' in v or 'cart' in v: return {'f': 'vehicle'}, 'name'
    if 'backpack' in v: return dict(BACKPACK), 'name'
    for rx, spec in NAME:
        if re.search(rx, k): return dict(spec), 'name'
    m = pics.mask(v['icon'])
    a = analyse(m) if m else None
    if not a: return {'f': 'relief', 'p': 'dome'}, 'none'
    if a['pieces'] >= 3: return {'f': 'relief', 'p': 'pillow'}, 'picture'
    if a['elong'] > 3.2 and a['fill'] < 0.5: return {'f': 'lathe', 'along': True, 'sides': 6}, 'picture'
    if a['fill'] > 0.8: return {'f': 'relief', 'p': 'slab'}, 'picture'
    return {'f': 'relief', 'p': 'dome'}, 'picture'


def main(d, report):
    items = json.loads((d / 'items.json').read_text())
    pics = Pictures(d)
    n = 0; by = {}; how = {}
    for k, v in items.items():
        if not ours(v):
            v.pop('lpGoods', None)
            continue
        spec, src = classify(v, pics)
        v['lpGoods'] = spec
        n += 1
        by[spec['f'] + ('/' + spec['p'] if 'p' in spec else '')] = by.get(spec['f'] + ('/' + spec['p'] if 'p' in spec else ''), 0) + 1
        how[src] = how.get(src, 0) + 1
        if report: print('%-40s %-8s %s' % (k, src, json.dumps(spec)))
    (d / 'items.json').write_text(json.dumps(items, separators=(',', ':'), ensure_ascii=False))
    print('items_lowpoly_goods: %d goods items; families %s; classed by %s' % (n, json.dumps(dict(sorted(by.items()))), json.dumps(how)))


if __name__ == '__main__':
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    main(pathlib.Path(args[0] if args else 'data'), '--report' in sys.argv)
