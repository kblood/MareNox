#!/usr/bin/env python3
"""Everything the program reads, in one file: pc/built/MARENOX.DAT ("NOXP", number, then name 16, offset, size; see base.c).
Here: the colours and the letters. pack_art.py, pack_sound.py and pack_story.py each have files() -> {name: bytes}.
Usage: python pc/pack.py [art] [sound] [story]     only these parts (the rest is left out): quicker while you work"""
import importlib
import json
import struct
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
sys.path[:0] = [str(HERE), str(ROOT / "tools")]
TEAM = {0: ("#0c3a4a", "#1f93a8", "#6fe3ea", "#d8fbff"), 1: ("#7a3b10", "#d07a1a", "#ffc648", "#ffedb0"), 2: ("#14452a", "#2f8a45", "#5cc45a", "#c8f5b0")}
SEEN = 0.5                                # how much is left of a colour where nobody looks now


# the PC's capital A-ring: the shared font's one is a plain A with a one-dot ring (Aben slette read as Aben). Only this program's font.
RING_A = ("..##....", ".#..#...", "..##....", ".#..#...", ".####...", ".#..#...", ".#..#...", "........")
# the PC's small ae: the shared one reads as an e (a stroke missing). Rows 2 to 6 of the 8 x 8 cell, 7 dots wide (columns 1 to 7),
# and its own advance of 8 dots (ADVANCE below); the other letters draw 6 dots a letter. Only this program's font.
# Rows as given: the two dots left of the shared middle column are the a, the rest is the e.
AE_LOWER = (".##.##.", "...#..#", ".######", "#..#...", ".##.###")
# the PC's small p: the shared one has its bowl in rows 2 to 4 and stops at row 6, so it reads as a capital P ("Pauser"). Rows 2 to 7
# like the q beside it: bowl in rows 2 to 5, the stem down to the descender in row 7. Only this program's font.
P_LOWER = ("####.", "#...#", "#...#", "####.", "#....", "#....")
# the PC's capital O-slash: the shared one is a 0 with a stroke inside its oval, so it reads as a 0 ("Øje 100" read as "0je 100").
# Here the stroke runs out of the oval at both ends (a dot above on the right, a dot below on the left); 8 rows, columns as the shared font.
O_SLASH = (".###.#", "#...#", "#...#", "#..##", "#.#.#", "##..#", ".###.", "#....")
# the advance of each letter in dots, in GLYPH_ORDER; the others are 6 (base.c's txt, txt_w)
ADVANCE = {"æ": 8}
DEFAULT_ADVANCE = 6


def base():
    import numpy as np
    from board import NIGHT_COLOURS
    from scene import FONT, GLYPH_ORDER
    FONT = dict(FONT)
    FONT["Å"] = np.array([[c == "#" for c in row] for row in RING_A], dtype=bool)
    ae = np.zeros((8, 8), dtype=bool)
    for y, row in enumerate(AE_LOWER):
        for x, c in enumerate(row):
            ae[2 + y, 1 + x] = c == "#"
    FONT["æ"] = ae
    pp = np.zeros((8, 8), dtype=bool)
    for y, row in enumerate(P_LOWER):
        for x, c in enumerate(row):
            pp[2 + y, 1 + x] = c == "#"
    FONT["p"] = pp
    oz = np.zeros((8, 8), dtype=bool)
    for y, row in enumerate(O_SLASH):
        for x, c in enumerate(row):
            oz[y, x] = c == "#"
    FONT["Ø"] = oz
    rgb = lambda t: tuple(bytes.fromhex(t[1:]))
    day = list(json.loads((ROOT / "art" / "palette.json").read_text())["colours"].values())
    night = [NIGHT_COLOURS.get(c, c) for c in day]
    pal = [(0, 0, 0)] * 256
    pal[1:33], pal[33:65] = map(rgb, day), map(rgb, night)
    pal[65:97] = [tuple(int(SEEN * v) for v in rgb(c)) for c in day]
    pal[97:129] = [tuple(int(SEEN * v) for v in rgb(c)) for c in night]
    for side, four in TEAM.items():
        pal[129 + 4 * side:133 + 4 * side] = map(rgb, four)
    left = min(x for g in FONT.values() for x in range(8) if g[:, x].any())
    font = b"".join(bytes(sum(0x80 >> x - left for x in range(left, 8) if FONT[c][y, x]) for y in range(8)) for c in GLYPH_ORDER)
    adv = bytes(ADVANCE.get(c, DEFAULT_ADVANCE) for c in GLYPH_ORDER)
    return {"palette": b"".join(map(bytes, pal)), "font": font, "fontadv": adv}


def main():
    files, want = base(), sys.argv[1:]
    for part in ("art", "sound", "story"):
        if (HERE / f"pack_{part}.py").exists() and (not want or part in want):
            new = importlib.import_module(f"pack_{part}").files()
            assert not set(new) & set(files), f"pack_{part}: a name is taken"
            files |= new
    assert all(len(n.encode()) < 16 for n in files), "names have at most 15 letters"
    at, table, body = 8 + 24 * len(files), b"", b""
    for name, data in files.items():
        table += name.encode().ljust(16, b"\0") + struct.pack("<II", at + len(body), len(data))
        body += data + bytes(-len(data) % 4)
    out = HERE / "built" / "MARENOX.DAT"
    out.parent.mkdir(exist_ok=True)
    out.write_bytes(b"NOXP" + struct.pack("<I", len(files)) + table + body)
    print(f"{out.name}: {len(files)} files, {at + len(body)} bytes")


if __name__ == "__main__":
    main()
