#!/usr/bin/env python3
"""Builds the PC version.
  python pc/build.py head            pc/built/head(.exe): the whole game without a window; plays a script (pc/head.c)
  python pc/build.py test NAME       pc/built/test-NAME(.exe): pc/test/NAME.c with base.c, head.c, the core and the files its first line names:
                                     /* with: view.c quiet */     quiet: pc/test/quiet.c, a sound that makes none
CC names the compiler (default: clang, then gcc). MARENOX.DAT is made by pc/pack.py."""
import os
import re
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
OUT = HERE / "built"
CORE = [ROOT / "core" / f"{n}.c" for n in ("nox", "see", "way", "move", "fight", "work", "ai", "tables", "mission")]
GAME = [HERE / f"{n}.c" for n in ("base", "view", "hand", "snd", "story", "game")]
FLAGS = ["-std=c89", "-O2", "-Wall", "-Wextra", "-pedantic", "-Werror", "-DNOX_MISSIONS"]


def compiler():
    for c in (os.environ.get("CC"), "clang", "gcc", "C:/Program Files/LLVM/bin/clang.exe"):
        if c and shutil.which(c):
            return c
    sys.exit("no C compiler: set CC")


def build(name, sources, flags=()):
    cc, obj = compiler(), OUT / "obj" / name
    obj.mkdir(parents=True, exist_ok=True)

    def one(src):
        o = obj / (src.stem + ".o")
        more = ["-D_CRT_SECURE_NO_WARNINGS"] if os.name == "nt" else []
        r = subprocess.run([cc, *FLAGS, *more, *flags, "-I", str(HERE), "-c", str(src), "-o", str(o)], capture_output=True, text=True)
        return str(o), r.returncode, r.stdout + r.stderr

    with ThreadPoolExecutor(8) as pool:
        done = list(pool.map(one, sources))
    if any(code for _, code, _ in done):
        sys.exit("".join(text for _, _, text in done))
    exe = OUT / (name + (".exe" if os.name == "nt" else ""))
    r = subprocess.run([cc, *(o for o, _, _ in done), "-o", str(exe)], capture_output=True, text=True)
    if r.returncode:
        sys.exit(r.stdout + r.stderr)
    print(exe.relative_to(ROOT).as_posix())
    return exe


def main(argv):
    subprocess.run([sys.executable, str(HERE / "words.py")], check=True)
    if argv[:1] == ["head"]:
        build("head", CORE + GAME + [HERE / "head.c"])
    elif argv[:1] == ["test"] and len(argv) == 2:
        src = HERE / "test" / f"{argv[1]}.c"
        m = re.match(r"/\* with: (.*?) \*/", src.read_text(encoding="utf-8"))
        more = [HERE / "test" / "quiet.c" if w == "quiet" else HERE / w for w in (m.group(1).split() if m else [])]
        build("test-" + argv[1], CORE + [HERE / "base.c", HERE / "head.c", src] + more)
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main(sys.argv[1:])
