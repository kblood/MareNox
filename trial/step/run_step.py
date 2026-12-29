#!/usr/bin/env python3
"""Lockstep measurement for the rules core (trial/step). Needs step_O0.exe and step_O2.exe next to this file (build line in README).

Two peer processes play a free war, each making its own orders D ticks ahead and waiting for the other's; this script is the relay:
it holds each message for a random number of events (simulated delay, no sleeping) and keeps each direction in order. It compares
the checksums of the two peers tick by tick. With a save, a third process (replay) loads the saved state and goes on with the logged
orders; its checksums must equal the peers'. Usage: python run_step.py [runs]   (default: the full matrix)
"""
import collections
import os
import queue
import random
import re
import subprocess
import sys
import threading
import time
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "out")
EXE = {k: os.path.join(HERE, "step_%s.exe" % v) for k, v in {
    "O0": "O0", "O2": "O2",                 # orders inside the wall ring, valid hit targets
    "EDGE0": "edge_O0", "EDGE2": "edge_O2",  # orders may go on the wall ring too (fault probe)
    "RAW0": "raw_O0", "RAW2": "raw_O2",      # hit targets any byte (fault probe)
    "SAN": "san", "SANEDGE": "san_edge"}.items()}     # ASan + UBSan builds
MAXHOLD = 6
TICKS = 300
BENCH_T = 6000
PAIRS = [(0, 1), (0, 2), (1, 2)]
DS = [2, 3, 6]


def reader(slot, pipe, q):
    for line in pipe:
        q.put((slot, line))
    q.put((slot, None))


def pair(exe_a, exe_b, map_, sides, seed, D, T, view, save_at, tag, rng):
    """Two peers and the relay. Returns a dict with faults, checksums, counts and the paths of the save and the log."""
    save = os.path.join(OUT, tag + ".sav")
    errs = {}
    procs = {}
    q = queue.Queue()
    t0 = time.time()
    for slot, exe in ((0, exe_a), (1, exe_b)):
        errs[slot] = open(os.path.join(OUT, "%s.err%d" % (tag, slot)), "w")
        args = [exe, "peer", str(slot), str(map_), str(sides[0]), str(sides[1]), str(seed), str(D), str(T),
                str(view if slot == 0 else 0), str(save_at if slot == 0 else -1), save]
        procs[slot] = subprocess.Popen(args, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=errs[slot],
                                       text=True, encoding="ascii", bufsize=1)
        threading.Thread(target=reader, args=(slot, procs[slot].stdout, q), daemon=True).start()
    pend = {0: collections.deque(), 1: collections.deque()}   # per destination: [line, events left to hold]
    csum = {0: {}, 1: {}}
    logs = {}
    ends = {}
    faults = []
    forced = 0

    def send(dst, line):
        try:
            procs[dst].stdin.write(line + "\n")
            procs[dst].stdin.flush()
        except OSError as e:
            faults.append("send to peer %d failed: %s" % (dst, e))

    deadline = time.time() + 40
    while len(ends) < 2 and not faults:
        if time.time() > deadline:
            faults.append("HANG: no end in 40 s")
            break
        try:
            slot, line = q.get(timeout=0.05)
        except queue.Empty:
            for dst in (0, 1):          # nothing new: release the oldest held message so nobody waits on the relay
                if pend[dst]:
                    send(dst, pend[dst].popleft()[0])
                    forced += 1
            continue
        if line is None:
            if slot not in ends:
                faults.append("peer %d exited early" % slot)
            continue
        line = line.rstrip("\n")
        if line.startswith("B "):
            tick = int(line.split()[2])
            logs[(slot, tick)] = line
            pend[1 - slot].append([line, rng.randint(0, MAXHOLD)])
        elif line.startswith("C "):
            _, t, s = line.split()
            csum[slot][int(t)] = s
        elif line.startswith("END"):
            ends[slot] = line
        else:
            faults.append("peer %d printed %r" % (slot, line[:80]))
        for dst in (0, 1):
            for m in pend[dst]:
                m[1] -= 1
            while pend[dst] and pend[dst][0][1] <= 0:
                send(dst, pend[dst].popleft()[0])
    for slot in (0, 1):
        if slot in procs and procs[slot].poll() is None:
            if len(ends) < 2:
                procs[slot].kill()        # our own peers, stopped after a fault or a hang
            try:
                procs[slot].wait(timeout=10)
            except subprocess.TimeoutExpired:
                procs[slot].kill()
        if procs[slot].returncode not in (0, None) and not faults:
            faults.append("peer %d exit %s" % (slot, procs[slot].returncode))
        errs[slot].close()
        text = open(os.path.join(OUT, "%s.err%d" % (tag, slot))).read()
        if "runtime error" in text or "Sanitizer" in text or text.strip():
            faults.append("peer %d stderr: %s" % (slot, text.strip()[:200]))
    elapsed = time.time() - t0
    if not faults:
        for t in range(T):
            if t not in csum[0] or t not in csum[1]:
                faults.append("missing checksum at tick %d" % t)
                break
            if csum[0][t] != csum[1][t]:
                faults.append("checksum differs at tick %d: %s vs %s" % (t, csum[0][t], csum[1][t]))
                break
    orders = 0
    if 0 in ends:
        orders = int(re.search(r"orders (\d+)", ends[0]).group(1))
    log = os.path.join(OUT, tag + ".log")
    with open(log, "w") as f:
        for t in range(T):
            for slot in (0, 1):
                if (slot, t) in logs:
                    f.write(logs[(slot, t)] + "\n")
    return {"faults": faults, "csum": csum[0], "forced": forced, "orders": orders, "elapsed": elapsed,
            "save": save if save_at >= 0 else None, "log": log}


def replay(exe, save, save_at, T, log, tag):
    """The third process: load the save at save_at, go on with the logged orders; checksums must match the peers'."""
    p = subprocess.run([exe, "replay", save, str(save_at), str(T), log], capture_output=True, text=True,
                       encoding="ascii", timeout=60)
    got = {}
    for line in p.stdout.splitlines():
        if line.startswith("C "):
            _, t, s = line.split()
            got[int(t)] = s
    return p.returncode, got, (p.stdout + p.stderr).strip()[:200]


def bench(exe, map_, sides, seed, T, with_orders):
    """The C side times T ticks with clock(); returns seconds, ticks a second, orders made."""
    p = subprocess.run([exe, "bench", str(map_), str(sides[0]), str(sides[1]), str(seed), str(T), str(with_orders)],
                       capture_output=True, text=True, encoding="ascii", timeout=300)
    m = re.search(r"BENCH (\d+) ([\d.]+) ([\d.]+) (\d+)", p.stdout)
    if not m:
        return None, None, (p.returncode, p.stderr[:160])
    return float(m.group(2)), float(m.group(3)), int(m.group(4))


def packed(orders_per_s, group, seconds=10):
    """Simple packing of one order: 1 byte kind, 2 bytes place, 1 byte count, then 1 byte per unit id. Counts the bytes it packs."""
    total = 0
    for _ in range(orders_per_s * seconds):
        unit_ids = bytes(range(group))
        frame = bytes([1, 10, 20, group]) + unit_ids
        total += len(frame)
    return total / float(seconds)


def main():
    os.makedirs(OUT, exist_ok=True)
    n_runs = int(sys.argv[1]) if len(sys.argv) > 1 else 24
    results = []
    faults_all = []
    t_all = time.time()
    combos = [(m, (m + k) % 3, DS[(m + k) % 3]) for k in range(3) for m in range(8)]   # 8 maps x 3 rounds: every pair and D
    for i, (m, p, d) in enumerate(combos[:n_runs]):
        seed = 1 + i % 3
        sides = PAIRS[p] if seed != 2 else PAIRS[p][::-1]
        exe_a, exe_b = ("O0", "O2") if i % 2 else ("O2", "O0")   # mixed optimisation levels
        view = 1 if seed == 2 else 0
        if i % 24 == 5:
            view = 2                                              # fault probe: view calls with kinds past the table
        save_at = TICKS // 2 if (seed == 1 and i % 3 == 0) else -1
        tag = "r%02d_m%d_p%d_d%d_s%d" % (i, m, p, d, seed)
        rng = random.Random(i * 7919 + 17)
        res = pair(EXE[exe_a], EXE[exe_b], m, sides, seed, d, TICKS, view, save_at, tag, rng)
        res.update({"tag": tag, "map": m, "pair": sides, "seed": seed, "D": d, "opt": (exe_a, exe_b), "view": view})
        if res["save"] and not res["faults"]:
            rc, got, text = replay(EXE[exe_b if exe_a == "O2" else exe_a], res["save"], save_at, TICKS, res["log"], tag)
            res["size_raw"] = os.path.getsize(res["save"])
            with open(res["save"], "rb") as f:
                res["size_zlib"] = len(zlib.compress(f.read(), 9))
            bad = [t for t in range(save_at, TICKS) if got.get(t) != res["csum"].get(t)]
            if rc != 0 or bad or len(got) != TICKS - save_at:
                res["faults"].append("replay: rc %s, %d ticks differ, %s" % (rc, len(bad), text))
        results.append(res)
        if res["faults"]:
            faults_all.append(res)
    # fault probes: the core with raw hit targets (any byte), a sanitizer build with view calls past the table
    probes = [("EDGE0", "EDGE2", 0, (0, 1), 1, 2, 0), ("RAW0", "RAW2", 3, (0, 1), 5, 3, 0),
              ("SAN", "O2", 0, (0, 2), 2, 3, 2), ("SAN", "O0", 5, (1, 2), 3, 6, 1)]
    for k, (ea, eb, m, sides_, seed, d, view) in enumerate(probes):
        tag = "probe%d" % k
        res = pair(EXE[ea], EXE[eb], m, sides_, seed, d, TICKS, view, -1, tag, random.Random(900 + k))
        print("probe %s/%s map %d sides %s seed %d D %d view %d: %s" % (ea, eb, m, sides_, seed, d, view,
              res["faults"][0][:240] if res["faults"] else "no fault, %d orders" % res["orders"]))
    print("runs %d, faults %d, wall %.1f s" % (len(results), len(faults_all), time.time() - t_all))
    for r in faults_all:
        print("FAULT %s map %d sides %s seed %d D %d opt %s view %d: %s" % (r["tag"], r["map"], r["pair"], r["seed"], r["D"],
              r["opt"], r["view"], r["faults"][0][:300]))
    ok = [r for r in results if not r["faults"]]
    if ok:
        rates = [r["orders"] / float(TICKS) * 10 / 2 for r in ok]   # per player: the total is both players'
        print("orders a second per player in the matrix: mean %.1f max %.1f" % (sum(rates) / len(rates), max(rates)))
        print("forced releases (relay waited on a held message): total %d over %d runs" % (sum(r["forced"] for r in ok), len(ok)))
        el = sum(r["elapsed"] for r in ok) / len(ok)
        print("two-peer run with relay: %.2f s for %d ticks, %.0f ticks a second" % (el, TICKS, TICKS / el))
    for r in results:
        if "size_raw" in r:
            print("save %s: raw %d bytes, zlib-9 %d bytes" % (r["tag"], r["size_raw"], r["size_zlib"]))
    for exe in ("O0", "O2"):
        a = bench(EXE[exe], 0, (0, 1), 5, BENCH_T, 1)
        b = bench(EXE[exe], 0, (0, 1), 5, BENCH_T, 0)
        print("bench %s, %d ticks, one process: with both players' orders %s ticks/s (%s orders made); without orders %s ticks/s" % (
            exe, BENCH_T, a[1] and "%.0f" % a[1], a[2], b[1] and "%.0f" % b[1]))
    for rate in (1, 3, 6):
        for group in (1, 12, 40):
            print("packing: %d orders/s, group %2d: %.0f bytes/s" % (rate, group, packed(rate, group)))


if __name__ == "__main__":
    main()
