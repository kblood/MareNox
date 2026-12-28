#!/usr/bin/env python3
"""Packs a scene for the C64 story program: its pictures, and the schedule of the cuts between them (step 1).

Usage: python c64/story/pack.py SCENE [--lang da]

SCENE is a path or a name in scenes/ (as tools/scene.py reads it). Writes into built/pack/:
  bank-N.bin   the bytes of cartridge bank N (N = 3, 4, ...): one picture each, 10000 bytes: the bitmap (8000), the screen
               RAM (1000) and the colour RAM (1000). Bank 3 also holds the schedule at offset $2800 (see below).
  layout.json  the scene, the language, the pictures and their banks, the schedule (frame, bank, picture name).
  pictures are made by tools/scene.py (`Assets.picture`, the C64 colours chosen for each cell).

Schedule: 4 bytes an entry, in bank 3 at offset $2800 (window address $A800): the scene frame (PAL, 50 a second) at
which the picture comes, little endian; the bank of the picture; a byte of zero. The list ends with frame $FFFF.

Step 1 takes only `pic ... cut` lines (and `end`). Other lines (texts, parts, fades, sounds) are the next steps and stop
the pack with a message.

Bitmap layout, as the VIC sees it: cell (row, column) at (row * 40 + column) * 8; each cell's 8 lines are its 8 bytes.
Rows 0 to 18 (lines 0-151 of the picture): multicolour. Each byte is 4 dots of 2 bits: 00 = black ($D021), 01 = the upper
nibble of the screen RAM, 10 = the lower nibble, 11 = the colour RAM. Rows 19 to 24: hires; 1 = white (upper nibble), 0 = black.
"""
import argparse
import json
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
sys.path.insert(0, str(ROOT / "tools"))

import scene as S  # noqa: E402  (tools/scene.py: the reference for what a C64 shows)

FRAME_RATE = 50          # PAL frames a second
PIC_ROWS = 19            # 152 lines of multicolour picture
ROWS, COLS = 25, 40
BITMAP, SCREEN, COLOUR = 8000, 1000, 1000
PIC_BYTES = BITMAP + SCREEN + COLOUR
BLACK, WHITE = S.BLACK_IDX, S.WHITE_IDX
FIRST_BANK = 3           # the banks of the pictures; bank 3 holds the schedule too
SCHED_AT = 0x2800        # offset in bank 3
SCHED_END = 0xFFFF


def timeline(scene_arg, lang):
    rep = S.Report()
    scene = S.load_scene(scene_arg, rep)
    tl = S.compile_timeline(scene, lang, S.parse_picks("", scene["chooses"]))
    for msg in rep.errors:
        raise SystemExit(msg)
    return scene, tl


def cut_schedule(tl):
    """(frame, picture name) for each picture of the timeline. Step 1 takes cuts only."""
    out = []
    for ev in tl["events"]:
        if ev["op"] == "pic":
            if ev["trans"] != "cut":
                raise SystemExit(f"picture {ev['name']} {ev['trans']}: transitions come in step 3")
            out.append((round(ev["t"] * FRAME_RATE), ev["name"]))
        elif ev["op"] != "end":
            raise SystemExit(f"line '{ev['op']}': not in the program yet (step 1 takes pictures and cuts)")
    if not out:
        raise SystemExit("the scene has no picture")
    if out[0][0] != 0:
        raise SystemExit("the first picture must come at 0 s")
    return out


def pack_picture(screen):
    """The 10000 bytes of a picture's bank, from the 200 x 320 screen in the C64 colours (rows 152 on are black)."""
    idx = S.palette_index(screen)                       # 200 x 320 values 0 to 15
    dots = idx[:PIC_ROWS * 8, 0::2]                     # 152 x 160 multicolour dots
    if not np.array_equal(idx[:PIC_ROWS * 8, 1::2], dots):
        raise SystemExit("the picture is not double-wide: pictures come from scene.py's c64_picture")
    bitmap = bytearray(BITMAP)
    screen_ram = bytearray(SCREEN)
    colour_ram = bytearray(COLOUR)
    for r in range(PIC_ROWS):
        for c in range(COLS):
            cell = dots[r * 8:(r + 1) * 8, c * 4:(c + 1) * 4]
            used = sorted({int(v) for v in cell.ravel()} - {BLACK})
            if len(used) > 3:
                raise SystemExit(f"cell ({r}, {c}) has {len(used)} colours: a cell has black and up to three")
            code = {BLACK: 0}
            for k, v in enumerate(used):
                code[v] = k + 1
            at = r * COLS + c
            for y in range(8):
                byte = 0
                for x in range(4):
                    byte |= code[int(cell[y, x])] << (6 - 2 * x)
                bitmap[at * 8 + y] = byte
            screen_ram[at] = ((used[0] if len(used) > 0 else 0) << 4) | (used[1] if len(used) > 1 else 0)
            colour_ram[at] = used[2] if len(used) > 2 else 0
    for r in range(PIC_ROWS, ROWS):
        for c in range(COLS):
            at = r * COLS + c
            for y in range(8):
                cells = idx[r * 8 + y, c * 8:(c + 1) * 8]
                if not np.isin(cells, (BLACK, WHITE)).all():
                    raise SystemExit(f"text row {r} has a colour other than black and white")
                bitmap[at * 8 + y] = int(np.packbits(cells == WHITE)[0])
            screen_ram[at] = (WHITE << 4) | BLACK
    return bytes(bitmap + screen_ram + colour_ram)


def schedule_bytes(sched, bank_of):
    out = bytearray()
    for frame, name in sched:
        out += frame.to_bytes(2, "little") + bytes([bank_of[name], 0])
    out += SCHED_END.to_bytes(2, "little") + bytes(2)
    return bytes(out)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("scene")
    ap.add_argument("--lang", choices=S.LANGS, default="da")
    args = ap.parse_args()
    scene, tl = timeline(args.scene, args.lang)
    sched = cut_schedule(tl)
    names = []
    for _, name in sched:
        if name not in names:
            names.append(name)
    bank_of = {name: FIRST_BANK + k for k, name in enumerate(names)}
    if len(names) > 16:
        raise SystemExit("more than 16 pictures: the program's schedule is for 16 pictures (step 1)")
    assets = S.Assets(S.Report())
    out = HERE / "built" / "pack"
    out.mkdir(parents=True, exist_ok=True)
    for name in names:
        data = pack_picture(assets.picture(name).copy())
        assert len(data) == PIC_BYTES
        bank = bytes(data)
        if bank_of[name] == FIRST_BANK:
            bank += bytes(SCHED_AT - len(bank)) + schedule_bytes(sched, bank_of)
        (out / f"bank-{bank_of[name]}.bin").write_bytes(bank)
        print(f"picture {name} in bank {bank_of[name]}")
    layout = {"scene": str(Path(args.scene).resolve()), "lang": args.lang, "title": scene["name"],
              "banks": bank_of, "schedule": [[f, n] for f, n in sched]}
    (out / "layout.json").write_text(json.dumps(layout, indent=1), encoding="utf-8")
    print(f"schedule {[(f, n) for f, n in sched]}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
