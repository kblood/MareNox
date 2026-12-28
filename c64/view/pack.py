"""Turns the C64 art into letters and colours for the view.

    python c64/view/pack.py [--standin] [--out DIR]

Reads art/<side>/c64/units/<id>.png (32 x 48), art/<side>/c64/buildings/<id>.png (8 pictures in a row) and
art/ground/c64/<sheet>.png (8 x 16 tiles), and writes into DIR (default c64/view/built/pack):

  pics_cart.bin   every tile picture of the units and buildings, 64 bytes a record (36 used), equal ones shared
  pics_prg.bin    a small set for the .prg: one unit, and one building of each size, shared by all types
  gen.c           the tables that the view reads: where each type's records begin, sizes, paces, the ground letters

A tile is 2 x 2 letters. A letter is 4 x 8 dots of multicolour (docs/ART.md): each dot is 00 transparent (the ground's colour,
$D021), 01 black ($D022), 10 light grey ($D023) or 11 the cell's one free colour (0 to 7, the VIC's numbers). Each letter of a record
is 8 bytes of bitmap, then its colour; the record is 4 letters (top left, top right, bottom left, bottom right) and 4 colours.

Where a picture file is missing, standin.py draws one (use --standin to draw all of them, as the .prg does not need the art).
"""

import argparse
import sys
import tomllib
from collections import Counter
from pathlib import Path

from PIL import Image

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
ART = ROOT / "art"
ROSTER = ROOT / "rules" / "roster.toml"
sys.path.insert(0, str(HERE))
import standin  # noqa: E402

BLACK = (0, 0, 0)
GREY = (0xB2, 0xB2, 0xB2)
# The free colours of a cell: the VIC's numbers 1 to 7, as ART.md gives them.
FREE = {
    1: (0xFF, 0xFF, 0xFF),  # white
    2: (0x84, 0x2F, 0x2A),  # red
    3: (0x78, 0xCB, 0xC6),  # cyan
    4: (0x99, 0x4D, 0xA6),  # purple
    5: (0x5A, 0xA3, 0x4C),  # green
    6: (0x3E, 0x31, 0xA2),  # blue
    7: (0xEA, 0xDA, 0x70),  # yellow
}
# The ground's 14 kinds, in the order of the view: 4 dust, 3 sand, 1 dark, rock as alone and as among rock, boulder, ice, scorch, rim.
GROUND_KINDS = [
    ("dust", 0), ("dust", 1), ("dust", 2), ("dust", 3),
    ("sand", 0), ("sand", 1), ("sand", 2),
    ("dark", 0),
    ("rock", 0), ("rock", 15),
    ("boulder", 0), ("ice", 0), ("scorch", 0), ("rim", 0),
]
RECORD = 64
PRG_SIDE = "quorum"


def load(path, fallback):
    if path.exists():
        return Image.open(path).convert("RGBA")
    print(f"  stand-in for {path.relative_to(ROOT)}", file=sys.stderr)
    return fallback()


def nearest(rgb, keys):
    def dist(key):
        ref = BLACK if key == "k" else GREY if key == "g" else FREE[key]
        return sum((a - b) ** 2 for a, b in zip(rgb, ref))

    return min(keys, key=dist)


def letter(img, x0, y0):
    """The 4 x 8 dots at (x0, y0) as 8 bytes and the colour of the cell."""
    rows, votes = [], Counter()
    for j in range(8):
        row = []
        for i in range(4):
            r, g, b, a = img.getpixel((x0 + i, y0 + j))
            if a < 128:
                row.append(None)
                continue
            key = nearest((r, g, b), ["k", "g", *FREE])
            if key not in ("k", "g"):
                votes[key] += 1
            row.append(((r, g, b), key))
        rows.append(row)
    chosen = votes.most_common(1)[0][0] if votes else 1
    out = bytearray()
    for row in rows:
        value = 0
        for i, pixel in enumerate(row):
            if pixel is None:
                code = 0
            else:
                rgb, key = pixel
                if key == chosen:
                    code = 3
                else:
                    key = nearest(rgb, ["k", "g", chosen]) if key not in ("k", "g") else key
                    code = 1 if key == "k" else 2 if key == "g" else 3
            value |= code << (6 - 2 * i)
        out.append(value)
    return bytes(out), chosen


def tile(img, x0, y0):
    """A tile of 2 x 2 letters at (x0, y0): 32 bytes of bitmap, 4 colours, padded to a record."""
    bits, colours = bytearray(), bytearray()
    for ly, lx in ((0, 0), (0, 1), (1, 0), (1, 1)):
        b, c = letter(img, x0 + lx * 4, y0 + ly * 8)
        bits += b
        colours.append(c)
    return bytes(bits + colours).ljust(RECORD, b"\0")


class Records:
    """Every record once: equal ones share a number."""

    def __init__(self):
        self.items, self.index = [], {}

    def add(self, data):
        if data not in self.index:
            self.index[data] = len(self.items)
            self.items.append(data)
        return self.index[data]


def unit_records(records, side, unit_id, standin_only):
    """The 12 record numbers of a unit, in the order direction, frame: N a, N b, N shoot, E a ..."""
    img = (standin.unit_image(side, unit_id) if standin_only
           else load(ART / side / "c64" / "units" / f"{unit_id}.png", lambda: standin.unit_image(side, unit_id)))
    return [records.add(tile(img, d * 8, f * 16)) for d in range(4) for f in range(3)]


def building_records(records, side, bld_id, w, h, standin_only):
    """The 8 * w * h record numbers of a building, in the order stage, tile row, tile column."""
    if standin_only:
        img = standin.building_image(side, bld_id, w, h)
    else:
        img = load(ART / side / "c64" / "buildings" / f"{bld_id}.png",
                   lambda: standin.building_image(side, bld_id, w, h))
    return [records.add(tile(img, stage * w * 8 + tx * 8, ty * 16))
            for stage in range(8) for ty in range(h) for tx in range(w)]


def ground_records(records, standin_only):
    """The 14 ground tiles as 56 letters of their own: their bitmaps and colours, in kind order, sub-letter order."""
    bits, colours = bytearray(), bytearray()
    sheets = {}
    for sheet, n in GROUND_KINDS:
        if sheet not in sheets:
            sheets[sheet] = (standin.ground_image(sheet) if standin_only
                             else load(ART / "ground" / "c64" / f"{sheet}.png", lambda s=sheet: standin.ground_image(s)))
        img = sheets[sheet]
        cols = img.width // 8
        x0, y0 = (n % cols) * 8, (n // cols) * 16
        for ly, lx in ((0, 0), (0, 1), (1, 0), (1, 1)):
            b, c = letter(img, x0 + lx * 4, y0 + ly * 8)
            bits += b
            colours.append(c)
    return bytes(bits), bytes(colours)


def table(name, values, kind="u16"):
    return f"const {kind} {name}[{len(values)}] = {{{', '.join(str(v) for v in values)}}};"


def index_file(name, unit_ids_per_type, bld_ids_per_type):
    """The record numbers of every unit and building type: units first (12 each), then buildings (8 * w * h each)."""
    flat = [n for ids in unit_ids_per_type for n in ids]
    offsets, bld_flat = [], []
    for ids in bld_ids_per_type:
        offsets.append(len(flat) + len(bld_flat))
        bld_flat += ids
    lines = ['/* Written by c64/view/pack.py: do not edit. */', '#include "gen.h"', '',
             table(f"{name}_rec", flat + bld_flat), table(f"{name}_bld_off", offsets)]
    return "\n".join(lines) + "\n"


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--standin", action="store_true", help="draw the stand-in pictures instead of the art")
    parser.add_argument("--out", default=str(HERE / "built" / "pack"))
    args = parser.parse_args()
    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)
    roster = tomllib.loads(ROSTER.read_text(encoding="utf-8"))
    units, buildings = roster["units"], roster["buildings"]
    unit_ids, bld_ids = list(units), list(buildings)
    assert len(unit_ids) == 18 and len(bld_ids) == 24, "the view has 18 unit and 24 building types"

    # The whole art, for the cartridge: equal tiles share one record.
    records = Records()
    cart_units = [unit_records(records, units[u]["side"], u, args.standin) for u in unit_ids]
    cart_blds = [building_records(records, buildings[b]["side"], b, *buildings[b]["size"], args.standin)
                 for b in bld_ids]
    ground_bits, ground_col = ground_records(records, args.standin)
    cart = b"".join(records.items)

    # The .prg has no cartridge: one unit set (the Quorum's mote) for every unit, one building set per size.
    small = Records()
    small_unit = unit_records(small, PRG_SIDE, "mote", args.standin)
    size_set = {}
    for b in bld_ids:
        size = tuple(buildings[b]["size"])
        if size not in size_set:
            side_id = {(1, 1): "mast", (2, 2): "petals", (3, 2): "core"}[size]
            size_set[size] = building_records(small, PRG_SIDE, side_id, size[0], size[1], args.standin)
    prg_units = [small_unit for _ in unit_ids]
    prg_blds = [size_set[tuple(buildings[b]["size"])] for b in bld_ids]
    prg = b"".join(small.items)
    assert len(prg) <= 256 * RECORD, "the .prg set must fit in one 16 KB window"

    (out / "pics_cart.bin").write_bytes(cart)
    (out / "pics_prg.bin").write_bytes(prg)
    (out / "pics_prg.s").write_text(
        '; Written by c64/view/pack.py: the records of the .prg, at $8000.\n'
        '.section .pics,"a",@progbits\n.globl pics_prg\npics_prg:\n'
        f'.incbin "{(out / "pics_prg.bin").as_posix()}"\n', encoding="utf-8")
    (out / "rec_cart.c").write_text(index_file("gen_cart", cart_units, cart_blds), encoding="utf-8")
    (out / "rec_prg.c").write_text(index_file("gen_prg", prg_units, prg_blds), encoding="utf-8")
    common = [
        "/* Written by c64/view/pack.py: do not edit. */",
        '#include "gen.h"',
        "",
        table("gen_bld_w", [buildings[b]["size"][0] for b in bld_ids], "u8"),
        table("gen_bld_h", [buildings[b]["size"][1] for b in bld_ids], "u8"),
        table("gen_unit_pace", [int(units[u].get("pace", 6)) for u in unit_ids], "u8"),
        table("gen_unit_side", [["quorum", "mandate", "remnant"].index(units[u]["side"]) for u in unit_ids], "u8"),
        table("gen_ground_bits", list(ground_bits), "u8"),
        table("gen_ground_col", list(ground_col), "u8"),
        "",
    ]
    (out / "gen.c").write_text("\n".join(common), encoding="utf-8")
    print(f"records: {len(records.items)} for the cartridge ({len(cart)} bytes), {len(small.items)} for the .prg;"
          f" ground 14 tiles", flush=True)


if __name__ == "__main__":
    main()
