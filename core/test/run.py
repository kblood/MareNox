#!/usr/bin/env python3
"""Test of the rules core on the PC and on the simulated 6502.

Makes the tables and the maps, builds core/test/main.c with the PC clang and with
llvm-mos (for mos-sim), runs both, and compares the checksum of every tick.
The test plays 600 ticks on each of two maps with 80 units (40 a side).
Prints the cycles a tick of the simulated run (nox_tick only): mean, median,
worst, against the goal: mean below 20 000 and worst below 30 000.

Usage: python core/test/run.py [--strict]
  --strict: exit 1 also when the cycle goal is missed.
Exit 1 also on a checksum difference, an invariant error or a failed build.
"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
CORE = os.path.dirname(HERE)
BUILT = os.path.join(CORE, "built")
PC_CLANG = "C:/Program Files/LLVM/bin/clang.exe"
MOS_BIN = "E:/Devstuff/GameDev/MareNox-tools/llvm-mos/bin"
MOS_CLANG = MOS_BIN + "/clang.exe"
MOS_SIM = MOS_BIN + "/mos-sim.exe"
SOURCES = [
    os.path.join(CORE, "nox.c"),
    os.path.join(CORE, "move.c"),
    os.path.join(CORE, "see.c"),
    os.path.join(CORE, "tables.c"),
    os.path.join(CORE, "maps", "maps_gen.c"),
    os.path.join(HERE, "main.c"),
]
GOAL_MEAN = 20000
GOAL_WORST = 30000
LINE_T = re.compile(r"^T (\S+) (\d+) ([0-9a-f]{4}) (\d+)$")


def rel(p):
    return os.path.relpath(p, CORE).replace("\\", "/")


def make_tables():
    for script in ("tables.py", "mapgen.py"):
        subprocess.run([sys.executable, os.path.join(CORE, script)], check=True,
                       cwd=CORE, stdout=subprocess.DEVNULL)


def build():
    os.makedirs(BUILT, exist_ok=True)
    host = os.path.join(BUILT, "host.exe")
    sim = os.path.join(BUILT, "sim.elf")
    host_cmd = [PC_CLANG, "-std=c89", "-Wall", "-Wextra", "-pedantic", "-Werror",
                "-O2", "-o", host] + SOURCES
    sim_cmd = [MOS_CLANG, "--config=mos-sim.cfg", "-Os", "-Wall", "-o", sim] + SOURCES
    p1 = subprocess.Popen(host_cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    p2 = subprocess.Popen(sim_cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    out1 = p1.communicate()[0].decode("utf-8", "replace")
    out2 = p2.communicate()[0].decode("utf-8", "replace")
    if p1.returncode != 0:
        print("PC build failed:\n" + out1)
        sys.exit(1)
    if p2.returncode != 0:
        print("mos build failed:\n" + out2)
        sys.exit(1)
    if out1.strip() or out2.strip():
        print("build messages:\n" + out1 + out2)
    return host, sim


def run(cmd):
    p = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=300)
    return p.returncode, p.stdout.decode("utf-8", "replace"), p.stderr.decode("utf-8", "replace")


def parse(text):
    ticks = []
    errs = []
    end = None
    for ln in text.splitlines():
        m = LINE_T.match(ln)
        if m:
            ticks.append((m.group(1), int(m.group(2)), m.group(3), int(m.group(4))))
        elif ln.startswith("E "):
            errs.append(ln)
        elif ln.startswith("END "):
            end = int(ln.split()[1])
    return ticks, errs, end


def main():
    strict = "--strict" in sys.argv[1:]
    make_tables()
    host, sim = build()
    rc_h, out_h, err_h = run([host])
    rc_s, out_s, err_s = run([MOS_SIM, "--cycles", sim])
    th, eh, endh = parse(out_h)
    ts, es, ends = parse(out_s)
    problems = []
    if rc_h != 0 or endh != 0:
        problems.append("PC run: exit %d, END %s" % (rc_h, endh))
    if rc_s != 0 or ends != 0:
        problems.append("sim run: exit %d, END %s" % (rc_s, ends))
    if eh or es:
        problems.append("invariant errors: PC %d, sim %d" % (len(eh), len(es)))
        for ln in (eh + es)[:5]:
            print(ln)
    if len(th) != len(ts) or len(ts) == 0:
        problems.append("tick counts differ: PC %d, sim %d" % (len(th), len(ts)))
    else:
        bad = [i for i in range(len(ts)) if th[i][:3] != ts[i][:3]]
        if bad:
            i = bad[0]
            problems.append("checksum differs in %d ticks, first at %s tick %d: PC %s sim %s"
                            % (len(bad), ts[i][0], ts[i][1], th[i][2], ts[i][2]))
    cyc = [t[3] for t in ts]
    if cyc:
        srt = sorted(cyc)
        mean = sum(cyc) // len(cyc)
        median = srt[len(srt) // 2]
        worst = max(cyc)
        wi = cyc.index(worst)
        print("checksums: %d ticks, PC and sim %s" % (len(ts), "equal" if not problems else "NOT all equal"))
        print("cycles a tick, nox_tick on the 6502 sim, %d ticks, 80 units:" % len(cyc))
        print("  mean %d  median %d  worst %d (%s tick %d)" % (mean, median, worst, ts[wi][0], ts[wi][1]))
        met = mean < GOAL_MEAN and worst < GOAL_WORST
        print("  goal: mean below %d and worst below %d: %s"
              % (GOAL_MEAN, GOAL_WORST, "MET" if met else "MISSED"))
    else:
        met = False
        print("no cycle lines from the sim")
    if rc_s != 0 and err_s:
        print(err_s[-300:])
    if problems:
        print("FAILED:")
        for p in problems:
            print("  " + p)
        sys.exit(1)
    print("PASS: the test runs and both builds agree" + ("" if met else " (cycle goal missed)"))
    if strict and not met:
        sys.exit(1)


if __name__ == "__main__":
    main()
