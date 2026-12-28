"""Stand-in pictures for the C64 view, drawn by a script where the real art is missing.

Each picture is an RGBA PIL image in the sizes of docs/ART.md, C64 part: a unit is 8 x 16 per cell, columns N E S W and rows
move a, move b, shoot; a building is a row of 8 pictures of (tiles wide x 8) x (tiles high x 16); ground sheets as tools/check_art.py
lists them. Only the shapes are simple. They use the C64 colours of ART.md, so pack.py can turn them into letters as it does the art.
"""

from PIL import Image, ImageDraw

BLACK = (0, 0, 0, 255)
GREY = (0xB2, 0xB2, 0xB2, 255)
SIDE_COLOUR = {
    "quorum": (0x78, 0xCB, 0xC6, 255),  # cyan
    "mandate": (0xEA, 0xDA, 0x70, 255),  # yellow
    "remnant": (0x5A, 0xA3, 0x4C, 255),  # green
}
CLEAR = (0, 0, 0, 0)

# Sheet sizes in tiles (columns, rows) of 8 x 16 dots, as in docs/GROUND.md.
GROUND_SHEETS = {
    "dust": (4, 1),
    "sand": (4, 2),
    "dark": (4, 2),
    "rock": (4, 4),
    "boulder": (4, 1),
    "rim": (4, 4),
    "ice": (4, 1),
    "scorch": (4, 1),
    "wall": (4, 4),
}


def unit_image(side, unit_id):
    """32 x 48: 4 columns (N, E, S, W) by 3 rows (move a, move b, shoot)."""
    img = Image.new("RGBA", (32, 48), CLEAR)
    draw = ImageDraw.Draw(img)
    body = SIDE_COLOUR.get(side, GREY)
    for col in range(4):
        for row in range(3):
            x0, y0 = col * 8, row * 16
            # A diamond body, black outline, a light on the front.
            draw.polygon([(x0 + 4, y0 + 2), (x0 + 6, y0 + 8), (x0 + 4, y0 + 13), (x0 + 2, y0 + 8)], fill=BLACK)
            draw.polygon([(x0 + 4, y0 + 3), (x0 + 5, y0 + 8), (x0 + 4, y0 + 12), (x0 + 3, y0 + 8)], fill=body)
            # Move b: the legs are apart.
            leg = GREY if row == 1 else BLACK
            draw.point([(x0 + 1, y0 + 13), (x0 + 6, y0 + 13)], fill=leg)
            draw.point([(x0 + 4, y0 + 4)], fill=(0xFF, 0xFF, 0xFF, 255))
    return img


def building_image(side, building_id, width, height):
    """(width * 8 * 8) x (height * 16): eight pictures of width x height tiles, from a foundation to rubble."""
    img = Image.new("RGBA", (8 * width * 8, height * 16), CLEAR)
    draw = ImageDraw.Draw(img)
    body = SIDE_COLOUR.get(side, GREY)
    for stage in range(8):
        x0 = stage * width * 8
        top = 16 * height - 2 - stage * 2 if stage < 5 else 16 * height // 2
        if stage == 7:
            draw.rectangle([x0 + 1, 16 * height - 3, x0 + width * 8 - 2, 16 * height - 2], fill=GREY)
            continue
        draw.rectangle([x0 + 1, max(top, 1), x0 + width * 8 - 2, 16 * height - 2], fill=BLACK)
        draw.rectangle([x0 + 2, max(top, 1) + 1, x0 + width * 8 - 3, 16 * height - 3], fill=body)
    return img


def ground_image(sheet):
    """A ground sheet: flat dust with a few dots, sand and rock a little lighter or darker."""
    cols, rows = GROUND_SHEETS[sheet]
    img = Image.new("RGBA", (cols * 8, rows * 16), CLEAR)
    draw = ImageDraw.Draw(img)
    for tile in range(cols * rows):
        x0, y0 = (tile % cols) * 8, (tile // cols) * 16
        draw.rectangle([x0, y0, x0 + 7, y0 + 15], fill=GREY if sheet in ("sand", "dark") else (0x84, 0x84, 0x84, 255))
        draw.point([(x0 + (tile * 3) % 7, y0 + (tile * 5) % 15)], fill=BLACK)
    return img
