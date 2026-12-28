"""Draw the Mandate's unit sheets with Pillow, using the game's two pixel grids."""
import json
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

HERE = Path(__file__).resolve().parent
FINE = json.loads((HERE.parent / "palette.json").read_text())["colours"]
UNITS = ("hauler", "trooper", "bulwark", "petrel", "mender", "hopper")


class Tile:
    """The native 16-dot grid. The exporter doubles every dot."""

    def __init__(self):
        self.image = Image.new("RGBA", (16, 16))
        self.draw = ImageDraw.Draw(self.image)

    def box(self, color, x, y, w, h):
        self.draw.rectangle((x, y, x + w - 1, y + h - 1), fill=FINE[color])

    def shape(self, color, *points):
        self.draw.polygon(points, fill=FINE[color])

    def plate(self, x, y, w, h):
        self.box("ink", x, y, w, h)
        self.box("steel3", x + 1, y + 1, w - 2, h - 2)
        self.box("steel2", x + 1, y + h - 2, w - 2, 1)
        self.box("steel1", x + w - 2, y + 2, 1, h - 4)

    def glass(self, x, y, w):
        self.box("night", x, y, w, 3)
        self.box("cyan1", x + 1, y + 1, w - 2, 1)
        self.box("cyan2", x + 1, y + 1, 1, 1)

    def team(self, x, y, w, h):
        self.box("team0", x, y, w, h)
        self.box("team1", x, y, w, h - 1)
        self.box("team2", x, y, w, 1)
        self.box("team3", x, y, 1, 1)

    def hazard(self, x, y, w):
        self.box("ink", x, y, w, 2)
        for stripe in range(w):
            self.box("amber2" if stripe % 2 == 0 else "amber1",
                     x + stripe, y + stripe % 2, 1, 1)

    def wheels(self, xs, ys, phase):
        for x in xs:
            for y in ys:
                self.box("ink", x, y, 2, 3)
                self.box("steel1", x, y + 1, 1, 1)
                self.box("steel3" if phase == 1 else "steel0", x, y + (2 if phase == 1 else 0), 1, 1)

    def lamps(self, x, y, w, phase):
        color = "red1" if phase == 1 else "red0"
        self.box(color, x, y, 1, 1)
        self.box(color, x + w - 1, y, 1, 1)


def hauler(t, phase):
    t.wheels((2, 12), (4, 8, 11), phase)
    t.plate(3, 3, 10, 11)
    t.glass(5, 5, 6)
    t.team(4, 7, 1, 5)
    t.team(11, 7, 1, 5)
    t.box("steel0", 5, 7, 6, 5)
    t.box("rust1", 6, 8, 4, 3)
    t.box("dust4", 7, 8, 2, 3)
    if phase == 1:
        t.box("amber2", 6, 11, 4, 1)
    t.lamps(4, 12, 8, phase)
    lip = 1 if phase == 2 else 2
    t.shape("ink", (2, lip), (13, lip), (13, lip + 2), (11, lip + 3),
            (4, lip + 3), (2, lip + 2))
    t.hazard(3, lip + 1, 10)
    if phase == 2:
        t.box("dust4", 4, 0, 1, 1)
        t.box("amber1", 11, 0, 1, 1)


def trooper(t, phase):
    for x, y in ((5, 11 - 2 * (phase == 1)), (8, 9 + 2 * (phase == 1))):
        t.box("ink", x, y, 3, 4)
        t.box("steel2", x, y + 2, 2, 1)
        t.box("amber1", x + 1, y + 2, 1, 1)
    t.plate(4, 6, 8, 6)
    t.box("amber1", 4, 7, 2, 2)
    t.team(6, 8, 4, 3)
    t.draw.ellipse((4, 2, 10, 8), fill=FINE["ink"])
    t.draw.ellipse((5, 3, 9, 7), fill=FINE["steel3"])
    t.box("white", 6, 3, 2, 1)
    t.box("cyan0", 5, 4, 5, 2)
    t.box("cyan2", 6, 4, 3, 1)
    t.box("steel2", 10, 6, 2, 3)
    t.box("ink", 11, 3, 3, 6)
    t.box("steel1", 12, 3, 1, 5)
    t.lamps(10, 10, 1, phase)
    if phase == 2:
        t.shape("amber2", (11, 2), (12, 0), (13, 2), (12, 3))
        t.box("white", 12, 1, 1, 1)


def bulwark(t, phase):
    for x in (2, 11):
        t.plate(x, 4, 3, 10)
        t.box("night", x + 1, 5, 1, 8)
        for y in range(5 + (phase == 1), 13, 2):
            t.box("steel2", x, y, 2, 1)
    t.plate(4, 3, 8, 11)
    t.team(4, 6, 1, 5)
    t.team(11, 6, 1, 5)
    t.plate(5, 5, 6, 6)
    t.hazard(5, 11, 6)
    t.lamps(4, 13, 8, phase)
    t.box("cyan1", 7, 9, 2, 1)
    y = 2 if phase == 2 else 1
    t.box("ink", 6, y, 4, 6)
    t.box("steel3", 7, y, 2, 5)
    t.box("steel1", 8, y + 1, 1, 4)
    if phase == 2:
        t.shape("amber2", (6, 2), (7, 0), (9, 0), (10, 2), (8, 3))
        t.box("white", 7, 1, 2, 1)


def petrel(t, phase):
    t.wheels((3, 11), (4, 9, 11), phase)
    t.plate(4, 2, 8, 12)
    t.glass(4, 3, 8)
    t.team(4, 8, 2, 4)
    t.team(10, 8, 2, 4)
    t.lamps(5, 12, 6, phase)
    t.shape("ink", (3, 5), (10, 4), (14, 9), (12, 12), (7, 12), (4, 9))
    for x, y in ((4, 6), (7, 5), (10, 4)):
        t.box("amber2", x, y, 1, 1)
        t.box("steel3", x, y + 1, 1, 1)
        t.box("steel3", x + 1, y + 2, 1, 2)
        t.box("steel2", x + 2, y + 4, 1, 1)
        t.box("amber1", x + 2, y + 5, 2, 1)
        t.box("steel0", x + 3, y + 6, 1, 1)
    if phase == 2:
        t.shape("amber2", (4, 3), (6, 5), (7, 8), (5, 6))
        t.box("white", 4, 3, 1, 2)


def mender(t, phase):
    t.wheels((4, 10), (6, 10), phase)
    t.plate(4, 4, 8, 10)
    t.glass(4, 5, 7)
    t.team(5, 8, 2, 4)
    t.team(10, 8, 1, 3)
    t.hazard(7, 10, 3)
    t.lamps(5, 12, 6, phase)
    tip = (4, 3, 2, 4)[phase]
    t.shape("ink", (7, 9), (8, 7), (12, tip), (13, tip), (14, tip + 1),
            (14, tip + 4), (12, tip + 4), (12, tip + 2), (10, 10), (8, 11))
    t.shape("amber2", (8, 9), (12, tip + 1), (13, tip + 1), (13, tip + 3),
            (12, tip + 2), (9, 10))
    t.box("steel2", 8, 9, 2, 1)
    if phase == 2:
        t.box("cyan2", 13, tip + 4, 1, 1)


def hopper(t, phase):
    for x in (2, 11):
        for y in (2, 11):
            t.box("ink", x, y, 3, 3)
            t.box("steel3", x + 1, y + 1, 2, 1)
            t.box("amber1", x + 1, y + 2, 1, 1)
    t.plate(3, 3, 10, 10)
    t.glass(5, 5, 6)
    t.team(4, 7, 2, 4)
    t.team(10, 7, 2, 4)
    t.box("steel1", 6, 7, 4, 4)
    t.box("steel3", 7, 7, 2, 2)
    t.hazard(6, 10, 4)
    t.lamps(4, 11, 8, phase)
    for x in (2, 12):
        t.box("ink", x, 6, 2, 4)
        t.box("steel2", x, 7, 1, 1)
        t.box("amber2" if phase else "amber0", x, 8 + (phase == 1), 1, 1)
        if phase == 2:
            t.box("amber1", x, 9, 2, 3)
            t.box("white", x, 9, 1, 1)


DRAW_FINE = dict(zip(UNITS, (hauler, trooper, bulwark, petrel, mender, hopper), strict=True))
SCORCHED = {"white": "dust4", "steel3": "dust3", "steel2": "dust3", "steel1": "dust2",
            "amber2": "rust2", "cyan2": "steel1", "red1": "red0", "team2": "team1"}


def wreck(tile):
    colors = {tuple(bytes.fromhex(value[1:])): name for name, value in FINE.items()}
    for y in range(16):
        for x in range(16):
            pixel = tile.image.getpixel((x, y))
            if pixel[3]:
                seam = 4 < y < 12 and x == 7 + (y - 7) // 3
                color = "rust0" if seam else SCORCHED.get(colors[pixel[:3]], "dust0")
                tile.draw.point((x, y), fill=FINE[color])
    tile.shape("ink", (6, 7), (9, 6), (10, 8), (8, 10), (6, 9))
    tile.box("rust1", 7, 7, 2, 1)
    tile.box("rust2", 9, 8, 1, 1)


def fine_sheet(unit):
    sheet = Image.new("RGBA", (160, 128))
    for phase in range(4):
        tile = Tile()
        DRAW_FINE[unit](tile, phase)
        if phase == 3:
            wreck(tile)
        for col in range(5):
            pose = tile.image.rotate(-45 * col, resample=Image.Resampling.NEAREST)
            doubled = pose.resize((32, 32), Image.Resampling.NEAREST)
            sheet.paste(doubled, (32 * col, 32 * phase))
    return sheet


# C64 north and east masters. Each letter is one multicolour dot.
C64_MASTERS = {
    "hauler": (
        """
........
........
kkkkkkkk
kygkygkk
kggggggk
.kggggk.
kkYYYYkk
kkggggkk
.kgkkgk.
kkgkkgkk
kkggkgkk
.kgkkgk.
kkRggRkk
.kkkkkk.
........
........
""",
        """
........
.......k
.......k
.k..k..k
kkkkkkgk
kgYYgkgk
kgkkggyk
kgkkgYgk
kRkkgYgk
kgkkggyk
kggggkgk
kkkkkkgk
.k..k..k
.......k
.......k
........
""",
    ),
    "trooper": (
        """
........
.....k..
..kk.kk.
.kgg.kk.
.kYYgkk.
.kgggkg.
..gggkg.
.kggggk.
.kYggk..
.kkggk..
..gkRk..
..gk.g..
..kk.g..
.....k..
........
........
""",
        """
........
........
..kk....
.kggk...
.kYYg...
kggggk..
kkgggkkk
.kkgggkk
..gRggkk
.kgggk..
.kgk....
...gk...
...kk...
........
........
........
""",
    ),
    "bulwark": (
        """
........
...kk...
...gg...
kkkkgkkk
kgkggkgk
kkgYYgkk
kgYggYgk
kgYggYgk
kkggggkk
kggggggk
kkggggkk
kgkggkgk
kkRggRkk
.kkkkkk.
........
........
""",
        """
........
.kgkgkk.
kkkkkkkk
kgYgggk.
kgYkggk.
kgYkgkk.
kggkggkk
kggggggk
kRgggggk
kggkggkk
kggkggk.
kgggggk.
kkkkkkkk
.kgkgkk.
........
........
""",
    ),
    "petrel": (
        """
........
........
..kkkk..
.kkggkk.
.kkYYkk.
..kgggk.
.kkkyggk
.kkgkykk
..kgYykk
.kkgyYkk
.kkggYk.
..kgggk.
.kkRggk.
..kkkk..
........
........
""",
        """
........
........
........
.....k..
....kk..
.kgkgyk.
YYkkgygk
.kYygYgk
YYkykYgk
.kykgggk
YYkggggk
.kkgggkk
.k..k...
........
........
........
""",
    ),
    "mender": (
        """
........
........
.....kk.
.....gyk
.....g.k
..kkgk..
.kkgYkk.
.kkYgkk.
..kggk..
.kkggkk.
.kkggkk.
..kRgk..
..kkkk..
........
........
........
""",
        """
........
........
.....kk.
....kYYk
...kYk.k
..kYk...
.kkggkk.
kgYgYYgk
kggggggk
kRgggggk
.kkggkk.
.kk..kk.
........
........
........
........
""",
    ),
    "hopper": (
        """
........
kk....kk
kgk..kgk
.kk..kk.
.kggggk.
.kgYYgk.
kkggggkk
kgYggYgk
kgYggYgk
kkggggkk
.kggggk.
.kkggkk.
kgk..kgk
kk....kk
........
........
""",
        """
........
kk....kk
kgk..kgk
.kkggkk.
.kkkkkk.
.kggggk.
.kgggYk.
.kRggYk.
.kRggYk.
.kgggYk.
.kggggk.
.kkkkkk.
.kkggkk.
kgk..kgk
kk....kk
........
""",
    ),
}

# Patches in authored coordinates for the second movement pose and the action.
C64_MOVE = {
    "hauler": (((2, 8, "g"), (5, 8, "g"), (1, 10, "g"), (6, 10, "g"), (2, 12, "g")),
               ((2, 4, "g"), (5, 4, "g"), (2, 11, "g"), (5, 11, "g"), (1, 8, "g"))),
    "trooper": (((2, 12, "."), (2, 11, "k"), (5, 10, "g"), (5, 13, "g"), (5, 14, "k")),
                ((1, 10, "."), (2, 10, "k"), (1, 11, "g"), (1, 12, "k"), (3, 11, "."), (3, 12, "."), (4, 12, "."))),
    "bulwark": (((1, 5, "g"), (6, 5, "g"), (1, 7, "k"), (6, 7, "k"), (1, 8, "g"), (6, 8, "g"), (1, 9, "k"), (6, 9, "k")),
                ((2, 1, "k"), (3, 1, "g"), (4, 1, "k"), (5, 1, "g"), (2, 13, "k"), (3, 13, "g"), (4, 13, "k"), (5, 13, "g"))),
    "petrel": (((1, 6, "g"), (2, 7, "g"), (5, 7, "Y"), (1, 9, "g"), (6, 10, "g")),
               ((1, 5, "g"), (3, 6, "g"), (4, 8, "g"), (1, 11, "g"), (5, 11, "k"))),
    "mender": (((1, 6, "g"), (6, 6, "g"), (1, 9, "g"), (6, 9, "g"), (6, 3, "Y"), (5, 3, "Y")),
               ((1, 6, "g"), (5, 6, "g"), (2, 10, "g"), (6, 10, "g"), (6, 3, "g"))),
    "hopper": (((1, 7, "Y"), (6, 7, "Y"), (2, 7, "g"), (5, 7, "g"), (1, 11, "Y"), (6, 11, "Y")),
               ((2, 4, "g"), (5, 4, "Y"), (2, 11, "g"), (5, 11, "Y"), (1, 5, "g"), (6, 5, "Y"))),
}

C64_ACTION = {
    "hauler": (((0, 1, "k"), (1, 1, "Y"), (2, 1, "g"), (5, 1, "g"), (6, 1, "Y"), (7, 1, "k"), (1, 2, "g"), (6, 2, "g")),
               ((7, 0, "k"), (7, 1, "Y"), (7, 4, "Y"), (7, 11, "Y"), (7, 14, "Y"), (7, 15, "k"))),
    "trooper": (((5, 0, "Y"), (6, 0, "Y"), (6, 1, "g")),
                ((6, 5, "Y"), (7, 5, "Y"), (7, 6, "Y"))),
    "bulwark": (((2, 0, "Y"), (3, 0, "g"), (4, 0, "Y"), (3, 1, "Y"), (4, 1, "g")),
                ((7, 5, "Y"), (7, 6, "Y"), (7, 7, "g"), (7, 8, "Y"), (7, 9, "Y"))),
    "petrel": (((3, 2, "Y"), (4, 3, "Y"), (4, 4, "Y"), (5, 5, "g"), (5, 6, "g"), (6, 7, "Y")),
               ((7, 3, "Y"), (6, 4, "Y"), (6, 5, "Y"), (5, 6, "g"), (5, 7, "g"))),
    "mender": (((6, 1, "Y"), (7, 1, "g"), (7, 2, "Y"), (7, 5, "Y"), (6, 5, "g")),
               ((7, 2, "Y"), (7, 4, "Y"), (7, 5, "g"), (6, 5, "Y"))),
    "hopper": (((1, 8, "g"), (6, 8, "g"), (0, 9, "Y"), (7, 9, "Y"), (0, 10, "Y"), (7, 10, "Y"), (0, 11, "Y"), (7, 11, "Y")),
               ((2, 11, "g"), (3, 11, "R"), (0, 13, "g"), (7, 13, "Y"), (1, 15, "g"), (6, 15, "Y"))),
}

C64 = {"k": "#000000", "g": "#b2b2b2", "Y": "#eada70", "R": "#842f2a"}


def c64_tile(master, changes):
    rows = [list(row) for row in master.split()]
    assert len(rows) == 16 and all(len(row) == 8 for row in rows)
    for x, y, color in changes:
        rows[y][x] = color
    tile = Image.new("RGBA", (8, 16))
    draw = ImageDraw.Draw(tile)
    for y, row in enumerate(rows):
        for x, color in enumerate(row):
            if color == ".":
                continue
            # Lowercase y is a grey casing beside the rack's yellow stripes.
            draw.point((x, y), fill=C64["g" if color == "y" else color])
    return tile


def c64_sheet(unit):
    sheet = Image.new("RGBA", (32, 48))
    for phase, patches in enumerate((((), ()), C64_MOVE[unit], C64_ACTION[unit])):
        north, east = [c64_tile(master, patch)
                       for master, patch in zip(C64_MASTERS[unit], patches, strict=True)]
        for col, tile in enumerate((north, east, north.transpose(Image.Transpose.FLIP_TOP_BOTTOM),
                                    east.transpose(Image.Transpose.FLIP_LEFT_RIGHT))):
            sheet.paste(tile, (8 * col, 16 * phase))
    return sheet


def overview(fine, c64):
    margin, panel_width, label_height, gutter = 30, 1040, 35, 12
    fine_height, c64_height = 4 * (192 + gutter), 3 * (96 + gutter)
    fine_band = fine_height + label_height + margin
    c64_band = c64_height + label_height + margin
    image = Image.new("RGB", (3 * panel_width + margin, 2 * (fine_band + c64_band) + margin),
                      FINE["dust2"])
    draw = ImageDraw.Draw(image)
    font = ImageFont.load_default(size=20)
    for title, sheets, top, band, cell_w, cell_h, x_scale in (
        ("Fine", fine, 0, fine_band, 32, 32, 6),
        ("C64", c64, 2 * fine_band, c64_band, 8, 16, 12),
    ):
        for index, (unit, sheet) in enumerate(sheets.items()):
            x = margin + index % 3 * panel_width
            y = margin + top + index // 3 * band
            draw.text((x, y), f"{title} / {unit.title()}", font=font, fill=FINE["steel3"])
            for row, sy in enumerate(range(0, sheet.height, cell_h)):
                for col, sx in enumerate(range(0, sheet.width, cell_w)):
                    tile = sheet.crop((sx, sy, sx + cell_w, sy + cell_h))
                    w, h = cell_w * x_scale, cell_h * 6
                    enlarged = tile.resize((w, h), Image.Resampling.NEAREST)
                    image.paste(enlarged, (x + col * (w + gutter),
                                           y + label_height + row * (h + gutter)), enlarged)
    return image


def main():
    fine = {unit: fine_sheet(unit) for unit in UNITS}
    c64 = {unit: c64_sheet(unit) for unit in UNITS}
    for size, sheets in (("fine", fine), ("c64", c64)):
        folder = HERE / size / "units"
        folder.mkdir(parents=True, exist_ok=True)
        for unit, sheet in sheets.items():
            sheet.save(folder / f"{unit}.png")
    overview(fine, c64).save(HERE / "units-look.png")


if __name__ == "__main__":
    main()
