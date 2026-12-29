"""Run independent vAmiga checks on GitHub Actions and collect their pictures."""
from concurrent.futures import ThreadPoolExecutor, as_completed
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

HOME = Path.home()
sys.path.insert(0, str(HOME / "rust-amiga" / "bare" / "test"))
import emulate
from make import MARK0, WAIT_PICTURES, click_at, move_to, play_orders, press, wait_state

BUILT = Path("amiga/built")
OUT = Path("test-results/amiga")
LOOK = HOME / "tools" / "look"
ROMS = HOME / "tools" / "roms"

DEFAULT = ("a500", "aga")
CONFIGS = {
    "a500": ("a500", emulate.AROS, 2048, 512),
    "a500-1mb": ("a500", emulate.SMALL, 0, 512),
    "a500-512kb-new-rom": ("a500", emulate.AROS, 0, 0),
    "a500-512kb-aros": ("a500", emulate.SMALL, 0, 0),
    "a500-512kb": ("a500", "test-512kb", 0, 0),
    "aga": ("aga", emulate.AROS, 0, 0),
}


def run(roms, config, name, disk, orders, check):
    machine, rom, fast, slow = CONFIGS[config]
    prefix = f"{name}-{config}"
    out = OUT / prefix
    out.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ, SLOW_KB=str(slow))
    rom_file = BUILT / "test-512kb.rom" if rom == "test-512kb" else roms / f"{rom}-rom.bin"
    ext_file = roms / f"{emulate.SMALL if rom == 'test-512kb' else rom}-ext.bin"
    cmd = [LOOK, machine, rom_file, ext_file,
           str(fast), BUILT / f"{disk}.adf", BUILT / f"{orders}.orders", out]
    try:
        # The harness returns a nonzero code for the register capture.
        result = subprocess.run(cmd, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                encoding="utf-8", errors="replace", timeout=900)
        report = result.stdout
    except subprocess.TimeoutExpired as e:
        report = (e.stdout or b"").decode(errors="replace") + "\nfault: harness timed out\n"
    report_file = OUT / f"{prefix}.txt"
    report_file.write_text(report)
    for ppm in out.glob("*.ppm"):
        emulate.png(ppm)
    if not check:
        return prefix, True, report
    result = subprocess.run([sys.executable, "amiga/make.py", "check", *check, report_file],
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if check == ["nomem"] and result.returncode:
        _, _, probe = run(roms, config, "nomem-probe", disk, "nomem-probe", [])
        return prefix, False, result.stdout + probe
    return prefix, result.returncode == 0, result.stdout


def panel_orders():
    """Replay the host clicks and check its observed counts in the Amiga core."""
    text = "told 0 %d %d\n" % (MARK0, WAIT_PICTURES) + wait_state("war")
    text += "word 65 1\n"
    pos = [160, 128]
    pictures = {70: "power", 71: "producer", 72: "units", 73: "orders"}
    seen = set()
    # The hand counts each click that lands on the map window (told word 44, TELL_CHOICE): a map click that the hand never
    # saw is a failure at once. A Build cell that the replay chooses must leave its building placed (told word 74, TELL_PLACING:
    # the kind plus one); the map click that places it must pass the rules (word 75, TELL_PLACE_OK: 1) and leave nothing
    # placed (74 back at 0). A picture after each click keeps the panel's state. The map window is 0..239 by 16..239 dots.
    # The Build cells of the panel (panel.c, 2 columns): the Panels (NOX_B_PANELS 9) and the Barracks (NOX_B_BARRACKS 11).
    place_cells = {(301, 156): 9, (301, 189): 11}
    # Each left click leaves its trail in the hand's words: the press (76), the release (77), the click (78), no box (79).
    # A wait that fails names the step that lost the click: no press, no release, no click, or a box.
    choices = 0
    placing = None
    n = 0
    downs = 0

    def trail(count):
        return (f"word 79 0\ntold 76 {count} 600\ntold 77 {count} 600\ntold 78 {count} 600\n")
    for line in Path("amiga/test-panel/built/replay.txt").read_text().splitlines():
        if not line.startswith("replay "):
            continue
        _, action, *args = line.split()
        if action in ("left", "right"):
            x, y = map(int, args)
            text += click_at(pos, x, y, action)
            n += 1
            if action == "left":
                downs += 1
                text += trail(downs)
            window = x < 240 and 16 <= y < 240
            if action == "left" and window:
                choices += 1
                text += f"told 44 {choices} 600\n"
            if action == "left" and not window and (x, y) in place_cells:
                placing = place_cells[(x, y)]
                text += f"told 74 {placing + 1} 600\n"
            elif action == "left" and window and placing is not None:
                text += "word 75 1\ntold 74 0 600\n"
                placing = None
            text += f"picture click-{n:02d}-{action} 1\n"
        elif action == "double":
            x, y = map(int, args)
            text += (move_to(pos, x, y) + f"told 66 {x} 6000\ntold 67 {y} 6000\n"
                     "left\nleft\nrun 8\n")
            n += 1
            downs += 2
            text += trail(downs)
            if 16 <= y < 240 and x < 240:
                choices += 2
                text += f"told 44 {choices} 600\n"
            text += f"picture click-{n:02d}-double 1\n"
        elif action == "key":
            text += press(args[0])
        elif action == "told":
            word, count = map(int, args)
            seen.add(word)
            text += f"told {word} {count} 6000\nrun 1\npicture {pictures[word]} 8\n"
    if seen != set(pictures):
        raise SystemExit("the host replay did not provide all four panel counts")
    (BUILT / "panel.orders").write_text(text)


def sound_menu_orders():
    text = wait_state("title") + "told 85 11 600\ntold 87 7 600\n"
    for row in range(1, 5):
        text += press("4D") + f"told 63 {row} 600\n"
    for volume in range(4, -1, -1):
        text += press("4F") + f"told 84 {volume} 600\n"
    text += press("4E") + "told 84 1 600\npicture sound-menu 1\n"
    (BUILT / "sound-menu.orders").write_text(text)


def main():
    panel_orders()
    sound_menu_orders()
    # the play test: the host's replay (amiga/test-play/run.py) is the steps of the orders
    (BUILT / "play.orders").write_text(play_orders(Path("amiga/test-play/built/play-replay.txt").read_text()))
    cases = []
    cases += [(config, "war", "war-check", "war", ["game"]) for config in (*DEFAULT, "a500-1mb")]
    cases += [(config, "input", "war-check", "war-input", ["input"]) for config in DEFAULT]
    cases += [(config, "campaign", "campaign-test", "campaign", ["campaign"]) for config in ("a500-1mb", "aga")]
    cases += [("a500-1mb", "warui", "campaign-test", "warui", ["warui"])]
    cases += [("a500-1mb", f"war-profile-{units}", f"war-profile-{units}", f"war-profile-{units}",
               ["profile", str(units)]) for units in (20, 40)]
    cases += [("a500-1mb", f"war-load-{units}", f"war-load-{units}", f"war-load-{units}",
               ["war-load", str(units)]) for units in (20, 40)]
    cases += [("a500-1mb", f"war-sound-{units}", f"war-sound-{units}", f"war-sound-{units}",
               ["war-load", str(units)]) for units in (20, 40)]
    cases += [
        ("a500", "war-long", "war-long", "war-long", ["war-long"]),
        ("a500-1mb", "panel", "panel-check", "panel", ["panel"]),
        ("aga", "panel", "panel-check", "panel", ["panel"]),
        ("a500-1mb", "panel-gallery", "mare-nox-amiga", "panel-gallery", ["gallery"]),
        ("a500-1mb", "mission-win", "mare-nox-amiga", "mission-win", ["mission-win"]),
        ("a500-1mb", "sound-menu", "mare-nox-amiga", "sound-menu", ["sound-menu"]),
        ("a500-1mb", "play", "play-test", "play", ["play"]),
        ("a500-512kb", "nomem", "mare-nox-amiga", "nomem", ["nomem"]),
        ("a500-512kb-aros", "nomem-probe", "mare-nox-amiga", "nomem-probe", []),
        ("a500-512kb-new-rom", "nomem-probe", "mare-nox-amiga", "nomem-probe", []),
        ("a500", "probe-fight", "bench-fight", "probe-fight", []),
    ]
    # the title: its files and their times (titletest.c), and the goal of 25 s from power on (the campaign reports the title)
    cases += [(config, "titletest", "titletest", "titletest", ["titletest"]) for config in ("a500-1mb", "aga")]
    cases += [(config, "title-goal", "mare-nox-amiga", "title-goal", ["title-goal"]) for config in ("a500-1mb", "aga")]
    # the unpacker: every packed file of the disk by the 68000 unpacker, the C ones and the reference (equal bytes), the times
    cases += [(config, "unpack", "unpacktest", "unpacktest", ["unpack"]) for config in ("a500-1mb", "aga")]
    for config in DEFAULT:
        cases += [(config, "loader", "loadtest", "loadtest", ["loader"]),
                  (config, "view", "view", "view", ["view"])]
        for part in ("fight", "walk", "game"):
            cases.append((config, part, f"bench-{part}", f"bench-{part}", ["bench", part]))
    ok = True
    rates = {}
    with tempfile.TemporaryDirectory() as copies:
        roms = Path(copies)
        for rom in ROMS.glob("*.bin"):
            emulate.mended(rom, roms)
        with ThreadPoolExecutor(max_workers=4) as pool:
            jobs = [pool.submit(run, roms, *case) for case in cases]
            for job in as_completed(jobs):
                name, passed, report = job.result()
                print(f"== {name}\n{report}", flush=True)
                ok = passed and ok
                if passed and name.startswith(("war-load-", "war-sound-")):
                    rates[name] = float(re.search(r"([0-9.]+) ticks a second", report)[1])
    if ok:
        for units in (20, 40):
            silent = rates[f"war-load-{units}-a500-1mb"]
            audible = rates[f"war-sound-{units}-a500-1mb"]
            cost = round(silent - audible, 2)
            print(f"sound: {units} units a side, {silent:.2f} ticks/s silent, {audible:.2f} with sound, cost {cost:.2f}")
            ok = cost <= 0.50 and ok
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
