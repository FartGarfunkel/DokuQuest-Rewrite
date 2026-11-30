# kiln.py MODEL.json furnace|blast|smoker — our own furnace models (the station model files keep only our boxes and our
# own tiles): round shells of stone panels, sixteen round, each leaned from its tier's radius below to the one above and
# turned round to its place (two turns: assets/pack_models.h), so a drum bellies and a dome closes in without steps;
# panels left out where the hands-on furnace has its openings, framed in smooth stone (render/hands_furnaces.cpp,
# sim/furnace_grid.h furnaceGridSpot):
#   furnace: a stone kiln a block and a half tall, a round drum with a dome over it: the fuel hatch (x 4..12, y 1..5) low in
#            front; over it the moulds' chamber, open wide in front (y 6.5..14.5), six clay ingot moulds on a plate there
#            (MOULD_X, MOULD_Z: the ore laid in a mould melts into its ingot there)
#   blast:   an eight-sided brick tower two blocks tall on a stone plinth (its fuel hatch, y 1..5): the same moulds, of iron,
#            in a chamber open across its three front faces (y 6..13.5), a chimney
#   smoker:  a smokehouse: a stone firebox (its hatch x 4..12, y 1..4) under a wooden smoke chamber, open in front over an
#            iron rack (x 3..13, y 9, 1..12 deep: the same grid as the furnace's shelf), a pitched roof and a vent
#   python3 tools/models/kiln.py data/local_models/hands/models/furnace.json furnace   (blast_furnace.json blast, smoker.json smoker)
import json, math, sys
p, kind = sys.argv[1], sys.argv[2]
d = json.load(open(p))
TEX = {"furnace": {"k": "cobblestone", "t": "smooth_stone", "m": "terracotta"},
       "blast": {"k": "bricks", "t": "smooth_stone", "s": "stone_bricks", "i": "iron_block", "m": "anvil"},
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
N = 16
def panel(theta, y0, y1, r0, r1, t=1.6, cx=8.0, cz=8.0, n=N, side="#k", top="#t"):
    # a panel of the shell from height y0 (outer radius r0) to y1 (r1): leaned about the shell's axis so its foot's outer
    # edge lands at r0 (the box put where that brings it), then turned round to theta (0: toward +z, the back)
    phi = math.atan2(r1 - r0, y1 - y0)
    L = (y1 - y0) / math.cos(phi) + 0.04
    w = 2 * max(r0, r1) * math.tan(math.pi / n) + 0.25
    ys, zc = y0 + r0 * math.sin(phi), r0 * math.cos(phi)
    box(cx - w / 2, ys, cz + zc - t, cx + w / 2, ys + L, cz + zc, side, top,
        rot={"angle": round(math.degrees(phi), 3), "axis": "x", "origin": [cx, y0, cz], "then": {"axis": "y", "angle": theta}})
def shell(tiers, holes=(), cx=8.0, cz=8.0, n=N, t=1.6, side="#k", top="#t", trims=()):
    # tiers: (y0, y1, r0, r1); holes: (y0, y1, half-angle) round the front (theta 180) left open; trims: (y0, y1,
    # half-angle) round the front where the panels are of the frame's stone (round an opening)
    for (y0, y1, r0, r1) in tiers:
        for k in range(n):
            th = k * 360.0 / n
            front = abs(((th - 180) + 180) % 360 - 180)
            if any(h0 <= y0 and y1 <= h1 and front < ha for (h0, h1, ha) in holes): continue
            trim = any(h0 <= y0 and y1 <= h1 and front < ha for (h0, h1, ha) in trims)
            panel(th, y0, y1, r0, r1, t, cx, cz, n, "#t" if trim else side, top)
def disc(y0, y1, r, cx=8.0, cz=8.0, side="#t", top="#t"):   # a round slab: an octagon of crossed boxes
    a, b = r, r * 0.42
    box(cx - a, y0, cz - b, cx + a, y1, cz + b, side, top); box(cx - b, y0, cz - a, cx + b, y1, cz + a, side, top)
    box(cx - a * 0.72, y0, cz - a * 0.72, cx + a * 0.72, y1, cz + a * 0.72, side, top)
# the moulds both furnaces melt ore in (sim/furnace_grid.h furnaceGridSpot): six trays, three across and two deep, on a
# plate in the chamber behind the wide front opening; each tray's hollow 2.2 across and 3 deep, its floor MOULD_FLOOR up
MOULD_X, MOULD_Z, MOULD_W, MOULD_D = (4.6, 8.0, 11.4), (4.4, 9.0), 3.2, 4.0
def moulds(y0, tex):   # the trays standing on y0: a base and a rim round the hollow
    for cx in MOULD_X:
        for cz in MOULD_Z:
            x0, x1, z0, z1 = cx - MOULD_W / 2, cx + MOULD_W / 2, cz - MOULD_D / 2, cz + MOULD_D / 2
            box(x0, y0, z0, x1, y0 + 0.5, z1, tex, tex)                        # its bottom (the hollow's floor at y0 + 0.5)
            box(x0, y0 + 0.5, z0, x1, y0 + 1.4, z0 + 0.5, tex, tex); box(x0, y0 + 0.5, z1 - 0.5, x1, y0 + 1.4, z1, tex, tex)
            box(x0, y0 + 0.5, z0 + 0.5, x0 + 0.5, y0 + 1.4, z1 - 0.5, tex, tex); box(x1 - 0.5, y0 + 0.5, z0 + 0.5, x1, y0 + 1.4, z1 - 0.5, tex, tex)
if kind == "furnace":
    # a stone kiln, a block and a half tall: the drum (the fuel hatch low in front, x 4..12, y 1..5; over it the moulds'
    # chamber, open wide in front, y 6.5..14.5, framed in smooth stone), a dome closing in over it, a little flue
    shell([(0, 1, 7.4, 7.8), (1, 5, 7.8, 7.8), (5, 6.5, 7.8, 7.8), (6.5, 14.5, 7.8, 7.6), (14.5, 17, 7.6, 7.0),
           (17, 19.5, 7.0, 5.4), (19.5, 21.5, 5.4, 3.0)], holes=[(1, 5, 34), (6.5, 14.5, 60)],
          trims=[(5, 6.5, 70), (14.5, 17, 70), (6.5, 14.5, 80)])
    shell([(21.5, 24, 2.0, 1.7)], n=8, t=0.8)                     # the flue
    disc(0, 0.6, 7.2)                                             # the firebox's floor
    disc(5.4, 6.4, 7.0, side="#k")                                # the chamber's floor over the fire
    box(2.6, 5.4, 2.0, 13.4, 6.4, 11.8, "#t", "#t")               # the plate the moulds stand on
    moulds(6.4, "#m")
elif kind == "blast":
    # a brick tower two blocks tall, eight-sided: a stone plinth (the fuel hatch in its front face, y 1..5), the moulds'
    # chamber on it open across its three front faces (y 6..13.5) under a smooth stone lintel, the tower closing in over
    # it to a hollow chimney
    shell([(0, 1, 7.8, 7.8), (1, 5, 7.8, 7.8), (5, 6, 7.8, 7.8)], holes=[(1, 5, 20)], n=8, t=2.0, side="#s")
    shell([(6, 13.5, 7.5, 7.4), (13.5, 15, 7.4, 7.2), (15, 18, 7.2, 6.5), (18, 21, 6.5, 5.6), (21, 24, 5.6, 4.7), (24, 26, 4.7, 4.1)],
          holes=[(6, 13.5, 50)], trims=[(13.5, 15, 50)], n=8, t=1.6)
    shell([(26, 30, 3.0, 2.9)], n=8, t=1.0)                        # the chimney
    disc(0, 0.6, 6.4, side="#s")                                   # the firebox's floor
    disc(5.0, 6.0, 6.6, side="#s")                                 # the chamber's floor over the fire
    box(2.6, 5.4, 2.0, 13.4, 6.0, 11.8, "#i", "#i")                # the iron plate the moulds stand on
    moulds(6.0, "#m")
else:
    # the firebox: a low stone ring, chamfered, its hatch in front; a stone slab over it the chamber stands on
    shell([(0, 1, 7.0, 7.4), (1, 4, 7.4, 7.6), (4, 5, 7.6, 7.8)], holes=[(1, 4, 34)])
    disc(0, 0.6, 7.0)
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
