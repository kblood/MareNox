"""Draw the Remnant unit sheets and the 6× contact sheet (requires Pillow)."""

import json
from pathlib import Path

from PIL import Image, ImageColor, ImageDraw, ImageFont


LANE = Path(__file__).resolve().parent
UNITS = ("borer", "rider", "ox", "thrower", "mole", "whisper")
FINE = json.loads((LANE.parent / "palette.json").read_text())["colours"]
C64 = {
    "#": "#000000", "o": "#b2b2b2", "g": "#5aa34c", "y": "#eada70",
}
GROUND = "#47444d"
NEAREST = Image.Resampling.NEAREST


class Tile:
    """Draw on the 16-dot grid that the fine set must survive."""

    def __init__(self):
        self.image = Image.new("RGBA", (16, 16))
        self.pen = ImageDraw.Draw(self.image)

    def box(self, colour, x0, y0, x1, y1):
        self.pen.rectangle((x0, y0, x1, y1), fill=FINE[colour])

    def oval(self, colour, x0, y0, x1, y1):
        self.pen.ellipse((x0, y0, x1, y1), fill=FINE[colour])

    def poly(self, colour, *points):
        self.pen.polygon(points, fill=FINE[colour])

    def line(self, colour, *points):
        self.pen.line(points, fill=FINE[colour])

    def dots(self, colour, *points):
        self.pen.point(points, fill=FINE[colour])


def tracks(tile, left, right, y0, y1, phase):
    for x in (left, right):
        tile.oval("ink", x, y0, x + 3, y1)
        tile.line("dust1", (x + 1, y0 + 1), (x + 1, y1 - 1))
        for y in range(y0 + 2 + phase, y1, 2):
            tile.line("dust3", (x, y), (x + 1, y))


def drill_floor(tile, y):
    tile.oval("dust1", 2, y, 13, 14)
    tile.oval("dust0", 3, y + 1, 12, 13)
    tile.dots("dust3", (2, y + 2), (13, y + 2), (4, 14), (11, 14))
    tile.dots("rust1", (2, y + 4), (13, 12), (5, 14))


def borer(t, frame):
    working = frame == 2
    phase = frame % 2
    if working:
        drill_floor(t, 3)
    tracks(t, 2, 10, 4, 12, phase)
    t.poly("ink", (5, 2), (10, 2), (12, 5), (12, 11),
           (10, 13), (5, 13), (3, 11), (3, 5))
    t.oval("rust0", 3, 3, 12, 12)
    t.oval("rust1", 4, 3, 11, 11)
    t.line("rust2", (5, 4), (7, 3), (9, 3))
    t.oval("dust0", 4, 4, 11, 11)
    t.oval("dust3", 5, 5, 10, 10)
    t.oval("rust2", 5, 5, 9, 9)
    t.oval("rust0", 6, 6, 9, 9)
    t.line("amber2" if working else "steel3",
           (7 + phase, 6), (9, 7 + phase), (8, 9), (6, 8))
    t.dots("white", (7, 7))
    t.line("team1", (6, 11), (9, 11))
    t.line("team2", (6, 12), (8, 12))
    t.dots("green1", (5, 4), (10, 4))
    if working:
        t.line("rust2", (4, 4), (2, 6))
        t.line("rust1", (11, 4), (13, 6))
        t.dots("amber2", (4, 3), (11, 5), (5, 11), (12, 8))


def rider(t, frame):
    phase = frame % 2
    t.oval("ink", 5, 1, 10, 6)
    t.oval("ink", 5, 9, 10, 14)
    for y in (2, 10):
        t.box("dust1", 6, y, 9, y + 3)
        t.line("dust3", (6, y + phase), (8, y + phase))
        t.line("dust3", (7, y + 2 + phase), (9, y + 2 + phase))
    t.box("rust1", 4, 4, 11, 5)
    t.line("rust2", (6, 4), (5, 7))
    t.line("rust0", (9, 4), (10, 8))
    hem = 2 if phase else 0
    t.poly("ink", (5, 6), (9, 5), (11, 8), (12, 12 - hem),
           (10, 11), (9, 13), (7, 11), (4, 12), (4 + hem, 9))
    t.poly("green0", (6, 6), (9, 6), (10, 8), (11, 11 - hem),
           (9, 10), (8, 12), (7, 10), (5 + hem, 11))
    t.line("dust3", (6, 8), (6 + hem, 10), (8, 11))
    t.line("team1", (9, 7), (9, 9), (10, 10 - phase))
    t.dots("team2", (9, 8))
    t.oval("rust1", 6, 4, 9, 7)
    t.line("amber2", (7, 4), (8, 4))
    t.dots("green1", (4, 5), (11, 5))
    if frame == 2:
        t.oval("ink", 10, 11, 13, 14)
        t.dots("green1", (11, 12))
        t.dots("rust2", (12, 13))


def ox(t, frame):
    phase = frame % 2
    working = frame == 2
    for x, y in ((5, 11 - phase), (9, 10 + phase)):
        t.oval("ink", x, y, x + 3, y + 3)
        t.line("dust3", (x, y + 1), (x + 2, y + 1))
    for x, y in ((1, 4 + phase), (10, 5 - phase - 3 * working)):
        t.oval("ink", x, y, x + 4, y + 7)
        t.oval("rust1", x, y + 1, x + 3, y + 5)
        t.line("rust2", (x + 1, y + 1), (x + 2, y + 1))
        t.box("dust0", x + 1, y + 4, x + 4, y + 6)
        t.line("steel2", (x + 1, y + 4), (x + 3, y + 4))
        t.dots("dust3", (x + 1, y + 5), (x + 3, y + 5))
    t.oval("ink", 4, 2, 11, 12)
    t.oval("rust0", 4, 4, 11, 11)
    t.oval("rust1", 5, 4, 10, 10)
    t.box("dust1", 6, 4, 9, 6)
    t.line("green1", (6, 5), (9, 5))
    t.line("team2", (6, 8), (8, 8))
    t.line("team1", (6, 9), (8, 9))
    t.dots("rust2", (5, 6), (5, 7), (7, 3))
    t.dots("amber2", (7, 6))
    if working:
        t.dots("amber2", (11, 1), (14, 1), (14, 4))


def thrower(t, frame):
    phase = frame % 2
    tracks(t, 2, 10, 6, 13, phase)
    t.poly("ink", (5, 5), (9, 5), (12, 7), (12, 11),
           (10, 13), (5, 13), (3, 11), (3, 7))
    t.oval("rust1", 3, 6, 11, 12)
    t.oval("rust0", 5, 7, 11, 12)
    t.line("team1", (5, 11), (6, 12), (10, 12))
    t.line("team2", (6, 11), (9, 11))
    t.dots("green1", (4, 8), (10, 8 + phase))
    t.oval("dust0", 6, 7, 10, 11)
    t.box("rust2", 7, 8, 9, 9)
    lift = -1 if frame == 2 else phase
    t.line("ink", (8, 8), (8, 5), (6 + lift, 2))
    t.line("rust2", (7, 8), (7, 5), (5 + lift, 2))
    t.line("rust1", (8, 7), (8, 5), (6 + lift, 2))
    t.line("steel2", (4 + lift, 2), (4 + lift, 3), (6 + lift, 3))
    if frame == 2:
        t.dots("amber2", (3, 1), (6, 1), (7, 2))
    else:
        t.dots("dust3", (5 + lift, 2))


def mole(t, frame):
    working = frame == 2
    phase = frame % 2
    if working:
        t.oval("dust1", 2, 7, 13, 14)
        t.oval("dust0", 3, 8, 12, 13)
    else:
        tracks(t, 4, 8, 7, 14, phase)
    t.poly("ink", (4, 7), (6, 5), (9, 5), (11, 7), (11, 9),
           (10, 10 if working else 14), (6, 10 if working else 14),
           (4, 9 if working else 12))
    t.oval("rust1", 5, 6, 10, 10 if working else 14)
    t.line("rust2", (5, 8), (5, 9), (6, 10))
    if not working:
        t.line("rust0", (6, 12), (9, 12))
        t.dots("rust2", (6, 13), (7, 13))
    t.line("team2", (6, 9), (9, 9))
    t.line("team1", (6, 10), (9, 10))
    t.dots("green1", (9, 8))
    nose = 1 + working
    t.poly("ink", (7, nose), (8, nose), (11, 7), (10, 8),
           (5, 8), (4, 7))
    t.poly("dust3", (7, nose + 1), (10, 7), (5, 7))
    t.line("steel3", (7, nose + 1), (6, 5), (5, 7))
    t.line("dust1", (7, 4 + phase), (9, 5 + phase))
    t.line("dust2", (6, 6 - phase), (9, 7 - phase))
    t.dots("rust2", (6, 8), (10, 7))
    if working:
        t.dots("dust4", (3, 10), (5, 12), (8, 13), (11, 11), (12, 9))
        t.line("dust3", (4, 11), (6, 12), (8, 12), (10, 11), (11, 10))
        t.dots("rust1", (3, 12), (9, 14), (12, 11))


def whisper(t, frame):
    phase = frame % 2
    staff = frame == 2
    t.line("ink", (6, 10), (5, 12 - phase))
    t.line("ink", (8, 10), (9, 11 + phase))
    t.poly("ink", (5, 5), (8, 4), (10, 7), (10, 9),
           (11 - phase, 11), (8, 12), (6, 11), (4, 12), (4, 8))
    t.poly("green0", (6, 6), (8, 5), (9, 8), (10 - phase, 10),
           (7, 11), (5, 10), (5, 8))
    t.line("dust3", (6, 7), (6, 9), (5, 10))
    t.line("team1", (8, 7), (8, 10))
    t.line("team2", (9, 9), (9, 10))
    t.oval("rust1", 5, 4, 9, 7)
    t.oval("rust2", 5, 4, 8, 6)
    t.line("amber2", (6, 4), (7, 4))
    x = 11 + phase
    t.line("ink", (10, 10), (x, 6), (x, 2))
    t.line("rust2", (10, 8), (x, 6), (x, 3))
    t.line("dust4", (x - 1, 3), (x, 4), (x + 1, 3))
    t.dots("green1", (x, 2))
    if staff:
        t.dots("green1", (9, 2), (13, 2), (11, 1))


def wreck(t, unit):
    """Scattered parts retain each unit's main identifying shape."""
    t.poly("dust0", (3, 7), (5, 4), (9, 5), (12, 8), (11, 12),
           (7, 13), (4, 11))
    t.poly("rust0", (4, 7), (6, 6), (9, 7), (10, 10), (8, 11), (5, 10))
    t.line("rust1", (4, 9), (6, 8), (7, 9))
    if unit == "borer":
        t.oval("dust3", 5, 6, 9, 10)
        t.line("dust1", (7, 6), (6, 8), (9, 9))
        t.box("ink", 11, 9, 12, 11)
    elif unit == "rider":
        t.oval("ink", 4, 4, 7, 7)
        t.oval("ink", 9, 9, 12, 12)
        t.poly("green0", (7, 7), (10, 6), (9, 8), (10, 9), (6, 10))
        t.dots("dust3", (5, 5), (10, 10))
    elif unit == "ox":
        for x, y in ((2, 8), (10, 6)):
            t.oval("dust1", x, y, x + 3, y + 4)
            t.line("rust2", (x + 1, y), (x + 2, y + 1))
        t.line("dust3", (6, 6), (8, 7))
    elif unit == "thrower":
        t.line("ink", (4, 8), (11, 5), (13, 6))
        t.line("rust2", (5, 8), (9, 6), (10, 6))
        t.line("dust3", (11, 6), (13, 7))
    elif unit == "mole":
        t.poly("dust3", (7, 3), (9, 7), (5, 7))
        t.line("dust1", (6, 5), (8, 6))
        t.line("rust2", (5, 9), (6, 11), (9, 11))
    else:
        t.poly("green0", (5, 6), (8, 6), (10, 10), (6, 11), (4, 9))
        t.line("rust1", (11, 6), (10, 8), (12, 10))
        t.dots("dust4", (11, 5))
    t.dots("team0", (8, 10), (8, 11))
    t.dots("amber1", (7, 9))
    t.dots("rust1", (3, 10), (9, 13))


FINE_ART = dict(zip(UNITS, (borer, rider, ox, thrower, mole, whisper)))


def light_metal(facing):
    """Keep hull rim light on the upper left after the pose turns."""
    shaded = facing.copy()
    rgb = {name: ImageColor.getcolor(FINE[name], "RGBA")
           for name in ("ink", "rust0", "rust1", "rust2")}
    outline = {rgb["ink"], (0, 0, 0, 0)}
    for y in range(1, 15):
        for x in range(1, 15):
            if facing.getpixel((x, y)) != rgb["rust1"]:
                continue
            lit = facing.getpixel((x - 1, y)) in outline or facing.getpixel((x, y - 1)) in outline
            dark = facing.getpixel((x + 1, y)) in outline and facing.getpixel((x, y + 1)) in outline
            if lit:
                shaded.putpixel((x, y), rgb["rust2"])
            elif dark:
                shaded.putpixel((x, y), rgb["rust0"])
    return shaded


def fine_sheet(unit):
    sheet = Image.new("RGBA", (160, 128))
    for row in range(4):
        tile = Tile()
        if row == 3:
            wreck(tile, unit)
        else:
            FINE_ART[unit](tile, row)
        for column in range(5):
            facing = tile.image.rotate(-45 * column, resample=NEAREST)
            if row != 3:
                facing = light_metal(facing)
            sheet.paste(facing.resize((32, 32), NEAREST), (column * 32, row * 32))
    return sheet


# The wide C64 dots have their own north and east drawings. The south and west
# poses use the same silhouettes viewed from the opposite direction.
C64_ART = {
    "borer": (
        """
        ........ ........
        ........ ........
        ...##... ..###...
        ..#go#.. .#####..
        .###o##. .#o#o#..
        .#oooo#. .#####..
        .#ogoo#. .#o#og#.
        .#oog##. .#ooo##.
        .#oooo#. .#ogoo#.
        .##oo##. .#oooo#.
        .#o##o#. .#g#o#..
        .#gggo#. .#####..
        ..###o.. .#o#o#..
        ........ ..###...
        ........ ........
        ........ ........
        """,
        ((1, 5, "o"), (1, 6, "#"), (6, 9, "o"), (3, 6, "o"), (4, 7, "o"), (3, 8, "g")),
        ((3, 3, "o"), (4, 4, "#"), (3, 12, "o"), (4, 7, "g"), (3, 8, "o"), (4, 9, "g")),
        ((1, 4, "o"), (6, 4, "o"), (1, 11, "#"), (6, 11, "#"),
         (2, 13, "#"), (5, 13, "#"), (3, 7, "g")),
        ((2, 2, "o"), (5, 2, "#"), (1, 3, "o"), (6, 5, "o"),
         (6, 9, "o"), (1, 12, "o"), (5, 13, "#"), (2, 13, "o"), (4, 8, "g")),
    ),
    "rider": (
        """
        ........ ........
        ...##... ........
        ...o#... ........
        ...##... ........
        ...o#... ........
        ..#og#.. ..##....
        ..goo#.. .####...
        ...oo... #o#go#o#
        ..#og#.. ##ogoo##
        ..#og#.. #oogo#o#
        ..##og.. .##o##..
        ..#o#... ..g##...
        ...o#... ........
        ...##... ........
        ........ ........
        ........ ........
        """,
        ((3, 2, "#"), (3, 3, "o"), (3, 12, "#"), (3, 13, "o"),
         (2, 9, "o"), (2, 10, "g"), (2, 11, "."), (5, 10, "#"), (5, 11, "g")),
        ((1, 7, "#"), (1, 8, "o"), (6, 7, "#"), (6, 8, "o"),
         (2, 10, "o"), (3, 10, "g"), (2, 11, "."), (1, 10, "g"), (1, 11, "#")),
        ((5, 12, "#"), (5, 13, "g"), (5, 14, "#")),
        ((0, 11, "#"), (0, 12, "g"), (1, 12, "#")),
    ),
    "ox": (
        """
        ........ ........
        ........ ........
        ...##... ........
        ...gg... .##.....
        .####.#. .#oo##..
        #oooo#o# #ooooo#.
        #oo##oo# .#o#go#.
        #o#gg#o# ..#ogo#.
        #o#oo#o# ..#ooo#.
        ##oggo## ..##oo#.
        .##gg##. .#oo#oo#
        ..#oo#.. .#ooooo#
        ..#o#... ..####..
        .....#.. ........
        ....##.. ........
        ........ ........
        """,
        ((0, 4, "#"), (1, 4, "o"), (1, 9, "o"), (7, 9, "o"),
         (2, 12, "."), (4, 12, "o"), (5, 12, "#"), (3, 13, "#"),
         (4, 14, "."), (5, 14, ".")),
        ((0, 5, "."), (1, 3, "."), (3, 3, "#"), (4, 4, "o"),
         (0, 6, "#"), (1, 6, "o"), (1, 10, "."), (1, 11, "."),
         (3, 12, "o"), (4, 13, "#"), (5, 12, "o")),
        ((6, 2, "#"), (7, 2, "#"), (6, 3, "o"), (7, 3, "o"),
         (7, 4, "#"), (7, 7, "."), (7, 8, "."), (7, 9, ".")),
        ((6, 3, "#"), (7, 3, "o"), (6, 4, "o"), (7, 4, "#"),
         (7, 5, "#"), (0, 5, "."), (2, 11, "#")),
    ),
    "thrower": (
        """
        ........ ........
        ...o#... ........
        ..#oo... ........
        ...o#... ........
        ...o#... ..###...
        ...#o... ..#o#...
        .###o##. .#####..
        .#o#oo#. .#oooo##
        .#gogo#. .#o#oooo
        .#oooo#. .#og#o##
        .##goo#. .#ogo#..
        .#oggo#. .#####..
        ..###o.. ..#o#...
        ........ ..###...
        ........ ........
        ........ ........
        """,
        ((2, 2, "."), (5, 2, "#"), (4, 3, "o"), (4, 4, "o"),
         (6, 9, "o"), (1, 10, "o"), (5, 12, "#"), (2, 12, "o")),
        ((3, 4, "o"), (3, 5, "#"), (2, 12, "o"), (3, 12, "#"),
         (6, 7, "o"), (6, 8, "#"), (6, 9, "o")),
        ((1, 2, "o"), (2, 3, "o"), (2, 4, "#"), (2, 5, "#"),
         (3, 1, "."), (4, 1, "."), (4, 2, "."), (4, 3, "."),
         (4, 4, "."), (3, 5, "o")),
        ((5, 5, "o"), (6, 5, "o"), (6, 6, "o"), (5, 7, "o"),
         (7, 7, "."), (6, 8, "#"), (7, 8, "."), (6, 9, "."), (7, 9, ".")),
    ),
    "mole": (
        """
        ........ ........
        ...o.... ........
        ...o#... ........
        ...o#... ........
        ..#oo... ........
        ..oo##.. .####...
        ..##oo.. ###oo#..
        ..oo##.. #oo#oo#.
        .#oooo#. #oogo##o
        .#oggo#. #og##o#.
        .#oogo#. ###oo#..
        .##oo#.. .####...
        ..#oo#.. ........
        ..####.. ........
        ........ ........
        ........ ........
        """,
        ((3, 3, "#"), (3, 4, "#"), (4, 4, "#"),
         (2, 6, "o"), (3, 6, "o"), (4, 8, "g"), (1, 10, "o"), (6, 10, "o")),
        ((2, 6, "o"), (2, 7, "#"), (3, 7, "o"), (3, 8, "o"),
         (4, 8, "#"), (4, 9, "o"), (5, 9, "#"), (3, 10, "#")),
        ((1, 8, "o"), (6, 8, "o"), (0, 9, "#"), (7, 9, "#"),
         (1, 10, "#"), (2, 10, "#"), (5, 10, "#"), (2, 11, "o"),
         (3, 11, "#"), (4, 11, "#"), (4, 12, "#"), (5, 12, "."),
         (2, 13, "."), (3, 13, "."), (4, 13, "."), (5, 13, ".")),
        ((0, 6, "."), (0, 7, "."), (0, 8, "#"), (0, 9, "."),
         (0, 10, "."), (1, 5, "."), (1, 6, "o"), (1, 8, "#"),
         (1, 10, "o"), (1, 11, "."), (2, 5, "o"), (2, 11, "o"),
         (5, 5, "#"), (5, 11, "#"), (6, 6, "o"), (6, 10, "o")),
    ),
    "whisper": (
        """
        ........ ........
        ........ ........
        .....g.. ........
        ....o#o. ........
        ...o.#.. ....oo..
        ..#go#.. .....#g.
        ..#oo#.. ....##..
        ..#go#.. ..##g#..
        ..#go#.. .#ogoo..
        .#o##... .#ogo#..
        .#og#... .#og##..
        ..###... ..##....
        ..#.#... ........
        ........ ........
        ........ ........
        ........ ........
        """,
        ((5, 2, "."), (6, 2, "g"), (4, 3, "."), (5, 3, "o"), (6, 3, "#"),
         (7, 3, "o"), (5, 4, "."), (6, 4, "#"), (5, 5, "o"), (1, 9, "."),
         (1, 10, "."), (5, 10, "#"), (5, 11, "o"), (4, 12, "."), (5, 12, "#")),
        ((4, 4, "."), (6, 4, "o"), (6, 5, "#"), (7, 5, "g"),
         (5, 6, "o"), (6, 6, "#"), (1, 9, "."), (1, 10, "."),
         (2, 10, "#"), (2, 11, "o"), (2, 12, "#")),
        ((5, 1, "g"), (3, 2, "g"), (7, 2, "g"), (4, 1, "#"), (6, 1, "#")),
        ((6, 3, "g"), (7, 4, "g"), (7, 6, "g"), (7, 5, "#")),
    ),
}


def c64_facing(unit, row, east):
    drawing, north_walk, east_walk, north_work, east_work = C64_ART[unit]
    rows = (line.split() for line in drawing.strip().splitlines())
    pixels = [list(pair[east]) for pair in rows]
    if row == 1:
        changes = east_walk if east else north_walk
    elif row == 2:
        changes = east_work if east else north_work
    else:
        changes = ()
    for x, y, colour in changes:
        pixels[y][x] = colour
    yellow = unit == "thrower" or (row == 2 and unit == "borer")
    image = Image.new("RGBA", (8, 16))
    for y, line in enumerate(pixels):
        for x, colour in enumerate(line):
            if colour != ".":
                colour = "y" if yellow and colour == "g" else colour
                image.putpixel((x, y), ImageColor.getcolor(C64[colour], "RGBA"))
    return image


def c64_sheet(unit):
    sheet = Image.new("RGBA", (32, 48))
    for row in range(3):
        north = c64_facing(unit, row, east=False)
        east = c64_facing(unit, row, east=True)
        south = north.transpose(Image.Transpose.ROTATE_180)
        west = east.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
        for column, tile in enumerate((north, east, south, west)):
            sheet.paste(tile, (column * 8, row * 16))
    return sheet


def overview(sheets):
    width = 3000
    page = Image.new("RGB", (width, 2460), GROUND)
    pen = ImageDraw.Draw(page)
    font = ImageFont.load_default(size=24)
    label = "#e7d2be"
    pen.text((36, 20), "REMNANT  /  FINE    N · NE · E · SE · S", fill=label, font=font)
    pen.text((36, 1696), "REMNANT  /  C64    N · E · S · W", fill=label, font=font)
    pen.text((2964, 20), "MOVE A  /  MOVE B  /  SHOOT OR WORK  /  WRECK",
             fill=label, font=font, anchor="rt")
    pen.text((2964, 1696), "MOVE A  /  MOVE B  /  SHOOT OR WORK",
             fill=label, font=font, anchor="rt")
    for index, (unit, fine, c64) in enumerate(sheets):
        column, row = index % 3, index // 3
        x = 20 + column * 1000
        for image, left, top, size in (
            (fine, x, 94 + row * 810, (960, 768)),
            (c64, x + 288, 1780 + row * 354, (384, 288)),
        ):
            pen.text((left + size[0] // 2, top - 8), unit.upper(), fill=label, font=font, anchor="ms")
            panel = image.resize(size, NEAREST)
            page.paste(panel, (left, top), panel)
    return page


def main():
    sheets = []
    for unit in UNITS:
        fine, c64 = fine_sheet(unit), c64_sheet(unit)
        sheets.append((unit, fine, c64))
        for name, image in (("fine", fine), ("c64", c64)):
            directory = LANE / name / "units"
            directory.mkdir(parents=True, exist_ok=True)
            image.save(directory / f"{unit}.png")
    overview(sheets).save(LANE / "units-look.png")


if __name__ == "__main__":
    main()
