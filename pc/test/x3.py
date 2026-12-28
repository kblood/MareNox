#!/usr/bin/env python3
"""Makes the 3x pictures of the PC game: test-results/pc/x3/NAME.png from test-results/pc/NAME.png (320 x 200 to 960 x 600, the
dots kept square). Needs Pillow. The names: python pc/test/x3.py [PREFIX ...]; with no prefix, every picture of pc/test's
scripts is made. The 1x pictures are the test's own; the 3x ones are for people to look at."""
import sys
from pathlib import Path

from PIL import Image

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
SRC = ROOT / "test-results" / "pc"
DST = SRC / "x3"


def main(prefixes):
    DST.mkdir(parents=True, exist_ok=True)
    made = 0
    for path in sorted(SRC.glob("*.png")):
        if prefixes and not any(path.name.startswith(p) for p in prefixes):
            continue
        im = Image.open(path).convert("RGB")
        im.resize((im.width * 3, im.height * 3), Image.NEAREST).save(DST / path.name)
        made += 1
    print(f"{made} pictures at 3x in {DST}")
    return 0 if made else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
