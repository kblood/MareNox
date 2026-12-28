#!/usr/bin/env python3
"""Rushes: python core/test/rush.py [name ...]

Each mission is tried three ways from the first second, with seeds 1 to 3:
  all    every unit we have at the start goes to the goal (move)
  named  the named unit (its "as" name) goes to the goal; if no such unit is there at the start, the first of our units is sent
  army   the whole starting army attacks the enemy's main house (Quorum core, Mandate landing, Remnant minehead)
A win before 4 minutes is a fault; 3 minutes for mission 1 and for a mission without a base (no house of our own main kind).
The goal is the place of an "at", "free" or "stand" line, the thing named by a "gone" line, the enemy's main house for "no-houses
foe", or else our first house. The plays run in core/missions.py itself (its own player and fog). Exit 1 if a rush wins early.
"""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
import missions as M  # noqa: E402

MAIN = {"quorum": "core", "mandate": "landing", "remnant": "minehead"}
SEEDS = (1, 2, 3)


def side_of_unit(k):
    return M.SIDES[M.TAB["nox_u_side"][M.UNITS[k]]]


def side_of_house(k):
    return M.SIDES[M.TAB["nox_b_side"][M.HOUSES[k]]]


def read(m):
    """the timetable: the named things (name -> (time, kind, place)), the house lines and the unit lines (time, kind, place)"""
    named, houses, units = {}, [], []
    for li in m.m["timetable"].split("\n"):
        w = li.split("#")[0].split()
        if len(w) < 3:
            continue
        t, op = int(w[0]), w[1]
        place = next((x[1:] for x in w if x.startswith("@")), None)
        if op == "house":
            houses.append((t, w[2], place))
        elif op == "unit":
            units.append((t, w[3], place))
        else:
            continue
        if "as" in w:
            kind = w[2] if op == "house" else w[3]
            named[w[w.index("as") + 1]] = (t, kind, place)
    return named, houses, units


def goal(m, named, houses, units):
    for c in m.m["win"]:
        w = c.split()
        if w[0] in ("at", "free", "stand") and w[-1].startswith("@"):
            return w[-1][1:], "the win line"
        if w[0] == "gone":
            for n in w[2:]:
                if n in named and named[n][2]:
                    return named[n][2], f"the thing {n}"
        if w[0] == "no-houses":
            return enemy_main(m, houses, units), "the enemy's main house"
    own = [p for t, k, p in houses if p and side_of_house(k) == m.name.split("-")[0]]
    return (own[0] if own else next(iter(m.m["places"]))), "our first house"


def enemy_main(m, houses, units=()):
    """the enemy's main house; without one in the timetable, a place where the enemy's units are put"""
    me = m.name.split("-")[0]
    kind = MAIN[m.m["foe"]]
    hit = [p for t, k, p in houses if k == kind and p] or [p for t, k, p in houses if p and side_of_house(k) != me]
    hit += [p for t, k, p in units if p and k in M.UNITS and side_of_unit(k) != me]
    return hit[0] if hit else None


def scripts(m):
    named, houses, units = read(m)
    me = m.name.split("-")[0]
    place, why = goal(m, named, houses, units)
    kinds = []
    for t, k, p in units:
        if t == 0 and side_of_unit(k) == me and k not in kinds:
            kinds.append(k)
    first = next((k for t, k, p in units if side_of_unit(k) == me), None)
    named_now = [k for n, (t, k, p) in named.items() if t == 0 and k in M.UNITS and side_of_unit(k) == me]
    named_kind = named_now[0] if named_now else first
    return {
        "all": "\n".join(f"send {k} move @{place}" for k in kinds) or f"army move @{place}",
        "named": f"send {named_kind} move @{place}" if named_kind else f"army move @{place}",
        "army": f"army attack @{enemy_main(m, houses, units) or place}",
    }, place, why


def no_base(m):
    """True when none of our side's main buildings is in the timetable (the escort or the hold without a base)"""
    me = m.name.split("-")[0]
    _, houses, _ = read(m)
    return not any(k == MAIN[me] and side_of_house(k) == me for t, k, p in houses)


def check(name):
    m = M.Mission(name)
    scr, place, why = scripts(m)
    limit = 180 if (name.endswith("-1") or no_base(m)) else 240
    rows, bad = [], []
    for which in ("all", "named", "army"):
        m.m["play"] = [scr[which]]
        res = [M.play(m, s, False) for s in SEEDS]
        if any(r[0] is True and r[1] < limit for r in res):
            bad.append(which)
        rows.append(which + " " + ", ".join(("won" if r[0] is True else "lost" if r[0] is False else "no end") + f" {r[1]:.0f} s"
                                            for r in res))
    print(f"{'ok  ' if not bad else 'FAIL'} {name}: goal @{place} ({why}); no win before {limit} s; " + "; ".join(rows)
          + ("" if not bad else f"; early win: {', '.join(bad)}"))
    return bool(bad)


def main(args):
    names = [n for n in (args or M.NAMES) if (M.SRC / f"{n}.toml").exists()]
    M.library()
    return 1 if any([check(n) for n in names]) else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
