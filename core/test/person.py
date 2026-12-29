#!/usr/bin/env python3
"""Made-up people against the computer: python core/test/person.py [--seeds N] [--tune "t=21 numbers, in the order of the table in core/ai.c"]

core/test/person.c plays slot 0 through the core's orders and fog (beginner, ordinary, good); the computer plays slot 1 at easy,
normal and hard. Each game has its own person, drawn from its seed (looks, fighters it gathers, chances: see person.c, persona). Every kind against every level, all six pairs of sides, eight maps, N seeds (default 2): 3 x 3 x 6 x 8 x 2 = 864 games
for two seeds. Each game is one run of the -O2 build, 8 at a time, at most 20 000 ticks (33 minutes).

Prints the table of wins and lengths, and the checks of docs/BALANCE.md ("Made-up people"):
  beginner wins 60-90 % against easy, every pair of sides at least 40 %; ordinary over 90 % against easy, every pair at least 70 %;
  ordinary 45-65 % against normal, 10-30 % against hard, no pair under 3 %; good 65 % or more against normal, 40-70 % against hard;
  every pair of sides within 15 points of the mean of its row (the spread check of round 4, reported as it was).
Missions: python core/test/person.py --missions [--seeds N] [--first N] plays the 18 missions with the three kinds, N seeds each
(default 16; --first gives the first seed, default 1). It knows the goal line of each mission, what the fog shows, and the tiles of the
goal's places (the win lines carry them; the game does not draw them, see docs/BALANCE.md, Round 6). It prints the table (wins, median
minutes, why lost) and checks the goals of MTARGET. The build is person.c with -DNOX_MISSIONS and mission.c; the skirmish build has neither.
Margin: python core/test/person.py --margin [--only NAME] [--seeds N] [--first N]: the ordinary person plays each mission (normal
computer) at every number of --force in FORCES, and the table shows its wins out of N (default 16) at each, with the greatest
number at which it wins half or more ("margin": how many times the enemy's fighters the mission can take before the ordinary person
loses its half). --force F alone (with --missions or --only) plays the missions with the enemy's fighters times F: each line of
the timetable's enemy fighters, rounded, 1 to 8; an order takes 8 units at most, so a bigger group gives back units from its
largest enemy line (missions.py prints it). The houses and our units stay. The header core/missions.h is made again for the run
and made from missions/ again after it.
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


# ---- the missions: a made-up person plays each of the 18 missions, knowing its goal line, the tiles of its places and what the fog shows
MISSION_NAMES = ["quorum-%d" % i for i in range(1, 7)] + ["mandate-%d" % i for i in range(1, 7)] + ["remnant-%d" % i for i in range(1, 7)]
FIRST = (0, 6, 12)          # mission 1 of each side: the beginner wins 85 % or more
TWO_THREE = (1, 2, 7, 8, 13, 14)   # 2 and 3: the ordinary 70-95 %
FOUR_FIVE = (3, 4, 9, 10, 15, 16)  # 4 and 5: the ordinary 50-85 %
SIX = (5, 11, 17)           # 6: the ordinary 35-70 %, the good 65 % or more
MTARGET = {}
for _n in FIRST:
    MTARGET[(_n, 0)] = (85, 100)
for _n in TWO_THREE:
    MTARGET[(_n, 1)] = (70, 95)
for _n in FOUR_FIVE:
    MTARGET[(_n, 1)] = (50, 85)
for _n in SIX:
    MTARGET[(_n, 1)] = (35, 70)
    MTARGET[(_n, 2)] = (65, 100)


FORCES = [0.8, 1.0, 1.15, 1.25, 1.4, 1.6, 1.8, 2.0, 2.2]


def build_missions(force=None):
    """The mission build: the same core with the mission rules (-DNOX_MISSIONS, mission.c) and missions.h made from missions/.
    force: the enemy's fighters times it (missions.py --force); the header is made again by restore_missions()."""
    exe = os.path.join(OUT, "mperson.exe" if force is None else "mperson-f%g.exe" % force)
    os.makedirs(OUT, exist_ok=True)
    cmd = [sys.executable, os.path.join(CORE, "missions.py")] + ([] if force is None else ["--force", repr(force)])
    r = subprocess.run(cmd, capture_output=True, text=True, timeout=300)
    if r.returncode:
        raise SystemExit("missions.py failed:\n" + r.stdout + r.stderr)
    if force is not None and r.stdout.strip():
        print(r.stdout.strip().splitlines()[-1])
    cmd = [PC, "-std=c89", "-Wall", "-Wextra", "-pedantic", "-Werror", "-O2", "-DNOX_TUNE", "-DNOX_MISSIONS", "-D_CRT_SECURE_NO_WARNINGS",
           os.path.join(HERE, "person.c"), *SRC, os.path.join(CORE, "mission.c"), "-o", exe]
    r = subprocess.run(cmd, capture_output=True, text=True, timeout=300)
    if r.returncode:
        raise SystemExit("PC build of the missions person failed:\n" + r.stdout + r.stderr)
    return exe


def restore_missions():
    """core/missions.h as missions/ says it, without --force."""
    subprocess.run([sys.executable, os.path.join(CORE, "missions.py")], capture_output=True, text=True, timeout=300, check=True)


def play_mission(exe, job):
    kind, nr, seed = job
    r = subprocess.run([exe, "mission", str(kind), "1", str(nr), str(seed), str(LIMIT)], capture_output=True, text=True, timeout=600)
    f = r.stdout.split()
    if r.returncode or len(f) != 11:
        raise SystemExit("mission person failed on %s: %s %s" % (job, r.stdout, r.stderr))
    return {"kind": kind, "nr": nr, "seed": seed, "result": f[6], "ticks": int(f[7]), "why": f[10]}


def missions_report(games, seeds):
    lines, ok = [], True
    lines.append("| mission | made-up person | wins | games | wins % | war minutes (median) | lost: core, time, died, other |")
    lines.append("|---|---|---|---|---|---|---|")
    for nr in range(18):
        for k in range(3):
            g = [x for x in games if x["nr"] == nr and x["kind"] == k]
            if not g:
                continue
            w = sum(x["result"] == "win" for x in g)
            share = 100.0 * w / len(g)
            lens = sorted(x["ticks"] / 600.0 for x in g)
            why = {c: sum(x["why"] == c for x in g) for c in ("core", "time", "died", "other")}
            t = MTARGET.get((nr, k))
            flag = ""
            if t is not None:
                good = t[0] <= share <= t[1]
                ok = ok and good
                flag = " ok" if good else " OUT (want %d-%d)" % t
            lines.append("| %s | %s | %d | %d | %.0f%s | %.1f | %d, %d, %d, %d |" % (
                MISSION_NAMES[nr], KINDS[k], w, len(g), share, flag, lens[len(lens) // 2], why["core"], why["time"], why["died"], why["other"]))
    lines.append("")
    lines.append("games: %d (%d seeds)" % (len(games), seeds))
    return ok, "\n".join(lines)


def only_nrs(only):
    if not only:
        return list(range(18))
    if only not in MISSION_NAMES:
        raise SystemExit("no mission %s: %s" % (only, ", ".join(MISSION_NAMES)))
    return [MISSION_NAMES.index(only)]


def missions_main(seeds, first=1, force=None, only=None):
    nrs = only_nrs(only)
    try:
        exe = build_missions(force)
        jobs = [(k, nr, s) for nr in nrs for k in range(3) for s in range(first, first + seeds)]
        with ThreadPoolExecutor(8) as pool:
            games = list(pool.map(lambda j: play_mission(exe, j), jobs))
    finally:
        if force is not None:
            restore_missions()
    ok, text = missions_report(games, seeds)
    print(text)
    print("missions: " + ("all in their goals" if ok else "some out of their goals"))
    return 0


def margin_main(seeds=16, first=1, only=None):
    """The ordinary person's wins in each mission at each FORCES number; the margin is the greatest number at which it wins half."""
    nrs = only_nrs(only)
    wins = {nr: {} for nr in nrs}
    try:
        for f in FORCES:
            exe = build_missions(f)
            jobs = [(1, nr, s) for nr in nrs for s in range(first, first + seeds)]
            with ThreadPoolExecutor(8) as pool:
                games = list(pool.map(lambda j: play_mission(exe, j), jobs))
            for nr in nrs:
                wins[nr][f] = sum(x["result"] == "win" for x in games if x["nr"] == nr)
    finally:
        restore_missions()
    lines = ["| mission | " + " | ".join("F %g" % f for f in FORCES) + " | margin |",
             "|---|" + "---|" * (len(FORCES) + 1)]
    for nr in nrs:
        half = [f for f in FORCES if 2 * wins[nr][f] >= seeds]
        if not half:
            margin = "below %g" % FORCES[0]
        elif half[-1] == FORCES[-1]:
            margin = "%g or more" % FORCES[-1]
        else:
            margin = "%g" % half[-1]
        cells = " | ".join("%d" % wins[nr][f] for f in FORCES)
        lines.append("| %s | %s | %s |" % (MISSION_NAMES[nr], cells, margin))
    lines.append("")
    lines.append("wins out of %d games each (ordinary person, normal computer, seeds %d to %d); margin: the greatest F with half or more"
                 % (seeds, first, first + seeds - 1))
    print("\n".join(lines))
    return 0


def main():
    def arg(name, default):
        return sys.argv[sys.argv.index(name) + 1] if name in sys.argv else default
    if "--margin" in sys.argv:
        return margin_main(int(arg("--seeds", 16)), int(arg("--first", 1)), arg("--only", None))
    if "--missions" in sys.argv:
        seeds = int(arg("--seeds", 16))
        first = int(arg("--first", 1))
        force = float(arg("--force", 0)) or None
        return missions_main(seeds, first, force, arg("--only", None))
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
