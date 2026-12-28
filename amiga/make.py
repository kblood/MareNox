#!/usr/bin/env python3
"""The rules core on the Amiga: bootable disks (ADF) of the bench for the 68000, and the orders that test them in vAmiga.

  python amiga/make.py bench            amiga/built/bench-<part>.adf and bench-<part>.orders, for fight, walk and game
  python amiga/make.py check <part> <output of the test>
                                        reads what the emulator said: the words of the bench and the time of a tick

The numbers that the Amiga must print are those the PC prints for the same bench (core/test/bench.c), taken from a
host build made here: the checksums must be equal, and the time is what the CIA timer counted in nox_tick.

Tools, not shipped: AMIGA_GCC names the folder with m68k-amiga-elf-gcc, -nm and -objcopy (default: the GCC that
`cargo amiga setup` of rust-amiga unpacks in ~/.cargo/amiga/gcc/bin). PC_CC names a host C compiler for the PC's numbers
(default: clang, then gcc).
"""
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
CORE = HERE.parent / "core"
OUT = HERE / "built"
PROGBASE = 0x40000                 # the boot block loads the program here
DISK = 901120                      # bytes of a DD disk (880 KB)
E_CLOCK = 709379                   # Hz: the CIA's clock on a PAL machine (the emulator is PAL)
PARTS = {"fight": (0, 300), "walk": (1, 300), "game": (2, 1500)}   # part number and ticks, as bench.c takes them
CORE_SRC = ["nox", "see", "way", "move", "fight", "work", "ai", "tables"]
WARNINGS = ["-std=c89", "-Wall", "-Wextra", "-pedantic", "-Werror"]
M68K = ["-m68000", "-Os", "-ffreestanding", "-fno-builtin", "-fno-common"]


def tool(name):
    folder = Path(os.environ.get("AMIGA_GCC") or Path.home() / ".cargo" / "amiga" / "gcc" / "bin")
    for ext in ("", ".exe"):
        if (folder / (name + ext)).exists():
            return str(folder / (name + ext))
    sys.exit("no %s in %s: set AMIGA_GCC to the folder that has it" % (name, folder))


def pc_compiler():
    for name in [os.environ.get("PC_CC"), "clang", "gcc"]:
        if name and shutil.which(name):
            return name
    for path in ["C:/Program Files/LLVM/bin/clang.exe"]:
        if Path(path).exists():
            return path
    sys.exit("no host C compiler: set PC_CC")


def run(*cmd):
    cmd = [str(c) for c in cmd]
    done = subprocess.run(cmd, capture_output=True, text=True)
    if done.returncode:
        sys.exit("%s\n%s%s" % (" ".join(cmd), done.stdout, done.stderr))
    return done.stdout


def core_sources():
    return [CORE / (name + ".c") for name in CORE_SRC]


def checksum(block):
    """The boot block's checksum: the sum of its longs with the carry folded back, without the checksum itself, inverted."""
    total = 0
    for i in range(0, 1024, 4):
        if i == 4:
            continue
        total += int.from_bytes(block[i:i + 4], "big")
        total = (total & 0xFFFFFFFF) + (total >> 32)
    return (~total) & 0xFFFFFFFF


def numbers(text):
    """The numbers the bench prints, in the order the told words get them: 'T 24 73b4' is 24 and 0x73b4, 'units' its four."""
    values = []
    for line in text.splitlines():
        m = re.fullmatch(r"T (\d+) ([0-9a-f]{4})", line)
        if m:
            values += [int(m.group(1)), int(m.group(2), 16)]
        elif line.startswith("units "):
            values += [int(x) for x in re.findall(r"\d+", line)]
    return values


def reference(part, ticks, number):
    """The PC's numbers for this part: the same bench, built by the host compiler."""
    OUT.mkdir(parents=True, exist_ok=True)
    exe = OUT / ("pc-%s%s" % (part, ".exe" if os.name == "nt" else ""))
    run(pc_compiler(), *WARNINGS, "-O2", "-DPART=%d" % number, "-DTICKS=%d" % ticks,
        *core_sources(), CORE / "test" / "bench.c", "-o", exe)
    return run(exe)


def orders_for(part, ticks, values):
    lines = ["# the test of the bench (%s, %d ticks): what the PC prints, as told words" % (part, ticks),
             "told 8 1 3000", "word 11 %d" % ticks, "word 12 %d" % len(values)]
    lines += ["word %d %d" % (13 + i, v) for i, v in enumerate(values)]
    lines.append("picture time 99")   # too few colours on purpose: the registers are printed, D0 holds the time
    return "\n".join(lines) + "\n"


def build_program(part, number, ticks):
    """Compiles the bench of one part for the 68000 and returns the program's image (its bytes), memory size and file size."""
    gcc = tool("m68k-amiga-elf-gcc")
    work = OUT / "obj" / part
    work.mkdir(parents=True, exist_ok=True)
    flags = [*M68K, "-I", HERE / "bench" / "inc"]
    objects = [work / "start.o", work / "main.o", work / "tell.o"]
    run(gcc, *flags, "-c", HERE / "boot" / "start.s", "-o", objects[0])
    run(gcc, *WARNINGS, *flags, "-c", HERE / "bench" / "main.c", "-DPART=%d" % number, "-DTICKS=%d" % ticks, "-o", objects[1])
    run(gcc, *WARNINGS, *flags, "-c", HERE / "bench" / "tell.c", "-o", objects[2])
    run(gcc, *WARNINGS, *flags, "-c", HERE / "boot" / "rt.c", "-o", work / "rt.o")
    objects.append(work / "rt.o")
    for name in CORE_SRC:
        obj = work / (name + ".o")
        run(gcc, *WARNINGS, *flags, "-c", CORE / (name + ".c"), "-o", obj)
        objects.append(obj)
    elf = OUT / ("bench-%s.elf" % part)
    run(gcc, "-m68000", "-nostdlib", "-static", "-T", HERE / "boot" / "program.ld", "-o", elf, *objects)
    symbols = run(tool("m68k-amiga-elf-nm"), elf)
    stack_top = int(re.search(r"([0-9a-f]+) [A-Za-z] _stack_top", symbols).group(1), 16)
    image = OUT / ("bench-%s.bin" % part)
    run(tool("m68k-amiga-elf-objcopy"), "-O", "binary", elf, image)
    data = image.read_bytes()
    file_size = (len(data) + 511) // 512 * 512
    memory = stack_top - PROGBASE
    return data, file_size, memory


def build_boot(file_size, memory):
    """The boot block, assembled and made bootable: sizes in its last eight bytes, then the checksum."""
    gcc = tool("m68k-amiga-elf-gcc")
    OUT.mkdir(parents=True, exist_ok=True)
    obj = OUT / "boot.o"
    run(gcc, "-m68000", "-c", HERE / "boot" / "boot.s", "-o", obj)
    raw = OUT / "boot.bin"
    run(tool("m68k-amiga-elf-objcopy"), "-O", "binary", obj, raw)
    block = bytearray(raw.read_bytes())
    if len(block) != 1024:
        sys.exit("the boot block is %d bytes, not 1024" % len(block))
    block[1016:1020] = file_size.to_bytes(4, "big")
    block[1020:1024] = memory.to_bytes(4, "big")
    block[4:8] = checksum(bytes(block)).to_bytes(4, "big")
    return bytes(block)


def make_adf(part, ticks, number):
    data, file_size, memory = build_program(part, number, ticks)
    if file_size + 1024 > DISK:
        sys.exit("the program is too big for a disk")
    block = build_boot(file_size, memory)
    disk = block + data.ljust(file_size, b"\0")
    disk = disk.ljust(DISK, b"\0")
    adf = OUT / ("bench-%s.adf" % part)
    adf.write_bytes(disk)
    return adf, file_size, memory


def bench():
    for part, (number, ticks) in PARTS.items():
        adf, file_size, memory = make_adf(part, ticks, number)
        values = numbers(reference(part, ticks, number))
        (OUT / ("bench-%s.orders" % part)).write_text(orders_for(part, ticks, values))
        print("%s: %s, program %d bytes on the disk, %d bytes of memory, %d numbers for the test"
              % (part, adf.name, file_size, memory, len(values)))


def check(part, text):
    """What the test said: no fault, and the time of a tick from D0 (the time order prints the registers)."""
    if "fault:" in text or "of the Amiga in" not in text:
        sys.exit("the test failed:\n" + text)
    m = re.search(r"too few, at least \d+ were asked for; D0 to D7, A0 to A7: ([0-9a-f]+)", text)
    if not m:
        sys.exit("no time in the test's output:\n" + text)
    spent = int(m.group(1), 16)
    ticks = PARTS[part][1]
    micro = spent / ticks / E_CLOCK * 1e6
    print("bench-%s: %d ticks, all numbers equal the PC's; a tick took %d E-clock units, %.0f us on a 68000 at 7.09 MHz"
          % (part, ticks, spent // ticks, micro))


def main(argv):
    if argv[1:2] == ["bench"]:
        return bench()
    if argv[1:2] == ["check"] and len(argv) == 4:
        return check(argv[2], Path(argv[3]).read_text(errors="replace"))
    sys.exit(__doc__)


if __name__ == "__main__":
    main(sys.argv)
