#!/usr/bin/env python3
"""Faults the checks must see (docs/MULTIPLAYER.md, "How it is tested"). A recorded mission (core/test/wars/msn-quorum-5.war) is
written again three times, each with one fault, and played by play (core/test/wars/play.c, native at -O2). Each one must say NOT the
same, at a step after the fault:
  late    one order is carried out one step late (its bundle's step plus one)
  swap    two orders of one step are swapped: the attack and the hit of one fighter in qm-open.war, the step of the first
          such pair that changes the war (a made-up person's orders in the mission never change it when swapped: they are moves
          of different units, which commute; so the swap is tried on a skirmish journal that has such a pair)
  side    an order of seat 0 comes from seat 1, the other slot (the core refuses it, or does something else of the other side)
The control, the journal written again without a change, must be the same bytes and play the same as its .sums file.
Usage: python core/test/wars_faults.py          exit 0 when all four hold, 1 otherwise
"""
import importlib.util
import re
import shutil
import struct
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
WARS = HERE / "wars"
WORK = ROOT / "core" / "built" / "wars" / "faults"
JOURNAL = WARS / "msn-quorum-5.war"
SUMS = WARS / "msn-quorum-5.sums"
SWAP_JOURNAL = WARS / "qm-open.war"
SWAP_SUMS = WARS / "qm-open.sums"
CANDIDATES = 300                          # the most tries for one fault (each try is one run of play)


def load_war_file():
    spec = importlib.util.spec_from_file_location("war_file", ROOT / "tools" / "war_file.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


wf = load_war_file()


def serialize(data, recs):
    """the journal written from its records (read_journal_at's), in the layout of tools/war_file.py"""
    out = bytearray(data[:12])
    for r in recs:
        kind = r[0]
        if kind == "start":
            out += bytes([1]) + struct.pack("<H", len(r[1])) + r[1]
        elif kind == "bundle":
            body = wf.bundle_body(r[2], r[3])
            out += bytes([2, r[1]]) + struct.pack("<H", len(body)) + body
        elif kind == "progress":
            out += bytes([3, len(r[1])]) + b"".join(struct.pack("<I", s) for s in r[1])
        elif kind == "sum":
            out += bytes([5]) + struct.pack("<II", r[1], r[2]) + bytes([r[3]])
        elif kind == "closed":
            out += bytes([6, r[1]]) + struct.pack("<I", r[2])
        elif kind == "end":
            out += bytes([4])
        else:
            raise SystemExit("unknown record " + kind)
    return bytes(out)


def split_orders(b):
    """the orders of a bundle, one bytes object each (the lengths of core/link.h)"""
    parts, i = [], 0
    while i < len(b):
        n = wf.ORDER_BYTES[b[i]]
        parts.append(b[i:i + n])
        i += n
    return parts


def play(exe, data, name):
    """the journal played: (exit code, stdout, stderr)"""
    WORK.mkdir(parents=True, exist_ok=True)
    path = WORK / (name + ".war")
    path.write_bytes(data)
    r = subprocess.run([str(exe), str(path)], capture_output=True, text=True)
    return r.returncode, r.stdout, r.stderr


def differs_at(exe, data, name):
    """the step play says the sums differ at, or None when it plays the journal the same way"""
    code, _, err = play(exe, data, name)
    if code == 0:
        return None
    m = re.search(r"differs[^:]*: step (\d+):", err)
    return int(m.group(1)) if m else -1


def main():
    if not JOURNAL.exists():
        print("FAIL no journal: run tools/war_file.py record first")
        return 1
    exe = wf.build_play("-O2")
    WORK.mkdir(parents=True, exist_ok=True)
    data = JOURNAL.read_bytes()
    recs, _ = wf.read_journal_at(data)
    ok = True
    try:
        # the control: the records written again are the file, and the file plays as its sums say
        if serialize(data, recs) != data:
            print("FAIL control: the records written again are not the file")
            return 1
        code, out, err = play(exe, data, "control")
        if code or out.replace("\r\n", "\n") != SUMS.read_text(encoding="ascii").replace("\r\n", "\n"):
            print("FAIL control: the journal does not play as its sums say: " + err)
            return 1
        print("ok   control: the journal plays as its sums say (%d checkpoints)" % len(out.splitlines()))

        bundles = [i for i, r in enumerate(recs) if r[0] == "bundle" and r[3]]

        def report(name, step, at, what):
            nonlocal ok
            good = at is not None and at > step and at % 10 == 0
            ok = ok and good
            print("%s %s: NOT the same at step %s (the fault is in the step %d%s)" % (
                "ok  " if good else "FAIL", name, at, step, what))

        # late: the bundle's step plus one, while the next bundle is still after it
        found = None
        for n, i in enumerate(bundles[:CANDIDATES]):
            step = recs[i][2]
            nxt = recs[i + 1:i + 2]
            if nxt and nxt[0][0] == "bundle" and nxt[0][2] <= step:
                continue
            m = list(recs)
            m[i] = ("bundle", recs[i][1], step + 1, recs[i][3])
            at = differs_at(exe, serialize(data, m), "late")
            if at is not None:
                found = (step, at)
                break
        if found is None:
            ok = False
            print("FAIL late: no order of the journal changes the war when it comes one step late")
        else:
            report("late", found[0], found[1], ", the order is carried out at %d" % (found[0] + 1))

        # swap: two orders of one step, in the order they were given (the control of that journal first)
        sdata = SWAP_JOURNAL.read_bytes()
        srecs, _ = wf.read_journal_at(sdata)
        if serialize(sdata, srecs) != sdata:
            print("FAIL swap: the records written again are not the file")
            return 1
        code, out, err = play(exe, sdata, "swap-control")
        if code or out.replace("\r\n", "\n") != SWAP_SUMS.read_text(encoding="ascii").replace("\r\n", "\n"):
            print("FAIL swap control: the journal does not play as its sums say: " + err)
            return 1
        found = None
        tries = 0
        for i, r in enumerate(srecs):
            if r[0] != "bundle" or not r[3]:
                continue
            parts = split_orders(r[3])
            for j in range(len(parts) - 1):
                if tries >= CANDIDATES:
                    break
                swapped = parts[:j] + [parts[j + 1], parts[j]] + parts[j + 2:]
                if b"".join(swapped) == r[3]:
                    continue
                tries += 1
                m = list(srecs)
                m[i] = ("bundle", r[1], r[2], b"".join(swapped))
                at = differs_at(exe, serialize(sdata, m), "swap")
                if at is not None:
                    found = (r[2], at, j)
                    break
            if found is not None or tries >= CANDIDATES:
                break
        if found is None:
            ok = False
            print("FAIL swap: no two orders of one step change the war when swapped (%d tries)" % tries)
        else:
            report("swap", found[0], found[1], ", orders %d and %d of that step are swapped" % (found[2] + 1, found[2] + 2))

        # side: an order of seat 0 comes from seat 1
        found = None
        for n, i in enumerate(bundles[:CANDIDATES]):
            if recs[i][1] != 0:
                continue
            m = list(recs)
            m[i] = ("bundle", 1, recs[i][2], recs[i][3])
            at = differs_at(exe, serialize(data, m), "side")
            if at is not None:
                found = (recs[i][2], at)
                break
        if found is None:
            ok = False
            print("FAIL side: no order of seat 0 changes the war when it comes from seat 1")
        else:
            report("side", found[0], found[1], ", an order of seat 0 comes from seat 1")
    finally:
        shutil.rmtree(WORK, ignore_errors=True)
    print("ok   all faults are seen" if ok else "FAIL some fault is not seen")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
