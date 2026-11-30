# kiln.py MODEL.json furnace|blast|smoker — our own furnace models (the station model files keep only our boxes and our
# own tiles), built of layers of eight-sided rings (two crossed boxes) with real openings where the hands-on furnace puts
# its things (render/hands_furnaces.cpp, sim/furnace_grid.h furnaceGridSpot):
#   furnace: a stone kiln, a round drum with a dome over it: the fuel hatch (x 4..12, y 1..4) and the cooking shelf (x 3..13,
#            y 9..12; its grid two rows deep, 3.2 and 7.2 in), both 12 deep, in the front (z 0)
#   blast:   a taller brick kiln with a hollow chimney: the fuel hatch (x 4..12, y 3..9) 12 deep; the crucible floor at y 14
#            inside the chimney (the ore at x 6.5..9.5, z 8.5..11.5); a spout lip at the front (y 11..12) the mould sits on
#   smoker:  a smokehouse: a stone firebox (its hatch x 4..12, y 1..4) under a wooden smoke chamber, open in front over an
#            iron rack (x 3..13, y 9, 1..12 deep: the same grid as the furnace's shelf), a pitched roof and a vent
#   python3 tools/models/kiln.py data/local_models/hands/models/furnace.json furnace   (blast_furnace.json blast, smoker.json smoker)
import json, math, sys
p, kind = sys.argv[1], sys.argv[2]
d = json.load(open(p))
TEX = {"furnace": {"k": "cobblestone", "t": "smooth_stone"},
       "blast": {"k": "bricks", "t": "smooth_stone"},
       "smoker": {"k": "cobblestone", "t": "smooth_stone", "w": "spruce_planks", "r": "dark_oak_planks", "l": "stripped_spruce_log", "i": "iron_block"}}[kind]
d["textures"] = dict(TEX, particle="#k")   # (only our own tiles: nothing of the model this file was before)
d.pop("format_version", None)
els = []
def box(x0, y0, z0, x1, y1, z1, side="#k", top="#t", rot=None):
    if x1 - x0 < 0.05 or z1 - z0 < 0.05 or y1 - y0 <= 0: return
    clip = lambda v: max(0.0, min(16.0, v))
    def uv(a0, b0, a1, b1):   # (heights over the block's top wrap round the picture again)
        v1 = 16 - (b0 % 16); return [clip(a0), clip(v1 - (b1 - b0)), clip(a1), clip(v1)]
    f = {
        "north": {"uv": uv(x0, y0, x1, y1), "texture": side}, "south": {"uv": uv(x0, y0, x1, y1), "texture": side},
        "east": {"uv": uv(z0, y0, z1, y1), "texture": side}, "west": {"uv": uv(z0, y0, z1, y1), "texture": side},
        "up": {"uv": [clip(x0), clip(z0), clip(x1), clip(z1)], "texture": top},
        "down": {"uv": [clip(x0), clip(z0), clip(x1), clip(z1)], "texture": top},
    }
    e = {"from": [round(x0, 3), y0, round(z0, 3)], "to": [round(x1, 3), y1, round(z1, 3)],
         "rotation": rot or {"angle": 0, "axis": "y", "origin": [8, 0, 8]}, "faces": f}
    els.append(e)
def ring(r, y0, y1, hole=None, cx=8.0, cz=8.0, side="#k", top="#t"):   # a solid eight-sided layer; hole = (x0, x1, back) cut from the front
    for (hx, hz) in ((r, r * 0.62), (r * 0.62, r)):
        x0, x1, z0, z1 = cx - hx, cx + hx, cz - hz, cz + hz
        if hole and x0 < hole[1] and x1 > hole[0] and z0 < hole[2]:
            box(x0, y0, z0, hole[0], y1, z1, side, top); box(hole[1], y0, z0, x1, y1, z1, side, top); box(hole[0], y0, hole[2], hole[1], y1, z1, side, top)
        else:
            box(x0, y0, z0, x1, y1, z1, side, top)
def stack(r, t, y0, y1, cx, cz):   # a hollow square chimney with walls t thick, half-width r
    box(cx - r, y0, cz - r, cx + r, y1, cz - r + t); box(cx - r, y0, cz + r - t, cx + r, y1, cz + r)
    box(cx - r, y0, cz - r + t, cx - r + t, y1, cz + r - t); box(cx + r - t, y0, cz - r + t, cx + r, y1, cz + r - t)
def layers(radius, openings, ytop):
    y = 0
    while y < ytop:
        r = radius(y)
        hole = next(((a, b, c) for (y0, y1, a, b, c) in openings if y0 <= y < y1), None)
        y2 = y + 1
        while y2 < ytop and abs(radius(y2) - r) < 0.01 and next(((a, b, c) for (q0, q1, a, b, c) in openings if q0 <= y2 < q1), None) == hole: y2 += 1
        ring(r, y, y2, hole)
        y = y2
if kind == "furnace":
    def radius(y):   # the drum to y 9, a dome over it up to 16
        if y < 9: return 7.6 - (0.4 if y == 0 else 0)
        t = (y + 0.5 - 9) / 7.5
        return max(1.5, 7.6 * math.sqrt(max(0.0, 1 - t * t)))
    layers(radius, [(1, 4, 4, 12, 12), (9, 12, 3, 13, 12)], 16)
elif kind == "blast":
    def radius(y):   # the drum to y 8, a shoulder rounding in to the chimney's foot by y 14
        if y < 8: return 7.6 - (0.4 if y == 0 else 0)
        t = (y + 0.5 - 8) / 7.0
        return max(5.2, 7.6 * math.sqrt(max(0.0, 1 - t * t)))
    layers(radius, [(3, 9, 4, 12, 12)], 14)
    box(6, 11, -2, 10, 12, 1)                                   # the spout's lip in front, the mould sits on it
    stack(5.0, 1.2, 14, 18, 8, 10); stack(4.5, 1.1, 18, 22, 8, 10); stack(4.0, 1.0, 22, 24, 8, 10)   # the chimney, narrowing
else:
    # the firebox: a low stone ring, chamfered, its hatch in front; a stone slab over it the chamber stands on
    for y0, y1, r in ((0, 1, 7.4), (1, 4, 7.6), (4, 5, 7.8)):
        ring(r, y0, y1, (4, 12, 12) if y0 >= 1 and y1 <= 4 else None)
    box(4, 4, 0.6, 12, 5, 1.6)                                  # a lintel over the hatch
    W, R, L, I = "#w", "#r", "#l", "#i"
    # the smoke chamber: corner posts of log, plank walls at the back and sides, a board under the opening and one over it,
    # stepped gables front and back under the roof
    for (x0, z0) in ((1.5, 1), (12.5, 1), (1.5, 13), (12.5, 13)):
        box(x0, 5, z0, x0 + 2, 14, z0 + 2, L, L)
    box(2, 5, 14, 14, 14, 14.8, W, W)                            # the back wall
    box(1.8, 5, 3, 2.6, 14, 13, W, W); box(13.4, 5, 3, 14.2, 14, 13, W, W)   # the sides
    box(3.5, 5, 1.2, 12.5, 8.5, 2, W, W)                         # the board under the opening
    box(3.5, 12.6, 1.2, 12.5, 14, 2, W, W)                       # and the one over it
    for (z0, z1) in ((1.2, 2), (14, 14.8)):                      # the gables
        for (y0, y1, hx) in ((14, 15, 5.8), (15, 16, 3.6), (16, 16.8, 1.6)):
            box(8 - hx, y0, z0, 8 + hx, y1, z1, W, W)
    box(2.6, 5, 2, 13.4, 5.6, 14, R, R)                          # the chamber's floor
    # the rack the grid lies on: two rails and five iron bars across them
    box(2.6, 8.4, 1.6, 3.4, 9, 13, I, I); box(12.6, 8.4, 1.6, 13.4, 9, 13, I, I)
    for x in (3.6, 5.8, 8.0, 10.2, 12.4):
        box(x - 0.35, 8.6, 1.8, x + 0.35, 9.0, 12.8, I, I)
    # a pitched roof: two boards from the eaves up to the ridge (turned about it), the ridge pole over their meeting, a vent
    for (x0, x1, ang) in ((0, 8, 22.5), (8, 16, -22.5)):
        box(x0, 17, 0.2, x1, 18, 15.8, R, R, rot={"angle": ang, "axis": "z", "origin": [8, 17, 8]})
    box(7.2, 17.4, 0.2, 8.8, 18.6, 15.8, L, L)                   # the ridge
    box(6.6, 17, 10.5, 9.4, 20, 13, "#k", "#t")                  # the vent
d["elements"] = els
json.dump(d, open(p, "w"))
print(kind, len(els), "boxes")
