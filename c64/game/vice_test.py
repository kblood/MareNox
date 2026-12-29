#!/usr/bin/env python3
"""The cartridge in VICE, without a window or a sound (the CI does this; test.py is the quick test for any machine):
the intro runs and is left, a war without a task is begun by joystick, a house is
chosen from the menu, the window scrolls, the pace holds; then the campaign's first story and its mission.

Usage: python c64/game/vice_test.py [--out DIR]     needs built/marenox.crt, x64sc and xvfb-run

The joystick in port 2 is VICE's "I/O simulation" device: the test sets its lines through the binary monitor (vice.py, port).
The program drives $DC00 itself for the keyboard, so nothing can be poked there."""
import argparse
import shutil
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
    def __init__(self, v, sym, film_sym, out):
        self.v, self.sym, self.film_sym, self.out = v, sym, film_sym, out

    def at(self, name, n=1):
        b = self.v.ram(self.sym[name] if isinstance(name, str) else name, n)
        self.v.go()                       # VICE stands still after every question
        return int.from_bytes(b, "little")

    def film(self, name, n=1):
        return self.at(self.film_sym[name], n)

    def joy(self, bits, seconds):
        self.v.port(2, bits)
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

    def menu(self, i):
        return self.press(44 + 40 * (i % 3), 180 + 8 * (i // 3))

    def tap(self, i, done, what):
        """A menu press, made again when what it does is not there a second later: a press can be lost in real time."""
        for n in range(3):
            self.menu(i)
            time.sleep(1)
            if done():
                if n:
                    print(f"{what}: made {n + 1} times", flush=True)
                return True
        state(self, f"{what}: not done")
        return False

    def shot(self, name):
        w, rows, colours = self.v.picture()
        self.v.go()
        (self.out / f"{name}.png").write_bytes(vice.png(w, rows, colours))


def state(g, what):
    """What the game is at when a press did not do its work, for the log."""
    items = [g.at(g.sym["item_do"] + i) for i in range(g.at("n_items"))]
    print(what, "| free", g.at("free_war"), "demo", g.at("demo"), "stage", g.at(0x340),
          "hand", g.at("hand_x"), g.at("hand_y"), "items", items, flush=True)


def soon(pred, seconds):
    """Until the test is true, a second at a time, for so many seconds."""
    for _ in range(seconds):
        if pred():
            return True
        time.sleep(1)
    return pred()


def until(g, stage, seconds):
    """Until the game (3) or the film player (9) is there."""
    for _ in range(seconds):
        if g.at(0x340) == stage:
            return True
        time.sleep(1)
    return False


def skip(g):
    """Holds the button until the game is there. A button that is down when a scene begins is no press (film.c: held since before
    the scene), and the film's stage is set just before the first scene: the button is let go first, and pressed once more when
    the first press came too early."""
    for n in range(2):
        g.joy(0, 1)
        g.joy(FIRE, 1)
        ok = until(g, 3, 15)
        g.joy(0, 1)
        if ok:
            break
        print(f"skip: the film did not leave after press {n + 1}, stage {g.at(0x340)}", flush=True)
    return ok


def play(g):
    check(until(g, 9, 60), "the intro begins")
    t0, f0 = time.time(), g.film("now", 2)
    for i, wait in enumerate((4, 9, 3, 4, 1, 1, 14, 14)):      # stars, words, the first changes, faces and the shadow later on
        time.sleep(wait)
        g.shot(f"film-{i}")
    rate = (g.film("now", 2) - f0) / (time.time() - t0)
    check(45 < rate < 55, f"its clock goes {rate:.1f} times a second")
    check(skip(g), "holding the button leads to the game")
    if FAULTS:
        print("stage", g.at(0x340), "registers", g.v.registers())
        g.shot("0-stuck")
        return
    time.sleep(3)
    g.shot("1-title")
    g.tap(4, lambda: g.at("free_war") == 1, "a war without a task")   # a war without a task
    g.tap(1, lambda: soon(lambda: g.at("demo") == 0, 4), "the Mandate")                # the Mandate
    check(until(g, 3, 20), "a war without a task needs no story")
    time.sleep(3)
    check(g.at("demo") == 0, "it is the player's war")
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
    g.tap(0, lambda: soon(lambda: g.at("placing") != 0xFF, 2), "the first house")  # the first house of the menu
    placing = g.at("placing")
    check(placing != 0xFF, f"the menu gives building {placing} to place")
    g.to(6 * 8 + 4, 3 * 16 + 8)
    g.shot("3-place")
    g.press(6 * 8 + 4, 3 * 16 + 8)
    time.sleep(6)
    g.shot("4-building")
    for _ in range(2):                                           # a push that does not move the window (VICE in real time): once more
        g.joy(RIGHT | DOWN, 6)
        g.joy(0, 0.5)
        if g.at("vx") > 5 and g.at("vy") > 5:
            break
    check(g.at("vx") > 5 and g.at("vy") > 5, f"the window scrolls, to {g.at('vx')},{g.at('vy')}")
    g.shot("5-scrolled")
    does = [g.at(g.sym["item_do"] + i) for i in range(9)]
    check(9 in does, f"the menu can end the war ({does})")
    if 9 not in does:
        return
    g.tap(does.index(9), lambda: soon(lambda: g.at("demo") == 1, 3), "give up")
    time.sleep(2)
    g.press(100, 100)
    time.sleep(4)
    check(g.at("demo") == 1, "after it the choice of a side is there again")
    g.tap(4, lambda: g.at("free_war") == 0, "the campaign")      # the campaign again
    g.tap(1, lambda: until(g, 9, 6), "the Mandate's story")      # a press on a side starts its first story
    check(until(g, 9, 20), "a press on a side starts its first story")
    time.sleep(8)
    g.shot("6-story")
    check(skip(g), "after it comes the mission")
    time.sleep(3)
    g.shot("7-mission")
    check(g.at("demo") == 0 and g.at("g_mission") == 1, "with its own rules")
    left = g.at("sec_left", 2)
    time.sleep(5)
    gone = left - g.at("sec_left", 2)
    check(left == 0 or 3 <= gone <= 8, f"its clock goes ({left} s left, {gone} s less after five)")
    g.press(100, 184)                                            # away with the words: the menu
    check(soon(lambda: g.at("radio_time") == 0, 10), "the words are gone, the menu is there")
    g.shot("8-menu")
    camera = g.at("vx"), g.at("vy")
    saved = False
    for n in range(3):                    # a press can be lost in real time: made again until the save is there
        g.press(146, 172)
        if soon(lambda: g.at("save_status") == 1, 25):
            saved = True
            break
        print(f"save: not written after press {n + 1}", flush=True)
    g.shot("9-saving")
    check(saved, "the joystick writes an EasyFlash save")
    g.shot("10-saved")
    return camera


def continue_war(g, camera):
    check(until(g, 9, 60) and skip(g), "the written CRT starts from power-on in VICE")
    if FAULTS:
        return
    check(g.at("save_status") == 1, "Continue is offered from the written CRT")
    g.shot("11-continue")
    check(g.tap(6, lambda: soon(lambda: g.at("demo") == 0, 10), "Continue loads the saved war"), "Continue loads the saved war")
    check(g.at("g_mission") == 1 and g.at("g_side") == 1 and (g.at("vx"), g.at("vy")) == camera,
          "the Mandate mission and its camera came back")
    g.shot("12-continued")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default=str(HERE / "built" / "vice"))
    out = Path(ap.parse_args().out)
    out.mkdir(parents=True, exist_ok=True)
    sym, film = ({n: int(a, 16) for a, n in (li.split()[:2] for li in (HERE / "built" / f"{f}.sym").open())}
                 for f in ("marenox", "film"))
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        vice.roms(tmp)
        cart = tmp / "saved.crt"
        shutil.copyfile(HERE / "built" / "marenox.crt", cart)
        blank = cart.read_bytes()
        v = vice.Vice(cart, tmp, more=("+sound", "-easyflashcrtwrite", *vice.SIMULATED))
        try:
            v.go()
            camera = play(Game(v, sym, film, out))
            if not FAULTS:
                v.ask(0xBB)                    # quit gracefully so EasyFlash writes its image
                v.process.wait(timeout=20)
        finally:
            v.close()
        if not FAULTS:
            check(cart.read_bytes() != blank, "VICE wrote the EasyFlash CRT on exit")
            v = vice.Vice(cart, tmp, more=("+sound", "+easyflashcrtwrite", *vice.SIMULATED))
            try:
                v.go()
                continue_war(Game(v, sym, film, out), camera)
            finally:
                v.close()
    print("all well" if not FAULTS else f"{len(FAULTS)} faults")
    return bool(FAULTS)


if __name__ == "__main__":
    sys.exit(main())
