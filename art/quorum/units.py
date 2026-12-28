"""Draw the Quorum unit sheets and their six-times viewing board."""
import json
from math import cos, radians, sin
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

HERE = Path(__file__).resolve().parent
PALETTE = json.loads((HERE.parent / "palette.json").read_text())["colours"]
UNITS = ("mote", "spark", "stilt", "lance", "watcher", "relay")
GROUND = "#47444d"
NEAREST = Image.Resampling.NEAREST
INK = tuple(bytes.fromhex(PALETTE["ink"][1:]))
RIM = tuple(bytes.fromhex(PALETTE["steel3"][1:])) + (255,)
WRECK_RIM = tuple(bytes.fromhex(PALETTE["steel0"][1:])) + (255,)


class FineFrame:
    """Place facets on the 16-dot grid that the classic ports display."""

    def __init__(self, bearing):
        self.image = Image.new("RGBA", (16, 16))
        angle = radians(bearing)
        self.cos = cos(angle)
        self.sin = sin(angle)

    def facet(self, colour, *points):
        dots = []
        for x, y in points:
            dots.append((
                8 + round(x * self.cos - y * self.sin),
                8 + round(x * self.sin + y * self.cos),
            ))
        draw = ImageDraw.Draw(self.image)
        if len(dots) == 1:
            draw.point(dots[0], PALETTE[colour])
        elif len(dots) == 2:
            draw.line(dots, PALETTE[colour])
        else:
            draw.polygon(dots, PALETTE[colour])

    def light(self, rim):
        # The lighting comes from the screen's upper left for every bearing.
        source = self.image.copy()
        for y in range(16):
            for x in range(16):
                colour = source.getpixel((x, y))
                if colour[:3] != INK:
                    continue
                above = y == 0 or source.getpixel((x, y - 1))[3] == 0
                left = x == 0 or source.getpixel((x - 1, y))[3] == 0
                if above and left:
                    self.image.putpixel((x, y), rim)


def mote(p, pose):
    wing = 4 if pose == 1 else 3
    p("ink", (0,-4), (2,-3), (wing,-2), (wing,2), (2,3), (0,4),
      (-2,3), (-wing,2), (-wing,-2), (-2,-3))
    p("cyan1", (-wing,-2), (-2,-3), (-1,-1), (-2,2), (-wing,1))
    p("steel2", (wing,-1), (2,-3), (1,-1), (2,2), (wing,1))
    p("steel3", (0,-4), (2,-2), (1,1), (-1,1), (-2,-2))
    p("cyan2", (-wing,-1), (-2,-2), (-1,0), (-2,1), (-wing,1))
    p("cyan2", (0,-2), (1,0), (0,2), (-1,0))
    p("white" if pose else "cyan1", (0,-1), (0,0))
    p("steel1", (-2,2), (-1,3), (1,3), (2,2))
    p("team1", (-1,2), (0,3), (1,2))
    p("team3", (0,2))
    if pose == 2:
        p("cyan2", (-2,1), (-1,3), (0,4), (1,3), (2,1))
        p("white", (0,4))


def spark(p, pose):
    tail = 5 if pose == 1 else 4
    p("ink", (0,-7), (2,-4), (3,0), (5,4), (4,tail), (0,3),
      (-4,tail), (-5,4), (-3,0), (-2,-4))
    p("steel2", (0,-6), (-2,-3), (-4,3), (-3,4), (0,2))
    p("steel1", (0,-5), (2,-3), (4,3), (3,4), (0,2))
    p("cyan1", (0,-5), (2,0), (2,2), (0,3), (-2,2), (-2,0))
    p("cyan2", (-2,-3), (-3,1), (-4,3), (-2,2), (-1,-1))
    p("cyan0", (-2,0), (-1,1))
    p("steel3", (0,-6), (1,-3), (0,0), (-1,-3))
    p("cyan2", (0,0), (1,1), (0,2), (-1,1))
    p("cyan0", (2,1), (3,3))
    p("cyan2", (2,0), (3,2), (4,3))
    p("team1", (-2,3), (-4,4))
    p("team2", (2,3), (4,4))
    if pose == 1:
        p("cyan2", (-4,4), (-3,5))
        p("cyan2", (4,4), (3,5))
    if pose == 2:
        p("white", (0,-7), (0,-5))
        p("cyan2", (-1,-5), (1,-5))


def stilt(p, pose):
    step = pose == 1
    front = -5 if step else -7
    left, right = (6,3) if step else (3,6)
    p("ink", (-2,0), (-2,-4), (0,front), (2,front+1), (2,0))
    p("ink", (-1,-1), (-5,0), (-7,left-1), (-6,left), (-3,left-1), (-3,3), (0,3))
    p("ink", (1,-1), (5,0), (7,right-1), (6,right), (3,right-1), (3,3), (0,3))
    p("steel2", (-2,-3), (0,front+1), (1,front+1), (1,0), (-1,0))
    p("steel2", (-2,1), (-5,1), (-6,left-1), (-5,left-1), (-3,2))
    p("steel1", (2,1), (5,1), (6,right-1), (5,right-1), (3,2))
    p("cyan2", (-6,left-1), (-5,left-1))
    p("cyan2", (6,right-1), (5,right-1))
    p("cyan2", (0,front), (-1,front+2))
    p("ink", (0,-3), (4,0), (3,3), (0,4), (-3,3), (-4,0))
    p("steel2", (0,-2), (3,0), (2,2), (0,3), (-2,2), (-3,0))
    p("steel3", (0,-2), (-2,-1), (-3,0))
    p("cyan0", (-2,0), (0,2), (2,0))
    p("cyan2", (0,-1), (2,0), (0,1), (-2,0))
    p("cyan1", (-4,1), (-2,1))
    p("cyan2", (4,1), (2,1))
    p("team1", (-2,2), (0,3), (2,2))
    p("team3", (0,2))
    if pose == 2:
        p("cyan2", (-1,-4), (1,-4))
        p("white", (0,-5), (0,-3))


def lance(p, pose):
    step = pose == 1
    tip = -6 if step else -7
    p("ink", (-1,tip), (1,tip), (2,-2), (4,0), (4,4),
      (2,5), (0,6), (-2,5), (-4,4), (-4,0), (-2,-2))
    p("ink", (-3,1), (-5,1 if step else 3), (-5,3 if step else 5), (-3,4))
    p("ink", (3,1), (5,3 if step else 1), (5,5 if step else 3), (3,4))
    p("steel2", (-1,tip+1), (-1,-2), (0,0), (1,-2), (1,tip+1))
    p("steel3", (-1,tip+1), (-1,-2))
    p("cyan2", (0,tip), (0,-2))
    p("steel2", (0,-2), (3,0), (3,3), (1,5), (-2,4), (-3,1))
    p("steel3", (-2,0), (-3,2), (-2,2), (0,-1))
    p("cyan1", (-2,2), (0,0), (2,2), (0,4))
    p("cyan2", (0,-1), (0,1), (1,2))
    p("cyan2", (-4,2 if step else 4), (-5,2 if step else 4))
    p("cyan2", (4,4 if step else 2), (5,4 if step else 2))
    p("team1", (-2,4), (2,4), (0,5))
    p("team3", (0,4))
    if pose == 2:
        p("cyan2", (-2,-6), (2,-6))
        p("white", (0,-7), (0,-4))


def watcher(p, pose):
    p("ink", (-2,-6), (2,-6), (5,-4), (6,-2), (6,2), (4,5),
      (2,6), (-2,6), (-5,4), (-6,2), (-6,-2), (-4,-5))
    p("steel0", (-2,-5), (2,-5), (5,-2), (5,2), (2,5),
      (-2,5), (-5,2), (-5,-2))
    p("cyan0", (-2,-4), (2,-4), (4,-2), (4,2), (2,4),
      (-2,4), (-4,2), (-4,-2))
    p("night", (0,-4), (3,0), (0,4), (-3,0))
    p("cyan1", (0,-3), (3,0), (0,3), (-3,0))
    p("cyan2", (0,-2), (2,0), (0,2), (-2,0))
    pupil = 1 if pose == 1 else 0
    p("ink", (pupil,-1), (pupil,1))
    p("white", (pupil-1,-1))
    p("team0", (-4,2), (-2,4), (2,4), (4,2), (2,5), (-2,5))
    p("team1", (-2,5), (2,5))
    p("team2", (-2,4), (-1,5))
    if pose == 1:
        p("cyan2", (-4,-2), (-2,-4))
    if pose == 2:
        p("white", (-4,0), (-2,-3))
        p("white", (-2,-3), (0,-4))
        p("cyan2", (0,-4), (2,-3))
        p("cyan2", (2,-3), (4,0))
        p("ink", (0,-1), (0,1))


def relay(p, pose):
    step = pose == 1
    left, right = (5,3) if step else (3,5)
    p("ink", (0,-2), (-3,-5), (-6,-4), (-4,0), (-1,2))
    p("ink", (0,-2), (3,-5), (6,-4), (4,0), (1,2))
    p("ink", (-1,0), (-5,1), (-7,left), (-4,left), (-2,4), (0,3))
    p("ink", (1,0), (5,1), (7,right), (4,right), (2,4), (0,3))
    p("steel2", (-5,-4), (-3,-4), (-1,-1), (-3,0))
    p("steel1", (5,-4), (3,-4), (1,-1), (3,0))
    p("steel2", (-2,2), (-4,2), (-6,left), (-5,left), (-3,3))
    p("steel2", (2,2), (4,2), (6,right), (5,right), (3,3))
    p("cyan2", (-6,left), (-5,left))
    p("cyan2", (6,right), (5,right))
    p("cyan2", (-5,-4), (-3,-4))
    p("cyan2", (5,-4), (3,-4))
    p("ink", (0,-7), (3,-3), (2,-1), (3,2), (0,5), (-3,2), (-2,-1), (-3,-3))
    p("steel3", (0,-6), (-2,-3), (-1,-1), (-2,1), (0,4))
    p("steel2", (0,-6), (2,-3), (1,-1), (2,2), (0,4))
    p("cyan1", (0,-5), (1,-3), (0,-1), (-1,-3))
    p("cyan0", (-2,0), (0,2), (2,0))
    p("cyan2", (-2,1), (2,1))
    p("team1", (-1,2), (1,2), (0,4))
    p("team3", (0,3))
    p("white", (0,-4 if step else -6))
    p("cyan2", (0,-5), (0,0))
    if pose == 2:
        p("cyan2", (-3,-5), (-2,-6))
        p("cyan2", (3,-5), (2,-6))
        p("white", (0,-7), (0,-4))


FINE_MODELS = dict(zip(UNITS, (mote, spark, stilt, lance, watcher, relay)))
# Each wreck keeps part of the unit's original hardware.
FRACTURES = {
    "mote": (((-3,1), (-4,0), (-3,-2)), ((3,-1), (4,1))),
    "spark": (((-4,2), (-2,-2), (-1,-1)), ((3,-3), (4,-5))),
    "stilt": (((-5,4), (-6,2), (-4,0)), ((4,1), (5,4), (6,4))),
    "lance": (((1,-2), (2,-4), (1,-5), (0,-3)), ((2,-6), (2,-7))),
    "watcher": (((-5,-2), (-3,-4), (0,-5), (-1,-3)), ((4,1), (5,2), (3,4))),
    "relay": (((-5,-3), (-3,-3), (-2,-1)), ((2,-3), (4,-5), (3,-2))),
}
WRECK_PALETTE = {
    "steel1": "steel0", "white": "steel1", "cyan0": "night",
    "cyan1": "steel0", "cyan2": "cyan0", "team1": "team0",
    "team2": "team1", "team3": "team1",
}


def wreck(draw, unit):
    near, far = FRACTURES[unit]
    draw("ink", *near)
    draw("steel0", *far)
    draw("ink", (-3,0), (-1,-3), (0,-2), (2,-2), (3,0), (2,3), (-2,3))
    draw("night", (-2,-1), (0,-2), (1,0), (0,3), (-2,2))
    draw("steel1", (-2,-1), (0,0), (-1,1))
    draw("cyan1", (1,1), (1,2))
    draw("team1", (-1,2))


def fine_sheet(unit):
    sheet = Image.new("RGBA", (160,128))
    for row in range(4):
        for column, heading in enumerate((0,45,90,135,180)):
            frame = FineFrame(heading)
            model = FINE_MODELS[unit]
            if row == 3:
                def damaged_facet(colour, *points):
                    shifted = [(x // 2 - 1, y // 2 + 1) for x, y in points]
                    frame.facet(WRECK_PALETTE.get(colour, colour), *shifted)

                model(damaged_facet, 0)
                wreck(frame.facet, unit)
            else:
                model(frame.facet, row)
            frame.light(WRECK_RIM if row == 3 else RIM)
            sheet.paste(frame.image.resize((32,32), NEAREST), (column*32,row*32))
    return sheet

# C64 masters are hand placed in double-width dots. Each pair is north/east.
# Space between tokens merely separates rows, and omitted rows are transparent.
C64_MODELS = {
    "mote": (
        (4, "...kk... ..kgck.. .kgccgk. .kgccgk. .kgccgk. .kkcckk. ..kcck.. ...kk..."),
        (4, "...kk... ..kggk.. ..kccgk. .kcccgk. .kcccgk. ..kccgk. ..kggk.. ...kk..."),
    ),
    "spark": (
        (1, "...ck... ...ck... ...gk... ..kgkk.. ..kcck.. ..kgck.. .kgkkgk. .kckkck. .kk..kk. ..k..k.."),
        (3, ".kk..... .kck.... ..kgk... ..kgck.. ...kgcck ...kgcck ..kgck.. ..kgk... .kck.... .kk....."),
    ),
    "stilt": (
        (1, "...kk... ...ck... ...ck... ..kgck.. ..kcck.. ..kcck.. .kkcckk. .ckcckc. .ckkkkc. .c....c. .k....c. ......k."),
        (2, ".kk..... .cck.... ..kck... ...gcck. ...kccck ...kcccc ...kccck ..kcck.. ..kck... ..ck.... .ck..... .kk....."),
    ),
    "lance": (
        (1, "...ck... ...gk... ...gk... ...gk... ...gk... ...gk... ..kcck.. ..gcck.. .kgccgk. .kgcckk. ..kcckk. ..gkkg.. ..k..k.."),
        (3, "..k..... .kgk.... .kck.... kkgkk... kgcckkkk kgccccgc kgccgggg kkgkk... .kkgk... ...gk... ...k...."),
    ),
    "watcher": (
        (2, "..kkkk.. .kggggk. .gcccgk. kgcccgkk kgckccgk kgckccgk kgckccgk kgccccgk kgcccgkk .kgccgk. .kkggkk. ..kkkk.."),
        (2, "..kkkk.. .kggggk. .ggccck. kgccccgk kgccckgk kgccckgk kgccckgk kgccccgk kkgcccgk .kgccgk. .kkggkk. ..kkkk.."),
    ),
    "relay": (
        (1, "...ww... ...kk... ..gwwg.. .gkwwkg. ..kwwk.. ...wg... .kkggkk. .kgccgk. ..kcck.. .kkcckk. .kgkkgk. .k....k."),
        (2, "...ww... ...kw... ..gwwg.. .gkwwkg. ..kgwk.. ...gw... .kkcckk. .kgccck. ..kcck.. .kkcckk. .kgkkgk. ..k...k."),
    ),
}
C64_COLOURS = {"k":"#000000", "g":"#b2b2b2", "c":"#78cbc6", "w":"#ffffff"}
# Explicit dot edits in the north and east masters for alternate poses.
C64_MOVE = {
    "mote": (
        [(1,6,"."), (6,6,"."), (1,7,"c"), (6,8,"c"), (3,8,"g"), (4,8,"g")],
        [(2,6,"."), (1,7,"."), (2,8,"."), (3,5,"c"), (3,10,"c"), (4,7,"g"), (4,8,"g")],
    ),
    "spark": (
        [(1,9,"c"), (6,9,"c"), (1,10,"."), (6,10,"."), (2,10,"c"), (5,10,"c")],
        [(1,3,"."), (1,4,"c"), (0,5,"c"), (0,10,"c"), (1,11,"c"), (1,12,".")],
    ),
    "stilt": (
        [(3,1,"."), (3,2,"."), (3,3,"c"), (3,11,"."), (1,10,"g"), (1,11,"g"), (1,12,"k"), (6,10,"k"), (6,11,"."), (6,12,".")],
        [(1,2,"."), (1,3,"."), (2,3,"c"), (7,7,"."), (6,7,"c"), (1,12,"."), (1,13,"."), (2,12,"k"), (1,11,"."), (2,11,"g"), (3,11,"k")],
    ),
    "lance": (
        [(1,9,"."), (1,10,"."), (1,8,"g"), (2,12,"."), (2,13,"."), (5,12,"g"), (5,13,"k"), (5,7,"c")],
        [(2,3,"."), (1,4,"."), (1,5,"."), (2,4,"g"), (2,5,"c"), (3,13,"g"), (3,14,"k"), (2,11,"g")],
    ),
    "watcher": (
        [(3,6,"c"), (3,7,"c"), (3,8,"c"), (4,6,"k"), (4,7,"k"), (4,8,"k"), (1,5,"c"), (2,4,"g")],
        [(5,6,"c"), (5,7,"c"), (5,8,"c"), (4,6,"k"), (4,7,"k"), (4,8,"k"), (6,4,"g"), (6,5,"c")],
    ),
    "relay": (
        [(2,3,"w"), (5,3,"w"), (1,11,"."), (0,11,"k"), (0,12,"k"), (6,12,"."), (7,12,"k")],
        [(2,4,"w"), (5,4,"w"), (2,13,"."), (1,13,"k"), (6,12,"g"), (6,13,"."), (7,13,"k")],
    ),
}
C64_WORK = {
    "mote": ([(2,9,"c"), (5,9,"c"), (3,10,"c"), (4,10,"c"), (3,7,"g")],
             [(2,6,"c"), (2,9,"c"), (1,7,"c"), (1,8,"c"), (4,7,"g")]),
    "spark": ([(3,0,"c"), (2,1,"c"), (4,1,"c"), (3,2,"g")],
              [(6,6,"g"), (7,6,"c"), (7,7,"c"), (7,8,"c")]),
    "stilt": ([(3,0,"c"), (2,1,"c"), (4,1,"c"), (3,2,"c")],
              [(7,6,"c"), (7,7,"c"), (7,8,"c"), (6,7,"g")]),
    "lance": ([(3,0,"c"), (2,1,"c"), (4,1,"c"), (3,2,"c")],
              [(7,7,"c"), (7,8,"c"), (7,9,"c"), (5,8,"c")]),
    "watcher": ([(2,3,"c"), (3,3,"c"), (4,3,"c"), (5,3,"c"), (1,4,"c"), (6,4,"c"), (3,6,"g")],
                [(6,4,"c"), (6,5,"c"), (6,6,"c"), (6,7,"c"), (6,8,"c"), (6,9,"c"), (5,7,"g")]),
    "relay": ([(1,1,"w"), (6,1,"w"), (2,2,"w"), (5,2,"w"), (0,4,"w"), (7,4,"w")],
              [(1,2,"w"), (6,2,"w"), (2,3,"w"), (5,3,"w"), (0,5,"w"), (7,5,"w")]),
}


def c64_sheet(unit):
    sheet = Image.new("RGBA", (32,48))
    for axis, (top, pattern) in enumerate(C64_MODELS[unit]):
        for row, edits in enumerate(([], C64_MOVE[unit][axis], C64_WORK[unit][axis])):
            frame = Image.new("RGBA", (8,16))
            draw = ImageDraw.Draw(frame)
            for y, dots in enumerate(pattern.split(), top):
                assert len(dots) == 8
                for x, dot in enumerate(dots):
                    if dot != ".":
                        draw.point((x,y), C64_COLOURS[dot])
            for x, y, dot in edits:
                draw.point((x,y), C64_COLOURS.get(dot, (0,0,0,0)))
            x = axis*8
            sheet.paste(frame, (x,row*16))
            flip = Image.Transpose.FLIP_LEFT_RIGHT if axis or unit == "relay" else Image.Transpose.FLIP_TOP_BOTTOM
            mirrored = frame.transpose(flip)
            if unit == "relay" and axis == 0:
                # The mast stays upright as the low base turns underneath.
                ImageDraw.Draw(mirrored).point((2,9), C64_COLOURS["c"])
            sheet.paste(mirrored, (x+16,row*16))
    return sheet


def overview(fine, c64):
    board = Image.new("RGB", (3044, 2158), GROUND)
    draw = ImageDraw.Draw(board)
    title = ImageFont.load_default(size=32)
    label = ImageFont.load_default(size=21)
    for sheets, top, size, headings in (
        (fine, 0, (192,192), ("N","NE","E","SE","S")),
        (c64, 1720, (96,96), ("N","E","S","W")),
    ):
        w, h = size
        row_labels = ("A","B","FX") if top else ("A","B","FX","W")
        section = "C64" if top else "FINE"
        draw.text((24,top+14), f"QUORUM / {section}", fill="#f4f8ff", font=title)
        draw.text((302,top+24), "A / B  Move     FX  Shoot or work" + ("" if top else "     W  Wreck"),
                  fill="#b7c2d1", font=label)
        for index, (unit, sheet) in enumerate(sheets.items()):
            if top:
                x, y = 44 + index * 500, top + 110
            else:
                x, y = 44 + (index % 3) * 1000, 110 + (index // 3) * 840
            draw.text((x,y-58), unit.upper(), fill="#f4f8ff", font=label)
            for column, heading in enumerate(headings):
                draw.text((x+column*w+w//2,y-9), heading, fill="#b7c2d1", anchor="ms", font=label)
            scaled = sheet.resize((w*len(headings),h*len(row_labels)), NEAREST)
            board.paste(scaled, (x,y), scaled)
            for col in range(len(headings)+1):
                draw.line((x+col*w,y,x+col*w,y+scaled.height), fill="#55515b")
            for row, name in enumerate(row_labels):
                draw.line((x,y+row*h,x+scaled.width,y+row*h), fill="#55515b")
                draw.text((x-8,y+row*h+h//2), name, fill="#b7c2d1", anchor="rm", font=label)
            draw.line((x,y+scaled.height,x+scaled.width,y+scaled.height), fill="#55515b")
    return board


def main():
    sheets = []
    for mode, build in (("fine", fine_sheet), ("c64", c64_sheet)):
        folder = HERE / mode / "units"
        folder.mkdir(parents=True, exist_ok=True)
        sprites = {unit: build(unit) for unit in UNITS}
        for unit, sheet in sprites.items():
            sheet.save(folder / (unit + ".png"))
        sheets.append(sprites)
    overview(*sheets).save(HERE / "units-look.png")


if __name__ == "__main__":
    main()
