#!/usr/bin/env python3
"""Computer against computer, the same war played with the two sides' places swapped.

  python balance/wars.py EXE [--seeds N] [--jobs J] [--out FILE.json]

EXE is built from balance/wars_many.c (a b map first last limit: side a begins north-west, side b south-east, computers on both;
one line per seed, the same wars as core/test/game.c with the same seed), for example:
  clang -std=c89 -O2 balance/wars_many.c core/nox.c core/see.c core/way.c core/move.c core/fight.c core/work.c core/ai.c core/tables.c -o core/built/wars_many.exe
Every unordered pair of sides, every map (0 to 7) and every seed 1 .. N is played twice: with the sides as they are, and
with their places swapped. The output file gets one line per war: pair, map, seed, the side that began north-west, the
winner (first = the north-west one, second = the south-east one, none, draw) and the tick it ended at.
Prints the tables that docs/BALANCE.md uses: wins by corner, by side, and the length of the wars.
Ticks are tenths of a second: 600 ticks is a minute.
"""
import argparse
import json
import re
import subprocess
from concurrent.futures import ThreadPoolExecutor

SN = "QMR"
PAIRS = [(0, 1), (0, 2), (1, 2)]
LIMIT = 20000
PAT = re.compile(r": (\w+) at (\d+) sum")


def play(exe, a, b, m, seeds):
    out = subprocess.run([exe, str(a), str(b), str(m), "1", str(seeds), str(LIMIT)], capture_output=True, text=True, timeout=3000).stdout
    rows = []
    for line in out.splitlines():
        seed, w, t = re.search(r"seed(\d+): (\w+) at (\d+)", line).groups()
        rows.append({"nw": a, "se": b, "map": m, "seed": int(seed), "winner": w, "tick": int(t)})
    return rows


def jobs(seeds):
    for x, y in PAIRS:
        for m in range(8):
            yield (x, y, m, seeds)
            yield (y, x, m, seeds)


def summary(rows):
    lines = []
    n = len(rows)
    def corner(r):
        return "nw" if r["winner"] == "first" else "se" if r["winner"] == "second" else r["winner"]
    cnt = {k: sum(1 for r in rows if corner(r) == k) for k in ("nw", "se", "none", "draw")}
    lines.append(f"wars {n}: north-west (begins first) wins {cnt['nw']} ({100*cnt['nw']/n:.1f}%), south-east {cnt['se']} ({100*cnt['se']/n:.1f}%), "
                 f"no winner {cnt['none']}, draws {cnt['draw']}")
    decided = [r for r in rows if corner(r) in ("nw", "se")]
    lines.append(f"north-west share of the decided wars: {100*sum(corner(r)=='nw' for r in decided)/len(decided):.2f}% of {len(decided)}")
    lines.append("mean length of the wars with a winner: %.2f min" % (sum(r["tick"] for r in decided) / len(decided) / 600))
    for x, y in PAIRS:
        sub = [r for r in rows if {r["nw"], r["se"]} == {x, y}]
        win_x = sum(1 for r in sub if (r["winner"] == "first" and r["nw"] == x) or (r["winner"] == "second" and r["se"] == x))
        win_y = sum(1 for r in sub if (r["winner"] == "first" and r["nw"] == y) or (r["winner"] == "second" and r["se"] == y))
        nwc = sum(1 for r in sub if r["winner"] == "first")
        lines.append(f"{SN[x]}-{SN[y]}: {len(sub)} wars, {SN[x]} wins {win_x} ({100*win_x/len(sub):.1f}%), {SN[y]} wins {win_y}, "
                     f"north-west wins {nwc} ({100*nwc/len(sub):.1f}%), no winner {sum(1 for r in sub if r['winner']=='none')}, "
                     f"length {sum(r['tick'] for r in sub if r['winner'] in ('first','second'))/max(1,sum(1 for r in sub if r['winner'] in ('first','second')))/600:.2f} min")
    for m in range(8):
        sub = [r for r in rows if r["map"] == m]
        nwc = sum(1 for r in sub if r["winner"] == "first")
        se = sum(1 for r in sub if r["winner"] == "second")
        lines.append(f"map {m}: {len(sub)} wars, north-west {nwc}, south-east {se}, none {sum(1 for r in sub if r['winner']=='none')}")
    return "\n".join(lines)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("exe")
    ap.add_argument("--seeds", type=int, default=200)
    ap.add_argument("--jobs", type=int, default=4)
    ap.add_argument("--out")
    a = ap.parse_args()
    with ThreadPoolExecutor(a.jobs) as pool:
        rows = [r for part in pool.map(lambda j: play(a.exe, *j), jobs(a.seeds)) for r in part]
    if a.out:
        with open(a.out, "w") as f:
            json.dump(rows, f)
    print(summary(rows))


if __name__ == "__main__":
    main()
