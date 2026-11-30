# barrel.py MODELS_DIR — our own barrel: sixteen staves bellied out at the middle (each half leaned and turned round to
# its place: "rotation" with "then", assets/pack_models.h), three iron hoops, its bottom and its top board, the boards in
# the barrel's own pictures ("dq:barrel_side", "dq:barrel_top", "dq:barrel_bottom": assets/local_models.cpp paints each
# barrel's). The hands-on barrel's places kept (sim/hands_chest.cpp, render/hands_chests.cpp): its top board hinged at the
# back of the top (y 13.5, z 16), the tray just under the rim.
# Writes barrel.json (open: no top), barrel_full.json (shut), barrel_lid.json (the top board in the lid's own frame, the
# chest lid's: hinge at y 10, z 12, as render/hands_chests.cpp lidPose swings a barrel's).
#   python3 tools/models/barrel.py data/local_models/hands/models
import json, math, os, sys
D = sys.argv[1]
TEX = {"s": "dq:barrel_side", "t": "dq:barrel_top", "u": "dq:barrel_bottom", "i": "anvil"}
R_END, R_MID, T = 6.3, 7.5, 1.0     # the staves' outer radius at the ends and the belly; their thickness
N = 16

def box(x0, y0, z0, x1, y1, z1, t, rot=None):
    clip = lambda v: max(0.0, min(16.0, v))
    def uv(a0, b0, a1, b1): return [clip(a0), clip(16 - b1), clip(a1), clip(16 - b0)]
    f = {"north": {"uv": uv(x0, y0, x1, y1), "texture": t}, "south": {"uv": uv(x0, y0, x1, y1), "texture": t},
         "east": {"uv": uv(z0, y0, z1, y1), "texture": t}, "west": {"uv": uv(z0, y0, z1, y1), "texture": t},
         "up": {"uv": [clip(x0), clip(z0), clip(x1), clip(z1)], "texture": t},
         "down": {"uv": [clip(x0), clip(z0), clip(x1), clip(z1)], "texture": t}}
    e = {"from": [round(x0, 3), round(y0, 3), round(z0, 3)], "to": [round(x1, 3), round(y1, 3), round(z1, 3)], "faces": f}
    if rot: e["rotation"] = rot
    return e

def stave_half(theta, upper):
    # a stave's half from its end (radius R_END) to the belly (R_MID) 8 px along, leaned by phi: the box put where that
    # lean about the barrel's axis brings its end's outer edge to its place (then turned round to theta)
    phi = math.atan((R_MID - R_END) / 8.0)
    L = 8.0 / math.cos(phi) + 0.05
    w = 2 * math.pi * R_MID / N + 0.15
    if not upper:   # from the bottom out: leaned outward
        y0, zc, ang, oy = R_END * math.sin(phi), R_END * math.cos(phi), math.degrees(phi), 0
    else:           # from the belly in: leaned inward
        y0, zc, ang, oy = 8 - R_MID * math.sin(phi), R_MID * math.cos(phi), -math.degrees(phi), 8
    return box(8 - w / 2, y0, 8 + zc - T, 8 + w / 2, y0 + L, 8 + zc, "#s",
               {"angle": round(ang, 3), "axis": "x", "origin": [8, oy, 8], "then": {"axis": "y", "angle": theta}})

def hoop(yc, r):   # an iron hoop: sixteen short bands round it, a hair proud of the staves
    w = 2 * math.pi * (r + 0.2) / N + 0.25
    return [box(8 - w / 2, yc - 0.5, 8 + r - 0.15, 8 + w / 2, yc + 0.5, 8 + r + 0.25, "#i",
                {"angle": 0, "axis": "x", "origin": [8, 0, 8], "then": {"axis": "y", "angle": k * 360.0 / N + 11.25}}) for k in range(N)]

def radius_at(y):   # the staves' outer radius at a height (straight from the ends to the belly)
    return R_END + (R_MID - R_END) * (1 - abs(y - 8) / 8.0)

def disc(y0, y1, r, t):   # a round board: an octagon of two crossed boxes
    a, b = r, r * 0.42
    return [box(8 - a, y0, 8 - b, 8 + a, y1, 8 + b, t), box(8 - b, y0, 8 - a, 8 + b, y1, 8 + a, t),
            box(8 - a * 0.72, y0, 8 - a * 0.72, 8 + a * 0.72, y1, 8 + a * 0.72, t)]

def body():
    out = []
    for k in range(N):
        th = k * 360.0 / N
        out += [stave_half(th, False), stave_half(th, True)]
    for yc in (2.2, 8.0, 13.8):
        out += hoop(yc, radius_at(yc))
    out += disc(0.4, 1.4, R_END - 0.6, "#u")   # its bottom, set in a little from the ends of the staves
    return out

TOP = (14.6, 15.4)   # the top board's height, set into the staves' rim

def top_board(dy=0.0, dz=0.0):
    return [dict(e, **{"from": [e["from"][0], e["from"][1] + dy, e["from"][2] + dz], "to": [e["to"][0], e["to"][1] + dy, e["to"][2] + dz]})
            for e in disc(TOP[0], TOP[1], R_END - 0.7, "#t")]

def write(name, els):
    json.dump({"textures": dict(TEX, particle="#s"), "elements": els}, open(os.path.join(D, name + ".json"), "w"))
    print(name, len(els), "boxes")

write("barrel", body())
write("barrel_full", body() + top_board())
# the top board in the lid's frame, hinged at its own back edge, its underside (y TOP[0], z 8 + its radius: sim/hands.h
# BARREL_HINGE_Y, BARREL_HINGE_Z), at the chest lid's hinge (y 10, z 12)
write("barrel_lid", top_board(dy=10 - TOP[0], dz=12 - (8 + R_END - 0.7)))
