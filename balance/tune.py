#!/usr/bin/env python3
"""Looks for small changes of the roster that make the fights fair, with the real rules core.

  python balance/tune.py [seconds]        (default 45)

Wants: fast beats long, long beats heavy, heavy beats fast (equal price, every pair of sides); the same role of two
sides about even; mixed armies about even in three sizes; and as little change as it takes. Prints the changes as
arguments for balance/arena.py. It proposes; docs/BALANCE.md decides.
"""
import copy
import ctypes
import math
import multiprocessing as mp
import os
import random
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import arena as A  # noqa: E402
import tables  # noqa: E402

DLL = os.path.join(A.CORE, "built", "arena.dll")
TEAM = {"quorum": ("spark", "stilt", "lance"), "mandate": ("trooper", "bulwark", "petrel"), "remnant": ("rider", "ox", "thrower")}
FREE = {f: ("hp", "damage", "reload", "sand") for t in TEAM.values() for f in t}
for k in ("lance", "petrel", "thrower"):
    FREE[k] += ("sight",)
CELLS = [(a, b) for a in range(3) for b in range(3)]
lib = None


def make_dll():
    os.makedirs(os.path.dirname(DLL), exist_ok=True)
    subprocess.run([A.PC, "-O2", "-shared", "-Dconst=", os.path.join(A.CORE, "test", "arena.c"), *A.SRC,
                    os.path.join(A.CORE, "tables.c"), "-o", DLL,
                    *[w for x in ("nox_u_hp", "nox_u_damage", "nox_u_reload", "nox_u_sight", "nox_u_sand",
                                                          "nox_dmg")
                      for w in ("-Xlinker", "/EXPORT:%s,DATA" % x)]], check=True, stdout=subprocess.DEVNULL,
                   stderr=subprocess.DEVNULL)


def load(r):
    global lib
    if lib is None:
        lib = ctypes.CDLL(DLL)
    ids = list(r["units"])
    n = len(ids)
    for field, typ in (("hp", ctypes.c_uint8), ("damage", ctypes.c_uint8), ("reload", ctypes.c_uint8), ("sight", ctypes.c_uint8),
                       ("sand", ctypes.c_uint16)):
        arr = (typ * n).in_dll(lib, "nox_u_" + field)
        for i, k in enumerate(ids):
            arr[i] = int(r["units"][k].get(field, 0) or 0)
    dmg = (ctypes.c_uint8 * (6 * n)).in_dll(lib, "nox_dmg")
    for i, k in enumerate(ids):
        row = tables.dmg_row(int(r["units"][k].get("damage", 0)), r["versus"].get(r["units"][k]["role"], [100] * 6))
        for j, v in enumerate(row):
            dmg[6 * i + j] = v
    return ids


def fight(ids, r, a, b, money, first=0):
    for who, m in ((0, a), (1, b)):
        flat = [x for k, n in m.items() for x in (ids.index(k), n)]
        lib.arena_army(who, len(m), (ctypes.c_int * len(flat))(*flat))
    lo, hi = ctypes.c_int(), ctypes.c_int()
    s = [A.SIDE[r["units"][next(iter(m))]["side"]] for m in (a, b)]
    return lib.arena(money, s[0], s[1], first, ctypes.byref(lo), ctypes.byref(hi))


def judge(job):
    r, base, first = job
    ids = load(r)
    loss, facts = 0.0, {}
    for sa, sb in (("quorum", "mandate"), ("quorum", "remnant"), ("mandate", "remnant")):
        for i in range(3):
            for j in range(3):
                a, b = TEAM[sa][i], TEAM[sb][j]
                v = fight(ids, r, {a: 10}, {b: 10}, 1000, first)
                facts[a + "-" + b] = v
                if i == j:
                    loss += 0.6 * max(0, abs(v) - 20) / 100
                else:
                    # 0 fast beats 2 long beats 1 heavy beats 0 fast
                    v = v if (i, j) in ((0, 2), (2, 1), (1, 0)) else -v
                    loss += max(0, 25 - v) / 50 + 0.3 * max(0, v - 80) / 100
        for money in (500, 1000, 1800):
            v = fight(ids, r, A.MIXED[sa], A.MIXED[sb], money, first)
            facts["%s-%s %d" % (sa, sb, money)] = v
            loss += 1.2 * max(0, abs(v) - 12) / 100
    far = 0.0
    for k, fs in FREE.items():
        for f in fs:
            far += abs(math.log(r["units"][k][f] / base["units"][k][f])) * (0.3 if f == "sight" else 0.6)
    for a, b in CELLS:
        ra, rb = r["versus"][tables.ROLES[a]][b], base["versus"][tables.ROLES[a]][b]
        far += 0.6 * abs(math.log(ra / rb))
    return loss + 0.35 * far, facts


def nudge(r, base, rng):
    r = copy.deepcopy(r)
    for _ in range(rng.choice((1, 1, 2, 3))):
        if rng.random() < 0.25:
            a, b = rng.choice(CELLS)
            row, old = r["versus"][tables.ROLES[a]], base["versus"][tables.ROLES[a]][b]
            row[b] = max(40, min(250, rng.choice((old, row[b] + rng.choice((-20, -10, 10, 20))))))
        else:
            k = rng.choice(list(FREE))
            f = rng.choice(FREE[k])
            old, now = base["units"][k][f], r["units"][k][f]
            if rng.random() < 0.2:
                new = old
            elif f == "sand":
                new = now + rng.choice((-10, 10))
            elif f in ("sight", "damage", "reload"):
                new = now + rng.choice((-2, -1, 1, 2))
            else:
                new = now + rng.choice((-15, -8, -5, 5, 8, 15))
            r["units"][k][f] = max(math.ceil(old * 0.6), min(int(old * 1.55), new))
    return r


def changes(r, base):
    out = ["%s.%s=%d" % (k, f, r["units"][k][f]) for k, fs in FREE.items() for f in fs if r["units"][k][f] != base["units"][k][f]]
    for a, b in CELLS:
        x = tables.ROLES[a]
        if r["versus"][x][b] != base["versus"][x][b]:
            out.append("versus.%s.%s=%d" % (x, tables.ROLES[b], r["versus"][x][b]))
    return out


def main():
    secs = float(sys.argv[1]) if len(sys.argv) > 1 else 45
    make_dll()
    base = tables.load_roster()
    rng = random.Random(1)
    n = max(2, min(10, (os.cpu_count() or 4) // 2))
    with mp.Pool(n) as pool:
        best = copy.deepcopy(base)
        score, _ = pool.apply(judge, ((best, base, 0),))
        print("now: %.2f" % score, flush=True)
        end, tries, heat = time.time() + secs, 0, 0.12
        now, now_score = best, score
        while time.time() < end:
            cand = [nudge(now, base, rng) for _ in range(2 * n)]
            res = pool.map(judge, [(c, base, tries // (40 * n) % 2 * 0) for c in cand])
            tries += len(cand)
            heat = 0.12 * max(0.0, (end - time.time()) / secs - 0.25)
            i = min(range(len(cand)), key=lambda x: res[x][0])
            if res[i][0] < now_score + heat * rng.random():
                now, now_score = cand[i], res[i][0]
            if now_score < score:
                best, score = now, now_score
        # numbers that do nothing go back
        for c in changes(best, base):
            p = c.split("=")[0].split(".")
            t = copy.deepcopy(best)
            if p[0] == "versus":
                t["versus"][p[1]][tables.ROLES.index(p[2])] = base["versus"][p[1]][tables.ROLES.index(p[2])]
            else:
                t["units"][p[0]][p[1]] = base["units"][p[0]][p[1]]
            s, _ = pool.apply(judge, ((t, base, 0),))
            if s <= score + 0.01:
                best, score = t, s
        s2, facts = pool.apply(judge, ((best, base, 100),))
    print("tries %d, score %.2f, with other seeds %.2f" % (tries, score, s2))
    print(" ".join(changes(best, base)))
    for k, v in facts.items():
        print("  %-24s %4d" % (k, v))


if __name__ == "__main__":
    main()
