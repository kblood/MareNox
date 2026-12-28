"""Preview a Mare Nox scene as a C64 multicolour bitmap."""

import argparse
from pathlib import Path

import numpy as np
from PIL import Image


DOT_SIZE = (160, 152)
PIXEL_SIZE = (320, 152)
PALETTE = np.array(
    [
        (0x00, 0x00, 0x00), (0xFF, 0xFF, 0xFF), (0x84, 0x2F, 0x2A), (0x78, 0xCB, 0xC6),
        (0x99, 0x4D, 0xA6), (0x5A, 0xA3, 0x4C), (0x3E, 0x31, 0xA2), (0xEA, 0xDA, 0x70),
        (0x9E, 0x5A, 0x27), (0x5F, 0x45, 0x00), (0xC4, 0x6C, 0x71), (0x48, 0x48, 0x48),
        (0x80, 0x80, 0x80), (0xA5, 0xE2, 0x8B), (0x7C, 0x70, 0xDA), (0xB2, 0xB2, 0xB2),
    ],
    dtype=np.uint8,
)
WEIGHTS = np.array([0.26, 0.60, 0.14])
# Centered thresholds. This pattern repeats on the bitmap's dot grid.
BAYER = (np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) + 0.5) / 16 - 0.5


def convert(image: Image.Image) -> Image.Image:
    """Convert 320 x 200 artwork (or its 320 x 152 crop) to 160 x 152 dots."""
    if image.size not in (PIXEL_SIZE, (320, 200)):
        raise ValueError(f"expected a 320 x 200 scene or 320 x 152 crop, got {image.size}")

    visible = image.crop((0, 0, *PIXEL_SIZE)).convert("RGB")
    rgb = np.asarray(visible.resize(DOT_SIZE, Image.Resampling.BOX), dtype=np.float32)
    dots = np.empty((DOT_SIZE[1], DOT_SIZE[0]), dtype=np.uint8)
    thresholds = np.tile(BAYER, (2, 1)).reshape(32, 1)

    for y in range(0, DOT_SIZE[1], 8):
        for x in range(0, DOT_SIZE[0], 4):
            cell = rgb[y : y + 8, x : x + 4].reshape(32, 1, 3)
            distance = (((cell - PALETTE) ** 2) * WEIGHTS).sum(axis=2)
            # Start with shared black, then add colors by total error reduction.
            chosen = [0]
            best = distance[:, 0]
            for _ in range(3):
                savings = np.maximum(best[:, None] - distance, 0).sum(axis=0)
                color = int(savings.argmax())
                if savings[color] == 0:
                    break
                chosen.append(color)
                best = np.minimum(best, distance[:, color])

            # Nudge brightness at the chosen color boundaries. Scale down the
            # dither in the darkest areas so empty space stays visually quiet.
            strength = np.minimum(cell.max(axis=2), 64) / 64
            dithered = cell + (thresholds * strength * 24)[..., None]
            distance = (((dithered - PALETTE[chosen]) ** 2) * WEIGHTS).sum(axis=2)
            dots[y : y + 8, x : x + 4] = np.asarray(chosen)[distance.argmin(axis=1)].reshape(8, 4)

    return Image.fromarray(PALETTE[dots])


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("scene", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--dots", action="store_true", help="save 160 x 152 instead of doubling dot width")
    args = parser.parse_args()
    with Image.open(args.scene) as scene:
        converted = convert(scene)
    if not args.dots:
        converted = converted.resize(PIXEL_SIZE, Image.Resampling.NEAREST)
    converted.save(args.output)


if __name__ == "__main__":
    main()
