#!/usr/bin/env python3
"""Builds the DOS programs of dos/ with Open Watcom v2 (C89 core, 32-bit, DOS/32A extender).

Usage: python dos/build.py [bench]        the default is bench
Needs WATCOM_ROOT: the folder of an Open Watcom v2 snapshot (tar of Current-build, see docs/DOS.md).
On Windows the binnt tools are used, on Linux binl64. Output: dos/built/.

The same core sources as core/test/run.py are used. Host reference programs (the PC's own
answers, built with CC or the first of clang/gcc on the path) are made by dos/build.py too, so
that dos/run.py can compare the checksums. Nothing here runs a program.
"""
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
OUT = os.path.join(HERE, "built")
CORE = os.path.join(ROOT, "core")
SRC = [os.path.join(CORE, n + ".c") for n in "nox see way move fight work ai tables".split()]
PARTS = {0: 300, 1: 300, 2: 1500}  # ticks, as in core/test/run.py

# Watcom flags: flat 32-bit code for 486 and later, DOS/32A extender (BSD licence, see docs/DOS.md)
WATCOM_FLAGS = ["-bt=dos", "-l=dos32a", "-4r", "-ox", "-zq", "-w3", "-wcd=202", "-za"]  # 202: maps.h keeps unused maps


def watcom_env(root):
    root = os.path.normpath(os.path.abspath(root))
    win = sys.platform == "win32"
    bins = [os.path.join(root, "binnt" if win else "binl64"), os.path.join(root, "binw")]
    env = dict(os.environ)
    env["WATCOM"] = root
    env["INCLUDE"] = os.pathsep.join([os.path.join(root, "h"), os.path.join(root, "h", "nt")])
    env["PATH"] = os.pathsep.join(bins + [env.get("PATH", "")])
    # the driver is named by full path: CreateProcess looks in the parent's PATH, not in env
    return env, os.path.join(bins[0], "wcl386.exe" if win else "wcl386")


def run(cmd, cwd=None, env=None):
    print("$ " + " ".join(cmd), flush=True)
    r = subprocess.run(cmd, cwd=cwd, env=env, capture_output=True, text=True, timeout=600)
    text = r.stdout + r.stderr
    if r.returncode:
        raise SystemExit("failed (%d):\n%s" % (r.returncode, text))
    return text


def build_dos_bench(root):
    env, tool = watcom_env(root)
    exes = []
    for part, ticks in PARTS.items():
        name = "bench%d" % part
        opts = ["-DPART=%d" % part, "-DTICKS=%d" % ticks]
        text = run([tool] + WATCOM_FLAGS + opts + ["-fe=" + os.path.join(OUT, name + ".exe"),
                    os.path.join(HERE, "bench.c")] + SRC, cwd=OUT, env=env)
        if text.strip():
            print(text.strip())
        if "Error" in text:
            raise SystemExit("Watcom reported an error for " + name)
        exes.append(name + ".exe")
    return exes


def build_host_bench():
    cc = os.environ.get("CC") or next((c for c in ("clang", "gcc", "cc") if shutil.which(c)), None)
    if cc is None:
        raise SystemExit("no C compiler for the host reference")
    exes = []
    for part, ticks in PARTS.items():
        name = "host%d" % part
        exe = os.path.join(OUT, name + (".exe" if sys.platform == "win32" else ""))
        run([cc, "-std=c89", "-Wall", "-Wextra", "-pedantic", "-Werror", "-O2",
             "-DPART=%d" % part, "-DTICKS=%d" % ticks, os.path.join(CORE, "test", "bench.c"),
             *SRC, "-o", exe])
        exes.append(os.path.basename(exe))
    return exes


def main(argv):
    os.makedirs(OUT, exist_ok=True)
    root = os.environ.get("WATCOM_ROOT")
    if not root:
        raise SystemExit("set WATCOM_ROOT to the Open Watcom v2 folder")
    what = argv[0] if argv else "bench"
    if what != "bench":
        raise SystemExit("unknown part %r" % what)
    dos = build_dos_bench(root)
    host = build_host_bench()
    print("built:", ", ".join(dos + host))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
