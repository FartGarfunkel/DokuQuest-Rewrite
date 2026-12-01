# fireplace.py DATA_DIR — the campfire as a fireplace (its logs inside a ring of stones), and the cooking grill (a stone
# fire pit with an iron grate over it, food cooking on the grate); writes the shapes, the item models, and the grill's
# block, item and recipe. Food lies on the logs or the grate at 7.4 px (sim/station_work.cpp campfireSpot), so both keep
# their top at 7 px under the four spots (x 4.5 / 11.5, z 3.2 / 12.8). Re-run after tuning; it rewrites what it made.
import json, sys, os
D = sys.argv[1]

def load(name):
    t = open(os.path.join(D, name)).read()
    return t, json.loads(t)
def save(name, text, d):   # in the file's own layout (whichever writes the original back unchanged)
    for kw in [dict(f, ensure_ascii=a) for a in (False, True) for f in ({"indent": 1}, {"separators": (",", ":")}, {"indent": 2})]:
        if json.dumps(json.loads(text), **kw) == text.rstrip("\n"):
            open(os.path.join(D, name), "w").write(json.dumps(d, **kw) + ("\n" if text.endswith("\n") else ""))
            return
    raise SystemExit("unknown layout: " + name)

LOG, END, EMB, ROCK, ROCK_TOP = "campfire_log", "campfire_log_end", "campfire_embers", "cobblestone", "stone"
STICK, STICK_END = "stripped_spruce_log", "spruce_log_top"
import math
def leaning(theta, r, lean, length, w, side=LOG, end=END):
    # a log stood at radius r from the middle (toward +z), leaned in by `lean` degrees, then turned round to `theta`: the box
    # is put where the lean about the middle brings its foot onto the ground (shapes.json "rot", world/shapes.h)
    a = math.radians(lean)
    y0, zc = -r * math.sin(a), 8 + r * math.cos(a)
    return {"b": [round(8 - w / 2, 3), round(y0, 3), round(zc - w / 2, 3), round(8 + w / 2, 3), round(y0 + length, 3), round(zc + w / 2, 3)],
            "side": side, "end": end, "nocol": True,
            "rot": {"axis": "x", "angle": -lean, "origin": [8, 0, 8], "then": {"axis": "y", "angle": theta}}}
def logs():
    out = [{"b": [5, 0, 5, 11, 0.7, 11], "side": EMB, "nocol": True}]                                 # the bed of embers
    for t in (30, 150, 270):                                                                         # three logs leaned together,
        out.append(leaning(t, 5.2, 28, 11.8, 2.0))
    for t in (90, 210, 330):                                                                         # and three sticks between them
        out.append(leaning(t, 4.2, 24, 10.0, 1.2, STICK, STICK_END))
    return out
def rack():   # the cook rack over it: two forked uprights and the spit across them (food hangs on it: sim/station_work.cpp campfireSpot)
    W, WE = STICK, STICK_END
    out = []
    for x in (1.2, 14.8):
        out.append({"b": [x - 0.6, 0, 7.4, x + 0.6, 14.2, 8.6], "side": W, "end": WE, "nocol": True})          # the upright
        out.append({"b": [x - 0.5, 13.4, 7.5, x + 0.5, 16, 8.5], "side": W, "end": WE, "nocol": True,           # its fork
                    "rot": {"axis": "x", "angle": 24, "origin": [x, 13.4, 8]}})
        out.append({"b": [x - 0.5, 13.4, 7.5, x + 0.5, 16, 8.5], "side": W, "end": WE, "nocol": True,
                    "rot": {"axis": "x", "angle": -24, "origin": [x, 13.4, 8]}})
    out.append({"b": [0.4, 14.2, 7.55, 15.6, 15.1, 8.45], "side": W, "end": WE, "nocol": True})                # the spit
    return out
PICK = [{"b": [1, 0, 1, 15, 7, 15], "side": ROCK, "only": 0},                 # (what you bump into: its stones and the logs' feet)
        {"b": [0.5, 0, 0.5, 15.5, 16, 15.5], "side": ROCK, "only": 0, "nocol": True}]   # (what you aim at: all of it)
def ring(rock, top):   # eight stones round the edge, not all the same height
    S = [(8, 1.4, 2.2, 1.4, 3), (14.6, 8, 1.4, 2.2, 3.5), (8, 14.6, 2.2, 1.4, 2.5), (1.4, 8, 1.4, 2.2, 3),
         (2.6, 2.6, 1.6, 1.6, 2.5), (13.4, 2.6, 1.6, 1.6, 3), (13.4, 13.4, 1.6, 1.6, 2.5), (2.6, 13.4, 1.6, 1.6, 3.5)]
    return [{"b": [round(x - hx, 2), 0, round(z - hz, 2), round(x + hx, 2), h, round(z + hz, 2)], "side": rock, "end": top} for (x, z, hx, hz, h) in S]
def grill():
    walls = [[0.5, 0, 0.5, 15.5, 6, 2.5], [0.5, 0, 13.5, 15.5, 6, 15.5], [0.5, 0, 2.5, 2.5, 6, 13.5], [13.5, 0, 2.5, 15.5, 6, 13.5]]
    out = [{"b": b, "side": ROCK, "end": ROCK_TOP} for b in walls]                                  # the stone pit
    out += [{"b": [4, 0, 5, 12, 2.5, 7.5], "side": LOG, "end": LOG, "fit": True, "x": END, "grain": "x"},
            {"b": [4, 0, 8.5, 12, 2.5, 11], "side": LOG, "end": LOG, "fit": True, "x": END, "grain": "x"},
            {"b": [3, 0, 3, 13, 0.5, 13], "side": EMB}]
    out.append({"b": [1, 6, 1, 15, 7, 15], "side": "iron_bars", "end": "iron_bars"})               # the grate on top
    return out

st, s = load("shapes.json")
s["shapes"]["campfire"] = logs() + rack() + ring(ROCK, ROCK_TOP) + PICK
s["shapes"]["soul_campfire"] = logs() + rack() + ring("blackstone", "blackstone") + PICK
s["shapes"]["cooking_grill"] = grill()
unlit = lambda boxes: [e for e in boxes if e.get("side") != EMB]   # put out: no embers glowing (world/shapes.cpp "<shape>_out")
s["shapes"]["campfire_out"] = unlit(s["shapes"]["campfire"])
s["shapes"]["soul_campfire_out"] = unlit(s["shapes"]["soul_campfire"])
s["shapes"]["cooking_grill_out"] = unlit(s["shapes"]["cooking_grill"])
save("shapes.json", st, s)

def turn_pt(e, p):   # a point of a turned box where it's drawn (world/shapes.cpp shapeBoxTurn, no facing)
    r = e["rot"]; o = r.get("origin", [8, 0, 8])
    d = [p[0] - o[0], p[1] - o[1], p[2] - o[2]]
    for t in (r, r.get("then")):
        if not t: continue
        a = math.radians(t["angle"]); cs, sn = math.cos(a), math.sin(a); ax = t["axis"]
        if ax == "x": d = [d[0], d[1] * cs - d[2] * sn, d[1] * sn + d[2] * cs]
        elif ax == "y": d = [d[0] * cs + d[2] * sn, d[1], -d[0] * sn + d[2] * cs]
        else: d = [d[0] * cs - d[1] * sn, d[0] * sn + d[1] * cs, d[2]]
    return [d[0] + o[0], d[1] + o[1], d[2] + o[2]]
def item_boxes(shape):   # the item model (itemshapes.json blockItems): each box with its six pictures; a turned one as steps
    out = []
    for e in shape:
        if e.get("only", 63) == 0: continue
        side, end = e["side"], e.get("end", e["side"])
        xs = e.get("x", side); zs = e.get("z", side)
        if "rot" not in e:
            out.append(e["b"] + [xs, xs, zs, zs, end, end, 0]); continue
        b = e["b"]; w = min(b[3] - b[0], b[5] - b[2]); n = 5
        for i in range(n):   # its length (y) in five pieces, each a small upright box where that piece is drawn
            y = b[1] + (b[4] - b[1]) * (i + 0.5) / n
            c = turn_pt(e, [(b[0] + b[3]) / 2, y, (b[2] + b[5]) / 2])
            h = (b[4] - b[1]) / n / 2 + 0.3
            out.append([round(c[0] - w / 2, 2), round(max(0, c[1] - h), 2), round(c[2] - w / 2, 2), round(c[0] + w / 2, 2), round(c[1] + h, 2), round(c[2] + w / 2, 2), side, side, side, side, end, end, 0])
    return out
it_t, it = load("itemshapes.json")
for k in ("campfire", "soul_campfire", "cooking_grill"):
    it["blockItems"][k] = {"k": "model", "boxes": item_boxes(s["shapes"][k])}
save("itemshapes.json", it_t, it)

bt, b = load("blocks.json")
for x in b["blocks"]:
    if x["key"] == "campfire": x["campfireKind"] = 1
    if x["key"] == "soul_campfire": x["campfireKind"] = 2
if not any(x["key"] == "cooking_grill" for x in b["blocks"]):
    b["blocks"].append({"id": max(x["id"] for x in b["blocks"]) + 1, "render": 6, "solid": True, "opaque": False,
                        "replaceable": False, "hardness": 3, "tool": "pickaxe", "tier": 0, "drop": "cooking_grill",
                        "light": 15, "lightAtt": 0, "sound": "stone", "key": "cooking_grill", "name": "Cooking Grill",
                        "tex": "cobblestone", "shape": "cooking_grill", "sink": True, "wlog": False, "campfireKind": 1})
save("blocks.json", bt, b)

items_t, items = load("items.json")
items["cooking_grill"] = {"key": "cooking_grill", "name": "Cooking Grill", "maxStack": 64, "icon": "block:cooking_grill", "block": "cooking_grill"}
save("items.json", items_t, items)

rt, r = load("recipes.json")
r["recipes"] = [x for x in r["recipes"] if x["out"] != "cooking_grill"]
r["recipes"].append({"out": "cooking_grill", "n": 1, "shape": ["BBB", "CFC"], "key": {"B": "iron_bars", "C": "cobblestone", "F": "campfire"}, "h": 2, "w": 3})
save("recipes.json", rt, r)
print("ok")
