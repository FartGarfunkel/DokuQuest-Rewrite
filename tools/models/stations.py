# stations.py MODELS_DIR [NAME...] — our own models for the hands-on stations (nothing of the imported geometry or its
# pictures), each keeping the places the hands-on code works with. Faces use our tiles by name, or a block's own picture
# through a marker ("dq:tex_top", "dq:tex_side", "dq:tex_bottom", "dq:tex_front": assets/local_models.cpp paints each
# block's). Low-poly where it reads: turned boxes ("rotation", and a second turn "then": assets/pack_models.h).
#   anvil       its face at 16 px, the work laid on it there, centred (render/pile_layer.cpp)
#   grindstone  grindstone_static (the frame, the axle along x at y 9, z 8), grindstone_wheel (the stone, turned about
#               that axle by render/station_work_layer.cpp), grindstone_all (both, for its item and the scene)
#   jukebox     its platter's top at 16 px (the record laid at 16.3), jukebox_arm (pivoting at x 1.9, y 16.5, z 8)
#   enchanting  its top at 14 (render/magic_fx.cpp floats the book over it), the socket in front (the item over it at
#               z 6, y 16.5), the lapis basin at the back (enchanting_lapis filling it from 15.6: render/pile_layer.cpp)
#   smithing    the anvil plate in front (the gear at x 8, y 13, z 5), the two blocks at the front corners (x 2 and 14,
#               y 15.3, z 3), the tongs standing at the back (what it makes at x 8, y 22, z 14.2)
#   cartography cartography_block, facing west: the drafting board on the west half sloping 22.5 degrees (the maps at
#               y 14.9, z 3.45 and 12.45), the flat top at 16.2 (the pile at 10.95), the ink pot (inkwell_fill, x 9.8..11.2,
#               z 2.4..3.7, scaled from 16.2), the quill's cup (6, 17.3, 8.3)
#   still       the brewing stand: the burner (the powder at 11.5, 0.8, 10), the flask over it (still_water, x 9.8..13.8,
#               y 3.5..4.7, z 8.9..12.9; the ingredient in its dome at 11.8, 4.2, 10.9), the bottles on the rack (x 1, 3, 5,
#               z 10), the recipe book open in front (book_spine, book_base_l/r, book_page_l/r, book_arrow_prev/next)
#   python3 tools/models/stations.py data/local_models/hands/models [anvil grindstone jukebox]
import json, math, os, sys
D = sys.argv[1]
WANT = set(sys.argv[2:])

def box(x0, y0, z0, x1, y1, z1, side, top=None, rot=None, front=None):
    top = top or side
    clip = lambda v: max(0.0, min(16.0, v))
    def uv(a0, b0, a1, b1):
        v1 = 16 - (b0 % 16) if b0 >= 0 else 16
        return [clip(a0), clip(v1 - (b1 - b0)), clip(a1), clip(v1)]
    f = {"north": {"uv": uv(x0, y0, x1, y1), "texture": front or side}, "south": {"uv": uv(x0, y0, x1, y1), "texture": side},
         "east": {"uv": uv(z0, y0, z1, y1), "texture": side}, "west": {"uv": uv(z0, y0, z1, y1), "texture": side},
         "up": {"uv": [clip(x0), clip(z0), clip(x1), clip(z1)], "texture": top},
         "down": {"uv": [clip(x0), clip(z0), clip(x1), clip(z1)], "texture": top}}
    e = {"from": [round(x0, 3), round(y0, 3), round(z0, 3)], "to": [round(x1, 3), round(y1, 3), round(z1, 3)], "faces": f}
    if rot: e["rotation"] = rot
    return e

def turn(axis, angle, origin, then=None):
    r = {"angle": round(angle, 3), "axis": axis, "origin": [round(v, 3) for v in origin]}
    if then: r["then"] = {"axis": then[0], "angle": round(then[1], 3)}
    return r

def write(name, textures, els):
    json.dump({"textures": dict(textures, particle=list(textures.values())[0]), "elements": els}, open(os.path.join(D, name + ".json"), "w"))
    print(name, len(els), "boxes")

# ---- the anvil: a forged anvil on a stepped foot, a waist, its body with a horn out front and a heel behind ----
def anvil():
    S, T = "#s", "#t"
    out = [box(2.4, 0, 2, 13.6, 1.4, 14, S),                     # the foot, stepping in
           box(3.2, 1.4, 2.8, 12.8, 2.8, 13.2, S), box(4.2, 2.8, 3.8, 11.8, 4, 12.2, S),
           box(5, 4, 4.4, 11, 6.2, 11.6, S), box(5.6, 6.2, 5, 10.4, 9, 11, S),   # the waist
           box(4.4, 9, 3.4, 11.6, 10.4, 12.6, S),                # flaring out under the body
           box(3.4, 10.4, 2.4, 12.6, 14.6, 13.6, S),             # the body
           box(3.0, 14.6, 2.0, 13.0, 16, 14.0, S, T)]            # its face (the work lies on it)
    # the horn, tapering out in front; the heel behind with its square hole
    out += [box(5, 12.2, 0.4, 11, 15.6, 2.4, S, T), box(6.2, 13, -1.2, 9.8, 15.2, 0.6, S, T), box(7.2, 13.8, -2.4, 8.8, 14.8, -1.0, S, T)]
    out += [box(4.4, 12.6, 13.6, 11.6, 15.6, 15.2, S, T), box(9.4, 15.6, 12.2, 10.8, 15.7, 13.4, "#h")]
    write("anvil", {"s": "anvil", "t": "dq:tex_top", "h": "coal_block"}, out)

# ---- the grindstone: a timber frame (two A-frame legs), an iron axle, a round stone, a crank ----
def grind_wheel():   # the stone: a twelve-sided disc about the axle (x 5..11), turned about x through (?, 9, 8)
    out = []
    for k in range(6):
        out.append(box(5.4, 3, 8 - 1.62, 10.6, 15, 8 + 1.62, "#g", "#g", rot=turn("x", k * 30.0, [8, 9, 8])))
    out.append(box(4.6, 8.2, 7.2, 11.4, 9.8, 8.8, "#i"))      # the hub
    return out
def grind_static():
    W, I = "#w", "#i"
    out = []
    for x in (2.0, 14.0):                                        # each side: two legs leaned together under the axle, a foot
        for lean in (-18, 18):
            out.append(box(x - 0.7, 0, 7.3, x + 0.7, 10.2, 8.7, W, rot=turn("x", lean, [x, 9.6, 8])))
        out.append(box(x - 0.9, 0, 3.8, x + 0.9, 1.0, 12.2, W))
        out.append(box(x - 1.0, 8.3, 7.0, x + 1.0, 10.0, 9.0, W))   # the bearing block
    out.append(box(1.0, 8.6, 7.6, 15.0, 9.4, 8.4, I))            # the axle
    out += [box(15.0, 8.4, 7.4, 15.8, 9.6, 8.6, I), box(15.2, 9.6, 7.6, 15.8, 12.4, 8.4, I), box(14.6, 12.0, 7.5, 15.6, 13.4, 8.5, W)]   # the crank
    return out
def grindstone():
    T = {"g": "dq:tex_side", "w": "spruce_planks", "i": "anvil"}
    write("grindstone_static", T, grind_static())
    write("grindstone_wheel", T, grind_wheel())
    write("grindstone_all", T, grind_static() + grind_wheel())
    write("grindstone", T, grind_static() + grind_wheel())

# ---- the jukebox: a wooden cabinet, framed panels, a dark platter on top, the arm beside it ----
def jukebox():
    S, P, R, I = "#s", "#p", "#r", "#i"
    out = [box(0.6, 0, 0.6, 15.4, 1.2, 15.4, R),                 # the plinth
           box(1, 1.2, 1, 15, 13.6, 15, S, "#t"),                # the cabinet
           box(0.6, 13.6, 0.6, 15.4, 14.8, 15.4, R)]             # its top board
    for (x0, z0, x1, z1) in ((0.7, 2, 0.95, 14), (15.05, 2, 15.3, 14)):   # framed panels on the sides, the front and back
        out.append(box(x0, 2.4, z0, x1, 12.6, z1, R))
    for (z0, z1) in ((0.7, 0.95), (15.05, 15.3)):
        out.append(box(2, 2.4, z0, 14, 12.6, z1, R))
    out += [box(3.4, 3.8, 0.4, 12.6, 11.2, 0.75, S)]              # the front's grille panel, set in the frame
    for k in range(6):                                           # the platter: a twelve-sided disc, the spindle
        out.append(box(8 - 1.66, 14.8, 8 - 6.2, 8 + 1.66, 15.8, 8 + 6.2, P, P, rot=turn("y", k * 30.0, [8, 0, 8])))
    out.append(box(7.6, 15.8, 7.6, 8.4, 16.3, 8.4, I))
    out.append(box(0.9, 14.8, 7.0, 2.9, 16.4, 9.0, I))            # the arm's post (render/station_work_layer.cpp pivots the arm here)
    write("jukebox", {"s": "dq:tex_side", "t": "dq:tex_top", "r": "dark_oak_planks", "p": "obsidian", "i": "anvil"}, out)
    # (at rest it stands raised 22.5 degrees; playing, render/station_work_layer.cpp swings it down onto the record)
    up = turn("z", 22.5, [1.925, 16.5, 8])
    arm = [box(1.4, 16.4, 7.5, 2.4, 17.6, 8.5, I),                # its pivot
           box(1.6, 17.0, 7.6, 7.2, 17.6, 8.4, I, rot=up),        # the arm, out over the record
           box(6.2, 16.4, 7.4, 7.4, 17.2, 8.6, I, rot=up),        # the head
           box(6.7, 16.0, 7.9, 6.9, 16.4, 8.1, "#n", rot=up)]     # the needle
    write("jukebox_arm", {"i": "anvil", "n": "iron_block"}, arm)

# ---- the enchanting table: an obsidian pedestal, a cloth-topped table with diamond corners, the socket, the lapis basin ----
def enchanting():
    S, T, O, G, Dm = "#s", "#t", "#o", "#g", "#d"
    out = [box(1, 0, 1, 15, 1.6, 15, O),                         # the foot
           box(2.6, 1.6, 4.2, 13.4, 10.6, 11.8, S), box(4.2, 1.6, 2.6, 11.8, 10.6, 13.4, S),   # the pedestal, eight-sided
           box(1.4, 10.6, 1.4, 14.6, 12, 14.6, O),               # the table's rim
           box(0.6, 12, 0.6, 15.4, 14, 15.4, S, T)]              # its top (the book floats over it)
    for (x, z) in ((0.8, 0.8), (14.2, 0.8), (0.8, 14.2), (14.2, 14.2)):
        out.append(box(x, 14, z, x + 1, 15.2, z + 1, Dm))        # the diamond corners
    out += [box(6.6, 14, 4.6, 9.4, 14.6, 5.0, O), box(6.6, 14, 7.0, 9.4, 14.6, 7.4, O),   # the socket's ring in front
            box(6.6, 14, 5.0, 7.0, 14.6, 7.0, O), box(9.0, 14, 5.0, 9.4, 14.6, 7.0, O),
            box(7.4, 14, 5.4, 8.6, 14.3, 6.6, "#c")]
    out += [box(5.8, 14, 10.8, 10.1, 17.2, 11.1, G), box(5.8, 14, 14.3, 10.1, 17.2, 14.6, G),   # the lapis basin at the back
            box(5.8, 14, 11.1, 6.2, 17.2, 14.3, G), box(9.7, 14, 11.1, 10.1, 17.2, 14.3, G),
            box(6.2, 14, 11.1, 9.7, 15.6, 14.3, G)]
    write("enchanting", {"s": "dq:tex_side", "t": "dq:tex_top", "o": "obsidian", "g": "gold_block", "d": "diamond_block", "c": "crying_obsidian"}, out)
    write("enchanting_lapis", {"l": "lapis_block"}, [box(6.2, 15.6, 11.1, 9.7, 17, 14.3, "#l")])

# ---- the smithing table: a heavy bench, the anvil plate, two blocks at the front corners, tongs at the back ----
def smithing():
    S, T, I, W, A = "#s", "#t", "#i", "#w", "#a"
    out = []
    for (x, z) in ((0.8, 0.8), (13.2, 0.8), (0.8, 13.2), (13.2, 13.2)):
        out.append(box(x, 0, z, x + 2, 10, z + 2, W))              # the legs
    out += [box(2.8, 3, 1.2, 13.2, 4, 2.4, W), box(2.8, 3, 13.6, 13.2, 4, 14.8, W),   # the stretchers
            box(0.4, 10, 0.4, 15.6, 12, 15.6, S, T)]              # the bench top
    out += [box(4, 12, 2, 12, 12.6, 9, I), box(4.6, 12.6, 2.6, 11.4, 13, 8.4, A, A)]   # the anvil plate (the gear on it)
    out += [box(0.6, 12, 1.4, 3.4, 15, 4.6, A), box(12.6, 12, 1.4, 15.4, 15, 4.6, A)]   # the blocks at the front corners
    out += [box(6, 12, 12.6, 10, 13.2, 15.4, W),                  # the tongs' stand, the tongs leaned together in it
            box(7.3, 12.6, 13.6, 8.1, 21.8, 14.4, I, rot=turn("z", 7, [7.7, 13, 14])),
            box(7.9, 12.6, 13.6, 8.7, 21.8, 14.4, I, rot=turn("z", -7, [8.3, 13, 14]))]
    write("smithing", {"s": "dq:tex_side", "t": "dq:tex_top", "i": "iron_block", "w": "dark_oak_planks", "a": "anvil"}, out)

# ---- the cartography desk (facing west): a drafting board sloping on the west half, a flat top, the ink pot, a quill cup ----
def cartography():
    S, T, W, B = "#s", "#t", "#w", "#b"
    out = []
    for (x, z) in ((0.8, 0.8), (13.4, 0.8), (0.8, 13.4), (13.4, 13.4)):
        out.append(box(x, 0, z, x + 1.8, 15.2, z + 1.8, W))       # the legs
    out += [box(2.6, 9, 1, 13.4, 10, 15, W),                       # a shelf under it
            box(7.6, 15.2, 0.4, 15.6, 16.2, 15.6, S, T)]          # the flat top (the pile at 10.95)
    # the drafting board: turned up 22.5 degrees from its top edge (at x 7.6, 16.2) down to the west
    slope = turn("z", 22.5, [7.6, 16.2, 8])
    out += [box(0.2, 15.2, 0.4, 7.6, 16.2, 15.6, T, T, rot=slope),
            box(0.2, 16.2, 0.4, 0.9, 16.9, 15.6, W, rot=slope),     # its lip at the low edge
            box(0.6, 12.4, 0.6, 7.6, 15.2, 15.4, B)]               # the board's carcass under it
    out += [box(9.4, 16.2, 2.0, 11.6, 18.6, 2.4, "#k"), box(9.4, 16.2, 3.7, 11.6, 18.6, 4.1, "#k"),   # the ink pot
            box(9.4, 16.2, 2.4, 9.8, 18.6, 3.7, "#k"), box(11.2, 16.2, 2.4, 11.6, 18.6, 3.7, "#k")]
    out += [box(5.4, 16.0, 7.6, 6.6, 17.6, 9.0, "#c")]              # the quill's cup
    T2 = {"s": "dq:tex_side", "t": "dq:tex_top", "w": "spruce_planks", "b": "dark_oak_planks", "k": "glass", "c": "copper_block"}
    write("cartography_block", T2, out)
    write("inkwell_fill", {"i": "black_wool"}, [box(9.8, 16.2, 2.4, 11.2, 18.3, 3.7, "#i")])

# ---- the still: a burner, a glass flask on a tripod, a copper dome and condenser to a spout over the bottle rack ----
def still():
    W, I, G, C = "#w", "#i", "#g", "#c"
    out = [box(0.4, 0, 7.6, 15.2, 0.6, 14, W)]                    # the board it stands on
    out += [box(10, 0.6, 8.6, 13.6, 1.8, 9.0, I), box(10, 0.6, 12, 13.6, 1.8, 12.4, I),   # the burner's bowl (the powder in it)
            box(10, 0.6, 9.0, 10.4, 1.8, 12, I), box(13.2, 0.6, 9.0, 13.6, 1.8, 12, I)]
    for (x, z) in ((9.6, 9.0), (13.8, 9.0), (11.7, 13.0)):        # the tripod
        out.append(box(x - 0.2, 0.6, z - 0.2, x + 0.2, 2.8, z + 0.2, I))
    out += [box(9.4, 2.6, 8.6, 14.2, 7.2, 13.2, G),                # the flask (its water: still_water)
            box(11.2, 7.2, 10.3, 12.4, 9.6, 11.5, G),              # its neck
            box(10.8, 9.6, 9.9, 12.8, 10.8, 11.9, C)]              # the dome over it
    out += [box(3.8, 9.8, 10.6, 11.2, 10.6, 11.4, C, rot=turn("z", 20, [11.2, 10.2, 11])),   # the condenser down to the west
            box(3.2, 3.8, 10.6, 4.0, 8.6, 11.4, C),                # its drop
            box(2.6, 3.0, 10.2, 4.6, 3.8, 11.8, C)]                # the spout over the rack
    out += [box(0.4, 0.6, 11.4, 6.4, 2.2, 12.0, W), box(0.4, 0.6, 8.4, 6.4, 1.2, 9.0, W),   # the bottles' rack
            box(2.6, 0.6, 12.4, 3.4, 10.4, 13.2, W)]               # the post the condenser hangs from
    write("still", {"w": "spruce_planks", "i": "anvil", "g": "glass", "c": "copper_block"}, out)
    write("still_water", {"w": "water"}, [box(9.8, 3.5, 8.9, 13.8, 4.7, 12.9, "#w")])
    # the recipe book lying open in front (render/pile_layer.cpp tilts each half on the spine and writes on the pages)
    BK = {"c": "brown_wool", "p": "smooth_quartz", "a": "gold_block"}
    write("book_spine", BK, [box(7, 0, 0, 9, 0.6, 7, "#c")])
    write("book_base_l", BK, [box(7.8, 0.3, 0, 13, 1.3, 7, "#c", "#p")])
    write("book_base_r", BK, [box(3, 0.3, 0, 8.2, 1.3, 7, "#c", "#p")])
    write("book_page_l", BK, [box(8, 1.3, 0.1, 12.9, 1.4, 6.9, "#p")])
    write("book_page_r", BK, [box(3.1, 1.3, 0.1, 8, 1.4, 6.9, "#p")])
    write("book_arrow_next", BK, [box(3.1, 1.3, 0.1, 4.1, 1.5, 1.1, "#a")])
    write("book_arrow_prev", BK, [box(11.9, 1.3, 0.1, 12.9, 1.5, 1.1, "#a")])

ALL = {"anvil": anvil, "grindstone": grindstone, "jukebox": jukebox, "enchanting": enchanting, "smithing": smithing,
       "cartography": cartography, "still": still}
for k, f in ALL.items():
    if not WANT or k in WANT: f()
