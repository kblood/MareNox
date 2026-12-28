#!/usr/bin/env python3
"""Build the C64 view: pack the art (pack.py), then compile the .prg with llvm-mos.

Usage: python c64/view/build.py [--standin]

The llvm-mos tools come from MOS_BIN (the folder with mos-clang and mos-c64.cfg). The default is the folder
next to this repository's checkout: MareNox-tools/llvm-mos/bin.
Output: c64/view/built/view.prg. The cartridge (.crt) is not built yet: see README.md.
"""
import argparse
import os
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
OUT = HERE / "built"
PACK = OUT / "pack"
DEFAULT_BIN = Path("E:/Devstuff/GameDev/MareNox-tools/llvm-mos/bin")
SOURCES = ["main.c", "draw.c", "panel.c", "stand.c"]


def find_clang(bin_dir: Path) -> Path:
    for name in ("mos-clang.exe", "mos-clang"):
        if (bin_dir / name).exists():
            return bin_dir / name
    raise SystemExit(f"no mos-clang in {bin_dir}: set MOS_BIN to the llvm-mos bin folder")


def write_pics_c() -> Path:
    """The records of the .prg as a C array: draw.c reads them with fetch()."""
    data = (PACK / "pics_prg.bin").read_bytes()
    path = PACK / "pics_prg.c"
    body = ",".join(str(b) for b in data)
    path.write_text(f"/* Written by c64/view/build.py: do not edit. */\n"
                    f"#include <stdint.h>\nconst uint8_t pics_prg[{len(data)}] = {{{body}}};\n",
                    encoding="ascii")
    return path


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--standin", action="store_true", help="stand-in pictures instead of the art")
    args = parser.parse_args()
    bin_dir = Path(os.environ.get("MOS_BIN", DEFAULT_BIN))
    OUT.mkdir(exist_ok=True)

    pack_cmd = [sys.executable, str(HERE / "pack.py")] + (["--standin"] if args.standin else [])
    subprocess.run(pack_cmd, check=True)
    pics_c = write_pics_c()

    clang = find_clang(bin_dir)
    srcs = [str(HERE / s) for s in SOURCES] + [str(PACK / "gen.c"), str(PACK / "rec_prg.c"), str(pics_c)]
    cmd = [str(clang), "--config", str(bin_dir / "mos-c64.cfg"), "-Oz", "-flto", "-Wall", "-Wextra",
           "-fno-ident", "-I", str(HERE), "-I", str(PACK), "-o", str(OUT / "view.prg")] + srcs
    print(" ".join(cmd), flush=True)
    subprocess.run(cmd, check=True)
    size = (OUT / "view.prg").stat().st_size
    print(f"built {OUT / 'view.prg'} ({size} bytes)", flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
