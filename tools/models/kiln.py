# kiln.py MODEL.json furnace|blast — a furnace as a stone kiln (a round drum with a dome over it), a blast furnace as a
# taller kiln with a hollow chimney on top where the ore heats; built of layers, each an eight-sided ring (two crossed
# boxes), with real openings where the hands-on furnace puts its things (render/hands_furnaces.cpp):
#   furnace: the fuel hatch (x 4..12, y 1..4) and the cooking shelf (x 3..13, y 9..12), both 12 deep, in the front (z 0)
#   blast:   the fuel hatch (x 4..12, y 3..9) 12 deep; the crucible floor at y 14 inside the chimney (the ore at x 6.5..9.5,
#            z 8.5..11.5); a spout lip at the front (y 11..12) the mould sits on
import json, math, sys
p, kind = sys.argv[1], sys.argv[2]
d = json.load(open(p))
# rough stone all over (a picture with no frame on it: the pieces read as one kiln): cobblestone for the furnace, fired
# bricks for the blast furnace
d["textures"]["k"], d["textures"]["t"] = ("cobblestone", "smooth_stone") if kind == "furnace" else ("bricks", "smooth_stone")
side, top = "#k", "#t"
els = []
def box(x0, y0, z0, x1, y1, z1):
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
    els.append({"from": [round(x0, 3), y0, round(z0, 3)], "to": [round(x1, 3), y1, round(z1, 3)],
                "rotation": {"angle": 0, "axis": "y", "origin": [8, 0, 8]}, "faces": f})
def ring(r, y0, y1, hole=None, cx=8.0, cz=8.0):   # a solid eight-sided layer; hole = (x0, x1, back) cut from the front
    for (hx, hz) in ((r, r * 0.62), (r * 0.62, r)):
        x0, x1, z0, z1 = cx - hx, cx + hx, cz - hz, cz + hz
        if hole and x0 < hole[1] and x1 > hole[0] and z0 < hole[2]:
            box(x0, y0, z0, hole[0], y1, z1); box(hole[1], y0, z0, x1, y1, z1); box(hole[0], y0, hole[2], hole[1], y1, z1)
        else:
            box(x0, y0, z0, x1, y1, z1)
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
else:
    def radius(y):   # the drum to y 8, a shoulder rounding in to the chimney's foot by y 14
        if y < 8: return 7.6 - (0.4 if y == 0 else 0)
        t = (y + 0.5 - 8) / 7.0
        return max(5.2, 7.6 * math.sqrt(max(0.0, 1 - t * t)))
    layers(radius, [(3, 9, 4, 12, 12)], 14)
    box(6, 11, -2, 10, 12, 1)                                   # the spout's lip in front, the mould sits on it
    stack(5.0, 1.2, 14, 18, 8, 10); stack(4.5, 1.1, 18, 22, 8, 10); stack(4.0, 1.0, 22, 24, 8, 10)   # the chimney, narrowing
d["elements"] = els
json.dump(d, open(p, "w"))
print(kind, len(els), "boxes")
