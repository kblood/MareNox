"""Plays the films on the small C64 of c64/test and lays them beside what tools/scene.py draws: python c64/film/test.py [scene[:da|en] ...]
Without names every scene, at the same time (about 40 seconds): each to its end, in one of the languages. A picture is taken every
two seconds and compared where nothing moves by chance. Pictures go to built/shots: left the C64, right scene.py."""
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
GAME = HERE.parent / "game" / "built"
SHOTS = HERE / "built" / "shots"
sys.path[:0] = [str(HERE), str(HERE.parent / "test")]
import pack  # noqa: E402
from m64 import M64, PALETTE, PICTURE, library  # noqa: E402

S = pack.S
FIRE = 16
WISH = 0x334
sys.stdout.reconfigure(encoding="utf-8")


def machine(program, *wish):
    """The cartridge begun with a wish (game/wish.h)."""
    sym = {n: int(a, 16) for a, n in (li.split()[:2] for li in (GAME / ("film.sym" if program == 0 else "marenox.sym")).open())}
    m = M64(GAME / "marenox.crt", sym)
    for i, b in enumerate((0x4E, 0x4F, 0x58, 0xA7, program, *wish)):
        m.ram[WISH + i] = b
    for i in range(5 + len(wish), 12):
        m.ram[WISH + i] = 0xFF
    return m


def screen(m):
    return np.frombuffer(bytes(m.dots), dtype=np.uint8).reshape(200, 320)


def by_stick(m, pick):
    m.joy(2 if pick == 2 else 0, 4)
    m.joy(FIRE, 4)
    m.joy(0, 3)


def by_mouse(m, pick):                                          # there and back, and there again
    for dy in (30, -30, 30) if pick == 2 else (30, -30):       # down is more
        for _ in range(3):
            m.mouse(0, dy // 3)
            m.frames(2)
    m.port1(FIRE, 4)
    m.port1(0, 3)


def by_keys(m, pick):
    for k in ("2", "1", "2") if pick == 2 else ("2", "1"):
        m.key(k, 4)
        m.key("", 3)
    m.key("space", 4)
    m.key("", 3)


choose = {"stick": by_stick, "mouse": by_mouse, "keys": by_keys}


def skip(how):
    """The intro is left by a button that is held: Space, or a mouse's left button; not by a mouse that moves."""
    m = machine(0, 1, pack.SCENES.index("intro"))
    m.frames(200)
    for _ in range(20):
        m.mouse(5, -5)
        m.frames(2)
    ok = m.ram[0x340] == 9
    press = (lambda n: m.key("space", n)) if how == "space" else (lambda n: m.port1(FIRE, n))
    for n in range(150):
        press(1)
        if m.ram[0x340] in (1, 2, 3):
            break
    else:
        ok = False
    print(f"{'ok  ' if ok else 'FAIL'} the intro is left with {how} after {n + 1} pictures")
    return not ok


def play(name, lang, picks=(1,), hand="stick", every=100):
    rep = S.Report()
    sc = pack.load_scene(name, rep)
    tl = S.compile_timeline(sc, lang, list(picks)[:sc["chooses"]])
    assets = S.Assets(rep, title_logo=True)
    m = machine(0, 0 if lang == "en" else 1, pack.SCENES.index(name))
    for _ in range(300):
        m.frames(1)
        if m.ram[0x340] == 9 and m.word("now"):
            break
    else:
        print(f"FAIL {name} {lang}: the player does not begin (${m.pc:04x})")
        return True
    first = m.cycles - m.word("now") * PICTURE

    def now():                                                  # pictures since the scene began, by the clock
        return (m.cycles - first) // PICTURE
    faults, worst, shots, n = [], (0, 0), [], 0
    choices = [(e["t"], e["pick"]) for e in tl["events"] if e["op"] == "choose"]
    chance = [(e["t"], e["t"] + e["dur"] + 0.1) for e in tl["events"]
              if e["op"] == "effect" and e["name"] in ("glitch", "shake", "shadow", "flash") or e["op"] == "pic" and e["dur"]]
    first_words = next((e["t"] for e in tl["events"] if e["op"] == "say"), 0) if name == "intro" else 0
    if any(e["op"] == "scan" for e in tl["events"]):            # every other line darker: the C64 does without
        for e in tl["events"]:
            e["on"] = False
    lag = 0                                                     # a choice takes as long as the player wants
    end = int((tl["duration"] - S.END_HOLD) * 50)
    while now() - lag < end - 5:
        if n > end + 1500:
            faults.append(f"it stands still at {m.word('now') / 50:.1f} s")
            break
        t = (now() - lag) / 50
        if choices and t >= choices[0][0] + 0.5:
            choose[hand](m, choices[0][1])
            lag = now() - round((choices.pop(0)[0] + S.CHOOSE_HOLD) * 50)
            continue
        if n % every == 0 and not any(a <= t <= b for a, b in chance) and not any(0 <= t - e["t"] < S.CHOOSE_HOLD for e in tl["events"] if e["op"] == "choose"):
            m.frames(1)
            t = (now() - lag) / 50
            got = screen(m)
            want = min((S.palette_index(S.render(tl["events"], u, assets)) for u in (t, t - 0.04, t - 0.08, t - 0.12, t - 0.16)), key=lambda a: (a != got).sum())
            if t < first_words:
                want[192:] = got[192:]                          # the line that says how to skip
            wrong = (want != got)
            pic = wrong[:152].mean() * 100
            text = sum(min(wrong[y:y + 8].sum(), (want[y:y + 8, 4:] != got[y:y + 8, :-4]).sum()) for y in range(152, 200, 8)) / 153.6
            worst = max(worst, (round(pic, 1), round(t, 1)))
            shots.append((t, got.copy(), want))
            if pic > 4 or text > 0.6:                           # sprites have dots twice as wide; a letter more or less
                faults.append(f"{t:.1f} s: {pic:.1f} % of the picture, {text:.1f} % of the words")
        m.frames(5)
        n += 5
    for _ in range(400):
        m.frames(1)
        if m.ram[0x340] in (1, 2, 3):
            break
    else:
        faults.append("the game does not begin after it")
    if m.late:
        faults.append(f"{m.late} writes to colours in sight")
    SHOTS.mkdir(parents=True, exist_ok=True)
    pal = np.array(PALETTE, dtype=np.uint8)
    rows = [np.concatenate([pal[a], pal[b]], axis=1) for _, a, b in shots]
    S.Image.fromarray(np.concatenate(rows)).save(SHOTS / f"{name}-{lang}.png")
    print(f"{'FAIL' if faults else 'ok  '} {name} {lang}, {hand}: {m.cycles / 985248:.0f} s, {len(shots)} pictures, the worst {worst[0]} % other at {worst[1]} s"
          + "".join(f"\n       {f}" for f in faults))
    return bool(faults)


def main(names):
    if len(names) == 1:
        name, _, lang = names[0].partition(":")
        if name == "skip":
            return skip(lang)
        name, _, picks = name.partition("/")
        picks, _, hand = picks.partition("-")
        return play(name, lang or "da", [int(p) for p in picks or "1"], hand or "stick")
    library()
    if not names:
        names = [f"{n}:{'da' if i % 2 else 'en'}" for i, n in enumerate(pack.SCENES)] + ["intro:da", "end-quorum/2:da"]
        names += ["end-quorum/2-mouse:da", "end-quorum/1-keys:en", "skip:space", "skip:mouse"]

    def one(n):
        r = subprocess.run([sys.executable, __file__, n], capture_output=True, text=True, encoding="utf-8")
        print(r.stdout + r.stderr, end="", flush=True)
        return r.returncode

    with ThreadPoolExecutor(min(10, os.cpu_count() or 2)) as pool:
        bad = sum(1 for r in pool.map(one, names) if r)
    print("all well" if not bad else f"{bad} scenes with faults")
    return bool(bad)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
