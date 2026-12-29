#!/usr/bin/env python3
"""playcli: play Mare Nox from a command line with text only, a few seconds at a time.

    python tools/playcli.py new GAME.json mission quorum-1 [seed N] [lang en|da]
    python tools/playcli.py new GAME.json war quorum mandate level 1 [seed N] [map open]
    python tools/playcli.py GAME.json "look"
    python tools/playcli.py GAME.json "build hive 10,20; wait 20; status"
    python tools/playcli.py help

Every call is one process. The game lives in GAME.json: its start, every order with the tick it was given at, and a checksum after
each one. A call replays the whole game from tick 0 in a small compiled program (tools/playcli/playcli.c, built into
core/built/playcli/ when its sources are newer), checks every saved checksum, then does the new commands and saves.
The rules core (core/) is read and played through its own calls only; nothing in core/ is changed.
"""
import importlib.util
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import tomllib
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
CORE = ROOT / "core"
DRIVER_SRC = HERE / "playcli" / "playcli.c"
BUILT = CORE / "built" / "playcli"
EXE = BUILT / ("playcli.exe" if os.name == "nt" else "playcli")
CLANG = os.environ.get("PC_CLANG") or os.environ.get("CC") or ("C:/Program Files/LLVM/bin/clang.exe" if os.name == "nt" else "cc")
FORMAT = 1
SIDES = ["quorum", "mandate", "remnant"]
MAPS = ["open", "crater", "strait", "islands", "rims", "plain", "boulders", "poor"]
MAX_TICK = 36000                                         # an hour of game time (playcli.c MAX_TICK)
LANGS = ("en", "da")
UNDER, FLY = 3, 4                                        # the core's unit modes
GROUND_SYM = [".", ":", "=", "_", "@", "#", "*"]         # dust, sand, dark sand, rock, boulder, crater rim, ice
DIM_SYM = [",", ";", "-", "/", "&", "%", "+"]            # the same ground, seen before but not seen now
GROUND_NAME = {"en": ["dust", "sand", "dark sand (helium)", "rock", "boulder", "crater rim", "ice"],
               "da": ["støv", "sand", "mørkt sand (helium)", "klippe", "klippeblok", "krater-kant", "is"]}
JOBS = {1: ("going for sand", "på vej efter sand"), 2: ("loading sand", "laster sand"),
        3: ("bringing sand home", "bringer sand hjem"), 4: ("unloading", "losser"),
        5: ("on the way down a shaft", "på vej ned i en skakt"), 6: ("riding under the ground", "rider under jorden")}
# the reason codes: the enum of playcli.c, in the same order
REASONS = ["ok", "not_own", "mission", "max", "needs", "sand", "he", "sand_below", "blocked", "signal", "far", "edge", "cant",
           "queue_full", "queue_other", "building", "charging", "no_bld", "not_maker", "no_unit", "unit_auto", "unit_busy",
           "no_target", "cant_shoot", "not_host", "no_big", "shadow", "no_line", "tile", "words", "over", "no_match", "bad"]
# the words of each reason: en, da; {0} is the number or name the driver gives with it
TEXT = {
    "ok": ("done", "gjort"),
    "not_own": ("that is not of your side", "det er ikke af din side"),
    "mission": ("the mission does not allow it", "missionen tillader det ikke"),
    "max": ("you have all 24 buildings", "du har alle 24 bygninger"),
    "needs": ("needs a finished {0} first", "kræver først en færdig {0}"),
    "sand": ("not enough sand: {0} needed", "ikke nok sand: {0} kræves"),
    "he": ("not enough helium: {0} needed", "ikke nok helium: {0} kræves"),
    "sand_below": ("not on sand: build on dust or rock", "ikke på sand: byg på støv eller klippe"),
    "sand_at": ("not on sand: tile {0},{1} is sand, build on dust or rock", "ikke på sand: felt {0},{1} er sand, byg på støv eller klippe"),
    "blocked": ("the ground is blocked or something stands there", "jorden er spærret, eller noget står der"),
    "blocked_at": ("the ground is blocked at tile {0},{1}: {2}", "jorden er spærret på felt {0},{1}: {2}"),
    "blocked_wall": ("a boulder, a wall or a rim", "en sten, en mur eller en kant"),
    "blocked_unit": ("your unit {0} stands there", "din enhed {0} står der"),
    "blocked_enemy": ("an enemy stands there", "en fjende står der"),
    "blocked_building": ("a building stands there", "en bygning står der"),
    "signal": ("no Quorum signal reaches there (a core, mast or relay must be near)", "intet kvorum-signal når dertil"),
    "far": ("too far from your buildings (within 6 tiles of one)", "for langt fra dine bygninger (inden for 6 felter)"),
    "edge": ("too close to the edge of the map", "for tæt på kortets kant"),
    "cant": ("it cannot be done there", "det kan ikke gøres der"),
    "queue_full": ("the queue is full (3 packs)", "køen er fuld (3 pakker)"),
    "queue_other": ("the queue holds another kind: {0}", "køen har en anden type: {0}"),
    "building": ("still being built, {0} s to go", "bygges stadig, {0} s endnu"),
    "charging": ("still charging, {0} s to go", "lader stadig op, {0} s endnu"),
    "no_bld": ("no such building of yours", "ingen sådan bygning hos dig"),
    "not_maker": ("that building does not make it, {0} does", "bygningen laver den ikke, {0} gør"),
    "no_unit": ("no such unit of yours", "ingen sådan enhed hos dig"),
    "unit_auto": ("motes and haulers go on their own: no orders", "støvfnug og haulere går selv: ingen ordrer"),
    "unit_busy": ("under the ground or in the air: no orders now", "under jorden eller i luften: ingen ordrer nu"),
    "no_target": ("not in sight", "ikke i syne"),
    "cant_shoot": ("cannot shoot", "kan ikke skyde"),
    "not_host": ("only a hive or a refinery gathers sand", "kun en kube eller et raffinaderi samler sand"),
    "no_big": ("that building has no big weapon", "bygningen har intet stort våben"),
    "shadow": ("in the shadow: the burning glass needs sun on it and on the target", "i skyggen: glasset kræver sol"),
    "no_line": ("no shaft of yours has the target in line, 8 tiles", "ingen af dine skakter har målet på linje"),
    "tile": ("tiles go from 1 to 30", "felter går fra 1 til 30"),
    "words": ("the words are up, {0} s to go (close shuts them at once)", "teksten står stadig, {0} s endnu (close lukker den)"),
    "words_said": ("the words are up, {0} s to go: \"{1}\" (close shuts them at once)",
                   "teksten står stadig, {0} s endnu: \"{1}\" (close lukker den)"),
    "over": ("the war is over", "krigen er slut"),
    "no_match": ("nothing of that kind", "ingen af den slags"),
    "bad": ("not understood", "ikke forstået"),
}
MSG = {
    "started": ("New game {0}, {1}. The clock is at 0:00.", "Nyt spil {0}, {1}. Uret står på 0:00."),
    "task": ("Task: ", "Opgave: "),
    "goal": ("Goal: ", "Mål: "),
    "placed": ("Placed: building {0} at {1},{2}, built in {3} s.", "Sat: bygning {0} ved {1},{2}, bygges på {3} s."),
    "queued": ("Queued {0} pack(s).", "Sat i kø: {0} pakke(r)."),
    "queued_rest": ("{0} not queued: {1}.", "{0} ikke sat i kø: {1}."),
    "field_set": ("It gathers at {0},{1} now.", "Det samler nu ved {0},{1}."),
    "fired": ("The big weapon is fired at {0},{1}.", "Det store våben skydes mod {0},{1}."),
    "took": ("{0} unit(s) take the order.", "{0} enhed(er) får ordren."),
    "took_rest": ("{0} did not: {1}.", "{0} gjorde det ikke: {1}."),
    "clock_mission": ("Time {0}, {1} s of the clock left.", "Tid {0}, {1} s tilbage på uret."),
    "clock_none": ("Time {0}, no clock.", "Tid {0}, intet ur."),
    "power": ("Sand {0}   Helium {1}   Power made {2}, used {3}", "Sand {0}   Helium {1}   Strøm lavet {2}, brugt {3}"),
    "sand_now": ("Sand {0} -> {1}, helium {2} -> {3}.", "Sand {0} -> {1}, helium {2} -> {3}."),
    "waited": ("Waited {0} s, now {1}.", "Ventede {0} s, nu {1}."),
    "stopped": ("Stopped early at {0}, {1} s of {2} used.", "Stoppede tidligt ved {0}, {1} s af {2} brugt."),
    "over_won": ("THE WAR IS OVER: you won.", "KRIGEN ER SLUT: du vandt."),
    "over_lost": ("THE WAR IS OVER: you lost.", "KRIGEN ER SLUT: du tabte."),
    "over_free": ("THE WAR IS OVER: the {0} side has won.", "KRIGEN ER SLUT: {0} har vundet."),
    "goes_on": ("The war goes on.", "Krigen fortsætter."),
    "more_seen": ("{0} more sightings not listed.", "{0} flere observationer ikke vist."),
    "none": ("none", "ingen"),
    "free_goal": ("Destroy every building of the other side.", "Ødelæg alle den andens sides bygninger."),
    "closed": ("The words are closed.", "Teksten er lukket."),
    "nothing_up": ("No words are up.", "Ingen tekst står oppe."),
    "hour_up": ("The hour of game time is up (60:00): the game goes no further.", "Timen med spiltid er gået (60:00): spillet går ikke længere."),
    "power_short": ("Too little power: all works slower.", "For lidt strøm: alt går langsommere."),
    "power_why": ("made {0}{1}; used {2}{3}", "lavet {0}{1}; brugt {2}{3}"),
    "power_sun": ("solar gives nothing now", "solstrøm giver intet nu"),
    "hits": ("{0} hits on your units and buildings.", "{0} træf på dine enheder og bygninger."),
    "night": ("Night: rows {0} to {1} are in shadow now: solar power gives nothing there, and everybody sees less.",
              "Nat: rækkerne {0} til {1} er i skygge nu: solstrøm giver intet der, og alle ser mindre."),
    "hidden": ("hidden: no enemy sees it while it stands still", "skjult: ingen fjende ser den, mens den står stille"),
    "refused_stop": ("Stopped at the refusal: the rest of the list is not done.", "Stoppede ved afvisningen: resten af listen er ikke gjort."),
}
EV = {
    "say": ("The words: {0}", "Teksten: {0}"),
    "lost_u": ("Your {0} #{1} was lost at {2},{3}.", "Din {0} #{1} gik tabt ved {2},{3}."),
    "lost_b": ("Your {0} at {1},{2} was destroyed.", "Din {0} ved {1},{2} blev ødelagt."),
    "hit_u": ("Your {0} #{1} at {2},{3} is hit.", "Din {0} #{1} ved {2},{3} bliver ramt."),
    "hit_b": ("Your {0} at {1},{2} is hit.", "Din {0} ved {1},{2} bliver ramt."),
    "done": ("Your {0} at {1},{2} is finished (#{3}).", "Din {0} ved {1},{2} er færdig (#{3})."),
    "kill_u": ("You destroyed an enemy {0} (e{1}) at {2},{3}.", "Du ødelagde en fjendtlig {0} (e{1}) ved {2},{3}."),
    "kill_b": ("You destroyed an enemy {0} (eb{1}) at {2},{3}.", "Du ødelagde en fjendtlig {0} (eb{1}) ved {2},{3}."),
    "seen_u": ("In sight: enemy {0} e{1} at {2},{3}.", "I syne: fjendtlig {0} e{1} ved {2},{3}."),
    "seen_b": ("In sight: enemy {0} eb{1} at {2},{3}.", "I syne: fjendtlig {0} eb{1} ved {2},{3}."),
    "from": (" - from {0}", " - fra {0}"),
    "from_hidden": (" - from something out of sight", " - fra noget uden for syne"),
    "kill_hidden": ("You destroyed an enemy unit at {0},{1}.", "Du ødelagde en fjendtlig enhed ved {0},{1}."),
    "war_over": ("THE WAR IS OVER.", "KRIGEN ER SLUT."),
}
WORDS_STOP = ("LOST", "DONE", "SAY", "END")                 # what ends a wait early (see playcli.c stop_now); hits are counted, not stops


class Fail(Exception):
    """A message for the player. The game file is not changed."""


def tx(lang, table, key, *args):
    en, da = table[key]
    return (en if lang == "en" else da).format(*args)


def pick(lang, pair):
    return pair[0 if lang == "en" else 1]


# ---------------------------------------------------------------- names: the core's missions.py and the roster

def load_core():
    spec = importlib.util.spec_from_file_location("marenox_missions", CORE / "missions.py")
    mod = importlib.util.module_from_spec(spec)
    sys.path.insert(0, str(CORE))
    spec.loader.exec_module(mod)
    return mod


MS = load_core()
ROSTER = tomllib.loads((ROOT / "rules" / "roster.toml").read_text(encoding="utf-8"))
UNIT_IDX = dict(MS.UNITS)            # id -> the core's number
BLD_IDX = dict(MS.HOUSES)
UNIT_ID = {v: k for k, v in UNIT_IDX.items()}
BLD_ID = {v: k for k, v in BLD_IDX.items()}
UNIT_SIDE = {UNIT_IDX[k]: SIDES.index(v["side"]) for k, v in ROSTER["units"].items()}
BLD_SIDE = {BLD_IDX[k]: SIDES.index(v["side"]) for k, v in ROSTER["buildings"].items()}
BLD_SECONDS = {BLD_IDX[k]: v["seconds"] for k, v in ROSTER["buildings"].items()}
# the big weapons and how far they charge: the charge counts 8 ticks (0.8 s) a unit, as in core/nox_int.h
BIG_CHARGE = {BLD_IDX[n]: c for n, c in (("glass", 225), ("driver", 75), ("hammer", 150)) if n in BLD_IDX}


def name_of(kind, building, lang):
    if building:
        return ROSTER["buildings"][BLD_ID[kind]][lang] if kind in BLD_ID else "?"
    return ROSTER["units"][UNIT_ID[kind]][lang] if kind in UNIT_ID else "?"


def kind_of(word):
    """(is_building, number) for a kind named by id, English or Danish name; None when no kind has that name"""
    w = word.lower()
    if w in UNIT_IDX:
        return False, UNIT_IDX[w]
    if w in BLD_IDX:
        return True, BLD_IDX[w]
    for building, tab, idx in ((False, ROSTER["units"], UNIT_IDX), (True, ROSTER["buildings"], BLD_IDX)):
        for k, v in tab.items():
            if w in (v["en"].lower(), v["da"].lower()):
                return building, idx[k]
    return None


def letters():
    """a letter for each kind: capitals for ours, small letters for theirs. Kinds of one side never share a letter."""
    out = {}
    for side in range(3):
        used = set()
        for building, tab, idx in ((False, ROSTER["units"], UNIT_IDX), (True, ROSTER["buildings"], BLD_IDX)):
            for k, v in tab.items():
                if SIDES.index(v["side"]) != side:
                    continue
                cands = [c for c in v["en"].upper() if c.isalpha()] + [chr(c) for c in range(65, 91)]
                ch = next(c for c in cands if c not in used)
                used.add(ch)
                out[(side, building, idx[k])] = ch
    return out


LETTER = letters()


# ---------------------------------------------------------------- the driver: built once, rebuilt when a source is newer

def sources():
    return sorted(CORE.glob("*.c")) + sorted(CORE.glob("*.h")) + [CORE / "maps" / "maps.h", DRIVER_SRC]


def ensure_driver():
    newest = max(p.stat().st_mtime for p in sources())
    if EXE.exists() and EXE.stat().st_mtime >= newest:
        return
    BUILT.mkdir(parents=True, exist_ok=True)
    tmpdir = Path(tempfile.mkdtemp(dir=BUILT))
    tmp = tmpdir / EXE.name
    files = [CORE / (n + ".c") for n in "nox see way move fight work ai tables mission".split()]
    cmd = [CLANG, "-std=c89", "-pedantic", "-Wall", "-Wextra", "-Werror", "-O2", "-D_CRT_SECURE_NO_WARNINGS", "-DNOX_MISSIONS",
           "-I", str(CORE), str(DRIVER_SRC), *map(str, files), "-o", str(tmp)]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode:
        shutil.rmtree(tmpdir, ignore_errors=True)
        raise Fail("the driver does not compile:\n" + r.stderr)
    try:
        os.replace(tmp, EXE)        # another agent may have built it meanwhile: then the file is there already
    except OSError:
        if not EXE.exists():
            raise
    shutil.rmtree(tmpdir, ignore_errors=True)


def run_driver(script):
    r = subprocess.run([str(EXE)], input="\n".join(script) + "\n", capture_output=True, text=True, encoding="utf-8")
    if r.returncode != 0:
        raise Fail("the driver stopped: " + (r.stdout + r.stderr).strip())
    return r.stdout.splitlines()


# ---------------------------------------------------------------- the game file

def load_game(path):
    try:
        data = json.loads(Path(path).read_text(encoding="utf-8"))
    except FileNotFoundError:
        raise Fail(f"no game file {path}: start one with: new {path} mission quorum-1")
    except (ValueError, OSError) as e:
        raise Fail(f"{path} is not a game file: {e}")
    if data.get("playcli") != FORMAT:
        raise Fail(f"{path} is not a playcli game of this format")
    return data


def save_game(path, data):
    tmp = Path(f"{path}.{os.getpid()}.tmp")
    tmp.write_text(json.dumps(data, indent=1), encoding="utf-8", newline="\n")
    os.replace(tmp, path)


def start_line(start):
    if start["type"] == "mission":
        side, nr = start["name"].split("-")
        return f"START M {SIDES.index(side) * 6 + int(nr) - 1} {start['seed']}"
    return f"START W {start['a']} {start['b']} {start['level']} {start['map']} {start['seed']}"


def mission_of(start):
    return MS.Mission(start["name"]) if start["type"] == "mission" else None


def me_of(start):
    """the side the player plays: the mission's first word, or side a of a free war"""
    return SIDES.index(start["name"].split("-")[0]) if start["type"] == "mission" else start["a"]


def start_name(start):
    if start["type"] == "mission":
        return start["name"]
    return f"{SIDES[start['a']]} against {SIDES[start['b']]}, level {start['level']}, map {MAPS[start['map']]}"


# ---------------------------------------------------------------- the commands, as steps

def parse_xy(word):
    m = re.fullmatch(r"(\d+),(\d+)", word)
    if not m:
        raise Fail(f"a place is written X,Y, as in 10,20: {word} is not one")
    return int(m.group(1)), int(m.group(2))


def parse_units(word):
    if word == "all":
        return "all"
    kk = kind_of(word)
    if kk and not kk[0]:
        return f"k{kk[1]}"
    if re.fullmatch(r"\d+(,\d+)*", word):
        if any(int(n) > 39 for n in word.split(",")):
            raise Fail(f"your units are numbered 0 to 39: {word} names one that is not")
        return word
    raise Fail(f"units are numbers (3 or 3,5), a kind (trooper) or all: {word}")


def parse_bld(text):
    """our building: its number (see status) or its kind, a name of one or more words"""
    if text.isdigit():
        return text
    kk = kind_of(text)
    if kk and kk[0]:
        return f"k{kk[1]}"
    raise Fail(f"a building is its number (see status) or its kind: {text}")


def split_make(words):
    """the words after make: BLD, KIND and N (1 when left out). BLD and KIND may have several words (Deep Hammer)."""
    n = 1
    if len(words) >= 3 and words[-1].isdigit():
        n = int(words[-1])
        words = words[:-1]
    for i in range(1, len(words)):
        left, right = " ".join(words[:i]), " ".join(words[i:])
        kl, kr = kind_of(left), kind_of(right)
        if left.isdigit() or (kl and kl[0]):
            if kr and not kr[0]:
                return left, kr[1], n
    raise Fail("make BLD KIND [N], as in make hive mote 3: a building, then a unit made there, then how many packs")


def parse_command(text):
    """one command as a step: ('Q', name) | ('ORD', driver text, shown) | ('WAIT', seconds)"""
    w = text.split()
    if not w:
        raise Fail("an empty command")
    c = w[0].lower()
    if c in ("look", "status", "can", "end") and len(w) == 1:
        return ("Q", "END" if c == "end" else c.upper())
    if c == "close" and len(w) == 1:
        return ("ORD", "close", text.strip())
    if c == "wait" and len(w) in (2, 3) and w[1].isdigit() and (len(w) == 2 or w[2].lower() in ("quiet", "--quiet")):
        s = int(w[1])
        if not 1 <= s <= 60:
            raise Fail("wait 1 to 60 seconds; wait again for more")
        return ("WAIT", s, len(w) == 3)
    if c == "build" and len(w) >= 3:
        kk = kind_of(" ".join(w[1:-1]))
        if not kk or not kk[0]:
            raise Fail(f"{' '.join(w[1:-1])} is not a building: build KIND X,Y, as in build hive 10,20")
        x, y = parse_xy(w[-1])
        return ("ORD", f"build {kk[1]} {x} {y}", text.strip())
    if c == "make" and len(w) >= 3:
        bld, k, n = split_make(w[1:])
        if not 1 <= n <= 9:
            raise Fail("make 1 to 9 packs at a time")
        return ("ORD", f"make {parse_bld(bld)} {k} {n}", text.strip())
    if c in ("field", "fire") and len(w) >= 3:
        x, y = parse_xy(w[-1])
        return ("ORD", f"{c} {parse_bld(' '.join(w[1:-1]))} {x} {y}", text.strip())
    if c in ("move", "attack") and len(w) == 3:
        x, y = parse_xy(w[2])
        return ("ORD", f"{c} {parse_units(w[1])} {x} {y}", text.strip())
    if c == "stop" and len(w) == 2:
        return ("ORD", f"stop {parse_units(w[1])}", text.strip())
    if c == "hit" and len(w) == 3:
        m = re.fullmatch(r"(e|eb)(\d+)", w[2].lower())
        if not m:
            raise Fail("a target is e5 (an enemy unit, see status) or eb3 (an enemy building)")
        n = int(m.group(2))
        if m.group(1) == "e":
            if n > 39:
                raise Fail("enemy units are e0 to e39")
            code = 40 + n
        else:
            if n > 23:
                raise Fail("enemy buildings are eb0 to eb23")
            code = (24 + n) | 128
        return ("ORD", f"hit {parse_units(w[1])} {code}", text.strip())
    raise Fail(f"not understood: {text.strip()!r}. Commands: look status can build make field move attack stop fire hit close wait end")


def parse_new(args):
    """the arguments after new: returns (path, start, lang)"""
    if len(args) < 3:
        raise Fail("new GAME.json mission quorum-1   or   new GAME.json war quorum mandate level 1")
    path, rest = args[0], [a.lower() for a in args[1:]]
    lang, seed, mp = "en", 1, 0
    if rest[0] == "mission":
        if not re.fullmatch(r"(quorum|mandate|remnant)-[1-6]", rest[1]):
            raise Fail("missions are quorum-1 .. quorum-6, mandate-1 .. mandate-6, remnant-1 .. remnant-6")
        start = {"type": "mission", "name": rest[1], "seed": seed}
        opts = rest[2:]
    elif rest[0] == "war":
        if len(rest) < 4 or rest[1] not in SIDES or rest[2] not in SIDES or rest[1] == rest[2]:
            raise Fail("war SIDE SIDE LEVEL: two different sides (quorum, mandate, remnant) and a level 0-2")
        opts = rest[3:]
        if opts and opts[0] == "level":
            opts = opts[1:]
        if not opts or not opts[0].isdigit() or int(opts[0]) > 2:
            raise Fail("the level is 0 (easy), 1 (normal) or 2 (hard)")
        level = int(opts.pop(0))
        start = {"type": "war", "a": SIDES.index(rest[1]), "b": SIDES.index(rest[2]), "level": level, "map": 0, "seed": seed}
    else:
        raise Fail("new needs a mission NAME or war SIDE SIDE LEVEL")
    i = 0
    while i < len(opts):
        k = opts[i]
        if k == "seed" and i + 1 < len(opts) and opts[i + 1].isdigit():
            start["seed"] = int(opts[i + 1])
        elif k == "lang" and i + 1 < len(opts) and opts[i + 1] in LANGS:
            lang = opts[i + 1]
        elif k == "map" and start["type"] == "war" and i + 1 < len(opts):
            m = opts[i + 1]
            if m.isdigit() and int(m) < 8:
                start["map"] = int(m)
            elif m in MAPS:
                start["map"] = MAPS.index(m)
            else:
                raise Fail("the maps are: " + " ".join(MAPS))
        else:
            raise Fail(f"not understood in new: {k}")
        i += 2
    return path, start, lang


# ---------------------------------------------------------------- the driver's lines, read back

class Out:
    """the driver's output, by entry number and by query"""

    def __init__(self, lines):
        self.sums, self.res, self.waits, self.events, self.blocks, self.said = {}, {}, {}, {}, [], {}
        cur = None
        for ln in lines:
            if not ln:
                continue
            if ln.startswith("ERR"):
                raise Fail("the driver: " + ln)
            if ln.startswith(" A "):                       # the shooter of the event before it
                self.events[cur][-1] += ln
                continue
            f = ln.split()
            if f[0] == "S":
                self.sums[int(f[1])] = (int(f[2]), f[3])
            elif f[0] == "R":
                self.res[int(f[1])] = [int(x) for x in f[2:]]
            elif f[0] == "W":
                self.waits[int(f[1])] = [int(x) for x in f[2:]]
            elif f[0] == "WS":
                self.said[int(f[1])] = int(f[2])
            elif f[0] == "E":
                cur = int(f[1])
                self.events.setdefault(cur, []).append(ln)
            elif f[0] == "QB":
                self.blocks.append((f[1], []))
            elif f[0] == "QE":
                continue
            elif self.blocks:
                self.blocks[-1][1].append(f)


# ---------------------------------------------------------------- the words of results and events

def fmt_reason(lang, code, arg, said=None):
    key = REASONS[code] if 0 <= code < len(REASONS) else "bad"
    if key == "words" and said:
        return tx(lang, TEXT, "words_said", arg, said)
    if key in ("needs", "not_maker"):
        return tx(lang, TEXT, key, name_of(arg, True, lang))
    if key == "queue_other":
        return tx(lang, TEXT, key, name_of(arg, False, lang))
    if key == "unit_busy":
        return tx(lang, TEXT, key) + (" (under)" if arg == 1 else " (in the air)" if arg == 2 else "")
    if key in ("sand", "he", "building", "charging", "words"):
        return tx(lang, TEXT, key, arg)
    return tx(lang, TEXT, key)


def build_refused(lang, w, code, occupant, tile_x, tile_y):
    """a refused build: the building, its place, and the tile of the footprint that refuses, with what stands there"""
    where = f"{name_of(int(w[1]), True, lang)} at {w[2]},{w[3]}: "
    if REASONS[code] == "sand_below":
        return where + tx(lang, TEXT, "sand_at", tile_x, tile_y)
    if occupant == 0:
        thing = pick(lang, TEXT["blocked_wall"])
    elif occupant & 128:                                    # NOX_BLD: a building
        thing = pick(lang, TEXT["blocked_building"])
    elif occupant - 1 < 40:                                 # our units are numbered 0 to 39
        thing = tx(lang, TEXT, "blocked_unit", occupant - 1)
    else:
        thing = pick(lang, TEXT["blocked_enemy"])
    return where + tx(lang, TEXT, "blocked_at", tile_x, tile_y, thing)


def render_result(lang, text, res, said=None):
    w = text.split()
    kind = w[0]
    code, a, b, c, d = (res + [0, 0, 0, 0])[:5]
    if code and kind == "build" and REASONS[code] in ("sand_below", "blocked"):
        return build_refused(lang, w, code, a, b, c)
    if code:
        return fmt_reason(lang, code, a, said)
    if kind == "close":
        return tx(lang, MSG, "closed" if a else "nothing_up")
    if kind == "build":
        return tx(lang, MSG, "placed", a, w[2], w[3], BLD_SECONDS[int(w[1])])
    if kind == "make":
        s = tx(lang, MSG, "queued", a)
        if b:
            s += " " + tx(lang, MSG, "queued_rest", b, fmt_reason(lang, c, d))
        return s
    if kind == "field":
        return tx(lang, MSG, "field_set", w[2], w[3])
    if kind == "fire":
        return tx(lang, MSG, "fired", w[2], w[3])
    if kind in ("move", "attack", "stop", "hit"):
        s = tx(lang, MSG, "took", a)
        if b:
            s += " " + tx(lang, MSG, "took_rest", b, fmt_reason(lang, c, d))
        return s
    return ""


def words_up(lang, mission, say):
    """the words that are up, as the player reads them (say: the mission's list, 0 the task; -1 none)"""
    if mission is None or not 0 <= say < len(mission.words):
        return None
    return pick(lang, mission.words[say][1]).replace("|", " ")


def fmt_clock(tick):
    s = tick // 10
    return f"{s // 60}:{s % 60:02d}"


def labelled(label, text):
    """the label in front of a mission's text, unless the text has it already"""
    return text if text.lower().startswith(label.strip().lower()) else label + text


def mission_task(lang, mission):
    if mission is None:
        return None
    task = next(pair for k, pair in mission.words if k == "task")
    return labelled(pick(lang, MSG["task"]), pick(lang, task).replace("|", " "))


def mission_goal(lang, mission):
    if mission is None:
        return pick(lang, MSG["free_goal"])
    return labelled(pick(lang, MSG["goal"]), pick(lang, mission.goal))


# ---------------------------------------------------------------- the views

def what_unit(lang, mode, tx_, ty, job, load, tgt, x, y, hid):
    if mode == UNDER and job == 6:
        base = "riding under the ground" if lang == "en" else "rider under jorden"
        job = 0
    elif mode == UNDER:
        base = "under the ground" if lang == "en" else "under jorden"
    elif mode == FLY:
        base = "in the air" if lang == "en" else "i luften"
    elif mode == 1 and (tx_, ty) != (x, y):
        base = f"walks to {tx_},{ty}" if lang == "en" else f"går til {tx_},{ty}"
    elif mode == 2:
        base = f"attacks: goes to {tx_},{ty} and shoots what it meets" if lang == "en" else f"angriber: går til {tx_},{ty} og skyder på det den møder"
    else:
        base = "stands" if lang == "en" else "står"
    if job in JOBS:
        base += ", " + pick(lang, JOBS[job])
    if hid:
        base += ", " + pick(lang, MSG["hidden"])
    if load:
        base += f" (carries {load})" if lang == "en" else f" (bærer {load})"
    if tgt != 255 and mode in (0, 2):
        if tgt < 40:
            base += f"; shoots at {tgt}" if lang == "en" else f"; skyder på {tgt}"
        elif tgt < 80:
            base += f"; shoots at e{tgt - 40}" if lang == "en" else f"; skyder på e{tgt - 40}"
        elif tgt & 128:
            n = tgt & 127
            base += f"; shoots at eb{n - 24}" if n >= 24 else f"; shoots at building {n}"
    return base


def outcome_text(lang, winner, me, mission):
    """the lines that say the war is over: by a mission, you won or lost, with the mission's words for it; in a free war, which side won"""
    if mission is None:
        if winner == me:
            return "THE WAR IS OVER: you won." if lang == "en" else "KRIGEN ER SLUT: du vandt."
        return pick(lang, MSG["over_free"]).format(SIDES[winner])
    won = winner == me
    key = "won" if won else "lost"
    said = next(pair for k, pair in mission.words if k == key)
    return pick(lang, MSG["over_won"] if won else MSG["over_lost"]) + "\n" + pick(lang, said).replace("|", " ")


def goal_spec(mission):
    """a get-out goal: the mission's one win line is "at n name ... @place". Returns None for any other goal."""
    if mission is None:
        return None
    wins = mission.m.get("win", [])
    if len(wins) != 1 or wins[0].split()[:1] != ["at"]:
        return None
    w = wins[0].split()
    names = list(dict.fromkeys(w[2:-1]))
    x, y = mission.spot(w[-1])
    place = w[-1][1:] if w[-1].startswith("@") else f"{x},{y}"
    return {"need": int(w[1]), "names": names, "place": place, "x": x, "y": y,
            "mask": sum(1 << mission.tags.index(t) for t in names), "hold": int(mission.m.get("hold", 0))}


def goal_place(mission):
    """the place of the first "at" win line, the one the views draw as the goal: (x, y), or None"""
    if mission is None:
        return None
    line = next((w.split() for w in mission.m.get("win", []) if w.split()[:1] == ["at"]), None)
    return mission.spot(line[-1]) if line else None


def goal_kinds(mission):
    """name -> kind word of the timetable line that gives it: 'unit N kind @place as name' or 'house kind @place as name'"""
    out = {}
    for text in mission.m["timetable"].strip().split("\n"):
        w = text.split("#")[0].split()
        if len(w) >= 5 and "as" in w and w[1] in ("unit", "house", "raise"):
            out[w[-1]] = w[3] if w[1] == "unit" else w[2]
    return out


def goal_progress(lang, mission, rows):
    """the progress line of a get-out goal, from the driver's GO row; None when the mission has no such goal"""
    spec = goal_spec(mission)
    go = next((f for f in rows if f[0] == "GO"), None)
    if spec is None or go is None:
        return None
    held, _need, here = (int(q) for q in go[1:4])
    kinds = goal_kinds(mission)
    groups = {}
    for name in spec["names"]:
        kind = kinds.get(name, name)
        g = groups.setdefault(kind, [0, 0])
        g[1] += 1
        g[0] += 1 if here & (1 << mission.tags.index(name)) else 0
    parts = []
    for kind, (have, total) in groups.items():
        kk = kind_of(kind)
        word = name_of(kk[1], kk[0], lang).lower() if kk else kind
        if total > 1 and lang == "en":
            word += "s"
        parts.append(f"{word} {have} of {total}")
    hold_s = min(held // 10, spec["hold"])
    if lang == "en":
        return f"At {spec['place']}: " + ", ".join(parts) + f"; hold {hold_s} of {spec['hold']} s"
    return f"Ved {spec['place']}: " + ", ".join(parts) + f"; hold {hold_s} af {spec['hold']} s"


def power_cause(lang, rows, night):
    """why the power is short: what the finished buildings of ours make and use, by kind (the stats of tables.h, from the roster),
    and whether a solar building stands in the shadow now. night is the DK row: first and last dark row, -1 when none"""
    first, last = int(night[1]), int(night[2])
    made, used, sunless = {}, {}, False
    for f in rows:
        if f[0] != "B" or int(f[6]):                       # only finished buildings
            continue
        k, y = int(f[2]), int(f[4])
        bld = ROSTER["buildings"][BLD_ID[k]]
        p = int(bld.get("power", 0))
        if p < 0:
            used[k] = used.get(k, 0) - p
        elif bld.get("solar") and first >= 0 and first <= y <= last:
            sunless = True
        elif p > 0:
            made[k] = made.get(k, 0) + p

    def parts(d):
        return ", ".join(f"{name_of(k, True, lang)} {v}" for k, v in sorted(d.items()))
    text = tx(lang, MSG, "power_why", sum(made.values()), f" ({parts(made)})" if made else "",
              sum(used.values()), f": {parts(used)}" if used else "")
    return text + ("; " + pick(lang, MSG["power_sun"]) if sunless else "")


def render_status(lang, rows, mission, start):
    v = next(f for f in rows if f[0] == "V")
    tick, sand, he, made, used, front, limit, winner, me, them, words = (int(x) for x in v[1:12])
    out = []
    if limit:
        out.append(tx(lang, MSG, "clock_mission", fmt_clock(tick), limit - tick // 10))
    else:
        out.append(tx(lang, MSG, "clock_none", fmt_clock(tick)))
    out.append(tx(lang, MSG, "power", sand, he // 1, made, used))
    night = next(f for f in rows if f[0] == "DK")
    if used > made:
        out.append(pick(lang, MSG["power_short"]))
        out.append("  " + power_cause(lang, rows, night))
    if int(night[1]) >= 0:
        out.append(tx(lang, MSG, "night", int(night[1]), int(night[2])))
    task = mission_task(lang, mission)
    if task:
        out.append(task)
    if winner >= 0:
        out.append(outcome_text(lang, winner, me, mission))
    out.append("")
    out.append("Your units:" if lang == "en" else "Dine enheder:")
    own_u = [f for f in rows if f[0] == "U"]
    if not own_u:
        out.append("  " + pick(lang, MSG["none"]))
    tags = mission.tags if mission else []                  # a free war has no names
    named = {int(f[2]): tags[int(f[1])] for f in rows if f[0] == "TG" and int(f[1]) < len(tags)}
    for f in own_u:
        u, k, x, y, hp, mode, tx_, ty, load, job, tgt, hid = (int(q) for q in f[1:13])
        kind = name_of(k, False, lang) + (f" {named[u].capitalize()}" if u in named else "")
        out.append(f"  {u:>2}  {kind:<12} at {x},{y}  hp {hp:>3}  "
                   f"{what_unit(lang, mode, tx_, ty, job, load, tgt, x, y, hid)}")
    out.append("Your buildings:" if lang == "en" else "Dine bygninger:")
    own_b = [f for f in rows if f[0] == "B"]
    if not own_b:
        out.append("  " + pick(lang, MSG["none"]))
    for f in own_b:
        b, k, x, y, hp, left, qn, qk, ql, chg = (int(q) for q in f[1:11])
        s = f"  {b:>2}  {name_of(k, True, lang):<12} at {x},{y}  hp {hp:>3}  "
        if left:
            s += (f"being built, {round(left * 0.4)} s to go" if lang == "en" else f"bygges, {round(left * 0.4)} s endnu")
        else:
            s += "finished" if lang == "en" else "færdig"
        if qn:
            s += (f"; queue {qn} x {name_of(qk, False, lang)}, next in {round(ql * 0.4)} s" if lang == "en"
                  else f"; kø {qn} x {name_of(qk, False, lang)}, næste om {round(ql * 0.4)} s")
        if k in BIG_CHARGE:
            left_s = round((BIG_CHARGE[k] - chg) * 0.8)
            if left_s <= 0:
                s += "; big weapon ready" if lang == "en" else "; stort våben klar"
            else:
                s += (f"; big weapon ready in {left_s} s" if lang == "en" else f"; stort våben klar om {left_s} s")
        out.append(s)
    out.append("Enemies in sight now:" if lang == "en" else "Fjender i syne nu:")
    seen_u = [f for f in rows if f[0] == "EU"]
    seen_b = [f for f in rows if f[0] == "EB"]
    if not seen_u and not seen_b:
        out.append("  " + pick(lang, MSG["none"]))
    for f in seen_u:
        e, k, x, y, hp = (int(q) for q in f[1:6])
        out.append(f"  e{e:<3} {name_of(k, False, lang):<12} at {x},{y}  hp {hp}")
    for f in seen_b:
        e, k, x, y, hp = (int(q) for q in f[1:6])
        out.append(f"  eb{e:<2} {name_of(k, True, lang):<12} at {x},{y}  hp {hp}")
    out.append(goal_progress(lang, mission, rows) or mission_goal(lang, mission))
    return out


def render_look(lang, rows, mission):
    mem, fog, dark = {}, {}, {}
    objs, units = [], []
    for f in rows:
        if f[0] == "G":
            mem[int(f[1])] = f[2]
        elif f[0] == "F":
            fog[int(f[1])] = f[2]
        elif f[0] == "D":
            dark[int(f[1])] = f[2] == "1"
        elif f[0] == "OB":
            objs.append([int(q) for q in f[1:9]])
        elif f[0] == "OU":
            units.append([int(q) for q in f[1:6]])
    grid = [["?"] * 32 for _ in range(32)]
    used = set()
    goal = goal_place(mission)
    for y in range(32):
        for x in range(32):
            fg = fog[y][x]
            g = int(mem[y][x])
            if fg == "0" or g == 7:
                continue
            grid[y][x] = GROUND_SYM[g] if fg == "2" else DIM_SYM[g]
            used.add(("ground", g, fg == "2"))
    for b, k, x0, y0, w, h, own, seen in objs:
        ch = LETTER[(BLD_SIDE[k], True, k)]
        ch = ch if own else ch.lower()
        for j in range(h):
            for i in range(w):
                if 0 <= x0 + i < 32 and 0 <= y0 + j < 32:
                    grid[y0 + j][x0 + i] = ch
        used.add(("bld", k, bool(own)))
    for ui, k, x, y, own in units:
        ch = LETTER[(UNIT_SIDE[k], False, k)]
        grid[y][x] = ch if own else ch.lower()
        used.add(("unit", k, bool(own)))
    if goal:
        grid[goal[1]][goal[0]] = "X"            # the place of the goal: drawn even where it is not seen; the words do not name it
        used.add(("goal", 0, 0))
    out = ["    " + "".join(str(x // 10) for x in range(32)), "    " + "".join(str(x % 10) for x in range(32))]
    for y in range(32):
        out.append(f"{y:2d}{'~' if dark.get(y) else ' '} " + "".join(grid[y]))
    out.append("")
    out.append("Legend:" if lang == "en" else "Forklaring:")
    mine, theirs = ("yours", "theirs") if lang == "en" else ("din", "deres")
    for key in sorted(used, key=lambda z: (z[0], str(z[1]), str(z[2]))):
        if key[0] == "goal":
            out.append("  X goal place" if lang == "en" else "  X målplads")
        elif key[0] == "ground":
            _, g, now = key
            sym = GROUND_SYM[g] if now else DIM_SYM[g]
            seen_txt = "" if now else (" (seen before, not now)" if lang == "en" else " (set før, ikke nu)")
            out.append(f"  {sym} {GROUND_NAME[lang][g]}{seen_txt}")
        elif key[0] == "bld":
            _, k, own = key
            ch = LETTER[(BLD_SIDE[k], True, k)]
            out.append(f"  {ch if own else ch.lower()} {name_of(k, True, lang)} ({mine if own else theirs})")
        else:
            _, k, own = key
            ch = LETTER[(UNIT_SIDE[k], False, k)]
            out.append(f"  {ch if own else ch.lower()} {name_of(k, False, lang)} ({mine if own else theirs})")
    if any(grid[y][x] == "?" for y in range(32) for x in range(32)):
        out.append("  ? never seen" if lang == "en" else "  ? aldrig set")
    if any(dark.values()):
        out.append("  ~ in the shadow: a row marked ~ is dark now (no sun, less sight)" if lang == "en"
                   else "  ~ i skyggen: en række med ~ er mørk nu (ingen sol, mindre syn)")
    out.append("Capitals are yours, small letters are theirs. Theirs are drawn only where you see them now, or where you saw them last.")
    out.append(mission_goal(lang, mission))
    return out


def render_can(lang, rows):
    cv = next(f for f in rows if f[0] == "CV")
    sand, he = int(cv[1]), int(cv[2])
    out = [("You have {0} sand and {1} helium." if lang == "en" else "Du har {0} sand og {1} helium.").format(sand, he)]
    out.append("Buildings you may place:" if lang == "en" else "Bygninger du kan sætte:")
    spots = {}
    for f in rows:
        if f[0] == "CP":
            spots.setdefault(int(f[1]), []).append(f"{f[2]},{f[3]}")
    for f in rows:
        if f[0] != "CB":
            continue
        k, code, arg, ns, price_sand, price_he = (int(q) for q in f[1:7])
        s = f"  {name_of(k, True, lang):<12} {price_sand:>4} sand"
        if price_he:
            s += f", {price_he} helium"
        s += " - " + ("ok" if code == 0 else fmt_reason(lang, code, arg))
        if spots.get(k) and code in (0, REASONS.index("sand"), REASONS.index("he")):
            s += ("; places near your base: " if lang == "en" else "; steder ved din base: ") + " ".join(spots[k])
        out.append(s)
    out.append("Units your buildings can make:" if lang == "en" else "Enheder dine bygninger kan lave:")
    made_any = False
    for f in rows:
        if f[0] != "CM":
            continue
        made_any = True
        b, k, code, arg, price_sand, price_he = (int(q) for q in f[1:7])
        s = f"  building {b}: {name_of(k, False, lang):<12} {price_sand:>4} sand"
        if price_he:
            s += f", {price_he} helium"
        s += " - " + ("ok" if code == 0 else fmt_reason(lang, code, arg))
        out.append(s)
    if not made_any:
        out.append("  " + pick(lang, MSG["none"]))
    return out


def render_end(lang, rows, mission):
    x = next(f for f in rows if f[0] == "X")
    tick, winner, me, them = (int(q) for q in x[1:5])
    out = [("Time played: " if lang == "en" else "Spilletid: ") + fmt_clock(tick) + "."]
    out.append(pick(lang, MSG["goes_on"]) if winner < 0 else outcome_text(lang, winner, me, mission))
    counts = {0: {"made": 0, "lost": 0, "bld": 0, "bldlost": 0}, 1: {"made": 0, "lost": 0, "bld": 0, "bldlost": 0}}
    for f in rows:
        if f[0] != "N":
            continue
        sl, tt, k, made, lost = (int(q) for q in f[1:6])
        c = counts[sl]
        if tt == 0:
            c["made"] += made
            c["lost"] += lost
        else:
            c["bld"] += made
            c["bldlost"] += lost
    for sl, label in ((0, "Yours" if lang == "en" else "Dine"), (1, "Theirs" if lang == "en" else "Deres")):
        c = counts[sl]
        if lang == "en":
            out.append(f"{label}: units made {c['made']}, units lost {c['lost']}; buildings finished {c['bld']}, buildings lost {c['bldlost']}.")
        else:
            out.append(f"{label}: enheder lavet {c['made']}, tabt {c['lost']}; bygninger færdige {c['bld']}, tabt {c['bldlost']}.")
    return out


def event_text(lang, f, mission):
    """one event of a wait, from its line; the shooter comes after ' - from'"""
    kind = f[3]
    if kind == "SAY":
        return pick(lang, EV["say"]).format(pick(lang, mission.words[int(f[4])][1]).replace("|", " ")) if mission else ""
    if kind == "END":
        return pick(lang, EV["war_over"])
    if kind in ("LOST", "HIT", "DONE", "KILL", "SEEN"):
        is_u = f[4] == "U"
        idx, k, x, y = int(f[5]), int(f[6]), int(f[7]), int(f[8])
        if kind == "KILL" and k == 255:                   # a hidden Remnant unit: the player never saw what it was
            return pick(lang, EV["kill_hidden"]).format(x, y)
        if kind == "SEEN":
            return pick(lang, EV["seen_u" if is_u else "seen_b"]).format(name_of(k, not is_u, lang), idx, x, y)
        if kind == "KILL":
            return pick(lang, EV["kill_u" if is_u else "kill_b"]).format(name_of(k, not is_u, lang), idx, x, y)
        if kind == "DONE":
            return pick(lang, EV["done"]).format(name_of(k, True, lang), x, y, idx)
        key = {("LOST", True): "lost_u", ("LOST", False): "lost_b", ("HIT", True): "hit_u", ("HIT", False): "hit_b"}[(kind, is_u)]
        base = pick(lang, EV[key]).format(name_of(k, not is_u, lang), idx, x, y) if is_u else \
            pick(lang, EV[key]).format(name_of(k, True, lang), x, y)
        line = " ".join(f)
        if " A " in line:
            a = line.split(" A ", 1)[1].split()               # what kind x y seen: what is U, B or -
            if a[0] != "-":
                ak, ax, ay, seen = int(a[1]), int(a[2]), int(a[3]), a[4] == "1"
                if seen:
                    base += pick(lang, EV["from"]).format(f"{name_of(ak, a[0] == 'B', lang)} at {ax},{ay}")
                else:
                    base += pick(lang, EV["from_hidden"])
        return base
    return ""


def render_wait(lang, secs, start_tick, w, events, mission, me):
    """the text of one WAIT: what happened in the seconds, then the time and the sand"""
    end_tick, s0, s1, h0, h1, winner = w[0], w[1], w[2], w[3], w[4], w[5]
    out, shown, more = [], 0, 0
    stop = False
    for ln in events:
        f = ln.split()
        if f[3] in WORDS_STOP:
            stop = True
        if f[3] == "END":
            continue                                   # the outcome is said once, below
        if f[3] == "SEEN":
            shown += 1
            if shown > 12:
                more += 1
                continue
        text = event_text(lang, f, mission)
        if text:
            out.append(text)
    if more:
        out.append(pick(lang, MSG["more_seen"]).format(more))
    used = (end_tick - start_tick) / 10
    if winner >= 0 and end_tick == start_tick:
        return outcome_text(lang, winner, me, mission)     # the war was over before this wait
    out.append(pick(lang, MSG["waited"]).format(f"{used:g}", fmt_clock(end_tick)))
    hits = sum(1 for ln in events if ln.split()[3] == "HIT")
    if hits:
        out.append(pick(lang, MSG["hits"]).format(hits))
    if winner < 0 and end_tick >= MAX_TICK:
        out.append(pick(lang, MSG["hour_up"]))
    if winner >= 0:
        out.append(outcome_text(lang, winner, me, mission))
    elif stop and used < secs:
        out.append(pick(lang, MSG["stopped"]).format(fmt_clock(end_tick), f"{used:g}", secs))
    out.append(pick(lang, MSG["sand_now"]).format(s0, s1, h0, h1))
    return "\n".join(out)


# ---------------------------------------------------------------- one call

def replay_and_run(path, data, steps):
    """runs the saved game, then the new steps in one driver call. Returns (texts, new saved entries, last checksum)"""
    start, old = data["start"], data["entries"]
    script = [start_line(start)]
    spec = goal_spec(mission_of(start))
    if spec:
        script.append(f"GOAL {spec['mask']} {spec['x']} {spec['y']} {spec['need']}")
    script.append("ADV 0")
    for e in old:
        script.append(f"ORD {e['text']}" if e["op"] == "ORD" else f"ADV {e['tick']}")
    numbers = []
    n = len(old) + 1
    for st in steps:
        if st[0] == "Q":
            script.append(f"Q {st[1]}")
        elif st[0] == "ORD":
            script.append(f"ORD {st[1]}")
            numbers.append(n)
            n += 1
        else:
            script.append(f"WAIT {st[1]}" + (" q" if st[2] else ""))
            numbers.append(n)
            n += 1
    out = Out(run_driver(script))
    if out.sums.get(0, (None, None))[1] != data["sum0"]:
        raise Fail(f"{path} does not replay: the start gives another game than when it was saved")
    for i, e in enumerate(old, start=1):
        got = out.sums.get(i)
        if got != (e["tick"], e["sum"]):
            raise Fail(f"{path} does not replay: entry {i} ({e.get('text', 'wait')}) gives another game than when it was saved")
    return out, numbers


def run_call(path, data, steps):
    lang = data["lang"]
    mission = mission_of(data["start"])
    out, numbers = replay_and_run(path, data, steps)
    texts, saved = [], []
    blocks = iter(out.blocks)
    cur_tick = data["tick"]
    for i, st in enumerate(steps):
        if st[0] == "Q":
            name, rows = next(blocks)
            texts.append(render_query(lang, name, rows, mission, data["start"]))
            continue
        n = numbers[len(saved)]
        if st[0] == "ORD":
            text = st[2]
            res = out.res.get(n)
            if res is None:
                raise Fail("the driver gave no result for an order")
            texts.append(render_result(lang, st[1], res, words_up(lang, mission, out.said.get(n, -1))))
            tick, checksum = out.sums[n]
            saved.append({"op": "ORD", "text": st[1], "shown": text, "tick": tick, "sum": checksum})
            if res[0] and i + 1 < len(steps):
                # a refused order ends the list: what follows is not done, not saved and not shown
                texts.append(pick(lang, MSG["refused_stop"]))
                break
        else:
            w = out.waits.get(n)
            if w is None:
                raise Fail("the driver gave no result for a wait")
            events = out.events.get(n, [])
            texts.append(render_wait(lang, st[1], cur_tick, w, events, mission, me_of(data["start"])))
            tick, checksum = out.sums[n]
            saved.append({"op": "WAIT", "secs": st[1], "tick": tick, "sum": checksum})
        cur_tick = tick
    return texts, saved


def render_query(lang, name, rows, mission, start):
    if name == "STATUS":
        return "\n".join(render_status(lang, rows, mission, start))
    if name == "LOOK":
        return "\n".join(render_look(lang, rows, mission))
    if name == "CAN":
        return "\n".join(render_can(lang, rows))
    return "\n".join(render_end(lang, rows, mission))


def cmd_new(args):
    path, start, lang = parse_new(args)
    if Path(path).exists():
        raise Fail(f"{path} exists: choose another name, or delete it first")
    ensure_driver()
    out = Out(run_driver([start_line(start), "ADV 0"]))
    data = {"playcli": FORMAT, "start": start, "lang": lang, "entries": [], "sum0": out.sums[0][1],
            "tick": 0, "sum": out.sums[0][1]}
    save_game(path, data)
    mission = mission_of(start)
    lines = [pick(lang, MSG["started"]).format(start_name(start), f"seed {start['seed']}")]
    if mission is not None:
        lines.append(mission_task(lang, mission))
    lines.append(mission_goal(lang, mission))
    print("\n".join(lines))


def cmd_play(path, text):
    ensure_driver()
    data = load_game(path)
    steps = []
    for part in text.split(";"):
        if part.strip():
            steps.append(parse_command(part))
    texts, saved = run_call(path, data, steps)
    if saved:
        data["entries"] += [{k: v for k, v in s.items() if k != "shown"} for s in saved]
        data["tick"] = saved[-1]["tick"]
        data["sum"] = saved[-1]["sum"]
        save_game(path, data)
    print("\n\n".join(t_ for t_ in texts if t_))


def main(argv):
    if not argv or argv[0] in ("help", "-h", "--help"):
        print(MANUAL)
        return 0
    try:
        if argv[0] == "new":
            cmd_new(argv[1:])
        elif len(argv) < 2:
            raise Fail("usage: playcli GAME.json \"command; command\"   or   playcli new GAME.json mission quorum-1")
        else:
            cmd_play(argv[0], " ".join(argv[1:]))
    except Fail as e:
        print(f"playcli: {e}", file=sys.stderr)
        return 1
    return 0


MANUAL = """playcli: play Mare Nox in text, a few seconds at a time. Each call is one process; the game is kept in GAME.json.

Start a game (once; the name of GAME.json must be new):
  python tools/playcli.py new GAME.json mission quorum-1 [seed 1] [lang en|da]
      a mission: quorum-1 .. quorum-6, mandate-1 .. mandate-6, remnant-1 .. remnant-6
  python tools/playcli.py new GAME.json war quorum mandate level 1 [seed 1] [map open]
      a free war: the first side is yours, the second the computer. Level 0 easy, 1 normal, 2 hard.
      Maps: open crater strait islands rims plain boulders poor

Play (every call; the whole game is replayed from tick 0 and checked, then the new commands are done and saved):
  python tools/playcli.py GAME.json "look"
  python tools/playcli.py GAME.json "wait 12; build hive 10,20; wait 60; status"
  Several commands are separated by ; and run in order. Quote the whole list. A refused command
  says why and does nothing, and it ends the list: the commands after it are not done (and not saved). A name of several words is written in full:
  Burning Glass, Deep Hammer, Vehicle Bay, Service Pad.

Commands:
  look
      The map you can see: 32 x 32 tiles with row and column numbers, and a legend. Example: look
  status
      The clock, sand, helium, power (and a warning when power is short, and the night band); the task and goal;
      your units with their numbers, what each does, and hidden when it is hidden; your buildings with their numbers,
      hp and state; the enemies you see now. Example: status
  can
      What you may build and make now, with its price and what is missing; up to four spots near your base.
      Example: can
  build KIND X,Y
      Put a building of your side at X,Y. The building costs sand (and helium) when it starts.
      Example: build hive 10,20
  make BLD KIND [N]
      Queue N packs (1 to 9) of a unit at building BLD (its number from status, or its kind). A queue holds 3 packs.
      Example: make hive mote 3
  field BLD X,Y
      A hive or a refinery gathers sand at X,Y: its motes go there. Example: field hive 18,16
  move UNITS X,Y
      Walk to X,Y. UNITS: numbers (3 or 3,5), a kind (trooper), or all. A rider moved onto the tile it
      stands on lays a mine (two in its life). Example: move 3,5 12,14
  attack UNITS X,Y
      Walk to X,Y and shoot whatever is met on the way. Example: attack trooper 20,12
  stop UNITS
      Stand still. Example: stop all
  hit UNITS TARGET
      Shoot at a target you see now. TARGET: e5 (an enemy unit) or eb3 (an enemy building).
      Example: hit 3,4 e5
  fire BLD X,Y
      Fire the big weapon of a building at X,Y, when it is charged. Example: fire glass 20,20
  close
      Shut the words of a mission at once (a click does that in the game). Example: close
  wait SECONDS [quiet | --quiet]
      Let time pass, 1 to 60 s. It stops early (and says why) when one of your units or buildings is lost, a
      building is finished, or a text is said. Hits do not stop it: they are counted ("N hits"). With quiet, finished
      buildings do not stop it either: only losses and texts do. It then reports what you could see: losses, hits, kills,
      finished buildings, enemies coming into sight. The hour of game time is the end: a wait stops there. Example: wait 30
  end
      The result so far: time played, units and buildings made and lost on each side. Example: end

Reading the look map:
  . : = _ @ # *   dust, sand, dark sand (helium), rock, boulder, crater rim, ice. ? means never seen.
  , ; - / & % +   the same ground, seen before but not seen now.
  Capitals are yours (C is a core); small letters are theirs.
  An enemy unit is drawn only where you see it now, and never while it is hidden. An enemy building is drawn
  where you see it now, or where you last saw it (a building you saw stays drawn).
  A row marked ~ is dark now (night: less sight). The dark rows move as the sun moves.

Reading status:
  The number in front of each of your units and buildings is what you type in orders (units 0 to 39, buildings 0 to 23).
  Enemy units are e0 to e39 and enemy buildings eb0 to eb23 (the hit targets). An enemy you do not see is not listed.
  Wait reports a kill of an enemy unit that was hidden as "at X,Y" only: its kind is not named.

Rules (as the real game has them):
  The same prices, times and rules. Orders are only for things of your side. Motes and haulers go on their own (no orders).
  A unit under the ground or in the air takes no order for now.
  While the words of a mission are up (12 s after they are said, and at the start), orders are refused with the reason;
  close shuts them.
  A building needs what it needs (can says what). A hive or refinery gathers sand; a Quorum building needs the Quorum's
  signal (a core, mast or relay near); a Mandate or Remnant building needs one of its own buildings within 6 tiles.
  A mission ends when its win or loss happens (for example helium 200 won, or the clock at zero lost). The war text says
  which, with the mission's words. A free war ends when one side has no buildings left.
  The mission's places (where a shaft or the pad lies) are named in its words only, not as X,Y. The goal place of a mission
  whose win is "at" is marked X on the look map, and its status line counts the named units there and the hold time.

Sand and power:
  Helium: motes and haulers that gather dark sand bring helium with the sand to their hive or refinery, 1 for every 4 sand.
  Nothing can be built on dark sand.
  Power: the core makes 20 at all times; petals and panels make 24 in sun only; the kettle makes 18 at all times; the other
  buildings use power. With too little, production and turrets go slower.
  Petals and panels have no gun. Guns: thorn, nailer and the gatekeeper, and the units. The big weapons (glass, driver,
  hammer) are fired with fire.

Limits:
  At most one hour of game time (36000 ticks): a wait stops at 60:00 and the game goes no further.
  `playcli help` alone (as the only argument) prints this text; help inside a command list is not understood.
  Mines are not drawn on the look map. Moving dust clouds of units seen in the fog are not drawn. A hidden enemy
  unit is not named in any line. The can listing gives up to four spots near the base. The Danish texts are a first draft.
  Orders that the core refuses are saved as refused and do nothing; a game file that does not replay stops the call
  with an error and is not changed. Each call replays the whole game, so calls get slower as a game grows.
"""

if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
