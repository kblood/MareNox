#!/usr/bin/env python3
"""Run the view's cartridge in VICE for a few seconds, move the cursor with the joystick, and take pictures.

Usage: python c64/view/test.py [--out DIR]     (needs built/view.crt: run build.py first; x64sc and xvfb-run)

The joystick is port 2 at $DC00. The program reads it with the pins as they are: this test makes the five
joystick bits outputs ($DC02) and sets their values ($DC00), so the program sees the press. Nothing plays: VICE runs
with -sound. The pictures are written to DIR (default c64/view/shots) as PNG files."""
import argparse
import sys
import tempfile
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
LIB = HERE.parent / "lib"
sys.path.insert(0, str(LIB))

import vice  # noqa: E402  (c64/lib/vice.py)

UP, DOWN, LEFT, RIGHT, FIRE = 0x01, 0x02, 0x04, 0x08, 0x10
CIA_PORT_A, CIA_DDR_A = 0xDC00, 0xDC02


def press(v, bits):
    """The joystick with these directions pressed (bits from the list above); none when bits is 0."""
    v.poke(CIA_DDR_A, bytes([0x1F]))
    v.poke(CIA_PORT_A, bytes([0xFF & ~bits]))


def keep_running(v) -> None:
    """VICE stops the machine at each monitor command and runs on only after the exit command (go). So each read or write
    of the test is followed by go: the view keeps running between the test's steps."""
    for name in ("peek", "ram", "poke", "registers", "picture"):
        once = getattr(v, name)

        def then_go(*args, _once=once, **kwargs):
            out = _once(*args, **kwargs)
            v.go()
            return out

        setattr(v, name, then_go)


def map_symbols(path: Path) -> dict:
    """The data symbols of the linker's map: name to address (variables of the view, from the .bss and .data sections)."""
    import re
    found = {}
    pattern = re.compile(r"^\s*([0-9a-f]+)\s+[0-9a-f]+\s+[0-9a-f]+\s+\d+\s+.*:\((\.(?:bss|data|rodata|zp\.bss|zp\.data)\.\w+)\)")
    bare = re.compile(r"^\s*([0-9a-f]+)\s+[0-9a-f]+\s+[0-9a-f]+\s+\d+\s+(\w+)\s*$")   # zero-page symbols: no object named
    if path.exists():
        for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
            m = pattern.match(line)
            if m:
                found[m.group(2).split(".")[-1]] = int(m.group(1), 16)
                continue
            m = bare.match(line)
            if m and m.group(2) not in found:
                found[m.group(2)] = int(m.group(1), 16)
    return found


def state(v, symbols: dict, label: str) -> None:
    """One line: where the cursor, the view and the frame counter are now, and whether the raster moves."""
    parts = []
    for name in ("cx", "cy", "vx", "vy", "frame_flag", "sc_phase"):
        if name in symbols:
            parts.append(f"{name} {v.ram(symbols[name], 1)[0]}")
    raster = v.peek(0xD012, 1).hex()
    joy = v.peek(0xDC00, 1).hex()
    print(f"{label}: {' '.join(parts)} raster {raster} joystick port $DC00 {joy}", flush=True)


def dump(v, to: Path, prg: Path) -> None:
    """The state of the machine in text: the registers, the chips the program sets, and the program's first bytes in RAM."""
    lines = [f"registers PC/A/X/Y/SP {v.registers()}"]
    for name, at, n in (("VIC D011", 0xD011, 1), ("VIC D018", 0xD018, 1), ("VIC D016", 0xD016, 1), ("VIC D020", 0xD020, 1),
                        ("VIC D021", 0xD021, 1), ("VIC D012", 0xD012, 1), ("VIC D01A", 0xD01A, 1), ("VIC D015", 0xD015, 1),
                        ("CIA2 DD00", 0xDD00, 1), ("CIA1 DC0D", 0xDC0D, 1)):
        try:
            lines.append(f"{name} {v.peek(at, n).hex()}")
        except Exception as e:  # the monitor answers with a fault for some of them
            lines.append(f"{name} fault {e}")
    prg_bytes = prg.read_bytes()[2:] if prg.exists() else b""
    for name, at, n in (("STAGE $0340", 0x0340, 1), ("CPU $01", 0x0001, 1), ("HW stack $0110", 0x0110, 16),
                        ("RAM0801", 0x0801, 16), ("RAM2800", 0x2800, 16), ("RAM5000", 0x5000, 16), ("SCREEN", 0xC400, 16)):
        try:
            got = v.ram(at, n)
            want = prg_bytes[at - 0x0801:at - 0x0801 + n] if at >= 0x0801 else b""
            lines.append(f"{name} {got.hex()} {'same as prg' if got == want else 'DIFFERS from prg ' + want.hex()}")
        except Exception as e:
            lines.append(f"{name} fault {e}")
    boot = HERE / "built" / "cart" / "boot.bin"
    if boot.exists():
        b = boot.read_bytes()
        i = b.find(bytes([0xA9, 0x37, 0x85, 0x01, 0xA9, 0x87]))      # the copier in boot.s, as the boot code copies it to $0400
        if i >= 0:
            want = b[i:i + 0x100]
            got = v.ram(0x0400, 0x100)
            first = next((k for k in range(0x100) if got[k] != want[k]), None)
            lines.append(f"COPIER $0400 {'same as boot.bin' if first is None else f'DIFFERS first at ${0x400 + first:04x}: {got[first]:02x} not {want[first]:02x}'}")
            lines.append(f"COPIER $0400-$043F {got[:0x40].hex()}")
    symbols = map_symbols(HERE / "built" / "view.map")
    for name in ("frame_flag", "ev_idx", "pending", "vx", "vy", "sc_phase", "shown_on", "sh_on", "cur", "nxt", "moved"):
        if name in symbols:
            lines.append(f"var {name} at {symbols[name]:04x}: {v.ram(symbols[name], 8).hex()}")
    for name, at in (("IRQ vector $FFFE", 0xFFFE), ("KERNAL IRQ hook $0314", 0x0314), ("NMI $FFFA", 0xFFFA)):
        lines.append(f"{name}: {v.ram(at, 2).hex()}")
    (to / "diag.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
    print("\n".join(lines), flush=True)


def shot(v, to: Path, name: str) -> bytes:
    w, rows, colours = v.picture()
    data = vice.png(w, rows, colours)
    (to / f"{name}.png").write_bytes(data)
    print(f"picture {name}: {w} wide, {len(rows)} rows, {len(data)} bytes", flush=True)
    return data


def wait_stage(v, want: int, limit: float) -> float:
    """Waits until main() has written its stage (at $0340, see main.c) to `want`, or the limit in seconds has passed."""
    start, last = time.time(), -10.0
    while time.time() - start < limit:
        if v.ram(0x0340, 1)[0] >= want:
            break
        if time.time() - start - last >= 10:            # a line every 10 s: where the CPU is, and whether the raster moves
            last = time.time() - start
            print(f"  {last:5.1f} s: stage {v.ram(0x0340, 1)[0]}, PC/A/X/Y/SP {v.registers()}, raster {v.peek(0xD012, 1).hex()}", flush=True)
        time.sleep(1)
    return time.time() - start


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--out", default=str(HERE / "shots"))
    args = parser.parse_args()
    crt = HERE / "built" / "view.crt"
    if not crt.exists():
        print("no built/view.crt: run build.py first", file=sys.stderr)
        return 2
    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        rom_dir = Path(tmp)
        vice.roms(rom_dir)
        v = vice.Vice(crt, rom_dir, more=("-sound",), system="-pal")
        keep_running(v)
        try:
            time.sleep(20)                              # the boot, the copy, the start-up of the view (no polling: it stalled VICE)
            dump(v, out, HERE / "built" / "view.prg")
            shot(v, out, "01-start")
            symbols = map_symbols(HERE / "built" / "view.map")
            state(v, symbols, "before right")
            press(v, RIGHT)                             # the cursor walks right, then the view scrolls
            time.sleep(6)
            state(v, symbols, "after right")
            press(v, DOWN)                              # then down
            time.sleep(4)
            press(v, 0)
            time.sleep(1)
            shot(v, out, "02-moved")
            press(v, LEFT)
            time.sleep(4)
            press(v, UP)
            time.sleep(4)
            press(v, 0)
            time.sleep(2)
            shot(v, out, "03-later")
            state(v, symbols, "end")
        finally:
            v.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
