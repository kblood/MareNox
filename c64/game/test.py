"""Plays the cartridge on the small C64 of c64/test/m64.py, by joystick, mouse and keys: python c64/game/test.py [part ...]
Without names all parts, up to eight at a time. Pictures go to built/shots."""
import ctypes
import os
import re
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "test"))
from m64 import M64, PICTURE, library  # noqa: E402

OUT = HERE / "built"
SHOTS = OUT / "shots"
UP, DOWN, LEFT, RIGHT, FIRE = 1, 2, 4, 8, 16
NONE = 0xFF
NOX_DRAW = 0xFE                          # core/nox.h: both sides lost their last building in one tick
NOX_B_HAMMER = 23                      # core/tables.h
NOX_B_LATTICE = 5                      # core/tables.h
DO_BUILD, DO_MAKE = 1, 2               # c64/game/hand.c: what a menu place does


class Player:
    """A hand at the joystick. x 0 to 159, y 0 to 199, as the program counts them."""

    def __init__(self, flash=None, side=0xFF, war=0xFF):
        sym = {n: int(a, 16) for a, n in (li.split()[:2] for li in (OUT / "marenox.sym").open())}
        self.m = M64(OUT / "marenox.crt", sym, flash=flash)
        for a in range(GUARD, GUARD + 16):      # the stack's floor (build.py): nothing writes here
            self.m.ram[a] = 0xA5
        PLAYERS.append(self)
        for i, b in enumerate((0x4E, 0x4F, 0x58, 0xA7, 1, *[NONE] * 4, side, war, NONE)):   # wish.h
            self.m.ram[0x334 + i] = b
        self.until(3)
        self.m.frames(25)

    def until(self, stage, pictures=400):
        """Until the game (3) or the film player (9) is there."""
        for _ in range(pictures):
            self.m.frames(1)
            if self.m.ram[0x340] == stage:
                return
        raise SystemExit(f"stage {stage} never came: {self.m.ram[0x340]}, ${self.m.pc:04x}")

    def begin(self, side):
        """Chooses a side and holds the button through the film."""
        self.menu(side)
        self.until(9)
        self.m.frames(30)
        self.joy(FIRE)
        self.until(3)
        self.joy(0, 8)

    def __getattr__(self, name):
        return getattr(self.m, name)

    def to(self, x, y):
        for _ in range(400):
            hx, hy = self.at("hand_x"), self.at("hand_y")
            b = (LEFT if hx > x + 1 else RIGHT if hx < x - 1 else 0) | (UP if hy > y + 2 else DOWN if hy < y - 2 else 0)
            if not b:
                break
            self.joy(b, 1)
        self.joy(0, 1)

    def press(self, x, y):
        self.to(x, y)
        self.joy(FIRE, 3)
        self.joy(0, 8)

    def menu(self, i):
        self.press(40 + 40 * (i % 3) + 4, 180 + 8 * (i // 3))

    def tile(self, tx, ty):               # a tile of the map in the window, as a place for the pointer
        return (2 * tx - self.at("vx")) * 4 + 4, (2 * ty - self.at("vy")) * 8 + 8

    def press_tile(self, tx, ty):
        self.press(*self.tile(tx, ty))

    def wait(self, cond, seconds):
        for _ in range(int(seconds * 5)):
            if cond():
                return True
            self.m.frames(10)
        return False

    def text(self, row, col=9, n=31):
        s = [self.ram[0xC400 + 800 + 40 * row + col + i] for i in range(n)]
        return "".join(GLYPHS[c] if c < len(GLYPHS) else "?" for c in s).rstrip()

    def blds(self, side=0):
        n = 24
        return {i: self.at("b_kind", i) for i in range(side * n, side * n + n) if self.at("b_kind", i) != NONE}

    def units(self, side=0):
        n = 40
        return {i: self.at("u_kind", i) for i in range(side * n, side * n + n) if self.at("u_kind", i) != NONE}

    def snap(self, name):
        SHOTS.mkdir(parents=True, exist_ok=True)
        self.m.shot(SHOTS / f"{name}.png")


sys.path.insert(0, str(HERE.parents[1] / "tools"))
from scene import GLYPH_ORDER as GLYPHS  # noqa: E402

FAULTS = []
PLAYERS = []
GUARD = 0xC330                        # 16 bytes just under the C stack's floor, $C340 (build.py: STACK_BYTES 192)
sys.stdout.reconfigure(encoding="utf-8")


def check(ok, what):
    print(("ok   " if ok else "FAIL ") + what)
    if not ok:
        FAULTS.append(what)


def pace(p, seconds, what):
    """Ticks a second and where the cycles went."""
    p.m.profile()
    t0, c0 = p.word("g_tick"), p.cycles
    p.m.frames(int(50 * seconds))
    t = (p.word("g_tick") - t0) & 0xFFFF
    print(f"     {what}: {t / seconds:.1f} ticks a second of 10; " + ", ".join(
        f"{n} {100 * c / (p.cycles - c0):.0f}%" for n, c in p.m.profile(9)))
    return t / seconds


def start(side):
    """A war without a task."""
    p = Player()
    p.menu(4)
    p.menu(side)
    p.m.frames(100)
    return p


def part_demo():
    p = Player()
    p.snap("demo-0")
    pace(p, 10, "demo")
    seen = set()
    for _ in range(50):
        p.m.frames(50)
        seen.add((p.at("vx"), p.at("vy")))
    check(len(seen) > 5, f"left alone the window goes round by itself ({len(seen)} places, {min(seen)} to {max(seen)})")
    p.joy(0, 1)
    p.snap("demo-1")
    pace(p, 5, "demo after a minute")
    check(p.late == 0, "no colour is written while its line is shown")

def build(p, item, spots, seconds=90):
    """Chooses a place of the menu, then tries tiles until one is taken; waits until it stands. The slot, or None."""
    for _ in range(3):
        p.menu(item)
        if p.at("placing") != NONE:
            break
        p.m.frames(250)                   # no sand yet
    else:
        return None
    kind, had = p.at("placing"), p.blds()
    for tx, ty in spots:
        p.press_tile(tx, ty)
        new = [b for b in p.blds() if b not in had]
        if new:
            ok = p.wait(lambda: not p.at("b_left", new[0]), seconds)
            print(f"     building {kind} at {tx},{ty}: slot {new[0]}, {'stands' if ok else 'never ready'}")
            return new[0] if ok else None
    return None


NEAR = [(6, 3), (3, 6), (6, 6), (9, 3), (9, 6), (3, 8), (6, 8), (1, 6), (7, 1), (9, 1), (4, 8), (8, 4), (8, 8), (1, 8)]


def part_play():
    p = start(0)
    check(p.at("demo") == 0, "a press on a side starts a war")
    p.snap("play-0")
    print("     menu:", p.text(1), "|", p.text(2), "|", p.text(3), "|", p.text(4))
    solar = build(p, 1, NEAR)
    check(solar is not None, "a solar field is built")
    p.snap("play-1")
    hive = build(p, 2, NEAR)
    check(hive is not None, "a hive is built")
    if hive is None:
        return
    p.snap("play-2")
    p.press_tile(p.at("b_x", hive), p.at("b_y", hive))
    check(p.at("bld_now") == hive, "a press on a building chooses it")
    print("     menu:", p.text(1), "|", p.text(2), "|", p.text(3), "|", p.text(4))
    had = p.units()
    for i in (1, 1, 1):
        p.menu(i)
    p.menu(1)                              # a fourth: the queue holds three, and says that it is full
    m = p.text(1, 9, 15)
    check(m in ("Køen er optaget", "Queue busy"), f"a fourth unit is refused by the queue, not the sand ('{m}')")
    check(p.wait(lambda: len(p.units()) >= len(had) + 2, 60), "units come out of it")
    p.snap("play-3")
    fast = {u: k for u, k in p.units().items() if u not in had}
    u = min(fast)
    p.press_tile(p.at("u_x", u), p.at("u_y", u))
    check(p.at("sel", u) == 1, "a press on a unit chooses it")
    p.press_tile(12, 5)
    check(p.wait(lambda: abs(p.at("u_x", u) - 12) + abs(p.at("u_y", u) - 5) < 3, 30), "it goes where it is sent")
    p.snap("play-4")
    p.menu(2)
    check(p.at("n_sel") == 0, "let go")
    x, y = p.tile(0, 0)
    p.to(8, 12)
    p.joy(FIRE, 5)
    for _ in range(100):
        p.joy(FIRE | (RIGHT if p.at("hand_x") < 150 else 0) | (DOWN if p.at("hand_y") < 150 else 0), 1)
    p.snap("play-5")
    p.joy(0, 15)
    check(p.at("n_sel") >= 2, f"a drag chooses {p.at('n_sel')} units")
    p.snap("play-6")


def part_refuse():
    """A refusal says why. Short of He3 says so; a full queue says that; the sand is named only when the sand is short."""
    p = start(0)
    lattice = [i for i in range(24) if p.at("item_do", i) == DO_BUILD and p.at("item_arg", i) == NOX_B_LATTICE]
    check(len(lattice) == 1, "the menu offers a lattice")
    if lattice:
        p.menu(lattice[0])
        m = p.text(1, 9, 14)               # the message's words, not what the line holds after them
        print(f"     lattice with no He3: '{m}'")
        check(m in ("For lidt He3", "Too little He3"), f"a lattice short of He3 says so, not the sand ('{m}')")
    p.snap("refuse-he3")


def part_figures():
    """The He3 figure in the top bar has four places: 1000 is not drawn as 100."""
    p = start(0)
    a = p.sym["g_he4"]                     # He3 is kept in quarters
    for v, want in ((4000, "1000"), (4996, "1249"), (396, "99")):
        p.ram[a], p.ram[a + 1] = v & 255, v >> 8
        p.m.frames(10)
        got = p.text(0, 21, 4)
        check(got == want, f"He3 {v // 4} is drawn '{want}' ('{got}')")
        gaps = [c for c in (11, 16, 20, 25, 31) if p.text(0, c, 1)]
        check(not gaps, f"He3 {v // 4}: the top bar has a blank cell between each figure and the next label (cells {gaps} not blank)")
    p.snap("figures-he3")


def part_clock():
    """In a free war the clock has no task to tell: a press on it gives no words."""
    p = start(0)
    p.press(8, 196)
    check(p.at("radio_time") == 0, f"a free war's clock says nothing (radio_time {p.at('radio_time')})")
    check(p.at("g_mission") == 0, "a free war has no task")


def part_words():
    """The menus of the three sides in both languages: no word is cut."""
    for lang in ("da", "en"):
        for side in range(3):
            p = Player()
            if lang == "en":
                p.menu(3)
                p.m.frames(30)
            p.menu(4)
            p.menu(side)
            p.m.frames(100)
            rows = [p.text(r, 9 + 10 * c, 10) for r in (2, 3, 4) for c in range(3)]
            print(f"     {lang}: {', '.join(rows)}")
            check(all(0 < len(w) < 10 for w in rows), f"{lang}, side {side}: nine words with room between them")
            p.snap(f"words-{lang}-{side}")


def part_scroll():
    p = start(1)
    costs = []
    for want, name in ((RIGHT, "right"), (DOWN, "down"), (LEFT, "left"), (UP, "up")):
        t0, n0, late = p.word("g_tick"), 0, p.late
        a = (p.at("vx"), p.at("vy"))
        p.joy(want, 150)
        p.joy(0, 6)
        b = (p.at("vx"), p.at("vy"))
        print(f"     {name}: {a} to {b} in 3 s, {p.word('g_tick') - t0} ticks, {p.late - late} late")
        check(a != b, f"the window moves {name}")
        p.snap("scroll-" + name)
        costs.append(p.late - late)
        check(clean(p), f"the picture is right after {name}")
    check(sum(costs) < 12, f"no colour is written while its line is shown ({sum(costs)})")
    p.press(27, 180)
    print("     small map:", p.at("vx"), p.at("vy"))
    check(p.at("vx") > 20 and p.at("vy") > 20, "a press on the small map moves the window")
    p.snap("scroll-mini")


def clean(p):
    """Every letter of the window shows what lies there: units and buildings where the rules have them, ground elsewhere."""
    vx, vy = p.at("vx"), p.at("vy")
    for r in range(20):
        for c in range(40):
            s, x, y = p.ram[0xC400 + 40 * r + c], vx + c, vy + r
            if s == 56:
                continue                  # not seen yet
            t = (y >> 1) * 32 + (x >> 1)
            want = p.at("tile_base", t) + (x & 1) + 2 * (y & 1)
            if s >= 60:                   # a picture: there must be a building or a unit within a tile
                near = [p.at("m_occ", t + d) for d in (0, -1, 1, -32, 32, -33, -31, 31, 33) if 0 <= t + d < 1024]
                if any(near):
                    continue
            if s != want:
                print(f"     letter {s} at {x},{y} of the map, not {want}")
                return False
    return True


def fight(p, minutes, name):
    """Runs on until somebody has won; the slowest 25 seconds; pictures along the way."""
    worst, i, winner = 99, 0, NONE
    while winner == NONE and i < minutes * 60 // 25:
        t = p.word("g_tick")
        p.m.frames(1250)
        lost = [side for side in (0, 1) if not p.blds(side)]
        winner = lost[0] ^ 1 if lost else 9 if p.word("g_tick") < t else NONE      # 9: the demo has begun again
        r = ((p.word("g_tick") - t) & 0xFFFF) / 25
        if winner == NONE:
            worst = min(worst, r)
        i += 1
        if i % 4 == 0 or winner != NONE:
            p.snap(f"{name}-{i}")
            print(f"     {i * 25} s: units {len(p.units())} and {len(p.units(1))}, buildings {len(p.blds())} and "
                  f"{len(p.blds(1))}, {r:.1f} ticks a second")
    return worst, winner


def part_war():
    """The player does nothing: the computer comes and wins."""
    p = start(2)
    worst, winner = fight(p, 20, "war")
    check(winner != NONE, "the computer wins over somebody who does nothing")
    print("     line:", p.text(1))
    check(worst > 9, f"never under {worst:.1f} ticks a second of 10")
    check(p.late < 30, f"no colour is written while its line is shown ({p.late})")
    p.to(80, 60)
    p.joy(FIRE, 3)
    p.joy(0, 100)
    check(p.at("demo") == 1, "a press after the defeat leads to the choice of a side")


def part_campaign(side=0):
    """The power comes: the intro. Then a side, its first story and war; six victories (what the war wants is put into memory),
    one defeat, and the end."""
    p = Player()
    for i in range(12):
        p.ram[0x334 + i] = 0x55
    p.m.lib.m64_restart()
    p.until(9)
    p.m.frames(400)
    p.snap("campaign-intro")
    p.joy(FIRE, 40)
    p.until(3)
    p.joy(0, 20)
    check(p.at("demo") == 1, "the intro, left by holding the button, leads to the choice of a side")
    p.begin(side)
    for war, wins in ((0, True), (1, False), *((n, True) for n in range(1, 6))):
        p.m.frames(50)
        ok = p.at("demo") == 0 and p.at("g_side") == side and p.at("war") == war and p.at("g_mission") == 1
        task = " ".join(p.text(r) for r in (1, 2, 3, 4))
        p.snap(f"campaign-{side}-{war}")
        if wins:
            t0 = p.word("g_tick")
            p.m.frames(1000)
            rate = (p.word("g_tick") - t0) / 20
            check(rate > 9.5, f"{rate:.1f} ticks a second")
        p.ram[p.sym["g_won"]] = side if wins else p.at("g_side", 1)
        p.m.frames(100)
        words = " ".join(p.text(r) for r in (1, 2, 3, 4))
        p.m.frames(350)
        end = p.text(1)
        p.press(80, 60)
        p.until(9)
        p.m.frames(200)
        if wins:
            p.joy(FIRE, 30)               # the victory's film
            p.joy(0, 150)
        p.snap(f"campaign-{side}-{war}-after")
        check(ok and ("SEJR" if wins else "NEDERLAG") in end.upper() and words != task, f"war {war + 1}: {task} -> {words} -> {end}")
        p.joy(FIRE)
        p.until(3)
        p.joy(0, 20)
    check(p.at("demo") == 1, "after the sixth the end, and the choice of a side again")


def part_draw():
    """Both sides lose their last building in one tick: a draw. In a free war the end page says so (hand.c: T_DRAW, the
    line 'DRAW: nobody holds it.'); the war's end is set as the rules set it (g_won)."""
    p = start(2)
    p.m.frames(100)
    p.ram[p.sym["g_won"]] = NOX_DRAW
    p.m.frames(100)
    end = p.text(1).upper()
    # the Danish line (the page's words are Danish here: 'INGEN HOLDER STEDET.') or the English one
    check(("INGEN HOLDER" in end or "NOBODY" in end), f"a draw in a free war says so on the end page: '{end}'")
    check(not any(w in end for w in ("SEJR", "NEDERLAG", "VICTORY", "DEFEAT")), "and not as a victory or a defeat")
    p.snap("draw")


def part_campaign_mandate():
    part_campaign(1)


def part_campaign_remnant():
    part_campaign(2)


def part_mission():
    """The first mission of the Quorum, played: a hive beside the dark sand, motes, helium; its words and its clock."""
    p = Player()
    p.begin(0)
    p.m.frames(20)
    print("     task:", *(p.text(r) for r in (1, 2, 3, 4)))
    p.snap("mission-0")
    p.press(100, 184)
    items = [p.text(r, 9 + 10 * c, 10) for r in (2, 3, 4) for c in range(3)]
    check("Alle" in items, "a press on the words leads to the menu")
    check(all(not p.text(r, 39, 1) for r in range(1, 5)), "no letter of the words is left behind the menu")
    print("     menu:", ", ".join(items))
    check(len([w for w in items if w]) == 4, "only what the mission allows can be built")
    clock = p.text(4, 0, 8)
    p.m.frames(500)
    print("     clock:", clock, p.text(4, 0, 8))
    check(clock != p.text(4, 0, 8), "the clock goes")
    p.press(8, 196)
    p.m.frames(10)
    p.snap("mission-1")
    check("Alle" not in p.text(2) + p.text(3), "a press on the clock shows the task again")
    p.press(100, 184)
    core = p.at("b_x", 0), p.at("b_y", 0)
    hive = build(p, 1, [(core[0] + dx, core[1] + dy) for dx, dy in ((6, -6), (0, -3), (3, -3), (-3, 0), (4, 0), (-3, -3), (0, 4), (4, -4))])
    check(hive is not None, "a hive is built")
    p.snap("mission-2")
    check(p.wait(lambda: p.word("g_he4") > 40, 90), "its motes bring helium")
    p.snap("mission-3")
    print("     he", p.word("g_he4") / 4, "at", p.word("g_tick") / 10, "s; line:", p.text(1))
    check(p.late < 30, f"no colour is written while its line is shown ({p.late})")


def part_long():
    """Two computers against each other, all the way."""
    p = Player()
    worst, winner = fight(p, 25, "long")
    check(worst > 9, f"never under {worst:.1f} ticks a second of 10")
    check(p.late < 30, f"no colour is written while its line is shown ({p.late})")


def part_rich():
    """Two computers with all the sand they can use. How far the pace falls, and whether the armies grow.

    normal: an ordinary war, each side from its main building. The two must make GROWN units more than they start with. (The same
        wars on the PC, 8 maps and all pairs, 192 of them: the most units at once are 17 to 61, 33 on average.)
    crowd: the same with 18 units a side put down at the start (seed_armies). It says nothing of growth, for such a war is over in
        two minutes; it holds the pace while CROWD units or more are on the map, and that they are there for CROWD_TIMES measures.
    Normal and crowd are held to 8 ticks a second, easy to 7.8; hard is only reported."""
    GROWN, CROWD, CROWD_TIMES = 15, 30, 2
    for level, name, limit in ((1, "normal", 8), (1, "crowd", 8), (0, "easy", 7.8), (2, "hard", None)):
        p, paces, start = rich(level, name)
        worst, most = min(r for r, _ in paces), max(n for _, n in paces)
        text = f"{name}: from {start} units to {most} at most; never under {worst:.1f} ticks a second of 10"
        if limit is None:
            print(f"     {text} (reported, not held)")
        elif name == "normal":
            check(most - start >= GROWN and worst > limit, text)
        elif name == "crowd":
            full = [r for r, n in paces if n >= CROWD]
            check(len(full) >= CROWD_TIMES and worst > limit, f"{text}; {len(full)} measures with {CROWD} units or more")
        else:                                   # easy looks an eighth as often: its armies stay small
            check(worst > limit, text)
        check(p.late < 60, f"{name}: no colour is written while its line is shown ({p.late})")


def rich(level, name):
    """Both computers at one level (0 easy, 1 normal, 2 hard) as nox_level sets it: the armies of the demo. Returns the machine,
    (ticks a second, units on the map) for each ten seconds, and the units at the start."""
    p = Player()
    for s in (0, 1):
        poke(p, "a_level", s, level)
        poke(p, "a_wave", s, 3 if level == 2 else 5)
    if name == "crowd":
        seed_armies(p)
    start = len(p.units()) + len(p.units(1))
    paces = []
    for i in range(90):
        for side in (0, 1):
            for k, v in (("g_sand", 3000), ("g_he4", 2000)):
                a = p.sym[k] + 2 * side
                p.ram[a], p.ram[a + 1] = v & 255, v >> 8
        t = p.word("g_tick")
        p.m.frames(500)
        if p.word("g_tick") < t:
            break
        paces.append(((p.word("g_tick") - t) / 10, len(p.units()) + len(p.units(1))))
        if i % 10 == 9:
            print(f"     {name} {i * 10 + 10} s: {paces[-1][1]} units, {len(p.blds()) + len(p.blds(1))} buildings, {paces[-1][0]:.1f} ticks a second")
            p.snap(f"rich-{name}-{i}")
    return p, paces, start


def poke(p, name, i, v):
    p.m.ram[p.sym[name] + i] = v & 255


def cell_of(x, y):
    return ((y >> 4) << 4) | (x >> 4)


def put_unit(p, u, kind, x, y):
    """A unit of a kind put on a tile by hand: what the rules would have made."""
    for name, v in (("u_kind", kind), ("u_x", x), ("u_y", y), ("u_hp", 50), ("u_mode", 0), ("u_wake", 0), ("u_dark", 0),
                    ("u_load", 0), ("u_tgt", NONE), ("u_kills", 0), ("u_cell", cell_of(x, y))):
        poke(p, name, u, v)
    poke(p, "m_occ", 32 * y + x, u + 1)


def seed_armies(p):
    """Set up the crowded part of a war before measuring pace or saving it."""
    for slot in (0, 1):
        kind = (1, 7, 13)[p.at("g_side", slot)]   # spark, trooper, rider
        base = 24 * slot
        x, y = p.at("b_x", base), p.at("b_y", base)
        tiles = ((tx, ty) for ty in range(max(1, y - 5), min(31, y + 6))
                 for tx in range(max(1, x - 5), min(31, x + 6))
                 if not p.at("m_occ", 32 * ty + tx) and not p.at("m_ground", 32 * ty + tx) & 0x80)
        first = p.at("g_utop", slot)
        count = 18 - len(p.units(slot))
        for u, (tx, ty) in zip(range(first, first + count), tiles):
            put_unit(p, u, kind, tx, ty)
            for name, value in (("u_tx", tx), ("u_ty", ty), ("u_cell", (ty >> 1) * 16 + (tx >> 1)),
                                ("u_job", 0), ("u_home", NONE), ("u_prey", NONE), ("u_way", NONE),
                                ("u_wake", p.at("g_now") + 1 + (u & 7))):
                poke(p, name, u, value)
            poke(p, "c_unit", kind, p.at("c_unit", kind) + 1)
            poke(p, "g_utop", slot, u + 1)
        assert len(p.units(slot)) == 18


def screen_at(p, tx, ty):
    """The letter of a tile's upper left in the window, or None."""
    r, c = 2 * ty - p.at("vy"), 2 * tx - p.at("vx")
    return p.ram[0xC400 + 40 * r + c] if 0 <= r < 20 and 0 <= c < 40 else None


def redraw(p):
    """The window as it is again: a press on the small map draws every letter."""
    vx, vy = p.at("vx"), p.at("vy")
    p.press(10, 165)
    p.press(vx // 2 + 10, 165 + vy // 2)


def part_rules():
    """The rules' new things on the screen and in the hand: under the ground, an enemy's hidden rider, our mines, the tunnel and
    the mine from the joystick. Units are put by hand where the rules would have put them."""
    p = start(2)
    redraw(p)
    t = next(k for k in (8, 9, 10, 11, 12) if p.at("m_occ", 32 * k + k) == 0 and (p.at("m_ground", 32 * k + k) & 7) != 4)   # free, not a boulder
    poke(p, "s_fog", cell_of(t, t), 2)
    poke(p, "m_ground", 32 * t + t, p.at("m_ground", 32 * t + t) | 8)
    redraw(p)
    check(screen_at(p, t, t) == 57, "our own mine is shown on the ground")
    poke(p, "m_ground", 32 * t + t, p.at("m_ground", 32 * t + t) & ~8)
    put_unit(p, 0, 13, 6, 5)
    p.m.frames(20)
    check(p.at("v_on", 0) == 1, "our rider stands on the screen")
    poke(p, "u_mode", 0, 3)
    p.m.frames(20)
    check(p.at("v_on", 0) == 0 and clean(p), "a unit under the ground is not on the screen")
    poke(p, "u_mode", 0, 0)
    poke(p, "s_fog", 0, 2)
    put_unit(p, 40, 13, 9, 9)
    p.m.frames(20)
    check(p.at("v_on", 40) == 1, "an enemy rider in sight is on the screen")
    poke(p, "u_dark", 40, 4)
    p.m.frames(20)
    check(p.at("v_on", 40) == 0 and clean(p), "an enemy's hidden rider is not on the screen")
    poke(p, "u_dark", 40, 0)
    p.m.frames(20)
    check(p.at("v_on", 40) == 1, "the enemy's rider comes back when it moves")
    sh = [i for i in range(9) if p.text(2 + i // 3, 9 + 10 * (i % 3), 10) == "Skakt"]     # the shaft's place in the menu
    shaft = build(p, sh[0], NEAR) if sh else None
    check(shaft is not None, "a shaft of ours is built")
    if shaft is None:
        return
    bx, by = p.at("b_x", shaft), p.at("b_y", shaft)
    put_unit(p, 0, 13, bx, by + 3)
    p.press_tile(bx, by + 3)
    check(p.at("sel", 0) == 1, "a rider is chosen")
    p.press_tile(bx, by)
    check(p.at("u_mode", 0) == 1 and (p.at("u_tx", 0), p.at("u_ty", 0)) == (bx, by), "a press on our shaft sends the rider to its tile: the tunnel order")
    check(p.at("bld_now") == NONE, "the shaft is not chosen by it")
    put_unit(p, 1, 13, bx - 3, by + 3)
    p.press_tile(bx - 3, by + 3)
    p.press_tile(bx - 3, by + 3)
    check(p.at("u_load", 1) == 1 and p.at("m_ground", 32 * (by + 3) + bx - 3) & 8, "the mine from the joystick is laid")
    poke(p, "u_load", 1, 2)
    p.m.frames(20)
    check(11 not in [p.at("item_do", i) for i in range(p.at("n_items"))], "a rider that has laid two mines is not offered Lay mine")


def part_hammer():
    """The Deep Hammer's refusals say why: still charging; not in line with a shaft, and then it stays aimed. The hammer
    is put in by hand, finished, where the rules would have put it."""
    p = start(2)
    redraw(p)
    for k, v in (("g_sand", 3000), ("g_he4", 2000)):
        poke(p, k, 0, v & 255)
        poke(p, k, 1, v >> 8)
    sh = [i for i in range(9) if p.text(2 + i // 3, 9 + 10 * (i % 3), 10) == "Skakt"]
    shaft = build(p, sh[0], NEAR) if sh else None
    check(shaft is not None, "a shaft of ours is built")
    if shaft is None:
        return
    bx, by = p.at("b_x", shaft), p.at("b_y", shaft)
    hm = 2
    for name, v in (("b_kind", NOX_B_HAMMER), ("b_left", 0), ("b_x", bx + 6), ("b_y", by), ("b_hp", 170), ("b_chg", 0)):
        poke(p, name, hm, v)
    for dx in range(2):
        for dy in range(2):
            poke(p, "m_occ", 32 * (by + dy) + bx + 6 + dx, 0x80 | hm)
    redraw(p)
    p.press_tile(bx + 6, by)
    p.menu(0)                              # Fire
    check(p.at("aiming") == hm, "the hammer is aimed")
    p.press_tile(bx + 3, by + 3)           # off the lines of the shaft
    check("Lader endnu" in p.text(1), f"an aim too early says why: '{p.text(1)}'")
    check(p.at("aiming") == NONE, "and the aim is let go")
    poke(p, "b_chg", hm, 150)
    p.menu(0)
    p.press_tile(bx + 3, by + 3)
    check("Ikke på skaktlinjen" in p.text(1), f"a charged hammer off the lines says so: '{p.text(1)}'")
    check(p.at("aiming") == hm, "and it stays aimed")


def part_air():
    """A hopper in the air is drawn one letter higher; when it lands its letters are on the ground again."""
    p = start(2)
    redraw(p)
    x, y = 9, 9
    for dx in range(-2, 4):
        for dy in range(-2, 4):
            poke(p, "s_fog", cell_of(x + dx, y + dy), 2)
    redraw(p)
    put_unit(p, 0, 11, x, y)               # a hopper
    p.m.frames(20)
    row = 2 * y - p.at("vy")
    col = 2 * x - p.at("vx")
    at = lambda r: p.ram[0xC400 + 40 * r + col]
    top = at(row)                          # the hopper's upper left letter on the ground
    check(top != 0 and p.at("v_lift", 0) == 0, "a hopper on the ground is drawn where it stands")
    poke(p, "u_mode", 0, 4)                # takes off: on no tile
    poke(p, "m_occ", 32 * y + x, 0)
    p.m.frames(40)
    check(p.at("v_lift", 0) == 1 and at(row - 1) == top, "a hopper in the air is drawn one letter higher")
    poke(p, "u_mode", 0, 0)                # lands again
    poke(p, "m_occ", 32 * y + x, 1)
    p.m.frames(40)
    check(at(row) == top and at(row - 1) != top and p.at("v_lift", 0) == 0, "and landed it is drawn where it stands, with no letters left above")


LEVELS = ("Let", "Middel", "Svær")     # the menu's words for the computer's level, in Danish (the default language)


def part_levels():
    """The free war's computer: the menu shows its level (easy first). A war begun at each level has it in the core, and its
    slowest 25 seconds stay at 9 ticks a second or more."""
    for want in (0, 1, 2):
        p = Player()
        p.menu(4)                          # a war without a task
        for _ in range(want):
            p.menu(5)                      # the computer's level: easy, normal, hard
        label = p.text(3, 29, 10)
        check(label == LEVELS[want], f"level {want}: the menu shows '{label}'")
        p.menu(0)                          # a side: the war begins
        p.m.frames(100)
        check(p.at("demo") == 0 and p.at("war") >= 6, f"level {want}: a war without a task has begun")
        got = p.at("a_level", 1), p.at("a_wave", 1)
        check(got == (want, 3 if want == 2 else 5), f"level {want}: the core's computer has level and wave {got}")
        worst, winner = fight(p, 20, f"level{want}")
        check(winner != NONE, f"level {want}: the war is won by somebody")
        check(worst > 9, f"level {want}: never under {worst:.1f} ticks a second of 10")


def part_attack():
    """An attack is said in words once; the dot marks the place of the newest attack, and goes 15 s after it."""
    p = start(0)

    def hit(x, y):
        p.ram[p.sym["g_alx"]], p.ram[p.sym["g_aly"]], p.ram[p.sym["g_alarm"]] = x, y, 1

    hit(9, 9)
    p.m.frames(10)
    check("Angreb fra sydøst" in p.text(1) and (p.at("dot_x"), p.at("dot_y")) == (9, 9), f"an attack: {p.text(1)!r}")
    p.m.frames(250)
    hit(9, 3)
    p.m.frames(10)
    check((p.at("dot_x"), p.at("dot_y"), p.at("dot_on")) == (9, 3, 1), "a second attack 5 s later: the dot goes to its place")
    check(p.at("msg_time") == 0, "the words are not said again for the second attack")
    p.m.frames(550)                       # 11 s after the second attack
    check(p.at("dot_on") == 1, "the dot is still there 11 s after the newest attack")
    p.m.frames(250)                       # 16 s after it
    check(p.at("dot_on") == 0, "the dot is gone 15 s after the newest attack")


def text_id(name):
    """The number of a word in the panel's enum (built/pack/gen.h): T_NAME."""
    body = re.search(r"enum \{([^}]*N_TEXTS)\s*\}", (OUT / "pack" / "gen.h").read_text(encoding="utf-8")).group(1)
    return [w.strip() for w in body.split(",")].index(f"T_{name}")


def part_news():
    """The line's news in turn: an attack inside the base says so, and the night's power waits for it (2.5 s at least)."""
    p = start(0)
    cx, cy = p.at("b_x", 0), p.at("b_y", 0)
    p.ram[p.sym["g_alx"]], p.ram[p.sym["g_aly"]], p.ram[p.sym["g_alarm"]] = cx + 1, cy - 2, 1
    p.m.frames(10)
    check("Basen angribes!" in p.text(1), f"an attack within 3 tiles of the core: {p.text(1)!r}")
    p.m.frames(20)
    p.ram[p.sym["news"] + 2] = text_id("NIGHT_POWER")          # the night's power line comes while the attack is said
    p.m.frames(60)                        # 1.8 s after the attack: it is still said for 2.5 s
    check("Basen angribes!" in p.text(1), f"the attack is still said while the power line waits: {p.text(1)!r}")
    p.m.frames(160)
    check("Ingen strøm" in p.text(1), f"the power line comes after the attack: {p.text(1)!r}")
    check("af" in p.text(0, 26, 14), f"the power's figures read used of made: {p.text(0, 26, 14)!r}")


def part_tips():
    """A free war says four things in its first two minutes, for the side that plays; a mission says none of them."""
    want = {0: ("Ødelæg deres bygninger", "Bistaden laver støvfnug", "Solblade giver strøm", "Støberiet laver gnister"),
            1: ("Ødelæg deres bygninger", "Værkstedet: høstere", "Solpaneler giver strøm", "Kasernen: astronauter"),
            2: ("Ødelæg deres bygninger", "Minen laver bor", "Kedler giver strøm", "Hulen laver ryttere")}
    for side, words in want.items():
        p = start(side)
        said = []
        for _ in range(280):
            p.m.frames(25)
            for w in words:
                if w in p.text(1) and w not in said:
                    said.append(w)
        check(said == list(words), f"side {side}: {said}")
        if side == 1:
            p.snap("tips")
    p = Player(side=0, war=0)
    said = set()
    for _ in range(120):
        p.m.frames(25)
        said.add(p.text(1))
    check(not any(w in t for t in said for w in want[0]), "a mission says none")


def frame(p):
    """Sprite 6, the frame round the goal: its middle in dots of the map's window, or None when it is off."""
    x, y, hi, on = (p.m.read(0xD000 + r) for r in (12, 13, 16, 21))
    return (x + 4 * (hi & 0x40), y - 29) if on & 0x40 else None


def part_goal():
    """The task's place has a frame that follows the window and gives way to a drag; the line says what a thing is for."""
    for side, war in ((1, 4), (1, 2)):    # Mandate 5: a place, known from the start; Mandate 3: a unit, once it is seen
        p = Player(side=side, war=war)
        p.m.frames(100)
        check((p.at("g_side"), p.at("war"), p.at("g_mission")) == (side, war, 1), f"war {war + 1} of side {side} has begun")
        if war == 2:
            check(p.at("goal_on") == 0 and frame(p) is None, "no frame while the Eye is unseen")
            check(p.wait(lambda: any(p.at("u_kind", 40 + i) != NONE and p.at("g_tag", t) == 40 + i for i in range(40) for t in range(8)), 270), "the Eye comes")
            fog = p.sym["s_fog"]
            for i in range(256):
                p.ram[fog + i] = 1
            p.m.frames(100)
        check(p.at("goal_on") == 1, "the task has a place")
        gx, gy = p.at("goal_x"), p.at("goal_y")
        for _ in range(100):              # the pointer against the edge moves the window there
            wx, wy = 2 * gx - p.at("vx"), 2 * gy - p.at("vy")
            b = (LEFT if wx < 4 else RIGHT if wx >= 34 else 0) | (UP if wy < 4 else DOWN if wy >= 14 else 0)
            v = p.at("vx"), p.at("vy")
            p.joy(b, 12)
            if not b or (v == (p.at("vx"), p.at("vy")) and p.at("hand_x") in (0, 159) and p.at("hand_y") in (0, 159)):
                break
        p.to(80, 80)
        p.m.frames(40)
        gx, gy = p.at("goal_x"), p.at("goal_y")
        want = (8 * (2 * gx - p.at("vx")) + 8, 8 * (2 * gy - p.at("vy")) + 8)
        got = frame(p)
        check(got is not None and abs(got[0] - want[0]) <= 16 and abs(got[1] - want[1]) <= 16, f"the frame is round it: {got}, wanted {want}")
        p.snap(f"goal-{war}")
        if war == 4:
            p.to(20, 40)
            p.joy(FIRE, 5)
            p.joy(FIRE | RIGHT | DOWN, 12)
            p.joy(FIRE, 4)
            check(p.at("dragging") == 1 and frame(p) != got, "a drag takes the sprite for its corner")
            p.snap("goal-drag")
            p.joy(0, 40)
            check(p.at("dragging") == 0 and frame(p) == got, f"and the frame comes back ({p.at('dragging')}, {frame(p)}, was {got})")
            p.press(27, 180)
            u = next(iter(p.units(0)))
            for _ in range(60):           # to the first unit, by the edge again
                wx, wy = 2 * p.at("u_x", u) - p.at("vx"), 2 * p.at("u_y", u) - p.at("vy")
                b = (LEFT if wx < 2 else RIGHT if wx >= 36 else 0) | (UP if wy < 2 else DOWN if wy >= 17 else 0)
                if not b:
                    break
                p.joy(b, 12)
            p.press_tile(p.at("u_x", u), p.at("u_y", u))
            said = set()
            for _ in range(12):
                p.m.frames(20)
                said.add(p.text(1))
            check(len(said) > 1, f"the line says a unit's numbers and what it is for by turns: {sorted(said)}")
            p.snap("goal-line")
    for side, war, places in ((1, 5, 1), (2, 5, 3)):      # Mandate 6: the switch to stand on; Remnant 6: the ring's three places to keep clear
        p = Player(side=side, war=war)
        p.m.frames(100)
        check((p.at("g_side"), p.at("war"), p.at("g_mission")) == (side, war, 1), f"war {war + 1} of side {side} has begun")
        seen = set()
        for _ in range(60):
            p.m.frames(20)
            if p.at("goal_on"):
                seen.add((p.at("goal_x"), p.at("goal_y")))
        head = p.sym["m_head"]
        c, want = head + p.m.read(head + 16), set()
        while p.m.read(c):
            if p.m.read(c) in (5, 8, 9):  # NOX_MC_AT, FREE, STAND
                want.add((p.m.read(c + 3), p.m.read(c + 4)))
            c += 6
        check(seen == want and len(want) == places, f"the frame goes to each place of the task: {sorted(seen)}, wanted {sorted(want)}")


def mouse_to(p, x, y):
    """The pointer goes there by mouse: some counts a picture, x in single dots."""
    for _ in range(80):
        dx, dy = 2 * (x - p.at("hand_x")), y - p.at("hand_y")
        if abs(dx) < 3 and abs(dy) < 2:
            break
        p.m.mouse(max(-20, min(20, dx)), max(-20, min(20, dy)))
        p.m.frames(1)
    p.m.frames(2)
    return p.at("hand_x"), p.at("hand_y")


def click(p, x, y, button=FIRE):
    got = mouse_to(p, x, y)
    p.m.port1(button, 3)
    p.m.port1(0, 8)
    return got


def part_mouse():
    p = Player()
    p.m.mouse()                           # it is plugged in and lies still
    p.m.frames(5)
    at = p.at("hand_x"), p.at("hand_y")
    p.m.frames(60)
    check((p.at("hand_x"), p.at("hand_y")) == at, "a mouse that lies still does not move the pointer")
    p.m.mouse(30, -10)
    p.m.frames(2)
    got = p.at("hand_x") - at[0], at[1] - p.at("hand_y")
    check(14 <= got[0] <= 15 and 9 <= got[1] <= 11, f"30 counts are 30 dots across, 10 counts 10 lines up, but for the noise: {got}")
    for dx, dy, want in ((-30, 0, (0, None)), (30, 0, (159, None)), (0, -30, (None, 0)), (0, 30, (None, 199))):
        for _ in range(16):
            p.m.mouse(dx, dy)
            p.m.frames(1)
        p.m.frames(1)
        got = p.at("hand_x"), p.at("hand_y")
        check(all(w is None or w == g for w, g in zip(want, got)), f"the pointer stops at the screen's edge: {got}")
    click(p, 84, 188)                     # a war without a task
    check(p.at("free_war") == 1, "the left button presses in the menu")
    click(p, 44, 180)                     # the Quorum
    p.m.frames(100)
    check(p.at("demo") == 0, "and begins a war")
    click(p, 84, 180)
    check(p.at("placing") != NONE, "a press in the menu takes a house")
    p.m.port1(1, 3)
    p.m.port1(0, 8)
    check(p.at("placing") == NONE, "the right button puts it away")
    had = p.blds()
    for tx, ty in NEAR:
        click(p, 84, 180)
        if p.at("placing") != NONE:
            click(p, *p.tile(tx, ty))
        if len(p.blds()) > len(had):
            break
        p.m.port1(1, 3)
        p.m.port1(0, 8)
    check(len(p.blds()) > len(had), "a house is chosen and placed by mouse")
    p.snap("mouse")
    p = Player(side=1, war=0)             # the Mandate's first mission begins with units
    p.m.mouse()
    p.m.frames(100)
    p.wait(lambda: not p.at("radio_time"), 30)
    u = min(p.units())
    click(p, *p.tile(p.at("u_x", u), p.at("u_y", u)))
    check(p.at("sel", u) == 1, "the left button chooses a unit")
    x, y = p.at("hand_x"), p.at("hand_y")
    p.m.port1(1, 3)
    p.m.port1(0, 8)
    check(p.at("n_sel") == 0 and (p.at("hand_x"), p.at("hand_y")) == (x, y), "the right button lets go, the pointer stays")
    mouse_to(p, 2, 4)
    p.m.port1(FIRE, 3)
    mouse_to(p, 150, 150)
    p.m.port1(0, 8)
    check(p.at("n_sel") > 0, f"a box pulled with the mouse chooses ({p.at('n_sel')})")
    p.m.port1(1, 3)
    p.m.port1(0, 8)
    vx, vy = p.at("vx"), p.at("vy")
    mouse_to(p, 159, 80)
    p.m.frames(60)
    check(p.at("vx") > vx and p.at("vy") == vy, f"a pointer that stays at the right edge moves the window ({vx} to {p.at('vx')})")
    mouse_to(p, 80, 199)
    p.m.frames(10)
    check(p.at("vy") == vy, "at the lower edge, where the menu lies, not at once")
    p.m.frames(70)
    check(p.at("vy") > vy, "but after a while")
    vx, vy = p.at("vx"), p.at("vy")
    mouse_to(p, 0, 180)
    p.m.frames(60)
    check(p.at("vx") == vx, "the left edge beside the small map does not")
    mouse_to(p, 80, 80)
    p.joy(RIGHT, 30)
    p.joy(0, 30)
    check(p.at("hand_x") > 90, "the joystick in port 2 goes on working beside it")
    p.joy(RIGHT, 40)
    vx = p.at("vx")
    p.joy(0, 40)
    check(p.at("vx") <= vx + 1, "and its pointer at the edge does not move the window by itself")
    mouse_to(p, 80, 80)

    def shake(n):
        for i in range(n):
            p.m.mouse(9 if i & 8 else -9, 5 if i & 4 else -5)
            p.m.key("a" if i & 16 else "")
            p.m.frames(1)
        p.m.key()
    t0, frames = p.word("g_tick"), 500
    shake(frames)
    ticks = (p.word("g_tick") - t0) & 0xFFFF
    check(ticks >= frames / 5 - 2, f"the war keeps its pace while mouse and keys are busy: {ticks} ticks in {frames} pictures")
    check(p.late == 0, "no colour is written while its line is shown")


def part_together():
    """Stick and keys at once, keys that overlap, a mouse that is plugged in or pulled out while the game goes."""
    p = Player()
    m = p.m

    def go(stick, keys, pictures=6):
        at = p.at("hand_x"), p.at("hand_y")
        m.key(keys)
        fired = 0
        for _ in range(pictures):
            p.joy(stick, 1)
            fired |= p.at("hand_fire")
        d = p.at("hand_x") - at[0], p.at("hand_y") - at[1]
        m.key("", 2)
        p.joy(0, 6)
        return d, fired
    for stick, key, way in ((RIGHT, "7", (1, 0)), (UP, "f1", (0, -1)), (DOWN, "3", (0, 1)), (LEFT, "5", (-1, 0)), (UP, "down", (0, -1))):
        p.to(80, 80)
        d, fired = go(stick, key)
        check(((d[0] > 0) - (d[0] < 0), (d[1] > 0) - (d[1] < 0)) == way and not fired,
              f"stick {way} with the key {key}: the pointer moves by {d}, no press")
    check(p.at("free_war") == 0, "and no menu place was taken")
    m.key("5", 5)
    check(p.at("free_war") == 1, "5 pressed")
    m.key("5 6", 5)
    level = p.text(3, 29, 10)
    m.key("5", 20)
    check(p.at("free_war") == 1 and level == LEVELS[1], "6 over it changes the level; 6 let go does not press 5 again")
    m.key("", 5)
    for what, pots in (("plugged in", None), ("pulled out", 255), ("plugged in again", None)):
        p.to(80, 80)
        at = p.at("hand_x"), p.at("hand_y")
        if pots:
            m._pot[0].value = m._pot[1].value = pots
        else:
            m.mouse()
        m.frames(10)
        check((p.at("hand_x"), p.at("hand_y")) == at, f"a mouse {what}: the pointer stays")
        if pots:
            m.port1(RIGHT, 6)
            m.port1(0, 2)
            check(p.at("hand_x") > at[0], "and a joystick in port 1 moves it")
        else:
            m.mouse(10, 10)
            m.frames(3)
            check(p.at("hand_x") > at[0] and p.at("hand_y") > at[1], "and moving it moves the pointer")


def part_drift():
    """A mouse whose lowest bit is noise comes back to where it was, however it was moved."""
    p = Player()
    m = p.m
    m.mouse()
    m.frames(3)
    m.mouse(3, 3)
    m.frames(2)
    mouse_to(p, 80, 100)
    at = lambda: (2 * p.at("hand_x") + p.ram[0x304], p.at("hand_y"))
    m.frames(3)
    x0, y0 = at()
    far = 0
    for n in range(40):                    # there in steps of one size, back in steps of another
        for d, times in ((3, 10), (-5, 6), (-1, 30), (6, 5)):
            for _ in range(times):
                m.mouse(d, d)
                m.frames(1)
        if n % 8 == 7:
            m.frames(3)
            x, y = at()
            far = max(far, abs(x - x0), abs(y - y0))
    check(far <= 1, f"after 4800 dots there and back the pointer is {far} dots away")


def part_ready():
    """The hand is read in every picture while a war is made and the music is silent, too: no press is lost there."""
    p = Player()
    p.menu(4)
    p.menu(5)
    p.to(124, 188)
    silent = lost = 0
    for n in range(60):
        p.joy(0 if n % 6 < 3 else FIRE, 1)
        silent += p.at("tune_bank") == 0
        lost += p.at("hand_fire") != (n % 6 >= 3)
    check(silent > 5 and lost < 3, f"presses while a war is made are seen: {silent} silent pictures, {lost} without the hand")


def part_port1():
    """A joystick in port 1, and no mouse."""
    p = Player()
    x, y = p.at("hand_x"), p.at("hand_y")
    p.m.port1(LEFT | UP, 20)
    p.m.port1(0, 2)
    check(p.at("hand_x") < x and p.at("hand_y") < y, "without a mouse a joystick in port 1 moves the pointer")
    p.to(84, 188)
    p.m.port1(FIRE, 3)
    p.m.port1(0, 8)
    check(p.at("free_war") == 1, "and its button presses")


def part_keys():
    p = Player()

    def tap(k, pictures=3):
        p.m.key(k, pictures)
        p.m.key("", 8)
    x, y = p.at("hand_x"), p.at("hand_y")
    tap("right", 15)
    tap("down", 15)
    x1, y1 = p.at("hand_x"), p.at("hand_y")
    check(x1 > x and y1 > y, "the cursor keys move the pointer")
    tap("lshift right", 15)
    tap("rshift down", 15)
    check(p.at("hand_x") < x1 and p.at("hand_y") < y1, "and with a shift the other way")
    tap("5")
    check(p.at("free_war") == 1, "5 is the menu's fifth place")
    tap("2")
    p.m.frames(100)
    check(p.at("demo") == 0 and p.at("g_side") == 1, "2 its second: the Mandate's war begins")
    p.m.frames(150)
    for k, dx, dy in (("d", 1, 0), ("s", 0, 1), ("a", -1, 0), ("w", 0, -1)):
        vx, vy = p.at("vx"), p.at("vy")
        tap(k, 30)
        nx, ny = p.at("vx") - vx, p.at("vy") - vy
        check((nx > 0) - (nx < 0) == dx and (ny > 0) - (ny < 0) == dy, f"{k.upper()} moves the window by {nx},{ny}")
    p.m.key("2", 60)
    check(p.at("placing") != NONE, "2 held: the second house, once")
    tap("x")
    check(p.at("placing") == NONE, "X puts it away")
    p = Player(side=1, war=0)
    p.m.frames(100)
    p.wait(lambda: not p.at("radio_time"), 30)
    u = min(p.units())
    p.to(*p.tile(p.at("u_x", u), p.at("u_y", u)))
    tap("space")
    check(p.at("sel", u) == 1, "Space presses where the pointer is")
    tap("x")
    check(p.at("n_sel") == 0, "X lets go")
    tap("return")
    check(p.at("sel", u) == 1, "Return presses too")
    tap("stop")
    check(p.at("n_sel") == 0, "and RUN/STOP lets go")
    p.to(8, 8)
    p.m.key("space", 3)
    for _ in range(40):
        p.m.key("space right", 1)
        p.m.key("space down", 1)
    p.m.key("", 8)
    check(p.at("n_sel") > 0, f"Space held and the cursor keys pull a box ({p.at('n_sel')})")
    tap("x")
    tap("f7")
    check(p.wait(lambda: p.at("save_status") == 1, 25), "F7 saves the war")
    x = p.at("hand_x")
    tap("right", 15)
    check(p.at("hand_x") > x, "after it the pointer goes on")
    q = Player(side=1, war=0)
    q.m.frames(100)
    q.wait(lambda: not q.at("radio_time"), 30)
    q.m.key("f1", 3)
    q.m.key("", 8)
    check(q.at("radio_time") > 0, "F1 says the task again")
    q.m.key("1", 3)
    q.m.key("", 8)
    check(q.at("radio_time") == 0, "and the next key takes the words away, as a press does")


def main():
    parts = {n[5:]: f for n, f in globals().items() if n.startswith("part_")}
    if len(sys.argv) != 2:                # each in a process of its own, at the same time
        library()
        names = list(sys.argv[1:] or parts)

        def one(n):
            return subprocess.run([sys.executable, __file__, n], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)

        failed = False                    # the long ones first, so none is left alone at the end
        names.sort(key=lambda n: ("rich", "levels", "long", "campaign").index(n.split("_")[0]) if n.split("_")[0] in ("rich", "levels", "long", "campaign") else 9)
        with ThreadPoolExecutor(min(8, os.cpu_count() or 2)) as pool:
            for r in pool.map(one, names):
                print(r.stdout.decode("utf-8", "replace").replace("\r", ""), end="", flush=True)
                failed |= r.returncode != 0
        return failed
    for n in sys.argv[1:]:
        t = time.time()
        print(f"-- {n}")
        parts[n]()
        print(f"     {time.time() - t:.1f} s")
    for p in PLAYERS:                     # the stack never came down to the program's memory
        low = next((a for a in range(GUARD, GUARD + 16) if p.m.ram[a] != 0xA5), None)
        check(low is None, f"the C stack stays above ${GUARD + 16:04x}" + ("" if low is None else f" (written at ${low:04x})"))
    print("all well" if not FAULTS else f"{len(FAULTS)} faults")
    return bool(FAULTS)


if __name__ == "__main__":
    sys.exit(main())
