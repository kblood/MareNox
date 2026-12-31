#!/usr/bin/env python3
"""Tests of the net engine: python net/test/run.py [--long] [--sanitize] [--cc CC] [--extra FLAGS]

Builds net/test/sim.c with net.c, report.c and the form part of core/link.c, then runs:
  wars      100 wars with random lines and orders (1000 with --long)
  breaks    nine scenarios of lines broken at step 100, coming back, pause, closing and the computer
  waits     the waits table for the lines of trial/lead/lead.py, 20 minutes each, 4 seeds (prints, no verdict on the numbers)
  fuzz      1000000 mutated messages (100000 with --quick), for --sanitize
  film      a war kept as a file and played again; one changed order byte must be found
  rules     the engine's own orders (draw, give up, pause, speed) scripted between two engines and one alone
  draw      the relay's draw turns two seats' places round, never those of a shared side
  size      sizeof(struct net) for the default sizes and for the Amiga sizes (NET_RING 16)
  long      a bundle longer than NET_ORDERS from the other seat: read up to it, whole orders, and reported; the war goes on
  alone     a war alone: pause, speeds 1, 2 and 4, orders in a pause, giving up; the lead is 0; an order is in its own step
  resume    a survivor's process dies at step 175 and comes back as a new process: same sums, the computer at the same step
  resend    a bundle sent again after a cut: the same bytes, its sum at the receiver; a changed byte is found
  wrong     a journal with record 6 for seat 7, own seat, a far step or a far progress: BAD told, no crash, no hang
  filmclose a war with a closed seat kept as a film and read back
  rooms     a seat before its war: pings while it waits, a lost line in the room, a stopped journal, the last of a side gives up
  journal   200000 random journals (20000 with --quick) cut into pieces, record 6 included; no silent waits
The relay test (relay-two) runs the real relay with two engine processes: net/test/relay_two.mjs, needs node 24.
Exit code 0 only when every mode holds. Built files go to core/built (git-ignored)."""
import argparse
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
BUILT = os.path.join(ROOT, "core", "built")
WARN = ["-std=c89", "-pedantic", "-Wall", "-Wextra", "-Wno-unused-parameter", "-Wno-deprecated-declarations"]


def find_cc(given):
    if given:
        return given
    for name in ("clang", "gcc", "cc"):
        path = shutil.which(name)
        if path:
            return path
    fallback = r"C:\Program Files\LLVM\bin\clang.exe"
    if os.path.exists(fallback):
        return fallback
    sys.exit("no C compiler found: pass --cc")


def build(cc, out, extra, sanitize, unused):
    link = os.path.join(ROOT, "core", "link.c")
    sources = [os.path.join(ROOT, "net", "net.c"), os.path.join(ROOT, "net", "report.c"),
               link, os.path.join(HERE, "sim.c")]
    cmd = [cc] + WARN + ["-O1", "-g", "-DNOX_LINK", "-DLINK_FORM_ONLY", "-I", ROOT] + extra + sources + ["-o", out]
    if sanitize:
        cmd += ["-fsanitize=address,undefined", "-fno-sanitize-recover=undefined"]
    res = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True)
    if res.returncode != 0:
        sys.stdout.write(res.stdout + res.stderr)
        sys.exit("build failed")
    print("built with %s: core/link.c, the form only" % os.path.basename(cc))
    return out


def build_peer(cc, extra, sanitize):
    """net/test/peer.c: one engine of a war with a fake war, for net/test/relay_two.mjs."""
    out = os.path.join(BUILT, "peer_asan" if sanitize else "peer") + (".exe" if os.name == "nt" else "")
    sources = [os.path.join(ROOT, "net", "net.c"), os.path.join(ROOT, "net", "report.c"),
               os.path.join(ROOT, "core", "link.c"), os.path.join(HERE, "peer.c")]
    cmd = [cc] + WARN + ["-O1", "-g", "-DNOX_LINK", "-DLINK_FORM_ONLY", "-I", ROOT] + extra + sources + ["-o", out]
    if sanitize:
        cmd += ["-fsanitize=address,undefined", "-fno-sanitize-recover=undefined"]
    res = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True)
    if res.returncode != 0:
        sys.stdout.write(res.stdout + res.stderr)
        sys.exit("build of peer failed")
    return out


def run_relay_two(peer):
    """Two engines joined through relay/server.js on a free port: the driver starts and ends every process."""
    node = shutil.which("node")
    if not node:
        print("relay two: FAIL, node is not on the PATH (the relay test needs node 24)")
        return False
    try:
        res = subprocess.run([node, os.path.join(HERE, "relay_two.mjs"), peer], cwd=ROOT,
                             capture_output=True, text=True, timeout=150)
    except subprocess.TimeoutExpired:
        print("relay two: FAIL, the test did not end in 150 s")
        return False
    sys.stdout.write(res.stdout)
    sys.stdout.write(res.stderr[-3000:])
    sys.stdout.flush()
    return res.returncode == 0


def run(binary, args, label):
    print("== %s" % label)
    res = subprocess.run([binary] + args, cwd=ROOT, capture_output=True, text=True)
    sys.stdout.write(res.stdout)
    if res.stderr.strip():
        sys.stdout.write(res.stderr[-2000:])
    sys.stdout.flush()
    return res.returncode == 0


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--long", action="store_true", help="1000 wars")
    ap.add_argument("--quick", action="store_true", help="100000 fuzz messages")
    ap.add_argument("--sanitize", action="store_true", help="build with address and undefined behaviour sanitizers")
    ap.add_argument("--cc", default=os.environ.get("CC", ""), help="C compiler (default: clang, gcc, cc)")
    ap.add_argument("--extra", default="", help="extra compiler flags, e.g. -m32")
    a = ap.parse_args()
    cc = find_cc(a.cc)
    extra = a.extra.split() if a.extra else []
    os.makedirs(BUILT, exist_ok=True)
    name = "sim_asan" if a.sanitize else "sim"
    binary = build(cc, os.path.join(BUILT, name + (".exe" if os.name == "nt" else "")), extra, a.sanitize, None)

    results = []
    results.append(("wars", run(binary, ["wars", "1000" if a.long else "100"], "wars")))
    results.append(("breaks", run(binary, ["breaks"], "breaks")))
    results.append(("waits", run(binary, ["waits"], "waits (numbers, compare with trial/lead/lead.py 100)")))
    results.append(("fuzz", run(binary, ["fuzz", "100000" if a.quick else "1000000"], "fuzz")))
    results.append(("film", run(binary, ["film"], "film")))
    results.append(("rules", run(binary, ["rules"], "rules (the engine's own orders, scripted)")))
    results.append(("long", run(binary, ["long"], "long")))
    results.append(("alone", run(binary, ["alone"], "alone (a war alone: pause, speeds, orders in a pause, giving up)")))
    results.append(("resume", run(binary, ["resume"], "resume (a survivor dies at step 175, comes back as a new process)")))
    results.append(("resend", run(binary, ["resend"], "resend (a bundle sent again after a cut carries its sum; a changed byte is found)")))
    results.append(("wrong", run(binary, ["wrong"], "wrong (record 6 for seat 7, own seat, far step, far progress: told, no hang)")))
    results.append(("rooms", run(binary, ["rooms"], "rooms (a seat before its war, and the last one left on a side)")))
    results.append(("filmclose", run(binary, ["filmclose"], "filmclose (a closed seat kept as a film and read back)")))
    results.append(("journal", run(binary, ["journal", "20000" if a.quick else "200000"], "journal (random journals cut into pieces, records 1-6)")))
    results.append(("draw", run(binary, ["draw"], "draw (who begins where; a shared side is never turned round)")))
    results.append(("size", run(binary, ["size"], "size")))
    small = build(cc, os.path.join(BUILT, "sim_small" + (".exe" if os.name == "nt" else "")),
                  extra + ["-DNET_RING=16"], False, None)
    print("== size with the Amiga sizes (NET_RING 16)")
    results.append(("size-small", run(small, ["size"], "size")))
    print("== relay two: the real relay (relay/server.js) with two engine processes (net/test/peer.c)")
    peer = build_peer(cc, extra, a.sanitize)
    results.append(("relay-two", run_relay_two(peer)))

    failed = [n for n, ok in results if not ok]
    print("verdict: %s" % ("PASS" if not failed else "FAIL (" + ", ".join(failed) + ")"))
    return 0 if not failed else 1


if __name__ == "__main__":
    sys.exit(main())
