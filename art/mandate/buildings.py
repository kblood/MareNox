"""Draw the Mandate building sheets and previews with Pillow.

The fine art is drawn on the 16-dot game grid, then doubled for the fine
sheets. C64 art has its own drawings on the native wide-dot grid.
Run from anywhere with Python 3.11+ and Pillow.
"""
import json
from pathlib import Path
import random
import tomllib

from PIL import Image, ImageDraw

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
FINE = json.loads((ROOT / "art/palette.json").read_text())["colours"]
C64 = {"k": "#000000", "g": "#b2b2b2", "y": "#eada70", "r": "#842f2a"}
GROUND = FINE["dust2"]
ORDER = ("landing", "panels", "refinery", "barracks", "bay", "pad", "gatekeeper", "driver")
STAGES = ("Foundation", "Frame", "Walls & crane", "Fold away", "Done", "Active", "Damaged", "Rubble")


class Dots:
    def __init__(self, size, palette):
        self.image = Image.new("RGBA", size)
        self.draw = ImageDraw.Draw(self.image)
        self.palette = palette

    def box(self, x, y, w, h, colour):
        self.draw.rectangle((x, y, x + w - 1, y + h - 1), self.palette[colour])

    def poly(self, points, colour):
        self.draw.polygon(points, self.palette[colour])

    def line(self, points, colour):
        self.draw.line(points, self.palette[colour])


class Fine(Dots):
    def __init__(self, size):
        super().__init__(size, FINE)

    def plate(self, x, y, w, h, top="steel3", side="steel1"):
        self.box(x, y, w, h, "ink")
        self.box(x + 1, y + 1, w - 2, h - 3, top)
        self.box(x + 1, y + h - 2, w - 2, 1, side)
        self.box(x + w - 2, y + 1, 1, h - 3, side)
        if w >= 7 and h >= 6:
            for bx in (x + 2, x + w - 3):
                self.box(bx, y + 2, 1, 1, "steel0")
                self.box(bx, y + h - 3, 1, 1, "steel0")

    def stripe(self, x, y, w):
        self.box(x, y, w, 2, "amber2")
        for p in range(x + 1, x + w - 1, 3):
            self.line([(p, y + 1), (p + 1, y)], "ink")

    def team(self, x, y, w, h):
        self.box(x, y, w, h, "team0")
        self.box(x, y, w - 1, h - 1, "team1")
        self.box(x, y, w - 1, 1, "team2")
        self.box(x, y, 1, 1, "team3")

    def lamp(self, x, y, active):
        self.box(x, y, 3, 2, "red0")
        self.box(x, y, 2, 1, "red1")
        if active:
            self.box(x, y, 1, 1, "amber2")

    def glass(self, x, y, w, active):
        self.box(x, y, w, 3, "night")
        self.box(x + 1, y + 1, w - 2, 1, "cyan2" if active else "cyan1")
        for p in range(x + 4, x + w - 1, 4):
            self.box(p, y + 1, 1, 1, "steel0")


def fine_landing(d, stage):
    for x in (4, 36):
        for y in (3, 21):
            inner_x = x + (6 if x == 4 else -5)
            d.plate(inner_x, y + (5 if y == 3 else -2), 8, 6, "steel2")
            d.plate(x, y, 8, 8)
            d.stripe(x + 1, y + 4, 6)
    d.plate(11, 5, 26, 22)
    d.plate(14, 7, 20, 13, "steel2", "steel0")
    d.plate(17, 8, 14, 10, "steel3")
    if stage == 2:
        d.box(19, 9, 10, 6, "night")
        d.line([(20, 10), (27, 13)], "steel1")
        d.line([(27, 10), (20, 13)], "steel2")
    else:
        d.team(20, 10, 8, 4)
    d.box(13, 19, 22, 5, "steel0")
    for x in (14, 29):
        d.glass(x, 20, 5, stage == 5)
    d.plate(20, 19, 8, 11, "steel2")
    d.stripe(21, 26, 6)
    d.lamp(15, 23, stage == 5)
    d.lamp(30, 23, stage == 5)
    if stage != 2:
        for x in (8, 33):
            d.plate(x, 12, 7, 8, "amber1")
            d.box(x + 2, 14, 3, 3, "steel0")


def fine_panels(d, stage):
    d.plate(13, 3, 6, 25, "steel2")
    d.team(14, 4, 4, 10)
    d.team(14, 18, 4, 9)
    for x in (3, 19):
        for y in (5, 16):
            d.plate(x + 4, y + 7, 6, 5, "steel2")
            d.plate(x, y, 11, 9, "steel1", "night")
            if stage == 2 and x == 19 and y == 5:
                continue
            d.box(x + 1, y + 1, 9, 6, "cyan0")
            for offset in (1, 4, 7):
                d.box(x + offset, y + 1, 2, 6, "steel0")
                d.box(x + offset, y + 1, 2, 1, "cyan1")
            d.box(x + 1, y + 4, 9, 1, "night")
    d.plate(11, 26, 10, 5)
    d.stripe(12, 28, 8)
    d.lamp(14, 26, stage == 5)


def fine_tank(d, x, y, active):
    d.plate(x + 5, y + 12, 5, 6, "steel2")
    d.poly([(x, y + 4), (x + 4, y), (x + 10, y), (x + 14, y + 4),
            (x + 14, y + 11), (x + 10, y + 15), (x + 4, y + 15), (x, y + 11)], "ink")
    d.poly([(x + 1, y + 4), (x + 5, y + 1), (x + 10, y + 1),
            (x + 13, y + 5), (x + 13, y + 11), (x + 10, y + 14),
            (x + 5, y + 14), (x + 1, y + 10)], "steel1")
    d.poly([(x + 1, y + 5), (x + 5, y + 1), (x + 10, y + 1), (x + 12, y + 3),
            (x + 10, y + 9), (x + 5, y + 10), (x + 1, y + 8)], "steel3")
    d.team(x + 2, y + 6, 11, 4)
    d.plate(x + 5, y + 2, 5, 4, "steel2")
    d.lamp(x + 6, y + 11, active)


def fine_refinery(d, stage):
    d.plate(5, 15, 37, 10)
    d.glass(7, 21, 9, stage == 5)
    d.plate(26, 4, 17, 22, "steel2")
    d.plate(30, 14, 12, 17, "steel1")
    d.box(32, 16, 8, 13, "night")
    for y in (20, 23, 26, 29):
        d.box(32, y, 8, 1, "steel2")
    d.stripe(31, 16, 10)
    d.glass(28, 10, 13, stage == 5)
    d.plate(27, 5, 14, 4, "amber1")
    fine_tank(d, 3, 4, stage == 5)
    if stage != 2:
        fine_tank(d, 17, 7, stage == 5)


def fine_barracks(d, stage):
    d.plate(5, 5, 22, 22, "steel1", "steel0")
    d.poly([(5, 9), (10, 3), (21, 3), (26, 9), (26, 22), (21, 26),
            (10, 26), (5, 22)], "ink")
    d.poly([(6, 9), (11, 4), (20, 4), (25, 9), (25, 21), (20, 24),
            (11, 24), (6, 21)], "steel1")
    d.poly([(6, 11), (11, 5), (20, 5), (23, 9), (21, 20),
            (18, 23), (11, 23), (7, 20)], "steel2")
    d.box(11, 5, 8, 17, "steel3")
    for y in (8, 14, 20):
        d.line([(6, y + 2), (11, y), (20, y), (25, y + 2)], "steel0")
    d.team(11, 9, 9, 5)
    if stage == 2:
        d.box(11, 15, 9, 5, "night")
        d.line([(11, 19), (19, 15)], "steel2")
    else:
        d.team(11, 15, 9, 5)
    d.plate(2, 15, 5, 8, "amber1")
    d.plate(25, 15, 5, 8, "amber1")
    if stage != 2:
        d.plate(11, 21, 11, 10)
        d.glass(13, 23, 7, stage == 5)
        d.box(14, 27, 5, 2, "night")
        d.stripe(12, 29, 9)


def fine_bay(d, stage):
    d.plate(4, 5, 40, 22)
    d.plate(7, 9, 8, 18, "steel2")
    d.plate(33, 9, 8, 18, "steel2")
    d.plate(14, 10, 20, 21, "steel1", "steel0")
    d.box(16, 15, 16, 14, "night")
    for y in (19, 22, 25, 28):
        d.box(17, y, 14, 1, "steel0")
    d.stripe(16, 26, 16)
    d.plate(11, 7, 26, 10, "steel1" if stage == 2 else "steel3")
    if stage == 2:
        d.box(13, 8, 22, 4, "night")
        for x in (14, 21, 28):
            d.line([(x, 11), (x + 4, 8)], "steel2")
    else:
        d.team(13, 8, 22, 4)
    d.glass(17, 13, 14, stage == 5)
    if stage != 2:
        for x in (7, 36):
            d.plate(x, 18, 5, 9, "amber1")
            d.lamp(x + 1, 20, stage == 5)
            d.box(x + 2, 23, 1, 2, "steel0")


def fine_pad(d, stage):
    d.plate(3, 11, 26, 13, "steel0")
    d.poly([(2, 13), (6, 6), (12, 3), (20, 3), (26, 6), (29, 13), (29, 20),
            (25, 26), (20, 29), (12, 29), (6, 26), (2, 20)], "ink")
    d.poly([(3, 13), (7, 7), (12, 4), (20, 4), (25, 7), (28, 13), (28, 20),
            (24, 25), (20, 28), (12, 28), (7, 25), (3, 20)], "steel2")
    d.poly([(5, 13), (8, 9), (13, 6), (19, 6), (24, 9), (26, 13), (26, 19),
            (23, 23), (19, 25), (13, 25), (8, 23), (5, 19)], "steel0")
    d.team(3, 14, 5, 6)
    d.team(24, 14, 5, 6)
    if stage != 2:
        for x in (11, 19):
            d.box(x, 11, 2, 10, "steel3")
        d.box(13, 15, 6, 2, "steel3")
        d.stripe(12, 25, 8)
        d.stripe(12, 5, 8)
    for x, y in ((7, 9), (22, 9), (7, 22), (22, 22)):
        d.lamp(x, y, stage == 5)


def fine_gatekeeper(d, stage):
    d.plate(2, 7, 12, 8, "steel2")
    d.team(3, 9, 4, 4)
    d.team(9, 9, 4, 4)
    d.stripe(4, 12, 8)
    d.plate(4, 5, 8, 6, "steel3")
    if stage != 2:
        for x in (4, 9):
            d.box(x, 1, 3, 6, "ink")
            d.box(x + 1, 2, 1, 5, "steel2")
        d.lamp(7, 8, stage == 5)


def fine_driver(d, stage):
    d.plate(2, 11, 28, 12, "steel1", "steel0")
    for x in (3, 24):
        d.plate(x, 7, 5, 20, "steel3")
        d.team(x + 1, 17, 3, 6)
    d.box(3, 12, 26, 8, "ink")
    d.box(2, 14, 27, 1, "steel3")
    d.box(2, 17, 27, 1, "steel2")
    for x in range(7, 26, 5):
        d.plate(x, 9, 4, 14, "amber1", "amber0")
        d.box(x + 1, 12, 2, 8, "amber2")
        d.box(x + 1, 15, 2, 2, "white" if stage == 5 else "steel0")
    if stage != 2:
        d.plate(13, 20, 10, 8)
        d.team(14, 21, 8, 4)
        d.lamp(17, 25, stage == 5)
        d.stripe(3, 24, 5)
        d.stripe(24, 24, 5)


# The frame rails follow mounting points, including the open spaces between
# solar racks and the narrow trench under the mass driver.
FINE_RAILS = {
    "landing": ((10, 6, 28, 20), (4, 4, 9, 7), (35, 4, 9, 7),
                (4, 22, 9, 7), (35, 22, 9, 7)),
    "panels": ((3, 5, 11, 20), (19, 5, 11, 20), (13, 11, 6, 9)),
    "refinery": ((4, 7, 27, 17), (28, 5, 15, 22), (32, 22, 8, 8)),
    "barracks": ((5, 5, 22, 22), (11, 22, 11, 8)),
    "bay": ((4, 6, 40, 19), (14, 19, 20, 11)),
    "pad": ((7, 5, 18, 23), (3, 11, 26, 11)),
    "gatekeeper": ((2, 7, 12, 7), (5, 4, 6, 6)),
    "driver": ((3, 10, 26, 13), (4, 7, 5, 20), (24, 7, 5, 20)),
}


def fine_foundation(d, w, h):
    d.box(1, 2, w - 2, h - 4, "dust1")
    d.box(2, 3, w - 4, h - 6, "dust2")
    for x in (2, w - 6):
        for y in (3, h - 5):
            d.stripe(x, y, 4)
    for x in range(8, w - 5, 8):
        d.box(x, 4, 2, 1, "dust3")
        d.box(x, h - 5, 2, 1, "dust3")


def fine_crates(d, w, h, stage):
    x = 3
    for y in (h - 8, 6)[:2 if h > 16 else 1]:
        d.plate(x, y, 5, 5, "amber1", "amber0")
        d.box(x + 2, y + 1, 1, 2, "amber2")
        x += 3
    if stage == 0:
        d.plate(w // 2, h // 2 - 2, 6, 5, "amber1", "amber0")
        d.team(w // 2 + 1, h // 2 - 1, 4, 2)
        if h > 16:
            d.plate(w // 2 - 5, h // 2 + 1, 6, 5, "amber1", "amber0")
            d.box(w // 2 - 3, h // 2 + 2, 2, 2, "amber2")


def fine_frame(d, name):
    for x, y, w, h in FINE_RAILS[name]:
        d.box(x, y, w, h, "steel0")
        d.box(x + 2, y + 2, w - 4, h - 4, "dust1")
        d.line([(x + 1, y + 1), (x + w - 2, y + h - 2)], "steel1")
        d.line([(x + w - 2, y + 1), (x + 1, y + h - 2)], "steel1")
        d.line([(x, y), (x + w - 1, y), (x + w - 1, y + h - 1)], "steel2")
        for bx in (x, x + w - 2):
            for by in (y, y + h - 2):
                d.box(bx, by, 2, 2, "steel3")


def fine_crane(d, w, h, stage):
    x, y = w - 5, h - 7
    end = {0: (x - 2, y - 2), 1: (w // 2 + 3, 4), 2: (w // 2 - 3, h // 2 - 5),
           3: (x - 4, y - 2)}[stage]
    elbow = {0: (x + 1, y - 5), 1: (x - 2, 2), 2: (x - 3, h // 2 - 9),
             3: (x + 1, y - 7)}[stage]
    d.plate(x - 2, y - 1, 6, 6, "amber1")
    d.box(x - 1, y + 2, 4, 1, "ink")
    d.draw.line([(x, y), elbow, end], d.palette["ink"], width=3)
    d.line([(x, y), elbow, end], "amber2")
    d.box(elbow[0] - 1, elbow[1] - 1, 2, 2, "amber1")
    if stage in (1, 2):
        ex, ey = end
        d.line([end, (ex, ey + 4)], "steel3")
        d.box(ex - 1, ey + 4, 3, 2, "amber1")
        d.box(ex - 1, ey + 4, 1, 1, "white")


def fine_damage(d, w, h):
    x, y = 2 * w // 3, h // 3
    d.poly([(x - 3, y + 2), (x + 3, y - 1), (x + 6, y + 2),
            (x + 2, y + 4), (x + 3, y + 8), (x - 2, y + 6)], "ink")
    d.line([(x - 2, y + 5), (x + 2, y + 6), (x + 1, y + 3)], "rust1")
    d.box(x - 1, y + 4, 2, 1, "red1")
    for dx, dy, size in ((1, 1, 4), (2, -2, 5), (0, -4, 4)):
        sx, sy = x + dx, y + dy
        d.poly([(sx - 1, sy + 1), (sx, sy), (sx + size - 2, sy),
                (sx + size - 1, sy + 1), (sx + size - 2, sy + 2),
                (sx, sy + 2)], "dust3")
        d.box(sx, sy, size - 2, 1, "dust4")


def fine_rubble(d, name, w, h):
    rng = random.Random(name)
    for x, y, rw, rh in FINE_RAILS[name]:
        d.poly([(x, y + 2), (x + rw - 1, y), (x + rw - 2, y + rh // 2),
                (x + rw - 3, y + rh - 1), (x + 1, y + rh - 2)], "dust0")
        d.line([(x + 1, y + rh // 2), (x + rw // 3, y + 1),
                (x + rw // 2, y + 2)], "steel1")
        d.line([(x + rw // 2, y + rh - 2), (x + rw - 3, y + rh - 4),
                (x + rw - 2, y + rh // 2)], "steel0")
        for _ in range(max(4, (rw + rh) // 3)):
            sx = rng.randrange(x, min(x + rw - 1, w - 4))
            sy = rng.randrange(y, min(y + rh, h - 3))
            chip = rng.randint(2, 5)
            d.poly([(sx, sy + 1), (sx + 1, sy), (sx + chip - 1, sy),
                    (sx + chip - 2, sy + 2), (sx, sy + 2)], "ink")
            d.line([(sx + 1, sy), (sx + chip - 1, sy)], rng.choice(("steel1", "steel2", "rust1")))
    d.box(w // 2, h // 2, 3, 1, "rust2")
    d.box(w // 2 + 1, h // 2 + 1, 1, 1, "red0")



class Wide(Dots):
    def __init__(self, size):
        super().__init__(size, C64)

    def shell(self, x, y, w, h):
        self.box(x, y, w, h, "k")
        self.box(x + 1, y + 1, w - 2, h - 2, "g")

    def stripe(self, x, y, w):
        for p in range(x, x + w):
            self.box(p, y + (p - x) % 2, 1, 2, "y")

    def slit(self, x, y, w, active):
        self.box(x, y, w, 3, "k")
        self.box(x, y + 1, w, 1, "g")
        if active:
            self.box(x + w // 2, y + 1, 1, 1, "y")


def wide_landing(d, stage):
    for x in (2, 17):
        for y in (3, 21):
            d.shell(x + (2 if x == 2 else -2), y + 3, 5, 5)
            d.shell(x, y, 5, 8)
            d.stripe(x + 1, y + 4, 3)
    d.shell(5, 5, 14, 22)
    d.shell(8, 7, 8, 11)
    d.box(9, 10, 6, 4, "k" if stage == 2 else "y")
    d.line([(9, 13), (14, 13)], "k")
    if stage == 2:
        d.line([(9, 13), (14, 10)], "g")
    d.box(6, 18, 12, 4, "k")
    d.box(7, 19, 3, 1, "g")
    d.box(14, 19, 3, 1, "g")
    if stage >= 4:
        d.box(7, 20, 2, 1, "r")
        d.box(15, 20, 2, 1, "r")
    if stage == 5:
        d.box(8, 20, 1, 1, "g")
        d.box(15, 20, 1, 1, "g")
    if stage != 2:
        d.shell(9, 20, 6, 10)
        d.stripe(10, 26, 4)


def wide_panels(d, stage):
    d.shell(6, 3, 4, 26)
    d.box(7, 5, 2, 21, "y")
    for x in (1, 9):
        for y in (5, 16, 23):
            d.shell(x, y, 6, 6)
            if stage == 2 and x == 9 and y == 5:
                continue
            d.box(x + 1, y + 2, 4, 3, "k")
            d.box(x + 3, y + 1, 1, 4, "g")
    d.box(6, 27, 4, 3, "k")
    d.box(7, 28, 2, 1, "y" if stage == 5 else "g")
    if stage == 5:
        d.box(7, 25, 2, 2, "k")


def wide_tank(d, x, y, stage):
    d.poly([(x, y + 3), (x + 2, y), (x + 5, y), (x + 7, y + 3),
            (x + 7, y + 11), (x + 5, y + 15), (x + 2, y + 15),
            (x, y + 11)], "k")
    d.poly([(x + 1, y + 3), (x + 3, y + 1), (x + 5, y + 1),
            (x + 6, y + 3), (x + 6, y + 11), (x + 5, y + 13),
            (x + 2, y + 13), (x + 1, y + 10)], "g")
    d.box(x + 1, y + 6, 6, 3, "y")
    d.box(x + 3, y + 3, 2, 2, "k")
    d.box(x + 4, y + 11, 1, 1, "y" if stage == 5 else "k")


def wide_refinery(d, stage):
    d.shell(2, 15, 18, 10)
    d.shell(13, 4, 9, 18)
    d.slit(15, 8, 5, stage == 5)
    d.shell(15, 15, 7, 16)
    d.box(17, 16, 3, 14, "k")
    for y in (21, 24, 27, 29):
        d.box(16, y, 5, 1, "g")
    d.stripe(16, 17, 5)
    wide_tank(d, 1, 4, stage)
    if stage != 2:
        wide_tank(d, 7, 8, stage)


def wide_barracks(d, stage):
    d.poly([(2, 9), (5, 3), (11, 3), (14, 9), (14, 22),
            (11, 26), (5, 26), (2, 22)], "k")
    d.poly([(3, 9), (6, 4), (10, 4), (13, 9), (13, 21),
            (10, 24), (6, 24), (3, 21)], "g")
    d.box(4, 11, 1, 11, "k")
    d.box(11, 10, 1, 12, "k")
    for y in (8, 14, 20):
        d.line([(3, y + 2), (6, y), (10, y), (13, y + 2)], "k")
    d.box(6, 9, 4, 4, "y")
    d.box(6, 15, 4, 4, "k" if stage == 2 else "y")
    if stage == 2:
        d.line([(6, 18), (9, 15)], "g")
    d.shell(1, 16, 4, 8)
    d.shell(11, 16, 4, 8)
    if stage != 2:
        d.shell(5, 21, 6, 10)
        d.slit(6, 23, 4, stage == 5)
        d.box(7, 26, 2, 3, "k")
        d.stripe(6, 28, 4)


def wide_bay(d, stage):
    d.shell(2, 5, 20, 21)
    d.shell(6, 11, 12, 20)
    d.box(8, 17, 8, 12, "k")
    for y in (21, 24, 27):
        d.box(8, y, 8, 1, "g")
    d.stripe(8, 27, 8)
    d.shell(5, 7, 14, 11)
    d.box(6, 9, 12, 3, "k" if stage == 2 else "y")
    if stage == 2:
        for x in (6, 10, 14):
            d.line([(x, 11), (x + 2, 9)], "g")
    d.slit(8, 13, 8, stage == 5)
    if stage != 2:
        for x in (3, 18):
            d.shell(x, 17, 3, 9)
            if stage >= 4:
                d.box(x + 1, 20, 1, 2, "r")
            if stage == 5:
                d.box(x + 1, 20, 1, 1, "g")


def wide_pad(d, stage):
    d.poly([(1, 12), (4, 5), (7, 3), (9, 3), (12, 5), (14, 12),
            (14, 21), (11, 27), (9, 29), (6, 29), (4, 27), (1, 21)], "k")
    d.poly([(2, 12), (5, 6), (7, 4), (9, 4), (11, 6), (13, 12),
            (13, 21), (10, 26), (9, 27), (6, 27), (5, 26), (2, 21)], "g")
    d.poly([(4, 12), (6, 8), (9, 8), (11, 12), (11, 22), (9, 25),
            (6, 25), (4, 22)], "k")
    for x in (2, 12):
        d.box(x, 14, 2, 5, "y")
        if stage == 5:
            d.box(x, 13, 2, 1, "y")
    if stage != 2:
        d.box(5, 11, 2, 11, "g")
        d.box(9, 11, 2, 11, "g")
        d.box(7, 15, 2, 3, "g")
        d.stripe(6, 6, 4)
        d.stripe(6, 24, 4)


def wide_gatekeeper(d, stage):
    d.shell(0, 7, 8, 8)
    d.box(1, 9, 1, 4, "y")
    d.box(6, 9, 1, 4, "y")
    d.shell(1, 5, 6, 6)
    if stage != 2:
        for x in (2, 5):
            d.box(x - 1, 1, 2, 6, "k")
            d.box(x, 2, 1, 5, "g")
        d.box(3, 9, 2, 2, "y" if stage == 5 else "k")
    d.stripe(2, 12, 4)


def wide_driver(d, stage):
    d.shell(1, 10, 14, 14)
    d.shell(1, 7, 4, 20)
    d.shell(11, 7, 4, 20)
    d.box(0, 13, 16, 7, "k")
    d.box(0, 14, 16, 1, "g")
    d.box(0, 18, 16, 1, "g")
    for x in (4, 7, 10, 13):
        d.box(x, 9, 2, 14, "k")
        d.box(x, 10, 1, 12, "y")
        d.box(x, 15, 1, 3, "g" if stage == 5 else "k")
    if stage != 2:
        d.shell(5, 21, 6, 8)
        d.stripe(6, 23, 4)
        d.box(7, 26, 2, 1, "y" if stage == 5 else "k")
        d.stripe(1, 23, 3)
        d.stripe(12, 23, 3)


WIDE_RAILS = {
    "landing": ((4, 6, 16, 20), (2, 4, 5, 7), (17, 4, 5, 7),
                (2, 21, 5, 7), (17, 21, 5, 7)),
    "panels": ((1, 5, 6, 23), (9, 5, 6, 23), (6, 10, 4, 11)),
    "refinery": ((2, 7, 13, 17), (13, 5, 9, 22), (16, 21, 5, 9)),
    "barracks": ((2, 6, 12, 20), (5, 22, 6, 8)),
    "bay": ((2, 6, 20, 19), (7, 19, 10, 11)),
    "pad": ((4, 5, 8, 23), (2, 11, 12, 11)),
    "gatekeeper": ((1, 7, 6, 7), (2, 4, 4, 6)),
    "driver": ((1, 11, 14, 12), (2, 7, 4, 19), (11, 7, 4, 19)),
}


def wide_foundation(d, w, h):
    # Broken corner markings leave the ground visible between the girders.
    for x in (1, w - 3):
        for y in (2, h - 6):
            d.box(x, y, 2, 4, "k")
            d.stripe(x, y, 2)
    for x in range(3, w - 3, 2):
        for y in (3, h - 4):
            d.box(x, y, 1, 2, "g")
    for y in range(7, h - 6, 4):
        d.box(1, y, 1, 2, "g")
        d.box(w - 2, y, 1, 2, "g")


def wide_crates(d, w, h, stage):
    for x, y in ((2, h - 9), (w // 2 - 1, h // 2 - 2))[:2 if stage == 0 else 1]:
        d.box(x, y, 3, 5, "k")
        d.box(x, y, 2, 2, "y")
        d.box(x + 1, y + 2, 1, 2, "g")
    if h > 16:
        d.box(3, 7, 4, 6, "k")
        d.box(3, 7, 3, 2, "y")
        d.box(4, 9, 2, 3, "g")
        d.box(5, 10, 1, 1, "k")


def wide_frame(d, name):
    for x, y, w, h in WIDE_RAILS[name]:
        d.box(x, y, w, h, "k")
        d.line([(x, y), (x + w - 1, y), (x + w - 1, y + h - 1),
                (x, y + h - 1), (x, y)], "g")
        d.line([(x, y), (x + w - 1, y + h - 1)], "g")
        for bx in (x, x + w - 1):
            d.box(bx, y, 1, 2, "y")


def wide_crane(d, w, h, stage):
    x, y = w - 3, h - 6
    end = {0: (x - 1, y - 2), 1: (w // 2 + 1, 4), 2: (w // 2 - 1, h // 2 - 4),
           3: (x - 2, y - 3)}[stage]
    elbow = {0: (x + 1, y - 5), 1: (x - 1, 2), 2: (x - 1, max(2, h // 2 - 8)),
             3: (x + 1, y - 7)}[stage]
    d.shell(x - 1, y, 3, 5)
    d.box(x, y + 1, 1, 3, "y")
    d.line([(x - 1, y), (elbow[0] - 1, elbow[1]), (end[0] - 1, end[1])], "k")
    d.line([(x, y), elbow, end], "y")
    if stage in (1, 2):
        ex, ey = end
        d.box(ex, ey + 1, 1, 3, "g")
        d.box(ex - 1, ey + 4, 2, 2, "y")


def wide_damage(d, w, h):
    x, y = 2 * w // 3, h // 3
    d.poly([(x - 2, y + 1), (x + 1, y), (x + 2, y + 3), (x, y + 5),
            (x + 1, y + 7), (x - 2, y + 5)], "k")
    d.box(x - 1, y + 4, 1, 2, "g")
    for dx, dy in ((0, 1), (1, -2), (0, -4)):
        d.poly([(x + dx - 1, y + dy), (x + dx, y + dy - 1),
                (x + dx + 1, y + dy), (x + dx + 1, y + dy + 1),
                (x + dx - 1, y + dy + 1)], "g")


def wide_rubble(d, name):
    rng = random.Random(name)
    for x, y, w, h in WIDE_RAILS[name]:
        d.poly([(x, y + 2), (x + w - 1, y), (x + w - 1, y + h - 3),
                (x + 1, y + h - 1)], "k")
        d.line([(x + 1, y + h // 3), (x + 1, y + 2), (x + w // 2, y + 1)], "g")
        for _ in range(max(4, (w + h) // 3)):
            sx = rng.randrange(x, x + w - 1)
            sy = rng.randrange(y + 1, y + h - 1)
            d.box(sx, sy, rng.randint(1, 2), 1, "g")
    x, y, _, _ = WIDE_RAILS[name][0]
    d.box(x + 2, y + 2, 1, 2, "y")


FINE_BUILDINGS = (fine_landing, fine_panels, fine_refinery, fine_barracks,
                  fine_bay, fine_pad, fine_gatekeeper, fine_driver)
WIDE_BUILDINGS = (wide_landing, wide_panels, wide_refinery, wide_barracks,
                  wide_bay, wide_pad, wide_gatekeeper, wide_driver)


def frames(name, size, wide):
    w, h = size
    index = ORDER.index(name)
    draw_building = (WIDE_BUILDINGS if wide else FINE_BUILDINGS)[index]
    foundation, crates, frame, crane, damage, rubble = (
        (wide_foundation, wide_crates, wide_frame, wide_crane, wide_damage, wide_rubble)
        if wide else
        (fine_foundation, fine_crates, fine_frame, fine_crane, fine_damage, fine_rubble)
    )
    for stage in range(len(STAGES)):
        d = Wide(size) if wide else Fine(size)
        if stage <= 2 or stage == 7:
            foundation(d, w, h)
        if stage in (1, 2):
            frame(d, name)
        if stage <= 1:
            crates(d, w, h, stage)
        if 2 <= stage <= 6:
            draw_building(d, stage)
        if stage <= 3:
            crane(d, w, h, stage)
        if stage == 6:
            damage(d, w, h)
        if stage == 7:
            if wide:
                rubble(d, name)
            else:
                rubble(d, name, w, h)
        yield d.image if wide else d.image.resize((2 * w, 2 * h), Image.Resampling.NEAREST)


def sheets(buildings):
    sets = {}
    for kind in ("fine", "c64"):
        wide = kind == "c64"
        folder = HERE / kind / "buildings"
        folder.mkdir(parents=True, exist_ok=True)
        for name in ORDER:
            tw, th = buildings[name]["size"]
            pics = list(frames(name, ((8 if wide else 16) * tw, 16 * th), wide))
            w, h = pics[0].size
            sheet = Image.new("RGBA", (w * len(pics), h))
            for i, pic in enumerate(pics):
                sheet.paste(pic, (i * w, 0))
            sheet.save(folder / (name + ".png"))
            sets[(kind, name)] = pics
    return sets


def magnify(pic, kind, scale):
    w, h = pic.size
    stretch = 2 if kind == "c64" else 1
    return pic.resize((w * stretch * scale, h * scale), Image.Resampling.NEAREST)


def overview(sets):
    scale = 6
    margin, pitch, height = 130, 96 * scale + 14, 64 * scale + 12
    board = Image.new("RGB", (margin + len(STAGES) * pitch + 20, 2 * (70 + height * len(ORDER))), GROUND)
    labels = ImageDraw.Draw(board)
    for group, kind in enumerate(("fine", "c64")):
        top = group * (70 + height * len(ORDER))
        labels.text((24, top + 18), kind.upper(), fill=FINE["white"], font_size=26)
        for i, title in enumerate(STAGES):
            x = margin + pitch * i
            labels.text((x + pitch // 2, top + 40), title, anchor="mt", fill=FINE["steel3"], font_size=22)
        for row, name in enumerate(ORDER):
            y = top + 70 + height * row
            labels.text((24, y + height // 2), name.capitalize(), anchor="lm", fill=FINE["steel3"], font_size=21)
            for i, pic in enumerate(sets[(kind, name)]):
                art = magnify(pic, kind, scale * (2 if kind == "c64" else 1))
                x = margin + pitch * i + (pitch - art.width) // 2
                board.paste(art, (x, y + (height - art.height) // 2), art)
    board.save(HERE / "buildings-look.png", optimize=True)


def animation(sets):
    sequence = []
    for frame in range(6):
        board = Image.new("RGB", (810, 460), GROUND)
        labels = ImageDraw.Draw(board)
        labels.text((405, 15), STAGES[frame], anchor="mt", fill=FINE["white"], font_size=18)
        for column, name in enumerate(("landing", "refinery")):
            x = 20 + column * 395
            labels.text((x + 192, 34), name.capitalize(), anchor="mt", fill=FINE["steel3"], font_size=15)
            for kind, y, scale in (("fine", 52, 4), ("c64", 323, 4)):
                art = magnify(sets[(kind, name)][frame], kind, scale)
                board.paste(art, (x + (384 - art.width) // 2, y), art)
        sequence.append(board)
    sequence[0].save(HERE / "building.gif", save_all=True, append_images=sequence[1:],
                     duration=[700, 500, 530, 450, 820, 650], loop=0, disposal=2)


if __name__ == "__main__":
    roster = tomllib.loads((ROOT / "rules/roster.toml").read_text(encoding="utf-8"))
    sets = sheets(roster["buildings"])
    overview(sets)
    animation(sets)
