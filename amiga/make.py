#!/usr/bin/env python3
"""The rules core and the picture on the Amiga: bootable disks (ADF) for the 68000, and the orders that test them in vAmiga.

  python amiga/make.py bench            amiga/built/bench-<part>.adf and .orders, for fight, walk and game
  python amiga/make.py view             amiga/built/view.adf and view.orders (the picture, 600 frames; one disk, both machines)
  python amiga/make.py game             amiga/built/war-check.adf (the war of 600 ticks, the PC's checksums; war.orders and
                                        war-input.orders), campaign-test.adf (campaign.orders) and mare-nox-amiga.adf (the game)
  python amiga/make.py loader           amiga/built/loadtest.adf and loadtest.orders (the loader's test, four files)
  python amiga/make.py sound            amiga/built/sound.adf (both machines; PAL sound timing)
  python amiga/make.py check loader <output of the test>
  python amiga/make.py check game <output of the test>
  python amiga/make.py check war-long <output of the test with war-long.orders (3000 ticks, the pointer moving)>
  python amiga/make.py check campaign <output of the test with campaign.orders>
  python amiga/make.py check warui <output of the test with warui.orders (the war's boxes, English and Danish)>
  python amiga/make.py check input <output of the test with war-input.orders>
  python amiga/make.py check bench <part> <output of the test>
  python amiga/make.py check view <output of the test>
  python amiga/make.py check nomem <output of the test with nomem.orders (no slow memory)>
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
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "disk"))
import lz  # noqa: E402  the packer (disk/lz.py)
import layout  # noqa: E402  the disk's layout (disk/layout.py), shared with the loader's tests
import assets  # noqa: E402  the campaign's files (disk/assets.py: pictures, texts, font, the story)
import campaign_files  # noqa: E402  the words, the missions and the logo (disk/campaign_files.py)
import testfiles  # noqa: E402
import unpack_cases  # noqa: E402  the unpacker's test streams and their reference results (disk/unpack_cases.py)

CORE = HERE.parent / "core"
OUT = HERE / "built"
# Where the boot block puts each machine's program. The A500's chip memory at 0x40000 is free for AROS; on the A1200 that
# place is taken in AROS (run 52251136553). The player disk has a third layout at $50000 for AGA with 1 MB.
DISK = layout.DISK                 # bytes of a DD disk (880 KB)
TABLE = 856                        # six entries of six longs (chip and CPU parts for OCS, AGA and 1 MB AGA)
                                   # then the disk offset of the memory message
MESSAGE = 2048                     # bytes the boot block reads of the memory message (boot/nomem.s)
E_CLOCK = 709379                   # Hz: the CIA's clock on a PAL machine (the emulator is PAL)
PARTS = {"fight": (0, 300), "walk": (1, 300), "game": (2, 1500)}   # part number and ticks, as bench.c takes them
CORE_SRC = ["nox", "see", "way", "move", "fight", "work", "ai", "tables"]
WARNINGS = ["-std=c89", "-Wall", "-Wextra", "-pedantic", "-Werror"]
M68K = ["-m68000", "-Os", "-ffreestanding", "-fno-builtin", "-fno-common", "-fdata-sections"]
VIEW_FRAMES = 600                  # the view's FRAMES_TO_HOLD in view.h
WAIT_PICTURES = 60000              # the test waits this many pictures (50 a second, 20 minutes) for a bench to end
MARK0 = 0x4A7D                     # the first told word of the bench (tell.h: TELL_MARK(0)); it proves the table is there
COMPILE_JOBS = min(6, os.cpu_count() or 1)         # C files compiled at a time
WAR_TICKS = 600                    # the war check: this many ticks, the checksum every 100 of them (game/ref.c)
WAR_LONG_TICKS = 3000              # the long war (war-long.adf): 3000 ticks, the pointer moves all the time, no clicks
FREE_LEFT = 12 * 1024              # what the game leaves free in the chip and in the slow part of the A500, for later changes
MACHINES = {"a500": 0x40000, "a1200": 0x100000, "aga1mb": 0x50000}   # the chip part's base (the boot block's AllocAbs)
DATA_BASE = {"a500": 0xC10000, "a1200": 0x170000, "aga1mb": 0xBC000}  # the data area: the files read from the disk (game/disk.c); the
                                                  # A1200's is above its slow part, with room for the computer's code to grow
DATA_ROOM = 0x38000                               # 224 KB; check_data_room() adds up all that a game can hold at once
SLOW_BASE = {"a500": 0xC10000 + DATA_ROOM, "a1200": 0x138000, "aga1mb": 0x88000}  # the slow part's base: the A500's slow memory above its data area; the A1200's
                                                  # part of its chip memory, above the chip part and below the data area
CHIP_LEN = {"a500": 0x40000, "a1200": 0x38000, "aga1mb": 0x38000}     # room for the chip part (A500: all its 256 KB above $40000)
SLOW_LEN = {"a500": 0xC80000 - SLOW_BASE["a500"], "a1200": DATA_BASE["a1200"] - SLOW_BASE["a1200"],
            "aga1mb": DATA_BASE["aga1mb"] - SLOW_BASE["aga1mb"]}
# the symbols the custom chips or the disk's DMA read: they go to the chip part (make.py checks the link map; boot/program2.ld
# places them by name, the sources are compiled with -fdata-sections)
CHIP_SYMS = ["scr_bits", "copper", "pointer_data", "raw_words", "bld_planes", "unit_planes", "bld_masks", "unit_masks",
             "ground_planes", "ground_dim", "ground_mask", "zero16", "sel_mask", "frame_mask",
             "frame_dots", "blank_sprite", "snd_wave", "war_bytes", "dot_mask", "fx_mask", "fr_mask", "dither_mask", "wreck_mask"]
LAST_PARTS = {}                                   # the parts of the last game programs, for the memory report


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


def build_boot(entries, message):
    """The boot block, assembled and made bootable: the table (two entries for each machine, see boot.s), then the checksum.
    entries: (disk offset, file size, memory, base, read address, unpacked end); message: the memory message's disk offset."""
    gcc = tool("m68k-amiga-elf-gcc")
    OUT.mkdir(parents=True, exist_ok=True)
    obj = OUT / "boot.o"
    run(gcc, "-m68000", "-c", HERE / "boot" / "boot.s", "-o", obj)
    raw = OUT / "boot.bin"
    run(tool("m68k-amiga-elf-objcopy"), "-O", "binary", obj, raw)
    block = bytearray(raw.read_bytes())
    if len(block) != layout.BOOT:
        sys.exit("the boot block is %d bytes, not %d" % (len(block), layout.BOOT))
    for i, entry in enumerate(entries):
        for j, value in enumerate(entry):
            at = TABLE + 24 * i + 4 * j
            block[at:at + 4] = value.to_bytes(4, "big")
    at = TABLE + 24 * 6
    block[at:at + 4] = message.to_bytes(4, "big")
    block[4:8] = checksum(bytes(block)).to_bytes(4, "big")
    return bytes(block)


def link_script(text, values):
    """The linker script with its placeholders replaced by make.py's numbers (CHIPB and the rest are words of program2.ld)."""
    for key in ("CHIPLEN", "SLOWLEN", "CHIPB", "SLOWB"):
        text = re.sub(r"\b%s\b" % key, "0x%X" % values[key], text)
    return text


def compile_sources(work, sources, defines):
    """Compiles the sources into work (C with the 68000 flags and -fdata-sections, so the linker can place each variable)."""
    gcc = tool("m68k-amiga-elf-gcc")
    work.mkdir(parents=True, exist_ok=True)
    flags = [*M68K, "-I", HERE / "bench" / "inc", "-I", HERE / "view", "-I", OUT]
    # The core and the disk both have a save.c, and unpack.c and unpack.s share a stem.
    objects = [work / ("core_save.o" if src == CORE / "save.c" else
                       src.stem + ("_s" if src.suffix == ".s" else "") + ".o") for src in sources]

    def one(src, obj):
        if src.suffix == ".s":
            run(gcc, "-m68000", "-c", src, "-o", obj)
        else:
            run(gcc, *WARNINGS, *flags, *defines, "-c", src, "-o", obj)

    with ThreadPoolExecutor(COMPILE_JOBS) as pool:       # the files do not depend on each other
        for job in [pool.submit(one, src, obj) for src, obj in zip(sources, objects)]:
            job.result()                                 # a failed one ends make.py, as run does
    return objects


def symbols_of(elf):
    """The symbols of a linked program: name -> address (nm's output, hex)."""
    table = {}
    for line in run(tool("m68k-amiga-elf-nm"), elf).splitlines():
        parts = line.split()
        if len(parts) == 3:
            table[parts[2]] = int(parts[0], 16)
    return table


def build_program(name, sources, defines, machine):
    """Compiles and links one program with one part for the 68000 at the machine's base. Returns its image, the file size on
    the disk (a multiple of 512) and the memory it takes (image, bss and stack)."""
    gcc = tool("m68k-amiga-elf-gcc")
    base = MACHINES[machine]
    work = OUT / "obj" / name
    defines = [*defines, "-DDATA_BASE=0x%XUL" % DATA_BASE[machine], "-DDATA_ROOM=0x%XUL" % DATA_ROOM]
    objects = compile_sources(work, sources, defines)
    script = OUT / ("program-%x.ld" % base)
    script.write_text((HERE / "boot" / "program.ld").read_text().replace("PROGBASE = 0x40000;", "PROGBASE = 0x%X;" % base))
    elf = OUT / (name + ".elf")
    run(gcc, "-m68000", "-nostdlib", "-static", "-T", script, "-o", elf, *objects)
    stack_top = symbols_of(elf)["_stack_top"]
    image = OUT / (name + ".bin")
    run(tool("m68k-amiga-elf-objcopy"), "-O", "binary", elf, image)
    data = image.read_bytes()
    file_size = (len(data) + 511) // 512 * 512
    memory = stack_top - base
    if machine == "a500" and base + memory > 0x80000:      # the A500's chip memory is 512 KB: the program lives in the top 256 KB
        sys.exit("%s is %d bytes too big for the chip memory above $40000" % (name, base + memory - 0x80000))
    return data, file_size, memory


def sectors(size):
    return (size + 511) // 512 * 512


def pack_part(name, data):
    """One part of a program, packed for the boot block. Returns (packed bytes, gap): with the stream's last byte `gap` bytes
    past the unpacked end, the boot block can unpack it in its own target and never write over a byte it has yet to read."""
    packed = lz.pack(data)
    if lz.unpack(packed, len(data)) != data:
        sys.exit("%s: the packed part does not unpack to itself" % name)
    read = written = lead = 0
    while written < len(data):
        c = packed[read]
        # a token's bytes are written while it is read: its last byte is written after all of it is read
        read += c + 2 if c < 128 else 3
        written += c + 1 if c < 128 else c - 125
        lead = max(lead, written - read)
    if read != len(packed) or written != len(data):
        sys.exit("%s: the packed part does not end where its bytes end" % name)
    return packed, max(0, lead - (len(data) - len(packed)))


def stage_behind(base, size, packed, gap):
    """The lowest address (a multiple of four) to read a packed part to, so that it unpacks in place at base."""
    return (base + size + gap - len(packed) + 3) // 4 * 4


def build_two_parts(name, sources, defines, machine):
    """Compiles and links one game program with two parts (boot/program2.ld): the chip part (the custom chips' data, and the
    stub that says the machine needs one megabyte) at the machine's chip base, and the slow part (code, constants, data, bss
    and stack) at its slow base. make.py checks where each chip symbol went. Returns (chip, slow): each a tuple of
    (packed bytes, file size on the disk, memory it takes, base, the address it is read to, its unpacked end)."""
    gcc = tool("m68k-amiga-elf-gcc")
    chip_base, slow_base = MACHINES[machine], SLOW_BASE[machine]
    chip_len, slow_len = CHIP_LEN[machine], SLOW_LEN[machine]
    work = OUT / "obj" / name
    defines = [*defines, "-DDATA_BASE=0x%XUL" % DATA_BASE[machine], "-DDATA_ROOM=0x%XUL" % DATA_ROOM]
    objects = compile_sources(work, sources, defines)
    script = OUT / ("program2-%s.ld" % machine)
    script.write_text(link_script((HERE / "boot" / "program2.ld").read_text(),
                                  {"CHIPB": chip_base, "CHIPLEN": chip_len, "SLOWB": slow_base, "SLOWLEN": slow_len}))
    elf = OUT / (name + ".elf")
    run(gcc, "-m68000", "-nostdlib", "-static", "-T", script, "-o", elf, *objects)
    sym = symbols_of(elf)
    chip_image, slow_image = OUT / (name + "-chip.bin"), OUT / (name + "-slow.bin")
    run(tool("m68k-amiga-elf-objcopy"), "-O", "binary", "-j", ".chip.text", "-j", ".chip.rodata", elf, chip_image)
    run(tool("m68k-amiga-elf-objcopy"), "-O", "binary", "-j", ".text", "-j", ".data", elf, slow_image)
    chip_data, slow_data = chip_image.read_bytes(), slow_image.read_bytes()
    if len(chip_data) != sym["__chip_image_end"] - chip_base or len(slow_data) != sym["__slow_image_end"] - slow_base:
        sys.exit("%s: the parts are not where the script put them" % name)
    check_placement(name, machine, sym, elf)
    chip_memory = sym["__chip_end"] - chip_base
    slow_memory = sym["_stack_top"] - slow_base
    chip_end, slow_end = chip_base + len(chip_data), slow_base + len(slow_data)
    chip_packed, gap = pack_part(name + " chip", chip_data)
    slow_packed, slow_gap = pack_part(name + " slow", slow_data)
    chip_stage = stage_behind(chip_base, len(chip_data), chip_packed, gap)
    if machine == "a500":              # in chip memory, behind the unpacked chip part: the slow memory is Exec's until the takeover
        slow_stage = (chip_end + 3) // 4 * 4
    else:                              # one memory: the packed bytes end behind the target's own end
        slow_stage = max((chip_end + 3) // 4 * 4, stage_behind(slow_base, len(slow_data), slow_packed, slow_gap))
    boot_memory = max(chip_memory, chip_stage + sectors(len(chip_packed)) - chip_base,
                      slow_stage + sectors(len(slow_packed)) - chip_base)
    staging_room = chip_len + slow_len if machine != "a500" else chip_len
    if boot_memory > staging_room:
        sys.exit("%s: the staged images exceed the chip region by %d bytes" % (name, boot_memory - staging_room))
    chip = (chip_packed, sectors(len(chip_packed)), boot_memory, chip_base, chip_stage, chip_end)
    slow = (slow_packed, sectors(len(slow_packed)), slow_memory, slow_base, slow_stage, slow_end)
    LAST_PARTS[name] = {"chip": chip_memory, "chip_image": len(chip_data), "slow": slow_memory, "slow_image": len(slow_data),
                        "chip_packed": len(chip_packed), "slow_packed": len(slow_packed), "message": chip_data[:MESSAGE],
                        "sound_chip": sym["__sound_chip_end"] - sym["__sound_chip_start"],
                        "sound_cpu": sym["__sound_cpu_end"] - sym["__sound_cpu_start"],
                        "chip_symbols": {k: sym[k] for k in CHIP_SYMS if k in sym}}
    return chip, slow


def check_placement(name, machine, sym, elf):
    """The link map's check: every chip symbol lies in the chip part, the program's code in the slow part, and the parts stay
    clear of each other, the data area and the Kickstart's low slow memory."""
    chip_base, chip_end = MACHINES[machine], sym["__chip_end"]
    slow_base, slow_end = SLOW_BASE[machine], sym["_stack_top"]
    for key in CHIP_SYMS:
        if key not in sym:              # not linked into this program (the war has no loader, so no raw track)
            continue
        if not chip_base <= sym[key] < chip_end:
            sys.exit("%s: %s is at $%X, outside the chip part $%X-$%X" % (name, key, sym[key], chip_base, chip_end))
    if not slow_base <= sym["_start"] < slow_end:
        sys.exit("%s: the program's start is at $%X, outside the slow part" % (name, sym["_start"]))
    if chip_end > DATA_BASE[machine] and machine != "a500":
        sys.exit("%s: the chip part runs into the data area" % name)
    if machine == "a500" and chip_end > 0x80000:
        sys.exit("%s: the chip part ends at $%X, past the A500's 512 KB" % (name, chip_end))
    if slow_end > DATA_BASE[machine] + DATA_ROOM and machine == "a500" and slow_base < DATA_BASE[machine] + DATA_ROOM:
        sys.exit("%s: the slow part overlaps the data area" % name)
    if machine == "a500" and not (slow_base >= DATA_BASE[machine] + DATA_ROOM and slow_end <= 0xC80000):
        sys.exit("%s: the slow part $%X-$%X is not above the data area and inside the slow memory" % (name, slow_base, slow_end))
    if machine == "a1200" and DATA_BASE[machine] + DATA_ROOM > 0x200000:
        sys.exit("the A1200's data area $%X-$%X is past its 2 MB of chip memory" % (DATA_BASE[machine], DATA_BASE[machine] + DATA_ROOM))
    if machine != "a500" and not (slow_base >= chip_end and slow_end <= DATA_BASE[machine]):
        sys.exit("%s: the slow part $%X-$%X is not between the chip part and the data area" % (name, slow_base, slow_end))


def build_program_parts(name, sources, defines, machine, two):
    """One machine's parts of a disk: (chip, slow), slow None for a program with one part."""
    if two:
        return build_two_parts(name, sources, defines, machine)
    data, file_size, memory = build_program(name, sources, defines, machine)
    return (data, file_size, memory, MACHINES[machine], MACHINES[machine], 0), None


def make_adf(name, sources, defines, files=(), two=False, saving=False, aga_1mb=False):
    """One disk for all selected memory layouts: name.adf. The boot block and directory come first, followed by the
    files and then the program parts for each layout. Each part begins on a 512-byte boundary.
    Returns (adf, the A500's chip part's file size, its memory)."""
    position = layout.BOOT + layout.DIRECTORY
    # the files come first, right after the directory: the title's are then the first tracks the loader reads (the programs
    # follow; the boot block reads them by their offsets in its table)
    placed, image = layout.place(files, position)
    images, entries = [image], []
    position += len(image)
    first = None
    machines = ("a500", "a1200", "aga1mb") if aga_1mb else ("a500", "a1200")
    for machine in machines:
        chip, slow = build_program_parts(name + "-" + machine, sources, defines, machine, two)
        if first is None:
            first = (chip[1], chip[2])
        for part in (chip, slow):
            if part is None:
                entries.append((0, 0, 0, 0, 0, 0))
                continue
            data, file_size, memory, base, stage, end = part
            if two:                            # each part begins a track: an older AROS ROM reads a track in 0.7 s, not 0.3 s,
                gap = -position % layout.TRACK # when the read began within one
                images.append(b"\0" * gap)
                position += gap
            entries.append((position, file_size, memory, base, stage, end))
            images.append(data.ljust(file_size, b"\0"))
            position += file_size
    message = 0
    if two:                                    # the 512 KB machine reads the memory message by itself, not packed
        message = position
        images.append(LAST_PARTS[name + "-a500"]["message"].ljust(MESSAGE, b"\0"))
        position += MESSAGE
    limit = layout.WAR_SAVE_MARK_TRACK * layout.TRACK if saving else layout.DISK
    if position > limit:
        sys.exit("the disk is too full: %d bytes, %d before the reserved area" % (position, limit))
    disk = bytearray(layout.DISK)
    disk[0:layout.BOOT] = build_boot(entries, message)
    disk[layout.BOOT:layout.BOOT + layout.DIRECTORY] = layout.directory(placed)
    at = layout.BOOT + layout.DIRECTORY
    for part in images:
        disk[at:at + len(part)] = part
        at += len(part)
    if saving:
        layout.init_save_track(disk)
    DISK_USED["used"] = position
    adf = OUT / (name + ".adf")
    adf.write_bytes(bytes(disk))
    return adf, first[0], first[1]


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


def game_sources(campaign, sound=False):
    """The sources shared by the war checks and player game, and their entry points."""
    game = HERE / "game"
    stub = [HERE / "boot" / "nomem.s", OUT / "nomem_text.s"]
    common = [HERE / "boot" / "start.s", HERE / "boot" / "rt.c", HERE / "bench" / "tell.c", game / "screen.c",
              game / "input.c", game / "war.c", game / "hand.c", game / "setup.c", game / "panel.c", game / "minimap.c",
              game / "mission_blob.c", game / "box.c", OUT / "warart.c"]
    if sound:
        common += [game / "sfx.c", game / "sfx_irq.s", HERE / "sound" / "music.c", OUT / "sound-bank" / "sound_data.c"]
    loader = [HERE / "disk" / name for name in ("loader.c", "floppy.c", "floppy_hw.c", "unpack.c", "unpack.s")]
    loader += [game / "disk.c", game / "text.c"]
    if not campaign:
        return stub + common + loader + [game / "war_check.c", CORE / "mission.c"] + core_sources()
    return (stub + common + loader + [game / "ui.c", game / "scene.c", game / "scene_pic.c",
                               game / "campaign.c", game / "main.c", HERE / "disk" / "save.c",
                               HERE / "disk" / "war_save.c", CORE / "save.c", CORE / "mission.c"] + core_sources())


NOMEM_LINES = [                    # the message on a machine with no slow RAM: (row, text); English, then Danish
    (80, "MARE NOX NEEDS 1 MB OF MEMORY"),
    (96, "THIS AMIGA HAS NO SLOW RAM"),
    (112, "ADD 512 KB SLOW RAM AND RESET"),
    (144, "MARE NOX KRÆVER 1 MB HUKOMMELSE"),
    (160, "DENNE AMIGA HAR INGEN LANGSOM RAM"),
    (176, "TILFØJ 512 KB LANGSOM RAM OG START IGEN"),
]
GLYPH_ORDER = "".join(chr(c) for c in range(32, 127)) + "æøåÆØÅ"   # pc/scene.py's order: the story's font, 101 glyphs


def nomem_text_source(font):
    """nomem_text.s: the message as the stub draws it (boot/nomem.s): row, byte column and glyph count, then the glyphs."""
    lines = ['        .section .chip.text.nomem,"ax"', "        .align 2", "        .globl nomem_text", "nomem_text:"]
    for row, text in NOMEM_LINES:
        if len(text) > 40:
            sys.exit("the message line is longer than 40 cells: %r" % text)
        lines.append("        .word %d, %d, %d" % (row, (40 - len(text)) // 2, len(text)))
        for ch in text:
            k = GLYPH_ORDER.index(ch)
            lines.append("        .byte " + ", ".join("0x%02X" % b for b in font[8 * k:8 * k + 8]))
    lines.append("        .word -1")
    return "\n".join(lines) + "\n"


DISK_USED = {}


def memory_report(name_a500):
    """Print the free memory and check the 60 KB set aside for assets, including the loaded sound bank."""
    info = LAST_PARTS[name_a500]
    chip_room = 0x80000 - MACHINES["a500"]
    slow_room = 0x80000 - 0x10000 - DATA_ROOM      # 512 KB less the Kickstart's low part and the data area
    slow_used = info["slow"]
    print("A500 program: chip part %d bytes, %d packed; slow part %d bytes, %d packed"
          % (info["chip_image"], info["chip_packed"], info["slow_image"], info["slow_packed"]))
    rows = [("A500 chip  $040000-$080000", chip_room, info["chip"], "stub, pictures, screen, copper, pointer, disk's raw track"),
            ("A500 slow  $C00000-$C10000", 0x10000, 0, "kept for Kickstart (low part of the slow memory)"),
            ("A500 slow  $C10000-$%X" % SLOW_BASE["a500"], DATA_ROOM, 0, "data area: the words, the story, the missions, the pictures (reserved)"),
            ("A500 slow  $%X-$C80000" % SLOW_BASE["a500"], SLOW_LEN["a500"], slow_used, "program: code, constants, data, bss, stack"),
            ("A500 slow  free", slow_room - slow_used, None, "space above the program")]
    print("%-28s %8s %8s %8s  %s" % ("area", "size", "used", "free", "what"))
    for label, size, used, what in rows:
        if used is None:
            print("%-28s %8d %8s %8d  %s" % (label, size, "", size, what))
        else:
            print("%-28s %8d %8d %8d  %s" % (label, size, used, size - used, what))
    chip_free = chip_room - info["chip"]
    slow_free = slow_room - slow_used
    if min(chip_free, slow_free) < FREE_LEFT:
        sys.exit("under %d KB of memory left: chip %d bytes, slow %d bytes" % (FREE_LEFT // 1024, chip_free, slow_free))
    print("A500 chip free %d bytes, slow free %d bytes; sound bank uses %d chip and %d slow bytes"
          % (chip_free, slow_free, info["sound_chip"], info["sound_cpu"]))


def reference_war(ticks=WAR_TICKS, units=0):
    """The PC's checksums of the same war (game/ref.c with game/setup.c), every 100 ticks."""
    OUT.mkdir(parents=True, exist_ok=True)
    exe = OUT / ("pc-war-%d-%d%s" % (ticks, units, ".exe" if os.name == "nt" else ""))
    defines = [f"-DWAR_CHECK_TICKS={ticks}"]
    if units:
        defines.append(f"-DWAR_UNITS={units}")
    run(pc_compiler(), "-std=c89", "-O2", *defines, *core_sources(), HERE / "game" / "setup.c",
        HERE / "game" / "ref.c", "-o", exe)
    values = [int(m.group(2), 16) for m in re.finditer(r"sum (\d+) ([0-9a-f]{4})", run(exe))]
    if len(values) != ticks // 100:
        sys.exit("the PC's war gave %d checksums, not %d" % (len(values), ticks // 100))
    return values


def war_orders(values, ticks=WAR_TICKS, walk=False):
    """The war's orders. walk: the pointer goes round the window all the time while the war runs (no clicks: the rules are
    the same), so the war runs with the pointer and the window's scrolls on the screen."""
    lines = ["# the war: %d ticks, the computer on both sides, the checksums every 100 ticks are the PC's (game/ref.c)" % ticks,
             "# A3 holds the elapsed E-clock counts from tick 1 to the last tick",
             "told 0 %d %d" % (MARK0, WAIT_PICTURES), "told 11 1 %d" % WAIT_PICTURES, "picture first 1", "run 100", "picture start 12",
             "run 1000", "picture middle 12", "run 1000", "picture later 12"]
    if walk:
        # a square round the window, 16 dots a step, 20 pictures a step: 1200 steps, more than the 3000 ticks need
        for _ in range(300):
            lines += ["move 16 0", "run 20", "move 0 16", "run 20", "move -16 0", "run 20", "move 0 -16", "run 20"]
    lines += ["told 8 1 %d" % WAIT_PICTURES, "picture end 12",
              "word 11 %d" % ticks, "word 12 %d" % len(values)]
    lines += ["word %d %d" % (13 + i, v) for i, v in enumerate(values)]
    lines.append("picture time 99")   # too few colours on purpose: the registers are printed, D0 holds the time of the rules
    return "\n".join(lines) + "\n"


def load_orders(values, profile, sound=False):
    lines = [f"told 11 1 {WAIT_PICTURES}"]
    if profile:
        lines += ["word 80 1"]
    lines += ["picture first 1", "told 11 100 6000", "picture fighting 1",
              f"told 8 1 {WAIT_PICTURES}", "picture end 1",
              f"word 11 {WAR_TICKS}", f"word 12 {len(values)}"]
    lines += [f"word {13 + i} {value}" for i, value in enumerate(values)]
    if sound:
        lines += ["word 87 15"]   # music and effect DMA all started during the war
    lines += ["run 1", "picture time 99"]
    return "\n".join(lines) + "\n"


INPUT_TICK = 183                   # the computer's first unit of slot 0 stands at tile (7, 7) from tick 183 to 188 (the PC's run)
INPUT_UNIT = (7, 7)                # tile of that unit; the pointer starts at (160, 128), the centre of a tile is 8 dots in


def war_input_orders():
    """The pointer, the clicks and the orders (step 2): the war changes with the orders, so there is no checksum here. The
    rules are the PC's, so the unit is where the PC's run has it at tick INPUT_TICK: the test waits for that tick (told word 11),
    clicks the unit, orders it to a tile of ground, clicks the ground, and lets the window scroll at the edge. The hand's counts
    are checked as told words (43: orders, 44: clicks that chose) and printed in the registers (D1, D2) at the end."""
    ux, uy = INPUT_UNIT
    # the pointer goes from (160, 128) to the unit's centre (ux * 16 + 8, uy * 16 + 8), then to the ground at (12, 9)
    to_unit = (ux * 16 + 8 - 160, 16 + uy * 16 + 8 - 128)
    to_ground = (12 * 16 + 8 - (ux * 16 + 8), 9 * 16 + 8 - (uy * 16 + 8))
    to_edge = 236 - (12 * 16 + 8)
    return ("# the pointer, clicks and orders: the unit at tick %d, one click chooses it, a right click orders it, a click on ground\n"
            "# chooses nothing, the window scrolls at the edge; the war's end holds with the counts in D1 and D2\n"
            "told 0 %d %d\ntold 11 %d %d\npicture pointer 12\nmove %d %d\nrun 2\npicture pointed 12\nleft\nrun 10\n"
            "move %d %d\nrun 5\nright\nrun 10\npicture ordered 12\nleft\nrun 10\nword 43 1\nword 44 2\n"
            "move %d 0\nrun 300\npicture scrolled 4\n"      # the window is over unseen fog at the edge: few colours (6 and 7 in CI)
            "told 8 1 %d\npicture end 4\nrun 1\npicture time 99\n"
            % (INPUT_TICK, MARK0, WAIT_PICTURES, INPUT_TICK, WAIT_PICTURES, to_unit[0], to_unit[1], to_ground[0], to_ground[1],
               to_edge, WAIT_PICTURES))


TELL_STATE, TELL_LANG, TELL_BUSY = 60, 61, 62     # bench/tell.h
TELL_LEAVE = 88                       # the leave box: 1 shown, 2 Leave, 3 Go on, 4 Esc (bench/tell.h)
STATES = {"loading": 1, "title": 2, "sides": 3, "missions": 4, "story": 5, "goal": 6, "war": 7, "won": 8, "lost": 9,
          "free": 10, "freewar": 11, "help": 12, "nomem": 13, "intro": 14, "task": 15, "end": 16}
WAIT_STATE = 6000                  # pictures a wait may take for a state or a file (2 minutes at 50 a second)
KEY_RUN = 10                       # pictures run after a key, so the screen can change before the next wait
SETTLE = 30                        # pictures after a state for a stable capture


def wait_idle():
    """No file is being read: a key pressed while a file loads is lost (the first run's cause of late pictures)."""
    return "told %d 0 %d\n" % (TELL_BUSY, WAIT_STATE)


def wait_state(name, lang=None):
    """Waits for the screen to be in the state name (and the language, when given), with no file being read."""
    text = "told %d %d %d\n" % (TELL_STATE, STATES[name], WAIT_STATE) + wait_idle()
    if lang is not None:
        text += "told %d %d %d\n" % (TELL_LANG, lang, WAIT_STATE)
    return text


def leave_scene():
    """The right button leaves a scene, as on the PC (a click, the same as its right_hit). Esc did not leave the
    intro in the emulator (docs/AMIGA.md), so the orders use the button."""
    return wait_idle() + "right\nrun %d\n" % KEY_RUN


def press(key):
    """A key (Amiga code, as text) after the loads: a file read in progress would take it."""
    return wait_idle() + "key %s\nrun %d\n" % (key, KEY_RUN)


def shot(name, colours, state=None, lang=None):
    """A picture of the screen at its state (waited for) with at least colours of them."""
    text = wait_state(state, lang) if state else wait_idle()
    return text + "run %d\npicture %s %d\n" % (SETTLE, name, colours)


def campaign_orders():
    """The campaign test (campaign-test.adf, CAMP_TEST: Help wins a war). The keys and the pictures wait for the screen's state
    (told word 60), the language (61) and for no file to be read (62 = 0): a picture is taken of the screen it is named for.
    The title (English and Danish), the help page, the sides, a mission (its story, the goal page, the war), a win by Help,
    the next mission's story, goal and war, Esc out of the war and the menus, a free war's menu, and the title again.
    Return passes a page and finishes a line of a scene; in a war Return does nothing; Esc leaves a war or a page (as on the
    PC). The orders leave each scene by the right button (as the PC's right click does): Esc did not leave the intro in the
    emulator (docs/AMIGA.md). Amiga codes: Up 4C,
    Down 4D, Return 44, Esc 45, Help 5F. Each picture has colours at least as asked (too few is a failure)."""
    return ("# the campaign: each picture is taken when the screen is in its state (told word 60), in the language (61), with no\n"
            "# file being read (62 = 0); each key waits the same way. Too few colours is a failure, a wait too long is a failure.\n"
            "told 0 %d %d\n" % (MARK0, WAIT_PICTURES)
            + "told %d %d %d\npicture loading 1\n" % (TELL_STATE, STATES["loading"], WAIT_STATE)
            # the title is drawn at this state; the save places are read after it (Continue), so the picture that times the title
            # does not wait for the disk, and the keys do
            + "told %d %d %d\nrun 1\npicture title 10\n" % (TELL_STATE, STATES["title"], WAIT_STATE)
            + wait_state("title", 0)
            + press("4D") + press("4D") + press("44") + shot("help", 4, "help")
            + press("45") + wait_state("title")
            + press("4D") + press("44") + shot("title_da", 10, "title", 1)
            + press("44") + wait_state("title", 0)
            + press("4C") + press("4C") + press("4C") + press("44") + shot("sides", 6, "sides")
            + press("4D") + press("44") + shot("missions", 6, "missions")
            + press("44") + shot("intro", 2, "intro")
            + leave_scene() + shot("story", 2, "story")     # the right button leaves the intro
            + leave_scene() + shot("task", 2, "task")       # the story is left: the task page
            + press("44") + shot("goal", 2, "goal")
            + press("44") + shot("war", 1, "war")
            + press("5F") + shot("won", 2, "won")            # Help wins the war (the test's key)
            + leave_scene() + shot("next_story", 2, "story")  # the win's scene is left: the next mission's story
            + leave_scene() + shot("next_task", 2, "task")  # that story is left: the task page
            + press("44") + shot("next_goal", 2, "goal")
            + press("44") + shot("next_war", 1, "war")
            + press("45") + "told %d 1 6000\n" % TELL_LEAVE + press("4C") + press("44")
            + "told %d 2 6000\n" % TELL_LEAVE + shot("missions_again", 6, "missions")  # Esc, Up, Return: Leave; the won mark
            + press("45") + shot("sides_again", 6, "sides")
            + press("45") + shot("title_again", 10, "title")
            + press("4D") + press("44") + shot("free", 6, "free")   # the free war's menu
            + press("45") + shot("title_end", 10, "title")
            + "picture time 99\n")


def warui_run(tag, lang):
    """One language of the war's boxes on the campaign test (CAMP_TEST): Quorum 1, then its war. T gives the say box, Esc closes
    it and asks to leave (the leave box), Return goes on. F1 is the test's loss: the end box, and Return (Try again) plays the same
    war again. F2 is the test's win: the end box, Down and Return (To missions), the win's scene, then Esc twice to the title.
    Amiga codes: T 14, Esc 45, Return 44, Down 4D, Up 4C, F1 50, F2 51. Language: tag 'en' or 'da' (in the picture names)."""
    text = press("4C") * 3 if lang else ""          # from the Lang row (Down three times) back to the Campaign row
    # the intro plays once, with the first mission of the run: the Danish pass goes from the missions to the story
    states = ("sides", "missions") + (() if lang else ("intro",)) + ("story", "task", "goal", "war")
    for state in states:
        text += press("44") + wait_state(state)
    text += press("14") + shot("say-" + tag, 2, "war")
    text += press("45") + shot("leave-" + tag, 2, "war")
    text += press("44") + "run 50\n"                # Return: Go on
    text += press("50") + shot("lost-" + tag, 2, "end")
    text += press("44") + "run 100\n"               # Try again: the same war once more
    text += press("51") + shot("won-" + tag, 2, "end")
    text += press("4D") + press("44") + wait_state("won") + press("44") + wait_state("missions")   # To missions
    return text + press("45") + wait_state("sides") + press("45") + wait_state("title")


def warui_orders():
    """The war's boxes and tips on the campaign test (campaign-test.adf): the say box, the leave box, the end box of a loss and of
    a win, in English and then Danish (the Lang row of the title, Down three times, Return). Each picture has colours at least as
    asked (too few is a failure)."""
    return ("# the war's boxes: each picture is taken when the screen is in its state (told word 60), with no file being read\n"
            "told 0 %d %d\n" % (MARK0, WAIT_PICTURES)
            + wait_state("title", 0) + "run 1\n"
            + warui_run("en", 0)
            + press("4D") * 3 + press("44") + shot("title-da", 10, "title", 1)
            + warui_run("da", 1)
            + "picture time 99\n")


def nomem_orders():
    """The message of a machine with 512 KB only (the disk mare-nox-amiga.adf, no slow memory): after the boot the stub's
    picture has two colours at least (black and white text), and the picture is kept."""
    return ("told %d %d 1200\nrun 1\npicture message 2\nrun 100\nword %d %d\n"
            "picture message_later 2\npicture time 99\n"
            % (TELL_STATE, STATES["nomem"], TELL_STATE, STATES["nomem"]))


def check_nomem(text):
    """The message ran (no fault, the end came) and the picture had its two colours; a blank screen is too few colours."""
    short = [int(n) for n in re.findall(r"too few, at least (\d+) were asked for", text)]
    if "fault:" in text or "of the Amiga in" not in text or "waited too long" in text or any(n != 99 for n in short):
        sys.exit("the message test failed (no message, or a blank screen):\n" + text)
    message = re.search(r"([\d.]+) s: message,", text)
    if not message:
        sys.exit("the memory message was not captured:\n" + text)
    print("nomem: the 512 KB A500 shows the memory message at %s s" % message.group(1))


def move_to(pos, x, y):
    """Move the emulated mouse in small steps so the game gets each counter change."""
    parts = []
    while pos != [x, y]:
        dx = max(-20, min(20, x - pos[0]))
        dy = max(-20, min(20, y - pos[1]))
        parts.append(f"move {dx} {dy}\n")
        pos[0] += dx
        pos[1] += dy
    return "".join(parts)


def click_at(pos, x, y, button="left"):
    return (move_to(pos, x, y) + f"told 66 {x} {WAIT_STATE}\ntold 67 {y} {WAIT_STATE}\n"
            f"{button}\nrun 8\n")


def gallery_orders():
    """The player disk shows the panel for everyone in both languages."""
    p = "told 0 %d %d\n" % (MARK0, WAIT_PICTURES) + wait_state("title", 0)
    pos = [160, 128]
    player, enemy = 0, 1

    def select(start, end):
        key = "4D" if end > start else "4C"
        step = 1 if end > start else -1
        return "".join(press(key) + f"told 63 {i} {WAIT_STATE}\n"
                       for i in range(start + step, end + step, step))

    for language in (0, 1):
        p += select(0, 1) + press("44") + wait_state("free", language)
        at = 0
        for side, name in enumerate(("quorum", "mandate", "remnant")):
            p += select(at, 0)
            p += (press("44") + wait_state("free")) * ((side - player) % 3)
            for _ in range((side - player) % 3):
                player = (player + 1) % 3
                if enemy == player:                    # the menu moves the enemy on when it is the player's side
                    enemy = (enemy + 1) % 3
            p += select(0, 1)
            foe = (side + 1) % 3
            p += (press("44") + wait_state("free")) * ((foe - enemy) % 3)
            enemy = foe
            p += select(1, 4) + press("44") + wait_state("freewar", language)
            p += f"word 64 {side}\nword 65 1\n"
            p += press("19") + f"told 68 0 {WAIT_STATE}\n"
            p += move_to(pos, 301, 156)
            p += shot(name + ("-da" if language else "-en"), 8, "freewar", language)
            p += press("45") + press("4C") + press("44") + wait_state("free")   # Esc, Up, Return: Leave
            at = 4
        p += press("45") + wait_state("title")
        if not language:
            p += select(1, 3) + press("44") + wait_state("title", 1) + select(3, 0)
    return p


def mission_win_orders():
    """Win Quorum 1 on the player disk by building a hive and gathering helium."""
    p = "told 0 %d %d\n" % (MARK0, WAIT_PICTURES) + wait_state("title", 0)
    for state in ("sides", "missions", "intro", "story", "task", "goal", "war"):
        p += (leave_scene() if state in ("story", "task") else press("44")) + wait_state(state)
    pos = [160, 128]
    p += "word 65 1\n"
    p += press("0C") + f"told 68 2 {WAIT_STATE}\n"
    p += press("0C") + f"told 68 4 {WAIT_STATE}\n"
    p += click_at(pos, 301, 156) + click_at(pos, 168, 56)   # Hive at (10, 20).
    p += "told 11 250 6000\n"
    p += click_at(pos, 168, 56)                            # Choose the completed hive.
    p += click_at(pos, 277, 49) + click_at(pos, 120, 136)   # Centre the map and set the field at (18, 16).
    p += click_at(pos, 280, 131)                           # Make
    for _ in range(3):
        p += click_at(pos, 259, 156)
    p += shot("gathering", 8, "war")
    p += "told %d %d %d\n" % (TELL_STATE, STATES["end"], WAIT_PICTURES) + press("44")   # the end box: Next
    p += "told %d %d %d\n" % (TELL_STATE, STATES["won"], WAIT_PICTURES)
    return p + shot("quorum-1-won", 2, "won")


PLAY_WAIT = 12000                  # pictures a play step may wait for its tick or its told word (4 minutes)
PLAY_KEYS = {"a": "20"}            # the Amiga's raw codes of the keys the replay uses (A is 20)
PLAY_PICTURES = ["play-power", "play-producer", "play-make", "play-chosen", "play-walk", "play-fight", "play-end"]


def play_orders(replay):
    """The play test on play-test.adf (PLAY_TEST: the free war's seed is game/play.h's): from the title, the free war, the You row
    (Quorum, one Return: Mandate; the enemy, the Mandate till then, goes on to the Remnant by itself), Start, on easy. Then the steps of the host's replay
    (amiga/test-play/run.py, the lines click, double, key, picture, told). The Amiga does not wait for the host's ticks: a tick
    word lasts five frames, and a click takes more, so an equal-value wait for a tick would miss it. Each step waits for the state
    the replay has before it instead: a picture is taken after the told word that follows it in the replay, and a told word must
    show the value the host had (91 to 95, bench/tell.h). The keys are Amiga codes."""
    p = "told 0 %d %d\n" % (MARK0, WAIT_PICTURES) + wait_state("title", 0) + "run 1\n"
    p += press("4D") + f"told 63 1 {WAIT_STATE}\n" + press("44") + wait_state("free")   # Free war
    p += press("44")                                                     # You: Quorum to Mandate, and the enemy to Remnant
    p += press("4D") + f"told 63 1 {WAIT_STATE}\n"                       # Enemy
    for row in (2, 3, 4):
        p += press("4D") + f"told 63 {row} {WAIT_STATE}\n"             # Map, Level, Start
    p += press("44") + wait_state("freewar") + "run 1\n"
    pos = [160, 128]

    def told_line(parts):
        return "told %s %s %d\n" % (parts[1], parts[2], PLAY_WAIT)

    rows = [raw.split() for raw in replay.splitlines()]
    rows = [r for r in rows if r and not r[0].startswith("#") and r[0] != "tick"]
    i = 0
    while i < len(rows):
        parts = rows[i]
        what = parts[0]
        if what in ("click", "double"):
            x, y = int(parts[1]), int(parts[2])
            p += move_to(pos, x, y) + f"told 66 {x} {WAIT_STATE}\ntold 67 {y} {WAIT_STATE}\n"
            if what == "double":
                p += "left\nleft\nrun 8\n"
            else:
                p += ("right" if parts[3] == "right" else "left") + "\nrun 8\n"
        elif what == "key":
            p += "key %s\nrun %d\n" % (PLAY_KEYS[parts[1]], KEY_RUN)
        elif what == "picture":
            if i + 1 < len(rows) and rows[i + 1][0] == "told":
                p += told_line(rows[i + 1])                  # the state the picture shows, then the picture
                i += 1
            p += "run %d\npicture %s %s\n" % (SETTLE, parts[1], parts[2])
        elif what == "told":
            p += told_line(parts)
        else:
            sys.exit("the play replay has a line it does not know: %s" % " ".join(parts))
        i += 1
    return p + "picture time 99\n"


def check_play(text):
    """The play test on the Amiga: no fault, every step came in its ticks, every told word had its value, and every picture
    had its colours. The end of the test came ('of the Amiga in' in the output)."""
    short = [int(n) for n in re.findall(r"too few, at least (\d+) were asked for", text)]
    if ("fault:" in text or "of the Amiga in" not in text or re.search(r"`[^`]*`: (it is|waited too long|there are no)", text)
            or any(n != 99 for n in short)):
        sys.exit("the play test failed:\n" + text)
    for name in PLAY_PICTURES:
        if not re.search(rf"[\d.]+ s: {name}, ", text):
            sys.exit("the play test did not reach %s:\n%s" % (name, text))
    print("play: the power building and the producer stand, two troopers made, chosen by a double click, ordered to attack "
          "the enemy's main building, a shot fired (pictures: %s)" % ", ".join(PLAY_PICTURES))


PLAYER_GAP = 1250                  # a picture every 25 s of game time (PAL: 50 pictures a second)
PLAYER_FREE = 15                   # 15 pictures of 25 s: the free war runs 6 minutes


def player_orders():
    """Take the three first missions from the briefing into war on the player disk, then watch a free war."""
    gap = "run %d\n" % PLAYER_GAP
    lines = [wait_state("title", 0), "picture title-en 1\n",
             press("4D") * 3 + press("44") + shot("title-da", 1, "title", 1), press("4C") * 3]
    for side, down in (("quorum", 0), ("mandate", 1), ("remnant", 2)):
        lines.append(press("44") + shot(f"{side}-sides-da", 1, "sides", 1) + press("4D") * down)
        lines.append(press("44") + shot(f"missions-{side}-da", 1, "missions", 1) + press("44"))
        if side == "quorum":
            lines.append(wait_state("intro") + leave_scene())
        lines.append(shot(f"{side}-story-1", 1, "story") + leave_scene() + shot(f"{side}-task-1", 1, "task"))
        lines.append(press("44") + shot(f"{side}-briefing-end", 1, "goal"))
        lines.append("key 44\ntold 60 7 500\n" + f"picture {side}-war-ready 1\n" + gap + f"picture {side}-war-2 1\n")
        lines.append(gap + "picture %s-war-3 1\n" % side)
        lines.append(gap + "picture %s-war-4 1\n" % side)
        lines.append(press("45") + "told 88 1 800\n" + press("4C") + press("44")
                     + shot(f"{side}-after-esc-missions", 1, "missions"))
        lines.append(press("45") + wait_state("sides") + press("45") + shot(f"{side}-after-esc-title", 1, "title"))
    lines.append(press("4D") + press("44") + shot("free-menu-da", 1, "free"))
    lines.append(press("4D") * 4 + press("44") + shot("free-start-da", 1, "freewar"))
    for i in range(PLAYER_FREE):
        lines.append(gap + "picture free-war-%02d 1\n" % (i + 1))
    lines.append(press("45") + press("4C") + press("44") + "run 60\npicture free-after-esc 1\n")
    return "".join(lines) + "picture end 99\n"


SCENE_MOMENTS = [1, 20, 40, 60, 80]     # seconds into the intro (about 98 s long)
STORY_MOMENTS = [2, 10, 20]              # seconds into a mission's story


def scenes_orders():
    """The scenes on the player's disk (Danish): the intro's five moments, then the first story of each side with three moments
    each. A moment is a picture named for its scene and its moment; Esc leaves the intro and the right button the others, and a page or a menu takes Return or Esc as in the game. Each state is waited for (told word 60)."""
    def moments(name, state, times):
        text, prev = wait_state(state), 0
        for i, t in enumerate(times):
            text += "run %d\npicture %s-%d 2\n" % ((t - prev) * 50, name, i + 1)
            prev = t
        return text
    p = "told 0 %d %d\n" % (MARK0, WAIT_PICTURES) + wait_state("title", 0) + "run 1\n"
    p += press("4D") + press("4D") + press("4D") + press("44") + wait_state("title", 1)   # Language: Danish (row 3)
    p += press("4C") + press("4C") + press("4C") + press("44") + wait_state("sides")     # Campaign
    p += press("44") + wait_state("missions")                               # Quorum's missions
    p += press("44") + moments("intro", "intro", SCENE_MOMENTS)             # the intro, the first time
    p += press("45") + moments("quorum-story", "story", STORY_MOMENTS)    # the intro is left; mission 1's story
    p += leave_scene() + wait_state("task") + press("44") + wait_state("goal") + press("44") + wait_state("war")
    p += press("45") + press("4C") + press("44") + wait_state("missions") + press("45") + wait_state("sides")   # Esc, Up, Return: Leave
    p += press("4D") + press("44") + wait_state("missions") + press("44") + moments("mandate-story", "story", STORY_MOMENTS)
    p += leave_scene() + wait_state("task") + press("45") + wait_state("missions") + press("45") + wait_state("sides")
    p += press("4D") + press("4D") + press("44") + wait_state("missions") + press("44")
    p += moments("remnant-story", "story", STORY_MOMENTS)
    return p + "picture end 99\n"


SCENE_SECONDS = 110                      # of the intro, for its times


def scene_profile_orders():
    """The times of the intro's frames (scene-profile.adf, SCENE_PROFILE in scene.c): the right button ends the scene and leaves
    them in the registers, which the last picture prints: D1 to D4 the longest frames (fields, then the scene's time in
    tenths of a second), D5 to A0 the parts of the longest one (scene.c says which), A1 the frames and the fields, A2 the
    frames longer than ten fields and the longest with a disk read."""
    return ("told 0 %d %d\n" % (MARK0, WAIT_PICTURES) + wait_state("title", 0) + "run 1\n"
            + press("44") + wait_state("sides") + press("44") + wait_state("missions") + press("44") + wait_state("intro")
            + "run %d\n" % (SCENE_SECONDS * 50) + "right\nrun 100\npicture profile 99\n")


def diag_orders():
    """A short look at the first steps of the campaign: the title's Campaign (the sides), Quorum (its missions), mission 1, and
    the next key after it; a picture 0.4 s, 2 s, 7 s and 27 s after each key, so that a list that is not drawn (or drawn late)
    shows as the pictures change."""
    lines = ["# the first steps: the sides, the missions, mission 1, the next key; pictures 0.4 s, 2 s, 7 s and 27 s after each key",
             "run 7000", "picture e00-title 1"]
    steps = [("campaign-sides", "44"), ("quorum-missions", "44"), ("mission1", "44"), ("after-key", "44")]
    n = 0
    for name, code in steps:
        lines += ["key %s" % code]
        for wait, label in ((20, "04s"), (60, "2s"), (230, "7s"), (1000, "27s")):
            lines += ["run %d" % wait, "picture e%02d-%s-%s 1" % (n, name, label)]
            n += 1
    lines.append("picture end 99")
    return "\n".join(lines) + "\n"


def size_table(packed):
    """Prints the size of the packed files and the room left on the disk."""
    print("%-16s %9s %9s  %s" % ("file", "unpacked", "on disk", "method"))
    for name, packed_data, unpacked, method in packed:
        print("%-16s %9d %9d  %s" % (name, unpacked, len(packed_data), "packed" if method else "stored"))
    used = DISK_USED["used"]
    print("boot and directory %d, parts and files %d: %d bytes of %d used (%d bytes free)"
          % (layout.BOOT + layout.DIRECTORY, used - layout.BOOT - layout.DIRECTORY, used, DISK, DISK - used))
    reserved = (layout.TRACKS - layout.WAR_SAVE_MARK_TRACK) * layout.TRACK
    print("saves reserve %d bytes (%d bytes still free for parts and files)" % (reserved, DISK - used - reserved))


def check_data_room(pieces):
    """The data area holds every file the game ever keeps (game/disk.c never gives one back) and the scenes' own buffers, with 8 KB over."""
    keep = sum((len(data) + 1) & ~1 for name, data in pieces
               if not name.startswith(("face-", "art-")) and (name == "pic-00" or not name.startswith("pic-")))
    picture = max(len(data) for name, data in pieces if name.startswith("pic-"))
    face = max(len(data) for name, data in pieces if name.startswith("face-"))
    # scene_pic.c: three pictures, the ground under the pieces, its tables (row_key, tile_hv, stars: under 6 KB); scene.c: two faces
    need = keep + 3 * picture + 2 * face + 8192 + 6144
    print("data area: %d of %d bytes at most (files kept %d)" % (need, DATA_ROOM, keep))
    if need + 8192 > DATA_ROOM:
        sys.exit("the data area is too small: %d bytes needed at most, %d there, 8192 must be over" % (need, DATA_ROOM))


def game():
    """Three disks of the game: war-check.adf (the CI's war, timed), campaign-test.adf (the campaign with a test win: Help),
    and mare-nox-amiga.adf (the game). All have the same files; the words_ids.h of the words and the no-memory message are
    made here for the code."""
    OUT.mkdir(parents=True, exist_ok=True)
    run(sys.executable, HERE / "view" / "convert.py", OUT / "art.c", OUT / "warart.c")
    run(sys.executable, HERE / "view" / "convert.py", "--panel", OUT)     # the panel's side files (panel-<side>.bin)
    (OUT / "words_ids.h").write_text(campaign_files.words_header())
    values = reference_war()
    long_values = reference_war(WAR_LONG_TICKS)
    panel = [(name, (OUT / (name + ".bin")).read_bytes()) for name in ("panel-quorum", "panel-mandate", "panel-remnant")]
    art = [(name, (OUT / (name + ".bin")).read_bytes()) for name in WAR_ART]
    pieces = title_first(assets.files() + campaign_files.files() + panel + art)
    (OUT / "nomem_text.s").write_text(nomem_text_source(dict(pieces)["font"]))
    check_data_room(pieces)
    packed = [layout.pack_file(name, data) for name, data in pieces]
    sound_bank = OUT / "sound-bank"
    run(sys.executable, HERE / "sound" / "convert.py", sound_bank)
    sound_flags = ["-DGAME_SOUND", "-I", str(sound_bank)]
    war_adf, war_size, war_memory = make_adf("war-check", game_sources(False), ["-DWAR_TEST"], packed, two=True)
    for units in (20, 40):
        load_values = reference_war(units=units)
        for test in ("load", "profile"):
            name = f"war-{test}-{units}"
            defines = ["-DWAR_TEST", f"-DWAR_UNITS={units}"]
            if test == "profile":
                defines += ["-DWAR_PROFILE"]
            make_adf(name, game_sources(False), defines, packed, two=True)
            (OUT / f"{name}.orders").write_text(load_orders(load_values, test == "profile"))
        name = f"war-sound-{units}"
        make_adf(name, game_sources(False, sound=True), ["-DWAR_TEST", f"-DWAR_UNITS={units}", *sound_flags],
                 packed, two=True)
        (OUT / f"{name}.orders").write_text(load_orders(load_values, False, sound=True))
    panel_sources = [HERE / "game" / "panel_check.c" if src.name == "war_check.c" else src
                     for src in game_sources(False)]
    make_adf("panel-check", panel_sources, [], packed, two=True)
    (OUT / "war.orders").write_text(war_orders(values))
    long_adf, _, _ = make_adf("war-long", game_sources(False), ["-DWAR_TEST", "-DWAR_CHECK_TICKS=%d" % WAR_LONG_TICKS],
                                      packed, two=True)
    (OUT / "war-long.orders").write_text(war_orders(long_values, WAR_LONG_TICKS, walk=True))
    print("long war: %s, %d checksums for the test" % (long_adf.name, len(long_values)))
    (OUT / "war-input.orders").write_text(war_input_orders())
    (OUT / "campaign.orders").write_text(campaign_orders())
    (OUT / "warui.orders").write_text(warui_orders())
    (OUT / "nomem.orders").write_text(nomem_orders())
    (OUT / "nomem-probe.orders").write_text(
        "run 250\npicture boot_05s 1\nrun 250\npicture boot_10s 1\n"
        "run 700\npicture boot_24s 1\ntasks\n")
    (OUT / "player.orders").write_text(player_orders())
    (OUT / "scenes.orders").write_text(scenes_orders())
    (OUT / "panel-gallery.orders").write_text(gallery_orders())
    (OUT / "mission-win.orders").write_text(mission_win_orders())
    (OUT / "diag.orders").write_text(diag_orders())
    (OUT / "title-goal.orders").write_text(title_orders(TITLE_GOAL * 50))
    print("war: %s, the A500's chip part %d bytes on the disk, %d bytes of memory, %d checksums for the test"
          % (war_adf.name, war_size, war_memory, len(values)))
    adf, file_size, memory = make_adf("campaign-test", game_sources(True, sound=True),
                                      ["-DCAMP_TEST", "-DNOX_MISSIONS", "-DWAR_ART_FILES", "-DNOX_SAVE_WRITE", "-DNOX_SAVE", *sound_flags],
                                      packed, two=True, saving=True)
    print("campaign test: %s, the A500's chip part %d bytes on the disk, %d bytes of memory" % (adf.name, file_size, memory))
    adf, file_size, memory = make_adf("play-test", game_sources(True, sound=True),
                                      ["-DPLAY_TEST", "-DNOX_MISSIONS", "-DWAR_ART_FILES", "-DNOX_SAVE_WRITE", "-DNOX_SAVE", *sound_flags],
                                      packed, two=True, saving=True)   # the war's pictures come from the disk, as in the shipped game (about 36 KB of chip memory)
    print("play test: %s, the A500's chip part %d bytes on the disk, %d bytes of memory" % (adf.name, file_size, memory))
    adf, file_size, memory = make_adf("mare-nox-amiga", game_sources(True, sound=True),
                                      ["-DNOX_MISSIONS", "-DWAR_ART_FILES", "-DNOX_SAVE_WRITE", "-DNOX_SAVE", *sound_flags],
                                      packed, two=True, saving=True, aga_1mb=True)
    print("game: %s, the A500's chip part %d bytes on the disk, %d bytes of memory" % (adf.name, file_size, memory))
    memory_report("mare-nox-amiga-a500")
    size_table(packed)
    make_adf("scene-profile", game_sources(True, sound=True),
             ["-DNOX_MISSIONS", "-DWAR_ART_FILES", "-DSCENE_PROFILE", "-DNOX_SAVE_WRITE", "-DNOX_SAVE", *sound_flags], packed, two=True,
             saving=True)
    (OUT / "scene-profile.orders").write_text(scene_profile_orders())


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
    objects = OUT / "obj" / "sound-a500"
    resident = sum(allocated_elf_bytes(objects / name) for name in ("music.o", "sound_data.o"))
    if not 0 < resident <= 60000 - 256:
        sys.exit("sound bank exceeds 60,000 bytes including the 256-byte stack allowance")
    (OUT / "sound.orders").write_text(f"told 0 {MARK0} 3000\ntold 8 1 40000\nsound 12\n")
    print(f"{adf.name}: {file_size} disk bytes, {memory} boot bytes, {resident} resident sound bytes")


TITLE_GOAL = 25                    # seconds from power on to the title: the goal, reported as met or missed
TITLE_LIMIT = 26                   # and what fails the test (132 s once, 24 s now): bring it down as the start gets faster


def title_orders(limit):
    """Waits for the title (state 2) for at most limit pictures."""
    return "told %d %d %d\nrun 1\n" % (TELL_STATE, STATES["title"], limit)


def check_title_goal(text):
    """The title came within TITLE_GOAL seconds of power on; else it is reported as missed."""
    if "fault:" in text or "of the Amiga in" not in text:
        sys.exit("the title test failed:\n" + text)
    if re.search(r"`[^`]*`: waited too long", text):
        print("GOAL MISSED: the title did not come within %d s of power on" % TITLE_GOAL)
        return
    print("goal met: the title came within %d s of power on" % TITLE_GOAL)


def check_game(text, ticks=WAR_TICKS, units=0):
    """The war ran its ticks, every order to a told word was met, no picture was too poor, and the time of the rules."""
    if "fault:" in text or "of the Amiga in" not in text:
        sys.exit("the test failed:\n" + text)
    if re.search(r"`[^`]*`: (it is|waited too long|there are no)", text) or "too few, at least 12 " in text:
        sys.exit("the war differs from the PC's, or a picture is too poor:\n" + text)
    m = re.search(r"too few, at least 99 were asked for; D0 to D7, A0 to A7: ((?:[0-9a-f]+ ?){16})", text)
    if not m:
        sys.exit("no time in the test's output:\n" + text)
    registers = [int(value, 16) for value in m.group(1).split()]
    spent, elapsed, opening = registers[0], registers[11], registers[12]
    first = re.search(r"([\d.]+) s: first,", text)
    end = re.search(r"([\d.]+) s: end,", text)
    if not first or not end:
        sys.exit("no pictures of the first and the last tick in the test's output:\n" + text)
    if not elapsed or not opening or opening > elapsed:
        sys.exit("the war did not report valid elapsed times:\n" + text)
    seconds = elapsed / E_CLOCK
    print("war: %d ticks, all checksums equal the PC's; a tick took %d E-clock units, %.0f us on a 68000 at 7.09 MHz; "
          "%d ticks took %.1f s of Amiga time, %.2f ticks a second (10 is the goal)"
          % (ticks, spent // ticks, spent / ticks / E_CLOCK * 1e6, ticks - 1, seconds, (ticks - 1) / seconds))
    if units:
        seconds = opening / E_CLOCK
        print(f"war: {units} units a side at the start; opening 99 ticks took {seconds:.1f} s, "
              f"{99 / seconds:.2f} ticks a second")
    return registers


def check_profile(text, units):
    values = check_game(text, units=units)
    names = ("rules", "tile check", "terrain blits", "units and overlays", "panel", "top bar",
             "small map", "night", "input", "VBlank wait", "blitter wait")
    # The panel timer encloses the time of the top bar. Blitter wait is also reported as a subset.
    values[4] = max(0, values[4] - values[5])
    print(f"profile: {units} units a side, E-clock counts per tick (instrumented)")
    for name, value in zip(names, values):
        print(f"  {name}: {value / WAR_TICKS:.1f}")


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


def check_campaign(text):
    """The campaign ran to the title again: no fault, the end of the test came, and every picture had its colours (a picture
    with too few is printed as 'too few, at least N were asked for' with N not 99)."""
    short = [int(n) for n in re.findall(r"too few, at least (\d+) were asked for", text)]
    if "fault:" in text or "of the Amiga in" not in text or "waited too long" in text or any(n != 99 for n in short):
        sys.exit("the campaign test failed:\n" + text)
    title = re.search(r"([\d.]+) s: title,", text)
    if not title:
        sys.exit("the title was not captured:\n" + text)
    loading = re.search(r"([\d.]+) s: loading,", text)
    if loading:
        print("campaign: the program was read, unpacked and running at %s s" % loading.group(1))
    if float(title.group(1)) > TITLE_LIMIT:
        sys.exit("the title came at %s s, the limit is %d s" % (title.group(1), TITLE_LIMIT))
    print("campaign: title ready at %s s; menus, stories, task, goal, war and a win by the test key passed" % title.group(1))


def check_warui(text):
    """The war's boxes ran in English and Danish: no fault, the end of the test came, and every picture had its colours."""
    short = [int(n) for n in re.findall(r"too few, at least (\d+) were asked for", text)]
    if "fault:" in text or "of the Amiga in" not in text or "waited too long" in text or any(n != 99 for n in short):
        sys.exit("the war's boxes test failed:\n" + text)
    print("warui: say box, leave box, end boxes (lost and won) in English and Danish passed")


def check_pictures(text, pictures):
    if ("fault:" in text or "of the Amiga in" not in text
            or re.search(r"`[^`]*`: (it is|waited too long|there are no)", text)
            or "too few, at least" in text):
        sys.exit("the player input test failed:\n" + text)
    for name in pictures:
        if not re.search(rf"[\d.]+ s: {name}, ", text):
            sys.exit("the test did not reach %s:\n%s" % (name, text))


def check_player(text):
    """The player script must reach each war within 500 PAL fields of leaving its briefing."""
    title = re.search(r"([\d.]+) s: title-en,", text)
    if not title or float(title[1]) > TITLE_GOAL:
        sys.exit(f"the title missed the {TITLE_GOAL} s goal:\n{text}")
    print(f"player: title ready at {title[1]} s")
    for side in ("quorum", "mandate", "remnant"):
        begin = re.search(rf"([\d.]+) s: {side}-briefing-end,", text)
        ready = re.search(rf"([\d.]+) s: {side}-war-ready,", text)
        if not begin or not ready:
            sys.exit(f"{side} did not reach the war after the briefing:\n{text}")
        seconds = float(ready[1]) - float(begin[1])
        print(f"player: {side} mission ready {seconds:.2f} s after the briefing")
        if seconds > 10:
            sys.exit(f"{side} took over 10 s to enter the war")
    if re.search(r"`[^`]*`: (it is|waited too long|there are no)", text) or "fault:" in text:
        sys.exit("the player run failed:\n" + text)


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


def loader_sources():
    return ([HERE / "boot" / "start.s", HERE / "boot" / "rt.c", HERE / "bench" / "tell.c", HERE / "disk" / "loadtest.c",
             HERE / "disk" / "loader.c", HERE / "disk" / "floppy.c", HERE / "disk" / "floppy_hw.c", HERE / "disk" / "unpack.c",
             HERE / "disk" / "unpack.s"] + core_sources())


TITLE_FILES = ["font", "words", "palette", "logo-palette", "pic-00", "logo"]   # in the order the title loads them (main.c)


WAR_ART = ["art-bld_planes", "art-bld_masks", "art-unit_planes", "art-unit_masks"]     # in the order war_art() loads them (war.c)


def title_first(pieces):
    """The pieces with the title's files first, in the order they load: the title is then a few tracks in a row, not all over
    the disk. The rest keep their order."""
    names = [name for name, _ in pieces]
    for name in TITLE_FILES:
        if name not in names:
            sys.exit("the title needs the file %s" % name)
    first = sorted((p for p in pieces if p[0] in TITLE_FILES), key=lambda p: TITLE_FILES.index(p[0]))
    return first + [p for p in pieces if p[0] not in TITLE_FILES]


def test_sources(main_file):
    """The sources of a test program that reads the disk: its main file, the loader, the floppy, both unpackers, the clock."""
    return ([HERE / "boot" / "start.s", HERE / "boot" / "rt.c", HERE / "bench" / "tell.c", HERE / "disk" / main_file,
             HERE / "disk" / "loader.c", HERE / "disk" / "floppy.c", HERE / "disk" / "floppy_hw.c", HERE / "disk" / "unpack.c",
             HERE / "disk" / "unpack.s"] + core_sources())


def disk_pieces():
    """The files of the game's disk, the title's first (the same as game(), without the war's art)."""
    run(sys.executable, HERE / "view" / "convert.py", "--panel", OUT)
    panel = [(name, (OUT / (name + ".bin")).read_bytes()) for name in ("panel-quorum", "panel-mandate", "panel-remnant")]
    return title_first(assets.files() + campaign_files.files() + panel)


RANDOM_CASES = 96                  # the unpacker test's random streams (unpack_cases.py), each checked on the 68000


def unpack():
    """unpacktest.adf: every packed file of the game's disk, unpacked by the 68000 unpacker, by the C one and by the reference
    (unpacktest.c). The names of the files are in unpack_names.h, made here from the same pieces as the game's disk."""
    OUT.mkdir(parents=True, exist_ok=True)
    packed = [layout.pack_file(name, data) for name, data in disk_pieces()]
    names = ", ".join('"%s"' % name for name, *_ in packed)
    (OUT / "unpack_names.h").write_text("static const char *const NAMES[] = { %s };\n#define NAME_COUNT %d\n"
                                        % (names, len(packed)))
    streams = unpack_cases.cases(seed=1, count=RANDOM_CASES, max_size=160)
    (OUT / "unpack_cases.h").write_text(unpack_cases.c_header(streams))
    (OUT / "unpacktest.expect").write_text("%d %d\n" % (len(packed), RANDOM_CASES))   # the files, the random streams
    adf, file_size, memory = make_adf("unpacktest", test_sources("unpacktest.c"), [], packed)
    (OUT / "unpacktest.orders").write_text("told 0 %d %d\ntold 8 1 %d\npicture end 99\n" % (MARK0, WAIT_PICTURES, WAIT_PICTURES))
    print("unpack: %s, the program %d bytes on the disk, %d files packed (%d of them unpacked)"
          % (adf.name, file_size, len(packed), sum(1 for p in packed if p[3] == layout.PACKED)))


def title():
    """titletest.adf: the game's disk; the title's six files are loaded as the game loads them, and the numbers are the registers
    (titletest.c)."""
    OUT.mkdir(parents=True, exist_ok=True)
    packed = [layout.pack_file(name, data) for name, data in disk_pieces()]
    adf, file_size, memory = make_adf("titletest", test_sources("titletest.c"), [], packed)
    (OUT / "titletest.orders").write_text("told 0 %d %d\ntold 8 1 %d\npicture end 99\n" % (MARK0, WAIT_PICTURES, WAIT_PICTURES))
    print("title: %s, the program %d bytes on the disk" % (adf.name, file_size))


def check_titletest(text):
    """The title's six files loaded in both passes, and their times and the reader's parts (the registers, see titletest.c)."""
    if "fault:" in text or "of the Amiga in" not in text or re.search(r"`[^`]*`: waited too long", text):
        sys.exit("the title test failed:\n" + text)
    m = re.search(r"too few, at least 99 were asked for; D0 to D7, A0 to A7: ((?:[0-9a-f]+ ){14}[0-9a-f]+)", text)
    if not m:
        sys.exit("no registers in the title test's output:\n" + text)
    v = [int(x, 16) for x in m.group(1).split()]
    loaded = (v[0] & 0xFFFF, v[0] >> 16)
    if loaded != (6, 6):
        sys.exit("the title's files did not all load: %s of 6 in each pass\n%s" % (loaded, text))
    cs = lambda n: n / 100
    labels = ["motor off after each read (before)", "motor kept on (now)"]
    for p, label in enumerate(labels):
        base = 1 + 5 * p
        total, reader = v[base] >> 16, v[base] & 0xFFFF
        spin, seek = v[base + 1] >> 16, v[base + 1] & 0xFFFF
        dma, decode = v[base + 2] >> 16, v[base + 2] & 0xFFFF
        reads, tries = v[base + 3] >> 16, v[base + 3] & 0xFFFF
        unpack = v[base + 4] / 100
        print("title files, %s: all six in at %.2f s; reader %.2f s (motor %.2f, seeks %.2f, DMA %.2f, decodes %.2f); "
              "%d reads, %d tries; unpacker %.2f s" % (label, cs(total), cs(reader), cs(spin), cs(seek), cs(dma),
                                                       cs(decode), reads, tries, unpack))


def check_unpack(text):
    """Every file of the disk, from the test's registers (unpacktest.c): the packed ones give the same bytes from the 68000
    unpacker, the C ones and the reference, and from the loader; the stored ones are copied as they are; every broken stream
    is refused and nothing is written past the target; every random stream gives its expected result. The count of files and
    of random streams must be the one make.py unpack wrote (unpacktest.expect). Prints the times."""
    if "fault:" in text or "of the Amiga in" not in text or re.search(r"`[^`]*`: waited too long", text):
        sys.exit("the unpacker test failed:\n" + text)
    m = re.search(r"too few, at least 99 were asked for; D0 to D7, A0 to A7: ((?:[0-9a-f]+ ){14}[0-9a-f]+)", text)
    if not m:
        sys.exit("no registers in the unpacker test's output:\n" + text)
    if not (OUT / "unpacktest.expect").exists():
        sys.exit("run make.py unpack first: unpacktest.expect is missing")
    v = [int(x, 16) for x in m.group(1).split()]
    files, differ, failed, asm_ms, ref_ms, chunk_ms, kb, broken, stored, random_bad, random_n = v[:11]
    names, random_want = (int(x) for x in (OUT / "unpacktest.expect").read_text().split())
    if files + stored != names or files <= 0 or differ or failed or broken or random_bad or random_n != random_want:
        sys.exit("the unpacker test: %d files of %d tested (%d packed, %d stored), %d differ, %d failed, %d broken streams "
                 "not refused, %d of %d random streams wrong\n%s"
                 % (files + stored, names, files, stored, differ, failed, broken, random_bad, random_n, text))
    print("unpack: all %d files of the disk: %d packed ones give the same bytes from the 68000 unpacker, the C unpacker, the "
          "reference and the loader; %d stored ones copied as they are" % (names, files, stored))
    print("unpack: all broken streams refused, nothing written past the target; all %d random streams give their expected "
          "results" % random_n)
    print("unpack: %d KB unpacked in %d ms by the 68000 unpacker, %d ms by the C reference, %d ms by the C chunk unpacker"
          % (kb, asm_ms, ref_ms, chunk_ms))


def loader():
    """loadtest.adf: the four test files (disk/testfiles.py) packed on the disk, and the orders that check the loader's
    words: the status, size and sum of each file, as the PC has them."""
    files = testfiles.test_files()
    packed = [layout.pack_file(name, data) for name, data in files.items()]
    adf, file_size, memory = make_adf("loadtest", loader_sources(), [], packed)
    lines = ["# the loader on the Amiga: four files from the disk; for each, the status, size and sum (high and low word) are told",
             "# the picture order comes before the words: it prints the registers (the reader's first stages, see loadtest.c)",
             "told 0 %d %d" % (MARK0, WAIT_PICTURES), "told 8 1 %d" % WAIT_PICTURES, "picture end 99"]
    for k, (name, data) in enumerate(files.items()):
        total = sum(data)
        words = [0, len(data), (total >> 16) & 0xFFFF, total & 0xFFFF]
        lines += ["word %d %d" % (13 + 4 * k + j, v) for j, v in enumerate(words)]
    (OUT / "loadtest.orders").write_text("\n".join(lines) + "\n")
    print("loader: %s, program %d bytes on the disk, %d files packed as %s"
          % (adf.name, file_size, len(packed), [(p[0], len(p[1]), p[3]) for p in packed]))


def check_loader(text):
    if "fault:" in text or "of the Amiga in" not in text or re.search(r"`[^`]*`: (it is|waited too long|there are no)", text):
        sys.exit("the loader differs from the PC's, or the test failed:\n" + text)
    print("loader: the four test files load from the disk with the PC's sizes and sums")


def test_rom():
    """Build the ROM used only by the 512 KB emulator test."""
    boot = HERE / "boot"
    disk = HERE / "disk"
    name = OUT / "test-512kb"
    sources = [boot / "test512_start.s", boot / "test512.c", boot / "rt.c",
               disk / "floppy_hw.c", disk / "floppy.c"]
    objects = compile_sources(OUT / "obj" / name.name, sources, ["-DNOX_NO_CLOCK"])
    elf, rom = name.with_suffix(".elf"), name.with_suffix(".rom")
    gcc = tool("m68k-amiga-elf-gcc")
    run(gcc, "-m68000", "-nostdlib", "-static", "-T", boot / "test512.ld", "-o", elf, *objects)
    run(tool("m68k-amiga-elf-objcopy"), "-O", "binary", elf, rom)
    data = rom.read_bytes()
    if len(data) > 256 * 1024:
        sys.exit("the 512 KB test ROM exceeds 256 KB")
    rom.write_bytes(data.ljust(256 * 1024, b"\0"))


def main(argv):
    if argv[1:2] == ["test-rom"]:
        return test_rom()
    if argv[1:2] == ["bench"]:
        return bench()
    if argv[1:2] == ["view"]:
        return view()
    if argv[1:2] == ["game"]:
        return game()
    if argv[1:2] == ["loader"]:
        return loader()
    if argv[1:2] == ["unpack"]:
        return unpack()
    if argv[1:2] == ["check"] and len(argv) == 4 and argv[2] == "unpack":
        return check_unpack(Path(argv[3]).read_text(errors="replace"))
    if argv[1:2] == ["sound"]:
        return sound()
    if argv[1:2] == ["check"] and len(argv) == 4 and argv[2] == "title-goal":
        return check_title_goal(Path(argv[3]).read_text(errors="replace"))
    if argv[1:2] == ["check"] and len(argv) == 4 and argv[2] == "titletest":
        return check_titletest(Path(argv[3]).read_text(errors="replace"))
    if argv[1:2] == ["title"]:
        return title()
    if argv[1:2] == ["check"] and len(argv) == 4 and argv[2] == "loader":
        return check_loader(Path(argv[3]).read_text(errors="replace"))
    if argv[1:2] == ["check"] and len(argv) == 4 and argv[2] == "game":
        check_game(Path(argv[3]).read_text(errors="replace"))
        return
    if argv[1:2] == ["check"] and len(argv) == 5 and argv[2] == "profile":
        return check_profile(Path(argv[4]).read_text(errors="replace"), int(argv[3]))
    if argv[1:2] == ["check"] and len(argv) == 5 and argv[2] == "war-load":
        check_game(Path(argv[4]).read_text(errors="replace"), units=int(argv[3]))
        return
    if argv[1:2] == ["check"] and len(argv) == 4 and argv[2] == "war-long":
        check_game(Path(argv[3]).read_text(errors="replace"), WAR_LONG_TICKS)
        return
    if argv[1:2] == ["check"] and len(argv) == 4 and argv[2] == "input":
        return check_input(Path(argv[3]).read_text(errors="replace"))
    if argv[1:2] == ["check"] and len(argv) == 4 and argv[2] in ("panel", "gallery", "mission-win", "sound-menu"):
        test = argv[2]
        pictures = {
            "panel": ["power", "producer", "units", "orders"],
            "gallery": [f"{side}-{lang}" for side in ("quorum", "mandate", "remnant") for lang in ("en", "da")],
            "mission-win": ["gathering", "quorum-1-won"],
            "sound-menu": ["sound-menu"],
        }
        check_pictures(Path(argv[3]).read_text(errors="replace"), pictures[test])
        print({
            "panel": "panel: host and Amiga core counts match (power 1, producer 1, units 2, attacking 2)",
            "gallery": "panel: all three sides captured in English and Danish",
            "mission-win": "campaign: Quorum 1 won on the player disk by mouse and keyboard",
            "sound-menu": "sound: title music used three Paula channels; the menu muted and restored sound",
        }[test])
        return
    if argv[1:2] == ["check"] and len(argv) == 4 and argv[2] == "campaign":
        return check_campaign(Path(argv[3]).read_text(errors="replace"))
    if argv[1:2] == ["check"] and len(argv) == 4 and argv[2] == "player":
        return check_player(Path(argv[3]).read_text(errors="replace"))
    save_checks = {
        "art-retry": (["asset-error", "recovered-war"], "disk: retrying the damaged war art read restored the briefing and war"),
        "mission-retry": (["asset-error", "recovered-war"], "disk: retrying the damaged mission read reached the war"),
        "scene-retry": (["asset-error", "recovered-war"], "disk: retrying the damaged scenes read reached the story and war"),
        "save-first": (["saved"], "save: settings and a mission win wrote two copies"),
        "save-restart": (["continue", "continued-war"], "save: cold boot restored Danish, sound level 6 and Quorum 2 through Continue"),
        "save-protected": (["protected"], "save: the protected disk was refused and the player went on without saving"),
        "save-damaged": (["older-copy"], "save: a bad checksum restored the earlier settings without the later mission win"),
        "save-media": (["no-disk", "wrong-disk"], "save: an empty drive and the wrong disk were refused"),
        "save-war": (["war-saved"], "save: a war saved in the middle (Esc, Save, Save 1) and its disk exported"),
        "save-war-check": (["war-saved"], "save: told word 99 (TELL_WAR_SAVED) is the checksum the disk holds"),
        "save-war-restart": (["resumed-war"], "save: Continue resumed the saved war with told word 100 (TELL_WAR_LOADED) equal"),
    }
    if argv[1:2] == ["check"] and len(argv) == 4 and argv[2] in save_checks:
        pictures, message = save_checks[argv[2]]
        check_pictures(Path(argv[3]).read_text(errors="replace"), pictures)
        print(message)
        return
    if argv[1:2] == ["check"] and len(argv) == 4 and argv[2] == "warui":
        return check_warui(Path(argv[3]).read_text(errors="replace"))
    if argv[1:2] == ["check"] and len(argv) == 4 and argv[2] == "play":
        return check_play(Path(argv[3]).read_text(errors="replace"))
    if argv[1:2] == ["check"] and len(argv) == 5 and argv[2] == "bench":
        return check_bench(argv[3], Path(argv[4]).read_text(errors="replace"))
    if argv[1:2] == ["check"] and len(argv) == 4 and argv[2] == "nomem":
        return check_nomem(Path(argv[3]).read_text(errors="replace"))
    if argv[1:2] == ["check"] and len(argv) == 4 and argv[2] == "view":
        return check_view(Path(argv[3]).read_text(errors="replace"))
    sys.exit(__doc__)


if __name__ == "__main__":
    main(sys.argv)
