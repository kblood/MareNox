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
NIGHT = (0.45, 0.45, 0.65)                    # the night's share of each channel: dark and a little blue
# The panel, the pointer and the health bars lie in the same lines as the night and have the same 32 colours. The colours of
# their letters, marks and ground stay as they are, so that they can be read; a unit's lamps shine in the dark for the same reason.
NIGHT_LIT = ("night", "steel3", "white", "cyan2", "amber1", "amber2", "red0", "red1", "green1", "helium1")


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


# The side colours: pc/pack.py TEAM, the four dots of a side's picture (team0..team3, dark to light). The pictures keep
def night_of(pal):
    """The 32 colours of the night, from the (name, colour) pairs the screen shows by day."""
    return [ocs(c if name in NIGHT_LIT else tuple(round(v * k) for v, k in zip(c, NIGHT))) for name, c in pal]


# the team dots as palette entries 28..31 (art/palette.json order, 0 based); side_palette() gives each side its own.
TEAM = {
    "quorum": ("#0c3a4a", "#1f93a8", "#6fe3ea", "#d8fbff"),
    "mandate": ("#7a3b10", "#d07a1a", "#ffc648", "#ffedb0"),
    "remnant": ("#14452a", "#2f8a45", "#5cc45a", "#c8f5b0"),
}
TEAM_FIRST = 28
NEAR = 60                                     # RGB distance: a side colour this near a palette colour takes that colour


def side_palette(pal):
    """Returns (out, maps): out is the palette the screen shows (the 28 colours of the palette, and the team entries
    that a side could not get from them, set to that side's colour); maps[side] is a list of 32 indexes: the team
    entries point at the side's colours, every other index stays. A side's colour takes the nearest of the 28 other
    colours when it is within NEAR and no colour of the same side has taken it; else the next free team entry. The
    team entries are free: no picture keeps a team dot (the pictures are made with maps)."""
    free = list(range(TEAM_FIRST, TEAM_FIRST + 4))
    out = list(pal)
    maps = {}
    for side in SIDES:
        table = list(range(32))
        used = set()
        for j, hexcode in enumerate(TEAM[side]):
            target = tuple(int(hexcode[i:i + 2], 16) for i in (1, 3, 5))
            best = min((i for i in range(TEAM_FIRST)), key=lambda i: sum((a - b) ** 2 for a, b in zip(target, pal[i][1])))
            dist = sum((a - b) ** 2 for a, b in zip(target, pal[best][1])) ** 0.5
            if dist <= NEAR and best not in used:
                index = best
            else:
                if not free:
                    sys.exit("the sides need more than four free palette entries")
                index = free.pop(0)
                out[index] = ("side-%s-%d" % (side, j), target)
            used.add(index)
            table[TEAM_FIRST + j] = index
        maps[side] = table
    return out, maps


def side_rows(rows, table):
    """The cells of a side's picture with its team dots taken to the side's colours (table from side_palette)."""
    return [[(v, table[i]) for v, i in row] for row in rows]


def side_dots(dots, table):
    """The same for the panel's dots (a byte each; 255 is transparent, left as it is)."""
    return [[table[i] if i < 32 else i for i in row] for row in dots]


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
    out_pal, maps = side_palette(pal)
    units, masks, unit_names = [], [], []
    for side in SIDES:
        for path in sorted((ART / side / "fine" / "units").glob("*.png")):
            sheet = Image.open(path).convert("RGBA")
            frames_p, frames_m = [], []
            for frame_row in (0, 1):                  # move a, move b; column 0 is north
                rows = side_rows(cell(sheet, 0, frame_row * 32, pal, report, path.name), maps[side])
                frames_p.append(plane_words(rows))
                frames_m.append(mask_words(rows))
            units.append(frames_p)
            masks.append(frames_m)
            unit_names.append("%s-%s" % (side, path.stem))
    day = [ocs(c) for _, c in out_pal]
    night = night_of(out_pal)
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
BLD_WORDS = 1520                              # the buildings' words a plane, all kinds (sum of w * h * 16); war.c has the same
BLD_ORDER = ["core", "mast", "petals", "hive", "foundry", "lattice", "thorn", "glass", "landing", "panels", "refinery", "barracks",
             "bay", "pad", "gatekeeper", "driver", "minehead", "shaft", "kettle", "burrow", "yard", "den", "nailer", "hammer"]
# The Amiga's steps of a building: the PC's frames 0 (foundation), 2 (walls: the half), 3 (nearly done), then the done picture
# (4). The PC's frame 1 is not kept, and the PC alternates 4 and 5 for the light; the Amiga keeps 4. The chip memory of the
# A1200 has no room for more (make.py gives its chip part 16 KB more for this). war.c STAGE_STEP maps the build's quarters.
BLD_FRAMES = (0, 2, 3, 4)
BLD_STEPS = len(BLD_FRAMES)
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
    out_pal, maps = side_palette(pal)
    report = {"mixed": 0, "off_palette": 0}
    dim = dim_index(out_pal)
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
    # the wall under a building (pc/view.c's S_WALL): 16 frames by the neighbours that hold the same building, 4 a row of 32 x 32
    # cells of the sheet. No dim picture for the fog: the chip memory of the A1200 has no room for it (war.c draws it in sight).
    walls = []
    wall_sheet = Image.open(ART / "ground" / "fine" / "wall.png").convert("RGBA")
    for f in range(16):
        rows = cell_rect(wall_sheet, (f % 4) * 32, (f // 4) * 32, 16, 16, pal, report, "wall")
        walls.append(planes_of(rows, 1))
    units_p, units_m = [], []
    for name in UNIT_ORDER:
        side = side_of_unit(UNIT_ORDER.index(name))
        sheet = Image.open(ART / side / "fine" / "units" / (name + ".png")).convert("RGBA")
        per_dir_p, per_dir_m = [], []
        for d in range(8):
            _, col, flip = DIRS[d]
            frames_p, frames_m = [], []
            for row_i in (0, 1):                   # move a, move b
                rows = side_rows(cell_rect(sheet, col * 32, row_i * 32, 16, 16, pal, report, name), maps[side])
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
            rows = side_rows(cell_rect(sheet, f * wide * 32, 0, wide * 16, high * 16, pal, report, name), maps[side])
            p, m = planes_of(rows, wide)
            frames_p.append(p)
            frames_m.append(m)
        blds_p.append(frames_p)
        blds_m.append(frames_m)
    day = [ocs(c) for _, c in out_pal]
    night = night_of(out_pal)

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

    def emit_file(name, dims_s, data):
        """A big table of the war: in the program (the war's test disks), or with WAR_ART_FILES only its room, which war.c
        fills from the disk's file art-<name>, so that the program is short to read when the machine is switched on."""
        big = b"".join(v.to_bytes(2, "big") for v in data)
        (war_out.parent / ("art-%s.bin" % name)).write_bytes(big)
        return "#ifdef WAR_ART_FILES\nnox_u16 %s%s;\n#else\n%s\n#endif" % (name, dims_s, emit_flat(name, dims_s, data))

    gp = [g[0] for g in grounds]
    gm = [g[1] for g in grounds]
    lines.append(emit_flat("ground_planes", "[7][5][16]", [v for g in gp for pl in g for v in pl]))
    lines.append(emit_flat("ground_mask", "[7][16]", [v for m in gm for v in m]))
    lines.append(emit_flat("ground_dim", "[7][5][16]", [v for d in dims for pl in d for v in pl]))
    wp = [w[0] for w in walls]
    wm = [w[1] for w in walls]
    lines.append("/* walls: 16 frames by the neighbours (war.c wall_frame): planes [frame][plane][16], mask [frame][16] */")
    lines.append(emit_flat("wall_planes", "[16][5][16]", [v for w in wp for pl in w for v in pl]))
    lines.append(emit_flat("wall_mask", "[16][16]", [v for m in wm for v in m]))
    lines.append("/* units: [kind][direction][move a or b] (planes: five of 16 words; mask: 16 words) */")
    lines.append(emit_file("unit_planes", "[%d][8][2][5][16]" % len(units_p),
                           [v for u in units_p for d in u for f in d for pl in f for v in pl]))
    lines.append(emit_file("unit_masks", "[%d][8][2][16]" % len(units_m),
                           [v for u in units_m for d in u for f in d for v in f]))
    # buildings: each kind takes wide * high * 16 words a plane (its own size, not the largest), kinds one after the other;
    # bld_off gives a kind's first word. Planes: [step][plane][word], masks: [step][word].
    sizes = [len(blds_p[k][0][0]) for k in range(len(BLD_ORDER))]
    offs = [sum(sizes[:k]) for k in range(len(BLD_ORDER))]
    total = sum(sizes)
    if total != BLD_WORDS:
        sys.exit("the buildings take %d words a plane, war.c has %d" % (total, BLD_WORDS))
    lines.append("/* buildings: the first word of each kind in the tables below */")
    lines.append(emit_flat("bld_off", "[%d]" % len(BLD_ORDER), offs))
    flat_bp, flat_bm = [], []
    for f in range(BLD_STEPS):
        for p in range(PLANES):
            for k in range(len(BLD_ORDER)):
                flat_bp += blds_p[k][f][p]
        for k in range(len(BLD_ORDER)):
            flat_bm += blds_m[k][f]
    lines.append("/* buildings: [step][plane][word] and [step][word]: the steps of BLD_FRAMES, the planes of wide x high*16 words */")
    lines.append(emit_file("bld_planes", "[%d][%d][%d]" % (BLD_STEPS, PLANES, BLD_WORDS), flat_bp))
    lines.append(emit_file("bld_masks", "[%d][%d]" % (BLD_STEPS, BLD_WORDS), flat_bm))
    lines.append(emit_flat("palette_day", "[32]", day))
    lines.append(emit_flat("palette_night", "[32]", night))
    war_out.write_text("\n".join(lines) + "\n")
    print("war art: %d grounds, %d unit kinds in 8 directions, %d buildings; blocks not uniform: %d; largest palette distance: %d"
          % (len(WAR_GROUNDS), len(units_p), len(BLD_ORDER), report["mixed"], report["off_palette"]))


# ---- the panel (amiga/game/panel.c): one file a side, and the words and font the panel's test reads ----
# A side's file (panel-<side>.bin): u8 count, then a record a picture:
#   u8 kind (0..17 a unit, 18 + b a building: the NOX_U_ / NOX_B_ numbers of core/tables.h; 100 + i an order icon),
#   u8 width, u8 height, width * height bytes, one a dot (a palette index, 255 transparent),
#   u8 length, glyphs of the English name; u8 length, glyphs of the Danish name (glyph numbers, amiga/disk/campaign_files.py).
# A unit is its move-a picture facing north, halved (a fine cell is 2 x 2 dots of one colour, docs/ART.md): 16 x 16.
# A building is its done picture (frame 4 of 8), shrunk to fit 24 x 20 with its shape kept (area average, nearest colour).
# The order icons are drawn here as shapes, not shrunk from anything.
PANEL_BLD_W, PANEL_BLD_H = 24, 20
PANEL_TRANSPARENT = 255
PANEL_ICON_BASE = 100
NOX_NUNITS = 18                               # units; buildings are 18 + their NOX_B_ number (core/tables.h)
ORDER_ICONS = ["stop", "attack", "fighters", "mine", "shaft", "aim", "field"]     # the order buttons of the panel, in this order
PANEL_SIDE_UNITS = {"quorum": UNIT_ORDER[0:6], "mandate": UNIT_ORDER[6:12], "remnant": UNIT_ORDER[12:18]}
PANEL_SIDE_BLDS = {"quorum": BLD_ORDER[0:8], "mandate": BLD_ORDER[8:16], "remnant": BLD_ORDER[16:24]}


def shrink(img, x0, y0, fw, fh, bw, bh, pal):
    """A picture of fw x fh dots at (x0, y0) of img, shrunk to bw x bh: each dot is the average of the visible dots of its
    block (the nearest colour of the palette), transparent when less than half of the block is visible."""
    rows = []
    for j in range(bh):
        ya, yb = y0 + j * fh // bh, y0 + (j + 1) * fh // bh
        row = []
        for i in range(bw):
            xa, xb = x0 + i * fw // bw, x0 + (i + 1) * fw // bw
            acc = [0, 0, 0]
            n = 0
            for y in range(ya, yb):
                for x in range(xa, xb):
                    r, g, b, a = img.getpixel((x, y))
                    if a:
                        acc[0] += r
                        acc[1] += g
                        acc[2] += b
                        n += 1
            if n * 2 < (xb - xa) * (yb - ya):
                row.append(PANEL_TRANSPARENT)
            else:
                row.append(nearest(tuple(v // n for v in acc), pal)[0])
        rows.append(row)
    return rows


def unit_dots(path, pal, report):
    """The move-a picture of a unit facing north: 16 x 16 dots (the fine cell halved)."""
    img = Image.open(path).convert("RGBA")
    rows = cell(img, 0, 0, pal, report, path.name)
    return [[index if visible else PANEL_TRANSPARENT for visible, index in row] for row in rows]


def building_dots(path, pal):
    """The done picture (frame 4 of 8, a row of frames): shrunk to fit PANEL_BLD_W x PANEL_BLD_H, the shape kept."""
    img = Image.open(path).convert("RGBA")
    frame_w = img.width // 8
    fw, fh = frame_w, img.height
    scale = min(PANEL_BLD_W / fw, PANEL_BLD_H / fh)
    bw, bh = max(1, round(fw * scale)), max(1, round(fh * scale))
    return shrink(img, 4 * frame_w, 0, fw, fh, bw, bh, pal)


def icon_dots(name):
    """An order button's picture, 16 x 16, drawn as shapes in the palette's colours (indices from palette())."""
    # palette indices (the order of art/palette.json): black 0, white 7, steel1 4, steel3 6, amber2 18,
    # red0 19, red1 20, cyan1 14, cyan2 15
    black, white, steel, amber, red0, red1, cyan1, cyan2 = 0, 7, 4, 18, 19, 20, 14, 15
    import math
    dots = [[PANEL_TRANSPARENT] * 16 for _ in range(16)]
    def put(x, y, c):
        if 0 <= x < 16 and 0 <= y < 16:
            dots[y][x] = c
    def disc(r, c):
        for y in range(16):
            for x in range(16):
                d = (x - 7.5) ** 2 + (y - 7.5) ** 2
                if d <= r * r:
                    put(x, y, c)
    def ring(r, c):
        for y in range(16):
            for x in range(16):
                d = (x - 7.5) ** 2 + (y - 7.5) ** 2
                if (r - 1.2) ** 2 <= d <= (r + 0.4) ** 2:
                    put(x, y, c)
    if name == "stop":
        disc(7.2, red1)
        ring(7.2, black)
        for y in range(5, 11):
            for x in range(5, 11):
                put(x, y, white)
    elif name == "attack":
        ring(6.4, amber)
        for x in range(16):
            if abs(x - 7.5) > 6 or abs(x - 7.5) < 2:
                put(x, 7, amber)
        for y in range(16):
            if abs(y - 7.5) > 6 or abs(y - 7.5) < 2:
                put(7, y, amber)
        disc(1.4, amber)
    elif name == "fighters":
        for k in range(2):
            for x in range(3, 13):
                y = 4 + k * 5 + abs(x - 7) // 2
                put(x, y, cyan2)
                put(x, y + 1, cyan2)
        put(7, 13, cyan1)
    elif name == "mine":
        disc(4.2, red1)
        for a in range(8):
            for t in range(2, 8):
                put(round(7.5 + t * math.cos(a * math.pi / 4)), round(7.5 + t * math.sin(a * math.pi / 4)), red0)
        disc(1.2, white)
    elif name == "shaft":
        for y in range(2, 10):
            put(7, y, cyan2)
            put(8, y, cyan2)
        for y in range(8, 14):
            for x in range(3, 13):
                if abs(x - 7.5) <= (13 - y) * 0.9:
                    put(x, y, cyan1)
    elif name == "aim":
        ring(5.6, red1)
        ring(2.6, amber)
        for x in range(16):
            if abs(x - 7.5) > 6.5:
                put(x, 7, amber)
                put(x, 8, amber)
        for y in range(16):
            if abs(y - 7.5) > 6.5:
                put(7, y, amber)
                put(8, y, amber)
    elif name == "field":
        for y in range(1, 15):
            put(4, y, steel)
        for y in range(2, 8):
            for x in range(5, 5 + (8 - y) + 4):
                put(x, y, amber)
    else:
        sys.exit("no icon " + name)
    return dots


def panel(out):
    """Writes the panel's files into the folder out: panel-<side>.bin for the three sides, and the words of the disk (words,
    words_ids.h) and the font (font), so the panel's test reads the same bytes as the disk does."""
    sys.path.insert(0, str(ROOT / "amiga" / "disk"))
    sys.path.insert(0, str(ROOT / "pc"))
    import campaign_files
    import pack_story
    import tomllib
    out.mkdir(parents=True, exist_ok=True)
    roster = tomllib.loads((ROOT / "rules" / "roster.toml").read_text(encoding="utf-8"))
    pal = palette()
    _, maps = side_palette(pal)
    report = {"mixed": 0, "off_palette": 0}
    for side in SIDES:
        recs = []
        for name in PANEL_SIDE_UNITS[side]:
            kind = UNIT_ORDER.index(name)
            dots = side_dots(unit_dots(ART / side / "fine" / "units" / (name + ".png"), pal, report), maps[side])
            recs.append((kind, dots, roster["units"][name]))
        for name in PANEL_SIDE_BLDS[side]:
            kind = NOX_NUNITS + BLD_ORDER.index(name)
            dots = side_dots(building_dots(ART / side / "fine" / "buildings" / (name + ".png"), pal), maps[side])
            recs.append((kind, dots, roster["buildings"][name]))
        for i, icon in enumerate(ORDER_ICONS):
            recs.append((PANEL_ICON_BASE + i, icon_dots(icon), None))
        data = bytearray([len(recs)])
        for kind, dots, info in recs:
            h = len(dots)
            w = len(dots[0])
            data += bytes([kind, w, h])
            for row in dots:
                data += bytes(row)
            for key in ("en", "da"):
                text = info[key] if info else ""
                g = campaign_files.glyphs(text)
                if len(g) > 255:
                    sys.exit("a name is too long")
                data += bytes([len(g)]) + g
        if len(data) > 30 * 1024:
            sys.exit("the panel's pictures of %s take %d bytes: more than 30 KB" % (side, len(data)))
        (out / ("panel-%s.bin" % side)).write_bytes(bytes(data))
        print("panel %s: %d pictures and names, %d bytes" % (side, len(recs), len(data)))
    (out / "words").write_bytes(campaign_files.words_file())
    (out / "words_ids.h").write_text(campaign_files.words_header(), encoding="ascii")
    (out / "font").write_bytes(pack_story.font_bytes())
    print("panel: words, words_ids.h and font written; blocks not uniform: %d" % report["mixed"])


if __name__ == "__main__":
    if len(sys.argv) not in (2, 3):
        sys.exit(__doc__)
    if len(sys.argv) == 3 and sys.argv[1] == "--panel":
        panel(Path(sys.argv[2]))
        sys.exit(0)
    main(Path(sys.argv[1]))
    if len(sys.argv) == 3:
        war(Path(sys.argv[2]))
