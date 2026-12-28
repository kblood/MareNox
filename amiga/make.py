#!/usr/bin/env python3
"""The rules core and the picture on the Amiga: bootable disks (ADF) for the 68000, and the orders that test them in vAmiga.

  python amiga/make.py bench            amiga/built/bench-<part>.adf and .orders, for fight, walk and game
  python amiga/make.py view             amiga/built/view.adf and view.orders (the picture, 600 frames)
  python amiga/make.py game             amiga/built/war.adf and war.orders (the war of 600 ticks, the PC's checksums)
  python amiga/make.py sound            amiga/built/sound.adf and sound-a1200.adf (PAL sound timing)
  python amiga/make.py check game <output of the test>
  python amiga/make.py check input <output of the test with war-input.orders>
  python amiga/make.py check bench <part> <output of the test>
  python amiga/make.py check view <output of the test>
                                        reads what the emulator said: no fault, and the counts

The bench's numbers must be those the PC prints for the same bench (core/test/bench.c): made here by a host build,
and written into the orders as word orders. The time of a tick is what the CIA timer counted in nox_tick.

Tools, not shipped: AMIGA_GCC names the folder with m68k-amiga-elf-gcc, -nm and -objcopy (default: the GCC that
`cargo amiga setup` of rust-amiga unpacks in ~/.cargo/amiga/gcc/bin). PC_CC names a host C compiler for the PC's numbers
(default: clang, then gcc).
"""
import os
import re
import shutil
import struct
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
CORE = HERE.parent / "core"
OUT = HERE / "built"
# Where the boot block puts the program. The A500's chip memory at 0x40000 is free for AROS; on the A1200 that place is taken
# (AllocAbs fails there: probe in CI, run 52251136553), 0x100000 is free. Two disks: name.adf for the A500, name-a1200.adf.
MACHINES = {"a500": 0x40000, "a1200": 0x100000}
DISK = 901120                      # bytes of a DD disk (880 KB)
E_CLOCK = 709379                   # Hz: the CIA's clock on a PAL machine (the emulator is PAL)
PARTS = {"fight": (0, 300), "walk": (1, 300), "game": (2, 1500)}   # part number and ticks, as bench.c takes them
CORE_SRC = ["nox", "see", "way", "move", "fight", "work", "ai", "tables"]
WARNINGS = ["-std=c89", "-Wall", "-Wextra", "-pedantic", "-Werror"]
M68K = ["-m68000", "-Os", "-ffreestanding", "-fno-builtin", "-fno-common"]
VIEW_FRAMES = 600                  # the view's FRAMES_TO_HOLD in view.h
WAIT_PICTURES = 60000              # the test waits this many pictures (50 a second, 20 minutes) for a bench to end
MARK0 = 0x4A7D                     # the first told word of the bench (tell.h: TELL_MARK(0)); it proves the table is there
WAR_TICKS = 600                    # the war check: this many ticks, the checksum every 100 of them (game/ref.c)


def tool(name):
    """A tool of the GCC: in the folder AMIGA_GCC names, or else in the binutils folder beside it (m68k-amiga-elf/bin,
    where the vscode-amiga-debug package keeps nm and objcopy, without their prefix)."""
    folder = Path(os.environ.get("AMIGA_GCC") or Path.home() / ".cargo" / "amiga" / "gcc" / "bin")
    short = name.replace("m68k-amiga-elf-", "")
    for where, base in [(folder, name), (folder.parent / "m68k-amiga-elf" / "bin", short)]:
        for ext in ("", ".exe"):
            if (where / (base + ext)).exists():
                return str(where / (base + ext))
    sys.exit("no %s in %s: set AMIGA_GCC to the folder that has it" % (name, folder))


def pc_compiler():
    for name in [os.environ.get("PC_CC"), "clang", "gcc"]:
        if name and shutil.which(name):
            return name
    if Path("C:/Program Files/LLVM/bin/clang.exe").exists():
        return "C:/Program Files/LLVM/bin/clang.exe"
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
    # Only the numbers are wanted here: no -Werror (a host gcc warns at -O2 where clang does not; core/test/run.py is the warnings gate).
    run(pc_compiler(), "-std=c89", "-O2", "-DPART=%d" % number, "-DTICKS=%d" % ticks,
        *core_sources(), CORE / "test" / "bench.c", "-o", exe)
    return run(exe)


def orders_for(part, ticks, values):
    lines = ["# the test of the bench (%s, %d ticks): what the PC prints, as told words" % (part, ticks),
             "told 0 %d %d" % (MARK0, WAIT_PICTURES), "picture start 1",   # the boot has loaded the table; the first picture is kept
             "told 8 1 %d" % WAIT_PICTURES, "word 11 %d" % ticks, "word 12 %d" % len(values)]
    lines += ["word %d %d" % (13 + i, v) for i, v in enumerate(values)]
    lines.append("picture time 99")   # too few colours on purpose: the registers are printed, D0 holds the time
    return "\n".join(lines) + "\n"


def probe_orders(part):
    """A probe for a bench that does not end: where the processor is, in pictures and in a watch (the counts of the places
    it ran at, written to probe.txt in the output folder). The place of the told words is its first line."""
    return ("# a probe of the bench (%s): the processor's place at 3 times, then a watch of 500 pictures (10 s)\n"
            "told 0 %d %d\npicture p0 1\nrun 250\npicture p1 1\nrun 250\npicture p2 1\n"
            "watch probe.txt\nrun 500\nwatch\npicture p3 1\n" % (part, MARK0, WAIT_PICTURES))


def build_program(name, sources, defines, base):
    """Compiles and links one program for the 68000 at base. Returns its image, the file size on the disk
    (a multiple of 512) and the memory it takes (image, bss and stack)."""
    gcc = tool("m68k-amiga-elf-gcc")
    work = OUT / "obj" / name
    work.mkdir(parents=True, exist_ok=True)
    flags = [*M68K, "-I", HERE / "bench" / "inc", "-I", HERE / "view"]
    objects = []
    for src in sources:
        obj = work / (src.stem + ".o")
        if src.suffix == ".s":
            run(gcc, "-m68000", "-c", src, "-o", obj)
        else:
            run(gcc, *WARNINGS, *flags, *defines, "-c", src, "-o", obj)
        objects.append(obj)
    script = OUT / ("program-%x.ld" % base)
    script.write_text((HERE / "boot" / "program.ld").read_text().replace("PROGBASE = 0x40000;", "PROGBASE = 0x%X;" % base))
    elf = OUT / (name + ".elf")
    run(gcc, "-m68000", "-nostdlib", "-static", "-T", script, "-o", elf, *objects)
    symbols = run(tool("m68k-amiga-elf-nm"), elf)
    stack_top = int(re.search(r"([0-9a-f]+) [A-Za-z] _stack_top", symbols).group(1), 16)
    image = OUT / (name + ".bin")
    run(tool("m68k-amiga-elf-objcopy"), "-O", "binary", elf, image)
    data = image.read_bytes()
    file_size = (len(data) + 511) // 512 * 512
    return data, file_size, stack_top - base


def build_boot(file_size, memory, base):
    """The boot block, assembled and made bootable: sizes in its last eight bytes, then the checksum."""
    gcc = tool("m68k-amiga-elf-gcc")
    OUT.mkdir(parents=True, exist_ok=True)
    source = OUT / ("boot-%x.s" % base)
    source.write_text((HERE / "boot" / "boot.s").read_text().replace("0x40000", "0x%X" % base))
    obj = OUT / ("boot-%x.o" % base)
    run(gcc, "-m68000", "-c", source, "-o", obj)
    raw = OUT / ("boot-%x.bin" % base)
    run(tool("m68k-amiga-elf-objcopy"), "-O", "binary", obj, raw)
    block = bytearray(raw.read_bytes())
    if len(block) != 1024:
        sys.exit("the boot block is %d bytes, not 1024" % len(block))
    block[1016:1020] = file_size.to_bytes(4, "big")
    block[1020:1024] = memory.to_bytes(4, "big")
    block[4:8] = checksum(bytes(block)).to_bytes(4, "big")
    return bytes(block)


def make_adf(name, sources, defines):
    """One disk for each machine: name.adf for the A500, name-a1200.adf for the A1200. Returns (adf, file size, memory) of the A500's."""
    first = None
    for machine, base in MACHINES.items():
        suffix = "" if machine == "a500" else "-" + machine
        data, file_size, memory = build_program(name + suffix, sources, defines, base)
        if file_size + 1024 > DISK:
            sys.exit("the program is too big for a disk")
        block = build_boot(file_size, memory, base)
        disk = (block + data.ljust(file_size, b"\0")).ljust(DISK, b"\0")
        adf = OUT / (name + suffix + ".adf")
        adf.write_bytes(disk)
        first = first or (adf, file_size, memory)
    return first


def bench_sources():
    return ([HERE / "boot" / "start.s", HERE / "boot" / "rt.c", HERE / "bench" / "main.c", HERE / "bench" / "tell.c"]
            + core_sources())


def bench():
    for part, (number, ticks) in PARTS.items():
        adf, file_size, memory = make_adf("bench-" + part, bench_sources(),
                                          ["-DPART=%d" % number, "-DTICKS=%d" % ticks])
        values = numbers(reference(part, ticks, number))
        (OUT / ("bench-%s.orders" % part)).write_text(orders_for(part, ticks, values))
        (OUT / ("probe-%s.orders" % part)).write_text(probe_orders(part))
        print("%s: %s, program %d bytes on the disk, %d bytes of memory, %d numbers for the test"
              % (part, adf.name, file_size, memory, len(values)))


def view():
    OUT.mkdir(parents=True, exist_ok=True)
    art = OUT / "art.c"
    run(sys.executable, HERE / "view" / "convert.py", art)
    sources = [HERE / "boot" / "start.s", HERE / "boot" / "rt.c", HERE / "view" / "view.c", art]
    adf, file_size, memory = make_adf("view", sources, [])
    orders = ("# the view: the test waits for the program (its told marks), a day picture and a night picture, then the frames are done\n"
              "# (told word 8) and the counts are held in D0 to D4; a frame can take longer than 20 ms, so the frames are waited for\n"
              "told 0 %d %d\nrun 100\npicture day 20\nrun 100\npicture night 12\n"
              "told 8 1 %d\npicture held 20\npicture counts 99\n" % (MARK0, WAIT_PICTURES, WAIT_PICTURES))
    (OUT / "view.orders").write_text(orders)
    print("view: %s, program %d bytes on the disk, %d bytes of memory" % (adf.name, file_size, memory))


def check_bench(part, text):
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


def game_sources():
    return ([HERE / "boot" / "start.s", HERE / "boot" / "rt.c", HERE / "bench" / "tell.c", HERE / "game" / "war.c",
             HERE / "game" / "hand.c", HERE / "game" / "setup.c", OUT / "warart.c"] + core_sources())


def reference_war():
    """The PC's checksums of the same war (game/ref.c with game/setup.c), every 100 ticks."""
    OUT.mkdir(parents=True, exist_ok=True)
    exe = OUT / ("pc-war%s" % (".exe" if os.name == "nt" else ""))
    run(pc_compiler(), "-std=c89", "-O2", *core_sources(), HERE / "game" / "setup.c", HERE / "game" / "ref.c", "-o", exe)
    values = [int(m.group(2), 16) for m in re.finditer(r"sum (\d+) ([0-9a-f]{4})", run(exe))]
    if len(values) != WAR_TICKS // 100:
        sys.exit("the PC's war gave %d checksums, not %d" % (len(values), WAR_TICKS // 100))
    return values


def war_orders(values):
    lines = ["# the war: %d ticks, the computer on both sides, the checksums every 100 ticks are the PC's (game/ref.c)" % WAR_TICKS,
             "# 'first' is the picture of tick 1 and 'end' that of the last tick: their times give the ticks a second",
             "told 0 %d %d" % (MARK0, WAIT_PICTURES), "told 11 1 %d" % WAIT_PICTURES, "picture first 1", "run 100", "picture start 12",
             "run 1000", "picture middle 12", "run 1000", "picture later 12",
             "told 8 1 %d" % WAIT_PICTURES, "picture end 12",
             "word 11 %d" % WAR_TICKS, "word 12 %d" % len(values)]
    lines += ["word %d %d" % (13 + i, v) for i, v in enumerate(values)]
    lines.append("picture time 99")   # too few colours on purpose: the registers are printed, D0 holds the time of the rules
    return "\n".join(lines) + "\n"


INPUT_TICK = 183                   # the computer's first unit of slot 0 stands at tile (7, 7) from tick 183 to 188 (the PC's run)
INPUT_UNIT = (7, 7)                # tile of that unit; the pointer starts at (160, 128), the centre of a tile is 8 dots in


def war_input_orders():
    """The pointer, the clicks and the orders (step 2): the war changes with the orders, so there is no checksum here. The
    rules are the PC's, so the unit is where the PC's run has it at tick INPUT_TICK: the test waits for that tick (told word 11),
    clicks the unit, orders it to a tile of ground, clicks the ground, and lets the window scroll at the edge. The hand's counts
    are checked as told words (19: orders, 20: clicks that chose) and printed in the registers (D1, D2) at the end."""
    ux, uy = INPUT_UNIT
    # the pointer goes from (160, 128) to the unit's centre (ux * 16 + 8, uy * 16 + 8), then to the ground at (12, 9)
    to_unit = (ux * 16 + 8 - 160, uy * 16 + 8 - 128)
    to_ground = (12 * 16 + 8 - (ux * 16 + 8), 9 * 16 + 8 - (uy * 16 + 8))
    return ("# the pointer, clicks and orders: the unit at tick %d, one click chooses it, a right click orders it, a click on ground\n"
            "# chooses nothing, the window scrolls at the edge; the war's end holds with the counts in D1 and D2\n"
            "told 0 %d %d\ntold 11 %d %d\npicture pointer 12\nmove %d %d\nrun 2\npicture pointed 12\nleft\nrun 10\n"
            "move %d %d\nrun 5\nright\nrun 10\npicture ordered 12\nleft\nrun 10\nword 19 1\nword 20 2\n"
            "move 200 0\nrun 300\npicture scrolled 4\n"      # the window is over unseen fog at the edge: few colours (6 and 7 in CI)
            "told 8 1 %d\npicture end 4\npicture time 99\n"
            % (INPUT_TICK, MARK0, WAIT_PICTURES, INPUT_TICK, WAIT_PICTURES, to_unit[0], to_unit[1], to_ground[0], to_ground[1],
               WAIT_PICTURES))


def game():
    OUT.mkdir(parents=True, exist_ok=True)
    run(sys.executable, HERE / "view" / "convert.py", OUT / "art.c", OUT / "warart.c")
    values = reference_war()
    adf, file_size, memory = make_adf("war", game_sources(), [])
    (OUT / "war.orders").write_text(war_orders(values))
    (OUT / "war-input.orders").write_text(war_input_orders())
    print("war: %s, program %d bytes on the disk, %d bytes of memory, %d checksums for the test"
          % (adf.name, file_size, memory, len(values)))


def allocated_elf_bytes(path):
    """Sum the allocated sections of a big-endian ELF32 object, including BSS."""
    data = path.read_bytes()
    if data[:6] != b"\x7fELF\x01\x02":
        sys.exit(f"expected big-endian ELF32: {path}")
    start, = struct.unpack_from(">I", data, 32)  # e_shoff
    stride, count = struct.unpack_from(">HH", data, 46)  # e_shentsize, e_shnum
    total = 0
    for at in range(start, start + stride * count, stride):
        flags, _, _, size = struct.unpack_from(">4I", data, at + 8)
        if flags & 2:  # SHF_ALLOC
            total += size
    return total


def sound():
    source = HERE / "sound"
    generated = OUT / "sound-bank"
    run(sys.executable, source / "convert.py", generated)
    adf, file_size, memory = make_adf("sound", [HERE / "boot" / "start.s", source / "music.c",
                                                generated / "sound_data.c", source / "test" / "disk.c"],
                                      ["-I", str(source), "-I", str(generated)])
    objects = OUT / "obj" / "sound"
    resident = sum(allocated_elf_bytes(objects / name) for name in ("music.o", "sound_data.o"))
    if not 0 < resident <= 60000 - 256:
        sys.exit("sound bank exceeds 60,000 bytes including the 256-byte stack allowance")
    (OUT / "sound.orders").write_text(f"told 0 {MARK0} 3000\ntold 8 1 40000\nsound 12\n")
    print(f"{adf.name}: {file_size} disk bytes, {memory} boot bytes, {resident} resident sound bytes")


def check_game(text):
    """The war ran its 600 ticks, every order to a told word was met, no picture was too poor, and the time of the rules."""
    if "fault:" in text or "of the Amiga in" not in text:
        sys.exit("the test failed:\n" + text)
    if re.search(r"`[^`]*`: (it is|waited too long|there are no)", text) or "too few, at least 12 " in text:
        sys.exit("the war differs from the PC's, or a picture is too poor:\n" + text)
    m = re.search(r"too few, at least 99 were asked for; D0 to D7, A0 to A7: ([0-9a-f]+)", text)
    if not m:
        sys.exit("no time in the test's output:\n" + text)
    spent = int(m.group(1), 16)
    first = re.search(r"([\d.]+) s: first,", text)
    end = re.search(r"([\d.]+) s: end,", text)
    if not first or not end:
        sys.exit("no pictures of the first and the last tick in the test's output:\n" + text)
    seconds = float(end.group(1)) - float(first.group(1))
    print("war: %d ticks, all checksums equal the PC's; a tick took %d E-clock units, %.0f us on a 68000 at 7.09 MHz; "
          "%d ticks took %.1f s of Amiga time, %.2f ticks a second (10 is the goal)"
          % (WAR_TICKS, spent // WAR_TICKS, spent / WAR_TICKS / E_CLOCK * 1e6, WAR_TICKS - 1, seconds,
             (WAR_TICKS - 1) / seconds))


def check_input(text):
    """The pointer, the clicks and the orders ran to the end of the war: no fault, the told word of the end came, the pictures
    had colours, and the hand's counts are the ones the script makes: one unit ordered by one right click, two clicks that chose
    (D1 and D2 at the end; the words 19 and 20 are checked by the orders themselves)."""
    short = [int(n) for n in re.findall(r"too few, at least (\d+) were asked for", text)]
    if "fault:" in text or "of the Amiga in" not in text or "waited too long" in text or any(n != 99 for n in short):
        sys.exit("the test failed:\n" + text)
    m = re.search(r"too few, at least 99 were asked for; D0 to D7, A0 to A7: ([0-9a-f]+) ([0-9a-f]+) ([0-9a-f]+)", text)
    if not m:
        sys.exit("no counts in the test's output:\n" + text)
    spent, orders, clicks = (int(x, 16) for x in m.groups())
    if (orders, clicks) != (1, 2):
        sys.exit("the hand counted %d orders and %d clicks that chose, not 1 and 2:\n%s" % (orders, clicks, text))
    print("input: the pointer, clicks and orders ran to the end of the war; orders %d, clicks that chose %d; "
          "a tick took %d E-clock units, %.0f us on a 68000 at 7.09 MHz (the pictures are in the artifact)"
          % (orders, clicks, spent // WAR_TICKS, spent / WAR_TICKS / E_CLOCK * 1e6))


def check_view(text):
    """The view ran to the end, every picture had enough colours, and the counts are in the registers."""
    if "fault:" in text or "of the Amiga in" not in text:
        sys.exit("the test failed:\n" + text)
    # day 20, night 12, held 20: a picture below its own number is a blank or a half-drawn screen (the counts picture asks for 99)
    if any(int(n) != 99 for n in re.findall(r"too few, at least (\d+) were asked for", text)):
        sys.exit("a picture has too few colours:\n" + text)
    m = re.search(r"too few, at least 99 were asked for; D0 to D7, A0 to A7: ((?:[0-9a-f]+ ){5})", text)
    if not m:
        sys.exit("no counts in the test's output:\n" + text)
    frames, all_work, scroll_work, moves, units = (int(x, 16) for x in m.group(1).split())
    if frames != VIEW_FRAMES:
        sys.exit("the view ran %d frames, not %d" % (frames, VIEW_FRAMES))
    per = lambda n: n / frames / E_CLOCK * 1e3
    print("view: %d frames, a frame took %.2f ms of work on a 68000 at 7.09 MHz (units %.2f ms, camera moves %d: "
          "%.2f ms each)" % (frames, per(all_work), per(units), moves, scroll_work / max(moves, 1) / E_CLOCK * 1e3))


def main(argv):
    if argv[1:2] == ["bench"]:
        return bench()
    if argv[1:2] == ["view"]:
        return view()
    if argv[1:2] == ["game"]:
        return game()
    if argv[1:2] == ["sound"]:
        return sound()
    if argv[1:2] == ["check"] and len(argv) == 4 and argv[2] == "game":
        return check_game(Path(argv[3]).read_text(errors="replace"))
    if argv[1:2] == ["check"] and len(argv) == 4 and argv[2] == "input":
        return check_input(Path(argv[3]).read_text(errors="replace"))
    if argv[1:2] == ["check"] and len(argv) == 5 and argv[2] == "bench":
        return check_bench(argv[3], Path(argv[4]).read_text(errors="replace"))
    if argv[1:2] == ["check"] and len(argv) == 4 and argv[2] == "view":
        return check_view(Path(argv[3]).read_text(errors="replace"))
    sys.exit(__doc__)


if __name__ == "__main__":
    main(sys.argv)
