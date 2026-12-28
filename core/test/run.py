#!/usr/bin/env python3
"""Test of the rules core on the PC and on the simulated 6502.

Makes the tables and the maps, builds core/test/main.c with the PC clang and with
llvm-mos (for mos-sim), runs both and checks:
  - every rule (R lines) passes, on both machines; no invariant errors (E lines);
  - the checksum of every tick is the same on the PC and on the sim (the sim runs
    the first ticks of each phase, the PC all of them);
  - a computer game ends with a winner on both test maps (PC run);
  - cycles a tick of nox_tick on the sim: the stress phase (80 units, 48 buildings)
    has mean and worst at most 45 000; cycles by part are printed;
  - program and state size on the 6502, from the sim ELF (bytes).

Usage: python core/test/run.py [--strict]
  --strict: exit 1 also when the cycle goal is missed.
Exit 1 also on a failed rule, a checksum difference, an invariant error, no winner
or a failed build.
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
MOS_OBJDUMP = MOS_BIN + "/llvm-objdump.exe"
SOURCES = [
    os.path.join(CORE, "nox.c"),
    os.path.join(CORE, "move.c"),
    os.path.join(CORE, "see.c"),
    os.path.join(CORE, "econ.c"),
    os.path.join(CORE, "fight.c"),
    os.path.join(CORE, "ai.c"),
    os.path.join(CORE, "tables.c"),
    os.path.join(CORE, "maps", "maps_gen.c"),
    os.path.join(HERE, "main.c"),
]
GOAL_CYCLES = 45000
LINE_T = re.compile(r"^T (\S+) (\d+) ([0-9a-f]{4}) (\d+)$")
LINE_P = re.compile(r"^P (\S+) (\S+) (\d+) (\d+)$")
LINE_W = re.compile(r"^W (\S+) (\d+) (\S+)$")
SECTION = re.compile(r"^\s*\d+\s+(\S+)\s+([0-9a-fA-F]+)\s")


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
    p = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=600)
    return p.returncode, p.stdout.decode("utf-8", "replace"), p.stderr.decode("utf-8", "replace")


def parse(text):
    r = {"T": {}, "P": [], "W": [], "R": [], "E": [], "END": None, "order": []}
    for ln in text.splitlines():
        m = LINE_T.match(ln)
        if m:
            r["T"][(m.group(1), int(m.group(2)))] = (m.group(3), int(m.group(4)))
            r["order"].append((m.group(1), int(m.group(2))))
            continue
        m = LINE_P.match(ln)
        if m:
            r["P"].append((m.group(1), m.group(2), int(m.group(3)), int(m.group(4))))
            continue
        m = LINE_W.match(ln)
        if m:
            r["W"].append((m.group(1), int(m.group(2)), m.group(3)))
            continue
        if ln.startswith("R "):
            r["R"].append(ln[2:])
        elif ln.startswith("E "):
            r["E"].append(ln)
        elif ln.startswith("END "):
            r["END"] = [int(v) for v in ln.split()[1:3]]
    return r


def sizes(elf):
    """Section sizes of the 6502 ELF: program (code, read-only, initial data) and state (bss)."""
    rc, out, err = run([MOS_OBJDUMP, "-h", elf])
    found = {}
    for ln in out.splitlines():
        m = SECTION.match(ln)
        if m:
            found[m.group(1)] = int(m.group(2), 16)
    return found


def main():
    strict = "--strict" in sys.argv[1:]
    problems = []
    make_tables()
    host, sim = build()
    rc_h, out_h, err_h = run([host])
    rc_s, out_s, err_s = run([MOS_SIM, "--cycles", sim])
    h = parse(out_h)
    s = parse(out_s)

    if rc_h != 0 or h["END"] is None or h["END"] != [0, 0]:
        problems.append("PC run: exit %d, END %s" % (rc_h, h["END"]))
    if rc_s != 0 or s["END"] is None or s["END"] != [0, 0]:
        problems.append("sim run: exit %d, END %s" % (rc_s, s["END"]))
    for name, r in (("PC", h), ("sim", s)):
        bad = [ln for ln in r["R"] if ln.endswith("FAIL")]
        if bad:
            problems.append("%s rules failed:\n    %s" % (name, "\n    ".join(bad)))
        if r["E"]:
            problems.append("%s invariant errors: %d" % (name, len(r["E"])))
            for ln in r["E"][:5]:
                print(ln)
    print("rules: %d on the PC, %d on the sim" % (len(h["R"]), len(s["R"])))

    # checksums: every tick the sim ran must match the PC at the same phase, map and tick
    same = 0
    diff = []
    for key in s["order"]:
        if key not in h["T"]:
            diff.append("missing on the PC: %s %d" % key)
            continue
        if h["T"][key][0] != s["T"][key][0]:
            diff.append("%s tick %d: PC %s sim %s" % (key[0], key[1], h["T"][key][0], s["T"][key][0]))
        else:
            same += 1
    if diff:
        problems.append("checksum differs in %d ticks, first: %s" % (len(diff), diff[0]))
    print("checksums: %d ticks equal on the PC and the sim%s" % (same, "" if not diff else " (NOT all equal)"))

    # the game: a winner on both maps, on the PC
    for name in ("game-open", "game-crater"):
        w = [x for x in h["W"] if x[0] == name]
        if not w or w[0][2] in ("none", "draw"):
            problems.append("no winner on %s (PC): %s" % (name, w[0][2] if w else "no game line"))
        else:
            print("game %s: %s wins at tick %d" % (name, w[0][2], w[0][1]))

    # cycles on the sim, the stress phase is the goal (80 units, 48 buildings)
    met = True
    worst_all = 0
    for name in ("stress-open", "stress-crater"):
        tot = [x for x in s["P"] if x[0] == name and x[1] == "total"]
        if not tot:
            problems.append("no cycle lines for %s" % name)
            met = False
            continue
        _, _, mean, worst = tot[0]
        worst_all = max(worst_all, worst)
        if mean > GOAL_CYCLES or worst > GOAL_CYCLES:
            met = False
        print("cycles a tick, sim, %s (80 units, 48 buildings): mean %d worst %d" % (name, mean, worst))
        for p in s["P"]:
            if p[0] == name and p[1] != "total":
                print("    %-10s mean %6d worst %6d" % (p[1], p[2], p[3]))
    for name in ("game-open", "game-crater"):
        tot = [x for x in s["P"] if x[0] == name and x[1] == "total"]
        if tot:
            print("cycles a tick, sim, %s (the game): mean %d worst %d" % (name, tot[0][2], tot[0][3]))
    print("  goal: mean and worst at most %d: %s" % (GOAL_CYCLES, "MET" if met else "MISSED"))

    # size of the program and the state on the 6502
    secs = sizes(sim)
    if secs:
        prog = sum(secs.get(k, 0) for k in (".text", ".rodata", ".data"))
        state = secs.get(".bss", 0)
        print("6502 sizes (bytes): program %d (text %d, rodata %d, data %d), state (bss) %d"
              % (prog, secs.get(".text", 0), secs.get(".rodata", 0), secs.get(".data", 0), state))
    else:
        print("6502 sizes: no section table from llvm-objdump")

    if problems:
        print("FAILED:")
        for p in problems:
            print("  " + p)
        sys.exit(1)
    print("PASS: all rules pass, both machines agree, both maps have a winner"
          + ("" if met else " (cycle goal missed)"))
    if strict and not met:
        sys.exit(1)


if __name__ == "__main__":
    main()
