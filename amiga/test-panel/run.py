#!/usr/bin/env python3
"""The panel's test on the PC: the files (amiga/view/convert.py --panel), the host program with clang and the sanitizers, its
run, and the planes as PNG (3 x) for every side and language.

  python amiga/test-panel/run.py

Output in amiga/test-panel/built/ (not in git). Exit 1 when a check fails or the build does."""
import os
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
BUILT = HERE / "built"
OUT = BUILT / "out"
CLANG = os.environ.get("PC_CLANG", "clang")
CORE = ROOT / "core"
CORE_SRC = ["nox", "see", "way", "move", "fight", "work", "ai", "tables", "mission"]
GAME = ROOT / "amiga" / "game"
FLAGS = ["-std=c89", "-Wall", "-Wextra", "-pedantic", "-Werror", "-O1", "-g", "-fno-omit-frame-pointer", "-D_CRT_SECURE_NO_WARNINGS"]


def run(args, **kw):
    print("$ " + " ".join(str(a) for a in args)[:300], flush=True)
    return subprocess.run([str(a) for a in args], **kw)


def main():
    BUILT.mkdir(exist_ok=True)
    OUT.mkdir(exist_ok=True)
    r = run([sys.executable, ROOT / "amiga" / "view" / "convert.py", "--panel", BUILT])
    if r.returncode:
        return 1
    exe = BUILT / ("panel_test.exe" if os.name == "nt" else "panel_test")
    sources = [CORE / (n + ".c") for n in CORE_SRC] + [GAME / "panel.c", GAME / "minimap.c", HERE / "panel_test.c"]
    sanit = ["-fsanitize=address,undefined", "-fno-sanitize-recover=all"]
    r = run([CLANG, *FLAGS, *sanit, "-I", ROOT, "-I", BUILT, "-I", HERE, *sources, "-o", exe])
    if r.returncode:
        # the sanitizers may be missing on this PC: then the undefined-behaviour one only
        print("build with address sanitizer failed; trying undefined only", flush=True)
        r = run([CLANG, *FLAGS, "-fsanitize=undefined", "-fno-sanitize-recover=all", "-I", ROOT, "-I", BUILT, "-I", HERE,
                 *sources, "-o", exe])
        if r.returncode:
            return 1
    for name, source in (("pace_test", HERE / "pace_test.c"), ("clock_test", ROOT / "amiga" / "bench" / "clock_test.c")):
        small = BUILT / (name + (".exe" if os.name == "nt" else ""))
        r = run([CLANG, *FLAGS, *sanit, "-I", HERE, source, "-o", small])
        if r.returncode:
            r = run([CLANG, *FLAGS, "-fsanitize=undefined", "-fno-sanitize-recover=all", "-I", HERE, source, "-o", small])
            if r.returncode:
                return 1
        r = run([small], text=True, stdout=subprocess.PIPE)
        print(r.stdout, end="")
        if r.returncode:
            return 1
    r = run([exe, BUILT, OUT], text=True, stdout=subprocess.PIPE)
    print(r.stdout, end="")
    (BUILT / "replay.txt").write_text(r.stdout)
    if r.returncode:
        return 1
    for planes in sorted(OUT.glob("*.planes")):
        r = run([sys.executable, HERE / "planes_png.py", planes, planes.with_suffix(".png")])
        if r.returncode:
            return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
