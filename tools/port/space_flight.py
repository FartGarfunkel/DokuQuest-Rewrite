#!/usr/bin/env python3
"""tools/port/space_flight.py — the numbers for flying where nothing holds you up (sim/flight_model.h): the suit's packs out
round the ship (sim/space_move.cpp) and the ship's free flight to come. Writes data/space/flight.json, the packs' lines and
the pack tech in data/items.json, their recipes, sells and pictures (idempotent; run alone: python3 tools/port/space_flight.py [data]).

Units: blocks a second (speeds), blocks a second each second (accel, brake, floor), seconds (settle), fuel a second (burn:
the pack's tank is seconds of burn at home; dampBurn is the share of burn while the dampers pull their hardest).

Where the numbers come from (docs/research/OPEN_SPACE_NOTES.md 2.3 and 2.7, SUIT_AIR_PACK_NOTES.md 5.2 and 7.2):
  * the suit in no gravity: a push in any of six ways round the look, about a second to top speed; let go and the
    dampers stop you in half a second to a second; boost (sprint) to about one and a half times as fast for double burn
  * the jetpack is a gravity pack, the gentler of the two in no gravity; the thruster pack is the zero-gravity one,
    quicker and firmer. Floating, neither runs out (the owner: infinite in zero gravity); "burn" is kept for the ship
  * the ship (not wired yet): the open-space reference's space thrust, cruise and boost scaled to our orbit bubble
    (cruise 60, boost 150), its three handling classes

The jetpack where there's gravity (sim/jetpack.h; its "jetpack" numbers): a short boost from a small tank (2.75 s of
burn) that fills itself again on the ground; floating in no gravity it never runs out. Its pack tech (Player::tech's
three pack sockets, fitted in the tablet's Tech tab): each item's "packTech" multiplies the tank, the
burn, the launch kick and the refill, or lets the tank fill in the air, or speeds your energy's recovery:
  * Jet Tuning Mk1-4: the open-space reference's four jetpack upgrade classes, the middle of each one's rolled ranges (its
    tank a multiplier, as the reference's: x1-1.5 for the first class up to x2-2.35 for the best)
  * the Reserve Pump: a little more tank, a quicker refill, and your energy comes back faster
  * the Updraft Recycler: the tank fills in the air too (not while it burns)
Their pictures are the tech chips' (tools/port/tech_chips.py paint: the pack's iron case, gold contacts, a lens of the
pack's gem in the class colour, a mark of what it does). Made at the ship's fabricator, each Mk from the metals of the
world it waits for (the oxygen tanks' path: home, the Moon, Rust, then the far worlds); the waystation sells the first.
Also the packs' tanks (2.75 s) and their lines, and the pack canister's (mirrored in tools/port/space_suit.py)."""
import json, pathlib, sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from tech_chips import paint as paint_chip

MODELS = {
    # the suit's packs, worn in the cape slot (a pack's "pack": {"flight": key} picks another)
    'suit_jet':      {'accel': 6.0, 'top': 7.0, 'boostAccel': 11.0, 'boostTop': 11.0, 'brake': 11.0, 'settle': 0.15, 'floor': 2.0,
                      'burn': 0.3, 'boostBurn': 2.0, 'dampBurn': 0.5},
    'suit_thruster': {'accel': 9.0, 'top': 9.0, 'boostAccel': 16.0, 'boostTop': 15.0, 'brake': 16.0, 'settle': 0.12, 'floor': 2.5,
                      'burn': 1.0, 'boostBurn': 2.0, 'dampBurn': 0.5},
    # the ship's free flight, by handling (for when it comes: sim/flight_model.h)
    'ship_light':    {'accel': 27.0, 'top': 60.0, 'boostAccel': 70.0, 'boostTop': 160.0, 'brake': 30.0, 'settle': 0.6, 'floor': 5.0,
                      'burn': 1.0, 'boostBurn': 4.0, 'dampBurn': 0.3},
    'ship_standard': {'accel': 13.0, 'top': 60.0, 'boostAccel': 62.0, 'boostTop': 150.0, 'brake': 20.0, 'settle': 0.8, 'floor': 4.0,
                      'burn': 1.0, 'boostBurn': 4.0, 'dampBurn': 0.3},
    'ship_heavy':    {'accel': 10.0, 'top': 55.0, 'boostAccel': 50.0, 'boostTop': 135.0, 'brake': 14.0, 'settle': 1.0, 'floor': 3.0,
                      'burn': 1.0, 'boostBurn': 4.0, 'dampBurn': 0.3},
}

# the jetpack where there's gravity (sim/jetpack.h JetModel): seconds of burn, b/s, b/s each second
JETPACK = {
    'tank': 2.75, 'minLight': 0.5,                    # the tank; what lighting it needs
    'kick': 56.0, 'kickTime': 0.4,                    # the ignition kick on top of the push, and how long
    'hold': 34.0, 'climb': 12.0,                      # the push while held (gravity is 28), the climb's top speed
    'airAccel': 14.0, 'airTop': 6.0,                  # steering through the air while it burns
    'sideBurn': 2.5, 'freeRange': 3.0, 'hover': 0.6,  # the burn with the stick fully over; hops this near the ground free; hovering's
    'refill': 0.5, 'refillAir': 0.25, 'refillShip': 5.0,   # a second's refill on the ground, in the air (Updraft Recycler), aboard x
    'airlessKick': 1.75, 'airlessHold': 1.33, 'airlessAir': 1.5,   # an airless world: a harder kick, push and steering
    # the Leap Jets (legs tech): the window after leaving the ground, the tank it needs, the throw, its boost and drift
    'leapWindow': 0.3, 'leapMin': 1.0, 'leapImpulse': 5.0, 'leapUp': 4.0, 'leapBoost': 40.0, 'leapBoostTime': 0.25,
    'leapDrift': 16.0, 'leapTop': 14.0, 'leapTime': 2.0, 'leapHeight': 3.0, 'leapBoostBurn': 6.0, 'leapDriftBurn': 1.0,
}
TANK = JETPACK['tank']

DESC = {
    'jetpack': 'Worn in the cape slot. Where there is gravity, hold jump in the air for a short boost (%g s in its tank; with sneak '
               'held too it hovers you), and the tank fills itself again once you are down. Floating in no gravity it flies you every '
               'way you push, stops you when you let go (tap sneak twice for drift) and never runs out. Pack tech makes it better.' % TANK,
    'thruster_pack': 'Worn in the cape slot. Floating in no gravity it flies you every way you push, quicker than a jetpack, stops you '
                     'when you let go (tap sneak twice for drift) and never runs out. Too weak to lift you where there is gravity.',
    'pack_canister': 'Fuel for a pack, used from your hand: it fills a jetpack\'s tank at once. The tank fills itself on the ground, '
                     'and floating in no gravity it never runs out.',
}

# the pack tech: key, name, the pack picture its lens is from (the class colour), its mark, what it does ("packTech"),
# recipe, ship level (repair) it waits for, price at the waystation (0: made only), rarity, description
FLAME = [(13, 18), (12, 19), (14, 19), (12, 20), (14, 20), (11, 21), (15, 21), (12, 22), (13, 22), (14, 22), (13, 20)]
def pips(n):   # the Mk, a pip each up the right of the mark
    return [(x, 22 - 2 * i) for i in range(n) for x in (18, 19)]
PUMP = [(12, 18), (13, 18), (14, 18), (11, 19), (15, 19), (11, 20), (15, 20), (11, 21), (15, 21), (12, 22), (13, 22), (14, 22),
        (18, 19), (17, 20), (18, 20), (19, 20), (18, 21)]
UPDRAFT = [(13, 18), (12, 19), (13, 19), (14, 19), (13, 20), (13, 21), (13, 22),
           (17, 19), (16, 20), (17, 20), (18, 20), (17, 21), (17, 22), (14, 22), (15, 22), (16, 22)]
PACK_TECH = [
 ('jet_tuning_1', 'Jet Tuning Mk1', 'lapis_lazuli', FLAME + pips(1), {'tank': 1.25, 'burn': 0.925, 'launch': 1.0, 'refill': 1.03},
  {'shape': ['ICI', 'RBR', 'ICI'], 'key': {'I': 'iron_ingot', 'C': 'copper_ingot', 'R': 'redstone', 'B': 'circuit_board'}}, 3, 40, 'uncommon',
  'Pack tech: a bigger burn chamber. The tank holds 25% more, the burn 7.5% gentler, the tank fills 3% faster.'),
 ('jet_tuning_2', 'Jet Tuning Mk2', 'emerald', FLAME + pips(2), {'tank': 1.33, 'burn': 0.875, 'launch': 1.03, 'refill': 1.10},
  {'shape': ['MGM', 'CBC', 'MGM'], 'key': {'M': 'moonsilver_ingot', 'G': 'moon_garnet', 'C': 'copper_ingot', 'B': 'circuit_board'}}, 4, 70, 'rare',
  'Pack tech: Moon-metal jets. The tank holds 33% more, the burn 12.5% gentler, a 3% harder launch, the tank fills 10% faster.'),
 ('jet_tuning_3', 'Jet Tuning Mk3', 'amethyst_shard', FLAME + pips(3), {'tank': 1.85, 'burn': 0.825, 'launch': 1.055, 'refill': 1.20},
  {'shape': ['FSF', 'SLS', 'FSF'], 'key': {'F': 'ferrospar_ingot', 'S': 'sunbrass_ingot', 'L': 'logic_core'}}, 5, 0, 'epic',
  'Pack tech: a ferrospar burn chamber. The tank holds 85% more, the burn 17.5% gentler, a 5.5% harder launch, the tank fills 20% faster.'),
 ('jet_tuning_4', 'Jet Tuning Mk4', 'blaze_powder', FLAME + pips(4), {'tank': 2.18, 'burn': 0.80, 'launch': 1.10, 'refill': 1.25},
  {'shape': ['ONO', 'NLN', 'ONO'], 'key': {'O': 'fire_opal', 'N': 'nebulite_shard', 'L': 'logic_core'}}, 7, 0, 'epic',
  'Pack tech: the finest jets. The tank holds more than twice as much (x2.18), the burn 20% gentler, a 10% harder launch, the tank fills 25% faster.'),
 ('jet_reserve', 'Reserve Pump', 'diamond', PUMP, {'tank': 1.1, 'refill': 1.10, 'energyRegen': 0.4, 'energy': 0.1},
  {'shape': ['IPI', 'CBC', 'IPI'], 'key': {'I': 'iron_ingot', 'P': 'pack_canister', 'C': 'copper_ingot', 'B': 'circuit_board'}}, 3, 45, 'uncommon',
  'Pack tech: a small reserve tank and pump. The tank holds 10% more, the tank fills 10% faster, and your energy comes back 40% faster (10% more of it).'),
 ('jet_updraft', 'Updraft Recycler', 'echo_shard', UPDRAFT, {'airRefill': True},
  {'shape': ['GFG', 'MLM', 'GFG'], 'key': {'G': 'moon_garnet', 'F': 'feather', 'M': 'moonsilver_ingot', 'L': 'logic_core'}}, 4, 60, 'rare',
  'Pack tech: catches the air you fall through. The jetpack\'s tank fills in the air too (slowly, and not while it burns).'),
]


def main(d):
    d = pathlib.Path(d)
    out = {'_about': 'sim/flight_model.h: thrust, dampening and boost where nothing holds you up; sim/jetpack.h: the jetpack where '
                     'there is gravity (tools/port/space_flight.py)',
           'models': MODELS, 'jetpack': JETPACK}
    (d / 'space' / 'flight.json').write_text(json.dumps(out, indent=1) + '\n')
    # the packs' tanks and lines, the canister's
    p = d / 'items.json'
    items = json.loads(p.read_text())
    for k, t in DESC.items():
        if k in items: items[k]['desc'] = t
    for k in ('jetpack', 'thruster_pack'):
        if k in items and isinstance(items[k].get('pack'), dict): items[k]['pack']['tank'] = TANK
    # the pack tech
    for key, name, gem, mark, pt, rec, lvl, price, rarity, desc in PACK_TECH:
        paint_chip(d, key, gem, mark)
        items[key] = {'key': key, 'name': name, 'maxStack': 1, 'icon': key, 'rarity': rarity, 'packTech': pt, 'desc': desc}
    p.write_text(json.dumps(items, separators=(',', ':'), ensure_ascii=False))
    # made at the ship's fabricator once the repairs reach their world
    rj = json.loads((d / 'recipes.json').read_text()); rs = rj['recipes']
    was = {r['out']: r['idx'] for r in rs if isinstance(r, dict) and r.get('packTech') and 'idx' in r}   # (their places kept)
    rs[:] = [r for r in rs if not (isinstance(r, dict) and r.get('packTech'))]
    idx = max([r.get('idx', 0) for r in rs if isinstance(r, dict)] + list(was.values())) + 1
    for key, _, _, _, _, rec, lvl, *_ in PACK_TECH:
        r = {'out': key, 'n': 1, 'h': 3, 'w': 3, 'idx': was.get(key, idx), 'packTech': True, 'fabricator': True, 'shipLevel': lvl, 'group': 'armor'}
        if key not in was: idx += 1
        r.update(rec); rs.append(r)
    (d / 'recipes.json').write_text(json.dumps(rj, separators=(',', ':'), ensure_ascii=False))
    # the waystation's terminal sells the first ones
    keys = {k for k, *_ in PACK_TECH}
    st = json.loads((d / 'space/station.json').read_text())
    sells = st['terminal']['sells']
    sells[:] = [s for s in sells if s.get('item', '') not in keys]
    for key, *rest in PACK_TECH:
        if rest[6]: sells.append({'item': key, 'n': 1, 'price': rest[6]})
    (d / 'space/station.json').write_text(json.dumps(st, indent=1, ensure_ascii=False))
    # the pictures made known to the game (as tools/port/tech_chips.py does)
    tj = json.loads((d / 'tiles.json').read_text()); pm = json.loads((d / 'packmap.json').read_text())
    names, files = tj['names'], tj['files']
    tj['res'] += [32] * max(0, tj['count'] - len(tj['res']))
    entry = {e[0]: i for i, e in enumerate(pm)}
    for key in sorted(keys):
        rel = 'textures/item/%s.png' % key
        if key not in names: names[key] = tj['count']; files.append(rel); tj['res'].append(32); tj['count'] += 1
        e = [key, [key], [key]]
        if key in entry: pm[entry[key]] = e
        else: entry[key] = len(pm); pm.append(e)
    (d / 'tiles.json').write_text(json.dumps(tj, separators=(',', ':'), ensure_ascii=False))
    (d / 'packmap.json').write_text(json.dumps(pm, separators=(',', ':'), ensure_ascii=False))
    print('flight.json: %d models and the jetpack; pack lines; %d pack tech' % (len(MODELS), len(PACK_TECH)))


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
