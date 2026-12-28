"""Draw the animation strips and their inspection sheet."""
import json
from pathlib import Path
from random import Random

from PIL import Image, ImageDraw, ImageFont

ART = Path(__file__).resolve().parents[1]
FINE = json.loads((ART / "palette.json").read_text())["colours"]
C64 = dict(black="#000000", grey="#b2b2b2", white="#ffffff", red="#842f2a",
           cyan="#78cbc6", purple="#994da6", green="#5aa34c", blue="#3e31a2",
           yellow="#eada70")
FRAMES = dict(boom=6, bigboom=8, shot=8, smoke=6, puff=6, spark=4, beam=4, cursor=4)


class Frame:
    """Place shapes on a 16-dot grid, with placement tuned for wide C64 dots."""
    def __init__(self, c64, tones):
        self.c64 = c64
        self.image = Image.new("RGBA", (8 if c64 else 16, 16))
        self.draw = ImageDraw.Draw(self.image)
        self.tones = (C64 if c64 else FINE)
        self.inks = tones

    def point(self, x, y):
        return (int(x) // 2 if self.c64 else int(x), int(y))

    def line(self, points, ink):
        self.draw.line([self.point(x, y) for x, y in points], self.tones[self.inks[ink]])

    def poly(self, points, ink):
        self.draw.polygon([self.point(x, y) for x, y in points], self.tones[self.inks[ink]])

    def dot(self, x, y, ink):
        self.draw.point(self.point(x, y), self.tones[self.inks[ink]])

    def finish(self):
        if self.c64:
            return self.image
        return self.image.resize((32, 32), Image.Resampling.NEAREST)


def flash(c64, t, big):
    tile = Frame(c64, ("black", "grey", "white") if c64 else ("dust0", "dust4", "white"))
    center = (8, 8)
    if t < 2:
        x, y = center
        r = (4 if big else 3) + t * (3 if big else 2)
        tile.poly([(x, y-r), (x+1, y-2), (x+r, y-1), (x+2, y+1),
                   (x+2, y+r), (x-1, y+2), (x-r, y+1), (x-2, y-1)], 1)
        tile.poly([(x, y-r+1), (x+1, y-1), (x+r-1, y), (x+1, y+1),
                   (x, y+3), (x-1, y+1), (x-r+1, y+1), (x-1, y-1)], 2)
    if t > 0:
        rays = [(-6, -4), (7, -5), (5, 5), (-6, 4), (1, -7), (-2, 6), (7, 1)]
        lifetimes = (4, 3, 7, 7, 3, 5, 7) if big else (5, 3, 5, 5, 4)
        for i, (dx, dy) in enumerate(rays[:7 if big else 5]):
            if t > lifetimes[i]:
                continue
            travel = min(1, (t + 0.9) / (5 if big else 4))
            fall = max(0, t - 2) ** 2 / (12 if big else 7)
            x, y = center[0] + dx * travel, center[1] + dy * travel + fall
            x, y = max(0, min(15, x)), max(0, min(15, y))
            if t < 4:
                tile.line([(x - dx / 6, y - dy / 6), (x, y)], 2 if t < 3 else 1)
            else:
                tile.dot(x, y, 0 if t > (5 if big else 4) or i % 2 else 1)
    return tile.finish()


def grains(c64, t, smoke):
    tones = ("black", "grey", "white") if c64 else ("dust0", "dust2", "dust4")
    tile = Frame(c64, tones)
    rng = Random(260 if smoke else 758)
    count = (15 if smoke else 13) - t * 2
    for i in range(count):
        dx, dy = rng.randrange(-8, 9), rng.randrange(-6, 6)
        spread = (2 + t) / 8
        x = (8 if smoke else 10 - t * 0.6) + dx * spread
        y = (7 if smoke else 9) + dy * spread + max(0, t - 2) * 0.7
        ink = 0 if smoke and i % 3 != 0 or t > 3 else 1
        tile.dot(x, y, ink)
        if t < 2 and i % 3 == 0:
            tile.dot(x + 1, y, ink)
        if not smoke and t < 3 and i % 4 == 0:
            tile.dot(x - 1, y - 1, 2 if i == 0 else 1)
    return tile.finish()


def spark(c64, t):
    tile = Frame(c64, ("black", "grey", "yellow") if c64 else ("amber0", "amber2", "white"))
    for i, (dx, dy) in enumerate([(-2, -1), (2, -2), (1, 2), (-2, 1)]):
        if t == 3 and i % 2:
            continue
        x, y = 8 + dx * (t + 1) * 0.8, 8 + dy * (t + 1) * 0.8
        tile.line([(x-dx/2, y-dy/2), (x, y)], 2 if t < 2 else 1)
    return tile.finish()


def shot(c64, t):
    weapon, beat = divmod(t, 2)
    inks = [
        (("black", "grey", "yellow"), ("dust1", "amber1", "amber2")),
        (("black", "grey", "yellow"), ("dust3", "steel2", "amber2")),
        (("black", "grey", "white"), ("black", "dust2", "dust4")),
        (("black", "grey", "cyan"), ("cyan0", "cyan2", "white")),
    ]
    tile = Frame(c64, inks[weapon][0 if c64 else 1])
    if weapon == 0:
        tile.line([(5 - beat * 2, 8), (10, 8)], 1)
        tile.line([(9, 8), (12 if beat else 11, 8)], 2)
    elif weapon == 1:
        tile.poly([(6, 6), (10, 7), (14, 8), (10, 9), (6, 10), (8, 8)], 1)
        tile.line([(2 if beat else 4, 8), (7, 8)], 2)
        if beat:
            tile.dot(5, 9, 2)
    elif weapon == 2:
        points = [(6, 6), (9, 5), (12, 7), (10, 10), (6, 9)] if not beat else [
            (7, 5), (11, 6), (12, 9), (8, 10), (5, 8)]
        tile.poly([(x, y + 1) for x, y in points], 0)
        tile.poly(points, 1)
        tile.line(points[:2], 2)
    else:
        tile.line([(2 if beat else 4, 8), (14, 8)], 1)
        tile.line([(6, 8), (13, 8)], 2)
        tile.dot(13 if beat else 11, 7, 1)
    return tile.finish()


def beam(c64, t):
    tile = Frame(c64, ("black", "grey", "cyan") if c64 else ("cyan0", "cyan2", "white"))
    r = (4, 7, 6, 4)[t]
    tile.poly([(8, 8-r), (8+r, 8), (8, min(15, 8+r)), (8-r, 8)], 0)
    tile.line([(8, 8-r), (8, min(15, 8+r))], 1)
    tile.line([(8-r, 8), (8+r, 8)], 1)
    tile.poly([(8, 5), (11, 8), (8, 11), (5, 8)], 2)
    for dx, dy in [(-1, -1), (1, 1), (-1, 1), (1, -1)]:
        tile.dot(8 + dx * (r - 1), 8 + dy * (r - 1), 1)
    return tile.finish()


def cursor(c64, t):
    colour = ("white", "white", "red", "green") if c64 else ("steel3", "white", "red1", "green1")
    tile = Frame(c64, ("black", "grey" if c64 else "steel1", colour[t]))
    arm = (3, 5, 4, 4)[t]
    for x, y, sx, sy in [(0, 0, 1, 1), (15, 0, -1, 1), (0, 15, 1, -1), (15, 15, -1, -1)]:
        tile.line([(x + sx * arm, y), (x, y), (x, y + sy * arm)], 2)
        if t >= 2:
            tile.dot(x + sx * (4 if t == 2 else 6), y + sy * (4 if t == 2 else 2), 2)
    return tile.finish()


def draw_frame(kind, c64, index):
    if kind in ("boom", "bigboom"):
        return flash(c64, index, big=kind == "bigboom")
    if kind in ("smoke", "puff"):
        return grains(c64, index, smoke=kind == "smoke")
    return {"spark": spark, "shot": shot, "beam": beam, "cursor": cursor}[kind](c64, index)


def main():
    look = Image.new("RGBA", (2372, 1756), "#14151f")
    draw = ImageDraw.Draw(look)
    font = ImageFont.load_default(size=17)
    for y, (kind, count) in enumerate(FRAMES.items()):
        for c64 in (False, True):
            mode = "c64" if c64 else "fine"
            folder = ART / "effects" / mode
            folder.mkdir(parents=True, exist_ok=True)
            w, h = (8, 16) if c64 else (32, 32)
            strip = Image.new("RGBA", (count * w, h))
            for index in range(count):
                strip.paste(draw_frame(kind, c64, index), (index * w, 0))
            strip.save(folder / f"{kind}.png")
            sw, sh = (96, 96) if c64 else (192, 192)
            left = 1584 if c64 else 32
            top = y * 218 + 36
            draw.text((left, top - 23), f"{kind} / {mode}", font=font, fill="#d2cbd4")
            for index in range(count):
                block = Image.new("RGBA", (sw - 2, sh - 2), "#6b6b70" if c64 else "#2f2d36")
                frame = strip.crop((index * w, 0, (index + 1) * w, h))
                block.alpha_composite(frame.resize((sw, sh), Image.Resampling.NEAREST))
                look.paste(block, (left + index * sw, top))
    look.save(ART / "effects" / "look.png")


if __name__ == "__main__":
    main()
