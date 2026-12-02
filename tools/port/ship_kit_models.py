#!/usr/bin/env python3
"""tools/port/ship_kit_models.py — the ship block kit's box models (data/shapes.json "shapes": boxes in 1/16 block, each
face drawn with a kit picture). Low-poly: 6 to 20 boxes a piece. A piece's boxes are drawn with its back toward +z (the
wall it hangs on) and mirrored to the game's furniture way round (a chair's back is at -z) when written, so a lamp placed
by a player looking at a wall goes on that wall, as a chair placed facing away sits with its back to them.
Placed by code (gen/ship_designs.cpp), the meta that puts a piece's back against a wall (world/shapes.cpp rotBox):
wall toward -z: 0, toward +x: 1, toward +z: 2, toward -x: 3. Used by
tools/port/ship_kit.py."""
import json

def box(x0, y0, z0, x1, y1, z1, side, end=None):
    return {'b': [x0, y0, z0, x1, y1, z1], 'side': side, 'end': end or side}

def add_shape(d, name, boxes):
    """Writes (or replaces) one model in data/shapes.json; idempotent."""
    p = d / 'shapes.json'
    j = json.loads(p.read_text())
    j['shapes'][name] = boxes
    p.write_text(json.dumps(j, indent=1))   # (the file's own layout, so a diff shows only the models)

DARK, LIGHT, PANEL = 'sk_metal_dark', 'sk_metal_light', 'sk_hull_panel'

def models():
    """name -> boxes, for every kit model."""
    M = {}
    # the canopy bay's anchor: the dash under its centre pane, a whole block (the bay itself is a low-poly model)
    M['sk_canopy_bay'] = [box(0, 0, 0, 16, 16, 16, DARK)]
    # a caged lamp: a back plate on the wall, the lamp, four corner bars and a cross over its face
    M['sk_wall_lamp'] = [box(4, 4, 14, 12, 12, 16, DARK), box(5, 5, 10, 11, 11, 14, 'sk_lamp_glow'),
                         box(4.5, 4.5, 9.5, 5.5, 5.5, 14, LIGHT), box(10.5, 4.5, 9.5, 11.5, 5.5, 14, LIGHT),
                         box(4.5, 10.5, 9.5, 5.5, 11.5, 14, LIGHT), box(10.5, 10.5, 9.5, 11.5, 11.5, 14, LIGHT),
                         box(4.5, 7.5, 9.5, 11.5, 8.5, 10.5, LIGHT), box(7.5, 4.5, 9.5, 8.5, 11.5, 10.5, LIGHT)]
    # an emergency beacon: a plate high on the wall, a red dome, a grille band across it
    M['sk_emergency_beacon'] = [box(5, 9, 14, 11, 15, 16, DARK), box(6, 10, 11, 10, 14, 14, 'sk_beacon_red'),
                                box(5.5, 11.5, 10.5, 10.5, 12.5, 14, LIGHT), box(7, 14, 12, 9, 15, 14, LIGHT)]
    # nav lights: a squat base and a bulb, for the hull's top and its wingtips
    for c in ('red', 'green'):
        M['sk_nav_light_' + c] = [box(5, 0, 5, 11, 2, 11, DARK), box(6, 2, 6, 10, 5, 10, 'sk_nav_' + c),
                                  box(7, 5, 7, 9, 6, 9, LIGHT)]
    # a rib: a frame column standing against the wall, with a foot, a head and a fin, so corridors get their rhythm
    M['sk_rib'] = [box(4, 0, 10, 12, 2, 16, DARK), box(5, 2, 11, 11, 14, 16, PANEL), box(4, 14, 10, 12, 16, 16, DARK),
                   box(7, 2, 9, 9, 14, 11, LIGHT)]
    # seats (Task 3), the back against +z like the rest
    PAD, TA, TZ = 'sk_seat_pad', 'sk_trim_amber', 'sk_trim_azure'
    # the captain's seat: a pedestal, a padded pan and a high back with a headrest, armrests with the flight stick on the
    # right and the throttle on the left, azure trim down the back's sides
    M['sk_captain_seat'] = [box(4, 0, 4, 12, 1, 12, DARK), box(6.5, 1, 6.5, 9.5, 4, 9.5, LIGHT), box(2, 4, 2, 14, 7, 14, PAD),
                            box(2, 7, 12, 14, 15, 14.5, PAD), box(4, 14, 11.5, 12, 16, 14, DARK),
                            box(0.5, 7, 3, 2.5, 10, 13, DARK), box(13.5, 7, 3, 15.5, 10, 13, DARK),
                            box(14, 10, 4, 15, 13, 5, LIGHT), box(13.8, 13, 3.8, 15.2, 14, 5.2, 'sk_beacon_red'),
                            box(1, 10, 4, 2, 11.5, 6, LIGHT), box(0.8, 11.5, 4.5, 2.2, 12.5, 5.5, TA),
                            box(1.8, 8, 12, 2, 15, 14, TZ), box(14, 8, 12, 14.2, 15, 14, TZ)]
    # a crew seat: a lower back, plain armrests, one line of trim
    M['sk_crew_seat'] = [box(3, 0, 3, 13, 1, 13, DARK), box(7, 1, 7, 9, 4, 9, LIGHT), box(3, 4, 3, 13, 7, 13, PAD),
                         box(3, 7, 12, 13, 14, 14, PAD), box(2, 7, 4, 3, 9, 12, DARK), box(13, 7, 4, 14, 9, 12, DARK),
                         box(3, 13.5, 11.8, 13, 14, 12, TZ)]
    # a jump seat: a plate on the wall, the pan folded down on two hinges, two amber harness straps
    M['sk_jump_seat'] = [box(2, 4, 14, 14, 14, 16, DARK), box(3, 6, 8, 13, 7, 14, PAD), box(2, 6, 13, 3, 7, 14, LIGHT),
                         box(13, 6, 13, 14, 7, 14, LIGHT), box(5, 7, 13.5, 6, 13, 14, TA), box(10, 7, 13.5, 11, 13, 14, TA)]
    # a bridge stool: a foot, a post, a round-ish pad
    M['sk_stool'] = [box(5, 0, 5, 11, 1, 11, DARK), box(7, 1, 7, 9, 8, 9, LIGHT), box(4, 8, 4, 12, 10, 12, PAD),
                     box(5, 10, 5, 11, 10.5, 11, PAD)]
    # living and storage (Task 4)
    CAP, CRATE = 'sk_crate_cap', 'sk_crate_side'
    # a bunk: a berth on four posts (two stacked make a bunk pair), a frame, a mattress and a pillow at the head, a reading
    # lamp on the wall end
    M['sk_bunk'] = [box(0, 0, 0, 1.5, 16, 1.5, LIGHT), box(14.5, 0, 0, 16, 16, 1.5, LIGHT), box(0, 0, 14.5, 1.5, 16, 16, LIGHT),
                    box(14.5, 0, 14.5, 16, 16, 16, LIGHT), box(0.5, 5, 0.5, 15.5, 6, 15.5, DARK), box(1, 6, 1, 15, 8.5, 15, 'sk_mattress'),
                    box(3, 8.5, 11, 13, 10, 14.5, 'sk_frost'), box(0.5, 6, 0.5, 15.5, 7.5, 1, DARK), box(6, 12, 15, 10, 13, 16, 'sk_lamp_glow')]
    # a cryo pod: a dark base, a frosted body inside a glass lid, a cap, azure lights down its sides
    M['sk_cryo_pod'] = [box(1, 0, 1, 15, 2, 15, DARK), box(2, 2, 6, 14, 14, 15, DARK), box(3, 2, 3, 13, 14, 9, 'sk_frost'),
                        box(2, 2, 2, 14, 14, 6, 'sk_framed_glass'), box(2, 14, 2, 14, 16, 15, LIGHT),
                        box(1.5, 3, 2, 2, 13, 3, 'sk_trim_azure'), box(14, 3, 2, 14.5, 13, 3, 'sk_trim_azure')]
    # a kit locker: a tall cabinet against the wall, its two doors on the front
    M['sk_kit_locker'] = [box(1, 0, 4, 15, 16, 16, DARK), box(1.5, 0.5, 3.5, 14.5, 15.5, 4, 'sk_locker_front'), box(1, 15, 3.5, 15, 16, 4, LIGHT)]
    # a cargo crate: the box, its orange corner posts, a dark lid
    M['sk_cargo_crate'] = [box(1, 0, 1, 15, 13, 15, CRATE), box(0.5, 0, 0.5, 3, 13, 3, CAP), box(13, 0, 0.5, 15.5, 13, 3, CAP),
                           box(0.5, 0, 13, 3, 13, 15.5, CAP), box(13, 0, 13, 15.5, 13, 15.5, CAP), box(1, 13, 1, 15, 14, 15, DARK)]
    # a galley counter: a steel worktop over a cabinet, a sink and a glowing hot plate on top
    M['sk_galley_counter'] = [box(0.5, 0, 1, 15.5, 12, 16, DARK), box(1, 1, 0.5, 15, 11, 1, 'sk_galley_front'), box(0, 12, 0, 16, 14, 16, LIGHT),
                              box(3, 13.9, 4, 8, 14.1, 11, 'sk_sink'), box(10, 13.9, 5, 14, 14.2, 10, 'sk_trim_amber')]
    # a pallet rack: four uprights, two grated shelves, a crate on each
    M['sk_pallet_rack'] = [box(0, 0, 0, 1.5, 16, 1.5, CAP), box(14.5, 0, 0, 16, 16, 1.5, CAP), box(0, 0, 14.5, 1.5, 16, 16, CAP),
                           box(14.5, 0, 14.5, 16, 16, 16, CAP), box(0, 0.5, 0, 16, 1.5, 16, 'sk_grating'), box(0, 8, 0, 16, 9, 16, 'sk_grating'),
                           box(2, 1.5, 2, 8, 7, 8, CRATE), box(8, 9, 7, 14, 14, 13, CRATE)]
    # a tool rack: a pegboard on the wall with a wrench, a driver, a spanner and a cutter hung on it
    M['sk_tool_rack'] = [box(1, 2, 15, 15, 14, 16, 'sk_pegboard'), box(3, 6, 14.5, 4, 12, 15, LIGHT), box(2.5, 11, 14.5, 4.5, 12.5, 15, LIGHT),
                         box(6, 7, 14.5, 7, 13, 15, CAP), box(9, 5, 14.5, 10, 12, 15, LIGHT), box(12, 8, 14.5, 13, 13, 15, 'sk_beacon_red')]
    # consoles and screens (Task 5)
    # the helm console: a cabinet, a desk with a row of buttons, three screens standing at its back (radar, text, bars)
    M['sk_helm_console'] = [box(0, 0, 6, 16, 8, 16, DARK), box(0, 8, 0, 16, 9, 10, DARK), box(1, 9, 1, 15, 9.3, 4, 'sk_buttons'),
                            box(0.5, 9, 10, 15.5, 15.5, 12, DARK), box(1, 9.5, 9.6, 5.3, 15, 10, 'sk_screen_nav'),
                            box(5.85, 9.5, 9.6, 10.15, 15, 10, 'sk_screen_text'), box(10.7, 9.5, 9.6, 15, 15, 10, 'sk_screen_bars')]
    # a desk monitor: a foot, a neck, the olive case with its green screen, the tube's bulge behind
    M['sk_desk_monitor'] = [box(5, 0, 6, 11, 0.5, 11, DARK), box(7, 0.5, 8, 9, 3, 9.5, LIGHT), box(2, 3, 7, 14, 13, 12, 'sk_monitor_case'),
                            box(3, 4, 6.6, 13, 12, 7, 'sk_screen_text'), box(4, 4, 12, 12, 11, 14, 'sk_monitor_case')]
    M['sk_desk_keyboard'] = [box(1, 0, 4, 15, 1, 12, 'sk_monitor_case'), box(1.5, 1, 4.5, 14.5, 1.5, 11.5, 'sk_keys')]
    # a holo panel's projector: a bar on the wall low down with its emitter (render/holo_layer.cpp draws the sheet above it)
    M['sk_holo_panel'] = [box(2, 0.5, 14.5, 14, 2, 16, DARK), box(3, 2, 15, 13, 2.3, 15.8, 'sk_trim_azure')]
    # the star table: a pedestal, a round-ish top with an azure ring, the projector (the system's globe turns above it)
    M['sk_star_table'] = [box(3, 0, 3, 13, 6, 13, DARK), box(1, 6, 1, 15, 8, 15, DARK), box(2, 8, 2, 14, 8.3, 14, 'sk_trim_azure'),
                          box(6, 8, 6, 10, 9, 10, LIGHT)]
    # the exterior (Task 6), mounted on the hull behind them (+z)
    M['sk_drive_nozzle'] = [box(1, 1, 14, 15, 15, 16, DARK), box(2, 2, 6, 14, 14, 14, 'sk_nozzle_side'), box(3, 3, 5, 13, 4, 6, LIGHT),
                            box(3, 12, 5, 13, 13, 6, LIGHT), box(3, 4, 5, 4, 12, 6, LIGHT), box(12, 4, 5, 13, 12, 6, LIGHT),
                            box(4, 4, 5.5, 12, 12, 6, 'sk_engine_glow')]
    M['sk_trim_jet'] = [box(5, 5, 12, 11, 11, 16, DARK), box(6, 6, 10, 10, 10, 12, LIGHT), box(6.5, 6.5, 9.8, 9.5, 9.5, 10, 'sk_trim_azure')]
    M['sk_sensor_mast'] = [box(6, 0, 6, 10, 2, 10, DARK), box(7.25, 2, 7.25, 8.75, 14, 8.75, LIGHT), box(4, 9, 7, 12, 12, 8, LIGHT),
                           box(5, 10, 6, 11, 11, 7, DARK), box(7, 14, 7, 9, 16, 9, 'sk_nav_red')]
    M['sk_landing_leg'] = [box(2, 0, 2, 14, 1, 14, DARK), box(6.5, 1, 6.5, 9.5, 5, 9.5, 'sk_metal_light'), box(6, 5, 6, 10, 16, 10, LIGHT),
                           box(5.5, 7, 5.5, 10.5, 8, 10.5, 'sk_crate_cap')]
    # the computers and screens drawn as low-poly props (src/assets/prop_computers.cpp): their boxes for standing on, bumping
    # into and picking only
    M['sk_ship_computer'] = [box(0.5, 0, 1, 15.5, 13, 16, DARK)]
    M['sk_crt_monitor'] = [box(0, 0, 0, 16, 9, 16, DARK), box(3.5, 9, 5, 12.5, 16, 15, LIGHT)]
    M['sk_keyboard_stand'] = [box(6.5, 0, 6.5, 9.5, 10, 9.5, LIGHT), box(3, 10, 4, 13, 12.5, 12, DARK)]
    M['sk_status_kiosk'] = [box(3.5, 0, 4, 12.5, 16, 13, DARK)]
    M['sk_wall_terminal'] = [box(1.5, 0, 5, 14.5, 9.5, 16, DARK), box(2.5, 9.5, 12, 13.5, 16, 16, DARK)]
    M['sk_hanging_lamp'] = [box(6, 4, 6, 10, 16, 10, DARK)]
    M['sk_clutter'] = [box(3, 0, 3, 13, 3, 13, DARK)]
    M['sk_full_cell'] = [box(0, 0, 0, 16, 16, 16, DARK)]   # (a prop that fills its cell: a burnt panel, a breaker, a tank, the drive core)
    M['sk_fabricator_box'] = [box(0.5, 0, 0.5, 15.5, 9.5, 15.5, DARK)]
    M['sk_life_support_box'] = [box(0.5, 0, 1.5, 15.5, 15.5, 15.5, DARK)]
    M['sk_nav_table_box'] = [box(1, 0, 1, 15, 8.5, 15, DARK)]
    M['sk_holo_box'] = [box(3, 0, 3.5, 13, 8, 12.5, DARK)]
    for boxes in M.values():   # back to -z, as the furniture's models are
        for b in boxes: z0, z1 = b['b'][2], b['b'][5]; b['b'][2], b['b'][5] = 16 - z1, 16 - z0
    return M
