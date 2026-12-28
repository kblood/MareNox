#!/usr/bin/env python3
"""Plays Mare Nox scenes (scenes/<name>.scene) as a C64 would show them.

  python tools/scene.py check  <scene>                    says what is wrong
  python tools/scene.py frames <scene> --lang da --out DIR [--every N] [--pick 2,1]
  python tools/scene.py film   <scene> --lang da --out FILE.gif [--pick 2,1]
  python tools/scene.py sheet  <scene> --out FILE.png [--lang da] [--pick 2,1]
  python tools/scene.py web    OUTDIR [SCENE ...]         default: every scenes/*.scene
  python tools/scene.py letters [FILE.png]                writes the alphabet sheet

<scene> is a path, or a name for scenes/<name>.scene. --pick gives the answer to each
choose line in order (1 or 2; default 1). Needs Python, numpy and Pillow.
Pictures, parts and faces come from art/scenes/; a missing one becomes a dark card.
"""
from __future__ import annotations

import argparse
import base64
import json
import math
import sys
import zlib
from functools import lru_cache
from itertools import combinations, product
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
PIC_DIR = ROOT / "art" / "scenes"
PARTS_DIR = PIC_DIR / "parts"
FACES_DIR = PIC_DIR / "faces"
BUILT_DIR = ROOT / "built"
LETTERS_PNG = ROOT / "tools" / "letters.png"

W, H, PIC_H = 320, 200, 152
TEXT_SLOTS = {1: [176], 2: [168, 184], 3: [160, 176, 192]}
TYPE_CPS = 25.0          # letters a second
PART_FPS = 6.0           # frames of a part a second
FILM_FPS = 12.5
FILM_LIMIT = 8 * 1024 * 1024
KEY_HOLD = 3.0           # `wait key` holds this long in frames and film
CHOOSE_HOLD = 1.5        # the menu of a choose stays this long before the story goes on
END_HOLD = 1.0
BAND = round(0.4 * PIC_H)  # the shadow band, 40 % of the picture's height
MAX_CHOOSE = 4
MAX_SPRITES = 8
LANGS = ("da", "en")
TRANS = {"cut": 0.0, "fade": 1.0, "wipe": 0.6, "dissolve": 0.8, "scan": 1.0}
EFFECTS = {"glitch": 0.4, "flash": 0.2, "shake": 0.6, "tint": 2.0, "shadow": 5.0}
SOUNDS = ("blip", "beep", "hum", "rumble", "door", "radio")

# The 16 colours of the C64 (the same values as the other C64 previews in art/scenes).
PALETTE = np.array([
    (0, 0, 0), (255, 255, 255), (132, 47, 42), (120, 203, 198),
    (153, 77, 166), (90, 163, 76), (62, 49, 162), (234, 218, 112),
    (142, 80, 41), (85, 56, 0), (196, 108, 113), (74, 74, 74),
    (123, 123, 123), (169, 255, 159), (112, 100, 206), (178, 178, 178),
], dtype=np.uint8)
BLACK_IDX, WHITE_IDX, CYAN_IDX, DARK_GREY_IDX, GREY_IDX, LIGHT_GREY_IDX = 0, 1, 3, 11, 12, 15
TINT_COLOURS = {"black": 0, "white": 1, "red": 2, "cyan": 3, "purple": 4, "green": 5,
                "blue": 6, "yellow": 7, "grey": 12, "lightgrey": 15}
WEIGHTS = np.array([1.0, 2.0, 2.0])     # error weights of lightness, a, b (as in the C64 previews)
PENALTY = 0.04                          # per extra colour in a dark cell
BAYER = (np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16.0) - 0.46875

# ---------------------------------------------------------------- the alphabet
# 5 x 7 glyphs; rows of '#' and '.', separated by '/'. A lowercase letter has its
# x-height in rows 2 to 6, a descender in row 7. Drawn in an 8 x 8 cell, columns 1 to 5.
FONT_SRC = {
    " ": "", "!": "..#../..#../..#../..#../..#../...../..#..", '"': ".#.#./.#.#./.#.#./...../...../...../.....",
    "#": ".#.#./#####/.#.#./.#.#./#####/.#.#./.#.#.", "$": "..#../.####/#.#../.###./..#.#/####./..#..",
    "%": "##..#/##.#./...#./..#../.#.../.#.##/#..##", "&": ".##../#..#./#.#../.#.../#.#.#/#..#./.##.#",
    "'": "..#../..#../.#.../...../...../...../.....", "(": "...#./..#../.#.../.#.../.#.../..#../...#.",
    ")": ".#.../..#../...#./...#./...#./..#../.#...", "*": "...../#.#.#/.###./#####/.###./#.#.#/.....",
    "+": "...../..#../..#../#####/..#../..#../.....", ",": "...../...../...../...../..##./..#../.#...",
    "-": "...../...../...../#####/...../...../.....", ".": "...../...../...../...../...../.##../.##..",
    "/": "....#/....#/...#./..#../.#.../#..../#....", ":": "...../.##../.##../...../.##../.##../.....",
    ";": "...../.##../.##../...../.##../..#../.#...", "<": "...#./..#../.#.../#..../.#.../..#../...#.",
    "=": "...../...../#####/...../#####/...../.....", ">": ".#.../..#../...#./....#/...#./..#../.#...",
    "?": ".###./#...#/....#/...#./..#../...../..#..", "@": ".###./#...#/#.###/#.#.#/#.###/#..../.####",
    "0": ".###./#...#/#..##/#.#.#/##..#/#...#/.###.", "1": "..#../.##../..#../..#../..#../..#../.###.",
    "2": ".###./#...#/....#/...#./..#../.#.../#####", "3": "#####/...#./..#../...#./....#/#...#/.###.",
    "4": "...#./..##./.#.#./#..#./#####/...#./...#.", "5": "#####/#..../####./....#/....#/#...#/.###.",
    "6": "..##./.#.../#..../####./#...#/#...#/.###.", "7": "#####/....#/...#./..#../.#.../.#.../.#...",
    "8": ".###./#...#/#...#/.###./#...#/#...#/.###.", "9": ".###./#...#/#...#/.####/....#/...#./.##..",
    "A": ".###./#...#/#...#/#####/#...#/#...#/#...#", "B": "####./#...#/#...#/####./#...#/#...#/####.",
    "C": ".###./#...#/#..../#..../#..../#...#/.###.", "D": "###../#..#./#...#/#...#/#...#/#..#./###..",
    "E": "#####/#..../#..../####./#..../#..../#####", "F": "#####/#..../#..../####./#..../#..../#....",
    "G": ".###./#...#/#..../#.###/#...#/#...#/.####", "H": "#...#/#...#/#...#/#####/#...#/#...#/#...#",
    "I": ".###./..#../..#../..#../..#../..#../.###.", "J": "..###/...#./...#./...#./...#./#..#./.##..",
    "K": "#...#/#..#./#.#../##.../#.#../#..#./#...#", "L": "#..../#..../#..../#..../#..../#..../#####",
    "M": "#...#/##.##/#.#.#/#.#.#/#...#/#...#/#...#", "N": "#...#/##..#/#.#.#/#..##/#...#/#...#/#...#",
    "O": ".###./#...#/#...#/#...#/#...#/#...#/.###.", "P": "####./#...#/#...#/####./#..../#..../#....",
    "Q": ".###./#...#/#...#/#...#/#.#.#/#..#./.##.#", "R": "####./#...#/#...#/####./#.#../#..#./#...#",
    "S": ".####/#..../#..../.###./....#/....#/####.", "T": "#####/..#../..#../..#../..#../..#../..#..",
    "U": "#...#/#...#/#...#/#...#/#...#/#...#/.###.", "V": "#...#/#...#/#...#/#...#/#...#/.#.#./..#..",
    "W": "#...#/#...#/#...#/#.#.#/#.#.#/##.##/#...#", "X": "#...#/#...#/.#.#./..#../.#.#./#...#/#...#",
    "Y": "#...#/#...#/.#.#./..#../..#../..#../..#..", "Z": "#####/....#/...#./..#../.#.../#..../#####",
    "[": ".###./.#.../.#.../.#.../.#.../.#.../.###.", "\\": "#..../#..../.#.../..#../...#./....#/....#",
    "]": ".###./...#./...#./...#./...#./...#./.###.", "^": "..#../.#.#./#...#/...../...../...../.....",
    "_": "...../...../...../...../...../...../#####", "`": "#..../.#.../..#../...../...../...../.....",
    "a": "...../...../.###./....#/.####/#...#/.####", "b": "#..../#..../####./#...#/#...#/#...#/####.",
    "c": "...../...../.###./#..../#..../#...#/.###.", "d": "....#/....#/.####/#...#/#...#/#...#/.####",
    "e": "...../...../.###./#...#/#####/#..../.###.", "f": "..##./.#..#/.#.../####./.#.../.#.../.#...",
    "g": "...../...../.####/#...#/#...#/.####/....#/.###.", "h": "#..../#..../####./#...#/#...#/#...#/#...#",
    "i": "..#../...../.##../..#../..#../..#../.###.", "j": "...#./...../..##./...#./...#./...#./#..#./.##..",
    "k": "#..../#..../#..#./#.#../##.../#.#../#..#.", "l": ".##../..#../..#../..#../..#../..#../.###.",
    "m": "...../...../##.#./#.#.#/#.#.#/#...#/#...#", "n": "...../...../####./#...#/#...#/#...#/#...#",
    "o": "...../...../.###./#...#/#...#/#...#/.###.", "p": "...../...../####./#...#/####./#..../#....",
    "q": "...../...../.####/#...#/#...#/.####/....#/....#", "r": "...../...../#.##./##..#/#..../#..../#....",
    "s": "...../...../.####/#..../.###./....#/####.", "t": ".#.../.#.../####./.#.../.#.../.#..#/..##.",
    "u": "...../...../#...#/#...#/#...#/#..##/.##.#", "v": "...../...../#...#/#...#/#...#/.#.#./..#..",
    "w": "...../...../#...#/#...#/#.#.#/#.#.#/.#.#.", "x": "...../...../#...#/.#.#./..#../.#.#./#...#",
    "y": "...../...../#...#/#...#/.####/....#/.###./#....", "z": "...../...../#####/...#./..#../.#.../#####",
    "{": "..##./.#.../.#.../#..../.#.../.#.../..##.", "|": "..#../..#../..#../..#../..#../..#../..#..",
    "}": ".##../...#./...#./...#./...#./...#./.##..", "~": "...../...../.#.../#.#.#/...#./...../.....",
    "æ": "...../...../.####/#.#../#####/#..../.####", "ø": "...../...../.###./#..##/#.#.#/##..#/.###.",
    "å": "..#../.#.#./.###./.####/#...#/#...#/.####",
    "Æ": ".####/#.#../#.#../#####/#.#../#.#../#.###", "Ø": ".###./#..##/#.#.#/#.#.#/#.#.#/##..#/.###.",
    "Å": "..#../.#.#./.###./#...#/#####/#...#/#...#",
}
GLYPH_ORDER = "".join(chr(c) for c in range(32, 127)) + "æøåÆØÅ"


def build_font() -> dict:
    font = {}
    for ch, src in FONT_SRC.items():
        rows = src.split("/") if src else []
        if len(rows) > 8 or any(len(r) != 5 for r in rows):
            raise ValueError(f"glyph {ch!r} is not 5 x 8")
        rows += ["....."] * (8 - len(rows))
        glyph = np.zeros((8, 8), dtype=bool)
        for y, row in enumerate(rows):
            for x, c in enumerate(row):
                glyph[y, 1 + x] = c == "#"
        font[ch] = glyph
    return font


FONT = build_font()
assert set(GLYPH_ORDER) == set(FONT_SRC), "every glyph has a source row"


class SceneError(Exception):
    pass


class Report:
    def __init__(self):
        self.errors: list[str] = []
        self.notes: list[str] = []

    def error(self, msg):
        self.errors.append(msg)

    def note(self, msg):
        self.notes.append(msg)


# ---------------------------------------------------------------- colour
def oklab(rgb):
    """RGB 0..255 (any shape ending in 3) to OKLab."""
    s = np.asarray(rgb, dtype=np.float64) / 255.0
    lin = np.where(s <= 0.04045, s / 12.92, ((s + 0.055) / 1.055) ** 2.4)
    m1 = np.array([[0.412221, 0.536333, 0.051446], [0.211903, 0.680700, 0.107397],
                   [0.088302, 0.281719, 0.629979]])
    m2 = np.array([[0.210454, 0.793618, -0.004072], [1.977998, -2.428592, 0.450594],
                   [0.025904, 0.782772, -0.808676]])
    return np.cbrt(lin @ m1.T) @ m2.T


PAL_LAB = oklab(PALETTE)
# A cell: black plus up to three of the other 15 colours. Padded with black.
_sets, _extra = [], []
for _n in range(4):
    for _combo in combinations(range(1, 16), _n):
        _s = (0,) + _combo
        _sets.append(_s + (0,) * (4 - len(_s)))
        _extra.append(_n)
CELL_SETS = np.array(_sets)
CELL_EXTRA = np.array(_extra, dtype=np.float64)
COMBOS3 = np.array(list(combinations(range(16), 3)))


def c64_cells(dots):
    """Dots (h, w, 3) as the C64 shows them: each 4 x 8 cell holds black and at most 3 colours."""
    h, w, _ = dots.shape
    lab = oklab(dots)
    yy, xx = np.mgrid[0:h, 0:w]
    lightness = lab[..., 0].copy()
    lab[..., 0] = lightness + BAYER[yy % 4, xx % 4] * np.minimum(0.055, lightness / 4)
    err = (((lab[..., None, :] - PAL_LAB) ** 2) * WEIGHTS).sum(axis=-1)
    idx = np.empty((h, w), dtype=np.uint8)
    for cy in range(0, h, 8):
        for cx in range(0, w, 4):
            cell = err[cy:cy + 8, cx:cx + 4].reshape(32, 16)
            cand = cell[:, CELL_SETS]                       # (32, K, 4)
            total = cand.min(axis=2).sum(axis=0)            # (K,)
            mean_l = lightness[cy:cy + 8, cx:cx + 4].mean()
            total = total + PENALTY * CELL_EXTRA * max(0.0, 1.0 - 2.0 * mean_l)
            k = int(total.argmin())
            chosen = CELL_SETS[k]
            idx[cy:cy + 8, cx:cx + 4] = chosen[cand[:, k, :].argmin(axis=1)].reshape(8, 4)
    return PALETTE[idx]


def c64_picture(rgb):
    """320 x 200 RGB float: the top 152 lines become 160 x 152 double-wide dots."""
    dots = rgb[:PIC_H].reshape(PIC_H, W // 2, 2, 3).mean(axis=2)
    out = np.zeros((H, W, 3), dtype=np.uint8)
    out[:PIC_H] = np.repeat(c64_cells(dots), 2, axis=1)
    return out


def c64_face(rgb):
    dots = rgb.reshape(64, 32, 2, 3).mean(axis=2)
    return np.repeat(c64_cells(dots), 2, axis=1)


def quantize3(frames):
    """Parts: 3 colours of the C64 and transparent. All frames of a part share the 3."""
    alpha = frames[..., 3] > 127
    out = np.zeros(frames.shape, dtype=np.uint8)
    if not alpha.any():
        return out
    pix = frames[..., :3][alpha].astype(np.float64)
    err = (((oklab(pix)[:, None, :] - PAL_LAB[None]) ** 2) * WEIGHTS).sum(axis=-1)
    best = err[:, COMBOS3].min(axis=2).sum(axis=0)
    chosen = COMBOS3[int(best.argmin())]
    idx = chosen[err[:, chosen].argmin(axis=1)]
    out[..., :3][alpha] = PALETTE[idx]
    out[..., 3][alpha] = 255
    return out


# ---------------------------------------------------------------- scene text
def tokenize(line, no, rep):
    toks = []
    i, n = 0, len(line)
    while i < n:
        c = line[i]
        if c.isspace():
            i += 1
        elif c == "#":
            break
        elif c == '"':
            j = line.find('"', i + 1)
            if j < 0:
                rep.error(f"line {no}: a quote is not closed")
                break
            toks.append(("str", line[i + 1:j]))
            i = j + 1
        else:
            j = i
            while j < n and not line[j].isspace() and line[j] not in '"#':
                j += 1
            toks.append(("word", line[i:j]))
            i = j
    return toks


def check_text(text, where, rep, max_lines=3, max_signs=36):
    lines = text.split("|")
    if len(lines) > max_lines:
        rep.error(f"{where}: {len(lines)} lines, at most {max_lines}")
    for line in lines:
        if len(line) > max_signs:
            rep.error(f"{where}: a line of {len(line)} signs, at most {max_signs}: {line!r}")
        for ch in line:
            if ch not in FONT:
                rep.error(f"{where}: no letter for {ch!r}")
    return lines


def fnum(tok, where, rep):
    try:
        return float(tok)
    except ValueError:
        rep.error(f"{where}: {tok!r} is not a number")
        return None


def parse_line(no, op, args, scene, rep):
    where = f"line {no}"
    words = [a[1] if a[0] == "word" else None for a in args]

    def need_words(count):
        if len(args) != count or any(w is None for w in words):
            rep.error(f"{where}: {op} takes {count} words")
            return False
        return True

    if op == "scene":
        if need_words(1):
            scene["name"] = words[0]
    elif op == "music":
        if need_words(1):
            return {"op": "music", "name": words[0]}
    elif op == "picture":
        if len(args) in (1, 2) and all(w is not None for w in words):
            trans = words[1] if len(args) == 2 else "cut"
            if trans not in TRANS:
                rep.error(f"{where}: no transition {trans!r} (cut fade wipe dissolve scan)")
            else:
                return {"op": "picture", "name": words[0], "trans": trans}
        else:
            rep.error(f"{where}: picture takes a name and a transition")
    elif op == "part":
        ok = len(args) == 8 and words[3] == "to" and words[6] == "in"
        if not ok:
            rep.error(f"{where}: part takes: name x0 y0 to x1 y1 in seconds")
        else:
            nums = [int(words[i]) if words[i] and words[i].lstrip("-").isdigit() else None
                    for i in (1, 2, 4, 5)]
            secs = fnum(words[7], where, rep)
            if None in nums or secs is None:
                rep.error(f"{where}: positions must be whole numbers, seconds a number")
            elif not (0 <= nums[0] < W and 0 <= nums[2] < W and 0 <= nums[1] < PIC_H and 0 <= nums[3] < PIC_H):
                rep.error(f"{where}: positions are 0-319 and 0-151")
            else:
                return {"op": "part", "name": words[0], "x0": nums[0], "y0": nums[1],
                        "x1": nums[2], "y1": nums[3], "secs": secs}
    elif op == "stars":
        if need_words(1) and words[0].isdigit() and int(words[0]) <= 3:
            return {"op": "stars", "n": int(words[0])}
        rep.error(f"{where}: stars takes 0 to 3 layers")
    elif op == "say":
        if len(args) == 2 and args[0][0] == "word" and args[0][1] in LANGS and args[1][0] == "str":
            return {"op": "say_part", "lang": args[0][1], "text": args[1][1], "line": no}
        rep.error(f"{where}: say takes da or en and one quoted text")
    elif op == "wait":
        if len(args) == 1 and args[0][0] == "word" and args[0][1] == "key":
            return {"op": "wait", "key": True}
        if len(args) == 1 and args[0][0] == "word":
            secs = fnum(args[0][1], where, rep)
            if secs is not None:
                return {"op": "wait", "key": False, "secs": secs}
        else:
            rep.error(f"{where}: wait takes seconds or key")
    elif op == "face":
        if need_words(2) and words[1] in ("left", "right"):
            return {"op": "face", "name": words[0], "side": words[1]}
        rep.error(f"{where}: face takes a name and left or right")
    elif op == "effect":
        if not args or args[0][0] != "word":
            rep.error(f"{where}: effect takes a name")
            return None
        name = words[0]
        if name == "scanlines":
            if len(args) == 2 and words[1] in ("on", "off"):
                return {"op": "scan", "on": words[1] == "on"}
            rep.error(f"{where}: scanlines takes on or off")
        elif name == "tint":
            if len(args) in (2, 3) and words[1] in TINT_COLOURS and all(w is not None for w in words):
                dur = fnum(words[2], where, rep) if len(args) == 3 else EFFECTS["tint"]
                if dur is not None:
                    return {"op": "effect", "name": "tint", "arg": words[1], "dur": dur}
            else:
                rep.error(f"{where}: tint takes a colour ({' '.join(TINT_COLOURS)}) and seconds")
        elif name in EFFECTS:
            if len(args) in (1, 2) and all(w is not None for w in words):
                dur = fnum(words[1], where, rep) if len(args) == 2 else EFFECTS[name]
                if dur is not None:
                    return {"op": "effect", "name": name, "arg": None, "dur": dur}
            else:
                rep.error(f"{where}: {name} takes seconds")
        else:
            rep.error(f"{where}: no effect {name!r}")
    elif op == "sound":
        if need_words(1) and words[0] in SOUNDS:
            return {"op": "sound", "name": words[0]}
        rep.error(f"{where}: sound is one of {' '.join(SOUNDS)}")
    elif op == "clear":
        if not args:
            return {"op": "clear"}
        rep.error(f"{where}: clear takes nothing")
    elif op == "choose":
        options, i = {}, 0
        while i < len(args) and args[i][0] == "word" and args[i][1] in LANGS:
            if i + 2 >= len(args) or args[i + 1][0] != "str" or args[i + 2][0] != "str":
                break
            options[args[i][1]] = [args[i + 1][1], args[i + 2][1]]
            i += 3
        if sorted(options) != sorted(LANGS) or len(args) != i + 3 or args[i] != ("word", "->") \
                or args[i + 1][0] != "word" or args[i + 2][0] != "word":
            rep.error(f"{where}: choose da \"A\" \"B\" en \"A\" \"B\" -> mark1 mark2")
            return None
        for lang in LANGS:
            for opt in options[lang]:
                check_text(opt, f"{where} ({lang} option)", rep, max_lines=1, max_signs=34)
        return {"op": "choose", "options": options, "flags": [args[i + 1][1], args[i + 2][1]]}
    elif op == "mark":
        if need_words(1):
            return {"op": "mark", "name": words[0]}
    elif op == "end":
        if not args:
            return {"op": "end"}
        rep.error(f"{where}: end takes nothing")
    else:
        rep.error(f"{where}: no command {op!r}")
    return None


def parse_scene(path: Path, rep: Report) -> dict:
    scene = {"name": path.stem, "path": str(path), "commands": [], "marks": {}, "chooses": 0,
             "stars": 0}
    raw = []
    for no, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        toks = tokenize(line, no, rep)
        if toks:
            raw.append((no, toks))
    cmds, pending = [], None
    for no, toks in raw:
        if toks[0][0] != "word":
            rep.error(f"line {no}: a line starts with a quote")
            continue
        cmd = parse_line(no, toks[0][1], toks[1:], scene, rep)
        if cmd is None:
            continue
        cmd["line"] = no
        if cmd["op"] == "say_part":
            if pending is not None and pending["lang"] != cmd["lang"]:
                cmds.append({"op": "say", "text": {pending["lang"]: pending["text"], cmd["lang"]: cmd["text"]},
                             "line": pending["line"]})
                pending = None
            else:
                if pending is not None:
                    rep.error(f"line {pending['line']}: say {pending['lang']} has no partner (say da and say en)")
                pending = cmd
            continue
        if pending is not None:
            rep.error(f"line {pending['line']}: say {pending['lang']} has no partner (say da and say en)")
            pending = None
        cmds.append(cmd)
    if pending is not None:
        rep.error(f"line {pending['line']}: say {pending['lang']} has no partner (say da and say en)")
    fixed = []
    for cmd in cmds:
        if cmd["op"] == "say":
            for lang in LANGS:
                check_text(cmd["text"].get(lang, ""), f"line {cmd['line']} ({lang})", rep)
            if set(cmd["text"]) != set(LANGS):
                rep.error(f"line {cmd['line']}: say needs da and en")
        if cmd["op"] == "choose":
            cmd["id"] = scene["chooses"]
            scene["chooses"] += 1
        if cmd["op"] == "mark":
            if cmd["name"] in scene["marks"]:
                rep.error(f"line {cmd['line']}: mark {cmd['name']} is already there")
            scene["marks"][cmd["name"]] = len(fixed)
        if cmd["op"] == "stars":
            scene["stars"] += 1
        fixed.append(cmd)
    scene["commands"] = fixed
    for cmd in fixed:
        if cmd["op"] == "choose":
            for flag in cmd["flags"]:
                if flag not in scene["marks"]:
                    rep.error(f"line {cmd['line']}: no mark {flag} to go to")
    if scene["chooses"] > MAX_CHOOSE:
        rep.error(f"{scene['chooses']} choose lines; at most {MAX_CHOOSE} a scene")
    return scene


def resolve_scene(arg: str) -> Path:
    p = Path(arg)
    if p.is_file():
        return p
    q = ROOT / "scenes" / (arg if arg.endswith(".scene") else arg + ".scene")
    if q.is_file():
        return q
    raise SceneError(f"no scene {arg!r}")


def load_scene(arg: str, rep: Report) -> dict:
    path = resolve_scene(arg)
    scene = parse_scene(path, rep)
    if rep.errors:
        raise SceneError("\n".join(rep.errors))
    return scene


def parse_picks(text: str, chooses: int) -> list[int]:
    if not text or chooses == 0:
        return [1] * chooses
    try:
        picks = [int(x) for x in text.split(",")]
    except ValueError:
        raise SceneError("--pick takes numbers such as 2,1")
    if len(picks) != chooses or any(p not in (1, 2) for p in picks):
        raise SceneError(f"--pick needs {chooses} answers of 1 or 2 (the scene has {chooses} choose lines)")
    return picks


# ---------------------------------------------------------------- timeline
def compile_timeline(scene: dict, lang: str, picks: list[int]) -> dict:
    """Runs the script once. Times in seconds; the events are in time order."""
    cmds, marks = scene["commands"], scene["marks"]
    events, t, pc, steps, part_id, star_n = [], 0.0, 0, 0, 0, 0
    while pc < len(cmds):
        steps += 1
        if steps > 20000:
            raise SceneError("the script runs round forever (check the marks)")
        cmd = cmds[pc]
        pc += 1
        op = cmd["op"]
        if op == "music":
            events.append({"t": t, "op": "music", "name": cmd["name"]})
        elif op == "picture":
            dur = TRANS[cmd["trans"]]
            events.append({"t": t, "op": "pic", "name": cmd["name"], "trans": cmd["trans"], "dur": dur})
            t += dur
        elif op == "part":
            events.append({"t": t, "op": "part", "id": part_id, "name": cmd["name"], "x0": cmd["x0"],
                           "y0": cmd["y0"], "x1": cmd["x1"], "y1": cmd["y1"], "dur": cmd["secs"]})
            part_id += 1
        elif op == "stars":
            seed = (zlib.crc32(scene["name"].encode()) + 104729 * star_n) & 0xFFFFFFFF
            star_n += 1
            events.append({"t": t, "op": "stars", "n": cmd["n"], "seed": seed})
        elif op == "say":
            lines = cmd["text"][lang].split("|")
            n = sum(len(x) for x in lines)
            events.append({"t": t, "op": "say", "lines": lines, "n": n, "end": t + n / TYPE_CPS})
            t += n / TYPE_CPS
        elif op == "wait":
            if cmd["key"]:
                events.append({"t": t, "op": "waitkey", "hold": KEY_HOLD})
                t += KEY_HOLD
            else:
                t += cmd["secs"]
        elif op == "face":
            events.append({"t": t, "op": "face", "name": cmd["name"], "side": cmd["side"]})
        elif op == "effect":
            events.append({"t": t, "op": "effect", "name": cmd["name"], "dur": cmd["dur"], "arg": cmd["arg"]})
            t += cmd["dur"]
        elif op == "scan":
            events.append({"t": t, "op": "scan", "on": cmd["on"]})
        elif op == "sound":
            events.append({"t": t, "op": "sound", "name": cmd["name"]})
        elif op == "clear":
            events.append({"t": t, "op": "clear"})
        elif op == "choose":
            pick = picks[cmd["id"]]
            flag = cmd["flags"][pick - 1]
            events.append({"t": t, "op": "choose", "id": cmd["id"], "options": cmd["options"][lang],
                           "pick": pick, "dur": CHOOSE_HOLD})
            events.append({"t": t, "op": "flag", "name": flag})
            t += CHOOSE_HOLD
            pc = marks[flag]
        elif op == "end":
            events.append({"t": t, "op": "end"})
            break
    return {"lang": lang, "picks": list(picks), "events": events, "duration": t + END_HOLD}


def timeline_key(lang, picks):
    return f"{lang}|{','.join(str(p) for p in picks)}"


def all_picks(scene):
    return [list(p) for p in product((1, 2), repeat=scene["chooses"])]


def state_at(events, T):
    st = {"pic": None, "prev": None, "trans": "cut", "pic_t": 0.0, "pic_dur": 0.0, "parts": {},
          "face": None, "say": None, "choose": None, "stars": None, "scan": False, "effects": []}
    for e in events:
        if e["t"] > T + 1e-9:
            break
        op = e["op"]
        if op == "pic":
            st["prev"], st["pic"], st["trans"] = st["pic"], e["name"], e["trans"]
            st["pic_t"], st["pic_dur"] = e["t"], e["dur"]
        elif op == "part":
            st["parts"][e["id"]] = e
        elif op == "clear":
            st["parts"], st["face"] = {}, None
        elif op == "face":
            st["face"] = e
        elif op == "say":
            st["say"], st["choose"] = e, None
        elif op == "choose":
            st["choose"], st["say"] = e, None
        elif op == "stars":
            st["stars"] = e
        elif op == "scan":
            st["scan"] = e["on"]
        elif op == "effect":
            st["effects"].append(e)
    if st["choose"] is not None and T >= st["choose"]["t"] + st["choose"]["dur"]:
        st["choose"] = None
    return st


@lru_cache(maxsize=None)
def star_points(seed, layer):
    """Candidate star places of one layer: (index, x, y). The same numbers as the web page."""
    count = {1: 120, 2: 60, 3: 30}[layer]
    s = (seed + layer * 7919) & 0xFFFFFFFF
    out = []
    for i in range(count):
        s = (1664525 * s + 1013904223) & 0xFFFFFFFF
        x = (s >> 8) % W
        s = (1664525 * s + 1013904223) & 0xFFFFFFFF
        y = (s >> 8) % PIC_H
        out.append((i, x, y))
    return tuple(out)


def dissolve_mask(p):
    tile = np.arange(40 * 19, dtype=np.int64).reshape(19, 40)
    hv = (tile * 0x9E3779B1) & 0xFFFFFFFF
    vis = hv / 4294967296.0 < p
    return np.repeat(np.repeat(vis, 8, axis=0), 8, axis=1)


def transition(old, new, kind, p):
    if p >= 1 or kind == "cut":
        return new.copy()
    if kind == "fade":
        if p < 0.5:
            return (old * (1 - 2 * p)).astype(np.uint8)
        return (new * (2 * p - 1)).astype(np.uint8)
    out = old.copy()
    if kind == "wipe":
        b = int(p * W)
        out[:, :b] = new[:, :b]
    elif kind == "scan":
        b = int(p * PIC_H)
        out[:b] = new[:b]
        if 0 < b < PIC_H:
            out[b] = PALETTE[WHITE_IDX]
    elif kind == "dissolve":
        vis = dissolve_mask(p)
        out[vis] = new[vis]
    return out


def shift(a, dx, dy):
    out = np.zeros_like(a)
    h, w = a.shape[:2]
    ys, yd = (slice(0, h - dy), slice(dy, h)) if dy >= 0 else (slice(-dy, h), slice(0, h + dy))
    xs, xd = (slice(0, w - dx), slice(dx, w)) if dx >= 0 else (slice(-dx, w), slice(0, w + dx))
    out[yd, xd] = a[ys, xs]
    return out


def draw_text(arr, x, y, s, colour):
    rgb = PALETTE[colour]
    for k, ch in enumerate(s):
        x0 = x + 8 * k
        if x0 + 8 > arr.shape[1]:
            break
        arr[y:y + 8, x0:x0 + 8][FONT.get(ch, FONT["?"])] = rgb


def centred_x(s, width=W):
    return max(0, (width - 8 * len(s)) // 2)


class Assets:
    """Converted pictures, parts and faces, made once per run."""

    def __init__(self, rep: Report):
        self.rep = rep
        self.cache = {}

    def _get(self, key, make):
        if key not in self.cache:
            self.cache[key] = make()
        return self.cache[key]

    def picture(self, name):
        return self._get(("pic", name), lambda: self._make_picture(name))

    def _make_picture(self, name):
        path = PIC_DIR / f"{name}.png"
        if not path.exists():
            self.rep.note(f"picture {name}: not painted yet, a dark card is used")
            return card(name)
        with Image.open(path) as im:
            im = im.convert("RGBA")
        if im.size != (W, H):
            self.rep.error(f"picture {name}: is {im.size[0]} x {im.size[1]}, must be 320 x 200")
            return card(name)
        arr = np.asarray(im).astype(np.float64)
        return c64_picture(arr[..., :3] * (arr[..., 3:4] / 255.0))

    def part(self, name):
        return self._get(("part", name), lambda: self._make_part(name))

    def _make_part(self, name):
        path = PARTS_DIR / f"{name}.png"
        if not path.exists():
            self.rep.note(f"part {name}: not drawn yet, a card is used")
            return part_card(name)
        with Image.open(path) as im:
            arr = np.asarray(im.convert("RGBA"))
        fh = arr.shape[0]
        fw = fh * 8 // 7
        if arr.shape[1] % fw:
            self.rep.error(f"part {name}: width {arr.shape[1]} is not a row of {fw} x {fh} frames")
            return part_card(name)
        frames = arr.reshape(fh, arr.shape[1] // fw, fw, 4).transpose(1, 0, 2, 3)
        return quantize3(frames)

    def face(self, name):
        return self._get(("face", name), lambda: self._make_face(name))

    def _make_face(self, name):
        path = FACES_DIR / f"{name}.png"
        if not path.exists():
            self.rep.note(f"face {name}: not painted yet, a card is used")
            return face_card(name)
        with Image.open(path) as im:
            arr = np.asarray(im.convert("RGBA")).astype(np.float64)
        if arr.shape[0] != 64 or arr.shape[1] % 64:
            self.rep.error(f"face {name}: must be 4 frames of 64 x 64 in a row")
            return face_card(name)
        n = arr.shape[1] // 64
        if n != 4:
            self.rep.error(f"face {name}: {n} frames, must be 4 (still, mouth half, mouth open, blink)")
        frames = arr.reshape(64, n, 64, 4).transpose(1, 0, 2, 3)
        return np.stack([c64_face(f[..., :3] * (f[..., 3:4] / 255.0)) for f in frames[:4]])

    def music_file(self, name):
        for cand in (BUILT_DIR / "music" / f"{name}.wav", BUILT_DIR / f"{name}.wav"):
            if cand.is_file():
                return cand
        return None


def card(name):
    arr = np.zeros((H, W, 3), dtype=np.uint8)
    arr[:PIC_H, :2] = arr[:PIC_H, -2:] = arr[:2, :] = arr[PIC_H - 2:PIC_H, :] = PALETTE[DARK_GREY_IDX]
    text = name[:36]
    draw_text(arr, centred_x(text), 84, text, LIGHT_GREY_IDX)
    draw_text(arr, centred_x("NOT PAINTED YET"), 100, "NOT PAINTED YET", GREY_IDX)
    return arr


def part_card(name):
    arr = np.zeros((21, 24, 3), dtype=np.uint8)
    arr[0, :] = arr[-1, :] = arr[:, 0] = arr[:, -1] = PALETTE[GREY_IDX]
    arr[1:-1, 1:-1] = PALETTE[DARK_GREY_IDX]
    draw_text(arr, 0, 7, name[:3], LIGHT_GREY_IDX)
    out = np.zeros((1, 21, 24, 4), dtype=np.uint8)
    out[0, ..., :3] = arr
    out[0, ..., 3] = 255
    return out


def face_card(name):
    frame = np.zeros((64, 64, 3), dtype=np.uint8)
    frame[0, :] = frame[-1, :] = frame[:, 0] = frame[:, -1] = PALETTE[DARK_GREY_IDX]
    draw_text(frame, centred_x(name[:7], 64), 28, name[:7], LIGHT_GREY_IDX)
    return np.stack([frame] * 4)


BLACK_SCREEN = np.zeros((H, W, 3), dtype=np.uint8)


def paste(dst, frame_rgba, x, y):
    fh, fw = frame_rgba.shape[:2]
    x0, y0 = max(x, 0), max(y, 0)
    x1, y1 = min(x + fw, W), min(y + fh, PIC_H)
    if x1 <= x0 or y1 <= y0:
        return
    src = frame_rgba[y0 - y:y1 - y, x0 - x:x1 - x]
    opaque = src[..., 3:4] > 0
    region = dst[y0:y1, x0:x1]
    region[...] = np.where(opaque, src[..., :3], region)


PAL_INT = PALETTE.astype(np.int32)


def packed(rgb):
    """RGB dots as one number each (r * 65536 + g * 256 + b)."""
    rgb = rgb.astype(np.uint32)
    return (rgb[..., 0] << 16) | (rgb[..., 1] << 8) | rgb[..., 2]


PAL_KEYS = packed(PALETTE)
PAL_ORDER = np.argsort(PAL_KEYS)


def to_c64(screen):
    """Effects blend colours; the C64 has only its 16, so every dot goes to the nearest one."""
    keys = packed(screen).reshape(-1)
    uniq, inverse = np.unique(keys, return_inverse=True)
    rgb = np.stack([(uniq >> 16) & 255, (uniq >> 8) & 255, uniq & 255], axis=1).astype(np.int32)
    nearest = ((rgb[:, None, :] - PAL_INT[None]) ** 2).sum(axis=2).argmin(axis=1)
    return PALETTE[nearest[inverse.reshape(-1)]].reshape(screen.shape)


def palette_index(screen):
    """Index 0 to 15 of each dot; the screen must already hold only the 16 colours."""
    pos = np.searchsorted(PAL_KEYS[PAL_ORDER], packed(screen))
    return PAL_ORDER[pos].astype(np.uint8)


def render(events, T, assets: Assets) -> np.ndarray:
    """The screen at time T, 320 x 200 RGB in the C64 colours."""
    st = state_at(events, T)
    cur = assets.picture(st["pic"]) if st["pic"] else BLACK_SCREEN
    old = assets.picture(st["prev"]) if st["prev"] else BLACK_SCREEN
    p = 1.0 if st["pic_dur"] <= 0 else min(1.0, (T - st["pic_t"]) / st["pic_dur"])
    pic = transition(old[:PIC_H], cur[:PIC_H], st["trans"], p)
    if st["stars"] and st["stars"]["n"]:
        black = ~cur[:PIC_H].any(axis=2)
        for layer in range(1, st["stars"]["n"] + 1):
            for i, x, y in star_points(st["stars"]["seed"], layer):
                if layer == 2 and math.floor((T + i * 0.13) / 0.8) % 2 != 0:
                    continue
                if layer == 3:
                    x = (x - math.floor(T / 1.6)) % W
                if black[y, x]:
                    pic[y, x] = PALETTE[{1: DARK_GREY_IDX, 2: LIGHT_GREY_IDX, 3: WHITE_IDX}[layer]]
    for part in st["parts"].values():
        frames = assets.part(part["name"])
        dt = T - part["t"]
        p = min(1.0, dt / max(part["dur"], 1e-6))
        x = int(math.floor(part["x0"] + (part["x1"] - part["x0"]) * p + 0.5))
        y = int(math.floor(part["y0"] + (part["y1"] - part["y0"]) * p + 0.5))
        paste(pic, frames[int(dt * PART_FPS) % len(frames)], x, y)
    if st["face"]:
        faces = assets.face(st["face"]["name"])
        say = st["say"]
        if say and say["t"] <= T < say["end"]:
            idx = [0, 1, 2, 1][int(T * 6.25) % 4]
        else:
            idx = 3 if (T % 3.7) < 0.12 else 0
        if idx >= len(faces):
            idx = 0
        x = 16 if st["face"]["side"] == "left" else 240
        paste(pic, np.concatenate([faces[idx], np.full((64, 64, 1), 255, np.uint8)], axis=2), x, 88)
    active = [e for e in st["effects"] if e["t"] <= T < e["t"] + e["dur"]]

    def of(name):
        return [e for e in active if e["name"] == name]

    for e in of("shadow"):
        top = PIC_H - (PIC_H + BAND) * ((T - e["t"]) / e["dur"])
        t0 = int(math.floor(top + 0.5))
        a, b = max(t0, 0), min(t0 + BAND, PIC_H)
        if b > a:
            pic[a:b] = (pic[a:b] * 0.45 + PALETTE[TINT_COLOURS["blue"]] * 0.55).astype(np.uint8)
    for e in of("tint"):
        pic[:] = (pic * 0.6 + PALETTE[TINT_COLOURS[e["arg"]]] * 0.4).astype(np.uint8)
    for e in of("glitch"):
        rng = np.random.default_rng(int(T * FILM_FPS) + int(e["t"] * 1000))
        for _ in range(5):
            y = int(rng.integers(0, PIC_H))
            h = int(rng.integers(1, 7))
            dx = int(rng.integers(-16, 17))
            pic[y:y + h] = np.roll(pic[y:y + h], dx, axis=1)
    for e in of("shake"):
        p = (T - e["t"]) / e["dur"]
        rng = np.random.default_rng(int(T * FILM_FPS) + 99991 + int(e["t"] * 1000))
        dx = int(int(rng.integers(-7, 8)) * (1 - p))
        dy = int(int(rng.integers(-3, 4)) * (1 - p))
        pic = shift(pic, dx, dy)
    if st["scan"]:
        pic[1::2] = (pic[1::2] * 0.7).astype(np.uint8)
    if of("flash"):
        pic[:] = PALETTE[WHITE_IDX]
    screen = np.zeros((H, W, 3), dtype=np.uint8)
    screen[:PIC_H] = pic
    screen = to_c64(screen)
    if st["choose"]:
        ch = st["choose"]
        for i, option in enumerate(ch["options"]):
            sel = i + 1 == ch["pick"]
            text = ("> " if sel else "  ") + option
            draw_text(screen, centred_x(text), TEXT_SLOTS[2][i], text, CYAN_IDX if sel else LIGHT_GREY_IDX)
    elif st["say"]:
        say = st["say"]
        left = min(say["n"], int((T - say["t"]) * TYPE_CPS) + 1)
        slots = TEXT_SLOTS[len(say["lines"])]
        for i, line in enumerate(say["lines"]):
            show = line[:max(left, 0)]
            left -= len(line)
            draw_text(screen, centred_x(line), slots[i], show, WHITE_IDX)
    return screen


def film_frames(tl, assets, every=1):
    n = int(math.ceil(tl["duration"] * FILM_FPS))
    for i in range(n):
        if i % every == 0:
            yield i, i / FILM_FPS, render(tl["events"], i / FILM_FPS, assets)


# ---------------------------------------------------------------- commands
def print_report(rep):
    for note in rep.notes:
        print(f"note: {note}")
    for err in rep.errors:
        print(f"error: {err}")


def sprite_check(tl, assets, rep, where):
    """At most 8 hardware sprites on a screen: a part of 24 x 21 is one, of 48 x 42 four."""
    active = {}
    for e in tl["events"]:
        if e["op"] == "part":
            frames = assets.part(e["name"])
            fh, fw = frames.shape[1], frames.shape[2]
            active[e["id"]] = -(-fw // 24) * -(-fh // 21)
            if sum(active.values()) > MAX_SPRITES:
                rep.error(f"{where}: {sum(active.values())} sprites at {e['t']:.1f} s, at most {MAX_SPRITES}")
                return
        elif e["op"] == "clear":
            active = {}


def cmd_check(args):
    rep = Report()
    scene = load_scene(args.scene, rep)
    assets = Assets(rep)
    for cmd in scene["commands"]:
        if cmd["op"] == "picture":
            assets.picture(cmd["name"])
        elif cmd["op"] == "part":
            assets.part(cmd["name"])
        elif cmd["op"] == "face":
            assets.face(cmd["name"])
        elif cmd["op"] == "music" and assets.music_file(cmd["name"]) is None:
            rep.note(f"music {cmd['name']}: no WAV in built/, the web page plays it silent")
    summary = []
    for lang in LANGS:
        for picks in all_picks(scene):
            tl = compile_timeline(scene, lang, picks)
            sprite_check(tl, assets, rep, f"{lang} {picks}")
            if picks == [1] * scene["chooses"]:
                summary.append(f"{lang}: {tl['duration']:.1f} s")
    print(f"scene {scene['name']}: {len(scene['commands'])} commands, {scene['chooses']} choose lines, "
          + ", ".join(summary))
    print_report(rep)
    if rep.errors:
        return 1
    print("OK")
    return 0


def cmd_frames(args):
    rep = Report()
    scene = load_scene(args.scene, rep)
    tl = compile_timeline(scene, args.lang, parse_picks(args.pick, scene["chooses"]))
    assets = Assets(rep)
    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)
    count = 0
    for i, T, screen in film_frames(tl, assets, args.every):
        Image.fromarray(screen).save(out / f"{i:05d}_{T:06.2f}s.png")
        count += 1
    print(f"{count} frames in {out} ({tl['duration']:.1f} s, {args.lang})")
    print_report(rep)
    return 1 if rep.errors else 0


def cmd_film(args):
    rep = Report()
    scene = load_scene(args.scene, rep)
    tl = compile_timeline(scene, args.lang, parse_picks(args.pick, scene["chooses"]))
    assets = Assets(rep)
    frames = []
    for _, _, screen in film_frames(tl, assets):
        idx = palette_index(screen)
        im = Image.frombuffer("P", (W, H), idx.tobytes(), "raw", "P", 0, 1)
        im.putpalette(PALETTE.flatten().tolist())
        frames.append(im)
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    frames[0].save(out, save_all=True, append_images=frames[1:], duration=int(round(1000 / FILM_FPS)),
                   loop=0, optimize=True)
    size = out.stat().st_size
    print(f"{len(frames)} frames, {size / 1048576:.2f} MB -> {out}")
    print_report(rep)
    if size > FILM_LIMIT:
        print(f"error: the film is over 8 MB; shorten the scene")
        return 1
    return 1 if rep.errors else 0


def cmd_sheet(args):
    rep = Report()
    scene = load_scene(args.scene, rep)
    tl = compile_timeline(scene, args.lang, parse_picks(args.pick, scene["chooses"]))
    assets = Assets(rep)
    times = [i * 2.0 for i in range(int(math.ceil(tl["duration"] / 2.0)))]
    cols = min(4, len(times))
    rows = -(-len(times) // cols)
    cell_w, cell_h, gap = W // 2, H // 2 + 14, 8
    sheet = np.zeros((rows * (cell_h + gap) + gap, cols * (cell_w + gap) + gap, 3), dtype=np.uint8)
    sheet[:] = (17, 24, 32)
    for k, t in enumerate(times):
        r, c = divmod(k, cols)
        x, y = gap + c * (cell_w + gap), gap + r * (cell_h + gap)
        screen = render(tl["events"], t, assets)
        sheet[y:y + H // 2, x:x + cell_w] = screen[::2, ::2]
        label = f"{int(t)} s"
        draw_text(sheet, x + (cell_w - 8 * len(label)) // 2, y + H // 2 + 3, label, LIGHT_GREY_IDX)
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    Image.fromarray(sheet).save(out)
    print(f"{len(times)} pictures -> {out}")
    print_report(rep)
    return 1 if rep.errors else 0


def write_letters(path: Path):
    cols = 16
    rows = -(-len(GLYPH_ORDER) // cols)
    img = np.zeros((rows * 8, cols * 8), dtype=np.uint8)
    for i, ch in enumerate(GLYPH_ORDER):
        r, c = divmod(i, cols)
        img[r * 8:(r + 1) * 8, c * 8:(c + 1) * 8] = FONT[ch] * 255
    Image.fromarray(img).resize((img.shape[1] * 4, img.shape[0] * 4), Image.Resampling.NEAREST).save(path)


def cmd_letters(args):
    path = Path(args.out)
    write_letters(path)
    print(f"{len(GLYPH_ORDER)} letters -> {path}")
    return 0


HTML_PAGE = r"""<!DOCTYPE html>
<html lang="da">
<head>
<meta charset="utf-8">
<title>Mare Nox - scener / scenes</title>
<style>
body { margin: 0; padding: 16px; background: #111820; color: #c6d3db; font-family: monospace; display: flex; gap: 16px; align-items: flex-start; }
#side { width: 190px; }
#side button { display: block; width: 100%; margin: 2px 0; padding: 4px; text-align: left; background: #1b2530; color: #c6d3db; border: 1px solid #2a3440; cursor: pointer; font-family: monospace; }
#side button.on { background: #2e4a5a; }
#langs button { width: 48%; }
#stage { position: relative; }
canvas { display: block; width: 960px; height: 600px; background: #000; image-rendering: pixelated; image-rendering: crisp-edges; cursor: pointer; }
#choices { position: absolute; left: 0; right: 0; bottom: 70px; text-align: center; }
#choices button { margin: 0 6px; padding: 6px 14px; background: #1b2530; color: #78cbc6; border: 1px solid #78cbc6; cursor: pointer; font-family: monospace; font-size: 16px; }
#start { position: absolute; left: 0; top: 0; width: 960px; height: 600px; display: flex; align-items: center; justify-content: center; background: rgba(0,0,0,0.75); color: #c6d3db; font-size: 22px; cursor: pointer; }
p { font-size: 12px; color: #7b8a96; }
</style>
</head>
<body>
<div id="side">
  <div id="langs"><button id="lang-da">da</button><button id="lang-en">en</button></div>
  <div id="items"></div>
  <p>Klik eller tast: videre. 1 / 2: valg. Esc: stop.<br>Click or key: on. 1 / 2: choose. Esc: stop.</p>
</div>
<div id="stage">
  <canvas id="screen" width="320" height="200"></canvas>
  <div id="choices"></div>
  <div id="start">Klik for at starte / Click to start</div>
</div>
<script src="scenes_data.js"></script>
<script>
(function () {
  "use strict";
  var D = window.NOX_DATA;
  var W = 320, H = 200, PH = 152, PFPS = 6, CHOOSE_HOLD = 1.5;
  var SLOTS = { 1: [176], 2: [168, 184], 3: [160, 176, 192] };
  var TINT = D.tints;
  var canvas = document.getElementById("screen");
  var ctx = canvas.getContext("2d");
  ctx.imageSmoothingEnabled = false;

  function mk() { var c = document.createElement("canvas"); c.width = W; c.height = H; var g = c.getContext("2d"); g.imageSmoothingEnabled = false; return [c, g]; }
  var bufC = mk(), buf = bufC[1];
  var tmpC = mk(), tmp = tmpC[1];

  function load(src) { var im = new Image(); im.src = src; return im; }
  var imgs = {};
  D.pictures.forEach(function (n) { imgs["pic:" + n] = load("pictures/" + n + ".png"); });
  D.parts.forEach(function (n) { imgs["part:" + n] = load("parts/" + n + ".png"); });
  D.faces.forEach(function (n) { imgs["face:" + n] = load("faces/" + n + ".png"); });
  function img(key) { var im = imgs[key]; return im && im.complete && im.naturalWidth ? im : null; }

  // black masks: bit set where the picture is black (stars show only there)
  var masks = {};
  function maskOf(name) {
    if (!masks[name]) {
      var s = atob(D.masks[name]), b = new Uint8Array(s.length);
      for (var i = 0; i < s.length; i++) b[i] = s.charCodeAt(i);
      masks[name] = b;
    }
    return masks[name];
  }
  function isBlack(name, x, y) {
    if (!name || !D.masks[name]) return true;
    var i = y * W + x, m = maskOf(name);
    return ((m[i >> 3] >> (7 - (i & 7))) & 1) === 1;
  }

  var glyphCache = {};
  function glyph(ch, ci) {
    var key = ch + "|" + ci;
    if (glyphCache[key]) return glyphCache[key];
    var rows = D.font[ch] || D.font["?"];
    var c = mk(), g = c[1];
    c[0].width = 8; c[0].height = 8;
    g.fillStyle = "rgb(" + D.palette[ci].join(",") + ")";
    for (var y = 0; y < 8; y++) for (var x = 0; x < 8; x++) if (rows[y].charAt(x) === "#") g.fillRect(x, y, 1, 1);
    glyphCache[key] = c[0];
    return c[0];
  }
  function text(x, y, s, ci) { for (var k = 0; k < s.length; k++) buf.drawImage(glyph(s.charAt(k), ci), x + 8 * k, y); }
  function centred(s) { return Math.max(0, Math.floor((W - 8 * s.length) / 2)); }

  // ---- the state at time T: the same rules as tools/scene.py
  function stateAt(events, T) {
    var st = { pic: null, prev: null, trans: "cut", picT: 0, picDur: 0, parts: {}, face: null, say: null, choose: null, stars: null, scan: false, effects: [] };
    for (var i = 0; i < events.length; i++) {
      var e = events[i];
      if (e.t > T + 1e-9) break;
      switch (e.op) {
        case "pic": st.prev = st.pic; st.pic = e.name; st.trans = e.trans; st.picT = e.t; st.picDur = e.dur; break;
        case "part": st.parts[e.id] = e; break;
        case "clear": st.parts = {}; st.face = null; break;
        case "face": st.face = e; break;
        case "say": st.say = e; st.choose = null; break;
        case "choose": st.choose = e; st.say = null; break;
        case "stars": st.stars = e; break;
        case "scan": st.scan = e.on; break;
        case "effect": st.effects.push(e); break;
      }
    }
    if (st.choose && T >= st.choose.t + st.choose.dur) st.choose = null;
    return st;
  }

  function drawPicture(st, T) {
    var p = st.picDur > 0 ? Math.min(1, (T - st.picT) / st.picDur) : 1;
    var nw = st.pic ? img("pic:" + st.pic) : null;
    var od = st.prev ? img("pic:" + st.prev) : null;
    var kind = st.trans;
    if (p >= 1 || kind === "cut") { if (nw) buf.drawImage(nw, 0, 0, W, PH, 0, 0, W, PH); return; }
    if (kind === "fade") {
      if (p < 0.5) { if (od) { buf.globalAlpha = 1 - 2 * p; buf.drawImage(od, 0, 0, W, PH, 0, 0, W, PH); buf.globalAlpha = 1; } }
      else if (nw) { buf.globalAlpha = 2 * p - 1; buf.drawImage(nw, 0, 0, W, PH, 0, 0, W, PH); buf.globalAlpha = 1; }
      return;
    }
    if (od) buf.drawImage(od, 0, 0, W, PH, 0, 0, W, PH);
    if (!nw) return;
    if (kind === "wipe") {
      var b = Math.floor(p * W);
      if (b > 0) { buf.save(); buf.beginPath(); buf.rect(0, 0, b, PH); buf.clip(); buf.drawImage(nw, 0, 0, W, PH, 0, 0, W, PH); buf.restore(); }
    } else if (kind === "scan") {
      var r = Math.floor(p * PH);
      if (r > 0) { buf.save(); buf.beginPath(); buf.rect(0, 0, W, r); buf.clip(); buf.drawImage(nw, 0, 0, W, PH, 0, 0, W, PH); buf.restore(); }
      if (r > 0 && r < PH) { buf.fillStyle = "rgb(255,255,255)"; buf.fillRect(0, r, W, 1); }
    } else if (kind === "dissolve") {
      for (var i = 0; i < 760; i++) {
        var h = (Math.imul(i, 0x9E3779B1) >>> 0) / 4294967296;
        if (h < p) { var cx = (i % 40) * 8, cy = Math.floor(i / 40) * 8; buf.drawImage(nw, cx, cy, 8, 8, cx, cy, 8, 8); }
      }
    }
  }

  var starCache = {};
  function starPoints(seed, layer) {
    var key = seed + ":" + layer;
    if (starCache[key]) return starCache[key];
    var count = { 1: 120, 2: 60, 3: 30 }[layer], s = (seed + layer * 7919) >>> 0, out = [];
    for (var i = 0; i < count; i++) {
      s = (Math.imul(1664525, s) + 1013904223) >>> 0; var x = (s >>> 8) % W;
      s = (Math.imul(1664525, s) + 1013904223) >>> 0; var y = (s >>> 8) % PH;
      out.push([i, x, y]);
    }
    starCache[key] = out;
    return out;
  }
  function drawStars(ev, picName, T) {
    var colours = { 1: 11, 2: 15, 3: 1 };
    for (var layer = 1; layer <= ev.n; layer++) {
      var pts = starPoints(ev.seed, layer);
      for (var k = 0; k < pts.length; k++) {
        var i = pts[k][0], x = pts[k][1], y = pts[k][2];
        if (layer === 2 && Math.floor((T + i * 0.13) / 0.8) % 2 !== 0) continue;
        if (layer === 3) x = (((x - Math.floor(T / 1.6)) % W) + W) % W;
        if (!isBlack(picName, x, y)) continue;
        buf.fillStyle = "rgb(" + D.palette[colours[layer]].join(",") + ")";
        buf.fillRect(x, y, 1, 1);
      }
    }
  }

  function drawPart(e, T) {
    var im = img("part:" + e.name); if (!im) return;
    var fh = im.naturalHeight, fw = Math.floor(fh * 8 / 7), n = Math.max(1, Math.floor(im.naturalWidth / fw));
    var dt = T - e.t, p = Math.min(1, dt / Math.max(e.dur, 1e-6));
    var x = Math.floor(e.x0 + (e.x1 - e.x0) * p + 0.5), y = Math.floor(e.y0 + (e.y1 - e.y0) * p + 0.5);
    var f = Math.floor(dt * PFPS) % n;
    buf.drawImage(im, f * fw, 0, fw, fh, x, y, fw, fh);
  }

  function drawFace(st, T) {
    var im = img("face:" + st.face.name); if (!im) return;
    var n = Math.max(1, Math.floor(im.naturalWidth / 64));
    var speaking = st.say && T >= st.say.t && T < st.say.end;
    var idx = speaking ? [0, 1, 2, 1][Math.floor(T * 6.25) % 4] : ((T % 3.7) < 0.12 ? 3 : 0);
    if (idx >= n) idx = 0;
    buf.drawImage(im, idx * 64, 0, 64, 64, st.face.side === "left" ? 16 : 240, 88, 64, 64);
  }

  var rngState = 1;
  function rnd() { rngState = (Math.imul(rngState, 1664525) + 1013904223) >>> 0; return rngState / 4294967296; }

  function applyEffects(st, T) {
    var active = st.effects.filter(function (e) { return e.t <= T && T < e.t + e.dur; });
    function of(name) { return active.filter(function (e) { return e.name === name; }); }
    of("shadow").forEach(function (e) {
      var top = Math.floor(PH - (PH + 61) * ((T - e.t) / e.dur) + 0.5);
      var a = Math.max(top, 0), b = Math.min(top + 61, PH);
      if (b > a) { buf.fillStyle = "rgba(62,49,162,0.55)"; buf.fillRect(0, a, W, b - a); }
    });
    of("tint").forEach(function (e) {
      buf.fillStyle = "rgba(" + D.palette[TINT[e.arg]].join(",") + ",0.4)"; buf.fillRect(0, 0, W, PH);
    });
    of("glitch").forEach(function (e) {
      rngState = (Math.floor(T * 12.5) + Math.floor(e.t * 1000)) >>> 0;
      for (var k = 0; k < 5; k++) {
        var y = Math.floor(rnd() * PH), h = 1 + Math.floor(rnd() * 6), dx = Math.floor(rnd() * 33) - 16;
        tmp.clearRect(0, 0, W, h); tmp.drawImage(bufC[0], 0, y, W, h, 0, 0, W, h);
        buf.fillStyle = "#000"; buf.fillRect(0, y, W, h);
        buf.drawImage(tmpC[0], 0, 0, W, h, dx, y, W, h);
        buf.drawImage(tmpC[0], 0, 0, W, h, dx - W, y, W, h);
        buf.drawImage(tmpC[0], 0, 0, W, h, dx + W, y, W, h);
      }
    });
    of("shake").forEach(function (e) {
      var p = (T - e.t) / e.dur;
      rngState = (Math.floor(T * 12.5) + 99991 + Math.floor(e.t * 1000)) >>> 0;
      var dx = Math.trunc((Math.floor(rnd() * 15) - 7) * (1 - p));
      var dy = Math.trunc((Math.floor(rnd() * 7) - 3) * (1 - p));
      tmp.clearRect(0, 0, W, PH); tmp.drawImage(bufC[0], 0, 0, W, PH, 0, 0, W, PH);
      buf.fillStyle = "#000"; buf.fillRect(0, 0, W, PH);
      buf.drawImage(tmpC[0], 0, 0, W, PH, dx, dy, W, PH);
    });
    if (st.scan) { buf.fillStyle = "rgba(0,0,0,0.3)"; for (var y = 1; y < PH; y += 2) buf.fillRect(0, y, W, 1); }
    if (of("flash").length) { buf.fillStyle = "rgb(255,255,255)"; buf.fillRect(0, 0, W, PH); }
  }

  function renderAt(t, T) {
    var st = stateAt(t.events, T);
    buf.fillStyle = "#000"; buf.fillRect(0, 0, W, H);
    drawPicture(st, T);
    if (st.stars && st.stars.n) drawStars(st.stars, st.pic, T);
    Object.keys(st.parts).forEach(function (id) { drawPart(st.parts[id], T); });
    if (st.face) drawFace(st, T);
    applyEffects(st, T);
    if (st.choose) {
      st.choose.options.forEach(function (o, i) {
        var sel = (i + 1) === st.choose.pick, s = (sel ? "> " : "  ") + o;
        text(centred(s), SLOTS[2][i], s, sel ? 3 : 15);
      });
    } else if (st.say) {
      var left = Math.min(st.say.n, Math.floor((T - st.say.t) * 25) + 1);
      var slots = SLOTS[st.say.lines.length];
      st.say.lines.forEach(function (line, i) {
        text(centred(line), slots[i], line.substring(0, Math.max(left, 0)), 1);
        left -= line.length;
      });
    }
  }

  // ---- playing: time, pauses for choose and wait key, music
  var S = { idx: 0, lang: "da", picks: [], T: 0, handled: {}, paused: null, finished: false, started: false, audio: null };

  function tl() { var sc = D.scenes[S.idx]; return sc ? sc.timelines[S.lang + "|" + S.picks.join(",")] : null; }

  function stopMusic() { if (S.audio) { S.audio.pause(); S.audio = null; } }
  function playMusic() {
    stopMusic();
    var m = D.scenes[S.idx].music;
    if (!m) return;
    var a = new Audio(m); a.loop = true;
    var p = a.play(); if (p && p.catch) p.catch(function () {});
    S.audio = a;
  }

  function startScene(i) {
    S.idx = i; S.T = 0; S.handled = {}; S.paused = null; S.finished = false; S.started = true;
    S.picks = []; for (var k = 0; k < D.scenes[i].chooses; k++) S.picks.push(1);
    hideChoices();
    playMusic();
    markList();
  }

  function markList() {
    var buttons = document.querySelectorAll("#items button");
    for (var i = 0; i < buttons.length; i++) buttons[i].className = i === S.idx ? "on" : "";
  }

  function showChoices(e) {
    var box = document.getElementById("choices"); box.innerHTML = "";
    e.options.forEach(function (label, i) {
      var b = document.createElement("button");
      b.textContent = (i + 1) + "  " + label;
      b.onclick = function (ev) { ev.stopPropagation(); pick(i + 1); };
      box.appendChild(b);
    });
  }
  function hideChoices() { document.getElementById("choices").innerHTML = ""; }

  function pick(p) {
    var e = S.paused;
    if (!e || e.op !== "choose") return;
    S.picks[e.id] = p;
    S.handled["choose@" + e.t] = true;
    S.T = e.t + CHOOSE_HOLD;
    S.paused = null;
    hideChoices();
  }

  function resolveWait() {
    var e = S.paused;
    S.handled["waitkey@" + e.t] = true;
    S.T = e.t + e.hold;
    S.paused = null;
  }

  function step(dt) {
    if (!S.started || S.paused || S.finished) return;
    var t = tl(); if (!t) return;
    S.T += dt;
    for (var i = 0; i < t.events.length; i++) {
      var e = t.events[i];
      if (e.t > S.T) break;
      if ((e.op === "choose" || e.op === "waitkey") && !S.handled[e.op + "@" + e.t]) {
        S.T = e.t; S.paused = e;
        if (e.op === "choose") showChoices(e);
        return;
      }
    }
    if (S.T >= t.duration) { S.T = t.duration; S.finished = true; }
  }

  function advance() {
    if (!S.started) return;
    if (S.finished) { if (S.idx + 1 < D.scenes.length) startScene(S.idx + 1); return; }
    if (S.paused) { if (S.paused.op === "waitkey") resolveWait(); return; }
    var t = tl(); if (!t) return;
    var st = stateAt(t.events, S.T);
    if (st.say && S.T < st.say.end) { S.T = st.say.end; return; }
    var nxt = null;
    for (var i = 0; i < t.events.length; i++) if (t.events[i].t > S.T) { nxt = t.events[i].t; break; }
    S.T = nxt !== null ? nxt : t.duration;
  }

  function frame(now) {
    if (!frame.last) frame.last = now;
    var dt = Math.min(0.1, (now - frame.last) / 1000); frame.last = now;
    step(dt);
    var t = tl();
    if (t && S.started) renderAt(t, S.T);
    ctx.drawImage(bufC[0], 0, 0);
    requestAnimationFrame(frame);
  }

  // ---- wiring
  var list = document.getElementById("items");
  D.scenes.forEach(function (sc, i) {
    var b = document.createElement("button");
    b.textContent = sc.name;
    b.onclick = function () { hideStart(); startScene(i); };
    list.appendChild(b);
  });
  function setLang(l) {
    S.lang = l;
    document.getElementById("lang-da").className = l === "da" ? "on" : "";
    document.getElementById("lang-en").className = l === "en" ? "on" : "";
  }
  document.getElementById("lang-da").onclick = function () { setLang("da"); };
  document.getElementById("lang-en").onclick = function () { setLang("en"); };
  setLang(D.langs[0]);
  function hideStart() { document.getElementById("start").style.display = "none"; }
  document.getElementById("start").onclick = function () {
    hideStart();
    if (D.scenes.length) startScene(0);
  };
  canvas.onclick = function () { advance(); };
  if (!D.scenes.length) document.getElementById("start").innerHTML = "No scenes yet / Ingen scener endnu";
  document.addEventListener("keydown", function (ev) {
    if (ev.key === "Escape") { S.started = false; stopMusic(); hideChoices(); document.getElementById("start").style.display = "flex"; return; }
    if (S.paused && S.paused.op === "choose" && (ev.key === "1" || ev.key === "2")) { pick(Number(ev.key)); return; }
    if (ev.key === " ") ev.preventDefault();
    advance();
  });
  requestAnimationFrame(frame);
})();
</script>
</body>
</html>
"""


def encode_mask(arr):
    black = ~arr[:PIC_H].any(axis=2)
    return base64.b64encode(np.packbits(black.reshape(-1)).tobytes()).decode("ascii")


def cmd_web(args):
    out = Path(args.out)
    for sub in ("pictures", "parts", "faces", "scenes", "music"):
        (out / sub).mkdir(parents=True, exist_ok=True)
    paths = [resolve_scene(s) for s in args.scenes] if args.scenes else sorted((ROOT / "scenes").glob("*.scene"))
    rep = Report()
    assets = Assets(rep)
    data = {"langs": list(LANGS), "scenes": [], "pictures": [], "parts": [], "faces": [], "masks": {},
            "palette": PALETTE.tolist(), "tints": TINT_COLOURS,
            "font": {ch: ["".join("#" if b else "." for b in row) for row in g] for ch, g in FONT.items()}}
    seen = {"pictures": set(), "parts": set(), "faces": set()}
    for path in paths:
        scene = parse_scene(path, rep)
        if rep.errors:
            print_report(rep)
            return 1
        entry = {"name": scene["name"], "music": None, "chooses": scene["chooses"], "timelines": {}}
        for cmd in scene["commands"]:
            if cmd["op"] == "music":
                src = assets.music_file(cmd["name"])
                if src is None:
                    rep.note(f"music {cmd['name']}: no WAV in built/, silent")
                else:
                    (out / "music" / src.name).write_bytes(src.read_bytes())
                    entry["music"] = f"music/{src.name}"
            elif cmd["op"] == "picture" and cmd["name"] not in seen["pictures"]:
                seen["pictures"].add(cmd["name"])
                arr = assets.picture(cmd["name"])
                Image.fromarray(arr).save(out / "pictures" / f"{cmd['name']}.png")
                data["masks"][cmd["name"]] = encode_mask(arr)
            elif cmd["op"] == "part" and cmd["name"] not in seen["parts"]:
                seen["parts"].add(cmd["name"])
                frames = assets.part(cmd["name"])
                strip = np.concatenate(list(frames), axis=1)
                Image.fromarray(strip).save(out / "parts" / f"{cmd['name']}.png")
            elif cmd["op"] == "face" and cmd["name"] not in seen["faces"]:
                seen["faces"].add(cmd["name"])
                frames = assets.face(cmd["name"])
                Image.fromarray(np.concatenate(list(frames), axis=1)).save(out / "faces" / f"{cmd['name']}.png")
        for lang in LANGS:
            for picks in all_picks(scene):
                entry["timelines"][timeline_key(lang, picks)] = compile_timeline(scene, lang, picks)
        (out / "scenes" / f"{scene['name']}.json").write_text(json.dumps(entry, ensure_ascii=False),
                                                              encoding="utf-8", newline="\n")
        data["scenes"].append(entry)
    data["pictures"] = sorted(seen["pictures"])
    data["parts"] = sorted(seen["parts"])
    data["faces"] = sorted(seen["faces"])
    (out / "scenes_data.js").write_text("window.NOX_DATA = " + json.dumps(data, ensure_ascii=False) + ";\n",
                                        encoding="utf-8", newline="\n")
    (out / "scenes.html").write_text(HTML_PAGE, encoding="utf-8", newline="\n")
    print(f"{len(paths)} scenes, {len(data['pictures'])} pictures, {len(data['parts'])} parts, "
          f"{len(data['faces'])} faces -> {out}")
    print_report(rep)
    return 1 if rep.errors else 0


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    p = sub.add_parser("check")
    p.add_argument("scene")
    p.set_defaults(fn=cmd_check)
    for name, fn in (("frames", cmd_frames), ("film", cmd_film), ("sheet", cmd_sheet)):
        p = sub.add_parser(name)
        p.add_argument("scene")
        p.add_argument("--lang", choices=LANGS, default="da")
        p.add_argument("--pick", default="", help="answers to the choose lines, such as 2,1")
        p.add_argument("--out", required=True)
        if name == "frames":
            p.add_argument("--every", type=int, default=1)
        p.set_defaults(fn=fn)
    p = sub.add_parser("web")
    p.add_argument("out")
    p.add_argument("scenes", nargs="*")
    p.set_defaults(fn=cmd_web)
    p = sub.add_parser("letters")
    p.add_argument("out", nargs="?", default=str(LETTERS_PNG))
    p.set_defaults(fn=cmd_letters)
    args = ap.parse_args(argv)
    try:
        return args.fn(args)
    except SceneError as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
