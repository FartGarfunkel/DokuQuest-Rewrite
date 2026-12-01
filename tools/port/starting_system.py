#!/usr/bin/env python3
"""tools/port/starting_system.py — the starting solar system (the first milestone, section 4;
docs/superpowers/specs/2026-12-01-first-milestone-design.md): the Sun, Home and its Moon, Rust, and the ringed giant
Thane with Brimstone its moon. The sky-only planets go (every body the sky draws is a place the ship goes); Thane becomes
a world of its own (floating skyrock islands over a stormy cloud deck, gen/planet_gen.cpp); each world gets its own
resources, plants and creatures by the references' model, and the ship's repairs follow the path.

The resource model (studied from the references' own tables; our names):
  - every rocky world has iron, the build metal; caves have their own crystal;
  - the world's kind picks a short list (two groups of materials per kind of world, the rarer ones deeper);
  - the star's colour picks the star metal: our amber star's is heliotite, on the worlds it bakes (Rust);
  - fuel lies deep inside every world, in its own form (home: crude shale; the Moon: frost fuel; Rust: crude shale and
    the polar caps' frozen crude; Thane: storm gas from its vents and its drifting bladders; Brimstone: gas pockets and
    ember oil), and moons are fuel worlds first;
  - the harsher the world, the rarer what it holds (Brimstone's ignium, radioactive, the deepest);
  - each world's plants and creatures give materials of their own (a crop or a fibre, a shell, a hide, a gland).

  Home       the game's own (copper, tin, iron, gold, coal, redstone, diamonds; crude shale deep)
  The Moon   iron, moonsilver (light metal), mithril (deep, rare), frost fuel (deep and in the crater floors' ice),
             moon garnet (crater walls); frost blooms on the shadowed ice (rime shards); regolith hoppers (shell
             plates, meat), regolith mites, crystal wisps
  Rust       iron, copper, heliotite (the star metal), gold (deep), ferrospar (deep: hull-grade metal), crude shale
             and frozen crude; rust reeds in the canyons (fibre), dust bulbs (food); rust beetles (oxide, iron),
             dune skimmers (membrane), salt hoppers, rust crawlers, dust devils
  Thane      skyrock islands with iron and cloudgold, storm vents (storm gas), storm glass growing on the rock (the
             giant's crystallised gas); cloud grass (down), drift bladders hanging under the islands (gas sacs);
             storm rays (hide), gasbag drifters (gas), spark wisps
  Brimstone  cinderite, fire opal, gas pockets, basalt coal, sulphur; ignium (deep, radioactive: the jump coil's
             heart); ember caps beside the lava (spores), char roots in the ash (food); sulphur crabs (sulphur,
             shell plates), magma slugs (ember oil), magma and sulphur slimes, cinder wisps, ember fuselings, the
             cinder golem

Refining: raw ores smelt to ingots; the refinery turns every world's fuel into fuel cells (crude 1, frost 2, gas 3,
storm gas 3, ember oil 2, a bladder sac 1) and raw ignium into ignium cells; frost and rime make coolant cells;
heliotite and moon garnet a star lens; heliotite, copper and gold sunbrass.

The repairs: home (power, focus, hull, cargo: the ship cruises to the Moon and the waystation on its reserve) -> the
Moon (the drive: Rust) -> Rust (the tank and the navigation core: Thane and Brimstone) -> Thane and Brimstone (the jump
coil: the stars). The suits come along the same path (voidwalker from moonsilver, pathfinder from Rust's sunbrass,
deepfarer from Brimstone's fire opal).

Pictures are the game's own art (the DokuQuest Base pack's pictures, each new thing's from its pack neighbour of the
same kind, recoloured: see pictures()); items get the space kit's low-poly shapes (assets/item_lowpoly_space.cpp
"spaceModel" with "spaceCol"); plants their own round shapes (render/mesh_organic.cpp "organicShape"); creatures their
own rig models (data/models.json), shaped low-poly by the creature kit (assets/creature_lowpoly_*.cpp).

Idempotent: run it alone on data/ (then ninja copies data/ to build/).

  python3 tools/port/starting_system.py [data]"""
import copy, json, pathlib, sys
from PIL import Image

S = 32


# ------------------------------------------------------------------ the system's bodies (home_system.json, sky_kit.json)
def system(d):
    # (both files are laid out by hand: edited as text, line by line, so they keep their look)
    p = d / 'space' / 'home_system.json'
    lines = p.read_text().split('\n')
    out = []
    for ln in lines:
        if '"key": "vesper"' in ln or '"key": "umber"' in ln: continue
        if '"key": "rust"' in ln and '"slot"' not in ln: ln = ln.replace('{"key": "rust",', '{"key": "rust", "slot": 1,')
        if '"key": "thane"' in ln and '"slot"' not in ln: ln = ln.replace('{"key": "thane",', '{"key": "thane", "slot": 2,')
        out.append(ln)
    txt = '\n'.join(out)
    # the planets' list ends with Thane now (no comma after it)
    txt = txt.replace('"pole": {"tilt": 25, "lon": 40}},\n  ]', '"pole": {"tilt": 25, "lon": 40}}\n  ]')
    if 'slot: where' not in txt:
        txt = txt.replace('The sibling planets go round the sun', 'The sibling planets (Rust and the ringed giant Thane; slot: where each started in the sky, kept as it was) go round the sun')
    p.write_text(txt)

    p = d / 'space' / 'sky_kit.json'
    txt = p.read_text()
    lines = [ln for ln in txt.split('\n') if not ln.strip().startswith('"cloud_world":') and not ln.strip().startswith('"ice_giant":')]
    txt = '\n'.join(lines)
    if '"thane": {"thick"' not in txt:
        thane = ('    "thane": {"thick": 0.42,\n'
                 '      "day":   {"upper": "#8a6a3a", "sky": "#d8b070", "solar": "#fff0c0", "horizon": "#f2dcb0", "sun": "#fff4d8", "fog": "#b89868", "light": "#ffeed0"},\n'
                 '      "dusk":  {"upper": "#3a2a4a", "sky": "#8a5a4a", "solar": "#ffb070", "horizon": "#e8904a", "sun": "#ffc080", "fog": "#6a4a40", "light": "#f0a878"},\n'
                 '      "night": {"upper": "#1a1428", "sky": "#0e0a14", "solar": "#0e0a14", "horizon": "#2a1c20", "sun": "#000000", "fog": "#1a1218", "light": "#5a4a7a"}},\n')
        txt = txt.replace('    "garden": {"thick"', thane + '    "garden": {"thick"', 1)
    txt = txt.replace('"airByBody": {"rust": "rust"}', '"airByBody": {"rust": "rust", "thane": "thane"}')
    p.write_text(txt)


# ------------------------------------------------------------------ pictures
# Every picture is the game's own art (the DokuQuest Base pack's) taken and turned to the new thing's colours, so it
# reads as painted by the same hand: the same outlines, shading ramps, texel density and wear. An ore keeps the pack's
# stone and only its cluster is turned (render/ore_overlay moves the cluster onto whatever rock holds it); a block, a
# plant or an item is its pack neighbour recoloured along a ramp (its darks stay dark, its lights stay light); a
# creature's skin is a piece of a pack creature's skin of the same kind (a shell from a shell, fur from fur, a membrane
# from a membrane) at the pack's own texel size, recoloured, with eyes painted the way the pack paints them.
def clamp(v): return max(0, min(255, int(round(v))))
def mix(a, b, k): return tuple(a[i] + (b[i] - a[i]) * k for i in range(3))
def lum(c): return 0.3 * c[0] + 0.59 * c[1] + 0.11 * c[2]

def ramp(target, soft=False):
    t = tuple(float(v) for v in target)
    k = 0.58 if soft else 0.3   # (a creature's hide: a gentler ramp, as the pack's skins are next to its ores)
    dark = (t[0] * k, t[1] * (k - 0.02), t[2] * (k + 0.06))   # (its shadows a touch cooler, as the pack's are)
    light = mix(t, (255, 250, 238), 0.25 if soft else 0.5)
    return dark, t, light

def at_ramp(r, k):
    dark, mid, light = r
    return mix(dark, mid, k * 2) if k < 0.5 else mix(mid, light, (k - 0.5) * 2)

def recolour(im, target, mask=None, outline=34, soft=False):
    """the masked pixels (all, if none) turned to target's ramp by how light each is among them; outlines (near black) kept"""
    im = im.convert('RGBA').copy(); px = im.load(); W, H = im.size
    sel = [(x, y) for y in range(H) for x in range(W) if px[x, y][3] > 0 and (mask is None or mask(x, y, px[x, y]))]
    if not sel: return im
    ls = sorted(lum(px[x, y]) for x, y in sel)
    lo, hi = ls[int(len(ls) * 0.04)], ls[min(len(ls) - 1, int(len(ls) * 0.97))]
    r = ramp(target, soft)
    for x, y in sel:
        c = px[x, y]; l = lum(c)
        k = max(0.0, min(1.0, (l - lo) / max(1.0, hi - lo)))
        if soft: k = 0.18 + 0.64 * k
        if l < outline: out = mix(c, r[0], 0.85 if soft else 0.6)   # (an outline stays an outline)
        else: out = at_ramp(r, k)
        px[x, y] = (clamp(out[0]), clamp(out[1]), clamp(out[2]), c[3])
    return im

def recolour_by(im, rules, soft=False):
    """each pixel by the first rule its colour passes: [(test(rgb), target)]"""
    out = im.convert('RGBA')
    for test, target in rules:
        out = recolour(out, target, (lambda x, y, c, t=test: t(c)), soft=soft)
    return out

def greenish(c): return c[1] > c[0] + 6 and c[1] >= c[2]

class Pack:
    def __init__(self, d):
        self.root = d / 'resourcepacks' / 'DokuQuest Base' / 'assets' / 'minecraft' / 'textures'
    def pic(self, rel, frame0=True):
        im = Image.open(self.root / (rel + '.png')).convert('RGBA')
        if frame0 and im.size[1] > im.size[0]: im = im.crop((0, 0, im.size[0], im.size[0]))   # (an animated strip: its first frame)
        return im.resize((S, S), Image.NEAREST) if im.size != (S, S) and im.size[0] == im.size[1] and rel.split('/')[0] != 'entity' else im

def ore(P, src, target):
    """the pack's ore picture: its stone kept, its cluster turned to target"""
    stone, im = P.pic('block/stone'), P.pic(src)
    sp = stone.load()
    def cluster(x, y, c): s = sp[x, y]; return abs(c[0] - s[0]) + abs(c[1] - s[1]) + abs(c[2] - s[2]) > 36
    return recolour(im, target, cluster)

def patch(P, sheet, region):
    """the richest wholly painted piece of a pack creature's skin inside region (x0, y0, x1, y1) that is all hide (no eye,
    mouth or outline in it), at its own texel size: 32 x 32 where there's one that big, else the biggest of 16 or 8,
    mirrored across the tile till it's filled"""
    im = P.pic('entity/' + sheet, frame0=False); px = im.load()
    x0, y0, x1, y1 = region
    for n in (S, S // 2, S // 4):
        best, at = -1.0, None
        for y in range(y0, max(y0, y1 - n) + 1):
            for x in range(x0, max(x0, x1 - n) + 1):
                if x + n > im.size[0] or y + n > im.size[1]: continue
                vals = [px[x + i, y + j] for j in range(n) for i in range(n)]
                if any(v[3] < 250 for v in vals): continue
                ls = [lum(v) for v in vals]; m = sum(ls) / len(ls); med = sorted(ls)[len(ls) // 2]
                odd = sum(1 for l in ls if abs(l - med) > 55) / len(ls)   # (an eye, a mouth, an outline: not the hide itself)
                score = sum((l - m) ** 2 for l in ls) / len(ls) - 20000 * max(0.0, odd - 0.02)
                if score > best: best, at = score, (x, y)
        if at:
            piece = im.crop((at[0], at[1], at[0] + n, at[1] + n))
            out = Image.new('RGBA', (S, S))
            for j in range(S // n):
                for i in range(S // n):
                    q = piece
                    if i % 2: q = q.transpose(Image.FLIP_LEFT_RIGHT)
                    if j % 2: q = q.transpose(Image.FLIP_TOP_BOTTOM)
                    out.paste(q, (i * n, j * n))
            return out
    raise SystemExit('starting_system.py: no whole piece of %s in %s' % (sheet, region))

def eyes(im, spots, iris, r=2):
    """the pack's way with an eye: a dark socket, a coloured iris, a bright glint in its upper corner"""
    im = im.copy(); px = im.load()
    for (x, y) in spots:
        for j in range(-r, r + 1):
            for i in range(-r, r + 1):
                if abs(i) + abs(j) <= r + 1: px[x + i, y + j] = (24, 18, 20, 255)
        for j in range(-r + 1, r):
            for i in range(-r + 1, r):
                px[x + i, y + j] = tuple(clamp(v) for v in iris) + (255,)
        px[x - r + 1, y - r + 1] = (255, 255, 246, 255)
    return im

def mouth(im, x0, x1, y):
    im = im.copy(); px = im.load()
    for x in range(x0, x1 + 1): px[x, y] = (30, 20, 22, 255)
    px[x0, y - 1] = px[x1, y - 1] = (30, 20, 22, 255)
    return im

def pictures(d):
    P = Pack(d)
    out = {}
    # ---- ores: the pack's ores, their clusters turned
    out['block/ferrospar_ore'] = ore(P, 'block/copper_ore', (128, 52, 44))
    out['block/moon_garnet_ore'] = ore(P, 'block/diamond_ore', (196, 34, 72))
    out['block/cloudgold_ore'] = ore(P, 'block/gold_ore', (252, 230, 146))
    out['block/ignium_ore'] = ore(P, 'block/emerald_ore', (124, 232, 70))
    # ---- Thane: skyrock (the pack's tuff, lilac and pale), its turf (moss over it), the cloud deck (powder snow, warm),
    # a storm vent (the pack's magma, its glow turned violet)
    out['block/skyrock'] = recolour(P.pic('block/tuff'), (178, 166, 194))
    out['block/cloud_turf_top'] = recolour(P.pic('block/moss_block'), (216, 196, 148), soft=True)   # (soft: a wide stretch of it reads as a turf, not as gravel)
    out['block/cloud_turf_side'] = recolour_by(P.pic('block/grass_block_side'), [(greenish, (216, 196, 148)), (lambda c: True, (178, 166, 194))], soft=True)
    out['block/cloud_deck'] = recolour(P.pic('block/powder_snow'), (238, 222, 190), soft=True)
    out['block/storm_vent_top'] = recolour(P.pic('block/magma'), (150, 110, 250))
    # ---- plants: the pack's plants of the same build, recoloured (the meshes shape them: render/mesh_organic.cpp)
    out['block/frost_bloom'] = recolour(P.pic('block/amethyst_cluster'), (176, 232, 252))
    out['block/storm_glass_cluster'] = recolour(P.pic('block/amethyst_cluster'), (132, 118, 255))
    out['block/rust_reed'] = recolour(P.pic('block/sugar_cane'), (182, 100, 58))
    out['block/dust_bulb_plant'] = recolour_by(P.pic('block/beetroots_stage3'), [(greenish, (128, 118, 86)), (lambda c: True, (214, 162, 88))])
    out['block/cloud_grass'] = recolour(P.pic('block/short_grass'), (230, 216, 182))
    out['block/drift_bladder'] = recolour_by(P.pic('block/spore_blossom'), [(greenish, (150, 84, 150)), (lambda c: True, (232, 146, 206))])
    out['block/ember_cap'] = recolour(P.pic('block/red_mushroom'), (232, 92, 18))
    out['block/char_root_plant'] = recolour_by(P.pic('block/crimson_roots'), [(lambda c: lum(c) > 120, (255, 112, 40)), (lambda c: True, (74, 48, 42))])
    # ---- items: each from the pack item of its kind
    I = lambda k, t: recolour(P.pic('item/' + k), t)
    out['item/raw_ferrospar'] = I('raw_iron', (150, 64, 46))
    out['item/ferrospar_ingot'] = I('iron_ingot', (172, 98, 82))
    out['item/moon_garnet'] = I('diamond', (200, 40, 72))
    out['item/raw_cloudgold'] = I('raw_gold', (240, 222, 160))
    out['item/cloudgold_ingot'] = I('gold_ingot', (250, 236, 178))
    out['item/raw_ignium'] = I('raw_copper', (124, 222, 80))
    out['item/ignium_cell'] = I('experience_bottle', (150, 250, 100))
    out['item/storm_glass'] = I('amethyst_shard', (150, 132, 255))
    out['item/storm_gas'] = I('dragon_breath', (176, 150, 246))
    out['item/coolant_cell'] = I('potion', (168, 226, 252))
    out['item/star_lens'] = I('ender_eye', (242, 190, 92))
    out['item/rime_shard'] = I('prismarine_shard', (214, 246, 255))
    out['item/reed_fibre'] = I('wheat', (196, 126, 76))
    out['item/dust_bulb'] = I('potato', (222, 170, 96))
    out['item/cloud_down'] = I('feather', (246, 238, 220))
    out['item/bladder_sac'] = I('slime_ball', (232, 150, 208))
    out['item/ember_spores'] = I('glowstone_dust', (255, 142, 52))
    out['item/char_root'] = I('beetroot', (92, 58, 48))
    out['item/alien_meat'] = I('mutton', (204, 112, 152))
    out['item/cooked_alien_meat'] = I('cooked_mutton', (166, 98, 92))
    out['item/shell_plate'] = I('armadillo_scute', (180, 172, 160))
    out['item/oxide_dust'] = I('redstone', (192, 82, 52))
    out['item/skimmer_membrane'] = I('phantom_membrane', (222, 182, 122))
    out['item/ray_hide'] = I('rabbit_hide', (92, 112, 172))
    out['item/ember_oil'] = I('honey_bottle', (255, 140, 52))
    # ---- creatures: pieces of the pack's creature skins, recoloured (data/models.json's pictures for each part)
    grey = patch(P, 'silverfish', (0, 10, 80, 70))                     # (mottled grey hide)
    shell = patch(P, 'turtle', (10, 70, 120, 128))                     # (scutes, outlined)
    hide = patch(P, 'frog_temperate', (0, 0, 96, 96))                  # (a smooth hide)
    wing = patch(P, 'phantom', (40, 36, 110, 70))
    sq = patch(P, 'squid/squid', (68, 22, 100, 64))                    # (wet, speckled skin)
    lava = patch(P, 'magmacube', (60, 100, 130, 150))
    out['entity/hopper_shell'] = recolour(grey, (150, 146, 140), soft=True)   # (regolith-grey hide: the scutes read as a pattern from afar)
    out['entity/hopper_skin'] = recolour(grey, (188, 182, 172), soft=True)
    out['entity/hopper_face'] = mouth(eyes(recolour(grey, (170, 164, 154), soft=True), [(16, 11)], (120, 206, 255)), 11, 20, 21)   # (eyeless: one pale sensor)
    out['entity/beetle_shell'] = recolour(shell, (156, 70, 44), soft=True)
    out['entity/beetle_leg'] = recolour(grey, (90, 50, 38), soft=True)
    out['entity/beetle_face'] = mouth(eyes(recolour(shell, (120, 54, 36), soft=True), [(10, 13), (21, 13)], (255, 200, 90)), 12, 19, 21)
    out['entity/beetle_horn'] = recolour(grey, (214, 176, 124), soft=True)
    out['entity/skimmer_skin'] = recolour(hide, (198, 142, 82), soft=True)
    out['entity/skimmer_face'] = mouth(eyes(recolour(hide, (186, 132, 76), soft=True), [(10, 13), (21, 13)], (90, 222, 200)), 13, 18, 21)
    out['entity/skimmer_wing'] = recolour(wing, (228, 188, 128), soft=True)
    out['entity/ray_skin'] = recolour(sq, (70, 88, 146), soft=True)
    out['entity/ray_belly'] = recolour(grey, (212, 216, 236), soft=True)
    out['entity/ray_face'] = mouth(eyes(recolour(sq, (64, 80, 136), soft=True), [(10, 14), (21, 14)], (170, 240, 255)), 10, 21, 22)
    out['entity/ray_fin'] = recolour(wing, (86, 106, 166), soft=True)
    out['entity/gasbag_skin'] = recolour(sq, (226, 156, 212), soft=True)
    out['entity/gasbag_face'] = eyes(recolour(sq, (214, 146, 202), soft=True), [(10, 18), (21, 18)], (255, 248, 196))
    out['entity/crab_shell'] = recolour(shell, (210, 188, 72), soft=True)
    out['entity/crab_face'] = mouth(eyes(recolour(shell, (176, 156, 58), soft=True), [(10, 10), (21, 10)], (255, 92, 40)), 12, 19, 19)
    out['entity/crab_crystal'] = recolour(P.pic('block/amethyst_block'), (252, 236, 110), soft=True)
    out['entity/slug_skin'] = lava.copy()
    out['entity/slug_face'] = mouth(eyes(lava, [(10, 14), (21, 14)], (255, 214, 84)), 11, 20, 22)
    for k, im in out.items():
        p = d / 'textures' / (k + '.png'); p.parent.mkdir(parents=True, exist_ok=True)
        im.save(p)
    return out


# ------------------------------------------------------------------ blocks, items, recipes
BLOCKS = [
    # key, copied from, changes
    ('ferrospar_ore', 'iron_ore', {'name': 'Ferrospar Ore', 'tex': 'ferrospar_ore', 'drop': 'raw_ferrospar', 'tier': 2, 'hardness': 3.5, 'xp': 3}),
    ('moon_garnet_ore', 'diamond_ore', {'name': 'Moon Garnet Ore', 'tex': 'moon_garnet_ore', 'drop': 'moon_garnet', 'tier': 2, 'xp': 4}),
    ('cloudgold_ore', 'gold_ore', {'name': 'Cloudgold Ore', 'tex': 'cloudgold_ore', 'drop': 'raw_cloudgold', 'tier': 3, 'xp': 5}),
    ('ignium_ore', 'diamond_ore', {'name': 'Ignium Ore', 'tex': 'ignium_ore', 'drop': 'raw_ignium', 'tier': 3, 'light': 7, 'xp': 7}),
    ('skyrock', 'tuff', {'name': 'Skyrock', 'tex': 'skyrock', 'drop': 'skyrock', 'hardness': 1.0}),
    ('cloud_turf', 'tuff', {'name': 'Cloud Turf', 'tex': {'top': 'cloud_turf_top', 'bottom': 'skyrock', 'side': 'cloud_turf_side'}, 'drop': 'skyrock', 'hardness': 0.8, 'sound': 'grass', 'tool': 'shovel'}),
    ('cloud_deck', 'snow_block', {'name': 'Cloud Deck', 'tex': 'cloud_deck', 'drop': None, 'hardness': 0.4, 'sound': 'wool'}),
    ('storm_vent', 'gas_pocket', {'name': 'Storm Vent', 'tex': {'top': 'storm_vent_top', 'bottom': 'skyrock', 'side': 'skyrock'}, 'drop': 'storm_gas', 'dropCount': [1, 2], 'light': 5, 'gasPocket': None}),
    # plants: their pictures cross-wise, drawn as round shapes of their own (render/mesh_organic.cpp "organicShape")
    ('frost_bloom', 'amethyst_cluster', {'name': 'Frost Bloom', 'tex': 'frost_bloom', 'drop': 'rime_shard', 'dropCount': [1, 2], 'light': 6, 'hardness': 0.3, 'tool': None, 'organic': True, 'organicShape': 'crystal'}),
    ('storm_glass_cluster', 'amethyst_cluster', {'name': 'Storm Glass', 'tex': 'storm_glass_cluster', 'drop': 'storm_glass', 'dropCount': [1, 3], 'light': 8, 'organic': True, 'organicShape': 'crystal'}),
    ('rust_reed', 'crimson_roots', {'name': 'Rust Reed', 'tex': 'rust_reed', 'drop': 'reed_fibre', 'dropCount': [1, 2], 'replaceable': False, 'organic': True, 'organicShape': 'reeds'}),
    ('dust_bulb_plant', 'crimson_roots', {'name': 'Dust Bulb', 'tex': 'dust_bulb_plant', 'drop': 'dust_bulb', 'replaceable': False, 'organic': True, 'organicShape': 'bulb'}),
    ('cloud_grass', 'nether_sprouts', {'name': 'Cloud Grass', 'tex': 'cloud_grass', 'drop': 'cloud_down', 'dropChance': 0.6, 'organic': True, 'organicShape': 'tuft'}),
    ('drift_bladder', 'crimson_roots', {'name': 'Drift Bladder', 'tex': 'drift_bladder', 'drop': 'bladder_sac', 'replaceable': False, 'hangs': True, 'light': 4, 'organic': True, 'organicShape': 'bladder'}),
    ('ember_cap', 'brown_mushroom', {'name': 'Ember Cap', 'tex': 'ember_cap', 'drop': 'ember_spores', 'light': 9, 'randomTick': None, 'organic': True, 'organicShape': 'cap'}),
    ('char_root_plant', 'crimson_roots', {'name': 'Char Root', 'tex': 'char_root_plant', 'drop': 'char_root', 'replaceable': False, 'light': 3, 'organic': True, 'organicShape': 'root'}),
]
PLANTS = [k for k, b, u in BLOCKS if u.get('organic')]

# key, name, words, low-poly shape (assets/item_lowpoly_space.cpp), its colours (main, dark, accent), more
ITEMS = [
    ('raw_ferrospar', 'Raw Ferrospar', "Rust's deep ore, rust-red and heavy. Smelt it into a ferrospar ingot.", 'lump', [[150, 64, 44], [100, 44, 30], [190, 186, 180]], {}),
    ('ferrospar_ingot', 'Ferrospar Ingot', 'Hull-grade metal from deep under Rust: the ship\'s fuel tank is walled with it.', 'ingot', [[160, 86, 72], [110, 56, 46], [200, 140, 120]], {}),
    ('moon_garnet', 'Moon Garnet', 'A dark red stone from the walls of the Moon\'s craters. Ground true, it focuses starlight (the star lens).', 'gem', [[200, 40, 70], [120, 20, 44], [255, 140, 170]], {'rarity': 'rare'}),
    ('raw_cloudgold', 'Raw Cloudgold', "Pale gold from the cores of Thane's floating islands. Smelt it into an ingot.", 'lump', [[240, 222, 160], [200, 170, 90], [255, 252, 230]], {}),
    ('cloudgold_ingot', 'Cloudgold Ingot', 'A light, bright gold that carries power without heat: the jump coil is wound with it.', 'ingot', [[250, 236, 170], [210, 180, 100], [255, 255, 236]], {'rarity': 'rare'}),
    ('raw_ignium', 'Raw Ignium', "A green-glowing ore from deep in Brimstone. It is warm in the hand and the suit ticks near it. Refine it into an ignium cell.", 'lump', [[120, 220, 80], [60, 140, 40], [210, 255, 150]], {'rarity': 'rare', 'light': 5}),
    ('ignium_cell', 'Ignium Cell', "Refined ignium sealed in a cell: the jump coil's heart.", 'flask', [[150, 255, 100], [70, 80, 84], [220, 255, 190]], {'rarity': 'epic', 'light': 7}),
    ('storm_glass', 'Storm Glass', "Thane's gas, crystallised by its lightning on the skyrock. It hums.", 'shard', [[170, 140, 255], [100, 80, 210], [230, 220, 255]], {'rarity': 'rare', 'light': 5}),
    ('storm_gas', 'Storm Gas', "Gas from a storm vent on Thane's islands, in a flask. Refined, it makes three fuel cells.", 'flask', [[176, 150, 240], [120, 124, 140], [230, 220, 255]], {'maxStack': 16}),
    ('coolant_cell', 'Coolant Cell', "Frost fuel and rime, sealed cold: the drive coils run on it without melting.", 'flask', [[170, 230, 255], [90, 100, 110], [235, 250, 255]], {}),
    ('star_lens', 'Star Lens', "Heliotite ground round a moon garnet: the navigation core reads the stars through it.", 'orb', [[240, 190, 90], [170, 110, 40], [255, 170, 190]], {'rarity': 'rare'}),
    ('rime_shard', 'Rime Shard', "A shard of a frost bloom from the Moon's shadowed ice. It never melts.", 'shard', [[220, 250, 255], [150, 210, 240], [255, 255, 255]], {'light': 4}),
    ('reed_fibre', 'Reed Fibre', "Tough dry fibre from Rust's canyon reeds: lagging for a tank, or twisted into string.", 'bundle', [[196, 126, 76], [150, 90, 52], [230, 190, 140]], {}),
    ('dust_bulb', 'Dust Bulb', "A starchy bulb that grows in Rust's red dust. It keeps forever.", 'bulb', [[224, 172, 96], [170, 120, 64], [130, 120, 90]], {'food': {'heal': 3}}),
    ('cloud_down', 'Cloud Down', "The soft heads of Thane's cloud grass. Four make a block of wool.", 'puff', [[248, 244, 232], [214, 204, 184], [255, 255, 255]], {}),
    ('bladder_sac', 'Bladder Sac', "A drift bladder's gas sac, still full. Refined, it makes a fuel cell.", 'bulb', [[230, 150, 206], [170, 90, 150], [255, 210, 240]], {}),
    ('ember_spores', 'Ember Spores', "Glowing spores from an ember cap on Brimstone. Two make cinder powder.", 'puff', [[255, 140, 50], [200, 70, 30], [255, 220, 120]], {'light': 4}),
    ('char_root', 'Char Root', "A root that grows in Brimstone's warm ash. Bitter, but filling.", 'root', [[80, 56, 46], [50, 36, 30], [255, 120, 50]], {'food': {'heal': 4}}),
    ('alien_meat', 'Alien Meat', "Meat from another world's creature. Better cooked.", 'meat', [[200, 110, 140], [150, 70, 100], [240, 200, 210]], {'food': {'heal': 2}}),
    ('cooked_alien_meat', 'Cooked Alien Meat', "Cooked, it's very nearly like home.", 'meat', [[170, 100, 70], [120, 66, 44], [210, 150, 110]], {'food': {'heal': 6}}),
    ('shell_plate', 'Shell Plate', "A plate of another world's creature's shell: light and hard. Padding for a suit's boots.", 'plate', [[176, 170, 160], [120, 116, 108], [210, 206, 198]], {}),
    ('oxide_dust', 'Oxide Dust', "The red dust a rust beetle sheds. A good red pigment.", 'dust', [[190, 80, 50], [140, 54, 34], [230, 140, 100]], {}),
    ('skimmer_membrane', 'Skimmer Membrane', "A dune skimmer's wing membrane, thin and tough as leather.", 'membrane', [[226, 186, 126], [170, 120, 70], [100, 210, 200]], {}),
    ('ray_hide', 'Ray Hide', "The hide of a storm ray from Thane's clouds. It tans into good leather.", 'membrane', [[80, 100, 160], [50, 66, 120], [160, 210, 255]], {}),
    ('ember_oil', 'Ember Oil', "Oil from a magma slug, in a flask. Refined, it makes two fuel cells.", 'flask', [[255, 140, 50], [110, 90, 80], [255, 220, 140]], {'fuel': 6}),
]
# the planet materials there already (tools/port/space_planets.py): their low-poly shapes too
MODELS_FOR = {
    'raw_moonsilver': ('lump', [[214, 226, 240], [150, 168, 196], [255, 255, 255]]),
    'moonsilver_ingot': ('ingot', [[226, 236, 250], [160, 176, 204], [255, 255, 255]]),
    'heliotite_shard': ('shard', [[255, 200, 100], [220, 130, 40], [255, 240, 200]]),
    'sunbrass_ingot': ('ingot', [[240, 180, 80], [190, 120, 40], [255, 230, 160]]),
    'fire_opal': ('gem', [[255, 110, 60], [190, 40, 36], [110, 255, 220]]),
    'frost_chunk': ('shard', [[170, 240, 255], [90, 200, 236], [240, 255, 255]]),
    'crude_lump': ('lump', [[46, 42, 40], [24, 22, 20], [90, 86, 80]]),
    'gas_cell': ('cell', [[214, 190, 90], [120, 124, 140], [255, 240, 160]]),
    'fuel_cell': ('cell', [[90, 210, 240], [80, 86, 96], [220, 250, 255]]),
}

def block_patch(d, bj, items):
    bkeys = {b['key']: b for b in bj['blocks'] if isinstance(b, dict)}
    for key, base, upd in BLOCKS:
        b = copy.deepcopy(bkeys[base])
        for k in ('f6', 'family', 'base', 'id', 'stackPlant', 'climb', 'harvest', 'refill', 'tree', 'fuel', 'carriable'): b.pop(k, None)
        for k, v in upd.items():
            if v is None: b.pop(k, None)
            else: b[k] = v
        b['key'] = key; b['natural'] = True; b['startingSystem'] = True
        if key in bkeys:
            b['id'] = bkeys[key]['id']; bj['blocks'][b['id']] = b
        else:
            b['id'] = len(bj['blocks']); bj['blocks'].append(b)
        bkeys[key] = b
        it = items.get(key, {})
        it.update({'key': key, 'name': b['name'], 'maxStack': 64, 'icon': 'block:' + key, 'block': key})
        items[key] = it

def items_patch(items):
    for key, name, desc, shape, cols, more in ITEMS:
        it = {'key': key, 'name': name, 'maxStack': more.get('maxStack', 64), 'icon': key, 'desc': desc, 'spaceModel': shape, 'spaceCol': cols, 'startingSystem': True}
        for k, v in more.items():
            if k != 'maxStack': it[k] = v
        items[key] = it
    for key, (shape, cols) in MODELS_FOR.items():
        if key in items: items[key]['spaceModel'] = shape; items[key]['spaceCol'] = cols

RECIPES = [   # (out, n, shapeless items | (shape, key), extra)
    ('coolant_cell', 1, ['frost_chunk', 'frost_chunk', 'rime_shard', 'iron_ingot'], {}),
    ('star_lens', 1, ['heliotite_shard', 'heliotite_shard', 'moon_garnet', 'gold_ingot'], {}),
    ('string', 2, ['reed_fibre', 'reed_fibre', 'reed_fibre'], {}),
    ('wool', 1, ['cloud_down', 'cloud_down', 'cloud_down', 'cloud_down'], {}),
    ('red_dye', 2, ['oxide_dust'], {'group': 'dye'}),
    ('leather', 2, ['ray_hide'], {}),
    ('leather', 1, ['skimmer_membrane', 'skimmer_membrane'], {}),
    ('cinder_powder', 1, ['ember_spores', 'ember_spores'], {}),
    ('mod_shock_pads', 1, (['PSP', 'SWS', 'PSP'], {'P': 'shell_plate', 'S': 'slime_ball', 'W': 'wool'}), {'suitModule': True, 'fabricator': True, 'shipLevel': 3, 'group': 'armor'}),
]
SMELT = {'raw_ferrospar': 'ferrospar_ingot', 'raw_cloudgold': 'cloudgold_ingot', 'alien_meat': 'cooked_alien_meat'}
REFINE = {'storm_gas': ['fuel_cell', 3], 'ember_oil': ['fuel_cell', 2], 'bladder_sac': ['fuel_cell', 1], 'raw_ignium': ['ignium_cell', 1]}
# the suits come along the path: made at the fabricator once the ship can reach the world their metal is from
SUIT_GATE = {'voidwalker': 4, 'pathfinder': 5, 'deepfarer': 7}

def recipes_patch(rj):
    rs = rj['recipes']
    rs[:] = [r for r in rs if not (isinstance(r, dict) and r.get('startingSystem'))]
    idx = max(r.get('idx', 0) for r in rs if isinstance(r, dict)) + 1
    for out, n, ins, extra in RECIPES:
        if isinstance(ins, tuple):
            shape, key = ins
            r = {'out': out, 'n': n, 'shape': shape, 'key': key, 'h': len(shape), 'w': len(shape[0])}
        else:
            w = 1 if len(ins) == 1 else 2 if len(ins) <= 4 else 3
            r = {'out': out, 'n': n, 'items': ins, 'w': w, 'h': (len(ins) + w - 1) // w}
        r.update(extra); r['idx'] = idx; r['startingSystem'] = True; idx += 1
        rs.append(r)
    for r in rs:
        if not isinstance(r, dict): continue
        for suit, lvl in SUIT_GATE.items():
            if r.get('out', '').startswith(suit + '_') and 'shipLevel' in r: r['shipLevel'] = lvl
    rj['smelting'].update(SMELT)
    rj.setdefault('refining', {}).update(REFINE)


# ------------------------------------------------------------------ creatures (data/mobs.json, data/models.json)
def scaled(v, k): return [round(v[i] * k[i % 3], 4) for i in range(len(v))]

def derive(models, base, key, texmap, k=(1, 1, 1), drop=(), boxes=None, add=(), top=None):
    """a model of its own from a body plan we animate: the base's parts (less `drop`), its pictures renamed (every
    one: none of the base's shows), its sizes scaled by k (x, y, z), some boxes set outright, parts added"""
    m = copy.deepcopy(models[base])
    m.pop('packBase', None); m.pop('packTex', None); m.pop('packTint', None)
    def retex(t):
        if isinstance(t, str):
            if t not in texmap: raise SystemExit('starting_system.py: %s: no picture of its own for %s' % (key, t))
            return texmap[t]
        return {f: retex(v) for f, v in t.items()}
    parts = []
    for p in m['parts']:
        if p['name'] in drop: continue
        p['tex'] = retex(p['tex'])
        p['at'] = scaled(p['at'], k); p['box'] = scaled(p['box'], k)
        if boxes and p['name'] in boxes: p['box'] = boxes[p['name']]
        parts.append(p)
    for p in add: parts.append(dict(p))
    for p in parts:
        p['pivot'] = [round(v / 16, 5) for v in p['at']]; p['min'] = [round(v / 16, 5) for v in p['box'][:3]]; p['max'] = [round(v / 16, 5) for v in p['box'][3:]]
    m['parts'] = parts
    for f in ('hipY', 'height', 'bodyY', 'legH'):
        if f in m: m[f] = round(m[f] * k[1], 3)
    if top: m.update(top)
    models[key] = m

def part(name, parent, at, box, tex, **kw):
    p = {'name': name, 'parent': parent, 'at': at, 'box': box, 'tex': tex}; p.update(kw); return p

def creatures(mobs, models):
    # the Moon: a regolith hopper (the frog's plan: a hopper in low gravity), eyeless, its back plated
    derive(models, 'frog', 'regolith_hopper', {'frog_skin': 'hopper_skin', 'frog_face': 'hopper_face', 'pink_skin': 'hopper_skin', 'frog_eye': 'hopper_skin'},
           (1.3, 1.2, 1.35), drop=('eyeL', 'eyeR', 'tongue'))
    for p in models['regolith_hopper']['parts']:
        if p['name'] == 'body': p['tex'] = {'all': 'hopper_shell', 'bottom': 'hopper_skin'}
        if p['name'] == 'head': p['tex'] = {'all': 'hopper_shell', 'front': 'hopper_face', 'bottom': 'hopper_skin'}
    # Rust: a rust beetle (six legs, a domed shell, a horn) and a dune skimmer (a glider on broad membranes)
    derive(models, 'scorpion', 'rust_beetle', {'scorp_shell': 'beetle_shell', 'scorp_face': 'beetle_face', 'scorp_sting': 'beetle_shell'}, (1.35, 1.25, 1.3),
           drop=('tail1', 'tail2', 'tail3', 'tail4', 'tail5', 'sting', 'armR', 'armL', 'clawR', 'clawL', 'slegR3', 'slegL3', 'sshinR3', 'sshinL3'),
           boxes={'abdomen': [-3.8, -2.6, 0, 3.8, 3.6, 7.4]},
           add=[part('v_crest_horn', 'head', [0, 2.2, -4.4], [-0.55, 0, -3.2, 0.55, 2.8, 0.6], 'beetle_horn', rest=[-0.5, 0, 0])])
    for p in models['rust_beetle']['parts']:
        if p['tex'] == 'beetle_shell' and p['name'].startswith(('sleg', 'sshin')): p['tex'] = 'beetle_leg'
    models['rust_beetle']['post'] = ''
    derive(models, 'bat', 'dune_skimmer', {'bat_fur': 'skimmer_skin', 'bat_face': 'skimmer_face', 'bat_wing': 'skimmer_wing'}, (1, 1, 1),
           top={'scale': 0.62})
    # Thane: a storm ray (a wide flat flier of the clouds) and a gasbag drifter (a living balloon trailing its tendrils)
    derive(models, 'aerwhale', 'storm_ray', {'aerwhale_skin': 'ray_skin', 'aerwhale_belly': 'ray_belly', 'aerwhale_face': 'ray_face', 'aerwhale_eye': 'ray_face', 'aerwhale_fin': 'ray_fin'},
           (1.0, 0.62, 1.0), drop=('hump',),
           boxes={'finR': [0, -0.6, -8, 15, 0.6, 9], 'finL': [-15, -0.6, -8, 0, 0.6, 9], 'body': [-9, -4.4, -12, 9, 4.4, 12]}, top={'scale': 1.9})
    derive(models, 'hydrogen_jellyfish', 'gasbag_drifter', {'hydrogen_jellyfish_squid_skin': 'gasbag_skin', 'hydrogen_jellyfish_squid_face': 'gasbag_face'}, (1.15, 1.0, 1.15),
           boxes={'body': [-8, -7, -8, 8, 10, 8]}, top={'scale': 0.8})
    # Brimstone: a sulphur crab (a wide flat shell, big pincers, sulphur crystals growing on its back) and a magma slug
    derive(models, 'scorpion', 'sulphur_crab', {'scorp_shell': 'crab_shell', 'scorp_face': 'crab_face', 'scorp_sting': 'crab_shell'}, (1.4, 1.2, 1.25),
           drop=('tail1', 'tail2', 'tail3', 'tail4', 'tail5', 'sting'),
           boxes={'thorax': [-3.6, -1.8, -2.8, 3.6, 1.9, 2.8], 'abdomen': [-2.8, -1.6, 0, 2.8, 1.6, 2.6], 'head': [-2.0, -1.3, -2.2, 2.0, 1.3, 0],
                  'clawR': [-2.0, -1.4, -4, 2.0, 1.4, 0], 'clawL': [-2.0, -1.4, -4, 2.0, 1.4, 0]},
           add=[part('v_crystal%d' % i, 'thorax', at, [-0.9, 0, -0.9, 0.9, 2.8 - 0.5 * i, 0.9], 'crab_crystal', glow=True, rest=[r, 0, r * 0.6])
                for i, (at, r) in enumerate([([1.2, 1.7, 0.6], 0.25), ([-1.4, 1.7, -0.4], -0.3), ([0.1, 1.8, 1.4], 0.1)])])
    models['sulphur_crab']['post'] = ''
    derive(models, 'stone_mite', 'magma_slug', {'mite_shell': 'slug_skin', 'mite_head': 'slug_face'}, (1.7, 1.05, 1.6))

    def mob(key, base, model, label, changes, drops):
        m = copy.deepcopy(mobs[base])
        for k in ('variantDefs', 'tame', 'farm', 'food', 'name', 'paintedNether', 'endLands', 'roosts', 'ambient', 'frogTongue', 'swims', 'amphibious', 'swimSpeed', 'lands', 'special'):
            m.pop(k, None)
        m.update({'model': model, 'label': label, 'drops': drops, 'spaceLife': True, 'startingSystem': True})
        for k, v in changes.items():
            if v is None: m.pop(k, None)
            else: m[k] = v
        mobs[key] = m
    mob('regolith_hopper', 'frog', 'regolith_hopper', 'a regolith hopper', {'ai': 'passive', 'hp': 10, 'w': 0.45, 'h': 0.55, 'speed': 1.4, 'walks': True, 'hopper': True, 'carry': 'pet',
                                                                                    'food': ['rime_shard'], 'tame': {'foods': ['rime_shard'], 'chance': 0.34}},   # (it nibbles frost blooms)
        [['shell_plate', 1, 2, 0.9], ['alien_meat', 0, 1, 0.7]])
    mob('rust_beetle', 'scorpion', 'rust_beetle', 'a rust beetle', {'hostile': None, 'ai': 'passive', 'hp': 20, 'damage': 2, 'speed': 1.6, 'w': 0.6, 'h': 0.6, 'curls': True, 'retaliates': True, 'onHit': None, 'dayNeutral': None},
        [['oxide_dust', 1, 2, 1], ['iron_nugget', 0, 2, 0.5], ['shell_plate', 0, 1, 0.3]])
    mob('dune_skimmer', 'bat', 'dune_skimmer', 'a dune skimmer', {'hp': 30, 'w': 0.6, 'h': 0.7, 'speed': 2.2, 'fly': 4, 'xp': 4},
        [['skimmer_membrane', 1, 2, 1], ['alien_meat', 0, 1, 0.5]])
    mob('storm_ray', 'aerwhale', 'storm_ray', 'a storm ray', {'hp': 60, 'w': 1.4, 'h': 1.2, 'speed': 2.4, 'xp': 8},
        [['ray_hide', 1, 3, 1], ['storm_glass', 0, 1, 0.3]])
    mob('gasbag_drifter', 'hydrogen_jellyfish', 'gasbag_drifter', 'a gasbag drifter', {'hp': 6, 'damage': 0, 'retaliates': False, 'deathBlast': 1.5, 'fireImmune': None, 'glows': 6, 'speed': 0.4},
        [['storm_gas', 1, 1, 1], ['bladder_sac', 0, 1, 0.6]])
    mob('sulphur_crab', 'scorpion', 'sulphur_crab', 'a sulphur crab', {'hostile': None, 'ai': 'passive', 'hp': 40, 'damage': 4, 'speed': 1.5, 'w': 0.8, 'h': 0.6, 'retaliates': True, 'fireImmune': True, 'onHit': None, 'dayNeutral': None},
        [['sulphur', 1, 3, 1], ['shell_plate', 1, 2, 0.8]])
    mob('magma_slug', 'stone_mite', 'magma_slug', 'a magma slug', {'hp': 30, 'damage': 3, 'speed': 1.1, 'w': 0.5, 'h': 0.4, 'fireImmune': True, 'onHit': {'fire': 2}},
        [['ember_oil', 1, 1, 0.8], ['magma_cream', 0, 1, 0.4]])
    # the storms' spark wisps: cinder wisps of another colour (its low-poly model is the wisp's)
    mob('spark_wisp', 'cinder_wisp', 'cinder_wisp', 'a spark wisp', {'tint': [0.55, 0.62, 1.0, 0.6], 'fireImmune': True, 'glows': 10},
        [['storm_glass', 0, 1, 0.4], ['glowstone_dust', 0, 2, 0.5]])
NEW_MOBS = ['regolith_hopper', 'rust_beetle', 'dune_skimmer', 'storm_ray', 'gasbag_drifter', 'sulphur_crab', 'magma_slug', 'spark_wisp']


# ------------------------------------------------------------------ the worlds' cards (data/space/bodies.json)
THANE = {
    "name": "Thane", "short": "Thane", "realm": 9, "tier": 3, "reach": 7,
    "kind": "ringed gas giant: skyrock islands over a stormy cloud deck",
    "gravity": 0.6, "air": "poison",
    "temp": {"day": 55, "night": 38, "deep": 120},
    "rad": 0, "dayDays": 0.45,
    "sky": {"kind": "thin", "haze": [0.86, 0.7, 0.46], "night": [0.08, 0.05, 0.04]},
    "storms": "lightning",
    "trip": {"seconds": 55, "out": 8, "back": 7, "hops": {"brimstone": {"cost": 2, "seconds": 14}}},
    "notes": "No ground: islands of skyrock float over a deck of cloud. Storm vents breathe storm gas; storm glass grows on the rock; cloudgold in the islands' cores. Lightning storms most of the time; under the deck the pressure cooks you.",
    "land": {
        "deck": {"block": "cloud_deck", "level": 92, "amp": 5, "scale": 80},
        "islands": {"cell": 72, "chance": 0.8, "rMin": 9, "rMax": 24, "yMin": 108, "yMax": 168, "depth": 1.1},
        "surface": [["cloud_turf", 1], ["skyrock", 3]],
        "rock": [["skyrock", 999]],
        "ores": [
            {"block": "iron_ore", "from": 104, "to": 175, "per": 4, "size": 5},
            {"block": "cloudgold_ore", "from": 100, "to": 160, "per": 2.5, "size": 4}
        ],
        "flora": [
            {"block": "cloud_grass", "on": "surface", "per": 10},
            {"block": "storm_glass_cluster", "on": "surface", "per": 1.2},
            {"block": "storm_vent", "on": "ground", "per": 1.5},
            {"block": "drift_bladder", "on": "under", "per": 3},
            {"block": "storm_glass_cluster", "on": "under", "per": 1.5}
        ]
    },
    "life": [
        {"type": "gasbag_drifter", "where": "air", "weight": 5, "group": [2, 4]},
        {"type": "storm_ray", "where": "air", "weight": 3, "group": [1, 2]},
        {"type": "spark_wisp", "where": "surface", "weight": 2, "group": [1, 2], "night": True}
    ],
    "places": [{"kind": "probe", "cell": 400, "chance": 0.55}]
}

def bodies_patch(d):
    p = d / 'space' / 'bodies.json'
    j = json.loads(p.read_text())
    B = j['bodies']
    j['_doc'] = ("The home system's other worlds (the first milestone's section 4: docs/superpowers/specs/2026-12-01-first-milestone-design.md; "
                 "tools/port/starting_system.py writes their lists). Each is a realm of its own (realm id), its land made by gen/planet_gen.cpp from the card's land section "
                 "(band-local y, 0..255): a height or (deck, islands) a cloud deck with floating islands; its ores in veins; its flora (on: surface, ground, cave, crater, under: "
                 "hanging under an island). Its place read by the game: gravity (1 = home), air (breathable, thin, none, poison), warmth in degrees C (day, night, deep = 12+ "
                 "blocks down, or under a giant's cloud deck), radiation (0-5, on the surface), storms (dust, snow, lightning), the sky's look, its day in home days. "
                 "reach: the ship's repairs done before it can go there (sim/ship.cpp). trip: the ship's cruise from home orbit (seconds) and fuel cells each way; hops: a "
                 "shorter way to a neighbour. life: its creatures (sim/space_life.cpp), where (surface, cave or air), how often (weight), how many together, day or night only.")
    moon, rust, brim = B['moon'], B['rust'], B['brimstone']
    moon['reach'] = 4
    moon['notes'] = "Airless and cold in the shadow, baking in the sun. Moonsilver deep down, mithril deeper; frost fuel in the deep and in the dark of crater floors, where frost blooms grow; moon garnets in the rock near the surface."
    ores = [o for o in moon['land']['ores'] if o['block'] != 'moon_garnet_ore']
    ores.append({"block": "moon_garnet_ore", "from": 118, "to": 158, "per": 1.5, "size": 3})
    moon['land']['ores'] = ores
    moon['land']['flora'] = [{"block": "frost_bloom", "on": "crater", "per": 4}, {"block": "frost_bloom", "on": "cave", "per": 2}]
    moon['life'] = [l for l in moon['life'] if l['type'] != 'regolith_hopper'] + [{"type": "regolith_hopper", "where": "surface", "weight": 5, "group": [2, 4]}]
    rust['reach'] = 5
    rust['notes'] = "Thin cold air, red dust and canyons. Heliotite in the crust (alloy it into sunbrass); ferrospar deep in the rock; gold deeper; frozen crude in the polar ice. Rust reeds in the canyon floors, dust bulbs on the plains."
    ores = [o for o in rust['land']['ores'] if o['block'] != 'ferrospar_ore']
    ores.append({"block": "ferrospar_ore", "from": 12, "to": 80, "per": 3, "size": 5})
    rust['land']['ores'] = ores
    rust['land']['flora'] = [{"block": "rust_reed", "on": "surface", "per": 6, "below": 142, "cluster": 4}, {"block": "dust_bulb_plant", "on": "surface", "per": 1.5}]
    keep = [l for l in rust['life'] if l['type'] not in ('rust_beetle', 'dune_skimmer')]
    rust['life'] = keep + [{"type": "rust_beetle", "where": "surface", "weight": 4, "group": [1, 2]}, {"type": "dune_skimmer", "where": "air", "weight": 2, "group": [1, 2], "day": True}]
    brim['reach'] = 7
    brim['notes'] = "Hot, airless and hostile, the giant filling its sky. Fire opal beside the lava; gas pockets sealed in the deep rock; rich cinderite; ignium deepest of all (it's radioactive). Ember caps glow by the lava, char roots grow in the ash."
    ores = [o for o in brim['land']['ores'] if o['block'] != 'ignium_ore']
    ores.append({"block": "ignium_ore", "from": 8, "to": 50, "per": 1.2, "size": 3})
    brim['land']['ores'] = ores
    brim['land']['flora'] = [{"block": "ember_cap", "on": "surface", "per": 2}, {"block": "ember_cap", "on": "cave", "per": 2}, {"block": "char_root_plant", "on": "surface", "per": 2.5}]
    keep = [l for l in brim['life'] if l['type'] not in ('sulphur_crab', 'magma_slug')]
    brim['life'] = keep + [{"type": "sulphur_crab", "where": "surface", "weight": 4, "group": [1, 2]}, {"type": "magma_slug", "where": "surface", "weight": 3, "group": [1, 1]}, {"type": "magma_slug", "where": "cave", "weight": 2, "group": [1, 2]}]
    brim['trip']['hops'] = {"thane": {"cost": 2, "seconds": 14}}
    B['thane'] = copy.deepcopy(THANE)
    j['bodies'] = {k: B[k] for k in ('moon', 'rust', 'thane', 'brimstone')}
    p.write_text(json.dumps(j, indent=1, ensure_ascii=False) + '\n')


# ------------------------------------------------------------------ the repairs, in the path's order (data/space/repairs.json)
REPAIRS = {
    'cargo': {"where": "home", "unlocks": "The cargo beam: what you carry in your arms goes up and down with you. And the ship can cruise again on its reserve tank: the navigation table plots the near places, the Moon and the waystation."},
    'drive': {"where": "moon", "needs": {"steel_ingot": 6, "moonsilver_ingot": 6, "coolant_cell": 2},
              "unlocks": "The drive answers, its coils wound with moonsilver and cooled: the ship can reach Rust. Its tank is still cracked: only the reserve bay holds fuel (12 cells)."},
    'tank': {"where": "rust", "needs": {"ferrospar_ingot": 6, "sunbrass_ingot": 2, "reed_fibre": 4},
             "unlocks": "The fuel tank holds, walled with ferrospar and lagged with reed: 40 cells. Pour fuel cells into it (refined at a refinery from every world's fuel)."},
    'nav': {"where": "rust", "part": "", "needs": {"star_lens": 1, "compass": 1, "filled_map": 1, "diamond": 1},
            "unlocks": "The star charts: set a course at the navigation table for the far worlds, the giant Thane and its moon Brimstone."},
    'jump': {"where": "thane+brimstone", "part": "", "needs": {"cloudgold_ingot": 4, "storm_glass": 4, "ignium_cell": 2, "fire_opal": 2, "star_chart": 1},
             "unlocks": "The jump coil: wound with cloudgold, tuned with storm glass, its heart an ignium cell. Jumps to the stars past the home system (the navigation table lists them)."},
}
def repairs_patch(d):
    p = d / 'space' / 'repairs.json'
    j = json.loads(p.read_text())
    j['_doc'] = ("The ship's repairs (sim/ship.cpp; the first milestone's section 4), in the order of the path through the system: each needs the one before. "
                 "where: the world its materials come from (the progression test, tools/test_starting_system.cpp, checks each can be had on the worlds the ship reaches by then). "
                 "the burnt-out panel's place aboard is the ship design's (gen/ship_designs.cpp, by key); part: the salvaged part from debris site `site` (sim/ship.cpp places "
                 "the sites round where you first beamed down); needs: what else is used fitting it (from your bags); fixed: what the panel becomes (\"@hull\": the design's own "
                 "hull plating); unlocks: what it says it brought back.")
    for r in j['repairs']:
        if r['key'] in ('couplings', 'focus', 'hull'): r['where'] = 'home'
        if r['key'] in REPAIRS: r.update(copy.deepcopy(REPAIRS[r['key']]))
    p.write_text(json.dumps(j, indent=1, ensure_ascii=False) + '\n')


# ------------------------------------------------------------------ the pictures made tiles, the blocks' faces
def tiles_patch(d, made, bj):
    tj = json.loads((d / 'tiles.json').read_text()); pm = json.loads((d / 'packmap.json').read_text())
    names, files = tj['names'], tj['files']
    tj['res'] += [32] * max(0, tj['count'] - len(tj['res']))
    entry = {e[0]: i for i, e in enumerate(pm)}
    for rel in made:
        kind, name = rel.split('/')
        if name not in names:
            names[name] = tj['count']; files.append('textures/%s.png' % rel); tj['res'].append(32); tj['count'] += 1
        e = [name, [name], [name]]
        if name in entry: pm[entry[name]] = e
        else: entry[name] = len(pm); pm.append(e)
    faces = bj['faces']
    while len(faces) < len(bj['blocks']): faces.append(None)
    byKey = {b['key']: b for b in bj['blocks'] if isinstance(b, dict)}
    for key, base, upd in BLOCKS:
        b = byKey[key]; t = b['tex']
        if isinstance(t, str): f = [names[t]] * 6
        else:
            side = names[t.get('side', t.get('top'))]; top = names[t.get('top', t.get('side'))]; bottom = names[t.get('bottom', t.get('top', t.get('side')))]
            f = [side, side, top, bottom, side, side]
        faces[b['id']] = f
    (d / 'tiles.json').write_text(json.dumps(tj, separators=(',', ':'), ensure_ascii=False))
    (d / 'packmap.json').write_text(json.dumps(pm, separators=(',', ':'), ensure_ascii=False))


def main(d):
    d = pathlib.Path(d)
    system(d)
    made = pictures(d)
    bj = json.loads((d / 'blocks.json').read_text()); items = json.loads((d / 'items.json').read_text())
    rj = json.loads((d / 'recipes.json').read_text())
    mobs = json.loads((d / 'mobs.json').read_text()); models = json.loads((d / 'models.json').read_text())
    block_patch(d, bj, items)
    items_patch(items)
    recipes_patch(rj)
    creatures(mobs, models)
    tiles_patch(d, made, bj)
    bodies_patch(d)
    repairs_patch(d)
    (d / 'blocks.json').write_text(json.dumps(bj, separators=(',', ':'), ensure_ascii=False))
    (d / 'items.json').write_text(json.dumps(items, separators=(',', ':'), ensure_ascii=False))
    (d / 'recipes.json').write_text(json.dumps(rj, separators=(',', ':'), ensure_ascii=False))
    (d / 'mobs.json').write_text(json.dumps(mobs, separators=(',', ':'), ensure_ascii=False))
    (d / 'models.json').write_text(json.dumps(models, separators=(',', ':'), ensure_ascii=False))
    print('starting_system: %d pictures, %d blocks, %d items, %d creatures, the four worlds and the repairs' % (len(made), len(BLOCKS), len(ITEMS), len(NEW_MOBS)))

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
