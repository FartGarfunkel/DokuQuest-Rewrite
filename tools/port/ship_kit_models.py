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
    for boxes in M.values():   # back to -z, as the furniture's models are
        for b in boxes: z0, z1 = b['b'][2], b['b'][5]; b['b'][2], b['b'][5] = 16 - z1, 16 - z0
    return M
