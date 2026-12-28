"""A made-up moment of the game from the real sheets, to see whether everything can be told from the ground, in sun and shadow.
python tools/board.py <out.png>    writes the fine set above, the C64 set below; prints how much each unit stands out."""
import sys, tomllib
from pathlib import Path
import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
ROSTER = tomllib.loads((ROOT / "rules/roster.toml").read_text(encoding="utf8"))
W, H, NIGHT = 30, 20, 11                 # tiles; the shadow begins at this row
NIGHT_COLOURS = {"#1c1b22": "#0a0c1c", "#2f2d36": "#141a36", "#47444d": "#1f284c", "#66616a": "#333f6a", "#8d868c": "#4f5d8a", "#4b2a73": "#3a2a78"}
SIDES = ("quorum", "mandate", "remnant")
MAP = [["dust"] * W for _ in range(H)]
for x0, y0, x1, y1, kind in ((1, 1, 9, 5, "rock"), (11, 1, 19, 5, "rock"), (21, 1, 29, 5, "rock"), (1, 6, 7, 9, "sand"), (12, 6, 18, 9, "dark"),
                             (22, 6, 28, 9, "sand"), (1, 16, 7, 19, "sand"), (12, 16, 18, 19, "dark")):
    for y in range(y0, y1):
        for x in range(x0, x1):
            MAP[y][x] = kind


def rgb(text):
    return tuple(int(text[i : i + 2], 16) for i in (1, 3, 5))


def sheet(path):
    f = ROOT / path
    return Image.open(f).convert("RGBA") if f.exists() else None


def board(kind):
    tw, th = (32, 32) if kind == "fine" else (8, 16)
    ground = Image.new("RGBA", (W * tw, H * th), "#2f2d36" if kind == "fine" else "#7b7b7b")
    for y in range(H):
        for x in range(W):
            k = MAP[y][x]
            s = sheet(f"art/ground/{kind}/{k}.png")
            if s is None:
                continue
            n = (x * 7 + y * 5 + x * y) % 4
            if k == "rock":
                at = lambda a, b: 0 <= a < W and 0 <= b < H and MAP[b][a] == "rock"
                n = at(x, y - 1) + 2 * at(x + 1, y) + 4 * at(x, y + 1) + 8 * at(x - 1, y)
            ground.alpha_composite(s.crop((n % 4 * tw, n // 4 * th, n % 4 * tw + tw, n // 4 * th + th)), (x * tw, y * th))
    bare = ground.copy()
    boxes = []
    for i, side in enumerate(SIDES):
        x, y, high = 1 + 10 * i, 1, 0
        for name, b in ROSTER["buildings"].items():
            w, h = b["size"]
            if b["side"] != side or (s := sheet(f"art/{side}/{kind}/buildings/{name}.png")) is None:
                continue
            if x + w > 10 + 10 * i:
                x, y, high = 1 + 10 * i, y + high, 0
            if y + h <= 6:
                ground.alpha_composite(s.crop((4 * w * tw, 0, 5 * w * tw, h * th)), (x * tw, y * th))
            x, high = x + w, max(high, h)
        for row in (6, 7, 9, NIGHT + 1, NIGHT + 3, NIGHT + 5):
            for j, name in enumerate(n for n, u in ROSTER["units"].items() if u["side"] == side):
                if s := sheet(f"art/{side}/{kind}/units/{name}.png"):
                    column, line = (j + row) % 4, row % 2
                    px, py = (1 + 10 * i + j) * tw + (tw // 2 if row > 8 else 0), row * th
                    ground.alpha_composite(s.crop((column * tw, line * th, column * tw + tw, line * th + th)), (px, py))
                    boxes.append((name, row, (px, py, px + tw, py + th)))
    def night(im):
        a = np.array(im.convert("RGB")).astype(float)
        part = a[NIGHT * th:]
        if kind == "fine":
            for day, dark in NIGHT_COLOURS.items():   # only the colours of the ground change, as an Amiga's copper does it
                part[(abs(part - rgb(day)).max(2) < 1)] = rgb(dark)
        else:                            # only the two shared colours change: mid grey to blue, light grey to mid grey
            mid, light = (abs(part - 0x7B).max(2) < 2), (abs(part - 0xB2).max(2) < 2)
            part[mid], part[light] = (0x2C, 0x2B, 0x6B), (0x7B, 0x7B, 0x7B)
        return a
    seen, empty = night(ground), night(bare)
    lum = lambda a: a @ (0.3, 0.59, 0.11)
    out = {}
    for name, row, (a, b, c, d) in boxes:
        diff = np.abs(seen[b:d, a:c] - empty[b:d, a:c]).max(2)
        out.setdefault(name, {}).setdefault("night" if row >= NIGHT else "sun", []).append(np.sort(diff.ravel())[-int(diff.size * 0.35):].mean())
    im = Image.fromarray(seen.clip(0, 255).astype("uint8"))
    return im.resize((W * 32, H * 32), 0) if kind == "fine" else im.resize((W * 32, H * 32), 0), out


if __name__ == "__main__":
    (a, fine), (b, small) = board("fine"), board("c64")
    out = Image.new("RGB", (a.width, a.height * 2 + 8), "#000")
    out.paste(a, (0, 0)), out.paste(b, (0, a.height + 8))
    out.save(sys.argv[1])
    print("how far the unit's strongest dots stand from the ground (0-255)\nunit        fine sun/night   c64 sun/night")
    for n in fine:
        print(f"{n:10}", *(f"{np.mean(d[n][k]):7.0f}" for d in (fine, small) if n in d for k in ("sun", "night")))
