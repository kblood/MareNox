#!/usr/bin/env python3
"""The pictures of the PC version, as runs (docs/PC.md). From the fine set (art/*/fine: 32 x 32 tiles, every 2 x 2 block one colour)
halved to 16 x 16, colours as palette indices (1..32 = art/palette.json in its order; 0 is transparent).
files() -> {name: bytes} for pack.py. Names: vu00..vu17 units (cell = row * 8 + direction; the mirrored directions are made here),
vb00..vb23 buildings (8 frames), vgr_<sheet> ground and its overlays (4 variants of each cell, variant-major: day, night +32,
seen +64, seen at night +96), vfx_<effect> frames, vgrey: the grey of each index.
Blob: count (1 byte), then per cell its length (2 bytes, little endian) and the cell: width, height, then per row runs
(skip, count, count dots) ended by 0 0. Team dots are palette 29..32 (P_TEAM0..3): view.c makes them a side's colours."""
import json
import struct
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
SIDES = ("quorum", "mandate", "remnant")
UNITS = ("mote", "spark", "stilt", "lance", "watcher", "relay", "hauler", "trooper", "bulwark", "petrel", "mender", "hopper",
         "borer", "rider", "ox", "thrower", "mole", "whisper")
BUILDINGS = ("core", "mast", "petals", "hive", "foundry", "lattice", "thorn", "glass", "landing", "panels", "refinery", "barracks",
             "bay", "pad", "gatekeeper", "driver", "minehead", "shaft", "kettle", "burrow", "yard", "den", "nailer", "hammer")
DIR_CELL = [(2, 0), (3, 0), (4, 0), (3, 1), (2, 1), (1, 1), (0, 0), (1, 0)]   # direction -> (column of N, NE, E, SE, S; mirrored)
GROUND = {"dust": 4, "sand": 8, "dark": 8, "rock": 16, "boulder": 4, "rim": 16, "ice": 4, "scorch": 4, "wall": 16}
EFFECTS = ("boom", "bigboom", "shot", "smoke", "puff", "spark", "beam", "cursor")
VARIANTS = (0, 32, 64, 96)                 # day, night, seen, seen at night: added to every index that is not transparent


def palette():
    cols = json.loads((ROOT / "art" / "palette.json").read_text(encoding="utf-8"))["colours"]
    return [tuple(bytes.fromhex(v[1:])) for v in cols.values()]


def load(path, pal):
    from PIL import Image
    index = {c: i + 1 for i, c in enumerate(pal)}
    im = Image.open(path).convert("RGBA")
    w, h = im.size
    px = im.load()
    out = [[0] * w for _ in range(h)]
    for y in range(h):
        for x in range(w):
            r, g, b, a = px[x, y]
            if a:
                if (r, g, b) not in index:
                    raise SystemExit(f"{path}: colour #{r:02x}{g:02x}{b:02x} is not in art/palette.json")
                out[y][x] = index[(r, g, b)]
    return out


def halve(px, x0, y0, w, h):
    """the block of the fine picture at x0, y0 (w x h dots) as the PC set: one dot for each 2 x 2 block, which must be one colour"""
    out = []
    for y in range(y0, y0 + h, 2):
        row = []
        for x in range(x0, x0 + w, 2):
            v = px[y][x]
            if any(px[y + j][x + i] != v for j in range(2) for i in range(2)):
                raise SystemExit(f"a 2 x 2 block is not one colour at {x},{y}")
            row.append(v)
        out.append(row)
    return out


def encode(rows):
    """one cell: width, height, then per row runs of (skip, count, dots), ended by 0 0"""
    h = len(rows)
    w = len(rows[0]) if h else 0
    out = bytearray([w, h])
    for row in rows:
        x = 0
        while x < w:
            skip = 0
            while x < w and row[x] == 0:
                x += 1
                skip += 1
            if x >= w:
                break
            start = x
            while x < w and row[x] != 0 and x - start < 255:
                x += 1
            out += bytes([skip, x - start]) + bytes(row[start:x])
        out += b"\0\0"
    return bytes(out)


def shade(rows, add):
    return [[v + add if v else 0 for v in row] for row in rows]


def blob(cells):
    out = bytearray([len(cells)])
    for c in cells:
        out += struct.pack("<H", len(c)) + c
    return bytes(out)


def side_of(kind, name):
    for s in SIDES:
        if (ROOT / "art" / s / "fine" / kind / f"{name}.png").exists():
            return s
    raise SystemExit(f"no picture for {kind} {name}")


def grey_table(pal):
    """the grey of each index: the palette colour of nearest brightness, with little colour in it"""
    lum = lambda c: (3 * c[0] + 6 * c[1] + c[2]) // 10
    sat = lambda c: max(c) - min(c)
    table = [0] * 256
    for v in range(1, 33):
        L = lum(pal[v - 1])
        table[v] = min(range(1, 33), key=lambda j: abs(lum(pal[j - 1]) - L) + sat(pal[j - 1]) // 2)
    return bytes(table)


def files():
    pal = palette()
    out = {}
    for k, name in enumerate(UNITS):                       # 5 columns x 4 rows of 32 x 32 in the fine set
        px = load(ROOT / "art" / side_of("units", name) / "fine" / "units" / f"{name}.png", pal)
        cells = []
        for r in range(4):
            for d in range(8):
                col, flip = DIR_CELL[d]
                rows = halve(px, col * 32, r * 32, 32, 32)
                cells.append(encode([row[::-1] for row in rows] if flip else rows))
        out[f"vu{k:02d}"] = blob(cells)
    for k, name in enumerate(BUILDINGS):                   # 8 frames in a row, each (w x 32) by (h x 32)
        px = load(ROOT / "art" / side_of("buildings", name) / "fine" / "buildings" / f"{name}.png", pal)
        fw = len(px[0]) // 8
        out[f"vb{k:02d}"] = blob([encode(halve(px, f * fw, 0, fw, len(px))) for f in range(8)])
    for sheet, n in GROUND.items():                       # the ground and its overlays, four variants each
        px = load(ROOT / "art" / "ground" / "fine" / f"{sheet}.png", pal)
        cols = len(px[0]) // 32
        cells = []
        for add in VARIANTS:
            for i in range(n):
                rows = halve(px, (i % cols) * 32, (i // cols) * 32, 32, 32)
                cells.append(encode(shade(rows, add)))
        out[f"vgr_{sheet}"] = blob(cells)
    for name in EFFECTS:                                   # frames in a row
        px = load(ROOT / "art" / "effects" / "fine" / f"{name}.png", pal)
        out[f"vfx_{name}"] = blob([encode(halve(px, i * 32, 0, 32, 32)) for i in range(len(px[0]) // 32)])
    out["vgrey"] = grey_table(pal)
    logo = load(ROOT / "art" / "logo" / "fine" / "logo.png", pal)   # the title wordmark, 256 x 40 dots: two cells (a cell is at most 255 wide)
    out["vlogo"] = blob([encode([row[:128] for row in logo]), encode([row[128:] for row in logo])])
    return out


if __name__ == "__main__":
    for name, data in files().items():
        print(f"{name:12} {len(data):7d} bytes")
