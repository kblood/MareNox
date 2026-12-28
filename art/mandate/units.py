"""Draw the Mandate's unit sheets with Pillow, using the game's two pixel grids."""
import json
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

HERE = Path(__file__).resolve().parent
FINE = json.loads((HERE.parent / "palette.json").read_text())["colours"]
UNITS = ("hauler", "trooper", "bulwark", "petrel", "mender", "hopper")


class Tile:
    """Plot fine art in 16-dot tile coordinates, allowing half-dot accents."""

    def __init__(self):
        self.image = Image.new("RGBA", (32, 32))
        self.draw = ImageDraw.Draw(self.image)

    def box(self, color, x, y, w, h):
        self.draw.rectangle(
            (int(x * 2), int(y * 2), int((x + w) * 2) - 1, int((y + h) * 2) - 1),
            fill=FINE[color],
        )

    def shape(self, color, *points):
        self.draw.polygon([(int(x * 2), int(y * 2)) for x, y in points], fill=FINE[color])

    def disk(self, color, x, y, w, h):
        self.draw.ellipse(
            (int(x * 2), int(y * 2), int((x + w) * 2) - 1, int((y + h) * 2) - 1),
            fill=FINE[color],
        )

    def plate(self, x, y, w, h):
        self.box("ink", x, y, w, h)
        self.box("steel3", x + .5, y + .5, w - 1, h - 1)
        self.box("steel2", x + .5, y + h - 1, w - 1, .5)
        self.box("steel1", x + w - 1, y + 1, .5, h - 2)
        self.box("white", x + 1, y + .5, w - 2, .5)

    def glass(self, x, y, w, h):
        self.box("night", x, y, w, h)
        self.box("cyan0", x + .5, y + .5, w - 1, h - 1)
        self.box("cyan2", x + .5, y + .5, w - 1.5, .5)

    def team(self, x, y, w, h):
        self.box("team0", x, y, w, h)
        self.box("team1", x, y, w - .5, h - .5)
        self.box("team2", x, y, w - .5, .5)
        self.box("team3", x, y, .5, .5)

    def hazard(self, x, y, w):
        self.box("amber0", x, y, w, 1.5)
        self.box("amber2", x, y, w, 1)
        for stripe in range(1, w, 2):
            self.box("ink", x + stripe, y + .5, 1, 1)
            self.box("night", x + stripe + .5, y, .5, .5)

    def wheels(self, xs, ys, phase, length=2.5):
        for x in xs:
            for y in ys:
                self.box("ink", x, y, 2, length)
                self.box("steel0", x + .5, y + .5, 1.5, length - 1)
                self.box("steel3" if phase == 1 else "steel2",
                         x + .5, y + (length - 1 if phase == 1 else .5), 1.5, 1)

    def bolts(self, *points):
        for x, y in points:
            self.box("white", x, y, .5, .5)
            self.box("steel1", x + .5, y + .5, .5, .5)

    def lamps(self, x1, x2, y, phase):
        for x in (x1, x2):
            self.box("red0", x, y, 1.5, 1)
            self.box("red1" if phase else "amber1", x, y, 1, .5)


def hauler(t, phase):
    t.wheels((2, 12), (5, 8, 11), phase)
    t.plate(3, 3.5, 10, 11)
    t.team(3.5, 7, 1.5, 5)
    t.team(11, 7, 1.5, 5)
    t.glass(5, 5, 6, 2.5)
    t.box("steel0", 5, 8, 6, 5)
    t.box("amber0", 5.5, 8.5, 5, 4)
    t.box("dust3", 6, 9, 4, 3)
    if phase == 1:
        t.box("amber2", 5.5, 12, 5, .5)
    for x in (6, 7.5, 9):
        t.box("dust4", x, 9, .5, 2.5)
    t.bolts((4, 6), (11.5, 6), (4, 12.5), (11.5, 12.5))
    t.lamps(4, 10.5, 13, phase)
    lip = .5 if phase == 2 else 1.5
    t.shape("ink", (1.5, lip), (14.5, lip), (14, lip + 2.5),
            (12, lip + 3.5), (4, lip + 3.5), (2, lip + 2.5))
    t.box("steel2", 2, lip + .5, 12, 2.5)
    t.box("steel0", 2.5, lip + .5, 11, 1.5)
    t.hazard(2.5, lip + 1.5, 11)
    if phase == 2:
        t.box("dust4", 3, 0, 1, .5)
        t.box("amber1", 11.5, 0, 1.5, .5)


def trooper(t, phase):
    step = (phase == 1) * 2
    for x, y in ((5, 11.5 - step), (8.5, 9.5 + step)):
        t.plate(x, y, 3, 3)
        t.box("amber1", x + .5, y + 1.5, 2, 1)
    t.plate(4, 6, 8, 6)
    t.box("amber1", 4.5, 6.5, 1.5, 3.5)
    t.team(5.5, 8.5, 4.5, 2)
    t.disk("ink", 4.5, 2, 6.5, 6.5)
    t.disk("steel3", 5, 2.5, 5.5, 5.5)
    t.disk("white", 5.5, 2.5, 3.5, 2)
    t.disk("cyan0", 5.5, 3, 4.5, 2.5)
    t.box("cyan2", 6, 3.5, 2.5, .5)
    t.box("amber2", 9.5, 5.5, .5, 1.5)
    t.plate(10.5, 5, 3, 4)
    t.box("ink", 12, 2.5, 2, 6)
    t.box("steel1", 12.5, 3, 1, 4)
    t.box("red1" if phase else "red0", 10.5, 9, .5, 1)
    if phase == 2:
        t.shape("amber1", (11.5, 2), (13, 0), (14.5, 2), (13, 3))
        t.box("white", 12.5, 1, 1, 1.5)


def bulwark(t, phase):
    for x in (1, 11):
        t.plate(x, 4, 4, 10)
        t.box("night", x + .5, 4.5, 2.5, 9)
        for y in range(5 + (phase == 1), 14, 2):
            t.box("steel2", x + .5, y, 2.5, .5)
    t.plate(3, 3.5, 10, 11)
    t.hazard(4, 12, 8)
    t.lamps(3.5, 11, 13.5, phase)
    t.team(3.5, 6, 2, 5)
    t.team(10.5, 6, 2, 5)
    t.plate(5, 5, 6, 6.5)
    t.bolts((5.5, 9.5), (9.5, 9.5))
    t.glass(7, 8.5, 2.5, 1.5)
    y = 2.5 if phase == 2 else 1.5
    t.plate(6.5, y, 3, 6)
    t.box("night", 7, y, 2, .5)
    if phase == 2:
        t.shape("amber2", (6, 2.5), (7.5, 1), (8, 0), (10, 2.5), (8, 3.5))
        t.box("white", 7.5, 1.5, 1, 1.5)


def petrel(t, phase):
    t.wheels((3, 11), (4, 9, 11.5), phase)
    t.plate(4, 2, 8, 12.5)
    t.glass(5, 2.5, 6, 2)
    t.team(4.5, 7, 1.5, 5.5)
    t.team(10, 7, 1.5, 5.5)
    t.lamps(4.5, 10, 13.5, phase)
    t.shape("ink", (6, 11.5), (4, 6), (9.5, 3.5), (13, 9.5), (11, 12.5), (8, 13))
    t.shape("amber0", (6.5, 11), (4.5, 6), (9.5, 4), (12.5, 9.5), (10.5, 12), (8, 12.5))
    for index, (x, y) in enumerate(((4.5, 6.5), (7, 5.5), (9.5, 4.5))):
        if phase == 1 and index == 2:
            y -= .5
        t.shape("amber2", (x, y), (x + 1, y - .5), (x + 4, y + 5), (x + 2.5, y + 6))
        t.shape("steel3", (x, y), (x + .5, y - .5), (x + 3, y + 3), (x + 2, y + 3.5))
        t.shape("steel1", (x, y + .5), (x + 2, y + 3.5), (x + 2.5, y + 5.5))
        t.box("night", x + 2.5, y + 4.5, 1, 1)
    t.bolts((4.5, 5), (10.5, 12))
    if phase == 2:
        t.shape("white", (4.5, 3), (6.5, 5), (6, 6.5), (5, 6))
        t.shape("amber2", (6.5, 5.5), (8, 6), (8.5, 8.5), (7, 7.5))


def mender(t, phase):
    t.wheels((4, 10), (6, 10.5), phase)
    t.plate(4.5, 4.5, 7, 9.5)
    t.glass(5, 5.5, 5, 2)
    t.team(5, 8, 2, 4)
    t.team(9.5, 8, 1.5, 4)
    t.lamps(5, 9.5, 12.5, phase)
    t.hazard(6, 10, 4)
    t.disk("steel0", 7, 8, 4.5, 4)
    tip = (3.5, 2.5, 1, 4)[phase]
    t.shape("ink", (8, 10), (8, 7.5), (12, tip), (14, tip), (15, tip + 2), (14.5, tip + 4), (13, tip + 4), (13, tip + 2), (10, 10))
    t.shape("amber2", (8.5, 9), (8.5, 7.5), (12.5, tip + .5), (13.5, tip + .5),
            (14.5, tip + 2), (14, tip + 3.5), (13.5, tip + 3.5), (13.5, tip + 2), (12.5, tip + 1.5), (10, 9))
    t.box("steel1", 8.5, 8.5, 1.5, 1.5)
    t.bolts((8.5, 8.5), (12.5, tip + .5))
    if phase == 2:
        t.box("cyan2", 13.5, tip + 4.5, 1.5, .5)
        t.box("white", 14, tip + 4, .5, 1.5)


def hopper(t, phase):
    for x in (1.5, 11.5):
        for y in (2, 11):
            t.plate(x, y, 3, 3)
            t.box("amber1", x + .5, y + 1, 2, 1)
            t.bolts((x + .5, y + .5))
    for x in (2.5, 11):
        for y in (3.5, 10):
            t.plate(x, y, 2.5, 2.5)
    t.plate(3.5, 3.5, 9, 9)
    t.glass(5.5, 4.5, 5, 2.5)
    t.team(4, 7, 2, 4)
    t.team(10, 7, 2, 4)
    t.plate(6, 7, 4, 4)
    t.hazard(6, 10.5, 4)
    t.lamps(4.5, 10, 11.5, phase)
    for x in (2, 11.5):
        t.disk("ink", x, 5.5, 2.5, 5)
        t.disk("steel1", x + .5, 6, 1.5, 3.5)
        t.box("amber2" if phase else "amber0", x + .5, 8 + (phase == 1), 1.5, 1)
        if phase == 2:
            t.shape("amber1", (x, 8), (x + 2, 8), (x + 1.5, 12.5), (x + .5, 11.5))
            t.box("white", x + .5, 8, 1, 2)


DRAW_FINE = dict(zip(UNITS, (hauler, trooper, bulwark, petrel, mender, hopper), strict=True))


def wreck(tile, unit):
    colors = {tuple(bytes.fromhex(value[1:])): name for name, value in FINE.items()}
    for y in range(32):
        for x in range(32):
            pixel = tile.image.getpixel((x, y))
            if not pixel[3]:
                continue
            name = colors[pixel[:3]]
            tear = 9 < y < 24 and abs(x - (15 + (y - 16) // 3)) <= 2
            color = "rust0" if tear else {
                "white": "dust4", "steel3": "dust3", "steel2": "dust3",
                "steel1": "dust2", "steel0": "dust1", "cyan2": "steel1",
                "amber2": "rust2", "red1": "red0", "team2": "team1",
            }.get(name, "dust0")
            tile.image.putpixel((x, y), tuple(bytes.fromhex(FINE[color][1:])) + (255,))
    tile.shape("ink", (6, 8), (10, 6), (12, 8), (10, 10), (7, 10))
    tile.shape("rust1", (7, 8), (10, 7), (10, 8), (9, 9))
    tile.box("rust2", 9.5, 8, .5, .5)
    tile.shape("rust0", (4, 13), (5.5, 12.5), (5, 14), (3.5, 14))
    if unit == "trooper":
        tile.box("dust4", 12.5, 10.5, 1, 1)


def fine_sheet(unit):
    sheet = Image.new("RGBA", (160, 128))
    for phase in range(4):
        tile = Tile()
        DRAW_FINE[unit](tile, phase)
        if phase == 3:
            wreck(tile, unit)
        for col in range(5):
            turned = tile.image.rotate(-45 * col, resample=Image.Resampling.NEAREST, expand=True)
            offset = (turned.width - 32) // 2
            left, top, right, bottom = turned.getbbox()
            if min(left, top) < offset or max(right, bottom) > offset + 32:
                sprite = turned.crop((left, top, right, bottom))
                sprite.thumbnail((30, 30), Image.Resampling.NEAREST)
                pose = Image.new("RGBA", (32, 32))
                pose.paste(sprite, ((32 - sprite.width) // 2, (32 - sprite.height) // 2))
            else:
                pose = turned.crop((offset, offset, offset + 32, offset + 32))
            sheet.paste(pose, (32 * col, 32 * phase))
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
kkkkgygk
kgYygYgk
kgkykYgk
kgykgggk
kyYggggk
kkkgggkk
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
               ((1, 6, "g"), (3, 6, "g"), (4, 8, "g"), (1, 11, "g"), (5, 11, "k"))),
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
