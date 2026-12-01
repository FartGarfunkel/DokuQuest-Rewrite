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
    for boxes in M.values():   # back to -z, as the furniture's models are
        for b in boxes: z0, z1 = b['b'][2], b['b'][5]; b['b'][2], b['b'][5] = 16 - z1, 16 - z0
    return M
