#!/usr/bin/env python3
"""Test of the rules core on the PC and on the simulated 6502. About half a minute.

  - tables and maps are made again from rules/roster.toml and core/maps/*.txt;
  - every rule in rules.c holds, on the PC and on the 6502;
  - bench.c (a fight of 80 units, 80 units walking, a computer game) has the same checksums on both;
  - cycles a tick on the 6502 stay under the limits below;
  - the hard computer beats the normal one in 60 of 100 games or more, the normal one the easy one in 75;
  - at least 9 of 10 computer games on the PC have a winner within 33 minutes, and each side wins a fifth or more against each other.

Usage: python core/test/run.py [--games N]    N seeds for each pair and map (default 3)
Tools: PC_CLANG and MOS_BIN in the environment, else the places on the PC where this was written.
"""
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
CORE = os.path.dirname(HERE)
OUT = os.path.join(CORE, "built")
PC = os.environ.get("PC_CLANG", "C:/Program Files/LLVM/bin/clang.exe")
MOS = os.environ.get("MOS_BIN", "E:/Devstuff/GameDev/MareNox-tools/llvm-mos/bin")
SRC = [os.path.join(CORE, n + ".c") for n in "nox see way move fight work ai tables".split()]
PARTS = {0: ("fight", 300, 62000), 1: ("walk", 300, 62000), 2: ("game", 1500, 20000)}  # name, ticks, most cycles (mean)
SIDES = "QMR"


def sh(cmd, limit=120):
    r = subprocess.run(cmd, capture_output=True, text=True, timeout=limit)
    return r.returncode, r.stdout + r.stderr


def pc(main, name, *opts):
    exe = os.path.join(OUT, name + ".exe")
    code, text = sh([PC, "-std=c89", "-Wall", "-Wextra", "-pedantic", "-Werror", "-O2", *opts, os.path.join(HERE, main), *SRC, "-o", exe])
    if code:
        raise SystemExit("PC build of %s failed:\n%s" % (main, text))
    return exe


def mos(main, name, *opts):
    out = os.path.join(OUT, name + ".sim")
    code, text = sh([MOS + "/clang.exe", "--config=mos-sim.cfg", "-Os", *opts, os.path.join(HERE, main), *SRC, "-o", out])
    if code:
        raise SystemExit("6502 build of %s failed:\n%s" % (main, text))
    return out


def rules(where):
    if where == "PC":
        code, text = sh([pc("rules.c", "rules")])
    else:
        code, text = sh([MOS + "/mos-sim.exe", mos("rules.c", "rules")])
    fails = re.findall(r"^FAIL .*$", text, re.M)
    good = len(re.findall(r"^ok ", text, re.M))
    done = "0 wrong" in text and good
    return bool(done), "rules on the %s: %d hold%s" % (where, good, "" if done else "\n  " + "\n  ".join(fails or [text[-400:]]))


def bench(part):
    name, ticks, most = PARTS[part]
    opts = ["-DNOX_PROF", "-DPART=%d" % part, "-DTICKS=%d" % ticks]
    _, a = sh([pc("bench.c", "bench-" + name, *opts)])
    out = mos("bench.c", "bench-" + name, *opts)
    _, b = sh([MOS + "/mos-sim.exe", out])
    ta, tb = (re.findall(r"^T \d+ \w{4}$", t, re.M) for t in (a, b))
    m = re.search(r"mean (\d+) worst (\d+)", b)
    mean, worst = (int(m.group(1)), int(m.group(2))) if m else (10 ** 9, 10 ** 9)
    ok = ta == tb and len(ta) == ticks // 25 and mean <= most
    text = "%-5s checksums %s, cycles a tick: mean %d (limit %d), worst %d\n     %s" % (
        name, "same" if ta == tb and ta else "DIFFER", mean, most, worst, b.strip().splitlines()[-1].strip())
    if part == 2:
        _, s = sh([MOS + "/llvm-size.exe", "-A", out + ".elf"])
        size = dict(re.findall(r"^\.(text|rodata|bss)\S*\s+(\d+)", s, re.M))
        text += "\n     bytes with the test's own printf: " + ", ".join("%s %s" % kv for kv in size.items())
    return ok, text


def missions(_):
    """The missions of missions/: the same on both machines; that they can be won is core/missions.py test."""
    opts = ["-DNOX_MISSIONS", "-DTICKS=600", os.path.join(CORE, "mission.c")]
    _, a = sh([pc("mission.c", "mission", *opts)])
    _, b = sh([MOS + "/mos-sim.exe", mos("mission.c", "mission", *opts)])
    ok = a == b and a.count(" ends ") > 0
    return ok, "missions: %d, checksums %s" % (a.count(" ends "), "same" if ok else "DIFFER\n%s\n%s" % (a[-300:], b[-300:]))


def games(exe, seeds):
    jobs = [(a, b, m, s) for a in range(3) for b in range(3) if a != b for m in range(8) for s in range(1, seeds + 1)]
    with ThreadPoolExecutor(8) as pool:
        res = list(pool.map(lambda j: sh([exe, *map(str, j), "20000"])[1].strip().splitlines()[-1], jobs))
    wins, open_, length = {}, 0, []
    for (a, b, _, _), line in zip(jobs, res):
        w = re.search(r": (\w+) at (\d+)", line)
        if w.group(1) == "none":
            open_ += 1
            continue
        length.append(int(w.group(2)))
        win = a if w.group(1) == "first" else b
        key = tuple(sorted((a, b)))
        wins.setdefault(key, {a: 0, b: 0})[win] += 1
    text = "computer games: %d, without a winner: %d, minutes: %.1f to %.1f" % (
        len(jobs), open_, min(length or [0]) / 600, max(length or [0]) / 600)
    for (a, b), w in sorted(wins.items()):
        text += "\n     %s %d - %d %s" % (SIDES[a], w[a], w[b], SIDES[b])
    fair = all(min(w.values()) * 5 >= sum(w.values()) for w in wins.values()) and len(wins) == 3
    return open_ * 10 <= len(jobs) and fair, text


def levels(exe):
    ok, text = True, "levels, 384 games each:"
    for up, low, least in ((2, 1, 60), (1, 0, 75)):
        with ThreadPoolExecutor(4) as pool:
            r = list(pool.map(lambda s: list(map(int, sh([exe, str(up), str(low), str(s)])[1].split())), range(1, 5)))
        n, q, m, rem, none = map(sum, zip(*r))
        share = 100 * (q + m + rem) // n
        ok = ok and share >= least
        text += "\n     %s beats %s in %d of 100 (at least %d); Q %d M %d R %d; %d without a winner" % (
            ("easy", "normal", "hard")[up], ("easy", "normal", "hard")[low], share, least, q, m, rem, none)
    return ok, text


def main():
    seeds = int(sys.argv[sys.argv.index("--games") + 1]) if "--games" in sys.argv else 3
    os.makedirs(OUT, exist_ok=True)
    for script in ("tables.py", "maps/mapgen.py", "missions.py"):
        subprocess.run([sys.executable, os.path.join(CORE, script)], check=True, stdout=subprocess.DEVNULL)
    exe = pc("game.c", "game")
    lev = pc("levels.c", "levels")
    with ThreadPoolExecutor(6) as pool:
        jobs = [pool.submit(rules, "PC"), pool.submit(rules, "6502")]
        jobs += [pool.submit(bench, p) for p in PARTS] + [pool.submit(missions, 0), pool.submit(games, exe, seeds), pool.submit(levels, lev)]
        res = [j.result() for j in jobs]
    for ok, text in res:
        print("ok  " if ok else "FAIL", text)
    return 0 if all(ok for ok, _ in res) else 1


if __name__ == "__main__":
    sys.exit(main())
