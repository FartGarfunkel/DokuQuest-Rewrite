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
def logs():
    return [
        {"b": [3, 0, 2, 6, 3, 14], "side": LOG, "end": LOG, "fit": True, "z": END, "grain": "z"},       # the two under,
        {"b": [10, 0, 2, 13, 3, 14], "side": LOG, "end": LOG, "fit": True, "z": END, "grain": "z"},
        {"b": [2, 3, 1.5, 14, 7, 5], "side": LOG, "end": LOG, "fit": True, "x": END, "grain": "x"},     # the two across them
        {"b": [2, 3, 11, 14, 7, 14.5], "side": LOG, "end": LOG, "fit": True, "x": END, "grain": "x"},
        {"b": [6, 0, 4, 10, 1, 12], "side": EMB},
    ]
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
s["shapes"]["campfire"] = logs() + ring(ROCK, ROCK_TOP)
s["shapes"]["soul_campfire"] = logs() + ring("blackstone", "blackstone")
s["shapes"]["cooking_grill"] = grill()
unlit = lambda boxes: [e for e in boxes if e["side"] != EMB]   # put out: no embers glowing (world/shapes.cpp "<shape>_out")
s["shapes"]["campfire_out"] = unlit(s["shapes"]["campfire"])
s["shapes"]["soul_campfire_out"] = unlit(s["shapes"]["soul_campfire"])
s["shapes"]["cooking_grill_out"] = unlit(s["shapes"]["cooking_grill"])
save("shapes.json", st, s)

def item_boxes(shape):   # the item model (itemshapes.json blockItems): each box with its six pictures
    out = []
    for e in shape:
        side, end = e["side"], e.get("end", e["side"])
        xs = e.get("x", side); zs = e.get("z", side)
        out.append(e["b"] + [xs, xs, zs, zs, end, end, 0])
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
