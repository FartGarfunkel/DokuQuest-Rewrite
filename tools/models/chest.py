# chest.py MODELS_DIR — our own chest (the hands-on chest's models, nothing of the import's geometry or pictures): a
# wooden chest on little iron feet, iron bands round it and over its raised lid, a lock plate and hasp in front, hinges
# behind. Its wood ("dq:chest_wood") is painted with each chest's own pictures (assets/local_models.cpp: a cube's mapping,
# the front picture on its front), the bands in dark iron. It keeps the places the hands-on chest works with
# (sim/hands_chest.cpp, render/hands_chests.cpp): the body's rim at 10 px, the lid hinged at y 10, z 12 (shut, y 10..14),
# hollow underneath for the sheet (10.75) and the two buttons, the tray x 1..15, y 8.5..9.6, z 2..11 inside the rim.
# Writes chest.json (the body, open), chest_lid.json (the lid as it lies shut), chest_full.json (both),
# chest_button_sort.json, chest_button_page.json.
#   python3 tools/models/chest.py data/local_models/hands/models
import json, os, sys
D = sys.argv[1]
TEX = {"w": "dq:chest_wood", "b": "anvil", "c": "copper_block", "k": "iron_block"}

def box(x0, y0, z0, x1, y1, z1, t="#w", rot=None):
    clip = lambda v: max(0.0, min(16.0, v))
    def uv(a0, b0, a1, b1): return [clip(a0), clip(16 - b1), clip(a1), clip(16 - b0)]
    f = {"north": {"uv": uv(x0, y0, x1, y1), "texture": t}, "south": {"uv": uv(x0, y0, x1, y1), "texture": t},
         "east": {"uv": uv(z0, y0, z1, y1), "texture": t}, "west": {"uv": uv(z0, y0, z1, y1), "texture": t},
         "up": {"uv": [clip(x0), clip(z0), clip(x1), clip(z1)], "texture": t},
         "down": {"uv": [clip(x0), clip(z0), clip(x1), clip(z1)], "texture": t}}
    e = {"from": [round(x0, 3), round(y0, 3), round(z0, 3)], "to": [round(x1, 3), round(y1, 3), round(z1, 3)], "faces": f}
    if rot: e["rotation"] = rot
    return e

def body():
    B = "#b"
    out = []
    for (x, z) in ((1.1, 1.1), (13.5, 1.1), (1.1, 10.5), (13.5, 10.5)):     # little iron feet
        out.append(box(x, 0, z, x + 1.4, 0.7, z + 1.4, B))
    out.append(box(1.4, 0.7, 1.4, 14.6, 4, 11.6))                         # the floor of the well
    out += [box(1, 0.7, 1, 15, 10, 2), box(1, 0.7, 11, 15, 10, 12),          # front and back
            box(1, 0.7, 2, 2, 10, 11), box(14, 0.7, 2, 15, 10, 11)]          # the sides
    # iron: a band round the foot, the corners bound, two straps down the front and back, the lock plate, the hinges
    out += [box(0.8, 0.7, 0.8, 15.2, 1.7, 1.0, B), box(0.8, 0.7, 12, 15.2, 1.7, 12.2, B),
            box(0.8, 0.7, 1.0, 1.0, 1.7, 12, B), box(15, 0.7, 1.0, 15.2, 1.7, 12, B)]
    for (x, z) in ((0.8, 0.8), (14.4, 0.8), (0.8, 11.4), (14.4, 11.4)):
        out.append(box(x, 0.7, z, x + 0.8, 10, z + 0.8, B))
    for x in (3.4, 11.4):
        out += [box(x, 1.7, 0.8, x + 1.2, 10, 1.0, B), box(x, 1.7, 12, x + 1.2, 10, 12.2, B)]
    out.append(box(7, 6.6, 0.55, 9, 10, 1.0, B))                           # the lock plate
    out.append(box(7.6, 7.4, 0.45, 8.4, 8.6, 0.55, "#k"))                  # its keyhole's ring
    for x in (3, 11):
        out.append(box(x, 9.2, 12.2, x + 2, 10.6, 12.6, B))                # the hinges
    return out

def lid():
    B = "#b"
    out = [box(0.6, 10, 0.6, 15.4, 11.6, 1.6), box(0.6, 10, 11.4, 15.4, 11.6, 12.4),   # its rim, hollow underneath
           box(0.6, 10, 1.6, 1.6, 11.6, 11.4), box(14.4, 10, 1.6, 15.4, 11.6, 11.4),
           box(0.6, 11.6, 0.6, 15.4, 12.6, 12.4)]                                  # the board over it
    # the raised top: two boards sloping up from front and back to a ridge
    front = {"angle": -14, "axis": "x", "origin": [8, 12.6, 0.6]}
    back = {"angle": 14, "axis": "x", "origin": [8, 12.6, 12.4]}
    out += [box(0.8, 12.6, 0.6, 15.2, 13.4, 6.6, rot=front), box(0.8, 12.6, 6.4, 15.2, 13.4, 12.4, rot=back),
            box(0.8, 13.4, 5.6, 15.2, 14.2, 7.4)]
    # iron over it: the straps up its front, over the top and down its back; the rim bound; the hasp over the lock
    for x in (3.4, 11.4):
        out += [box(x, 10, 0.4, x + 1.2, 12.6, 0.6, B), box(x, 10, 12.4, x + 1.2, 12.6, 12.6, B),
                box(x, 13.4, 0.6, x + 1.2, 13.6, 6.6, B, rot=front), box(x, 13.4, 6.4, x + 1.2, 13.6, 12.4, B, rot=back),
                box(x, 14.2, 5.6, x + 1.2, 14.4, 7.4, B)]
    out += [box(0.4, 10, 0.4, 15.6, 10.6, 0.6, B), box(0.4, 10, 12.4, 15.6, 10.6, 12.6, B)]
    out.append(box(7.2, 9.0, 0.3, 8.8, 11.4, 0.6, B))                       # the hasp
    return out

def button(z0, z1, t):   # (sim/hands_chest.cpp BTN_SORT / BTN_SWAP: hung under the lid, pressed from inside it)
    return [box(11.5, 9.6, z0, 13.5, 11, z1, t), box(11.9, 9.4, z0 + 0.4, 13.1, 9.6, z1 - 0.4, "#k")]

def write(name, els):
    json.dump({"textures": dict(TEX, particle="#w"), "elements": els}, open(os.path.join(D, name + ".json"), "w"))
    print(name, len(els), "boxes")

write("chest", body())
write("chest_lid", lid())
write("chest_full", body() + lid())
write("chest_button_sort", button(7.3, 10, "#c"))
write("chest_button_page", button(3, 6, "#k"))
