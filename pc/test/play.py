#!/usr/bin/env python3
"""Writes the scripts that play the PC game the way a person does: pc/head.c's commands, a game clock, pictures every 30 s.
  python pc/test/play.py            writes pc/test/*.txt (the scripts CI plays with pc/built/head.exe, see docs/PC.md)
The clock: a picture is 20 ms, a game tick 100 ms at speed 1, so 50 pictures are one game second from the start of the war.
A click takes 4 pictures (move, press, release, pause), a key 1, a move 1. The pictures are named by the game time:
test-results/pc/<name>-<m>m<ss>s.png. Layout facts used here are read from pc/hand.c, pc/view.c and pc/game.c:
  the title menu rows at y 100 + 9 i (pc/game.c title: m_top 100, m_row 9), a click at y 104 + 9 i (campaign row 1 at y 113, free
  war row 2 at y 122, watch row 3 at y 131, load row 4 at y 140, how to play row 5 at y 149, language row 6 at y 158, sound row 7
  at y 167, advice row 8 at y 176); the menus below it at y 54 + 16 i (the free war's Start is row 4, y 118); the campaign's sides at y 54 + 34 i (a line under each side);
  the panel: list cells 38 x 42 from x 241 (second column 281), y 116 (+42 a row), two rows shown; a name, the picture, the price below it;
  the map: tile (x, y) is 16 dots at (16x - cam_x, 8 + 16y - cam_y); cam is 0,0 while the core is in the corner;
  the small map: tile (x, y) at (248 + 2x, 10 + 2y); a click there centres the camera on that tile (view_look)."""
import os
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
OUT = Path("test-results/pc")                    # the pictures the scripts write (test-results/ is ignored by git)
TILES_W, TILES_H = 32, 32
TITLE_UP = 8                                    # the title of the program with the Together row; tools/same_war.py sets 0
VIEW_W, VIEW_H = 15, 12                          # tiles on the map window
LIST_UP, LIST_DOWN = (315, 78), (315, 113)       # the panel's list: its two arrow buttons (pc/hand.c list_arrow), a row a click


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

    def shot_menu(self, tag):
        """a picture of a title, side or setup page: the pointer is parked at (30, 190), off the boxes and the words"""
        self.move(30, 190)
        self.shot(tag)

    def park(self):
        """the pointer is parked in the empty side panel, off the box and the words of the map (in the game)"""
        self.move(300, 105)

    def quit(self):
        self.lines.append("quit")

    # ---- the pointer and the keys: each one a picture or more ----
    def move(self, x, y):
        self.lines.append(f"move {x} {y}")
        self.frame += 1

    def click(self, x, y):
        self.lines.append(f"click {x} {y}")
        self.frame += 4

    def title(self, y):
        """a click on a row of the title. y: the row's middle where the title has ten rows (the release, DOS); with the Together row
        (Windows, Linux) every row above it stands TITLE_UP dots higher"""
        self.click(100, y - TITLE_UP)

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
        """the panel's list: item 0 is the first cell; the list scrolls a row for each click on its arrows"""
        row = index // 2
        if row - self.list_top >= 2:
            while row - self.list_top >= 2:
                self.click(*LIST_DOWN)
                self.list_top += 1
                self.wait(2)
        if row < self.list_top:
            while row < self.list_top:
                self.click(*LIST_UP)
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
    s.title(122)                            # title: free war (row 1)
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
    s.title(113)                            # title: campaign (row 0)
    s.wait(3)
    s.click(160, 54 + 34 * side)                 # the sides: row side (each side has a line under it: 34 dots)
    s.wait(3)
    s.click(160, 54 + 16 * k)                    # the missions: row k
    s.wait(3)
    s.key("ESC")                                 # leave the briefing: the war begins
    s.wait(3)
    s.war_begins()
    s.shot("start")
    if ending in ("time", "retry"):
        s.at(725)
        s.shot("time-out")                       # the words of the loss on the screen
        s.key("ENTER")                           # the words close; then the end box comes
        s.wait(6)
        if ending == "retry":
            s.shot("defeat-box")
            s.key("ENTER")                       # Try again is the first row that may be picked: the war begins again
            s.wait(5)
            s.shot("retry-start")
            s.quit()
            return s
        s.shot("defeat-box")                     # the reason (Time is up.), Try again, To missions
        s.key("ESC")                             # To missions: the list, after the defeat story
        s.wait(3)
        s.quit()
        return s
    for sec in (30, 60, 90, 120):
        s.at(sec)
        s.shot("war")
    if ending == "give":
        give_up(s, "mission-give", 5)            # the mission's war menu: go on, the task, save, load, leave the war, give up
    s.quit()
    return s


def save_for(side, k, lang=1):
    """the progress file of a run: the intro seen, the language, and every mission of this side before k won"""
    won = "".join(f"won {side} {j}\n" for j in range(k))
    return f"lang {lang}\nvol 0\nintro 1\n{won}"


def free_start(s):
    """the title's free war with the setup as it stands (Quorum against Mandate) and the war begun"""
    s.wait(5)
    s.title(122)                            # title: free war (row 2)
    s.wait(3)
    s.click(160, 118)                            # setup: Start
    s.wait(3)
    s.move(300, 190)                             # the pointer off the lists, so the keys pick the row
    s.war_begins()


def saves_pages(name, lang):
    """the saves in Danish (lang 1) or English (lang 0), with pictures: the war menu, the place lists for Save and for Load in a war
    (the places with side, war, game time and date), the two-minute save (NOXAUTO), a war given up, the title with Continue and Load,
    Load on the title, and Load in a war that is going on. Each picture is looked at at 3x."""
    s = Script(name)
    free_start(s)
    s.wait(100)
    s.key("ESC")                                 # the war menu: go on, task (none in a free war), save, load, leave the war, give up
    s.wait(3)
    s.shot("war-menu")
    s.key("DOWN")
    s.key("ENTER")                               # Save: the places
    s.wait(3)
    s.shot("save-places-empty")
    s.key("ENTER")                               # into place 1
    s.wait(4)
    s.shot("saved-place-1")
    s.key("ESC")
    s.wait(3)
    s.key("DOWN")
    s.key("ENTER")                               # Save again: place 1 holds a war now
    s.wait(3)
    s.shot("save-places-one")
    s.key("DOWN")
    s.key("ENTER")                               # into place 2
    s.wait(4)
    s.shot("saved-place-2")
    s.key("ESC")
    s.wait(3)
    s.key("DOWN")
    s.key("DOWN")
    s.key("ENTER")                               # Load in this war: the places
    s.wait(3)
    s.shot("load-places-in-war")
    s.key("ESC")                                 # back to the war, nothing loaded
    s.wait(3)
    s.at(125)                                    # the two-minute save has been written by now (120 s of pictures)
    s.key("ESC")
    s.wait(3)
    s.key("DOWN")
    s.key("DOWN")
    s.key("ENTER")
    s.wait(3)
    s.shot("load-places-auto")
    s.key("ESC")
    s.wait(3)
    s.key("ESC")                                 # the war menu again
    s.wait(3)
    s.key("DOWN")
    s.key("DOWN")
    s.key("DOWN")
    s.key("DOWN")
    s.key("ENTER")                               # give up (Save, Load, Leave the war, then Give up): the free war's box (Tid, Bygget, Mistet, Fortsæt)
    s.wait(10)
    s.key("ESC")                                 # the box closes: the free war's setup
    s.wait(5)
    s.key("ESC")                                 # the setup closes: the title
    s.wait(5)
    s.shot("title-with-continue")
    s.title(140)                            # title: Load (row 4)
    s.wait(3)
    s.shot("title-load-places")
    s.key("DOWN")
    s.key("ENTER")                               # place 2, on the title
    s.wait(5)
    s.shot("loaded-from-title")
    s.key("ESC")                                 # the war menu in the loaded war
    s.wait(3)
    s.shot("loaded-war-menu")
    s.key("ESC")
    s.wait(3)
    s.quit()
    return s


def clock_pages(lang):
    """the clock of a mission with a hold (quorum-3: its clock says "Hold ud" / "Hold out"): at the start, at one minute on and
    in its last minute, where the clock is red. The mission is reached with the first two won (save_for)."""
    s = Script("clock-da" if lang == 1 else "clock-en")
    s.wait(5)
    s.title(113)                            # title: campaign (row 0)
    s.wait(3)
    s.click(160, 54)                             # the sides: the Quorum
    s.wait(3)
    s.click(160, 54 + 16 * 2)                    # the missions: quorum-3 (row 2)
    s.wait(3)
    s.key("ESC")                                 # leave the briefing: the war begins
    s.wait(3)
    s.war_begins()
    s.park()
    s.shot("start")
    s.at(60)
    s.park()
    s.shot("hold")
    s.at(545)
    s.park()
    s.shot("last-minute")
    s.quit()
    return s


def tag_pages(lang):
    """the name and the reason of a bulwark in the panel when the sand is short (Mandate-3, the vehicle bay built, the sand
    spent on two bulwarks): the two-line tag at the panel's edge, the reason in red. The plan's own lines run up to the bay's
    selection; the picture comes after the two clicks on the bulwark cell (cell 1 of the bay's list)."""
    s = Script("tag-da" if lang == 1 else "tag-en")
    lines = plan_script("tag", "mandate-3", campaign_setup(1, 2), lambda em: [])
    cut = lines.index("? own 12") + 2            # the bay is selected (own 12, wait 3)
    s.lines = lines[:cut]
    s.lines += ["click 300 132", "wait 3", "click 300 132", "wait 3",  # two bulwarks queued: 340 sand of 352 spent
                "move 300 150", "wait 3", "move 300 132", "wait 3",   # the pointer off the cell, then on it again
                f"shot {OUT.as_posix()}/{s.name}-bulwark-tag.png", "move 300 190", "wait 2", "quit"]
    return s


def places_pages(lang):
    """the frames of the mission's places: Quorum-3's goal (the exit, in our colour, blinking) seen from the small map, and
    Quorum-5's lose place (the south edge, in red) seen from the small map. A frame blinks 0.8 s on, 0.8 s off, so three
    pictures are taken a little apart and one of them shows it on."""
    out = []
    for name, k, tile in (("goal-quorum-3", 2, (27, 22)), ("lose-quorum-5", 4, (14, 30))):
        s = Script(f"{name}-da" if lang == 1 else f"{name}-en")
        s.lines = campaign_setup(0, k)
        s.lines += ["wait 20", f"click {248 + 2 * tile[0]} {10 + 2 * tile[1]}", "wait 3", "move 300 105", "wait 3"]
        for i in range(3):
            s.lines += ["wait 37", f"shot {OUT.as_posix()}/{s.name}-{i}.png"]
        s.lines.append("quit")
        out.append(s)
    return out


def leave_pages(lang):
    """Leave the war (a free war, Quorum against Mandate): Esc opens the war menu and Esc again goes on, so two Escapes do not end
    the war; the menu's Leave the war asks (the box); Esc in the box goes on; Save and leave goes to the title, and Continue
    (the title's first row) brings the war back; Leave ends it without a save. expect war | title fails the script when the
    war is not as said (pc/head.c)."""
    s = Script("leave-da" if lang == 1 else "leave-en")
    free_start(s)
    s.wait(200)
    s.key("ESC")                                 # the war menu opens
    s.wait(3)
    s.shot("war-menu")
    s.key("ESC")                                 # Esc again: the menu closes and the war goes on
    s.wait(3)
    s.lines.append("expect war")
    s.shot("two-escapes")
    s.key("ESC")                                 # the menu again: Save, Load, Leave the war (the third row), Give up
    s.wait(3)
    s.key("DOWN")
    s.key("DOWN")
    s.key("DOWN")
    s.key("ENTER")                               # Leave the war: the box asks
    s.wait(3)
    s.shot("leave-box")
    s.key("ESC")                                 # Esc in the box: go on
    s.wait(3)
    s.lines.append("expect war")
    s.key("ESC")
    s.wait(3)
    s.key("DOWN")
    s.key("DOWN")
    s.key("DOWN")
    s.key("ENTER")
    s.wait(3)
    s.key("UP")
    s.key("UP")                                  # Save and leave (the box's first row)
    s.key("ENTER")
    s.wait(10)
    s.lines.append("expect title")
    s.shot("after-save-and-leave")
    s.title(104)                            # title: Continue (row 0, y 100 to 108), the newest saved game
    s.wait(5)
    s.lines.append("expect war")
    s.shot("continued")
    s.key("ESC")
    s.wait(3)
    s.key("DOWN")
    s.key("DOWN")
    s.key("DOWN")
    s.key("ENTER")
    s.wait(3)
    s.key("UP")                                  # Leave: the war ends without a save
    s.key("ENTER")
    s.wait(10)
    s.lines.append("expect title")
    s.shot("left-without-save")
    s.quit()
    return s


def close_pages(lang):
    """the window's close in a war: the question comes up (the close command is the window's X), the picture of it, then Save and
    leave (UP twice, Enter): the program ends with the war saved (the script's exit is 0)"""
    s = Script("close-da" if lang == 1 else "close-en")
    free_start(s)
    s.wait(200)
    s.lines.append("close")
    s.wait(5)
    s.shot("close-box")
    s.key("UP")
    s.key("UP")
    s.key("ENTER")
    s.wait(5)
    s.quit()
    return s


CORE_SAVE = {"clock-da": save_for(0, 2, 1), "clock-en": save_for(0, 2, 0),
             "close-da": "lang 1\nvol 0\nintro 1\n", "close-en": "lang 0\nvol 0\nintro 1\n",
             "leave-da": "lang 1\nvol 0\nintro 1\n", "leave-en": "lang 0\nvol 0\nintro 1\n",
             "tag-da": save_for(1, 2, 1), "tag-en": save_for(1, 2, 0),
             "goal-quorum-3-da": save_for(0, 2, 1), "goal-quorum-3-en": save_for(0, 2, 0),
             "lose-quorum-5-da": save_for(0, 4, 1), "lose-quorum-5-en": save_for(0, 4, 0),
             "saves-da": "lang 1\nvol 0\nintro 1\n", "saves-en": "lang 0\nvol 0\nintro 1\n",
             "saves-damaged-da": "lang 1\nvol 0\nintro 1\n"}
# files a script's data folder gets before it runs: a damaged save for the damaged-file picture
CORE_FILES = {"saves-damaged-da": {"NOX1.SAV": b"MNSV\x01\x00" + bytes(range(64)) + b"not a save"}}


def damaged_pages():
    """a damaged NOX1.SAV in a war: the Save list says the place is broken, and Load picks it and says why it is not loaded
    (Danish). Continue and Load stay dim on the title with no whole save."""
    s = Script("saves-damaged-da")
    free_start(s)
    s.wait(20)
    s.key("ESC")
    s.wait(3)
    s.key("DOWN")
    s.key("ENTER")                               # Save: place 1 is broken
    s.wait(3)
    s.shot("damaged-places-save")
    s.key("ESC")
    s.wait(3)
    s.key("ESC")
    s.wait(3)
    s.key("DOWN")
    s.key("DOWN")
    s.key("ENTER")                               # Load: place 1 is picked
    s.wait(3)
    s.shot("damaged-places-load")
    s.key("ENTER")
    s.wait(4)
    s.shot("damaged-sentence")
    s.key("ENTER")
    s.wait(3)
    s.quit()
    return s


# ---- the holds (docs/MULTIPLAYER.md, "What changes in the game" 2): our orders wait for the engine's answer. The game is paused
# (p) in these scripts, so the sand does not change under the checks: a pause still runs the steps, so the answers come.
# head's checks: sand (the sand shown: the core's less what waits hold), core, waits, pale (houses drawn pale), says (a message
# word); lead N is the engine's lead (an order is carried out N steps after it is given; alone it is 0).

def panel_item(s, index):
    """a click on the panel's cell of item index (no choice: the list of what may be built, two cells a row)"""
    s.click(260 + 40 * (index % 2), 136 + 42 * (index // 2))


def tile_at(s, x, y):
    """a click on the middle of a tile, with the camera in the corner (as the free war starts)"""
    s.click(16 * x + 8, 16 * y + 8)


def check(s, *words):
    s.lines.append("check " + " ".join(str(w) for w in words))


def holds_start(name):
    s = Script(name)
    free_start(s)                                # the free war (Quorum against Mandate) begun, the pointer off the lists
    s.key("p")                                   # pause: the sand stands still, the engine's steps go on
    s.wait(3)
    s.lines.append("set sand 400")               # the core's sand for this test (the start gives 400 as well)
    return s


def holds_pale():
    """a house stands pale for its lead's steps (8), the sand shown is the same before and after its answer"""
    s = holds_start("holds-pale")
    s.lines.append("lead 8")
    panel_item(s, 1)                             # mast (50 sand)
    tile_at(s, 6, 6)
    s.wait(2)
    check(s, "waits", 1)
    check(s, "pale", 1)
    check(s, "sand", 350)
    s.shot("pale-waiting")
    s.wait(30)                                   # 0.6 s: six steps; the lead is eight
    check(s, "waits", 1)
    check(s, "sand", 350)
    s.lines.append("until waits 0")              # the answer: the house is begun
    check(s, "pale", 0)
    check(s, "core", 350)
    check(s, "sand", 350)
    check(s, "waits", 0)
    s.shot("pale-begun")
    s.quit()
    return s


def holds_clicks():
    """three quick clicks on a unit with sand for two: two are ordered, the third says too little sand at the click"""
    s = holds_start("holds-clicks")
    s.key("p")                                   # the game goes on: a hive, to make motes in
    panel_item(s, 3)                             # hive (150 sand)
    tile_at(s, 6, 6)
    s.wait(1000)                                 # 20 s: it stands
    s.key("p")
    s.wait(3)
    s.lines.append("set sand 80")
    s.lines.append("lead 8")
    tile_at(s, 6, 6)                             # the hive chosen: its panel shows the motes (40 sand each)
    s.wait(3)
    panel_item(s, 0)
    s.wait(2)
    panel_item(s, 0)
    s.wait(2)
    panel_item(s, 0)
    s.wait(2)
    check(s, "waits", 2)
    check(s, "sand", 0)
    check(s, "says", "sand")
    s.shot("three-clicks")
    s.lines.append("until waits 0")
    check(s, "core", 0)
    check(s, "sand", 0)
    check(s, "waits", 0)
    s.quit()
    return s


def holds_houses():
    """two quick houses with sand for two, and a third that says too little sand at its click; two pale houses at once"""
    s = holds_start("holds-houses")
    s.lines.append("set sand 100")
    s.lines.append("lead 8")
    panel_item(s, 1)                             # mast (50)
    tile_at(s, 6, 6)
    s.wait(2)
    panel_item(s, 1)
    tile_at(s, 3, 6)                             # the second mast, beside the first (not on sand: a mast may stand on the ground)
    s.wait(2)
    check(s, "waits", 2)
    check(s, "pale", 2)
    check(s, "sand", 0)
    panel_item(s, 2)                             # petals (80): no sand left for it
    tile_at(s, 9, 6)
    s.wait(3)
    check(s, "waits", 2)
    check(s, "says", "sand")
    s.shot("two-pale")
    s.lines.append("until waits 0")
    check(s, "pale", 0)
    check(s, "core", 0)
    check(s, "sand", 0)
    s.quit()
    return s


def holds_refused():
    """a house whose sand goes meanwhile is refused at its answer: the reason is said, and the held price goes back"""
    s = holds_start("holds-refused")
    s.lines.append("set sand 60")
    s.lines.append("lead 8")
    panel_item(s, 1)                             # mast (50): held
    tile_at(s, 6, 6)
    s.wait(2)
    check(s, "sand", 10)
    s.lines.append("set sand 20")                # the core's sand drops while the order waits
    s.wait(2)
    check(s, "sand", 0)
    s.lines.append("until waits 0")              # refused: the reason, and the sand shown is the core's again
    check(s, "says", "sand")
    check(s, "core", 20)
    check(s, "sand", 20)
    check(s, "pale", 0)
    s.quit()
    return s


def holds_save():
    """a save with a click just before it keeps the click (one step runs first); a load with orders waiting carries none"""
    s = holds_start("holds-save")
    panel_item(s, 1)                             # mast (50): ordered at the lead of 0, carried out at the next step
    tile_at(s, 6, 6)
    s.move(300, 190)                             # the pointer off the menu's box, which the map under it would light
    s.key("ESC")                                 # the war menu, at once: Save, place 1
    s.wait(3)
    s.key("DOWN")
    s.key("ENTER")
    s.wait(3)
    s.key("ENTER")
    s.wait(4)
    check(s, "waits", 0)
    check(s, "pale", 0)
    check(s, "core", 350)
    s.lines.append("lead 8")
    panel_item(s, 1)                             # a second mast, which waits eight steps
    tile_at(s, 9, 6)
    s.wait(2)
    check(s, "waits", 1)
    check(s, "pale", 1)
    s.move(300, 190)                             # the pointer off the menu's box again
    s.key("ESC")                                 # the war menu: Load, place 1
    s.wait(3)
    s.key("DOWN")
    s.key("DOWN")
    s.key("ENTER")
    s.wait(3)
    s.key("ENTER")
    s.wait(5)
    s.lines.append("until waits 0")              # the loaded war's own pause order is answered at its first step
    check(s, "pale", 0)                          # the loaded war carries none of the waiting houses
    check(s, "pale", 0)
    check(s, "core", 350)
    s.shot("loaded")
    s.quit()
    return s


def holds_pages():
    return [holds_pale(), holds_clicks(), holds_houses(), holds_refused(), holds_save()]


# ---- the player is slot 1 (docs/MULTIPLAYER.md, "What changes in the game" 3): the same free war for slot 0 and slot 1. The
# head's "me N" makes our side slot N (the computer has the other); its commands find our things by slot (own, own unit, the
# checks, the sand). The war is played the way a player plays it: a hive, motes, a box is not needed (a mote is chosen by its
# click), an order by the right button, then the computer's attack shows the alarm, and the enemy's core is given up (give
# enemy: the test's own shortcut) so that the victory comes.

def me_war(slot):
    """the free war (Quorum against Mandate) with the player in slot `slot`: our core on the window, our sand (slot's own, the
    other slot's is 400 at the start), a hive and a mote of ours, an order that moves the mote, the alarm, and the victory"""
    s = Script(f"free-me-{slot}")
    s.wait(5)
    s.title(122)                            # title: free war (row 2)
    s.wait(3)
    s.lines.append(f"me {slot}")                 # our side is slot N: the start corner, the sand and the clicks are ours
    s.click(160, 118)                            # setup: Start
    s.wait(3)
    s.war_begins()
    s.move(300, 190)                             # the pointer off the lists, so the keys pick the row
    s.wait(3)
    s.lines.append("check view own 0")           # our core is on the window: the camera starts on it
    s.lines.append("set sand 300")               # our sand is slot N's: the shown sand must be this, not the other slot's 400
    s.wait(2)
    s.lines.append("check sand 300")
    s.lines.append("check core 300")
    hive = (6, 6) if slot == 0 else (23, 24)     # a spot near our core, on either corner (not on the sand)
    panel_item(s, 3)                             # hive (150 sand)
    s.lines.append(f"tile {hive[0]} {hive[1]}")
    s.wait(1000)                                 # 20 s: it stands
    s.lines.append("own 3")                      # our hive: its panel (motes, 40 sand each)
    s.wait(3)
    panel_item(s, 0)                             # a mote
    s.wait(900)                                  # the mote stands
    s.lines.append("own unit 0")                 # a click on our mote chooses it
    s.wait(3)
    s.lines.append("check chosen 1")
    target = (12, 12) if slot == 0 else (18, 18)
    s.lines.append(f"rtile {target[0]} {target[1]}")   # the right button: an order, the mote goes there
    s.lines.append(f"until near 3 0 {target[0]},{target[1]}")
    s.shot("mote-moved")
    near = (target[0] + 2, target[1])
    s.lines.append(f"put 7 {near[0]} {near[1]}")  # a Mandate trooper of the computer's, two tiles from our mote: it shoots
    s.lines.append("until says Angreb")          # the computer's attack on us: the alarm on the map ("Angreb fra øst!", Danish)
    s.shot("alarm")
    s.lines.append("give enemy")                 # the computer gives up: our side has won
    s.lines.append("until won")
    s.wait(170)                                  # the end box comes after its 3 s
    s.shot("victory")
    s.key("ENTER")
    s.wait(3)
    s.quit()
    return s


def together_pages():
    """the Together pages in both languages with no net: the title's Together row, the make and the join pages, the join's letters
    (a 0 and an O are told, Enter with too few letters is told), the join; the relay on port 9 refuses the line, so the end's page
    shows its words. Both languages: the title's language row switches between the two in the same script."""
    s = Script("together")
    s.wait(5)
    for tag in ("first", "second"):
        s.title(185)                        # title: Together (row 9)
        s.wait(3)
        s.shot_menu(f"together-{tag}")
        s.click(100, 54)                         # Make a room (row 0): the line is refused
        s.wait(300)
        s.shot_menu(f"over-make-{tag}")
        s.key("ESC")
        s.wait(3)
        s.click(100, 70)                         # Join with a code (row 1)
        s.wait(3)
        s.shot_menu(f"join-{tag}-empty")
        s.key("ENTER")                           # Join with no letters: told
        s.wait(3)
        s.shot_menu(f"join-{tag}-none")
        s.key("O")                               # O is not in a code: told
        s.wait(3)
        s.shot_menu(f"join-{tag}-bad")
        s.key("A")
        s.key("B")
        s.key("C")
        s.wait(3)
        s.shot_menu(f"join-{tag}-letters")
        s.key("BACK")
        s.key("1")
        s.key("C")
        s.key("D")
        s.key("E")
        s.key("F")
        s.wait(3)
        s.shot_menu(f"join-{tag}-six")
        s.key("ENTER")                           # Join: refused by the line
        s.wait(300)
        s.shot_menu(f"over-join-{tag}")
        s.key("ESC")
        s.wait(3)
        s.key("ESC")                             # back to the title
        s.wait(3)
        s.title(158)                        # title: language (row 6): the other language
        s.wait(3)
    s.quit()
    return s

def generated():
    """the scripts that are written and run: the core ones (pc/test/NAME.txt), the free wars, then the missions and their endings"""
    core = [
        saves_pages("saves-da", 1), saves_pages("saves-en", 0), damaged_pages(),
        quorum_game(free_war("free-quorum", 0)),
        menus_both_languages(),
        together_pages(),
        menu_pages(),
        keys_test(),
        howto_pages(),
        remnant_war(),
        clock_pages(1), clock_pages(0),
        tag_pages(1), tag_pages(0),
        leave_pages(1), leave_pages(0), close_pages(1), close_pages(0),
        *places_pages(1), *places_pages(0),
        signs_war(1), signs_war(0),
        free_lost(0, 1), free_lost(1, 0), free_lost(2, 0),
        free_army(0, 1, 0),
        *holds_pages(),
        me_war(0), me_war(1),
    ]
    missions = []
    for side in range(3):
        for k in range(6):
            missions.append(mission(side, k))
            if k < 2:
                missions.append(mission(side, k, "give"))
    missions.append(mission(0, 0, "time"))
    missions.append(mission(0, 0, "time", lang=0))
    missions.append(mission(0, 0, "retry"))
    for side in range(3):                        # the first mission of each side in English (the save file's language 0)
        missions.append(mission(side, 0, "survive", lang=0))
    missions.extend(win_scripts())               # the plans that win (their own save files)
    missions.extend(idle_scripts())              # every mission lost by doing nothing: the reason in the box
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
    """every script of pc/test/*.txt and every mission ending, each with its own data folder and a fresh save file; the scripts run
    side by side (four at a time). Returns the number that did not run to the end."""
    import shutil
    import subprocess
    import os
    from concurrent.futures import ThreadPoolExecutor
    data = ROOT / "pc" / "built" / "MARENOX.DAT"
    core, missions = write_all()
    jobs = []
    for txt in sorted(HERE.glob("*.txt")):
        jobs.append((txt, txt.stem, CORE_SAVE.get(txt.stem, "")))
    for s in missions:
        if isinstance(s, PlanScript):
            save = s.save
        else:
            side_k = s.name.split("-")
            side = "quorum mandate remnant".split().index(side_k[1])
            k = int(side_k[2]) - 1
            save = save_for(side, k, 0 if s.name.endswith("-en") else 1)
        jobs.append((OUT_DIR / f"{s.name}.txt", s.name, save))

    def one(job):
        script, name, save = job
        d = ROOT / "test-results" / "pc" / "data" / name
        d.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(data, d / "MARENOX.DAT")
        if (d / "MARENOX.SAV").exists():
            (d / "MARENOX.SAV").unlink()
        if save:
            (d / "MARENOX.SAV").write_text(save, encoding="ascii")
        for fname, blob in CORE_FILES.get(name, {}).items():
            (d / fname).write_bytes(blob)
        env = dict(os.environ, NOX_DATA=str(d), NOX_RELAY="ws://127.0.0.1:9")   # nothing listens on port 9: the line is refused, no net
        r = subprocess.run([head, str(script)], env=env, cwd=str(ROOT), capture_output=True, text=True, timeout=120)
        return r.returncode == 0 and "the script says" not in r.stdout, name, r.stdout.strip()[:200]

    with ThreadPoolExecutor(max_workers=4) as pool:
        results = list(pool.map(one, jobs))
    bad = 0
    for ok, name, out in results:
        bad += 0 if ok else 1
        print(("ok  " if ok else "FAIL"), name, out)
    print(f"{len(jobs) - bad} of {len(jobs)} scripts ran to the end")
    return bad


ROOT = HERE.parent.parent
OUT_DIR = ROOT / "test-results" / "pc" / "scripts"


def menus_both_languages():
    """the title, the campaign list and the free setup in Danish, then switched to English: the war menu in English too"""
    s = Script("menu-languages")
    s.wait(5)
    s.shot_menu("title-da")
    s.title(158)                            # title: Sprog (row 4) switches to English
    s.wait(3)
    s.shot_menu("title-en")
    s.title(113)                            # campaign
    s.wait(3)
    s.shot_menu("sides-en")
    s.click(160, 54)                             # Quorum
    s.wait(3)
    s.shot_menu("missions-en")
    s.key("ESC")
    s.wait(2)
    s.key("ESC")
    s.wait(2)
    s.title(122)                            # free war (row 1)
    s.wait(3)
    s.shot_menu("setup-en")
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
    Page Up and Page Down turn the panel's list. Free war: hive, two watchers (orderable), then the keys."""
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
    s.wait(3)                                    # the howto and the README say so too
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
    s.key("DOWN")                                # over the panel too: the arrows move the map
    s.key("UP")
    s.key("PGDN")                                # the list goes by pages
    s.key("PGUP")
    s.wait(3)
    s.shot("keys-done")
    s.key("ESC")
    s.wait(3)
    s.at(120)
    s.shot("end")
    s.quit()
    return s


def howto_pages():
    """the title's How to play in Danish, then English: seven pages each, Right turns a page, Enter after the last closes it;
    the advice switch (row 6) turns off and on again"""
    s = Script("howto")
    s.wait(5)
    s.title(149)                            # title: How to play (row 3)
    s.wait(3)
    s.shot_menu("howto-da-1")
    for i in range(2, 8):
        s.key("RIGHT")
        s.wait(3)
        s.shot_menu(f"howto-da-{i}")
    s.key("ENTER")                               # the last page: closes
    s.wait(3)
    s.title(158)                            # title: Sprog (row 4) to English
    s.wait(3)
    s.title(149)                            # How to play, in English
    s.wait(3)
    s.shot_menu("howto-en-1")
    for i in range(2, 8):
        s.key("RIGHT")
        s.wait(3)
        s.shot_menu(f"howto-en-{i}")
    s.key("ESC")                                 # back to the title
    s.wait(3)
    s.title(176)                            # Advice (row 6): off
    s.wait(3)
    s.shot_menu("title-advice-off")
    s.quit()
    return s


def signs_war(lang=1):
    """the signs in a free war (Quorum against Mandate) in Danish or English: the night line at the start, the pointer on a
    panel cell (its line says what it is for), a build placed, a click off the green squares (the line says why)"""
    s = Script("signs-da" if lang == 1 else "signs-en")
    s.wait(5)
    if lang == 0:
        s.title(158)                        # title: Sprog (row 4) switches to English
        s.wait(3)
    s.title(122)                            # title: free war (row 1)
    s.wait(3)
    s.click(160, 118)                            # setup: Start (Quorum against Mandate, the first map)
    s.wait(3)
    s.war_begins()
    s.wait(200)
    s.move(262, 130)
    s.wait(3)
    s.shot("hover")
    s.item(1)                                    # the Mast (50 sand: the bank has 400, the Core needs 500)
    s.wait(3)
    s.move(120, 100)
    s.wait(3)
    s.shot("placing")
    s.click(220, 170)                            # far off the green squares: the line says why
    s.wait(3)
    s.shot("off-green")
    s.quit()
    return s


def remnant_war():
    """a free war as the Remnant (you: two clicks on row 0 of the setup; the Quorum is the enemy): the start, the advice line,
    a click on the minehead, the view at 40 s and at 2 minutes"""
    s = Script("remnant-war")
    s.wait(5)
    s.title(122)                            # title: free war (row 1)
    s.wait(3)
    s.click(160, 54)                             # setup row 0 (you): Mandate, then Remnant
    s.wait(3)
    s.click(160, 54)
    s.wait(3)
    s.click(160, 102)                            # setup row 3: computer level, normal to hard
    s.wait(2)
    s.shot_menu("setup-remnant")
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
    s.title(122)                            # title: free war (row 1)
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
    """Esc with nothing chosen opens the war menu (go on, [the task,] save, load, leave the war, give up); DOWN the given number of times, Enter gives up:
    the war is lost, the end screen shows, Enter closes it"""
    s.move(300, 190)                             # the pointer off the menu first: a pointer on a row picks it (hover) when the menu opens
    s.wait(2)
    s.key("ESC")
    s.wait(3)
    s.shot(f"{tag}-warmenu")
    for _ in range(rows_before_give):
        s.key("DOWN")
        s.wait(2)
    s.key("ENTER")
    s.wait(160)                                  # the end box comes 3 s after the give up (G_END_MS)
    s.shot(f"{tag}-end")
    s.key("ENTER")
    s.wait(3)


def free_lost(you, enemy, level=None):
    """a free war lost by giving up after two minutes (the war menu's give up is its fifth row: go on, save, load, leave the war, give up)"""
    s = free_setup(f"free-lost-{'quorum mandate remnant'.split()[you]}", you, enemy, level)
    s.at(60)
    s.shot("one-minute")
    s.at(120)
    s.shot("two-minutes")
    give_up(s, "free-lost", 4)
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
    s.title(131)                            # title: Se to computere (row 2)
    s.wait(3)
    s.shot_menu("watch-da")
    s.key("ESC")
    s.wait(3)
    s.title(167)                            # title: Lyd (row 5): one step down
    s.wait(3)
    s.shot_menu("sound-da")
    s.title(176)                            # title: Råd (row 6): off
    s.wait(3)
    s.shot_menu("advice-off-da")
    s.title(176)                            # on again
    s.wait(3)
    s.title(113)                            # campaign (row 0)
    s.wait(3)
    s.shot_menu("campaign-da")
    s.key("ESC")
    s.wait(3)
    s.title(122)                            # free war (row 1)
    s.wait(3)
    s.shot_menu("free-setup-da")
    s.key("ESC")
    s.wait(3)
    s.quit()
    return s


# ---- the plans of missions/*.toml: the play lists, followed by the headless program ----
# Each list of a mission's "play" becomes script lines: a click on the panel's cell (the list as pc/hand.c shows it), a click on
# the ground (tile X Y), a click on a unit by its name (unit TAG), a click on a building (own KIND); the conditions of "until" are the
# head's (pc/head.c, holds). Orders that a mouse cannot give at once are the core's: army (every fighter), group (every unit of a
# kind) and hunt army. The lists run side by side in time: each step goes to the script at its time (wait N is absolute, as in
# core/missions.py), a list's steps keep their order.
import re
import tomllib

MISSIONS = ROOT / "missions"
SIDE_NAMES = ["quorum", "mandate", "remnant"]
INF = float("inf")


def core_table(name):
    """a table of core/tables.c, by its name, as a list of numbers"""
    text = (ROOT / "core" / "tables.c").read_text(encoding="utf-8")
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    text = re.sub(r"//[^\n]*", "", text)
    m = re.search(r"const \w+(?: char)? " + name + r"\[[^\]]*\] = \{(.*?)\};", text, re.S)
    return [int(v) for v in re.findall(r"-?\d+", m.group(1))]


def core_kinds():
    """the kinds of core/tables.h: units and houses by name (lower case), as numbers"""
    text = (ROOT / "core" / "tables.h").read_text(encoding="utf-8")
    d = {n: int(v) for n, v in re.findall(r"#define NOX_([UB]_\w+) (\d+)", text)}
    return ({n[2:].lower(): v for n, v in d.items() if n.startswith("U_")},
            {n[2:].lower(): v for n, v in d.items() if n.startswith("B_")})


UNITS, HOUSES = core_kinds()
U_SIDE, B_SIDE = core_table("nox_u_side"), core_table("nox_b_side")
MADE_AT, U_SAND, U_HELIUM = core_table("nox_u_made_at"), core_table("nox_u_sand"), core_table("nox_u_helium")
DAMAGE = core_table("nox_u_damage")
MODE_WORDS = ("move", "attack")


class Plan:
    """one mission: its names (the tags, in the order of its timetable), places, what may be built and made"""

    def __init__(self, name):
        self.name = name
        self.m = tomllib.loads((MISSIONS / f"{name}.toml").read_text(encoding="utf-8"))
        self.side = SIDE_NAMES.index(name.split("-")[0])
        self.tags = [w[-1] for w in (ln.split("#")[0].split() for ln in self.m["timetable"].strip().split("\n")) if "as" in w]
        self.places = self.m.get("places", {})
        self.may_build = [HOUSES[w] for w in self.m.get("buildings", [])]
        self.may_make = [UNITS[w] for w in self.m.get("units", [])]

    def spot(self, w):
        if w.startswith("@"):
            return tuple(self.places[w[1:]])
        x, y = (int(v) for v in w.split(","))
        return x, y

    def tag(self, w):
        return self.tags.index(w)

    def mask(self, names):
        return sum(1 << self.tag(n) for n in names)

    def panel_build(self):
        """the cells of the panel when nothing is chosen: the kinds of our side that may be built, in the order of the core"""
        return [k for k in range(24) if B_SIDE[k] == self.side and k in self.may_build]

    def panel_make(self, bk):
        """the cells of the panel when a building of kind bk is chosen"""
        return [u for u in range(18) if MADE_AT[u] == bk and u in self.may_make]

    def until(self, words):
        if words[0] == "over":
            return "over"
        if words[0] in ("time", "helium", "sand"):
            return f"{words[0]} {int(words[1])}"
        if words[0] == "houses":
            return f"houses {int(words[1])} {HOUSES[words[2]]}"
        if words[0] == "units":
            return f"units {int(words[1])} {UNITS[words[2]]}"
        if words[0] == "gone":
            return f"gone {int(words[1])} {self.mask(words[2:])}"
        if words[0] in ("free", "stand"):        # free N @place: no enemy within N tiles; stand N @place: one of ours within N
            x, y = self.spot(words[2])
            return f"{words[0]} {int(words[1])} {x},{y}"
        raise SystemExit(f"{self.name}: no until {' '.join(words)}")

    def compile(self, text):
        """the ops of one play list: (time, kind, args); time: the clock as the list has it when the op comes"""
        ops, clock = [], 0
        for raw in text.strip().split("\n"):
            w = raw.split("#")[0].split()
            if not w:
                continue
            if w[0] == "wait":
                clock = int(w[1])
                ops.append((clock, "time", clock))
            elif w[0] == "until":
                cond = self.until(w[1:])
                if cond == "over":
                    clock = INF
                ops.append((clock, "until", cond))
            elif w[0] == "build":
                ops.append((clock, "build", (HOUSES[w[1]], self.spot(w[2]))))
            elif w[0] == "field":
                ops.append((clock, "field", self.spot(w[1])))
            elif w[0] == "make":
                ops.append((clock, "make", (int(w[1]), UNITS[w[2]])))
            elif w[0] == "army":
                ops.append((clock, "army", (w[1], self.spot(w[2]))))
            elif w[0] == "send":
                ops.append((clock, "send", (w[1], w[2], self.spot(w[3]))))
            elif w[0] == "hunt":                 # hunt army NAME | hunt KIND NAME | hunt NAME NAME: the named enemy, shot by the ones
                if w[1] == "army":
                    ops.append((clock, "hunt", ("army", self.tag(w[2]))))
                elif w[1] in UNITS:
                    ops.append((clock, "hunt", ("kind", UNITS[w[1]], self.tag(w[2]))))
                else:
                    ops.append((clock, "hunt", ("unit", self.tag(w[1]), self.tag(w[2]))))
            elif w[0] == "again":
                ops.append((clock, "again", None))
            elif w[0] == "fire":
                ops.append((clock, "fire", (HOUSES[w[1]], self.spot(w[2]))))
            else:
                raise SystemExit(f"{self.name}: a play line the plan player does not know: {w[0]}")
        return ops


class Emitter:
    """writes the script lines of the merged ops, and keeps what the view shows: the choice and the panel's top row"""

    def __init__(self, name, out_prefix):
        self.name = name
        self.out = out_prefix
        self.lines = []
        self.sel = None                       # None, ("bld", kind) or ("units",)
        self.list_top = 0
        self.prefix = ""
        self.made = {}                        # the kind each building was last told to make

    def raw(self, text):
        self.lines.append(self.prefix + text)

    def deselect(self):
        if self.sel is not None:
            self.raw("key ESC")
            self.raw("wait 2")
            self.sel = None

    def cell(self, index, n):
        row, col = index // 2, index % 2
        top_max = max(0, (n + 1) // 2 - 2)
        if self.list_top > top_max:
            self.list_top = top_max
        if row - self.list_top >= 2 or row < self.list_top:
            while row - self.list_top >= 2:
                self.raw("click %d %d" % LIST_DOWN)
                self.list_top += 1
                self.raw("wait 2")
            while row < self.list_top:
                self.raw("click %d %d" % LIST_UP)
                self.list_top -= 1
                self.raw("wait 2")
        self.raw(f"click {260 + 40 * col} {132 + 42 * (row - self.list_top)}")
        self.raw("wait 2")

    def own(self, kind, optional=False):
        if self.sel != ("bld", kind):
            self.deselect()
            self.raw(f"own{'?' if optional else ''} {kind}")
            self.raw("wait 3")
            self.sel = ("bld", kind)

    def tile(self, x, y, right=False):
        self.raw(f"{'rtile' if right else 'tile'} {x} {y}")
        self.raw("wait 2")

    def shot(self, tag):
        self.raw(f"shot {self.out}/{self.name}-{tag}.png")

    def emit(self, op, plan):
        kind, args = op[1], op[2]
        if kind == "time":
            self.raw(f"until time {args}")
        elif kind == "until":
            self.raw(f"until {args}")
        elif kind == "build":
            k, (x, y) = args
            self.deselect()
            cells = plan.panel_build()
            self.cell(cells.index(k), len(cells))
            self.tile(x, y)
            self.raw("wait 4")               # the order is carried out at the next step (100 ms, 5 pictures): the plan's next line needs it
            self.sel = None
        elif kind == "field":
            host = HOUSES["hive"] if HOUSES["hive"] in plan.may_build else HOUSES["refinery"]
            self.own(host, optional=True)        # the plan's field: the hives and refineries we still have (none is no error)
            self.tile(*args)
        elif kind == "make":
            n, u = args
            bk = MADE_AT[u]
            self.own(bk)
            cells = plan.panel_make(bk)
            for _ in range(n):
                if U_SAND[u]:
                    self.raw(f"until sand {U_SAND[u]}")
                if self.made.get(bk, u) != u:    # a building makes one kind at a time: the queue must be empty first
                    self.raw(f"until queue {bk} 1")
                self.raw(f"until queue {bk} 2")
                self.made[bk] = u
                self.cell(cells.index(u), len(cells))
        elif kind == "army":
            mode, (x, y) = args
            self.raw(f"army {mode} {x} {y}")
        elif kind == "send":
            who, mode, (x, y) = args
            if who in UNITS:
                self.raw(f"group {UNITS[who]} {mode} {x} {y}")
            else:
                self.deselect()
                self.raw(f"unit {plan.tag(who)}")
                self.raw("wait 2")
                if mode == "attack":
                    self.raw("hold a")
                self.tile(x, y, right=True)
                if mode == "attack":
                    self.raw("free a")
                self.sel = ("units",)
        elif kind == "hunt":
            if args[0] == "army":
                self.raw(f"hunt army {args[1]}")
            else:
                self.raw(f"hunt {args[0]} {args[1]} {args[2]}")
        elif kind == "fire":
            k, (x, y) = args
            self.own(k)
            self.cell(0, 1)
            self.tile(x, y)
            self.sel = None
        else:
            raise SystemExit(f"op {kind}")


def recorded_ops(plan, seed=1):
    """the ops of the plan's lists in the order the core finishes them (core/missions.py, the same seed and loop as its test): each
    line is taken at the game time it is done (an until: when it holds), so a list that waits for a condition does not hold back
    the lists beside it, and what a line waits for was done before it. An 'again' list repeats as often as the sim does until the
    war is won or lost."""
    sim = sim_module()
    m = sim.Mission(plan.name)
    w = sim.War(m, seed)

    class Rec(sim.Play):
        def __init__(self, war, text, li):
            super().__init__(war, text)
            self.li = li

        def do(self, words):
            ok = super().do(words)
            if ok:                               # a line is done at the game time it returns true (an until: when it holds)
                self.rec.append((w.tick, self.li, " ".join(words)))
            return ok

    lists = []
    for li, text in enumerate(plan.m.get("play", [])):
        r = Rec(w, text, li)
        r.rec = []
        lists.append(r)
    while w.c.nox_winner() & 255 == 255 and w.tick < 2400 * 10:
        for r in lists:
            r.step()
        w.advance(5)
    out = []
    for r in lists:
        out.extend(r.rec)
    out.sort(key=lambda k: (k[0], k[1]))         # by time; a list's own lines keep their order (sort is stable)
    return out


def sim_module():
    """core/missions.py, the core's mission player, imported from its folder (it builds the core as a library on first use)"""
    import importlib.util
    spec = importlib.util.spec_from_file_location("nox_missions_sim", ROOT / "core" / "missions.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def merged_ops(plan, shots=()):
    """the ops of the mission's lists in the order the core finishes them (recorded_ops), each after a wait for its second, and the shots (time, tag) at their second.
    The lines of the plan are marked to count only while the war goes on (a line after the war is won is skipped by the head)."""
    keyed = []
    for seq, (tick, li, text) in enumerate(recorded_ops(plan)):
        for op in plan.compile(text):
            if op[1] != "again":
                keyed.append((tick, 0, seq, op))
    for seq, (t, tag) in enumerate(shots):
        keyed.append((t * 10, 1, seq, (t, "shot", tag)))
    keyed.sort(key=lambda k: (k[0], k[1], k[2]))
    out, last = [], 0
    for tick, _, _, op in keyed:
        if tick > last and op[1] != "shot":
            out.append((None, "time", -(-tick // 10)))     # the head waits for the second the core finished this line in (a click that came early would fail)
            last = tick
        out.append(op)
    return out


def plan_script(name, mission_name, setup, tail, shots=(), ops=True):
    """the lines of a script that follows the plan of missions/<mission_name>.toml: setup (the title's keys, the war begins), the ops
    in time order, the shots, then tail(emitter) (the lines after the war's end). ops=False: the plan's orders are left out"""
    plan = Plan(mission_name)
    em = Emitter(name, OUT.as_posix())
    em.lines.extend(setup)
    for op in (merged_ops(plan, shots) if ops else [(t, "shot", tag) for t, tag in shots]):
        if op[1] == "shot":
            em.raw(f"until time {op[0]}")
            em.shot(f"{op[0] // 60:02d}m{op[0] % 60:02d}s-{op[2]}")
        else:
            em.prefix = "? "                     # the plan's lines count only while the war goes on
            em.emit(op, plan)
            em.prefix = ""
    em.lines.extend(tail(em))
    return em.lines


class PlanScript:
    """a generated script: its name, its lines and the save file it starts from (text, or None for a fresh start)"""

    def __init__(self, name, lines, save=None):
        self.name = name
        self.lines = lines
        self.save = save

    def text(self):
        return "\n".join(self.lines) + "\n"


def won_save(won, lang=1):
    """a save file: the intro seen, the language, and the missions won as (side, number - 1) pairs"""
    return f"lang {lang}\nvol 0\nintro 1\n" + "".join(f"won {s} {k}\n" for s, k in won)


def campaign_setup(side, k):
    """from the title to the war of a campaign mission (the briefing left with Esc)"""
    return ["wait 5", f"click 100 {113 - TITLE_UP}", "wait 3", f"click 160 {54 + 34 * side}", "wait 3", f"click 160 {54 + 16 * k}", "wait 3",
            "key ESC", "wait 3"]


def victory_tail(stories):
    """after the war's end: the words of the win (or the loss) are read, the box with the stats is shown, Enter goes on; then one
    Enter for each of the stories that follow (the win's scene, the ending), the pictures of each"""
    def tail(em):
        t = ["until won", "wait 150", "move 300 190", f"shot {em.out}/{em.name}-won-words.png", "key ENTER", "wait 150",
             f"shot {em.out}/{em.name}-box.png", "key ENTER"]
        for i in range(stories):
            t += ["wait 100", f"shot {em.out}/{em.name}-story{i}.png", "key ENTER"]
        return t + ["wait 20", "quit"]
    return tail


def lost_tail(em):
    """a war the army loses: the words of the loss, the box (Nederlag), then the defeat's scene. Down and Enter take To missions:
    Enter alone is Try again, which begins the war again, so the picture after it would not show the defeat"""
    return ["until over", "wait 150", "move 300 190", f"shot {em.out}/{em.name}-lost-words.png", "key ENTER", "wait 150",
            f"shot {em.out}/{em.name}-box.png", "key DOWN", "key ENTER", "wait 400", f"shot {em.out}/{em.name}-defeat.png",
            "wait 20", "quit"]


def idle_tail(clock):
    """the idle war's end: a clock past 880 s is waited out first (until COND gives up at 900 s), then the loss as lost_tail"""
    def tail(em):
        return ([f"wait {clock * 50 + 100}"] if clock > 880 else []) + lost_tail(em)
    return tail


def idle_scripts():
    """every campaign mission played by doing nothing (no orders) until the war is lost: the box then gives the reason of the loss,
    one picture of the words, the box and the defeat's scene. The save file has the missions before it won."""
    sides = "quorum mandate remnant".split()
    out = []
    for side in range(3):
        for k in range(6):
            clock = int(Plan(f"{sides[side]}-{k + 1}").m.get("clock", 0))
            for lang in (1, 0):                  # Danish, then English (the save file's language)
                name = f"mission-{sides[side]}-{k + 1}-idle" + ("" if lang else "-en")
                lines = plan_script(name, f"{sides[side]}-{k + 1}", campaign_setup(side, k), idle_tail(clock), shots=(), ops=False)
                out.append(PlanScript(name, lines, save_for(side, k, lang)))
    return out


def win_scripts():
    """the plan scripts that win: every mission of missions/*.toml (the three sides, six each), from its own save file (the
    missions before it of the side won); the hidden ending (mandate-6 with all the other eighteen won), and a mission lost with
    its words (quorum-1). Each win ends at the victory words, the box, then the next picture."""
    out = []
    names = [(side, k) for side in range(3) for k in range(6)]
    for side, k in names:
        mname = f"{SIDE_NAMES[side]}-{k + 1}"
        if not (MISSIONS / f"{mname}.toml").exists():
            raise SystemExit(f"{mname}: no missions/{mname}.toml")
        name = f"mission-{mname}-win"
        won = [(side, j) for j in range(k)]
        lines = plan_script(name, mname, campaign_setup(side, k), victory_tail(0), shots=((60, "army"), (300, "later")))
        out.append(PlanScript(name, lines, won_save(won)))
    all_but = [(s, j) for s in range(3) for j in range(6) if not (s == 1 and j == 5)]
    lines = plan_script("mission-mandate-6-hidden", "mandate-6", campaign_setup(1, 5), victory_tail(6),
                        shots=((60, "army"), (300, "later")))
    out.append(PlanScript("mission-mandate-6-hidden", lines, won_save(all_but)))
    lines = plan_script("mission-quorum-1-lost", "quorum-1", campaign_setup(0, 0), lost_tail, shots=((60, "army"),), ops=False)
    out.append(PlanScript("mission-quorum-1-lost", lines, won_save([])))
    return out


if __name__ == "__main__":
    if sys.argv[1:] == ["run"]:
        exe = ROOT / "pc" / "built" / ("head.exe" if os.name == "nt" else "head")
        sys.exit(1 if run_all(str(exe)) else 0)
    core, missions = write_all()
    for s in core:
        print(HERE / f"{s.name}.txt")
    print(f"{len(missions)} mission scripts in {OUT_DIR}")
