#!/usr/bin/env python3
"""tools/port/planet_life.py — life on the other worlds (the planet-life work, after the starting system's
tools/port/starting_system.py): each world's decor, more of its plants, its creatures, the references' materials, items and
tools that fit the game, and the world kinds the far stars' worlds are made from.

Decor (stage 2) follows the references' own numbers (studied from the decompiles: the open-space reference's per-biome
object lists, counted per 16 x 16 chunk at a block a metre: coverage x flat density x 256; the voxel space game's
scattered-prop lists, weighted): an airless world is all stones and boulders (about 11 chips, 6 small and 1 big rock a
chunk, nothing grows); a dust world has fewer stones, a rock or two and one prop in seven a fossil; a volcanic world
spires (about 5 a chunk, two of them tall), rocks, vents and burnt snags; a giant's islands ground crystals, small
floating rocks and now and then a crashed ship. Caves have their stalagmites (about 5 a chunk). Each piece is a low-poly
shape (render/mesh_decor.cpp) painted from the DokuQuest Base pack's own picture of the rock it's made of, so it is
the world's own stone.

Idempotent: run it alone on data/ (then ninja copies data/ to build/).

  python3 tools/port/planet_life.py [data]"""
import copy, json, pathlib, sys
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from starting_system import Pack, recolour, recolour_by, lum, greenish, S   # (the same hand: the pack's pictures turned)

# ------------------------------------------------------------------ pictures
def plant_pictures(P, out):
    # ---- plants (stage 3): each from the pack's plant of the same build, turned to its world's colours
    G = lambda k, t: recolour(P.pic('block/' + k), t)
    def two(k, leaf, other):   # its green parts one colour, the rest another (a flower's petals, a cactus's spines)
        return recolour_by(P.pic('block/' + k), [(greenish, leaf), (lambda c: True, other)])
    out['block/rust_grass'] = G('short_grass', (176, 112, 64))
    out['block/dust_scrub'] = two('dead_bush', (196, 140, 70), (120, 70, 44))
    out['block/rust_spines'] = two('cactus_side', (150, 132, 84), (236, 214, 160))
    out['block/dust_bloom'] = two('torchflower', (128, 104, 62), (240, 150, 54))
    out['block/cloud_fern'] = G('fern', (214, 196, 150))
    out['block/thane_bloom'] = two('cornflower', (176, 160, 120), (176, 150, 240))
    out['block/ash_grass'] = G('short_grass', (120, 104, 92))
    out['block/cinder_bush'] = two('dead_bush', (230, 110, 40), (60, 48, 44))
    out['block/fire_fruit_plant'] = two('sweet_berry_bush_stage3', (90, 70, 60), (255, 120, 40))
    # the world kinds' (lush, frozen, toxic, radioactive, exotic): the far stars' worlds draw on them
    out['block/lush_grass'] = G('short_grass', (70, 170, 150))
    out['block/lush_frond'] = G('fern', (60, 150, 120))
    out['block/lush_bloom'] = two('allium', (70, 150, 120), (250, 130, 190))
    out['block/star_bulb_plant'] = recolour_by(P.pic('block/beetroots_stage3'), [(greenish, (60, 150, 110)), (lambda c: True, (250, 220, 120))])
    out['block/frost_grass'] = G('short_grass', (188, 220, 236))
    out['block/ice_shrub'] = two('dead_bush', (210, 236, 250), (130, 160, 190))
    out['block/toxic_grass'] = G('short_grass', (150, 160, 70))
    out['block/fungal_tree'] = recolour_by(P.pic('block/crimson_fungus'), [(lambda c: lum(c) > 150, (232, 220, 190)), (lambda c: True, (150, 70, 170))])
    out['block/spore_tendril'] = G('twisting_vines', (110, 160, 60))
    out['block/spore_sponge'] = G('sponge', (196, 170, 70))
    out['block/glow_grass'] = G('short_grass', (170, 220, 60))
    out['block/glow_curve'] = two('twisting_vines', (120, 140, 60), (220, 255, 90))
    out['block/glow_root_plant'] = recolour_by(P.pic('block/crimson_roots'), [(lambda c: lum(c) > 120, (210, 255, 90)), (lambda c: True, (70, 80, 40))])
    out['block/chime_bloom'] = two('allium', (120, 110, 170), (190, 240, 255))
    out['block/hydro_pod'] = two('pitcher_crop_side', (80, 120, 150), (120, 220, 230))
    # the plants' produce: each from the pack item of its kind
    I = lambda k, t: recolour(P.pic('item/' + k), t)
    out['item/spine_flesh'] = I('melon_slice', (150, 196, 110))
    out['item/fire_fruit'] = I('sweet_berries', (255, 110, 40))
    out['item/star_bulb'] = I('potato', (250, 216, 110))
    out['item/fungal_mould'] = I('glowstone_dust', (176, 110, 196))
    out['item/glow_root'] = I('beetroot', (190, 250, 80))
    out['item/frost_petal'] = I('pink_petals' if (P.root / 'item' / 'pink_petals.png').exists() else 'sugar', (200, 236, 255))

def pictures(d):
    P = Pack(d)
    out = {}
    # decor of rocks no picture yet: a fire opal formation (the pack's amethyst turned to the opal's fire), a frost
    # formation from the pack's packed ice turned cold blue-white, the wreckage's scorched hull plate (the ship kit's panel)
    out['block/fire_opal_formation'] = recolour(P.pic('block/amethyst_block'), (236, 96, 52))
    out['block/rime_formation'] = recolour(P.pic('block/amethyst_block'), (196, 236, 252))
    out['block/storm_formation'] = recolour(P.pic('block/amethyst_block'), (150, 128, 252))
    out['block/charred_snag'] = recolour(P.pic('block/dark_oak_log'), (58, 46, 42))
    out['block/regolith_stone'] = recolour(P.pic('block/tuff'), (150, 146, 140))   # (the Moon's grey: the land's own regolith tone)
    out['block/rust_stone'] = recolour(P.pic('block/granite'), (166, 84, 56))
    out['block/ash_stone'] = recolour(P.pic('block/basalt_side'), (70, 64, 62))
    out['block/old_builder_stone'] = recolour(P.pic('block/calcite'), (214, 214, 220))
    if UPTO >= 3: plant_pictures(P, out)
    return out

# ------------------------------------------------------------------ blocks
# a decor block: (key, its look's base block, shape, picture, name, solid, drop, dropCount, more)
SOLID = {'render': 1, 'solid': True, 'opaque': False, 'replaceable': False, 'tool': 'pickaxe', 'sound': 'stone'}
LOOSE = {'render': 3, 'solid': False, 'opaque': False, 'replaceable': False, 'tool': 'pickaxe', 'sound': 'stone'}
def decor(key, shape, tex, name, solid, drop, count=(1, 1), hardness=1.2, **more):
    b = dict(SOLID if solid else LOOSE)
    b.update({'name': name, 'tex': tex, 'organic': True, 'organicShape': shape, 'drop': drop, 'dropCount': list(count), 'hardness': hardness,
              'needsSupport': True, 'natural': True, 'planetDecor': True})
    b.update(more)
    return key, b
DECOR = [
    # the Moon: grey regolith stones, boulders, old frost formations in the crater shadows, the old builders' broken pillars,
    # a lander's wreckage (each wreck's "salvage": its kind, tools/port/ship_salvage.py and sim/ship_salvage.h)
    decor('moon_stones', 'rocks', 'regolith_stone', 'Moon Stones', False, 'regolith', hardness=0.4, tool='shovel', rock={'count': [3, 7], 'rough': 0.25}),
    decor('moon_rock', 'rock', 'regolith_stone', 'Moon Rock', False, 'tuff', hardness=1.0, rock={'scale': [0.8, 1.25], 'rough': 0.2, 'flat': 0.85}),
    decor('moon_boulder', 'boulder', 'tuff', 'Moon Boulder', True, 'tuff', (2, 4), hardness=2.0, rock={'scale': [0.9, 1.3], 'rough': 0.16, 'flat': 0.8, 'sides': 9}),
    decor('rime_formation', 'formation', 'rime_formation', 'Rime Formation', True, 'rime_shard', (2, 4), hardness=1.2, light=7, sound='glass', rock={'scale': [0.8, 1.1]}),
    decor('builder_pillar', 'pillar', 'old_builder_stone', 'Broken Pillar', True, 'calcite', (1, 1), hardness=2.0),
    decor('lander_wreck', 'wreck', 'sk_hull_panel', 'Lander Wreckage', False, 'ship_scrap', (1, 2), hardness=1.5, sound='metal', salvage='little_wreck'),
    # Rust: red stones, rocks, wind-cut spires, the bones of what lived there once
    decor('rust_stones', 'rocks', 'rust_stone', 'Rust Stones', False, 'red_sand', hardness=0.4, tool='shovel', rock={'count': [2, 5], 'flat': 0.8}),
    decor('rust_rock', 'rock', 'red_sandstone_side', 'Rust Rock', False, 'red_sandstone', hardness=1.0, rock={'scale': [0.8, 1.3], 'rough': 0.12, 'flat': 0.6, 'sides': 6}),
    decor('rust_boulder', 'boulder', 'granite', 'Rust Boulder', True, 'granite', (2, 4), hardness=2.0, rock={'scale': [0.9, 1.4], 'rough': 0.12, 'flat': 0.65, 'sides': 7, 'satellites': 0.8}),
    decor('rust_spire', 'spire', 'red_sandstone_side', 'Rust Spire', True, 'red_sandstone', hardness=1.5, rock={'scale': [0.9, 1.2], 'rough': 0.18, 'sides': 7}),
    decor('fossil_ribs', 'ribs', 'bone_block_side', 'Fossil Ribs', False, 'bone', (2, 4), hardness=1.0),
    decor('fossil_skull', 'skull', 'bone_block_side', 'Fossil Skull', False, 'bone', (3, 5), hardness=1.0),
    decor('crashed_probe', 'wreck', 'sk_hull_panel_b', 'Probe Wreckage', False, 'ship_scrap', (1, 3), hardness=1.5, sound='metal', salvage='little_wreck'),
    # Brimstone: ash-dark stones, basalt spires, vents, burnt snags, fire opal formations by the lava
    decor('ash_stones', 'rocks', 'ash_stone', 'Ash Stones', False, 'blackstone', hardness=0.4, rock={'count': [3, 6], 'rough': 0.3}),
    decor('ash_rock', 'rock', 'blackstone', 'Ash Rock', False, 'blackstone', hardness=1.0, rock={'scale': [0.8, 1.3], 'rough': 0.28}),
    decor('basalt_boulder', 'boulder', 'basalt', 'Basalt Boulder', True, 'basalt', (2, 4), hardness=2.0, rock={'scale': [0.9, 1.3], 'rough': 0.08, 'sides': 6, 'flat': 1.1}),
    decor('basalt_spire', 'spire', 'basalt', 'Basalt Spire', True, 'basalt', hardness=1.5, rock={'scale': [0.75, 1.15], 'rough': 0.06, 'sides': 6}),
    decor('ash_vent', 'vent', 'blackstone', 'Ash Vent', True, 'blackstone', hardness=1.5, planetVent='ash'),
    decor('charred_snag', 'snag', 'charred_snag', 'Charred Snag', True, 'charcoal', (1, 2), hardness=1.0, tool='axe', sound='wood'),
    decor('fire_opal_formation', 'formation', 'fire_opal_formation', 'Fire Opal Formation', True, 'fire_opal', (1, 2), hardness=2.5, light=9, sound='glass', tier=2),
    # Thane: skyrock stones and boulders on the islands, storm glass formations, a crashed ship now and then
    decor('skyrock_stones', 'rocks', 'skyrock', 'Skyrock Stones', False, 'skyrock', hardness=0.4, rock={'count': [2, 5], 'rough': 0.15}),
    decor('skyrock_boulder', 'boulder', 'skyrock', 'Skyrock Boulder', True, 'skyrock', (2, 4), hardness=1.6, rock={'scale': [0.8, 1.2], 'rough': 0.2, 'flat': 0.9}),
    decor('storm_formation', 'formation', 'storm_formation', 'Storm Glass Formation', True, 'storm_glass', (2, 3), hardness=2.0, light=9, sound='glass', rock={'scale': [1.0, 1.4]}),
    decor('crashed_hull', 'wreck', 'sk_hull_panel_c', 'Crashed Hull', False, 'ship_scrap', (2, 4), hardness=1.5, sound='metal', salvage='ship_wreck'),
    # caves everywhere: stalagmites in each world's rock
    decor('moon_stalagmite', 'spire', 'tuff', 'Moon Stalagmite', True, 'tuff', hardness=1.2, rock={'scale': [0.45, 0.7], 'rough': 0.1, 'sides': 6}),
    decor('rust_stalagmite', 'spire', 'granite', 'Rust Stalagmite', True, 'granite', hardness=1.2, rock={'scale': [0.45, 0.7], 'rough': 0.1, 'sides': 6}),
    decor('ash_stalagmite', 'spire', 'basalt', 'Ash Stalagmite', True, 'basalt', hardness=1.2, rock={'scale': [0.45, 0.7], 'rough': 0.06, 'sides': 6}),
]

# ---- plants (stage 3): the study's plant kinds per kind of world (the open-space reference's per-biome lists: blade
# grass the most of all, low scrub, ribbed succulents on dust worlds, fronds and flowers on living ones, fungal trees,
# tendrils and sponges on toxic ones, glowing curved stalks on radioactive ones; its crop per kind: a succulent's flesh on
# dust worlds, a fire fruit on scorched ones, a star bulb on lush ones, fungal mould on toxic ones, a glowing root on
# radioactive ones, frost on frozen ones)
def plant(key, shape, tex, name, drop, count=(1, 1), chance=None, solid=False, **more):
    b = {'render': 1 if solid else 3, 'solid': solid, 'opaque': False, 'replaceable': False, 'hardness': 0.4 if solid else 0, 'tool': 'axe' if solid else None,
         'sound': 'wood' if solid else 'grass', 'name': name, 'tex': tex, 'organic': True, 'organicShape': shape, 'drop': drop, 'dropCount': list(count),
         'needsSupport': True, 'natural': True, 'planetFlora': True}
    if chance is not None: b['dropChance'] = chance
    b.update(more)
    return key, b
FLORA = [
    # Rust (dust): its grass in patches, wiry scrub, spine-succulents with their flesh, dust blooms
    plant('rust_grass', 'grass', 'rust_grass', 'Rust Grass', 'dry_grass', chance=0.3),
    plant('dust_scrub', 'scrub', 'dust_scrub', 'Dust Scrub', 'stick', (1, 2)),
    plant('rust_spines', 'spines', 'rust_spines', 'Spine Succulent', 'spine_flesh', (1, 2), solid=True, sound='grass'),
    plant('dust_bloom', 'flower', 'dust_bloom', 'Dust Bloom', 'orange_dye'),
    # Thane: fronds and blooms on the islands
    plant('cloud_fern', 'frond', 'cloud_fern', 'Cloud Fern', 'cloud_down', chance=0.5),
    plant('thane_bloom', 'flower', 'thane_bloom', 'Storm Bloom', 'purple_dye', light=4),
    # Brimstone (scorched): ash grass, cinder bushes glowing at their tips, fire fruit
    plant('ash_grass', 'grass', 'ash_grass', 'Ash Grass', 'dry_grass', chance=0.2),
    plant('cinder_bush', 'scrub', 'cinder_bush', 'Cinder Bush', 'charcoal', chance=0.6, light=5),
    plant('fire_fruit_plant', 'pod', 'fire_fruit_plant', 'Fire Fruit', 'fire_fruit', (1, 2), light=8),
    # lush worlds
    plant('lush_grass', 'grass', 'lush_grass', 'Meadow Blades', 'dry_grass', chance=0.15),
    plant('lush_frond', 'frond', 'lush_frond', 'Glade Frond', 'stick', chance=0.5),
    plant('lush_bloom', 'flower', 'lush_bloom', 'Glade Bloom', 'pink_dye'),
    plant('star_bulb_plant', 'bulb', 'star_bulb_plant', 'Star Bulb', 'star_bulb', (1, 2)),
    # frozen worlds (their frost blooms are the Moon's)
    plant('frost_grass', 'grass', 'frost_grass', 'Frost Blades', 'frost_petal', chance=0.25),
    plant('ice_shrub', 'scrub', 'ice_shrub', 'Ice Shrub', 'frost_petal', (1, 2)),
    # toxic worlds
    plant('toxic_grass', 'grass', 'toxic_grass', 'Bile Grass', 'dry_grass', chance=0.2),
    plant('fungal_tree', 'fungus', 'fungal_tree', 'Fungal Tree', 'fungal_mould', (1, 2), solid=True, light=3),
    plant('spore_tendril', 'tendril', 'spore_tendril', 'Spore Tendril', 'string', chance=0.6),
    plant('spore_sponge', 'sponge', 'spore_sponge', 'Spore Sponge', 'fungal_mould', solid=True, sound='grass'),
    # radioactive worlds
    plant('glow_grass', 'grass', 'glow_grass', 'Glow Grass', 'glowstone_dust', chance=0.1, light=3),
    plant('glow_curve', 'glowcurve', 'glow_curve', 'Glow Horn', 'glowstone_dust', (1, 2), light=10),
    plant('glow_root_plant', 'root', 'glow_root_plant', 'Glow Root', 'glow_root', (1, 2), light=6),
    # exotic worlds
    plant('chime_bloom', 'flower', 'chime_bloom', 'Chime Bloom', 'light_blue_dye', light=7),
    plant('hydro_pod', 'pod', 'hydro_pod', 'Hydro Pod', 'slime_ball', (1, 2), light=4),
]
# each plant's own numbers on its plan (blocks.json "plant", render/mesh_flora.cpp): the presets the shapes' names stand
# for, written out so the kit's tables are all in data
PLANT_SPECS = {
    'grass': {'plan': 'tuft', 'leaf': 'blade', 'head': 'none', 'count': [7, 11], 'height': [0.28, 0.6]},
    'scrub': {'plan': 'bush', 'leaf': 'lump', 'head': 'none', 'count': [5, 8], 'height': [0.3, 0.55]},
    'spines': {'plan': 'column', 'head': 'crown', 'sway': False},
    'frond': {'plan': 'rosette', 'leaf': 'frond', 'head': 'none', 'count': [5, 8], 'height': [0.7, 1.05], 'heads': 0},
    'flower': {'plan': 'rosette', 'leaf': 'blade', 'head': 'flower', 'count': 4, 'height': [0.3, 0.55], 'heads': [1, 3]},
    'fungus': {'plan': 'stalk', 'head': 'cap', 'sway': False},
    'tendril': {'plan': 'curls', 'head': 'glow', 'count': [3, 5], 'height': [1.0, 1.6], 'curl': [2.4, 3.4], 'width': 0.7},
    'sponge': {'plan': 'mound', 'head': 'none', 'sway': False},
    'glowcurve': {'plan': 'curls', 'head': 'glow', 'count': [3, 6], 'height': [0.6, 1.2], 'curl': [1.1, 1.6], 'width': 1.2},
    'pod': {'plan': 'rosette', 'leaf': 'broad', 'head': 'pod', 'count': 4, 'height': 0.22, 'heads': 1},
}
# and where a plant differs from its shape's preset: its own scale or parts
PLANT_OWN = {
    'rust_grass': {'height': [0.22, 0.5], 'spread': [0.4, 0.9]},
    'ash_grass': {'height': [0.18, 0.4], 'count': [6, 9]},
    'lush_grass': {'height': [0.35, 0.75], 'count': [9, 13], 'head': 'puff', 'heads': [0, 2]},
    'frost_grass': {'height': [0.2, 0.45], 'width': 1.3},
    'toxic_grass': {'height': [0.3, 0.7], 'width': 1.4},
    'glow_grass': {'height': [0.25, 0.5], 'head': 'glow', 'heads': [0, 1]},
    'cinder_bush': {'head': 'glow', 'scale': [0.9, 1.2]},
    'ice_shrub': {'scale': [0.8, 1.1]},
    'cloud_fern': {'height': [0.55, 0.85]},
    'lush_frond': {'height': [0.85, 1.3], 'scale': [1.0, 1.3]},
    'hydro_pod': {'scale': [1.0, 1.4]},
    'fire_fruit_plant': {'scale': [0.8, 1.0]},
}
# the kits' slots and how often each variant turns up (for the picker that makes a world's own plants and rocks from its
# seed: docs/superpowers/specs/2026-12-01-procgen-design.md steps 6 and 7); the species above are fixed entries in it
FLORA_KIT = {
    'plans': {'tuft': {'leaf': {'blade': 4, 'broad': 1}, 'head': {'none': 5, 'puff': 2, 'glow': 1, 'flower': 1}, 'count': [6, 13], 'height': [0.18, 0.8]},
              'bush': {'leaf': {'lump': 4, 'blade': 1}, 'head': {'none': 4, 'glow': 1, 'bulb': 1}, 'count': [4, 9], 'height': [0.25, 0.7]},
              'rosette': {'leaf': {'blade': 2, 'broad': 2, 'frond': 2}, 'head': {'flower': 3, 'pod': 1, 'bulb': 1, 'none': 1}, 'count': [3, 8], 'height': [0.2, 1.3], 'heads': [0, 3]},
              'column': {'head': {'crown': 3, 'flower': 1, 'none': 1}, 'stack': [1, 4]},
              'stalk': {'head': {'cap': 4, 'glow': 1, 'bulb': 1}, 'stack': [1, 5]},
              'curls': {'head': {'glow': 3, 'bulb': 1, 'flower': 1, 'none': 1}, 'count': [2, 6], 'height': [0.5, 1.8], 'curl': [0.8, 3.6]},
              'mound': {'head': {'none': 4, 'glow': 1, 'puff': 1}}},
    'rare': 0.1,
}
ROCK_KIT = {
    'plans': {'rocks': {'count': [2, 8], 'rough': [0.12, 0.3], 'flat': [0.6, 1.1]}, 'rock': {'scale': [0.7, 1.4], 'rough': [0.08, 0.28], 'flat': [0.5, 1.1], 'sides': [5, 9]},
              'boulder': {'scale': [0.8, 1.5], 'rough': [0.06, 0.2], 'flat': [0.6, 1.2], 'sides': [6, 10], 'satellites': [0, 1]},
              'spire': {'scale': [0.4, 1.3], 'rough': [0.04, 0.2], 'sides': [5, 8], 'stack': [1, 6]}, 'pillar': {'stack': [1, 4]}, 'formation': {'scale': [0.7, 1.5], 'stack': [1, 3]},
              'vent': {}, 'ribs': {}, 'skull': {}, 'wreck': {}, 'snag': {'stack': [2, 5]}},
    'byKind': {'airless': {'rocks': 11, 'rock': 5, 'boulder': 0.8, 'wreck': 0.04, 'pillar': 0.12}, 'dust': {'rocks': 9, 'rock': 2.5, 'boulder': 0.4, 'spire': 0.35, 'ribs': 0.25, 'skull': 0.12},
               'volcanic': {'rocks': 8, 'rock': 3, 'boulder': 0.8, 'spire': 4.5, 'vent': 0.5, 'snag': 1.2, 'formation': 0.2}, 'gas': {'rocks': 6, 'boulder': 0.3, 'formation': 0.4, 'wreck': 0.06},
               'cave': {'spire': 5}},
}

# key, name, words, low-poly shape (assets/item_lowpoly_materials.cpp), its colours (main, dark, accent), more
PRODUCE = [
    ('spine_flesh', 'Spine Flesh', "The watery flesh of a spine succulent, its spines scraped off. It quenches as well as it feeds.", 'bulb', [[150, 196, 110], [100, 140, 70], [236, 220, 170]], {'food': {'heal': 3}}),
    ('fire_fruit', 'Fire Fruit', "A hot, glowing fruit from the scorched worlds. It warms you from the inside.", 'bulb', [[255, 110, 40], [190, 50, 30], [255, 220, 120]], {'food': {'heal': 4}, 'light': 6}),
    ('star_bulb', 'Star Bulb', "A star-shaped bulb from the living worlds. Sweet and filling.", 'bulb', [[250, 216, 110], [190, 150, 60], [255, 250, 200]], {'food': {'heal': 5}}),
    ('fungal_mould', 'Fungal Mould', "Mould scraped from the fungi of the toxic worlds. Medicine, in the right hands.", 'puff', [[176, 110, 196], [110, 60, 130], [230, 200, 240]], {}),
    ('glow_root', 'Glow Root', "A root that glows of itself, from the radioactive worlds. Never eat it raw.", 'root', [[190, 250, 80], [90, 130, 40], [240, 255, 190]], {'light': 6}),
    ('frost_petal', 'Frost Petal', "A petal that stays frozen in the hand, from the frozen worlds.", 'shard', [[200, 236, 255], [140, 190, 220], [255, 255, 255]], {}),
]

# each world's plants, added to the starting system's (data/space/bodies.json "land"."flora"), per chunk from the
# references' counts, gentler where the air is thin (Rust's grass a fifth of a dust world's 136 a chunk)
WORLD_FLORA = {
    'rust': [
        {"block": "rust_grass", "on": "surface", "per": 28, "patch": [90, -0.25]},
        {"block": "dust_scrub", "on": "surface", "per": 5},
        {"block": "rust_spines", "on": "surface", "per": 1.5, "stack": [1, 3]},
        {"block": "dust_bloom", "on": "surface", "per": 6, "cluster": 3, "patch": [70, 0.15]},
    ],
    'thane': [
        {"block": "cloud_fern", "on": "surface", "per": 3},
        {"block": "thane_bloom", "on": "surface", "per": 2, "cluster": 2},
    ],
    'brimstone': [
        {"block": "ash_grass", "on": "surface", "per": 16, "patch": [80, 0.0], "below": 170},
        {"block": "cinder_bush", "on": "surface", "per": 3},
        {"block": "fire_fruit_plant", "on": "surface", "per": 0.8, "cluster": 2},
    ],
}

# each world's decor (data/space/bodies.json "land"."decor"): per chunk, from the references' counts (the module's words)
WORLD_DECOR = {
    'moon': [
        {"block": "moon_stones", "on": "surface", "per": 11},
        {"block": "moon_rock", "on": "surface", "per": 5},
        {"block": "moon_boulder", "on": "surface", "per": 0.8, "noCrater": True},
        {"block": "rime_formation", "on": "crater", "per": 0.5, "stack": [1, 2]},
        {"block": "builder_pillar", "on": "surface", "per": 0.12, "stack": [1, 3], "cluster": 3, "patch": [300, 0.45], "noCrater": True},
        {"block": "lander_wreck", "on": "surface", "per": 0.04},
        {"block": "moon_stalagmite", "on": "cave", "per": 5, "stack": [1, 3]},
    ],
    'rust': [
        {"block": "rust_stones", "on": "surface", "per": 9},
        {"block": "rust_rock", "on": "surface", "per": 2.5},
        {"block": "rust_boulder", "on": "surface", "per": 0.4},
        {"block": "rust_spire", "on": "surface", "per": 0.35, "stack": [2, 5], "cluster": 2, "patch": [180, 0.2]},
        {"block": "fossil_ribs", "on": "surface", "per": 0.25},
        {"block": "fossil_skull", "on": "surface", "per": 0.12},
        {"block": "crashed_probe", "on": "surface", "per": 0.03},
        {"block": "rust_stalagmite", "on": "cave", "per": 5, "stack": [1, 3]},
    ],
    'brimstone': [
        {"block": "ash_stones", "on": "surface", "per": 8},
        {"block": "ash_rock", "on": "surface", "per": 3},
        {"block": "basalt_boulder", "on": "surface", "per": 0.8},
        {"block": "basalt_spire", "on": "surface", "per": 3, "stack": [1, 2]},
        {"block": "basalt_spire", "on": "surface", "per": 1.5, "stack": [3, 6]},
        {"block": "ash_vent", "on": "surface", "per": 0.5},
        {"block": "charred_snag", "on": "surface", "per": 1.2, "stack": [2, 4], "patch": [140, -0.1]},
        {"block": "fire_opal_formation", "on": "surface", "per": 0.2, "stack": [1, 2], "below": 150},
        {"block": "ash_stalagmite", "on": "cave", "per": 5, "stack": [1, 3]},
    ],
    'thane': [
        {"block": "skyrock_stones", "on": "surface", "per": 6},
        {"block": "skyrock_boulder", "on": "surface", "per": 0.3},
        {"block": "storm_formation", "on": "surface", "per": 0.4, "stack": [1, 3]},
        {"block": "crashed_hull", "on": "surface", "per": 0.06},
    ],
}

def block_patch(bj, items, specs):
    bkeys = {b['key']: b for b in bj['blocks'] if isinstance(b, dict)}
    for key, upd in specs:
        b = copy.deepcopy(upd)
        b['key'] = key; b['planetLife'] = True
        b.setdefault('light', 0); b.setdefault('lightAtt', 0); b.setdefault('tier', 0)
        if key in bkeys and not bkeys[key].get('planetLife'): raise SystemExit('planet_life.py: %s is someone else\'s block already' % key)
        if key in bkeys: b['id'] = bkeys[key]['id']; bj['blocks'][b['id']] = b
        else: b['id'] = len(bj['blocks']); bj['blocks'].append(b)
        bkeys[key] = b
        it = items.get(key, {})
        it.update({'key': key, 'name': b['name'], 'maxStack': 64, 'icon': 'block:' + key, 'block': key})
        items[key] = it

def items_patch(items, lst):
    for key, name, desc, shape, cols, more in lst:
        if key in items and not items[key].get('planetLife'): raise SystemExit('planet_life.py: %s is someone else\'s item already' % key)
        it = {'key': key, 'name': name, 'maxStack': more.get('maxStack', 64), 'icon': key, 'desc': desc, 'spaceModel': shape, 'spaceCol': cols, 'planetLife': True}
        for k, v in more.items():
            if k != 'maxStack': it[k] = v
        items[key] = it

# ------------------------------------------------------------------ tiles: the new pictures, the blocks' faces
def tiles_patch(d, made, bj, specs):
    tj = json.loads((d / 'tiles.json').read_text()); pm = json.loads((d / 'packmap.json').read_text())
    names, files = tj['names'], tj['files']
    tj['res'] += [32] * max(0, tj['count'] - len(tj['res']))
    entry = {e[0]: i for i, e in enumerate(pm)}
    for rel in made:
        kind, name = rel.split('/')
        if name in names and files[names[name]] != 'textures/%s.png' % rel: raise SystemExit('planet_life.py: the picture %s is someone else\'s already' % name)
        if name not in names:
            names[name] = tj['count']; files.append('textures/%s.png' % rel); tj['res'].append(32); tj['count'] += 1
        e = [name, [name], [name]]
        if name in entry: pm[entry[name]] = e
        else: entry[name] = len(pm); pm.append(e)
    faces = bj['faces']
    while len(faces) < len(bj['blocks']): faces.append(None)
    byKey = {b['key']: b for b in bj['blocks'] if isinstance(b, dict)}
    for key, _ in specs:
        b = byKey[key]; t = b['tex']
        if isinstance(t, str):
            if t not in names: raise SystemExit('planet_life.py: %s: no tile %s' % (key, t))
            f = [names[t]] * 6
        else:
            side = names[t.get('side', t.get('top'))]; top = names[t.get('top', t.get('side'))]; bottom = names[t.get('bottom', t.get('top', t.get('side')))]
            f = [side, side, top, bottom, side, side]
        faces[b['id']] = f
    (d / 'tiles.json').write_text(json.dumps(tj, separators=(',', ':'), ensure_ascii=False))
    (d / 'packmap.json').write_text(json.dumps(pm, separators=(',', ':'), ensure_ascii=False))

# ------------------------------------------------------------------ the worlds' cards
def bodies_patch(d):
    p = d / 'space' / 'bodies.json'
    j = json.loads(p.read_text())
    for k, lst in WORLD_DECOR.items():
        j['bodies'][k]['land']['decor'] = copy.deepcopy(lst)
    ours = {k for k, _ in FLORA}
    for k, lst in (WORLD_FLORA.items() if UPTO >= 3 else []):   # (after the starting system's own, which keep their places)
        L = j['bodies'][k]['land']
        L['flora'] = [f for f in L.get('flora', []) if f['block'] not in ours] + copy.deepcopy(lst)
    doc = j.get('_doc', '')
    if 'decor:' not in doc:
        j['_doc'] = doc + (" decor: the land's stones, boulders, spires, bones, wreckage and vents (tools/port/planet_life.py), placed as the flora is "
                           "(stack: pieces high, a range; patch: [scale, min] only where a slow noise is past min; noCrater: never in a crater's bowl; above: "
                           "only where the land is higher), before it, so a plant never stands where a boulder is.")
    p.write_text(json.dumps(j, indent=1, ensure_ascii=False) + '\n')

# ------------------------------------------------------------------ creatures (stage 4): the life kit's species
# Each a genome for the creature kit (tools/port/life_kit.py): its plan, role, palette (world kind, set), seed, size (times
# its plan's body), parts, pattern, eyes. A reskin keeps a planet-only creature's ways and drops and gives it a body of its
# own from the kit; the rest are new (a home creature the worlds borrowed keeps its home, the worlds get their own kind).
def sp(key, plan, role, pal, seed, size, label, tier, **more):
    g = {'key': key, 'plan': plan, 'role': role, 'pal': pal, 'seed': seed, 'size': size, 'label': label, 'tier': tier}
    g.update(more); return g
SPECIES = [
    # the Moon (airless; the first danger tier): its mites, a wisp of its own, the observatory's warden
    sp('regolith_mite', 'mite', 'blob', ('airless', 0), 101, 1.15, 'a regolith mite', 1, reskin=True, parts={'back': 'plates'}, eyes=4, glowEyes=True),
    sp('moon_wisp', 'floater', 'blob', ('airless', 0), 102, 1.0, 'a moon wisp', 1, ways='crystal_wisp', mobFrom='crystal_wisp', parts={'glow': True, 'back': 'crystals'}, crystal='rime_shard',
       drops=[['rime_shard', 0, 2, 0.6], ['glow_organ', 0, 1, 0.4]]),
    sp('lunar_warden', 'brute', 'neutral', ('airless', 1), 103, 1.2, 'the Lunar Warden', 1, reskin=True, parts={'back': 'crystals', 'crest': 'horns', 'shoulders': 'crystals', 'core': 'crystals'},
       glowEyes=True, eyes=1, crystal='rime_shard', surface='scale'),
    # Rust (dust; the second): hoppers, crawlers and devils of its own, waders on the salt, a lurker in the dust, a snapjaw
    sp('salt_hopper', 'curler', 'curler', ('dust', 1), 201, 1.2, 'a salt hopper', 2, reskin=True, parts={'back': 'plates'}, pattern='mottle'),
    sp('rust_crawler', 'sixer', 'hunter', ('dust', 0), 202, 1.1, 'a rust crawler', 2, reskin=True, parts={'back': 'spines'}, eyes=4, glowEyes=True),
    sp('dust_devil', 'gust', 'drifter', ('dust', 0), 203, 1.0, 'a dust devil', 2, reskin=True),
    sp('brine_wader', 'runner', 'grazer', ('dust', 1), 204, 1.15, 'a brine wader', 2, parts={'crest': 'frill'}, pattern='saddle',
       mob={'speed': 1.7, 'run': 6.5}),
    sp('sand_lurker', 'serpent', 'ambusher', ('dust', 0), 205, 1.9, 'a sand lurker', 2, parts={'crest': 'horns'}, pattern='stripes', eyes=2, glowEyes=True,
       mob={'onHit': None, 'speed': 2.2}),
    sp('snapjaw', 'rooted', 'rooted', ('dust', 1), 206, 1.0, 'a snapjaw', 2, mob={'plantKind': 'snap', 'hp': 20}, drops=[['reed_fibre', 1, 2, 0.8]], eyes=0),
    # Thane (a giant; the third): its sparks and skippers
    sp('spark_wisp', 'floater', 'blob', ('gas', 0), 301, 0.9, 'a spark wisp', 3, reskin=True, ways='crystal_wisp', parts={'glow': True, 'crest': 'feelers'}),
    sp('cloud_skipper', 'moth', 'drifter', ('gas', 1), 302, 1.7, 'a cloud skipper', 3, drops=[['cloud_down', 1, 2, 0.8]], mob={'fly': 5}),
    # Brimstone (volcanic; the third): hoppers, a wisp and hounds of its own, its thistles, the colossus in its caves
    sp('magma_hopper', 'hopper', 'blob', ('volcanic', 0), 401, 1.6, 'a magma hopper', 3, ways='magma_slime', mobFrom='magma_slime', parts={'back': 'crystals'}, crystal='fire_opal', glowEyes=True,
       drops=[['magma_cream', 0, 1, 0.5], ['ember_oil', 0, 1, 0.3]]),
    sp('sulphur_hopper', 'hopper', 'blob', ('volcanic', 1), 402, 1.4, 'a sulphur hopper', 3, ways='sulfur_slime', mobFrom='sulfur_slime', parts={'back': 'spines'}, pattern='spots',
       drops=[['slime_ball', 0, 1, 1], ['sulphur', 0, 2, 0.6]]),
    sp('ember_wisp', 'floater', 'blob', ('volcanic', 0), 403, 1.0, 'an ember wisp', 3, ways='cinder_wisp', mobFrom='cinder_wisp', parts={'glow': True, 'back': 'crystals'}, crystal='fire_opal',
       drops=[['cinder_rod', 0, 1, 0.5], ['ember_spores', 0, 2, 0.5]]),
    sp('ash_hound', 'hunter', 'hunter', ('volcanic', 0), 404, 1.15, 'an ash hound', 3, parts={'crest': 'frill', 'tail': 'club'}, pattern='stripes', glowEyes=True,
       mob={'fireImmune': True, 'onHit': {'fire': 2}}),
    sp('ember_thistle', 'rooted', 'rooted', ('volcanic', 1), 405, 0.85, 'an ember thistle', 3, mob={'plantKind': 'thistle', 'hp': 14, 'fireImmune': True},
       drops=[['ember_spores', 1, 2, 0.8]], eyes=0),
    sp('cinder_colossus', 'brute', 'neutral', ('volcanic', 1), 406, 1.4, 'the Cinder Colossus', 3, mobFrom='cinder_golem',
       parts={'back': 'crystals', 'crest': 'horns', 'shoulders': 'crystals', 'core': 'crystals'}, crystal='fire_opal', glowEyes=True, eyes=1,
       drops=[['cinder_core', 1, 1, 1], ['ferrospar_ingot', 2, 4, 1], ['fire_opal', 1, 2, 0.7], ['cinderite_shard', 1, 2, 0.5]]),
    # the far stars' kinds of world (their life lists: data/space/archetypes.json)
    sp('glade_grazer', 'strider', 'grazer', ('living', 0), 501, 1.25, 'a glade grazer', 5, parts={'crest': 'horns'}, pattern='spots'),
    sp('stalk_cat', 'stalker', 'stalker', ('living', 1), 502, 1.1, 'a stalk cat', 5, parts={'crest': 'feelers'}, pattern='stripes', glowEyes=True),
    sp('prism_moth', 'moth', 'drifter', ('crystal', 0), 503, 1.5, 'a prism moth', 4, drops=[['glowstone_dust', 0, 1, 0.5]], parts={'glow': True}),
    sp('shell_grazer', 'shell', 'grazer', ('frost', 0), 504, 1.8, 'a shell grazer', 4, parts={'back': 'plates'}, mob={'walks': True}),
    sp('frost_weevil', 'sixer', 'hunter', ('frost', 1), 505, 0.8, 'a frost weevil', 4, parts={'crest': 'feelers'}, eyes=4, glowEyes=True, mob={'onHit': {'chill': 3}}),
    sp('puffball_grazer', 'bulk', 'grazer', ('toxic', 1), 506, 1.1, 'a puffball grazer', 4, parts={'back': 'fungus'}),
    sp('burst_bulb', 'rooted', 'rooted', ('toxic', 0), 507, 1.0, 'a burst bulb', 4, mob={'plantKind': 'burst', 'hp': 12}, drops=[['fungal_mould', 1, 2, 0.8]], eyes=0),
    sp('glow_hound', 'hunter', 'hunter', ('radiation', 0), 508, 1.1, 'a glow hound', 4, parts={'back': 'crystals'}, crystal='glowstone_dust', pattern='spots', glowEyes=True),
    sp('shard_crawler', 'sixer', 'neutral', ('crystal', 1), 509, 1.2, 'a shard crawler', 4, parts={'back': 'crystals'}, crystal='amethyst_shard', eyes=4),
]
# the creatures' part drops that are new
CREATURE_ITEMS = [
    ('alien_hide', 'Alien Hide', "The hide of another world's creature. It tans into leather.", 'membrane', [[150, 120, 100], [100, 80, 66], [200, 176, 150]], {}),
    ('alien_horn', 'Alien Horn', "A horn from another world's creature: hard, light, a good tool handle.", 'shard', [[220, 206, 176], [160, 146, 120], [250, 244, 230]], {}),
    ('alien_quill', 'Alien Quill', "A quill from another world's creature's back. Tips an arrow.", 'shard', [[200, 160, 110], [130, 96, 60], [240, 220, 180]], {}),
    ('glow_organ', 'Glow Organ', "The glowing organ of another world's creature. It shines for days.", 'orb', [[200, 250, 220], [110, 180, 150], [255, 255, 240]], {'light': 8}),
]
CREATURE_RECIPES = [
    ('leather', 1, ['alien_hide', 'alien_hide'], {}),
    ('arrow', 4, (['Q', 'S', 'F'], {'Q': 'alien_quill', 'S': 'stick', 'F': 'feather'}), {}),
    ('glowstone', 1, ['glow_organ', 'glow_organ'], {}),
    ('bone_meal', 3, ['alien_horn'], {}),
    # (the plants' produce that isn't food: fungal mould feeds the soil, frost petals a pale dye, glow roots a glowing dust)
    ('bone_meal', 2, ['fungal_mould'], {}),
    ('light_blue_dye', 2, ['frost_petal'], {'group': 'dye'}),
    ('glowstone_dust', 1, ['glow_root', 'glow_root'], {}),
]
# where the new ones live: each world's life list (data/space/bodies.json "life"), the home creatures the worlds borrowed
# swapped for their own; the far kinds' (data/space/archetypes.json) likewise
SWAP = {'crystal_wisp': 'moon_wisp', 'magma_slime': 'magma_hopper', 'sulfur_slime': 'sulphur_hopper', 'cinder_wisp': 'ember_wisp', 'cinder_golem': 'cinder_colossus'}
WORLD_LIFE = {
    'rust': [{"type": "brine_wader", "where": "surface", "weight": 4, "group": [3, 5], "day": True}, {"type": "sand_lurker", "where": "surface", "weight": 2, "group": [1, 1]},
             {"type": "snapjaw", "where": "surface", "weight": 2, "group": [1, 2]}],
    'thane': [{"type": "cloud_skipper", "where": "air", "weight": 3, "group": [2, 4], "day": True}],
    'brimstone': [{"type": "ash_hound", "where": "surface", "weight": 3, "group": [2, 3], "night": True}, {"type": "ember_thistle", "where": "surface", "weight": 2, "group": [1, 3]}],
}
DROP_LIFE = {'brimstone': ['ember_fuseling']}   # (a home creature with no kit kind of its own there: the hounds hunt its night now)
ARCHETYPE_LIFE = {
    'barren': [{"type": "regolith_mite", "where": "cave", "weight": 6, "group": [2, 4]}, {"type": "moon_wisp", "where": "cave", "weight": 2, "group": [1, 1]},
               {"type": "regolith_hopper", "where": "surface", "weight": 4, "group": [2, 4]}],
    'dust': [{"type": "salt_hopper", "where": "surface", "weight": 4, "group": [1, 3], "day": True}, {"type": "dust_devil", "where": "surface", "weight": 2, "group": [1, 1], "day": True},
             {"type": "rust_crawler", "where": "surface", "weight": 5, "group": [1, 2], "night": True}, {"type": "rust_crawler", "where": "cave", "weight": 3, "group": [1, 2]},
             {"type": "brine_wader", "where": "surface", "weight": 3, "group": [3, 5], "day": True}, {"type": "sand_lurker", "where": "surface", "weight": 2, "group": [1, 1]},
             {"type": "snapjaw", "where": "surface", "weight": 2, "group": [1, 2]}],
    'frost': [{"type": "shell_grazer", "where": "surface", "weight": 4, "group": [2, 4], "day": True}, {"type": "frost_weevil", "where": "surface", "weight": 4, "group": [3, 5], "night": True},
              {"type": "frost_weevil", "where": "cave", "weight": 3, "group": [2, 4]}],
    'ember': [{"type": "magma_hopper", "where": "surface", "weight": 4, "group": [1, 2]}, {"type": "ember_wisp", "where": "cave", "weight": 3, "group": [1, 2]},
              {"type": "ash_hound", "where": "surface", "weight": 3, "group": [2, 3], "night": True}, {"type": "ember_thistle", "where": "surface", "weight": 2, "group": [1, 3]},
              {"type": "cinder_colossus", "where": "cave", "weight": 1, "group": [1, 1]}],
    'spore': [{"type": "puffball_grazer", "where": "surface", "weight": 4, "group": [2, 4], "day": True}, {"type": "stalk_cat", "where": "surface", "weight": 2, "group": [1, 1], "night": True},
              {"type": "burst_bulb", "where": "surface", "weight": 3, "group": [1, 3]}, {"type": "shard_crawler", "where": "cave", "weight": 3, "group": [1, 2]}],
    'garden': [{"type": "glade_grazer", "where": "surface", "weight": 5, "group": [3, 6], "day": True}, {"type": "prism_moth", "where": "air", "weight": 3, "group": [2, 4]},
               {"type": "stalk_cat", "where": "surface", "weight": 2, "group": [1, 1], "night": True}, {"type": "glow_hound", "where": "surface", "weight": 1, "group": [2, 3], "night": True}],
}

def creatures(d, P, mobs, models, items, rj):
    import life_kit as LK
    painter = LK.Painter(P)
    made = {}
    kit_doc = {'_doc': 'The creature kit (tools/port/life_kit.py): body plans on the bodies the game animates, the parts that go on them, the palettes per kind of world, '
                       'the roles, size classes and danger tiers, and the species made from it so far (each a genome: plan, role, palette, seed, size, parts).',
               'plans': LK.PLANS, 'palettes': {k: [list(map(list, s)) for s in v] for k, v in LK.PALETTES.items()}, 'roles': LK.ROLES, 'partDrops': LK.PART_DROPS,
               'sizes': [list(s) for s in LK.SIZES], 'tierHp': LK.TIER_HP, 'tierDamage': LK.TIER_DMG, 'species': []}
    for g in SPECIES:
        plan = LK.PLANS[g['plan']]
        pal = LK.PALETTES[g['pal'][0]][g['pal'][1]]
        base = models[plan['base']]
        texes = set()
        for p in base['parts']:
            if p['name'] not in plan['drop'] and 'tex' in p: texes |= LK.texes_of(p['tex'])
        pics = painter.pictures(g['key'], plan, texes, pal, g)
        for t, (name, im) in pics.items(): made['entity/' + name] = im
        part_pics = {}
        for slot, kind in g.get('parts', {}).items():
            if slot == 'glow': continue
            name, im = painter.part_picture(g['key'], kind, pal)
            part_pics[kind] = name; made['entity/' + name] = im
        model = LK.build_model(models, g['key'], plan, g, pics, part_pics)
        if g.get('reskin'):   # its ways and drops kept; its body the kit's, its colour wash gone
            m = mobs[g['key']]; m['model'] = g['key']; m.pop('tint', None); m['planetLife'] = True
            m.pop('variantDefs', None); m.pop('variants', None)   # (the looks it had were the home kind's)
            m['lifeKit'] = {'plan': g['plan'], 'seed': g['seed']}
            if g.get('ways'): m['ways'] = g['ways']   # (its ways: a kind's brain it had lost when it was made from that kind)
            body = mobs.get(plan['base'], {})   # (its hit box the new body's)
            if 'h' in body: m['h'] = round(body['h'] * g['size'], 3); m['w'] = round(body.get('w', m.get('w', 0.5)) * g['size'], 3)
        else:
            planv = dict(plan)
            if g.get('mobFrom'): planv['mob'] = g['mobFrom']
            m = LK.build_mob(mobs, g['key'], planv, g, model)
            if g.get('ways'): m['ways'] = g['ways']
            if g.get('mobFrom'):   # (its ways from the kind it takes them from: keep that kind's numbers, its size's health over its tier)
                src = mobs[g['mobFrom']]
                for k in ('hostile', 'damage', 'speed', 'fireImmune', 'onHit', 'boss', 'knockResist', 'element', 'hopper', 'slimy', 'voice', 'sound', 'glows', 'xp'):
                    if k in src: m[k] = copy.deepcopy(src[k])
                    else: m.pop(k, None)
                m['hp'] = max(m['hp'], src.get('hp', m['hp']))
        kit_doc['species'].append({k: v for k, v in g.items() if k not in ('label',)})
    items_patch(items, CREATURE_ITEMS)
    # their pictures: each from the pack item of its kind, turned
    for k, src, col in (('alien_hide', 'rabbit_hide', (150, 120, 100)), ('alien_horn', 'goat_horn', (220, 206, 176)), ('alien_quill', 'feather', (200, 160, 110)),
                        ('glow_organ', 'glow_ink_sac', (170, 250, 210))):
        made['item/' + k] = recolour(P.pic('item/' + src), col)
    rs = rj['recipes']
    new = []
    for out, n, ins, extra in CREATURE_RECIPES:
        if isinstance(ins, tuple):
            shape, key = ins
            r = {'out': out, 'n': n, 'shape': shape, 'key': key, 'h': len(shape), 'w': len(shape[0])}
        else:
            w = 1 if len(ins) == 1 else 2 if len(ins) <= 4 else 3
            r = {'out': out, 'n': n, 'items': ins, 'w': w, 'h': (len(ins) + w - 1) // w}
        r.update(extra); new.append(r)
    upsert_recipes(rs, 'creatures', new)
    (d / 'space' / 'life_kit.json').write_text(json.dumps(kit_doc, indent=1, ensure_ascii=False) + '\n')
    return made

def life_patch(d):
    p = d / 'space' / 'bodies.json'
    j = json.loads(p.read_text())
    news = {l['type'] for v in WORLD_LIFE.values() for l in v}
    for k, b in j['bodies'].items():
        life = [dict(l, type=SWAP.get(l['type'], l['type'])) for l in b.get('life', []) if l['type'] not in news and l['type'] not in DROP_LIFE.get(k, [])]
        b['life'] = life + copy.deepcopy(WORLD_LIFE.get(k, []))
    p.write_text(json.dumps(j, indent=1, ensure_ascii=False) + '\n')
    p = d / 'space' / 'archetypes.json'
    j = json.loads(p.read_text())
    for k, lst in ARCHETYPE_LIFE.items():
        if k in j['archetypes']: j['archetypes'][k]['life'] = copy.deepcopy(lst)
    p.write_text(json.dumps(j, indent=1, ensure_ascii=False) + '\n')
    p = d / 'space' / 'jobs.json'   # (the waystation's bounties: the worlds' own kinds now)
    j = json.loads(p.read_text())
    for b in j.get('bounty', []):
        if b.get('type') in SWAP:
            b['type'] = SWAP[b['type']]
            b['name'] = {'moon_wisp': 'moon wisps', 'magma_hopper': 'magma hoppers', 'sulphur_hopper': 'sulphur hoppers', 'ember_wisp': 'ember wisps', 'cinder_colossus': 'the cinder colossus'}[b['type']]
    p.write_text(json.dumps(j, indent=1, ensure_ascii=False) + '\n')

# ------------------------------------------------------------------ materials, items and tools (stage 5)
# a mining tool tier per world, along the repair path: each world's metal a material for the game's own made-of-parts
# tools (core/tool_parts.cpp, data/tool_materials.json), its harvest tier the next world's ores want: the Moon's moonsilver
# and Rust's ferrospar and sunbrass cut the giant's and Brimstone's ores (tier 3); Thane's cloudgold and Brimstone's fire
# opal the deep mithril and the far stars' nebulite (tier 4); nebulite itself the hardest there is (tier 5)
TOOL_MATERIALS = {
    'moonsilver': {'items': ['moonsilver_ingot'], 'name': 'Moonsilver', 'prefix': 'moonsilver', 'rgb': [214, 226, 240], 'element': 'frost',
                   'stats': {'tier': 3, 'speed': 9, 'damage': 4, 'durability': 480, 'armor': 0.95, 'armorDur': 1.0}},
    'ferrospar': {'items': ['ferrospar_ingot'], 'name': 'Ferrospar', 'prefix': 'ferrospar', 'rgb': [160, 86, 72], 'element': '',
                  'stats': {'tier': 3, 'speed': 6.5, 'damage': 5, 'durability': 1100, 'armor': 1.15, 'armorDur': 1.8}},
    'sunbrass': {'items': ['sunbrass_ingot'], 'name': 'Sunbrass', 'prefix': 'sunbrass', 'rgb': [240, 180, 80], 'element': 'fire',
                 'stats': {'tier': 3, 'speed': 10.5, 'damage': 4, 'durability': 360, 'armor': 0.85, 'armorDur': 0.8}},
    'cloudgold': {'items': ['cloudgold_ingot'], 'name': 'Cloudgold', 'prefix': 'cloudgold', 'rgb': [250, 236, 170], 'element': '',
                  'stats': {'tier': 4, 'speed': 11, 'damage': 4.5, 'durability': 620, 'armor': 1.0, 'armorDur': 1.2}},
    'fire_opal': {'items': ['fire_opal'], 'name': 'Fire Opal', 'prefix': 'fire_opal', 'rgb': [255, 110, 60], 'element': 'fire',
                  'stats': {'tier': 4, 'speed': 9.5, 'damage': 6, 'durability': 900, 'armor': 1.2, 'armorDur': 1.6, 'fireResist': 0.15}},
    'nebulite': {'items': ['nebulite_shard'], 'name': 'Nebulite', 'prefix': 'nebulite', 'rgb': [150, 110, 220], 'element': '',
                 'stats': {'tier': 5, 'speed': 12, 'damage': 7, 'durability': 2400, 'armor': 1.5, 'armorDur': 2.6}},
}
# the planet materials still drawn as flat pictures pushed out: given the material shapes (assets/item_lowpoly_materials.cpp)
MATERIAL_SHAPES = {
    'mithril_ingot': ('ingot', [[93, 160, 191], [60, 110, 140], [180, 220, 240]]),
    'cinderite_shard': ('shard', [[220, 90, 50], [150, 50, 30], [255, 180, 110]]),
    'sulphur': ('dust', [[230, 210, 60], [170, 150, 30], [255, 245, 150]]),
    'nebulite_shard': ('shard', [[150, 110, 220], [90, 60, 160], [220, 200, 255]]),
    'gust_puff': ('puff', [[230, 236, 240], [190, 200, 210], [255, 255, 255]]),
}
# the gadgets: what they are, their shapes in hand (assets/item_lowpoly_planet.cpp), what they do (sim/planet_tools.cpp)
GADGETS = [
    ('vent_tap', 'Vent Tap', "A canister with a valve and a nozzle. Hold it to a vent or a gas pocket to draw off its gas: storm gas from Thane's storm vents, a gas cell from the rest.",
     'tap', {'ventTap': True, 'durability': 120, 'maxStack': 1}, ('bucket', (176, 182, 190))),
    ('survey_scanner', 'Survey Scanner', "Reads the world you stand on: its air, its warmth, the ores in its rock, what grows and lives there, and the creatures near you and which way they are.",
     'surveyor', {'surveyScanner': True, 'scanRange': 32, 'maxStack': 1}, ('spyglass', (150, 190, 200))),
    ('terrain_shaper', 'Terrain Shaper', "Cuts a ball out of the land where you aim it (its own rock, soil, sand and ice, never what was built) and puts what it was in your bags.",
     'shaper', {'terrainShaper': True, 'shapeRadius': 1.6, 'durability': 400, 'maxStack': 1}, ('brush', (200, 140, 80))),
]
GADGET_RECIPES = [
    ('vent_tap', 1, (['I', 'C', 'I'], {'I': 'iron_ingot', 'C': 'copper_ingot'}), {}),   # (from home: Thane's and Brimstone's gas when the ship reaches them)
    ('survey_scanner', 1, (['GH', 'CR'], {'G': 'glass', 'H': 'heliotite_shard', 'C': 'copper_ingot', 'R': 'redstone'}), {}),   # (Rust's heliotite)
    ('terrain_shaper', 1, (['FFC', ' MF'], {'F': 'ferrospar_ingot', 'C': 'copper_coil', 'M': 'moon_garnet'}), {}),   # (Rust's ferrospar, the Moon's garnet)
]

def materials_patch(d, items, rj, made, P):
    p = d / 'tool_materials.json'
    j = json.loads(p.read_text())
    for k, m in TOOL_MATERIALS.items():
        if k in j['materials'] and not j['materials'][k].get('planetLife'): raise SystemExit('planet_life.py: the tool material %s is someone else\'s already' % k)
        j['materials'][k] = dict(m, planetLife=True)
    p.write_text(json.dumps(j, indent=1, ensure_ascii=False) + '\n')
    for k, (shape, cols) in MATERIAL_SHAPES.items():
        if k in items and not items[k].get('spaceModel'): items[k]['spaceModel'] = shape; items[k]['spaceCol'] = cols
    for key, name, desc, shape, more, (src, col) in GADGETS:
        if key in items and not items[key].get('planetLife'): raise SystemExit('planet_life.py: %s is someone else\'s item already' % key)
        it = {'key': key, 'name': name, 'maxStack': more.get('maxStack', 1), 'icon': key, 'desc': desc, 'spaceModel': shape, 'planetLife': True}
        it.update({k: v for k, v in more.items() if k != 'maxStack'})
        items[key] = it
        made['item/' + key] = recolour(P.pic('item/' + src), col)
    rs = rj['recipes']
    new = []
    for out, n, (shape, key), extra in GADGET_RECIPES:
        r = {'out': out, 'n': n, 'shape': shape, 'key': key, 'h': len(shape), 'w': len(shape[0])}
        r.update(extra); new.append(r)
    upsert_recipes(rs, 'gadgets', new)

def upsert_recipes(rs, tag, new):
    """our recipes (planetLife: tag) made as `new` says, each kept where it stands with its own idx when it's there already
    (so a re-run changes nothing, and others' recipes added since keep theirs); new ones after the rest, gone ones taken out"""
    def sig(r): return json.dumps([r.get('out'), r.get('shape'), r.get('key'), r.get('items')], sort_keys=True)
    have = {sig(r): r for r in rs if isinstance(r, dict) and r.get('planetLife') == tag}
    want = {sig(r) for r in new}
    rs[:] = [r for r in rs if not (isinstance(r, dict) and r.get('planetLife') == tag and sig(r) not in want)]
    idx = max(r.get('idx', 0) for r in rs if isinstance(r, dict)) + 1
    for r in new:
        old = have.get(sig(r))
        if old is not None:
            r['idx'] = old['idx']; r['planetLife'] = tag; old.clear(); old.update(r)
        else:
            r['idx'] = idx; r['planetLife'] = tag; idx += 1; rs.append(r)

# ------------------------------------------------------------------ the kits as part trees (common/part_tree.h)
# data/parts/plant.json, rock.json, creature.json: each kit's plans with their slots, variants (weights, the roles they
# suit) and ranges, for the seed picker to make a world's own from; and every species here as a fixed tree of its own (one
# variant a slot, its numbers in its ranges), which the mesher picks from per plant and per rock (render/mesh_flora.cpp,
# render/mesh_decor.cpp: a block's "plantTree" / "rockTree")
def rng(v):
    return [v, v] if isinstance(v, (int, float)) else list(v)
def slot(name, variants, count=None):
    s = {'slot': name, 'variants': [v if isinstance(v, dict) else {'id': v} for v in variants]}
    if count: s['count'] = count
    return s
def weighted(d):
    return [{'id': k, 'weight': w} for k, w in d.items()]
PLANT_DEFAULTS = {'count': [7, 11], 'height': [0.3, 0.6], 'spread': [0.3, 0.8], 'curl': [0, 0], 'heads': [0, 0], 'scale': [1, 1], 'width': [1, 1]}
def parts_patch(d, bj):
    P = {'_doc': "The plant kit as part trees (render/mesh_flora.cpp; tools/port/planet_life.py writes it): kit_<plan> trees are the kit's plans "
                 "with their leaves and heads weighted for the seed picker; the rest are the other worlds' plants, fixed (a block's \"plantTree\").", 'trees': {}}
    for plan, k in FLORA_KIT['plans'].items():
        t = {'kit': 'plant', 'rig': plan, 'version': 1, 'slots': [], 'ranges': {}}
        if 'leaf' in k: t['slots'].append(slot('leaf', weighted(k['leaf'])))
        if 'head' in k: t['slots'].append(slot('head', weighted(k['head'])))
        for r in ('count', 'height', 'heads', 'curl', 'stack'):
            if r in k: t['ranges'][r] = {'min': k[r][0], 'max': k[r][1], 'int': r in ('count', 'heads', 'stack')} if r in ('count', 'heads', 'stack') else k[r]
        P['trees']['kit_' + plan] = t
    for key, b in FLORA:
        s = b.get('plant')
        if not s: continue
        ranges = {r: rng(s.get(r, PLANT_DEFAULTS[r])) for r in PLANT_DEFAULTS}
        P['trees'][key] = {'kit': 'plant', 'rig': s['plan'], 'version': 1, 'block': key, 'sway': s.get('sway', True),
                           'slots': [slot('leaf', [s.get('leaf', 'blade')]), slot('head', [s.get('head', 'none')])], 'ranges': ranges}
    R = {'_doc': "The rock kit as part trees (render/mesh_decor.cpp; tools/port/planet_life.py writes it): kit_<plan> trees are its plans' ranges "
                 "for the seed picker, with the densities per kind of world in each world kind's tree; the rest are the worlds' own decor, fixed "
                 "(a block's \"rockTree\").", 'trees': {}}
    for plan, k in ROCK_KIT['plans'].items():
        R['trees']['kit_' + plan] = {'kit': 'rock', 'rig': plan, 'version': 1, 'slots': [],
                                     'ranges': {r: ({'min': v[0], 'max': v[1], 'int': True} if r in ('sides', 'count', 'stack') else v) for r, v in k.items()}}
    R['trees']['kit_density'] = {'kit': 'rock', 'rig': 'density', 'version': 1, 'slots': [], 'ranges': {}, 'byKind': ROCK_KIT['byKind']}
    for key, b in DECOR:
        rk = b.get('rock', {})
        ranges = {'scale': rng(rk.get('scale', 1))}
        for r in ('rough', 'flat', 'satellites'):
            if r in rk: ranges[r] = rng(rk[r])
        if 'sides' in rk: ranges['sides'] = {'min': rk['sides'], 'max': rk['sides'], 'int': True}
        if 'count' in rk: ranges['count'] = {'min': rk['count'][0], 'max': rk['count'][1], 'int': True}
        R['trees'][key] = {'kit': 'rock', 'rig': b['organicShape'], 'version': 1, 'block': key, 'slots': [], 'ranges': ranges}
    import life_kit as LK
    BACK = {'none': 3, 'plates': 2, 'spines': 2, 'crystals': 2, 'fungus': 1, 'sail': 1}
    CREST = {'none': 3, 'horns': 2, 'frill': 1, 'feelers': 1}
    WHEN = {'horns': ['grazer', 'hunter', 'neutral', 'curler'], 'frill': ['hunter', 'stalker', 'grazer'], 'fungus': ['grazer', 'curler', 'drifter'],
            'sail': ['hunter', 'stalker', 'ambusher'], 'feelers': ['stalker', 'hunter', 'drifter', 'neutral']}
    def vars_(d):
        return [dict({'id': k, 'weight': w}, **({'when': {'diet': WHEN[k]}} if k in WHEN else {})) for k, w in d.items()]
    C = {'_doc': "The creature kit as part trees (tools/port/life_kit.py builds them into models; the generator picks from them in time): a plan's "
                 "tree is its body (rig: the model it's built on) with the slots its sockets take, each variant's diet the roles it suits; sliders "
                 "(build, reach: -1..1, the proportions that vary together), paint (the surface of the pack's skins it's cut from; the palettes by "
                 "kind of world: data/space/life_kit.json), size (times its body). Every species made so far is a fixed tree of its own.", 'trees': {}}
    for plan, p in LK.PLANS.items():
        slots = [slot('back', vars_(BACK)), slot('crest', vars_(CREST))]
        if p.get('tail'): slots.append(slot('tail', vars_({'none': 3, 'club': 1})))
        if p.get('shoulders'): slots.append(slot('shoulders', vars_({'crystals': 2, 'plates': 1})))
        if plan == 'brute': slots.append(slot('core', vars_({'crystals': 2, 'none': 1})))
        slots.append(slot('glow', [{'id': 'none', 'weight': 3}, {'id': 'on', 'weight': 1, 'rare': True}]))
        C['trees'][plan] = {'kit': 'creature', 'rig': p['base'], 'version': 1, 'slots': slots, 'ranges': {'size': list(p['size'])},
                            'sliders': {'build': [-1, 1], 'reach': [-1, 1]} if plan in LK.SLIDER_PLANS else {},
                            'paint': {'surface': p['surface'], 'patterns': {'plain': 3, 'stripes': 1, 'spots': 1, 'saddle': 1, 'mottle': 1}},
                            'body': {'mob': p['mob'], 'back': p['back'], 'head': p['head'], 'drop': list(p['drop'])}}
    for g in SPECIES:
        parts = g.get('parts', {})
        slots = [slot(s, [('on' if v is True else v)]) for s, v in parts.items()]
        C['trees'][g['key']] = {'kit': 'creature', 'rig': LK.PLANS[g['plan']]['base'], 'version': 1, 'plan': g['plan'], 'slots': slots, 'ranges': {'size': rng(g['size'])},
                                'species': {k: v for k, v in g.items() if k not in ('parts', 'size')}}
    pd = d / 'parts'; pd.mkdir(exist_ok=True)
    for name, j in (('plant', P), ('rock', R), ('creature', C)):
        (pd / (name + '.json')).write_text(json.dumps(j, indent=1, ensure_ascii=False) + '\n')
    # the blocks name their trees
    byKey = {b['key']: b for b in bj['blocks'] if isinstance(b, dict)}
    for key, b in FLORA:
        if key in P['trees'] and key in byKey: byKey[key]['plantTree'] = 'plant/' + key
    for key, b in DECOR:
        if key in byKey: byKey[key]['rockTree'] = 'rock/' + key

def main(d):
    d = pathlib.Path(d)
    made = pictures(d)
    bj = json.loads((d / 'blocks.json').read_text()); items = json.loads((d / 'items.json').read_text())
    specs = DECOR + (FLORA if UPTO >= 3 else [])
    for key, b in FLORA:   # (each plant's numbers on its plan, in data)
        if b['organicShape'] in PLANT_SPECS: b['plant'] = dict(PLANT_SPECS[b['organicShape']], **PLANT_OWN.get(key, {}))
    block_patch(bj, items, specs)
    if UPTO >= 3:
        kits = {'_doc': "The plant and rock kits (render/mesh_flora.cpp, render/mesh_decor.cpp; tools/port/planet_life.py): each kit's plans, their slots with "
                        "how often each variant turns up, their numbers' ranges, and the fixed species made from them (blocks.json \"plant\" and \"rock\"); "
                        "the rocks' densities by kind of world, per chunk (from the references' own tables).",
                'flora': dict(FLORA_KIT, species={k: b['plant'] for k, b in FLORA if 'plant' in b}),
                'rocks': dict(ROCK_KIT, species={k: dict(b.get('rock', {}), plan=b['organicShape']) for k, b in DECOR})}
        (d / 'space' / 'flora_kit.json').write_text(json.dumps(kits, indent=1, ensure_ascii=False) + '\n')
    for b in bj['blocks']:   # (Thane's storm vents breathe too: render/planet_fx_layer.cpp)
        if isinstance(b, dict) and b.get('key') == 'storm_vent': b['planetVent'] = 'storm'
    if UPTO >= 3: items_patch(items, PRODUCE)
    if UPTO >= 4:
        mobs = json.loads((d / 'mobs.json').read_text()); models = json.loads((d / 'models.json').read_text()); rj = json.loads((d / 'recipes.json').read_text())
        made.update(creatures(d, Pack(d), mobs, models, items, rj))
        if UPTO >= 5: materials_patch(d, items, rj, made, Pack(d))
        (d / 'mobs.json').write_text(json.dumps(mobs, separators=(',', ':'), ensure_ascii=False))
        (d / 'models.json').write_text(json.dumps(models, separators=(',', ':'), ensure_ascii=False))
        (d / 'recipes.json').write_text(json.dumps(rj, separators=(',', ':'), ensure_ascii=False))
    tiles_patch(d, made, bj, specs)
    for k, im in made.items():   # (saved once every name is known to be ours: tiles_patch stops on another's)
        p = d / 'textures' / (k + '.png'); p.parent.mkdir(parents=True, exist_ok=True)
        im.save(p)
    bodies_patch(d)
    if UPTO >= 4: life_patch(d); parts_patch(d, bj)
    (d / 'blocks.json').write_text(json.dumps(bj, separators=(',', ':'), ensure_ascii=False))
    (d / 'items.json').write_text(json.dumps(items, separators=(',', ':'), ensure_ascii=False))
    print('planet_life: %d pictures, %d decor blocks, %d plants, %d produce; the four worlds\' decor and plants' % (len(made), len(DECOR), len(FLORA), len(PRODUCE)))

UPTO = 99   # (--upto N: only the stages up to N, as they were committed one by one)
if __name__ == '__main__':
    args = [a for a in sys.argv[1:]]
    if '--upto' in args: i = args.index('--upto'); UPTO = int(args[i + 1]); del args[i:i + 2]
    main(args[0] if args else 'data')
