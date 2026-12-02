#!/usr/bin/env python3
"""tools/port/far_life.py — the far worlds' own land and life (stream 7: every rolled world its own place).

What it makes, all painted from the DokuQuest Base pack's own pictures (its block and leaf tiles), turned to the pack's own
colour ramps (data/space/palettes.json: every ramp read from a pack picture), so nothing here is a new hand:
  - alien ground: sward (the pack's grass top and its side), moss, fungal sward (the pack's mycelium), crust (the pack's
    tuff), sand (the pack's sand) and ash (the pack's coarse dirt), each in the colour families a world can have (green,
    olive, teal, blue, purple, pink, red, orange, yellow, pale, dark). A rolled world takes these where the home world's
    Nether and End tiles stood (gen/far_life.cpp); its grass, moss and sand are its own colour;
  - plants: the far plant kit's species (blades, fronds, blooms, bulbs, shrubs, spined columns, fungi, tendrils, sponges,
    glowing horns, pods) in every family, each from its own pack picture (short grass, fern, allium, beetroots, dead bush,
    cactus, crimson fungus, twisting vines, sponge, pitcher crop) with its leaves in the family's leaf ramp and its flowers,
    caps and glows in the family's accent and glow ramps;
  - trees: a round-crowned broadleaf (the pack's oak log and oak leaves), a tiered conifer (spruce), a flat-topped
    umbrella tree (acacia), each crown leaf clumps on twigs cut from the pack's leaf picture (render/mesh_flora.cpp
    "tree"), and a giant fungus (the pack's mushroom stem and red mushroom block), in every family;
  - crystals in every family (the pack's amethyst), and the land's stones, rocks, boulders and spires in every rock a world
    is made of, each the pack's own picture of that rock (no recolour: the rock is the rock);
  - data/space/far_life.json: the families and their blocks, which ground a world takes for which home ground, which
    plants grow on which kind of world (weights and how many to a chunk at full growth), the decor by kind of world, the
    creature bodies by role and domain, the boss table, storm and hazard timings (the references' numbers), and the blocks
    no rolled world may show.
Idempotent: run it alone on data/ (then ninja copies data/ to build/).

  python3 tools/port/far_life.py [data]"""
import copy, json, pathlib, sys
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from PIL import Image
from starting_system import Pack, lum, mix, clamp, greenish

OWN = 'farLife'   # (the key on everything this script owns)

# ------------------------------------------------------------------ the pack's ramps
def hexrgb(h): return (int(h[1:3], 16), int(h[3:5], 16), int(h[5:7], 16))
class Ramps:
    def __init__(self, d):
        self.k = json.loads((d / 'space' / 'palettes.json').read_text())['kinds']
    def get(self, kind, name):
        for s in self.k[kind]['swatches']:
            if s['name'] == name: return [hexrgb(h) for h in s['ramp']]
        raise SystemExit('far_life.py: no swatch %s/%s in palettes.json' % (kind, name))
    def swatches(self, kind): return self.k[kind]['swatches']

def ramp_at(r, k):
    k = max(0.0, min(1.0, k)) * (len(r) - 1)
    i = min(len(r) - 2, int(k)); t = k - i
    return mix(r[i], r[i + 1], t)

def paint(im, ramp, mask=None, lift=0.0, keep_dark=0):
    """the picture's pixels (those mask passes; all, if none) turned along the ramp by how light each is among them (the
    pack's own way: its grey grass and leaves take their colour so); lift: the whole ramp moved toward its light end"""
    im = im.convert('RGBA').copy(); px = im.load(); W, H = im.size
    sel = [(x, y) for y in range(H) for x in range(W) if px[x, y][3] > 0 and (mask is None or mask(x, y, px[x, y]))]
    if not sel: return im
    ls = sorted(lum(px[x, y]) for x, y in sel)
    lo, hi = ls[int(len(ls) * 0.03)], ls[min(len(ls) - 1, int(len(ls) * 0.98))]
    for x, y in sel:
        c = px[x, y]; l = lum(c)
        if l < keep_dark: continue   # (an outline stays an outline)
        k = (l - lo) / max(1.0, hi - lo)
        k = lift + (1 - lift) * k
        o = ramp_at(ramp, k)
        px[x, y] = (clamp(o[0]), clamp(o[1]), clamp(o[2]), c[3])
    return im

def paint_by(im, rules):
    """each pixel by the first rule its colour passes: [(test(rgba), ramp, lift)]"""
    out = im.convert('RGBA').copy(); src = out.copy().load()
    done = set()
    for test, ramp, lift in rules:
        sel = lambda x, y, c, t=test: (x, y) not in done and t(src[x, y])
        W, H = out.size
        mine = {(x, y) for y in range(H) for x in range(W) if src[x, y][3] > 0 and (x, y) not in done and test(src[x, y])}
        if mine:
            out = paint(out, ramp, (lambda x, y, c, m=mine: (x, y) in m), lift)
            done |= mine
    return out

# ------------------------------------------------------------------ the colour families
# each: two swards (a and b), its leaves, its accent (flowers, caps, fruit), its glow; (palette kind, swatch name)
FAMILIES = {
    'green':  {'turf': [('foliage', 'map_111_79'), ('foliage', 'map_207_175')], 'leaf': ('leaf', 'mangrove_leaves_31_31'), 'accent': ('flower', 'pink_tulip'), 'glow': ('glow', 'redstone_lamp_on'), 'bark': ('oak', 'spruce', 'acacia')},
    'olive':  {'turf': [('foliage', 'map_239_15'), ('moss', 'green_bitter_sprouts')], 'leaf': ('leaf', 'mangrove_leaves_223_31'), 'accent': ('flower', 'tiger_lily'), 'glow': ('glow', 'jack_o_lantern')},
    'teal':   {'turf': [('leaf_alien', 'warped_nylium_top'), ('leaf_alien', 'warped_wart_block')], 'leaf': ('leaf_alien', 'twisting_vines'), 'accent': ('glow', 'shroomlight'), 'glow': ('eye', 'sea_lantern')},
    'blue':   {'turf': [('coral', 'tube_coral_block'), ('glow', 'glow_lichen')], 'leaf': ('coral', 'tube_coral'), 'accent': ('coral', 'horn_coral_block'), 'glow': ('eye', 'diamond_block')},
    'purple': {'turf': [('leaf_alien', 'amethyst_block'), ('coral', 'bubble_coral_block')], 'leaf': ('leaf_alien', 'chorus_plant'), 'accent': ('flower', 'golden_dandelion'), 'glow': ('glow', 'amethyst_cluster')},
    'pink':   {'turf': [('leaf_alien', 'brain_coral_block'), ('leaf_bright', 'cherry_leaves')], 'leaf': ('coral', 'brain_coral'), 'accent': ('flower', 'blue_orchid'), 'glow': ('membrane', 'axolotl_lucy')},
    'red':    {'turf': [('leaf_alien', 'crimson_nylium_top'), ('moss', 'red_moss_block')], 'leaf': ('leaf_bright', 'dead_red_poplar_leaves'), 'accent': ('flower', 'golden_dandelion'), 'glow': ('eye', 'redstone_block')},
    'orange': {'turf': [('leaf_bright', 'orange_poplar_leaves'), ('leaf_bright', 'dead_yellow_poplar_leaves')], 'leaf': ('leaf_bright', 'dead_orange_poplar_leaves'), 'accent': ('flower', 'cornflower'), 'glow': ('glow', 'glowstone')},
    'yellow': {'turf': [('coral', 'horn_coral_block'), ('glow', 'redstone_lamp_on')], 'leaf': ('coral', 'horn_coral'), 'accent': ('flower', 'allium'), 'glow': ('eye', 'gold_block')},
    'pale':   {'turf': [('leaf_bright', 'cloud_leaves'), ('leaf_bright', 'pale_oak_leaves')], 'leaf': ('leaf_dead', 'dead_birch_leaves'), 'accent': ('flower', 'blue_orchid'), 'glow': ('eye', 'sea_lantern')},
    'dark':   {'turf': [('leaf_alien', 'twisting_vines'), ('membrane', 'glow_squid')], 'leaf': ('membrane', 'squid'), 'accent': ('glow', 'verdant_froglight_side'), 'glow': ('membrane', 'allay')},
}
FAM_NAME = {'green': 'Green', 'olive': 'Olive', 'teal': 'Teal', 'blue': 'Blue', 'purple': 'Violet', 'pink': 'Rose', 'red': 'Crimson',
            'orange': 'Amber', 'yellow': 'Gold', 'pale': 'Pale', 'dark': 'Dusk'}

# ------------------------------------------------------------------ blocks: grounds
def ground_block(key, like, name, tex, **more):
    b = copy.deepcopy(like)
    for k in ('id', 'tint', 'planetLife', OWN, 'aliases'): b.pop(k, None)
    b.update({'key': key, 'name': name, 'tex': tex, 'natural': True, 'terrain': True, OWN: True, 'farGround': True, 'landTurn': True})
    b.update(more)
    return b

def grounds(P, R, bk):
    made, blocks, fam_out = {}, [], {}
    gtop, gside, gover = P.pic('block/grass_block_top'), P.pic('block/grass_block_side'), P.pic('block/grass_block_side_overlay')
    myc, moss, tuff = P.pic('block/mycelium_top'), P.pic('block/moss_block'), P.pic('block/tuff')
    op = gover.load()
    for fam, F in FAMILIES.items():
        out = fam_out.setdefault(fam, {})
        out['turf'] = []
        for i, src in enumerate(F['turf']):
            r = R.get(*src); ab = 'ab'[i]
            key = 'far_turf_%s_%s' % (fam, ab)
            made['block/%s_top' % key] = paint(gtop, r)
            side = gside.copy(); sp = side.load(); ov = paint(gover, r).load()
            for y in range(side.size[1]):
                for x in range(side.size[0]):
                    if op[x, y][3] > 0: sp[x, y] = ov[x, y]
            made['block/%s_side' % key] = side
            blocks.append(ground_block(key, bk['grass'], '%s Sward' % FAM_NAME[fam], {'top': key + '_top', 'bottom': 'dirt', 'side': key + '_side'}))
            out['turf'].append(key)
        r = R.get(*F['turf'][0])
        key = 'far_moss_%s' % fam
        made['block/' + key] = paint(moss, r)
        blocks.append(ground_block(key, bk['moss_block'], '%s Moss' % FAM_NAME[fam], key, drop=key)); out['moss'] = key
        key = 'far_mycel_%s' % fam
        made['block/%s_top' % key] = paint(myc, R.get(*F['turf'][1]))
        blocks.append(ground_block(key, bk['mycelium'], '%s Fungal Sward' % FAM_NAME[fam], {'top': key + '_top', 'bottom': 'dirt', 'side': 'far_turf_%s_b_side' % fam}))
        out['mycel'] = key
        key = 'far_crust_%s' % fam
        made['block/' + key] = paint(tuff, R.get(*F['turf'][1]), lift=0.1)
        blocks.append(ground_block(key, bk['tuff'], '%s Crust' % FAM_NAME[fam], key, drop=key)); out['crust'] = key
    # sands: the pack's sand along every sand and dust ramp of the palettes (each its own colour, near twins dropped)
    sand = P.pic('block/sand')
    sands, seen = [], []
    for kind in ('sand', 'dust'):
        for s in R.swatches(kind):
            r = [hexrgb(h) for h in s['ramp']]
            m = r[2]
            if any(sum(abs(m[i] - o[i]) for i in range(3)) < 30 for o in seen): continue
            seen.append(m)
            key = 'far_sand_%d' % len(sands)
            made['block/' + key] = paint(sand, r)
            blocks.append(ground_block(key, bk['sand'], '%s Sand' % s['name'].replace('_', ' ').title().replace('Concrete Powder', 'Dust'), key, drop=key))
            sands.append({'block': key, 'tags': s['tags'], 'from': s['name']})
    # a volcanic world's flats: the pack's smooth basalt (its fine grain, not the basalt top's big scales); a toxic world's
    # mire: the pack's finer-grained grounds (its cracked packed mud, its clay, its moss) along the mud ramps, never the
    # mud's own fist-sized cobbles, three to a block, that read as great scales over a plain
    made['block/far_basalt'] = P.pic('block/smooth_basalt')
    blocks.append(ground_block('far_basalt', bk['smooth_basalt'] if 'smooth_basalt' in bk else bk['basalt'], 'Basalt Flats', 'far_basalt', drop='smooth_basalt' if 'smooth_basalt' in bk else 'basalt'))
    mires = []
    for i, (pic, name) in enumerate((('packed_mud', 'mud'), ('clay', 'packed_mud'), ('moss_block', 'muddy_mangrove_roots_top'))):
        key = 'far_mire_%d' % i
        made['block/' + key] = paint(P.pic('block/' + pic), R.get('mud', name), lift=0.05)
        blocks.append(ground_block(key, bk['mud'], 'Mire', key, drop='mud'))
        mires.append(key)
    # ash: where the home soul soil stood, the pack's gravel (fine cinders) in the dark rocks' ramps
    ash = []
    for name in ('basalt_side', 'tuff'):
        key = 'far_ash_%d' % len(ash)
        made['block/' + key] = paint(P.pic('block/gravel'), R.get('rock_dark', name))
        blocks.append(ground_block(key, bk['coarse_dirt'], 'Ash Soil', key, drop=key))
        ash.append(key)
    return made, blocks, fam_out, sands, ash, mires

# ------------------------------------------------------------------ blocks: plants, trees, crystals
def plant_block(key, shape, tex, name, drop, plant, solid=False, count=(1, 1), chance=None, **more):
    b = {'render': 1 if solid else 3, 'solid': solid, 'opaque': False, 'replaceable': False, 'hardness': 0.4 if solid else 0, 'tool': 'axe' if solid else None,
         'sound': 'wood' if solid else 'grass', 'name': name, 'tex': tex, 'organic': True, 'organicShape': shape, 'drop': drop, 'dropCount': list(count),
         'needsSupport': True, 'natural': True, 'planetFlora': True, 'plant': plant, OWN: True, 'light': 0, 'lightAtt': 0, 'tier': 0, 'key': key}
    if chance is not None: b['dropChance'] = chance
    b.update(more)
    return b

# the plant kit's species on the far worlds: picture (pack), how its colours go (leaf / accent / glow by pixel), its shape,
# its plan's numbers, its drop
def two(leaf_test):
    return leaf_test
SPECIES = {
    'blades':    {'pic': 'short_grass', 'paint': 'leaf', 'shape': 'grass', 'plant': {'plan': 'tuft', 'leaf': 'blade', 'head': 'none', 'count': [8, 12], 'height': [0.3, 0.7]},
                  'name': 'Blades', 'drop': 'dry_grass', 'chance': 0.15},
    'frond':     {'pic': 'fern', 'paint': 'leaf', 'shape': 'frond', 'plant': {'plan': 'rosette', 'leaf': 'frond', 'head': 'none', 'count': [5, 8], 'height': [0.8, 1.3], 'heads': 0, 'scale': [1.0, 1.3]},
                  'name': 'Frond', 'drop': 'stick', 'chance': 0.5},
    'bloom':     {'pic': 'allium', 'paint': 'two', 'shape': 'flower', 'plant': {'plan': 'rosette', 'leaf': 'blade', 'head': 'flower', 'count': 4, 'height': [0.35, 0.65], 'heads': [1, 3]},
                  'name': 'Bloom', 'drop': 'pink_dye'},
    'bulb':      {'pic': 'beetroots_stage3', 'paint': 'two', 'shape': 'bulb', 'plant': {'plan': 'rosette', 'leaf': 'broad', 'head': 'bulb', 'count': [4, 6], 'height': [0.25, 0.4], 'heads': 1},
                  'name': 'Bulb', 'drop': 'star_bulb', 'count': (1, 2)},
    'shrub':     {'pic': 'dead_bush', 'paint': 'leaf', 'shape': 'scrub', 'plant': {'plan': 'bush', 'leaf': 'lump', 'head': 'none', 'count': [5, 8], 'height': [0.35, 0.7], 'scale': [0.9, 1.3]},
                  'name': 'Shrub', 'drop': 'stick', 'count': (1, 2)},
    'spines':    {'pic': 'cactus_side', 'paint': 'two', 'shape': 'spines', 'plant': {'plan': 'column', 'head': 'crown', 'sway': False}, 'solid': True,
                  'name': 'Spined Column', 'drop': 'spine_flesh', 'count': (1, 2)},
    'fungus':    {'pic': 'crimson_fungus', 'paint': 'cap', 'shape': 'fungus', 'plant': {'plan': 'stalk', 'head': 'cap', 'sway': False}, 'solid': True,
                  'name': 'Fungal Stalk', 'drop': 'fungal_mould', 'count': (1, 2), 'light': 3},
    'tendril':   {'pic': 'twisting_vines', 'paint': 'leaf', 'shape': 'tendril', 'plant': {'plan': 'curls', 'head': 'glow', 'count': [3, 5], 'height': [1.0, 1.6], 'curl': [2.4, 3.4], 'width': 0.7},
                  'name': 'Tendril', 'drop': 'string', 'chance': 0.6},
    'sponge':    {'pic': 'sponge', 'paint': 'leaf', 'shape': 'sponge', 'plant': {'plan': 'mound', 'head': 'none', 'sway': False}, 'solid': True,
                  'name': 'Sponge Mound', 'drop': 'fungal_mould'},
    'glowhorn':  {'pic': 'twisting_vines', 'paint': 'glow', 'shape': 'glowcurve', 'plant': {'plan': 'curls', 'head': 'glow', 'count': [3, 6], 'height': [0.6, 1.2], 'curl': [1.1, 1.6], 'width': 1.2},
                  'name': 'Glow Horn', 'drop': 'glowstone_dust', 'count': (1, 2), 'light': 10},
    'pod':       {'pic': 'pitcher_crop_side', 'paint': 'two', 'shape': 'pod', 'plant': {'plan': 'rosette', 'leaf': 'broad', 'head': 'pod', 'count': 4, 'height': 0.22, 'heads': 1, 'scale': [1.0, 1.4]},
                  'name': 'Pod', 'drop': 'slime_ball', 'count': (1, 2), 'light': 4},
}
# the trees: bark (the pack's log), leaves (its leaf picture), the crown's form (render/mesh_flora.cpp "tree")
TREES = {
    'round':    {'bark': 'oak_log', 'leaves': 'oak_leaves', 'crown': 'round', 'stack': [3, 5], 'name': 'Broadleaf', 'drop': 'stick'},
    'tiers':    {'bark': 'spruce_log', 'leaves': 'spruce_leaves', 'crown': 'tiers', 'stack': [4, 6], 'name': 'Spire Tree', 'drop': 'stick'},
    'umbrella': {'bark': 'acacia_log', 'leaves': 'acacia_leaves', 'crown': 'umbrella', 'stack': [3, 5], 'name': 'Parasol Tree', 'drop': 'stick'},
}

def flora(P, R):
    made, blocks, fam_out = {}, [], {}
    for fam, F in FAMILIES.items():
        leaf, accent, glow = R.get(*F['leaf']), R.get(*F['accent']), R.get(*F['glow'])
        # (the leaf ramps of the darkest leaves are dark as the pack's home leaves are; a plant on the ground reads lighter)
        out = fam_out.setdefault(fam, {'flora': {}, 'trees': {}})
        for sp, S in SPECIES.items():
            pic = P.pic('block/' + S['pic'])
            if S['paint'] == 'leaf': im = paint(pic, leaf, lift=0.15)
            elif S['paint'] == 'glow': im = paint_by(pic, [(lambda c: lum(c) > 110, glow, 0.35), (lambda c: True, leaf, 0.1)])
            elif S['paint'] == 'cap': im = paint_by(pic, [(lambda c: lum(c) > 140, mix_ramp(accent, leaf), 0.3), (lambda c: True, accent, 0.0)])
            else: im = paint_by(pic, [(lambda c: greenish(c) or (abs(c[0] - c[1]) < 8 and abs(c[1] - c[2]) < 8), leaf, 0.15), (lambda c: True, accent, 0.1)])
            key = 'far_%s_%s' % (sp, fam)
            made['block/' + key] = im
            more = {}
            if S.get('light'): more['light'] = S['light']
            b = plant_block(key, S['shape'], key, '%s %s' % (FAM_NAME[fam], S['name']), S['drop'], copy.deepcopy(S['plant']), solid=S.get('solid', False),
                            count=S.get('count', (1, 1)), chance=S.get('chance'), **more)
            blocks.append(b); out['flora'][sp] = key
        for tk, T in TREES.items():
            key = 'far_tree_%s_%s' % (tk, fam)
            made['block/%s_leaf' % key] = paint(P.pic('block/' + T['leaves']), leaf, lift=0.2)
            made['block/%s_bark' % key] = P.pic('block/' + T['bark'])
            b = plant_block(key, 'tree', {'side': key + '_bark', 'top': key + '_leaf', 'bottom': key + '_bark'}, '%s %s' % (FAM_NAME[fam], T['name']), T['drop'],
                            {'plan': 'tree', 'crown': T['crown'], 'sway': True}, solid=True, count=(1, 3))
            b['sound'] = 'wood'
            blocks.append(b); out['trees'][tk] = key
        # a giant fungus: the pack's mushroom stem under its cap, a few blocks high
        key = 'far_tree_cap_%s' % fam
        made['block/%s' % key] = paint_by(P.pic('block/red_mushroom_block'), [(lambda c: lum(c) > 170, mix_ramp(accent, glow), 0.4), (lambda c: True, accent, 0.0)])
        b = plant_block(key, 'fungus', key, '%s Giant Fungus' % FAM_NAME[fam], 'fungal_mould', {'plan': 'stalk', 'head': 'cap', 'sway': False, 'scale': [1.6, 2.4]}, solid=True,
                        count=(1, 3), light=5)
        blocks.append(b); out['trees']['cap'] = key
        # crystals: the pack's amethyst in the family's glow
        key = 'far_crystal_%s' % fam
        made['block/' + key] = paint(P.pic('block/amethyst_block'), glow, lift=0.2)
        b = {'key': key, 'render': 1, 'solid': True, 'opaque': False, 'replaceable': False, 'tool': 'pickaxe', 'sound': 'glass', 'name': '%s Crystal Formation' % FAM_NAME[fam], 'tex': key,
             'organic': True, 'organicShape': 'formation', 'drop': 'amethyst_shard', 'dropCount': [1, 3], 'hardness': 1.5, 'needsSupport': True, 'natural': True,
             'planetDecor': True, 'light': 7, 'lightAtt': 0, 'tier': 0, 'rock': {'scale': [0.8, 1.4]}, OWN: True}
        blocks.append(b); out['crystal'] = key
    return made, blocks, fam_out

def mix_ramp(a, b):
    return [mix(a[i], b[i], 0.5) for i in range(4)]

# ------------------------------------------------------------------ blocks: decor in every rock
# (material: the tile, what it drops, its rough/flat/sides look)
ROCKS = {
    'stone': ('stone', 'cobblestone', 0.18), 'andesite': ('andesite', 'andesite', 0.16), 'granite': ('granite', 'granite', 0.14), 'tuff': ('tuff', 'tuff', 0.22),
    'basalt': ('basalt', 'basalt', 0.08), 'calcite': ('calcite', 'calcite', 0.2), 'blackstone': ('blackstone', 'blackstone', 0.26), 'terracotta': ('terracotta', 'terracotta', 0.1),
    'red_sandstone': ('red_sandstone_side', 'red_sandstone', 0.12), 'sandstone': ('sandstone_side', 'sandstone', 0.12), 'dacite': ('dacite', 'dacite', 0.16),
    'rhyolite': ('rhyolite', 'rhyolite', 0.16), 'slate': ('slate', 'slate', 0.1), 'regolith': ('regolith', 'regolith', 0.25), 'ice': ('packed_ice', 'packed_ice', 0.08),
    'pumice': ('pumice', 'pumice', 0.3),
}
def decor_blocks(names):
    blocks, out = [], {}
    def d(key, shape, tex, name, solid, drop, count, hard, rock, **more):
        b = {'key': key, 'render': 1 if solid else 3, 'solid': solid, 'opaque': False, 'replaceable': False, 'tool': 'pickaxe', 'sound': 'stone', 'name': name, 'tex': tex,
             'organic': True, 'organicShape': shape, 'drop': drop, 'dropCount': list(count), 'hardness': hard, 'needsSupport': True, 'natural': True, 'planetDecor': True,
             'light': 0, 'lightAtt': 0, 'tier': 0, 'rock': rock, OWN: True}
        b.update(more); blocks.append(b)
    for m, (tex, drop, rough) in ROCKS.items():
        if tex not in names: raise SystemExit('far_life.py: no tile %s' % tex)
        nm = m.replace('_', ' ').title()
        d('far_stones_' + m, 'rocks', tex, nm + ' Stones', False, drop, (1, 1), 0.4, {'count': [2, 7], 'rough': rough, 'flat': 0.8}, tool='shovel')
        d('far_rock_' + m, 'rock', tex, nm + ' Rock', False, drop, (1, 1), 1.0, {'scale': [0.8, 1.3], 'rough': rough, 'flat': 0.75, 'sides': 7})
        d('far_boulder_' + m, 'boulder', tex, nm + ' Boulder', True, drop, (2, 4), 2.0, {'scale': [0.9, 1.4], 'rough': rough * 0.8, 'flat': 0.8, 'sides': 8, 'satellites': 0.6})
        d('far_spire_' + m, 'spire', tex, nm + ' Spire', True, drop, (1, 1), 1.5, {'scale': [0.8, 1.2], 'rough': rough * 0.7, 'sides': 7})
        out[m] = {'stones': 'far_stones_' + m, 'rock': 'far_rock_' + m, 'boulder': 'far_boulder_' + m, 'spire': 'far_spire_' + m}
    return blocks, out

# ------------------------------------------------------------------ the far life table (gen/far_life.cpp reads it)
# which colour families each kind of world grows in (weights), which home ground becomes which of the world's own, its plants
# (species: [weight, plants a chunk at full growth]), its decor (the rock kit's kind and the rocks it's made of), how many
# kinds of plant it keeps by flora level
BIOMES = {
    'lush':     {'families': {'green': 3, 'olive': 2, 'teal': 1.5, 'yellow': 1, 'blue': 0.5, 'pink': 0.4, 'red': 0.3, 'purple': 0.3},
                 'flora': {'blades': [6, 60], 'frond': [3, 6], 'bloom': [3, 5], 'bulb': [1, 1.5], 'shrub': [2, 3], 'pod': [1, 1.2], 'tree_round': [3, 1.4], 'tree_tiers': [1.5, 1.2], 'tree_umbrella': [1.2, 0.9]},
                 'decor': 'living'},
    'arid':     {'families': {'olive': 2, 'yellow': 2, 'orange': 2, 'red': 1, 'pale': 0.6},
                 'flora': {'blades': [4, 30], 'shrub': [4, 5], 'spines': [4, 1.5], 'bloom': [1.5, 3], 'tree_umbrella': [1, 0.5]}, 'decor': 'dust'},
    'frozen':   {'families': {'pale': 3, 'teal': 2, 'blue': 2, 'green': 0.6, 'purple': 0.6},
                 'flora': {'blades': [4, 30], 'shrub': [3, 4], 'frond': [1.5, 2], 'tree_tiers': [2, 1], 'bloom': [0.6, 1.5]}, 'decor': 'frost'},
    'ocean':    {'families': {'green': 2, 'teal': 2, 'blue': 1, 'yellow': 1, 'pink': 0.6},
                 'flora': {'blades': [5, 50], 'frond': [3, 5], 'bloom': [2, 4], 'pod': [2, 2], 'tree_round': [1.2, 1], 'tree_umbrella': [1.2, 0.8]}, 'decor': 'living'},
    'volcanic': {'families': {'dark': 2, 'red': 2, 'orange': 2, 'yellow': 1},
                 'flora': {'blades': [3, 18], 'shrub': [4, 3], 'glowhorn': [2, 1.2], 'pod': [1.5, 0.8], 'spines': [1, 0.6]}, 'decor': 'volcanic'},
    'toxic':    {'families': {'olive': 2, 'yellow': 2, 'teal': 1.5, 'purple': 1.5, 'green': 1},
                 'flora': {'blades': [4, 36], 'fungus': [3, 2.5], 'tendril': [3, 3], 'sponge': [2, 1.2], 'pod': [1, 1], 'tree_cap': [1.5, 0.5]}, 'decor': 'living'},
    'crystal':  {'families': {'purple': 2, 'blue': 2, 'teal': 2, 'pale': 2, 'pink': 1},
                 'flora': {'glowhorn': [3, 2], 'bloom': [1.5, 2], 'shrub': [1.5, 2], 'blades': [2, 14]}, 'decor': 'crystal'},
    'fungal':   {'families': {'purple': 2, 'pink': 2, 'red': 2, 'orange': 1.5, 'teal': 1},
                 'flora': {'fungus': [4, 3], 'tree_cap': [3, 0.8], 'sponge': [2, 1.5], 'tendril': [2, 2.5], 'blades': [2, 24], 'bloom': [1, 2]}, 'decor': 'living'},
    'barren':   {'families': {'pale': 1, 'dark': 1, 'olive': 0.5},
                 'flora': {'shrub': [2, 1.5], 'blades': [1, 6], 'spines': [0.6, 0.4]}, 'decor': 'airless'},
    'dead':     {'families': {'dark': 1, 'pale': 1}, 'flora': {'shrub': [1, 0.8]}, 'decor': 'airless'},
    'exotic':   {'families': {'teal': 1, 'blue': 1, 'purple': 1, 'pink': 1, 'red': 1, 'orange': 1, 'yellow': 1, 'dark': 1},
                 'flora': {'tendril': [2, 2.5], 'glowhorn': [2, 1.5], 'pod': [2, 1.5], 'bloom': [2, 3], 'fungus': [1, 1], 'tree_umbrella': [1, 0.6], 'sponge': [1, 1], 'blades': [2, 20]},
                 'decor': 'odd'},
}
# a sub-type's own leaning (the reference's: a jungle world thick with trees, a flower world, a giant world's big props)
SUBTYPES = {
    'jungle': {'trees': 3.0, 'flora': 1.3}, 'flowers': {'bloom': 3.0}, 'swamp': {'pod': 2.0, 'frond': 2.0, 'trees': 0.6}, 'giant': {'trees': 1.6, 'scale': 1.5},
    'rocky': {'decor': 2.0, 'flora': 0.7}, 'ruins': {'decor': 1.3}, 'dunes': {'flora': 0.6}, 'spires': {'decor': 1.6}, 'pillars': {'decor': 1.6}, 'glacier': {'flora': 0.5},
    'spores': {'fungus': 2.0, 'sponge': 2.0}, 'eggs': {'pod': 2.0}, 'tendrils': {'tendril': 3.0}, 'noxious': {'flora': 1.2}, 'mushrooms': {'fungus': 2.0, 'tree_cap': 2.0},
    'bubbles': {'pod': 2.5}, 'spikes': {'decor': 1.5}, 'glowing': {'glowhorn': 3.0}, 'lava': {'flora': 0.5}, 'burnt': {'flora': 0.4}, 'hives': {'decor': 1.4},
    'islands': {'trees': 1.5}, 'reefs': {'pod': 2.0, 'bloom': 1.5}, 'frozen_sea': {'flora': 0.6}, 'hot_sea': {'flora': 0.8}, 'lattice': {'glowhorn': 2.0},
    'shards': {'decor': 2.0}, 'contours': {'flora': 1.0}, 'bone_spires': {'decor': 1.5}, 'gardens': {'bloom': 3.0, 'flora': 1.4}, 'frozen': {'flora': 0.5},
}
# how many kinds of plant a world keeps, by flora level (dead, low, mid, full), and how thick: plants a chunk x the level's
KINDS_BY_LEVEL = [[0, 0], [3, 4], [4, 5], [5, 7]]
# the rock kit's densities a chunk by kind of world (the references' counts; planet_life.py's byKind for the first four)
DECOR = {
    'airless':  {'stones': 11, 'rock': 5, 'boulder': 0.8, 'spire': 0.1, 'wreck': 0.04},
    'dust':     {'stones': 9, 'rock': 2.5, 'boulder': 0.4, 'spire': 0.35, 'ribs': 0.2, 'skull': 0.1, 'wreck': 0.03},
    'volcanic': {'stones': 8, 'rock': 3, 'boulder': 0.8, 'spire': 3.0, 'vent': 0.4, 'snag': 0.8},
    'frost':    {'stones': 6, 'rock': 2, 'boulder': 0.5, 'spire': 0.4, 'crystal': 0.15},
    'living':   {'stones': 4, 'rock': 1.5, 'boulder': 0.35, 'spire': 0.08, 'ribs': 0.03},
    'crystal':  {'stones': 5, 'rock': 2, 'boulder': 0.4, 'crystal': 1.6, 'spire': 0.5},
    'odd':      {'stones': 4, 'rock': 1.5, 'boulder': 0.5, 'crystal': 0.6, 'spire': 0.8, 'ribs': 0.1},
}
SHARED_DECOR = {'ribs': 'fossil_ribs', 'skull': 'fossil_skull', 'wreck': 'crashed_probe', 'vent': 'ash_vent', 'snag': 'charred_snag'}
# the home world's ground a rolled world takes as its own: which ground family stands for which home ground name
# (data/space/planet_kinds.json "grounds"); and the blocks no rolled world shows on its land (the Nether's, the End's)
GROUND_FOR = {'grass': 'turf', 'moss': 'moss', 'mycelium': 'mycel', 'warped': 'turf', 'crimson': 'mycel', 'sculk': 'moss', 'end_stone': 'crust',
              'soul': 'ash', 'sand': 'sand', 'red_sand': 'sand'}
BANNED = ['warped_nylium', 'crimson_nylium', 'netherrack', 'end_stone', 'end_stone_bricks', 'sculk', 'soul_soil', 'soul_sand', 'warped_wart_block',
          'nether_wart_block', 'shroomlight', 'crimson_stem', 'warped_stem', 'purpur_block', 'nether_bricks', 'warped_roots', 'crimson_roots', 'nether_sprouts']
# what a world's rock is made of (its top rock layer's block) -> the decor rock
ROCK_OF = {'stone': 'stone', 'slate': 'slate', 'terracotta': 'terracotta', 'granite': 'granite', 'andesite': 'andesite', 'rhyolite': 'rhyolite', 'packed_ice': 'ice',
           'basalt': 'basalt', 'blackstone': 'blackstone', 'sulphuric_rock': 'basalt', 'calcite': 'calcite', 'dacite': 'dacite', 'tuff': 'tuff', 'mud': 'tuff',
           'end_stone': 'calcite', 'regolith': 'regolith', 'pumice': 'pumice', 'red_sandstone': 'red_sandstone', 'sandstone': 'sandstone'}

# ---- creatures (sim/far_species: each a home animal's body we animate, its own pack-hand pictures turned to the world's
# palettes, the kit's parts on it, its size by its role; CREATURES_AND_BOSSES_NOTES 5.1, the reference's role tables) ----
# bodies by role: [key, weight, surface (its palette kind), size class]
BODIES = {
    'grazer':   [['gazelle', 3, 'hide', 'medium'], ['deer', 2, 'fur', 'medium'], ['goat', 2, 'fur', 'medium'], ['moose', 1.5, 'fur', 'large'], ['bison', 1.5, 'fur', 'large'],
                 ['camel', 1.2, 'hide', 'large'], ['cow', 0.6, 'hide', 'large'], ['sheep', 0.4, 'fur', 'medium'], ['llama', 1, 'fur', 'medium'], ['boar', 1.2, 'fur', 'medium'],
                 ['pig', 0.4, 'hide', 'small'], ['donkey', 1, 'fur', 'medium'], ['kangaroo', 1, 'fur', 'medium']],
    'small':    [['rabbit', 3, 'fur', 'tiny'], ['armadillo', 2, 'shell', 'small'], ['raccoon', 1.5, 'fur', 'small'], ['mouse', 1, 'fur', 'tiny'], ['turtle', 1.5, 'shell', 'small'],
                 ['frog', 1.5, 'hide', 'tiny'], ['chicken', 1, 'feather', 'tiny'], ['duck', 1, 'feather', 'tiny']],
    'giant':    [['elephant', 2, 'hide', 'huge'], ['moose', 1, 'fur', 'huge'], ['bison', 1, 'fur', 'huge'], ['camel', 1, 'hide', 'huge']],
    'hunter':   [['wolf', 1, 'fur', 'medium'], ['fox', 2, 'fur', 'small'], ['panther', 1.5, 'fur', 'medium'], ['tiger', 1.2, 'fur', 'large'], ['lion', 1, 'fur', 'large'],
                 ['snow_leopard', 1, 'fur', 'medium'], ['brown_bear', 1, 'fur', 'large'], ['polar_bear', 0.8, 'fur', 'large'], ['crocodile', 1, 'scale', 'large']],
    'crawler':  [['spider', 3, 'chitin', 'medium'], ['scorpion', 2, 'chitin', 'medium'], ['lobster', 1.2, 'shell', 'small'], ['cave_spider', 1, 'chitin', 'small']],
    'flyer':    [['bat', 2, 'membrane', 'small'], ['silk_moth', 2, 'membrane', 'small'], ['dragonfly', 1.5, 'chitin', 'small'], ['crow', 1.5, 'feather', 'small'],
                 ['seagull', 1.2, 'feather', 'small'], ['bald_eagle', 1, 'feather', 'medium'], ['toucan', 1, 'feather', 'small'], ['dune_skimmer', 1, 'membrane', 'small'],
                 ['storm_ray', 0.6, 'hide', 'large']],
    'swimmer':  [['cod', 3, 'scale', 'tiny'], ['salmon', 2, 'scale', 'small'], ['shark', 1, 'scale', 'large'], ['dolphin', 1, 'hide', 'medium'], ['squid', 1.5, 'membrane', 'small'],
                 ['pufferfish', 1, 'scale', 'tiny'], ['cubozoa', 1, 'membrane', 'small'], ['glow_squid', 1, 'membrane', 'small']],
    'cave':     [['cave_spider', 2, 'chitin', 'small'], ['stone_mite', 2, 'chitin', 'small'], ['green_snake', 1.5, 'scale', 'small'], ['bat', 1.5, 'membrane', 'small'], ['frog', 1, 'hide', 'tiny']],
    'drifter':  [['hydrogen_jellyfish', 2, 'slime', 'small'], ['slime', 1.5, 'slime', 'small'], ['gasbag_drifter', 2, 'membrane', 'medium'], ['aerwhale', 0.8, 'hide', 'large']],
    'rooted':   [['aechor_plant', 1, 'leaf', 'small']],
}
# a world's roster by its kind's ecosystem (the reference's archetypes: role tables and how many of each), and the parts the
# kit puts on its creatures there (weights)
ROSTERS = {
    'default':  {'grazer': [2, 3], 'small': [1, 2], 'hunter': [1, 1], 'flyer': [1, 1], 'cave': [1, 1], 'drifter': [0, 1]},
    'herd':     {'grazer': [2, 3], 'giant': [0, 1], 'hunter': [1, 2], 'flyer': [1, 1], 'cave': [1, 1]},
    'dangerous':{'grazer': [1, 2], 'hunter': [2, 2], 'crawler': [1, 1], 'flyer': [1, 1], 'cave': [1, 1], 'rooted': [0, 1]},
    'sparse':   {'small': [1, 2], 'crawler': [1, 1], 'cave': [1, 1], 'flyer': [0, 1]},
    'alien':    {'drifter': [1, 2], 'crawler': [1, 2], 'grazer': [1, 2], 'flyer': [1, 1], 'rooted': [0, 1], 'cave': [1, 1]},
    'giant':    {'giant': [1, 2], 'grazer': [1, 2], 'hunter': [1, 1], 'flyer': [1, 1], 'cave': [1, 1]},
}
ARCHETYPE_WEIGHTS = {
    'lush': {'default': 1, 'herd': 1.5, 'dangerous': 0.6, 'giant': 0.8, 'alien': 0.3}, 'ocean': {'default': 1.5, 'herd': 1, 'giant': 0.4},
    'arid': {'sparse': 1.5, 'dangerous': 1, 'default': 0.6, 'herd': 0.5}, 'frozen': {'sparse': 1.5, 'herd': 1, 'dangerous': 0.6},
    'volcanic': {'sparse': 1, 'dangerous': 1.5, 'alien': 0.4}, 'toxic': {'dangerous': 1.2, 'alien': 1, 'default': 0.6},
    'crystal': {'alien': 1.5, 'sparse': 1}, 'fungal': {'alien': 1, 'default': 1, 'dangerous': 0.6}, 'barren': {'sparse': 1}, 'dead': {'sparse': 1},
    'exotic': {'alien': 2, 'giant': 0.5},
}
PARTS = {'back': {'none': 2, 'plates': 2, 'spines': 2, 'crystals': 1.2, 'sail': 1, 'shell': 1},
         'crest': {'none': 2, 'horns': 2, 'frill': 1.2, 'feelers': 0.8, 'eyestalks': 1, 'fin': 0.8},
         'face': {'none': 3, 'tusks': 1.2, 'mandibles': 0.8},
         'tail': {'none': 2.5, 'spikes': 1.5}}   # (a club at a tail's end drags mid-stride)
# recombining (the reference's: one body plan's parts on another's): the four-legged bodies whose heads and tails swap
# between them (each one's pictures the game's own, shaped by the body's own shaper), how often, and the stilt-walkers
RECOMBINE = {'bodies': ['gazelle', 'deer', 'moose', 'goat', 'camel', 'bison', 'elephant', 'boar', 'kangaroo', 'donkey', 'rabbit', 'armadillo', 'raccoon',
                        'mouse', 'panther', 'tiger', 'snow_leopard', 'brown_bear', 'polar_bear', 'crocodile', 'fox'],
             'groups': {'hoofed': ['gazelle', 'deer', 'moose', 'goat', 'camel', 'bison', 'elephant', 'donkey', 'boar'], 'cat': ['panther', 'tiger', 'snow_leopard', 'fox'],
                        'bear': ['brown_bear', 'polar_bear'], 'small': ['rabbit', 'armadillo', 'raccoon', 'mouse', 'kangaroo'], 'reptile': ['crocodile']},
             'head': 0.85, 'tail': 0.5, 'stilts': ['gazelle', 'deer', 'camel', 'goat', 'donkey', 'moose'], 'stilt': 0.35,
             'noHead': ['elephant'], 'noTail': ['crocodile', 'kangaroo', 'elephant']}   # (a trunk or a heavy tail drags on a smaller body)
# the size classes' numbers (health and bite at the first danger tier, xp) and the tier multipliers (notes 5.1)
SIZES = {'tiny': [4, 1, 1], 'small': [10, 2, 3], 'medium': [22, 3, 6], 'large': [45, 5, 12], 'huge': [90, 7, 25]}
TIER_HP = [1, 1, 1.5, 2.2, 3.2, 4.5, 6]
TIER_DMG = [1, 1, 1.25, 1.5, 1.8, 2.1, 2.5]
# the boss roll (owner: any world may have one or not, by its seed): its chance by kind of world, the bodies a great one is
# made from, how big (times its body), its health and bite over a huge creature's, and its lair (how far from where you come
# down, the circle that wakes it)
BOSS = {'chance': {'lush': 0.3, 'arid': 0.35, 'frozen': 0.3, 'ocean': 0.2, 'volcanic': 0.45, 'toxic': 0.4, 'crystal': 0.35, 'fungal': 0.35, 'barren': 0.2,
                   'dead': 0.15, 'exotic': 0.5},
        'bodies': [['brown_bear', 2], ['polar_bear', 1], ['crocodile', 1.5], ['scorpion', 1.5], ['spider', 1.2], ['moose', 1], ['bison', 1], ['elephant', 1], ['tiger', 1]],
        'scale': [2.2, 3.2], 'hp': 2.5, 'damage': 2.2, 'lair': [180, 300], 'wake': 14, 'leash': 30,
        'titles': ['the Warden of', 'the Old One of', 'the Great Beast of', 'the Devourer of', 'the Sleeper of', 'the Horned King of']}
# storms (the reference's numbers: calm worlds wait 900-2,400 s between 120-180 s storms, stormy ones 120-620 s between
# 150-320 s, a 25 s warning) and the hazard events (tell, every, damage, radius)
# an open star's moons (gen/space_systems.cpp): how often a planet has them and how many (the references' odds: a planet 35%,
# up to two; the system's prime world half the time, up to three), and a moon's kinds of world (airless rock the most)
MOONS = {'chance': 0.35, 'most': 2, 'primeChance': 0.5, 'primeMost': 3, 'kinds': {'barren': 3, 'frozen': 2, 'dead': 1.5, 'volcanic': 0.6, 'crystal': 0.5}}
WEATHER = {'calm': {'wait': [900, 2400], 'last': [120, 180]}, 'stormy': {'wait': [120, 620], 'last': [150, 320]}, 'warning': 25}
HAZARDS = {
    'meteors':         {'every': [90, 240], 'tell': 3.5, 'radius': 3, 'damage': 8, 'count': [4, 6], 'near': [6, 40]},
    'lava_vents':      {'every': [40, 120], 'tell': 2.0, 'radius': 2, 'damage': 6, 'count': [1, 3], 'near': [6, 28], 'fire': 4},
    'firestorms':      {'every': [120, 300], 'tell': 2.0, 'radius': 2, 'damage': 5, 'count': [3, 5], 'near': [4, 30], 'fire': 4, 'storm': True},
    'toxic_clouds':    {'every': [60, 160], 'tell': 2.5, 'radius': 4, 'damage': 2, 'count': [1, 2], 'near': [4, 20], 'poison': 6},
    'spore_vents':     {'every': [50, 140], 'tell': 2.0, 'radius': 3, 'damage': 1, 'count': [1, 3], 'near': [4, 22], 'poison': 5},
    'crystal_storms':  {'every': [120, 300], 'tell': 3.0, 'radius': 1.5, 'damage': 3, 'count': [4, 8], 'near': [2, 24], 'storm': True},
    'radiation_pockets': {'every': [90, 240], 'tell': 3.0, 'radius': 5, 'damage': 2, 'count': [1, 1], 'near': [4, 18], 'wither': 4},
    'rain_storms':     {'every': [6, 14], 'tell': 0.0, 'radius': 2.5, 'damage': 5, 'count': [1, 1], 'near': [6, 46], 'storm': True, 'lightning': True},
    'storms':          {'every': [6, 14], 'tell': 0.0, 'radius': 2.5, 'damage': 5, 'count': [1, 1], 'near': [6, 46], 'storm': True, 'lightning': True},
    'blizzards':       {'storm': True},
    'dust_devils':     {'every': [120, 300], 'tell': 0.0, 'count': [1, 1], 'near': [24, 40], 'spawn': 'dust_devil'},
    'anomalies':       {'every': [80, 200], 'tell': 2.0, 'radius': 4, 'damage': 0, 'count': [1, 2], 'near': [4, 20], 'levitate': 3},
    'bugs':            {},
}

# ------------------------------------------------------------------ places to find (stream 8)
# Sites on a grid round the landing ground (gen/far_sites.cpp), a site to a cell at the world's chance (the reference raises its
# buildings with the flora level: [level 0..3]); the kinds weighted by its building densities (shelters 9, beacons 7, depots and
# terminals 5, plaques 5 (3 on a dead world), dig sites 3, little wrecks 3, drop pods 2, crashed ships 1-2); the first site
# always a beacon in sight of where you come down, the second always within a few minutes' walk. Each site its name, why it is
# there, and the tables its crates are filled from when first opened (data/space/salvage.json's, or these below).
SITES = {
    'cell': 168, 'margin': 30, 'chance': [0.5, 0.62, 0.7, 0.75], 'found': 12,
    'kinds': {'outpost': 9, 'beacon': 7, 'depot': 5, 'monolith': 5, 'cave': 3, 'wreck': 3, 'pod': 2, 'crash': 1.5},
    'deadKinds': {'monolith': 3},
    'first': {'kind': 'beacon', 'dist': [46, 76]},
    'second': {'dist': [120, 230]},
    'kindsInfo': {
        'outpost':  {'name': 'Abandoned Outpost', 'loot': ['far_abandoned_crate'],
                     'why': ['A survey shelter, left in a hurry. Its locker is still shut.', 'Someone lived here once. The door was never closed.']},
        'beacon':   {'name': 'Signal Beacon', 'loot': [],
                     'why': ['A relay mast, still calling. Its console reads the signals it hears.', 'An old mast, its lamp still turning. Its console can find what else is out here.']},
        'depot':    {'name': 'Supply Depot', 'loot': ['crash_container_m', 'crash_container_s', 'crash_container_s'],
                     'why': ['Cargo set down for a camp that never came.', 'A drop of supplies, sealed and waiting.']},
        'monolith': {'name': 'Monolith', 'loot': [],
                     'why': ['A carved stone older than any map. Its marks are dark, waiting for a hand.', 'Ruins round a standing stone. Its glyphs stir as you come near.']},
        'cave':     {'name': 'Hidden Cache', 'loot': ['far_abandoned_lootbox', 'crash_container_s'],
                     'why': ['Someone dug in here to wait out the storms, and left their stores.', 'A hollow in the ground, lamps still lit below.']},
        'wreck':    {'name': 'Probe Wreck', 'loot': ['far_little_wreck'],
                     'why': ['A survey probe broke up on landing. Its nav data may still read.', 'A little lander, burnt and broken. Its locker held.']},
        'pod':      {'name': 'Drop Pod', 'loot': ['far_drop_pod'],
                     'why': ['A supply pod, dropped for someone who never came for it.', 'A pod came down here. Its hatch is open, its locker shut.']},
        'crash':    {'name': 'Crash Site', 'loot': ['crash_container_s', 'crash_container_s', 'crash_container_m'],
                     'why': ['A ship came down hard here. Its cargo pods are still sealed.', 'Burnt furrows lead to a broken hull: its crew got out, its cargo did not.']},
    },
}
# the crates' own tables (one pick, weighted by the numbers, as the reference's): the abandoned building's crate, its large
# lootbox, the little wreck (whose locator half the time leads on to the next site) and the drop pod (a suit slot each);
# its slot tokens ours: a better rolled module for the suit or the multitool, a slot in the ship's hold
def line(chance, give, ref, **more):
    d = {'give': give, 'chance': chance, 'ref': ref}; d.update(more); return d
TABLES = {
    'far_abandoned_crate': {'mode': 'one', 'lines': [
        line(50, 'item', 'a piece of tech to break down', item='logic_core', min=1, max=1),
        line(50, 'item', 'salvaged data', item='circuit_board', min=1, max=3),
        line(50, 'tech', 'a rolled tech module', target='suit'),
        line(15, 'tech', 'a suit slot token (ours: a better suit module)', target='suit', **{'class': 'B'}),
        line(15, 'tech', 'a weapon slot token (ours: a better multitool module)', target='tool', **{'class': 'B'}),
        line(10, 'holdSlot', 'a ship slot token: the hold gains a slot', min=1, max=1),
        line(10, 'item', 'a locator to the next site', item='far_locator', min=1, max=1)]},
    'far_abandoned_lootbox': {'mode': 'one', 'lines': [
        line(50, 'tech', 'a rolled tech module', target='tool'),
        line(15, 'tech', 'a suit slot token (ours: a better suit module)', target='suit', **{'class': 'B'}),
        line(10, 'tech', 'a weapon slot token (ours: a better multitool module)', target='tool', **{'class': 'B'}),
        line(10, 'holdSlot', 'a ship slot token: the hold gains a slot', min=1, max=1),
        line(10, 'item', 'a locator to the next site', item='far_locator', min=1, max=1)]},
    'far_little_wreck': {'mode': 'one', 'lines': [
        line(100, 'item', 'a piece of tech to break down', item='logic_core', min=1, max=1),
        line(100, 'item', 'scrap goods', item='ship_scrap', min=2, max=2),
        line(100, 'item', 'scrap tech', item='circuit_board', min=1, max=1),
        line(50, 'item', 'a locator to the next site', item='far_locator', min=1, max=1)]},
    'far_drop_pod': {'mode': 'one', 'lines': [
        line(100, 'tech', 'a suit slot token (ours: a better suit module)', target='suit', **{'class': 'B'})]},
    # a monolith woken by a touch: knowledge of the old makers, ours a rolled module for the suit, the multitool or the ship
    'far_monolith': {'mode': 'one', 'lines': [
        line(40, 'tech', 'a rolled module for the suit', target='suit', **{'class': 'B'}),
        line(40, 'tech', 'a rolled module for the multitool', target='tool', **{'class': 'B'}),
        line(20, 'tech', 'a rolled module for the ship', target='ship', **{'class': 'B'})]},
}
# what a monolith says when its marks wake, and what an outpost's log still holds (ours)
MONOLITH_LORE = [
    'The marks run warm under your hand: "We counted the stars here, and they were enough."',
    'The glyphs wake, one row at a time: "Whoever reads this, the road goes on past the last light."',
    'A low hum, the marks lit: "Nothing that walked here was alone for long."',
    'The stone answers your touch: "We left before the cold came. Follow the bright ones inward."',
    'Light runs down the carving: "The world remembers every step. So do we."',
    'The marks flare and settle: "This was a gate once. Now it is only a promise."',
    'A warmth in the stone: "Our names wore away. The way did not."',
    'The glyphs glow, patient: "Rest here. Then keep going."',
]
OUTPOST_LOGS = [
    ['LOG 1: Survey shelter up. Soil readings odd, air thin. Two weeks of stores.', 'LOG 9: Beacon to the north stopped answering. Going to look.'],
    ['LOG 3: Something walks past the dome at night. Big. It never comes close.', 'LOG 4: Packing up. Leaving the locker for whoever comes next.'],
    ['LOG 2: Found a slab out east with marks that glow when touched. Not ours.', 'LOG 6: The marks showed the way to a wreck. The locator still works.'],
    ['LOG 5: Storm three days now. Generator holding. Do not open the door.', 'LOG 7: Pickup never came. Walking to the relay mast.'],
    ['LOG 1: This world has no name on the charts. I gave it one. Nobody will use it.', 'LOG 8: Done here. Left the cot made.'],
]

def site_blocks(P, R, bk):
    """the sites' low-poly shells (render/mesh_sites.cpp, each its pack pictures laid on a block to a picture), the invisible
    shell cells that make them solid, the beacon's console, and the locator"""
    made, blocks = {}, []
    def shell(key, shape, tex, name, solid, light=0):
        blocks.append({'key': key, 'render': 1 if solid else 3, 'solid': solid, 'opaque': False, 'replaceable': False, 'tool': None, 'sound': 'metal',
                       'name': name, 'tex': tex, 'organic': True, 'organicShape': shape, 'drop': None, 'hardness': -1, 'needsSupport': False,
                       'natural': True, 'farSite': True, 'light': light, 'lightAtt': 0, 'tier': 0, OWN: True})
    shell('far_site_hull', 'site_hull', {'side': 'sk_hull_panel_c', 'top': 'sk_panel_cables', 'bottom': 'sk_framed_glass'}, 'Crashed Ship', True)
    shell('far_site_dome', 'site_dome', {'side': 'sk_light_hull', 'top': 'sk_light_hull', 'bottom': 'sk_framed_glass'}, 'Outpost Shelter', False, light=12)
    shell('far_site_monolith', 'site_monolith', {'side': 'polished_blackstone', 'top': 'sk_lit_azure', 'bottom': 'smooth_basalt'}, 'Monolith', True, light=4)
    shell('far_site_mast', 'site_mast', {'side': 'sk_hull_panel', 'top': 'sk_lit_amber', 'bottom': 'sk_hull_panel_b'}, 'Signal Mast', True, light=10)
    shell('far_site_pod', 'site_pod', {'side': 'sk_light_hull', 'top': 'sk_hazard_panel', 'bottom': 'sk_panel_cables'}, 'Drop Pod', True)
    blocks.append({'key': 'far_shell', 'render': 0, 'solid': True, 'opaque': False, 'replaceable': False, 'tool': None, 'sound': 'metal', 'name': 'Shell',
                   'tex': 'sk_hull_panel', 'drop': None, 'hardness': -1, 'natural': True, 'farShell': True, 'light': 0, 'lightAtt': 0, 'tier': 0, OWN: True})
    con = copy.deepcopy(bk['sk_status_screen'])
    for k in ('id', 'shipHold', 'aliases'): con.pop(k, None)
    con.update({'key': 'far_signal_booster', 'name': 'Signal Console', 'drop': None, 'hardness': -1, 'farSignal': True, 'light': 7, OWN: True})
    blocks.append(con)
    made['item/far_locator'] = paint(P.pic('item/compass_16'), R.get('eye', 'sea_lantern'))
    item = {'key': 'far_locator', 'name': 'Site Locator', 'maxStack': 16, 'icon': 'far_locator', 'rarity': 'uncommon', 'farLocator': True,
            'desc': "Navigation data from a lost survey. Use it on a far world: it points you to the nearest place there you haven't found.", OWN: True}
    return made, blocks, item

# ------------------------------------------------------------------ patching
def put_blocks(bj, items, specs):
    bkeys = {b['key']: b for b in bj['blocks'] if isinstance(b, dict)}
    for b in specs:
        key = b['key']
        if key in bkeys and not bkeys[key].get(OWN): raise SystemExit('far_life.py: %s is someone else\'s block already' % key)
        b.setdefault('light', 0); b.setdefault('lightAtt', 0); b.setdefault('tier', 0)
        if key in bkeys: b['id'] = bkeys[key]['id']; bj['blocks'][b['id']] = b
        else: b['id'] = len(bj['blocks']); bj['blocks'].append(b)
        bkeys[key] = b
        it = items.get(key, {})
        if it and not it.get(OWN) and it.get('block') != key: raise SystemExit('far_life.py: %s is someone else\'s item already' % key)
        it.update({'key': key, 'name': b['name'], 'maxStack': 64, 'icon': 'block:' + key, 'block': key, OWN: True})
        items[key] = it

def put_tiles(d, made, bj, specs):
    tj = json.loads((d / 'tiles.json').read_text()); pm = json.loads((d / 'packmap.json').read_text())
    names, files = tj['names'], tj['files']
    tj['res'] += [32] * max(0, tj['count'] - len(tj['res']))
    entry = {e[0]: i for i, e in enumerate(pm)}
    for rel in made:
        kind, name = rel.split('/')
        if name in names and files[names[name]] != 'textures/%s.png' % rel: raise SystemExit('far_life.py: the picture %s is someone else\'s already' % name)
        if name not in names:
            names[name] = tj['count']; files.append('textures/%s.png' % rel); tj['res'].append(32); tj['count'] += 1
        e = [name, [name], [name]]
        if name in entry: pm[entry[name]] = e
        else: entry[name] = len(pm); pm.append(e)
    faces = bj['faces']
    while len(faces) < len(bj['blocks']): faces.append(None)
    for b in specs:
        t = b['tex']
        if isinstance(t, str):
            if t not in names: raise SystemExit('far_life.py: %s: no tile %s' % (b['key'], t))
            f = [names[t]] * 6
        else:
            for v in t.values():
                if v not in names: raise SystemExit('far_life.py: %s: no tile %s' % (b['key'], v))
            side = names[t.get('side', t.get('top'))]; top = names[t.get('top', t.get('side'))]; bottom = names[t.get('bottom', t.get('top', t.get('side')))]
            f = [side, side, top, bottom, side, side]
            if 'front' in t:
                if t['front'] not in names: raise SystemExit('far_life.py: %s: no tile %s' % (b['key'], t['front']))
                f[4] = names[t['front']]
        faces[b['id']] = f
    (d / 'tiles.json').write_text(json.dumps(tj, separators=(',', ':'), ensure_ascii=False))
    (d / 'packmap.json').write_text(json.dumps(pm, separators=(',', ':'), ensure_ascii=False))

# ------------------------------------------------------------------ the kits as part trees (common/part_tree.h)
# every far plant and decor block a fixed tree of its kit (data/parts/far_plant.json, far_rock.json: families "plant" and
# "rock"), its numbers ranges the mesher picks from per place (render/mesh_flora.cpp, render/mesh_decor.cpp)
PLANT_DEFAULTS = {'count': [7, 11], 'height': [0.3, 0.6], 'spread': [0.3, 0.8], 'curl': [0, 0], 'heads': [0, 0], 'scale': [1, 1], 'width': [1, 1]}
def rng(v): return [v, v] if isinstance(v, (int, float)) else list(v)
def part_trees(d, specs):
    P = {'_doc': "The far worlds' plants as fixed trees of the plant kit (tools/port/far_life.py writes it): each a block's (blocks.json \"plantTree\").",
         'family': 'plant', 'trees': {}}
    R = {'_doc': "The far worlds' decor as fixed trees of the rock kit (tools/port/far_life.py writes it): each a block's (blocks.json \"rockTree\").",
         'family': 'rock', 'trees': {}}
    for b in specs:
        key = b['key']
        if b.get('planetFlora') and b.get('plant'):
            s = b['plant']
            if s.get('plan') == 'tree':
                P['trees'][key] = {'kit': 'plant', 'rig': 'tree', 'version': 1, 'block': key, 'sway': True, 'crown': s.get('crown', 'round'), 'slots': [],
                                   'ranges': {'scale': [0.85, 1.25]}}
            else:
                ranges = {r: rng(s.get(r, PLANT_DEFAULTS[r])) for r in PLANT_DEFAULTS}
                P['trees'][key] = {'kit': 'plant', 'rig': s['plan'], 'version': 1, 'block': key, 'sway': s.get('sway', True),
                                   'slots': [{'slot': 'leaf', 'variants': [{'id': s.get('leaf', 'blade')}]}, {'slot': 'head', 'variants': [{'id': s.get('head', 'none')}]}], 'ranges': ranges}
            b['plantTree'] = 'plant/' + key
        elif b.get('planetDecor'):
            rk = b.get('rock', {})
            ranges = {'scale': rng(rk.get('scale', 1))}
            for r in ('rough', 'flat', 'satellites'):
                if r in rk: ranges[r] = rng(rk[r])
            if 'sides' in rk: ranges['sides'] = {'min': max(5, rk['sides'] - 1), 'max': rk['sides'] + 1, 'int': True}
            if 'count' in rk: ranges['count'] = {'min': rk['count'][0], 'max': rk['count'][1], 'int': True}
            R['trees'][key] = {'kit': 'rock', 'rig': b['organicShape'], 'version': 1, 'block': key, 'slots': [], 'ranges': ranges}
            b['rockTree'] = 'rock/' + key
    pd = d / 'parts'; pd.mkdir(exist_ok=True)
    (pd / 'far_plant.json').write_text(json.dumps(P, indent=1, ensure_ascii=False) + '\n')
    (pd / 'far_rock.json').write_text(json.dumps(R, indent=1, ensure_ascii=False) + '\n')

def main(d):
    d = pathlib.Path(d)
    P, R = Pack(d), Ramps(d)
    bj = json.loads((d / 'blocks.json').read_text()); items = json.loads((d / 'items.json').read_text())
    bk = {b['key']: b for b in bj['blocks'] if isinstance(b, dict)}
    tnames = json.loads((d / 'tiles.json').read_text())['names']
    made, specs = {}, []
    m, b, gfam, sands, ash, mires = grounds(P, R, bk); made.update(m); specs += b
    m, b, ffam = flora(P, R); made.update(m); specs += b
    b, rocks = decor_blocks(tnames); specs += b
    m, b, locator = site_blocks(P, R, bk); made.update(m); specs += b
    part_trees(d, specs)
    put_blocks(bj, items, specs)
    put_tiles(d, made, bj, specs)
    if items.get('far_locator') and not items['far_locator'].get(OWN): raise SystemExit("far_life.py: far_locator is someone else's item already")
    items['far_locator'] = dict(items.get('far_locator', {}), **locator)   # (keeping what other scripts add to it: its low-poly look)
    for k in ('far_shell', 'far_site_hull', 'far_site_dome', 'far_site_monolith', 'far_site_mast', 'far_site_pod', 'far_signal_booster'): items[k]['hidden'] = True
    for k, im in made.items():
        p = d / 'textures' / (k + '.png'); p.parent.mkdir(parents=True, exist_ok=True)
        im.save(p)
    for k in SHARED_DECOR.values():
        if k not in bk: raise SystemExit('far_life.py: no decor block %s (tools/port/planet_life.py first)' % k)
    fams = {}
    for f in FAMILIES:
        fams[f] = dict(gfam[f]); fams[f].update(ffam[f])
        fams[f]['ramps'] = {k: ['#%02x%02x%02x' % c for c in R.get(*FAMILIES[f][k])] for k in ('leaf', 'accent', 'glow')}
        fams[f]['ramps']['turf'] = ['#%02x%02x%02x' % c for c in R.get(*FAMILIES[f]['turf'][0])]
    table = {
        '_doc': "The far worlds' own land and life (tools/port/far_life.py writes it; gen/far_life.cpp reads it): the colour families (each its "
                "grounds, plants, trees, crystal and ramps, all painted from the Base pack's pictures along its own ramps), the sands and ash, which "
                "home ground a rolled world takes its own for (groundFor), the blocks no rolled world shows (banned), each kind of world's families, "
                "plants ([weight, plants a chunk at full growth]) and decor kind, the sub-types' leanings, how many plant kinds by flora level, the "
                "rock kit's densities by decor kind, the decor rocks, the creature bodies by role ([model, weight, palette kind, size class]) and the "
                "rosters by ecosystem, the parts, the size classes and danger tiers, the boss roll, the storm timings and the hazard events.",
        'version': 1, 'families': fams, 'sands': sands, 'ash': ash, 'mires': mires, 'flats': {'basalt': 'far_basalt'}, 'groundFor': GROUND_FOR, 'banned': BANNED, 'biomes': BIOMES, 'subTypes': SUBTYPES,
        'kindsByLevel': KINDS_BY_LEVEL, 'decor': DECOR, 'sharedDecor': SHARED_DECOR, 'rocks': rocks, 'rockOf': ROCK_OF,
        'bodies': BODIES, 'rosters': ROSTERS, 'archetypes': ARCHETYPE_WEIGHTS, 'parts': PARTS, 'sizes': SIZES, 'tierHp': TIER_HP, 'tierDamage': TIER_DMG,
        'boss': BOSS, 'weather': WEATHER, 'hazards': HAZARDS, 'moons': MOONS, 'recombine': RECOMBINE, 'sites': SITES, 'tables': TABLES,
        'monolithLore': MONOLITH_LORE, 'outpostLogs': OUTPOST_LOGS,
    }
    (d / 'space' / 'far_life.json').write_text(json.dumps(table, indent=1, ensure_ascii=False) + '\n')
    (d / 'blocks.json').write_text(json.dumps(bj, separators=(',', ':'), ensure_ascii=False))
    (d / 'items.json').write_text(json.dumps(items, separators=(',', ':'), ensure_ascii=False))
    print('far_life: %d pictures, %d blocks (%d families, %d sands, %d decor rocks)' % (len(made), len(specs), len(FAMILIES), len(sands), len(rocks)))

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
