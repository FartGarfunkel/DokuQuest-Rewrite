#!/usr/bin/env python3
"""tools/port/procgen_palettes.py — the worlds' palettes (docs/superpowers/specs/2026-12-01-procgen-design.md, step 3):
our own palettes, every colour taken from the DokuQuest Base pack's own pictures, so whatever a world paints with them
reads as painted by the pack's hand. About sixty kinds (grass, leaf, bark, rock, sand, fur, scale, shell, glow, paint...),
each a list of swatches; a swatch is one pack picture's ramp (four colours, dark to light, the averages of its pixels'
brightness bands, its outline pixels left out), or a tinted picture's ramp (the pack paints leaves and grass grey and tints
them by the colour maps: the ramp is the picture's greys times a colour map's colour, as the game draws them), or a colour
map's own colour (grass and foliage: the swatch keeps the climate bytes that give it, so a world's ground tint is the
pick). A planet picks one swatch of each kind (gen/planet_record.cpp), within what its kind of world allows (tags: the
swatch's hue family; "alien" for a colour that kind doesn't have at home), so a world's plants, creatures and rocks agree.

Writes data/space/palettes.json. Idempotent: run it alone on data/ (then ninja copies data/ to build/).

  python3 tools/port/procgen_palettes.py [data]"""
import colorsys, json, pathlib, sys
from PIL import Image

TEX = None   # set in main: the pack's textures folder


def load(rel):
    p = TEX / (rel + '.png')
    if not p.exists():
        return None
    im = Image.open(p).convert('RGBA')
    if im.height > im.width and im.height % im.width == 0:   # (an animated strip: its first frame)
        im = im.crop((0, 0, im.width, im.width))
    return im


def lum(c): return 0.3 * c[0] + 0.59 * c[1] + 0.11 * c[2]
def hsv(c): return colorsys.rgb_to_hsv(c[0] / 255, c[1] / 255, c[2] / 255)
def hexc(c): return '#%02x%02x%02x' % tuple(max(0, min(255, int(round(v)))) for v in c[:3])


def pixels(im, mask=None, alpha=128):
    px = [p for p in im.get_flattened_data() if p[3] > alpha]
    if mask:
        px = [p for p in px if mask(p)]
    # the outline: the darkest few, when they're much darker than the rest (the pack's drawn edges)
    if len(px) > 12:
        ls = sorted(lum(p) for p in px)
        cut = ls[len(ls) // 2] * 0.28
        kept = [p for p in px if lum(p) > cut]
        if len(kept) > len(px) * 0.6:
            px = kept
    return px


def ramp_of(px):
    """four colours, dark to light: the mean of each brightness band (0-20%, 20-45%, 45-75%, 75-100%)"""
    if len(px) < 4:
        return None
    s = sorted(px, key=lum)
    n = len(s)
    out = []
    for a, b in ((0, 0.2), (0.2, 0.45), (0.45, 0.75), (0.75, 1.0)):
        band = s[int(n * a):max(int(n * a) + 1, int(n * b))]
        out.append(tuple(sum(p[i] for p in band) / len(band) for i in range(3)))
    return out


def dominant(px):
    """the pixels of the picture's commonest hue family (a creature's sheet: its coat, not its eyes and hooves)"""
    buckets = {}
    for p in px:
        h, s, v = hsv(p)
        key = 'grey' if s < 0.16 else int(h * 12) % 12
        buckets.setdefault(key, []).append(p)
    best = max(buckets.values(), key=len)
    return best if len(best) >= len(px) * 0.25 else px


def family(c):
    h, s, v = hsv(c)
    if v < 0.16: return 'black'
    if s < 0.14: return 'white' if v > 0.78 else 'grey'
    if s < 0.32 and 0.03 < h < 0.17 and v < 0.75: return 'brown'
    deg = h * 360
    for lim, name in ((14, 'red'), (40, 'orange'), (66, 'yellow'), (160, 'green'), (195, 'teal'), (255, 'blue'), (290, 'purple'), (335, 'pink'), (361, 'red')):
        if deg < lim:
            if name in ('orange', 'yellow') and v < 0.55: return 'brown'
            return name
    return 'grey'


def greyish(im):
    px = [p for p in im.get_flattened_data() if p[3] > 128]
    return bool(px) and sum(hsv(p)[1] for p in px) / len(px) < 0.06


def tint(px, colour):
    """the pack's grey picture as the game draws it: each grey times the colour"""
    return [(p[0] * colour[0] / 255, p[1] * colour[1] / 255, p[2] * colour[2] / 255, p[3]) for p in px]


# the colour maps: the game reads them at (temperature, humidity) bytes (render/mesher.cpp climateTint); a swatch keeps the
# bytes that give it
def colormap_samples(name, n):
    im = Image.open(TEX / 'colormap' / (name + '.png')).convert('RGBA')
    W, H = im.size
    out = []
    side = int(round(n ** 0.5))
    for j in range(side):
        for i in range(side):
            t = (i + 0.5) / side             # temperature 0..1
            h = (j + 0.5) / side * t         # humidity, scaled by temperature (the map's lit triangle)
            x = int((1 - t) * (W - 1)); y = int((1 - h) * (H - 1))
            c = im.getpixel((x, y))
            if c[3] < 128: continue
            out.append(((c[0], c[1], c[2]), int(t * 255), int(h / max(t, 1e-6) * 255)))
    return out


def sat_mask(lo=0.3):
    return lambda p: hsv(p)[1] >= lo and hsv(p)[2] > 0.2


def green_mask(p):
    h, s, v = hsv(p)
    return s > 0.18 and 0.18 < h < 0.48


B = lambda *names: ['block/' + n for n in names]
E = lambda *names: ['entity/' + n for n in names]
COLOURS16 = ['white', 'light_gray', 'gray', 'black', 'brown', 'red', 'orange', 'yellow', 'lime', 'green', 'cyan', 'light_blue', 'blue', 'purple', 'magenta', 'pink']

# kind -> (sources, how). how: 'ramp' (the picture's ramp), 'petal' (its saturated pixels: a flower's petals), 'green'
# (its green pixels), 'dom' (its commonest hue: a creature's coat), ('tint', map) (a grey picture tinted by the map's colours)
KINDS = {
    # what grows
    'grass':      ('colormap:grass', 64),
    'foliage':    ('colormap:foliage', 64),
    'leaf':       (B('oak_leaves', 'spruce_leaves', 'birch_leaves', 'jungle_leaves', 'acacia_leaves', 'dark_oak_leaves', 'mangrove_leaves'), ('tint', 'foliage', 5)),
    'leaf_bright': (B('cherry_leaves', 'azalea_leaves', 'flowering_azalea_leaves', 'orange_poplar_leaves', 'pale_oak_leaves', 'cloud_leaves', 'bn_willow_leaves', 'dead_red_poplar_leaves', 'dead_yellow_poplar_leaves', 'dead_orange_poplar_leaves'), 'ramp'),
    'leaf_dead':  (B('dead_oak_leaves', 'dead_birch_leaves', 'dead_spruce_leaves', 'dead_jungle_leaves', 'dead_acacia_leaves', 'dead_dark_oak_leaves', 'dead_mangrove_leaves', 'dead_cherry_leaves', 'dead_azalea_leaves', 'dead_pale_oak_leaves'), 'ramp'),
    'leaf_alien': (B('warped_wart_block', 'nether_wart_block', 'sculk', 'chorus_plant', 'chorus_flower', 'crimson_nylium_top', 'warped_nylium_top', 'amethyst_block', 'tube_coral_block', 'brain_coral_block', 'bubble_coral_block', 'fire_coral_block', 'horn_coral_block', 'red_moss_block', 'shroomlight', 'twisting_vines'), 'ramp'),
    'plant':      (B('fern', 'bush', 'kelp_plant', 'seagrass', 'vine', 'lily_pad', 'cactus_side', 'sugar_cane', 'bamboo_stalk', 'big_dripleaf_top', 'small_dripleaf_top', 'moss_block', 'azalea_top', 'glow_lichen', 'hanging_roots', 'sweet_berry_bush_stage3', 'pale_moss_block'), 'green'),
    'flower':     (B('poppy', 'dandelion', 'blue_orchid', 'allium', 'azure_bluet', 'red_tulip', 'orange_tulip', 'white_tulip', 'pink_tulip', 'oxeye_daisy', 'cornflower', 'lily_of_the_valley', 'wither_rose', 'torchflower', 'pink_petals', 'lilac_top', 'peony_top', 'rose_bush_top', 'sunflower_front', 'cactus_flower', 'tiger_lily', 'golden_dandelion'), 'petal'),
    'fruit':      (B('sweet_berry_bush_stage3', 'cave_vines_lit', 'cocoa_stage2', 'melon_side', 'pumpkin_side', 'chorus_flower', 'torchflower', 'beetroots_stage3', 'carrots_stage3', 'potatoes_stage3'), 'petal'),
    'bark':       (B('oak_log', 'spruce_log', 'birch_log', 'jungle_log', 'acacia_log', 'dark_oak_log', 'mangrove_log', 'cherry_log', 'pale_oak_log', 'poplar_log', 'bn_willow_log', 'crimson_stem', 'warped_stem', 'mushroom_stem'), 'ramp'),
    'wood':       (B('oak_planks', 'spruce_planks', 'birch_planks', 'jungle_planks', 'acacia_planks', 'dark_oak_planks', 'mangrove_planks', 'cherry_planks', 'bamboo_planks', 'crimson_planks', 'warped_planks', 'pale_oak_planks', 'poplar_planks'), 'ramp'),
    'stem':       (B('stripped_oak_log', 'stripped_birch_log', 'stripped_spruce_log', 'stripped_jungle_log', 'stripped_acacia_log', 'stripped_cherry_log', 'stripped_crimson_stem', 'stripped_warped_stem', 'mushroom_stem', 'bamboo_stalk', 'sugar_cane'), 'ramp'),
    'fungus':     (B('red_mushroom_block', 'brown_mushroom_block', 'mushroom_stem', 'crimson_fungus', 'warped_fungus', 'nether_wart_block', 'warped_wart_block', 'shroomlight', 'red_mushroom', 'brown_mushroom', 'mycelium_top'), 'ramp'),
    'coral':      (B('tube_coral_block', 'brain_coral_block', 'bubble_coral_block', 'fire_coral_block', 'horn_coral_block', 'tube_coral', 'brain_coral', 'bubble_coral', 'fire_coral', 'horn_coral', 'dead_tube_coral_block', 'dead_brain_coral_block'), 'ramp'),
    'moss':       (B('moss_block', 'pale_moss_block', 'red_moss_block', 'mossy_cobblestone', 'mossy_stone_bricks', 'azalea_leaves', 'glow_lichen', 'vine_leaves', 'green_bitter_sprouts', 'cave_vines_plant'), 'ramp'),
    'vine':       (B('vine', 'weeping_vines', 'twisting_vines', 'cave_vines', 'hanging_roots', 'kelp', 'weeping_vines_plant', 'twisting_vines_plant', 'cave_vines_plant', 'cave_vines_lit', 'mangrove_roots_side', 'vine_hanging_stems_1', 'lilypad_roots'), 'ramp'),
    'spore':      (B('spore_blossom', 'crimson_roots', 'warped_roots', 'nether_sprouts', 'sculk', 'glow_lichen', 'purple_bitter_sprouts', 'red_bitter_sprouts', 'green_bitter_sprouts', 'open_eyeblossom', 'spore_blossom_base', 'nether_wart_roots'), 'ramp'),
    # the ground
    'rock':       (B('stone', 'andesite', 'diorite', 'granite', 'tuff', 'calcite', 'deepslate', 'basalt_side', 'blackstone', 'dripstone_block', 'cobblestone', 'smooth_basalt', 'mossy_cobblestone'), 'ramp'),
    'rock_dark':  (B('basalt_side', 'blackstone', 'deepslate', 'obsidian', 'smooth_basalt', 'tuff', 'polished_blackstone', 'crying_obsidian'), 'ramp'),
    'rock_light': (B('calcite', 'diorite', 'quartz_block_side', 'end_stone', 'smooth_stone', 'bone_block_side', 'white_terracotta', 'dripstone_block'), 'ramp'),
    'rock_warm':  (B('granite', 'terracotta', 'red_terracotta', 'orange_terracotta', 'brown_terracotta', 'yellow_terracotta', 'red_sandstone', 'netherrack', 'dripstone_block', 'magma'), 'ramp'),
    'rock_cold':  (B('prismarine', 'dark_prismarine', 'blue_terracotta', 'cyan_terracotta', 'light_blue_terracotta', 'packed_ice', 'warped_nylium_top', 'sculk'), 'ramp'),
    'rock_odd':   (B('end_stone', 'purpur_block', 'crimson_nylium_top', 'warped_nylium_top', 'soul_soil', 'netherrack', 'crying_obsidian', 'amethyst_block', 'magenta_terracotta', 'purple_terracotta', 'pink_terracotta', 'lime_terracotta'), 'ramp'),
    'sand':       (B('sand', 'red_sand', 'desert_sand', 'pink_sand', 'silver_sand', 'glimmersand', 'soul_sand', 'gravel', 'sandstone_top', 'red_sandstone_top'), 'ramp'),
    'dirt':       (B('dirt', 'coarse_dirt', 'podzol_top', 'rooted_dirt', 'mud', 'mycelium_top', 'soul_soil', 'clay', 'packed_mud', 'farmland'), 'ramp'),
    'snow':       (B('snow', 'powder_snow', 'snow_layer', 'grass_block_snow', 'mycelium_side_snow', 'podzol_side_snow', 'white_concrete_powder', 'light_blue_concrete_powder', 'pink_concrete_powder', 'light_gray_concrete_powder', 'calcite'), 'ramp'),
    'ice':        (B('ice', 'packed_ice', 'blue_ice', 'frosted_ice_0', 'frosted_ice_3', 'packed_ice_particle', 'blue_ice_particle', 'light_blue_stained_glass', 'cyan_stained_glass', 'white_stained_glass', 'prismarine', 'diamond_block'), 'ramp'),
    'crystal':    (B('amethyst_block', 'amethyst_cluster', 'prismarine', 'sea_lantern', 'quartz_block_side', 'diamond_block', 'emerald_block', 'lapis_block', 'redstone_block', 'budding_amethyst', 'blue_ice', 'glowstone'), 'ramp'),
    'ore':        (B('diamond_ore', 'emerald_ore', 'lapis_ore', 'redstone_ore', 'gold_ore', 'copper_ore', 'iron_ore', 'coal_ore', 'nether_quartz_ore', 'ruby_ore', 'sapphire_ore', 'amber_ore'), 'petal'),
    'metal':      (B('iron_block', 'gold_block', 'copper_block', 'exposed_copper', 'weathered_copper', 'oxidized_copper', 'netherite_block', 'raw_iron_block', 'raw_gold_block', 'raw_copper_block'), 'ramp'),
    'lava':       (B('lava_still', 'lava_flow', 'magma', 'magma_e', 'shroomlight', 'ochre_froglight_side', 'resin_block', 'honey_block_side', 'orange_concrete', 'red_concrete'), 'ramp'),
    'mud':        (B('mud', 'packed_mud', 'mud_bricks', 'muddy_mangrove_roots_top', 'clay', 'soul_soil', 'mangrove_roots_top', 'brown_concrete_powder', 'brown_terracotta', 'coarse_dirt'), 'ramp'),
    'bone':       (B('bone_block_side', 'bone_block_top', 'calcite', 'dripstone_block', 'be_dragon_bone_block_side', 'white_terracotta', 'diorite', 'quartz_block_side', 'birch_planks', 'end_stone'), 'ramp'),
    # creatures (their coats: each sheet's commonest hue)
    'fur':        (E('wolf', 'wolf_ashen', 'wolf_black', 'wolf_chestnut', 'wolf_rusty', 'wolf_snowy', 'wolf_spotted', 'wolf_striped', 'wolf_woods', 'fox', 'fox_snow', 'polarbear', 'panda_brown', 'goat', 'llama_brown', 'llama_creamy', 'llama_gray', 'llama_white', 'rabbit_brown', 'rabbit_black', 'rabbit_gold', 'rabbit_salt', 'camel', 'cat/black', 'cat/ocelot', 'cat/red', 'cow_temperate', 'cow_warm', 'cow_cold'), 'dom'),
    'hide':       (E('pig_temperate', 'pig_warm', 'pig_cold', 'hoglin', 'strider', 'strider_cold', 'sniffer', 'camel', 'dolphin', 'piglin', 'zombified_piglin', 'goat', 'armadillo'), 'dom'),
    'scale':      (E('turtle', 'axolotl_blue', 'axolotl_cyan', 'axolotl_gold', 'axolotl_lucy', 'axolotl_wild', 'frog_cold', 'frog_temperate', 'frog_warm', 'guardian', 'guardian_elder', 'cod', 'salmon', 'pufferfish', 'sniffer', 'armadillo'), 'dom'),
    'feather':    (E('chicken', 'chicken_cold', 'chicken_temperate', 'chicken_warm', 'parrot_blue', 'parrot_green', 'parrot_grey', 'parrot_red_blue', 'parrot_yellow_blue', 'bat', 'bee'), 'dom'),
    'shell':      ((['entity/shulker/shulker_' + c for c in COLOURS16 if c != 'light_gray'] + ['entity/shulker/shulker_light_gray', 'entity/turtle', 'entity/armadillo_scute']), 'dom'),
    'chitin':     (E('spider', 'cave_spider', 'silverfish', 'endermite', 'bee', 'magmacube', 'blaze') + B('honeycomb_block', 'resin_block', 'obsidian', 'purpur_block', 'dark_prismarine', 'brown_terracotta'), 'dom'),
    'slime':      (E('slime', 'magmacube', 'glow_squid', 'squid', 'allay', 'vex', 'breeze') + B('slime_block', 'honey_block_side', 'verdant_froglight_side', 'pearlescent_froglight_side', 'ochre_froglight_side'), 'dom'),
    'underbelly': (B('white_wool', 'light_gray_wool', 'birch_planks', 'bone_block_side', 'calcite', 'sandstone_top', 'white_terracotta', 'mushroom_stem', 'pink_wool', 'yellow_terracotta'), 'ramp'),
    'membrane':   (E('phantom', 'bat', 'glow_squid', 'squid', 'allay', 'vex', 'breeze', 'axolotl_lucy', 'axolotl_blue', 'frog_warm', 'frog_cold'), 'dom'),
    'eye':        (B('redstone_block', 'emerald_block', 'lapis_block', 'gold_block', 'glowstone', 'sea_lantern', 'amethyst_block', 'end_portal_frame_eye', 'diamond_block', 'ochre_froglight_side', 'verdant_froglight_side'), 'ramp'),
    # light and air
    'glow':       (B('glowstone', 'shroomlight', 'sea_lantern', 'glow_lichen', 'ochre_froglight_side', 'verdant_froglight_side', 'pearlescent_froglight_side', 'redstone_lamp_on', 'jack_o_lantern', 'end_rod', 'cave_vines_lit', 'magma', 'amethyst_cluster', 'crying_obsidian'), 'petal'),
    'water':      (B('prismarine', 'dark_prismarine', 'warped_wart_block', 'tube_coral_block', 'blue_ice', 'cyan_terracotta', 'cyan_concrete_powder', 'light_blue_concrete_powder', 'blue_concrete_powder', 'lime_concrete_powder', 'purple_concrete_powder', 'mud', 'green_concrete_powder', 'magenta_concrete_powder', 'brown_concrete_powder', 'orange_concrete_powder'), 'ramp'),
    'cloud':      (B('white_wool', 'light_gray_wool', 'gray_wool', 'snow', 'powder_snow', 'calcite', 'pink_wool', 'yellow_wool', 'light_blue_wool', 'cloud_leaves', 'pearlescent_froglight_side', 'ochre_froglight_side'), 'ramp'),
    'dust':       (B('sand', 'red_sand', 'soul_sand', 'gravel', 'pink_sand', 'silver_sand', 'yellow_concrete_powder', 'orange_concrete_powder', 'brown_concrete_powder', 'light_gray_concrete_powder', 'white_concrete_powder'), 'ramp'),
    # made things (structures, ships, gear)
    'paint':      (B(*[c + '_concrete' for c in COLOURS16]), 'ramp'),
    'cloth':      (B(*[c + '_wool' for c in COLOURS16]), 'ramp'),
    'clay':       (B(*[c + '_terracotta' for c in COLOURS16]) + B('terracotta'), 'ramp'),
    'powder':     (B(*[c + '_concrete_powder' for c in COLOURS16]), 'ramp'),
    'glaze':      (B(*[c + '_glazed_terracotta' for c in COLOURS16]), 'petal'),
    'brick':      (B('bricks', 'stone_bricks', 'nether_bricks', 'red_nether_bricks', 'end_stone_bricks', 'prismarine_bricks', 'deepslate_bricks', 'mud_bricks', 'polished_blackstone_bricks', 'cut_sandstone', 'cut_red_sandstone', 'quartz_bricks', 'tuff_bricks', 'obsidian_bricks'), 'ramp'),
    'glass':      (B(*[c + '_stained_glass' for c in COLOURS16]), 'ramp'),
    'candle':     (B(*[c + '_candle' for c in COLOURS16]), 'petal'),
}


def swatches_for(kind, sources, how):
    out = []
    if isinstance(sources, str) and sources.startswith('colormap:'):
        for c, t, h in colormap_samples(sources.split(':')[1], how):
            r = [tuple(v * k for v in c) for k in (0.55, 0.78, 1.0, 1.12)]   # (the game's own shading of a tinted face, roughly)
            out.append({'name': 'map_%d_%d' % (t, h), 'ramp': [hexc(x) for x in r], 'tags': [family(c)], 'climate': [t, h]})
        return out
    for rel in sources:
        im = load(rel)
        if im is None:
            print('  (%s: no %s in the pack)' % (kind, rel))
            continue
        name = rel.split('/')[-1]
        if isinstance(how, tuple) and how[0] == 'tint':
            grey = pixels(im)
            maps = colormap_samples(how[1], 16)
            step = max(1, len(maps) // how[2])
            for c, t, h in maps[::step][:how[2]]:
                r = ramp_of(tint(grey, c))
                if r: out.append({'name': '%s_%d_%d' % (name, t, h), 'ramp': [hexc(x) for x in r], 'tags': [family(r[2])], 'climate': [t, h]})
            continue
        mask = {'petal': sat_mask(0.3), 'green': green_mask}.get(how)
        clear = kind in ('glass', 'ice', 'water')   # (see-through pictures: their faint pixels count)
        if how == 'green' and greyish(im):
            # a grey plant (the pack's tinted ones: fern, bush, vine): as the game draws it, by two foliage colours
            maps = colormap_samples('foliage', 16)
            for c, t, h in (maps[5], maps[11]):
                r = ramp_of(tint(pixels(im), c))
                if r: out.append({'name': '%s_%d_%d' % (name, t, h), 'ramp': [hexc(x) for x in r], 'tags': [family(r[2])], 'climate': [t, h]})
            continue
        px = pixels(im, mask, 8 if clear else 128)
        if how == 'petal' and len(px) < 6:
            px = pixels(im, sat_mask(0.15))
        if how == 'dom':
            px = dominant(pixels(im))
        r = ramp_of(px)
        if not r:
            print('  (%s: %s has too few pixels for a ramp)' % (kind, rel)) if how != 'green' else None
            continue
        out.append({'name': name, 'ramp': [hexc(x) for x in r], 'tags': [family(r[2])]})
    # (two sources giving one ramp: one swatch)
    seen, uniq = set(), []
    for s in out:
        k = tuple(s['ramp'])
        if k not in seen:
            seen.add(k); uniq.append(s)
    return uniq


# what each kind of colour looks like at home (the rest of its families are "alien" there)
HOME_FAMILIES = {
    'grass': {'green', 'yellow', 'brown', 'teal'}, 'foliage': {'green', 'yellow', 'brown', 'teal'}, 'leaf': {'green', 'yellow', 'teal', 'brown'},
    'plant': {'green', 'yellow', 'teal', 'brown'}, 'moss': {'green', 'yellow', 'teal'},
    'bark': {'brown', 'grey', 'white', 'black', 'orange'}, 'wood': {'brown', 'orange', 'yellow', 'grey', 'white'},
    'rock': {'grey', 'white', 'brown', 'black'}, 'sand': {'yellow', 'orange', 'brown', 'white', 'grey'},
    'dirt': {'brown', 'grey', 'black', 'orange'}, 'water': {'teal', 'blue', 'green'},
}


def main(d):
    global TEX
    TEX = d / 'resourcepacks' / 'DokuQuest Base' / 'assets' / 'minecraft' / 'textures'
    kinds = {}
    for kind, (sources, how) in KINDS.items():
        sw = swatches_for(kind, sources, how)
        home = HOME_FAMILIES.get(kind)
        if home:
            for s in sw:
                if s['tags'][0] not in home: s['tags'].append('alien')
        kinds[kind] = {'swatches': sw}
        print('%-12s %2d swatches' % (kind, len(sw)))
    out = {
        '_doc': ("The worlds' palettes (tools/port/procgen_palettes.py; gen/planet_record.h): each kind a list of swatches, every "
                 "colour from the DokuQuest Base pack's own pictures. A swatch: name (its picture), ramp (four colours dark to light), "
                 "tags (its hue family: red orange yellow green teal blue purple pink brown grey white black; alien: a family that kind "
                 "doesn't have at home), climate (grass, foliage, leaf: the colour maps' temperature and humidity bytes that give it, so "
                 "the ground's tint is the pick). A planet picks one swatch of each kind, within what its kind of world allows "
                 "(data/space/planet_kinds.json palettes)."),
        'kinds': kinds,
    }
    p = d / 'space' / 'palettes.json'
    p.write_text(json.dumps(out, indent=1, ensure_ascii=False) + '\n')
    print('%d kinds, %d swatches -> %s' % (len(kinds), sum(len(k['swatches']) for k in kinds.values()), p))


if __name__ == '__main__':
    main(pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else 'data'))
