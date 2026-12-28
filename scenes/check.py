"""Checks the story scenes: syntax, text size, names, timing.

    python scenes/check.py

Exit code 1 when something is wrong. Timing: letters at 25 a second (`|` not counted),
a picture change takes 0.5 s, waits count as written; parts and effects run beside them.
Each language is timed on its own; a choice is timed per branch.
"""

import re
import shlex
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
DOCS = HERE.parent / "docs"

LETTERS_PER_SECOND = 25.0
PICTURE_LOAD = 0.5
SIGNS_PER_LINE = 36
LINES_MAX = 3
PARTS_AT_ONCE = 8
TRANSITIONS = {"cut", "fade", "wipe", "dissolve", "scan"}
SOUNDS = {"blip", "beep", "hum", "rumble", "door", "radio"}
COLOURS = {"black", "white", "red", "cyan", "purple", "green", "blue", "yellow", "grey"}
SIDES = ("quorum", "mandate", "remnant")

# scene name -> allowed total seconds (all of them, for every branch and language)
RANGES = {
    "intro": (75, 100),
    "end-quorum": (40, 70),
    "end-mandate": (40, 70),
    "end-remnant": (40, 70),
    "end-hidden": (40, 70),
    "defeat": (7.5, 8.5),
    "win-quorum": (9.5, 10.5),
    "win-mandate": (9.5, 10.5),
    "win-remnant": (9.5, 10.5),
}


def read_names(text, start, stop, pattern):
    a = text.index(start)
    b = text.index(stop, a + 1) if stop else len(text)
    return set(re.findall(pattern, text[a:b], re.M))


def load_names():
    pictures_md = (DOCS / "PICTURES.md").read_text(encoding="utf-8")
    pictures = read_names(pictures_md, "## `art/scenes/`: beginning", "## `art/scenes/faces/`",
                          r"^\| ([a-z][a-z-]*) \|")
    pictures |= read_names(pictures_md, "## `art/scenes/`: later", "## `art/scenes/faces/`",
                           r"^\| ([a-z][a-z-]*) \|")
    faces = read_names(pictures_md, "## `art/scenes/faces/`", "## `art/scenes/parts/`",
                       r"^\| ([a-z]+) \|")
    parts = read_names(pictures_md, "## `art/scenes/parts/`", None, r"`([a-z]+)` \d")
    music_md = (DOCS / "MUSIC.md").read_text(encoding="utf-8")
    tunes = set(re.findall(r"^\| (title|briefing|defeat) \|", music_md, re.M))
    for side in re.findall(r"^\| (Quorum|Mandate|Remnant) \|", music_md, re.M):
        for kind in ("calm", "battle", "victory"):
            tunes.add(f"{side.lower()}-{kind}")
    return pictures, faces, parts, tunes


def strip_comment(line):
    out = []
    quoted = False
    for i, ch in enumerate(line):
        if ch == '"':
            quoted = not quoted
        if ch == "#" and not quoted and (i == 0 or line[i - 1].isspace()):
            break
        out.append(ch)
    return "".join(out)


def allowed_text(text):
    return all(0x20 <= ord(c) <= 0x7E or c in "æøåÆØÅ" for c in text)


class Scene:
    def __init__(self, path, names):
        self.path = path
        self.name = path.stem
        self.names = names
        self.faults = []
        self.cmds = []  # dicts: line, cmd, args, text, lang, sec, flags

    def fault(self, line, msg):
        self.faults.append(f"{self.path.name}:{line}: {msg}")

    def parse(self):
        pictures, faces, parts, tunes = self.names
        lines = self.path.read_text(encoding="utf-8").splitlines()
        for number, raw in enumerate(lines, 1):
            line = strip_comment(raw).strip()
            if not line:
                continue
            try:
                toks = shlex.split(line, comments=False)
            except ValueError as err:
                self.fault(number, f"quotes do not close: {err}")
                continue
            cmd, args = toks[0], toks[1:]
            c = {"line": number, "cmd": cmd, "args": args}
            ok = True
            if cmd == "scene":
                ok = len(args) == 1 and args[0] == self.name
                if not ok:
                    self.fault(number, f"scene name must be {self.name}")
            elif cmd == "music":
                ok = len(args) == 1 and args[0] in tunes
                if not ok:
                    self.fault(number, f"unknown tune {args}")
            elif cmd == "picture":
                ok = len(args) == 2 and args[0] in pictures and args[1] in TRANSITIONS
                if not ok:
                    self.fault(number, f"picture needs a name from PICTURES.md and {sorted(TRANSITIONS)}")
            elif cmd == "part":
                ok = self.check_part(number, args, parts, c)
            elif cmd == "stars":
                ok = len(args) == 1 and args[0] in ("0", "1", "2", "3")
                if not ok:
                    self.fault(number, "stars 0 to 3")
            elif cmd == "say":
                ok = self.check_say(number, args, c)
            elif cmd == "wait":
                ok = self.check_wait(number, args, c)
            elif cmd == "face":
                ok = len(args) == 2 and args[0] in faces and args[1] in ("left", "right")
                if not ok:
                    self.fault(number, "face needs a name from PICTURES.md and left or right")
            elif cmd == "effect":
                ok = self.check_effect(number, args)
            elif cmd == "sound":
                ok = len(args) == 1 and args[0] in SOUNDS
                if not ok:
                    self.fault(number, f"sound is one of {sorted(SOUNDS)}")
            elif cmd == "clear":
                ok = not args
            elif cmd == "choose":
                ok = self.check_choose(number, toks, c)
            elif cmd == "mark":
                ok = len(args) == 1 and re.fullmatch(r"[a-z_]+", args[0]) is not None
            elif cmd == "end":
                ok = not args
            else:
                self.fault(number, f"unknown command {cmd}")
                ok = False
            if ok:
                self.cmds.append(c)

    def check_part(self, number, args, parts, c):
        # part NAME x1 y1 to x2 y2 in SECONDS
        if len(args) != 8 or args[3] != "to" or args[6] != "in":
            self.fault(number, "part NAME x y to x y in SECONDS")
            return False
        name = args[0]
        if name not in parts:
            self.fault(number, f"unknown part {name}")
            return False
        try:
            x1, y1, x2, y2 = int(args[1]), int(args[2]), int(args[4]), int(args[5])
            sec = float(args[7])
        except ValueError:
            self.fault(number, "part coordinates are whole numbers, seconds a number")
            return False
        if not (0 <= x1 <= 319 and 0 <= x2 <= 319 and 0 <= y1 <= 151 and 0 <= y2 <= 151) or sec <= 0:
            self.fault(number, "part outside 0-319 x 0-151, or seconds not above 0")
            return False
        return True

    def check_say(self, number, args, c):
        if len(args) != 2 or args[0] not in ("da", "en"):
            self.fault(number, 'say da|en "text"')
            return False
        lang, text = args
        segments = text.split("|")
        if len(segments) > LINES_MAX:
            self.fault(number, f"{len(segments)} lines, at most {LINES_MAX}")
        for seg in segments:
            if not seg.strip():
                self.fault(number, "empty line in text")
            if len(seg) > SIGNS_PER_LINE:
                self.fault(number, f"line of {len(seg)} signs, at most {SIGNS_PER_LINE}: {seg!r}")
        if not allowed_text(text):
            self.fault(number, "only ASCII and æ ø å in texts")
        c.update(lang=lang, text=text, letters=len(text.replace("|", "")))
        return True

    def check_wait(self, number, args, c):
        if args == ["key"]:
            c["sec"] = 0.0
            self.fault(number, "wait key is not timed here; use seconds")
            return False
        try:
            c["sec"] = float(args[0])
        except (ValueError, IndexError):
            self.fault(number, "wait SECONDS")
            return False
        return len(args) == 1

    def check_effect(self, number, args):
        if not args:
            self.fault(number, "effect needs a name")
            return False
        kind, rest = args[0], args[1:]

        def number_arg(values):
            return len(values) == 1 and re.fullmatch(r"\d+(\.\d+)?", values[0]) is not None

        if kind in ("glitch", "shadow"):
            ok = number_arg(rest)
        elif kind in ("flash", "shake"):
            ok = rest == [] or number_arg(rest)
        elif kind == "tint":
            ok = len(rest) == 2 and rest[0] in COLOURS and number_arg(rest[1:])
        elif kind == "scanlines":
            ok = rest in (["on"], ["off"])
        else:
            ok = False
        if not ok:
            self.fault(number, f"effect {kind} is not in SCENES.md with these arguments")
        return ok

    def check_choose(self, number, toks, c):
        # choose da "a" "b" en "c" "d" -> flag_a flag_b
        if "->" not in toks:
            self.fault(number, "choose needs -> and two flags")
            return False
        arrow = toks.index("->")
        body, flags = toks[1:arrow], toks[arrow + 1:]
        if len(body) != 6 or body[0] != "da" or body[3] != "en" or len(flags) != 2:
            self.fault(number, 'choose da "a" "b" en "c" "d" -> flag_a flag_b')
            return False
        for label in body[1:3] + body[4:6]:
            if len(label) > 18:
                self.fault(number, f"option too long: {label!r}")
        c["flags"] = flags
        return True

    def timeline(self, cmds, lang):
        total = 0.0
        for c in cmds:
            if c["cmd"] == "picture":
                total += PICTURE_LOAD
            elif c["cmd"] == "wait" and "sec" in c:
                total += c["sec"]
            elif c["cmd"] == "say" and c.get("lang") == lang:
                total += c["letters"] / LETTERS_PER_SECOND
        return total

    def check_structure(self):
        cmds = self.cmds
        if not cmds or cmds[0]["cmd"] != "scene":
            self.fault(1, "the first command is scene NAME")
        # say da and say en come as pairs
        for i, c in enumerate(cmds):
            if c["cmd"] == "say":
                nxt = cmds[i + 1] if i + 1 < len(cmds) else None
                if c["lang"] == "da" and (nxt is None or nxt["cmd"] != "say" or nxt.get("lang") != "en"):
                    self.fault(c["line"], "say da must be followed by say en")
                if c["lang"] == "en" and (i == 0 or cmds[i - 1]["cmd"] != "say" or cmds[i - 1].get("lang") != "da"):
                    self.fault(c["line"], "say en must follow say da")
        active = 0
        for c in cmds:
            if c["cmd"] == "clear":
                active = 0
            elif c["cmd"] == "part":
                active += 1
                if active > PARTS_AT_ONCE:
                    self.fault(c["line"], f"more than {PARTS_AT_ONCE} parts at once")
        ends = [i for i, c in enumerate(cmds) if c["cmd"] == "end"]
        choose = [i for i, c in enumerate(cmds) if c["cmd"] == "choose"]
        marks = [i for i, c in enumerate(cmds) if c["cmd"] == "mark"]
        if not ends:
            self.fault(1, "no end")
            return []
        if not choose:
            if marks:
                self.fault(cmds[marks[0]]["line"], "mark without choose")
            first_end = ends[0]
            if first_end != len(cmds) - 1:
                self.fault(cmds[first_end + 1]["line"], "commands after end")
            return [("", cmds[:first_end])]
        ci = choose[0]
        flags = cmds[ci]["flags"]
        prefix = cmds[:ci]
        if any(c["cmd"] in ("end", "mark") for c in prefix):
            self.fault(cmds[ci]["line"], "end or mark before choose")
        rest = cmds[ci + 1:]
        branches = {}
        i = 0
        while i < len(rest):
            c = rest[i]
            if c["cmd"] != "mark" or c["args"][0] not in flags:
                self.fault(c["line"], "after choose only the marks of its flags")
                i += 1
                continue
            name = c["args"][0]
            i += 1
            body = []
            while i < len(rest) and rest[i]["cmd"] != "end":
                if rest[i]["cmd"] in ("mark", "choose"):
                    self.fault(rest[i]["line"], "no mark inside a branch")
                body.append(rest[i])
                i += 1
            if i >= len(rest):
                self.fault(c["line"], f"branch {name} has no end")
            else:
                body.append(rest[i])
                i += 1
            branches[name] = body
        for flag in flags:
            if flag not in branches:
                self.fault(cmds[ci]["line"], f"flag {flag} has no mark")
        return [(flag, prefix + branches.get(flag, [])) for flag in flags]


def main():
    names = load_names()
    pictures, faces, parts, tunes = names
    if len(pictures) < 20 or len(faces) != 5 or len(parts) < 10 or not tunes:
        print(f"could not read the names from docs: pictures {len(pictures)}, faces {len(faces)}, "
              f"parts {len(parts)}, tunes {len(tunes)}")
        return 1
    faults = []
    files = sorted(HERE.glob("*.scene"))
    found = {f.stem for f in files}
    for missing in sorted(set(RANGES) - found):
        faults.append(f"{missing}.scene: missing")
    for path in files:
        scene = Scene(path, names)
        scene.parse()
        branches = scene.check_structure()
        faults.extend(scene.faults)
        if not branches:
            continue
        low, high = RANGES.get(scene.name, (0, 10 ** 6))
        for label, cmds in branches:
            text = []
            for lang in ("da", "en"):
                seconds = scene.timeline(cmds, lang)
                text.append(f"{lang} {seconds:.1f} s")
                if not low <= seconds <= high:
                    faults.append(f"{path.name}: {lang} {seconds:.1f} s"
                                  f"{' (' + label + ')' if label else ''} outside {low}-{high} s")
            print(f"{path.name}{' [' + label + ']' if label else ''}: " + ", ".join(text)
                  + f" (wanted {low}-{high} s)")
    for fault in faults:
        print("FAULT " + fault)
    print("OK" if not faults else f"{len(faults)} fault(s)")
    return 1 if faults else 0


if __name__ == "__main__":
    sys.exit(main())
