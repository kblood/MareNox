#!/usr/bin/env python3
"""Builds the C64 game: python c64/game/build.py

Needs llvm-mos: MOS_BIN is the folder with mos-clang (default: MareNox-tools/llvm-mos/bin beside the repository).
Makes c64/game/built/marenox.crt, an EasyFlash cartridge, and marenox.map. The banks:

  0-3    the program, $0800 to $BFFF; the upper half of bank 0 is the boot code
  4-..   the pictures (pack.py), 256 records a bank
  then   one bank of words, letters, maps and sprites, one of the routines that move the map a letter
  then   one bank a tune: the player at $8000, the tune at $A000 (music.ld)"""
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
LIB = HERE.parent / "lib"
OUT = HERE / "built"
PACK = OUT / "pack"
BIN = Path(os.environ.get("MOS_BIN", "E:/Devstuff/GameDev/MareNox-tools/llvm-mos/bin"))
CORE = ["nox", "see", "way", "move", "fight", "work", "ai", "tables"]
GAME = ["main", "view", "panel", "hand"]
TUNES = ["title", "briefing", "defeat"] + [f"{s}-{k}" for s in ("quorum", "mandate", "remnant")
                                          for k in ("calm", "battle", "victory")]
BANK = 0x4000


def tool(name):
    for ext in (".exe", ""):
        if (BIN / (name + ext)).exists():
            return str(BIN / (name + ext))
    raise SystemExit(f"no {name} in {BIN}: set MOS_BIN to the llvm-mos bin folder")


def run(*cmd):
    subprocess.run([str(c) for c in cmd], check=True)


def symbols(elf):
    text = subprocess.run([tool("llvm-nm"), str(elf)], check=True, capture_output=True, text=True).stdout
    return {p[2]: int(p[0], 16) for p in (line.split() for line in text.splitlines()) if len(p) == 3}


def music():
    """The player, linked at $8000: its bytes and its entries."""
    run(tool("clang"), "--target=mos", "-c", HERE.parent / "music" / "music.s", "-o", OUT / "music.o")
    run(tool("ld.lld"), "-e", "0", "-T", HERE / "music.ld", OUT / "music.o", "-o", OUT / "music.bin")
    elf = OUT / "music.bin.elf"
    sym = symbols(elf if elf.exists() else OUT / "music.bin")
    player = (OUT / "music.bin").read_bytes()
    assert len(player) <= 0x2000, f"the player has {len(player)} bytes"
    tool_py = ROOT / "tools" / "music.py"

    def encode(t):
        src, data = ROOT / "music" / f"{t}.mus", OUT / f"{t}.tune"
        if not data.exists() or data.stat().st_mtime < max(src.stat().st_mtime, tool_py.stat().st_mtime):
            run(sys.executable, tool_py, "data", src, data)
        return data.read_bytes()

    with ThreadPoolExecutor(6) as pool:
        tunes = list(pool.map(encode, TUNES))
    banks = []
    for t, d in zip(TUNES, tunes):
        assert len(d) <= 0x2000, f"{t} has {len(d)} bytes"
        banks.append(player.ljust(0x2000, b"\xff") + d)
    return banks, {k: sym[k] for k in ("music_start", "music_frame", "music_borrow3")}


def scroll():
    """scroll.s: all 800 letters and their colours a letter to one side, four cells a turn of the loop."""
    out = ["; Written by c64/game/build.py.", ".section .text,\"ax\",@progbits"]
    out += [f"\tjmp {n}" for n in ("shift_left", "shift_right", "shift_up", "shift_down")]
    label = 0

    def row(to, frm, first, last, up):
        """cells first..last of row `to` from `frm` (addresses of a cell 0), ascending or descending."""
        nonlocal label
        n = last - first + 1
        lead = n % 4
        order = list(range(first, last + 1)) if up else list(range(last, first - 1, -1))
        for c in order[:lead]:
            for base in (0xC400, 0xD800):
                out.extend([f"\tlda ${base + frm + c:04x}", f"\tsta ${base + to + c:04x}"])
        rest = order[lead:]
        low = min(rest)
        turns = len(rest) // 4
        label += 1
        steps = range(4) if up else range(3, -1, -1)
        out.append(f"\tldx #{0 if up else 4 * (turns - 1)}")
        out.append(f"L{label}:")
        for k in steps:
            for base in (0xC400, 0xD800):
                out.extend([f"\tlda ${base + frm + low + k:04x},x", f"\tsta ${base + to + low + k:04x},x"])
        if up:
            out.extend(["\tinx"] * 4 + [f"\tcpx #{4 * turns}", f"\tbne L{label}"])
        else:
            out.extend(["\tdex"] * 4 + [f"\tbpl L{label}"])

    for name, rows, d in (("shift_left", range(20), 1), ("shift_right", range(20), -1),
                          ("shift_up", range(19), 40), ("shift_down", range(19, 0, -1), -40)):
        out.append(f"{name}:")
        for r in rows:
            at = r * 40
            if d == 1:
                row(at, at + 1, 0, 38, True)
            elif d == -1:
                row(at, at - 1, 1, 39, False)
            else:
                row(at, at + d, 0, 39, True)
        out.append("\trts")
    (OUT / "scroll.s").write_text("\n".join(out) + "\n", encoding="ascii")
    run(tool("clang"), "--target=mos", "-c", OUT / "scroll.s", "-o", OUT / "scroll.o")
    run(tool("ld.lld"), "-e", "0", "-T", HERE / "scroll.ld", OUT / "scroll.o", "-o", OUT / "scroll.elf")
    run(tool("llvm-objcopy"), "-O", "binary", OUT / "scroll.elf", OUT / "scroll.bin")
    return (OUT / "scroll.bin").read_bytes()


def program(entries, extra=(), name="marenox", main=GAME):
    srcs = [HERE / f"{s}.c" for s in main] + [HERE / "low.s", PACK / "gen.c"]
    srcs += [ROOT / "core" / f"{s}.c" for s in CORE]
    run(tool("clang"), "--config=" + str(BIN / "mos-common.cfg"), "-Os", "-mlto-zp=170", "-fno-ident", "-fdata-sections",
        "-Wall", "-Wextra", *extra, "-I", HERE, "-I", OUT, "-I", PACK, "-I", ROOT / "core",
        "-T", HERE / "link.ld", "-L", HERE, f"-Wl,-Map,{OUT / (name + '.map')}",
        *[f"-Wl,--defsym={k}={v}" for k, v in entries.items()], *[f"-Wl,-u,__do_{k}" for k in ("init_stack", "zero_bss", "zero_zp_bss", "copy_zp_data")],
        "-lcrt0", "-linit-stack", "-lzero-bss", "-lcopy-zp-data", "-lcrt", "-lc", "-o", OUT / f"{name}.bin", *srcs)
    return (OUT / f"{name}.bin").read_bytes(), symbols(OUT / f"{name}.bin.elf")


def boot(start):
    (OUT / "begin.s").write_text(f".globl begin\n.set begin, 0x{start:04x}\n", encoding="ascii")
    for s, o in ((HERE / "boot.s", "boot.o"), (OUT / "begin.s", "begin.o")):
        run(tool("clang"), "--target=mos", "-c", s, "-o", OUT / o)
    run(tool("ld.lld"), "-e", "0", "-T", HERE / "boot.ld", OUT / "boot.o", OUT / "begin.o", "-o", OUT / "boot.elf")
    run(tool("llvm-objcopy"), "-O", "binary", OUT / "boot.elf", OUT / "boot.bin")
    b = (OUT / "boot.bin").read_bytes()
    assert len(b) == 0x2000
    return b


def main():
    sys.path.insert(0, str(LIB))
    from cart import crt
    OUT.mkdir(exist_ok=True)
    run(sys.executable, HERE / "pack.py", "--out", PACK)
    pics = (PACK / "pics.bin").read_bytes()
    pics = [pics[i:i + BANK] for i in range(0, len(pics), BANK)]
    tunes, entries = music()
    misc = 4 + len(pics)
    (OUT / "banks.h").write_text("/* Written by c64/game/build.py. */\n"
                                 f"#define BANK_PICS 4\n#define BANK_MISC {misc}\n#define BANK_TUNES {misc + 2}\n"
                                 f"#define TUNE_TITLE {TUNES.index('title')}\n#define TUNE_DEFEAT {TUNES.index('defeat')}\n"
                                 f"#define TUNE_SIDES {TUNES.index('quorum-calm')}\n", encoding="ascii")
    shifts = scroll()
    image, sym = program({**entries, "BANK_SHIFT": misc + 1})
    b = boot(sym["_start"])
    full = image.ljust(0xB800, b"\0")
    assert len(full) == 0xB800, f"the program has {len(image)} bytes"
    banks = [full[:0x2000] + b, full[0x2000:0x6000], full[0x6000:0xA000], full[0xA000:]]
    banks += pics + [(PACK / "misc.bin").read_bytes(), shifts] + tunes
    (OUT / "marenox.crt").write_bytes(crt(banks, "MARE NOX"))
    end = sym["__heap_start"] if "__heap_start" in sym else sym["__bss_end"]
    (OUT / "marenox.sym").write_text("".join(f"{a:04x} {n}\n" for n, a in sorted(sym.items(), key=lambda kv: kv[1])))
    print(f"program {len(image)} bytes, with its memory to ${end:04x} of $c000; {len(banks)} banks", flush=True)


if __name__ == "__main__":
    main()
