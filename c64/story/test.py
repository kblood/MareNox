#!/usr/bin/env python3
"""Run the story cartridge in VICE for a while, without sound, and take eight pictures of the screen.

Usage: python c64/story/test.py [--out DIR]     (needs built/story.crt: run build.py first; x64sc and xvfb-run)

Writes DIR/NN-<seconds>.png (default DIR: c64/story/shots) and DIR/diag.txt: the VIC registers, and whether the bitmap, the
screen RAM and the packed picture in built/pack/pic.bin are the same in the machine. VICE runs with -sound: nothing plays."""
import argparse
import sys
import tempfile
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
LIB = HERE.parent / "lib"
sys.path.insert(0, str(LIB))

import vice  # noqa: E402  (c64/lib/vice.py)

SHOTS = 8
FIRST_AT = 12.0        # seconds after VICE starts: the boot, the copy, the first frame
EVERY = 2.0            # seconds between the pictures


def keep_running(v) -> None:
    """VICE stops the machine at each monitor command: each read or write is followed by go, so the program keeps running."""
    for name in ("peek", "ram", "poke", "registers", "picture"):
        once = getattr(v, name)

        def then_go(*args, _once=once, **kwargs):
            out = _once(*args, **kwargs)
            v.go()
            return out

        setattr(v, name, then_go)


def dump(v, to: Path) -> None:
    """The VIC and CIA values the program sets, and the copy of the picture in memory."""
    pic = (HERE / "built" / "pack" / "pic.bin").read_bytes()
    lines = [f"registers PC/A/X/Y/SP {v.registers()}"]
    for name, at in (("VIC D011", 0xD011), ("VIC D016", 0xD016), ("VIC D018", 0xD018), ("VIC D020", 0xD020),
                     ("VIC D021", 0xD021), ("VIC D012", 0xD012), ("CIA2 DD00", 0xDD00), ("CIA2 DD02", 0xDD02)):
        lines.append(f"{name} {v.peek(at, 1).hex()}")
    bitmap = v.ram(0x2000, 8000)
    screen = v.ram(0x0400, 1000)
    lines.append(f"bitmap $2000 {'same as pic.bin' if bitmap == pic[:8000] else 'DIFFERS from pic.bin'}")
    lines.append(f"screen $0400 {'same as pic.bin' if screen == pic[8000:9000] else 'DIFFERS from pic.bin'}")
    if bitmap != pic[:8000]:
        first = next(k for k in range(8000) if bitmap[k] != pic[k])
        lines.append(f"  first bitmap difference at +{first}: {bitmap[first]:02x} not {pic[first]:02x}")
    (to / "diag.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
    print("\n".join(lines), flush=True)


def shot(v, to: Path, name: str) -> None:
    w, rows, colours = v.picture()
    data = vice.png(w, rows, colours)
    (to / f"{name}.png").write_bytes(data)
    print(f"picture {name}: {w} wide, {len(rows)} rows, {len(data)} bytes", flush=True)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--out", default=str(HERE / "shots"))
    args = parser.parse_args()
    crt = HERE / "built" / "story.crt"
    if not crt.exists():
        print("no built/story.crt: run build.py first", file=sys.stderr)
        return 2
    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        rom_dir = Path(tmp)
        vice.roms(rom_dir)
        v = vice.Vice(crt, rom_dir, more=("-sound",), system="-pal")
        keep_running(v)
        try:
            time.sleep(FIRST_AT)
            dump(v, out)
            for k in range(SHOTS):
                if k:
                    time.sleep(EVERY)
                shot(v, out, f"{k + 1:02d}-{FIRST_AT + k * EVERY:04.1f}s")
        finally:
            v.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
