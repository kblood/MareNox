#!/usr/bin/env python3
"""Writes the scripts that play the PC game the way a person does: pc/head.c's commands, a game clock, pictures every 30 s.
  python pc/test/play.py            writes pc/test/*.txt (the scripts CI plays with pc/built/head.exe, see docs/PC.md)
The clock: a picture is 20 ms, a game tick 100 ms at speed 1, so 50 pictures are one game second from the start of the war.
A click takes 4 pictures (move, press, release, pause), a key 1, a move 1. The pictures are named by the game time:
test-results/pc/<name>-<m>m<ss>s.png. Layout facts used here are read from pc/hand.c, pc/view.c and pc/game.c:
  the title menu rows at y 104 + 11 i, a click at y 109 + 11 i (campaign row 0, free war row 1 at y 120, how to play row 3 at
  y 142, language row 4 at y 153, advice row 6 at y 175); the menus below it at y 54 + 16 i (the free war's Start is row 4, y 118);
  the panel: list cells 38 x 34 from x 241 (second column 281), y 116 (+36 a row), two rows shown; a picture's price below it;
  the map: tile (x, y) is 16 dots at (16x - cam_x, 8 + 16y - cam_y); cam is 0,0 while the core is in the corner;
  the small map: tile (x, y) at (248 + 2x, 10 + 2y); a click there centres the camera on that tile (view_look)."""
import os
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
OUT = Path("test-results/pc")                    # the pictures the scripts write (test-results/ is ignored by git)
TILES_W, TILES_H = 32, 32
VIEW_W, VIEW_H = 15, 12                          # tiles on the map window


class Script:
    def __init__(self, name):
        self.name = name
        self.lines = []
        self.frame = 0                            # pictures since the script began
        self.t0 = 0                               # pictures at the start of the war: the game clock counts from it
        self.cam = (0, 0)                         # the camera's dot, as the view keeps it
        self.list_top = 0                         # the panel's first row shown

    # ---- clock and pictures ----
    def wait(self, n):
        if n > 0:
            self.lines.append(f"wait {n}")
            self.frame += n

    def at(self, sec):
        """wait until the war's clock shows sec game seconds"""
        target = self.t0 + int(sec * 50)
        self.wait(target - self.frame)

    def war_begins(self):
        self.t0 = self.frame

    def game_time(self):
        return (self.frame - self.t0) // 50

    def shot(self, tag):
        s = self.game_time()
        self.lines.append(f"shot {OUT.as_posix()}/{self.name}-{s // 60:02d}m{s % 60:02d}s-{tag}.png")

    def quit(self):
        self.lines.append("quit")

    # ---- the pointer and the keys: each one a picture or more ----
    def move(self, x, y):
        self.lines.append(f"move {x} {y}")
        self.frame += 1

    def click(self, x, y):
        self.lines.append(f"click {x} {y}")
        self.frame += 4

    def rclick(self, x, y):
        self.lines.append(f"rclick {x} {y}")
        self.frame += 4

    def drag(self, x0, y0, x1, y1):
        """a box: press at one corner, move slowly to the other, let go (the box is chosen when it lets go)"""
        self.move(x0, y0)
        self.lines.append("down")
        self.frame += 1
        self.wait(2)
        self.move(x1, y1)
        self.wait(2)
        self.lines.append("up")
        self.frame += 1
        self.wait(2)

    def key(self, k):
        self.lines.append(f"key {k}")
        self.frame += 1

    def hold(self, k, pictures):
        self.lines.append(f"hold {k}")
        self.wait(pictures)
        self.lines.append(f"free {k}")

    # ---- the map and the panel ----
    def tile_dot(self, tx, ty):
        """the picture's dot of the middle of a tile, for the camera as it stands"""
        return 16 * tx + 8 - self.cam[0], 8 + 16 * ty + 8 - self.cam[1]

    def look(self, tx, ty):
        """the view centres on that tile (view_look): the camera is kept on the map"""
        cx = tx * 16 + 8 - 120
        cy = ty * 16 + 8 - 96
        self.cam = (min(max(cx, 0), TILES_W * 16 - 240), min(max(cy, 0), TILES_H * 16 - 192))

    def minimap(self, tx, ty):
        """a click on the small map: the camera goes to that tile"""
        self.click(248 + 2 * tx, 10 + 2 * ty)
        self.look(tx, ty)

    def map_click(self, tx, ty):
        x, y = self.tile_dot(tx, ty)
        self.click(x, y)

    def item(self, index):
        """the panel's list: item 0 is the first cell; the list scrolls with the keys DOWN and UP over the panel"""
        row = index // 2
        if row - self.list_top >= 2:
            self.move(300, 150)
            while row - self.list_top >= 2:
                self.key("DOWN")
                self.list_top += 1
                self.wait(2)
        if row < self.list_top:
            self.move(300, 150)
            while row < self.list_top:
                self.key("UP")
                self.list_top -= 1
                self.wait(2)
        col = index % 2
        self.click(260 + 40 * col, 128 + 36 * (row - self.list_top))

    def text(self):
        return "\n".join(self.lines) + "\n"

    def save(self):
        (HERE / f"{self.name}.txt").write_text(self.text(), encoding="ascii", newline="\n")
        return HERE / f"{self.name}.txt"


def free_war(name, side_row):
    """the title menu's free war: its setup row 0 (you) is Quorum, row 1 Mandate (the enemy); Start is row 3"""
    s = Script(name)
    s.wait(5)
    s.click(100, 120)                            # title: free war (row 1)
    s.wait(3)
    s.click(160, 118)                            # setup: Start (Quorum against Mandate, the first map)
    s.wait(3)
    s.war_begins()
    return s


def quorum_game(s):
    """Quorum against the computer's Mandate: hive, four motes and a field on sand, petals, mast, a foundry, sparks, an attack.
    Esc lets go of a choice; with nothing chosen it opens the war menu, and Enter (Fortsaet, the first row) goes on."""
    s.item(3)                                    # hive (160)
    s.map_click(6, 6)
    s.wait(900)                                  # 18 s
    s.map_click(6, 6)                            # the hive: its panel shows its motes (40 sand each)
    s.wait(3)
    for _ in range(4):
        s.item(0)
        s.wait(60)
    s.map_click(5, 10)                           # its field: the sand
    s.key("ESC")
    s.item(2)                                    # petals (80): power
    s.map_click(9, 6)
    s.wait(600)
    s.shot("hive-motes")
    s.at(60)
    s.shot("economy")
    s.item(1)                                    # mast (50): signal
    s.map_click(8, 8)
    s.at(100)
    s.item(4)                                    # foundry (200): needs the hive; sparks and stilts
    s.map_click(12, 6)
    s.at(120)
    s.shot("foundry-site")
    s.at(150)
    s.map_click(13, 6)                           # the foundry (when it stands): its panel shows sparks (50) and stilts (90)
    s.wait(3)
    s.item(0)
    s.wait(60)
    s.item(0)
    s.wait(3)
    s.key("ESC")
    s.key("ENTER")
    for sec in range(180, 301, 30):
        s.at(sec)
        s.shot("army")
    s.map_click(13, 6)                           # the foundry: more sparks while the sand lasts
    s.wait(3)
    s.item(0)
    s.wait(60)
    s.key("ESC")
    s.key("ENTER")
    s.at(330)
    s.shot("ten")
    s.drag(144, 88, 290, 196)                    # box: the sparks by the foundry
    s.wait(3)
    s.key("a")                                   # attack on: what we order now is an attack
    s.minimap(26, 27)                            # the Mandate's base
    s.map_click(27, 28)                          # its core: sparks go and attack it
    s.wait(3)
    s.at(360)
    s.shot("attack")
    return s


def mission(side, k, ending="survive", lang=1):
    """a campaign mission from the title: the side's row, the mission's row (the missions before it are won in the save file, so
    it is reached), the briefing left with Esc, then the war with a picture every 30 s. The ending: survive (2 minutes, quit),
    give (the war menu's give up at 2 minutes), time (the clock runs out at 725 s: the mission is lost by the clock)."""
    s = Script(f"mission-{'quorum mandate remnant'.split()[side]}-{k + 1}" + ("" if ending == "survive" else f"-{ending}")
               + ("" if lang == 1 else "-en"))
    s.wait(5)
    s.click(100, 109)                            # title: campaign (row 0)
    s.wait(3)
    s.click(160, 54 + 16 * side)                 # the sides: row side
    s.wait(3)
    s.click(160, 54 + 16 * k)                    # the missions: row k
    s.wait(3)
    s.key("ESC")                                 # leave the briefing: the war begins
    s.wait(3)
    s.war_begins()
    s.shot("start")
    if ending == "time":
        s.at(725)
        s.shot("time-out")
        s.key("ENTER")                           # the end screen closes
        s.wait(3)
        s.quit()
        return s
    for sec in (30, 60, 90, 120):
        s.at(sec)
        s.shot("war")
    if ending == "give":
        give_up(s, "mission-give", 2)            # the mission's war menu: go on, the task, give up
    s.quit()
    return s


def save_for(side, k, lang=1):
    """the progress file of a run: the intro seen, the language, and every mission of this side before k won"""
    won = "".join(f"won {side} {j}\n" for j in range(k))
    return f"lang {lang}\nvol 0\nintro 1\n{won}"


def generated():
    """the scripts that are written and run: the core ones (pc/test/NAME.txt), the free wars, then the missions and their endings"""
    core = [
        quorum_game(free_war("free-quorum", 0)),
        menus_both_languages(),
        menu_pages(),
        keys_test(),
        howto_pages(),
        remnant_war(),
        free_lost(0, 1), free_lost(1, 0), free_lost(2, 0),
        free_army(0, 1, 0),
    ]
    missions = []
    for side in range(3):
        for k in range(6):
            missions.append(mission(side, k))
            if k < 2:
                missions.append(mission(side, k, "give"))
    missions.append(mission(0, 0, "time"))
    for side in range(3):                        # the first mission of each side in English (the save file's language 0)
        missions.append(mission(side, 0, "survive", lang=0))
    return core, missions


def write_all():
    """writes every generated script: pc/test/NAME.txt for the core ones, OUT_DIR for the missions (old copies are removed)"""
    core, missions = generated()
    for s in core:
        (HERE / f"{s.name}.txt").write_text(s.text(), encoding="ascii", newline="\n")
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    for s in missions:
        (OUT_DIR / f"{s.name}.txt").write_text(s.text(), encoding="ascii", newline="\n")
    return core, missions


def run_all(head):
    """every script of pc/test/*.txt and every mission ending, each with its own data folder and a fresh save file"""
    import shutil
    import subprocess
    import os
    data = ROOT / "pc" / "built" / "MARENOX.DAT"
    core, missions = write_all()
    jobs = []
    for txt in sorted(HERE.glob("*.txt")):
        jobs.append((txt, txt.stem, ""))
    for s in missions:
        side_k = s.name.split("-")
        side = "quorum mandate remnant".split().index(side_k[1])
        k = int(side_k[2]) - 1
        jobs.append((OUT_DIR / f"{s.name}.txt", s.name, save_for(side, k, 0 if s.name.endswith("-en") else 1)))
    bad = 0
    for script, name, save in jobs:
        d = ROOT / "test-results" / "pc" / "data" / name
        d.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(data, d / "MARENOX.DAT")
        if (d / "MARENOX.SAV").exists():
            (d / "MARENOX.SAV").unlink()
        if save:
            (d / "MARENOX.SAV").write_text(save, encoding="ascii")
        env = dict(os.environ, NOX_DATA=str(d))
        r = subprocess.run([head, str(script)], env=env, cwd=str(ROOT), capture_output=True, text=True, timeout=120)
        ok = r.returncode == 0 and "the script says" not in r.stdout
        bad += 0 if ok else 1
        print(("ok  " if ok else "FAIL"), name, r.stdout.strip()[:200])
    print(f"{len(jobs) - bad} of {len(jobs)} scripts ran to the end")
    return bad


ROOT = HERE.parent.parent
OUT_DIR = ROOT / "test-results" / "pc" / "scripts"


def menus_both_languages():
    """the title, the campaign list and the free setup in Danish, then switched to English: the war menu in English too"""
    s = Script("menu-languages")
    s.wait(5)
    s.shot("title-da")
    s.click(100, 153)                            # title: Sprog (row 4) switches to English
    s.wait(3)
    s.shot("title-en")
    s.click(100, 109)                            # campaign
    s.wait(3)
    s.shot("sides-en")
    s.click(160, 54)                             # Quorum
    s.wait(3)
    s.shot("missions-en")
    s.key("ESC")
    s.wait(2)
    s.key("ESC")
    s.wait(2)
    s.click(100, 120)                            # free war (row 1)
    s.wait(3)
    s.shot("setup-en")
    s.click(160, 118)                            # Start (row 4; row 3 is the computer level)
    s.wait(3)
    s.war_begins()
    s.at(20)
    s.shot("war-en")
    s.key("ESC")                                 # nothing chosen: the war menu
    s.wait(3)
    s.shot("warmenu-en")
    s.key("ENTER")                               # Continue
    s.wait(3)
    s.quit()
    return s


def keys_test():
    """every key of docs/WEB.md that the PC has: choose and box, Ctrl+1 group, 1 call, twice to centre, Esc lets go, space to the
    last alarm, p pauses, + and - change the speed, t says the words again, a attacks, s stops, the arrows and WASD scroll,
    the panel's list is scrolled with the keys over it. Free war: hive, two watchers (orderable), then the keys."""
    s = free_war("keys", 0)
    s.item(3)
    s.map_click(6, 6)
    s.wait(900)
    s.map_click(6, 6)                            # the hive: two watchers (40 sand each)
    s.wait(3)
    s.item(1)
    s.wait(150)
    s.item(1)
    s.wait(700)
    s.shot("watchers")
    s.drag(84, 100, 150, 170)                    # box: the watchers by the hive
    s.wait(3)
    s.shot("chosen")
    s.rclick(200, 60)                            # the right button on the map with units chosen orders them there (hand.c map_right);
    s.wait(3)                                    # the howto and the README say it cancels: that is a mismatch, see pc/README.md
    s.shot("right-click-orders")
    s.drag(84, 100, 150, 170)                    # and the box again, for the group
    s.wait(3)
    s.lines.append("hold CTRL")                  # Ctrl stays down for the next key
    s.wait(2)
    s.key("1")                                   # Ctrl+1: group 1 made
    s.wait(3)
    s.lines.append("free CTRL")
    s.key("ESC")                                 # lets go
    s.wait(3)
    s.click(104, 143)                            # a watcher, twice: all watchers on the screen are chosen
    s.click(104, 143)
    s.wait(3)
    s.shot("double-click")
    s.key("ESC")
    s.wait(3)
    s.key("1")                                   # 1: group 1 called
    s.wait(3)
    s.shot("group-called")
    s.key("1")                                   # twice: the view centres on them
    s.wait(3)
    s.key("p")                                   # pause
    s.wait(10)
    s.shot("paused")
    s.key("p")
    s.key("+")
    s.wait(100)
    s.key("-")
    s.key("t")                                   # the words again (none in a free war: nothing)
    s.hold("d", 20)                              # WASD: right
    s.hold("s", 4)                               # s: stop (and the camera moves a little down)
    s.hold("RIGHT", 20)                          # arrows
    s.hold("LEFT", 40)
    s.key("a")                                   # attack on
    s.key("a")
    s.key("SPACE")                               # the last alarm: none yet, nothing happens
    s.move(300, 150)
    s.key("DOWN")                                # the list over the panel scrolls
    s.key("UP")
    s.wait(3)
    s.shot("keys-done")
    s.key("ESC")
    s.wait(3)
    s.at(120)
    s.shot("end")
    s.quit()
    return s


def howto_pages():
    """the title's How to play in Danish, then English: four pages each, Right turns a page, Enter after the last closes it;
    the advice switch (row 6) turns off and on again"""
    s = Script("howto")
    s.wait(5)
    s.click(100, 142)                            # title: How to play (row 3)
    s.wait(3)
    s.shot("howto-da-1")
    for i in range(2, 5):
        s.key("RIGHT")
        s.wait(3)
        s.shot(f"howto-da-{i}")
    s.key("ENTER")                               # the last page: closes
    s.wait(3)
    s.click(100, 153)                            # title: Sprog (row 4) to English
    s.wait(3)
    s.click(100, 142)                            # How to play, in English
    s.wait(3)
    s.shot("howto-en-1")
    for i in range(2, 5):
        s.key("RIGHT")
        s.wait(3)
        s.shot(f"howto-en-{i}")
    s.key("ESC")                                 # back to the title
    s.wait(3)
    s.click(100, 175)                            # Advice (row 6): off
    s.wait(3)
    s.shot("title-advice-off")
    s.quit()
    return s


def remnant_war():
    """a free war as the Remnant (you: two clicks on row 0 of the setup; the Quorum is the enemy): the start, the advice line,
    a click on the minehead, the view at 40 s and at 2 minutes"""
    s = Script("remnant-war")
    s.wait(5)
    s.click(100, 120)                            # title: free war (row 1)
    s.wait(3)
    s.click(160, 54)                             # setup row 0 (you): Mandate, then Remnant
    s.wait(3)
    s.click(160, 54)
    s.wait(3)
    s.click(160, 102)                            # setup row 3: computer level, normal to hard
    s.wait(2)
    s.shot("setup-remnant")
    s.click(160, 118)                            # Start (row 4; row 3 is the computer level)
    s.wait(3)
    s.war_begins()
    s.at(5)
    s.shot("start")
    s.map_click(3, 3)                            # our main building (the minehead): its panel
    s.wait(3)
    s.shot("minehead")
    s.at(40)
    s.shot("forty")
    s.at(120)
    s.shot("two-minutes")
    s.key("ESC")
    s.wait(3)
    s.quit()
    return s


def free_setup(name, you, enemy, level=None):
    """the title's free war, set up by clicks: rows 0 and 1 step through the sides (the two must differ), row 3 steps the
    computer level (normal, hard, let), Start is row 4. Sides: 0 Quorum, 1 Mandate, 2 Remnant. Levels: 0 let, 1 normal, 2 hard."""
    s = Script(name)
    s.wait(5)
    s.click(100, 120)                            # title: free war (row 1)
    s.wait(3)
    a, b = 0, 1
    while a != you:
        s.click(160, 54)                         # setup row 0 (you)
        a = (a + 1) % 3
        if a == b:
            b = (b + 1) % 3
        s.wait(3)
    while b != enemy:
        s.click(160, 70)                         # setup row 1 (against)
        b = (b + 1) % 3
        if b == a:
            b = (b + 1) % 3
        s.wait(3)
    if level is not None:
        lv = 1                                   # the setup starts at normal
        while lv != level:
            s.click(160, 102)                    # setup row 3: the computer level
            lv = (lv + 1) % 3
            s.wait(3)
    s.click(160, 118)                            # Start
    s.wait(3)
    s.war_begins()
    return s


def give_up(s, tag, rows_before_give):
    """Esc with nothing chosen opens the war menu (go on, [the task,] give up); DOWN the given number of times, Enter gives up:
    the war is lost, the end screen shows, Enter closes it"""
    s.key("ESC")
    s.wait(3)
    s.shot(f"{tag}-warmenu")
    for _ in range(rows_before_give):
        s.key("DOWN")
        s.wait(2)
    s.key("ENTER")
    s.wait(5)
    s.shot(f"{tag}-end")
    s.key("ENTER")
    s.wait(3)


def free_lost(you, enemy, level=None):
    """a free war lost by giving up after two minutes (the war menu's give up is its second row)"""
    s = free_setup(f"free-lost-{'quorum mandate remnant'.split()[you]}", you, enemy, level)
    s.at(60)
    s.shot("one-minute")
    s.at(120)
    s.shot("two-minutes")
    give_up(s, "free-lost", 1)
    s.quit()
    return s


def free_army(you, enemy, level):
    """a free war the army loses: the build of quorum_game (Quorum only), then the army (chosen by a box at home) is sent to the
    enemy's core again and again, a minute apart. The win is not reached: at 6 minutes the army leaves home and the core falls
    at about 8 minutes (the picture 'end' shows Nederlag). The script keeps going to 40 minutes for the record."""
    s = free_setup(f"free-army-{'quorum mandate remnant'.split()[you]}", you, enemy, level)
    quorum_game(s)                               # the build (its own picture at 6 minutes and the attack order)
    for sec in range(370, 40 * 60, 60):
        s.at(sec)
        s.drag(0, 24, 240, 190)                  # box: every unit of ours on the screen at home
        s.wait(3)
        s.key("a")
        s.minimap(26, 27)                        # the Mandate's base: the view goes there
        s.map_click(27, 28)                      # its core: the army attacks
        s.wait(3)
        s.shot("army")
        s.minimap(13, 6)                         # home again for the next box
        s.wait(3)
    s.shot("end")
    s.quit()
    return s


def menu_pages():
    """the title's rows in Danish and English: the free war setup (Danish), Watch two computers, the sound row (one step),
    the advice row (off, then on again)"""
    s = Script("menu")
    s.wait(5)
    s.click(100, 131)                            # title: Se to computere (row 2)
    s.wait(3)
    s.shot("watch-da")
    s.key("ESC")
    s.wait(3)
    s.click(100, 164)                            # title: Lyd (row 5): one step down
    s.wait(3)
    s.shot("sound-da")
    s.click(100, 175)                            # title: Råd (row 6): off
    s.wait(3)
    s.shot("advice-off-da")
    s.click(100, 175)                            # on again
    s.wait(3)
    s.click(100, 109)                            # campaign (row 0)
    s.wait(3)
    s.shot("campaign-da")
    s.key("ESC")
    s.wait(3)
    s.click(100, 120)                            # free war (row 1)
    s.wait(3)
    s.shot("free-setup-da")
    s.key("ESC")
    s.wait(3)
    s.quit()
    return s


if __name__ == "__main__":
    if sys.argv[1:] == ["run"]:
        exe = ROOT / "pc" / "built" / ("head.exe" if os.name == "nt" else "head")
        sys.exit(1 if run_all(str(exe)) else 0)
    core, missions = write_all()
    for s in core:
        print(HERE / f"{s.name}.txt")
    print(f"{len(missions)} mission scripts in {OUT_DIR}")
