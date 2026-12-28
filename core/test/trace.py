#!/usr/bin/env python3
"""Compares one mission played by the core's own player (core/missions.py, the same loop) with the headless program playing its
win script (pc/test/play.py, pc/head.c). Both are built with NOX_DUMP: every tick prints its checksum and winner, every order its
tick, and the mission start its seed. The first line where the two differ is the first tick where the wars part.

  python core/test/trace.py NAME              the headless seed is read from its run; the core plays that seed
  python core/test/trace.py NAME --seed N     the core plays seed N instead
  python core/test/trace.py NAME --keep DIR   the two dumps are kept in DIR (else in a scratch folder)

The dumps: core lines are "tick T sum S won W", "order tick T unit U order O x X y Y", "hit tick T ...", "build tick T ...",
"make tick T ..."; headless lines the same, and "mission seed N". Exit 0 when the checksums and orders are the same to the end."""
import argparse
import importlib.util
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

CORE = Path(__file__).resolve().parent.parent
ROOT = CORE.parent
LIB_NAMES = ("nox_mission nox_tick nox_ticks nox_checksum nox_winner nox_order nox_hit nox_can_build nox_build nox_make nox_field nox_fire run "
             "u_kind u_x u_y u_hp u_mode b_kind b_x b_y b_hp b_left b_qn b_chg m_ground m_occ m_amt g_sand g_he4 g_nb g_tag g_front g_nev g_ev "
             "c_unit c_bld").split()


def load(path, name):
    spec = importlib.util.spec_from_file_location(name, path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def core_child(name, seed):
    """runs in its own process (its C stderr is the dump): the core's player as core/missions.py plays it"""
    sim = load(CORE / "missions.py", "nox_missions_dump")
    lib = CORE / "built" / f"trace-dump.{'dll' if os.name == 'nt' else 'so'}"
    lib.parent.mkdir(exist_ok=True)
    run_c = CORE / "built" / "trace_run.c"
    run_c.write_text('#include "../nox.h"\nint run(int n) { int i; for (i = 0; i < n && nox_winner() == 255; i++) nox_tick(); return i; }\n')
    src = [CORE / f"{n}.c" for n in "nox see way move fight work ai tables mission".split()]
    cc = os.environ.get("PC_CLANG", "C:/Program Files/LLVM/bin/clang.exe" if os.name == "nt" else "cc")
    exports = [f"-Wl,/EXPORT:{n}" for n in LIB_NAMES] if os.name == "nt" else ["-fPIC"]
    r = subprocess.run([cc, "-shared", "-O2", "-std=c89", "-Wall", "-Wextra", "-Werror", "-DNOX_MISSIONS", "-DNOX_DUMP",
                        *map(str, src), str(run_c), "-o", str(lib), *exports], capture_output=True, text=True)
    if r.returncode:
        raise SystemExit(r.stderr)
    sim.library = lambda: lib                 # War loads this build, the dump one
    m = sim.Mission(name)
    w = sim.War(m, seed)
    lists = [sim.Play(w, t) for t in m.m["play"]]
    while w.c.nox_winner() & 255 == 255 and w.tick < 2400 * 10:          # the loop of sim.play(), with the dump
        for p in lists:
            p.step()
        w.advance(5)
    sys.stdout.write(f"core ends at {w.tick / 10:.1f} s, winner {w.c.nox_winner() & 255}\n")


def head_script(name):
    """the headless script of the mission's win (pc/test/play.py's plan_script, the same lines as the win scripts)"""
    play = load(ROOT / "pc" / "test" / "play.py", "pc_play_trace")
    side_k = name.split("-")
    side = play.SIDE_NAMES.index(side_k[0])
    k = int(side_k[1]) - 1
    lines = play.plan_script(f"trace-{name}", name, play.campaign_setup(side, k), play.victory_tail(0), shots=())
    return "\n".join(lines) + "\n", play.won_save([(side, j) for j in range(k)])


def head_run(name, folder, exe):
    """the headless program on the win script of NAME, its own data folder; its stderr is the dump"""
    script, save = head_script(name)
    data = folder / "data"
    data.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(ROOT / "pc" / "built" / "MARENOX.DAT", data / "MARENOX.DAT")
    (data / "MARENOX.SAV").write_text(save, encoding="ascii")
    scr = folder / "win.txt"
    scr.write_text(script, encoding="ascii")
    (ROOT / "test-results" / "pc").mkdir(parents=True, exist_ok=True)
    env = dict(os.environ, NOX_DATA=str(data))
    with open(folder / "head.err", "w") as err:
        r = subprocess.run([str(exe), str(scr)], env=env, cwd=str(ROOT), stdout=subprocess.PIPE, stderr=err, text=True, timeout=600)
    return r.returncode, r.stdout.strip()


def end(lines):
    """the last tick line: the game second and the winner (255: none yet)"""
    ticks = [ln.split() for ln in lines if ln.startswith("tick ")]
    if not ticks:
        return "no tick"
    t = ticks[-1]
    return f"at {int(t[1]) / 10:.1f} s, winner {t[5]}"


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("name")
    ap.add_argument("--seed", type=int)
    ap.add_argument("--keep")
    ap.add_argument("--child", action="store_true")
    a = ap.parse_args(argv)
    if a.child:                               # the core's half, started by this program
        core_child(a.name, a.seed)
        return 0
    for step in ("words.py", "pack.py"):       # the headers and the data file the headless program needs (pc/build.py head does the first)
        subprocess.run([sys.executable, str(ROOT / "pc" / step)], check=True, stdout=subprocess.DEVNULL)
    bld = load(ROOT / "pc" / "build.py", "pc_build_trace")
    exe = ROOT / "pc" / "built" / "head-dump.exe" if os.name == "nt" else ROOT / "pc" / "built" / "head-dump"
    bld.build("head-dump", bld.CORE + bld.GAME + [bld.HERE / "head.c"], flags=["-DNOX_DUMP"], exe=exe)
    folder = Path(a.keep) if a.keep else Path(tempfile.mkdtemp(prefix="trace-"))
    folder.mkdir(parents=True, exist_ok=True)
    hcode, hout = head_run(a.name, folder / "head", exe)
    head_err = (folder / "head" / "head.err").read_text(encoding="utf-8", errors="replace").splitlines()
    seed = a.seed
    if seed is None:
        seeds = [int(ln.split()[2]) for ln in head_err if ln.startswith("mission seed ")]
        if not seeds:
            print("the headless run started no mission: see", folder / "head" / "head.err")
            return 2
        seed = seeds[0]
    cerr = folder / "core.err"
    with open(cerr, "w") as err:
        cr = subprocess.run([sys.executable, str(Path(__file__).resolve()), a.name, "--seed", str(seed), "--child"], stdout=subprocess.PIPE, stderr=err,
                            text=True, cwd=str(ROOT))
    core_err = cerr.read_text(encoding="utf-8", errors="replace").splitlines()
    print(f"headless: exit {hcode}, {hout.splitlines()[-1] if hout else 'no output'}; core seed {seed}")
    print(cr.stdout.strip())
    print("ends: " + "; ".join(f"{who} {end(lines)}" for who, lines in (("headless", head_err), ("core", core_err))))
    h_ticks = [ln for ln in head_err if ln.startswith("tick ")]
    c_ticks = [ln for ln in core_err if ln.startswith("tick ")]
    print(f"ticks: headless {len(h_ticks)}, core {len(c_ticks)}; orders: headless {sum(ln.startswith(('order', 'hit', 'build', 'make')) for ln in head_err)}, "
          f"core {sum(ln.startswith(('order', 'hit', 'build', 'make')) for ln in core_err)}")
    h_ev = [ln for ln in head_err if ln.split(" ")[0] in ("tick", "order", "hit", "build", "make")]
    c_ev = [ln for ln in core_err if ln.split(" ")[0] in ("tick", "order", "hit", "build", "make")]
    n = min(len(h_ev), len(c_ev))
    first = next((i for i in range(n) if h_ev[i] != c_ev[i]), None)
    if first is None and len(h_ev) == len(c_ev):
        print("the same to the end: every checksum, winner and order")
        return 0
    i = first if first is not None else n
    print(f"first difference at line {i}:")
    for ln in h_ev[max(0, i - 3):i]:
        print("   both:", ln)
    print("   headless:", h_ev[i] if i < len(h_ev) else "(none)")
    print("   core:    ", c_ev[i] if i < len(c_ev) else "(none)")
    print("the dumps are in", folder)
    return 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
