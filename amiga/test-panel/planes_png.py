#!/usr/bin/env python3
"""Draws the panel's planes (amiga/test-panel/panel_test.c writes them) as a PNG, 3 x, with the palette of art/palette.json.

  python amiga/test-panel/planes_png.py <file.planes> <out.png>

The file: five planes, each 256 lines of 20 words, 16-bit big endian; bit 15 of a word is its left dot."""
import json
import sys
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
SCALE = 3
W, H, ROW = 320, 256, 20


def palette():
    colours = json.loads((ROOT / "art" / "palette.json").read_text(encoding="utf-8"))["colours"]
    return [tuple(int(v[i:i + 2], 16) for i in (1, 3, 5)) for v in colours.values()]


def main(src, dst):
    data = Path(src).read_bytes()
    words = [int.from_bytes(data[i:i + 2], "big") for i in range(0, len(data), 2)]
    if len(words) != 5 * ROW * H:
        sys.exit("%s: %d words, not %d" % (src, len(words), 5 * ROW * H))
    pal = palette()
    img = Image.new("RGB", (W, H))
    px = img.load()
    for y in range(H):
        for x in range(W):
            index = 0
            for p in range(5):
                word = words[p * ROW * H + y * ROW + x // 16]
                if (word >> (15 - x % 16)) & 1:
                    index |= 1 << p
            px[x, y] = pal[index]
    img.resize((W * SCALE, H * SCALE), Image.NEAREST).save(dst)
    print("%s: %d x %d" % (dst, W * SCALE, H * SCALE))


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    main(sys.argv[1], sys.argv[2])
