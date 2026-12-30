#!/usr/bin/env python3
"""The same war on every machine (docs/MULTIPLAYER.md, "How it is tested"): the headless war program of this tree (pc/built/head-dump, the
same build as tools/same_war.py) plays the scripts of SMOKE (tools/same_war.py) on THIS machine, and each script's dump (every tick's
checksum and winner, the orders, the builds and makes) is written to OUT/NAME.dump. CI runs it on Linux and on Windows with the same
scripts, and a third job compares the two folders with diff: the same bytes, or the machines differ.

  python pc/test/war_sums.py OUT          builds head-dump (pack.py and words.py run first, as same_war does) and writes OUT/*.dump

Exit 0 only when every script ends the way its script says (the same check as tools/same_war.py: no "the script says" line). A script
that runs no war (its menu steps do not start one here) gives an empty dump; the comparison still holds for it.
"""
import argparse
import os
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import same_war as same  # noqa: E402  (the dump program, the scripts and the runner are the ones of the release comparison)


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("out", help="the folder for the dumps (made if missing)")
    a = ap.parse_args(argv)
    out = Path(a.out)
    out.mkdir(parents=True, exist_ok=True)
    same.SCRATCH.mkdir(parents=True, exist_ok=True)
    exe = same.build_head(ROOT)
    jobs = [j for j in same.scripts() if j[0] in same.SMOKE]
    if not jobs:
        print("no scripts from SMOKE in pc/test/play.py's list")
        return 2
    bad = []
    for job in jobs:
        name = job[0]
        ok, lines = same.run_one(exe, ROOT, "sums", job)
        (out / (name + ".dump")).write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")
        ticks, _, _ = same.parse(lines)
        print("%-28s %s %5d ticks" % (name, "ok  " if ok else "FAIL", len(ticks)))
        if not ok:
            bad.append(name)
    print("%d scripts, %d failed" % (len(jobs), len(bad)))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
