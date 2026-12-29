#!/usr/bin/env python3
"""The copper list's test on the PC: amiga/game/screen.c built with clang (copper_test.c includes it), and its run: every night
band's lines have the night's colours, and no other line has.

  python amiga/test-copper/run.py

Output in amiga/test-copper/built/ (not in git). Exit 1 when a check fails or the build does."""
import os
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
BUILT = HERE / "built"
CLANG = os.environ.get("PC_CLANG", "clang")
# the addresses in the copper list are 32 bits on the Amiga: cut here, and not used by the test
FLAGS = ["-std=c89", "-Wall", "-Wextra", "-Werror", "-Wno-unused-function", "-Wno-pointer-to-int-cast", "-O2"]


def main():
    BUILT.mkdir(exist_ok=True)
    exe = BUILT / ("copper_test.exe" if os.name == "nt" else "copper_test")
    if subprocess.run([CLANG, *FLAGS, str(HERE / "copper_test.c"), "-o", str(exe)]).returncode:
        return 1
    return 1 if subprocess.run([str(exe)]).returncode else 0


if __name__ == "__main__":
    sys.exit(main())
