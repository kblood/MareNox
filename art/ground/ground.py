"""Draw the Mare Nox ground and its daylight/shadow inspection map."""
import json
import runpy
from pathlib import Path
from random import Random

from PIL import Image, ImageDraw

ART = Path(__file__).resolve().parents[1]
FINE = json.loads((ART / "palette.json").read_text())["colours"]
C64 = dict(black="#000000", grey="#b2b2b2", white="#ffffff", red="#842f2a",
           cyan="#78cbc6", purple="#994da6", green="#5aa34c", blue="#3e31a2",
           yellow="#eada70")
GROUND = dict(dust=(4, 1), sand=(4, 2), dark=(4, 2), rock=(4, 4), boulder=(4, 1),
              rim=(4, 4), ice=(4, 1), scorch=(4, 1), wall=(4, 4))
CLEAR = (0, 0, 0, 0)


def canvas(size, base=None):
    return Image.new("RGBA", size, base or CLEAR)


def sheet(tiles, layout):
    w, h = tiles[0].size
    cols, rows = layout
    result = canvas((w * cols, h * rows))
    for index, tile in enumerate(tiles):
        result.paste(tile, (index % cols * w, index // cols * h))
    return result


def doubled(image):
    return image.resize((image.width * 2, image.height * 2), Image.Resampling.NEAREST)


def fine_sand(kind, index):
    """Keep the bed connected at full loads and expose dust as it thins."""
    tile = canvas((16, 16), FINE["dust1"])
    draw = ImageDraw.Draw(tile)
    dark = kind == "dark"
    thin = index >= 4
    phase = index % 4
    bed = FINE["dust0" if dark else "dust2"]
    crest = FINE["helium0" if dark else "dust3"]
    if thin:
        draw.polygon([(1, 5), (4, 3 + phase), (8, 3), (14, 5), (15, 8),
                      (12, 10), (9, 10 + phase), (4, 11), (2, 9)], fill=bed)
        draw.line([(1, 13), (4, 12), (6, 12)], fill=bed)
        draw.line([(11, 2), (13, 2), (14, 3)], fill=bed)
    else:
        draw.rectangle((0, 0, 15, 15), fill=bed)
        # Small breaks roughen the field's outline without lifting its bed.
        draw.line([(0, 1 + phase * 3), (1, 2 + phase * 3)], fill=FINE["dust1"])
        draw.line([(14, 5 - phase), (15, 4 - phase)], fill=FINE["dust1"])
        draw.point((3 + phase * 2, 15), fill=FINE["dust1"])
        draw.point((11 - phase * 2, 0), fill=FINE["dust1"])
    lengths = (3 + phase, 10 + phase % 2, 4 + phase)
    for band, y in enumerate((3, 7, 11)):
        if thin and band != 1:
            continue
        start = (0, 2 + phase, 15 - lengths[band])[band]
        end = start + lengths[band]
        draw.line([(start, y + 1), (start + 2, y + 1), (end - 2, y), (end, y)],
                  fill=crest)
        if not dark and not thin:
            draw.line([(start + 2, y + 2), (end - 2, y + 1)], fill=FINE["dust1"])
    if dark:
        draw.point((5 + phase, 8), fill=FINE["helium1"])
        if not thin:
            draw.point((12 - phase, 4 + phase), fill=FINE["helium1"])
            draw.line([(2, 13), (4, 12), (6, 12)], fill=crest)
    return tile


def fine_plain(kind, index):
    if kind in ("sand", "dark"):
        return fine_sand(kind, index)
    rng = Random(index + sum(map(ord, kind)) * 29)
    base = FINE["dust1"]
    tile = canvas((16, 16), base if kind in ("dust", "ice") else None)
    draw = ImageDraw.Draw(tile)

    def shape(points, colour):
        draw.polygon(points, fill=FINE[colour])

    if kind == "boulder":
        outlines = [
            [(3, 5), (5, 3), (10, 3), (13, 6), (12, 10), (9, 12), (4, 10)],
            [(2, 8), (4, 5), (9, 3), (12, 4), (13, 8), (10, 11), (4, 12)],
        ]
        if index < 3:
            points = outlines[index % 2]
            shape([(x + 1, y + 2) for x, y in points], "black")
            shape(points, "dust2")
            shape([points[0], points[1], points[2], (9, 6), (6, 8)], "dust4")
            shape([(6, 8), (9, 6), points[2], points[3], (11, 9)], "dust3")
            shape([(6, 8), (11, 9), points[4], points[5]], "dust0")
            if index == 2:
                draw.line([(7, 3), (8, 6), (7, 8), (9, 12)], fill=FINE["black"])
        else:
            for x, y, w in [(4, 6, 3), (9, 4, 2), (10, 9, 3), (6, 11, 2)]:
                shape([(x, y + 1), (x + w, y), (x + w + 1, y + 2), (x, y + 2)], "black")
                draw.line((x, y, x + w - 1, y), fill=FINE["dust3"])
        return tile

    if kind == "scorch":
        for y in range(2, 14):
            for x in range(2, 14):
                distance = ((x - 7) / 5) ** 2 + ((y - 8) / 4) ** 2
                if distance < rng.uniform(0.35, 1.3):
                    draw.point((x, y), FINE["black" if distance < 0.3 else "dust0"])
        return tile

    if kind == "ice":
        for x, y in [(4 + index, 5), (9, 9 - index), (6, 11)]:
            shape([(x - 2, y + 1), (x + 1, y - 2), (x + 2, y), (x, y + 2)], "steel0")
            draw.line((x - 1, y, x + 1, y - 2), fill=FINE["steel1"])
            draw.point((x + 1, y - 2), FINE["steel2"])

    for _ in range(3 if kind == "dust" else 2):
        x, y = rng.randrange(1, 15), rng.randrange(1, 14)
        draw.point((x, y), FINE["dust2"])
        draw.point((x + 1, y + 1), FINE["dust0"])
    if kind == "dust" and index in (1, 3):
        x, y = (5, 11) if index == 1 else (11, 5)
        shape([(x - 2, y), (x, y - 1), (x + 2, y), (x + 1, y + 2), (x - 1, y + 2)], "dust2")
        draw.line((x - 1, y, x + 1, y), fill=FINE["dust0"])
        draw.point((x + 1, y + 1), FINE["dust1"])
    return tile


def profile(kind, mask, x, y):
    """Signed distance to the joint. The straight ends match opposite edges."""
    x -= 7.5
    y -= 7.5
    radius = {"rock": 7.5, "rim": 3.2, "wall": 2.7}[kind]
    if kind == "wall":
        center = max(abs(x), abs(y)) - radius - 0.4
    else:
        center = (x * x + y * y) ** 0.5 - radius
    distances = [center]
    for flag, along, cross in [(1, -y, x), (2, x, y), (4, y, x), (8, -x, y)]:
        if mask & flag:
            distances.append(max(-along, abs(cross) - radius))
    return min(distances)


def fine_joint(kind, mask):
    tile = canvas((16, 16), FINE["dust1"] if kind != "wall" else None)
    for y in range(16):
        for x in range(16):
            distance = profile(kind, mask, x, y)
            if distance > 1:
                continue
            slope = profile(kind, mask, x - 1, y - 1) - profile(kind, mask, x + 1, y + 1)
            if distance > 0:
                tone = "black" if kind != "rock" and slope < -0.5 else "dust1"
                if kind == "wall" and tone == "dust1":
                    continue
            elif kind == "rock":
                tone = "dust2"
            elif kind == "rim":
                tone = "dust0" if slope < -0.5 else "dust2"
                if slope > 0.5 and -2.5 < distance < -0.5:
                    tone = "dust3"
                if distance < -2.5:
                    tone = "dust2"
            else:
                tone = "dust3" if slope > 0.5 else "dust0" if slope < -0.5 else "dust2"
                if 0 < x < 15 and 0 < y < 15 and distance < -0.5 and (x + 2 * y) % 8 == 3:
                    tone = "dust1"
            tile.putpixel((x, y), tuple(bytes.fromhex(FINE[tone][1:])) + (255,))
    return tile


# Each entry is one letter. Dots take the raster background; v uses colour RAM.
GRAINS = (
    ".... .... .... .... .... .... .... ....",
    ".... .... .... .gg. gg.. .... .... ....",
    ".... .... .g.. g... .... .gg. .... ....",
    ".... .... .... ...g .gg. .... .... ....",
    ".... .... .... .k.. ..v. .... .... ....",
    ".... .... .k.. ..k. .v.. .... .... ....",
    ".... .... .... .v.. .k.. .... .... ....",
    ".... .... .v.. .gv. ..k. .... .... ....",
    ".... .... .... ..g. .... .... .... ....",
    ".... .... .... .g.. ..g. .... .... ....",
    ".... .... .... .g.. ..k. .... .... ....",
)

# Top-left quadrants, with vertical and horizontal exits toggled in that order.
# Mirroring gives the other quarters. Lit edges and cast shadows are placed
# after mirroring, so their light never changes with the orientation of a tile.
ROCK_QUARTERS = (
    "0000 0000 0001 0011 0111 0111 0111 0111",
    "0000 0000 0001 0011 1111 1111 1111 1111",
    "0111 0111 0111 0111 0111 0111 0111 0111",
    "0111 0111 1111 1111 1111 1111 1111 1111",
)
RIM_QUARTERS = (
    "0000 0000 0000 0000 0001 0011 0011 0011",
    "0000 0000 0000 0000 0011 1111 1111 1111",
    "0011 0011 0011 0011 0011 0011 0011 0011",
    "0011 0011 0011 0011 0011 1111 1111 1111",
)
WALL_QUARTERS = (
    "0000 0000 0000 0000 0000 0001 0011 0011",
    "0000 0000 0000 0000 0000 1111 1111 1111",
    "0011 0011 0011 0011 0011 0011 0011 0011",
    "0011 0011 0011 0011 0011 1111 1111 1111",
)
C64_INK = dict(k="black", g="grey")


def glyph(tile, pattern, left=0, top=0, free="purple"):
    draw = ImageDraw.Draw(tile)
    for y, row in enumerate(pattern.split()):
        for x, dot in enumerate(row):
            if dot != ".":
                draw.point((left + x, top + y), C64[C64_INK.get(dot, free)])


def c64_joint(kind, mask):
    tile = canvas((8, 16))
    quarters = {"rock": ROCK_QUARTERS, "rim": RIM_QUARTERS, "wall": WALL_QUARTERS}[kind]
    for j in range(2):
        for i in range(2):
            vertical = bool(mask & (1 if j == 0 else 4))
            horizontal = bool(mask & (8 if i == 0 else 2))
            rows = quarters[vertical * 2 + horizontal].split()
            if j:
                rows = rows[::-1]
            if i:
                rows = [row[::-1] for row in rows]

            def filled(x, y):
                # The quadrant mirrors at its inner edges, and each open
                # exit continues at its outer edge.
                return rows[min(7, max(0, y))][min(3, max(0, x))] == "1"

            draw = ImageDraw.Draw(tile)
            for y in range(8):
                for x in range(4):
                    if filled(x, y):
                        lit = not filled(x - 1, y) or not filled(x, y - 1)
                        shade = not filled(x + 1, y) or not filled(x, y + 1)
                        if kind == "wall":
                            tone = "grey" if lit else "black" if shade else "red"
                        elif kind == "rock":
                            if lit and not (vertical and horizontal):
                                tone = "grey"
                            else:
                                continue
                        elif lit:
                            tone = "grey"
                        elif shade:
                            tone = "black"
                        else:
                            continue
                        draw.point((4 * i + x, 8 * j + y), C64[tone])
    draw = ImageDraw.Draw(tile)
    if kind == "rock":
        across, down = "." * 8, "." * 16
    elif kind == "rim":
        across, down = "..g..k..", ".....g....k....."
    else:
        across, down = "..grrk..", ".....grrrrk....."
    for flag, edge, points in (
        (1, across, [(x, 0) for x in range(8)]),
        (2, down, [(7, y) for y in range(16)]),
        (4, across, [(x, 15) for x in range(8)]),
        (8, down, [(0, y) for y in range(16)]),
    ):
        for dot, point in zip(edge, points):
            ink = C64[C64_INK.get(dot, "red")] if dot != "." and mask & flag else CLEAR
            draw.point(point, ink)
    return tile


C64_BOULDERS = (
    """........ ........ ........ ..ggg... .gg..k.. .g...kk. .g...kk. .g....k.
    .k...kk. ..kkkkk. ...kkk.. ........ ........ ........ ........ ........""",
    """........ ........ ........ ...gg... ..gg.k.. .gg...k. .g....k. .g....kk
    .k....kk .kk..kk. ..kkkk.. ...kk... ........ ........ ........ ........""",
    """........ ........ ........ ..ggg... .ggk.k.. .g.k.kk. .g..kkk. .g.k..k.
    .k.k.kk. ..kkkkk. ...kkk.. ........ ........ ........ ........ ........""",
    """........ ........ ........ ........ ....g... ..g..k.. ..kk.... ........
    .....g.. .g...kk. ..k.kk.. ........ ...g.... ....k... ........ ........""",
)

GRAIN_TILES = {
    "dust": [(0, 0, 0, 0), (0, 0, 8, 0), (0, 0, 0, 9), (8, 0, 0, 8)],
    "sand": [(1, 3, 1, 3), (3, 1, 2, 1), (1, 2, 3, 1), (3, 1, 1, 2),
             (0, 1, 0, 3), (1, 0, 3, 0), (0, 2, 1, 0), (3, 0, 0, 1)],
    "dark": [(4, 5, 6, 1), (6, 4, 5, 6), (5, 6, 4, 5), (4, 1, 5, 4),
             (0, 4, 6, 0), (5, 0, 0, 4), (0, 6, 4, 0), (6, 0, 0, 5)],
    "ice": [(0, 7, 7, 0), (7, 0, 10, 7), (0, 7, 10, 7), (7, 10, 7, 0)],
}


def c64_plain(kind, index):
    tile = canvas((8, 16))
    if kind == "boulder":
        glyph(tile, C64_BOULDERS[index])
    elif kind == "scorch":
        rng = Random(87 + index)
        draw = ImageDraw.Draw(tile)
        for y in range(3, 13):
            for x in range(1, 7):
                if ((x - 3.5) / 3) ** 2 + ((y - 7.5) / 5) ** 2 < rng.uniform(0.3, 1.2):
                    draw.point((x, y), C64["black"])
    else:
        for i, pattern in enumerate(GRAIN_TILES[kind][index]):
            glyph(tile, GRAINS[pattern], i % 2 * 4, i // 2 * 8,
                  free="cyan" if kind == "ice" else "purple")
    return tile


def letters(tiles):
    """Count both RGBA cells and glyphs after moving the free colour to RAM."""
    rgba, codes = set(), set()
    fixed = {CLEAR: 0, (0, 0, 0, 255): 1, (178, 178, 178, 255): 2}
    for kind, variants in tiles.items():
        if kind in ("wall", "scorch"):
            continue
        for tile in variants:
            for y in (0, 8):
                for x in (0, 4):
                    cell = tuple(tile.crop((x, y, x + 4, y + 8)).getdata())
                    rgba.add(cell)
                    codes.add(tuple(fixed.get(pixel, 3) for pixel in cell))
    if len(rgba) > 56:
        raise ValueError(f"{len(rgba)} C64 ground cells exceed the 56-letter budget")
    print(f"C64 ground: {len(rgba)} distinct RGBA cells, {len(codes)} packed letters")


MAP = (
    "....ss....RRRRR.....",
    "..ssss...RRRRRR..b..",
    "..shs....RRR..R.....",
    "...s......RR........",
    ".b....dd........i...",
    ".....dddd...OOOO....",
    "...bdddd....O..OO...",
    "....hd.....OO...O.i.",
    "..b........O...OO.i.",
    "....WWWW...OOOOO..i.",
)
SURFACES = {".": "dust", "s": "sand", "h": "sand", "d": "dark", "R": "rock",
            "b": "boulder", "O": "rim", "i": "ice", "W": "wall"}


def map_preview(tiles, c64, night_colours):
    size = (8, 16) if c64 else (32, 32)
    w, h = size
    result = canvas((20 * w, 10 * h), "#7b7b7b" if c64 else FINE["dust1"])
    rng = Random(324)
    for y, row in enumerate(MAP):
        assert len(row) == 20
        for x, symbol in enumerate(row):
            kind = SURFACES[symbol]
            index = rng.randrange(4)
            if kind in ("rock", "rim", "wall"):
                index = sum(flag for dx, dy, flag in [(0, -1, 1), (1, 0, 2), (0, 1, 4), (-1, 0, 8)]
                            if 0 <= x + dx < 20 and 0 <= y + dy < 10
                            and MAP[y + dy][x + dx] == symbol)
            elif symbol == "h" or (symbol == "d" and x in (4, 5)):
                index += 4
            if kind in ("wall", "boulder"):
                result.alpha_composite(tiles["dust"][rng.randrange(4)], (x * w, y * h))
            result.alpha_composite(tiles[kind][index], (x * w, y * h))
            if (x, y) in ((16, 3), (14, 8)):
                result.alpha_composite(tiles["scorch"][index % 4], (x * w, y * h))
    shadow_start = result.height * 2 // 3
    remap = {tuple(bytes.fromhex(day[1:])) + (255,): tuple(bytes.fromhex(night[1:])) + (255,)
             for day, night in night_colours.items()}
    for y in range(shadow_start, result.height):
        for x in range(result.width):
            pixel = result.getpixel((x, y))
            result.putpixel((x, y), remap.get(pixel, pixel))
    return result.resize((result.width * (6 if c64 else 3), result.height * 3),
                         Image.Resampling.NEAREST)


def main():
    maps = []
    night = runpy.run_path(ART.parent / "tools" / "board.py")["NIGHT_COLOURS"]
    for mode in ("fine", "c64"):
        c64 = mode == "c64"
        folder = ART / "ground" / mode
        folder.mkdir(parents=True, exist_ok=True)
        tiles = {}
        for kind, layout in GROUND.items():
            joint = kind in ("rock", "rim", "wall")
            draw = (c64_joint if joint else c64_plain) if c64 else (fine_joint if joint else fine_plain)
            variants = [draw(kind, index) for index in range(layout[0] * layout[1])]
            tiles[kind] = variants if c64 else [doubled(tile) for tile in variants]
            sheet(tiles[kind], layout).save(folder / f"{kind}.png")
        if c64:
            letters(tiles)
        night_colours = {"#7b7b7b": "#2c2b6b", "#b2b2b2": "#7b7b7b"} if c64 else night
        maps.append(map_preview(tiles, c64, night_colours))
    look = canvas((max(im.width for im in maps), sum(im.height for im in maps) + 12), "#13141c")
    look.paste(maps[0], (0, 0))
    look.paste(maps[1], (0, maps[0].height + 12))
    look.save(ART / "ground" / "look.png")
    runpy.run_path(ART / "effects" / "effects.py", run_name="__main__")


if __name__ == "__main__":
    main()
