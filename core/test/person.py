#!/usr/bin/env python3
"""Made-up people against the computer: python core/test/person.py [--seeds N] [--tune "inc=3,8,14"]

core/test/person.c plays slot 0 through the core's orders and fog (beginner, ordinary, good); the computer plays slot 1 at easy,
normal and hard. Every kind against every level, all six pairs of sides, eight maps, N seeds (default 2): 3 x 3 x 6 x 8 x 2 = 864 games
for two seeds. Each game is one run of the -O2 build, 8 at a time, at most 20 000 ticks (33 minutes).

Prints the table of wins and lengths, and the checks of docs/BALANCE.md ("Made-up people"):
  beginner wins 60-90 % against easy, every pair of sides at least 40 %; ordinary over 90 % against easy, every pair at least 70 %;
  ordinary 45-65 % against normal, 10-30 % against hard, no pair under 3 %; good 65 % or more against normal, 40-70 % against hard;
  every pair of sides within 15 points of the mean of its row (the spread check of round 4, reported as it was).
Tools: clang for PC, from PC_CLANG in the environment (default C:/Program Files/LLVM/bin/clang.exe).
"""
import itertools
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
CORE = os.path.dirname(HERE)
OUT = os.path.join(CORE, "built")
PC = os.environ.get("PC_CLANG", "C:/Program Files/LLVM/bin/clang.exe")
SRC = [os.path.join(CORE, n + ".c") for n in "nox see way move fight work ai tables".split()]
KINDS = ("beginner", "ordinary", "good")
LEVELS = ("easy", "normal", "hard")
SIDES = "QMR"
LIMIT = 20000
TARGET = {  # kind, level -> (lowest, highest) win share in percent; None: not judged
    (0, 0): (60, 90), (1, 0): (90, 100), (1, 1): (45, 65), (1, 2): (10, 30), (2, 1): (65, 100), (2, 2): (40, 70)}
FLOOR = {(0, 0): 40, (1, 0): 70, (1, 2): 3}  # kind, level -> the least win share of each pair of sides, in percent


def build():
    """The test build takes MN_TUNE (see person.c): the numbers of the levels can be changed for a sweep."""
    exe = os.path.join(OUT, "person.exe")
    os.makedirs(OUT, exist_ok=True)
    cmd = [PC, "-std=c89", "-Wall", "-Wextra", "-pedantic", "-Werror", "-O2", "-DNOX_TUNE", "-D_CRT_SECURE_NO_WARNINGS", os.path.join(HERE, "person.c"), *SRC,
           *os.environ.get("PERSON_FLAGS", "").split(), "-o", exe]
    r = subprocess.run(cmd, capture_output=True, text=True, timeout=300)
    if r.returncode:
        raise SystemExit("PC build of person.c failed:\n" + r.stdout + r.stderr)
    return exe


def play(exe, job, tune=""):
    kind, level, side_p, side_c, m, seed = job
    r = subprocess.run([exe, str(kind), str(level), str(m), str(side_p), str(side_c), str(seed), str(LIMIT)],
                       capture_output=True, text=True, timeout=600, env=dict(os.environ, MN_TUNE=tune))
    f = r.stdout.split()
    if r.returncode or len(f) != 10:
        raise SystemExit("person failed on %s: %s %s" % (job, r.stdout, r.stderr))
    return {"kind": kind, "level": level, "p": side_p, "c": side_c, "map": m, "seed": seed, "result": f[6], "ticks": int(f[7]),
            "found": int(f[9])}


def matrix(seeds, first=1):
    """Every game: kinds x levels x pairs of sides x maps x seeds first .. first + seeds - 1."""
    pairs = list(itertools.permutations(range(3), 2))
    return [(k, l, p, c, m, s) for k in range(3) for l in range(3) for (p, c) in pairs for m in range(8)
            for s in range(first, first + seeds)]


def report(games, seeds):
    lines, ok = [], True
    lines.append("| made-up person | against | wins | games | wins % | war minutes (median, low to high) |")
    lines.append("|---|---|---|---|---|---|")
    for k in range(3):
        for l in range(3):
            g = [x for x in games if x["kind"] == k and x["level"] == l]
            w = sum(x["result"] == "win" for x in g)
            share = 100.0 * w / len(g)
            lens = sorted(x["ticks"] / 600.0 for x in g)
            med = lens[len(lens) // 2]
            t = TARGET.get((k, l))
            good = t is None or t[0] <= share <= t[1]
            ok = ok and good
            flag = "" if t is None else (" ok" if good else " OUT (want %d-%d)" % t)
            lines.append("| %s | %s | %d | %d | %.0f%s | %.1f (%.1f to %.1f) |" % (
                KINDS[k], LEVELS[l], w, len(g), share, flag, med, lens[0], lens[-1]))
    lines.append("")
    lines.append("Each pair of sides (person side against computer side), wins in percent of its games, row mean in brackets:")
    for k in range(3):
        for l in range(3):
            g = [x for x in games if x["kind"] == k and x["level"] == l]
            mean = 100.0 * sum(x["result"] == "win" for x in g) / len(g)
            cells = []
            for p, c in itertools.permutations(range(3), 2):
                h = [x for x in g if x["p"] == p and x["c"] == c]
                share = 100.0 * sum(x["result"] == "win" for x in h) / len(h)
                if abs(share - mean) > 15:
                    ok = False
                if (k, l) in FLOOR and share < FLOOR[(k, l)]:
                    ok = False
                cells.append("%s-%s %.0f" % (SIDES[p], SIDES[c], share))
            lines.append("  %s vs %s (%.0f): %s" % (KINDS[k], LEVELS[l], mean, ", ".join(cells)))
    lines.append("")
    found = sorted(x["found"] for x in games if x["found"] >= 0)
    lines.append("found the enemy's buildings in %.1f %% of the games (median minute %.1f)" % (
        100.0 * len(found) / len(games), found[len(found) // 2] / 600.0 if found else 0.0))
    lines.append("games: %d (%d seeds), without a winner: %d" % (len(games), seeds, sum(x["result"] == "none" for x in games)))
    return ok, "\n".join(lines)


def main():
    seeds = int(sys.argv[sys.argv.index("--seeds") + 1]) if "--seeds" in sys.argv else 2
    first = int(sys.argv[sys.argv.index("--first") + 1]) if "--first" in sys.argv else 1
    tune = sys.argv[sys.argv.index("--tune") + 1] if "--tune" in sys.argv else ""
    exe = build()
    jobs = matrix(seeds, first)
    with ThreadPoolExecutor(8) as pool:
        games = list(pool.map(lambda j: play(exe, j, tune), jobs))
    ok, text = report(games, seeds)
    print(text)
    print("made-up people: " + ("all in their goals" if ok else "some out of their goals"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
