"""Run independent vAmiga checks on GitHub Actions and collect their pictures."""
from concurrent.futures import ThreadPoolExecutor, as_completed
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

HOME = Path.home()
sys.path.insert(0, str(HOME / "rust-amiga" / "bare" / "test"))
import emulate
from make import MARK0, WAIT_PICTURES, click_at, leave_scene, move_to, play_orders, press, wait_idle, wait_state
from layout import BOOT, DIRECTORY, DISK, SAVE_TRACK, SECTOR, TRACK, WAR_SAVE_FIRST_TRACK, read_directory

BUILT = Path("amiga/built")
OUT = Path("test-results/amiga")
LOOK = HOME / "tools" / "look"
ROMS = HOME / "tools" / "roms"
ASSET_CASES = {"art-retry": "art-bld_planes", "mission-retry": "mission-00", "scene-retry": "scenes"}

DEFAULT = ("a500", "aga")
CONFIGS = {
    "a500": ("a500", emulate.AROS, 2048, 512),
    "a500-1mb": ("a500", emulate.SMALL, 0, 512),
    "a500-512kb-new-rom": ("a500", emulate.AROS, 0, 0),
    "a500-512kb-aros": ("a500", emulate.SMALL, 0, 0),
    "a500-512kb": ("a500", "test-512kb", 0, 0),
    "aga": ("aga", emulate.AROS, 0, 0),
}


def run(roms, config, name, disk, orders, check, image=None):
    machine, rom, fast, slow = CONFIGS[config]
    prefix = f"{name}-{config}"
    out = OUT / prefix
    out.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ, SLOW_KB=str(slow))
    rom_file = BUILT / "test-512kb.rom" if rom == "test-512kb" else roms / f"{rom}-rom.bin"
    ext_file = roms / f"{emulate.SMALL if rom == 'test-512kb' else rom}-ext.bin"
    cmd = [LOOK, machine, rom_file, ext_file,
           str(fast), image or BUILT / f"{disk}.adf", BUILT / f"{orders}.orders", out]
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


def save_orders():
    settings = wait_state("title", 0) + press("4D") * 3 + press("44") + wait_state("title", 1)
    enter_war = (wait_state("intro", 1) + leave_scene() + wait_state("story", 1) + leave_scene()
                 + wait_state("task") + press("44") + wait_state("goal") + press("44") + wait_state("war"))
    first = (settings + press("4D") + press("4E") + "told 84 6 600\nword 89 0\n"
             + press("45") + "told 89 1 800\n" + wait_state("title", 1) + press("4C") * 4 + press("44")
             + wait_state("sides") + press("44") + wait_state("missions") + press("44") + enter_war
             + press("5F") + "told 89 2 800\n" + wait_state("won", 1) + "picture saved 1\ndisk saved.adf\n")
    restart = (wait_state("title", 1) + "word 96 1\nword 84 6\n" + press("4D") * 5 + "word 63 5\n"
               + "picture continue 1\n" + press("44") + "told 98 2 800\n" + enter_war + "picture continued-war 1\n")
    protected = (settings + "out\nin protected.adf protected\nrun 120\n" + press("45")
                 + "told 60 17 800\nword 97 3\nword 89 0\npicture protected 1\n"
                 + press("4D") + press("44") + wait_state("title", 1) + "word 89 0\ndisk protected-after.adf\n")
    damaged = (wait_state("title", 1) + "word 96 1\nword 84 6\n" + press("4D") * 5 + "word 63 4\n"
               + "picture older-copy 1\n")
    media = (settings + "out\nrun 120\n" + press("45") + "told 60 17 800\nword 97 1\npicture no-disk 1\n"
             + "in wrong.adf\nrun 120\n" + press("44") + "told 97 2 800\ntold 60 17 800\npicture wrong-disk 1\n"
             + press("4D") + press("44") + wait_state("title", 1) + "word 89 0\n")
    for name, orders in (("save-first", first), ("save-restart", restart), ("save-protected", protected),
                         ("save-damaged", damaged), ("save-media", media)):
        (BUILT / f"{name}.orders").write_text(orders)
    start = (wait_state("title", 0) + press("44") + wait_state("sides") + press("44") + wait_state("missions")
             + press("44"))
    skip_story = wait_state("intro") + leave_scene() + wait_state("story") + leave_scene()
    retry = "told 60 17 2000\npicture asset-error 1\nout\nin clean.adf\nrun 120\n" + press("44")
    war = (wait_state("task") + press("44") + wait_state("goal") + press("44") + wait_state("war")
           + "picture recovered-war 1\n")
    for name in ASSET_CASES:
        lead_in = skip_story + retry if name == "art-retry" else retry + skip_story
        (BUILT / f"{name}.orders").write_text(start + lead_in + war)


def save_reboot(roms, config):
    _, ok, report = run(roms, config, "save-first", "campaign-test", "save-first", ["save-first"])
    if not ok:
        return f"save-restart-{config}", False, report
    saved = OUT / f"save-first-{config}" / "saved.adf"
    original = (BUILT / "campaign-test.adf").read_bytes()
    changed = saved.read_bytes() if saved.exists() else b""
    at = SAVE_TRACK * TRACK
    if len(changed) != len(original) or changed[:at] != original[:at] or changed == original:
        return f"save-restart-{config}", False, "the exported disk did not change solely on the save track"
    name, ok, second = run(roms, config, "save-restart", "campaign-test", "save-restart", ["save-restart"], image=saved)
    result = report + "The export changed only track 159.\n" + second
    if ok and config == "a500-1mb":
        torn = bytearray(changed)
        torn[at + 7 * SECTOR + 508] ^= 1       # checksum of copy two, written for the win
        damaged = saved.with_name("damaged-checksum.adf")
        damaged.write_bytes(torn)
        _, ok, third = run(roms, config, "save-damaged", "campaign-test", "save-damaged", ["save-damaged"], image=damaged)
        result += third
    return name, ok, result


def save_protected(roms, config):
    name, ok, report = run(roms, config, "save-protected", "campaign-test", "save-protected", ["save-protected"])
    if ok:
        folder = OUT / name
        after = folder / "protected-after.adf"
        if not after.exists() or after.read_bytes() != (folder / "protected.adf").read_bytes():
            return name, False, "the protected disk changed"
    return name, ok, report


def war_save_orders(expected=None):
    """The first mission of Quorum (English), Esc, then Save and Save 1 (the leave box: Go on is the first choice, so one Down),
    and the disk is exported. expected: the checksum the save must write (told word 99, TELL_WAR_SAVED), when known."""
    text = wait_state("title", 0) + "run 1\n"
    for state in ("sides", "missions", "intro", "story", "task", "goal", "war"):
        text += press("44") + wait_state(state)
    text += press("45") + "told 88 1 800\n"            # Esc: the leave box is shown (word 88: 1)
    text += press("4D") + press("44") + "told 88 4 800\n"  # Down to Save, Return: word 88 is 4 (pick Save)
    text += press("44") + wait_idle() + "run 300\n"      # Return: Save 1; the write ends before the saved box is waited for
    text += press("44") + wait_state("war")               # Return on the saved box: the war goes on
    if expected is not None:
        text += "told 99 %d 1200\n" % expected            # TELL_WAR_SAVED is the checksum the disk holds
    text += "picture war-saved 1\ndisk saved-war.adf\n"
    return text


def war_restart_orders(expected):
    """A cold start with the exported disk: the title's Continue (five Downs), then Save 1; the war resumes with the checksum the
    save wrote (told word 100, TELL_WAR_LOADED)."""
    # Continue reads both places before its menu: the run after it lets the reads end before Save 1 is pressed
    return (wait_state("title", 0) + press("4D") * 5 + "word 63 5\n" + "picture continue-war 1\n"
            + press("44") + "run 100\n" + press("44") + wait_state("war")
            + "told 100 %d 1200\n" % expected + "picture resumed-war 1\n")


def war_checksum(image):
    """The checksum of the newest war save of slot 0 (Save 1) on an exported disk: the copy's head (war_save.c) starts MNW1, the generation
    is little-endian in bytes 4 to 7, and the core checksum is little-endian in bytes 25 and 26. None when no copy is there."""
    data = image.read_bytes()
    best = None
    for copy in (0, 1):
        at = (WAR_SAVE_FIRST_TRACK + 2 * copy) * TRACK
        head = data[at:at + 32]
        if head[:4] != b"MNW1":
            continue
        generation = int.from_bytes(head[4:8], "little")
        if best is None or generation > best[0]:
            best = (generation, int.from_bytes(head[25:27], "little"))
    return None if best is None else best[1]


def save_war_reboot(roms, config):
    """A war saved in the middle of a mission, then started again from its disk: three emulator runs. The first saves and exports
    the disk, and the checksum on it is the one the save wrote. The second saves again on a fresh copy and waits for told word 99
    (TELL_WAR_SAVED) to be that checksum. The third starts from the exported disk, Continue, Save 1, and waits for told word 100
    (TELL_WAR_LOADED) to be the same checksum."""
    (BUILT / "save-war.orders").write_text(war_save_orders())
    name, ok, report = run(roms, config, "save-war", "campaign-test", "save-war", ["save-war"])
    if not ok:
        return name, False, report
    saved = OUT / f"save-war-{config}" / "saved-war.adf"
    expected = war_checksum(saved) if saved.exists() else None
    if expected is None:
        return name, False, report + "no war save on the exported disk\n"
    (BUILT / "save-war-check.orders").write_text(war_save_orders(expected))
    _, ok, checked = run(roms, config, "save-war-check", "campaign-test", "save-war-check", ["save-war-check"])
    if not ok:
        return name, False, report + checked
    (BUILT / "save-war-restart.orders").write_text(war_restart_orders(expected))
    _, ok, restarted = run(roms, config, "save-war-restart", "campaign-test", "save-war-restart", ["save-war-restart"],
                           image=saved)
    return name, ok, report + checked + restarted


def asset_retry(roms, case, asset):
    folder = OUT / f"{case}-a500-1mb"
    folder.mkdir(parents=True, exist_ok=True)
    clean = folder / "clean.adf"
    shutil.copyfile(BUILT / "mare-nox-amiga.adf", clean)
    damaged = bytearray(clean.read_bytes())
    at, size = next((at, size) for name, at, size, _, _ in read_directory(damaged[BOOT:BOOT + DIRECTORY])
                    if name == asset)
    damaged[at:at + size] = b"\xff" * size
    image = folder / "asset-error.adf"
    image.write_bytes(damaged)
    return run(roms, "a500-1mb", case, "mare-nox-amiga", case, [case], image=image)


def main():
    panel_orders()
    sound_menu_orders()
    # the play test: the host's replay (amiga/test-play/run.py) is the steps of the orders
    (BUILT / "play.orders").write_text(play_orders(Path("amiga/test-play/built/play-replay.txt").read_text()))
    save_orders()
    for config in ("a500-1mb", "aga"):
        out = OUT / f"save-protected-{config}"
        out.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(BUILT / "campaign-test.adf", out / "protected.adf")
    out = OUT / "save-media-a500-1mb"
    out.mkdir(parents=True, exist_ok=True)
    (out / "wrong.adf").write_bytes(bytes(DISK))
    cases = []
    cases += [(config, "war", "war-check", "war", ["game"]) for config in (*DEFAULT, "a500-1mb")]
    cases += [(config, "input", "war-check", "war-input", ["input"]) for config in DEFAULT]
    cases += [(config, "campaign", "campaign-test", "campaign", ["campaign"]) for config in ("a500-1mb", "aga")]
    cases += [("a500-1mb", "save-media", "campaign-test", "save-media", ["save-media"])]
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
            jobs = [pool.submit(save_reboot, roms, config) for config in ("a500-1mb", "aga")]
            jobs += [pool.submit(save_protected, roms, config) for config in ("a500-1mb", "aga")]
            jobs += [pool.submit(save_war_reboot, roms, "a500-1mb")]
            jobs += [pool.submit(asset_retry, roms, case, asset) for case, asset in ASSET_CASES.items()]
            jobs += [pool.submit(run, roms, *case) for case in cases]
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
            goal = {20: 9.80, 40: 9.65}[units]
            if audible < goal:
                print(f"war: {units} units a side with sound missed {goal:.2f} ticks/s")
            ok = cost <= 0.50 and audible >= goal and ok
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
