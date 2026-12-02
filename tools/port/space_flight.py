#!/usr/bin/env python3
"""tools/port/space_flight.py — the numbers for flying where nothing holds you up (sim/flight_model.h): the suit's packs out
round the ship (sim/space_move.cpp) and the ship's free flight to come. Writes data/space/flight.json and the two packs'
lines in data/items.json (idempotent; run alone: python3 tools/port/space_flight.py [data]).

Units: blocks a second (speeds), blocks a second each second (accel, brake, floor), seconds (settle), fuel a second (burn:
the pack's tank is seconds of burn at home; dampBurn is the share of burn while the dampers pull their hardest).

Where the numbers come from (docs/research/OPEN_SPACE_NOTES.md 2.3 and 2.7, SUIT_AIR_PACK_NOTES.md 5.2 and 7.2):
  * the suit in no gravity: a push in any of six ways round the look, about a second to top speed; let go and the
    dampers stop you in half a second to a second; boost (sprint) to about one and a half times as fast for double burn
  * the jetpack is a gravity pack: in no gravity its burn is x0.3 (its 20 s canister lasts about a minute of flying)
    and it is the gentler of the two; the thruster pack is the zero-gravity one, quicker and firmer
  * the ship (not wired yet): the open-space reference's space thrust, cruise and boost scaled to our orbit bubble
    (cruise 60, boost 150), its three handling classes"""
import json, pathlib, sys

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

DESC = {
    'jetpack': 'Worn in the cape slot. Hold jump in the air to climb; with sneak held too, hover. In no gravity it flies you every way '
               'you push and stops you when you let go (tap sneak twice for drift). It burns pack canisters: 20 s of climbing each, '
               'about a minute of flying in no gravity.',
    'thruster_pack': 'Worn in the cape slot. In no gravity it flies you every way you push, quicker than a jetpack, and stops you '
                     'when you let go (tap sneak twice for drift). Too weak to lift you at home.',
}


def main(d):
    d = pathlib.Path(d)
    out = {'_about': 'sim/flight_model.h: thrust, dampening and boost where nothing holds you up (tools/port/space_flight.py)',
           'models': MODELS}
    (d / 'space' / 'flight.json').write_text(json.dumps(out, indent=1) + '\n')
    p = d / 'items.json'
    items = json.loads(p.read_text())
    changed = False
    for k, t in DESC.items():
        if k in items and items[k].get('desc') != t:
            items[k]['desc'] = t
            changed = True
    if changed:
        p.write_text(json.dumps(items, separators=(',', ':'), ensure_ascii=False))
    print('flight.json: %d models; pack lines %s' % (len(MODELS), 'updated' if changed else 'already so'))


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data')
