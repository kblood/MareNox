"""Draw the title wordmark and pack its C64 multicolour characters."""

import json
import sys
from pathlib import Path

import numpy as np
from PIL import Image

HERE = Path(__file__).resolve().parent
ART = HERE.parent
# The C64 palette is kept in tools/scene.py and documented in docs/ART.md.
C64_PALETTE = (
    "000000", "ffffff", "842f2a", "78cbc6", "994da6", "5aa34c", "3e31a2", "eada70",
    "8e5029", "553800", "c46c71", "4a4a4a", "7b7b7b", "a9ff9f", "7064ce", "b2b2b2",
)
# VIC-II bit pairs 00, 01, 10, 11 select these slots in each 4 x 8 cell.
BACKGROUND, SHARED = 0, (6, 15)
CYAN = 3

# Outlines on a 128 x 20 design grid. Vertices lie between dots.
# Each glyph lists its left position, body polygons and counter polygons.
GLYPHS = (
    (1, (
        ((0, 20), (0, 2), (2, 0), (5, 0), (8.5, 7), (12, 0), (15, 0),
         (17, 2), (17, 20), (13, 20), (13, 7), (10, 13), (7, 13), (4, 7), (4, 20)),
    ), ()),
    (20, (
        ((0, 20), (2, 4), (5, 0), (11, 0), (14, 4), (16, 20), (12, 20),
         (11.4, 15), (4.6, 15), (4, 20)),
    ), (
        ((5.1, 11), (5.9, 6), (7, 4), (9, 4), (10.1, 6), (10.9, 11)),
    )),
    (38, (
        ((0, 20), (0, 2), (2, 0), (12, 0), (16, 4), (16, 9), (12, 13),
         (16, 20), (11, 20), (6.5, 13), (4, 13), (4, 20)),
    ), (
        ((4, 4), (10, 4), (12, 6), (12, 7), (10, 9), (4, 9)),
    )),
    (56, (
        ((0, 2), (2, 0), (14, 0), (14, 4), (4, 4), (4, 8), (12, 8), (12, 12),
         (4, 12), (4, 16), (14, 16), (14, 20), (2, 20), (0, 18)),
    ), ()),
    (76, (
        ((0, 20), (0, 2), (2, 0), (4, 0), (12, 12), (12, 0), (16, 0),
         (16, 18), (14, 20), (12, 20), (4, 8), (4, 20)),
    ), ()),
    (94, (
        ((0, 4), (4, 0), (12, 0), (16, 4), (16, 16), (12, 20), (4, 20), (0, 16)),
    ), (
        ((4, 6), (6, 4), (10, 4), (12, 6), (12, 14), (10, 16), (6, 16), (4, 14)),
    )),
    (112, (
        ((0, 0), (5, 0), (8, 7), (12, 0), (16, 0), (10.5, 10), (16, 20),
         (11, 20), (7.5, 13), (4, 20), (0, 20), (5, 10)),
    ), ()),
)


def polygon(x, y, vertices):
    """Fill by testing dot centres against half-open polygon edges."""
    inside = np.zeros(x.shape, dtype=bool)
    for (x0, y0), (x1, y1) in zip(vertices, vertices[1:] + vertices[:1]):
        if y0 != y1:
            crossing = x0 + (y - y0) * (x1 - x0) / (y1 - y0)
            inside ^= ((y0 > y) != (y1 > y)) & (x < crossing)
    return inside


def wordmark(vertical_scale):
    yy, xx = np.indices((20 * vertical_scale, 128))
    x = xx + 0.5
    y = (yy + 0.5) / vertical_scale
    mask = np.zeros(x.shape, dtype=bool)
    for left, bodies, counters in GLYPHS:
        for body in bodies:
            mask |= polygon(x - left, y, body)
        for counter in counters:
            mask &= ~polygon(x - left, y, counter)
    return mask, x, y


def exposed_below(mask, rows):
    light = np.zeros_like(mask)
    light[-rows:] = True
    light[:-rows] = ~mask[rows:]
    return mask & light


def hex_rgb(value):
    return tuple(bytes.fromhex(value.removeprefix("#")))


def draw_fine(palette):
    mask, x, y = wordmark(1)
    shadow = 8 + ((x - 110) / 55) ** 2
    rim = exposed_below(mask, 1)
    pixels = np.zeros((*mask.shape, 4), dtype=np.uint8)
    for area, colour in (
        (mask, "steel0"),
        (mask & (y >= shadow), "steel1"),
        (exposed_below(mask, 2) & (y >= shadow), "steel2"),
        (rim & (y >= shadow + 2), "steel3"),
        (rim & (y >= 18), "cyan2"),
    ):
        pixels[area] = (*palette[colour], 255)
    return Image.fromarray(pixels.repeat(2, axis=0).repeat(2, axis=1))


def draw_c64():
    mask, x, y = wordmark(2)
    shadow = 8 + ((x - 110) / 55) ** 2
    slots = np.zeros(mask.shape, dtype=np.uint8)
    slots[mask] = 1
    slots[mask & (y >= shadow)] = 2
    slots[exposed_below(mask, 2) & (y >= shadow + 2)] = 3
    return slots


def pack_c64(slots):
    height, width = slots.shape
    glyphs = []
    indices = {}
    tilemap = []
    colours = []
    for y in range(0, height, 8):
        tilemap.append([])
        colours.append([])
        for x in range(0, width, 4):
            cell = slots[y:y + 8, x:x + 4]
            shape = tuple(int(row) for row in ((cell << (6, 4, 2, 0)).sum(axis=1)))
            if shape not in indices:
                indices[shape] = len(glyphs)
                glyphs.append(shape)
            tilemap[-1].append(indices[shape])
            colours[-1].append(CYAN)
    return {
        "width": width // 4,
        "height": height // 8,
        "background": BACKGROUND,
        "shared_colours": list(SHARED),
        "characters": glyphs,
        "map": tilemap,
        "cell_colours": colours,
    }


def render_c64(data, palette):
    """Render the packed data exactly as the multicolour character screen."""
    height, width = data["height"], data["width"]
    pixels = np.empty((height * 8, width * 4, 3), dtype=np.uint8)
    for y, row in enumerate(data["map"]):
        for x, index in enumerate(row):
            packed = np.array(data["characters"][index], dtype=np.uint8)
            slots = (packed[:, None] >> (6, 4, 2, 0)) & 3
            registers = [data["background"], *data["shared_colours"], data["cell_colours"][y][x]]
            pixels[y * 8:y * 8 + 8, x * 4:x * 4 + 4] = palette[registers][slots]
    return Image.fromarray(pixels).convert("RGBA")


def require(condition, message):
    if not condition:
        raise ValueError(message)


def check(fine, c64, slots, data, fine_palette, c64_palette):
    width, height = fine.size
    require(0 < width <= 256 and 0 < height <= 64, "Fine exceeds 256 x 64")
    require(fine.mode == "RGBA", "Fine must be RGBA")
    pixels = np.asarray(fine)
    alpha = set(np.unique(pixels[..., 3]))
    require(alpha == {0, 255}, "Fine must have both transparent and opaque dots")
    fine_colours = set(map(tuple, np.unique(pixels[..., :3].reshape(-1, 3), axis=0)))
    require(fine_colours <= set(fine_palette.values()), "Fine contains off-palette colours")
    require(np.array_equal(pixels, pixels[::2, ::2].repeat(2, 0).repeat(2, 1)),
            "Fine must lie on a 2 x 2 grid")
    print(f"Fine: {width} x {height} (max 256 x 64), RGBA, alpha 0/255, "
          f"{len(fine_colours)} palette colours including transparent black, 2 x 2 grid")

    width, height = c64.size
    columns, rows = data["width"], data["height"]
    require(0 < width <= 128 and 0 < height <= 48, "C64 exceeds 128 x 48 wide dots")
    require((width, height) == (columns * 4, rows * 8), "C64 dimensions disagree with map")
    require(data["background"] == 0, "C64 background must be black")
    shared = data["shared_colours"]
    require(len(shared) == 2 and len(set(shared)) == 2
            and all(0 < colour < len(c64_palette) for colour in shared),
            "C64 needs two distinct non-black shared palette colours")
    map_rows = data["map"]
    colour_rows = data["cell_colours"]
    require(len(map_rows) == len(colour_rows) == rows
            and all(len(row) == columns for row in (*map_rows, *colour_rows)),
            "C64 map and colour map must match the cell dimensions")
    require(all(0 <= colour < 8 and colour not in (0, *shared)
                for row in colour_rows for colour in row),
            "C64 cell colours must be distinct from the background and shared colours, in 0-7")
    characters = data["characters"]
    require(0 < len(characters) <= 110 and len(set(characters)) == len(characters),
            "C64 needs at most 110 distinct characters")
    require(all(len(char) == 8 and all(0 <= byte <= 255 for byte in char) for char in characters)
            and all(0 <= index < len(characters) for row in map_rows for index in row),
            "C64 character data or map indices are invalid")
    require(c64.mode == "RGBA" and np.all(np.asarray(c64)[..., 3] == 255),
            "C64 PNG must be opaque RGBA")
    rgb = np.asarray(c64)[..., :3]
    c64_colours = set(map(tuple, np.unique(rgb.reshape(-1, 3), axis=0)))
    require(c64_colours <= set(map(tuple, c64_palette)), "C64 PNG contains off-palette colours")

    expected = c64_palette[[BACKGROUND, *SHARED, CYAN]][slots]
    require(np.array_equal(rgb, expected), "C64 packed data changes the drawn pixels")
    print(f"C64: {width} x {height} wide dots (max 128 x 48), {columns} x {rows} cells, "
          f"opaque RGBA, {len(c64_colours)} palette colours")
    print(f"C64: black background (0), shared colours {shared}, "
          f"cell colour {CYAN} (allowed 0-7), {len(characters)} distinct characters (max 110)")


def preview(fine, c64):
    scene = Image.open(ART / "scenes/title.png").convert("RGB")
    require(scene.size == (320, 200), "Title scene must be 320 x 200")
    wide = c64.resize((c64.width * 2, c64.height), Image.Resampling.NEAREST)
    c64_mask = Image.fromarray(np.any(np.asarray(wide)[..., :3] != 0, axis=2))
    panel = Image.new("RGB", (scene.width, scene.height * 2))
    for row, (mark, mask) in enumerate(((fine, fine.getchannel("A")), (wide, c64_mask))):
        composition = scene.copy()
        composition.paste(mark, ((scene.width - mark.width) // 2, 88 - mark.height), mask)
        panel.paste(composition, (0, row * scene.height))
    return panel.resize((panel.width * 3, panel.height * 3), Image.Resampling.NEAREST)


def main():
    try:
        colours = json.loads((ART / "palette.json").read_text(encoding="utf-8"))["colours"]
        fine_palette = {name: hex_rgb(value) for name, value in colours.items()}
        c64_palette = np.array([hex_rgb(value) for value in C64_PALETTE], dtype=np.uint8)
        fine = draw_fine(fine_palette)
        slots = draw_c64()
        data = pack_c64(slots)
        c64 = render_c64(data, c64_palette)
        check(fine, c64, slots, data, fine_palette, c64_palette)
        look = preview(fine, c64)
        print(f"Preview: {look.width} x {look.height}, two title scenes at 3x nearest neighbour")

        for relative, image in (("fine/logo.png", fine), ("c64/logo.png", c64), ("look.png", look)):
            path = HERE / relative
            path.parent.mkdir(parents=True, exist_ok=True)
            image.save(path)
        # Each character has eight row bytes, most significant bit pair first.
        (HERE / "c64/logo.json").write_bytes((json.dumps(data, separators=(",", ":")) + "\n").encode())
    except (ValueError, KeyError, IndexError, OSError) as error:
        print(f"NOT OK: {error}", file=sys.stderr)
        return 1
    print("OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
