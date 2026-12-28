"""Draw scene sprite sheets on the native C64 grid."""

from pathlib import Path

from PIL import Image, ImageDraw


HERE = Path(__file__).resolve().parent
GREY = "#b2b2b2"
WHITE = "#ffffff"
CYAN = "#78cbc6"
RED = "#842f2a"
YELLOW = "#eada70"
GREEN = "#5aa34c"
DARK = "#444444"
BLUE = "#3e31a2"


def capsule(d, f):
    d.polygon([(2, 14), (11, 6), (19, 3), (22, 6), (19, 11),
               (11, 15), (5, 16)], GREY)
    d.line([(6, 12), (13, 7), (19, 5)], WHITE)
    d.line([(16, 6), (18, 8), (17, 9)], CYAN, 2)
    if f == 0:
        d.polygon([(3, 14), (6, 15), (0, 20), (1, 17)], CYAN)
        d.line((2, 18, 5, 15), WHITE)
    else:
        d.polygon([(3, 14), (6, 15), (3, 17), (2, 16)], CYAN)
        d.point((0, 19), CYAN)
    d.point((7, 14), WHITE)


def ship(d, f):
    d.polygon([(24, 2), (29, 6), (34, 17), (39, 20), (43, 29),
               (46, 31), (46, 34), (2, 34), (2, 31), (5, 29),
               (9, 20), (14, 17), (19, 6)], GREY)
    d.polygon([(24, 3), (25, 16), (30, 25), (30, 32), (18, 32),
               (18, 25), (22, 16)], WHITE)
    d.line([(10, 21), (18, 18), (21, 12)], WHITE, 2)
    d.line([(37, 22), (31, 20), (28, 14)], WHITE)
    d.rectangle((19, 14, 28, 17), CYAN)
    d.line((22, 14, 22, 17), GREY)
    d.line((26, 14, 26, 17), GREY)
    for x in (9, 23, 37):
        d.rectangle((x - 3, 32, x + 3, 34), CYAN)
        d.polygon([(x - 2, 35), (x + 2, 35), (x, 41 - 2 * f)], WHITE)
        d.line((x - 3, 37, x - 3, 37 + 2 * f), CYAN)
    d.point([(5, 31), (43, 31)], WHITE)


def mote(d, f):
    d.point([(4, 6), (18, 14), (15 + f, 4), (7, 16 + f)], GREY)
    d.line((10, 10, 12, 10), CYAN if f else GREY)
    d.point((11, 10), CYAN)
    if f:
        d.point([(11, 9), (11, 11)], CYAN)


def lander(d, f):
    d.polygon([(8, 7), (14, 3), (34, 3), (40, 8), (40, 25), (36, 29),
               (12, 29), (8, 25)], GREY)
    d.polygon([(9, 8), (15, 5), (34, 5), (38, 8), (34, 11), (12, 11)], WHITE)
    d.rectangle((14, 14, 33, 22), DARK)
    d.rectangle((16, 15, 22, 19), WHITE)
    d.rectangle((25, 15, 31, 19), WHITE)
    d.line((14, 27, 8, 34), GREY, 3)
    d.line((34, 27, 40, 34), GREY, 3)
    d.line((4, 34, 12, 34), WHITE, 2)
    d.line((35, 34, 43, 34), WHITE, 2)
    d.line((8, 24, 40, 24), DARK, 2)
    d.point([(10, 13), (37, 13), (13, 26), (35, 26)], WHITE)
    for x in (19, 28):
        d.polygon([(x - 2, 29), (x + 2, 29), (x + 3, 36 + 2*f),
                   (x, 41 - 2*f), (x - 3, 36 + f)], WHITE)


def dustfall(d, f):
    for x, y, length in [(6, 2, 2), (10, 8, 3), (15, 0, 3), (19, 6, 1),
                         (4, 11, 2), (13, 14, 2), (18, 16, 2), (8, 17, 1)]:
        y = (y + f * 5) % 21
        x += (y // 8) * (1 if x >= 12 else -1)
        d.line((x, y, x, min(y + length - 1, 20)), GREY if length > 1 else DARK)


def lamp(d, f):
    d.rectangle((10, 11, 13, 18), DARK)
    d.rectangle((7, 18, 16, 19), DARK)
    d.polygon([(8, 5), (15, 5), (17, 8), (17, 12), (15, 14),
               (8, 14), (6, 12), (6, 8)], GREY)
    d.rectangle((8, 8, 15, 11), YELLOW if f == 0 else DARK)
    d.line((10, 7, 13, 7), YELLOW if f == 0 else DARK)


def votelamp(d, f):
    d.polygon([(9, 5), (14, 5), (18, 9), (18, 12), (14, 16),
               (9, 16), (5, 12), (5, 9)], GREY)
    d.polygon([(9, 7), (14, 7), (16, 9), (16, 12), (14, 14),
               (9, 14), (7, 12), (7, 9)], (CYAN, RED, (0, 0, 0, 0))[f])
    d.line((10, 17, 13, 17), GREY)


def terminal(d, f):
    d.polygon([(4, 3), (19, 3), (20, 4), (20, 14), (22, 17),
               (22, 18), (2, 18), (2, 16), (3, 14), (3, 4)], GREY)
    d.rectangle((5, 5, 18, 12), DARK)
    d.line((7, 7, 9, 8), GREEN)
    d.line((9, 8, 7, 9), GREEN)
    if f == 0:
        d.line((11, 10, 14, 10), GREEN)
    d.point([(7, 16), (9, 16), (11, 16), (13, 16), (15, 16), (17, 16)], DARK)


def phone(d, f):
    d.polygon([(4, 10), (18, 10), (21, 14), (21, 17), (2, 17), (2, 14)], DARK)
    d.line([(4, 11), (7, 8), (16, 8), (20, 12)], GREY, 3)
    d.rectangle((3, 11, 7, 13), GREY)
    d.rectangle((16, 11, 20, 13), GREY)
    d.point([(9, 12), (11, 12), (13, 12), (9, 14), (11, 14), (13, 14)], GREY)
    d.line((17, 15, 19, 15), RED if f == 0 else GREY)


def beam(d, f):
    d.polygon([(10, 0), (13, 0), (15, 7), (17, 13), (22, 20),
               (1, 20), (6, 13), (8, 7)], BLUE)
    d.polygon([(11, 0), (12, 0), (13, 7), (16, 16 + f * 4),
               (7, 18 - f * 2), (10, 7)], CYAN)
    d.line([(11, 0), (11, 7), (12 - f, 12), (12 + f, 16 - f)], WHITE)
    d.point([(6 + f, 15), (15 + f, 13), (4 + f, 19), (17 + f, 18)], CYAN)


SPRITES = [
    (capsule, 2, 1), (ship, 2, 2), (mote, 2, 1), (lander, 2, 2),
    (dustfall, 4, 1), (lamp, 2, 1), (votelamp, 3, 1),
    (terminal, 2, 1), (phone, 2, 1), (beam, 2, 1),
]


def main():
    for draw, frames, scale in SPRITES:
        width, height = 24 * scale, 21 * scale
        sheet = Image.new("RGBA", (width * frames, height))
        for index in range(frames):
            frame = Image.new("RGBA", (width, height))
            draw(ImageDraw.Draw(frame), index)
            sheet.paste(frame, (index * width, 0))
        sheet.save(HERE / f"{draw.__name__}.png")


if __name__ == "__main__":
    main()
