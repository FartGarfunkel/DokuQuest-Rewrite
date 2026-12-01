#!/usr/bin/env python3
"""Write data/skilltree.json: four original path trees. See docs/superpowers/specs/2026-11-21-path-trees-design.md and
(the longer arms: sprigs and mastery roads) docs/superpowers/specs/2026-11-29-rpg-overhaul-design.md."""  # tools/write_path_trees.py
import json
from pathlib import Path

def B(attr, v, pct=False):
    return {"attr": attr, "v": v, "op": 1 if pct else 0}

def node(id, title, desc, x, y, size=0, bonus=None, tags=None, start=False, col="ebd93b"):
    return {
        "id": id, "title": title, "desc": desc, "x": float(x), "y": float(y),
        "size": size, "bonus": bonus or [], "links": [], "one": [],
        "tags": tags or [], "start": start, "col": col,
    }

def chain(nodes, ids):
    for a, b in zip(ids, ids[1:]):
        nodes[a]["links"].append(b)
        nodes[b]["links"].append(a)

def tree(key, name, start_id, start, branches, col_start, extras=()):
    by = {}
    s = node(start_id, start[0], start[1], 0, 0, size=2, bonus=start[2], start=True, col=col_start)
    by[start_id] = s
    heads = []
    def run(br, after=None):
        prev = after
        for n in br:
            by[n["id"]] = n
            if prev:
                by[prev]["links"].append(n["id"])
                n["links"].append(prev)
            prev = n["id"]
    for br in branches:
        heads.append(br[0]["id"])
        run(br)
    for h in heads:
        s["links"].append(h)
        by[h]["links"].append(start_id)
    # (2026-11-29) each arm grows: a sprig of three off its fourth node, and a mastery road of four past its capstone
    for after, br in extras:
        run(br, after)
    return {
        "name": name,
        # one capstone at first; a second once KEY2 of this tree's nodes are learnt, the third at KEY3
        "limits": {"Keystone": [0, 20, 32]},
        "nodes": list(by.values()),
    }

STEP = 56

def branch(prefix, title_col, xs, ys, rows):
    """rows: list of (suffix, title, desc, size, bonus) size 2 tagged Keystone."""
    out = []
    for i, (suf, title, desc, size, bonus) in enumerate(rows):
        tags = ["Keystone"] if size == 2 else []
        out.append(node(f"{prefix}_{suf}", title, desc, xs(i), ys(i), size=size, bonus=bonus, tags=tags, col=title_col))
    return out

# a Y: start at the origin, three arms up-left, up, and up-right on the book page.
# ImGui +y is down, so "up the page" is negative y. 45° keeps Left/Right on the d-pad.
def up_right(i):
    d = i + 1
    return d * STEP, -d * STEP
def up_mid(i):
    return 0, -(i + 1) * STEP
def up_left(i):
    d = i + 1
    return -d * STEP, -d * STEP

# a sprig leaves an arm's fourth node away from the other arms: the right arm's goes right, the left arm's left, the
# middle arm's (from its fifth step's height) up and to the right between the two
def sprig_right(i):
    return (4 + i + 1) * STEP, -4 * STEP
def sprig_left(i):
    return -(4 + i + 1) * STEP, -4 * STEP
def sprig_mid(i):
    return (i + 1) * STEP * 0.75, -(4 + (i + 1) * 0.75) * STEP - STEP * 0.25
def past(direction):
    return lambda i: direction(i + 6)

def more(prefix, col, arm, direction, sprig_dir, sprig, road):
    """An arm's sprig (off <prefix>_<arm>4) and its mastery road (past <prefix>_<arm>6). rows as branch(), ids given whole."""
    def build(rows, where, mastery):
        out = []
        for i, (suf, title, desc, size, bonus) in enumerate(rows):
            x, y = where(i)
            tags = ["Mastery"] if (size == 2 and mastery) else []
            out.append(node(f"{prefix}_{suf}", title, desc, x, y, size=size, bonus=bonus, tags=tags, col=col))
        return out
    return [(f"{prefix}_{arm}4", build(sprig, sprig_dir, False)), (f"{prefix}_{arm}6", build(road, past(direction), True))]

def series(col, direction, rows, prefix):
    def xs(i):
        return direction(i)[0]
    def ys(i):
        return direction(i)[1]
    return branch(prefix, col, xs, ys, rows)

# ---- Knight (key warrior) --------------------------------------------------------------------------------
knight = tree("warrior", "Knight", "warrior",
    ("Knight", "A practiced stance: harder blows and a little more blood to spend.",
     [B("damage", 2.0), B("health", 4.0)]),
    [
        series("c45c26", up_right, [
            ("might1", "Deeper Cut", "Your blows bite deeper.", 0, [B("damage", 0.08, True)]),
            ("might2", "Quick Hands", "You recover into the next swing sooner.", 0, [B("attack_speed", 0.08, True)]),
            ("might3", "Guard Break", "Hits shake a stance harder.", 0, [B("posture_damage", 0.12, True)]),
            ("might4", "Planted Hit", "A blow that lands also shoves.", 1, [B("damage", 0.12, True), B("knockback", 0.15, True)]),
            ("might5", "Through Plate", "More of a blow ignores armour.", 0, [B("armor_pierce", 0.08, True)]),
            ("might6", "Breaker", "You crack a guard open and the blow hits harder.", 2, [B("damage", 0.15, True), B("posture_damage", 0.20, True)]),
        ], "w"),
        series("6a8ad0", up_mid, [
            ("guard1", "Long Breath", "More stamina to spend.", 0, [B("stamina", 10.0)]),
            ("guard2", "Padded Coat", "A little less of every blow reaches you.", 0, [B("damage_reduction", 0.04, True)]),
            ("guard3", "Set Feet", "You are harder to shove.", 0, [B("knock_resist", 0.15, True)]),
            ("guard4", "Mail", "Armour sits better and stamina comes back.", 1, [B("armor", 2.0), B("stamina_regen", 0.10, True)]),
            ("guard5", "Steady Head", "Stuns and chills bite less.", 0, [B("stun_armor", 0.12, True)]),
            ("guard6", "Bulwark", "Less harm, and more of you to take it.", 2, [B("damage_reduction", 0.08, True), B("health", 0.10, True)]),
        ], "w"),
        series("a03030", up_left, [
            ("wound1", "First Blood", "Blows sometimes open a bleed.", 0, [B("bleed_chance", 0.12, True)]),
            ("wound2", "Bind Wounds", "Healing mends you a little more.", 0, [B("heal_received", 0.12, True)]),
            ("wound3", "Take It Back", "A share of the harm you deal returns as health.", 0, [B("lifesteal", 0.04, True)]),
            ("wound4", "Open Veins", "Bleeding is a habit of your blade.", 1, [B("bleed_chance", 0.16, True)]),
            ("wound5", "Cornered", "The lower you are, the harder you hit.", 0, [B("rage", 0.20, True)]),
            ("wound6", "Last Blood", "Low health hits harder still, and more of the harm comes back.", 2, [B("rage", 0.25, True), B("lifesteal", 0.06, True)]),
        ], "w"),
    ], "ebd93b",
    extras=(
        more("w", "c45c26", "might", up_right, sprig_right, [
            ("might_s1", "Finish It", "Foes on their last legs take harder blows.", 0, [B("execute", 0.10, True)]),
            ("might_s2", "Heavy Arm", "Your blows shove and shake a stance.", 0, [B("knockback", 0.10, True), B("posture_damage", 0.08, True)]),
            ("might_s3", "Headsman", "The last blow is the hardest one.", 1, [B("execute", 0.15, True), B("crit_damage", 0.10, True)]),
        ], [
            ("might7", "Opening Blow", "The first blow on an unhurt foe hits harder.", 0, [B("first_strike", 0.12, True)]),
            ("might8", "Long Swing", "The next swing comes sooner still.", 0, [B("attack_speed", 0.06, True)]),
            ("might9", "Sunder", "Armour splits under your blows.", 1, [B("armor_pierce", 0.10, True), B("damage", 0.06, True)]),
            ("might10", "Warbringer", "Every foe felled gives you breath for the next, and your blows hit harder.", 2, [B("damage", 0.10, True), B("kill_stamina", 10.0)]),
        ])
        + more("w", "6a8ad0", "guard", up_mid, sprig_mid, [
            ("guard_s1", "Shield Arm", "A raised guard lets less of a blow through.", 0, [B("guard", 0.10, True)]),
            ("guard_s2", "Quick Guard", "The moment for a parry lasts longer.", 0, [B("parry", 0.15, True)]),
            ("guard_s3", "Wall", "Little gets through your guard, and less moves you.", 1, [B("guard", 0.12, True), B("knock_resist", 0.10, True)]),
        ], [
            ("guard7", "Worn Plate", "Armour weighs on you less.", 0, [B("burden", 0.15, True)]),
            ("guard8", "Deep Chest", "More health to lose.", 0, [B("health", 6.0)]),
            ("guard9", "Mending Flesh", "Your wounds close faster on their own, and healing does more.", 1, [B("regen", 0.25, True), B("heal_received", 0.08, True)]),
            ("guard10", "Iron Keep", "Plate sits on you like a coat, and turns more aside.", 2, [B("burden", 0.20, True), B("armor", 2.0)]),
        ])
        + more("w", "a03030", "wound", up_left, sprig_left, [
            ("wound_s1", "Red Harvest", "A foe felled gives a little health back.", 0, [B("kill_heal", 1.0)]),
            ("wound_s2", "Thick Blood", "More of you to bleed.", 0, [B("health", 0.06, True)]),
            ("wound_s3", "Reaver", "Each kill feeds you, and your blade opens wounds.", 1, [B("kill_heal", 2.0), B("bleed_chance", 0.08, True)]),
        ], [
            ("wound7", "Bloodied", "Hurt, you hit harder.", 0, [B("rage", 0.10, True)]),
            ("wound8", "Hard to Kill", "A little less of everything reaches you.", 0, [B("damage_reduction", 0.05, True)]),
            ("wound9", "Blood Price", "Your blows give health back and find the weak place more often.", 1, [B("lifesteal", 0.04, True), B("crit_chance", 0.04, True)]),
            ("wound10", "Deathless", "Your wounds close fast, and the nearer death the harder you hit.", 2, [B("regen", 0.50, True), B("rage", 0.15, True)]),
        ])
    ))

# ---- Ranger ---------------------------------------------------------------------------------------------
ranger = tree("ranger", "Ranger", "ranger_1",
    ("Ranger", "The bow comes up quicker and the shot hits harder.",
     [B("arrow_damage", 0.08, True), B("draw_speed", 0.08, True)]),
    [
        series("4a8a50", up_right, [
            ("shot1", "Heavier Shaft", "Arrows hit harder.", 0, [B("arrow_damage", 0.08, True)]),
            ("shot2", "True Flight", "Arrows fly faster.", 0, [B("arrow_speed", 0.10, True)]),
            ("shot3", "Nocked", "The string comes back sooner.", 0, [B("draw_speed", 0.10, True)]),
            ("shot4", "Spent Shafts", "Sometimes the arrow is still yours after the shot.", 1, [B("arrow_return", 0.15, True)]),
            ("shot5", "Split Nock", "A second arrow sometimes flies with the first.", 0, [B("multishot", 0.10, True)]),
            ("shot6", "Twin Flight", "Two arrows more often, and they hit harder.", 2, [B("multishot", 0.15, True), B("arrow_damage", 0.12, True)]),
        ], "r"),
        series("8a6a3a", up_mid, [
            ("hunt1", "Downwind", "Sneaking, creatures notice you later.", 0, [B("stealth", 0.08, True)]),
            ("hunt2", "Easy Stride", "You move a little quicker.", 0, [B("speed", 0.05, True)]),
            ("hunt3", "Drawn Walk", "You keep more speed with a bow drawn.", 0, [B("use_move", 0.12, True)]),
            ("hunt4", "Quiet Draw", "Harder to spot, and you still walk with the string back.", 1, [B("stealth", 0.12, True), B("use_move", 0.10, True)]),
            ("hunt5", "Pack Light", "The load on your back counts for less.", 0, [B("weight", -0.04, True)]),
            ("hunt6", "Soft Step", "Very hard to notice, and quicker on your feet.", 2, [B("stealth", 0.15, True), B("speed", 0.06, True)]),
        ], "r"),
        series("6ab04a", up_left, [
            ("gift1", "Finders", "Drops come a little more often.", 0, [B("luck", 0.08, True)]),
            ("gift2", "High Step", "You jump a little higher.", 0, [B("jump", 0.08, True)]),
            ("gift3", "Trail Sense", "You step a little higher over the land.", 0, [B("step", 1.0)]),
            ("gift4", "Full Bag", "Luckier finds, and you learn a little faster.", 1, [B("luck", 0.10, True), B("xp_gain", 0.10, True)]),
            ("gift5", "Long Draught", "Good potions and spells last longer on you.", 0, [B("effect_duration", 0.10, True)]),
            ("gift6", "Root the Foe", "You learn Entangle, and luck still favours you.", 2, [B("grant_spell.entangle", 1.0), B("luck", 0.08, True)]),
        ], "r"),
    ], "6ac08a",
    extras=(
        more("r", "4a8a50", "shot", up_right, sprig_right, [
            ("shot_s1", "Long Sight", "Arrows from far off hit harder.", 0, [B("far_shot", 0.10, True)]),
            ("shot_s2", "Fletcher", "Arrows fly a little faster and hit a little harder.", 0, [B("arrow_speed", 0.06, True), B("arrow_damage", 0.04, True)]),
            ("shot_s3", "Marksman", "The long shot is your shot.", 1, [B("far_shot", 0.15, True), B("crit_chance", 0.05, True)]),
        ], [
            ("shot7", "First Arrow", "An arrow into an unhurt foe hits harder.", 0, [B("first_strike", 0.15, True)]),
            ("shot8", "Deep Quiver", "More arrows are still yours after the shot.", 0, [B("arrow_return", 0.10, True)]),
            ("shot9", "Hail", "A second arrow more often, and the string comes back sooner.", 1, [B("multishot", 0.10, True), B("draw_speed", 0.08, True)]),
            ("shot10", "Storm of Shafts", "Every foe felled gives you breath for the next, and arrows hit harder.", 2, [B("arrow_damage", 0.15, True), B("kill_stamina", 10.0)]),
        ])
        + more("r", "8a6a3a", "hunt", up_mid, sprig_mid, [
            ("hunt_s1", "Soft Landing", "Falls hurt less.", 0, [B("fall_soft", 0.25, True)]),
            ("hunt_s2", "Tumble", "A roll costs less stamina.", 0, [B("roll_cost", 0.12, True)]),
            ("hunt_s3", "Windrunner", "Quicker on your feet, and your breath comes back sooner.", 1, [B("speed", 0.04, True), B("stamina_regen", 0.12, True)]),
        ], [
            ("hunt7", "Ambush", "Sneaking, your blows and arrows hit harder.", 0, [B("backstab", 0.15, True)]),
            ("hunt8", "Deep Lungs", "More stamina to spend.", 0, [B("stamina", 12.0)]),
            ("hunt9", "Unseen", "Harder to notice, and the first hit on an unhurt foe is worse for it.", 1, [B("stealth", 0.10, True), B("first_strike", 0.10, True)]),
            ("hunt10", "Wild Heart", "You learn Haste, and your breath comes back sooner.", 2, [B("grant_spell.haste", 1.0), B("stamina_regen", 0.15, True)]),
        ])
        + more("r", "6ab04a", "gift", up_left, sprig_left, [
            ("gift_s1", "Angler", "The water gives up better things.", 0, [B("fishing", 0.15, True)]),
            ("gift_s2", "Hardy", "Your wounds close faster on their own.", 0, [B("regen", 0.20, True)]),
            ("gift_s3", "Beast Kin", "Your called allies hit harder, and healing does more for you.", 1, [B("summon_damage", 0.15, True), B("heal_received", 0.08, True)]),
        ], [
            ("gift7", "Keen Student", "You learn a little faster.", 0, [B("xp_gain", 0.08, True)]),
            ("gift8", "Lucky Find", "A kill sometimes drops its loot twice.", 0, [B("loot_double", 0.08, True)]),
            ("gift9", "Herbalist", "Good potions last longer on you and healing does more.", 1, [B("effect_duration", 0.12, True), B("heal_received", 0.10, True)]),
            ("gift10", "Call of the Wild", "You learn to call a spirit wolf, and your allies hit harder.", 2, [B("grant_spell.familiar", 1.0), B("summon_damage", 0.20, True)]),
        ])
    ))

# ---- Rogue ----------------------------------------------------------------------------------------------
rogue = tree("rogue", "Rogue", "rogue_1",
    ("Rogue", "A cut that finds the gap.",
     [B("crit_chance", 0.04, True), B("attack_speed", 0.05, True)]),
    [
        series("d84a3a", up_right, [
            ("edge1", "Through Cloth", "More of a blow ignores armour.", 0, [B("armor_pierce", 0.08, True)]),
            ("edge2", "Flick", "Cuts come quicker.", 0, [B("attack_speed", 0.08, True)]),
            ("edge3", "Numb", "Blows sometimes slow what they hit.", 0, [B("slow_chance", 0.12, True)]),
            ("edge4", "Through the Seam", "Armour counts for less.", 1, [B("armor_pierce", 0.12, True)]),
            ("edge5", "Thin Pack", "You carry less, so you move a little quicker and a roll costs less.", 0, [B("weight", -0.05, True)]),
            ("edge6", "Grave Oil", "A blow or arrow can poison the undead, and that poison can kill.", 2, [B("poison_chance", 0.18, True), B("venom_undead", 1.0), B("venom_lethal", 1.0)]),
        ], "g"),
        series("4a4a6a", up_mid, [
            ("shad1", "Low Profile", "Sneaking, you are noticed later.", 0, [B("stealth", 0.10, True)]),
            ("shad2", "Slip", "A chance to evade a blow outright.", 0, [B("dodge", 0.04, True)]),
            ("shad3", "Soft Tread", "The load on your back counts for less.", 0, [B("weight", -0.04, True)]),
            ("shad4", "Sidestep", "Harder to hit and harder to see.", 1, [B("dodge", 0.06, True), B("stealth", 0.08, True)]),
            ("shad5", "Long Stride", "You step a little higher over the land.", 0, [B("step", 1.0)]),
            ("shad6", "Ghost Cut", "You duck more blows and cut faster.", 2, [B("dodge", 0.08, True), B("attack_speed", 0.10, True)]),
        ], "g"),
        series("d8a04a", up_left, [
            ("fort1", "Telling Blow", "Critical hits a little more often.", 0, [B("crit_chance", 0.05, True)]),
            ("fort2", "Meaner Crit", "Those hits hurt more.", 0, [B("crit_damage", 0.10, True)]),
            ("fort3", "Loaded Draw", "Luckier finds from a kill.", 0, [B("luck", 0.08, True)]),
            ("fort4", "Loaded Dice", "Luckier, and more criticals.", 1, [B("luck", 0.10, True), B("crit_chance", 0.05, True)]),
            ("fort5", "Long Run", "More stamina to spend.", 0, [B("stamina", 8.0)]),
            ("fort6", "High Stakes", "Criticals hit much harder, and loot comes twice more often.", 2, [B("crit_damage", 0.20, True), B("loot_double", 0.12, True)]),
        ], "g"),
    ], "9a6ad8",
    extras=(
        more("g", "d84a3a", "edge", up_right, sprig_right, [
            ("edge_s1", "Hamstring", "Your cuts slow what they hit more often.", 0, [B("slow_chance", 0.10, True)]),
            ("edge_s2", "Bleeder", "Your cuts sometimes open a bleed.", 0, [B("bleed_chance", 0.12, True)]),
            ("edge_s3", "Coated Blade", "Poison on the edge, and the edge finds the seam.", 1, [B("poison_chance", 0.15, True), B("armor_pierce", 0.06, True)]),
        ], [
            ("edge7", "Cut Deep", "Your blows bite deeper.", 0, [B("damage", 0.08, True)]),
            ("edge8", "Finisher", "Foes on their last legs take harder blows.", 0, [B("execute", 0.12, True)]),
            ("edge9", "Twist the Knife", "Criticals hurt more, and wounds stay open.", 1, [B("crit_damage", 0.15, True), B("bleed_chance", 0.10, True)]),
            ("edge10", "Kingsbane", "The weakened die quickly, and your poison finds them often.", 2, [B("execute", 0.15, True), B("poison_chance", 0.12, True)]),
        ])
        + more("g", "4a4a6a", "shad", up_mid, sprig_mid, [
            ("shad_s1", "Knife in the Dark", "Sneaking, your blows and arrows hit harder.", 0, [B("backstab", 0.15, True)]),
            ("shad_s2", "Roll With It", "A roll costs less stamina.", 0, [B("roll_cost", 0.15, True)]),
            ("shad_s3", "Marked", "From the shadows, the first hit is the worst one.", 1, [B("backstab", 0.20, True), B("first_strike", 0.10, True)]),
        ], [
            ("shad7", "Light Landing", "Falls hurt much less.", 0, [B("fall_soft", 0.30, True)]),
            ("shad8", "Fade", "Sneaking, you are noticed later still.", 0, [B("stealth", 0.12, True)]),
            ("shad9", "Quicksilver", "Quicker on your feet and harder to hit.", 1, [B("speed", 0.05, True), B("dodge", 0.04, True)]),
            ("shad10", "Smoke and Shadow", "You learn Invisibility, and every kill gives you breath to slip away.", 2, [B("grant_spell.invisibility", 1.0), B("kill_stamina", 12.0)]),
        ])
        + more("g", "d8a04a", "fort", up_left, sprig_left, [
            ("fort_s1", "Pickings", "A kill sometimes drops its loot twice.", 0, [B("loot_double", 0.06, True)]),
            ("fort_s2", "Quick Learner", "You learn a little faster.", 0, [B("xp_gain", 0.08, True)]),
            ("fort_s3", "Charmed Life", "Luck turns a blow aside now and then, and fills your pockets.", 1, [B("dodge", 0.04, True), B("luck", 0.06, True)]),
        ], [
            ("fort7", "Killer's Calm", "A foe felled gives a little health back.", 0, [B("kill_heal", 1.0)]),
            ("fort8", "Sharp Odds", "Critical hits more often.", 0, [B("crit_chance", 0.06, True)]),
            ("fort9", "Blood Money", "Your blows give health back, and luck stays with you.", 1, [B("lifesteal", 0.04, True), B("luck", 0.08, True)]),
            ("fort10", "Jackpot", "Criticals hit hardest of all, and each kill feeds you.", 2, [B("crit_damage", 0.25, True), B("kill_heal", 2.0)]),
        ])
    ))

# ---- Mage -----------------------------------------------------------------------------------------------
mage = tree("mage", "Mage", "mage",
    ("Mage", "A deeper breath before the word.",
     [B("mana", 10.0), B("mana_regen", 0.08, True)]),
    [
        series("ff7a2a", up_right, [
            ("fire1", "Hotter Spark", "Fire spells hit harder.", 0, [B("spell_power.fire", 0.12, True)]),
            ("fire2", "Bright Core", "More mana to spend on the next word.", 0, [B("mana", 8.0)]),
            ("fire3", "Roaring Word", "Fire spells hit harder still.", 0, [B("spell_power.fire", 0.18, True)]),
            ("fire4", "Searing Word", "Fire spells bite, and mana comes back.", 1, [B("spell_power.fire", 0.10, True), B("mana_regen", 0.08, True)]),
            ("fire5", "Short Recite", "Spells ready a little sooner.", 0, [B("cooldown", 0.06, True)]),
            ("fire6", "The Great Spark", "You learn Fireball, and fire spells hit harder.", 2, [B("grant_spell.fireball", 1.0), B("spell_power.fire", 0.15, True)]),
        ], "m"),
        series("8ad8ff", up_mid, [
            ("frost1", "Cold Word", "Frost spells hit harder.", 0, [B("spell_power.frost", 0.12, True)]),
            ("frost2", "Iced Veins", "You take a little less from spells.", 0, [B("spell_resist", 0.06, True)]),
            ("frost3", "Biting Cold", "Frost spells hit harder still.", 0, [B("spell_power.frost", 0.18, True)]),
            ("frost4", "Ice Mail", "You take less from spells, and frost bites.", 1, [B("spell_resist", 0.08, True), B("spell_power.frost", 0.10, True)]),
            ("frost5", "Quick Tongue", "Spells leave your mouth sooner.", 0, [B("cast_time", 0.06, True)]),
            ("frost6", "Shatter", "You learn Ice Nova, and frost spells hit harder.", 2, [B("grant_spell.icenova", 1.0), B("spell_power.frost", 0.15, True)]),
        ], "m"),
        series("9a6ad8", up_left, [
            ("word1", "Louder Word", "Spells of every school hit a little harder.", 0, [B("spell_power", 0.08, True)]),
            ("word2", "Steady Breath", "Mana returns a little faster.", 0, [B("mana_regen", 0.10, True)]),
            ("word3", "Full Lungs", "More mana to spend.", 0, [B("mana", 15.0)]),
            ("word4", "Afterglow", "Healing past full becomes a ward, and mana returns faster.", 1, [B("overheal", 0.10, True), B("mana_regen", 0.12, True)]),
            ("word5", "Called Aid", "Summoned allies hit harder.", 0, [B("summon_damage", 0.15, True)]),
            ("word6", "Hearth Ward", "You learn Stoneskin, and all spells hit a little harder.", 2, [B("grant_spell.stoneskin", 1.0), B("spell_power", 0.10, True)]),
        ], "m"),
    ], "6a8ad8",
    extras=(
        more("m", "ff7a2a", "fire", up_right, sprig_right, [
            ("fire_s1", "Wild Surge", "Now and then a spell strikes half again as hard.", 0, [B("spell_crit", 0.08, True)]),
            ("fire_s2", "Cheap Spark", "Spells cost a little less mana.", 0, [B("spell_cost", 0.06, True)]),
            ("fire_s3", "Wildfire", "Spells surge more often, and fire hits harder.", 1, [B("spell_crit", 0.10, True), B("spell_power.fire", 0.08, True)]),
        ], [
            ("fire7", "Kindled Soul", "A foe felled gives mana back.", 0, [B("kill_mana", 3.0)]),
            ("fire8", "Storm Tongue", "Storm spells hit harder.", 0, [B("spell_power.storm", 0.15, True)]),
            ("fire9", "Thunderhead", "You learn Chain Lightning, and storm spells hit harder.", 1, [B("grant_spell.chainlight", 1.0), B("spell_power.storm", 0.10, True)]),
            ("fire10", "Cataclysm", "Spells surge often, and every school hits harder.", 2, [B("spell_crit", 0.12, True), B("spell_power", 0.08, True)]),
        ])
        + more("m", "8ad8ff", "frost", up_mid, sprig_mid, [
            ("frost_s1", "Mana Skin", "Some of the harm you take is paid in mana while you have it.", 0, [B("mana_shield", 0.10, True)]),
            ("frost_s2", "War Caster", "Armour weighs on you and your spells less.", 0, [B("burden", 0.25, True)]),
            ("frost_s3", "Frozen Aegis", "More harm goes to your mana, and less reaches you at all.", 1, [B("mana_shield", 0.12, True), B("damage_reduction", 0.04, True)]),
        ], [
            ("frost7", "Deep Winter", "Frost spells hit harder again.", 0, [B("spell_power.frost", 0.14, True)]),
            ("frost8", "Still Mind", "Long spells take less time to speak.", 0, [B("cast_time", 0.08, True)]),
            ("frost9", "Glacial Poise", "Spells ready sooner, and others' spells hurt you less.", 1, [B("cooldown", 0.08, True), B("spell_resist", 0.06, True)]),
            ("frost10", "Heart of Winter", "You learn Ward, and more of the harm you take goes to your mana.", 2, [B("grant_spell.ward", 1.0), B("mana_shield", 0.10, True)]),
        ])
        + more("m", "9a6ad8", "word", up_left, sprig_left, [
            ("word_s1", "Green Word", "Life spells do more.", 0, [B("spell_power.life", 0.15, True)]),
            ("word_s2", "Mender", "Healing does more for you.", 0, [B("heal_received", 0.10, True)]),
            ("word_s3", "Lifebinder", "You learn Regrowth, and life spells do more.", 1, [B("grant_spell.regrowth", 1.0), B("spell_power.life", 0.10, True)]),
        ], [
            ("word7", "Frugal Word", "Spells cost less mana.", 0, [B("spell_cost", 0.08, True)]),
            ("word8", "Dark Study", "Necromancy does more.", 0, [B("spell_power.death", 0.15, True)]),
            ("word9", "Wellspring", "A deeper well, and each foe felled tops it up.", 1, [B("mana", 20.0), B("kill_mana", 2.0)]),
            ("word10", "Archon", "Spells cost much less, and mana pours back.", 2, [B("spell_cost", 0.10, True), B("mana_regen", 0.15, True)]),
        ])
    ))

out = {"trees": {"warrior": knight, "ranger": ranger, "rogue": rogue, "mage": mage}}

def main():
    root = Path(__file__).resolve().parents[1]
    dest = root / "data" / "skilltree.json"
    dest.write_text(json.dumps(out, indent=2) + "\n", encoding="utf-8")
    n = {k: len(t["nodes"]) for k, t in out["trees"].items()}
    print(f"wrote {dest} {n}")

if __name__ == "__main__":
    main()
