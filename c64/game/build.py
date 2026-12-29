#!/usr/bin/env python3
"""Builds the C64 game: python c64/game/build.py

Needs llvm-mos: MOS_BIN is the folder with mos-clang (default: MareNox-tools/llvm-mos/bin beside the repository).
Makes c64/game/built/marenox.crt, an EasyFlash cartridge, and marenox.map. The banks:

  0-3    the program, $0800 to $BFFF; the upper half of bank 0 is the boot code
  4-..   the pictures (pack.py), 256 records a bank
  then   one bank of words, letters, maps and sprites, one of the routines that move the map a letter ($8000) and of the
         hand: joystick, mouse, keys, pointer ($A000), followed by the computer player ($A500)
  then   one bank a tune: the player at $8000, the tune at $A000 (music.ld)
  then   the film player (../film), $0800 to $3FFF, and what it shows (../film/pack.py)
  bank 47 the flash driver (flashdrv.s): the save sectors 6 and 7 of both chips (banks 48 to 63) are kept free for records
         (store.c); the build fails when a bank of the game lies in one of them"""
import os
import re
import struct
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
LIB = HERE.parent / "lib"
FILM = HERE.parent / "film"
OUT = HERE / "built"
PACK = OUT / "pack"
BIN = Path(os.environ.get("MOS_BIN", "E:/Devstuff/GameDev/MareNox-tools/llvm-mos/bin"))
CORE = ["nox", "see", "way", "move", "fight", "work", "ai", "tables", "mission"]
GAME = ["main", "view", "panel", "hand"]
TUNES = ["title", "briefing", "defeat"] + [f"{s}-{k}" for s in ("quorum", "mandate", "remnant")
                                          for k in ("calm", "battle", "victory")]
BANK = 0x4000
TUNE_MAX = 0x2000                         # a tune: 8 KB, the second half of its bank
STACK = 0xC400                            # the C stack grows down from here (link.ld)
STACK_BYTES = 192                         # what it may use: 69 at most in test.py; the rest is the program's memory
STACK_GUARD = 16
HAND_AT = 0xA000                          # joystick, mouse and keys (hand.s): the upper half of the scrolling's bank
AI_AT = 0xA500                            # the AI decision code, after the hand
FLASH_DRV_BANK = 47                       # flash.h: the driver's bank, after the game's
FLASH_DRV_SIZE = 240                      # flash.h: $0200 to $02EF
SAVE_SECTORS = (6, 7)                     # 64 KB sectors of both chips: 8 banks each (sector s is banks 8s to 8s+7)


def tool(name):
    for ext in (".exe", ""):
        if (BIN / (name + ext)).exists():
            return str(BIN / (name + ext))
    raise SystemExit(f"no {name} in {BIN}: set MOS_BIN to the llvm-mos bin folder")


def run(*cmd):
    if subprocess.run([str(c) for c in cmd]).returncode:
        raise SystemExit(f"{Path(str(cmd[0])).name} failed: {cmd[-1]}")


def symbols(elf):
    text = subprocess.run([tool("llvm-nm"), str(elf)], check=True, capture_output=True, text=True).stdout
    return {p[2]: int(p[0], 16) for p in (line.split() for line in text.splitlines()) if len(p) == 3}


def ai_code(elf, sym):
    """Check that ROM code only refers directly to addresses it can see with $01 at $36."""
    relocs = subprocess.run([tool("llvm-readelf"), "-Wr", elf], check=True, capture_output=True, text=True).stdout
    blocks = relocs.split("\n\n")
    entries = next(block for block in blocks if block.startswith("Relocation section '.rela.ai' "))
    for line in entries.splitlines()[2:]:
        _, _, _, value, name, sign, addend = line.split()
        at = (int(value, 16) + int(sign + addend, 16)) & 0xFFFF
        if name != ".ai" and (0xA000 <= at < 0xC000 or at >= 0xE000):
            raise SystemExit(f"AI ROM references hidden {name} at ${at:04x}: {line.strip()}")
    run(tool("llvm-objcopy"), "-O", "binary", "-j", ".ai", elf, OUT / "ai.bin")
    ai = (OUT / "ai.bin").read_bytes()
    assert AI_AT <= sym["ai_tick_rom"] < AI_AT + len(ai), "AI entry is outside ROM"
    print(f"AI: {len(ai)} of {0xC000 - AI_AT} ROM bytes ({0xC000 - AI_AT - len(ai)} free)")
    return ai


def music():
    """The player, linked at $8000: its bytes and its entries."""
    run(tool("clang"), "--target=mos", "-c", HERE.parent / "music" / "music.s", "-o", OUT / "music.o")
    run(tool("ld.lld"), "-e", "0", "-T", HERE / "music.ld", OUT / "music.o", "-o", OUT / "music.bin")
    elf = OUT / "music.bin.elf"
    sym = symbols(elf if elf.exists() else OUT / "music.bin")
    vars_at = re.search(r"\.vars\s+\S+\s+([0-9a-f]+)\s+[0-9a-f]+\s+([0-9a-f]+)", subprocess.run(
        [tool("llvm-readelf"), "-SW", str(elf)], check=True, capture_output=True, text=True).stdout)
    if vars_at and int(vars_at.group(1), 16) + int(vars_at.group(2), 16) > 0x4C0:
        raise SystemExit("the player's variables reach past $04BF: musicx and lowx (link.ld) lie there")
    player = (OUT / "music.bin").read_bytes()
    if len(player) > BANK // 2:
        raise SystemExit(f"the player (music.s) has {len(player)} bytes; its bank takes {BANK // 2}")
    print(f"music player: {len(player)} of {BANK // 2} ROM bytes ({BANK // 2 - len(player)} free)")
    tool_py = ROOT / "tools" / "music.py"

    def encode(t):
        src, data = ROOT / "music" / f"{t}.mus", OUT / f"{t}.tune64"
        if not data.exists() or data.stat().st_mtime < max(src.stat().st_mtime, tool_py.stat().st_mtime):
            run(sys.executable, tool_py, "data64", src, data)
        return data.read_bytes()

    with ThreadPoolExecutor(6) as pool:
        tunes = list(pool.map(encode, TUNES))
    banks = []
    for t, d in zip(TUNES, tunes):
        if len(d) > TUNE_MAX:
            raise SystemExit(f"music/{t}.mus makes {len(d)} bytes of tune data; a tune may take {TUNE_MAX} (8 KB, one bank "
                             f"with the player): shorten the tune or its instruments")
        banks.append(player.ljust(BANK // 2, b"\xff") + d)
    largest_tune, largest_data = max(zip(TUNES, tunes), key=lambda tune: len(tune[1]))
    print(f"largest music tune ({largest_tune}): {len(largest_data)} of {TUNE_MAX} bytes ({TUNE_MAX - len(largest_data)} free)")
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


def hand(sym):
    """hand.s, linked at $A000 against the finished game's variables."""
    run(tool("clang"), "--target=mos", "-c", HERE / "hand.s", "-o", OUT / "hand.o")
    names = ("hold", "step", "joy", "hand_mode", "hand_x", "hand_y", "hand_want", "hand_ev", "hand_fire", "hand_still",
             "down_x", "down_y", "up_x", "up_y", "spr_hi")
    run(tool("ld.lld"), "-e", "hand_rom", *[f"--defsym={k}={sym[k]}" for k in names], "-T", HERE / "handrom.ld", OUT / "hand.o",
        "-o", OUT / "hand.elf")
    run(tool("llvm-objcopy"), "-O", "binary", OUT / "hand.elf", OUT / "hand.bin")
    assert symbols(OUT / "hand.elf")["hand_rom"] == HAND_AT
    b = (OUT / "hand.bin").read_bytes()
    print(f"the hand: {len(b)} bytes in the cartridge")
    return b


def program(name, entries, link, srcs, *flags):
    """Compiled together: the image from $0800 on, and its symbols."""
    run(tool("clang"), "--config=" + str(BIN / "mos-common.cfg"), "-Os", "-mlto-zp=170", "-fno-ident", "-fdata-sections",
        "-Wall", "-Wextra", *flags, "-T", link, "-L", HERE, f"-Wl,-Map,{OUT / (name + '.map')}",
        *[f"-Wl,--defsym={k}={v}" for k, v in entries.items()], *[f"-Wl,-u,__do_{k}" for k in ("init_stack", "zero_bss", "zero_zp_bss", "copy_zp_data")],
        "-lcrt0", "-linit-stack", "-lzero-bss", "-lcopy-zp-data", "-lcrt", "-lc", "-o", OUT / f"{name}.bin", *srcs)
    sym = symbols(OUT / f"{name}.bin.elf")
    (OUT / f"{name}.sym").write_text("".join(f"{a:04x} {n}\n" for n, a in sorted(sym.items(), key=lambda kv: kv[1])))
    return (OUT / f"{name}.bin").read_bytes(), sym


def flash_driver():
    """flashdrv.s at $0200, padded to FLASH_DRV_SIZE bytes: the bank's bytes from $8000 on."""
    run(tool("clang"), "--target=mos", "-c", HERE / "flashdrv.s", "-o", OUT / "flashdrv.o")
    run(tool("ld.lld"), "-e", "flashdrv", "-T", HERE / "flashdrv.ld", OUT / "flashdrv.o", "-o", OUT / "flashdrv.elf")
    run(tool("llvm-objcopy"), "-O", "binary", OUT / "flashdrv.elf", OUT / "flashdrv.bin")
    b = (OUT / "flashdrv.bin").read_bytes()
    if len(b) > FLASH_DRV_SIZE:
        raise SystemExit(f"flashdrv.s has {len(b)} bytes; $0200 to $02EF takes {FLASH_DRV_SIZE}")
    print(f"flash driver: {len(b)} of {FLASH_DRV_SIZE} bytes ({FLASH_DRV_SIZE - len(b)} free)")
    return b.ljust(FLASH_DRV_SIZE, b"\0")


def save_overlay(game, sym, include):
    """Link the resident entry points and field lists against the finished game."""
    elf = OUT / "marenox.bin.elf"
    sections = subprocess.run([tool("llvm-readelf"), "-SW", str(elf)], check=True, capture_output=True, text=True).stdout
    for name, addr, offset, size, flags in re.findall(
            r"\[\s*\d+\]\s+(\.\S+)\s+\S+\s+([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s+\S+\s+([A-Z]+)", sections):
        begin, length = int(addr, 16), int(size, 16)
        if "W" in flags and length and any(begin < hi and lo < begin + length for lo, hi in ((0x1000, 0x1300), (0x2800, 0x4800))):
            raise SystemExit(f"writable section {name} overlaps the save overlay or EasyAPI")
        if name == ".text":
            off = int(offset, 16)
            if game[begin - 0x800:begin - 0x800 + length] != elf.read_bytes()[off:off + length]:
                raise SystemExit("the boot image differs from the game's linked text")
    run(tool("llvm-objcopy"), "-O", "binary", "-j", ".savefields", elf, OUT / "savefields.bin")
    fields = (OUT / "savefields.bin").read_bytes()
    size = sum(n for _, n in struct.iter_unpack("<HH", fields))
    imports = {k: sym[k] for k in ("cart_get", "saved", "progress", "g_side", "g_mission")}
    for key in ("nox_state_fields", "way_state_fields", "ai_state_fields", "mission_state_fields"):
        imports[key] = 0x4600 + sym[key] - sym["__savefields_start"]
    run(tool("clang"), "--config=" + str(BIN / "mos-common.cfg"), "-Oz", "-mlto-zp=0", "-fdata-sections", "-fno-ident",
        "-Wall", "-Wextra", "-I", HERE, *include, "-I", PACK, "-I", ROOT / "core", "-T", HERE / "saved.ld",
        "-DSAVE_OVERLAY", "-Dflash_read=cart_get", "-DNOX_SAVE", "-DNOX_SAVE_FIELDS", "-DNOX_MISSIONS",
        f"-DCORE_SAVE_BYTES=({size}+NOX_SAVE_OVERHEAD)",
        "-DNOX_SAVE_RESTART_ON_FAULT", *[f"-Wl,--defsym={k}={v}" for k, v in imports.items()],
        f"-Wl,-Map,{OUT / 'saved.map'}", "-Wl,-e,save_entry", "-nostdlib", "-lcrt", "-lc", "-o", OUT / "saved.bin",
        *[HERE / f for f in ("saved.c", "store.c", "flash.c", "flash.s", "eapi.s")], ROOT / "core" / "save.c")
    image = (OUT / "saved.bin").read_bytes()
    assert len(image) <= 0x1E00 and len(fields) <= 0x200
    used = symbols(OUT / "saved.bin.elf")["__heap_start"] - 0x2800
    print(f"save overlay: {len(image)} initialized bytes, {used - len(image)} scratch bytes, "
          f"{len(fields)} field bytes; 8192 bytes copied")
    return image.ljust(0x1E00, b"\0") + fields.ljust(0x200, b"\0")


def save_bank():
    """A save bank (48 to 63). Its low half is erased: the records. Its high half is what the CPU reads from the upper window in
    Ultimax, which is on while the driver writes: the NMI and IRQ vectors at $0200 (an rti, flashdrv.ld), the reset vector at $FF00,
    a stub that selects bank 0 and goes to its boot code at $E000. The high chips are never written, so these stay."""
    high = bytearray(b"\xff" * 0x2000)
    high[0x1F00:0x1F08] = bytes([0xA9, 0x00, 0x8D, 0x00, 0xDE, 0x4C, 0x00, 0xE0])   # lda #0; sta $de00; jmp $e000
    high[0x1FFA:0x2000] = bytes([0x00, 0x02, 0x00, 0xFF, 0x00, 0x02])               # nmi $0200, reset $ff00, irq $0200
    return b"\xff" * 0x2000 + bytes(high)


def save_sectors(used):
    """Which 64 KB sectors of both chips hold no bank of the game: the save sectors must be among them."""
    free = [s for s in range(8) if all(b >= used for b in range(8 * s, 8 * s + 8))]
    for s in SAVE_SECTORS:
        if s not in free:
            raise SystemExit(f"game data lies in save sector {s} (banks {8 * s} to {8 * s + 7}): the game has {used} banks")
    print(f"free sectors of both chips: {free} (banks {used} to 63 are not used); the saves take {list(SAVE_SECTORS)}")


def boot(**names):
    (OUT / "begin.s").write_text("".join(f".globl {n}\n.set {n}, {v}\n" for n, v in names.items()), encoding="ascii")
    for s, o in ((HERE / "boot.s", "boot.o"), (OUT / "begin.s", "begin.o")):
        run(tool("clang"), "--target=mos", "-c", s, "-o", OUT / o)
    run(tool("ld.lld"), "-e", "0", "-T", HERE / "boot.ld", OUT / "boot.o", OUT / "begin.o", "-o", OUT / "boot.elf")
    run(tool("llvm-objcopy"), "-O", "binary", OUT / "boot.elf", OUT / "boot.bin")
    b = (OUT / "boot.bin").read_bytes()
    assert len(b) == 0x2000
    return b


def main():
    sys.path[:0] = [str(LIB), str(FILM)]
    from cart import crt
    import pack as film_pack
    OUT.mkdir(exist_ok=True)
    run(sys.executable, HERE / "pack.py", "--out", PACK)
    pics = (PACK / "pics.bin").read_bytes()
    pics = [pics[i:i + BANK] for i in range(0, len(pics), BANK)]
    tunes, entries = music()
    misc = 4 + len(pics)
    first_tune = misc + 2
    film_at = first_tune + len(tunes)
    missions = (PACK / "missions.bin").read_bytes()
    missions = [missions[i:i + BANK] for i in range(0, len(missions), BANK)]
    films, film_h, notes = film_pack.pack(film_at + 2 + len(missions), {t: first_tune + i for i, t in enumerate(TUNES)})
    (OUT / "film").mkdir(exist_ok=True)
    (OUT / "film" / "scenes.h").write_text(film_h, encoding="ascii")
    (OUT / "banks.h").write_text("/* Written by c64/game/build.py. */\n"
                                 f"#define BANK_PICS 4\n#define BANK_MISC {misc}\n#define BANK_TUNES {first_tune}\n#define BANK_MISSIONS {film_at + 1}\n#define BANK_COLD {film_at + 1 + len(missions)}\n"
                                 f"#define TUNE_TITLE {TUNES.index('title')}\n#define TUNE_DEFEAT {TUNES.index('defeat')}\n"
                                 f"#define TUNE_SIDES {TUNES.index('quorum-calm')}\n", encoding="ascii")
    shifts = scroll()
    include = ["-I", OUT, "-I", OUT / "film"]
    with ThreadPoolExecutor(2) as pool:
        war = pool.submit(program, "marenox", {**entries, "BANK_SHIFT": misc + 1, "hand_rom": HAND_AT}, HERE / "link.ld",
                          [HERE / f"{s}.c" for s in GAME] + [HERE / "low.s", PACK / "gen.c"] + [ROOT / "core" / f"{s}.c" for s in CORE],
                          "-Oz", "-Wl,-mllvm,-inline-threshold=0",      # 2 KB less and as fast
                          "-I", HERE, *include, "-I", PACK, "-I", ROOT / "core", "-DNOX_MISSIONS", "-DNOX_MISSION_FAR", "-DNOX_SAVE_FIELDS",
                          "-DNOX_COLD=__attribute__((noinline,section(\".cold\")))", "-DNOX_LATE=__attribute__((noinline,section(\".late\")))",
                          "-DNOX_HIGH=__attribute__((noinline,section(\".high_code\")))",
                          "-DNOX_COLD_DATA=__attribute__((section(\".colddata\")))", "-DNOX_AI_ROM",
                          "-Wl,--no-check-sections,--emit-relocs")
        film = pool.submit(program, "film", entries, FILM / "link.ld", [FILM / "film.c", FILM / "low.s"], "-I", FILM, *include)
        (image, sym), (film_image, film_sym) = war.result(), film.result()
    run(tool("llvm-objcopy"), "-O", "binary", "-j", ".cold", "-j", ".resume", OUT / "marenox.bin.elf", OUT / "cold.bin")
    cold = (OUT / "cold.bin").read_bytes()
    # the state the AI reads lies inside the image (link.ld, .ai_ram): the copy at the start must bring zeros
    assert not any(image[sym["__ai_ram_start"] - 0x800:sym["__ai_ram_end"] - 0x800]), "the AI's state is not zero in the image"
    run(tool("llvm-objcopy"), "-O", "binary", "-j", ".late", OUT / "marenox.bin.elf", OUT / "late.bin")
    late = (OUT / "late.bin").read_bytes()
    assert sym["f_dir"] == 0xE000 and sym["s_fog"] == 0xF800, "link.ld: the ways to $EC00, then the late code"
    assert len(shifts) <= BANK // 2, f"the scrolling has {len(shifts)} bytes: $8000 to $9FFF, then the hand"
    hand_code = hand(sym)
    assert len(hand_code) <= AI_AT - HAND_AT, "the hand overlaps AI ROM"
    ai = ai_code(OUT / "marenox.bin.elf", sym)
    shifts = shifts.ljust(BANK // 2, b"\xff") + hand_code.ljust(AI_AT - HAND_AT, b"\xff") + ai
    b = boot(begin=sym["_start"], begin_film=film_sym["_start"], BANK_FILM=film_at)
    full = image.ljust(0xB800, b"\0")
    assert len(full) == 0xB800, f"the program has {len(image)} bytes"
    banks = [full[:0x2000] + b, full[0x2000:0x6000], full[0x6000:0xA000], full[0xA000:]]
    banks += pics + [(PACK / "misc.bin").read_bytes(), shifts] + tunes + [film_image.ljust(BANK, b"\0")] + missions + [(cold.ljust(0x1800, b"\0") + late).ljust(BANK, b"\0")] + films
    assert len(banks) <= FLASH_DRV_BANK, f"{len(banks)} banks: the flash driver's bank is {FLASH_DRV_BANK}"
    banks += [b"\xff" * BANK] * (FLASH_DRV_BANK - len(banks))
    banks.append(flash_driver().ljust(BANK // 2, b"\xff") + save_overlay(image, sym, include))
    save_sectors(len(banks))
    banks += [save_bank()] * (64 - len(banks))
    assert len(banks) == 64, f"{len(banks)} banks"
    (OUT / "marenox.crt").write_bytes(crt(banks, "MARE NOX"))
    ends = {}
    for n, i, s, top in (("game", image, sym, STACK - STACK_BYTES), ("films", film_image, film_sym, 0x4000)):
        end = s["__heap_start"] if "__heap_start" in s else s["__bss_end"]
        ends[n] = end
        assert end <= top - (STACK_GUARD if n == "game" else 0x100), f"{n}: memory to ${end:04x}"
        print(f"{n}: {len(i)} bytes, with its memory to ${end:04x} of ${top:04x}")
    floor = STACK - STACK_BYTES - STACK_GUARD
    ai_end = sym["__ai_state_end"]
    free_low, free_high = 0xC000 - ends["game"], floor - ai_end
    assert free_low >= 0 and free_high >= 0, "program memory overlaps AI state or the stack guard"
    # The low pocket is one piece the program can grow into. The high one is the unused end of the AI state's region: no section
    # allocates it, so the program can use it only after a change to link.ld.
    print(f"free for the program: {free_low} bytes in one piece, ${ends['game']:04x} to $c000; "
          f"{free_high} more at ${ai_end:04x} to ${floor:04x}, not usable without a change to link.ld "
          f"(the stack has ${STACK_BYTES:02x} bytes from ${STACK:04x} down)")
    print(f"the start of a war: {len(cold)} of 6144 bytes; behind the ways: {len(late)} of 3072")
    for n in notes:
        print("films:", n)
    print(f"{len(banks)} of 64 banks", flush=True)


if __name__ == "__main__":
    main()
