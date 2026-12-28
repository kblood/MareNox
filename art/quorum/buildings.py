"""Rebuild the Quorum's buildings, contact sheet and construction loop."""
import json
import math
import random
import tomllib
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont


LANE = Path(__file__).resolve().parent
ROOT = LANE.parent.parent
FINE = json.loads((ROOT / "art/palette.json").read_text())["colours"]
C64 = dict(black="#000000", grey="#b2b2b2", cyan="#78cbc6", white="#ffffff")
GROUND = FINE["dust2"]
STAGES = ("Seed", "Frame", "Opening", "Closing seams", "Online", "Pulse", "Damaged", "Rubble")
# Fractions of the final spread. The light stays at the same origin throughout.
SPREAD = (.43, .62, .79, .93, 1, 1, 1, 1)


class Tile:
    def __init__(self, size, stage, c64=False):
        self.image = Image.new("RGBA", size)
        self.draw = ImageDraw.Draw(self.image)
        self.x, self.y = (v // 2 for v in size)
        self.stage = stage
        self.spread = SPREAD[stage]
        self.c64 = c64

    def point(self, x, y):
        return (self.x + round(x * self.spread), self.y + round(y * self.spread))

    def colour(self, name):
        return (C64 if self.c64 else FINE)[name]

    def poly(self, name, *points):
        self.draw.polygon([self.point(*p) for p in points], self.colour(name))

    def line(self, name, *points):
        self.draw.line([self.point(*p) for p in points], self.colour(name))

    def oval(self, name, x, y, rx, ry):
        self.draw.ellipse([self.point(x-rx, y-ry), self.point(x+rx, y+ry)], self.colour(name))

    def lamp(self, x, y, phase=0):
        if self.c64:
            px, py = self.point(x, y)
            # Only the memory cell above and left of the seed is wired in white.
            white = (px // 4, py // 8) == ((self.x-1) // 4, (self.y-1) // 8)
            colour = "white" if white else "cyan"
        else:
            colour = "white" if (self.stage + phase) % 3 == 2 or (x, y) == (0, 0) else "cyan2"
        self.line(colour, (x, y), (x, y))


def crystal(t, root, tip, breadth, phase=0, solar=False):
    """A split crystalline plate, growing lengthwise along a single vein."""
    x, y = root
    dx, dy = tip[0] - x, tip[1] - y
    length = math.hypot(dx, dy)
    nx, ny = -dy / length, dx / length
    width = breadth * (.54, .58, .77, .92, 1, 1, 1, 1)[t.stage]

    def at(f, side=0):
        return x + dx*f + nx*side, y + dy*f + ny*side

    left, right = at(.49, width), at(.49, -width)
    lit, shade = sorted((left, right), key=lambda p: p[0] + p[1])
    seam = at(.55)
    t.poly("ink", at(0), left, at(.79, width*.76), tip, at(.79, -width*.76), right)
    t.poly("cyan0" if solar else "steel0", at(.12), lit, tip, seam)
    t.poly("night", at(.12), seam, tip, shade)
    t.line("cyan1" if solar else "steel1", at(.15), lit, at(.85, width*.17 if lit == left else -width*.17))
    t.line("cyan1", at(.19), tip)
    if t.stage >= 2:
        t.line("cyan2", at(.32), at(.75 if t.stage == 2 else .91))
        t.line("team0", at(.43, -width*.43), at(.69, -width*.43))
    if t.stage >= 3:
        t.line("team1", at(.47, -width*.57), at(.67, -width*.57))
        if solar:
            for f in (.35, .50, .65):
                t.line("cyan1", at(f, width*.59), at(f+.085, width*.17))
                t.line("steel0", at(f+.085, -width*.17), at(f, -width*.57))
        t.lamp(*at(.80), phase)


def fine_seed(t):
    t.poly("ink", (-6, -1), (-2, -5), (3, -5), (6, 0), (3, 5), (-3, 5))
    t.poly("steel0", (-5, -1), (-2, -4), (3, -4), (4, -2), (0, 3))
    t.poly("team0", (-4, 0), (0, 4), (4, 1), (2, -2), (-2, -2))
    t.poly("team1", (-3, 0), (0, 3), (3, 0), (0, -2))
    t.poly("team2", (-2, 0), (0, 2), (2, 0), (0, -2))
    t.line("team3", (-1, 0), (0, -1))
    t.lamp(0, 0)


def fine_core(t):
    flare = (.52, .69, .88, .97, 1, 1, 1, 1)[t.stage]
    for i, tip in enumerate([(-2,-14), (-19,-8), (-19,8), (2,14), (19,8), (19,-8)]):
        x, y = tip
        if t.stage < 3:
            x, y = x*flare + y*(1-flare)*.36, y*flare - x*(1-flare)*.36
        t.line("ink", (0,0), (x*.68, y*.91), (x, y*.91))
        crystal(t, (x*.10, y*.08), (x,y), 4.7, i)
        if t.stage >= 2:
            start = (x*.37, y*.40)
            end = (x*.76 + y*.19, y*.72 - x*.14)
            t.line("night", start, end)
            t.lamp(*end, i+1)
    fine_seed(t)
    if t.stage in (4, 5):
        for i, (x, y) in enumerate([(-4,-2), (-4,2), (4,2), (4,-2)]):
            t.line("team3" if i % 2 == t.stage % 2 else "team1", (x,y), (x,y+1))


def fine_mast(t):
    for x, y in [(-6,4), (0,-4), (6,4)]:
        crystal(t, (0,1), (x,y), 1.65)
    # Broken rings describe the signal hardware in plan view.
    for rx, ry, threshold in [(5,3,0), (7,5,2)]:
        if t.stage >= threshold:
            t.line("ink", (-rx,0), (-rx+1,-ry+1), (0,-ry), (rx-1,-ry+1), (rx,0))
            t.line("steel1", (-rx,0), (-rx+1,-ry+1), (-2,-ry))
            t.line("cyan1", (-rx,2), (-rx+2,ry), (rx-2,ry), (rx,2))
            t.lamp(rx-1 if t.stage != 5 else -rx+1, 3)
            if t.stage == 5:
                t.line("cyan2", (-rx+1,-1), (-rx+2,-ry+1))
    t.poly("ink", (-2,4), (0,-7), (2,4), (0,6))
    t.poly("cyan0", (-1,3), (0,-7), (1,3), (0,5))
    t.line("cyan2", (0,-7), (0,1))
    t.line("team2", (-1,3), (0,4))
    t.lamp(0, -4)


def fine_petals(t):
    for i, (x,y) in enumerate([(-14,-10),(14,-10),(-13,10),(13,10)]):
        # The panel hinges swing out toward the corners as they mature.
        fold = (4, 3, 2, 1, 0, 0, 0, 0)[t.stage]
        crystal(t, (math.copysign(2,x), 0), (x-math.copysign(fold,x), y), 5, i, solar=True)
        if t.stage == 5:
            t.line("white", (x*.57,y*.64), (x*.70,y*.68))
    crystal(t, (0,0), (0,-13), 1.7)
    crystal(t, (0,0), (0,13), 1.7)
    fine_seed(t)


def fine_hive(t):
    t.poly("ink", (-13,-5), (-8,-12), (8,-12), (13,-5), (13,5), (8,12), (-8,12), (-13,5))
    for i, (x,y) in enumerate([(-6,-6),(6,-6),(-6,6),(6,6)]):
        t.poly("night", (x-7,y), (x-4,y-5), (x+2,y-6), (x+6,y-2),
               (x+6,y+3), (x+2,y+6), (x-4,y+5))
        t.poly("steel0", (x-6,y), (x-4,y-5), (x+2,y-5), (x+5,y-2), (x+1,y+1))
        if t.stage >= 1 or i in (0, 3):
            t.poly("ink", (x-4,y), (x-2,y-3), (x+2,y-3), (x+4,y), (x+1,y+3), (x-2,y+3))
        if t.stage >= 1:
            t.line("cyan2", (x-4,y), (x-2,y-3), (x+1,y-3))
        if t.stage >= 2:
            t.line("team1", (x-1,y+3), (x+2,y+3))
        if t.stage >= 3 and (i % 3 == 0 or i == t.stage % 2):
            t.poly("cyan0", (x-2,y), (x,y-1), (x+2,y), (x,y+2))
            t.lamp(x, y, i)
    for x in (-1, 1):
        t.line("steel1", (x,-12), (0,-9), (0,9), (x,12))
    fine_seed(t)


def fine_foundry(t):
    # In plan view the central channel opens into clear ground on the east side.
    if t.stage <= 1:
        for s in (-1, 1):
            crystal(t, (-8,0), (17,s*(3+3*t.stage)), 3.4)
            t.line("steel0", (-15,0), (-8,s*4), (7,s*3), (17,s*(3+3*t.stage)))
        fine_seed(t)
        return
    t.poly("ink", (-21,0), (-15,-10), (6,-9), (21,-12), (18,-6), (11,-4),
           (-3,-3), (-7,0), (-3,3), (11,4), (18,6), (21,12), (6,9), (-15,10))
    for sign in (-1, 1):
        crystal(t, (-16,sign*4), (21,sign*12), 4, sign)
        t.poly("steel0" if sign == -1 else "night", (-18,sign*2), (-8,sign*3),
               (9,sign*5), (19,sign*7), (13,sign*8), (-12,sign*7))
        t.line("cyan1", (-15,sign*2), (-7,sign*3), (9,sign*5), (18,sign*7))
        if t.stage >= 2:
            for i, x in enumerate((-5, 0, 5, 10, 15)):
                y = sign*(4+i*.58)
                t.line("team0", (x-1,y), (x+1,y+sign))
                if i < t.stage or t.stage >= 4:
                    t.line("team2" if (i+t.stage) % 3 == 0 else "team1",
                           (x,y+sign), (x+1,y+2*sign))
                    t.lamp(x, y, i)
    crystal(t, (-1,0), (-21,0), 3.4)
    fine_seed(t)


def fine_lattice(t):
    reach = (5, 8, 11, 12, 12, 12, 12, 12)[t.stage]
    lanes = (0,) if t.stage == 0 else (-9, 0, 9)
    for a in lanes:
        t.line("ink", (-reach,a+1), (reach,a+1))
        t.line("ink", (a+1,-reach), (a+1,reach))
        t.line("cyan0", (-reach,a), (reach,a))
        t.line("steel0", (a,-reach), (a,reach))
    for i, (x,y) in enumerate((x,y) for y in (-9,0,9) for x in (-9,0,9) if x or y):
        if t.stage == 0 and x and y:
            continue
        t.poly("ink", (x-4,y), (x,y-5), (x+4,y), (x,y+4))
        t.poly("cyan0", (x-3,y), (x,y-4), (x+3,y), (x,y+3))
        t.poly("cyan1" if t.stage >= 2 else "steel0", (x-3,y), (x,y-4), (x,y+2))
        t.line("team1", (x+1,y), (x+2,y))
        if t.stage >= 2 or i % 2 == 0:
            t.lamp(x, y-1, i)
    fine_seed(t)


def fine_thorn(t):
    for tip in [(-7,4),(1,7),(6,2)]:
        crystal(t, (0,2), tip, 1.75)
    crystal(t, (-4,5), (6,-7), 3.25)
    t.poly("cyan0", (-5,3), (-3,1), (-1,5), (-4,6))
    t.line("team2", (-5,3), (-3,4), (-2,5))
    if t.stage == 5:
        t.line("white", (1,-2), (4,-5))
    t.lamp(0, 0)


def fine_glass(t):
    for tip in [(-13,-10),(13,-10),(13,10),(-13,10)]:
        crystal(t, (0,0), tip, 3)
    if t.stage <= 1:
        # Two separated arcs swing together to carry the glass.
        for sign in (-1, 1):
            t.line("ink", (-10,2*sign), (-8,8*sign), (-3,12*sign),
                   (3,12*sign), (8,8*sign), (10,2*sign))
            t.line("cyan1", (-8,8*sign), (-3,11*sign), (3,11*sign), (8,8*sign))
        fine_seed(t)
        return
    t.oval("ink", 0,0,12,12)
    t.oval("steel1", -1,-1,10,10)
    t.oval("team1", 0,0,10,10)
    t.oval("cyan0", 0,-1,9,9)
    t.oval("cyan1", -1,-1,7,7)
    t.oval("cyan0", 1,1,6,6)
    t.oval("cyan1", 1,1,4,4)
    t.line("cyan2", (-7,-2), (-5,-5), (-2,-7), (2,-7))
    if t.stage >= 3:
        glint = -1 if t.stage == 5 else 0
        t.line("white", (-4+glint,-5), (-2+glint,-6), (1+glint,-6))
        t.line("cyan2", (-3,4), (-1,6), (3,6), (6,3))
    t.lamp(0, 0)


FINE_BUILDINGS = (fine_core, fine_mast, fine_petals, fine_hive, fine_foundry,
                  fine_lattice, fine_thorn, fine_glass)


def c64_plate(t, heel, lit, tip, shade, ridge):
    # Each coordinate is a multicolour dot, twice as wide as it is high.
    t.poly("black", heel, lit, tip, shade)
    t.poly("grey", heel, lit, tip, ridge)
    if t.stage == 0:
        t.line("black", lit, tip)
    else:
        t.line("black", heel, tip)
        t.lamp(*ridge)
        if t.stage >= 3:
            t.lamp(*tip)


def c64_seed(t):
    t.poly("black", (-3,0), (-1,-4), (1,-4), (3,0), (1,4), (-1,4))
    t.poly("grey", (-2,0), (0,-3), (2,0), (0,2))
    t.lamp(-1,-1)
    t.lamp(0,0)


def c64_core(t):
    c64_plate(t, (0,0), (-3,-8), (0,-14), (3,-8), (-1,-8))
    c64_plate(t, (-1,-1), (-7,-10), (-11,-8), (-7,-2), (-6,-6))
    c64_plate(t, (-1,1), (-7,2), (-11,8), (-7,10), (-6,5))
    c64_plate(t, (0,0), (-3,8), (0,14), (3,8), (-1,7))
    c64_plate(t, (1,1), (6,2), (11,8), (7,10), (6,5))
    c64_plate(t, (1,-1), (7,-10), (11,-8), (7,-2), (6,-6))
    c64_seed(t)
    if t.stage >= 3:
        s = 1 if t.stage == 5 else -1
        t.line("grey", (0,8*s), (0,11*s))
        t.lamp(0,10*s)


def c64_mast(t):
    t.poly("black", (-3,0), (0,-7), (3,0), (2,6), (-2,6))
    t.line("grey", (-3,0), (-2,-3), (2,-3), (3,0))
    t.line("grey", (-3,2), (-2,5), (2,5), (3,2))
    if t.stage >= 2:
        t.line("grey", (-2,1), (2,1))
    t.line("black", (0,-7), (0,5))
    t.lamp(0,-6)
    t.lamp(0,-3)
    t.lamp((1 if t.stage == 5 else -1),4)
    if t.stage == 5:
        t.lamp(-2,1)


def c64_petals(t):
    for sign in (-1,1):
        x = sign
        c64_plate(t, (x,0), (4*x,-13), (7*x,-10), (6*x,-3), (4*x,-7))
        c64_plate(t, (x,0), (6*x,1), (7*x,12), (4*x,13), (4*x,6))
        if t.stage >= 2:
            for y in (-10,-7,4,8):
                t.line("grey", (3*x,y), (5*x,y+1))
            t.lamp(4*x, 10 if (t.stage+x) % 4 == 2 else -8)
            if t.stage == 5:
                t.lamp(5*x, 9 if x > 0 else -9)
    t.line("grey", (0,-11), (0,11))
    c64_seed(t)


def c64_hive(t):
    t.poly("black", (-7,-5), (-5,-11), (5,-11), (7,-5), (7,5), (5,11), (-5,11), (-7,5))
    for i, (x,y) in enumerate([(-3,-5),(3,-5),(-3,5),(3,5)]):
        t.poly("grey", (x-3,y), (x-2,y-4), (x+1,y-5), (x+3,y-1),
               (x+3,y+1), (x+1,y+4), (x-2,y+4))
        if t.stage >= 1 or i in (0, 3):
            t.poly("black", (x-2,y), (x-1,y-2), (x+1,y-2), (x+2,y),
                   (x+1,y+2), (x-1,y+2))
        if t.stage >= 1:
            t.lamp(x-2,y-2)
        if t.stage >= 3 and (i == t.stage % 2 or i == 3):
            t.lamp(x,y)
    t.lamp(-1,-1)


def c64_foundry(t):
    if t.stage <= 1:
        for s in (-1, 1):
            c64_plate(t, (-5,0), (-3,3*s), (9,(3+3*t.stage)*s),
                      (3,1*s), (3,3*s))
        c64_seed(t)
        return
    t.poly("black", (-11,0), (-7,-10), (3,-8), (11,-11), (10,-5),
           (5,-3), (-3,-2), (-5,0), (-3,2), (5,3), (10,5), (11,11),
           (3,8), (-7,10))
    for s in (-1,1):
        t.poly("grey", (-8,2*s), (-5,6*s), (3,5*s), (10,9*s),
               (11,11*s), (2,7*s), (-6,8*s))
        if t.stage >= 1:
            t.line("grey", (-6,2*s), (-3,3*s), (3,4*s), (9,6*s))
        if t.stage >= 2:
            for x in (-5,-1,3,7):
                t.lamp(x, s*(3 + (x+5)//4))
        if t.stage >= 3:
            t.lamp(10, (7 if t.stage == 5 else 9)*s)
    c64_seed(t)


def c64_lattice(t):
    for x in (-5,0,5):
        t.line("black", (x,-12), (x,12))
    for y in (-10,0,10):
        t.line("grey", (-6,y), (6,y))
        for x in (-5,0,5):
            if t.stage == 0 and x and y:
                continue
            t.poly("black", (x-2,y), (x,y-3), (x+2,y), (x,y+3))
            t.poly("grey", (x-1,y), (x,y-2), (x,y+2))
            if t.stage >= 2:
                t.lamp(x,y+int(t.stage == 5))
    c64_seed(t)


def c64_thorn(t):
    t.poly("black", (-3,3), (0,-1), (3,-7), (2,0), (3,4), (0,7))
    t.poly("grey", (-2,3), (3,-7), (0,1), (-1,5))
    t.line("grey", (-1,5), (0,6), (2,4 if t.stage == 5 else 3))
    t.lamp(0,0)
    t.lamp(2,-5)
    if t.stage == 5:
        t.lamp(1,-2)


def c64_glass(t):
    for x in (-1,1):
        t.poly("black", (0,-3), (7*x,-10), (6*x,-4), (7*x,10), (0,5))
    t.oval("black", 0,0,6,12)
    if t.stage <= 1:
        t.line("grey", (-5,-3), (-3,-9), (0,-11), (3,-9), (5,-3))
        t.line("grey", (-5,3), (-3,9), (0,11), (3,9), (5,3))
        if t.stage == 1:
            t.lamp(-4,-6)
            t.lamp(4,6)
        c64_seed(t)
    else:
        t.oval("grey", 0,0,5,10)
        t.oval("black", 1,1,3,7)
        t.oval("grey", 1,1,2,4)
        t.line("black", (-4,0), (-3,-5), (-1,-8), (1,-8))
        for x,y in [(-3,-4),(-2,-6),(-1,-7),(0,-7),(1,-7),(2,6),(3,4)]:
            t.lamp(x,y)
        t.lamp(1, -1 if t.stage == 5 else 1)


C64_BUILDINGS = (c64_core, c64_mast, c64_petals, c64_hive, c64_foundry,
                 c64_lattice, c64_thorn, c64_glass)


def roots(t):
    """The compact substrate freezes around the seed before the plates unfold."""
    w, h = t.x, t.y
    spread = t.spread
    t.spread = .92
    dark, face = ("black", "grey") if t.c64 else ("ink", "night")
    t.poly(dark, (-w*.57,0), (-w*.36,-h*.23), (-w*.11,-h*.43),
           (w*.37,-h*.31), (w*.55,-h*.06), (w*.40,h*.23),
           (w*.02,h*.43), (-w*.36,h*.30))
    t.poly(face, (-w*.48,-h*.02), (-w*.12,-h*.35), (w*.19,-h*.26), (0,h*.11))
    t.poly(face, (w*.09,h*.16), (w*.48,-h*.06), (w*.32,h*.21), (0,h*.36))
    edge = "grey" if t.c64 else "steel0"
    t.line(edge, (-w*.48,0), (-w*.32,-h*.17), (-w*.12,-h*.35))
    if t.stage == 0:
        t.lamp(0,0)
    t.spread = spread


def damage(t):
    w, h = t.x, t.y
    clear = (0,0,0,0)
    crack = [(w*.82,-h*.81), (w*.86,-h*.22), (w*.45,-h*.27),
             (w*.58,h*.02), (w*.26,-h*.10), (w*.19,-h*.28), (w*.32,-h*.47)]
    t.draw.polygon([t.point(*p) for p in crack], clear)
    t.line("black" if t.c64 else "ink", (w*.35,-h*.50), (w*.16,-h*.43),
           (w*.24,-h*.25), (w*.10,-h*.15), (w*.08,h*.08))
    for x,y,rx,ry in [(w*.38,-h*.30,w*.07,h*.08),
                       (w*.47,-h*.52,w*.10,h*.10),
                       (w*.36,-h*.72,w*.13,h*.11)]:
        t.oval("black" if t.c64 else "dust1", x,y,rx,ry)
        t.oval("grey" if t.c64 else "dust3", x-rx*.32,y-ry*.37,rx*.57,ry*.45)
    t.lamp(w*.14,-h*.25)


DEBRIS = (
    # Core, mast, solar petals, hive, foundry, lattice, thorn, lens.
    [(-.47,-.35,.32,.20), (.02,-.52,.23,.22), (.49,.19,.32,.25), (0,.39,.39,.30)],
    [(-.35,.26,.38,.28), (.31,.35,.29,.26), (0,-.17,.23,.58)],
    [(-.42,-.45,.31,.29), (.34,-.24,.35,.29), (-.34,.40,.31,.22), (.45,.46,.28,.24)],
    [(-.43,-.29,.35,.32), (.31,-.36,.40,.25), (.43,.37,.31,.31), (-.15,.42,.48,.30)],
    [(-.43,-.16,.45,.36), (.27,-.44,.36,.25), (.55,.32,.36,.23), (-.12,.34,.45,.20)],
    [(-.46,-.36,.24,.31), (.10,-.13,.42,.33), (.44,.32,.25,.30), (-.42,.39,.32,.21)],
    [(-.31,.28,.44,.29), (.27,-.07,.26,.55), (.44,-.58,.23,.24)],
    [(-.40,-.24,.36,.33), (0,.37,.42,.28), (.52,-.30,.30,.32), (.25,-.53,.39,.22)],
)


def rubble(t, seed):
    source = t.image.copy()
    t.image.paste((0,0,0,0), (0,0,*t.image.size))
    rng = random.Random(seed)
    dark, light = ("black", "grey") if t.c64 else ("ink", "steel0")
    for dx,dy,sx,sy in DEBRIS[seed]:
        x,y = dx*t.x, dy*t.y
        rx,ry = sx*t.x, sy*t.y
        t.poly(dark, (x-rx,y), (x-rx*.4,y-ry), (x+rx*.2,y-ry*.55),
               (x+rx,y+ry*.3), (x+rx*.3,y+ry), (x-rx*.7,y+ry*.7))
        t.poly(light, (x-rx*.76,y), (x-rx*.36,y-ry*.65), (x+rx*.76,y+ry*.3),
               (x-rx*.17,y+ry*.39))
        if not t.c64:
            t.line("night", (x-rx*.36,y-ry*.65), (x-rx*.12,y), (x-rx*.17,y+ry*.39))
            t.line("team0", (x-rx*.6,y+ry*.56), (x-rx*.1,y+ry*.53))
    for _ in range(10):
        x,y = rng.randrange(t.image.width), rng.randrange(t.image.height)
        if source.getpixel((x,y))[3] and t.image.getpixel((x,y))[3]:
            t.draw.point((x,y), t.colour(light))
    t.lamp(-1,1)


def build(building, size, c64, seed):
    # Fine is drawn on the 16-dot legacy grid, with each mark a solid 2 x 2.
    w,h = size[0]*(8 if c64 else 16), size[1]*16
    frames = []
    for stage in range(len(STAGES)):
        t = Tile((w,h), stage, c64)
        if stage <= 1:
            roots(t)
        building(t)
        if stage == 6:
            damage(t)
        if stage == 7:
            rubble(t, seed)
        frames.append(t.image if c64 else t.image.resize((w*2,h*2), Image.Resampling.NEAREST))
    return frames


def save_strip(frames, path):
    w,h = frames[0].size
    sheet = Image.new("RGBA", (w*len(frames),h))
    for i, frame in enumerate(frames):
        sheet.paste(frame, (i*w,0))
    path.parent.mkdir(parents=True, exist_ok=True)
    sheet.save(path, optimize=True)


def paste_preview(canvas, frame, x, y, scale, c64=False):
    w,h = frame.size
    enlarged = frame.resize((w*scale*(2 if c64 else 1),h*scale), Image.Resampling.NEAREST)
    canvas.paste(enlarged, (x,y), enlarged)


def save_overview(sets):
    scale = 6
    margin, gutter, name_width = 28, 16, 158
    cell_width = 96*scale + gutter
    width = name_width + 8*cell_width + margin
    height = margin + sum(68 + sum(frames[0].height*scale + gutter for frames in rows.values())
                          for rows in sets.values())
    overview = Image.new("RGB", (width,height), GROUND)
    draw = ImageDraw.Draw(overview)
    label = ImageFont.load_default(size=24)
    title = ImageFont.load_default(size=36)
    y = margin
    for variant,rows in sets.items():
        draw.text((margin,y), variant.upper(), FINE["cyan2"], font=title)
        for i, stage in enumerate(STAGES):
            draw.text((name_width+i*cell_width+gutter,y+8), stage, FINE["white"], font=label)
        y += 68
        for name,frames in rows.items():
            height = frames[0].height*scale
            draw.text((margin,y+height//2-14), name.title(), FINE["white"], font=label)
            for i, frame in enumerate(frames):
                w = frame.width*scale*(2 if variant == "c64" else 1)
                x = name_width + i*cell_width + (cell_width-w)//2
                paste_preview(overview, frame, x, y, scale, variant == "c64")
            y += height + gutter
    overview.save(LANE / "buildings-look.png", optimize=True)


def save_loop(sets):
    frames = []
    font = ImageFont.load_default(size=15)
    for stage in range(5):
        canvas = Image.new("RGB", (644,342), GROUND)
        draw = ImageDraw.Draw(canvas)
        draw.text((16,12), STAGES[stage], FINE["cyan2"], font=font)
        for x,name in [(16,"core"), (336,"foundry")]:
            draw.text((x,37), name.title(), FINE["white"], font=font)
            paste_preview(canvas, sets["fine"][name][stage], x, 58, 3)
            paste_preview(canvas, sets["c64"][name][stage], x+72, 262, 2, c64=True)
        frames.append(canvas)
    frames[0].save(LANE / "building.gif", save_all=True, append_images=frames[1:],
                   duration=[380,320,320,320,1100], loop=0)


def main():
    roster = tomllib.loads((ROOT / "rules/roster.toml").read_text(encoding="utf-8"))
    sets = {"fine": {}, "c64": {}}
    for seed, (fine,low) in enumerate(zip(FINE_BUILDINGS, C64_BUILDINGS, strict=True)):
        name = fine.__name__.removeprefix("fine_")
        for variant, building in (("fine",fine), ("c64",low)):
            frames = build(building, roster["buildings"][name]["size"], variant == "c64", seed)
            sets[variant][name] = frames
            save_strip(frames, LANE / variant / "buildings" / f"{name}.png")
    save_overview(sets)
    save_loop(sets)


if __name__ == "__main__":
    main()
