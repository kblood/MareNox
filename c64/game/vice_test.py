#!/usr/bin/env python3
"""The cartridge in VICE, without a window or a sound (the CI does this; test.py is the quick test for any machine):
it comes up, a side is chosen by joystick, a house is chosen from the menu, the window scrolls, the pace holds.

Usage: python c64/game/vice_test.py [--out DIR]     needs built/marenox.crt, x64sc and xvfb-run

The joystick is port 2 at $DC00: the test makes its five lines outputs ($DC02) and sets them, so the program sees them pressed."""
import argparse
import sys
import tempfile
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "lib"))
import vice  # noqa: E402

UP, DOWN, LEFT, RIGHT, FIRE = 1, 2, 4, 8, 16
FAULTS = []


def check(ok, what):
    print(("ok   " if ok else "FAIL ") + what, flush=True)
    if not ok:
        FAULTS.append(what)


class Game:
    def __init__(self, v, sym, out):
        self.v, self.sym, self.out = v, sym, out

    def at(self, name, n=1):
        b = self.v.ram(self.sym[name] if isinstance(name, str) else name, n)
        self.v.go()                       # VICE stands still after every question
        return int.from_bytes(b, "little")

    def joy(self, bits, seconds):
        self.v.poke(0xDC02, b"\x1f")
        self.v.poke(0xDC00, bytes([0xFF & ~bits]))
        self.v.go()
        time.sleep(seconds)

    def to(self, x, y):
        for _ in range(300):
            hx, hy = self.at("hand_x"), self.at("hand_y")
            b = (LEFT if hx > x + 3 else RIGHT if hx < x - 3 else 0) | (UP if hy > y + 3 else DOWN if hy < y - 3 else 0)
            if not b:
                break
            self.joy(b, 0.03)
            self.joy(0, 0.03)
        return self.at("hand_x"), self.at("hand_y")

    def press(self, x, y):
        got = self.to(x, y)
        self.joy(FIRE, 0.2)
        self.joy(0, 0.5)
        return got

    def shot(self, name):
        w, rows, colours = self.v.picture()
        self.v.go()
        (self.out / f"{name}.png").write_bytes(vice.png(w, rows, colours))


def play(g):
    for _ in range(60):
        if g.at(0x340) == 3:
            break
        time.sleep(1)
    check(g.at(0x340) == 3, "the game comes up")
    if FAULTS:
        print("stage", g.at(0x340), "registers", g.v.registers())
        g.shot("0-stuck")
        return
    time.sleep(3)
    g.shot("1-title")
    print("     pointer at", g.press(84, 180))                    # the Mandate
    time.sleep(4)
    check(g.at("demo") == 0, "a press on a side starts a war")
    g.shot("2-mandate")
    f0, t0 = g.at("frames"), g.at("g_tick", 2)
    pictures = 0
    for _ in range(40):
        time.sleep(0.5)
        f = g.at("frames")
        pictures += (f - f0) & 0xFF
        f0 = f
    ticks = g.at("g_tick", 2) - t0
    check(ticks > 20 and pictures / ticks < 5.3, f"{ticks} ticks in {pictures} pictures: 5 a tick")
    g.press(44, 180)                                             # the first house of the menu
    placing = g.at("placing")
    check(placing != 0xFF, f"the menu gives building {placing} to place")
    g.to(6 * 8 + 4, 3 * 16 + 8)
    g.shot("3-place")
    g.press(6 * 8 + 4, 3 * 16 + 8)
    time.sleep(6)
    g.shot("4-building")
    g.joy(RIGHT | DOWN, 6)
    g.joy(0, 0.5)
    check(g.at("vx") > 5 and g.at("vy") > 5, f"the window scrolls, to {g.at('vx')},{g.at('vy')}")
    g.shot("5-scrolled")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default=str(HERE / "built" / "vice"))
    out = Path(ap.parse_args().out)
    out.mkdir(parents=True, exist_ok=True)
    sym = {n: int(a, 16) for a, n in (li.split()[:2] for li in (HERE / "built" / "marenox.sym").open())}
    with tempfile.TemporaryDirectory() as tmp:
        vice.roms(Path(tmp))
        v = vice.Vice(HERE / "built" / "marenox.crt", Path(tmp), more=("+sound",))
        try:
            v.go()
            time.sleep(15)
            play(Game(v, sym, out))
        finally:
            v.close()
    print("all well" if not FAULTS else f"{len(FAULTS)} faults")
    return bool(FAULTS)


if __name__ == "__main__":
    sys.exit(main())
