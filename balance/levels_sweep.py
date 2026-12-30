#!/usr/bin/env python3
"""Sweep the computer's levels: python balance/levels_sweep.py SEEDS "tune1" "tune2" ...

Each tune is a string for core/test/person.c (MN_TUNE), "t=" and 21 numbers in the order of the table in core/ai.c: PAY (easy, normal,
hard by side), DIG (3), MAXW (3), FIRSTW (3), FIRSTT (3); "" is the table as built. Prints one line per tune with the wins in percent of the made-up
people against each level, the median war in minutes on normal, and the share of wars where the person found the enemy's buildings.
Runs core/test/person.py's matrix: 3 x 3 x 6 x 8 x SEEDS games per tune, 8 at a time."""
import os
import statistics
import sys
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "core", "test"))
import person  # noqa: E402

GOALS = {(0, 0): (60, 85), (1, 0): (90, 100), (1, 1): (45, 65), (1, 2): (10, 30), (2, 2): (40, 70)}


FIRST = int(os.environ.get("SEED_FIRST", "1"))


def run(exe, seeds, tune):
    jobs = person.matrix(seeds, FIRST)
    with ThreadPoolExecutor(8) as pool:
        games = list(pool.map(lambda j: person.play(exe, j, tune), jobs))
    row = {}
    for k in range(3):
        for l in range(3):
            g = [x for x in games if x["kind"] == k and x["level"] == l]
            row[(k, l)] = 100.0 * sum(x["result"] == "win" for x in g) / len(g)
    normal = [x["ticks"] / 600.0 for x in games if x["level"] == 1]
    found = 100.0 * sum(x["found"] >= 0 for x in games) / len(games)
    return row, statistics.median(normal), found, sum(x["result"] == "none" for x in games)


def main():
    seeds = int(sys.argv[1])
    tunes = sys.argv[2:] or [""]
    exe = person.build()
    print("| tune | beg-easy | ord-easy | ord-normal | ord-hard | good-easy | good-normal | good-hard | beg-normal | median min (normal) | found % | no winner |")
    print("|---|---|---|---|---|---|---|---|---|---|---|---|")
    for t in tunes:
        row, med, found, none = run(exe, seeds, t)
        cells = []
        for key in ((0, 0), (1, 0), (1, 1), (1, 2), (2, 0), (2, 1), (2, 2), (0, 1)):
            v = row[key]
            goal = GOALS.get(key)
            mark = "" if goal is None else (" ok" if goal[0] <= v <= goal[1] else " X")
            cells.append("%.1f%s" % (v, mark))
        print("| %s | %s | %.1f | %.0f | %.0f | %d |" % (t or "(as built)", " | ".join(cells), med, found, none, 0) if False else
              "| %s | %s | %.1f | %.0f | %d |" % (t or "(as built)", " | ".join(cells), med, found, none))
        sys.stdout.flush()


if __name__ == "__main__":
    main()
