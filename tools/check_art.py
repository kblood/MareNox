"""Says whether the pictures keep to docs/ART.md.   python tools/check_art.py [part of a path ...]   Exit 1 when something is wrong."""
import json
import pathlib
import sys
import tomllib

import numpy as np
from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parent.parent
roster = tomllib.loads((ROOT / "rules/roster.toml").read_text(encoding="utf-8"))
FINE = {tuple(bytes.fromhex(c[1:])) for c in json.loads((ROOT / "art/palette.json").read_text())["colours"].values()}
C64 = {n: tuple(bytes.fromhex(c)) for n, c in dict(black="000000", grey="b2b2b2", white="ffffff", red="842f2a", cyan="78cbc6", purple="994da6",
       green="5aa34c", blue="3e31a2", yellow="eada70").items()}
FREE = set(C64.values()) - {C64["black"], C64["grey"]}
# name: tiles in a row, rows; what each tile is stands in docs/GROUND.md
GROUND = {"dust": (4, 1), "sand": (4, 2), "dark": (4, 2), "rock": (4, 4), "boulder": (4, 1), "rim": (4, 4), "ice": (4, 1), "scorch": (4, 1), "wall": (4, 4)}
EFFECTS = {"boom": (6, 1), "bigboom": (8, 1), "shot": (8, 1), "smoke": (6, 1), "puff": (6, 1), "spark": (4, 1), "beam": (4, 1), "cursor": (4, 1)}


def pixels(path):
    im = Image.open(path)
    return np.asarray(im.convert("RGBA")), im.size


def colours(a):
    seen = a[a[..., 3] > 0][:, :3]
    return {tuple(int(v) for v in c) for c in np.unique(seen, axis=0)} if len(seen) else set()


def look(path, size, cell, c64, filled=0.0, grid=False, shared=()):
    """Faults of one sheet: its size, its alpha, its colours, cells that are empty. shared: colours every cell may have besides its free one."""
    if not path.exists():
        return ["missing"]
    a, is_size = pixels(path)
    if is_size != size:
        return [f"is {is_size[0]} x {is_size[1]}, must be {size[0]} x {size[1]}"]
    bad = []
    if set(np.unique(a[..., 3])) - {0, 255}:
        bad.append("half-transparent dots")
    if c64:
        if wrong := colours(a) - set(C64.values()):
            bad.append(f"colours a C64 cell cannot have here: {sorted(wrong)[:4]}")
        free = FREE - set(shared)
        clash = [(x, y) for y in range(0, size[1], 8) for x in range(0, size[0], 4) if len(colours(a[y : y + 8, x : x + 4]) & free) > 1]
        if clash:
            bad.append(f"{len(clash)} cells of 4 x 8 with more than one free colour, first at {clash[:4]}")
    elif wrong := colours(a) - FINE:
        bad.append(f"{len(wrong)} colours that are not in art/palette.json, such as {sorted(wrong)[:3]}")
    if grid and (a != a[::2, ::2].repeat(2, 0).repeat(2, 1)).any():
        bad.append("does not lie on the grid of 2 x 2 dots")
    for y in range(0, size[1], cell[1]):
        for x in range(0, size[0], cell[0]):
            if (a[y : y + cell[1], x : x + cell[0], 3] > 0).mean() < filled:
                bad.append(f"cell {x // cell[0]},{y // cell[1]} is (nearly) empty")
    return bad


def all_sheets():
    for name, u in roster["units"].items():
        yield f"art/{u['side']}/fine/units/{name}.png", (160, 128), (32, 32), False, 0.12, True
        yield f"art/{u['side']}/c64/units/{name}.png", (32, 48), (8, 16), True, 0.15
    for name, b in roster["buildings"].items():
        w, h = b["size"]
        yield f"art/{b['side']}/fine/buildings/{name}.png", (w * 256, h * 32), (w * 32, h * 32), False, 0.12, True
        yield f"art/{b['side']}/c64/buildings/{name}.png", (w * 64, h * 16), (w * 8, h * 16), True, 0.12
    for kind, sheets, least in ("ground", GROUND, 0.0), ("effects", EFFECTS, 0.01):
        for name, (w, h) in sheets.items():
            yield f"art/{kind}/fine/{name}.png", (w * 32, h * 32), (32, 32), False, least
            yield f"art/{kind}/c64/{name}.png", (w * 8, h * 16), (8, 16), True, least
    yield "art/logo/fine/logo.png", (256, 40), (256, 40), False
    # the logo is a multicolour screen: blue and grey (logo.py, shared_colours 6 and 15) are in every cell and are not its free colour
    yield "art/logo/c64/logo.png", (128, 40), (4, 8), True, 0.0, False, (C64["blue"],)


def sheets_in(folder):
    """Pictures of a folder without the overviews (look*.png)."""
    return [p for p in sorted((ROOT / folder).glob("*.png")) if not p.name.startswith("look")]


def face_frames(p, size, frame):
    """A speaker's sheet: four frames of frame x 64 in a row; only the mouth or the eyes differ from the first."""
    a, is_size = pixels(p)
    if is_size != size:
        return [f"is {is_size}, must be {size[0]} x {size[1]}"]
    bad = []
    still = a[:, :frame].astype(int)
    for i in range(1, size[0] // frame):
        part = (np.abs(a[:, frame * i : frame * i + frame].astype(int) - still).max(axis=2) > 8).mean()
        if not 0.002 < part < 0.15:
            bad.append(f"frame {i} differs from the first in {part:.1%} of its dots; only mouth or eyes may")
    return bad


def pictures():
    for p in sheets_in("art/scenes"):
        a, size = pixels(p)
        bad = [] if size == (320, 200) else [f"is {size}, must be 320 x 200"]
        if not bad and a[152:, :, :3].max() > 12:
            bad.append("the lowest 48 rows are not black")
        yield p, bad
    for p in sheets_in("art/scenes/faces"):
        yield p, face_frames(p, (256, 64), 64)
    for p in sheets_in("art/scenes/faces/source"):
        # the originals the faces are made from: one 64 x 64 still each, RGB
        a, size = pixels(p)
        yield p, [] if size == (64, 64) else [f"is {size}, must be 64 x 64"]
    for p in sheets_in("art/scenes/parts"):
        a, (w, h) = pixels(p)
        bad = [] if w % 24 == 0 and h % 21 == 0 else [f"is {w} x {h}: not made of 24 x 21"]
        if len(colours(a)) > 3:
            bad.append(f"{len(colours(a))} colours, at most 3")
        yield p, bad


def main():
    want = [w.replace("\\", "/") for w in sys.argv[1:]]
    found = [(p, look(ROOT / p, *rest)) for p, *rest in all_sheets()] + [(p.relative_to(ROOT).as_posix(), b) for p, b in pictures()]
    found = [f for f in found if not want or any(w in f[0] for w in want)]
    for path, bad in found:
        for b in bad:
            print(f"{path}: {b}")
    wrong = sum(bool(b) for _, b in found)
    print("OK" if not wrong else "NOT OK", f"{len(found) - wrong} of {len(found)} are right")
    sys.exit(bool(wrong))


if __name__ == "__main__":
    main()
