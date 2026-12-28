"""Constants shared by the two balance simulators (balance/fight.py and balance/economy.py).

One value each, here and nowhere else. Both simulators import from this file.
Nothing here is a roster number: the roster (rules/roster.toml) is the truth, and
docs/BALANCE.md says what is decided. These are model conventions that the roster
does not state but both models must agree on.
"""

# Helium counts as this many sand in every army worth and price (pack price = sand + HELIUM_VALUE * helium).
# Was 3 in the fight model and 4 in the economy model. One value now: 4.
HELIUM_VALUE = 4

# Range and sight rule, the same as the core: a target is in reach when
#   dx*dx + dy*dy <= r*r + r        (r = range or sight, in tiles, dx and dy in tiles)
# Integer form: the squared distance d2 is compared with r*r + r.
def in_reach(d2, r):
    """True when a squared tile distance d2 is within range or sight r (the shared rule)."""
    return d2 <= r * r + r

# Tunnels (Remnant shafts): a crossing takes a fixed start plus a little per tile.
TUNNEL_BASE_TICKS = 20        # 2 seconds at 10 ticks a second
TUNNEL_TICKS_PER_TILE = 2     # 2 ticks a tile


def tunnel_ticks(tiles):
    """Ticks a tunnel crossing of the given number of tiles takes."""
    return TUNNEL_BASE_TICKS + TUNNEL_TICKS_PER_TILE * max(0, int(tiles))
