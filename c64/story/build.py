#!/usr/bin/env python3
"""Build the C64 story program: pack one frame (pack.py), compile main.c and copy.s with llvm-mos, and write an EasyFlash cartridge.

Usage: python c64/story/build.py [SCENE] [--lang da] [--say N]

The llvm-mos tools come from MOS_BIN (the folder with mos-clang and mos-c64.cfg). The default is the folder next to this
repository's checkout: MareNox-tools/llvm-mos/bin. Output in built/: story.prg and story.crt.

The cartridge: bank 0 holds the program's image ($0800 on, up to 8 KB) and the boot code (c64/lib/start/boot.s) at $E000;
banks 1 and 2 hold the rest of the image (the boot code copies them); bank 3 holds the picture (pic.bin, see pack.py),
which the program copies with cart_copy (c64/lib/copy/copy.s).
"""
import argparse
import os
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
LIB = HERE.parent / "lib"
OUT = HERE / "built"
PACK = OUT / "pack"
DEFAULT_BIN = Path("E:/Devstuff/GameDev/MareNox-tools/llvm-mos/bin")
MAX_PROGRAM = 0x2000 - 0x0800      # the image of bank 0 is up to $2000; the bitmap of the picture lies at $2000 on
PIC_BANK = 3


def find_tool(bin_dir: Path, name: str) -> Path:
    for ext in (".exe", ""):
        if (bin_dir / (name + ext)).exists():
            return bin_dir / (name + ext)
    raise SystemExit(f"no {name} in {bin_dir}: set MOS_BIN to the llvm-mos bin folder")


def sys_target(prg: bytes) -> int:
    """The address of SYS in the .prg's BASIC line: where the program starts (the BASIC line is made by mos-c64.cfg)."""
    at = prg.index(0x9E, 2)
    digits = b""
    i = at + 1
    while 0x30 <= prg[i] <= 0x39:
        digits += bytes([prg[i]])
        i += 1
    return int(digits)


def build_prg(bin_dir: Path, clang: Path) -> Path:
    srcs = [str(HERE / "main.c"), str(LIB / "copy" / "copy.s")]
    cmd = [str(clang), "--config", str(bin_dir / "mos-c64.cfg"), "-Oz", "-flto", "-Wall", "-Wextra",
           "-fno-ident", "-I", str(LIB), "-o", str(OUT / "story.prg"), f"-Wl,-Map,{OUT / 'story.map'}"] + srcs
    print(" ".join(cmd), flush=True)
    subprocess.run(cmd, check=True)
    prg = OUT / "story.prg"
    print(f"built {prg} ({prg.stat().st_size} bytes)", flush=True)
    return prg


def build_cart(bin_dir: Path, clang: Path, prg: Path, pics: dict, to: Path) -> None:
    sys.path.insert(0, str(LIB))
    from cart import crt
    work = OUT / "cart"
    work.mkdir(parents=True, exist_ok=True)
    ld = find_tool(bin_dir, "ld.lld")
    objcopy = find_tool(bin_dir, "llvm-objcopy")
    data = prg.read_bytes()
    start = sys_target(data)
    (work / "begin.s").write_text(f"; Written by c64/story/build.py: the program's start, as its BASIC line says it.\n"
                                  f".globl begin\n.set begin, 0x{start:04x}\n", encoding="ascii")
    for src, obj in ((LIB / "start" / "boot.s", work / "boot.o"), (work / "begin.s", work / "begin.o")):
        subprocess.run([str(clang), "--target=mos", "-c", str(src), "-o", str(obj)], check=True)
    subprocess.run([str(ld), "-T", str(HERE / "boot.ld"), str(work / "boot.o"), str(work / "begin.o"),
                    "-o", str(work / "boot.elf")], check=True)
    subprocess.run([str(objcopy), "-O", "binary", str(work / "boot.elf"), str(work / "boot.bin")], check=True)
    boot = (work / "boot.bin").read_bytes()
    assert len(boot) == 8192, "the boot code is one 8 KB half"
    image = b"\0" + data[2:]                  # byte k of the image is RAM $0800 + k
    assert len(image) <= 3 * 16384, "the image must fit in three banks"
    assert len(image) <= MAX_PROGRAM, f"the program ({len(image)} bytes) must stay below $2000 (the picture's bitmap)"
    image = image.ljust(3 * 16384, b"\0")
    banks = [image[0:8192] + boot, image[8192:24576], image[24576:40960]]
    for nr, data in sorted(pics.items()):
        assert nr >= PIC_BANK, "pictures come from bank 3 on"
        assert len(data) <= 16384, f"bank {nr} must fit in one bank"
    banks += [b""] * (max(pics) + 1 - len(banks)) if pics else []
    for nr, data in pics.items():
        banks[nr] = data
    to.write_bytes(crt(banks, "MARE NOX STORY"))
    print(f"built {to} ({to.stat().st_size} bytes)", flush=True)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("scene")
    ap.add_argument("--lang", default="da")
    args = ap.parse_args()
    bin_dir = Path(os.environ.get("MOS_BIN", DEFAULT_BIN))
    OUT.mkdir(exist_ok=True)
    subprocess.run([sys.executable, str(HERE / "pack.py"), args.scene, "--lang", args.lang], check=True)
    pics = {int(p.stem.split("-")[1]): p.read_bytes() for p in PACK.glob("bank-*.bin")}
    clang = find_tool(bin_dir, "mos-clang")
    prg = build_prg(bin_dir, clang)
    build_cart(bin_dir, clang, prg, pics, OUT / "story.crt")
    return 0


if __name__ == "__main__":
    sys.exit(main())
