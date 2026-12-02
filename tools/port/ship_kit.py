#!/usr/bin/env python3
"""tools/port/ship_kit.py — the ship block kit (docs/superpowers/specs/2026-12-01-ship-block-kit-design.md): purpose-made
blocks for ships, painted here in our own style (tools/port/ship_kit_paint.py) into data/textures/block. Writes the blocks,
items and recipes, and three lists: data/space/ship_kit.json (every piece and what it must have: tools/test_ship_kit.cpp
checks it), data/space/ship_glow.json (which colours of which pictures glow: assets/tileset.cpp) and data/tile_variants.json
(pictures with several looks picked by where the block stands: assets/pack_models.cpp). tools/port/space_faces.py makes the
pictures tiles. New keys start sk_; the older ship blocks keep their keys (saved worlds keep them) and are repainted to
match. Idempotent; data_patches.py runs it after the other space patches, before space_faces.

  python3 tools/port/ship_kit.py [data]"""
import importlib.util, json, pathlib, random, sys

_sp = importlib.util.spec_from_file_location('ship_kit_paint', pathlib.Path(__file__).with_name('ship_kit_paint.py'))
P = importlib.util.module_from_spec(_sp); _sp.loader.exec_module(P)
_sm = importlib.util.spec_from_file_location('ship_kit_models', pathlib.Path(__file__).with_name('ship_kit_models.py'))
M = importlib.util.module_from_spec(_sm); _sm.loader.exec_module(M)
_ss = importlib.util.spec_from_file_location('ship_skin_paint', pathlib.Path(__file__).with_name('ship_skin_paint.py'))
SKP = importlib.util.module_from_spec(_ss); _ss.loader.exec_module(SKP)   # (the rooms' skin's pictures and the props' cloth and leather)
_sh = importlib.util.spec_from_file_location('ship_hull_paint', pathlib.Path(__file__).with_name('ship_hull_paint.py'))
SHP = importlib.util.module_from_spec(_sh); _sh.loader.exec_module(SHP)   # (the sculpted hulls' pictures: src/assets/ship_hull.cpp)

METAL = {'sound': 'metal', 'tool': 'pickaxe', 'tier': 1, 'hardness': 4, 'hull': True}

def paint_walls():
    """Task 1: walls, hull and floors. Returns {picture: image}, {picture: glow colours}."""
    rng = random.Random(4242)
    out, glow = {}, {}
    out['sk_hull_panel'] = P.panel(rng, layout='quad')
    out['sk_hull_panel_b'] = P.panel(rng, layout='big')
    out['sk_hull_panel_c'] = P.panel(rng, layout='plate')
    out['sk_hull_panel_d'] = P.panel(rng, layout='vent')

    v = P.panel(rng, layout='big')   # vent grille: a big slatted grille in a frame
    P.rect(v, 5, 13, 26, 28, P.PAL['seam'])
    for y in range(14, 28):
        P.rect(v, 6, y, 25, y, P.PAL['bevel'] if y % 3 == 0 else P.PAL['deep'] if y % 3 == 1 else P.PAL['seam'])
    for (x, y) in ((6, 14), (25, 14), (6, 27), (25, 27)): P.px(v, x, y, P.PAL['panel_hi'])
    out['sk_panel_vent'] = v

    pp = P.brushed(rng, P.PAL['deep'], 3)   # pipe run: three pipes across, brackets, a valve wheel with an amber cap
    P.bevel_box(pp, 0, 0, 31, 31, P.PAL['panel'], P.PAL['seam'], P.PAL['seam'])
    for (y0, base) in ((5, P.PAL['panel_hi']), (14, P.PAL['bevel']), (23, P.PAL['panel_hi'])):
        for x in range(32):
            P.px(pp, x, y0, P.shade(base, 1.35)); P.px(pp, x, y0 + 1, base); P.px(pp, x, y0 + 2, base); P.px(pp, x, y0 + 3, P.shade(base, 0.6)); P.px(pp, x, y0 + 4, P.PAL['seam'])
        for x in (4, 20):
            P.rect(pp, x, y0 - 1, x + 2, y0 + 4, P.PAL['seam']); P.rect(pp, x, y0, x + 2, y0, P.PAL['bevel'])
    for (dx, dy) in ((0, -2), (0, 2), (-2, 0), (2, 0), (-1, -1), (1, 1), (-1, 1), (1, -1)): P.px(pp, 12 + dx, 16 + dy, P.ACCENT['amber']['dim'])
    P.px(pp, 12, 16, P.ACCENT['amber']['off'])
    out['sk_panel_pipes'] = pp

    cb = P.brushed(rng, P.PAL['deep'], 3)   # cable tray: rails, bundled cables, a red and a blue run among the dark ones
    P.bevel_box(cb, 0, 0, 31, 31, P.PAL['panel'], P.PAL['seam'], P.PAL['seam'])
    for y in (6, 25): P.rect(cb, 0, y, 31, y + 1, P.PAL['bevel'])
    cols = [P.PAL['seam'], P.hx('2E3238'), P.hx('7A2A24'), P.PAL['seam'], P.hx('25476A'), P.hx('2E3238'), P.PAL['seam'], P.hx('3A3F30')]
    for i, y in enumerate(range(9, 24, 2)):
        for x in range(32): P.px(cb, x, y + (1 if (x // 6 + i) % 5 == 0 else 0), cols[i % len(cols)])
    for x in (8, 24): P.rect(cb, x, 8, x + 1, 24, P.PAL['panel_hi'])
    out['sk_panel_cables'] = cb

    cw = P.panel(rng, layout='big')   # console wall: a green readout, rows of keys, status lights
    P.screen(cw, 4, 2, 27, 8, ['SYS OK'])
    for y in (14, 18, 22):
        for x in range(4, 28, 4):
            P.rect(cw, x, y, x + 2, y + 1, P.PAL['panel_hi']); P.px(cw, x, y + 2, P.PAL['seam']); P.px(cw, x + 1, y + 2, P.PAL['seam']); P.px(cw, x + 2, y + 2, P.PAL['seam'])
    P.leds(cw, [(x, 27) for x in range(5, 28, 3)], rng)
    out['sk_console_wall'] = cw
    glow['sk_console_wall'] = P.GLOW['term'] + P.GLOW['leds']

    sw = P.brushed(rng, P.PAL['seam'], 3)   # server wall: rack units, each with a vent and a row of lights
    for i, y0 in enumerate(range(0, 32, 8)):
        P.bevel_box(sw, 0, y0, 31, y0 + 7, P.PAL['panel_hi'], P.PAL['seam'], P.PAL['seam'])
        P.rect(sw, 2, y0 + 2, 29, y0 + 6, P.PAL['panel'])
        for x in range(14, 29, 2): P.rect(sw, x, y0 + 3, x, y0 + 5, P.PAL['deep'])
        P.leds(sw, [(3 + 2 * k, y0 + 4) for k in range(5)], rng)
        P.px(sw, 3, y0 + 4, P.ACCENT['azure']['core'])
    out['sk_server_wall'] = sw
    glow['sk_server_wall'] = P.GLOW['leds'] + P.GLOW['azure']

    for acc in ('amber', 'azure'):
        w = P.panel(rng, layout='quad'); P.strip(w, 22, acc); out['sk_lit_' + acc] = w; glow['sk_lit_' + acc] = P.GLOW[acc]
        c = P.panel(rng, layout='quad'); P.strip(c, 2, acc); out['sk_ceiling_' + acc] = c; glow['sk_ceiling_' + acc] = P.GLOW[acc]

    out['sk_light_hull'] = P.panel(rng, layout='quad', light=True)
    out['sk_light_hull_b'] = P.panel(rng, layout='big', light=True)
    lv = P.panel(rng, layout='big', light=True)   # livery band at two-thirds height, edge to edge so it meets the next
    for y in range(19, 25): P.rect(lv, 0, y, 31, y, P.PAL['livery'] if 19 < y < 24 else P.PAL['livery_dark'])
    out['sk_livery_band'] = lv

    hz = P.panel(rng, layout='big'); P.hazard(hz, 23, 30); out['sk_hazard_panel'] = hz

    out['sk_carbon_deck'] = P.carbon(rng)
    for acc in ('amber', 'azure'):
        r = P.carbon(rng); P.runner(r, acc); out['sk_runner_' + acc] = r; glow['sk_runner_' + acc] = P.GLOW[acc]
    out['sk_grating'] = P.grating(rng)
    hd = P.carbon(rng); P.hazard(hd, 24, 31); out['sk_hazard_deck'] = hd

    # the older ship blocks, repainted to match the kit (their keys and recipes stay)
    out['hull_plate'] = P.panel(rng, layout='quad', base=P.PAL['panel_hi'])
    out['wall_panel'] = P.panel(rng, layout='big')
    dp = P.carbon(rng)
    out['deck_plate'] = dp
    return out, glow

def paint_fittings():
    """Task 2: glass, struts, porthole, doors, hatch, lights, and the plain metals the models are made of. Returns block
    pictures, item pictures, glow colours."""
    rng = random.Random(5151)
    out, items, glow = {}, {}, {}
    out['sk_framed_glass'] = P.glass(); glow['sk_framed_glass'] = P.GLOW['edge']
    out['sk_window_glass'] = P.clear_glass()
    out['sk_strut'] = P.vertical_strut(); glow['sk_strut'] = P.GLOW['edge']
    out['sk_strut_diag'] = P.diagonal_strut(); glow['sk_strut_diag'] = P.GLOW['edge']
    out['sk_porthole'] = P.porthole(rng); glow['sk_porthole'] = P.GLOW['edge']
    for kind in ('bulkhead', 'airlock'):
        lo, up = P.door_half(rng, False, kind), P.door_half(rng, True, kind)
        out['sk_%s_door_lower' % kind] = lo; out['sk_%s_door_upper' % kind] = up
        glow['sk_%s_door_upper' % kind] = P.GLOW['azure'] + P.GLOW['amber'] + P.GLOW['red']
        items['sk_%s_door_item' % kind] = P.door_item(lo, up)
    out['sk_floor_hatch'] = P.hatch(rng)
    # an air curtain: all but invisible (the doorway reads as an open portal into the room, as in the owner's example):
    # the barest azure haze with a few faint motes of shimmer, no edges or bands to grid the opening
    from PIL import Image
    cur = Image.new('RGBA', (32, 32), (0, 0, 0, 0))
    mrng = random.Random(77)
    motes = set()
    while len(motes) < 22: motes.add((mrng.randrange(32), mrng.randrange(32)))   # (enough to glow: a shimmer, not a sheet)
    for y in range(32):
        for x in range(32):
            cur.putpixel((x, y), (143, 214, 255, 46) if (x, y) in motes else (47, 168, 255, 6))
    out['sk_air_curtain'] = cur; glow['sk_air_curtain'] = P.GLOW['azure']
    out['sk_ceiling_light'] = P.ceiling_light(rng); glow['sk_ceiling_light'] = P.GLOW['white']
    out['sk_metal_dark'] = P.flat(rng, P.PAL['panel'])
    out['sk_metal_light'] = P.flat(rng, P.PAL['light_lo'])
    out['sk_lamp_glow'] = P.glow_tile(P.hx('FFF4E0'), P.hx('FFE2B0'), P.hx('E8DCC4')); glow['sk_lamp_glow'] = P.GLOW['white']
    out['sk_beacon_red'] = P.glow_tile(P.hx('FF7A6E'), P.hx('FF3B30'), P.hx('B0201A')); glow['sk_beacon_red'] = P.GLOW['red']
    out['sk_nav_red'] = P.glow_tile(P.hx('FF7A6E'), P.hx('FF3B30'), P.hx('B0201A')); glow['sk_nav_red'] = P.GLOW['red']
    out['sk_nav_green'] = P.glow_tile(P.hx('9CF5B4'), P.hx('3BE36B'), P.hx('1E9A44')); glow['sk_nav_green'] = P.GLOW['green']
    # seats (Task 3)
    out['sk_seat_pad'] = P.seat_pad(rng)
    out['sk_trim_amber'] = P.solid(P.ACCENT['amber']['core']); glow['sk_trim_amber'] = P.GLOW['amber']
    out['sk_trim_azure'] = P.solid(P.ACCENT['azure']['core']); glow['sk_trim_azure'] = P.GLOW['azure']
    # living and storage (Task 4)
    out['sk_mattress'] = P.mattress(rng); out['sk_frost'] = P.frost(rng); out['sk_locker_front'] = P.locker_front(rng)
    glow['sk_locker_front'] = P.GLOW['amber']
    out['sk_crate_side'] = P.crate_side(rng); out['sk_crate_cap'] = P.crate_cap(rng); out['sk_bulk_side'] = P.bulk_side(rng)
    out['sk_galley_front'] = P.galley_front(rng); out['sk_sink'] = P.sink(rng); out['sk_pegboard'] = P.pegboard(rng)
    # consoles and screens (Task 5): the first frame of each animated screen is its picture; the rest go to data/tile_anims
    for name, kind, n in (('sk_screen_text', 'text', 6), ('sk_screen_nav', 'radar', 8), ('sk_screen_bars', 'bars', 6)):
        fr = P.screen_frames(rng, n, kind); out[name] = fr[0]; ANIMS[name] = fr
        glow[name] = P.GLOW['amberscreen'] if kind == 'bars' else P.GLOW['screen']
    tf = P.terminal_front(rng, P.screen_frames(rng, 6, 'text'))
    out['sk_terminal_front'] = tf[0]; ANIMS['sk_terminal_front'] = tf; glow['sk_terminal_front'] = P.GLOW['screen'] + P.GLOW['leds']
    out['sk_status_front'] = P.framed_screen(rng); glow['sk_status_front'] = P.GLOW['screen']
    out['sk_power_front'] = P.framed_screen(rng, amber=True); glow['sk_power_front'] = P.GLOW['amberscreen']
    out['sk_buttons'] = P.buttons(rng); glow['sk_buttons'] = P.GLOW['leds'] + P.GLOW['amber'] + P.GLOW['azure']
    out['sk_keys'] = P.keys(rng); out['sk_monitor_case'] = P.monitor_case(rng)
    # the ship computer, its monitor and keyboard, restyled to match (their keys stay; the monitor's screen lines up with
    # render/monitor_layer.cpp's picture)
    out['computer_front'] = P.terminal_front(rng, P.screen_frames(rng, 1, 'wave'))[0]; glow['computer_front'] = P.GLOW['screen'] + P.GLOW['leds']
    out['computer_side'] = P.panel(rng, layout='vent')
    mf = P.panel(rng, layout='big'); P.rect(mf, 3, 6, 28, 25, P.PAL['seam']); P.rect(mf, 4, 7, 27, 24, P.PAL['term_bg']); out['monitor_front'] = mf
    out['monitor_side'] = P.panel(rng, layout='big'); out['keyboard_top'] = P.keys(rng)
    # the ship's machines restyled, and the exterior (Task 6)
    for k in ('fab', 'breaker', 'tank', 'refinery', 'life', 'suit', 'med', 'nav'): out['sk_%s_front' % k] = P.machine_front(rng, k)
    glow['sk_fab_front'] = P.GLOW['amber'] + P.GLOW['screen']; glow['sk_breaker_front'] = P.GLOW['leds']; glow['sk_tank_front'] = P.GLOW['amber'] + P.GLOW['amberscreen']
    glow['sk_refinery_front'] = P.GLOW['amber']; glow['sk_life_front'] = P.GLOW['screen']; glow['sk_suit_front'] = P.GLOW['holo']
    glow['sk_med_front'] = P.GLOW['leds'] + P.GLOW['screen'] + P.GLOW['azure']; glow['sk_nav_front'] = P.GLOW['screen']
    out['sk_station_side'] = P.panel(rng, layout='plate'); out['sk_machine_top'] = P.panel(rng, layout='vent')
    out['sk_chart_top'] = P.chart_top(rng); glow['sk_chart_top'] = P.GLOW['holo'] + P.GLOW['amber']
    out['sk_pad_top'] = P.pad_top(rng); glow['sk_pad_top'] = P.GLOW['azure']
    for c, core, rim in (('green', 'ok', 'ok'), ('amber', 'warn', 'warn'), ('red', 'bad', 'bad')):
        out['sk_lamp_' + c] = P.lamp_lens(rng, P.PAL[core], P.shade(P.PAL[rim], 0.8)); glow['sk_lamp_' + c] = P.GLOW['leds']
    out['sk_greeble_a'] = P.greeble(rng, 'a'); out['sk_greeble_b'] = P.greeble(rng, 'b')
    out['sk_engine_glow'] = P.engine_glow(); glow['sk_engine_glow'] = P.GLOW['engine']
    out['sk_nozzle_side'] = P.nozzle_side(rng)
    # (pictures added since use their own seeds, so the ones above keep every pixel)
    out['sk_burnt_panel'] = burnt_panel(random.Random(6161)); glow['sk_burnt_panel'] = P.GLOW['red'] + [('FF8A1F', 200)]
    return out, items, glow

def burnt_panel(rng):
    """A burnt-out panel (the repairs' faults): a kit panel scorched from a split in its middle, the hole black with two
    torn wires in it, sparks at their ends, a red fault light in its corner."""
    im = P.panel(rng, layout='big')
    for y in range(P.S):
        for x in range(P.S):
            d = ((x - 15.5) ** 2 + (y - 17.5) ** 2) ** 0.5
            if d < 13:
                r, g, b, a = im.getpixel((x, y)); k = 0.35 + 0.65 * (d / 13) ** 1.6 + (rng.random() - 0.5) * 0.08
                im.putpixel((x, y), (int(r * k), int(g * k * 0.95), int(b * k * 0.9), 255))
    P.rect(im, 11, 13, 20, 22, P.PAL['seam']); P.rect(im, 12, 14, 19, 21, (8, 9, 10))
    for (x, y) in ((10, 12), (21, 12), (10, 23), (21, 23), (14, 12), (18, 23)): P.px(im, x, y, P.PAL['deep'])
    for i in range(6): P.px(im, 13 + i // 2, 15 + i, P.PAL['livery_dark']); P.px(im, 18 - i // 3, 15 + i, (60, 64, 70))
    P.px(im, 16, 21, P.hx('FF8A1F')); P.px(im, 15, 20, P.hx('FFB45C')); P.px(im, 17, 20, P.hx('FF8A1F'))
    P.rect(im, 26, 3, 27, 4, P.PAL['bad']); P.px(im, 26, 3, P.hx('FF7A6E'))
    return im

# the ship's machines keep their keys, shapes and work; only their pictures change (Task 6). f6: six-way machines' faces
RESTYLE = {
    'fabricator': {'front': 'sk_fab_front', 'frontV': 'sk_fab_front', 'side': 'sk_station_side', 'top': 'sk_machine_top', 'back': 'sk_panel_pipes', 'backOn': 'sk_panel_pipes'},
    'breaker_panel': {'front': 'sk_breaker_front', 'frontV': 'sk_breaker_front', 'side': 'sk_station_side', 'top': 'sk_machine_top', 'back': 'sk_panel_cables', 'backOn': 'sk_panel_cables'},
    'fuel_tank': {'front': 'sk_tank_front', 'side': 'sk_tank_front', 'top': 'sk_machine_top', 'bottom': 'sk_machine_top'},
    'teleporter_pad': {'top': 'sk_pad_top', 'side': 'sk_metal_dark', 'bottom': 'sk_metal_dark'},
    'refinery': {'front': 'sk_refinery_front', 'side': 'sk_panel_pipes', 'top': 'sk_machine_top', 'bottom': 'sk_station_side'},
    'life_support': {'front': 'sk_life_front', 'side': 'sk_station_side', 'top': 'sk_machine_top', 'bottom': 'sk_station_side'},
    'suit_bench': {'front': 'sk_suit_front', 'side': 'sk_station_side', 'top': 'sk_machine_top', 'bottom': 'sk_station_side'},
    'med_bay': {'front': 'sk_med_front', 'side': 'sk_station_side', 'top': 'sk_machine_top', 'bottom': 'sk_station_side'},
    'nav_table': {'front': 'sk_nav_front', 'side': 'sk_station_side', 'top': 'sk_chart_top', 'bottom': 'sk_metal_dark'},
    'status_lamp_green': 'sk_lamp_green', 'status_lamp_amber': 'sk_lamp_amber', 'status_lamp_red': 'sk_lamp_red',
    'ship_fault': 'sk_burnt_panel',
}

# the light aboard (docs/research/DIRECTION_NOTES.md B5.3): rooms lit by their fittings, warm against cool. Amber lamps
# in pools, azure screens and strips, green text screens dimmer still; the trough's warm white only down corridors and
# holds. key -> (level, colour)
AMBER, AZURE, GREEN, WARM, RED = [1.0, 0.706, 0.361], [0.561, 0.839, 1.0], [0.42, 1.0, 0.54], [1.0, 0.886, 0.722], [1.0, 0.23, 0.19]
LANTERN = [1.0, 0.42, 0.1]   # (a lantern's flame: deeper than the trim's amber, the warm pools against the screens' cool)
LIGHTS = {'sk_wall_lamp': (15, LANTERN), 'sk_hanging_lamp': (14, LANTERN), 'sk_ceiling_light': (9, WARM), 'sk_lit_amber': (8, AMBER), 'sk_lit_azure': (8, AZURE),
          'sk_ceiling_amber': (8, AMBER), 'sk_ceiling_azure': (8, AZURE), 'sk_runner_amber': (5, AMBER), 'sk_runner_azure': (5, AZURE),
          'sk_helm_console': (8, AZURE), 'sk_desk_monitor': (5, AZURE), 'sk_holo_panel': (8, AZURE), 'sk_star_table': (6, AZURE),
          'sk_server_wall': (3, AZURE), 'sk_cryo_pod': (4, AZURE), 'teleporter_pad': (6, AZURE), 'sk_drive_nozzle': (10, AZURE),
          'sk_wall_terminal': (5, GREEN), 'sk_status_screen': (5, GREEN), 'sk_console_wall': (3, GREEN), 'ship_computer': (3, GREEN),
          'computer_monitor': (4, GREEN), 'sk_holo_scan': (7, AZURE), 'sk_holo_ship': (7, [0.77, 0.47, 1.0]), 'sk_drive_coil': (6, AZURE),
          'sk_mended_panel': (2, GREEN), 'fabricator': (4, AZURE), 'sk_power_board': (4, AMBER), 'sk_emergency_beacon': (8, RED), 'sk_beacon_red': (8, RED), 'sk_air_curtain': (2, AZURE)}
# lamps the rooms' skin dresses as a trough in the ceiling where they're set into frame blocks (render/skin_mesh.h): the
# trough light, its dark segment (a ship's lamps while they're dark: sim/ship.cpp), and the old dark lamp an older ship has
SKIN_LAMPS = ('sk_ceiling_light', 'sk_ceiling_light_off', 'redstone_lamp')

# the fittings drawn as low-poly props (src/assets/prop_lowpoly.cpp), by their prop's name
PROPS = {'sk_canopy_bay': 'canopy_bay', 'sk_wall_lamp': 'wall_lantern', 'sk_tool_rack': 'tool_rack', 'sk_wood_crate': 'wood_crate',
         'sk_container_teal': 'container_teal', 'sk_container_red': 'container_red', 'sk_container_ochre': 'container_ochre',
         'sk_captain_seat': 'captain_seat', 'sk_crew_seat': 'crew_seat', 'sk_helm_console': 'helm_console', 'sk_cargo_crate': 'cargo_crate',
         'sk_bunk': 'bunk_foot', 'sk_bunk_top': 'bunk_top_foot', 'sk_kit_locker': 'kit_locker', 'sk_bulk_crate': 'bulk_crate',
         # the computers and screens (no cube blocks aboard: src/assets/prop_computers.cpp), the beacons, the lantern, the clutter
         'ship_computer': 'ship_computer', 'computer_monitor': 'crt_monitor', 'computer_keyboard': 'keyboard_stand',
         'sk_status_screen': 'status_kiosk', 'sk_wall_terminal': 'wall_terminal', 'sk_emergency_beacon': 'emergency_beacon',
         'sk_emergency_beacon_off': 'emergency_beacon_off', 'sk_hanging_lamp': 'hanging_lantern', 'sk_clutter_mugs': 'mugs',
         'sk_clutter_datapad': 'datapad', 'sk_clutter_tools': 'toolbox', 'sk_clutter_cables': 'cable_coil', 'ship_fault': 'burnt_panel',
         # the ship's machines (no cubes aboard), the drive core's courses, a mended panel, the big holo displays
         'fabricator': 'fabricator', 'breaker_panel': 'breaker', 'fuel_tank': 'fuel_tank', 'life_support': 'life_support', 'nav_table': 'nav_table',
         'sk_drive_base': 'drive_base', 'sk_drive_coil': 'drive_coil', 'sk_drive_cap': 'drive_cap', 'sk_mended_panel': 'mended_panel',
         'sk_holo_scan': 'holo_scan', 'sk_holo_ship': 'holo_ship'}
# the ship computer's blocks (tools/port/space_computer.py makes them, cubes) drawn as props: their model's boxes for collision
PROP_BLOCKS = {'ship_computer': 'sk_ship_computer', 'computer_monitor': 'sk_crt_monitor', 'computer_keyboard': 'sk_keyboard_stand',
               # (the machines other patches make, cubes, drawn as props: their own boxes; the fabricator keeps its six-way facing)
               'fabricator': 'sk_fabricator_box', 'life_support': 'sk_life_support_box', 'nav_table': 'sk_nav_table_box'}
# a repair's burnt panel (tools/port/space_ship.py makes it, a cube) drawn as a prop that fills its cell: solid as before
# and light-tight (it can stand in a hull's wall: it keeps the light and the air), but not opaque, so the frame faces round
# it are still drawn (an opaque one would cull them and leave a crack to the void at its edges), a full block's box, solid
# to the rooms' skin
SOLID_PROPS = {'ship_fault': 'sk_full_cell', 'breaker_panel': 'sk_full_cell', 'fuel_tank': 'sk_full_cell', 'sk_drive_base': 'sk_full_cell',
               'sk_drive_coil': 'sk_full_cell', 'sk_drive_cap': 'sk_full_cell', 'sk_mended_panel': 'sk_full_cell'}
# what a burnt panel becomes when its repair is done (data/space/repairs.json "fixed"): a kit piece, never an older block
REPAIR_FIXED = {'couplings': 'sk_mended_panel', 'focus': 'sk_mended_panel', 'cargo': 'sk_mended_panel', 'drive': 'sk_drive_coil',
                'jump': 'sk_mended_panel', 'tank': 'fuel_tank', 'nav': 'nav_table', 'hull': '@hull'}
# clutter that rests on what's under it (render/prop_layer.cpp: drawn down onto the crate or counter's own top)
RESTS = ('sk_clutter_mugs', 'sk_clutter_datapad', 'sk_clutter_tools', 'sk_clutter_cables')

def restyled():   # block -> its new pictures, for tools/port/space_faces.py
    return dict(RESTYLE)

ANIMS = {}   # picture -> its frames (the first is the picture itself)

def write_anims(d):
    """The kit's animated screens into data/tile_anims.png/.json: each picture a row of frames after the game's own rows;
    a rerun puts them back in the same rows."""
    from PIL import Image
    jp, pp = d / 'tile_anims.json', d / 'tile_anims.png'
    j = json.loads(jp.read_text()); im = Image.open(pp).convert('RGBA')
    S = j.get('size', 32)
    ours = {a['tile']: a for a in j['anims'] if a['tile'] in ANIMS}
    nextRow = max([a['row'] for a in j['anims'] if a['tile'] not in ANIMS] + [-1]) + 1
    rows = {}
    for t in ANIMS:
        if t in ours: rows[t] = ours[t]['row']
    for t in ANIMS:
        if t not in rows:
            used = set(rows.values()) | {a['row'] for a in j['anims']}
            while nextRow in used: nextRow += 1
            rows[t] = nextRow; nextRow += 1
    W = max(im.width, max(len(f) for f in ANIMS.values()) * S); H = max(im.height, (max(rows.values()) + 1) * S)
    if (W, H) != im.size:
        big = Image.new('RGBA', (W, H), (0, 0, 0, 0)); big.paste(im, (0, 0)); im = big
    for t, frames in ANIMS.items():
        r = rows[t]
        im.paste(Image.new('RGBA', (W, S), (0, 0, 0, 0)), (0, r * S))
        for k, f in enumerate(frames): im.paste(f, (k * S, r * S))
        a = ours.get(t) or {'tile': t}
        a.update({'tile': t, 'fps': 4, 'frames': len(frames), 'row': r})
        if t not in ours: j['anims'].append(a)
    im.save(pp)
    jp.write_text(json.dumps(j, indent=0))   # (the file's own layout)

# key, name, picture(s), group, extra block props, recipe
def pieces():
    D = []
    def add(key, name, tex, group, props=None, recipe=None, glow=False, n=4, base='iron_block', model=None, upper=None, icon=None, anim=None):
        D.append({'key': key, 'name': name, 'tex': tex, 'group': group, 'props': props or {}, 'recipe': recipe, 'glow': glow, 'n': n,
                  'base': base, 'model': model, 'upper': upper, 'icon': icon, 'anim': anim})
    H, Pn, C = 'hull_plate', 'sk_hull_panel', 'sk_carbon_deck'
    add('sk_hull_panel', 'Hull Panel', 'sk_hull_panel', 'wall', recipe=(['HHH', 'HIH', 'HHH'], {'H': H, 'I': 'iron_ingot'}), n=8)
    add('sk_panel_vent', 'Vent Panel', 'sk_panel_vent', 'wall', recipe=(['PBP'], {'P': Pn, 'B': 'iron_bars'}), n=3)
    add('sk_panel_pipes', 'Pipe Run Panel', 'sk_panel_pipes', 'wall', recipe=(['PCP'], {'P': Pn, 'C': 'copper_ingot'}), n=3)
    add('sk_panel_cables', 'Cable Tray Panel', 'sk_panel_cables', 'wall', recipe=(['PWP'], {'P': Pn, 'W': 'copper_wire'}), n=3)
    add('sk_console_wall', 'Console Wall', 'sk_console_wall', 'wall', {'light': 4}, (['PKP'], {'P': Pn, 'K': 'circuit_board'}), glow=True, n=3)
    add('sk_server_wall', 'Server Wall', 'sk_server_wall', 'wall', {'light': 3}, (['PKP', 'PRP'], {'P': Pn, 'K': 'circuit_board', 'R': 'redstone'}), glow=True, n=4)
    add('sk_lit_amber', 'Amber Strip Panel', 'sk_lit_amber', 'wall', {'light': 10}, (['PPP', 'GDG'], {'P': Pn, 'G': 'glowstone_dust', 'D': 'orange_dye'}), glow=True, n=3)
    add('sk_lit_azure', 'Azure Strip Panel', 'sk_lit_azure', 'wall', {'light': 10}, (['PPP', 'GDG'], {'P': Pn, 'G': 'glowstone_dust', 'D': 'light_blue_dye'}), glow=True, n=3)
    add('sk_ceiling_amber', 'Amber Ceiling Strip', 'sk_ceiling_amber', 'wall', {'light': 10}, (['GDG', 'PPP'], {'P': Pn, 'G': 'glowstone_dust', 'D': 'orange_dye'}), glow=True, n=3)
    add('sk_ceiling_azure', 'Azure Ceiling Strip', 'sk_ceiling_azure', 'wall', {'light': 10}, (['GDG', 'PPP'], {'P': Pn, 'G': 'glowstone_dust', 'D': 'light_blue_dye'}), glow=True, n=3)
    add('sk_light_hull', 'Light Hull Panel', 'sk_light_hull', 'hull', recipe=(['WW', 'WW'], {'W': 'hull_plate_white'}), n=4)
    add('sk_livery_band', 'Livery Band Panel', 'sk_livery_band', 'hull', recipe=(['LLL', 'LDL', 'LLL'], {'L': 'sk_light_hull', 'D': 'red_dye'}), n=8)
    add('sk_hazard_panel', 'Hazard Panel', 'sk_hazard_panel', 'wall', recipe=(['PPP', 'YBY'], {'P': Pn, 'Y': 'yellow_dye', 'B': 'black_dye'}), n=3)
    add('sk_carbon_deck', 'Carbon Deck', 'sk_carbon_deck', 'floor', recipe=(['HHH', 'HcH', 'HHH'], {'H': H, 'c': 'coal'}), n=8)
    add('sk_runner_amber', 'Amber Runner Deck', 'sk_runner_amber', 'floor', {'light': 6, 'axisBlock': True}, (['CCC', 'GDG'], {'C': C, 'G': 'glowstone_dust', 'D': 'orange_dye'}), glow=True, n=3)
    add('sk_runner_azure', 'Azure Runner Deck', 'sk_runner_azure', 'floor', {'light': 6, 'axisBlock': True}, (['CCC', 'GDG'], {'C': C, 'G': 'glowstone_dust', 'D': 'light_blue_dye'}), glow=True, n=3)
    add('sk_grating', 'Deck Grating', 'sk_grating', 'floor', recipe=(['IBI', 'BIB', 'IBI'], {'I': 'iron_ingot', 'B': 'iron_bars'}), n=8)
    add('sk_hazard_deck', 'Hazard Edge Deck', 'sk_hazard_deck', 'floor', recipe=(['CCC', 'YBY'], {'C': C, 'Y': 'yellow_dye', 'B': 'black_dye'}), n=3)
    # frame blocks (the low-poly plan, task 3): walls, floors and ceilings of ship and station rooms; render/skin_layer.cpp
    # panels every face of them that looks into a room (a kit hull panel outside, and if the skin is off)
    add('sk_frame', 'Hull Frame', 'sk_hull_panel', 'wall', {'skin': 'wall'}, (['HIH', 'I I', 'HIH'], {'H': H, 'I': 'iron_ingot'}), n=8)
    # a cabin's frame: the skin puts wood infill in its upper band (warm rooms to live in: DIRECTION_NOTES B5.6)
    add('sk_frame_wood', 'Cabin Frame', 'sk_hull_panel', 'wall', {'skin': 'wall', 'skinFamily': 'wood'}, (['FS'], {'F': 'sk_frame', 'S': 'stick'}), n=1)
    # Task 2: glass, doors, hatches, lights, ribs
    GL = {'sound': 'glass', 'tool': 'pickaxe', 'tier': 1, 'hardness': 4, 'hull': True}
    F = 'sk_framed_glass'
    add('sk_framed_glass', 'Framed Hull Glass', 'sk_framed_glass', 'glass', GL, (['GGG', 'GIG', 'GGG'], {'G': 'hull_glass', 'I': 'iron_ingot'}), glow=True, n=8, base='hull_glass')
    add('sk_strut', 'Strutted Glass', 'sk_strut', 'glass', GL, (['FIF'], {'F': F, 'I': 'iron_ingot'}), glow=True, n=3, base='hull_glass')
    add('sk_strut_diag', 'Cross-Strutted Glass', 'sk_strut_diag', 'glass', GL, (['FI', 'IF'], {'F': F, 'I': 'iron_ingot'}), glow=True, n=2, base='hull_glass')
    # (a ship's window: clear panes framed by the hull outside and the room's skin inside, so no frame of its own)
    add('sk_frame_glass', 'Framed Window', 'sk_window_glass', 'glass', dict(GL, skin='window', lightAtt=6), (['FIF', 'I I', 'FIF'], {'F': 'sk_framed_glass', 'I': 'iron_ingot'}), n=4, base='hull_glass')
    # the faceted canopy bay (src/gen/canopy_bay.h): its glass cells, solid and sealed but drawn as nothing (the glass is the
    # bay's model), and the bay itself, anchored under its centre pane's sill (drawn as src/assets/prop_hull.cpp's model)
    add('sk_canopy', 'Canopy Glass Cell', 'sk_framed_glass', 'glass', dict(GL, render=0, opaque=False, skin='canopy', lightAtt=12), (['GG', 'GG'], {'G': 'sk_framed_glass'}), glow=True, n=4, base='hull_glass')
    add('sk_canopy_bay', 'Canopy Bay', 'sk_metal_dark', 'glass', dict({"render": 6, "opaque": False, "lightAtt": 0}, sound='glass', hardness=5, hull=True, facingModel=True), (['FFF', 'FIF'], {'F': 'sk_framed_glass', 'I': 'iron_ingot'}), n=1, base='hull_glass', model='sk_canopy_bay')
    add('sk_porthole', 'Porthole', 'sk_porthole', 'glass', GL, (['PPP', 'PGP', 'PPP'], {'P': Pn, 'G': 'hull_glass'}), glow=True, n=8, base='hull_glass')
    for kind, nm, rec in (('bulkhead', 'Bulkhead Door', (['PP', 'PP', 'PP'], {'P': Pn})),
                          ('airlock', 'Airlock Door', (['PY', 'PR', 'PP'], {'P': Pn, 'Y': 'yellow_dye', 'R': 'redstone'}))):
        add('sk_%s_door' % kind, nm, {'side': 'sk_%s_door_lower' % kind, 'top': 'sk_%s_door_lower' % kind}, 'door', {'hardness': 5, 'lightAtt': 14},   # (a ship's door keeps the outside's light out)
            rec, glow=False, n=2, base='iron_door', upper='sk_%s_door_upper' % kind, icon='sk_%s_door_item' % kind)
    # an air curtain: a field across a doorway you walk through that keeps the air in (sim/rooms.h), seen through faintly
    add('sk_air_curtain', 'Air Curtain', 'sk_air_curtain', 'door', {'render': 2, 'solid': False, 'opaque': False, 'translucent': True, 'selfCull': True,
        'sealsAir': True, 'light': 2, 'lightAtt': 12, 'sound': 'glass', 'hardness': 4}, (['PGP', 'PKP', 'PGP'], {'P': Pn, 'G': 'glass_pane', 'K': 'circuit_board'}), glow=True, n=2)
    add('sk_floor_hatch', 'Floor Hatch', 'sk_floor_hatch', 'door', {'hardness': 5}, (['PP', 'PP'], {'P': Pn}), n=2, base='iron_trapdoor')
    add('sk_ceiling_light', 'Ceiling Light Panel', 'sk_ceiling_light', 'light', {'light': 14}, (['PPP', 'GGG'], {'P': Pn, 'G': 'glowstone_dust'}), glow=True, n=3)
    MODEL = {'render': 6, 'opaque': False, 'facingModel': True, 'lightAtt': 0}
    add('sk_wall_lamp', 'Caged Wall Lamp', 'sk_lamp_glow', 'light', dict(MODEL, light=12), (['IBI', 'IGI'], {'I': 'iron_ingot', 'B': 'iron_bars', 'G': 'glowstone'}), glow=True, n=2, model='sk_wall_lamp')
    add('sk_emergency_beacon', 'Emergency Beacon', 'sk_beacon_red', 'light', dict(MODEL, light=8), (['R', 'G', 'I'], {'R': 'red_dye', 'G': 'glowstone_dust', 'I': 'iron_ingot'}), glow=True, n=2, model='sk_emergency_beacon')
    add('sk_hanging_lamp', 'Hanging Lantern', 'sk_lamp_glow', 'light', dict(MODEL, light=13, solid=False), (['C', 'L'], {'C': 'chain', 'L': 'sk_wall_lamp'}), glow=True, n=1, model='sk_hanging_lamp')
    add('sk_nav_light_red', 'Red Nav Light', 'sk_nav_red', 'light', dict(MODEL, light=6), (['RGR'], {'R': 'red_dye', 'G': 'glowstone_dust'}), glow=True, n=2, model='sk_nav_light_red')
    add('sk_nav_light_green', 'Green Nav Light', 'sk_nav_green', 'light', dict(MODEL, light=6), (['RGR'], {'R': 'lime_dye', 'G': 'glowstone_dust'}), glow=True, n=2, model='sk_nav_light_green')
    add('sk_rib', 'Hull Rib', 'sk_metal_dark', 'wall', dict(MODEL), (['P', 'P', 'P'], {'P': Pn}), n=3, model='sk_rib')
    # Task 3: seats (sim/build.cpp sits you in any 'furniture' chair or stool); the captain's seat is the helm (sim/ship.cpp)
    SEAT = dict(MODEL, furniture='chair', seat=7, sound='metal', hardness=3)
    add('sk_captain_seat', "Captain's Seat", 'sk_seat_pad', 'seat', dict(SEAT, helm=True), (['PLK', 'PLL', 'I I'], {'P': Pn, 'L': 'leather', 'K': 'circuit_board', 'I': 'iron_ingot'}), n=1, model='sk_captain_seat')
    add('sk_crew_seat', 'Crew Seat', 'sk_seat_pad', 'seat', dict(SEAT), (['PL ', 'PLL', 'I I'], {'P': Pn, 'L': 'leather', 'I': 'iron_ingot'}), n=1, model='sk_crew_seat')
    add('sk_jump_seat', 'Jump Seat', 'sk_seat_pad', 'seat', dict(SEAT), (['PL', 'PL'], {'P': Pn, 'L': 'leather'}), n=2, model='sk_jump_seat')
    add('sk_stool', 'Bridge Stool', 'sk_seat_pad', 'seat', dict(MODEL, furniture='stool', seat=10, sound='metal', hardness=2), (['LLL', ' I ', ' I '], {'L': 'leather', 'I': 'iron_ingot'}), n=2, model='sk_stool')
    # Task 4: living and storage
    CONT = dict(MODEL, container=27, carry=True, sound='metal', hardness=3)
    # a bunk bed: two blocks long like a bed, its upper berth placed over it (sim/build.cpp), drawn as low-poly halves
    add('sk_bunk', 'Bunk Bed', 'sk_mattress', 'living', {'sound': 'metal', 'hardness': 2, 'lowpolyHead': 'bunk_head', 'lowpolyItem': 'bunk_item', 'bunkTop': 'sk_bunk_top'}, (['WWW', 'PPP', 'WWW'], {'W': 'white_wool', 'P': Pn}), n=1, base='white_bed')
    add('sk_cryo_pod', 'Cryo Pod', 'sk_frost', 'living', dict(MODEL, light=4, sound='glass', hardness=4), (['GGG', 'GKG', 'PPP'], {'G': 'hull_glass', 'K': 'circuit_board', 'P': Pn}), n=1, model='sk_cryo_pod')
    # (aboard the ship a kit locker opens the ship's hold, sim/ship_hold.h: one store for the whole ship, its slots by the modules)
    add('sk_kit_locker', 'Kit Locker', 'sk_locker_front', 'storage', dict(CONT, shipHold=True), (['PPP', 'PCP', 'PPP'], {'P': Pn, 'C': 'chest'}), n=1, model='sk_kit_locker')
    add('sk_cargo_crate', 'Cargo Crate', 'sk_crate_side', 'storage', dict(CONT), (['PDP', 'PCP', 'PPP'], {'P': Pn, 'D': 'orange_dye', 'C': 'chest'}), n=1, model='sk_cargo_crate')
    # more crates for stacks (DIRECTION_NOTES B7): a wooden one, and dyed cargo containers that give a hold its colour
    add('sk_wood_crate', 'Wooden Crate', 'sk_wood_crate', 'storage', dict(CONT, sound='wood'), (['WWW', 'WCW', 'WWW'], {'W': 'stick', 'C': 'chest'}), n=1, model='sk_cargo_crate')
    for col, dye in (('teal', 'cyan_dye'), ('red', 'red_dye'), ('ochre', 'yellow_dye')):
        add('sk_container_' + col, col.capitalize() + ' Container', 'sk_container_' + col, 'storage', dict(CONT), (['PDP', 'PCP', 'PPP'], {'P': Pn, 'D': dye, 'C': 'chest'}), n=1, model='sk_cargo_crate')
    add('sk_bulk_crate', 'Bulk Crate', 'sk_bulk_side', 'storage', dict(CONT, hardness=4), (['PPP', 'YCY', 'PPP'], {'P': Pn, 'Y': 'yellow_dye', 'C': 'chest'}), n=1, model='sk_cargo_crate')
    add('sk_galley_counter', 'Galley Counter', 'sk_galley_front', 'living', dict(MODEL, table=True, carry=True, sound='metal', hardness=3), (['III', 'PTP', 'PPP'], {'I': 'iron_ingot', 'T': 'crafting_table', 'P': Pn}), n=1, base='crafting_table', model='sk_galley_counter')
    add('sk_pallet_rack', 'Pallet Rack', 'sk_grating', 'storage', dict(MODEL, sound='metal', hardness=3), (['I I', 'GGG', 'I I'], {'I': 'iron_ingot', 'G': 'sk_grating'}), n=2, model='sk_pallet_rack')
    add('sk_tool_rack', 'Tool Rack', 'sk_pegboard', 'storage', dict(MODEL, sound='metal', hardness=2), (['ISI', 'PPP'], {'I': 'iron_ingot', 'S': 'stick', 'P': Pn}), n=1, model='sk_tool_rack')
    # Task 5: consoles and screens
    SCR = dict(MODEL, sound='metal', hardness=3)
    add('sk_helm_console', 'Helm Console', 'sk_screen_nav', 'console', dict(SCR, light=5), (['GGG', 'KLK', 'PPP'], {'G': 'glass_pane', 'K': 'circuit_board', 'L': 'logic_core', 'P': Pn}), glow=True, n=1, model='sk_helm_console', anim='sk_screen_nav')
    add('sk_desk_monitor', 'Desk Monitor', 'sk_screen_text', 'console', dict(SCR, light=4), (['PGP', 'PKP', ' I '], {'P': Pn, 'G': 'glass_pane', 'K': 'circuit_board', 'I': 'iron_ingot'}), glow=True, n=1, model='sk_desk_monitor', anim='sk_screen_text')
    add('sk_desk_keyboard', 'Desk Keyboard', 'sk_keys', 'console', dict(SCR, hardness=1), (['BBB', 'PPP'], {'B': 'stone_button', 'P': Pn}), n=1, model='sk_desk_keyboard')
    add('sk_wall_terminal', 'Wall Terminal', {'side': 'sk_hull_panel', 'top': 'sk_hull_panel', 'front': 'sk_terminal_front'}, 'console', dict(SCR, light=4, shipScreen='log'), (['PGP', 'PKP', 'PPP'], {'P': Pn, 'G': 'glass_pane', 'K': 'circuit_board'}), glow=True, n=2, anim='sk_terminal_front', model='sk_wall_terminal')
    add('sk_status_screen', 'Status Screen', {'side': 'sk_hull_panel', 'top': 'sk_hull_panel', 'front': 'sk_status_front'}, 'console', dict(SCR, light=4, shipScreen='status'), (['PGP', 'PRP'], {'P': Pn, 'G': 'glass_pane', 'R': 'redstone'}), glow=True, n=2, model='sk_status_kiosk')
    add('sk_power_board', 'Power Board', {'side': 'sk_hull_panel', 'top': 'sk_hull_panel', 'front': 'sk_power_front'}, 'console', {'light': 4, 'shipScreen': 'power'}, (['PGP', 'PWP'], {'P': Pn, 'G': 'glass_pane', 'W': 'copper_wire'}), glow=True, n=2)
    add('sk_holo_panel', 'Holo Panel', 'sk_trim_azure', 'console', dict(SCR, light=4, holo='panel'), (['DGD', 'PKP'], {'D': 'light_blue_dye', 'G': 'glass_pane', 'K': 'circuit_board', 'P': Pn}), n=2, model='sk_holo_panel')
    # big holo displays standing over the consoles (src/assets/prop_computers.cpp): the world below scanned, the ship's systems
    add('sk_holo_scan', 'Scan Display', 'sk_trim_azure', 'console', dict(SCR, light=7), (['GGG', 'DKD', 'PPP'], {'G': 'glass_pane', 'D': 'light_blue_dye', 'K': 'circuit_board', 'P': Pn}), glow=True, n=1, model='sk_holo_box')
    add('sk_holo_ship', 'Systems Display', 'sk_trim_azure', 'console', dict(SCR, light=7), (['GGG', 'DKD', 'PPP'], {'G': 'glass_pane', 'D': 'purple_dye', 'K': 'circuit_board', 'P': Pn}), glow=True, n=1, model='sk_holo_box')
    add('sk_star_table', 'Star Table', 'sk_trim_azure', 'console', dict(SCR, light=5, holo='globe'), (['DGD', 'KCK', 'PPP'], {'D': 'light_blue_dye', 'G': 'glass_pane', 'K': 'circuit_board', 'C': 'star_chart', 'P': Pn}), n=1, model='sk_star_table')
    # the clutter of a lived-in ship, set on crates and counters (each rests on what's under it)
    CLUT = dict(MODEL, solid=False, sound='metal', hardness=0.5)
    add('sk_clutter_mugs', 'Mugs', 'sk_container_teal', 'living', dict(CLUT), (['C C'], {'C': 'clay_ball'}), n=1, model='sk_clutter')
    add('sk_clutter_datapad', 'Datapad', 'sk_skin_dark', 'living', dict(CLUT), (['G', 'K'], {'G': 'glass_pane', 'K': 'circuit_board'}), n=1, model='sk_clutter')
    add('sk_clutter_tools', 'Toolbox', 'sk_container_red', 'storage', dict(CLUT), (['I I', 'III'], {'I': 'iron_nugget'}), n=1, model='sk_clutter')
    add('sk_clutter_cables', 'Cable Coil', 'sk_skin_twill', 'storage', dict(CLUT), (['WWW', 'W W', 'WWW'], {'W': 'copper_wire'}), n=1, model='sk_clutter')
    # the drive core's courses (a wall of machinery: the manifold, the coil, the cable trays) and a mended panel
    FULL = dict(MODEL, lightAtt=15, sound='metal', hardness=4, hull=True)   # (light-tight but not opaque: the frame round it is drawn, no gap to the void)
    add('sk_drive_base', 'Drive Manifold', 'sk_panel_pipes', 'machine', dict(FULL), (['PIP', 'III', 'PIP'], {'P': Pn, 'I': 'iron_ingot'}), n=1, model='sk_full_cell')
    add('sk_drive_coil', 'Drive Coil Housing', 'sk_server_wall', 'machine', dict(FULL, light=6), (['PCP', 'CKC', 'PCP'], {'P': Pn, 'C': 'copper_wire', 'K': 'circuit_board'}), glow=True, n=1, model='sk_full_cell')
    add('sk_drive_cap', 'Cable Trays', 'sk_panel_cables', 'machine', dict(FULL), (['PWP', 'WWW', 'PWP'], {'P': Pn, 'W': 'copper_wire'}), n=1, model='sk_full_cell')
    add('sk_mended_panel', 'Mended Panel', 'sk_console_wall', 'machine', dict(FULL, light=2), (['PKP', 'PGP', 'PPP'], {'P': Pn, 'K': 'circuit_board', 'G': 'glass_pane'}), glow=True, n=1, model='sk_full_cell')
    # Task 6: the exterior
    EXT = dict(MODEL, sound='metal', hardness=4, hull=True)
    add('sk_drive_nozzle', 'Drive Nozzle', 'sk_engine_glow', 'exterior', dict(EXT, light=10), (['PIP', 'I I', 'PIP'], {'P': Pn, 'I': 'iron_ingot'}), glow=True, n=1, model='sk_drive_nozzle')
    add('sk_trim_jet', 'Trim Jet', 'sk_trim_azure', 'exterior', dict(EXT, light=3), (['IPI'], {'I': 'iron_ingot', 'P': Pn}), glow=True, n=2, model='sk_trim_jet')
    add('sk_sensor_mast', 'Sensor Mast', 'sk_metal_light', 'exterior', dict(EXT), (['R', 'I', 'P'], {'R': 'redstone_torch', 'I': 'iron_ingot', 'P': Pn}), n=1, model='sk_sensor_mast')
    add('sk_greeble_a', 'Hull Vent Panel', 'sk_greeble_a', 'hull', recipe=(['LL', 'LI'], {'L': 'sk_light_hull', 'I': 'iron_ingot'}), n=3)
    add('sk_greeble_b', 'Hull Conduit Panel', 'sk_greeble_b', 'hull', recipe=(['LL', 'IL'], {'L': 'sk_light_hull', 'I': 'iron_ingot'}), n=3)
    add('sk_landing_leg', 'Landing Leg', 'sk_metal_light', 'exterior', dict(EXT), (['IPI', ' I ', 'PPP'], {'I': 'iron_ingot', 'P': Pn}), n=1, model='sk_landing_leg')
    return D

VARIANTS = {'sk_hull_panel': [['sk_hull_panel', 3], ['sk_hull_panel_b', 5], ['sk_hull_panel_c', 1], ['sk_hull_panel_d', 1]],
            'sk_light_hull': [['sk_light_hull', 3], ['sk_light_hull_b', 1]]}

def pictures():   # every block picture the kit paints, for tools/port/space_faces.py (the repainted older ones are already tiles)
    return [k for k in _painted() if k.startswith('sk_')]

def item_pictures():   # the pictures that are items' own (a door in a slot), for tools/port/space_faces.py
    _painted(); return list(_cache['items'])

def uppers():   # block -> its upper half's picture (doors), for tools/port/space_faces.py
    return {p['key']: p['upper'] for p in pieces() if p['upper']}

def blocks():   # every kit block, for tools/port/space_faces.py
    return [p['key'] for p in pieces()] + ['sk_bunk_top', 'sk_ceiling_light_off', 'sk_emergency_beacon_off']

_cache = {}
def _painted():
    if 'out' not in _cache:
        out, glow = paint_walls()
        o2, items, g2 = paint_fittings()
        out.update(o2); glow.update(g2)
        out.update(SKP.all_pictures())
        out.update(SHP.all_pictures())
        _cache['out'], _cache['glow'], _cache['items'] = out, glow, items
    return _cache['out']

def main(d):
    d = pathlib.Path(d)
    out = _painted(); glow = _cache['glow']
    pdir = d / 'textures' / 'block'; pdir.mkdir(parents=True, exist_ok=True)
    for k, im in out.items(): im.save(pdir / (k + '.png'))
    idir = d / 'textures' / 'item'; idir.mkdir(parents=True, exist_ok=True)
    for k, im in _cache['items'].items(): im.save(idir / (k + '.png'))
    for name, boxes in M.models().items(): M.add_shape(d, name, boxes)
    write_anims(d)
    bj = json.loads((d / 'blocks.json').read_text()); items = json.loads((d / 'items.json').read_text())
    bkeys = {b['key']: b for b in bj['blocks'] if isinstance(b, dict)}
    def block(key, base_key, upd):
        b = dict(bkeys[base_key]); b.update(upd); b['key'] = key
        for k in ('family', 'base', 'f6', 'furnace', 'carry', 'name'): b.pop(k, None)
        b['name'] = upd['name']
        if key in bkeys: b['id'] = bkeys[key]['id']; bj['blocks'][b['id']] = b
        else:
            b['id'] = len(bj['blocks']); bj['blocks'].append(b)
            while len(bj['faces']) < b['id']: bj['faces'].append([0] * 6)
            bj['faces'].append(list(bj['faces'][bkeys[base_key]['id']]))
        bkeys[key] = b
        items[key] = {'key': key, 'name': upd['name'], 'maxStack': 64, 'icon': 'block:' + key, 'block': key}
    rj = json.loads((d / 'recipes.json').read_text()); rs = rj['recipes']
    rs[:] = [r for r in rs if not (isinstance(r, dict) and r.get('shipKit'))]
    idx = max(r.get('idx', 0) for r in rs if isinstance(r, dict)) + 1
    manifest = []
    for p in pieces():
        upd = dict(METAL, name=p['name'], tex=p['tex'], drop=p['key']); upd.update(p['props'])
        if p['model']: upd['shape'] = p['model']
        if p['upper']: upd['texUpper'] = p['upper']
        if p['icon']: upd['itemIcon'] = p['icon']
        block(p['key'], p['base'], upd)
        if p['icon']: items[p['key']]['icon'] = p['icon']
        shape, key = p['recipe']
        r = {'out': p['key'], 'n': p['n'], 'shape': shape, 'key': key, 'h': len(shape), 'w': max(len(x) for x in shape), 'idx': idx, 'shipKit': True, 'group': 'building'}
        idx += 1; rs.append(r)
        if p['anim']: manifest_extra = {'anim': p['anim']}
        else: manifest_extra = {}
        manifest.append(dict(manifest_extra, **{'key': p['key'], 'group': p['group'], 'glow': p['glow'], 'model': p['model'], 'container': p['props'].get('container', 0),
                         'seat': p['props'].get('seat', 0), 'helm': bool(p['props'].get('helm')),
                         'seals': p['group'] in ('wall', 'hull', 'floor', 'glass', 'door'), 'turns': bool(p['props'].get('axisBlock'))}))
    # the bunk bed's upper berth: placed and broken with the bunk (sim/build.cpp), no item of its own, the bunk its drop
    block('sk_bunk_top', 'white_bed', dict(METAL, name='Bunk Bed', tex='sk_mattress', drop='sk_bunk', sound='metal', hardness=2, bunkBase='sk_bunk', lowpolyHead='bunk_top_head'))
    items.pop('sk_bunk_top', None)
    # the dark segment of a trough and the beacon out: a ship's lamps and emergency lights while they're off (sim/ship.cpp),
    # no items of their own (each drops the lit one)
    block('sk_ceiling_light_off', 'sk_ceiling_light', dict(METAL, name='Ceiling Light Panel', tex='sk_ceiling_light', drop='sk_ceiling_light', light=0, skinLamp=True))
    block('sk_emergency_beacon_off', 'sk_emergency_beacon', dict(METAL, render=6, opaque=False, facingModel=True, lightAtt=0, name='Emergency Beacon', tex='sk_beacon_red', drop='sk_emergency_beacon', light=0, shape='sk_emergency_beacon'))
    for k in ('sk_ceiling_light_off', 'sk_emergency_beacon_off'):
        items.pop(k, None); bkeys[k].pop('lightColor', None)
    # what's under a module drawn as one mesh inside and out (src/gen/module_shape.h, the template op "shape"): never drawn,
    # solid, sealed and fixed (the mesh is the module; it's changed by changing modules): the deck you build on and the
    # walls' collision, light-tight; and the cells under its glass, the daylight let in. To the rooms' skin they close a
    # room and are dressed by their module (skinSolid). No items of their own.
    CELL = dict(METAL, render=0, hardness=-1, mech='none', skinSolid=True, tex='sk_hull_panel')
    block('sk_hull_cell', 'sk_frame', dict(CELL, name='Hull Cell', opaque=True, lightAtt=15))
    block('sk_glass_cell', 'sk_canopy', dict(CELL, name='Hull Glass Cell', opaque=False, lightAtt=1, sound='glass', tex='sk_framed_glass'))
    for k in ('sk_hull_cell', 'sk_glass_cell'):
        items.pop(k, None)
        for x in ('skin', 'skinFamily', 'itemIcon', 'color', 'drop', 'tool', 'tier'): bkeys[k].pop(x, None)
    # the ship computer's blocks drawn as props, not cubes (their own patch makes them; this runs after it)
    for key, shape in PROP_BLOCKS.items():
        if key in bkeys:
            bkeys[key].update(dict(render=6, opaque=False, lightAtt=0, shape=shape)); bkeys[key].pop('shapeKind', None)
            if not bkeys[key].get('facing6'): bkeys[key]['facingModel'] = True
    for key, shape in SOLID_PROPS.items():
        if key in bkeys:
            bkeys[key].update(dict(render=6, opaque=False, lightAtt=15, shape=shape, skinSolid=True))   # (light-tight, but the frame faces round it still drawn)
            if not bkeys[key].get('facing6'): bkeys[key]['facingModel'] = True   # (a six-way machine keeps its own facing: its prop turns to it)
    bkeys['nav_table']['holo'] = 'globe'   # (the system's globe turning over it: render/holo_layer.cpp)
    rp = d / 'space' / 'repairs.json'
    if rp.exists():   # a mended panel becomes a kit piece
        rj2 = json.loads(rp.read_text())
        for r in rj2.get('repairs', []):
            if r.get('key') in REPAIR_FIXED: r['fixed'] = REPAIR_FIXED[r['key']]
        rp.write_text(json.dumps(rj2, indent=1, ensure_ascii=False) + '\n')
    for key in RESTS:
        if key in bkeys: bkeys[key]['restsOn'] = True
    for k in ('sk_bunk', 'sk_bunk_top'):
        for x in ('itemIcon', 'color', 'hull'): bkeys[k].pop(x, None)
    for key, prop in PROPS.items():
   # (drawn as low-poly props: src/assets/prop_lowpoly.cpp; their boxes stay for collision)
        if key in bkeys: bkeys[key]['lowpoly'] = prop
    for key, (lvl, col) in LIGHTS.items():   # (the light each fitting gives, and its colour: world/light_color.cpp)
        if key in bkeys: bkeys[key]['light'] = lvl; bkeys[key]['lightColor'] = col
    for key in SKIN_LAMPS:
        if key in bkeys: bkeys[key]['skinLamp'] = True
    for key, tex in RESTYLE.items():   # (the machines' new pictures; space_faces sets their faces and six-way faces)
        if key in bkeys: bkeys[key]['tex'] = tex
    (d / 'space').mkdir(exist_ok=True)

    (d / 'space' / 'ship_kit.json').write_text(json.dumps({'_comment': 'The ship block kit (tools/port/ship_kit.py): every piece and what it must have; tools/test_ship_kit.cpp checks it.', 'pieces': manifest}, indent=1))
    (d / 'space' / 'ship_glow.json').write_text(json.dumps({'_comment': 'Pictures whose pixels of these colours glow (within 24 of the colour), with how brightly (assets/tileset.cpp).',
                                                            'tiles': {k: [[h, a] for h, a in v] for k, v in glow.items()}}, indent=1))
    vp = d / 'tile_variants.json'
    vj = json.loads(vp.read_text()) if vp.exists() else {'_comment': 'Pictures with several looks, one picked per block by where it stands (assets/pack_models.cpp); [picture, weight].'}
    vj.update(VARIANTS); vp.write_text(json.dumps(vj, indent=1))
    (d / 'blocks.json').write_text(json.dumps(bj, separators=(',', ':'), ensure_ascii=False))
    (d / 'recipes.json').write_text(json.dumps(rj, separators=(',', ':'), ensure_ascii=False))
    (d / 'items.json').write_text(json.dumps(items, separators=(',', ':'), ensure_ascii=False))
    print('ship_kit: %d pieces, %d pictures' % (len(manifest), len(out)))

if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
