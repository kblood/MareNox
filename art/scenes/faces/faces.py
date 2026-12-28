"""Build four fixed-register portraits, previews and C64 bitmap sheets."""

from pathlib import Path
from itertools import combinations

import numpy as np
from PIL import Image, ImageColor, ImageDraw


HERE = Path(__file__).resolve().parent
NAMES = ("tally", "ines", "bo", "signe", "vale")
BLACK = "#000000"
CYAN = "#78cbc6"
WHITE = "#ffffff"
GREY = "#b2b2b2"
DARK_GREY = "#444444"
MID_GREY = "#6c6c6c"
BLUE = "#3e31a2"
LIGHT_BLUE = "#8275cb"
GREEN = "#5aa34c"
LIGHT_GREEN = "#9dd884"
BROWN = "#553800"
ORANGE = "#8b5429"
RED = "#842f2a"
LIGHT_RED = "#c46c71"
YELLOW = "#eada70"
NEAREST = Image.Resampling.NEAREST


def dots(image, x, y, rows, ink):
    """Periods leave the still frame showing through."""
    ink = {mark: ImageColor.getrgb(colour) for mark, colour in ink.items()}
    for dy, row in enumerate(rows):
        for dx, mark in enumerate(row):
            if mark != ".":
                image.putpixel((x + dx, y + dy), ink[mark])


def still(name):
    image = Image.open(HERE / "source" / f"{name}.png").convert("RGB")
    # Lose the low-level resize halos so all five sit on the same black.
    rgb = np.asarray(image).copy()
    rgb[rgb.max(axis=2) < 14] = 0
    image = Image.fromarray(rgb)
    if name == "tally":
        draw = ImageDraw.Draw(image)
        # Split the lowest indicator along the rim: nine lamps, including eyes.
        draw.rectangle((28, 42, 35, 47), "#172b55")
        draw.line([(25, 43), (30, 45), (34, 45), (38, 42)], "#426a95", 2)
        for x in (27, 35):
            dots(image, x - 2, 42, [".glg.", "glllg", "glwlg", ".glg."],
                 {"g": "#31a2ad", "l": "#45eff2", "w": "#d2ffff"})
        draw.rectangle((23, 34, 39, 37), BLACK)
        draw.line((24, 35, 38, 35), "#3dc0c5", 2)
    if name == "signe":
        draw = ImageDraw.Draw(image)
        draw.point([(24, 33), (25, 35), (27, 34), (34, 33), (37, 34), (39, 33)],
                   fill="#966046")
    return image


TALLY_EYE = (".sssss.", "sssssss", "sccwccs", ".sssss.", "..sss..")
HUMAN_EYE = ("..sss..", ".ssssss", "skkklls", "..ll...")
FAR_EYE = ("..sss..", "ssssss.", "sllkkks", "...ll..")
ROBOT_EYE = (
    "..ssssss..", ".ssssssss.", "ssssssssss", "ssssssssss", "ssllwwllss",
    "ssssssssss", ".ssssssss.", "..ssssss..",
)

MOUTHS = {
    "ines": (25, 36, (
        ("..uuuuuuu..", ".uukkkkkuu.", ".wkkkkkkkl.", "..wllllll.."),
        ("..uuuuuuu..", ".ukkkkkkku.", "lkkttttkkkl", "lkkkkkkkkkl",
         ".lkkkkkkkl.", "..lwwllwl.."),
    ), {"u": "#683628", "k": "#1d1011", "l": "#8f4735",
        "w": "#a65b42", "t": "#a88a78"}),
    "signe": (27, 38, (
        ("..uuuuu..", ".ukkkkku.", ".lkttkkl.", "..wwlll.."),
        ("..uuuuu..", ".ukkkkku.", "lkktttkkl", "lkkkkkkkl",
         ".lkkkkkl.", "..wwlll.."),
    ), {"u": "#975b4b", "k": "#3e2324", "l": "#ac6257",
        "w": "#d78b77", "t": "#d8b5a2"}),
    "vale": (25, 37, (
        ("...........", "k.uuuuu..k.", ".kkttttkk..", "..lkkkkll..",
         "...wlwl...."),
        ("k.........k", ".kuuuuuukk.", ".kttttttkk.", ".lkkkkkkkl.",
         "..lkkkkkl..", "...wwlll..."),
    ), {"u": "#8f4132", "k": "#381b16", "l": "#ad503b",
        "w": "#d17555", "t": "#d8b59b"}),
    "bo": (22, 38, (
        ("..................", "kkkkkkkkkkkkkkkkk.", ".kkgggggggggggkk..",
         "..swwllslllllllls.", "...ssssssssssss..."),
        ("..................", "kkkkkkkkkkkkkkkkk.", "kkkkkkkkkkkkkkkkk.",
         ".kkgggggggggggkk..", ".swwllslllllllls..", "..sslsssssssss...."),
    ), {"k": "#230e09", "g": "#bd7834", "s": "#642813", "l": "#a74a20",
        "w": "#da8541"}),
}

BLINKS = {
    "tally": (((12, 25), (45, 25)), TALLY_EYE,
              {"s": "#132841", "c": "#2097a5", "w": "#5ce9e9"}),
    "ines": (((21, 22), (35, 22)), HUMAN_EYE,
             {"s": "#76412c", "l": "#885139", "k": "#2d1915"}),
    "signe": (((21, 27), (33, 27)), HUMAN_EYE,
              {"s": "#c28665", "l": "#d89a78", "k": "#633e31"}),
    "vale": (((21, 22), (35, 22)), HUMAN_EYE,
             {"s": "#a86646", "l": "#b36b48", "k": "#532d26"}),
    "bo": (((26, 24),), ROBOT_EYE,
           {"s": "#3c411c", "l": "#748f25", "w": "#c6c843"}),
}


def animate(name):
    base = still(name)
    half, open_, blink = (base.copy() for _ in range(3))
    if name == "tally":
        for frame, rows in zip((half, open_), (
            ("..ccccccccccc..", "ccwwwwwwwwwwwcc", "..ccccccccccc.."),
            ("...ccccccccc...", ".ccwwwwwwwwwcc.", "cw...........wc",
             ".ccwwwwwwwwwcc.", "...ccccccccc..."),
        )):
            dots(frame, 24, 34, rows, {"c": "#216e7c", "w": "#75fcfb"})
    else:
        x, y, (half_rows, open_rows), ink = MOUTHS[name]
        dots(half, x, y, half_rows, ink)
        dots(open_, x, y, open_rows, ink)
    eyes, rows, ink = BLINKS[name]
    for i, (x, y) in enumerate(eyes):
        if i and rows == HUMAN_EYE:
            rows = FAR_EYE
        dots(blink, x, y, rows, ink)
    return base, half, open_, blink


def c64_palette(name, x, y):
    """Limit each band to the materials and light sources drawn there."""
    if name == "tally":
        if y == 32 and 12 <= x <= 16:
            return (BLUE, GREY, CYAN, WHITE)
        return (DARK_GREY, BLUE, LIGHT_BLUE, GREY, CYAN, WHITE)
    if name == "bo":
        if y < 16:
            return (BROWN, GREEN, LIGHT_GREEN, YELLOW)
        return (BROWN, ORANGE, YELLOW, GREEN, LIGHT_GREEN, DARK_GREY, GREY)
    if name == "ines" and y >= 48:
        return (BLUE, DARK_GREY, MID_GREY, GREY, WHITE, ORANGE, YELLOW)
    if name == "ines" and 8 <= x <= 20 and 16 <= y < 48:
        return (BROWN, ORANGE, LIGHT_RED)
    if name == "vale" and y >= 48 and (x <= 8 or x >= 20):
        return (DARK_GREY, MID_GREY, GREY, WHITE, YELLOW)
    if name == "signe" and 12 <= x <= 16 and 24 <= y < 48:
        return (ORANGE, LIGHT_RED, YELLOW)
    return (BROWN, ORANGE, RED, LIGHT_RED, DARK_GREY, MID_GREY, GREY, YELLOW)


def c64_frames(name, frames):
    # Select one palette per cell from all four frames. Reusing the palette
    # guarantees that a mouth or a blink cannot recolour nearby pixels.
    rgb = np.array([np.asarray(frame.resize((32, 64), Image.Resampling.BOX))
                    for frame in frames], dtype=float)
    if name == "bo":
        # Map the olive wool under yellow light to the green C64 ramp.
        rgb[:, :16] *= [0.78, 1.48, 1.12]
    out = np.zeros_like(rgb, dtype=np.uint8)
    for y in range(0, 64, 8):
        for x in range(0, 32, 4):
            options = [BLACK, *c64_palette(name, x, y)]
            colours = np.array([ImageColor.getrgb(c) for c in options])
            choices = np.array([(0, *rest)
                                for rest in combinations(range(1, len(colours)), 3)])
            dots = rgb[:, y:y + 8, x:x + 4]
            distance = (((dots[..., None, :] - colours) ** 2)
                        * [1.0, 1.35, 0.8]).sum(axis=-1)
            candidates = distance[..., choices]
            best = candidates.min(axis=-1).sum(axis=(0, 1, 2)).argmin()
            slots = candidates[..., best, :].argmin(axis=-1)
            out[:, y:y + 8, x:x + 4] = colours[choices[best][slots]]
    return tuple(map(Image.fromarray, out))


def strip(frames):
    width, height = frames[0].size
    sheet = Image.new("RGBA", (len(frames) * width, height))
    for i, frame in enumerate(frames):
        sheet.paste(frame, (i * width, 0))
    return sheet


def overview(portraits):
    # Native 2:1 C64 dots are expanded before the common six-times zoom.
    w, h = 3136, 2900
    look = Image.new("RGB", (w, h), "#121720")
    draw = ImageDraw.Draw(look)
    draw.text((16, 8), "PORTRAITS  /  STILL · HALF · OPEN · BLINK", fill="#e5edf7", font_size=23)
    draw.text((1584, 8), "C64  /  DOUBLE-WIDE DOTS", fill="#e5edf7", font_size=23)
    for i, (name, fine, c64) in enumerate(portraits):
        y = 50 + i * 438
        draw.text((16, y), name.upper(), fill="#e5edf7", font_size=22)
        look.paste(fine.resize((1536, 384), NEAREST), (16, y + 28))
        look.paste(c64.resize((1536, 384), NEAREST), (1584, y + 28))
    draw.text((16, 2240), "SCENE SPRITES  /  6×", fill="#e5edf7", font_size=23)
    for i, name in enumerate(("ship", "lander", "capsule", "dustfall", "mote",
                              "votelamp", "lamp", "terminal", "phone", "beam")):
        sheet = Image.open(HERE.parent / "parts" / f"{name}.png")
        x, y = ((16 + i * 768, 2280) if i < 2 else
                (16 + (i - 2) % 4 * 768, 2580 + (i - 2) // 4 * 158))
        draw.text((x, y), name, fill="#e5edf7", font_size=20)
        big = sheet.resize((sheet.width * 6, sheet.height * 6), NEAREST)
        look.paste(big, (x, y + 25), big)
    look.save(HERE / "look.png")


def main():
    (HERE / "c64").mkdir(exist_ok=True)
    portraits = []
    for name in NAMES:
        frames = animate(name)
        fine = strip(frames)
        fine.save(HERE / f"{name}.png")
        c64 = strip(c64_frames(name, frames))
        c64.save(HERE / "c64" / f"{name}.png")
        playback = [frames[i].resize((256, 256), NEAREST) for i in (0, 1, 2, 1, 0, 3, 0, 2, 1)]
        playback[0].save(HERE / f"{name}.gif", save_all=True, append_images=playback[1:],
                         duration=[600, 100, 145, 90, 400, 120, 330, 130, 100], loop=0)
        portraits.append((name, fine, c64))
    overview(portraits)


if __name__ == "__main__":
    main()
