"""Draw the Remnant's buildings at their two native pixel resolutions."""

import json
import random
import tomllib
from pathlib import Path

from PIL import Image, ImageDraw

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
FINE = json.loads((ROOT / "art/palette.json").read_text())["colours"]
BLACK, GREY = "#000000", "#b2b2b2"
GREEN, YELLOW = "#5aa34c", "#eada70"
GROUND = FINE["dust2"]
IDS = ("minehead", "shaft", "kettle", "burrow", "yard", "den", "nailer", "thumper")
NEAREST = Image.Resampling.NEAREST

# Fine sprites are drawn on a 16-dot tile so the Amiga and DOS reduction
# preserves each rivet and seam. Each letter is one exact palette entry.
INK = {symbol: FINE[name] for symbol, name in zip(
    "kdDqQsShRbBoaygGtTfF",
    ("ink", "dust1", "dust2", "dust3", "dust4", "steel0", "steel1", "steel3",
     "rust0", "rust1", "rust2", "amber0", "amber1", "amber2", "green0",
     "green1", "team0", "team1", "team2", "team3"),
    strict=True,
)}


class Pixels:
    colours = INK

    def __init__(self, size):
        self.image = Image.new("RGBA", size)
        self.draw = ImageDraw.Draw(self.image)

    def put(self, colour, *points):
        self.draw.point(list(points), fill=self.colours[colour])

    def rect(self, colour, box):
        self.draw.rectangle(box, fill=self.colours[colour])

    def ellipse(self, colour, box):
        self.draw.ellipse(box, fill=self.colours[colour])

    def line(self, colour, *points, width=1):
        self.draw.line(points, fill=self.colours[colour], width=width)

    def poly(self, colour, *points):
        self.draw.polygon(points, fill=self.colours[colour])


def shell(p, box, metal="b"):
    """Offset each layer toward the light so the dark seam stays on the far rim."""
    x, y, r, b = box
    p.ellipse("k", box)
    p.ellipse("R", (x + 1, y + 1, r - 1, b - 1))
    p.ellipse(metal, (x + 1, y + 1, r - 2, b - 2))
    p.ellipse("B" if metal == "b" else "Q", (x + 2, y + 2, r - 4, b - 4))


def pipe(p, *points, metal="B"):
    p.line("k", *points, width=5)
    p.line("R", *points, width=3)
    p.line(metal, *[(x - 1, y - 1) for x, y in points])


def chimney(p, x, y, live):
    p.rect("k", (x - 2, y, x + 3, y + 7))
    p.rect("b", (x - 1, y + 2, x + 2, y + 6))
    p.line("B", (x - 1, y + 3), (x - 1, y + 6))
    p.ellipse("B", (x - 2, y - 1, x + 3, y + 3))
    p.ellipse("k", (x - 1, y, x + 2, y + 2))
    p.put("y" if live else "o", (x, y + 1))


def cloth(p, x, y, width, height):
    p.poly("t", (x - 1, y), (x + width, y - 1), (x + width, y + height),
           (x + 2, y + height - 1), (x - 1, y + height))
    p.poly("T", (x, y), (x + width - 1, y), (x + width - 2, y + height - 1),
           (x + 2, y + height - 2), (x, y + height - 1))
    p.line("f", (x, y), (x + 1, y + height - 2))
    p.line("t", (x + width - 2, y + 1), (x + width - 3, y + height - 2))
    p.put("q", (x - 1, y), (x + width, y - 1), (x + width, y + height))


def window(p, x, y, width, live):
    p.rect("k", (x - 1, y - 1, x + width, y + 1))
    p.line("a", (x, y + 1), (x + width - 1, y + 1))
    for offset in range(0, width, 3):
        p.line("y" if live else "a", (x + offset, y), (x + min(offset + 1, width - 1), y))


def lamp(p, x, y, live):
    p.rect("k", (x - 1, y - 1, x + 2, y + 1))
    p.line("G" if live else "g", (x, y), (x + 1, y))


def wheel(p, x, y, turning):
    p.ellipse("k", (x - 7, y - 7, x + 7, y + 7))
    p.ellipse("B", (x - 6, y - 6, x + 6, y + 6))
    p.ellipse("b", (x - 5, y - 5, x + 6, y + 6))
    p.ellipse("d", (x - 4, y - 4, x + 4, y + 4))
    if turning:
        p.line("Q", (x - 3, y - 3), (x + 3, y + 3))
        p.line("b", (x - 3, y + 3), (x + 3, y - 3))
    else:
        p.line("Q", (x - 4, y), (x + 4, y))
        p.line("b", (x, y - 4), (x, y + 4))
    p.rect("B", (x - 1, y - 1, x + 1, y + 1))
    p.put("h", (x - 1, y - 1))


def minehead(p, live):
    shell(p, (5, 11, 42, 28), "q")
    p.ellipse("R", (10, 12, 38, 27))
    p.ellipse("k", (13, 13, 35, 26))
    p.line("a", (21, 25), (29, 25))
    p.line("o", (23, 24), (28, 24))
    for foot in (15, 33):
        pipe(p, (24, 10), (foot, 24))
        p.rect("q", (foot - 2, 24, foot + 2, 25))
    p.line("s", (26, 13), (26, 23))
    p.put("y", (26, 22))
    shell(p, (3, 10, 14, 23))
    cloth(p, 5, 13, 6, 5)
    window(p, 6, 20, 5, live)
    pipe(p, (34, 20), (40, 20), (43, 16))
    chimney(p, 39, 9, live)
    wheel(p, 23, 10, live)
    lamp(p, 34, 26, live)


def shaft(p, live):
    shell(p, (1, 3, 14, 14), "q")
    p.ellipse("k", (3, 4, 12, 12))
    p.ellipse("B", (2, 3, 11, 8))
    p.line("b", (3, 7), (10, 7))
    cloth(p, 5, 4, 4, 2)
    p.line("s", (5, 8), (5, 13))
    p.line("S", (9, 8), (9, 13))
    for y in (8, 10, 12):
        p.line("Q", (5, y), (9, y))
    p.put("y", (7, 11))
    lamp(p, 11, 9, live)


def kettle(p, live):
    pipe(p, (8, 23), (4, 21), (4, 12), (9, 10))
    pipe(p, (19, 20), (26, 22), (27, 16))
    shell(p, (5, 6, 25, 27))
    p.ellipse("b", (11, 12, 23, 24))
    p.line("R", (14, 8), (13, 11), (12, 17), (14, 24))
    p.line("o", (13, 9), (12, 12), (11, 17))
    p.poly("q", (6, 15), (10, 13), (10, 20), (8, 23), (6, 20))
    p.line("Q", (7, 15), (9, 14))
    p.put("k", (7, 17), (9, 19))
    cloth(p, 15, 14, 7, 6)
    window(p, 14, 23, 8, live)
    chimney(p, 22, 5, live)
    lamp(p, 25, 24, live)


def burrow(p, live):
    p.poly("d", (2, 21), (5, 12), (10, 8), (19, 7), (26, 11),
           (29, 20), (27, 25), (21, 25), (19, 29), (10, 28), (7, 25), (3, 25))
    p.poly("D", (3, 21), (7, 12), (11, 9), (20, 8), (26, 13), (28, 22),
           (23, 23), (18, 19), (11, 19), (7, 23))
    p.line("q", (5, 18), (8, 13), (13, 10), (19, 10))
    p.line("q", (21, 12), (24, 15), (25, 18))
    p.line("k", (9, 22), (11, 17), (15, 15), (19, 17), (22, 23), width=4)
    p.line("B", (9, 22), (11, 18), (15, 16), (19, 18), (21, 22), width=2)
    p.poly("k", (12, 20), (15, 18), (18, 20), (19, 26), (11, 26))
    p.rect("b", (13, 21, 17, 26))
    window(p, 13, 22, 5, live)
    p.line("q", (11, 27), (18, 27))
    cloth(p, 11, 11, 8, 4)
    chimney(p, 23, 9, live)
    lamp(p, 21, 21, live)


def yard(p, live):
    p.poly("k", (4, 10), (12, 6), (19, 9), (24, 6), (31, 8), (37, 7),
           (43, 10), (45, 22), (39, 27), (33, 25), (28, 28), (18, 26),
           (11, 28), (4, 24), (2, 18))
    p.poly("q", (6, 11), (14, 9), (23, 11), (32, 9), (41, 12), (42, 22),
           (37, 24), (28, 22), (25, 26), (18, 24), (11, 26), (5, 22))
    p.poly("d", (12, 13), (33, 12), (37, 17), (34, 22), (27, 21), (25, 25),
           (19, 24), (18, 21), (11, 21))
    for x, y, w, h in ((4, 13, 9, 8), (7, 7, 8, 8), (7, 19, 7, 7),
                        (34, 7, 9, 8), (37, 12, 8, 8), (33, 18, 10, 8)):
        shell(p, (x, y, x + w, y + h), "b" if x % 2 else "q")
        p.line("R", (x + 2, y + h - 2), (x + w - 3, y + 3))
        p.put("h", (x + 3, y + 3))
    pipe(p, (15, 16), (15, 9), (30, 9), (32, 13))
    cloth(p, 17, 8, 12, 5)
    window(p, 18, 14, 10, live)
    p.poly("b", (19, 18), (28, 16), (30, 18), (23, 22), (19, 21))
    p.line("B", (20, 18), (27, 17))
    p.put("h", (22, 19), (25, 19))
    chimney(p, 38, 5, live)
    lamp(p, 30, 23, live)


def den(p, live):
    shell(p, (4, 10, 26, 26), "q")
    p.poly("k", (6, 18), (8, 12), (18, 10), (25, 13), (26, 21),
           (22, 25), (17, 24), (15, 28), (8, 27))
    p.poly("b", (7, 17), (9, 13), (18, 11), (24, 14), (25, 20), (20, 24),
           (16, 22), (8, 23))
    cloth(p, 8, 15, 15, 6)
    p.line("b", (9, 24), (15, 24), width=2)
    window(p, 10, 25, 5, live)
    p.line("k", (21, 15), (21, 6), (25, 3), width=3)
    p.line("Q", (20, 14), (20, 6), (24, 3))
    p.line("S", (16, 6), (20, 7), (27, 6), (29, 4), width=2)
    p.line("h", (16, 5), (21, 6), (27, 5))
    p.put("G" if live else "g", (24, 3))
    lamp(p, 23, 22, live)


def nailer(p, live):
    shell(p, (1, 6, 13, 14))
    cloth(p, 5, 10, 5, 3)
    p.line("k", (6, 9), (12, 3), (13, 2), width=4)
    p.line("b", (7, 9), (13, 3), width=3)
    p.line("S", (7, 8), (13, 2), width=2)
    p.line("h", (8, 7), (12, 3))
    p.line("q", (11, 1), (14, 4), width=2)
    p.put("k", (13, 1), (14, 2))
    p.ellipse("B", (3, 6, 8, 10))
    p.put("k", (4, 8), (5, 8))
    lamp(p, 10, 10, live)


def thumper(p, live):
    for x in (4, 23):
        shell(p, (x - 1, 9, x + 5, 27))
    p.ellipse("k", (8, 11, 24, 28))
    p.ellipse("a", (11, 17, 21, 26))
    p.ellipse("k", (12, 17, 20, 24))
    pipe(p, (6, 23), (8, 5), (23, 5), (25, 23))
    p.line("s", (10, 5), (10, 20))
    p.line("S", (21, 6), (21, 21))
    y = 12 if live else 9
    shell(p, (10, y, 22, y + 11), "q")
    p.line("s", (13, y + 2), (18, y + 2))
    p.line("R", (13, y + 8), (19, y + 8))
    p.rect("b", (14, y + 10, 18, y + 13))
    cloth(p, 11, 4, 9, 4)
    chimney(p, 25, 11, live)
    lamp(p, 5, 21, live)
    window(p, 22, 24, 4, live)


FINE_DESIGNS = (minehead, shaft, kettle, burrow, yard, den, nailer, thumper)

# C64 drawings are independent. The indices encode transparent, black,
# grey and each character cell's one available accent.
class Commodore(Pixels):
    colours = (0, 1, 2, 3)

    def __init__(self, size):
        self.image = Image.new("L", size)
        self.draw = ImageDraw.Draw(self.image)


def c_shell(p, box):
    x, y, r, b = box
    p.ellipse(1, box)
    p.ellipse(2, (x + 1, y + 1, r - 1, b - 2))
    p.line(1, (x + 2, b - 3), (r - 2, b - 3))


def c_stack(p, x, y, live):
    p.rect(1, (x, y, x + 3, y + 6))
    p.line(2, (x, y + 1), (x, y + 5))
    p.line(2, (x + 1, y), (x + 3, y))
    p.put(3 if live else 2, (x + 1, y + 2))


def c_minehead(p, live):
    c_shell(p, (2, 11, 21, 28))
    p.ellipse(1, (5, 14, 18, 26))
    p.line(3, (8, 24), (15, 24))
    p.line(2, (11, 10), (6, 24), width=2)
    p.line(2, (12, 10), (17, 24), width=2)
    p.line(2, (12, 13), (12, 22))
    p.ellipse(1, (6, 3, 16, 16))
    p.ellipse(2, (7, 4, 15, 15))
    p.ellipse(1, (8, 6, 14, 13))
    if live:
        p.line(2, (9, 7), (13, 12))
    else:
        p.line(2, (11, 6), (11, 13))
    p.line(2, (8, 10), (14, 10))
    p.put(3, (11, 10))
    c_shell(p, (1, 13, 6, 22))
    p.line(3, (2, 16), (4, 16))
    c_stack(p, 18, 8, live)


def c_shaft(p, live):
    c_shell(p, (0, 3, 7, 14))
    p.ellipse(1, (1, 6, 6, 13))
    p.line(2, (2, 7), (2, 13))
    p.line(2, (5, 7), (5, 13))
    for y in (8, 10, 12):
        p.line(2, (2, y), (5, y))
    p.line(2, (2, 4), (5, 4))
    p.line(3, (2, 5), (4, 5))
    p.put(3, (6, 9 if live else 8))


def c_kettle(p, live):
    p.line(1, (4, 12), (1, 12), (1, 22), (6, 24), width=2)
    p.line(2, (4, 12), (1, 12), (1, 21), (5, 23))
    c_shell(p, (2, 6, 13, 27))
    p.line(1, (6, 8), (5, 14), (5, 19), (7, 24))
    p.rect(1, (7, 14, 11, 20))
    p.rect(3, (7, 15, 10, 17))
    p.put(3, (8, 21), (10, 21 if live else 22))
    c_stack(p, 10, 5, live)
    p.line(1, (12, 23), (14, 21), (14, 17))
    p.put(2, (14, 19))


def c_burrow(p, live):
    p.poly(1, (1, 21), (3, 13), (7, 8), (11, 10), (14, 17), (15, 24),
           (11, 25), (10, 28), (5, 28), (3, 25), (1, 25))
    p.poly(2, (2, 20), (4, 13), (7, 10), (11, 12), (13, 18),
           (14, 22), (10, 22), (7, 17), (4, 22))
    p.line(1, (3, 18), (6, 13), (10, 13))
    p.line(3, (5, 14), (8, 14), (9, 16))
    p.line(2, (4, 23), (7, 18), (10, 23))
    p.rect(3, (6, 23, 8, 24))
    p.put(2 if live else 1, (7, 24))
    c_stack(p, 11, 8, live)


def c_yard(p, live):
    p.poly(1, (1, 15), (3, 9), (8, 8), (11, 11), (16, 8), (20, 7),
           (23, 14), (22, 23), (18, 27), (15, 25), (10, 28), (6, 26), (3, 27))
    for box in ((1, 12, 8, 22), (3, 8, 9, 17), (3, 18, 10, 26),
                (15, 7, 22, 17), (17, 14, 23, 22), (15, 19, 21, 26)):
        c_shell(p, box)
    p.line(2, (7, 14), (8, 9), (15, 9), (16, 13))
    p.poly(3, (9, 10), (14, 10), (16, 13), (9, 13))
    p.line(2, (8, 19), (14, 17), (15, 20), (10, 22), width=2)
    p.put(3, (12, 19 if live else 20), (10, 15), (12, 15), (14, 15))
    p.line(3, (10, 25), (13, 25))
    c_stack(p, 18, 4, live)


def c_den(p, live):
    c_shell(p, (2, 11, 13, 26))
    p.poly(1, (3, 25), (3, 15), (9, 11), (13, 15), (13, 22), (9, 25),
           (8, 28), (3, 28))
    p.poly(3, (4, 16), (9, 13), (12, 15), (11, 21), (8, 22), (4, 21))
    p.line(1, (7, 15), (7, 21))
    p.line(2, (4, 24), (8, 24))
    p.line(3, (4, 26), (7, 26))
    p.line(1, (10, 14), (10, 4), (13, 2), width=2)
    p.line(2, (10, 13), (10, 5), (12, 3))
    p.line(2, (7, 5), (10, 6), (14, 4))
    p.put(3 if live else 2, (13, 2))


def c_nailer(p, live):
    c_shell(p, (0, 6, 6, 14))
    p.line(1, (2, 10), (6, 2), width=3)
    p.line(2, (2, 9), (6, 2))
    p.line(1, (5, 1), (7, 3), width=2)
    p.put(2, (5, 1), (7, 3))
    p.line(3, (2, 11), (4, 11))
    p.put(3, (5, 9 if live else 10))


def c_thumper(p, live):
    c_shell(p, (1, 8, 5, 27))
    c_shell(p, (10, 8, 14, 27))
    p.ellipse(1, (3, 14, 12, 29))
    p.ellipse(3, (5, 21, 10, 26))
    p.ellipse(1, (6, 21, 9, 24))
    for colour, width in ((1, 3), (2, 1)):
        p.line(colour, (2, 22), (3, 5), (12, 5), (13, 23), width=width)
    p.line(3, (5, 5), (10, 5), width=2)
    y = 12 if live else 9
    c_shell(p, (4, y, 11, y + 12))
    p.line(1, (5, y + 5), (10, y + 5))
    p.rect(2, (7, y + 10, 8, y + 13))
    p.put(3, (2, 20), (13, 22))


C64_DESIGNS = (c_minehead, c_shaft, c_kettle, c_burrow, c_yard, c_den, c_nailer, c_thumper)


def excavation(p, phase, rng, c64):
    """Open the same fault in place, keeping the near lip in front of the rising roof."""
    w, h = p.image.size
    x, y = w // 2, h // 2 + 2
    rx, ry = w // 2 - 1, h // 2 - 4
    rock, edge, dark, hollow, ember, bright = (
        (1, 2, 1, 1, 2, 3) if c64 else ("D", "q", "d", "k", "a", "y")
    )
    if phase < 4:
        rim = [(x - rx, y - 2), (x - rx + 2, y - ry + 2),
               (x - rx // 2, y - ry), (x + rx // 2, y - ry + 1),
               (x + rx - 1, y - ry // 2), (x + rx, y + 1),
               (x + rx - 2, y + ry - 2), (x + rx // 2, y + ry),
               (x - rx // 2, y + ry - 1), (x - rx + 1, y + ry // 2)]
        if phase != 0:
            p.poly(rock, *rim)
        p.line(dark, *rim, rim[0])
        p.line(edge, *rim[:4])
        for dx, dy in ((-rx + 2, -ry + 2), (rx // 2, -ry + 1),
                       (-rx + 1, 2), (rx - 2, ry - 2)):
            sx, sy = x + dx, y + dy
            elbow = (sx - dx // 3, sy + (y - sy) // 3 + 1)
            fork = (x + (sx - x) // 4, y + (sy - y) // 4)
            p.line(dark, (sx, sy), elbow, fork, (x, y))
            if phase == 0:
                p.line(dark, elbow, (elbow[0] + dx // 4, elbow[1] + 3))
                p.put(edge, (elbow[0], elbow[1] - 1))
    else:
        p.ellipse(dark, (1, y - ry // 2, w - 2, y + ry))
        p.line(rock, (2, y + ry // 2), (w // 5, y + ry - 1), (w // 3, y + ry))

    inset = max(1, rx // 7)
    if phase in (1, 2, 3):
        bottom = y + ry - 1
        p.ellipse(hollow, (x - rx + inset, y - ry + 2, x + rx - inset, bottom))
        p.line(ember, (x - rx // 2, bottom - 3), (x - rx // 3, bottom - 1),
               (x + rx // 3, bottom - 1), (x + rx // 2, bottom - 3))
        p.line(bright, (x - max(1, rx // 4), bottom - 2),
               (x + rx // 4, bottom - 2))
        if phase in (1, 2):
            p.put(ember, (x - rx // 2, bottom - 5), (x + rx // 2, bottom - 4))
    for _ in range(max(4, w // 2)):
        px, py = rng.randrange(1, w - 1), rng.randrange(y - ry + 1, y + ry + 2)
        if p.image.getpixel((px, py)) == (0 if c64 else (0, 0, 0, 0)):
            p.put(rock, (px, py))
        elif phase == 0:
            p.put(edge if rng.randrange(4) == 0 else dark, (px, py))


def emerge(p, roof, phase, rng, c64):
    w, h = p.image.size
    dy = (max(4, h // 5) if phase == 2 else max(2, h // 11))
    roof = roof.crop((0, -dy, w, h - dy))
    mask = roof.point([0, 255, 255, 255] + [0] * 252) if c64 else roof.getchannel("A")
    lip = ImageDraw.Draw(mask)
    if phase == 2:
        mid = w // 2
        lip.polygon([(0, h // 2 - 1), (mid // 2, h // 2 + 1),
                     (mid, h // 2 + 3), (mid + mid // 2, h // 2 + 1),
                     (w, h // 2 - 1), (w, h), (0, h)], fill=0)
    else:
        lip.polygon([(0, h - 4), (w // 4, h - 4), (w // 2, h - 2),
                     (3 * w // 4, h - 5), (w, h - 5), (w, h), (0, h)], fill=0)
    p.image.paste(roof, mask=mask)
    for _ in range(max(3, w // (4 if phase == 3 else 7))):
        x = rng.randrange(1, w - 1)
        bottom = [y for y in range(h) if mask.getpixel((x, y))]
        if bottom:
            y = bottom[-1]
            p.line(1 if c64 else "q", (x, y), (x, min(h - 2, y + rng.randrange(1, 4))))
            if not c64:
                p.put("Q", (x, y))


def ruins(p, roof, rng, c64):
    w, h = p.image.size
    # Three tilted remains retain scraps of the structure's specific materials.
    # Shift the roof pieces down into the debris bed, keeping their torn edges.
    for left, right, drop in ((1, w // 3 + 1, h // 6), (w // 3, 2 * w // 3, h // 4),
                              (2 * w // 3, w - 1, h // 7)):
        upper = h // 3 + rng.randrange(4)
        fragment = roof.crop((left, upper, right, h - drop - 2))
        fw, fh = fragment.size
        mask = fragment.point([0] + [255] * 255) if c64 else fragment.getchannel("A")
        cuts = ImageDraw.Draw(mask)
        cuts.polygon([(0, 0), (fw, 0), (fw, max(1, fh // 4)),
                      (fw // 2, 1), (0, fh // 3)], fill=0)
        cuts.polygon([(0, fh), (fw, fh), (fw, 2 * fh // 3),
                      (fw // 2, fh - 2), (0, fh - 2)], fill=0)
        p.image.paste(fragment, (left, upper + drop), mask)
    for _ in range(max(6, w // 2)):
        x = rng.randrange(1, w - 3)
        y = rng.randrange(h // 2, h - 2)
        dx, dy = rng.choice(((1, 0), (1, 1), (2, -1), (0, 2), (3, 0)))
        p.line(1 if c64 else "R", (x, y), (x + dx, y + dy), width=2)
        p.put(2 if c64 else rng.choice("bBQS"), (x, y))
    x, y = w // 2, h // 2 + 1
    p.line(2 if c64 else "b", (x - 2, y + 2), (x, y), (x + 2, y - 1))
    p.put(3 if c64 else "o", (x + 2, y))


def damaged(p, c64):
    w, h = p.image.size
    x, y = w // 2 + 1, h // 2
    p.line(1 if c64 else "k", (x + 2, y + 5), (x, y + 2),
           (x + 1, y), (x - 2, y - 3), width=2)
    p.put(3 if c64 else "o", (x + 1, y + 1), (x, y + 3))
    for dx, dy, r in ((0, -2, 1), (2, -5, 1), (3, -8, 2), (5, -12, 2)):
        if y + dy < 1:
            continue
        p.ellipse(1 if c64 else "d", (x + dx - r, y + dy - r, x + dx + r, y + dy + r))
        p.put(2 if c64 else "q", (x + dx - r // 2, y + dy - 1))


def c64_palette(p, name):
    """Assign the free ink by hardware character cell, everywhere in the sheet."""
    w, h = p.size
    output = Image.new("RGBA", p.size)
    for y in range(h):
        for x in range(w):
            ink = p.getpixel((x, y))
            if not ink:
                continue
            cell_x, cell_y = x // 4, y // 8
            yellow = cell_y >= h // 8 - 1 or (name in ("kettle", "yard") and cell_y == 1 and cell_x >= 2)
            hue = YELLOW if yellow else GREEN
            output.putpixel((x, y), tuple(bytes.fromhex((BLACK, GREY, hue)[ink - 1][1:])) + (255,))
    return output


def draw_frames(name, index, size, c64):
    w, h = size
    design = (C64_DESIGNS if c64 else FINE_DESIGNS)[index]
    canvas = Commodore if c64 else Pixels
    frames = []
    for phase in range(8):
        p, roof = canvas(size), canvas(size)
        rng = random.Random(137 + index)
        excavation(p, phase, rng, c64)
        if phase >= 2:
            design(roof, phase == 5)
        if phase in (2, 3):
            emerge(p, roof.image, phase, rng, c64)
        if phase in (4, 5, 6):
            if c64:
                p.image.paste(roof.image, mask=roof.image.point([0] + [255] * 255))
            else:
                p.image.alpha_composite(roof.image)
        if phase == 6:
            damaged(p, c64)
        if phase == 7:
            ruins(p, roof.image, rng, c64)
        frames.append(c64_palette(p.image, name) if c64 else p.image.resize((w * 2, h * 2), NEAREST))
    return frames


def save_sheets(roster):
    sets = {}
    for kind in ("fine", "c64"):
        sets[kind] = {}
        folder = HERE / kind / "buildings"
        folder.mkdir(parents=True, exist_ok=True)
        for index, name in enumerate(IDS):
            tw, th = roster[name]["size"]
            c64 = kind == "c64"
            frames = draw_frames(name, index, (tw * (8 if c64 else 16), th * 16), c64)
            sets[kind][name] = frames
            w, h = frames[0].size
            sheet = Image.new("RGBA", (w * 8, h))
            for i, frame in enumerate(frames):
                sheet.paste(frame, (i * w, 0))
            sheet.save(folder / (name + ".png"))
    return sets


def preview(frame, kind, scale):
    xscale = scale * (2 if kind == "c64" else 1)
    w, h = frame.size
    return frame.resize((w * xscale, h * scale), NEAREST)


def save_overview(sets):
    scale, label, gap = 2, 79, 6
    width = label + 8 * (96 * scale + gap)
    height = sum(22 + sum(max(28, preview(frames[0], kind, scale).height) + gap
                         for frames in sheets.values()) for kind, sheets in sets.items()) + 8
    board = Image.new("RGB", (width, height), GROUND)
    draw = ImageDraw.Draw(board)
    top = 0
    for kind, sheets in sets.items():
        draw.text((8, top + 5), kind.upper(), fill=FINE["amber2"])
        for i, stage in enumerate(("Fracture", "Open", "Roof", "Last lift", "Done", "Active", "Damaged", "Rubble")):
            draw.text((label + i * (96 * scale + gap), top + 5), stage, fill=FINE["steel3"])
        top += 22
        for name, frames in sheets.items():
            first = preview(frames[0], kind, scale)
            draw.text((8, top + 5), name, fill=FINE["steel3"])
            for i, frame in enumerate(frames):
                enlarged = preview(frame, kind, scale)
                board.paste(enlarged, (label + i * (96 * scale + gap), top), enlarged)
            top += max(28, first.height) + gap
    board.save(HERE / "buildings-look.png")


def save_animation(fine):
    frames = []
    for i, label in enumerate(("Fracture", "Open", "Roof", "Last lift", "Done", "Active")):
        board = Image.new("RGB", (584, 238), GROUND)
        draw = ImageDraw.Draw(board)
        draw.text((12, 7), label, fill=FINE["amber2"])
        for name, left in (("minehead", 0), ("yard", 292)):
            sprite = preview(fine[name][i], "fine", 3)
            board.paste(sprite, (left + 2, 22), sprite)
            draw.text((left + 12, 219), name, fill=FINE["steel3"])
        frames.append(board)
    frames[0].save(HERE / "building.gif", save_all=True, append_images=frames[1:],
                   duration=[450, 450, 450, 450, 700, 900], loop=0)


if __name__ == "__main__":
    roster = tomllib.loads((ROOT / "rules/roster.toml").read_text(encoding="utf-8"))["buildings"]
    sets = save_sheets(roster)
    save_overview(sets)
    save_animation(sets["fine"])
