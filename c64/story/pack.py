#!/usr/bin/env python3
"""Packs one frame of a scene for the C64 story program: a picture with its text, as bytes for the cartridge.

Usage: python c64/story/pack.py [SCENE] [--lang da] [--say N]

SCENE is a name in scenes/ (default intro). --say N takes the N-th `say` line of the scene (0 = the first) and the
picture that is on the screen at that line; the text is drawn in full, as tools/scene.py draws it when it is written.
The picture comes from tools/scene.py (`Assets.picture`, the C64 colours chosen for each cell).

Output in built/pack/ (under c64/story):
  pic.bin     10000 bytes, one bank of the cartridge: the bitmap (8000: 19 multicolour rows, then 6 hires rows of text),
              the screen RAM (1000) and the colour RAM (1000). The program copies each to its place.
  frame.png   the expected screen, 320 x 200, as scene.py gives it (for comparing with the VICE picture).

Layout of the bitmap, as the VIC sees it: cell (row, column) at (row * 40 + column) * 8; each cell's 8 lines are its 8 bytes.
Rows 0 to 18 (lines 0-151 of the picture): multicolour. Each byte is 4 dots of 2 bits: 00 = black ($D021), 01 = the upper
nibble of the screen RAM, 10 = the lower nibble, 11 = the colour RAM. Rows 19 to 24: hires, 1 = white (upper nibble), 0 = black.
"""
import argparse
import sys
from pathlib import Path

import numpy as np
from PIL import Image

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
sys.path.insert(0, str(ROOT / "tools"))

import scene as S  # noqa: E402  (tools/scene.py: the reference for what a C64 shows)

PIC_ROWS = 19            # 152 lines of multicolour picture
TEXT_ROW0 = PIC_ROWS     # 19 to 24: hires rows, text at the lines 160 to 199 (row 19 is black)
ROWS, COLS = 25, 40
BITMAP, SCREEN, COLOUR = 8000, 1000, 1000
BLACK, WHITE = S.BLACK_IDX, S.WHITE_IDX


def frame_for(name, lang, say_no):
    """The scene's picture and the text of its say number `say_no`, as tools/scene.py makes them. Returns (screen, lines)."""
    rep = S.Report()
    scene = S.load_scene(name, rep)
    tl = S.compile_timeline(scene, lang, S.parse_picks("", scene["chooses"]))
    pic, lines = None, None
    said = -1
    for ev in tl["events"]:
        if ev["op"] == "pic":
            pic = ev["name"]
        elif ev["op"] == "say":
            said += 1
            if said == say_no:
                lines = ev["lines"]
                break
    if pic is None or lines is None:
        raise SystemExit(f"scene {name}: no picture and say number {say_no} before its end")
    assets = S.Assets(rep)
    screen = assets.picture(pic).copy()      # 200 x 320 RGB in the C64 colours; rows 152 to 199 are black
    slots = S.TEXT_SLOTS[len(lines)]
    for i, line in enumerate(lines):
        S.draw_text(screen, S.centred_x(line), slots[i], line, WHITE)
    for msg in rep.errors:
        raise SystemExit(msg)
    return screen, pic, lines


def pack(screen):
    """The 10000 bytes of the bank, from the 200 x 320 screen in the C64 colours."""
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
    for r in range(TEXT_ROW0, ROWS):
        for c in range(COLS):
            at = r * COLS + c
            for y in range(8):
                cells = idx[r * 8 + y, c * 8:(c + 1) * 8]
                if not np.isin(cells, (BLACK, WHITE)).all():
                    raise SystemExit(f"text row {r} has a colour other than black and white")
                bitmap[at * 8 + y] = int(np.packbits(cells == WHITE)[0])
            screen_ram[at] = (WHITE << 4) | BLACK
    return bytes(bitmap + screen_ram + colour_ram)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("scene", nargs="?", default="intro")
    ap.add_argument("--lang", choices=S.LANGS, default="da")
    ap.add_argument("--say", type=int, default=0)
    args = ap.parse_args()
    screen, pic, lines = frame_for(args.scene, args.lang, args.say)
    data = pack(screen)
    out = HERE / "built" / "pack"
    out.mkdir(parents=True, exist_ok=True)
    (out / "pic.bin").write_bytes(data)
    Image.fromarray(screen).save(out / "frame.png")
    print(f"picture {pic}, text {lines!r}")
    print(f"wrote {out / 'pic.bin'} ({len(data)} bytes)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
