#!/usr/bin/env python3
"""Balance measured with the real rules core, not with a model of it.

  python balance/arena.py [--games N] [id.field=value ...]

Changes on the command line (lance.sight=5, versus.heavy.long=60, hive.sand=140) are tried without touching
rules/roster.toml. Prints how much of its worth the first army has left when equal prices meet (percent, minus:
the other one wins), a mixed army for each side, and with --games the computer player against itself.
"""
import os
import re
import subprocess
import sys
import tomllib
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CORE = os.path.join(ROOT, "core")
sys.path.insert(0, CORE)
import tables  # noqa: E402

PC = os.environ.get("PC_CLANG", "C:/Program Files/LLVM/bin/clang.exe")
SRC = [os.path.join(CORE, n + ".c") for n in "nox see way move fight work ai".split()]
SIDE = {"quorum": 0, "mandate": 1, "remnant": 2}
WORTH = 1000
MIXED = {"quorum": {"spark": 4, "stilt": 4, "lance": 2}, "mandate": {"trooper": 4, "bulwark": 4, "petrel": 2},
         "remnant": {"rider": 4, "ox": 4, "thrower": 2}}


def roster(changes):
    r = tables.load_roster()
    for c in changes:
        path, val = c.split("=")
        p = path.split(".")
        val = float(val) if "." in val else int(val)
        if p[0] == "versus":
            r["versus"][p[1]][tables.ROLES.index(p[2])] = val
        else:
            t = r["units"].get(p[0]) or r["buildings"].get(p[0]) or r.get(p[0])
            t[p[1]] = val
    return r


def build(changes, tag):
    r = roster(changes)
    tables.load_roster = lambda: r
    out = os.path.join(CORE, "built", "arena-" + tag)
    os.makedirs(out, exist_ok=True)
    _, c = tables.build()
    with open(out + "/tables.c", "w") as f:
        f.write(c)
    exes = []
    for main in ("arena", "game"):
        exes.append(out + "/" + main + ".exe")
        subprocess.run([PC, "-O2", "-I", CORE, os.path.join(CORE, "test", main + ".c"), *SRC, out + "/tables.c", "-o", exes[-1]],
                       check=True)
    return r, exes


def fight(exe, r, a, b, money=WORTH):
    ids = list(r["units"])
    def arg(m):
        return [str(x) for k, n in m.items() for x in (ids.index(k), n)]
    sa, sb = (SIDE[r["units"][next(iter(m))]["side"]] for m in (a, b))
    out = subprocess.run([exe, str(money), str(sa), str(sb), *arg(a), "-", *arg(b)], capture_output=True, text=True, timeout=60).stdout
    return [int(x) for x in out.split()]


def main():
    args = sys.argv[1:]
    n = 0
    if "--games" in args:
        i = args.index("--games")
        n = int(args[i + 1])
        del args[i:i + 2]
    tag = str(os.getpid())
    r, (arena, game) = build(args, tag)
    fighters = {s: [k for k, u in r["units"].items() if u["side"] == s and u.get("damage") and u["role"] in ("fast", "heavy", "long")]
                for s in SIDE}
    with ThreadPoolExecutor(12) as pool:
        for a, b in (("quorum", "mandate"), ("quorum", "remnant"), ("mandate", "remnant")):
            print("\n%-10s" % a + "".join("%22s" % k for k in fighters[b]) + "%22s" % "all of them")
            for k in fighters[a]:
                res = list(pool.map(lambda e: fight(arena, r, {k: 10}, {e: 10}), fighters[b])) + [fight(arena, r, {k: 10}, MIXED[b])]
                print("%-10s" % k + "".join("%8d (%4d..%4d)" % tuple(x) for x in res))
            sizes = list(pool.map(lambda m: fight(arena, r, MIXED[a], MIXED[b], m), (500, 1000, 1500)))
            print("mixed, 500 / 1000 / 1500: " + "   ".join("%d (%d..%d)" % tuple(x) for x in sizes))
        if n:
            jobs = [(a, b, m, s) for a in range(3) for b in range(3) if a != b for m in (0, 1) for s in range(1, n + 1)]
            res = list(pool.map(lambda j: subprocess.run([game, *map(str, j), "20000"], capture_output=True, text=True).stdout, jobs))
            wins = {}
            for (a, b, _, _), t in zip(jobs, res):
                w = re.search(r": (\w+) at (\d+)", t).group(1)
                k = "%s-%s" % tuple("QMR"[x] for x in sorted((a, b)))
                who = "-" if w == "none" else "QMR"[a if w == "first" else b]
                wins.setdefault(k, {}).setdefault(who, 0)
                wins[k][who] += 1
            print("\ngames:", wins)
    for f in os.listdir(os.path.join(CORE, "built", "arena-" + tag)):
        os.remove(os.path.join(CORE, "built", "arena-" + tag, f))
    os.rmdir(os.path.join(CORE, "built", "arena-" + tag))


if __name__ == "__main__":
    main()
