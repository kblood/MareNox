#!/usr/bin/env python3
"""Pictures of the fine set for the Amiga view: 16 x 16 tiles and units in five bitplanes, the palette in OCS
(12 bits: 4 per channel), a night palette, and a demo map of ground tiles. Written as C in amiga/built/art.c.

The fine set draws every 2 x 2 block of dots in one colour (docs/ART.md), so the half of each picture is exact:
the top left dot of each block is the colour of the block. Every block is checked; a block that is not uniform
is reported.

  python amiga/view/convert.py <out.c>
"""
import json
import random
import sys
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
ART = ROOT / "art"
SIDES = ["quorum", "mandate", "remnant"]
# The opaque grounds of docs/GROUND.md, one tile each: the first tile (column 0, row 0) of its sheet. The sheets of
# boulder, scorch and wall are overlays with transparent parts that need ground under them, so the demo leaves them out.
GROUNDS = ["dust", "sand", "dark", "rock", "rim", "ice"]
WEIGHTS = [40, 20, 6, 10, 6, 3]              # the demo map only: how often each ground comes
MAP_SIZE = 64                                 # tiles, as GAME.md says a map is
PLANES = 5
NIGHT = 0.5                                   # brightness of the night colours


def palette():
    colours = json.loads((ART / "palette.json").read_text())["colours"]
    out = []
    for name, hexcode in colours.items():
        out.append((name, tuple(int(hexcode[i:i + 2], 16) for i in (1, 3, 5))))
    if len(out) != 32:
        sys.exit("the palette has %d colours, not 32" % len(out))
    return out


def ocs(rgb):
    """One 12-bit OCS colour from 8-bit channels (round to 4 bits)."""
    r, g, b = (round(v * 15 / 255) for v in rgb)
    return (r << 8) | (g << 4) | b


def nearest(rgb, pal):
    best, best_d = 0, 10 ** 9
    for i, (_, c) in enumerate(pal):
        d = sum((a - b) ** 2 for a, b in zip(rgb, c))
        if d < best_d:
            best, best_d = i, d
    return best, best_d


def halve(path, pal, report):
    """Returns a list of 16 rows, each a list of 16 (alpha-visible, palette index) pairs."""
    img = Image.open(path).convert("RGBA")
    return cell(img, 0, 0, pal, report, path.name)


def cell(img, x0, y0, pal, report, name):
    rows = []
    for y in range(16):
        row = []
        for x in range(16):
            blocks = [img.getpixel((x0 + 2 * x + dx, y0 + 2 * y + dy)) for dx in (0, 1) for dy in (0, 1)]
            if len(set(blocks)) != 1:
                report["mixed"] += 1
            r, g, b, a = blocks[0]
            if a == 0:
                row.append((False, 0))
                continue
            index, dist = nearest((r, g, b), pal)
            report["off_palette"] = max(report["off_palette"], dist)
            row.append((True, index))
        rows.append(row)
    return rows


def plane_words(rows):
    """Five planes, one word per row each: bit 15 is the left dot."""
    planes = []
    for p in range(PLANES):
        words = []
        for row in rows:
            w = 0
            for x, (_, index) in enumerate(row):
                if (index >> p) & 1:
                    w |= 1 << (15 - x)
            words.append(w)
        planes.append(words)
    return planes


def mask_words(rows):
    words = []
    for row in rows:
        w = 0
        for x, (visible, _) in enumerate(row):
            if visible:
                w |= 1 << (15 - x)
        words.append(w)
    return words


def c_array(name, dims, values):
    dims_s = "".join("[%d]" % d for d in dims)
    flat = []
    def emit(v, depth):
        if depth == len(dims) - 1:
            return "{" + ", ".join("0x%04X" % x for x in v) + "}"
        return "{\n" + ",\n".join(emit(sub, depth + 1) for sub in v) + "}"
    return "const nox_u16 %s%s = %s;\n" % (name, dims_s, emit(values, 0))


def main(out):
    pal = palette()
    report = {"mixed": 0, "off_palette": 0}
    grounds = []
    for g in GROUNDS:
        grounds.append(plane_words(halve(ART / "ground" / "fine" / (g + ".png"), pal, report)))
    units, masks, unit_names = [], [], []
    for side in SIDES:
        for path in sorted((ART / side / "fine" / "units").glob("*.png")):
            sheet = Image.open(path).convert("RGBA")
            frames_p, frames_m = [], []
            for frame_row in (0, 1):                  # move a, move b; column 0 is north
                rows = cell(sheet, 0, frame_row * 32, pal, report, path.name)
                frames_p.append(plane_words(rows))
                frames_m.append(mask_words(rows))
            units.append(frames_p)
            masks.append(frames_m)
            unit_names.append("%s-%s" % (side, path.stem))
    day = [ocs(c) for _, c in pal]
    night = [ocs(tuple(round(v * NIGHT) for v in c)) for _, c in pal]
    rng = random.Random(1989)
    pool = [i for i, w in enumerate(WEIGHTS) for _ in range(w)]
    world = [[pool[rng.randrange(len(pool))] for _ in range(MAP_SIZE)] for _ in range(MAP_SIZE)]
    lines = [
        "/* Made by amiga/view/convert.py from art/ and art/palette.json. Do not edit. */",
        '#include "view.h"',
        "",
        "/* the units: %s */" % ", ".join(unit_names),
        c_array("ground_planes", [len(GROUNDS), PLANES, 16], grounds),
        c_array("unit_planes", [len(units), 2, PLANES, 16], units),
        c_array("unit_masks", [len(masks), 2, 16], masks),
        c_array("palette_day", [32], day),
        c_array("palette_night", [32], night),
        "const nox_u8 world_map[%d][%d] = {\n%s\n};" % (
            MAP_SIZE, MAP_SIZE, ",\n".join("{" + ",".join(str(v) for v in row) + "}" for row in world)),
        "",
    ]
    out.write_text("\n".join(lines))
    names = "%s ground tiles, %d units, palette colours %s" % (len(grounds), len(units), ", ".join(n for n, _ in pal[:4]))
    print("%s; blocks not uniform: %d; largest palette distance: %d" % (names, report["mixed"], report["off_palette"]))


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main(Path(sys.argv[1]))
