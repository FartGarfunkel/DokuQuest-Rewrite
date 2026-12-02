"""tools/port/money.py — one scale for the open-space reference's money in our gold coins, used by every data script that
maps its rewards or prices onto ours (ship_salvage.py, space_places_kit.py, items_space.py), and written into their
data (a "money" record) so tools/test_items_space.cpp can check they all agree.

The scale is our stations' prices: a plain multitool at a stall is 90 coins (the reference's cheapest hand tools some
200,000 units), a rolled C-class upgrade 40-60 coins (its merchants' upgrades 100-500 nanites), a small crashed container
10-30 coins (its 25,000-75,000 units), its trade goods' five tiers 1/2/6/12/20 coins (1,000-50,000 units).
"""
UNITS_PER_COIN = 2500   # the reference's units to one gold coin
NANITES_PER_COIN = 10   # its nanites to one gold coin
MONEY = {'unitsPerCoin': UNITS_PER_COIN, 'nanitesPerCoin': NANITES_PER_COIN}

def coins_of_units(u): return max(1, int(u / UNITS_PER_COIN + 0.5))
def coins_of_nanites(n): return max(1, int(n / NANITES_PER_COIN + 0.5))
