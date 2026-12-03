#!/usr/bin/env python3
# tools/port/home_flora.py — the home world's small plants low-poly, from the plant kit (the owner, 2026-12-01: "make sure
# the home planet gets low poly flora and fauna as well, like the grass and stuff, so all matches"). Writes their part
# trees (data/parts/home_plant.json, family "plant": a tree's rig is the plan render/mesh_home_flora.cpp draws, its slots
# the leaf and the head, its ranges the numbers each plant picks for its place) and names each plant's tree on its block
# (blocks.json "plantTree"). Only how a plant is drawn changes: its block, drops, harvest and growth stay as they were.
# Idempotent: run alone on data/ (hooked in at the end of data_patches.py).
#   python3 tools/port/home_flora.py data
import json, pathlib, sys


def rng(lo, hi): return [lo, hi]
def irng(lo, hi): return {'min': lo, 'max': hi, 'int': True}


def tree(plan, leaf=('blade',), head=('none',), **kw):
    t = {'kit': 'plant', 'rig': plan, 'version': 1,
         'slots': [{'slot': 'leaf', 'variants': [{'id': v} for v in leaf]}, {'slot': 'head', 'variants': [{'id': v} for v in head]}],
         'ranges': {}}
    for k in ('count', 'height', 'spread', 'heads', 'scale', 'width'):
        if k in kw: t['ranges'][k] = kw.pop(k)
    t.update(kw)   # (double, stages, sway, leafLen, headSize, headTile)
    return t


# the trees: what each kind of plant is drawn as
TREES = {
    'home_grass': tree('tuft', count=irng(5, 8), height=rng(0.42, 0.75), spread=rng(0.25, 0.55), width=rng(1.0, 1.35)),   # (as many quads as the voxel clump it was)
    'home_tall_grass': tree('tuft', count=irng(8, 12), height=rng(1.35, 1.8), spread=rng(0.2, 0.45), width=rng(1.0, 1.3), double=True),
    'home_fern': tree('rosette', leaf=('frond',), count=irng(5, 8), height=rng(0.55, 0.85), spread=rng(0.5, 0.9), width=rng(1.1, 1.4)),
    'home_large_fern': tree('rosette', leaf=('frond',), count=irng(6, 9), height=rng(1.3, 1.75), spread=rng(0.4, 0.8), width=rng(1.3, 1.6), double=True),
    'home_flower': tree('rosette', head=('flower',), count=irng(3, 5), height=rng(0.4, 0.6), heads=irng(1, 2), width=rng(1.0, 1.3)),
    'home_flower_ball': tree('rosette', head=('bulb',), count=irng(3, 4), height=rng(0.5, 0.75), heads=irng(1, 1), scale=rng(0.75, 0.9)),
    'home_flower_bells': tree('rosette', head=('puff',), count=irng(3, 5), height=rng(0.35, 0.6), heads=irng(2, 4), scale=rng(0.9, 1.1)),
    'home_tall_flower': tree('bush', leaf=('lump',), head=('bulb',), count=irng(5, 7), height=rng(1.25, 1.6), spread=rng(0.3, 0.55), heads=irng(8, 11), double=True, headSize=1.5),
    'home_sunflower': tree('sunflower', height=rng(1.55, 1.8), double=True, headTile='sunflower_front'),
    'home_sapling': tree('sapling', count=irng(3, 5), height=rng(0.6, 0.85), spread=rng(0.4, 0.8)),
    'home_leafy_bush': tree('bush', leaf=('lump',), count=irng(4, 6), height=rng(0.5, 0.75), spread=rng(0.35, 0.6)),
    'home_flowering_bush': tree('bush', leaf=('lump',), head=('flower',), count=irng(4, 6), height=rng(0.5, 0.75), spread=rng(0.35, 0.6), heads=irng(3, 4)),
    'home_berry_bush': tree('bush', leaf=('lump',), head=('bulb',), count=irng(4, 6), height=rng(0.55, 0.8), spread=rng(0.35, 0.6), heads=irng(3, 4), scale=rng(0.9, 1.0)),
    'home_dead_bush': tree('bush', leaf=('none',), count=irng(4, 6), height=rng(0.45, 0.7), spread=rng(0.5, 0.9)),
    'home_mushroom': tree('mushroom', height=rng(0.32, 0.5), sway=False),
    'home_crop_grain': tree('tuft', head=('ear',), count=irng(9, 13), height=rng(0.8, 0.95), spread=rng(0.1, 0.25), heads=irng(5, 8), stages=True),
    'home_crop_root': tree('rosette', leaf=('frond',), count=irng(4, 6), height=rng(0.4, 0.55), spread=rng(0.3, 0.6), stages=True),
    'home_crop_onion': tree('tuft', count=irng(5, 7), height=rng(0.45, 0.6), spread=rng(0.1, 0.2), width=rng(1.2, 1.4), stages=True),
    'home_crop_leafy': tree('bush', leaf=('broad',), count=irng(3, 5), height=rng(0.45, 0.65), spread=rng(0.4, 0.7), width=rng(1.3, 1.6), stages=True),
    'home_crop_fruit': tree('bush', leaf=('broad',), head=('bulb',), count=irng(3, 5), height=rng(0.55, 0.8), spread=rng(0.35, 0.6), heads=irng(3, 4), width=rng(1.2, 1.5), stages=True),
    'home_crop_cabbage': tree('rosette', leaf=('broad',), count=irng(6, 8), height=rng(0.35, 0.45), width=rng(2.2, 2.6), stages=True, leafLen=1.0),
    'home_crop_corn': tree('tuft', leaf=('broad',), head=('ear',), count=irng(4, 6), height=rng(1.0, 1.15), spread=rng(0.1, 0.2), heads=irng(1, 2), width=rng(1.0, 1.2), scale=rng(1.2, 1.3), stages=True),
    'home_sugar_cane': tree('cane', sway=False),
    'home_kelp': tree('kelp', sway=False),
    'home_seagrass': tree('tuft', count=irng(5, 8), height=rng(0.5, 0.85), spread=rng(0.15, 0.35), width=rng(1.1, 1.4)),
    'home_vine': tree('vine', count=irng(4, 6), width=rng(0.85, 1.15)),   # (a place's own: its strands' thickness too)
    'home_lily_pad': tree('pad', scale=rng(0.9, 1.05), sway=False),
    # the caves, the Nether and the End, and the rest of the home world's plants
    'home_puff_grass': tree('tuft', head=('puff',), count=irng(5, 8), height=rng(0.45, 0.75), spread=rng(0.2, 0.45), heads=irng(3, 5), width=rng(1.0, 1.3)),
    'home_cattail': tree('tuft', head=('cattail',), count=irng(6, 9), height=rng(1.35, 1.7), spread=rng(0.05, 0.18), heads=irng(1, 2), width=rng(0.9, 1.1), double=True),
    'home_pitcher': tree('rosette', leaf=('broad',), head=('pod',), count=irng(5, 7), height=rng(1.1, 1.4), heads=irng(1, 1), width=rng(1.6, 2.0), double=True, leafLen=0.75),
    'home_succulent': tree('rosette', leaf=('broad',), count=irng(8, 10), height=rng(0.26, 0.36), spread=rng(0.05, 0.2), width=rng(1.8, 2.2), leafLen=0.8, sway=False),
    'home_web': tree('web', sway=False),
    'home_bamboo': tree('cane', count=irng(1, 1), width=rng(1.55, 1.75), sway=False),   # (one thick jointed stalk, leaves off its joints)
    'home_vent': tree('spike', sway=False),   # (a smoker's chimney of stone: a cone up from its floor)
    'home_petals': tree('litter', count=irng(9, 12), height=rng(0.02, 0.03), scale=rng(0.9, 1.1), sway=False),
    'home_litter': tree('litter', count=irng(10, 14), height=rng(0.02, 0.03), scale=rng(1.0, 1.25), sway=False),
    'home_cocoa': tree('pod', sway=False, stages=True),
    'home_crop_wart': tree('tuft', head=('bulb',), count=irng(4, 6), height=rng(0.3, 0.45), spread=rng(0.3, 0.5), heads=irng(3, 5), width=rng(1.2, 1.4), stages=True),
    'home_crystal_small': tree('crystal', count=irng(3, 4), height=rng(0.22, 0.32), scale=rng(0.7, 0.8), sway=False),
    'home_crystal_medium': tree('crystal', count=irng(4, 5), height=rng(0.38, 0.5), scale=rng(0.85, 0.95), sway=False),
    'home_crystal_large': tree('crystal', count=irng(4, 6), height=rng(0.58, 0.7), sway=False),
    'home_crystal_cluster': tree('crystal', count=irng(5, 7), height=rng(0.75, 0.9), scale=rng(1.0, 1.15), sway=False),
    'home_strand': tree('strand', count=irng(2, 3), width=rng(0.85, 1.2), sway=False),
    'home_strand_berries': tree('strand', head=('glow',), count=irng(2, 3), heads=irng(1, 1), width=rng(0.85, 1.2), sway=False),
    'home_coral': tree('coral', count=irng(3, 5), height=rng(0.6, 0.85), sway=False),
    'home_coral_bubble': tree('coral', head=('bulb',), count=irng(3, 4), height=rng(0.55, 0.75), sway=False),
    'home_coral_brain': tree('coral', leaf=('lump',), height=rng(0.5, 0.65), sway=False),
    'home_coral_fan': tree('fan', count=irng(5, 7), height=rng(0.45, 0.6), sway=False),
    'home_lichen': tree('lichen', count=irng(4, 7), sway=False),
    'home_blossom': tree('blossom', sway=False),
    'home_pile': tree('pile', count=irng(3, 5), height=rng(0.28, 0.38), sway=False),
    'home_spike': tree('spike', sway=False),
    'home_chorus': tree('chorus', sway=False),
}

# the home world's small plants, by the tree each takes (a key the data hasn't is skipped)
PLANTS = {
    'home_web': ['cobweb'],
    'home_cocoa': ['cocoa'],
    'home_bamboo': ['bamboo'],
    'home_petals': ['pink_petals'],
    'home_litter': ['leaf_litter_green', 'leaf_litter_red', 'leaf_litter_orange', 'leaf_litter_yellow', 'leaf_litter_brown', 'leaf_pile', 'algae', 'azolla', 'helvola'],
    'home_vent': ['pn_smoker'],
    'home_grass': ['soul_catcher', 'tall_grass', 'dry_grass', 'marram_grass', 'jungle_grass', 'beach_grass', 'frigid_grass', 'oat_grass', 'scorched_grass', 'sedge_grass', 'melic_grass'],
    'home_tall_grass': ['tall_grass_double', 'tall_beach_grass', 'tall_frigid_grass', 'tall_oat_grass', 'tall_scorched_grass', 'tall_sedge_grass', 'tall_melic_grass'],
    'home_fern': ['fern', 'flaxen_fern', 'lush_fern'],
    'home_large_fern': ['large_fern', 'large_flaxen_fern', 'large_lush_fern'],
    'home_flower': ['flower_red', 'flower_yellow', 'blue_orchid', 'azure_bluet', 'red_tulip', 'orange_tulip', 'white_tulip', 'pink_tulip', 'oxeye_daisy',
                    'cornflower', 'anemone', 'black_iris', 'blue_iris', 'hibiscus', 'protea', 'tiger_lily', 'purple_wildflower', 'yellow_wildflower',
                    'carnation', 'gardenia', 'marigold', 'torchflower', 'dwarf_blossoms', 'ruby_blossoms'],
    'home_flower_ball': ['allium'],
    'home_flower_bells': ['lily_of_the_valley', 'bluebell', 'bluebells', 'foxglove', 'snapdragon', 'lavender', 'heather', 'white_heather', 'red_heather', 'purple_heather'],
    'home_tall_flower': ['lilac', 'rose_bush', 'peony'],
    'home_sunflower': ['sunflower'],
    'home_sapling': ['sapling', 'birch_sapling', 'spruce_sapling', 'jungle_sapling', 'acacia_sapling', 'dark_oak_sapling', 'cherry_sapling', 'mangrove_propagule',
                     'pine_sapling', 'aspen_sapling', 'palm_sapling', 'cacao_sapling', 'eucalyptus_sapling', 'thorn_sapling', 'shrub_sapling', 'banana_sapling',
                     'lemon_sapling', 'olive_sapling', 'orange_sapling', 'peach_sapling', 'plum_sapling', 'poplar_sapling'],
    'home_leafy_bush': ['azalea', 'silverbush', 'berry_bush_empty', 'wintergreen_bush_empty', 'blueberry_bush_empty', 'raspberry_bush_empty', 'blackberry_bush_empty',
                        'bunchberry_bush_empty', 'cranberry_bush_empty', 'snowberry_bush_empty', 'elderberry_bush_empty', 'gooseberry_bush_empty', 'cloudberry_bush_empty'],
    'home_flowering_bush': ['flowering_azalea'],
    'home_berry_bush': ['berry_bush', 'wintergreen_bush', 'blueberry_bush', 'raspberry_bush', 'blackberry_bush', 'bunchberry_bush', 'cranberry_bush', 'snowberry_bush',
                        'elderberry_bush', 'gooseberry_bush', 'cloudberry_bush', 'red_bearberries', 'green_bearberries', 'purple_bearberries'],
    'home_dead_bush': ['dead_bush'],
    'home_mushroom': ['brown_mushroom', 'red_mushroom'],
    'home_crop_grain': ['wheat_crop', 'barley_crop', 'oat_crop', 'rye_crop', 'rice_crop'],
    'home_crop_root': ['carrot_crop', 'beetroot_crop'],
    'home_crop_onion': ['onion_crop', 'garlic_crop'],
    'home_crop_leafy': ['potato_crop', 'jute_crop', 'soybean_crop', 'pumpkin_stem', 'melon_stem'],
    'home_crop_fruit': ['tomato_crop', 'pepper_crop', 'strawberry_crop', 'green_beans_crop', 'squash_crop'],
    'home_crop_cabbage': ['cabbage_crop'],
    'home_crop_corn': ['corn_crop'],
    'home_sugar_cane': ['sugar_cane'],
    'home_kelp': ['kelp'],
    'home_seagrass': ['seagrass'],
    'home_vine': ['vine'],
    'home_lily_pad': ['lily_pad'],
    'home_puff_grass': ['umbrella_moss', 'twisted_umbrella_moss', 'aeridium'],
    'home_cattail': ['cattail'],
    'home_pitcher': ['pitcher_plant'],
    'home_succulent': ['aureate_succulent', 'drowsy_succulent', 'foamy_succulent', 'imperial_succulent', 'ornate_succulent', 'regal_succulent', 'sage_succulent'],
    'home_crop_wart': ['nether_wart'],
    'home_crystal_small': ['small_amethyst_bud'],
    'home_crystal_medium': ['medium_amethyst_bud'],
    'home_crystal_large': ['large_amethyst_bud', 'smaragdant_crystal_shard'],
    'home_crystal_cluster': ['amethyst_cluster', 'emberglass_cluster', 'red_crystal_cluster', 'rubyglass_growth', 'hollow_crystal'],
    'home_strand': ['cave_vines', 'weeping_vines', 'twisting_vines', 'hanging_roots', 'mossy_glowshroom_fur', 'amaranita_fur', 'dense_vine', 'twisted_vine',
                    'jungle_vine', 'blue_vine', 'black_vine', 'golden_vine', 'eye_vine', 'filalux'],
    'home_strand_berries': ['cave_vines_lit', 'blooming_vine', 'tenanea_flowers'],
    'home_coral': ['tube_coral', 'fire_coral', 'horn_coral'],
    'home_coral_bubble': ['bubble_coral'],
    'home_coral_brain': ['brain_coral'],
    'home_coral_fan': ['tube_coral_fan', 'brain_coral_fan', 'bubble_coral_fan', 'fire_coral_fan', 'horn_coral_fan'],
    'home_lichen': ['glow_lichen'],
    'home_blossom': ['spore_blossom'],
    'home_pile': ['bone_pile', 'magmatic_boulder', 'sulfuric_boulder'],
    'home_spike': ['end_stone_stalactite'],
    'home_chorus': ['chorus_plant', 'chorus_flower'],
}
# the other worlds' kinds: more of the home world's grasses, ferns, flowers, bushes, fungi and canes
MORE = {
    'home_grass': ['crimson_roots', 'warped_roots', 'nether_sprouts', 'spinifex', 'creeping_moss', 'chorus_grass', 'crystal_grass', 'shadow_plant', 'bushy_grass',
                   'amber_grass', 'jungle_grass_be', 'fracturn', 'lamellarium', 'inflexia', 'needlegrass', 'murkweed', 'cave_grass', 'tail_moss', 'cyan_moss',
                   'twisted_moss', 'red_bitter_sprouts', 'green_bitter_sprouts', 'purple_bitter_sprouts'],
    'home_fern': ['vaiolush_fern', 'clawfern', 'charnia_cyan', 'charnia_purple', 'charnia_red', 'charnia_orange', 'charnia_green'],
    'home_flower': ['sky_bloom', 'blooming_cooksonia', 'lutebus', 'white_flower', 'purple_flower', 'end_lily'],
    'home_flower_ball': ['globulagus', 'orango', 'blue_bulbs'],
    'home_leafy_bush': ['salteago', 'ruscus', 'black_bush', 'breathleaf'],
    'home_berry_bush': ['shadow_berry', 'black_apple_bush'],
    'home_mushroom': ['crimson_fungus', 'warped_fungus', 'lucis_mushroom', 'jellyfish_mushroom', 'purple_polypore', 'aurant_polypore'],
    'home_sugar_cane': ['nether_reed'],
    'home_crop_leafy': ['desert_turnip_stem'],
}
for k, v in MORE.items(): PLANTS[k] = PLANTS[k] + v


def main(d):
    d = pathlib.Path(d)
    (d / 'parts').mkdir(exist_ok=True)
    out = {'_doc': 'The home world\'s small plants on the plant kit (render/mesh_home_flora.cpp; tools/port/home_flora.py writes it): '
                   'each tree\'s rig is the plan it is drawn as, its leaf and head slots and its ranges picked for each plant by its place.',
           'family': 'plant', 'trees': TREES}
    text = json.dumps(out, indent=1) + '\n'
    tp = d / 'parts' / 'home_plant.json'
    wrote = not tp.exists() or tp.read_text() != text
    if wrote: tp.write_text(text)
    bp = d / 'blocks.json'
    bj = json.loads(bp.read_text())
    by = {b['key']: b for b in bj['blocks']}
    n = 0; missing = []
    want = {}
    for t, keys in PLANTS.items():
        for k in keys:
            if k not in by: missing.append(k); continue
            want[k] = 'plant/' + t
    for k, t in want.items():
        if by[k].get('plantTree') != t: by[k]['plantTree'] = t; n += 1
    # the reef's coral blocks: low-poly coral heads, not cubes (the owner, 2026-12-02: "why is there still coral blocks ...
    # not turned into low poly 3D plants"): drawn by render/mesh_organic.cpp's coral head (their kind's shape, their own
    # picture), still whole blocks to stand on and mine
    for k in ('tube_coral_block', 'brain_coral_block', 'bubble_coral_block', 'fire_coral_block', 'horn_coral_block', 'dead_coral_block'):
        if k in by and not by[k].get('organic'): by[k]['organic'] = True; n += 1
    if n: bp.write_text(json.dumps(bj, separators=(',', ':'), ensure_ascii=False))
    print('home_flora: %d trees%s, %d of %d plants newly named their tree%s' % (len(TREES), ' (written)' if wrote else '', n, len(want),
          ('; not in this data: ' + ', '.join(missing)) if missing else ''))


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
