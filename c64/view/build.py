#!/usr/bin/env python3
"""Build the C64 view: pack the art (pack.py), then compile the .prg with llvm-mos.

Usage: python c64/view/build.py [--standin]

The llvm-mos tools come from MOS_BIN (the folder with mos-clang and mos-c64.cfg). The default is the folder
next to this repository's checkout: MareNox-tools/llvm-mos/bin.
Output: c64/view/built/view.prg, and view.crt: an EasyFlash cartridge that copies the .prg's image into RAM
(lib/start/boot.s, bevy-retro) and goes to the program's start at $080D.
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
LIB = HERE.parent / "lib"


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


def sys_target(prg: bytes) -> int:
    """The address of SYS in the .prg's BASIC line, which is where the program starts."""
    at = prg.index(0x9E, 2)                       # the SYS token
    digits = b""
    i = at + 1
    while 0x30 <= prg[i] <= 0x39:
        digits += bytes([prg[i]])
        i += 1
    return int(digits)


def build_cart(bin_dir: Path, clang: Path, prg: Path, to: Path) -> None:
    """The EasyFlash cartridge. Bank 0: RAM image $0800 to $27FF and the boot code at $E000; banks 1 and 2: the rest.
    The copier in boot.s reads the image from $8000 on, so byte k of the image is RAM $0800 + k."""
    sys.path.insert(0, str(LIB))
    from cart import crt
    work = OUT / "cart"
    work.mkdir(exist_ok=True)
    ld = bin_dir / ("ld.lld.exe" if (bin_dir / "ld.lld.exe").exists() else "ld.lld")
    objcopy = bin_dir / ("llvm-objcopy.exe" if (bin_dir / "llvm-objcopy.exe").exists() else "llvm-objcopy")
    start = sys_target(prg.read_bytes())
    (work / "begin.s").write_text(f"; Written by c64/view/build.py: the program's start, as its BASIC line says it.\n"
                                  f".globl begin\n.set begin, 0x{start:04x}\n", encoding="ascii")
    for src, obj in ((LIB / "start" / "boot.s", work / "boot.o"), (work / "begin.s", work / "begin.o")):
        subprocess.run([str(clang), "--target=mos", "-c", str(src), "-o", str(obj)], check=True)
    subprocess.run([str(ld), "-T", str(HERE / "cart" / "boot.ld"), str(work / "boot.o"), str(work / "begin.o"),
                    "-o", str(work / "boot.elf")], check=True)
    subprocess.run([str(objcopy), "-O", "binary", str(work / "boot.elf"), str(work / "boot.bin")], check=True)
    boot = (work / "boot.bin").read_bytes()
    assert len(boot) == 8192, "the boot code is one 8 KB half"
    image = b"\0" + prg.read_bytes()[2:]          # byte k of the image is RAM $0800 + k
    assert len(image) <= 3 * 16384, "the image must fit in three banks"
    image = image.ljust(3 * 16384, b"\0")
    banks = [image[0:8192] + boot, image[8192:24576], image[24576:40960]]
    to.write_bytes(crt(banks, "MARE NOX"))
    print(f"built {to} ({to.stat().st_size} bytes)", flush=True)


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
           "-fno-ident", "-I", str(HERE), "-I", str(PACK), "-o", str(OUT / "view.prg"),
           f"-Wl,-Map,{OUT / 'view.map'}"] + srcs
    print(" ".join(cmd), flush=True)
    subprocess.run(cmd, check=True)
    size = (OUT / "view.prg").stat().st_size
    print(f"built {OUT / 'view.prg'} ({size} bytes)", flush=True)
    build_cart(bin_dir, clang, OUT / "view.prg", OUT / "view.crt")
    return 0


if __name__ == "__main__":
    sys.exit(main())
