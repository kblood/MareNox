"""Preview story PNGs as C64 multicolour bitmaps and compare them side by side."""

import argparse
from itertools import combinations
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw


WIDTH, HEIGHT = 320, 152
PALETTE = np.array([
    (0, 0, 0), (255, 255, 255), (132, 47, 42), (120, 203, 198),
    (153, 77, 166), (90, 163, 76), (62, 49, 162), (234, 218, 112),
    (142, 80, 41), (85, 56, 0), (196, 108, 113), (74, 74, 74),
    (123, 123, 123), (169, 255, 159), (112, 100, 206), (178, 178, 178),
], dtype=np.uint8)
CELL_PALETTES = np.array([(0, *colours) for colours in combinations(range(1, 16), 3)])
BAYER = np.array([
    [0, 8, 2, 10],
    [12, 4, 14, 6],
    [3, 11, 1, 9],
    [15, 7, 13, 5],
]) / 16 - 0.46875


def oklab(rgb):
    srgb = rgb / 255.0
    linear = np.where(srgb <= 0.04045, srgb / 12.92, ((srgb + 0.055) / 1.055) ** 2.4)
    cones = linear @ np.array([
        [0.412221, 0.536333, 0.051446],
        [0.211903, 0.680700, 0.107397],
        [0.088302, 0.281719, 0.629979],
    ]).T
    return np.cbrt(cones) @ np.array([
        [0.210454, 0.793618, -0.004072],
        [1.977998, -2.428592, 0.450594],
        [0.025904, 0.782772, -0.808676],
    ]).T


def convert(image):
    """Return one pixel per multicolour dot, at 160 by 152."""
    dots = image.convert("RGB").crop((0, 0, WIDTH, HEIGHT))
    dots = dots.resize((WIDTH // 2, HEIGHT), Image.Resampling.BOX)
    target = oklab(np.asarray(dots))
    light = target[..., 0]
    light += np.tile(BAYER, (HEIGHT // 4, WIDTH // 8)) * np.minimum(0.038, light / 4)
    errors = ((target[..., None, :] - oklab(PALETTE)) ** 2 * [1, 6, 6]).sum(axis=-1)

    chosen = np.empty((HEIGHT, WIDTH // 2), dtype=np.uint8)
    for y in range(0, HEIGHT, 8):
        for x in range(0, WIDTH // 2, 4):
            cell = errors[y:y + 8, x:x + 4]
            candidates = cell[..., CELL_PALETTES]
            best = candidates.min(axis=-1).sum(axis=(0, 1)).argmin()
            chosen[y:y + 8, x:x + 4] = CELL_PALETTES[best, candidates[..., best, :].argmin(axis=-1)]
    return Image.fromarray(PALETTE[chosen])


def overview(paths, output):
    gap, row = 10, HEIGHT + 26
    sheet = Image.new("RGB", (2 * WIDTH + 3 * gap, len(paths) * row + 30), "#111820")
    draw = ImageDraw.Draw(sheet)
    draw.text((gap, 9), "Original", fill="#c6d3db")
    draw.text((2 * gap + WIDTH, 9), "C64 multicolour preview", fill="#c6d3db")
    for index, path in enumerate(paths):
        y = 30 + index * row
        draw.text((gap, y), path.stem, fill="#c6d3db")
        with Image.open(path) as image:
            sheet.paste(image.crop((0, 0, WIDTH, HEIGHT)), (gap, y + 16))
            c64 = convert(image).resize((WIDTH, HEIGHT), Image.Resampling.NEAREST)
            sheet.paste(c64, (2 * gap + WIDTH, y + 16))
    sheet.save(output)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("pictures", nargs="+", type=Path)
    parser.add_argument("-o", "--output", required=True, type=Path)
    args = parser.parse_args()
    overview(args.pictures, args.output)
