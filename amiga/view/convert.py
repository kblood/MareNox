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
import re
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


# ---- the war: units in eight directions, buildings, grounds with their dim picture for the fog ----
UNIT_ORDER = ["mote", "spark", "stilt", "lance", "watcher", "relay", "hauler", "trooper", "bulwark", "petrel", "mender", "hopper",
              "borer", "rider", "ox", "thrower", "mole", "whisper"]           # the NOX_U_* kinds of core/tables.h
BLD_ORDER = ["core", "mast", "petals", "hive", "foundry", "lattice", "thorn", "glass", "landing", "panels", "refinery", "barracks",
             "bay", "pad", "gatekeeper", "driver", "minehead", "shaft", "kettle", "burrow", "yard", "den", "nailer", "hammer"]
BLD_FRAMES = (4, 5)                           # the two done pictures of the eight (docs/ART.md): the light moves between them
WAR_GROUNDS = ["dust", "sand", "dark", "rock", "boulder", "rim", "ice"]          # NOX_G_* in this order; boulder is an overlay
DIRS = [("col", 2, False), ("col", 3, False), ("col", 4, False), ("col", 3, True),   # 0 E, 1 SE, 2 S, 3 SW
        ("col", 2, True), ("col", 1, True), ("col", 0, False), ("col", 1, False)]    # 4 W, 5 NW, 6 N, 7 NE


def side_of_unit(i):
    return SIDES[i // 6]


def side_of_bld(i):
    return SIDES[i // 8]


def core_table(name):
    text = (ROOT / "core" / "tables.c").read_text()
    body = re.search(r"const nox_u8 %s\[\d+\] = \{(.*?)\};" % name, text, re.S).group(1)
    return [int(v) for v in re.findall(r"\d+", body)]


def cell_rect(img, x0, y0, w16, h16, pal, report, name):
    rows = []
    for y in range(h16):
        row = []
        for x in range(w16):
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


def mirror(rows):
    return [list(reversed(row)) for row in rows]


def planes_of(rows, width_words):
    """Planes of a block as flat words: five lists of height*width_words words, row by row; and the mask the same way."""
    height = len(rows)
    dots = width_words * 16
    planes = [[0] * (height * width_words) for _ in range(PLANES)]
    mask = [0] * (height * width_words)
    for y, row in enumerate(rows):
        for x in range(dots):
            visible, index = row[x]
            word, bit = y * width_words + x // 16, 15 - x % 16
            if visible:
                mask[word] |= 1 << bit
            for p in range(PLANES):
                if (index >> p) & 1:
                    planes[p][word] |= 1 << bit
    return planes, mask


def dim_index(pal):
    """For each colour: the nearest colour of the palette to half its brightness (the fog's colour)."""
    return [nearest(tuple(round(v * 0.5) for v in c), pal)[0] for _, c in pal]


def war(war_out):
    pal = palette()
    report = {"mixed": 0, "off_palette": 0}
    dim = dim_index(pal)
    lines = ['/* Made by amiga/view/convert.py for the war from art/ and art/palette.json. Do not edit. */',
             '#include "../../core/nox_types.h"', "",
             "/* grounds 0..6 as NOX_G_*: planes of the tile; ground_dim: the same darker for the fog; boulder is an overlay */"]
    grounds, dims = [], []
    for g in WAR_GROUNDS:
        sheet = Image.open(ART / "ground" / "fine" / (g + ".png")).convert("RGBA")
        rows = cell_rect(sheet, 0, 0, 16, 16, pal, report, g)
        grounds.append(planes_of(rows, 1))            # planes and mask: boulder's mask is the overlay's
        dimmed = [[(v, dim[i] if v else 0) for v, i in row] for row in rows]
        dims.append(planes_of(dimmed, 1)[0])          # the fog's picture of the ground (boulder: of its overlay)
    units_p, units_m = [], []
    for name in UNIT_ORDER:
        side = side_of_unit(UNIT_ORDER.index(name))
        sheet = Image.open(ART / side / "fine" / "units" / (name + ".png")).convert("RGBA")
        per_dir_p, per_dir_m = [], []
        for d in range(8):
            _, col, flip = DIRS[d]
            frames_p, frames_m = [], []
            for row_i in (0, 1):                   # move a, move b
                rows = cell_rect(sheet, col * 32, row_i * 32, 16, 16, pal, report, name)
                if flip:
                    rows = mirror(rows)
                p, m = planes_of(rows, 1)
                frames_p.append(p)
                frames_m.append(m)
            per_dir_p.append(frames_p)
            per_dir_m.append(frames_m)
        units_p.append(per_dir_p)
        units_m.append(per_dir_m)
    blds_p, blds_m = [], []
    widths = core_table("nox_b_w")
    heights = core_table("nox_b_h")
    for k, name in enumerate(BLD_ORDER):
        side = side_of_bld(k)
        sheet = Image.open(ART / side / "fine" / "buildings" / (name + ".png")).convert("RGBA")
        wide, high = widths[k], heights[k]
        if sheet.size[0] != 8 * wide * 32 or sheet.size[1] != high * 32:
            sys.exit("%s: the sheet is %s, not %d x %d tiles of 8 pictures" % (name, sheet.size, wide, high))
        frames_p, frames_m = [], []
        for f in BLD_FRAMES:
            rows = cell_rect(sheet, f * wide * 32, 0, wide * 16, high * 16, pal, report, name)
            p, m = planes_of(rows, wide)
            frames_p.append(p)
            frames_m.append(m)
        blds_p.append(frames_p)
        blds_m.append(frames_m)
    day = [ocs(c) for _, c in pal]
    night = [ocs(tuple(round(v * NIGHT) for v in c)) for _, c in pal]

    def emit_flat(name, dims_s, data):
        """The array with its braces nested as its dimensions: no partly braced initialiser (-Wmissing-braces)."""
        sizes = [int(d) for d in re.findall(r"\d+", dims_s)]

        def nest(values, depth):
            if depth == len(sizes) - 1:
                return "{" + ", ".join("0x%04X" % v for v in values) + "}"
            step = len(values) // sizes[depth]
            return "{\n" + ",\n".join(nest(values[i * step:(i + 1) * step], depth + 1) for i in range(sizes[depth])) + "}"
        assert len(data) == eval("*".join(str(x) for x in sizes)), name
        return "const nox_u16 %s%s = %s;" % (name, dims_s, nest(data, 0))

    gp = [g[0] for g in grounds]
    gm = [g[1] for g in grounds]
    lines.append(emit_flat("ground_planes", "[7][5][16]", [v for g in gp for pl in g for v in pl]))
    lines.append(emit_flat("ground_mask", "[7][16]", [v for m in gm for v in m]))
    lines.append(emit_flat("ground_dim", "[7][5][16]", [v for d in dims for pl in d for v in pl]))
    lines.append("/* units: [kind][direction][move a or b] (planes: five of 16 words; mask: 16 words) */")
    lines.append(emit_flat("unit_planes", "[%d][8][2][5][16]" % len(units_p),
                           [v for u in units_p for d in u for f in d for pl in f for v in pl]))
    lines.append(emit_flat("unit_masks", "[%d][8][2][16]" % len(units_m),
                           [v for u in units_m for d in u for f in d for v in f]))
    lines.append("/* buildings: [kind][done picture 1 or 2], planes of wide words x high*16 lines, padded to 3 x 32 */")
    flat_bp, flat_bm = [], []
    for k in range(len(BLD_ORDER)):
        for f in range(2):
            pl = blds_p[k][f]
            for plane in pl:
                flat_bp += plane + [0] * (96 - len(plane))
            flat_bm += blds_m[k][f] + [0] * (96 - len(blds_m[k][f]))
    lines.append(emit_flat("bld_planes", "[%d][2][5][96]" % len(BLD_ORDER), flat_bp))
    lines.append(emit_flat("bld_masks", "[%d][2][96]" % len(BLD_ORDER), flat_bm))
    lines.append(emit_flat("palette_day", "[32]", day))
    lines.append(emit_flat("palette_night", "[32]", night))
    war_out.write_text("\n".join(lines) + "\n")
    print("war art: %d grounds, %d unit kinds in 8 directions, %d buildings; blocks not uniform: %d; largest palette distance: %d"
          % (len(WAR_GROUNDS), len(units_p), len(BLD_ORDER), report["mixed"], report["off_palette"]))


if __name__ == "__main__":
    if len(sys.argv) not in (2, 3):
        sys.exit(__doc__)
    main(Path(sys.argv[1]))
    if len(sys.argv) == 3:
        war(Path(sys.argv[2]))
