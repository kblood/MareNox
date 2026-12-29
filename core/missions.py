#!/usr/bin/env python3
"""Missions: missions/*.toml -> core/missions.h, and a test that plays them. See missions/README.md and core/mission.h."""
import ctypes
import os
import re
import subprocess
import sys
import tempfile
import textwrap
import tomllib
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

CORE = Path(__file__).resolve().parent
ROOT = CORE.parent
SRC = Path(os.environ.get("MARENOX_MISSIONS", ROOT / "missions"))        # another folder: a copy to try things with
sys.path.insert(0, str(CORE))
import tables  # noqa: E402

SIDES = ["quorum", "mandate", "remnant"]
OPS = {n: int(v) for n, v in re.findall(r"#define NOX_(M[OCF]_\w+) (\d+)", (CORE / "mission.h").read_text())}
DEFS = {n: int(v) for n, v in re.findall(r"#define NOX_([UB]_\w+) (\d+)", (CORE / "tables.h").read_text())}
UNITS = {n[2:].lower(): v for n, v in DEFS.items() if n.startswith("U_")}
HOUSES = {n[2:].lower(): v for n, v in DEFS.items() if n.startswith("B_")}
MODES = {"move": 1, "attack": 2}
MOUSE_OPS = ("build", "make", "field", "fire")       # the orders a player gives with the mouse (the others are the core's calls in the head)
WORDS_TICKS = 120                                    # pc/hand.c HAND_SAY_TICKS: the words are up 12 s unless a click closes them
FORCE = None                              # --force F (person.py): the fighters of the enemy's unit lines times F, see read_table
LETTERS = ".sdrbci"
NAMES = [f"{s}-{i}" for s in SIDES for i in range(1, 7)]
sys.stdout.reconfigure(encoding="utf-8")


class Bad(Exception):
    pass


def need(ok, text):
    if not ok:
        raise Bad(text)


class Mission:
    def __init__(self, name):
        self.name = name
        self.m = m = tomllib.loads((SRC / f"{name}.toml").read_text(encoding="utf-8"))
        known = {"foe", "third", "night", "sand", "helium", "foe_sand", "foe_helium", "clock", "computer", "buildings", "units", "win", "hold", "lose", "map",
                 "places", "task", "won", "lost", "goal", "say", "timetable", "play"}
        need(not set(m) - known, f"unknown: {', '.join(set(m) - known)}")
        self.me, self.foe = SIDES.index(name.split("-")[0]), SIDES.index(m["foe"])
        need(self.me != self.foe, "we are the enemy")
        self.tags = []
        self.seen = set()
        self.words = [(k, self.text(k, m[k])) for k in ("task", "won", "lost")] + [(k, self.text(k, v)) for k, v in m.get("say", {}).items()]
        need("goal" in m, "a goal line: [goal] with en and da")
        self.goal = self.goal_text(m["goal"])
        self.map = self.read_map()
        self.table, foe_houses = self.read_table()
        self.bytes = self.pack(foe_houses)

    def text(self, key, t):
        for lang in ("en", "da"):
            lines = t[lang].split("|")
            need(len(lines) <= 3 and all(len(x) <= 36 for x in lines), f"{key}.{lang}: at most 3 lines of 36 signs: {[len(x) for x in lines]}")
            odd = {c for c in t[lang] if not (32 <= ord(c) < 127 or c in "æøåÆØÅ")}
            need(not odd, f"{key}.{lang}: the game has no letter {' '.join(map(ascii, odd))}")
            need(len(textwrap.wrap(t[lang].replace("|", " "), 31)) <= 4, f"{key}.{lang}: more than 4 rows of 31 signs on the C64's panel")
        return t["en"], t["da"]

    def goal_text(self, t):
        """the goal line over the map: one line of at most 40 signs, in the font"""
        for lang in ("en", "da"):
            x = t[lang]
            need(len(x) <= 40 and "|" not in x, f"goal.{lang}: one line of at most 40 signs: {len(x)}")
            odd = {c for c in x if not (32 <= ord(c) < 127 or c in "æøåÆØÅ")}
            need(not odd, f"goal.{lang}: the game has no letter {' '.join(map(ascii, odd))}")
        return t["en"], t["da"]

    def read_map(self):
        rows = [r for r in self.m["map"].split("\n") if r]
        need(len(rows) == 16 and all(len(r) == 16 for r in rows), "the map needs 16 lines of 16 letters")
        need(not set("".join(rows)) - set(LETTERS), "letters of the map: " + LETTERS)
        return "".join(rows).encode()

    def spot(self, w):
        if w.startswith("@"):
            need(w[1:] in self.m["places"], f"no place {w}")
            x, y = self.m["places"][w[1:]]
        else:
            x, y = (int(v) for v in w.split(","))
        need(1 <= x <= 30 and 1 <= y <= 30, f"{w}: tiles go from 1 to 30")
        return x, y

    def tag(self, w, new=False):
        if new:
            need(w not in self.tags, f"two things are called {w}")
            need(len(self.tags) < 8, "more than 8 names")
            self.tags.append(w)
        need(w in self.tags, f"nothing is called {w}")
        return self.tags.index(w)

    def side(self, w):
        return {"us": 0, "foe": 1}[w]

    def kind(self, w, of, slot=None):
        need(w in of, f"no kind {w}")
        if slot is not None:
            side = SIDES.index(self.side_of(w))
            need(side == (self.me if slot == 0 else self.foe) or slot and self.m.get("third") and side != self.me, f"{w} is not of that side")
        return of[w]

    def side_of(self, w):
        for s in ("u", "b"):
            of = UNITS if s == "u" else HOUSES
            if w in of:
                return SIDES[TAB[f"nox_{s}_side"][of[w]]]
        raise Bad(f"no kind {w}")

    def forced_counts(self):
        """--force F: the fighters of each enemy unit line times F, rounded, 1 to 8 a line. An order takes at most 8 units, so a
        group of lines (up to an order) that would be bigger gives back one unit at a time from its largest enemy line, never below 1.
        The houses and our units stay. Returns {line index: count} for the enemy fighter lines; trimmed lines are named."""
        out, group = {}, []
        for i, text in enumerate(self.m["timetable"].strip().split("\n")):
            w = text.split("#")[0].split()
            if len(w) < 3:
                continue
            if w[1] == "unit":
                n, k = int(w[2]), self.kind(w[3], UNITS)
                if TAB["nox_u_side"][k] != self.me and TAB["nox_u_damage"][k]:
                    group.append([i, min(8, max(1, int(n * FORCE + 0.5))), True, n])
                else:
                    group.append([i, n, False, n])
            elif w[1] in ("attack", "move", "hunt"):
                while sum(g[1] for g in group) > 8:
                    cands = [g for g in group if g[2] and g[1] > 1]
                    need(cands, f"an order of {sum(g[1] for g in group)} units with its lines at 1: the order takes 8")
                    g = max(cands, key=lambda g: g[1])
                    g[1] -= 1
                    print(f"  {self.name}: line {g[0] + 1} trimmed to {g[1]} (an order takes 8 units)")
                out.update({g[0]: g[1] for g in group})
                group = []
        out.update({g[0]: g[1] for g in group})
        return out

    def read_table(self):
        lines, last, foe_houses, fresh = [], 0, 0, 0
        self.forced = self.forced_counts() if FORCE is not None else {}
        for line, text in enumerate(self.m["timetable"].strip().split("\n")):
            w = text.split("#")[0].split()
            if not w:
                continue
            try:
                t, op = int(w[0]), w[1]
                need(t >= last, "the times go backwards")
                need(t <= 6553, "the times stop at 6553 seconds: the core counts ticks in 16 bits")
                name = None
                if "as" in w:
                    name = w[-1]
                    w = w[:w.index("as")]
                rows = []
                if op in ("house", "raise"):
                    k = self.kind(w[2], HOUSES)
                    ours = TAB["nox_b_side"][k] == self.me
                    need(ours or TAB["nox_b_side"][k] == self.foe or self.m.get("third"), f"{w[2]}: third = true is missing")
                    foe_houses += not ours
                    rows.append((OPS["MO_HOUSE" if op == "house" else "MO_RAISE"], k, self.tag(name, True) if name else 255, *self.spot(w[3])))
                elif op == "unit":
                    n, k = int(w[2]), self.kind(w[3], UNITS)
                    s = TAB["nox_u_side"][k]
                    need(s in (self.me, self.foe) or self.m.get("third"), f"{w[3]}: third = true is missing")
                    n = self.forced.get(line, n)
                    for i in range(n):
                        rows.append((OPS["MO_UNIT"], k, self.tag(name, True) if name and not i else 255, *self.spot(w[4])))
                    fresh += n
                elif op in MODES:
                    need(0 < fresh <= 8, f"an order is for 1 to 8 units, here are {fresh}")
                    rows.append((OPS["MO_GO"], MODES[op], 0, *self.spot(w[2])))
                    fresh = 0
                elif op == "hunt":
                    need(0 < fresh <= 8, f"an order is for 1 to 8 units, here are {fresh}")
                    rows.append((OPS["MO_HUNT"], self.tag(w[2]), 0, 0, 0))
                    fresh = 0
                elif op == "say":
                    names = [k for k, _ in self.words]
                    need(w[2] in names, f"no words {w[2]}")
                    self.seen.add(w[2])
                    rows.append((OPS["MO_SAY"], names.index(w[2]), 0, 0, 0))
                elif op == "computer":
                    rows.append((OPS["MO_COMPUTER"], 1, {"on": 1, "off": 0}[w[2]], 0, 0))
                elif op == "stone":
                    rows.append((OPS["MO_STONE"], int(w[2]), 0, *self.spot(w[3])))
                elif op == "dust":
                    x, y = self.spot(w[2])
                    need(x < 30 and y < 30, "dust: 2 x 2 tiles inside the map")
                    rows.append((OPS["MO_DUST"], 0, 0, x, y))
                elif op == "rich":
                    rows.append((OPS["MO_RICH"], self.side(w[2]), int(w[3]) // 10, int(w[4]), 0))
                elif op == "march":
                    rows.append((OPS["MO_MARCH"], MODES["attack"], 0, *self.spot(w[2])))
                else:
                    raise Bad(f"no such line: {op}")
            except (Bad, KeyError, ValueError, IndexError) as e:
                raise Bad(f"timetable, {text.strip()!r}: {e}") from None
            while t - last > 255:
                lines.append((255, OPS["MO_WAIT"], 0, 0, 0, 0))
                last += 255
            for r in rows:
                lines.append((t - last, *r))
                last = t
        lines.append((0, 0, 0, 0, 0, 0))
        missing = [k for k, _ in self.words[3:] if k not in self.seen]
        need(not missing, f"never said: {', '.join(missing)}")
        return lines, foe_houses

    def condition(self, text):
        w = text.split()
        try:
            c = w[0]
            if c in ("time", "helium", "sand"):
                v = int(w[1])
                need(c != "time" or v <= 6553, "time: at most 6553 seconds (the core counts ticks in 16 bits)")
                return OPS["MC_" + c.upper()], v & 255, v >> 8, 0, 0, 0
            if c in ("gone", "at"):
                names = w[2:] if c == "gone" else w[2:-1]
                n = int(w[1])
                need(1 <= n <= len(names), "how many of them?")
                return OPS["MC_" + c.upper()], sum(1 << self.tag(t) for t in names), n, *(self.spot(w[-1]) if c == "at" else (0, 0)), 0
            if c in ("no-houses", "no-fighters"):
                return OPS["MC_" + c.upper().replace("-", "_")], self.side(w[1]), 0, 0, 0, 0
            if c == "free":
                return OPS["MC_FREE"], 1, int(w[1]), *self.spot(w[2]), 0
            if c == "stand":
                return OPS["MC_STAND"], 0, int(w[1]), *self.spot(w[2]), 0
            if c == "houses":
                return OPS["MC_HOUSES"], self.kind(w[2], HOUSES), int(w[1]), 0, 0, 0
            if c == "units":
                return OPS["MC_UNITS"], self.kind(w[2], UNITS), int(w[1]), 0, 0, 0
            raise Bad("no such condition")
        except (Bad, KeyError, ValueError, IndexError) as e:
            raise Bad(f"condition {text!r}: {e}") from None

    def pack(self, foe_houses):
        m = self.m
        need(m["win"] and m["lose"], "a mission can be won and lost")
        win = b"".join(bytes(self.condition(c)) for c in m["win"]) + b"\0"
        lose = b"".join(bytes(self.condition(c)) for c in m["lose"]) + b"\0"
        at = 24 + len(win) + len(lose)
        need(at <= 128, f"{at} bytes of conditions, at most 128")
        for k, step in (("sand", 10), ("helium", 4), ("foe_sand", 10), ("foe_helium", 4), ("clock", 8)):
            need(m.get(k, 0) % step == 0 and 0 <= m.get(k, 0) // step < 256, f"{k}: steps of {step}, at most {255 * step}")
        need(0 <= m.get("night", 0) < 44, "night: 0 to 43")
        need(m.get("hold", 0) <= 200, "hold: at most 200 seconds")
        head = bytearray(24)
        head[0:4] = self.me, self.foe, bool(m.get("computer")) * OPS["MF_COMPUTER"] | bool(m.get("third")) * OPS["MF_THIRD"], m.get("night", 0)
        head[4:8] = m.get("sand", 400) // 10, m.get("helium", 0) // 4, m.get("foe_sand", 0) // 10, m.get("foe_helium", 0) // 4
        head[8:10] = m.get("clock", 0) // 8, max(1, round(m.get("hold", 0) / 0.8))
        for b, (key, of) in ((10, ("buildings", HOUSES)), (13, ("units", UNITS))):
            for w in m.get(key, []):
                k = self.kind(w, of, 0)
                head[b + (k >> 3)] |= 1 << (k & 7)
        head[16:21] = 24, 24 + len(win), at & 255, at >> 8, foe_houses
        return bytes(head) + win + lose + b"".join(bytes(r) for r in self.table)


TAB = {}
for _name, _body in re.findall(r"const \w+(?: char)? (nox_\w+)\[\w*\] = \{(.*?)\};", (CORE / "tables.c").read_text(), re.S):
    TAB[_name] = [int(v) for v in re.findall(r"-?\d+", re.sub(r"/\*.*?\*/", "", _body))]


# ---------------------------------------------------------------- the C header

def header(ms):
    out = ["/* Made by core/missions.py from missions/: do not edit. */", "#ifndef NOX_MISSIONS_H", "#define NOX_MISSIONS_H", '#include "nox_types.h"', ""]
    for m in ms:
        n = m.name.replace("-", "_")
        for what, data in (("rules", m.bytes), ("map", m.map)):
            out.append(f"static const nox_u8 msn_{what}_{n}[{len(data)}] = {{")
            out += ["    " + ", ".join(str(b) for b in data[i:i + 24]) + "," for i in range(0, len(data), 24)] + ["};"]
        out.append(f"/* words of {m.name}: number, English, Danish; 0 the task, 1 won, 2 lost */")
        out.append(f"static const char *const msn_words_{n}[] = {{")
        out += ["    " + ", ".join('"' + "".join(c if 32 <= ord(c) < 127 and c not in '"\\?' else "".join(f"\\{b:03o}" for b in c.encode()) for c in t) + '"' for t in w) + ","
                for _, w in m.words]
        out.append("    0};")
        out.append(f"/* the goal of {m.name}: English, Danish */")
        out.append(f"static const char *const msn_goal_{n}[] = {{")
        out.append("    " + ", ".join('"' + x + '"' for x in m.goal) + ", 0};")
    have = {m.name: m.name.replace("-", "_") for m in ms}
    out.append("/* by side * 6 + number: the goal line (English, Danish), 0 when not made yet */")
    out.append("static const char *const *const nox_msn_goal[18] = {"
               + ", ".join(f"msn_goal_{have[n]}" if n in have else "0" for n in NAMES) + "};")
    for what, typ in (("rules", "nox_u8"), ("map", "nox_u8"), ("words", "char *const")):
        out.append(f"/* by side * 6 + number; 0: not made yet */\nstatic const {typ} *const nox_msn_{what}[18] = {{"
                   + ", ".join(f"msn_{what}_{have[n]}" if n in have else "0" for n in NAMES) + "};")
    return "\n".join(out + ["", "#endif", ""])


# ---------------------------------------------------------------- the test

def library():
    import hashlib
    src = [CORE / f"{n}.c" for n in "nox see way move fight work ai tables mission".split()]
    h = hashlib.sha1(b"".join(p.read_bytes() for p in src + sorted(CORE.glob("nox*.h")) + [CORE / "tables.h", CORE / "mission.h"])).hexdigest()[:12]
    built = CORE / "built"
    built.mkdir(exist_ok=True)
    lib = built / f"missions-{h}.{'dll' if os.name == 'nt' else 'so'}"
    if not lib.exists():
        extra = built / "run.c"
        extra.write_text('#include "../nox.h"\nint run(int n) { int i; for (i = 0; i < n && nox_winner() == 255; i++) nox_tick(); return i; }\n')
        cc = os.environ.get("PC_CLANG", "C:/Program Files/LLVM/bin/clang.exe" if os.name == "nt" else "cc")
        tmp = Path(tempfile.mkdtemp(dir=built)) / lib.name
        names = "nox_mission nox_tick nox_ticks nox_checksum nox_winner nox_order nox_hit nox_can_build nox_build nox_make nox_field nox_fire run".split()
        names += "u_kind u_x u_y u_hp u_mode b_kind b_x b_y b_hp b_left b_qn b_chg m_ground m_occ m_amt g_sand g_he4 g_nb g_tag g_front g_nev g_ev c_unit c_bld".split()
        r = subprocess.run([cc, "-shared", "-O2", "-std=c89", "-Wall", "-Wextra", "-Werror", "-DNOX_MISSIONS", *map(str, src), str(extra), "-o", str(tmp),
                            *(["-fPIC"] if os.name != "nt" else [f"-Wl,/EXPORT:{n}" for n in names])], capture_output=True, text=True)
        if r.returncode:
            raise SystemExit(r.stderr)
        os.replace(tmp, lib)
    return lib


class War:
    def __init__(self, m, seed):
        self.m, self.c = m, ctypes.CDLL(str(library()))
        self.rules, self.map = ctypes.create_string_buffer(m.bytes, len(m.bytes)), ctypes.create_string_buffer(m.map, 256)
        r = self.c.nox_mission(self.rules, self.map, seed)
        need(r == 0, f"nox_mission says {r}")
        self.words_end = WORDS_TICKS         # the task is up at the start (pc/game.c war): a player reads it before any click

    def arr(self, name, n, t=ctypes.c_uint8):
        return (t * n).in_dll(self.c, name)

    def advance(self, n):
        """n ticks, one at a time, as the head plays them: the words the timetable says (NOX_EV_SAY) are up for WORDS_TICKS from their tick,
        and a click cannot be given while they are up (pc/hand.c hand_saying). Returns the words said in these ticks: (tick, number)"""
        said = []
        for _ in range(n):
            if self.c.nox_winner() & 255 != 255:
                break
            self.c.run(1)
            for i in range(self.arr("g_nev", 1)[0]):
                e = self.arr("g_ev", 48 * 4)[4 * i:4 * i + 4]
                if e[0] == 8:
                    self.words_end = self.tick + WORDS_TICKS
                    said.append((self.tick, e[1]))
        return said

    def words_on(self):
        return self.tick < self.words_end

    @property
    def tick(self):
        return self.c.nox_ticks() & 0xFFFF

    def units(self, slot):
        k, x, y = self.arr("u_kind", 80), self.arr("u_x", 80), self.arr("u_y", 80)
        return [(u, k[u], x[u], y[u]) for u in range(40 * slot, 40 * slot + 40) if k[u] != 255]

    def blds(self, slot):
        k, x, y = self.arr("b_kind", 48), self.arr("b_x", 48), self.arr("b_y", 48)
        return [(b, k[b], x[b], y[b]) for b in range(24 * slot, 24 * slot + 24) if k[b] != 255]

    def true(self, c):
        """A condition as mission.c sees it, for 'until'."""
        a, b = c[1], c[2]
        what = {v: k for k, v in OPS.items() if k.startswith("MC_")}[c[0]]
        v = a + 256 * b
        if what == "MC_TIME":
            return self.tick >= 10 * v
        if what == "MC_HELIUM":
            return self.arr("g_he4", 2, ctypes.c_uint16)[0] // 4 >= v
        if what == "MC_SAND":
            return self.arr("g_sand", 2, ctypes.c_uint16)[0] >= v
        if what in ("MC_GONE", "MC_AT"):
            tags, n = self.arr("g_tag", 8), 0
            for i in range(8):
                if a >> i & 1:
                    t = tags[i]
                    n += t == 0xFE if what == "MC_GONE" else t < 128 and max(abs(self.arr("u_x", 80)[t] - c[3]), abs(self.arr("u_y", 80)[t] - c[4])) <= 2
            return n >= b
        if what == "MC_NO_HOUSES":
            return not self.blds(a)
        if what == "MC_NO_FIGHTERS":
            return not any(TAB["nox_u_damage"][k] for _, k, _, _ in self.units(a))
        if what in ("MC_FREE", "MC_STAND"):
            near = [1 for _, k, x, y in self.units(what == "MC_FREE") if max(abs(x - c[3]), abs(y - c[4])) <= b and (what == "MC_FREE" or TAB["nox_u_damage"][k])]
            return bool(near) == (what == "MC_STAND")
        if what == "MC_HOUSES":
            return self.arr("c_bld", 24)[a] >= b
        return self.arr("c_unit", 18)[a] >= b

    def picture(self):
        g, o = self.arr("m_ground", 1024), self.arr("m_occ", 1024)
        rows = []
        for y in range(32):
            row = ""
            for x in range(32):
                c, t = LETTERS[g[y * 32 + x] & 7], o[y * 32 + x]
                if t & 128:
                    c = "H" if t & 127 < 24 else "E"
                elif t:
                    c = "u" if t - 1 < 40 else "x"
                row += c
            rows.append(row)
        return rows


class Play:
    """One list of orders."""

    def __init__(self, war, text):
        self.w, self.m = war, war.m
        self.lines = [li.split("#")[0].split() for li in text.strip().split("\n") if li.split("#")[0].strip()]
        self.at, self.left = 0, None

    def who(self, w):
        if w == "army":
            return [u for u, k, _, _ in self.w.units(0) if TAB["nox_u_damage"][k]]
        if w in UNITS:
            return [u for u, k, _, _ in self.w.units(0) if k == UNITS[w]]
        t = self.w.arr("g_tag", 8)[self.m.tag(w)]
        return [t] if t < 128 else []

    def do(self, w):
        c, op = self.w.c, w[0]
        if self.w.words_on() and (op in MOUSE_OPS or (op == "send" and w[1] not in UNITS)):
            return False                     # a click: the head waits until the words are read
        if op == "build":
            return c.nox_build(self.m.kind(w[1], HOUSES, 0), *self.m.spot(w[2])) & 255 != 255
        if op == "make":
            if self.left is None:
                self.left = int(w[1])
            k = self.m.kind(w[2], UNITS, 0)
            for b, _, _, _ in self.w.blds(0):
                while self.left and self.w.arr("b_qn", 48)[b] < 2 and c.nox_make(b, k) & 255:
                    self.left -= 1
            if self.left:
                return False
            self.left = None
            return True
        if op == "field":
            for b, k, _, _ in self.w.blds(0):
                if k in (HOUSES["hive"], HOUSES["refinery"]):
                    c.nox_field(b, *self.m.spot(w[1]))
            return True
        if op == "wait":
            return self.w.tick >= 10 * int(w[1])
        if op == "until":
            return self.w.true(self.m.condition(" ".join(w[1:])))
        if op in ("army", "send"):
            who, mode, to = ("army", w[1], w[2]) if op == "army" else (w[1], w[2], w[3])
            for u in self.who(who):
                c.nox_order(u, MODES[mode], *self.m.spot(to))
            return True
        if op == "hunt":
            t = self.w.arr("g_tag", 8)[self.m.tag(w[2])]
            for u in self.who(w[1]) if t < 0xFE else ():
                c.nox_hit(u, t)
            return True
        if op == "fire":
            t = [b for b, k, _, _ in self.w.blds(0) if k == HOUSES[w[1]]]
            return any(c.nox_fire(b, *self.m.spot(w[2])) & 255 for b in t)
        if op == "again":
            self.at = -1
            return True
        raise Bad(f"play: no such order {' '.join(w)}")

    def step(self):
        for _ in range(20):
            if self.at >= len(self.lines) or not self.do(self.lines[self.at]):
                return
            self.at += 1
            if self.at == 0:                                    # 'again': the rest in a second
                return


def play(m, seed, idle, verbose=False):
    """(won?, seconds, units and houses at the end)"""
    w = War(m, seed)
    lists = [] if idle else [Play(w, t) for t in m.m["play"]]
    longest = 2400
    was = None
    while w.c.nox_winner() & 255 == 255 and w.tick < longest * 10:
        for p in lists:
            p.step()
        said = w.advance(5)
        if verbose:
            for t, n in said:
                print(f"  {t / 10:6.1f} s  says: {m.words[n][1][0]}")
            now = tuple(tuple(sorted((n, sum(1 for x in xs if x[1] == k)) for n, k in of.items() if any(x[1] == k for x in xs)))
                        for s in (0, 1) for xs, of in ((w.blds(s), HOUSES), (w.units(s), UNITS)))
            if now != was or w.tick % 600 == 0:
                sand, he = w.arr("g_sand", 2, ctypes.c_uint16), w.arr("g_he4", 2, ctypes.c_uint16)
                show = lambda t: " ".join(f"{n}{'x' + str(c) if c > 1 else ''}" for n, c in t) or "-"  # noqa: E731
                print(f"  {w.tick / 10:6.1f} s  sand {sand[0]} he {he[0] // 4} | {show(now[0])} | {show(now[1])}  AGAINST  {show(now[2])} | {show(now[3])}")
                was = now
            if w.tick % 1500 == 0 or w.c.nox_winner() & 255 != 255:
                print(f"  map at {w.tick / 10:.0f} s (u, H ours; x, E the enemy's), night {w.arr('g_front', 1)[0]}")
                print("\n".join(f"    {y:2} {r}" for y, r in enumerate(w.picture())))
    won = w.c.nox_winner() & 255
    return None if won == 255 else won == m.me, w.tick / 10


def words_check():
    """the opening words: a click is refused while they are up (12 s) and given after; a plan that clicks at 0 s fails without this"""
    m = Mission("quorum-1")
    w = War(m, 1)
    p = Play(w, "build hive 10,20")
    early = p.do(p.lines[0])
    w.advance(WORDS_TICKS + 10)
    late = p.do(p.lines[0])
    ok = not early and late and w.tick >= WORDS_TICKS
    print(f"{'ok  ' if ok else 'FAIL'} words: a click at 0 s {'given' if early else 'refused'}, at {w.tick / 10:.1f} s {'given' if late else 'refused'}")
    return not ok


def test(name, verbose, idle):
    try:
        m = Mission(name)
        if verbose:
            r = play(m, 1, idle, True)
            print(f"{name}: {'won' if r[0] else 'no end' if r[0] is None else 'lost'} at {r[1]:.0f} s")
            return False
        res = [play(m, s, False) for s in range(1, 6)]
        lazy = [play(m, s, True) for s in (1, 2)]
    except (Bad, KeyError) as e:
        print(f"FAIL {name}: {e if isinstance(e, Bad) else 'missing: ' + str(e)}")
        return True
    say = lambda r: f"{'won' if r[0] else 'no end' if r[0] is None else 'lost'} {r[1]:.0f} s"  # noqa: E731
    # the last word of the timetable at which a good player has still not won: most of the story must be heard
    times = [int(li.split()[0]) for li in m.m["timetable"].split("\n") if li.split()[1:2] == ["say"]]
    soon = min((r[1] for r in res if r[0]), default=0)
    heard = sum(t < soon for t in times)
    why = [t for ok, t in ((sum(r[0] is True for r in res) >= 4, "the play must win with 4 of 5 seeds"), (all(r[0] is False for r in lazy), "who does nothing must lose"),
                           (heard * 3 >= len(times) * 2, f"won so soon that only {heard} of {len(times)} words are heard")) if not ok]
    ok = not why
    print(f"{'ok  ' if ok else 'FAIL'} {name}: played: {', '.join(map(say, res))}; idle: {', '.join(map(say, lazy))}; {len(m.bytes)} bytes" + "".join(f"\n     {t}" for t in why))
    return not ok


def main(args):
    global FORCE
    if "--force" in args:
        i = args.index("--force")
        FORCE = float(args[i + 1])
        args = args[:i] + args[i + 2:]
    have = [n for n in NAMES if (SRC / f"{n}.toml").exists()]
    if args[:1] == ["words"]:
        library()
        return words_check()
    if args[:1] == ["test"]:
        opts = [a for a in args[1:] if a.startswith("-")]
        names = [a for a in args[1:] if not a.startswith("-")] or have
        library()
        if len(names) == 1:
            return test(names[0], "-v" in opts, "--idle" in opts)
        with ThreadPoolExecutor(8) as pool:
            rs = list(pool.map(lambda n: subprocess.run([sys.executable, __file__, "test", n], capture_output=True, text=True, encoding="utf-8"), names))
        for r in rs:
            print(r.stdout + r.stderr, end="")
        return any(r.returncode for r in rs)
    ms = []
    for n in have:
        try:
            ms.append(Mission(n))
        except (Bad, KeyError) as e:
            print(f"FAIL {n}: {e}")
            return True
    (CORE / "missions.h").write_text(header(ms), encoding="utf-8", newline="\n")
    print(f"core/missions.h: {len(ms)} missions, {sum(len(m.bytes) for m in ms)} bytes of rules" + ("" if FORCE is None else f", enemy fighters times {FORCE}"))
    return False


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
